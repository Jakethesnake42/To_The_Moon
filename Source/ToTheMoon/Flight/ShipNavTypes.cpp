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
	uint8 Flags = (bAutopilot ? 1 : 0) | (bOnSchedule ? 2 : 0) | (bInLaneWall ? 4 : 0);
	Ar << ModeByte;
	Ar << Flags;
	Ar << WallBumpCount;
	Ar << SnapCount;
	if (Ar.IsLoading())
	{
		Mode = ModeByte <= static_cast<uint8>(EShipNavMode::Docked) ? static_cast<EShipNavMode>(ModeByte) : EShipNavMode::Parked;
		bAutopilot = (Flags & 1) != 0;
		bOnSchedule = (Flags & 2) != 0;
		bInLaneWall = (Flags & 4) != 0;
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
	const FVector Velocity = GetRouteVelocity();
	Out.ServerTime += Seconds;
	Out.Distance += static_cast<float>(Velocity.X) * Seconds;
	Out.Lateral += static_cast<float>(Velocity.Y) * Seconds;
	Out.Vertical += static_cast<float>(Velocity.Z) * Seconds;
	Out.Attitude = FRotator(Attitude.Pitch + PitchRate * Seconds, Attitude.Yaw + YawRate * Seconds, Attitude.Roll + RollRate * Seconds);
	return Out;
}
