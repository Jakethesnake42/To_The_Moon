// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonCharacterMovementComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/PassengerPhysics.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "CollisionQueryParams.h"
#include "GameFramework/PlayerState.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "Chaos/Collision/CollisionConstraintFlags.h"
#include "Chaos/Collision/SpatialAccelerationBroadPhase.h"
#include "PBDRigidsSolver.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"

namespace ToTheMoonMovementLocal
{
	/** Owning client crate stand-ignore (UpdateClientCrateStandIgnores + no standing weight on crate copies). Off by
	 *  default: in the 200 ms retest it sank the client into the floor when landing on the Small crate (Z 115 -> 74 vs
	 *  133 on the server) and still tipped the crate. Kept for a later pass. */
	static int32 GTTMMoveClientCrateStandIgnore = 0;
	static FAutoConsoleVariableRef CVarTTMMoveClientCrateStandIgnore(
		TEXT("cargo.Move.ClientCrateStandIgnore"),
		GTTMMoveClientCrateStandIgnore,
		TEXT("1 = on the owning client, crate copies you stand on or land on are not pushed by your capsule's physics body ")
		TEXT("or your weight (experimental, known to sink the client on the Small crate). 0 = off (default)."),
		ECVF_Default);

	/** "Trusted client position" log: at most once per this many seconds, and only for errors at least this big. */
	constexpr double TTMMoveTrustLogIntervalSeconds = 0.25;
	constexpr float TTMMoveTrustLogMinErrorCm = 10.f;

	/** Shove only when the push direction is mostly horizontal (not when standing on or landing on a crate). */
	constexpr float TTMMoveShoveMinHorizontalSq = 0.25f;

	/** Round trips above this (s) are treated as this (packet loss spikes must not open huge shove windows). */
	constexpr float TTMMoveMaxRoundTripSeconds = 0.6f;

	/** Trusted-move wall sweep: the capsule is shrunk by this much (cm) so the floor it stands on does not count. */
	constexpr float TTMMoveTrustSweepShrinkCm = 4.f;

	/** Trusted-move wall sweep: a move up to this far (cm) into something we already touch is still allowed (slop). */
	constexpr float TTMMoveTrustPenetrationToleranceCm = 1.f;

	/** Crate copies under the feet: a crate counts when its top is at most this far above our feet (cm), and while
	 *  falling we look this far down plus TTMMoveStandProbeFallSeconds of fall. */
	constexpr float TTMMoveStandTopToleranceCm = 10.f;
	constexpr float TTMMoveStandProbeDownCm = 20.f;
	constexpr float TTMMoveStandProbeFallSeconds = 0.15f;

	/** Is Component a loose (not held) simulating crate? */
	bool TTMMoveIsLooseCrate(const UPrimitiveComponent* Component)
	{
		if (!Component || !Component->IsSimulatingPhysics())
		{
			return false;
		}
		const AActor* Owner = Component->GetOwner();
		const UGrabbableComponent* Grabbable = Owner ? Owner->FindComponentByClass<UGrabbableComponent>() : nullptr;
		return Grabbable && !Grabbable->IsHeld();
	}

	/** Passenger carry mode from the wire (anything out of range reads as None; the server then validates it). */
	ETTMPassengerCarryMode TTMMovePassengerModeFromByte(uint8 Value)
	{
		return Value <= static_cast<uint8>(ETTMPassengerCarryMode::Carrying) ? static_cast<ETTMPassengerCarryMode>(Value) : ETTMPassengerCarryMode::None;
	}

	const TCHAR* TTMMovePassengerModeName(ETTMPassengerCarryMode Mode)
	{
		switch (Mode)
		{
		case ETTMPassengerCarryMode::Leading: return TEXT("Leading");
		case ETTMPassengerCarryMode::Carrying: return TEXT("Carrying");
		default: return TEXT("None");
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Movement component

UToTheMoonCharacterMovementComponent::UToTheMoonCharacterMovementComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetNetworkMoveDataContainer(CarryMoveDataContainer);
	// Only for the passenger carry mode (owner only, a byte that rarely changes)
	SetIsReplicatedByDefault(true);
}

void UToTheMoonCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, ReplicatedPassengerCarryMode, COND_OwnerOnly);
}

uint8 UToTheMoonCharacterMovementComponent::QuantizeCarrySpeed(float Multiplier)
{
	return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Multiplier * 255.f), 1, 255));
}

UGrabberComponent* UToTheMoonCharacterMovementComponent::GetGrabber() const
{
	if (!CachedGrabber.IsValid() && CharacterOwner)
	{
		CachedGrabber = CharacterOwner->FindComponentByClass<UGrabberComponent>();
	}
	return CachedGrabber.Get();
}

float UToTheMoonCharacterMovementComponent::GetMaxSpeed() const
{
	const float Base = Super::GetMaxSpeed();
	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
	case MOVE_Falling:
		return Base * GetCarrySpeedMultiplier() * GetPassengerSpeedMultiplier(ToTheMoonMovementLocal::TTMMovePassengerModeFromByte(PassengerMoveMode));
	default:
		return Base;
	}
}

void UToTheMoonCharacterMovementComponent::PullLocalCarryState()
{
	if (const UGrabberComponent* Grabber = GetGrabber())
	{
		float Multiplier = 1.f;
		bool bNoJump = false;
		uint8 RequestId = 0;
		Grabber->GetLocalCarryState(Multiplier, bNoJump, RequestId);
		CarrySpeedQ = QuantizeCarrySpeed(Multiplier);
		bCarryNoJump = bNoJump;
		CarryRequestId = RequestId;
	}
	else
	{
		CarrySpeedQ = 255;
		bCarryNoJump = false;
	}

	const ETTMPassengerCarryMode PassengerMode = GetLocalPassengerCarryMode();
	PassengerMoveMode = static_cast<uint8>(PassengerMode);
	bPassengerMoveNoJump = PassengerMode == ETTMPassengerCarryMode::Carrying;
}

