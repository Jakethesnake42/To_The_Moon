// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EVA/EvaPhysicsTypes.h"	// F6e-3: FTTMEvaJetCues, TTMEvaJetNozzle::Sockets

class ACharacter;
class AEvaTetherReel;
class APawn;
class ARepairTool;
class UObject;
enum class EShipDamageZone : uint8;

/**
 *  The F6a gameplay code's (airlock, suit, lamp, wrist strip, debug) calls into physics-netcode's half of F6a
 *  (Docs/EVA_Plan.md "F6a build split and interface", "As built (physics-netcode)"): UEvaTetherComponent, AEvaTetherReel,
 *  AGrabRail and the EVA functions on UToTheMoonCharacterMovementComponent. A thin wrapper of direct calls: a rename on
 *  their side is a compile error here, never a quiet fallback. The other direction is EVA/EvaGameplayAccess.h.
 *  Every function is null-safe (a pawn without the tether or the movement component reads as inside, unclipped).
 *  Any side unless marked Server or Local.
 */
namespace TTMEvaPhysicsBridge
{
	/** Is this character outside the ship (EVA_Rail or EVA_Float)? */
	bool IsOutside(const ACharacter* Character);

	/** Is this character's tether clipped on? */
	bool IsClipped(const ACharacter* Character);

	/** Is this character's clipped line out past the outer hatch (outside, or the line runs through the hatch)? The
	 *  CYCLE button never shuts the hatch on it. */
	bool IsLineOutPastHatch(const ACharacter* Character);

	/** The tether's line out and the current limit (cm). False when not clipped. */
	bool GetTether(const ACharacter* Character, float& OutLineOutCm, float& OutMaxLengthCm);

	/** The arrival reel-in is pulling this spacewalker home / the crank is jammed by a brace. */
	bool IsArrivalReeling(const ACharacter* Character);
	bool IsLineJammed(const ACharacter* Character);

	/** The reel this character is clipped to, or null. */
	AEvaTetherReel* GetClippedReel(const ACharacter* Character);

	/** Every tether reel in the world. */
	void GetAllReels(const UObject* WorldContextObject, TArray<AEvaTetherReel*>& OutReels);

	/** A reel's LOCK lever. False for a null reel. */
	bool GetReelLocked(const AEvaTetherReel* Reel, bool& bOutLocked);

	/** Puff budget outside (left, max). False when inside. */
	bool GetPuffs(const ACharacter* Character, int32& OutLeft, int32& OutMax);

	/** Braced on a rail. */
	bool IsBraced(const ACharacter* Character);

	/** A short movement description for the debug line ("rail 3 4.2 m braced", "float 1.2 m/s", or "walking"). */
	FString DescribeMovement(const ACharacter* Character);

	// ---- Server ----

	/** Server: clip Character's tether on to Reel (null = the first reel with a free line). */
	bool ClipOn(ACharacter* Character, AEvaTetherReel* Reel);

	/** Server: unclip Character's tether. False if it was not clipped. */
	bool Unclip(ACharacter* Character, const TCHAR* Why);

	/** Server: the full line length of Character's tether (cm). */
	bool SetTetherMaxLength(ACharacter* Character, float LengthCm);

	/** Server: flip a reel's LOCK lever. */
	bool SetReelLocked(AEvaTetherReel* Reel, bool bLocked);

	/** Server: forced grip break (debug EvaShake, a brace does not help) with this push (cm/s, world). */
	bool ShakeOff(ACharacter* Character, const FVector& PushCmS);

	/** Server: the arrival auto reel-in (UEvaTetherComponent::ArrivalReelIn). Returns how many reel-ins started. */
	int32 ArrivalReelIn(const UObject* WorldContextObject);

	/** Server: into EVA_Float where the pawn is (EvaOut, after a teleport). */
	bool EnterFloat(ACharacter* Character);

	/** Server: back to walking (EvaIn, the set-down fallback at Docked). */
	bool ExitToWalking(ACharacter* Character);

	/** The closest point on any grab rail to Near. False without rails. */
	bool FindRailPointNear(const UObject* WorldContextObject, const FVector& Near, FVector& OutPoint);

