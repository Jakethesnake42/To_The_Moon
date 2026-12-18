// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/ShipDamageTypes.h"

DEFINE_LOG_CATEGORY(LogShipDamage);

#define LOCTEXT_NAMESPACE "ShipDamage"

FShipDamageTuning::FShipDamageTuning()
{
	// Data/Milestone4F_Damage.csv (economy-designer, 16 Dec 2026). Columns: repair Dented, Patched, Holed/Broken, fire crew;
	// hull loss Dented, Patched, Holed/Broken, on fire.
	Nose           = FShipZoneDamageTuning::Make(100, 200, 500,   0,   6, 8, 15, 0);
	CabinPort      = FShipZoneDamageTuning::Make( 75, 175, 450, 300,   6, 8, 15, 6);
	CabinStarboard = FShipZoneDamageTuning::Make( 75, 175, 450, 300,   6, 8, 15, 6);
	CargoHold      = FShipZoneDamageTuning::Make( 75, 150, 400,   0,   5, 7, 12, 0);
	EngineBay      = FShipZoneDamageTuning::Make(100, 225, 550, 300,   6, 9, 16, 8);
	ThrusterLeft   = FShipZoneDamageTuning::Make( 75,   0, 350,   0,   4, 0,  9, 0);
	ThrusterRight  = FShipZoneDamageTuning::Make( 75,   0, 350,   0,   4, 0,  9, 0);
	Antenna        = FShipZoneDamageTuning::Make( 50,   0, 300,   0,   3, 0,  9, 0);
}

const FShipZoneDamageTuning& FShipDamageTuning::GetZone(EShipDamageZone Zone) const
{
	switch (Zone)
	{
	case EShipDamageZone::Nose:				return Nose;
	case EShipDamageZone::CabinPort:		return CabinPort;
	case EShipDamageZone::CabinStarboard:	return CabinStarboard;
	case EShipDamageZone::CargoHold:		return CargoHold;
	case EShipDamageZone::EngineBay:		return EngineBay;
	case EShipDamageZone::ThrusterLeft:		return ThrusterLeft;
	case EShipDamageZone::ThrusterRight:	return ThrusterRight;
	case EShipDamageZone::Antenna:
	default:								return Antenna;
	}
}

int32 FShipDamageTuning::GetRepairPrice(EShipDamageZone Zone, EShipZoneState State) const
{
	const FShipZoneDamageTuning& Z = GetZone(Zone);
	switch (State)
	{
	case EShipZoneState::Dented:	return FMath::Max(0, Z.RepairDented);
	case EShipZoneState::Patched:	return ShipDamage::IsPartZone(Zone) ? 0 : FMath::Max(0, Z.RepairPatched);
	case EShipZoneState::Holed:		return FMath::Max(0, Z.RepairHoled);
	default:						return 0;
	}
}

int32 FShipDamageTuning::GetHullLoss(EShipDamageZone Zone, EShipZoneState State, bool bOnFire) const
{
	const FShipZoneDamageTuning& Z = GetZone(Zone);
	int32 Loss = 0;
	switch (State)
	{
	case EShipZoneState::Dented:	Loss = Z.HullLossDented; break;
	case EShipZoneState::Patched:	Loss = ShipDamage::IsPartZone(Zone) ? 0 : Z.HullLossPatched; break;
	case EShipZoneState::Holed:		Loss = Z.HullLossHoled; break;
	default:						break;
	}
	if (bOnFire && ShipDamage::CanZoneBurn(Zone))
	{
		Loss += Z.HullLossOnFire;
	}
	return FMath::Max(0, Loss);
}

