// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Passengers/PassengerTypes.h"
#include "ShoreLeaveComponent.generated.h"

class APassengerAttractionPoint;
class APassengerCharacter;
class APlayerController;
class USoundBase;

/** Which shore leave PA line the last PA counter step played (every machine announces it). */
UENUM()
enum class EShoreLeavePA : uint8
{
	None,
	/** "Welcome to Gibby's Orbital Depot. You have ninety minutes of shore leave." */
	Welcome,
	/** "All Gopher Spacelines passengers, please return to your shuttle. Now. Please." (with the horn) */
	Recall,
	/** "All aboard!" */
	AllAboard,
	/** Stage 14b: "Freight signed, folks aboard. Refuel and go!" (the Turnaround's signature came after the round-up) */
	FreightSigned
};

/** The shore leave, replicated as one struct on the game state (every machine draws the post, the repeater and the HUD
 *  line from it; the horn and the PA play from the counters). */
USTRUCT(BlueprintType)
struct FShoreLeaveNetState
{
	GENERATED_BODY()

	/** Shore leave is running this mission (from the start of the Shore Leave phase to departure). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bActive = false;

	/** Free time has started (the first passenger stepped onto the berth). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bFreeTimeStarted = false;

	/** Server world time free time ends (the post's clock counts down to it). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	double FreeTimeEndServerTime = 0.0;

	/** The run's free time (s): the post's clock shows it, still, until free time starts. */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	float FreeTimeSeconds = 0.0f;

	/** The recall horn has sounded (by itself at the end of free time, or early from the post). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bHornSounded = false;

	/** The horn was sounded before free time ran out (the post's button or the debug command). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bEarlyRecall = false;

	/** Everyone was aboard after the horn ("All aboard!"; the director moved on to Refuel). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bAllAboard = false;

	/** Passengers on this shore leave (not left at the gate) and how many have their capsule centre in the ship. */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	uint8 PassengerCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	uint8 AboardCount = 0;

	/** Bumped each time the horn sounds (0 = reset by MissionStart, silent). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	uint8 HornCount = 0;

	/** Bumped for each PA line; LastPA says which (0 = reset by MissionStart, silent). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	uint8 PACount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	EShoreLeavePA LastPA = EShoreLeavePA::None;

	// ---- Stage 14b, the Turnaround (Docs/MixedRuns_Plan.md rule 4): shore leave inside Cargo Unload owns its soft clock ----

	/** Shore leave runs inside the Turnaround on its own clock (false: the Shore Leave phase timer is the clock). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bOwnClock = false;

	/** Server world time the own clock runs out. */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	double ClockEndServerTime = 0.0;

	/** The own clock's length (s, solo multiplier included). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	float ClockSeconds = 0.0f;

	/** The own clock ran out (fee charged once, Late back hit). */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bClockExpired = false;

	/** The own clock stopped ("All aboard!"): it shows ClockStoppedSecondsLeft, frozen. */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bClockStopped = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	float ClockStoppedSecondsLeft = 0.0f;

	/** The Turnaround had nobody to send ashore: the shore half is done from the start. */
	UPROPERTY(BlueprintReadOnly, Category = "Shore Leave")
	bool bSkipped = false;
};

/**
 *  Stage 13, shore leave and the round-up (Docs/PassengerExtras_Plan.md section 3). On the game state, next to the
 *  passenger manifest.
 *
 *  Server: starts when the Shore Leave phase starts (never after a refused berth: that run jumps to Payout); sends the
 *  unbelted passengers out to the lounge one at a time; starts free time when the first one steps outside the ship;
 *  ticks the attraction mood; sounds the recall horn when free time ends (or early, from the post); rolls each
 *  passenger ashore's round-up behaviour at the horn (with the 4-passenger guarantee and the debug overrides); counts
 *  who is aboard; when everyone is aboard after the horn, "All aboard!" and the director moves on to Refuel; the Late
 *  back mood hit when the Shore Leave timer runs out; at departure (Payout), the Gopher Recovery Tug fetches anyone
 *  still ashore (fee, fare refunded, Furious). The passengers' own walking, waiting and knocking is APassengerCharacter's.
 *  Clients: the replicated FShoreLeaveNetState (post, repeater, HUD) and the horn and PA lines from its counters.
 */