	// ---- Local (the owning machine's input) ----

	/** Local: IA_Brace pressed or released. */
	void SetBraceInput(ACharacter* Character, bool bHeld);

	/** Local: IA_Reel pressed or released (the tether passes it to the movement). */
	void SetReelInput(ACharacter* Character, bool bHeld);

	/** What is in the level: "EVA: 6 rails, 2 reels (2 with a D-ring)". */
	FString DescribeBindings(const UObject* WorldContextObject);

	// ---- F6b (Docs/EVA_Plan.md "F6b build split and interface") ----
	// IsOnRail is in EvaPhysicsBridge.cpp. The rest live in EvaPhysicsBridgeJobs.cpp: gameplay-coder's safe stubs (log
	// once, return false) until physics-netcode fills them in; physics-netcode owns that file.

	/** On a rail (EVA_Rail). The pry counts while braced or on a rail. */
	bool IsOnRail(const ACharacter* Character);

	/** A lanyard tool clipped to someone's belt (outside: it dangles when let go instead of drifting off). */
	bool IsToolLanyardClipped(const ARepairTool* Tool);

	/** Server: the tool went back on the outside tool board: unclip its lanyard. */
	bool UnclipToolLanyard(ARepairTool* Tool, const TCHAR* Why);

	/** Server: the solo magnetic clamps hold a seated hull plate on Zone's seat with nobody holding it (true, 2 s after it
	 *  seated), or let it go (false: the job is done and the plate is used up, or it is being knocked off). */
	bool ClampPlate(ARepairTool* Plate, EShipDamageZone Zone, bool bClamped);

	/** Server: a new hit on the plate's zone throws the seated plate off with PushCmS (world): it drifts away. */
	bool KnockPlateOff(ARepairTool* Plate, const FVector& PushCmS, const TCHAR* Why);

	// ---- F6b, added by physics-netcode ----

	/** A loose hull plate outside, drifting away for a moment before physics marks it lost (FEvaJobPhysicsTuning::
	 *  PlateDriftLoseSeconds, 3 s): the overboard rules should leave it alone meanwhile, so it can be seen drifting off
	 *  and caught. Server state (clients read false). */
	bool IsToolDriftingAway(const ARepairTool* Tool);

	/** The pawn whose belt this lanyard tool is clipped to, or null. Any side. */
	APawn* GetLanyardWearer(const ARepairTool* Tool);

	/** Debug lines for EvaStatus: plates seated / drifting, belts and their tools, the dish. */
	void GetJobPhysicsDebugLines(const UObject* WorldContextObject, TArray<FString>& OutLines);

	// ---- F6e, the Gibby Jets (Docs/EVA_Plan.md "F6e: Suit thrusters, the Gibby Jets") ----
	// GetJets, the Set* inputs, ToggleStationHold and the server setters live in EvaPhysicsBridgeJets.cpp: gameplay-coder's
	// safe stubs (no jets: today's puffs) until physics-netcode fills them in against the EVA_Float jets; physics-netcode
	// owns that file. DescribeJets is gameplay's (EvaPhysicsBridge.cpp), built from GetJets.