void UToTheMoonCharacterMovementComponent::ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds)
{
	// New local move (client or listen host): use the current, possibly predicted, carry state. The saved move
	// captures it in SetMoveFor and replays restore it in PrepMoveFor.
	if (CharacterOwner && CharacterOwner->IsLocallyControlled())
	{
		PullLocalCarryState();
	}
	Super::ControlledCharacterMove(InputVector, DeltaSeconds);
}

void UToTheMoonCharacterMovementComponent::MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel)
{
	// Server processing a remote client's move: simulate it with the carry state the client used, if allowed.
	// (Client replays also come through here; PrepMoveFor has already set the values for those.)
	if (CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_Authority)
	{
		const FCharacterNetworkMoveData* MoveData = GetCurrentNetworkMoveData();
		// Only our container is ever installed, so the cast is safe; null = legacy (unpacked) move RPCs
		const FToTheMoonCharacterNetworkMoveData* CarryData = static_cast<const FToTheMoonCharacterNetworkMoveData*>(MoveData);

		// Passenger carry mode: the client's, if allowed (else the server's)
		ServerResolveClientPassengerMode(CarryData ? CarryData->PassengerMode : static_cast<uint8>(ReplicatedPassengerCarryMode));

		if (UGrabberComponent* Grabber = GetGrabber())
		{
			if (CarryData)
			{
				Grabber->ServerResolveClientCarry(CarryData->CarrySpeedQ, CarryData->bCarryNoJump, CarryData->CarryRequestId, CarrySpeedQ, bCarryNoJump);
			}
			else
			{
				float Multiplier = 1.f;
				uint8 RequestId = 0;
				Grabber->GetLocalCarryState(Multiplier, bCarryNoJump, RequestId);
				CarrySpeedQ = QuantizeCarrySpeed(Multiplier);
			}
		}
	}
	Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
}

// ---------------------------------------------------------------------------------------------------------------------
// Crates and other physics bodies

void UToTheMoonCharacterMovementComponent::HandleImpact(const FHitResult& Hit, float TimeSlice, const FVector& MoveDelta)
{
	const UPrimitiveComponent* HitComponent = Hit.GetComponent();
	if (HitComponent && HitComponent->IsSimulatingPhysics(Hit.BoneName) && GetWorld())
	{
		LastPhysicsContactTime = GetWorld()->GetTimeSeconds();
	}
	else if (GetWorld() && IsNonPlayerPawn(Hit.GetActor()))
	{
		LastNpcContactTime = GetWorld()->GetTimeSeconds();
	}
	Super::HandleImpact(Hit, TimeSlice, MoveDelta);
}

void UToTheMoonCharacterMovementComponent::ApplyImpactPhysicsForces(const FHitResult& Impact, const FVector& ImpactAcceleration, const FVector& ImpactVelocity)
{
	using namespace ToTheMoonMovementLocal;

	UPrimitiveComponent* Body = Impact.GetComponent();
	AActor* BodyOwner = Body ? Body->GetOwner() : nullptr;
	UGrabbableComponent* Grabbable = BodyOwner ? BodyOwner->FindComponentByClass<UGrabbableComponent>() : nullptr;
	if (!Grabbable)
	{
		Super::ApplyImpactPhysicsForces(Impact, ImpactAcceleration, ImpactVelocity);
		return;
	}

	// Crates: a bounded, mass-aware shove instead of the engine's push. The engine adds a force of up to 750000 per
	// move; a server running several of a client's moves in one frame stacks them, which flung crates past 2500 cm/s
	// and moved the server's copy far from the client's (issues C, E). Setting a target speed is the same however many
	// moves run in a frame.
	if (!bEnablePhysicsInteraction || !Impact.bBlockingHit || !CharacterOwner || CrateShoveStrengthKg <= 0.f
		|| !Body->IsSimulatingPhysics(Impact.BoneName))
	{
		return;
	}

	// Only the moving character's own simulation: the server, or the owning client's new moves (not replays after a
	// correction, not other players' simulated proxies)
	const bool bAuthority = CharacterOwner->GetLocalRole() == ROLE_Authority;
	if (!bAuthority && (!CharacterOwner->IsLocallyControlled() || CharacterOwner->bClientUpdating))
	{
		return;
	}

	// A held crate is steered by its holders: walking into it only blocks you
	if (Grabbable->IsHeld())
	{
		return;
	}

	FVector PushDirection = ProjectToGravityFloor(-Impact.ImpactNormal);
	if (PushDirection.SizeSquared() < TTMMoveShoveMinHorizontalSq)
	{
		return;
	}
	PushDirection.Normalize();

	// How fast we are trying to walk into it (input direction at full speed, like the engine's push)
	const FVector Intent = ImpactAcceleration.IsNearlyZero() ? ImpactVelocity : ImpactAcceleration.GetSafeNormal() * GetMaxSpeed();
	const float SpeedInto = FVector::DotProduct(Intent, PushDirection);
	if (SpeedInto <= 1.f)
	{
		return;
	}

	if (!bAuthority)
	{
		// Our copy runs ahead of the server's (which shoves it when our move arrives): do not drag it back meanwhile.
		// Every contact renews the window (not only the ones that speed the crate up), so it lasts while we push, and it
		// runs a round trip past the last contact, until the server's updates show the crate after our last shove.
		const float RoundTrip = GetClientRoundTripSeconds();
		Grabbable->NoteLocalShove(CrateShovePredictionSeconds + RoundTrip, CrateShovePredictionMaxErrorCm, RoundTrip);
	}

	const float BodyMass = FMath::Max(Body->GetMass(), 1.f);
	const float TargetSpeed = SpeedInto * FMath::Min(CrateShoveStrengthKg / BodyMass, CrateShoveMaxSpeedFactor);
	FVector BodyVelocity = Body->GetPhysicsLinearVelocity();
	const float SpeedAlong = FVector::DotProduct(BodyVelocity, PushDirection);
	if (SpeedAlong >= TargetSpeed)
	{
		return;
	}
	BodyVelocity += PushDirection * (TargetSpeed - SpeedAlong);
	Body->WakeAllRigidBodies();
	Body->SetPhysicsLinearVelocity(BodyVelocity);
}

