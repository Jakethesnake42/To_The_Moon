// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoTypes.h"
#include "Arrival/ArrivalMotionBridge.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Mission/MissionDirectorComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

namespace TTMCargoItemCondition
{
	/** One crash is one dent: further impacts within this window are ignored (the crate's own event has the same rule). */
	constexpr double DentGuardSeconds = 0.5;

	/** The dent sound only plays for a dent at most this old (server clock): a late joiner's first update carries old
	 *  dents and stays silent, while a dent that just happened still sounds after a 200 ms ping. */
	constexpr double FreshDentSoundSeconds = 2.0;

	/** The server's world time as every machine sees it (the game state's synced clock). */
	double ReadSharedServerSeconds(const UObject* WorldContextObject)
	{
		const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		if (!World)
		{
			return 0.0;
		}
		const AGameStateBase* GameState = World->GetGameState();
		return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	}

	/** Used when the crate type has no threshold field (physics-netcode owns the field and its name). */
	constexpr float FallbackDamageThresholdCmS = 500.0f;

	/** The crate type's dent threshold, whichever name the field has (HardImpactThresholdCmS, or DamageThresholdCmS). */
	template <typename TType>
	float ReadCrateTypeThreshold(const TType* Type)
	{
		if (!Type)
		{
			return FallbackDamageThresholdCmS;
		}
		if constexpr (requires(const TType* T) { float(T->HardImpactThresholdCmS); })
		{
			return Type->HardImpactThresholdCmS;
		}
		else if constexpr (requires(const TType* T) { float(T->DamageThresholdCmS); })
		{
			return Type->DamageThresholdCmS;
		}
		else
		{
			return FallbackDamageThresholdCmS;
		}
	}

	/** The crate's visible mesh: the root if it is a mesh, else the first mesh component. */
	UMeshComponent* FindCrateMesh(AActor* Owner)
	{
		if (!Owner)
		{
			return nullptr;
		}
		if (UMeshComponent* RootMesh = Cast<UMeshComponent>(Owner->GetRootComponent()))
		{
			return RootMesh;
		}
		return Owner->FindComponentByClass<UMeshComponent>();
	}
}

UCargoItemComponent::UCargoItemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UCargoItemComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UCargoItemComponent, bRemovedByGroundCrew);
	DOREPLIFETIME(UCargoItemComponent, ConditionState);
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

	// Condition: a late joiner may get the crate already damaged (no sound for that first look). Intact (the default)
	// never fires OnRep, so the "shown" dent count starts here.
	ApplyConditionVisuals(false);

	// Server: dents come from the crate's own hard impact event (physics-netcode), through the arrival motion bridge
	if (bCountsOnManifest && GetOwner() && GetOwner()->HasAuthority())
	{
		TWeakObjectPtr<UCargoItemComponent> WeakThis(this);
		bImpactEventBound = TTMArrivalMotionBridge::BindCrateHardImpact(GetOwner(), this, [WeakThis](float ImpactSpeedCmS)
		{
			if (UCargoItemComponent* Item = WeakThis.Get())
			{
				Item->ReportHardImpact(ImpactSpeedCmS, TEXT("hard impact"));
			}
		});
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

	// Server: a hidden actor with its collision off is not net relevant (AActor::IsNetRelevantFor). Its channel would
	// close after RelevantTimeout, and a late joiner would never get one and keep the level's copy standing where it was
	// placed (stage 14a: three crates on the dock of a passenger run). Keep a removed item relevant so every client gets
	// the removal flag; back to the actor's own earlier setting when it returns.
	if (Owner->HasAuthority())
	{
		if (bRemovedByGroundCrew)
		{
			bWasAlwaysRelevantBeforeRemoval = Owner->bAlwaysRelevant;
			Owner->bAlwaysRelevant = true;
		}
		else
		{
			Owner->bAlwaysRelevant = bWasAlwaysRelevantBeforeRemoval;
		}
		Owner->ForceNetUpdate();
	}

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

// ---------------------------------------------------------------------------------------------------------------------
// Condition (stage 4b)

float UCargoItemComponent::GetDamageThresholdCmS() const
{
	return TTMCargoItemCondition::ReadCrateTypeThreshold(CrateType.Get());
}

FString UCargoItemComponent::DescribeCondition(ECargoCondition Condition, int32 DentCount)
{
	switch (Condition)
	{
	case ECargoCondition::Intact:
		return TEXT("Intact");
	case ECargoCondition::Damaged:
		return FString::Printf(TEXT("Damaged (%d dent%s)"), DentCount, DentCount == 1 ? TEXT("") : TEXT("s"));
	case ECargoCondition::Smashed:
		return FString::Printf(TEXT("Smashed (%d dent%s)"), DentCount, DentCount == 1 ? TEXT("") : TEXT("s"));
	default:
		return TEXT("Unknown");
	}
}

double UCargoItemComponent::GetServerSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

bool UCargoItemComponent::ReportHardImpact(float ImpactSpeedCmS, const TCHAR* Source)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !bCountsOnManifest || bRemovedByGroundCrew)
	{
		return false;
	}

	// Only while a mission runs (crates knocked about before MissionStart, or after Complete, keep their condition)
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsMissionActive())
	{
		return false;
	}

	// The crate's event already applied its own threshold (the type's, or a per-crate override), so no second check here
	const double Now = GetServerSeconds();
	if (Now < IgnoreImpactsUntil || Now - LastDentTime < TTMCargoItemCondition::DentGuardSeconds)
	{
		return false;
	}

	return AddDent(ImpactSpeedCmS, Source);
}

