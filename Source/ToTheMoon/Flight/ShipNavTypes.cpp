// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/ShipNavTypes.h"

DEFINE_LOG_CATEGORY(LogShipNav);

namespace TTMShipNavWire
{
	/** Signed 16-bit fixed point (Step units), clamped. */
	void SerializeNavQ16(FArchive& Ar, float& Value, float Step)
	{
		int16 Quantized = 0;
		if (Ar.IsSaving())
		{
			const float Safe = FMath::IsFinite(Value) ? Value : 0.0f;
			Quantized = static_cast<int16>(FMath::Clamp(FMath::RoundToInt(Safe / Step), -32767, 32767));
		}
		Ar << Quantized;
		if (Ar.IsLoading())
		{
			Value = static_cast<float>(Quantized) * Step;
		}
	}

	/** Unsigned 16-bit fixed point (Step units), clamped at 0. */
	void SerializeNavU16(FArchive& Ar, float& Value, float Step)
	{
		uint16 Quantized = 0;
		if (Ar.IsSaving())
		{
			const float Safe = FMath::IsFinite(Value) ? Value : 0.0f;
			Quantized = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(Safe / Step), 0, 65535));
		}
		Ar << Quantized;
		if (Ar.IsLoading())
		{
			Value = static_cast<float>(Quantized) * Step;
		}
	}

	/** 0..1 in one byte. */
	void SerializeNavUnitByte(FArchive& Ar, float& Value)
	{
		uint8 Quantized = 0;
		if (Ar.IsSaving())
		{
			const float Safe = FMath::IsFinite(Value) ? Value : 0.0f;
			Quantized = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Safe * 255.0f), 0, 255));
		}
		Ar << Quantized;
		if (Ar.IsLoading())
		{
			Value = static_cast<float>(Quantized) / 255.0f;
		}
	}

	/** -1..1 in one byte. */
	void SerializeNavSignedByte(FArchive& Ar, float& Value)
	{
		int8 Quantized = 0;
		if (Ar.IsSaving())
		{
			const float Safe = FMath::IsFinite(Value) ? Value : 0.0f;
			Quantized = static_cast<int8>(FMath::Clamp(FMath::RoundToInt(Safe * 127.0f), -127, 127));
		}
		Ar << Quantized;
		if (Ar.IsLoading())
		{
			Value = static_cast<float>(Quantized) / 127.0f;
		}
	}

	float SanitizeNavAxis(float Value, float Min, float Max)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : 0.0f;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// FShipPilotInput

void FShipPilotInput::Sanitize()
{
	using namespace TTMShipNavWire;
	Pitch = SanitizeNavAxis(Pitch, -1.0f, 1.0f);
	Yaw = SanitizeNavAxis(Yaw, -1.0f, 1.0f);
	Roll = SanitizeNavAxis(Roll, -1.0f, 1.0f);
	Throttle = SanitizeNavAxis(Throttle, 0.0f, 1.0f);
}

bool FShipPilotInput::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	using namespace TTMShipNavWire;
	SerializeNavSignedByte(Ar, Pitch);
	SerializeNavSignedByte(Ar, Yaw);
	SerializeNavSignedByte(Ar, Roll);
	SerializeNavUnitByte(Ar, Throttle);
	bOutSuccess = true;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// FShipNavTuning

void FShipNavTuning::Sanitize()
{
	MaxSpeedMs = FMath::Max(MaxSpeedMs, 1.0f);
	MinSpeedMs = FMath::Clamp(MinSpeedMs, 0.0f, MaxSpeedMs);
	AutoCruiseSpeedMs = FMath::Clamp(AutoCruiseSpeedMs, FMath::Max(MinSpeedMs, 1.0f), MaxSpeedMs);
	SpeedResponseSeconds = FMath::Max(SpeedResponseSeconds, 0.1f);
	LaunchSpeedResponseSeconds = FMath::Max(LaunchSpeedResponseSeconds, 0.1f);
	ThrottleSlewPerSecond = FMath::Max(ThrottleSlewPerSecond, 0.05f);
	AttitudeResponseSeconds = FMath::Max(AttitudeResponseSeconds, 0.05f);
	MaxPitchDeg = FMath::Clamp(MaxPitchDeg, 1.0f, 80.0f);
	MaxRollDeg = FMath::Clamp(MaxRollDeg, 1.0f, 80.0f);
	MaxYawOffRouteDeg = FMath::Clamp(MaxYawOffRouteDeg, 1.0f, 80.0f);
	LaneHalfWidthM = FMath::Max(LaneHalfWidthM, 5.0f);
	LaneHalfHeightM = FMath::Max(LaneHalfHeightM, 5.0f);
	AutoMaxYoke = FMath::Clamp(AutoMaxYoke, 0.05f, 1.0f);
	LegBackstopMultiplier = FMath::Max(LegBackstopMultiplier, 1.5f);
	KickCooldownSeconds = FMath::Max(KickCooldownSeconds, 0.1f);
	WallScrapeJoltSeconds = FMath::Max(WallScrapeJoltSeconds, 0.1f);
	WallBumpMaxKickCmS = FMath::Max(WallBumpMaxKickCmS, WallBumpMinKickCmS);
	HardManoeuvreThresholdCmS2 = TTMShipNavWire::SanitizeNavAxis(HardManoeuvreThresholdCmS2, 0.0f, 100000.0f);
	HardManoeuvreForeAftThresholdCmS2 = TTMShipNavWire::SanitizeNavAxis(HardManoeuvreForeAftThresholdCmS2, 0.0f, 100000.0f);
	OutOfFuelCoastDecelMs2 = FMath::Max(TTMShipNavWire::SanitizeNavAxis(OutOfFuelCoastDecelMs2, 0.1f, 100.0f), 0.1f);
	OffLegOverspeedBurnScale = TTMShipNavWire::SanitizeNavAxis(OffLegOverspeedBurnScale, 0.0f, 10.0f);
	OffLegMaxBurnPercentPerMinute = TTMShipNavWire::SanitizeNavAxis(OffLegMaxBurnPercentPerMinute, 0.0f, 100.0f);
	OutOfFuelTowFee = FMath::Clamp(OutOfFuelTowFee, 0, 100000);
	FeltMotion.Sanitize();
	Docking.Sanitize();
	FlyDamage.Sanitize();
	Taxi.Sanitize();
	Takeoff.Sanitize();
}

