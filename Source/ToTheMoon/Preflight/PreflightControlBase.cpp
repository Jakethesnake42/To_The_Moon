// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/PreflightControlBase.h"
#include "Preflight/PreflightTypes.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

APreflightControlBase::APreflightControlBase()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);
	BaseMesh->SetCanEverAffectNavigation(false);

	MovingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MovingMesh"));
	MovingMesh->SetupAttachment(Root);
	MovingMesh->SetCanEverAffectNavigation(false);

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

void APreflightControlBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APreflightControlBase, PressedCount);
}

void APreflightControlBase::BeginPlay()
{
	Super::BeginPlay();

	if (MovingMesh && !bMovingRestRecorded)
	{
		MovingRestLocation = MovingMesh->GetRelativeLocation();
		MovingRestRotation = MovingMesh->GetRelativeRotation();
		bMovingRestRecorded = true;
	}
	RefreshMovingPart();
}

void APreflightControlBase::OnUseStarted(APlayerController* User)
{
	PressedCount = static_cast<uint8>(FMath::Min<int32>(PressedCount + 1, 255));
	RefreshMovingPart();
	OnPressedChanged();
	ForceNetUpdate();
}

void APreflightControlBase::OnUseStopped(APlayerController* User, bool bCompleted)
{
	PressedCount = static_cast<uint8>(FMath::Max<int32>(PressedCount - 1, 0));
	RefreshMovingPart();
	OnPressedChanged();
	ForceNetUpdate();
}

void APreflightControlBase::OnRep_PressedCount()
{
	RefreshMovingPart();
	OnPressedChanged();
}

void APreflightControlBase::RefreshMovingPart()
{
	// Before BeginPlay the rest pose isn't known yet; BeginPlay applies the state
	if (!MovingMesh || !bMovingRestRecorded)
	{
		return;
	}

	if (IsMovingPartActive())
	{
		MovingMesh->SetRelativeLocationAndRotation(MovingRestLocation + MovingActiveOffset, (MovingRestRotation.Quaternion() * MovingActiveRotation.Quaternion()).Rotator());
	}
	else
	{
		MovingMesh->SetRelativeLocationAndRotation(MovingRestLocation, MovingRestRotation);
	}
}

void APreflightControlBase::TellUser(APlayerController* User, const FText& Message)
{
	// Nothing to say: no log line, no message
	if (Message.IsEmpty())
	{
		return;
	}

	UE_LOG(LogPreflight, Log, TEXT("%s (to %s)"), *Message.ToString(), *GetNameSafe(User ? User->PlayerState.Get() : nullptr));
	if (User)
	{
		User->ClientMessage(Message.ToString());
	}
}
