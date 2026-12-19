// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Repair/RepairTypes.h"
#include "RepairToolHome.generated.h"

class ARepairTool;
class UHoseTetherComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/** One hook on a tool home: which tool hangs there, and where (relative to the home; +X out of the wall). */
USTRUCT(BlueprintType)
struct FRepairToolHook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TSubclassOf<ARepairTool> ToolClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool Home", meta = (MakeEditWidget = "true"))
	FTransform Transform = FTransform::Identity;

	/** F5 art: the home's art socket for this hook (Home_Plate_1, Home_Welder, ...). With the art body it wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	FName Socket;

	/** F5 art: the tool's turn on the placeholder hook when the tool has its art (grip pivot, +X the working end) but
	 *  the home is still the placeholder box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	FRotator ArtRotation = FRotator::ZeroRotator;
};

/**
 *  A place tools hang (Docs/ShipFlightDamage_Plan.md F5.2): the repair locker and the extinguisher brackets; F6's
 *  airlock tool board extends it. Placed in the ship level, replicated.
 *  Server: spawns one tool per hook at BeginPlay, locked on its hook (a grab takes it off). ResetTools (MissionStart,
 *  through UShipRepairComponent) spawns a new one for any that is gone and sends the rest home.
 *  Placeholder body: a grey box (BasicShapes) and a label until the art lands. F5 art: ArtBodyMesh is looked up by name
 *  on every machine (OnConstruction and BeginPlay, before the tools spawn): the body at the actor's pivot (the art's wall
 *  frame, scale 1), the label hidden, and each hook on its art socket (FRepairToolHook::Socket).
 */
UCLASS(Abstract)
class TOTHEMOON_API ARepairToolHome : public AActor
{
	GENERATED_BODY()

public:

	ARepairToolHome();

	/** Server: tools spawned for every hook that has none; every tool home. */
	virtual void ResetTools(const TCHAR* Why);

	/** The tools on this home's hooks (server; null where a hook has none yet). */
	const TArray<TObjectPtr<ARepairTool>>& GetTools() const { return Tools; }

	/** Short tag for debug lines ("AFT", "FWD", "LOCKER"). */
	const FString& GetDebugTag() const { return DebugTag; }

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** Every machine: ArtBodyMesh on the body if it is imported (idempotent). */
	void ApplyHomeArt();

	/** Every machine: the art body just went on (the locker's reel and cable outlet). */
	virtual void OnHomeArtApplied() {}

	/** Where hook HookIndex holds Tool, world: the art socket, else the placeholder hook (turned by ArtRotation when
	 *  Tool has its art). */
	FTransform GetHookWorldTransform(int32 HookIndex, const ARepairTool* Tool) const;

	/** The F5 art body (SM_RepairLocker, SM_Tool_ExtinguisherBracket). */
	UPROPERTY(EditDefaultsOnly, Category = "Repair Tool Home|Art")
	TSoftObjectPtr<UStaticMesh> ArtBodyMesh;

	/** Every machine: the art body is on. */
	bool bBodyArt = false;

	/** Server: the tool for hook HookIndex was spawned (the locker tethers its welder). */
	virtual void OnToolSpawned(int32 HookIndex, ARepairTool* Tool) {}

	/** Server: spawn the tool for one hook. */
	ARepairTool* SpawnToolForHook(int32 HookIndex);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TObjectPtr<USceneComponent> Root;

	/** Placeholder body (collision on, so it is a wall you can see and bump). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TArray<FRepairToolHook> Hooks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	FString DebugTag;

	/** Server: one per hook. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ARepairTool>> Tools;
};

/**
 *  The repair locker (F5.2), "the repair kit": the cabin's port wall in the service bay by the cockpit door (cabin refit,
 *  Docs/ShipLayout_Plan.md 19.3; it was starboard mid-ship): 3 patch plates on a rack, the welder on a hook with its 9 m cable from
 *  the SHIP POWER outlet (a UHoseTetherComponent: the leash, the slip out of your hands past the end, the drawn cable),
 *  a roll of duct tape and a wrench.
 */
UCLASS()
class TOTHEMOON_API ARepairLocker : public ARepairToolHome
{
	GENERATED_BODY()

public:

	ARepairLocker();

	/** The locker whose cable holds Tool (any side, from the replicated tether), or null. */
	static ARepairLocker* FindCableFor(const AActor* Tool);

	/** Any side: the welder cable's straight-line length out (cm) and its full length; false with no welder on it. */
	bool GetCableLength(float& OutDistanceCm, float& OutMaxCm) const;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnToolSpawned(int32 HookIndex, ARepairTool* Tool) override;
	virtual void OnHomeArtApplied() override;

	/** Server: the cable yanked the welder out of a hand (or caught it at the end): the CableYank on every machine. */
	void HandleCableTautRelease(UHoseTetherComponent* Tether);

	/** The SHIP POWER outlet: the welder's cable. Its length comes from the repair tuning (WelderCableCm). On the art
	 *  locker it sits at the CableOutlet socket. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TObjectPtr<UHoseTetherComponent> WelderCable;

	/** The cable reel (SM_RepairLocker_Reel at the art's Reel socket; hidden on the placeholder). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Tool Home")
	TObjectPtr<UStaticMeshComponent> Reel;

	UPROPERTY(EditDefaultsOnly, Category = "Repair Tool Home|Art")
	TSoftObjectPtr<UStaticMesh> ReelMesh;

	FDelegateHandle TautReleaseHandle;
};

/** An extinguisher bracket (F5.8): one extinguisher, aft starboard wall and by the flight deck door. */
UCLASS()
class TOTHEMOON_API AExtinguisherBracket : public ARepairToolHome
{
	GENERATED_BODY()

public:

	AExtinguisherBracket();
};
