// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/ShipInteriorVolume.h"
#include "Physics/CargoCrate.h"
#include "Cargo/HoldVolume.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/CrewBodyBridge.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "EngineUtils.h"
#include "Physics/ShipRumbleCameraShake.h"
#include "Flight/ShipNavComponent.h"
#include "EVA/EvaGameplayAccess.h"
#include "Passengers/InFlightEventComponent.h"
#include "Preflight/HoldDoor.h"
#include "Cargo/CargoItemComponent.h"
#include "Physics/HoldCart.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "CollisionQueryParams.h"
#include "Algo/Reverse.h"
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"

namespace ShipInteriorVolumeLocal
{
	/** Every placed volume (any world: PIE runs the server and clients side by side). */
	TArray<TWeakObjectPtr<AShipInteriorVolume>> GShipInteriorVolumeRegistry;

	/** Server: the body list is refreshed this often while shake or draft runs (s). */
	constexpr double ShipVolumeBodyRefreshSeconds = 0.1;

	/** Friction of a body's own physical material (0.7 if none), like the drag code. */
	float ShipVolumeBodyFriction(const UPrimitiveComponent* Body)
	{
		const FBodyInstance* BodyInstance = Body ? Body->GetBodyInstance() : nullptr;
		const UPhysicalMaterial* Material = BodyInstance ? BodyInstance->GetSimplePhysicalMaterial() : nullptr;
		return Material ? FMath::Clamp(Material->Friction, 0.f, 2.f) : 0.7f;
	}

	/** F2: the nav's felt push counts as zero when no step fed it for this long (s). */
	constexpr double ShipVolumeNavFeltStaleSeconds = 0.25;

	/** F2: scripted roll body list refresh (s). */
	constexpr double ShipVolumeRollRefreshSeconds = 0.25;

	/** F2: 0 at CalmG, 1 at FullSlideG (smooth). */
	float ShipVolumeNavSlideFactor(float FeltG, const FShipFeltMotionTuning& Tuning)
	{
		return FMath::SmoothStep(Tuning.CalmG, FMath::Max(Tuning.FullSlideG, Tuning.CalmG + 0.01f), FeltG);
	}

	/** Share of the top speed over which a push fades out (0.3 = full push up to 70 % of the cap, none at the cap). */
	constexpr float ShipVolumeSpeedTaperBand = 0.3f;

	/** 1 well below MaxSpeed, fading to 0 at MaxSpeed (speed along the push). MaxSpeed <= 0 = no limit. */
	float ShipVolumeSpeedTaper(float SpeedAlong, float MaxSpeed)
	{
		if (MaxSpeed <= 0.f)
		{
			return 1.f;
		}
		return FMath::Clamp((MaxSpeed - SpeedAlong) / (ShipVolumeSpeedTaperBand * MaxSpeed), 0.f, 1.f);
	}

	/** True if Body's actor is a crate (or prop) that is secured: strapped, clamped, plugged in. */
	/** Strapped crates and passenger bags on the hold's luggage rack: felt motion, kicks and the draft leave them alone. */
	bool ShipVolumeIsSecured(const UPrimitiveComponent* Body)
	{
		const AActor* Owner = Body ? Body->GetOwner() : nullptr;
		const ACargoCrate* Crate = Cast<ACargoCrate>(Owner);
		return (Crate && Crate->IsSecured()) || AHoldVolume::IsRackedBag(Owner);
	}

	/** Jettison planning: plans that may start in one frame (each is up to ~1500 footprint overlaps, ~1-3 ms). */
	constexpr int32 ShipVolumeJettisonPlansPerFrame = 2;
	/** Jettison planning: the search's limits (cells expanded per attempt; cells tested in all the attempts of one plan,
	 *  each one overlap query: a clear hold takes a few hundred). */
	constexpr int32 ShipVolumeJettisonMaxExpansions = 1500;
	constexpr int32 ShipVolumeJettisonMaxQueries = 2000;
	/** Jettison planning: how far round the doorway the grid reaches sideways, and back from the body (cm). */
	constexpr double ShipVolumeJettisonGridSideCm = 450.0;
	constexpr double ShipVolumeJettisonGridBackCm = 150.0;
	/** Jettison following: replan when this far off the path (cm), or this slow (cm/s) for ShipVolumeJettisonStuckSeconds. */
	constexpr double ShipVolumeJettisonOffPathCm = 75.0;
	constexpr double ShipVolumeJettisonStuckSpeedCmS = 40.0;
	constexpr double ShipVolumeJettisonStuckSeconds = 0.5;
	/** A wedged jettison body slides on this friction (static and dynamic, the lower of the two surfaces' wins) until it
	 *  has moved ShipVolumeJettisonSlipperyFreeCm. The canoe pinched between the hull floor and the luggage rack's base
	 *  (or tucked under its bottom shelf) by the launch held still under 1.2 g of pull for the whole 3.5 s burst at 120 Hz:
	 *  the pinch's friction, not a wall, held it, so no path or back-out could move it. */
	constexpr float ShipVolumeJettisonSlipperyFriction = 0.05f;
	constexpr double ShipVolumeJettisonSlipperyFreeCm = 40.0;
	constexpr int32 ShipVolumeJettisonMaxPlans = 8;
	/** Jettison following: a body this much longer than wide turns lengthwise within ShipVolumeJettisonDoorAlignCm of the
	 *  door plane (cm). */
	constexpr double ShipVolumeJettisonLongAspect = 1.2;
	/** A long body (ShipVolumeJettisonLongAspect) tipped this little (cos 45 deg) still plans with its heading. */
	constexpr double ShipVolumeJettisonTippedLongUpZ = 0.7;
	/** Jettison manoeuvre from an overlapping start (the launch left the canoe on the luggage rack's base, 120 Hz): within
	 *  this many cells and heading steps of the start, a state may overlap what the start overlaps, if no deeper. */
	constexpr int32 ShipVolumeJettisonUnwedgeCells = 3;
	constexpr int32 ShipVolumeJettisonUnwedgeTurns = 3;
	/** How much deeper (cm) a step out of an overlapping start may go (the depth's noise). */
	constexpr double ShipVolumeJettisonUnwedgeSlackCm = 1.0;
	constexpr double ShipVolumeJettisonDoorAlignCm = 220.0;
	/** Jettison tuning overrides for the headless lever test (0 = the volume's DraftTuning). */
	static float GShipVolumeJettisonMaxSpeedOverride = 0.f;
	static float GShipVolumeJettisonCornerSpeedOverride = 0.f;
	static float GShipVolumeJettisonSteerSecondsOverride = 0.f;
	static float GShipVolumeJettisonCornerSlackOverride = 0.f;
	static FAutoConsoleVariableRef CVarShipVolumeJettisonCornerSlack(TEXT("ttm.Jettison.CornerSlackCm"), GShipVolumeJettisonCornerSlackOverride,
		TEXT("Jettison following: overrides how wide of its path a body may run at a bend (cm) when above 0 (tuning tests)."), ECVF_Cheat);
	static float GShipVolumeJettisonApproachOverride = 0.f;
	static FAutoConsoleVariableRef CVarShipVolumeJettisonApproach(TEXT("ttm.Jettison.ApproachCm"), GShipVolumeJettisonApproachOverride,
		TEXT("Jettison planning: overrides the doorway centre-line approach distance (cm) when not 0; below 0 turns it off (tuning tests)."), ECVF_Cheat);
	static FAutoConsoleVariableRef CVarShipVolumeJettisonMaxSpeed(TEXT("ttm.Jettison.MaxSpeed"), GShipVolumeJettisonMaxSpeedOverride,
		TEXT("Jettison burst: overrides DraftTuning.JettisonMaxSpeedCmS (cm/s) when above 0 (tuning tests)."), ECVF_Cheat);
	static FAutoConsoleVariableRef CVarShipVolumeJettisonCornerSpeed(TEXT("ttm.Jettison.CornerSpeed"), GShipVolumeJettisonCornerSpeedOverride,
		TEXT("Jettison burst: overrides DraftTuning.JettisonCornerSpeedCmS (cm/s) when above 0 (tuning tests)."), ECVF_Cheat);
	static FAutoConsoleVariableRef CVarShipVolumeJettisonSteerSeconds(TEXT("ttm.Jettison.SteerSeconds"), GShipVolumeJettisonSteerSecondsOverride,
		TEXT("Jettison burst: overrides DraftTuning.JettisonSteerSeconds (s) when above 0 (tuning tests)."), ECVF_Cheat);

	/** Jettison planning: the last stretch runs straight along the doorway's centre line from this far (cm, plus the
	 *  body's longest half) before the door plane, when that is clear. */
	constexpr double ShipVolumeJettisonApproachCm = 60.0;
	/** Jettison following: the share of the full pull (v^2 = c^2 + 2ad) it plans to brake with before a bend. Half (the old
	 *  a x d) braked from 300 cm out and the Heavy, on a zigzag round C-01 and the rack, missed the 3 s burst (headless test, 14c). */
	constexpr double ShipVolumeJettisonBrakeShare = 0.75;
	/** Jettison planning: a close or narrow plan's step costs this many times more where the first attempt's grown
	 *  footprint would touch (it keeps its clearance where there is room). */
	constexpr double ShipVolumeJettisonTightCost = 3.0;
	/** Jettison following: how wide of its path it may run at a bend (cm); sets the bend speed. */
	constexpr float ShipVolumeJettisonCornerSlackCm = 25.f;
	/** Jettison following: the heading hold's cap (rad/s2). */
	constexpr float ShipVolumeJettisonMaxYawAccel = 60.f;
	/** Jettison planning: the footprint box reaches this far above the body's top (cm). */
	constexpr double ShipVolumeJettisonHeadroomCm = 20.0;
	/** Jettison following: a stuck body first backs out this far (cm) the freest way, then plans again from there. */
	constexpr double ShipVolumeJettisonEscapeCm = 35.0;
	/** Jettison following: the segment changes this close to its end (cm), so it turns at the corner, not before. */
	constexpr double ShipVolumeJettisonVertexCm = 10.0;
	/** Jettison planning, turning: headings this many degrees apart (the swept corners of a 3 m canoe move about 27 cm
	 *  between them), both for the room-to-turn test of the lengthwise attempt and the manoeuvre search, which may also
	 *  back off this much further than ShipVolumeJettisonGridBackCm (cm). A canoe across the doorway's mouth turned in
	 *  place into the door frame and stuck for the whole burst (14d editor round, fail G). */
	constexpr double ShipVolumeJettisonTurnStepDeg = 10.0;
	constexpr double ShipVolumeJettisonTurnBackCm = 200.0;
	/** Jettison following a manoeuvre: it creeps while its heading is off by more than this (deg). */
	constexpr float ShipVolumeJettisonTurnCreepDeg = 20.f;
	/** A manoeuvre's turn on the spot is done within this many degrees (then it moves on). */
	constexpr float ShipVolumeJettisonTurnOnSpotDoneDeg = 12.f;
	/** A turn on the spot runs at up to this rate (deg/s; under the tumble guard's 120 cap), braking at
	 *  ShipVolumeJettisonTurnOnSpotBrake (rad/s2) into the heading; the rate is tracked with gain
	 *  ShipVolumeJettisonTurnOnSpotGain (1/s). The heading hold's spring (a 0.3 s time constant) took 0.6 s per 30 degrees
	 *  and the canoe's three turns most of the burst. */
	constexpr float ShipVolumeJettisonTurnOnSpotRateDegS = 115.f;
	constexpr float ShipVolumeJettisonTurnOnSpotBrake = 15.f;
	constexpr float ShipVolumeJettisonTurnOnSpotGain = 30.f;
	/** Turning on the spot counts as moving (not stuck) while it turns faster than this (deg/s). */
	constexpr float ShipVolumeJettisonTurnOnSpotMinRateDegS = 8.f;
	/** A body behind a long one that is still turning (more than ShipVolumeJettisonYieldTurnDeg off its way-out heading)
	 *  waits outside its turning circle (both bodies' bounding radii plus this, cm). C-03 blown into the canoe's swinging
	 *  end pinned it across the hold for the rest of the burst (canoeslide, 120 Hz). */
	constexpr double ShipVolumeJettisonYieldClearCm = 20.0;
	constexpr float ShipVolumeJettisonYieldTurnDeg = 12.f;
	/** It waits at most this long (s, in all) for each long body, then goes on its own plan: a long body that is stuck,
	 *  or was grabbed mid-turn, would otherwise hold it aboard until the burst ends (reviewer-qa, 14d). */
	constexpr float ShipVolumeJettisonYieldMaxSeconds = 1.f;
	/** Jettison, no way out: planned again this often (s), within ShipVolumeJettisonMaxPlans. */
	constexpr double ShipVolumeJettisonNoPathRetrySeconds = 0.3;
	/** Jettison manoeuvre search (a long body with no way out at one heading: the canoe across the doorway's mouth, 14d
	 *  fail G): cells x headings (ShipVolumeJettisonTurnStepDeg apart, 180 deg round, a box looks the same turned), each
	 *  step a move to a neighbour cell turning at most one heading step, so it can back off, swing an end into the
	 *  doorway and go out at an angle. Its own budget (overlaps, expansions); clearance (cm). */
	constexpr int32 ShipVolumeJettisonManoeuvreMaxQueries = 6000;
	constexpr int32 ShipVolumeJettisonManoeuvreMaxExpansions = 8000;
	constexpr double ShipVolumeJettisonManoeuvreGrowCm = 4.0;
	constexpr double ShipVolumeJettisonManoeuvreAcrossCost = 0.5;
	/** Following a manoeuvre: the speed (x JettisonCornerSpeedCmS), slower still while its heading is off by more than
	 *  ShipVolumeJettisonTurnCreepDeg (x ShipVolumeJettisonManoeuvreCreepShare). */
	constexpr float ShipVolumeJettisonManoeuvreSpeedShare = 1.5f;
	constexpr float ShipVolumeJettisonManoeuvreCreepShare = 0.6f;

	/** Jettison: the whole-hold pull is for what can be jettisoned: cargo (crates, bags; UCargoItemComponent) and the hold
	 *  cart. Ship props (the hung life ring, tools, cups) keep the plain fade pull and are never planned. */
	bool ShipVolumeIsJettisonCargo(const UPrimitiveComponent* Body)
	{
		const AActor* Owner = Body ? Body->GetOwner() : nullptr;
		return Owner && (Owner->IsA<AHoldCart>() || Owner->FindComponentByClass<UCargoItemComponent>() != nullptr);
	}

	/** Jettison planning: a body's footprint for the cell tests: its own collision box, turned with it while it stands
	 *  upright (else its world box, not turned), the bottom lifted off the floor (the deck and tie-down rings don't count). */
	struct FShipVolumeFootprint
	{
		FVector Half = FVector::ZeroVector;		// horizontal half size (X, Y in Rotation's frame); Z unused
		FVector Centre = FVector::ZeroVector;	// the query box centre (lifted)
		double QueryHalfZ = 2.0;
		float Yaw = 0.f;
		bool bOriented = false;
	};
	/** Jettison following: a bend sharper than this (deg) slows the body to JettisonCornerSpeedCmS (fully at 90). */
	constexpr float ShipVolumeJettisonBendDeg = 25.f;

	/** Jettison planning: Other stops Body and won't get out of its way: the hull, the luggage rack, a strapped crate.
	 *  Other loose bodies don't (the burst moves them too), nor anything Body passes through (pawn-only walls, triggers),
	 *  nor the rear door's leaf (at the burst's first frame it is still shut, PopOpenSeconds 0.3, and every first plan
	 *  found no way out; it is out of the opening before anything gets there). */
	bool ShipVolumeJettisonIsObstacle(const UPrimitiveComponent* Body, const UPrimitiveComponent* Other)
	{
		static const FName ShipVolumeDoorLeafName(TEXT("LeafMesh"));
		if (!Other || !CollisionEnabledHasPhysics(Other->GetCollisionEnabled())
			|| Other->GetCollisionResponseToChannel(Body->GetCollisionObjectType()) != ECR_Block
			|| Body->GetCollisionResponseToChannel(Other->GetCollisionObjectType()) != ECR_Block)
		{
			return false;
		}
		if (Other->IsSimulatingPhysics() && !ShipVolumeIsSecured(Other))
		{
			return false;
		}
		return !(Other->GetFName() == ShipVolumeDoorLeafName && Other->GetOwner() && Other->GetOwner()->IsA<AHoldDoor>());
	}

	/** Jettison planning: furniture-sized obstacles count as solid boxes (their bounds), not only their triangles. The
	 *  luggage rack's collision is its mesh: a footprint box between its shelves touched no triangle, so C-03 and the
	 *  cart planned their way through the rack and wedged in it (14c). The hull is far bigger and stays triangles. */
	constexpr double ShipVolumeJettisonSolidMaxHalfCm = 150.0;

