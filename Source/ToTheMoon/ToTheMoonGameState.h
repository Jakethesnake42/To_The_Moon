// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ToTheMoonGameState.generated.h"

class UMissionDirectorComponent;
class UCargoManifestComponent;

/**
 *  Replicated game state shared by the whole crew.
 *  Owns the mission director (server-owned phase state machine, replicated to every client)
 *  and the cargo manifest (server-owned crate count for the mission, replicated to every client).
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

	/** The cargo manifest. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Cargo")
	UCargoManifestComponent* GetCargoManifest() const { return CargoManifest; }

private:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMissionDirectorComponent> MissionDirector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCargoManifestComponent> CargoManifest;
};
