// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Preflight/PreflightShipPart.h"
#include "HoldDoor.generated.h"

class USceneComponent;
class UStaticMeshComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FHoldDoorStateChangedSignature, class AHoldDoor* /*Door*/);

/** The door's replicated state. The leaf position is computed from it on every machine (no movement replication). */
USTRUCT()
struct FHoldDoorState
{
	GENERATED_BODY()

	/** Where the leaf is heading: true = shut, false = open. */
	UPROPERTY()
	bool bWantClosed = false;

	/** The latch is thrown (only possible on a fully shut door). */
	UPROPERTY()
	bool bLatched = false;

	/** Leaf position when the current move started (0 = open, 1 = shut). */
	UPROPERTY()
	float StartAlpha = 0.0f;

	/** Seconds a full open-to-shut travel takes for the current move (0 = jump). */
	UPROPERTY()
	float MoveSeconds = 0.0f;

	/** Server world time the current move started. */
	UPROPERTY()
	double MoveStartServerTime = 0.0;

	/** Bumped on every change, so a client sees a re-sent equal-looking state as new. */
	UPROPERTY()
	uint8 ChangeCount = 0;
};

/**
 *  The cargo door in the dock-end bulkhead (checklist item CARGO DOOR, Docs/PreflightChecks_Plan.md Decision 1).
 *  Not usable itself: AHoldDoorControl actors (two door buttons, one latch lever) drive it.
 *   - Door button: the leaf slides shut (CloseSeconds) or open (OpenSeconds); refused while latched ("Unlatch first").
 *   - Latch lever (hold): throws or frees the latch; throwing it is refused unless the door is fully shut.
 *   - PopOpen (stage 3d): unlatches and bangs the leaf open in PopOpenSeconds.
 *  Truth: fully shut AND latched. MissionStart puts it back open and unlatched (bStartsOpen).
 *
 *  Server: owns FHoldDoorState. All machines move the kinematic leaf from the replicated state and the server clock,
 *  so the leaf moves in step everywhere; on the server the moving leaf shoves crates in the doorway.
 *  Place the actor so LeafMesh sits shut in the bulkhead opening; OpenOffset is where it slides to (local cm).
 *  Mesh: Leaf Mesh = SM_Hold_DoorLeaf.
 */
UCLASS()
class AHoldDoor : public AActor, public IPreflightShipPart
{
	GENERATED_BODY()

public:

	AHoldDoor();

	virtual void Tick(float DeltaSeconds) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;
	virtual bool GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const override;
	virtual void DebugMakeTrue(TArray<FString>& OutLines) override;

	// ---- Any side (replicated state) ----

	/** 0 = open, 1 = shut, from the replicated move and the server clock. */
	float GetClosedAlpha() const;

	bool IsFullyClosed() const { return DoorState.bWantClosed && GetClosedAlpha() >= 1.0f; }
	bool IsLatched() const { return DoorState.bLatched; }
	bool IsClosingOrClosed() const { return DoorState.bWantClosed; }

	/** Any side: fires when the replicated state changes (controls refresh their lever and prompts). */
	FHoldDoorStateChangedSignature OnDoorStateChanged;

	// ---- Server ----

	/** Door button: start shutting an open/opening door, or opening a shut/shutting one. Refused while latched. */
	bool ToggleDoor(FText& OutRefusal);

	/** Latch lever: throw (refused unless fully shut) or free the latch. */
	bool SetLatched(bool bNewLatched, FText& OutRefusal);

	/** Stage 3d: the latch gives and the door bangs open (unlatched, leaf fully open in Seconds; <= 0 = PopOpenSeconds). */
	void PopOpen(float Seconds = -1.0f);

	/** Shuts the door over CloseSecondsOverride (e.g. slower against the draft in stage 3d). Refused while latched. */
	bool StartClosing(float CloseSecondsOverride, FText& OutRefusal);

	/** World centre of the door opening (the leaf's shut position), for the draft in stage 3d. */
	FVector GetDoorwayCentre() const;

	/** Server (launch sequence): the draft is blowing through the doorway, so the door button shuts it in DraftCloseSeconds. */
	void SetAgainstDraft(bool bInAgainstDraft) { bAgainstDraft = bInAgainstDraft; }

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door")
	TObjectPtr<USceneComponent> Root;

	/** The sliding leaf (kinematic, blocks pawns and crates). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door")
	TObjectPtr<UStaticMeshComponent> LeafMesh;

	/** Where the leaf slides to when open, relative to its shut spot (local cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	FVector OpenOffset = FVector(0.0f, -190.0f, 0.0f);

	/** Seconds for the door button to slide the leaf shut. Tuning (spec: 1.5 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0", Units = "Seconds"))
	float CloseSeconds = 1.5f;

	/** Seconds for the door button to slide the leaf open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0", Units = "Seconds"))
	float OpenSeconds = 1.5f;

	/** Seconds for the door button to slide the leaf shut while the draft blows through the doorway (spec: 2 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0", Units = "Seconds"))
	float DraftCloseSeconds = 2.0f;

	/** Seconds for PopOpen to bang the leaf fully open (spec: 0.3 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0", Units = "Seconds"))
	float PopOpenSeconds = 0.3f;

	/** State at mission start (spec: open, so the crew can load). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	bool bStartsOpen = true;

private:

	UFUNCTION()
	void OnRep_DoorState();

	/** Server: starts a move toward bClose over FullTravelSeconds from where the leaf is now. */
	void StartMove(bool bClose, float FullTravelSeconds);

	/** Server: replicate and tell listeners. */
	void CommitState();

	/** Any side: puts the leaf where the state says and keeps ticking while it moves. */
	void ApplyLeaf();

	UPROPERTY(ReplicatedUsing = OnRep_DoorState)
	FHoldDoorState DoorState;

	FVector LeafShutLocation = FVector::ZeroVector;
	bool bLeafShutRecorded = false;

	/** Server: the draft blows through the doorway (set by the launch sequence). */
	bool bAgainstDraft = false;
};
