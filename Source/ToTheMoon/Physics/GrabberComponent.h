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
 *  - Tether (two people lifting) and Drag (too heavy to lift): the grab point keeps a set distance from the holder in
 *    whatever direction it already is, so you can drag it behind you or carry one end of a stretcher. A drag pulls low
 *    and with a capped force, so a snagged crate slips out of your hands rather than flipping onto its end.
 *
 *  Stability: the hold target is speed limited (server move bursts), a held crate's speed relative to its holder is
 *  capped (pinned crates popping free), and co-lifts / drags get a soft upright drive.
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

	/** Camera hold with a hold clearance (UGrabbableComponent::SetHoldClearanceCm): never pulled closer to the eyes than
	 *  this (cm), whatever is in front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Hold", meta=(ClampMin="10"))
	float MinClearHoldCm = 35.f;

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

	/** Camera hold of a soft carry (the body's HoldAngularStiffnessScale under 1, the tuba case): its angular damping ratio
	 *  never goes below this, whatever its HoldAngularDampingScale. It hangs from its grip, and the hold's damping only
	 *  acts on the body's own inertia (a third of its swing's about the grip), so it needs a high ratio to come to rest:
	 *  at 0.3 the tuba still swung 17-25 degrees two seconds after the holder stopped (headless carry test); at 1.0 it
	 *  rests under 12 degrees and still wobbles 20-25 degrees on the move. Other bodies keep their own ratio. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0.05", ClampMax="3"))
	float SoftCarryMinAngularDampingRatio = 1.0f;

	/** Camera hold, the wobble cone: inside CarryWobbleConeDeg of upright a held body sways on its own (soft) hold spring;
	 *  past it the hold's angular spring stiffens in, reaching CarryWobbleStiffness (angular acceleration per radian, the
	 *  hold spring's units) and CarryWobbleDampingRatio at CarryWobbleLimitDeg, so a soft carry (the tuba case) wobbles
	 *  15-30 degrees and never swings over. It swung to 83-98 degrees on every start, stop and turn (14d editor round).
	 *  Never softer than the body's own hold spring. 0 stiffness = off. 15 / 30 / 1500: the tuba peaks at 25 degrees
	 *  headless through a 180 degree turn in 0.4 s (18 / 32 / 1000 gave 31 headless and 34-40 in 2P). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0", ClampMax="80"))
	float CarryWobbleConeDeg = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="1", ClampMax="90"))
	float CarryWobbleLimitDeg = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0"))
	float CarryWobbleStiffness = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0.05", ClampMax="3"))
	float CarryWobbleDampingRatio = 0.8f;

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

	/** Outside (EVA, weightless): a tap of Throw (shorter than this, s) only lets go: the hand's velocity plus
	 *  OutsideLetGoForwardCmS along the view. Held longer, then released: a throw (OutsideThrowMin/MaxSpeedCmS). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw|Outside", meta=(ClampMin="0"))
	float OutsideThrowTapSeconds = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw|Outside", meta=(ClampMin="0"))
	float OutsideLetGoForwardCmS = 30.f;

	/** Outside: held this long (s) the throw is at full speed; from the tap time to here it grows from Min to Max. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw|Outside", meta=(ClampMin="0.05"))
	float OutsideThrowFullChargeSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw|Outside", meta=(ClampMin="0"))
	float OutsideThrowMinSpeedCmS = 150.f;

	/** Zero-g: a gentler top speed than inside (ThrowSpeedCmS), for things of ThrowReferenceMassKg or lighter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw|Outside", meta=(ClampMin="0"))
	float OutsideThrowMaxSpeedCmS = 400.f;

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

	/** Solo drag: same upright drive, softer, so a dragged crate rocks over bumps but settles flat instead of ending up
	 *  on its end. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0"))
	float DragUprightStiffness = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0.05", ClampMax="3"))
	float DragUprightDampingRatio = 0.7f;

	/** Drag: the pull is capped at floor friction (the crate's physical material, mu x g) plus this much, in g (mass
	 *  independent). Pulled low, the total stays under what flips the crate onto its end when it snags, so a snagged crate
	 *  slips out of your hands instead. Higher = drags over sills and bumps more readily, tips more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0", ClampMax="5"))
	float DragMaxPullG = 0.8f;

	/** Drag: how hard the crate closes the gap to the tether point, as speed per cm of gap (1/s). Higher = tighter tow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0"))
	float DragPositionGain = 4.f;

	/** Drag: how quickly the crate matches the speed it should have (s). Lower = stiffer, higher = more lag and sway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0.02"))
	float DragResponseSeconds = 0.15f;

	/** Drag: top speed of the dragged end (cm/s), so a gap is closed calmly rather than yanked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="50"))
	float DragMaxSpeedCmS = 400.f;

	/** Drag: the crate slips out of your hands when its pull point lags the tether point by more than this (cm) for
	 *  DragSlipGraceSeconds. A free drag stays within a few cm, so this only fires on a real snag. At drag speed (198)
	 *  60 cm + 0.2 s = a slip about 0.5 s after the crate stalls. Higher = more forgiving. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="20"))
	float DragSlipDistanceCm = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0"))
	float DragSlipGraceSeconds = 0.2f;

	/** Solo drag: the crate is pulled at its grab point lowered to this fraction of its centre-of-mass height (pivot at
	 *  the bottom). Low pulls slide the crate; high pulls tip it. 1 = pull at the centre of mass height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="0", ClampMax="1"))
	float DragPullHeightRatio = 0.5f;

	/** The hold target moves at most this fast (cm/s). Smooths the jumps the server sees when a client's moves arrive in
	 *  bursts (lag, packet loss), which would otherwise kick the crate through the hold spring's damping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="100"))
	float HoldTargetMaxSpeedCmS = 2500.f;

	/** A held crate moves at most this fast relative to its holder (cm/s). Stops the hold spring slinging a crate that
	 *  was pinned (door frame) and then pops free. Lower = calmer, laggier swings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Feel", meta=(ClampMin="100"))
	float HeldMaxRelativeSpeedCmS = 1000.f;

	/** When the server takes a crate out of your hands (mission reset, slip, holder left), you keep passing through it
	 *  for at least this long (s, then until you no longer overlap it). Covers the time the client still sees the crate
	 *  where it was. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Network", meta=(ClampMin="0"))
	float ServerReleaseIgnoreSeconds = 0.5f;

	// ---- Input entry points (owning client or listen-server host) ----

	/** Grab what the camera looks at, or drop what is held. */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void RequestGrabOrDrop();

	/** Throw what is held (drops it if it is too heavy to throw). Outside (EVA) this is a tap: a gentle let-go. */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void RequestThrow();

	/** The Throw key's press (owning client). Inside: throws at once (RequestThrow). Outside, holding something: starts the
	 *  charge; EndThrowCharge on the key's release lets go (a tap) or throws (held, OutsideThrow*). */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void BeginThrowCharge();

	/** The Throw key's release (owning client): ends a charge BeginThrowCharge started. Nothing otherwise. */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void EndThrowCharge();

	/** A charge is running (the Throw key is held outside). Owning client. */
	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsChargingThrow() const { return bChargingThrow; }

	// ---- Queries ----

	/** Held grabbable as this machine sees it (prediction included on the owning client). */
	UFUNCTION(BlueprintPure, Category="Grab")
	UGrabbableComponent* GetHeldGrabbable() const;

	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsHolding() const { return GetHeldGrabbable() != nullptr; }

