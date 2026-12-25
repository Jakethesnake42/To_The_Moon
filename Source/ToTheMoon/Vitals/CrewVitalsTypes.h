// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CrewVitalsTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogVitals, Log, All);

/** Stage 17 (Docs/Vitals_Plan.md): a crew member's vitals state, to everyone. Stored by value: add new values at the END.
 *  V1 sets only Fine and Low. */
UENUM(BlueprintType)
enum class EVitalState : uint8
{
	Fine,
	/** Any vital under 30, or suited in bad air with drains on and the tank under 25 % (empty included). */
	Low,
	/** V2: Air or Warmth hit 0 in flight; limp, the blackout clock runs (BlackoutSeconds, stopped while a rescue is in
	 *  progress, at most BlackoutPauseCapSeconds stopped). */
	BlackedOut,
	/** V2: the clock ran out or Health hit 0. Only MissionStart brings them back. */
	Dead
};

/** Stage 17 V2: what killed a crew member. Stored by value: add new values at the END. */
UENUM(BlueprintType)
enum class ECrewDeathCause : uint8
{
	None,
	Air,
	Cold,
	Health,
	Debug
};

/** Stage 17 V2: the sub-phases after a wake (Fine or Low by the V1 rule meanwhile). Add new values at the END. */
UENUM(BlueprintType)
enum class ECrewWakePhase : uint8
{
	None,
	/** 2 s: still no input, the body gets up (TTMCrewBody Waking). */
	Waking,
	/** 3 s: control back at WoozySpeedMultiplier, no jump. */
	Woozy
};

/** Where a crew member breathes (Docs/Vitals_Plan.md "Rooms and air"). Add new values at the end. */
enum class ETTMAirSpace : uint8
{
	OffShip,
	Outside,
	Hold,
	Fore
};

/** How that air is. Worst first is Space > Vented > Drafted > Holed > Good. Add new values at the end. */
enum class ETTMAirCondition : uint8
{
	Good,
	Holed,
	Drafted,
	Vented,
	Space
};

/** One reading of a crew member's air (TTMShipAir::Read). Any side, from replicated state only. */
struct FTTMAirReading
{
	ETTMAirSpace Space = ETTMAirSpace::OffShip;
	ETTMAirCondition Condition = ETTMAirCondition::Good;
	/** Holed: how many leaking zones open into this air space. */
	int32 Holes = 0;
	/** Outside on the stage 11 float ring and bubble hood (unsuited, blown out). */
	bool bFloatRing = false;

	bool IsBad() const { return Condition != ETTMAirCondition::Good; }

	/** Packed for the owner-only replication (space 2 bits, condition 3 bits, ring 1 bit, holes up to 3 in 2 bits). */
	uint8 Pack() const;
	static FTTMAirReading Unpack(uint8 Packed);
};

/**
 *  Every vitals number (Docs/Vitals_Plan.md "Drain and refill rates"), PLACEHOLDER defaults; economy-designer may move
 *  them to Data/ later. Rates per second on a 0-100 scale (the suit tank in percent).
 */
USTRUCT(BlueprintType)
struct FCrewVitalsTuning
{
	GENERATED_BODY()

