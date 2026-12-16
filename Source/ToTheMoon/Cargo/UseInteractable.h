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
 *  Any side: GetUsePrompt / GetUseHoldSeconds / CanUse (the HUD hint reads them). Server: everything else.
 */
class IUseInteractable
{
	GENERATED_BODY()

public:

	/** Short prompt for the HUD, e.g. "Ready to Launch". */
	virtual FText GetUsePrompt() const = 0;

	/** Seconds the Use input must be held. 0 = instant. */
	virtual float GetUseHoldSeconds() const { return 0.0f; }

	/**
	 *  Any side: can this be used right now? Read replicated state only, so the local HUD and the server agree.
	 *  False hides the HUD prompt. It is a hint: the server still decides with CanStartUse when Use is pressed.
	 */
	virtual bool CanUse(const APlayerController* User) const { return true; }

	/** Server: may this player start using it now? OutRefusal is sent to that player's console if not. */
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const { return true; }

	/** Server: a player started holding Use on this. */
	virtual void OnUseStarted(APlayerController* User) {}

	/** Server: that player stopped (bCompleted = held long enough; OnUseCompleted follows). */
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) {}

	/** Server: the hold finished. */
	virtual void OnUseCompleted(APlayerController* User) = 0;
};
