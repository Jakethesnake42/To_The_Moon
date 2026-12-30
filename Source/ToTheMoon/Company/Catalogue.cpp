// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/Catalogue.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Engine/DataTable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectGlobals.h"

namespace TTMCatalogueLocal
{
	/** DT_Catalogue's home (pipeline-artist's Tools/Data/import_catalogue.py; /Game/Data is in DirectoriesToAlwaysCook). */
	const TCHAR* const CatalogueTablePackage = TEXT("/Game/Data/DT_Catalogue");
	const TCHAR* const CatalogueTableObject = TEXT("/Game/Data/DT_Catalogue.DT_Catalogue");

	/** A missing table is looked for again at most this often (s). */
	constexpr double CatalogueRetrySeconds = 5.0;

	struct FCatalogueCache
	{
		TArray<TPair<FName, FCatalogueRow>> Rows;
		FString Source;
		bool bFromTable = false;
		double NextTableTry = 0.0;
	};

	FCatalogueCache& CatalogueCache()
	{
		static FCatalogueCache Cache;
		return Cache;
	}

	/** One CSV line into fields (quoted fields, "" inside quotes). */
	void CatalogueSplitCsvLine(const FString& Line, TArray<FString>& OutFields)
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

	/** <project>/Data/Catalogue.csv, by its header names (so a new column never shifts the others). */
	bool CatalogueReadCsv(TArray<TPair<FName, FCatalogueRow>>& OutRows)
	{
		const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Catalogue.csv"));
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *Path) || Lines.Num() < 2)
		{
			return false;
		}
		TArray<FString> Header;
		CatalogueSplitCsvLine(Lines[0], Header);
		auto Column = [&Header](const TCHAR* Name)
		{
			return Header.IndexOfByPredicate([Name](const FString& H) { return H.TrimStartAndEnd().Equals(Name); });
		};
		const int32 IdCol = Column(TEXT("Id"));
		if (IdCol == INDEX_NONE)
		{
			return false;
		}
		const int32 NameCol = Column(TEXT("Name")), KindCol = Column(TEXT("Kind")), CurrencyCol = Column(TEXT("Currency"));
		const int32 PriceCol = Column(TEXT("Price")), UnlockCol = Column(TEXT("UnlockType")), CountCol = Column(TEXT("UnlockCount"));
		const int32 RequiresCol = Column(TEXT("Requires")), RemovesCol = Column(TEXT("Removes")), StatusCol = Column(TEXT("Status"));
		const int32 InShopCol = Column(TEXT("InShop")), PitchCol = Column(TEXT("Pitch")), WhatCol = Column(TEXT("WhatItDoes"));
		const int32 FineCol = Column(TEXT("FinePrint")), UnlockNoteCol = Column(TEXT("UnlockNote"));
		TArray<FString> Fields;
		for (int32 LineIndex = 1; LineIndex < Lines.Num(); ++LineIndex)
		{
			if (Lines[LineIndex].TrimStartAndEnd().IsEmpty())
			{
				continue;
			}
			CatalogueSplitCsvLine(Lines[LineIndex], Fields);
			auto Get = [&Fields](int32 Col) { return Fields.IsValidIndex(Col) ? Fields[Col].TrimStartAndEnd() : FString(); };
			const FString Id = Get(IdCol);
			if (Id.IsEmpty())
			{
				continue;
			}
			FCatalogueRow Row;
			Row.Name = Get(NameCol);
			Row.Kind = Get(KindCol);
			Row.Currency = Get(CurrencyCol);
			Row.Price = FCString::Atoi(*Get(PriceCol));
			Row.UnlockType = Get(UnlockCol);
			Row.UnlockCount = FCString::Atoi(*Get(CountCol));
			const FString Requires = Get(RequiresCol);
			Row.Requires = Requires.IsEmpty() ? NAME_None : FName(*Requires);
			Row.Removes = Get(RemovesCol);
			Row.Status = Get(StatusCol);
			Row.InShop = FCString::Atoi(*Get(InShopCol));
			Row.Pitch = Get(PitchCol);
			Row.WhatItDoes = Get(WhatCol);
			Row.FinePrint = Get(FineCol);
			Row.UnlockNote = Get(UnlockNoteCol);
			OutRows.Emplace(FName(*Id), Row);
		}
		return OutRows.Num() > 0;
	}

	/** The two R2 rows as Data/Catalogue.csv has them (f889184): the last resort of a build with neither. */
	void CatalogueBuiltIn(TArray<TPair<FName, FCatalogueRow>>& OutRows)
	{
		FCatalogueRow Bobble;
		Bobble.Name = TEXT("Dashboard Gibby bobblehead");
		Bobble.Kind = TEXT("CabinDecor");
		Bobble.Currency = TEXT("Credits");
		Bobble.Price = 0;
		Bobble.UnlockType = TEXT("RunsCompleted");
		Bobble.UnlockCount = 1;
		Bobble.Status = TEXT("Must");
		Bobble.InShop = 1;
		Bobble.Pitch = TEXT("He nods along to every bump. The perfect co-pilot!");
		Bobble.WhatItDoes = TEXT("Sits on the left end of the pilot's glare shield, below the windshield, and wobbles.");
		Bobble.FinePrint = TEXT("*Nodding not guaranteed in zero g. Head may be replaced by the real Gibby without notice.");
		OutRows.Emplace(FName(TEXT("DECOR_Bobblehead")), Bobble);
		FCatalogueRow Lamp;
		Lamp.Name = TEXT("Lava lamp (cockpit shelf)");
		Lamp.Kind = TEXT("CabinDecor");
		Lamp.Currency = TEXT("Credits");
		Lamp.Price = 400;
		Lamp.UnlockType = TEXT("None");
		Lamp.Status = TEXT("Must");
		Lamp.InShop = 1;
		Lamp.Pitch = TEXT("Groovy orange glow for the cockpit. Your pilot will love it!");
		Lamp.WhatItDoes = TEXT("Sits on its own walnut shelf on the cockpit's rear wall, by the door, and glows. That's all it does.");
		Lamp.FinePrint = TEXT("*Bulb not included. Blobs may stick.");
		OutRows.Emplace(FName(TEXT("DECOR_LavaLamp")), Lamp);
	}

	void CatalogueRefresh()
	{
		FCatalogueCache& Cache = CatalogueCache();
		if (Cache.bFromTable)
		{
			return;
		}
		const double Now = FPlatformTime::Seconds();
		if (Cache.Rows.Num() > 0 && Now < Cache.NextTableTry)
		{
			return;
		}
		Cache.NextTableTry = Now + CatalogueRetrySeconds;
		if (FPackageName::DoesPackageExist(CatalogueTablePackage))
		{
			if (UDataTable* Table = LoadObject<UDataTable>(nullptr, CatalogueTableObject))
			{
				if (Table->GetRowStruct() == FCatalogueRow::StaticStruct())
				{
					// Static data, held for the process
					Table->AddToRoot();
					Cache.Rows.Reset();
					for (const FName& RowName : Table->GetRowNames())
					{
						if (const FCatalogueRow* Row = Table->FindRow<FCatalogueRow>(RowName, TEXT("TTMCatalogue")))
						{
							Cache.Rows.Emplace(RowName, *Row);
						}
					}
					Cache.Source = TEXT("DT_Catalogue");
					Cache.bFromTable = true;
					return;
				}
				UE_LOG(LogCompany, Warning, TEXT("[WishBook] DT_Catalogue's row struct is %s, not CatalogueRow: not used."),
					*GetNameSafe(Table->GetRowStruct()));
			}
		}
		if (Cache.Rows.Num() > 0)
		{
			return;
		}
#if !UE_BUILD_SHIPPING
		if (CatalogueReadCsv(Cache.Rows))
		{
			Cache.Source = TEXT("Data/Catalogue.csv (no DT_Catalogue yet)");
			return;
		}
#endif
		CatalogueBuiltIn(Cache.Rows);
		Cache.Source = TEXT("built-in R2 rows (no DT_Catalogue)");
	}

	/** "Complete your first run" / "Complete 3 passenger runs". */
	FString CatalogueGoalText(const FString& Type, int32 Count)
	{
		auto Runs = [Count](const TCHAR* Kind)
		{
			return Count == 1 ? FString::Printf(TEXT("Complete your first %srun"), Kind) : FString::Printf(TEXT("Complete %d %sruns"), Count, Kind);
		};
		auto Plural = [Count](const TCHAR* Verb, const TCHAR* Noun)
		{
			return FString::Printf(TEXT("%s %d %s%s"), Verb, Count, Noun, Count == 1 ? TEXT("") : TEXT("s"));
		};
		if (Type == TEXT("RunsCompleted"))			return Runs(TEXT(""));
		if (Type == TEXT("PassengerRunsCompleted"))	return Runs(TEXT("passenger "));
		if (Type == TEXT("FieldRunsCompleted"))		return Runs(TEXT("asteroid-field "));
		if (Type == TEXT("ExemplaryStamps"))		return Plural(TEXT("Earn"), TEXT("EXEMPLARY stamp"));
		if (Type == TEXT("PlatesWelded"))			return Plural(TEXT("Weld"), TEXT("hull plate"));
		if (Type == TEXT("SpacewalksCompleted"))	return Plural(TEXT("Complete"), TEXT("spacewalk"));
		if (Type == TEXT("RocksBusted"))			return Plural(TEXT("Bust"), TEXT("rock"));
		if (Type == TEXT("RocksSaved"))				return Plural(TEXT("Save the ship from"), TEXT("rock"));
		return TEXT("Coming in a later catalogue");
	}

	/** The record counter for an unlock type; false for a type with no counter (Commendation, GigReward). */
	bool CatalogueRecordValue(const FString& Type, const FCompanyRecord& Record, int32& OutValue)
	{
		if (Type == TEXT("RunsCompleted"))			{ OutValue = Record.RunsCompleted; return true; }
		if (Type == TEXT("PassengerRunsCompleted"))	{ OutValue = Record.PassengerRunsCompleted; return true; }
		if (Type == TEXT("FieldRunsCompleted"))		{ OutValue = Record.FieldRunsCompleted; return true; }
		if (Type == TEXT("ExemplaryStamps"))		{ OutValue = Record.ExemplaryStamps; return true; }
		if (Type == TEXT("PlatesWelded"))			{ OutValue = Record.PlatesWelded; return true; }
		if (Type == TEXT("SpacewalksCompleted"))	{ OutValue = Record.SpacewalksCompleted; return true; }
		if (Type == TEXT("RocksBusted"))			{ OutValue = Record.RocksBusted; return true; }
		if (Type == TEXT("RocksSaved"))				{ OutValue = Record.RocksSaved; return true; }
		return false;
	}
}