float UToTheMoonCharacterMovementComponent::GetClientRoundTripSeconds() const
{
	const APlayerState* PlayerState = CharacterOwner ? CharacterOwner->GetPlayerState() : nullptr;
	if (!PlayerState)
	{
		return 0.f;
	}
	// ExactPing (local player) is the round trip in ms
	return FMath::Clamp(PlayerState->GetPingInMilliseconds() * 0.001f, 0.f, ToTheMoonMovementLocal::TTMMoveMaxRoundTripSeconds);
}

void UToTheMoonCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	// Passengers never stand on a seat, bag or rack (IsWalkable): one that ends up on one goes Walking -> Falling and
	// would rest there at zero speed. The landing watch hops it to free floor (it ignores this while a watch runs).
	if (MovementMode == MOVE_Falling && (PreviousMovementMode == MOVE_Walking || PreviousMovementMode == MOVE_NavWalking)
		&& CharacterOwner && CharacterOwner->HasAuthority() && UPassengerPhysics::UsesPassengerFloorRules(CharacterOwner))
	{
		UPassengerPhysics::EnsureOnPassengerFloor(CharacterOwner);
	}
}

bool UToTheMoonCharacterMovementComponent::IsWalkable(const FHitResult& Hit) const
{
	if (!Super::IsWalkable(Hit))
	{
		return false;
	}
	// Passengers never stand on a seat, rack, bag, crate or pawn: they slide off (UPassengerPhysics floor rules)
	if (UPassengerPhysics::UsesPassengerFloorRules(CharacterOwner) && UPassengerPhysics::IsNotPassengerFloor(Hit.GetComponent()))
	{
		return false;
	}
	// Cheap filter first: only simulating bodies can be crates
	const UPrimitiveComponent* HitComponent = Hit.GetComponent();
	if (!HitComponent || !HitComponent->IsSimulatingPhysics(Hit.BoneName))
	{
		return true;
	}
	const AActor* HitActor = HitComponent->GetOwner();
	if (HitActor && HitActor->FindComponentByClass<UGrabbableComponent>())
	{
		return GetGravitySpaceZ(Hit.ImpactNormal) >= CrateWalkableFloorZ;
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Passengers: carry mode (predicted move), NPC contact, carried passengers

float UToTheMoonCharacterMovementComponent::GetPassengerSpeedMultiplier(ETTMPassengerCarryMode Mode) const
{
	switch (Mode)
	{
	case ETTMPassengerCarryMode::Leading: return PassengerLeadingSpeedMultiplier;
	case ETTMPassengerCarryMode::Carrying: return PassengerCarryingSpeedMultiplier;
	default: return 1.f;
	}
}

void UToTheMoonCharacterMovementComponent::SetPassengerCarryMode(ETTMPassengerCarryMode Mode)
{
	using namespace ToTheMoonMovementLocal;

	const UWorld* World = GetWorld();
	if (!CharacterOwner || !World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();

	if (CharacterOwner->GetLocalRole() == ROLE_Authority)
	{
		if (Mode == ReplicatedPassengerCarryMode)
		{
			return;
		}
		// The client keeps simulating with the old mode until our update reaches it: accept that for a while
		RecentPassengerModes.RemoveAll([Now](const FRecentPassengerMode& Entry) { return Entry.ExpireTime < Now; });
		if (RecentPassengerModes.Num() >= 8)
		{
			RecentPassengerModes.RemoveAt(0);
		}
		FRecentPassengerMode& Entry = RecentPassengerModes.AddDefaulted_GetRef();
		Entry.Mode = ReplicatedPassengerCarryMode;
		Entry.ExpireTime = Now + PassengerCarryGraceSeconds;

		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: passenger carry mode %s -> %s (speed x%.2f%s)"), *GetNameSafe(CharacterOwner),
			TTMMovePassengerModeName(ReplicatedPassengerCarryMode), TTMMovePassengerModeName(Mode), GetPassengerSpeedMultiplier(Mode),
			Mode == ETTMPassengerCarryMode::Carrying ? TEXT(", no jump") : TEXT(""));
		ReplicatedPassengerCarryMode = Mode;
		CharacterOwner->ForceNetUpdate();
		return;
	}

	if (CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy)
	{
		// Owning client prediction: GetLocalPassengerCarryMode only lets a slower mode take effect early
		PredictedPassengerCarryMode = Mode;
		bHasPassengerPrediction = true;
		PassengerPredictionDeadline = Now + PassengerPredictionTimeoutSeconds;
	}
}

void UToTheMoonCharacterMovementComponent::OnRep_PassengerCarryMode()
{
	// The server has decided (whatever it decided): stop predicting
	bHasPassengerPrediction = false;
}

ETTMPassengerCarryMode UToTheMoonCharacterMovementComponent::GetLocalPassengerCarryMode() const
{
	const ETTMPassengerCarryMode Replicated = ReplicatedPassengerCarryMode;
	if (!bHasPassengerPrediction || PredictedPassengerCarryMode == Replicated)
	{
		return Replicated;
	}
	const UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() > PassengerPredictionDeadline)
	{
		return Replicated;
	}
	// The slower of the two (the server accepts slower and no-jump at any time; faster only once it agrees)
	const float PredictedMultiplier = GetPassengerSpeedMultiplier(PredictedPassengerCarryMode);
	const float ReplicatedMultiplier = GetPassengerSpeedMultiplier(Replicated);
	if (PredictedMultiplier < ReplicatedMultiplier
		|| (PredictedMultiplier == ReplicatedMultiplier && PredictedPassengerCarryMode == ETTMPassengerCarryMode::Carrying))
	{
		return PredictedPassengerCarryMode;
	}
	return Replicated;
}

void UToTheMoonCharacterMovementComponent::ServerResolveClientPassengerMode(uint8 ClientModeByte)
{
	using namespace ToTheMoonMovementLocal;

	const ETTMPassengerCarryMode ServerMode = ReplicatedPassengerCarryMode;
	const bool bValidByte = ClientModeByte <= static_cast<uint8>(ETTMPassengerCarryMode::Carrying);
	const ETTMPassengerCarryMode ClientMode = bValidByte ? static_cast<ETTMPassengerCarryMode>(ClientModeByte) : ServerMode;

	// What the server allows: the current mode, plus anything that was current within the grace window
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	float MaxAllowed = GetPassengerSpeedMultiplier(ServerMode);
	bool bJumpAllowed = ServerMode != ETTMPassengerCarryMode::Carrying;
	for (const FRecentPassengerMode& Entry : RecentPassengerModes)
	{
		if (Entry.ExpireTime >= Now)
		{
			MaxAllowed = FMath::Max(MaxAllowed, GetPassengerSpeedMultiplier(Entry.Mode));
			bJumpAllowed |= Entry.Mode != ETTMPassengerCarryMode::Carrying;
		}
	}

	// Slower is always fine; faster only within the grace window
	const bool bAccepted = GetPassengerSpeedMultiplier(ClientMode) <= MaxAllowed + KINDA_SMALL_NUMBER;
	const ETTMPassengerCarryMode Used = bAccepted ? ClientMode : ServerMode;
	PassengerMoveMode = static_cast<uint8>(Used);
	bPassengerMoveNoJump = Used == ETTMPassengerCarryMode::Carrying || !bJumpAllowed;

	if (!bAccepted || !bValidByte)
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Move] %s move used passenger mode %d; server has %s (allows up to x%.2f): clamped"),
			*GetNameSafe(CharacterOwner), ClientModeByte, TTMMovePassengerModeName(ServerMode), MaxAllowed);
	}
}

