// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Physics/CargoCrate.h"
#include "Damage/ShipDamageTypes.h"
#include "EvaOutsideParts.generated.h"

class APawn;
class UAudioComponent;
class UHoseTetherComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  F6b: the antenna dish (Docs/EVA_Plan.md "Re-seat the antenna dish"), physics-netcode. A 10 kg replicated physics prop
 *  (an ACargoCrate: grab, lock, glide and replicated movement as every crate), heavy to turn (high inertia and angular
 *  damping) so it is slow to swing. Spawned and driven by its AEvaAntennaMount; never lost (it is on a cable).
 */
UCLASS()
class TOTHEMOON_API AEvaAntennaDish : public ACargoCrate
{
	GENERATED_BODY()

public:

	AEvaAntennaDish();

	/** Every machine: loose and weightless on its cable, the dish keeps drifting (LooseLinearDamping); otherwise the
	 *  crate's own damping. */
	void SetLooseInSpace(bool bLoose, float LooseLinearDamping);

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void ApplyPhysicsSettings() override;

	/** Every machine: SM_Antenna_Dish in place of the placeholder when it is imported. */
	void ApplyDishArt();

	/** The dish (pivot = the spigot on DishSeat, CablePoint socket for the cable). Missing = the placeholder cylinder. */
	UPROPERTY(EditDefaultsOnly, Category = "Dish|Art")
	TSoftObjectPtr<UStaticMesh> DishMesh;

	/** Scales the body's inertia: higher = slower to turn and to stop turning ("slow to swing"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish|Physics", meta = (ClampMin = "0.25", UIMax = "8"))
	float InertiaScale = 2.5f;

private:

	FVector PlaceholderScale = FVector(0.8f, 0.8f, 0.25f);
};

/**
 *  F6b: where the antenna dish lives (place one on the antenna mast), physics-netcode. Replicated, always relevant.
 *  - Server: spawns the dish (DishClass) locked on DishSeat. While UEvaJobComponent::IsDishOnMast() is false (the
 *    Antenna zone is Broken and the job has not reseated it) the dish is torn off: unlocked, nudged away, weightless,
 *    hanging off the mast on a 3 m cable (Cable: the hose rule, UHoseTetherComponent; the holder's hold is kept inside
 *    the cable too). Held and lined up with DishSeat (pivot within 40 cm, up within 30 degrees, for 0.15 s) it clunks
 *    in: it glides onto the seat out of the holder's hands and UEvaJobComponent::ServerDishSeated(true) is called. Until
 *    the bolts are done a grab pulls it out again (ServerDishSeated(false)). On the mast and not Broken: locked, "Bolted
 *    on". IsDishOnMast() true while the dish is away (a reset or a debug fix): put straight back on the seat.
 *  - Every machine: registers the dish as the antenna's job prop (Use on the dish is Use on the job point); draws the
 *    cable (the hose component).
 *  Seat and cable point: the mast actor's DishSeat / CablePoint sockets when MastActor is set, else the DishSeat and
 *  Cable components as placed.
 */
UCLASS()
class TOTHEMOON_API AEvaAntennaMount : public AActor
{
	GENERATED_BODY()

public:

	AEvaAntennaMount();

	AEvaAntennaDish* GetDish() const { return Dish; }

	/** The dish is locked on its seat (or gliding onto it). Any side. */
	bool IsDishOnSeat() const;

	FTransform GetSeatWorldTransform() const;

	FString DescribeState() const;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Dish")
	TObjectPtr<USceneComponent> Root;

	/** Where the dish's pivot sits when mounted (the mast's DishSeat socket). */
	UPROPERTY(VisibleAnywhere, Category = "Dish")
	TObjectPtr<USceneComponent> DishSeat;

	/** The cable (the hose rule) from the mast's CablePoint to the dish's CablePoint. Set HoseMesh to
	 *  SM_Antenna_CableSegment here. */
	UPROPERTY(VisibleAnywhere, Category = "Dish")
	TObjectPtr<UHoseTetherComponent> Cable;

	/** Optional: the mast (SM_ShipExt_AntennaMast) whose DishSeat and CablePoint sockets place DishSeat and Cable. */
	UPROPERTY(EditInstanceOnly, Category = "Dish")
	TObjectPtr<AActor> MastActor;

	UPROPERTY(EditAnywhere, Category = "Dish")
	FName MastSeatSocket = TEXT("DishSeat");

	UPROPERTY(EditAnywhere, Category = "Dish")
	FName MastCableSocket = TEXT("CablePoint");

