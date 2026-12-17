// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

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
}
