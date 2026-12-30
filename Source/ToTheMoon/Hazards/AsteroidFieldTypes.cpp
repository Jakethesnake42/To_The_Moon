// Copyright Epic Games, Inc. All Rights Reserved.

#include "Hazards/AsteroidFieldTypes.h"
#include "Math/RandomStream.h"

DEFINE_LOG_CATEGORY(LogAsteroidField);

namespace TTMAsteroidTypesLocal
{
	/** Field rocks never reach the debug rock indices (UAsteroidFieldComponent::DebugRockIndexBase = 240). */
	constexpr int32 AsteroidMaxFieldRocks = 230;

	/** Drifter re-rolls before it is dropped (deterministic). */
	constexpr int32 AsteroidDrifterAttempts = 16;

	/** Prediction horizon for the radar (s). */
	constexpr float AsteroidPredictHorizonS = 30.0f;

	/** Bisection steps for the first contact inside a step (1/65536 of a step). */
	constexpr int32 AsteroidContactBisections = 16;

	/** Junk and decor use their own streams, so adding junk never moves a rock. */
	constexpr int32 AsteroidJunkSalt = 0x6A756E6B;
	constexpr int32 AsteroidDecorSalt = 0x6465636F;

	FQuat AsteroidRandomRotation(FRandomStream& Stream)
	{
		const FVector Axis = Stream.VRand();
		const float Angle = Stream.FRandRange(0.0f, 2.0f * PI);
		return FQuat(Axis.GetSafeNormal(), Angle);
	}

	/** x in 0..1 along the field: the density trapezoid's height (0..1). */
	float AsteroidTrapezoid(float X, float Ramp)
	{
		if (Ramp <= KINDA_SMALL_NUMBER)
		{
			return 1.0f;
		}
		if (X < Ramp)
		{
			return X / Ramp;
		}
		if (X > 1.0f - Ramp)
		{
			return (1.0f - X) / Ramp;
		}
		return 1.0f;
	}

	/** Distance between segment (A0, A1) and segment (B0, B1), plus the parameter along A of the closest point. */
	float AsteroidSegmentDistance(const FVector& A0, const FVector& A1, const FVector& B0, const FVector& B1, float& OutAlongA)
	{
		FVector PA, PB;
		FMath::SegmentDistToSegmentSafe(A0, A1, B0, B1, PA, PB);
		const double LengthA = (A1 - A0).Size();
		OutAlongA = LengthA > UE_KINDA_SMALL_NUMBER ? static_cast<float>(FMath::Clamp((PA - A0).Size() / LengthA, 0.0, 1.0)) : 0.0f;
		return static_cast<float>((PA - PB).Size());
	}

	// ---- Compound hull: signed distances of convex parts in the hull frame (m). Each part is convex, so its distance
	// along a straight rock path is convex in time (golden-section minimum, bisection for the first contact). ----

	/** Parts: fuselage, nose (aft taper), nose (fore taper), pods (right, left), wings (right, left). */
	constexpr int32 AsteroidHullPartCount = 7;

	/** Golden-section steps for a part's closest approach over a step (0.618^28: under 1e-5 of the step). */
	constexpr int32 AsteroidGoldenSteps = 28;

	/** Rock paths farther than this from the hull's bounding sphere skip the per-part search (m; the gap is then a lower
	 *  bound, far beyond any near-miss or threat distance). */
	constexpr float AsteroidBroadPhaseMarginM = 60.0f;

	/** Central-difference step for the surface normal (m). */
	constexpr double AsteroidNormalStepM = 0.01;

	/** FrontContactX's march step along the rock's line (m); then bisection. */
	constexpr float AsteroidFrontMarchStepM = 0.2f;

	/** Finite cylinder along X (axis at Y 0, Z CentreZ). */
	float AsteroidCylinderDistance(const FVector& P, float X0, float X1, float CentreZ, float Radius)
	{
		const float Radial = static_cast<float>(FVector2D(P.Y, P.Z - CentreZ).Size()) - Radius;
		const float Axial = FMath::Max(X0 - static_cast<float>(P.X), static_cast<float>(P.X) - X1);
		if (Axial > 0.0f && Radial > 0.0f)
		{
			return FMath::Sqrt(Axial * Axial + Radial * Radial);
		}
		return FMath::Max(Axial, Radial);
	}

	/** Tapered capsule: the convex hull of sphere (A, RA) and sphere (B, RB) (exact signed distance). */
	float AsteroidRoundConeDistance(const FVector& P, const FVector& A, float RA, const FVector& B, float RB)
	{
		const FVector BA = B - A;
		const double L2 = BA.SizeSquared();
		const double RR = static_cast<double>(RA) - static_cast<double>(RB);
		const double A2 = L2 - RR * RR;
		if (A2 <= UE_KINDA_SMALL_NUMBER)
		{
			// One sphere holds the other: the bigger one
			return static_cast<float>(FMath::Min((P - A).Size() - RA, (P - B).Size() - RB));
		}
		const double IL2 = 1.0 / L2;
		const FVector PA = P - A;
		const double Y = FVector::DotProduct(PA, BA);
		const double Z = Y - L2;
		const double X2 = (PA * L2 - BA * Y).SizeSquared();
		const double Y2 = Y * Y * L2;
		const double Z2 = Z * Z * L2;
		const double K = FMath::Sign(RR) * RR * RR * X2;
		if (FMath::Sign(Z) * A2 * Z2 > K)
		{
			return static_cast<float>(FMath::Sqrt(X2 + Z2) * IL2 - RB);
		}
		if (FMath::Sign(Y) * A2 * Y2 < K)
		{
			return static_cast<float>(FMath::Sqrt(X2 + Y2) * IL2 - RA);
		}
		return static_cast<float>((FMath::Sqrt(X2 * A2 * IL2) + Y * RR) * IL2 - RA);
	}

	/** Capsule along X at (Y, Z). */
	float AsteroidPodDistance(const FVector& P, float X0, float X1, float Y, float Z, float Radius)
	{
		const float A = FMath::Min(X0 + Radius, X1 - Radius);
		const float B = FMath::Max(X0 + Radius, X1 - Radius);
		const FVector Closest(FMath::Clamp(static_cast<float>(P.X), A, B), Y, Z);
		return static_cast<float>((P - Closest).Size()) - Radius;
	}

