// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvaCrewOutsideLamp.generated.h"

class UAudioComponent;
class UMaterialInterface;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  The CREW OUTSIDE bar on the flight console (Docs/EVA_Plan.md "Felt motion: why the pilot matters" and "Art brief
 *  calls"; Docs/Art/EVA_Brief.md section 11; ArtStyle "EVA (F6)": only red blinks), two lamps, F6a:
 *   - CREW OUT, a Signal Blue diamond: lit steady while anyone is past the hatch (on a tether or adrift).
 *   - ADRIFT, a Hazard Red triangle: blinks 1 Hz (0.7 s on) while anyone is adrift, with the buzzer once per blink, in
 *     step with the adrift suit's backpack beacon. Off is Ink.
 *  The pilot panel line ("CREW OUTSIDE: 2") comes from AEvaAirlock::BuildPilotPanelLine.
 *
 *  Not replicated, cosmetic: every machine counts the crew outside itself (AEvaAirlock::CountCrewOutside, from the
 *  replicated movement and tether state) at 20 Hz. Placeholder lenses (a flattened cube turned 45 degrees, a flattened
 *  cone) and legends until the art lands: the soft meshes default to the brief's SM_FlightDeck_CrewLamp_Off/_On,
 *  SM_FlightDeck_AdriftLamp_Off/_On and SM_FlightDeck_CrewBar in the kit folder, each skipped until imported.
 *  Placing: anywhere on the flight deck: at BeginPlay it snaps onto the AFlightDeckConsole's CrewBar socket (the
 *  console art's, the threat bar's mirror on the pilot's left) when the console mesh has it (bSnapToConsole; Snap To
 *  Console in the editor does it while placing). With the art the legends are printed on the bar, the lit lens is
 *  swapped in for the unlit one, and SFX_AdriftBuzzer (a loop) plays from the bar while anyone is adrift; SFX_CrewOutBlip
 *  once as CREW OUT lights. NoCollision.
 */
UCLASS()
class TOTHEMOON_API AEvaCrewOutsideLamp : public AActor
{
	GENERATED_BODY()

public:

	AEvaCrewOutsideLamp();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Editor: put the bar on the console's CrewBar socket now (it also snaps itself at BeginPlay). */
	UFUNCTION(CallInEditor, Category = "Lamp")
	void SnapToConsole();

	/** Any side: the CREW OUT lamp is lit / the ADRIFT lamp is lit now (in the on part of its blink). */
	bool IsCrewLampLit() const { return bCrewLit; }
	bool IsAdriftLampLit() const { return bAdriftLit; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void Refresh();
	void ApplyLook();

	/** Every machine: attach to the console's CrewBar socket if the console mesh has it (true when attached). */
	bool TrySnapToConsole(bool bAttach);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<USceneComponent> Root;

	/** The bar housing (art only: hidden until SM_FlightDeck_CrewBar is imported). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> BarMesh;

	/** CREW OUT: the unlit lens (always shown) and the lit lens (shown while lit; LitMaterial on it). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> LensMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> LitMesh;

	/** ADRIFT: the unlit lens and the lit lens (AdriftLitMaterial on it). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> AdriftLensMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> AdriftLitMesh;

	/** Legends under the lenses: CREW OUT (with the count) and ADRIFT. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UTextRenderComponent> AdriftLabel;

	/** Optional lit-lens materials (SignalBlue_Glow / HazardRed_Glow on MI_Palette_Lamp); empty = the mesh's own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	TObjectPtr<UMaterialInterface> LitMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	TObjectPtr<UMaterialInterface> AdriftLitMaterial;

	/** The art (soft, skipped until imported). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	TSoftObjectPtr<UStaticMesh> LampOffMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	TSoftObjectPtr<UStaticMesh> LampOnMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	TSoftObjectPtr<UStaticMesh> AdriftOffMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	TSoftObjectPtr<UStaticMesh> AdriftOnMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	TSoftObjectPtr<UStaticMesh> BarMeshAsset;

	/** Legend colours: lit (Signal Blue / Hazard Red) and unlit (Hull Cream on the Ink face). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	FColor LitLabelColor = FColor(0x3A, 0x86, 0xFF);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	FColor AdriftLitLabelColor = FColor(0xE6, 0x39, 0x46);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Look")
	FColor UnlitLabelColor = FColor(0xF4, 0xEA, 0xD5);

	/** Snap onto the console's CrewBar socket at BeginPlay (off: stay where placed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bSnapToConsole = true;

	/** The buzzer while anyone is adrift: a looping sound plays from the bar the whole time (SFX_AdriftBuzzer, 1 s
	 *  cycle in step with the lamp), a one-shot sounds once per ADRIFT blink (the stand-in SFX_LaunchKeyBuzzer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Sound")
	TObjectPtr<USoundBase> AdriftBuzzSound;

	/** One soft note as CREW OUT lights. Default SFX_CrewOutBlip (none before it is imported). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp|Sound")
	TObjectPtr<USoundBase> CrewOutBlipSound;

private:

	FTimerHandle RefreshTimerHandle;
	bool bCrewLit = false;
	bool bAdriftLit = false;
	bool bArtApplied = false;
	bool bCrewLensArt = false;
	bool bAdriftLensArt = false;
	bool bSnapped = false;
	int32 SnapTries = 0;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BuzzAudio;
	int32 ShownClipped = -1;
	int32 ShownAdrift = -1;
	/** F6c: the ADRIFT label as last set ("ADRIFT 0:41"), so it is only rebuilt when it changes. */
	FString ShownAdriftText;
	int64 LastBuzzBlink = -1;
};
