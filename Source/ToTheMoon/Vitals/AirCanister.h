// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairTool.h"
#include "Repair/RepairToolHome.h"
#include "Cargo/UseInteractable.h"
#include "AirCanister.generated.h"

class UTextRenderComponent;
class UAudioComponent;
class APlayerController;

/**
 *  Stage 17 V2.7 (Docs/Vitals_Plan.md): the "Gopher Spacelines Spare Air" canister. A repair tool of kind AirCanister
 *  (about 4 kg, lost value LostValueAirCanister), so it gets the tool code's hooks, snap-back, overboard loss and the
 *  MissionStart reset (the only refill). Full (Charge 1) or Empty (Charge 0, an EMPTY tag on it; an empty one does
 *  nothing).
 *
 *  Holding it, aim at a blacked-out crewmate within CanisterReachCm (200 cm) and in sight, hold Use CanisterHoldSeconds
 *  (2 s), "Give Zib air": their Air and Warmth go to at least CanisterFloor (50), a suit tank +50, and they wake by the
 *  wake rule. Holding the canister wins over any other Use on a crewmate (the controller's use trace returns the held
 *  canister whenever it is aimed at one; the canister is its own Use target, like the extinguisher). Refusals: a
 *  conscious crewmate, a dead one, a passenger.
 *
 *  Server: the use checks (at the start and every tick), the gift, the charge. Every machine: Charge replicates (the tag).
 */
UCLASS()
class TOTHEMOON_API AAirCanisterTool : public ARepairTool, public IUseInteractable
{
	GENERATED_BODY()

public:

	AAirCanisterTool();

	/** Any side: the canister Pawn holds, or null. */
	static AAirCanisterTool* GetHeldCanister(const APawn* Pawn);

	/** Local (the controller's use trace): the held canister when User aims it at a crewmate or a passenger, else null. */
	static AAirCanisterTool* GetUseTargetFor(const APlayerController* User);

	bool IsEmpty() const { return Charge <= 0.0f; }

	/** Tests (ignored in Shipping): while set, every canister is aimed at this crewmate (ttm.VitalsTest's use path). */
	static TWeakObjectPtr<ACharacter>& TestAimOverride();

	/** Any side: who User aims this canister at: a crewmate within reach and in sight (OutCrew), else a passenger in the
	 *  plain use trace (OutPassenger). False when neither. */
	bool FindAimTarget(const APlayerController* User, ACharacter*& OutCrew, AActor*& OutPassenger) const;

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void OnChargeChanged() override;
	virtual void OnToolArtApplied() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** "EMPTY", shown on an empty canister (the placeholder's tag; the art's is EmptyTagMesh). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Air Canister")
	TObjectPtr<UTextRenderComponent> EmptyTag;

	/** The red cap on top (placeholder; hidden with the art). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Air Canister")
	TObjectPtr<UStaticMeshComponent> Cap;

	/** V5 (Docs/Art/Brief_Stage17V5_Vitals.md 4d): SM_AirCanister_EmptyTag at the art's Tag socket while empty. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Air Canister")
	TObjectPtr<UStaticMeshComponent> EmptyTagMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Air Canister|Art")
	TSoftObjectPtr<UStaticMesh> EmptyTagArt;

	/** V5: the 2 s hold is running (server sets it; every machine hears the hiss loop at the canister, 3D). */
	UPROPERTY(ReplicatedUsing = OnRep_GivingAir)
	bool bGivingAir = false;

	UFUNCTION()
	void OnRep_GivingAir();

private:

	/** Why User can't give air to what they aim at now (empty when they can). */
	FText GetRefusalFor(const APlayerController* User, ACharacter* Crew, AActor* Passenger) const;

	/** Server: the hold starts or stops (the hiss). */
	void SetGivingAir(bool bOn);

	/** Every machine: the hiss loop on while bGivingAir. */
	void UpdateHissLoop();

	/** Server: the crewmate the running hold is for. */
	TWeakObjectPtr<ACharacter> ServerGiveTarget;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HissAudio;

	/** Every machine: the charge last seen, so only a live full-to-empty pops (a change before BeginPlay is a late
	 *  joiner's first read and stays quiet). */
	float LastSeenCharge = 1.0f;
};

/**
 *  Stage 17 V2.7: the SPARE AIR rack, two canister bays on the hold's starboard wall (about (200,-600,120) in
 *  Lvl_CargoRun and Lvl_PassengerRun, aft of the LIFE RING station). A tool home: grab a canister off a bay, let it go
 *  near the bay and it snaps back (like the hook boards); MissionStart puts both back full. +X out of the wall.
 */
UCLASS()
class TOTHEMOON_API ASpareAirRack : public ARepairToolHome
{
	GENERATED_BODY()

public:

	ASpareAirRack();
};
