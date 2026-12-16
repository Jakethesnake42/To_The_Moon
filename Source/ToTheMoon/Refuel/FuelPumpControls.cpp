// Copyright Epic Games, Inc. All Rights Reserved.

#include "Refuel/FuelPumpControls.h"
#include "Refuel/RefuelComponent.h"
#include "Refuel/RefuelTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "FuelPumpControls"

namespace TTMPumpControlHelpers
{
	/** Why the pump controls can't be used right now (empty = they can). */
	FText GetPumpControlRefusal(const UObject* WorldContextObject)
	{
		const URefuelComponent* Refuel = URefuelComponent::Get(WorldContextObject);
		if (Refuel && Refuel->IsRefuelOpen())
		{
			return FText::GetEmpty();
		}
		if (Refuel && Refuel->IsRefuelClosed())
		{
			return LOCTEXT("RefusePumpClosed", "[Depot] The pump is closed: you've signed off this refuel.");
		}
		return LOCTEXT("RefusePumpNotOpen", "[Depot] The pump opens once you sign for your delivery.");
	}

	void PlayPumpControlSound(const AActor* Actor, USoundBase* Sound)
	{
		if (Actor && Sound && Actor->GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::PlaySoundAtLocation(Actor, Sound, Actor->GetActorLocation());
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Pump handle

AFuelPumpHandle::AFuelPumpHandle()
{
	// The lever pulls down while held
	MovingActiveRotation = FRotator(-35.0f, 0.0f, 0.0f);
	UseZone->SetBoxExtent(FVector(12.0f, 12.0f, 20.0f));
}

FText AFuelPumpHandle::GetUsePrompt() const
{
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	return (Refuel && Refuel->IsRefuelOpen()) ? LOCTEXT("PromptPump", "Pump") : FText::GetEmpty();
}

bool AFuelPumpHandle::CanUse(const APlayerController* User) const
{
	return TTMPumpControlHelpers::GetPumpControlRefusal(this).IsEmpty();
}

bool AFuelPumpHandle::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	OutRefusal = TTMPumpControlHelpers::GetPumpControlRefusal(this);
	return OutRefusal.IsEmpty();
}

bool AFuelPumpHandle::CanContinueUse(const APlayerController* User) const
{
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	return Refuel && Refuel->IsRefuelOpen();
}

void AFuelPumpHandle::OnPressedChanged()
{
	// Every machine: the clank on the pull. Server: the pump reacts now, not at the next 10 Hz tick.
	const bool bHeld = IsPressed();
	if (bHeld && !bWasHeld)
	{
		TTMPumpControlHelpers::PlayPumpControlSound(this, ClankSound);
	}
	bWasHeld = bHeld;

	if (IsServer())
	{
		if (URefuelComponent* Refuel = URefuelComponent::Get(this))
		{
			Refuel->NotifyPumpInputsChanged();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Handle clip

AFuelPumpClip::AFuelPumpClip()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	// The toggle arm flips over when clipped
	MovingActiveRotation = FRotator(0.0f, 0.0f, 60.0f);
	UseZone->SetBoxExtent(FVector(8.0f, 8.0f, 8.0f));
}

FText AFuelPumpClip::GetUsePrompt() const
{
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	if (!Refuel || !Refuel->IsRefuelOpen())
	{
		return FText::GetEmpty();
	}
	return Refuel->GetRefuelState().bClipped ? LOCTEXT("PromptUnclip", "Unclip the handle") : LOCTEXT("PromptClip", "Clip the handle");
}

bool AFuelPumpClip::CanUse(const APlayerController* User) const
{
	return TTMPumpControlHelpers::GetPumpControlRefusal(this).IsEmpty();
}

bool AFuelPumpClip::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	OutRefusal = TTMPumpControlHelpers::GetPumpControlRefusal(this);
	return OutRefusal.IsEmpty();
}

void AFuelPumpClip::OnUseCompleted(APlayerController* User)
{
	if (URefuelComponent* Refuel = URefuelComponent::Get(this))
	{
		Refuel->ToggleClip(User);
	}
}

bool AFuelPumpClip::IsMovingPartActive() const
{
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	return Refuel && Refuel->GetRefuelState().bClipped;
}

void AFuelPumpClip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Every machine: the arm and the click follow the replicated clip state (it lives on the refuel, not here)
	const bool bClipped = IsMovingPartActive();
	if (!bHaveShown || bClipped != bShownClipped)
	{
		if (bHaveShown)
		{
			TTMPumpControlHelpers::PlayPumpControlSound(this, ClickSound);
		}
		bShownClipped = bClipped;
		bHaveShown = true;
		RefreshMovingPart();
	}
}

#undef LOCTEXT_NAMESPACE
