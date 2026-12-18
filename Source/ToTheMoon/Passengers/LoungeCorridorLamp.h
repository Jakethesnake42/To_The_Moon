// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LoungeCorridorLamp.generated.h"

class UAudioComponent;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * The STAFF ONLY corridor's tired tube lamp (stage 13, Docs/PassengerExtras_Plan.md). Cosmetic only: not replicated,
 * runs on every machine that renders (each one flickers on its own random beat). A flickering lamp swaps
 * SM_Lounge_CorridorLamp_On/_Off, its light and the SFX_CorridorTube buzz go out with it, and every dropout crackles
 * (SFX_CorridorCrackle). bFlickers off is the dead tube: always Off, silent. Place one per corridor socket, or set
 * SnapToActor/SnapSocket to sit it on the corridor's `Lamp_1` / `Lamp_2` socket at BeginPlay.
 */
UCLASS()
class ALoungeCorridorLamp : public AActor
{
	GENERATED_BODY()

public:

	ALoungeCorridorLamp();

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Corridor Lamp")
	TObjectPtr<UStaticMeshComponent> LampMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Corridor Lamp")
	TObjectPtr<UPointLightComponent> TubeLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Corridor Lamp")
	TObjectPtr<UAudioComponent> TubeAudio;

	/** Lamp_1 flickers; Lamp_2 (false) is the dead tube, always Off. */
	UPROPERTY(EditAnywhere, Category = "Corridor Lamp")
	bool bFlickers = true;

	/** Optional: the corridor actor to sit on, at SnapSocket on its first mesh that has it. */
	UPROPERTY(EditInstanceOnly, Category = "Corridor Lamp")
	TObjectPtr<AActor> SnapToActor;

	UPROPERTY(EditAnywhere, Category = "Corridor Lamp")
	FName SnapSocket = TEXT("Lamp_1");

	/** Lit spell between dropouts, seconds (random in range). */
	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Flicker", meta = (ClampMin = "0.05"))
	float LitSecondsMin = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Flicker", meta = (ClampMin = "0.05"))
	float LitSecondsMax = 7.0f;

	/** One dropout, seconds (random in range). */
	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Flicker", meta = (ClampMin = "0.02"))
	float DropoutSecondsMin = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Flicker", meta = (ClampMin = "0.02"))
	float DropoutSecondsMax = 0.3f;

	/** Chance a dropout stutters: back on for a blink, then out again. */
	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Flicker", meta = (ClampMin = "0", ClampMax = "1"))
	float StutterChance = 0.4f;

	/** Empty: /Game/Art/FirstPlayable/Meshes/SM_Lounge_CorridorLamp_On and _Off. */
	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Art")
	TObjectPtr<UStaticMesh> OnMesh;

	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Art")
	TObjectPtr<UStaticMesh> OffMesh;

	/** Empty: /Game/Audio/SFX/SFX_CorridorCrackle, once per dropout. */
	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Sound")
	TObjectPtr<USoundBase> CrackleSound;

	/** Empty: /Game/Audio/SFX/SFX_CorridorTube (looping), while lit. */
	UPROPERTY(EditAnywhere, Category = "Corridor Lamp|Sound")
	TObjectPtr<USoundBase> TubeSound;

private:

	void SetLit(bool bNewLit, bool bCrackle);

	bool bLit = false;
	bool bLitApplied = false;
	/** The next lit spell is a stutter blink, not a full one. */
	bool bStutterNext = false;
};
