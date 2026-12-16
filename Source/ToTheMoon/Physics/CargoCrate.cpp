// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/CargoCrate.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsReplicationInterface.h"
#include "CollisionQueryParams.h"

DEFINE_LOG_CATEGORY(LogCargoPhysics);

namespace CargoCrateLocal
{
	/** Rest check: a pawn this close (cm) to the crate's box counts as in the way of a snap. */
	constexpr float CargoCratePawnClearanceCm = 3.f;

	/** True if any pawn's capsule touches the crate's box placed at Location / Rotation (plus the clearance). */
	bool CargoCratePawnOverlapsAt(const UWorld* World, const UPrimitiveComponent* Mesh, const FVector& Location, const FQuat& Rotation)
	{
		if (!World || !Mesh)
		{
			return false;
		}
		const FBoxSphereBounds LocalBounds = Mesh->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, Mesh->GetComponentScale()));
		const FVector Center = Location + Rotation.RotateVector(LocalBounds.Origin);
		const FCollisionShape Box = FCollisionShape::MakeBox(LocalBounds.BoxExtent + FVector(CargoCratePawnClearanceCm));
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(CargoCrateRestSnapPawnCheck), false, Mesh->GetOwner());
		return World->OverlapAnyTestByObjectType(Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn), Box, Params);
	}
}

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

	// Design call (stage 2): walking never climbs a crate. A client's copy of a pushed crate is not where the server's
	// is, so a step-up on one side only put the client 40+ cm up on a jammed crate and gave 108-176 cm corrections.
	// You can still jump onto a crate's flat top (see UToTheMoonCharacterMovementComponent::IsWalkable). Set in code so a
	// Blueprint value cannot turn it back on.
	CrateMesh->CanCharacterStepUpOn = ECB_No;
}

void ACargoCrate::BeginPlay()
{
	Super::BeginPlay();

	ApplyPhysicsSettings();
	SpawnTransform = GetActorTransform();

	// Server: safety clamps. Clients: rest check against the server's copy (UpdateClientRestCheck).
	SetActorTickEnabled(true);

	if (HasAuthority())
	{
		if (bStartSecured)
		{
			SetSecured(true);
		}
	}
	else if (SecuredState.bSecured)
	{
		// The lock replicated before BeginPlay (late join): its OnRep may have run before the body was ready
		ApplySecuredState();
	}
}

void ACargoCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority())
	{
		UpdateClientRestCheck();
		return;
	}

	// Stability guard: clamp runaway speed (huge impulses, constraint fights) and say so
	if (CrateMesh && CrateMesh->IsSimulatingPhysics())
	{
		const FVector Velocity = CrateMesh->GetPhysicsLinearVelocity();
		if (Velocity.SizeSquared() > FMath::Square(MaxLinearSpeedCmS))
		{
			CrateMesh->SetPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(MaxLinearSpeedCmS));
			// Say what state it was in, so a spike can be traced (the grab and shove code should keep crates well under this)
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Crate] %s speed %.0f cm/s clamped to %.0f (%d holders)"), *GetName(), Velocity.Size(),
				MaxLinearSpeedCmS, Grabbable ? Grabbable->GetNumHolders() : 0);
		}
	}
}

void ACargoCrate::ResetToTransform(const FTransform& Transform)
{
	if (!HasAuthority())
	{
		return;
	}

	// A reset always comes back loose (the strap / clamp / port reset secures it again if it should be)
	if (SecuredState.bSecured)
	{
		SetSecured(false);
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
	++ResetCount;	// clients snap instead of sliding (OnRep_ResetCount)
	ForceNetUpdate();
}

void ACargoCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACargoCrate, ResetCount);
	DOREPLIFETIME(ACargoCrate, SecuredState);
}

// ---------------------------------------------------------------------------------------------------------------------
// Secured lock (straps, cart clamp, plugged-in nozzle)

void ACargoCrate::SetSecured(bool bInSecured)
{
	if (!HasAuthority() || !CrateMesh || SecuredState.bSecured == bInSecured)
	{
		return;
	}

	if (bInSecured)
	{
		// Out of everyone's hands first (server-initiated release: holders keep passing through it briefly)
		if (Grabbable)
		{
			Grabbable->ReleaseAllHolders();
		}
		const FVector Speed = CrateMesh->IsSimulatingPhysics() ? CrateMesh->GetPhysicsLinearVelocity() : FVector::ZeroVector;
		SecuredState.bSecured = true;
		SecuredState.Location = GetActorLocation();
		SecuredState.Rotation = GetActorQuat();
		ApplySecuredState();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s secured at %s (was moving %.0f cm/s)"), *GetName(),
			*SecuredState.Location.ToCompactString(), Speed.Size());
	}
	else
	{
		SecuredState.bSecured = false;
		ApplySecuredState();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s released from its lock at %s"), *GetName(), *GetActorLocation().ToCompactString());
	}

	ForceNetUpdate();
}

