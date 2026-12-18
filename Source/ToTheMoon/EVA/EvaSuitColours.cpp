// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaSuitColours.h"
#include "ToTheMoonPlayerState.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPath.h"

#define LOCTEXT_NAMESPACE "SuitColours"

namespace TTMSuitColoursLocal
{
	struct FSuitColourRow
	{
		const TCHAR* Id;
		const TCHAR* Word;		// Jake's word, for Parse ("black", "red", ...)
		FColor Body;
		FColor Trim;
		const TCHAR* BodyMI;
		const TCHAR* TrimMI;
		const TCHAR* PairMI;
		const TCHAR* BandMI;
		const TCHAR* PipingMI;
	};

	// Art/FirstPlayable/Textures/Palette_Player.csv (keep in step). Trim swatches: Starlight #FFF6D8, Ink #1B1B1F,
	// Cabin Teal #1F7A8C (ArtStyle)
	const FSuitColourRow SuitColourRows[TTMSuitColours::Count] = {
		{ TEXT("JetBlack"),      TEXT("black"),  FColor(0x26, 0x26, 0x2E), FColor(0xFF, 0xF6, 0xD8), TEXT("MI_Suit_JetBlack"),      TEXT("MI_SuitTrim_Starlight"), TEXT("MI_SuitTrim_HullCream"), TEXT("MI_Suit_JetBlack"),      TEXT("MI_SuitTrim_Starlight") },
		{ TEXT("CherryRed"),     TEXT("red"),    FColor(0x9C, 0x23, 0x35), FColor(0xFF, 0xF6, 0xD8), TEXT("MI_Suit_CherryRed"),     TEXT("MI_SuitTrim_Starlight"), TEXT("MI_SuitTrim_HullCream"), TEXT("MI_Suit_CherryRed"),     TEXT("MI_SuitTrim_Starlight") },
		{ TEXT("CobaltBlue"),    TEXT("blue"),   FColor(0x2E, 0x5A, 0xAE), FColor(0xFF, 0xF6, 0xD8), TEXT("MI_Suit_CobaltBlue"),    TEXT("MI_SuitTrim_Starlight"), TEXT("MI_SuitTrim_HullCream"), TEXT("MI_Suit_CobaltBlue"),    TEXT("MI_SuitTrim_Starlight") },
		{ TEXT("Grape"),         TEXT("purple"), FColor(0xA2, 0x4D, 0x9C), FColor(0xFF, 0xF6, 0xD8), TEXT("MI_Suit_Grape"),         TEXT("MI_SuitTrim_Starlight"), TEXT("MI_SuitTrim_HullCream"), TEXT("MI_Suit_Grape"),         TEXT("MI_SuitTrim_Starlight") },
		{ TEXT("Avocado"),       TEXT("green"),  FColor(0x6E, 0x8B, 0x2F), FColor(0x1B, 0x1B, 0x1F), TEXT("MI_Suit_Avocado"),       TEXT("MI_SuitTrim_Ink"),       TEXT("MI_SuitTrim_HullCream"), TEXT("MI_Suit_Avocado"),       TEXT("MI_SuitTrim_Ink") },
		{ TEXT("ShuttleOrange"), TEXT("orange"), FColor(0xFF, 0x7A, 0x2F), FColor(0x1F, 0x7A, 0x8C), TEXT("MI_Suit_ShuttleOrange"), TEXT("MI_SuitTrim_CabinTeal"), TEXT("MI_SuitTrim_HullCream"), TEXT("MI_SuitTrim_CabinTeal"), TEXT("MI_SuitTrim_Ink") },
		{ TEXT("HarvestGold"),   TEXT("yellow"), FColor(0xB8, 0x9A, 0x3E), FColor(0x1B, 0x1B, 0x1F), TEXT("MI_Suit_HarvestGold"),   TEXT("MI_SuitTrim_Ink"),       TEXT("MI_SuitTrim_HullCream"), TEXT("MI_Suit_HarvestGold"),   TEXT("MI_SuitTrim_Ink") },
		{ TEXT("MoonWhite"),     TEXT("white"),  FColor(0xEE, 0xF1, 0xF5), FColor(0x1B, 0x1B, 0x1F), TEXT("MI_Suit_MoonWhite"),     TEXT("MI_SuitTrim_Ink"),       TEXT("MI_SuitTrim_Ink"),       TEXT("MI_Suit_MoonWhite"),     TEXT("MI_SuitTrim_Ink") },
	};

	/** Loaded (or known missing) materials by name; a missing one is looked for again after a while (a live import). */
	struct FSuitColourCacheEntry
	{
		TWeakObjectPtr<UMaterialInterface> Material;
		double LastTry = -1000.0;
	};
	TMap<FString, FSuitColourCacheEntry> SuitColourMaterialCache;
}

const TArray<int32>& TTMSuitColours::GetJoinOrder()
{
	// Shuttle Orange, Cobalt Blue, Moon White, Jet Black, then the rest by index
	static const TArray<int32> Order = { 5, 2, 7, 0, 1, 3, 4, 6 };
	return Order;
}

