// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "Mission/MissionTypes.h"
#include "OutsideStateComponent.generated.h"

class ACharacter;
class APlayerController;
class USoundBase;

/** Where a person is (Docs/EVA_Plan.md "Adrift (F6c)"). Stored by value: add new states at the end. */
UENUM(BlueprintType)
enum class EOutsideState : uint8
{
	/** Inside the ship (walking, not in an EVA movement mode). */
	Inside,
	/** Outside on a clipped tether: a planned EVA. Never counts for fees or the tug. */
	OutsideTethered,
	/** Outside with no tether clipped (floating, or holding a rail unclipped). */
	Adrift
};

/** What put a person adrift. F6c: Self, Event. Stage 9 / 11 (Docs/PassengerExtras_Plan.md) add Consequence, Lever,
 *  Interlock at the END (stored by value). */
UENUM(BlueprintType)
enum class EOutsideCause : uint8
{
	None,
	/** Unclipped themselves (the D-ring hold, the wall D-ring, a debug unclip, any unclip we were not told the reason for). */
	Self,
	/** Shaken off by a hazard while unclipped (NotifyShakenOff). The only cause that can earn a rescue bonus (stage 11). */
	Event
};

/** The replicated outside state of one person (server-owned). Times are on the server clock (GameState server time). */
USTRUCT(BlueprintType)
struct FOutsideNetState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	EOutsideState State = EOutsideState::Inside;

	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	EOutsideCause Cause = EOutsideCause::None;

	/** Adrift but holding a grab rail ("back on the hull"): the beacon is stopped. */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	bool bOnHull = false;

	/** The spacewalk report was filed for this person this mission (they were adrift at least once). */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	bool bReportFiled = false;

	/** The tug has been called (honked) and will pick them up at TugArriveServerTime. Committed once called. */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	bool bTugCalled = false;

	/** When this adrift spell started (server time), -1 when not adrift. */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	double AdriftStartServerTime = -1.0;

	/** When the timer runs out (server time), -1 when it is not running. F6c: the suit beacon; stage 11: also the float
	 *  ring of an unsuited person. */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	double TimerEndServerTime = -1.0;

	/** When the tug picks them up (server time), -1 when not called. */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	double TugArriveServerTime = -1.0;

	/** Up by one on every change (wraps): one-shots on clients. */
	UPROPERTY()
	uint8 ChangeCount = 0;
};

/**
 *  F6c, server only: who has had the spacewalk report filed this mission, by person key (the player's unique net id,
 *  else their name; an actor without a player state by its name). Lives on the world, so a player who drops and rejoins
 *  (a new PlayerState and a new pawn) is not billed a second report. Cleared at MissionStart by the outside-state
 *  components. Not replicated: each person's own FOutsideNetState::bReportFiled shows it.
 */
UCLASS()
class TOTHEMOON_API UOutsideStateRecords : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static UOutsideStateRecords* Get(const UObject* WorldContextObject);

	/** "id:DESKTOP-1-<guid>" (unique net id), "name:Zib" (no valid id), or "actor:<name>" (no player state). */
	static FString MakePersonKey(const AActor* Person);

	bool HasReport(const FString& Key) const { return ReportFiled.Contains(Key); }
	void AddReport(const FString& Key) { ReportFiled.Add(Key); }

	/** MissionStart. Returns how many were cleared. */
	int32 ResetForMission();

	int32 GetReportCount() const { return ReportFiled.Num(); }

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	TSet<FString> ReportFiled;
};

class UOutsideStateComponent;
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutsideStateChanged, UOutsideStateComponent* /*Component*/, EOutsideState /*OldState*/, EOutsideState /*NewState*/);

/**
 *  F6c: where a person is, for fees, the beacon and the tug (Docs/EVA_Plan.md "Adrift (F6c)", "F6c build split and
 *  interface"). On every crew character now (AToTheMoonCharacter), on passengers in stage 11.
 *
 *  Server: derives the state 10 times a second from the EVA state (physics-netcode's movement mode and tether clip):
 *  inside = Inside; outside and clipped = OutsideTethered; outside and unclipped = Adrift. Runs the suit beacon (stopped
 *  while holding a rail, a fresh count when they let go unclipped), files the spacewalk report (once per mission), calls
 *  the tug (beacon out, too far from the hull, arrival) and does the pickup (crew: back at CrewQuarters, still suited,
 *  tether unclipped so the reel is home, the crew tow fee).
 *  Replicated: FOutsideNetState (late joiners get it with the pawn). OnOutsideStateChanged fires on every machine.
 *  The honk and the notices: a multicast and ClientMessage from the server.
 */
