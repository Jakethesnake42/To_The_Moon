// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/ShipFlyDamageTypes.h"

namespace TTMShipFlyDamageTypesLocal
{
	/** C(s) = (C0 + (U0 + C0 / L) s) e^(-s / L) and its slope: a critically damped return to 0. */
	void EvaluateFlyDamageReturn(double C0, double U0, double L, double S, double& OutValue, double& OutSlope)
	{
		const double B = U0 + C0 / L;
		const double E = FMath::Exp(-S / L);
		OutValue = (C0 + B * S) * E;
		OutSlope = (B - (C0 + B * S) / L) * E;
	}
}

void FShipAutoWeavePath::Evaluate(double X, FVector2D& OutOffset, FVector2D& OutSlope, float& OutWeaveShare) const
{
	using namespace TTMShipFlyDamageTypesLocal;

	const double S = FMath::Max(0.0, X - static_cast<double>(AnchorX));
	const double L = FMath::Max(static_cast<double>(DecayM), 1.0);

	double LatC = 0.0, LatSlope = 0.0, VertC = 0.0, VertSlope = 0.0;
	EvaluateFlyDamageReturn(Offset0.X, Slope0.X, L, S, LatC, LatSlope);
	EvaluateFlyDamageReturn(Offset0.Y, Slope0.Y, L, S, VertC, VertSlope);

	// The weave: smoothstep fade-in (value and slope both start at 0, so the anchor is seamless)
	double Weave = 0.0, WeaveSlope = 0.0, Share = 0.0;
	if (FMath::Abs(AmplitudeM) > KINDA_SMALL_NUMBER && WavelengthM > 1.0f)	// signed: < 0 swings left first (port pod)
	{
		const double K = 2.0 * UE_DOUBLE_PI / static_cast<double>(WavelengthM);
		const double Fade = FMath::Max(static_cast<double>(FadeM), 1.0);
		const double U = FMath::Clamp(S / Fade, 0.0, 1.0);
		const double F = U * U * (3.0 - 2.0 * U);
		const double FSlope = (S < Fade) ? 6.0 * U * (1.0 - U) / Fade : 0.0;
		const double Sin = FMath::Sin(K * S);
		const double Cos = FMath::Cos(K * S);
		Weave = AmplitudeM * F * Sin;
		WeaveSlope = AmplitudeM * (FSlope * Sin + F * K * Cos);
		Share = F * Sin;
	}

	// A rock's jolt at the anchor: K s^2 / 2 e^(-s / Lj), zero value and slope at the anchor, curvature K
	if (JoltCurvature != 0.0f)
	{
		const double Lj = FMath::Max(static_cast<double>(JoltLengthM), 1.0);
		const double E = FMath::Exp(-S / Lj);
		Weave += JoltCurvature * 0.5 * S * S * E;
		WeaveSlope += JoltCurvature * (S - S * S / (2.0 * Lj)) * E;
	}

	OutOffset = FVector2D(LatC + Weave, VertC);
	OutSlope = FVector2D(LatSlope + WeaveSlope, VertSlope);
	OutWeaveShare = static_cast<float>(Share);
}

FVector2D FShipAutoWeavePath::GetOffsetAt(double X) const
{
	FVector2D Offset, Slope;
	float Share = 0.0f;
	Evaluate(X, Offset, Slope, Share);
	return Offset;
}

void FShipAutoWeaveAim::RoundForNet()
{
	Path.Offset0 = FVector2D(static_cast<float>(Path.Offset0.X), static_cast<float>(Path.Offset0.Y));
	Path.Slope0 = FVector2D(static_cast<float>(Path.Slope0.X), static_cast<float>(Path.Slope0.Y));
}

double FShipAutoWeaveAim::PredictSecondsToX(double FromX, double ToX) const
{
	const double D = ToX - FromX;
	if (D <= 0.0)
	{
		return 0.0;
	}
	if (bOnRail)
	{
		return D / FMath::Max(static_cast<double>(SpeedMs), 1.0);
	}

	// Off the rail the ship moves along its nose: route distance per nose metre is 1 / sqrt(1 + slope^2) (both axes).
	// Simpson over the path gives the nose distance to fly.
	int32 Steps = FMath::Clamp(FMath::CeilToInt32(D / 20.0), 8, 200);
	Steps += Steps & 1;
	const double H = D / Steps;
	double Sum = 0.0;
	for (int32 Index = 0; Index <= Steps; ++Index)
	{
		FVector2D Offset, Slope;
		float Share = 0.0f;
		Path.Evaluate(FromX + H * Index, Offset, Slope, Share);
		const double F = FMath::Sqrt(1.0 + Slope.X * Slope.X + Slope.Y * Slope.Y);
		Sum += F * ((Index == 0 || Index == Steps) ? 1.0 : ((Index & 1) ? 4.0 : 2.0));
	}
	const double NoseM = Sum * H / 3.0;

	// The speed model: AUTO eases from SpeedMs to TargetSpeedMs (first order), and a cough loses CoughLossM, the dip's area,
	// through the same lag. Newton on the distance flown.
	const double V0 = FMath::Max(static_cast<double>(SpeedMs), 1.0);
	const double Vt = FMath::Max(static_cast<double>(TargetSpeedMs), 1.0);
	const double Tau = FMath::Max(static_cast<double>(SpeedResponseSeconds), 0.1);
	const double Cough = CoughInSeconds >= 0.0f ? static_cast<double>(CoughInSeconds) : -1.0;
	auto Flown = [&](double T, double& OutSpeed)
	{
		const double E = FMath::Exp(-T / Tau);
		double X = Vt * T + (V0 - Vt) * Tau * (1.0 - E);
		OutSpeed = Vt + (V0 - Vt) * E;
		if (Cough >= 0.0 && T > Cough)
		{
			const double EC = FMath::Exp(-(T - Cough) / Tau);
			X -= CoughLossM * (1.0 - EC);
			OutSpeed -= CoughLossM / Tau * EC;
		}
		return X;
	};
	double T = NoseM / FMath::Max(V0, Vt);
	for (int32 Iteration = 0; Iteration < 8; ++Iteration)
	{
		double Speed = 0.0;
		const double Error = Flown(T, Speed) - NoseM;
		T = FMath::Max(0.0, T - Error / FMath::Max(Speed, 1.0));
	}
	return T;
}

