// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/HoldDoorControl.h"
#include "Preflight/HoldDoor.h"
#include "Preflight/PreflightTypes.h"
#include "EVA/EvaAirlock.h"
#include "Flight/ShipNavComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

#define LOCTEXT_NAMESPACE "HoldDoorControl"

namespace TTMHoldDoorControlLocal
{
	/** Ship layout L2 (Docs/ShipLayout_Plan.md section 5, "The door's own controls in Flight"): the ship is in space (Ascent,
	 *  Flight or Docking) and the level's airlock uses this door as its outer hatch. Then the CYCLE panels own the door:
	 *  the button only shuts it and the lever only latches. On the pad and at the depot both work as before. Any side
	 *  (replicated nav mode), so the prompt matches the server. */
	AEvaAirlock* HoldDoorCtrlFlightAirlock(const UObject* WorldContext, const AHoldDoor* Door)
	{
		AEvaAirlock* Airlock = Door ? AEvaAirlock::Get(WorldContext) : nullptr;
		if (!Airlock || Airlock->GetOuterDoor() != Door)
		{
			return nullptr;
		}
		const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContext);
		const EShipNavMode Mode = Nav ? Nav->GetNavMode() : EShipNavMode::Parked;
		// Earth launch E4: the climb counts (the door at a kilometre up); the takeoff roll does not (still on the runway)
		const bool bInSpace = Mode == EShipNavMode::Ascent || Mode == EShipNavMode::Climb || Mode == EShipNavMode::Flight
			|| Mode == EShipNavMode::Docking;
		return bInSpace ? Airlock : nullptr;
	}
}

AHoldDoorControl::AHoldDoorControl()
{
	// Door button: the cap sinks while pressed. Latch lever: set MovingActiveRotation on the Blueprint instead.
	MovingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.2f));
	MovingActiveOffset = FVector(0.0f, 0.0f, -1.5f);
}

void AHoldDoorControl::BeginPlay()
{
	if (ControlRole == EHoldDoorControlRole::LatchLever)
	{
		// A lever shows the latch, not the press: no sinking offset (placeholder throw angle, tune on the Blueprint)
		MovingActiveOffset = FVector::ZeroVector;
		if (MovingActiveRotation.IsNearlyZero())
		{
			MovingActiveRotation = FRotator(-60.0f, 0.0f, 0.0f);
		}
	}

	Super::BeginPlay();

	if (Door)
	{
		DoorChangedHandle = Door->OnDoorStateChanged.AddUObject(this, &AHoldDoorControl::HandleDoorStateChanged);
	}
	else
	{
		UE_LOG(LogPreflight, Warning, TEXT("%s has no Door set: pick the placed AHoldDoor on the instance."), *GetName());
	}
}

void AHoldDoorControl::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Door && DoorChangedHandle.IsValid())
	{
		Door->OnDoorStateChanged.Remove(DoorChangedHandle);
	}
	DoorChangedHandle.Reset();

	Super::EndPlay(EndPlayReason);
}

void AHoldDoorControl::HandleDoorStateChanged(AHoldDoor* ChangedDoor)
{
	RefreshMovingPart();
}

bool AHoldDoorControl::IsMovingPartActive() const
{
	if (ControlRole == EHoldDoorControlRole::LatchLever)
	{
		return Door && Door->IsLatched();
	}
	return Super::IsMovingPartActive();
}

