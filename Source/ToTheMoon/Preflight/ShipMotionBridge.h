// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UObject;

/**
 *  The only place the pre-flight code touches physics-netcode's ship motion and secure switch
 *  (interface agreed in Docs/PreflightChecks_Plan.md, "Work split"):
 *   - ACargoCrate::SetSecured(bool) / IsSecured() (Source/ToTheMoon/Physics/CargoCrate.h): locks a strapped crate,
 *     a clamped cart or a plugged-in fuel nozzle where it stands. Other prop classes work too if they expose
 *     SetSecured(bool) / IsSecured() as UFUNCTIONs (called through reflection).
 *   - AShipInteriorVolume (Source/ToTheMoon/Physics/ShipInteriorVolume.h): launch shake, draft, kicks.
 *  Same pattern as TTMCargoCrateBridge: when a header or a function is not in the module yet (built in parallel),
 *  a logging fallback is compiled instead and the gameplay side still runs (straps, clamp and plug are tracked by
 *  the gameplay actors themselves; nothing is physically locked).
 *
 *  Server only unless marked "any side".
 */
namespace TTMShipMotionBridge
{
	// ---- Secure switch (straps, cart clamp, fuel nozzle) ----

	/** Server: locks the prop in place (true) or lets it go where it is (false). */
	void SetPropSecured(AActor* Prop, bool bSecured);

	/** Any side: is the prop locked? False in the fallback. */
	bool IsPropSecured(const AActor* Prop);

	/** Server: velocity change (cm/s) on the next tick (the nozzle popping out of the port): ACargoCrate::Kick (clamped,
	 *  logged, ignored while secured), else a raw velocity change on the root body. */
	void PopProp(AActor* Prop, const FVector& DeltaVelocityCmS);

	// ---- Ship motion (stage 3d hooks; MissionStart already calls ResetShipMotion) ----

	/** Server: stops shake, draft and kicks (mission restart). */
	void ResetShipMotion(const UObject* WorldContextObject);

	/**
	 *  Server: starts the launch shake tuned on the placed volume (GetLaunchShakeTuning). Intensity multiplies the tuned
	 *  intensity (1 = as tuned, 2 = gyro off); DurationSeconds <= 0 keeps the tuned length (gyro off: tuned + 4).
	 */
	void StartLaunchShake(const UObject* WorldContextObject, float Intensity, float DurationSeconds);

	/** Any side: the launch shake length tuned on the placed volume (s), or FallbackSeconds without one. */
	float GetLaunchShakeSeconds(const UObject* WorldContextObject, float FallbackSeconds);

	/** Server: one camera jolt on every screen (hose rip, door bang). 1 = a full-size launch jolt. Cosmetic. */
	void PlayCameraJolt(const UObject* WorldContextObject, float Strength);

	/** Server: stops the shake. */
	void StopShake(const UObject* WorldContextObject);

	/** Server: starts a draft out of the doorway (bBurst = the strong 3 s burst). */
	void StartDraft(const UObject* WorldContextObject, const FVector& DoorwayCentre, const FVector& OutwardDir, bool bBurst);

	/** Server: stops the draft. */
	void StopDraft(const UObject* WorldContextObject);

	/** Server: adds a velocity change (cm/s) to a prop inside the ship (ignores secured). */
	void KickProp(const UObject* WorldContextObject, AActor* Prop, const FVector& DeltaVelocityCmS);

	/** Any side: is the point inside the ship's interior volume? bOutKnown = false if there is no volume to ask. */
	bool IsPointInShip(const UObject* WorldContextObject, const FVector& WorldPoint, bool& bOutKnown);

	/** Any side: the ship's aft direction (unit), or zero if there is no volume. */
	FVector GetShipAftDirection(const UObject* WorldContextObject);

	// ---- For logs ----

	/** True if AShipInteriorVolume's header is in the module. */
	bool HasShipInteriorVolumeClass();

	/** True if ACargoCrate has SetSecured(bool) and IsSecured(). */
	bool HasCrateSecureSwitch();
}
