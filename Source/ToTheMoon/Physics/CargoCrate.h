// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CargoCrate.generated.h"

class UStaticMeshComponent;
class UGrabbableComponent;
class APawn;
class UPhysicalMaterial;
class ACargoCrate;
class USoundBase;
enum class EGrabReleaseReason : uint8;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCargoSecuredChanged, ACargoCrate*, Crate, bool, bSecured);

/** Server: a hard knock on a crate (Docs/ArrivalUnload_Plan.md section 4). ImpactSpeedCmS is the counted speed (after any
 *  ship-motion scale), always at or above the crate's threshold. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCrateHardImpact, ACargoCrate* /*Crate*/, float /*ImpactSpeedCmS*/);

/** Server: a player grabbed a secured prop whose grab releases the lock (Docs/RefuelPayout_Plan.md section 2: the
 *  holstered or seated depot nozzle). The lock is already off and the player holds it. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCrateGrabbedFromSecured, ACargoCrate* /*Crate*/, APawn* /*Grabber*/);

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

/** Replicated "glide into the lock" (F5a: a patch plate pulled onto a hole by its magnets, then slipping crooked). The
 *  lock itself (FCargoSecuredState) is set at once and is the gameplay contract; every machine plays this glide from
 *  From through Via to the lock on its own clock, so the move is smooth at any ping. Serial 0 = never glided. */
USTRUCT()
struct FCargoLockGlide
{
	GENERATED_BODY()

	UPROPERTY()
	FVector FromLocation = FVector::ZeroVector;

	UPROPERTY()
	FQuat FromRotation = FQuat::Identity;

	UPROPERTY()
	FVector ViaLocation = FVector::ZeroVector;

	UPROPERTY()
	FQuat ViaRotation = FQuat::Identity;

	/** From -> Via (s), accelerating (the magnets pulling it in). 0 = starts at Via. */
	UPROPERTY()
	float PullSeconds = 0.f;

	/** Via -> the lock (s), easing out (the clunk and the slip crooked). */
	UPROPERTY()
	float SettleSeconds = 0.f;

	/** Server world time it started (a late joiner skips a glide that is long over). */
	UPROPERTY()
	double StartServerTime = 0.0;

