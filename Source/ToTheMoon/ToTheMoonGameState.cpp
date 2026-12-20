// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonGameState.h"
#include "Mission/MissionDirectorComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Refuel/RefuelComponent.h"
#include "Payout/PayoutComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Damage/AirLeakComponent.h"
#include "Physics/RepairPhysicsComponent.h"
#include "Repair/ShipRepairComponent.h"
#include "EVA/EvaJobComponent.h"
#include "Docking/DockingControlComponent.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Passengers/InFlightEventComponent.h"
#include "Passengers/TicketCheckComponent.h"
#include "Physics/PeoplePullComponent.h"
#include "Company/CompanyComponent.h"
#include "Preflight/GibbyGroundComponent.h"

AToTheMoonGameState::AToTheMoonGameState()
{
	MissionDirector = CreateDefaultSubobject<UMissionDirectorComponent>(TEXT("MissionDirector"));
	CargoManifest = CreateDefaultSubobject<UCargoManifestComponent>(TEXT("CargoManifest"));
	PreflightChecklist = CreateDefaultSubobject<UPreflightChecklistComponent>(TEXT("PreflightChecklist"));
	LaunchSequence = CreateDefaultSubobject<ULaunchSequenceComponent>(TEXT("LaunchSequence"));
	ArrivalSequence = CreateDefaultSubobject<UArrivalSequenceComponent>(TEXT("ArrivalSequence"));
	CargoDelivery = CreateDefaultSubobject<UCargoDeliveryComponent>(TEXT("CargoDelivery"));
	Refuel = CreateDefaultSubobject<URefuelComponent>(TEXT("Refuel"));
	Payout = CreateDefaultSubobject<UPayoutComponent>(TEXT("Payout"));
	PassengerManifest = CreateDefaultSubobject<UPassengerManifestComponent>(TEXT("PassengerManifest"));
	ShipNav = CreateDefaultSubobject<UShipNavComponent>(TEXT("ShipNav"));
	ShipDamage = CreateDefaultSubobject<UShipDamageComponent>(TEXT("ShipDamage"));
	AsteroidField = CreateDefaultSubobject<UAsteroidFieldComponent>(TEXT("AsteroidField"));
	// F5c air leak (physics-netcode): found through UAirLeakComponent::Get, so it needs no member here
	CreateDefaultSubobject<UAirLeakComponent>(TEXT("AirLeak"));
	// F5a/F5b repair physics (physics-netcode): the plate brace, foam push, tools out of the door; found through URepairPhysicsComponent::Get
	CreateDefaultSubobject<URepairPhysicsComponent>(TEXT("RepairPhysics"));
	ShipRepair = CreateDefaultSubobject<UShipRepairComponent>(TEXT("ShipRepair"));
	// F6b outside jobs: found through UEvaJobComponent::Get, so it needs no member here
	CreateDefaultSubobject<UEvaJobComponent>(TEXT("EvaJobs"));
	// F7 docking station rules: found through UDockingControlComponent::Get, so it needs no member here
	CreateDefaultSubobject<UDockingControlComponent>(TEXT("DockingControl"));
	// Stage 13 shore leave and the round-up: found through UShoreLeaveComponent::Get, so it needs no member here
	CreateDefaultSubobject<UShoreLeaveComponent>(TEXT("ShoreLeave"));
	// Stage 11 in-flight events (the rear door blowout): found through UInFlightEventComponent::Get, so it needs no member here
	CreateDefaultSubobject<UInFlightEventComponent>(TEXT("InFlightEvents"));
	// Stage 11 people pull (physics-netcode): found through UPeoplePullComponent::Get, so it needs no member here
	CreateDefaultSubobject<UPeoplePullComponent>(TEXT("PeoplePull"));
	// Stage 8 ticket check and stowaway: found through UTicketCheckComponent::Get, so it needs no member here
	CreateDefaultSubobject<UTicketCheckComponent>(TEXT("TicketCheck"));
	// Milestone 5 R1 the company and its bank (the host's save): found through UCompanyComponent::Get, so it needs no member here
	CreateDefaultSubobject<UCompanyComponent>(TEXT("Company"));
	// Earth launch E3 Gibby Ground (clearance, taxi fees, stop bar): found through UGibbyGroundComponent::Get
	CreateDefaultSubobject<UGibbyGroundComponent>(TEXT("GibbyGround"));

	// The nav state is one compact snapshot per 30 Hz sim step (Docs/ShipFlightDamage_Plan.md F1); AInfo's default is
	// 10 Hz. Unchanged properties cost nothing on the wire, so the rest of the game state is not resent more often.
	SetNetUpdateFrequency(30.0f);
}
