// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/LaunchReadyButton.h"
#include "Cargo/CargoTypes.h"
#include "Cargo/CargoManifestComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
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

	BuzzerAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("BuzzerAudio"));
	BuzzerAudio->SetupAttachment(Root);
	BuzzerAudio->bAutoActivate = false;

	// The launch key's buzzer (Content/Audio is in DirectoriesToAlwaysCook)
	static ConstructorHelpers::FObjectFinder<USoundBase> ReadyBuzzerFinder(TEXT("/Game/Audio/SFX/SFX_LaunchKeyBuzzer.SFX_LaunchKeyBuzzer"));
	if (ReadyBuzzerFinder.Succeeded())
	{
		BuzzerSound = ReadyBuzzerFinder.Object;
	}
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
	DOREPLIFETIME(ALaunchReadyButton, LatchedHoldSeconds);
}

FText ALaunchReadyButton::GetUsePrompt() const
{
	// It ends Boarding and starts pre-flight (the launch is the key in the cockpit)
	return LOCTEXT("UsePrompt", "Ready for pre-flight");
}

bool ALaunchReadyButton::CountCratesAboard(const UObject* WorldContextObject, int32& OutAboard, int32& OutTotal)
{
	OutAboard = 0;
	OutTotal = 0;
	if (const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(WorldContextObject))
	{
		for (const FCargoManifestEntry& Entry : Cargo->GetManifest().Entries)
		{
			if (!UCargoManifestComponent::IsLuggageEntry(Entry) && !Entry.bLost && !Entry.bForfeited && !Entry.bRemoved)
			{
				++OutTotal;
				OutAboard += Entry.bAboard ? 1 : 0;
			}
		}
	}
	return OutTotal > 0;
}

float ALaunchReadyButton::GetLiveHoldSeconds() const
{
	if (LatchedHoldSeconds > 0.0f)
	{
		return LatchedHoldSeconds;
	}
	int32 Aboard = 0;
	int32 Total = 0;
	const bool bMissing = CountCratesAboard(this, Aboard, Total) && Aboard < Total;
	return bMissing ? FMath::Max(MissingCargoHoldSeconds, HoldSeconds) : HoldSeconds;
}

float ALaunchReadyButton::GetUseHoldSeconds() const
{
	return GetLiveHoldSeconds();
}

bool ALaunchReadyButton::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	int32 Aboard = 0;
	int32 Total = 0;
	if (!CountCratesAboard(this, Aboard, Total) || Aboard >= Total)
	{
		return false;
	}
	OutWarning = FText::Format(LOCTEXT("MissingCargoWarning", "{0}/{1} crates aboard, the rest stay behind!"),
		FText::AsNumber(Aboard), FText::AsNumber(Total));
	return true;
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
	if (PressedCount == 0)
	{
		// Lock the hold for this press (a crate rolling in or out mid-hold does not change it)
		LatchedHoldSeconds = 0.0f;
		LatchedHoldSeconds = GetLiveHoldSeconds();
	}
	++PressedCount;
	UpdateCapVisual();
	RefreshBuzzer();
	ForceNetUpdate();
}

void ALaunchReadyButton::OnUseStopped(APlayerController* User, bool bCompleted)
{
	PressedCount = FMath::Max(0, PressedCount - 1);
	if (PressedCount == 0)
	{
		LatchedHoldSeconds = 0.0f;
	}
	UpdateCapVisual();
	RefreshBuzzer();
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
	if (!Director->AdvancePhase())
	{
		return false;
	}

	// Leaving Boarding closed the manifest: tell every player what stayed on the dock (it was easy to miss)
	if (const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(WorldContextObject))
	{
		TArray<FString> Left;
		int32 Fees = 0;
		for (const FCargoManifestEntry& Entry : Cargo->GetManifest().Entries)
		{
			if (Entry.bForfeited)
			{
				Left.Add(UCargoManifestComponent::GetEntryLabel(Entry));
				Fees += Entry.CrateType ? Entry.CrateType->ForfeitFee : 0;
			}
		}
		if (Left.Num() > 0)
		{
			const FString Notice = FString::Printf(TEXT("[Cargo] Left on the dock and forfeited (%d in fees): %s"), Fees, *FString::Join(Left, TEXT(", ")));
			UE_LOG(LogCargo, Log, TEXT("%s"), *Notice);
			if (UWorld* World = Director->GetWorld())
			{
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					if (APlayerController* PC = It->Get())
					{
						PC->ClientMessage(Notice);
					}
				}
			}
		}
	}
	return true;
}

void ALaunchReadyButton::OnRep_PressedCount()
{
	UpdateCapVisual();
	RefreshBuzzer();
}

void ALaunchReadyButton::RefreshBuzzer()
{
	if (!BuzzerAudio)
	{
		return;
	}
	const bool bShouldBuzz = PressedCount > 0 && LatchedHoldSeconds > HoldSeconds && BuzzerSound;
	if (bShouldBuzz && !BuzzerAudio->IsPlaying())
	{
		BuzzerAudio->SetSound(BuzzerSound);
		BuzzerAudio->Play();
	}
	else if (!bShouldBuzz && BuzzerAudio->IsPlaying())
	{
		BuzzerAudio->Stop();
	}
}

void ALaunchReadyButton::UpdateCapVisual()
{
	if (CapMesh)
	{
		CapMesh->SetRelativeLocation(PressedCount > 0 ? CapRestLocation + CapPressOffset : CapRestLocation);
	}
}

#undef LOCTEXT_NAMESPACE
