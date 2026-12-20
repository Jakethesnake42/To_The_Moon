// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Mission/MissionTypes.h"
#include "GibbyGroundComponent.generated.h"

class UStaticMeshComponent;

/** Which Gibby Ground / Gibby PA line the last announcement was (replicated with a counter, so every machine plays it once). */
UENUM()
enum class EGibbyGroundPA : uint8
{
	None,
	/** "Cleared for takeoff" on the cockpit radio (cockpit only). */
	Clearance,
	/** Crossed the bar without clearance. */
	Incursion,
	/** First wheel on the grass. */
	Mowed,
	/** An edge post knocked over. */
	Furniture,
	/** The nav's stray hold stopped her far off the line (Gibby on the cabin PA). */
	StrayHold,
	/** The nav's backstop cleared the takeoff itself (AUTO forced after a long wait): Gibby Ground catches up, whole crew. */
	ClearanceBackstop,
	/** E4: the throttle up on the runway (Gibby Ground's send-off). */
	RollStarted,
	/** E4: the wheels leave the runway (Gibby on the cabin PA). */
	LiftOff,
	/** E4: the gear clunks up (Gibby on the cabin PA). */
	GearUp,
	/** E4: the stall warning in the climb (cockpit only). */
	Stall,
	/** E3 editor round: AUTO overran the hold-short bar (CrossedHoldShort index 2): no fee, a mild word. */
	Overrun
};

/** How many recent PA lines the replicated ring keeps (lines a client missed in one update are played in order). */
static constexpr int32 GibbyGroundPARingSize = 4;

/** Gibby Ground's replicated state (Earth launch E3). */
USTRUCT()
struct FGibbyGroundNetState
{
	GENERATED_BODY()

	/** Gibby Ground cleared the takeoff this taxi (the stop bar goes green). */
	UPROPERTY()
	bool bCleared = false;

	/** The ship crossed the bar without clearance this run. */
	UPROPERTY()
	bool bIncursion = false;

	/** The newest PA line's sequence number (0 = none yet; never reset, wraps 255 -> 1). Line N is RecentPA[N % ring size]. */
	UPROPERTY()
	uint8 PASeq = 0;

	UPROPERTY()
	EGibbyGroundPA RecentPA[GibbyGroundPARingSize] = { EGibbyGroundPA::None, EGibbyGroundPA::None, EGibbyGroundPA::None, EGibbyGroundPA::None };

	/** True from the server's BeginPlay, so a joiner's first update always fires OnRep (its PA baseline). */
	UPROPERTY()
	bool bServerLive = false;
};

/**
 *  Earth launch E3: Gibby Ground, the Gibby Field tower (Docs/EarthLaunch_Plan.md, "Hold short and the clearance", "Taxi",
 *  "Taxiway edges"). Lives on AToTheMoonGameState.
 *
 *  Server: listens to the nav's OnTaxiEvent. Stopped at the hold-short bar: clears the takeoff ClearanceDelay seconds
 *  later (UShipNavComponent::SetTakeoffClearance, the radio line). Crossing the bar uncleared: "Runway incursion" fee and
 *  a scolding. First wheel on the grass: "Mowed the infield" once. An edge post: "Runway furniture" per post, capped.
 *  Polls the nav's stray hold (Gibby explains on the cabin PA). Fees from the run's template (FPreflightConsequenceFees),
 *  category Other, phase Launch.
 *  Every machine (cosmetic, from the replicated state): the PA lines (the clearance only for players in the cockpit or
 *  in a flight-deck seat), the stop bar lamps (SM_Field_StopBar red until cleared, SM_Field_StopBar_Clear green after,
 *  SM_Field_StopBar_SignLamps blinking while red; or actors tagged StopBarRed / StopBarGreen / StopBarBlink).
 */
