// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/RemoteEyeView.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"

namespace TTMRemoteEyeSmoothLocal
{
	float GTTMEyeLocationSeconds = 0.05f;
	float GTTMEyeRotationSeconds = 0.08f;
	float GTTMEyeHeightSeconds = 0.12f;
	float GTTMEyeSnapDistanceCm = 300.0f;

	FAutoConsoleVariableRef CVarTTMEyeLocationSeconds(TEXT("ttm.Spectate.EyeLocationSeconds"), GTTMEyeLocationSeconds,
		TEXT("V3 EYES view: extra low-pass on the watched crewmate's eye location (s, time constant). 0 = none."));
	FAutoConsoleVariableRef CVarTTMEyeRotationSeconds(TEXT("ttm.Spectate.EyeRotationSeconds"), GTTMEyeRotationSeconds,
		TEXT("V3 EYES view: low-pass on the watched crewmate's aim (s, time constant). 0 = none."));
	FAutoConsoleVariableRef CVarTTMEyeHeightSeconds(TEXT("ttm.Spectate.EyeHeightSeconds"), GTTMEyeHeightSeconds,
		TEXT("V3 EYES view: low-pass on the eye height (crouch, lie-down) (s, time constant)."));
	FAutoConsoleVariableRef CVarTTMEyeSnapDistanceCm(TEXT("ttm.Spectate.EyeSnapDistanceCm"), GTTMEyeSnapDistanceCm,
		TEXT("V3 EYES view: a jump of the watched eye over this (cm) in one frame snaps (a teleport) instead of gliding."));

	/** A call gap longer than this (s) means the view was off: snap. */
	constexpr double TTMEyeGapSeconds = 0.5;
	/** The mesh smoothing offset is trusted up to this (cm); more is a ragdoll or a carry, not smoothing. */
	constexpr float TTMEyeMaxMeshOffsetCm = 200.0f;

	struct FTTMEyeState
	{
		TWeakObjectPtr<const APawn> Pawn;
		FVector Base = FVector::ZeroVector;	// smoothed actor location (no eye height)
		FQuat Rotation = FQuat::Identity;
		float EyeHeight = 0.0f;
		double LastTime = -1000.0;
	};

	TMap<TWeakObjectPtr<const UWorld>, FTTMEyeState>& EyeStates()
	{
		static TMap<TWeakObjectPtr<const UWorld>, FTTMEyeState> States;
		return States;
	}

	float EyeAlpha(float DeltaTime, float TimeConstant)
	{
		return TimeConstant > KINDA_SMALL_NUMBER ? 1.0f - FMath::Exp(-FMath::Max(DeltaTime, 0.0f) / TimeConstant) : 1.0f;
	}

	/** The location and rotation of the actor as its smoothed mesh shows it (a simulated proxy's, or the host's view of a
	 *  remote client), else the actor's own. */
	void SmoothedActorPose(const APawn* Pawn, FVector& OutLocation, FQuat& OutRotation)
	{
		OutLocation = Pawn->GetActorLocation();
		OutRotation = Pawn->GetActorQuat();
		const ACharacter* Character = Cast<ACharacter>(Pawn);
		const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
		if (!Mesh || Mesh->IsSimulatingPhysics() || Mesh->GetAttachParent() != Character->GetCapsuleComponent()
			|| Pawn->GetAttachParentActor() != nullptr)
		{
			return;	// ragdoll, carried, or a mesh not riding the capsule: the actor is the best guess
		}
		const FTransform Actor = Pawn->GetActorTransform();
		const FVector Expected = Actor.TransformPosition(Character->GetBaseTranslationOffset());
		const FVector Offset = Mesh->GetComponentLocation() - Expected;
		if (Offset.SizeSquared() <= FMath::Square(TTMEyeMaxMeshOffsetCm))
		{
			OutLocation += Offset;
			OutRotation = Mesh->GetComponentQuat() * Character->GetBaseRotationOffset().Inverse();
		}
	}

	void RawEye(const APawn* Pawn, FVector& OutBase, FQuat& OutRotation, float& OutEyeHeight)
	{
		FQuat ActorRotation;
		SmoothedActorPose(Pawn, OutBase, ActorRotation);
		FRotator Aim = Pawn->GetBaseAimRotation();
		if (!Pawn->GetController())
		{
			// A simulated proxy (or a body): the pitch is the replicated aim, the yaw and roll the smoothed mesh's
			const FRotator Smoothed = ActorRotation.Rotator();
			Aim.Yaw = Smoothed.Yaw;
			Aim.Roll = Smoothed.Roll;
		}
		OutRotation = Aim.Quaternion();
		OutEyeHeight = Pawn->BaseEyeHeight;
	}
}

bool TTMRemoteEyeSmooth::GetRawEyeView(const APawn* Watched, FVector& OutLocation, FRotator& OutRotation)
{
	if (!Watched)
	{
		return false;
	}
	FVector Base;
	FQuat Rotation;
	float EyeHeight = 0.0f;
	TTMRemoteEyeSmoothLocal::RawEye(Watched, Base, Rotation, EyeHeight);
	OutLocation = Base + FVector(0.0f, 0.0f, EyeHeight);
	OutRotation = Rotation.Rotator();
	return true;
}

bool TTMRemoteEyeSmooth::GetEyeView(const APawn* Watched, float DeltaTime, FVector& OutLocation, FRotator& OutRotation)
{
	using namespace TTMRemoteEyeSmoothLocal;
	if (!Watched)
	{
		return false;
	}
	const UWorld* World = Watched->GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	FVector Base;
	FQuat Rotation;
	float EyeHeight = 0.0f;
	RawEye(Watched, Base, Rotation, EyeHeight);

	FTTMEyeState& State = EyeStates().FindOrAdd(World);
	const bool bSnap = State.Pawn.Get() != Watched || Now - State.LastTime > TTMEyeGapSeconds
		|| FVector::DistSquared(State.Base, Base) > FMath::Square(FMath::Max(GTTMEyeSnapDistanceCm, 1.0f));
	if (bSnap)
	{
		State.Pawn = Watched;
		State.Base = Base;
		State.Rotation = Rotation;
		State.EyeHeight = EyeHeight;
	}
	else
	{
		State.Base = FMath::Lerp(State.Base, Base, EyeAlpha(DeltaTime, GTTMEyeLocationSeconds));
		State.Rotation = FQuat::Slerp(State.Rotation, Rotation, EyeAlpha(DeltaTime, GTTMEyeRotationSeconds)).GetNormalized();
		State.EyeHeight = FMath::Lerp(State.EyeHeight, EyeHeight, EyeAlpha(DeltaTime, GTTMEyeHeightSeconds));
	}
	State.LastTime = Now;
	OutLocation = State.Base + FVector(0.0f, 0.0f, State.EyeHeight);
	OutRotation = State.Rotation.Rotator();
	return true;
}

void TTMRemoteEyeSmooth::Reset(const UWorld* World)
{
	using namespace TTMRemoteEyeSmoothLocal;
	if (World)
	{
		EyeStates().Remove(World);
	}
	else
	{
		EyeStates().Reset();
	}
}
