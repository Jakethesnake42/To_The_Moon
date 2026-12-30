// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "AsteroidFieldActor.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
class UNiagaraSystem;
class UAsteroidFieldComponent;
class USceneComponent;

/**
 *  Draws the asteroid field on one machine (Docs/ShipFlightDamage_Plan.md F4.2 "Drawing"; art in
 *  Docs/Art/AsteroidField_Brief.md). Spawned locally by UAsteroidFieldComponent on every machine that renders (never
 *  replicated, never placed). Shown only while the field has live rocks in Flight.
 *
 *  It stands at the exterior root's pivot (the still ship's frame: X nose, Y right, Z up) and places one instance per rock
 *  in that frame every frame, from the field's rocks at the ServerTime of the nav render state and the draw attitude the
 *  exterior root uses (so the sky and the rocks turn together). One UInstancedStaticMeshComponent per mesh and material,
 *  no collision, no shadows. Rocks outside DrawBehindM..DrawAheadM along the route are hidden (scale 0).
 *
 *  The starfield sphere (50 m radius in the test levels) hides anything beyond it, so rocks whose far side is farther than
 *  TrueDistanceCm are pulled in along their line of sight and shrunk by the same ratio (the same apparent size, the same
 *  order in depth), never past MaxDrawDistanceCm. Rocks near the hull are drawn true to size.
 *
 *  Meshes (brief "Names, sizes and pivots"): SM_Asteroid_<Small|Medium|Large>_0<1-3>, pivot at the centre, scale 1 = the
 *  default hit radius (150 / 400 / 1000 cm), so a rock is scaled by hit radius / authored radius. Hazard rocks on
 *  MI_Palette_Rock (rim; falls back to MI_Palette), decor = the large meshes on MI_Palette, scale 0.8-4. Junk = the F3
 *  windshield meshes SM_Zone_Junk_<Tray|Tape|Foil> at scale 1, their windshield pivot cancelled with the bounds origin.
 *  Missing meshes fall back to the engine sphere (rocks, scaled by bounds) or cube (junk).
 */
UCLASS(NotPlaceable, Transient)
class TOTHEMOON_API AAsteroidFieldActor : public AActor
{
	GENERATED_BODY()

public:

	AAsteroidFieldActor();

	void SetField(UAsteroidFieldComponent* InField);

	virtual void Tick(float DeltaSeconds) override;

	/** This machine's world position (and draw scale: 1 = true size) of a nav-space point with a radius, for the pose given. */
	bool NavToWorld(const FAsteroidShipPose& Pose, const FVector& NavPosition, float RadiusM, FVector& OutWorld, float& OutScale) const;

	/** Rock chunks at a contact outside the ship (optional NS_RockShatter, one shot, auto-destroyed). User params:
	 *  User.Chunks (int: ShatterChunks for a small rock breaking, BounceChunks for a medium or large one chipping),
	 *  User.HitNormal (vec3, world, unit, from the hull out toward the rock) and User.RockVelocity (vec3, world cm/s, the
	 *  rock's velocity relative to the ship before the contact). NS_RockShatter does not read the last two yet (TODO for
	 *  editor-operator: aim the chunk cone along User.HitNormal and add 30 % of User.RockVelocity).
	 *  ChunksOverride >= 0 sets User.Chunks itself (Pillbox busts: ShatterChunks, SplitChunks, BounceChunks). */
	void PlayShatter(const FVector& WorldLocation, float Scale, bool bBounce, const FVector& HitNormalWorld, const FVector& RockVelocityWorldCmS,
		int32 ChunksOverride = -1) const;

	// ---- Draw knobs (cosmetic) ----

	/** Rocks whose far side is within this distance (cm) are drawn at true size and distance. */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Draw", meta = (ClampMin = "100"))
	float TrueDistanceCm = 2500.0f;

	/** Never drawn farther than this (cm, their far side). Keep it inside the starfield sphere. */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Draw", meta = (ClampMin = "200"))
	float MaxDrawDistanceCm = 4500.0f;

	/** Drawn from this far behind to this far ahead along the route (m). */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Draw", meta = (ClampMin = "0"))
	float DrawBehindM = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Draw", meta = (ClampMin = "0"))
	float DrawAheadM = 2000.0f;

	/** Rocks grow in over this long after the wake (s). */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Draw", meta = (ClampMin = "0"))
	float FadeInSeconds = 1.0f;

	/** Each size's mesh radius at scale 1 (cm): the brief's default hit radii. */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes", meta = (ClampMin = "1"))
	float SmallAuthoredRadiusCm = 150.0f;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes", meta = (ClampMin = "1"))
	float MediumAuthoredRadiusCm = 400.0f;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes", meta = (ClampMin = "1"))
	float LargeAuthoredRadiusCm = 1000.0f;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes")
	TArray<TSoftObjectPtr<UStaticMesh>> SmallMeshes;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes")
	TArray<TSoftObjectPtr<UStaticMesh>> MediumMeshes;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes")
	TArray<TSoftObjectPtr<UStaticMesh>> LargeMeshes;