bool FShipAutoWeaveAim::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	uint8 bActive = Path.bActive ? 1 : 0;
	Ar.SerializeBits(&bActive, 1);
	if (bActive)
	{
		float OffsetX = static_cast<float>(Path.Offset0.X);
		float OffsetY = static_cast<float>(Path.Offset0.Y);
		float SlopeX = static_cast<float>(Path.Slope0.X);
		float SlopeY = static_cast<float>(Path.Slope0.Y);
		uint8 bRail = bOnRail ? 1 : 0;
		Ar << Path.AnchorX << OffsetX << OffsetY << SlopeX << SlopeY << Path.DecayM << Path.AmplitudeM << Path.WavelengthM << Path.FadeM;
		Ar << Path.JoltCurvature << Path.JoltLengthM;
		Ar << SpeedMs << TargetSpeedMs << SpeedResponseSeconds << CoughInSeconds << CoughLossM;
		Ar.SerializeBits(&bRail, 1);
		if (Ar.IsLoading())
		{
			Path.bActive = true;
			Path.Offset0 = FVector2D(OffsetX, OffsetY);
			Path.Slope0 = FVector2D(SlopeX, SlopeY);
			bOnRail = bRail != 0;
		}
	}
	else if (Ar.IsLoading())
	{
		*this = FShipAutoWeaveAim();
	}
	bOutSuccess = !Ar.IsError();
	return true;
}

void FShipFlyDamageTuning::Sanitize()
{
	auto Fix = [](float& Value, float Min, float Max)
	{
		Value = FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Min;
	};

	Fix(PullBrokenDegS, 0.0f, 20.0f);
	Fix(PodDentedShare, 0.0f, 1.0f);
	Fix(TurnAwayScale, 0.1f, 1.0f);
	Fix(PulledBankDegPerYoke, 5.0f, 80.0f);
	Fix(BothBrokenTurnScale, 0.1f, 1.0f);
	Fix(BothBrokenResponseSeconds, 0.1f, 5.0f);
	Fix(PodShareSlewSeconds, 0.05f, 2.0f);

	Fix(AutoLeanDeg, 0.0f, 30.0f);
	Fix(AutoWeaveAmplitudeM, 0.0f, 40.0f);
	Fix(AutoWeavePeriodSeconds, 2.0f, 30.0f);
	Fix(AutoWeaveBankDeg, 0.0f, 20.0f);
	Fix(AutoWeaveFadeInCycles, 0.1f, 4.0f);
	Fix(AutoWeaveReturnSeconds, 0.5f, 10.0f);
	Fix(AutoWeaveJoltSeconds, 0.2f, 5.0f);

	Fix(EngineCapSpeedMs, 10.0f, 1000.0f);
	Fix(RedLineMarginMs, 0.0f, 50.0f);
	Fix(CoughMinSeconds, 0.5f, 120.0f);
	Fix(CoughMaxSeconds, CoughMinSeconds, 120.0f);
	Fix(CoughSeconds, 0.1f, 3.0f);
	Fix(RedLineCoughMinSeconds, 0.5f, 120.0f);
	Fix(RedLineCoughMaxSeconds, RedLineCoughMinSeconds, 120.0f);
	Fix(RedLineCoughSeconds, 0.1f, 3.0f);
	Fix(CoughSpeedDipMs, 0.0f, 100.0f);
	Fix(CoughKickNoseCmS, 0.0f, 150.0f);
	Fix(CatchKickAftCmS, 0.0f, 150.0f);
	Fix(CoughKickSpreadCmS, 0.0f, 50.0f);
	Fix(CoughCameraJolt, 0.0f, 2.0f);
	Fix(CatchCameraJolt, 0.0f, 2.0f);
}
