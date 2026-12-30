// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxSeatedPose.h"
#include "AnimationRuntime.h"
#include "Animation/AnimNodeBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "GameFramework/Actor.h"
#include "ReferenceSkeleton.h"

DEFINE_LOG_CATEGORY_STATIC(LogPillboxSeatedPose, Log, All);

void FPillboxSeatedPoseProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UPillboxSeatedAnimInstance* Seated = Cast<UPillboxSeatedAnimInstance>(InAnimInstance))
	{
		Overrides = Seated->GetOverrides();
	}
}

bool FPillboxSeatedPoseProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	for (const TPair<int32, FTransform>& Override : Overrides)
	{
		const FCompactPoseBoneIndex Index = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Override.Key));
		if (Index.IsValid())
		{
			Output.Pose[Index] = Override.Value;
		}
	}
	return true;
}

FAnimInstanceProxy* UPillboxSeatedAnimInstance::CreateAnimInstanceProxy()
{
	return new FPillboxSeatedPoseProxy(this);
}

void UPillboxSeatedAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FPillboxSeatedPoseProxy*>(InProxy);
}

void UPillboxSeatedAnimInstance::SetSeatedTarget(const FVector& PelvisWorld, float FacingYawDeg, float ThighPitchDeg, float ShinPitchDeg,
	const FPillboxSeatedPoseBones& BoneNames)
{
	Overrides.Reset();
	bHasPose = false;
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const USkinnedAsset* Asset = Mesh ? Mesh->GetSkinnedAsset() : nullptr;
	if (!Asset)
	{
		return;
	}
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const int32 Pelvis = Ref.FindBoneIndex(BoneNames.Pelvis);
	if (Ref.GetNum() == 0 || Pelvis == INDEX_NONE)
	{
		if (!bWarnedBones)
		{
			bWarnedBones = true;
			UE_LOG(LogPillboxSeatedPose, Warning, TEXT("[Pillbox] %s: no '%s' bone on %s, the gunner's seated pose is the plain reference pose."),
				*GetNameSafe(Mesh->GetOwner()), *BoneNames.Pelvis.ToString(), *GetNameSafe(Asset));
		}
		return;
	}
	const TArray<FTransform>& RefLocal = Ref.GetRefBonePose();
	const FTransform& MeshWorld = Mesh->GetComponentTransform();

	// The body's facing in mesh space now (the actor's forward), and the wanted one (the bubble's), both flat
	const AActor* Owner = Mesh->GetOwner();
	FVector Forward = MeshWorld.InverseTransformVectorNoScale(Owner ? Owner->GetActorForwardVector() : MeshWorld.GetUnitAxis(EAxis::Y));
	Forward.Z = 0.0;
	Forward = Forward.GetSafeNormal(UE_SMALL_NUMBER, FVector::YAxisVector);
	FVector Wanted = MeshWorld.InverseTransformVectorNoScale(FRotator(0.0, FacingYawDeg, 0.0).Vector());
	Wanted.Z = 0.0;
	Wanted = Wanted.GetSafeNormal(UE_SMALL_NUMBER, Forward);
	const FQuat Turn = FQuat::FindBetweenNormals(Forward, Wanted);

	// The legs: pitched about the body's side axis (down toward forward), in the reference pose's component space
	const FVector Side = FVector::CrossProduct(FVector::DownVector, Forward).GetSafeNormal(UE_SMALL_NUMBER, FVector::XAxisVector);
	const FQuat ThighTurn(Side, FMath::DegreesToRadians(ThighPitchDeg));
	const FQuat ShinTurn(Side, FMath::DegreesToRadians(ShinPitchDeg));
	TMap<int32, FQuat> NewComponentRot;
	auto Bend = [&](const FName Name, const FQuat& ComponentTurn)
	{
		const int32 Bone = Ref.FindBoneIndex(Name);
		const int32 Parent = Bone != INDEX_NONE ? Ref.GetParentIndex(Bone) : INDEX_NONE;
		if (Bone == INDEX_NONE || Parent == INDEX_NONE)
		{
			return;
		}
		const FQuat RefRot = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Bone).GetRotation();
		const FQuat* ParentNew = NewComponentRot.Find(Parent);
		const FQuat ParentRot = ParentNew ? *ParentNew : FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Parent).GetRotation();
		const FQuat Rot = ComponentTurn * RefRot;
		NewComponentRot.Add(Bone, Rot);
		FTransform Local = RefLocal[Bone];
		Local.SetRotation((ParentRot.Inverse() * Rot).GetNormalized());
		Overrides.Emplace(Bone, Local);
	};
	Bend(BoneNames.ThighLeft, ThighTurn);
	Bend(BoneNames.ThighRight, ThighTurn);
	Bend(BoneNames.CalfLeft, ShinTurn);
	Bend(BoneNames.CalfRight, ShinTurn);
	// The feet stay flat (their reference rotation in component space)
	Bend(BoneNames.FootLeft, FQuat::Identity);
	Bend(BoneNames.FootRight, FQuat::Identity);

	// The root: turned to the facing and moved so the pelvis lands on the seat's point (bones only, never the component)
	const FTransform RootRef = RefLocal[0];
	const FVector PelvisInRoot = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Pelvis).GetRelativeTransform(RootRef).GetLocation();
	const FQuat RootRot = (Turn * RootRef.GetRotation()).GetNormalized();
	const FVector PelvisTarget = MeshWorld.InverseTransformPosition(PelvisWorld);
	const FVector RootLoc = PelvisTarget - RootRot.RotateVector(RootRef.GetScale3D() * PelvisInRoot);
	Overrides.Emplace(0, FTransform(RootRot, RootLoc, RootRef.GetScale3D()));
	bHasPose = true;
}
