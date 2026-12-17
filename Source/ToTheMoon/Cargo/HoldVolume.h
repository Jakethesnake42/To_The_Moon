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
 *
 *  The passengers' LUGGAGE rack is a hold volume too (a bag inside it is aboard and stowed). Ship layout section 18: the
 *  rack stands in the hold, so tick bLuggageRack on the rack's volume: a bag racked there is secured (it never counts
 *  toward the airlock's LOOSE CARGO), while a bag on the hold floor, inside the big hold volume only, stays loose.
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

	/** This volume is the LUGGAGE rack (set on the placed rack volume). */
	bool IsLuggageRack() const { return bLuggageRack; }

	/** Any side: is the point inside any luggage rack volume in the world? */
	static bool IsInLuggageRack(const UObject* WorldContextObject, const FVector& WorldPoint);

	/** Any side: is Actor a passenger's bag (a cargo item of a luggage crate type) with its centre on a luggage rack?
	 *  Racked bags count as secured: never LOOSE CARGO, never pulled into a hull hole. */
	static bool IsRackedBag(const AActor* Actor);

protected:

	/** On = this box is the LUGGAGE rack: bags inside count as racked (secured, never LOOSE CARGO). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Cargo")
	bool bLuggageRack = false;

private:

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<UBoxComponent> HoldBox;
};