bool UToTheMoonCharacterMovementComponent::IsNonPlayerPawn(const AActor* Actor) const
{
	const APawn* Pawn = Cast<APawn>(Actor);
	if (!Pawn || Pawn == CharacterOwner || Pawn->IsPlayerControlled() || Pawn->GetPlayerState())
	{
		return false;
	}
	// A passenger we carry rides on us: it is not something we bump into
	return Pawn->GetAttachParentActor() != CharacterOwner;
}

bool UToTheMoonCharacterMovementComponent::IsNearNonPlayerPawns(const FVector& ClientWorldLocation) const
{
	const UWorld* World = GetWorld();
	if (!World || !CharacterOwner || !UpdatedComponent)
	{
		return false;
	}
	if (World->GetTimeSeconds() - LastNpcContactTime <= PhysicsContactTrustSeconds)
	{
		return true;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	if (!Capsule)
	{
		return false;
	}
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() + PhysicsContactProbeMarginCm,
		Capsule->GetScaledCapsuleHalfHeight() + PhysicsContactProbeMarginCm);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ToTheMoonNpcContactProbe), false, CharacterOwner);
	const FCollisionObjectQueryParams ObjectParams(ECC_Pawn);
	const FQuat Rotation = UpdatedComponent->GetComponentQuat();
	const FVector Locations[2] = { ClientWorldLocation, UpdatedComponent->GetComponentLocation() };

	TArray<FOverlapResult> Overlaps;
	for (const FVector& Location : Locations)
	{
		Overlaps.Reset();
		World->OverlapMultiByObjectType(Overlaps, Location, Rotation, ObjectParams, Shape, Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (IsNonPlayerPawn(Overlap.GetActor()))
			{
				return true;
			}
		}
	}
	return false;
}

bool UToTheMoonCharacterMovementComponent::OverlapsNonPlayerPawnDeeply(const FVector& ClientWorldLocation) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!World || !Capsule || !UpdatedComponent)
	{
		return false;
	}
	// Our capsule shrunk by the allowed overlap: anything it still touches is overlapped deeper than that
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(
		FMath::Max(Capsule->GetScaledCapsuleRadius() - NpcTrustMaxOverlapCm, 1.f),
		FMath::Max(Capsule->GetScaledCapsuleHalfHeight() - NpcTrustMaxOverlapCm, 1.f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ToTheMoonNpcOverlapCheck), false, CharacterOwner);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, ClientWorldLocation, UpdatedComponent->GetComponentQuat(), FCollisionObjectQueryParams(ECC_Pawn), Shape, Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Component = Overlap.GetComponent();
		if (Component && Component->IsCollisionEnabled() && IsNonPlayerPawn(Overlap.GetActor()))
		{
			return true;
		}
	}
	return false;
}

