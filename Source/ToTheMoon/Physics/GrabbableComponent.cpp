// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/HoseTetherComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsReplicationInterface.h"

UGrabbableComponent::UGrabbableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UGrabbableComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UGrabbableComponent, Holders);
	DOREPLIFETIME(UGrabbableComponent, bAimAlongView);
	DOREPLIFETIME(UGrabbableComponent, AimLocalAxis);
	DOREPLIFETIME(UGrabbableComponent, AimLocalUp);
}

// ---------------------------------------------------------------------------------------------------------------------
// Held aim and the hose

void UGrabbableComponent::SetAimAlongView(bool bEnable, const FVector& LocalAxis, const FVector& LocalUp)
{
	bAimAlongView = bEnable;
	if (!LocalAxis.IsNearlyZero())
	{
		AimLocalAxis = LocalAxis.GetSafeNormal();
	}
	if (!LocalUp.IsNearlyZero())
	{
		AimLocalUp = LocalUp.GetSafeNormal();
	}
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

FQuat UGrabbableComponent::GetAimLocalFrame() const
{
	const FVector Axis = AimLocalAxis.IsNearlyZero() ? FVector::ForwardVector : AimLocalAxis.GetSafeNormal();
	FVector Up = AimLocalUp.IsNearlyZero() ? FVector::UpVector : AimLocalUp.GetSafeNormal();
	if (FMath::Abs(FVector::DotProduct(Axis, Up)) > 0.99f)
	{
		// Parallel axes: any perpendicular up will do
		Up = FMath::Abs(Axis.Z) < 0.9f ? FVector::UpVector : FVector::ForwardVector;
	}
	return FRotationMatrix::MakeFromXZ(Axis, Up).ToQuat();
}

FQuat UGrabbableComponent::GetAimWorldFrame(const FRotator& ViewRotation) const
{
	const float Pitch = FMath::Clamp(FRotator::NormalizeAxis(ViewRotation.Pitch), AimPitchMinDeg, AimPitchMaxDeg);
	return FRotator(Pitch, ViewRotation.Yaw, 0.f).Quaternion();
}

void UGrabbableComponent::SetHoldTether(UHoseTetherComponent* InTether)
{
	HoldTether = InTether;
}

bool UGrabbableComponent::ConstrainHoldTarget(FVector& InOutTarget, const FVector& HandleLocalPoint, float& InOutSlipDistanceCm) const
{
	const UHoseTetherComponent* Tether = HoldTether.Get();
	if (!Tether || !Tether->ConstrainHoldTarget(InOutTarget, HandleLocalPoint))
	{
		return false;
	}
	InOutSlipDistanceCm = FMath::Min(InOutSlipDistanceCm, Tether->GetTautSlipDistanceCm());
	return true;
}

void UGrabbableComponent::BeginPlay()
{
	Super::BeginPlay();

	// Stage 14d: grab points from the mesh's grip sockets (every machine: the grabber's prediction reads them too)
	if (GrabPointSockets.Num() > 0)
	{
		const UPrimitiveComponent* Body = GetPhysicsBody();
		TArray<FVector> FromSockets;
		for (const FName Socket : GrabPointSockets)
		{
			if (Body && Body->DoesSocketExist(Socket))
			{
				// Component space: the same space as GrabPoints (TransformPosition with the body's transform)
				FromSockets.Add(Body->GetSocketTransform(Socket, RTS_Component).GetLocation());
			}
			else
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[Grab] %s: no socket %s on its body for a grab point"), *GetNameSafe(GetOwner()), *Socket.ToString());
			}
		}
		if (FromSockets.Num() > 0)
		{
			GrabPoints = MoveTemp(FromSockets);
		}
	}

	if (GetOwner() && GetOwner()->HasAuthority())
	{
		Holders.SetNum(GetNumGrabPoints());
	}
}

void UGrabbableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		ReleaseAllHolders();
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LocalShoveTimer);
	}
	Super::EndPlay(EndPlayReason);
}

UPrimitiveComponent* UGrabbableComponent::GetPhysicsBody() const
{
	return GetOwner() ? Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent()) : nullptr;
}

