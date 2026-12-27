// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonGameMode.h"
#include "ToTheMoonGameState.h"
#include "ToTheMoonHUD.h"
#include "ToTheMoonPlayerState.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Mission/DispatchConsole.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Passengers/PassengerPoints.h"
#include "Passengers/CabinSigns.h"
#include "Cargo/LaunchReadyButton.h"
#include "Cargo/CargoManifestComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Vitals/CrewSpectate.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

namespace TTMGameModeHangarLocal
{
	TAutoConsoleVariable<int32> CVarSkipHangar(TEXT("ttm.SkipHangar"), 0,
		TEXT("R2: 1 skips the Hangar everywhere (CONTINUE, NextRun and the auto-start go straight to Boarding). For test scripts."));
}

AToTheMoonGameMode::AToTheMoonGameMode()
{
	GameStateClass = AToTheMoonGameState::StaticClass();
	HUDClass = AToTheMoonHUD::StaticClass();
	PlayerStateClass = AToTheMoonPlayerState::StaticClass();
}

void AToTheMoonGameMode::GenericPlayerInitialization(AController* C)
{
	// Before the pawn spawns (HandleStartingNewPlayer runs after this), so the first look is already the right colour
	if (AToTheMoonPlayerState* State = C ? C->GetPlayerState<AToTheMoonPlayerState>() : nullptr)
	{
		State->ServerAssignJoinColour();
	}
	Super::GenericPlayerInitialization(C);
}

void AToTheMoonGameMode::StartPlay()
{
	Super::StartPlay();

	if (bAutoStartMission)
	{
		// Wait for the first player's pawn (the listen host spawns around StartPlay), then start
		AutoStartBeganTime = GetWorld()->GetTimeSeconds();
		GetWorldTimerManager().SetTimer(AutoStartTimer, this, &AToTheMoonGameMode::TryAutoStartMission, 0.25f, true, 1.0f);
	}
}

void AToTheMoonGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (GetWorld())
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AToTheMoonGameMode::RescaleBoardingTimerForCrew);
	}
}

void AToTheMoonGameMode::Logout(AController* Exiting)
{
	// Who left, taken now: the player state is gone by the next tick
	FString LeaverKey;
	FString LeaverName;
	if (Exiting && Exiting->PlayerState)
	{
		LeaverKey = UCrewLossSubsystem::GetPlayerKey(Exiting->PlayerState);
		LeaverName = Exiting->PlayerState->GetPlayerName();
	}
	Super::Logout(Exiting);
	// The leaving player's state leaves the player array after Logout: count next tick (no world during teardown)
	if (GetWorld())
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AToTheMoonGameMode::RescaleBoardingTimerForCrew);
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &AToTheMoonGameMode::NoteCrewLeaveNextTick,
			LeaverKey, LeaverName));
	}
}

void AToTheMoonGameMode::NoteCrewLeaveNextTick(FString LeaverKey, FString LeaverName)
{
	if (UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(this))
	{
		Loss->ServerNoteLeave(LeaverKey, LeaverName);
	}
}

bool AToTheMoonGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	// Stage 17 V3 (review): a spectator or anyone on the dead list stays dead until MissionStart (no ServerRestartPlayer
	// from a rejoined client). MissionStart and a debug Revive call RestartPlayer directly, past this check.
	if (const UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(this); Loss && Loss->IsBarredFromRestart(Player))
	{
		return false;
	}
	return Super::PlayerCanRestart_Implementation(Player);
}

void AToTheMoonGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(this);
	if (Loss && Loss->ServerHandleJoin(NewPlayer))
	{
		// Dead this mission: spectating with no pawn (no RestartPlayer)
		return;
	}
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}

void AToTheMoonGameMode::RescaleBoardingTimerForCrew()
{
	UMissionDirectorComponent* Director = GetMissionDirector();
	if (!Director || !Director->IsMissionActive() || Director->GetCurrentPhase() != EMissionPhase::Boarding)
	{
		return;
	}
	// Loading has started: the crew has been working to this clock, so it stays
	if (const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(this))
	{
		for (const FCargoManifestEntry& Entry : Cargo->GetManifest().Entries)
		{
			if (Entry.bAboard || Entry.bInHold)
			{
				return;
			}
		}
	}
	if (const UPassengerManifestComponent* Pax = UPassengerManifestComponent::Get(this))
	{
		for (const FPassengerManifestEntry& Entry : Pax->GetManifest().Entries)
		{
			if (Entry.bAboard)
			{
				return;
			}
		}
	}
	Director->RescaleTimerForCrewSize();
}

