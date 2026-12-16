// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "Chaos/Collision/CollisionConstraintFlags.h"
#include "Chaos/Collision/SpatialAccelerationBroadPhase.h"
#include "PBDRigidsSolver.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"

namespace GrabberComponentLocal
{
	/** Grab points may sit this far outside the target's bounds (cm) when the server validates a grab. */
	constexpr float GrabberHitBoundsToleranceCm = 30.f;

	/** Grace after grabbing before the "slipped" auto-drop can fire (s), while the spring pulls the crate in. */
	constexpr float GrabberAutoDropStartGraceSeconds = 0.5f;

	/** Longest time a released crate stays ignored by its old holder's movement sweeps and physics (s). */
	constexpr double GrabberUnignoreTimeoutSeconds = 3.0;

	/** At most this many unprocessed requests may be "in flight" for the server to trust a client's carry values. */
	constexpr int32 GrabberMaxInFlightRequests = 4;

	/** Cap on remembered recent carry states (server). */
	constexpr int32 GrabberMaxRecentCarry = 8;

	/** Two-person lift upright drive: cap on the angular acceleration it may add (rad/s^2). */
	constexpr float GrabberMaxUprightAccel = 200.f;

	float GrabberDampingFromRatio(float Stiffness, float Ratio)
	{
		return 2.f * Ratio * FMath::Sqrt(FMath::Max(Stiffness, 0.f));
	}
}

UGrabberComponent::UGrabberComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(true);
}

void UGrabberComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UGrabberComponent, NetState);
}

void UGrabberComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* Character = GetCharacter())
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			// Hold targets use this frame's character position
			AddTickPrerequisiteComponent(Movement);
		}
	}

	// NetState may have replicated before BeginPlay (late join): apply the collision ignores now
	ApplyCarryEffects();
}

void UGrabberComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasOwnerAuthority())
	{
		ForceRelease(EGrabReleaseReason::HolderLeft);
	}
	SetLocalHoldPrediction(nullptr);

	// Restore every physics collision pair we disabled (the ignore manager is ref-counted)
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : TArray<TWeakObjectPtr<UPrimitiveComponent>>(PhysicsIgnoredBodies))
	{
		SetCrateCapsuleCollisionIgnored(Body.IsValid() ? Body->GetOwner() : nullptr, false);
	}
	PhysicsIgnoredBodies.Reset();

	if (Handle)
	{
		Handle->ReleaseComponent();
		Handle->DestroyComponent();
		Handle = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

ACharacter* UGrabberComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

bool UGrabberComponent::IsOwnerLocallyControlled() const
{
	const ACharacter* Character = GetCharacter();
	return Character && Character->IsLocallyControlled();
}

bool UGrabberComponent::HasOwnerAuthority() const
{
	return GetOwner() && GetOwner()->HasAuthority();
}

const FGrabberNetState& UGrabberComponent::GetEffectiveState() const
{
	return bHasPrediction ? PredictedState : NetState;
}

UGrabbableComponent* UGrabberComponent::GetHeldGrabbable() const
{
	return GetEffectiveState().Grabbable;
}

FVector UGrabberComponent::GetViewLocation() const
{
	const APawn* Pawn = GetCharacter();
	return Pawn ? Pawn->GetPawnViewLocation() : FVector::ZeroVector;
}

FRotator UGrabberComponent::GetViewRotation() const
{
	const APawn* Pawn = GetCharacter();
	return Pawn ? Pawn->GetViewRotation() : FRotator::ZeroRotator;
}

// ---------------------------------------------------------------------------------------------------------------------
// Input (owning client or host)

void UGrabberComponent::RequestGrabOrDrop()
{
	if (!IsOwnerLocallyControlled())
	{
		return;
	}

	const bool bAuthority = HasOwnerAuthority();

	if (GetEffectiveState().Grabbable)
	{
		const uint8 RequestId = ++NextRequestId;
		if (!bAuthority)
		{
			BeginPrediction(FGrabberNetState());
		}
		ServerDrop(RequestId);
		return;
	}

	ACharacter* Character = GetCharacter();
	APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!PC || !GetWorld())
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(GrabberTrace), false, Character);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * ReachCm, ECC_Visibility, Params))
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();
	UGrabbableComponent* Target = HitActor ? HitActor->FindComponentByClass<UGrabbableComponent>() : nullptr;
	if (!Target || Target->FindFreeGrabPoint(Hit.ImpactPoint) == INDEX_NONE)
	{
		return;
	}

	// Client side of the rate limit (the server refuses anything much faster)
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastLocalGrabRequestTime < GrabRequestCooldownSeconds)
	{
		return;
	}
	LastLocalGrabRequestTime = Now;

	const uint8 RequestId = ++NextRequestId;
	if (!bAuthority)
	{
		FGrabberNetState Predicted;
		Predicted.Grabbable = Target;
		Predicted.GrabPointIndex = static_cast<int8>(Target->FindFreeGrabPoint(Hit.ImpactPoint));
		ComputeCarry(Target, Target->GetNumHolders() + 1, Target->GetTotalLiftCapacityKg() + LiftCapacityKg, Predicted);
		BeginPrediction(Predicted);
	}
	ServerGrab(Target, Hit.ImpactPoint, RequestId);
}

