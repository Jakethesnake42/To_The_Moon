// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/SoftObjectPtr.h"
#include "GrabRail.generated.h"

class USplineComponent;
class USplineMeshComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** A fixed rail-kit piece drawn on a grab rail (Art/FirstPlayable/README.md "EVA", the rail network). */
UENUM(BlueprintType)
enum class EGrabRailFittingPiece : uint8
{
	/** SM_GrabRail_TJunction: centred on the point, its 60 cm through-tube along this rail, the 30 cm branch to the side. */
	TJunction,
	/** SM_GrabRail_Corner90: starts at the point and turns 90 deg in the hull plane (bend radius 25 cm). */
	Corner90,
	/** SM_GrabRail_EndHoop: the closed hoop at a spur's end, pointing out of the rail. */
	EndHoop
};

/** Where a fitting sits along its rail. */
UENUM(BlueprintType)
enum class EGrabRailFittingAnchor : uint8
{
	/** DistanceCm along the spline from its first point. */
	Distance,
	/** The spline's first point (an end hoop there points backwards, away from the rail). */
	Start,
	/** The spline's last point. */
	End
};

/** One fitting on a rail. Cosmetic only: grabbing always follows the spline. */
USTRUCT(BlueprintType)
struct FGrabRailFitting
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fitting")
	EGrabRailFittingPiece Piece = EGrabRailFittingPiece::TJunction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fitting")
	EGrabRailFittingAnchor Anchor = EGrabRailFittingAnchor::Distance;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fitting", meta = (Units = "Centimeters", EditCondition = "Anchor == EGrabRailFittingAnchor::Distance"))
	float DistanceCm = 0.0f;

	/** Mirror the piece across the rail: the T's branch / the corner's turn goes to the spline's LEFT instead of its right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fitting")
	bool bOtherSide = false;
};

/**
 *  A grab rail on the hull (F6a, Docs/EVA_Plan.md "On a rail"): a spline the spacewalker climbs hand over hand in the
 *  EVA_Rail movement mode (UToTheMoonCharacterMovementComponent). Junctions are implicit: where two rails come within
 *  RailJunctionRadiusCm (EVA tuning) of each other, the branch closest to where the player looks wins.
 *
 *  Placing (editor-operator): draw the spline along the hull 12.5 cm off it (the spline is the tube's axis, where the
 *  hands go), with each spline point's UP vector pointing OUT of the hull (the spacewalker hangs on that side, and the
 *  rail's track and standoffs are drawn down the up vector onto the hull; Spline > point > Rotation, or "Set Up Vector").
 *  Rails do not collide (the hull does): the hull's outside needs Pawn-blocking collision. Level-placed only: a rail goes
 *  over the wire as its index in the per-world list (sorted by actor name, the same on every machine), so rails are not
 *  spawned at runtime. No replication, no tick. Any side.
 *
 *  Look (Art/FirstPlayable/README.md "EVA"): SM_GrabRail_Tube bent along the spline in pieces of at most TubePieceMaxCm,
 *  SM_GrabRail_Standoff every StandoffSpacingCm, and the Fittings (T junctions, 90 deg corners, end hoops). The meshes
 *  are soft defaults: until they are imported the rail draws the old cylinder placeholder. No collision on any of it.
 */
UCLASS()
class TOTHEMOON_API AGrabRail : public AActor
{
	GENERATED_BODY()

public:

	AGrabRail();

	USplineComponent* GetSpline() const { return Spline; }

	float GetLengthCm() const;
	bool IsClosedLoop() const;

	/** Distance along the rail of the point closest to WorldPoint (cm). */
	float FindDistanceClosestTo(const FVector& WorldPoint) const;

	/** World position / unit tangent / unit "out" (the spline's up) / unit side (the spline's right) at a distance. */
	FVector GetPointAt(float DistanceCm) const;
	FVector GetTangentAt(float DistanceCm) const;
	FVector GetOutAt(float DistanceCm) const;
	FVector GetSideAt(float DistanceCm) const;

	/** Wraps (closed loop) or clamps (open rail) a distance onto the rail. */
	float NormalizeDistance(float DistanceCm) const;

	/** World bounds of the rail (cached at BeginPlay), for quick culling. */
	const FBox& GetCachedBounds() const { return CachedBounds; }

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Rebuilds the look (the rail kit, or the cylinder placeholder) and the cached bounds. */
	void RebuildRail();

	/** The rail kit: tube pieces, standoffs and fittings. False (nothing built) when SM_GrabRail_Tube is not imported. */
	bool BuildKitLook();

	/** Destroys the kit's runtime components and clears the instanced meshes. */
	void ClearLook();

	/** Spline-local stretches along the rail that a fitting or a trim covers (the tube and standoffs skip them). */
	void GatherHiddenSpans(float Length, TArray<FVector2f>& OutSpans) const;

	/** Distance along the rail and direction sign (+1 along the spline, -1 against it) of a fitting. */
	void ResolveFitting(const FGrabRailFitting& Fitting, float Length, float& OutDistanceCm, float& OutSign) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rail")
	TObjectPtr<USplineComponent> Spline;

	/** Placeholder look while the rail kit is missing: cylinder segments along the spline (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rail")
	TObjectPtr<UInstancedStaticMeshComponent> RailMesh;

	/** The kit's standoffs (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rail")
	TObjectPtr<UInstancedStaticMeshComponent> StandoffMesh;

	/** Placeholder rail tube thickness (cm) and the length of one placeholder segment (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Look", meta = (ClampMin = "1"))
	float RailThicknessCm = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Look", meta = (ClampMin = "10"))
	float LookSegmentCm = 50.0f;

	// ---- The rail kit (Art/FirstPlayable/README.md "EVA") ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art")
	TSoftObjectPtr<UStaticMesh> TubeMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art")
	TSoftObjectPtr<UStaticMesh> StandoffMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art")
	TSoftObjectPtr<UStaticMesh> TJunctionMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art")
	TSoftObjectPtr<UStaticMesh> Corner90MeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art")
	TSoftObjectPtr<UStaticMesh> EndHoopMeshAsset;

	/** One standoff about every this far along the rail (cm). 100 keeps the whole network inside the tri budget. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art", meta = (ClampMin = "25", Units = "Centimeters"))
	float StandoffSpacingCm = 100.0f;

	/** The longest bent tube piece (cm); tighter bends are cut shorter automatically. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art", meta = (ClampMin = "10", Units = "Centimeters"))
	float TubePieceMaxCm = 100.0f;

	/** No tube or standoffs over the first / last this many cm, e.g. 30 where this rail is the branch of another rail's
	 *  T junction (the T's 30 cm branch draws that stretch). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art", meta = (ClampMin = "0", Units = "Centimeters"))
	float TubeTrimStartCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art", meta = (ClampMin = "0", Units = "Centimeters"))
	float TubeTrimEndCm = 0.0f;

	/** T junctions, corners and end hoops on this rail. The tube is not drawn where a T or a corner draws its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail|Art")
	TArray<FGrabRailFitting> Fittings;

private:

	/** Runtime-only kit components (never saved, rebuilt on construction and BeginPlay). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> TubePieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FittingPieces;

	FBox CachedBounds = FBox(ForceInit);
};
