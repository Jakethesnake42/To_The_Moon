// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"

class ACharacter;
class APawn;

/**
 *  Stage 17 V2 (Docs/Vitals_Plan.md "V2.6 The limp body", "V2.9 Build split"): physics-netcode's limp body, woozy factor
 *  and crew carry, for gameplay-coder's vitals state machine. Plain calls, null-safe (a pawn without our movement
 *  component reads as not limp, not carried). Implemented in Physics/CrewBody.cpp on UToTheMoonCharacterMovementComponent.
 *
 *  The pawn is the player's own character: everything here works with no controller (V3 unpossesses the dead).
 *  Server = call on the server only (ignored elsewhere, false). Any = every machine, from replicated state.
 */
namespace TTMCrewBody
{
	/** What the body is doing (replicated to everyone). Add new values at the end. */
	enum class EBodyState : uint8
	{
		/** Normal control. */
		Normal,
		/** Blacked out or dead: no input on any machine, capsule shrunk to crouch height (inside), the mesh drawn as a
		 *  cosmetic ragdoll on every machine, a loose body for the felt push, shakes and people pull. Outside: EVA_Float
		 *  with zero input (drift brake, tether limit, crank, reel-in, tow, ring as built). */
		Limp,
		/** V2.3 Waking: still no input, but the capsule stands back up and the ragdoll blends back to the animation. */
		Waking
	};

	/** How a crew carry ended (EndCrewCarry, and OnCrewCarryEnded). Add new values at the end. */
	enum class ECarryEnd : uint8
	{
		/** Set down in front of the carrier (Throw tap, the body woke, a blackout side effect of the carrier). */
		SetDown,
		/** Tossed: half the passenger throw along TossDirection (Throw held). */
		Toss,
		/** Dropped where it is (a carrier or body that left the game, MissionStart). No placement search. */
		DropInPlace,
		/** The carrier reached the rear door plane: set down inside it ("Grab their hand outside"). Physics ends these. */
		DoorPlane,
		/** Should: at the door plane the carry became an F6c tow (the carrier is clipped and suited). Physics ends these. */
		BecameTow
	};

	// ---- The limp flag (gameplay sets it on the server; physics reads it everywhere) ----

	/** Server: the body state (Normal, Limp, Waking). Idempotent. Logs "[CrewBody] Zib limp (Why)". False if the
	 *  character has no ToTheMoon movement component, or not on the server. Limp drops nothing and lets go of nothing by
	 *  itself (the V2.2 side effects are gameplay's, before this call); it ends a carry the body itself was doing. */
	bool SetBodyState(ACharacter* Crew, EBodyState State, const TCHAR* Why = TEXT("vitals"));

	/** Server: SetBodyState(Limp) / SetBodyState(Normal). */
	bool SetLimp(ACharacter* Crew, bool bLimp, const TCHAR* Why = TEXT("vitals"));

	/** Any: the replicated body state. */
	EBodyState GetBodyState(const ACharacter* Crew);

	/** Any: Limp (not Waking). */
	bool IsLimp(const ACharacter* Crew);

	/** Any: a crew member's pawn (it has the crew vitals), possessed or not. Use this, never IsPlayerControlled, to tell
	 *  crew from passengers: V3 unpossesses the dead, and a dead crew member's body is still crew (held by the ring, on the
	 *  tether, corking a hole). */
	bool IsCrewPawn(const APawn* Pawn);

	/** Any: Limp or Waking: no input on any machine. */
	bool IsInputLocked(const ACharacter* Crew);

	// ---- Woozy (V2.3) ----

	/** Server: walking, jets and puffs at Factor (0.05..1; 1 = normal), and no jump while Factor < 1. Predicted on the
	 *  owner, server-checked with the carry grace. Gameplay sets 0.5 (WoozySpeedMultiplier) for the 3 s woozy and 1 after. */
	bool SetWoozyFactor(ACharacter* Crew, float Factor);

	/** Any (owner and server exact; others the replicated value). 1 when not woozy. */
	float GetWoozyFactor(const ACharacter* Crew);

	// ---- Carrying a crew pawn (V2.6) ----

	/** Server: can Carrier lift Body over the shoulder now? Body Limp (or Waking), inside the ship and not floating,
	 *  not already carried, not on a seat; Carrier conscious (Normal), not floating, hands free of people (not leading or
	 *  carrying a passenger or a crewmate). OutWhyNot (may be null) gets a short reason for the log. Gameplay checks the
	 *  reach and the empty hands (the Grabber) itself. */
	bool CanBeginCrewCarry(const ACharacter* Carrier, const ACharacter* Body, FString* OutWhyNot = nullptr);

	/** Server: lift Body onto Carrier's shoulder: the body is placed at the carrier's shoulder by the server (attached,
	 *  its own movement off; its owner stops predicting), the carrier gets the passenger carry mode Carrying (x0.5, no
	 *  jump, predicted). False (nothing changed) when CanBeginCrewCarry says no. */
	bool BeginCrewCarry(ACharacter* Carrier, ACharacter* Body);

	/** Server: end Body's carry (no-op false if it is not carried). SetDown and Toss look for a clear spot in front of the
	 *  carrier (inside the ship, no wall between); TossDirection is used by Toss only (any length; zero = the carrier's
	 *  facing). The carrier's carry mode goes back to None. Fires OnCrewCarryEnded. */
	bool EndCrewCarry(ACharacter* Body, ECarryEnd How, const FVector& TossDirection = FVector::ZeroVector);

	/** Any: Body is over someone's shoulder (the rescue-in-progress test reads this on the server). */
	bool IsBeingCarried(const ACharacter* Body);

	/** Any: who carries Body (null when not carried). */
	ACharacter* GetCrewCarrier(const ACharacter* Body);

	/** Any: the crewmate Carrier has over the shoulder (null when none). */
	ACharacter* GetCarriedCrew(const ACharacter* Carrier);

	/** Server: fired after every crew carry end, also the ones physics ends itself (DoorPlane, BecameTow, a pawn going
	 *  away): Carrier, Body (either may be mid-destruction: check IsValid), How. */
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCrewCarryEnded, ACharacter* /*Carrier*/, ACharacter* /*Body*/, ECarryEnd /*How*/);
	FOnCrewCarryEnded& OnCrewCarryEnded();

	/** For logs. */
	const TCHAR* BodyStateName(EBodyState State);
	const TCHAR* CarryEndName(ECarryEnd How);

	/** Movement internals (UToTheMoonCharacterMovementComponent's move data): 1 bit when Bits is 0 and WoozyQ 255. */
	void SerializeMoveBits(FArchive& Ar, uint8& Bits, uint8& WoozyQ);
}

/** Movement internals: the crew body bits of one predicted move (UToTheMoonCharacterMovementComponent::CrewMoveBits). */
namespace TTMCrewMoveBit
{
	/** Limp or Waking: no input. */
	constexpr uint8 Locked = 1 << 0;
	/** Limp: lie down (crouch height inside), slide as a loose body. */
	constexpr uint8 Limp = 1 << 1;
	constexpr uint8 All = 0x03;
}
