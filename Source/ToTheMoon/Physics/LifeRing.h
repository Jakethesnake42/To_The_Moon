// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "UObject/SoftObjectPtr.h"
#include "LifeRing.generated.h"

class ALifeRingReel;
class APawn;
class APlayerController;
class UBoxComponent;
class UGrabbableComponent;
class UHoseTetherComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  The life ring (Docs/PassengerExtras_Plan.md section 4 "The rescue"; Docs/Art/Brief_Stage11_Blowout.md 4b): a 2 kg,
 *  70 cm ring on a 15 m rope from its reel (ALifeRingReel, which spawns it). physics-netcode.
 *
 *  - Grab and throw it with the built grabber (UGrabbableComponent). It hangs parked on the board's hook until someone
 *    takes it (parked = held at the hook by the server, gravity off, never kicked out by the door's burst).
 *  - No gravity past the rear door (it drifts in space); gravity again inside. Every machine applies the same rule.
 *  - Server: a person floating outside (crew adrift, or an ejected passenger) whose centre comes within CatchRadiusCm of
 *    the ring's Catch point grabs it. Crew then hang on it in their own predicted float move (the F6c tow's hand-hold,
 *    with the ring as the "rescuer"); passengers are moved by the people pull (UPeoplePullComponent::SetPassengerHeldBy).
 *    They let go once back inside the rear door's plane (rescued).
 *  - Never lost overboard: not a cargo crate (no airlock overboard check), the rope never lets it past 15 m, and a ring
 *    found far away or under the ship is put back on its hook (logged).
 *  Replicated: the body (replicated movement), parked, who holds it.
 */
UCLASS()
class TOTHEMOON_API ALifeRing : public AActor
{
	GENERATED_BODY()

public:
	ALifeRing();

	// ---- Any side ----

	bool IsParked() const { return bParked; }

	/** The person hanging on the ring, or null (replicated). */
	APawn* GetHeldPerson() const { return HeldPerson; }

	/** The catch test's centre (the art's Catch socket, else the ring's centre). */
	FVector GetCatchPoint() const;

	/** Past the rear door's plane and outside the hold: no gravity. */
	bool IsOutsideShip() const;

	UStaticMeshComponent* GetRingMesh() const { return RingMesh; }
	UGrabbableComponent* GetGrabbable() const { return Grabbable; }

	// ---- Server (the reel) ----

	/** Server: the reel that owns the ring (its hook and rope). */
	void SetReel(ALifeRingReel* InReel) { Reel = InReel; }

	/** Server: hang it on the hook at this transform (out of any hands, no person on it). */
	void ServerPark(const FTransform& At, const TCHAR* Why);

	/** Server: lets go of the person on it. */
	void ServerReleasePerson(const TCHAR* Why);

	/** Server: the reel drives it toward Target at SpeedCmS (velocity, this tick). Ignored while parked or in hands. */
	void ServerReelToward(const FVector& Target, float SpeedCmS);

	/** Server: the person on it is caught within this radius of the Catch point (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "30", ClampMax = "400"))
	float CatchRadiusCm = 120.0f;

	/** Mass (kg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "0.5", ClampMax = "20"))
	float MassKg = 2.0f;

	/** Outside (no gravity): the drift dies out this slowly (linear damping), so a throw carries to the rope's end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "0", ClampMax = "5"))
	float OutsideLinearDamping = 0.02f;

	/** Inside: the usual damping for a light prop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "0", ClampMax = "5"))
	float InsideLinearDamping = 0.1f;

	/** Server: left alone inside the ship, at rest, this long (s) with nobody on it, it goes back on its hook. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "0"))
	float ReturnToHookSeconds = 10.0f;

	/** The ring art (SM_LifeRing). Missing = a placeholder disc 70 x 18. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> RingArt;

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void ApplyArt();

	/** Every machine: gravity and damping for where it is (parked: none). */
	void ApplyZone();

	/** Server: catch a floater in reach (crew or passenger). */
	void ServerTryCatch();

	/** Server: let go of a person who is back inside or gone. */
	void ServerCheckHeldPerson();

	/** Server: the never-lost rule and the walk back to the hook. */
	void ServerCheckHome(float DeltaSeconds);

	UFUNCTION()
	void OnRep_Parked();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> RingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UGrabbableComponent> Grabbable;

	UPROPERTY(ReplicatedUsing = OnRep_Parked)
	bool bParked = false;

	UPROPERTY(Replicated)
	TObjectPtr<APawn> HeldPerson;

	/** Server: the hook transform while parked. */
	FTransform ParkTransform;

