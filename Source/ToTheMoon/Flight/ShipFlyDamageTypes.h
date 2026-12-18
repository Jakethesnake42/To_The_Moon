// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ShipFlyDamageTypes.generated.h"

/**
 *  F7a "damage changes flying", the physics half (Docs/ShipFlightDamage_Plan.md, "F7a spec" F7a.2-F7a.4 and "F7a build
 *  split and interface"). The server's nav sim (UShipNavComponent::StepSim) reads the zone states from
 *  UShipDamageComponent each step and changes how the ship flies:
 *  - a Dented or Broken thruster pod pulls the nose toward its side (turning away is weaker; a part-held yoke holds a
 *    steady bank, the lean); both pods Broken: slow, heavy turns;
 *  - an engine bay Holed or on fire caps the speed and coughs (a dip of the speed target, a kick toward the nose, a smaller
 *    one aft at the catch);
 *  - AUTO copes: it holds the lean and weaves (a scripted sine, exactly predictable: the asteroid re-aim uses it), and
 *    flies at the lower of cruise speed and the cap.
 *  Effects run in Flight and the docking approach only. Route frame: yaw + = nose right (starboard), lateral + = right.
 */

/** Which way the ship pulls now (from the pods' states). Both = both pods damaged the same: no pull, heavy turns. */
UENUM(BlueprintType)
enum class EShipPullSide : uint8
{
	None,
	/** Port (ThrusterLeft) is worse: the nose pulls left. */
	Left,
	/** Starboard (ThrusterRight) is worse: the nose pulls right. */
	Right,
	/** Both pods damaged equally: the pulls cancel, the turns are heavy. */
	Both
};

/** One thruster pod as flying sees it. Intact, Patched and Fixed fly normally (Working). */
UENUM(BlueprintType)
enum class EShipPodFlyState : uint8
{
	Working,
	/** Zone state Dented: half the pull. */
	Dented,
	/** Zone state Holed (Broken for parts): the full pull. */
	Broken
};

/**
 *  F7a: the replicated flying-damage block on UShipNavComponent (GetFlyDamageState). Small; changes a few times a minute.
 *  Lamps, the red line, panel lines, sounds and the PA read it on every machine; the events (OnEngineCough,
 *  OnEngineCatch, OnThrusterBackOnline, OnFlyDamageChanged) fire from it on every machine.
 */
USTRUCT(BlueprintType)
struct FShipFlyDamageState
{
	GENERATED_BODY()

	/** The effects run right now: Flight or the docking approach, and not switched off by NavFlyDamageOff. The pod and
	 *  cap fields below follow the zone states in every mode (lamps); they only change the flying while this is true. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bActive = false;

	/** NavFlyDamageOff on (debug A/B test): nothing below changes the flying. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bDebugOff = false;

	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	EShipPullSide PullSide = EShipPullSide::None;

	/** Port pod (ThrusterLeft) and starboard pod (ThrusterRight). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	EShipPodFlyState LeftPod = EShipPodFlyState::Working;

	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	EShipPodFlyState RightPod = EShipPodFlyState::Working;

	/** The pull at full strength (deg/s of yaw, + = toward the right): for the debug line. 0 = none. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	float PullDegS = 0.0f;

	/** Engine bay Holed or on fire: the top speed is CapSpeedMs (the ENGINE LIMIT lamp and the red line). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bCapOn = false;

	/** Where the red line sits (m/s). Valid while bCapOn. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	float CapSpeedMs = 0.0f;

	/** Where the red line sits on the throttle lever (0..1): the lever position that asks for CapSpeedMs with the current
	 *  mode's speed range (the lever's low end is MinSpeedMs in Flight, 0 in the docking approach). 1 = no cap. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	float CapLeverFraction = 1.0f;

	/** The throttle lever asks for more than the cap: the coughs come faster (4-7 s) and last longer. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bOverRedLine = false;

	/** The engine is coughing right now (the speed target dips). OnEngineCatch fires when it ends. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bCoughing = false;

	/** +1 every cough (wraps): OnEngineCough fires on every change. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	uint8 CoughSerial = 0;

	/** The last cough was a long one (past the red line). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bCoughLong = false;

	/** Server time the last cough started (a joiner fires no cough or catch for an old one). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	double CoughServerTime = 0.0;

	/** When the next cough is due (server time; 0 = none planned). For the debug line. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	double NextCoughServerTime = 0.0;

	/** +1 every time a pod goes from Dented / Broken back to working (wraps): OnThrusterBackOnline fires on a change. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	uint8 RelightSerial = 0;

	/** The pod of the last relight: true = port (ThrusterLeft). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bRelightLeft = false;

	/** Server time of the last relight (a joiner fires no relight for an old one). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	double RelightServerTime = 0.0;

	/** AUTO is flying its scripted weave right now (the course ball rocks). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight|Damage")
	bool bAutoWeave = false;

	/** Any pod damaged or the cap on (whatever the mode). */
	bool HasAnyDamage() const { return LeftPod != EShipPodFlyState::Working || RightPod != EShipPodFlyState::Working || bCapOn; }

