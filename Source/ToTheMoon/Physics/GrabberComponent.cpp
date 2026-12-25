// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoCrate.h"
#include "Physics/CargoPhysicsLog.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"
#include "EVA/EvaPerf.h"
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
#include "HAL/IConsoleManager.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Physics/CrewBodyBridge.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Company/HangarGate.h"

namespace GrabberComponentLocal
{
#if !UE_BUILD_SHIPPING
	/** Test hook for the server-side grab cooldown (issue F): the client gate normally filters spam before the server sees it. */
	static int32 GGrabberDebugSkipClientCooldown = 0;
	static FAutoConsoleVariableRef CVarGrabberDebugSkipClientCooldown(
		TEXT("cargo.Grab.DebugSkipClientCooldown"),
		GGrabberDebugSkipClientCooldown,
		TEXT("1 = the local player sends every grab press to the server, skipping the client-side grab cooldown, so the ")
		TEXT("server's own cooldown can be tested (look for '[Grab] ... refused ... (request cooldown)' in the log)."),
		ECVF_Default);
#endif

	/** True when the client-side grab cooldown applies (always in Shipping; the test hook above can skip it elsewhere). */
	bool GrabberClientCooldownEnabled()
	{
#if !UE_BUILD_SHIPPING
		return GGrabberDebugSkipClientCooldown == 0;
#else
		return true;
#endif
	}

	/** Grab points may sit this far outside the target's bounds (cm) when the server validates a grab. */
	constexpr float GrabberHitBoundsToleranceCm = 30.f;

	/** A moving target may be this much further (cm) from the client's hit, at most (speed x the requester's round trip). */
	constexpr float GrabberMovingTargetMaxExtraCm = 60.f;

	/** A query-only box that does not block pawns (a job point's Use box, a trigger) does not hide a prop from a grab. The
	 *  client may have switched it off for its own grab trace (AEvaOuterJobPoint::SuppressUseBoxesForGrab). */
	bool GrabberIsSeeThrough(const UPrimitiveComponent* Component)
	{
		return Component && Component->GetCollisionEnabled() == ECollisionEnabled::QueryOnly
			&& Component->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block;
	}

	/** Server: nothing solid between the eyes and the client's hit (the target itself and see-through boxes skipped). */
	bool GrabberServerSightClear(const UWorld* World, const FVector& From, const FVector& To, const AActor* TargetActor, FCollisionQueryParams Params)
	{
		const float TotalDistance = FVector::Dist(From, To);
		for (int32 Try = 0; Try < 4; ++Try)
		{
			FHitResult Blocker;
			if (!World->LineTraceSingleByChannel(Blocker, From, To, ECC_Visibility, Params))
			{
				return true;
			}
			if (Blocker.GetActor() == TargetActor || Blocker.Distance >= TotalDistance - GrabberHitBoundsToleranceCm)
			{
				return true;
			}
			UPrimitiveComponent* Component = Blocker.GetComponent();
			if (!GrabberIsSeeThrough(Component))
			{
				return false;
			}
			Params.AddIgnoredComponent(Component);
		}
		return false;
	}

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
	/** The wobble cone: the handle's drive is set again when its share moves by this much. Fine, so the stiffening
	 *  follows the tilt: at 1500 one 0.05 step was 70 units of stiffness, about the tuba's whole soft spring (75). */
	constexpr float GrabberWobbleShareStep = 0.005f;
	/** Camera hold: a body picked up within this many degrees of upright is stood up by the hold (its own frame is the
	 *  joint's); past it (a crate on its side, a plate on its edge) it is held the way it was picked up. */
	constexpr float GrabberStandUpMaxTiltDeg = 45.f;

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

