// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UObject;

/**
 *  physics-netcode's only reads of gameplay-coder's F6a state (Docs/EVA_Plan.md, "F6a build split and interface"): the
 *  airlock (AEvaAirlock: hatch open, hatch plane, room volume, set-down spot) and the suit (UEvaSuitComponent). One file,
 *  so an API change on their side is one fix here. Any side unless marked; every machine reads the same replicated state.
 *  The airlock is cached per world (UEvaWorldSubsystem), so these are cheap enough to call every move.
 */
namespace TTMEvaAccess
{
	/** The level's airlock hatch: its centre, the unit vector out of the ship through it, and whether it is open. False
	 *  without an airlock. */
	bool GetHatch(const UObject* WorldContextObject, FVector& OutCentre, FVector& OutOutwardNormal, bool& bOutOpen);

	/** Ship layout pass (the hold is the airlock): the airlock's outer hatch is the rear cargo door
	 *  (AEvaAirlock::GetOuterDoor). GetHatch always gives AEvaAirlock::GetHatchPlane, which is then the rear door's plane. */
	bool IsHatchOnRearDoor(const UObject* WorldContextObject);

	/** The hold has no air (AEvaAirlock::IsHoldVented, i.e. AHoldDoor::IsAirlockVented). No draft and no hold leak then:
	 *  there is no air to move. */
	bool IsHoldVented(const UObject* WorldContextObject);

	/** The hold is the airlock and its inner door (bulkhead A) is sealed: a draft through the rear door moves only the hold. */
	bool IsHoldSealedOff(const UObject* WorldContextObject);

	/** Is WorldPoint inside the airlock room's volume? False without an airlock. */
	bool IsInAirlockRoom(const UObject* WorldContextObject, const FVector& WorldPoint);

	/** Where a pawn is set down inside the room (capsule centre). False without an airlock. */
	bool GetInsideSetDownLocation(const UObject* WorldContextObject, int32 Slot, FVector& OutLocation);

	/** Is this character wearing a suit (replicated)? False without the suit component. */
	bool IsSuited(const AActor* Character);

	/** The suit's walk speed factor while suited (the airlock tuning's 0.8), or Fallback when the component can't say. */
	float GetSuitedWalkMultiplier(const AActor* Character, float Fallback);
}
