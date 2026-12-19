// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "ToiletCubicle.generated.h"

class APassengerCharacter;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class USoundBase;

/** The cubicle's replicated state (every machine poses the door, the slider and the newspaper from it). */
USTRUCT()
struct FToiletCubicleNetState
{
	GENERATED_BODY()

	/** Someone is hiding inside (the slider reads OCCUPIED, the door is locked). */
	UPROPERTY()
	bool bOccupied = false;

	/** The bifold is open. */
	UPROPERTY()
	bool bOpen = false;

	/** The newspaper with eyeholes lies on the loo (left by the stowaway's burst; gone at MissionStart). */
	UPROPERTY()
	bool bNewspaper = false;

	/** Bumped at each rattle / burst; the server time it started (every machine plays it once). */
	UPROPERTY()
	uint8 RattleCount = 0;

	UPROPERTY()
	double RattleServerTime = -1.0;

	UPROPERTY()
	uint8 BurstCount = 0;

	UPROPERTY()
	double BurstServerTime = -1.0;
};

/**
 *  Stage 8 (Docs/PassengerExtras_Plan.md section 5; Docs/Art/Brief_Stage8_Stowaway.md section 6): the cabin toilet
 *  cubicle, starboard forward corner of bay 1,900. Built from the cabin refit's WC meshes (SM_Cabin_WC_Shell, _Loo,
 *  _DoorLeaf on the shell's DoorHinge, _DoorLeaf_Fore on the leaf's Leaf2, _Slider_Vacant / _Occupied on the leaf's
 *  Slider). Place it in place of the loose WC meshes: pivot world (110, -2305, 35), yaw -90 (the brief's pivot).
 *
 *  Server: the ticket check hides a stowaway in it at MissionStart (SetOccupant). Use while occupied: the door rattles
 *  CubicleRattleSeconds (1 s), then bursts open and the stowaway runs out at ExitPoint (the slider flips to VACANT and a
 *  newspaper with eyeholes is left on the loo). Use while vacant opens or shuts the door. MissionStart shuts it.
 *  Every machine: the door pose, the rattle and the burst bounce, the slider and the sounds (SFX_WCDoorRattle,
 *  SFX_WCDoorBurst) from FToiletCubicleNetState.
 */
UCLASS()
class TOTHEMOON_API AToiletCubicle : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AToiletCubicle();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IUseInteractable ----
	virtual FText GetUsePrompt() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** Server: the stowaway hiding inside (null: vacant). Shuts the door. */
	void SetOccupant(APassengerCharacter* InOccupant);

	APassengerCharacter* GetOccupant() const { return Occupant.Get(); }

	/** Server: MissionStart: shut, vacant, no newspaper. */
	void ResetForMission();

	/** Server (debug StowawayReveal): the rattle and the burst now. */
	void StartRattle();

	/** Any side: where the stowaway stands hidden (the StowawaySpot socket, the floor centre inside). */
	FTransform GetHideTransform() const;

	/** Any side: where it comes out (the ExitPoint socket, 60 cm into the aisle), facing the aisle. */
	FTransform GetExitTransform() const;

	const FToiletCubicleNetState& GetNetState() const { return NetState; }

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<UStaticMeshComponent> Shell;

	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<UStaticMeshComponent> Loo;

	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<UStaticMeshComponent> DoorLeaf;

	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<UStaticMeshComponent> DoorLeafFore;

	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<UStaticMeshComponent> Slider;

	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<UStaticMeshComponent> Newspaper;

	/** Text stand-in for the slider (OCCUPIED / VACANT) while the slider meshes are missing. */
	UPROPERTY(VisibleAnywhere, Category = "Toilet")
	TObjectPtr<UTextRenderComponent> SliderText;

	UPROPERTY(EditDefaultsOnly, Category = "Toilet|Art")
	TSoftObjectPtr<UStaticMesh> ShellMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Toilet|Art")
	TSoftObjectPtr<UStaticMesh> LooMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Toilet|Art")
	TSoftObjectPtr<UStaticMesh> DoorLeafMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Toilet|Art")
	TSoftObjectPtr<UStaticMesh> DoorLeafForeMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Toilet|Art")
	TSoftObjectPtr<UStaticMesh> SliderVacantMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Toilet|Art")
	TSoftObjectPtr<UStaticMesh> SliderOccupiedMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Toilet|Art")
	TSoftObjectPtr<UStaticMesh> NewspaperMesh;

	/** The aft leaf's open yaw about DoorHinge (deg); the fore leaf folds back against it by -2x this. */
	UPROPERTY(EditAnywhere, Category = "Toilet", meta = (Units = "Degrees"))
	float DoorOpenYawDeg = -80.0f;

	/** Fallback hide spot and exit (shell space: +X to the nose, +Y outboard; pivot at the floor's inboard aft corner)
	 *  when the shell has no StowawaySpot / ExitPoint socket. */
	UPROPERTY(EditAnywhere, Category = "Toilet", meta = (MakeEditWidget = "true"))
	FVector FallbackHideSpot = FVector(45.0f, 45.0f, 0.0f);

	UPROPERTY(EditAnywhere, Category = "Toilet", meta = (MakeEditWidget = "true"))
	FVector FallbackExitPoint = FVector(45.0f, -60.0f, 0.0f);

	UPROPERTY(EditAnywhere, Category = "Toilet|Sound")
	TObjectPtr<USoundBase> RattleSound;

	UPROPERTY(EditAnywhere, Category = "Toilet|Sound")
	TObjectPtr<USoundBase> BurstSound;

