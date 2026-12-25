// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Arrival/ArrivalTypes.h"
#include "Mission/MissionTypes.h"
#include "CargoDeliveryComponent.generated.h"

class ADeliveryZone;
class APlayerController;
class UMissionDirectorComponent;
class UCargoManifestComponent;
class UCargoCrateType;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCargoDeliveryChangedSignature);

/**
 *  The timed unload and the delivery receipt (Docs/ArrivalUnload_Plan.md, stage 4c, Decision 5). Lives on
 *  AToTheMoonGameState next to the cargo manifest.
 *
 *  Server:
 *   - Entering Cargo Unload opens the unload: a receipt line per manifest crate and a 4 Hz tally (a crate is on the pad
 *     while its centre is inside any ADeliveryZone; "to deliver" = aboard at lift-off and not lost).
 *   - The slot timer running out (director OnTimerExpired) notes which crates are on the pad: the on-time set.
 *   - Leaving Cargo Unload by any route (sign button, MissionNext, MissionJump, Complete): one last tally, then every
 *     crate gets its outcome (Delivered / Undelivered / Lost / Forfeited), each undelivered crate is charged
 *     ("Undelivered: C-02 Standard (returned to sender)") and the receipt freezes until the next MissionStart.
 *   - Reaching a phase after Cargo Unload without ever opening it (a debug jump) freezes the receipt the same way.
 *   - Entering Refuel or Payout: the depot crew takes the delivered crates away (manifest RemoveDeliveredCrate).
 *   - MissionStart: the receipt is cleared.
 *  Clients: read the replicated receipt (HUD delivery and receipt lines, DeliveryStatus, DeliveryReceipt).
 *  Stage 6 (Payout) reads the frozen receipt and the template's DeliveryFees for the pay cuts.
 */
