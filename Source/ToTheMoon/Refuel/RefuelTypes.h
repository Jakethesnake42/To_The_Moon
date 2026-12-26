// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "RefuelTypes.generated.h"

class APlayerState;

/** Log category for the depot refuel (pump, nozzle, surges, departure, fuel bill). */
DECLARE_LOG_CATEGORY_EXTERN(LogRefuel, Log, All);

/** The pump surge cycle (Docs/RefuelPayout_Plan.md, Decision 4). Replicated for the lamps, sound and HUD. */
UENUM(BlueprintType)
enum class ERefuelSurgeState : uint8
{
	/** No surge coming (or fuel not flowing). */
	None,
	/** The 1.2 s warning: cough, rattle, amber lamps, HUD "SURGE!". */
	Warning,
	/** The surge moment just happened (braced or popped); lamps settle back after a moment. */
	Surge
};

/**
 *  Refuel tuning (Docs/RefuelPayout_Plan.md, Decisions 3-5). Numbers: Docs/Economy.md (Data/Milestone3_Economy.csv),
 *  surge timings and hold times are the plan's placeholders. On UMissionTemplate (RefuelTuning); without a template
 *  asset these defaults are used. The pump slot (120 s, late fee 100) is the Refuel phase entry, not here.
 */
USTRUCT(BlueprintType)
struct FRefuelTuning
{
	GENERATED_BODY()

	/** Ship tank size, abstract litres. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel", meta = (ClampMin = "1"))
	float TankLitres = 2000.0f;

	/** Tank level the ship arrives with at the depot (the same every run in milestone 3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent"))
	float ArrivalFuelPercent = 25.0f;

	/** Flow while anyone holds the pump handle (L/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel", meta = (ClampMin = "0"))
	float FullFlowLitresPerSecond = 40.0f;

	/** Flow with the handle clipped on and nobody holding it (L/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel", meta = (ClampMin = "0"))
	float ClippedFlowLitresPerSecond = 20.0f;

	/** Server flow step (s); about 10 Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel", meta = (ClampMin = "0.02", Units = "Seconds"))
	float FlowTickSeconds = 0.1f;

	/** First surge no sooner than this after the flow starts (s). PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Surge", meta = (ClampMin = "0", Units = "Seconds"))
	float FirstSurgeDelaySeconds = 6.0f;

	/** Then a surge every Min..Max seconds of flow (random on the server). PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Surge", meta = (ClampMin = "0.5", Units = "Seconds"))
	float SurgeIntervalMinSeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Surge", meta = (ClampMin = "0.5", Units = "Seconds"))
	float SurgeIntervalMaxSeconds = 16.0f;

	/** Warning before the surge lands (s): time to shout and brace. PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Surge", meta = (ClampMin = "0", Units = "Seconds"))
	float SurgeWarningSeconds = 1.2f;

	/** An unbraced surge sprays this long at the port; spill = flow rate x this. PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Surge", meta = (ClampMin = "0", Units = "Seconds"))
	float PopOutSpraySeconds = 2.0f;

	/** The surge moment shows (lamps, HUD "Braced" / "POPPED") this long before settling back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Surge", meta = (ClampMin = "0", Units = "Seconds"))
	float SurgeShowSeconds = 0.8f;

	/** Depart hold on the launch key when ready (tank full, hose out, crew aboard). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Departure", meta = (ClampMin = "0", Units = "Seconds"))
	float DepartReadyHoldSeconds = 1.0f;

	/** Depart hold when not ready (with the buzzer and the first reason in the prompt). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Departure", meta = (ClampMin = "0", Units = "Seconds"))
	float DepartNotReadyHoldSeconds = 3.0f;

	/** Camera jolt on every screen when the ship drives off with the depot hose (1 = a full launch jolt; stage 3 rip: 3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refuel|Departure", meta = (ClampMin = "0"))
	float DroveOffCameraJolt = 3.0f;
};

/**
 *  What the depot bills on leaving Refuel (Docs/RefuelPayout_Plan.md, Decision 5). Numbers: Docs/Economy.md
 *  (Data/Milestone3_Economy.csv). Every line goes on the ledger in the Fuel category. The depot crew shuttle reuses
 *  the launch sequence's GroundCrewShuttleFee (Crew category).
 */
USTRUCT(BlueprintType)
struct FFuelPrices
{
	GENERATED_BODY()