void ACargoCrate::OnRep_SecuredState()
{
	ApplySecuredState();
}

void ACargoCrate::ApplySecuredState()
{
	if (!CrateMesh)
	{
		return;
	}
	UWorld* World = GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr;

	if (SecuredState.bSecured)
	{
		// Kinematic: still blocks players and crates, but nothing moves it. The engine would also switch a client's copy
		// off through FRepMovement::bRepPhysics, but only when that flag changes within one update; do it here too.
		if (CrateMesh->IsSimulatingPhysics())
		{
			CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
			CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			CrateMesh->SetSimulatePhysics(false);
		}
		if (!HasAuthority())
		{
			if (Replication)
			{
				Replication->RemoveReplicatedTarget(CrateMesh);
			}
			// The server's exact spot (a client copy may be a few cm off a crate that was still settling)
			SetActorLocationAndRotation(SecuredState.Location, SecuredState.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	else if (!CrateMesh->IsSimulatingPhysics())
	{
		// Released where it is, at rest: no jump
		CrateMesh->SetSimulatePhysics(true);
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		CrateMesh->WakeAllRigidBodies();
		if (!HasAuthority() && Replication)
		{
			Replication->RemoveReplicatedTarget(CrateMesh);
		}
	}

	RestMismatchStartTime = -1.0;
	if (Grabbable)
	{
		Grabbable->SetGrabBlocked(SecuredState.bSecured, SecuredGrabRefusal);
	}
	OnSecuredChanged.Broadcast(this, SecuredState.bSecured);
}

void ACargoCrate::Kick(const FVector& DeltaVelocityCmS)
{
	if (!HasAuthority() || !CrateMesh || SecuredState.bSecured || !CrateMesh->IsSimulatingPhysics())
	{
		return;
	}
	FVector DeltaV = DeltaVelocityCmS;
	if (MaxKickSpeedCmS > 0.f && DeltaV.SizeSquared() > FMath::Square(MaxKickSpeedCmS))
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Crate] %s kick clamped from %.0f to %.0f cm/s"), *GetName(), DeltaV.Size(), MaxKickSpeedCmS);
		DeltaV = DeltaV.GetClampedToMaxSize(MaxKickSpeedCmS);
	}
	CrateMesh->WakeAllRigidBodies();
	CrateMesh->AddImpulse(DeltaV, NAME_None, true);
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s kicked by %s cm/s (%d holders)"), *GetName(), *DeltaV.ToCompactString(),
		Grabbable ? Grabbable->GetNumHolders() : 0);
}

void ACargoCrate::PostNetReceiveLocationAndRotation()
{
	if (SecuredState.bSecured)
	{
		// FRepMovement's location and rotation are rounded; the lock carries the exact transform
		if (!GetActorLocation().Equals(SecuredState.Location, 0.01) || !GetActorQuat().Equals(SecuredState.Rotation, 1.e-5))
		{
			SetActorLocationAndRotation(SecuredState.Location, SecuredState.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		}
		return;
	}
	Super::PostNetReceiveLocationAndRotation();
}

void ACargoCrate::OnRep_ResetCount()
{
	// All properties of this update are applied before rep notifies run, so ReplicatedMovement already holds the
	// server's transform after the reset (or a newer one). Snap there; physics replication would otherwise move the
	// crate there over several frames (anything under its 400 cm hard-snap distance), straight through players.
	if (!CrateMesh || !IsReplicatingMovement())
	{
		return;
	}
	const FRepMovement& Rep = GetReplicatedMovement();
	const FVector Location = FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this);
	SetActorLocationAndRotation(Location, Rep.Rotation, false, nullptr, ETeleportType::ResetPhysics);
	if (CrateMesh->IsSimulatingPhysics())
	{
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		CrateMesh->WakeAllRigidBodies();
	}
	// Nothing left to chase: we are on the server's state
	if (UWorld* World = GetWorld())
	{
		FPhysScene* Scene = World->GetPhysicsScene();
		if (IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr)
		{
			Replication->RemoveReplicatedTarget(CrateMesh);
		}
	}
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s reset: snapped to the server transform"), *GetName());
}

void ACargoCrate::PostNetReceivePhysicState()
{
	if (SecuredState.bSecured)
	{
		// A physics state sent just before the lock (or out of order): the lock's transform wins
		return;
	}
	const FRepMovement& Rep = GetReplicatedMovement();
	if (Grabbable && Grabbable->ShouldSkipReplicatedTarget(FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this), FVector(Rep.LinearVelocity)))
	{
		// Also drop any target taken earlier: physics replication keeps chasing a target until it reaches it, and one that
		// cannot be reached (the pusher stands in the way) is hard-snapped to after 0.5 s of no progress. That was the
		// one-frame jump back to a 0.3-0.5 s old server position while shoving Small and Fragile crates.
		Grabbable->ClearReplicatedTarget();
		return;
	}
	Super::PostNetReceivePhysicState();
}