	/** Tray, tape, foil (ShipDamage::JunkTray, JunkTape, JunkFoil order): the F3 windshield meshes. */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes")
	TArray<TSoftObjectPtr<UStaticMesh>> JunkMeshes;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes")
	TSoftObjectPtr<UStaticMesh> FallbackRockMesh;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Meshes")
	TSoftObjectPtr<UStaticMesh> FallbackJunkMesh;

	/** Hazard rocks and junk (the rim light); FallbackMaterial if it is missing. */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Materials")
	TSoftObjectPtr<UMaterialInterface> HazardMaterial;

	/** Decor rocks (no rim). */
	UPROPERTY(EditAnywhere, Category = "Asteroids|Materials")
	TSoftObjectPtr<UMaterialInterface> DecorMaterial;

	UPROPERTY(EditAnywhere, Category = "Asteroids|Materials")
	TSoftObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(EditAnywhere, Category = "Asteroids|FX")
	TSoftObjectPtr<UNiagaraSystem> ShatterSystem;

	UPROPERTY(EditAnywhere, Category = "Asteroids|FX", meta = (ClampMin = "0"))
	int32 ShatterChunks = 12;

	UPROPERTY(EditAnywhere, Category = "Asteroids|FX", meta = (ClampMin = "0"))
	int32 BounceChunks = 4;

	/** Pillbox P2: User.Chunks for a medium split by the gun (a bust is ShatterChunks, a chip BounceChunks). */
	UPROPERTY(EditAnywhere, Category = "Asteroids|FX", meta = (ClampMin = "0"))
	int32 SplitChunks = 6;

	/** The burst starts this far outside the hull capsule along the hit normal (cm), clear of the hull and the glass. */
	UPROPERTY(EditAnywhere, Category = "Asteroids|FX", meta = (ClampMin = "0"))
	float ShatterOutsideMarginCm = 40.0f;

	/** World cm per nav metre (the exterior root's scale; 100 unless the exterior is scaled). */
	float GetNavToWorldScale() const { return NavToWorldScale; }

protected:

	virtual void BeginPlay() override;

private:

	struct FRockInstanceRef
	{
		int32 Ism = INDEX_NONE;
		int32 Instance = INDEX_NONE;
		/** The mesh's radius at scale 1 (cm). */
		float MeshRadiusCm = 50.0f;
		/** Per-axis shape (the cube fallback for junk), times the uniform scale. */
		FVector ShapeScale = FVector::OneVector;
		/** Cancels an off-centre pivot (junk), mesh space cm at scale 1. */
		FVector PivotOffsetCm = FVector::ZeroVector;
		/** Junk on its real mesh: true size, not scaled to the rock radius. */
		bool bTrueSize = false;
	};

	/** Builds the instance layout for the current rocks (field, decor, debug slots). */
	void Rebuild();
	uint32 ComputeLayoutKey() const;

	/** Meshes and materials resolved once per Rebuild (each a package check at most once), valid only inside Rebuild. */
	struct FResolvedAssets
	{
		TArray<UStaticMesh*> RockMeshes[3];	// per size, per variant (null = not imported)
		UStaticMesh* JunkMeshes[3] = {};
		UStaticMesh* FallbackRock = nullptr;
		UStaticMesh* FallbackJunk = nullptr;
		UMaterialInterface* Hazard = nullptr;
		UMaterialInterface* Decor = nullptr;
	};
	void ResolveAssets(FResolvedAssets& Out) const;

	FRockInstanceRef AddInstanceFor(UStaticMesh* Mesh, UMaterialInterface* Material);
	FRockInstanceRef MakeRockRef(const FResolvedAssets& Assets, EAsteroidRockSize Size, int32 Variant, bool bDecor);
	FRockInstanceRef MakeJunkRef(const FResolvedAssets& Assets, uint8 JunkBit);

	/** Draw scale (1 = true) and local position (ship frame, cm) of a nav point with a radius. */
	bool ComputeDrawPlacement(const FAsteroidShipPose& Pose, const FQuat& DrawInverse, const FVector& NavPosition, float RadiusM,
		FVector& OutLocalCm, float& OutScale) const;

	FTransform MakeInstanceTransform(const FAsteroidShipPose& Pose, const FQuat& DrawInverse, const FVector& NavPosition,
		const FQuat& NavRotation, float RadiusM, const FRockInstanceRef& Ref, float Fade, bool bVisible) const;

	void UpdatePlacement();
	void DrawDebug(const FAsteroidShipPose& Pose) const;

	UPROPERTY(VisibleAnywhere, Category = "Asteroids")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Isms;

	TWeakObjectPtr<UAsteroidFieldComponent> Field;

	TMap<TPair<UStaticMesh*, UMaterialInterface*>, int32> IsmByMeshAndMaterial;
	TArray<FRockInstanceRef> RockRefs;
	TArray<FRockInstanceRef> DecorRefs;
	TArray<FRockInstanceRef> DebugRefs;
	/** Pillbox P2: split fragments (UAsteroidFieldComponent::GetFragmentRocks order). */
	TArray<FRockInstanceRef> FragmentRefs;
	TArray<TArray<FTransform>> Scratch;
	uint32 LayoutKey = 0;
	bool bBuilt = false;
	bool bTickPrerequisiteSet = false;
	bool bShown = false;
	float NavToWorldScale = 100.0f;
};