const TArray<TPair<FName, FCatalogueRow>>& TTMCatalogue::GetRows()
{
	TTMCatalogueLocal::CatalogueRefresh();
	return TTMCatalogueLocal::CatalogueCache().Rows;
}

const FCatalogueRow* TTMCatalogue::FindRow(FName Id)
{
	for (const TPair<FName, FCatalogueRow>& Pair : GetRows())
	{
		if (Pair.Key == Id)
		{
			return &Pair.Value;
		}
	}
	return nullptr;
}

FName TTMCatalogue::ResolveId(const FString& Text)
{
	const FString Wanted = Text.TrimStartAndEnd();
	if (Wanted.IsEmpty())
	{
		return NAME_None;
	}
	for (const TPair<FName, FCatalogueRow>& Pair : GetRows())
	{
		const FString Id = Pair.Key.ToString();
		FString Tail;
		if (Id.Equals(Wanted, ESearchCase::IgnoreCase) || (Id.Split(TEXT("_"), nullptr, &Tail) && Tail.Equals(Wanted, ESearchCase::IgnoreCase)))
		{
			return Pair.Key;
		}
	}
	return NAME_None;
}

void TTMCatalogue::GetShopIds(TArray<FName>& OutIds)
{
	OutIds.Reset();
	for (const TPair<FName, FCatalogueRow>& Pair : GetRows())
	{
		if (Pair.Value.InShop != 0 && Pair.Value.Currency.Equals(TEXT("Credits"), ESearchCase::IgnoreCase))
		{
			OutIds.Add(Pair.Key);
		}
	}
}

