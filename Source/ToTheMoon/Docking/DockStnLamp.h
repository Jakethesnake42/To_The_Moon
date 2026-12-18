// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DockStnLamp.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  F7: the cockpit's DOCKING STN repeater lamp (Docs/ShipFlightDamage_Plan.md F7D.3; Docs/Art/Docking_Brief.md
 *  SM_FlightDeck_DockStnLamp_Off / _On). Lit Signal Blue while the docking station has the back-in (YOU HAVE CONTROL), so
 *  the pilot knows who has her. Placed on the flight deck pedestal beside the AUTO cap.
 *
 *  Every machine, local and cosmetic: reads UDockingControlComponent::GetControl() (from replicated state) five times a
 *  second and swaps the mesh. Not replicated itself (a level actor exists on every machine).
 */
UCLASS()
class TOTHEMOON_API ADockStnLamp : public AActor
{
	GENERATED_BODY()

public:

	ADockStnLamp();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** "Cockpit DOCKING STN lamp FD_DockStnLamp: LIT (mesh SM_FlightDeck_DockStnLamp_On) at X=..." for DockStatus. */
	FString DescribeLamp() const;

protected:

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking")
	TObjectPtr<UStaticMeshComponent> Lamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking")
	TSoftObjectPtr<UStaticMesh> OnAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking")
	TSoftObjectPtr<UStaticMesh> OffAsset;

private:

	void LoadLampMeshes();
	void SetLampLit(bool bLit);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> OnMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> OffMesh;

	bool bShownLit = false;
};
