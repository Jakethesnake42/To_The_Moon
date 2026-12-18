// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvaToolBelt.generated.h"

class APawn;
class ARepairTool;
class UInstancedStaticMeshComponent;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FEvaJobPhysicsTuning;
struct FHitResult;

/**
 *  F6b tool lanyards (Docs/EVA_Plan.md "The outside jobs (F6b)", "F6b build split and interface"), physics-netcode.
 *  A default subobject on AToTheMoonCharacter ("EvaToolBelt"): the suit belt and the tools clipped to it.
 *
 *  - Server: a suited pawn that takes a lanyard tool (TTMEvaJobs::HasLanyard: mallet, rivet gun, scraper, pry bar,
 *    wrench) in hand clips it to its belt. Someone else suited taking it moves it to their belt; someone unsuited
 *    unclips it. Unclipped when it goes back on a hook (the tool board calls the bridge's UnclipToolLanyard), when the
 *    suit comes off, or when the tool is lost, used up or hidden.
 *  - Let go (nobody holds it): the cord is a 60 cm maximum-length tether from the belt clip to the tool's Lanyard socket,
 *    velocity level like the hose rule, with the belt's own speed, a little bounce, swing damping and a turn so the tool
 *    hangs from its cord. Outside it is weightless (UEvaJobPhysicsSubsystem), so it dangles round the belt and bonks the
 *    hull as you climb. The tool stays a normal replicated physics prop: grab it again to take it back.
 *  - Every machine runs the same pull on its own copy, so between server updates the copy stays on its cord. The owning
 *    client predicts its own dangle against its predicted belt and skips server updates within a small error plus speed
 *    x round trip (UGrabbableComponent::NoteLocalShove): no tug back a ping later.
 *  - Every machine: the drawn cord (SM_Tool_LanyardCoil segments, sagging by the slack) and the bonk (SFX_LanyardBonk
 *    01/02 from the tool's own contacts, at most every 0.4 s).
 *  Replicates only the list of clipped tools (a few object references, changed on clip and unclip).
 */
UCLASS(ClassGroup = (EVA), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UEvaToolBeltComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UEvaToolBeltComponent();

	/** The belt on a pawn, or null. */
	static UEvaToolBeltComponent* Get(const AActor* Pawn);

	/** Any side: the belt the tool is clipped to, or null. */
	static UEvaToolBeltComponent* FindBeltOf(const AActor* Tool);

	/** Any side: is this tool clipped to this belt? */
	bool IsClipped(const AActor* Tool) const;

	const TArray<TObjectPtr<ARepairTool>>& GetClippedTools() const { return Clipped; }

	/** Any side: where the cord leaves the belt (the suit's Clip_R socket, else the belt offset). */
	FVector GetBeltPointWorld() const;

	/** Any side: where the cord meets the tool (its Lanyard socket, else its pivot). */
	static FVector GetLanyardPointWorld(const AActor* Tool);

	/** Server: clip Tool to this belt (taking it off any other belt). False if full, not a tool, or not the server. */
	bool ServerClip(ARepairTool* Tool, const TCHAR* Why);

	/** Server: unclip Tool from this belt. False if it was not on it. */
	bool ServerUnclip(ARepairTool* Tool, const TCHAR* Why);

	/** Server: unclip everything (suit off, the pawn leaves). */
	void ServerUnclipAll(const TCHAR* Why);

	/** One line for the debug status ("belt: mallet 42 cm, scraper (in hand)"). */
	FString DescribeState() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The tools on this belt (server writes, every machine reads). */
	UPROPERTY(ReplicatedUsing = OnRep_Clipped)
	TArray<TObjectPtr<ARepairTool>> Clipped;

	UFUNCTION()
	void OnRep_Clipped();

	/** The cord segment (10 cm along +X, pivot at the start). Missing = no cord drawn. */
	UPROPERTY(EditAnywhere, Category = "Lanyard|Look")
	TSoftObjectPtr<UStaticMesh> CordMesh;

	/** Every machine: a clipped tool hit something (the bonk). */
	UFUNCTION()
	void OnToolHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:

	/** Server: clip, unclip and keep the list honest. */
	void ServerUpdateClips();

	/** Every machine: the cord pull on each clipped tool nobody holds (the server's is the real one). */
	void UpdateDangles(float DeltaTime);

	/** Every machine: the drawn cords. */
	void UpdateCords();

	/** Every machine: while the wearer holds something (a hull plate), their own dangling tools do not collide with it
	 *  (a mallet floating in front of the plate held it off its seat). Restored when they let go or the tool unclips. */
	void UpdateHeldIgnores();
	void RestoreHeldIgnores();

	/** Server: the wearer jumped (set down, a reset) or is aboard while a tool still trails outside (hauled in by the
	 *  reel): the tools come with them. True if Tool was moved. */
	bool ServerBringAlong(ARepairTool* Tool, const FVector& Anchor, const FVector& AnchorJump, bool bWearerAboard, double Now);

	/** Every machine: hit events on the clipped tools (bonks), and the subsystem's lanyard list. */
	void RefreshBindings();
	void UnbindAll();

	APawn* GetPawn() const;
	bool IsLocallyOwned() const;
	float GetRoundTripSeconds() const;

	/** The suit part carrying the belt socket (found lazily; refreshed while missing). */
	mutable TWeakObjectPtr<UStaticMeshComponent> BeltPart;
	mutable double NextBeltPartScanTime = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> CordInstances;

	bool bCordMeshTried = false;

	/** Tools whose hit event is bound here, and when each last bonked (world seconds). */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> BoundBodies;
	TMap<TWeakObjectPtr<const AActor>, double> LastBonkTime;

	TArray<FTransform> CordTransforms;

	/** Server: the belt point last tick (the wearer's jumps), and since when each tool has been outside the ship while
	 *  its wearer is aboard. */
	FVector LastAnchor = FVector::ZeroVector;
	bool bHasLastAnchor = false;

	/** Every machine: the belt speed the cords follow, smoothed (LanyardBeltSpeedSmoothingSeconds). */
	FVector SmoothedAnchorVelocity = FVector::ZeroVector;
	bool bHasSmoothedAnchorVelocity = false;

	/** A clipped tool's response to the held prop's channel, before UpdateHeldIgnores set it to Ignore. */
	struct FEvaBeltHeldIgnore
	{
		ECollisionChannel Channel = ECC_MAX;
		ECollisionResponse Previous = ECR_Block;
	};
	TMap<TWeakObjectPtr<UPrimitiveComponent>, FEvaBeltHeldIgnore> HeldIgnores;
	TMap<TWeakObjectPtr<const AActor>, double> TrailingSince;
};