	// F6c: holding a crewmate outside (EVA/EvaTow.cpp), Grab is the tow's press (catch a rail, or let them go)
	if (UToTheMoonCharacterMovementComponent* TowMove = GetCharacter() ? Cast<UToTheMoonCharacterMovementComponent>(GetCharacter()->GetCharacterMovement()) : nullptr;
		TowMove && TowMove->IsEvaTowing())
	{
		TowMove->HandleEvaGrabPressed();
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
	// Stage 11: one hand on a grab handle, the other is not free for a new grab
	if (IsHolderAnchored())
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
	if (!Target)
	{
		return;
	}
	// Secured (strapped, clamped, plugged in): refused here, without a request, so nothing is predicted. A prop whose grab
	// releases the lock (the holstered or seated depot nozzle) goes to the server, which unlocks it into our hands.
	// A prop whose grab keeps its lock (the seated patch plate, F5a) goes too: the server lets us brace it where it is.
	const ACargoCrate* TargetCrate = Cast<ACargoCrate>(HitActor);
	if (Target->IsGrabBlocked() && !(TargetCrate && (TargetCrate->GetGrabReleasesLock() || TargetCrate->GetGrabKeepsLock())))
	{
		const FString& Reason = Target->GetGrabBlockedReason();
		PC->ClientMessage(Reason.IsEmpty() ? FString(TEXT("Locked in place")) : Reason);
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s: %s is secured (%s)"), *GetNameSafe(Character), *GetNameSafe(HitActor), *Reason);
		return;
	}
	// R2 (gameplay-coder): manifest freight is locked while the Hangar holds (the server refuses it too)
	FString HangarReason;
	if (TTMHangar::IsFreightLocked(HitActor, &HangarReason))
	{
		PC->ClientMessage(HangarReason);
		return;
	}
	if (Target->FindFreeGrabPoint(Hit.ImpactPoint) == INDEX_NONE)
	{
		return;
	}

	// Client side of the rate limit (the server refuses anything much faster)
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastLocalGrabRequestTime < GrabRequestCooldownSeconds && GrabberComponentLocal::GrabberClientCooldownEnabled())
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
	// Stage 11: no throwing while hanging on to a grab handle (what you hold dangles)
	if (!IsOwnerLocallyControlled() || !GetEffectiveState().Grabbable || IsHolderAnchored())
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

void UGrabberComponent::BeginThrowCharge()
{
	if (!IsOwnerLocallyControlled())
	{
		return;
	}
	if (!GetEffectiveState().Grabbable)
	{
		// F6c: holding a crewmate outside: the same tap / charged throw, for a person (EVA/EvaTow.cpp)
		const UToTheMoonCharacterMovementComponent* TowMove = GetCharacter() ? Cast<UToTheMoonCharacterMovementComponent>(GetCharacter()->GetCharacterMovement()) : nullptr;
		if (TowMove && TowMove->IsEvaTowing())
		{
			bChargingThrow = true;
			ThrowChargeStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		}
		return;
	}
	// Inside the throw goes on the press, except for things with their own charged throw (stage 11: the life ring)
	if (!IsHolderOutside() && !GetEffectiveState().Grabbable->UsesChargedThrow())
	{
		RequestThrow();
		return;
	}
	if (IsHolderAnchored())
	{
		return;
	}
	bChargingThrow = true;
	ThrowChargeStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

void UGrabberComponent::EndThrowCharge()
{
	if (!bChargingThrow)
	{
		return;
	}
	bChargingThrow = false;
	UToTheMoonCharacterMovementComponent* TowMove = GetCharacter() ? Cast<UToTheMoonCharacterMovementComponent>(GetCharacter()->GetCharacterMovement()) : nullptr;
	if (IsOwnerLocallyControlled() && !GetEffectiveState().Grabbable && TowMove && TowMove->IsEvaTowing())
	{
		const double TowNow = GetWorld() ? GetWorld()->GetTimeSeconds() : ThrowChargeStartTime;
		TowMove->RequestEvaTowRelease(static_cast<float>(TowNow - ThrowChargeStartTime));
		return;
	}
	if (!IsOwnerLocallyControlled() || !GetEffectiveState().Grabbable)
	{
		return;	// let go some other way meanwhile
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : ThrowChargeStartTime;
	const float ChargeSeconds = static_cast<float>(Now - ThrowChargeStartTime);
	const uint8 ChargeCentis = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(ChargeSeconds * 100.f), 0, 255));

	// Predicted as RequestThrow is: the hold ends here now, the server's release follows
	const uint8 RequestId = ++NextRequestId;
	if (!HasOwnerAuthority())
	{
		BeginPrediction(FGrabberNetState());
	}
	ServerThrowCharged(RequestId, ChargeCentis);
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
	const bool bWasPredicting = bHasPrediction;
	if (bHasPrediction && static_cast<int8>(NetState.AckRequestId - NextRequestId) >= 0)
	{
		bHasPrediction = false;
	}
	// Let go without asking (mission reset, slip): keep passing through the crate a little longer, like the server does.
	// Our copy of it may still be where we held it while the server has already moved it (issue B).
	if (!bWasPredicting && !NetState.Grabbable)
	{
		bServerInitiatedRelease = true;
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

	// Secured since the client looked (its copy had not heard yet): refused, the ack ends the client's prediction. Unless
	// a grab releases this prop's lock: then it is unlocked below, once the grab is known to be valid.
	ACargoCrate* TargetCrate = Cast<ACargoCrate>(TargetActor);
	const bool bUnlockOnGrab = Target && Target->IsGrabBlocked() && TargetCrate && TargetCrate->GetGrabReleasesLock();
	// F5a: a grab on a prop whose grab keeps its lock braces it in place (the seated plate held square): no unlock, no
	// hold spring (the body stays kinematic, so SyncHandle never attaches one)
	const bool bBraceLock = Target && Target->IsGrabBlocked() && !bUnlockOnGrab && TargetCrate && TargetCrate->GetGrabKeepsLock();
	const bool bSecured = Target && Target->IsGrabBlocked() && !bUnlockOnGrab && !bBraceLock;
	if (bSecured)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s refused %s (secured)"), *GetNameSafe(Character), *GetNameSafe(TargetActor));
	}
	// F6c: hands full with a crewmate (EVA/EvaTow.cpp)
	const UToTheMoonCharacterMovementComponent* GrabTowMove = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	const bool bTowing = GrabTowMove && GrabTowMove->IsEvaTowing();
	if (bTowing)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s refused %s (towing a crewmate)"), *GetNameSafe(Character), *GetNameSafe(TargetActor));
	}

