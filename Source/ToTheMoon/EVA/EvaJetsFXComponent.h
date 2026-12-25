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
 *    system's onset burst). Each follows its socket's location but aims in the actor's frame (GetNozzleDesignRotation:
 *    the thrust is in actor space, and the animated torso under the pack is twisted 0 to 33 deg). NS_GibbyJetCutOut once
 *    at Jet_Down_L / _R on the cut-out. The wearer sees none of the real nozzles (owner-no-see); braking, they see two
 *    camera-space puffs wafting past the visor's edges instead (WearerBrakePuff*).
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

	/** The wearer's braking cue (locally controlled only, while the Back bit fires): two NS_GibbyJet puffs in camera
	 *  space. Offset is the right one's (cm: +X ahead, +Y out, +Z up; the left one mirrors Y), OutYawDeg turns each one
	 *  out from straight ahead, LifeScale is their User.LifeScale (1.5 = 0.45 s). They sit at the edges of a 90 deg FOV,
	 *  never over the centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Wearer")
	FVector WearerBrakePuffOffset = FVector(70.0f, 35.0f, -15.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Wearer", meta = (ClampMin = "0", ClampMax = "90"))
	float WearerBrakePuffOutYawDeg = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX|Wearer", meta = (ClampMin = "0.1"))
	float WearerBrakeLifeScale = 1.5f;

	/** A nozzle that stops counts as stopped only after this long (s): an anchored hold hovering at the firing threshold
	 *  flickers the mask, and that must not restart the plume or repeat the fwip. Not while sputtering (pulses are edges). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets FX", meta = (ClampMin = "0", Units = "Seconds"))
	float StopHoldOffSeconds = 0.1f;

	/** Socket i of TTMEvaJetNozzle::Sockets: where its gas goes in the actor's frame (L = -Y; Docs/Art/Brief_F6e_GibbyJets.md
	 *  section 1). Aft yaw -+135, Fwd yaw -+30 pitch -10, Up pitch +90, Down pitch -90. False for a bad index. */
	static bool GetNozzleDesignRotation(int32 SocketIndex, FRotator& OutActorRelative);

	/** Debug and tests: makes every nozzle's FX component now (inactive) on the current backpack, so their aim can be read
	 *  without firing. Returns how many exist. */
	int32 EnsureAllNozzles();

	/** Debug and tests: socket i's FX component, or null before it first fires. */
	const UNiagaraComponent* GetNozzleComponent(int32 SocketIndex) const;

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
	UNiagaraComponent* MakeNozzle(UStaticMeshComponent* Backpack, int32 SocketIndex, bool bWearer);
	void AimNozzles();
	void UpdateWearerBrakePuffs(bool bFire, bool bSputter, bool bWearer);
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

	/** The wearer's two visor puffs (left, right), on the camera. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> WearerBrakePuffs;

	/** When each of bits 0-5 went off in the raw mask (world s; -1 = on, or not seen off yet). */
	double BitOffAt[6] = { -1.0, -1.0, -1.0, -1.0, -1.0, -1.0 };

	uint8 LastMask = 0;
	bool bLastSputter = false;
	bool bLoopIsWearer = false;
	int32 LoopDirections = 0;
	double LastFwipTime = -1.0;
	FTTMEvaJetCues LastCues;
	bool bCuesPrimed = false;
};
