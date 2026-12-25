// Copyright Epic Games, Inc. All Rights Reserved.

#include "Repair/RepairTypes.h"

DEFINE_LOG_CATEGORY(LogShipRepair);

#define LOCTEXT_NAMESPACE "ShipRepair"

int32 FShipRepairTuning::GetLostValue(ERepairToolKind Kind) const
{
	switch (Kind)
	{
	case ERepairToolKind::PatchPlate:	return LostValuePlate;
	case ERepairToolKind::Welder:		return LostValueWelder;
	case ERepairToolKind::DuctTape:		return LostValueDuctTape;
	case ERepairToolKind::Wrench:		return LostValueWrench;
	case ERepairToolKind::Extinguisher:	return LostValueExtinguisher;
	case ERepairToolKind::Mallet:		return LostValueMallet;
	case ERepairToolKind::RivetGun:		return LostValueRivetGun;
	case ERepairToolKind::Scraper:		return LostValueScraper;
	case ERepairToolKind::PryBar:		return LostValuePryBar;
	case ERepairToolKind::HullPlate:	return LostValueHullPlate;
	case ERepairToolKind::AirCanister:	return LostValueAirCanister;
	default:							return 0;
	}
}

float FShipRepairTuning::GetFoamSecondsToPutOut(EShipDamageZone Zone) const
{
	return Zone == EShipDamageZone::EngineBay ? FoamSecondsEngineBay : FoamSecondsCabin;
}

namespace ShipRepair
{
	bool HasPlateJob(EShipDamageZone Zone)
	{
		return Zone == EShipDamageZone::Nose || Zone == EShipDamageZone::CabinPort || Zone == EShipDamageZone::CabinStarboard
			|| Zone == EShipDamageZone::CargoHold;
	}

	FText GetToolDisplayName(ERepairToolKind Kind)
	{
		switch (Kind)
		{
		case ERepairToolKind::PatchPlate:	return LOCTEXT("ToolPlate", "Patch plate");
		case ERepairToolKind::Welder:		return LOCTEXT("ToolWelder", "Welder");
		case ERepairToolKind::DuctTape:		return LOCTEXT("ToolTape", "Duct tape");
		case ERepairToolKind::Wrench:		return LOCTEXT("ToolWrench", "Wrench");
		case ERepairToolKind::Extinguisher:	return LOCTEXT("ToolExtinguisher", "Extinguisher");
		case ERepairToolKind::Mallet:		return LOCTEXT("ToolMallet", "Hull mallet");
		case ERepairToolKind::RivetGun:		return LOCTEXT("ToolRivetGun", "Rivet gun");
		case ERepairToolKind::Scraper:		return LOCTEXT("ToolScraper", "Scraper");
		case ERepairToolKind::PryBar:		return LOCTEXT("ToolPryBar", "Pry bar");
		case ERepairToolKind::HullPlate:	return LOCTEXT("ToolHullPlate", "Hull plate");
		case ERepairToolKind::TicketPunch:	return LOCTEXT("ToolTicketPunch", "Ticket punch");
		case ERepairToolKind::TicketBook:	return LOCTEXT("ToolTicketBook", "Walk-up ticket book");
		case ERepairToolKind::AirCanister:	return LOCTEXT("ToolAirCanister", "Spare air canister");
		default:							return LOCTEXT("ToolUnknown", "Tool");
		}
	}

	const TCHAR* GetToolId(ERepairToolKind Kind)
	{
		switch (Kind)
		{
		case ERepairToolKind::PatchPlate:	return TEXT("Plate");
		case ERepairToolKind::Welder:		return TEXT("Welder");
		case ERepairToolKind::DuctTape:		return TEXT("Tape");
		case ERepairToolKind::Wrench:		return TEXT("Wrench");
		case ERepairToolKind::Extinguisher:	return TEXT("Extinguisher");
		case ERepairToolKind::Mallet:		return TEXT("Mallet");
		case ERepairToolKind::RivetGun:		return TEXT("RivetGun");
		case ERepairToolKind::Scraper:		return TEXT("Scraper");
		case ERepairToolKind::PryBar:		return TEXT("PryBar");
		case ERepairToolKind::HullPlate:	return TEXT("HullPlate");
		case ERepairToolKind::TicketPunch:	return TEXT("TicketPunch");
		case ERepairToolKind::TicketBook:	return TEXT("TicketBook");
		case ERepairToolKind::AirCanister:	return TEXT("AirCanister");
		default:							return TEXT("Tool");
		}
	}

	bool ParseToolId(const FString& Text, ERepairToolKind& OutKind)
	{
		const FString Trimmed = Text.TrimStartAndEnd();
		for (const ERepairToolKind Kind : { ERepairToolKind::PatchPlate, ERepairToolKind::Welder, ERepairToolKind::DuctTape,
			ERepairToolKind::Wrench, ERepairToolKind::Extinguisher, ERepairToolKind::Mallet, ERepairToolKind::RivetGun,
			ERepairToolKind::Scraper, ERepairToolKind::PryBar, ERepairToolKind::HullPlate, ERepairToolKind::TicketPunch, ERepairToolKind::TicketBook,
			ERepairToolKind::AirCanister })
		{
			if (Trimmed.Equals(GetToolId(Kind), ESearchCase::IgnoreCase))
			{
				OutKind = Kind;
				return true;
			}
		}
		if (Trimmed.Equals(TEXT("PatchPlate"), ESearchCase::IgnoreCase))
		{
			OutKind = ERepairToolKind::PatchPlate;
			return true;
		}
		if (Trimmed.Equals(TEXT("DuctTape"), ESearchCase::IgnoreCase))
		{
			OutKind = ERepairToolKind::DuctTape;
			return true;
		}
		return false;
	}
}

#undef LOCTEXT_NAMESPACE
