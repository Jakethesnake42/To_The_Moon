// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Passengers/PassengerTypes.h"
#include "InFlightEventComponent.generated.h"

class AEvaAirlock;
class AHoldDoor;
class APawn;
class APlayerController;
class UAudioComponent;
class USoundBase;

/** Where the rear door blowout (or the pre-flight door pop's pull) is. Stored by value: add new phases at the end. */
UENUM(BlueprintType)
enum class EBlowoutPhase : uint8
{
	/** Nothing this run yet (not rolled, not yet due, or a new mission). */
	None,
	/** The 3 s warning: hiss, SEAL WARNING lamps, the forced seat belt sign, the PA line. */
	Warning,
	/** The 3 s burst: the rear door is open and the people pull runs; the only time people are ejected. */
	Burst,
	/** The burst is over; the steady draft blows until the rear door is shut. */
	After,
	/** The rear door is shut again after a burst. */
	Over,
	/** Rolled, but the checks never passed by T+25 s (logged with the reason). */
	Skipped
};

/** What started the burst. Stored by value: add at the end. */
UENUM(BlueprintType)
enum class EBlowoutSource : uint8
{
	/** The scripted in-flight event (cause Event). */
	Blowout,
	/** The pre-flight door pop: a door left unlatched at launch (cause Consequence, no warning). */
	Pop,
	/** Stage 9: the Express Disembarkation lever with the inner door sealed: the hold-only burst (cause Lever). */
	Lever,
	/** Stage 9: the lever with the inner door open, the faulty interlock: the whole ship (cause Interlock). */
	Interlock
};

/** The blowout, replicated as one struct on the game state. Times are on the server clock (GameState server time). */
USTRUCT(BlueprintType)
struct FBlowoutNetState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	EBlowoutPhase Phase = EBlowoutPhase::None;

	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	EBlowoutSource Source = EBlowoutSource::Blowout;

	/** The inner wheel door was sealed when the burst started (the cabin is safe; only the hold is pulled). */
	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	bool bInnerSealedAtBurst = false;

	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	double WarningStartServerTime = -1.0;

	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	double BurstStartServerTime = -1.0;

	/** This run's lengths (the template's), so every machine draws the same countdown. */
	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	float WarningSeconds = 3.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	float BurstSeconds = 3.0f;

	/** People ejected by this burst (crew and passengers). */
	UPROPERTY(BlueprintReadOnly, Category = "Blowout")
	uint8 EjectedCount = 0;

	/** Up by one on every change (wraps): one-shot cues on clients. */
	UPROPERTY()
	uint8 ChangeCount = 0;
};

/**
 *  Stage 11 (Docs/PassengerExtras_Plan.md section 4): the first scripted in-flight event, the rear door blowout. On the
 *  game state.
 *
 *  Server: rolls the blowout at MissionStart (UMissionTemplate::BlowoutChance; Passenger and Mixed runs only), checks at
 *  In-flight Events T+10 s (rear door shut and latched, hold pressurised, nobody outside, nav mode Flight), retries every
 *  2 s until T+25 s or skips ("[Blowout] skipped: <why>"). Runs the 3 s warning, then the burst: the built door pop (with
 *  its burst draft) and physics-netcode's people pull (UPeoplePullComponent::StartPull). The pre-flight door pop
 *  (ULaunchSequenceComponent) starts the same burst with source Pop and no warning. Hands every ejected person to their
 *  UOutsideStateComponent with the cause tag, applies the ejection and witness moods.
 *  Every machine: the hiss and the PA line on the warning (from the replicated state), the SEAL WARNING lamps
 *  (ASealWarningLamp), the forced seat belt sign and the inner wheel rules (AEvaAirlock) read the replicated state.
 */