#if !UE_BUILD_SHIPPING
	/** Headless tests (Physics/CarryTest.cpp), server: the grab request a client would send, at HitLocation. True if held. */
	bool DebugServerGrab(UGrabbableComponent* Target, const FVector& HitLocation)
	{
		ServerGrab_Implementation(Target, HitLocation, 1);
		return IsHolding();
	}

	/** Headless tests, server: the Drop / Throw request a client would send. */
	void DebugServerDrop() { ServerDrop_Implementation(1); }
	void DebugServerThrow() { ServerThrow_Implementation(1); }
#endif

	/** Jumping is blocked while holding something heavier than this player's own lift capacity. */
	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsJumpBlocked() const { return GetEffectiveState().bBlockJump; }

	/** World time this machine last saw us holding something (now while holding, -1000 if never). The movement
	 *  component's server trust window near physics bodies reads it. */
	double GetLastHoldTime() const { return LastHoldTime; }

	// ---- Server ----

	/** Server: let go of whatever is held. */
	void ForceRelease(EGrabReleaseReason Reason);

	/** Server: put Target into this player's hands as if they had grabbed it (a dispenser handing over what it made).
	 *  Single holder, lifted, normal camera hold; the owning client sets up its predicted hold from the replicated
	 *  NetState exactly as after a normal grab (no request id, nothing predicted). Refused (false) when the hands are
	 *  full, Target is held or secured, too heavy to lift alone, not simulating, or farther than GiveToHandsReachCm. */
	bool ServerGiveToHands(UGrabbableComponent* Target);

	/** ServerGiveToHands: how far from the eyes (cm, to the nearest point of the prop's bounds) a prop can be handed over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Reach", meta=(ClampMin="50"))
	float GiveToHandsReachCm = 300.f;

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

	/** Throw after a charge: ChargeCentis = how long Throw was held (1/100 s, up to 2.55 s). */
	UFUNCTION(Server, Reliable)
	void ServerThrowCharged(uint8 RequestId, uint8 ChargeCentis);

