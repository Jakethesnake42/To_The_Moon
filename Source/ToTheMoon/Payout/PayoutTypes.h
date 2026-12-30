// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Mission/MissionTypes.h"
#include "Arrival/ArrivalTypes.h"
#include "Passengers/PassengerTypes.h"
#include "PayoutTypes.generated.h"

class UCargoCrateType;

/** Log category for the payout, the run summary and the results screen. */
DECLARE_LOG_CATEGORY_EXTERN(LogPayout, Log, All);

/** Gibby's stamp (Docs/RefuelPayout_Plan.md, Decision 11). None = no summary built yet. */
UENUM(BlueprintType)
enum class ECrewRating : uint8
{
	None,
	/** Teal. Ratio at least RatingExemplaryRatio and no crate lost, forfeited or undelivered. */
	Exemplary,
	/** Orange. Ratio at least RatingAdequateRatio. */
	Adequate,
	/** Red. Anything below, and always when the net is negative. */
	SeeMe		UMETA(DisplayName = "See Me")
};

/**
 *  Payout tuning (Docs/RefuelPayout_Plan.md, Decisions 8 and 11). Numbers: Docs/Economy.md
 *  (Data/Milestone3_Economy.csv). On UMissionTemplate (PayoutTuning); without a template asset these defaults are used.
 *  Contract pay per crate = UCargoCrateType::DeliveryPay x the template's ContractPayMultiplier x the FDeliveryFees
 *  damaged / late cuts.
 */
USTRUCT(BlueprintType)
struct FPayoutTuning
{
	GENERATED_BODY()

	/** EXEMPLARY at net / best possible net >= this (and nothing lost, forfeited or undelivered). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout", meta = (ClampMin = "0"))
	float RatingExemplaryRatio = 0.85f;

	/** ADEQUATE at net / best possible net >= this; SEE ME below it or whenever the net is negative. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout", meta = (ClampMin = "0"))
	float RatingAdequateRatio = 0.25f;

	/** Should (stage 6d): "By the book: all checks signed, launched on time" (Docs/Economy.md, the decision). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout", meta = (ClampMin = "0"))
	int32 ByTheBookBonus = 150;

	/** F4c (Data/Milestone4F_Damage.csv Field.HazardPay): "Asteroid zone hazard pay" on every run whose Cruise leg had an
	 *  asteroid field. Pay, not a bonus: it counts in the best possible net. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Asteroid field", meta = (ClampMin = "0"))
	int32 AsteroidHazardPay = 100;

	/** Switch-on S1 (Data/Milestone4F_Damage.csv Field.HazardPayLight): the same line for a leg whose field was the light
	 *  one (a company's first field runs, UAsteroidFieldComponent's field kind Light). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Asteroid field", meta = (ClampMin = "0"))
	int32 AsteroidHazardPayLight = 40;

	/** F4c (Flight.LateArrivalFee, brought forward from F7): once a mission, when the Cruise leg runs more than the grace
	 *  below past the AUTO schedule (whose leg time already includes the field's 90 s). Only on legs with a field. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Asteroid field", meta = (ClampMin = "0"))
	int32 LateArrivalFee = 150;

	/** Flight.LateArrivalGraceSeconds: slack behind the AUTO schedule before the fee. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Asteroid field", meta = (ClampMin = "0", Units = "Seconds"))
	float LateArrivalGraceSeconds = 20.0f;

	/** Extra slack per damaging rock hit this leg (a hit knocks AUTO off its rail and costs it a little time): AUTO through
	 *  a field is never late. PLACEHOLDER (gameplay-coder; check against physics-netcode's knock-back). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Asteroid field", meta = (ClampMin = "0", Units = "Seconds"))
	float LateArrivalGracePerHitSeconds = 5.0f;

	/** Stage 17 V4 (Data/Milestone5_Vitals.csv CrewDeathFee): "Crew replacement and paperwork: <Name>", once per death
	 *  record (left mid-nap and the last leaver too), category AirlockRecovery ("Accidents and recovery"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Crew", meta = (ClampMin = "0"))
	int32 CrewDeathFee = 250;

	/** Vitals BodyNotRecoveredFee: "Body not recovered: <Name>" when the body is neither aboard nor tug-collected at the
	 *  first build (left mid-nap and the last leaver always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Crew", meta = (ClampMin = "0"))
	int32 BodyNotRecoveredFee = 150;

	/** Vitals LoneCrewPolicyFee: "Gibby's Lone Crew Policy: <Name>", replaces the two lines above for that death. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Payout|Crew", meta = (ClampMin = "0"))
	int32 LoneCrewPolicyFee = 500;
};

/** One crate on the statement: outcome, condition, timing and what it paid. */
USTRUCT(BlueprintType)
struct FRunCrateLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FName ManifestId;

	/** "C-01 Small". */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString Label;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TObjectPtr<UCargoCrateType> CrateType = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EDeliveryOutcome Outcome = EDeliveryOutcome::Pending;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	ECargoCondition Condition = ECargoCondition::Intact;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 DentCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bLate = false;