	// Stage 11: hanging on to a grab handle
	const bool bAnchored = IsHolderAnchored();
	if (bAnchored)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s refused %s (holding a grab handle)"), *GetNameSafe(Character), *GetNameSafe(TargetActor));
	}

	// Stage 17 V2: blacked out, waking or dead (the limp body), or a crewmate over the shoulder: no grab
	const bool bCrewBodyBusy = Character && (TTMCrewBody::IsInputLocked(Character) || UCrewVitalsComponent::IsDown(Character)
		|| TTMCrewBody::GetCarriedCrew(Character) != nullptr);
	if (bCrewBodyBusy)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s refused %s (down, or carrying a crewmate)"), *GetNameSafe(Character), *GetNameSafe(TargetActor));
	}

	// R2 (gameplay-coder): manifest freight is locked while the Hangar holds
	const bool bHangarLocked = TTMHangar::IsFreightLocked(TargetActor);
	if (bHangarLocked)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s refused %s (the Hangar: freight locked until the gate opens)"), *GetNameSafe(Character), *GetNameSafe(TargetActor));
	}

	if (!bCoolingDown && !bSecured && !bTowing && !bAnchored && !bCrewBodyBusy && !bHangarLocked && Character && TargetActor && !NetState.Grabbable && GetWorld())
	{
		const FVector ViewLocation = GetViewLocation();
		const bool bInReach = FVector::Dist(ViewLocation, HitLocation) <= ReachCm + ServerReachToleranceCm;
		// The client hit its own copy: allow for a prop allowed to differ (SetServerGrabToleranceCm) and for one moving
		// (its speed over the requester's round trip)
		float MovingExtraCm = 0.f;
		if (const UPrimitiveComponent* TargetBody = Target->GetPhysicsBody(); TargetBody && TargetBody->IsSimulatingPhysics())
		{
			const APlayerState* RequesterState = Character ? Character->GetPlayerState() : nullptr;
			const float RoundTrip = RequesterState ? FMath::Clamp(RequesterState->GetPingInMilliseconds() * 0.001f, 0.f, 0.5f) : 0.f;
			MovingExtraCm = FMath::Min(TargetBody->GetPhysicsLinearVelocity().Size() * RoundTrip, GrabberMovingTargetMaxExtraCm);
		}
		const float BoundsTolerance = GrabberHitBoundsToleranceCm + Target->GetServerGrabToleranceCm() + MovingExtraCm;
		const bool bOnTarget = TargetActor->GetComponentsBoundingBox(true).ExpandBy(BoundsTolerance).IsInside(HitLocation);

		bool bLineOfSight = false;
		if (bInReach && bOnTarget)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(GrabberServerTrace), false, Character);
			bLineOfSight = GrabberServerSightClear(GetWorld(), ViewLocation, HitLocation, TargetActor, Params);
		}

		// A valid grab on a prop whose grab releases its lock: unlock it (released where it is, at rest), then take it
		const bool bFreeGrabPoint = Target->FindFreeGrabPoint(HitLocation) != INDEX_NONE;
		bool bUnlocked = false;
		if (bInReach && bOnTarget && bLineOfSight && bUnlockOnGrab && bFreeGrabPoint)
		{
			bUnlocked = TargetCrate->ReleaseLockForGrab();
		}

		if (bInReach && bOnTarget && bLineOfSight)
		{
			const int32 Index = Target->AddHolder(this, HitLocation, bBraceLock);
			if (Index != INDEX_NONE)
			{
				NetState.Grabbable = Target;
				NetState.GrabPointIndex = static_cast<int8>(Index);
				OverDistanceSeconds = -GrabberAutoDropStartGraceSeconds;
				bAccepted = true;
				UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s grabbed %s (point %d, %d/%d holders, %.0f kg, %s%s)"),
					*GetNameSafe(Character), *GetNameSafe(TargetActor), Index, Target->GetNumHolders(), Target->GetNumGrabPoints(),
					Target->GetMassKg(), Target->IsLifted() ? TEXT("lifted") : TEXT("drag"),
					bUnlocked ? TEXT(", out of its lock") : (bBraceLock ? TEXT(", bracing it in its lock") : TEXT("")));
				if (bUnlocked)
				{
					TargetCrate->OnGrabbedFromSecured.Broadcast(TargetCrate, Character);
				}
			}
			else if (bUnlocked)
			{
				// Should not happen (the point was free a moment ago): put the lock back where it was
				TargetCrate->SetSecured(true);
			}
		}

		if (!bAccepted)
		{
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s refused %s (reach %d, on target %d (tolerance %.0f cm), sight %d)"),
				*GetNameSafe(Character), *GetNameSafe(TargetActor), bInReach, bOnTarget, BoundsTolerance, bLineOfSight);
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
	if (!IsHolderAnchored())
	{
		ServerReleaseThrow(-1.f);
	}
	NetState.AckRequestId = RequestId;
	RefreshServerCarryState();
}

void UGrabberComponent::ServerThrowCharged_Implementation(uint8 RequestId, uint8 ChargeCentis)
{
	NoteServerRequestReceived(RequestId);
	if (!IsHolderAnchored())
	{
		ServerReleaseThrow(static_cast<float>(ChargeCentis) * 0.01f);
	}
	NetState.AckRequestId = RequestId;
	RefreshServerCarryState();
}

bool UGrabberComponent::IsHolderAnchored() const
{
	const ACharacter* Holder = GetCharacter();
	const UToTheMoonCharacterMovementComponent* HolderMove = Holder ? Cast<UToTheMoonCharacterMovementComponent>(Holder->GetCharacterMovement()) : nullptr;
	return HolderMove && HolderMove->IsAnchoredToHandle();
}

bool UGrabberComponent::IsHolderOutside() const
{
	const ACharacter* Holder = GetCharacter();
	const UToTheMoonCharacterMovementComponent* HolderMove = Holder ? Cast<UToTheMoonCharacterMovementComponent>(Holder->GetCharacterMovement()) : nullptr;
	return HolderMove && HolderMove->IsOutside();
}

