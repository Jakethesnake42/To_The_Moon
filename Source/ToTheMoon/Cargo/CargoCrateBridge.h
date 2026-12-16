// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 *  The only place the cargo code touches physics-netcode's ACargoCrate (Source/ToTheMoon/Physics/CargoCrate.h).
 *  Interface agreed in Docs/CargoBoarding_Plan.md: ResetToTransform(const FTransform&) and IsHeld().
 *  If that header is not in the module yet (built in parallel), a generic fallback is compiled instead:
 *  zero the root body's velocity and teleport; nothing is ever "held".
 */
namespace TTMCargoCrateBridge
{
	/** Server: releases any holders, zeroes velocity and teleports the crate. */
	void ResetCrate(AActor* Crate, const FTransform& Transform);

	/** True if a player is holding the crate. */
	bool IsCrateHeld(const AActor* Crate);

	/** True if this build talks to ACargoCrate (false = generic fallback). For logs. */
	bool UsesCargoCrateClass();
}
