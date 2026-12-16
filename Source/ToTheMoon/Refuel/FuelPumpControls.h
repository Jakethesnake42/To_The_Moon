// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "FuelPumpControls.generated.h"

class USoundBase;

/**
 *  The depot pump's dead man's handle (Docs/RefuelPayout_Plan.md, Decision 3). Placed on the pump's front, tagged
 *  ShipExterior_Depot. Use is a continuous hold ("Pump"): full flow while anyone holds it (URefuelComponent reads
 *  IsHandleHeld). Usable only while the refuel is open. Holds end on release, reach, sight, unpossess or the close.
 *  Server: the holders (PressedCount). Clients: the lever pulls down (MovingActiveRotation) while held, a clank plays.
 *  Meshes: Base Mesh = SM_Ctrl_Lever_Base, Moving Mesh = SM_Ctrl_Lever_Handle.
 */
UCLASS()
class AFuelPumpHandle : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AFuelPumpHandle();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;

	/** Any side: someone is holding the handle (replicated). */
	bool IsHandleHeld() const { return IsPressed(); }

protected:

	virtual void OnPressedChanged() override;

	/** Played on every machine when the handle is pulled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump Handle")
	TObjectPtr<USoundBase> ClankSound;

private:

	bool bWasHeld = false;
};

/**
 *  The handle clip beside the pump handle (Decision 3): an instant Use toggle, "Clip the handle" / "Unclip the handle".
 *  Clipped and nobody holding the handle = half flow. The state is URefuelComponent's replicated bClipped (reset on
 *  MissionStart); the arm follows it on every machine (MovingActiveRotation). Usable only while the refuel is open.
 *  Meshes: Base Mesh = SM_Ctrl_Toggle_Base, Moving Mesh = SM_Ctrl_Toggle_Arm.
 */
UCLASS()
class AFuelPumpClip : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AFuelPumpClip();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual bool IsMovingPartActive() const override;

	/** Played on every machine when the clip flips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump Clip")
	TObjectPtr<USoundBase> ClickSound;

private:

	bool bShownClipped = false;
	bool bHaveShown = false;
};
