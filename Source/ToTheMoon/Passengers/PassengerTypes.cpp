// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerTypes.h"

DEFINE_LOG_CATEGORY(LogPassengers);

FPassengerRunTuning::FPassengerRunTuning()
{
	// "Depot Shuttle 001" (Docs/PassengerRuns_Plan.md, Decision 2): four passengers you know by name, six seats.
	// Muted tints from the palette so the placeholder mannequins read apart; hats index APassengerCharacter::HatMeshes.
	Roster.Emplace(TEXT("P-01"), TEXT("Mrs. Dorothy Ploom"), TEXT("Ploom"), TEXT("1A"), TEXT("L-01"),
		FLinearColor(FColor::FromHex(TEXT("D9A441"))), 0);
	Roster.Emplace(TEXT("P-02"), TEXT("Mr. Chet Vandersnoot"), TEXT("Vandersnoot"), TEXT("1B"), TEXT("L-02"),
		FLinearColor(FColor::FromHex(TEXT("1F7A8C"))), 1);
	Roster.Emplace(TEXT("P-03"), TEXT("Bev Kowalski"), TEXT("Kowalski"), TEXT("2A"), TEXT("L-03"),
		FLinearColor(FColor::FromHex(TEXT("E07A5F"))), 2);
	Roster.Emplace(TEXT("P-04"), TEXT("Dr. Ambrose Fitch"), TEXT("Fitch"), TEXT("2B"), TEXT("L-04"),
		FLinearColor(FColor::FromHex(TEXT("8D7AA8"))), 3);
	// Stage 14c: Mr. Vandersnoot travels with the Fragile crate C-03 (only on runs whose cargo manifest has C-03: mixed)
	Roster[1].FreightId = TEXT("C-03");
	// Stage 14d: Bev Kowalski checks the oversize item O-01 (the three placed items share the id; a mixed run carries one)
	Roster[2].FreightId = TEXT("O-01");
	// More names for bigger contracts later: P-05 Gladys Okafor, P-06 Hank Pemberton (their looks are in GetDefaultLook)
	// Body material and hat stay empty here: GetDefaultLook fills them by id, which also covers templates saved before
	// these fields existed

	// Stage 8: the stowaway (no seat, no bag). Its look is resolved at spawn (UTicketCheckComponent, Docs/Art/
	// Brief_Stage8_Stowaway.md): MI_Pax_RockDust and SM_Pax_Hat_SnapBrim once imported, else MI_Pax_PanelSlate and
	// SM_Pax_Hat_Fedora; the coat, collar and shades are added by APassengerCharacter
	StowawayLook = FPassengerRosterEntry(TEXT("S-01"), TEXT("Mr. Nobody"), TEXT("Nobody"), TEXT(""), TEXT(""),
		FLinearColor(FColor::FromHex(TEXT("3B3F47"))), -1);
	StowawayLook.DawdleChance = 0.0f;
	StowawayLook.WrongSeatChance = 0.0f;
}

EPassengerMoodBand FPassengerRunTuning::GetMoodBand(float Mood) const
{
	if (Mood >= BandMinHappy)
	{
		return EPassengerMoodBand::Happy;
	}
	if (Mood >= BandMinFine)
	{
		return EPassengerMoodBand::Fine;
	}
	if (Mood >= BandMinUneasy)
	{
		return EPassengerMoodBand::Uneasy;
	}
	if (Mood >= BandMinUpset)
	{
		return EPassengerMoodBand::Upset;
	}
	return EPassengerMoodBand::Furious;
}

float FPassengerRunTuning::GetFareMultiplier(EPassengerMoodBand Band) const
{
	switch (Band)
	{
	case EPassengerMoodBand::Happy:		return FareMultiplierHappy;
	case EPassengerMoodBand::Fine:		return FareMultiplierFine;
	case EPassengerMoodBand::Uneasy:	return FareMultiplierUneasy;
	case EPassengerMoodBand::Upset:		return FareMultiplierUpset;
	default:							return FareMultiplierFurious;
	}
}

bool FPassengerRosterEntry::GetDefaultLook(FName InPassengerId, TSoftObjectPtr<UMaterialInterface>& OutMaterial, TSoftObjectPtr<UStaticMesh>& OutHat)
{
	// Docs/Art/PassengerBoarding_Brief.md, "Default looks" (as changed in its review): every hat silhouette + body value
	// pair is used once. /Game/Art/FirstPlayable/Materials and /Meshes are in DirectoriesToAlwaysCook.
	struct FPaxDefaultLookRow
	{
		const TCHAR* Id;
		const TCHAR* Material;
		const TCHAR* Hat;
	};
	static const FPaxDefaultLookRow PaxDefaultLooks[] = {
		{ TEXT("P-01"), TEXT("MI_Pax_Regolith"), TEXT("SM_Pax_Hat_Pillbox") },
		{ TEXT("P-02"), TEXT("MI_Pax_SunsetHaze"), TEXT("SM_Pax_Hat_Fedora") },
		{ TEXT("P-03"), TEXT("MI_Pax_PanelSlate"), TEXT("SM_Pax_Hat_SunHat") },
		{ TEXT("P-04"), TEXT("MI_Pax_WalnutVeneer"), TEXT("SM_Pax_Hat_Bowler") },
		{ TEXT("P-05"), TEXT("MI_Pax_WalnutVeneer"), TEXT("SM_Pax_Hat_Pillbox") },
		{ TEXT("P-06"), TEXT("MI_Pax_StationPanel"), TEXT("SM_Pax_Hat_Bowler") },
	};

	for (const FPaxDefaultLookRow& Row : PaxDefaultLooks)
	{
		if (InPassengerId == FName(Row.Id))
		{
			OutMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/Materials/%s.%s"), Row.Material, Row.Material)));
			OutHat = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/Meshes/%s.%s"), Row.Hat, Row.Hat)));
			return true;
		}
	}
	return false;
}