	void ShipVolumeJettisonGatherSolids(const UWorld* World, const UPrimitiveComponent* Body, const FBox& Region, TArray<FBox>& OutSolids)
	{
		OutSolids.Reset();
		if (!World || !Body || !Region.IsValid)
		{
			return;
		}
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeJettisonSolids), false, Body->GetOwner());
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Region.GetCenter(), FQuat::Identity, Objects, FCollisionShape::MakeBox(Region.GetExtent()), Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			const UPrimitiveComponent* Other = Overlap.GetComponent();
			if (!ShipVolumeJettisonIsObstacle(Body, Other))
			{
				continue;
			}
			const FVector Extent = Other->Bounds.BoxExtent;
			if (FMath::Max(Extent.X, Extent.Y) <= ShipVolumeJettisonSolidMaxHalfCm && Extent.Z > 5.0)
			{
				OutSolids.AddUnique(Other->Bounds.GetBox());
			}
		}
	}

	/** Jettison planning: true if Body's footprint box at Centre would overlap an obstacle (ShipVolumeJettisonIsObstacle),
	 *  or one of Solids (world boxes). */
	bool ShipVolumeJettisonCellBlocked(const UWorld* World, const UPrimitiveComponent* Body, const FVector& Centre,
		const FQuat& Rotation, const FVector& Half, const TArray<FBox>* Solids = nullptr, bool bTurnedAgainstSolids = false,
		const TArray<const UPrimitiveComponent*>* Ignore = nullptr)
	{
		if (Solids && Solids->Num() > 0)
		{
			const FVector AxisX = Rotation.GetAxisX();
			const FVector AxisY = Rotation.GetAxisY();
			const FVector Extent(FMath::Abs(AxisX.X) * Half.X + FMath::Abs(AxisY.X) * Half.Y,
				FMath::Abs(AxisX.Y) * Half.X + FMath::Abs(AxisY.Y) * Half.Y, Half.Z);
			const FBox Query = FBox::BuildAABB(Centre, Extent);
			const FVector2D BoxX(AxisX.X, AxisX.Y);
			const FVector2D BoxY(AxisY.X, AxisY.Y);
			for (const FBox& Solid : *Solids)
			{
				if (!Query.Intersect(Solid))
				{
					continue;
				}
				if (!bTurnedAgainstSolids)
				{
					return true;	// paths keep the world box's margin round furniture (a close path caught the Heavy on the rack, 14c)
				}
				// Its turned footprint against the solid's box, not its world box: half-turned, a 3 m canoe's world box
				// is 2.9 m square and every turn spot between the plate rack and the luggage rack looked blocked (14d)
				const FVector2D SolidCentre(Solid.GetCenter().X - Centre.X, Solid.GetCenter().Y - Centre.Y);
				const FVector2D SolidHalf(Solid.GetExtent().X, Solid.GetExtent().Y);
				const double AlongX = FMath::Abs(FVector2D::DotProduct(SolidCentre, BoxX));
				const double AlongY = FMath::Abs(FVector2D::DotProduct(SolidCentre, BoxY));
				const bool bApartOnBoxX = AlongX > Half.X + FMath::Abs(BoxX.X) * SolidHalf.X + FMath::Abs(BoxX.Y) * SolidHalf.Y;
				const bool bApartOnBoxY = AlongY > Half.Y + FMath::Abs(BoxY.X) * SolidHalf.X + FMath::Abs(BoxY.Y) * SolidHalf.Y;
				if (!bApartOnBoxX && !bApartOnBoxY)
				{
					return true;
				}
			}
		}
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeJettisonCell), false, Body->GetOwner());
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Centre, Rotation, Objects, FCollisionShape::MakeBox(Half), Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (ShipVolumeJettisonIsObstacle(Body, Overlap.GetComponent()) && !(Ignore && Ignore->Contains(Overlap.GetComponent())))
			{
				return true;
			}
		}
		return false;
	}

	/** Jettison planning: how far (cm) Body's footprint box (Rotation's yaw, Half) reaches into a solid world box: the
	 *  smallest overlap over the four horizontal separating axes, 0 if apart (or apart vertically). */
	double ShipVolumeJettisonSolidDepth(const FVector& Centre, const FQuat& Rotation, const FVector& Half, const FBox& Solid)
	{
		if (Centre.Z + Half.Z <= Solid.Min.Z || Centre.Z - Half.Z >= Solid.Max.Z)
		{
			return 0.0;
		}
		const FVector2D BoxX(Rotation.GetAxisX().X, Rotation.GetAxisX().Y);
		const FVector2D BoxY(Rotation.GetAxisY().X, Rotation.GetAxisY().Y);
		const FVector2D Between(Solid.GetCenter().X - Centre.X, Solid.GetCenter().Y - Centre.Y);
		const FVector2D SolidHalf(Solid.GetExtent().X, Solid.GetExtent().Y);
		const FVector2D Axes[4] = { BoxX, BoxY, FVector2D(1.0, 0.0), FVector2D(0.0, 1.0) };
		double Depth = TNumericLimits<double>::Max();
		for (const FVector2D& Axis : Axes)
		{
			const double Mine = FMath::Abs(FVector2D::DotProduct(Axis, BoxX)) * Half.X + FMath::Abs(FVector2D::DotProduct(Axis, BoxY)) * Half.Y;
			const double Theirs = FMath::Abs(Axis.X) * SolidHalf.X + FMath::Abs(Axis.Y) * SolidHalf.Y;
			const double Overlap = Mine + Theirs - FMath::Abs(FVector2D::DotProduct(Axis, Between));
			if (Overlap <= 0.0)
			{
				return 0.0;
			}
			Depth = FMath::Min(Depth, Overlap);
		}
		return Depth;
	}

	/** Jettison planning: how far (cm) Body's footprint box reaches into Other (its collision, the minimum translation
	 *  distance), 0 if apart. Overlapping with no answer from the physics: ShipVolumeJettisonUnknownDepthCm. */
	constexpr double ShipVolumeJettisonUnknownDepthCm = 50.0;
	double ShipVolumeJettisonComponentDepth(const UPrimitiveComponent* Other, const FVector& Centre, const FQuat& Rotation, const FVector& Half)
	{
		const FCollisionShape Shape = FCollisionShape::MakeBox(Half);
		if (!Other || !Other->OverlapComponent(Centre, Rotation, Shape))
		{
			return 0.0;
		}
		FMTDResult Mtd;
		// ComputePenetration is a query (not const in the engine's signature)
		return const_cast<UPrimitiveComponent*>(Other)->ComputePenetration(Mtd, Shape, Centre, Rotation) ? FMath::Max(static_cast<double>(Mtd.Distance), 0.1)
			: ShipVolumeJettisonUnknownDepthCm;
	}

	/** Jettison planning, Verbose diagnostics: what blocks Body's footprint at Centre (solid boxes, then components). */
	FString ShipVolumeJettisonDescribeBlock(const UWorld* World, const UPrimitiveComponent* Body, const FVector& Centre,
		const FQuat& Rotation, const FVector& Half, const TArray<FBox>& Solids)
	{
		FString Text;
		const bool bByComponents = ShipVolumeJettisonCellBlocked(World, Body, Centre, Rotation, Half, nullptr, true);
		for (const FBox& Solid : Solids)
		{
			TArray<FBox> One = { Solid };
			if (!bByComponents && ShipVolumeJettisonCellBlocked(World, Body, Centre, Rotation, Half, &One, true))
			{
				Text += FString::Printf(TEXT(" solid(%.0f..%.0f, %.0f..%.0f, %.0f..%.0f)"), Solid.Min.X, Solid.Max.X, Solid.Min.Y, Solid.Max.Y,
					Solid.Min.Z, Solid.Max.Z);
			}
		}
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeJettisonDescribe), false, Body->GetOwner());
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Centre, Rotation, Objects, FCollisionShape::MakeBox(Half), Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			const UPrimitiveComponent* Other = Overlap.GetComponent();
			if (ShipVolumeJettisonIsObstacle(Body, Other))
			{
				Text += FString::Printf(TEXT(" %s.%s"), *GetNameSafe(Other->GetOwner()), *GetNameSafe(Other));
			}
		}
		return Text.IsEmpty() ? FString(TEXT(" nothing")) : Text;
	}

	bool ShipVolumeIsHeld(const UPrimitiveComponent* Body)
	{
		const AActor* Owner = Body ? Body->GetOwner() : nullptr;
		const UGrabbableComponent* Grabbable = Owner ? Owner->FindComponentByClass<UGrabbableComponent>() : nullptr;
		return Grabbable && Grabbable->IsHeld();
	}

	/** The simulating root body of Actor, or null (pawns never count: players are not pushed in this pass). */
	UPrimitiveComponent* ShipVolumeLooseRoot(AActor* Actor)
	{
		if (!Actor || Actor->IsA<APawn>())
		{
			return nullptr;
		}
		UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
		return (Root && Root->IsSimulatingPhysics()) ? Root : nullptr;
	}

	/** Loose body guard: a body is at rest (a spot worth going back to) under these speeds. */
	constexpr float ShipVolumeGuardRestSpeedCmS = 15.f;
	constexpr float ShipVolumeGuardRestSpinDegS = 30.f;

	/** Loose body guard: a body outside the ship this long (s) after it was last inside is forgotten (unloaded, overboard). */
	constexpr double ShipVolumeGuardForgetSeconds = 10.0;

	/** Loose body guard: a second rescue within this long (s) goes to the cabin floor instead of the last rest spot. */
	constexpr double ShipVolumeGuardRepeatSeconds = 10.0;

	/** Loose body guard: at most this many stuck-probes per look (the rest wait for the next look). */
	constexpr int32 ShipVolumeGuardMaxProbes = 96;

	/** Loose body guard: per-body rescues logged at Warning; later ones at Verbose. */
	constexpr int32 ShipVolumeGuardLoudRescues = 3;

	/** Loose body guard: a rescued body goes this far (cm) above its spot, and is lifted in these steps (up to this many
	 *  times) while something is in the way. */
	constexpr float ShipVolumeGuardRescueLiftCm = 5.f;
	constexpr float ShipVolumeGuardClearStepCm = 15.f;
	constexpr int32 ShipVolumeGuardClearTries = 6;

	/** Body's simple collision bounds in component space (scaled, not rotated), and whether that box is its exact shape:
	 *  one unrotated box, or one convex hull with 8 corners on its bounds (an imported UCX box). False = no collision. */
	bool ShipVolumeBodyLocalBox(const UPrimitiveComponent* Body, FBox& OutBox, bool& bOutBoxShaped)
	{
		bOutBoxShaped = false;
		// GetBodySetup is not const (it only reads here)
		UBodySetup* Setup = Body ? const_cast<UPrimitiveComponent*>(Body)->GetBodySetup() : nullptr;
		if (!Setup)
		{
			return false;
		}
		const FKAggregateGeom& Geom = Setup->AggGeom;
		// Unscaled, then scaled per axis: CalcAABB with a non-uniform scale gave a 300 x 80 x 40 box (the engine cube
		// scaled 3 x 0.8 x 0.4) as 40 x 40 x 52 (the canoe stand-in planned as a small crate, 14d)
		const FVector Scale = Body->GetComponentTransform().GetScale3D();
		const FBox Unscaled = Geom.CalcAABB(FTransform::Identity);
		if (!Unscaled.IsValid)
		{
			return false;
		}
		const FVector A = Unscaled.Min * Scale;
		const FVector B = Unscaled.Max * Scale;
		OutBox = FBox(A.ComponentMin(B), A.ComponentMax(B));
		if (Geom.GetElementCount() != 1)
		{
			return true;
		}
		if (Geom.BoxElems.Num() == 1)
		{
			bOutBoxShaped = Geom.BoxElems[0].Rotation.IsNearlyZero(0.5f);
		}
		else if (Geom.ConvexElems.Num() == 1)
		{
			const FKConvexElem& Convex = Geom.ConvexElems[0];
			if (Convex.VertexData.Num() == 8 && Convex.GetTransform().GetRotation().IsIdentity(1.e-3f))
			{
				const FBox& Elem = Convex.ElemBox;
				const float Tolerance = 0.5f + 0.01f * Elem.GetSize().GetMax();
				bool bAllCorners = true;
				for (const FVector& Vertex : Convex.VertexData)
				{
					const bool bCornerX = FMath::Abs(Vertex.X - Elem.Min.X) <= Tolerance || FMath::Abs(Vertex.X - Elem.Max.X) <= Tolerance;
					const bool bCornerY = FMath::Abs(Vertex.Y - Elem.Min.Y) <= Tolerance || FMath::Abs(Vertex.Y - Elem.Max.Y) <= Tolerance;
					const bool bCornerZ = FMath::Abs(Vertex.Z - Elem.Min.Z) <= Tolerance || FMath::Abs(Vertex.Z - Elem.Max.Z) <= Tolerance;
					if (!(bCornerX && bCornerY && bCornerZ))
					{
						bAllCorners = false;
						break;
					}
				}
				bOutBoxShaped = bAllCorners;
			}
		}
		return true;
	}
}

AShipInteriorVolume::AShipInteriorVolume()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;	// forces land in this frame's physics step

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(600.f, 300.f, 200.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);
	Box->SetHiddenInGame(true);
	Box->ShapeColor = FColor(80, 200, 255);

#if WITH_EDITORONLY_DATA
	AftArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("AftArrow"));
	if (AftArrow)
	{
		AftArrow->SetupAttachment(Box);
		AftArrow->ArrowColor = FColor(255, 120, 40);
		AftArrow->ArrowSize = 4.f;
		AftArrow->bIsScreenSizeScaled = false;
	}
#endif

	CameraShakeClass = UShipRumbleCameraShake::StaticClass();

	// Launch: knocks count 10x while the ship climbs, on up to ImpactScaleMaxClosingCmS (100) of linear closing speed.
	// Round 2 test at 6x: a run's hardest knock closed at 35-60 cm/s (counted 200-330), so Fragile dented 1 run in 6 and
	// Standard never. At 10x the same knocks count 350-600: Fragile (300) dents nearly every launch, Standard (500) when its
	// knock closes at 50+ (some launches), Small (700) needs 70+ (a jolt at gyro-off intensity: rare). Heavy dented 5 runs
	// in 6 at its old 350; its threshold is now 450 (DA_CrateType_Heavy, needs 45+: some launches). Placed volumes pick
	// this up unless they override it.
	LaunchShakeTuning.ImpactSpeedScale = 10.f;

	// Docking brake (Docs/ArrivalUnload_Plan.md section 2): about 0.3 g toward the nose with small jolts, ramped in and
	// out, over the plan's T+0.5..T+7 s. Friction is not scaled by the envelope, so a crate (mu 0.8) only gains speed
	// while envelope x (0.30 + 0.75 x 0.8) > 0.8, i.e. above 89 % envelope: short ramps, so most of the 6.5 s pushes.
	// At full strength the net push is 0.1 g and the crate settles where the speed taper balances friction, about
	// 55 cm/s; 4.5 s at that is about 2.3-2.8 m up the hold (2-player test of 0.25 g / 60 cm/s / 1.5 s ramps: 1.3-1.8 m).
	// The cart (friction 0.1) runs at about 70 cm/s, about 3.4 m.
	DockingBrakeTuning.PushDirection = EShipPushDirection::Nose;
	DockingBrakeTuning.DurationSeconds = 6.5f;
	DockingBrakeTuning.RampUpSeconds = 1.f;
	DockingBrakeTuning.RampDownSeconds = 1.f;
	DockingBrakeTuning.AftAccelG = 0.3f;
	DockingBrakeTuning.AftMaxSpeedCmS = 75.f;
	DockingBrakeTuning.JoltSpeedCmS = 40.f;
	DockingBrakeTuning.JoltIntervalMinSeconds = 0.4f;
	DockingBrakeTuning.JoltIntervalMaxSeconds = 0.9f;
	DockingBrakeTuning.JoltHopRatio = 0.1f;
	DockingBrakeTuning.CameraShakeScale = 0.6f;
	DockingBrakeTuning.ImpactSpeedScale = 4.f;

	bReplicates = true;
	bAlwaysRelevant = true;	// every player needs the shake state, wherever they stand
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(10.f);	// state changes call ForceNetUpdate
}

void AShipInteriorVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AShipInteriorVolume, NetState);
}

void AShipInteriorVolume::BeginPlay()
{
	Super::BeginPlay();
	ShipInteriorVolumeLocal::GShipInteriorVolumeRegistry.AddUnique(this);
}

void AShipInteriorVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShipInteriorVolumeLocal::GShipInteriorVolumeRegistry.RemoveAll([this](const TWeakObjectPtr<AShipInteriorVolume>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == this;
	});
	for (FLocalShake& Shake : LocalShakes)
	{
		APlayerController* PC = Shake.Controller.Get();
		if (PC && PC->PlayerCameraManager && Shake.Instance.IsValid())
		{
			PC->PlayerCameraManager->StopCameraShake(Shake.Instance.Get(), true);
		}
	}
	LocalShakes.Reset();
	RestoreRollGravity();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries (any side)

AShipInteriorVolume* AShipInteriorVolume::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<AShipInteriorVolume>& Entry : ShipInteriorVolumeLocal::GShipInteriorVolumeRegistry)
	{
		if (Entry.IsValid() && Entry->GetWorld() == World)
		{
			return Entry.Get();
		}
	}
	return nullptr;
}

bool AShipInteriorVolume::ContainsPoint(const FVector& WorldPoint) const
{
	if (!Box)
	{
		return false;
	}
	const FVector Local = Box->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector Extent = Box->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FVector AShipInteriorVolume::GetAftDirection() const
{
	// Horizontal: gravity stays world -Z in the hold; the "climb" is the aft push
	const FVector Aft = GetActorForwardVector().GetSafeNormal2D();
	return Aft.IsNearlyZero() ? FVector::ForwardVector : Aft;
}

FVector AShipInteriorVolume::GetSideDirection() const
{
	return FVector::CrossProduct(FVector::UpVector, GetAftDirection()).GetSafeNormal();
}

FVector AShipInteriorVolume::GetAftFaceCentre() const
{
	if (!Box)
	{
		return GetActorLocation();
	}
	return Box->GetComponentTransform().TransformPosition(FVector(Box->GetUnscaledBoxExtent().X, 0.f, 0.f));
}

double AShipInteriorVolume::GetMotionTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

float AShipInteriorVolume::ComputeShakeEnvelope(const FShipShakeParams& Params, double Elapsed)
{
	const float Duration = FMath::Max(Params.DurationSeconds, 0.f);
	if (Elapsed < 0.0 || Elapsed >= Duration)
	{
		return 0.f;
	}
	// Ramps never overlap: if they add up to more than the shake, they share it
	float RampUp = FMath::Max(Params.RampUpSeconds, 0.f);
	float RampDown = FMath::Max(Params.RampDownSeconds, 0.f);
	if (RampUp + RampDown > Duration && RampUp + RampDown > 0.f)
	{
		const float Squeeze = Duration / (RampUp + RampDown);
		RampUp *= Squeeze;
		RampDown *= Squeeze;
	}
	const float T = static_cast<float>(Elapsed);
	float Envelope = 1.f;
	if (RampUp > 0.f && T < RampUp)
	{
		Envelope = T / RampUp;
	}
	if (RampDown > 0.f && T > Duration - RampDown)
	{
		Envelope = FMath::Min(Envelope, (Duration - T) / RampDown);
	}
	return FMath::Clamp(Envelope, 0.f, 1.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Server API

void AShipInteriorVolume::StartLaunchShake(const FShipShakeParams& Params)
{
	// As given: a caller may also pass PushDirection Nose here (the plan's "direction option" route to the brake)
	StartShakeInternal(Params, Params.PushDirection == EShipPushDirection::Nose ? TEXT("Docking brake") : TEXT("Launch shake"));
}

void AShipInteriorVolume::StartDockingBrake(const FShipShakeParams& Params)
{
	FShipShakeParams Brake = Params;
	Brake.PushDirection = EShipPushDirection::Nose;
	StartShakeInternal(Brake, TEXT("Docking brake"));
}

void AShipInteriorVolume::StartShakeInternal(const FShipShakeParams& Params, const TCHAR* Label)
{
	if (!HasAuthority())
	{
		return;
	}
	NetState.bShaking = Params.DurationSeconds > 0.f;
	NetState.ShakeStartServerTime = GetMotionTime();
	NetState.Shake = Params;
	NextJoltTime = NetState.ShakeStartServerTime + FMath::FRandRange(Params.JoltIntervalMinSeconds, FMath::Max(Params.JoltIntervalMinSeconds, Params.JoltIntervalMaxSeconds));
	NextBodyRefreshTime = 0.0;
	PeakPushedBodies = 0;
	SpinClampCount = 0;
	RefreshBodies();
	ForceNetUpdate();

	// Passengers: the brake starts (its jolts follow in ServerTickMotion)
	if (Params.PushDirection == EShipPushDirection::Nose && NetState.bShaking)
	{
		LastDockingBrakeTime = NetState.ShakeStartServerTime;
		const float LaunchAccel = FMath::Max(LaunchShakeTuning.AftAccelG, 0.01f);
		BroadcastMotionImpulse(EShipMotionImpulseKind::DockingBrake, GetNoseDirection(), Params.Intensity * Params.AftAccelG / LaunchAccel);
	}

	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] %s started: %.1f s, %s %.2f g (+%.2f friction relief at the floor) up to %.0f cm/s, jolts %.0f cm/s (hop %.2f) every %.1f-%.1f s, intensity %.1f, spin damping %.1f / cap %.0f deg/s, knocks x%.1f, %d body candidate(s) in the volume"),
		Label, Params.DurationSeconds, Params.PushDirection == EShipPushDirection::Nose ? TEXT("nose") : TEXT("aft"), Params.AftAccelG,
		Params.FloorGripRelief, Params.AftMaxSpeedCmS, Params.JoltSpeedCmS, Params.JoltHopRatio, Params.JoltIntervalMinSeconds,
		Params.JoltIntervalMaxSeconds, Params.Intensity, Params.AngularDamping, Params.MaxAngularSpeedDegS, Params.ImpactSpeedScale,
		CachedBodies.Num());
}

void AShipInteriorVolume::StopShake()
{
	if (!HasAuthority() || !NetState.bShaking)
	{
		return;
	}
	NetState.bShaking = false;
	ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] %s stopped (peak %d bodies pushed in one frame, %d spin clamps)"),
		NetState.Shake.PushDirection == EShipPushDirection::Nose ? TEXT("Docking brake") : TEXT("Launch shake"), PeakPushedBodies, SpinClampCount);
}

void AShipInteriorVolume::StartDraft(const FVector& DoorwayCentre, const FVector& OutwardDir, bool bBurst)
{
	if (!HasAuthority())
	{
		return;
	}
	FVector Outward = OutwardDir.GetSafeNormal();
	if (Outward.IsNearlyZero())
	{
		Outward = GetAftDirection();
	}
	NetState.bDrafting = true;
	NetState.bDraftBurst = bBurst;
	NetState.bDraftStartVented = TTMEvaAccess::IsHoldVented(this);
	NetState.bDraftJettison = false;	// latched on the first tick if the lever's burst caused it (it is set after this)
	NetState.DraftStartServerTime = GetMotionTime();
	NetState.DraftDoorwayCentre = DoorwayCentre;
	NetState.DraftOutwardDir = Outward;
	NextBodyRefreshTime = 0.0;
	RefreshBodies();
	ForceNetUpdate();
	bLoggedDraftJettison = false;
	EndJettisonPaths(TEXT("a new draft"));
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft started (%s) at %s, outward %s, %d body candidate(s)%s"),
		bBurst ? TEXT("burst, then steady") : TEXT("steady"), *DoorwayCentre.ToCompactString(), *Outward.ToCompactString(), CachedBodies.Num(),
		NetState.bDraftStartVented ? TEXT(", the hold already vented (quiet)") : TEXT(""));
}

bool AShipInteriorVolume::IsJettisonBurstNow() const
{
	// The burst's cause lives with the in-flight events (the lever path sets it the same frame it pops the door, after
	// StartDraft): asked here each tick instead of passed through the door pop
	const UInFlightEventComponent* Events = UInFlightEventComponent::Get(this);
	if (!Events)
	{
		return false;
	}
	const FBlowoutNetState& State = Events->GetBlowoutState();
	return State.Phase == EBlowoutPhase::Burst && UInFlightEventComponent::IsJettisonSource(State.Source);
}

float AShipInteriorVolume::GetDraftBurstSeconds() const
{
	return NetState.bDraftJettison ? FMath::Max(DraftTuning.JettisonBurstSeconds, 0.5f) : DraftTuning.BurstSeconds;
}

namespace ShipInteriorVolumeLocal
{
	FShipVolumeFootprint ShipVolumeJettisonFootprint(const UPrimitiveComponent* Body)
	{
		FShipVolumeFootprint Footprint;
		const FTransform& Transform = Body->GetComponentTransform();
		FVector Half = Body->Bounds.BoxExtent;
		FVector BoxCentre = Body->Bounds.Origin;
		FBox LocalBox(ForceInit);
		bool bBoxShapedUnused = false;
		// Upright (or upside down), or a long body tipped up to 45 degrees either way (the launch leaves the canoe with an end
		// up on the luggage rack's base or the hull's curve, and at 30 Hz once upside down): its heading still says which way
		// it lies (the yaw is its long axis's, flattened). Upside down as a world box, the canoe was never turned lengthwise
		// for the doorway and wedged across it (canoeslide, 30 Hz).
		const double UpZ = FMath::Abs(Transform.GetRotation().GetUpVector().Z);
		const bool bLocalBox = UpZ > ShipVolumeJettisonTippedLongUpZ && ShipVolumeBodyLocalBox(Body, LocalBox, bBoxShapedUnused);
		const FVector LocalHalf = bLocalBox ? LocalBox.GetExtent() : FVector::ZeroVector;
		const bool bLong = FMath::Max(LocalHalf.X, LocalHalf.Y) >= ShipVolumeJettisonLongAspect * FMath::Max(FMath::Min(LocalHalf.X, LocalHalf.Y), 1.0);
		Footprint.bOriented = bLocalBox && (UpZ > 0.9 || bLong);
		if (Footprint.bOriented)
		{
			Half = LocalBox.GetExtent();
			BoxCentre = Transform.GetLocation() + Transform.GetRotation().RotateVector(LocalBox.GetCenter());
			Footprint.Yaw = Transform.Rotator().Yaw;
		}
		// The bottom lifted off the floor (the deck, tie-down rings, the rack's 2 cm base plate), the top raised by
		// ShipVolumeJettisonHeadroomCm: a crate rides up a step as it is pushed, and the gap under the luggage rack's
		// bottom shelf looked free to a box exactly its height (C-03 and the cart planned under the rack and wedged, 14c)
		const double Lift = FMath::Clamp(Half.Z * 0.4, 5.0, 15.0);
		Footprint.Half = Half;
		Footprint.QueryHalfZ = FMath::Max(Half.Z + (ShipVolumeJettisonHeadroomCm - Lift) * 0.5, 2.0);
		Footprint.Centre = FVector(BoxCentre.X, BoxCentre.Y, BoxCentre.Z + (Lift + ShipVolumeJettisonHeadroomCm) * 0.5);
		return Footprint;
	}

