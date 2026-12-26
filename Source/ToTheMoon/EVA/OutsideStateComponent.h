// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "Mission/MissionTypes.h"
#include "OutsideStateComponent.generated.h"

class ACharacter;
class APassengerCharacter;
class APlayerController;
class ARecoveryTugVisual;
class UPrimitiveComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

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
	/** Shaken off by a hazard while unclipped (NotifyShakenOff), or ejected by the blowout's burst (stage 11). The only
	 *  cause that can earn a rescue bonus. */
	Event,
	/** Stage 11: ejected by the pre-flight door pop (a door left unlatched at launch). No rescue bonus. */
	Consequence,
	/** Stage 9: the Express Disembarkation lever. No rescue bonus. */
	Lever,
	/** Stage 9: the faulty interlock (a lever cycle with the inner door open). No rescue bonus. */
	Interlock
};

/** Stage 11: how an outside spell ended, for the results' gag lines. */
enum class EOutsideRunOutcome : uint8
{
	/** Back inside without the tug (the life ring, a spacewalker, puffing in, the hatch). */
	Rescued,
	/** Picked up by the Gopher Recovery Tug. */
	Towed
};

/** Stage 11, server: one outside spell that ended this mission (UOutsideStateRecords; the payout reads them). */
struct TOTHEMOON_API FOutsideRunRecord
{
	FString Who;
	bool bPassenger = false;
	EOutsideCause Cause = EOutsideCause::None;
	EOutsideRunOutcome Outcome = EOutsideRunOutcome::Rescued;
	/** The rescue bonus this spell earned (cause Event, once per person per mission), 0 for none. */
	int32 RescueBonus = 0;

	/** A planned EVA unclip (suited, clipped on outside, then unclipped by their own hand): the only kind of spell that may
	 *  count for the SpacewalksCompleted unlock counter and the Human Cannonball gig (UOutsideStateComponent::
	 *  CountsForSpacewalkRewards). */
	bool bPlannedUnclip = false;

	/** Rescued during the tug's 10 s wait: the tug turned back (no tow, no refund; the results' gag). */
	bool bTugTurnedBack = false;

	/** Stage 9: a stowaway (no fare to refund; the results' gag line says so). */
	bool bStowaway = false;

	/** Stage 9: the wrongful jettison penalty billed when this spell ended (a paying passenger put out by the lever or
	 *  the interlock), 0 for none. */
	int32 JettisonPenalty = 0;

	/** "Vandersnoot (passenger, Event): rescued, bonus 125". */
	FString Describe() const;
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

	/** Stage 11: adrift without a suit (a passenger, or crew who went out unsuited): the bubble helmet and the orange
	 *  float ring, and the timer is the float ring's (FloatRingSeconds), not the suit beacon. */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	bool bFloatRing = false;

	/** Stage 11: the rescue bonus was paid for this person this mission. */
	UPROPERTY(BlueprintReadOnly, Category = "Outside")
	bool bRescueBonusPaid = false;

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

	/** Stage 11: the rescue bonus, once per person per mission (also across a rejoin). */
	bool HasRescueBonus(const FString& Key) const { return RescueBonusPaid.Contains(Key); }
	void AddRescueBonus(const FString& Key) { RescueBonusPaid.Add(Key); }

	/** Stage 11: every outside spell that ended this mission, in order (the payout's bonus and gag lines). */
	void AddRunRecord(const FOutsideRunRecord& Record) { RunRecords.Add(Record); }
	const TArray<FOutsideRunRecord>& GetRunRecords() const { return RunRecords; }

	/** MissionStart. Returns how many were cleared. */
	int32 ResetForMission();

	int32 GetReportCount() const { return ReportFiled.Num(); }

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	TSet<FString> ReportFiled;
	TSet<FString> RescueBonusPaid;
	TArray<FOutsideRunRecord> RunRecords;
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

	/** Adrift and the beacon (or, unsuited, the float ring) is counting down (not holding a rail, tug not yet called). */
	bool IsBeaconRunning() const { return IsAdrift() && NetState.TimerEndServerTime > 0.0 && !NetState.bTugCalled; }