void UToTheMoonCharacterMovementComponent::UpdateAttachedPawnIgnores()
{
	UPrimitiveComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return;
	}

	TArray<AActor*> Attached;
	CharacterOwner->GetAttachedActors(Attached);
	for (AActor* Actor : Attached)
	{
		if (Actor && Actor->IsA<APawn>()
			&& !AttachedPawnIgnores.ContainsByPredicate([Actor](const TWeakObjectPtr<AActor>& Entry) { return Entry.Get() == Actor; }))
		{
			Capsule->IgnoreActorWhenMoving(Actor, true);
			AttachedPawnIgnores.Add(Actor);
		}
	}
	for (int32 Index = AttachedPawnIgnores.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = AttachedPawnIgnores[Index].Get();
		if (!Actor)
		{
			AttachedPawnIgnores.RemoveAtSwap(Index);
		}
		else if (!Attached.Contains(Actor))
		{
			// Put down: it is beside us now (the passenger code places it clear of us), collide again
			Capsule->IgnoreActorWhenMoving(Actor, false);
			AttachedPawnIgnores.RemoveAtSwap(Index);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Owning client: crate copies under our feet

void UToTheMoonCharacterMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// Server, remote player: a teleport between its moves (a debug command RPC, a timer) shows up here at the latest
	CheckServerDisplacement(TEXT("tick"));
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TrackServerLocation();	// based movement (standing on a moving crate) moves it inside the tick
	UpdateClientCrateStandIgnores();
	UpdateAttachedPawnIgnores();
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: teleports close the trust window

bool UToTheMoonCharacterMovementComponent::IsServerForRemoteClient() const
{
	return CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_Authority && CharacterOwner->GetRemoteRole() == ROLE_AutonomousProxy;
}

void UToTheMoonCharacterMovementComponent::TrackServerLocation()
{
	if (UpdatedComponent && IsServerForRemoteClient())
	{
		ServerTrackedLocation = UpdatedComponent->GetComponentLocation();
		bServerTrackedLocationValid = true;
	}
}

void UToTheMoonCharacterMovementComponent::CheckServerDisplacement(const TCHAR* Where)
{
	if (!bServerTrackedLocationValid || !UpdatedComponent || !IsServerForRemoteClient())
	{
		return;
	}
	const float Distance = FVector::Dist(UpdatedComponent->GetComponentLocation(), ServerTrackedLocation);
	if (Distance > ServerTeleportDetectCm)
	{
		NoteServerTeleport(Where, Distance);
	}
	TrackServerLocation();
}

void UToTheMoonCharacterMovementComponent::NoteServerTeleport(const TCHAR* How, float DistanceCm)
{
	const UWorld* World = GetWorld();
	if (!World || !IsServerForRemoteClient())
	{
		return;
	}
	// Until the client has taken the teleport (its next in-sync move), its moves still carry where it was: correct them
	// as usual, never adopt them. Contacts from before the teleport belong to the old spot too.
	TeleportTrustBlockStart = World->GetTimeSeconds();
	bLoggedTeleportTrustBlock = false;
	LastPhysicsContactTime = -1000.0;
	bTrustClientPositionThisMove = false;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: server teleport (%s, %.0f cm): client position trust off until the client is back in sync"),
		*GetNameSafe(CharacterOwner), How, DistanceCm);
}

void UToTheMoonCharacterMovementComponent::OnTeleported()
{
	Super::OnTeleported();
	if (IsServerForRemoteClient() && UpdatedComponent)
	{
		const float Distance = bServerTrackedLocationValid ? FVector::Dist(UpdatedComponent->GetComponentLocation(), ServerTrackedLocation) : 0.f;
		NoteServerTeleport(TEXT("TeleportTo"), Distance);
		TrackServerLocation();
	}
}

void UToTheMoonCharacterMovementComponent::ServerMove_PerformMovement(const FCharacterNetworkMoveData& MoveData)
{
	CheckServerDisplacement(TEXT("between moves"));
	Super::ServerMove_PerformMovement(MoveData);
	// After the move and its error handling (a trusted or engine adopt moves the capsule too)
	TrackServerLocation();
}

void UToTheMoonCharacterMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : StandIgnoredCrates)
	{
		SetCrateCopyCollisionIgnored(Entry.Get(), false);
	}
	StandIgnoredCrates.Reset();
	if (UPrimitiveComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr)
	{
		for (const TWeakObjectPtr<AActor>& Entry : AttachedPawnIgnores)
		{
			if (AActor* Actor = Entry.Get())
			{
				Capsule->IgnoreActorWhenMoving(Actor, false);
			}
		}
	}
	AttachedPawnIgnores.Reset();
	Super::EndPlay(EndPlayReason);
}

void UToTheMoonCharacterMovementComponent::ApplyDownwardForce(float DeltaSeconds)
{
	// Owning client standing on a crate copy: the server's character already weighs on the real crate, and the copy
	// follows it. Pressing the copy as well (at the edge of a crate narrower than the capsule) only pushed it off.
	if (ToTheMoonMovementLocal::GTTMMoveClientCrateStandIgnore != 0
		&& CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy
		&& ToTheMoonMovementLocal::TTMMoveIsLooseCrate(CurrentFloor.HitResult.GetComponent()))
	{
		return;
	}
	Super::ApplyDownwardForce(DeltaSeconds);
}

void UToTheMoonCharacterMovementComponent::UpdateClientCrateStandIgnores()
{
	using namespace ToTheMoonMovementLocal;

	// Off (cargo.Move.ClientCrateStandIgnore 0): drop any pairs left from when it was on, then do nothing
	if (GTTMMoveClientCrateStandIgnore == 0)
	{
		for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : StandIgnoredCrates)
		{
			SetCrateCopyCollisionIgnored(Entry.Get(), false);
		}
		StandIgnoredCrates.Reset();
		return;
	}

	// Clients only: on the server (and the listen host's own character) the crate is the real one and is pushed as usual
	UWorld* World = GetWorld();
	if (!World || !CharacterOwner || CharacterOwner->GetLocalRole() != ROLE_AutonomousProxy || !UpdatedComponent)
	{
		return;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	if (!Capsule)
	{
		return;
	}
	const FVector CapsuleLocation = Capsule->GetComponentLocation();
	const float FeetZ = GetGravitySpaceZ(CapsuleLocation) - Capsule->GetScaledCapsuleHalfHeight();

	TArray<UPrimitiveComponent*, TInlineAllocator<4>> UnderFeet;
	if (IsMovingOnGround() && CurrentFloor.IsWalkableFloor())
	{
		UPrimitiveComponent* FloorComponent = CurrentFloor.HitResult.GetComponent();
		if (TTMMoveIsLooseCrate(FloorComponent))
		{
			UnderFeet.Add(FloorComponent);
		}
	}
	else if (IsFalling())
	{
		// About to land: look a little below our feet (further when falling fast) for crate tops
		const float FallSpeed = FMath::Max(0.f, -GetGravitySpaceZ(Velocity));
		const float ProbeDown = TTMMoveStandProbeDownCm + FallSpeed * TTMMoveStandProbeFallSeconds;
		const FVector ProbeLocation = CapsuleLocation + GetGravityDirection() * ProbeDown;
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ToTheMoonCrateStandProbe), false, CharacterOwner);
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, ProbeLocation, UpdatedComponent->GetComponentQuat(), FCollisionObjectQueryParams(ECC_PhysicsBody), Shape, Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			UPrimitiveComponent* Component = Overlap.GetComponent();
			if (!TTMMoveIsLooseCrate(Component))
			{
				continue;
			}
			// Under us, not beside us: its top is no higher than our feet
			const FBox Box = Component->Bounds.GetBox();
			const float TopZ = FMath::Max(GetGravitySpaceZ(Box.Min), GetGravitySpaceZ(Box.Max));
			if (TopZ <= FeetZ + TTMMoveStandTopToleranceCm)
			{
				UnderFeet.AddUnique(Component);
			}
		}
	}

	for (UPrimitiveComponent* Component : UnderFeet)
	{
		const bool bAlready = StandIgnoredCrates.ContainsByPredicate([Component](const TWeakObjectPtr<UPrimitiveComponent>& Entry) { return Entry.Get() == Component; });
		if (!bAlready)
		{
			StandIgnoredCrates.Add(Component);
			SetCrateCopyCollisionIgnored(Component, true);
		}
	}

	// Collide again once it is neither under us nor touching us (so stepping off does not shove it at once)
	const FBox CapsuleBox = Capsule->Bounds.GetBox().ExpandBy(5.f);
	for (int32 Index = StandIgnoredCrates.Num() - 1; Index >= 0; --Index)
	{
		UPrimitiveComponent* Component = StandIgnoredCrates[Index].Get();
		if (!Component)
		{
			StandIgnoredCrates.RemoveAtSwap(Index);
			continue;
		}
		if (UnderFeet.Contains(Component) || Component->Bounds.GetBox().Intersect(CapsuleBox))
		{
			continue;
		}
		SetCrateCopyCollisionIgnored(Component, false);
		StandIgnoredCrates.RemoveAtSwap(Index);
	}
}

