// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "HangarGate.generated.h"

class UAudioComponent;
class UBoxComponent;
class UStaticMeshComponent;
class USoundBase;

/** R2: the Hangar's rules other systems ask about (Docs/RewardLoop_Plan.md "R2 build spec"). Any side. */
namespace TTMHangar
{
	/** True while the Hangar holds and Actor is manifest freight (a UCargoItemComponent): it can't be grabbed yet.
	 *  OutReason is the player's line. The grabber asks on the client (before a request) and on the server. */
	TOTHEMOON_API bool IsFreightLocked(const AActor* Actor, FString* OutReason = nullptr);

	/** The listen-server host's name (the player whose machine is the server), from the game state; "the host" if unknown. */
	TOTHEMOON_API FString GetHostName(const UObject* WorldContextObject);

	/** Local: the HUD's Next step lines in the Hangar (the shop and the gate, the pending order and its countdown). False
	 *  outside the Hangar. */
	TOTHEMOON_API bool BuildHudLines(const APlayerController* PC, TArray<FString>& OutLines);

	/** Local: the bank line the HUD's Next step panel ends with in the Hangar ("Bank 1,240", "Bank -500 (CREDIT HOLD)");
	 *  bOutRed in debt or CREDIT HOLD. */
	TOTHEMOON_API bool GetBankReadout(const UObject* WorldContextObject, FString& OutText, bool& bOutRed);
}

/**
 *  R2: the OPEN THE GATE lever at the Gate 3 deck's passenger entrance (brief section 2). Place one per level.
 *
 *  Server: the host holds Use 1 s (FCompanyTuning::GateLeverHoldSeconds): UMissionDirectorComponent::ServerOpenGate,
 *  Boarding with the full clock. Anyone else: "Only the host can open the gate (<name>)." Usable only in the Hangar.
 *  Every machine (cosmetic): the handle swings from +35 to -35 deg pitch with the replicated hold (HoldStartServerTime),
 *  stays pulled while the gate is open and goes back at the next Hangar; the lamp (SM_GateLever_Lamp_On at the post's
 *  Lamp socket) shows while the gate is open; the ratchet while held and the clunk on a live open.
 *  Meshes by name (/Game/Art/FirstPlayable/Meshes) with engine-cube stand-ins.
 */
UCLASS()
class TOTHEMOON_API AHangarGateLever : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AHangarGateLever();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSeconds() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Local: the ratchet loop (one component) runs while the handle is held, and stops otherwise. */
	void SetRatchetPlaying(bool bPlay);

	/** Swaps in the kit meshes and puts the handle and lamp on the post's sockets. */
	void ApplyArt();

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UStaticMeshComponent> PostMesh;

	/** The hinge (the post's Pivot socket; pitch about its Y). */
	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<USceneComponent> HandlePivot;

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UStaticMeshComponent> HandleMesh;

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UStaticMeshComponent> LampMesh;

	/** What the Use trace hits (Visibility only), round the handle and the box. */
	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UBoxComponent> UseZone;

	/** Server world time the current hold started, or -1 (every machine swings the handle from it). */
	UPROPERTY(Replicated)
	float HoldStartServerTime = -1.0f;

	/** Local: the handle's shown pitch, the gate state last seen (live clunk), and the ratchet's next click. */
	float ShownPitch = 35.0f;
	bool bSeenSeeded = false;
	bool bSeenInHangar = false;

	/** Local: the looping SFX_GateLeverRatchet while held (made on the first hold, at the pivot). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RatchetAudio;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ClunkSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> RatchetSound;
};

/**
 *  R2: the GATE CLOSED roll-up shutter across the deck's passenger entrance (brief section 2). Place one per level and
 *  scale its Y to fit the opening.
 *
 *  Every machine, from the replicated bInHangar: down (blocking pawns) while the Hangar holds; rolls up into the box in
 *  1.5 s when the gate opens (all slats rise together, each hidden as its centre passes Z 250; the sign rides slat 10);
 *  back down at the next Hangar. A late joiner gets the end state with no motion or sound. The frame SM_GateShutter has
 *  sockets Slat_00..19 and Sign; slats SM_GateShutter_Slat, slat 7 SM_GateShutter_SlatPatch, sign SM_GateShutter_Sign.
 */
UCLASS()
class TOTHEMOON_API AHangarGateShutter : public AActor
{
	GENERATED_BODY()

public:

	AHangarGateShutter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Seconds to roll fully up or down (brief: 1.5). */
	UPROPERTY(EditAnywhere, Category = "Gate", meta = (ClampMin = "0.1", Units = "Seconds"))
	float RollSeconds = 1.5f;

protected:

	virtual void BeginPlay() override;

	void ApplyArt();

	/** Puts the slats and sign at Open01 (0 down, 1 up) and the blocker on while down. */
	void ApplyRoll(float Open01);

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UStaticMeshComponent> FrameMesh;

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TArray<TObjectPtr<UStaticMeshComponent>> Slats;

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UStaticMeshComponent> SignMesh;

	/** Blocks pawns while the shutter is down (300 x 250 opening). */
	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UBoxComponent> Blocker;

	/** Each slat's closed height (cm, the frame's sockets or the brief's 12.5 cm pitch). */
	TArray<float> SlatClosedZ;

	float ShownOpen01 = 1.0f;
	bool bSeeded = false;
	bool bWasMoving = false;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> RattleSound;
};
