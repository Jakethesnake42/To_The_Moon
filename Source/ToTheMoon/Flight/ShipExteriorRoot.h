// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Flight/TaxiRoute.h"
#include "ShipExteriorRoot.generated.h"

class USceneComponent;
class UArrowComponent;
class UShipNavComponent;
class UStaticMesh;
struct FShipNavNetState;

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
 *   - Ground (Earth launch E1, tag ShipExterior_Ground, or GroundActors): the airfield (tarmac, the taxi line, the stop
 *     bar, trees, the gate deck). Placed where it stands with the ship parked at the gate; drawn by the inverse of the
 *     nav's 2D ground pose (GroundX/Y/HeadingDeg) about GroundContactPointCm (the mains on the apron). At rest (pose 0)
 *     nothing moves, so the gate deck can be walkable at the gate. Visibility and collision are ULaunchSequenceComponent's
 *     exterior switch (HomeDock: shown, collision on; Ground: shown, no collision; Space/Depot: hidden): this root only
 *     moves them. The taxi line comes from an ATaxiRoute in the level, else FShipTaxiRoute::MakeDefault().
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
	static const FName GroundTag;

	// ---- Earth launch E1: the ground layer (any side) ----

	/** The taxi line in the field frame (from the level's ATaxiRoute, else the default E2 layout). Built once. */
	const FShipTaxiRoute& GetTaxiRoute() const;

	/** The level has an airfield: ground layer actors or an ATaxiRoute. The nav only taxis then. */
	bool HasGroundField() const { return GroundLayer.Num() > 0 || bHasRouteActor; }

	int32 GetGroundLayerCount() const { return GroundLayer.Num(); }

	/** Where the mains touch the apron with the ship parked at the gate, in the pivot's frame (cm). */
	FVector GetGroundContactPointCm() const { return GroundContactPointCm; }

	/** The ground layer's move (pivot frame -> pivot frame) for a ground pose (m, m, deg): the field turned and slid the
	 *  other way about the contact point. Identity at the gate. Earth launch E4: AltitudeM lifts the mains off the field and
	 *  PitchDeg (nose up) tips it about the contact point (the mains: the tail goes down on the rotate). */
	FTransform ComputeGroundLayerTransform(float GroundXM, float GroundYM, float GroundHeadingDeg, float AltitudeM = 0.0f, float PitchDeg = 0.0f) const;

	/** The ship's nose-up the ground layer is drawn with for this state (deg): the pitch on the roll, in the climb and in
	 *  the ascent that follows; 0 otherwise. */
	static float GetGroundLayerPitchDeg(const FShipNavNetState& State);

	/** The last ground layer move applied this frame (for the tests and the debug draw). */
	const FTransform& GetAppliedGroundLayerTransform() const { return LastGround; }

	/** A field point (m, field frame; Z cm above the apron) in world space with the ship at the gate (rest), and back. */
	FVector FieldToRestWorld(const FVector2D& FieldM, float HeightCm = 0.0f) const;
	FVector2D RestWorldToField(const FVector& World) const;

	/**
	 *  Debug and headless tests (not for shipped levels): spawns a gray-box airfield in the ground layer (grass, apron,
	 *  taxiway A, runway 27, the taxi line dashes, the red stop bar, the tower and tree cubes; /Engine/BasicShapes cubes,
	 *  no collision, tagged ShipExterior_Ground) laid out as the E2 art. Returns the number of actors (0 if there already is
	 *  one, or the engine cube is missing).
	 */
	int32 SpawnGrayBoxField();

	// ---- Earth launch E3: edge posts and the tarmac (any side; the nav checks them on the server) ----

	/** Edge posts: ground layer actors showing SM_Field_EdgePost, or tagged EdgePostTag (the gray box). */
	static const FName EdgePostTag;

	/** The edge posts, in a fixed order (by their field position) that is the same on every machine. */
	int32 GetEdgePostCount() const;

	/** Where post Index stands (m, field frame); zero for a bad index. */
	FVector2D GetEdgePostFieldM(int32 Index) const;

	/** Draws post Index knocked over (SM_Field_EdgePost_Down; a gray-box post turns red) or standing again. */
	void SetEdgePostKnocked(int32 Index, bool bKnocked);

	/** A field point (m) is on the tarmac (TarmacRectsM; with none, everywhere is). */
	bool IsOnTarmac(const FVector2D& FieldM) const;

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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior|Ground")
	TArray<TObjectPtr<AActor>> GroundActors;

	/** Earth launch E1: where the main gear touches the apron with the ship parked at the gate, in this pivot's frame (cm).
	 *  The ground pose turns the field about this point. Default: the mains at HF X 9 m (E2 gear), the apron 2.2 m under
	 *  the hold floor (GD_H), with the pivot at its default HF (15, 0, 1.85) m: (-600, 0, -405). Move the pivot, change it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior|Ground")
	FVector GroundContactPointCm = FVector(-600.0, 0.0, -405.0);

	/** The taxi line (optional; else the first ATaxiRoute in the level, else the default E2 line). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior|Ground")
	TObjectPtr<ATaxiRoute> TaxiRouteActor;

	/** Earth launch E3: the tarmac in the field frame (m; axis-aligned boxes): off all of them a wheel is on the grass.
	 *  Defaults are the E2 layout: the apron, taxiway A, runway 27. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior|Ground")
	TArray<FBox2D> TarmacRectsM;

	/** Earth launch E3: what a knocked-over edge post shows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior|Ground")
	TObjectPtr<UStaticMesh> EdgePostDownMesh;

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
	void AddToLayer(TArray<FExteriorLayerActor>& Layer, AActor* Actor, const TCHAR* LayerName, TSet<AActor*>& Seen, bool bWarnCollision = true);
	void ApplyLayer(const TArray<FExteriorLayerActor>& Layer, const FTransform& LayerTransform) const;

	TArray<FExteriorLayerActor> FarLayer;
	TArray<FExteriorLayerActor> NearLayer;
	TArray<FExteriorLayerActor> DestinationLayer;
	TArray<FExteriorLayerActor> GateLayer;
	TArray<FExteriorLayerActor> GroundLayer;

	/** Earth launch E1: the taxi line (built lazily from the level) and the ground layer's last move. */
	void BuildTaxiRoute() const;
	void DrawGroundDebug(const FTransform& LayerMove) const;
	mutable FShipTaxiRoute TaxiRoute;
	mutable bool bTaxiRouteBuilt = false;
	mutable bool bHasRouteActor = false;
	bool bGrayBoxSpawned = false;
	FTransform LastGround;

	/** Earth launch E3: the edge posts (built lazily from the ground layer). */
	struct FEdgePost
	{
		TWeakObjectPtr<AActor> Actor;
		FVector2D FieldM = FVector2D::ZeroVector;
		TWeakObjectPtr<UStaticMesh> StandingMesh;
		bool bKnocked = false;
	};
	void BuildEdgePosts() const;
	mutable TArray<FEdgePost> EdgePosts;
	mutable bool bEdgePostsBuilt = false;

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
