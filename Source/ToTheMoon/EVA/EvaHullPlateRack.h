// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairToolHome.h"
#include "EvaHullPlateRack.generated.h"

class ARepairTool;
class UInstancedStaticMeshComponent;
class UStaticMesh;

/**
 *  The hull plate rack on the airlock wall (Docs/EVA_Plan.md "The airlock room", F6a builds it, F6b's rivet job uses it):
 *  4 hull plates (the airlock tuning's HullPlatesOnRack), refilled at MissionStart by the repair system like every tool
 *  home (lost plates replaced, the rest sent home).
 *
 *  PlateClass is the F6b hull plate (1 m, 6 kg). Until F6b sets it the rack is empty: no class, no plates (it never
 *  spawns the inside patch plate in its place). Server: PlatesOnRack (plates on their hooks) replicates for the label.
 *  Placing: pivot on the floor against the wall, +X out of the wall; the plates hang side by side along Y.
 *  Art (F6a, soft paths): SM_Airlock_PlateRack as the body (ARepairToolHome's ArtBodyMesh), the hooks on its
 *  Home_Plate_1..4 sockets (1 is taken first). PlateMesh (SM_Tool_HullPlate) is the plate's look: F6b's plate class uses
 *  it; until then (no PlateClass) the rack shows it on the empty slots as set dressing (no collision, not grabbable).
 *  In Lvl_CargoRun: AF (125, -95, 0) facing -X (into the room).
 */
UCLASS()
class TOTHEMOON_API AEvaHullPlateRack : public ARepairToolHome
{
	GENERATED_BODY()

public:

	AEvaHullPlateRack();

	/** Any side: plates on their hooks now (replicated), and how many the rack holds. */
	int32 GetPlatesOnRack() const { return PlatesOnRack; }
	int32 GetRackSize() const { return Hooks.Num(); }

	/** The first rack in the world, or null. */
	static AEvaHullPlateRack* Get(const UObject* WorldContextObject);

	/** The hull plate's look (F6b's plate class reads it). */
	const TSoftObjectPtr<UStaticMesh>& GetPlateMesh() const { return PlateMesh; }

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_PlatesOnRack();

	/** Server, 2 Hz: count the plates on their hooks. */
	void RecountPlates();

	void RefreshLabel();

	/** Every machine: SM_Tool_HullPlate on the art's slots while there is no PlateClass (set dressing). */
	void RefreshDisplayPlates();

	/** The plates shown on the rack until F6b's plate class exists (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull Plate Rack")
	TObjectPtr<UInstancedStaticMeshComponent> DisplayPlates;

	/** The hull plate's look (soft; skipped until imported). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hull Plate Rack|Art")
	TSoftObjectPtr<UStaticMesh> PlateMesh;

	/** The F6b hull plate class (AEvaHullPlateTool by default). Empty = no plates (the art shows display plates). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate Rack")
	TSubclassOf<ARepairTool> PlateClass;

	/** Gap between the plates' hooks along the rack (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate Rack", meta = (ClampMin = "1", Units = "Centimeters"))
	float PlateSpacingCm = 8.0f;

	UPROPERTY(ReplicatedUsing = OnRep_PlatesOnRack)
	int32 PlatesOnRack = 0;

private:

	FTimerHandle RecountTimerHandle;
};