	/** A flat wing plate (quad in the XY plane at height Z, corners in order) thickened by HalfThickness. */
	float AsteroidWingDistance(const FVector& P, const FVector2D (&Quad)[4], float Z, float HalfThickness)
	{
		const FVector2D Q(P.X, P.Y);
		bool bAllLeft = true;
		bool bAllRight = true;
		double EdgeDistance = UE_BIG_NUMBER;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2D& A = Quad[Index];
			const FVector2D& B = Quad[(Index + 1) % 4];
			const FVector2D Edge = B - A;
			const double Cross = FVector2D::CrossProduct(Edge, Q - A);
			bAllLeft &= Cross >= 0.0;
			bAllRight &= Cross <= 0.0;
			const double LengthSq = FMath::Max(Edge.SizeSquared(), UE_SMALL_NUMBER);
			const double T = FMath::Clamp(FVector2D::DotProduct(Q - A, Edge) / LengthSq, 0.0, 1.0);
			EdgeDistance = FMath::Min(EdgeDistance, (Q - (A + Edge * T)).Size());
		}
		const double Height = FMath::Abs(P.Z - Z);
		if (bAllLeft || bAllRight)
		{
			return static_cast<float>(Height) - HalfThickness;
		}
		return static_cast<float>(FMath::Sqrt(EdgeDistance * EdgeDistance + Height * Height)) - HalfThickness;
	}

	/** Part Index's signed distance at PointHf (hull frame, m). */
	float AsteroidHullPartDistance(const FAsteroidHullShape& S, int32 Index, const FVector& P)
	{
		const FVector ConeBase(S.FuselageForeXM, 0.0f, S.FuselageCentreZM);
		switch (Index)
		{
		case 0:
			return AsteroidCylinderDistance(P, S.FuselageAftXM, S.FuselageForeXM, S.FuselageCentreZM, S.FuselageRadiusM);
		case 1:
			return AsteroidRoundConeDistance(P, ConeBase, S.FuselageRadiusM, S.NoseMidM, S.NoseMidRadiusM);
		case 2:
			return AsteroidRoundConeDistance(P, S.NoseMidM, S.NoseMidRadiusM, S.NoseTipM, S.NoseTipRadiusM);
		case 3:
		case 4:
		{
			const float Side = Index == 3 ? 1.0f : -1.0f;
			return AsteroidPodDistance(P, S.PodAftXM, S.PodForeXM, Side * S.PodYM, S.PodZM, S.PodRadiusM);
		}
		default:
		{
			const float Side = Index == 5 ? 1.0f : -1.0f;
			const FVector2D Quad[4] = {
				FVector2D(S.WingRootAftXM, Side * S.WingRootYM),
				FVector2D(S.WingRootForeXM, Side * S.WingRootYM),
				FVector2D(S.WingTipForeXM, Side * S.WingTipYM),
				FVector2D(S.WingRootAftXM, Side * S.WingTipYM)
			};
			return AsteroidWingDistance(P, Quad, S.WingZM, S.WingHalfThicknessM);
		}
		}
	}

	EAsteroidHullPart AsteroidHullPartKind(int32 Index)
	{
		return Index == 0 ? EAsteroidHullPart::Body
			: (Index <= 2 ? EAsteroidHullPart::Cone : (Index <= 4 ? EAsteroidHullPart::Pod : EAsteroidHullPart::Wing));
	}

	/** The nearest part at PointHf (hull frame) and its signed distance. */
	float AsteroidHullDistanceHf(const FAsteroidHullShape& S, const FVector& PointHf, int32& OutPart)
	{
		float Best = UE_BIG_NUMBER;
		OutPart = 0;
		for (int32 Index = 0; Index < AsteroidHullPartCount; ++Index)
		{
			const float Distance = AsteroidHullPartDistance(S, Index, PointHf);
			if (Distance < Best)
			{
				Best = Distance;
				OutPart = Index;
			}
		}
		return Best;
	}

	/** Bounding sphere of the compound hull (hull frame). */
	void AsteroidHullBounds(const FAsteroidHullShape& S, FVector& OutCentre, float& OutRadius)
	{
		const float MinX = FMath::Min3(S.FuselageAftXM - S.FuselageRadiusM, S.PodAftXM, S.WingRootAftXM);
		const float MaxX = FMath::Max3(S.FuselageForeXM + S.FuselageRadiusM, static_cast<float>(S.NoseMidM.X) + S.NoseMidRadiusM,
			static_cast<float>(S.NoseTipM.X) + S.NoseTipRadiusM);
		OutCentre = FVector(0.5f * (MinX + MaxX), 0.0f, S.FuselageCentreZM);
		const float HalfLength = 0.5f * (MaxX - MinX);
		const float Body = FMath::Max3(S.FuselageRadiusM,
			FMath::Abs(static_cast<float>(S.NoseMidM.Z) - S.FuselageCentreZM) + FMath::Abs(static_cast<float>(S.NoseMidM.Y)) + S.NoseMidRadiusM,
			FMath::Abs(static_cast<float>(S.NoseTipM.Z) - S.FuselageCentreZM) + FMath::Abs(static_cast<float>(S.NoseTipM.Y)) + S.NoseTipRadiusM);
		const float Across = FMath::Max3(Body,
			S.WingTipYM + FMath::Abs(S.WingZM - S.FuselageCentreZM) + S.WingHalfThicknessM,
			S.PodYM + S.PodRadiusM + FMath::Abs(S.PodZM - S.FuselageCentreZM));
		OutRadius = FMath::Sqrt(HalfLength * HalfLength + Across * Across) + 1.0f;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Spec

void FAsteroidFieldSpec::Sanitize()
{
	auto Fix = [](float& Value, float Min, float Max)
	{
		Value = FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Min;
	};

	Fix(CruiseSecondsWithField, 10.0f, 3600.0f);
	Fix(FieldStartM, 0.0f, 100000.0f);
	Fix(FieldLengthM, 100.0f, 100000.0f);
	Fix(FieldSpawnLeadM, 100.0f, 20000.0f);
	Fix(FieldPassedAfterM, 0.0f, 5000.0f);

	CrosserCount = FMath::Clamp(CrosserCount, 0, 32);
	SoloCrosserCount = FMath::Clamp(SoloCrosserCount, 0, 32);
	LargeCrossers = FMath::Clamp(LargeCrossers, 0, 32);
	MediumCrossers = FMath::Clamp(MediumCrossers, 0, 32);
	Fix(CrosserMissFactor, 0.5f, 10.0f);
	Fix(CrosserMinSpeedMs, 0.0f, 200.0f);
	Fix(CrosserMaxSpeedMs, CrosserMinSpeedMs, 200.0f);
	Fix(CrosserHorizontalShare, 0.0f, 1.0f);
	Fix(CrosserHorizontalConeDeg, 0.0f, 90.0f);

	SmallDrifters = FMath::Clamp(SmallDrifters, 0, 200);
	MediumDrifters = FMath::Clamp(MediumDrifters, 0, 200);
	LargeDrifters = FMath::Clamp(LargeDrifters, 0, 200);
	// Rock indices are bytes and debug rocks start at 240: keep crossers + drifters + junk under 230
	const int32 DrifterRoom = TTMAsteroidTypesLocal::AsteroidMaxFieldRocks - 32 - 2;
	const int32 Drifters = SmallDrifters + MediumDrifters + LargeDrifters;
	if (Drifters > DrifterRoom)
	{
		const float Scale = static_cast<float>(DrifterRoom) / static_cast<float>(Drifters);
		SmallDrifters = FMath::FloorToInt(SmallDrifters * Scale);
		MediumDrifters = FMath::FloorToInt(MediumDrifters * Scale);
		LargeDrifters = FMath::FloorToInt(LargeDrifters * Scale);
	}
	Fix(DrifterMaxSpeedMs, 0.0f, 100.0f);
	Fix(DrifterWallMarginM, 0.0f, 500.0f);
	Fix(DrifterClearanceM, 0.0f, 200.0f);

	Fix(SmallRadiusM, 0.1f, 50.0f);
	Fix(MediumRadiusM, 0.1f, 100.0f);
	Fix(LargeRadiusM, 0.1f, 200.0f);
	Fix(MinSpinDegS, 0.0f, 360.0f);
	Fix(MaxSpinDegS, MinSpinDegS, 360.0f);
	Fix(RampShare, 0.0f, 0.5f);
	Fix(BounceRestitution, 0.0f, 1.0f);

	Fix(JunkChance, 0.0f, 1.0f);
	Fix(SecondJunkChance, 0.0f, 1.0f);
	Fix(JunkRadiusM, 0.05f, 5.0f);

	DecorCount = FMath::Clamp(DecorCount, 0, 400);
	Fix(DecorMinRadiusM, 1.0f, 500.0f);
	Fix(DecorMaxRadiusM, DecorMinRadiusM, 500.0f);
	Fix(DecorMinOffsetM, 0.0f, 10000.0f);
	Fix(DecorMaxOffsetM, DecorMinOffsetM, 10000.0f);

	Fix(HullRadiusM, 0.5f, 50.0f);
	Fix(HullLengthM, 1.0f, 200.0f);
	Fix(HullCentreOffsetM, -100.0f, 100.0f);

	Fix(InvulnerabilitySeconds, 0.0f, 30.0f);
	Fix(SmallHeavyClosingMs, 0.0f, 10000.0f);
	Fix(MediumHeavyClosingMs, 0.0f, 10000.0f);
	Fix(LargeHeavyClosingMs, 0.0f, 10000.0f);
	Fix(NoseRho, 0.0f, 1.0f);
	Fix(TopBottomHalfAngleDeg, 0.0f, 90.0f);
	Fix(SideCabinShare, 0.0f, 1.0f);
	Fix(SideThrusterShare, 0.0f, 1.0f - SideCabinShare);

	HullShape.Sanitize();
	Fix(NoseFacingDeg, 0.0f, 90.0f);
	Fix(NoseDeadOnRho, 0.0f, 1.0f);
	Fix(BodyTopBottomHalfAngleDeg, 0.0f, 90.0f);
	Fix(WingThrusterShare, 0.0f, 1.0f);
	Fix(ScrapeCabinShare, 0.0f, 1.0f);
	Fix(ScrapeHoldShare, 0.0f, 1.0f - ScrapeCabinShare);
	Fix(ScrapeThrusterShare, 0.0f, 1.0f - ScrapeCabinShare - ScrapeHoldShare);
	Fix(ScrapeEngineBayShare, 0.0f, 1.0f - ScrapeCabinShare - ScrapeHoldShare - ScrapeThrusterShare);

	Fix(LightKickCmS, 0.0f, 800.0f);
	Fix(LightKickSpreadCmS, 0.0f, 400.0f);
	Fix(HeavyKickCmS, 0.0f, 800.0f);
	Fix(HeavyKickSpreadCmS, 0.0f, 400.0f);
	Fix(KickAftBlend, 0.0f, 2.0f);
	Fix(LightJoltDegS, 0.0f, 45.0f);
	Fix(HeavyJoltDegS, 0.0f, 45.0f);
	Fix(HeavySpeedLossMs, 0.0f, 100.0f);
	Fix(LightCameraJolt, 0.0f, 4.0f);
	Fix(HeavyCameraJolt, 0.0f, 4.0f);

	Fix(NearMissDistanceM, 0.0f, 200.0f);
	Fix(NearMissMinClosingMs, 0.0f, 1000.0f);
	Fix(NearMissCooldownSeconds, 0.0f, 30.0f);
	Fix(NearMissKickCmS, 0.0f, 400.0f);
	Fix(NearMissCameraJolt, 0.0f, 4.0f);
	MaxMoodNearMissesPerField = FMath::Clamp(MaxMoodNearMissesPerField, 0, 100);
	ThrillMinNearMisses = FMath::Clamp(ThrillMinNearMisses, 0, 100);

	Fix(ThreatMarginM, 0.0f, 200.0f);

	Fix(ReaimLeadM, 100.0f, 5000.0f);
	Fix(ReaimEveryM, 100.0f, 100000.0f);
	Fix(ReaimMaxDriftMs, 0.0f, 200.0f);
}

void FAsteroidHullShape::Sanitize()
{
	auto Fix = [](float& Value, float Min, float Max)
	{
		Value = FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Min;
	};
	auto FixVector = [](FVector& Value, double Limit)
	{
		Value = Value.ContainsNaN() ? FVector::ZeroVector : Value.BoundToCube(Limit);
	};

	FixVector(HullFrameOriginM, 200.0);
	Fix(FuselageAftXM, -50.0f, 100.0f);
	Fix(FuselageForeXM, FuselageAftXM + 0.1f, 150.0f);
	Fix(FuselageCentreZM, -20.0f, 20.0f);
	Fix(FuselageRadiusM, 0.1f, 20.0f);
	FixVector(NoseMidM, 200.0);
	Fix(NoseMidRadiusM, 0.05f, FuselageRadiusM);
	FixVector(NoseTipM, 200.0);
	Fix(NoseTipRadiusM, 0.05f, NoseMidRadiusM);
	Fix(PodAftXM, -50.0f, 100.0f);
	Fix(PodForeXM, PodAftXM, 150.0f);
	Fix(PodYM, 0.0f, 50.0f);
	Fix(PodZM, -20.0f, 20.0f);
	Fix(PodRadiusM, 0.05f, 10.0f);
	Fix(WingRootAftXM, -50.0f, 100.0f);
	Fix(WingRootForeXM, WingRootAftXM + 0.1f, 150.0f);
	Fix(WingRootYM, 0.0f, 50.0f);
	Fix(WingTipYM, WingRootYM + 0.1f, 60.0f);
	Fix(WingTipForeXM, WingRootAftXM + 0.05f, WingRootForeXM);
	Fix(WingZM, -20.0f, 20.0f);
	Fix(WingHalfThicknessM, 0.01f, 2.0f);
}

float FAsteroidFieldSpec::GetRockRadiusM(EAsteroidRockSize Size) const
{
	switch (Size)
	{
	case EAsteroidRockSize::Large:	return LargeRadiusM;
	case EAsteroidRockSize::Medium:	return MediumRadiusM;
	case EAsteroidRockSize::Small:
	default:						return SmallRadiusM;
	}
}

FQuat FAsteroidRock::GetRotationAt(double ServerTime) const
{
	const float Angle = FMath::DegreesToRadians(SpinDegS * static_cast<float>(ServerTime - BaseServerTime));
	return FQuat(SpinAxis, Angle) * Rotation0;
}

FVector FAsteroidBust::GetAxis() const
{
	const double Yaw = static_cast<double>(AxisYawQ) * (360.0 / 65536.0);
	const double Pitch = static_cast<double>(AxisPitchQ) * (360.0 / 65536.0) - 180.0;
	return FRotator(Pitch, Yaw, 0.0).Vector();
}

void FAsteroidBust::SetAxis(const FVector& Axis)
{
	const FRotator Rot = Axis.GetSafeNormal().Rotation();
	AxisYawQ = static_cast<uint16>(FMath::RoundToInt(FRotator::ClampAxis(Rot.Yaw) * (65536.0 / 360.0)) & 0xFFFF);
	AxisPitchQ = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt((Rot.Pitch + 180.0) * (65536.0 / 360.0)), 0, 65535));
}

