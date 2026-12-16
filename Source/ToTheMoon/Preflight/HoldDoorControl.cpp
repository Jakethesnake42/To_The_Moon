// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/HoldDoorControl.h"
#include "Preflight/HoldDoor.h"
#include "Preflight/PreflightTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

#define LOCTEXT_NAMESPACE "HoldDoorControl"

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

	if (ControlRole == EHoldDoorControlRole::LatchLever)
	{
		return Door->IsLatched() ? LOCTEXT("PromptUnlatch", "Unlatch cargo door") : LOCTEXT("PromptLatch", "Latch cargo door");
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
	if (ControlRole == EHoldDoorControlRole::LatchLever)
	{
		bDone = Door->SetLatched(!Door->IsLatched(), Refusal);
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
