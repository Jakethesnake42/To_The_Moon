// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/LaunchReadyButton.h"
#include "Cargo/CargoTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "LaunchReadyButton"

namespace TTMReadyButtonHelpers
{
	/** Server: why the button can't end Boarding right now (empty text = it can). */
	FText GetReadyRefusal(const UMissionDirectorComponent* Director)
	{
		if (!Director)
		{
			return LOCTEXT("RefuseNoDirector", "Ready to Launch refused: no mission director.");
		}

		if (!Director->IsMissionActive())
		{
			return LOCTEXT("RefuseNoMission", "Ready to Launch refused: no mission in progress (try MissionStart Cargo).");
		}

		if (Director->GetCurrentPhase() != EMissionPhase::Boarding)
		{
			return FText::Format(LOCTEXT("RefuseNotBoarding", "Ready to Launch refused: Boarding is over (phase: {0})."),
				UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()));
		}

		return FText::GetEmpty();
	}

	/** Server: sends the refusal to the player's console, like the Mission* command rejections. */
	void ReplyReadyRefused(APlayerController* User, const FText& Refusal)
	{
		UE_LOG(LogCargo, Log, TEXT("%s (requested by %s)"), *Refusal.ToString(), *GetNameSafe(User ? User->PlayerState : nullptr));
		if (User)
		{
			User->ClientMessage(FString::Printf(TEXT("[Mission] %s"), *Refusal.ToString()));
		}
	}
}

ALaunchReadyButton::ALaunchReadyButton()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);

	// Cap sits on the base (as in the art kit layout: 1.2 cm up)
	CapMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CapMesh"));
	CapMesh->SetupAttachment(Root);
	CapMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.2f));

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(12.0f, 12.0f, 8.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetGenerateOverlapEvents(false);
	UseZone->SetCanEverAffectNavigation(false);
}

void ALaunchReadyButton::BeginPlay()
{
	Super::BeginPlay();

	if (CapMesh)
	{
		CapRestLocation = CapMesh->GetRelativeLocation();
	}
	UpdateCapVisual();
}

void ALaunchReadyButton::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALaunchReadyButton, PressedCount);
}

FText ALaunchReadyButton::GetUsePrompt() const
{
	return LOCTEXT("UsePrompt", "Ready to Launch");
}

bool ALaunchReadyButton::CanUse(const APlayerController* User) const
{
	// Same rule as the server refusal, from the replicated phase (works on clients)
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return Director && Director->IsMissionActive() && Director->GetCurrentPhase() == EMissionPhase::Boarding;
}

bool ALaunchReadyButton::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const FText Refusal = TTMReadyButtonHelpers::GetReadyRefusal(UMissionDirectorComponent::Get(this));
	if (!Refusal.IsEmpty())
	{
		OutRefusal = FText::Format(LOCTEXT("RefusalWithPrefix", "[Mission] {0}"), Refusal);
		return false;
	}
	return true;
}

void ALaunchReadyButton::OnUseStarted(APlayerController* User)
{
	++PressedCount;
	UpdateCapVisual();
	ForceNetUpdate();
}

void ALaunchReadyButton::OnUseStopped(APlayerController* User, bool bCompleted)
{
	PressedCount = FMath::Max(0, PressedCount - 1);
	UpdateCapVisual();
	ForceNetUpdate();
}

void ALaunchReadyButton::OnUseCompleted(APlayerController* User)
{
	TryEndBoarding(User, this);
}

bool ALaunchReadyButton::TryEndBoarding(APlayerController* User, const UObject* WorldContextObject)
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Director || !Director->GetOwner() || !Director->GetOwner()->HasAuthority())
	{
		return false;
	}

	// Re-checked at the end of the hold: a second player finishing in the same moment finds Boarding already over
	const FText Refusal = TTMReadyButtonHelpers::GetReadyRefusal(Director);
	if (!Refusal.IsEmpty())
	{
		TTMReadyButtonHelpers::ReplyReadyRefused(User, Refusal);
		return false;
	}

	UE_LOG(LogCargo, Log, TEXT("Ready to Launch pressed by %s: Boarding ends."), *GetNameSafe(User ? User->PlayerState : nullptr));
	return Director->AdvancePhase();
}

void ALaunchReadyButton::OnRep_PressedCount()
{
	UpdateCapVisual();
}

void ALaunchReadyButton::UpdateCapVisual()
{
	if (CapMesh)
	{
		CapMesh->SetRelativeLocation(PressedCount > 0 ? CapRestLocation + CapPressOffset : CapRestLocation);
	}
}

#undef LOCTEXT_NAMESPACE