void FAsteroidBust::SetPositionAndVelocity(const FVector& PositionM, const FVector& VelocityMs)
{
	PositionCm = FIntVector(FMath::RoundToInt(PositionM.X * 100.0), FMath::RoundToInt(PositionM.Y * 100.0), FMath::RoundToInt(PositionM.Z * 100.0));
	VelocityCmS = FIntVector(FMath::RoundToInt(VelocityMs.X * 100.0), FMath::RoundToInt(VelocityMs.Y * 100.0), FMath::RoundToInt(VelocityMs.Z * 100.0));
}

// ---------------------------------------------------------------------------------------------------------------
// Generation (every machine, deterministic)

namespace AsteroidField
{
	bool GetReaimSnapshotX(const FAsteroidFieldSpec& Spec, const FAsteroidFieldNetState& Net, int32 Index, float& OutX)
	{
		OutX = Net.FieldStartX - Spec.ReaimLeadM + static_cast<float>(Index) * Spec.ReaimEveryM;
		return Spec.bReaimCrossers && Index >= 0 && Index < 32 && OutX + Spec.ReaimLeadM < Net.FieldEndX;
	}

	int32 ApplyReaim(const FAsteroidFieldSpec& Spec, const FAsteroidFieldNetState& Net, const FAsteroidAimSnapshot& Aim,
		TArray<FAsteroidRock>& Rocks)
	{
		const double ShipX = Aim.ShipPos.X;

		// Where the ship will be at a crosser's crossing point and when: AUTO's scripted path (F7a, exact by route distance,
		// timed along the path with AUTO's speed model), else the snapshot's velocity held
		auto PredictShip = [&Aim, ShipX](double CrossX, double& OutSeconds, FVector2D& OutOffset)
		{
			if (Aim.Weave.IsActive())
			{
				OutSeconds = FMath::Max(Aim.Weave.PredictSecondsToX(ShipX, CrossX), 0.05);
				OutOffset = Aim.Weave.Path.GetOffsetAt(CrossX);
				return;
			}
			OutSeconds = (CrossX - ShipX) / FMath::Max(Aim.ShipVel.X, 10.0);
			const FVector ShipThere = Aim.ShipPos + Aim.ShipVel * OutSeconds;
			OutOffset = FVector2D(ShipThere.Y, ShipThere.Z);
		};

		// The turn toward the target, plus the generated miss; X never changes (crossers cross the route at CrossX)
		auto AimRock = [&Spec, &Aim](FAsteroidRock& Rock, double Seconds, const FVector2D& ShipOffset, double SpeedCap)
		{
			const FVector Target(Rock.CrossX, ShipOffset.X + Rock.AimMissM.X, ShipOffset.Y + Rock.AimMissM.Y);
			const FVector Here = Rock.GetPositionAt(Aim.ServerTime);
			FVector NewV = (Target - Here) / Seconds;
			NewV.X = 0.0;
			Rock.V2 = NewV.GetClampedToMaxSize(SpeedCap);
			Rock.TurnServerTime = Aim.ServerTime;
			Rock.bTurned = true;
		};

		if (Aim.bPathChange)
		{
			// F7a: AUTO's path changed: crossers already turned and still ahead turn again toward the new path. Fold the
			// path so far into a straight leg ending now (BaseServerTime unchanged: spin and hit records stay valid).
			if (!Aim.Weave.IsActive())
			{
				return 0;
			}
			int32 Turned = 0;
			for (FAsteroidRock& Rock : Rocks)
			{
				if (Rock.Kind != EAsteroidRockKind::Crosser || !Rock.bTurned || Rock.CrossX < ShipX + 50.0
					|| Rock.TurnServerTime > Aim.ServerTime)
				{
					continue;
				}
				const double SpeedCap = FMath::Max(static_cast<double>(Spec.ReaimMaxDriftMs), Rock.V.Size());
				const FVector Here = Rock.GetPositionAt(Aim.ServerTime);
				const FVector VelNow = Rock.V2;
				Rock.P0 = Here - VelNow * (Aim.ServerTime - Rock.BaseServerTime);
				Rock.V = VelNow;
				double Seconds = 0.0;
				FVector2D Offset;
				PredictShip(Rock.CrossX, Seconds, Offset);
				AimRock(Rock, Seconds, Offset, SpeedCap);
				++Turned;
			}
			return Turned;
		}

		float SnapX = 0.0f;
		if (!GetReaimSnapshotX(Spec, Net, Aim.Index, SnapX))
		{
			return 0;
		}
		// This snapshot's window: the crossers the ship reaches ReaimLeadM..ReaimLeadM + ReaimEveryM after it (the last
		// window runs to the field end)
		float NextX = 0.0f;
		const bool bLast = !GetReaimSnapshotX(Spec, Net, Aim.Index + 1, NextX);
		const float WindowStart = Aim.Index == 0 ? -TNumericLimits<float>::Max() : SnapX + Spec.ReaimLeadM;
		const float WindowEnd = bLast ? TNumericLimits<float>::Max() : SnapX + Spec.ReaimLeadM + Spec.ReaimEveryM;

		int32 Turned = 0;
		for (FAsteroidRock& Rock : Rocks)
		{
			if (Rock.Kind != EAsteroidRockKind::Crosser || Rock.bTurned || Rock.CrossX < WindowStart || Rock.CrossX >= WindowEnd
				|| Rock.CrossX < ShipX + 50.0)
			{
				continue;
			}
			double Seconds = 0.0;
			FVector2D Offset;
			PredictShip(Rock.CrossX, Seconds, Offset);
			AimRock(Rock, Seconds, Offset, FMath::Max(static_cast<double>(Spec.ReaimMaxDriftMs), Rock.V.Size()));
			++Turned;
		}
		return Turned;
	}

