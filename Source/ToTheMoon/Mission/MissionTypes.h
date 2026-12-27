// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MissionTypes.generated.h"

class UMissionTemplate;

/** Log category for the mission director and everything that drives mission phases. */
DECLARE_LOG_CATEGORY_EXTERN(LogMission, Log, All);

/** The kind of run. Each run type has its own phase list (see UMissionTemplate). */
UENUM(BlueprintType)
enum class EMissionRunType : uint8
{
	Cargo,
	Passenger,
	Mixed
};

/**
 *  Every phase a mission can go through, in mission order (see Docs/MissionFlow_Plan.md, "The mission at a glance").
 *  Run types skip the phases they don't use. None = no mission started; Complete = payout done, mission over.
 *  Assets store these by name, so new values can be inserted later without breaking saved templates.
 */
UENUM(BlueprintType)
enum class EMissionPhase : uint8
{
	None			UMETA(DisplayName = "No Mission"),
	Boarding,
	PreflightChecks	UMETA(DisplayName = "Pre-flight Checks"),
	Launch,
	TicketCheck		UMETA(DisplayName = "Boarding-pass Check"),
	Cruise,
	InFlightEvents	UMETA(DisplayName = "In-flight Events"),
	Arrival			UMETA(DisplayName = "Arrival (Docking)"),
	CargoUnload		UMETA(DisplayName = "Cargo Unload"),
	ShoreLeave		UMETA(DisplayName = "Shore Leave"),
	Refuel,
	Payout,
	Complete		UMETA(DisplayName = "Mission Complete")
};

/** One step of a mission template: which phase, its soft timer, and the fee charged once if the timer runs out. */
USTRUCT(BlueprintType)
struct FMissionPhaseEntry
{
	GENERATED_BODY()

	/** The phase this entry runs. None and Complete are ignored if put in a template. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	EMissionPhase Phase = EMissionPhase::None;

	/** Soft timer in seconds. 0 = untimed. Running out never ends the phase; it only charges LateFee once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (ClampMin = "0", Units = "Seconds"))
	float TimerSeconds = 0.0f;

	/** Fee charged once when the timer runs out. PLACEHOLDER numbers until economy-designer sets them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (ClampMin = "0"))
	int32 LateFee = 0;

	/**
	 *  The director moves on to the next phase by itself this long after the phase starts (s). 0 = never (the crew or
	 *  another system ends the phase). Not a soft timer: no fee, no overtime. Used for the flight length (Cruise) and
	 *  phases with no content yet (In-flight Events). Docs/ArrivalUnload_Plan.md, Decision 1.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (ClampMin = "0", Units = "Seconds"))
	float AutoAdvanceSeconds = 0.0f;

	FMissionPhaseEntry() = default;
	FMissionPhaseEntry(EMissionPhase InPhase, float InTimerSeconds, int32 InLateFee, float InAutoAdvanceSeconds = 0.0f)
		: Phase(InPhase), TimerSeconds(InTimerSeconds), LateFee(InLateFee), AutoAdvanceSeconds(InAutoAdvanceSeconds) {}
};

/**
 *  Which group of the payout statement a ledger line belongs to (Docs/RefuelPayout_Plan.md, stage 5a). The payout
 *  totals the ledger by category, so every RecordFee caller names one. Other is the "someone forgot" bucket and logs a
 *  warning when used. Bonuses labels the run summary's bonus lines (FRunMoneyLine); RecordFee is not used for them.
 */
UENUM(BlueprintType)
enum class EMissionFeeCategory : uint8
{
	LateFees		UMETA(DisplayName = "Late Fees"),
	CargoLosses		UMETA(DisplayName = "Cargo Losses"),
	Consequences,
	Crew			UMETA(DisplayName = "Crew"),
	Fuel,
	Bonuses,
	Other,
	/** Passenger runs: left at the gate, lost luggage (Docs/PassengerRuns_Plan.md). Added last so stored values keep. */
	Passengers,
	/** Ship damage (Docs/ShipFlightDamage_Plan.md F3): one line per damaged zone, depot fire crew, or the recovery tug. */
	ShipRepairs		UMETA(DisplayName = "Ship Repairs"),
	/** Economy "Airlock and recovery" (F6c, stage 9 and 11): spacewalk reports, tug tows, later airlock recharges. Added last.
	 *  Shown as "Accidents and recovery" from stage 17 V4 (crew deaths, the out-of-fuel tow). */
	AirlockRecovery	UMETA(DisplayName = "Accidents and Recovery")
};

/** One line of the mission's fee ledger (late fees, cargo losses, consequences, crew, fuel). Bonuses are not ledger lines. */
USTRUCT(BlueprintType)
struct FMissionFeeEntry
{
	GENERATED_BODY()

