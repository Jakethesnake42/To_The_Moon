// Copyright Epic Games, Inc. All Rights Reserved.

#include "Arrival/DeliverySignButton.h"
#include "Arrival/ArrivalTypes.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "DeliverySignButton"

namespace TTMSignButtonHelpers
{
	/** Why the button can't sign right now (empty = it can). */
	FText GetSignRefusal(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		if (!Director || !Director->IsMissionActive())
		{
			return LOCTEXT("RefuseNoMission", "Nothing to sign: no mission in progress.");
		}
		if (Director->GetCurrentPhase() != EMissionPhase::CargoUnload)
		{
			return FText::Format(LOCTEXT("RefuseNotUnload", "Nothing to sign for: deliveries are signed during {0} (phase: {1})."),
				Director->GetPhaseNameForRun(EMissionPhase::CargoUnload), Director->GetPhaseNameForRun(Director->GetCurrentPhase()));
		}
		const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(WorldContextObject);
		if (Delivery && !Delivery->IsUnloadOpen() && Delivery->GetReceipt().bFrozen)
		{
			// Stage 14b: signed in the Turnaround, which carries on until shore leave is done too
			return LOCTEXT("RefuseSigned", "The freight is already signed for.");
		}
		if (!Delivery || !Delivery->IsUnloadOpen())
		{
			return LOCTEXT("RefuseNotOpen", "Nothing to sign for: the delivery receipt is not open.");
		}
		return FText::GetEmpty();
	}
}

ADeliverySignButton::ADeliverySignButton()
{
	// The cap sinks a little while held
	MovingActiveOffset = FVector(0.0f, 0.0f, -1.5f);

	BuzzerAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("BuzzerAudio"));
	BuzzerAudio->SetupAttachment(Root);
	BuzzerAudio->bAutoActivate = false;
}

void ADeliverySignButton::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ADeliverySignButton, bHoldLatched);
	DOREPLIFETIME(ADeliverySignButton, LatchedHoldSeconds);
	DOREPLIFETIME(ADeliverySignButton, LatchedUndelivered);
}

int32 ADeliverySignButton::GetLiveUndelivered() const
{
	const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	return Delivery ? Delivery->CountStillToDeliver() : 0;
}

bool ADeliverySignButton::UsesLongHold() const
{
	return GetUseHoldSeconds() > AllDeliveredHoldSeconds;
}

int32 ADeliverySignButton::CountUndeliveredNow() const
{
	UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	return Delivery ? Delivery->RecountStillToDeliverNow() : 0;
}

FText ADeliverySignButton::GetUsePrompt() const
{
	// Only during Cargo Unload (the HUD shows no prompt for an empty text)
	if (!TTMSignButtonHelpers::GetSignRefusal(this).IsEmpty())
	{
		return FText::GetEmpty();
	}

	const int32 Undelivered = bHoldLatched ? LatchedUndelivered : GetLiveUndelivered();
	if (!UsesLongHold() || Undelivered <= 0)
	{
		return LOCTEXT("PromptAllDelivered", "Sign for delivery");
	}

	return FText::Format(LOCTEXT("PromptUndelivered", "Sign with {0} undelivered ({1} s)"),
		FText::AsNumber(Undelivered), FText::AsNumber(FMath::RoundToInt(UndeliveredHoldSeconds)));
}

float ADeliverySignButton::GetUseHoldSeconds() const
{
	// Read on both sides: the server's latched value while held (replicated), else live from the replicated receipt
	if (bHoldLatched && LatchedHoldSeconds > 0.0f)
	{
		return LatchedHoldSeconds;
	}
	return GetLiveUndelivered() > 0 ? UndeliveredHoldSeconds : AllDeliveredHoldSeconds;
}

bool ADeliverySignButton::CanUse(const APlayerController* User) const
{
	return TTMSignButtonHelpers::GetSignRefusal(this).IsEmpty();
}

bool ADeliverySignButton::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const FText Refusal = TTMSignButtonHelpers::GetSignRefusal(this);
	if (!Refusal.IsEmpty())
	{
		OutRefusal = FText::Format(LOCTEXT("RefusalWithPrefix", "[Mission] {0}"), Refusal);
		return false;
	}
	return true;
}

void ADeliverySignButton::OnUseStarted(APlayerController* User)
{
	// Server: the first hold counts the pad now (not the last 4 Hz sample) and latches the hold time until nobody
	// holds the button. The PC's hold timer reads GetUseHoldSeconds after OnUseStarted, so it gets the latched value.
	if (IsServer() && !IsPressed())
	{
		LatchedUndelivered = CountUndeliveredNow();
		LatchedHoldSeconds = LatchedUndelivered > 0 ? UndeliveredHoldSeconds : AllDeliveredHoldSeconds;
		bHoldLatched = true;
		UE_LOG(LogArrival, Log, TEXT("Sign button held by %s: %s (%.1f s%s)."), *GetNameSafe(User ? User->PlayerState.Get() : nullptr),
			LatchedUndelivered > 0 ? *FString::Printf(TEXT("%d undelivered"), LatchedUndelivered) : TEXT("all delivered"),
			LatchedHoldSeconds, LatchedUndelivered > 0 ? TEXT(", buzzer") : TEXT(""));
	}

	Super::OnUseStarted(User);
}

void ADeliverySignButton::OnUseCompleted(APlayerController* User)
{
	FString Message;
	UCargoDeliveryComponent::TrySignDelivery(User, this, TEXT("sign button"), Message);
	if (User && !Message.IsEmpty())
	{
		User->ClientMessage(Message);
	}
}

void ADeliverySignButton::ResetForNewMission()
{
	bHoldLatched = false;
	LatchedHoldSeconds = 0.0f;
	LatchedUndelivered = 0;
	RefreshBuzzer();
	ForceNetUpdate();
}

void ADeliverySignButton::OnPressedChanged()
{
	// Server: nobody holds it any more, so the next hold reads the tally again
	if (IsServer() && !IsPressed() && bHoldLatched)
	{
		bHoldLatched = false;
		LatchedHoldSeconds = 0.0f;
		LatchedUndelivered = 0;
		ForceNetUpdate();
	}
	RefreshBuzzer();
}

void ADeliverySignButton::OnRep_HoldLatch()
{
	RefreshBuzzer();
}

void ADeliverySignButton::RefreshBuzzer()
{
	if (!BuzzerAudio)
	{
		return;
	}

	const bool bShouldBuzz = IsPressed() && bHoldLatched && LatchedUndelivered > 0 && BuzzerSound;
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
