// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/HoldCart.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace HoldCartLocal
{
	/** Cap on the upright drive's angular acceleration (rad/s^2), like the grabber's. */
	constexpr float HoldCartMaxUprightAccel = 200.f;

	/** Clients run the drive only while the server's cart tilts less than this (cos 10 degrees). */
	constexpr float HoldCartClientUprightMinCos = 0.985f;
}

AHoldCart::AHoldCart()
{
	// Cart feel defaults (the Blueprint can still change them)
	MassKg = 70.f;
	LinearDamping = 0.1f;
	AngularDamping = 2.f;	// spins settle quickly
	SecuredGrabRefusal = TEXT("Clamped");

	// The upright drive runs every frame (the crate base ticks at 10 Hz for its safety clamps only)
	PrimaryActorTick.TickInterval = 0.f;
}

void AHoldCart::ApplyPhysicsSettings()
{
	UStaticMeshComponent* Mesh = GetCrateMesh();
	const UWorld* World = GetWorld();
	if (Mesh && !PhysicalMaterial && World && World->IsGameWorld())
	{
		if (!RollingMaterial)
		{
			RollingMaterial = NewObject<UPhysicalMaterial>(this, TEXT("CartRollingMaterial"));
		}
		RollingMaterial->Friction = RollingFriction;
		RollingMaterial->StaticFriction = RollingFriction;
		RollingMaterial->bOverrideFrictionCombineMode = true;
		RollingMaterial->FrictionCombineMode = EFrictionCombineMode::Min;	// the floor's 0.7 must not average it up
		RollingMaterial->Restitution = 0.1f;
		Mesh->SetPhysMaterialOverride(RollingMaterial);
	}

	Super::ApplyPhysicsSettings();

	if (Mesh)
	{
		Mesh->SetCenterOfMass(FVector(0.f, 0.f, -CentreOfMassDropCm));
	}
}

void AHoldCart::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ApplyUprightDrive();
}

void AHoldCart::ApplyUprightDrive()
{
	UStaticMeshComponent* Body = GetCrateMesh();
	if (!Body || UprightStiffness <= 0.f || IsSecured() || !Body->IsSimulatingPhysics() || !Body->IsAnyRigidBodyAwake())
	{
		return;
	}

	// Client copies: only while the server's cart is upright too, so the drive agrees with physics replication and never
	// pulls against a server cart that is genuinely wedged at an angle
	if (!HasAuthority() && IsReplicatingMovement())
	{
		const FVector ServerUp = GetReplicatedMovement().Rotation.Quaternion().GetUpVector();
		if (ServerUp.Z < HoldCartLocal::HoldCartClientUprightMinCos)
		{
			return;
		}
	}

	// Tilt of the cart's up axis from world up; the rotation axis is horizontal, so yaw stays free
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
		Axis = Body->GetForwardVector().GetSafeNormal2D();	// exactly upside down: any horizontal axis
	}
	else
	{
		Axis = FVector::ZeroVector;
	}

	FVector AngularVelocity = Body->GetPhysicsAngularVelocityInRadians();
	AngularVelocity.Z = 0.f;

	const float Damping = 2.f * UprightDampingRatio * FMath::Sqrt(UprightStiffness);
	const FVector AngularAccel = (Axis * (UprightStiffness * Angle) - AngularVelocity * Damping).GetClampedToMaxSize(HoldCartLocal::HoldCartMaxUprightAccel);
	if (!AngularAccel.IsNearlyZero(1.e-3f))
	{
		Body->AddTorqueInRadians(AngularAccel, NAME_None, true);
	}
}
