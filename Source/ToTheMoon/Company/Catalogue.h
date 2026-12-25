// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Catalogue.generated.h"

struct FCompanyData;

/**
 *  R2 (Docs/RewardLoop_Plan.md "R2 build spec" 3): one row of Gibby's Wish Book, the columns of Data/Catalogue.csv. The
 *  first column (Id) is the row name. Imported headless as DT_Catalogue (/Game/Data/DT_Catalogue, pipeline-artist) with
 *  this struct (/Script/ToTheMoon.CatalogueRow). economy-designer owns the numbers.
 */
USTRUCT(BlueprintType)
struct FCatalogueRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Lava lamp (cockpit shelf)". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString Name;

	/** ShipUpgrade, CabinDecor, Livery, Personal... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString Kind;

	/** Credits (the team side, the company bank) or GibbyBucks (personal, R4). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString Currency;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	int32 Price = 0;

	/** None, RunsCompleted, PassengerRunsCompleted, FieldRunsCompleted, ExemplaryStamps, PlatesWelded,
	 *  SpacewalksCompleted, RocksBusted (FCompanyRecord counters); Commendation and GigReward never unlock in R2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString UnlockType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	int32 UnlockCount = 0;

	/** Another id that must be owned first (empty: none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FName Requires;

	/** The pain it removes (design note; the page's pitch falls back to it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString Removes;

	/** Must / Should / Could. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString Status;

	/** 1 = listed in this build's book (R2: the lava lamp and the bobblehead). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	int32 InShop = 0;

	/** The page's copy (art-director review 1, W5): the pitch (Nunito italic, one exclamation mark), "What it does", the
	 *  fine print (with its asterisk). Empty for items not in the book yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString Pitch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString WhatItDoes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogue")
	FString FinePrint;
};

/** What a page shows, worked out from the replicated company and phase (any side; the server re-checks at every step). */
struct FWishBookItemView
{
	FName Id;
	FCatalogueRow Row;
	bool bOwned = false;
	/** Bought in this Hangar visit: RETURN is live. */
	bool bReturnable = false;
	/** COMING SOON TO YOUR DEPOT (with Progress: "Complete your first run: 0/1"). */
	bool bLocked = false;
	FString Progress;
	/** ORDER is live; else OrderRefusal says why (the server's own words). */
	bool bCanOrder = false;
	FString OrderRefusal;
	/** The refusal is a money one (CREDIT HOLD, not enough in the bank): the honk. */
	bool bMoneyRefusal = false;
};

/**
 *  R2: the catalogue (static data, the same on every machine). Rows come from DT_Catalogue (/Game/Data, cooked); with
 *  no table yet, outside Shipping, from <project>/Data/Catalogue.csv; else the two R2 rows built in (Data defaults).
 */
namespace TTMCatalogue
{
	/** Every row, in table order (cached; reloaded when the table first appears). */
	TOTHEMOON_API const TArray<TPair<FName, FCatalogueRow>>& GetRows();

	TOTHEMOON_API const FCatalogueRow* FindRow(FName Id);

	/** A typed id ("DECOR_LavaLamp", "lavalamp", "LavaLamp"): the row's id, or NAME_None. Debug commands. */
	TOTHEMOON_API FName ResolveId(const FString& Text);

	/** The book's pages: InShop rows, team side (Credits), in table order. */
	TOTHEMOON_API void GetShopIds(TArray<FName>& OutIds);

	/** Where the rows came from ("DT_Catalogue", "Data/Catalogue.csv", "built-in"), for the debug list. */
	TOTHEMOON_API FString GetSourceName();

	/** Unlocked by the record and Requires; OutProgress "Complete your first run: 0/1" when locked. */
	TOTHEMOON_API bool IsUnlocked(const FCatalogueRow& Row, const FCompanyData& Company, FString* OutProgress = nullptr);

	/** The page's copy from the row (Pitch, WhatItDoes, FinePrint), with a stand-in where a row has none. */
	TOTHEMOON_API FString GetPitch(const FCatalogueRow& Row);
	TOTHEMOON_API FString GetWhatItDoes(const FCatalogueRow& Row);
	TOTHEMOON_API FString GetFinePrint(const FCatalogueRow& Row);

	/** A short name for lines ("Lava lamp", not "Lava lamp (cockpit shelf)"). */
	TOTHEMOON_API FString GetShortName(const FCatalogueRow& Row);

	/** Any side: may Id be ordered now? The one rule set for the panel and the server (the server runs it again at the
	 *  countersign): in the Hangar, listed, unlocked, not owned, no other order pending (unless bIgnorePending), not
	 *  CREDIT HOLD, Bank - Price >= ShopClosedBelow. OutRefusal is the player's line; bOutMoney for the two money ones. */
	TOTHEMOON_API bool CheckOrder(const UObject* WorldContextObject, FName Id, bool bIgnorePending, FString& OutRefusal, bool& bOutMoney);

	/** Any side: one page's state from the replicated company, mission phase and pending order. */
	TOTHEMOON_API bool BuildItemView(const UObject* WorldContextObject, FName Id, FWishBookItemView& OutView);
}
