// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Flight/ShipDockingTypes.h"
#include "Flight/ShipFlyDamageTypes.h"
#include "ShipNavTypes.generated.h"

/** Log category for the ship's nav state (flight sim, autopilot, pilot input, exterior). */
DECLARE_LOG_CATEGORY_EXTERN(LogShipNav, Log, All);

/**
 *  What the nav sim is doing (Docs/ShipFlightDamage_Plan.md, F1). The ship itself never moves: this is the "virtual
 *  ship" the exterior is drawn around.
 */
UENUM(BlueprintType)
enum class EShipNavMode : uint8
{
	/** On the home pad (no mission, Boarding, Pre-flight Checks). Everything at rest. */
	Parked,
	/** Launch: scripted climb to cruise speed. AUTO is forced, the yoke does nothing. */
	Ascent,
	/** Ticket check, Cruise, In-flight Events: the pilot (or AUTO, or nobody) flies. */
	Flight,
	/** Arrival (F7): the approach (pilot or AUTO), AUTO's turnaround, the back-in from the docking station; see
	 *  EShipDockPhase. AUTO is only forced after the gate. */
	Docking,
	/** Docked at the destination (Cargo Unload to Payout). Everything at rest. */
	Docked,
	/** Earth launch E1 (Docs/EarthLaunch_Plan.md, "Taxi"): from off-block the ship taxis from the gate along the taxi line
	 *  to the line-up point (the pilot drives, or AUTO). Still no motion of the ship: the airfield moves around it
	 *  (AShipExteriorRoot's Ground layer, from the 2D ground pose GroundX/GroundY/GroundHeadingDeg). Ends in TakeoffRoll
	 *  (lined up) or Ascent (skipped). */
	Taxi,
	/** Earth launch E4 ("Takeoff roll and rotate"): lined up, the throttle up, the roll down the runway centreline (the nose
	 *  wheel holds it), rotate at RotateSpeedMs (the pilot pulls back, or AUTO; late rotate near the runway's end).
	 *  Nose up on the ground (Attitude.Pitch, at most GroundMaxPitchDeg: the tail) until lift-off. Ends in Climb. */
	TakeoffRoll,
	/** Earth launch E4 ("Climb"): off the runway, the nose held in the climb band, AltitudeM rising; the field drops away
	 *  under the ship. Ends in Ascent at ClimbTopAltitudeM (E5 puts the cloud white-out over that moment). */
	Climb
};

/**
 *  The seated pilot's controls, sent to the server about 30 times a second (unreliable). Quantized to bytes on the wire.
 *  Pitch: +1 = pull back (nose up). Yaw: +1 = nose right. Roll: +1 = bank right (right wing down). Throttle: 0..1.
 */
USTRUCT(BlueprintType)
struct FShipPilotInput
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pilot", meta = (ClampMin = "-1", ClampMax = "1"))
	float Pitch = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pilot", meta = (ClampMin = "-1", ClampMax = "1"))
	float Yaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pilot", meta = (ClampMin = "-1", ClampMax = "1"))
	float Roll = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pilot", meta = (ClampMin = "0", ClampMax = "1"))
	float Throttle = 0.0f;

	/** Clamps every axis into range and turns NaN into 0 (server-side validation of a client packet). */
	void Sanitize();

	/** Largest yoke deflection (pitch, yaw or roll), 0..1. */
	float GetYokeMagnitude() const { return FMath::Max3(FMath::Abs(Pitch), FMath::Abs(Yaw), FMath::Abs(Roll)); }

	bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess);
};

template<>
struct TStructOpsTypeTraits<FShipPilotInput> : public TStructOpsTypeTraitsBase2<FShipPilotInput>
{
	enum { WithNetSerializer = true };
};

/**
 *  Felt motion inside the cabin (Docs/ShipFlightDamage_Plan.md, stage F2). Nested in FShipNavTuning::FeltMotion, so it is
 *  per contract on the mission template; the whole FShipNavTuning replicates to clients (camera roll, shake and the
 *  players' drift are worked out on every machine from the replicated nav state and these numbers).
 *
 *  Design call (F2): the felt sideways push follows the bank, "downhill" to the low wing (roll + = right wing down = loose
 *  things slide right), and the camera tilts the same way, so what you see and what slides agree. A real coordinated turn
 *  would cancel it with the outward push of the turn; that outward push is a separate knob (TurnOutwardScale, off).
 *  All PLACEHOLDERS until the first playtest. The headline knobs: MaxBankTiltDeg (how far the cabin tilts), CalmG and
 *  FullSlideG (how forgiving: when crates start to walk), MaxSlideSpeedCmS (how far they go), PlayerDriftCmSPerG (how much
 *  the crew feels it), CameraRollPerTiltDeg and CameraShakeAtFullManoeuvre (how it looks).
 */
USTRUCT(BlueprintType)
struct FShipFeltMotionTuning
{
	GENERATED_BODY()

	// ---- Gravity tilt ("how far the cabin leans") ----