UCLASS(ClassGroup = (Preflight), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UGibbyGroundComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UGibbyGroundComponent();

	/** The component on the world's game state, or null. Any side. */
	static UGibbyGroundComponent* Get(const UObject* WorldContextObject);

	/** Server: clearance, incursion, mowed, posts and the PA cooldowns back to a fresh run (MissionStart, and the launch
	 *  sequence on a debug jump back to Boarding or Pre-flight). The PA ring and its sequence carry on. */
	void ServerResetRun();

	/** Any side: Gibby Ground cleared the takeoff this taxi. */
	bool IsCleared() const { return NetState.bCleared; }

	/** Any side: the crew crossed the bar without clearance this run. */
	bool HadIncursion() const { return NetState.bIncursion; }

	/** Debug lines (TaxiStatus / LaunchStatus): the replicated state, plus the pending clearance on the server. */
	void GetDebugStatusLines(TArray<FString>& OutLines) const;

	/** Server (debug TaxiClear): clear the takeoff now. False (with OutMessage) when there is no taxi. */
	bool DebugClearNow(FString& OutMessage);

	// ---- Tuning (placeholders; Docs/EarthLaunch_Plan.md) ----

	/** Gibby Ground clears the ship this long after it stops at the bar (a random time in the range, s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gibby Ground", meta = (ClampMin = "0", Units = "Seconds"))
	float ClearanceDelayMinSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gibby Ground", meta = (ClampMin = "0", Units = "Seconds"))
	float ClearanceDelayMaxSeconds = 8.0f;

	/** The cockpit radio is heard within this of a flight-deck seat (cm), and always by the seated pilot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gibby Ground", meta = (ClampMin = "0", Units = "Centimeters"))
	float CockpitRadioRadiusCm = 600.0f;

	/** The stop bar's sign lamps blink at this period while the bar is red (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gibby Ground", meta = (ClampMin = "0.1", Units = "Seconds"))
	float SignLampBlinkSeconds = 0.8f;

	/** The stray hold's PA line plays at most this often (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gibby Ground", meta = (ClampMin = "0", Units = "Seconds"))
	float StrayHoldPACooldownSeconds = 30.0f;

	/** The stall warning line plays at most this often (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gibby Ground", meta = (ClampMin = "0", Units = "Seconds"))
	float StallPACooldownSeconds = 10.0f;

	/** How long each PA line stays up (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gibby Ground", meta = (ClampMin = "1", Units = "Seconds"))
	float PASeconds = 6.0f;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	bool HasServerAuthority() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandleTaxiEvent(ETaxiEvent Event, int32 Index);

	/** Server: the clearance timer fired. */
	void GiveClearance(const TCHAR* Why);

	/** Server, 2 Hz: the stray hold, and binding to the nav if it came late. */
	void ServerPoll();

	void ChargeTaxiFee(const FText& Reason, int32 Amount);
	void PlayPA(EGibbyGroundPA Line);
	void MarkChanged();

	UFUNCTION()
	void OnRep_NetState();

	/** Every machine: the PA lines this machine has not played yet (in order) and the lamps. */
	void PlayCues();

	/** Every machine: the next queued line (one at a time, PAQueueGapSeconds apart, so two lines in one update both show). */
	void PlayNextQueuedLine();
	void PlayOneLine(EGibbyGroundPA Line);

	/** Every machine: the stop bar meshes (found once), and the blink. */
	void GatherStopBar();
	void ApplyStopBar();
	bool CanHearCockpitRadio() const;

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FGibbyGroundNetState NetState;

	// ---- Server ----

	FTimerHandle ClearanceTimerHandle;
	FTimerHandle PollTimerHandle;
	bool bTaxiEventBound = false;
	bool bMowedCharged = false;
	int32 PostsCharged = 0;
	int32 LastStrayHoldCount = 0;
	double LastStrayPATime = -1000.0;
	double LastStallPATime = -1000.0;

	// ---- Every machine ----

	FTimerHandle BlinkTimerHandle;
	uint8 ShownPASeq = 0;

	/** This machine has its PA baseline (the server and host at once; a client at its first update): older lines are
	 *  never played. */
	bool bPABaselineTaken = false;

	/** Lines waiting to be shown on this machine, oldest first. */
	TArray<EGibbyGroundPA> QueuedPA;
	FTimerHandle PAQueueTimerHandle;
	bool bStopBarGathered = false;
	double LastStopBarGatherTime = -1000.0;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> StopBarRed;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> StopBarGreen;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> StopBarBlink;
};