	/** "Fuel: 1,500 L at Gibby's Orbital Depot" = litres pumped x this. Full fill from 25% = 600. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	float DepotFuelPricePerLitre = 0.4f;

	/** Per pop-out: spill line = spilled litres x the depot price + this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	int32 SpillCleaningFee = 60;

	/** "Emergency top-up on the way home" = shortfall litres x this (2.5x the depot price). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	float EmergencyFuelPricePerLitre = 1.0f;

	/** Added once to the emergency top-up line whenever the shortfall is above 0 ("... + tanker call-out"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	int32 EmergencyCallOutFee = 250;

	/** "Drove off with the depot's fuel hose (depot bill)": a depot nozzle still seated at departure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	int32 DroveOffWithHoseFee = 400;

	/** Should (stage 5f): "Hose left out (depot tidy-up)", the depot nozzle not back in its holster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	int32 HoseLeftOutFee = 150;
};

/**
 *  The whole refuel, replicated as one struct on the game state (URefuelComponent). Drives the HUD line, the pump and
 *  port lamps and readouts on every machine, and the run summary's fuel figures (stage 6).
 */
USTRUCT(BlueprintType)
struct FRefuelState
{
	GENERATED_BODY()

	/** Refuel is open: entered Refuel and the exterior is Depot. Flow, surges and the pump slot run. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	bool bOpen = false;

	/** Closed once per mission on leaving Refuel by any route (or skipping it); the fuel lines are on the ledger. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	bool bClosed = false;

	/** How the refuel ended ("departed by Pat", "MissionNext to Payout", "skipped Refuel", ...). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	FString ClosedHow;

	/** Tank size and current level (litres). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float TankCapacityLitres = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float TankLitres = 0.0f;

	/** Level at the start of the refuel (litres), for "Arrived 25%". */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float ArrivalLitres = 0.0f;

	/** Litres that went into the tank (billed at the depot price). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float PumpedLitres = 0.0f;

	/** Current flow into the tank (L/s); 0 when nothing flows. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float FlowLitresPerSecond = 0.0f;

	/** The pump is on (handle held or clipped). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	bool bPumpOn = false;

	/** Someone holds the pump handle (full flow). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	bool bHandleHeld = false;

	/** The handle clip is on (half flow when nobody holds the handle). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	bool bClipped = false;

	/** The depot nozzle seated in the ship's fuel port, or null. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	TObjectPtr<AActor> SeatedNozzle = nullptr;

	/** The depot nozzle is locked in the pump's holster. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	bool bNozzleHolstered = true;

	/** The close ripped a seated depot nozzle out (drove off with the hose): the rip sound plays on every machine. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	bool bDroveOffWithHose = false;

	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	ERefuelSurgeState SurgeState = ERefuelSurgeState::None;

	/** Server world time the current surge state began (warning start, or the surge moment). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	double SurgeStateServerTime = 0.0;

	/** Players bracing the seated nozzle right now. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	TArray<TObjectPtr<APlayerState>> Bracers;

	/** Fuel sprayed out on pop-outs (litres). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float SpilledLitres = 0.0f;

	/** Surges this refuel, how many were braced, how many popped the nozzle out. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	int32 Surges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	int32 SurgesBraced = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	int32 PopOuts = 0;

	/** R3: surges nobody braced this refuel (held by the Long-Reach clamp or popped), and how many the clamp held. A rise
	 *  in ClampHolds is the port lamp's two green winks and the clack on every machine (live only). */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	int32 UnbracedSurges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	int32 ClampHolds = 0;

	/** The template's depart hold times, copied at the open so clients show the same prompt and bar as the server. */
	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float DepartReadyHoldSeconds = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Refuel")
	float DepartNotReadyHoldSeconds = 3.0f;

	/** Tank level as 0..100. */
	float GetTankPercent() const { return TankCapacityLitres > 0.0f ? FMath::Clamp(TankLitres / TankCapacityLitres * 100.0f, 0.0f, 100.0f) : 0.0f; }

	float GetArrivalPercent() const { return TankCapacityLitres > 0.0f ? FMath::Clamp(ArrivalLitres / TankCapacityLitres * 100.0f, 0.0f, 100.0f) : 0.0f; }

	bool IsTankFull() const { return TankCapacityLitres > 0.0f && TankLitres >= TankCapacityLitres - KINDA_SMALL_NUMBER; }
};
