// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxExposureModifier.h"

void UPillboxExposureModifier::ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
	PostProcessSettings = Settings;
	PostProcessBlendWeight = FMath::Clamp(Weight, 0.0f, 1.0f);
}
