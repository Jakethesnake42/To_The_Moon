// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ToTheMoonGameState.generated.h"

class UMissionDirectorComponent;

/**
 *  Replicated game state shared by the whole crew.
 *  Owns the mission director (server-owned phase state machine, replicated to every client).
 */
UCLASS()
class AToTheMoonGameState : public AGameStateBase
{
	GENERATED_BODY()

public:

	AToTheMoonGameState();

	/** The mission director. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Mission")
	UMissionDirectorComponent* GetMissionDirector() const { return MissionDirector; }

private:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMissionDirectorComponent> MissionDirector;
};