UCLASS(ClassGroup = (Passengers), meta = (BlueprintSpawnableComponent))
class UShoreLeaveComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UShoreLeaveComponent();

	/** The game state's shore leave component, or null. Any side. */
	static UShoreLeaveComponent* Get(const UObject* WorldContextObject);

	const FShoreLeaveNetState& GetShoreState() const { return ShoreState; }

	/** Any side. */
	bool IsActive() const { return ShoreState.bActive; }
	bool HasHornSounded() const { return ShoreState.bHornSounded; }

	/** Any side: free time is running (started, horn not sounded yet). */
	bool IsFreeTimeRunning() const { return ShoreState.bActive && ShoreState.bFreeTimeStarted && !ShoreState.bHornSounded; }

	/** Any side: seconds of free time left (0 when over or not started). */
	float GetFreeTimeLeftSeconds() const;

	/** Any side, stage 14b: seconds left on shore leave's own clock in the Turnaround (negative = over; frozen once
	 *  stopped; 0 without an own clock). */
	float GetShoreClockSecondsLeft() const;

	/** Any side, stage 14b: the Turnaround's shore half is done ("All aboard!" after the horn, or nobody to send). */
	bool IsShoreHalfDone() const { return ShoreState.bAllAboard || ShoreState.bSkipped; }

	/**
	 *  Server, stage 14b (rule 5): in the Turnaround, moves the run on to Refuel (next tick) once both halves are done:
	 *  the delivery receipt is frozen (signed) and the shore half is done. Called by the signature (bBySignature: the
	 *  Gibby "Freight signed" PA when it completes the pair) and by shore leave's own "All aboard!".
	 */
	void TryFinishTurnaround(bool bBySignature);

	/** Server: sounds the recall horn now (By null = by itself or debug). False (with OutMessage) if it cannot. */
	bool SoundHorn(APlayerController* By, const TCHAR* Why, FString& OutMessage);

	/** Server: an attraction for a passenger on free time (weighted by type, free capacity first; never StaffOnly), not
	 *  Exclude. Null if the level has none. */
	APassengerAttractionPoint* PickAttraction(const APassengerCharacter* For, const APassengerAttractionPoint* Exclude) const;

	/** Server: the nearest point of one of Types to Location (free capacity first; null if none). */
	APassengerAttractionPoint* FindNearestPoint(const TArray<EPassengerAttractionType>& Types, const FVector& Location, const APassengerCharacter* For) const;

	/** Server: passengers at (or heading to) Point, not counting Except. */
	int32 CountUsing(const APassengerAttractionPoint* Point, const APassengerCharacter* Except) const;

	/**
	 *  Any side: the first shut door between From and To on the walk cabin -> inner door -> hold -> rear door -> berth
	 *  (either way). The inner door is shut when sealed; the rear door while it is more than RearDoorShutAlpha closed.
	 *  OutWaitSpot is in front of it on From's side; bOutGoingOut is true when walking out of the ship. False = open way.
	 */
	static bool FindShutDoorOnRoute(const UObject* WorldContextObject, const FVector& From, const FVector& To, FVector& OutWaitSpot, bool& bOutGoingOut);

	/** Any side: the inner door's and the rear door's doorway centres (false without an airlock in the level). */
	static bool GetDoorwayCentres(const UObject* WorldContextObject, FVector& OutInner, FVector& OutRear);

	/** Any side, replicated state only: "Mr. Chet Vandersnoot" for the first passenger ashore (empty if none). The
	 *  launch key's not-ready reason. */
	static FString GetFirstPassengerAshoreName(const UObject* WorldContextObject);

	/** Any side, debug HUD line ("Shore: free 0:41 | ashore 3 (Ploom telescope, Fitch bench asleep) | aboard 1/4");
	 *  empty when no shore leave is running. */
	static FString BuildShoreLine(const UObject* WorldContextObject);

	/** Server: ShoreFree, ShoreHorn, ShoreStatus, Behaviour <Id> <Back|Engrossed|Stubborn|Asleep|Lost>, Ashore <Id|All>,
	 *  ToShip <Id|All>; stage 14b TurnaroundStatus, ShoreClockExpire (the caller keeps that one to the host). */
	void RunDebugCommand(const FString& Command, const FString& Args, TArray<FString>& OutLines);

	/** Player-facing names. */
	static FString GetRoundUpName(EPassengerRoundUp Behaviour);

	/** Actors tagged this are horn speakers (the lounge's SM_Lounge_HornSpeaker props): the horn plays at each one's
	 *  HornSpeaker socket (else its location). */
	static const FName HornSpeakerTag;
	static FString GetShoreStateName(EPassengerShoreState State);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The recall horn (every machine): from each shore leave post's horn bell and each actor tagged
	 *  ShoreLeaveHornSpeaker (the lounge's two horn speakers), all at once; 2D if there are none. Empty:
	 *  /Game/Audio/SFX/SFX_ShoreHorn, else SFX_TugHonk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave")
	TObjectPtr<USoundBase> HornSound;

	/** The PA chime before each shore leave line. Empty: /Game/Audio/SFX/SFX_PAChime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave")
	TObjectPtr<USoundBase> PAChime;

	/** Server tick rate (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave", meta = (ClampMin = "0.05", Units = "Seconds"))
	float TickIntervalSeconds = 0.25f;

private:

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	UFUNCTION()
	void HandleTimerExpired(EMissionPhase Phase);

	UFUNCTION()
	void OnRep_ShoreState();

	bool HasServerAuthority() const;
	void MarkChanged();
	void ResetShoreLeave(const TCHAR* Why);
	void StartShoreLeave();
	void ServerTick();
	void StartFreeTime(const TCHAR* Why);
	void SendOutNext(double Now);
	void RollRoundUps();
	void ApplyRoundUp(APassengerCharacter* Passenger, EPassengerRoundUp Behaviour);
	EPassengerRoundUp RollOne(bool bAllowAsleep, bool bFetchOnly) const;
	void CheckAllAboard();
	void FetchAshoreByTug();

	/** Server: everyone still ashore takes the Late back mood hit (a run-out shore timer or own clock). */
	void ApplyLateBack(const TCHAR* Why);

	/** Server, stage 14b: the own clock ran out (fee once, Late back). */
	void HandleShoreClockExpired();

	/** Server, stage 14b: stops the own clock with no fee (all aboard, departure). */
	void StopShoreClock(const TCHAR* Why);
	void PlayPA(EShoreLeavePA Line);

	/** Every machine: the horn and PA lines for counter steps this machine has not played yet. */
	void PlayCues();

	/** Server: this shore leave's passengers (not left behind, not removed). */
	void GetShorePassengers(TArray<APassengerCharacter*>& OutPassengers) const;

	const FPassengerRunTuning& GetTuning() const;

	UPROPERTY(ReplicatedUsing = OnRep_ShoreState)
	FShoreLeaveNetState ShoreState;

	// ---- Server ----
	FTimerHandle TickTimerHandle;
	double NextSendTime = 0.0;
	double LastTickTime = -1.0;
	bool bEnded = false;
	/** The director is in Shore Leave or the Turnaround (set on every phase change): the tug only fetches on a departure
	 *  from it. */
	bool bInShoreLeavePhase = false;

	/** Stage 14b: the own clock's timer, its fee, and a queued move on to Refuel. */
	FTimerHandle ShoreClockHandle;
	int32 ShoreClockLateFee = 0;
	bool bTurnaroundFinishQueued = false;
	UPROPERTY()
	FPassengerRunTuning CachedTuning;

	/** PaxBehaviour overrides for the next roll, by passenger id. */
	TMap<FName, EPassengerRoundUp> ForcedRolls;

	// ---- Every machine: the last counter steps this machine played (seeded at BeginPlay) ----
	uint8 ShownHornCount = 0;
	uint8 ShownPACount = 0;
};