	FAsteroidRock MakeFragment(const FAsteroidFieldSpec& Spec, int32 FieldSeed, int32 ParentIndex, const FAsteroidRock& Parent,
		const FAsteroidBust& Bust, int32 K, float SplitSpeedMs, float FragmentOffsetM)
	{
		const double Sign = (K & 1) ? -1.0 : 1.0;
		const FVector Axis = Bust.GetAxis();
		FAsteroidRock Rock;
		Rock.Kind = Parent.Kind;
		Rock.Size = EAsteroidRockSize::Small;
		Rock.RadiusM = Spec.GetRockRadiusM(EAsteroidRockSize::Small);
		Rock.BaseServerTime = Bust.ServerTime;
		Rock.P0 = Bust.GetPositionM() + Axis * (Sign * FragmentOffsetM);
		Rock.V = Bust.GetVelocityMs() + Axis * (Sign * SplitSpeedMs);
		Rock.bTurned = false;
		Rock.CrossX = Parent.CrossX;
		Rock.AimMissM = Parent.AimMissM;

		// Seeded from the field and the parent: the same spin on every machine
		FRandomStream Stream(static_cast<int32>(HashCombine(GetTypeHash(FieldSeed), GetTypeHash(ParentIndex * 2 + (K & 1) + 0x5F1D))));
		Rock.Rotation0 = TTMAsteroidTypesLocal::AsteroidRandomRotation(Stream);
		Rock.SpinAxis = Stream.VRand().GetSafeNormal();
		if (Rock.SpinAxis.IsNearlyZero())
		{
			Rock.SpinAxis = FVector::UpVector;
		}
		Rock.SpinDegS = Stream.FRandRange(Spec.MinSpinDegS, Spec.MaxSpinDegS) * 1.5f;
		Rock.SideRoll = Stream.FRand();
		Rock.Variant = static_cast<uint8>(Stream.RandRange(0, 2));
		return Rock;
	}

	float DrawCompressionScale(const FVector& LocalCm, float RadiusCm, float TrueCm, float MaxCm)
	{
		const float Distance = static_cast<float>(LocalCm.Size());
		const float Far = Distance + RadiusCm;
		const float TrueClamped = FMath::Min(TrueCm, MaxCm - 1.0f);
		if (Far <= TrueClamped)
		{
			return 1.0f;
		}
		const float Span = FMath::Max(MaxCm - TrueClamped, 1.0f);
		const float Mapped = TrueClamped + Span * (1.0f - FMath::Exp(-(Far - TrueClamped) / Span));
		return Mapped / Far;
	}

	int32 MakeFieldSeed(int32 MissionSeed, int32 LegIndex)
	{
		return static_cast<int32>(HashCombine(GetTypeHash(MissionSeed), GetTypeHash(LegIndex * 7919 + 17)) & 0x7fffffff);
	}