	/** Cabin gravity tilt at full bank (MaxRollDeg), degrees: tilt = roll / MaxRollDeg x this. sin(25) = 0.42 g sideways. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Tilt", meta = (ClampMin = "0", ClampMax = "45", Units = "Degrees"))
	float MaxBankTiltDeg = 25.0f;

	/** Fore/aft tilt per degree of pitch (nose up = things slide aft), capped at MaxBankTiltDeg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Tilt", meta = (ClampMin = "0", ClampMax = "1"))
	float PitchTiltShare = 0.3f;

	/** Outward push of a turn (speed x yaw rate x FeltAccelScale) as a share. 0 = only the bank's downhill (default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Tilt", meta = (ClampMin = "0", ClampMax = "2"))
	float TurnOutwardScale = 0.0f;

	/** While AUTO flies, the felt push is scaled by this (AUTO flies smoothly; pressing AUTO after flying fast does not
	 *  throw the hold forward). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Tilt", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoFeltScale = 0.5f;

	// ---- Loose bodies: crates, the cart, cups, bags (server) ----

	/** Below this felt push (g, horizontal) nothing in the hold is touched (bodies sleep). AUTO flight stays under it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Loose Bodies", meta = (ClampMin = "0", ClampMax = "1"))
	float CalmG = 0.1f;

	/** At this felt push (g) the deck "lets things walk" fully: SlideGripRelief x the body's own friction is added at floor
	 *  level (like the launch rumble). With the defaults a crate (friction 0.8) starts to slide at about 0.31 g, about a
	 *  30 degree bank; the cart (friction 0.1) at CalmG. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Loose Bodies", meta = (ClampMin = "0.01", ClampMax = "2"))
	float FullSlideG = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Loose Bodies", meta = (ClampMin = "0", ClampMax = "1.5"))
	float SlideGripRelief = 0.75f;

	/** Top slide speed (cm/s) along the push; the push fades out over the top 30 % of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Loose Bodies", meta = (ClampMin = "10"))
	float MaxSlideSpeedCmS = 110.0f;

	/** Share of the push applied at the centre of mass (tall things lean and can tip); the rest goes in at floor level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Loose Bodies", meta = (ClampMin = "0", ClampMax = "1"))
	float TipShare = 0.3f;

	/** Knocks on sliding loose bodies count this much harder at full slide (scaled by how hard it slides). 1 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Loose Bodies", meta = (ClampMin = "1", UIMax = "10"))
	float ImpactSpeedScaleAtFullSlide = 3.0f;

	// ---- Players (predicted: a drift added to the player's own input on their machine) ----

	/** Players drift downhill at (felt g - PlayerCalmG) x this (cm/s), up to PlayerMaxDriftCmS. Walking uphill is slower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Players", meta = (ClampMin = "0"))
	float PlayerDriftCmSPerG = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Players", meta = (ClampMin = "0", ClampMax = "1"))
	float PlayerCalmG = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Players", meta = (ClampMin = "0"))
	float PlayerMaxDriftCmS = 100.0f;

	// ---- Passengers (server) ----

	/** Standing passengers stumble downhill when the felt push passes this (g); belted and seated ones hold on. Falls still
	 *  only come from the hard-manoeuvre kick (HardManoeuvreThresholdCmS2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Passengers", meta = (ClampMin = "0"))
	float PassengerSwayG = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Passengers", meta = (ClampMin = "0.5", Units = "Seconds"))
	float PassengerSwayCooldownSeconds = 3.0f;

	// ---- Camera (every machine, cosmetic) ----

	/** Camera roll per degree of cabin tilt, opposite to the tilt (your head stays nearer upright, so the cabin seems to
	 *  lean to the low side). 0.25 = 6 degrees at full bank. Negative flips it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Camera", meta = (UIMin = "-1", UIMax = "1"))
	float CameraRollPerTiltDeg = 0.25f;

	/** The camera roll eases toward its target over about this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Camera", meta = (ClampMin = "0.01", Units = "Seconds"))
	float CameraRollSmoothingSeconds = 0.3f;

	/** Rumble strength at a full manoeuvre (1 = a launch at full burn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Camera", meta = (ClampMin = "0", UIMax = "2"))
	float CameraShakeAtFullManoeuvre = 0.5f;

	/** Manoeuvre level (0..1, the largest of the rates below) under which there is no shake. AUTO corrections stay under. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Camera", meta = (ClampMin = "0", ClampMax = "0.95"))
	float ShakeDeadZone = 0.3f;

	/** A full manoeuvre: roll rate (deg/s), pitch or yaw rate (deg/s), or felt fore/aft push (cm/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Camera", meta = (ClampMin = "1"))
	float ShakeFullRollRateDegS = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Camera", meta = (ClampMin = "1"))
	float ShakeFullTurnRateDegS = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Camera", meta = (ClampMin = "1"))
	float ShakeFullLongitudinalCmS2 = 300.0f;

	// ---- Scripted full roll (debug prototype NavRoll; see Docs/ShipFlightDamage_Plan.md, F2) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Full Roll", meta = (ClampMin = "2", Units = "Seconds"))
	float ScriptedRollSeconds = 8.0f;

	/** Loose bodies falling around the cabin during a roll are capped at this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion|Full Roll", meta = (ClampMin = "50"))
	float ScriptedRollMaxBodySpeedCmS = 600.0f;

	void Sanitize();
};

/**
 *  Earth launch E1 taxi knobs (Docs/EarthLaunch_Plan.md, "Taxi"). Nested in FShipNavTuning::Taxi (per contract on the
 *  mission template). A kinematic bicycle on the 2D field (not Chaos): the mains are the rear axle, the nose wheel steers.
 *  All PLACEHOLDERS until the first playtest. Headline feel knobs: MaxSpeedMs and SpeedResponseSeconds (how heavy),
 *  MinTurnRadiusM and MaxLateralG (how tight she turns, wider when fast), BrakeDecelMs2 (how hard the brake bites),
 *  NoseWheelRateDegS (how lazy the steering is), AutoSpeedMs (how slow AUTO is).
 */
USTRUCT(BlueprintType)
struct FShipTaxiTuning
{
	GENERATED_BODY()