void UGrabberComponent::RequestThrow()
{
	if (!IsOwnerLocallyControlled() || !GetEffectiveState().Grabbable)
	{
		return;
	}

	const uint8 RequestId = ++NextRequestId;
	if (!HasOwnerAuthority())
	{
		BeginPrediction(FGrabberNetState());
	}
	ServerThrow(RequestId);
}

void UGrabberComponent::BeginPrediction(const FGrabberNetState& Predicted)
{
	PredictedState = Predicted;
	bHasPrediction = true;
	PredictionDeadline = GetWorld() ? GetWorld()->GetTimeSeconds() + PredictionTimeoutSeconds : 0.0;
	ApplyCarryEffects();
}

void UGrabberComponent::OnRep_NetState()
{
	// The server has answered the latest request (wrap-safe compare): drop the prediction
	if (bHasPrediction && static_cast<int8>(NetState.AckRequestId - NextRequestId) >= 0)
	{
		bHasPrediction = false;
	}
	ApplyCarryEffects();
}

// ---------------------------------------------------------------------------------------------------------------------
// Server RPCs

void UGrabberComponent::ServerGrab_Implementation(UGrabbableComponent* Target, FVector_NetQuantize HitLocation, uint8 RequestId)
{
	using namespace GrabberComponentLocal;

	NoteServerRequestReceived(RequestId);

	ACharacter* Character = GetCharacter();
	AActor* TargetActor = Target ? Target->GetOwner() : nullptr;
	bool bAccepted = false;

	// Rate limit: a grab request sooner than the cooldown after the last one is refused (still acked)
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const bool bCoolingDown = Now - LastGrabRequestTime < 0.5 * GrabRequestCooldownSeconds;
	if (bCoolingDown)
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s refused %s (request cooldown)"), *GetNameSafe(Character), *GetNameSafe(TargetActor));
	}
	else
	{
		LastGrabRequestTime = Now;
	}

	if (!bCoolingDown && Character && TargetActor && !NetState.Grabbable && GetWorld())
	{
		const FVector ViewLocation = GetViewLocation();
		const bool bInReach = FVector::Dist(ViewLocation, HitLocation) <= ReachCm + ServerReachToleranceCm;
		const bool bOnTarget = TargetActor->GetComponentsBoundingBox(true).ExpandBy(GrabberHitBoundsToleranceCm).IsInside(HitLocation);

		bool bLineOfSight = false;
		if (bInReach && bOnTarget)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(GrabberServerTrace), false, Character);
			FHitResult Blocker;
			const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Blocker, ViewLocation, HitLocation, ECC_Visibility, Params);
			const float TotalDistance = FVector::Dist(ViewLocation, HitLocation);
			bLineOfSight = !bBlocked || Blocker.GetActor() == TargetActor || Blocker.Distance >= TotalDistance - GrabberHitBoundsToleranceCm;
		}

		if (bInReach && bOnTarget && bLineOfSight)
		{
			const int32 Index = Target->AddHolder(this, HitLocation);
			if (Index != INDEX_NONE)
			{
				NetState.Grabbable = Target;
				NetState.GrabPointIndex = static_cast<int8>(Index);
				OverDistanceSeconds = -GrabberAutoDropStartGraceSeconds;
				bAccepted = true;
				UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s grabbed %s (point %d, %d/%d holders, %.0f kg, %s)"),
					*GetNameSafe(Character), *GetNameSafe(TargetActor), Index, Target->GetNumHolders(), Target->GetNumGrabPoints(),
					Target->GetMassKg(), Target->IsLifted() ? TEXT("lifted") : TEXT("drag"));
			}
		}

		if (!bAccepted)
		{
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s refused %s (reach %d, on target %d, sight %d)"),
				*GetNameSafe(Character), *GetNameSafe(TargetActor), bInReach, bOnTarget, bLineOfSight);
		}
	}

	NetState.AckRequestId = RequestId;
	RefreshServerCarryState();
}

