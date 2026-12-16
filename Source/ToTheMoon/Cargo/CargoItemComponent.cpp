// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoTypes.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UCargoItemComponent::UCargoItemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UCargoItemComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UCargoItemComponent, bRemovedByGroundCrew);
}

void UCargoItemComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AActor* Owner = GetOwner())
	{
		PlacedTransform = Owner->GetActorTransform();

		if (Owner->HasAuthority() && !Owner->GetIsReplicated())
		{
			UE_LOG(LogCargo, Warning, TEXT("Crate %s (%s) does not replicate: clients will not see it move or be removed."),
				*ManifestId.ToString(), *Owner->GetName());
		}
	}

	if (ManifestId.IsNone())
	{
		UE_LOG(LogCargo, Warning, TEXT("Crate %s has no ManifestId; set one on the placed actor's Cargo Item component."), *GetNameSafe(GetOwner()));
	}

	if (!CrateType && bCountsOnManifest)
	{
		UE_LOG(LogCargo, Warning, TEXT("Crate %s (%s) has no CrateType; its forfeit fee will be 0."), *ManifestId.ToString(), *GetNameSafe(GetOwner()));
	}

	// A late joiner may get the crate already removed
	if (bRemovedByGroundCrew)
	{
		ApplyRemovedState();
	}
}

FVector UCargoItemComponent::GetCargoCentre() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}

	// The root body's bounds (the crate's collision box); falls back to the whole actor's colliding bounds
	if (const UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Owner->GetRootComponent()))
	{
		return RootPrimitive->Bounds.Origin;
	}

	FVector Origin;
	FVector Extent;
	Owner->GetActorBounds(true, Origin, Extent);
	return Origin;
}

void UCargoItemComponent::SetRemovedByGroundCrew(bool bRemoved)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	bRemovedByGroundCrew = bRemoved;
	ApplyRemovedState();
}

void UCargoItemComponent::OnRep_RemovedByGroundCrew()
{
	ApplyRemovedState();
}

void UCargoItemComponent::ApplyRemovedState()
{
	AActor* Owner = GetOwner();
	if (!Owner || bRemovedStateApplied == bRemovedByGroundCrew)
	{
		return;
	}
	bRemovedStateApplied = bRemovedByGroundCrew;

	UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Owner->GetRootComponent());

	if (bRemovedByGroundCrew)
	{
		// Stop simulating first so the crate doesn't fall through the floor once its collision is off
		bRootWasSimulating = RootPrimitive && RootPrimitive->IsSimulatingPhysics();
		if (bRootWasSimulating)
		{
			RootPrimitive->SetSimulatePhysics(false);
		}
		Owner->SetActorEnableCollision(false);
		Owner->SetActorHiddenInGame(true);
	}
	else
	{
		Owner->SetActorHiddenInGame(false);
		Owner->SetActorEnableCollision(true);
		if (bRootWasSimulating && RootPrimitive)
		{
			RootPrimitive->SetSimulatePhysics(true);
		}
		bRootWasSimulating = false;
	}
}