void UGrabberComponent::ServerReleaseThrow(float ChargeSeconds)
{
	UGrabbableComponent* Grabbable = NetState.Grabbable;
	if (!Grabbable)
	{
		return;
	}
	const float Mass = Grabbable->GetMassKg();
	const bool bCanThrow = NetState.bLifted && Grabbable->GetNumHolders() == 1 && Mass > KINDA_SMALL_NUMBER && Mass <= MaxThrowMassKg;
	const float MassScale = Mass > KINDA_SMALL_NUMBER ? FMath::Sqrt(FMath::Clamp(ThrowReferenceMassKg / Mass, 0.f, 1.f)) : 0.f;

	if (!IsHolderOutside() && Grabbable->UsesChargedThrow())
	{
		// Stage 11 (the life ring): inside, harder the longer Throw is held, straight along the view (it is meant to fly out
		// of the door into zero-g, where a lob would carry it over the floater's head)
		if (bCanThrow)
		{
			const float Charge = FMath::Clamp(FMath::Max(ChargeSeconds, 0.f) / FMath::Max(Grabbable->ChargedThrowFullSeconds, 0.1f), 0.f, 1.f);
			const float Speed = FMath::Lerp(Grabbable->ChargedThrowMinSpeedCmS, Grabbable->ChargedThrowMaxSpeedCmS, Charge);
			UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s threw %s (Throw held %.2f s): %.0f cm/s"), *GetNameSafe(GetOwner()),
				*GetNameSafe(Grabbable->GetOwner()), ChargeSeconds, Speed);
			if (UPrimitiveComponent* ThrownBody = Grabbable->GetPhysicsBody(); ThrownBody && ThrownBody->IsSimulatingPhysics())
			{
				// From the hand's own velocity (not the hold spring's), then the throw
				const ACharacter* Thrower = GetCharacter();
				ThrownBody->SetPhysicsLinearVelocity(Thrower ? Thrower->GetVelocity() : FVector::ZeroVector);
				ThrownBody->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
			}
			ReleaseInternal(EGrabReleaseReason::Thrown, GetViewRotation().Vector() * Speed);
		}
		else
		{
			ReleaseInternal(EGrabReleaseReason::Dropped, FVector::ZeroVector);
		}
		return;
	}

	if (!IsHolderOutside())
	{
		// Inside: the throw as always (on the press)
		if (bCanThrow)
		{
			FRotator Aim = GetViewRotation();
			Aim.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch) + ThrowUpAngleDeg, -89.f, 89.f);
			ReleaseInternal(EGrabReleaseReason::Thrown, Aim.Vector() * ThrowSpeedCmS * MassScale);
		}
		else
		{
			ReleaseInternal(EGrabReleaseReason::Dropped, FVector::ZeroVector);
		}
		return;
	}

	// Outside, weightless: a tap lets go gently (the hand's velocity, a nudge along the view); a held Throw throws, gentler
	// than inside and straight along the view (no lob in zero-g)
	UPrimitiveComponent* Body = Grabbable->GetPhysicsBody();
	const FVector Forward = GetViewRotation().Vector();
	if (!bCanThrow || ChargeSeconds < OutsideThrowTapSeconds)
	{
		ReleaseInternal(EGrabReleaseReason::Dropped, FVector::ZeroVector);	// outside: leaves with the holder's velocity
		if (Body && Body->IsSimulatingPhysics() && OutsideLetGoForwardCmS > 0.f)
		{
			Body->AddImpulse(Forward * OutsideLetGoForwardCmS, NAME_None, true);
		}
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s let go of %s outside (Throw %s): drifts at %.0f cm/s"), *GetNameSafe(GetOwner()),
			*GetNameSafe(Grabbable->GetOwner()), ChargeSeconds < 0.f ? TEXT("press") : *FString::Printf(TEXT("tap %.2f s"), ChargeSeconds),
			Body ? Body->GetPhysicsLinearVelocity().Size() : 0.f);
		return;
	}
	const float Range = FMath::Max(OutsideThrowFullChargeSeconds - OutsideThrowTapSeconds, 0.05f);
	const float Charge = FMath::Clamp((ChargeSeconds - OutsideThrowTapSeconds) / Range, 0.f, 1.f);
	const float Speed = FMath::Lerp(OutsideThrowMinSpeedCmS, OutsideThrowMaxSpeedCmS, Charge) * MassScale;
	if (Body && Body->IsSimulatingPhysics())
	{
		// From the hand's own velocity (not the hold spring's), then the throw
		const ACharacter* Holder = GetCharacter();
		Body->SetPhysicsLinearVelocity(Holder ? Holder->GetVelocity() : FVector::ZeroVector);
		Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s threw %s outside (Throw held %.2f s): %.0f cm/s"), *GetNameSafe(GetOwner()),
		*GetNameSafe(Grabbable->GetOwner()), ChargeSeconds, Speed);
	ReleaseInternal(EGrabReleaseReason::Thrown, Forward * Speed);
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

	// Not the player's choice: the owning client learns of it a ping later, so both sides un-ignore the crate late
	bServerInitiatedRelease = Reason != EGrabReleaseReason::Dropped && Reason != EGrabReleaseReason::Thrown;

	// R3 set-down mark: the crate hears how it left the hands (a Drop by the last holder, a throw, a forced release)
	if (ACargoCrate* ReleasedCrate = Cast<ACargoCrate>(Grabbable->GetOwner()))
	{
		ReleasedCrate->NoteHandRelease(Reason, Grabbable->GetNumHolders() <= 1);
	}

	Grabbable->RemoveHolder(this);

	UPrimitiveComponent* Body = Grabbable->GetPhysicsBody();
	if (Body && Body->IsSimulatingPhysics())
	{
		if (!ThrowVelocity.IsNearlyZero())
		{
			Body->AddImpulse(ThrowVelocity, NAME_None, true);
		}
		// F6a: let go while outside (floating, no rail in reach): the item leaves gently with the holder's own velocity
		const ACharacter* Holder = GetCharacter();
		const UToTheMoonCharacterMovementComponent* HolderMove = Holder ? Cast<UToTheMoonCharacterMovementComponent>(Holder->GetCharacterMovement()) : nullptr;
		if (Reason == EGrabReleaseReason::Dropped && HolderMove && HolderMove->IsOutside())
		{
			Body->SetPhysicsLinearVelocity(HolderMove->Velocity);
			Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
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

bool UGrabberComponent::ServerGiveToHands(UGrabbableComponent* Target)
{
	using namespace GrabberComponentLocal;

	ACharacter* Character = GetCharacter();
	AActor* TargetActor = Target ? Target->GetOwner() : nullptr;
	if (!HasOwnerAuthority() || !Character || !TargetActor || !GetWorld())
	{
		return false;
	}

	const UPrimitiveComponent* Body = Target->GetPhysicsBody();
	const TCHAR* Refusal = nullptr;
	if (NetState.Grabbable)
	{
		Refusal = TEXT("hands full");
	}
	else if (Target->IsHeld())
	{
		Refusal = TEXT("already held");
	}
	else if (Target->IsGrabBlocked())
	{
		Refusal = TEXT("secured");
	}
	else if (!Body || !Body->IsSimulatingPhysics())
	{
		Refusal = TEXT("not simulating");
	}
	else if (!Target->CanLiftWith(1, LiftCapacityKg))
	{
		Refusal = UGrabbableComponent::CanLift(LiftCapacityKg, Target->GetMassKg()) ? TEXT("a two-person lift") : TEXT("too heavy to lift alone");
	}
	else
	{
		const FBox Bounds = TargetActor->GetComponentsBoundingBox(true);
		const FVector ViewLocation = GetViewLocation();
		if (!Bounds.IsValid || FVector::Dist(Bounds.GetClosestPointTo(ViewLocation), ViewLocation) > GiveToHandsReachCm)
		{
			Refusal = TEXT("out of reach");
		}
	}

	if (Refusal)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s: could not be handed %s (%s)"), *GetNameSafe(Character), *GetNameSafe(TargetActor), Refusal);
		return false;
	}

	// Same server state as an accepted ServerGrab. AckRequestId is left alone: no client request is answered, so a
	// prediction the owning client has in flight still ends on its own ack (or timeout) and then shows this hold.
	const int32 Index = Target->AddHolder(this, GetViewLocation());
	if (Index == INDEX_NONE)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s: could not be handed %s (no free grab point)"), *GetNameSafe(Character), *GetNameSafe(TargetActor));
		return false;
	}
	NetState.Grabbable = Target;
	NetState.GrabPointIndex = static_cast<int8>(Index);
	OverDistanceSeconds = -GrabberAutoDropStartGraceSeconds;
	RefreshServerCarryState();

	UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s was handed %s (point %d, %.1f kg, %s)"), *GetNameSafe(Character), *GetNameSafe(TargetActor),
		Index, Target->GetMassKg(), Target->IsLifted() ? TEXT("lifted") : TEXT("drag"));
	return true;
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
	InOut.bLifted = Grabbable->CanLiftWith(NumHolders, TotalCapacityKg);
	// Stage 14d: a two-person lift (the canoe, 35 kg) blocks jumping like a crate over one player's capacity
	InOut.bBlockJump = Mass > LiftCapacityKg || Grabbable->MinHoldersToLift > 1;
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
			// Keep ignoring until it no longer overlaps us, so a drop at our feet does not shove the character. After a
			// release the server made (reset, slip), also for a minimum time: the client's copy of the crate can still be
			// where it was held while the server's has moved, and walking into that stale copy snaps the client back.
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			const double MinIgnore = bServerInitiatedRelease ? ServerReleaseIgnoreSeconds : 0.0;
			FPendingUnignore& Pending = PendingUnignore.AddDefaulted_GetRef();
			Pending.Actor = OldIgnored;
			Pending.MinTime = Now + MinIgnore;
			Pending.Deadline = Now + FMath::Max(GrabberUnignoreTimeoutSeconds, MinIgnore);
		}
		if (NewIgnored && Capsule)
		{
			Capsule->IgnoreActorWhenMoving(NewIgnored, true);
			SetCrateCapsuleCollisionIgnored(NewIgnored, true);
			PendingUnignore.RemoveAll([NewIgnored](const FPendingUnignore& Entry) { return Entry.Actor.Get() == NewIgnored; });
		}
		IgnoredActor = NewIgnored;
	}
	bServerInitiatedRelease = false;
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
		if ((!bOverlapping && Now >= PendingUnignore[Index].MinTime) || Now >= PendingUnignore[Index].Deadline)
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
	if (!State.bLifted)
	{
		return EHoldMode::Drag;
	}
	return State.NumHolders <= 1 ? EHoldMode::Camera : EHoldMode::Tether;
}