void UGrabberComponent::ServerDrop_Implementation(uint8 RequestId)
{
	NoteServerRequestReceived(RequestId);
	if (NetState.Grabbable)
	{
		ReleaseInternal(EGrabReleaseReason::Dropped, FVector::ZeroVector);
	}
	NetState.AckRequestId = RequestId;
	RefreshServerCarryState();
}

void UGrabberComponent::ServerThrow_Implementation(uint8 RequestId)
{
	NoteServerRequestReceived(RequestId);
	if (UGrabbableComponent* Grabbable = NetState.Grabbable)
	{
		const float Mass = Grabbable->GetMassKg();
		const bool bCanThrow = NetState.bLifted && Grabbable->GetNumHolders() == 1 && Mass > KINDA_SMALL_NUMBER && Mass <= MaxThrowMassKg;
		if (bCanThrow)
		{
			FRotator Aim = GetViewRotation();
			Aim.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch) + ThrowUpAngleDeg, -89.f, 89.f);
			const float Speed = ThrowSpeedCmS * FMath::Sqrt(FMath::Clamp(ThrowReferenceMassKg / Mass, 0.f, 1.f));
			ReleaseInternal(EGrabReleaseReason::Thrown, Aim.Vector() * Speed);
		}
		else
		{
			ReleaseInternal(EGrabReleaseReason::Dropped, FVector::ZeroVector);
		}
	}
	NetState.AckRequestId = RequestId;
	RefreshServerCarryState();
}

// ---------------------------------------------------------------------------------------------------------------------
// Server state

void UGrabberComponent::ForceRelease(EGrabReleaseReason Reason)
{
	if (HasOwnerAuthority() && NetState.Grabbable)
	{
		ReleaseInternal(Reason, FVector::ZeroVector);
		RefreshServerCarryState();
	}
}

void UGrabberComponent::ReleaseInternal(EGrabReleaseReason Reason, const FVector& ThrowVelocity)
{
	UGrabbableComponent* Grabbable = NetState.Grabbable;
	SyncHandle(nullptr, INDEX_NONE, EHoldMode::None);

	NetState.Grabbable = nullptr;
	NetState.GrabPointIndex = INDEX_NONE;
	OverDistanceSeconds = 0.f;

	if (!Grabbable)
	{
		return;
	}

	Grabbable->RemoveHolder(this);

	UPrimitiveComponent* Body = Grabbable->GetPhysicsBody();
	if (Body && Body->IsSimulatingPhysics())
	{
		if (!ThrowVelocity.IsNearlyZero())
		{
			Body->AddImpulse(ThrowVelocity, NAME_None, true);
		}
		// Stability: never let a release fling a crate (spring energy + throw)
		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		if (MaxReleaseSpeedCmS > 0.f && Velocity.SizeSquared() > FMath::Square(MaxReleaseSpeedCmS))
		{
			Body->SetPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(MaxReleaseSpeedCmS));
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Grab] Clamped release speed of %s from %.0f to %.0f cm/s"),
				*GetNameSafe(Grabbable->GetOwner()), Velocity.Size(), MaxReleaseSpeedCmS);
		}
	}

	const TCHAR* ReasonText = TEXT("dropped");
	switch (Reason)
	{
	case EGrabReleaseReason::Thrown:		ReasonText = TEXT("threw"); break;
	case EGrabReleaseReason::Slipped:		ReasonText = TEXT("slipped (snagged)"); break;
	case EGrabReleaseReason::CrateReset:	ReasonText = TEXT("released (crate reset)"); break;
	case EGrabReleaseReason::HolderLeft:	ReasonText = TEXT("released (holder left)"); break;
	default: break;
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s %s %s (%.0f cm/s)"), *GetNameSafe(GetOwner()), ReasonText,
		*GetNameSafe(Grabbable->GetOwner()), ThrowVelocity.Size());
}

void UGrabberComponent::OnGrabbableHoldersChanged()
{
	if (HasOwnerAuthority())
	{
		RefreshServerCarryState();
	}
}

