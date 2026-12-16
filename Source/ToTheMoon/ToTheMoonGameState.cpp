// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonGameState.h"
#include "Mission/MissionDirectorComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/LaunchSequenceComponent.h"

AToTheMoonGameState::AToTheMoonGameState()
{
	MissionDirector = CreateDefaultSubobject<UMissionDirectorComponent>(TEXT("MissionDirector"));
	CargoManifest = CreateDefaultSubobject<UCargoManifestComponent>(TEXT("CargoManifest"));
	PreflightChecklist = CreateDefaultSubobject<UPreflightChecklistComponent>(TEXT("PreflightChecklist"));
	LaunchSequence = CreateDefaultSubobject<ULaunchSequenceComponent>(TEXT("LaunchSequence"));
}
