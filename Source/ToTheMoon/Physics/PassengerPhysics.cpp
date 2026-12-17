// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/PassengerPhysics.h"
#include "Physics/ShipInteriorVolume.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/GrabbableComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerSeat.h"
#include "AIController.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"

namespace PassengerPhysicsLocal
{
	/** Clear-spot search: heights above the start tried at each spot (cm). The first is a hair up, off the floor. */
	constexpr float PaxSpotLiftsCm[] = { 2.f, 25.f, 50.f };

	/** Clear-spot search: directions tried, as yaw offsets from the launch direction (degrees), in order of preference. */
	constexpr float PaxSpotYawsDeg[] = { 0.f, 45.f, -45.f, 90.f, -90.f, 135.f, -135.f, 180.f };

	/** Clear-spot search: distances tried, as fractions of SeatExitMaxDistanceCm. */
	constexpr float PaxSpotDistanceFractions[] = { 0.4f, 0.7f, 1.f };

	/** Mesh overlap test: the capsule is shrunk by this (cm), so resting on the floor or against a wall is not "inside". */
	constexpr float PaxSpotMeshShrinkCm = 3.f;

	/** Free-floor search: at most this many grid cells each way from the origin (caps the cost if the step is tuned tiny). */
	constexpr int32 PaxFloorSearchMaxCells = 25;

	/** Free-floor search: a standing spot may overlap a seat or wall by this much (cm); the movement pushes it out. The
	 *  Lvl_PassengerRun aisle is barely wider than a passenger (seat collision reaches x ±67 from a seat centre at ±100). */
	constexpr float PaxFreeSpotSlackCm = 6.f;

	/** A free-floor standing spot is this far above the floor (cm). */
	constexpr float PaxStandLiftCm = 2.f;

	/** Free-floor search: footprint samples are this fraction of the capsule radius out from its centre (inside the
	 *  slack capsule that is overlap-tested, so a sample never starts inside a wall). */
	constexpr float PaxFootprintRadiusFraction = 0.8f;

	/** Free-floor search: NavMesh projection box half size (cm): sideways, and up and down. */
	constexpr float PaxNavProjectSideCm = 15.f;
	constexpr float PaxNavProjectHeightCm = 60.f;

	/** Free-floor search: stop after scoring this many free spots (caps the footprint and NavMesh tests per search). */
	constexpr int32 PaxMaxScoredSpots = 48;

	/** Free-floor line traces end this far below the known ship floor (cm), or this far below the capsule bottom when
	 *  the floor height is unknown. */
	constexpr float PaxFloorTraceBelowCm = 50.f;
	constexpr float PaxFloorTraceUnknownDepthCm = 200.f;

	/** The ship floor under the launch start is looked for this far below the capsule bottom (cm). */
	constexpr float PaxFloorRefDepthCm = 200.f;

	/** Ballistic flight time used to aim (s): clamped so a nearly flat or impossible arc still gives a sane speed. */
	constexpr float PaxMinFlightSeconds = 0.15f;
	constexpr float PaxMaxFlightSeconds = 1.2f;

	/** A re-aim that moves the landing point less than this (cm) is not logged. */
	constexpr float PaxAimLogMinCm = 15.f;

	/** Landing watch: the support probe is a sphere of this fraction of the capsule radius, reaching this far below the
	 *  capsule bottom (cm). */
	constexpr float PaxProbeRadiusFraction = 0.6f;
	constexpr float PaxProbeBelowCm = 25.f;

	/** Landing watch: after a hop it gets at least this long (s) before the watch times out. */
	constexpr double PaxHopGraceSeconds = 1.5;

	/** Landing watch: nothing is judged in the first this long after a launch (s), so the launch is under way. */
	constexpr double PaxMinWatchSeconds = 0.15;

	/** Free-floor spots: the centre pull (AisleCentrePullCm) is tried at these fractions, full first. */
	constexpr float PaxCentrePullFractions[] = { 1.f, 0.66f, 0.33f };

	/** What counts as the ship floor for the floor rules. */
	struct FPaxFloorRef
	{
		bool bHas = false;
		float Z = 0.f;
		float Tolerance = 15.f;
		float MinNormalZ = 0.7f;
	};

