// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CargoCrate.generated.h"

class UStaticMeshComponent;
class UGrabbableComponent;
class UPhysicalMaterial;

/**
 *  A physics cargo crate that players grab, drag, carry and throw.
 *
 *  Server simulates; clients see it through replicated physics movement (Default physics replication mode).
 *  Mass, damping and physical material are set per crate Blueprint (BP_Crate_Small etc.) through the Crate|Physics
 *  properties below. Collision is the mesh's simple (UCX box) collision only.
 *
 *  Interface for the cargo/manifest code (gameplay-coder): ResetToTransform() and IsHeld(). Cargo data lives in
 *  their own component added to the Blueprint; this class does not know about it.
 */
UCLASS()
class TOTHEMOON_API ACargoCrate : public AActor
{
	GENERATED_BODY()

public:
	ACargoCrate();

	/** Server: release every holder, zero velocity and teleport to Transform (mission reset). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate")
	void ResetToTransform(const FTransform& Transform);

	/** True if any player holds this crate. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category="Crate")
	bool IsHeld() const;

	UStaticMeshComponent* GetCrateMesh() const { return CrateMesh; }
	UGrabbableComponent* GetGrabbable() const { return Grabbable; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

	/** Client: skips the server's physics target while the local player predicts holding this crate (see UGrabberComponent). */
	virtual void PostNetReceivePhysicState() override;

protected:
	virtual void BeginPlay() override;

	/** Physics root: the crate mesh. Use the UCX box collision, never complex-as-simple. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crate", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UStaticMeshComponent> CrateMesh;

	/** Grab points and holders. The heavy crate sets two grab points (its handles). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crate", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UGrabbableComponent> Grabbable;

	/** Crate mass (kg). Over one player's lift capacity (60 kg) it can only be dragged alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Physics", meta=(ClampMin="1", UIMax="300"))
	float MassKg = 35.f;

	/** Linear damping (air drag). Higher = floatier swings that settle sooner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Physics", meta=(ClampMin="0"))
	float LinearDamping = 0.1f;

	/** Angular damping. Higher = tumbles less, stacks settle sooner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Physics", meta=(ClampMin="0"))
	float AngularDamping = 0.5f;

	/** Friction and bounce. Empty = the mesh's default material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Physics")
	TObjectPtr<UPhysicalMaterial> PhysicalMaterial;

	/** Stability: max speed an interpenetrating crate is pushed apart at (cm/s), e.g. two crates placed overlapping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety", meta=(ClampMin="0"))
	float MaxDepenetrationSpeedCmS = 250.f;

	/** Stability: crate speed is clamped (and logged) above this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety", meta=(ClampMin="100"))
	float MaxLinearSpeedCmS = 2500.f;

	/** Stability: max spin (degrees/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety", meta=(ClampMin="30"))
	float MaxAngularSpeedDegS = 720.f;

private:
	void ApplyPhysicsSettings();

	/** Where the crate started; it returns here if it falls out of the world. */
	FTransform SpawnTransform;
};
