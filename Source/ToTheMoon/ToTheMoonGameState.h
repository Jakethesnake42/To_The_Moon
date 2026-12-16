// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ToTheMoonGameState.generated.h"

class UMissionDirectorComponent;
class UCargoManifestComponent;
class UPreflightChecklistComponent;
class ULaunchSequenceComponent;
class UArrivalSequenceComponent;
class UCargoDeliveryComponent;

/**
 *  Replicated game state shared by the whole crew.
 *  Owns the mission director (server-owned phase state machine, replicated to every client)
 *  the cargo manifest (server-owned crate count for the mission, replicated to every client)
 *  the pre-flight checklist (server-owned signatures, snapshot and outcomes, replicated to every client)
 *  the launch sequence (server-run lift-off, consequences and exterior switch, replicated to every client)
 *  the arrival sequence (server-run docking timeline, replicated to every client)
 *  and the cargo delivery (server-run unload tally and delivery receipt, replicated to every client).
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

	/** The pre-flight checklist. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Preflight")
	UPreflightChecklistComponent* GetPreflightChecklist() const { return PreflightChecklist; }

	/** The launch sequence. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Preflight")
	ULaunchSequenceComponent* GetLaunchSequence() const { return LaunchSequence; }

	/** The arrival (docking) sequence. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Arrival")
	UArrivalSequenceComponent* GetArrivalSequence() const { return ArrivalSequence; }

	/** The cargo delivery (unload tally and receipt). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Arrival")
	UCargoDeliveryComponent* GetCargoDelivery() const { return CargoDelivery; }

private:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMissionDirectorComponent> MissionDirector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCargoManifestComponent> CargoManifest;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preflight", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPreflightChecklistComponent> PreflightChecklist;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preflight", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULaunchSequenceComponent> LaunchSequence;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arrival", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UArrivalSequenceComponent> ArrivalSequence;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arrival", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCargoDeliveryComponent> CargoDelivery;
};
