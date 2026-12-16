// Copyright Epic Games, Inc. All Rights Reserved.

#include "Mission/MissionTemplate.h"

DEFINE_LOG_CATEGORY(LogMission);

namespace TTMMissionTemplateDefaults
{
	// PLACEHOLDER numbers for economy-designer (no Docs/Economy.md yet). Timers in seconds, fees in credits.
	// Designers override all of these by assigning a UMissionTemplate asset on the game mode.
	constexpr float BoardingSeconds = 180.0f;
	constexpr int32 BoardingLateFee = 500;

	// The "launch slot" (Docs/PreflightChecks_Plan.md, Decision 5): soft, so going over costs one fee
	constexpr float PreflightChecksSeconds = 90.0f;
	constexpr int32 PreflightChecksLateFee = 300;

	constexpr float CargoUnloadSeconds = 240.0f;
	constexpr int32 CargoUnloadLateFee = 750;

	constexpr float ShoreLeaveSeconds = 300.0f;
	constexpr int32 ShoreLeaveLateFee = 500;
}

TArray<FMissionPhaseEntry> UMissionTemplate::MakeDefaultPhases(EMissionRunType InRunType)
{
	using namespace TTMMissionTemplateDefaults;

	TArray<FMissionPhaseEntry> Result;

	// Pre-launch and flight, shared by every run type
	Result.Emplace(EMissionPhase::Boarding, BoardingSeconds, BoardingLateFee);
	Result.Emplace(EMissionPhase::PreflightChecks, PreflightChecksSeconds, PreflightChecksLateFee);
	Result.Emplace(EMissionPhase::Launch, 0.0f, 0);

	// Cargo runs skip the ticket check for now (crate inspection for stowaways comes in a later milestone)
	if (InRunType != EMissionRunType::Cargo)
	{
		Result.Emplace(EMissionPhase::TicketCheck, 0.0f, 0);
	}

	// Cruise: services and moods on passenger runs, the quiet re-strapping stretch on cargo runs
	Result.Emplace(EMissionPhase::Cruise, 0.0f, 0);
	Result.Emplace(EMissionPhase::InFlightEvents, 0.0f, 0);

	// Arrival: docking at Gibby's Orbital Depot for the first destination
	Result.Emplace(EMissionPhase::Arrival, 0.0f, 0);

	if (InRunType != EMissionRunType::Passenger)
	{
		Result.Emplace(EMissionPhase::CargoUnload, CargoUnloadSeconds, CargoUnloadLateFee);
	}

	if (InRunType != EMissionRunType::Cargo)
	{
		Result.Emplace(EMissionPhase::ShoreLeave, ShoreLeaveSeconds, ShoreLeaveLateFee);
	}

	// No played return flight: refuel, then straight to payout
	Result.Emplace(EMissionPhase::Refuel, 0.0f, 0);
	Result.Emplace(EMissionPhase::Payout, 0.0f, 0);

	return Result;
}