bool TTMSuitColours::IsValidIndex(int32 Index)
{
	return Index >= 0 && Index < Count;
}

const TCHAR* TTMSuitColours::GetId(int32 Index)
{
	return IsValidIndex(Index) ? TTMSuitColoursLocal::SuitColourRows[Index].Id : TEXT("None");
}

FText TTMSuitColours::GetDisplayName(int32 Index)
{
	switch (Index)
	{
	case 0: return LOCTEXT("JetBlack", "Jet Black");
	case 1: return LOCTEXT("CherryRed", "Cherry Red");
	case 2: return LOCTEXT("CobaltBlue", "Cobalt Blue");
	case 3: return LOCTEXT("Grape", "Grape");
	case 4: return LOCTEXT("Avocado", "Avocado");
	case 5: return LOCTEXT("ShuttleOrange", "Shuttle Orange");
	case 6: return LOCTEXT("HarvestGold", "Harvest Gold");
	case 7: return LOCTEXT("MoonWhite", "Moon White");
	default: return LOCTEXT("NoColour", "no colour");
	}
}

FLinearColor TTMSuitColours::GetBodyColor(int32 Index)
{
	return FLinearColor(TTMSuitColoursLocal::SuitColourRows[IsValidIndex(Index) ? Index : DefaultIndex].Body);
}

FLinearColor TTMSuitColours::GetTrimColor(int32 Index)
{
	return FLinearColor(TTMSuitColoursLocal::SuitColourRows[IsValidIndex(Index) ? Index : DefaultIndex].Trim);
}

const TCHAR* TTMSuitColours::GetMaterialName(int32 Index, ESlotRole Role)
{
	const TTMSuitColoursLocal::FSuitColourRow& Row = TTMSuitColoursLocal::SuitColourRows[IsValidIndex(Index) ? Index : DefaultIndex];
	switch (Role)
	{
	case ESlotRole::Body:	return Row.BodyMI;
	case ESlotRole::Trim:	return Row.TrimMI;
	case ESlotRole::Pair:	return Row.PairMI;
	case ESlotRole::Band:	return Row.BandMI;
	default:				return Row.PipingMI;
	}
}

UMaterialInterface* TTMSuitColours::LoadMaterial(int32 Index, ESlotRole Role)
{
	using namespace TTMSuitColoursLocal;

	const FString Name = GetMaterialName(Index, Role);
	FSuitColourCacheEntry& Entry = SuitColourMaterialCache.FindOrAdd(Name);
	if (UMaterialInterface* Cached = Entry.Material.Get())
	{
		return Cached;
	}
	// Missing: try again at most every 5 s (real time), so a mid-session import shows without a lookup per frame
	const double Now = FPlatformTime::Seconds();
	if (Now - Entry.LastTry < 5.0)
	{
		return nullptr;
	}
	Entry.LastTry = Now;
	const FString Package = FString::Printf(TEXT("/Game/Art/FirstPlayable/Materials/%s"), *Name);
	if (!FPackageName::DoesPackageExist(Package))
	{
		return nullptr;
	}
	UMaterialInterface* Loaded = Cast<UMaterialInterface>(FSoftObjectPath(Package + TEXT(".") + Name).TryLoad());
	Entry.Material = Loaded;
	if (Loaded)
	{
		// Found: if it is ever unloaded, look again at once
		Entry.LastTry = -1000.0;
	}
	return Loaded;
}

FName TTMSuitColours::SlotPlayerColour()	{ static const FName Name(TEXT("PlayerColour")); return Name; }
FName TTMSuitColours::SlotPlayerTrim()		{ static const FName Name(TEXT("PlayerTrim")); return Name; }
FName TTMSuitColours::SlotTetherPair()		{ static const FName Name(TEXT("TetherPair")); return Name; }
FName TTMSuitColours::SlotUniformBand()		{ static const FName Name(TEXT("UniformBand")); return Name; }
FName TTMSuitColours::SlotUniformPiping()	{ static const FName Name(TEXT("UniformPiping")); return Name; }

int32 TTMSuitColours::GetColourOf(const APlayerState* PlayerState)
{
	const AToTheMoonPlayerState* TTMState = Cast<AToTheMoonPlayerState>(PlayerState);
	return TTMState ? TTMState->GetSuitColour() : INDEX_NONE;
}

FString TTMSuitColours::ChipToken(const APlayerState* PlayerState)
{
	const int32 Index = GetColourOf(PlayerState);
	return IsValidIndex(Index) ? FString::Printf(TEXT("[#%d] "), Index) : FString();
}

int32 TTMSuitColours::Parse(const FString& Text)
{
	using namespace TTMSuitColoursLocal;

	const FString Clean = Text.TrimStartAndEnd().Replace(TEXT(" "), TEXT(""));
	if (Clean.IsNumeric())
	{
		const int32 Number = FCString::Atoi(*Clean);
		return IsValidIndex(Number) ? Number : INDEX_NONE;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Clean.Equals(SuitColourRows[Index].Id, ESearchCase::IgnoreCase) || Clean.Equals(SuitColourRows[Index].Word, ESearchCase::IgnoreCase))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

#undef LOCTEXT_NAMESPACE
