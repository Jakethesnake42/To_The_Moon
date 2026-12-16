// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "HoldDoorControl.generated.h"

class AHoldDoor;

/** What a door control does. */
UENUM(BlueprintType)
enum class EHoldDoorControlRole : uint8
{
	/** Instant: shuts an open door, opens a shut one. Refused while latched. Put one on each face of the bulkhead. */
	DoorButton,
	/** Hold (LatchHoldSeconds): throws the latch on a fully shut door, or frees it. */
	LatchLever
};

/**
 *  A button or lever that drives an AHoldDoor (set Door on the placed instance). Usable in any phase: shutting and
 *  latching the door in flight is the fix for an unlatched door (stage 3d).
 *
 *  Server: validates and changes the door's state; refusals ("[Ship] Unlatch first", "shut the door first") go to the
 *          player's console. Clients: the latch lever handle follows the door's replicated latch (MovingActiveRotation
 *          when latched); a door button cap sinks while pressed.
 *  Meshes: door button = SM_Ctrl_Button_Base + a cap; latch lever = SM_Ctrl_Lever_Base + SM_Ctrl_Lever_Handle.
 */
UCLASS()
class AHoldDoorControl : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AHoldDoorControl();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	AHoldDoor* GetDoor() const { return Door; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool IsMovingPartActive() const override;

	/** The door this control drives (pick the placed AHoldDoor). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Door Control")
	TObjectPtr<AHoldDoor> Door;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door Control")
	EHoldDoorControlRole ControlRole = EHoldDoorControlRole::DoorButton;

	/** Seconds Use is held to throw or free the latch. Tuning (spec: 1.5 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door Control", meta = (ClampMin = "0", Units = "Seconds"))
	float LatchHoldSeconds = 1.5f;

private:

	void HandleDoorStateChanged(AHoldDoor* ChangedDoor);

	FDelegateHandle DoorChangedHandle;
};
