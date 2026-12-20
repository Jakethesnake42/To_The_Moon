// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Cargo/CargoTypes.h"
#include "Mission/MissionTypes.h"
#include "CargoManifestComponent.generated.h"

class AHoldVolume;
class UCargoItemComponent;
class UMissionDirectorComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCargoManifestChangedSignature);

/**
 *  The mission's cargo manifest. Lives on AToTheMoonGameState next to the mission director.
 *
 *  Server:
 *   - MissionStart (director OnMissionStarted): every crate (actor with a UCargoItemComponent) goes back to its
 *     placed transform, removed crates come back, and a fresh manifest is gathered (Cargo and Mixed runs).
 *   - Entering Boarding opens the manifest; a 4 Hz check marks a crate aboard while the centre of its bounds is
 *     inside any AHoldVolume (held crates count).
 *   - Leaving Boarding by any route (Ready button, MissionNext, MissionJump, Complete): one last count, then every
 *     crate not aboard is forfeited with one RecordFee(Boarding) line each, and the manifest closes until the next
 *     MissionStart (so a debug jump back to Boarding never charges twice).
 *   - Entering Launch: forfeited crates are taken away (hidden, no collision) by the ground crew.
 *   - In flight: the launch sequence flags crates Lost (MarkCrateLost) when they go overboard or were left outside.
 *   - Entering Refuel: the cargo delivery takes the delivered crates away (RemoveDeliveredCrate).
 *   - MissionStart also puts every crate's condition back to Intact (UCargoItemComponent::ResetCondition).
 *  Clients: read the replicated manifest (HUD line, ManifestStatus). OnManifestChanged fires on both sides.
 */
