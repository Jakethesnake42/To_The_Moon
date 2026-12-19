// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairTool.h"
#include "Repair/RepairToolHome.h"
#include "TicketPunch.generated.h"

/**
 *  Stage 8 (Docs/PassengerExtras_Plan.md section 5): the purser's ticket punch, 0.3 kg. A grabbable prop with a hook home
 *  on the purser's hook board (a repair tool of kind TicketPunch, so it gets the tool code's hook, snap-back, overboard
 *  loss and MissionStart reset). Lost value 0: a spare hangs on the board at the next MissionStart, no fee.
 *  Holding it, hold Use TicketPunchHoldSeconds on a passenger to punch their ticket (APassengerCharacter's Punch action).
 *  Art: SM_Tool_TicketPunch (sockets Grip, Hang, Die) when imported; a small grey block until then. The punch sound
 *  (SFX_TicketPunch) plays on the puncher's machine with the pass card (UTicketCheckComponent).
 */
UCLASS()
class TOTHEMOON_API ATicketPunch : public ARepairTool
{
	GENERATED_BODY()

public:

	ATicketPunch();

	/** Any side: the ticket punch Pawn holds, or null. */
	static ATicketPunch* GetHeldPunch(const APawn* Pawn);

	/** Any side: where the punch clicks (the art's Die socket, else the actor). */
	FVector GetDieLocation() const;
};

/**
 *  Stage 8: the purser's hook board on the cabin face of bulkhead B, starboard of the cockpit door, between the door
 *  frame and the toilet cubicle (Docs/PassengerExtras_Plan.md section 5, Docs/Art/Brief_CabinRefit.md section 5). Holds the
 *  ticket punch; stage 9 adds the walk-up fare ticket book's hook. +X out of the wall (toward the aisle).
 *  Art: SM_Cabin_PurserHooks (sockets Home_Punch, Home_TicketBook, Card) when imported; a grey board with a PURSER label
 *  until then. Placement (Docs/Art/Brief_Stage8_Stowaway.md section 2): pivot world (85, -2390, 125), yaw 90, on drop
 *  rods 10 cm off the bulkhead so the open cockpit door slides behind it.
 */
UCLASS()
class TOTHEMOON_API APursersHookBoard : public ARepairToolHome
{
	GENERATED_BODY()

public:

	APursersHookBoard();
};
