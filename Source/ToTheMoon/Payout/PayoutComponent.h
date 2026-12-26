// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Payout/PayoutTypes.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "PayoutComponent.generated.h"

class APlayerController;
class UUserWidget;
class UMissionTemplate;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FRunSummaryChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRunCompletedSignature, const FRunSummary&, Summary);

/**
 *  The payout and the run summary (Docs/RefuelPayout_Plan.md, stage 6, Decisions 8-13). Lives on AToTheMoonGameState.
 *
 *  Server:
 *   - Entering Payout builds the summary once the receipt has frozen and the refuel has closed (each only if the run
 *     has that phase). Listener order is not guaranteed, so it retries every tick for up to SourceWaitSeconds and then
 *     builds with what it has (log warning). While in Payout any change to the ledger, receipt, refuel or checklist
 *     rebuilds it (next tick, coalesced), so a stray fee still lands on the bill.
 *   - Complete: the summary is rebuilt one last time, marked final and OnRunCompleted fires (once per mission).
 *   - TryRequestNextRun (host's CONTINUE, or the NextRun command): Payout -> Complete, then StartMission with the same
 *     run type (and so the same template) on the next tick. A second request while one is queued is refused.
 *   - MissionStart: the summary is cleared (the results screen closes on every machine).
 *  Clients: read the replicated FRunSummary (results screen, HUD fallback line, PayoutStatus).
 *
 *  Pay per delivered crate = UCargoCrateType::DeliveryPay x template ContractPayMultiplier x the FDeliveryFees damaged
 *  and late cuts, rounded per crate. Net = pay + bonuses - every ledger fee. Gibby's stamp compares the net with the
 *  best possible net (full contract pay - a full fill from the arrival level at the depot price).
 */
