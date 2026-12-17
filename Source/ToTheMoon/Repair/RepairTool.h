// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Physics/CargoCrate.h"
#include "Repair/RepairTypes.h"
#include "Cargo/UseInteractable.h"
#include "RepairTool.generated.h"

class APawn;
class APlayerController;
class UAudioComponent;
class UGrabbableComponent;
class UStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMesh;

/**
 *  Base of every repair tool (Docs/ShipFlightDamage_Plan.md F5.2): an ordinary grabbable physics prop (ACargoCrate: grab,
 *  carry, drop, throw, kicked by rocks, pulled by a leak) with a kind, a home hook, uses or charge, and a lost value.
 *  F6's outside tools and lanyards extend it; the wrench is the same class inside and out.
 *
 *  Server: on its hook the tool is secured and a grab takes it off (the nozzle's holster rule). Let go within
 *  SnapHomeDistanceCm of the hook, it goes back on. ReturnHome / Refill / MarkLost / SetUsedUp are server calls; the tool's
 *  home (ARepairToolHome: the locker, the extinguisher brackets) spawns it and replaces it at MissionStart when it is gone.
 *  Every machine: Charge, MaxCharge, bUsedUp and bLost replicate (the gauge needle, the held-tool strip, a used plate
 *  hidden). Art (F5 art pass): ArtMesh (SM_Tool_*) is looked up by name and replaces the BasicShapes placeholder on every
 *  machine when it is imported (OnConstruction and BeginPlay): scale 1, the pivot at the grip, +X the working direction
 *  (the aim axis follows), the art's sockets (Tip, CablePoint, Nozzle, Gauge, Needle, Bead_n). Missing: the placeholder
 *  and its offsets stay. A Blueprint child's own (non-BasicShapes) mesh is kept and treated as art.
 */
UCLASS(Abstract)
class TOTHEMOON_API ARepairTool : public ACargoCrate
{
	GENERATED_BODY()

public:

	ARepairTool();

	UFUNCTION(BlueprintPure, Category = "Repair Tool")
	ERepairToolKind GetToolKind() const { return ToolKind; }

	/** Uses or seconds left (extinguisher seconds, tape uses); MaxCharge 0 = the tool has no charge (welder, wrench). */
	UFUNCTION(BlueprintPure, Category = "Repair Tool")
	float GetCharge() const { return Charge; }

	UFUNCTION(BlueprintPure, Category = "Repair Tool")
	float GetMaxCharge() const { return MaxCharge; }

	/** Used up (a welded plate): hidden, no collision, back at MissionStart. */
	UFUNCTION(BlueprintPure, Category = "Repair Tool")
	bool IsUsedUp() const { return bUsedUp; }

	/** Lost (overboard, F5c): hidden, no collision; the home replaces it at MissionStart. */
	UFUNCTION(BlueprintPure, Category = "Repair Tool")
	bool IsLost() const { return bLost; }

	/** On its hook (secured at the home transform). */
	UFUNCTION(BlueprintPure, Category = "Repair Tool")
	bool IsOnHook() const;

	/** The player pawn holding it (the first holder), or null. Any side (replicated holders). */
	APawn* GetHolderPawn() const;

	/** The repair tool Pawn holds, or null. Any side. */
	static ARepairTool* GetHeldTool(const APawn* Pawn);

	/** The tool Pawn holds if it is of Kind, or null. Any side. */
	static ARepairTool* GetHeldToolOfKind(const APawn* Pawn, ERepairToolKind Kind);

	// ---- Server ----

	/** Server: the hook it belongs on (set by its home when it spawns it). */
	void SetHome(AActor* InHome, const FTransform& InHomeTransform);

	AActor* GetHome() const { return Home.Get(); }
	const FTransform& GetHomeTransform() const { return HomeTransform; }

	/** Server: out of any hands and onto its hook (locked; a grab takes it off). Clears used-up and lost. */
	virtual void ReturnHome(const TCHAR* Why);

	/** Server: full again (MissionStart). */
	virtual void Refill();

	/** Server: spend Amount of the charge (clamped at 0). Returns what is left. */
	float SpendCharge(float Amount);

	/** Server: used up (a welded plate) or back (false). */
	void SetUsedUp(bool bInUsedUp, const TCHAR* Why);

