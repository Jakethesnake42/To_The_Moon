// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairToolHome.h"
#include "EvaToolBoard.generated.h"

/**
 *  F6b: the outside tool board (Docs/EVA_Plan.md "The outside jobs (F6b)", Docs/Art/EVA_Brief.md section 13): the hull
 *  mallet, the rivet gun, the scraper, the pry bar and a second wrench, each on its own hook. The hold is the airlock
 *  (Docs/ShipLayout_Plan.md), so it hangs in the hold by the rear door, beside the hull plate rack.
 *  A repair tool home like the locker (replicated; the server spawns the tools; MissionStart sends them home, refills the
 *  rivet gun's battery and replaces lost ones). A lanyard tool let go within its snap distance of its hook goes back on
 *  and comes off the belt (ARepairTool::ReturnHome calls the bridge's UnclipToolLanyard).
 *  Placing: pivot = the board's bottom centre on the wall, +X out of the wall (into the hold), +Z up; it needs 1.2 x 1.0 m
 *  of flat wall and 15 cm clear above its top right corner (the scraper's head). Art: SM_Airlock_ToolBoard (soft path),
 *  sockets Home_Mallet, Home_RivetGun, Home_Scraper, Home_PryBar, Home_Wrench.
 */
UCLASS()
class TOTHEMOON_API AEvaToolBoard : public ARepairToolHome
{
	GENERATED_BODY()

public:

	AEvaToolBoard();
};
