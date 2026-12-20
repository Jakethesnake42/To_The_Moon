// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Preflight/PreflightTypes.h"
#include "Preflight/LaunchSequenceTypes.h"
#include "Arrival/ArrivalTypes.h"
#include "Flight/ShipNavTypes.h"
#include "LaunchSequenceComponent.generated.h"

class AActor;
class APawn;
class AHoldDoor;
class UCargoItemComponent;

/** The launch sequence's replicated state: enough for every machine to switch the exterior and show the launch. */
USTRUCT()
struct FLaunchSequenceNetState
{
	GENERATED_BODY()

	/** The ship has left the dock this mission (once per mission, cleared by MissionStart). Since Earth launch E1 this is
	 *  off-block (the start of Launch: the gate closes), not the moment the ship leaves the ground (bTookOff). */
	UPROPERTY()
	bool bLiftedOff = false;

	/** Earth launch E1: the ship has left the ground this mission (the nav reached Ascent; exterior Space from here). */
	UPROPERTY()
	bool bTookOff = false;

	/** Earth launch: which part of the Launch the ship is in (None until off-block, Ascent from the takeoff). */
	UPROPERTY()
	ELaunchStep LaunchStep = ELaunchStep::None;

	/**
	 *  What is outside the cargo door. HomeDock until off-block; Ground from off-block to the takeoff (the field, no
	 *  collision, pawn wall on, lost overboard checked); Space from the takeoff until the ship docks (starfield, pawn wall
	 *  on, lost overboard checked); Depot once docked (depot berth, no pawn wall).
	 *  The home dock stays hidden from lift-off until the next MissionStart.
	 */
	UPROPERTY()
	EShipExterior Exterior = EShipExterior::HomeDock;

	/** The Launch shake and timer are running. */
	UPROPERTY()
	bool bLaunchRunning = false;

	/** The gyro was off: a longer, rougher launch. */
	UPROPERTY()
	bool bRoughRide = false;

	/** Server world time the Launch started. */
	UPROPERTY()
	double LaunchStartServerTime = 0.0;

	/** Length of this Launch's shake (s), from the takeoff. 0 if the takeoff skipped the Launch phase (debug jump). */
	UPROPERTY()
	float LaunchSeconds = 0.0f;
};

/**
 *  The launch and what skipped checks cost (Docs/PreflightChecks_Plan.md, Decisions 5-7, stage 3d). Lives on
 *  AToTheMoonGameState next to the mission director, the cargo manifest and the checklist.
 *
 *  Server:
 *   - Lift-off, which is off-block since Earth launch E1 (Docs/EarthLaunch_Plan.md, "Off-block"): the first time a
 *     mission enters a flight phase (Launch; or TicketCheck/Cruise/In-flight Events by a debug jump). In order:
 *     checklist snapshot (if not taken), fuel hose rip, ground crew sweep (cargo items outside the ship are taken
 *     away), the baggage tug (players outside are moved to the CrewQuarters point, one fee each), the loose crates'
 *     start points (CARGO STRAPS), the rear door shuts by itself (not latched), exterior Ground, step Taxi.
 *   - Takeoff: when the server nav first reaches Ascent (or Flight, Docking, Docked; at once without a nav state, with
 *     LaunchNow, or by a debug jump out of Launch). Gyro, door and cart consequences armed, then (Launch only) the shake
 *     and the Launch timer; exterior Space, step Ascent. Polled by the flight check (4 Hz) while on the ground.
 *   - The Launch timer ends Launch with AdvancePhase. Leaving Launch by any route stops the shake and counts the
 *     shifted crates (CARGO STRAPS).
 *   - Flight check (4 Hz while in flight): timed consequences (cart kick at T+2, cart sways in Cruise, the unlatched
 *     door pops at Cruise + 8 s or when the crew leaves Cruise), the draft (on while the door is not shut), and lost
 *     overboard (cargo items entering an AShipExteriorVolume).
 *   - Leaving flight (Arrival onward): motion stops, still-armed consequences are settled. The exterior stays Space
 *     (pawn wall, lost overboard) until the arrival sequence docks the ship (DockAtDepot), then Depot until MissionStart.
 *   - A debug jump into Arrival or later without lift-off: lift-off bookkeeping with no flight (snapshot, ground crew
 *     sweep, no shake, no hose/door/gyro/straps/cart events: they settle quietly), and the ship arrives docked.
 *   - MissionStart: everything back to the home dock (OnMissionStarted).
 *  Every machine: the exterior switch from the replicated state (ShipExterior_Dock shown only at the home dock,
 *  ShipExterior_Space only in space, ShipExterior_Depot only at the depot, pawn wall only in space); late joiners get
 *  it on their first update.
 */