FString TTMCatalogue::GetSourceName()
{
	TTMCatalogueLocal::CatalogueRefresh();
	return TTMCatalogueLocal::CatalogueCache().Source;
}

bool TTMCatalogue::IsUnlocked(const FCatalogueRow& Row, const FCompanyData& Company, FString* OutProgress)
{
	using namespace TTMCatalogueLocal;
	FString Progress;
	bool bUnlocked = true;
	const FString Type = Row.UnlockType.TrimStartAndEnd();
	if (!Type.IsEmpty() && !Type.Equals(TEXT("None"), ESearchCase::IgnoreCase))
	{
		int32 Value = 0;
		if (CatalogueRecordValue(Type, Company.Record, Value))
		{
			const int32 Need = FMath::Max(1, Row.UnlockCount);
			bUnlocked = Value >= Need;
			Progress = FString::Printf(TEXT("%s: %d/%d"), *CatalogueGoalText(Type, Need), FMath::Min(Value, Need), Need);
		}
		else
		{
			// Commendation, GigReward: their own stages give them (never orderable in R2)
			bUnlocked = false;
			Progress = CatalogueGoalText(Type, Row.UnlockCount);
		}
	}
	if (bUnlocked && !Row.Requires.IsNone() && !Company.OwnedIds.Contains(Row.Requires))
	{
		bUnlocked = false;
		const FCatalogueRow* Needed = FindRow(Row.Requires);
		Progress = FString::Printf(TEXT("Needs the %s first"), Needed ? *GetShortName(*Needed) : *Row.Requires.ToString());
	}
	if (OutProgress)
	{
		*OutProgress = bUnlocked ? FString() : Progress;
	}
	return bUnlocked;
}