void UToTheMoonCharacterMovementComponent::SetCrateCopyCollisionIgnored(UPrimitiveComponent* CrateBody, bool bIgnore)
{
	AActor* CrateActor = CrateBody ? CrateBody->GetOwner() : nullptr;
	const UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!CrateActor || !Capsule)
	{
		return;
	}
	if (bIgnore)
	{
		// Remove the pair while the crate's body still exists if it goes first (else a stale entry stays on our capsule)
		CrateActor->OnEndPlay.AddUniqueDynamic(this, &UToTheMoonCharacterMovementComponent::OnStandIgnoredCrateEndPlay);
	}
	else
	{
		CrateActor->OnEndPlay.RemoveDynamic(this, &UToTheMoonCharacterMovementComponent::OnStandIgnoredCrateEndPlay);
	}

	const FBodyInstance* CapsuleInstance = Capsule->GetBodyInstance();
	const FBodyInstance* CrateInstance = CrateBody->GetBodyInstance();
	const FPhysicsActorHandle CapsuleHandle = CapsuleInstance ? CapsuleInstance->GetPhysicsActor() : nullptr;
	const FPhysicsActorHandle CrateHandle = CrateInstance ? CrateInstance->GetPhysicsActor() : nullptr;
	Chaos::FPhysicsSolver* Solver = CrateHandle ? CrateHandle->GetSolver<Chaos::FPhysicsSolver>() : nullptr;
	if (!CapsuleHandle || !Solver || CapsuleHandle->GetSolver<Chaos::FPhysicsSolver>() != Solver)
	{
		return;
	}

	// Same pattern as UGrabberComponent::SetCrateCapsuleCollisionIgnored. The manager counts pairs, so this and the
	// grabber's own ignore of a held crate do not undo each other.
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

void UToTheMoonCharacterMovementComponent::OnStandIgnoredCrateEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason)
{
	for (int32 Index = StandIgnoredCrates.Num() - 1; Index >= 0; --Index)
	{
		UPrimitiveComponent* Component = StandIgnoredCrates[Index].Get();
		if (!Component || Component->GetOwner() == Actor)
		{
			SetCrateCopyCollisionIgnored(Component, false);
			StandIgnoredCrates.RemoveAtSwap(Index);
		}
	}
}

bool UToTheMoonCharacterMovementComponent::IsNearPhysicsBodies(const FVector& ClientWorldLocation) const
{
	const UWorld* World = GetWorld();
	if (!World || !CharacterOwner || !UpdatedComponent)
	{
		return false;
	}

	// Recent contact or standing on a body. Merely holding a crate does not count (review: that kept the window open
	// for as long as you carried something); a held crate near us is found by the probe below.
	const double Now = World->GetTimeSeconds();
	if (Now - LastPhysicsContactTime <= PhysicsContactTrustSeconds)
	{
		return true;
	}
	if (const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(GetMovementBaseObject()))
	{
		if (Base->IsSimulatingPhysics())
		{
			return true;
		}
	}

	// A simulating body close to either position. Probe both: the client may be blocked by its copy of a crate that the
	// server has already moved away, or walk freely where the server's copy now stands.
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	if (!Capsule)
	{
		return false;
	}
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() + PhysicsContactProbeMarginCm,
		Capsule->GetScaledCapsuleHalfHeight() + PhysicsContactProbeMarginCm);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ToTheMoonPhysicsContactProbe), false, CharacterOwner);
	const FCollisionObjectQueryParams ObjectParams(ECC_PhysicsBody);
	const FQuat Rotation = UpdatedComponent->GetComponentQuat();
	const FVector Locations[2] = { ClientWorldLocation, UpdatedComponent->GetComponentLocation() };

	TArray<FOverlapResult> Overlaps;
	for (const FVector& Location : Locations)
	{
		Overlaps.Reset();
		World->OverlapMultiByObjectType(Overlaps, Location, Rotation, ObjectParams, Shape, Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			const UPrimitiveComponent* Component = Overlap.GetComponent();
			if (Component && Component->IsSimulatingPhysics())
			{
				return true;
			}
		}
	}
	return false;
}

