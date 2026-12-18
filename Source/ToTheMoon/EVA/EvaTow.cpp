// Copyright Epic Games, Inc. All Rights Reserved.

// F6c "Rescue without the life ring" (Docs/EVA_Plan.md "Adrift (F6c)"): a spacewalker outside grabs an adrift crewmate and
// brings them back. physics-netcode. Members of UToTheMoonCharacterMovementComponent and FEvaMovementSim, kept here so
// the shared movement files only have the hooks.
//
// How it moves (every machine, in the towed person's own predicted EVA_Float move): a damped hand-hold. The towed
// velocity turns toward the rescuer's (TowDragPerSecond), they never close in nearer than TowMinDistanceCm and never
// trail farther than TowLeashCm (a stretched hold is taken in at TowCatchUpSpeedCmS over the rescuer's own speed). Each
// machine tows against its own copy of the rescuer: the server against the real one, the towed owner against its
// simulated proxy, a ping late. So the server takes the towed owner's position within TowClientTrustCm (and for
// TowReleaseTrustSeconds after the release) instead of correcting it: no rubber-banding, and other players see the
// towed body trail a little farther, which a hand-hold hides. The rescuer moves exactly as before (rails, reel).
//
// Who decides: the server (grab, release, the end rules). The towed owner applies the release velocity when it hears of
// it (OnRep_EvaTowState); the trust window covers the ping.

#include "ToTheMoonCharacterMovementComponent.h"
#include "EVA/EvaMovement.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPerf.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaGameplayAccess.h"
#include "Physics/GrabberComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"

