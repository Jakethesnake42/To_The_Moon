// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/TaxiRoute.h"
#include "Components/SplineComponent.h"

namespace TTMTaxiRouteLocal
{
	/** Project() looks this many samples either side of its hint (about 40 m at 0.5 m spacing). */
	constexpr int32 TaxiRouteProjectWindow = 80;

	FVector2D TaxiRouteRotate(const FVector2D& V, double AngleRad)
	{
		const double C = FMath::Cos(AngleRad);
		const double S = FMath::Sin(AngleRad);
		return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C);
	}

	void TaxiRouteAddStraight(TArray<FVector2D>& Out, const FVector2D& From, const FVector2D& To, float StepM)
	{
		const double Length = FVector2D::Distance(From, To);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / StepM));
		for (int32 Index = (Out.Num() > 0 ? 1 : 0); Index <= Steps; ++Index)
		{
			Out.Add(FMath::Lerp(From, To, static_cast<double>(Index) / Steps));
		}
	}
}

FVector2D FShipTaxiRoute::GetPointAt(float AlongM, float* OutHeadingDeg, float* OutCurvature) const
{
	if (!IsValid())
	{
		if (OutHeadingDeg) { *OutHeadingDeg = 0.0f; }
		if (OutCurvature) { *OutCurvature = 0.0f; }
		return FVector2D::ZeroVector;
	}

	const int32 Last = Points.Num() - 1;
	if (AlongM >= Distances[Last])
	{
		// Past the end: straight on along the last heading
		const float Heading = Headings[Last];
		if (OutHeadingDeg) { *OutHeadingDeg = Heading; }
		if (OutCurvature) { *OutCurvature = 0.0f; }
		const double Rad = FMath::DegreesToRadians(Heading);
		return Points[Last] + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * (AlongM - Distances[Last]);
	}
	if (AlongM <= 0.0f)
	{
		if (OutHeadingDeg) { *OutHeadingDeg = Headings[0]; }
		if (OutCurvature) { *OutCurvature = 0.0f; }
		const double Rad = FMath::DegreesToRadians(Headings[0]);
		return Points[0] + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * AlongM;
	}

	// Binary search for the segment
	int32 Lo = 0;
	int32 Hi = Last;
	while (Hi - Lo > 1)
	{
		const int32 Mid = (Lo + Hi) / 2;
		if (Distances[Mid] <= AlongM)
		{
			Lo = Mid;
		}
		else
		{
			Hi = Mid;
		}
	}
	const float Span = FMath::Max(Distances[Hi] - Distances[Lo], KINDA_SMALL_NUMBER);
	const float T = FMath::Clamp((AlongM - Distances[Lo]) / Span, 0.0f, 1.0f);
	if (OutHeadingDeg)
	{
		*OutHeadingDeg = Headings[Lo] + FMath::FindDeltaAngleDegrees(Headings[Lo], Headings[Hi]) * T;
	}
	if (OutCurvature)
	{
		*OutCurvature = FMath::Lerp(Curvatures[Lo], Curvatures[Hi], T);
	}
	return FMath::Lerp(Points[Lo], Points[Hi], static_cast<double>(T));
}

