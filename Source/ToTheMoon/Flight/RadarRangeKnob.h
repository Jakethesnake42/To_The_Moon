// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "Flight/RadarScopeComponent.h"	// SetLinkedScope's inline TWeakObjectPtr assignment needs the full type (unity order)
#include "RadarRangeKnob.generated.h"

class URadarScopeComponent;
class USoundBase;
class UStaticMesh;

/** The knob's replicated position, and a counter so every machine clicks once per turn (Docs/Gotchas.md one-shots). */
USTRUCT()
struct FRadarRangeKnobState
{
	GENERATED_BODY()

	/** NEAR (a third of the range) instead of FAR. */
	UPROPERTY()
	bool bNear = false;

	/** Up by one on every turn (wraps; never reset). */
	UPROPERTY()
	uint8 TurnCount = 0;
};

/**
 *  The radar's RANGE knob (Docs/ShipFlightDamage_Plan.md F4.6 "Should"; Docs/Art/AsteroidField_Brief.md 4.6). Instant Use
 *  (E) turns it FAR <-> NEAR; anyone may turn it, any time, seated or standing (the spotter's control).
 *
 *  Server:  owns the setting (FRadarRangeKnobState, replicated).
 *  Every machine: turns the chicken-head pointer (FAR / NEAR yaw), clicks once per turn; URadarScopeComponent reads
 *  IsNearRange() to scale its picture.
 *  Meshes: BaseMesh = SM_FlightDeck_RadarKnobPlate, MovingMesh = SM_FlightDeck_RadarKnob on the plate's Knob socket (soft
 *  defaults, skipped until imported). Place it on the console's RadarKnob socket (AFlightDeckConsole::LinkedRangeKnob and
 *  "Snap Linked Actors").
 */
UCLASS()
class TOTHEMOON_API ARadarRangeKnob : public APreflightControlBase
{
	GENERATED_BODY()

public:

	ARadarRangeKnob();

	virtual void OnConstruction(const FTransform& Transform) override;

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** Any side: the knob is on NEAR (replicated). */
	UFUNCTION(BlueprintPure, Category = "Radar")
	bool IsNearRange() const { return KnobState.bNear; }

	/** Any side: the first range knob in the world, or null. */
	static ARadarRangeKnob* FindInWorld(const UObject* WorldContextObject);

	/** Local: the scope this knob drives (the prompt shows its live range). Set by the scope. */
	void SetLinkedScope(URadarScopeComponent* Scope) { LinkedScope = Scope; }
	URadarScopeComponent* GetLinkedScope() const { return LinkedScope.Get(); }

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The pointer is placed by this class (FAR / NEAR yaw), not by the base's two-pose rule. */
	virtual bool IsMovingPartActive() const override { return false; }
	virtual void OnPressedChanged() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Art")
	TSoftObjectPtr<UStaticMesh> PlateMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Art")
	TSoftObjectPtr<UStaticMesh> KnobMeshAsset;

	/** Pointer yaw about the plate's +Z (UE sign: + turns +X toward +Y, the pilot's right). The brief's Blender FAR +35
	 *  (upper left) is UE -35; NEAR is UE +35. Check once in PIE. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	float FarYawDeg = -35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	float NearYawDeg = 35.0f;

	/** Click on every turn (every machine). Default /Game/Audio/SFX/SFX_ButtonPress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control|Sound")
	TObjectPtr<USoundBase> ClickSound;

private:

	void ApplyMeshes();
	void ApplyKnob(bool bClickIfTurned);

	UFUNCTION()
	void OnRep_KnobState();

	UPROPERTY(ReplicatedUsing = OnRep_KnobState)
	FRadarRangeKnobState KnobState;

	TWeakObjectPtr<URadarScopeComponent> LinkedScope;

	FRotator KnobRestRotation = FRotator::ZeroRotator;
	bool bKnobRestRecorded = false;
	uint8 ShownTurnCount = 0;
};
