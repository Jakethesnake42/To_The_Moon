// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeliveryZone.generated.h"

class UBoxComponent;

/**
 *  The delivery pad at the destination depot (Docs/ArrivalUnload_Plan.md, Decision 5), as a box placed in the level:
 *  about 4 x 4 m and 3 m tall, 6-8 m from the cargo door on the depot berth, box bottom on the pad floor. Rotation is
 *  supported. More than one may be placed; a crate counts if its centre is inside any of them.
 *
 *  No collision and no overlap events: the cargo delivery (server) asks ContainsPoint on a timer.
 *  Not replicated: level data, the same on every machine. Built like AHoldVolume.
 */
UCLASS()
class ADeliveryZone : public AActor
{
	GENERATED_BODY()

public:

	ADeliveryZone();

	/** True if the world point is inside the zone box. */
	bool ContainsPoint(const FVector& WorldPoint) const;

	/** A spot on the pad for debug teleports (CargoToZone): Slot 0..NumSlots-1 on a grid over the middle of the box,
	 *  100 cm above its floor. */
	FTransform GetDebugDropTransform(int32 Slot, int32 NumSlots) const;

	UBoxComponent* GetZoneBox() const { return ZoneBox; }

private:

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UBoxComponent> ZoneBox;
};
