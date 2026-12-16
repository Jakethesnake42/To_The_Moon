// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "GibbyFizzDispenser.generated.h"

class APaperCup;
class UBoxComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  The Gibby Fizz dispenser in the galley nook (Docs/PassengerRuns_Plan.md, stage 12). Use (instant) pours a paper cup
 *  (APaperCup): into your hands once physics-netcode's give-to-hands API exists (UGrabberComponent::ServerGiveToHands,
 *  through a requires-bridge), until then onto the drip tray in front of you ("grab it"). Hands full, too many cups
 *  inside the ship, or still pouring: refused. Cups outside the ship are not counted and are cleared after
 *  LostCupClearSeconds unless someone holds them.
 *
 *  Server: spawns the cup, counts pours, clears lost cups. Every machine: the pour sound (replicated count, never on a late joiner's
 *  first copy).
 */
UCLASS()
class AGibbyFizzDispenser : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AGibbyFizzDispenser();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	// ---- IUseInteractable ----

	virtual FText GetUsePrompt() const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

protected:

	/** The cup poured (BP_PaperCup). Empty = the native placeholder cup. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dispenser")
	TSubclassOf<APaperCup> CupClass;

	/** No new cup while this many are about inside the ship (dropped, held, on trays). Cups outside the ship do not count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dispenser", meta = (ClampMin = "1"))
	int32 MaxCupsInPlay = 8;

	/** Server: a cup lying outside the ship (thrown out, lost overboard) this long is cleared. Held cups are never cleared. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dispenser", meta = (ClampMin = "0.5", Units = "Seconds"))
	float LostCupClearSeconds = 5.0f;

	/** Seconds between pours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dispenser", meta = (ClampMin = "0", Units = "Seconds"))
	float PourCooldownSeconds = 1.0f;

	/** Pour sound (every machine). Default /Game/Audio/SFX/SFX_FizzPour (placeholder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dispenser|Sound")
	TObjectPtr<USoundBase> PourSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispenser")
	TObjectPtr<USceneComponent> Root;

	/** The machine: SM_Galley_FizzDispenser (turned -90 so its front faces the actor's +X). Without a mesh the label
	 *  and the use zone show where it is. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispenser")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	/** Where a cup appears when the mesh has no CupSpawn socket (the socket wins: the drip tray centre). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispenser")
	TObjectPtr<USceneComponent> CupSpawnPoint;

	/** Trace target for Use (blocks only Visibility). Size it over the paddle on the Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispenser")
	TObjectPtr<UBoxComponent> UseZone;

	/** "GIBBY FIZZ" placeholder label (hide it once the mesh is in). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispenser")
	TObjectPtr<UTextRenderComponent> Label;

private:

	UFUNCTION()
	void OnRep_PourCount();

	/** Cups inside the ship (every cup when the level has no AShipInteriorVolume). */
	int32 CountCupsInPlay() const;

	/** Server, once a second: clears cups that have been outside the ship (and not held) for LostCupClearSeconds. */
	void SweepLostCups();

	/** Bumped at every pour (the sound plays when it changes). */
	UPROPERTY(ReplicatedUsing = OnRep_PourCount)
	uint8 PourCount = 0;

	uint8 ShownPourCount = 0;
	double LastPourTime = -1000.0;

	/** Server: when each cup outside the ship was first seen there. */
	TMap<TWeakObjectPtr<APaperCup>, double> CupOutsideSince;
	FTimerHandle LostCupTimerHandle;
};
