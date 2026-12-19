// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "ExpressDisembarkationLever.generated.h"

class AEvaAirlock;
class UAudioComponent;
class USoundBase;
class UStaticMesh;
class UTextRenderComponent;

/**
 *  Stage 9 (Docs/PassengerExtras_Plan.md section 6; Docs/Art/Brief_Stage9_Lever.md section 3): the EXPRESS
 *  DISEMBARKATION lever on the cabin face of bulkhead A, above the CYCLE twin and the docking station. A red guard over a
 *  Hi-Vis D-handle, an air gauge (REFILL 60 SEC), an INTERLOCK lamp and the enamel sign.
 *
 *  Server: hold Use LeverHoldSeconds (2 s); refused up front (and again at the end) by AEvaAirlock::GetLeverRefusal:
 *  not in Flight, the hold already open to space, the blowout warning sounding, the air tank refilling. A completed hold
 *  calls AEvaAirlock::ServerLeverCycle (the hold-only burst with the inner door sealed, the interlock burst with it
 *  open; the recharge fee; the gauge empties).
 *  Every machine, from replicated state only (PressedCount, the airlock's lever state and inner door): the guard flips
 *  up while someone holds Use, the lever travels 0 to 60 degrees over the hold, 90 at the fire and stays down while the
 *  hold is open to space; the alarm plays while held (the urgent INTERLOCK one with the inner door open); the gauge
 *  needle climbs over the refill; the INTERLOCK lamp is green SEALED or red OPEN (blinking 1 Hz while held open).
 *
 *  Frame: +X out of the wall (into the cabin), +Z up, the actor's pivot is the panel's back plate centre on the wall.
 *  Placement (brief section 2): world (110, -1625, 273), yaw -90, or bulkhead A's ExpressLever socket once it exists.
 *  Art (soft, placeholders until imported): SM_Cabin_ExpressPanel (sockets GuardHinge, LeverPivot, GaugeNeedle,
 *  Lamp_Interlock, UsePoint), SM_Cabin_ExpressGuard, SM_Cabin_ExpressLever, SM_DockStation_DialNeedle at 1.5x,
 *  SM_Express_Interlock_Sealed / _Open / _Off.
 */
UCLASS()
class TOTHEMOON_API AExpressDisembarkationLever : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AExpressDisembarkationLever();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** The airlock this lever drives (the Airlock property, else the first in the level). Any side. */
	AEvaAirlock* GetAirlock() const;

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPressedChanged() override;

	/** Every machine: the panel art, if imported (idempotent). */
	void ApplyArt();

	/** Every machine: the guard, the lever, the needle, the lamp and the placeholder words from the replicated state. */
	void RefreshLook(float DeltaSeconds);

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<AEvaAirlock> Airlock;

	/** At BeginPlay (every machine) the panel attaches to the nearest static mesh socket of this name within 5 m:
	 *  SM_Ship_BulkheadA's ExpressLever, world (110, -1625, 273) yaw -90. None: stay where placed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever")
	FName MountSocket = TEXT("ExpressLever");

	/** Every machine: attach to MountSocket if a mesh near the panel has it. */
	void AttachToMountSocket();

	/** The guard's hinge (socket GuardHinge): +Y along the axis; the guard mesh hangs below it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<USceneComponent> GuardHinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<UStaticMeshComponent> GuardMesh;

	/** The lever's pivot (socket LeverPivot): +Y along the axis; the arm stands up from it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<USceneComponent> LeverPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<UStaticMeshComponent> LeverMesh;

	/** The gauge needle's frame (socket GaugeNeedle: +Z out of the face, +X up); the needle turns about its Z. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<USceneComponent> NeedleFrame;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<UStaticMeshComponent> NeedleMesh;

	/** The INTERLOCK tile (socket Lamp_Interlock), its mesh swapped Sealed / Open / Off with the art. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<UStaticMeshComponent> InterlockMesh;

	/** Placeholder words (hidden once the panel art is in): the sign, the gauge and the INTERLOCK lamp. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<UTextRenderComponent> SignText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<UTextRenderComponent> GaugeText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Express Lever")
	TObjectPtr<UTextRenderComponent> InterlockText;

	/** The guard's open angle and the lever's angles (degrees; brief 3a, 3b). Flip the signs if the imported art turns
	 *  the wrong way (the brief: check against sketch C). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Motion")
	float GuardOpenDeg = 95.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Motion")
	float GuardPitchSign = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Motion")
	float LeverHoldDeg = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Motion")
	float LeverFiredDeg = 90.0f;

	/** +1: the LeverPivot frame is yaw 180 (the art's socket and the fallback alike), so pitch + fires the arm out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Motion")
	float LeverPitchSign = 1.0f;

	/** The gauge needle angle at empty and full (degrees about the face normal). On the GaugeNeedle socket's frame this
	 *  runs the other way from the dock dials' 135 - 270 v: -135 empty, +135 full (2P editor round). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Motion")
	float NeedleEmptyDeg = -135.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Motion")
	float NeedleFullDeg = 135.0f;

	/** Sounds (local on every machine; defaults soft-loaded from /Game/Audio/SFX with built fallbacks). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Sound")
	TObjectPtr<USoundBase> AlarmSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Sound")
	TObjectPtr<USoundBase> InterlockAlarmSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Sound")
	TObjectPtr<USoundBase> GuardFlipSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Sound")
	TObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Sound")
	TObjectPtr<USoundBase> RefillDoneSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Look")
	FColor LampOffColor = FColor(0x4A, 0x52, 0x66);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Look")
	FColor LampGreenColor = FColor(0x2E, 0xC4, 0xB6);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Express Lever|Look")
	FColor LampRedColor = FColor(0xE6, 0x39, 0x46);

private:

	/** Every machine: where the sounds come from (the UsePoint socket, else the gate). */
	FVector GetSoundPoint() const;

	void StopAlarm();

	bool bPanelArt = false;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> InterlockSealedMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> InterlockOpenMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> InterlockOffMesh;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AlarmComponent;

	/** Every machine: the shown angles, the local hold start, the cycles and gauge seen (one-shots). */
	float ShownGuardDeg = 0.0f;
	float ShownLeverDeg = 0.0f;
	float ShownNeedleFill = 1.0f;
	double PressStartTime = -1.0;
	bool bShownPressed = false;
	uint8 ShownCycles = 0;
	bool bShownCyclesSeeded = false;
	bool bShownGaugeFull = true;
};
