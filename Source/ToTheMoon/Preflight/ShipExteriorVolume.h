// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Preflight/LaunchSequenceTypes.h"
#include "ShipExteriorVolume.generated.h"

class UArrowComponent;
class UBoxComponent;
class AHoldDoor;

/**
 *  The space just outside the cargo doorway (Docs/PreflightChecks_Plan.md, "Lost overboard"). Place one per cargo door,
 *  rotated so its arrow (actor +X) points OUT of the ship, with OverboardBox covering the opening and about 3 m deep,
 *  entirely outside the bulkhead (nothing inside the hold may be in it).
 *   - OverboardBox: during flight (Launch to In-flight Events) the launch sequence (server, 4 Hz) removes any cargo item
 *     (manifest crate, cart, nozzle) whose centre enters it or passes through it since the last check: lost overboard.
 *   - PawnBlocker: a thin wall at the doorway's outer face (OverboardBox's inner face) that blocks only pawns, switched
 *     on while the ship is in space so nobody walks out of the door. Crates and Use traces pass through it.
 *   - Door: the AHoldDoor of this doorway (draft centre). Empty = the first AHoldDoor in the level.
 *   - LaunchTuning: this ship's launch sequence timing and kicks (cart, door pop, shifted distance).
 *
 *  Not replicated: level data. Every machine switches PawnBlocker from the launch sequence's replicated state.
 *  No collision except PawnBlocker (pawns only, while in space).
 */
UCLASS()
class AShipExteriorVolume : public AActor
{
	GENERATED_BODY()

public:

	AShipExteriorVolume();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** The first exterior volume in the world, or null. Any side. */
	static AShipExteriorVolume* FindFirst(const UObject* WorldContextObject);

	/** Any side: is the point inside OverboardBox? */
	bool ContainsPoint(const FVector& WorldPoint) const;

	/** Any side: does the segment Start-End touch OverboardBox (catches a fast crate that skipped through between checks)? */
	bool DoesSegmentTouch(const FVector& Start, const FVector& End) const;

	/** Unit vector out of the ship through the doorway (actor +X). */
	FVector GetOutwardDirection() const;

	/** The doorway centre for the draft: the door's shut leaf, else OverboardBox's inner face. */
	FVector GetDoorwayCentre() const;

	/** The door of this doorway (the Door property, else the first AHoldDoor in the level). */
	AHoldDoor* GetDoor() const;

	/** Any side, local: turns the pawn wall on (ship in space) or off (docked). */
	void SetPawnBlockerEnabled(bool bEnabled);

	/** Where a pawn stands relative to the pawn wall (checked before the wall turns on). */
	enum class EPawnDoorwayClearance : uint8
	{
		/** Not touching the wall, not in the overboard box. */
		Clear,
		/** Overlaps the wall from the ship side: step it inward to OutSafeLocation. */
		InDoorway,
		/** Past the wall's middle or in the overboard box: the wall would push it out into space. */
		Outside
	};

	/**
	 *  Any side: would the pawn wall push this upright capsule (centre, radius, half height) out of the ship if it turned
	 *  on now? For InDoorway, OutSafeLocation is the same spot stepped inward until the capsule clears the wall (+2 cm).
	 */
	EPawnDoorwayClearance GetPawnClearance(const FVector& PawnLocation, float CapsuleRadius, float CapsuleHalfHeight, FVector& OutSafeLocation) const;

	bool IsPawnBlockerEnabled() const { return bPawnBlockerEnabled; }

	const FLaunchSequenceTuning& GetLaunchTuning() const { return LaunchTuning; }

protected:

	virtual void BeginPlay() override;

	/** Lost-overboard box (no collision; queried by the launch sequence). Root. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exterior")
	TObjectPtr<UBoxComponent> OverboardBox;

	/** Blocks pawns only, while the ship is in space. Fitted to OverboardBox's inner face when bFitPawnBlockerToBox. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exterior")
	TObjectPtr<UBoxComponent> PawnBlocker;

#if WITH_EDITORONLY_DATA
	/** Points out of the ship. */
	UPROPERTY(VisibleAnywhere, Category = "Exterior")
	TObjectPtr<UArrowComponent> OutwardArrow;
#endif

	/** Keep PawnBlocker on OverboardBox's inner face, as wide and tall as the box (turn off to size it by hand). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	bool bFitPawnBlockerToBox = true;

	/** Half thickness of the fitted pawn wall (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior", meta = (ClampMin = "1", Units = "Centimeters", EditCondition = "bFitPawnBlockerToBox"))
	float PawnBlockerHalfThicknessCm = 5.0f;

	/** The door of this doorway. Empty = the first AHoldDoor in the level. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Exterior")
	TObjectPtr<AHoldDoor> Door;

	/** Launch sequence timing and kicks for this ship (placeholders). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch Sequence")
	FLaunchSequenceTuning LaunchTuning;

private:

	void FitPawnBlocker();

	bool bPawnBlockerEnabled = false;
};
