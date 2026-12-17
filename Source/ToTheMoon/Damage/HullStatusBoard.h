// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Damage/ShipDamageTypes.h"
#include "HullStatusBoard.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** One lens look on the Hull Status Board (Docs/Art/DamageZones_Brief.md section 1). */
UENUM(BlueprintType)
enum class EHullBoardLens : uint8
{
	Off,
	Ok,
	Dent,
	Patch,
	Hole,
	Fire,
	/** F5.10: a held hole (taped, plugged, a plate on it): steady red with a tape bar. The Hole lens while it is missing. */
	HoleHeld
};

/**
 *  The Hull Status Board above the windshield (Docs/ShipFlightDamage_Plan.md F3, Docs/Art/DamageZones_Brief.md section 1):
 *  a 60s mimic board with one jewel lamp per damage zone. Place one per level on FD_NoseBulkhead's HullBoard socket
 *  (MountActor + Snap To Mount).
 *
 *  Not replicated, cosmetic: every machine reads UShipDamageComponent's replicated zones and picks a lens per zone:
 *  Intact / Fixed Ok, Dented Dent, Patched Patch, Holed Hole (pulses), on fire Fire (flashes, over anything), unpowered
 *  Off. Blinks run on each machine's own clock (they need not be in sync).
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AHullStatusBoard : public AActor
{
	GENERATED_BODY()

public:

	AHullStatusBoard();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** The lens a zone state shows at a moment of the blink (TimeSeconds = any local clock). */
	EHullBoardLens GetLensFor(EShipDamageZone Zone, const FShipZoneNetState& State, double TimeSeconds) const;

	/** Editor: moves the board onto MountActor's HullBoard socket. */
	UFUNCTION(CallInEditor, Category = "Hull Board|Mount")
	void SnapToMount();

	/** Board power (F7 may cut it with the antenna or a power fault). Off = every lamp dark. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hull Board")
	bool bPowered = true;

protected:

	virtual void BeginPlay() override;

	void LoadArt();
	void ShowLenses(double TimeSeconds, bool bForce);

	UPROPERTY(VisibleAnywhere, Category = "Hull Board")
	TObjectPtr<UStaticMeshComponent> Board;

	/** One lamp per zone, in EShipDamageZone order. */
	UPROPERTY(VisibleAnywhere, Category = "Hull Board")
	TArray<TObjectPtr<UStaticMeshComponent>> Lenses;

	/** Hole pulse: period and on time (s). Brief: 1 Hz, 0.7 on / 0.3 off. */
	UPROPERTY(EditAnywhere, Category = "Hull Board|Blink", meta = (ClampMin = "0.05"))
	float HolePeriodSeconds = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Blink", meta = (ClampMin = "0.0"))
	float HoleOnSeconds = 0.7f;

	/** Fire flash: 2.5 Hz, 0.2 on / 0.2 off. Keep under 3 Hz (photosensitivity). */
	UPROPERTY(EditAnywhere, Category = "Hull Board|Blink", meta = (ClampMin = "0.05"))
	float FirePeriodSeconds = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Blink", meta = (ClampMin = "0.0"))
	float FireOnSeconds = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Mount")
	TObjectPtr<AActor> MountActor;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Mount")
	FName MountSocket = TEXT("HullBoard");

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> BoardMesh;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> LensOffMesh;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> LensOkMesh;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> LensDentMesh;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> LensPatchMesh;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> LensHoleMesh;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> LensFireMesh;

	UPROPERTY(EditAnywhere, Category = "Hull Board|Art")
	TSoftObjectPtr<UStaticMesh> LensHoleHeldMesh;

private:

	/** Loaded lens meshes, indexed by EHullBoardLens. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> LensMeshes;

	/** What each lamp shows now. */
	TArray<EHullBoardLens> ShownLens;
};
