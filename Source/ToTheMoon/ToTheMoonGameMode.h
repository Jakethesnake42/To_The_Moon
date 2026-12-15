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

	/** Server: starts a mission of this run type with its template (or the built-in fallback). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Mission")
	bool StartMission(EMissionRunType RunType);

	/** The template assigned for a run type, or null to use the built-in fallback. */
	const UMissionTemplate* FindMissionTemplate(EMissionRunType RunType) const;

	UMissionDirectorComponent* GetMissionDirector() const;

protected:

	/** Designer phase lists, one per run type. Run types without one use the built-in fallback. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<TObjectPtr<UMissionTemplate>> MissionTemplates;

	/** Start a mission automatically when the match starts. Off by default so tests start it by command. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bAutoStartMission = false;

	/** Run type for the automatic start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (EditCondition = "bAutoStartMission"))
	EMissionRunType AutoStartRunType = EMissionRunType::Cargo;
};