	/** Launch starts with a taxi when the level has a ground layer (ShipExterior_Ground actors or an ATaxiRoute). Off =
	 *  straight to Ascent as before E1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi")
	bool bGroundLaunch = true;

	/** Speed at full throttle (m/s): fast for a taxi, it is a cheap airline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "1", Units = "MetersPerSecond"))
	float MaxSpeedMs = 15.0f;

	/** Speed at idle throttle (m/s): she creeps unless braked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float IdleCreepMs = 2.0f;

	/** Time constant of the speed following the throttle (s), capped by the two rates below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "0.1", Units = "Seconds"))
	float SpeedResponseSeconds = 3.0f;

	/** Most speed gained per second (m/s^2) and lost per second rolling at idle (m/s^2, no brake). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float MaxAccelMs2 = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float CoastDecelMs2 = 1.0f;

	/** Full brake (m/s^2). The pilot brakes with the throttle at zero and the yoke pulled back (brake = pull past
	 *  BrakeYokePull, full at full pull). 3 = 0.31 g: hard braking throws loose things forward (E3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float BrakeDecelMs2 = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "0", ClampMax = "0.95"))
	float BrakeYokePull = 0.3f;

	/** How fast the real throttle follows the lever (fraction per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Speed", meta = (ClampMin = "0.05"))
	float ThrottleSlewPerSecond = 0.8f;

	/** Nose wheel to main gear (m): the E2 gear, nose HF X 19 m, mains HF X 9 m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Steering", meta = (ClampMin = "1", Units = "Meters"))
	float WheelbaseM = 10.0f;

	/** Tightest turn (m, measured at the mains) at walking pace: the nose wheel's full lock is atan(Wheelbase / this). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Steering", meta = (ClampMin = "2", Units = "Meters"))
	float MinTurnRadiusM = 16.0f;

	/** Faster, the lock is limited so the turn's sideways push stays under this (g): the turn radius is at least
	 *  speed^2 / (this x 9.8). 0.3 g at 15 m/s = 77 m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Steering", meta = (ClampMin = "0.02", ClampMax = "1"))
	float MaxLateralG = 0.3f;

	/** How fast the nose wheel turns toward the yoke (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Steering", meta = (ClampMin = "1"))
	float NoseWheelRateDegS = 30.0f;

	/** AUTO taxi: cruising speed on the straights (m/s), the sideways push it allows in turns (g, under FeltMotion.CalmG
	 *  so AUTO never wakes the hold), its gentle braking (m/s^2) for turns and the stop, and how hard it pulls the nose wheel
	 *  back onto the line (Stanley gain, 1/s). AutoSpeedMs 6 (about 85 s for the E2 line) leaves a human pilot at full
	 *  throttle something to win (Docs/Economy.md item 96). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Auto", meta = (ClampMin = "0.5", Units = "MetersPerSecond"))
	float AutoSpeedMs = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Auto", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float AutoLateralG = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Auto", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float AutoDecelMs2 = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Auto", meta = (ClampMin = "0"))
	float AutoLineGain = 1.2f;

	/** AUTO rejoin: further than this off the line (m), or facing more than 60 deg off it, AUTO drives (at most
	 *  AutoRejoinSpeedMs) to a point on the line ahead of the ship's furthest progress, turning around if it must, then
	 *  follows the line again. It never heads for a point behind that progress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Auto", meta = (ClampMin = "1", Units = "Meters"))
	float AutoRejoinCrossM = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Auto", meta = (ClampMin = "0.5", Units = "MetersPerSecond"))
	float AutoRejoinSpeedMs = 4.0f;

	/** Nobody steering (AUTO off, the yoke centred and the lever at idle, or no pilot input) this far off the line (m): the
	 *  nose wheel centres and the idle creep stops, so a ship left alone does not wander off across the field. Touching
	 *  the yoke or the lever lets her roll again. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Steering", meta = (ClampMin = "0", Units = "Meters"))
	float StrayHoldCrossM = 30.0f;

	/** Lined up (taxi done, on to Ascent): the nose wheel within this of the line's end (m, along and across) and the
	 *  heading within this (deg) of the runway, stopped (under LineUpMaxSpeedMs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Line Up", meta = (ClampMin = "0.5", Units = "Meters"))
	float LineUpToleranceM = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Line Up", meta = (ClampMin = "0.5", ClampMax = "45"))
	float LineUpToleranceDeg = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Line Up", meta = (ClampMin = "0.1", Units = "MetersPerSecond"))
	float LineUpMaxSpeedMs = 1.0f;

	/** Safety net: after this long in Taxi AUTO takes over for good (logged), so a launch always ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Line Up", meta = (ClampMin = "10", Units = "Seconds"))
	float BackstopSeconds = 240.0f;

	// ---- Earth launch E3: the hold short, grass, edge posts, felt motion on the ground ----

	/** The hold-short bar: stopped (under LineUpMaxSpeedMs) with the nose wheel within this before the bar (m) counts as
	 *  holding short (ETaxiEvent::StoppedAtHoldShort, launch step HoldShort). AUTO stops HoldShortAutoGapM before it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Hold Short", meta = (ClampMin = "1", Units = "Meters"))
	float HoldShortStopWindowM = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Hold Short", meta = (ClampMin = "0", Units = "Meters"))
	float HoldShortAutoGapM = 1.0f;

	/** Off the tarmac: the top speed on grass (m/s; the throttle above it only rumbles), the drag that slows her to it, and
	 *  the bumps (a small random kick on every loose body every GrassBumpSeconds, KickAllLoose, cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Grass", meta = (ClampMin = "0.5", Units = "MetersPerSecond"))
	float GrassMaxSpeedMs = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Grass", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float GrassDecelMs2 = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Grass", meta = (ClampMin = "0.1", Units = "Seconds"))
	float GrassBumpSeconds = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Grass", meta = (ClampMin = "0"))
	float GrassBumpKickCmS = 25.0f;

	/** An edge post is knocked over when a wheel passes within this of it (m, 2D in the field frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Grass", meta = (ClampMin = "0.1", Units = "Meters"))
	float EdgePostHitRadiusM = 1.2f;

	/** Felt motion on the ground: the ground's fore/aft and sideways acceleration pushes loose bodies (x this, through the
	 *  same path as flight: the volume lets everything sleep under FeltMotion.CalmG, so AUTO's gentle taxi moves nothing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Felt Motion", meta = (ClampMin = "0"))
	float GroundFeltScale = 1.0f;

	/** Tarmac seams: a tiny camera tick on every screen (AShipInteriorVolume::PlayCameraJolt, 1 = a full launch jolt) every
	 *  SeamSpacingM driven on the tarmac, so speed reads in the cabin. Loose bodies are not touched (they stay asleep).
	 *  0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Felt Motion", meta = (ClampMin = "1", Units = "Meters"))
	float SeamSpacingM = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Felt Motion", meta = (ClampMin = "0"))
	float SeamJolt = 0.12f;

	/** A turn taken hard (sideways push over this, g) is a hard manoeuvre: one KickAllLoose outward (FeltKickSeconds, capped
	 *  at FeltKickMaxCmS), re-armed under 70 % of it. AUTO never kicks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi|Felt Motion", meta = (ClampMin = "0.01"))
	float TurnKickG = 0.22f;

	void Sanitize();
};

/** Earth launch E3: what happened on the taxi (server; UShipNavComponent::OnTaxiEvent). New values go at the end. */
UENUM(BlueprintType)
enum class ETaxiEvent : uint8
{
	/** A wheel left the tarmac (Index -1). Once per excursion; LeftGrass when all wheels are back on it. */
	EnteredGrass,
	LeftGrass,
	/** A wheel ran over an edge post: Index = the post (AShipExteriorRoot's edge post order, the same on every machine).
	 *  Once per post per mission. */
	HitEdgePost,
	/** Stopped with the nose wheel just before the hold-short bar (HoldShortStopWindowM) without clearance (Index -1).
	 *  Once per taxi. */
	StoppedAtHoldShort,
	/** The nose wheel passed the bar: Index 1 = cleared (SetTakeoffClearance), 0 = not cleared by the pilot (a runway
	 *  incursion), 2 = not cleared under AUTO (an overrun: AUTO took over too late to stop, even at full brake; no fee).
	 *  Once per taxi. */
	CrossedHoldShort,
	/** Lined up on the runway, stopped: the taxi ends now (Index -1); the THROTTLE UP lamp. */
	LinedUp,