float UGrabbableComponent::GetMassKg() const
{
	const UPrimitiveComponent* Body = GetPhysicsBody();
	return (Body && Body->IsSimulatingPhysics()) ? Body->GetMass() : 0.f;
}

FVector UGrabbableComponent::GetGrabPointWorld(int32 Index) const
{
	const UPrimitiveComponent* Body = GetPhysicsBody();
	if (!Body)
	{
		return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	}
	if (GrabPoints.IsValidIndex(Index))
	{
		return Body->GetComponentTransform().TransformPosition(GrabPoints[Index]);
	}
	return Body->IsSimulatingPhysics() ? Body->GetCenterOfMass() : Body->Bounds.Origin;
}

int32 UGrabbableComponent::GetNumHolders() const
{
	int32 Count = 0;
	for (const UGrabberComponent* Holder : Holders)
	{
		Count += (Holder != nullptr) ? 1 : 0;
	}
	return Count;
}

float UGrabbableComponent::GetTotalLiftCapacityKg() const
{
	float Total = 0.f;
	for (const UGrabberComponent* Holder : Holders)
	{
		if (Holder)
		{
			Total += Holder->LiftCapacityKg;
		}
	}
	return Total;
}

bool UGrabbableComponent::IsLifted() const
{
	return IsHeld() && CanLiftWith(GetNumHolders(), GetTotalLiftCapacityKg());
}

int32 UGrabbableComponent::FindFreeGrabPoint(const FVector& NearWorld) const
{
	int32 Best = INDEX_NONE;
	double BestDistSq = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < GetNumGrabPoints(); ++Index)
	{
		const bool bTaken = Holders.IsValidIndex(Index) && Holders[Index] != nullptr;
		if (bTaken)
		{
			continue;
		}
		const double DistSq = FVector::DistSquared(GetGrabPointWorld(Index), NearWorld);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Index;
		}
	}
	return Best;
}

int32 UGrabbableComponent::GetHolderIndex(const UGrabberComponent* Grabber) const
{
	if (!Grabber)
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < Holders.Num(); ++Index)
	{
		if (Holders[Index] == Grabber)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UGrabbableComponent::AddHolder(UGrabberComponent* Grabber, const FVector& NearWorld, bool bBraceLock)
{
	if (!Grabber || !GetOwner() || !GetOwner()->HasAuthority() || !GetPhysicsBody() || (!bBraceLock && !GetPhysicsBody()->IsSimulatingPhysics()))
	{
		return INDEX_NONE;
	}
	if (bGrabBlocked && !bBraceLock)
	{
		return INDEX_NONE;
	}
	if (Holders.Num() != GetNumGrabPoints())
	{
		Holders.SetNum(GetNumGrabPoints());
	}
	if (GetHolderIndex(Grabber) != INDEX_NONE)
	{
		return GetHolderIndex(Grabber);
	}

	const int32 Index = FindFreeGrabPoint(NearWorld);
	if (Index != INDEX_NONE)
	{
		Holders[Index] = Grabber;
		NotifyHoldersChanged();
	}
	return Index;
}

void UGrabbableComponent::RemoveHolder(UGrabberComponent* Grabber)
{
	const int32 Index = GetHolderIndex(Grabber);
	if (Index == INDEX_NONE || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Holders[Index] = nullptr;
	NotifyHoldersChanged();
}

void UGrabbableComponent::ReleaseAllHolders()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	// Copy: ForceRelease calls back into RemoveHolder
	const TArray<TObjectPtr<UGrabberComponent>> Copy = Holders;
	for (UGrabberComponent* Holder : Copy)
	{
		if (Holder)
		{
			Holder->ForceRelease(EGrabReleaseReason::CrateReset);
		}
	}
	// Anything left (stale grabbers) is cleared directly
	if (IsHeld())
	{
		for (TObjectPtr<UGrabberComponent>& Holder : Holders)
		{
			Holder = nullptr;
		}
		NotifyHoldersChanged();
	}
}

void UGrabbableComponent::SetGrabBlocked(bool bBlocked, const FString& Reason)
{
	bGrabBlocked = bBlocked;
	GrabBlockedReason = Reason;
}

void UGrabbableComponent::NotifyHoldersChanged()
{
	for (UGrabberComponent* Holder : Holders)
	{
		if (Holder)
		{
			Holder->OnGrabbableHoldersChanged();
		}
	}
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnHoldersChanged.Broadcast(this);
}

void UGrabbableComponent::OnRep_Holders()
{
	OnHoldersChanged.Broadcast(this);
}

void UGrabbableComponent::SetLocalHoldPredictor(UGrabberComponent* Grabber, float MaxErrorCm)
{
	const bool bWasPredicted = LocalHoldPredictor.IsValid();
	LocalHoldPredictor = Grabber;
	LocalHoldMaxErrorCm = MaxErrorCm;

	AActor* Owner = GetOwner();
	if (!Owner || Owner->HasAuthority())
	{
		return;
	}
	if (Grabber)
	{
		// Drop any server target still being chased, so it does not tug against the local hold
		ClearReplicatedTarget();
	}
	else if (bWasPredicted && Owner->IsReplicatingMovement())
	{
		// Prediction over: converge on the latest server state right away instead of waiting for the next update
		Owner->PostNetReceivePhysicState();
	}
}

void UGrabbableComponent::ClearReplicatedTarget()
{
	UWorld* World = GetWorld();
	UPrimitiveComponent* Body = GetPhysicsBody();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr;
	if (Replication && Body)
	{
		Replication->RemoveReplicatedTarget(Body);
	}
}

void UGrabbableComponent::NoteLocalShove(float Seconds, float MaxErrorCm, float LeadSeconds)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || Owner->HasAuthority() || !World || Seconds <= 0.f)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Now >= LocalShoveUntil)
	{
		// New window: stop chasing the server's pre-shove position
		ClearReplicatedTarget();
	}
	LocalShoveUntil = Now + Seconds;
	LocalShoveMaxErrorCm = MaxErrorCm;
	LocalShoveLeadSeconds = FMath::Max(LeadSeconds, 0.f);
	World->GetTimerManager().SetTimer(LocalShoveTimer, this, &UGrabbableComponent::OnLocalShoveExpired, Seconds, false);
}

