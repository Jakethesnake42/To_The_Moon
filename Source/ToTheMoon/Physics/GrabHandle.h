// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "UObject/SoftObjectPtr.h"
#include "GrabHandle.generated.h"

class APlayerController;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A grab handle (Docs/PassengerExtras_Plan.md section 7 "Grab handles"; Docs/Art/Brief_Stage11_Blowout.md section 3):
 *  hold Use to hang on. While held, the holder is anchored against the people pull (UPeoplePullComponent) and never
 *  ejected; they can look around and talk, but not walk, jump, grab or throw. A passenger they lead by the hand is
 *  anchored too. physics-netcode.
 *
 *  Server: the hold (continuous Use, AToTheMoonPlayerController) sets the holder's anchor
 *  (UToTheMoonCharacterMovementComponent::ServerSetAnchorHandle), which replicates; the owner puts it into every move
 *  (TTMPeopleMoveFlag::Anchored) and the server accepts it within a grace window, so neither side corrects the other.
 *  Up to MaxHolders at once.
 *
 *  Placing (editor-operator): pivot = the plate's back centre on the wall, +X out of the wall, +Z up (the SM_GrabHandle
 *  pivot). HandleMesh defaults to /Game/Art/FirstPlayable/Meshes/SM_GrabHandle; until it is imported a placeholder bar
 *  (a slim cylinder 46 cm tall, 8 cm off the wall) is drawn. The Use box sits on the mesh's UsePoint socket. Pawns
 *  never collide with it.
 */
UCLASS()
class TOTHEMOON_API AGrabHandle : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:
	AGrabHandle();

	/** Any side (replicated through the holders' movement): how many hold it now (server: exact). */
	int32 GetNumHolders() const { return Holders.Num(); }

	/** Any side: where the hand goes (the mesh's Hand_R socket, else the bar centre), world. */
	FTransform GetHandTransform() const;

	// ---- IUseInteractable ----
	virtual FText GetUsePrompt() const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override {}

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Any side: the handle art (or the placeholder) and the Use box on its UsePoint socket. */
	void ApplyArt();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Grab Handle")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Grab Handle")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** The Use box (Visibility only, no pawn collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Grab Handle")
	TObjectPtr<UBoxComponent> UseZone;

	/** The handle mesh (pipeline-artist's SM_GrabHandle). Missing = the placeholder bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grab Handle|Art")
	TSoftObjectPtr<UStaticMesh> HandleMesh;

	/** How many can hang on it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grab Handle", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaxHolders = 2;

	/** Server: who holds it. */
	TArray<TWeakObjectPtr<APlayerController>> Holders;

	/** The placeholder is drawn (no art). */
	bool bPlaceholder = true;
};