	/** Jettison, a stuck body: the freest short way out of where it is (its footprint as it stands, a little narrower,
	 *  tested ShipVolumeJettisonEscapeCm away in 16 directions), the one closest to Preferred. Zero if none is free. */
	FVector ShipVolumeJettisonEscapeDirection(const UWorld* World, const UPrimitiveComponent* Body, const FVector& Preferred,
		const TArray<FBox>& Solids)
	{
		const FShipVolumeFootprint Footprint = ShipVolumeJettisonFootprint(Body);
		const FQuat Rotation = Footprint.bOriented ? FRotator(0.f, Footprint.Yaw, 0.f).Quaternion() : FQuat::Identity;
		const FVector Half(Footprint.Half.X * 0.95, Footprint.Half.Y * 0.95, Footprint.QueryHalfZ);
		FVector Best = FVector::ZeroVector;
		double BestScore = -2.0;
		for (int32 Step = 0; Step < 16; ++Step)
		{
			const double Angle = Step * (UE_DOUBLE_TWO_PI / 16.0);
			const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			const double Score = FVector::DotProduct(Direction, Preferred);
			if (Score <= BestScore)
			{
				continue;
			}
			if (!ShipVolumeJettisonCellBlocked(World, Body, Footprint.Centre + Direction * (ShipVolumeJettisonEscapeCm * 0.5), Rotation, Half, &Solids)
				&& !ShipVolumeJettisonCellBlocked(World, Body, Footprint.Centre + Direction * ShipVolumeJettisonEscapeCm, Rotation, Half, &Solids))
			{
				Best = Direction;
				BestScore = Score;
			}
		}
		return Best;
	}
}

bool AShipInteriorVolume::PlanJettisonPath(const UPrimitiveComponent* Body, const FVector& Doorway, const FVector& Outward, FJettisonPath& Path)
{
	using namespace ShipInteriorVolumeLocal;

	const UWorld* World = GetWorld();
	const FVector Out2D = FVector(Outward.X, Outward.Y, 0.0).GetSafeNormal();
	if (!World || !Body || Out2D.IsNearlyZero())
	{
		return false;
	}
	const double StartSeconds = FPlatformTime::Seconds();
	const FVector Lateral = FVector::CrossProduct(Out2D, FVector::UpVector).GetSafeNormal();
	const double Cell = FMath::Clamp(DraftTuning.JettisonCellCm, 10.f, 50.f);
	++Path.Plans;
	Path.PlannedAt = GetMotionTime();	// the same clock as ServerTickMotion's Now
	Path.SlowSince = -1.0;
	Path.Segment = 0;
	Path.Points.Reset();
	Path.bNoPath = false;
	Path.PointYaws.Reset();

	const FShipVolumeFootprint Footprint = ShipVolumeJettisonFootprint(Body);
	const FVector Half = Footprint.Half;
	const double QueryHalfZ = Footprint.QueryHalfZ;
	const FVector Origin = Footprint.Centre;
	const float CurrentYaw = Footprint.Yaw;
	const bool bUpright = Footprint.bOriented;
	const double Inside0 = FVector::DotProduct(Doorway - Origin, Out2D);
	const double DoorLateral = FVector::DotProduct(Doorway - Origin, Lateral);
	const FVector OriginFlat(Origin.X, Origin.Y, 0.0);
	if (Inside0 <= 0.0)
	{
		Path.Points = { OriginFlat, OriginFlat + Out2D * 200.0 };
		Path.bHoldYaw = false;
		return true;
	}

	// Attempts: as it stands with a little clearance, turned lengthwise to the door, then a little narrower
	const float OutYaw = FMath::RadiansToDegrees(FMath::Atan2(Out2D.Y, Out2D.X));
	const float LengthwiseYaw = Half.X >= Half.Y ? OutYaw : OutYaw + 90.f;
	const bool bTryLengthwise = bUpright && FMath::Abs(FMath::FindDeltaAngleDegrees(CurrentYaw, LengthwiseYaw)) > 15.f
		&& FMath::Abs(FMath::FindDeltaAngleDegrees(CurrentYaw, LengthwiseYaw + 180.f)) > 15.f;
	struct FAttempt { float Yaw; double Grow; double Shrink; const TCHAR* Label; double ShiftI = 0.0; double ShiftJ = 0.0; bool bTurn = false; };
	TArray<FAttempt, TInlineAllocator<6>> Attempts;
	// 10 cm clearance first: the body follows its path to within a few cm, and a path grazing the rack's corner caught
	// the heavy crate (14c retest)
	Attempts.Add({ CurrentYaw, 10.0, 1.0, TEXT("as it stands") });
	if (bTryLengthwise)
	{
		Attempts.Add({ LengthwiseYaw, 10.0, 1.0, TEXT("turned lengthwise"), 0.0, 0.0, true });
	}
	Attempts.Add({ CurrentYaw, 2.0, 1.0, TEXT("as it stands, close") });
	Attempts.Add({ CurrentYaw, 0.0, 0.85, TEXT("as it stands, narrow") });
	// The same on a grid shifted half a cell: the Heavy against strapped C-01 had a 21 cm gap to the clamped cart that
	// no 25 cm grid line through its own centre fitted (no path in 2 of 6 runs of case a, headless test, 14c)
	Attempts.Add({ CurrentYaw, 0.0, 0.85, TEXT("as it stands, narrow, shifted grid"), 0.5, 0.0 });
	Attempts.Add({ CurrentYaw, 0.0, 0.85, TEXT("as it stands, narrow, shifted grid"), 0.5, 0.5 });

	const int32 IMin = FMath::Min(FMath::FloorToInt32((DoorLateral - ShipVolumeJettisonGridSideCm) / Cell), -2);
	const int32 IMax = FMath::Max(FMath::CeilToInt32((DoorLateral + ShipVolumeJettisonGridSideCm) / Cell), 2);
	const int32 JMin = -FMath::CeilToInt32(ShipVolumeJettisonGridBackCm / Cell);
	int32 TotalQueries = 0;
	TArray<FBox> Solids;
	ShipVolumeJettisonGatherSolids(World, Body, this->Box ? this->Box->Bounds.GetBox() : FBox(ForceInit), Solids);

	for (const FAttempt& Attempt : Attempts)
	{
		const FQuat Rotation = bUpright ? FRotator(0.f, Attempt.Yaw, 0.f).Quaternion() : FQuat::Identity;
		// Cell (0, 0) is where the body is now; the rest sit on a grid shifted by Shift (cells) for the shifted attempts
		const FVector Shift = Lateral * (Attempt.ShiftI * Cell) + Out2D * (Attempt.ShiftJ * Cell);
		const int32 IDoor = FMath::RoundToInt32(DoorLateral / Cell - Attempt.ShiftI);
		const FVector QueryHalf(Half.X * Attempt.Shrink + Attempt.Grow, Half.Y * Attempt.Shrink + Attempt.Grow, QueryHalfZ);
		// Out past the door plane by the footprint's depth along the way out, then straight on
		const FVector AxisX = Rotation.GetAxisX();
		const FVector AxisY = Rotation.GetAxisY();
		const double Depth = FMath::Abs(FVector::DotProduct(AxisX, Out2D)) * QueryHalf.X + FMath::Abs(FVector::DotProduct(AxisY, Out2D)) * QueryHalf.Y;
		const int32 JGoal = FMath::CeilToInt32((Inside0 + Depth + 20.0) / Cell - Attempt.ShiftJ);
		const int32 Width = IMax - IMin + 1;
		const int32 Height = JGoal - JMin + 1;
		if (Height < 2 || Width * Height > 20000)
		{
			continue;
		}
		const int32 QueryCap = ShipVolumeJettisonMaxQueries - TotalQueries;
		if (QueryCap < 100)
		{
			break;
		}
		const int32 Count = Width * Height;
		TArray<int8> Occupied;
		Occupied.Init(-1, Count);
		int32 Queries = 0;
		auto IndexOf = [&](int32 I, int32 J) { return (J - JMin) * Width + (I - IMin); };
		auto CellPoint = [&](int32 I, int32 J) { return (I == 0 && J == 0) ? Origin : Origin + Shift + Lateral * (I * Cell) + Out2D * (J * Cell); };
		auto IsFree = [&](int32 I, int32 J) -> bool
		{
			if (I < IMin || I > IMax || J < JMin || J > JGoal)
			{
				return false;
			}
			if (I == 0 && J == 0)
			{
				return true;	// where it is now
			}
			int8& State = Occupied[IndexOf(I, J)];
			if (State < 0)
			{
				if (Queries >= QueryCap)
				{
					return false;
				}
				++Queries;
				State = ShipVolumeJettisonCellBlocked(World, Body, CellPoint(I, J), Rotation, QueryHalf, &Solids) ? 1 : 0;
			}
			return State == 0;
		};
		// A close or narrow attempt still keeps the first attempt's clearance where it can: a cell where the grown
		// footprint would touch costs extra, and the straightening keeps to lines that are clear grown. The narrow path
		// hugged the rack's corner and the Heavy, cutting the bend, caught it at speed (a116, headless test, 14c).
		const bool bClearance = Attempt.Grow < Attempts[0].Grow || Attempt.Shrink < 1.0;
		const FVector WideHalf(Half.X + Attempts[0].Grow, Half.Y + Attempts[0].Grow, QueryHalfZ);
		TArray<int8> Wide;
		if (bClearance)
		{
			Wide.Init(-1, Count);
		}
		auto IsWideFree = [&](int32 I, int32 J) -> bool
		{
			if (!bClearance)
			{
				return IsFree(I, J);
			}
			if (!IsFree(I, J))
			{
				return false;
			}
			if (I == 0 && J == 0)
			{
				return true;
			}
			int8& State = Wide[IndexOf(I, J)];
			if (State < 0)
			{
				if (Queries >= QueryCap)
				{
					return false;
				}
				++Queries;
				State = ShipVolumeJettisonCellBlocked(World, Body, CellPoint(I, J), Rotation, WideHalf, &Solids) ? 1 : 0;
			}
			return State == 0;
		};

		// Turning lengthwise: only where it has room to turn (its footprint at every heading on the way, either way round).
		// Turning in place across the doorway's mouth swung the canoe's end into the frame and it wedged (14d, fail G);
		// with no room here the manoeuvre search after the attempts works it out.
		static const int32 StepI[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
		static const int32 StepJ[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
		float TurnYaw = Attempt.Yaw;
		if (Attempt.bTurn)
		{
			float Delta = FMath::FindDeltaAngleDegrees(CurrentYaw, Attempt.Yaw);
			Delta = Delta > 90.f ? Delta - 180.f : (Delta < -90.f ? Delta + 180.f : Delta);
			const float Turns[2] = { Delta, Delta >= 0.f ? Delta - 180.f : Delta + 180.f };	// the short way, the long way
			// Tested a little tighter than the path (the turn's footprint is already the box at every step of the way)
			const FVector TurnHalf(Half.X + ShipVolumeJettisonManoeuvreGrowCm, Half.Y + ShipVolumeJettisonManoeuvreGrowCm, QueryHalfZ);
			bool bRoom = false;
			float BlockedAt[2] = { 0.f, 0.f };
			for (int32 Way = 0; Way < 2; ++Way)
			{
				const float Turn = Turns[Way];
				const int32 Steps = FMath::Max(FMath::CeilToInt32(FMath::Abs(Turn) / ShipVolumeJettisonTurnStepDeg), 1);
				bool bClear = true;
				for (int32 K = 1; K <= Steps && bClear; ++K)
				{
					++Queries;
					bClear = !ShipVolumeJettisonCellBlocked(World, Body, CellPoint(0, 0), FRotator(0.f, CurrentYaw + Turn * K / Steps, 0.f).Quaternion(),
						TurnHalf, &Solids, true);
					BlockedAt[Way] = Turn * K / Steps;
				}
				if (bClear)
				{
					TurnYaw = CurrentYaw + Turn;
					bRoom = true;
					break;
				}
			}
			if (!bRoom)
			{
				UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison path: %s has no room to turn lengthwise where it is (blocked %.0f deg one way, %.0f the other)"),
					*GetNameSafe(Body->GetOwner()), BlockedAt[0], BlockedAt[1]);
				TotalQueries += Queries;
				continue;
			}
		}

		// A* over the floor, 8 neighbours, no corner cutting; the heuristic is the distance to the doorway's goal row
		TArray<float> Cost;
		Cost.Init(TNumericLimits<float>::Max(), Count);
		TArray<int32> Parent;
		Parent.Init(INDEX_NONE, Count);
		TArray<bool> Closed;
		Closed.Init(false, Count);
		auto Heuristic = [&](int32 I, int32 J)
		{
			const double DI = FMath::Abs(I - IDoor);
			const double DJ = FMath::Max(JGoal - J, 0);
			return static_cast<float>(Cell * (FMath::Max(DI, DJ) + 0.414 * FMath::Min(DI, DJ)));
		};
		using FOpen = TPair<float, int32>;
		auto OpenLess = [](const FOpen& A, const FOpen& B) { return A.Key < B.Key; };
		TArray<FOpen> Open;
		const int32 StartIndex = IndexOf(0, 0);
		Cost[StartIndex] = 0.f;
		Open.HeapPush(FOpen(Heuristic(0, 0), StartIndex), OpenLess);
		int32 GoalIndex = INDEX_NONE;
		int32 Expansions = 0;
		while (Open.Num() > 0 && Expansions < ShipVolumeJettisonMaxExpansions && Queries < QueryCap)
		{
			FOpen Top;
			Open.HeapPop(Top, OpenLess, EAllowShrinking::No);
			const int32 Index = Top.Value;
			if (Closed[Index])
			{
				continue;
			}
			Closed[Index] = true;
			++Expansions;
			const int32 I = Index % Width + IMin;
			const int32 J = Index / Width + JMin;
			if (J >= JGoal)
			{
				GoalIndex = Index;
				break;
			}
			for (int32 Step = 0; Step < 8; ++Step)
			{
				const int32 NI = I + StepI[Step];
				const int32 NJ = J + StepJ[Step];
				const bool bDiagonal = Step >= 4;
				if (!IsFree(NI, NJ) || (bDiagonal && (!IsFree(NI, J) || !IsFree(I, NJ))))
				{
					continue;
				}
				const int32 Next = IndexOf(NI, NJ);
				const float NewCost = Cost[Index] + static_cast<float>(Cell * (bDiagonal ? UE_SQRT_2 : 1.0)
					* (bClearance && !IsWideFree(NI, NJ) ? ShipVolumeJettisonTightCost : 1.0));
				if (!Closed[Next] && NewCost < Cost[Next])
				{
					Cost[Next] = NewCost;
					Parent[Next] = Index;
					Open.HeapPush(FOpen(NewCost + Heuristic(NI, NJ), Next), OpenLess);
				}
			}
		}
		if (GoalIndex == INDEX_NONE)
		{
			TotalQueries += Queries;
			continue;
		}

		// The cells back to the start
		TArray<FIntPoint> Cells;
		for (int32 Index = GoalIndex; Index != INDEX_NONE; Index = Parent[Index])
		{
			Cells.Add(FIntPoint(Index % Width + IMin, Index / Width + JMin));
		}
		Algo::Reverse(Cells);
		auto LineClearBy = [&](const FIntPoint& A, const FIntPoint& B, bool bWideLine)
		{
			const FVector2D From(A.X, A.Y);
			const FVector2D To(B.X, B.Y);
			const int32 Steps = FMath::Max(FMath::CeilToInt32(FVector2D::Distance(From, To) * 2.0), 1);
			for (int32 Step = 1; Step < Steps; ++Step)
			{
				const FVector2D Sample = FMath::Lerp(From, To, static_cast<double>(Step) / Steps);
				const int32 I0 = FMath::FloorToInt32(Sample.X);
				const int32 J0 = FMath::FloorToInt32(Sample.Y);
				const int32 I1 = FMath::CeilToInt32(Sample.X);
				const int32 J1 = FMath::CeilToInt32(Sample.Y);
				auto Free = [&](int32 I, int32 J) { return bWideLine ? IsWideFree(I, J) : IsFree(I, J); };
				if (!Free(I0, J0) || !Free(I1, J0) || !Free(I0, J1) || !Free(I1, J1))
				{
					return false;
				}
			}
			return true;
		};
		auto LineClear = [&](const FIntPoint& A, const FIntPoint& B) { return LineClearBy(A, B, false); };
		// The approach: on the doorway's centre line ShipVolumeJettisonApproachCm before its plane (plus the body's
		// longest half), then straight out, if that is clear. The shortest path hugged the bulkhead and jogged into the
		// opening 30 cm before it; at speed the Heavy hit the frame and wedged (headless test, 14c).
		const double LongHalf = FMath::Max(QueryHalf.X, QueryHalf.Y);
		const double ApproachCm = GShipVolumeJettisonApproachOverride != 0.f ? GShipVolumeJettisonApproachOverride : ShipVolumeJettisonApproachCm;
		const FIntPoint Approach(IDoor, FMath::FloorToInt32((Inside0 - LongHalf - ApproachCm) / Cell - Attempt.ShiftJ));
		const FIntPoint Exit(IDoor, JGoal);
		int32 Pin = INDEX_NONE;
		if (ApproachCm >= 0.0 && Approach.Y > 0 && IsFree(Approach.X, Approach.Y) && IsFree(Exit.X, Exit.Y) && LineClear(Approach, Exit))
		{
			// Joined from the earliest cell of the last run that sees the approach point: a long shallow diagonal onto
			// the centre line, not a sideways jog with two right-angle bends
			int32 Join = INDEX_NONE;
			for (int32 Index = Cells.Num() - 1; Index >= 0; --Index)
			{
				if (Cells[Index].Y > Approach.Y)
				{
					continue;
				}
				if (LineClear(Cells[Index], Approach))
				{
					Join = Index;
				}
				else if (Join != INDEX_NONE)
				{
					break;
				}
			}
			if (Join != INDEX_NONE)
			{
				Cells.SetNum(Join + 1);
				if (Cells.Last() != Approach)
				{
					Cells.Add(Approach);
				}
				Pin = Cells.Num() - 1;
				Cells.Add(Exit);
			}
		}

		// Straightened: from each kept cell, the farthest later one in a clear line (never past the approach)
		TArray<int32> Kept = { 0 };
		for (int32 From = 0; From < Cells.Num() - 1;)
		{
			const int32 Farthest = (Pin != INDEX_NONE && From < Pin) ? Pin : Cells.Num() - 1;
			int32 To = Farthest;
			if (bClearance)
			{
				// Clear grown first; where nothing is (a tight spot), clear as planned
				while (To > From + 1 && !LineClearBy(Cells[From], Cells[To], true))
				{
					--To;
				}
				if (To == From + 1)
				{
					To = Farthest;
				}
				else
				{
					Kept.Add(To);
					From = To;
					continue;
				}
			}
			while (To > From + 1 && !LineClear(Cells[From], Cells[To]))
			{
				--To;
			}
			Kept.Add(To);
			From = To;
		}
		TArray<FIntPoint> Final;
		for (const int32 Keep : Kept)
		{
			Final.Add(Cells[Keep]);
		}
		const bool bApproach = Pin != INDEX_NONE;

		double Length = 0.0;
		for (const FIntPoint& C : Final)
		{
			const FVector Point = CellPoint(C.X, C.Y);
			const FVector Flat(Point.X, Point.Y, 0.0);
			if (Path.Points.Num() > 0)
			{
				Length += FVector::Dist(Path.Points.Last(), Flat);
			}
			Path.Points.Add(Flat);
		}
		TotalQueries += Queries;	// with the straightening's few extra
		Path.Points.Add(Path.Points.Last() + Out2D * 200.0);
		Path.PlanYaw = TurnYaw;
		Path.bHoldYaw = bUpright;
		const double Ms = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
		++JettisonPlanTotal;
		JettisonPlanTotalMs += Ms;
		JettisonPlanMaxMs = FMath::Max(JettisonPlanMaxMs, Ms);
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison path: %s from %s, %s, %d waypoint(s)%s, %.0f cm to the door plane and out (plan %d, %d cell(s) tested, %.2f ms)"),
			*GetNameSafe(Body->GetOwner()), *OriginFlat.ToCompactString(), Attempt.Label, Final.Num(), bApproach ? TEXT(" on the door's centre line") : TEXT(""),
			Length, Path.Plans, TotalQueries, Ms);
		{
			FString Waypoints;
			for (const FVector& Point : Path.Points)
			{
				Waypoints += FString::Printf(TEXT(" (%.0f,%.0f)"), Point.X, Point.Y);
			}
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison path: %s waypoints%s, footprint half (%.0f, %.0f, %.0f) at yaw %.0f, z %.0f"),
				*GetNameSafe(Body->GetOwner()), *Waypoints, Half.X, Half.Y, QueryHalfZ, Attempt.Yaw, Origin.Z);
		}
		return true;
	}

	// No way out at one heading: a long upright body searches headings as well (cells x headings)
	const double LongHalf = FMath::Max(Half.X, Half.Y);
	const double ShortHalf = FMath::Max(FMath::Min(Half.X, Half.Y), 1.0);
	if (bUpright && LongHalf / ShortHalf >= ShipVolumeJettisonLongAspect)
	{
		// Clear by the paths' 10 cm first (at 4 cm the canoe, a little behind its heading, caught the rack's foot plate at
		// 120 Hz), then closer (the doorway's mouth), then its bare box (the launch left the canoe pressed to the rack, and
		// every move from there touched it grown)
		for (const double Grow : { 10.0, ShipVolumeJettisonManoeuvreGrowCm, 0.0 })
		{
			const int32 Headings = FMath::RoundToInt32(180.0 / ShipVolumeJettisonTurnStepDeg);
			const FVector QueryHalf(Half.X + Grow, Half.Y + Grow, QueryHalfZ);
			const int32 JLow = JMin - FMath::CeilToInt32(ShipVolumeJettisonTurnBackCm / Cell);
			TArray<int32, TInlineAllocator<18>> GoalJ;
			int32 JHigh = 0;
			int32 JGoalMin = TNumericLimits<int32>::Max();
			for (int32 K = 0; K < Headings; ++K)
			{
				const FQuat Rotation = FRotator(0.f, CurrentYaw + K * ShipVolumeJettisonTurnStepDeg, 0.f).Quaternion();
				const double Depth = FMath::Abs(FVector::DotProduct(Rotation.GetAxisX(), Out2D)) * QueryHalf.X
					+ FMath::Abs(FVector::DotProduct(Rotation.GetAxisY(), Out2D)) * QueryHalf.Y;
				GoalJ.Add(FMath::CeilToInt32((Inside0 + Depth + 20.0) / Cell));
				JHigh = FMath::Max(JHigh, GoalJ.Last());
				JGoalMin = FMath::Min(JGoalMin, GoalJ.Last());
			}
			const int32 Width = IMax - IMin + 1;
			const int32 Height = JHigh - JLow + 1;
			const int32 Count = Width * Height * Headings;
			if (Count <= 200000)
			{
				auto IndexOf = [&](int32 I, int32 J, int32 K) { return ((J - JLow) * Width + (I - IMin)) * Headings + K; };
				auto CellPoint = [&](int32 I, int32 J) { return (I == 0 && J == 0) ? Origin : Origin + Lateral * (I * Cell) + Out2D * (J * Cell); };
				int32 Queries = 0;
				// An overlapping start: the launch left it on or against something (the canoe with an end up on the luggage
				// rack's base, or up the hull's curve at the side) and every move from there touched it, so it had no way
				// out at all and was pulled straight at the door for the whole burst (canoeslide, 120 Hz). Near the start a
				// state may overlap what the start overlaps, as long as it is no deeper in: the search backs it out.
				const FQuat StartRotation = FRotator(0.f, CurrentYaw, 0.f).Quaternion();
				TArray<const UPrimitiveComponent*> StartComponents;
				TArray<FBox> StartSolids;
				TArray<FBox> OtherSolids;
				{
					FCollisionObjectQueryParams Objects;
					Objects.AddObjectTypesToQuery(ECC_WorldStatic);
					Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
					Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
					FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeJettisonStartOverlap), false, Body->GetOwner());
					TArray<FOverlapResult> Overlaps;
					World->OverlapMultiByObjectType(Overlaps, Origin, StartRotation, Objects, FCollisionShape::MakeBox(QueryHalf), Params);
					for (const FOverlapResult& Overlap : Overlaps)
					{
						if (ShipVolumeJettisonIsObstacle(Body, Overlap.GetComponent()))
						{
							StartComponents.AddUnique(Overlap.GetComponent());
						}
					}
					for (const FBox& Solid : Solids)
					{
						(ShipVolumeJettisonSolidDepth(Origin, StartRotation, QueryHalf, Solid) > 0.0 ? StartSolids : OtherSolids).Add(Solid);
					}
				}
				const bool bStartOverlaps = StartComponents.Num() > 0 || StartSolids.Num() > 0;
				auto StartDepth = [&](const FVector& Centre, const FQuat& Rotation)
				{
					double Depth = 0.0;
					for (const UPrimitiveComponent* Other : StartComponents)
					{
						Depth += ShipVolumeJettisonComponentDepth(Other, Centre, Rotation, QueryHalf);
					}
					for (const FBox& Solid : StartSolids)
					{
						Depth += ShipVolumeJettisonSolidDepth(Centre, Rotation, QueryHalf, Solid);
					}
					return static_cast<float>(Depth);
				};
				// Per state: -2 not tested, -1 blocked, 0 free, above 0 how deep it is in what the start overlaps
				TArray<float> Occupied;
				Occupied.Init(-2.f, Count);
				auto StateOf = [&](int32 I, int32 J, int32 K) -> float
				{
					if (I < IMin || I > IMax || J < JLow || J > JHigh)
					{
						return -1.f;
					}
					float& State = Occupied[IndexOf(I, J, K)];
					if (State < -1.5f)
					{
						if (Queries >= ShipVolumeJettisonManoeuvreMaxQueries)
						{
							return -1.f;
						}
						++Queries;
						const FQuat Rotation = FRotator(0.f, CurrentYaw + K * ShipVolumeJettisonTurnStepDeg, 0.f).Quaternion();
						const bool bNearStart = FMath::Abs(I) <= ShipVolumeJettisonUnwedgeCells && FMath::Abs(J) <= ShipVolumeJettisonUnwedgeCells
							&& FMath::Min(K, Headings - K) <= ShipVolumeJettisonUnwedgeTurns;
						if (I == 0 && J == 0 && K == 0)
						{
							State = bStartOverlaps ? FMath::Max(StartDepth(Origin, Rotation), 0.f) : 0.f;
						}
						else if (bStartOverlaps && bNearStart)
						{
							State = ShipVolumeJettisonCellBlocked(World, Body, CellPoint(I, J), Rotation, QueryHalf, &OtherSolids, true, &StartComponents)
								? -1.f : StartDepth(CellPoint(I, J), Rotation);
						}
						else
						{
							State = ShipVolumeJettisonCellBlocked(World, Body, CellPoint(I, J), Rotation, QueryHalf, &Solids, true) ? -1.f : 0.f;
						}
					}
					return State;
				};
				// A move from a state of depth From: into a free state, or one no deeper in what the start overlaps
				auto CanEnter = [&](int32 I, int32 J, int32 K, float From)
				{
					const float State = StateOf(I, J, K);
					return State == 0.f || (State > 0.f && State <= From + ShipVolumeJettisonUnwedgeSlackCm);
				};
				static const int32 ManoeuvreStepI[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
				static const int32 ManoeuvreStepJ[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
				// A heading step costs its end's sweep (the long half x the angle): spinning for nothing is not free
				const float TurnCost = static_cast<float>(LongHalf * FMath::DegreesToRadians(ShipVolumeJettisonTurnStepDeg));
				// Each cell moved still across the way out costs a little more (up to ShipVolumeJettisonManoeuvreAcrossCost
				// x a cell), so it turns lengthwise early and crosses the hold lengthwise. Turning late, the proxy canoe's
				// corner caught the hull's floor joint at y -800 still turned 20 degrees (120 Hz).
				TArray<float, TInlineAllocator<18>> AcrossCost;
				for (int32 K = 0; K < Headings; ++K)
				{
					const FVector Long = FRotator(0.f, CurrentYaw + K * ShipVolumeJettisonTurnStepDeg, 0.f).Quaternion().GetAxisX() * (Half.X >= Half.Y ? 1.0 : 0.0)
						+ FRotator(0.f, CurrentYaw + K * ShipVolumeJettisonTurnStepDeg, 0.f).Quaternion().GetAxisY() * (Half.X >= Half.Y ? 0.0 : 1.0);
					AcrossCost.Add(static_cast<float>(Cell * ShipVolumeJettisonManoeuvreAcrossCost * FVector::CrossProduct(Long, Out2D).Size()));
				}
				auto Heuristic = [&](int32 I, int32 J)
				{
					const double DI = FMath::Abs(I * Cell - DoorLateral) / Cell;
					const double DJ = FMath::Max(JGoalMin - J, 0);
					return static_cast<float>(Cell * (FMath::Max(DI, DJ) + 0.414 * FMath::Min(DI, DJ)));
				};
				TArray<float> Cost;
				Cost.Init(TNumericLimits<float>::Max(), Count);
				TArray<int32> Parent;
				Parent.Init(INDEX_NONE, Count);
				TArray<bool> Closed;
				Closed.Init(false, Count);
				using FOpen = TPair<float, int32>;
				auto OpenLess = [](const FOpen& A, const FOpen& B) { return A.Key < B.Key; };
				TArray<FOpen> Open;
				const int32 StartIndex = IndexOf(0, 0, 0);
				Cost[StartIndex] = 0.f;
				Open.HeapPush(FOpen(Heuristic(0, 0), StartIndex), OpenLess);
				int32 GoalIndex = INDEX_NONE;
				int32 Expansions = 0;
				while (Open.Num() > 0 && Expansions < ShipVolumeJettisonManoeuvreMaxExpansions && Queries < ShipVolumeJettisonManoeuvreMaxQueries)
				{
					FOpen Top;
					Open.HeapPop(Top, OpenLess, EAllowShrinking::No);
					const int32 Index = Top.Value;
					if (Closed[Index])
					{
						continue;
					}
					Closed[Index] = true;
					++Expansions;
					const int32 K = Index % Headings;
					const int32 I = (Index / Headings) % Width + IMin;
					const int32 J = (Index / Headings) / Width + JLow;
					if (J >= GoalJ[K])
					{
						GoalIndex = Index;
						break;
					}
					const float Here = FMath::Max(StateOf(I, J, K), 0.f);
					// Turning on the spot (a heading step at the same cell). Without it every turn was also a cell step and the
					// canoe, wedged across the hold against the luggage rack, shuffled 25 cm back and forth per 10 degrees
					// (2-3 s of a 3.5 s burst, canoeslide at 120 Hz).
					for (int32 Turn = -1; Turn <= 1; Turn += 2)
					{
						const int32 NK = (K + Turn + Headings) % Headings;
						if (!CanEnter(I, J, NK, Here))
						{
							continue;
						}
						const int32 Next = IndexOf(I, J, NK);
						const float NewCost = Cost[Index] + TurnCost;
						if (!Closed[Next] && NewCost < Cost[Next])
						{
							Cost[Next] = NewCost;
							Parent[Next] = Index;
							Open.HeapPush(FOpen(NewCost + Heuristic(I, J), Next), OpenLess);
						}
					}
					for (int32 Step = 0; Step < 8; ++Step)
					{
						for (int32 Turn = -1; Turn <= 1; ++Turn)
						{
							const int32 NI = I + ManoeuvreStepI[Step];
							const int32 NJ = J + ManoeuvreStepJ[Step];
							const int32 NK = (K + Turn + Headings) % Headings;
							const bool bDiagonal = Step >= 4;
							// Free at its new heading, and the new cell at the old heading too (the turn's sweep, roughly)
							if (!CanEnter(NI, NJ, NK, Here) || (Turn != 0 && !CanEnter(NI, NJ, K, Here))
								|| (bDiagonal && (!CanEnter(NI, J, NK, Here) || !CanEnter(I, NJ, NK, Here))))
							{
								continue;
							}
							const int32 Next = IndexOf(NI, NJ, NK);
							const float NewCost = Cost[Index] + static_cast<float>(Cell * (bDiagonal ? UE_SQRT_2 : 1.0)) + (Turn != 0 ? TurnCost : 0.f) + AcrossCost[NK];
							if (!Closed[Next] && NewCost < Cost[Next])
							{
								Cost[Next] = NewCost;
								Parent[Next] = Index;
								Open.HeapPush(FOpen(NewCost + Heuristic(NI, NJ), Next), OpenLess);
							}
						}
					}
				}
				if (GoalIndex != INDEX_NONE)
				{
					// The states back to the start; kept where the move (cell step or turn) changes
					TArray<FIntVector> States;
					for (int32 Index = GoalIndex; Index != INDEX_NONE; Index = Parent[Index])
					{
						States.Add(FIntVector((Index / Headings) % Width + IMin, (Index / Headings) / Width + JLow, Index % Headings));
					}
					Algo::Reverse(States);
					// Headings unwrapped (K 17 to 0 is a 10 deg turn, not 170)
					TArray<float> Yaws;
					for (int32 Index = 0; Index < States.Num(); ++Index)
					{
						float Yaw = CurrentYaw + States[Index].Z * ShipVolumeJettisonTurnStepDeg;
						if (Index > 0)
						{
							Yaw = Yaws.Last() + FMath::FindDeltaAngleDegrees(Yaws.Last(), Yaw);
							const float Step = Yaw - Yaws.Last();
							Yaw = Step > 90.f ? Yaw - 180.f : (Step < -90.f ? Yaw + 180.f : Yaw);
						}
						Yaws.Add(Yaw);
					}
					Path.Points.Reset();
					Path.PointYaws.Reset();
					double Length = 0.0;
					for (int32 Index = 0; Index < States.Num(); ++Index)
					{
						const bool bEnd = Index == 0 || Index == States.Num() - 1;
						if (!bEnd)
						{
							const FIntVector In = States[Index] - States[Index - 1];
							const FIntVector OutMove = States[Index + 1] - States[Index];
							const bool bSameMove = In.X == OutMove.X && In.Y == OutMove.Y
								&& FMath::IsNearlyEqual(Yaws[Index] - Yaws[Index - 1], Yaws[Index + 1] - Yaws[Index], 1.f);
							if (bSameMove)
							{
								continue;
							}
						}
						const FVector Point = CellPoint(States[Index].X, States[Index].Y);
						const FVector Flat(Point.X, Point.Y, 0.0);
						if (Path.Points.Num() > 0)
						{
							Length += FVector::Dist(Path.Points.Last(), Flat);
						}
						Path.Points.Add(Flat);
						Path.PointYaws.Add(Yaws[Index]);
					}
					Path.Points.Add(Path.Points.Last() + Out2D * 200.0);
					Path.PointYaws.Add(Yaws.Last());
					Path.PlanYaw = Yaws.Last();
					Path.bHoldYaw = true;
					const double Ms = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
					++JettisonPlanTotal;
					JettisonPlanTotalMs += Ms;
					JettisonPlanMaxMs = FMath::Max(JettisonPlanMaxMs, Ms);
					UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison path: %s from %s, manoeuvred (turning %.0f deg on the way)%s, %d waypoint(s), %.0f cm to the door plane and out (plan %d, %d + %d cell(s) tested, %d expanded, %.2f ms)"),
						*GetNameSafe(Body->GetOwner()), *OriginFlat.ToCompactString(), Yaws.Last() - CurrentYaw,
						bStartOverlaps ? *FString::Printf(TEXT(", backing out of %d thing(s) %.0f cm deep"), StartComponents.Num() + StartSolids.Num(), Occupied[StartIndex]) : TEXT(""),
						Path.Points.Num() - 1, Length, Path.Plans, TotalQueries, Queries, Expansions, Ms);
					if (UE_LOG_ACTIVE(LogCargoPhysics, Verbose))
					{
						FString Waypoints;
						for (int32 Index = 0; Index < Path.Points.Num(); ++Index)
						{
							Waypoints += FString::Printf(TEXT(" (%.0f,%.0f @%.0f)"), Path.Points[Index].X, Path.Points[Index].Y, Path.PointYaws[Index]);
						}
						UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison path: %s waypoints%s"), *GetNameSafe(Body->GetOwner()), *Waypoints);
					}
					return true;
				}
				UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison path: %s found no manoeuvre %.0f cm clear (%d cell(s) tested, %d expanded)"),
					*GetNameSafe(Body->GetOwner()), Grow, Queries, Expansions);
				if (Expansions <= 1 && UE_LOG_ACTIVE(LogCargoPhysics, Verbose))
				{
					const FQuat Rotation0 = FRotator(0.f, CurrentYaw, 0.f).Quaternion();
					UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison path: %s at its start (yaw %.0f, half %s, z %.0f):%s"), *GetNameSafe(Body->GetOwner()),
						CurrentYaw, *QueryHalf.ToCompactString(), Origin.Z, *ShipVolumeJettisonDescribeBlock(World, Body, Origin, Rotation0, QueryHalf, Solids));
					for (int32 Step = 0; Step < 4; ++Step)
					{
						UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison path: %s a cell %s:%s"), *GetNameSafe(Body->GetOwner()),
							Step == 0 ? TEXT("+lateral") : (Step == 1 ? TEXT("-lateral") : (Step == 2 ? TEXT("out") : TEXT("in"))),
							*ShipVolumeJettisonDescribeBlock(World, Body, CellPoint(ManoeuvreStepI[Step], ManoeuvreStepJ[Step]), Rotation0, QueryHalf, Solids));
					}
				}
				TotalQueries += Queries;
			}
		}
	}

	const double Ms = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	++JettisonPlanTotal;
	++JettisonNoPathTotal;
	JettisonPlanTotalMs += Ms;
	JettisonPlanMaxMs = FMath::Max(JettisonPlanMaxMs, Ms);
	Path.bNoPath = true;
	UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] Jettison path: none for %s from %s (%d attempt(s), %d cell(s) tested, %.2f ms): it is pulled straight at the door"),
		*GetNameSafe(Body->GetOwner()), *OriginFlat.ToCompactString(), Attempts.Num(), TotalQueries, Ms);
	if (UE_LOG_ACTIVE(LogCargoPhysics, Verbose))
	{
		const FQuat Rotation0 = bUpright ? FRotator(0.f, CurrentYaw, 0.f).Quaternion() : FQuat::Identity;
		const FVector Half0(Half.X, Half.Y, QueryHalfZ);
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison path: %s tilted %.0f deg (%s footprint), half %s, z %.0f, at its start:%s; a cell in:%s; a cell out:%s"),
			*GetNameSafe(Body->GetOwner()), FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Body->GetUpVector().Z, -1.0, 1.0))),
			bUpright ? TEXT("oriented") : TEXT("world box"), *Half0.ToCompactString(), Origin.Z,
			*ShipVolumeJettisonDescribeBlock(World, Body, Origin, Rotation0, Half0, Solids),
			*ShipVolumeJettisonDescribeBlock(World, Body, Origin - Out2D * Cell, Rotation0, Half0, Solids),
			*ShipVolumeJettisonDescribeBlock(World, Body, Origin + Out2D * Cell, Rotation0, Half0, Solids));
	}
	return false;
}

