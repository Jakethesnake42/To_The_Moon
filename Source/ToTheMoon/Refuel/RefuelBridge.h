// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class UObject;
class USceneComponent;

/**
 *  The only place the refuel code touches physics-netcode's stage 5b APIs (Docs/RefuelPayout_Plan.md, "Work split"):
 *   - UHoseTetherComponent (Physics/HoseTetherComponent.h): the hose as a max-length tether from the pump's reel.
 *   - ACargoCrate (Physics/CargoCrate.h): SetGrabReleasesLock, SetSecuredGrabRefusal, OnGrabbedFromSecured, SecureAt,
 *     TakeOutOfHands (plus the older IsHeld / SetSecured / IsSecured / Kick through the other bridges).
 *   - UGrabbableComponent (Physics/GrabbableComponent.h): SetAimAlongView (the nozzle points where you look).
 *  Pattern of Preflight/ShipMotionBridge: __has_include + requires-expressions, so a missing or renamed API compiles to
 *  a logged fallback (no tether: the hose is just not drawn; no grab-releases-lock: the nozzle is unlocked while the
 *  refuel is open; SecureAt = reset + lock). DescribeApis says which path is live.
 *
 *  Server only unless marked "any side".
 */
namespace TTMRefuelBridge
{
	/** Constructor only: creates the hose tether component under Parent (null without the tether class). */
	USceneComponent* CreateHoseTether(AActor* Owner, USceneComponent* Parent);

	/** Server (replicates): the prop on the hose (null = none). */
	void SetHoseTetheredActor(USceneComponent* Tether, AActor* Prop);

	/** Server (replicates): the hose's length (cm), at rest only (UHoseTetherComponent::SetHoseLengthAtRest: a shorter hose
	 *  waits while the nozzle is held or beyond it). False when not applied or without a tether. R3: the Long-Reach hose at
	 *  refuel open; never during flow. */
	bool SetHoseLengthCm(USceneComponent* Tether, float LengthCm);

	/** Any side: hose length and current distance (cm); 0 without a tether. */
	float GetHoseLengthCm(const USceneComponent* Tether);
	float GetHoseDistanceCm(const USceneComponent* Tether);

	/** Any side: the hose is nearly straight. */
	bool IsHoseTaut(const USceneComponent* Tether);

	/** Server: while secured, does a grab unlock it into the grabber's hands (true), or refuse with Refusal (false)? */
	void SetGrabReleasesLock(AActor* Prop, bool bGrabReleasesLock, const FString& Refusal);

	/** True if grab-releases-lock is in this build (else the refuel unlocks the holstered nozzle while open). */
	bool HasGrabReleasesLock();

	/** Server: calls Callback(Grabber) when a player grabs Prop out of its lock (bound weakly to Listener). */
	void BindGrabbedFromSecured(AActor* Prop, UObject* Listener, TFunction<void(APawn* Grabber)> Callback);

	/** Server: out of everyone's hands, teleported to Transform and locked there (seat in the port or the holster). */
	void SecureAt(AActor* Prop, const FTransform& Transform);

	/** Server: everyone holding it lets go. */
	void TakeOutOfHands(AActor* Prop);

	/** Server (replicates): the held prop turns its LocalAxis along the holder's view (the spout). */
	void SetAimAlongView(AActor* Prop, bool bEnable, const FVector& LocalAxis, const FVector& LocalUp);

	/** "tether: physics-netcode API | grab lock: ... | aim: ..." for logs and RefuelStatus. */
	FString DescribeApis();
}
