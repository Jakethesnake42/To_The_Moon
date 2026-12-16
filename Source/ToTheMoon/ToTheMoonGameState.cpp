// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonGameState.h"
#include "Mission/MissionDirectorComponent.h"
#include "Cargo/CargoManifestComponent.h"

AToTheMoonGameState::AToTheMoonGameState()
{
	MissionDirector = CreateDefaultSubobject<UMissionDirectorComponent>(TEXT("MissionDirector"));
	CargoManifest = CreateDefaultSubobject<UCargoManifestComponent>(TEXT("CargoManifest"));
}