void AShipInteriorVolume::SteerJettison(UPrimitiveComponent* Body, const FVector& Centre, const FVector& Velocity, const FVector& Doorway,
	const FVector& Outward, float MaxAccel, double Now, FVector& Accel, FVector& BaseAccel, FVector& TorqueAccel)
{
	using namespace ShipInteriorVolumeLocal;

	const FVector Out2D = FVector(Outward.X, Outward.Y, 0.0).GetSafeNormal();
	if (!Body || Out2D.IsNearlyZero() || MaxAccel <= 0.f)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	const FVector Flat(Centre.X, Centre.Y, 0.0);
	const FVector Velocity2D(Velocity.X, Velocity.Y, 0.0);
	const double Inside = FVector::DotProduct(Doorway - Centre, Out2D);
	const float MaxSpeed = GShipVolumeJettisonMaxSpeedOverride > 0.f ? GShipVolumeJettisonMaxSpeedOverride : DraftTuning.JettisonMaxSpeedCmS;
	const float CornerSpeedTuning = GShipVolumeJettisonCornerSpeedOverride > 0.f ? GShipVolumeJettisonCornerSpeedOverride : DraftTuning.JettisonCornerSpeedCmS;
	const float SteerSeconds = GShipVolumeJettisonSteerSecondsOverride > 0.f ? GShipVolumeJettisonSteerSecondsOverride : DraftTuning.JettisonSteerSeconds;

	const TWeakObjectPtr<UPrimitiveComponent> Key(Body);
	FJettisonPath* Path = JettisonPaths.Find(Key);
	if (!Path && Inside > 0.0 && JettisonPlansThisFrame < ShipVolumeJettisonPlansPerFrame)
	{
		++JettisonPlansThisFrame;
		Path = &JettisonPaths.Add(Key);
		PlanJettisonPath(Body, Doorway, Outward, *Path);
	}

	if (Path && Path->bSlippery && FVector::DistSquared2D(Centre, Path->SlipperyFrom) > FMath::Square(ShipVolumeJettisonSlipperyFreeCm))
	{
		SetJettisonSlippery(Body, *Path, false, TEXT("moved clear"));
	}

	// A manoeuvre's turn on the spot (a segment of no length between two headings): how far it still has to turn (deg)
	auto TurnOnSpotLeft = [&Path, Body](int32 Segment)
	{
		if (!Path || Path->bNoPath || Path->PointYaws.Num() != Path->Points.Num() || Segment < 0 || Segment + 1 >= Path->Points.Num()
			|| FVector::DistSquared2D(Path->Points[Segment], Path->Points[Segment + 1]) > 1.0)
		{
			return 0.f;
		}
		float Error = FMath::FindDeltaAngleDegrees(Body->GetComponentRotation().Yaw, Path->PointYaws[Segment + 1]);
		Error = Error > 90.f ? Error - 180.f : (Error < -90.f ? Error + 180.f : Error);	// boxes look the same turned 180
		return FMath::Abs(Error);
	};

	// Wait for a long body ahead that is still turning (nearer the door, on a manoeuvre, well off its last heading)
	const UPrimitiveComponent* YieldTo = nullptr;
	FVector YieldAway = FVector::ZeroVector;
	double YieldGap = 0.0;
	if (Inside > 0.0 && Path)
	{
		for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FJettisonPath>& Entry : JettisonPaths)
		{
			const UPrimitiveComponent* Other = Entry.Key.Get();
			const FJettisonPath& OtherPath = Entry.Value;
			if (!Other || Other == Body || OtherPath.bNoPath || OtherPath.Points.Num() < 2 || OtherPath.PointYaws.Num() != OtherPath.Points.Num())
			{
				continue;
			}
			const float* Waited = Path->YieldWaited.Find(TWeakObjectPtr<const UPrimitiveComponent>(Other));
			if (Waited && *Waited >= ShipVolumeJettisonYieldMaxSeconds)
			{
				continue;	// waited its turn for this one already
			}
			const FVector OtherCentre = Other->GetCenterOfMass();
			const double OtherInside = FVector::DotProduct(Doorway - OtherCentre, Out2D);
			if (OtherInside <= 0.0 || OtherInside >= Inside)
			{
				continue;	// out already, or behind this one
			}
			float TurnLeft = FMath::FindDeltaAngleDegrees(Other->GetComponentRotation().Yaw, OtherPath.PlanYaw);
			TurnLeft = TurnLeft > 90.f ? TurnLeft - 180.f : (TurnLeft < -90.f ? TurnLeft + 180.f : TurnLeft);
			if (FMath::Abs(TurnLeft) <= ShipVolumeJettisonYieldTurnDeg)
			{
				continue;
			}
			const FVector Between(Centre.X - OtherCentre.X, Centre.Y - OtherCentre.Y, 0.0);
			const double Gap = Between.Size() - Body->Bounds.SphereRadius - Other->Bounds.SphereRadius - ShipVolumeJettisonYieldClearCm;
			if (Gap < 0.0 && (!YieldTo || Gap < YieldGap))
			{
				YieldTo = Other;
				YieldGap = Gap;
				YieldAway = Between.GetSafeNormal2D();
			}
		}
	}
	if (YieldTo)
	{
		float& Waited = Path->YieldWaited.FindOrAdd(TWeakObjectPtr<const UPrimitiveComponent>(YieldTo));
		Waited += Path->LastYieldAt >= 0.0 ? static_cast<float>(FMath::Clamp(Now - Path->LastYieldAt, 0.0, 0.1)) : 0.f;
		Path->LastYieldAt = Now;
		if (Waited >= ShipVolumeJettisonYieldMaxSeconds)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison: %s waited %.1f s for %s to turn, goes on its own plan"), *GetNameSafe(Body->GetOwner()),
				Waited, *GetNameSafe(YieldTo->GetOwner()));
			YieldTo = nullptr;
			Path->LastYieldAt = -1.0;
		}
	}
	else if (Path)
	{
		Path->LastYieldAt = -1.0;
	}
	if (YieldTo)
	{
		Path->SlowSince = -1.0;	// waiting is not stuck
		UE_LOG(LogCargoPhysics, VeryVerbose, TEXT("[Ship] Jettison: %s waits %.0f cm inside %s's turning circle"), *GetNameSafe(Body->GetOwner()), -YieldGap,
			*GetNameSafe(YieldTo->GetOwner()));
	}

	FVector Direction = Out2D;
	float Speed = MaxSpeed;
	bool bFollowing = false;
	if (Inside > 0.0 && Path && !Path->bNoPath && Path->Points.Num() >= 2)
	{
		bFollowing = true;
		const TArray<FVector>& Points = Path->Points;
		const int32 Last = Points.Num() - 1;
		Path->Segment = FMath::Clamp(Path->Segment, 0, Last - 1);
		auto Project = [&Points, &Flat](int32 Segment, double& OutT)
		{
			const FVector A = Points[Segment];
			const FVector AB = Points[Segment + 1] - A;
			const double Length2 = AB.SizeSquared();
			OutT = Length2 > 1.0 ? FMath::Clamp(FVector::DotProduct(Flat - A, AB) / Length2, 0.0, 1.0) : 1.0;
			return A + AB * OutT;
		};
		// The segment it is on: the next one once it is within ShipVolumeJettisonVertexCm of this one's end (it turns at
		// the corner)
		double T = 0.0;
		FVector Nearest = Project(Path->Segment, T);
		while (Path->Segment < Last - 1)
		{
			const double SegmentLength = FVector::Dist(Points[Path->Segment], Points[Path->Segment + 1]);
			if (T < 1.0 && (1.0 - T) * SegmentLength > ShipVolumeJettisonVertexCm)
			{
				break;
			}
			if (TurnOnSpotLeft(Path->Segment) > ShipVolumeJettisonTurnOnSpotDoneDeg)
			{
				break;	// turning on the spot: on to the next segment once it faces the new heading
			}
			++Path->Segment;
			Nearest = Project(Path->Segment, T);
		}
		const FVector SegmentStart = Points[Path->Segment];
		const FVector SegmentEnd = Points[Path->Segment + 1];
		const FVector SegmentDir = (SegmentEnd - SegmentStart).GetSafeNormal2D();
		const double ToSegmentEnd = FVector::Dist(Nearest, SegmentEnd);
		const double OffPath = FVector::Dist(Flat, Nearest);

		// The carrot: LookAhead ahead along this segment's line only. Walking it round the next corner cut the corner: the
		// heavy crate swung into the rack's forward corner at (-31,-804) and stuck (14c retest).
		const FVector ToCarrot = (Nearest + SegmentDir * DraftTuning.JettisonLookAheadCm - Flat).GetSafeNormal2D();
		Direction = ToCarrot.IsNearlyZero() ? SegmentDir : ToCarrot;
		if (Direction.IsNearlyZero())
		{
			Direction = Out2D;
		}
		if (TurnOnSpotLeft(Path->Segment) > ShipVolumeJettisonTurnOnSpotDoneDeg)
		{
			// Turning on the spot: held there (back toward it at 2 cm/s per cm off), sliding (the floor's friction held the
			// canoe 5-10 degrees short of the heading: the heading hold's torque fades as it closes)
			Speed = static_cast<float>(OffPath * 2.0);
			SetJettisonSlippery(Body, *Path, true, TEXT("turning on the spot"));
		}

		// Slow for the next bend so it turns instead of ricocheting off the corner
		const int32 Bend = Path->Segment + 1;
		if (Bend < Last)
		{
			const FVector OutDir = (Points[Bend + 1] - Points[Bend]).GetSafeNormal2D();
			const float TurnDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(SegmentDir, OutDir), -1.0, 1.0)));
			if (TurnDeg > ShipVolumeJettisonBendDeg)
			{
				// The speed it can turn at without running wide by more than ShipVolumeJettisonCornerSlackCm: the sideways
				// part of its velocity (v sin turn) is braked at MaxAccel over (v sin turn)^2 / 2a. At the old straight-line
				// blend (546 cm/s at 45 deg) the Heavy ran 55 cm wide off a diagonal into the rack's corner (a116, 14c).
				const float Sin = FMath::Sin(FMath::DegreesToRadians(FMath::Min(TurnDeg, 90.f)));
				const float Slack = GShipVolumeJettisonCornerSlackOverride > 0.f ? GShipVolumeJettisonCornerSlackOverride : ShipVolumeJettisonCornerSlackCm;
				const float CornerSpeed = FMath::Clamp(FMath::Sqrt(2.f * MaxAccel * Slack) / FMath::Max(Sin, 0.05f),
					FMath::Min(CornerSpeedTuning, MaxSpeed), MaxSpeed);
				Speed = FMath::Min(Speed, static_cast<float>(FMath::Sqrt(FMath::Square(CornerSpeed) + ShipVolumeJettisonBrakeShare * 2.0 * MaxAccel * ToSegmentEnd)));
			}
		}
		// A path that ends inside (a stuck body's back-out): stop at its end, then plan from there
		const bool bEndsInside = FVector::DotProduct(Doorway - Points[Last], Out2D) > 0.0;
		bool bAtInsideEnd = false;
		if (bEndsInside && Path->Segment == Last - 1)
		{
			const float StopSpeed = CornerSpeedTuning * 0.5f;
			Speed = FMath::Min(Speed, static_cast<float>(FMath::Sqrt(FMath::Square(StopSpeed) + MaxAccel * ToSegmentEnd)));
			bAtInsideEnd = ToSegmentEnd < ShipVolumeJettisonVertexCm;
		}

		// Stuck (pressed into the rack, a crate in the way, a crew member): back out the freest way first (a plan from the
		// same spot gave the same path and it stayed stuck: C-03 at (65,-1035), 14c retest), then plan from there.
		// Knocked well off its path, or at the end of a back-out: plan again.
		const bool bSlow = Velocity2D.SizeSquared() < FMath::Square(ShipVolumeJettisonStuckSpeedCmS);
		if (!bSlow)
		{
			Path->SlowSince = -1.0;
		}
		else if (Path->SlowSince < 0.0)
		{
			Path->SlowSince = Now;
		}
		// Turning on the spot is slow on purpose: it is stuck there only once the turn stops too
		const bool bTurningOnSpot = TurnOnSpotLeft(Path->Segment) > ShipVolumeJettisonTurnOnSpotDoneDeg
			&& FMath::Abs(Body->GetPhysicsAngularVelocityInDegrees().Z) > ShipVolumeJettisonTurnOnSpotMinRateDegS;
		if (bTurningOnSpot)
		{
			Path->SlowSince = Now;
		}
		const bool bStuck = bSlow && Path->SlowSince >= 0.0 && Now - Path->SlowSince > ShipVolumeJettisonStuckSeconds
			&& Now - Path->PlannedAt > ShipVolumeJettisonStuckSeconds;
		const bool bOffPath = OffPath > ShipVolumeJettisonOffPathCm && Now - Path->PlannedAt > ShipVolumeJettisonStuckSeconds && !YieldTo;
		if (bStuck)
		{
			SetJettisonSlippery(Body, *Path, true, TEXT("stuck on its path"));
		}
		if ((bStuck || bOffPath || bAtInsideEnd) && Path->Plans < ShipVolumeJettisonMaxPlans
			&& JettisonPlansThisFrame < ShipVolumeJettisonPlansPerFrame)
		{
			++JettisonPlansThisFrame;
			if (bStuck && UE_LOG_ACTIVE(LogCargoPhysics, Verbose))
			{
				// What it is pressed against (its own box grown 3 cm): for tuning the planner's obstacles
				FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeJettisonStuckProbe), false, Body->GetOwner());
				TArray<FOverlapResult> Overlaps;
				World->OverlapMultiByChannel(Overlaps, Body->Bounds.Origin, FQuat::Identity, Body->GetCollisionObjectType(),
					FCollisionShape::MakeBox(Body->Bounds.BoxExtent + FVector(3.0)), Params);
				// Where: the nearest of its footprint's corners and edge midpoints (at its centre's height) to each
				const FShipVolumeFootprint Probe = ShipVolumeJettisonFootprint(Body);
				const FQuat ProbeRotation = FRotator(0.f, Probe.Yaw, 0.f).Quaternion();
				for (const FOverlapResult& Overlap : Overlaps)
				{
					const UPrimitiveComponent* Other = Overlap.GetComponent();
					FString NearestText;
					if (Other && Probe.bOriented)
					{
						float Best = TNumericLimits<float>::Max();
						for (int32 Sample = 0; Sample < 8; ++Sample)
						{
							static const float SampleX[8] = { 1.f, 1.f, -1.f, -1.f, 1.f, -1.f, 0.f, 0.f };
							static const float SampleY[8] = { 1.f, -1.f, 1.f, -1.f, 0.f, 0.f, 1.f, -1.f };
							const FVector Point = Centre + ProbeRotation.RotateVector(FVector(SampleX[Sample] * Probe.Half.X, SampleY[Sample] * Probe.Half.Y, 0.0));
							FVector Closest;
							const float Distance = Other->GetClosestPointOnCollision(Point, Closest);
							if (Distance >= 0.f && Distance < Best)
							{
								Best = Distance;
								NearestText = FString::Printf(TEXT(", nearest %s %.0f cm from %s"), *Point.ToCompactString(), Distance, *Closest.ToCompactString());
							}
						}
					}
					UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison stuck probe: %s touches %s.%s (bounds %s +- %s, simulating %d)%s"),
						*GetNameSafe(Body->GetOwner()), *GetNameSafe(Overlap.GetActor()), *GetNameSafe(Other),
						Other ? *Other->Bounds.Origin.ToCompactString() : TEXT("-"), Other ? *Other->Bounds.BoxExtent.ToCompactString() : TEXT("-"),
						Other && Other->IsSimulatingPhysics() ? 1 : 0, *NearestText);
				}
				UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison stuck probe: %s bounds %s +- %s"), *GetNameSafe(Body->GetOwner()),
					*Body->Bounds.Origin.ToCompactString(), *Body->Bounds.BoxExtent.ToCompactString());
				// Its real (tilted) box: each corner's height and what it is in, and the box's push out of each thing
				FBox LocalBox(ForceInit);
				bool bBoxShapedUnused = false;
				if (ShipVolumeBodyLocalBox(Body, LocalBox, bBoxShapedUnused))
				{
					const FTransform Real(Body->GetComponentQuat(), Body->GetComponentLocation());
					const FVector RealCentre = Real.TransformPosition(LocalBox.GetCenter());
					FString CornerText;
					for (int32 Corner = 0; Corner < 8; ++Corner)
					{
						const FVector Local((Corner & 1) ? LocalBox.Max.X : LocalBox.Min.X, (Corner & 2) ? LocalBox.Max.Y : LocalBox.Min.Y,
							(Corner & 4) ? LocalBox.Max.Z : LocalBox.Min.Z);
						const FVector Point = Real.TransformPosition(Local);
						FString InsideText;
						for (const FOverlapResult& Overlap : Overlaps)
						{
							FVector Closest;
							const UPrimitiveComponent* Other = Overlap.GetComponent();
							if (Other && !Other->IsSimulatingPhysics() && Other->GetClosestPointOnCollision(Point, Closest) == 0.f)
							{
								InsideText += FString::Printf(TEXT(" in %s"), *GetNameSafe(Overlap.GetActor()));
							}
						}
						CornerText += FString::Printf(TEXT(" (%.0f,%.0f,%.0f%s)"), Point.X, Point.Y, Point.Z, *InsideText);
					}
					UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison stuck probe: %s corners%s"), *GetNameSafe(Body->GetOwner()), *CornerText);
					for (const FOverlapResult& Overlap : Overlaps)
					{
						UPrimitiveComponent* Other = Overlap.GetComponent();
						FMTDResult Mtd;
						if (Other && Other->ComputePenetration(Mtd, FCollisionShape::MakeBox(LocalBox.GetExtent()), RealCentre, Real.GetRotation()))
						{
							UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Jettison stuck probe: %s in %s %.1f cm, out along %s"), *GetNameSafe(Body->GetOwner()),
								*GetNameSafe(Overlap.GetActor()), Mtd.Distance, *Mtd.Direction.ToCompactString());
						}
					}
				}
			}
			TArray<FBox> Solids;
			if (bStuck)
			{
				ShipVolumeJettisonGatherSolids(World, Body, Box ? Box->Bounds.GetBox() : FBox(ForceInit), Solids);
			}
			const FVector Escape = bStuck ? ShipVolumeJettisonEscapeDirection(World, Body, Direction, Solids) : FVector::ZeroVector;
			if (!Escape.IsNearlyZero())
			{
				UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison path: %s stuck at %s, backing out %.0f cm toward %s, then planning again"),
					*GetNameSafe(Body->GetOwner()), *Flat.ToCompactString(), ShipVolumeJettisonEscapeCm, *Escape.ToCompactString());
				++Path->Plans;
				Path->Points = { Flat, Flat + Escape * ShipVolumeJettisonEscapeCm };
				Path->Segment = 0;
				Path->PlannedAt = Now;
				Path->SlowSince = -1.0;
				Path->bHoldYaw = false;
				Path->PointYaws.Reset();
			}
			else
			{
				UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison path: %s %s at %s, planning again"), *GetNameSafe(Body->GetOwner()),
					bAtInsideEnd ? TEXT("backed out") : (bStuck ? TEXT("stuck (no way to back out)") : TEXT("knocked off its path")),
					*Flat.ToCompactString());
				PlanJettisonPath(Body, Doorway, Outward, *Path);	// takes effect next frame
			}
		}
		else if ((bStuck || bAtInsideEnd) && Path->Plans >= ShipVolumeJettisonMaxPlans)
		{
			// Out of plans while stuck, or at the end of a back-out: the straight pull at the door from here on (following a
			// dead-end back-out for the rest of the burst left it stuck for good; reviewer-qa, 14c)
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison path: %s out of plans at %s, pulled straight at the door"),
				*GetNameSafe(Body->GetOwner()), *Flat.ToCompactString());
			Path->bNoPath = true;
		}
	}
	else if (Inside > 0.0)
	{
		// No path (yet, or none found): straight at the door, leaning out through it, at the corner speed
		Direction = (FVector(Doorway.X - Centre.X, Doorway.Y - Centre.Y, 0.0).GetSafeNormal() + Out2D * DraftTuning.OutwardBias).GetSafeNormal2D();
		Speed = FMath::Min(CornerSpeedTuning * 2.f, MaxSpeed);
		if (Path && Path->bNoPath)
		{
			// Wedged where it is (the launch slid the canoe into the luggage rack, 120 Hz headless): back out the freest
			// way, then plan from there
			const bool bSlowHere = Velocity2D.SizeSquared() < FMath::Square(ShipVolumeJettisonStuckSpeedCmS);
			Path->SlowSince = !bSlowHere ? -1.0 : (Path->SlowSince < 0.0 ? Now : Path->SlowSince);
			const bool bWedged = bSlowHere && Now - Path->SlowSince > ShipVolumeJettisonStuckSeconds;
			if (bWedged)
			{
				SetJettisonSlippery(Body, *Path, true, TEXT("no way out"));
			}
			FVector Escape = FVector::ZeroVector;
			if (bWedged && Path->Plans < ShipVolumeJettisonMaxPlans && JettisonPlansThisFrame < ShipVolumeJettisonPlansPerFrame)
			{
				++JettisonPlansThisFrame;
				TArray<FBox> Solids;
				ShipVolumeJettisonGatherSolids(World, Body, Box ? Box->Bounds.GetBox() : FBox(ForceInit), Solids);
				Escape = ShipVolumeJettisonEscapeDirection(World, Body, Direction, Solids);
				++Path->Plans;
				Path->PlannedAt = Now;
				Path->SlowSince = -1.0;
				if (!Escape.IsNearlyZero())
				{
					UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison path: %s wedged at %s with no way out, backing out %.0f cm toward %s, then planning again"),
						*GetNameSafe(Body->GetOwner()), *Flat.ToCompactString(), ShipVolumeJettisonEscapeCm, *Escape.ToCompactString());
					Path->Points = { Flat, Flat + Escape * ShipVolumeJettisonEscapeCm };
					Path->PointYaws.Reset();
					Path->Segment = 0;
					Path->bHoldYaw = false;
					Path->bNoPath = false;
					Direction = Escape;
					Speed = CornerSpeedTuning * 0.5f;
				}
			}
			// Things move during the burst: try again now and then (every 0.75 s lost the canoe, sliding off the rack, most
			// of a second)
			if (Escape.IsNearlyZero() && Now - Path->PlannedAt > ShipVolumeJettisonNoPathRetrySeconds && Path->Plans < ShipVolumeJettisonMaxPlans
				&& JettisonPlansThisFrame < ShipVolumeJettisonPlansPerFrame)
			{
				++JettisonPlansThisFrame;
				PlanJettisonPath(Body, Doorway, Outward, *Path);
			}
		}
		if (Direction.IsNearlyZero())
		{
			Direction = Out2D;
		}
	}

	// A manoeuvre: each waypoint has its own heading (aimed at the end of the segment it is on), taken slowly, creeping
	// while the heading is well off
	// (Not after a replan this frame that found nothing: its points and headings are both empty, and the heading lookup
	// read index -1, a crash in canoeslide at 120 Hz)
	const bool bManoeuvre = bFollowing && !Path->bNoPath && Path->Points.Num() >= 2 && Path->PointYaws.Num() == Path->Points.Num();
	float PathYaw = Path ? Path->PlanYaw : 0.f;
	float PathYawRate = 0.f;	// rad/s: the manoeuvre's turn at the speed it goes along its segment (fed forward)
	if (bManoeuvre)
	{
		// Slow where it turns; a straight run at one heading at the usual speed (at the turning speed all the way the canoe
		// was still inside when the 3.5 s burst ended)
		const int32 Next = FMath::Min(Path->Segment + 1, Path->PointYaws.Num() - 1);
		PathYaw = Path->PointYaws[Next];
		if (!FMath::IsNearlyEqual(Path->PointYaws[Path->Segment], PathYaw, 2.f))
		{
			Speed = FMath::Min(Speed, CornerSpeedTuning * ShipVolumeJettisonManoeuvreSpeedShare);
			const FVector Along = Path->Points[Next] - Path->Points[Path->Segment];
			const double AlongLength = Along.Size2D();
			if (AlongLength > 1.0)
			{
				const double Progress = FMath::Max(FVector::DotProduct(Velocity2D, Along / AlongLength), 0.0);
				PathYawRate = static_cast<float>(FMath::DegreesToRadians(PathYaw - Path->PointYaws[Path->Segment]) / AlongLength * Progress);
			}
		}
	}
	const bool bTurnOnSpot = bManoeuvre && TurnOnSpotLeft(Path->Segment) > ShipVolumeJettisonTurnOnSpotDoneDeg;
	if (bManoeuvre)
	{
		float TurnError = FMath::FindDeltaAngleDegrees(Body->GetComponentRotation().Yaw, PathYaw);
		TurnError = TurnError > 90.f ? TurnError - 180.f : (TurnError < -90.f ? TurnError + 180.f : TurnError);
		if (FMath::Abs(TurnError) > ShipVolumeJettisonTurnCreepDeg)
		{
			Speed = FMath::Min(Speed, CornerSpeedTuning * ShipVolumeJettisonManoeuvreCreepShare);
		}
	}

	if (YieldTo)
	{
		// Back out of the turning circle (2 cm/s per cm in, up to the corner speed), or hold still at its edge. Straight
		// back from the door, not away from the turning body's centre: C-03 pushed off sideways waited beside the rack and
		// then had to come back round it (0.5 s later out).
		const float Back = FMath::Min(static_cast<float>(-YieldGap * 2.0), CornerSpeedTuning);
		Direction = FVector::DotProduct(YieldAway, Out2D) < 0.0 ? -Out2D : YieldAway;
		Speed = Back;
	}

	// Velocity tracking (flat): bring its velocity onto Direction x Speed within JettisonSteerSeconds, capped at the burst's
	// strength. A sideways bounce is braked out instead of carried across the hold (the cart ricocheted hull to hull).
	const FVector Desired = Direction * Speed;
	const FVector Command = ((Desired - Velocity2D) / FMath::Max(SteerSeconds, 0.02f)).GetClampedToMaxSize(MaxAccel);
	Accel += Command;

	// Floor friction relief at the base, along its motion (or the way it should start), so it slides instead of tipping
	if (DraftTuning.HoldBurstGripRelief > 0.f)
	{
		const double Moving = Velocity2D.Size();
		const FVector ReliefDir = Moving > 20.0 ? Velocity2D / Moving : Command.GetSafeNormal2D();
		const float Share = Moving > 20.0 ? FMath::Max(static_cast<float>(FVector::DotProduct(ReliefDir, Direction)), 0.f) : 1.f;
		BaseAccel += ReliefDir * (DraftTuning.HoldBurstGripRelief * ShipVolumeBodyFriction(Body) * Gravity * Share);
	}

	// Hold the heading the path was planned for (a long crate turning across the hold no longer fits the gap it planned).
	// The last ShipVolumeJettisonDoorAlignCm before the door: a long body turns lengthwise to the way out. The Heavy
	// (140 x 100) went at the 178 cm doorway sideways, caught the frame, yawed 37 deg and wedged (headless test, 14c).
	float TargetYaw = 0.f;
	bool bHoldYaw = false;
	if (Inside > 0.0 && Inside < ShipVolumeJettisonDoorAlignCm && !bManoeuvre)
	{
		const FShipVolumeFootprint Footprint = ShipVolumeJettisonFootprint(Body);
		const double Long = FMath::Max(Footprint.Half.X, Footprint.Half.Y);
		const double Short = FMath::Max(FMath::Min(Footprint.Half.X, Footprint.Half.Y), 1.0);
		if (Footprint.bOriented && Long / Short >= ShipVolumeJettisonLongAspect)
		{
			const float OutYaw = FMath::RadiansToDegrees(FMath::Atan2(Out2D.Y, Out2D.X));
			TargetYaw = Footprint.Half.X >= Footprint.Half.Y ? OutYaw : OutYaw + 90.f;
			bHoldYaw = true;
		}
	}
	if (!bHoldYaw && bFollowing && Path->bHoldYaw)
	{
		TargetYaw = PathYaw;
		bHoldYaw = true;
	}
	if (bHoldYaw && DraftTuning.JettisonYawDamping > 0.f)
	{
		float ErrorDeg = FMath::FindDeltaAngleDegrees(Body->GetComponentRotation().Yaw, TargetYaw);
		ErrorDeg = ErrorDeg > 90.f ? ErrorDeg - 180.f : (ErrorDeg < -90.f ? ErrorDeg + 180.f : ErrorDeg);	// boxes look the same turned 180
		const float Damping = DraftTuning.JettisonYawDamping;
		const float YawRate = Body->GetPhysicsAngularVelocityInRadians().Z;
		// Stiff enough to beat the floor's friction against turning (about mu x g x r / k^2, ~17 rad/s2 for the Heavy): at
		// a quarter of that the Heavy took 2.5 s to turn 60 deg and planned lengthwise for nothing (headless test, 14c)
		float Alpha = FMath::Clamp(Damping * Damping * FMath::DegreesToRadians(ErrorDeg) - Damping * (YawRate - (bManoeuvre ? PathYawRate : 0.f)),
			-ShipVolumeJettisonMaxYawAccel, ShipVolumeJettisonMaxYawAccel);
		if (bTurnOnSpot)
		{
			// A turn on the spot: at a steady rate, braking into the heading (v = sqrt(2 a error))
			const float ErrorRad = FMath::DegreesToRadians(ErrorDeg);
			const float WantRate = FMath::Sign(ErrorRad) * FMath::Min(FMath::DegreesToRadians(ShipVolumeJettisonTurnOnSpotRateDegS),
				FMath::Sqrt(2.f * ShipVolumeJettisonTurnOnSpotBrake * FMath::Abs(ErrorRad)));
			Alpha = FMath::Clamp(ShipVolumeJettisonTurnOnSpotGain * (WantRate - YawRate), -ShipVolumeJettisonMaxYawAccel, ShipVolumeJettisonMaxYawAccel);
		}
		TorqueAccel.Z += Alpha;
	}
	UE_LOG(LogCargoPhysics, VeryVerbose, TEXT("[Ship] Jettison steer: %s at (%.0f,%.0f) inside %.0f seg %d dir (%.2f,%.2f) speed %.0f vel (%.0f,%.0f) cmd (%.0f,%.0f) max %.0f follow %d"),
		*GetNameSafe(Body->GetOwner()), Flat.X, Flat.Y, Inside, Path ? Path->Segment : -1, Direction.X, Direction.Y, Speed, Velocity2D.X, Velocity2D.Y,
		Command.X, Command.Y, MaxAccel, bFollowing ? 1 : 0);
}

