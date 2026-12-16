// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CargoCrate.generated.h"

class UStaticMeshComponent;
class UGrabbableComponent;
class UPhysicalMaterial;
class ACargoCrate;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCargoSecuredChanged, ACargoCrate*, Crate, bool, bSecured);

/** Replicated "secured" lock: the flag plus the exact transform it is locked at (FRepMovement rounds rotation to about
 *  1.4 degrees, which a player brushing the crate would feel as tiny corrections). */
USTRUCT()
struct FCargoSecuredState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bSecured = false;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	FQuat Rotation = FQuat::Identity;
};

/**
 *  A physics cargo crate that players grab, drag, carry and throw. Also the generic physics prop: the fuel nozzle is a
 *  Blueprint of this class, the hold cart a Blueprint of AHoldCart (a subclass with cart feel).
 *
 *  Server simulates; clients see it through replicated physics movement (Default physics replication mode).
 *  Mass, damping and physical material are set per crate Blueprint (BP_Crate_Small etc.) through the Crate|Physics
 *  properties below. Collision is the mesh's simple (UCX box) collision only.
 *
 *  Secured (strapped, clamped, plugged in): the body stops simulating and is held at its transform on every machine
 *  (kinematic: it still blocks players and crates). Ship shake, draft, kicks and player shoves do not move it, and it
 *  cannot be grabbed. Releasing it resumes simulation where it is, at rest.
 *
 *  Interface for the cargo/manifest code (gameplay-coder): ResetToTransform() and IsHeld(). Pre-flight (via
 *  Preflight/ShipMotionBridge): SetSecured(), IsSecured(), Kick(). Cargo data lives in their own component added to
 *  the Blueprint; this class does not know about it.
 */
UCLASS()
class TOTHEMOON_API ACargoCrate : public AActor
{
	GENERATED_BODY()

public:
	ACargoCrate();

	/** Server: release every holder, zero velocity and teleport to Transform (mission reset). Also releases the secured lock. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate")
	void ResetToTransform(const FTransform& Transform);

	/** True if any player holds this crate. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category="Crate")
	bool IsHeld() const;

	/** Server: lock in place where it stands (true) or release it there, at rest (false). Locking takes it out of any
	 *  holder's hands first. Ignores shake, draft, kicks and shoves while locked; grabs are refused. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate")
	void SetSecured(bool bInSecured);

	/** True while secured. Valid on server and clients (replicated). */
	UFUNCTION(BlueprintPure, Category="Crate")
	bool IsSecured() const { return SecuredState.bSecured; }

	/** Server: velocity change (cm/s, mass independent), e.g. the nozzle popping out of its port. Ignored while secured;
	 *  clamped to MaxKickSpeedCmS. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate")
	void Kick(const FVector& DeltaVelocityCmS);

	/** Fires on server and clients when the secured lock changes. */
	UPROPERTY(BlueprintAssignable, Category="Crate")
	FOnCargoSecuredChanged OnSecuredChanged;

	UStaticMeshComponent* GetCrateMesh() const { return CrateMesh; }
	UGrabbableComponent* GetGrabbable() const { return Grabbable; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

	/** Client: skips the server's physics target while the local player predicts holding this crate (see UGrabberComponent). */
	virtual void PostNetReceivePhysicState() override;

	/** Client: notes when the server last sent a movement update (rest check). */
	virtual void OnRep_ReplicatedMovement() override;

	/** Client: a secured crate snaps to the exact secured transform instead of the rounded replicated one. */
	virtual void PostNetReceiveLocationAndRotation() override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	/** Mass, damping, material and safety limits onto the body (construction and BeginPlay). Subclasses add their feel. */
	virtual void ApplyPhysicsSettings();

	UPROPERTY(ReplicatedUsing=OnRep_SecuredState)
	FCargoSecuredState SecuredState;

	UFUNCTION()
	void OnRep_SecuredState();

	/** Every machine: make the body match SecuredState (simulation on/off, snap to the locked transform). */
	void ApplySecuredState();

	/** Server: secured from BeginPlay (the fuel nozzle starts plugged into its port). A mission reset releases it; the
	 *  port's own reset secures it again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Secured")
	bool bStartSecured = false;

	/** What a player is told when they try to grab it while secured ("Strapped down", "Clamped", "Plugged in"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Secured")
	FString SecuredGrabRefusal = TEXT("Strapped down");

	/** Stability: Kick() is clamped (and logged) to this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety", meta=(ClampMin="0"))
	float MaxKickSpeedCmS = 800.f;

	/** Bumped by every ResetToTransform. Clients then snap the crate to the replicated transform instead of letting
	 *  physics replication slide it across the dock (through the players standing in the way). */
	UPROPERTY(ReplicatedUsing=OnRep_ResetCount)
	uint8 ResetCount = 0;

	UFUNCTION()
	void OnRep_ResetCount();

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

	/** Client: when the server's crate is at rest and this client's copy is further than this from it (cm), the copy
	 *  is sent back to the server's spot. A resting server crate sends no updates, so without this a copy nudged only on
	 *  this client (by a locally predicted held crate) kept its own resting spot until the next reset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Network", meta=(ClampMin="1"))
	float RestMismatchToleranceCm = 5.f;

	/** Client: same check for rotation (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Network", meta=(ClampMin="1"))
	float RestMismatchToleranceDeg = 5.f;

	/** Client: the copy first glides back (physics replication target); if it is still off after this long (s), for
	 *  example wedged on another crate, it is snapped there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Network", meta=(ClampMin="0.1"))
	float RestMismatchSnapSeconds = 0.5f;

	/** Client: gaps up to this (cm, and twice the angle tolerance) snap straight away. Physics replication treats small
	 *  errors as close enough and never glides them closed, and a snap that small is hard to see. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Network", meta=(ClampMin="0"))
	float RestMismatchSnapBelowCm = 15.f;

private:
	/** Client tick: converge a copy that disagrees with a resting server crate (see RestMismatchToleranceCm). */
	void UpdateClientRestCheck();

	/** Client: last time a replicated physics state arrived, and when the current rest mismatch was first seen (-1 = none). */
	double LastRepMovementTime = -1000.0;
	double RestMismatchStartTime = -1.0;

	/** Where the crate started; it returns here if it falls out of the world. */
	FTransform SpawnTransform;
};
