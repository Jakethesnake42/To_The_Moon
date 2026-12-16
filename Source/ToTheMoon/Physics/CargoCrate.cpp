// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/CargoCrate.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

DEFINE_LOG_CATEGORY(LogCargoPhysics);

ACargoCrate::ACargoCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;	// server only, see BeginPlay
	PrimaryActorTick.TickInterval = 0.1f;			// safety clamps only

	CrateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrateMesh"));
	RootComponent = CrateMesh;
	CrateMesh->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	CrateMesh->BodyInstance.bSimulatePhysics = true;
	CrateMesh->SetCanEverAffectNavigation(false);
	CrateMesh->SetGenerateOverlapEvents(false);

	Grabbable = CreateDefaultSubobject<UGrabbableComponent>(TEXT("Grabbable"));

	bReplicates = true;
	SetReplicatingMovement(true);
}

void ACargoCrate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyPhysicsSettings();
}

void ACargoCrate::ApplyPhysicsSettings()
{
	if (!CrateMesh)
	{
		return;
	}
	CrateMesh->SetMassOverrideInKg(NAME_None, MassKg, true);
	CrateMesh->SetLinearDamping(LinearDamping);
	CrateMesh->SetAngularDamping(AngularDamping);
	if (PhysicalMaterial)
	{
		CrateMesh->SetPhysMaterialOverride(PhysicalMaterial);
	}
	CrateMesh->BodyInstance.SetMaxDepenetrationVelocity(MaxDepenetrationSpeedCmS);
	CrateMesh->BodyInstance.SetMaxAngularVelocityInRadians(FMath::DegreesToRadians(MaxAngularSpeedDegS), false, true);
}

void ACargoCrate::BeginPlay()
{
	Super::BeginPlay();

	ApplyPhysicsSettings();
	SpawnTransform = GetActorTransform();

	if (HasAuthority())
	{
		SetActorTickEnabled(true);
	}
}

void ACargoCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Stability guard: clamp runaway speed (huge impulses, constraint fights) and say so
	if (CrateMesh && CrateMesh->IsSimulatingPhysics())
	{
		const FVector Velocity = CrateMesh->GetPhysicsLinearVelocity();
		if (Velocity.SizeSquared() > FMath::Square(MaxLinearSpeedCmS))
		{
			CrateMesh->SetPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(MaxLinearSpeedCmS));
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Crate] %s speed %.0f cm/s clamped to %.0f"), *GetName(), Velocity.Size(), MaxLinearSpeedCmS);
		}
	}
}

void ACargoCrate::ResetToTransform(const FTransform& Transform)
{
	if (!HasAuthority())
	{
		return;
	}

	if (Grabbable)
	{
		Grabbable->ReleaseAllHolders();
	}
	if (CrateMesh && CrateMesh->IsSimulatingPhysics())
	{
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}
	SetActorTransform(Transform, false, nullptr, ETeleportType::ResetPhysics);
	if (CrateMesh && CrateMesh->IsSimulatingPhysics())
	{
		// A sleeping body stays asleep through a teleport and would hang in the air where it was put
		CrateMesh->WakeAllRigidBodies();
	}
	ForceNetUpdate();
}

void ACargoCrate::PostNetReceivePhysicState()
{
	if (Grabbable && Grabbable->ShouldSkipReplicatedTarget(GetReplicatedMovement().Location))
	{
		return;
	}
	Super::PostNetReceivePhysicState();
}

bool ACargoCrate::IsHeld() const
{
	return Grabbable && Grabbable->IsHeld();
}

void ACargoCrate::FellOutOfWorld(const UDamageType& DamageType)
{
	// Never destroy a manifest crate: put it back where it started
	if (HasAuthority())
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Crate] %s fell out of the world; returned to its start"), *GetName());
		ResetToTransform(SpawnTransform);
	}
}
