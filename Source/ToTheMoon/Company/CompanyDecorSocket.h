// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CompanyDecorSocket.generated.h"

class UStaticMeshComponent;
class USoundBase;

/**
 *  R2: where a cabin decor item sits aboard (Docs/RewardLoop_Plan.md "R2 build spec" 9, brief sections 3 and 4). Placed
 *  aboard (attached to the hull) with an ItemId: the cockpit's rear wall by the door for DECOR_LavaLamp, the left end of
 *  the pilot's glare shield for DECOR_Bobblehead. Spawns nothing and replicates nothing: every machine shows its decor
 *  while the replicated company's OwnedIds holds ItemId, so late joiners and every later run see it.
 *
 *  Local and cosmetic: the Fit-Out puff (NS_FitOutPuff, when imported) and the clatter (SFX_FitOutClatter) on a live
 *  change only, never on the first read; the lava lamp's blobs rise and sink; the bobblehead nods every 8 s and on
 *  appearing (off with ttm.ReducedMotion). No collision; not grabbable in R2.
 */
UCLASS()
class TOTHEMOON_API ACompanyDecorSocket : public AActor
{
	GENERATED_BODY()

public:

	ACompanyDecorSocket();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** The catalogue id this socket shows (DECOR_LavaLamp, DECOR_Bobblehead). */
	UPROPERTY(EditAnywhere, Category = "Decor")
	FName ItemId = TEXT("DECOR_LavaLamp");

	/** Editor only: show the item in the level while not owned, to place it. */
	UPROPERTY(EditAnywhere, Category = "Decor")
	bool bPreviewInEditor = true;

protected:

	virtual void BeginPlay() override;

	/** The meshes for ItemId (kit names, else an engine-cube stand-in). */
	void ApplyArt();

	void SetShown(bool bShow);

	UPROPERTY(VisibleAnywhere, Category = "Decor")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Decor")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	/** The bobblehead's head (at the body's Head socket). */
	UPROPERTY(VisibleAnywhere, Category = "Decor")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	/** The lava lamp's three blobs (at Blob_0..2). */
	UPROPERTY(VisibleAnywhere, Category = "Decor")
	TArray<TObjectPtr<UStaticMeshComponent>> BlobMeshes;

	/** Each blob's resting spot on the body (socket or stand-in) and its own cycle. */
	TArray<FTransform> BlobRest;
	TArray<float> BlobPeriod;
	TArray<float> BlobPhase;

	bool bSeeded = false;
	bool bShown = false;
	bool bBlobsOnBody = false;
	double NextNodTime = 0.0;
	double NodStart = -1.0;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ClatterSound;
};