	// ---- Earth launch E4: the takeoff roll and the climb (same delegate; Index -1 unless said) ----

	/** The throttle went up on the runway: the roll starts (the engines spool). Re-timed consequences hang off this: the
	 *  cart kick at +2 s, the open door sliding things out. Once per launch. */
	RollStarted,
	/** Rotate speed reached: the ROTATE lamp. Once. */
	RotateSpeed,
	/** The nose came up. Index 1 = in time (the pilot or AUTO), 0 = the late rotate (AUTO yanked her off near the runway's
	 *  end: the big jolt, "Rough rotation"). Once. */
	Rotated,
	/** The wheels left the runway: the climb starts. Once. */
	LiftOff,
	/** The landing gear is up (the clunk). Once. */
	GearUp,
	/** Too steep in the climb: Index 1 = the stall starts (buzzer, shudder, the nose drops), 0 = it is over. */
	Stall
};

/**
 *  Earth launch E4: the takeoff roll, rotate and the climb (Docs/EarthLaunch_Plan.md). The runway is real scale; the climb
 *  is scenery, so its numbers are tuned for the look (the field drops 1.5 km in about 12 s on AUTO), and the felt push is
 *  its own design value (not the kinematic acceleration, which would throw everything). PLACEHOLDERS until playtest.
 */
USTRUCT(BlueprintType)
struct FShipTakeoffTuning
{
	GENERATED_BODY()

	/** The roll: the engines spool to full over about 1 / ThrottleSlewPerSecond s, then she accelerates at RollAccelMs2 x
	 *  throttle (m/s^2). With the lever down she coasts at CoastDecelMs2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Roll", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float RollAccelMs2 = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Roll", meta = (ClampMin = "0.05"))
	float ThrottleSlewPerSecond = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Roll", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float CoastDecelMs2 = 1.5f;

	/** AUTO pushes the throttle up this long after lining up (s). A pilot who never does: AUTO takes the roll after
	 *  RollWaitSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Roll", meta = (ClampMin = "0", Units = "Seconds"))
	float AutoRollDelaySeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Roll", meta = (ClampMin = "5", Units = "Seconds"))
	float RollWaitSeconds = 30.0f;

	/** The felt push aft on the roll (g, x throttle): the old Launch push (the shake's AftAccelG 0.35). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Roll", meta = (ClampMin = "0", UIMax = "1"))
	float RollFeltAftG = 0.35f;

	/** The cabin shake on the roll and in the climb (x the volume's LaunchShakeTuning intensity, its jolts and camera; its
	 *  own aft push is off: RollFeltAftG is the push). x SetLaunchRoughness (the gyro). The booster's shake replaces it at
	 *  Ascent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Roll", meta = (ClampMin = "0", UIMax = "2"))
	float RollShakeIntensity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "0", UIMax = "2"))
	float ClimbShakeIntensity = 0.4f;

	/** Rotate: the ROTATE lamp at RotateSpeedMs; pulling back lifts the nose at up to RotatePitchRateDegS (AUTO at
	 *  AutoRotatePitchRateDegS), at most GroundMaxPitchDeg on the wheels (the tail strikes at about 12); she lifts off at
	 *  LiftOffPitchDeg. Pulling back slower than RotateSpeedMs x 0.9 does nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "10", Units = "MetersPerSecond"))
	float RotateSpeedMs = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "0.5"))
	float RotatePitchRateDegS = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "0.5"))
	float AutoRotatePitchRateDegS = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "1", ClampMax = "11.5"))
	float GroundMaxPitchDeg = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "1", ClampMax = "11"))
	float LiftOffPitchDeg = 7.0f;

	/** Late rotate: not off the ground with this much runway left (m): AUTO takes the controls for good and yanks the
	 *  nose up at LateRotatePitchRateDegS, with one big KickAllLoose (aft and up, cm/s) and a camera jolt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "50", Units = "Meters"))
	float LateRotateRunwayM = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "1"))
	float LateRotatePitchRateDegS = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Rotate", meta = (ClampMin = "0"))
	float LateRotateKickCmS = 120.0f;

	/** The climb: the nose in the band (deg) climbs best; AUTO flies ClimbAutoPitchDeg. Over the band the speed bleeds
	 *  (ClimbSteepDecelMs2) and the cabin shudders; over it by StallMarginDeg she stalls: the nose drops by itself at
	 *  StallDropDegS until back in the band. The pilot moves the nose at up to ClimbPitchRateDegS; it never goes under
	 *  ClimbMinPitchDeg. Roll and yaw are locked (the field is scenery). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "5", ClampMax = "60"))
	float ClimbBandMinDeg = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "5", ClampMax = "60"))
	float ClimbBandMaxDeg = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "5", ClampMax = "60"))
	float ClimbAutoPitchDeg = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "0.5"))
	float ClimbPitchRateDegS = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "0", ClampMax = "30"))
	float ClimbMinPitchDeg = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "1"))
	float StallMarginDeg = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "1"))
	float StallDropDegS = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "0", Units = "MetersPerSecondSquared"))
	float ClimbSteepDecelMs2 = 20.0f;

	/** The climb's speed: + ClimbAccelMs2 x throttle (scenery numbers: 1.5 km in about 12 s), at most ClimbMaxSpeedMs.
	 *  The altitude rises at speed x sin(pitch); the field slides back at speed x cos(pitch). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "0", Units = "MetersPerSecondSquared"))
	float ClimbAccelMs2 = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "50", Units = "MetersPerSecond"))
	float ClimbMaxSpeedMs = 450.0f;

	/** The launch step Punch from this altitude (m: the cloud deck, E5's white-out), and Ascent at ClimbTopAltitudeM. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "50", Units = "Meters"))
	float ClimbPunchAltitudeM = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "100", Units = "Meters"))
	float ClimbTopAltitudeM = 1500.0f;

	/** Earth launch E5: the booster's kick (gameplay's Launch shake) comes this long after Ascent (s): the white-out peaks
	 *  at Ascent and clears in about 1.25 s, so the bang lands as the window clears (the sky's Booster key, R+14). Gameplay
	 *  reads it (ULaunchSequenceComponent) to delay StartLaunchShake after a climb (UShipNavComponent::GetLegInfo()
	 *  .bAscentFromClimb); without a climb the shake starts at once, as before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "0", UIMax = "5", Units = "Seconds"))
	float BoosterDelaySeconds = 1.25f;

	/** Not at the top this long after lift-off (s): AUTO takes the climb for good. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Climb", meta = (ClampMin = "5", Units = "Seconds"))
	float ClimbBackstopSeconds = 40.0f;

	/** The cabin in the climb: a steady push aft (g, x throttle) and the floor tilt (pitch x FloorTiltShare, at most
	 *  MaxFloorTiltDeg; crates and bags slide aft). The roll's nose-up on the wheels tilts it the same way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Felt Motion", meta = (ClampMin = "0", UIMax = "1"))
	float ClimbFeltAftG = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Felt Motion", meta = (ClampMin = "0", ClampMax = "1"))
	float FloorTiltShare = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Felt Motion", meta = (ClampMin = "0", ClampMax = "30"))
	float MaxFloorTiltDeg = 15.0f;

	/** The gear folds up between these altitudes (m; every machine draws it from the replicated altitude); the clunk at
	 *  the top (a camera jolt, a small vertical rattle: under Kick strength 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Gear", meta = (ClampMin = "0", Units = "Meters"))
	float GearUpStartAltitudeM = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Gear", meta = (ClampMin = "1", Units = "Meters"))
	float GearUpEndAltitudeM = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff|Gear", meta = (ClampMin = "0"))
	float GearClunkJolt = 0.6f;

	void Sanitize();
};

/**
 *  Designer knobs for the nav sim (Docs/ShipFlightDamage_Plan.md, section 2, F1). Arcade, heavy 1960s shuttle: slow
 *  response hides the ping. Lives on UMissionTemplate::FlightTuning (per contract); without a template asset the
 *  defaults below are used. Distances in nav metres (the exterior draws them at AShipExteriorRoot::NavToWorldScale).
 *  All PLACEHOLDERS until the first playtest.
 */
USTRUCT(BlueprintType)
struct FShipNavTuning
{
	GENERATED_BODY()