	int32 GenerateAsteroidField(const FAsteroidFieldSpec& Spec, const FAsteroidFieldNetState& Wake,
		TArray<FAsteroidRock>& OutRocks, TArray<FAsteroidDecorRock>& OutDecor)
	{
		using namespace TTMAsteroidTypesLocal;

		OutRocks.Reset();
		OutDecor.Reset();

		FRandomStream Stream(Wake.Seed);
		const float ShipSpeed = FMath::Max(Wake.WakeSpeedMs, 10.0f);
		const float FieldLength = FMath::Max(Wake.FieldEndX - Wake.FieldStartX, 1.0f);
		const float Ramp = FMath::Clamp(Spec.RampShare, 0.0f, 0.5f);
		const float HullR = Spec.HullRadiusM;
		const double Base = Wake.WakeServerTime;

		auto FinishRock = [&Spec, &Stream, Base](FAsteroidRock& Rock)
		{
			Rock.BaseServerTime = Base;
			Rock.Rotation0 = AsteroidRandomRotation(Stream);
			Rock.SpinAxis = Stream.VRand().GetSafeNormal();
			if (Rock.SpinAxis.IsNearlyZero())
			{
				Rock.SpinAxis = FVector::UpVector;
			}
			Rock.SpinDegS = Stream.FRandRange(Spec.MinSpinDegS, Spec.MaxSpinDegS);
			Rock.SideRoll = Stream.FRand();
			Rock.Variant = static_cast<uint8>(Stream.RandRange(0, 2));
		};

		// ---- Crossers: aimed across the ship's straight-ahead path from its wake position ----
		{
			const int32 Count = FMath::Clamp(static_cast<int32>(Wake.CrosserCount), 0, 32);
			TArray<EAsteroidRockSize> Sizes;
			for (int32 Index = 0; Index < Spec.LargeCrossers && Sizes.Num() < Count; ++Index)
			{
				Sizes.Add(EAsteroidRockSize::Large);
			}
			for (int32 Index = 0; Index < Spec.MediumCrossers && Sizes.Num() < Count; ++Index)
			{
				Sizes.Add(EAsteroidRockSize::Medium);
			}
			while (Sizes.Num() < Count)
			{
				Sizes.Add(EAsteroidRockSize::Small);
			}
			// Shuffle (Fisher-Yates on the stream) so the large one is not always first
			for (int32 Index = Sizes.Num() - 1; Index > 0; --Index)
			{
				Sizes.Swap(Index, Stream.RandRange(0, Index));
			}

			// A quarter in each ramp, the rest in the core (8: 2 / 4 / 2; 6: 1 / 4 / 1), stratified inside each part
			const int32 Entry = Count / 4;
			const int32 Exit = Count / 4;
			const int32 Core = Count - Entry - Exit;
			int32 RockIndex = 0;
			auto PlaceSegment = [&](int32 SegmentCount, int32 Segment)
			{
				for (int32 Slot = 0; Slot < SegmentCount; ++Slot, ++RockIndex)
				{
					const float U = (static_cast<float>(Slot) + Stream.FRand()) / static_cast<float>(SegmentCount);
					float Along = 0.0f;	// 0..1 of the field
					if (Segment == 0)
					{
						Along = Ramp * FMath::Sqrt(U);					// rising density
					}
					else if (Segment == 1)
					{
						Along = Ramp + (1.0f - 2.0f * Ramp) * U;		// flat core
					}
					else
					{
						Along = 1.0f - Ramp * FMath::Sqrt(1.0f - U);	// falling density
					}

					FAsteroidRock Rock;
					Rock.Kind = EAsteroidRockKind::Crosser;
					Rock.Size = Sizes[RockIndex];
					Rock.RadiusM = Spec.GetRockRadiusM(Rock.Size);

					const float CrossX = Wake.FieldStartX + Along * FieldLength;
					const float TimeToCross = FMath::Max(0.0f, (CrossX - static_cast<float>(Wake.WakeShipPos.X)) / ShipSpeed);
					const float Miss = Stream.FRandRange(0.0f, Spec.CrosserMissFactor * (HullR + Rock.RadiusM));
					const float MissAngle = Stream.FRandRange(0.0f, 2.0f * PI);
					const FVector Cross(CrossX, Wake.WakeShipPos.Y + Miss * FMath::Cos(MissAngle), Wake.WakeShipPos.Z + Miss * FMath::Sin(MissAngle));

					float DriftAngleDeg;
					if (Stream.FRand() < Spec.CrosserHorizontalShare)
					{
						DriftAngleDeg = (Stream.FRand() < 0.5f ? 0.0f : 180.0f) + Stream.FRandRange(-Spec.CrosserHorizontalConeDeg, Spec.CrosserHorizontalConeDeg);
					}
					else
					{
						DriftAngleDeg = Stream.FRandRange(0.0f, 360.0f);
					}
					const float DriftRad = FMath::DegreesToRadians(DriftAngleDeg);
					const float DriftSpeed = Stream.FRandRange(Spec.CrosserMinSpeedMs, Spec.CrosserMaxSpeedMs);
					Rock.V = FVector(0.0f, FMath::Cos(DriftRad), FMath::Sin(DriftRad)) * DriftSpeed;
					Rock.P0 = Cross - Rock.V * TimeToCross;
					Rock.CrossX = CrossX;
					Rock.AimMissM = FVector2D(Miss * FMath::Cos(MissAngle), Miss * FMath::Sin(MissAngle));
					FinishRock(Rock);
					OutRocks.Add(Rock);
				}
			};
			PlaceSegment(Entry, 0);
			PlaceSegment(Core, 1);
			PlaceSegment(Exit, 2);
		}

		// ---- Drifters: spread through the lane, kept off the straight-ahead path ----
		int32 Dropped = 0;
		{
			const float HalfY = Wake.LaneHalfWidthM + Spec.DrifterWallMarginM;
			const float HalfZ = Wake.LaneHalfHeightM + Spec.DrifterWallMarginM;
			const float EndTime = FMath::Max(1.0f, (Wake.FieldEndX + Spec.FieldPassedAfterM - static_cast<float>(Wake.WakeShipPos.X)) / ShipSpeed);
			const FVector ShipVelocity(ShipSpeed, 0.0f, 0.0f);
			const float HalfSegment = Spec.GetHullHalfSegmentM();
			const FVector HullA(Spec.HullCentreOffsetM - HalfSegment, 0.0f, 0.0f);
			const FVector HullB(Spec.HullCentreOffsetM + HalfSegment, 0.0f, 0.0f);

			auto AddDrifters = [&](EAsteroidRockSize Size, int32 Count)
			{
				for (int32 Index = 0; Index < Count; ++Index)
				{
					FAsteroidRock Rock;
					Rock.Kind = EAsteroidRockKind::Drifter;
					Rock.Size = Size;
					Rock.RadiusM = Spec.GetRockRadiusM(Size);
					bool bPlaced = false;
					for (int32 Attempt = 0; Attempt < AsteroidDrifterAttempts && !bPlaced; ++Attempt)
					{
						// Along the field by the trapezoid (rejection sampling, bounded)
						float Along = Stream.FRand();
						for (int32 Try = 0; Try < 32; ++Try)
						{
							if (Stream.FRand() <= AsteroidTrapezoid(Along, Ramp))
							{
								break;
							}
							Along = Stream.FRand();
						}
						const FVector Start(Wake.FieldStartX + Along * FieldLength, Stream.FRandRange(-HalfY, HalfY), Stream.FRandRange(-HalfZ, HalfZ));
						const FVector Velocity = Stream.VRand().GetSafeNormal() * Stream.FRandRange(0.0f, Spec.DrifterMaxSpeedMs);

						// Its path relative to a ship flying straight on from the wake position (ship frame = route axes)
						const FVector RelStart = Start - Wake.WakeShipPos;
						const FVector RelEnd = RelStart + (Velocity - ShipVelocity) * EndTime;
						float Along2 = 0.0f;
						const float Gap = AsteroidSegmentDistance(RelStart, RelEnd, HullA, HullB, Along2);
						if (Gap >= HullR + Rock.RadiusM + Spec.DrifterClearanceM)
						{
							Rock.P0 = Start;
							Rock.V = Velocity;
							bPlaced = true;
						}
					}
					if (!bPlaced)
					{
						++Dropped;
						continue;
					}
					FinishRock(Rock);
					OutRocks.Add(Rock);
				}
			};
			AddDrifters(EAsteroidRockSize::Large, Spec.LargeDrifters);
			AddDrifters(EAsteroidRockSize::Medium, Spec.MediumDrifters);
			AddDrifters(EAsteroidRockSize::Small, Spec.SmallDrifters);
		}

		// ---- Junk (F4.7): its own stream; a crosser aimed at the nose (miss up to one hull radius) ----
		{
			FRandomStream JunkStream(Wake.Seed ^ AsteroidJunkSalt);
			int32 Pieces = (JunkStream.FRand() < Spec.JunkChance) ? 1 : 0;
			Pieces += (JunkStream.FRand() < Spec.SecondJunkChance) ? 1 : 0;
			uint8 Bits[3] = { ::ShipDamage::JunkTray, ::ShipDamage::JunkTape, ::ShipDamage::JunkFoil };
			for (int32 Index = 2; Index > 0; --Index)
			{
				Swap(Bits[Index], Bits[JunkStream.RandRange(0, Index)]);
			}
			for (int32 Piece = 0; Piece < Pieces; ++Piece)
			{
				FAsteroidRock Rock;
				Rock.Kind = EAsteroidRockKind::Junk;
				Rock.Size = EAsteroidRockSize::Small;
				Rock.RadiusM = Spec.JunkRadiusM;
				Rock.JunkBit = Bits[Piece];

				const float Along = Ramp + (1.0f - 2.0f * Ramp) * JunkStream.FRand();
				const float CrossX = Wake.FieldStartX + Along * FieldLength;
				const float TimeToCross = FMath::Max(0.0f, (CrossX - static_cast<float>(Wake.WakeShipPos.X)) / ShipSpeed);
				const float Miss = JunkStream.FRandRange(0.0f, HullR);
				const float MissAngle = JunkStream.FRandRange(0.0f, 2.0f * PI);
				const FVector Cross(CrossX, Wake.WakeShipPos.Y + Miss * FMath::Cos(MissAngle), Wake.WakeShipPos.Z + Miss * FMath::Sin(MissAngle));
				const float DriftRad = JunkStream.FRandRange(0.0f, 2.0f * PI);
				Rock.V = FVector(0.0f, FMath::Cos(DriftRad), FMath::Sin(DriftRad)) * JunkStream.FRandRange(Spec.CrosserMinSpeedMs, Spec.CrosserMaxSpeedMs);
				Rock.P0 = Cross - Rock.V * TimeToCross;
				Rock.BaseServerTime = Base;
				Rock.Rotation0 = AsteroidRandomRotation(JunkStream);
				Rock.SpinAxis = JunkStream.VRand().GetSafeNormal();
				if (Rock.SpinAxis.IsNearlyZero())
				{
					Rock.SpinAxis = FVector::UpVector;
				}
				Rock.SpinDegS = JunkStream.FRandRange(90.0f, 180.0f);	// art brief: a 90-180 deg/s tumble
				Rock.SideRoll = JunkStream.FRand();
				OutRocks.Add(Rock);
			}
		}

		// ---- Decor: big slow rocks well off the lane, from the leg start to the field end ----
		{
			FRandomStream DecorStream(Wake.Seed ^ AsteroidDecorSalt);
			const float StartX = FMath::Min(Wake.LegStartX, Wake.FieldStartX);
			for (int32 Index = 0; Index < Spec.DecorCount; ++Index)
			{
				FAsteroidDecorRock Decor;
				// Radius first: the rock's inner edge stays at least DecorMinOffsetM off the lane centre (outside the lane)
				Decor.RadiusM = DecorStream.FRandRange(Spec.DecorMinRadiusM, Spec.DecorMaxRadiusM);
				const float Offset = DecorStream.FRandRange(Spec.DecorMinOffsetM, Spec.DecorMaxOffsetM) + Decor.RadiusM;
				const float Angle = DecorStream.FRandRange(0.0f, 2.0f * PI);
				Decor.P = FVector(DecorStream.FRandRange(StartX, Wake.FieldEndX), Offset * FMath::Cos(Angle), Offset * FMath::Sin(Angle));
				Decor.Rotation0 = AsteroidRandomRotation(DecorStream);
				Decor.SpinAxis = DecorStream.VRand().GetSafeNormal();
				if (Decor.SpinAxis.IsNearlyZero())
				{
					Decor.SpinAxis = FVector::UpVector;
				}
				Decor.SpinDegS = DecorStream.FRandRange(1.0f, 6.0f);
				Decor.Variant = static_cast<uint8>(DecorStream.RandRange(0, 2));
				OutDecor.Add(Decor);
			}
		}

		if (OutRocks.Num() > AsteroidMaxFieldRocks)
		{
			OutRocks.SetNum(AsteroidMaxFieldRocks);
		}
		return Dropped;
	}