	/** Server (F5c, lost through a hole or the door; or left on the dock at lift-off): gone for this run, the home
	 *  replaces it at MissionStart. Billed at its lost value in Cargo losses while a mission runs (Docs/Economy.md "F5"):
	 *  "Lost overboard: <tool>" or "Left on the dock at launch: <tool>". Not manifest cargo: never blocks EXEMPLARY. */
	void MarkLost(const TCHAR* Why, ERepairToolLoss Loss = ERepairToolLoss::Overboard);

	/** Server: what losing it costs (the repair tuning's lost value for its kind). */
	int32 GetLostValue() const;

	/** One line for RepairStatus: "Welder: held by Mulli", "Extinguisher: on its hook, 9.5 s". */
	FString DescribeForStatus() const;

	/** Any side: the art mesh is on (not the BasicShapes placeholder). */
	bool UsesArtMesh() const { return bUsesArtMesh; }

	/** Any side: Mesh is one of the engine's BasicShapes (a placeholder). */
	static bool IsPlaceholderMesh(const UStaticMesh* Mesh);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Constructor helper: the placeholder mesh (BasicShapes) scaled to the tool's size, CCD on for small tools. */
	void SetPlaceholderMesh(UStaticMesh* Mesh, const FVector& Scale);

	/** Every machine: ArtMesh in place of the placeholder if it is imported (idempotent; OnConstruction and BeginPlay). */
	void ApplyToolArt();

	/** Every machine: the art mesh just went on (attach needles, swap beads, drop placeholder offsets). */
	virtual void OnToolArtApplied() {}

	/** Every machine: Charge changed (replicated, or set on the server): needles, the tape roll's siblings. */
	virtual void OnChargeChanged() {}

	UFUNCTION()
	void OnRep_Charge();

	/** A visual-only part on the tool's mesh at Socket (no collision, no physics), hidden until shown. */
	UStaticMeshComponent* MakeToolPart(const TCHAR* Name);

	/** Every machine: Part shows Mesh at CrateMesh's Socket (hidden when the mesh or the socket is missing). */
	void PlaceToolPart(UStaticMeshComponent* Part, const TSoftObjectPtr<UStaticMesh>& Mesh, FName Socket);

	/** The F5 art mesh (/Game/Art/FirstPlayable/Meshes/SM_Tool_*), looked up by name; missing = the placeholder stays. */
	UPROPERTY(EditDefaultsOnly, Category = "Repair Tool|Art")
	TSoftObjectPtr<UStaticMesh> ArtMesh;

	/** The aim the art mesh is carried with (+X along the view, +Z up), in place of the placeholder's HeldAimAxis. */
	UPROPERTY(EditDefaultsOnly, Category = "Repair Tool|Art")
	FVector ArtAimAxis = FVector(1.0f, 0.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Repair Tool|Art")
	FVector ArtAimUp = FVector(0.0f, 0.0f, 1.0f);

	/** Every machine: the art mesh is on. */
	bool bUsesArtMesh = false;

	/** Server: holders changed (a grab or a let-go). The base snaps a tool let go near its hook back onto it. */
	UFUNCTION()
	virtual void HandleToolHoldersChanged(UGrabbableComponent* InGrabbable);

	/** Every machine: show or hide from bUsedUp / bLost. */
	void ApplyHiddenState();

	UFUNCTION()
	void OnRep_HiddenState();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Repair Tool")
	ERepairToolKind ToolKind = ERepairToolKind::Wrench;

	/** Let go within this distance of its hook (cm), it snaps back on (F5.2 Should). 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool", meta = (ClampMin = "0", Units = "Centimeters"))
	float SnapHomeDistanceCm = 30.0f;

	/** The prop points this local axis along the holder's view while carried (nozzle, torch tip, plate face). Zero = no
	 *  aim (carried upright). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Repair Tool")
	FVector HeldAimAxis = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Repair Tool")
	FVector HeldAimUp = FVector(0.0f, 0.0f, 1.0f);

	UPROPERTY(ReplicatedUsing = OnRep_Charge, BlueprintReadOnly, Category = "Repair Tool")
	float Charge = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Repair Tool")
	float MaxCharge = 0.0f;

	UPROPERTY(ReplicatedUsing = OnRep_HiddenState)
	bool bUsedUp = false;

	UPROPERTY(ReplicatedUsing = OnRep_HiddenState)
	bool bLost = false;

	/** Server: the hook. */
	TWeakObjectPtr<AActor> Home;
	FTransform HomeTransform = FTransform::Identity;
	bool bHasHome = false;
};

/** The welder, "Spark-O-Matic Jr." (F5.4): 3 kg, a 45 cm torch, tip along the view, on a 9 m cable from the locker's
 *  SHIP POWER outlet (the locker's UHoseTetherComponent). Unlimited uses. Hold Use on a seated plate to weld it.
 *  F5.3: with nothing to weld under the crosshair, the held welder is its own Use target (the player controller's use
 *  trace falls back to it): a harmless shower of sparks at its Tip socket while Use is held. Server: bSparking;
 *  every machine: NS_WeldArc at Tip (cosmetic). */
UCLASS()
class TOTHEMOON_API AWelderTool : public ARepairTool, public IUseInteractable
{
	GENERATED_BODY()

public:

