// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaPhysicsTypes.h"

const FEvaPhysicsTuning& UEvaPhysicsSettings::GetTuning()
{
	return GetDefault<UEvaPhysicsSettings>()->Tuning;
}

const FEvaJobPhysicsTuning& UEvaPhysicsSettings::GetJobTuning()
{
	return GetDefault<UEvaPhysicsSettings>()->JobTuning;
}
