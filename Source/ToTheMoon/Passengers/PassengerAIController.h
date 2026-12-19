// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "PassengerAIController.generated.h"

/**
 *  Server-only controller of a passenger (AI controllers never exist on clients). It only walks: the passenger's own
 *  server logic (APassengerCharacter) decides where to, and calls WalkTo / StopWalking. NavMesh pathing when the level
 *  has a NavMeshBoundsVolume; a straight walk otherwise (logged once), so a level without navigation still plays.
 */
UCLASS()
class APassengerAIController : public AAIController
{
	GENERATED_BODY()

public:

	APassengerAIController();

	/** Server: walk to a point (NavMesh path, else straight). Returns false if it could not start at all.
	 *  bStopOnOverlap (default): it stops once its capsule overlaps the accept radius (about a capsule radius short);
	 *  false: its centre must come within AcceptanceRadiusCm (exact waypoints, e.g. the inner door line-up). */
	bool WalkTo(const FVector& Goal, float AcceptanceRadiusCm, bool bStopOnOverlap = true);

	/** Server: a short straight walk, no NavMesh (stepping aside into a seat row gap, off a bag). */
	bool StepTo(const FVector& Goal, float AcceptanceRadiusCm, bool bStopOnOverlap = true);

	/** Server: walk after an actor (leading by the hand), stopping AcceptanceRadiusCm short. */
	bool FollowActor(AActor* Goal, float AcceptanceRadiusCm);

	/** Server: stop where they are. */
	void StopWalking();

	/** Server: walking somewhere right now. */
	bool IsWalking() const;

private:

	/** The world has a NavMesh (any). */
	bool HasNavigationData() const;

	/** The level has no navigation data at all: straight walks from now on. One failed path request does not set it. */
	bool bNoNavigation = false;
};
