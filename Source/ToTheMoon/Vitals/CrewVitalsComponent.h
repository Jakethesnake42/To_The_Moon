// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Vitals/CrewVitalsTypes.h"
#include "CrewVitalsComponent.generated.h"

class APawn;
class APlayerController;

/**
 *  Stage 17 V1 (Docs/Vitals_Plan.md "V1: vitals, air and the HUD row"): a crew member's Air, Warmth, Health and suit air
 *  tank. On AToTheMoonCharacter (crew only, never passengers).
 *
 *  Server: owns every value; ticks at 10 Hz. It reads the air space (TTMShipAir::Read) and the suit, works out the
 *  rates (Docs/Vitals_Plan.md "Drain and refill rates": the worst that applies wins, holes add up), and applies them.
 *  Drains only while a mission runs (not None, Payout, Complete) and the nav mode is Flight or Docking; refills always
 *  run. The tank fills when the suit goes on and is used only in bad air. MissionStart puts everyone back to full and
 *  Fine; late joiners start full. V1 has no blackout and no death: a vital at 0 stays at 0 and logs it.
 *  Replicated: OwnerNet (owner only): the values, their rates and the server time of the sample, sent when a rate or the
 *  air changes and at least once a second, so the owner's HUD counts down smoothly. State (everyone). OutsideTankStep
 *  (everyone, Should): an outside crew member's tank time in 10 s steps, for the pilot's CREW OUTSIDE line.
 *  Nothing in the movement or its prediction changes.
 */
UCLASS(ClassGroup = (Vitals), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UCrewVitalsComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCrewVitalsComponent();

	static UCrewVitalsComponent* Get(const AActor* Actor);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Every number (PLACEHOLDER defaults, Docs/Vitals_Plan.md). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals")
	FCrewVitalsTuning Tuning;

	// ---- Any side ----

	/** Everyone: Fine / Low (V1). */
	EVitalState GetVitalState() const { return State; }

	/** The server's live values, or on the owning client the replicated sample counted forward to now. False on another
	 *  player's machine (the values are owner-only). */
	bool GetView(FCrewVitalsView& OutView) const;

	/** Everyone: an outside crew member's suit tank time left (s, in 10 s steps); false when not outside and suited. */
	bool GetOutsideTankSeconds(float& OutSeconds) const;

	/** The suit tank's percent for the locker (server, or the owner). False without a view. */
	static bool GetSuitTankPercent(const AActor* Character, float& OutPercent);

	/** The vitals row above the wrist strip (Docs/Vitals_Plan.md "The HUD: the vitals row"), the owner's own pawn:
	 *  "AIR 2:41  |  hold vented  |  COLD 55  |  HURT 80". False when hidden (unsuited, everything full, good air).
	 *  bOutRed: low (blinking at 2 Hz) or at 0 (solid); bOutDim: suited and nothing draining. */
	static bool BuildVitalsRow(const APawn* Pawn, bool bSeatedPilot, FString& OutLine, bool& bOutRed, bool& bOutDim);

	/** "Vitals: Air 64 (-3.3/s, outside, ring) | Warmth 90 | Health 100 | tank 41% | Fine" (debug). */
	FString DescribeForDebug() const;

	// ---- Server ----

	/** A hard hit (stages 18-20 call this; nothing in stage 17 hurts). */
	void ServerApplyHit(float Amount, FName Cause);

	/** Debug: one vital (Air, Warmth, Health or Tank) to Value (0-100). False for an unknown name. */
	bool ServerSetVital(FName Vital, float Value);

	/** The suit locker: the air tank full. */
	void ServerFillSuitTank(const TCHAR* Why);

	/** Everyone full and Fine, the tank full (MissionStart; also the debug). */
	void ServerResetToFull(const TCHAR* Why);

	/** Debug VitalsGod: no drain for anyone on this server, in this world only (a new PIE session or map starts with it
	 *  off). */
	static bool IsGodMode(const UObject* WorldContextObject);
	static void SetGodMode(const UObject* WorldContextObject, bool bOn);

	/** Server: drains are allowed now (a running mission, nav mode Flight or Docking, not VitalsGod). */
	static bool AreDrainsOn(const UObject* WorldContextObject);

	/** Headless tests (ttm.VitalsTest; no effect in Shipping): drains on with no running flight. */
	static bool& TestForceDrains();

	/** Headless tests: read this air instead of the world's (null: the world again), and step the server by DeltaSeconds
	 *  now (the test turns the component's own tick off). */
	void TestSetAirOverride(const FTTMAirReading* Reading);
	void TestStep(float DeltaSeconds) { ServerStep(DeltaSeconds); }

	/** Server, the debug commands (Vitals, VitalsSet, SuitAir, VitalsGod): the reply lines. */
	static void RunDebugCommand(APlayerController* PC, const FString& Command, const FString& Args, TArray<FString>& OutLines);

protected:

	UPROPERTY(Replicated)
	EVitalState State = EVitalState::Fine;

	UPROPERTY(Replicated)
	FCrewVitalsOwnerNet OwnerNet;

	/** Outside and suited: the tank's time left / 10 s (rounded down); 255 = not outside. */
	UPROPERTY(Replicated)
	uint8 OutsideTankStep = 255;

private:

	void ServerStep(float DeltaSeconds);
	void ComputeRates(const FTTMAirReading& Reading, bool bSuited, bool bDrainsOn, float& OutAir, float& OutWarmth, float& OutTank) const;
	void SendOwnerSample(bool bForce);
	void TryBindMission();
	static bool TTMEvaAccessSuited(const AActor* Actor);

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	// Server values
	float Air = 100.0f;
	float Warmth = 100.0f;
	float Health = 100.0f;
	float SuitTank = 100.0f;
	float AirRate = 0.0f;
	float WarmthRate = 0.0f;
	float HealthRate = 0.0f;
	float TankRate = 0.0f;
	FTTMAirReading LastReading;
	bool bLastSuited = false;
	bool bLastGated = false;
	double SecondsSinceHit = 1000.0;
	double LastSampleSentAt = -1000.0;
	/** Bit per vital (Air, Warmth, Health, Tank) logged at 0 already. */
	uint8 ZeroLogged = 0;
	bool bMissionBound = false;
	bool bTestAirOverride = false;
	FTTMAirReading TestAirOverride;
};