	/** Does a capsule of Shape at Location overlap anything that blocks Capsule, or any colliding part of Extra
	 *  (the seat or carrier it just left, even if that does not block pawns)? */
	bool PaxSpotBlocked(const UWorld* World, const UCapsuleComponent* Capsule, const FCollisionShape& Shape, const FVector& Location,
		const AActor* Extra)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PassengerLaunchSpot), false, Capsule->GetOwner());
		FCollisionResponseParams ResponseParams;
		Capsule->InitSweepCollisionParams(Params, ResponseParams);
		if (World->OverlapBlockingTestByChannel(Location, FQuat::Identity, Capsule->GetCollisionObjectType(), Shape, Params, ResponseParams))
		{
			return true;
		}
		if (Extra)
		{
			TInlineComponentArray<UPrimitiveComponent*> Components(Extra);
			const ECollisionChannel PawnChannel = Capsule->GetCollisionObjectType();
			for (const UPrimitiveComponent* Component : Components)
			{
				// Its meshes (the seat itself, even one that lets pawns through) and anything that blocks pawns; not
				// query-only helper volumes such as a seat's Use zone (they would push every spot away)
				if (!Component || !Component->IsQueryCollisionEnabled()
					|| (!Component->IsA<UMeshComponent>() && Component->GetCollisionResponseToChannel(PawnChannel) != ECR_Block))
				{
					continue;
				}
				if (Component->OverlapComponent(Location, FQuat::Identity, Shape))
				{
					return true;
				}
			}
		}

		// Any colliding mesh, even one that lets pawns through (a seat), shrunk a little so touching the floor or a wall
		// does not count. The passenger code detaches from the seat before launching, so the seat is not "Extra" then.
		const FCollisionShape Inner = FCollisionShape::MakeCapsule(FMath::Max(Shape.GetCapsuleRadius() - PaxSpotMeshShrinkCm, 1.f),
			FMath::Max(Shape.GetCapsuleHalfHeight() - PaxSpotMeshShrinkCm, 1.f));
		FCollisionObjectQueryParams ObjectParams;
		ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
		ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity, ObjectParams, Inner, Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (Overlap.GetComponent() && Overlap.GetComponent()->IsA<UMeshComponent>())
			{
				return true;
			}
		}
		return false;
	}

	/** Is there a wall between From and To (line on the capsule's channel, ignoring the passenger and Ignored)? */
	bool PaxSpotWallBetween(const UWorld* World, const UCapsuleComponent* Capsule, const FVector& From, const FVector& To, const AActor* Ignored)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PassengerLaunchSpotPath), false, Capsule->GetOwner());
		if (Ignored)
		{
			Params.AddIgnoredActor(Ignored);
		}
		FCollisionResponseParams ResponseParams;
		Capsule->InitSweepCollisionParams(Params, ResponseParams);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, From, To, Capsule->GetCollisionObjectType(), Params, ResponseParams))
		{
			return false;
		}
		// A line that starts inside the seat we are escaping is not a wall
		return Hit.bBlockingHit && !Hit.bStartPenetrating && Hit.Distance > KINDA_SMALL_NUMBER;
	}

	/** First blocking hit on the passenger's channel on a line From -> To (the passenger and IgnoredComponents ignored). */
	bool PaxFloorLine(const UWorld* World, const UCapsuleComponent* Capsule, const FVector& From, const FVector& To, FHitResult& OutHit,
		const TArray<const UPrimitiveComponent*>* IgnoredComponents = nullptr)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PassengerFloorTrace), false, Capsule->GetOwner());
		if (IgnoredComponents)
		{
			for (const UPrimitiveComponent* Component : *IgnoredComponents)
			{
				Params.AddIgnoredComponent(Component);
			}
		}
		FCollisionResponseParams ResponseParams;
		Capsule->InitSweepCollisionParams(Params, ResponseParams);
		return World->LineTraceSingleByChannel(OutHit, From, To, Capsule->GetCollisionObjectType(), Params, ResponseParams);
	}

	/** The ship floor height under From: the first flat surface straight down that is a passenger floor, skipping seats,
	 *  racks, bags and pawns (IsNotPassengerFloor) in between. */
	bool PaxFindShipFloorZ(const UWorld* World, const UCapsuleComponent* Capsule, const FVector& From, float Depth, float MinNormalZ, float& OutZ)
	{
		TArray<const UPrimitiveComponent*> Skipped;
		for (int32 Attempt = 0; Attempt < 6; ++Attempt)
		{
			FHitResult Hit;
			if (!PaxFloorLine(World, Capsule, From, From - FVector(0.f, 0.f, Depth), Hit, &Skipped))
			{
				return false;
			}
			const UPrimitiveComponent* Component = Hit.GetComponent();
			if (!Component)
			{
				return false;
			}
			if (Hit.bStartPenetrating || UPassengerPhysics::IsNotPassengerFloor(Component) || Hit.ImpactNormal.Z < MinNormalZ)
			{
				Skipped.Add(Component);
				continue;
			}
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}
		return false;
	}

	/** Is the first thing straight down from (X, Y, TopZ) the ship floor (a passenger floor, flat, at the floor height)? */
	bool PaxFloorAt(const UWorld* World, const UCapsuleComponent* Capsule, float X, float Y, float TopZ, const FPaxFloorRef& Floor, float& OutZ)
	{
		const float BottomZ = Floor.bHas ? Floor.Z - PaxFloorTraceBelowCm
			: TopZ - Capsule->GetScaledCapsuleHalfHeight() - PaxFloorTraceUnknownDepthCm;
		FHitResult Hit;
		if (!PaxFloorLine(World, Capsule, FVector(X, Y, TopZ), FVector(X, Y, BottomZ), Hit) || Hit.bStartPenetrating)
		{
			return false;
		}
		if (UPassengerPhysics::IsNotPassengerFloor(Hit.GetComponent()) || Hit.ImpactNormal.Z < Floor.MinNormalZ)
		{
			return false;
		}
		if (Floor.bHas && FMath::Abs(Hit.ImpactPoint.Z - Floor.Z) > Floor.Tolerance)
		{
			return false;
		}
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}

	/** Is the floor under a standing capsule's whole footprint level: at 4 points (along and across the ship, at
	 *  PaxFootprintRadiusFraction of its radius) the ship floor (seats, racks, bags skipped) is within MaxRise of FloorZ?
	 *  False where half the footprint is on the curved lower hull or a ledge. */
	bool PaxFootprintLevel(const UWorld* World, const UCapsuleComponent* Capsule, const FVector2D& Centre, const FVector2D& AxisForward,
		const FVector2D& AxisSide, float CapsuleRadius, float HalfHeight, float FloorZ, float MinNormalZ, float MaxRise)
	{
		const float Reach = CapsuleRadius * PaxFootprintRadiusFraction;
		const FVector2D Offsets[] = { AxisForward * Reach, -AxisForward * Reach, AxisSide * Reach, -AxisSide * Reach };
		for (const FVector2D& Offset : Offsets)
		{
			const FVector2D Point = Centre + Offset;
			float PointFloorZ = 0.f;
			if (!PaxFindShipFloorZ(World, Capsule, FVector(Point.X, Point.Y, FloorZ + HalfHeight), HalfHeight + PaxFloorTraceBelowCm, MinNormalZ, PointFloorZ)
				|| FMath::Abs(PointFloorZ - FloorZ) > MaxRise)
			{
				return false;
			}
		}
		return true;
	}

	/** Does the floor point project onto the NavMesh (within PaxNavProjectSideCm sideways)? Unset when there is no NavMesh. */
	TOptional<bool> PaxOnNavMesh(const UNavigationSystemV1* NavSys, const FVector& FloorPoint)
	{
		if (!NavSys || !NavSys->GetDefaultNavDataInstance())
		{
			return TOptional<bool>();
		}
		FNavLocation NavLocation;
		return NavSys->ProjectPointToNavigation(FloorPoint, NavLocation, FVector(PaxNavProjectSideCm, PaxNavProjectSideCm, PaxNavProjectHeightCm));
	}

	/**
	 *  The best free floor spot (a standing capsule centre) within Radius of Origin. Free: ship floor under it, the
	 *  standing capsule clear of everything (seats included; PaxFreeSpotSlackCm of overlap allowed, the movement
	 *  depenetrates that), inside Ship if given, and (bNeedPath) no wall, seat back or pawn on a straight line from Origin
	 *  at Origin's height. Best = lowest cost: distance to Preferred, + AisleSideWeight per cm beyond AisleHalfWidthCm off
	 *  the ship's centre line (Ship only), + UnevenFootprintPenaltyCm if the footprint is not level, + OffNavMeshPenaltyCm
	 *  if a NavMesh exists and the spot is off it. Candidates: Preferred itself, then a grid Step apart aligned with the
	 *  ship's long axis, so a narrow aisle along the ship is always sampled. Deterministic (fixed order, stable sort,
	 *  first of equal costs wins).
	 */
	bool PaxFindFreeFloorSpot(const UWorld* World, const UCapsuleComponent* Capsule, const FCollisionShape& Shape, const AShipInteriorVolume* Ship,
		const FPaxFloorRef& Floor, const FVector& Origin, const FVector& Preferred, float Radius, float Step, bool bNeedPath, FVector& OutStand,
		bool* bOutLevel = nullptr)
	{
		const UPassengerPhysics* Tuning = GetDefault<UPassengerPhysics>();
		const float HalfHeight = Shape.GetCapsuleHalfHeight();
		const FCollisionShape SlackShape = FCollisionShape::MakeCapsule(FMath::Max(Shape.GetCapsuleRadius() - PaxFreeSpotSlackCm, 1.f), HalfHeight);
		const FVector2D Origin2D(Origin.X, Origin.Y);
		const FVector2D Preferred2D(Preferred.X, Preferred.Y);
		FVector2D AxisForward = Ship ? FVector2D(Ship->GetAftDirection().X, Ship->GetAftDirection().Y).GetSafeNormal() : FVector2D(1.f, 0.f);
		if (AxisForward.IsNearlyZero())
		{
			AxisForward = FVector2D(1.f, 0.f);
		}
		const FVector2D AxisSide(-AxisForward.Y, AxisForward.X);
		// The ship's centre line (the aisle) passes through the aft face centre
		const FVector2D AxisPoint = Ship ? FVector2D(Ship->GetAftFaceCentre().X, Ship->GetAftFaceCentre().Y) : Origin2D;
		const float SideWeight = Ship ? Tuning->AisleSideWeight : 0.f;

		struct FPaxCandidate
		{
			FVector2D Point;
			float Cost;
		};
		auto BaseCost = [&](const FVector2D& Point) -> float
		{
			const float OffAxis = FMath::Abs(FVector2D::DotProduct(Point - AxisPoint, AxisSide));
			return FVector2D::Distance(Point, Preferred2D) + SideWeight * FMath::Max(OffAxis - Tuning->AisleHalfWidthCm, 0.f);
		};

		TArray<FPaxCandidate> Candidates;
		Step = FMath::Max(Step, 5.f);
		const int32 Cells = FMath::Min(FMath::FloorToInt32(Radius / Step), PaxFloorSearchMaxCells);
		Candidates.Reserve(1 + FMath::Square(2 * Cells + 1));
		if (FVector2D::DistSquared(Preferred2D, Origin2D) <= FMath::Square(Radius + KINDA_SMALL_NUMBER))
		{
			Candidates.Add({ Preferred2D, BaseCost(Preferred2D) });
		}
		for (int32 Along = -Cells; Along <= Cells; ++Along)
		{
			for (int32 Across = -Cells; Across <= Cells; ++Across)
			{
				const FVector2D Offset = AxisForward * (Along * Step) + AxisSide * (Across * Step);
				if (Offset.SizeSquared() <= FMath::Square(Radius + KINDA_SMALL_NUMBER))
				{
					Candidates.Add({ Origin2D + Offset, BaseCost(Origin2D + Offset) });
				}
			}
		}
		Candidates.StableSort([](const FPaxCandidate& A, const FPaxCandidate& B) { return A.Cost < B.Cost; });

		const UNavigationSystemV1* NavSys = Tuning->OffNavMeshPenaltyCm > 0.f
			? FNavigationSystem::GetCurrent<UNavigationSystemV1>(const_cast<UWorld*>(World)) : nullptr;

		// From the standing centre height down: above seat pans, so a pan, a seat back or a rack top under the spot is hit
		const float TopZ = Floor.bHas ? Floor.Z + HalfHeight : Origin.Z;
		// Free: ship floor under it, inside the ship, the slack capsule clear, and (bNeedPath) a straight line from Origin
		auto TestFreeSpot = [&](const FVector2D& Point, FVector& OutSpot, float& OutFloorZ) -> bool
		{
			if (!PaxFloorAt(World, Capsule, Point.X, Point.Y, TopZ, Floor, OutFloorZ))
			{
				return false;
			}
			const FVector Stand(Point.X, Point.Y, OutFloorZ + HalfHeight + PaxStandLiftCm);
			if (Ship && !Ship->ContainsPoint(Stand))
			{
				return false;
			}
			if (PaxSpotBlocked(World, Capsule, SlackShape, Stand, nullptr))
			{
				return false;
			}
			if (bNeedPath && PaxSpotWallBetween(World, Capsule, Origin, FVector(Point.X, Point.Y, Origin.Z), nullptr))
			{
				return false;
			}
			OutSpot = Stand;
			return true;
		};

		float BestTotal = TNumericLimits<float>::Max();
		bool bBestLevel = false;
		int32 Scored = 0;
		for (const FPaxCandidate& Candidate : Candidates)
		{
			// Sorted by base cost and penalties only add: nothing later can beat the best found
			if (Candidate.Cost >= BestTotal || Scored >= PaxMaxScoredSpots)
			{
				break;
			}
			float FloorZ = 0.f;
			FVector Stand = FVector::ZeroVector;
			if (!TestFreeSpot(Candidate.Point, Stand, FloorZ))
			{
				continue;
			}
			++Scored;
			float Penalty = 0.f;
			const bool bLevel = PaxFootprintLevel(World, Capsule, Candidate.Point, AxisForward, AxisSide, Shape.GetCapsuleRadius(), HalfHeight,
				FloorZ, Floor.MinNormalZ, Tuning->FootprintMaxRiseCm);
			if (!bLevel)
			{
				Penalty += Tuning->UnevenFootprintPenaltyCm;
			}
			const TOptional<bool> bOnNav = PaxOnNavMesh(NavSys, FVector(Candidate.Point.X, Candidate.Point.Y, FloorZ));
			if (bOnNav.IsSet() && !bOnNav.GetValue())
			{
				Penalty += Tuning->OffNavMeshPenaltyCm;
			}
			if (Candidate.Cost + Penalty < BestTotal)
			{
				BestTotal = Candidate.Cost + Penalty;
				OutStand = Stand;
				bBestLevel = bLevel;
			}
		}
		if (BestTotal == TNumericLimits<float>::Max())
		{
			return false;
		}

		// Pull the spot toward the ship's centre line: the nearest free spot in the narrow aisle is its edge, where a
		// landing capsule clips the seat edge. Full pull first, then shorter; never past the centre line; the pulled spot
		// must pass the same free test (and stay level if the original was).
		const float CentrePull = Ship ? Tuning->AisleCentrePullCm : 0.f;
		if (CentrePull > 0.f)
		{
			const FVector2D Best2D(OutStand.X, OutStand.Y);
			const float SignedOffAxis = FVector2D::DotProduct(Best2D - AxisPoint, AxisSide);
			const float Pull = FMath::Min(CentrePull, FMath::Abs(SignedOffAxis));
			if (Pull > 1.f)
			{
				for (const float Fraction : PaxCentrePullFractions)
				{
					const FVector2D Pulled = Best2D - AxisSide * (FMath::Sign(SignedOffAxis) * Pull * Fraction);
					float PulledFloorZ = 0.f;
					FVector PulledStand = FVector::ZeroVector;
					if (!TestFreeSpot(Pulled, PulledStand, PulledFloorZ))
					{
						continue;
					}
					if (bBestLevel && !PaxFootprintLevel(World, Capsule, Pulled, AxisForward, AxisSide, Shape.GetCapsuleRadius(), HalfHeight,
						PulledFloorZ, Floor.MinNormalZ, Tuning->FootprintMaxRiseCm))
					{
						continue;
					}
					OutStand = PulledStand;
					break;
				}
			}
		}
		if (bOutLevel)
		{
			*bOutLevel = bBestLevel;
		}
		return true;
	}

	/** What a standing or resting passenger is on: a sphere probe under the capsule plus the capsule's own height above
	 *  the known floor (the probe is narrower than the capsule: on the curved lower hull the capsule rests on its rim
	 *  about 20 cm up while the probe under its centre touches the floor). */
	struct FPaxSupport
	{
		bool bHit = false;
		bool bOnFloor = false;
		bool bCapsuleTooHigh = false;
		float BottomRise = 0.f;
		const UPrimitiveComponent* Component = nullptr;
	};

	FPaxSupport PaxCheckSupport(const UWorld* World, const ACharacter* Passenger, const UCapsuleComponent* Capsule, bool bHasFloorZ, float FloorZ)
	{
		const UPassengerPhysics* Tuning = GetDefault<UPassengerPhysics>();
		const FVector Location = Capsule->GetComponentLocation();
		const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		const float ProbeRadius = Capsule->GetScaledCapsuleRadius() * PaxProbeRadiusFraction;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PassengerLandingProbe), false, Passenger);
		FCollisionResponseParams ResponseParams;
		Capsule->InitSweepCollisionParams(Params, ResponseParams);
		FHitResult Hit;
		FPaxSupport Result;
		Result.bHit = World->SweepSingleByChannel(Hit, Location, Location - FVector(0.f, 0.f, HalfHeight - ProbeRadius + PaxProbeBelowCm),
			FQuat::Identity, Capsule->GetCollisionObjectType(), FCollisionShape::MakeSphere(ProbeRadius), Params, ResponseParams);
		Result.Component = Result.bHit ? Hit.GetComponent() : nullptr;
		Result.BottomRise = bHasFloorZ ? Location.Z - HalfHeight - FloorZ : 0.f;
		Result.bCapsuleTooHigh = bHasFloorZ && Result.BottomRise > Tuning->LandedMaxRiseCm;
		if (Result.bHit && !Hit.bStartPenetrating)
		{
			const bool bTooHigh = bHasFloorZ && Hit.ImpactPoint.Z > FloorZ + Tuning->FloorToleranceCm;
			Result.bOnFloor = !UPassengerPhysics::IsNotPassengerFloor(Result.Component) && !bTooHigh && !Result.bCapsuleTooHigh;
		}
		return Result;
	}

	/** Time (s) for a ballistic arc starting up at Up (cm/s) from FromZ to come down to ToZ, clamped. */
	float PaxFlightSeconds(float Up, float FromZ, float ToZ, float Gravity)
	{
		const float Drop = FromZ - ToZ;
		const float Discriminant = Up * Up + 2.f * Gravity * Drop;
		// Cannot come down that far (ToZ above the apex): aim at the apex time instead
		const float Seconds = Discriminant > 0.f ? (Up + FMath::Sqrt(Discriminant)) / Gravity : FMath::Max(Up, 0.f) / Gravity;
		return FMath::Clamp(Seconds, PaxMinFlightSeconds, PaxMaxFlightSeconds);
	}

	/** Upward speed (cm/s) so an arc from FromZ lands at ToZ after Seconds. */
	float PaxUpSpeedForFlight(float Seconds, float FromZ, float ToZ, float Gravity)
	{
		return (ToZ - FromZ + 0.5f * Gravity * Seconds * Seconds) / FMath::Max(Seconds, PaxMinFlightSeconds);
	}

	FString PaxDescribeComponent(const UPrimitiveComponent* Component)
	{
		return Component ? FString::Printf(TEXT("%s.%s"), *GetNameSafe(Component->GetOwner()), *Component->GetName()) : FString(TEXT("nothing"));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Floor rules

FName UPassengerPhysics::GetNotFloorTag()
{
	static const FName PaxNotFloorTag(TEXT("PaxNotFloor"));
	return PaxNotFloorTag;
}

bool UPassengerPhysics::IsNotPassengerFloor(const UPrimitiveComponent* Component)
{
	if (!Component)
	{
		return false;
	}
	if (Component->CanCharacterStepUpOn == ECB_No || Component->ComponentHasTag(GetNotFloorTag()) || Component->IsSimulatingPhysics())
	{
		return true;
	}
	const AActor* Owner = Component->GetOwner();
	return Owner && (Owner->IsA<APawn>() || Owner->IsA<APassengerSeat>() || Owner->ActorHasTag(GetNotFloorTag())
		|| Owner->FindComponentByClass<UGrabbableComponent>() != nullptr);
}

bool UPassengerPhysics::UsesPassengerFloorRules(const ACharacter* Character)
{
	return Character && Character->IsA<APassengerCharacter>();
}

// ---------------------------------------------------------------------------------------------------------------------
// Launch

void UPassengerPhysics::LaunchCharacter(ACharacter* Passenger, FVector Velocity, bool bKnockDown)
{
	using namespace PassengerPhysicsLocal;

	if (!Passenger || !Passenger->HasAuthority())
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Pax] LaunchCharacter on %s ignored: %s"), *GetNameSafe(Passenger),
			Passenger ? TEXT("not the server") : TEXT("no passenger"));
		return;
	}
	UWorld* World = Passenger->GetWorld();
	UCharacterMovementComponent* Movement = Passenger->GetCharacterMovement();
	UCapsuleComponent* Capsule = Passenger->GetCapsuleComponent();
	if (!World || !Movement || !Capsule)
	{
		return;
	}
	if (Velocity.ContainsNaN())
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Pax] LaunchCharacter on %s ignored: NaN velocity"), *GetNameSafe(Passenger));
		return;
	}
	const UPassengerPhysics* Tuning = GetDefault<UPassengerPhysics>();

	// ---- Off the seat (or carrier), upright, collision and movement on ----
	AActor* FormerParent = Passenger->GetAttachParentActor();
	const bool bWasAttached = FormerParent != nullptr;
	const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(Passenger);
	// "Inside the ship" is judged where the passenger was (the seat's spot when seated)
	const bool bStartedInShip = Ship && Ship->ContainsPoint(Capsule->GetComponentLocation());
	if (bWasAttached)
	{
		Passenger->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	FRotator Upright = Passenger->GetActorRotation();
	Upright.Pitch = 0.f;
	Upright.Roll = 0.f;

	if (!Capsule->IsQueryCollisionEnabled())
	{
		// Without query collision the flight sweeps through everything, hull included
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Pax] %s: capsule collision was off at launch; switched to QueryAndPhysics"), *GetNameSafe(Passenger));
		Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	if (!Movement->IsActive())
	{
		Movement->Activate(true);
	}
	if (!Movement->IsComponentTickEnabled())
	{
		Movement->SetComponentTickEnabled(true);
	}
	if (Movement->UpdatedComponent != Capsule)
	{
		Movement->SetUpdatedComponent(Capsule);
	}

	// ---- Is it stuck where it is (in or against the seat it was just in, another pawn)? ----
	const FVector Start = Capsule->GetComponentLocation();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	const float HalfHeight = Shape.GetCapsuleHalfHeight();
	const bool bNeedSpot = bWasAttached || PaxSpotBlocked(World, Capsule, Shape, Start, nullptr);

	// ---- The ship floor under it (seats, racks, bags skipped): what "landed on the floor" means ----
	FPaxFloorRef Floor;
	Floor.Tolerance = Tuning->FloorToleranceCm;
	Floor.MinNormalZ = Movement->GetWalkableFloorZ();
	if (bStartedInShip)
	{
		Floor.bHas = PaxFindShipFloorZ(World, Capsule, Start, HalfHeight + PaxFloorRefDepthCm, Floor.MinNormalZ, Floor.Z);
	}
	const float Gravity = FMath::Max(-Movement->GetGravityZ(), 1.f);

	// ---- Velocity: shape and cap ----
	FVector Target = bKnockDown ? Velocity : Movement->Velocity + Velocity;
	FVector Horizontal(Target.X, Target.Y, 0.f);
	const float MaxHorizontal = bKnockDown ? Tuning->KnockMaxHorizontalSpeedCmS : Tuning->StumbleMaxHorizontalSpeedCmS;
	const float MaxUp = bKnockDown ? Tuning->KnockMaxUpSpeedCmS : Tuning->StumbleMaxUpSpeedCmS;
	float Up = Target.Z;
	if (bNeedSpot && bKnockDown && Up < Tuning->SeatExitMinUpSpeedCmS)
	{
		Up = Tuning->SeatExitMinUpSpeedCmS;
	}
	const bool bClampedHorizontal = Horizontal.SizeSquared() > FMath::Square(MaxHorizontal);
	const bool bClampedVertical = Up > MaxUp || Up < -Tuning->MaxDownSpeedCmS;
	if (bClampedHorizontal || bClampedVertical)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s: launch %s clamped (horizontal max %.0f, up max %.0f, down max %.0f cm/s)"),
			*GetNameSafe(Passenger), *Target.ToCompactString(), MaxHorizontal, MaxUp, Tuning->MaxDownSpeedCmS);
	}
	Horizontal = Horizontal.GetClampedToMaxSize(MaxHorizontal);
	Up = FMath::Clamp(Up, -Tuning->MaxDownSpeedCmS, MaxUp);

	// ---- Aim: land on free floor (the aisle), never on a seat, rack or bag or behind a seat back ----
	bool bAimed = false;
	FVector AimStand = FVector::ZeroVector;
	if (bKnockDown && bStartedInShip && Floor.bHas && Tuning->bAimThrowsAtFreeFloor)
	{
		const float StandZ = Floor.Z + HalfHeight + PaxStandLiftCm;
		const float Seconds = PaxFlightSeconds(Up, Start.Z, StandZ, Gravity);
		const FVector Nominal(Start.X + Horizontal.X * Seconds, Start.Y + Horizontal.Y * Seconds, StandZ);
		if (PaxFindFreeFloorSpot(World, Capsule, Shape, Ship, Floor, Start, Nominal, Tuning->AimSearchRadiusCm, Tuning->FloorSearchStepCm,
			true, AimStand))
		{
			bAimed = true;
			const float Moved = FVector::Dist2D(AimStand, Nominal);
			if (Moved > PaxAimLogMinCm)
			{
				UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s: throw re-aimed at free floor %s (it would have landed at %s, %.0f cm away)"),
					*GetNameSafe(Passenger), *AimStand.ToCompactString(), *Nominal.ToCompactString(), Moved);
			}
			// Provisional: the start spot search prefers this direction; the speed is recomputed from the spot below
			Horizontal = FVector(AimStand.X - Start.X, AimStand.Y - Start.Y, 0.f) / Seconds;
		}
		else
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Pax] %s: no free floor within %.0f cm of %s; thrown unaimed (the landing watch slides it off)"),
				*GetNameSafe(Passenger), Tuning->AimSearchRadiusCm, *Start.ToCompactString());
		}
	}

	// ---- Start spot: clear of the seat, other pawns and walls, over the ship floor ----
	FVector Spot = Start;
	bool bFoundSpot = !bNeedSpot;
	bool bSpotOverFloor = true;
	if (!bFoundSpot)
	{
		FVector BaseDir = Horizontal.GetSafeNormal();
		if (BaseDir.IsNearlyZero())
		{
			BaseDir = Ship ? Ship->GetAftDirection() : Passenger->GetActorForwardVector().GetSafeNormal2D();
		}
		auto TrySpot = [&](const FVector& Candidate, bool bRequireFloor) -> bool
		{
			if (bStartedInShip && !Ship->ContainsPoint(Candidate))
			{
				return false;
			}
			// Over the ship floor, not over a seat pan, a rack or a bag (it would land on it)
			float CandidateFloorZ = 0.f;
			if (bRequireFloor && !PaxFloorAt(World, Capsule, Candidate.X, Candidate.Y, Candidate.Z, Floor, CandidateFloorZ))
			{
				return false;
			}
			if (PaxSpotWallBetween(World, Capsule, Start, Candidate, FormerParent) || PaxSpotBlocked(World, Capsule, Shape, Candidate, FormerParent))
			{
				return false;
			}
			Spot = Candidate;
			return true;
		};
		auto SearchSpot = [&](bool bRequireFloor) -> bool
		{
			// In place (lifted a little) first, then outward, preferring the launch direction and low spots
			for (float Lift : PaxSpotLiftsCm)
			{
				if (TrySpot(Start + FVector(0.f, 0.f, Lift), bRequireFloor))
				{
					return true;
				}
			}
			for (int32 DistanceIndex = 0; DistanceIndex < UE_ARRAY_COUNT(PaxSpotDistanceFractions); ++DistanceIndex)
			{
				const float Distance = Tuning->SeatExitMaxDistanceCm * PaxSpotDistanceFractions[DistanceIndex];
				for (int32 YawIndex = 0; YawIndex < UE_ARRAY_COUNT(PaxSpotYawsDeg); ++YawIndex)
				{
					const FVector Dir = BaseDir.RotateAngleAxis(PaxSpotYawsDeg[YawIndex], FVector::UpVector);
					for (float Lift : PaxSpotLiftsCm)
					{
						if (TrySpot(Start + Dir * Distance + FVector(0.f, 0.f, Lift), bRequireFloor))
						{
							return true;
						}
					}
				}
			}
			return false;
		};
		// Over the ship floor first (when the floor is known), else any clear spot
		bFoundSpot = Floor.bHas && SearchSpot(true);
		if (!bFoundSpot)
		{
			bSpotOverFloor = !Floor.bHas;
			bFoundSpot = SearchSpot(false);
		}
		if (bFoundSpot)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s: launch start moved %.0f cm clear of %s%s"), *GetNameSafe(Passenger),
				FVector::Dist(Start, Spot), bWasAttached ? *GetNameSafe(FormerParent) : TEXT("an overlap (seat or pawn)"),
				bSpotOverFloor ? TEXT("") : TEXT(" (no clear spot over the floor: the landing watch slides it off)"));
		}
		else
		{
			Spot = Start;
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Pax] %s: no clear spot within %.0f cm of %s; launched from where it is (movement depenetrates it)"),
				*GetNameSafe(Passenger), Tuning->SeatExitMaxDistanceCm, *Start.ToCompactString());
		}
	}
	Passenger->SetActorLocationAndRotation(Spot, Upright, false, nullptr, ETeleportType::TeleportPhysics);

	// ---- Aimed: the speed that lands it on AimStand from the spot it actually starts from ----
	if (bAimed)
	{
		float Seconds = PaxFlightSeconds(Up, Spot.Z, AimStand.Z, Gravity);
		const FVector ToAim(AimStand.X - Spot.X, AimStand.Y - Spot.Y, 0.f);
		FVector Aimed = ToAim / Seconds;
		if (Aimed.SizeSquared() > FMath::Square(MaxHorizontal))
		{
			// Too far for the speed cap in that flight time: fly longer (higher) instead of landing short on a seat
			Seconds = FMath::Min(ToAim.Size() / FMath::Max(MaxHorizontal, 1.f), PaxMaxFlightSeconds);
			const float NeededUp = PaxUpSpeedForFlight(Seconds, Spot.Z, AimStand.Z, Gravity);
			UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s: aimed throw needs %.0f cm/s across; flies higher instead (up %.0f -> %.0f, cap %.0f cm/s)"),
				*GetNameSafe(Passenger), Aimed.Size(), Up, NeededUp, MaxUp);
			Up = FMath::Clamp(NeededUp, Up, MaxUp);
			Seconds = PaxFlightSeconds(Up, Spot.Z, AimStand.Z, Gravity);
			Aimed = (ToAim / Seconds).GetClampedToMaxSize(MaxHorizontal);
		}
		Horizontal = Aimed;
	}
	const FVector Launch(Horizontal.X, Horizontal.Y, Up);

	// ---- Launch ----
	if (bKnockDown)
	{
		if (AAIController* AI = Cast<AAIController>(Passenger->GetController()))
		{
			AI->StopMovement();
		}
	}
	if (Movement->MovementMode == MOVE_None)
	{
		Movement->SetMovementMode(MOVE_Falling);
	}
	// Overrides: Launch is already the whole velocity we want (stumble: current + push, capped)
	Passenger->LaunchCharacter(Launch, true, true);

	UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s %s at %s cm/s%s%s"), *GetNameSafe(Passenger), bKnockDown ? TEXT("thrown") : TEXT("stumbles"),
		*Launch.ToCompactString(), bWasAttached ? *FString::Printf(TEXT(" (out of %s)"), *GetNameSafe(FormerParent)) : TEXT(""),
		bAimed ? *FString::Printf(TEXT(", aimed at %s"), *AimStand.ToCompactString()) : TEXT(""));

	// ---- Watch it land: slide it off anything that is not the floor ----
	if (bStartedInShip)
	{
		UPassengerLandingWatchComponent* Watch = Passenger->FindComponentByClass<UPassengerLandingWatchComponent>();
		if (!Watch)
		{
			Watch = NewObject<UPassengerLandingWatchComponent>(Passenger);
			Watch->RegisterComponent();
		}
		Watch->StartWatch(Floor.bHas, Floor.Z);
	}
}

