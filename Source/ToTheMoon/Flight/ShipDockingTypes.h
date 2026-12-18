// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Damage/ShipDamageTypes.h"
#include "ShipDockingTypes.generated.h"

/**
 *  F7 docking from the docking station, the physics half (Docs/ShipFlightDamage_Plan.md, "F7 spec" F7D.1-F7D.12 and
 *  "F7 build split and interface"). The back-in is part of the nav state on UShipNavComponent: a small kinematic sim
 *  (not Chaos) stepped at 30 Hz on the server and replicated in the nav snapshot.
 *
 *  Operator frame (the stick, the offsets, the bump side): what the docker sees facing aft at the station and on the DOCK
 *  camera. X + = the operator's right = the ship's port side (ThrusterLeft), Y + = up.
 */

/** Where the docking is (replicated in the nav snapshot). */
UENUM(BlueprintType)
enum class EShipDockPhase : uint8
{
	/** Not docking (any nav mode but Docking). */
	None,
	/** The pilot (or AUTO) flies the funnel to the approach gate. AUTO may be off. */
	Approach,
	/** Past the gate: AUTO stops the ship and yaws it tail-first (about 8 s), ending at the back-in start (35 m). */
	Turnaround,
	/** The docking station's leg: the controller (EShipDockController) flies it. */
	BackIn,
	/** After a bump: the ship springs back (8 m; an AUTO hard dock only about 1.5 m). Input is ignored. */
	Bounce,
	/** AUTO's miss: the wave-off brake, then back out to the back-in start (about 20 s). */
	GoAround,
	/** The latches caught: the ship rests at the collar until the nav goes Docked. */
	Latched
};

/** Who flies the back-in (replicated in the nav snapshot). */
UENUM(BlueprintType)
enum class EShipDockController : uint8
{
	/** Nobody: the ship holds (lever to HOLD, drift damped, closing speed to 0). */
	None,
	/** The pawn manning the docking station. */
	Operator,
	/** AUTO flies the plan gameplay handed it (StartAutoDocking). */
	Auto,
	/** TOWED: the Gopher Recovery Tug docks it (always clean). Set by physics; nobody can take over. */
	Tug,
	/** Berth closed (RefuseBerth): AUTO holds at the back-in start; nobody can take over. */
	Refused
};

/** What an AUTO attempt was rolled to do (gameplay rolls it, F7D.5a). */
UENUM(BlueprintType)
enum class EShipDockAutoOutcome : uint8
{
	Clean,
	/** A bump (the plan's Severity and Zone) that still latches on the rebound. */
	HardDock,
	/** Drifts wide: wave-off and a go-around. */
	Miss
};

/** What a touch of the collar was. */
UENUM(BlueprintType)
enum class EShipDockContactResult : uint8
{
	/** At most CleanMaxClosingMs and CleanMaxOffsetM: the latches catch at once. */
	Clean,
	/** Anything else, by a person (or a debug bump): the hit, the kick, the bounce to 8 m, try again. */
	Bump,
	/** AUTO's bump: the hit and the kick, then it shoves back in and latches (no second contact). */
	HardDock
};

/**
 *  The docking station's controls, sent about 30 times a second while manned (unreliable, 3 bytes on the wire).
 *  Operator frame: StickRight + = the operator's right (the ship's port side), StickUp + = up.
 */
USTRUCT(BlueprintType)
struct FShipDockInput
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Docking", meta = (ClampMin = "-1", ClampMax = "1"))
	float StickRight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Docking", meta = (ClampMin = "-1", ClampMax = "1"))
	float StickUp = 0.0f;

	/** The closing speed the IN / HOLD / OUT lever asks for (m/s): -0.5 full OUT, 0 HOLD, 3 full IN. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Docking", meta = (ClampMin = "-0.5", ClampMax = "3", Units = "MetersPerSecond"))
	float LeverMs = 0.0f;

	/** Clamps every axis into range and turns NaN into 0 (server-side validation of a client packet). */
	void Sanitize();

	bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess);
};

template<>
struct TStructOpsTypeTraits<FShipDockInput> : public TStructOpsTypeTraitsBase2<FShipDockInput>
{
	enum { WithNetSerializer = true };
};