	/** Good air refills Air and Warmth at these rates (to full in 5 s and 10 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Refill")
	float GoodAirRefillPerSecond = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Refill")
	float GoodWarmthRefillPerSecond = 10.0f;

	/** The suit air tank, used only in bad air: 4 min from full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Suit", meta = (ClampMin = "1", Units = "Seconds"))
	float SuitTankSeconds = 240.0f;

	/** Suited in bad air with the tank empty: Air to 0 in 10 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Suit")
	float SuitEmptyAirDrainPerSecond = 10.0f;

	/** Unsuited outside on the float ring and bubble hood: Air in 30 s, Warmth in 45 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Unsuited")
	float RingAirDrainPerSecond = 3.333f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Unsuited")
	float RingWarmthDrainPerSecond = 2.222f;

	/** Unsuited outside without the ring: Air in 10 s, Warmth in 30 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Unsuited")
	float OutsideAirDrainPerSecond = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Unsuited")
	float OutsideWarmthDrainPerSecond = 3.333f;

	/** Unsuited in a vented or drafted hold, or a drafted fore: Air in 60 s, Warmth in 90 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Unsuited")
	float DraftAirDrainPerSecond = 1.667f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Unsuited")
	float DraftWarmthDrainPerSecond = 1.111f;

	/** Unsuited in a holed room: Air in 3 min per hole (holes add up); no Warmth drain. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Unsuited")
	float HoleAirDrainPerSecond = 0.556f;

	/** Health comes back at this rate after HealthRegenDelaySeconds without a hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Health")
	float HealthRegenPerSecond = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Health", meta = (Units = "Seconds"))
	float HealthRegenDelaySeconds = 10.0f;

	/** EVitalState::Low under these (a vital, and the tank while it is in use). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|State")
	float LowVitalBelow = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|State")
	float LowTankBelowPercent = 25.0f;

	// ---- V2 (Docs/Vitals_Plan.md "V2 numbers") ----

	/** The blackout clock (s) and the most it can stand stopped in one blackout while a rescue is in progress (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout", meta = (ClampMin = "1", Units = "Seconds"))
	float BlackoutSeconds = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout", meta = (ClampMin = "0", Units = "Seconds"))
	float BlackoutPauseCapSeconds = 30.0f;

	/** Blacked out, Air and Warmth both at least this: wake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout")
	float WakeThreshold = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout", meta = (ClampMin = "0", Units = "Seconds"))
	float WakeStandSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout", meta = (ClampMin = "0", Units = "Seconds"))
	float WoozySeconds = 3.0f;

	/** Walk, jets and puffs while woozy (TTMCrewBody::SetWoozyFactor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout", meta = (ClampMin = "0.05", ClampMax = "1"))
	float WoozySpeedMultiplier = 0.5f;

	/** While waking and woozy Air and Warmth never drop under this (no second blackout at once). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout")
	float WakeFloor = 1.0f;

	/** The tug pickup and the drain gate turning off lift a blacked-out person's Air and Warmth to this (a wake). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout")
	float TugWakeFloor = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Blackout")
	float GateWakeFloor = 25.0f;

	/** The spare air canister: hold Use this long within this reach on a blacked-out crewmate; Air and Warmth to at
	 *  least CanisterFloor, a suit tank +CanisterSuitTankAdd. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Canister", meta = (ClampMin = "0.1", Units = "Seconds"))
	float CanisterHoldSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Canister", meta = (ClampMin = "50", Units = "Centimeters"))
	float CanisterReachCm = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Canister")
	float CanisterFloor = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Canister")
	float CanisterSuitTankAdd = 50.0f;

	/** Lifting a crew body (RMB): the carrier's capsule within this of the body's capsule, measured flat (across the
	 *  floor, gap between the two capsules), and the server's lag slack on top. The "RMB: carry" prompt uses the same
	 *  test. [Claude, 25 Dec 2026] */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Carry", meta = (ClampMin = "20", Units = "Centimeters"))
	float CrewLiftReachCm = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Carry", meta = (ClampMin = "0", Units = "Centimeters"))
	float CrewLiftServerSlackCm = 50.0f;

	/** The dead owner's camera: this far up and back from the body, following with this lag (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Deceased cam", meta = (Units = "Centimeters"))
	float DeceasedCamUpCm = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Deceased cam", meta = (Units = "Centimeters"))
	float DeceasedCamBackCm = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Deceased cam", meta = (ClampMin = "0.01", Units = "Seconds"))
	float DeceasedCamLagSeconds = 0.5f;

	// ---- V3: spectating, the all-dead end, the Lone Crew Policy (Docs/Vitals_Plan.md "V3 numbers", PLACEHOLDER) ----

	/** The deceased cam's time before the dead player becomes a spectator. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "0", Units = "Seconds"))
	float SpectateDelaySeconds = 2.0f;

	/** The last death to the all-dead end (the CREW LOST card then shows this long before the results). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "0", Units = "Seconds"))
	float CrewLostDelaySeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "0", Units = "Seconds"))
	float CrewLostCardSeconds = 3.0f;

	/** SHOULDER view: this far behind and above the watched crewmate's eyes (a spring arm: never through walls). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (Units = "Centimeters"))
	float ShoulderBackCm = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (Units = "Centimeters"))
	float ShoulderUpCm = 60.0f;

	/** The heckle ping: marker time, one per this per dead player, the trace length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "0.1", Units = "Seconds"))
	float HeckleMarkerSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "0", Units = "Seconds"))
	float HeckleCooldownSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "100", Units = "Centimeters"))
	float HeckleTraceCm = 2000.0f;

	/** The watch list re-targets a spectator whose view went away at this interval. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "0.05", Units = "Seconds"))
	float WatchRecheckSeconds = 0.25f;

	/** Gibby's Lone Crew Policy (solo): back up at these values, woozy for LoneCrewWoozySeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate")
	bool bLoneCrewPolicy = true;

	/** [Jake, 25 Dec 2026] A solo crew member's lives per mission: every death but the last is a Lone Crew Policy use
	 *  (500 each), the last is the all-dead end. 3: two uses, the third death is TOTAL LOSS. 1: no policy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "1", ClampMax = "9"))
	int32 LoneCrewLives = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "1", ClampMax = "100"))
	float LoneCrewAir = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "1", ClampMax = "100"))
	float LoneCrewWarmth = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "1", ClampMax = "100"))
	float LoneCrewHealth = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Spectate", meta = (ClampMin = "0", Units = "Seconds"))
	float LoneCrewWoozySeconds = 3.0f;

	/** The tank's drain rate (percent per second). */
	float GetSuitTankDrainPerSecond() const { return 100.0f / FMath::Max(SuitTankSeconds, 1.0f); }
};

