// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/ShipExteriorVolume.h"
#include "Preflight/HoldDoor.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AShipExteriorVolume::AShipExteriorVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	OverboardBox = CreateDefaultSubobject<UBoxComponent>(TEXT("OverboardBox"));
	SetRootComponent(OverboardBox);
	OverboardBox->SetBoxExtent(FVector(150.0f, 150.0f, 150.0f));
	OverboardBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OverboardBox->SetGenerateOverlapEvents(false);
	OverboardBox->SetCanEverAffectNavigation(false);
	OverboardBox->SetHiddenInGame(true);
	OverboardBox->ShapeColor = FColor(255, 70, 70);

	// Pawns only: crates (PhysicsBody), Use and camera traces ignore it. Off until the ship is in space.
	PawnBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("PawnBlocker"));
	PawnBlocker->SetupAttachment(OverboardBox);
	PawnBlocker->SetBoxExtent(FVector(5.0f, 150.0f, 150.0f));
	PawnBlocker->SetRelativeLocation(FVector(-150.0f, 0.0f, 0.0f));
	PawnBlocker->SetCollisionObjectType(ECC_WorldStatic);
	PawnBlocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	PawnBlocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	PawnBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PawnBlocker->SetGenerateOverlapEvents(false);
	PawnBlocker->SetCanEverAffectNavigation(false);
	PawnBlocker->SetHiddenInGame(true);
	PawnBlocker->ShapeColor = FColor(255, 200, 40);

#if WITH_EDITORONLY_DATA
	OutwardArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("OutwardArrow"));
	if (OutwardArrow)
	{
		OutwardArrow->SetupAttachment(OverboardBox);
		OutwardArrow->ArrowColor = FColor(255, 70, 70);
		OutwardArrow->ArrowSize = 3.0f;
		OutwardArrow->bIsScreenSizeScaled = false;
	}
#endif
}

void AShipExteriorVolume::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	FitPawnBlocker();
}

void AShipExteriorVolume::BeginPlay()
{
	Super::BeginPlay();

	FitPawnBlocker();

	// The launch sequence switches every exterior volume when its state changes; this covers a volume that begins
	// play after that (late joiners). Without a game state yet, the launch sequence applies it when it arrives.
	const ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	SetPawnBlockerEnabled(LaunchSequence && LaunchSequence->IsExteriorSpace());
}

void AShipExteriorVolume::FitPawnBlocker()
{
	if (!bFitPawnBlockerToBox || !OverboardBox || !PawnBlocker)
	{
		return;
	}

	const FVector Extent = OverboardBox->GetUnscaledBoxExtent();
	const float HalfThickness = FMath::Max(1.0f, PawnBlockerHalfThicknessCm);
	PawnBlocker->SetBoxExtent(FVector(HalfThickness, Extent.Y, Extent.Z));
	PawnBlocker->SetRelativeLocation(FVector(-Extent.X, 0.0f, 0.0f));
	PawnBlocker->SetRelativeRotation(FRotator::ZeroRotator);
}

AShipExteriorVolume* AShipExteriorVolume::FindFirst(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AShipExteriorVolume> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AShipExteriorVolume::ContainsPoint(const FVector& WorldPoint) const
{
	if (!OverboardBox)
	{
		return false;
	}

	const FVector Local = OverboardBox->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector Extent = OverboardBox->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

bool AShipExteriorVolume::DoesSegmentTouch(const FVector& Start, const FVector& End) const
{
	if (!OverboardBox)
	{
		return false;
	}

	// Slab test in the box's own space (removes rotation and scale)
	const FTransform& BoxTransform = OverboardBox->GetComponentTransform();
	const FVector A = BoxTransform.InverseTransformPosition(Start);
	const FVector B = BoxTransform.InverseTransformPosition(End);
	const FVector Extent = OverboardBox->GetUnscaledBoxExtent();
	const FVector Delta = B - A;

	double EnterT = 0.0;
	double ExitT = 1.0;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		if (FMath::Abs(Delta[Axis]) < UE_KINDA_SMALL_NUMBER)
		{
			if (A[Axis] < -Extent[Axis] || A[Axis] > Extent[Axis])
			{
				return false;
			}
			continue;
		}

		double T1 = (-Extent[Axis] - A[Axis]) / Delta[Axis];
		double T2 = (Extent[Axis] - A[Axis]) / Delta[Axis];
		if (T1 > T2)
		{
			Swap(T1, T2);
		}
		EnterT = FMath::Max(EnterT, T1);
		ExitT = FMath::Min(ExitT, T2);
		if (EnterT > ExitT)
		{
			return false;
		}
	}
	return true;
}

FVector AShipExteriorVolume::GetOutwardDirection() const
{
	const FVector Outward = GetActorForwardVector().GetSafeNormal();
	return Outward.IsNearlyZero() ? FVector::ForwardVector : Outward;
}

AHoldDoor* AShipExteriorVolume::GetDoor() const
{
	if (Door)
	{
		return Door;
	}

	UWorld* World = GetWorld();
	if (World)
	{
		for (TActorIterator<AHoldDoor> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

FVector AShipExteriorVolume::GetDoorwayCentre() const
{
	if (const AHoldDoor* DoorActor = GetDoor())
	{
		return DoorActor->GetDoorwayCentre();
	}

	if (!OverboardBox)
	{
		return GetActorLocation();
	}
	return OverboardBox->GetComponentTransform().TransformPosition(FVector(-OverboardBox->GetUnscaledBoxExtent().X, 0.0f, 0.0f));
}

AShipExteriorVolume::EPawnDoorwayClearance AShipExteriorVolume::GetPawnClearance(const FVector& PawnLocation, float CapsuleRadius,
	float CapsuleHalfHeight, FVector& OutSafeLocation) const
{
	OutSafeLocation = PawnLocation;
	if (!PawnBlocker)
	{
		return EPawnDoorwayClearance::Clear;
	}

	if (ContainsPoint(PawnLocation))
	{
		return EPawnDoorwayClearance::Outside;
	}

	// The wall's own space in world units (+X = out of the ship)
	FTransform WallTransform = PawnBlocker->GetComponentTransform();
	WallTransform.SetScale3D(FVector::OneVector);
	const FVector Local = WallTransform.InverseTransformPosition(PawnLocation);
	const FVector Extent = PawnBlocker->GetScaledBoxExtent();

	constexpr double ExteriorClearMarginCm = 2.0;
	const double ReachX = Extent.X + CapsuleRadius + ExteriorClearMarginCm;
	const bool bAcross = FMath::Abs(Local.Y) <= Extent.Y + CapsuleRadius && FMath::Abs(Local.Z) <= Extent.Z + CapsuleHalfHeight;
	if (!bAcross || FMath::Abs(Local.X) >= ReachX)
	{
		return EPawnDoorwayClearance::Clear;
	}

	if (Local.X >= 0.0)
	{
		return EPawnDoorwayClearance::Outside;
	}

	OutSafeLocation = WallTransform.TransformPosition(FVector(-ReachX, Local.Y, Local.Z));
	return EPawnDoorwayClearance::InDoorway;
}

void AShipExteriorVolume::SetPawnBlockerEnabled(bool bEnabled)
{
	bPawnBlockerEnabled = bEnabled;
	if (PawnBlocker)
	{
		PawnBlocker->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}
