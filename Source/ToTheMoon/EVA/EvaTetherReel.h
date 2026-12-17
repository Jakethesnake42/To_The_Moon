// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "UObject/SoftObjectPtr.h"
#include "EvaTetherReel.generated.h"

class ACharacter;
class AEvaTetherClipPoint;
class AEvaSuitLocker;
class APlayerController;
class UAudioComponent;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UEvaTetherComponent;

/** The part of the reel a player is looking at. */
enum class ETTMEvaReelPart : uint8
{
	None,
	Crank,
	LockLever
};

/**
 *  A tether reel (F6a, Docs/EVA_Plan.md "The tether", "The airlock room"): a drum with a crank and a LOCK lever on the hold
 *  side of the inner door; its line runs through the wall to its D-ring (AEvaTetherClipPoint, beside the outer hatch).
 *  One line per reel (two reels on a two-suit ship).
 *
 *  Use (one actor, the part you look at): the crank is a continuous hold (reels the line in at CrankSpeedCmS while
 *  held, any number of players); the LOCK lever flips when Use is pressed (holding on does nothing more).
 *  Server: the lever, who is cranking, which character's line is out. Replicated: LOCK, cranking, the clipped character.
 *
 *  Placing (editor-operator): on the hold side of the airlock's inner door; set ClipPoint to its D-ring actor (placed in
 *  the airlock room beside the outer hatch). Without a ClipPoint the reel's own DRing marker is the D-ring.
 *
 *  Look (Art/FirstPlayable/README.md "EVA"): ReelNumber picks the body (1 = SM_TetherReel_Body_Aft on the locker's
 *  Reel_Aft socket, 2 = SM_TetherReel_Body on Reel_Fore; the two are mirror twins) and its number plate. The actor's pivot
 *  is the body's: the axle centre on the mount face, +X along the axle away from the locker, +Z up. The drum turns with
 *  the line out (107 cm a turn), the crank spins while cranked, the LOCK lever pitches +40 FREE / -40 LOCK, the LINE
 *  needle shows the line left. All from replicated state, on every machine. Until the meshes are imported the old
 *  placeholder (cylinder drum, cube lever, text label) is drawn.
 */