	// ---- Speed and throttle ("how heavy the ship is") ----

	/** AUTO's cruise speed (m/s). The leg is AutoCruiseSpeed x the Cruise phase's AutoAdvanceSeconds long, so a flight on
	 *  AUTO takes exactly today's Cruise time (45 s cargo, 120 s passenger). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "1", Units = "MetersPerSecond"))
	float AutoCruiseSpeedMs = 120.0f;

	/** Speed at full throttle (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "1", Units = "MetersPerSecond"))
	float MaxSpeedMs = 200.0f;

	/** Speed at zero throttle (m/s): the ship coasts, it never stops in a lane (so a flight always ends). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float MinSpeedMs = 40.0f;

	/** Time constant of the speed following the throttle (s). Bigger = heavier ship (thrust vs mass). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0.1", Units = "Seconds"))
	float SpeedResponseSeconds = 4.0f;

	/** How fast the real throttle follows the lever (fraction per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0.05"))
	float ThrottleSlewPerSecond = 0.6f;

	/** Launch: time constant of the climb to AutoCruiseSpeed (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0.1", Units = "Seconds"))
	float LaunchSpeedResponseSeconds = 3.0f;

	// ---- Attitude ("how the yoke feels") ----

	/** Full-yoke turn rates (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "0"))
	float MaxPitchRateDegS = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "0"))
	float MaxYawRateDegS = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "0"))
	float MaxRollRateDegS = 20.0f;

	/** Extra yaw rate from banking (deg/s at 90 degrees of bank; sin(roll) x this): bank to turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "0"))
	float BankTurnDegS = 8.0f;

	/** Time constant of the turn rates following the yoke (s). The main "heaviness" knob; also hides the ping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "0.05", Units = "Seconds"))
	float AttitudeResponseSeconds = 0.9f;

	/** Attitude limits (deg). Roll stays well short of a full roll (full rolls are scripted events, later). Yaw is the
	 *  heading off the route. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "1", ClampMax = "80"))
	float MaxPitchDeg = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "1", ClampMax = "80"))
	float MaxRollDeg = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "1", ClampMax = "80"))
	float MaxYawOffRouteDeg = 50.0f;

	/** Hands off the yoke: bank and pitch ease back toward level by this much per second (fraction of the angle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "0", UIMax = "2"))
	float RollSelfLevelPerSecond = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attitude", meta = (ClampMin = "0", UIMax = "2"))
	float PitchSelfLevelPerSecond = 0.1f;

	// ---- Wobble and drift ("how much the ship fights you") ----

	/** Random wandering of the turn rates (deg/s at full wobble), while not on AUTO. 0 = rock steady. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wobble", meta = (ClampMin = "0", UIMax = "5"))
	float WobbleDegS = 1.2f;

	/** A steady yaw pull (deg/s, random side per mission) so an unattended ship always drifts off the lane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wobble", meta = (ClampMin = "0", UIMax = "3"))
	float DriftBiasDegS = 0.4f;

	/** How much of the wobble AUTO lets through (0 = the gyro holds it dead steady). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wobble", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoWobbleScale = 0.0f;

	// ---- The flight lane ("how forgiving the lane is") ----

	/** Half width and half height of the lane (m). Past them the soft wall pushes back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lane", meta = (ClampMin = "5"))
	float LaneHalfWidthM = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lane", meta = (ClampMin = "5"))
	float LaneHalfHeightM = 80.0f;

	/** Soft wall: push back speed per metre past the edge (1/s), capped at LaneWallMaxPushMs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lane", meta = (ClampMin = "0"))
	float LaneWallStiffness = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lane", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float LaneWallMaxPushMs = 25.0f;

	/** The wall also turns the nose back toward the lane (deg/s per second while in it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lane", meta = (ClampMin = "0"))
	float LaneWallTurnBackDegS2 = 6.0f;

	/** Never further past the edge than this (m): a hard stop behind the soft wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lane", meta = (ClampMin = "0"))
	float LaneWallHardMarginM = 30.0f;

	/** Hitting the wall faster than this (m/s, sideways) is a bump: a shake and a kick to everything loose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lane", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float LaneWallBumpMinSpeedMs = 3.0f;

	// ---- AUTO ----

	/** AUTO steers back to the lane centre with at most this heading (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto", meta = (ClampMin = "0", ClampMax = "45"))
	float AutoMaxCorrectionDeg = 12.0f;

	/** AUTO never moves the yoke further than this (0..1): it flies gently and never sets off a hard-turn kick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto", meta = (ClampMin = "0.05", ClampMax = "1"))
	float AutoMaxYoke = 0.5f;

	/** Moving the yoke past this (0..1) while AUTO is on switches AUTO off (the pilot takes over). 1+ = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto", meta = (ClampMin = "0.05"))
	float AutoDisengageYoke = 0.35f;

	/** Safety net: Cruise ends anyway after this many times the AUTO leg time (logged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto", meta = (ClampMin = "1.5"))
	float LegBackstopMultiplier = 4.0f;

	// ---- Fuel (the dial; not billed yet: Refuel still uses its ArrivalFuelPercent) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent"))
	float StartFuelPercent = 100.0f;

	/** Burnt by the launch climb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent"))
	float LaunchFuelPercent = 40.0f;

	/** Burnt by a leg flown at AUTO speed (any leg length). Faster costs more per km (burn rate ~ speed cubed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent"))
	float LegFuelPercentOnAuto = 35.0f;

	/** Extra burn per second at full yoke (manoeuvring thrusters). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	float ManoeuvreFuelPercentPerSecond = 0.05f;

	/** Off the Cruise leg (the Boarding-pass Check, In-flight Events, the docking approach) flying at AUTO speed or slower
	 *  is free; speed above it costs the leg's planned rate (LegFuelPercentOnAuto / the template's Cruise seconds) x
	 *  ((speed / AUTO speed)^3 - 1) x this. Design call (coordinator, 22 Dec 2026): a whole 60 s Check at full throttle
	 *  costs about 15 % of the tank with a 120 s leg (0.24 gives 15.2 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	float OffLegOverspeedBurnScale = 0.24f;

	/** ...and never more than this per minute off the leg, whatever the leg's rate (a short leg has a high rate): a 60 s
	 *  Check at full throttle costs 20 % at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0", Units = "Percent"))
	float OffLegMaxBurnPercentPerMinute = 20.0f;

	/** A dry tank in the docking approach: the depot's tug tows her to the gate and backs her in (TUG HAS CONTROL), and
	 *  the statement gets "Towed in: out of fuel" under Consequences. Matches the F6c tug fetch (400); economy-designer
	 *  to confirm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	int32 OutOfFuelTowFee = 400;

	/** Out of fuel (design call, 16 Dec 2026): the thrust stops and the ship coasts, slowing toward MinSpeedMs (so a flight
	 *  still ends) at most this fast (m/s^2). Kept gentle so the felt fore/aft push stays under FeltMotion.CalmG: it is
	 *  also capped at 0.8 x CalmG in the cabin (GetOutOfFuelCoastDecelMs2). With the defaults 3 m/s^2 is 0.05 g felt
	 *  (0.02 g on AUTO): the hold stays asleep, nobody drifts; 120 m/s to 40 m/s takes about 30 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0.1", Units = "MetersPerSecondSquared"))
	float OutOfFuelCoastDecelMs2 = 3.0f;

	/** The dry-tank coast deceleration in use (m/s^2): OutOfFuelCoastDecelMs2, never so fast that the cabin feels more
	 *  than 0.8 x CalmG. Any side. */
	float GetOutOfFuelCoastDecelMs2() const;

