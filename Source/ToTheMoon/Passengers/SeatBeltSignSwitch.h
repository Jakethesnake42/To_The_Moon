// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "SeatBeltSignSwitch.generated.h"

class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  The cockpit SEAT BELT SIGN switch (Docs/PassengerRuns_Plan.md, stage 12). Instant Use flips it, any phase. The cabin
 *  sign follows it in Ticket Check, Cruise and In-flight Events (Boarding to Launch and Arrival light the sign whatever
 *  it says). On at MissionStart.
 *
 *  Server: the switch position lives on the passenger manifest (replicated, so the HUD, the signs and the passengers
 *  read one value). Every machine: the arm and the repeater lamp follow it; the click plays on every machine.
 *  Meshes: set Base Mesh = SM_Ctrl_Toggle_Base and Moving Mesh = SM_Ctrl_Toggle_Arm on the Blueprint, 0.6 cm out (Z);
 *  the plate (SM_Ctrl_SeatBeltPlate) and the repeater lens (SM_Ctrl_IndicatorLens_Off / _On) are defaults. Not a
 *  checklist item.
 */
UCLASS()
class ASeatBeltSignSwitch : public APreflightControlBase
{
	GENERATED_BODY()

public:

	ASeatBeltSignSwitch();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool IsMovingPartActive() const override;

	/** Click when the switch flips (every machine). Default /Game/Audio/SFX/SFX_ButtonPress (placeholder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Sound")
	TObjectPtr<USoundBase> FlipSound;

	/** SM_Ctrl_SeatBeltPlate under the toggle (default). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<UStaticMeshComponent> PlateMesh;

	/** The repeater lamp beside the switch: lit while the cabin sign is lit (the pilot can't see the cabin). Default
	 *  SM_Ctrl_IndicatorLens_Off / _On at the plate's RepeaterLens socket; empty meshes = no repeater. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<UStaticMeshComponent> RepeaterLamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<UStaticMesh> RepeaterOffMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<UStaticMesh> RepeaterOnMesh;

private:

	void HandleManifestChanged();
	void PollSign();

	FDelegateHandle ManifestChangedHandle;
	FTimerHandle PollTimerHandle;
	bool bShownOn = true;
	bool bShownSeen = false;
	bool bRepeaterLit = false;
};
