// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/RewardsTuning.h"
#include "Company/CompanyTypes.h"
#include "Engine/DataTable.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/UObjectGlobals.h"

namespace TTMRewardsTuningLocal
{
	/** Tools/Data/import_rewards.py writes it here; /Game/Data is in DirectoriesToAlwaysCook. */
	const TCHAR* const RewardsTablePackage = TEXT("/Game/Data/DT_Milestone5_Rewards");
	const TCHAR* const RewardsTableObject = TEXT("/Game/Data/DT_Milestone5_Rewards.DT_Milestone5_Rewards");

	struct FRewardsTuningCache
	{
		TArray<TPair<FName, float>> Rows;
		FString Source;
		bool bLoaded = false;
	};

	FRewardsTuningCache& RewardsTuningCache()
	{
		static FRewardsTuningCache Cache;
		return Cache;
	}

	/** One CSV line into fields (quoted fields, "" inside quotes). */
	void RewardsTuningSplitCsvLine(const FString& Line, TArray<FString>& OutFields)
	{
		OutFields.Reset();
		FString Field;
		bool bQuoted = false;
		for (int32 Index = 0; Index < Line.Len(); ++Index)
		{
			const TCHAR C = Line[Index];
			if (bQuoted)
			{
				if (C == TEXT('"'))
				{
					if (Index + 1 < Line.Len() && Line[Index + 1] == TEXT('"'))
					{
						Field.AppendChar(TEXT('"'));
						++Index;
					}
					else
					{
						bQuoted = false;
					}
				}
				else
				{
					Field.AppendChar(C);
				}
			}
			else if (C == TEXT('"'))
			{
				bQuoted = true;
			}
			else if (C == TEXT(','))
			{
				OutFields.Add(Field);
				Field.Reset();
			}
			else
			{
				Field.AppendChar(C);
			}
		}
		OutFields.Add(Field);
	}

	/** <project>/Data/Milestone5_Rewards.csv by its header names ("name", "value"). */
	bool RewardsTuningReadCsv(TArray<TPair<FName, float>>& OutRows)
	{
		const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Milestone5_Rewards.csv"));
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *Path) || Lines.Num() < 2)
		{
			return false;
		}
		TArray<FString> Header;
		RewardsTuningSplitCsvLine(Lines[0], Header);
		auto Column = [&Header](const TCHAR* Name)
		{
			return Header.IndexOfByPredicate([Name](const FString& H) { return H.TrimStartAndEnd().Equals(Name, ESearchCase::IgnoreCase); });
		};
		const int32 NameCol = Column(TEXT("name"));
		const int32 ValueCol = Column(TEXT("value"));
		if (NameCol == INDEX_NONE || ValueCol == INDEX_NONE)
		{
			return false;
		}
		TArray<FString> Fields;
		for (int32 LineIndex = 1; LineIndex < Lines.Num(); ++LineIndex)
		{
			if (Lines[LineIndex].TrimStartAndEnd().IsEmpty())
			{
				continue;
			}
			RewardsTuningSplitCsvLine(Lines[LineIndex], Fields);
			const FString Name = Fields.IsValidIndex(NameCol) ? Fields[NameCol].TrimStartAndEnd() : FString();
			const FString Value = Fields.IsValidIndex(ValueCol) ? Fields[ValueCol].TrimStartAndEnd() : FString();
			if (Name.IsEmpty() || !Value.IsNumeric())
			{
				continue;
			}
			OutRows.Emplace(FName(*Name), FCString::Atof(*Value));
		}
		return OutRows.Num() > 0;
	}

	void RewardsTuningLoad()
	{
		FRewardsTuningCache& Cache = RewardsTuningCache();
		if (Cache.bLoaded)
		{
			return;
		}
		Cache.bLoaded = true;
		Cache.Rows.Reset();
		if (FPackageName::DoesPackageExist(RewardsTablePackage))
		{
			if (UDataTable* Table = LoadObject<UDataTable>(nullptr, RewardsTableObject))
			{
				if (Table->GetRowStruct() == FRewardsTuningRow::StaticStruct())
				{
					for (const FName& RowName : Table->GetRowNames())
					{
						if (const FRewardsTuningRow* Row = Table->FindRow<FRewardsTuningRow>(RowName, TEXT("TTMRewardsTuning")))
						{
							Cache.Rows.Emplace(RowName, Row->Value);
						}
					}
					Cache.Source = TEXT("DT_Milestone5_Rewards");
					UE_LOG(LogCompany, Log, TEXT("[Tuning] %d rows from DT_Milestone5_Rewards."), Cache.Rows.Num());
					return;
				}
				UE_LOG(LogCompany, Warning, TEXT("[Tuning] DT_Milestone5_Rewards's row struct is %s, not RewardsTuningRow: not used."),
					*GetNameSafe(Table->GetRowStruct()));
			}
		}
#if !UE_BUILD_SHIPPING
		if (RewardsTuningReadCsv(Cache.Rows))
		{
			Cache.Source = TEXT("Data/Milestone5_Rewards.csv (no DT_Milestone5_Rewards yet)");
			UE_LOG(LogCompany, Log, TEXT("[Tuning] %d rows from Data/Milestone5_Rewards.csv (no DT_Milestone5_Rewards yet)."), Cache.Rows.Num());
			return;
		}
#endif
		Cache.Source = TEXT("none: the code's defaults (no DT_Milestone5_Rewards)");
		UE_LOG(LogCompany, Log, TEXT("[Tuning] No DT_Milestone5_Rewards: the code's defaults stand."));
	}
}

bool TTMRewardsTuning::Find(FName Name, float& OutValue)
{
	TTMRewardsTuningLocal::RewardsTuningLoad();
	for (const TPair<FName, float>& Row : TTMRewardsTuningLocal::RewardsTuningCache().Rows)
	{
		if (Row.Key == Name)
		{
			OutValue = Row.Value;
			return true;
		}
	}
	return false;
}

void TTMRewardsTuning::GetNames(const FString& Prefix, TArray<FName>& OutNames)
{
	TTMRewardsTuningLocal::RewardsTuningLoad();
	for (const TPair<FName, float>& Row : TTMRewardsTuningLocal::RewardsTuningCache().Rows)
	{
		if (Row.Key.ToString().StartsWith(Prefix))
		{
			OutNames.Add(Row.Key);
		}
	}
}

FString TTMRewardsTuning::GetSourceName()
{
	TTMRewardsTuningLocal::RewardsTuningLoad();
	return TTMRewardsTuningLocal::RewardsTuningCache().Source;
}
