// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Damage/ShipDamageTypes.h"
#include "DockingTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogDocking, Log, All);

/**
 *  F7 docking from the docking station, gameplay's types (Docs/ShipFlightDamage_Plan.md "F7 spec" F7D.1-F7D.12 and "F7
 *  build split and interface"). The back-in itself (phases, controller, input, contact, AUTO's flying) is physics-netcode's
 *  on UShipNavComponent (Flight/ShipDockingTypes.h); this file has the station's display state and gameplay's numbers.
 */

/** What the docking station's lamps say (derived on every machine from the nav's dock phase and controller plus
 *  UDockingControlComponent's own state). Add new values at the end. */
UENUM(BlueprintType)
enum class EDockControl : uint8
{
	/** No docking under way (or the approach / turnaround still running): the lamps read STAND BY. */
	StandBy,
	/** The back-in began and nobody has had control yet: the ship holds, the hand-off countdown runs (15 s, then AUTO). */
	WaitingForOperator,
	/** The operator flies it (YOU HAVE CONTROL). */
	Manual,
	/** The operator stepped away: the ship holds (closing 0, drift damped), the countdown runs (15 s, then AUTO). */
	Holding,
	/** AUTO flies the rolled outcome (AUTO HAS CONTROL). */
	Auto,
	/** TOWED: the tug docks it, never a miss or a bump (TUG HAS CONTROL). */
	Tug,
	/** AUTO's third miss: held 35 m off, BERTH CLOSED, the run ends early (F7D.5b). */
	Refused,
	/** Latched (clean, or a hard dock that latched): the clunk and the depot follow. */
	Latched
};

/** The docking station's numbers (Data/Milestone4F_Damage.csv Docking.* rows; F7D.3-F7D.5b). On the mission template. */
USTRUCT(BlueprintType)
struct FDockStationTuning
{
	GENERATED_BODY()

	// ---- Hand-off and fallbacks (F7D.5) ----

	/** After the turnaround, nobody at the station for this long = AUTO (s). Also the operator-left hold. PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Hand-off", meta = (ClampMin = "0", Units = "Seconds"))
	float HandOffSeconds = 15.0f;

	/** No clean contact this long after the hand-off to a person = AUTO (s). PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Hand-off", meta = (ClampMin = "10", Units = "Seconds"))
	float ManualTimeoutSeconds = 90.0f;

	// ---- AUTO's odds (F7D.5a; Docking.Auto* rows) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoMissChance = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoBumpChance = 0.40f;

	/** Miss and bump are each capped here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoChanceCap = 0.50f;

	/** Per thruster pod Dented / Broken: added to miss and to bump. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float PodDentedAdd = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float PodBrokenAdd = 0.10f;

	/** Engine bay Holed (the junction box not reseated): added to bump. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float EngineBayHoledBumpAdd = 0.15f;

	/** Antenna Dented / Broken: added to miss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float AntennaDentedMissAdd = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float AntennaBrokenMissAdd = 0.15f;

	/** Share of AUTO hard docks that are Heavy; on a damaged ship (a pod Broken or the engine bay Holed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoHeavyShare = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoHeavyShareDamaged = 0.75f;

	/** A hard dock hits the engine bay this often, else a pod (a Broken pod takes every pod hit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", ClampMax = "1"))
	float HardDockEngineBayShare = 0.6f;

	/** AUTO's misses in one docking that close the berth (F7D.5b). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "1"))
	int32 AutoMaxStrikes = 3;

	/** Added per AUTO go-around to the time behind the AUTO schedule at the latch (the late check runs again). The same
	 *  number as the go-around's flying time (FShipDockingFlightTuning::GoAroundSeconds, physics-netcode's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|AUTO", meta = (ClampMin = "0", Units = "Seconds"))
	float GoAroundSeconds = 20.0f;

	// ---- Berth refused (F7D.5b) ----

	/** From BERTH CLOSED to Payout (s). PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Refused", meta = (ClampMin = "0", Units = "Seconds"))
	float RefusalSeconds = 6.0f;

	// ---- The station's dials, beeper and monitor (F7D.3; ON CENTRE, TOO FAST and the lever's clicks are the nav's
	// FShipDockingFlightTuning) ----

	/** Dial full scales: RANGE 0-40 m, CLOSING 0-3 m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Station", meta = (ClampMin = "1"))
	float RangeDialMaxM = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Station", meta = (ClampMin = "0.5"))
	float ClosingDialMaxMs = 3.0f;

	/** The parking beeper: silent beyond BeeperStartM, then beeps from BeeperSlowHz to BeeperFastHz at 0 m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Station", meta = (ClampMin = "1"))
	float BeeperStartM = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Station", meta = (ClampMin = "0.1"))
	float BeeperSlowHz = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Station", meta = (ClampMin = "0.1"))
	float BeeperFastHz = 8.0f;

	/** The monitor and the station's sounds run on machines whose player is this close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Station", meta = (ClampMin = "100", Units = "Centimeters"))
	float MonitorRangeCm = 450.0f;

	/** Red lamps (TOO FAST, BERTH CLOSED) blink this often (Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking|Station", meta = (ClampMin = "0.1"))
	float BlinkHz = 2.0f;
};

namespace TTMDocking
{
	/** "STAND BY", "YOU HAVE CONTROL", "AUTO HAS CONTROL", ... */
	TOTHEMOON_API const TCHAR* ControlWord(EDockControl Control);
}
