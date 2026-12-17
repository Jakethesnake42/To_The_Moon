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

		const double ShipX = Aim.ShipPos.X;
		const double SpeedX = FMath::Max(Aim.ShipVel.X, 10.0);
		int32 Turned = 0;
		for (FAsteroidRock& Rock : Rocks)
		{
			if (Rock.Kind != EAsteroidRockKind::Crosser || Rock.bTurned || Rock.CrossX < WindowStart || Rock.CrossX >= WindowEnd
				|| Rock.CrossX < ShipX + 50.0)
			{
				continue;
			}
			// Where the ship will be when it reaches the crossing point (holding its velocity), plus the generated miss
			const double TimeToShip = (Rock.CrossX - ShipX) / SpeedX;
			const FVector ShipThere = Aim.ShipPos + Aim.ShipVel * TimeToShip;
			const FVector Target(Rock.CrossX, ShipThere.Y + Rock.AimMissM.X, ShipThere.Z + Rock.AimMissM.Y);
			const FVector Here = Rock.GetPositionAt(Aim.ServerTime);
			FVector NewV = (Target - Here) / TimeToShip;
			NewV.X = 0.0;
			NewV = NewV.GetClampedToMaxSize(FMath::Max(static_cast<double>(Spec.ReaimMaxDriftMs), Rock.V.Size()));
			Rock.TurnServerTime = Aim.ServerTime;
			Rock.V2 = NewV;
			Rock.bTurned = true;
			++Turned;
		}
		return Turned;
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

	void SweepAgainstHull(const FAsteroidFieldSpec& Spec, const FVector& R0, const FVector& R1, float ContactRadius,
		float& OutMinDistance, float& OutMinAlpha, float& OutContactAlpha)
	{
		using namespace TTMAsteroidTypesLocal;

		const float Half = Spec.GetHullHalfSegmentM();
		const FVector HullA(Spec.HullCentreOffsetM - Half, 0.0f, 0.0f);
		const FVector HullB(Spec.HullCentreOffsetM + Half, 0.0f, 0.0f);

		OutMinDistance = AsteroidSegmentDistance(R0, R1, HullA, HullB, OutMinAlpha);
		OutContactAlpha = -1.0f;
		if (OutMinDistance > ContactRadius)
		{
			return;
		}

		// The distance from a point moving on a line to a segment is convex in time: it falls until OutMinAlpha. The first
		// contact is the earliest time on [0, OutMinAlpha] at the contact radius.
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
	}

	EShipDamageZone ZoneForContact(const FAsteroidFieldSpec& Spec, const FVector& ContactShip, const FVector& RelVelShip,
		float RockRadiusM, float SideRoll)
	{
		// 1. From behind (a slow ship and a fast rock catching up): the engine bay
		if (RelVelShip.X > 0.0)
		{
			return EShipDamageZone::EngineBay;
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
		const float ContactRadius = Spec.HullRadiusM + Rock.RadiusM;

		float MinDistance = 0.0f;
		float MinAlpha = 0.0f;
		float ContactAlpha = -1.0f;
		SweepAgainstHull(Spec, R0, R1, ContactRadius, MinDistance, MinAlpha, ContactAlpha);

		Contact.TimeToClosestS = MinAlpha * AsteroidPredictHorizonS;
		Contact.ClosestGapM = MinDistance - ContactRadius;
		Contact.TimeToContactS = ContactAlpha >= 0.0f ? ContactAlpha * AsteroidPredictHorizonS : -1.0f;
		Contact.bThreat = MinDistance < ContactRadius + Spec.ThreatMarginM;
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
