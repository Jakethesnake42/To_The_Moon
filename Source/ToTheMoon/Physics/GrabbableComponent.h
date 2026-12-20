// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "GrabbableComponent.generated.h"

class UGrabberComponent;
class UHoseTetherComponent;
class UPrimitiveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGrabHoldersChanged, UGrabbableComponent*, Grabbable);

/**
 *  Makes the owning actor's root physics body grabbable by players (UGrabberComponent).
 *
 *  Grab points: one (empty GrabPoints = the body's centre of mass) or several (the heavy crate's two handles).
 *  Each grab point takes one holder. The body is "lifted" when the holders' summed lift capacity reaches its mass;
 *  otherwise the holders can only drag it along the floor.
 *
 *  Server authoritative: holders are only added or removed on the server and replicate to everyone.
 */
UCLASS(ClassGroup=(Physics), meta=(BlueprintSpawnableComponent))
class TOTHEMOON_API UGrabbableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGrabbableComponent();

	/** Grab points in the owner's local space (cm, pivot is bottom centre for crates). Empty = one point at the centre of mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab")
	TArray<FVector> GrabPoints;

	/** Stage 14d: grab points from the body mesh's sockets (e.g. Grip_Bow, Grip_Stern). Set = GrabPoints is filled from
	 *  these at BeginPlay on every machine (a missing socket is skipped with a warning), so a re-import that moves a grip
	 *  moves the grab point too. Empty = GrabPoints as set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab")
	TArray<FName> GrabPointSockets;

	/** Stage 14d: it is only lifted with at least this many holders, whatever their capacity: fewer drag it along the floor
	 *  (the 35 kg canoe, one person per end). 1 = capacity alone decides. A crate type with bTwoPersonLift raises it to 2
	 *  (ACargoCrate::BeginPlay). Read on every machine (the owning client predicts its carry): set it in data only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Carry", meta=(ClampMin="1", UIMax="4"))
	int32 MinHoldersToLift = 1;

	/** Stage 14d: the carry's angular spring for this body, x the holder's HoldAngularStiffness (the tuba case wobbles
	 *  when carried at 0.3). Every machine. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Carry", meta=(ClampMin="0.05", UIMax="2"))
	float HoldAngularStiffnessScale = 1.f;

	/** Stage 14d: x the holder's HoldAngularDampingRatio (under 1: it keeps swinging after a turn). Every machine. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Carry", meta=(ClampMin="0.05", UIMax="2"))
	float HoldAngularDampingScale = 1.f;

	/** Fires on server and clients whenever a holder grabs or lets go. */
	UPROPERTY(BlueprintAssignable, Category="Grab")
	FOnGrabHoldersChanged OnHoldersChanged;

	// ---- Stage 11: the charged throw inside (the life ring). 0 = the grabber's fixed throw (ThrowSpeedCmS). ----

	/** Hold Throw to throw harder, inside too: a tap throws at ChargedThrowMinSpeedCmS, held ChargedThrowFullSeconds or
	 *  longer at this, straight along the view (no lob). Outside, the grabber's own charged throw applies as before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw", meta=(ClampMin="0"))
	float ChargedThrowMaxSpeedCmS = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw", meta=(ClampMin="0"))
	float ChargedThrowMinSpeedCmS = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Throw", meta=(ClampMin="0.1"))
	float ChargedThrowFullSeconds = 1.f;

	bool UsesChargedThrow() const { return ChargedThrowMaxSpeedCmS > 0.f; }

	// ---- Held aim (Docs/RefuelPayout_Plan.md section 2: the nozzle points where you look) ----

	/** Carried alone, the body turns so AimLocalAxis points along the holder's view (a soft rotation drive: the hold's
	 *  angular spring). Off = upright, keeping its yaw relative to the view (crates). Server (replicated); a zero axis
	 *  keeps the current one. Takes effect at the next grab. */
	void SetAimAlongView(bool bEnable, const FVector& LocalAxis = FVector::ZeroVector, const FVector& LocalUp = FVector::ZeroVector);

	UFUNCTION(BlueprintPure, Category="Grab|Aim")
	bool IsAimAlongView() const { return bAimAlongView; }

	/** The aim frame in the body's local space: X = AimLocalAxis, Z = AimLocalUp (as near as it can be). */
	FQuat GetAimLocalFrame() const;

	/** The aim frame's wanted world rotation for a view (pitch clamped to AimPitchMinDeg..AimPitchMaxDeg, no roll). */
	FQuat GetAimWorldFrame(const FRotator& ViewRotation) const;

	// ---- Hold constraint (the hose) ----

	/** Every machine: a tether that keeps this body's hold inside its length (set by UHoseTetherComponent). */
	void SetHoldTether(UHoseTetherComponent* InTether);
	UHoseTetherComponent* GetHoldTether() const { return HoldTether.Get(); }

	/** Every machine running a hold: move InOutTarget (where the hold wants HandleLocalPoint) inside any tether. Returns
	 *  true if it moved it, and then lowers InOutSlipDistanceCm to the tether's slip distance. */
	bool ConstrainHoldTarget(FVector& InOutTarget, const FVector& HandleLocalPoint, float& InOutSlipDistanceCm) const;

	/** Every machine (each sets its own): above 0, a camera hold stops this far (cm) short of the wall or hull the holder
	 *  looks at instead of pressing the prop into it from closer than the hold distance (the F6b hull plate). */
	void SetHoldClearanceCm(float InClearanceCm) { HoldClearanceCm = FMath::Max(0.f, InClearanceCm); }
	float GetHoldClearanceCm() const { return HoldClearanceCm; }

	/** Server: extra room (cm) when it checks a client's grab hit against this prop's bounds. For a prop whose copies are
	 *  allowed to differ between machines (a lanyard tool dangling on its owner's predicted belt). */
	void SetServerGrabToleranceCm(float InToleranceCm) { ServerGrabToleranceCm = FMath::Max(0.f, InToleranceCm); }
	float GetServerGrabToleranceCm() const { return ServerGrabToleranceCm; }

	/** Server: while set, a camera hold that snags too far from where its holder wants it is moved back into their hands
	 *  instead of slipping out of them (a plate held through the docking reel-in, caught on the hatch). */
	void SetTeleportOnSnag(bool bInTeleportOnSnag) { bTeleportOnSnag = bInTeleportOnSnag; }
	bool GetTeleportOnSnag() const { return bTeleportOnSnag; }

	/** The simulating body that gets grabbed (the owner's root primitive). */
	UPrimitiveComponent* GetPhysicsBody() const;

	/** Mass of the body in kg (0 if there is no body). */
	UFUNCTION(BlueprintPure, Category="Grab")
	float GetMassKg() const;

	UFUNCTION(BlueprintPure, Category="Grab")
	int32 GetNumGrabPoints() const { return FMath::Max(1, GrabPoints.Num()); }

	/** World position of a grab point. */
	FVector GetGrabPointWorld(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsHeld() const { return GetNumHolders() > 0; }

	UFUNCTION(BlueprintPure, Category="Grab")
	int32 GetNumHolders() const;

	/** Sum of the current holders' lift capacity (kg). */
	UFUNCTION(BlueprintPure, Category="Grab")
	float GetTotalLiftCapacityKg() const;

	/** True when held and the holders can lift it together; false = drag only (or not held). */
	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsLifted() const;

	/** Lift rule: capacity reaches mass (with 0.5 kg slack, so 2 x 60 kg lifts a 120 kg crate despite float rounding). */
	static bool CanLift(float TotalCapacityKg, float MassKg) { return TotalCapacityKg + 0.5f >= MassKg; }

	/** Lift rule for this body: CanLift, and at least MinHoldersToLift holders. */
	bool CanLiftWith(int32 NumHolders, float TotalCapacityKg) const
	{
		return NumHolders >= FMath::Max(MinHoldersToLift, 1) && CanLift(TotalCapacityKg, GetMassKg());
	}

	/** Raise MinHoldersToLift to at least Count (crate types with bTwoPersonLift). Call at BeginPlay on every machine. */
	void RequireHoldersToLift(int32 Count) { MinHoldersToLift = FMath::Max(MinHoldersToLift, Count); }

	/** Free grab point closest to NearWorld, or INDEX_NONE if every point is taken. */
	int32 FindFreeGrabPoint(const FVector& NearWorld) const;

	/** The grab point Grabber holds, or INDEX_NONE. */
	int32 GetHolderIndex(const UGrabberComponent* Grabber) const;

	const TArray<TObjectPtr<UGrabberComponent>>& GetHolders() const { return Holders; }

	/** Server: claim a free grab point near NearWorld. Returns the index, or INDEX_NONE if none is free.
	 *  bBraceLock (F5a): the owner is secured with ACargoCrate::GetGrabKeepsLock: the holder braces it in its lock (no
	 *  simulation needed, the grab block does not apply). */
	int32 AddHolder(UGrabberComponent* Grabber, const FVector& NearWorld, bool bBraceLock = false);

	/** Server: Grabber lets go. */
	void RemoveHolder(UGrabberComponent* Grabber);

	/** Server: everyone lets go (mission reset, crate removed). */
	void ReleaseAllHolders();

	/** Every machine: grabs are refused while blocked (the owner is secured: strapped, clamped, plugged in). Set by the
	 *  owner from its replicated state, so the owning client refuses without asking the server. Reason is what the
	 *  player is told. */
	void SetGrabBlocked(bool bBlocked, const FString& Reason);

	bool IsGrabBlocked() const { return bGrabBlocked; }

	const FString& GetGrabBlockedReason() const { return GrabBlockedReason; }

	/** Owning client: Grabber runs a predicted hold on this body (null = none). While set and the replicated state is
	 *  within MaxErrorCm, the owner skips replicated physics targets (see ACargoCrate::PostNetReceivePhysicState). */
	void SetLocalHoldPredictor(UGrabberComponent* Grabber, float MaxErrorCm);

	/** Client: the local player is pushing this body by walking into it (UToTheMoonCharacterMovementComponent calls this
	 *  on every contact, so the window lasts while the push does). For Seconds, replicated physics targets within
	 *  MaxErrorCm + speed x LeadSeconds (the round trip) are skipped, so the local shove is not dragged back to the
	 *  server's older position. Afterwards the next server update is taken as usual. No effect on the server. */
	void NoteLocalShove(float Seconds, float MaxErrorCm, float LeadSeconds);

	/** Client: the local player is predicting this body right now (holding it alone, or a shove window). */
	bool IsLocallyPredicting() const;

	/** True when the local player predicts the hold (or a shove), and the server's state (ServerLocation moving at
	 *  ServerVelocity) is close enough to ignore. */
	bool ShouldSkipReplicatedTarget(const FVector& ServerLocation, const FVector& ServerVelocity) const;

	/** Client: stop chasing any replicated target already queued for the body. */
	void ClearReplicatedTarget();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** One slot per grab point; null = free. */
	UPROPERTY(ReplicatedUsing=OnRep_Holders)
	TArray<TObjectPtr<UGrabberComponent>> Holders;

	UFUNCTION()
	void OnRep_Holders();

	/** Server: tell every holder the lift state may have changed, broadcast, push replication. */
	void NotifyHoldersChanged();

	/** See SetAimAlongView. Set on the prop's Blueprint (BP_DepotNozzle: on, axis +X = the spout). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Grab|Aim")
	bool bAimAlongView = false;

	/** The axis that points along the view (body local). SM_Fuel_Nozzle's spout is +X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Grab|Aim")
	FVector AimLocalAxis = FVector(1.f, 0.f, 0.f);

	/** The axis kept as near to world up as the aim allows (body local). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Grab|Aim")
	FVector AimLocalUp = FVector(0.f, 0.f, 1.f);

	/** View pitch range the aim follows (degrees). Looking further up or down points it only this far. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Aim")
	float AimPitchMinDeg = -60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grab|Aim")
	float AimPitchMaxDeg = 60.f;

	/** Local only (each machine sets its own): see SetHoldTether. */
	TWeakObjectPtr<UHoseTetherComponent> HoldTether;

	/** Local only (each machine sets its own): see SetHoldClearanceCm. */
	float HoldClearanceCm = 0.f;

	/** Server only: see SetServerGrabToleranceCm. */
	float ServerGrabToleranceCm = 0.f;

	/** Server only: see SetTeleportOnSnag. */
	bool bTeleportOnSnag = false;

	/** Local mirror of the owner's secured state (see SetGrabBlocked). */
	bool bGrabBlocked = false;
	FString GrabBlockedReason;

	/** Local only (not replicated): the owning client's grabber predicting a hold on this body. */
	TWeakObjectPtr<UGrabberComponent> LocalHoldPredictor;
	float LocalHoldMaxErrorCm = 0.f;

	/** Local only: shove prediction window (see NoteLocalShove). */
	double LocalShoveUntil = -1.0;
	float LocalShoveMaxErrorCm = 0.f;
	float LocalShoveLeadSeconds = 0.f;
	FTimerHandle LocalShoveTimer;

	/** Shove window over (see the comment in the .cpp: it deliberately does not apply the stale latest state). */
	void OnLocalShoveExpired();
};
