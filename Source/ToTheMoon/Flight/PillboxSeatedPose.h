// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "PillboxSeatedPose.generated.h"

/** The bones the seated pose bends (the UE5 mannequin's names by default). */
USTRUCT()
struct FPillboxSeatedPoseBones
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Pose") FName Pelvis = TEXT("pelvis");
	UPROPERTY(EditAnywhere, Category = "Pose") FName ThighLeft = TEXT("thigh_l");
	UPROPERTY(EditAnywhere, Category = "Pose") FName ThighRight = TEXT("thigh_r");
	UPROPERTY(EditAnywhere, Category = "Pose") FName CalfLeft = TEXT("calf_l");
	UPROPERTY(EditAnywhere, Category = "Pose") FName CalfRight = TEXT("calf_r");
	UPROPERTY(EditAnywhere, Category = "Pose") FName FootLeft = TEXT("foot_l");
	UPROPERTY(EditAnywhere, Category = "Pose") FName FootRight = TEXT("foot_r");
};

/** The seated pose's worker-thread copy: local bone transforms written over the reference pose. */
USTRUCT()
struct FPillboxSeatedPoseProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FPillboxSeatedPoseProxy() = default;
	explicit FPillboxSeatedPoseProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	/** Mesh bone index and its local transform. */
	TArray<TPair<int32, FTransform>> Overrides;
};

/**
 *  The Rock-Buster gunner's seated pose (Pillbox P1, editor round 2): a placeholder until an AnimBP sit exists. The crew
 *  body has no sitting animation, so this native anim instance is swapped onto the body mesh while it is seated in the
 *  bubble (APillboxGunnerSeat, every machine) and the body's own anim class is put back on every way out.
 *
 *  The pose is the mesh's reference pose (standing straight), with the thighs pitched forward and the shins hanging
 *  (the boots in the hatch well), and the root moved so the pelvis sits on a point the seat gives (the bubble's SeatPose
 *  socket) and turned so the body faces a yaw the seat gives (the bubble's). The pose moves the bones, never the mesh
 *  component or the capsule, so crouch, network smoothing and the cabin's volumes are left as they are.
 *
 *  Local and cosmetic on every machine; nothing replicates through it.
 */
UCLASS(Transient, NotBlueprintable)
class TOTHEMOON_API UPillboxSeatedAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	/** Game thread, each tick while seated: the pelvis's place and the facing (world), the leg angles (deg: the thighs'
	 *  pitch forward from hanging straight down; the shins' pitch forward from straight down, 0 = hanging). */
	void SetSeatedTarget(const FVector& PelvisWorld, float FacingYawDeg, float ThighPitchDeg, float ShinPitchDeg, const FPillboxSeatedPoseBones& Bones);

	/** False until the bones were found on this mesh (the pose is the plain reference pose then). */
	bool HasPose() const { return bHasPose; }

	/** Game thread: the bone overrides for the proxy. */
	const TArray<TPair<int32, FTransform>>& GetOverrides() const { return Overrides; }

protected:

	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:

	TArray<TPair<int32, FTransform>> Overrides;
	bool bHasPose = false;
	bool bWarnedBones = false;
};