FVector UGrabberComponent::ComputeHandleLocalPoint(const UGrabbableComponent* Grabbable, int32 GrabPointIndex, EHoldMode Mode) const
{
	const UPrimitiveComponent* Body = Grabbable ? Grabbable->GetPhysicsBody() : nullptr;
	if (!Body)
	{
		return FVector::ZeroVector;
	}
	const FTransform& BodyTransform = Body->GetComponentTransform();
	FVector LocalPoint = BodyTransform.InverseTransformPosition(Grabbable->GetGrabPointWorld(GrabPointIndex));
	if (Mode == EHoldMode::Drag && Body->IsSimulatingPhysics())
	{
		// Pull low: a horizontal pull high on the crate's end flips it onto that end when the far edge snags (issue G).
		// Pivot is the bottom centre for crates, so local Z is the height above the crate's base.
		const FVector LocalCom = BodyTransform.InverseTransformPosition(Body->GetCenterOfMass());
		LocalPoint.Z = FMath::Min(LocalPoint.Z, LocalCom.Z * DragPullHeightRatio);
	}
	return LocalPoint;
}

FVector UGrabberComponent::GetHandlePointWorld(const UGrabbableComponent* Grabbable) const
{
	const UPrimitiveComponent* Body = Grabbable ? Grabbable->GetPhysicsBody() : nullptr;
	return Body ? Body->GetComponentTransform().TransformPosition(HandleLocalPoint) : FVector::ZeroVector;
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
		bHandleAims = false;
		bHasLastHandleTarget = false;
		return;
	}

	const bool bUsesHandle = Mode != EHoldMode::Drag;
	// Held aim (the nozzle points where you look): only for a camera hold, picked up at the grab
	const bool bAims = Mode == EHoldMode::Camera && Grabbable->IsAimAlongView();
	if (HandleGrabbable.Get() == Grabbable && HandleGrabPointIndex == GrabPointIndex && HandleMode == Mode && bHandleAims == bAims
		&& (!bUsesHandle || (Handle && Handle->GetGrabbedComponent() == Body)))
	{
		return;
	}

	HandleLocalPoint = ComputeHandleLocalPoint(Grabbable, GrabPointIndex, Mode);
	const FVector GrabPoint = Body->GetComponentTransform().TransformPosition(HandleLocalPoint);

	if (!bUsesHandle)
	{
		// Drag: no spring. ApplyDragForce pulls the crate with a force we control (see DragMaxPullG): the handle's
		// drive could not beat floor friction once its pull was capped below the tipping force (crate trailed at 74 cm/s).
		if (Handle && Handle->GetGrabbedComponent())
		{
			Handle->ReleaseComponent();
		}
		Body->WakeAllRigidBodies();
		HandleGrabbable = Grabbable;
		HandleGrabPointIndex = GrabPointIndex;
		HandleMode = Mode;
		bHandleAims = false;
		bHasLastHandleTarget = false;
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
	// Stage 14d: the body's own carry feel (the tuba case wobbles: a softer, less damped angular spring)
	const float AngularStiffness = HoldAngularStiffness * Grabbable->HoldAngularStiffnessScale;
	HandleBaseAngularStiffness = AngularStiffness;
	// A soft carry (stiffness scale under 1) hangs from its grip like a pendulum: the drive's damping only works on the
	// body's own inertia, a third of its swing's about the grip (the tuba), so it needs a high ratio to settle
	const float DampingRatio = HoldAngularDampingRatio * Grabbable->HoldAngularDampingScale;
	HandleBaseAngularDampingRatio = Grabbable->HoldAngularStiffnessScale < 1.f ? FMath::Max(DampingRatio, SoftCarryMinAngularDampingRatio) : DampingRatio;
	HandleWobbleShare = 0.f;
	PhysicsHandle->SetAngularStiffness(AngularStiffness);
	PhysicsHandle->SetAngularDamping(GrabberDampingFromRatio(AngularStiffness, HandleBaseAngularDampingRatio));

	if (bAims)
	{
		// The handle drives the aim frame (AimLocalAxis = X) to the view: grab it at the frame's current world rotation,
		// so the hold starts where the prop is and turns it to the view through the angular spring
		const FQuat AimFrameNow = Body->GetComponentQuat() * Grabbable->GetAimLocalFrame();
		PhysicsHandle->GrabComponentAtLocationWithRotation(Body, NAME_None, GrabPoint, AimFrameNow.Rotator());
	}
	else if (Mode == EHoldMode::Camera)
	{
		// Upright, keeping the crate's current yaw relative to the view
		const float CrateYaw = Body->GetComponentRotation().Yaw;
		HandleYawOffsetDeg = FRotator::NormalizeAxis(CrateYaw - GetViewRotation().Yaw);
		const float GrabTiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Body->GetUpVector().Z, -1.0, 1.0)));
		if (GrabTiltDeg <= GrabberStandUpMaxTiltDeg)
		{
			// The joint frame is the body's own frame and the target its upright self, so the spring stands it up. Grabbing
			// with the upright rotation as the frame instead baked the lean at the grab into the joint, and the hold kept
			// that lean for the whole carry (2P: a tuba hung at a steady 31 degrees)
			PhysicsHandle->GrabComponentAtLocationWithRotation(Body, NAME_None, GrabPoint, Body->GetComponentRotation());
			PhysicsHandle->SetTargetRotation(FRotator(0.f, CrateYaw, 0.f));
		}
		else
		{
			// On its side or edge: held the way it was picked up
			PhysicsHandle->GrabComponentAtLocationWithRotation(Body, NAME_None, GrabPoint, FRotator(0.f, CrateYaw, 0.f));
		}
	}
	else
	{
		// Free rotation: co-lifts hang between the two handles
		PhysicsHandle->GrabComponentAtLocation(Body, NAME_None, GrabPoint);
	}
	Body->WakeAllRigidBodies();

	HandleGrabbable = Grabbable;
	HandleGrabPointIndex = GrabPointIndex;
	HandleMode = Mode;
	bHandleAims = bAims;

	// The handle starts where it grabbed; the target then moves toward the hold point at a limited speed
	LastHandleTarget = GrabPoint;
	bHasLastHandleTarget = true;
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
		// A prop with a hold clearance (the hull plate) stops short of the wall or hull in front instead of being pressed
		// into it (and jammed or flipped) when the holder stands closer than the hold distance
		if (Grabbable->GetHoldClearanceCm() > 0.f)
		{
			Target = ClampHoldTargetToClearance(Grabbable, Target);
		}
		if (bHandleAims && HandleGrabbable.Get() == Grabbable)
		{
			// Held aim: the aim frame (spout along X) follows the view, pitch included
			return FTransform(Grabbable->GetAimWorldFrame(ViewRotation), Target);
		}
		return FTransform(FRotator(0.f, ViewRotation.Yaw + HandleYawOffsetDeg, 0.f), Target);
	}

	// Tether / drag: keep the held point at a set distance in whatever direction it already is
	const FVector GrabPoint = (HandleGrabbable.Get() == Grabbable) ? GetHandlePointWorld(Grabbable) : Grabbable->GetGrabPointWorld(GrabPointIndex);
	FVector Flat = GrabPoint - PawnLocation;
	Flat.Z = 0.f;
	const FVector Direction = Flat.SizeSquared() > 1.f ? Flat.GetSafeNormal() : Character->GetActorForwardVector();
	FVector Target = PawnLocation + Direction * TetherDistanceCm;

	// Co-lift carries the end at hand height; a drag only pulls sideways (the floor takes the weight)
	const float FeetZ = PawnLocation.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Target.Z = (Mode == EHoldMode::Tether) ? FeetZ + TetherCarryHeightCm : GrabPoint.Z;
	return FTransform(FRotator::ZeroRotator, Target);
}

