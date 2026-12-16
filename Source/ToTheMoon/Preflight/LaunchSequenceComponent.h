// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Preflight/PreflightTypes.h"
#include "Preflight/LaunchSequenceTypes.h"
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

	/** The ship has left the dock this mission (once per mission, cleared by MissionStart). */
	UPROPERTY()
	bool bLiftedOff = false;

	/** Dock hidden, starfield shown, pawn wall in the doorway on (lifted off and in a flight phase). */
	UPROPERTY()
	bool bExteriorSpace = false;

	/** The Launch shake and timer are running. */
	UPROPERTY()
	bool bLaunchRunning = false;

	/** The gyro was off: a longer, rougher launch. */
	UPROPERTY()
	bool bRoughRide = false;

	/** Server world time the Launch started. */
	UPROPERTY()
	double LaunchStartServerTime = 0.0;

	/** Length of this Launch (s). 0 if lift-off skipped the Launch phase (debug jump). */
	UPROPERTY()
	float LaunchSeconds = 0.0f;
};

/**
 *  The launch and what skipped checks cost (Docs/PreflightChecks_Plan.md, Decisions 5-7, stage 3d). Lives on
 *  AToTheMoonGameState next to the mission director, the cargo manifest and the checklist.
 *
 *  Server:
 *   - Lift-off: the first time a mission enters a flight phase (Launch; or TicketCheck/Cruise/In-flight Events by a
 *     debug jump). In order: checklist snapshot (if not taken), fuel hose rip, ground crew sweep (cargo items outside
 *     the ship are taken away), ground crew shuttle (players outside are moved to the CrewQuarters point, one fee
 *     each), gyro, door, straps and cart consequences armed, then (Launch only) the shake and the Launch timer.
 *   - The Launch timer ends Launch with AdvancePhase. Leaving Launch by any route stops the shake and counts the
 *     shifted crates (CARGO STRAPS).
 *   - Flight check (4 Hz while in flight): timed consequences (cart kick at T+2, cart sways in Cruise, the unlatched
 *     door pops at Cruise + 8 s or when the crew leaves Cruise), the draft (on while the door is not shut), and lost
 *     overboard (cargo items entering an AShipExteriorVolume).
 *   - Leaving flight (Arrival onward): motion stops, still-armed consequences are settled, the exterior goes back.
 *   - MissionStart: everything back to docked (OnMissionStarted).
 *  Every machine: the exterior switch (actors tagged ShipExterior_Dock hidden without collision, ShipExterior_Space
 *  shown, pawn wall on) from the replicated state; late joiners get it on their first update.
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
	static const FName CrewQuartersTag;

	// ---- Any side ----

	const FLaunchSequenceNetState& GetNetState() const { return NetState; }

	bool HasLiftedOff() const { return NetState.bLiftedOff; }
	bool IsExteriorSpace() const { return NetState.bExteriorSpace; }
	bool IsLaunchRunning() const { return NetState.bLaunchRunning; }

	/** Seconds since the Launch started (server clock), 0 when no Launch is running. */
	float GetLaunchElapsedSeconds() const;

	/** True while the ship is away from the dock (lifted off and in a flight phase): late joiners spawn in crew quarters. */
	static bool IsShipInFlight(const UObject* WorldContextObject);

	/** The first actor tagged CrewQuarters, or null. */
	static AActor* FindCrewQuarters(const UObject* WorldContextObject);

	/** Launch, Boarding-pass Check, Cruise, In-flight Events: the ship is away from the dock. */
	static bool IsFlightPhase(EMissionPhase Phase);

	/** "Launch T+4 s of 12 s" while the Launch runs, else empty (debug HUD). */
	static FString BuildLaunchLine(const UObject* WorldContextObject);

	/** Debug lines (LaunchStatus): replicated state everywhere, plus pending events on the server. */
	void GetDebugStatusLines(TArray<FString>& OutLines) const;

	// ---- Server only ----

	/** DoorPop: fires the armed unlatched-door consequence now; otherwise bangs the door open (no fee), with a burst
	 *  draft if the ship is in flight. OutMessage is for the player. */
	bool DebugPopDoor(FString& OutMessage);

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
	bool FindShuttleDestination(FVector& OutBase, FRotator& OutFacing) const;
	bool ShuttlePawn(APawn* Pawn, int32 SlotIndex, const FVector& Base, const FRotator& Facing);

	/** Server, just before the pawn walls turn on: steps pawns in the doorway inward, shuttles pawns past it (no fee). */
	void ClearPawnsFromDoorways();
	void CheckOverboard();
	void LoseOverboard(AActor* Actor, UCargoItemComponent* Item);
	void UpdateDraft();
	void StartDraftNow(bool bBurst);
	void StopDraftNow(const TCHAR* Why);

	// Helpers
	bool IsArmed(EPreflightItem Item) const;
	bool ReadTruth(EPreflightItem Item) const;
	void FireConsequence(EPreflightItem Item, const FText& FeeReason, int32 Fee, EMissionPhase FeePhase = EMissionPhase::None);
	void SettleQuietly(EPreflightItem Item, const TCHAR* Why);
	void ChargeFee(const FText& Reason, int32 Amount, EMissionPhase Phase = EMissionPhase::None);
	FPreflightConsequenceFees GetFees() const;
	FLaunchSequenceTuning GetTuning() const;
	AHoldDoor* FindDoor() const;
	bool CanJudgeInsideShip() const;
	bool IsInsideShip(const FVector& WorldPoint) const;
	FVector GetAftDirection() const;
	EMissionPhase GetCurrentPhase() const;

	/** Server: replicate the state now and apply the exterior the state asks for. */
	void UpdateExteriorAndReplicate();

	/** Any side: shows the dock or space (bForce applies even if this machine thinks it already did). */
	void ApplyExteriorSwitch(bool bSpace, bool bForce);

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

	FTimerHandle LaunchTimerHandle;
	FTimerHandle FlightTickHandle;
	FTimerHandle LiftoffTimerHandle;

	// ---- Any side ----

	bool bExteriorApplied = false;
	bool bAppliedExteriorSpace = false;
};
