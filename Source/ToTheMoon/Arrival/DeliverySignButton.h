// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "DeliverySignButton.generated.h"

class UAudioComponent;
class USoundBase;

/**
 *  SIGN FOR DELIVERY, the button on the depot desk beside the delivery pad (Docs/ArrivalUnload_Plan.md, Decision 5).
 *  Any crew member holds Use on it to end Cargo Unload: AllDeliveredHoldSeconds (1 s) when every crate still to deliver
 *  is on the pad, UndeliveredHoldSeconds (3 s) with a buzzer otherwise. Never blocked: signing with crates aboard is the
 *  "we give up" option (each one is charged as undelivered at the freeze). Built like ALaunchKey.
 *
 *  Server: refuses outside Cargo Unload with a [Mission] message; on completion signs once (UCargoDeliveryComponent::
 *          TrySignDelivery advances the director; a second player finishing in the same frame finds the phase over).
 *          The hold time is read from a fresh tally when the first hold starts and kept until nobody holds it, so a crate
 *          rolling off the pad mid-hold does not change a running hold. The latched hold time replicates; clients use it
 *          as soon as it arrives (their bar re-reads the hold time every frame).
 *  Clients: prompt and hold time from the replicated receipt (and the latched hold), so the local bar and the server
 *          agree. The cap sinks while held; the buzzer plays on every machine while held with crates undelivered.
 *  Place it on the depot berth (tagged ShipExterior_Depot so it is only there while docked). Meshes on the Blueprint.
 */
UCLASS()
class ADeliverySignButton : public APreflightControlBase
{
	GENERATED_BODY()

public:

	ADeliverySignButton();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnPressedChanged() override;

	/** Hold time when every crate still to deliver is on the pad. Tuning (spec: 1 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sign Button", meta = (ClampMin = "0.1", Units = "Seconds"))
	float AllDeliveredHoldSeconds = 1.0f;

	/** Hold time with any crate still to deliver off the pad. Tuning (spec: 3 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sign Button", meta = (ClampMin = "0.1", Units = "Seconds"))
	float UndeliveredHoldSeconds = 3.0f;

	/** Played while the button is held with crates undelivered (looping is up to the sound). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sign Button")
	TObjectPtr<USoundBase> BuzzerSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign Button")
	TObjectPtr<UAudioComponent> BuzzerAudio;

private:

	/** Any side: crates still to deliver off the pad, from the replicated receipt. */
	int32 GetLiveUndelivered() const;

	/** Any side: the long hold applies (latched while held, live otherwise). */
	bool UsesLongHold() const;

	/** Server: crates still to deliver off the pad, counted now (not the last 4 Hz sample). */
	int32 CountUndeliveredNow() const;

	/** Any side: starts or stops the buzzer from the replicated pressed state. */
	void RefreshBuzzer();

	UFUNCTION()
	void OnRep_HoldLatch();

	/** Server: the hold time was latched when the first hold started (cleared when nobody holds it). Replicated. */
	UPROPERTY(ReplicatedUsing = OnRep_HoldLatch)
	bool bHoldLatched = false;

	/** Server: the hold time latched when the first hold started (1 s or 3 s). Replicated with the latch, so a client
	 *  whose tally copy is a moment stale shows and times the same hold as the server. */
	UPROPERTY(ReplicatedUsing = OnRep_HoldLatch)
	float LatchedHoldSeconds = 0.0f;

	/** Server: the undelivered count when the hold started (for the prompt while held). Replicated. */
	UPROPERTY(ReplicatedUsing = OnRep_HoldLatch)
	int32 LatchedUndelivered = 0;
};