private:
	/** Camera: lifted alone. Tether: co-lift (two or more holders). Drag: too heavy to lift (pulled low, force capped). */
	enum class EHoldMode : uint8 { None, Camera, Tether, Drag };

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

	/** Roll / pitch drive that keeps the crate upright, yaw free (the lead holder applies it). Co-lift and drag. */
	void ApplyUprightDrive(UGrabbableComponent* Grabbable, float Stiffness, float DampingRatio);

	/** Camera hold, the wobble cone (CarryWobbleConeDeg): the handle's angular spring stiffens in past the cone. Runs
	 *  wherever the handle runs (server, and the owning client's predicted solo hold). */
	void ApplyCarryWobbleLimit(UGrabbableComponent* Grabbable);

	/** Drag (no physics handle): horizontal force at the held point that tows the crate behind the holder at their speed,
	 *  with floor friction fed forward and the total capped (DragMaxPullG). Server, and the owning client's solo hold. */
	void ApplyDragForce(UGrabbableComponent* Grabbable, const FVector& DesiredPoint, const FVector& HeldPoint);

	/** Friction coefficient of the body's physical material (0.7 if none). */
	static float GetDragFrictionCoefficient(const UPrimitiveComponent* Body);

	/** Held crate may not move faster than HeldMaxRelativeSpeedCmS relative to the holder (whoever runs the handle). */
	void LimitHeldRelativeSpeed(UGrabbableComponent* Grabbable);

	/** Where the handle pulls the crate, in its body's local space (the grab point, lowered for a drag). */
	FVector ComputeHandleLocalPoint(const UGrabbableComponent* Grabbable, int32 GrabPointIndex, EHoldMode Mode) const;

	/** World position of the point the handle holds. */
	FVector GetHandlePointWorld(const UGrabbableComponent* Grabbable) const;

	/** Owning client: tell the grabbable whether we run a predicted hold on it (it then skips replicated targets). */
	void SetLocalHoldPrediction(UGrabbableComponent* Grabbable);

	/** Owning client: start predicting a request. */
	void BeginPrediction(const FGrabberNetState& Predicted);

	/** Server: drop or throw. */
	void ReleaseInternal(EGrabReleaseReason Reason, const FVector& ThrowVelocity);

	/** Server: the Throw key let go of what is held. ChargeSeconds < 0: a plain press (outside: a tap). */
	void ServerReleaseThrow(float ChargeSeconds);

	/** The holder is outside (EVA, weightless): Throw is let-go or charged throw there. */
	bool IsHolderOutside() const;

	/** Stage 11: the holder hangs on to a grab handle (AGrabHandle): no grabbing, no throwing (letting go is fine). */
	bool IsHolderAnchored() const;

	/** Where the grab point should be this frame (and the crate's yaw, camera mode only). */
	FTransform ComputeHoldTarget(const UGrabbableComponent* Grabbable, int32 GrabPointIndex, EHoldMode Mode) const;

	/** Pull a camera-hold target back along the view so it stays the prop's hold clearance short of fixed geometry. */
	FVector ClampHoldTargetToClearance(const UGrabbableComponent* Grabbable, const FVector& Target) const;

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
	/** The handle drives the grabbable's aim frame to the view (UGrabbableComponent::IsAimAlongView, camera hold). */
	bool bHandleAims = false;
	/** Camera hold: the held body's own angular spring (stiffness, damping ratio) and the share of the wobble cone's
	 *  stiffening last given to the handle (ApplyCarryWobbleLimit). */
	float HandleBaseAngularStiffness = 0.f;
	float HandleBaseAngularDampingRatio = 0.f;
	float HandleWobbleShare = 0.f;
	/** Point the handle holds, in the body's local space. */
	FVector HandleLocalPoint = FVector::ZeroVector;
	/** Last target given to the handle (speed-limited, see HoldTargetMaxSpeedCmS). */
	FVector LastHandleTarget = FVector::ZeroVector;
	bool bHasLastHandleTarget = false;

	/** See GetLastHoldTime. */
	double LastHoldTime = -1000.0;

	/** Server: the next release was not asked for by the player (reset, slip, left): un-ignore the crate late. */
	bool bServerInitiatedRelease = false;

	/** Owning client: the Throw key is held outside (see BeginThrowCharge), since this world time. */
	bool bChargingThrow = false;
	double ThrowChargeStartTime = 0.0;

	/** Seconds the grab point has been past AutoDropDistanceCm (server). */
	float OverDistanceSeconds = 0.f;

	/** Crate ignored by this character's movement sweeps; un-ignored once it no longer overlaps the capsule. */
	TWeakObjectPtr<AActor> IgnoredActor;
	struct FPendingUnignore
	{
		TWeakObjectPtr<AActor> Actor;
		/** Keep ignoring at least until this time, even when no longer overlapping (server-initiated releases). */
		double MinTime = 0.0;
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