FVector UGrabberComponent::ClampHoldTargetToClearance(const UGrabbableComponent* Grabbable, const FVector& Target) const
{
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::HoldClearance);
	const UWorld* World = GetWorld();
	const UPrimitiveComponent* Body = Grabbable ? Grabbable->GetPhysicsBody() : nullptr;
	const FVector Eye = GetViewLocation();
	const FVector ToTarget = Target - Eye;
	const float Reach = ToTarget.Size();
	const float Clearance = Grabbable ? Grabbable->GetHoldClearanceCm() : 0.f;
	if (!World || !Body || Reach < 1.f || Clearance <= 0.f)
	{
		return Target;
	}
	const FVector Direction = ToTarget / Reach;

	// How far the prop's front reaches past the held point along the view: its box's support along the view, plus where
	// the box centre sits relative to the held point. The held point stops that much further back.
	const FQuat Rotation = Body->GetComponentQuat();
	const FBox LocalBox = Body->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, Body->GetComponentScale())).GetBox();
	const FVector Extent = LocalBox.GetExtent();
	const float Support = FMath::Abs(FVector::DotProduct(Rotation.GetAxisX(), Direction)) * Extent.X
		+ FMath::Abs(FVector::DotProduct(Rotation.GetAxisY(), Direction)) * Extent.Y
		+ FMath::Abs(FVector::DotProduct(Rotation.GetAxisZ(), Direction)) * Extent.Z;
	const FVector BoxCentre = Body->GetComponentLocation() + Rotation.RotateVector(LocalBox.GetCenter());
	const FVector HeldPoint = HandleGrabbable.Get() == Grabbable ? GetHandlePointWorld(Grabbable) : BoxCentre;
	const float FrontDepth = FMath::Max(0.f, Support + FVector::DotProduct(BoxCentre - HeldPoint, Direction));

	// What the prop itself would hit (its own collision channel and responses: the hull's collision, whatever it does
	// with Visibility). Only fixed, physical geometry counts: loose props (a dangling lanyard tool) and query-only boxes
	// (Use boxes, triggers) are skipped.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GrabHoldClearance), false, GetOwner());
	Params.AddIgnoredActor(Grabbable->GetOwner());
	const FCollisionResponseParams Responses(Body->GetCollisionResponseToChannels());
	const FVector End = Eye + Direction * (Reach + Clearance + FrontDepth);
	for (int32 Try = 0; Try < 6; ++Try)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Eye, End, Body->GetCollisionObjectType(), Params, Responses))
		{
			return Target;
		}
		UPrimitiveComponent* HitComponent = Hit.GetComponent();
		if (HitComponent && (HitComponent->IsSimulatingPhysics() || HitComponent->GetCollisionEnabled() == ECollisionEnabled::QueryOnly))
		{
			Params.AddIgnoredComponent(HitComponent);
			continue;
		}
		const float Allowed = FMath::Max(Hit.Distance - Clearance - FrontDepth, MinClearHoldCm);
		return Allowed < Reach ? Eye + Direction * Allowed : Target;
	}
	return Target;
}

