// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "HoseTetherComponent.generated.h"

class UGrabbableComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMesh;
class UHoseTetherComponent;

/** Server: a tethered prop was let go while the hose was taut (it gets the tug back toward the anchor). */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnHoseTautRelease, UHoseTetherComponent* /*Tether*/);

UENUM()
enum class EHoseMeshAxis : uint8
{
	X,		// the segment runs along +X (SM_Fuel_HoseSegment)
	Z		// the segment runs along +Z (engine cylinder)
};

/**
 *  How a hose or cable feels and looks, in one bundle (UHoseTetherComponent::ApplyFeel). The defaults are the depot fuel
 *  hose; WelderCable() is the F5a welder's 9 m extension cord. The length stays SetMaxLengthCm (gameplay tuning).
 */
USTRUCT(BlueprintType)
struct FHoseTetherFeel
{
	GENERATED_BODY()

	/** Where it plugs into the prop: this socket on the prop's root mesh, else the tether's fallback socket ("Hose"),
	 *  else LocalOffset (the prop's root space, scale included). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose")
	FName SocketName = TEXT("Hose");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose")
	FVector LocalOffset = FVector(-25.f, 0.f, 0.f);

	/** Past the end: pulled back at this many cm/s per cm of overshoot, capped (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Pull")
	float PullBackGain = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Pull")
	float MaxPullBackSpeedCmS = 400.f;

	/** Caught at the end of the hose, it bounces back with this fraction of its outward speed (0 dead, 1 full). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Pull")
	float CatchBounce = 0.2f;

	/** Let go (or yanked out of your hands) at the end: the tug back toward the anchor (cm/s) and up (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Pull")
	float SnapBackSpeedCmS = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Pull")
	float SnapBackUpSpeedCmS = 100.f;

	/** "Taut" under this much slack (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Pull")
	float TautSlackCm = 30.f;

	/** Held: the hose end is kept this far inside the length (cm); walk this far past it and it slips out of your hands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Held")
	float HeldSlackCm = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Held")
	float TautSlipDistanceCm = 60.f;

	/** Drawn thickness (cm), segments, floor clearance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Look")
	float ThicknessCm = 9.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Look")
	int32 NumSegments = 20;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hose|Look")
	float FloorClearanceCm = 4.f;

	/** The welder's cable (F5.4, Docs/Art/InsideRepairs_Brief.md section 3): plugs in at the welder's CablePoint socket
	 *  (the strain relief; the placeholder cylinder's back end without it), a thin orange cord, a little springier than the
	 *  fuel hose and quicker to yank out of your hands, so it always feels a touch too short. */
	static FHoseTetherFeel WelderCable();
};

/**
 *  A hose as a maximum-length tether (Docs/RefuelPayout_Plan.md, Decision 1): from this component's location (the
 *  anchor: the pump's hose reel) to a hose point on a physics prop (the depot nozzle). No physics rope.
 *
 *  - Server: while the prop simulates and its hose point is further than MaxLengthCm from the anchor, its outward speed
 *    is taken away and it is pulled back (velocity level, so it is stable at any frame rate). Nothing happens under the
 *    length. Released while taut, the prop gets a tug back toward the anchor (SnapBackSpeedCmS). Players are never pulled.
 *  - Held prop (every machine that runs the hold: the server, and the owning client's predicted hold): the hold target
 *    is kept inside the hose length (UGrabbableComponent::ConstrainHoldTarget), so the holder's own copy never hangs past
 *    the end of the hose and snaps back a ping later. Walk TautSlipDistanceCm past the end and the nozzle slips out of your
 *    hands (UGrabberComponent's slip rule).
 *  - Every machine: a cosmetic hose drawn from the anchor to the hose point, sagging by the slack (instanced segments, no
 *    collision, never pushes anything).
 *
 *  No new replicated bodies: the prop replicates as before. TetheredActor and MaxLengthCm replicate if the owner does;
 *  on a non-replicated level actor set them in the level (or call SetTetheredActor on every machine).
 *  Interface for gameplay (Refuel/RefuelBridge): SetTetheredActor, SetMaxLengthCm, GetDistanceCm, GetSlackCm, IsTaut,
 *  OnTautRelease.
 */