	// ---- Felt motion (F1 minimum; F2 does the full job) ----

	/** Felt acceleration inside the cabin (cm/s^2) per m/s^2 of nav acceleration. Full-yoke turn at 120 m/s is about
	 *  12.6 m/s^2 of nav acceleration, so 15 makes it about 0.19 g inside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float FeltAccelScale = 15.0f;

	/** A sideways felt push (ship frame, cm/s^2: the bank tilt, plus any turn push) above this kicks every loose body along
	 *  the felt push once (a near-full bank). AUTO never kicks. Kicks are AShipInteriorVolume::KickAllLoose (unbelted
	 *  seated passengers are thrown, standing ones may fall). F1 had 170 on the turn push alone; F2's bank tilt reaches 410
	 *  at full bank, so 300 = about a 30 degree bank. 0 = banking never kicks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float HardManoeuvreThresholdCmS2 = 300.0f;

	/** Design call (16 Dec 2026): the fore/aft felt push (throttle and pitch) has its own, much higher kick threshold
	 *  (cm/s^2), so a throttle chop alone does not throw the cabin; only an extreme slam does. Full throttle to idle in one
	 *  go peaks at about 490 with the default speed model (cruise to idle about 270). Either axis past its own threshold
	 *  kicks (re-armed when both are back under 70 %). 0 = throttle never kicks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float HardManoeuvreForeAftThresholdCmS2 = 450.0f;

	/** Kick size per felt acceleration (s): kick cm/s = felt cm/s^2 x this, capped at FeltKickMaxCmS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float FeltKickSeconds = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float FeltKickMaxCmS = 60.0f;

	/** Lane wall bump kick: cm/s per m/s of sideways speed into the wall, between the min and max. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float WallBumpKickCmSPerMs = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float WallBumpMinKickCmS = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float WallBumpMaxKickCmS = 90.0f;

	/** Camera jolt while scraping along the wall (1 = a launch jolt), every WallScrapeJoltSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float WallScrapeJolt = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0.1", Units = "Seconds"))
	float WallScrapeJoltSeconds = 0.6f;

	/** No two kicks closer than this (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0.1", Units = "Seconds"))
	float KickCooldownSeconds = 1.5f;

	/** F2: continuous felt motion (gravity tilt, sliding, players, passengers, camera, the full-roll prototype). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion")
	FShipFeltMotionTuning FeltMotion;

	/** F7: docking from the docking station (the approach gate, the turnaround, the back-in, contact, AUTO's attempts). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking")
	FShipDockingFlightTuning Docking;

	/** F7a: damage changes flying (a pulling pod, the engine cap and cough, AUTO's weave). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage")
	FShipFlyDamageTuning FlyDamage;

	/** Earth launch E1: the taxi from the gate to the runway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi")
	FShipTaxiTuning Taxi;

	/** Earth launch E4: the takeoff roll, rotate and the climb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Takeoff")
	FShipTakeoffTuning Takeoff;

	/** Clamps every axis to a sane range (bad asset values). */
	void Sanitize();
};

struct FShipNavNetState;

/** What the cabin feels from one nav state (any side; see ComputeShipFeltSample). Not replicated: worked out locally. */
struct FShipFeltSample
{
	/** Push on loose things, ship frame (X nose, Y right, Z up), cm/s^2. Z is always 0 (no vertical felt push). */
	FVector PushShipCmS2 = FVector::ZeroVector;

