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
		default:							return TEXT("Tool");
		}
	}

	bool ParseToolId(const FString& Text, ERepairToolKind& OutKind)
	{
		const FString Trimmed = Text.TrimStartAndEnd();
		for (const ERepairToolKind Kind : { ERepairToolKind::PatchPlate, ERepairToolKind::Welder, ERepairToolKind::DuctTape,
			ERepairToolKind::Wrench, ERepairToolKind::Extinguisher })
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