UCLASS(ClassGroup=(Physics), meta=(BlueprintSpawnableComponent))
class TOTHEMOON_API UHoseTetherComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHoseTetherComponent();

	/** Any side (call on every machine unless the owner replicates): tether this prop (its root must be the physics body). Null = none. */
	UFUNCTION(BlueprintCallable, Category="Hose")
	void SetTetheredActor(AActor* InActor);

	UFUNCTION(BlueprintPure, Category="Hose")
	AActor* GetTetheredActor() const { return TetheredActor; }

	/** Any side (as above): change the hose length (cm). */
	UFUNCTION(BlueprintCallable, Category="Hose")
	void SetMaxLengthCm(float InLengthCm);

	/** Server: change the length only while the hose is at rest, for a length that depends on the crew (R3 Long-Reach
	 *  Hose, 1200 -> 1800 at refuel open). A longer hose always applies. A shorter one applies only when nobody holds the
	 *  prop and its end is inside the new length with TautSlackCm to spare (a shorter hose never yanks the nozzle out of
	 *  a player's hands or the port). Returns true when MaxLengthCm is now InLengthCm. The drawn hose keeps its segments
	 *  at most HoseTetherSegmentMaxCm long (an 18 m hose draws 30, every machine, from the replicated length). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Hose")
	bool SetHoseLengthAtRest(float InLengthCm);

	/** Every machine (constructor or BeginPlay of the owner; not replicated): where the hose plugs into the prop. The
	 *  socket on the prop's root mesh wins (then the fallback socket "Hose"); without either, LocalOffset in the prop's
	 *  root space (scale included). */
	UFUNCTION(BlueprintCallable, Category="Hose")
	void SetHoseAttachPoint(FName SocketName, FVector LocalOffset);

	/** Every machine (as above): the whole feel and look at once (FHoseTetherFeel::WelderCable() for the welder). */
	void ApplyFeel(const FHoseTetherFeel& Feel);

	/** Every machine (the owner's BeginPlay, before Super::BeginPlay, or later): the drawn segment mesh (1 m along +X,
	 *  pivot at the start, like SM_Fuel_HoseSegment) and its own thickness (cm). Null keeps the current one. Stage 11: the
	 *  life ring's rope (SM_LifeRing_RopeSegment). */
	void SetHoseMesh(UStaticMesh* InMesh, float InMeshThicknessCm);

	UFUNCTION(BlueprintPure, Category="Hose")
	float GetMaxLengthCm() const { return MaxLengthCm; }

	/** This machine's drawn hose: how many segments it has now (0 before it is drawn, or on a dedicated server). */
	int32 GetDrawnSegmentCount() const { return HoseInstanceTransforms.Num(); }

	/** Where the hose leaves the reel (this component's location). */
	UFUNCTION(BlueprintPure, Category="Hose")
	FVector GetAnchorWorld() const { return GetComponentLocation(); }

	/** Where the hose meets the prop (HoseSocketName on the prop's mesh, else HoseLocalOffset from its root). */
	UFUNCTION(BlueprintPure, Category="Hose")
	FVector GetHoseEndWorld() const;

	/** Straight-line distance from the anchor to the hose end (cm); 0 with no prop. */
	UFUNCTION(BlueprintPure, Category="Hose")
	float GetDistanceCm() const;

	/** Hose length minus the distance (cm; negative = stretched past the end). */
	UFUNCTION(BlueprintPure, Category="Hose")
	float GetSlackCm() const { return MaxLengthCm - GetDistanceCm(); }

	/** True when the hose is (nearly) straight: slack under TautSlackCm. */
	UFUNCTION(BlueprintPure, Category="Hose")
	bool IsTaut() const { return TetheredActor != nullptr && GetSlackCm() <= TautSlackCm; }

	/** Called by UGrabbableComponent::ConstrainHoldTarget (every machine running a hold). Moves InOutTarget (where the
	 *  hold wants the prop's HandleLocalPoint) so the hose end stays inside the hose length minus HeldSlackCm, with the
	 *  prop turned as it is now. Returns true if it moved it. */
	bool ConstrainHoldTarget(FVector& InOutTarget, const FVector& HandleLocalPoint) const;

	/** Slip distance for a hold the hose is holding back (see TautSlipDistanceCm). */
	float GetTautSlipDistanceCm() const { return TautSlipDistanceCm; }

	/** Server: the prop was let go (slipped, dropped, thrown) while taut and got the tug back toward the anchor. */
	FOnHoseTautRelease OnTautRelease;

	/** One line for the HoseTether debug command and logs. */
	FString DescribeState() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Hose ----

	/** The prop on the hose (the depot nozzle). Its root component must be the simulating body. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, ReplicatedUsing=OnRep_TetheredActor, Category="Hose")
	TObjectPtr<AActor> TetheredActor;

	/** Hose length (cm). Plan placeholder 12 m: the port is about 9 m away in a straight line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Hose", meta=(ClampMin="50", UIMax="3000"))
	float MaxLengthCm = 1200.f;

	/** Socket on the prop's root mesh where the hose attaches. Empty or missing = HoseSocketFallbackName, then
	 *  HoseLocalOffset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose")
	FName HoseSocketName = TEXT("Hose");

	/** Second socket tried (the generic name, so a prop modelled with a "Hose" socket works with any preset). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose")
	FName HoseSocketFallbackName = TEXT("Hose");

	/** Hose attach point in the prop's local space (cm) when it has no HoseSocketName socket. SM_Fuel_Nozzle: the hose
	 *  leaves the back of the grip (-X); its pivot is the grip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose")
	FVector HoseLocalOffset = FVector(-25.f, 0.f, 0.f);

	// ---- Pull (server) ----

	/** Past the end, the hose end is pulled back at this many cm/s per cm of overshoot (1/s). Higher = stiffer hose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Pull", meta=(ClampMin="0", UIMax="40"))
	float PullBackGain = 10.f;

	/** Cap on the pull-back speed (cm/s): a prop far past the end comes back calmly, not flung. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Pull", meta=(ClampMin="0"))
	float MaxPullBackSpeedCmS = 400.f;

	/** A prop flying out (thrown, popped) is caught at the end of the hose and bounces back with this fraction of its
	 *  outward speed. 0 = stops dead and swings, 1 = full bounce. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Pull", meta=(ClampMin="0", ClampMax="1"))
	float CatchBounce = 0.2f;

	/** Further past the end than this (cm) is not a hose pulling, it is a teleport or a bug: no pull, a warning instead
	 *  (gameplay should reset the prop). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Pull", meta=(ClampMin="50"))
	float MaxOvershootCm = 500.f;

	/** Let go while the hose is taut (within TautSlackCm of its end), the prop is tugged back toward the anchor at this
	 *  speed (cm/s, horizontal) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Pull", meta=(ClampMin="0"))
	float SnapBackSpeedCmS = 250.f;

	/** ... plus this much up (cm/s), so it swings back toward the pump and drops instead of scraping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Pull", meta=(ClampMin="0"))
	float SnapBackUpSpeedCmS = 100.f;

	/** "Taut": slack under this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Pull", meta=(ClampMin="0"))
	float TautSlackCm = 30.f;

	// ---- Held prop (every machine running the hold) ----

	/** A held prop's hose end is kept this far inside the length (cm), so the hold and the pull never fight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Held", meta=(ClampMin="0"))
	float HeldSlackCm = 5.f;

	/** While the hose holds the prop back, it slips out of your hands once you are this far past where it is (cm) for the
	 *  grabber's AutoDropGraceSeconds (0.3 s). Lower = it is yanked out sooner. The grabber's 150 cm rule still applies
	 *  otherwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Held", meta=(ClampMin="10"))
	float TautSlipDistanceCm = 60.f;

	// ---- Look (every machine, cosmetic) ----

	/** Draw the hose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look")
	bool bDrawHose = true;

	/** One hose segment mesh, stretched between points. Default SM_Fuel_HoseSegment (1 m along +X, pivot at the start). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look")
	TObjectPtr<UStaticMesh> HoseMesh;

	/** Optional material for the hose. Empty = the mesh's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look")
	TObjectPtr<UMaterialInterface> HoseMaterial;

	/** Axis the segment mesh runs along. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look")
	EHoseMeshAxis HoseMeshAxis = EHoseMeshAxis::X;

	/** True if the segment's pivot is at its start (SM_Fuel_HoseSegment); false if centred (engine cylinder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look")
	bool bHoseMeshPivotAtStart = true;

	/** The segment mesh's own length along its axis (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look", meta=(ClampMin="1"))
	float HoseMeshLengthCm = 100.f;

	/** The segment mesh's own thickness (cm) and the hose's drawn thickness (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look", meta=(ClampMin="0.1"))
	float HoseMeshThicknessCm = 11.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look", meta=(ClampMin="0.1"))
	float HoseThicknessCm = 9.f;

	/** Segments drawn between the anchor and the hose end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look", meta=(ClampMin="2", ClampMax="64"))
	int32 NumHoseSegments = 20;

	/** The drawn hose never dips below the floor under it plus this (cm); the floor is found with a few downward traces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hose|Look", meta=(ClampMin="0"))
	float HoseFloorClearanceCm = 4.f;

	UFUNCTION()
	void OnRep_TetheredActor();

	UFUNCTION()
	void OnTetheredHoldersChanged(UGrabbableComponent* Grabbable);

private:
	UPrimitiveComponent* GetTetheredBody() const;

	/** Hook the prop's grabbable (hold clamp on every machine; release tug on the server). */
	void BindTetheredActor();
	void UnbindTetheredActor();

	/** Server: the length rule on an unheld (or forced) prop. */
	void ApplyPull(float DeltaTime);

	/** Every machine: update the drawn hose. */
	void UpdateHoseMesh();
	void EnsureHoseMesh();

	/** Floor height for the drawn hose: the first static surface going down from Top to BottomZ (cosmetic trace; -inf if
	 *  none). Top is on the straight line between the hose ends, so a deep sag below the deck still finds the deck. */
	float TraceFloorZ(const FVector& Top, float BottomZ) const;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> HoseInstances;

	TWeakObjectPtr<UGrabbableComponent> BoundGrabbable;
	TWeakObjectPtr<AActor> BoundActor;
	int32 LastHolderCount = 0;
	bool bWarnedOvershoot = false;

	/** Server: the prop was just let go; check next tick whether it was at the end of the hose (tug back). */
	bool bPendingSnapBack = false;
	TArray<FTransform> HoseInstanceTransforms;
};

/**
 *  A free-standing hose reel: a replicated actor whose root is a UHoseTetherComponent. For the 5b test (place it, or
 *  `HoseTether attach` spawns one) and any later hose that has no station of its own. The pump station (gameplay) owns
 *  its own UHoseTetherComponent instead.
 */
UCLASS()
class TOTHEMOON_API AHoseTetherAnchor : public AActor
{
	GENERATED_BODY()

public:
	AHoseTetherAnchor();

	UHoseTetherComponent* GetTether() const { return Tether; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hose")
	TObjectPtr<UHoseTetherComponent> Tether;
};