	/** The fields the lamps and panel lines read (OnFlyDamageChanged fires when one changes). */
	bool LampsDiffer(const FShipFlyDamageState& Other) const
	{
		return bActive != Other.bActive || bDebugOff != Other.bDebugOff || PullSide != Other.PullSide || LeftPod != Other.LeftPod
			|| RightPod != Other.RightPod || bCapOn != Other.bCapOn || CapSpeedMs != Other.CapSpeedMs || bOverRedLine != Other.bOverRedLine
			|| bAutoWeave != Other.bAutoWeave || CapLeverFraction != Other.CapLeverFraction;
	}
};

/**
 *  F7a: AUTO's scripted path while it weaves, in route distance X (m), so where the ship will be is exact whatever its
 *  speed does: offset(X) = C(X) + W(X).
 *  - C: a critically damped return from the anchor's offset and slope to the rail (lateral 0, vertical 0), length DecayM.
 *  - W: the weave, AmplitudeM x sin(2 pi (X - AnchorX) / WavelengthM), faded in over FadeM (smoothstep), lateral only.
 *  The asteroid field re-aims crossers at it (FAsteroidAimSnapshot::Weave), so the weave is never a dodge (Economy D31).
 */
USTRUCT(BlueprintType)
struct FShipAutoWeavePath
{
	GENERATED_BODY()

	UPROPERTY()
	bool bActive = false;

	/** Route distance where the path starts (m). */
	UPROPERTY()
	float AnchorX = 0.0f;

	/** Lateral (X) and vertical (Y) offset from the lane centre at the anchor (m). */
	UPROPERTY()
	FVector2D Offset0 = FVector2D::ZeroVector;

	/** d offset / d X at the anchor (tan of the yaw, tan of the pitch). */
	UPROPERTY()
	FVector2D Slope0 = FVector2D::ZeroVector;

	/** Length scale of the return to the rail (m). */
	UPROPERTY()
	float DecayM = 240.0f;

	/** Weave half-width (m; Broken 15, Dented half). 0 = no weave. */
	UPROPERTY()
	float AmplitudeM = 0.0f;

	/** One weave cycle (m): the period x the speed at the anchor. */
	UPROPERTY()
	float WavelengthM = 720.0f;

	/** The weave grows from 0 over this distance (m). */
	UPROPERTY()
	float FadeM = 720.0f;

	/** A rock's jolt at the anchor: a sideways swing K s^2 / 2 e^(-s / JoltLengthM) (curvature K at the anchor, 1/m; smooth
	 *  in position and slope, gone again after a few JoltLengthM). 0 = none. */
	UPROPERTY()
	float JoltCurvature = 0.0f;

	UPROPERTY()
	float JoltLengthM = 100.0f;

	/** The offset (m) and slope at route distance X; OutWeaveShare = the weave's fade x sin (-1..1, for the bank).
	 *  Before the anchor it holds the anchor's values. */
	TOTHEMOON_API void Evaluate(double X, FVector2D& OutOffset, FVector2D& OutSlope, float& OutWeaveShare) const;

	/** Just the offset at X (m). */
	TOTHEMOON_API FVector2D GetOffsetAt(double X) const;
};

