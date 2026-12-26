// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "Preflight/PreflightShipPart.h"
#include "PassengerSeat.generated.h"

class APassengerCharacter;
class UBoxComponent;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/** The belt, replicated as one struct so the click plays once per change on every machine. */
USTRUCT()
struct FPassengerSeatBeltState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bBelted = false;

	/** Bumped at every buckle or unbuckle (the sound plays when it changes, never on a late joiner's first copy). */
	UPROPERTY()
	uint8 ChangeCount = 0;
};

/** The call button lamp over the seat (stage 12), replicated as one struct so the ding plays once per press. */
USTRUCT()
struct FPassengerSeatCallState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bLampOn = false;

	/** Bumped when the lamp comes on (the ding plays when it changes, never on a late joiner's first copy). */
	UPROPERTY()
	uint8 PressCount = 0;
};

/**
 *  A cabin seat (Docs/PassengerRuns_Plan.md, stage 7). Passengers sit here (their own seat by ticket, or any free one
 *  when let go or put down within 150 cm). Use (hold 1 s) buckles or unbuckles the seated passenger; Use on a seated
 *  passenger is redirected here. Reports SEAT BELTS to the pre-flight checklist on Passenger and Mixed runs (true =
 *  every passenger aboard is seated and belted).
 *
 *  Server: occupant and belt. Every machine: the replicated occupant, belt and click.
 *  R3: every machine shows the Deluxe Padded Seats cushions (CushionMesh: SM_Cabin_Seat_Tufted, else
 *  SM_Cabin_Seat_Padded; same pivot as the seat) while UPG_PaddedSeats is owned, with a Fit-Out ripple seat by seat on a
 *  live fit. The mood effect is APassengerCharacter::AddMood's (server).
 */
UCLASS()
class APassengerSeat : public AActor, public IUseInteractable, public IPreflightShipPart
{
	GENERATED_BODY()

public:

	APassengerSeat();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Any side: the padded cushions are drawn (fitted and imported). */
	bool IsCushionShown() const;

	// ---- IUseInteractable ----

	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override { return BuckleHoldSeconds; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// ---- IPreflightShipPart ----

	virtual void ResetForNewMission() override;
	virtual bool GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const override;
	virtual void DebugMakeTrue(TArray<FString>& OutLines) override;

	// ---- Any side ----

	/** The seat with this id in the level (1A..3B), or null. */
	static APassengerSeat* FindById(const UObject* WorldContextObject, FName InSeatId);

	/** Every seat in the level, sorted by id. */
	static void GetAllSeats(const UObject* WorldContextObject, TArray<APassengerSeat*>& OutSeats);

	/** The free seat nearest to Location within RadiusCm (2D), or null. Exclude: a seat to skip. */
	static APassengerSeat* FindFreeSeatNear(const UObject* WorldContextObject, const FVector& Location, float RadiusCm, const APassengerSeat* Exclude = nullptr);

	FName GetSeatId() const { return SeatId; }
	APassengerCharacter* GetOccupant() const { return Occupant; }
	bool IsFree() const { return Occupant == nullptr; }
	bool IsBelted() const { return Occupant != nullptr && BeltState.bBelted; }

	/** Where a seated passenger's capsule centre goes. */
	FTransform GetSitTransform() const;

	/** Where a passenger stands up to (in front of the seat). */
	FVector GetStandLocation() const;

	// ---- Server (UPassengerManifestComponent) ----

	/** Sets or clears the occupant; a new occupant (or none) always starts unbelted. */
	void SetOccupant(APassengerCharacter* NewOccupant);

	/** Buckles or unbuckles the occupant (no occupant: always unbelted). Plays the click. */
	void SetBelted(bool bNewBelted);

	/** Stage 12: the call button lamp (a Stretch want nobody answered). On = lamp lit and a ding on every machine. */
	void SetCallLamp(bool bOn);

	bool IsCallLampOn() const { return CallState.bLampOn; }

protected:

	/** Seat id printed on the ticket (1A..3B). Unique per level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	FName SeatId = TEXT("1A");

	/** Hold Use this long to buckle or unbuckle (s). PLACEHOLDER (game-designer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat", meta = (ClampMin = "0", Units = "Seconds"))
	float BuckleHoldSeconds = 1.0f;

	/** Standing up: the passenger is put this far in front of the sit point (seat space, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	FVector StandOffset = FVector(70.0f, 0.0f, 0.0f);

	/** Buckle click (every machine). Optional; no belt WAV exists yet (Art/Audio/README.md). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Sound")
	TObjectPtr<USoundBase> BuckleSound;

	/** Unbuckle click (every machine). Optional; falls back to BuckleSound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Sound")
	TObjectPtr<USoundBase> UnbuckleSound;

	/** The call button ding (every machine). Default /Game/Audio/SFX/SFX_FullDing (placeholder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Sound")
	TObjectPtr<USoundBase> CallDingSound;

	/** Call lamp meshes (default SM_Cabin_Seat_CallLampOff / _On: a diamond lens on a stalk over the seat back, same
	 *  pivot as the seat). Off empty = nothing shown while off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Call Lamp")
	TObjectPtr<UStaticMesh> CallLampOffMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Call Lamp")
	TObjectPtr<UStaticMesh> CallLampOnMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<USceneComponent> Root;

	/** The seat model (art kit). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> SeatMesh;

	/** Belt straps hanging open, with the dark belt lamp (SM_Cabin_Seat_BeltOpen, same pivot as the seat; attached to
	 *  SeatMesh). Shown while nobody is belted in, on every machine. Optional: clear its mesh to hide it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> BeltOpenMesh;

	/** Belt across the lap, with the lit belt lamp (SM_Cabin_Seat_BeltBuckled). Shown while the occupant is belted. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> BeltBuckledMesh;

	/** Where a seated passenger's capsule centre sits (move it to fit the seat model). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<USceneComponent> SitPoint;

	/** Blocks the Use trace (Visibility) over the seat. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UBoxComponent> UseZone;

	/** The call lamp (attached to SeatMesh at zero offset). Shows CallLampOnMesh / CallLampOffMesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> CallLamp;

	/** R3: the padded cushions (attached to SeatMesh at zero offset, like the belts). Hidden until fitted. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> CushionMesh;

	/** "1A" on the seat back. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UTextRenderComponent> SeatLabel;

private:

	UFUNCTION()
	void OnRep_Occupant();

	UFUNCTION()
	void OnRep_BeltState();

	UFUNCTION()
	void OnRep_CallState();

	/** Any side: the call lamp mesh from the replicated state. */
	void RefreshCallLamp();

	void PlayBeltSound(bool bBelted) const;

	/** Any side: the open or the buckled belt mesh, from the replicated occupant and belt. */
	void RefreshBeltMeshes();

	UPROPERTY(ReplicatedUsing = OnRep_Occupant)
	TObjectPtr<APassengerCharacter> Occupant;

	UPROPERTY(ReplicatedUsing = OnRep_BeltState)
	FPassengerSeatBeltState BeltState;

	/** Last ChangeCount this machine played a click for (seeded at BeginPlay: initial values never fire OnRep). */
	int32 ShownBeltChange = -1;

	UPROPERTY(ReplicatedUsing = OnRep_CallState)
	FPassengerSeatCallState CallState;

	int32 ShownCallPress = -1;

	/** R3: UUpgradeFitSubsystem told us the padded seats were fitted or removed. */
	void HandleUpgradeFit(FName ItemId, bool bOwned, bool bLive);
	FDelegateHandle UpgradeFitHandle;
	FTimerHandle FitPuffHandle;
};