void UGrabberComponent::ComputeCarry(const UGrabbableComponent* Grabbable, int32 NumHolders, float TotalCapacityKg, FGrabberNetState& InOut) const
{
	if (!Grabbable || NumHolders <= 0)
	{
		InOut.NumHolders = 0;
		InOut.bLifted = false;
		InOut.bBlockJump = false;
		InOut.SpeedMultiplier = 1.f;
		return;
	}

	const float Mass = Grabbable->GetMassKg();
	InOut.NumHolders = static_cast<uint8>(FMath::Clamp(NumHolders, 0, 255));
	InOut.bLifted = UGrabbableComponent::CanLift(TotalCapacityKg, Mass);
	InOut.bBlockJump = Mass > LiftCapacityKg;
	InOut.SpeedMultiplier = InOut.bLifted
		? FMath::Clamp(1.f - CarrySlowdownAtCapacity * Mass / FMath::Max(TotalCapacityKg, 1.f), MinLiftedSpeedMultiplier, 1.f)
		: DragSpeedMultiplier;
}

void UGrabberComponent::RefreshServerCarryState()
{
	if (!HasOwnerAuthority())
	{
		return;
	}

	const UGrabbableComponent* Grabbable = NetState.Grabbable;
	if (Grabbable && Grabbable->GetHolderIndex(this) == INDEX_NONE)
	{
		// Lost the slot somewhere (should not happen): treat as released
		NetState.Grabbable = nullptr;
		NetState.GrabPointIndex = INDEX_NONE;
		Grabbable = nullptr;
	}

	const float OldSpeedMultiplier = NetState.SpeedMultiplier;
	const bool bOldBlockJump = NetState.bBlockJump;

	ComputeCarry(Grabbable, Grabbable ? Grabbable->GetNumHolders() : 0, Grabbable ? Grabbable->GetTotalLiftCapacityKg() : 0.f, NetState);

	// Remember the state we just left: the client keeps simulating with it until our update reaches it
	if (OldSpeedMultiplier != NetState.SpeedMultiplier || bOldBlockJump != NetState.bBlockJump)
	{
		using namespace GrabberComponentLocal;
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		RecentCarry.RemoveAll([Now](const FRecentCarry& Entry) { return Entry.ExpireTime < Now; });
		if (RecentCarry.Num() >= GrabberMaxRecentCarry)
		{
			RecentCarry.RemoveAt(0);
		}
		FRecentCarry& Entry = RecentCarry.AddDefaulted_GetRef();
		Entry.SpeedMultiplier = OldSpeedMultiplier;
		Entry.bBlockJump = bOldBlockJump;
		Entry.ExpireTime = Now + ServerCarryGraceSeconds;
	}

	ApplyCarryEffects();
	GetOwner()->ForceNetUpdate();
}

void UGrabberComponent::NoteServerRequestReceived(uint8 RequestId)
{
	LastReceivedRequestId = RequestId;
	InFlightTrustStart = -1.0;
}

void UGrabberComponent::GetLocalCarryState(float& OutSpeedMultiplier, bool& bOutBlockJump, uint8& OutRequestId) const
{
	const FGrabberNetState& State = GetEffectiveState();
	OutSpeedMultiplier = State.SpeedMultiplier;
	bOutBlockJump = State.bBlockJump;
	OutRequestId = NextRequestId;
}

void UGrabberComponent::ServerResolveClientCarry(uint8 ClientSpeedQ, bool bClientBlockJump, uint8 ClientRequestId, uint8& OutSpeedQ, bool& bOutBlockJump)
{
	using namespace GrabberComponentLocal;

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// What the server allows: the current state, plus anything that was current within the grace window
	float MaxAllowed = NetState.SpeedMultiplier;
	bool bJumpAllowed = !NetState.bBlockJump;
	for (const FRecentCarry& Entry : RecentCarry)
	{
		if (Entry.ExpireTime >= Now)
		{
			MaxAllowed = FMath::Max(MaxAllowed, Entry.SpeedMultiplier);
			bJumpAllowed |= !Entry.bBlockJump;
		}
	}

	// The client predicted a request we have not received yet (reliable RPC behind an unreliable move after packet
	// loss): trust its values for a short while, once per received request
	const int32 InFlight = static_cast<int8>(ClientRequestId - LastReceivedRequestId);
	if (InFlight > 0 && InFlight <= GrabberMaxInFlightRequests)
	{
		if (InFlightTrustStart < 0.0)
		{
			InFlightTrustStart = Now;
		}
		if (Now - InFlightTrustStart <= ServerCarryGraceSeconds)
		{
			MaxAllowed = 1.f;
			bJumpAllowed = true;
		}
	}

	const uint8 MaxAllowedQ = UToTheMoonCharacterMovementComponent::QuantizeCarrySpeed(MaxAllowed);
	OutSpeedQ = FMath::Max<uint8>(FMath::Min(ClientSpeedQ, MaxAllowedQ), 1);
	bOutBlockJump = bClientBlockJump || !bJumpAllowed;

	if (ClientSpeedQ > MaxAllowedQ || (!bClientBlockJump && !bJumpAllowed))
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s move used carry speed %.2f jump %d; server allows %.2f jump %d (clamped)"),
			*GetNameSafe(GetOwner()), UToTheMoonCharacterMovementComponent::DequantizeCarrySpeed(ClientSpeedQ), !bClientBlockJump,
			MaxAllowed, bJumpAllowed);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Carry effects (every machine)

