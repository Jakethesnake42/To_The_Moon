// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RepairPhysicsComponent.generated.h"

class ACharacter;
class APatchPlateTool;
class ARepairTool;
class UGrabberComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogRepairPhysics, Log, All);

/**
 *  The physics side of the inside repairs (F5a/F5b, Docs/ShipFlightDamage_Plan.md F5.4 and F5.8; physics-netcode). PLACEHOLDER
 *  numbers for playtest. On UGameState's URepairPhysicsComponent (edit on the GameState Blueprint, or the defaults).
 */
USTRUCT(BlueprintType)
struct FRepairPhysicsTuning
{
	GENERATED_BODY()

	// ---- The patch plate seating (APatchPlateTool::SeatOnHole) ----

	/** The magnets pull the plate from where it was onto the hole, square, in this long (s; accelerating) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "0", ClampMax = "1", Units = "Seconds"))
	float SeatPullSeconds = 0.18f;

	/** ... then it slips crooked (the stuck 4-12 degrees) in this long (s). 0 = it lands crooked at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "0", ClampMax = "1", Units = "Seconds"))
	float SeatSettleSeconds = 0.12f;

	/** Held square or let go: the seated plate turns square or crooked in this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "0", ClampMax = "1", Units = "Seconds"))
	float SquareGlideSeconds = 0.1f;

	// ---- Knock-off (APatchPlateTool::KnockOff: a hit, a felt kick on a stuck plate) ----

	/** Off the wall into the cabin (cm/s) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate|Knock-off", meta = (ClampMin = "0"))
	float KnockOffOutCmS = 420.0f;

	/** ... plus up (cm/s, a flying arc, not a slide down the wall) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate|Knock-off")
	float KnockOffUpCmS = 120.0f;

	/** ... plus up to this sideways, random each time (cm/s) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate|Knock-off", meta = (ClampMin = "0"))
	float KnockOffSideCmS = 100.0f;

	/** ... tumbling about a random axis in its own plane (degrees/s; the crate's 720 cap applies). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate|Knock-off", meta = (ClampMin = "0"))
	float KnockOffSpinDegS = 540.0f;

	// ---- Hold it square with a grab (the brace) ----

	/** A player bracing a seated plate with their grab lets go when their eyes are further than this from it (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate|Brace", meta = (ClampMin = "50", Units = "Centimeters"))
	float BraceReachCm = 220.0f;

	/** ... for this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate|Brace", meta = (ClampMin = "0", Units = "Seconds"))
	float BraceSlipGraceSeconds = 0.3f;

	// ---- Extinguisher recoil (UToTheMoonCharacterMovementComponent; the speed is FShipRepairTuning::RecoilCmS) ----

	/** Crouched: the recoil times this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher", meta = (ClampMin = "0", ClampMax = "1"))
	float RecoilCrouchScale = 0.5f;

	/** A crew member standing right behind you (the brace, and the conga line): the recoil times this. Stacks with crouch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher", meta = (ClampMin = "0", ClampMax = "1"))
	float RecoilBraceScale = 0.5f;

	/** "Right behind you": the gap between the two capsules is at most this (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher", meta = (ClampMin = "0", Units = "Centimeters"))
	float RecoilBraceGapCm = 80.0f;

	/** ... within this angle of straight behind (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher", meta = (ClampMin = "1", ClampMax = "90"))
	float RecoilBraceConeDeg = 60.0f;

	// ---- Foam push (F5.8 Should) ----

	/** Loose bodies in the jet (FShipRepairTuning FoamRangeCm, FoamConeDeg) are pushed along it at this speed (cm/s) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher|Foam", meta = (ClampMin = "0"))
	float FoamPushCmS = 60.0f;

	/** ... the full speed up to this mass (kg), less above it (speed x this / mass) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher|Foam", meta = (ClampMin = "0.1", Units = "Kilograms"))
	float FoamFullPushMassKg = 10.0f;

	/** ... and not at all above this (kg): foam does not move the Heavy crate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher|Foam", meta = (ClampMin = "0.1", Units = "Kilograms"))
	float FoamMaxMassKg = 40.0f;

	/** Cap on bodies pushed per jet per frame (performance guard). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extinguisher|Foam", meta = (ClampMin = "1"))
	int32 FoamMaxBodies = 16;

	// ---- Tools out of the cargo door (in space) ----

	/** How often tool positions are checked against the AShipExteriorVolume boxes (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tools", meta = (ClampMin = "0.05", Units = "Seconds"))
	float ToolOverboardCheckSeconds = 0.25f;

	/** A tool that moved faster than this between checks was teleported (a reset, home, a used plate), not thrown (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tools", meta = (ClampMin = "100"))
	float ToolMaxHonestSpeedCmS = 3000.0f;
};

/**
 *  URepairPhysicsComponent (physics-netcode), on the game state next to gameplay-coder's UShipRepairComponent.
 *
 *  Server only (it ticks on the server):
 *  - Brace: a seated patch plate that someone keeps their grab on is held square (APatchPlateTool::SetGrabHoldsSquare);
 *    the grab is a brace (ACargoCrate::SetGrabKeepsLock: the plate stays locked, no hold spring). Walk away past
 *    BraceReachCm and it slips out of your hands, and the plate goes crooked again. Use-hold "Hold it square" still works.
 *  - Foam push: loose bodies in a spraying extinguisher's jet slide away along it (velocity level, light ones fastest).
 *  - Tools lost out of the cargo door: in space, a repair tool whose path crosses an AShipExteriorVolume is
 *    ARepairTool::MarkLost(Overboard) (billed by the tool). The cargo door check (ULaunchSequenceComponent) only follows
 *    cargo items; this follows the tools the same way.
 *  Any side (static): the plate's seat and knock-off numbers, and the extinguisher recoil the movement component predicts.
 */
UCLASS(ClassGroup = (Physics), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API URepairPhysicsComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	URepairPhysicsComponent();

	/** The component on the world's game state, or null. Any side. */
	static URepairPhysicsComponent* Get(const UObject* WorldContextObject);

	/** The world's tuning, or the defaults without the component. Any side. */
	static const FRepairPhysicsTuning& GetTuningFor(const UObject* WorldContextObject);

	const FRepairPhysicsTuning& GetTuning() const { return Tuning; }

	/** Server: the knock-off for a plate on a hole whose +X is Out: Requested if not zero, else off the wall, up and a bit
	 *  sideways (random). OutSpinDegS is the tumble to add. */
	static void MakePlateKnockOff(const UObject* WorldContextObject, const FVector& Out, const FVector& Requested,
		FVector& OutLinearCmS, FVector& OutSpinDegS);

	/** Locally controlled character (the owning client or the host, for a new move): the extinguisher recoil it feels now
	 *  (cm/s, world, horizontal; zero when not spraying). Spraying = an extinguisher with charge in hand and Use held on
	 *  this machine (the player's own input, so it starts and stops with no lag). Crouched and braced scale it. */
	static FVector ComputeExtinguisherRecoil(const ACharacter* Character, bool bCrouched);

	/** Any side: a crew member stands right behind Character, against Back (RecoilBraceGapCm, RecoilBraceConeDeg). */
	static bool IsBracedFromBehind(const ACharacter* Character, const FVector& Back);

	/** "RepairPhys | braces 1 | foam 3 (peak 7) | tools lost out of the door 0" for logs and the debug HUD. */
	FString GetDebugLine() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Physics")
	FRepairPhysicsTuning Tuning;

private:

	void ServerUpdatePlateBraces(float DeltaTime);
	void ServerUpdateFoamPush();
	void ServerUpdateToolOverboard();

	/** Server: per plate, the seated and held state last seen (a change sets the plate's grab-holds-square). */
	struct FPlateBraceSeen
	{
		bool bSeated = false;
		bool bHeld = false;
	};
	TMap<TWeakObjectPtr<APatchPlateTool>, FPlateBraceSeen> PlateBraceSeen;

	/** Server: how long each bracing grabber has been out of reach (s). */
	TMap<TWeakObjectPtr<UGrabberComponent>, float> BraceOutOfReachSeconds;

	/** Server: a tool followed for the door check (its centre and teleport count at the last check). */
	struct FToolDoorTrack
	{
		FVector LastLocation = FVector::ZeroVector;
		int32 LastResetCount = -1;
	};
	TMap<TWeakObjectPtr<ARepairTool>, FToolDoorTrack> ToolDoorTracks;
	double LastToolCheckTime = -1.0;
	bool bToolCheckActive = false;

	/** Server: counters for GetDebugLine. */
	int32 ActiveBraces = 0;
	int32 FoamPushedNow = 0;
	int32 FoamPushedPeak = 0;
	int32 ToolsLostOutOfDoor = 0;
};