	AWelderTool();

	/** Where the locker's cable plugs into the placeholder welder (its root space, mesh units: the cylinder's back end).
	 *  The real mesh carries a "CablePoint" socket instead (ARepairLocker sets this as the cable's fallback offset). */
	static FVector GetPlaceholderCableEnd();

	// IUseInteractable (self-use while held: sparks, nothing else)
	virtual FText GetUsePrompt() const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override {}

	/** Server (UShipRepairComponent, every tick): someone welds a plate with this welder (the buzz at its Tip). */
	void SetWelding(bool bInWelding);

	/** Any side: welding a plate right now (replicated). */
	bool IsWelding() const { return bWelding; }

	/** Any side: the torch tip, world (the art's Tip socket, else the placeholder cylinder's +Z end). */
	FVector GetTipWorldLocation() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnToolArtApplied() override;

	/** The CABLE dial needle (SM_Tool_Welder_Needle at the art's Needle socket): slack left on the 9 m cable. */
	UPROPERTY(VisibleAnywhere, Category = "Welder")
	TObjectPtr<UStaticMeshComponent> Needle;

	UPROPERTY(EditDefaultsOnly, Category = "Welder")
	TSoftObjectPtr<UStaticMesh> NeedleMesh;

	UPROPERTY(Replicated)
	bool bWelding = false;

	/** Every machine: the arc buzz loop, and when the next crackle pops (world seconds). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BuzzLoop;

	double NextCrackleTime = 0.0;
	float ShownNeedleYaw = 1000.0f;

	/** The arc and spark shower (the brief's NS_WeldArc at the Tip socket). Missing: nothing shows. */
	UPROPERTY(EditAnywhere, Category = "Welder")
	TSoftObjectPtr<UNiagaraSystem> SparksSystem;

	UPROPERTY(ReplicatedUsing = OnRep_Sparking)
	bool bSparking = false;

	UFUNCTION()
	void OnRep_Sparking();

	/** Every machine: start or stop the sparks. */
	void ShowSparks(bool bOn);

	/** Server: the controller holding Use on it. */
	TWeakObjectPtr<APlayerController> SparkerPC;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SparksFx;
};

/** Duct tape, "Gibby-Grip" (F5.5): 4 tapings a roll. The taping job is stage F5d; F5a carries it. */
UCLASS()
class TOTHEMOON_API ADuctTapeTool : public ARepairTool
{
	GENERATED_BODY()

public:

	ADuctTapeTool();

	virtual void Refill() override;

protected:

	virtual void OnToolArtApplied() override;
	virtual void OnChargeChanged() override;

	/** The art siblings shown over the full roll (its collision stays): _Low at 1 taping left, _Empty at 0. */
	UPROPERTY(VisibleAnywhere, Category = "Repair Tool")
	TObjectPtr<UStaticMeshComponent> RollLook;

	UPROPERTY(EditDefaultsOnly, Category = "Repair Tool|Art")
	TSoftObjectPtr<UStaticMesh> LowRollMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Repair Tool|Art")
	TSoftObjectPtr<UStaticMesh> EmptyRollMesh;

public:

	/** Tapings in a full roll. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Tool", meta = (ClampMin = "1"))
	int32 TapingsPerRoll = 4;
};

/** The wrench (F5.6, F5.7; F6's tool board has a second one): 1 kg, chunky. Its jobs (fuse, rail) are stage F5d. */
UCLASS()
class TOTHEMOON_API AWrenchTool : public ARepairTool
{
	GENERATED_BODY()

public:

	AWrenchTool();
};