void FShipTakeoffTuning::Sanitize()
{
	using namespace TTMShipNavWire;
	RollAccelMs2 = FMath::Max(SanitizeNavAxis(RollAccelMs2, 0.1f, 50.0f), 0.1f);
	ThrottleSlewPerSecond = FMath::Max(SanitizeNavAxis(ThrottleSlewPerSecond, 0.05f, 10.0f), 0.05f);
	CoastDecelMs2 = FMath::Max(SanitizeNavAxis(CoastDecelMs2, 0.1f, 20.0f), 0.1f);
	AutoRollDelaySeconds = SanitizeNavAxis(AutoRollDelaySeconds, 0.0f, 30.0f);
	RollWaitSeconds = FMath::Max(SanitizeNavAxis(RollWaitSeconds, 5.0f, 600.0f), 5.0f);
	RollFeltAftG = SanitizeNavAxis(RollFeltAftG, 0.0f, 1.0f);
	RollShakeIntensity = SanitizeNavAxis(RollShakeIntensity, 0.0f, 3.0f);
	ClimbShakeIntensity = SanitizeNavAxis(ClimbShakeIntensity, 0.0f, 3.0f);
	RotateSpeedMs = FMath::Max(SanitizeNavAxis(RotateSpeedMs, 10.0f, 300.0f), 10.0f);
	RotatePitchRateDegS = FMath::Max(SanitizeNavAxis(RotatePitchRateDegS, 0.5f, 30.0f), 0.5f);
	AutoRotatePitchRateDegS = FMath::Max(SanitizeNavAxis(AutoRotatePitchRateDegS, 0.5f, 30.0f), 0.5f);
	GroundMaxPitchDeg = FMath::Clamp(SanitizeNavAxis(GroundMaxPitchDeg, 1.0f, 11.5f), 1.0f, 11.5f);
	LiftOffPitchDeg = FMath::Clamp(SanitizeNavAxis(LiftOffPitchDeg, 1.0f, 11.0f), 1.0f, GroundMaxPitchDeg);
	LateRotateRunwayM = FMath::Max(SanitizeNavAxis(LateRotateRunwayM, 50.0f, 3000.0f), 50.0f);
	LateRotatePitchRateDegS = FMath::Max(SanitizeNavAxis(LateRotatePitchRateDegS, 1.0f, 60.0f), 1.0f);
	LateRotateKickCmS = SanitizeNavAxis(LateRotateKickCmS, 0.0f, 400.0f);
	ClimbBandMinDeg = FMath::Clamp(SanitizeNavAxis(ClimbBandMinDeg, 5.0f, 60.0f), 5.0f, 60.0f);
	ClimbBandMaxDeg = FMath::Clamp(SanitizeNavAxis(ClimbBandMaxDeg, 5.0f, 60.0f), ClimbBandMinDeg, 60.0f);
	ClimbAutoPitchDeg = FMath::Clamp(SanitizeNavAxis(ClimbAutoPitchDeg, 5.0f, 60.0f), ClimbBandMinDeg, ClimbBandMaxDeg);
	ClimbPitchRateDegS = FMath::Max(SanitizeNavAxis(ClimbPitchRateDegS, 0.5f, 60.0f), 0.5f);
	ClimbMinPitchDeg = FMath::Clamp(SanitizeNavAxis(ClimbMinPitchDeg, 0.0f, 30.0f), 0.0f, ClimbBandMinDeg);
	StallMarginDeg = FMath::Max(SanitizeNavAxis(StallMarginDeg, 1.0f, 30.0f), 1.0f);
	StallDropDegS = FMath::Max(SanitizeNavAxis(StallDropDegS, 1.0f, 60.0f), 1.0f);
	ClimbSteepDecelMs2 = SanitizeNavAxis(ClimbSteepDecelMs2, 0.0f, 200.0f);
	ClimbAccelMs2 = SanitizeNavAxis(ClimbAccelMs2, 0.0f, 200.0f);
	ClimbMaxSpeedMs = FMath::Max(SanitizeNavAxis(ClimbMaxSpeedMs, 50.0f, 3000.0f), RotateSpeedMs);
	ClimbTopAltitudeM = FMath::Max(SanitizeNavAxis(ClimbTopAltitudeM, 100.0f, 3000.0f), 100.0f);
	BoosterDelaySeconds = SanitizeNavAxis(BoosterDelaySeconds, 0.0f, 5.0f);
	ClimbPunchAltitudeM = FMath::Clamp(SanitizeNavAxis(ClimbPunchAltitudeM, 50.0f, 3000.0f), 50.0f, ClimbTopAltitudeM);
	ClimbBackstopSeconds = FMath::Max(SanitizeNavAxis(ClimbBackstopSeconds, 5.0f, 600.0f), 5.0f);
	ClimbFeltAftG = SanitizeNavAxis(ClimbFeltAftG, 0.0f, 1.0f);
	FloorTiltShare = SanitizeNavAxis(FloorTiltShare, 0.0f, 1.0f);
	MaxFloorTiltDeg = SanitizeNavAxis(MaxFloorTiltDeg, 0.0f, 30.0f);
	GearUpStartAltitudeM = SanitizeNavAxis(GearUpStartAltitudeM, 0.0f, 1000.0f);
	GearUpEndAltitudeM = FMath::Clamp(SanitizeNavAxis(GearUpEndAltitudeM, 1.0f, 2000.0f), GearUpStartAltitudeM + 1.0f, ClimbTopAltitudeM);
	GearClunkJolt = SanitizeNavAxis(GearClunkJolt, 0.0f, 3.0f);
}