UCLASS(ClassGroup = (Arrival), meta = (BlueprintSpawnableComponent))
class UCargoDeliveryComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCargoDeliveryComponent();

	/** Finds the cargo delivery on the world's game state. Works on server and clients. */
	static UCargoDeliveryComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	UFUNCTION(BlueprintPure, Category = "Delivery")
	const FDeliveryReceiptState& GetReceipt() const { return Receipt; }

	/** The unload is open (Cargo Unload, before the freeze): the tally runs and the sign button works. */
	bool IsUnloadOpen() const { return Receipt.bOpen; }

	/** Crates still to deliver that are not on the pad (the sign button's "n undelivered"). */
	int32 CountStillToDeliver() const;

	/** "Delivery 2/3 on the pad | Aboard: C-02 | Damaged: C-03" while the unload is open, else "". bOutComplete = all on the pad. */
	static FString BuildDeliveryLine(const UObject* WorldContextObject, bool& bOutComplete);

	/** "Receipt: delivered 3/3 (1 damaged, 1 late) | undelivered 0 | lost 0 | forfeited 1" once frozen, else "". */
	static FString BuildReceiptLine(const UObject* WorldContextObject);

	/** Lines for DeliveryStatus (live state, zones, timings). */
	void GetDebugLines(TArray<FString>& OutLines) const;

	/** Lines for DeliveryReceipt (the full table). */
	void GetReceiptTableLines(TArray<FString>& OutLines) const;

	static FString GetOutcomeName(EDeliveryOutcome Outcome);

	/** Fires when the receipt changes (server on change, clients on replication). */
	UPROPERTY(BlueprintAssignable, Category = "Delivery")
	FCargoDeliveryChangedSignature OnReceiptChanged;

	// ---- Server only ----

	/**
	 *  Sign for delivery (the sign button's hold completed, or the SignDelivery command): only in Cargo Unload while the
	 *  unload is open. Records who signed and advances the director (the freeze happens on leaving the phase).
	 *  OutMessage is the reply for the player. Server only.
	 */
	static bool TrySignDelivery(APlayerController* User, const UObject* WorldContextObject, const TCHAR* Source, FString& OutMessage);

	/** Server: runs the tally now (the sign button at press time) and returns the crates still to deliver off the pad.
	 *  Outside an open unload it returns the replicated count unchanged. */
	int32 RecountStillToDeliverNow();

	/** CargoToZone: teleports a crate onto the delivery pad (every crate still to deliver for "All"). Depot only. */
	bool DebugMoveCrateToZone(const FString& IdOrAll, FString& OutMessage);

	/** The run's delivery fees (template, or the defaults). */
	FDeliveryFees GetDeliveryFees() const;

	/** Server, stage 17 V4: the undelivered fees a jump to Payout would bill now (the same tally and fee as the freeze:
	 *  every crate still to deliver and off the pad, ForfeitFee x UndeliveredFeeMultiplier). 0 once the receipt is frozen
	 *  or when the run has no Cargo Unload. For the abandoned-flight bill. */
	int32 EstimateUndeliveredFees();

	/** One undelivered crate's fee (ForfeitFee x UndeliveredFeeMultiplier, rounded). */
	static int32 GetUndeliveredFee(const UCargoCrateType* CrateType, const FDeliveryFees& Fees);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	bool HasServerAuthority() const;
	double GetNow() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	UFUNCTION()
	void HandleTimerExpired(EMissionPhase Phase);

	/** Server: opens the unload (entering Cargo Unload). Waits a tick if the manifest has not closed yet. */
	void OpenUnload();

	/** Server: freezes the receipt (outcomes, undelivered fees). How says how the unload ended. */
	void FreezeReceipt(const FString& How);

	/** Server: freezes the receipt without an unload (a jump past Cargo Unload). Waits a tick for the manifest. */
	void FreezeSkippedUnload();

	/** Server: hides the delivered crates (entering Refuel or Payout), once per mission. */
	void RemoveDeliveredCrates();

	/** Server: one receipt line per manifest crate (keeps the on-pad flags of crates already listed). */
	void BuildEntriesFromManifest();

	/** Server: one pass of the tally. Returns true if anything changed. */
	bool UpdateTally();

	/** Server: one entry's tally (still to deliver: aboard, not lost, forfeited or removed; on the pad: in a zone). */
	void ReadEntryTally(const UCargoManifestComponent* Manifest, const FDeliveryReceiptEntry& Entry, bool& bOutToDeliver, bool& bOutOnPad);

	void TickTally();

	/** True if this run has Cargo Unload and NewPhase comes after it. */
	bool IsPastCargoUnload(EMissionPhase Phase) const;

	const TArray<TWeakObjectPtr<ADeliveryZone>>& GetZones();
	ADeliveryZone* GetFirstZone();
	bool IsPointInAnyZone(const FVector& WorldPoint);

	void MarkReceiptChanged();

	UFUNCTION()
	void OnRep_Receipt();

	UPROPERTY(ReplicatedUsing = OnRep_Receipt)
	FDeliveryReceiptState Receipt;

	/** Seconds between tallies (4 Hz, as the boarding check). */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery", meta = (ClampMin = "0.05", Units = "Seconds"))
	float TallyInterval = 0.25f;

	FTimerHandle TallyTimerHandle;

	/** Server: cached delivery zones. bZonesSearched: the level was searched this mission (also when none was found, so
	 *  a level without a zone does not walk every actor on every tally). Reset by MissionStart. */
	TArray<TWeakObjectPtr<ADeliveryZone>> CachedZones;
	bool bZonesSearched = false;
	bool bWarnedNoZone = false;

	/** Server: set by TrySignDelivery just before it advances the director, read by the freeze. */
	FString PendingSignerName;

	/** Server: the unload opened at, its slot length (0 = untimed). */
	double UnloadStartServerTime = 0.0;
	float SlotSeconds = 0.0f;

	/** Server: the delivered crates were taken away this mission. */
	bool bDeliveredRemoved = false;

	/** Server: a deferred open / skip-freeze is queued for the next tick. */
	bool bOpenQueued = false;
	bool bSkipFreezeQueued = false;
};