FVector UPassengerPhysics::GetSuggestedReactionVelocity(EShipMotionImpulseKind Kind, const FVector& Direction, float Strength, bool bFromSeat)
{
	const UPassengerPhysics* Tuning = GetDefault<UPassengerPhysics>();
	const FVector Dir = FVector(Direction.X, Direction.Y, 0.f).GetSafeNormal();
	const float SafeStrength = FMath::Max(Strength, 0.f);

	if (Kind == EShipMotionImpulseKind::DockingBrake || Kind == EShipMotionImpulseKind::Sway || Kind == EShipMotionImpulseKind::NearMiss)
	{
		return Dir * (Tuning->StumbleSpeedCmS * FMath::Clamp(SafeStrength, 0.5f, 1.5f));
	}
	if (bFromSeat)
	{
		return Dir * (Tuning->SeatThrowBaseSpeedCmS + Tuning->SeatThrowSpeedPerStrengthCmS * SafeStrength)
			+ FVector::UpVector * Tuning->SeatThrowUpSpeedCmS;
	}
	return Dir * (Tuning->StandingKnockSlideSpeedCmS * FMath::Clamp(SafeStrength, 0.5f, 1.5f))
		+ FVector::UpVector * Tuning->StandingKnockUpSpeedCmS;
}

bool UPassengerPhysics::EnsureOnPassengerFloor(ACharacter* Passenger)
{
	using namespace PassengerPhysicsLocal;

	if (!Passenger || !Passenger->HasAuthority() || Passenger->GetAttachParentActor())
	{
		return false;
	}
	UWorld* World = Passenger->GetWorld();
	UCharacterMovementComponent* Movement = Passenger->GetCharacterMovement();
	UCapsuleComponent* Capsule = Passenger->GetCapsuleComponent();
	if (!World || !Movement || !Capsule || Movement->MovementMode == MOVE_None || !Capsule->IsQueryCollisionEnabled())
	{
		return false;
	}
	// A running watch (a launch's, or one started a moment ago) already owns this passenger: restarting it would reset
	// its hop count, and a hop's own Walking -> Falling change would call us again
	UPassengerLandingWatchComponent* Watch = Passenger->FindComponentByClass<UPassengerLandingWatchComponent>();
	if (Watch && Watch->IsWatching())
	{
		return false;
	}

	// The ship floor under it, seats, racks and bags skipped (what "on the floor" means here)
	FPaxFloorRef Floor;
	Floor.MinNormalZ = Movement->GetWalkableFloorZ();
	Floor.bHas = PaxFindShipFloorZ(World, Capsule, Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleHalfHeight() + PaxFloorRefDepthCm,
		Floor.MinNormalZ, Floor.Z);

	const FPaxSupport Support = PaxCheckSupport(World, Passenger, Capsule, Floor.bHas, Floor.Z);
	if (Support.bOnFloor)
	{
		return false;
	}

	if (!Watch)
	{
		Watch = NewObject<UPassengerLandingWatchComponent>(Passenger);
		Watch->RegisterComponent();
	}
	Watch->StartWatch(Floor.bHas, Floor.Z);
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s: free but on %s at %s (%s); landing watch started (slide-off to free floor)"),
		*GetNameSafe(Passenger), Support.bHit ? *PaxDescribeComponent(Support.Component) : TEXT("nothing"),
		*Capsule->GetComponentLocation().ToCompactString(),
		Floor.bHas ? *FString::Printf(TEXT("%.0f cm above the floor"), Support.BottomRise) : TEXT("no ship floor found under it"));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Landing watch

