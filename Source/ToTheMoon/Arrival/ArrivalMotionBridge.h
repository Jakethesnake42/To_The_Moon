// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class AActor;
class UObject;

/**
 *  The only place the stage 4 gameplay code touches physics-netcode's new docking motion and crate impact APIs
 *  (Docs/ArrivalUnload_Plan.md, "Work split"). Same pattern as Preflight/ShipMotionBridge: each call is checked with a
 *  requires-expression, so an API that is not in the module yet (or has another signature) compiles to a logging
 *  fallback and the gameplay side still runs.
 *
 *  Expected APIs (physics-netcode, Source/ToTheMoon/Physics/):
 *   - AShipInteriorVolume::StartDockingBrake(const FShipShakeParams&)   server: push loose bodies toward the nose
 *     (optional: FShipShakeParams GetDockingBrakeTuning() const, the brake tuned on the placed volume;
 *      optional: void StopDockingBrake(); else StopShake() stops it)
 *   - AShipInteriorVolume::KickAllLoose(const FVector& DeltaVelocityCmS, float RandomSpreadCmS)   server: clamp clunk
 *   - ACargoCrate::OnHardImpact, a native multicast delegate (ACargoCrate*, float ImpactSpeedCmS), server only
 *
 *  Server only unless marked "any side".
 */
namespace TTMArrivalMotionBridge
{
	/**
	 *  Server: starts the nose-ward docking brake for DurationSeconds. Uses the volume's own docking brake tuning if it
	 *  has one, else its launch shake tuning with the push set to FallbackAccelG. Returns false in the fallback.
	 */
	bool StartDockingBrake(const UObject* WorldContextObject, float DurationSeconds, float FallbackAccelG);

	/** Server: stops the docking brake (StopDockingBrake, else StopShake). */
	void StopDockingBrake(const UObject* WorldContextObject);

	/**
	 *  Server: one velocity change on every loose body in the ship (the clamp clunk). Secured bodies are skipped, held
	 *  bodies get the volume's held scale. Fallback without KickAllLoose: AShipInteriorVolume::GatherLooseBodies +
	 *  KickActor per body (no held scale). Returns the number of bodies kicked in the fallback, -1 for the real API.
	 */
	int32 KickAllLoose(const UObject* WorldContextObject, const FVector& DeltaVelocityCmS, float RandomSpreadCmS);

	/**
	 *  Server: calls Callback(ImpactSpeedCmS) for every hard impact the crate reports (ACargoCrate::OnHardImpact), for as
	 *  long as Listener lives. False if the crate class has no such event yet (fallback: no dents from physics; the
	 *  CrateDamage debug command still works).
	 */
	bool BindCrateHardImpact(AActor* Crate, UObject* Listener, TFunction<void(float)> Callback);

	// ---- For logs ----

	bool HasDockingBrake();
	bool HasKickAllLoose();
	bool HasCrateHardImpactEvent();
}
