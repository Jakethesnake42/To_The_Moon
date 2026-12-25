// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Docking/DockingTypes.h"
#include "Flight/ShipDockingTypes.h"
#include "Mission/MissionTypes.h"
#include "DockingControlComponent.generated.h"

class ADockingStation;
class APawn;
class APlayerController;
class UShipNavComponent;

/** Gameplay's docking state, replicated as one struct (F7). Who flies and where the ship is are the nav's. */
USTRUCT()
struct FDockingNetState
{
	GENERATED_BODY()

	/** Nobody in control (the ship holds): AUTO takes over at this server time. A person in control: AUTO takes over at
	 *  this time if there is no latch (the 90 s rule). 0 = no countdown. */
	UPROPERTY()
	double CountdownEndServerTime = 0.0;

	/** A person has had control this docking (nobody in control now reads HOLDING, not STAND BY). */
	UPROPERTY()
	bool bOperatorHadControl = false;

	/** AUTO's misses this docking (the strike lamps; never reset by a take-over or a join). */
	UPROPERTY()
	uint8 Strikes = 0;

	/** Bumps this docking (by hand, or AUTO's hard dock): "Docking collar scuffed". */
	UPROPERTY()
	uint8 Bumps = 0;

	/** WAVE-OFF lit: from AUTO's miss until the go-around is done (or a person takes over). */
	UPROPERTY()
	bool bWaveOffLit = false;

	/** Bumped at each event, so every machine plays its sound or PA once (never for a late joiner's first copy). */
	UPROPERTY()
	uint8 HandOffCount = 0;

	UPROPERTY()
	uint8 WaveOffCount = 0;

	UPROPERTY()
	uint8 HardDockCount = 0;

	/** BERTH CLOSED: Payout at RefusalEndServerTime. */
	UPROPERTY()
	bool bRefused = false;

	UPROPERTY()
	double RefusalEndServerTime = 0.0;

	/** The latch and who did it (the results line). */
	UPROPERTY()
	bool bLatched = false;

	/** Server time of the latch: the DOCK monitors stay on a few seconds after it, then power down. */
	UPROPERTY()
	double LatchedServerTime = 0.0;

	UPROPERTY()
	EDockControl DockedBy = EDockControl::StandBy;

	UPROPERTY()
	FString DockedByName;

	UPROPERTY()
	float ContactClosingMs = 0.0f;

	UPROPERTY()
	float ContactOffsetM = 0.0f;

	/** AUTO has the back-in only because the 90 s ran out: the person still at the station steps away and back to take
	 *  over again. */
	UPROPERTY()
	bool bAutoAfterTimeout = false;
};

/**
 *  F7: the docking station's rules (Docs/ShipFlightDamage_Plan.md F7D.3-F7D.5b; "F7 build split and interface"). Lives on
 *  AToTheMoonGameState. physics-netcode's UShipNavComponent flies the back-in (phases, controller, contact, AUTO's
 *  flying); this decides who gets it and what it costs.
 *
 *  Server: hands the station's operator to the nav (SetDockOperator / ClearDockOperator, polled at 10 Hz); runs the
 *          countdowns (nobody in control 15 s, a person 90 s without a latch: AUTO); rolls each AUTO attempt (per-mission
 *          seed, the Docking.* odds and the zone states at the attempt's start) for StartAutoDocking and OnDockAutoReady;
 *          counts strikes on OnDockWaveOff and refuses the berth on the last (RefuseBerth, BERTH CLOSED, 6 s, then straight
 *          to Payout with the bill frozen and everything aboard returned to sender); on OnDockLatched records the results
 *          line and runs the go-around late check (UPayoutComponent::ServerCheckLateAfterGoArounds). Arrival's clunk,
 *          depot and unload hang on OnDockLatched in UArrivalSequenceComponent.
 *  Every machine: GetControl() (from the nav's phase and controller plus this state) drives the station's lamps, the
 *          cockpit DOCKING STN lamp, the pilot line, the Next step lines and the PA lines (turnaround, wave-off, berth
 *          closed, "Docked! Firmly.").
 */
