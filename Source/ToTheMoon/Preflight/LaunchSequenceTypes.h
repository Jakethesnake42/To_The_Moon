// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "LaunchSequenceTypes.generated.h"

/**
 *  Where the Launch is (Docs/EarthLaunch_Plan.md, "The mission at a glance"). The director keeps one Launch phase; this
 *  replicated value says which part of it the ship is in. Set by the launch sequence on the server (E1: Taxi at
 *  off-block, Ascent at the takeoff) and, from E3, by the nav state through ULaunchSequenceComponent::SetLaunchStep.
 */
UENUM(BlueprintType)
enum class ELaunchStep : uint8
{
	/** At the gate: no off-block yet this mission. */
	None,
	/** Off-block done: the gate is closed and the ship taxis (Ground exterior). */
	Taxi,
	/** E3: stopped at the red bar, waiting for Gibby Ground. */
	HoldShort,
	/** E3: cleared, rolling onto the runway centreline. */
	LineUp,
	/** E4: full throttle down the runway. */
	TakeoffRoll,
	/** E4: nose up, the field drops away. */
	Climb,
	/** E5: the cloud white-out. */
	Punch,
	/** Taken off: the exterior is space (E1: the old Launch shake runs from here). Stays until MissionStart. */
	Ascent
};

/**
 *  The fees the launch sequence charges for skipped checks (Docs/PreflightChecks_Plan.md, Decision 6 and "Economy
 *  hooks"). Numbers from economy-designer: Docs/Economy.md, Data/Milestone3_Economy.csv. Lives on UMissionTemplate
 *  (ConsequenceFees), so a designer changes them on the run type's template asset; without a template the defaults
 *  below are used.
 *  Manifest crates use their own crate type instead: lost overboard = DeclaredValue, left on the dock at launch = ForfeitFee.
 *  Server only (read when a fee is charged).
 */
USTRUCT(BlueprintType)
struct FPreflightConsequenceFees
{
	GENERATED_BODY()

	FPreflightConsequenceFees()
	{
		LostPropFees.Add(TEXT("CART"), 500);
	}

	/** FUEL HOSE still plugged in at lift-off: "Ripped the fuel hose off the pump (ground crew bill)". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 HoseRipFee = 400;

	/** GYRO off for the launch: "Rough ride: hull stress inspection". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 RoughRideFee = 200;

	/** CART CLAMP not on: "Runaway cart: dents and scuffs", once per mission. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 RunawayCartFee = 200;

	/** CARGO STRAPS: per loose crate that ended Launch further than the shift distance from where it started. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 LoadShiftedFeePerCrate = 200;

	/** CARGO DOOR open at lift-off (or open when the unlatched door's moment comes): "Cargo door open in flight". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 DoorOpenInFlightFee = 300;

	/** CARGO DOOR shut but not latched: "Cargo door popped in flight". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 DoorPoppedFee = 300;

	/** Per player left outside the ship at off-block (Earth launch E1): "Baggage tug ride: <name>". The depot crew's
	 *  shuttle at departure (Refuel) charges it too, as "Depot crew shuttle: <name>". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 GroundCrewShuttleFee = 200;

	/** SEAT BELTS false at the snapshot (passenger runs): "Passenger thrown from seat: Mrs. Ploom", once per passenger per
	 *  mission, launch throws only. Charged by UPassengerManifestComponent (Docs/PassengerRuns_Plan.md, stage 7). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	int32 PassengerThrownFee = 200;

	/** Earth launch E3 (Data/Milestone3_Economy.csv, Taxi rows; charged by UGibbyGroundComponent, category Other):
	 *  "Mowed the infield", once a run when a wheel first leaves the tarmac. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees|Taxi", meta = (ClampMin = "0"))
	int32 MowedInfieldFee = 50;

	/** "Runway furniture: edge post N", per edge post knocked over, for at most RunwayFurnitureMaxPosts posts a run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees|Taxi", meta = (ClampMin = "0"))
	int32 RunwayFurnitureFeePerPost = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees|Taxi", meta = (ClampMin = "0"))
	int32 RunwayFurnitureMaxPosts = 3;

	/** "Runway incursion", once a run when the ship crosses the hold-short bar before Gibby Ground's clearance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees|Taxi", meta = (ClampMin = "0"))
	int32 RunwayIncursionFee = 150;

	/** Ship props (cargo items not on the manifest) lost overboard or left on the dock, by cargo item id. Missing = no fee. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees")
	TMap<FName, int32> LostPropFees;
};

/**
 *  Timing and forces of the launch sequence for one ship (placeholders; set on the placed AShipExteriorVolume).
 *  The launch shake itself (length, push, jolts) is tuned on physics-netcode's AShipInteriorVolume.
 */
USTRUCT(BlueprintType)
struct FLaunchSequenceTuning
{
	GENERATED_BODY()

	/** Launch length when the level has no AShipInteriorVolume to read the tuned shake length from (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch", meta = (ClampMin = "0.5", Units = "Seconds"))
	float FallbackLaunchSeconds = 12.0f;

	/** GYRO off: the launch (main burn) runs this much longer (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch", meta = (ClampMin = "0", Units = "Seconds"))
	float GyroOffExtraSeconds = 4.0f;

	/** GYRO off: shake intensity multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch", meta = (ClampMin = "1"))
	float GyroOffIntensity = 2.0f;

	/** CART not clamped: the runaway kick comes this long after lift-off (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cart", meta = (ClampMin = "0", Units = "Seconds"))
	float CartKickDelaySeconds = 2.0f;

	/** Runaway kick toward the aft (cargo door) end (velocity change, cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cart", meta = (ClampMin = "0"))
	float CartKickSpeedCmS = 300.0f;

	/** In-flight sway kick, alternating nose and aft (velocity change, cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cart", meta = (ClampMin = "0"))
	float CartSwaySpeedCmS = 150.0f;

	/** Seconds between sway kicks while the cart is loose in flight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cart", meta = (ClampMin = "1", Units = "Seconds"))
	float CartSwayIntervalSeconds = 10.0f;

	/** CARGO DOOR shut but not latched: it pops this long after Cruise starts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0", Units = "Seconds"))
	float DoorPopDelaySeconds = 8.0f;

	/** CARGO STRAPS: a loose crate that ends Launch further than this from where it started counts as shifted (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Straps", meta = (ClampMin = "0", Units = "Centimeters"))
	float LoadShiftedDistanceCm = 100.0f;

	/** Camera jolt on every screen when the fuel hose rips (1 = a full launch jolt). Cosmetic. It lands on the shake's
	 *  ramp-up, so it must be big to read: 3 is about 2.5x the door pop (1.2 gave 0.30-0.33 degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0"))
	float HoseRipCameraJolt = 3.0f;

	/** Camera jolt on every screen when the cargo door bangs open. Cosmetic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0"))
	float DoorPopCameraJolt = 1.2f;

	/** Server: how often the flight check runs (lost overboard, draft on/off, timed consequences) (s). Spec: 4 Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch", meta = (ClampMin = "0.05", ClampMax = "1", Units = "Seconds"))
	float FlightCheckIntervalSeconds = 0.25f;

	/**
	 *  Lost overboard: a cargo item that moved faster than this between two checks was teleported (debug moves, resets,
	 *  fell out of the world), not thrown; that jump is not counted as crossing the doorway (cm/s).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "100", Units = "CentimetersPerSecond"))
	float MaxPlausibleCargoSpeedCmS = 3000.0f;
};
