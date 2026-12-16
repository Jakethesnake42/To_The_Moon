// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "GyroToggle.generated.h"

/**
 *  The gyro stabiliser toggle on the cockpit console (checklist item GYRO). Instant Use flips it, in any phase.
 *  Truth: the toggle is on. Starts off; MissionStart turns it off.
 *
 *  Server: flips bOn. Clients: the arm (Moving Mesh) follows the replicated state (MovingActiveRotation when on).
 *  Meshes: Base Mesh = SM_Ctrl_Toggle_Base, Moving Mesh = SM_Ctrl_Toggle_Arm.
 */
UCLASS()
class AGyroToggle : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AGyroToggle();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;
	virtual bool GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const override;
	virtual void DebugMakeTrue(TArray<FString>& OutLines) override;

	/** Any side: the gyro is on (replicated). Stage 3d reads it for the launch shake (off = rough ride). */
	bool IsOn() const { return bOn; }

	/** Server: switches the gyro. */
	void SetOn(bool bNewOn);

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsMovingPartActive() const override { return bOn; }

private:

	UFUNCTION()
	void OnRep_On();

	UPROPERTY(ReplicatedUsing = OnRep_On)
	bool bOn = false;
};