bool UToTheMoonCharacterMovementComponent::ServerExceedsAllowablePositionError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode)
{
	using namespace ToTheMoonMovementLocal;

	bTrustClientPositionThisMove = false;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!Super::ServerExceedsAllowablePositionError(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation, RelativeClientLocation, ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode))
	{
		if (TeleportTrustBlockStart >= 0.0)
		{
			// The client has taken the server's teleport: trust can resume
			UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: client in sync %.2f s after the server teleport; trust back on"),
				*GetNameSafe(CharacterOwner), Now - TeleportTrustBlockStart);
			TeleportTrustBlockStart = -1.0;
		}
		return false;
	}
	if ((PhysicsContactClientTrustCm <= 0.f && NpcContactClientTrustCm <= 0.f) || !UpdatedComponent)
	{
		return true;
	}

	// Right after a server teleport the client's moves still carry its old position: never adopt those
	if (TeleportTrustBlockStart >= 0.0)
	{
		if (Now - TeleportTrustBlockStart <= TeleportTrustBlockMaxSeconds)
		{
			if (!bLoggedTeleportTrustBlock)
			{
				bLoggedTeleportTrustBlock = true;
				UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: did not trust client position (error %.1f cm): server teleport not taken yet; corrected"),
					*GetNameSafe(CharacterOwner), FVector::Dist(ClientWorldLocation, UpdatedComponent->GetComponentLocation()));
			}
			return true;
		}
		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: teleport trust block timed out after %.1f s"), *GetNameSafe(CharacterOwner), TeleportTrustBlockMaxSeconds);
		TeleportTrustBlockStart = -1.0;
	}

	// Modes may differ only between walking and falling (standing on a crate copy the server does not have there, or
	// the reverse); anything else is a real error
	TEnumAsByte<EMovementMode> ClientMode(MOVE_None);
	TEnumAsByte<EMovementMode> ClientGroundMode(MOVE_None);
	uint8 ClientCustomMode = 0;
	UnpackNetworkMovementMode(ClientMovementMode, ClientMode, ClientCustomMode, ClientGroundMode);
	const bool bClientWalkOrFall = ClientMode == MOVE_Walking || ClientMode == MOVE_Falling;
	const bool bServerWalkOrFall = MovementMode == MOVE_Walking || MovementMode == MOVE_Falling;
	if (!bClientWalkOrFall || !bServerWalkOrFall)
	{
		return true;
	}

	const FVector Difference = ClientWorldLocation - UpdatedComponent->GetComponentLocation();
	const float Error = Difference.Size();
	const float VerticalError = FMath::Abs(GetGravitySpaceZ(Difference));
	if (VerticalError > PhysicsContactTrustMaxVerticalCm || Error > FMath::Max(PhysicsContactClientTrustCm, NpcContactClientTrustCm))
	{
		return true;
	}
	// Crates first (the bigger allowance), then passengers (server-moved NPCs the client sees a ping late)
	const TCHAR* TrustReason = TEXT("physics bodies");
	if (Error > PhysicsContactClientTrustCm || !IsNearPhysicsBodies(ClientWorldLocation))
	{
		if (Error > NpcContactClientTrustCm || !IsNearNonPlayerPawns(ClientWorldLocation) || OverlapsNonPlayerPawnDeeply(ClientWorldLocation))
		{
			return true;
		}
		TrustReason = TEXT("passengers");
	}

	// Budget: the distance adopted refills at PhysicsContactTrustCmPerSecond, so leaning on crates cannot be used to
	// move faster than allowed for long
	if (TrustBudgetCm < 0.f)
	{
		TrustBudgetCm = PhysicsContactClientTrustCm;
	}
	else
	{
		TrustBudgetCm = FMath::Min(PhysicsContactClientTrustCm, TrustBudgetCm + static_cast<float>(Now - TrustBudgetTime) * PhysicsContactTrustCmPerSecond);
	}
	TrustBudgetTime = Now;

	const bool bOverBudget = Error > TrustBudgetCm;
	if (bOverBudget || !IsTrustedMoveClear(ClientWorldLocation))
	{
		if (Error >= TTMMoveTrustLogMinErrorCm && Now - LastTrustLogTime >= TTMMoveTrustLogIntervalSeconds)
		{
			LastTrustLogTime = Now;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: did not trust client position near %s (error %.1f cm, %s); corrected"),
				*GetNameSafe(CharacterOwner), TrustReason, Error, bOverBudget ? TEXT("over the per-second budget") : TEXT("a wall is in the way"));
		}
		return true;
	}
	TrustBudgetCm -= Error;

	// The client's and server's copies of the bodies around it differ by a ping: take the client's word for it
	bTrustClientPositionThisMove = true;
	bNetworkLargeClientCorrection = false;

	if (Error >= TTMMoveTrustLogMinErrorCm && Now - LastTrustLogTime >= TTMMoveTrustLogIntervalSeconds)
	{
		LastTrustLogTime = Now;
		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: trusted client position near %s (error %.1f cm, client %s, server %s)"),
			*GetNameSafe(CharacterOwner), TrustReason, Error, ClientMode == MOVE_Walking ? TEXT("walking") : TEXT("falling"),
			MovementMode == MOVE_Walking ? TEXT("walking") : TEXT("falling"));
	}
	return false;
}

bool UToTheMoonCharacterMovementComponent::IsTrustedMoveClear(const FVector& ClientWorldLocation) const
{
	using namespace ToTheMoonMovementLocal;

	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!World || !Capsule || !UpdatedComponent)
	{
		return false;
	}
	const FVector Start = UpdatedComponent->GetComponentLocation();
	if (Start.Equals(ClientWorldLocation, 0.1))
	{
		return true;
	}

	// Shrunk a little so the floor we stand on (and a wall we lean on) does not count. Swept on the pawn's own channel
	// with its own responses, so anything that blocks walking blocks the adoption: static walls, the kinematic door leaf
	// (WorldDynamic), the in-flight doorway pawn wall (AShipExteriorVolume, blocks pawns only), secured crates. Loose
	// physics bodies and other players are skipped: they are exactly what the two copies disagree about.
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(
		FMath::Max(Capsule->GetScaledCapsuleRadius() - TTMMoveTrustSweepShrinkCm, 1.f),
		FMath::Max(Capsule->GetScaledCapsuleHalfHeight() - TTMMoveTrustSweepShrinkCm, 1.f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ToTheMoonTrustedMoveSweep), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	if (UpdatedPrimitive)
	{
		UpdatedPrimitive->InitSweepCollisionParams(Params, ResponseParams);
	}
	const ECollisionChannel PawnChannel = UpdatedComponent->GetCollisionObjectType();

	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Start, ClientWorldLocation, UpdatedComponent->GetComponentQuat(), PawnChannel, Shape,
		Params, ResponseParams);

	const FVector MoveDelta = ClientWorldLocation - Start;
	for (const FHitResult& Hit : Hits)
	{
		if (!Hit.bBlockingHit)
		{
			continue;
		}
		const UPrimitiveComponent* HitComponent = Hit.GetComponent();
		const AActor* HitActor = Hit.GetActor();
		if ((HitComponent && HitComponent->IsSimulatingPhysics(Hit.BoneName)) || (HitActor && HitActor->IsA<APawn>()))
		{
			continue;
		}
		if (Hit.bStartPenetrating)
		{
			// Already touching it at the server's spot (a thin wall we lean on, the floor): only a move further into it
			// (against the push-out direction) is refused; that is how a capsule pressed on a 10 cm wall would cross it
			if (FVector::DotProduct(MoveDelta, Hit.Normal) < -TTMMoveTrustPenetrationToleranceCm)
			{
				return false;
			}
			continue;
		}
		return false;
	}
	return true;
}

