// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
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
}

void UGrabbableComponent::BeginPlay()
{
	Super::BeginPlay();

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
	return IsHeld() && CanLift(GetTotalLiftCapacityKg(), GetMassKg());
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

int32 UGrabbableComponent::AddHolder(UGrabberComponent* Grabber, const FVector& NearWorld)
{
	if (!Grabber || !GetOwner() || !GetOwner()->HasAuthority() || !GetPhysicsBody() || !GetPhysicsBody()->IsSimulatingPhysics())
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
	UWorld* World = GetWorld();
	UPrimitiveComponent* Body = GetPhysicsBody();
	if (Grabber && World && Body)
	{
		// Drop any server target still being chased, so it does not tug against the local hold
		if (FPhysScene* Scene = World->GetPhysicsScene())
		{
			if (IPhysicsReplication* Replication = Scene->GetPhysicsReplication())
			{
				Replication->RemoveReplicatedTarget(Body);
			}
		}
	}
	else if (!Grabber && bWasPredicted && Owner->IsReplicatingMovement())
	{
		// Prediction over: converge on the latest server state right away instead of waiting for the next update
		Owner->PostNetReceivePhysicState();
	}
}

bool UGrabbableComponent::ShouldSkipReplicatedTarget(const FVector& ServerLocation) const
{
	const UPrimitiveComponent* Body = GetPhysicsBody();
	if (!LocalHoldPredictor.IsValid() || !Body)
	{
		return false;
	}
	return FVector::DistSquared(Body->GetComponentLocation(), ServerLocation) <= FMath::Square(LocalHoldMaxErrorCm);
}
