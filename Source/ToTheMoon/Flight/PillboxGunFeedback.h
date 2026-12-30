// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "PillboxGunFeedback.generated.h"

class APillboxTurret;
class UAsteroidFieldComponent;
class UPillboxGunComponent;
class UStaticMeshComponent;

/**
 *  Pillbox P2, gameplay-coder: what the Rock-Buster's gun looks and sounds like (Docs/RewardLoop_Plan.md section 12
 *  "P2: the gun"; Docs/Art/Pillbox_Brief.md "Effects and sounds"). A component on APillboxTurret. Every machine, local
 *  and cosmetic only: nothing here changes or replicates game state. It listens to the gun (UPillboxGunComponent:
 *  OnShotFired, OnPredictedSpark, OnOverheat) and the field (UAsteroidFieldComponent: OnRockBusted, OnRockChipped; once per
 *  machine, never for history a late joiner missed) and plays:
 *  - a shot: the barrel's zap (SFX_PillboxZap_L / _R, else SFX_Zap) at its muzzle and the muzzle flash (NS_PillboxMuzzle,
 *    else the brief's flash: SM_Pillbox_Bolt at half size on the muzzle for MuzzleFlashSeconds);
 *  - the gunner's predicted spark: NS_PillboxSpark, else NS_Sparks, at the rock's drawn spot;
 *  - an overheat: NS_PillboxSteam (else NS_Steam) and SFX_PillboxHiss (else SFX_SteamHiss) at the collar's SteamVent, into
 *    the cabin, and SFX_PillboxDing at the dial, once per lock; the "She's steaming!" bark;
 *  - a bust: SFX_PillboxBust (the field plays NS_RockShatter and its own shatter sound); a chip: SFX_PillboxChip;
 *  - a SAVE: SFX_PillboxSave, the "SAVE!" cue (AToTheMoonHUD reads GetSaveCueAlpha) and the cockpit bark ("That one had
 *    our name on it!") through the ship's PA subtitle.
 *  Every asset is looked up by name (TTMVitalsFx, cooked folders): a missing one is silent.
 */
UCLASS(ClassGroup = (Ship))
class TOTHEMOON_API UPillboxGunFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UPillboxGunFeedbackComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The "SAVE!" cue's strength now: 1 at the save, fading to 0 over SaveCueSeconds. */
	float GetSaveCueAlpha() const;

	/** Tests: what this machine played (counts since BeginPlay). */
	struct FPillboxFeedbackCounts
	{
		int32 Shots = 0;
		int32 Flashes = 0;
		int32 Sparks = 0;
		int32 Steams = 0;
		int32 Busts = 0;
		int32 Chips = 0;
		int32 Saves = 0;
		int32 Barks = 0;
		int32 DryClicks = 0;
	};
	const FPillboxFeedbackCounts& GetCounts() const { return Counts; }

	/** The seat's trigger on SAFE or locked: the dry click (SFX_PillboxDryClick, else the turret's DryClickSound). */
	void PlayDryClick();

	/** How long the "SAVE!" cue shows (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback", meta = (ClampMin = "0.2"))
	float SaveCueSeconds = 1.6f;

	/** The brief's muzzle flash (with no NS_PillboxMuzzle): the bolt mesh at this scale on the muzzle for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback", meta = (ClampMin = "0.01"))
	float MuzzleFlashScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback", meta = (ClampMin = "0.01"))
	float MuzzleFlashSeconds = 0.05f;

	/** The predicted spark's scale: its distance from the muzzle / SparkScalePerM, clamped to SparkScaleMin..Max (so it
	 *  reads at 450 m; pipeline-artist's NS_PillboxSpark, 30 Dec). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback", meta = (ClampMin = "1"))
	float SparkScalePerM = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback", meta = (ClampMin = "0.01"))
	float SparkScaleMin = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback", meta = (ClampMin = "0.01"))
	float SparkScaleMax = 8.0f;

	/** The cockpit barks (PA subtitles; no voice yet). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback")
	FText BarkSpeaker;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback")
	FText SaveBark;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback")
	FText OverheatBark;

	/** The run's first bust when it is not a save (a save has its own bark). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback")
	FText FirstBustBark;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Feedback", meta = (ClampMin = "0.5"))
	float BarkSeconds = 3.0f;

protected:

	UFUNCTION()
	void HandleShotFired(bool bRightBarrel);

	UFUNCTION()
	void HandlePredictedSpark(int32 RockIndex, FVector WorldLocation);

	UFUNCTION()
	void HandleOverheat(bool bOverheated);

	UFUNCTION()
	void HandleRockBusted(const FAsteroidBustEvent& Bust);

	UFUNCTION()
	void HandleRockChipped(const FAsteroidChipEvent& Chip);

private:

	APillboxTurret* GetTurret() const;
	void BindSources();

	/** Plays the first of Names found (2D when At is null, else at At). True if one played. */
	bool PlaySoundNamed(std::initializer_list<const TCHAR*> Names, const FVector* At, float Volume = 1.0f);
	/** Spawns the first of Names found (a Niagara system) at Where. True if one played. */
	bool SpawnFxNamed(std::initializer_list<const TCHAR*> Names, const FTransform& Where);
	/** The same, attached to Parent's Socket (it goes with the ship: the muzzle flash, the steam). */
	bool SpawnFxAttached(std::initializer_list<const TCHAR*> Names, USceneComponent* Parent, FName Socket, float Scale = 1.0f);

	void Bark(const FText& Line);
	void UpdateFlash(UStaticMeshComponent* Flash, bool bRight, double Until, double Now);

	TWeakObjectPtr<UPillboxGunComponent> BoundGun;
	TWeakObjectPtr<UAsteroidFieldComponent> BoundField;

	/** The brief's flash meshes, one per barrel (absolute, put on the muzzle while shown). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FlashLeft;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FlashRight;

	double FlashLeftUntil = 0.0;
	double FlashRightUntil = 0.0;
	/** Shown hot here: the steam, hiss and ding play on the change to true only. */
	bool bHot = false;
	double SaveCueStart = -100.0;
	FPillboxFeedbackCounts Counts;
};
