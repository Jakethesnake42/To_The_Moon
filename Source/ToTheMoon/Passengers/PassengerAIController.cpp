// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerAIController.h"
#include "Passengers/PassengerTypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "AI/NavigationSystemBase.h"
#include "Preflight/ShipMotionBridge.h"

namespace TTMPaxAILocal
{
	/** A goal off the NavMesh is reached with a straight step only from this close (2D, cm) and this level (cm). */
	constexpr float PaxAIStraightMaxCm = 250.0f;
	constexpr float PaxAIStraightMaxDzCm = 100.0f;

	/** Half extents of the box an off-mesh goal (or start) is snapped to the NavMesh within (cm). */
	const FVector PaxAIProjectExtent(300.0f, 300.0f, 200.0f);

	/** Standing this close (2D, cm, plus the walk's acceptance radius) to the snapped goal: the NavMesh path has ended
	 *  as near as it gets (a walk stops its acceptance radius plus the capsule radius short). */
	constexpr float PaxAIOnPathEndCm = 75.0f;

	/** WalkTo when the NavMesh request failed (the goal or the start off the mesh). */
	bool PaxWalkToOffMesh(APassengerAIController* AI, const FVector& Goal, float AcceptanceRadiusCm)
	{
		APawn* MyPawn = AI ? AI->GetPawn() : nullptr;
		UNavigationSystemV1* NavSys = AI ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(AI->GetWorld()) : nullptr;
		if (!MyPawn || !NavSys)
		{
			return false;
		}
		const FVector From = MyPawn->GetActorLocation();

		FNavLocation GoalOnMesh;
		const bool bGoalOnMesh = NavSys->ProjectPointToNavigation(Goal, GoalOnMesh, PaxAIProjectExtent);

		// 1. The final bit straight: close and level, and inside the ship or already at the end of the NavMesh path
		//    (a stand point a little off the NavMesh; before the cabin refit row 3's ended in the cockpit doorway)
		bool bKnown = false;
		const bool bInShip = TTMShipMotionBridge::IsPointInShip(AI, From, bKnown) && bKnown;
		const bool bAtPathEnd = bGoalOnMesh && FVector::Dist2D(From, GoalOnMesh.Location) <= PaxAIOnPathEndCm + AcceptanceRadiusCm;
		const bool bClose = FVector::Dist2D(From, Goal) <= PaxAIStraightMaxCm && FMath::Abs(Goal.Z - From.Z) <= PaxAIStraightMaxDzCm;
		if (bClose && (bInShip || bAtPathEnd))
		{
			UE_LOG(LogPassengers, Verbose, TEXT("%s: %s is off the NavMesh; the last %.0f cm straight."), *GetNameSafe(MyPawn),
				*Goal.ToCompactString(), FVector::Dist2D(From, Goal));
			return AI->StepTo(Goal, AcceptanceRadiusCm);
		}

		// 2. Path to the nearest navigable point to the goal; the next WalkTo (once that walk ends) does the final bit
		if (bGoalOnMesh && !bAtPathEnd)
		{
			const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(GoalOnMesh.Location, AcceptanceRadiusCm, /*bStopOnOverlap*/ true,
				/*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ false, /*bCanStrafe*/ false, nullptr, /*bAllowPartialPath*/ true);
			if (Result != EPathFollowingRequestResult::Failed)
			{
				UE_LOG(LogPassengers, Verbose, TEXT("%s: %s is off the NavMesh; walking to the nearest point on it, %s."), *GetNameSafe(MyPawn),
					*Goal.ToCompactString(), *GoalOnMesh.Location.ToCompactString());
				return true;
			}
		}

		// 3. The start is off the mesh (on a bag, in a corner): a short step back onto it; the next re-path goes on from there
		FNavLocation FromOnMesh;
		if (NavSys->ProjectPointToNavigation(From, FromOnMesh, PaxAIProjectExtent)
			&& FVector::Dist2D(From, FromOnMesh.Location) > PaxAIOnPathEndCm * 0.25f
			&& FVector::Dist2D(From, FromOnMesh.Location) <= PaxAIStraightMaxCm)
		{
			UE_LOG(LogPassengers, Verbose, TEXT("%s: off the NavMesh; stepping back onto it at %s."), *GetNameSafe(MyPawn),
				*FromOnMesh.Location.ToCompactString());
			return AI->StepTo(FVector(FromOnMesh.Location.X, FromOnMesh.Location.Y, From.Z), AcceptanceRadiusCm);
		}

		// Nothing sensible: stand; the caller (and the stuck rule) try again later
		UE_LOG(LogPassengers, Verbose, TEXT("%s: no way to %s from here; waiting."), *GetNameSafe(MyPawn), *Goal.ToCompactString());
		return false;
	}
}

