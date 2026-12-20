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
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class APostProcessVolume;
struct FShipNavNetState;

/**
 *  Earth launch E5: the sky transition and the Origin Earth (Docs/EarthLaunch_Plan.md, "The transition" and E5;
 *  Art/FirstPlayable/README.md "Earth launch E5"). Every machine draws it from the replicated state: the nav's altitude
 *  and mode, its AscentStartServerTime, and the launch sequence's exterior. Cosmetic, no RPCs.
 */
USTRUCT(BlueprintType)
struct FShipSkyTuning
{
	GENERATED_BODY()

	/** The white-out (MI_PP_WhiteOut's WhiteAlpha, only where the punch shell shows): 0 at the Punch altitude, this at the
	 *  top of the climb (Ascent), held until the exterior swaps, then eased out over WhiteFadeOutSeconds. Never 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|White-out", meta = (ClampMin = "0", ClampMax = "0.95"))
	float WhitePeakAlpha = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|White-out", meta = (ClampMin = "0.2", UIMax = "3", Units = "Seconds"))
	float WhiteFadeOutSeconds = 1.25f;

	/** The sky material's SkyStrength and StarStrength (M_SkyGradient; the stars' alpha comes from the keys). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Keys", meta = (ClampMin = "0"))
	float SkyStrength = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Keys", meta = (ClampMin = "0"))
	float StarStrength = 4.0f;

	/** What the starfield wears from the swap (MI_Sky_Space). Empty: a copy of the field dome's sky material (the same
	 *  M_SkyGradient parent; every parameter comes from the keys anyway). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Keys")
	TObjectPtr<UMaterialInterface> SpaceSkyMaterial;

	/** The Origin Earth (tag ShipExterior_Origin): at the swap its centre is OriginStartDistanceCm from the ship's pivot,
	 *  straight below in the route frame, its radius OriginStartRadiusShare of that (the art's R+13.5 frame: r 35 m at
	 *  39.5 m). It shrinks with the route distance: share / (1 + km x OriginShrinkPerKm) (R+24, about 1 km: r 10 m at 35 m),
	 *  never under OriginMinRadiusShare, and swings from straight below to OriginCruiseAftDeg toward the tail. It is
	 *  always fitted inside the starfield sphere: centre distance + radius <= the sphere's radius - OriginFitMarginCm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "500", Units = "Centimeters"))
	float OriginStartDistanceCm = 3950.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float OriginStartRadiusShare = 0.886f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "0"))
	float OriginShrinkPerKm = 2.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float OriginMinRadiusShare = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float OriginCruiseAftDeg = 60.0f;

	/** SM_Origin_Earth's radius at scale 1 (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "1", Units = "Centimeters"))
	float OriginMeshRadiusCm = 1000.0f;

	/** The starfield sphere's radius (cm) when no starfield is found (else read from its bounds), and the gap kept. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "500", Units = "Centimeters"))
	float StarfieldRadiusCm = 7500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Origin", meta = (ClampMin = "0", Units = "Centimeters"))
	float OriginFitMarginCm = 100.0f;
};

/**
 *  "The outside moves, the ship doesn't" (Docs/ShipFlightDamage_Plan.md, "The key decision", point 2; stage F1).
 *  Earth launch E5 adds the Origin layer (tag ShipExterior_Origin, or OriginActors: the Earth you left, shown in space
 *  until the docking, fitted inside the starfield sphere) and the sky transition (the white-out, the sky keys; see
 *  FShipSkyTuning and Flight/ShipExteriorSky.cpp).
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
	static const FName OriginTag;

	// ---- Earth launch E5: the sky transition (any side; cosmetic, from the replicated state) ----

	/** The white-out's WhiteAlpha this frame (0 .. WhitePeakAlpha). */
	float GetWhiteOutAlpha() const { return SkyWhiteAlpha; }

