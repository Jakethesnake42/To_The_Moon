// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CargoItemComponent.generated.h"

class UCargoCrateType;

/**
 *  Marks an actor as a manifest crate: its manifest id (C-01...) and its crate type.
 *  Add it to the crate Blueprints (BP_Crate_Small...) and set the id per placed crate in the level.
 *  The cargo manifest finds crates by this component, so it does not depend on the crate's class.
 *
 *  Both sides: id, type and placed transform are level data (same on server and clients).
 *  Server:     the manifest sets "removed by the ground crew" at Launch and clears it on MissionStart.
 *  Clients:    the removed flag replicates; OnRep hides the crate and turns its collision off locally.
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

	/** Where the crate was placed in the level (recorded at BeginPlay). MissionStart puts it back here. */
	const FTransform& GetPlacedTransform() const { return PlacedTransform; }

	/** Point used by the hold check: the centre of the crate's bounds. */
	FVector GetCargoCentre() const;

	bool IsRemovedByGroundCrew() const { return bRemovedByGroundCrew; }

	/** Server: hides the crate, turns off its collision and physics (left behind at Launch), or brings it back. */
	void SetRemovedByGroundCrew(bool bRemoved);

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	UFUNCTION()
	void OnRep_RemovedByGroundCrew();

	/** Applies the removed / present state to the owning actor on this machine. */
	void ApplyRemovedState();

	UPROPERTY(ReplicatedUsing = OnRep_RemovedByGroundCrew)
	bool bRemovedByGroundCrew = false;

	/** What this machine last applied, so OnRep and the server path don't apply twice. */
	bool bRemovedStateApplied = false;

	/** Whether the root was simulating physics when the crate was removed (restored when it comes back). */
	bool bRootWasSimulating = false;

	FTransform PlacedTransform = FTransform::Identity;
};
