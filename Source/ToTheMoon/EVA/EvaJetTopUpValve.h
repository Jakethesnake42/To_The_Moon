// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "EvaJetTopUpValve.generated.h"

class AEvaAirlock;
class UTextRenderComponent;

/**
 *  The JET TOP-UP valve (Docs/EVA_Plan.md "F6e: Suit thrusters", "4. Refilling", stage F6e-2): a brass hose bib on the
 *  hold's port wall by the rear-door CYCLE panel, within reach of both D-rings. A suited crew member inside the rear door
 *  plane holds Use (a continuous hold): the Gibby Jets tank fills from empty to full in ValveRefillSeconds (6 s, the
 *  airlock tuning); any fraction counts, so a short squeeze tops up a little. It works in a vented hold, so a spacewalker
 *  pulls in on the door ring, tops up and goes back out (a pit stop). Refused outside the door plane.
 *
 *  Server: the fill (Tick while someone holds it) sends the tank through TTMEvaPhysicsBridge::SetJetTank every
 *  FlushSeconds (a serial plus level to the owner, whose prediction jumps with it). Every machine: the prompt
 *  ("Refill your Gibby Jets", the HUD adds the tank's percent), the knob turning while held (PressedCount replicates).
 *  Free: no money line (Docs/EVA_Plan.md, "Free to refill").
 *
 *  Placeholder look until F6e-3: a hazard-orange plate, a round knob and a JET TOP-UP label. Like the airlock controls
 *  it faces +Z (out of the wall) with +X down. Placing: on the hold's port wall by the CYCLE panel, at chest height.
 */
UCLASS()
class TOTHEMOON_API AEvaJetTopUpValve : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AEvaJetTopUpValve();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual float GetUseProgressFor(const APlayerController* User) const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;

	virtual void Tick(float DeltaSeconds) override;

	/** Any side: WorldPoint is on the hold's side of the rear door plane (no airlock in the level: always). */
	bool IsInsideDoorPlane(const FVector& WorldPoint) const;

	/** Any side: why User can't fill here now (empty = they can). */
	FText GetRefusal(const APlayerController* User) const;

	/** Server: how many players are filling now. */
	int32 GetFillingCount() const { return Filling.Num(); }

protected:

	/** The airlock whose rear door plane counts (empty: the first in the level). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Jet Top-Up")
	TObjectPtr<AEvaAirlock> Airlock;

	/** Server: the fill goes to the owner this often (s): the HUD's figure climbs in about 4 % steps at 6 s a tank. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jet Top-Up", meta = (ClampMin = "0.05", Units = "Seconds"))
	float FlushSeconds = 0.25f;

	/** "JET TOP-UP" above the knob (placeholder until the valve art). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet Top-Up")
	TObjectPtr<UTextRenderComponent> Label;

private:

	AEvaAirlock* GetAirlock() const;

	/** Server: one flush of a filler's pending gas into their tank. True while they still want more. */
	bool FlushFill(APlayerController* User, float& InOutPendingPercent) const;

	/** Server: the players holding it, with the gas not yet sent (percent) and the time to the next flush. */
	struct FValveFill
	{
		float PendingPercent = 0.0f;
		float UntilFlush = 0.0f;
	};
	TMap<TWeakObjectPtr<APlayerController>, FValveFill> Filling;
};