void FShipTaxiTuning::Sanitize()
{
	using namespace TTMShipNavWire;
	MaxSpeedMs = SanitizeNavAxis(MaxSpeedMs, 1.0f, 100.0f);
	IdleCreepMs = SanitizeNavAxis(IdleCreepMs, 0.0f, MaxSpeedMs);
	SpeedResponseSeconds = FMath::Max(SanitizeNavAxis(SpeedResponseSeconds, 0.1f, 60.0f), 0.1f);
	MaxAccelMs2 = FMath::Max(SanitizeNavAxis(MaxAccelMs2, 0.1f, 20.0f), 0.1f);
	CoastDecelMs2 = FMath::Max(SanitizeNavAxis(CoastDecelMs2, 0.1f, 20.0f), 0.1f);
	BrakeDecelMs2 = FMath::Max(SanitizeNavAxis(BrakeDecelMs2, 0.1f, 20.0f), 0.1f);
	BrakeYokePull = SanitizeNavAxis(BrakeYokePull, 0.0f, 0.95f);
	ThrottleSlewPerSecond = FMath::Max(SanitizeNavAxis(ThrottleSlewPerSecond, 0.05f, 20.0f), 0.05f);
	WheelbaseM = FMath::Max(SanitizeNavAxis(WheelbaseM, 1.0f, 100.0f), 1.0f);
	MinTurnRadiusM = FMath::Max(SanitizeNavAxis(MinTurnRadiusM, 2.0f, 1000.0f), 2.0f);
	MaxLateralG = FMath::Max(SanitizeNavAxis(MaxLateralG, 0.02f, 1.0f), 0.02f);
	NoseWheelRateDegS = FMath::Max(SanitizeNavAxis(NoseWheelRateDegS, 1.0f, 360.0f), 1.0f);
	AutoSpeedMs = FMath::Clamp(SanitizeNavAxis(AutoSpeedMs, 0.5f, 100.0f), 0.5f, MaxSpeedMs);
	AutoLateralG = FMath::Max(SanitizeNavAxis(AutoLateralG, 0.01f, 0.5f), 0.01f);
	AutoDecelMs2 = FMath::Max(SanitizeNavAxis(AutoDecelMs2, 0.1f, 10.0f), 0.1f);
	AutoLineGain = SanitizeNavAxis(AutoLineGain, 0.0f, 20.0f);
	AutoRejoinCrossM = FMath::Max(SanitizeNavAxis(AutoRejoinCrossM, 1.0f, 100.0f), 1.0f);
	AutoRejoinSpeedMs = FMath::Clamp(SanitizeNavAxis(AutoRejoinSpeedMs, 0.5f, 100.0f), 0.5f, MaxSpeedMs);
	StrayHoldCrossM = SanitizeNavAxis(StrayHoldCrossM, 0.0f, 10000.0f);
	LineUpToleranceM = FMath::Max(SanitizeNavAxis(LineUpToleranceM, 0.5f, 100.0f), 0.5f);
	LineUpToleranceDeg = FMath::Max(SanitizeNavAxis(LineUpToleranceDeg, 0.5f, 45.0f), 0.5f);
	LineUpMaxSpeedMs = FMath::Max(SanitizeNavAxis(LineUpMaxSpeedMs, 0.1f, 100.0f), 0.1f);
	BackstopSeconds = FMath::Max(SanitizeNavAxis(BackstopSeconds, 10.0f, 3600.0f), 10.0f);
	HoldShortStopWindowM = FMath::Max(SanitizeNavAxis(HoldShortStopWindowM, 1.0f, 200.0f), 1.0f);
	HoldShortAutoGapM = SanitizeNavAxis(HoldShortAutoGapM, 0.0f, FMath::Max(HoldShortStopWindowM - 0.5f, 0.0f));
	GrassMaxSpeedMs = FMath::Clamp(SanitizeNavAxis(GrassMaxSpeedMs, 0.5f, 100.0f), 0.5f, MaxSpeedMs);
	GrassDecelMs2 = FMath::Max(SanitizeNavAxis(GrassDecelMs2, 0.1f, 20.0f), 0.1f);
	GrassBumpSeconds = FMath::Max(SanitizeNavAxis(GrassBumpSeconds, 0.1f, 10.0f), 0.1f);
	GrassBumpKickCmS = SanitizeNavAxis(GrassBumpKickCmS, 0.0f, 300.0f);
	EdgePostHitRadiusM = FMath::Max(SanitizeNavAxis(EdgePostHitRadiusM, 0.1f, 20.0f), 0.1f);
	GroundFeltScale = SanitizeNavAxis(GroundFeltScale, 0.0f, 10.0f);
	SeamSpacingM = FMath::Max(SanitizeNavAxis(SeamSpacingM, 1.0f, 1000.0f), 1.0f);
	SeamJolt = SanitizeNavAxis(SeamJolt, 0.0f, 2.0f);
	TurnKickG = FMath::Max(SanitizeNavAxis(TurnKickG, 0.01f, 5.0f), 0.01f);
}

