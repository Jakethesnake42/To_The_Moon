// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FlyDamageFeedbackSubsystem.generated.h"

class ULocalLightComponent;
class UNiagaraSystem;
class UStaticMeshComponent;
class UShipNavComponent;

/**
 *  F7a "damage changes flying", the gameplay feedback (Docs/ShipFlightDamage_Plan.md F7a.3-F7a.4 and F7a.8's
 *  gameplay-coder block). Local and cosmetic, on every machine; nothing here replicates. It listens to the nav's F7a
 *  events (UShipNavComponent::OnEngineCough, OnEngineCatch, OnThrusterBackOnline; they fire on every machine from the
 *  replicated FShipFlyDamageState) and plays:
 *  - a cough: SFX_EngineCough (2D, the whole ship coughs), NS_EngineCough at each pod's Exhaust socket (the black puff,
 *    seen on the TAIL camera; NS_SmokeWisp stands in until it is imported) and the cabin lights dip until the catch;
 *  - the catch: SFX_EngineCatch (2D) and the lights come back with a flicker;
 *  - a pod back online: SFX_ThrusterRelight at that pod's Exhaust socket and Gibby's "Port / Starboard thruster back
 *    online!" on the PA.
 *  The cabin lights are every point, spot and rect light tagged CabinLight (actor or component tag); with none tagged,
 *  every non-static local light inside the hull's box, not on a pawn. Found once per level. Their intensities are put back exactly after each dip.
 *  The sounds and the puff are optional soft assets: a missing one is skipped quietly.
 */
UCLASS()
class TOTHEMOON_API UFlyDamageFeedbackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static UFlyDamageFeedbackSubsystem* Get(const UObject* WorldContextObject);

	// UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** Local, debug: "lights 12 (tagged 0) | dip 0.30 | puffs at 2 nozzles | bound". */
	FString DescribeState() const;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	UFUNCTION()
	void HandleEngineCough(bool bLong);

	UFUNCTION()
	void HandleEngineCatch();

	UFUNCTION()
	void HandleThrusterBackOnline(bool bLeft);

	/** Binds to the nav once it exists (the game state replicates in after the world starts on a client). */
	void TryBind();

	/** The pods' Exhaust sockets (the meshes that have one), looked up again now and then while none are found. */
	void FindNozzles();

	/** The nozzle nearest the pod zone actor for that side (ThrusterLeft / ThrusterRight), else the pod by world Y sign. */
	UStaticMeshComponent* FindNozzleForSide(bool bLeft);

	/** The cabin lights, found once per level (again if one went away). */
	void CacheCabinLights();

	void StartLightDip();
	void ApplyLightLevel(float Level);
	void EndLightDip();

	TWeakObjectPtr<UShipNavComponent> BoundNav;

	/** Mesh components with an Exhaust socket (the two pods' SM_ThrusterPod_Tip). */
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Nozzles;
	double NextNozzleSearchTime = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> PuffSystem;
	bool bPuffLooked = false;

	/** The cabin lights (CacheCabinLights). */
	TArray<TWeakObjectPtr<ULocalLightComponent>> CabinLights;
	bool bLightsCached = false;

	/** Lights being dipped and their own intensity (put back at the end). */
	TMap<TWeakObjectPtr<ULocalLightComponent>, float> DippedLights;
	int32 TaggedLightCount = 0;

	/** The dip: when the cough started (world s), whether the engine caught yet and when. */
	double DipStartTime = -1000.0;
	double CatchTime = -1000.0;
	bool bDipping = false;
	bool bCaught = false;
	float ShownLevel = 1.0f;
	float CatchLevel = 1.0f;
};
