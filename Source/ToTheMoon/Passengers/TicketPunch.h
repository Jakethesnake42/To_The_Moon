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
 *  Art: SM_Tool_TicketPunch_Body (sockets Grip, Hang, Die, Lever) with SM_Tool_TicketPunch_Lever on Lever (it squeezes
 *  shut, pitch +12, at each punch); a small grey block until then. The punch sound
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

	/** Local, every machine: the lever squeezes shut and springs back (a ticket was just punched with it). */
	void PlaySqueeze();

protected:

	virtual void OnToolArtApplied() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The moving lever on the body's Lever socket. */
	UPROPERTY(VisibleAnywhere, Category = "Ticket Punch")
	TObjectPtr<UStaticMeshComponent> Lever;

	UPROPERTY(EditDefaultsOnly, Category = "Ticket Punch|Art")
	TSoftObjectPtr<UStaticMesh> LeverMesh;

	/** The squeeze: shut at this pitch about the Lever socket, over SqueezeSeconds there and back. */
	UPROPERTY(EditDefaultsOnly, Category = "Ticket Punch|Art", meta = (Units = "Degrees"))
	float SqueezePitchDeg = 12.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Ticket Punch|Art", meta = (ClampMin = "0.05", Units = "Seconds"))
	float SqueezeSeconds = 0.25f;

private:

	void TickSqueeze();

	FTimerHandle SqueezeTimer;
	double SqueezeStartTime = -1.0;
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

protected:

	/** Stage 9: the book's halo on with the board art (the stage 8 ON ORDER card is gone from the level). */
	virtual void OnHomeArtApplied() override;

	/** SM_Cabin_PurserHooks_BookHalo at the board's pivot: the book hangs over it; with the book gone it says "book here". */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TObjectPtr<UStaticMeshComponent> BookHalo;
};
