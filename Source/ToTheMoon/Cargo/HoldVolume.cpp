// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/HoldVolume.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AHoldVolume::AHoldVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	HoldBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HoldBox"));
	SetRootComponent(HoldBox);

	// 12 m x 4 m x 3 m by default; editor-operator sizes it to the hold
	HoldBox->SetBoxExtent(FVector(600.0f, 200.0f, 150.0f));
	HoldBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HoldBox->SetGenerateOverlapEvents(false);
	HoldBox->SetCanEverAffectNavigation(false);
	HoldBox->SetHiddenInGame(true);
	HoldBox->ShapeColor = FColor(80, 220, 120);
}

bool AHoldVolume::ContainsPoint(const FVector& WorldPoint) const
{
	if (!HoldBox)
	{
		return false;
	}

	// Into the box's space (removes rotation and scale), then compare with the unscaled extent
	const FVector Local = HoldBox->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector Extent = HoldBox->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

bool AHoldVolume::IsInLuggageRack(const UObject* WorldContextObject, const FVector& WorldPoint)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<AHoldVolume> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (It->IsLuggageRack() && It->ContainsPoint(WorldPoint))
		{
			return true;
		}
	}
	return false;
}

bool AHoldVolume::IsRackedBag(const AActor* Actor)
{
	const UCargoItemComponent* Item = Actor ? Actor->FindComponentByClass<UCargoItemComponent>() : nullptr;
	if (!Item || !Item->CrateType || !Item->CrateType->bIsLuggage)
	{
		return false;
	}
	return IsInLuggageRack(Actor, Item->GetCargoCentre());
}

FTransform AHoldVolume::GetDebugDropTransform(int32 Slot, int32 NumSlots) const
{
	if (!HoldBox)
	{
		return GetActorTransform();
	}

	const FVector Extent = HoldBox->GetUnscaledBoxExtent();
	const bool bLongAxisX = Extent.X >= Extent.Y;
	const float LongExtent = bLongAxisX ? Extent.X : Extent.Y;

	// Spread the slots over the middle 80% of the long axis; 100 cm above the box floor
	const int32 SafeSlots = FMath::Max(1, NumSlots);
	const float Alpha = SafeSlots == 1 ? 0.5f : static_cast<float>(FMath::Clamp(Slot, 0, SafeSlots - 1)) / static_cast<float>(SafeSlots - 1);
	const float Along = FMath::Lerp(-0.8f * LongExtent, 0.8f * LongExtent, Alpha);
	const float Up = FMath::Min(-Extent.Z + 100.0f, Extent.Z);

	const FVector LocalPoint = bLongAxisX ? FVector(Along, 0.0f, Up) : FVector(0.0f, Along, Up);
	const FTransform& BoxTransform = HoldBox->GetComponentTransform();
	return FTransform(BoxTransform.GetRotation(), BoxTransform.TransformPosition(LocalPoint));
}
