// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class ARepairTool;
class UObject;
class UStaticMeshComponent;
enum class EShipDamageZone : uint8;
enum class EEvaPlateSeatAnswer : uint8;

/**
 *  physics-netcode's only reads of gameplay-coder's F6a state (Docs/EVA_Plan.md, "F6a build split and interface"): the
 *  airlock (AEvaAirlock: hatch open, hatch plane, room volume, set-down spot) and the suit (UEvaSuitComponent). One file,
 *  so an API change on their side is one fix here. Any side unless marked; every machine reads the same replicated state.
 *  The airlock is cached per world (UEvaWorldSubsystem), so these are cheap enough to call every move.
 */
namespace TTMEvaAccess
{
	/** The level's airlock hatch: its centre, the unit vector out of the ship through it, and whether it is open. False
	 *  without an airlock. */
	bool GetHatch(const UObject* WorldContextObject, FVector& OutCentre, FVector& OutOutwardNormal, bool& bOutOpen);

	/** Ship layout pass (the hold is the airlock): the airlock's outer hatch is the rear cargo door
	 *  (AEvaAirlock::GetOuterDoor). GetHatch always gives AEvaAirlock::GetHatchPlane, which is then the rear door's plane. */
	bool IsHatchOnRearDoor(const UObject* WorldContextObject);

	/** The hold has no air (AEvaAirlock::IsHoldVented, i.e. AHoldDoor::IsAirlockVented). No draft and no hold leak then:
	 *  there is no air to move. */
	bool IsHoldVented(const UObject* WorldContextObject);

	/** The hold is the airlock and its inner door (bulkhead A) is sealed: a draft through the rear door moves only the hold. */
	bool IsHoldSealedOff(const UObject* WorldContextObject);

	/** Stage 11: the rear door (the airlock's outer door) is not fully shut while the ship flies (nav mode Flight): blown,
	 *  popped, vented or cycled open. A suited, clipped crew member may go out through it then. */
	bool IsRearDoorOpenInFlight(const UObject* WorldContextObject);

	/** Is WorldPoint inside the airlock room's volume? False without an airlock. */
	bool IsInAirlockRoom(const UObject* WorldContextObject, const FVector& WorldPoint);

	/** Where a pawn is set down inside the room (capsule centre). False without an airlock. */
	bool GetInsideSetDownLocation(const UObject* WorldContextObject, int32 Slot, FVector& OutLocation);

	/** Is this character wearing a suit (replicated)? False without the suit component. */
	bool IsSuited(const AActor* Character);

	/** The suit's walk speed factor while suited (the airlock tuning's 0.8), or Fallback when the component can't say. */
	float GetSuitedWalkMultiplier(const AActor* Character, float Fallback);

	// ---- F6b: the outside jobs (UEvaJobComponent and TTMEvaJobs, Docs/EVA_Plan.md "F6b build split and interface") ----

	/** Does this tool kind carry a lanyard (mallet, rivet gun, scraper, pry bar, wrench)? */
	bool HasLanyard(const ARepairTool* Tool);

	/** Is this the F6b hull plate (ERepairToolKind::HullPlate)? */
	bool IsHullPlate(const ARepairTool* Tool);

	/** The job rules' snap cone for a held hull plate (FEvaJobTuning, replicated). False without the job component. */
	bool GetPlateSnapCone(const UObject* WorldContextObject, float& OutDistanceCm, float& OutAngleDeg);

	/** The speed a new hit throws a seated plate off at (FEvaJobTuning::KnockOffSpeedCmS), or Fallback. */
	float GetPlateKnockOffSpeedCmS(const UObject* WorldContextObject, float Fallback);

	/** Where a hull plate sits when seated on Zone (plate +X out of the hull, +Z up the face). False if Zone has none. */
	bool GetPlateSeatWorldTransform(const UObject* WorldContextObject, EShipDamageZone Zone, FTransform& OutTransform);

	/** Server: the snap asks whether this held plate may seat on Zone (Seat, BlowOff on a Holed zone, or NoJob). NoJob
	 *  without the job component. */
	EEvaPlateSeatAnswer TrySeatPlate(const UObject* WorldContextObject, EShipDamageZone Zone, ARepairTool* Plate, APawn* By);

	/** Server: a seated plate left its seat (let go before the clamps, knocked off). */
	void NotifyPlateUnseated(const UObject* WorldContextObject, EShipDamageZone Zone, ARepairTool* Plate, FName Why);

	/** Server: the dish snapped into the mast socket (true) or was pulled out before it was bolted (false). */
	void NotifyDishSeated(const UObject* WorldContextObject, bool bSeated, APawn* By);

	/** Every machine: Use on Prop counts as Use on Zone's job point (the dish on the antenna's). False without the job
	 *  component yet (try again later). */
	bool RegisterJobProp(const UObject* WorldContextObject, EShipDamageZone Zone, AActor* Prop);

	/** The dish belongs on the mast (the antenna is not Broken, or the job reseated it). bOutKnown false without the job
	 *  component (then the antenna's own state decides). */
	bool IsDishOnMast(const UObject* WorldContextObject, bool& bOutKnown);

	/** Thruster pry: 0 kinked .. 1 straight (Fixed reads 1), and whether someone is prying right now. */
	float GetPryProgress01(const UObject* WorldContextObject, EShipDamageZone Zone);
	bool IsPrying(const UObject* WorldContextObject, EShipDamageZone Zone);

	/** The nose zone actor's junk piece for one JunkMask bit (its pose and mesh), or null. */
	UStaticMeshComponent* GetJunkComponent(const UObject* WorldContextObject, uint8 JunkBit);

	/** How far the scrape strokes have lifted that junk piece off the glass (degrees about its PeelEdge +Y), from the
	 *  replicated job state: what AShipNoseZoneActor shows. False without the job component. Any side. */
	bool GetJunkPeelLiftDeg(const UObject* WorldContextObject, uint8 JunkBit, float& OutLiftDeg);
}