namespace TTMEvaTowLocal
{
	/** A crew member another spacewalker may take: floating outside, no line clipped, not held or holding anyone. */
	bool TTMEvaTowIsTakeable(const ACharacter* Target)
	{
		const UToTheMoonCharacterMovementComponent* Move = Target ? Cast<UToTheMoonCharacterMovementComponent>(Target->GetCharacterMovement()) : nullptr;
		const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Target);
		return Move && Tether && Move->IsFloating() && !Tether->IsClipped() && !Move->IsEvaTowed() && !Move->IsEvaTowing();
	}

	/** Static hull between two points (pawns, props and see-through boxes never count; level geometry only). */
	bool TTMEvaTowSightBlocked(const UWorld* World, const FVector& From, const FVector& To, const AActor* A, const AActor* B)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EvaTowSight), false, A);
		Params.AddIgnoredActor(B);
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		return World->LineTraceTestByObjectType(From, To, Objects, Params);
	}

	float TTMEvaTowCapsuleRadius(const ACharacter* Character)
	{
		const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
		return Capsule ? Capsule->GetScaledCapsuleRadius() : 35.0f;
	}

	UToTheMoonCharacterMovementComponent* TTMEvaTowMove(const ACharacter* Character)
	{
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// State (any side)

ACharacter* UToTheMoonCharacterMovementComponent::GetEvaTowTarget() const
{
	// Both halves must agree (they replicate on two actors and may arrive a bunch apart)
	ACharacter* Target = EvaTowTarget.Get();
	const UToTheMoonCharacterMovementComponent* TargetMove = IsValid(Target) ? TTMEvaTowLocal::TTMEvaTowMove(Target) : nullptr;
	return TargetMove && TargetMove->EvaTowState.Rescuer.Get() == CharacterOwner ? Target : nullptr;
}

ACharacter* UToTheMoonCharacterMovementComponent::GetEvaTowRescuer() const
{
	ACharacter* Rescuer = EvaTowState.Rescuer.Get();
	const UToTheMoonCharacterMovementComponent* RescuerMove = IsValid(Rescuer) ? TTMEvaTowLocal::TTMEvaTowMove(Rescuer) : nullptr;
	return RescuerMove && RescuerMove->EvaTowTarget.Get() == CharacterOwner ? Rescuer : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// Grab and let go (local input, server RPCs)

ACharacter* UToTheMoonCharacterMovementComponent::FindEvaTowCandidate() const
{
	using namespace TTMEvaTowLocal;
	UWorld* World = GetWorld();
	const APlayerController* PC = CharacterOwner ? Cast<APlayerController>(CharacterOwner->GetController()) : nullptr;
	const UGrabberComponent* Grabber = GetGrabber();
	if (!World || !PC || !Grabber || !IsOutside() || IsEvaTowing() || IsEvaTowed())
	{
		return nullptr;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye, View);
	const FVector Look = View.Vector();
	const float CosCone = FMath::Cos(FMath::DegreesToRadians(T.TowGrabConeDeg));

	ACharacter* Best = nullptr;
	float BestScore = -2.0f;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* Other = *It;
		if (Other == CharacterOwner || !TTMEvaTowIsTakeable(Other))
		{
			continue;
		}
		const FVector Centre = Other->GetActorLocation();
		const FVector ToOther = Centre - Eye;
		const float Distance = static_cast<float>(ToOther.Size());
		const float Radius = TTMEvaTowCapsuleRadius(Other);
		if (Distance - Radius > Grabber->ReachCm || Distance < KINDA_SMALL_NUMBER)
		{
			continue;
		}
		// In the view cone, or the view ray passes through their capsule (close up the cone is too narrow)
		const float Cos = static_cast<float>(FVector::DotProduct(ToOther / Distance, Look));
		const float Along = static_cast<float>(FVector::DotProduct(ToOther, Look));
		const float Miss = static_cast<float>((ToOther - Look * Along).Size());
		if (Cos < CosCone && !(Along > 0.0f && Miss <= Radius))
		{
			continue;
		}
		if (Cos <= BestScore || TTMEvaTowSightBlocked(World, Eye, Centre, CharacterOwner, Other))
		{
			continue;
		}
		BestScore = Cos;
		Best = Other;
	}
	return Best;
}

void UToTheMoonCharacterMovementComponent::ServerEvaTowGrab_Implementation(ACharacter* Target)
{
	ServerStartEvaTow(Target, TEXT("Grab"));
}

bool UToTheMoonCharacterMovementComponent::ServerStartEvaTow(ACharacter* Target, const TCHAR* Why)
{
	using namespace TTMEvaTowLocal;
	UWorld* World = GetWorld();
	if (!World || !CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return false;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const UGrabberComponent* Grabber = GetGrabber();
	UToTheMoonCharacterMovementComponent* TargetMove = TTMEvaTowMove(Target);
	const TCHAR* Refused = nullptr;
	if (!IsOutside())
	{
		Refused = TEXT("the rescuer is not outside");
	}
	else if (IsEvaTowing() || IsEvaTowed())
	{
		Refused = TEXT("already in a tow");
	}
	else if ((Grabber && Grabber->IsHolding()) || GetPassengerCarryMode() != ETTMPassengerCarryMode::None)
	{
		Refused = TEXT("hands full");
	}
	else if (!Target || Target == CharacterOwner || !TargetMove || !TTMEvaTowIsTakeable(Target))
	{
		Refused = TEXT("not an adrift crewmate (floating, unclipped, not held)");
	}
	else
	{
		const float Reach = (Grabber ? Grabber->ReachCm : 200.0f) + TTMEvaTowCapsuleRadius(Target) + T.TowGrabExtraReachCm;
		const float Distance = static_cast<float>(FVector::Dist(CharacterOwner->GetActorLocation(), Target->GetActorLocation()));
		if (Distance > Reach)
		{
			Refused = TEXT("out of reach");
		}
		else if (TTMEvaTowSightBlocked(World, CharacterOwner->GetActorLocation(), Target->GetActorLocation(), CharacterOwner, Target))
		{
			Refused = TEXT("the hull is in the way");
		}
	}
	if (Refused)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] Tow refused: %s -> %s (%s)."), *GetNameSafe(CharacterOwner), *GetNameSafe(Target), Refused);
		return false;
	}

	EvaTowTarget = Target;
	TargetMove->EvaTowState.Rescuer = CharacterOwner;
	++TargetMove->EvaTowState.Serial;
	TargetMove->EvaTowState.bReleaseVelocity = false;
	TargetMove->EvaTowState.ReleaseVelocity = FVector::ZeroVector;
	TargetMove->EvaTowStretchedSince = -1.0;
	UE_LOG(LogEVA, Log, TEXT("[EVA] Tow: %s takes %s's hand (%s, %.0f cm apart)."), *GetNameSafe(CharacterOwner), *GetNameSafe(Target), Why,
		FVector::Dist(CharacterOwner->GetActorLocation(), Target->GetActorLocation()));
	return true;
}

