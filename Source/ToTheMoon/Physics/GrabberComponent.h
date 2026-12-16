// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GrabberComponent.generated.h"

class UGrabbableComponent;
class UPhysicsHandleComponent;
class ACharacter;

UENUM()
enum class EGrabReleaseReason : uint8
{
	Dropped,
	Thrown,
	Slipped,		// held point got stuck too far from the hold point
	CrateReset,		// mission reset or crate removed
	HolderLeft		// unpossessed, destroyed or disconnected
};

/** What the server says this grabber holds, plus the carry effects every machine must apply identically. */
USTRUCT()
struct FGrabberNetState
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UGrabbableComponent> Grabbable = nullptr;

	UPROPERTY()
	int8 GrabPointIndex = INDEX_NONE;

	/** Holders on the crate including this one (client hold prediction runs only when this is 1). */
	UPROPERTY()
	uint8 NumHolders = 0;

	UPROPERTY()
	bool bLifted = false;

	UPROPERTY()
	bool bBlockJump = false;

	/** Multiplier on the character's base MaxWalkSpeed. */
	UPROPERTY()
	float SpeedMultiplier = 1.f;

	/** Last client request the server processed (accepted or refused); ends the client's prediction. */
	UPROPERTY()
	uint8 AckRequestId = 0;
};

/**
 *  Grab, carry, drop and throw physics objects (UGrabbableComponent). Lives on AToTheMoonCharacter.
 *
 *  Server authoritative: the owning client traces and sends Server RPCs; the server validates, owns the physics
 *  handle that moves the crate, and replicates FGrabberNetState. The crate replicates through normal replicated
 *  physics movement. The owning client predicts the new state at the moment of the request. Walk speed and the jump
 *  block reach CharacterMovement through UToTheMoonCharacterMovementComponent's saved moves (prediction-safe, see that
 *  class); collision between the held crate and its holder (movement sweeps and physics) is ignored on every machine.
 *  While predicting a hold, the owning client also skips replicated physics targets for that crate (see ACargoCrate).
 *  With bPredictHoldOnOwningClient the owning client also runs its own soft physics handle on a crate it holds alone,
 *  so the held crate tracks the local camera instead of trailing by the ping.
 *
 *  Hold modes:
 *  - Camera hold (lifted, single holder): the grab point is sprung to a point in front of the camera; yaw follows the view.
 *  - Tether (dragging, or two people lifting): the grab point keeps a set distance from the holder in whatever
 *    direction it already is, so you can drag it behind you or carry one end of a stretcher.
 */
