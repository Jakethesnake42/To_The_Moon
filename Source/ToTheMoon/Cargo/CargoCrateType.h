// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CargoCrateType.generated.h"

/**
 *  One kind of cargo crate (Small, Standard, Fragile, Heavy...). One data asset per type, made in the editor
 *  (e.g. /Game/Cargo/Types/DA_CrateType_Heavy) and referenced by each placed crate's UCargoItemComponent.
 *
 *  Money numbers are PLACEHOLDERS (Docs/CargoBoarding_Plan.md, "Placeholder numbers") until economy-designer
 *  sets them. Masses are not here: they are physics settings on the crate Blueprints (physics-netcode).
 *  Read on server and clients (the HUD shows DisplayName); never changed at runtime.
 */
UCLASS(BlueprintType)
class UCargoCrateType : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Short player-facing name, used in the manifest line and fee reasons (e.g. "Heavy"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	FText DisplayName;

	/** What the client says the crate is worth. Payout (stage 6) builds on it. PLACEHOLDER (economy-designer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Economy", meta = (ClampMin = "0"))
	int32 DeclaredValue = 0;

	/** Charged once per crate per mission when the crate is not in the hold at the end of Boarding. PLACEHOLDER (economy-designer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Economy", meta = (ClampMin = "0"))
	int32 ForfeitFee = 0;

	/** True for crates that need two people to lift (the heavy crate). Informational for gameplay/UI; lift rules live in physics-netcode's grab code. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	bool bTwoPersonLift = false;

	/** DisplayName, or the asset name if no display name was set. */
	FText GetDisplayNameOrAssetName() const;
};