void UToTheMoonCharacterMovementComponent::RequestEvaTowRelease(float ChargeSeconds)
{
	if (!CharacterOwner || !CharacterOwner->IsLocallyControlled() || !IsEvaTowing())
	{
		return;
	}
	const uint8 ChargeCentis = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(ChargeSeconds * 100.0f), 0, 255));
	ServerEvaTowRelease(ChargeCentis);
}

void UToTheMoonCharacterMovementComponent::ServerEvaTowRelease_Implementation(uint8 ChargeCentis)
{
	using namespace TTMEvaTowLocal;
	ACharacter* Target = GetEvaTowTarget();
	UToTheMoonCharacterMovementComponent* TargetMove = TTMEvaTowMove(Target);
	if (!CharacterOwner || !TargetMove)
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const UGrabberComponent* Grabber = GetGrabber();
	const float TapSeconds = Grabber ? Grabber->OutsideThrowTapSeconds : 0.3f;
	const float FullSeconds = Grabber ? Grabber->OutsideThrowFullChargeSeconds : 1.0f;
	const float ChargeSeconds = static_cast<float>(ChargeCentis) / 100.0f;
	const FVector Forward = CharacterOwner->GetBaseAimRotation().Vector();
	FVector Release;
	const TCHAR* How;
	if (ChargeSeconds < TapSeconds)
	{
		// A gentle let-go: they keep drifting as they were, nudged a little ahead (the grabber's outside let-go)
		Release = TargetMove->Velocity + Forward * (Grabber ? Grabber->OutsideLetGoForwardCmS : 30.0f);
		How = TEXT("let go");
	}
	else
	{
		const float Alpha = FMath::Clamp((ChargeSeconds - TapSeconds) / FMath::Max(FullSeconds - TapSeconds, 0.05f), 0.0f, 1.0f);
		const float MinSpeed = Grabber ? Grabber->OutsideThrowMinSpeedCmS : 150.0f;
		const float MaxSpeed = Grabber ? Grabber->OutsideThrowMaxSpeedCmS : 400.0f;
		Release = Velocity + Forward * (FMath::Lerp(MinSpeed, MaxSpeed, Alpha) * T.TowThrowScale);
		How = TEXT("thrown");
	}
	TargetMove->ServerEndEvaTow(true, Release, How);
}

void UToTheMoonCharacterMovementComponent::ServerEndEvaTow(bool bSetVelocity, const FVector& NewVelocity, const TCHAR* Why)
{
	using namespace TTMEvaTowLocal;
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || !EvaTowState.Rescuer)
	{
		return;
	}
	ACharacter* Rescuer = EvaTowState.Rescuer.Get();
	if (UToTheMoonCharacterMovementComponent* RescuerMove = TTMEvaTowMove(Rescuer))
	{
		if (RescuerMove->EvaTowTarget.Get() == CharacterOwner)
		{
			RescuerMove->EvaTowTarget = nullptr;
		}
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	EvaTowState.Rescuer = nullptr;
	++EvaTowState.Serial;
	EvaTowState.bReleaseVelocity = bSetVelocity && IsFloating();
	EvaTowState.ReleaseVelocity = NewVelocity.GetClampedToMaxSize(T.FloatMaxSpeedCmS);
	if (EvaTowState.bReleaseVelocity)
	{
		Velocity = EvaTowState.ReleaseVelocity;
	}
	EvaTowStretchedSince = -1.0;
	EvaTowEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	UE_LOG(LogEVA, Log, TEXT("[EVA] Tow: %s lets go of %s (%s)%s."), *GetNameSafe(Rescuer), *GetNameSafe(CharacterOwner), Why,
		EvaTowState.bReleaseVelocity ? *FString::Printf(TEXT(", leaves at %.0f cm/s"), EvaTowState.ReleaseVelocity.Size()) : TEXT(""));
}

