// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/LaunchKey.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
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
			return FText::Format(LOCTEXT("RefuseNotPreflight", "Launch refused: the key only turns during Pre-flight Checks (phase: {0})."),
				UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()));
		}

		return FText::GetEmpty();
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
}

FText ALaunchKey::GetUsePrompt() const
{
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const int32 Unsigned = Checklist ? Checklist->CountUnsigned() : 0;
	if (Unsigned <= 0)
	{
		return LOCTEXT("PromptAllSigned", "Launch");
	}

	return FText::Format(LOCTEXT("PromptUnsigned", "Launch with {0} unsigned ({1} s)"),
		FText::AsNumber(Unsigned), FText::AsNumber(FMath::RoundToInt(UnsignedHoldSeconds)));
}

float ALaunchKey::GetUseHoldSeconds() const
{
	// Read on both sides from the replicated lamps, so the local bar and the server's timer agree
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	return (!Checklist || Checklist->AreAllSigned()) ? AllSignedHoldSeconds : UnsignedHoldSeconds;
}

bool ALaunchKey::CanUse(const APlayerController* User) const
{
	return TTMLaunchKeyHelpers::GetLaunchRefusal(UMissionDirectorComponent::Get(this)).IsEmpty();
}

bool ALaunchKey::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const FText Refusal = TTMLaunchKeyHelpers::GetLaunchRefusal(UMissionDirectorComponent::Get(this));
	if (!Refusal.IsEmpty())
	{
		OutRefusal = FText::Format(LOCTEXT("RefusalWithPrefix", "[Mission] {0}"), Refusal);
		return false;
	}

	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	if (Checklist && !Checklist->AreAllSigned())
	{
		UE_LOG(LogPreflight, Log, TEXT("Launch key held by %s with %d unsigned: %.1f s and the buzzer."),
			*GetNameSafe(User ? User->PlayerState.Get() : nullptr), Checklist->CountUnsigned(), UnsignedHoldSeconds);
	}
	return true;
}

void ALaunchKey::OnUseCompleted(APlayerController* User)
{
	if (TryLaunch(User, this, TEXT("launch key")))
	{
		bTurned = true;
		RefreshMovingPart();
		ForceNetUpdate();
	}
}

void ALaunchKey::ResetForNewMission()
{
	bTurned = false;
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
	UE_LOG(LogPreflight, Log, TEXT("Launch (%s) by %s with %d unsigned: Pre-flight Checks ends."), Source,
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
	RefreshBuzzer();
}

void ALaunchKey::OnRep_Turned()
{
	RefreshMovingPart();
}

void ALaunchKey::RefreshBuzzer()
{
	if (!BuzzerAudio)
	{
		return;
	}

	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const bool bShouldBuzz = IsPressed() && !bTurned && Checklist && !Checklist->AreAllSigned() && BuzzerSound;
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