UPassengerLandingWatchComponent::UPassengerLandingWatchComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	PrimaryComponentTick.TickInterval = 0.05f;
	SetIsReplicatedByDefault(false);
}

void UPassengerLandingWatchComponent::StartWatch(bool bInHasFloorZ, float InFloorZ)
{
	bHasFloorZ = bInHasFloorZ;
	FloorZ = InFloorZ;
	WatchedSeconds = 0.0;
	StalledSeconds = 0.0;
	SlideOffHops = 0;
	LastLocation = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	SetComponentTickEnabled(true);
}

void UPassengerLandingWatchComponent::StopWatch()
{
	SetComponentTickEnabled(false);
}

void UPassengerLandingWatchComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	using namespace PassengerPhysicsLocal;

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Passenger = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!Passenger || !World || !Passenger->HasAuthority())
	{
		StopWatch();
		return;
	}
	UCharacterMovementComponent* Movement = Passenger->GetCharacterMovement();
	UCapsuleComponent* Capsule = Passenger->GetCapsuleComponent();
	// Seated, carried, removed or collision off again: not ours to move any more
	if (!Movement || !Capsule || Passenger->GetAttachParentActor() || Movement->MovementMode == MOVE_None || !Capsule->IsQueryCollisionEnabled())
	{
		StopWatch();
		return;
	}
	const UPassengerPhysics* Tuning = GetDefault<UPassengerPhysics>();

	WatchedSeconds += DeltaTime;
	const FVector Location = Capsule->GetComponentLocation();
	// Measured from position: velocity is not reliable while falling against a surface it cannot land on
	const float Speed = DeltaTime > UE_KINDA_SMALL_NUMBER ? FVector::Dist(Location, LastLocation) / DeltaTime : 0.f;
	LastLocation = Location;
	// The launch (or a hop) has not been applied by the movement component yet: it still stands where it started
	if (WatchedSeconds < PaxMinWatchSeconds || !Movement->PendingLaunchVelocity.IsZero())
	{
		return;
	}

	if (Movement->IsFalling())
	{
		StalledSeconds = Speed < Tuning->LandingStallSpeedCmS ? StalledSeconds + DeltaTime : 0.0;
		if (StalledSeconds < Tuning->LandingStallSeconds)
		{
			if (WatchedSeconds > Tuning->LandingWatchSeconds)
			{
				UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s: landing watch timed out while falling at %s"), *GetNameSafe(Passenger),
					*Location.ToCompactString());
				StopWatch();
			}
			return;
		}
	}
	else if (!Movement->IsMovingOnGround())
	{
		StopWatch();
		return;
	}

	// ---- On the ground, or stuck falling on top of something: what is under it? ----
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	// Judged by the capsule's own height too, not only the probe's contact (see PaxCheckSupport)
	const FPaxSupport SupportCheck = PaxCheckSupport(World, Passenger, Capsule, bHasFloorZ, FloorZ);
	const bool bHit = SupportCheck.bHit;
	const UPrimitiveComponent* Support = SupportCheck.Component;
	const float BottomRise = SupportCheck.BottomRise;
	const bool bCapsuleTooHigh = SupportCheck.bCapsuleTooHigh;
	if (SupportCheck.bOnFloor)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s landed on the floor at %s (%s, %.0f cm above the floor)"), *GetNameSafe(Passenger),
			*Location.ToCompactString(), *PaxDescribeComponent(Support), BottomRise);
		StopWatch();
		return;
	}

	// ---- Not the floor (seat, rack, bag, pawn, or wedged): off to the nearest free floor spot ----
	FPaxFloorRef Floor;
	Floor.bHas = bHasFloorZ;
	Floor.Z = FloorZ;
	Floor.Tolerance = Tuning->FloorToleranceCm;
	Floor.MinNormalZ = Movement->GetWalkableFloorZ();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(Passenger);
	if (Ship && !Ship->ContainsPoint(Location))
	{
		Ship = nullptr;
	}
	FString What = bHit ? PaxDescribeComponent(Support) : FString(TEXT("nothing (wedged)"));
	if (bCapsuleTooHigh)
	{
		What += FString::Printf(TEXT(" %.0f cm above the floor (max %.0f)"), BottomRise, Tuning->LandedMaxRiseCm);
	}
	// A spot reachable in a straight line first; if that one is not level (half on the hull, where it would stick again),
	// a level one it has to hop over a seat to reach. The teleport (last resort) always takes a level spot if there is one.
	FVector PathStand = FVector::ZeroVector;
	FVector AnyStand = FVector::ZeroVector;
	bool bPathLevel = false;
	bool bAnyLevel = false;
	const bool bFoundPath = PaxFindFreeFloorSpot(World, Capsule, Shape, Ship, Floor, Location, Location, Tuning->SlideOffSearchRadiusCm,
		Tuning->FloorSearchStepCm, true, PathStand, &bPathLevel);
	const bool bFoundAny = (!bFoundPath || !bPathLevel) && PaxFindFreeFloorSpot(World, Capsule, Shape, Ship, Floor, Location, Location,
		Tuning->SlideOffSearchRadiusCm, Tuning->FloorSearchStepCm, false, AnyStand, &bAnyLevel);
	const bool bFound = bFoundPath || bFoundAny;
	const bool bUsePath = bFoundPath && (bPathLevel || !bFoundAny || !bAnyLevel);
	const FVector Stand = bUsePath ? PathStand : AnyStand;
	if (!bFound)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Pax] %s: on %s at %s, not the floor, and no free floor within %.0f cm; left there"),
			*GetNameSafe(Passenger), *What, *Location.ToCompactString(), Tuning->SlideOffSearchRadiusCm);
		StopWatch();
		return;
	}

	if (SlideOffHops < Tuning->MaxSlideOffHops)
	{
		++SlideOffHops;
		const float Gravity = FMath::Max(-Movement->GetGravityZ(), 1.f);
		// No straight line to the spot (a seat in the way): a high arc over it (the knock-down up cap, about 60 cm)
		const float Up = bUsePath ? Tuning->SlideOffUpSpeedCmS : FMath::Max(Tuning->SlideOffUpSpeedCmS, Tuning->KnockMaxUpSpeedCmS);
		const float Seconds = PaxFlightSeconds(Up, Location.Z, Stand.Z, Gravity);
		const FVector Across = (FVector(Stand.X - Location.X, Stand.Y - Location.Y, 0.f) / Seconds).GetClampedToMaxSize(Tuning->SlideOffMaxSpeedCmS);
		Passenger->LaunchCharacter(FVector(Across.X, Across.Y, Up), true, true);
		StalledSeconds = 0.0;
		WatchedSeconds = FMath::Min(WatchedSeconds, FMath::Max(Tuning->LandingWatchSeconds - PaxHopGraceSeconds, 0.0));
		UE_LOG(LogCargoPhysics, Log, TEXT("[Pax] %s: landed on %s at %s, not the floor; slide-off hop %d toward free floor %s (%.0f cm%s%s)"),
			*GetNameSafe(Passenger), *What, *Location.ToCompactString(), SlideOffHops, *Stand.ToCompactString(), FVector::Dist2D(Location, Stand),
			bUsePath ? TEXT("") : TEXT(", high arc: no straight line"), (bUsePath ? bPathLevel : bAnyLevel) ? TEXT("") : TEXT(", footprint not level"));
		return;
	}

	// Last resort: the spot is verified clear with floor under it (level if any level spot was found)
	Passenger->SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);
	Movement->Velocity = FVector::ZeroVector;
	Movement->SetMovementMode(MOVE_Falling);
	UE_LOG(LogCargoPhysics, Warning, TEXT("[Pax] %s: still on %s after %d slide-off hops; teleported to free floor %s"),
		*GetNameSafe(Passenger), *What, SlideOffHops, *Stand.ToCompactString());
	StopWatch();
}