float FShipNavTuning::GetOutOfFuelCoastDecelMs2() const
{
	// Never more than 0.8 x CalmG in the cabin (the hold stays asleep, nobody drifts), whatever the asset says
	constexpr float FeltGravityCmS2 = 980.0f;
	const float CalmCapMs2 = FeltAccelScale > KINDA_SMALL_NUMBER
		? 0.8f * FeltMotion.CalmG * FeltGravityCmS2 / FeltAccelScale : OutOfFuelCoastDecelMs2;
	return FMath::Max(FMath::Min(OutOfFuelCoastDecelMs2, CalmCapMs2), 0.1f);
}

// ---------------------------------------------------------------------------------------------------------------
// Felt motion (F2)

void FShipFeltMotionTuning::Sanitize()
{
	using namespace TTMShipNavWire;
	MaxBankTiltDeg = SanitizeNavAxis(MaxBankTiltDeg, 0.0f, 45.0f);
	PitchTiltShare = SanitizeNavAxis(PitchTiltShare, 0.0f, 1.0f);
	TurnOutwardScale = SanitizeNavAxis(TurnOutwardScale, 0.0f, 2.0f);
	AutoFeltScale = SanitizeNavAxis(AutoFeltScale, 0.0f, 1.0f);
	CalmG = SanitizeNavAxis(CalmG, 0.0f, 1.0f);
	FullSlideG = FMath::Max(SanitizeNavAxis(FullSlideG, 0.01f, 2.0f), CalmG + 0.01f);
	SlideGripRelief = SanitizeNavAxis(SlideGripRelief, 0.0f, 1.5f);
	MaxSlideSpeedCmS = FMath::Max(SanitizeNavAxis(MaxSlideSpeedCmS, 10.0f, 2000.0f), 10.0f);
	TipShare = SanitizeNavAxis(TipShare, 0.0f, 1.0f);
	ImpactSpeedScaleAtFullSlide = SanitizeNavAxis(ImpactSpeedScaleAtFullSlide, 1.0f, 10.0f);
	PlayerDriftCmSPerG = SanitizeNavAxis(PlayerDriftCmSPerG, 0.0f, 2000.0f);
	PlayerCalmG = SanitizeNavAxis(PlayerCalmG, 0.0f, 1.0f);
	PlayerMaxDriftCmS = SanitizeNavAxis(PlayerMaxDriftCmS, 0.0f, 400.0f);
	PassengerSwayG = SanitizeNavAxis(PassengerSwayG, 0.0f, 5.0f);
	PassengerSwayCooldownSeconds = SanitizeNavAxis(PassengerSwayCooldownSeconds, 0.5f, 60.0f);
	CameraRollPerTiltDeg = SanitizeNavAxis(CameraRollPerTiltDeg, -1.0f, 1.0f);
	CameraRollSmoothingSeconds = FMath::Max(SanitizeNavAxis(CameraRollSmoothingSeconds, 0.01f, 5.0f), 0.01f);
	CameraShakeAtFullManoeuvre = SanitizeNavAxis(CameraShakeAtFullManoeuvre, 0.0f, 4.0f);
	ShakeDeadZone = SanitizeNavAxis(ShakeDeadZone, 0.0f, 0.95f);
	ShakeFullRollRateDegS = FMath::Max(SanitizeNavAxis(ShakeFullRollRateDegS, 1.0f, 1000.0f), 1.0f);
	ShakeFullTurnRateDegS = FMath::Max(SanitizeNavAxis(ShakeFullTurnRateDegS, 1.0f, 1000.0f), 1.0f);
	ShakeFullLongitudinalCmS2 = FMath::Max(SanitizeNavAxis(ShakeFullLongitudinalCmS2, 1.0f, 100000.0f), 1.0f);
	ScriptedRollSeconds = FMath::Max(SanitizeNavAxis(ScriptedRollSeconds, 2.0f, 60.0f), 2.0f);
	ScriptedRollMaxBodySpeedCmS = FMath::Max(SanitizeNavAxis(ScriptedRollMaxBodySpeedCmS, 50.0f, 5000.0f), 50.0f);
}

