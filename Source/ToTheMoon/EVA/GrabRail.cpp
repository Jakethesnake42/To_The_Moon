// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/GrabRail.h"
#include "EVA/EvaWorldSubsystem.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMGrabRailLocal
{
	/** /Engine/BasicShapes/Cylinder is 100 cm tall and 100 cm across. */
	constexpr float TTMGrabRailCylinderSizeCm = 100.0f;
	/** The cached bounds grow by this much (cm) so a reach test never culls a rail it should find. */
	constexpr float TTMGrabRailBoundsPadCm = 10.0f;

	/** Rail kit geometry (Art/FirstPlayable/build_eva.py, RAIL_Z): every piece's pivot is on the hull, the tube axis 12.5 cm
	 *  out along +Z. The spline is the tube axis, so the pieces are drawn this far down the spline's up vector. */
	constexpr float TTMGrabRailAxisHeightCm = 12.5f;
	/** SM_GrabRail_Tube runs X 0 to 100. */
	constexpr float TTMGrabRailTubeMeshLengthCm = 100.0f;
	/** SM_GrabRail_TJunction's through-tube runs X -30 to +30. */
	constexpr float TTMGrabRailTJunctionHalfCm = 30.0f;
	/** SM_GrabRail_Corner90: a quarter turn at radius 25 (tube axis), so it covers this much rail. */
	constexpr float TTMGrabRailCornerArcCm = UE_HALF_PI * 25.0f;

	/** A bent tube piece is cut shorter until its two ends differ by at most this much in direction (deg). */
	constexpr float TTMGrabRailMaxPieceBendDeg = 30.0f;
	constexpr int32 TTMGrabRailMaxPiecesPerRun = 512;
	/** Standoffs this close to a hidden span's edge (cm) are skipped too (the fitting has its own). */
	constexpr float TTMGrabRailStandoffSpanMarginCm = 3.0f;

	/** Roll (radians) that turns a spline mesh's base frame (from UpDir and Dir) so the mesh's +Z lies along WantUp. */
	float TTMGrabRailRollFor(const FVector& UpDir, const FVector& Dir, const FVector& WantUp)
	{
		const FVector BaseX = FVector::CrossProduct(UpDir, Dir).GetSafeNormal();
		const FVector BaseY = FVector::CrossProduct(Dir, BaseX).GetSafeNormal();
		return FMath::Atan2(static_cast<float>(FVector::DotProduct(WantUp, BaseX)), static_cast<float>(FVector::DotProduct(WantUp, BaseY)));
	}
}

AGrabRail::AGrabRail()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	SetRootComponent(Spline);

	RailMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RailMesh"));
	RailMesh->SetupAttachment(Spline);
	RailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RailMesh->SetCanEverAffectNavigation(false);
	RailMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		RailMesh->SetStaticMesh(CylinderMesh.Object);
	}

	StandoffMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("StandoffMesh"));
	StandoffMesh->SetupAttachment(Spline);
	StandoffMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StandoffMesh->SetCanEverAffectNavigation(false);
	// Art review (EVA_Brief Review 1): standoffs get no LOD, only a 25 m draw distance.
	StandoffMesh->SetCullDistances(0, 2500);

	TubeMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_GrabRail_Tube")));
	StandoffMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_GrabRail_Standoff")));
	TJunctionMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_GrabRail_TJunction")));
	Corner90MeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_GrabRail_Corner90")));
	EndHoopMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_GrabRail_EndHoop")));
}

float AGrabRail::GetLengthCm() const
{
	return Spline ? Spline->GetSplineLength() : 0.0f;
}

bool AGrabRail::IsClosedLoop() const
{
	return Spline && Spline->IsClosedLoop();
}

float AGrabRail::FindDistanceClosestTo(const FVector& WorldPoint) const
{
	if (!Spline)
	{
		return 0.0f;
	}
	const float Key = Spline->FindInputKeyClosestToWorldLocation(WorldPoint);
	return NormalizeDistance(Spline->GetDistanceAlongSplineAtSplineInputKey(Key));
}

FVector AGrabRail::GetPointAt(float DistanceCm) const
{
	return Spline ? Spline->GetLocationAtDistanceAlongSpline(NormalizeDistance(DistanceCm), ESplineCoordinateSpace::World) : GetActorLocation();
}

FVector AGrabRail::GetTangentAt(float DistanceCm) const
{
	return Spline ? Spline->GetDirectionAtDistanceAlongSpline(NormalizeDistance(DistanceCm), ESplineCoordinateSpace::World).GetSafeNormal() : FVector::ForwardVector;
}

FVector AGrabRail::GetOutAt(float DistanceCm) const
{
	return Spline ? Spline->GetUpVectorAtDistanceAlongSpline(NormalizeDistance(DistanceCm), ESplineCoordinateSpace::World).GetSafeNormal() : FVector::UpVector;
}