void AShipInteriorVolume::SetJettisonSlippery(UPrimitiveComponent* Body, FJettisonPath& Path, bool bSlippery, const TCHAR* Why)
{
	using namespace ShipInteriorVolumeLocal;

	if (!Body || Path.bSlippery == bSlippery)
	{
		return;
	}
	FBodyInstance* BodyInstance = Body->GetBodyInstance();
	if (!BodyInstance)
	{
		return;
	}
	const FVector At = Body->GetComponentLocation();
	if (bSlippery)
	{
		if (!JettisonSlipperyMaterial)
		{
			JettisonSlipperyMaterial = NewObject<UPhysicalMaterial>(this, TEXT("JettisonSlipperyMaterial"));
			JettisonSlipperyMaterial->Friction = ShipVolumeJettisonSlipperyFriction;
			JettisonSlipperyMaterial->StaticFriction = ShipVolumeJettisonSlipperyFriction;
			JettisonSlipperyMaterial->bOverrideFrictionCombineMode = true;
			JettisonSlipperyMaterial->FrictionCombineMode = EFrictionCombineMode::Min;
			JettisonSlipperyMaterial->Restitution = 0.f;
		}
		Path.PreviousMaterial = BodyInstance->GetPhysMaterialOverride();
		Path.SlipperyFrom = Body->GetCenterOfMass();	// SteerJettison measures from its centre of mass
		Body->SetPhysMaterialOverride(JettisonSlipperyMaterial);
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison: %s wedged at (%.0f,%.0f,%.0f) (%s): it slides on friction %.2f until it has moved %.0f cm"),
			*GetNameSafe(Body->GetOwner()), At.X, At.Y, At.Z, Why, ShipVolumeJettisonSlipperyFriction, ShipVolumeJettisonSlipperyFreeCm);
	}
	else
	{
		// Its own override back (none: the body setup's material)
		Body->SetPhysMaterialOverride(Path.PreviousMaterial.Get());
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison: %s has its grip back at (%.0f,%.0f,%.0f) (%s)"), *GetNameSafe(Body->GetOwner()),
			At.X, At.Y, At.Z, Why);
	}
	Path.bSlippery = bSlippery;
}

