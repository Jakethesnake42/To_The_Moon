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
}
