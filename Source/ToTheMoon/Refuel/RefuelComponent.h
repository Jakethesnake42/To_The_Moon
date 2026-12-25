// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Refuel/RefuelTypes.h"
#include "RefuelComponent.generated.h"

class APawn;
class APlayerController;
class UMissionTemplate;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FRefuelStateChangedSignature);

/**
 *  The depot refuel (Docs/RefuelPayout_Plan.md, stage 5, Decisions 1-7). Lives on AToTheMoonGameState next to the
 *  cargo delivery. The pieces in the level: AFuelPumpStation (holster, hose, lamps), AFuelPumpHandle, AFuelPumpClip,
 *  the depot nozzle (a physics prop) and the ship's AFuelPortSocket.
 *
 *  Server:
 *   - Entering Refuel opens the refuel (deferred a tick at a time until the exterior is Depot): the tank starts at the
 *     template's ArrivalFuelPercent; the pump slot is the Refuel phase timer (director, late fee there).
 *   - 10 Hz: the seat check (a held depot nozzle in the port's snap cone, or back in the holster), the flow (handle
 *     held = full rate, else clipped = half rate; only with a seated nozzle; auto shut-off at full) and the surges
 *     (only while fuel flows: warning, then braced or a pop-out with a spill).
 *   - Leaving Refuel by any route (Depart on the launch key, MissionNext, MissionJump, Complete) closes the refuel once
 *     per mission (own open flag): flow stops, holds end, the fuel lines go on the ledger (Fuel), crew outside are
 *     shuttled aboard (Crew). Reaching a phase after Refuel without opening it closes it too (whole shortfall billed).
 *   - MissionStart: everything back (tank, pump, clip, surges, spill, nozzle to the holster) without billing.
 *  Clients: read the replicated FRefuelState (HUD line, RefuelStatus, lamps, readouts, sounds, prompts).
 *  Stage 6 (Payout) waits for IsRefuelClosed() and reads the fuel figures from GetRefuelState().
 */
UCLASS(ClassGroup = (Refuel), meta = (BlueprintSpawnableComponent))
class URefuelComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	URefuelComponent();

	/** Finds the refuel on the world's game state. Works on server and clients. */
	static URefuelComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	UFUNCTION(BlueprintPure, Category = "Refuel")
	const FRefuelState& GetRefuelState() const { return RefuelState; }

	/** Open: in Refuel at the depot, before the close. */
	bool IsRefuelOpen() const { return RefuelState.bOpen; }

	/** Closed this mission (the fuel lines are on the ledger). The payout waits for this. */
	bool IsRefuelClosed() const { return RefuelState.bClosed; }

	/**
	 *  The HUD line while the refuel is open, else "": e.g. "Refuel | Tank 62% (+40 L/s) | Pump HELD | Nozzle SEATED
	 *  (braced: Pat) | Pump slot 1:12". OutColor: amber during a surge warning, green when the tank is full, else white.
	 */
	static FString BuildRefuelLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	/** Lines for RefuelStatus (this machine's view of the replicated state; more on the server). */
	void GetDebugLines(TArray<FString>& OutLines) const;

	/** Fires when the refuel state changes (server on change, clients on replication). */
	UPROPERTY(BlueprintAssignable, Category = "Refuel")
	FRefuelStateChangedSignature OnRefuelStateChanged;

	// ---- Server only (OutMessage carries its own [Depot] / [Ship] prefix) ----

	/**
	 *  Depart: the launch key's hold completed during Refuel, or the Depart command. Never blocked by fuel, hose or
	 *  crew (those are billed); refused outside Refuel. Ends Refuel (the close bills the fuel lines).
	 */
	static bool TryDepart(APlayerController* User, const UObject* WorldContextObject, const TCHAR* Source, FString& OutMessage);

	/** Depart hold time for the launch key during Refuel: the ready / not-ready rule, and the first reason not ready ("" when ready). */
	static float GetDepartHoldSeconds(const UObject* WorldContextObject, FText& OutNotReadyReason);

	/** NozzleToPort: takes the depot nozzle out of the holster (or anyone's hands) and seats it in the ship's port. */
	static bool DebugNozzleToPort(const UObject* WorldContextObject, FString& OutMessage);

	/** RefuelFill <pct>: sets the tank level (0-100) as if pumped (billed as pumped on the close). */
	static bool DebugSetTankPercent(const UObject* WorldContextObject, float Percent, FString& OutMessage);

	/** FuelSurge: starts a surge warning now (needs a seated nozzle; nobody bracing = a pop-out). */
	static bool DebugForceSurge(const UObject* WorldContextObject, FString& OutMessage);

	// ---- Called by the refuel's placed actors (server) ----

	/** The pump handle's holders changed: refresh the pump at once (the 10 Hz tick also polls). */
	void NotifyPumpInputsChanged();

	/** The clip was used: toggles it while the refuel is open. Returns the new clip state. */
	bool ToggleClip(APlayerController* User);

	/** A player started or stopped bracing the seated nozzle (Use held on the port). */
	void AddBracer(APlayerController* User);
	void RemoveBracer(APlayerController* User);

	/** A player grabbed the depot nozzle out of its lock (holster or port). */
	void HandleNozzleGrabbedFromLock(APawn* Grabber);

	/**
	 *  Any side: the actor the Use trace should treat as hit instead of HitActor (the seated depot nozzle stands for the
	 *  port, so Use on it braces). Null when there is none.
	 */
	static AActor* GetUseRedirect(const AActor* HitActor);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool HasServerAuthority() const;

	UFUNCTION()
	void OnRep_RefuelState();

	UPROPERTY(ReplicatedUsing = OnRep_RefuelState)
	FRefuelState RefuelState;

