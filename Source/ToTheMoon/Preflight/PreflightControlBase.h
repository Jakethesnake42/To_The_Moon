// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "Preflight/PreflightShipPart.h"
#include "PreflightControlBase.generated.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 *  Base for the small fixed controls of the pre-flight checklist (check buttons, launch key, gyro toggle, door
 *  button and latch, cart clamp lever, fuel port, tie-down points). Pattern set here for stage 3:
 *   - Root, BaseMesh (fixed part), MovingMesh (cap, key, toggle arm or lever handle) and a UseZone box that blocks
 *     only the Visibility channel, so the Use trace finds the control whatever the meshes' collision is.
 *   - MovingMesh sits at its placed spot while IsMovingPartActive() is false, and at that spot plus
 *     MovingActiveOffset / MovingActiveRotation while it is true. Each machine applies this from replicated state.
 *   - PressedCount (server, replicated) counts players holding Use on it, like the Ready to Launch button. By default
 *     the moving part is active while pressed (a button cap sinks); levers and toggles override this with their state.
 *  Meshes: set them on the Blueprint (kit meshes from /Game/Art/FirstPlayable/Meshes/). Rotate the actor so the
 *  control faces out of its panel; the kit's controls are modelled facing +Z.
 */
UCLASS(Abstract)
class APreflightControlBase : public AActor, public IUseInteractable, public IPreflightShipPart
{
	GENERATED_BODY()

public:

	APreflightControlBase();

	// IUseInteractable (subclasses override prompt, hold, rules and completion)
	virtual FText GetUsePrompt() const override { return FText::GetEmpty(); }
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override {}

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Any side: should the moving part be in its active pose? Default: while someone holds Use on it. */
	virtual bool IsMovingPartActive() const { return PressedCount > 0; }

	/** Any side: puts the moving part where the state says. Subclasses call it from their OnReps. */
	void RefreshMovingPart();

	/** Any side: someone is holding Use on it (replicated). */
	bool IsPressed() const { return PressedCount > 0; }

	/** Any side: PressedCount changed (server when it happens, clients on replication). */
	virtual void OnPressedChanged() {}

	/** Server: tells User something about this control on their console and in the log (e.g. "[Ship] Unlatch first."). */
	static void TellUser(APlayerController* User, const FText& Message);

	/** True on the server (or standalone). */
	bool IsServer() const { return HasAuthority(); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<USceneComponent> Root;

	/** The fixed part (button base, toggle base, lever base, port). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	/** The part that moves (cap, key, toggle arm, lever handle). Leave its mesh empty if there is none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<UStaticMeshComponent> MovingMesh;

	/** Trace target for Use (blocks only the Visibility channel). Size and place it over the control on the Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control")
	TObjectPtr<UBoxComponent> UseZone;

	/** Moving part's offset in its parent's space while active (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	FVector MovingActiveOffset = FVector::ZeroVector;

	/** Moving part's extra rotation while active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control")
	FRotator MovingActiveRotation = FRotator::ZeroRotator;

private:

	UFUNCTION()
	void OnRep_PressedCount();

	/** Server: how many players are holding Use on this right now. */
	UPROPERTY(ReplicatedUsing = OnRep_PressedCount)
	uint8 PressedCount = 0;

	FVector MovingRestLocation = FVector::ZeroVector;
	FRotator MovingRestRotation = FRotator::ZeroRotator;
	bool bMovingRestRecorded = false;
};
