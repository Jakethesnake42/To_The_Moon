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
 *  and a SUIT COLOUR label. Placing: pivot on the wall at chest height, +X out of the wall (toward the player). Beside the
 *  locker in the hold (Lvl_CargoRun, Lvl_PassengerRun).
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

	/** Click on a change (every machine). Default /Game/Audio/SFX/SFX_ButtonPress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colour Board|Sound")
	TObjectPtr<USoundBase> ClickSound;
};
