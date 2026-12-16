// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "ShipRumbleCameraShake.generated.h"

/**
 *  Endless low-frequency noise for the ship rumble (launch shake, draft). Plays until stopped; its strength is the shake
 *  instance's ShakeScale, which AShipInteriorVolume sets every frame from the replicated shake state. Amplitudes below
 *  are at scale 1 (full main burn, gyro on).
 *
 *  Written here instead of using UPerlinNoiseCameraShakePattern because that class lives in the EngineCameras plugin
 *  (an extra module dependency for one effect).
 */
UCLASS()
class TOTHEMOON_API UShipRumbleShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()

public:
	UShipRumbleShakePattern(const FObjectInitializer& ObjectInitializer);

	/** Rotation amplitude at scale 1 (degrees): pitch, yaw, roll. */
	UPROPERTY(EditAnywhere, Category="Rumble")
	FVector RotationAmplitudeDeg = FVector(0.45f, 0.3f, 0.6f);

	/** Location amplitude at scale 1 (cm, camera space). */
	UPROPERTY(EditAnywhere, Category="Rumble")
	FVector LocationAmplitudeCm = FVector(0.5f, 0.8f, 0.8f);

	/** How fast the noise wobbles (Hz-ish). Higher = buzzier, lower = rolling. */
	UPROPERTY(EditAnywhere, Category="Rumble", meta=(ClampMin="0.1"))
	float Frequency = 9.f;

private:
	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override;
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override;
	virtual void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override;
	virtual void StopShakePatternImpl(const FCameraShakePatternStopParams& Params) override;

	float Time = 0.f;
	float Seed = 0.f;
	bool bStopped = false;
};

/** The ship rumble camera shake (cosmetic, local to each machine). See AShipInteriorVolume. */
UCLASS()
class TOTHEMOON_API UShipRumbleCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UShipRumbleCameraShake(const FObjectInitializer& ObjectInitializer);
};