	TWeakObjectPtr<ALifeRingReel> Reel;

	/** Server: at rest inside, alone, since (world time; < 0 = not). */
	double RestSince = -1.0;

	/** Server: catch checks are not run every frame (s). */
	double NextCatchCheckTime = 0.0;

	bool bPlaceholder = true;
	bool bZoneOutside = false;
	bool bZoneApplied = false;
};

/**
 *  The LIFE RING reel (Docs/Art/Brief_Stage11_Blowout.md 4c): the rope's anchor and the station's hook board. Spawns its
 *  ring at BeginPlay (server) and hangs it on the board's Hook socket. Hold Use on the crank (continuous): the rope comes
 *  in at ReelSpeedCmS, pulling the ring (and whoever holds it) back along the rear door's axis, through the door, to the
 *  reel. Let go: the rope holds where it is while someone hangs on the ring; otherwise it pays out freely to its full
 *  length (a throw). The lever is fixed at FREE; the dial shows the rope out of RopeLengthCm. physics-netcode.
 *
 *  Placing (editor-operator): reel centre at world (200, -632, 130), its +X out of the wall (world -X: yaw 180). The
 *  Board component is the LIFE RING board, default offset to world (191, -700, 243) for that placement, pitched -17 (its
 *  face a little down); adjust it in the details if the wall needs it. Art: the tether reel's body, crank, lever, needle,
 *  wall mount, plus SM_LifeRing_RopeDrum, SM_LifeRing_ReelPlate, SM_LifeRing_Board; the rope SM_LifeRing_RopeSegment.
 */
UCLASS()
class TOTHEMOON_API ALifeRingReel : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:
	ALifeRingReel();

	// ---- Any side ----

	ALifeRing* GetRing() const { return Ring; }
	bool IsReeling() const { return ReelerCount > 0; }

	/** The rope out (cm): 0 while the ring is parked. */
	float GetRopeOutCm() const;

	/** Where the ring hangs (the board's Hook socket with the ring's HookPoint on it), world. */
	FTransform GetHookTransform() const;

	/** Where the rope leaves the reel, world. */
	FVector GetRopeAnchor() const;

	// ---- Tuning ----

	/** The rope (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "200", ClampMax = "5000"))
	float RopeLengthCm = 1500.0f;

	/** Reeling in (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "10", ClampMax = "1000"))
	float ReelSpeedCmS = 150.0f;

	/** The reel stops this close (cm, rope anchor to ring). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "30"))
	float MinRopeCm = 120.0f;

	/** Outside, the ring is reeled toward the rear door's axis, aiming this far (cm) ahead along it, so it comes in through
	 *  the door instead of against the hull beside it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring", meta = (ClampMin = "20"))
	float DoorAxisLeadCm = 150.0f;

	/** The ring to spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TSubclassOf<ALifeRing> RingClass;

	// ---- IUseInteractable ----
	virtual FText GetUsePrompt() const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override {}

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void ApplyArt();

	/** Every machine: the crank, drum and needle from replicated state. */
	void ApplyLook(float DeltaSeconds);

	/** Server: the rope's length and the reel's pull. */
	void ServerTickRope(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> WallMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> Drum;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> CrankMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> LeverMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> NeedleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> Plate;

	/** The LIFE RING board with the hook (SM_LifeRing_Board; its Hook socket). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UStaticMeshComponent> Board;

	/** The crank's Use box (Visibility only). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UBoxComponent> CrankZone;

	/** The rope: a maximum-length tether to the ring (server), drawn on every machine. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life Ring")
	TObjectPtr<UHoseTetherComponent> Rope;

	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> WallMountArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> BodyArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> DrumArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> CrankArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> LeverArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> NeedleArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> PlateArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> BoardArt;
	UPROPERTY(EditAnywhere, Category = "Life Ring|Art")
	TSoftObjectPtr<UStaticMesh> RopeSegmentArt;

	UPROPERTY(Replicated)
	TObjectPtr<ALifeRing> Ring;

	UPROPERTY(Replicated)
	uint8 ReelerCount = 0;

	/** Server: who holds the crank. */
	TArray<TWeakObjectPtr<APlayerController>> Reelers;

	/** Cosmetic. */
	FTransform CrankSocket;
	FTransform LeverSocket;
	FTransform NeedleSocket;
	float CrankAngleDeg = 0.0f;
	float ShownRopeOutCm = 0.0f;
	bool bArtLook = false;

	/** Server: the reel-in log (start, distance). */
	bool bLoggedReeling = false;
};
