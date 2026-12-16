// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HoldVolume.generated.h"

class UBoxComponent;

/**
 *  The ship's cargo hold, as a box placed in the level (scale or set the box extent to cover the hold
 *  interior, starting about 0.3 m inside the door, floor to about 3 m). Rotation is supported.
 *
 *  No collision and no overlap events: the cargo manifest (server) asks ContainsPoint on a timer.
 *  Not replicated: it is level data, the same on every machine.
 */
UCLASS()
class AHoldVolume : public AActor
{
	GENERATED_BODY()

public:

	AHoldVolume();

	/** True if the world point is inside the hold box. */
	bool ContainsPoint(const FVector& WorldPoint) const;

	/** A spot on the hold's centre line for debug teleports (CargoToHold): Slot 0..NumSlots-1 spread along the box's long axis, 1 m above the floor. */
	FTransform GetDebugDropTransform(int32 Slot, int32 NumSlots) const;

	UBoxComponent* GetHoldBox() const { return HoldBox; }

private:

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<UBoxComponent> HoldBox;
};