UCLASS(ClassGroup = (EVA), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UOutsideStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UOutsideStateComponent();

	static UOutsideStateComponent* Get(const AActor* Actor);

	// ---- Any side (replicated) ----

	const FOutsideNetState& GetNetState() const { return NetState; }
	EOutsideState GetState() const { return NetState.State; }
	EOutsideCause GetCause() const { return NetState.Cause; }

	/** Outside with no tether clipped. */
	bool IsAdrift() const { return NetState.State == EOutsideState::Adrift; }

	/** Outside at all (tethered or adrift). */
	bool IsOutside() const { return NetState.State != EOutsideState::Inside; }

	/** Adrift and the beacon is counting down (not holding a rail, tug not yet called). */
	bool IsBeaconRunning() const { return IsAdrift() && NetState.TimerEndServerTime > 0.0 && !NetState.bTugCalled; }

	/** Seconds left on the beacon (0 when not running). */
	float GetBeaconSecondsLeft() const;

	/** The tug is on its way, and the seconds until it picks them up. */
	bool IsTugCalled() const { return NetState.bTugCalled; }
	float GetTugSecondsLeft() const;

	/** "Zib" (the player's name, else the actor's). */
	FString GetPersonName() const;

	/** Any side: the beacon in a few characters for the wrist strip, pilot line and lamp: "BEACON 0:41", "TUG 0:08",
	 *  "ON HULL"; empty when not adrift. */
	FString BuildBeaconShortText() const;

	/** Any side: the most urgent adrift crew member's beacon ("0:41", or "TUG" once any tug is called), for the lamp.
	 *  False when nobody is adrift. */
	static bool BuildMostUrgentBeaconText(const UObject* WorldContextObject, FString& OutText);

	/** Fires on every machine when the state changes (server: at once; clients: from the replication). */
	FOnOutsideStateChanged OnOutsideStateChanged;

	// ---- Server: for physics-netcode (the hazards) ----

	/** Server: a hazard pushed this person (the asteroid shake-off, Push in cm/s, world). If they are already unclipped,
	 *  the cause becomes Event; a clipped person just swings on the tether (no state change). Safe to call on any person
	 *  and from any side (clients ignore it). */
	void NotifyShakenOff(const FVector& Push);

	// ---- Server ----

	/** Server: the own-D-ring hold completed (Use on yourself): unclip the tether, adrift with cause Self. */
	void ServerUnclipSelf();

	/** Server: call the tug for this person now (honk and notice); bImmediate: pick them up at once (arrival, debug).
	 *  Only for someone adrift (Why for the log). False if not adrift or already called (an immediate call still picks up). */
	bool ServerCallTug(const TCHAR* Why, bool bImmediate);

	/** Server (debug EvaBeacon): the beacon has this long left (adrift only). */
	bool ServerSetBeaconSecondsLeft(float Seconds);

	/** Server: a new mission: the report flag and any pending tug cleared. */
	void ServerResetForMission();

	/** Server: every adrift crew member's tug at once (the arrival rule: nobody floats outside when the depot appears).
	 *  Returns how many. */
	static int32 ServerTugEveryoneAdrift(const UObject* WorldContextObject, const TCHAR* Why);

	// ---- The own D-ring as a Use target (AToTheMoonCharacter forwards IUseInteractable here) ----

	/** Local and server: User is this pawn's player, outside, clipped, and looking down at their chest. */
	bool CanUnclipSelf(const APlayerController* User, bool bCheckLook) const;
	float GetUnclipHoldSeconds() const;

	/** Debug: "Zib: ADRIFT (Self) beacon 41 s | report filed | 23 m from the hull". */
	FString DescribeForDebug() const;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_NetState(const FOutsideNetState& OldState);

	/** Server: the state from the EVA state, the beacon, the range check, the tug's arrival. */
	void ServerUpdate();

	/** Server: State changed (fees, timers, the delegate). */
	void ServerEnterState(EOutsideState NewState, const TCHAR* Why);

	/** Server: the tug picks them up now. */
	void ServerTugPickup();

	/** Server: the spacewalk report (once per mission). */
	void ServerFileReport();

	/** Server: distance from Where to the hull (the nearest grab rail, else the hatch), cm; -1 if unknown. */
	float GetDistanceFromHull(const FVector& Where) const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Every machine: the tug's honk (2D) and the radio line on the PA subtitle. Reliable: it is rare and carries the notice. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastHonk(const FString& Who, float WaitSeconds);

	void MarkChanged();
	double GetServerNow() const;

	/** The tug's honk (every machine, 2D). Default /Game/Audio/SFX/SFX_TugHonk, else SFX_DeliveryBuzzer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outside|Sound")
	TObjectPtr<USoundBase> TugHonkSound;

private:

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FOutsideNetState NetState;

	/** Server: the cause the next Adrift gets (set by ServerUnclipSelf / NotifyShakenOff before the tether drops). */
	EOutsideCause PendingCause = EOutsideCause::None;

	/** Server: on a rail last update (to restart the beacon when they let go). */
	bool bWasOnHull = false;

	bool bMissionBound = false;
};