/**
 *  F7a: AUTO's path as the asteroid re-aim needs it (FAsteroidAimSnapshot::Weave), with what times the ship along it: the
 *  speed model (AUTO eases from SpeedMs to TargetSpeedMs with SpeedResponseSeconds) and the next known cough. On the wire
 *  only a bit when inactive; the payload (16 floats and a bit) when active. RoundForNet makes the server's copy what clients get, so
 *  every machine re-aims with the very same numbers.
 */
USTRUCT()
struct FShipAutoWeaveAim
{
	GENERATED_BODY()

	UPROPERTY()
	FShipAutoWeavePath Path;

	/** Speed at the snapshot (m/s), the speed AUTO eases to (the lower of cruise and the cap) and the time constant (s). */
	UPROPERTY()
	float SpeedMs = 0.0f;

	UPROPERTY()
	float TargetSpeedMs = 0.0f;

	UPROPERTY()
	float SpeedResponseSeconds = 4.0f;

	/** On the AUTO rail: the distance runs at SpeedMs exactly, whatever the nose does. */
	UPROPERTY()
	bool bOnRail = false;

	/** The next (or running) cough: seconds from the snapshot (< 0 = none) and the distance it costs (m, the dip's area). */
	UPROPERTY()
	float CoughInSeconds = -1.0f;

	UPROPERTY()
	float CoughLossM = 0.0f;

	bool IsActive() const { return Path.bActive; }

	/** Rounds the doubles to what NetSerialize sends. */
	TOTHEMOON_API void RoundForNet();

	/** Seconds for the ship to get from route distance FromX to ToX along the path (>= 0). */
	TOTHEMOON_API double PredictSecondsToX(double FromX, double ToX) const;

	TOTHEMOON_API bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess);
};

template<>
struct TStructOpsTypeTraits<FShipAutoWeaveAim> : public TStructOpsTypeTraitsBase2<FShipAutoWeaveAim>
{
	enum
	{
		WithNetSerializer = true
	};
};

/**
 *  F7a knobs ("how much damage changes the flying"): FShipNavTuning::FlyDamage. PLACEHOLDERs from the spec; the
 *  economy numbers from Data/Milestone4F_Damage.csv (Flight.EngineCapSpeedMs, Flight.Cough*).
 */
USTRUCT(BlueprintType)
struct FShipFlyDamageTuning
{
	GENERATED_BODY()

	// ---- Thruster pull ("how hard a broken pod fights the pilot") ----

