// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "LaunchReadyButton.generated.h"

class UAudioComponent;
class UBoxComponent;
class USoundBase;
class USceneComponent;
class UStaticMeshComponent;

/**
 *  The green Ready to Launch button inside the hold door. Any crew member holds Use on it for HoldSeconds
 *  (1 s) to end Boarding: the director advances to Pre-flight Checks, which closes the cargo manifest.
 *  With crates not aboard, the prompt warns in amber ("0/4 crates aboard, the rest stay behind!"), the hold is
 *  MissingCargoHoldSeconds (3 s) with the buzzer, and after the Ready every player gets a [Cargo] notice naming what was
 *  left on the dock. Never a hard block (like the launch key with items unsigned).
 *
 *  Server: validates the phase (refused outside Boarding with a [Mission] message), counts who is pressing,
 *          calls AdvancePhase once. Two players finishing in the same frame give one phase change.
 *  Clients: the pressed state replicates; the cap sinks while anyone holds it (cosmetic). CanUse reads the replicated
 *           mission phase, so the HUD prompt only shows during Boarding.
 *  Meshes: set Base Mesh = SM_Ctrl_Button_Base and Cap Mesh = SM_Ctrl_Button_Cap_Green on the Blueprint or instance.
 */
UCLASS()
class ALaunchReadyButton : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	ALaunchReadyButton();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/**
	 *  Server: ends Boarding if the mission is in Boarding, otherwise tells User why not ([Mission] message).
	 *  Shared by the button and the ReadyToLaunch debug command. Returns true if the phase advanced.
	 */
	static bool TryEndBoarding(APlayerController* User, const UObject* WorldContextObject);

	/** Any side: crates (not bags) on the manifest that can still be loaded, and how many are aboard, from the replicated
	 *  manifest. False when the run has no crates. */
	static bool CountCratesAboard(const UObject* WorldContextObject, int32& OutAboard, int32& OutTotal);

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	/** The part that sinks while pressed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UStaticMeshComponent> CapMesh;

	/** Trace target for Use (blocks only the Visibility channel), so the button is usable whatever the meshes' collision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UBoxComponent> UseZone;

	/** Seconds Use must be held. Tuning (spec: 1 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Button", meta = (ClampMin = "0", Units = "Seconds"))
	float HoldSeconds = 1.0f;

	/** Seconds Use must be held while crates are not aboard. Tuning (like the launch key's unsigned hold, 3 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Button", meta = (ClampMin = "0", Units = "Seconds"))
	float MissingCargoHoldSeconds = 3.0f;

	/** Played while someone holds the button with crates not aboard (every machine). Default: the launch key buzzer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<USoundBase> BuzzerSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UAudioComponent> BuzzerAudio;

	/** How the cap moves while held, in the button's local space (cm). The meshes are modelled facing +Z, so rotate the actor so +Z points out of the wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Button")
	FVector CapPressOffset = FVector(0.0f, 0.0f, -1.5f);

private:

	UFUNCTION()
	void OnRep_PressedCount();

	void UpdateCapVisual();

	/** Any side: the buzzer plays while pressed with the cargo hold latched as missing. */
	void RefreshBuzzer();

	/** Server: the hold time read when the first hold started, kept until nobody holds it (the hold must not change
	 *  mid-press, Cargo/UseInteractable.h). 0 = not held. Replicated so the clients' bars and buzzer agree. */
	UPROPERTY(ReplicatedUsing = OnRep_PressedCount)
	float LatchedHoldSeconds = 0.0f;

	/** Any side: the hold this press uses (latched while held, else live from the manifest). */
	float GetLiveHoldSeconds() const;

	/** Server: how many players are holding Use on the button right now. */
	UPROPERTY(ReplicatedUsing = OnRep_PressedCount)
	int32 PressedCount = 0;

	FVector CapRestLocation = FVector::ZeroVector;
};