	/** One spacewalker's jets as the wrist strip, the debug line and EvaStatus show them. Any side (the owner's predicted
	 *  values on the owner, the replicated ones elsewhere). */
	struct FEvaJetReadout
	{
		/** Suited and outside: the suit has a tank (shown even on a rail, where the jets are off). */
		bool bHasJets = false;
		/** Floating, clipped on and gas in the tank: W/S/A/D, up and down thrust, and Space is STATION HOLD. */
		bool bLive = false;
		/** Floating unclipped: the jets cut out (JETS: TETHERED USE ONLY), Space puffs. */
		bool bCutOut = false;
		/** The tank is empty: Space puffs, clipped or not. */
		bool bEmpty = false;
		/** Under the low-gas level (FEvaPhysicsTuning, 25 %): the beep. */
		bool bLow = false;
		/** Under the sputter level (10 %): thrust comes in pulses. */
		bool bSputter = false;
		/** STATION HOLD is on. */
		bool bHold = false;
		/** Debug EvaJetsInfinite: the tank never drops. */
		bool bInfinite = false;
		/** The tank, 0 to 1. */
		float Tank01 = 0.0f;
		/** The hold has an anchor (world) and how far from it the spacewalker is (cm). */
		bool bHasAnchor = false;
		FVector AnchorWorld = FVector::ZeroVector;
		float AnchorOffsetCm = 0.0f;
		/** The thrust being applied now, world (cm/s^2; zero when none), and the spool 0 to 1. */
		FVector ThrustWorldCmS2 = FVector::ZeroVector;
		float Spool01 = 0.0f;
		/** The nozzle firing mask, TTMEvaJetNozzle bits 0-5 (sockets: TTMEvaJetNozzle::Sockets / IsSocketFiring). */
		uint8 FiringMask = 0;
		/** F6e-3: sputtering now, the thin coughing look (every machine; other players from the replicated mask's bit 7). */
		bool bSputtering = false;
		/** F6e-3: the cosmetic cue counters (see FTTMEvaJetCues; also GetJetCues, which works inside too). */
		FTTMEvaJetCues Cues;
	};

	/** The jets of Character. False when it has none to show (inside, or unsuited). */
	bool GetJets(const ACharacter* Character, FEvaJetReadout& OutJets);

	/** F6e-3: the jets' cosmetic cue counters anywhere (inside too, unlike GetJets). False without our movement. Any side. */
	bool GetJetCues(const ACharacter* Character, FTTMEvaJetCues& OutCues);

	/** F6e-2: the suit's tank anywhere, inside too (GetJets is outside only): percent 0..100 (whole on the owner and the
	 *  server, 5 % steps elsewhere) and the debug infinite tank. False without a suit. Any side. Gameplay's
	 *  (EvaPhysicsBridge.cpp), from the movement component's public jets getters. */
	bool GetJetTankPercent(const ACharacter* Character, float& OutPercent, bool& bOutInfinite);

	/** "jets 72% | hold on (anchor 4 cm) | thrust F+U | spool 0.6"; empty without jets. Any side. */
	FString DescribeJets(const ACharacter* Character);

	/** Local (the owning machine's input): W/S and A/D (-1..1 each; forward along the view, right along the view's level
	 *  right), every frame while held, zero on release. The movement may read its own acceleration instead. */
	void SetJetMoveInput(ACharacter* Character, float Forward, float Right);

	/** Local: Left Shift / Left Ctrl, -1 (down), 0 or +1 (up), along the ship's up. */
	void SetJetVerticalInput(ACharacter* Character, float Up);

	/** Local: Space while the jets are live toggles STATION HOLD (predicted). False when the jets are not live: Space is
	 *  the suit puff then (the caller jumps as before). */
	bool ToggleStationHold(ACharacter* Character);

	/** Server (debug): the tank level (0..1), the infinite tank, STATION HOLD on or off. False when not possible.
	 *  SetJetTank's Why goes in the log line ("jets tank 40% (Why)"); null logs nothing. */
	bool SetJetTank(ACharacter* Character, float Tank01, const TCHAR* Why = TEXT("EvaJets"));
	bool SetJetsInfinite(ACharacter* Character, bool bInfinite);
	bool SetStationHold(ACharacter* Character, bool bOn);

	// ---- F6e, added by physics-netcode (EvaPhysicsBridgeJets.cpp) ----

	/** Leverage for the pry and the mallet: braced, on a rail, or STATION HOLD on (the plan's third way). Any side. Use it
	 *  in place of "IsBraced || IsOnRail" in the job code. */
	bool HasToolLeverage(const ACharacter* Character);

	/** Server: tool recoil for each mallet hit and each pry pull: a floating spacewalker is kicked ToolRecoilCmS (20 cm/s)
	 *  along AwayDirection (any length; e.g. from the dent to the spacewalker), predicted on their machine. The hold soaks
	 *  it. Nothing on a rail or inside (false). */
	bool ApplyToolRecoil(ACharacter* Character, const FVector& AwayDirection, const TCHAR* Why);
}