void UGrabberComponent::ApplyCarryEffects()
{
	using namespace GrabberComponentLocal;

	ACharacter* Character = GetCharacter();
	if (!Character || !HasBegunPlay())
	{
		// BeginPlay calls this again
		return;
	}
	const FGrabberNetState& State = GetEffectiveState();

	// The held crate is ignored by this character's movement sweeps (no standing on your own crate, no crate elevator)
	// and by its capsule's physics body (the crate is not shoved by the capsule it is held next to)
	AActor* NewIgnored = State.Grabbable ? State.Grabbable->GetOwner() : nullptr;
	if (NewIgnored != IgnoredActor.Get())
	{
		UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		if (AActor* OldIgnored = IgnoredActor.Get())
		{
			// Keep ignoring until it no longer overlaps us, so a drop at our feet does not shove the character
			FPendingUnignore& Pending = PendingUnignore.AddDefaulted_GetRef();
			Pending.Actor = OldIgnored;
			Pending.Deadline = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + GrabberUnignoreTimeoutSeconds;
		}
		if (NewIgnored && Capsule)
		{
			Capsule->IgnoreActorWhenMoving(NewIgnored, true);
			SetCrateCapsuleCollisionIgnored(NewIgnored, true);
			PendingUnignore.RemoveAll([NewIgnored](const FPendingUnignore& Entry) { return Entry.Actor.Get() == NewIgnored; });
		}
		IgnoredActor = NewIgnored;
	}
}

