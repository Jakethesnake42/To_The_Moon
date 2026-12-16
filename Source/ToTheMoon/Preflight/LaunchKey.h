// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "LaunchKey.generated.h"

class UAudioComponent;
class USoundBase;

/**
 *  The launch key in the cockpit (Docs/PreflightChecks_Plan.md, Decision 5). Any crew member holds Use on it to end
 *  Pre-flight Checks: AllSignedHoldSeconds (1 s) when every check button is green, UnsignedHoldSeconds (3 s) with a
 *  buzzer otherwise. Never a hard block. Ending the phase is what takes the checklist snapshot (any route does).
 *
 *  Server: refuses outside Pre-flight Checks with a [Mission] message; on completion calls AdvancePhase once (a second
 *          player finishing in the same frame finds the phase already over).
 *  Clients: the hold time and the prompt come from the replicated checklist, so the local bar and the server agree.
 *           The key turns (MovingActiveRotation, 90 degrees) while held and stays turned after a launch; the buzzer
 *           plays on every machine while someone holds it with items unsigned.
 *  Note: the hold time follows the lamps live; signing a button mid-hold shortens the hold.
 *  Meshes: Base Mesh = the key escutcheon (or none), Moving Mesh = the launch key from the console kit.
 */
UCLASS()
class ALaunchKey : public APreflightControlBase
{
	GENERATED_BODY()

public:

	ALaunchKey();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;

	/**
	 *  Server: ends Pre-flight Checks if the mission is in it, otherwise tells User why not ([Mission] message).
	 *  Shared by the key and the LaunchNow debug command. Returns true if the phase advanced.
	 */
	static bool TryLaunch(APlayerController* User, const UObject* WorldContextObject, const TCHAR* Source);

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsMovingPartActive() const override;
	virtual void OnPressedChanged() override;

	/** Hold time when every check button is green. Tuning (spec: 1 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch Key", meta = (ClampMin = "0.1", Units = "Seconds"))
	float AllSignedHoldSeconds = 1.0f;

	/** Hold time with any button not green. Tuning (spec: 3 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch Key", meta = (ClampMin = "0.1", Units = "Seconds"))
	float UnsignedHoldSeconds = 3.0f;

	/** Played (looping is up to the sound) while the key is held with items unsigned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch Key")
	TObjectPtr<USoundBase> BuzzerSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Launch Key")
	TObjectPtr<UAudioComponent> BuzzerAudio;

private:

	UFUNCTION()
	void OnRep_Turned();

	/** Any side: starts or stops the buzzer from the replicated pressed state and lamps. */
	void RefreshBuzzer();

	/** Server: the key launched the ship this mission (stays turned until MissionStart). */
	UPROPERTY(ReplicatedUsing = OnRep_Turned)
	bool bTurned = false;
};
