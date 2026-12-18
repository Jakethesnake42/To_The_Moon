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
	if (AmplitudeM > 0.0f && WavelengthM > 1.0f)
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
	Fix(AutoWeaveResumeAfterJoltSeconds, 0.0f, 10.0f);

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