/** One AUTO attempt as rolled by gameplay (StartAutoDocking). Physics flies it so the DOCK camera shows that outcome. */
USTRUCT(BlueprintType)
struct FShipDockAutoPlan
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Docking")
	EShipDockAutoOutcome Outcome = EShipDockAutoOutcome::Clean;

	/** Hard dock only: how hard the bump hits. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Docking")
	EShipHitSeverity Severity = EShipHitSeverity::Light;

	/** Hard dock only: EngineBay, ThrusterLeft (port) or ThrusterRight (starboard). Anything else counts as EngineBay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Docking")
	EShipDamageZone Zone = EShipDamageZone::EngineBay;
};

/** A touch of the collar (replicated; clients fire OnDockContact when Serial changes). */
USTRUCT(BlueprintType)
struct FShipDockContact
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Docking")
	EShipDockContactResult Result = EShipDockContactResult::Clean;

	/** Closing speed at contact (m/s). */
	UPROPERTY(BlueprintReadOnly, Category = "Docking")
	float ClosingSpeedMs = 0.0f;

	/** Offset at contact (m, operator frame: X + = the ship's port side, Y + = up). */
	UPROPERTY(BlueprintReadOnly, Category = "Docking")
	FVector2D OffsetM = FVector2D::ZeroVector;

	/** Bump and hard dock: the hit physics applied (ApplyHit(Zone, Severity, "Docking")). */
	UPROPERTY(BlueprintReadOnly, Category = "Docking")
	EShipHitSeverity Severity = EShipHitSeverity::Light;

	UPROPERTY(BlueprintReadOnly, Category = "Docking")
	EShipDamageZone Zone = EShipDamageZone::EngineBay;

	/** AUTO (or the tug) was flying. */
	UPROPERTY(BlueprintReadOnly, Category = "Docking")
	bool bByAuto = false;

	/** Up by one per contact this session (never 0 after the first): a change is a new contact. */
	UPROPERTY(BlueprintReadOnly, Category = "Docking")
	uint8 Serial = 0;
};

/**
 *  Designer knobs for F7 docking (physics-netcode). Nested in FShipNavTuning::Docking, so it is per contract on the
 *  mission template and replicates with the nav tuning. Distances in nav metres. All PLACEHOLDERS until playtest.
 *  The headline knobs: GateMaxSpeedMs (how strict the gate is), DriftAccelMs2 and StickAccelMs2 (how hard the back-in
 *  fights you), CleanMaxClosingMs and CleanMaxOffsetM (how forgiving a dock is), BumpKick* (how much a bump throws).
 */
USTRUCT(BlueprintType)
struct FShipDockingFlightTuning
{
	GENERATED_BODY()

	// ---- Approach and gate (the pilot) ----

