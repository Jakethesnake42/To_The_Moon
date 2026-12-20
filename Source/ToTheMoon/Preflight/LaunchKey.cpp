// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/LaunchKey.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Refuel/RefuelComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "LaunchKey"

namespace TTMLaunchKeyHelpers
{
	/** Why the key can't end Pre-flight Checks right now (empty = it can). */
	FText GetLaunchRefusal(const UMissionDirectorComponent* Director)
	{
		if (!Director)
		{
			return LOCTEXT("RefuseNoDirector", "Launch refused: no mission director.");
		}

		if (!Director->IsMissionActive())
		{
			return LOCTEXT("RefuseNoMission", "Launch refused: no mission in progress (try MissionStart Cargo).");
		}

		if (Director->GetCurrentPhase() != EMissionPhase::PreflightChecks)
		{
			return FText::Format(LOCTEXT("RefuseNotPreflight", "Launch refused: the key only starts the engines during Pre-flight Checks (phase: {0})."),
				UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()));
		}

		return FText::GetEmpty();
	}

	/** Why the key can't be used right now (empty = it can): it launches in Pre-flight Checks and departs in Shore Leave
	 *  (stage 13), the Turnaround (stage 14b) and Refuel. */
	FText GetKeyRefusal(const UMissionDirectorComponent* Director)
	{
		if (Director && Director->IsMissionActive()
			&& (Director->GetCurrentPhase() == EMissionPhase::Refuel || Director->IsShoreLeaveWindow()))
		{
			return FText::GetEmpty();
		}
		const FText LaunchRefusal = GetLaunchRefusal(Director);
		if (!LaunchRefusal.IsEmpty() && Director && Director->IsMissionActive())
		{
			return FText::Format(LOCTEXT("RefuseNotKeyPhase", "The key only turns during Pre-flight Checks (start engines), Shore Leave or the Turnaround, and Refuel (depart) (phase: {0})."),
				Director->GetPhaseNameForRun(Director->GetCurrentPhase()));
		}
		return LaunchRefusal;
	}
}

ALaunchKey::ALaunchKey()
{
	// The key turns a quarter turn about its own axis while held (the kit key is modelled facing +Z)
	MovingActiveRotation = FRotator(0.0f, 90.0f, 0.0f);

	BuzzerAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("BuzzerAudio"));
	BuzzerAudio->SetupAttachment(Root);
	BuzzerAudio->bAutoActivate = false;
}

void ALaunchKey::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALaunchKey, bTurned);
	DOREPLIFETIME(ALaunchKey, LatchedDepartHoldSeconds);
	DOREPLIFETIME(ALaunchKey, LatchedDepartReason);
}

bool ALaunchKey::IsDepartMode() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return Director && Director->IsMissionActive()
		&& (Director->GetCurrentPhase() == EMissionPhase::Refuel || Director->IsShoreLeaveWindow());
}

FText ALaunchKey::GetUsePrompt() const
{
	if (IsDepartMode())
	{
		FText Reason;
		const float Hold = LatchedDepartHoldSeconds > 0.0f ? LatchedDepartHoldSeconds : URefuelComponent::GetDepartHoldSeconds(this, Reason);
		if (LatchedDepartHoldSeconds > 0.0f)
		{
			Reason = LatchedDepartReason;
		}
		if (Reason.IsEmpty())
		{
			return LOCTEXT("PromptDepart", "Depart");
		}
		return FText::Format(LOCTEXT("PromptDepartNotReady", "{0} ({1} s)"), Reason, FText::AsNumber(FMath::RoundToInt(Hold)));
	}

	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const int32 Unsigned = Checklist ? Checklist->CountUnsigned() : 0;
	if (Unsigned <= 0)
	{
		return LOCTEXT("PromptAllSigned", "Start engines");
	}

	return FText::Format(LOCTEXT("PromptUnsigned", "Start engines with {0} unsigned ({1} s)"),
		FText::AsNumber(Unsigned), FText::AsNumber(FMath::RoundToInt(UnsignedHoldSeconds)));
}

bool ALaunchKey::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	OutWarning = FText::GetEmpty();
	if (IsDepartMode())
	{
		FText Reason;
		URefuelComponent::GetDepartHoldSeconds(this, Reason);
		return LatchedDepartHoldSeconds > 0.0f ? !LatchedDepartReason.IsEmpty() : !Reason.IsEmpty();
	}
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	return Checklist && Checklist->CountUnsigned() > 0;
}

float ALaunchKey::GetUseHoldSeconds() const
{
	if (IsDepartMode())
	{
		// The server's latched value while held (replicated), else live from the replicated refuel state
		if (LatchedDepartHoldSeconds > 0.0f)
		{
			return LatchedDepartHoldSeconds;
		}
		FText Reason;
		return URefuelComponent::GetDepartHoldSeconds(this, Reason);
	}

	// Read on both sides from the replicated lamps, so the local bar and the server's timer agree
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	return (!Checklist || Checklist->AreAllSigned()) ? AllSignedHoldSeconds : UnsignedHoldSeconds;
}

bool ALaunchKey::CanUse(const APlayerController* User) const
{
	return TTMLaunchKeyHelpers::GetKeyRefusal(UMissionDirectorComponent::Get(this)).IsEmpty();
}