void UGrabbableComponent::OnLocalShoveExpired()
{
	// Deliberately no "converge on the latest server state now" here. That state left the server a ping ago and shows the
	// crate where it was before our last shoves reached it; chasing it yanked the copy 200+ cm back into (and under) the
	// pusher (C-01/C-03 retest). The window runs a round trip past the last contact, so the next update shows the crate
	// after our shoves and is taken as usual; a crate that has come to rest sends none, and the crate's rest check
	// (ACargoCrate::UpdateClientRestCheck) lines the copy up with its final resting state instead.
	LocalShoveUntil = -1.0;
}

bool UGrabbableComponent::IsLocallyPredicting() const
{
	const UWorld* World = GetWorld();
	return LocalHoldPredictor.IsValid() || (World && World->GetTimeSeconds() < LocalShoveUntil);
}

bool UGrabbableComponent::ShouldSkipReplicatedTarget(const FVector& ServerLocation, const FVector& ServerVelocity) const
{
	const UPrimitiveComponent* Body = GetPhysicsBody();
	if (!Body)
	{
		return false;
	}
	const double DistSq = FVector::DistSquared(Body->GetComponentLocation(), ServerLocation);
	if (LocalHoldPredictor.IsValid())
	{
		return DistSq <= FMath::Square(LocalHoldMaxErrorCm);
	}
	const UWorld* World = GetWorld();
	if (World && World->GetTimeSeconds() < LocalShoveUntil)
	{
		// The server's state is a round trip behind our shoves, so a moving crate is expected to be about
		// speed x round trip ahead of it (a 0.9-factor Small crate at 200 ms: ~110 cm). Allow that lead on top of the
		// fixed tolerance; only a real disagreement beyond it is taken.
		const float LeadSpeed = FMath::Max(Body->GetPhysicsLinearVelocity().Size(), ServerVelocity.Size());
		const float Allowed = LocalShoveMaxErrorCm + LeadSpeed * LocalShoveLeadSeconds;
		return DistSq <= FMath::Square(Allowed);
	}
	return false;
}