void UGrabberComponent::UpdateHandleTarget(float DeltaTime)
{
	UGrabbableComponent* Grabbable = HandleGrabbable.Get();
	if (!Grabbable || HandleMode == EHoldMode::None || (HandleMode != EHoldMode::Drag && !Handle))
	{
		return;
	}

	// Where the holder wants the held point (also what the "slipped" check measures against)
	const FTransform Desired = ComputeHoldTarget(Grabbable, HandleGrabPointIndex, HandleMode);
	const FVector HeldPoint = GetHandlePointWorld(Grabbable);

	// A hose (UHoseTetherComponent) keeps the hold inside its length, the same way here and on the server, so the
	// holder's own copy never hangs past the end of the hose and snaps back. Walking on past it is the "slipped" check
	// below, with the hose's shorter slip distance: it is pulled out of your hands.
	const bool bDrag = HandleMode == EHoldMode::Drag;
	float SlipDistance = bDrag ? DragSlipDistanceCm : AutoDropDistanceCm;
	FVector ConstrainedTarget = Desired.GetLocation();
	Grabbable->ConstrainHoldTarget(ConstrainedTarget, HandleLocalPoint, SlipDistance);

	if (bDrag)
	{
		ApplyDragForce(Grabbable, ConstrainedTarget, HeldPoint);
	}
	else
	{
		// Limit how fast the target moves. On the server a remote holder's position jumps when its moves arrive in a
		// burst (lag, loss); the handle's kinematic body then moves at that burst speed and its damping kicks the crate (E).
		FVector TargetLocation = ConstrainedTarget;
		if (bHasLastHandleTarget && DeltaTime > 0.f)
		{
			TargetLocation = LastHandleTarget + (TargetLocation - LastHandleTarget).GetClampedToMaxSize(HoldTargetMaxSpeedCmS * DeltaTime);
		}
		LastHandleTarget = TargetLocation;
		bHasLastHandleTarget = true;
		Handle->SetTargetLocationAndRotation(TargetLocation, Desired.Rotator());
	}

	// A held crate must never fall asleep (a sleeping body ignores the moving handle target)
	UPrimitiveComponent* Body = Grabbable->GetPhysicsBody();
	if (Body && Body->IsSimulatingPhysics() && !Body->IsAnyRigidBodyAwake())
	{
		Body->WakeAllRigidBodies();
	}

	// Run wherever the handle runs (server, and the owning client's predicted solo hold) so both copies behave alike
	if (HandleMode == EHoldMode::Drag)
	{
		ApplyUprightDrive(Grabbable, DragUprightStiffness, DragUprightDampingRatio);
	}
	else if (HandleMode == EHoldMode::Tether && NetState.bLifted && NetState.NumHolders >= 2)
	{
		ApplyUprightDrive(Grabbable, CoLiftUprightStiffness, CoLiftUprightDampingRatio);
	}
	else if (HandleMode == EHoldMode::Camera && !bHandleAims)
	{
		ApplyCarryWobbleLimit(Grabbable);
	}
	LimitHeldRelativeSpeed(Grabbable);

	if (!HasOwnerAuthority())
	{
		return;
	}

	// "It slipped": the crate is snagged too far from where the holder wants it
	// A drag tows the crate right at the tether point (the force servo keeps the gap to a few cm), so a much shorter
	// gap already means it is stuck: slip about half a second after a stall instead of a second.
	const float SlipGrace = bDrag ? DragSlipGraceSeconds : AutoDropGraceSeconds;
	FVector Error = HeldPoint - Desired.GetLocation();
	if (bDrag)
	{
		Error.Z = 0.f;
	}
	if (Error.SizeSquared() > FMath::Square(SlipDistance))
	{
		OverDistanceSeconds += DeltaTime;
		if (OverDistanceSeconds > SlipGrace && !bDrag && Grabbable->GetTeleportOnSnag())
		{
			// Snagged while it must come along (a plate through the docking reel-in): back into the hands, not dropped
			if (AActor* HeldActor = Grabbable->GetOwner())
			{
				const FVector Move = Desired.GetLocation() - HeldPoint;
				HeldActor->SetActorLocation(HeldActor->GetActorLocation() + Move, false, nullptr, ETeleportType::ResetPhysics);
				if (UPrimitiveComponent* SnagBody = Grabbable->GetPhysicsBody())
				{
					SnagBody->WakeAllRigidBodies();
				}
				UE_LOG(LogCargoPhysics, Log, TEXT("[Grab] %s: %s snagged %.0f cm away; moved back into the hands (it comes along)"),
					*GetNameSafe(GetOwner()), *GetNameSafe(HeldActor), Move.Size());
			}
			OverDistanceSeconds = 0.f;
			LastHandleTarget = Desired.GetLocation();
		}
		else if (OverDistanceSeconds > SlipGrace)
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

	if ((NetState.Grabbable || GetEffectiveState().Grabbable) && GetWorld())
	{
		LastHoldTime = GetWorld()->GetTimeSeconds();
	}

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
// Upright drive (co-lift on the server; drag wherever the handle runs) and held speed limit

void UGrabberComponent::ApplyUprightDrive(UGrabbableComponent* Grabbable, float Stiffness, float DampingRatio)
{
	using namespace GrabberComponentLocal;

	if (!Grabbable || Stiffness <= 0.f)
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

	// Damping kept under what one frame can take (past 1/dt it would flip the spin's sign each frame: a stiff drive at 30 Hz)
	const UWorld* World = GetWorld();
	const float Dt = World ? World->GetDeltaSeconds() : 0.f;
	const float Damping = FMath::Min(GrabberDampingFromRatio(Stiffness, DampingRatio), Dt > 0.f ? 0.9f / Dt : TNumericLimits<float>::Max());
	const FVector AngularAccel = (Axis * (Stiffness * Angle) - AngularVelocity * Damping).GetClampedToMaxSize(GrabberMaxUprightAccel);
	// Acceleration change: mass and inertia independent, like the hold spring
	Body->AddTorqueInRadians(AngularAccel, NAME_None, true);
}

void UGrabberComponent::ApplyCarryWobbleLimit(UGrabbableComponent* Grabbable)
{
	using namespace GrabberComponentLocal;

	const UPrimitiveComponent* Body = Grabbable ? Grabbable->GetPhysicsBody() : nullptr;
	if (!Body || !Handle || CarryWobbleStiffness <= HandleBaseAngularStiffness)
	{
		return;
	}
	// The handle's own (implicit) angular drive stiffens in past the cone: an explicit upright torque strong enough to
	// hold the tuba through a 180 degree turn in half a second (about 4 g at its grip) was unstable at 30 Hz, and capped
	// it still swung to 72 degrees (headless carry test)
	const float TiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Body->GetUpVector().Z, -1.0, 1.0)));
	const float Cone = FMath::Min(CarryWobbleConeDeg, CarryWobbleLimitDeg - 1.f);
	const float Share = FMath::SmoothStep(Cone, CarryWobbleLimitDeg, TiltDeg);
	if (FMath::Abs(Share - HandleWobbleShare) < GrabberWobbleShareStep && !(Share == 0.f && HandleWobbleShare > 0.f) && !(Share == 1.f && HandleWobbleShare < 1.f))
	{
		return;
	}
	HandleWobbleShare = Share;
	const float Stiffness = FMath::Lerp(HandleBaseAngularStiffness, CarryWobbleStiffness, Share);
	const float Ratio = FMath::Lerp(HandleBaseAngularDampingRatio, FMath::Max(CarryWobbleDampingRatio, HandleBaseAngularDampingRatio), Share);
	Handle->SetAngularStiffness(Stiffness);
	Handle->SetAngularDamping(GrabberDampingFromRatio(Stiffness, Ratio));
}

