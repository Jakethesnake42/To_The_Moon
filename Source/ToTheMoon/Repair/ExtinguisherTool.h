// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairTool.h"
#include "Cargo/UseInteractable.h"
#include "ExtinguisherTool.generated.h"

class APlayerController;
class UAudioComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMeshComponent;

/**
 *  An extinguisher (Docs/ShipFlightDamage_Plan.md F5.8): 6 kg, 12 s of foam, two of them on wall brackets
 *  (AExtinguisherBracket). With it in hand, Use always sprays where you look (no target: the player controller's use
 *  trace returns the held extinguisher itself). Continuous hold.
 *
 *  Server: while sprayed the charge runs down (empty: the hold ends, "pfft"); UShipRepairComponent counts the jet's
 *  foam on burning zones. Every machine: bSpraying and the charge replicate (the gauge, the held-tool strip, the foam
 *  effect later). The recoil is a predicted push on the sprayer in UToTheMoonCharacterMovementComponent (physics-netcode:
 *  RecoilCmS from the repair tuning; crouch, brace, foam push).
 */
UCLASS()
class TOTHEMOON_API AExtinguisherTool : public ARepairTool, public IUseInteractable
{
	GENERATED_BODY()

public:

	AExtinguisherTool();

	// IUseInteractable (self-use while held)
	virtual FText GetUsePrompt() const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override {}
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;

	/** Any side: someone is spraying it right now (replicated). */
	UFUNCTION(BlueprintPure, Category = "Extinguisher")
	bool IsSpraying() const { return bSpraying; }

	/** Any side: the controller spraying it (server: exact; clients: the holder's, while bSpraying). */
	APlayerController* GetSprayer() const;

	/** Any side: where the foam leaves the can and which way it goes (the holder's view, flat or not). False when not
	 *  held. The origin is the art's Nozzle socket, else the actor. */
	bool GetJet(FVector& OutOrigin, FVector& OutDirection) const;

	/** Any side: the nozzle, world (the art's Nozzle socket, else the placeholder can's +Z end). */
	FTransform GetNozzleWorldTransform() const;

	virtual void Refill() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnToolArtApplied() override;
	virtual void OnChargeChanged() override;

	/** Every machine: the foam jet (NS_FoamJet at the Nozzle, User.Pressure) and the spray loop while spraying. */
	void UpdateSprayLook();

	/** The gauge needle (SM_Tool_Extinguisher_Needle at the art's Gauge socket): charge / full. */
	UPROPERTY(VisibleAnywhere, Category = "Extinguisher")
	TObjectPtr<UStaticMeshComponent> Needle;

	UPROPERTY(EditDefaultsOnly, Category = "Extinguisher")
	TSoftObjectPtr<UStaticMesh> NeedleMesh;

	/** NS_FoamJet (Docs/Art/InsideRepairs_Brief.md): User.Pressure 1 until the last 2 s, down to 0.4; 0.15 when empty. */
	UPROPERTY(EditAnywhere, Category = "Extinguisher")
	TSoftObjectPtr<UNiagaraSystem> FoamJetSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FoamJetFx;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SprayLoop;

	/** Every machine: when the empty droop ends (world seconds; 0.4 s after the last foam). */
	double EmptyDroopUntil = 0.0;

	/** Server: the controller holding Use on it. */
	TWeakObjectPtr<APlayerController> SprayerPC;

	UPROPERTY(Replicated)
	bool bSpraying = false;

	/** Server: the empty "pfft" was said for this press. */
	bool bToldEmpty = false;
};