	/** Phase the fee was charged in. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	EMissionPhase Phase = EMissionPhase::None;

	/** Statement group this line is totalled under. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	EMissionFeeCategory Category = EMissionFeeCategory::Other;

	/** Why the crew was charged, for the results screen. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FText Reason;

	/** Amount charged (positive = money taken off the payout). */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	int32 Amount = 0;
};

/** The replicated "where are we" of the mission. Replicated as one struct so clients get it in one piece. */
USTRUCT(BlueprintType)
struct FMissionPhaseState
{
	GENERATED_BODY()

	/** Current phase. None before a mission starts, Complete after payout. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	EMissionPhase Phase = EMissionPhase::None;

	/** Index of the current phase in the active phase list (INDEX_NONE when None or Complete). */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	int32 PhaseIndex = INDEX_NONE;

	/** Run type of the current mission. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	EMissionRunType RunType = EMissionRunType::Cargo;

	/** Server world time (AGameStateBase::GetServerWorldTimeSeconds) when the phase started. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	double PhaseStartServerTime = 0.0;

	/** Soft timer length in seconds; 0 = untimed. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	float PhaseDuration = 0.0f;

	/** True once this phase's timer has run out (the fee has been charged; the phase carries on). */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	bool bTimerExpired = false;

	/** Goes up by one every time a phase is entered, so clients notice a re-entry of the same phase. */
	UPROPERTY()
	int32 PhaseSerial = 0;

	/** Another system ends this phase instead of its AutoAdvanceSeconds (the nav state ends Cruise on arrival distance,
	 *  Docs/ShipFlightDamage_Plan.md F1). Cleared on every phase entry. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	bool bAutoAdvanceSuspended = false;

	/** Stage 14b: the soft timer was stopped with no fee (a signature in the Turnaround stops the dock clock). The phase
	 *  carries on; the clock shows TimerStoppedSecondsLeft, frozen. Cleared on every phase entry. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	bool bTimerStopped = false;

	/** Seconds that were left when the timer stopped (negative = it was already in overtime). */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	float TimerStoppedSecondsLeft = 0.0f;

	/** Stage 17 V3.8: every crew member died: the all-dead end (TOTAL LOSS). Set once, cleared by StartMission. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	bool bCrewLost = false;

	/** Server world time the all-dead end began (the CREW LOST card runs from here). */
	UPROPERTY()
	double CrewLostServerTime = 0.0;

	/** Where the ship was at the all-dead end (ECrewLostWhere: 0 the pad, 1 towed, 2 docked, 3 refused at the berth). */
	UPROPERTY()
	uint8 CrewLostWhere = 0;

	/** R2 (Docs/RewardLoop_Plan.md "R2 build spec"): the Hangar on the Gate 3 deck. StartMission did every reset and
	 *  holds here with the phase None (no timers, fees or drains) until the host pulls OPEN THE GATE (ServerOpenGate:
	 *  Boarding). Cleared by any phase entry. Not a phase: phase ordinals are compared all over the code. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	bool bInHangar = false;

	/** Switch-on S3 (Docs/SwitchOn_Plan.md 6.4): the mission template this run started with (null = the built-in
	 *  fallback for RunType). The Dispatch Console's chosen card; it replicates with the run type, so the two never
	 *  disagree on a client. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UMissionTemplate> SelectedTemplate = nullptr;
};