private:

	// Director events (server)
	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	/** Server: opens once the exterior is Depot (retries next tick, gives up waiting after a few). */
	void TryOpenRefuel();
	void OpenRefuel();

	/** Server: the close (fuel lines, rip, hose left out, shuttle). bWasOpen false = skipped (whole shortfall billed). */
	void CloseRefuel(const FString& How, bool bWasOpen);

	/** Server: back to the start state without billing (MissionStart). */
	void ResetRefuel(const TCHAR* Why);

	/** Server, 10 Hz while open. */
	void RefuelTick();
	void UpdateSeatChecks(float DeltaSeconds);
	void UpdateFlow(float DeltaSeconds);
	void UpdateSurges(float DeltaSeconds);
	void ResolveSurge();

	/** Server: seat the nozzle in the port / unseat it (bPop: the surge pop-out). */
	void SeatNozzle(AActor* Nozzle, const TCHAR* Why);
	void UnseatNozzle(bool bPop, const TCHAR* Why);

	/** Server: the nozzle back in the holster and locked. */
	void HolsterNozzle(const TCHAR* Why);

	/** Server: ends every player's Use hold on the handle(s), the clip(s) and the port. */
	void EndAllRefuelHolds(const FString& Why) const;

	/** Server: read the template (GameMode, so server only) into CachedTuning / CachedPrices. */
	void ReadTemplate();

	/** Server: replicate now and tell local listeners. */
	void MarkStateChanged();

	bool IsPastRefuel(EMissionPhase Phase) const;
	double GetNow() const;

	FRefuelTuning CachedTuning;
	FFuelPrices CachedPrices;

	FTimerHandle TickTimerHandle;
	FTimerHandle OpenRetryHandle;
	int32 OpenRetries = 0;

	/** Server: seconds a held nozzle has been inside the port's / the holster's snap cone. */
	float PortConeSeconds = 0.0f;
	float HolsterConeSeconds = 0.0f;

	/** Server: the nozzle has been outside the port's / the holster's cone since it last came out of it (a nozzle just
	 *  pulled out is still in the cone and would snap straight back). */
	bool bPortConeArmed = true;
	bool bHolsterConeArmed = false;

	/** Server: seconds of flow since the last surge, and the flow seconds at which the next warning starts. */
	float FlowSecondsSinceSurge = 0.0f;
	float NextSurgeAfterFlowSeconds = 0.0f;

	/** Server: litres of each pop-out's spray (one ledger line each). */
	TArray<float> SpillEvents;

	/** Server: the nozzle delegate is bound (once per nozzle). */
	TWeakObjectPtr<AActor> BoundNozzle;

	double LastTickTime = 0.0;

	/** Server: the last non-zero flow rate. */
	float LastFlowRate = 0.0f;

	/** Server: the flow rate when the current surge warning started; the pop-out spill uses it (floor: the clipped rate). */
	float SurgeWarningFlowRate = 0.0f;

	/** Server: who braces, by controller (a disconnect clears the controller's PlayerState before the hold ends). */
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<APlayerState>> BracerControllers;

	/** Server: drops bracers whose PlayerState is gone or being destroyed. Returns how many. */
	int32 PruneBracers();

	/** Server: nobody bracing. */
	void ClearBracers();

	/** Server: set by TryDepart around AdvancePhase, for the close's "how". */
	FString PendingDepartHow;

	/** Server, R3: the depot hose's length as built (read at the first refuel open; the Long-Reach hose replaces it while
	 *  owned, and it goes back when not). -1 = not read yet. */
	float AsBuiltHoseLengthCm = -1.0f;

	/** Server, R3: the depot hose's length for this refuel (Long-Reach when owned), set at the open. */
	void ApplyHoseLengthAtOpen(USceneComponent* Tether);
};