UCLASS(ClassGroup = (Passengers), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UInFlightEventComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UInFlightEventComponent();

	/** The game state's component, or null. Any side. */
	static UInFlightEventComponent* Get(const UObject* WorldContextObject);

	// ---- Any side (replicated state) ----

	const FBlowoutNetState& GetBlowoutState() const { return BlowoutState; }

	bool IsWarning() const { return BlowoutState.Phase == EBlowoutPhase::Warning; }

	/** The burst window (people can be ejected; the inner wheel is locked). */
	bool IsBurst() const { return BlowoutState.Phase == EBlowoutPhase::Burst; }

	float GetWarningSecondsLeft() const;
	float GetBurstSecondsLeft() const;

	/** The SEAL WARNING lamps blink through the 3 s warning only (Docs/Art/Brief_Stage11_Blowout.md section 2: 1 Hz,
	 *  on-phase first, off = the Ink meshes; dark again once the burst starts). Returns true while they blink; bOutOn is
	 *  the phase now (from the server clock, so every lamp on every machine blinks together). */
	static bool GetSealWarningBlink(const UObject* WorldContextObject, bool& bOutOn);

	/** GetSealWarningBlink and lit right now. */
	static bool IsSealWarningLit(const UObject* WorldContextObject);

	/** The seat belt sign is forced on (the warning and the burst), whatever the cockpit switch says. */
	static bool IsSeatBeltSignForced(const UObject* WorldContextObject);

	/** The burst is running (the inner wheel cannot be turned). */
	static bool IsBurstRunning(const UObject* WorldContextObject);

	/** "Blowout: warning 1.8 s | inner door OPEN | outside: Vandersnoot (Event, ring 31 s)" while anything is going on;
	 *  empty otherwise (debug HUD). */
	static FString BuildDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	// ---- Server ----

	/** Server (ULaunchSequenceComponent): the pre-flight door pop just banged the rear door open in flight: the same burst
	 *  and pull as the blowout, cause Consequence, no warning. False if a burst is already running. */
	bool ServerStartPopPull(const TCHAR* Why);

	/** Server (AEvaAirlock::ServerLeverCycle, stage 9): the lever's burst now, no warning: the rear door pops open (the
	 *  built pop's bang, jolt and burst draft) and the people pull runs, the hold only when bInnerSealed (source Lever),
	 *  else the whole ship (source Interlock). False if a warning or a burst is already running. */
	bool ServerStartLeverBurst(bool bInnerSealed, const TCHAR* Why);

	/** A lever or interlock burst (stage 9's witness mood and money rules). */
	static bool IsJettisonSource(EBlowoutSource Source) { return Source == EBlowoutSource::Lever || Source == EBlowoutSource::Interlock; }

	/** Server: Pawn went out of the rear door (the people pull's OnPersonEjected, or a debug eject). Hands them to their
	 *  outside state with Cause, applies the moods. bFromPull: the pull's ejection (a late one, after the burst, still
	 *  belongs to that burst: counted, no second witness round). */
	void ServerHandleEjected(APawn* Pawn, EOutsideCause Cause, const TCHAR* Why, bool bFromPull = false);

	/** Server, Switch-on S1 (Docs/SwitchOn_Plan.md 4.1): the Cruise time limit fired (UShipNavComponent's backstop, a crew
	 *  that crawled): this run's blowout window closes, so a due blowout is skipped ("[Blowout] skipped: <Why>") and cannot
	 *  fire in In-flight Events or later. A warning or burst already running is left to play out.
	 *  Returns true if a due blowout was cancelled. Call it from the backstop with the game state's component, or through
	 *  the static below. */
	bool ServerCloseBlowoutWindow(const TCHAR* Why);

	/** Server: ServerCloseBlowoutWindow on WorldContextObject's world's component, if any. */
	static bool ServerCloseBlowoutWindowFor(const UObject* WorldContextObject, const TCHAR* Why);

	/** Event* / PaxEject / CrewEject / RingTimer / OutsideStatus debug commands (server). Reply lines in OutLines. */
	void RunDebugCommand(APlayerController* By, const FString& Command, const FString& Args, TArray<FString>& OutLines);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_BlowoutState();

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	/** Server, Switch-on S1: UShipNavComponent::OnCruiseTimeLimit: the blowout window closes (ServerCloseBlowoutWindow). */
	UFUNCTION()
	void HandleCruiseTimeLimit();

	/** Server: bind HandleCruiseTimeLimit to the nav once it exists (BeginPlay, then every mission start). */
	void ServerBindNav();

	/** The warning hiss at the rear door (every machine). Default /Game/Audio/SFX/SFX_SealHiss, else SFX_LeakHiss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blowout|Sound")
	TObjectPtr<USoundBase> HissSound;

	/** The PA chime before the warning line. Default SFX_PAChime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blowout|Sound")
	TObjectPtr<USoundBase> PAChime;

	/** The blowout's burst at the rear door (the event only; the pre-flight pop keeps the door's own bang). Default
	 *  SFX_BlowoutPop, else SFX_HoldDoorBang. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blowout|Sound")
	TObjectPtr<USoundBase> BurstPopSound;

	/** The air leaving, a 2D ship-wide bed at the burst (low-passed and quiet in the cabin when the inner door was sealed).
	 *  Default SFX_BlowoutRush (none until imported). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blowout|Sound")
	TObjectPtr<USoundBase> BurstRushSound;

	/** Stage 9: the Express Disembarkation's rubbery "fwoomp" at the rear door (a door working as designed; no clang), at
	 *  the burst of every lever and interlock cycle. Inner door sealed: also heard 2D in the cabin, low-passed. Default
	 *  SFX_ExpressFwoomp, else SFX_HoldDoorBang. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blowout|Sound")
	TObjectPtr<USoundBase> ExpressFwoompSound;

	/** The steady draft at the rear door, looped after the burst until the door is shut. Default SFX_DraftWind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blowout|Sound")
	TObjectPtr<USoundBase> DraftWindSound;

private:

	bool HasServerAuthority() const;
	double GetServerNow() const;
	void CommitState(const TCHAR* Why);

	/** Every machine: the warning's hiss and PA line, once per warning (not for a late joiner after it). */
	void PlayCues();

	/** Server: the T+10 s check and its retries. */
	void ServerTryStartWarning();
	bool ServerCheckConditions(FString& OutWhy) const;
	void ServerStartWarning(const TCHAR* Why);
	void ServerStartBurst(EBlowoutSource Source, const TCHAR* Why);
	void ServerEndBurst();
	void ServerWatchAfter();
	void ServerApplyWitnesses();
	void ServerTearWheels();
	void ServerBindPull();
	bool ServerStartPull(EBlowoutSource Source, bool bInnerSealed);
	void ServerClearTimers();

	UPROPERTY(ReplicatedUsing = OnRep_BlowoutState)
	FBlowoutNetState BlowoutState;

	// ---- Server only ----

	/** This run's passenger tuning (the template's, at MissionStart). */
	FPassengerRunTuning CachedTuning;

	/** The roll at MissionStart: a blowout is due this run. */
	bool bBlowoutDue = false;

	/** EventBlowoutRoll: -1 = roll, 0 = never, 1 = always (kept across missions until changed). */
	int8 RollOverride = -1;

	EMissionRunType CurrentRunType = EMissionRunType::Cargo;
	double InFlightEventsStartServerTime = -1.0;

	/** Who went out in the current burst window (the witnesses are everyone else aboard). */
	TArray<TWeakObjectPtr<APawn>> EjectedThisBurst;

	/** Server: the last burst's witness round has run (at the burst's end), and the people pull's serial for that burst
	 *  (-1 without the pull). A late pull ejection from the same burst counts toward it with no second round. */
	bool bBurstWitnessesDone = false;
	int32 WitnessedPullSerial = -1;

	FTimerHandle TryTimerHandle;
	FTimerHandle WarningTimerHandle;
	FTimerHandle BurstTimerHandle;
	FTimerHandle AfterTimerHandle;
	FTimerHandle WitnessTimerHandle;

	bool bDirectorBound = false;

	/** Server: the nav HandleCruiseTimeLimit is bound to. */
	TWeakObjectPtr<class UShipNavComponent> BoundNav;
	bool bPullBound = false;

	// ---- Every machine ----

	/** Server: In-flight Events is running (set on entering it, cleared on leaving it and at MissionStart). */
	bool bInFlightEventsOpen = false;

	/** The warning start the cues last played for (seeded at BeginPlay: a late joiner does not replay an old warning). */
	double CuedWarningStartServerTime = -1.0;

	/** The burst start the burst cues last played for (seeded the same way). */
	double CuedBurstStartServerTime = -1.0;

	/** The steady draft's loop while the phase is After (restarted if the sound is not a looping one). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> DraftWindAudio;

	FTimerHandle DraftWindTimerHandle;
	void RefreshDraftWind();
};