	UPROPERTY()
	uint8 Serial = 0;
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
 *  Hard impacts (stage 4, server only): a knock whose speed along the contact normal reaches the crate's threshold
 *  (UCargoCrateType::HardImpactThresholdCmS from the crate's UCargoItemComponent, or HardImpactThresholdOverrideCmS)
 *  raises OnHardImpact, at most once per HardImpactCooldownSeconds. Not counted: while secured, for
 *  HardImpactIgnoreAfterTeleportSeconds after ResetToTransform or any server teleport, for a moment after a grab,
 *  contacts with players (the holder or anyone else), and set-downs by a holder (contacts from below while held).
 *  Knocks against a lighter crate count less (see EvaluateHardImpact); while the ship moves they count harder
 *  (AShipInteriorVolume::GetImpactSpeedScale).
 *
 *  Interface for the cargo/manifest code (gameplay-coder): ResetToTransform() and IsHeld(). Pre-flight (via
 *  Preflight/ShipMotionBridge): SetSecured(), IsSecured(), Kick(). Arrival (via Arrival/ArrivalMotionBridge):
 *  OnHardImpact. Refuel (via Refuel/RefuelBridge): SetGrabReleasesLock(), SetSecuredGrabRefusal(),
 *  OnGrabbedFromSecured, SecureAt(), TakeOutOfHands(); the hose is a UHoseTetherComponent and held aim is on
 *  UGrabbableComponent. Cargo data lives in its own component; this class only reads the crate type's dent threshold.
 *
 *  Grab releases the lock (the holstered / seated depot nozzle): while secured with GetGrabReleasesLock(), a valid grab
 *  (reach, sight, free grab point) unlocks it where it is and the player holds it in the same request; then
 *  OnGrabbedFromSecured fires on the server. Without it, the grab is refused with SecuredGrabRefusal.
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

	// ---- R3 set-down mark (the Quick-Ratchet self-latch, Docs/RewardLoop_Plan.md "R3 build spec") ----

	/** Server (false on clients): the crate was set down by hand and has not been disturbed since. True only when its last
	 *  release was a Drop (not a throw) by its last holder (a co-lift counts; any throw during that carry spoils it), the
	 *  first landing after it closed slower than SetDownMaxSpeedCmS, it has come to rest once since, and since then
	 *  nothing moved it faster than SetDownDisturbCmS / SetDownDisturbDegS (a shove, kick, throw, knock, the cart,
	 *  a docking push), no player walked into it, and it was not grabbed, strapped, locked or teleported. */
	UFUNCTION(BlueprintPure, Category="Crate|SetDown")
	bool WasSetDownByHand() const;

	/** Server: the cheap "at rest, nobody holding or pushing" test for the self-latch's rest timer (no queries): simulating,
	 *  not held, not secured or gliding, linear speed at most MaxSpeedCmS, spin at most SetDownRestDegS, and no player has
	 *  walked into it for SetDownShoveGraceSeconds. Call it every tick of the 0.75 s; any false restarts the timer. */
	UFUNCTION(BlueprintPure, Category="Crate|SetDown")
	bool IsRestingUntouched(float MaxSpeedCmS) const;

	/** Server: the crate rests on other cargo (another crate, a bag, the hold cart) rather than the floor: short traces
	 *  down from its bottom face's centre and four inset corners; any of them landing on cargo within
	 *  SetDownStackTraceCm counts. The self-latch skips such crates (a stacked crate is strapped by hand). Five line
	 *  traces: call it once, when the rest timer completes, not every tick. */
	UFUNCTION(BlueprintPure, Category="Crate|SetDown")
	bool IsRestingOnCargo() const;

	/** Server: UGrabberComponent::ReleaseInternal, before the holder leaves the list (bLastHolder: nobody else holds it). */
	void NoteHandRelease(EGrabReleaseReason Reason, bool bLastHolder);

	/** Server: a character walked into it (UToTheMoonCharacterMovementComponent's crate shove). Clears the mark. */
	void NoteShovedByCharacter();

	/** Server: clear the set-down mark (logs Why when it was set or pending). */
	void ClearSetDownMark(const TCHAR* Why);

	/** The first landing after a hand Drop must close slower than this (cm/s) to count as set down
	 *  (Upgrade.QuickRatchetSetDownMaxSpeedCmS: about a 60 cm fall). A hand set-down at the lowest hold pitch lets go
	 *  with the bottom about 32 cm up and lands at 240-290 cm/s; a drop from the waist (90 cm) lands at about 420. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|SetDown", meta=(ClampMin="10"))
	float SetDownMaxSpeedCmS = 350.f;

	/** Once set down and at rest, moving sideways faster than this (cm/s), upward faster than SetDownMaxSpeedCmS or
	 *  spinning faster than SetDownDisturbDegS clears the mark: something knocked or pushed it. A crate set gently on top barely moves the one below (under 30 cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|SetDown", meta=(ClampMin="1"))
	float SetDownDisturbCmS = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|SetDown", meta=(ClampMin="1"))
	float SetDownDisturbDegS = 60.f;

	/** IsRestingUntouched's spin limit (deg/s) and how long after a player last walked into it (s) it still counts as pushed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|SetDown", meta=(ClampMin="1"))
	float SetDownRestDegS = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|SetDown", meta=(ClampMin="0"))
	float SetDownShoveGraceSeconds = 0.25f;

	/** IsRestingOnCargo: how far below its bottom face (cm) the traces look for cargo under it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|SetDown", meta=(ClampMin="1"))
	float SetDownStackTraceCm = 6.f;

	/** Fires on server and clients when the secured lock changes. */
	UPROPERTY(BlueprintAssignable, Category="Crate")
	FOnCargoSecuredChanged OnSecuredChanged;

	/** Server: while secured, a grab releases the lock and the player takes it in the same request (true), or is refused
	 *  with the secured refusal (false, the default). Replicated, so the client sends the grab instead of refusing. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate|Secured")
	void SetGrabReleasesLock(bool bInGrabReleasesLock);

	UFUNCTION(BlueprintPure, Category="Crate|Secured")
	bool GetGrabReleasesLock() const { return bGrabReleasesLock; }

	/** Server: what a player is told when a grab is refused while secured (replicated, shown by their own machine). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate|Secured")
	void SetSecuredGrabRefusal(const FString& Reason);

	/** Server only: see FOnCrateGrabbedFromSecured. Never fires on clients. */
	FOnCrateGrabbedFromSecured OnGrabbedFromSecured;

	/** Server: out of everyone's hands, teleported to Transform and locked there (seating a nozzle in a port or a holster).
	 *  Clients snap to it (no slide). Same as ResetToTransform + SetSecured(true).
	 *  Re-pose: already secured with GrabKeepsLock on and Transform within a few cm of the lock, the lock just turns there
	 *  (gliding LockMoveGlideSeconds) and anyone bracing it keeps their grab (the seated plate going square or crooked). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate|Secured")
	void SecureAt(const FTransform& Transform);

	/** Server: everyone holding it lets go (server-initiated: they keep passing through it briefly). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate")
	void TakeOutOfHands();

	/** Server, UGrabberComponent's grab request: unlock a secured prop that allows it (GetGrabReleasesLock). */
	bool ReleaseLockForGrab();

	/** Server (F5a, the seated patch plate): while secured, a grab is accepted and the lock STAYS on: the player braces
	 *  the prop where it is (no hold spring, nothing moves; UGrabberComponent and UGrabbableComponent::AddHolder allow
	 *  it). GrabReleasesLock wins if both are set. Any unlock clears it (the rule belongs to one lock). Replicated, so the
	 *  client sends the grab instead of refusing it. Holders bracing the lock stay through SecureAt to the same spot
	 *  (a re-pose: see SecureAt) and through SecureWithGlide. */
	void SetGrabKeepsLock(bool bInGrabKeepsLock);

	bool GetGrabKeepsLock() const { return bGrabKeepsLock; }

	/** Server: lock at Lock, gliding there on every machine from where it is now through Via (PullSeconds, accelerating)
	 *  and then to Lock (SettleSeconds, easing out). The lock is set at once (gameplay sees it secured now); the glide is
	 *  only how it gets there. Holders are released unless GrabKeepsLock is on (then they brace it). No teleport count. */
	void SecureWithGlide(const FTransform& Lock, const FTransform& Via, float PullSeconds, float SettleSeconds);

	/** Every machine: a lock glide is playing (the transform is the glide's, not yet the lock's). */
	bool IsLockGliding() const { return LockGlideLocalStart >= 0.0; }

	/** Server: how long a re-pose glides (SecureAt to nearly the same spot while GrabKeepsLock: the plate going square or
	 *  crooked). 0 = snap. */
	void SetLockMoveGlideSeconds(float Seconds) { LockMoveGlideSeconds = FMath::Max(Seconds, 0.f); }

	/** Bumped by every ResetToTransform (a teleport). Any side. Trackers (lost overboard) re-baseline when it changes. */
	uint8 GetResetCount() const { return ResetCount; }

	/** Server only: a hard impact (see the class comment). Bind with AddUObject / AddWeakLambda; never fires on clients. */
	FOnCrateHardImpact OnHardImpact;

	/** Server: the speed a knock must reach to count (cm/s). 0 = hard impacts are not reported for this crate. */
	UFUNCTION(BlueprintPure, Category="Crate|Damage")
	float GetHardImpactThresholdCmS() const { return ActiveHardImpactThresholdCmS; }

	/** Server: change the threshold at runtime (cm/s; 0 turns reporting off). Normally read from the crate type. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate|Damage")
	void SetHardImpactThresholdCmS(float ThresholdCmS);

	/** Server: count no hard impacts for Seconds (a gameplay move of the crate that is not ResetToTransform or a teleport). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Crate|Damage")
	void IgnoreHardImpactsFor(float Seconds);

	/** Server: hard impacts and passenger knocks are evaluated here (then the usual hit dispatch). */
	virtual void DispatchPhysicsCollisionHit(const FRigidBodyCollisionInfo& MyInfo, const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData) override;

	UStaticMeshComponent* GetCrateMesh() const { return CrateMesh; }
	UGrabbableComponent* GetGrabbable() const { return Grabbable; }

	// ---- The bump sound (Switch-On S2): a knock under the dent threshold, on every machine ----

	/** SFX_CrateBump: the light knock of a hit that does not dent (missing: silent). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Sound")
	TSoftObjectPtr<USoundBase> BumpSound;

	/** A knock closing slower than this (cm/s) makes no sound (resting, rocking, sliding contact). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|Sound", meta=(ClampMin="0"))
	float BumpMinSpeedCmS = 60.f;

	/** At this closing speed (cm/s), or the dent threshold if that is lower, the bump plays at full volume. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|Sound", meta=(ClampMin="1"))
	float BumpFullSpeedCmS = 350.f;

	/** The volume of the softest bump (at BumpMinSpeedCmS). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|Sound", meta=(ClampMin="0", ClampMax="1"))
	float BumpMinVolume = 0.2f;

	/** At most this many bumps a second from one crate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crate|Sound", meta=(ClampMin="0.5", ClampMax="20"))
	float BumpMaxPerSecond = 4.f;

	/** Server (tests): bumps sent so far by this crate. */
	int32 GetBumpCount() const { return BumpCount; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

	/** Client: skips the server's physics target while the local player predicts holding this crate (see UGrabberComponent). */
	virtual void PostNetReceivePhysicState() override;

	/** Client: notes when the server last sent a movement update (rest check). */
	virtual void OnRep_ReplicatedMovement() override;

	/** Stage 14d, any side: may it be strapped lying as it is now? HoldAxis is the hold's length (any sign). False (with the
	 *  player-facing reason) when StrapAlongHoldMaxDeg is set and its long side is further than that off the hold's
	 *  length, or it is standing on end. Crates without StrapAlongHoldMaxDeg: always true. */
	bool CanStrapInPose(const FVector& HoldAxis, FText& OutReason) const;

	/** Client: a secured crate snaps to the exact secured transform instead of the rounded replicated one. */
	virtual void PostNetReceiveLocationAndRotation() override;

	/** Server: a hidden crate stays relevant (the engine drops a hidden, collision-off actor), so every client, late
	 *  joiners included, keeps its lock and simulation state. Otherwise the engine's rules. */
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;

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
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_GrabLockRules, Category="Crate|Secured")
	FString SecuredGrabRefusal = TEXT("Strapped down");

	/** See SetGrabReleasesLock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_GrabLockRules, Category="Crate|Secured")
	bool bGrabReleasesLock = false;

	/** See SetGrabKeepsLock (runtime only). */
	UPROPERTY(Transient, ReplicatedUsing=OnRep_GrabLockRules)
	bool bGrabKeepsLock = false;

	/** See SetLockMoveGlideSeconds (server). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Secured", meta=(ClampMin="0", Units="Seconds"))
	float LockMoveGlideSeconds = 0.12f;

	/** See FCargoLockGlide. */
	UPROPERTY(Transient, ReplicatedUsing=OnRep_LockGlide)
	FCargoLockGlide LockGlide;

	UFUNCTION()
	void OnRep_LockGlide();

	UFUNCTION()
	void OnRep_GrabLockRules();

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
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Physics", meta=(ClampMin="0.1", UIMax="300"))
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

	/** Stage 14d: put the centre of mass at CenterOfMassCm instead of the collision's own centre (every machine, at
	 *  BeginPlay). The grandfather clock is top-heavy (Z 125), the tuba case heavy at the bell (X -15). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Physics")
	bool bOverrideCenterOfMass = false;

	/** The centre of mass in the mesh's own space (cm from the pivot, before the actor's scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Physics", meta=(EditCondition="bOverrideCenterOfMass"))
	FVector CenterOfMassCm = FVector::ZeroVector;

	/** Stage 14d: a tie-down straps it only lying with its long side within this many degrees of the hold's length
	 *  ("Lay it along the hold to strap it"). 0 = any pose. The canoe: 30. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Secured", meta=(ClampMin="0", ClampMax="90"))
	float StrapAlongHoldMaxDeg = 0.f;

	/** Every machine: CenterOfMassCm onto the body (bOverrideCenterOfMass), once the body exists. */
	void ApplyCenterOfMass();

	/** Stability: max speed an interpenetrating crate is pushed apart at (cm/s), e.g. two crates placed overlapping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety", meta=(ClampMin="0"))
	float MaxDepenetrationSpeedCmS = 250.f;

	/** Stability: crate speed is clamped (and logged) above this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety", meta=(ClampMin="100"))
	float MaxLinearSpeedCmS = 2500.f;

	/** Stability: max spin (degrees/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety", meta=(ClampMin="30"))
	float MaxAngularSpeedDegS = 720.f;

	/** Stability: continuous collision (CCD), so a small, fast or shoved body cannot tunnel into a floor or a thin shelf
	 *  (it costs a little per body). Luggage (crate type bIsLuggage) always has it: small light bags sit on thin racks and
	 *  rode the felt push into the floor in the F2 bank test. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Safety")
	bool bContinuousCollision = false;

	/** Is CCD on for this crate (bContinuousCollision, or luggage)? */
	bool WantsContinuousCollision() const;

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

	/** Hard impact threshold for this crate (cm/s), overriding its crate type's HardImpactThresholdCmS. 0 = use the type
	 *  (no type: no hard impacts, e.g. the cart and the fuel nozzle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Damage", meta=(ClampMin="0"))
	float HardImpactThresholdOverrideCmS = 0.f;

	/** One crash = one dent: after a hard impact, further ones are ignored for this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Damage", meta=(ClampMin="0"))
	float HardImpactCooldownSeconds = 0.5f;

	/** No hard impacts for this long (s) after ResetToTransform or any server teleport (a crate put 1 m above the hold
	 *  floor by CargoToHold falls about 70 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Damage", meta=(ClampMin="0"))
	float HardImpactIgnoreAfterTeleportSeconds = 1.f;

	/** No hard impacts for this long (s) after someone grabs it (the spring yanks it to the hold point). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Damage", meta=(ClampMin="0"))
	float HardImpactIgnoreAfterGrabSeconds = 0.3f;

	/** Stage 14d: falling over is a dent of its own (the grandfather clock's "bong"): standing upright (within 20 degrees),
	 *  then past 60 degrees while loose, counts one hard impact at its top's speed (at least the threshold), unless a knock
	 *  on the way down already dented it. A topple lands on the floor it already stands on, which the contact rule never
	 *  counts. Server. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Damage")
	bool bDentWhenToppled = false;

	/** While held, a contact whose normal points up into the crate at least this much (cos of the angle from vertical)
	 *  is the holder setting it down, never a dent. Walls and ceilings still count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crate|Damage", meta=(ClampMin="0", ClampMax="1"))
	float HeldSetDownMinNormalZ = 0.7f;

private:
	/** Server: hard impact bookkeeping (see the Crate|Damage properties). */
	void ResolveHardImpactThreshold();
	void EvaluateHardImpact(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData);

	/** Server, passenger stage 13: this crate flying into a passenger's capsule (its own head-on speed at the start of the
	 *  step) goes to APassengerCharacter::OnStruckByCargo, which knocks a standing passenger down from 300 cm/s. */
	void EvaluatePassengerKnock(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData);
	void SnapshotPreStepVelocity();

	/** Server, every tick: bDentWhenToppled. */
	void UpdateToppleDent();
	bool bToppleArmed = false;

	/** Server: after a topple, knocks are its landing until this world time (or it settles first); -1 = none. */
	double ToppleLandingUntil = -1.0;
	float ToppleSettledSeconds = 0.f;
	/** Server, bDentWhenToppled: dented in this shove (one shove, one dent) until it stands still a while or is picked up. */
	bool bShoveDented = false;
	float ShoveStillSeconds = 0.f;
	void OnCrateTransformUpdated(USceneComponent* Component, EUpdateTransformFlags Flags, ETeleportType Teleport);

	UFUNCTION()
	void OnHoldersChangedForImpacts(UGrabbableComponent* InGrabbable);

	/** Server: threshold in use (cm/s; 0 = off). */
	float ActiveHardImpactThresholdCmS = 0.f;

	/** Server: hard impacts are ignored until this world time (teleport, grab) and after the last one (cooldown). */
	double HardImpactIgnoreUntil = -1.0;
	double LastHardImpactTime = -1000.0;

	/** Server: a knock under the dent threshold: the bump sound on every machine (rate-limited). */
	void EvaluateBump(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData);

	/** Every machine (cosmetic): one bump at Volume / 255. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastCrateBump(uint8 Volume255);

	double LastBumpTime = -1000.0;
	int32 BumpCount = 0;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> LoadedBumpSound;

	/** Server: the body's velocity at the start of this frame's physics step (game thread, TG_PrePhysics): the speed a
	 *  contact in this step closes at. The post-step velocity is already the bounce. */
	FVector PreStepLinearVelocity = FVector::ZeroVector;
	FVector PreStepAngularVelocityRad = FVector::ZeroVector;

	/** GFrameCounter of the snapshot (0 = none): only this frame's snapshot is used. */
	uint64 PreStepFrame = 0;

	/** Server: holders last seen (a grab is an increase). */
	int32 LastSeenHolderCount = 0;

	/** Server: the set-down mark (CargoCrateLocal::ECargoSetDown as a byte: none, dropped and falling, landed softly and
	 *  settling, set), when the current state began, how long it has been at rest in it, a throw during this carry, and
	 *  when a character last walked into it. */
	uint8 SetDownState = 0;
	double SetDownStateSince = 0.0;
	float SetDownStillSeconds = 0.f;
	bool bThrownThisCarry = false;
	double LastCharacterShoveTime = -1000.0;
	float SetDownLandingCmS = 0.f;

	/** Server, every tick: advance or clear the set-down mark. */
	void UpdateSetDownMark(float DeltaSeconds);

	/** Server, hit events while dropped and falling: the first landing's closing speed decides set down or dropped. */
	void EvaluateSetDownLanding(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData);

	void SetSetDownState(uint8 InState, const TCHAR* Why);

	/** Server: bodies touched in the last few frames (a contact that persists is not a new knock). Null = unknown body. */
	struct FCrateRecentContact
	{
		TWeakObjectPtr<UPrimitiveComponent> Component;
		uint64 Frame = 0;
	};
	TArray<FCrateRecentContact> RecentContacts;

	FDelegateHandle TransformUpdatedHandle;

	/** Client tick: converge a copy that disagrees with a resting server crate (see RestMismatchToleranceCm). */
	void UpdateClientRestCheck();

	/** Every machine, every tick: a body with no physics collision (hidden with an exterior, parked) must not simulate, or
	 *  it falls forever. Holds it still, and lets it go again once its collision is back (unless it is locked). */
	void UpdateNoCollisionHold();

	/** Every machine: stop simulating where the crate should be (a client goes back onto the server's spot). */
	void HoldStillWithoutCollision(const TCHAR* Why);

	/** Every machine: collision is back; simulate again if the server's copy does (never while locked). */
	void ReleaseNoCollisionHold();

	/** True when the body has physics collision (the actor's collision switch included). */
	bool HasPhysicsCollision() const;

	/** Every machine: held still by UpdateNoCollisionHold or ApplySecuredState; simulate again when collision returns. */
	bool bHeldStillNoCollision = false;

	/** Every machine: start playing LockGlide now (local clock), or skip it if it is long over (late join). */
	void BeginLocalLockGlide();

	/** Every machine, every frame while gliding: move along the glide; at the end, onto the exact lock. */
	void UpdateLockGlide();

	/** Server: the lock moves to Transform (same spot, new turn) without letting go of the holders bracing it. */
	void MoveLockKeepingHolders(const FTransform& Transform, float GlideSeconds);

	/** Every machine: local world time the current glide started (-1 = none), and the tick interval to go back to. */
	double LockGlideLocalStart = -1.0;
	float LockGlideSavedTickInterval = 0.1f;

	/** Client: last time a replicated physics state arrived, and when the current rest mismatch was first seen (-1 = none). */
	double LastRepMovementTime = -1000.0;
	double RestMismatchStartTime = -1.0;

	/** Where the crate started; it returns here if it falls out of the world. */
	FTransform SpawnTransform;

	/** Server: the speed clamp log is rate limited (the first, then one line with a count every few seconds). */
	double LastSpeedClampLogTime = -1000.0;
	int32 SpeedClampsSinceLog = 0;
};