UCLASS(ClassGroup = (Payout), meta = (BlueprintSpawnableComponent))
class UPayoutComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UPayoutComponent();

	/** Finds the payout on the world's game state. Works on server and clients. */
	static UPayoutComponent* Get(const UObject* WorldContextObject);

	/** Server (stage 17 V3): a late change the delegates do not cover (the all-dead end reached during Payout): rebuild
	 *  next tick while in Payout. bRefreshCrewLines: take the CREW row from the death records again. */
	void ServerRebuildSummary(const TCHAR* Why, bool bRefreshCrewLines = false);

	/** Stage 17 V3: the CREW row as lines: "Crew: 2 of 3 reported for duty", then up to MaxDeathLines death lines and
	 *  "+N more" (empty when the summary has no CREW line). The front card and PayoutStatus. */
	static FString BuildCrewSummaryText(const FRunSummary& Summary, int32 MaxDeathLines);

	/** Stage 17 V4: the crew fee lines from this world's death records (per record: the death fee, plus the body fee when
	 *  not recovered; a Lone Crew Policy record only its own line; the last leaver as a death with no body). */
	static void BuildCrewFeeLines(const UObject* WorldContextObject, const FPayoutTuning& Tuning, TArray<FRunMoneyLine>& OutLines);

	// ---- Any side ----

	UFUNCTION(BlueprintPure, Category = "Payout")
	const FRunSummary& GetRunSummary() const { return RunSummary; }

	/**
	 *  Should this machine show the results screen now: the phase is Payout or Complete and the summary is built (late
	 *  joiners too). The controller polls this every frame and calls its ShowRunResults hook on a change.
	 */
	static bool ShouldShowRunResults(const UObject* WorldContextObject);

	/** The results widget class used when the controller Blueprint sets none: URunResultsWidget, built in code. */
	static TSubclassOf<UUserWidget> GetDefaultRunResultsWidgetClass();

	/** True on the machine whose player is the listen-server host (shows CONTINUE; others see "Waiting for <host>"). */
	static bool IsLocalPlayerTheHost(const APlayerController* LocalPlayerController);

	/**
	 *  The HUD fallback line during Payout and Complete, else "": e.g. "Payout: pay 3,100 | fees 600 | NET 2,500 |
	 *  EXEMPLARY". OutColor: red for a net loss, else white.
	 */
	static FString BuildPayoutLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	/** Lines for PayoutStatus (the summary as this machine sees it: crates, fee groups, net, rating). */
	void GetDebugLines(TArray<FString>& OutLines) const;

	/** "EXEMPLARY", "ADEQUATE", "SEE ME" ("" for None). Player-facing (UMETA names are editor-only). */
	static FText GetRatingText(ECrewRating Rating);

	/** The stamp's colour: Cabin Teal, Shuttle Orange, Hazard Red (Docs/ArtStyle.md). */
	static FLinearColor GetRatingColor(ECrewRating Rating);

	/** "Delivered", "Undelivered (returned to sender)", "Lost", "Forfeited (left at the gate)", "Not unloaded". */
	static FText GetCrateOutcomeText(EDeliveryOutcome Outcome);

	/** "3,100" / "-3,150" (culture grouping). */
	static FText FormatMoney(int32 Amount);

	/** "9:41". */
	static FString FormatRunTime(float Seconds);

	/** Fires when the summary changes (server on build, clients on replication). */
	UPROPERTY(BlueprintAssignable, Category = "Payout")
	FRunSummaryChangedSignature OnRunSummaryChanged;

	/** Server only: fires once when the mission reaches Complete, with the final summary (milestone 4's bank listens). */
	UPROPERTY(BlueprintAssignable, Category = "Payout")
	FRunCompletedSignature OnRunCompleted;

	// ---- Server only ----

	/** Server: is this the listen-server host's own controller (the only one whose CONTINUE counts)? */
	static bool IsHostController(const APlayerController* PlayerController);

	/**
	 *  Next run: only in Payout or Complete. bRequireHost = the results screen's CONTINUE (host only); false for the
	 *  NextRun debug command (any player, not in Shipping). Completes the mission, then starts a new one with the same
	 *  run type next tick. OutMessage carries its own [Mission] prefix.
	 */
	static bool TryRequestNextRun(APlayerController* User, const UObject* WorldContextObject, bool bRequireHost, const TCHAR* Source, FString& OutMessage);

	/**
	 *  F7 go-around hook (Docs/ShipFlightDamage_Plan.md F7D.5a), called by UDockingControlComponent at the latch: the time
	 *  behind the AUTO schedule when Arrival began, plus GoAroundSeconds per AUTO go-around, against the late arrival
	 *  grace (plus per damaging field hit). Charges LateArrivalFee once a mission, on any run with a docking. Time spent
	 *  docking by hand never counts.
	 */
	void ServerCheckLateAfterGoArounds(int32 GoArounds, float GoAroundSeconds);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool HasServerAuthority() const;

	UFUNCTION()
	void OnRep_RunSummary();

	UPROPERTY(ReplicatedUsing = OnRep_RunSummary)
	FRunSummary RunSummary;

	/**
	 *  Server: how long entering Payout (or Complete) waits for the receipt to freeze and the refuel to close before it
	 *  builds the summary anyway (s). Any later change still rebuilds it while in Payout.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Payout", meta = (ClampMin = "0", Units = "Seconds"))
	float SourceWaitSeconds = 1.0f;

private:

	/** Server: the next BuildSummary takes the CREW row again (ServerRebuildSummary). */
	bool bRefreshCrewLinesNext = false;

	/** Server (stage 17 V4): the crew death fee lines, taken with the CREW row (first build, or a CREW refresh). */
	TArray<FRunMoneyLine> CrewFeeLines;

	// Server: event handlers
	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	UFUNCTION()
	void HandleTimerExpired(EMissionPhase Phase);

	/** Ledger, receipt, refuel or checklist changed: rebuild next tick while in Payout. */
	UFUNCTION()
	void HandleSourceChanged();

	/** F4c: the asteroid field planned for this leg (hazard pay) and the late arrival watch. */
	UFUNCTION()
	void HandleFieldStateChanged(EAsteroidFieldState NewState);

	/** Server, 1 Hz while a field leg runs: the late arrival fee, once a mission. */
	void CheckLateArrival();

	/** Server, F7: whole seconds the leg ran past its AUTO schedule when Cruise ended (0 if on time or no leg). */
	double LegBehindAtArrival = 0.0;

	/** Server: builds (Payout) or builds and finalises (Complete) for the current phase, waiting for the sources. */
	void ProcessCurrentPhase();

	/** Server: true when the receipt is frozen and the refuel closed (each only if the run has that phase). */
	bool AreSourcesReady(FString& OutWhyNot) const;

	/** Server: computes the summary from the receipt, checklist, refuel and ledger. */
	void BuildSummary();

	/** Server: marks the summary final and fires OnRunCompleted once per mission. */
	void FinaliseRun();

	/** Server: queues ProcessCurrentPhase for the next tick (coalesced; dropped if a mission starts meanwhile). */
	void QueueProcessNextTick();

	/** Server: the queued next run (CONTINUE): StartMission with RunType, unless another mission started first. */
	void StartQueuedNextRun(EMissionRunType RunType, int32 ForMissionSerial);

	/** Server: the template for the current run, or null (read fields through UMissionTemplate::OrDefaults). */
	const UMissionTemplate* FindCurrentTemplate() const;

	void MarkSummaryChanged();

	double GetServerNow() const;

	/** Server: goes up on every MissionStart, so a queued tick for an old mission does nothing. */
	int32 MissionSerial = 0;

	/** Server: mission start (server world time), for the run time. */
	double RunStartServerTime = -1.0;

	/** Server: the Pre-flight Checks soft timer (the launch slot) ran out before the snapshot: no "By the book". */
	bool bLaunchSlotExpired = false;

	/** Server: the wait for the sources began at (server world time); < 0 = not waiting. */
	double SourceWaitStartTime = -1.0;

	/** Server: gave up waiting this mission (built without a frozen receipt or a closed refuel). */
	bool bGaveUpWaiting = false;

	/** Server: a ProcessCurrentPhase is queued for the next tick. */
	bool bProcessQueued = false;

	/** Server: OnRunCompleted fired this mission. */
	bool bRunCompletedFired = false;

	/** Server: CONTINUE accepted, the new mission starts next tick. */
	bool bNextRunQueued = false;

	/** Server: picks Gibby's line; chosen once per mission so a rebuild keeps the same line. */
	int32 GibbyLineSeed = 0;

	// ---- Server, F4c ----

	bool bFieldBound = false;

	/** Legs this mission whose asteroid field actually woke (hazard pay is per leg), and the leg last counted (its start
	 *  server time), so a second wake in the same leg (NavFieldNow) is not paid twice. */
	int32 FieldLegsThisRun = 0;
	double LastFieldLegStart = -1.0;

	/** Switch-on S1: how many of FieldLegsThisRun were light fields (paid AsteroidHazardPayLight, not AsteroidHazardPay). */
	int32 LightFieldLegsThisRun = 0;

	/** The late arrival fee was charged this mission. */
	bool bLateArrivalCharged = false;

	FTimerHandle LateArrivalTimer;
};