void AShipInteriorVolume::EndJettisonPaths(const TCHAR* Why)
{
	if (JettisonPaths.Num() == 0 && JettisonPlanTotal == 0)
	{
		return;
	}
	for (TPair<TWeakObjectPtr<UPrimitiveComponent>, FJettisonPath>& Entry : JettisonPaths)
	{
		if (UPrimitiveComponent* Body = Entry.Key.Get())
		{
			SetJettisonSlippery(Body, Entry.Value, false, Why);
		}
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Jettison paths done (%s): %d body(ies), %d plan(s), %d with no way out, %.2f ms planning in all, worst %.2f ms"),
		Why, JettisonPaths.Num(), JettisonPlanTotal, JettisonNoPathTotal, JettisonPlanTotalMs, JettisonPlanMaxMs);
	JettisonPaths.Reset();
	JettisonPlanTotal = 0;
	JettisonNoPathTotal = 0;
	JettisonPlanTotalMs = 0.0;
	JettisonPlanMaxMs = 0.0;
}

bool AShipInteriorVolume::IsDraftQuietByVent(double Now) const
{
	if (!NetState.bDrafting || !TTMEvaAccess::IsHoldVented(this))
	{
		return false;
	}
	// The lever vents the hold in the same frame its burst starts the draft: that burst is the air leaving, so it blows for
	// its BurstSeconds; the steady draft after it is quiet. A hold vented before the draft (the cycle) is quiet at once.
	const bool bInBurst = NetState.bDraftBurst && Now - NetState.DraftStartServerTime < GetDraftBurstSeconds();
	return NetState.bDraftStartVented || !bInBurst;
}

void AShipInteriorVolume::StopDraft()
{
	if (!HasAuthority() || !NetState.bDrafting)
	{
		return;
	}
	NetState.bDrafting = false;
	ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft stopped"));
}

void AShipInteriorVolume::KickActor(AActor* Prop, const FVector& DeltaVelocityCmS)
{
	if (!HasAuthority() || !Prop)
	{
		return;
	}
	FVector DeltaV = DeltaVelocityCmS;
	if (MaxKickSpeedCmS > 0.f && DeltaV.SizeSquared() > FMath::Square(MaxKickSpeedCmS))
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] Kick on %s clamped from %.0f to %.0f cm/s"), *GetNameSafe(Prop), DeltaV.Size(), MaxKickSpeedCmS);
		DeltaV = DeltaV.GetClampedToMaxSize(MaxKickSpeedCmS);
	}

	// Crates and props: their own kick (ignores secured, applies their own clamp)
	if (ACargoCrate* Crate = Cast<ACargoCrate>(Prop))
	{
		if (Crate->IsSecured() || AHoldVolume::IsRackedBag(Crate))
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Kick on %s ignored (secured)"), *GetNameSafe(Prop));
			return;
		}
		Crate->Kick(DeltaV);
		return;
	}

	UPrimitiveComponent* Body = ShipInteriorVolumeLocal::ShipVolumeLooseRoot(Prop);
	if (!Body)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Kick on %s ignored (no simulating root body)"), *GetNameSafe(Prop));
		return;
	}
	Body->WakeAllRigidBodies();
	Body->AddImpulse(DeltaV, NAME_None, true);
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Kicked %s by %s cm/s"), *GetNameSafe(Prop), *DeltaV.ToCompactString());
}

void AShipInteriorVolume::ResetMotion()
{
	if (!HasAuthority())
	{
		return;
	}
	const bool bWasActive = NetState.bShaking || NetState.bDrafting;
	NetState.bShaking = false;
	NetState.bDrafting = false;
	NetState.bDraftBurst = false;
	NetState.bDraftJettison = false;
	KickImpactUntilTime = -1.0;
	ActiveKickImpactScale = 1.f;
	LastDockingBrakeTime = -1000.0;
	CachedBodies.Reset();
	GuardedBodies.Reset();	// a new mission puts everything somewhere new: old rest spots mean nothing
	EndJettisonPaths(TEXT("motion reset"));
	ForceNetUpdate();
	if (bWasActive)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Motion reset (shake and draft stopped)"));
	}
}

void AShipInteriorVolume::PlayCameraJolt(float Strength)
{
	if (!HasAuthority() || Strength <= 0.f)
	{
		return;
	}
	if (IsShipCalm())
	{
		++CalmDroppedJolts;
		return;
	}
	++NetState.JoltCount;
	NetState.LastJoltCameraScale = Strength;
	ForceNetUpdate();
}

void AShipInteriorVolume::BroadcastMotionImpulse(EShipMotionImpulseKind Kind, const FVector& Direction, float Strength)
{
	if (!HasAuthority())
	{
		return;
	}
	if (IsShipCalm())
	{
		++CalmDroppedImpulses;	// V3 calm: no shove for limp crew, passengers or anyone listening
		return;
	}
	FVector Horizontal = Direction;
	Horizontal.Z = 0.f;
	Horizontal = Horizontal.GetSafeNormal();
	if (Horizontal.IsNearlyZero())
	{
		Horizontal = GetAftDirection();
	}
	const float SafeStrength = FMath::Clamp(Strength, 0.f, 4.f);
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Motion impulse %d dir %s strength %.2f (bound %d)"),
		static_cast<int32>(Kind), *Horizontal.ToCompactString(), SafeStrength, OnShipMotionImpulse.IsBound() ? 1 : 0);
	OnShipMotionImpulse.Broadcast(Kind, Horizontal, SafeStrength);
}

void AShipInteriorVolume::KickAllLoose(const FVector& DeltaVelocityCmS, float RandomSpreadCmS)
{
	KickAllLooseInternal(DeltaVelocityCmS, RandomSpreadCmS, nullptr, KickAllCameraJolt);
}

void AShipInteriorVolume::KickAllLooseAs(EShipMotionImpulseKind Kind, const FVector& DeltaVelocityCmS, float RandomSpreadCmS, float CameraJolt)
{
	KickAllLooseInternal(DeltaVelocityCmS, RandomSpreadCmS, &Kind, CameraJolt);
}

void AShipInteriorVolume::KickAllLooseInternal(const FVector& DeltaVelocityCmS, float RandomSpreadCmS, const EShipMotionImpulseKind* ForcedKind, float CameraJolt)
{
	using namespace ShipInteriorVolumeLocal;

	if (!HasAuthority())
	{
		return;
	}
	if (IsShipCalm())
	{
		++CalmDroppedKicks;	// V3 calm: the ship has stopped; nothing is kicked
		return;
	}

	TArray<UPrimitiveComponent*> Bodies;
	GatherLooseBodies(Bodies);	// fresh query: secured bodies are already left out
	if (Bodies.Num() > MaxPushedBodies)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] KickAllLoose: %d loose bodies in the ship; only %d are kicked (MaxPushedBodies)"), Bodies.Num(), MaxPushedBodies);
		Bodies.SetNum(MaxPushedBodies);
	}

	const float Spread = FMath::Max(RandomSpreadCmS, 0.f);
	int32 Kicked = 0;
	int32 Held = 0;
	int32 Clamped = 0;
	float Largest = 0.f;
	int32 Stuck = 0;
	for (UPrimitiveComponent* Body : Bodies)
	{
		if (!Body || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body))
		{
			continue;
		}
		if (IsGuardEmbedded(Body))
		{
			++Stuck;	// stuck in the hull: a kick would drive it further in (the guard puts it back)
			continue;
		}
		// Random extra per body, mostly horizontal (a big vertical part would send crates tumbling)
		FVector Extra = FVector::ZeroVector;
		if (Spread > 0.f)
		{
			Extra = FMath::VRand() * FMath::FRandRange(0.f, Spread);
			Extra.Z *= 0.3f;
		}
		const bool bHeld = ShipVolumeIsHeld(Body);
		FVector DeltaV = (DeltaVelocityCmS + Extra) * (bHeld ? HeldBodyScale : 1.f);
		if (MaxKickSpeedCmS > 0.f && DeltaV.SizeSquared() > FMath::Square(MaxKickSpeedCmS))
		{
			DeltaV = DeltaV.GetClampedToMaxSize(MaxKickSpeedCmS);
			++Clamped;
		}
		if (DeltaV.IsNearlyZero())
		{
			continue;
		}
		Body->WakeAllRigidBodies();
		Body->AddImpulse(DeltaV, NAME_None, true);
		Largest = FMath::Max(Largest, DeltaV.Size());
		++Kicked;
		Held += bHeld ? 1 : 0;
	}
	if (Clamped > 0)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] KickAllLoose: %d kick(s) clamped to %.0f cm/s"), Clamped, MaxKickSpeedCmS);
	}
	if (Stuck > 0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] KickAllLoose: %d bod%s stuck in the hull not kicked"), Stuck, Stuck == 1 ? TEXT("y") : TEXT("ies"));
	}

	// Knocks right after the clunk count harder (the shock through the hull); not for an F4 near miss (nothing touched)
	const bool bNearMissKick = ForcedKind && *ForcedKind == EShipMotionImpulseKind::NearMiss;
	if (KickImpactWindowSeconds > 0.f && KickImpactSpeedScale > 1.f && !bNearMissKick)
	{
		KickImpactUntilTime = GetMotionTime() + KickImpactWindowSeconds;
		ActiveKickImpactScale = KickImpactSpeedScale;
	}

	// Every screen jolts with it (cosmetic)
	if (CameraJolt > 0.f)
	{
		PlayCameraJolt(CameraJolt);
	}

	// Passengers: a clunk right after (or during) the docking brake, else a generic kick (or the caller's kind: F4 RockHit,
	// NearMiss)
	{
		FVector KickHorizontal = DeltaVelocityCmS;
		KickHorizontal.Z = 0.f;
		const bool bClunk = IsDockingBraking() || GetMotionTime() - LastDockingBrakeTime <= ClunkAfterBrakeWindowSeconds;
		const EShipMotionImpulseKind Kind = ForcedKind ? *ForcedKind : (bClunk ? EShipMotionImpulseKind::DockingClunk : EShipMotionImpulseKind::Kick);
		BroadcastMotionImpulse(Kind,
			KickHorizontal.IsNearlyZero() ? GetSideDirection() : KickHorizontal.GetSafeNormal(),
			KickHorizontal.Size() / FMath::Max(MotionImpulseKickReferenceCmS, 1.f));
	}

	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] KickAllLoose %s cm/s (+ up to %.0f random): %d bod%s kicked (%d held, at x%.2f), largest %.0f cm/s; knocks x%.1f for %.1f s"),
		*DeltaVelocityCmS.ToCompactString(), Spread, Kicked, Kicked == 1 ? TEXT("y") : TEXT("ies"), Held, HeldBodyScale, Largest,
		KickImpactSpeedScale, KickImpactWindowSeconds);
}

float AShipInteriorVolume::GetImpactSpeedScale(const UPrimitiveComponent* Body) const
{
	using namespace ShipInteriorVolumeLocal;

	if (!HasAuthority() || !Body || !Body->IsSimulatingPhysics() || ShipVolumeIsHeld(Body) || !ContainsPoint(Body->GetCenterOfMass()))
	{
		return 1.f;
	}
	const double Now = GetMotionTime();
	float Scale = 1.f;
	if (NetState.bShaking)
	{
		const float Envelope = ComputeShakeEnvelope(NetState.Shake, Now - NetState.ShakeStartServerTime);
		Scale = FMath::Max(Scale, 1.f + (FMath::Max(NetState.Shake.ImpactSpeedScale, 1.f) - 1.f) * Envelope);
	}
	if (Now < KickImpactUntilTime)
	{
		Scale = FMath::Max(Scale, ActiveKickImpactScale);
	}
	// F2: knocks count harder while a hard bank slides things across the hold
	const float Slide = GetNavFeltSlideFactor();
	if (Slide > 0.f)
	{
		Scale = FMath::Max(Scale, 1.f + (NavFeltTuning.ImpactSpeedScaleAtFullSlide - 1.f) * Slide);
	}
	return Scale;
}

// ---------------------------------------------------------------------------------------------------------------------
// F2 felt motion (server)

void AShipInteriorVolume::SetNavFeltMotion(const FVector& WorldPushCmS2, const FShipFeltMotionTuning& Tuning)
{
	if (!HasAuthority())
	{
		return;
	}
	NavFeltPush = FVector(WorldPushCmS2.X, WorldPushCmS2.Y, 0.f);
	NavFeltTuning = Tuning;
	NavFeltTime = GetMotionTime();
}

void AShipInteriorVolume::NotifyPassengerSway(const FVector& WorldDirection, float Strength)
{
	BroadcastMotionImpulse(EShipMotionImpulseKind::Sway, WorldDirection, Strength);
}

FVector AShipInteriorVolume::GetActiveNavFeltPush() const
{
	using namespace ShipInteriorVolumeLocal;
	if (!HasAuthority() || GetMotionTime() - NavFeltTime > ShipVolumeNavFeltStaleSeconds)
	{
		return FVector::ZeroVector;
	}
	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	FVector Push = NavFeltPush;
	if (IsShipCalm())
	{
		// V3 calm: the push fades out (a crate sliding on the bank eases off instead of stopping dead or being let go)
		const double Into = GetMotionTime() - CalmStartTime;
		const float Keep = CalmFadeSeconds > KINDA_SMALL_NUMBER ? 1.f - FMath::Clamp(static_cast<float>(Into / CalmFadeSeconds), 0.f, 1.f) : 0.f;
		Push *= Keep;
	}
	return Push.Size() >= NavFeltTuning.CalmG * Gravity ? Push : FVector::ZeroVector;
}

// ---------------------------------------------------------------------------------------------------------------------
// Stage 17 V3: the ship comes to rest (server)