	/** DeliveryPay x ContractPayMultiplier, before the cuts. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 BasePay = 0;

	/** Damaged and late cuts multiplied (1 = full pay, 0 = not delivered). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float PayMultiplier = 0.0f;

	/** What this crate paid (rounded per crate). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Pay = 0;
};

/** One money line on the statement: a fee copied from the ledger, or a bonus. Amount is always positive. */
USTRUCT(BlueprintType)
struct FRunMoneyLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EMissionFeeCategory Category = EMissionFeeCategory::Other;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EMissionPhase Phase = EMissionPhase::None;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FText Reason;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Amount = 0;
};

/** A subtotal per statement group, in screen order. */
USTRUCT(BlueprintType)
struct FRunCategoryTotal
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EMissionFeeCategory Category = EMissionFeeCategory::Other;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Total = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 LineCount = 0;
};

/** One passenger on the statement (passenger and mixed runs, Docs/PassengerRuns_Plan.md stage 7). */
USTRUCT(BlueprintType)
struct FRunPassengerLine
{
	GENERATED_BODY()

	/** "P-01 Mrs. Dorothy Ploom". */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString Label;

	/** Aboard at lift-off: the fare is paid. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bFlew = false;

	/** Left at the gate (rebooked; the fee is on the ledger). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bLeftBehind = false;

	/** Stage 13: still ashore at departure, fetched by the Gopher Recovery Tug (fee on the ledger, fare refunded, Furious). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bFetchedByTug = false;

	/** Stage 11: blown out of the rear door and towed back by the Gopher Recovery Tug (fee on the ledger, fare refunded,
	 *  Furious). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bTowedFromSpace = false;

	/** Falls this mission (thrown from a seat, knocked down). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Tumbles = 0;

	/** Fare x the template's ContractPayMultiplier (what flying would pay at Fine). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 BaseFare = 0;

	/** Stage 12: mood (0-100) and band at the end of the run, and the band's fare multiplier. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Mood = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EPassengerMoodBand MoodBand = EPassengerMoodBand::Fine;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float MoodMultiplier = 1.0f;

	/** Paid: BaseFare x MoodMultiplier if they flew (and were not fetched or towed by the tug), else 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Fare = 0;

	/** Stage 8: their ticket was punched in flight (no money either way). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bVerified = false;

	/** Stage 9: a caught stowaway who bought a walk-up ticket (BaseFare is the walk-up fare). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bWalkUp = false;

	/** Stage 9: put out by the Express Disembarkation lever or the interlock (fare refunded; the penalty is on the ledger). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bJettisoned = false;

	/** Stage 14c: travelled with a crate, and what the receipt said about it (the results note). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EPassengerFreightNote FreightNote = EPassengerFreightNote::None;

	/** Stage 14d: the freight is an oversize item, by name ("tuba case"); empty = a crate. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString FreightItemName;
};

/** Stage 8: one stowaway on the results, listed apart from the passengers (no fare; the fine is on the ledger). */
USTRUCT(BlueprintType)
struct FRunStowawayLine
{
	GENERATED_BODY()

	/** "S-01 Mr. Nobody". */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString Label;

	/** Where it hid. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EStowawaySpot Spot = EStowawaySpot::None;

	/** How the run ended for it (Seated or Caught: caught; Hidden, Bolting or Tired: missed). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EStowawayState State = EStowawayState::None;

	/** Found by depot security at the clamp: Fine is on the ledger (Passengers). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bFined = false;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Fine = 0;

	/** Stage 9: the walk-up ticket offer (None, Thinking, Refused; Bought ones are on the passenger list instead). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EStowawayOffer Offer = EStowawayOffer::None;

	/** Stage 9: put out by the lever or the interlock, and the bounty it paid (Bonuses). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bJettisoned = false;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Bounty = 0;
};

/**
 *  Everything the results screen shows, replicated as one struct on the game state (UPayoutComponent), and the
 *  milestone 4 hook (OnRunCompleted). Computed from the frozen receipt, the checklist results, the closed refuel and
 *  the fee ledger (Docs/RefuelPayout_Plan.md, Decision 10).
 */
USTRUCT(BlueprintType)
struct FRunSummary
{
	GENERATED_BODY()

	/** Built on entering Payout (after the refuel closed and the receipt froze); cleared by MissionStart. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bBuilt = false;

	/** Final at Complete: nothing changes it any more. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bFinal = false;

	/** Goes up by one every time the server builds the summary (UI refreshes on a change). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 BuildSerial = 0;

	// ---- Header ----

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	EMissionRunType RunType = EMissionRunType::Cargo;

	/** "Depot Run 001" (template ContractName). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FText ContractName;

	/** Stage 14b: the contract pay multiplier this run paid (0.85 on a Mixed run, Gibby's Combo Saver; 1 otherwise). The
	 *  results header shows it on Mixed runs. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float ContractPayMultiplier = 1.0f;

	/** "Gibby's Orbital Depot". */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FText DestinationName;