FString TTMCatalogue::GetShortName(const FCatalogueRow& Row)
{
	FString Name = Row.Name;
	int32 Paren = INDEX_NONE;
	if (Name.FindChar(TEXT('('), Paren) && Paren > 0)
	{
		Name = Name.Left(Paren).TrimEnd();
	}
	return Name;
}

FString TTMCatalogue::GetUnlockLine(const FCatalogueRow& Row)
{
	FString Line = FString::Printf(TEXT("NEW IN THE CATALOGUE: the %s!"), *GetShortName(Row));
	const FString Note = Row.UnlockNote.TrimStartAndEnd();
	if (!Note.IsEmpty())
	{
		Line += TEXT(" ") + Note;
	}
	return Line;
}

void TTMCatalogue::GetNewlyUnlockedIds(const FCompanyData& Company, const FCompanyRecord& Before, const FCompanyRecord& After, TArray<FName>& OutIds)
{
	OutIds.Reset();
	FCompanyData Was = Company;
	Was.Record = Before;
	FCompanyData Now = Company;
	Now.Record = After;
	TArray<FName> ShopIds;
	GetShopIds(ShopIds);
	for (const FName& Id : ShopIds)
	{
		const FCatalogueRow* Row = FindRow(Id);
		if (Row && !Company.OwnedIds.Contains(Id) && !IsUnlocked(*Row, Was) && IsUnlocked(*Row, Now))
		{
			OutIds.Add(Id);
		}
	}
}

