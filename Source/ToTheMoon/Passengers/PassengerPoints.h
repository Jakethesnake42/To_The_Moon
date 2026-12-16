// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PassengerPoints.generated.h"

class APassengerCharacter;
class UArrowComponent;
class USceneComponent;
class UTextRenderComponent;

/**
 *  Where a passenger waits in the gate queue before boarding (Docs/PassengerRuns_Plan.md, stage 7). Place one per
 *  roster slot at the gate (QueueIndex 0 = first in line = P-01). With fewer points than passengers, the extras queue
 *  behind the last point. Level-only marker: not replicated, the server reads it at MissionStart.
 */
UCLASS()
class APassengerSpawnPoint : public AActor
{
	GENERATED_BODY()

public:

	APassengerSpawnPoint();

	/** Place in the gate queue (0 = first). Roster passenger N stands on the point with the N-th lowest index. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	int32 QueueIndex = 0;

	/** Passenger class spawned here (BP_PassengerCharacter). Empty = the template's, else the native placeholder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	TSubclassOf<APassengerCharacter> PassengerClass;

	/** Extra passengers (more roster than points) queue this far behind the last point, along its back (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers", meta = (ClampMin = "0", Units = "Centimeters"))
	float QueueSpacingCm = 100.0f;

private:

	UPROPERTY(VisibleAnywhere, Category = "Passengers")
	TObjectPtr<USceneComponent> Root;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> FacingArrow;
#endif
};

/**
 *  Somewhere a passenger may stop on the way aboard ("the gift shop", "the window"). A released passenger who rolls a
 *  dawdle walks to a random point, waits 10-20 s, then carries on (FINAL CALL calls dawdlers back). Level-only marker.
 */
UCLASS()
class APassengerDawdlePoint : public AActor
{
	GENERATED_BODY()

public:

	APassengerDawdlePoint();

	/** Shown in PaxStatus ("dawdling at the gift shop"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FString Label = TEXT("the gift shop");

	/** Passengers stop within this distance of the point (cm), spread out a little. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers", meta = (ClampMin = "0", Units = "Centimeters"))
	float RadiusCm = 80.0f;

private:

	UPROPERTY(VisibleAnywhere, Category = "Passengers")
	TObjectPtr<USceneComponent> Root;
};
