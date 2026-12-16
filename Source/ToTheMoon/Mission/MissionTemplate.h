// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Mission/MissionTypes.h"
#include "Preflight/LaunchSequenceTypes.h"
#include "MissionTemplate.generated.h"

/**
 *  Designer-authored phase list for one run type (Cargo, Passenger or Mixed).
 *  Create one in the Content Browser (Miscellaneous > Data Asset > MissionTemplate) and add it to the
 *  game mode's Mission Templates list. Without an asset the director uses MakeDefaultPhases().
 *
 *  The director always makes Payout the last phase and jumps from Refuel straight to Payout
 *  (no played return flight), whatever the list says.
 */
UCLASS(BlueprintType)
class UMissionTemplate : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Run type this template is used for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	EMissionRunType RunType = EMissionRunType::Cargo;

	/** Phases in order. Leave out the phases this run type skips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (TitleProperty = "Phase"))
	TArray<FMissionPhaseEntry> Phases;

	/** What skipped pre-flight checks cost in flight (Docs/PreflightChecks_Plan.md, Decision 6). PLACEHOLDER numbers.
	 *  Without a template asset the launch sequence uses these defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Pre-flight")
	FPreflightConsequenceFees ConsequenceFees;

	/** Built-in fallback phase list for a run type, used when no template asset is assigned. PLACEHOLDER numbers. */
	static TArray<FMissionPhaseEntry> MakeDefaultPhases(EMissionRunType InRunType);
};
