// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "FuelPortSocket.generated.h"

class UMaterialInterface;
class UStaticMeshComponent;
class UTextRenderComponent;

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
 *
 *  Stage 5 (Docs/RefuelPayout_Plan.md, Decision 2): at the depot the same port takes the pump station's depot nozzle.
 *  URefuelComponent (server) owns the seat: it checks the snap cone, seats the nozzle at GetDepotSeatTransform (the
 *  spout tip on DepotSeatPoint, the port mouth, pointing into the hull) and pops it out on an unbraced surge
 *  (PopDepotNozzle, along DepotSeatPoint's X). NozzleSocket stays the stage 3 home nozzle's grip point. While a
 *  depot nozzle is seated, Use on the port (or on the seated nozzle, redirected here) is the continuous brace "Hold the
 *  nozzle in" (any number of players). The seat state is URefuelComponent's replicated SeatedNozzle, so the mode is
 *  the same on every machine; the refuel ends every hold on the port before the seat changes, so IsContinuousHold
 *  never flips under a hold. Ring Lamp (off / green seated / blinking surge warning) and Dial Readout (tank %) are
 *  driven by AFuelPumpStation on every machine. The stage 3 unplug and truth are unchanged.
 *
 *  R3 (Docs/RewardLoop_Plan.md "R3 build spec" 2): the Ring Lamp is its own mesh, SM_Fuel_ShipPort_RingLamp (set on the
 *  Blueprint): dark with no nozzle seated, steady green seated, Hazard Red 2 Hz on a surge warning, two green winks when
 *  the Long-Reach clamp holds a surge. Every machine shows the Long-Reach collar (SM_Fuel_LongReachCollar, on BaseMesh at
 *  zero offset) while UPG_LongHose is owned, with the Fit-Out puff on a live fit.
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
	virtual bool CanUse(const APlayerController* User) const override { return bPlugged || IsDepotBraceMode(); }
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;
	virtual bool IsContinuousHold() const override { return IsDepotBraceMode(); }
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;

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

	// ---- Stage 5: the depot nozzle ----

	/** Any side: a depot nozzle is seated (URefuelComponent's replicated state): Use braces it. */
	bool IsDepotBraceMode() const;

	/** Where a seated depot nozzle's pivot sits: its spout tip (SpoutTipLocal) on DepotSeatPoint, turned by DepotNozzleSeatRotation. */
	FTransform GetDepotSeatTransform(const FVector& SpoutTipLocal) const;

	/** Server: lets a seated depot nozzle go and pops it out along DepotSeatPoint's X (DepotPopVelocityCmS). */
	void PopDepotNozzle(AActor* DepotNozzle);

	/** Server: the home nozzle is still "plugged" at the depot (debug jump past the rip): count it unplugged and leave it
	 *  locked where it is (it is hidden with the home dock; unlocking it there would drop it through the world). */
	void ForgetHomeNozzleAtDepot(const TCHAR* Why);

	/** Any side, cosmetic (AFuelPumpStation): ring lamp and dial. bActive false = lamp off, dial blank. */
	void ApplyRefuelVisuals(bool bActive, bool bSeated, bool bWarning, bool bBlinkOn, const FString& DialText,
		UMaterialInterface* OffMaterial, UMaterialInterface* GreenMaterial, UMaterialInterface* AmberMaterial, bool bWinkDark = false);

	/** Any side: the Long-Reach collar is drawn (fitted and imported). */
	bool IsCollarShown() const;

	/** Any side, tests: the ring lamp's material now. */
	UMaterialInterface* GetRingLampMaterial() const;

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

	/**
	 *  The port mouth, where a seated depot nozzle's spout tip goes; X points out of the hull. Default: the actor's origin
	 *  (the port ring). Separate from NozzleSocket, which is the stage 3 home nozzle's grip point about 60 cm out.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuel Port|Depot")
	TObjectPtr<USceneComponent> DepotSeatPoint;

	/** A seated depot nozzle's rotation relative to DepotSeatPoint: yaw 180 turns a +X spout into the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel Port|Depot")
	FRotator DepotNozzleSeatRotation = FRotator(0.0f, 180.0f, 0.0f);

	/** Velocity change of the surge pop-out, in DepotSeatPoint's space (X = out of the hull). About 1.5 m out (plan). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel Port|Depot")
	FVector DepotPopVelocityCmS = FVector(200.0f, 0.0f, 150.0f);

	/** Ring lamp around the port: off / green (depot nozzle seated) / blinking amber (surge warning). A button cap mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuel Port|Depot")
	TObjectPtr<UStaticMeshComponent> RingLamp;

	/** R3: the Long-Reach collar round the mouth (SM_Fuel_LongReachCollar; same pivot as SM_Fuel_ShipPort). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuel Port|Depot")
	TObjectPtr<UStaticMeshComponent> CollarMesh;

	/** The tank dial beside the port ("62%"). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuel Port|Depot")
	TObjectPtr<UTextRenderComponent> DialReadout;

private:

	/** Server: puts the nozzle in the socket and locks it (next tick, after the cargo reset has moved it). */
	void PlugInNextTick();
	void PlugInNow();

	/** Starts true so a client shows the prompt before the first update (the server sets the real value at BeginPlay). */
	UPROPERTY(Replicated)
	bool bPlugged = true;

	FTimerHandle PlugTimerHandle;
	mutable TWeakObjectPtr<AActor> CachedNozzle;

	/** R3: UUpgradeFitSubsystem told us the Long-Reach hose was fitted or removed. */
	void HandleUpgradeFit(FName ItemId, bool bOwned, bool bLive);
	FDelegateHandle UpgradeFitHandle;
};