int32 FShipTaxiRoute::Project(const FVector2D& P, int32 Hint, float& OutAlongM, float& OutCrossM) const
{
	OutAlongM = 0.0f;
	OutCrossM = 0.0f;
	if (!IsValid())
	{
		return 0;
	}

	const int32 Last = Points.Num() - 1;
	int32 First = 0;
	int32 End = Last - 1;
	if (Hint >= 0)
	{
		First = FMath::Clamp(Hint - TTMTaxiRouteLocal::TaxiRouteProjectWindow, 0, Last - 1);
		End = FMath::Clamp(Hint + TTMTaxiRouteLocal::TaxiRouteProjectWindow, 0, Last - 1);
	}

	double BestDistSq = TNumericLimits<double>::Max();
	int32 BestIndex = First;
	double BestT = 0.0;
	for (int32 Index = First; Index <= End; ++Index)
	{
		const FVector2D A = Points[Index];
		const FVector2D Segment = Points[Index + 1] - A;
		const double LengthSq = FMath::Max(Segment.SizeSquared(), 1.e-8);
		double T = FVector2D::DotProduct(P - A, Segment) / LengthSq;
		// Only the ends of the line extend past their segment (before the start, after the end)
		const double MinT = Index == 0 ? -1.e6 : 0.0;
		const double MaxT = Index == Last - 1 ? 1.e6 : 1.0;
		T = FMath::Clamp(T, MinT, MaxT);
		const double DistSq = FVector2D::DistSquared(P, A + Segment * T);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestIndex = Index;
			BestT = T;
		}
	}

	const FVector2D A = Points[BestIndex];
	const FVector2D Segment = Points[BestIndex + 1] - A;
	const double SegmentLength = FMath::Max(Segment.Size(), 1.e-4);
	const FVector2D Direction = Segment / SegmentLength;
	const FVector2D Foot = A + Segment * BestT;
	const FVector2D ToP = P - Foot;
	OutAlongM = static_cast<float>(Distances[BestIndex] + BestT * SegmentLength);
	OutCrossM = static_cast<float>(Direction.X * ToP.Y - Direction.Y * ToP.X);	// + = right of the line
	return BestT > 0.5 ? BestIndex + 1 : BestIndex;
}

int32 FShipTaxiRoute::ProjectAhead(const FVector2D& P, float MinAlongM, float& OutAlongM, float& OutCrossM) const
{
	OutAlongM = 0.0f;
	OutCrossM = 0.0f;
	if (!IsValid())
	{
		return 0;
	}

	const int32 Last = Points.Num() - 1;
	const double MinAlong = FMath::Clamp(static_cast<double>(MinAlongM), 0.0, static_cast<double>(Distances[Last]));
	double BestDistSq = TNumericLimits<double>::Max();
	int32 BestIndex = Last - 1;
	double BestT = 1.0;
	for (int32 Index = 0; Index < Last; ++Index)
	{
		if (Distances[Index + 1] < MinAlong)
		{
			continue;
		}
		const FVector2D A = Points[Index];
		const FVector2D Segment = Points[Index + 1] - A;
		const double LengthSq = FMath::Max(Segment.SizeSquared(), 1.e-8);
		const double SegmentLength = FMath::Sqrt(LengthSq);
		// The segment's part at or after MinAlong; only the line's end extends (straight on along the runway)
		const double MinT = FMath::Clamp((MinAlong - Distances[Index]) / SegmentLength, 0.0, 1.0);
		const double MaxT = Index == Last - 1 ? 1.e6 : 1.0;
		const double T = FMath::Clamp(FVector2D::DotProduct(P - A, Segment) / LengthSq, MinT, MaxT);
		const double DistSq = FVector2D::DistSquared(P, A + Segment * T);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestIndex = Index;
			BestT = T;
		}
	}

	const FVector2D A = Points[BestIndex];
	const FVector2D Segment = Points[BestIndex + 1] - A;
	const double SegmentLength = FMath::Max(Segment.Size(), 1.e-4);
	const FVector2D Direction = Segment / SegmentLength;
	const FVector2D ToP = P - (A + Segment * BestT);
	const double Side = Direction.X * ToP.Y - Direction.Y * ToP.X;
	OutAlongM = static_cast<float>(Distances[BestIndex] + BestT * SegmentLength);
	OutCrossM = static_cast<float>(Side >= 0.0 ? ToP.Size() : -ToP.Size());
	return FMath::Min(BestT > 0.5 ? BestIndex + 1 : BestIndex, Last);
}