	/** Cabin gravity tilt (deg): + toward the right wing (roll), + toward the tail (pitch, nose up). */
	float BankTiltDeg = 0.0f;
	float PitchTiltDeg = 0.0f;

	/** 0..1+: how hard the ship is manoeuvring (rates and throttle), for the camera shake. */
	float ManoeuvreLevel = 0.0f;
};

/**
 *  Any side: the felt motion of a nav state. Only in Flight (the launch and docking have their own shakes). The fore/aft
 *  part comes from the speed model (target speed of the current throttle vs speed), so the server's sim and a client's
 *  interpolated state give the same answer; on schedule it is 0.
 */
TOTHEMOON_API FShipFeltSample ComputeShipFeltSample(const FShipNavNetState& State, const FShipNavTuning& Tuning);

/** Any side: the tank is dry (fuel under 0.01 %, so an interpolated client state agrees with the server's). */
TOTHEMOON_API bool IsShipFuelDry(const FShipNavNetState& State);

/**
 *  Any side: the speed model's fore/aft acceleration (m/s^2) of a state flying free (not on the AUTO rail). With fuel:
 *  (the throttle's target speed - speed) / SpeedResponseSeconds. Dry: the coast toward MinSpeedMs, the same law capped at
 *  GetOutOfFuelCoastDecelMs2 (thrust off, gentle). The server sim steps the speed with it and ComputeShipFeltSample turns
 *  it into the felt fore/aft push, so both always agree.
 */
TOTHEMOON_API float ComputeShipSpeedChangeMs2(const FShipNavNetState& State, const FShipNavTuning& Tuning);

/** Any side: the speed at zero throttle for State: MinSpeedMs, or 0 in the docking approach (F7: station-keeping). */
TOTHEMOON_API float GetShipMinSpeedMs(const FShipNavNetState& State, const FShipNavTuning& Tuning);

/** The scripted full roll (debug prototype NavRoll, F2). Replicated; every machine works out the angle from server time. */
USTRUCT()
struct FShipScriptedRollState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bActive = false;

	UPROPERTY()
	double StartServerTime = 0.0;

	UPROPERTY()
	float DurationSeconds = 8.0f;

	/** +1 = roll right (right wing goes down first), -1 = left. */
	UPROPERTY()
	int8 Direction = 1;

	/** Bumped per roll (logs, one-shot reactions). */
	UPROPERTY()
	uint8 Serial = 0;

	/** Roll angle (deg, 0..360 x Direction) at server time Now, eased in and out; false when not rolling at Now. */
	bool GetAngleDeg(double Now, float& OutDeg) const;
};

/**
 *  The replicated nav state: one compact snapshot per sim step (30 Hz), quantized on the wire to about 45 bytes.
 *  Route frame: X along the route (Distance), Y right (Lateral), Z up (Vertical); metres. Attitude: pitch + = nose up,
 *  yaw + = nose right of the route, roll + = right wing down (UE FRotator conventions).
 */
USTRUCT(BlueprintType)
struct FShipNavNetState
{
	GENERATED_BODY()

	/** Server world time of this snapshot (s). Clients interpolate on it. */
	UPROPERTY()
	double ServerTime = 0.0;

	/** Metres along the route from the home pad. */
	UPROPERTY()
	float Distance = 0.0f;

	/** Offset in the flight lane (m): + right, + up. 5 cm steps on the wire. */
	UPROPERTY()
	float Lateral = 0.0f;

	UPROPERTY()
	float Vertical = 0.0f;

	/** Forward speed along the nose (m/s). */
	UPROPERTY()
	float Speed = 0.0f;

	UPROPERTY()
	FRotator Attitude = FRotator::ZeroRotator;

	/** Turn rates (deg/s). */
	UPROPERTY()
	float PitchRate = 0.0f;

	UPROPERTY()
	float YawRate = 0.0f;

	UPROPERTY()
	float RollRate = 0.0f;

	/** Real throttle (0..1) and the lever's position (0..1, what the pilot or AUTO set). */
	UPROPERTY()
	float Throttle = 0.0f;

	UPROPERTY()
	float ThrottleLever = 0.0f;

	/** Yoke position (-1..1) for the cockpit animation: the pilot's input, or AUTO's. */
	UPROPERTY()
	float YokePitch = 0.0f;

