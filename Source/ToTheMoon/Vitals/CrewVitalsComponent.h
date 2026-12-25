// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Vitals/CrewVitalsTypes.h"
#include "Physics/CrewBodyBridge.h"
#include "CrewVitalsComponent.generated.h"

class APawn;
class APlayerController;

/** Stage 17 V5: one section of the vitals row and its glyph (Docs/Art/Brief_Stage17V5_Vitals.md section 3). */
enum class ECrewVitalsRowIcon : uint8
{
	None,
	Air,
	Cold,
	Hurt
};

struct FCrewVitalsRowSection
{
	FString Text;
	ECrewVitalsRowIcon Icon = ECrewVitalsRowIcon::None;
	/** [Claude, 25 Dec 2026] LIVES: PipsTotal pips after the text, the first PipsFilled filled (0 total: none). */
	int32 PipsFilled = 0;
	int32 PipsTotal = 0;
	/** Low or at 0 (red; blinking or solid): the row draws a Hazard Red triangle in front (never colour alone). */
	bool bAlarm = false;
};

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
 *
 *  Stage 17 V2 (Docs/Vitals_Plan.md "V2: blackout, revive, death"), server: Air or Warmth at 0 with drains on blacks
 *  them out (the V2.2 side effects through each system's own server path, then TTMCrewBody::SetLimp). The blackout clock
 *  (BlackoutSeconds) runs except while a rescue is in progress (cranked, towed, on the ring, carried), capped at
 *  BlackoutPauseCapSeconds stopped; Air and Warmth both at WakeThreshold wake them (Waking 2 s, Woozy 3 s); the clock at
 *  0, or Health at 0 from any state, kills. The tug pickup and the drain gate turning off lift a blacked-out person to
 *  the wake floor; a full air canister gives CanisterFloor. Dead: nothing steps, the body stays limp until MissionStart
 *  (OnMissionStarting, before the built set-downs) brings everyone back. PublicNet (everyone) carries the clock and the
 *  phase, never a vital value.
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

	/** Everyone: Fine, Low, BlackedOut, Dead. */
	EVitalState GetVitalState() const { return State; }

	/** Everyone: blacked out or dead. */
	bool IsDown() const { return State == EVitalState::BlackedOut || State == EVitalState::Dead; }
	static bool IsDown(const AActor* Character);

	/** Everyone (V2): the public struct. */
	const FCrewVitalsPublicNet& GetPublicNet() const { return PublicNet; }

	/** Everyone: blacked out, the clock's seconds left now (counted forward from the sample unless stopped). */
	bool GetBlackoutSecondsLeft(float& OutSeconds, bool& bOutStopped) const;

	/** Everyone: the wake phase now (Waking, Woozy) or None. */
	ECrewWakePhase GetWakePhase() const { return PublicNet.Phase; }

	/** Everyone: the player's name, kept on the body after the controller goes (BodyUnpossess, a leave). */
	FString GetCrewName() const;

	/** Everyone: the name for any crew pawn in lines and logs: its vitals' GetCrewName (kept on an unpossessed body), else
	 *  the player state's name, else the actor name. Use it wherever a crew pawn is named. */
	static FString GetCrewNameFor(const AActor* CrewActor);

	/** Everyone: "Zib is blacked out (0:09)", "Zib (deceased)"; empty when not down. */
	FString BuildDownLabel() const;

	/** Everyone: the pilot line's tag: ", BLACKED OUT 0:09", ", DECEASED"; empty when not down. */
	FString BuildPilotTag() const;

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

	/** V5: the same row by section (joined with "  |  " it is OutLine above), each with its glyph and alarm flag. */
	static bool BuildVitalsRowSections(const APawn* Pawn, bool bSeatedPilot, TArray<FCrewVitalsRowSection>& OutSections, bool& bOutRed, bool& bOutDim);

	/** "Vitals: Air 64 (-3.3/s, outside, ring) | Warmth 90 | Health 100 | tank 41% | Fine" (debug). */
	FString DescribeForDebug() const;

	// ---- Server ----

	/** A hard hit (stages 18-20 call this; nothing in stage 17 hurts). */
	void ServerApplyHit(float Amount, FName Cause);

	/** Debug: one vital (Air, Warmth, Health or Tank) to Value (0-100). False for an unknown name. */
	bool ServerSetVital(FName Vital, float Value);

	/** The suit locker: the air tank full. */
	void ServerFillSuitTank(const TCHAR* Why);

	/** Everyone full and Fine, the tank full (MissionStart; also the debug). V2: also back from a blackout or death
	 *  (limp off, carry and woozy cleared), moved to the crew quarters if bMoveIfDown and they were down. */
	void ServerResetToFull(const TCHAR* Why, bool bMoveIfDown = false);

	/** Server: Character to its own spot in the crew quarters (60 cm apart by crew pawn index). False with no quarters. */
	static bool ServerMoveToCrewQuarters(ACharacter* Character);

	/** V2: black out now (the debug Blackout; also the step's own rule). False when already down. */
	bool ServerBlackOut(ECrewDeathCause Cause, const TCHAR* Why);

	/** V2: die now (the clock ran out, Health 0, debug). False when already dead. */
	bool ServerDie(ECrewDeathCause Cause, const TCHAR* Why);

	/** V2 debug Revive: Air and Warmth 100, Health at least 25, up at once (no woozy). False when not down. */
	bool ServerRevive(const TCHAR* Why);

	/** V3.8, Gibby's Lone Crew Policy (UCrewLossSubsystem, solo, once per mission): the death record flagged, the suit
	 *  off, back up in the crew quarters at LoneCrewAir / Warmth / Health, woozy for LoneCrewWoozySeconds. */
	void ServerApplyLoneCrewPolicy(const TCHAR* Why);

	/** Server, V3: this body's death record on UCrewVitalsRecords, INDEX_NONE when not dead. */
	int32 GetDeathRecordIndex() const { return DeathRecordIndex; }

	/** V2.4: the Gopher Recovery Tug set this person down (UOutsideStateComponent::ServerTugPickup calls it, the immediate
	 *  tug too): a blacked-out person's Air and Warmth to at least TugWakeFloor. */
	void ServerOnTugPickup();

	/** V2: a full air canister from By: Air and Warmth to at least CanisterFloor, a suit tank +CanisterSuitTankAdd. Only
	 *  while blacked out (false otherwise). */
	bool ServerGiveCanister(const APawn* By);

	/** V2, any side: is a rescue holding this blacked-out person's clock (server state: the crank, the arrival reel-in,
	 *  the tow, the life ring, a carry)? Out: a short "what" for the debug. */
	bool IsRescueInProgress(FString* OutWhat = nullptr) const;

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

	/** Server, tests: the blackout clock's exact seconds left and stopped time (the public sample is time-gated). */
	float TestGetBlackoutLeft() const { return BlackoutLeft; }
	float TestGetBlackoutPaused() const { return BlackoutPaused; }

	/** Server, the debug commands (Vitals, VitalsSet, SuitAir, VitalsGod; V2: Blackout, Kill, Revive, Hurt, BodyUnpossess):
	 *  the reply lines. */
	static void RunDebugCommand(APlayerController* PC, const FString& Command, const FString& Args, TArray<FString>& OutLines);

protected:

	UPROPERTY(Replicated)
	EVitalState State = EVitalState::Fine;

	UPROPERTY(Replicated)
	FCrewVitalsOwnerNet OwnerNet;

	/** Outside and suited: the tank's time left / 10 s (rounded down); 255 = not outside. */
	UPROPERTY(Replicated)
	uint8 OutsideTankStep = 255;

	/** V2, everyone: the blackout clock and the wake phase (no vital values). */
	UPROPERTY(Replicated)
	FCrewVitalsPublicNet PublicNet;

	/** V2, everyone: the player's name, kept on the body (the label still reads it after BodyUnpossess or a leave). */
	UPROPERTY(Replicated)
	FString CrewName;

private:

	void ServerStep(float DeltaSeconds);
	void ComputeRates(const FTTMAirReading& Reading, bool bSuited, bool bDrainsOn, float& OutAir, float& OutWarmth, float& OutTank) const;
	void SendOwnerSample(bool bForce);
	void TryBindMission();
	static bool TTMEvaAccessSuited(const AActor* Actor);

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** V2: the director's native OnMissionStarting (before every OnMissionStarted handler, so the limp mode is off
	 *  before the airlock's set-down teleports anyone). */
	void HandleMissionStarting();

	// V2 server pieces
	void ServerKnockoutEffects(const TCHAR* Why);
	void ServerStepDown(float DeltaSeconds, const FTTMAirReading& Reading);
	void ServerStartWake(bool bInstant, const TCHAR* Why);
	void ServerStepWakePhase(float DeltaSeconds);
	void SendPublicSample(bool bForce);
	void CacheIdentity();

	/** V2: OnCrewCarryEnded (this pawn the carrier): a body set down at the rear door plane gets the carrier's hint. */
	void HandleCrewCarryEnded(ACharacter* Carrier, ACharacter* Body, TTMCrewBody::ECarryEnd How);
	FDelegateHandle CrewCarryEndedHandle;
	EVitalState ComputeV1State(const FTTMAirReading& Reading, bool bSuited, bool bDrainsOn) const;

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
	/** Server: the owner's LIVES section (UCrewLossSubsystem::GetLoneCrewLivesLeft; 0 hides it) and the policy's lives. */
	uint8 LastLoneCrewLives = 0;
	uint8 LastLoneCrewLivesMax = 0;
	double SecondsSinceHit = 1000.0;
	double LastSampleSentAt = -1000.0;
	/** Bit per vital (Air, Warmth, Health, Tank) logged at 0 already. */
	uint8 ZeroLogged = 0;
	bool bMissionBound = false;
	bool bTestAirOverride = false;
	FTTMAirReading TestAirOverride;

	// V2 server state
	/** The air at the blackout (the death record's where and why; a death from Fine records the air at death). */
	FTTMAirReading BlackoutReading;
	/** The air reading now (the test override, else the real one). */
	FTTMAirReading ReadAirNow() const;
	float BlackoutLeft = 0.0f;
	float BlackoutPaused = 0.0f;
	bool bClockStopped = false;
	ECrewDeathCause BlackoutCause = ECrewDeathCause::None;
	ECrewWakePhase Phase = ECrewWakePhase::None;
	float PhaseLeft = 0.0f;
	ECrewDeathCause DeathCause = ECrewDeathCause::None;
	FName LastHitCause;
	double StateStartServerTime = 0.0;
	double LastPublicSentAt = -1000.0;
	/** The death record index on UCrewVitalsRecords (recovered flag), INDEX_NONE before a death. */
	int32 DeathRecordIndex = INDEX_NONE;
	bool bMissionStartingBound = false;
	FDelegateHandle MissionStartingHandle;
	/** Cached for the records when the pawn goes (the player state may be gone by EndPlay). */
	FString CachedNetId;
	FString CachedName;
};
