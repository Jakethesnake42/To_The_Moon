// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PassengerPhysicsTypes.generated.h"

/**
 *  What a crew member is doing with a passenger (Docs/PassengerRuns_Plan.md, Decision 3). Set on the server through
 *  UToTheMoonCharacterMovementComponent::SetPassengerCarryMode; part of the predicted move like the crate carry speed.
 *  None = full speed, Leading = x0.85 (holding a hand), Carrying = x0.5 and no jump (over the shoulder), Dragging =
 *  leading a passenger who drags their feet (stage 13 Stubborn: x0.85 x their GetLeadSpeedMultiplier, 0.7). The movement
 *  component turns Leading into Dragging by itself on the server (callers only ever ask for Leading). 2 bits on the wire.
 */
UENUM()
enum class ETTMPassengerCarryMode : uint8
{
	None,
	Leading,
	Carrying,
	Dragging
};

/**
 *  Server-only ship motion events (AShipInteriorVolume::OnShipMotionImpulse), for things that are not physics bodies
 *  (passengers) to react to the fake ship motion. See the delegate's comment for Direction and Strength per kind.
 */
UENUM()
enum class EShipMotionImpulseKind : uint8
{
	/** One random jolt of the launch shake (aft push). */
	LaunchJolt,
	/** The docking brake: once when it starts, then at each of its (smaller) jolts. Push toward the nose. */
	DockingBrake,
	/** KickAllLoose during or right after a docking brake: the clamps closing. Sideways. */
	DockingClunk,
	/** Any other KickAllLoose (debug clunk, hard manoeuvres, lane wall bumps, later events). */
	Kick,
	/** F2 felt motion: a hard bank or throttle push (AShipInteriorVolume::NotifyPassengerSway). Standing passengers
	 *  stumble along Direction (downhill); seated and belted ones hold on. Never a fall. Strength = felt g / PassengerSwayG. */
	Sway,
	/** F4 asteroid hit (AShipInteriorVolume::KickAllLooseAs from UAsteroidFieldComponent). Direction = away from the impact
	 *  side, Strength as for Kick. Unbelted seated passengers are thrown; standing ones may fall, like a Kick. */
	RockHit,
	/** F4 near miss: a small sideways shove away from the rock. Standing passengers stumble, seated ones hold on. */
	NearMiss
};
