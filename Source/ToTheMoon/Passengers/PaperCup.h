// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Physics/CargoCrate.h"
#include "PaperCup.generated.h"

/**
 *  A Gibby Fizz paper cup (Docs/PassengerRuns_Plan.md, stage 12): a light physics prop from the galley dispenser. Hold
 *  it and hold Use on a passenger to serve it ("Serve", 0.5 s); the cup is gone. It can be dropped, thrown and lost
 *  overboard like any prop. Not cargo: no UCargoItemComponent, never on a manifest, never dented. Every cup left
 *  anywhere is cleared at MissionStart (the passenger manifest).
 *
 *  Physics (physics-netcode's settings, set in the constructor; a Blueprint may tune them): 0.3 kg, linear damping 0.3,
 *  angular damping 1.0, max spin 540 deg/s, max speed 1500 cm/s, depenetration 150 cm/s, no hard impacts, CCD on.
 *  Mesh: SM_Galley_Cup (the engine cylinder if it is missing). BP_PaperCup adds PM_Crate (not loaded from C++).
 */
UCLASS()
class APaperCup : public ACargoCrate
{
	GENERATED_BODY()

public:

	APaperCup();

	/** Tag on every cup (also for Blueprint checks). */
	static const FName CupTag;
};
