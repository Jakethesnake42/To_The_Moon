// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Mission/MissionTypes.h"
#include "Preflight/LaunchSequenceTypes.h"
#include "Arrival/ArrivalTypes.h"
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

	/** What skipped pre-flight checks cost in flight (Docs/PreflightChecks_Plan.md, Decision 6). Numbers: Docs/Economy.md.
	 *  Without a template asset the launch sequence uses these defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Pre-flight")
	FPreflightConsequenceFees ConsequenceFees;

	/** Where the run goes; the HUD says "Arriving at <this> in 0:31" and "Docked at <this>" (Docs/ArrivalUnload_Plan.md). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Arrival")
	FText DestinationName = NSLOCTEXT("MissionTemplate", "DefaultDestination", "Gibby's Orbital Depot");

	/** The docking timeline at Arrival (brake, clunk, exterior switch, length). PLACEHOLDERS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Arrival")
	FDockingTuning DockingTuning;

	/** Undelivered fee and the Payout pay cuts for damaged and late crates. Numbers: Docs/Economy.md. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Arrival")
	FDeliveryFees DeliveryFees;

	/** Built-in fallback phase list for a run type, used when no template asset is assigned. Numbers: Docs/Economy.md
	 *  (Data/Milestone3_Economy.csv). */
	static TArray<FMissionPhaseEntry> MakeDefaultPhases(EMissionRunType InRunType);

	/** Without a template asset: the default destination name (the same as a new template's). */
	static FText GetDefaultDestinationName();
};