/** The owner's copy of their vitals (owner-only replication): a sample, its rates and the server time it was taken, so
 *  the owner's HUD counts down smoothly between samples. */
USTRUCT()
struct FCrewVitalsOwnerNet
{
	GENERATED_BODY()

	/** 0-100 in 0.5 steps (x2). */
	UPROPERTY()
	uint8 Air2 = 200;

	UPROPERTY()
	uint8 Warmth2 = 200;

	UPROPERTY()
	uint8 Health2 = 200;

	UPROPERTY()
	uint8 Tank2 = 200;

	/** Per second, in hundredths (-333 = -3.33/s). */
	UPROPERTY()
	int16 AirRate100 = 0;

	UPROPERTY()
	int16 WarmthRate100 = 0;

	UPROPERTY()
	int16 HealthRate100 = 0;

	UPROPERTY()
	int16 TankRate100 = 0;

	/** FTTMAirReading::Pack of the air this sample was taken in. */
	UPROPERTY()
	uint8 AirPacked = 0;

	/** Drains are gated off now (no mission, a docked or parked ship, VitalsGod): bit 0. Suited: bit 1. */
	UPROPERTY()
	uint8 Flags = 0;

	/** Solo with Gibby's Lone Crew Policy on, in a running mission: the lives left this mission (this one included); 0 hides
	 *  the row's LIVES section. */
	UPROPERTY()
	uint8 LoneCrewLives = 0;

	/** The policy's lives per mission (the row's pips), with LoneCrewLives. */
	UPROPERTY()
	uint8 LoneCrewLivesMax = 0;

	/** The server's world time of the sample (AGameStateBase::GetServerWorldTimeSeconds). */
	UPROPERTY()
	double ServerTime = 0.0;
};

/** Stage 17 V2: the public part of a crew member's vitals, to everyone: no vital values (those stay owner-only). For the
 *  owner's dark screen, the "Zib is blacked out (0:09)" label and the pilot line. Sent on every change and once a second
 *  while blacked out. */
USTRUCT()
struct FCrewVitalsPublicNet
{
	GENERATED_BODY()

	/** Blacked out: the clock's seconds left at ServerTime, in 0.1 s steps. */
	UPROPERTY()
	uint16 BlackoutLeft10 = 0;

	/** Blacked out: a rescue is in progress and the clock is stopped. */
	UPROPERTY()
	bool bClockStopped = false;

	UPROPERTY()
	ECrewWakePhase Phase = ECrewWakePhase::None;

	UPROPERTY()
	ECrewDeathCause DeathCause = ECrewDeathCause::None;

	/** The server time the current state or phase began (the dark screen's fades). */
	UPROPERTY()
	double StateStartServerTime = 0.0;

	/** The server time of this sample. */
	UPROPERTY()
	double ServerTime = 0.0;
};

/** Stage 17 V2: one crew death (server only, UCrewVitalsRecords) for V3's dead list and V4's bill. */
struct FCrewDeathRecord
{
	/** The player's unique net id (FUniqueNetIdRepl::ToString), empty for a bot or a test pawn. */
	FString NetId;
	FString Name;
	ECrewDeathCause Cause = ECrewDeathCause::None;
	/** Seconds since MissionStart. */
	double MissionSeconds = 0.0;
	/** Where they died (ETTMAirSpace). */
	ETTMAirSpace Where = ETTMAirSpace::OffShip;
	/** The air that did it: the reading at the blackout (or at death, for a death from Fine or Low). */
	FTTMAirReading Air;
	/** The body is back in the ship (the hold or the fore), updated while it lies there; false for a body that left. */
	bool bRecovered = false;
	/** V3.6: not a death in the world: they left while blacked out ("left mid-nap"). A leave for the all-dead rule. */
	bool bLeftWhileDown = false;
	/** V3.8: Gibby's Lone Crew Policy brought them back (not on the dead list). */
	bool bLoneCrewPolicy = false;
	/** Up again by a debug Revive, or back in their body (not on the dead list; the record stays for the results). */
	bool bRevived = false;

	/** On the dead list: dead this mission and not brought back. */
	bool IsStillDead() const { return !bLoneCrewPolicy && !bRevived; }
};

/** What the HUD, the prompt and the debug read: a crew member's vitals now (the server's live values, or the owner's
 *  extrapolated copy). */
struct FCrewVitalsView
{
	float Air = 100.0f;
	float Warmth = 100.0f;
	float Health = 100.0f;
	float SuitTank = 100.0f;
	float AirRate = 0.0f;
	float WarmthRate = 0.0f;
	float HealthRate = 0.0f;
	float TankRate = 0.0f;
	FTTMAirReading Reading;
	bool bSuited = false;
	bool bGated = false;
	/** Solo under the Lone Crew Policy: lives left (this one included) of LoneCrewLivesMax; 0 when not solo. */
	int32 LoneCrewLives = 0;
	int32 LoneCrewLivesMax = 0;
};
