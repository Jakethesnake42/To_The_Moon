// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Damage/ShipDamageZoneActor.h"
#include "ShipZoneActors.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  A wall damage zone: CabinPort, CabinStarboard or CargoHold (Docs/Art/DamageZones_Brief.md section 3). One actor per
 *  zone per level, at the bay's pivot on the wall's inner face line at floor level: the port wall yawed +90 (faces +X
 *  world), the starboard wall -90. Cosmetic, every machine (see AShipDamageZoneActor).
 *
 *  Panel: Intact / Dented / Holed (+ NS_Hiss at Hole) / Patched / Fixed (riveted). Cabins add the dado vent with
 *  NS_Fire_Small while burning, a wall scorch once it has burned and a floor scorch after the fire goes out. The hold on
 *  the cargo level can show a popped tie-down (bUsePoppedTieDown) while Dented or Holed: it has collision, so crates catch
 *  on it.
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AShipWallZoneActor : public AShipDamageZoneActor
{
	GENERATED_BODY()

public:

	AShipWallZoneActor();

	virtual FTransform GetHoleWorldTransform() const override;

protected:

	virtual void LoadArt() override;
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) override;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> DadoVent;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> WallScorch;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> FloorScorch;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> PoppedTieDown;

	/** Stencil on the panel's label corner. Empty = the zone's default (CABIN PORT, CABIN STBD, HOLD). */
	UPROPERTY(EditAnywhere, Category = "Wall Zone")
	FText LabelText;

	/** Cargo level, hold zone: show the popped tie-down while Dented or Holed. */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Tie-down")
	bool bUsePoppedTieDown = false;

	/** Where the popped tie-down sits, relative to this actor: on the floor D-ring, +X along the rail. Default: tie-down L1
	 *  (-80, -650, 35) from the hold pivot (-200, -700, 35) yawed +90. */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Tie-down")
	FTransform TieDownRelative;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelIntactMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelDentedMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelHoledMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelPatchedMesh;

	/** Fixed (the EVA crew riveted a plate on outside). */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelFixedMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> DadoVentMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> WallScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> FloorScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PoppedTieDownMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> HissSystem;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> FireSystem;

private:

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> PanelMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> HissFx;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FireFx;
};

/**
 *  The engine bay zone (Docs/Art/DamageZones_Brief.md section 4): a service panel on the aft bulkhead's inner face at
 *  (+150, -415, 35), facing the nose, with a junction box. Cosmetic, every machine.
 *  Intact: door shut. Dented: door ajar 30, sparks slow, small scorch above the box. Holed (Broken): door open 70, fuse
 *  popped, sparks fast, smoke wisp, full scorch. Patched (F3 call): door ajar, fuse seated, no sparks. Fixed: shut, the
 *  scorches stay for the mission. On fire: NS_Fire_Small at the panel's Fire socket, vent scorch, floor scorch after.
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AShipEngineBayZoneActor : public AShipDamageZoneActor
{
	GENERATED_BODY()

public:

	AShipEngineBayZoneActor();

	/** The junction box's Sparks socket (where F5's wrench job and the hit burst happen). */
	virtual FTransform GetHoleWorldTransform() const override;

protected:

	virtual void LoadArt() override;
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) override;
	virtual void AnimateVisual(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> JunctionBody;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> JunctionDoor;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> Fuse;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> BoxScorch;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> VentScorch;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> FloorScorch;

	/** Door angles (UE yaw about the Door socket's +Z; + opens). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float DoorAjarYawDeg = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float DoorOpenYawDeg = 70.0f;

	/** The door swings to its new angle with this time constant (s). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning", meta = (ClampMin = "0.0"))
	float DoorResponseSeconds = 0.08f;

	/** Popped fuse: out along the seat's +Z, then tilted. */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float FusePopOutCm = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float FusePopTiltDeg = 20.0f;

	/** Box scorch scale while only sparking (dented) and once broken. */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float BoxScorchSmallScale = 0.5f;

	/** NS_Sparks' "User.Rate" for slow (dented) and fast (broken). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float SparksRateSlow = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float SparksRateFast = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> PanelMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> JunctionBodyMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> JunctionDoorMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> FuseMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> WallScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> FloorScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Effects")
	TSoftObjectPtr<UNiagaraSystem> SparksSystem;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Effects")
	TSoftObjectPtr<UNiagaraSystem> SmokeSystem;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Effects")
	TSoftObjectPtr<UNiagaraSystem> FireSystem;

private:

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SparksFx;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SmokeFx;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FireFx;

	float DoorTargetYaw = 0.0f;
	float DoorYaw = 0.0f;
};

/**
 *  The nose zone (Docs/Art/DamageZones_Brief.md section 5): overlays on the windshield. Place it on FD_NoseBulkhead's
 *  Glass socket (MountActor + MountSocket "Glass", then Snap To Mount). Cosmetic, every machine.
 *  Dented: cracked. Holed: shattered + a small NS_Hiss. Patched: patched. Fixed: clean glass. Junk (any state): the tray,
 *  the tape and the foil, one by one from the replicated junk mask.
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AShipNoseZoneActor : public AShipDamageZoneActor
{
	GENERATED_BODY()

public:

	AShipNoseZoneActor();

	virtual FTransform GetHoleWorldTransform() const override;

protected:

	virtual void LoadArt() override;
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) override;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> Cracked;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> Shattered;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> Patched;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> JunkTray;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> JunkTape;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> JunkFoil;

	/** NS_Hiss is the wall's size; the windshield's is smaller. */
	UPROPERTY(EditAnywhere, Category = "Nose Zone|Effects")
	float HissScale = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> CrackedMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> ShatteredMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> PatchedMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> JunkTrayMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> JunkTapeMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> JunkFoilMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> HissSystem;

private:

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> HissFx;
};
