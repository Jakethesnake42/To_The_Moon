// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "Preflight/PreflightTypes.h"
#include "PreflightCheckButton.generated.h"

class UStaticMesh;
class USoundBase;
class UTextRenderComponent;

/**
 *  A big station check button beside a checklist job (Docs/PreflightChecks_Plan.md, Decision 3).
 *  Instant Use during Pre-flight Checks signs Item: the cap turns from Hi-Vis to green for everyone, whether or not
 *  the job was done. It records a signature, not the truth. A lit button cannot be un-pressed.
 *
 *  Server: CanStartUse / OnUseCompleted ask the checklist (UPreflightChecklistComponent::SignItem), which refuses
 *          outside Pre-flight Checks ([Mission]), once closed, or when already signed (first presser wins).
 *  Clients: the cap mesh and the label follow the replicated checklist (OnChecklistChanged); the cap sinks while
 *           pressed (base class). The HUD prompt only shows while the item can be signed.
 *  Meshes: Base Mesh = SM_Ctrl_Button_Base, Unsigned Cap Mesh = SM_Ctrl_Button_Cap_HiVis,
 *          Signed Cap Mesh = SM_Ctrl_Button_Cap_Green (Moving Mesh shows whichever applies).
 */
UCLASS()
class APreflightCheckButton : public APreflightControlBase
{
	GENERATED_BODY()

public:

	APreflightCheckButton();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	EPreflightItem GetItem() const { return Item; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** The checklist item this button signs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Check Button")
	EPreflightItem Item = EPreflightItem::Door;

	/** Label text; empty = the item's name in caps (CARGO DOOR). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Check Button")
	FText LabelOverride;

	/** Cap while not signed (Hi-Vis). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Check Button")
	TObjectPtr<UStaticMesh> UnsignedCapMesh;

	/** Cap once signed (green). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Check Button")
	TObjectPtr<UStaticMesh> SignedCapMesh;

	/** Optional clunk played on every machine when the button lights. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Check Button")
	TObjectPtr<USoundBase> SignSound;

	/** The label beside the button (all caps). Place it on the Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Check Button")
	TObjectPtr<UTextRenderComponent> Label;

private:

	UFUNCTION()
	void HandleChecklistChanged();

	/** Binds to the checklist when the game state has arrived (clients may run BeginPlay first). */
	void TryBindChecklist();

	/** Applies the cap mesh and label from the replicated checklist. */
	void RefreshSignedVisual();

	bool IsSignedNow() const;

	FTimerHandle BindRetryHandle;
	bool bBound = false;

	/** -1 = not applied yet (no sound for the state found on join), else the last applied signed state. */
	int8 AppliedSigned = -1;
};