void UToTheMoonCharacterMovementComponent::OnRep_EvaTowState()
{
	if (!CharacterOwner || EvaTowState.Serial == EvaTowAppliedSerial)
	{
		return;
	}
	EvaTowAppliedSerial = EvaTowState.Serial;
	if (!CharacterOwner->IsLocallyControlled())
	{
		return;
	}
	// The towed owner: the release velocity (the server set its own copy when it let go; the trust window covers the ping)
	if (!EvaTowState.Rescuer && EvaTowState.bReleaseVelocity && IsFloating())
	{
		Velocity = EvaTowState.ReleaseVelocity;
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s (client): %s."), *GetNameSafe(CharacterOwner),
		EvaTowState.Rescuer ? *FString::Printf(TEXT("towed by %s"), *GetNameSafe(EvaTowState.Rescuer.Get())) : TEXT("let go"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Server checks, ignores, trust

void UToTheMoonCharacterMovementComponent::ServerUpdateEvaTow()
{
	using namespace TTMEvaTowLocal;
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || !EvaTowState.Rescuer)
	{
		return;
	}
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Tow);
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ACharacter* Rescuer = EvaTowState.Rescuer.Get();
	const UToTheMoonCharacterMovementComponent* RescuerMove = TTMEvaTowMove(Rescuer);
	const UGrabberComponent* RescuerGrabber = RescuerMove ? RescuerMove->GetGrabber() : nullptr;
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(CharacterOwner);
	const TCHAR* Why = nullptr;
	if (!IsValid(Rescuer) || !RescuerMove || RescuerMove->EvaTowTarget.Get() != CharacterOwner)
	{
		Why = TEXT("the rescuer is gone");
	}
	else if (!IsOutside())
	{
		Why = TEXT("back inside");
	}
	else if (!RescuerMove->IsOutside() && !TTMEvaAccess::IsInAirlockRoom(Rescuer, Rescuer->GetActorLocation()))
	{
		// The rescuer is back in the ship past the hold (walked in, or the tug's pickup teleport to the crew quarters):
		// in the hold they may still be dragging the towed person through the rear door, so that alone keeps the tow
		Why = TEXT("the rescuer is back inside");
	}
	else if (IsOnRail())
	{
		Why = TEXT("on a rail");
	}
	else if (Tether && Tether->IsClipped())
	{
		Why = TEXT("clipped on");
	}
	else if (RescuerGrabber && RescuerGrabber->IsHolding())
	{
		Why = TEXT("the rescuer took something else");
	}
	else if (FVector::Dist(Rescuer->GetActorLocation(), CharacterOwner->GetActorLocation()) > T.TowBreakDistanceCm)
	{
		if (EvaTowStretchedSince < 0.0)
		{
			EvaTowStretchedSince = Now;
		}
		else if (Now - EvaTowStretchedSince > T.TowBreakSeconds)
		{
			Why = TEXT("snagged: the hold broke");
		}
	}
	else
	{
		EvaTowStretchedSince = -1.0;
	}
	if (Why)
	{
		ServerEndEvaTow(false, FVector::ZeroVector, Why);
	}
}

void UToTheMoonCharacterMovementComponent::UpdateEvaTowIgnores()
{
	UPrimitiveComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return;
	}
	ACharacter* Other = GetEvaTowRescuer();
	if (!Other)
	{
		Other = GetEvaTowTarget();
	}
	AActor* Ignored = EvaTowIgnoredActor.Get();
	if (Ignored == Other)
	{
		return;
	}
	if (Ignored)
	{
		Capsule->IgnoreActorWhenMoving(Ignored, false);
	}
	if (Other)
	{
		Capsule->IgnoreActorWhenMoving(Other, true);
	}
	EvaTowIgnoredActor = Other;
}

bool UToTheMoonCharacterMovementComponent::ServerTrustsEvaTowClient(const FVector& ClientWorldLocation) const
{
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	if (T.TowClientTrustCm <= 0.0f || !UpdatedComponent || !IsServerForRemoteClient())
	{
		return false;
	}
	// Stage 11: hanging on the life ring is the same hand-hold against this machine's copy of the ring
	if (!IsEvaTowed() && !GetLifeRingHold())
	{
		const APlayerState* State = CharacterOwner ? CharacterOwner->GetPlayerState() : nullptr;
		const double RoundTrip = State ? FMath::Clamp(State->GetPingInMilliseconds() * 0.001, 0.0, 0.5) : 0.0;
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		if (Now - EvaTowEndTime > T.TowReleaseTrustSeconds + RoundTrip)
		{
			return false;
		}
	}
	return FVector::Dist(ClientWorldLocation, UpdatedComponent->GetComponentLocation()) <= T.TowClientTrustCm;
}

