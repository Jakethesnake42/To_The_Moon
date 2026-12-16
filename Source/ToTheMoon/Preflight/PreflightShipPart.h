// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Preflight/PreflightTypes.h"
#include "PreflightShipPart.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UPreflightShipPart : public UInterface
{
	GENERATED_BODY()
};

/**
 *  A placed ship part that takes part in the pre-flight checklist: the hold door, door controls, tie-down points,
 *  cart bay, gyro toggle, fuel port, check buttons and the launch key.
 *
 *  UPreflightChecklistComponent (server) finds every actor with this interface at MissionStart:
 *   - ResetForNewMission puts the part back to its start state (Decision 7).
 *   - DebugMakeTrue (PreflightAllDone) does the job instantly.
 *   - GetPreflightTruth names the checklist item the part reports on and whether it is true right now. An item is on
 *     the mission's checklist only if some part reports it; with several parts for one item, all must be true.
 *  GetPreflightTruth reads replicated state only, so it gives the same answer on clients (ChecklistStatus).
 */
class IPreflightShipPart
{
	GENERATED_BODY()

public:

	/** Server: back to the start-of-mission state (called from the director's OnMissionStarted). */
	virtual void ResetForNewMission() {}

	/** Any side: false if this part reports no checklist item; else the item and its truth right now. */
	virtual bool GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const { return false; }

	/** Server debug (PreflightAllDone): make this part's item true right away. Add a line per thing done or refused. */
	virtual void DebugMakeTrue(TArray<FString>& OutLines) {}
};