	UPROPERTY()
	float YokeYaw = 0.0f;

	UPROPERTY()
	float YokeRoll = 0.0f;

	UPROPERTY()
	float FuelPercent = 100.0f;

	UPROPERTY()
	EShipNavMode Mode = EShipNavMode::Parked;

	UPROPERTY()
	bool bAutopilot = true;

	/** AUTO is on and flying today's exact schedule (the whole leg on AUTO): Distance is on rails. */
	UPROPERTY()
	bool bOnSchedule = false;

	/** Touching a lane wall right now. */
	UPROPERTY()
	bool bInLaneWall = false;

	/** Bumped at every lane wall bump (for client-side sounds later). */
	UPROPERTY()
	uint8 WallBumpCount = 0;

	/** Bumped when the state jumps (mission reset, docked at once): clients snap instead of interpolating across it. */
	UPROPERTY()
	uint8 SnapCount = 0;

	// ---- F7 docking (on the wire only in Mode Docking; Lateral, Vertical and Speed are sent full precision then) ----

	UPROPERTY()
	EShipDockPhase DockPhase = EShipDockPhase::None;

	UPROPERTY()
	EShipDockController DockController = EShipDockController::None;

	/** Closing speed toward the berth (m/s, + = in). */
	UPROPERTY()
	float DockClosingMs = 0.0f;

	/** The docking station's stick (-1..1, operator frame) and lever (m/s closing), whoever moves them (person or AUTO). */
	UPROPERTY()
	float DockStickRight = 0.0f;

	UPROPERTY()
	float DockStickUp = 0.0f;

	UPROPERTY()
	float DockLeverMs = 0.0f;

	/** The back-in's sideways velocity (m/s, operator frame): the start point of the operator's local prediction. */
	UPROPERTY()
	float DockLatVelMs = 0.0f;

	UPROPERTY()
	float DockVertVelMs = 0.0f;

	/** The RCS is coughing right now (engine bay Holed). */
	UPROPERTY()
	bool bDockCough = false;

	// ---- Earth launch E1: the ground pose (on the wire whenever it is not all zero; about 11 bytes) ----

	/** Where the main gear is on the airfield (m, field frame: origin = the mains parked at the gate, +X the nose at the
	 *  gate, +Y its right) and the heading (deg, + = right of the gate heading, -180..180). Full floats on the wire (the
	 *  runway is 1.6 km long). */
	UPROPERTY()
	float GroundX = 0.0f;

	UPROPERTY()
	float GroundY = 0.0f;

	UPROPERTY()
	float GroundHeadingDeg = 0.0f;

	/** The nose wheel's angle (deg, + = right), for the gear animation and the yoke. */
	UPROPERTY()
	float NoseWheelDeg = 0.0f;

	/** The taxi brake (0..1). */
	UPROPERTY()
	float TaxiBrake = 0.0f;

	/** Earth launch E3: a wheel is on the grass (rumble, the course ball). Rides in the flags byte. */
	UPROPERTY()
	bool bOnGrass = false;

	/** Earth launch E4: the main gear's height over the runway (m; the climb). In the ground block (0.05 m steps, to 3.2 km).
	 *  The nose-up is Attitude.Pitch. */
	UPROPERTY()
	float AltitudeM = 0.0f;

	bool HasGroundPose() const { return GroundX != 0.0f || GroundY != 0.0f || GroundHeadingDeg != 0.0f || AltitudeM != 0.0f; }

	/** Earth launch: on the ground or climbing off it (the field is drawn around the ship). */
	bool IsGroundLaunchMode() const { return Mode == EShipNavMode::Taxi || Mode == EShipNavMode::TakeoffRoll || Mode == EShipNavMode::Climb; }

	bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess);

	/** Any side: interpolates two snapshots (attitude by quaternion). Discrete fields come from the nearer one. */
	static FShipNavNetState Interpolate(const FShipNavNetState& A, const FShipNavNetState& B, float Alpha);

	/** Any side: moves the state Seconds ahead along its velocity and turn rates (short extrapolation only). */
	FShipNavNetState Extrapolated(float Seconds) const;

	/** Route-frame velocity (m/s): the nose direction (pitch, yaw) x Speed. */
	FVector GetRouteVelocity() const;
};

template<>
struct TStructOpsTypeTraits<FShipNavNetState> : public TStructOpsTypeTraitsBase2<FShipNavNetState>
{
	enum { WithNetSerializer = true };
};

/** The current leg (changes a few times per mission). Replicated as one struct. */
USTRUCT(BlueprintType)
struct FShipNavLegInfo
{
	GENERATED_BODY()

	/** Route distance where Cruise started (m) and the leg length (m). Arrival distance = LegStart + LegLength. */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float LegStartDistance = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float LegLength = 0.0f;

	/** The AUTO leg time (the Cruise entry's AutoAdvanceSeconds) and when the leg started (server world time). */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float LegSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	double LegStartServerTime = 0.0;

	/** When the leg ended (server world time; 0 while it runs or before one). The time behind the AUTO schedule is
	 *  LegEndServerTime - LegStartServerTime - LegSeconds: measured here, not at Arrival, it leaves out the phases in
	 *  between (In-flight Events' 1 s) and the docking. */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	double LegEndServerTime = 0.0;

	/** A leg is running and reaching its end ends Cruise (the nav state took over the director's auto-advance). */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	bool bLegActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	bool bLegEndsCruise = false;

	/** Route distance where the ship stops at the destination (m): the destination model sits here. */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float DockDistance = 0.0f;

	/** Earth launch E5: when the nav entered Ascent this mission (server world time; 0 before), and whether it came off the
	 *  climb (the ground launch, under the cloud white-out) rather than off the pad (LaunchNow, a level without a field).
	 *  The sky keys after the swap and the booster delay count from it on every machine. */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	double AscentStartServerTime = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	bool bAscentFromClimb = false;

	/** From the tuning, for the dials. */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float LaneHalfWidthM = 120.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float LaneHalfHeightM = 80.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float AutoCruiseSpeedMs = 120.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float MaxSpeedMs = 200.0f;
};
