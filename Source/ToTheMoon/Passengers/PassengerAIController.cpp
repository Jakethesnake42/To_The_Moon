// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerAIController.h"
#include "Passengers/PassengerTypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "AI/NavigationSystemBase.h"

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

bool APassengerAIController::WalkTo(const FVector& Goal, float AcceptanceRadiusCm)
{
	if (!GetPawn())
	{
		return false;
	}

	if (!bNoNavigation)
	{
		const EPathFollowingRequestResult::Type Result = MoveToLocation(Goal, AcceptanceRadiusCm, /*bStopOnOverlap*/ true,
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
			// A NavMesh exists but this one request failed (start or goal off the mesh, e.g. standing on a bag): a straight
			// walk for this request only; the next one tries the NavMesh again
			UE_LOG(LogPassengers, Verbose, TEXT("%s: no navigation path to %s; walking straight this once."), *GetNameSafe(GetPawn()), *Goal.ToCompactString());
		}
	}

	return StepTo(Goal, AcceptanceRadiusCm);
}

bool APassengerAIController::StepTo(const FVector& Goal, float AcceptanceRadiusCm)
{
	if (!GetPawn())
	{
		return false;
	}
	return MoveToLocation(Goal, AcceptanceRadiusCm, /*bStopOnOverlap*/ true, /*bUsePathfinding*/ false, /*bProject*/ false, /*bCanStrafe*/ false, nullptr, true)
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
