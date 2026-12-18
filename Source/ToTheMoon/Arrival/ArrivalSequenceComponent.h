// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Arrival/ArrivalTypes.h"
#include "Mission/MissionTypes.h"
#include "ArrivalSequenceComponent.generated.h"

class UMissionDirectorComponent;
class UMissionTemplate;

/** The docking state every machine needs (HUD line, ArrivalStatus). Replicated as one struct. */
USTRUCT(BlueprintType)
struct FArrivalNetState
{
	GENERATED_BODY()

	/** The docking timeline is running (Arrival, until the director moves on). */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	bool bDocking = false;

	/** This docking has motion (brake, clunk): the ship really flew here. False = docked at once (debug jump). */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	bool bWithMotion = false;

	/** Server world time Arrival started. */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	double DockingStartServerTime = 0.0;

	/** Arrival length (the template's DockingTuning.DockingSeconds). */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	float DockingSeconds = 12.0f;

	/** "Gibby's Orbital Depot": the run's destination (from the mission template, set at MissionStart). */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	FString DestinationName;

	/** Bumped at every clamp clunk: every machine plays ClampClunkSound once per bump. */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	uint8 ClunkCount = 0;

	/** F7: the nav flies the docking (approach, turnaround, the docking station's back-in). No brake and no T+12; the
	 *  clunk, the depot and the unload follow the nav's OnDockLatched. */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	bool bBackInMode = false;

	/** F7: server time the latches caught (0 = not yet). The depot swap and the unload count from here. */
	UPROPERTY(BlueprintReadOnly, Category = "Arrival")
	double LatchServerTime = 0.0;
};

/**
 *  Arrival and docking (Docs/ArrivalUnload_Plan.md, stage 4a, Decision 2). Lives on AToTheMoonGameState.
 *
 *  Server:
 *   - Entering Arrival: the PA line to every player, then the docking timeline on a 0.1 s timer, times from the
 *     template's DockingTuning: the nose-ward brake (T+0.5 to T+7), the clamp clunk (T+8: one kick to every loose
 *     body, camera jolt), the exterior switches to the depot (T+9: ULaunchSequenceComponent::DockAtDepot) and the
 *     director moves on (T+12: AdvancePhase). Motion (brake, clunk) only if the ship really flew this mission; after a
 *     debug jump straight into Arrival the ship docks at once and the director still moves on at T+12.
 *   - Leaving Arrival early (MissionNext, MissionJump): the brake stops, the clunk is skipped, and the ship docks if the
 *     new phase comes after Arrival. Entering Cargo Unload, Shore Leave, Refuel or Payout undocked docks at once.
 *   - MissionStart: everything back (timeline stopped, brake stopped, destination name from the template).
 *   - DockNow (debug): from a lifted-off phase up to Arrival, docks at once (no motion) and jumps to the phase after
 *     Arrival.
 *  Clients: the replicated state drives the HUD line ("Arriving at ... in 0:31", "Docking T+3 s of 12 s",
 *  "Docked at ..."). The physics (brake, clunk) go through Arrival/ArrivalMotionBridge to physics-netcode's volume.
 */
UCLASS(ClassGroup = (Arrival), meta = (BlueprintSpawnableComponent))
class UArrivalSequenceComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UArrivalSequenceComponent();

	/** Finds the arrival sequence on the world's game state. Works on server and clients. */
	static UArrivalSequenceComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	const FArrivalNetState& GetNetState() const { return NetState; }

	/** The run's destination ("Gibby's Orbital Depot"). */
	FString GetDestinationName() const;

	/** Seconds since Arrival started (server clock), 0 when not docking. */
	float GetDockingElapsedSeconds() const;

	/**
	 *  The HUD's arrival line, "" when there is none: "Arriving at <dest> in 0:31" during Cruise / In-flight Events
	 *  (when every phase until Arrival moves on by itself), "Docking T+3 s of 12 s" during the docking timeline,
	 *  "Docked at <dest>" once docked (Arrival to Payout).
	 */
	static FString BuildArrivalLine(const UObject* WorldContextObject);

	/** Seconds until Arrival starts if every phase until then moves on by itself; negative = unknown. */
	static float GetSecondsUntilArrival(const UObject* WorldContextObject);

	/** Lines for ArrivalStatus. */
	void GetDebugLines(TArray<FString>& OutLines) const;

	// ---- Server only ----

	/** DockNow: docks at once and jumps to the phase after Arrival. False with a reason if it can't. */
	bool DebugDockNow(FString& OutMessage);

	/** F7: the berth was refused (UDockingControlComponent). Stops the timeline without docking; Payout follows. */
	void ServerAbortForRefusal();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 *  The docking clamps closing (every machine, once per clunk). There is no Blueprint game state to set it on, so the
	 *  default is /Game/Audio/SFX/SFX_ClampClunk (ConstructorHelpers; /Game/Audio is in DirectoriesToAlwaysCook).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrival|Sound")
	TObjectPtr<class USoundBase> ClampClunkSound;

private:

	bool HasServerAuthority() const;
	double GetNow() const;
	EMissionPhase GetCurrentPhase() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	/** Server: Arrival began (PA, timeline or dock at once). */
	void StartDocking();

	/** Server: the 0.1 s timeline step. */
	void TickDocking();

	/** Server: stops the timeline (and the brake if it runs). bDock docks the ship (leaving Arrival forward). */
	void StopDocking(bool bDock, const TCHAR* Why);

	/** Server: the clamp clunk (kick every loose body, camera jolt). */
	void DoClunk();

	/** Server: docks the ship (launch sequence). Never after a berth refusal. */
	void DockShip(const TCHAR* Why);

	/** F7, server: the nav's latch (the clunk now, the depot swap and the unload after). */
	UFUNCTION()
	void HandleDockLatched();

	/** F7, server: the timeline step in back-in mode. */
	void TickBackIn(float Elapsed);

	/** F7: the nav is flying a docking (its dock phase is past None). */
	bool IsNavDocking() const;

	/** Server: the run type's mission template (null = built-in defaults). */
	const UMissionTemplate* FindTemplate(EMissionRunType RunType) const;
	EMissionRunType GetCurrentRunType() const;

	/** Server: the docking tuning and destination from the mission template (or the defaults). */
	FDockingTuning GetDockingTuning(EMissionRunType RunType) const;
	FString GetTemplateDestinationName(EMissionRunType RunType) const;

	/** Server: sends one line to every player's console / chat. */
	void TellAllPlayers(const FString& Message) const;

	void ReplicateNow();

	/** Cargo Unload, Shore Leave, Refuel, Payout: the ship is docked at the destination. */
	static bool IsAfterArrivalPhase(EMissionPhase Phase);

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FArrivalNetState NetState;

	UFUNCTION()
	void OnRep_NetState();

	/** Any side: the clunk sound at the ship. */
	void PlayClunkSound() const;

	/** ClunkCount this machine last played (seeded at BeginPlay). */
	int32 ShownClunkCount = 0;

	/** Server: the timeline's events done this docking. */
	bool bBrakeStarted = false;
	bool bBrakeRunning = false;
	bool bClunkDone = false;
	bool bDockDone = false;

	/** Server: the tuning this docking runs with (read at Arrival). */
	FDockingTuning ActiveTuning;

	FTimerHandle DockingTimerHandle;
};