void AToTheMoonGameMode::TryAutoStartMission()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const UMissionDirectorComponent* Director = GetMissionDirector();
	if (Director && (Director->IsMissionActive() || Director->IsInHangar()))
	{
		// Someone typed MissionStart first (R2: a Hangar hold counts): leave their mission alone
		GetWorldTimerManager().ClearTimer(AutoStartTimer);
		return;
	}

	bool bHavePawn = false;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get(); PC && PC->GetPawn())
		{
			bHavePawn = true;
			break;
		}
	}
	const bool bTimedOut = World->GetTimeSeconds() - AutoStartBeganTime >= AutoStartTimeoutSeconds;
	if (!bHavePawn && !bTimedOut)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(AutoStartTimer);
	if (!TActorIterator<ALaunchReadyButton>(World))
	{
		// Not a mission level (no Ready button: the template map, the test console runner): no run
		UE_LOG(LogMission, Log, TEXT("Auto-start skipped: no Ready button in this level. Type MissionStart to start a run."));
		return;
	}
	const EMissionRunType RunType = PickAutoStartRunType();
	UE_LOG(LogMission, Log, TEXT("Auto-start: %s run (%s)%s."), *UEnum::GetDisplayValueAsText(RunType).ToString(),
		bAutoStartRunTypeFromLevel ? TEXT("picked from the level") : TEXT("game mode setting"),
		bHavePawn ? TEXT("") : TEXT(", no player pawn after 10 s"));
	// R2: a session's first run opens in the Hangar too, so a crew can shop first (ttm.SkipHangar 1 skips it)
	StartMission(RunType, ShouldUseHangar());
}

EMissionRunType AToTheMoonGameMode::PickAutoStartRunType() const
{
	// Switch-on S3 (Docs/SwitchOn_Plan.md 6.4): in a level with the Dispatch Console, a session's first Hangar opens on
	// the newest key the company has unlocked (a fresh company: FREIGHT); CONTINUE keeps the last run's. -unattended and
	// ttm.SkipHangar 1 (no Hangar) keep the level rule below, so the headless suites are unchanged.
	if (ShouldUseHangar())
	{
		EMissionRunType Picked = EMissionRunType::Cargo;
		if (ADispatchConsole::PickSessionStartRunType(this, Picked))
		{
			return Picked;
		}
	}
	if (!bAutoStartRunTypeFromLevel)
	{
		return AutoStartRunType;
	}
	UWorld* World = GetWorld();
	if (World)
	{
		// The passenger level places spawn points and a departure board; the cargo levels place neither
		if (TActorIterator<APassengerSpawnPoint>(World) || TActorIterator<ADepartureBoard>(World))
		{
			return EMissionRunType::Passenger;
		}
	}
	return EMissionRunType::Cargo;
}

bool AToTheMoonGameMode::ShouldUseHangar()
{
	// [Claude, 25 Dec 2026] unattended runs (the headless suites: -unattended) skip it too, so every existing test that
	// relies on the auto-start or NextRun reaches Boarding as before; ttm.WishBookTest enters the Hangar itself
	return TTMGameModeHangarLocal::CVarSkipHangar.GetValueOnGameThread() == 0 && !FApp::IsUnattended();
}

bool AToTheMoonGameMode::StartMission(EMissionRunType RunType, bool bHangar)
{
	UMissionDirectorComponent* Director = GetMissionDirector();
	if (!Director)
	{
		UE_LOG(LogMission, Error, TEXT("StartMission: no mission director. Is the game state class AToTheMoonGameState (check the game mode Blueprint)?"));
		return false;
	}

	return Director->StartMission(RunType, FindMissionTemplate(RunType), bHangar);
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
				// The same spot serves a join after lift-off and a dead player's new pawn at MissionStart (stage 17 V3)
				const UMissionDirectorComponent* Director = GetMissionDirector();
				const bool bMissionStartRespawn = Director && Director->IsMissionActive() && Director->GetCurrentPhase() == EMissionPhase::Boarding;
				UE_LOG(LogPreflight, Log, TEXT("%s %s: starting at crew quarters (%s)."), *GetNameSafe(Player),
					bMissionStartRespawn ? TEXT("respawns at MissionStart") : TEXT("joins after lift-off"), *CrewQuarters->GetName());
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
