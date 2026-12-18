// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShipExteriorRoot.generated.h"

class USceneComponent;
class UArrowComponent;
class UShipNavComponent;

/**
 *  "The outside moves, the ship doesn't" (Docs/ShipFlightDamage_Plan.md, "The key decision", point 2; stage F1).
 *  Place one per level at the ship's pivot (the middle of the cabin), X axis (the arrow) toward the nose, Z up.
 *  It never moves itself. Every frame, on every machine, it re-places the exterior actors around the still ship from the
 *  replicated nav state (UShipNavComponent::GetRenderState), in three layers:
 *   - Far (tag ShipExterior_Far, or FarActors): sky sphere, stars, planets, sun. Rotate only (inverse attitude): they
 *     are "infinitely" far, so sideways moves and distance don't shift them.
 *   - Near (tag ShipExterior_Near, or NearActors): things in the lane (later hazards, route markers). Full inverse of the
 *     nav pose: rotation and translation (route metres x NavToWorldScale). Placed where they are at the home pad.
 *   - Destination (tag ShipExterior_Destination, or DestinationActors): the station model. Placed (in the editor) where
 *     it stands when the ship is docked; in flight it is drawn at the nav's dock stop ahead, shrunk to keep its apparent
 *     size when farther than DestinationMaxDrawDistanceCm.
 *   - Gate (F7, tag ShipExterior_Gate, or GateActors): the approach gate beacons. Placed in the same docked frame as the
 *     destination; each one is drawn life size when near and pulled in and shrunk on its own line of sight when far
 *     (so it stays inside the starfield sphere). Shown only in the docking approach and turnaround.
 *  F7: the destination and the gate are placed where they stand when the ship is docked TAIL-FIRST (DestinationDockedYawDeg
 *  180: SM_Depot_Berth at the ship exterior transform). During the back-in the destination is always drawn full size.
 *  Layer actors keep their other tags: the launch sequence still hides ShipExterior_Space actors on the pad and at the
 *  depot. Moved actors must have no collision (they are scenery) and Movable mobility (set at BeginPlay if not).
 *  Not replicated: each machine computes the same transforms from the same replicated state.
 */
UCLASS()
class TOTHEMOON_API AShipExteriorRoot : public AActor
{
	GENERATED_BODY()

public:

	AShipExteriorRoot();

	/** The first exterior root in the world, or null. Any side. */
	static AShipExteriorRoot* Get(const UObject* WorldContextObject);

	/** The ship's frame at rest (X nose, Y right, Z up) in world space. Any side. */
	FTransform GetShipPivotTransform() const;

	/** World cm per nav metre for the Near layer (the asteroid field draws with the same scale). Any side. */
	float GetNavToWorldScale() const { return NavToWorldScale; }

	static const FName FarTag;
	static const FName NearTag;
	static const FName DestinationTag;
	static const FName GateTag;

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Exterior")
	TObjectPtr<USceneComponent> Pivot;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> NoseArrow;
#endif

	/** World cm per nav metre for Near and Destination layers (100 = life size). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior", meta = (ClampMin = "0.01"))
	float NavToWorldScale = 100.0f;

	/** The destination is never drawn farther than this (cm) from the pivot; beyond it, it is pulled in and shrunk by the
	 *  same ratio (same apparent size). Keep it inside the starfield sphere (50 m radius in the test levels), or the
	 *  sphere hides it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior", meta = (ClampMin = "100"))
	float DestinationMaxDrawDistanceCm = 3500.0f;

	/** Extra actors per layer (besides the tagged ones). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	TArray<TObjectPtr<AActor>> FarActors;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	TArray<TObjectPtr<AActor>> NearActors;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	TArray<TObjectPtr<AActor>> DestinationActors;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	TArray<TObjectPtr<AActor>> GateActors;

	/** F7: the ship's yaw (deg, route frame) when docked; the destination and gate actors are placed for it. 180 = the ship
	 *  backs in tail-first (the F7 berth). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	float DestinationDockedYawDeg = 180.0f;

	/** Also gather actors tagged ShipExterior_Far / _Near / _Destination at BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	bool bGatherTaggedActors = true;

	/** Turn Static layer actors Movable at BeginPlay (logged). Set them Movable in the level anyway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior")
	bool bMakeLayerActorsMovable = true;

private:

	struct FExteriorLayerActor
	{
		TWeakObjectPtr<AActor> Actor;
		FTransform RestRelative;
	};

	void GatherLayers();
	void AddToLayer(TArray<FExteriorLayerActor>& Layer, AActor* Actor, const TCHAR* LayerName, TSet<AActor*>& Seen);
	void ApplyLayer(const TArray<FExteriorLayerActor>& Layer, const FTransform& LayerTransform) const;

	TArray<FExteriorLayerActor> FarLayer;
	TArray<FExteriorLayerActor> NearLayer;
	TArray<FExteriorLayerActor> DestinationLayer;
	TArray<FExteriorLayerActor> GateLayer;

	/** F7: draws the gate layer (each actor on its own) and shows or hides it. */
	void ApplyGateLayer(const FTransform& DockedFrame, bool bShow);
	bool bGateShown = true;

	FTransform RestPivot;
	bool bTickPrerequisiteSet = false;

	/** Last applied layer transforms: nothing is moved again while the ship rests. */
	FTransform LastFar;
	FTransform LastNear;
	FTransform LastDestination;
	bool bAppliedOnce = false;
};
