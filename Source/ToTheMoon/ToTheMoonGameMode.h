// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Mission/MissionTypes.h"
#include "ToTheMoonGameMode.generated.h"

class UMissionTemplate;
class UMissionDirectorComponent;

/**
 *  Server-only game mode. Sets the game state (which holds the mission director) and the HUD,
 *  and picks the mission template for a run type.
 */
UCLASS(abstract)
class AToTheMoonGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AToTheMoonGameMode();

	virtual void StartPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/** Stage 17 V3.6: a player on this mission's dead list spectates at once with no pawn; everyone else as usual. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	/** Stage 17 V3: spectators and the dead list never restart through ServerRestartPlayer (UCrewLossSubsystem). */
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;

	/** Server: starts a mission of this run type with its template (or the built-in fallback). R2: bHangar holds in the
	 *  Hangar until the host opens the gate (CONTINUE and the auto-start pass ShouldUseHangar; the debug MissionStart
	 *  doesn't, unless "MissionStart <type> hangar"). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	bool StartMission(EMissionRunType RunType, bool bHangar = false);

	/** R2: the Hangar is on (ttm.SkipHangar 0, the default, and not an -unattended run). PIE scripts that use NextRun or the
	 *  auto-start set ttm.SkipHangar 1; headless -unattended runs skip it already. */
	static bool ShouldUseHangar();

	/** The template assigned for a run type, or null to use the built-in fallback. */
	const UMissionTemplate* FindMissionTemplate(EMissionRunType RunType) const;

	UMissionDirectorComponent* GetMissionDirector() const;

	/** After lift-off (in flight and docked at the depot, until MissionStart), new and respawning players start at the CrewQuarters point, never on the hidden home dock. */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override;

protected:

	/** Server, every join (PostLogin and seamless travel): the player's suit colour (F6d: the first free one in the join
	 *  order, or the colour they carried over if it is still free). */
	virtual void GenericPlayerInitialization(AController* C) override;

	/** Designer phase lists, one per run type. Run types without one use the built-in fallback. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<TObjectPtr<UMissionTemplate>> MissionTemplates;

	/** Start a mission automatically once the first player has a pawn, so pressing Play starts a run (only in a level
	 *  with a Ready button). The MissionStart command still restarts it (test scripts); a mission already started by
	 *  command is left alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bAutoStartMission = true;

	/** Pick the run type from the level: a passenger spawn point or departure board placed means Passenger, otherwise
	 *  Cargo. Off: AutoStartRunType. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (EditCondition = "bAutoStartMission"))
	bool bAutoStartRunTypeFromLevel = true;

	/** Run type for the automatic start when it is not picked from the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (EditCondition = "bAutoStartMission && !bAutoStartRunTypeFromLevel"))
	EMissionRunType AutoStartRunType = EMissionRunType::Cargo;

	/** Server: the run type the level asks for (see bAutoStartRunTypeFromLevel). */
	EMissionRunType PickAutoStartRunType() const;

private:

	/** Server: polls (4 Hz, from 1 s after StartPlay, up to AutoStartTimeoutSeconds) until a player has a pawn, then
	 *  starts the mission. The 1 s lets PIE clients log in first, so the crew size is right. */
	void TryAutoStartMission();

	/** Server, the tick after a join or leave (the player array is up to date by then): while Boarding and before any
	 *  crate, bag or passenger is aboard, the boarding timer follows the new crew size (solo x1.25), keeping the time
	 *  already elapsed. Once loading has started the timer stays as it is. */
	void RescaleBoardingTimerForCrew();

	/** Server, the tick after a leave: the last living crew member leaving starts the all-dead end
	 *  (UCrewLossSubsystem::ServerNoteLeave). */
	void NoteCrewLeaveNextTick(FString LeaverKey, FString LeaverName);
	FTimerHandle AutoStartTimer;
	double AutoStartBeganTime = 0.0;
	static constexpr double AutoStartTimeoutSeconds = 10.0;

	/** ChoosePlayerStart runs twice per join in one frame: the in-flight spawn line is logged once. */
	TWeakObjectPtr<AController> LastFlightSpawnLogController;
	uint64 LastFlightSpawnLogFrame = 0;
};