	/** Arrival starts with the berth this far ahead (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "200"))
	float ApproachStartRangeM = 1500.0f;

	/** The approach gate is this far off the berth (m), on the berth axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "40"))
	float GateRangeM = 80.0f;

	/** The funnel ends at the gate with this half size (m; the gate hoop is about 8.2 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "2"))
	float GateRadiusM = 8.0f;

	/** The lane narrows from its full size to GateRadiusM over this many metres before the gate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "50"))
	float FunnelLengthM = 1200.0f;

	/** Faster than this at the gate (m/s): AUTO grabs it and brakes hard (a kick toward the nose). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "1", Units = "MetersPerSecond"))
	float GateMaxSpeedMs = 15.0f;

	/** The gate overspeed brake's kick toward the nose (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "0"))
	float GateOverspeedKickCmS = 80.0f;

	/** Never reaching the gate: this long after Arrival starts, approach control (AUTO) flies the rest (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "5", Units = "Seconds"))
	float ApproachTimeoutSeconds = 60.0f;

	/** AUTO's approach: brakes at most this hard (m/s^2), on a profile of 0.8 x this, and crosses the gate at
	 *  AutoGateSpeedMs. Flown directly (AUTO's retro thrust), not through the throttle's speed model, which can only brake
	 *  at speed / SpeedResponseSeconds with the throttle shut (2.5 m/s^2 at 10 m/s). Felt on AUTO = this x FeltAccelScale
	 *  x AutoFeltScale: 10 is about 0.06 g, under CalmG 0.1. From 120 m/s it needs about 900 m plus the 80 m gate, well
	 *  inside the 1500 m approach (about 18 s Arrival-to-gate). Was 4 (it could not stop in 1500 m: 56 m/s at the gate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "0.5", Units = "MetersPerSecondSquared"))
	float AutoApproachDecelMs2 = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Approach", meta = (ClampMin = "1", Units = "MetersPerSecond"))
	float AutoGateSpeedMs = 10.0f;

	// ---- Turnaround (AUTO) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Turnaround", meta = (ClampMin = "2", Units = "Seconds"))
	float TurnaroundSeconds = 8.0f;

	/** The back-in starts this far out (m); the destination is drawn full size from here in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Turnaround", meta = (ClampMin = "5", ClampMax = "40"))
	float BackInStartRangeM = 35.0f;

	/** The back-in starts off the axis by up to this much on each axis (m, per-mission seed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Turnaround", meta = (ClampMin = "0"))
	float StartOffsetMaxM = 3.0f;

	// ---- Back-in (the docking station) ----

	/** Full stick: sideways / up-down acceleration (m/s^2), up to MaxLateralSpeedMs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0.01", Units = "MetersPerSecondSquared"))
	float StickAccelMs2 = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0.05", Units = "MetersPerSecond"))
	float MaxLateralSpeedMs = 1.0f;

	/** Stick let go: the sideways speed dies away over about this long (s). A heavy shuttle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0.1", Units = "Seconds"))
	float LateralDampingSeconds = 4.0f;

	/** A slow drift (m/s^2, random direction per mission) so letting go of the stick is never free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0", Units = "MetersPerSecondSquared"))
	float DriftAccelMs2 = 0.05f;

	/** Nobody at the controls: the ship holds; the sideways speed dies away over this long (s), no drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0.1", Units = "Seconds"))
	float HoldDampingSeconds = 1.5f;

	/** The lever's range (m/s closing; negative = OUT) and its clicks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMax = "0", Units = "MetersPerSecond"))
	float LeverMinMs = -0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0.1", Units = "MetersPerSecond"))
	float LeverMaxMs = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0.01", Units = "MetersPerSecond"))
	float LeverStepMs = 0.25f;

	/** The closing speed follows the lever with this lag (s): the RCS is weak, and it hides the ping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Back-in", meta = (ClampMin = "0.1", Units = "Seconds"))
	float ClosingResponseSeconds = 1.0f;

	// ---- Contact ----

	/** Clean contact: closing at most this (m/s) and offset at most CleanMaxOffsetM (m). Also the ON CENTRE and TOO FAST
	 *  lamps (TOO FAST inside TooFastRangeM). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0.05", Units = "MetersPerSecond"))
	float CleanMaxClosingMs = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0.05"))
	float CleanMaxOffsetM = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0"))
	float TooFastRangeM = 5.0f;

	/** A bump faster than this (m/s) is a Heavy hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0.1", Units = "MetersPerSecond"))
	float HeavyMinClosingMs = 1.5f;

	/** A bump at most this far off the axis (m) hits the engine bay; farther, the pod on the offset side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0"))
	float EngineBayMaxOffsetM = 1.0f;

	/** A bump bounces the ship back to this range (m) over BounceSeconds; then control returns at HOLD. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "1"))
	float BounceRangeM = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0.5", Units = "Seconds"))
	float BounceSeconds = 3.0f;

	/** The bump's kick on every loose body toward the rear door (cm/s; the F4 rock-hit sizes) and the screen jolt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0"))
	float BumpKickLightCmS = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0"))
	float BumpKickHeavyCmS = 160.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0"))
	float BumpCameraJoltLight = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0"))
	float BumpCameraJoltHeavy = 1.3f;

	/** Latched: the latches pull the last of the offset in over this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Contact", meta = (ClampMin = "0.1", Units = "Seconds"))
	float LatchPullSeconds = 0.6f;

	// ---- Damage (F7D.6) ----

	/** A Broken thruster pod: the back-in drifts toward its side (m/s^2) and the stick's push away from it is scaled by
	 *  BrokenPodStickScale. A Dented pod: DentedPodShare of both effects. Kept under the weakened stick (0.4 x 0.5 = 0.2)
	 *  with room for the random drift: holding the stick against it holds centre (net 0.08 m/s^2 at worst). Was 0.15: at
	 *  HOLD the ship slid 0.6 m/s sideways and a held stick barely won. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Damage", meta = (ClampMin = "0", Units = "MetersPerSecondSquared"))
	float BrokenPodDriftMs2 = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Damage", meta = (ClampMin = "0", ClampMax = "1"))
	float BrokenPodStickScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Damage", meta = (ClampMin = "0", ClampMax = "1"))
	float DentedPodShare = 0.5f;

	/** Engine bay Holed: the stick drops out this share of the time, in blips CoughBlipSeconds long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Damage", meta = (ClampMin = "0", ClampMax = "1"))
	float CoughShare = 0.33f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Damage", meta = (ClampMin = "0.05", Units = "Seconds"))
	float CoughBlipSeconds = 0.3f;

	// ---- AUTO's back-in (F7D.5a: flown to look like the outcome it was handed) ----

	/** AUTO's closing speed far out (m/s), slowing over the last AutoSlowRangeM to its contact speed for the outcome. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0.1", Units = "MetersPerSecond"))
	float AutoFarClosingMs = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "1"))
	float AutoSlowRangeM = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0.05", Units = "MetersPerSecond"))
	float AutoCleanContactMs = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0.05", Units = "MetersPerSecond"))
	float AutoLightBumpContactMs = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0.05", Units = "MetersPerSecond"))
	float AutoHeavyBumpContactMs = 2.0f;

	/** AUTO's wobbly line: it weaves about the axis by up to this much (m), less as it closes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0"))
	float AutoWobbleM = 0.4f;

	/** A miss drifts out to this offset (m); the depot waves it off at WaveOffRangeM. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "1"))
	float AutoMissOffsetM = 4.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "2"))
	float WaveOffRangeM = 10.0f;

	/** The wave-off brake's kick (cm/s). - = toward the rear door (the default: a ship backing in that brakes throws loose
	 *  things aft; F7D.5a, Decided by Claude 18 Dec 2026); + = toward the nose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto")
	float WaveOffKickCmS = -60.0f;

	/** The go-around back out to BackInStartRangeM (s); Docking.GoAroundSeconds in the CSV. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "4", Units = "Seconds"))
	float GoAroundSeconds = 20.0f;

	/** An AUTO hard dock rebounds this far (m) over HardDockReboundSeconds, then shoves back in at HardDockRelatchMs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0.2"))
	float HardDockReboundM = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0.3", Units = "Seconds"))
	float HardDockReboundSeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Auto", meta = (ClampMin = "0.05", Units = "MetersPerSecond"))
	float HardDockRelatchMs = 0.5f;

	/** Clamps every value to a sane range (bad asset values). */
	void Sanitize();
};
