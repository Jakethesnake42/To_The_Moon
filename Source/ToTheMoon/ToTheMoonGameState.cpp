// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonGameState.h"
#include "Mission/MissionDirectorComponent.h"

AToTheMoonGameState::AToTheMoonGameState()
{
	MissionDirector = CreateDefaultSubobject<UMissionDirectorComponent>(TEXT("MissionDirector"));
}