	UPROPERTY(EditAnywhere, Category = "Dish")
	TSubclassOf<AEvaAntennaDish> DishClass;

	UPROPERTY(ReplicatedUsing = OnRep_Dish, Transient)
	TObjectPtr<AEvaAntennaDish> Dish;

	UFUNCTION()
	void OnRep_Dish();

private:

	void SnapToMast();
	void ApplyCableFeel();
	void TryRegisterJobProp();

	/** Every machine: the torn-off dish drifts out to its cable and hangs and swings there (DishHangAccelCmS2). */
	void UpdateDishHang();

	void ServerTickDish();
	void ServerRelease();
	void ServerReturnToSeat(const TCHAR* Why);
	void ServerSeat(APawn* By);
	void HandleDishGrabbedFromSeat(ACargoCrate* Crate, APawn* Grabber);

	bool bJobPropRegistered = false;
	/** Without the job component: the mount's own idea of "reseated by the job". */
	bool bFallbackSeated = false;
	double ConeSince = -1.0;
	FDelegateHandle GrabbedFromSecuredHandle;
};

/**
 *  F6b: a thruster pod with a bendable tip (Docs/EVA_Plan.md "Bend and bolt a thruster"), physics-netcode. Replaces the
 *  placed SM_ThrusterPod_Root / _Tip / _Letter static meshes (same transform; the starboard pod scale Y -1). Not
 *  replicated: every machine poses the tip from replicated state. A Broken (Holed) pod's tip is bent PodBentDeg at the
 *  root's Kink socket; it eases back into line as UEvaJobComponent::GetPryProgress01 goes 0 to 1, wobbles while
 *  IsPrying, and stays straight at Fixed. SFX_PryCreak loops and NS_PryCreak (if imported) runs while it is pried.
 */
UCLASS()
class TOTHEMOON_API AEvaThrusterPod : public AActor
{
	GENERATED_BODY()

public:

	AEvaThrusterPod();

	/** The tip's bend now (degrees). Any side. */
	float GetBendDeg() const { return BendDeg; }

	EShipDamageZone GetZone() const { return Zone; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Pod")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Pod")
	TObjectPtr<UStaticMeshComponent> PodRoot;

	UPROPERTY(VisibleAnywhere, Category = "Pod")
	TObjectPtr<UStaticMeshComponent> Tip;

	UPROPERTY(VisibleAnywhere, Category = "Pod")
	TObjectPtr<UStaticMeshComponent> Letter;

	/** ThrusterLeft (port) or ThrusterRight (starboard). */
	UPROPERTY(EditAnywhere, Category = "Pod")
	EShipDamageZone Zone = EShipDamageZone::ThrusterLeft;

	/** The bend: about this axis of the Kink socket's frame (the tip droops down and out), signed. */
	UPROPERTY(EditAnywhere, Category = "Pod")
	FVector BendAxis = FVector(0.0f, 1.0f, 0.0f);

	/** The outward part of the bend (FEvaJobPhysicsTuning::PodBendOutFraction of it): about this axis of the Kink frame,
	 *  signed. The starboard pod's mirror (scale Y -1) flips it to its own outside. Flip the sign if it turns inward. */
	UPROPERTY(EditAnywhere, Category = "Pod")
	FVector BendOutAxis = FVector(0.0f, 0.0f, 1.0f);

	/** Starboard: undo the actor's mirror on the letter (relative scale Y -1). */
	UPROPERTY(EditAnywhere, Category = "Pod")
	bool bMirrorLetter = false;

	UPROPERTY(EditAnywhere, Category = "Pod|Art")
	TSoftObjectPtr<UStaticMesh> RootMesh;

	UPROPERTY(EditAnywhere, Category = "Pod|Art")
	TSoftObjectPtr<UStaticMesh> TipMesh;

	/** SM_ThrusterPod_Letter_P (port) or _S (starboard). */
	UPROPERTY(EditAnywhere, Category = "Pod|Art")
	TSoftObjectPtr<UStaticMesh> LetterMesh;

	UPROPERTY(EditAnywhere, Category = "Pod|Art")
	TSoftObjectPtr<UNiagaraSystem> CreakFx;

private:

	void ApplyArt();
	void ApplyBend();
	void SetCreaking(bool bOn);

	float BendDeg = 0.0f;
	/** What the tip shows (the bend plus the pry wobble). */
	float ShownDeg = 0.0f;
	bool bBendKnown = false;
	bool bCreaking = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> CreakLoop;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> CreakFxComponent;
};