	/** Seconds left on the beacon or the float ring (0 when not running). */
	float GetBeaconSecondsLeft() const;

	/** Stage 11: adrift unsuited: the float ring's timer runs instead of the beacon (and the helmet and ring show). */
	bool HasFloatRing() const { return IsAdrift() && NetState.bFloatRing; }

	/** Stage 11: 1 = a full float ring, 0 = deflated (1 when there is no running ring timer). */
	float GetFloatRingFill01() const;

	/** "Event", "Consequence", ... */
	static const TCHAR* GetCauseName(EOutsideCause Cause);

	/** The tug is on its way, and the seconds until it picks them up. */
	bool IsTugCalled() const { return NetState.bTugCalled; }
	float GetTugSecondsLeft() const;

	/** "Zib" (the player's name; a passenger's display name; else the actor's). */
	FString GetPersonName() const;

	/** Any side: the beacon in a few characters for the wrist strip, pilot line and lamp: "BEACON 0:41", "TUG 0:08",
	 *  "ON HULL", unsuited "FLOAT 0:31"; empty when not adrift. */
	FString BuildBeaconShortText() const;

	/** Any side (stage 11 art Review 3, item 4): the HUD pill over a floater: the surname (a passenger) or the player name,
	 *  upper case, and the clock: "PLOOM 0:41", "PLOOM TUG 0:10"; just the name when no clock runs. */
	FString BuildMarkerText() const;

	/** Any side: where the HUD pill anchors: 30 cm above the top of the bubble (the capsule top when there is none). */
	FVector GetMarkerAnchor() const;

	/** Every machine: the cosmetic tug has the floater in its net (hidden until the server's pickup shows them inside). */
	bool IsHiddenByTug() const { return bHiddenByTug; }

	/** Every machine (ARecoveryTugVisual only): hide or show the whole person locally (never replicated). */
	void SetHiddenByTug(bool bHidden);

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

	/** Server (stage 11, UInFlightEventComponent): the people pull carried this person out of the rear door (or a debug
	 *  eject): adrift now with Cause. Puts them in the float if the pull has not. */
	void ServerNotifyEjected(EOutsideCause Cause, const TCHAR* Why);

	/** Server (stage 11): the people pull says this passenger is back inside the rear door (OnPersonReturned): the state
	 *  updates now (Inside: the rescue, its mood and bonus) instead of at the next 0.1 s tick. */
	void ServerNotifyReturned();

	/** Server (stage 8): a stowaway never gets the spacewalk report billed or a rescue bonus. APassengerCharacter::
	 *  InitStowaway sets it at the spawn; a caught (seated) stowaway keeps it (no ticket). Stage 9 clears it when one
	 *  buys a walk-up fare and becomes a paying passenger. */
	void SetStowaway(bool bInStowaway) { bStowaway = bInStowaway; }
	bool IsStowaway() const { return bStowaway; }

	/** Server (stage 11 rule, Docs/Economy.md item 73): this adrift spell started as a planned EVA unclip: suited, clipped
	 *  on outside, unclipped by their own hand (cause Self straight from OutsideTethered). Being blown, thrown or popped
	 *  out (Event, Consequence, Lever, Interlock) or any other way out (a debug eject, unsuited) never is. */
	bool IsPlannedUnclipAdrift() const { return IsAdrift() && bAdriftFromPlannedUnclip; }

	/** The gate for the SpacewalksCompleted unlock counter (chevrons at 1, Mag-Boots at 5) and the Human Cannonball gig
	 *  (adrift 15 s): count a spell only when this is true. Neither counter is built yet: whoever builds them must ask
	 *  this (or FOutsideRunRecord::bPlannedUnclip), so nobody farms them by getting ejected. */
	static bool CountsForSpacewalkRewards(EOutsideCause Cause, bool bPlannedUnclip) { return bPlannedUnclip && Cause == EOutsideCause::Self; }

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

	/** Server (stage 11): the tug brings a passenger back to the hold by the rear door (Furious, fare refunded, tow fee). */
	void ServerTugPickupPassenger(APassengerCharacter* Passenger);