	/** The white-out is on (ramping up in the climb, held, or fading out after the swap). */
	bool IsWhiteOutActive() const { return SkyWhiteAlpha > 0.0f || bSkyFading; }

	/** For the field exposure volume (gameplay's TTMFieldExposureLocal): true from the swap until the white has cleared,
	 *  with the weight the volume should have this frame (1 at the swap, 0 as the white clears). False otherwise: use the
	 *  exterior (1 on the ground, 0 in space). */
	bool GetFieldExposureOverride(float& OutWeight) const;

	/** Where the sky is on the art's timeline (seconds from rotate, EarthSky_Keys.csv): the field dome, and the starfield. */
	float GetFieldSkySeconds() const { return SkyFieldSeconds; }
	float GetSpaceSkySeconds() const { return SkySpaceSeconds; }

	/** What the sky found in the level and did, for the logs and the headless test. */
	struct FShipSkyStats
	{
		bool bFieldSky = false;			// a ground layer mesh in M_SkyGradient (the field dome)
		bool bStarfield = false;		// the starfield (M_Starfield or tagged ShipSky_Starfield), given the space sky
		bool bWhiteOutVolume = false;	// a post-process volume with M_PP_WhiteOut in its blendables
		bool bPunchShell = false;		// SM_Cloud_PunchShell (or tagged ShipSky_PunchShell)
		int32 OriginActors = 0;
		int32 FieldFogAndLights = 0;	// ground layer actors with a fog, light or sky light
		int32 UntaggedFogAndLights = 0;	// fog and lights not in any exterior layer (they stay on in space)
		int32 Swaps = 0;				// Ground or HomeDock -> Space seen here
		float SwapMinAlpha = 1.0f;		// the white-out at those swaps (the lowest)
		float PeakAlpha = 0.0f;
		float MaxClimbDrop = 0.0f;		// the white-out falling while it ramps up in the climb (must stay 0)
		int32 ClimbSamples = 0;
		float MaxOriginExtentCm = 0.0f;	// the Origin's centre distance + radius from the starfield's centre, at most
		float StarfieldRadiusCm = 0.0f;
		int32 FieldFogAndLightsShownInSpace = 0;	// frames with a ground fog or light still shown in space (must stay 0)
	};
	const FShipSkyStats& GetSkyStats() const { return SkyStats; }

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

	/** Earth launch E5: the Origin Earth (besides ShipExterior_Origin tagged actors). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior|Sky")
	TArray<TObjectPtr<AActor>> OriginActors;

	/** Earth launch E5: the sky transition's knobs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exterior|Sky")
	FShipSkyTuning Sky;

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
	TArray<FExteriorLayerActor> OriginLayer;

	/** Earth launch E5 (Flight/ShipExteriorSky.cpp): finds the sky pieces once, then drives them every frame. */
	void GatherSky();
	void TickSky(const UShipNavComponent& Nav, const FQuat& InverseAttitude);
	void ApplyOrigin(const FShipNavNetState& State, const FQuat& InverseAttitude, bool bShow);
	bool bSkyGathered = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FieldSkyMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SpaceSkyMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WhiteOutMID;

	TWeakObjectPtr<UPrimitiveComponent> StarfieldComponent;
	TWeakObjectPtr<AActor> PunchShellActor;
	TArray<TWeakObjectPtr<AActor>> FieldFogAndLightActors;

	/** The white-out: this frame's alpha, the climb's ramp so far, the exterior last frame (255 = none seen yet), and when
	 *  the swap happened here (world seconds, -1 = not in space). */
	float SkyWhiteAlpha = 0.0f;
	float SkyClimbWhite = 0.0f;
	bool bSkyFading = false;
	uint8 SkyLastExterior = 255;
	double SkySwapAt = -1.0;
	float SkyFieldSeconds = -1.0f;
	float SkySpaceSeconds = -1.0f;
	float SkyAppliedWhite = -1.0f;
	bool bShellShown = false;
	bool bOriginShown = true;
	FShipSkyStats SkyStats;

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
