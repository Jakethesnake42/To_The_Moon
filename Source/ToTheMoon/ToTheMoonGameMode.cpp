// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonGameMode.h"
#include "ToTheMoonGameState.h"
#include "ToTheMoonHUD.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"

AToTheMoonGameMode::AToTheMoonGameMode()
{
	GameStateClass = AToTheMoonGameState::StaticClass();
	HUDClass = AToTheMoonHUD::StaticClass();
}

void AToTheMoonGameMode::StartPlay()
{
	Super::StartPlay();

	if (bAutoStartMission)
	{
		StartMission(AutoStartRunType);
	}
}

bool AToTheMoonGameMode::StartMission(EMissionRunType RunType)
{
	UMissionDirectorComponent* Director = GetMissionDirector();
	if (!Director)
	{
		UE_LOG(LogMission, Error, TEXT("StartMission: no mission director. Is the game state class AToTheMoonGameState (check the game mode Blueprint)?"));
		return false;
	}

	return Director->StartMission(RunType, FindMissionTemplate(RunType));
}

const UMissionTemplate* AToTheMoonGameMode::FindMissionTemplate(EMissionRunType RunType) const
{
	for (const UMissionTemplate* Template : MissionTemplates)
	{
		if (Template && Template->RunType == RunType)
		{
			return Template;
		}
	}
	return nullptr;
}

UMissionDirectorComponent* AToTheMoonGameMode::GetMissionDirector() const
{
	return UMissionDirectorComponent::Get(this);
}