float FShipDamageTuning::GetFireChance(EShipDamageZone Zone) const
{
	if (Zone == EShipDamageZone::EngineBay)
	{
		return FMath::Clamp(FireChanceEngineBay, 0.0f, 1.0f);
	}
	if (Zone == EShipDamageZone::CabinPort || Zone == EShipDamageZone::CabinStarboard)
	{
		return FMath::Clamp(FireChanceCabin, 0.0f, 1.0f);
	}
	return 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------

EShipDamageZone ShipDamage::ZoneFromIndex(int32 Index)
{
	return static_cast<EShipDamageZone>(FMath::Clamp(Index, 0, ZoneCount - 1));
}

namespace TTMShipDamageJunkSpots
{
	/** The piece's index (tray 0, tape 1, foil 2) for a JunkMask bit, or INDEX_NONE. */
	int32 JunkPieceIndex(uint8 PieceBit)
	{
		switch (PieceBit)
		{
		case ShipDamage::JunkTray:	return 0;
		case ShipDamage::JunkTape:	return 1;
		case ShipDamage::JunkFoil:	return 2;
		default:					return INDEX_NONE;
		}
	}
}

int32 ShipDamage::GetJunkSpot(uint8 JunkSpots, uint8 PieceBit)
{
	const int32 Piece = TTMShipDamageJunkSpots::JunkPieceIndex(PieceBit);
	return Piece == INDEX_NONE ? JunkSpotPilotFront : (JunkSpots >> (Piece * 2)) & 0x3;
}

uint8 ShipDamage::AssignJunkSpots(uint8 OldMask, uint8 OldSpots, uint8 NewMask)
{
	const uint8 Pieces[3] = { JunkTray, JunkTape, JunkFoil };
	uint8 Spots = 0;
	uint8 Taken = 0;
	// Pieces that stay keep their spot
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if ((OldMask & NewMask & Pieces[Index]) != 0)
		{
			const int32 Spot = GetJunkSpot(OldSpots, Pieces[Index]);
			Spots |= static_cast<uint8>(Spot << (Index * 2));
			Taken |= static_cast<uint8>(1 << Spot);
		}
	}
	// New pieces: the first free spot (the pilot's front pane, then the side pane, then higher on the front pane)
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if ((NewMask & Pieces[Index]) != 0 && (OldMask & Pieces[Index]) == 0)
		{
			int32 Spot = JunkSpotPilotFront;
			while (Spot < JunkSpotPilotFrontHigh && (Taken & (1 << Spot)) != 0)
			{
				++Spot;
			}
			Spots |= static_cast<uint8>(Spot << (Index * 2));
			Taken |= static_cast<uint8>(1 << Spot);
		}
	}
	return Spots;
}

bool ShipDamage::IsPartZone(EShipDamageZone Zone)
{
	return Zone == EShipDamageZone::ThrusterLeft || Zone == EShipDamageZone::ThrusterRight || Zone == EShipDamageZone::Antenna;
}

bool ShipDamage::CanZoneBurn(EShipDamageZone Zone)
{
	return Zone == EShipDamageZone::CabinPort || Zone == EShipDamageZone::CabinStarboard || Zone == EShipDamageZone::EngineBay;
}

bool ShipDamage::CanZoneLeakAir(EShipDamageZone Zone)
{
	return Zone == EShipDamageZone::Nose || Zone == EShipDamageZone::CabinPort || Zone == EShipDamageZone::CabinStarboard
		|| Zone == EShipDamageZone::CargoHold;
}

void ShipDamage::GetFireNeighbours(EShipDamageZone Zone, TArray<EShipDamageZone>& OutNeighbours)
{
	OutNeighbours.Reset();
	switch (Zone)
	{
	case EShipDamageZone::EngineBay:
		OutNeighbours = { EShipDamageZone::CargoHold, EShipDamageZone::ThrusterLeft, EShipDamageZone::ThrusterRight };
		break;
	case EShipDamageZone::CabinPort:
		OutNeighbours = { EShipDamageZone::Nose, EShipDamageZone::CargoHold, EShipDamageZone::CabinStarboard };
		break;
	case EShipDamageZone::CabinStarboard:
		OutNeighbours = { EShipDamageZone::Nose, EShipDamageZone::CargoHold, EShipDamageZone::CabinPort };
		break;
	default:
		break;
	}
}

int32 ShipDamage::GetStateSeverity(EShipZoneState State)
{
	switch (State)
	{
	case EShipZoneState::Dented:	return 1;
	case EShipZoneState::Patched:	return 2;
	case EShipZoneState::Holed:		return 3;
	default:						return 0;
	}
}

FText ShipDamage::GetZoneDisplayName(EShipDamageZone Zone)
{
	switch (Zone)
	{
	case EShipDamageZone::Nose:				return LOCTEXT("ZoneNose", "Nose and windshield");
	case EShipDamageZone::CabinPort:		return LOCTEXT("ZoneCabinPort", "Cabin, port");
	case EShipDamageZone::CabinStarboard:	return LOCTEXT("ZoneCabinStarboard", "Cabin, starboard");
	case EShipDamageZone::CargoHold:		return LOCTEXT("ZoneCargoHold", "Cargo hold");
	case EShipDamageZone::EngineBay:		return LOCTEXT("ZoneEngineBay", "Engine bay");
	case EShipDamageZone::ThrusterLeft:		return LOCTEXT("ZoneThrusterLeft", "Thruster, left");
	case EShipDamageZone::ThrusterRight:	return LOCTEXT("ZoneThrusterRight", "Thruster, right");
	case EShipDamageZone::Antenna:			return LOCTEXT("ZoneAntenna", "Antenna and sensor mast");
	default:								return LOCTEXT("ZoneUnknown", "Unknown zone");
	}
}