UCLASS(ClassGroup = (Cargo), meta = (BlueprintSpawnableComponent))
class UCargoManifestComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCargoManifestComponent();

	/** Finds the manifest on the world's game state. Works on server and clients. */
	static UCargoManifestComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	UFUNCTION(BlueprintPure, Category = "Cargo")
	const FCargoManifestState& GetManifest() const { return Manifest; }

	/** Looks up an entry by id (case-insensitive). Null if not on the manifest. */
	const FCargoManifestEntry* FindEntry(FName ManifestId) const;

	/** Looks up the entry of a crate actor. Null if the actor is not on the manifest (ship props, passenger runs). */
	const FCargoManifestEntry* FindEntryForCrate(const AActor* Crate) const;

	/** "C-04 Heavy" for an entry; "L-04 Fitch's trunk" for a bag. */
	static FString GetEntryLabel(const FCargoManifestEntry& Entry);

	/** A passenger's bag (its crate type has bIsLuggage): fees go under Passengers, no delivery pay. */
	static bool IsLuggageEntry(const FCargoManifestEntry& Entry);

	/** Stage 14d: an oversize item (its crate type has bIsOversize): a crate in every rule, on mixed runs only. */
	static bool IsOversizeEntry(const FCargoManifestEntry& Entry);

	/** What its owner calls a crate in speech and on the results: "crate", or an oversize item's name ("tuba case"). */
	static FString GetOwnedItemNoun(const FCargoManifestEntry* Entry);

	/**
	 *  Server (launch sequence, stage 3d): the crate is gone in flight (lost overboard, or left on the dock at lift-off).
	 *  Flags the entry Lost (the manifest line shows "Lost: C-02"); the caller removes the crate and charges the fee.
	 *  Returns false if the crate is not on the manifest or already lost.
	 */
	bool MarkCrateLost(const AActor* Crate);

	/**
	 *  Server (cargo delivery, stage 4c): the depot crew takes a delivered crate away (entering Refuel). Releases any
	 *  holder, hides the crate without collision and flags the entry Delivered, until the next MissionStart.
	 *  Returns false if the crate is not on the manifest or already taken.
	 */
	bool RemoveDeliveredCrate(const AActor* Crate);

	/** Fires when the manifest changes (server on change, clients on replication). */
	UPROPERTY(BlueprintAssignable, Category = "Cargo")
	FCargoManifestChangedSignature OnManifestChanged;

	/** Server, stage 14c (PaxOwnCrate): names a crate's freight owner (empty clears it); the label follows. */
	void SetFreightOwnerName(FName CrateId, const FString& OwnerName);

	// ---- Server only (debug commands) ----

	/** Teleports a crate into the hold (all crates for "All"). Returns false with a reason if it can't. */
	bool DebugMoveCrateToHold(const FString& IdOrAll, FString& OutMessage);

	/** Teleports a crate back to its placed spot on the dock (all crates for "All"). */
	bool DebugMoveCrateToDock(const FString& IdOrAll, FString& OutMessage);

	/**
	 *  Stage 14d, Oversize <Tuba|Clock|Canoe|Random>: the oversize item every following mixed MissionStart puts on the
	 *  manifest (Random: back to the roll). During this mixed run's Boarding it also swaps the item now: the old one goes
	 *  to the ground crew, the new one onto its placed spot on the bag drop (refused while the old one is strapped).
	 */
	bool DebugForceOversize(const FString& Which, FString& OutMessage);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	bool HasServerAuthority() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	/** Puts every crate in the level back on its placed spot and builds a fresh manifest. */
	void ResetForNewMission(EMissionRunType RunType);

	/**
	 *  Server, the tick after ResetForNewMission: a crate that was aboard or locked (strapped) when MissionStart ran was
	 *  unlocked and teleported in one frame; it is put on its placed spot once more now that it simulates (logged with
	 *  how far off it was), and the hold count is redone. A strapped crate otherwise went missing from the next count.
	 */
	void CheckCratesSettledAfterReset();

	/** Starts the hold check (entering Boarding). */
	void OpenManifest();

	/** Last count, forfeit fees, close (leaving Boarding). */
	void CloseManifest(UMissionDirectorComponent* Director);

	/** Hides the forfeited crates (entering Launch). */
	void RemoveLeftBehindCrates();

	/** One pass of the hold check. Returns true if anything changed. */
	bool UpdateAboardFlags();

	/** Timer callback for the 4 Hz hold check. */
	void TickHoldCheck();

	/** Every AHoldVolume in the world (cached at mission start, refreshed if empty). */
	const TArray<TWeakObjectPtr<AHoldVolume>>& GetHoldVolumes();

	bool IsPointInAnyHold(const FVector& WorldPoint);

	/** Collects the entries an "Id or All" debug argument names. */
	bool ResolveDebugTargets(const FString& IdOrAll, TArray<int32>& OutIndices, FString& OutMessage) const;

	void MarkManifestChanged();

	/** Any side, stage 14c: a crate with a freight owner carries SM_Decal_FreightLabel (attached at identity, no
	 *  collision); one without loses it. Run on every manifest change. */
	void RefreshFreightLabels();

	/** SM_Decal_FreightLabel is not imported yet: skip the lookup until the next MissionStart. */
	bool bFreightLabelMeshMissing = false;

	UFUNCTION()
	void OnRep_Manifest();

	UPROPERTY(ReplicatedUsing = OnRep_Manifest)
	FCargoManifestState Manifest;

	/** Seconds between hold checks (4 Hz per the spec). */
	UPROPERTY(EditDefaultsOnly, Category = "Cargo", meta = (ClampMin = "0.05", Units = "Seconds"))
	float HoldCheckInterval = 0.25f;

	/** Server: the hold check timer (runs only while the manifest is open). */
	FTimerHandle HoldCheckTimerHandle;

	/** Server: the settle check one tick after a reset. */
	FTimerHandle ResetSettleTimerHandle;

	/** Server: the crates that were aboard or locked when the reset ran (the settle check puts these back again). */
	TArray<TWeakObjectPtr<AActor>> CratesLockedAtReset;

	/** Server: cached hold volumes. */
	TArray<TWeakObjectPtr<AHoldVolume>> CachedHoldVolumes;

	/** Server: warn only once per mission when the level has no hold. */
	bool bWarnedNoHold = false;

	/** Server, stage 14d: the Oversize debug command's pick (matched against the oversize types' names); empty = roll. */
	FString ForcedOversize;
};