UCLASS()
class TOTHEMOON_API AEvaTetherReel : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AEvaTetherReel();

	// ---- Any side (replicated) ----

	bool IsLocked() const { return bLocked; }
	bool IsCranking() const { return CrankCount > 0; }

	/** Where the line leaves the wall (the D-ring), world. The tether's physics anchor. */
	FVector GetDRingLocation() const;

	/** Cosmetic: where the drawn cable and its hook start (the D-ring mesh's Ring socket), world. */
	FTransform GetCableStartTransform() const;

	/** 1 (the locker's aft end) or 2 (its fore end): which body and number plate the reel shows. */
	int32 GetReelNumber() const { return FMath::Clamp(ReelNumber, 1, 2); }

	AEvaTetherClipPoint* GetClipPoint() const { return ClipPoint; }

	/** Any side (BeginPlay): links a D-ring that names this reel, when ClipPoint was left empty. */
	void LinkClipPointIfUnset(AEvaTetherClipPoint* InClipPoint);

	/** The character whose tether is on this reel's line, or null. */
	ACharacter* GetClippedCharacter() const { return ClippedCharacter; }

	/** Which part a view ray picks (crank or lever), or None. */
	ETTMEvaReelPart PickPart(const FVector& ViewStart, const FVector& ViewDir) const;

	// ---- Server ----

	/** Server: flip the LOCK lever (also the debug EvaLock). */
	void SetLocked(bool bInLocked);

	/** Server (UEvaTetherComponent only): the character now on this line, or null. */
	void ServerSetClippedCharacter(ACharacter* Character);

	// ---- IUseInteractable ----

	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override {}

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Any side: puts the reel art on the parts (or leaves the placeholder when the body mesh is not imported). */
	void ApplyArt();

	/** Any side: moves the reel onto MountLocker's Reel_Aft (reel 1) or Reel_Fore (reel 2) socket, when both arts are in. */
	void SnapToMount();

	/** Every machine that draws: the ratchet and payout loops and the lever clack, from replicated state. */
	void UpdateSounds(float DeltaSeconds);

	UFUNCTION()
	void OnRep_ReelState();

	/** Every machine: the lever angle, the label, the drum spin. */
	void ApplyLook(float DeltaSeconds);

	/** The part User looks at (their view point). */
	ETTMEvaReelPart PickPartFor(const APlayerController* User) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<USceneComponent> Root;

	/** The reel body (art; its UCX box blocks). Empty until SM_TetherReel_Body(_Aft) is imported. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UStaticMeshComponent> Body;

	/** The drum (placeholder: a cylinder that blocks like the wall it hangs on; art: no collision, the body blocks). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UStaticMeshComponent> Drum;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UStaticMeshComponent> CrankMesh;

	/** Use boxes (Visibility only). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UBoxComponent> CrankZone;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UStaticMeshComponent> LeverMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UBoxComponent> LeverZone;

	/** The LINE dial needle and the number plate (art only). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UStaticMeshComponent> NeedleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UStaticMeshComponent> NumberPlate;

	/** The D-ring when no ClipPoint actor is set. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel", meta = (MakeEditWidget))
	TObjectPtr<USceneComponent> DRing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<UTextRenderComponent> Label;

	/** The D-ring this reel's line runs to (in the airlock room, beside the outer hatch). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<AEvaTetherClipPoint> ClipPoint;

	/** 1 = reel 1, the locker's aft end (SM_TetherReel_Body_Aft); 2 = reel 2, its fore end (SM_TetherReel_Body). Also the
	 *  number on the reel and on its D-ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel", meta = (ClampMin = "1", ClampMax = "2"))
	int32 ReelNumber = 1;

	/** Optional: the suit locker this reel hangs on. Set, the reel snaps to the locker art's Reel_Aft (ReelNumber 1) or
	 *  Reel_Fore (2) socket when placed and at BeginPlay (no snap while either art is missing). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Reel")
	TObjectPtr<AEvaSuitLocker> MountLocker;

	// ---- Art (soft defaults; Art/FirstPlayable/README.md "EVA") ----

	/** Reel 2's body (the locker's fore end). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> BodyForeMeshAsset;

	/** Reel 1's body (the locker's aft end), the mirror twin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> BodyAftMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> DrumMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> CrankMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> LeverMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> NeedleMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> Number1MeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Art")
	TSoftObjectPtr<UStaticMesh> Number2MeshAsset;

	// ---- Sound (Art/Audio/README.md F6a rows) ----

	/** SFX_ReelPayout plays while the line goes out faster than this (cm/s), at full volume from the second speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Sound", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float PayoutStartSpeedCmS = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reel|Sound", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float PayoutFullSpeedCmS = 150.0f;

	/** Kept loop components (stopped, never re-spawned per event). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RatchetAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> PayoutAudio;

	UPROPERTY(ReplicatedUsing = OnRep_ReelState)
	bool bLocked = false;

	UPROPERTY(ReplicatedUsing = OnRep_ReelState)
	uint8 CrankCount = 0;

	UPROPERTY(ReplicatedUsing = OnRep_ReelState)
	TObjectPtr<ACharacter> ClippedCharacter;

private:

	/** Server: players holding the crank. */
	TArray<TWeakObjectPtr<APlayerController>> Crankers;

	/** Every machine: the drum spin and lever angle shown. */
	float DrumAngleDeg = 0.0f;
	float LeverAngleDeg = 0.0f;

	/** Every machine, art look: the crank's spin and the line out the drum and needle show (smoothed). */
	float CrankAngleDeg = 0.0f;
	float ShownLineOutCm = 0.0f;

	/** Every machine: the lever state last heard (the clack plays on a change), the line out last tick and its rate. */
	bool bHeardLocked = false;
	bool bHeardLockedValid = false;
	float SoundLineOutCm = -1.0f;
	float PayoutRateCmS = 0.0f;

	/** The body art is on: the parts sit on the body's sockets (relative to the actor root). */
	bool bArtLook = false;
	FTransform CrankSocket = FTransform::Identity;
	FTransform LeverSocket = FTransform::Identity;
	FTransform NeedleSocket = FTransform::Identity;
};

/**
 *  The D-ring clip point of a tether reel (F6a), in the airlock room beside the outer hatch. Hold Use ClipHoldSeconds
 *  (1 s) to clip your suit on to its reel's line, or to unclip. Clipping on needs a suit and a free line.
 *  Server: the hold. Replicated but dormant (nothing of its own: the reel and the tether replicate the state).
 */
UCLASS()
class TOTHEMOON_API AEvaTetherClipPoint : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AEvaTetherClipPoint();

	AEvaTetherReel* GetReel() const { return Reel; }

	/** Any side (BeginPlay): links the reel that names this D-ring, when Reel was left empty. */
	void LinkReelIfUnset(AEvaTetherReel* InReel);

	/** Cosmetic: the D-ring mesh's Ring socket (the hook seat, +X down), or the actor's own transform without the art. */
	FTransform GetRingTransform() const;

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

protected:

	virtual void BeginPlay() override;

	/** Any side: SM_Airlock_DRing and its reel's number plate (or the placeholder until they are imported). */
	void ApplyArt();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "D-ring")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "D-ring")
	TObjectPtr<UStaticMeshComponent> RingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "D-ring")
	TObjectPtr<UBoxComponent> UseZone;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "D-ring")
	TObjectPtr<UTextRenderComponent> Label;

	/** The number plate on the ring's Number socket (art only): its reel's number. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "D-ring")
	TObjectPtr<UStaticMeshComponent> NumberPlate;

	/** The reel whose line ends here. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "D-ring")
	TObjectPtr<AEvaTetherReel> Reel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "D-ring|Art")
	TSoftObjectPtr<UStaticMesh> RingMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "D-ring|Art")
	TSoftObjectPtr<UStaticMesh> Number1MeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "D-ring|Art")
	TSoftObjectPtr<UStaticMesh> Number2MeshAsset;

private:

	/** The ring art is on. */
	bool bArtLook = false;
};
