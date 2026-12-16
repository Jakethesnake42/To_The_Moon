// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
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
	/** Arrival: automatic docking approach (manual docking is stage F7). AUTO is forced. */
	Docking,
	/** Docked at the destination (Cargo Unload to Payout). Everything at rest. */
	Docked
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

	// ---- Felt motion (F1 minimum; F2 does the full job) ----

	/** Felt acceleration inside the cabin (cm/s^2) per m/s^2 of nav acceleration. Full-yoke turn at 120 m/s is about
	 *  12.6 m/s^2 of nav acceleration, so 15 makes it about 0.19 g inside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float FeltAccelScale = 15.0f;

	/** A felt acceleration above this (cm/s^2, horizontal) kicks every loose body the other way (a hard turn or throttle
	 *  slam). AUTO stays under it. Kicks are AShipInteriorVolume::KickAllLoose (passengers react to them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felt Motion", meta = (ClampMin = "0"))
	float HardManoeuvreThresholdCmS2 = 170.0f;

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

	/** Clamps every axis to a sane range (bad asset values). */
	void Sanitize();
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

	/** A leg is running and reaching its end ends Cruise (the nav state took over the director's auto-advance). */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	bool bLegActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	bool bLegEndsCruise = false;

	/** Route distance where the ship stops at the destination (m): the destination model sits here. */
	UPROPERTY(BlueprintReadOnly, Category = "Nav")
	float DockDistance = 0.0f;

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
