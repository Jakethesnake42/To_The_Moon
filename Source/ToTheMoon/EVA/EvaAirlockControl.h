// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "EVA/EvaTypes.h"
#include "EvaAirlockControl.generated.h"

class AEvaAirlock;
class UStaticMesh;
class UTextRenderComponent;

/**
 *  A control on the EVA airlock (Docs/EVA_Plan.md "The airlock room", F6a), linked to an AEvaAirlock (Airlock; empty =
 *  the first in the level). The look and the Use zone come from APreflightControlBase (BaseMesh, MovingMesh, UseZone).
 *   - InnerWheel: hold Use 2 s to seal the inner door, 2 s to unseal and open it. Two seal lamps: SAFE (green: the room
 *     is at pressure, the door may open) and VACUUM (red: cycling or the hatch is open). Place one on each side.
 *   - CyclePanel: one big button (instant press) and four lamps, SEALED (green) / CYCLING (orange) / OPEN (red) /
 *     LOOSE CARGO (orange: anything loose in the room, the hold in the new layout), all steady (only red blinks, and
 *     these never do). Opens the hatch (5 s cycle) or closes it and repressurises (5 s). Ship layout L2: one in the hold
 *     by the rear door, the twin on the cabin face of bulkhead A (the hatch is the rear door).
 *  Refusals go to the presser's screen ("[Ship] INNER DOOR OPEN ...") with a buzz everyone nearby hears; the prompt
 *  turns amber with the reason before you press (the rules are checked from replicated state on your machine too).
 *  Not ticking on the server; the lamps follow the airlock's replicated state on every machine (10 Hz timer).
 *  Placing: rotate the actor so +Z points out of the wall and +X down (the kit controls are modelled facing +Z).
 *
 *  Art (F6a, soft paths, placeholders until imported): the CYCLE panel is SM_Airlock_CyclePanel (turned inside the actor
 *  so the actor keeps +Z out of the wall: the panel's pivot, its back plate centre on the wall, is the actor's), the
 *  button SM_Airlock_CycleButton on its Button socket (sinks 1.5 cm while pressed) and the four lenses
 *  SM_Airlock_Lens_Green / _Orange / _Red / _Orange (_Off / _On swapped) on Lamp_Sealed / _Cycling / _Open / _Loose
 *  (Lamp_Loose: Docs/Art/ShipLayout_Brief.md "L2 art"; placed under OPEN until the panel has the socket). The wheel role shows
 *  nothing of its own once the airlock's door art is imported (the wheels and the seal lenses are on the door, and the
 *  door's wheels spin while this is held): put its Use zone on the door frame's UsePoint_Hold / UsePoint_Room.
 */
UCLASS()
class TOTHEMOON_API AEvaAirlockControl : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AEvaAirlockControl();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual float GetUseProgressFor(const APlayerController* User) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** The airlock this control drives (the Airlock property, else the first in the level). Any side. */
	AEvaAirlock* GetAirlock() const;

	EEvaAirlockControlRole GetControlRole() const { return ControlRole; }

	/** Server, stage 11: the blowout's burst tears the wheel out of every hand on it: each holder is told Message and
	 *  their hold ends unfinished (the seal does not happen). */
	void ServerTearFromHands(const FText& Message);

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool IsMovingPartActive() const override;
	virtual void OnPressedChanged() override;

	/** Every machine: the F6a art for this role, if imported (idempotent; OnConstruction and BeginPlay). */
	void ApplyArt();

	/** Every machine: the lamps from the airlock's state. */
	void RefreshLamps();

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<AEvaAirlock> Airlock;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	EEvaAirlockControlRole ControlRole = EEvaAirlockControlRole::CyclePanel;

	/** Lamp labels (placeholder lamps: the word lights up in its colour, dim slate when off). The wheel uses the first
	 *  two (SAFE, VACUUM); the CYCLE panel uses all four (SEALED, CYCLING, OPEN, LOOSE CARGO). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UTextRenderComponent> LampA;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UTextRenderComponent> LampB;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UTextRenderComponent> LampC;

	/** Ship layout L2: LOOSE CARGO (CYCLE panel only). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UTextRenderComponent> LampD;

	/** Optional lit lamp meshes (shown only while their lamp is lit; give them an emissive material). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UStaticMeshComponent> LampMeshA;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UStaticMeshComponent> LampMeshB;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UStaticMeshComponent> LampMeshC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock Control")
	TObjectPtr<UStaticMeshComponent> LampMeshD;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock Control|Look")
	FColor LampOffColor = FColor(0x4A, 0x52, 0x66);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock Control|Look")
	FColor LampGreenColor = FColor(0x2E, 0xC4, 0xB6);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock Control|Look")
	FColor LampRedColor = FColor(0xE6, 0x39, 0x46);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock Control|Look")
	FColor LampAmberColor = FColor(0xFF, 0x7A, 0x2F);

	/** Played at the button when pressed (every machine hears the airlock's own sounds). Default SFX_ButtonPress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock Control|Sound")
	TObjectPtr<USoundBase> PressSound;

private:

	FTimerHandle LampTimerHandle;

	/** Every machine: the panel art is on (lenses swap _Off / _On), or the wheel hides behind the door art. */
	bool bPanelArt = false;
	bool bWheelOnDoorArt = false;

	/** Every machine: the panel's lens meshes, off and on, for the four lamps (SEALED, CYCLING, OPEN, LOOSE CARGO). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> LensOffMeshes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> LensOnMeshes;

	/** Server: the wheel's action locked at OnUseStarted (true = seal), per player (Docs/Gotchas.md lock-the-job rule). */
	TMap<TWeakObjectPtr<const APlayerController>, bool> LockedWheelSeal;

	/** Server: the wheel's hold time locked at OnUseStarted with the job (stage 11: longer against the draft). */
	TMap<TWeakObjectPtr<const APlayerController>, float> LockedWheelSeconds;
};