FString TTMCatalogue::GetPitch(const FCatalogueRow& Row)
{
	if (!Row.Pitch.IsEmpty())
	{
		return Row.Pitch;
	}
	return Row.Removes.IsEmpty() ? FString(TEXT("A Gopher Spacelines exclusive!")) : Row.Removes;
}

FString TTMCatalogue::GetWhatItDoes(const FCatalogueRow& Row)
{
	return Row.WhatItDoes;
}

FString TTMCatalogue::GetFinePrint(const FCatalogueRow& Row)
{
	return Row.FinePrint.IsEmpty() ? FString(TEXT("*Fitting times may vary. Mostly they don't.")) : Row.FinePrint;
}

bool TTMCatalogue::CheckOrder(const UObject* WorldContextObject, FName Id, bool bIgnorePending, FString& OutRefusal, bool& bOutMoney)
{
	OutRefusal.Reset();
	bOutMoney = false;
	const UCompanyComponent* Company = UCompanyComponent::Get(WorldContextObject);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	const FCatalogueRow* Row = FindRow(Id);
	if (!Company || !Director)
	{
		OutRefusal = TEXT("No company is open.");
		return false;
	}
	const FCompanyNetState& Net = Company->GetNetState();
	if (!Row || Row->InShop == 0 || !Row->Currency.Equals(TEXT("Credits"), ESearchCase::IgnoreCase))
	{
		OutRefusal = TEXT("That isn't in this catalogue.");
		return false;
	}
	if (!Director->IsInHangar())
	{
		OutRefusal = TEXT("The Wish Book takes orders in the Hangar only, before the gate opens.");
		return false;
	}
	FString Progress;
	if (!IsUnlocked(*Row, Net.Company, &Progress))
	{
		OutRefusal = FString::Printf(TEXT("COMING SOON TO YOUR DEPOT. %s."), *Progress);
		return false;
	}
	if (Net.Company.OwnedIds.Contains(Id))
	{
		OutRefusal = FString::Printf(TEXT("The %s is already fitted."), *GetShortName(*Row));
		return false;
	}
	if (!bIgnorePending && Net.PendingOrder.bValid)
	{
		const FCatalogueRow* PendingRow = FindRow(Net.PendingOrder.ItemId);
		OutRefusal = FString::Printf(TEXT("An order is already pending (%s wants the %s)."), *Net.PendingOrder.RequesterName,
			PendingRow ? *GetShortName(*PendingRow) : *Net.PendingOrder.ItemId.ToString());
		return false;
	}
	if (Net.bCreditHold)
	{
		OutRefusal = TEXT("CREDIT HOLD: the team side is closed until the bank is back above 0.");
		bOutMoney = true;
		return false;
	}
	if (static_cast<int64>(Net.Company.Bank) - Row->Price < Company->GetTuning().ShopClosedBelow)
	{
		OutRefusal = FString::Printf(TEXT("Not enough in the bank: %s of %s."), *FText::AsNumber(Net.Company.Bank).ToString(),
			*FText::AsNumber(Row->Price).ToString());
		bOutMoney = true;
		return false;
	}
	return true;
}

bool TTMCatalogue::BuildItemView(const UObject* WorldContextObject, FName Id, FWishBookItemView& OutView)
{
	OutView = FWishBookItemView();
	const FCatalogueRow* Row = FindRow(Id);
	const UCompanyComponent* Company = UCompanyComponent::Get(WorldContextObject);
	if (!Row || !Company)
	{
		return false;
	}
	const FCompanyNetState& Net = Company->GetNetState();
	OutView.Id = Id;
	OutView.Row = *Row;
	OutView.bOwned = Net.Company.OwnedIds.Contains(Id);
	OutView.bReturnable = OutView.bOwned && Net.ReturnableIds.Contains(Id);
	OutView.bLocked = !OutView.bOwned && !IsUnlocked(*Row, Net.Company, &OutView.Progress);
	OutView.bCanOrder = CheckOrder(WorldContextObject, Id, false, OutView.OrderRefusal, OutView.bMoneyRefusal);
	return true;
}
