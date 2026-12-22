// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EVA/EvaPhysicsTypes.h"

class UToTheMoonCharacterMovementComponent;
class ACharacter;
struct FTTMEvaTetherPath;

/**
 *  The EVA movement simulation (F6a, Docs/EVA_Plan.md "Moving outside"), run inside UToTheMoonCharacterMovementComponent's
 *  move (a friend of it), so it is predicted, replayed and checked exactly like walking:
 *  - UpdateState (UpdateCharacterStateBeforeMovement): the puff budget and regrab clocks, then the mode changes: through
 *    the open outer hatch into EVA_Float, back into the airlock room to falling, Grab near a rail to EVA_Rail, let go,
 *    Jump = push off (rail) or a puff (float), the tether pulling an unbraced spacewalker off a rail.
 *  - Phys (PhysCustom): EVA_Rail (hand over hand along the rail, lean, brace, junctions, the snap onto the rail) and
 *    EVA_Float (felt push as acceleration, self-reel, the speed cap, soft hull bounce, the tether's length limit with a
 *    30% yo-yo bounce).
 *  Everything reads only the move's values (EvaMove*: inputs, felt push, tether limit, view), the capsule's position and
 *  the level (rails, hatch, static hull), so the owner and the server compute the same move.
 */
struct FEvaMovementSim
{
	/** Walk speed factor of the move (x0.8 while the move says suited). */
	static float GetWalkSpeedMultiplier(const UToTheMoonCharacterMovementComponent& Move);

	/** The EVA mode now (None when inside). */
	static ETTMEvaMoveMode GetMode(const UToTheMoonCharacterMovementComponent& Move);

	static void UpdateState(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds);
	static void Phys(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds, int32 Iterations);

	/** HandlePendingLaunch in an EVA mode: thrown off into EVA_Float. False = not ours (the engine's launch). */
	static bool HandleLaunch(UToTheMoonCharacterMovementComponent& Move);

	/** The move data's EVA part (see FToTheMoonCharacterNetworkMoveData). */
	static void SerializeMoveData(FArchive& Ar, uint8& Flags, int16& FeltX, int16& FeltY, uint16& LimitCm, uint8& RailIndex,
		uint8& JetFlags, uint8& KickId);

	/** F6e (EVA/EvaJets.cpp): the move's jets are live (floating, suited, clipped, not the arrival reel-in, not held by a
	 *  rescuer or the ring, gas in the tank). Owner and server, from the move's values. */
	static bool AreJetsLiveForMove(const UToTheMoonCharacterMovementComponent& Move);

	/** The closest rail within Grab reach of a capsule at Centre, in line of sight (static geometry only). With
	 *  bOnlyOutsideHatch, only rail points past the airlock's hatch plane count (reaching out of the open hatch). */
	static bool FindRailInReach(const UToTheMoonCharacterMovementComponent& Move, const FVector& Centre, bool bOnlyOutsideHatch,
		uint8& OutRailIndex);

	/** Ship layout pass: the rear door's in-space pawn wall lets this character through while it is suited and the airlock
	 *  has the door open (the EVA exit), or while it is outside (the way back in, suited or not). Stage 11: also while the
	 *  people pull carries it (bPulled: the burst), and a suited, clipped crew member whenever the rear door is open in
	 *  flight (blown or popped). Everyone else stays blocked. Run by the move (owner and server, the move's flags) and by
	 *  the tether component for simulated proxies. Any side. */
	static void SyncDoorPawnWall(ACharacter* Character, bool bSuited, bool bOutside, bool bClipped = false, bool bPulled = false);

	/** Stage 11, any side: the door funnel (FEvaPhysicsTuning DoorFunnel*). Someone at Centre floating in toward the open
	 *  rear door has InOutVelocity's sideways part steered onto the door's axis, and the inward part slowed while still
	 *  off-centre near the frame. Used by the float move (crew, predicted) and the outside passengers (server).
	 *  bWholeStep: the velocity is worked out afresh each tick (the passengers' leash), so the steering applies in full
	 *  instead of blending in over DoorFunnelSteerPerSecond. */
	static void ApplyDoorFunnel(const UObject* WorldContextObject, const FVector& Centre, FVector& InOutVelocity, float DeltaSeconds,
		bool bWholeStep = false);

	static void EnterFloat(UToTheMoonCharacterMovementComponent& Move, const FVector& NewVelocity, bool bBlockRegrab, const TCHAR* Why);
	static void EnterRail(UToTheMoonCharacterMovementComponent& Move, uint8 RailIndex, const TCHAR* Why);
	static void ExitToFalling(UToTheMoonCharacterMovementComponent& Move, const TCHAR* Why);

	/** The tether path for this move (clipped in the move, a D-ring known). */
	static bool GetTetherPathForMove(const UToTheMoonCharacterMovementComponent& Move, FTTMEvaTetherPath& OutPath);

	/** The capsule's extent from its centre along a unit direction (upright capsule). */
	static float CapsuleExtentAlong(const UToTheMoonCharacterMovementComponent& Move, const FVector& Direction);

private:
	static void PhysRail(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds);
	static void PhysFloat(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds);

	/** Sweeps the capsule by Delta; on a hit, a soft bounce off the surface and a slide along it. */
	static void MoveWithBounce(UToTheMoonCharacterMovementComponent& Move, const FVector& Delta, float DeltaSeconds, float Bounce);

	/** Floating: back inside the tether's limit (the yo-yo). */
	static void ApplyTetherLimit(UToTheMoonCharacterMovementComponent& Move);

	/** F6c tow (EVA/EvaTow.cpp), floating and held: the velocity turns toward the rescuer's (the hand's grip) and stops
	 *  closing in nearer than TowMinDistanceCm. Rescuer = this machine's copy. */
	static void ApplyTowDrag(UToTheMoonCharacterMovementComponent& Move, const AActor& Rescuer, FVector& InOutVelocity, float DeltaSeconds);

	/** F6c tow, after the move: back within TowLeashCm of the rescuer (taken in at most TowCatchUpSpeedCmS faster than
	 *  the rescuer moves), and no speed away from them along the hand-hold. */
	static void ApplyTowLeash(UToTheMoonCharacterMovementComponent& Move, const AActor& Rescuer, float DeltaSeconds);

	/** F6e (EVA/EvaJets.cpp), floating: thrust with its spool, the station hold (brake, anchor, spring), the sputter and the
	 *  tank's burn, added to InOutVelocity (after the felt push, before the speed cap). bReeling: self-reel owns the drift
	 *  (no thrust, no hold, no gas). Off (cut-out, empty, ...): spool and anchor reset. */
	static void ApplyJets(UToTheMoonCharacterMovementComponent& Move, FVector& InOutVelocity, float DeltaSeconds, bool bReeling);

	/** F6e: the move's tool-recoil kick (EvaMoveKickId), added at the start of a float move. */
	static void ApplyMoveKick(UToTheMoonCharacterMovementComponent& Move);

	/** F6c drift cap (EVA/EvaTow.cpp), unclipped floaters: far from the hull, the speed away from it dies out. */
	static void ApplyDriftCap(const UToTheMoonCharacterMovementComponent& Move, FVector& InOutVelocity, float DeltaSeconds);

	/** A mode-change log line (not during client replays). */
	static void LogTransition(const UToTheMoonCharacterMovementComponent& Move, const TCHAR* What, const TCHAR* Why);
};
