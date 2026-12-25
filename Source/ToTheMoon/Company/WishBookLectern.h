// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "WishBookLectern.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USoundBase;

/**
 *  R2: Gibby's Wish Book lectern and its pneumatic tube on the Gate 3 deck (Docs/RewardLoop_Plan.md "R2 build spec" 4-6,
 *  brief sections 1 and 7). Place one per level, by the departure board. Usable only in the Hangar.
 *
 *  Use, per player (decided on the server; the prompt reads the replicated company):
 *  - A tap always opens the panel on that player's machine (ClientOpenWishBook): "Read Gibby's Wish Book".
 *  - An order is pending and it isn't yours: "Tap: read | Hold: countersign Zib's Lava lamp (400)". A 1 s hold
 *    (CountersignHoldSeconds) countersigns; letting go within LecternTapSeconds (0.4) reads [Claude, 25 Dec 2026].
 *  - It is yours: "Tap: read | Hold: cancel your order", the same split.
 *  The hold signs the order it started on: the requisition number is kept at the start and the server refuses another.
 *  Every machine (cosmetic): the capsule rides the tube's CapsulePath_* sockets (sorted by number) in 0.6 s on each
 *  TubeSerial change (an order, a countersign, a return), the thunk at the top; the till (2D) on each PaidSerial change.
 *  Both serials are seeded at the first read, so a late joiner hears nothing.
 */
UCLASS()
class TOTHEMOON_API AWishBookLectern : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AWishBookLectern();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Seconds the capsule takes up the tube (brief: 0.6). */
	UPROPERTY(EditAnywhere, Category = "Wish Book", meta = (ClampMin = "0.1", Units = "Seconds"))
	float CapsuleRideSeconds = 0.6f;

protected:

	virtual void BeginPlay() override;

	void ApplyArt();

	/** What a Use by User does now (any side, from replicated state). */
	enum class EUseMode : uint8 { Read, Countersign, CancelOwn };
	EUseMode GetUseModeFor(const APlayerController* User) const;

	UPROPERTY(VisibleAnywhere, Category = "Wish Book")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Wish Book")
	TObjectPtr<UStaticMeshComponent> LecternMesh;

	UPROPERTY(VisibleAnywhere, Category = "Wish Book")
	TObjectPtr<UStaticMeshComponent> BookMesh;

	/** At the lectern's transform; no collision. */
	UPROPERTY(VisibleAnywhere, Category = "Wish Book")
	TObjectPtr<UStaticMeshComponent> TubeMesh;

	UPROPERTY(VisibleAnywhere, Category = "Wish Book")
	TObjectPtr<UStaticMeshComponent> CapsuleMesh;

	/** What the Use trace hits (Visibility only), round the book. */
	UPROPERTY(VisibleAnywhere, Category = "Wish Book")
	TObjectPtr<UBoxComponent> UseZone;

	/** Server: each player's hold as it started: the mode (it decides the hold time, which must not change mid-hold), the
	 *  pending order's number (the one it signs or cancels) and the server time (a short one is a tap). */
	struct FLecternHold
	{
		EUseMode Mode = EUseMode::Read;
		int32 RequisitionNo = 0;
		double StartTime = 0.0;
	};
	TMap<TWeakObjectPtr<const APlayerController>, FLecternHold> HeldModes;

	/** The tube's path sockets in travel order (CapsulePath_0, _1, ... _17: UE lists them alphabetically). */
	TArray<FName> CapsulePath;

	/** Local: the serials last seen, the capsule ride's start (-1 = none). */
	bool bSerialsSeeded = false;
	int32 SeenTubeSerial = 0;
	int32 SeenPaidSerial = 0;
	double CapsuleRideStart = -1.0;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ThunkSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> TillSound;
};