	// -----------------------------------------------------------------------------------------------------------
	// Geometry

	FVector ClosestPointOnHullSegment(const FAsteroidFieldSpec& Spec, const FVector& PointShip)
	{
		const float Half = Spec.GetHullHalfSegmentM();
		const float X = FMath::Clamp(static_cast<float>(PointShip.X), Spec.HullCentreOffsetM - Half, Spec.HullCentreOffsetM + Half);
		return FVector(X, 0.0f, 0.0f);
	}

	float DistanceToHullSegment(const FAsteroidFieldSpec& Spec, const FVector& PointShip)
	{
		return static_cast<float>((PointShip - ClosestPointOnHullSegment(Spec, PointShip)).Size());
	}

	FAsteroidHullPoint QueryHull(const FAsteroidFieldSpec& Spec, const FVector& PointShip)
	{
		using namespace TTMAsteroidTypesLocal;

		FAsteroidHullPoint Out;
		if (!Spec.bCompoundHull)
		{
			const FVector Axis = ClosestPointOnHullSegment(Spec, PointShip);
			FVector Normal = (PointShip - Axis).GetSafeNormal();
			if (Normal.IsNearlyZero())
			{
				Normal = FVector::UpVector;
			}
			Out.DistanceM = static_cast<float>((PointShip - Axis).Size()) - Spec.HullRadiusM;
			Out.Normal = Normal;
			Out.SurfaceM = Axis + Normal * Spec.HullRadiusM;
			Out.Part = EAsteroidHullPart::Body;
			return Out;
		}

		const FAsteroidHullShape& S = Spec.HullShape;
		const FVector Hf = PointShip - S.HullFrameOriginM;
		int32 Part = 0;
		Out.DistanceM = AsteroidHullDistanceHf(S, Hf, Part);

		// The normal: central differences of the nearest part's distance (smooth outside the part)
		const FVector Gradient(
			AsteroidHullPartDistance(S, Part, Hf + FVector(AsteroidNormalStepM, 0.0, 0.0)) - AsteroidHullPartDistance(S, Part, Hf - FVector(AsteroidNormalStepM, 0.0, 0.0)),
			AsteroidHullPartDistance(S, Part, Hf + FVector(0.0, AsteroidNormalStepM, 0.0)) - AsteroidHullPartDistance(S, Part, Hf - FVector(0.0, AsteroidNormalStepM, 0.0)),
			AsteroidHullPartDistance(S, Part, Hf + FVector(0.0, 0.0, AsteroidNormalStepM)) - AsteroidHullPartDistance(S, Part, Hf - FVector(0.0, 0.0, AsteroidNormalStepM)));
		FVector Normal = Gradient.GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			Normal = FVector::UpVector;
		}
		Out.Normal = Normal;
		Out.SurfaceM = PointShip - Normal * Out.DistanceM;
		Out.Part = AsteroidHullPartKind(Part);
		return Out;
	}

	float DistanceToHull(const FAsteroidFieldSpec& Spec, const FVector& PointShip)
	{
		using namespace TTMAsteroidTypesLocal;

		if (!Spec.bCompoundHull)
		{
			return DistanceToHullSegment(Spec, PointShip) - Spec.HullRadiusM;
		}
		int32 Part = 0;
		return AsteroidHullDistanceHf(Spec.HullShape, PointShip - Spec.HullShape.HullFrameOriginM, Part);
	}

	bool FrontContactX(const FAsteroidFieldSpec& Spec, float Y, float Z, float RockRadiusM, float& OutX)
	{
		using namespace TTMAsteroidTypesLocal;

		float FrontX = 0.0f;
		float BackX = 0.0f;
		if (Spec.bCompoundHull)
		{
			FVector Centre;
			float Radius = 0.0f;
			AsteroidHullBounds(Spec.HullShape, Centre, Radius);
			Centre += Spec.HullShape.HullFrameOriginM;
			FrontX = static_cast<float>(Centre.X) + Radius + RockRadiusM;
			BackX = static_cast<float>(Centre.X) - Radius - RockRadiusM;
		}
		else
		{
			FrontX = Spec.HullCentreOffsetM + Spec.HullLengthM * 0.5f + RockRadiusM;
			BackX = Spec.HullCentreOffsetM - Spec.HullLengthM * 0.5f - RockRadiusM;
		}

		// March aft from ahead of the hull, then refine (debug use only: a few hundred distance checks)
		float Previous = FrontX;
		for (float X = FrontX; X >= BackX; X -= AsteroidFrontMarchStepM)
		{
			if (DistanceToHull(Spec, FVector(X, Y, Z)) <= RockRadiusM)
			{
				float Touching = X;
				float Clear = Previous;
				for (int32 Step = 0; Step < AsteroidContactBisections && Clear > Touching; ++Step)
				{
					const float Mid = 0.5f * (Touching + Clear);
					if (DistanceToHull(Spec, FVector(Mid, Y, Z)) <= RockRadiusM)
					{
						Touching = Mid;
					}
					else
					{
						Clear = Mid;
					}
				}
				OutX = Touching;
				return true;
			}
			Previous = X;
		}
		return false;
	}

	void SweepAgainstHull(const FAsteroidFieldSpec& Spec, const FVector& R0, const FVector& R1, float RockRadiusM,
		float& OutMinGapM, float& OutMinAlpha, float& OutContactAlpha)
	{
		using namespace TTMAsteroidTypesLocal;

		OutContactAlpha = -1.0f;
		OutMinAlpha = 0.0f;

		if (!Spec.bCompoundHull)
		{
			const float ContactRadius = Spec.HullRadiusM + RockRadiusM;
			const float Half = Spec.GetHullHalfSegmentM();
			const FVector HullA(Spec.HullCentreOffsetM - Half, 0.0f, 0.0f);
			const FVector HullB(Spec.HullCentreOffsetM + Half, 0.0f, 0.0f);

			const float MinDistance = AsteroidSegmentDistance(R0, R1, HullA, HullB, OutMinAlpha);
			OutMinGapM = MinDistance - ContactRadius;
			if (MinDistance > ContactRadius)
			{
				return;
			}

			// The distance from a point moving on a line to a segment is convex in time: it falls until OutMinAlpha. The
			// first contact is the earliest time on [0, OutMinAlpha] at the contact radius.
			if (DistanceToHullSegment(Spec, R0) <= ContactRadius)
			{
				OutContactAlpha = 0.0f;
				return;
			}
			float Lo = 0.0f;
			float Hi = OutMinAlpha;
			for (int32 Step = 0; Step < AsteroidContactBisections; ++Step)
			{
				const float Mid = 0.5f * (Lo + Hi);
				if (DistanceToHullSegment(Spec, FMath::Lerp(R0, R1, Mid)) <= ContactRadius)
				{
					Hi = Mid;
				}
				else
				{
					Lo = Mid;
				}
			}
			OutContactAlpha = Hi;
			return;
		}

		// Compound hull, in the hull frame
		const FAsteroidHullShape& S = Spec.HullShape;
		const FVector A = R0 - S.HullFrameOriginM;
		const FVector B = R1 - S.HullFrameOriginM;

		// Broad phase: a path far from the bounding sphere (most rocks, most steps) skips the parts
		FVector BoundsCentre;
		float BoundsRadius = 0.0f;
		AsteroidHullBounds(S, BoundsCentre, BoundsRadius);
		const FVector OnPath = FMath::ClosestPointOnSegment(BoundsCentre, A, B);
		const float BoundsGap = static_cast<float>((OnPath - BoundsCentre).Size()) - BoundsRadius - RockRadiusM;
		if (BoundsGap > AsteroidBroadPhaseMarginM)
		{
			const double Length = (B - A).Size();
			OutMinAlpha = Length > UE_KINDA_SMALL_NUMBER ? static_cast<float>(FMath::Clamp((OnPath - A).Size() / Length, 0.0, 1.0)) : 0.0f;
			OutMinGapM = BoundsGap;	// a lower bound, far beyond any near-miss or threat distance
			return;
		}

		// Each part is convex, so its distance along the path is convex in time: golden-section for the closest approach,
		// bisection on [0, closest] for the first touch. The hull's closest approach and first touch are the parts' minima.
		OutMinGapM = UE_BIG_NUMBER;
		for (int32 Part = 0; Part < AsteroidHullPartCount; ++Part)
		{
			auto At = [&S, Part, &A, &B](float Alpha)
			{
				return AsteroidHullPartDistance(S, Part, FMath::Lerp(A, B, static_cast<double>(Alpha)));
			};

			constexpr float Golden = 0.618034f;
			float Lo = 0.0f;
			float Hi = 1.0f;
			float X1 = Hi - Golden * (Hi - Lo);
			float X2 = Lo + Golden * (Hi - Lo);
			float F1 = At(X1);
			float F2 = At(X2);
			for (int32 Step = 0; Step < AsteroidGoldenSteps; ++Step)
			{
				if (F1 < F2)
				{
					Hi = X2;
					X2 = X1;
					F2 = F1;
					X1 = Hi - Golden * (Hi - Lo);
					F1 = At(X1);
				}
				else
				{
					Lo = X1;
					X1 = X2;
					F1 = F2;
					X2 = Lo + Golden * (Hi - Lo);
					F2 = At(X2);
				}
			}
			float BestAlpha = 0.5f * (Lo + Hi);
			float Best = At(BestAlpha);
			const float AtStart = At(0.0f);
			const float AtEnd = At(1.0f);
			if (AtStart <= Best)
			{
				BestAlpha = 0.0f;
				Best = AtStart;
			}
			if (AtEnd < Best)
			{
				BestAlpha = 1.0f;
				Best = AtEnd;
			}

			const float Gap = Best - RockRadiusM;
			if (Gap < OutMinGapM)
			{
				OutMinGapM = Gap;
				OutMinAlpha = BestAlpha;
			}
			if (Gap > 0.0f)
			{
				continue;
			}

			float Contact = 0.0f;
			if (AtStart > RockRadiusM)
			{
				float Clear = 0.0f;
				float Touching = BestAlpha;
				for (int32 Step = 0; Step < AsteroidContactBisections; ++Step)
				{
					const float Mid = 0.5f * (Clear + Touching);
					if (At(Mid) <= RockRadiusM)
					{
						Touching = Mid;
					}
					else
					{
						Clear = Mid;
					}
				}
				Contact = Touching;
			}
			OutContactAlpha = OutContactAlpha < 0.0f ? Contact : FMath::Min(OutContactAlpha, Contact);
		}
	}

	EShipDamageZone ZoneForContact(const FAsteroidFieldSpec& Spec, const FVector& ContactShip, const FVector& RelVelShip,
		float RockRadiusM, float SideRoll)
	{
		// 1. From behind (a slow ship and a fast rock catching up): the engine bay
		if (RelVelShip.X > 0.0)
		{
			return EShipDamageZone::EngineBay;
		}

		if (Spec.bCompoundHull)
		{
			// 2. The part the rock touched, and which way that bit of hull faces
			const FAsteroidHullPoint Hull = QueryHull(Spec, ContactShip);
			const bool bPort = (ContactShip.Y - Spec.HullShape.HullFrameOriginM.Y) < 0.0;
			const EShipDamageZone Thruster = bPort ? EShipDamageZone::ThrusterLeft : EShipDamageZone::ThrusterRight;
			if (Hull.Part == EAsteroidHullPart::Pod)
			{
				return Thruster;
			}
			if (Hull.Part == EAsteroidHullPart::Wing)
			{
				return SideRoll < Spec.WingThrusterShare ? Thruster : EShipDamageZone::CargoHold;
			}

			// Dead on: a cone contact (forward of the fuselage) from a rock that came in close to the nose axis
			if (Hull.Part == EAsteroidHullPart::Cone)
			{
				const FAsteroidHullShape& S = Spec.HullShape;
				const FVector CentreHf = ContactShip - S.HullFrameOriginM;
				const float SurfaceX = static_cast<float>((Hull.SurfaceM - S.HullFrameOriginM).X);
				const float Off = static_cast<float>(FVector2D(CentreHf.Y, CentreHf.Z - S.FuselageCentreZM).Size());
				if (SurfaceX > S.FuselageForeXM && Off < Spec.NoseDeadOnRho * (S.FuselageRadiusM + RockRadiusM))
				{
					return EShipDamageZone::Nose;
				}
			}

			const float FacingCos = FMath::Cos(FMath::DegreesToRadians(Spec.NoseFacingDeg));
			if (Hull.Normal.X >= FacingCos)
			{
				return EShipDamageZone::Nose;
			}
			if (Hull.Normal.X <= -FacingCos)
			{
				return EShipDamageZone::EngineBay;
			}
			const float AroundDeg = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Hull.Normal.Z), static_cast<float>(Hull.Normal.Y)));
			if (FMath::Abs(AroundDeg - 90.0f) <= Spec.BodyTopBottomHalfAngleDeg)
			{
				return EShipDamageZone::Antenna;
			}
			if (FMath::Abs(AroundDeg + 90.0f) <= Spec.BodyTopBottomHalfAngleDeg)
			{
				return EShipDamageZone::CargoHold;
			}

			// 3. A flank hit: the rock grazes the shoulder and scrapes down the side (seeded per rock)
			float Edge = Spec.ScrapeCabinShare;
			if (SideRoll < Edge)
			{
				return bPort ? EShipDamageZone::CabinPort : EShipDamageZone::CabinStarboard;
			}
			Edge += Spec.ScrapeHoldShare;
			if (SideRoll < Edge)
			{
				return EShipDamageZone::CargoHold;
			}
			Edge += Spec.ScrapeThrusterShare;
			if (SideRoll < Edge)
			{
				return Thruster;
			}
			Edge += Spec.ScrapeEngineBayShare;
			if (SideRoll < Edge)
			{
				return EShipDamageZone::EngineBay;
			}
			return EShipDamageZone::Nose;
		}

		// 2. Dead on: the nose
		const FVector Local = ContactShip - FVector(Spec.HullCentreOffsetM, 0.0f, 0.0f);
		const float Offset = static_cast<float>(FVector2D(Local.Y, Local.Z).Size());
		const float Rho = Offset / FMath::Max(Spec.HullRadiusM + RockRadiusM, KINDA_SMALL_NUMBER);
		if (Rho < Spec.NoseRho)
		{
			return EShipDamageZone::Nose;
		}

		// 3. By the angle round the nose axis: roof, belly, or a side (seeded split)
		const float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Local.Z), static_cast<float>(Local.Y)));
		if (FMath::Abs(AngleDeg - 90.0f) <= Spec.TopBottomHalfAngleDeg)
		{
			return EShipDamageZone::Antenna;
		}
		if (FMath::Abs(AngleDeg + 90.0f) <= Spec.TopBottomHalfAngleDeg)
		{
			return EShipDamageZone::CargoHold;
		}
		const bool bPort = Local.Y < 0.0;
		if (SideRoll < Spec.SideCabinShare)
		{
			return bPort ? EShipDamageZone::CabinPort : EShipDamageZone::CabinStarboard;
		}
		if (SideRoll < Spec.SideCabinShare + Spec.SideThrusterShare)
		{
			return bPort ? EShipDamageZone::ThrusterLeft : EShipDamageZone::ThrusterRight;
		}
		return EShipDamageZone::EngineBay;
	}

	EShipHitSeverity SeverityForContact(const FAsteroidFieldSpec& Spec, EAsteroidRockSize Size, float ClosingSpeedMs)
	{
		switch (Size)
		{
		case EAsteroidRockSize::Large:
			return ClosingSpeedMs >= Spec.LargeHeavyClosingMs ? EShipHitSeverity::Heavy : EShipHitSeverity::Light;
		case EAsteroidRockSize::Medium:
			return ClosingSpeedMs >= Spec.MediumHeavyClosingMs ? EShipHitSeverity::Heavy : EShipHitSeverity::Light;
		case EAsteroidRockSize::Small:
		default:
			return ClosingSpeedMs >= Spec.SmallHeavyClosingMs ? EShipHitSeverity::Heavy : EShipHitSeverity::Light;
		}
	}

	void PredictCollision(const FAsteroidFieldSpec& Spec, const FAsteroidShipPose& Ship, const FAsteroidRock& Rock,
		const FVector& RockPos, const FVector& RockVel, FAsteroidRadarContact& Contact)
	{
		using namespace TTMAsteroidTypesLocal;

		// Straight lines at the current relative velocity, in the ship frame (the ship holds its heading)
		const FQuat Inverse = Ship.Rotation.Inverse();
		const FVector R0 = Inverse.RotateVector(RockPos - Ship.Position);
		const FVector W = Inverse.RotateVector(RockVel - Ship.Velocity);
		const FVector R1 = R0 + W * AsteroidPredictHorizonS;

		float MinGap = 0.0f;
		float MinAlpha = 0.0f;
		float ContactAlpha = -1.0f;
		SweepAgainstHull(Spec, R0, R1, Rock.RadiusM, MinGap, MinAlpha, ContactAlpha);

		Contact.TimeToClosestS = MinAlpha * AsteroidPredictHorizonS;
		Contact.ClosestGapM = MinGap;
		Contact.TimeToContactS = ContactAlpha >= 0.0f ? ContactAlpha * AsteroidPredictHorizonS : -1.0f;
		Contact.bThreat = MinGap < Spec.ThreatMarginM;
	}

	const TCHAR* StateName(EAsteroidFieldState State)
	{
		switch (State)
		{
		case EAsteroidFieldState::None:		return TEXT("none");
		case EAsteroidFieldState::Planned:	return TEXT("planned");
		case EAsteroidFieldState::Active:	return TEXT("active");
		case EAsteroidFieldState::Passed:	return TEXT("passed");
		default:							return TEXT("?");
		}
	}

	const TCHAR* SizeName(EAsteroidRockSize Size)
	{
		switch (Size)
		{
		case EAsteroidRockSize::Small:	return TEXT("small");
		case EAsteroidRockSize::Medium:	return TEXT("medium");
		case EAsteroidRockSize::Large:	return TEXT("large");
		default:						return TEXT("?");
		}
	}

	const TCHAR* KindName(EAsteroidRockKind Kind)
	{
		switch (Kind)
		{
		case EAsteroidRockKind::Crosser:	return TEXT("crosser");
		case EAsteroidRockKind::Drifter:	return TEXT("drifter");
		case EAsteroidRockKind::Junk:		return TEXT("junk");
		case EAsteroidRockKind::Debug:		return TEXT("debug");
		default:							return TEXT("?");
		}
	}

	bool ParseSize(const FString& Text, EAsteroidRockSize& OutSize)
	{
		if (Text.StartsWith(TEXT("s"), ESearchCase::IgnoreCase))
		{
			OutSize = EAsteroidRockSize::Small;
			return true;
		}
		if (Text.StartsWith(TEXT("m"), ESearchCase::IgnoreCase))
		{
			OutSize = EAsteroidRockSize::Medium;
			return true;
		}
		if (Text.StartsWith(TEXT("l"), ESearchCase::IgnoreCase))
		{
			OutSize = EAsteroidRockSize::Large;
			return true;
		}
		return false;
	}
}
