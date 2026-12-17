// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Flight/PilotSeat.h"
#include "CopilotSeat.generated.h"

/**
 *  The copilot's chair (ship layout L3, Docs/ShipLayout_Plan.md section 2 "The copilot seat: now"; Docs/Art/
 *  ShipLayout_Brief.md section 14): the pilot seat's rules without the nav controls. Sit with Use; the camera sits at the
 *  seat's CopilotEye; Use reaches AUTO and the radar RANGE knob on the centre pedestal; the HUD shows a read-only panel
 *  line (AUTO, speed, fuel, hull, CREW OUTSIDE); Space or Use on nothing gets up; the server gets you up if you are pushed
 *  60 cm out of it or drop. One person per seat; the pilot seat stays the only one that flies.
 *
 *  Server: who is seated (APilotSeat's replicated state and watchdog). Owning client: camera, look limits (+-110 yaw,
 *  -45 to +50 pitch, default -8), the Space key. Every machine: the seated pose.
 *  Mesh: /Game/Art/FirstPlayable/Meshes/SM_FlightDeck_CopilotSeat (soft; until it is imported the pilot seat's mesh stands
 *  in, with the brief's eye and stand-up points). Place it at the console's CopilotSeat socket (AFlightDeckConsole's
 *  LinkedCopilotSeat and "Snap Linked Actors").
 */
UCLASS()
class TOTHEMOON_API ACopilotSeat : public APilotSeat
{
	GENERATED_BODY()

public:

	ACopilotSeat();
};