bool UToTheMoonCharacterMovementComponent::ServerShouldUseAuthoritativePosition(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode)
{
	if (bTrustClientPositionThisMove && UpdatedComponent)
	{
		bTrustClientPositionThisMove = false;

		// Teleport the capsule here first. The engine's adopt is a plain move, which gives the capsule's kinematic body a
		// velocity of (error / frame time) and rams any crate in the way. The engine then sees no location difference and
		// only copies the client's movement mode and base, if those differ.
		UpdatedComponent->SetWorldLocation(ClientWorldLocation, false, nullptr, ETeleportType::TeleportPhysics);

		// The engine refreshes floor and base offsets only when it moves us itself, so do it here: the old floor hit
		// (and the offset on a crate we stand on) belong to the position we just left. If the client's mode or base
		// differ, the engine also switches to those and refreshes again.
		UpdateFloorFromAdjustment();
		SaveBaseLocation();
		bForceNextFloorCheck = true;

		LastUpdateLocation = UpdatedComponent->GetComponentLocation();
		LastUpdateRotation = UpdatedComponent->GetComponentQuat();
		LastUpdateVelocity = Velocity;
		return true;
	}
	return Super::ServerShouldUseAuthoritativePosition(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation, RelativeClientLocation, ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode);
}

FNetworkPredictionData_Client* UToTheMoonCharacterMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UToTheMoonCharacterMovementComponent* MutableThis = const_cast<UToTheMoonCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_ToTheMoon(*this);
	}
	return ClientPredictionData;
}

// ---------------------------------------------------------------------------------------------------------------------
// Saved move

void FSavedMove_ToTheMoon::Clear()
{
	Super::Clear();
	CarrySpeedQ = 255;
	bCarryNoJump = false;
	CarryRequestId = 0;
	PassengerMode = 0;
}

void FSavedMove_ToTheMoon::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UToTheMoonCharacterMovementComponent* Movement = C ? Cast<UToTheMoonCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		CarrySpeedQ = Movement->CarrySpeedQ;
		bCarryNoJump = Movement->bCarryNoJump;
		CarryRequestId = Movement->CarryRequestId;
		PassengerMode = Movement->PassengerMoveMode;
	}
}

void FSavedMove_ToTheMoon::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UToTheMoonCharacterMovementComponent* Movement = C ? Cast<UToTheMoonCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		Movement->CarrySpeedQ = CarrySpeedQ;
		Movement->bCarryNoJump = bCarryNoJump;
		Movement->CarryRequestId = CarryRequestId;
		Movement->PassengerMoveMode = PassengerMode;
		Movement->bPassengerMoveNoJump = PassengerMode == static_cast<uint8>(ETTMPassengerCarryMode::Carrying);
	}
}

bool FSavedMove_ToTheMoon::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_ToTheMoon* Other = static_cast<const FSavedMove_ToTheMoon*>(NewMove.Get());
	if (CarrySpeedQ != Other->CarrySpeedQ || bCarryNoJump != Other->bCarryNoJump || CarryRequestId != Other->CarryRequestId
		|| PassengerMode != Other->PassengerMode)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

bool FSavedMove_ToTheMoon::IsImportantMove(const FSavedMovePtr& LastAckedMove) const
{
	// Resend the first move after a carry change until acked, so the server sees the change even with packet loss
	if (const FSavedMove_ToTheMoon* Acked = static_cast<const FSavedMove_ToTheMoon*>(LastAckedMove.Get()))
	{
		if (CarrySpeedQ != Acked->CarrySpeedQ || bCarryNoJump != Acked->bCarryNoJump || PassengerMode != Acked->PassengerMode)
		{
			return true;
		}
	}
	return Super::IsImportantMove(LastAckedMove);
}

FSavedMovePtr FNetworkPredictionData_Client_ToTheMoon::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_ToTheMoon());
}

// ---------------------------------------------------------------------------------------------------------------------
// Network move data

void FToTheMoonCharacterNetworkMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType)
{
	Super::ClientFillNetworkMoveData(ClientMove, MoveType);
	const FSavedMove_ToTheMoon& Move = static_cast<const FSavedMove_ToTheMoon&>(ClientMove);
	CarrySpeedQ = Move.CarrySpeedQ;
	bCarryNoJump = Move.bCarryNoJump;
	CarryRequestId = Move.CarryRequestId;
	PassengerMode = Move.PassengerMode;
}

bool FToTheMoonCharacterNetworkMoveData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
	const bool bSuperOk = Super::Serialize(CharacterMovement, Ar, PackageMap, MoveType);

	Ar << CarrySpeedQ;
	uint8 NoJumpBit = bCarryNoJump ? 1 : 0;
	Ar.SerializeBits(&NoJumpBit, 1);
	bCarryNoJump = (NoJumpBit & 1) != 0;
	Ar << CarryRequestId;
	uint8 PassengerBits = PassengerMode & 3;
	Ar.SerializeBits(&PassengerBits, 2);
	PassengerMode = PassengerBits & 3;

	return bSuperOk && !Ar.IsError();
}

FToTheMoonCharacterNetworkMoveDataContainer::FToTheMoonCharacterNetworkMoveDataContainer()
{
	NewMoveData = &CarryMoveData[0];
	PendingMoveData = &CarryMoveData[1];
	OldMoveData = &CarryMoveData[2];
}
