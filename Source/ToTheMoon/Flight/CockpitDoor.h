// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "Mission/MissionTypes.h"
#include "CockpitDoor.generated.h"

class UBoxComponent;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** The cockpit door's replicated state; the leaf position is worked out from it and the server clock on every machine. */
USTRUCT()
struct FCockpitDoorState
{
	GENERATED_BODY()

	/** Where the leaf is heading. */
	UPROPERTY()
	bool bOpen = true;

	/** Leaf position when the current move started (0 = shut, 1 = open). */
	UPROPERTY()
	float StartOpen01 = 1.0f;

	/** Server world time the current move started (0 travel seconds = a jump). */
	UPROPERTY()
	double MoveStartServerTime = 0.0;

	UPROPERTY()
	float MoveSeconds = 0.0f;

	/** This change plays no sound (the silent mission-start reset). */
	UPROPERTY()
	bool bSilent = false;

	/** Bumped on every change: the slide sound plays once per change on every machine (never for a late joiner's copy). */
	UPROPERTY()
	uint8 ChangeCount = 0;
};

/**
 *  The cockpit door (ship layout L3, Docs/ShipLayout_Plan.md section 2 "The cockpit door"; Docs/Art/ShipLayout_Brief.md
 *  section 15): a plain sliding crew door in bulkhead B, not a pressure door. Any player: Use opens or shuts it (0.6 s,
 *  kinematic like the cargo door leaf). Passengers never use it: shut, it blocks their way, and a passenger who stands
 *  at it knocks (the knock sound and a line). Open at mission start.
 *
 *  Server: FCockpitDoorState; refuses to shut on someone standing in the doorway; the knock (1 Hz check, a cooldown).
 *  Every machine: the leaf slides from the replicated state and the server clock (on the server it shoves loose props);
 *  the slide and knock sounds.
 *  Placing: the actor at bulkhead B's DoorLeaf socket (the leaf's shut pose: the opening's centre line, floor level, on
 *  the cabin face; +Y = the slide direction, starboard). Use it from either side: the leaf, or the pull box on the port
 *  jamb (reachable from the cockpit while the leaf is slid away on the cabin face).
 *  Mesh: /Game/Art/FirstPlayable/Meshes/SM_CockpitDoor_Leaf (soft; a plain box 104 x 5 x 204 until it is imported).
 *  Sounds: /Game/Audio/SFX/SFX_CockpitDoorSlide (else SFX_HoldDoorSlide), SFX_CockpitDoorKnock (silent until imported).
 */
UCLASS()
class TOTHEMOON_API ACockpitDoor : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	ACockpitDoor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IUseInteractable ----

	virtual FText GetUsePrompt() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// ---- Any side ----

	/** 0 = shut, 1 = open, from the replicated move and the server clock. */
	float GetOpen01() const;

	bool IsOpenOrOpening() const { return DoorState.bOpen; }
	bool IsFullyShut() const { return !DoorState.bOpen && GetOpen01() <= 0.0f; }

	/** Is someone (crew or passenger) standing in the doorway? */
	bool IsDoorwayBlocked() const;

	// ---- Server ----

	/** Opens or shuts the door (refused: shutting on someone in the doorway). */
	bool ServerSetOpen(bool bOpen, FText& OutRefusal, bool bInstant = false);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_DoorState();

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastKnock();

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cockpit Door")
	TObjectPtr<USceneComponent> Root;

	/** The sliding leaf (kinematic, blocks pawns and props, and the Use trace). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cockpit Door")
	TObjectPtr<UStaticMeshComponent> LeafMesh;

	/** The pull on the port jamb, through the wall: a Use target from both sides whatever the leaf does. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cockpit Door")
	TObjectPtr<UBoxComponent> JambUseZone;

	/** The doorway (no collision): someone standing here stops the door shutting; a passenger here knocks. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cockpit Door")
	TObjectPtr<UBoxComponent> DoorwayBox;

	// ---- Settings ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door|Art")
	TSoftObjectPtr<UStaticMesh> LeafMeshAsset;

	/** Where the leaf slides to when open, relative to its shut spot (cm; the brief: 105 starboard). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door")
	FVector OpenOffset = FVector(0.0f, 105.0f, 0.0f);

	/** Seconds for a full slide (the brief: 0.6 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door", meta = (ClampMin = "0", Units = "Seconds"))
	float SlideSeconds = 0.6f;

	/** State at mission start (the plan: open). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door")
	bool bStartsOpen = true;

	/** A passenger this close to the shut leaf (cm, flat, cabin side) knocks, at most once per KnockCooldownSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door", meta = (ClampMin = "30", Units = "Centimeters"))
	float KnockRadiusCm = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door", meta = (ClampMin = "1", Units = "Seconds"))
	float KnockCooldownSeconds = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door|Sound")
	TObjectPtr<USoundBase> SlideSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cockpit Door|Sound")
	TObjectPtr<USoundBase> KnockSound;

	UPROPERTY(ReplicatedUsing = OnRep_DoorState)
	FCockpitDoorState DoorState;

private:

	/** Any side: the leaf where the state says; ticks only while it moves. */
	void ApplyLeaf();

	/** Server: replicate and apply here (the slide sound on bSound). */
	void CommitState(bool bSound);

	/** Server, 1 Hz: a passenger at the shut door knocks. */
	void ServerCheckKnock();

	/** Any side: the leaf's art (OnConstruction, BeginPlay). */
	void ApplyLeafArt();

	/** Any side: the knock point (the brief's Knock socket, else the leaf's centre at 140 cm, cabin face). */
	FVector GetKnockLocation() const;

	FVector LeafShutLocation = FVector::ZeroVector;
	bool bLeafShutRecorded = false;
	int32 ShownChangeCount = -1;

	FTimerHandle KnockTimerHandle;
	double NextKnockTime = 0.0;
};
