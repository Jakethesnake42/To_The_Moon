// Copyright Epic Games, Inc. All Rights Reserved.

#include "Arrival/DeliveryZone.h"
#include "Components/BoxComponent.h"

ADeliveryZone::ADeliveryZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	ZoneBox = CreateDefaultSubobject<UBoxComponent>(TEXT("ZoneBox"));
	SetRootComponent(ZoneBox);

	// 4 m x 4 m x 3 m by default; editor-operator places it on the depot pad (box bottom on the pad floor)
	ZoneBox->SetBoxExtent(FVector(200.0f, 200.0f, 150.0f));
	ZoneBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ZoneBox->SetGenerateOverlapEvents(false);
	ZoneBox->SetCanEverAffectNavigation(false);
	ZoneBox->SetHiddenInGame(true);
	ZoneBox->ShapeColor = FColor(255, 170, 40);
}

bool ADeliveryZone::ContainsPoint(const FVector& WorldPoint) const
{
	if (!ZoneBox)
	{
		return false;
	}

	// Into the box's space (removes rotation and scale), then compare with the unscaled extent
	const FVector Local = ZoneBox->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector Extent = ZoneBox->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FTransform ADeliveryZone::GetDebugDropTransform(int32 Slot, int32 NumSlots) const
{
	if (!ZoneBox)
	{
		return GetActorTransform();
	}

	// A square-ish grid over the middle 70% of the pad, 100 cm above the box floor
	const FVector Extent = ZoneBox->GetUnscaledBoxExtent();
	const int32 SafeSlots = FMath::Max(1, NumSlots);
	const int32 Columns = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(static_cast<float>(SafeSlots))));
	const int32 Rows = FMath::Max(1, FMath::DivideAndRoundUp(SafeSlots, Columns));
	const int32 SafeSlot = FMath::Clamp(Slot, 0, SafeSlots - 1);
	const int32 Column = SafeSlot % Columns;
	const int32 Row = SafeSlot / Columns;

	const float AlphaX = Columns == 1 ? 0.5f : static_cast<float>(Column) / static_cast<float>(Columns - 1);
	const float AlphaY = Rows == 1 ? 0.5f : static_cast<float>(Row) / static_cast<float>(Rows - 1);
	const float X = FMath::Lerp(-0.7f * Extent.X, 0.7f * Extent.X, AlphaX);
	const float Y = FMath::Lerp(-0.7f * Extent.Y, 0.7f * Extent.Y, AlphaY);
	const float Up = FMath::Min(-Extent.Z + 100.0f, Extent.Z);

	const FTransform& BoxTransform = ZoneBox->GetComponentTransform();
	return FTransform(BoxTransform.GetRotation(), BoxTransform.TransformPosition(FVector(X, Y, Up)));
}
