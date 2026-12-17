// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Damage/ShipDamageTypes.h"
#include "ShipDamageZoneActor.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  Base of the actors that show one damage zone in the cabin (Docs/Art/DamageZones_Brief.md section 8, "State map").
 *  Place one per zone in each level (wall zones: AShipWallZoneActor; engine bay: AShipEngineBayZoneActor; nose:
 *  AShipNoseZoneActor). Thrusters and the antenna have no inside art in F3: only their board lamp.
 *
 *  Not replicated, purely cosmetic: every machine reads UShipDamageComponent's replicated zone state each frame and swaps
 *  meshes and effects locally (the server owns the state). Late joiners draw the same thing from the same struct. A hit
 *  (HitSerial change) plays NS_HitBurst at the zone's hole point on every machine.
 *
 *  Art loads through soft defaults that tolerate missing assets (the FlightDeckAssets pattern): meshes under
 *  /Game/Art/FirstPlayable/Meshes, Niagara systems under /Game/Art/FirstPlayable/FX. A missing system is skipped quietly.
 */
UCLASS(Abstract)
class TOTHEMOON_API AShipDamageZoneActor : public AActor
{
	GENERATED_BODY()

public:

	AShipDamageZoneActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Damage Zone")
	EShipDamageZone GetZone() const { return Zone; }

	/** World transform of the zone's hole / hit point, +X out of the surface into the cabin. Any side. For F4 hits, the F5
	 *  air-leak draft and the patch plate. */
	UFUNCTION(BlueprintPure, Category = "Damage Zone")
	virtual FTransform GetHoleWorldTransform() const;

	/** The placed zone actor for Zone in this world, or null. Any side. */
	static AShipDamageZoneActor* FindZoneActor(const UObject* WorldContextObject, EShipDamageZone InZone);

	/** Editor: moves this actor onto MountActor's MountSocket (the nose overlays sit on the bulkhead's Glass socket). */
	UFUNCTION(CallInEditor, Category = "Damage Zone|Mount")
	void SnapToMount();

protected:

	virtual void BeginPlay() override;

	/** Loads the meshes onto the components and puts children on their sockets (OnConstruction and BeginPlay). */
	virtual void LoadArt() {}

	/** Shows State: meshes, overlays, effects. Every machine, local only. bInstant = no easing (first show, editor). */
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) {}

	/** Per-frame cosmetic easing (doors). */
	virtual void AnimateVisual(float DeltaSeconds) {}

	/** Where NS_HitBurst plays on a hit. */
	virtual FTransform GetHitBurstWorldTransform() const { return GetHoleWorldTransform(); }

	// ---- Helpers ----

	/** A Niagara system if its package exists, else null without a warning. */
	static UNiagaraSystem* LoadSystemIfPresent(const TSoftObjectPtr<UNiagaraSystem>& System);

	/** "/Game/Art/FirstPlayable/FX/<Name>.<Name>". */
	static FSoftObjectPath KitFxPath(const TCHAR* Name);

	/**
	 *  Starts or stops a looping effect kept in Slot, attached to Parent at Socket (or at Fallback relative to Parent when
	 *  the socket is missing), offset by Offset in the socket frame. Game worlds only; a missing system does nothing.
	 */
	UNiagaraComponent* SetEffect(TObjectPtr<UNiagaraComponent>& Slot, const TSoftObjectPtr<UNiagaraSystem>& System,
		UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset, bool bActive);

	/** Attaches Child to Parent's Socket with Offset, or to Parent at Offset * Fallback when the socket is missing. */
	static void AttachToSocketOr(USceneComponent* Child, UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset = FTransform::Identity);

	/** World transform of Parent's Socket, or Fallback relative to Parent. */
	static FTransform GetSocketOr(const UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback);

	/** Shows Mesh on Component (hidden when Mesh is null or bShow is false). */
	static void ShowMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh, bool bShow = true);

	/** A static mesh part with no collision that never affects navigation. */
	UStaticMeshComponent* MakeVisualPart(const TCHAR* Name, USceneComponent* Parent);

	/** True in PIE and game, false in the editor's level viewport (no effects spawned there). */
	bool IsGameWorldActor() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage Zone")
	TObjectPtr<USceneComponent> Root;

	/** Which zone this actor shows. Set it on every placed actor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Zone")
	EShipDamageZone Zone = EShipDamageZone::CabinPort;

	/** Editor placement helper: the actor whose mesh carries MountSocket (e.g. FD_NoseBulkhead). */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Mount")
	TObjectPtr<AActor> MountActor;

	UPROPERTY(EditAnywhere, Category = "Damage Zone|Mount")
	FName MountSocket;

	/** One-shot burst on every hit (Should in the brief; skipped while it does not exist). */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> HitBurstSystem;

private:

	/** What is shown now. */
	FShipZoneNetState Applied;
	bool bApplied = false;
	bool bSeenHitSerial = false;
	uint8 SeenHitSerial = 0;
};