float UGrabberComponent::GetDragFrictionCoefficient(const UPrimitiveComponent* Body)
{
	// The crate's own material (the floor's is unknown here; the controller's feedback term absorbs the difference)
	const FBodyInstance* BodyInstance = Body ? Body->GetBodyInstance() : nullptr;
	const UPhysicalMaterial* Material = BodyInstance ? BodyInstance->GetSimplePhysicalMaterial() : nullptr;
	return Material ? FMath::Clamp(Material->Friction, 0.f, 2.f) : 0.7f;
}

void UGrabberComponent::ApplyDragForce(UGrabbableComponent* Grabbable, const FVector& DesiredPoint, const FVector& HeldPoint)
{
	UPrimitiveComponent* Body = Grabbable ? Grabbable->GetPhysicsBody() : nullptr;
	const ACharacter* Character = GetCharacter();
	if (!Body || !Body->IsSimulatingPhysics() || !Character)
	{
		return;
	}
	const float Gravity = GetWorld() ? FMath::Abs(GetWorld()->GetGravityZ()) : 980.f;

	// Horizontal velocity servo on the held point: move with the holder, plus close the gap to where the tether wants it.
	// Velocities are world space, not relative to the ship's floor: the ship never moves (launches move the sky), so the
	// two are the same. Revisit if crates ever ride a moving base.
	FVector HolderVelocity = Character->GetVelocity();
	HolderVelocity.Z = 0.f;
	FVector PointVelocity = Body->GetPhysicsLinearVelocityAtPoint(HeldPoint);
	PointVelocity.Z = 0.f;
	FVector Gap = DesiredPoint - HeldPoint;
	Gap.Z = 0.f;
	const FVector WantedVelocity = (HolderVelocity + Gap * DragPositionGain).GetClampedToMaxSize(DragMaxSpeedCmS);

	FVector Accel = (WantedVelocity - PointVelocity) / FMath::Max(DragResponseSeconds, 0.02f);

	// Feed-forward the floor friction in the direction we want to slide (mass independent: mu x g), so the crate keeps
	// up with the holder instead of trailing by friction / gain
	const float Friction = GetDragFrictionCoefficient(Body);
	if (!WantedVelocity.IsNearlyZero(1.f))
	{
		Accel += WantedVelocity.GetSafeNormal() * (Friction * Gravity);
	}

	// Cap: friction plus DragMaxPullG. Pulled low (DragPullHeightRatio) that stays well under the force that tips the
	// crate onto its end, so a real snag makes it slip (the slip check) instead of flipping it (issue G).
	Accel = Accel.GetClampedToMaxSize((Friction + DragMaxPullG) * Gravity);

	// Several holders dragging: each servo pulls its own grab point with its share, so the crate gets one servo's worth in
	// total (two full servos fought each other and doubled the pull past the tip-over limit). Each still steers its end.
	const int32 NumDragHolders = FMath::Max(1, Grabbable->GetNumHolders());
	Body->AddForceAtLocation(Accel * (Body->GetMass() / NumDragHolders), HeldPoint);
}

void UGrabberComponent::LimitHeldRelativeSpeed(UGrabbableComponent* Grabbable)
{
	UPrimitiveComponent* Body = Grabbable ? Grabbable->GetPhysicsBody() : nullptr;
	const ACharacter* Character = GetCharacter();
	if (!Body || !Body->IsSimulatingPhysics() || !Character || HeldMaxRelativeSpeedCmS <= 0.f)
	{
		return;
	}

	// A crate pinned against a door frame stretches the hold spring; when it pops free the spring slings it at
	// several thousand cm/s (issue E). Hands cannot move a crate that fast relative to the body: cap it here.
	const FVector HolderVelocity = Character->GetVelocity();
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const FVector Relative = Velocity - HolderVelocity;
	if (Relative.SizeSquared() > FMath::Square(HeldMaxRelativeSpeedCmS))
	{
		Body->SetPhysicsLinearVelocity(HolderVelocity + Relative.GetClampedToMaxSize(HeldMaxRelativeSpeedCmS));
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Grab] %s: held %s moved %.0f cm/s relative to holder, limited to %.0f (%s)"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Grabbable->GetOwner()), Relative.Size(), HeldMaxRelativeSpeedCmS,
			HasOwnerAuthority() ? TEXT("server") : TEXT("client hold"));
	}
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
