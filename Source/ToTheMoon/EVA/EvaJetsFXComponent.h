// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EvaJetsFXComponent.generated.h"

class ACharacter;
class UAudioComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

/**
 *  F6e-3: the look and sound of a crew member's Gibby Jets (Docs/Art/Brief_F6e_GibbyJets.md sections 4 to 6). On
 *  AToTheMoonCharacter. Cosmetic only: it runs on every machine but a dedicated server, replicates nothing and changes no
 *  game state. Everything it shows comes from physics-netcode's jets state through TTMEvaPhysicsBridge (GetJets: the
 *  firing mask, sputter; GetJetCues: the polled cue counters), which is already right on every machine.
 *
 *  - VFX: one NS_GibbyJet component per backpack nozzle socket (TTMEvaJetNozzle::Sockets, made on first use and kept:
 *    at most 8 a suit, 32 with 4 players), active while its bits fire; User.Thin = 1 while sputtering (each pulse is the
 *    system's onset burst). NS_GibbyJetCutOut once at Jet_Down_L / _R on the cut-out. The wearer does not see the nozzles
 *    behind them (owner-no-see), only the forward pair at the edge of the view when braking.
 *  - Sound: one SFX_JetFwipLoop per suit while anything fires (+3 dB and +5 % pitch per extra direction), a fwip on a
 *    direction starting, SFX_JetSputter on each sputter pulse, SFX_JetCutOut, the hold ding-ding, the low beep, and the
 *    empty click (the wearer only). The wearer hears their own jets 2D, quieter and low-passed (through the helmet); the
 *    beep and the dings 2D. Everyone else hears them 3D on the sound's own attenuation (ATT_SFX_Small), the beep and
 *    the dings quieter.
 *  Missing assets (not imported yet, or an old backpack without the Jet_* sockets) are skipped quietly.
 */
UCLASS(ClassGroup = (EVA), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UEvaJetsFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UEvaJetsFXComponent();

	static UEvaJetsFXComponent* Get(const AActor* Actor);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The nozzle plume (one component per firing socket). Default /Game/Art/FirstPlayable/FX/NS_GibbyJet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX")
	TSoftObjectPtr<UNiagaraSystem> JetSystem;

	/** The cut-out cough and wisp (one shot). Default /Game/Art/FirstPlayable/FX/NS_GibbyJetCutOut. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX")
	TSoftObjectPtr<UNiagaraSystem> CutOutSystem;

	/** NS_GibbyJet's User.LifeScale on the wearer's own Jet_Fwd pair (locally controlled only; 1 elsewhere): 1.5 makes
	 *  the braking puffs last 0.45 s, into the edges of the view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX", meta = (ClampMin = "0.1"))
	float WearerBrakeLifeScale = 1.5f;

	/** The wearer's own jets (2D): volume (0.5 = -6 dB) and the helmet's low-pass (Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Sound", meta = (ClampMin = "0", ClampMax = "2"))
	float WearerJetVolume = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Sound", meta = (ClampMin = "200", Units = "Hz"))
	float WearerLowPassHz = 3000.0f;

	/** The loop per extra firing direction: louder (dB) and higher (pitch fraction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Sound", meta = (ClampMin = "0"))
	float LoopExtraDirectionDb = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Sound", meta = (ClampMin = "0"))
	float LoopExtraDirectionPitch = 0.05f;

	/** Other players hear the low beep and the hold dings at this volume (3D). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Sound", meta = (ClampMin = "0", ClampMax = "2"))
	float OthersCueVolume = 0.4f;

	/** Fwips (and sputter pfts) closer together than this are one (s): a key mash or a flickering proxy mask. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Sound", meta = (ClampMin = "0", Units = "Seconds"))
	float FwipMinGapSeconds = 0.06f;

private:

	void LoadAssets();
	void ReleaseAll();
	void UpdateNozzles(UStaticMeshComponent* Backpack, uint8 Mask, bool bSputter, bool bWearer);
	void UpdateLoop(USceneComponent* Parent, uint8 Mask, bool bSputter, bool bWearer);
	void UpdateCues(USceneComponent* Parent, UStaticMeshComponent* Backpack, bool bWearer);
	void PlayCutOutFX(UStaticMeshComponent* Backpack, bool bWearer);

	/** One shot: the wearer 2D (bMuffle: quieter and low-passed), everyone else 3D at Parent (OthersVolume). */
	void PlayOneShot(USoundBase* Sound, USceneComponent* Parent, bool bWearer, bool bMuffle, float OthersVolume) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> Nozzles;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> NozzleBackpack;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoopAudio;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> JetSystemLoaded;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> CutOutSystemLoaded;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> LoopSound;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> FwipSounds;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> SputterSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> CutOutSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> EmptyClickSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> HoldOnSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> HoldOffSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> LowBeepSound;

	uint8 LastMask = 0;
	bool bLastSputter = false;
	bool bLoopIsWearer = false;
	int32 LoopDirections = 0;
	double LastFwipTime = -1.0;
	FTTMEvaJetCues LastCues;
	bool bCuesPrimed = false;
};