FText ShipDamage::GetStateDisplayName(EShipDamageZone Zone, EShipZoneState State)
{
	const bool bPart = IsPartZone(Zone);
	switch (State)
	{
	case EShipZoneState::Intact:	return LOCTEXT("StateIntact", "intact");
	case EShipZoneState::Dented:	return bPart ? LOCTEXT("StateBent", "bent") : LOCTEXT("StateDented", "dent");
	case EShipZoneState::Patched:	return LOCTEXT("StatePatched", "patched hole");
	case EShipZoneState::Holed:		return bPart ? LOCTEXT("StateBroken", "broken") : LOCTEXT("StateHoled", "open hole");
	case EShipZoneState::Fixed:		return LOCTEXT("StateFixed", "fixed");
	default:						return FText::GetEmpty();
	}
}

const TCHAR* ShipDamage::GetZoneId(EShipDamageZone Zone)
{
	switch (Zone)
	{
	case EShipDamageZone::Nose:				return TEXT("Nose");
	case EShipDamageZone::CabinPort:		return TEXT("CabinPort");
	case EShipDamageZone::CabinStarboard:	return TEXT("CabinStarboard");
	case EShipDamageZone::CargoHold:		return TEXT("CargoHold");
	case EShipDamageZone::EngineBay:		return TEXT("EngineBay");
	case EShipDamageZone::ThrusterLeft:		return TEXT("ThrusterLeft");
	case EShipDamageZone::ThrusterRight:	return TEXT("ThrusterRight");
	case EShipDamageZone::Antenna:			return TEXT("Antenna");
	default:								return TEXT("?");
	}
}

const TCHAR* ShipDamage::GetStateId(EShipDamageZone Zone, EShipZoneState State)
{
	switch (State)
	{
	case EShipZoneState::Intact:	return TEXT("Intact");
	case EShipZoneState::Dented:	return TEXT("Dented");
	case EShipZoneState::Patched:	return TEXT("Patched");
	case EShipZoneState::Holed:		return IsPartZone(Zone) ? TEXT("Broken") : TEXT("Holed");
	case EShipZoneState::Fixed:		return TEXT("Fixed");
	default:						return TEXT("?");
	}
}

bool ShipDamage::ParseZone(const FString& Text, EShipDamageZone& OutZone)
{
	const FString Key = Text.TrimStartAndEnd();
	for (int32 Index = 0; Index < ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ZoneFromIndex(Index);
		if (Key.Equals(GetZoneId(Zone), ESearchCase::IgnoreCase))
		{
			OutZone = Zone;
			return true;
		}
	}

	struct FShipZoneAlias { const TCHAR* Name; EShipDamageZone Zone; };
	static const FShipZoneAlias Aliases[] =
	{
		{ TEXT("Windshield"), EShipDamageZone::Nose },
		{ TEXT("Port"), EShipDamageZone::CabinPort },
		{ TEXT("Starboard"), EShipDamageZone::CabinStarboard },
		{ TEXT("Stbd"), EShipDamageZone::CabinStarboard },
		{ TEXT("Hold"), EShipDamageZone::CargoHold },
		{ TEXT("Engine"), EShipDamageZone::EngineBay },
		{ TEXT("ThrusterPort"), EShipDamageZone::ThrusterLeft },
		{ TEXT("ThrusterStarboard"), EShipDamageZone::ThrusterRight },
		{ TEXT("Left"), EShipDamageZone::ThrusterLeft },
		{ TEXT("Right"), EShipDamageZone::ThrusterRight },
		{ TEXT("Mast"), EShipDamageZone::Antenna },
		{ TEXT("Dish"), EShipDamageZone::Antenna }
	};
	for (const FShipZoneAlias& Alias : Aliases)
	{
		if (Key.Equals(Alias.Name, ESearchCase::IgnoreCase))
		{
			OutZone = Alias.Zone;
			return true;
		}
	}
	return false;
}

EShipZoneFixedBy ShipDamage::GetDefaultFixedBy(EShipDamageZone Zone)
{
	switch (Zone)
	{
	case EShipDamageZone::ThrusterLeft:
	case EShipDamageZone::ThrusterRight:	return EShipZoneFixedBy::Bolted;
	case EShipDamageZone::Antenna:			return EShipZoneFixedBy::Reseated;
	default:								return EShipZoneFixedBy::Riveted;
	}
}

const TCHAR* ShipDamage::GetFixedById(EShipZoneFixedBy FixedBy)
{
	switch (FixedBy)
	{
	case EShipZoneFixedBy::Riveted:		return TEXT("riveted");
	case EShipZoneFixedBy::BangedOut:	return TEXT("banged out");
	case EShipZoneFixedBy::Bolted:		return TEXT("bolted");
	case EShipZoneFixedBy::Reseated:	return TEXT("reseated");
	default:							return TEXT("none");
	}
}

#undef LOCTEXT_NAMESPACE
