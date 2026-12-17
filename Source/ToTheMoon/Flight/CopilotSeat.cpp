// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/CopilotSeat.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"

ACopilotSeat::ACopilotSeat()
{
	bCopilotSeat = true;

	// The brief's sockets: CopilotEye (18, 0, 122) like the pilot's eye; ExitPoint (0, -80, 0) in the kit is the copilot's
	// right, outboard to starboard (UE +Y)
	EyeSocketName = FName(TEXT("CopilotEye"));
	ExitPointFallback = FVector(0.0f, 80.0f, 0.0f);
	if (ExitPoint)
	{
		ExitPoint->SetRelativeLocation(ExitPointFallback);
	}

	SeatMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_CopilotSeat")));
	FallbackSeatMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_PilotSeat")));

	// Docs/ShipLayout_Plan.md section 17: both seats can read the roof-hung Hull Status Board. Yaw 110 (not the plan's
	// 80): AUTO on the centre pedestal is about 88 deg to the copilot's left, and the Use line must reach it with margin.
	SeatedLookYawLimitDeg = 110.0f;
	SeatedLookPitchMinDeg = -45.0f;
	SeatedLookPitchMaxDeg = 50.0f;
}