FShipFeltSample ComputeShipFeltSample(const FShipNavNetState& State, const FShipNavTuning& Tuning)
{
	FShipFeltSample Out;

	// Earth launch E4: the roll and the climb: the launch push aft (x throttle; the old Launch push on the roll) and the
	// nose-up floor tilt (crates and bags slide aft). On AUTO too: the launch is the show.
	if (State.Mode == EShipNavMode::TakeoffRoll || State.Mode == EShipNavMode::Climb)
	{
		constexpr float TakeoffGravityCmS2 = 980.0f;
		const FShipTakeoffTuning& K = Tuning.Takeoff;
		const float Throttle = FMath::Clamp(State.Throttle, 0.0f, 1.0f);
		const float AftG = (State.Mode == EShipNavMode::TakeoffRoll ? K.RollFeltAftG : K.ClimbFeltAftG) * Throttle;
		Out.PitchTiltDeg = FMath::Clamp(static_cast<float>(State.Attitude.Pitch) * K.FloorTiltShare, 0.0f, K.MaxFloorTiltDeg);
		Out.PushShipCmS2.X = -AftG * TakeoffGravityCmS2 - TakeoffGravityCmS2 * FMath::Sin(FMath::DegreesToRadians(Out.PitchTiltDeg));
		Out.ManoeuvreLevel = FMath::Abs(State.PitchRate) / FMath::Max(Tuning.FeltMotion.ShakeFullTurnRateDegS, 1.0f);
		return Out;
	}

	const bool bDockApproach = State.Mode == EShipNavMode::Docking && State.DockPhase == EShipDockPhase::Approach;
	if (State.Mode != EShipNavMode::Flight && !bDockApproach)
	{
		return Out;
	}

	const FShipFeltMotionTuning& F = Tuning.FeltMotion;
	constexpr float FeltGravityCmS2 = 980.0f;

	// Fore/aft: the speed model's acceleration (m/s^2; a dry tank coasts gently), none on the AUTO rail
	const float LongitudinalMs2 = State.bOnSchedule ? 0.0f : ComputeShipSpeedChangeMs2(State, Tuning);

	// Gravity tilt from the attitude: the low wing is downhill, nose up tips things aft
	const float RollShare = FMath::Clamp(static_cast<float>(State.Attitude.Roll) / FMath::Max(Tuning.MaxRollDeg, 1.0f), -1.0f, 1.0f);
	Out.BankTiltDeg = RollShare * F.MaxBankTiltDeg;
	Out.PitchTiltDeg = FMath::Clamp(static_cast<float>(State.Attitude.Pitch) * F.PitchTiltShare, -F.MaxBankTiltDeg, F.MaxBankTiltDeg);

	// The turn's outward push (yaw + = nose right: outward is left), off by default
	const float OutwardCmS2 = -State.Speed * FMath::DegreesToRadians(State.YawRate) * Tuning.FeltAccelScale * F.TurnOutwardScale;

	Out.PushShipCmS2.X = -LongitudinalMs2 * Tuning.FeltAccelScale - FeltGravityCmS2 * FMath::Sin(FMath::DegreesToRadians(Out.PitchTiltDeg));
	Out.PushShipCmS2.Y = FeltGravityCmS2 * FMath::Sin(FMath::DegreesToRadians(Out.BankTiltDeg)) + OutwardCmS2;
	Out.PushShipCmS2.Z = 0.0f;

	Out.ManoeuvreLevel = FMath::Max(
		FMath::Max(FMath::Abs(State.RollRate) / F.ShakeFullRollRateDegS, FMath::Max(FMath::Abs(State.PitchRate), FMath::Abs(State.YawRate)) / F.ShakeFullTurnRateDegS),
		FMath::Abs(LongitudinalMs2 * Tuning.FeltAccelScale) / F.ShakeFullLongitudinalCmS2);

	// AUTO flies smoothly
	if (State.bAutopilot)
	{
		Out.PushShipCmS2 *= F.AutoFeltScale;
		Out.ManoeuvreLevel *= F.AutoFeltScale;
	}
	return Out;
}

