// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RecoveryTugVisual.generated.h"

class ACharacter;
class USoundBase;
class UStaticMeshComponent;
class UOutsideStateComponent;

/**
 *  Gopher Recovery Tug #7, seen (Docs/Art/EVA_Brief.md section 21, Docs/Art/Brief_Stage11_Blowout.md section 6): a
 *  cosmetic SM_RecoveryTug that flies in from aft over the tug's wait, swings its net round the floater (the Net socket on
 *  them), plays SFX_TugScoop and hides them at the swing, then leaves as they reappear inside. If they are rescued first,
 *  it turns away, disappointed.
 *
 *  Every machine spawns its own from the replicated outside state (UOutsideStateComponent::UpdateTugVisual): never
 *  replicated, no collision, no gameplay. The pickup itself stays the server's teleport. Crew and passengers alike.
 */
UCLASS(NotPlaceable, Transient)
class ARecoveryTugVisual : public AActor
{
	GENERATED_BODY()

public:

	ARecoveryTugVisual();

	/** Every machine: spawns the tug for Outside's floater, arriving at ArriveServerTime after a WaitSeconds approach
	 *  (a late joiner sees it part way). Null when the mesh is not imported or the world cannot spawn. */
	static ARecoveryTugVisual* SpawnFor(UOutsideStateComponent* Outside, double ArriveServerTime, float WaitSeconds);

	/** The tug state ended (the pickup or a rescue, from the replicated state): before the swing = turned back
	 *  (disappointed), else the scoop is done and it leaves. The floater shows again either way. */
	void EndTug();

	/** The floater's own component is going away: show them again and go. */
	void Abandon();

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tug")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ScoopSound;

private:

	enum class ETugVisualPhase : uint8 { Approach, Leaving, TurningBack };

	double GetServerNow() const;
	bool ComputeScoopPose(FVector& OutLocation, FRotator& OutRotation) const;
	void SetFloaterHidden(bool bHide);
	void StartLeaving(ETugVisualPhase How);
	void UpdatePose();

	TWeakObjectPtr<UOutsideStateComponent> Outside;
	TWeakObjectPtr<ACharacter> Floater;

	double CallServerTime = 0.0;
	double ArriveServerTime = 0.0;

	/** The Net socket in the tug's own frame, and the way out of the ship (the rear door's outward normal, level). */
	FVector NetLocal = FVector(323.8f, 0.0f, 96.5f);
	FVector Aft = FVector(0.0f, 1.0f, 0.0f);
	/** Which side the approach curve bows to (+1 / -1, picked from the floater so every machine agrees). */
	float CurveSide = 1.0f;

	ETugVisualPhase Phase = ETugVisualPhase::Approach;
	FVector LeaveStartLocation = FVector::ZeroVector;
	FRotator LeaveStartRotation = FRotator::ZeroRotator;
	double LeaveStartWorldTime = 0.0;

	/** Where the swing happened (the floater teleports inside after it: the tug finishes its swing where it caught them). */
	FVector CaughtScoop = FVector::ZeroVector;
	FRotator CaughtFacing = FRotator::ZeroRotator;
	FVector CaughtPivot = FVector::ZeroVector;

	bool bScooped = false;
	bool bFloaterHidden = false;
};
