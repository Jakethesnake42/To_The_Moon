// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "FuelPortSocket.generated.h"

/**
 *  The fuel port on the hull's outer face (checklist item FUEL HOSE, Docs/PreflightChecks_Plan.md Decision 1).
 *  The ground crew left the nozzle plugged in: it starts locked into NozzleSocket (TTMShipMotionBridge::SetPropSecured).
 *  Hold Use on the port (UnplugHoldSeconds, 1 s) to unplug it: the nozzle is let go and pops out along the socket's
 *  forward axis (PopVelocityCmS) onto the dock. There is no re-plugging in this stage.
 *  Truth: the nozzle is not plugged in. MissionStart puts it back in the socket and locks it.
 *
 *  Server: plug state, the secure switch, the pop. Clients: bPlugged replicates (the prompt hides once unplugged).
 *  Set Nozzle on the placed instance, or leave it empty to use the actor whose Cargo Item id is NozzleItemId
 *  (NOZZLE). Place NozzleSocket where the plugged nozzle's pivot sits, its X axis pointing out of the hull, and turn
 *  the nozzle itself with NozzlePlugRotation.
 *  Meshes: Base Mesh = SM_Fuel_ShipPort (no moving part).
 */
UCLASS()
class AFuelPortSocket : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AFuelPortSocket();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override { return UnplugHoldSeconds; }
	virtual bool CanUse(const APlayerController* User) const override { return bPlugged; }
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;
	virtual bool GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const override;
	virtual void DebugMakeTrue(TArray<FString>& OutLines) override;

	/** Any side: the nozzle (the Nozzle property, or the actor with the NOZZLE cargo item id). */
	AActor* GetNozzle() const;

	/** Any side: still plugged in (replicated). Stage 3d rips the hose at launch if so. */
	bool IsPlugged() const { return bPlugged; }

	/** Server: unplugs and pops the nozzle out (bPop false = just let it go, e.g. the hose rip in stage 3d). */
	void Unplug(bool bPop, const TCHAR* Why);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Where the plugged-in nozzle sits (its pivot); X points out of the hull. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuel Port")
	TObjectPtr<USceneComponent> NozzleSocket;

	/** The nozzle. Empty = find the actor whose Cargo Item component has the id NozzleItemId. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Fuel Port")
	TObjectPtr<AActor> Nozzle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel Port")
	FName NozzleItemId = TEXT("NOZZLE");

	/** Seconds Use is held to unplug. Tuning (spec: 1 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel Port", meta = (ClampMin = "0", Units = "Seconds"))
	float UnplugHoldSeconds = 1.0f;

	/**
	 *  The plugged-in nozzle's rotation relative to NozzleSocket. Keep the socket's X out of the hull and turn the nozzle
	 *  here instead, e.g. yaw 180 for a nozzle mesh whose spout is +X (it then points into the port).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel Port")
	FRotator NozzlePlugRotation = FRotator::ZeroRotator;

	/** Velocity change when it pops out, in the socket's space (X = out of the hull). Tuned so the nozzle lands about 1 m out (spec). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel Port")
	FVector PopVelocityCmS = FVector(140.0f, 0.0f, 120.0f);

	/** Plugged in at the start of play and on MissionStart. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel Port")
	bool bStartsPlugged = true;

private:

	/** Server: puts the nozzle in the socket and locks it (next tick, after the cargo reset has moved it). */
	void PlugInNextTick();
	void PlugInNow();

	/** Starts true so a client shows the prompt before the first update (the server sets the real value at BeginPlay). */
	UPROPERTY(Replicated)
	bool bPlugged = true;

	FTimerHandle PlugTimerHandle;
	mutable TWeakObjectPtr<AActor> CachedNozzle;
};
