// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "EvaSuitColourBoard.generated.h"

class UBoxComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  F6d: the suit colour board beside the suit locker (Docs/EVA_Plan.md "F6d build notes"). A wall card with the eight
 *  swatches; instant Use (E) changes your colour to the next one nobody else wears (index order, wrapping). The prompt
 *  shows yours and the one you would get.
 *
 *  Server: OnUseCompleted asks the user's AToTheMoonPlayerState to cycle (the colour lives there, replicated).
 *  Every machine: the swatches (your colour sticks out, colours others wear sit flat), the click (multicast).
 *  Placeholder look until it has art: an Ink card with eight small swatch tiles (MI_Suit_<colour> once F6d is imported)
 *  and a SUIT COLOUR label. Placing: pivot on the wall, +X out of the wall (toward the player), 50 x 36 cm about the pivot.
 *  Above the cabin suit locker (Jake, 18 Dec 2026; was on the hold side of bulkhead A), its bottom edge clear of the
 *  locker's Use box (the art cabinet's, up to 136 cm), so the two never fight; the locker's prompt names your colour and
 *  points here (Lvl_CargoRun, Lvl_PassengerRun).
 */
UCLASS()
class TOTHEMOON_API AEvaSuitColourBoard : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AEvaSuitColourBoard();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

protected:

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Every machine: the swatch tiles' materials and depths. */
	void RefreshSwatches();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastClick();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Colour Board")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Colour Board")
	TObjectPtr<UStaticMeshComponent> Card;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Colour Board")
	TObjectPtr<UBoxComponent> UseZone;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Colour Board")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Colour Board")
	TArray<TObjectPtr<UStaticMeshComponent>> Swatches;

	/** A Hull Cream mat behind each swatch (art review: every colour reads on the Ink card in grey; yours gets a bigger one). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Colour Board")
	TArray<TObjectPtr<UStaticMeshComponent>> SwatchMats;

	/** Every machine: MI_SuitTrim_Ink on the card and MI_SuitTrim_HullCream on the mats, once imported (soft; the cube's
	 *  own material stays until then). */
	void ApplyBoardMaterials();

	/** Click on a change (every machine). Default /Game/Audio/SFX/SFX_ButtonPress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colour Board|Sound")
	TObjectPtr<USoundBase> ClickSound;
};