APassengerAIController::APassengerAIController()
{
	bWantsPlayerState = false;
	bAttachToPawn = true;
}

bool APassengerAIController::HasNavigationData() const
{
	// GetDefaultNavDataInstance is not const; DontCreate never changes anything
	UNavigationSystemV1* NavSys = const_cast<UNavigationSystemV1*>(FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()));
	return NavSys && NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) != nullptr;
}

bool APassengerAIController::WalkTo(const FVector& Goal, float AcceptanceRadiusCm, bool bStopOnOverlap)
{
	if (!GetPawn())
	{
		return false;
	}

	if (!bNoNavigation)
	{
		const EPathFollowingRequestResult::Type Result = MoveToLocation(Goal, AcceptanceRadiusCm, bStopOnOverlap,
			/*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ true, /*bCanStrafe*/ false, nullptr, /*bAllowPartialPath*/ true);
		if (Result != EPathFollowingRequestResult::Failed)
		{
			return true;
		}

		if (!HasNavigationData())
		{
			// No NavMesh at all: walk straight from now on, so the run still plays without navigation
			bNoNavigation = true;
			UE_LOG(LogPassengers, Warning, TEXT("%s: the level has no navigation data; passengers walk in straight lines (add a NavMeshBoundsVolume over the gate and the cabin)."),
				*GetNameSafe(GetPawn()));
		}
		else
		{
			// A NavMesh exists but this request failed (the goal or the start off the mesh). Never a long straight walk
			// from anywhere: that walks into a corner or behind a rack and stays there (stage 13 playtest).
			return TTMPaxAILocal::PaxWalkToOffMesh(this, Goal, AcceptanceRadiusCm);
		}
	}

	return StepTo(Goal, AcceptanceRadiusCm, bStopOnOverlap);
}

bool APassengerAIController::StepTo(const FVector& Goal, float AcceptanceRadiusCm, bool bStopOnOverlap)
{
	if (!GetPawn())
	{
		return false;
	}
	return MoveToLocation(Goal, AcceptanceRadiusCm, bStopOnOverlap, /*bUsePathfinding*/ false, /*bProject*/ false, /*bCanStrafe*/ false, nullptr, true)
		!= EPathFollowingRequestResult::Failed;
}

bool APassengerAIController::FollowActor(AActor* Goal, float AcceptanceRadiusCm)
{
	if (!GetPawn() || !Goal)
	{
		return false;
	}

	if (!bNoNavigation && MoveToActor(Goal, AcceptanceRadiusCm, true, /*bUsePathfinding*/ true, false, nullptr, true) != EPathFollowingRequestResult::Failed)
	{
		return true;
	}
	return MoveToActor(Goal, AcceptanceRadiusCm, true, /*bUsePathfinding*/ false, false, nullptr, true) != EPathFollowingRequestResult::Failed;
}

void APassengerAIController::StopWalking()
{
	StopMovement();
}

bool APassengerAIController::IsWalking() const
{
	return GetMoveStatus() == EPathFollowingStatus::Moving;
}
