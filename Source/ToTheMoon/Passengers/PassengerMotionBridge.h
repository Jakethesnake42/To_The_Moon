// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class ACharacter;
class UObject;

/**
 *  The only place the passenger code touches physics-netcode's stage 7c APIs (Docs/PassengerRuns_Plan.md, "Work split").
 *  Same pattern as Preflight/ShipMotionBridge and Arrival/ArrivalMotionBridge: each call is checked with a
 *  requires-expression inside a template, so an API that is not in the module yet (or has another signature) compiles to
 *  a logging fallback and the gameplay side still runs.
 *
 *  Expected APIs (physics-netcode, agreed names):
 *   - Physics/PassengerPhysicsTypes.h: enum ETTMPassengerCarryMode : uint8 { None, Leading, Carrying } and
 *     enum EShipMotionImpulseKind : uint8 { LaunchJolt, DockingBrake, DockingClunk, Kick }
 *   - UToTheMoonCharacterMovementComponent::SetPassengerCarryMode(ETTMPassengerCarryMode)   server: crew speed x0.85
 *     leading, x0.5 and no jump carrying, in the predicted move
 *   - AShipInteriorVolume::OnShipMotionImpulse, a native multicast delegate (EShipMotionImpulseKind Kind,
 *     FVector Direction, float Strength), server only
 *   - static UPassengerPhysics::LaunchCharacter(ACharacter* Passenger, FVector Velocity, bool bKnockDown)   server
 *     (Physics/PassengerPhysics.h): throw a passenger capsule out of a seat or knock it down
 *
 *  Fallbacks: no carry speed change (logged once); no motion event (the passenger manifest synthesizes jolts, brake and
 *  clunk from the launch and arrival timelines); ACharacter::LaunchCharacter for the throw. Server only.
 */
namespace TTMPassengerMotionBridge
{
	/** Mirrors ETTMPassengerCarryMode (same values), so callers compile without physics-netcode's header. */
	enum class EPaxCarryMode : uint8
	{
		None,
		Leading,
		Carrying
	};

	/** Mirrors EShipMotionImpulseKind (same values). */
	enum class EPaxImpulseKind : uint8
	{
		LaunchJolt,
		DockingBrake,
		DockingClunk,
		Kick,
		/** F2 felt motion (hard bank or throttle): standing passengers stumble downhill, seated ones hold on. */
		Sway,
		/** F4 asteroid hit: like Kick (seated thrown, standing may fall). */
		RockHit,
		/** F4 near miss: standing passengers stumble, seated ones hold on. */
		NearMiss
	};

	/** Server: the crew member's movement mode while leading or carrying a passenger. False = fallback (no effect). */
	bool SetCrewCarryMode(ACharacter* Crew, EPaxCarryMode Mode);

	/**
	 *  Server: calls Callback(Kind, Direction, Strength) for every ship motion impulse of the level's AShipInteriorVolume
	 *  for as long as Listener lives. False if there is no volume or no such event yet (the caller synthesizes events).
	 */
	bool BindShipMotionImpulse(const UObject* WorldContextObject, UObject* Listener, TFunction<void(EPaxImpulseKind, const FVector&, float)> Callback);

	/** Server: launches the passenger capsule (thrown from the seat, knocked down). False = fallback (LaunchCharacter). */
	bool LaunchPassenger(ACharacter* Passenger, const FVector& Velocity, bool bKnockDown);

	/**
	 *  Server: physics-netcode's suggested launch velocity for a reaction (UPassengerPhysics::GetSuggestedReactionVelocity),
	 *  or FallbackVelocity when that is not in the module. bFromSeat = thrown out of a seat rather than standing.
	 */
	FVector SuggestReactionVelocity(EPaxImpulseKind Kind, const FVector& Direction, float Strength, bool bFromSeat, const FVector& FallbackVelocity);

	// ---- For logs ----

	bool HasCarryMode();
	bool HasShipMotionImpulse();
	bool HasPassengerLaunch();
	const TCHAR* ImpulseKindName(EPaxImpulseKind Kind);
}