bool AShipInteriorVolume::IsShipCalm() const
{
	return HasAuthority() && CalmUntilTime > 0.0 && GetMotionTime() < CalmUntilTime;
}

void AShipInteriorVolume::BeginShipCalm(float Seconds, FName Why)
{
	if (!HasAuthority())
	{
		return;
	}
	const double Now = GetMotionTime();
	const float Length = Seconds > 0.f ? Seconds : CalmSeconds;
	if (!IsShipCalm())
	{
		CalmStartTime = Now;
		CalmDroppedKicks = CalmDroppedImpulses = CalmDroppedJolts = CalmEasedBodies = 0;
		CalmFastestCmS = 0.f;
	}
	CalmUntilTime = FMath::Max(CalmUntilTime, Now + Length);
	CalmWhy = Why;
	const bool bWasShaking = NetState.bShaking;
	if (bWasShaking)
	{
		StopShake();
	}
	KickImpactUntilTime = -1.0;
	ActiveKickImpactScale = 1.f;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Calm (%s) for %.1f s: no kicks, jolts or motion impulses; felt push fades over %.1f s; bodies over %.0f cm/s eased down%s."),
		*Why.ToString(), CalmUntilTime - Now, CalmFadeSeconds, CalmMaxSpeedCmS, bWasShaking ? TEXT("; the shake stopped") : TEXT(""));
}

void AShipInteriorVolume::ServerTickCalm(float DeltaSeconds, double Now)
{
	if (CalmUntilTime <= 0.0)
	{
		return;
	}
	if (Now >= CalmUntilTime)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Calm (%s) over after %.1f s: dropped %d kick(s), %d motion impulse(s), %d camera jolt(s); eased %d bod%s (fastest %.0f cm/s)."),
			*CalmWhy.ToString(), Now - CalmStartTime, CalmDroppedKicks, CalmDroppedImpulses, CalmDroppedJolts, CalmEasedBodies,
			CalmEasedBodies == 1 ? TEXT("y") : TEXT("ies"), CalmFastestCmS);
		CalmUntilTime = -1.0;
		return;
	}
	if (DeltaSeconds <= 0.f || (CalmMaxSpeedCmS <= 0.f && CalmMaxSpinDegS <= 0.f))
	{
		return;
	}
	// The part over the cap halves every CalmEaseSeconds: a firm, smooth stop, never a snap or a push
	const float Keep = FMath::Pow(0.5f, DeltaSeconds / FMath::Max(CalmEaseSeconds, 0.02f));
	auto EaseDown = [Keep](const FVector& V, float Cap) -> FVector
	{
		const float Speed = static_cast<float>(V.Size());
		return (Cap > 0.f && Speed > Cap) ? V * ((Cap + (Speed - Cap) * Keep) / Speed) : V;
	};

	TArray<UPrimitiveComponent*> Bodies;
	GatherLooseBodies(Bodies);
	if (Bodies.Num() > MaxPushedBodies)
	{
		Bodies.SetNum(MaxPushedBodies);
	}
	for (UPrimitiveComponent* Body : Bodies)
	{
		if (!Body || !Body->IsSimulatingPhysics() || !Body->IsAnyRigidBodyAwake())
		{
			continue;
		}
		const FVector V = Body->GetPhysicsLinearVelocity();
		const FVector W = Body->GetPhysicsAngularVelocityInDegrees();
		const FVector NewV = EaseDown(V, CalmMaxSpeedCmS);
		const FVector NewW = EaseDown(W, CalmMaxSpinDegS);
		if (NewV != V || NewW != W)
		{
			CalmFastestCmS = FMath::Max(CalmFastestCmS, static_cast<float>(V.Size()));
			++CalmEasedBodies;
			if (NewV != V)
			{
				Body->SetPhysicsLinearVelocity(NewV);
			}
			if (NewW != W)
			{
				Body->SetPhysicsAngularVelocityInDegrees(NewW);
			}
		}
	}

	// Limp crew bodies (characters: the volume never pushes them, so their own movement carries a shove). Only the ones the
	// server moves itself (no controller, or the host's own): a remote owner's pawn would just be corrected
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			ACharacter* Crew = *It;
			UToTheMoonCharacterMovementComponent* Move = Crew ? Cast<UToTheMoonCharacterMovementComponent>(Crew->GetCharacterMovement()) : nullptr;
			if (!Move || !TTMCrewBody::IsLimp(Crew) || TTMCrewBody::IsBeingCarried(Crew) || !ContainsPoint(Crew->GetActorLocation())
				|| (Crew->GetController() && !Crew->IsLocallyControlled()))
			{
				continue;
			}
			const FVector Flat(Move->Velocity.X, Move->Velocity.Y, 0.f);
			const FVector NewFlat = EaseDown(Flat, CalmMaxSpeedCmS);
			if (NewFlat != Flat)
			{
				CalmFastestCmS = FMath::Max(CalmFastestCmS, static_cast<float>(Flat.Size()));
				++CalmEasedBodies;
				Move->Velocity.X = NewFlat.X;
				Move->Velocity.Y = NewFlat.Y;
			}
		}
	}
}

float AShipInteriorVolume::GetNavFeltSlideFactor() const
{
	using namespace ShipInteriorVolumeLocal;
	const FVector Push = GetActiveNavFeltPush();
	if (Push.IsNearlyZero())
	{
		return 0.f;
	}
	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	return ShipVolumeNavSlideFactor(Push.Size() / FMath::Max(Gravity, 1.f), NavFeltTuning);
}

void AShipInteriorVolume::GatherLooseBodies(TArray<UPrimitiveComponent*>& OutBodies) const
{
	using namespace ShipInteriorVolumeLocal;

	OutBodies.Reset();
	const UWorld* World = GetWorld();
	if (!World || !Box)
	{
		return;
	}
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipInteriorVolumeBodies), false, this);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Box->GetComponentLocation(), Box->GetComponentQuat(), ObjectParams,
		FCollisionShape::MakeBox(Box->GetScaledBoxExtent()), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Body = ShipVolumeLooseRoot(Overlap.GetActor());
		if (Body && !OutBodies.Contains(Body) && !ShipVolumeIsSecured(Body) && ContainsPoint(Body->GetCenterOfMass()))
		{
			OutBodies.Add(Body);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void AShipInteriorVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		ServerTickMotion(DeltaSeconds);
	}
	TickScriptedRollGravity(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateLocalCameraShakes(DeltaSeconds);
	}
}

void AShipInteriorVolume::RefreshBodies()
{
	TArray<UPrimitiveComponent*> Bodies;
	GatherLooseBodies(Bodies);

	// Stability / perf cap: nearest to the centre first
	if (Bodies.Num() > MaxPushedBodies)
	{
		const FVector Centre = GetActorLocation();
		Bodies.Sort([&Centre](const UPrimitiveComponent& A, const UPrimitiveComponent& B)
		{
			return FVector::DistSquared(A.GetComponentLocation(), Centre) < FVector::DistSquared(B.GetComponentLocation(), Centre);
		});
		if (!bLoggedBodyCap)
		{
			bLoggedBodyCap = true;
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] %d loose bodies in the ship; only the nearest %d are pushed (MaxPushedBodies)"),
				Bodies.Num(), MaxPushedBodies);
		}
		Bodies.SetNum(MaxPushedBodies);
	}

	CachedBodies.Reset(Bodies.Num());
	for (UPrimitiveComponent* Body : Bodies)
	{
		CachedBodies.Add(Body);
	}
}

void AShipInteriorVolume::ServerTickMotion(float DeltaSeconds)
{
	using namespace ShipInteriorVolumeLocal;

	const double Now = GetMotionTime();

	// Stability net: bodies stuck in or fallen through the hull go back (always on, a few looks a second)
	TickLooseBodyGuard(Now);

	// V3: the ship coming to rest (the all-dead end, any jump out of flight)
	ServerTickCalm(DeltaSeconds, Now);

	// The shake ends by itself
	if (NetState.bShaking && Now - NetState.ShakeStartServerTime >= NetState.Shake.DurationSeconds)
	{
		NetState.bShaking = false;
		ForceNetUpdate();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] %s finished (peak %d bodies pushed in one frame, %d spin clamps)"),
			NetState.Shake.PushDirection == EShipPushDirection::Nose ? TEXT("Docking brake") : TEXT("Launch shake"), PeakPushedBodies, SpinClampCount);
	}

	// F2: the nav's felt push (zero under CalmG: AUTO leaves the hold asleep)
	const FVector NavPush = GetActiveNavFeltPush();
	const bool bNavFelt = !NavPush.IsNearlyZero();
	if (bNavFelt != bNavFeltWasActive)
	{
		bNavFeltWasActive = bNavFelt;
		if (bNavFelt)
		{
			NavFeltPeakBodies = 0;
		}
		else
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Felt motion (nav) stopped: peak %d bod%s sliding in one frame (cap %d)."),
				NavFeltPeakBodies, NavFeltPeakBodies == 1 ? TEXT("y") : TEXT("ies"), MaxPushedBodies);
		}
	}

	if (!NetState.bShaking && !NetState.bDrafting && !bNavFelt)
	{
		CachedBodies.Reset();
		NavFeltPushedBodies = 0;
		return;
	}

	if (Now >= NextBodyRefreshTime)
	{
		NextBodyRefreshTime = Now + ShipVolumeBodyRefreshSeconds;
		RefreshBodies();
	}

	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	const FVector Aft = GetAftDirection();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Aft).GetSafeNormal();

	// ---- Shake: envelope and this frame's jolt ----
	const FShipShakeParams& Shake = NetState.Shake;
	const float ShakeEnvelope = NetState.bShaking ? ComputeShakeEnvelope(Shake, Now - NetState.ShakeStartServerTime) : 0.f;
	// Launch pushes aft (toward the door), the docking brake toward the nose; everything else is the same
	const FVector PushDir = Shake.PushDirection == EShipPushDirection::Nose ? -Aft : Aft;

	bool bJolt = false;
	FVector JoltDeltaV = FVector::ZeroVector;
	if (NetState.bShaking && Now >= NextJoltTime)
	{
		const float MinInterval = FMath::Max(Shake.JoltIntervalMinSeconds, 0.05f);
		NextJoltTime = Now + FMath::FRandRange(MinInterval, FMath::Max(MinInterval, Shake.JoltIntervalMaxSeconds));

		const float Speed = Shake.JoltSpeedCmS * Shake.Intensity * ShakeEnvelope * FMath::FRandRange(0.5f, 1.5f);
		if (Speed > 1.f)
		{
			// Mostly sideways (random side), a little fore/aft, a little hop
			const float SideSign = FMath::RandBool() ? 1.f : -1.f;
			const FVector Horizontal = (Side * SideSign + Aft * FMath::FRandRange(-Shake.JoltAftRatio, Shake.JoltAftRatio)).GetSafeNormal();
			JoltDeltaV = Horizontal * Speed + FVector::UpVector * (Speed * Shake.JoltHopRatio);
			if (MaxJoltSpeedCmS > 0.f && JoltDeltaV.SizeSquared() > FMath::Square(MaxJoltSpeedCmS))
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] Jolt clamped from %.0f to %.0f cm/s (intensity %.1f)"),
					JoltDeltaV.Size(), MaxJoltSpeedCmS, Shake.Intensity);
				JoltDeltaV = JoltDeltaV.GetClampedToMaxSize(MaxJoltSpeedCmS);
			}
			bJolt = true;

			// Every screen kicks with it (cosmetic)
			++NetState.JoltCount;
			NetState.LastJoltCameraScale = Shake.JoltSpeedCmS > KINDA_SMALL_NUMBER ? Speed / Shake.JoltSpeedCmS : 1.f;
			ForceNetUpdate();

			// Passengers react along the ship's push (aft at launch, nose in the brake)
			BroadcastMotionImpulse(Shake.PushDirection == EShipPushDirection::Nose ? EShipMotionImpulseKind::DockingBrake : EShipMotionImpulseKind::LaunchJolt,
				PushDir, FMath::Min(Speed, MaxJoltSpeedCmS > 0.f ? MaxJoltSpeedCmS : Speed) / FMath::Max(MotionImpulseJoltReferenceCmS, 1.f));
		}
	}
	if (NetState.bShaking && Shake.PushDirection == EShipPushDirection::Nose)
	{
		LastDockingBrakeTime = Now;
	}

	// ---- Draft: strength this frame ----
	// Ship layout pass (the hold is the airlock): the CYCLE pumps the hold down before the rear door opens, so while it is
	// vented there is no air to blow anything out; with the inner door sealed a pop drafts only the hold.
	float DraftAccelG = 0.f;
	const bool bDraftVented = IsDraftQuietByVent(Now);
	const bool bDraftHoldOnly = NetState.bDrafting && !bDraftVented && TTMEvaAccess::IsHoldSealedOff(this);
	bool bDraftJettisonBurst = false;
	if (NetState.bDrafting && !bDraftVented)
	{
		// The lever's burst: latched on its first tick (the in-flight event marks it the same frame, after StartDraft),
		// then it runs JettisonBurstSeconds even after the event's own burst phase (BlowoutBurstSeconds) is over
		if (NetState.bDraftBurst && !NetState.bDraftJettison && Now - NetState.DraftStartServerTime < DraftTuning.BurstSeconds
			&& IsJettisonBurstNow())
		{
			NetState.bDraftJettison = true;
			ForceNetUpdate();
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft: the lever's jettison burst, %.1f s"), GetDraftBurstSeconds());
		}
		const bool bInBurst = NetState.bDraftBurst && Now - NetState.DraftStartServerTime < GetDraftBurstSeconds();
		DraftAccelG = bInBurst ? DraftTuning.BurstAccelG : DraftTuning.SteadyAccelG;
		// A jettison (the lever) empties the hold through the door: the whole hold gets the burst, not only the first
		// metres. With the plain distance fade a crate 6 m in (Lvl_PassengerRun's hold centre) felt 0.8 g against floor
		// friction 0.8 and never moved. Design call [19 Dec 2026]: lever and interlock only; a pop or an event blowout
		// keeps the fade, sealed hold or not.
		bDraftJettisonBurst = bInBurst && NetState.bDraftJettison;
		if (bDraftJettisonBurst && !bLoggedDraftJettison)
		{
			bLoggedDraftJettison = true;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft: jettison burst, the whole hold at x%.2f to %.0f cm, grip relief %.2f, each body on its own planned path (cell %.0f cm, look-ahead %.0f), %.0f cm/s, %.0f round bends, steer %.2f s (racked bags stay)"),
				DraftTuning.HoldBurstFarScale, DraftTuning.RangeCm, DraftTuning.HoldBurstGripRelief, DraftTuning.JettisonCellCm,
				DraftTuning.JettisonLookAheadCm, DraftTuning.JettisonMaxSpeedCmS, DraftTuning.JettisonCornerSpeedCmS, DraftTuning.JettisonSteerSeconds);
		}
	}
	if (!bDraftJettisonBurst && (JettisonPaths.Num() > 0 || JettisonPlanTotal > 0))
	{
		EndJettisonPaths(TEXT("the burst is over"));
	}
	JettisonPlansThisFrame = 0;
	if (!NetState.bDrafting)
	{
		bLoggedDraftVented = false;	// every draft (each door opening) logs its own "quiet" line
	}
	else if (bDraftVented != bLoggedDraftVented)
	{
		bLoggedDraftVented = bDraftVented;
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft %s"), bDraftVented ? TEXT("quiet: the hold is vented by the airlock cycle (no air)")
			: TEXT("blowing again: the hold has air"));
	}
	const FVector Doorway = NetState.DraftDoorwayCentre;
	const FVector Outward = FVector(NetState.DraftOutwardDir).GetSafeNormal();

	// ---- F2 felt motion: how hard, which way ----
	const float NavPushSize = NavPush.Size();
	const FVector NavDir = bNavFelt ? NavPush / NavPushSize : FVector::ZeroVector;
	const float NavFeltG = NavPushSize / FMath::Max(Gravity, 1.f);
	const float NavSlide = bNavFelt ? ShipVolumeNavSlideFactor(NavFeltG, NavFeltTuning) : 0.f;

	// ---- Apply to every loose body inside ----
	int32 Pushed = 0;
	int32 NavPushed = 0;
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : CachedBodies)
	{
		UPrimitiveComponent* Body = Entry.Get();
		if (!Body || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body))
		{
			continue;
		}
		const FVector Centre = Body->GetCenterOfMass();
		if (!ContainsPoint(Centre))
		{
			continue;
		}
		if (IsGuardEmbedded(Body))
		{
			// Stuck in the hull (deeper than a resting contact): pushing at its base drove a bag on the thin luggage rack
			// through the floor (F2 test). Leave it to depenetrate; the loose body guard puts it back if it stays stuck.
			continue;
		}
		const float Scale = ShipVolumeIsHeld(Body) ? HeldBodyScale : 1.f;
		if (Scale <= 0.f)
		{
			continue;
		}
		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		FVector Accel = FVector::ZeroVector;		// at the centre of mass (no torque)
		FVector BaseAccel = FVector::ZeroVector;	// at the contact level, under the centre of mass
		FVector TorqueAccel = FVector::ZeroVector;	// angular acceleration (rad/s2): the jettison holds a planned heading

		// Launch: aft push plus friction relief (the rumble lets things walk). The relief goes in at the floor, where the
		// friction it cancels acts: applied at the centre of mass, friction at the base and the push at the centre made a
		// tipping couple of about mu x g x COM height, and tall crates cartwheeled down the hold (3c test, 0 ms).
		// Both fade out smoothly over the top of the speed band instead of switching off at the cap (on/off pulses).
		if (ShakeEnvelope > 0.f)
		{
			const float SpeedScale = ShipVolumeSpeedTaper(FVector::DotProduct(Velocity, PushDir), Shake.AftMaxSpeedCmS);
			const float Strength = Gravity * ShakeEnvelope * SpeedScale;
			Accel += PushDir * (Shake.AftAccelG * Strength);
			BaseAccel += PushDir * (Shake.FloorGripRelief * ShipVolumeBodyFriction(Body) * Strength);
		}

		// Draft: toward the doorway, leaning out through it, fading with distance (only the hold's air while bulkhead A is sealed)
		if (DraftAccelG > 0.f && (!bDraftHoldOnly || TTMEvaAccess::IsInAirlockRoom(this, Centre)))
		{
			const FVector ToDoor = Doorway - Centre;
			const float Distance = ToDoor.Size();
			// The jettison's whole-hold pull is for the hold only (with the interlock open the cabin keeps the fade). A
			// shared lane failed (14b retest: strapped C-01 sat in it, the heavy crate stopped behind it, the cart ricocheted
			// hull to hull), so each body plans its own way out round whatever won't move and has its velocity steered
			// onto it (SteerJettison).
			// Cargo and the cart only: a ship prop (the hung LifeRing_0) was planned, and failed, in every burst
			const bool bWholeHold = bDraftJettisonBurst && (bDraftHoldOnly || TTMEvaAccess::IsInAirlockRoom(this, Centre))
				&& ShipVolumeIsJettisonCargo(Body);
			if (bWholeHold)
			{
				const float Falloff = FMath::Lerp(1.f, DraftTuning.HoldBurstFarScale, FMath::Clamp(Distance / DraftTuning.RangeCm, 0.f, 1.f));
				// Accelerations (AddForce with bAccelChange below, the base force x mass): a 120 kg crate goes like a 10 kg one
				SteerJettison(Body, Centre, Velocity, Doorway, Outward, DraftAccelG * Gravity * Falloff, Now, Accel, BaseAccel, TorqueAccel);
			}
			else
			{
				const FVector Direction = (ToDoor.GetSafeNormal() + Outward * DraftTuning.OutwardBias).GetSafeNormal();
				if (!Direction.IsNearlyZero())
				{
					const float SpeedScale = ShipVolumeSpeedTaper(FVector::DotProduct(Velocity, Direction), DraftTuning.MaxSpeedCmS);
					const float Falloff = FMath::Lerp(1.f, DraftTuning.FarScale, FMath::Clamp(Distance / DraftTuning.RangeCm, 0.f, 1.f));
					// An acceleration (AddForce with bAccelChange below): a 120 kg crate goes like a 10 kg one
					Accel += Direction * (DraftAccelG * Gravity * Falloff * SpeedScale);
				}
			}
		}

		// F2 felt motion: the tilted cabin's downhill push (and throttle fore/aft). Most of it at floor level with grip
		// relief like the launch rumble, a share at the centre of mass so tall things lean. A body that cannot beat its
		// own friction with it is left alone (and stays asleep), so a gentle bank moves only the cart and loose cups.
		if (bNavFelt)
		{
			const float Friction = ShipVolumeBodyFriction(Body);
			const float ReliefG = NavSlide * NavFeltTuning.SlideGripRelief * Friction;
			const bool bCanSlide = NavFeltG + ReliefG > Friction;
			if (bCanSlide || Velocity.SizeSquared() > FMath::Square(5.f))
			{
				const float SpeedScale = ShipVolumeSpeedTaper(FVector::DotProduct(Velocity, NavDir), NavFeltTuning.MaxSlideSpeedCmS);
				Accel += NavPush * (NavFeltTuning.TipShare * SpeedScale);
				BaseAccel += NavPush * ((1.f - NavFeltTuning.TipShare) * SpeedScale) + NavDir * (ReliefG * Gravity * SpeedScale);
				++NavPushed;
			}
		}

		const bool bPush = !Accel.IsNearlyZero() || !BaseAccel.IsNearlyZero() || !TorqueAccel.IsNearlyZero();
		if (!Body->IsAnyRigidBodyAwake())
		{
			if (!bPush && !bJolt)
			{
				continue;	// asleep and nothing to do: let it sleep
			}
			Body->WakeAllRigidBodies();
		}
		if (!Accel.IsNearlyZero())
		{
			// Acceleration change: mass independent (a 120 kg crate slides like a 10 kg one)
			Body->AddForce(Accel * Scale, NAME_None, true);
		}
		if (!BaseAccel.IsNearlyZero())
		{
			// No acceleration-change variant at a location: scale by mass. Lowest point of the body, under its centre.
			const FVector BasePoint(Centre.X, Centre.Y, Body->Bounds.Origin.Z - Body->Bounds.BoxExtent.Z);
			Body->AddForceAtLocation(BaseAccel * (Scale * Body->GetMass()), BasePoint);
		}
		if (!TorqueAccel.IsNearlyZero())
		{
			Body->AddTorqueInRadians(TorqueAccel * Scale, NAME_None, true);
		}
		if (bJolt)
		{
			Body->AddImpulse(JoltDeltaV * Scale, NAME_None, true);
		}

		// Tumble guard while the ship moves: extra angular damping and a spin cap. Crates still slide, hop and can tip
		// onto a side; they don't cartwheel. (The cart's own upright drive keeps it flat as before.)
		const FShipShakeParams& Spin = NetState.bShaking ? Shake : LaunchShakeTuning;
		FVector AngularVelocity = Body->GetPhysicsAngularVelocityInRadians();
		const float MaxSpin = FMath::DegreesToRadians(Spin.MaxAngularSpeedDegS);
		if (MaxSpin > 0.f && AngularVelocity.SizeSquared() > FMath::Square(MaxSpin))
		{
			AngularVelocity = AngularVelocity.GetClampedToMaxSize(MaxSpin);
			Body->SetPhysicsAngularVelocityInRadians(AngularVelocity);
			++SpinClampCount;
		}
		if (Spin.AngularDamping > 0.f && !AngularVelocity.IsNearlyZero(1.e-3f))
		{
			Body->AddTorqueInRadians(-AngularVelocity * (Spin.AngularDamping * Scale), NAME_None, true);
		}
		++Pushed;
	}
	PeakPushedBodies = FMath::Max(PeakPushedBodies, Pushed);
	NavFeltPushedBodies = NavPushed;
	NavFeltPeakBodies = FMath::Max(NavFeltPeakBodies, NavPushed);
}