void ACargoCrate::OnRep_ReplicatedMovement()
{
	if (const UWorld* World = GetWorld())
	{
		LastRepMovementTime = World->GetTimeSeconds();
	}
	Super::OnRep_ReplicatedMovement();
}

void ACargoCrate::UpdateClientRestCheck()
{
	UWorld* World = GetWorld();
	if (!World || !CrateMesh || !CrateMesh->IsSimulatingPhysics() || !IsReplicatingMovement())
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const FRepMovement& Rep = GetReplicatedMovement();

	// Only for a crate the server has at rest and has gone quiet about, and that nobody is moving: anything moving on the
	// server streams updates that correct the copy anyway. A resting server crate sends nothing, so a copy that only
	// this client nudged (its predicted held crate brushing it) would keep its own resting spot (issue: 73-183 cm gaps).
	constexpr double QuietSeconds = 0.5;
	constexpr float ServerRestSpeedCmS = 5.f;
	const bool bServerResting = Rep.bSimulatedPhysicSleep || FVector(Rep.LinearVelocity).SizeSquared() < FMath::Square(ServerRestSpeedCmS);
	// LastRepMovementTime > 0: never "correct" towards a replicated state that has not arrived yet (it would be the origin)
	if (LastRepMovementTime <= 0.0 || !bServerResting || IsHeld() || (Grabbable && Grabbable->IsLocallyPredicting())
		|| Now - LastRepMovementTime < QuietSeconds)
	{
		RestMismatchStartTime = -1.0;
		return;
	}

	const FVector ServerLocation = FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this);
	const float Distance = FVector::Dist(GetActorLocation(), ServerLocation);
	const float AngleDeg = FMath::RadiansToDegrees(GetActorQuat().AngularDistance(Rep.Rotation.Quaternion()));
	if (Distance <= RestMismatchToleranceCm && AngleDeg <= RestMismatchToleranceDeg)
	{
		RestMismatchStartTime = -1.0;
		return;
	}

	if (RestMismatchStartTime < 0.0)
	{
		// Wait while our copy is still being knocked about locally (a held crate leaning on it): fix it once it settles
		constexpr float LocalSettledSpeedCmS = 20.f;
		if (CrateMesh->GetPhysicsLinearVelocity().SizeSquared() > FMath::Square(LocalSettledSpeedCmS))
		{
			return;
		}
		// Small gap: physics replication would call it close enough and leave it; snap now (barely visible)
		const bool bSmallGap = Distance <= RestMismatchSnapBelowCm && AngleDeg <= 2.f * RestMismatchToleranceDeg;
		if (!bSmallGap)
		{
			// Larger gap: first glide back by re-applying the server's resting state as a physics replication target
			RestMismatchStartTime = Now;
			CrateMesh->WakeAllRigidBodies();
			Super::PostNetReceivePhysicState();
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s client copy %.0f cm / %.0f deg off the resting server crate; converging"),
				*GetName(), Distance, AngleDeg);
			return;
		}
		RestMismatchStartTime = Now - RestMismatchSnapSeconds;
	}

	if (Now - RestMismatchStartTime >= RestMismatchSnapSeconds)
	{
		// Never snap into or out from under a player (standing on it, leaning on it, or where it would land): the teleport
		// would pop them out of the crate or drop them. Try again next tick; the glide (if any) keeps working meanwhile.
		if (CargoCrateLocal::CargoCratePawnOverlapsAt(World, CrateMesh, GetActorLocation(), GetActorQuat())
			|| CargoCrateLocal::CargoCratePawnOverlapsAt(World, CrateMesh, ServerLocation, Rep.Rotation.Quaternion()))
		{
			return;
		}

		// Small gap, or still off after the glide (wedged on another crate, held up by a wall): snap it
		SetActorLocationAndRotation(ServerLocation, Rep.Rotation, false, nullptr, ETeleportType::ResetPhysics);
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		if (FPhysScene* Scene = World->GetPhysicsScene())
		{
			if (IPhysicsReplication* Replication = Scene->GetPhysicsReplication())
			{
				Replication->RemoveReplicatedTarget(CrateMesh);
			}
		}
		CrateMesh->PutAllRigidBodiesToSleep();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s client copy was %.0f cm / %.0f deg off the resting server crate; snapped"),
			*GetName(), Distance, AngleDeg);
		RestMismatchStartTime = -1.0;
	}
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
