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
	/** V2. */
	BlackedOut,
	/** V2. */
	Dead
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

	/** The server's world time of the sample (AGameStateBase::GetServerWorldTimeSeconds). */
	UPROPERTY()
	double ServerTime = 0.0;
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
};
