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
	StrayHold
};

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

	/** Bumped for each PA line; LastPA says which (0 = reset by MissionStart, silent). */
	UPROPERTY()
	uint8 PACount = 0;

	UPROPERTY()
	EGibbyGroundPA LastPA = EGibbyGroundPA::None;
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

	/** Every machine: the PA line (once per counter) and the lamps. */
	void PlayCues();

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

	// ---- Every machine ----

	FTimerHandle BlinkTimerHandle;
	uint8 ShownPACount = 0;
	bool bStopBarGathered = false;
	double LastStopBarGatherTime = -1000.0;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> StopBarRed;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> StopBarGreen;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> StopBarBlink;
};
