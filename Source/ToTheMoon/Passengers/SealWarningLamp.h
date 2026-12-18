// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SealWarningLamp.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Which SEAL WARNING lamp this is (Docs/Art/Brief_Stage11_Blowout.md section 2). */
UENUM(BlueprintType)
enum class ESealWarningLampStyle : uint8
{
	/** Above the rear door: SM_SealWarn_DoorHousing with SM_SealWarn_DoorFace_Off / _On on its Face socket. */
	Door,
	/** On a CYCLE panel: SM_SealWarn_TileBracket with SM_SealWarn_Tile_Off / _On on its Tile socket. */
	Tile
};

/**
 *  Stage 11 (Docs/PassengerExtras_Plan.md section 4): a SEAL WARNING lamp. Blinks 1 Hz, on-phase first, through the
 *  blowout's 3 s warning (UInFlightEventComponent::GetSealWarningBlink), Off (Ink) otherwise: a sibling-mesh swap.
 *  Every machine polls the replicated blowout state; the actor is not replicated. Until the kit meshes are imported it
 *  shows the airlock's red lens (SM_Airlock_Lens_Red_Off / _On) with a "SEAL WARNING" label.
 *  Place one above the rear door (Door) and one on each CYCLE panel (Tile); the cockpit's DOORS & AIR REAR DOOR lens
 *  blinks by itself (AFlightDeckConsole).
 */
UCLASS()
class ASealWarningLamp : public AActor
{
	GENERATED_BODY()

public:

	ASealWarningLamp();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	ESealWarningLampStyle Style = ESealWarningLampStyle::Door;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<USceneComponent> Root;

	/** The housing (Door) or the bracket (Tile). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> HousingMesh;

	/** The face (Door) or the tile (Tile): swaps between the Off and On meshes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> FaceMesh;

	/** Only while the kit meshes are missing (they carry the legend). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UTextRenderComponent> Label;

private:

	void ApplyArt();
	void Refresh();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> OffMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> OnMesh;

	FTimerHandle RefreshTimerHandle;
	int8 ShownOn = -1;
};
