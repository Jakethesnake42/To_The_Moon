// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CargoCrateType.generated.h"

class UMaterialInterface;
class USoundBase;
class UStaticMesh;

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

	/**
	 *  Contract pay for delivering one crate of this type (Docs/RefuelPayout_Plan.md, Decision 8): x the template's
	 *  ContractPayMultiplier, x0.5 if damaged, x0.8 if late. 0 until set per asset (Docs/Economy.md: Small 350,
	 *  Standard 600, Fragile 950, Heavy 1200).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Economy", meta = (ClampMin = "0"))
	int32 DeliveryPay = 0;

	/** True for crates that need two people to lift (the heavy crate). Informational for gameplay/UI; lift rules live in physics-netcode's grab code. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	bool bTwoPersonLift = false;

	/**
	 *  A passenger's bag (Carry-on, Suitcase, Trunk; Docs/PassengerRuns_Plan.md). Bags are on the manifest on Passenger and
	 *  Mixed runs only, ordinary crates on Cargo and Mixed runs only. Bags earn no delivery pay; losing one charges
	 *  ForfeitFee (left at the gate) or DeclaredValue (overboard) under the Passengers category.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	bool bIsLuggage = false;

	/**
	 *  Stage 14d (Docs/MixedRuns_Plan.md, "Oversized luggage"): a passenger's item too big for the rack (tuba case,
	 *  grandfather clock, canoe). Keep bIsLuggage off: it is a crate in every rule (hold, tie-down, dents, forfeit, lost,
	 *  unloaded and paid). Only on mixed runs: MissionStart rolls one of the level's oversize items and the ground crew
	 *  holds the others. It wears the OVERSIZE hang tag (SM_Decal_OversizeTag on the mesh's Tag socket) and its pay line
	 *  reads "Oversize luggage: <display name>".
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	bool bIsOversize = false;

	/** Put on every material slot of the crate's mesh while it is damaged (a red "DAMAGED" stencil look). Empty = no swap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Condition")
	TObjectPtr<UMaterialInterface> DamagedMaterial;

	/**
	 *  Stage 14d: shown in place of the crate's mesh while it is damaged (the art kit's _Damaged sibling: same pivot,
	 *  sockets and collision). Visual only: the crate's own mesh keeps its physics body and is just hidden. Set = used
	 *  instead of DamagedMaterial. Empty = DamagedMaterial (or no damaged look).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Condition")
	TObjectPtr<UStaticMesh> DamagedMesh;

	/** Played at the crate on every machine when it gets a dent (crunch; Fragile: crunch and glass tinkle). Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Condition")
	TObjectPtr<USoundBase> DamageSound;

	/**
	 *  Hard impact (dent) threshold, cm/s: a knock at least this hard along the contact normal dents the crate
	 *  (ACargoCrate::OnHardImpact, server). 0 = never dented. Read by ACargoCrate at BeginPlay (physics-netcode).
	 *  Tuned values (Docs/ArrivalUnload_Plan.md section 4): Small 700, Standard 500, Fragile 300, Heavy 350.
	 *  For reference: a free fall of h cm lands at sqrt(2 x 980 x h) cm/s (30 cm = 242, 50 = 313, 100 = 443).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Condition", meta = (ClampMin = "0", UIMax = "1500"))
	float HardImpactThresholdCmS = 500.f;

	/** DisplayName, or the asset name if no display name was set. */
	FText GetDisplayNameOrAssetName() const;
};