UCLASS(ClassGroup = (Docking), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UDockingControlComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDockingControlComponent();

	/** The component on the world's game state. Any side. */
	static UDockingControlComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	const FDockingNetState& GetNetState() const { return NetState; }
	const FDockStationTuning& GetTuning() const { return Tuning; }

	/** What the lamps say now. */
	EDockControl GetControl() const;

	/** The nav's dock phase (None without a nav). */
	EShipDockPhase GetDockPhase() const;

	/** The back-in legs (BackIn, Bounce, GoAround, Latched): the dials read, the hull cam's AUTO shows DOCK. */
	static bool IsBackInPhase(EShipDockPhase Phase);
	static bool IsBackInShowing(const UObject* WorldContextObject);

	/** The berth was refused this mission (Arrival must not dock the ship). */
	static bool IsBerthRefused(const UObject* WorldContextObject);

	/** Server: every bag and passenger still aboard is returned to sender with its existing fine ("Returned to sender: X
	 *  (Why)"), the F7D.5b rule; also stage 17 V3.8's all-dead stand-in before the unload. Returns the total billed. */
	int32 ServerBillReturnedToSender(const FText& Why);

	/** Server (stage 17 V4, the abandoned flight): what ServerBillReturnedToSender would bill now (0 once it has billed). */
	int32 EstimateReturnedToSender() const;

	/** Seconds left on the hand-off / hold / 90 s countdown (-1: none). */
	float GetCountdownSecondsLeft() const;

	/** The display name of a pawn ("Zib"). */
	static FString DescribePawn(const APawn* Pawn);

	/** The pilot panel line: "Docking station has control (Zib)", "AUTO is backing her in", ... "" if none. */
	static FString BuildPilotPanelLine(const UObject* WorldContextObject);

	/** The HUD's Next step lines for Arrival (false: no nav docking under way, use the old lines). */
	static bool BuildNextStepLines(const APlayerController* PC, TArray<FString>& OutLines);

	/** The results card's docking line ("Docked by Zib: 0.3 m/s, 0.2 m off. Textbook."). */
	FString BuildResultsLine() const;
	int32 GetGoArounds() const { return GoAroundsThisDocking; }

	/** AUTO's odds for an attempt starting now (from the zone states; 0..1). bOutDamaged: a pod Broken or the engine bay
	 *  Holed (Heavy hard docks 3 in 4). */
	void ComputeAutoOdds(float& OutMiss, float& OutBump, bool& bOutDamaged) const;

	// ---- Debug (server, not in Shipping) ----

	/** DockStatus, DockAuto [clean|bump|miss|seed N], DockRefuse, DockBump [heavy] [left|right], DockOffset <x> <z>,
	 *  DockGate. Lines for the caller. */
	void RunDebugCommand(const FString& Command, const FString& Args, TArray<FString>& OutLines);
	void GetDebugLines(TArray<FString>& OutLines) const;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_NetState();

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FDockingNetState NetState;

	/** The mission's docking numbers (copied from the template at MissionStart so clients have them). */
	UPROPERTY(Replicated)
	FDockStationTuning Tuning;

private:

	/** Server: the returned-to-sender lines, billed (bRecord) or only summed. Bags not delivered; passengers aboard
	 *  unless the ship latched (they were delivered). */
	int32 ReturnedToSenderLines(const FText& Why, bool bRecord) const;

	/** Server (stage 17 V4): returned-to-sender billed this mission (once per mission: the refusal or the crew loss). */
	bool bReturnedToSenderBilled = false;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	// The nav's docking events (bound on every machine; the rules run on the server)
	UFUNCTION()
	void HandleDockPhaseChanged(EShipDockPhase NewPhase, EShipDockPhase OldPhase);

	UFUNCTION()
	void HandleDockContact(const FShipDockContact& Contact);

	UFUNCTION()
	void HandleDockLatched();

	UFUNCTION()
	void HandleDockWaveOff();

	void HandleDockAutoReady();

	bool HasServerAuthority() const;
	double GetNow() const;

	/** Server: the mission is in Arrival (strikes, wave-offs and the refusal count only there). */
	bool IsInArrival() const;
	UShipNavComponent* GetNav() const;
	ADockingStation* FindStation() const;

	// ---- Server ----

	void ServerTick();
	bool StartAutoAttempt(const TCHAR* Why);
	FShipDockAutoPlan RollAttempt(float& OutMiss, float& OutBump);
	void BeginRefusal(const TCHAR* Why);
	void FinishRefusal();
	void ResetDocking();
	void ReplicateNow();

	// ---- Local (every machine) ----

	void PlayStateEvents();

	mutable TWeakObjectPtr<ADockingStation> CachedStation;
	mutable double NextStationLookup = 0.0;
	TWeakObjectPtr<UShipNavComponent> BoundNav;
	FDelegateHandle AutoReadyHandle;

	// Server
	FRandomStream DockRandom;
	int32 MissionSeed = 0;
	int32 DebugFixedSeed = -1;
	bool bForceNext = false;
	EShipDockAutoOutcome ForcedNextOutcome = EShipDockAutoOutcome::Clean;
	FShipDockAutoPlan CurrentPlan;
	int32 AttemptsThisDocking = 0;
	int32 GoAroundsThisDocking = 0;
	TWeakObjectPtr<APawn> PushedOperator;
	double NextOperatorRetry = 0.0;
	EShipDockController LastController = EShipDockController::None;
	bool bTrackingController = false;

	// Local: what this machine has shown (late joiners start from the current values)
	bool bShownSeeded = false;
	uint8 ShownWaveOffCount = 0;
	uint8 ShownHardDockCount = 0;
	bool bShownRefused = false;
};
