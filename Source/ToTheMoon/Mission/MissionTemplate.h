// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Mission/MissionTypes.h"
#include "Preflight/LaunchSequenceTypes.h"
#include "Arrival/ArrivalTypes.h"
#include "Refuel/RefuelTypes.h"
#include "Payout/PayoutTypes.h"
#include "Passengers/PassengerTypes.h"
#include "Flight/ShipNavTypes.h"
#include "Damage/ShipDamageTypes.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "Repair/RepairTypes.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaJobTypes.h"
#include "Docking/DockingTypes.h"
#include "MissionTemplate.generated.h"

/**
 *  Designer-authored phase list for one run type (Cargo, Passenger or Mixed).
 *  Create one in the Content Browser (Miscellaneous > Data Asset > MissionTemplate) and add it to the
 *  game mode's Mission Templates list. Without an asset the director uses MakeDefaultPhases().
 *
 *  The director always makes Payout the last phase and jumps from Refuel straight to Payout
 *  (no played return flight), whatever the list says.
 */
UCLASS(BlueprintType)
class UMissionTemplate : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Run type this template is used for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	EMissionRunType RunType = EMissionRunType::Cargo;

	/** Phases in order. Leave out the phases this run type skips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (TitleProperty = "Phase"))
	TArray<FMissionPhaseEntry> Phases;

	/** The contract's name on the statement ("Depot Run 001 | Cargo run to Gibby's Orbital Depot"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText ContractName = NSLOCTEXT("MissionTemplate", "DefaultContractName", "Depot Run 001");

	/**
	 *  With exactly one player connected when a timed phase starts, its soft timer is this much longer (Docs/Economy.md,
	 *  "Co-op scaling"). 2-4 players use the phase timers as listed. The director reads it at StartMission.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (ClampMin = "0.1"))
	float SoloTimerMultiplier = 1.25f;

	/** What skipped pre-flight checks cost in flight (Docs/PreflightChecks_Plan.md, Decision 6). Numbers: Docs/Economy.md.
	 *  Without a template asset the launch sequence uses these defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Pre-flight")
	FPreflightConsequenceFees ConsequenceFees;

	/** Where the run goes; the HUD says "Arriving at <this> in 0:31" and "Docked at <this>" (Docs/ArrivalUnload_Plan.md). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Arrival")
	FText DestinationName = NSLOCTEXT("MissionTemplate", "DefaultDestination", "Gibby's Orbital Depot");

	/** The nav state's flight feel for this run: speeds, yoke response, wobble, lane size, fuel dial, felt motion
	 *  (Docs/ShipFlightDamage_Plan.md, F1). The leg length is AutoCruiseSpeedMs x the Cruise entry's AutoAdvanceSeconds.
	 *  PLACEHOLDERS (physics-netcode). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Flight")
	FShipNavTuning FlightTuning;

	/** Ship damage (Docs/ShipFlightDamage_Plan.md F3): repair prices and hull loss per zone, fire chances and spread, the
	 *  tow fee. Numbers: Docs/Economy.md "Ship damage" (Data/Milestone4F_Damage.csv); the defaults are the CSV's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Damage")
	FShipDamageTuning DamageTuning;

	/** Asteroid field on the Cruise leg (Docs/ShipFlightDamage_Plan.md F4). Off by default: Cruise stays 45 s cargo /
	 *  120 s passenger. On: Cruise lasts at least CruiseSecondsWithField (90 s) on AUTO. Copied to clients once a mission. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Hazards")
	FAsteroidFieldSpec AsteroidField;

	/** Inside repairs (Docs/ShipFlightDamage_Plan.md F5): weld times, foam, extinguisher charge, fire moods, lost-tool
	 *  values. PLACEHOLDERS for playtest. Copied to clients by UShipRepairComponent at MissionStart. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Repair")
	FShipRepairTuning RepairTuning;

	/** EVA airlock and suit (Docs/EVA_Plan.md F6a): suit holds, seal and cycle times, the rack, the lamp. PLACEHOLDERS for
	 *  playtest. Copied to clients by AEvaAirlock at MissionStart. The tether and movement numbers are physics-netcode's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|EVA")
	FEvaAirlockTuning EvaAirlockTuning;

	/** EVA outside jobs (Docs/EVA_Plan.md F6b): hits, rivets, strokes, pry and bolt times, reach, the co-op speed-up.
	 *  PLACEHOLDERS for playtest. Copied to clients by UEvaJobComponent at MissionStart. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|EVA")
	FEvaJobTuning EvaJobTuning;

	/** The docking timeline at Arrival (brake, clunk, exterior switch, length). PLACEHOLDERS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Arrival")
	FDockingTuning DockingTuning;

	/** F7 docking station (Docs/ShipFlightDamage_Plan.md F7D.3-F7D.5b): hand-off and fallback times, AUTO's odds and
	 *  strikes, the refusal, the dials and beeper. PLACEHOLDERS (Data/Milestone4F_Damage.csv Docking.* rows). Copied to
	 *  clients by UDockingControlComponent at MissionStart. The back-in's flying numbers are the nav's (FShipNavTuning). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Arrival")
	FDockStationTuning DockStationTuning;

	/** Undelivered fee and the Payout pay cuts for damaged and late crates. Numbers: Docs/Economy.md. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Arrival")
	FDeliveryFees DeliveryFees;

	/** Tank, arrival level, flow, surges and departure holds at the depot (Docs/RefuelPayout_Plan.md, stage 5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Refuel")
	FRefuelTuning RefuelTuning;

	/** What the depot bills on leaving Refuel (fuel, spill, emergency top-up, hose). Numbers: Docs/Economy.md. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Refuel")
	FFuelPrices FuelPrices;

	/** Contract pay per crate = the crate type's DeliveryPay x this (a per-contract knob for later destinations); fares
	 *  too. Read it through GetContractPayMultiplier (a Mixed run without an asset pays x0.85). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Payout", meta = (ClampMin = "0"))
	float ContractPayMultiplier = 1.0f;

	/** Gibby's stamp thresholds and the bonuses (Docs/RefuelPayout_Plan.md, stage 6). Numbers: Docs/Economy.md. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Payout")
	FPayoutTuning PayoutTuning;

	/** Passenger runs (Docs/PassengerRuns_Plan.md, stage 7): the roster, boarding release, walk speeds, reactions, fare
	 *  and fees. Read on Passenger and Mixed runs only. PLACEHOLDERS: money for economy-designer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Passengers")
	FPassengerRunTuning PassengerTuning;

	/** Stage 11 (Docs/PassengerExtras_Plan.md section 4; CSV Event.BlowoutChance): the chance this run schedules the rear
	 *  door blowout, rolled once at MissionStart on Passenger and Mixed runs (Cargo runs never roll). Set 0 on cargo
	 *  templates to be explicit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Passengers", meta = (ClampMin = "0", ClampMax = "1"))
	float BlowoutChance = 0.5f;

	/** Stage 14b (Docs/MixedRuns_Plan.md, the Turnaround): on a run that runs shore leave inside Cargo Unload (no Shore
	 *  Leave phase in Phases), shore leave's own soft clock (s), started with the Turnaround (solo x SoloTimerMultiplier,
	 *  read once). Runs with a Shore Leave phase use that phase's timer instead. CSV Shore.ShoreLeaveSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Passengers", meta = (ClampMin = "1", Units = "Seconds"))
	float ShoreClockSeconds = 300.0f;

	/** Stage 14b: charged once when the shore clock runs out ("Shore leave ran over", Late fees); everyone still ashore
	 *  takes the Late back mood hit. CSV Shore.ShoreLeaveLateFee. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Passengers", meta = (ClampMin = "0"))
	int32 ShoreClockLateFee = 200;

	/** Stage 8 (Docs/PassengerExtras_Plan.md section 5): stowaways hidden aboard at MissionStart (0 or 1), on Passenger and
	 *  Mixed runs, when the StowawayChance roll passes. "Depot Shuttle 002" has 1. With no template asset the built-in
	 *  passenger run plays as Depot Shuttle 002 (UTicketCheckComponent: 1 on Passenger runs, 0 on Mixed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Passengers", meta = (ClampMin = "0", ClampMax = "1"))
	int32 StowawayCount = 0;

	/** Stage 8: the chance the run's StowawayCount stowaway(s) are aboard at all, rolled once by the server at MissionStart
	 *  (about half of passenger runs, so SOULS ABOARD stays a puzzle; Docs/Economy.md item 76). The run with no template
	 *  asset uses the same 0.5. The StowawaySpawn debug command ignores it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Passengers", meta = (ClampMin = "0", ClampMax = "1"))
	float StowawayChance = 0.5f;

	// ---- Switch-on S3: the Dispatch Console's card (Docs/SwitchOn_Plan.md 6.2-6.4, Docs/Art/Brief_DispatchConsole.md 3).
	// The card's name is ContractName (22 characters at most), the pay line is worked out from the payout data. Empty
	// fields use the run type's default (the Get* helpers below). Text lengths are data rules: the console warns once.

	/** "Any crew. Easiest solo." Up to two card lines of 30 characters (split at a space; or put a line break in). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Dispatch")
	FText CrewAdvice;

	/** "4 crates: 1 fragile, 1 heavy". At most 30 characters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Dispatch")
	FText AboardText;

	/** The crew icon's heads (1-4: the advice's best crew size). 0 = the run type's default (1 / 2 / 3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Dispatch", meta = (ClampMin = "0", ClampMax = "4"))
	int32 BestCrewSize = 0;

	/** The unlock, the Wish Book catalogue's pattern: a company record counter (RunsCompleted, PassengerRunsCompleted,
	 *  FieldRunsCompleted, ExemplaryStamps...) that must reach UnlockCount. "None" = open from the start. Empty = the run
	 *  type's default (Cargo open, Passenger RunsCompleted 1, Mixed PassengerRunsCompleted 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Dispatch")
	FString UnlockRecordKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Dispatch", meta = (ClampMin = "0"))
	int32 UnlockCount = 0;

	/** The card's advice, aboard line and crew heads: the template's, or the run type's default when empty or null. */
	static FText GetCrewAdvice(const UMissionTemplate* Template, EMissionRunType InRunType);
	static FText GetAboardText(const UMissionTemplate* Template, EMissionRunType InRunType);
	static int32 GetBestCrewSize(const UMissionTemplate* Template, EMissionRunType InRunType);

	/** The unlock (record key and count): the template's, or the run type's default. OutKey "None" = always open. */
	static void GetUnlock(const UMissionTemplate* Template, EMissionRunType InRunType, FString& OutKey, int32& OutCount);

	/** The card's data rules (name 22, aboard 30, advice 2 x 30 characters): a line per broken rule. */
	static void CheckDispatchText(const UMissionTemplate* Template, EMissionRunType InRunType, TArray<FString>& OutProblems);

	/** Built-in fallback phase list for a run type, used when no template asset is assigned. Numbers: Docs/Economy.md
	 *  (Data/Milestone3_Economy.csv). */
	static TArray<FMissionPhaseEntry> MakeDefaultPhases(EMissionRunType InRunType);

	/** The run's pay multiplier: the template's ContractPayMultiplier, or without an asset the run type's default (1.0;
	 *  Mixed 0.85, Gibby's Combo Saver, Data/Milestone5_Mixed.csv). */
	static float GetContractPayMultiplier(const UMissionTemplate* Template, EMissionRunType InRunType);

	/** The contract's name: the template's ContractName, or without an asset the run type's default ("Depot Run 001";
	 *  Mixed "Depot Combo 001"). */
	static FText GetContractName(const UMissionTemplate* Template, EMissionRunType InRunType);

	/** Without a template asset: the default destination name (the same as a new template's). */
	static FText GetDefaultDestinationName();

	/**
	 *  Template, or the class defaults when it is null (no template asset on the game mode). Never null. Use it to read
	 *  any template field with the code defaults as the fallback, e.g. OrDefaults(FindMissionTemplate(RunType))->FuelPrices.
	 */
	static const UMissionTemplate* OrDefaults(const UMissionTemplate* Template);
};