FText AHoldDoorControl::GetUsePrompt() const
{
	if (!Door)
	{
		return LOCTEXT("PromptNoDoor", "Cargo door (not connected)");
	}

	const bool bFlightRules = TTMHoldDoorControlLocal::HoldDoorCtrlFlightAirlock(this, Door) != nullptr;
	if (ControlRole == EHoldDoorControlRole::LatchLever)
	{
		if (bFlightRules && Door->IsLatched())
		{
			return LOCTEXT("PromptLatchedFlight", "Cargo door latch (stays on in flight)");
		}
		return Door->IsLatched() ? LOCTEXT("PromptUnlatch", "Unlatch cargo door") : LOCTEXT("PromptLatch", "Latch cargo door");
	}

	if (bFlightRules && Door->IsClosingOrClosed())
	{
		return LOCTEXT("PromptCycleOpens", "Cargo door (in flight, CYCLE opens it)");
	}
	if (Door->IsLatched())
	{
		return LOCTEXT("PromptLatched", "Cargo door (latched)");
	}
	return Door->IsClosingOrClosed() ? LOCTEXT("PromptOpen", "Open cargo door") : LOCTEXT("PromptShut", "Shut cargo door");
}

float AHoldDoorControl::GetUseHoldSeconds() const
{
	return ControlRole == EHoldDoorControlRole::LatchLever ? LatchHoldSeconds : 0.0f;
}

bool AHoldDoorControl::CanUse(const APlayerController* User) const
{
	return Door != nullptr;
}

bool AHoldDoorControl::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!Door)
	{
		OutRefusal = LOCTEXT("RefuseNoDoor", "[Ship] This control is not connected to a door.");
		return false;
	}

	// In flight the CYCLE panels own the door: the button only shuts it, the lever only latches (checked again at the end)
	if (TTMHoldDoorControlLocal::HoldDoorCtrlFlightAirlock(this, Door))
	{
		if (ControlRole == EHoldDoorControlRole::DoorButton && Door->IsClosingOrClosed())
		{
			OutRefusal = LOCTEXT("RefuseOpenInFlight", "[Ship] Use CYCLE to open the door in flight.");
			return false;
		}
		if (ControlRole == EHoldDoorControlRole::LatchLever && Door->IsLatched())
		{
			OutRefusal = LOCTEXT("RefuseUnlatchInFlight", "[Ship] The latch stays on in flight. Use CYCLE to open the door.");
			return false;
		}
	}

	if (ControlRole == EHoldDoorControlRole::DoorButton && Door->IsLatched())
	{
		OutRefusal = LOCTEXT("RefuseLatched", "[Ship] Cargo door is latched: unlatch first.");
		return false;
	}

	// Throwing the latch: checked up front so nobody holds 1.5 s for nothing (checked again at the end)
	if (ControlRole == EHoldDoorControlRole::LatchLever && !Door->IsLatched() && !Door->IsFullyClosed())
	{
		OutRefusal = LOCTEXT("RefuseNotShut", "[Ship] The latch only goes on a shut door: shut the cargo door first.");
		return false;
	}

	return true;
}

void AHoldDoorControl::OnUseCompleted(APlayerController* User)
{
	if (!Door)
	{
		return;
	}

	FText Refusal;
	bool bDone = false;
	AEvaAirlock* FlightAirlock = TTMHoldDoorControlLocal::HoldDoorCtrlFlightAirlock(this, Door);
	if (FlightAirlock && !CanStartUse(User, Refusal))
	{
		// The door or the nav mode changed during the press: the flight rules again
		bDone = false;
	}
	else if (ControlRole == EHoldDoorControlRole::LatchLever)
	{
		bDone = Door->SetLatched(!Door->IsLatched(), Refusal);
	}
	else if (FlightAirlock && FlightAirlock->IsHatchOpen())
	{
		// The airlock opened it: shutting it is the CYCLE in (shut, latch, repressurise), with the CYCLE's own rules
		// (nobody in the doorway, no clipped line out past it)
		bDone = FlightAirlock->ServerPressCycle(User, Refusal);
	}
	else
	{
		bDone = Door->ToggleDoor(Refusal);
	}

	if (!bDone)
	{
		TellUser(User, Refusal);
	}
	else
	{
		UE_LOG(LogPreflight, Log, TEXT("%s used by %s."), *GetName(), *GetNameSafe(User ? User->PlayerState.Get() : nullptr));
	}

	RefreshMovingPart();
}

#undef LOCTEXT_NAMESPACE
