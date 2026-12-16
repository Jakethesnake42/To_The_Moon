// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "AutopilotButton.generated.h"

class USoundBase;
class UStaticMesh;

/**
 *  The AUTO button on the flight deck (Docs/ShipFlightDamage_Plan.md section 1 and "F1 API"; Docs/Art/FlightDeck_Brief.md
 *  section 5). Instant Use toggles the autopilot; anyone may press it (the pilot from the seat, crew standing beside it).
 *  Turning AUTO off is refused during launch and docking (AUTO is forced there): the presser gets a [Ship] message.
 *
 *  Server:  UShipNavComponent::SetAutopilot (the nav state owns AUTO; nothing replicates on this actor but the press).
 *  Every machine: polls the nav's smoothed AUTO state; the cap shows _On (lit, Go Green on MI_Palette_Lamp) and latches
 *  LatchDepthCm in while AUTO is on, _Off (Hull Cream) otherwise; a press dips PressDepthCm; a click when AUTO changes.
 *  Meshes: BaseMesh = SM_FlightDeck_AutoBase, MovingMesh = the cap (soft defaults, skipped until imported). Place the
 *  actor on the console's Auto socket (panel frame: +Z out of the panel, +X up it).
 */
UCLASS()
class TOTHEMOON_API AAutopilotButton : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AAutopilotButton();

	virtual void OnConstruction(const FTransform& Transform) override;

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The cap is placed by this class (pressed dip, latched sink), not by the base's two-pose rule. */
	virtual bool IsMovingPartActive() const override { return false; }
	virtual void OnPressedChanged() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Art")
	TSoftObjectPtr<UStaticMesh> BaseMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Art")
	TSoftObjectPtr<UStaticMesh> CapOffMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Art")
	TSoftObjectPtr<UStaticMesh> CapOnMeshAsset;

	/** The cap sinks along its local -Z: this far while someone presses it (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control", meta = (ClampMin = "0", Units = "Centimeters"))
	float PressDepthCm = 1.5f;

	/** ...and this far, latched, while AUTO is on (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control", meta = (ClampMin = "0", Units = "Centimeters"))
	float LatchDepthCm = 1.0f;

	/** Click when AUTO changes (every machine). Default /Game/Audio/SFX/SFX_ButtonPress (placeholder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Sound")
	TObjectPtr<USoundBase> ClickSound;

private:

	void ApplyMeshes();
	void PollAutopilot();
	void ApplyCap();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedCapOff;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedCapOn;

	FTimerHandle PollTimerHandle;
	FVector CapRestLocation = FVector::ZeroVector;
	bool bCapRestRecorded = false;
	bool bShownAuto = true;
	bool bShownSeen = false;
};
