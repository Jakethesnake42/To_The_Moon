// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonGameMode.h"
#include "ToTheMoonGameState.h"
#include "ToTheMoonHUD.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightTypes.h"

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

AActor* AToTheMoonGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (ULaunchSequenceComponent::IsShipInFlight(this))
	{
		// The engine asks twice per join (login, then the first spawn) in the same frame: log once
		const bool bAlreadyLogged = LastFlightSpawnLogController.Get() == Player && LastFlightSpawnLogFrame == GFrameCounter;
		LastFlightSpawnLogController = Player;
		LastFlightSpawnLogFrame = GFrameCounter;

		if (AActor* CrewQuarters = ULaunchSequenceComponent::FindCrewQuarters(this))
		{
			if (!bAlreadyLogged)
			{
				UE_LOG(LogPreflight, Log, TEXT("%s joins after lift-off: starting at crew quarters (%s)."), *GetNameSafe(Player), *CrewQuarters->GetName());
			}
			return CrewQuarters;
		}
		if (!bAlreadyLogged)
		{
			UE_LOG(LogPreflight, Warning, TEXT("%s joins after lift-off but no actor is tagged %s: using a normal player start (on the hidden home dock)."),
				*GetNameSafe(Player), *ULaunchSequenceComponent::CrewQuartersTag.ToString());
		}
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

bool AToTheMoonGameMode::ShouldSpawnAtStartSpot(AController* Player)
{
	// The remembered start spot is on the home dock; after lift-off (in flight or at the depot), pick again (crew quarters)
	if (ULaunchSequenceComponent::IsShipInFlight(this))
	{
		return false;
	}
	return Super::ShouldSpawnAtStartSpot(Player);
}