// ---------------------------------------------------------------------------------------------------------------------
// Loose body guard (server): nothing sinks into or falls through the hull for good

bool AShipInteriorVolume::IsGuardEmbedded(const UPrimitiveComponent* Body) const
{
	const FLooseBodyGuard* Guard = Body ? GuardedBodies.Find(TWeakObjectPtr<UPrimitiveComponent>(const_cast<UPrimitiveComponent*>(Body))) : nullptr;
	return Guard && Guard->bEmbedded;
}

bool AShipInteriorVolume::ProbeBodyEmbedded(const UPrimitiveComponent* Body) const
{
	using namespace ShipInteriorVolumeLocal;

	const UWorld* World = GetWorld();
	FBox LocalBox;
	bool bBoxShaped = false;
	if (!World || !ShipVolumeBodyLocalBox(Body, LocalBox, bBoxShaped) || !bBoxShaped)
	{
		return false;	// only exact boxes: a probe from a hull's bounds would see a resting cup or cart as stuck
	}
	const FVector Half = LocalBox.GetExtent();
	const FVector Inset(FMath::Min(EmbeddedProbeInsetCm, Half.X * 0.3f), FMath::Min(EmbeddedProbeInsetCm, Half.Y * 0.3f),
		FMath::Min(EmbeddedProbeInsetCm, Half.Z * 0.3f));
	const FVector ProbeHalf = Half - Inset;
	if (ProbeHalf.GetMin() < 0.5f)
	{
		return false;
	}
	const FTransform& Transform = Body->GetComponentTransform();
	const FVector Centre = Transform.GetLocation() + Transform.GetRotation().RotateVector(LocalBox.GetCenter());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeEmbedProbe), false, Body->GetOwner());
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Centre, Transform.GetRotation(), FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeBox(ProbeHalf), Params);
	// Only hull that blocks this body counts: pawn-only walls (the rear door's PawnBlocker in space) and other static
	// shapes the body passes through are not "the hull"
	const ECollisionChannel BodyChannel = Body->GetCollisionObjectType();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Other = Overlap.GetComponent();
		if (Other && Other->GetCollisionResponseToChannel(BodyChannel) == ECR_Block
			&& Body->GetCollisionResponseToChannel(Other->GetCollisionObjectType()) == ECR_Block)
		{
			return true;
		}
	}
	return false;
}

FTransform AShipInteriorVolume::FindRescueTransform(const UPrimitiveComponent* Body, const FLooseBodyGuard& Guard, bool bUseSafe) const
{
	using namespace ShipInteriorVolumeLocal;

	const UWorld* World = GetWorld();
	const FTransform BoxTransform = Box ? Box->GetComponentTransform() : GetActorTransform();
	const FVector Extent = Box ? Box->GetUnscaledBoxExtent() : FVector(100.f);
	const float Top = BoxTransform.TransformPosition(FVector(0.f, 0.f, Extent.Z)).Z;
	const float Bottom = BoxTransform.TransformPosition(FVector(0.f, 0.f, -Extent.Z)).Z;

	FBox LocalBox(FVector(-10.f), FVector(10.f));
	bool bBoxShapedUnused = false;
	ShipVolumeBodyLocalBox(Body, LocalBox, bBoxShapedUnused);

	FTransform Target;
	if (bUseSafe && Guard.bHasSafe)
	{
		Target = Guard.SafeTransform;
		Target.AddToTranslation(FVector(0.f, 0.f, ShipVolumeGuardRescueLiftCm));
	}
	else
	{
		// The floor under the middle of the volume, upright, keeping the body's heading
		const FRotator Upright(0.f, Body->GetComponentRotation().Yaw, 0.f);
		const FVector Middle = BoxTransform.GetLocation();
		float FloorZ = Bottom;
		if (World)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeRescueFloor), false, Body->GetOwner());
			if (World->LineTraceSingleByObjectType(Hit, FVector(Middle.X, Middle.Y, Top - 5.f), FVector(Middle.X, Middle.Y, Bottom - 50.f),
				FCollisionObjectQueryParams(ECC_WorldStatic), Params))
			{
				FloorZ = Hit.ImpactPoint.Z;
			}
		}
		// Upright: the body's lowest point is LocalBox.Min.Z below its origin
		Target = FTransform(Upright, FVector(Middle.X, Middle.Y, FloorZ - LocalBox.Min.Z + ShipVolumeGuardRescueLiftCm),
			Body->GetComponentTransform().GetScale3D());
	}

	// Lift it clear of anything already there (another bag on the rack, a player), up to the volume top
	if (World)
	{
		FCollisionObjectQueryParams Blockers;
		Blockers.AddObjectTypesToQuery(ECC_WorldStatic);
		Blockers.AddObjectTypesToQuery(ECC_WorldDynamic);
		Blockers.AddObjectTypesToQuery(ECC_PhysicsBody);
		Blockers.AddObjectTypesToQuery(ECC_Pawn);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeRescueClear), false, Body->GetOwner());
		const FVector ClearHalf = (LocalBox.GetExtent() - FVector(1.f)).ComponentMax(FVector(0.5f));
		for (int32 Try = 0; Try < ShipVolumeGuardClearTries; ++Try)
		{
			const FVector Centre = Target.GetLocation() + Target.GetRotation().RotateVector(LocalBox.GetCenter());
			if (!World->OverlapAnyTestByObjectType(Centre, Target.GetRotation(), Blockers, FCollisionShape::MakeBox(ClearHalf), Params)
				|| Target.GetLocation().Z + ShipVolumeGuardClearStepCm > Top)
			{
				break;
			}
			Target.AddToTranslation(FVector(0.f, 0.f, ShipVolumeGuardClearStepCm));
		}
	}
	return Target;
}

void AShipInteriorVolume::RescueLooseBody(UPrimitiveComponent* Body, FLooseBodyGuard& Guard, const TCHAR* Why, double Now)
{
	using namespace ShipInteriorVolumeLocal;

	AActor* BodyActor = Body ? Body->GetOwner() : nullptr;
	if (!BodyActor)
	{
		return;
	}
	if (Now - Guard.LastRescueTime > ShipVolumeGuardRepeatSeconds)
	{
		Guard.RecentRescues = 0;
	}
	// First time: back where it last rested. Again within 10 s (that spot keeps failing): the cabin floor in the middle
	const bool bUseSafe = Guard.bHasSafe && Guard.RecentRescues == 0;
	const FVector From = Body->GetComponentLocation();
	const FTransform Target = FindRescueTransform(Body, Guard, bUseSafe);

	if (ACargoCrate* Crate = Cast<ACargoCrate>(BodyActor))
	{
		Crate->ResetToTransform(Target);	// zero velocity, wakes it, clients snap, no dent for the drop
	}
	else
	{
		Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		BodyActor->SetActorTransform(Target, false, nullptr, ETeleportType::ResetPhysics);
		Body->WakeAllRigidBodies();
		BodyActor->ForceNetUpdate();
	}

	++Guard.RecentRescues;
	++Guard.TotalRescues;
	++GuardRescueCount;
	Guard.LastRescueTime = Now;
	Guard.bEmbedded = false;
	Guard.EmbeddedSince = -1.0;
	Guard.bOutside = false;
	Guard.LastSeenInside = Now;
	Guard.LastInsideCom = Target.GetLocation();

	if (Guard.TotalRescues <= ShipVolumeGuardLoudRescues)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] Loose body guard: %s %s at %s; put back %s at %s (rescue %d for it, %d in all)%s"),
			*GetNameSafe(BodyActor), Why, *From.ToCompactString(), bUseSafe ? TEXT("where it last rested") : TEXT("on the cabin floor"),
			*Target.GetLocation().ToCompactString(), Guard.TotalRescues, GuardRescueCount,
			Guard.TotalRescues == ShipVolumeGuardLoudRescues ? TEXT("; further rescues of it are logged at Verbose") : TEXT(""));
	}
	else
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Loose body guard: %s %s; put back (rescue %d)"), *GetNameSafe(BodyActor), Why, Guard.TotalRescues);
	}
}

void AShipInteriorVolume::TickLooseBodyGuard(double Now)
{
	using namespace ShipInteriorVolumeLocal;

	if (!bLooseBodyGuard || Now < NextGuardTime || !Box)
	{
		return;
	}
	NextGuardTime = Now + LooseGuardIntervalSeconds;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// A scripted roll carries everything round the cabin on purpose: no rest spots, no rescues while it runs
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	float RollDeg = 0.f;
	if (Nav && Nav->GetScriptedRollAngleDeg(RollDeg))
	{
		for (TPair<TWeakObjectPtr<UPrimitiveComponent>, FLooseBodyGuard>& Pair : GuardedBodies)
		{
			Pair.Value.bEmbedded = false;
			Pair.Value.EmbeddedSince = -1.0;
			Pair.Value.bHasSafe = false;
		}
		return;
	}

	// Inside: note where each loose body rests, and whether it is stuck in the hull
	TArray<UPrimitiveComponent*> Inside;
	GatherLooseBodies(Inside);
	TSet<const UPrimitiveComponent*> SeenInside;
	int32 Probes = 0;
	for (UPrimitiveComponent* Body : Inside)
	{
		if (!Body || ShipVolumeIsHeld(Body) || !Body->IsGravityEnabled())
		{
			// Held: the holder has it (and it goes wherever they carry it). No gravity: someone else moves it.
			GuardedBodies.Remove(Body);
			continue;
		}
		SeenInside.Add(Body);
		FLooseBodyGuard& Guard = GuardedBodies.FindOrAdd(Body);
		Guard.LastSeenInside = Now;
		Guard.bOutside = false;
		Guard.LastInsideCom = Body->GetCenterOfMass();

		if (!Body->IsAnyRigidBodyAwake())
		{
			// Asleep = at rest, and nothing sinks while asleep
			Guard.bEmbedded = false;
			Guard.EmbeddedSince = -1.0;
			Guard.SafeTransform = Body->GetComponentTransform();
			Guard.bHasSafe = true;
			continue;
		}

		Guard.bEmbedded = Probes < ShipVolumeGuardMaxProbes && ProbeBodyEmbedded(Body);
		++Probes;
		if (Guard.bEmbedded)
		{
			if (Guard.EmbeddedSince < 0.0)
			{
				Guard.EmbeddedSince = Now;
			}
			else if (Now - Guard.EmbeddedSince >= EmbeddedRescueSeconds)
			{
				RescueLooseBody(Body, Guard, TEXT("stuck in the hull"), Now);
			}
			continue;
		}
		Guard.EmbeddedSince = -1.0;
		if (Body->GetPhysicsLinearVelocity().SizeSquared() < FMath::Square(ShipVolumeGuardRestSpeedCmS)
			&& Body->GetPhysicsAngularVelocityInDegrees().SizeSquared() < FMath::Square(ShipVolumeGuardRestSpinDegS))
		{
			Guard.SafeTransform = Body->GetComponentTransform();
			Guard.bHasSafe = true;
		}
	}

	// Gone from inside: through the hull (put back) or out of a door (left alone, forgotten after a while)
	const FTransform BoxTransform = Box->GetComponentTransform();
	const FVector Extent = Box->GetUnscaledBoxExtent();
	for (auto It = GuardedBodies.CreateIterator(); It; ++It)
	{
		UPrimitiveComponent* Body = It.Key().Get();
		if (!Body || !Body->GetOwner() || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body) || ShipVolumeIsHeld(Body))
		{
			It.RemoveCurrent();
			continue;
		}
		if (SeenInside.Contains(Body))
		{
			continue;
		}
		FLooseBodyGuard& Guard = It.Value();
		const FVector Com = Body->GetCenterOfMass();
		if (ContainsPoint(Com))
		{
			Guard.LastSeenInside = Now;	// inside but not gathered this time (e.g. no overlap reported): keep it
			continue;
		}

		const TCHAR* Why = nullptr;
		const FVector Local = BoxTransform.InverseTransformPosition(Com);
		const bool bWithinLength = FMath::Abs(Local.X) <= Extent.X;
		if (!Guard.bOutside && bWithinLength)
		{
			// Its first look outside, through the floor, the side walls or the roof (not the ends: the cabin goes on past
			// them, through hatches with sills): did the way out from its last spot inside cross the hull? A door is open.
			Guard.bOutside = true;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeGuardExit), false, Body->GetOwner());
			if (World->LineTraceSingleByObjectType(Hit, Guard.LastInsideCom, Com, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
			{
				Why = TEXT("went through the hull");
			}
		}
		Guard.bOutside = true;
		if (!Why)
		{
			// Under the cabin floor, inside its footprint: nothing gets there except through the floor
			if (bWithinLength && FMath::Abs(Local.Y) <= Extent.Y && Local.Z < -Extent.Z - BelowFloorRescueCm)
			{
				Why = TEXT("fell through the floor");
			}
		}
		if (Why)
		{
			RescueLooseBody(Body, Guard, Why, Now);
			continue;
		}
		if (Now - Guard.LastSeenInside > ShipVolumeGuardForgetSeconds)
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// F2 scripted full roll (every machine: the same angle from server time, so replicated bodies don't fight it)

void AShipInteriorVolume::TickScriptedRollGravity(float DeltaSeconds)
{
	using namespace ShipInteriorVolumeLocal;

	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	float RollDeg = 0.f;
	if (!Nav || !Nav->GetScriptedRollAngleDeg(RollDeg))
	{
		if (RollGravityBodies.Num() > 0)
		{
			RestoreRollGravity();
		}
		RollCandidates.Reset();
		return;
	}

	const double Now = GetMotionTime();
	if (Now >= NextRollRefreshTime || RollCandidates.Num() == 0)
	{
		NextRollRefreshTime = Now + ShipVolumeRollRefreshSeconds;
		TArray<UPrimitiveComponent*> Bodies;
		GatherLooseBodies(Bodies);	// secured bodies are left out: strapped cargo rolls with the ship
		if (Bodies.Num() > MaxPushedBodies)
		{
			Bodies.SetNum(MaxPushedBodies);
		}
		RollCandidates.Reset(Bodies.Num());
		for (UPrimitiveComponent* Body : Bodies)
		{
			RollCandidates.Add(Body);
		}
	}

	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	const FVector GravityDir = Nav->GetCabinGravityDirection(RollDeg);
	const float MaxSpeed = Nav->GetFeltTuning().ScriptedRollMaxBodySpeedCmS;

	// Bodies that left the cabin (or got secured or picked up) get world gravity back
	for (int32 Index = RollGravityBodies.Num() - 1; Index >= 0; --Index)
	{
		UPrimitiveComponent* Body = RollGravityBodies[Index].Get();
		if (!Body)
		{
			RollGravityBodies.RemoveAtSwap(Index);
			continue;
		}
		if (!Body->IsSimulatingPhysics() || !ContainsPoint(Body->GetCenterOfMass()) || ShipVolumeIsSecured(Body) || ShipVolumeIsHeld(Body))
		{
			Body->SetEnableGravity(true);
			RollGravityBodies.RemoveAtSwap(Index);
		}
	}

	int32 Clamped = 0;
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : RollCandidates)
	{
		UPrimitiveComponent* Body = Entry.Get();
		if (!Body || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body) || ShipVolumeIsHeld(Body) || !ContainsPoint(Body->GetCenterOfMass()))
		{
			continue;
		}
		if (Body->IsGravityEnabled())
		{
			Body->SetEnableGravity(false);
			RollGravityBodies.AddUnique(Body);
		}
		Body->WakeAllRigidBodies();
		Body->AddForce(GravityDir * Gravity, NAME_None, true);
		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		if (Velocity.SizeSquared() > FMath::Square(MaxSpeed))
		{
			Body->SetPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(MaxSpeed));
			++Clamped;
		}
	}
	if (Clamped > 0)
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Scripted roll: %d bod%s clamped to %.0f cm/s"), Clamped, Clamped == 1 ? TEXT("y") : TEXT("ies"), MaxSpeed);
	}
}

void AShipInteriorVolume::RestoreRollGravity()
{
	int32 Restored = 0;
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : RollGravityBodies)
	{
		if (UPrimitiveComponent* Body = Entry.Get())
		{
			Body->SetEnableGravity(true);
			Body->WakeAllRigidBodies();
			++Restored;
		}
	}
	RollGravityBodies.Reset();
	if (Restored > 0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Scripted roll over: world gravity back on for %d bod%s"), Restored, Restored == 1 ? TEXT("y") : TEXT("ies"));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Camera (every machine with local players; cosmetic)

float AShipInteriorVolume::ComputeCameraScale(double Now) const
{
	float Scale = 0.f;
	if (NetState.bShaking)
	{
		const FShipShakeParams& Shake = NetState.Shake;
		Scale += ComputeShakeEnvelope(Shake, Now - NetState.ShakeStartServerTime) * Shake.Intensity * Shake.CameraShakeScale;
	}
	if (NetState.bDrafting && !IsDraftQuietByVent(Now))
	{
		const bool bInBurst = NetState.bDraftBurst && Now - NetState.DraftStartServerTime < GetDraftBurstSeconds();
		Scale += bInBurst ? DraftTuning.CameraBurstScale : DraftTuning.CameraSteadyScale;
	}
	// F2: hard manoeuvres rumble (every machine, from the replicated nav state)
	if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		Scale += Nav->GetCameraFeltShake();
	}
	return Scale;
}

void AShipInteriorVolume::UpdateLocalCameraShakes(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Jolt kicks: react to a changed count, but not to the count a late joiner first receives
	const int32 JoltCount = NetState.JoltCount;
	if (LastSeenJoltCount >= 0 && JoltCount != LastSeenJoltCount)
	{
		CameraKick = FMath::Max(CameraKick, NetState.LastJoltCameraScale * CameraJoltKickScale);
	}
	LastSeenJoltCount = JoltCount;
	CameraKick = FMath::Max(0.f, CameraKick - DeltaSeconds * (CameraJoltKickScale / CameraJoltDecaySeconds));

	const float Scale = ComputeCameraScale(GetMotionTime()) + CameraKick;
	const bool bWantShake = Scale > 0.001f && CameraShakeClass;

	// Nothing running and nothing wanted: done
	if (!bWantShake && LocalShakes.Num() == 0)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager)
		{
			continue;
		}
		FLocalShake* Entry = LocalShakes.FindByPredicate([PC](const FLocalShake& Item) { return Item.Controller.Get() == PC; });
		if (!Entry)
		{
			if (!bWantShake)
			{
				continue;
			}
			Entry = &LocalShakes.AddDefaulted_GetRef();
			Entry->Controller = PC;
		}

		UCameraShakeBase* Instance = Entry->Instance.Get();
		const bool bInstanceLive = Instance && Instance->IsActive() && Instance->GetCameraManager() == PC->PlayerCameraManager;
		if (bWantShake)
		{
			if (!bInstanceLive)
			{
				Entry->Instance = PC->PlayerCameraManager->StartCameraShake(CameraShakeClass, Scale);
			}
			else
			{
				Instance->ShakeScale = Scale;
			}
		}
		else if (bInstanceLive)
		{
			PC->PlayerCameraManager->StopCameraShake(Instance, true);
			Entry->Instance = nullptr;
		}
	}

	// Forget controllers that left, and entries with no shake once nothing is wanted
	LocalShakes.RemoveAll([bWantShake](const FLocalShake& Item)
	{
		return !Item.Controller.IsValid() || (!bWantShake && !Item.Instance.IsValid());
	});
}
