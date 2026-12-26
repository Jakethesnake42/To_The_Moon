// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Refuel/RefuelTypes.h"
#include "FuelPumpStation.generated.h"

class AFuelPortSocket;
class UAudioComponent;
class UMaterialInterface;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  The depot fuel pump (Docs/RefuelPayout_Plan.md, stage 5c, Decisions 1-4). Placed on the depot berth, tagged
 *  ShipExterior_Depot (hidden with the depot until the clamp). The pump handle (AFuelPumpHandle) and the clip
 *  (AFuelPumpClip) are separate placed actors on its front; the refuel itself is URefuelComponent on the game state.
 *
 *  Holds:
 *   - the depot nozzle reference (DepotNozzle, a physics prop: BP_DepotNozzle), its holster (HolsterSocket) and the hose
 *     (HoseReel, with physics-netcode's UHoseTetherComponent under it when that class is in the build);
 *   - the seat rule (the snap cone) for the ship's port and the holster: spout tip within SeatTipDistanceCm of where it
 *     sits when seated, pointing within SeatMaxAngleDeg, for SeatHoldSeconds;
 *   - the readouts, the pressure lamp and the sounds (the port's ring lamp and dial too), driven on every machine from
 *     the replicated FRefuelState.
 *  Server: BeginPlay and every MissionStart put the nozzle back in the holster, locked (it must be locked whenever the
 *  depot is hidden, or it falls through the world). Clients: cosmetics only.
 *  Meshes: Base Mesh = SM_Fuel_Pump; Pressure Lamp = a button cap. Place HolsterSocket where the holstered nozzle's
 *  pivot sits (its rotation = the nozzle's), HoseReel at the reel.
 */
UCLASS()
class AFuelPumpStation : public AActor
{
	GENERATED_BODY()

public:

	AFuelPumpStation();

	/** Any side: the pump station in this world (the first one), or null. */
	static AFuelPumpStation* FindStation(const UObject* WorldContextObject);

	/** Any side: the depot nozzle (DepotNozzle, else the actor whose Cargo Item id is DepotNozzleItemId, else tagged DepotNozzle). */
	AActor* GetDepotNozzle() const;

	/** Any side: the ship's fuel port (FuelPort, else the first AFuelPortSocket in the world). */
	AFuelPortSocket* GetFuelPort() const;

	/** Where the holstered nozzle's pivot sits. */
	FTransform GetHolsterTransform() const;

	/** The hose tether component (physics-netcode's UHoseTetherComponent), or null in the fallback. */
	USceneComponent* GetHoseTether() const { return HoseTether; }

	/** Any side: is the nozzle (as it is now) inside the snap cone of a seat at SeatTransform? */
	bool IsInSeatCone(const AActor* Nozzle, const FTransform& SeatTransform, float& OutTipDistanceCm, float& OutAngleDeg) const;

	float GetSeatHoldSeconds() const { return SeatHoldSeconds; }

	/** The spout tip in the nozzle's local space (the port seats the nozzle with this point on its socket). */
	FVector GetSpoutTipLocal() const { return NozzleSpoutTipLocal; }

	/** Server: the nozzle back in the holster, locked (next tick, after the cargo reset may have moved it). */
	void HolsterNozzleNextTick(const TCHAR* Why);
	void HolsterNozzleNow(const TCHAR* Why);

	/** Server: may a grab take the locked nozzle (holstered or seated) into the grabber's hands? Refusal otherwise. */
	void SetNozzleGrabRule(bool bGrabAllowed, const FString& Refusal);

	/** Server: the depot's hose rip at departure (the camera jolt for everyone; the sound follows the replicated state). */
	void PlayDroveOffJolt(float Strength);

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Every machine: readouts, lamps, pump sound and one-shot sounds from the replicated refuel state. */
	void UpdateCosmetics(float DeltaSeconds);
	void PlayAt(USoundBase* Sound, const FVector& Location) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	/** Where the holstered nozzle's pivot sits (its rotation is the nozzle's). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<USceneComponent> HolsterSocket;

	/** Where the hose leaves the reel. The hose tether sits here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<USceneComponent> HoseReel;

	/** physics-netcode's UHoseTetherComponent (hose length, pull, the drawn hose). Tune it on the Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<USceneComponent> HoseTether;

	/** Pressure lamp: green while fuel flows, blinking amber during a surge warning, off otherwise. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<UStaticMeshComponent> PressureLamp;

	/** "TANK 62%" on the pump. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<UTextRenderComponent> TankReadout;

	/** "PUMP ON" / "PUMP OFF". */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<UTextRenderComponent> PumpReadout;

	/** Loops while fuel flows (PumpThrumSound). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pump")
	TObjectPtr<UAudioComponent> PumpAudio;

	// ---- Setup ----

	/** The depot nozzle (BP_DepotNozzle). Empty = the actor whose Cargo Item id is DepotNozzleItemId, else tagged DepotNozzle. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Pump|Setup")
	TObjectPtr<AActor> DepotNozzle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Setup")
	FName DepotNozzleItemId = TEXT("DEPOT_NOZZLE");

	/** The ship's fuel port. Empty = the first AFuelPortSocket in the level. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Pump|Setup")
	TObjectPtr<AFuelPortSocket> FuelPort;

	// ---- Nozzle geometry and the snap cone (placeholders; playtest tunes them) ----

	/** The spout tip in the nozzle's local space (SM_Fuel_Nozzle: the spout is +X from the grip pivot). It seats on the
	 *  port's DepotSeatPoint (the port mouth). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Seat")
	FVector NozzleSpoutTipLocal = FVector(55.0f, 0.0f, 8.0f);

	/** The spout axis in the nozzle's local space (also the axis that points along the holder's view). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Seat")
	FVector NozzleSpoutAxisLocal = FVector(1.0f, 0.0f, 0.0f);

	/** The nozzle's up axis, kept near world up while aimed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Seat")
	FVector NozzleUpAxisLocal = FVector(0.0f, 0.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Seat", meta = (ClampMin = "1", Units = "Centimeters"))
	float SeatTipDistanceCm = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Seat", meta = (ClampMin = "1", ClampMax = "90"))
	float SeatMaxAngleDeg = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Seat", meta = (ClampMin = "0", Units = "Seconds"))
	float SeatHoldSeconds = 0.15f;

	// ---- Look and sound ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Look")
	TObjectPtr<UMaterialInterface> LampOffMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Look")
	TObjectPtr<UMaterialInterface> LampGreenMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Look")
	TObjectPtr<UMaterialInterface> LampAmberMaterial;

	/** Blinks per second of the warning lamps (the port's ring and the pump's pressure lamp) during a surge warning. R3:
	 *  Hazard Red at 2 Hz (LampAmberMaterial = MI_RefuelLamp_Red; ArtStyle allows only red blinks as an alarm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Look", meta = (ClampMin = "0.5"))
	float WarningBlinkHz = 2.0f;

	/** R3: the port's ring lamp goes dark this long, twice, when the Long-Reach clamp holds a surge (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Look", meta = (ClampMin = "0.02", Units = "Seconds"))
	float ClampWinkSeconds = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> PumpThrumSound;

	/** Cough and rattle at the pump and the port when a surge warning starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> SurgeWarningSound;

	/** The nozzle thunks and stays (braced surge), at the port. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> BraceThunkSound;

	/** R3: the Long-Reach clamp held a surge ("clack-CLACK"), at the port. Default /Game/Audio/SFX/SFX_ClampHeld. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> ClampHeldSound;

	/** The nozzle pops out and sprays (unbraced surge), at the port. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> PopSpraySound;

	/** The nozzle seats in the port (clunk), at the port. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> SeatClunkSound;

	/** Auto shut-off at 100%, at the pump. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> FullDingSound;

	/** Drove off with the hose, at the port. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pump|Sound")
	TObjectPtr<USoundBase> HoseRipSound;

private:

	void ApplyLamp(UStaticMeshComponent* Lamp, UMaterialInterface* Material) const;

	FTimerHandle HolsterTimerHandle;
	FString PendingHolsterWhy;
	mutable TWeakObjectPtr<AActor> CachedNozzle;
	mutable TWeakObjectPtr<AFuelPortSocket> CachedPort;

	/** Every machine: the last state the cosmetics saw (sounds play on changes; the first sample stays silent). */
	bool bHaveLastState = false;
	FRefuelState LastState;
	double BlinkClock = 0.0;

	/** R3, every machine: when the port lamp's two winks started (BlinkClock time; -1 = none). */
	double ClampWinkStart = -1.0;

public:

	/** Any side, tests: the port lamp is in its clamp winks now. */
	bool IsClampWinking() const { return ClampWinkStart >= 0.0; }
};
