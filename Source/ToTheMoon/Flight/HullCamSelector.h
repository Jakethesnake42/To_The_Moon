// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "Flight/HullCamMount.h"
#include "HullCamSelector.generated.h"

class USoundBase;
class UStaticMesh;

/** The selector's replicated position, and a counter so every machine clunks once per turn (Docs/Gotchas.md one-shots). */
USTRUCT()
struct FHullCamSelectorState
{
	GENERATED_BODY()

	/** EHullCamChannel (0 AUTO .. 5 NOSE; never DOCK). */
	UPROPERTY()
	uint8 Channel = 0;

	/** Up by one on every turn (wraps; never reset). */
	UPROPERTY()
	uint8 TurnCount = 0;
};

/**
 *  F6d: the hull camera selector (Docs/Art/EVA_Brief.md section 23): a plate with a chicken-head knob beside the pilot's
 *  hull camera monitor. Instant Use (E) turns it to the next position: AUTO, 1 DOOR, 2 TAIL, 3 PORT, 4 STBD, 5 NOSE (F7a), AUTO...
 *  Anyone may turn it (it is on the pilot's side of the console).
 *
 *  Server: owns the position (FHullCamSelectorState, replicated).
 *  Every machine: turns the knob to its detent, plays SFX_HullCamChannel at the knob once per turn, and tells the monitor
 *  (AHullCamMonitor reads GetChannel and GetLocalTurnTime: the screen stays on for 20 s after a turn).
 *  Meshes: BaseMesh = SM_FlightDeck_HullCamPlate, MovingMesh = SM_FlightDeck_RadarKnob on the plate's Knob socket (soft,
 *  skipped until imported: a placeholder box and pointer).
 *  Placing: anywhere on the flight deck: at BeginPlay it moves onto the console's HullCamSelector socket (bSnapToConsole;
 *  Snap To Console in the editor does it while placing).
 */
UCLASS()
class TOTHEMOON_API AHullCamSelector : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AHullCamSelector();

	virtual void OnConstruction(const FTransform& Transform) override;

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** Editor: onto the console's HullCamSelector socket now. */
	UFUNCTION(CallInEditor, Category = "Control")
	void SnapToConsole();

	/** Any side: the knob position (replicated). */
	EHullCamChannel GetChannel() const { return static_cast<EHullCamChannel>(FMath::Min<uint8>(KnobState.Channel, TTMHullCam::ChannelCount - 1)); }

	/** Local: world time of the last turn this machine saw (-1000 if none). */
	double GetLocalTurnTime() const { return LocalTurnTime; }

	/** Any side: the first selector in the world, or null. */
	static AHullCamSelector* FindInWorld(const UObject* WorldContextObject);

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The pointer is placed by this class (a detent per position), not by the base's two-pose rule. */
	virtual bool IsMovingPartActive() const override { return false; }
	virtual void OnPressedChanged() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	bool bSnapToConsole = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Art")
	TSoftObjectPtr<UStaticMesh> PlateMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Art")
	TSoftObjectPtr<UStaticMesh> KnobMeshAsset;

	/** Pointer yaw about the plate's +Z per position (AUTO, 1 DOOR, 2 TAIL, 3 PORT, 4 STBD, 5 NOSE). The brief's Blender
	 *  detents +60, +30, 0, -30, -60 with the sign flipped for UE, as on the radar knob; F7a's 5 NOSE one more 30 deg step
	 *  (the plate needs a "5 NOSE" legend there). Check once in PIE. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	TArray<float> DetentYawDeg = { -60.0f, -30.0f, 0.0f, 30.0f, 60.0f, 90.0f };

	/** The clunk on every turn (every machine). Default SFX_HullCamChannel, else SFX_ButtonPress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Sound")
	TObjectPtr<USoundBase> ClickSound;

private:

	void ApplyMeshes();
	void ApplyKnob(bool bClickIfTurned);
	bool TrySnapToConsole();

	UFUNCTION()
	void OnRep_KnobState();

	UPROPERTY(ReplicatedUsing = OnRep_KnobState)
	FHullCamSelectorState KnobState;

	FRotator KnobRestRotation = FRotator::ZeroRotator;
	bool bKnobRestRecorded = false;
	uint8 ShownTurnCount = 0;
	double LocalTurnTime = -1000.0;
};