FVector AGrabRail::GetSideAt(float DistanceCm) const
{
	return Spline ? Spline->GetRightVectorAtDistanceAlongSpline(NormalizeDistance(DistanceCm), ESplineCoordinateSpace::World).GetSafeNormal() : FVector::RightVector;
}

float AGrabRail::NormalizeDistance(float DistanceCm) const
{
	const float Length = GetLengthCm();
	if (Length <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	if (IsClosedLoop())
	{
		const float Wrapped = FMath::Fmod(DistanceCm, Length);
		return Wrapped < 0.0f ? Wrapped + Length : Wrapped;
	}
	return FMath::Clamp(DistanceCm, 0.0f, Length);
}

void AGrabRail::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildRail();
}

void AGrabRail::BeginPlay()
{
	Super::BeginPlay();
	RebuildRail();
	if (UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(this))
	{
		Eva->RegisterRail(this);
	}
}

void AGrabRail::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(this))
	{
		Eva->UnregisterRail(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AGrabRail::ClearLook()
{
	if (RailMesh)
	{
		RailMesh->ClearInstances();
	}
	if (StandoffMesh)
	{
		StandoffMesh->ClearInstances();
	}
	for (USplineMeshComponent* Piece : TubePieces)
	{
		if (IsValid(Piece))
		{
			Piece->DestroyComponent();
		}
	}
	TubePieces.Reset();
	for (UStaticMeshComponent* Piece : FittingPieces)
	{
		if (IsValid(Piece))
		{
			Piece->DestroyComponent();
		}
	}
	FittingPieces.Reset();
}

void AGrabRail::RebuildRail()
{
	using namespace TTMGrabRailLocal;
	CachedBounds = FBox(ForceInit);
	ClearLook();
	if (!Spline)
	{
		return;
	}
	const float Length = Spline->GetSplineLength();
	const int32 Segments = FMath::Max(1, FMath::CeilToInt(Length / FMath::Max(LookSegmentCm, 10.0f)));
	const float Step = Length / Segments;
	for (int32 Index = 0; Index <= Segments; ++Index)
	{
		CachedBounds += Spline->GetLocationAtDistanceAlongSpline(Index * Step, ESplineCoordinateSpace::World);
	}
	CachedBounds = CachedBounds.ExpandBy(TTMGrabRailBoundsPadCm);

	if (BuildKitLook())
	{
		return;
	}

	// Placeholder: cylinder segments along the spline
	if (!RailMesh || Step <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	const float Thick = RailThicknessCm / TTMGrabRailCylinderSizeCm;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const FVector Point = Spline->GetLocationAtDistanceAlongSpline(Index * Step, ESplineCoordinateSpace::World);
		const FVector Next = Spline->GetLocationAtDistanceAlongSpline((Index + 1) * Step, ESplineCoordinateSpace::World);
		const FVector Along = Next - Point;
		const float SegLength = Along.Size();
		if (SegLength > KINDA_SMALL_NUMBER)
		{
			// The cylinder's axis is Z: rotate Z onto the segment
			const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Along / SegLength);
			const FTransform InstanceWorld(Rotation, (Point + Next) * 0.5f, FVector(Thick, Thick, SegLength / TTMGrabRailCylinderSizeCm));
			RailMesh->AddInstance(InstanceWorld, /*bWorldSpace*/ true);
		}
	}
}

void AGrabRail::ResolveFitting(const FGrabRailFitting& Fitting, float Length, float& OutDistanceCm, float& OutSign) const
{
	OutSign = 1.0f;
	switch (Fitting.Anchor)
	{
	case EGrabRailFittingAnchor::Start:
		OutDistanceCm = 0.0f;
		// An end hoop at the start points back, away from the rail
		OutSign = Fitting.Piece == EGrabRailFittingPiece::EndHoop ? -1.0f : 1.0f;
		break;
	case EGrabRailFittingAnchor::End:
		OutDistanceCm = Length;
		break;
	default:
		OutDistanceCm = NormalizeDistance(Fitting.DistanceCm);
		break;
	}
}

void AGrabRail::GatherHiddenSpans(float Length, TArray<FVector2f>& OutSpans) const
{
	using namespace TTMGrabRailLocal;
	OutSpans.Reset();
	const bool bLoop = IsClosedLoop();
	auto AddSpan = [&OutSpans, Length, bLoop](float From, float To)
	{
		if (To <= From)
		{
			return;
		}
		if (bLoop && From < 0.0f)
		{
			OutSpans.Add(FVector2f(From + Length, Length));
			From = 0.0f;
		}
		if (bLoop && To > Length)
		{
			OutSpans.Add(FVector2f(0.0f, To - Length));
			To = Length;
		}
		From = FMath::Clamp(From, 0.0f, Length);
		To = FMath::Clamp(To, 0.0f, Length);
		if (To > From)
		{
			OutSpans.Add(FVector2f(From, To));
		}
	};

	if (!bLoop)
	{
		AddSpan(0.0f, TubeTrimStartCm);
		AddSpan(Length - TubeTrimEndCm, Length);
	}
	for (const FGrabRailFitting& Fitting : Fittings)
	{
		float Distance = 0.0f;
		float Sign = 1.0f;
		ResolveFitting(Fitting, Length, Distance, Sign);
		if (Fitting.Piece == EGrabRailFittingPiece::TJunction)
		{
			AddSpan(Distance - TTMGrabRailTJunctionHalfCm, Distance + TTMGrabRailTJunctionHalfCm);
		}
		else if (Fitting.Piece == EGrabRailFittingPiece::Corner90)
		{
			AddSpan(Sign > 0.0f ? Distance : Distance - TTMGrabRailCornerArcCm, Sign > 0.0f ? Distance + TTMGrabRailCornerArcCm : Distance);
		}
	}

	// Sort and merge
	OutSpans.Sort([](const FVector2f& A, const FVector2f& B) { return A.X < B.X; });
	TArray<FVector2f> Merged;
	for (const FVector2f& Span : OutSpans)
	{
		if (Merged.Num() > 0 && Span.X <= Merged.Last().Y)
		{
			Merged.Last().Y = FMath::Max(Merged.Last().Y, Span.Y);
		}
		else
		{
			Merged.Add(Span);
		}
	}
	OutSpans = MoveTemp(Merged);
}

bool AGrabRail::BuildKitLook()
{
	using namespace TTMGrabRailLocal;
	UStaticMesh* Tube = TTMFlightDeckAssets::LoadMeshIfPresent(TubeMeshAsset);
	if (!Tube || !Spline || !GetWorld() || IsTemplate())
	{
		return false;
	}
	const float Length = Spline->GetSplineLength();
	if (Length < 1.0f)
	{
		return false;
	}
	const EComponentMobility::Type Mobility = Spline->Mobility;
	const float Down = -TTMGrabRailAxisHeightCm;

	TArray<FVector2f> Hidden;
	GatherHiddenSpans(Length, Hidden);
	TArray<FVector2f> Visible;
	float Cursor = 0.0f;
	for (const FVector2f& Span : Hidden)
	{
		if (Span.X > Cursor + 0.5f)
		{
			Visible.Add(FVector2f(Cursor, Span.X));
		}
		Cursor = FMath::Max(Cursor, Span.Y);
	}
	if (Length > Cursor + 0.5f)
	{
		Visible.Add(FVector2f(Cursor, Length));
	}

	// ---- The tube: SM_GrabRail_Tube bent along the spline (spline-local space; the pieces sit at the spline's origin)
	const float MaxPiece = FMath::Max(TubePieceMaxCm, 10.0f);
	const float MaxBendCos = FMath::Cos(FMath::DegreesToRadians(TTMGrabRailMaxPieceBendDeg));
	for (const FVector2f& Run : Visible)
	{
		const float RunLength = Run.Y - Run.X;
		int32 Pieces = FMath::Max(1, FMath::CeilToInt(RunLength / MaxPiece));
		// Tight bends get shorter pieces (a spline mesh twists badly over a big bend)
		while (Pieces < TTMGrabRailMaxPiecesPerRun)
		{
			bool bTooBent = false;
			FVector Previous = Spline->GetDirectionAtDistanceAlongSpline(Run.X, ESplineCoordinateSpace::Local);
			for (int32 Index = 1; Index <= Pieces && !bTooBent; ++Index)
			{
				const FVector Dir = Spline->GetDirectionAtDistanceAlongSpline(Run.X + RunLength * Index / Pieces, ESplineCoordinateSpace::Local);
				bTooBent = FVector::DotProduct(Previous, Dir) < MaxBendCos;
				Previous = Dir;
			}
			if (!bTooBent || RunLength / Pieces < 5.0f)
			{
				break;
			}
			Pieces *= 2;
		}
		Pieces = FMath::Min(Pieces, TTMGrabRailMaxPiecesPerRun);

		const float PieceLength = RunLength / Pieces;
		for (int32 Index = 0; Index < Pieces; ++Index)
		{
			const float D0 = Run.X + PieceLength * Index;
			const float D1 = D0 + PieceLength;
			const FVector P0 = Spline->GetLocationAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local);
			const FVector P1 = Spline->GetLocationAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local);
			const FVector Dir0 = Spline->GetDirectionAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local).GetSafeNormal();
			const FVector Dir1 = Spline->GetDirectionAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local).GetSafeNormal();
			const FVector Up0 = Spline->GetUpVectorAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local).GetSafeNormal();
			const FVector Up1 = Spline->GetUpVectorAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local).GetSafeNormal();

			// One up direction for the piece, then a roll at each end so the mesh's +Z meets the spline's up exactly
			FVector UpDir = (Up0 + Up1).GetSafeNormal();
			if (UpDir.IsNearlyZero() || FMath::Abs(FVector::DotProduct(UpDir, Dir0)) > 0.95 || FMath::Abs(FVector::DotProduct(UpDir, Dir1)) > 0.95)
			{
				UpDir = Up0;
			}
			const float Roll0 = TTMGrabRailRollFor(UpDir, Dir0, Up0);
			const float Roll1 = Roll0 + FMath::FindDeltaAngleRadians(Roll0, TTMGrabRailRollFor(UpDir, Dir1, Up1));

			USplineMeshComponent* Piece = NewObject<USplineMeshComponent>(this, NAME_None, RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
			Piece->SetMobility(Mobility);
			Piece->SetupAttachment(Spline);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCanEverAffectNavigation(false);
			Piece->SetbNeverNeedsCookedCollisionData(true);
			Piece->SetStaticMesh(Tube);
			Piece->SetForwardAxis(ESplineMeshAxis::X, false);
			Piece->SetBoundaryMin(0.0f, false);
			Piece->SetBoundaryMax(TTMGrabRailTubeMeshLengthCm, false);
			Piece->SetSplineUpDir(UpDir, false);
			Piece->SetStartAndEnd(P0, Dir0 * PieceLength, P1, Dir1 * PieceLength, false);
			Piece->SetStartRoll(Roll0, false);
			Piece->SetEndRoll(Roll1, false);
			// The offset is applied in the un-rolled frame: put it along the rolled +Z (down onto the hull)
			Piece->SetStartOffset(FVector2D(Down * FMath::Sin(Roll0), Down * FMath::Cos(Roll0)), false);
			Piece->SetEndOffset(FVector2D(Down * FMath::Sin(Roll1), Down * FMath::Cos(Roll1)), false);
			Piece->RegisterComponent();
			Piece->UpdateMesh();
			TubePieces.Add(Piece);
		}
	}

	// ---- Standoffs, evenly about every StandoffSpacingCm, not where a fitting or a trim is
	if (StandoffMesh && TTMFlightDeckAssets::ApplyMesh(StandoffMesh, StandoffMeshAsset) != nullptr)
	{
		const bool bLoop = IsClosedLoop();
		const int32 Gaps = FMath::Max(1, FMath::RoundToInt(Length / FMath::Max(StandoffSpacingCm, 25.0f)));
		const int32 Count = bLoop ? Gaps : Gaps + 1;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Distance = Length * Index / Gaps;
			const bool bUnderFitting = Hidden.ContainsByPredicate([Distance](const FVector2f& Span)
			{
				return Distance > Span.X - TTMGrabRailStandoffSpanMarginCm && Distance < Span.Y + TTMGrabRailStandoffSpanMarginCm;
			});
			if (bUnderFitting)
			{
				continue;
			}
			const FVector Point = Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local);
			const FVector Dir = Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local);
			const FVector Up = Spline->GetUpVectorAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local).GetSafeNormal();
			StandoffMesh->AddInstance(FTransform(FRotationMatrix::MakeFromXZ(Dir, Up).ToQuat(), Point + Up * Down), /*bWorldSpace*/ false);
		}
	}

	// ---- Fittings
	for (const FGrabRailFitting& Fitting : Fittings)
	{
		const TSoftObjectPtr<UStaticMesh>& Asset = Fitting.Piece == EGrabRailFittingPiece::TJunction ? TJunctionMeshAsset
			: (Fitting.Piece == EGrabRailFittingPiece::Corner90 ? Corner90MeshAsset : EndHoopMeshAsset);
		UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(Asset);
		if (!Mesh)
		{
			continue;
		}
		float Distance = 0.0f;
		float Sign = 1.0f;
		ResolveFitting(Fitting, Length, Distance, Sign);
		const FVector Point = Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local);
		const FVector Along = Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local) * Sign;
		const FVector Up = Spline->GetUpVectorAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local).GetSafeNormal();
		// +Y of the pieces is the spline's right when they point along the spline; bOtherSide mirrors them (no text on them)
		const float SideScale = (Fitting.bOtherSide ? -1.0f : 1.0f) * Sign;

		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
		Piece->SetMobility(Mobility);
		Piece->SetupAttachment(Spline);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetStaticMesh(Mesh);
		Piece->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromXZ(Along, Up).ToQuat(), Point + Up * Down, FVector(1.0f, SideScale, 1.0f)));
		Piece->RegisterComponent();
		FittingPieces.Add(Piece);
	}
	return true;
}
