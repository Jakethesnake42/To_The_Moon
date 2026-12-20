// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Arrival/ArrivalTypes.h"
#include "CargoItemComponent.generated.h"

class UCargoCrateType;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 *  Marks an actor as a manifest crate: its manifest id (C-01...) and its crate type.
 *  Add it to the crate Blueprints (BP_Crate_Small...) and set the id per placed crate in the level.
 *  The cargo manifest finds crates by this component, so it does not depend on the crate's class.
 *
 *  Both sides: id, type and placed transform are level data (same on server and clients).
 *  Server:     the manifest sets "removed by the ground crew" at Launch and clears it on MissionStart.
 *  Clients:    the removed flag replicates; OnRep hides the crate and turns its collision off locally.
 *
 *  Condition (stage 4b, Docs/ArrivalUnload_Plan.md Decision 4), manifest crates only:
 *  Server:     listens to the crate's hard impact event (through Arrival/ArrivalMotionBridge; the crate applies the
 *              type's HardImpactThresholdCmS); each reported impact adds a dent (at most one per 0.5 s), the first one
 *              damages the crate.
 *              Only while a mission is running and the crate is not removed. Reset to Intact by MissionStart.
 *  Every machine: the condition and dent count replicate; OnRep swaps the mesh to the type's DamagedMaterial (and back)
 *              and plays the type's DamageSound when the dent count goes up. Stage 14d: a type with a DamagedMesh shows
 *              that mesh instead (a no-collision child over the hidden crate mesh: the physics body is untouched), and an
 *              oversize type wears the OVERSIZE hang tag on the mesh's Tag socket from BeginPlay.
 */
UCLASS(ClassGroup = (Cargo), meta = (BlueprintSpawnableComponent))
class UCargoItemComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCargoItemComponent();

	/** Manifest id shown to players, e.g. C-01. Unique per level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	FName ManifestId;

	/** What kind of crate this is (display name, value, forfeit fee). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCargoCrateType> CrateType;

	/**
	 *  On = a manifest crate (counted aboard, forfeited, strapped). Off = a ship prop that only reuses the cargo item's
	 *  reset and removal paths (the hold cart CART, the fuel nozzle NOZZLE): MissionStart still puts it back on its
	 *  placed spot, but it is never on the manifest and needs no crate type.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	bool bCountsOnManifest = true;

	/** Bags only (a crate type with bIsLuggage): the passenger who owns it (P-01..), for "Fitch's trunk" labels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	FName OwnerPassengerId;

	/** Where the crate was placed in the level (recorded at BeginPlay). MissionStart puts it back here. */
	const FTransform& GetPlacedTransform() const { return PlacedTransform; }

	/** Point used by the hold check: the centre of the crate's bounds. */
	FVector GetCargoCentre() const;

	bool IsRemovedByGroundCrew() const { return bRemovedByGroundCrew; }

	/** Server: hides the crate, turns off its collision and physics (left behind at Launch), or brings it back. */
	void SetRemovedByGroundCrew(bool bRemoved);

	// ---- Condition (any side reads, server changes) ----

	const FCargoConditionState& GetConditionState() const { return ConditionState; }
	ECargoCondition GetCondition() const { return ConditionState.Condition; }
	int32 GetDentCount() const { return ConditionState.DentCount; }
	bool IsDamaged() const { return ConditionState.Condition != ECargoCondition::Intact; }

	/** The crate type's dent threshold (cm/s, HardImpactThresholdCmS); 0 = never dented. The crate may override it. */
	float GetDamageThresholdCmS() const;

	/** "Intact" / "Damaged (2 dents)". */
	static FString DescribeCondition(ECargoCondition Condition, int32 DentCount);

	/** Server: a hard impact the crate reported (its own threshold already applied): one dent, unless within 0.5 s of the
	 *  last dent, inside an ignore window, outside a mission or on a removed crate. Returns true if dented. */
	bool ReportHardImpact(float ImpactSpeedCmS, const TCHAR* Source);

	/** Server: one dent regardless of the threshold (CrateDamage debug command). False if the crate can't be dented. */
	bool AddDent(float ImpactSpeedCmS, const TCHAR* Source);

	/** Server: back to Intact with no dents (MissionStart). */
	void ResetCondition();

	/** Server: hard impacts are ignored for this long (a debug teleport into the delivery zone). */
	void SuppressImpactsFor(float Seconds);

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	UFUNCTION()
	void OnRep_RemovedByGroundCrew();

	/** Applies the removed / present state to the owning actor on this machine. */
	void ApplyRemovedState();

	UFUNCTION()
	void OnRep_ConditionState();

	/** Every machine: damaged material on or off from ConditionState; bAllowSound plays the dent sound if the count rose. */
	void ApplyConditionVisuals(bool bAllowSound);

	/** Stage 14d, every machine (BeginPlay): an oversize type's OVERSIZE hang tag on the crate mesh's Tag socket. */
	void AttachOversizeTag();

	/** Server: the crate's own seconds clock (world time). */
	double GetServerSeconds() const;

	UPROPERTY(ReplicatedUsing = OnRep_ConditionState)
	FCargoConditionState ConditionState;

	/** Every machine: the mesh's own materials, saved the first time the damaged look goes on. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> SavedMaterials;

	bool bDamagedLookApplied = false;

	/** Stage 14d, every machine: the type's DamagedMesh, made the first time the crate is damaged on this machine. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DamagedMeshComponent;

	bool bDamagedMeshShown = false;

	/** Every machine: the dent count last shown (-1 = nothing shown yet: no sound for a late joiner's first update). */
	int32 ShownDentCount = -1;

	/** Server: world time of the last dent and the end of an impact-ignore window. */
	double LastDentTime = -1000.0;
	double IgnoreImpactsUntil = -1.0;

	/** Server: bound to the crate's hard impact event. */
	bool bImpactEventBound = false;

	UPROPERTY(ReplicatedUsing = OnRep_RemovedByGroundCrew)
	bool bRemovedByGroundCrew = false;

	/** What this machine last applied, so OnRep and the server path don't apply twice. */
	bool bRemovedStateApplied = false;

	/** Whether the root was simulating physics when the crate was removed (restored when it comes back). */
	bool bRootWasSimulating = false;

	/** Server: the actor's own bAlwaysRelevant before the ground crew took it (it is forced on while removed). */
	bool bWasAlwaysRelevantBeforeRemoval = false;

	FTransform PlacedTransform = FTransform::Identity;
};
