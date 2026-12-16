// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Mission/MissionTypes.h"
#include "PreflightChecklistComponent.generated.h"

class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPreflightChecklistChangedSignature);
DECLARE_MULTICAST_DELEGATE(FPreflightSnapshotTakenSignature);

/**
 *  The mission's pre-flight checklist (Docs/PreflightChecks_Plan.md). Lives on AToTheMoonGameState next to the
 *  mission director and the cargo manifest.
 *
 *  Server:
 *   - MissionStart (director OnMissionStarted): every IPreflightShipPart goes back to its start state, ship motion
 *     stops, and a fresh checklist is gathered from the parts in the level (one line per item a part reports).
 *   - Entering Pre-flight Checks opens the checklist: check buttons may sign items (SignItem).
 *   - The snapshot: leaving Pre-flight Checks by any route (launch key, MissionNext, MissionJump, Complete), or
 *     entering a later phase without having been through it, reads every item's truth once per mission and sets
 *     the outcomes and armed consequences. A jump back into Pre-flight Checks afterwards does not reopen it.
 *  Clients: read the replicated checklist (HUD line, ChecklistStatus, button caps, launch key hold time).
 *  OnChecklistChanged fires on both sides. Truth is read from replicated part state, so ReadItemTruth works on
 *  clients too (debug only: nothing player-facing shows it).
 */
UCLASS(ClassGroup = (Preflight), meta = (BlueprintSpawnableComponent))
class UPreflightChecklistComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UPreflightChecklistComponent();

	/** Finds the checklist on the world's game state. Works on server and clients. */
	static UPreflightChecklistComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	UFUNCTION(BlueprintPure, Category = "Preflight")
	const FPreflightChecklistState& GetChecklist() const { return Checklist; }

	/** True if the item is on this mission's checklist. */
	bool HasItem(EPreflightItem Item) const { return Checklist.Find(Item) != nullptr; }

	/** Every item on the checklist is signed (also true for an empty checklist). The launch key's 1 s rule. */
	bool AreAllSigned() const { return Checklist.AreAllSigned(); }

	int32 CountUnsigned() const { return Checklist.Items.Num() - Checklist.CountSigned(); }

	/** The item's truth right now, from the ship parts in the level. False if no part reports it. */
	bool ReadItemTruth(EPreflightItem Item) const;

	/**
	 *  Was the item true when it was signed? Known on the server always, on clients only after the snapshot (it stays
	 *  off the wire until then, so nobody can tell a faked signature before the launch). False return = not known here.
	 */
	bool GetTrueWhenSigned(EPreflightItem Item, bool& bOutTrue) const;

	/** "CARGO DOOR" (button label, all caps). */
	static FText GetItemLabel(EPreflightItem Item);

	/** "DOOR" (HUD short name). */
	static FString GetItemShortName(EPreflightItem Item);

	static FString GetOutcomeName(EPreflightOutcome Outcome);
	static FString GetConsequenceName(EPreflightConsequenceState State);

	/** Case-insensitive: enum name (CartClamp), short name (CART) or label (CART CLAMP). */
	static bool ParseItemName(const FString& Name, EPreflightItem& OutItem);

	/** "Checklist 3/5 signed | DOOR - | STRAPS ok | ..." (signatures only, never truth). Empty if no items. */
	static FString BuildChecklistLine(const UObject* WorldContextObject);

	/** "Checks skipped: 2 (1 faked) | consequences: 1 | fixed in flight: 0". Empty before the snapshot. */
	static FString BuildResultsLine(const UObject* WorldContextObject);

	/** Server world time (game state clock), the same on server and clients within a ping. */
	static double GetServerWorldSeconds(const UObject* WorldContextObject);

	/** Fires when the checklist changes (server on change, clients on replication). */
	UPROPERTY(BlueprintAssignable, Category = "Preflight")
	FPreflightChecklistChangedSignature OnChecklistChanged;

	/** Server only: fires right after the snapshot (hook for the launch sequence, stage 3d: arm the consequences). */
	FPreflightSnapshotTakenSignature OnSnapshotTaken;

	/**
	 *  Why Item can't be signed right now (empty = it can), player-facing with a [Mission] or [Checklist] prefix.
	 *  Reads replicated state, so check buttons use it for the HUD prompt as well as the server refusal.
	 */
	FText GetSignRefusal(EPreflightItem Item) const;

	// ---- Server only ----

	/**
	 *  A crew member signs an item (check button or CheckSign). Records the signer and the truth right now.
	 *  Refused (false, OutMessage says why, player-facing) when the checklist is not open, the item is not on it, or
	 *  it is already signed (first presser wins).
	 */
	bool SignItem(EPreflightItem Item, APlayerController* Signer, FText& OutMessage);

	/** Server: reads the truth of every item once and fixes the outcomes (no-op if already taken). Why is for the log. */
	void TakeSnapshot(const FString& Why);

	/** Server (stage 3d hook): moves an item's consequence along (fired / fizzled / got away with it) and adds fees. */
	void SetConsequenceState(EPreflightItem Item, EPreflightConsequenceState NewState, int32 AddedFees = 0);

	/** Server debug (PreflightAllDone): makes every item true (does not sign anything). Lines describe what happened. */
	void DebugMakeAllTrue(TArray<FString>& OutLines);

	/** Every IPreflightShipPart actor in the level (cached at mission start, refreshed when empty). Server and clients. */
	void GetShipParts(TArray<AActor*>& OutParts) const;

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

	/** Resets every ship part and gathers this mission's items. */
	void ResetForNewMission();

	void MarkChecklistChanged();

	UFUNCTION()
	void OnRep_Checklist();

	UPROPERTY(ReplicatedUsing = OnRep_Checklist)
	FPreflightChecklistState Checklist;

	/** Server only: the truth at each signature, copied into the replicated lines at the snapshot (not before). */
	TMap<EPreflightItem, bool> ServerTrueWhenSigned;

	/** Cached ship parts (mutable: refreshed lazily from const queries). */
	mutable TArray<TWeakObjectPtr<AActor>> CachedParts;
};