	/** Mission start to the summary build (s). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float RunTimeSeconds = 0.0f;

	/** Crew names when the summary was built (a player who drops later stays on it). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FString> CrewNames;

	/** The listen-server host's name, for "Waiting for Pat to start the next run". */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString HostName;

	// ---- Lines ----

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FRunCrateLine> Crates;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FRunMoneyLine> Bonuses;

	/** Every fee ledger line with its category, in ledger order. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FRunMoneyLine> Fees;

	/** Fee subtotals in screen order (Late fees, Cargo losses, Checklist consequences, Crew, Fuel, Other). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FRunCategoryTotal> CategoryTotals;

	// ---- Money ----

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 GrossPay = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 BonusTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 FeeTotal = 0;

	/** GrossPay + BonusTotal - FeeTotal. Negative = NET LOSS. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 NetProfit = 0;

	/** Every manifest crate delivered intact and on time, minus a full fill from the arrival level at the depot price. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 BestPossibleNet = 0;

	/** F4c: "Asteroid zone hazard pay" (part of GrossPay and of the best possible pay); 0 on a run without a field. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 HazardPay = 0;

	/** Pillbox P2: rocks the Rock-Buster busted this run, and how many of them were saves (the field's run totals at the
	 *  build; the results line "Rocks busted: 7 (2 saves)" and the company record). No money (P3). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 RocksBusted = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 RocksSaved = 0;

	/** The two halves of BestPossibleNet: full contract pay, and the full-fill fuel bill (for PayoutStatus). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 BestPossiblePay = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 BestPossibleFuelBill = 0;

	/** Crates delivered, and crates lost, forfeited or undelivered (any of those rules out EXEMPLARY). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 CratesDelivered = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 CratesLost = 0;

	/** Passengers (passenger and mixed runs): one line each; fares are part of GrossPay. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FRunPassengerLine> Passengers;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 PassengerFares = 0;

	/** Left at the gate, and bags lost (gate or overboard): either rules out EXEMPLARY. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 PassengersLeftBehind = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 LuggageLost = 0;

	/** Stage 8: the run's stowaways (caught or missed), apart from the passengers. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FRunStowawayLine> Stowaways;

	/** NetProfit / BestPossibleNet (0 when the best is not positive). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float RatingRatio = 0.0f;

	// ---- Pre-flight ----

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 ChecksSkipped = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 ChecksFaked = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 ConsequencesFired = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 FixedInFlight = 0;

	/** The checklist's own results line, as the HUD shows it after Launch. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString ChecklistLine;

	// ---- Fuel ----

	/** The refuel closed this mission (the fuel lines are on the ledger). False = no refuel figures (a run without
	 *  Refuel, or the refuel never closed); arrival and departure then read the template's arrival level. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bRefuelClosed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float ArrivalFuelPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float DepartureFuelPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float LitresPumped = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	float LitresSpilled = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 Surges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 SurgesBraced = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 PopOuts = 0;

	// ---- Ship (Docs/ShipFlightDamage_Plan.md F3) ----

	/** The hull reached 0 before docking: the Gopher Recovery Tug towed the ship in (one tow line on the bill, the TOWED
	 *  stamp, never EXEMPLARY). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bTowed = false;

	/** F7D.5b: AUTO's third miss closed the berth (and the ship was not TOWED): no contract pay, fares refunded,
	 *  everything aboard returned to sender, the BERTH REFUSED stamp, SEE ME. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bBerthRefused = false;

	/** Stage 17 V3.8: every crew member died (the all-dead end): the TOTAL LOSS stamp, the berth-refusal pay rules until
	 *  V4, always SEE ME. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	bool bCrewLost = false;

	/** Stage 17 V3.5: the CREW row ("Crew: 2 of 3 reported for duty") and one line per death, from UCrewVitalsRecords at
	 *  the first build and kept after (the same text however often the summary is rebuilt). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString CrewLine;

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FString> CrewDeathLines;

	/** F7: who docked her and how ("Docked by Zib: 0.3 m/s, 0.2 m off. Textbook."); "" without the docking station. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FString DockingLine;

	/** Stage 11: who went outside this run and how it ended, one gag line each ("Vandersnoot went for a float (blowout):
	 *  hauled back in by the crew. +$125 rescue bonus."); empty when nobody did. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	TArray<FString> OutsideLines;

	/** F7: AUTO's go-arounds in the docking. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 DockingGoArounds = 0;

	/** Hull integrity (0-100 %) when the repair bill froze (the docking clamps). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 HullPercentAtDocking = 100;

	/** The "Ship repairs" lines' total (zone repairs, depot fire crew, or the tow). */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	int32 ShipRepairTotal = 0;

	// ---- Stamp ----

	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	ECrewRating Rating = ECrewRating::None;

	/** Gibby's line for the stamp, picked on the server so every machine shows the same one. */
	UPROPERTY(BlueprintReadOnly, Category = "Payout")
	FText GibbyLine;
};