bool UCargoItemComponent::AddDent(float ImpactSpeedCmS, const TCHAR* Source)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !bCountsOnManifest || bRemovedByGroundCrew)
	{
		return false;
	}

	LastDentTime = GetServerSeconds();
	const bool bFirst = ConditionState.Condition == ECargoCondition::Intact;
	ConditionState.DentCount += 1;
	ConditionState.LastDentSpeedCmS = ImpactSpeedCmS;
	ConditionState.LastDentServerTime = TTMCargoItemCondition::ReadSharedServerSeconds(this);
	if (bFirst)
	{
		ConditionState.Condition = ECargoCondition::Damaged;
	}

	UE_LOG(LogCargo, Log, TEXT("Crate %s dented (%s, %.0f cm/s, threshold %.0f): %s."), *ManifestId.ToString(), Source ? Source : TEXT("?"),
		ImpactSpeedCmS, GetDamageThresholdCmS(), *DescribeCondition(ConditionState.Condition, ConditionState.DentCount));

	// The listen server's own player sees and hears it now; clients through OnRep
	ApplyConditionVisuals(true);
	if (AActor* MutableOwner = GetOwner())
	{
		MutableOwner->ForceNetUpdate();
	}
	return true;
}

void UCargoItemComponent::ResetCondition()
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	ConditionState = FCargoConditionState();
	LastDentTime = -1000.0;
	// A crate put back on its placed spot lands with a bump: no dent from that
	SuppressImpactsFor(1.0f);
	ApplyConditionVisuals(false);
	if (AActor* MutableOwner = GetOwner())
	{
		MutableOwner->ForceNetUpdate();
	}
}

void UCargoItemComponent::SuppressImpactsFor(float Seconds)
{
	IgnoreImpactsUntil = FMath::Max(IgnoreImpactsUntil, GetServerSeconds() + FMath::Max(0.0f, Seconds));
}

void UCargoItemComponent::OnRep_ConditionState()
{
	ApplyConditionVisuals(true);
}

void UCargoItemComponent::ApplyConditionVisuals(bool bAllowSound)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const bool bDamaged = ConditionState.Condition != ECargoCondition::Intact;
	UMaterialInterface* DamagedMaterial = CrateType ? CrateType->DamagedMaterial.Get() : nullptr;
	if (UMeshComponent* Mesh = TTMCargoItemCondition::FindCrateMesh(Owner))
	{
		if (bDamaged && DamagedMaterial && !bDamagedLookApplied)
		{
			SavedMaterials.Reset();
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				SavedMaterials.Add(Mesh->GetMaterial(Slot));
				Mesh->SetMaterial(Slot, DamagedMaterial);
			}
			bDamagedLookApplied = true;
		}
		else if (!bDamaged && bDamagedLookApplied)
		{
			for (int32 Slot = 0; Slot < SavedMaterials.Num() && Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				Mesh->SetMaterial(Slot, SavedMaterials[Slot]);
			}
			SavedMaterials.Reset();
			bDamagedLookApplied = false;
		}
	}

	// Crunch where the crate is, on every machine, when the count went up and the dent is fresh. A late joiner's first
	// update carries dents from before it joined (old server time): no crunch for those. Intact never replicates (it is
	// the default), so "first update this machine sees" can't be told apart from "first dent" by counting alone.
	const int32 Dents = ConditionState.DentCount;
	const bool bFreshDent = ConditionState.LastDentServerTime >= 0.0
		&& TTMCargoItemCondition::ReadSharedServerSeconds(this) - ConditionState.LastDentServerTime <= TTMCargoItemCondition::FreshDentSoundSeconds;
	if (bAllowSound && bFreshDent && ShownDentCount >= 0 && Dents > ShownDentCount && CrateType && CrateType->DamageSound
		&& !bRemovedByGroundCrew && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, CrateType->DamageSound, GetCargoCentre());
	}
	ShownDentCount = Dents;
}