	/** Yaw toward a Broken pod's side (deg/s); a Dented pod pulls PodDentedShare of it. Hands off, the ship curves into
	 *  the lane wall in about 8-9 s from the centre. Spec PLACEHOLDER 4: see the plan's F7a build notes for why 2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Pull", meta = (ClampMin = "0", UIMax = "8"))
	float PullBrokenDegS = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Pull", meta = (ClampMin = "0", ClampMax = "1"))
	float PodDentedShare = 0.5f;

	/** Turning away from the pulling side is this much as strong (yoke and bank turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Pull", meta = (ClampMin = "0.1", ClampMax = "1"))
	float TurnAwayScale = 0.7f;

	/** The lean: while a pod pulls, the bank settles where the yoke holds it, this many degrees per full roll yoke (the
	 *  self-level stays on with the yoke held). 37 = about 13 degrees of steady bank at the 35 % yoke that flies straight
	 *  against a Broken pod (0.14 g in the cabin: the cart and cups roll, crates stay). Lower = more lean per yoke. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Pull", meta = (ClampMin = "5", ClampMax = "80", Units = "Degrees"))
	float PulledBankDegPerYoke = 37.0f;

	/** Both pods Broken: every turn rate x this, and the turn rates follow the yoke this slowly (s; normally 0.9). A
	 *  Dented + Broken pair counts half. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Pull", meta = (ClampMin = "0.1", ClampMax = "1"))
	float BothBrokenTurnScale = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Pull", meta = (ClampMin = "0.1", UIMax = "4", Units = "Seconds"))
	float BothBrokenResponseSeconds = 1.4f;

	/** A pod's pull comes on and goes off over this long (s): a fix ends the pull within it (spec: within 0.5 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Pull", meta = (ClampMin = "0.05", ClampMax = "2", Units = "Seconds"))
	float PodShareSlewSeconds = 0.4f;

	// ---- AUTO with a pulling pod ("how sloppy AUTO is") ----

	/** AUTO holds a steady bank toward the good side (deg at a Broken pod; Dented half). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|AUTO", meta = (ClampMin = "0", ClampMax = "30", Units = "Degrees"))
	float AutoLeanDeg = 12.0f;

	/** AUTO's weave: half-width (m at a Broken pod; Dented half) and period (s). 0 = no weave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|AUTO", meta = (ClampMin = "0", ClampMax = "40"))
	float AutoWeaveAmplitudeM = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|AUTO", meta = (ClampMin = "2", ClampMax = "30", Units = "Seconds"))
	float AutoWeavePeriodSeconds = 6.0f;

	/** Extra bank into each weave turn (deg at a Broken pod). With AutoLeanDeg the peak AUTO bank stays under CalmG in the
	 *  cabin (17 degrees x AutoFeltScale = 0.09 g): loose bodies stay asleep, the course ball and the camera rock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|AUTO", meta = (ClampMin = "0", ClampMax = "20", Units = "Degrees"))
	float AutoWeaveBankDeg = 5.0f;

	/** The weave grows in over this many cycles; AUTO's path returns to the rail with this time constant (s x speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|AUTO", meta = (ClampMin = "0.1", ClampMax = "4"))
	float AutoWeaveFadeInCycles = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|AUTO", meta = (ClampMin = "0.5", ClampMax = "10", Units = "Seconds"))
	float AutoWeaveReturnSeconds = 2.0f;

	/** A rock's jolt swings AUTO's weave path over about this long (s): the path restarts from the jolted ship with the
	 *  jolt's turn built in, so the jolt is felt and the crossers re-aim at the new path at once (no dodge). With 1.4 a
	 *  Heavy hit's 8 deg/s swings the ship about 8 m and 2.6 degrees off its path, then back. Longer = a bigger swing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|AUTO", meta = (ClampMin = "0.2", ClampMax = "5", Units = "Seconds"))
	float AutoWeaveJoltSeconds = 1.4f;

	// ---- Engine cap and cough ("how sick a holed engine is") ----

	/** Top speed while the engine bay is Holed or on fire (m/s). CSV Flight.EngineCapSpeedMs (economy rule D29). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "10", Units = "MetersPerSecond"))
	float EngineCapSpeedMs = 105.0f;

	/** The lever counts as past the red line above the cap plus this (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float RedLineMarginMs = 2.0f;

	/** Gap between coughs (s, server random): CSV Flight.CoughMinSeconds / CoughMaxSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0.5", Units = "Seconds"))
	float CoughMinSeconds = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0.5", Units = "Seconds"))
	float CoughMaxSeconds = 14.0f;

	/** How long a cough lasts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0.1", ClampMax = "3", Units = "Seconds"))
	float CoughSeconds = 0.5f;

	/** Past the red line: the gap and the length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0.5", Units = "Seconds"))
	float RedLineCoughMinSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0.5", Units = "Seconds"))
	float RedLineCoughMaxSeconds = 7.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0.1", ClampMax = "3", Units = "Seconds"))
	float RedLineCoughSeconds = 0.8f;

	/** A cough drops the speed TARGET this much (m/s); the lagged speed follows (CSV Flight.CoughSpeedDipMs). Never the
	 *  speed itself (rule D29). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float CoughSpeedDipMs = 20.0f;

	/** Every loose body gets this kick toward the nose when the engine cuts, and CatchKickAftCmS aft when it catches
	 *  (cm/s, plus a random spread). Under the Light hit's 90. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0", ClampMax = "150"))
	float CoughKickNoseCmS = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0", ClampMax = "150"))
	float CatchKickAftCmS = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0", ClampMax = "50"))
	float CoughKickSpreadCmS = 8.0f;

	/** Camera jolt on every screen (1 = a launch jolt) at the cough and at the catch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0", ClampMax = "2"))
	float CoughCameraJolt = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine", meta = (ClampMin = "0", ClampMax = "2"))
	float CatchCameraJolt = 0.2f;

	/** The coughs push passengers as F2's Sway (stumble, nobody falls). Off = the F1 Kick (CSV Flight.CoughPassengerSway). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly Damage|Engine")
	bool bCoughPassengerSway = true;

	void Sanitize();
};
