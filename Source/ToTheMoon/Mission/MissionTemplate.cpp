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

	// Stage 13 (Docs/PassengerExtras_Plan.md section 3; Data/Milestone4_Passengers.csv): 300 s soft timer, fee 200
	constexpr float ShoreLeaveSeconds = 300.0f;
	constexpr int32 ShoreLeaveLateFee = 200;

	// The flight length (Docs/ArrivalUnload_Plan.md, Decision 1): Cruise ends by itself, In-flight Events blips past
	// on cargo runs (no events yet). Stage 11 (Docs/PassengerExtras_Plan.md section 4; CSV Event.InFlightEventsSeconds.
	// Passenger): 30 s on passenger and mixed runs, the blowout's window.
	constexpr float CruiseAutoAdvanceSeconds = 45.0f;
	constexpr float InFlightEventsAutoAdvanceSeconds = 1.0f;
	constexpr float InFlightEventsPassengerAutoAdvanceSeconds = 30.0f;

	// Passenger runs: the ticket check (stage 8, Docs/PassengerExtras_Plan.md section 5) is 60 s of flight, then moves on
	// by itself (punching works in any flight phase). Shore leave (stage 13) never auto-advances: "All aboard!" after the
	// recall horn moves it on to Refuel (UShoreLeaveComponent), or the launch key departs from it.
	constexpr float TicketCheckAutoAdvanceSeconds = 60.0f;
	constexpr float ShoreLeaveAutoAdvanceSeconds = 0.0f;

	// Mixed runs (stage 14a, Docs/MixedRuns_Plan.md; Data/Milestone5_Mixed.csv) without a DA_Mission_Mixed asset play as
	// the planned asset: one 250 s boarding window for crates, passengers and the oversize item (late fee 250, the boarding fee), Cruise
	// 120 s as the passenger template (Data/Milestone4_Passengers.csv CruiseSeconds.Passenger), Gibby's Combo Saver
	// x0.85 on delivery pay and fares, contract "Depot Combo 001". Every other number is the shared default above.
	constexpr float MixedBoardingSeconds = 250.0f;
	constexpr int32 MixedBoardingLateFee = 250;
	constexpr float MixedCruiseAutoAdvanceSeconds = 120.0f;
	constexpr float MixedContractPayMultiplier = 0.85f;
}

TArray<FMissionPhaseEntry> UMissionTemplate::MakeDefaultPhases(EMissionRunType InRunType)
{
	using namespace TTMMissionTemplateDefaults;

	TArray<FMissionPhaseEntry> Result;

	const bool bMixed = InRunType == EMissionRunType::Mixed;

	// Pre-launch and flight, shared by every run type (a mixed run's one window is longer: crates and passengers)
	Result.Emplace(EMissionPhase::Boarding, bMixed ? MixedBoardingSeconds : BoardingSeconds, bMixed ? MixedBoardingLateFee : BoardingLateFee);
	Result.Emplace(EMissionPhase::PreflightChecks, PreflightChecksSeconds, PreflightChecksLateFee);
	Result.Emplace(EMissionPhase::Launch, 0.0f, 0);

	// Cargo runs skip the ticket check for now (crate inspection for stowaways comes in a later milestone)
	if (InRunType != EMissionRunType::Cargo)
	{
		Result.Emplace(EMissionPhase::TicketCheck, 0.0f, 0, TicketCheckAutoAdvanceSeconds);
	}

	// Cruise: services and moods on passenger runs (stage 10), the quiet re-strapping stretch on cargo runs. Passenger
	// runs get their 120 s from DA_Mission_Passenger; a mixed run without its asset gets it here.
	Result.Emplace(EMissionPhase::Cruise, 0.0f, 0, bMixed ? MixedCruiseAutoAdvanceSeconds : CruiseAutoAdvanceSeconds);
	Result.Emplace(EMissionPhase::InFlightEvents, 0.0f, 0,
		InRunType == EMissionRunType::Cargo ? InFlightEventsAutoAdvanceSeconds : InFlightEventsPassengerAutoAdvanceSeconds);

	// Arrival: docking at Gibby's Orbital Depot for the first destination
	Result.Emplace(EMissionPhase::Arrival, 0.0f, 0);

	if (InRunType != EMissionRunType::Passenger)
	{
		Result.Emplace(EMissionPhase::CargoUnload, CargoUnloadSeconds, CargoUnloadLateFee);
	}

	// Stage 14b: a mixed run's shore leave runs inside Cargo Unload (the Turnaround) on its own clock
	// (UMissionTemplate::ShoreClockSeconds / ShoreClockLateFee), so only passenger runs list Shore Leave
	if (InRunType == EMissionRunType::Passenger)
	{
		Result.Emplace(EMissionPhase::ShoreLeave, ShoreLeaveSeconds, ShoreLeaveLateFee, ShoreLeaveAutoAdvanceSeconds);
	}

	// No played return flight: refuel, then straight to payout
	Result.Emplace(EMissionPhase::Refuel, RefuelSeconds, RefuelLateFee);
	Result.Emplace(EMissionPhase::Payout, 0.0f, 0);

	return Result;
}

float UMissionTemplate::GetContractPayMultiplier(const UMissionTemplate* Template, EMissionRunType InRunType)
{
	if (Template)
	{
		return FMath::Max(0.0f, Template->ContractPayMultiplier);
	}
	return InRunType == EMissionRunType::Mixed ? TTMMissionTemplateDefaults::MixedContractPayMultiplier
		: GetDefault<UMissionTemplate>()->ContractPayMultiplier;
}

FText UMissionTemplate::GetContractName(const UMissionTemplate* Template, EMissionRunType InRunType)
{
	if (Template)
	{
		return Template->ContractName;
	}
	return InRunType == EMissionRunType::Mixed ? NSLOCTEXT("MissionTemplate", "DefaultMixedContractName", "Depot Combo 001")
		: GetDefault<UMissionTemplate>()->ContractName;
}

FText UMissionTemplate::GetDefaultDestinationName()
{
	return NSLOCTEXT("MissionTemplate", "DefaultDestination", "Gibby's Orbital Depot");
}

const UMissionTemplate* UMissionTemplate::OrDefaults(const UMissionTemplate* Template)
{
	return Template ? Template : GetDefault<UMissionTemplate>();
}