UCLASS(ClassGroup=(Physics), meta=(BlueprintSpawnableComponent))
class TOTHEMOON_API UGrabberComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGrabberComponent();

	// ---- Tuning (edit on BP_FirstPersonCharacter > Grabber) ----

	/** How much mass (kg) this player can lift. Holders on one crate add up; under the crate's mass they can only drag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Carry", meta=(ClampMin="1"))
	float LiftCapacityKg = 60.f;

	/** Grab reach from the camera (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Reach", meta=(ClampMin="50"))
	float ReachCm = 200.f;

	/** Extra distance the server allows over ReachCm when validating a client's grab (lag, eye-height difference). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Reach", meta=(ClampMin="0"))
	float ServerReachToleranceCm = 60.f;

	/** Camera hold: distance of the hold point in front of the eyes (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold", meta=(ClampMin="50"))
	float HoldDistanceCm = 120.f;

	/** Camera hold: how far below eye level the hold point sits (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold")
	float HoldBelowEyeCm = 25.f;

	/** Camera hold: view pitch is clamped to this range so the crate is never shoved into your feet or over your head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold")
	float HoldPitchMinDeg = -40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold")
	float HoldPitchMaxDeg = 45.f;

	/** Camera hold: minimum horizontal distance from the holder's centre to the hold point (keeps the crate out of your capsule). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold", meta=(ClampMin="0"))
	float MinHorizontalHoldCm = 80.f;

	/** Tether: distance from the holder's centre to their grab point when dragging or co-lifting (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold", meta=(ClampMin="50"))
	float TetherDistanceCm = 100.f;

	/** Tether while lifted (co-lift): height of the grab point above the holder's feet (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold")
	float TetherCarryHeightCm = 90.f;

	/** Hold spring stiffness (acceleration per cm of error, mass independent). Lower = floppier, laggier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="1"))
	float HoldLinearStiffness = 400.f;

	/** Hold spring damping as a ratio of critical. Under 1 = bouncy swing ("wobble"), 1 = no overshoot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0.05", ClampMax="3"))
	float HoldLinearDampingRatio = 0.6f;

	/** Camera hold: how firmly the crate is kept upright and turned with the view. Lower = it swings and tilts more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0"))
	float HoldAngularStiffness = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0.05", ClampMax="3"))
	float HoldAngularDampingRatio = 0.5f;

	/** The crate drops ("it slipped") when its grab point stays farther than this from the hold point (cm). Higher = more forgiving. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="20"))
	float AutoDropDistanceCm = 150.f;

	/** How long the grab point may stay past AutoDropDistanceCm before it drops (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0"))
	float AutoDropGraceSeconds = 0.3f;

	/** Walk speed lost when carrying a load equal to the holders' total capacity (0.45 = 45 % slower at full load). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Carry", meta=(ClampMin="0", ClampMax="0.95"))
	float CarrySlowdownAtCapacity = 0.45f;

	/** Floor for the lifted-carry speed multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Carry", meta=(ClampMin="0.05", ClampMax="1"))
	float MinLiftedSpeedMultiplier = 0.5f;

	/** Walk speed multiplier while dragging something too heavy to lift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Carry", meta=(ClampMin="0.05", ClampMax="1"))
	float DragSpeedMultiplier = 0.33f;

	/** Throw launch speed (cm/s) for a crate of ThrowReferenceMassKg or lighter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw", meta=(ClampMin="0"))
	float ThrowSpeedCmS = 900.f;

	/** Heavier crates fly slower: speed = ThrowSpeedCmS * sqrt(ThrowReferenceMassKg / mass). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw", meta=(ClampMin="0.1"))
	float ThrowReferenceMassKg = 10.f;

	/** Crates heavier than this cannot be thrown (Throw just drops them). Co-lifted and dragged crates never throw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw", meta=(ClampMin="0"))
	float MaxThrowMassKg = 60.f;

	/** Extra upward angle added to the aim for a lob (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw")
	float ThrowUpAngleDeg = 10.f;

	/** Safety clamp on the crate's speed right after a throw (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw", meta=(ClampMin="0"))
	float MaxReleaseSpeedCmS = 1500.f;

	/** Owning client runs its own hold spring on a crate it holds alone (less trail with ping). Turn off if it fights the replication. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Network")
	bool bPredictHoldOnOwningClient = true;

	/** Owning client drops its predicted carry effects if the server has not answered in this time (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Network", meta=(ClampMin="0.2"))
	float PredictionTimeoutSeconds = 1.5f;

	/** Owning client's predicted hold: while its crate is within this distance of the server's, replicated physics
	 *  targets are ignored on that client (no tug of war with the local spring). Further apart = accept the server's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Network", meta=(ClampMin="10"))
	float PredictedHoldMaxErrorCm = 150.f;

	/** Server: after a carry change it initiated (second holder, slip, reset), a client's moves may still use the old
	 *  speed / jump rule for this long without a correction. Also bounds trust in a client request still in flight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Network", meta=(ClampMin="0.1"))
	float ServerCarryGraceSeconds = 1.0f;

	/** Minimum time between two grab requests from this player (anti-spam). The client waits this long; the server
	 *  refuses requests that arrive closer than half of it (half leaves room for network jitter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Network", meta=(ClampMin="0"))
	float GrabRequestCooldownSeconds = 0.2f;

	/** Two-person lift: how hard the crate is kept upright (roll / pitch only, yaw stays free), as angular acceleration
	 *  per radian of tilt. 0 = off (the crate can roll over between its handles). Lower = more sway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0"))
	float CoLiftUprightStiffness = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0.05", ClampMax="3"))
	float CoLiftUprightDampingRatio = 0.7f;

	// ---- Input entry points (owning client or listen-server host) ----

	/** Grab what the camera looks at, or drop what is held. */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void RequestGrabOrDrop();

	/** Throw what is held (drops it if it is too heavy to throw). */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void RequestThrow();

	// ---- Queries ----

	/** Held grabbable as this machine sees it (prediction included on the owning client). */
	UFUNCTION(BlueprintPure, Category="Grab")
	UGrabbableComponent* GetHeldGrabbable() const;

	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsHolding() const { return GetHeldGrabbable() != nullptr; }

	/** Jumping is blocked while holding something heavier than this player's own lift capacity. */
	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsJumpBlocked() const { return GetEffectiveState().bBlockJump; }

	// ---- Server ----

	/** Server: let go of whatever is held. */
	void ForceRelease(EGrabReleaseReason Reason);

	/** Server: called by the grabbable when its holders change (lift state, carry speed, hold mode). */
	void OnGrabbableHoldersChanged();

	// ---- Character movement (UToTheMoonCharacterMovementComponent) ----

	/** Carry effects this machine should simulate a new local move with (prediction included), plus the latest request id. */
	void GetLocalCarryState(float& OutSpeedMultiplier, bool& bOutBlockJump, uint8& OutRequestId) const;

	/** Server: the speed (quantized, 255 = 1.0) and jump rule to simulate a remote client's move with. The client's
	 *  values are kept when they are allowed (slower / no jump always; faster only within ServerCarryGraceSeconds of
	 *  a server-side change or while a client request is still in flight), otherwise clamped to the server's. */
	void ServerResolveClientCarry(uint8 ClientSpeedQ, bool bClientBlockJump, uint8 ClientRequestId, uint8& OutSpeedQ, bool& bOutBlockJump);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(ReplicatedUsing=OnRep_NetState)
	FGrabberNetState NetState;

	UFUNCTION()
	void OnRep_NetState();

	UFUNCTION()
	void OnIgnoredCrateEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason);

	UFUNCTION(Server, Reliable)
	void ServerGrab(UGrabbableComponent* Target, FVector_NetQuantize HitLocation, uint8 RequestId);

	UFUNCTION(Server, Reliable)
	void ServerDrop(uint8 RequestId);

	UFUNCTION(Server, Reliable)
	void ServerThrow(uint8 RequestId);