FShipTaxiRoute FShipTaxiRoute::FromPolyline(const TArray<FVector2D>& Corners, float FilletRadiusM, float StepM)
{
	using namespace TTMTaxiRouteLocal;

	FShipTaxiRoute Route;
	if (Corners.Num() < 2)
	{
		return Route;
	}
	StepM = FMath::Max(StepM, 0.05f);

	FVector2D Cursor = Corners[0];
	for (int32 Index = 1; Index < Corners.Num() - 1; ++Index)
	{
		const FVector2D A = Corners[Index - 1];
		const FVector2D B = Corners[Index];
		const FVector2D C = Corners[Index + 1];
		const FVector2D D0 = (B - A).GetSafeNormal();
		const FVector2D D1 = (C - B).GetSafeNormal();
		const double Cross = D0.X * D1.Y - D0.Y * D1.X;
		const double Turn = FMath::Atan2(Cross, FVector2D::DotProduct(D0, D1));	// + = right
		if (FMath::Abs(Turn) < 1.e-3)
		{
			continue;
		}
		// The arc's tangent length, never more than half of either leg
		double Radius = FilletRadiusM;
		double Tangent = Radius * FMath::Tan(FMath::Abs(Turn) * 0.5);
		const double MaxTangent = 0.5 * FMath::Min(FVector2D::Distance(A, B), FVector2D::Distance(B, C));
		if (Tangent > MaxTangent)
		{
			Tangent = MaxTangent;
			Radius = Tangent / FMath::Tan(FMath::Abs(Turn) * 0.5);
		}
		const FVector2D ArcStart = B - D0 * Tangent;
		const double Sign = Turn > 0.0 ? 1.0 : -1.0;
		const FVector2D RightNormal(-D0.Y, D0.X);
		const FVector2D Centre = ArcStart + RightNormal * (Sign * Radius);

		TaxiRouteAddStraight(Route.Points, Cursor, ArcStart, StepM);
		const double ArcLength = Radius * FMath::Abs(Turn);
		const int32 ArcSteps = FMath::Max(2, FMath::CeilToInt(ArcLength / StepM));
		const FVector2D StartVector = ArcStart - Centre;
		for (int32 Step = 1; Step <= ArcSteps; ++Step)
		{
			const double Angle = Turn * static_cast<double>(Step) / ArcSteps;
			Route.Points.Add(Centre + TaxiRouteRotate(StartVector, Angle));
		}
		Cursor = Route.Points.Last();
	}
	TaxiRouteAddStraight(Route.Points, Cursor, Corners.Last(), StepM);
	Route.Finish();
	return Route;
}

FShipTaxiRoute FShipTaxiRoute::MakeDefault()
{
	// HF metres (E2 art layout) minus the mains' HF X 9: the line starts 3 m forward of the tail (HF 3), taxiway A is at
	// HF 60, the runway centreline at HF Y -322.5 (port of the gate heading), the line-up point 55 m along the runway
	// (HF X 115): 30 m of straight after the turn, so the mains are lined up behind the nose wheel when it stops
	const TArray<FVector2D> Corners = {
		FVector2D(-6.0, 0.0),
		FVector2D(51.0, 0.0),
		FVector2D(51.0, -322.5),
		FVector2D(106.0, -322.5)
	};
	FShipTaxiRoute Route = FromPolyline(Corners, 25.0f, 0.5f);
	Route.Source = TEXT("default (E2 layout)");

	// The hold-short bar: on taxiway A, 52.5 m short of the runway centreline (HF Y -270)
	float Along = 0.0f;
	float Cross = 0.0f;
	Route.Project(FVector2D(51.0, -270.0), -1, Along, Cross);
	Route.HoldShortAlongM = Along;
	return Route;
}

void FShipTaxiRoute::Finish()
{
	const int32 Count = Points.Num();
	Headings.SetNumZeroed(Count);
	Distances.SetNumZeroed(Count);
	Curvatures.SetNumZeroed(Count);
	if (Count < 2)
	{
		return;
	}

	for (int32 Index = 1; Index < Count; ++Index)
	{
		Distances[Index] = Distances[Index - 1] + static_cast<float>(FVector2D::Distance(Points[Index - 1], Points[Index]));
	}
	for (int32 Index = 0; Index < Count - 1; ++Index)
	{
		const FVector2D D = Points[Index + 1] - Points[Index];
		Headings[Index] = FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(D.Y, D.X)));
	}
	Headings[Count - 1] = Headings[Count - 2];
	for (int32 Index = 1; Index < Count - 1; ++Index)
	{
		const float Ds = FMath::Max(Distances[Index + 1] - Distances[Index - 1], KINDA_SMALL_NUMBER);
		const float Dh = FMath::FindDeltaAngleDegrees(Headings[Index - 1], Headings[Index]);
		Curvatures[Index] = FMath::DegreesToRadians(Dh) / (0.5f * Ds);
	}
}

ATaxiRoute::ATaxiRoute()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	Spline->SetMobility(EComponentMobility::Movable);
	RootComponent = Spline;
	Tags.Add(TEXT("ShipExterior_Ground"));
}
