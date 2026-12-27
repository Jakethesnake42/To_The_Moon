// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "MissionDirectorComponent.generated.h"

class UMissionTemplate;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMissionPhaseChangedSignature, EMissionPhase, NewPhase, EMissionPhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMissionTimerExpiredSignature, EMissionPhase, Phase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMissionFeeLedgerChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMissionStartedSignature, EMissionRunType, RunType);

/**
 *  The mission director: the server-owned phase state machine for one mission.
 *  Lives on AToTheMoonGameState so every client gets its replicated state.
 *
 *  Server: StartMission / AdvancePhase / JumpToPhase / ForceExpireTimer / RecordFee change the state.
 *          Soft timers run on the server only; running out charges the phase's late fee once and the
 *          phase carries on. After Refuel the director goes straight to Payout; advancing from Payout
 *          completes the mission.
 *  Clients: read the replicated state; time left is computed locally from the server world time.
 *  Both:   OnPhaseChanged / OnTimerExpired / OnFeeLedgerChanged fire on the server when the change
 *          happens and on clients from OnRep.
 */
UCLASS(ClassGroup = (Mission), meta = (BlueprintSpawnableComponent))
class UMissionDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UMissionDirectorComponent();

	/** Finds the director on the world's game state. Works on server and clients. */
	static UMissionDirectorComponent* Get(const UObject* WorldContextObject);

	// ---- Server only ----

	/** Starts (or restarts) a mission. Uses the template's phases, or the built-in fallback when Template is null.
	 *  R2: bHoldInHangar does every reset, then holds in the Hangar (phase None, bInHangar) instead of entering Boarding. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	bool StartMission(EMissionRunType RunType, const UMissionTemplate* Template, bool bHoldInHangar = false);

	/** R2, server: the Hangar's OPEN THE GATE (the lever, HangarOpen): leaves the Hangar into the first phase (Boarding,
	 *  the full clock, the solo scale read now). False when not in the Hangar. */
	bool ServerOpenGate(const TCHAR* Why);

	/** R2, any side: the Hangar holds (between StartMission and the gate). */
	bool IsInHangar() const { return PhaseState.bInHangar; }

	/**
	 *  Switch-on S3, server (Docs/SwitchOn_Plan.md 6.4): the Dispatch Console's run-type change inside the Hangar. Re-runs
	 *  StartMission's run-type part for the new type and template (every OnMissionStarted reset: the ground crew's
	 *  hold-out, the checklist, the field plan, the roster set-up, which still waits for the gate) and holds in the
	 *  Hangar again, but KEEPS the Hangar visit: the pending order, the returns and the bank are not touched (listeners
	 *  ask IsKeepingHangarVisit). False when not in the Hangar.
	 */
	bool ServerChangeRunTypeInHangar(EMissionRunType RunType, const UMissionTemplate* Template, const TCHAR* Why);

	/** Switch-on S3, server: true during ServerChangeRunTypeInHangar's StartMission (its OnMissionStarting /
	 *  OnMissionStarted broadcasts), so a per-visit system (the Wish Book) keeps its visit. */
	bool IsKeepingHangarVisit() const { return bKeepingHangarVisit; }

	/** Switch-on S3, any side: the run's mission template (null = the built-in fallback), replicated with the phase state. */
	const UMissionTemplate* GetSelectedTemplate() const { return PhaseState.SelectedTemplate; }

	/** R2, server: true during StartMission's OnMissionStarting / OnMissionStarted broadcasts when the run will hold in the
	 *  Hangar (bInHangar is set only after them), so a reset can leave the gate-side setup (the passengers) for the gate. */
	bool IsStartingIntoHangar() const { return bStartingIntoHangar; }

	/** Moves to the next phase. Refuel goes straight to Payout; Payout completes the mission. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	bool AdvancePhase();

	/** Jumps to a phase in the current mission's list (Complete ends the mission). Fails if the run type skips it. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	bool JumpToPhase(EMissionPhase Phase);

	/**
	 *  Another system takes over ending the current phase (the nav state ends Cruise when the ship reaches the arrival
	 *  distance, Docs/ShipFlightDamage_Plan.md F1): cancels the phase's auto-advance timer. GetAutoAdvanceSecondsLeft then
	 *  returns -1 until the next phase. Fails if PhaseSerial is not the current phase's or there is no auto-advance.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	bool SuspendAutoAdvance(int32 PhaseSerial);

	/**
	 *  Server: the crew size changed (a join or a leave). Re-applies the solo timer multiplier to the running timer, keeping
	 *  the time already elapsed: the phase ends at Start + TimerSeconds * the new scale. Only for a running, unexpired,
	 *  timed phase; the caller decides when that is fair (the game mode: Boarding, before anything is loaded).
	 *  Returns true if the timer changed.
	 */
	bool RescaleTimerForCrewSize();

	/**
	 *  Stage 14b: stops the current phase's soft timer with no fee and no overtime (a signature in the Turnaround stops
	 *  the dock clock, Docs/MixedRuns_Plan.md rule 3). The phase carries on; the clock freezes. Fails on untimed or
	 *  already stopped phases. A timer that already ran out (fee charged) can still be stopped (its overtime freezes).
	 */
	bool StopPhaseTimer(const TCHAR* Why);

	/** Server: the solo timer scale a timed phase starting now gets (the template's SoloTimerMultiplier with exactly one
	 *  player, else 1). Shore leave's own clock reads it once when the Turnaround starts. */
	float GetSoloTimerScaleNow() const { return GetTimerScaleForPhaseStart(); }

	/** Stage 17 V3.8, server: the all-dead end. Sets bCrewLost (replicated with the phase state) once per mission; the
	 *  caller tows the ship and jumps to Payout. Where: ECrewLostWhere as a byte. False if already set or no mission. */
	bool ServerSetCrewLost(uint8 Where);

	/** Any side: the all-dead end happened this mission. */
	bool IsCrewLost() const { return PhaseState.bCrewLost; }

	/** Runs out the current phase's timer now (debug). Fails on untimed or already expired phases. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	bool ForceExpireTimer();

	/**
	 *  Adds a line to the fee ledger. Every caller names the statement group (Docs/RefuelPayout_Plan.md, Decision 9);
	 *  Other is the fallback and logs a warning so the line gets a real category. Amount is a positive charge; bonuses
	 *  are not ledger lines (the payout puts them on the run summary, stage 6d).
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	void RecordFee(EMissionPhase Phase, const FText& Reason, int32 Amount, EMissionFeeCategory FeeCategory = EMissionFeeCategory::Other);

	/** Display name of a fee category ("Late fees", "Cargo losses", ...), for the HUD, logs and the results screen. */
	static FText GetFeeCategoryDisplayName(EMissionFeeCategory FeeCategory);

	// ---- Any side ----

	UFUNCTION(BlueprintPure, Category = "Mission")
	const FMissionPhaseState& GetPhaseState() const { return PhaseState; }

	UFUNCTION(BlueprintPure, Category = "Mission")
	EMissionPhase GetCurrentPhase() const { return PhaseState.Phase; }

	/** True between StartMission and Complete. */
	UFUNCTION(BlueprintPure, Category = "Mission")
	bool IsMissionActive() const;

	/** The current mission's phase list (replicated, for UI such as "next up"). */
	UFUNCTION(BlueprintPure, Category = "Mission")
	const TArray<FMissionPhaseEntry>& GetActivePhases() const { return ActivePhases; }

	UFUNCTION(BlueprintPure, Category = "Mission")
	const TArray<FMissionFeeEntry>& GetFeeLedger() const { return FeeLedger; }

	UFUNCTION(BlueprintPure, Category = "Mission")
	int32 GetTotalFees() const;

	/** True if the current phase has a soft timer. */
	UFUNCTION(BlueprintPure, Category = "Mission")
	bool IsCurrentPhaseTimed() const;

	/** Seconds until the director moves on by itself (the current entry's AutoAdvanceSeconds), from the server world
	 *  time. Negative = never (no auto-advance, or another system took it over: SuspendAutoAdvance). Any side. */
	UFUNCTION(BlueprintPure, Category = "Mission")
	float GetAutoAdvanceSecondsLeft() const;

	/** Seconds left on the current phase's timer, from the server world time. Negative = overtime. 0 if untimed. */
	UFUNCTION(BlueprintPure, Category = "Mission")
	float GetTimeLeftSeconds() const;

	UFUNCTION(BlueprintPure, Category = "Mission")
	static FText GetPhaseDisplayName(EMissionPhase Phase);

	/** The phase's name on this run: "Turnaround" for Cargo Unload on a turnaround run (rule 7), else GetPhaseDisplayName. */
	FText GetPhaseNameForRun(EMissionPhase Phase) const;

	// ---- Stage 14b, the Turnaround (Docs/MixedRuns_Plan.md): any side, from the replicated run type and phase list ----

	/** The run carries passengers and runs Cargo Unload as the Turnaround: its phase list has Cargo Unload and no Shore
	 *  Leave (shore leave runs inside Cargo Unload, with its own clock). */
	bool IsTurnaroundRun() const;

	/** IsTurnaroundRun and the current phase is Cargo Unload. */
	bool IsTurnaround() const;

	/** The run has a shore leave: a Shore Leave phase, or a turnaround run. */
	bool RunHasShoreLeave() const;

	/** Shore leave's window is the current phase: Shore Leave, or the Turnaround. The launch key departs from it, the
	 *  pump opens with it and the tug fetches anyone left ashore when the ship departs from it. */
	bool IsShoreLeaveWindow() const;

	UFUNCTION(BlueprintPure, Category = "Mission")
	static FText GetRunTypeDisplayName(EMissionRunType RunType);

	/** Fires when the phase changes (including mission start and Complete). */
	UPROPERTY(BlueprintAssignable, Category = "Mission")
	FMissionPhaseChangedSignature OnPhaseChanged;

	/** Fires once when a phase's soft timer runs out. */
	UPROPERTY(BlueprintAssignable, Category = "Mission")
	FMissionTimerExpiredSignature OnTimerExpired;

	/** Fires when a fee is added or the ledger is cleared. */
	UPROPERTY(BlueprintAssignable, Category = "Mission")
	FMissionFeeLedgerChangedSignature OnFeeLedgerChanged;

	/**
	 *  Server only: fires in StartMission after the old mission is dropped and the ledger is cleared, just before
	 *  the first phase is entered (so OnPhaseChanged follows). Systems that hold per-mission state reset here
	 *  (e.g. the cargo manifest puts crates back on the dock).
	 */
	UPROPERTY(BlueprintAssignable, Category = "Mission")
	FMissionStartedSignature OnMissionStarted;

	/** Server only, native: fires just before OnMissionStarted, so a system can put people back first (stage 17 V2: the
	 *  crew vitals take the limp mode off before the airlock's set-down moves anyone). Dynamic delegates have no order. */
	FSimpleMulticastDelegate OnMissionStarting;

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	bool HasServerAuthority() const;
	double GetServerWorldTime() const;

	void EnterPhaseAtIndex(int32 Index);

	/** Server: the scale for a timed phase starting now: SoloTimerMultiplier with exactly one player, else 1. */
	float GetTimerScaleForPhaseStart() const;

	void CompleteMission();
	void HandlePhaseTimerElapsed();
	void HandleAutoAdvanceElapsed(int32 PhaseSerial);
	bool ExpireCurrentTimer(bool bForced);
	void BroadcastPhaseChange(EMissionPhase OldPhase);

	UFUNCTION()
	void OnRep_PhaseState();

	UFUNCTION()
	void OnRep_FeeLedger();

	UPROPERTY(ReplicatedUsing = OnRep_PhaseState)
	FMissionPhaseState PhaseState;

	UPROPERTY(Replicated)
	TArray<FMissionPhaseEntry> ActivePhases;

	UPROPERTY(ReplicatedUsing = OnRep_FeeLedger)
	TArray<FMissionFeeEntry> FeeLedger;

	/** Server: soft timer for the current phase. */
	FTimerHandle PhaseTimerHandle;

	/** Server: the current phase's auto-advance (AutoAdvanceSeconds). */
	FTimerHandle AutoAdvanceTimerHandle;

	/**
	 *  Server: this mission's solo timer multiplier (template, or the template defaults), set in StartMission. Applied
	 *  to a timed phase's TimerSeconds when it starts with exactly one player (Docs/Economy.md, "Co-op scaling"). The
	 *  replicated PhaseDuration carries the scaled length, so clients need nothing else.
	 */
	float SoloTimerMultiplier = 1.0f;

	/** Server: StartMission is broadcasting its resets for a run that will hold in the Hangar. */
	bool bStartingIntoHangar = false;

	/** Server: ServerChangeRunTypeInHangar is running its StartMission (the Hangar visit stays open). */
	bool bKeepingHangarVisit = false;

	/** Server: a crew-size rescale that shortens a running timer always leaves at least this many seconds. */
	static constexpr float RescaleMinRemainingSeconds = 30.0f;

	/** Client: what we last broadcast, so OnRep only fires events for real changes. */
	EMissionPhase LastSeenPhase = EMissionPhase::None;
	int32 LastSeenPhaseSerial = 0;
	bool bLastSeenTimerExpired = false;
};