UCLASS(ClassGroup = (Preflight), meta = (BlueprintSpawnableComponent))
class ULaunchSequenceComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	ULaunchSequenceComponent();

	/** Finds the launch sequence on the world's game state. Works on server and clients. */
	static ULaunchSequenceComponent* Get(const UObject* WorldContextObject);

	/** Actor tags of the exterior switch and the crew quarters spawn point. */
	static const FName ExteriorDockTag;
	static const FName ExteriorSpaceTag;
	static const FName ExteriorDepotTag;
	static const FName CrewQuartersTag;

	/** Earth launch E1: the field (ShipExterior_Ground). The launch sequence shows/hides it and its collision; the exterior
	 *  root (physics-netcode) only moves it. */
	static const FName ExteriorGroundTag;

	// ---- Any side ----

	const FLaunchSequenceNetState& GetNetState() const { return NetState; }

	bool HasLiftedOff() const { return NetState.bLiftedOff; }
	EShipExterior GetExterior() const { return NetState.Exterior; }

	/** The exterior is space: pawn wall on, lost overboard checked. */
	bool IsExteriorSpace() const { return NetState.Exterior == EShipExterior::Space; }

	/** Earth launch E1: off-block until the takeoff (the field outside, no collision, pawn wall on). */
	bool IsExteriorGround() const { return NetState.Exterior == EShipExterior::Ground; }

	/** The doorway pawn wall is on: Ground or Space. */
	bool HasPawnWall() const { return IsExteriorGround() || IsExteriorSpace(); }

	/** Earth launch: left the ground this mission (until MissionStart). */
	bool HasTakenOff() const { return NetState.bTookOff; }

	/** Earth launch: which part of the Launch the ship is in (replicated). */
	ELaunchStep GetLaunchStep() const { return NetState.LaunchStep; }

	/** "None" / "Taxi" / ... / "Ascent". */
	static FString GetLaunchStepName(ELaunchStep Step);
	bool IsExteriorDepot() const { return NetState.Exterior == EShipExterior::Depot; }
	bool IsLaunchRunning() const { return NetState.bLaunchRunning; }

	/** Seconds since the Launch started (server clock), 0 when no Launch is running. */
	float GetLaunchElapsedSeconds() const;

	/** True once the ship has lifted off this mission (until MissionStart): late joiners and respawns start in crew
	 *  quarters, also at the depot. Tie-down points use their in-flight strap range from then on too. */
	static bool IsShipInFlight(const UObject* WorldContextObject);

	/** The first actor tagged CrewQuarters, or null. */
	static AActor* FindCrewQuarters(const UObject* WorldContextObject);

	/** Launch, Boarding-pass Check, Cruise, In-flight Events: the ship is away from the dock. */
	static bool IsFlightPhase(EMissionPhase Phase);

	/** Launch through Payout: the ship has left the home dock (a debug jump into one of these lifts off first). */
	static bool IsAwayPhase(EMissionPhase Phase);

	/** "HomeDock" / "Space" / "Depot". */
	static FString GetExteriorName(EShipExterior InExterior);

	// ---- Server only ----

	/** Server: lifted off into a flight phase this mission (a real flight, not a debug jump past the flight). */
	bool HasFlown() const { return NetState.bLiftedOff && bFlewThisMission; }

	/** Server: the ship is (or will arrive) docked at the depot this mission. */
	bool IsDockedAtDepot() const { return bDockedAtDepot; }

	/**
	 *  Server (arrival sequence): the ship is docked at the destination. Exterior goes to Depot (once lifted off), the
	 *  pawn wall goes off and lost overboard stops. May come before a deferred lift-off (debug jump): the ship then
	 *  arrives docked. Stays docked until MissionStart. Why is for the log.
	 */
	void DockAtDepot(const FString& Why);

	/**
	 *  Server (refuel, leaving Refuel): every player outside the ship volume is moved to crew quarters by the depot crew,
	 *  told so, and charged the ground crew shuttle fee as "Depot crew shuttle: <name>" (Crew) in FeePhase.
	 *  Returns the names shuttled. Skipped (with a warning) without an AShipInteriorVolume.
	 */
	TArray<FString> ShuttleCrewAboardAtDepot(EMissionPhase FeePhase);

	/**
	 *  Server (the nav state from E3: hold short, line up, roll, climb, punch): records which part of the Launch the
	 *  ship is in and replicates it. Never moves the step back past the takeoff (Ascent stays until MissionStart), and
	 *  Ascent itself is only set by the takeoff. Why is for the log.
	 */
	void SetLaunchStep(ELaunchStep NewStep, const TCHAR* Why);

	/** Server (LaunchNow, debug): the next off-block takes off at once (skips the taxi, as the old launch did). Cleared
	 *  by the off-block, MissionStart, or bRequest false. */
	void DebugSkipGroundOnNextOffBlock(bool bRequest) { bSkipGroundRequested = bRequest; }

	/** Any side: is a player at WorldPoint inside the ship (the whole-ship volume)? bOutKnown false without one. */
	static bool IsCrewPointInsideShip(const UObject* WorldContextObject, const FVector& WorldPoint, bool& bOutKnown);

	/** "Launch T+4 s of 12 s" while the Launch runs, else empty (debug HUD). */
	static FString BuildLaunchLine(const UObject* WorldContextObject);

	/** Debug lines (LaunchStatus): replicated state everywhere, plus pending events on the server. */
	void GetDebugStatusLines(TArray<FString>& OutLines) const;

	// ---- Server only ----

	/** DoorPop: fires the armed unlatched-door consequence now; otherwise bangs the door open (no fee), with a burst
	 *  draft if the ship is in flight. OutMessage is for the player. */
	bool DebugPopDoor(FString& OutMessage);

	/** Stage 11: the in-flight blowout opens the rear door: the built pop (the bang, the camera jolt) and, in flight in
	 *  space, the burst draft then the steady one. No preflight consequence and no fee (UInFlightEventComponent starts the
	 *  people pull). False without a door. */
	bool ServerPopDoorForEvent(const TCHAR* Why);

	/** Server: Actor (a cargo item) is lost overboard now: out of hands, hidden, its manifest entry lost, and billed
	 *  "Lost overboard: <label>" (Cargo losses; a bag: "Lost luggage", Passengers). The door check calls it, and so does
	 *  F5c's air leak for cargo that goes out through a hole. */
	void LoseOverboard(AActor* Actor, UCargoItemComponent* Item);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	/** A loose crate's centre when the Launch started (CARGO STRAPS: shifted or not at the end). */
	struct FLooseCrateRecord
	{
		TWeakObjectPtr<AActor> Crate;
		FString Label;
		FVector StartCentre = FVector::ZeroVector;
	};

	/** A cargo item followed for lost overboard (its centre at the last flight check). */
	struct FCargoTrack
	{
		TWeakObjectPtr<AActor> Actor;
		FVector LastCentre = FVector::ZeroVector;

		/** The crate's teleport counter (ACargoCrate::ResetCount) at the last check; -1 = the class has none. */
		int32 LastResetCount = -1;
	};

	bool HasServerAuthority() const;
	double GetNow() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	void ResetForNewMission();

	/** Lift-off now, or next tick if the manifest has not closed yet (a debug jump straight out of Boarding). */
	void RequestLiftoff();
	void DoDeferredLiftoff();
	void Liftoff();

	/** Earth launch E1: the ship leaves the ground (see the class comment). Why is for the log. */
	void Takeoff(const TCHAR* Why, bool bLeftLaunch = false);

	/** Earth launch E4: the roll consequences (gyro rough ride, the door open on the roll, the cart kick at + 2 s), once:
	 *  at the nav's RollStarted, or at the takeoff when there was no roll (LaunchNow, no ground layer, a jump). */
	void ResolveRollConsequences(const TCHAR* Why, bool bLeftLaunch = false);

	/** Server: the nav's taxi and takeoff events (E4: RollStarted, Rotated). */
	UFUNCTION()
	void HandleTaxiEvent(ETaxiEvent Event, int32 Index);

	/** Server, while on the ground after off-block: takes off once the nav has left the ground modes. */
	void CheckForTakeoff();

	/** Off-block: the rear door shuts by itself if it is open (never latched: the checks keep their teeth). */
	void CloseRearDoorAtOffBlock();

	/** Lift-off by a debug jump straight into Arrival or later: snapshot, ground crew sweep, no flight events (they
	 *  settle quietly), docked at once. */
	void LiftoffWithoutFlight(EMissionPhase Phase);

	/** Server: the exterior the state asks for (HomeDock until off-block, Ground until the takeoff, Space until docked,
	 *  then Depot). */
	EShipExterior ComputeExterior() const;

	/** First entry into Cruise / In-flight Events: schedules the door pop and the cart sways. */
	void EnterCruisingIfNeeded(EMissionPhase Phase);

	void StartLaunch(bool bRoughRide);
	void OnLaunchTimerElapsed();
	void FinishLaunch(const FString& Why);

	/** Leaving flight: stops motion, settles still-armed consequences once. */
	void Land(EMissionPhase NewPhase);

	void StartFlightTick();
	void StopFlightTick();
	void FlightTick();

	// Consequences
	void ResolveHoseAtLiftoff();
	void ResolveDoorAtLiftoff();
	void FireDoorConsequence(const TCHAR* Why);
	void KickCart(float SpeedCmS, float DirectionSign, const TCHAR* Why);
	void RecordLooseCrates();

	// Ground crew, overboard, draft
	void GatherCargoActors();
	void GroundCrewSweep();
	void ShuttlePlayersAboard();

	/** Shared by both shuttles: bAtDepot picks the depot crew's message and ledger reason. Returns the names moved. */
	TArray<FString> ShuttleOutsidePlayers(bool bAtDepot, EMissionPhase FeePhase);
	bool FindShuttleDestination(FVector& OutBase, FRotator& OutFacing) const;
	bool ShuttlePawn(APawn* Pawn, int32 SlotIndex, const FVector& Base, const FRotator& Facing);

	/** Server, just before the pawn walls turn on: steps pawns in the doorway inward, shuttles pawns past it (no fee). */
	void ClearPawnsFromDoorways();
	void CheckOverboard();
	void UpdateDraft();
	void StartDraftNow(bool bBurst);
	void StopDraftNow(const TCHAR* Why);

	// Helpers
	bool IsArmed(EPreflightItem Item) const;
	bool ReadTruth(EPreflightItem Item) const;
	void FireConsequence(EPreflightItem Item, const FText& FeeReason, int32 Fee, EMissionPhase FeePhase = EMissionPhase::None);
	void SettleQuietly(EPreflightItem Item, const TCHAR* Why);
	/** Records a ledger line in the given statement group (FireConsequence always uses Consequences). */
	void ChargeFee(const FText& Reason, int32 Amount, EMissionFeeCategory FeeCategory, EMissionPhase Phase = EMissionPhase::None);
	FPreflightConsequenceFees GetFees() const;
	FLaunchSequenceTuning GetTuning() const;
	AHoldDoor* FindDoor() const;
	bool CanJudgeInsideShip() const;
	bool IsInsideShip(const FVector& WorldPoint) const;
	FVector GetAftDirection() const;
	EMissionPhase GetCurrentPhase() const;

	/** Server: replicate the state now and apply the exterior the state asks for. */
	void UpdateExteriorAndReplicate();

	/** Any side: shows the home dock, space or the depot (bForce applies even if this machine thinks it already did). */
	void ApplyExteriorSwitch(EShipExterior InExterior, bool bForce);

	UFUNCTION()
	void OnRep_NetState();

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FLaunchSequenceNetState NetState;

	// ---- Server only ----

	TArray<FLooseCrateRecord> LooseCratesAtLiftoff;
	TArray<FCargoTrack> CargoTracks;

	/** Server times of the pending timed events (-1 = none). */
	double CartKickAtTime = -1.0;
	double NextCartSwayTime = -1.0;
	double DoorPopAtTime = -1.0;
	double CruisingEnteredTime = -1.0;

	/** Server time of the last lost-overboard check (-1 = none yet this flight). */
	double LastOverboardCheckTime = -1.0;

	/** Next sway direction along the aft axis (-1 = toward the nose). */
	float CartSwaySign = -1.0f;

	/** The door was shut but not latched at lift-off: it pops at Cruise + delay (or when the crew leaves Cruise). */
	bool bDoorPopPending = false;

	bool bInCruise = false;
	bool bLanded = false;
	bool bDraftOn = false;
	bool bLiftoffQueued = false;
	bool bWarnedNoExteriorVolume = false;

	/** LaunchNow: the next off-block takes off at once. */
	bool bSkipGroundRequested = false;

	/** The loose crates' start points were recorded at off-block: leaving Launch by any route counts the shifted ones. */
	bool bStrapsMeasurePending = false;

	/** E4: the roll consequences were resolved this mission (ResolveRollConsequences). */
	bool bRollResolved = false;

	/** E4: the wheels left the runway this mission (the nav's LiftOff): losses from then on are "in the climb". */
	bool bWheelsUp = false;

	/** Bound to the nav's OnTaxiEvent. */
	bool bTaxiEventBound = false;

	/** Lift-off went into a flight phase (Launch, Cruise...), not straight into Arrival or later by a debug jump. */
	bool bFlewThisMission = false;

	/** Docked at the depot this mission (DockAtDepot; cleared by MissionStart). */
	bool bDockedAtDepot = false;

	FTimerHandle LaunchTimerHandle;
	FTimerHandle FlightTickHandle;
	FTimerHandle LiftoffTimerHandle;

	// ---- Any side ----

	bool bExteriorApplied = false;
	EShipExterior AppliedExterior = EShipExterior::HomeDock;
};