// ---------------------------------------------------------------------------------------------------------------------
// FEvaMovementSim: the hand-hold and the drift cap (in the predicted move)

void FEvaMovementSim::ApplyTowDrag(UToTheMoonCharacterMovementComponent& Move, const AActor& Rescuer, FVector& InOutVelocity, float DeltaSeconds)
{
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Tow);
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const FVector RescuerVelocity = Rescuer.GetVelocity();
	if (T.TowDragPerSecond > 0.0f)
	{
		InOutVelocity += (RescuerVelocity - InOutVelocity) * (1.0f - FMath::Exp(-T.TowDragPerSecond * DeltaSeconds));
	}
	// Never closing in on the rescuer (the capsules ignore each other while towing)
	const FVector ToMe = Move.UpdatedComponent->GetComponentLocation() - Rescuer.GetActorLocation();
	const float Distance = static_cast<float>(ToMe.Size());
	if (Distance < T.TowMinDistanceCm && Distance > KINDA_SMALL_NUMBER)
	{
		const FVector Out = ToMe / Distance;
		const float Closing = static_cast<float>(FVector::DotProduct(InOutVelocity - RescuerVelocity, Out));
		if (Closing < 0.0f)
		{
			InOutVelocity -= Out * Closing;
		}
	}
}

void FEvaMovementSim::ApplyTowLeash(UToTheMoonCharacterMovementComponent& Move, const AActor& Rescuer, float DeltaSeconds)
{
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Tow);
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const FVector Centre = Move.UpdatedComponent->GetComponentLocation();
	const FVector ToMe = Centre - Rescuer.GetActorLocation();
	const float Distance = static_cast<float>(ToMe.Size());
	if (Distance <= T.TowLeashCm || Distance < KINDA_SMALL_NUMBER)
	{
		return;
	}
	const FVector Out = ToMe / Distance;
	const FVector RescuerVelocity = Rescuer.GetVelocity();
	// Taken in no faster than the rescuer moves plus the catch-up speed, so the grab itself (and a snag) never yanks
	const float MaxStep = (static_cast<float>(RescuerVelocity.Size()) + T.TowCatchUpSpeedCmS) * DeltaSeconds;
	const FVector Delta = -Out * FMath::Min(Distance - T.TowLeashCm, MaxStep);
	FHitResult Hit(1.0f);
	Move.SafeMoveUpdatedComponent(Delta, Move.UpdatedComponent->GetComponentQuat(), true, Hit);
	if (Hit.IsValidBlockingHit())
	{
		Move.SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
	}
	// No speed away from the rescuer along the hand-hold (no bounce: a hand, not a line)
	const float Away = static_cast<float>(FVector::DotProduct(Move.Velocity - RescuerVelocity, Out));
	if (Away > 0.0f)
	{
		Move.Velocity -= Out * Away;
	}
}

void FEvaMovementSim::ApplyDriftCap(const UToTheMoonCharacterMovementComponent& Move, FVector& InOutVelocity, float DeltaSeconds)
{
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Tow);
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(&Move);
	if (!Eva || T.AdriftDriftSoftCm <= 0.0f)
	{
		return;
	}
	const FBox& Hull = Eva->GetRailBounds();
	if (!Hull.IsValid)
	{
		return;
	}
	const FVector Centre = Move.UpdatedComponent->GetComponentLocation();
	const float Distance = FMath::Sqrt(static_cast<float>(Hull.ComputeSquaredDistanceToPoint(Centre)));
	if (Distance <= T.AdriftDriftSoftCm)
	{
		return;
	}
	const FVector Away = (Centre - Hull.GetClosestPointTo(Centre)).GetSafeNormal();
	const float Outward = static_cast<float>(FVector::DotProduct(InOutVelocity, Away));
	if (Outward <= 0.0f)
	{
		return;
	}
	const float Keep = Distance >= FMath::Max(T.AdriftDriftHardCm, T.AdriftDriftSoftCm) ? 0.0f
		: FMath::Exp(-T.AdriftOutwardBrakePerSecond * DeltaSeconds);
	InOutVelocity -= Away * (Outward * (1.0f - Keep));
}