private:
	enum class EHoldMode : uint8 { None, Camera, Tether };

	ACharacter* GetCharacter() const;
	bool IsOwnerLocallyControlled() const;
	bool HasOwnerAuthority() const;

	/** NetState, or the owning client's predicted state while a request is in flight. */
	const FGrabberNetState& GetEffectiveState() const;

	/** Carry effects for holding Grabbable with the given holder count and total capacity. */
	void ComputeCarry(const UGrabbableComponent* Grabbable, int32 NumHolders, float TotalCapacityKg, FGrabberNetState& InOut) const;

	/** Server: refresh NetState's carry fields from the grabbable and apply them. */
	void RefreshServerCarryState();

	/** Holder/crate collision ignore (movement sweeps and physics), from the effective state. Runs on every machine.
	 *  Speed and jump block are read by the movement component per move (GetLocalCarryState), not applied here. */
	void ApplyCarryEffects();

	/** Ignore (or stop ignoring) physical collision between the held crate's body and this character's capsule. */
	void SetCrateCapsuleCollisionIgnored(AActor* CrateActor, bool bIgnore);

	/** Server: record a request id from the owning client (ends "request in flight" trust). */
	void NoteServerRequestReceived(uint8 RequestId);

	/** Server, two-person lift: roll / pitch drive that keeps the crate upright (the lead holder applies it). */
	void ApplyCoLiftUpright(UGrabbableComponent* Grabbable, float DeltaTime);

	/** Owning client: tell the grabbable whether we run a predicted hold on it (it then skips replicated targets). */
	void SetLocalHoldPrediction(UGrabbableComponent* Grabbable);

	/** Owning client: start predicting a request. */
	void BeginPrediction(const FGrabberNetState& Predicted);

	/** Server: drop or throw. */
	void ReleaseInternal(EGrabReleaseReason Reason, const FVector& ThrowVelocity);

	/** Where the grab point should be this frame (and the crate's yaw, camera mode only). */
	FTransform ComputeHoldTarget(const UGrabbableComponent* Grabbable, int32 GrabPointIndex, EHoldMode Mode) const;

	EHoldMode GetDesiredHoldMode(const FGrabberNetState& State) const;

	/** Grab or re-grab with the physics handle so its mode matches; release when Grabbable is null. */
	void SyncHandle(UGrabbableComponent* Grabbable, int32 GrabPointIndex, EHoldMode Mode);

	void UpdateHandleTarget(float DeltaTime);

	void UpdatePendingUnignore();

	UPhysicsHandleComponent* EnsureHandle();

	FVector GetViewLocation() const;
	FRotator GetViewRotation() const;

	UPROPERTY(Transient)
	TObjectPtr<UPhysicsHandleComponent> Handle;

	/** Predicted state on the owning client (only while bHasPrediction). */
	FGrabberNetState PredictedState;
	bool bHasPrediction = false;
	double PredictionDeadline = 0.0;
	uint8 NextRequestId = 0;

	/** What the handle currently holds and how. */
	TWeakObjectPtr<UGrabbableComponent> HandleGrabbable;
	int32 HandleGrabPointIndex = INDEX_NONE;
	EHoldMode HandleMode = EHoldMode::None;
	float HandleYawOffsetDeg = 0.f;

	/** Seconds the grab point has been past AutoDropDistanceCm (server). */
	float OverDistanceSeconds = 0.f;

	/** Crate ignored by this character's movement sweeps; un-ignored once it no longer overlaps the capsule. */
	TWeakObjectPtr<AActor> IgnoredActor;
	struct FPendingUnignore
	{
		TWeakObjectPtr<AActor> Actor;
		double Deadline = 0.0;
	};
	TArray<FPendingUnignore> PendingUnignore;

	/** Crate bodies whose physical collision with our capsule is currently ignored (each added exactly once). */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> PhysicsIgnoredBodies;

	/** Grabbable we told to skip replicated physics targets (owning client's predicted hold). */
	TWeakObjectPtr<UGrabbableComponent> LocalPredictedGrabbable;

	/** Server: carry states that were current recently; a client's moves may still use them until they expire. */
	struct FRecentCarry
	{
		float SpeedMultiplier = 1.f;
		bool bBlockJump = false;
		double ExpireTime = 0.0;
	};
	TArray<FRecentCarry> RecentCarry;

	/** Server: last request id received from the owning client, and when a newer (in-flight) id was first seen in a move. */
	uint8 LastReceivedRequestId = 0;
	double InFlightTrustStart = -1.0;

	/** Server: time of the last grab request we evaluated (rate limit). */
	double LastGrabRequestTime = -1000.0;

	/** Owning client / host: time of the last grab request we sent (client side of the rate limit). */
	double LastLocalGrabRequestTime = -1000.0;
};