private:

	UFUNCTION()
	void OnRep_NetState();

	/** Every machine: meshes from the soft art (idempotent). */
	void ApplyArt();

	/** Every machine: the door, the slider and the newspaper from the state (Tick adds the rattle and the bounce). */
	void ApplyState();

	/** Every machine: the leaves' yaw for this frame. */
	void PoseDoor(double ServerNow);

	/** Server: the rattle ended: burst open and let the stowaway out. */
	void Burst();

	FVector GetSocketOrFallback(FName Socket, const FVector& Fallback) const;

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FToiletCubicleNetState NetState;

	/** Server: the hidden stowaway. */
	TWeakObjectPtr<APassengerCharacter> Occupant;

	FTimerHandle BurstTimer;

	// Every machine: what was last played (seeded at BeginPlay so a late joiner hears nothing old)
	uint8 ShownRattleCount = 0;
	uint8 ShownBurstCount = 0;
	FVector DoorLeafBaseLocation = FVector::ZeroVector;
	FRotator DoorLeafBaseRotation = FRotator::ZeroRotator;
	bool bDoorBaseCaptured = false;
	bool bArtApplied = false;
	bool bWasAnimating = false;
};

/**
 *  Stage 8: the luggage rack hiding spot in the hold (Docs/Art/Brief_Stage8_Stowaway.md section 6). Place it on the rack
 *  floor at a back corner, +X toward the rack's open (aisle) side, inside the hold room (AEvaAirlock's volume): the
 *  stowaway stands here as SM_Stowaway_Case, a suitcase with legs and a MINE tag. Grab on it: it stands up, sheds
 *  SM_Stowaway_Case_Open (left here, lying open, until MissionStart) and runs. Replicated (the open case).
 */
UCLASS()
class TOTHEMOON_API AStowawayRackSpot : public AActor
{
	GENERATED_BODY()

public:

	AStowawayRackSpot();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: the case was shed (true at the reveal, false at MissionStart). */
	void SetCaseShed(bool bInShed);

	bool IsCaseShed() const { return bCaseShed; }

protected:

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Stowaway")
	TObjectPtr<USceneComponent> Root;

	/** The open case left behind (hidden until the reveal). Flat collision, no NavMesh effect, not grabbable. */
	UPROPERTY(VisibleAnywhere, Category = "Stowaway")
	TObjectPtr<UStaticMeshComponent> OpenCase;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<class UArrowComponent> Arrow;
#endif

	UPROPERTY(EditDefaultsOnly, Category = "Stowaway|Art")
	TSoftObjectPtr<UStaticMesh> OpenCaseMesh;

	/** Where the open case lies, from this spot (its pivot is the floor at the centre of its +X back bottom edge, the
	 *  hinge it tips back about). Check it in the rack: turn it (yaw 180) if it lies into the rack's back wall. */
	UPROPERTY(EditAnywhere, Category = "Stowaway|Art")
	FTransform OpenCaseOffset;

	/** The open case appears standing (pitch -90) and tips back flat over this long (every machine, cosmetic). */
	UPROPERTY(EditAnywhere, Category = "Stowaway|Art", meta = (ClampMin = "0", Units = "Seconds"))
	float OpenCaseTipSeconds = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Stowaway|Sound")
	TObjectPtr<USoundBase> StandUpSound;

	virtual void Tick(float DeltaSeconds) override;

private:

	/** Every machine: the open case's pose, Tip01 = 0 standing, 1 flat. */
	void PoseOpenCase(float Tip01);

	double TipStartTime = -1.0;

	UFUNCTION()
	void OnRep_CaseShed();

	void ApplyCase(bool bPlaySound);

	UPROPERTY(ReplicatedUsing = OnRep_CaseShed)
	bool bCaseShed = false;

	/** Server time of the shed (-1 = none): a late joiner more than RackShedFreshSeconds after it sees the case lying
	 *  flat, with no tip and no sound. Changes with bCaseShed, so both arrive together. */
	UPROPERTY(Replicated)
	double CaseShedServerTime = -1.0;
};