bool IsShipFuelDry(const FShipNavNetState& State)
{
	return State.FuelPercent < 0.01f;
}

float ComputeShipSpeedChangeMs2(const FShipNavNetState& State, const FShipNavTuning& Tuning)
{
	const float Response = FMath::Max(Tuning.SpeedResponseSeconds, 0.1f);
	if (IsShipFuelDry(State))
	{
		// Thrust off: coast toward the lane's minimum speed, never faster than the calm coast deceleration
		const float CoastMs2 = Tuning.GetOutOfFuelCoastDecelMs2();
		return FMath::Clamp((GetShipMinSpeedMs(State, Tuning) - State.Speed) / Response, -CoastMs2, CoastMs2);
	}
	const float TargetSpeed = FMath::Lerp(GetShipMinSpeedMs(State, Tuning), Tuning.MaxSpeedMs, FMath::Clamp(State.Throttle, 0.0f, 1.0f));
	return (TargetSpeed - State.Speed) / Response;
}

float GetShipMinSpeedMs(const FShipNavNetState& State, const FShipNavTuning& Tuning)
{
	// F7: the docking approach can station-keep (the throttle's low end reaches 0)
	return State.Mode == EShipNavMode::Docking ? 0.0f : Tuning.MinSpeedMs;
}

bool FShipScriptedRollState::GetAngleDeg(double Now, float& OutDeg) const
{
	OutDeg = 0.0f;
	if (!bActive || DurationSeconds <= 0.0f)
	{
		return false;
	}
	const double Elapsed = Now - StartServerTime;
	if (Elapsed < 0.0 || Elapsed >= DurationSeconds)
	{
		return false;
	}
	// Eased in and out: slow start (the generator flickers), fast through the ceiling, slow back onto the floor
	const float T = FMath::Clamp(static_cast<float>(Elapsed / DurationSeconds), 0.0f, 1.0f);
	OutDeg = 360.0f * FMath::SmoothStep(0.0f, 1.0f, T) * (Direction < 0 ? -1.0f : 1.0f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// FShipNavNetState

bool FShipNavNetState::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	using namespace TTMShipNavWire;

	Ar << ServerTime;
	Ar << Distance;
	SerializeNavQ16(Ar, Lateral, 0.05f);		// +-1638 m
	SerializeNavQ16(Ar, Vertical, 0.05f);
	SerializeNavU16(Ar, Speed, 0.05f);			// 0..3276 m/s
	Attitude.SerializeCompressedShort(Ar);
	SerializeNavQ16(Ar, PitchRate, 0.01f);		// +-327 deg/s
	SerializeNavQ16(Ar, YawRate, 0.01f);
	SerializeNavQ16(Ar, RollRate, 0.01f);
	SerializeNavUnitByte(Ar, Throttle);
	SerializeNavUnitByte(Ar, ThrottleLever);
	SerializeNavSignedByte(Ar, YokePitch);
	SerializeNavSignedByte(Ar, YokeYaw);
	SerializeNavSignedByte(Ar, YokeRoll);
	SerializeNavU16(Ar, FuelPercent, 0.002f);	// 0..131 %

	uint8 ModeByte = static_cast<uint8>(Mode);
	// Earth launch E1: bit 8 = the ground block follows (any non-zero ground pose, so the field stays put after the taxi)
	// Earth launch E3: bit 16 = a wheel is on the grass
	uint8 Flags = (bAutopilot ? 1 : 0) | (bOnSchedule ? 2 : 0) | (bInLaneWall ? 4 : 0) | (HasGroundPose() || IsGroundLaunchMode() ? 8 : 0)
		| (bOnGrass ? 16 : 0);
	Ar << ModeByte;
	Ar << Flags;
	Ar << WallBumpCount;
	Ar << SnapCount;
	if (Ar.IsLoading())
	{
		Mode = ModeByte <= static_cast<uint8>(EShipNavMode::Climb) ? static_cast<EShipNavMode>(ModeByte) : EShipNavMode::Parked;
		bAutopilot = (Flags & 1) != 0;
		bOnSchedule = (Flags & 2) != 0;
		bInLaneWall = (Flags & 4) != 0;
		bOnGrass = (Flags & 16) != 0;
	}

	// Earth launch E1 ground block (13 bytes): position as full floats, heading in 0.01 deg, nose wheel and brake in bytes,
	// (E4) the altitude in 5 cm steps
	if ((Flags & 8) != 0)
	{
		Ar << GroundX;
		Ar << GroundY;
		if (Ar.IsSaving())
		{
			GroundHeadingDeg = FRotator::NormalizeAxis(GroundHeadingDeg);
		}
		SerializeNavQ16(Ar, GroundHeadingDeg, 0.01f);	// +-327 deg
		float NoseWheelUnit = NoseWheelDeg / 90.0f;
		SerializeNavSignedByte(Ar, NoseWheelUnit);			// 0.7 deg steps
		SerializeNavUnitByte(Ar, TaxiBrake);
		SerializeNavU16(Ar, AltitudeM, 0.05f);				// E4: 0..3276 m
		if (Ar.IsLoading())
		{
			NoseWheelDeg = NoseWheelUnit * 90.0f;
			if (!FMath::IsFinite(GroundX) || !FMath::IsFinite(GroundY))
			{
				GroundX = GroundY = 0.0f;
			}
		}
	}
	else if (Ar.IsLoading())
	{
		GroundX = GroundY = GroundHeadingDeg = NoseWheelDeg = TaxiBrake = AltitudeM = 0.0f;
	}

	// F7 docking block (about 20 bytes, only while docking). The back-in needs better than the 5 cm lane steps (the berth is
	// drawn full size a few metres from the DOCK camera), and Speed goes negative backing in: full floats for those three.
	if (Mode == EShipNavMode::Docking)
	{
		uint8 PhaseByte = static_cast<uint8>(DockPhase);
		uint8 ControllerByte = static_cast<uint8>(DockController);
		uint8 DockFlags = bDockCough ? 1 : 0;
		Ar << PhaseByte;
		Ar << ControllerByte;
		Ar << DockFlags;
		Ar << Lateral;
		Ar << Vertical;
		Ar << Speed;
		SerializeNavQ16(Ar, DockClosingMs, 0.001f);	// +-32 m/s
		SerializeNavSignedByte(Ar, DockStickRight);
		SerializeNavSignedByte(Ar, DockStickUp);
		SerializeNavQ16(Ar, DockLeverMs, 0.001f);
		SerializeNavQ16(Ar, DockLatVelMs, 0.001f);
		SerializeNavQ16(Ar, DockVertVelMs, 0.001f);
		if (Ar.IsLoading())
		{
			DockPhase = PhaseByte <= static_cast<uint8>(EShipDockPhase::Latched) ? static_cast<EShipDockPhase>(PhaseByte) : EShipDockPhase::None;
			DockController = ControllerByte <= static_cast<uint8>(EShipDockController::Refused) ? static_cast<EShipDockController>(ControllerByte) : EShipDockController::None;
			bDockCough = (DockFlags & 1) != 0;
		}
	}
	else if (Ar.IsLoading())
	{
		DockPhase = EShipDockPhase::None;
		DockController = EShipDockController::None;
		DockClosingMs = DockStickRight = DockStickUp = DockLeverMs = DockLatVelMs = DockVertVelMs = 0.0f;
		bDockCough = false;
	}

	bOutSuccess = true;
	return true;
}

FShipNavNetState FShipNavNetState::Interpolate(const FShipNavNetState& A, const FShipNavNetState& B, float Alpha)
{
	// A jump (reset, docked at once) is never smeared across
	if (A.SnapCount != B.SnapCount)
	{
		return B;
	}

	const float T = FMath::Clamp(Alpha, 0.0f, 1.0f);
	FShipNavNetState Out = T < 0.5f ? A : B;	// discrete fields from the nearer one

	Out.ServerTime = FMath::Lerp(A.ServerTime, B.ServerTime, static_cast<double>(T));
	Out.Distance = FMath::Lerp(A.Distance, B.Distance, T);
	Out.Lateral = FMath::Lerp(A.Lateral, B.Lateral, T);
	Out.Vertical = FMath::Lerp(A.Vertical, B.Vertical, T);
	Out.Speed = FMath::Lerp(A.Speed, B.Speed, T);
	Out.Attitude = FQuat::Slerp(A.Attitude.Quaternion(), B.Attitude.Quaternion(), T).Rotator();
	Out.PitchRate = FMath::Lerp(A.PitchRate, B.PitchRate, T);
	Out.YawRate = FMath::Lerp(A.YawRate, B.YawRate, T);
	Out.RollRate = FMath::Lerp(A.RollRate, B.RollRate, T);
	Out.Throttle = FMath::Lerp(A.Throttle, B.Throttle, T);
	Out.ThrottleLever = FMath::Lerp(A.ThrottleLever, B.ThrottleLever, T);
	Out.YokePitch = FMath::Lerp(A.YokePitch, B.YokePitch, T);
	Out.YokeYaw = FMath::Lerp(A.YokeYaw, B.YokeYaw, T);
	Out.YokeRoll = FMath::Lerp(A.YokeRoll, B.YokeRoll, T);
	Out.FuelPercent = FMath::Lerp(A.FuelPercent, B.FuelPercent, T);
	Out.DockClosingMs = FMath::Lerp(A.DockClosingMs, B.DockClosingMs, T);
	Out.DockStickRight = FMath::Lerp(A.DockStickRight, B.DockStickRight, T);
	Out.DockStickUp = FMath::Lerp(A.DockStickUp, B.DockStickUp, T);
	Out.DockLeverMs = FMath::Lerp(A.DockLeverMs, B.DockLeverMs, T);
	Out.DockLatVelMs = FMath::Lerp(A.DockLatVelMs, B.DockLatVelMs, T);
	Out.DockVertVelMs = FMath::Lerp(A.DockVertVelMs, B.DockVertVelMs, T);
	Out.GroundX = FMath::Lerp(A.GroundX, B.GroundX, T);
	Out.GroundY = FMath::Lerp(A.GroundY, B.GroundY, T);
	Out.GroundHeadingDeg = FRotator::NormalizeAxis(A.GroundHeadingDeg + FMath::FindDeltaAngleDegrees(A.GroundHeadingDeg, B.GroundHeadingDeg) * T);
	Out.NoseWheelDeg = FMath::Lerp(A.NoseWheelDeg, B.NoseWheelDeg, T);
	Out.TaxiBrake = FMath::Lerp(A.TaxiBrake, B.TaxiBrake, T);
	Out.bOnGrass = T < 0.5f ? A.bOnGrass : B.bOnGrass;
	Out.AltitudeM = FMath::Lerp(A.AltitudeM, B.AltitudeM, T);
	return Out;
}

FVector FShipNavNetState::GetRouteVelocity() const
{
	// Roll does not change where the nose points
	return FRotator(Attitude.Pitch, Attitude.Yaw, 0.0).Vector() * Speed;
}

FShipNavNetState FShipNavNetState::Extrapolated(float Seconds) const
{
	if (Seconds <= 0.0f || Mode == EShipNavMode::Parked || Mode == EShipNavMode::Docked)
	{
		return *this;
	}

	FShipNavNetState Out = *this;
	if (Mode == EShipNavMode::TakeoffRoll || Mode == EShipNavMode::Climb)
	{
		// E4: straight down the runway (the heading is held), nose up at the pitch rate, climbing at speed x sin(pitch)
		const float PitchRad = FMath::DegreesToRadians(static_cast<float>(Attitude.Pitch) + PitchRate * Seconds * 0.5f);
		const float Rad = FMath::DegreesToRadians(GroundHeadingDeg);
		Out.ServerTime += Seconds;
		Out.GroundX += FMath::Cos(Rad) * Speed * FMath::Cos(PitchRad) * Seconds;
		Out.GroundY += FMath::Sin(Rad) * Speed * FMath::Cos(PitchRad) * Seconds;
		if (Mode == EShipNavMode::Climb)
		{
			Out.AltitudeM = AltitudeM + Speed * FMath::Sin(PitchRad) * Seconds;
		}
		Out.Attitude.Pitch = Attitude.Pitch + PitchRate * Seconds;
		return Out;
	}
	if (Mode == EShipNavMode::Taxi)
	{
		// On the field: along the heading, turning at the yaw rate (the route frame does not move)
		const float MidHeading = GroundHeadingDeg + YawRate * Seconds * 0.5f;
		const float Rad = FMath::DegreesToRadians(MidHeading);
		Out.ServerTime += Seconds;
		Out.GroundX += FMath::Cos(Rad) * Speed * Seconds;
		Out.GroundY += FMath::Sin(Rad) * Speed * Seconds;
		Out.GroundHeadingDeg = FRotator::NormalizeAxis(GroundHeadingDeg + YawRate * Seconds);
		return Out;
	}
	const FVector Velocity = GetRouteVelocity();
	Out.ServerTime += Seconds;
	Out.Distance += static_cast<float>(Velocity.X) * Seconds;
	Out.Lateral += static_cast<float>(Velocity.Y) * Seconds;
	Out.Vertical += static_cast<float>(Velocity.Z) * Seconds;
	Out.Attitude = FRotator(Attitude.Pitch + PitchRate * Seconds, Attitude.Yaw + YawRate * Seconds, Attitude.Roll + RollRate * Seconds);
	return Out;
}
