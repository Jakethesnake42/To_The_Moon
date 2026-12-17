// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UseInteractable.generated.h"

class APlayerController;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UUseInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 *  Something a player can Use (E / gamepad face button left), optionally by holding for a while.
 *  AToTheMoonPlayerController finds it with a line trace from the camera (Visibility channel) and runs the hold
 *  on the server: CanStartUse -> OnUseStarted -> (hold time) -> OnUseStopped(true) + OnUseCompleted,
 *  or OnUseStopped(false) if the player lets go, looks away or walks off.
 *
 *  Continuous hold (IsContinuousHold true; the pump handle, bracing the nozzle): the hold never completes. The server
 *  keeps it while the button is down, the player stays in reach and sight and CanContinueUse says yes, and calls
 *  OnUseStopped(false) when any of that ends (release, walked off, looked away, unpossessed, dropped out).
 *  GetUseHoldSeconds is ignored. The HUD shows "[E] Pump (hold)", then "Pump (holding)" while held.
 *  The target can end every hold on it with AToTheMoonPlayerController::ServerEndAllUsesOn.
 *
 *  Any side: GetUsePrompt / GetUseHoldSeconds / CanUse / IsContinuousHold (the HUD hint reads them). Server:
 *  everything else.
 */
class IUseInteractable
{
	GENERATED_BODY()

public:

	/** Short prompt for the HUD, e.g. "Ready to Launch". */
	virtual FText GetUsePrompt() const = 0;

	/** Seconds the Use input must be held. 0 = instant. Ignored for a continuous hold. */
	virtual float GetUseHoldSeconds() const { return 0.0f; }

	/**
	 *  Per player (stage 12: a passenger is "Serve" for a crew member holding a cup, "There, there" for the others).
	 *  The HUD and the Use hold always call these; the defaults return GetUsePrompt / GetUseHoldSeconds. Any side.
	 *  While User holds Use on it, the hold time for that User must not change (lock it in OnUseStarted).
	 */
	virtual FText GetUsePromptFor(const APlayerController* User) const { return GetUsePrompt(); }
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const { return GetUseHoldSeconds(); }

	/** Any side: a warning the HUD shows after the prompt, in amber ("0/4 crates aboard, the rest stay behind!").
	 *  True with empty text = the prompt itself is the warning (drawn amber, nothing added). Read replicated state only.
	 *  False = no warning. */
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const { return false; }

	/** Any side: progress (0..1) of a job a continuous hold works on (the weld on a plate), shown as a bar with the
	 *  prompt; < 0 = none (a continuous hold shows "(holding)"). */
	virtual float GetUseProgressFor(const APlayerController* User) const { return -1.0f; }

	/** Any side: true = held for as long as the player keeps it up (never completes). Must not change while held. */
	virtual bool IsContinuousHold() const { return false; }

	/** Server: polled 20 times a second while held (continuous and timed holds); false ends the hold (OnUseStopped(false)). */
	virtual bool CanContinueUse(const APlayerController* User) const { return true; }

	/**
	 *  Any side: can this be used right now? Read replicated state only, so the local HUD and the server agree.
	 *  False hides the HUD prompt. It is a hint: the server still decides with CanStartUse when Use is pressed.
	 */
	virtual bool CanUse(const APlayerController* User) const { return true; }

	/** Server: may this player start using it now? OutRefusal is sent to that player's console if not. */
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const { return true; }

	/** Server: a player started holding Use on this. */
	virtual void OnUseStarted(APlayerController* User) {}

	/** Server: that player stopped (bCompleted = held long enough; OnUseCompleted follows). Always false for a continuous hold. */
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) {}

	/** Server: the hold finished. Never called for a continuous hold. */
	virtual void OnUseCompleted(APlayerController* User) = 0;
};
