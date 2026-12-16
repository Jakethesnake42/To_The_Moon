// Copyright Epic Games, Inc. All Rights Reserved.

#include "Mission/MissionTemplate.h"

DEFINE_LOG_CATEGORY(LogMission);

namespace TTMMissionTemplateDefaults
{
	// Numbers from economy-designer: Docs/Economy.md and Data/Milestone3_Economy.csv (Shore Leave is still a
	// placeholder). Timers in seconds, fees in credits. A UMissionTemplate asset on the game mode overrides all of these.
	constexpr float BoardingSeconds = 180.0f;
	constexpr int32 BoardingLateFee = 250;

	// The "launch slot" (Docs/PreflightChecks_Plan.md, Decision 5): soft, so going over costs one fee
	constexpr float PreflightChecksSeconds = 90.0f;
	constexpr int32 PreflightChecksLateFee = 150;

	constexpr float CargoUnloadSeconds = 240.0f;
	constexpr int32 CargoUnloadLateFee = 250;

	// The pump slot (Docs/RefuelPayout_Plan.md, Decision 5): the gentlest late fee, it is the last job
	constexpr float RefuelSeconds = 120.0f;
	constexpr int32 RefuelLateFee = 100;

	constexpr float ShoreLeaveSeconds = 300.0f;
	constexpr int32 ShoreLeaveLateFee = 500;

	// The flight length (Docs/ArrivalUnload_Plan.md, Decision 1): Cruise ends by itself, In-flight Events blips past
	// until the events stage gives it content. Cargo and Mixed runs only, as in the plan.
	constexpr float CruiseAutoAdvanceSeconds = 45.0f;
	constexpr float InFlightEventsAutoAdvanceSeconds = 1.0f;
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
	const bool bAutoFlight = InRunType != EMissionRunType::Passenger;
	Result.Emplace(EMissionPhase::Cruise, 0.0f, 0, bAutoFlight ? CruiseAutoAdvanceSeconds : 0.0f);
	Result.Emplace(EMissionPhase::InFlightEvents, 0.0f, 0, bAutoFlight ? InFlightEventsAutoAdvanceSeconds : 0.0f);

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
	Result.Emplace(EMissionPhase::Refuel, RefuelSeconds, RefuelLateFee);
	Result.Emplace(EMissionPhase::Payout, 0.0f, 0);

	return Result;
}

FText UMissionTemplate::GetDefaultDestinationName()
{
	return NSLOCTEXT("MissionTemplate", "DefaultDestination", "Gibby's Orbital Depot");
}

const UMissionTemplate* UMissionTemplate::OrDefaults(const UMissionTemplate* Template)
{
	return Template ? Template : GetDefault<UMissionTemplate>();
}
