// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/ShipRumbleCameraShake.h"

UShipRumbleShakePattern::UShipRumbleShakePattern(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UShipRumbleShakePattern::GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const
{
	// Runs until AShipInteriorVolume stops it; the volume fades it through ShakeScale
	OutInfo.Duration = FCameraShakeDuration::Infinite();
	OutInfo.BlendIn = 0.f;
	OutInfo.BlendOut = 0.f;
}

void UShipRumbleShakePattern::StartShakePatternImpl(const FCameraShakePatternStartParams& Params)
{
	Time = 0.f;
	Seed = FMath::FRandRange(0.f, 100.f);
	bStopped = false;
}

void UShipRumbleShakePattern::UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult)
{
	Time += Params.DeltaTime;
	const float T = Time * Frequency + Seed;

	// Six decorrelated 1D noise channels (offsets keep them apart). The base class scales the result by ShakeScale.
	auto Noise = [T](float Offset) { return FMath::PerlinNoise1D(T + Offset); };
	OutResult.Rotation = FRotator(
		Noise(11.3f) * RotationAmplitudeDeg.X,
		Noise(37.1f) * RotationAmplitudeDeg.Y,
		Noise(53.7f) * RotationAmplitudeDeg.Z);
	OutResult.Location = FVector(
		Noise(71.9f) * LocationAmplitudeCm.X,
		Noise(89.3f) * LocationAmplitudeCm.Y,
		Noise(97.7f) * LocationAmplitudeCm.Z);
}

bool UShipRumbleShakePattern::IsFinishedImpl() const
{
	return bStopped;
}

void UShipRumbleShakePattern::StopShakePatternImpl(const FCameraShakePatternStopParams& Params)
{
	bStopped = true;
}

UShipRumbleCameraShake::UShipRumbleCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = false;
	SetRootShakePattern(CreateDefaultSubobject<UShipRumbleShakePattern>(TEXT("RumblePattern")));
}
