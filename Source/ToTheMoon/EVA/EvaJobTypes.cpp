// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaJobTypes.h"
#include "EVA/EvaJobComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Repair/RepairTool.h"

#define LOCTEXT_NAMESPACE "EvaJobTypes"

uint8 FEvaZoneJobNetState::GetStrokes(uint8 JunkBit) const
{
	switch (JunkBit)
	{
	case ShipDamage::JunkTray:	return StrokesTray;
	case ShipDamage::JunkTape:	return StrokesTape;
	case ShipDamage::JunkFoil:	return StrokesFoil;
	default:					return 0;
	}
}

void FEvaZoneJobNetState::SetStrokes(uint8 JunkBit, uint8 Value)
{
	switch (JunkBit)
	{
	case ShipDamage::JunkTray:	StrokesTray = Value; break;
	case ShipDamage::JunkTape:	StrokesTape = Value; break;
	case ShipDamage::JunkFoil:	StrokesFoil = Value; break;
	default:					break;
	}
}

void FEvaZoneJobNetState::ClearProgress()
{
	Hits = 0;
	Rivets = 0;
	Bolts = 0;
	StrokesTray = 0;
	StrokesTape = 0;
	StrokesFoil = 0;
	PryProgress = 0.0f;
	bPrying = false;
	bPlateSeated = false;
	bPlateClamped = false;
	SeatedPlate = nullptr;
	bDishSeated = false;
	PlateSeatedTime = -1.0;
	LastHitTime = -1.0;
}

namespace TTMEvaJobs
{
	bool HasLanyardKind(ERepairToolKind Kind)
	{
		return Kind == ERepairToolKind::Mallet || Kind == ERepairToolKind::RivetGun || Kind == ERepairToolKind::Scraper
			|| Kind == ERepairToolKind::PryBar || Kind == ERepairToolKind::Wrench;
	}

	bool HasLanyard(const ARepairTool* Tool)
	{
		return Tool && HasLanyardKind(Tool->GetToolKind());
	}

	bool IsKeptOutside(const ARepairTool* Tool)
	{
		if (!Tool)
		{
			return false;
		}
		if (HasLanyard(Tool) && TTMEvaPhysicsBridge::IsToolLanyardClipped(Tool))
		{
			return true;
		}
		const UEvaJobComponent* Jobs = Tool->GetToolKind() == ERepairToolKind::HullPlate ? UEvaJobComponent::Get(Tool) : nullptr;
		return Jobs && Jobs->IsPlateSeatedOnAJob(Tool);
	}

	bool GetToolForStep(EEvaJobStep Step, ERepairToolKind& OutKind)
	{
		switch (Step)
		{
		case EEvaJobStep::Hit:			OutKind = ERepairToolKind::Mallet; return true;
		case EEvaJobStep::PlacePlate:	OutKind = ERepairToolKind::HullPlate; return true;
		case EEvaJobStep::Rivet:		OutKind = ERepairToolKind::RivetGun; return true;
		case EEvaJobStep::Scrape:		OutKind = ERepairToolKind::Scraper; return true;
		case EEvaJobStep::Pry:			OutKind = ERepairToolKind::PryBar; return true;
		case EEvaJobStep::Bolt:			OutKind = ERepairToolKind::Wrench; return true;
		default:						return false;
		}
	}

	FText GetToolMarkerText(ERepairToolKind Kind)
	{
		switch (Kind)
		{
		case ERepairToolKind::Mallet:		return LOCTEXT("MarkMallet", "MALLET");
		case ERepairToolKind::RivetGun:		return LOCTEXT("MarkRivetGun", "RIVET GUN");
		case ERepairToolKind::Scraper:		return LOCTEXT("MarkScraper", "SCRAPER");
		case ERepairToolKind::PryBar:		return LOCTEXT("MarkPryBar", "PRY BAR");
		case ERepairToolKind::Wrench:		return LOCTEXT("MarkWrench", "WRENCH");
		case ERepairToolKind::HullPlate:	return LOCTEXT("MarkHullPlate", "HULL PLATE");
		default:							return LOCTEXT("MarkTool", "TOOL");
		}
	}

	const uint8* GetJunkBits(int32& OutCount)
	{
		static const uint8 Bits[] = { ShipDamage::JunkTray, ShipDamage::JunkTape, ShipDamage::JunkFoil };
		OutCount = UE_ARRAY_COUNT(Bits);
		return Bits;
	}

	const TCHAR* GetJunkId(uint8 JunkBit)
	{
		switch (JunkBit)
		{
		case ShipDamage::JunkTray:	return TEXT("tray");
		case ShipDamage::JunkTape:	return TEXT("tape");
		case ShipDamage::JunkFoil:	return TEXT("foil");
		default:					return TEXT("junk");
		}
	}
}

#undef LOCTEXT_NAMESPACE
