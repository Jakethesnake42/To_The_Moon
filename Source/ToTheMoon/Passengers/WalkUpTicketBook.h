// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairTool.h"
#include "WalkUpTicketBook.generated.h"

/**
 *  Stage 9 (Docs/PassengerExtras_Plan.md section 6; Docs/Art/Brief_Stage9_Lever.md section 4): the walk-up fare ticket
 *  book, 0.4 kg, on hook B of the purser's board (APursersHookBoard, socket Home_TicketBook). A repair tool of kind
 *  TicketBook, so it gets the tool code's hook, snap-back, overboard loss and MissionStart reset; lost value 0.
 *  Holding it, hold Use TicketOfferHoldSeconds (1 s) on a caught stowaway (seated, standing or led) to offer a ticket
 *  (APassengerCharacter's OfferTicket action; the roll is UPassengerManifestComponent's, on the server).
 *  Art: SM_Tool_TicketBook (sockets Grip, Hang), a teal-backed 12 x 20 x 3.2 pad; a small teal block until then.
 */
UCLASS()
class TOTHEMOON_API AWalkUpTicketBook : public ARepairTool
{
	GENERATED_BODY()

public:

	AWalkUpTicketBook();

	/** Any side: the ticket book Pawn holds, or null. */
	static AWalkUpTicketBook* GetHeldBook(const APawn* Pawn);
};