void UGrabberComponent::UpdatePendingUnignore()
{
	if (PendingUnignore.IsEmpty())
	{
		return;
	}
	ACharacter* Character = GetCharacter();
	UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	for (int32 Index = PendingUnignore.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = PendingUnignore[Index].Actor.Get();
		if (!Actor || !Capsule)
		{
			SetCrateCapsuleCollisionIgnored(Actor, false);
			PendingUnignore.RemoveAtSwap(Index);
			continue;
		}
		const bool bOverlapping = Actor->GetComponentsBoundingBox(true).Intersect(Capsule->Bounds.GetBox().ExpandBy(5.f));
		if (!bOverlapping || Now >= PendingUnignore[Index].Deadline)
		{
			Capsule->IgnoreActorWhenMoving(Actor, false);
			SetCrateCapsuleCollisionIgnored(Actor, false);
			PendingUnignore.RemoveAtSwap(Index);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Physics handle

UPhysicsHandleComponent* UGrabberComponent::EnsureHandle()
{
	if (!Handle && GetOwner())
	{
		Handle = NewObject<UPhysicsHandleComponent>(GetOwner(), TEXT("GrabPhysicsHandle"));
		Handle->RegisterComponent();
		// Our tick sets the target, the handle's tick pushes it to physics
		Handle->AddTickPrerequisiteComponent(this);
	}
	return Handle;
}

UGrabberComponent::EHoldMode UGrabberComponent::GetDesiredHoldMode(const FGrabberNetState& State) const
{
	if (!State.Grabbable)
	{
		return EHoldMode::None;
	}
	return (State.bLifted && State.NumHolders <= 1) ? EHoldMode::Camera : EHoldMode::Tether;
}

void UGrabberComponent::SyncHandle(UGrabbableComponent* Grabbable, int32 GrabPointIndex, EHoldMode Mode)
{
	using namespace GrabberComponentLocal;

	UPrimitiveComponent* Body = Grabbable ? Grabbable->GetPhysicsBody() : nullptr;
	if (!Body || !Body->IsSimulatingPhysics() || Mode == EHoldMode::None)
	{
		if (Handle && Handle->GetGrabbedComponent())
		{
			Handle->ReleaseComponent();
		}
		HandleGrabbable.Reset();
		HandleGrabPointIndex = INDEX_NONE;
		HandleMode = EHoldMode::None;
		return;
	}

	if (HandleGrabbable.Get() == Grabbable && HandleGrabPointIndex == GrabPointIndex && HandleMode == Mode
		&& Handle && Handle->GetGrabbedComponent() == Body)
	{
		return;
	}

	UPhysicsHandleComponent* PhysicsHandle = EnsureHandle();
	if (!PhysicsHandle)
	{
		return;
	}

	PhysicsHandle->bSoftLinearConstraint = true;
	PhysicsHandle->bSoftAngularConstraint = true;
	PhysicsHandle->SetLinearStiffness(HoldLinearStiffness);
	PhysicsHandle->SetLinearDamping(GrabberDampingFromRatio(HoldLinearStiffness, HoldLinearDampingRatio));
	PhysicsHandle->SetAngularStiffness(HoldAngularStiffness);
	PhysicsHandle->SetAngularDamping(GrabberDampingFromRatio(HoldAngularStiffness, HoldAngularDampingRatio));

	const FVector GrabPoint = Grabbable->GetGrabPointWorld(GrabPointIndex);
	if (Mode == EHoldMode::Camera)
	{
		// Upright, keeping the crate's current yaw relative to the view
		const float CrateYaw = Body->GetComponentRotation().Yaw;
		HandleYawOffsetDeg = FRotator::NormalizeAxis(CrateYaw - GetViewRotation().Yaw);
		PhysicsHandle->GrabComponentAtLocationWithRotation(Body, NAME_None, GrabPoint, FRotator(0.f, CrateYaw, 0.f));
	}
	else
	{
		// Free rotation: drags pivot naturally, co-lifts hang between the two handles
		PhysicsHandle->GrabComponentAtLocation(Body, NAME_None, GrabPoint);
	}
	Body->WakeAllRigidBodies();

	HandleGrabbable = Grabbable;
	HandleGrabPointIndex = GrabPointIndex;
	HandleMode = Mode;
}

FTransform UGrabberComponent::ComputeHoldTarget(const UGrabbableComponent* Grabbable, int32 GrabPointIndex, EHoldMode Mode) const
{
	const ACharacter* Character = GetCharacter();
	if (!Character || !Grabbable)
	{
		return FTransform::Identity;
	}

	const FVector PawnLocation = Character->GetActorLocation();
	const FRotator ViewRotation = GetViewRotation();

	if (Mode == EHoldMode::Camera)
	{
		const float Pitch = FMath::Clamp(FRotator::NormalizeAxis(ViewRotation.Pitch), HoldPitchMinDeg, HoldPitchMaxDeg);
		FVector Target = GetViewLocation() + FRotator(Pitch, ViewRotation.Yaw, 0.f).Vector() * HoldDistanceCm - FVector(0.f, 0.f, HoldBelowEyeCm);

		// Keep the hold point out of our own capsule when looking down
		const FVector Forward = FRotator(0.f, ViewRotation.Yaw, 0.f).Vector();
		const float Ahead = FVector::DotProduct(Target - PawnLocation, Forward);
		if (Ahead < MinHorizontalHoldCm)
		{
			Target += Forward * (MinHorizontalHoldCm - Ahead);
		}
		return FTransform(FRotator(0.f, ViewRotation.Yaw + HandleYawOffsetDeg, 0.f), Target);
	}

	// Tether: keep the grab point at a set distance in whatever direction it already is
	const FVector GrabPoint = Grabbable->GetGrabPointWorld(GrabPointIndex);
	FVector Flat = GrabPoint - PawnLocation;
	Flat.Z = 0.f;
	const FVector Direction = Flat.SizeSquared() > 1.f ? Flat.GetSafeNormal() : Character->GetActorForwardVector();
	FVector Target = PawnLocation + Direction * TetherDistanceCm;

	const float FeetZ = PawnLocation.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Target.Z = NetState.bLifted ? FeetZ + TetherCarryHeightCm : GrabPoint.Z;
	return FTransform(FRotator::ZeroRotator, Target);
}

void UGrabberComponent::UpdateHandleTarget(float DeltaTime)
{
	UGrabbableComponent* Grabbable = HandleGrabbable.Get();
	if (!Handle || !Grabbable || HandleMode == EHoldMode::None)
	{
		return;
	}

	const FTransform Target = ComputeHoldTarget(Grabbable, HandleGrabPointIndex, HandleMode);
	Handle->SetTargetLocationAndRotation(Target.GetLocation(), Target.Rotator());

	// A held crate must never fall asleep (a sleeping body ignores the moving handle target)
	UPrimitiveComponent* Body = Grabbable->GetPhysicsBody();
	if (Body && Body->IsSimulatingPhysics() && !Body->IsAnyRigidBodyAwake())
	{
		Body->WakeAllRigidBodies();
	}

	if (!HasOwnerAuthority())
	{
		return;
	}

	if (HandleMode == EHoldMode::Tether && NetState.bLifted && NetState.NumHolders >= 2)
	{
		ApplyCoLiftUpright(Grabbable, DeltaTime);
	}

	// "It slipped": the crate is snagged too far from where the holder wants it
	FVector Error = Grabbable->GetGrabPointWorld(HandleGrabPointIndex) - Target.GetLocation();
	if (HandleMode == EHoldMode::Tether && !NetState.bLifted)
	{
		Error.Z = 0.f;
	}
	if (Error.SizeSquared() > FMath::Square(AutoDropDistanceCm))
	{
		OverDistanceSeconds += DeltaTime;
		if (OverDistanceSeconds > AutoDropGraceSeconds)
		{
			ForceRelease(EGrabReleaseReason::Slipped);
		}
	}
	else
	{
		// Negative = start-of-grab grace, still counting up; otherwise reset
		OverDistanceSeconds = OverDistanceSeconds < 0.f ? FMath::Min(OverDistanceSeconds + DeltaTime, 0.f) : 0.f;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UGrabberComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (HasOwnerAuthority())
	{
		if (NetState.Grabbable && NetState.Grabbable->GetHolderIndex(this) == INDEX_NONE)
		{
			RefreshServerCarryState();
		}
		SyncHandle(NetState.Grabbable, NetState.GrabPointIndex, GetDesiredHoldMode(NetState));
		UpdateHandleTarget(DeltaTime);
	}
	else if (IsOwnerLocallyControlled())
	{
		if (bHasPrediction && GetWorld() && GetWorld()->GetTimeSeconds() > PredictionDeadline)
		{
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s prediction timed out, using server state"), *GetNameSafe(GetOwner()));
			bHasPrediction = false;
			ApplyCarryEffects();
		}

		// Local hold spring: only for a crate the server confirms we hold alone, and not after we predicted letting go
		const bool bPredictHold = bPredictHoldOnOwningClient && NetState.Grabbable && NetState.NumHolders == 1
			&& GetEffectiveState().Grabbable == NetState.Grabbable;
		SyncHandle(bPredictHold ? NetState.Grabbable.Get() : nullptr, NetState.GrabPointIndex, bPredictHold ? GetDesiredHoldMode(NetState) : EHoldMode::None);
		SetLocalHoldPrediction(HandleGrabbable.Get());
		UpdateHandleTarget(DeltaTime);
	}

	UpdatePendingUnignore();
}

// ---------------------------------------------------------------------------------------------------------------------
// Holder / crate physics collision

void UGrabberComponent::SetCrateCapsuleCollisionIgnored(AActor* CrateActor, bool bIgnore)
{
	UPrimitiveComponent* CrateBody = CrateActor ? Cast<UPrimitiveComponent>(CrateActor->GetRootComponent()) : nullptr;

	// Ref-counted on the physics side: add and remove each pair exactly once
	const int32 ExistingIndex = PhysicsIgnoredBodies.IndexOfByPredicate([CrateBody](const TWeakObjectPtr<UPrimitiveComponent>& Entry) { return Entry.Get() == CrateBody; });
	PhysicsIgnoredBodies.RemoveAll([](const TWeakObjectPtr<UPrimitiveComponent>& Entry) { return !Entry.IsValid(); });
	if (!CrateBody || bIgnore == (ExistingIndex != INDEX_NONE))
	{
		return;
	}

	const ACharacter* Character = GetCharacter();
	const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	const FBodyInstance* CapsuleInstance = Capsule ? Capsule->GetBodyInstance() : nullptr;
	const FBodyInstance* CrateInstance = CrateBody->GetBodyInstance();
	const FPhysicsActorHandle CapsuleHandle = CapsuleInstance ? CapsuleInstance->GetPhysicsActor() : nullptr;
	const FPhysicsActorHandle CrateHandle = CrateInstance ? CrateInstance->GetPhysicsActor() : nullptr;
	Chaos::FPhysicsSolver* Solver = CrateHandle ? CrateHandle->GetSolver<Chaos::FPhysicsSolver>() : nullptr;
	if (!CapsuleHandle || !CrateHandle || !Solver || CapsuleHandle->GetSolver<Chaos::FPhysicsSolver>() != Solver)
	{
		if (bIgnore)
		{
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s: no physics bodies to ignore collision with %s"), *GetNameSafe(GetOwner()), *GetNameSafe(CrateActor));
		}
		return;
	}

	if (bIgnore)
	{
		PhysicsIgnoredBodies.Add(CrateBody);
		// Remove the pair while the crate's body still exists if it is destroyed first (else a stale entry stays on our capsule)
		CrateActor->OnEndPlay.AddUniqueDynamic(this, &UGrabberComponent::OnIgnoredCrateEndPlay);
	}
	else
	{
		PhysicsIgnoredBodies.RemoveAll([CrateBody](const TWeakObjectPtr<UPrimitiveComponent>& Entry) { return Entry.Get() == CrateBody; });
		CrateActor->OnEndPlay.RemoveDynamic(this, &UGrabberComponent::OnIgnoredCrateEndPlay);
	}

	// The ignore manager lives on the physics thread; same pattern as UPhysicsControlBPLibrary::DisableCollisionBetweenBodies
	Solver->EnqueueCommandImmediate([CapsuleHandle, CrateHandle, bIgnore]()
	{
		Chaos::FGeometryParticleHandle* const CapsuleParticle = CapsuleHandle->GetHandle_LowLevel();
		Chaos::FGeometryParticleHandle* const CrateParticle = CrateHandle->GetHandle_LowLevel();
		Chaos::FPhysicsSolver* const PhysicsThreadSolver = CrateHandle->GetSolver<Chaos::FPhysicsSolver>();
		if (!CapsuleParticle || !CrateParticle || !PhysicsThreadSolver)
		{
			return;
		}
		Chaos::FIgnoreCollisionManager& IgnoreManager = PhysicsThreadSolver->GetEvolution()->GetBroadPhase().GetIgnoreCollisionManager();
		if (bIgnore)
		{
			IgnoreManager.AddIgnoreCollisions(CapsuleParticle, CrateParticle);
		}
		else
		{
			IgnoreManager.RemoveIgnoreCollisions(CapsuleParticle, CrateParticle);
		}
	});
}

// ---------------------------------------------------------------------------------------------------------------------
// Two-person lift upright drive (server)

void UGrabberComponent::ApplyCoLiftUpright(UGrabbableComponent* Grabbable, float DeltaTime)
{
	using namespace GrabberComponentLocal;

	if (!Grabbable || CoLiftUprightStiffness <= 0.f)
	{
		return;
	}

	// Only the lead holder (first occupied slot) applies it, so the drive does not scale with the holder count
	for (const UGrabberComponent* Holder : Grabbable->GetHolders())
	{
		if (Holder)
		{
			if (Holder != this)
			{
				return;
			}
			break;
		}
	}

	UPrimitiveComponent* Body = Grabbable->GetPhysicsBody();
	if (!Body || !Body->IsSimulatingPhysics())
	{
		return;
	}

	// Tilt of the crate's up axis from world up; the rotation axis is horizontal, so yaw stays free
	const FVector Up = Body->GetUpVector();
	FVector Axis = FVector::CrossProduct(Up, FVector::UpVector);
	const float SinAngle = Axis.Size();
	const float Angle = FMath::Atan2(SinAngle, Up.Z);
	if (SinAngle > KINDA_SMALL_NUMBER)
	{
		Axis /= SinAngle;
	}
	else if (Up.Z < 0.f)
	{
		// Exactly upside down: any horizontal axis will do
		Axis = Body->GetForwardVector().GetSafeNormal2D();
	}
	else
	{
		Axis = FVector::ZeroVector;
	}

	FVector AngularVelocity = Body->GetPhysicsAngularVelocityInRadians();
	AngularVelocity.Z = 0.f;

	const float Damping = GrabberDampingFromRatio(CoLiftUprightStiffness, CoLiftUprightDampingRatio);
	const FVector AngularAccel = (Axis * (CoLiftUprightStiffness * Angle) - AngularVelocity * Damping).GetClampedToMaxSize(GrabberMaxUprightAccel);
	// Acceleration change: mass and inertia independent, like the hold spring
	Body->AddTorqueInRadians(AngularAccel, NAME_None, true);
}

// ---------------------------------------------------------------------------------------------------------------------
// Owning client hold prediction

void UGrabberComponent::SetLocalHoldPrediction(UGrabbableComponent* Grabbable)
{
	UGrabbableComponent* Current = LocalPredictedGrabbable.Get();
	if (Current == Grabbable)
	{
		return;
	}
	if (Current)
	{
		Current->SetLocalHoldPredictor(nullptr, 0.f);
	}
	if (Grabbable)
	{
		Grabbable->SetLocalHoldPredictor(this, PredictedHoldMaxErrorCm);
	}
	LocalPredictedGrabbable = Grabbable;
}

void UGrabberComponent::OnIgnoredCrateEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason)
{
	SetCrateCapsuleCollisionIgnored(Actor, false);
}
