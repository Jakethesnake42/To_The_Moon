// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "RewardsTuning.generated.h"

/**
 *  One row of Data/Milestone5_Rewards.csv (economy-designer owns the CSV) as the DataTable /Game/Data/DT_Milestone5_Rewards
 *  holds it (Tools/Data/import_rewards.py: the row name is the CSV's "name", e.g. Pillbox.BoltsPerSecond).
 */
USTRUCT(BlueprintType)
struct FRewardsTuningRow : public FTableRowBase
{
	GENERATED_BODY()

	/** The CSV's "system" (Bank, Upgrade, Pillbox...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tuning")
	FString System;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tuning")
	float Value = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tuning")
	FString Unit;
};

/**
 *  Pillbox P2, gameplay-coder: the Milestone 5 rewards numbers (static data, the same on every machine of one build).
 *  Rows come from DT_Milestone5_Rewards (/Game/Data, cooked: DirectoriesToAlwaysCook); with no table yet, outside
 *  Shipping, from <project>/Data/Milestone5_Rewards.csv; else nothing, and the caller keeps its own property defaults.
 *  Pattern (as TTMCatalogue): the code's defaults ARE the CSV's values; the table only overrides them, so a missing
 *  table never changes the game. Only the Pillbox.* rows are read so far (APillboxTurret).
 */
namespace TTMRewardsTuning
{
	/** The row's value; false if the row is not there (the caller keeps its default). */
	TOTHEMOON_API bool Find(FName Name, float& OutValue);

	/** Every row name starting with Prefix ("Pillbox."), in table order. */
	TOTHEMOON_API void GetNames(const FString& Prefix, TArray<FName>& OutNames);

	/** Where the rows came from ("DT_Milestone5_Rewards", "Data/Milestone5_Rewards.csv", "none: the code's defaults"). */
	TOTHEMOON_API FString GetSourceName();
}