	/** Server (stage 11): back inside without the tug: the rescue bonus (cause Event), the passenger's mood, the record. */
	void ServerRescued();

	/** Server: the timer for an adrift spell starting now (the float ring unsuited, else the suit beacon). */
	float GetAdriftTimerSeconds() const;

	/** Server: this person has a suit on (crew with a suit component, suited). Passengers never do. */
	bool IsWearingSuit() const;

	/** Every machine: the bubble helmet and the float ring on while HasFloatRing (created on demand), the ring deflating
	 *  with the timer. */
	void UpdateFloatVisuals();
	void UpdateRingDeflate();

	/** Every machine: the bubble, ring, whip and beacon shown or not (on while the ring shows, off in the tug's net). */
	void ApplyFloatPartVisibility(bool bShow);

	/** Every machine: the cosmetic tug (ARecoveryTugVisual) from the replicated tug state: spawned when the tug is called,
	 *  told when the call ends (the pickup, or a rescue: it turns back). */
	void UpdateTugVisual();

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

	/** Stage 11 (Docs/Art/Brief_Stage11_Blowout.md section 5): the bubble (kit SM_Float_Bubble on HelmetSocket, else an
	 *  engine sphere in M_Windshield_Glass; owner-no-see), the float ring (kit SM_FloatRing_Full/_Half/_Low/_Flat on
	 *  FloatRingSocket, else a flattened engine cylinder in MI_Suit_ShuttleOrange), the whip and the suit beacon on it
	 *  (kit only). Created on every machine from the replicated state; no collision. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HelmetMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RingMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> WhipMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BeaconMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> RingStageMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BeaconOffMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BeaconOnMesh;

private:

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FOutsideNetState NetState;

	/** Server: the cause the next Adrift gets (set by ServerUnclipSelf / NotifyShakenOff before the tether drops). */
	EOutsideCause PendingCause = EOutsideCause::None;

	/** Server (stage 11): a crew member the pull ejected floats by their own predicted move; until this server time the
	 *  pending cause waits for it, after it the safety net floats them (ServerUpdate). -1 = none pending. */
	double PendingEjectUntilServerTime = -1.0;

	/** Server: a MissionStart found this person outside; until this server time their way back in is a plain reset to
	 *  Inside (no rescue, no bonus, no record, no mood), not a rescue in the new mission. -1 = none. */
	double MissionResetHomeUntilServerTime = -1.0;

	/** Server: the rescue being handled cancelled a called tug (for its record and notice). */
	bool bRescueCancelledTug = false;

	/** Server: the safety net above: float them now with the pull's own eject drift. */
	void ServerEjectSafetyNet();

	/** Server: on a rail last update (to restart the beacon when they let go). */
	bool bWasOnHull = false;

	bool bMissionBound = false;

	/** Server: inside ServerTugPickup (its Inside is a tow, not a rescue). */
	bool bTugPickupRunning = false;

	/** Server (stage 8): a stowaway (no report, no bonus). */
	bool bStowaway = false;

	/** Server: the current adrift spell began as a planned EVA unclip (see IsPlannedUnclipAdrift). */
	bool bAdriftFromPlannedUnclip = false;

	/** Every machine: the ring's full scale, the stage shown (0 Full .. 3 Flat) and whether the kit stages are in. */
	FVector RingFullScale = FVector::OneVector;
	int32 ShownRingStage = -1;
	bool bRingIsKit = false;

	/** Every machine, Switch-on S2: the float parts' shown state the bubble 'plip' last played for (-1 = not seeded: a late
	 *  joiner hears nothing old), and the ring stage the valve squeal last played for (-1 = none yet this float). */
	int8 FloatSoundShown = -1;
	int32 SqueakedRingStage = -1;

	/** Every machine: this person's cosmetic tug, and the arrival time it was spawned for (one tug per call). */
	TWeakObjectPtr<ARecoveryTugVisual> TugVisual;
	double TugVisualArriveServerTime = -1.0;

	/** Every machine: in the tug's net; the person's own parts it hid (shown again as they were). */
	bool bHiddenByTug = false;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> PartsHiddenByTug;
};