bool ALaunchKey::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const FText Refusal = TTMLaunchKeyHelpers::GetKeyRefusal(UMissionDirectorComponent::Get(this));
	if (!Refusal.IsEmpty())
	{
		OutRefusal = FText::Format(LOCTEXT("RefusalWithPrefix", "[Mission] {0}"), Refusal);
		return false;
	}
	if (IsDepartMode())
	{
		return true;
	}

	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	if (Checklist && !Checklist->AreAllSigned())
	{
		UE_LOG(LogPreflight, Log, TEXT("Launch key held by %s with %d unsigned: %.1f s and the buzzer."),
			*GetNameSafe(User ? User->PlayerState.Get() : nullptr), Checklist->CountUnsigned(), UnsignedHoldSeconds);
	}
	return true;
}

void ALaunchKey::OnUseStarted(APlayerController* User)
{
	// Server: the first depart hold reads the rule now and latches it until nobody holds the key. The PC's hold timer
	// reads GetUseHoldSeconds after OnUseStarted, so it gets the latched value.
	if (IsServer() && IsDepartMode() && !IsPressed())
	{
		FText Reason;
		LatchedDepartHoldSeconds = FMath::Max(0.1f, URefuelComponent::GetDepartHoldSeconds(this, Reason));
		LatchedDepartReason = Reason;
		UE_LOG(LogPreflight, Log, TEXT("Launch key held to depart by %s: %s (%.1f s%s)."), *GetNameSafe(User ? User->PlayerState.Get() : nullptr),
			Reason.IsEmpty() ? TEXT("ready") : *Reason.ToString(), LatchedDepartHoldSeconds, Reason.IsEmpty() ? TEXT("") : TEXT(", buzzer"));
		ForceNetUpdate();
	}

	Super::OnUseStarted(User);
}

void ALaunchKey::OnUseCompleted(APlayerController* User)
{
	if (IsDepartMode())
	{
		FString Message;
		if (!URefuelComponent::TryDepart(User, this, TEXT("launch key"), Message) && User && !Message.IsEmpty())
		{
			User->ClientMessage(Message);
		}
		return;
	}

	if (TryLaunch(User, this, TEXT("launch key")))
	{
		bTurned = true;
		ShownTurned = 1;
		if (KeyTurnSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, KeyTurnSound, GetActorLocation());
		}
		RefreshMovingPart();
		ForceNetUpdate();
	}
}

void ALaunchKey::ResetForNewMission()
{
	bTurned = false;
	LatchedDepartHoldSeconds = 0.0f;
	LatchedDepartReason = FText::GetEmpty();
	RefreshMovingPart();
	RefreshBuzzer();
	ForceNetUpdate();
}

bool ALaunchKey::TryLaunch(APlayerController* User, const UObject* WorldContextObject, const TCHAR* Source)
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Director || !Director->GetOwner() || !Director->GetOwner()->HasAuthority())
	{
		return false;
	}

	// Re-checked at the end of the hold: a second player finishing in the same moment finds the phase over
	const FText Refusal = TTMLaunchKeyHelpers::GetLaunchRefusal(Director);
	if (!Refusal.IsEmpty())
	{
		const FText Message = FText::Format(LOCTEXT("RefusalWithPrefixLate", "[Mission] {0}"), Refusal);
		UE_LOG(LogPreflight, Log, TEXT("%s (%s, requested by %s)"), *Message.ToString(), Source, *GetNameSafe(User ? User->PlayerState.Get() : nullptr));
		if (User)
		{
			User->ClientMessage(Message.ToString());
		}
		return false;
	}

	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(WorldContextObject);
	UE_LOG(LogPreflight, Log, TEXT("Start engines (%s) by %s with %d unsigned: Pre-flight Checks ends, off-block."), Source,
		*GetNameSafe(User ? User->PlayerState.Get() : nullptr), Checklist ? Checklist->CountUnsigned() : 0);

	// Leaving the phase takes the checklist snapshot (UPreflightChecklistComponent::HandlePhaseChanged)
	return Director->AdvancePhase();
}

bool ALaunchKey::IsMovingPartActive() const
{
	return bTurned || IsPressed();
}

void ALaunchKey::OnPressedChanged()
{
	// Server: the depart latch lasts while anyone holds the key
	if (IsServer() && !IsPressed() && LatchedDepartHoldSeconds > 0.0f)
	{
		LatchedDepartHoldSeconds = 0.0f;
		LatchedDepartReason = FText::GetEmpty();
		ForceNetUpdate();
	}
	RefreshBuzzer();
}

void ALaunchKey::BeginPlay()
{
	Super::BeginPlay();

	// Seeded from the first replicated copy (it arrives before BeginPlay and never fires OnRep): a late joiner who finds
	// the key already turned hears nothing
	ShownTurned = bTurned ? 1 : 0;
}

void ALaunchKey::OnRep_Turned()
{
	// The turn's click, once per turn (ShownTurned is seeded in BeginPlay)
	if (ShownTurned != 1 && bTurned && KeyTurnSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, KeyTurnSound, GetActorLocation());
	}
	ShownTurned = bTurned ? 1 : 0;
	RefreshMovingPart();
}

void ALaunchKey::OnRep_DepartLatch()
{
	RefreshBuzzer();
}

void ALaunchKey::RefreshBuzzer()
{
	if (!BuzzerAudio)
	{
		return;
	}

	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const bool bDepartNotReady = IsDepartMode() && LatchedDepartHoldSeconds > 0.0f && !LatchedDepartReason.IsEmpty();
	const bool bLaunchUnsigned = !IsDepartMode() && !bTurned && Checklist && !Checklist->AreAllSigned();
	const bool bShouldBuzz = IsPressed() && (bLaunchUnsigned || bDepartNotReady) && BuzzerSound;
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

#undef LOCTEXT_NAMESPACE
