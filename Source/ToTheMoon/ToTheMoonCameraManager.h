// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "ToTheMoonCameraManager.generated.h"

/**
 *  Basic First Person camera manager.
 *  Limits min/max look pitch.
 *
 *  Ship felt motion (F2, physics-netcode; cosmetic, every machine with a local player):
 *  - Bank roll: inside the ship the view rolls a little against the cabin's gravity tilt
 *    (UShipNavComponent::GetCameraFeltRollDeg, from the replicated nav state), eased in. Only the final view; the
 *    control rotation and aim are untouched.
 *  - Custom gravity (the scripted full roll, debug NavRoll): the view turns with the character's gravity direction and
 *    look input is applied in the gravity frame, so "level" follows the floor round the cabin (the engine's player
 *    controller has no gravity support of its own).
 */
UCLASS()
class AToTheMoonCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:

	/** Constructor */
	AToTheMoonCameraManager();

	virtual void ProcessViewRotation(float DeltaTime, FRotator& OutViewRotation, FRotator& OutDeltaRot) override;

protected:

	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

private:

	/** Gravity direction of the last view update (zero = none yet), and whether it was a custom one. */
	FVector LastViewGravity = FVector::ZeroVector;
	bool bLastViewGravityCustom = false;

	/** Bank roll now (deg, eased). */
	float FeltRollDeg = 0.0f;
};
