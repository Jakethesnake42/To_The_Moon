// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaMovement.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPerf.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/GrabRail.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/PeoplePullComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

namespace TTMEvaMoveLocal
{
	/** The rail move's line check ends this far short of the rail (cm), so the hull the rail sits on never counts. */
	constexpr float TTMEvaMoveRailLosShortCm = 5.0f;

	/** A query-only box that does not block pawns (a job point's Use box, a trigger) is not a wall between the hands and a
	 *  rail. Its collision can also differ between machines for a moment (Use boxes switched off around a grab). */
	bool TTMEvaMoveIsSeeThrough(const UPrimitiveComponent* Component)
	{
		return Component && Component->GetCollisionEnabled() == ECollisionEnabled::QueryOnly
			&& Component->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block;
	}

	/** Solid geometry between From and To (see-through boxes skipped). */
	bool TTMEvaMoveRailSightBlocked(const UWorld* World, const FVector& From, const FVector& To, const FCollisionObjectQueryParams& Objects,
		FCollisionQueryParams Params)
	{
		TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::RailSight);
		// Fast path (the usual case): nothing at all in the way
		if (!World->LineTraceTestByObjectType(From, To, Objects, Params))
		{
			return false;
		}
		for (int32 Try = 0; Try < 4; ++Try)
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByObjectType(Hit, From, To, Objects, Params))
			{
				return false;
			}
			UPrimitiveComponent* Component = Hit.GetComponent();
			if (!TTMEvaMoveIsSeeThrough(Component))
			{
				return true;
			}
			Params.AddIgnoredComponent(Component);
		}
		return true;
	}

	/** Moves at or below this along-rail speed (cm/s) never look for a junction. */
	constexpr float TTMEvaMoveJunctionMinSpeedCmS = 1.0f;

	/** The bend carry (FEvaPhysicsTuning::RailBendCarry) needs at least this speed along the rail already (cm/s). */
	constexpr float TTMEvaMoveBendCarryMinSpeedCmS = 20.0f;

	/** A rail end counts as an end within this distance (cm): no branching off past it. */
	constexpr float TTMEvaMoveRailEndCm = 1.0f;

	/** Which way Rail leads from Distance going Sign (+1 or -1): toward its point FEvaPhysicsTuning::RailHeadingLookAheadCm
	 *  further on (clamped at its end), so a short hook round a corner does not count as "backwards". Zero at the end. */
	FVector TTMEvaMoveRailHeading(const AGrabRail& Rail, float Distance, float Sign, float LookAheadCm)
	{
		const float Here = Rail.NormalizeDistance(Distance);
		if (!Rail.IsClosedLoop() && ((Sign > 0.0f && Here >= Rail.GetLengthCm() - TTMEvaMoveRailEndCm)
			|| (Sign < 0.0f && Here <= TTMEvaMoveRailEndCm)))
		{
			return FVector::ZeroVector;
		}
		const FVector Ahead = Rail.GetPointAt(Here + Sign * LookAheadCm) - Rail.GetPointAt(Here);
		return Ahead.SizeSquared() > 1.0 ? Ahead.GetSafeNormal() : Rail.GetTangentAt(Here) * Sign;
	}

	/** A pull back inside the tether's limit through the hatch plane goes at most this far per move (cm). */
	constexpr float TTMEvaMoveHatchPullStepCm = 50.0f;

	/** The rail snap may also follow the along and lean speed plus this (cm/s). */
	constexpr float TTMEvaMoveRailSnapExtraCmS = 50.0f;

	/** Server: a rail index from a client is taken if that rail is within the grab reach plus this (cm). */
	constexpr float TTMEvaMoveRailAcceptExtraCm = 60.0f;

	/** F6c: after a tow request, Grab waits this long for the server's answer (s). */
	constexpr double TTMEvaMoveTowRequestSeconds = 0.6;

	/** Throttle for the tether overshoot warning (s). */
	constexpr double TTMEvaMoveOvershootLogSeconds = 2.0;

	FVector TTMEvaMoveFeltFromQ(int16 X, int16 Y)
	{
		return FVector(X * UEvaWorldSubsystem::FeltStepCmS2, Y * UEvaWorldSubsystem::FeltStepCmS2, 0.0f);
	}

	/** A cosmetic one-shot from the move (the tether component plays it here and multicasts it from the server). */
	void TTMEvaMoveSound(const UToTheMoonCharacterMovementComponent& Move, ETTMEvaMoveSound Sound, float Speed)
	{
		if (UEvaTetherComponent* Look = UEvaTetherComponent::Get(Move.GetCharacterOwner()))
		{
			Look->NotifyMoveSound(Sound, Speed);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// FEvaMovementSim

float FEvaMovementSim::GetWalkSpeedMultiplier(const UToTheMoonCharacterMovementComponent& Move)
{
	if ((Move.EvaMoveFlags & TTMEvaMoveFlag::Suited) == 0)
	{
		return 1.0f;
	}
	return TTMEvaAccess::GetSuitedWalkMultiplier(Move.CharacterOwner, UEvaPhysicsSettings::GetTuning().FallbackSuitWalkMultiplier);
}

ETTMEvaMoveMode FEvaMovementSim::GetMode(const UToTheMoonCharacterMovementComponent& Move)
{
	if (Move.MovementMode != MOVE_Custom)
	{
		return ETTMEvaMoveMode::None;
	}
	switch (Move.CustomMovementMode)
	{
	case static_cast<uint8>(ETTMEvaMoveMode::Rail):		return ETTMEvaMoveMode::Rail;
	case static_cast<uint8>(ETTMEvaMoveMode::Float):	return ETTMEvaMoveMode::Float;
	default:											return ETTMEvaMoveMode::None;
	}
}

float FEvaMovementSim::CapsuleExtentAlong(const UToTheMoonCharacterMovementComponent& Move, const FVector& Direction)
{
	const UCapsuleComponent* Capsule = Move.CharacterOwner ? Move.CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return 0.0f;
	}
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	return Radius + (HalfHeight - Radius) * FMath::Abs(static_cast<float>(Direction.Z));
}

void FEvaMovementSim::LogTransition(const UToTheMoonCharacterMovementComponent& Move, const TCHAR* What, const TCHAR* Why)
{
	const ACharacter* Owner = Move.CharacterOwner;
	if (!Owner || Owner->bClientUpdating)
	{
		return;
	}
	const TCHAR* Side = Owner->HasAuthority() ? (Owner->IsLocallyControlled() ? TEXT("host") : TEXT("server")) : TEXT("client");
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s (%s): %s (%s)."), *GetNameSafe(Owner), Side, What, Why);
}

void FEvaMovementSim::EnterFloat(UToTheMoonCharacterMovementComponent& Move, const FVector& NewVelocity, bool bBlockRegrab, const TCHAR* Why)
{
	if (Move.IsEvaSimulatedProxy())
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	Move.EvaRailIndex = 255;
	if (bBlockRegrab)
	{
		Move.EvaRegrabLeft = T.RegrabCooldownSeconds;
	}
	Move.SetMovementMode(MOVE_Custom, static_cast<uint8>(ETTMEvaMoveMode::Float));
	Move.Velocity = NewVelocity.GetClampedToMaxSize(T.FloatMaxSpeedCmS);
	LogTransition(Move, TEXT("floating"), Why);
}

void FEvaMovementSim::EnterRail(UToTheMoonCharacterMovementComponent& Move, uint8 RailIndex, const TCHAR* Why)
{
	if (Move.IsEvaSimulatedProxy())
	{
		return;
	}
	Move.EvaRailIndex = RailIndex;
	Move.SetMovementMode(MOVE_Custom, static_cast<uint8>(ETTMEvaMoveMode::Rail));
	LogTransition(Move, TEXT("on a rail"), Why);
	TTMEvaMoveLocal::TTMEvaMoveSound(Move, ETTMEvaMoveSound::RailGrab, Move.Velocity.Size());
}

void FEvaMovementSim::ExitToFalling(UToTheMoonCharacterMovementComponent& Move, const TCHAR* Why)
{
	if (Move.IsEvaSimulatedProxy())
	{
		return;
	}
	Move.EvaRailIndex = 255;
	Move.SetMovementMode(MOVE_Falling);
	LogTransition(Move, TEXT("back inside (falling)"), Why);
}

bool FEvaMovementSim::GetTetherPathForMove(const UToTheMoonCharacterMovementComponent& Move, FTTMEvaTetherPath& OutPath)
{
	if ((Move.EvaMoveFlags & TTMEvaMoveFlag::Clipped) == 0)
	{
		return false;
	}
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Move.CharacterOwner);
	FVector DRing;
	if (!Tether || !Tether->GetConstraintDRing(DRing))
	{
		return false;
	}
	// The move's own mode (saved state, the same on owner and server): outside, the line never goes straight through the hull
	OutPath = FTTMEvaTetherPath::Make(&Move, DRing, Move.IsOutside());
	return true;
}

void FEvaMovementSim::SyncDoorPawnWall(ACharacter* Character, bool bSuited, bool bOutside, bool bClipped, bool bPulled)
{
	UPrimitiveComponent* Wall = UEvaWorldSubsystem::GetRearDoorPawnWall(Character);
	UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!Wall || !Capsule)
	{
		return;
	}
	// Outside (suited or, after a blowout, not): the way back in. Stage 11: the people pull's burst carries anyone through;
	// a suited, clipped spacewalker may go out of a blown door. Else suited, through the door the airlock opened.
	bool bLetThrough = bOutside || bPulled;
	if (!bLetThrough && bSuited)
	{
		FVector HatchCentre, HatchNormal;
		bool bHatchOpen = false;
		bLetThrough = (TTMEvaAccess::GetHatch(Character, HatchCentre, HatchNormal, bHatchOpen) && bHatchOpen)
			|| (bClipped && TTMEvaAccess::IsRearDoorOpenInFlight(Character));
	}
	const bool bIgnoring = Capsule->GetMoveIgnoreComponents().Contains(Wall);
	if (bLetThrough != bIgnoring)
	{
		Capsule->IgnoreComponentWhenMoving(Wall, bLetThrough);
	}
}

bool FEvaMovementSim::FindRailInReach(const UToTheMoonCharacterMovementComponent& Move, const FVector& Centre, bool bOnlyOutsideHatch,
	uint8& OutRailIndex)
{
	using namespace TTMEvaMoveLocal;
	const UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(&Move);
	const UWorld* World = Move.GetWorld();
	if (!Eva || !World || !Move.CharacterOwner)
	{
		return false;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	FVector HatchCentre, HatchNormal;
	bool bHatchOpen = false;
	const bool bHasHatch = TTMEvaAccess::GetHatch(&Move, HatchCentre, HatchNormal, bHatchOpen);
	if (bOnlyOutsideHatch && (!bHasHatch || !(bHatchOpen || TTMEvaAccess::IsRearDoorOpenInFlight(&Move))))
	{
		return false;
	}

	const float CullDistance = T.GrabRangeCm + CapsuleExtentAlong(Move, FVector::UpVector) + 10.0f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvaRailReach), false, Move.CharacterOwner);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);

	float BestGap = TNumericLimits<float>::Max();
	bool bFound = false;
	const TArray<TWeakObjectPtr<AGrabRail>>& Rails = Eva->GetRails();
	for (int32 Index = 0; Index < Rails.Num() && Index < 255; ++Index)
	{
		const AGrabRail* Rail = Rails[Index].Get();
		if (!Rail || Rail->GetCachedBounds().ComputeSquaredDistanceToPoint(Centre) > FMath::Square(CullDistance))
		{
			continue;
		}
		const float Distance = Rail->FindDistanceClosestTo(Centre);
		const FVector Point = Rail->GetPointAt(Distance);
		const FVector ToRail = Point - Centre;
		const float Length = ToRail.Size();
		const FVector Dir = Length > KINDA_SMALL_NUMBER ? ToRail / Length : FVector::UpVector;
		const float Gap = Length - CapsuleExtentAlong(Move, Dir);
		if (Gap > T.GrabRangeCm || Gap >= BestGap)
		{
			continue;
		}
		if (bOnlyOutsideHatch && FVector::DotProduct(Point - HatchCentre, HatchNormal) <= 0.0)
		{
			continue;
		}
		// In sight of the hands: static and level geometry only (pawns and crates differ between machines)
		if (Length > TTMEvaMoveRailLosShortCm)
		{
			FCollisionQueryParams RailParams = Params;
			RailParams.AddIgnoredActor(Rail);
			if (TTMEvaMoveRailSightBlocked(World, Centre, Point - Dir * TTMEvaMoveRailLosShortCm, Objects, RailParams))
			{
				continue;
			}
		}
		BestGap = Gap;
		OutRailIndex = static_cast<uint8>(Index);
		bFound = true;
	}
	return bFound;
}

void FEvaMovementSim::UpdateState(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds)
{
	ACharacter* Owner = Move.CharacterOwner;
	Move.bEvaMovePuffed = false;
	// Simulated proxies follow the replicated mode and position: no EVA decisions of their own
	if (!Owner || !Move.UpdatedComponent || Move.IsEvaSimulatedProxy())
	{
		return;
	}
	// Crew only (the tether component marks a crew member). Passengers never go outside in F6.
	if (!UEvaTetherComponent::Get(Owner))
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();

	// The rear door's pawn wall: open to this suited spacewalker while the airlock has the door open (the move's suit flag);
	// stage 11: to a clipped one at a blown door, and to anyone the people pull carries (the move's flags)
	SyncDoorPawnWall(Owner, (Move.EvaMoveFlags & TTMEvaMoveFlag::Suited) != 0, Move.IsOutside(),
		(Move.EvaMoveFlags & TTMEvaMoveFlag::Clipped) != 0, (Move.PeopleMoveFlags & TTMPeopleMoveFlag::Pull) != 0);

	// Clocks, by move time (the same on both machines)
	const float MaxPuffs = static_cast<float>(Move.GetMaxPuffs());
	if (Move.EvaPuffTokens < 0.0f)
	{
		Move.EvaPuffTokens = MaxPuffs;
	}
	Move.EvaPuffTokens = FMath::Min(MaxPuffs, Move.EvaPuffTokens + MaxPuffs / FMath::Max(T.PuffWindowSeconds, 0.1f) * DeltaSeconds);
	Move.EvaRegrabLeft = FMath::Max(0.0f, Move.EvaRegrabLeft - DeltaSeconds);

	const FVector Centre = Move.UpdatedComponent->GetComponentLocation();
	const uint8 Flags = Move.EvaMoveFlags;
	const bool bGrip = (Flags & TTMEvaMoveFlag::Grip) != 0;
	const bool bArrival = (Flags & TTMEvaMoveFlag::Arrival) != 0;
	// The press move only (JumpKeyHoldTime is reset on the press, on both machines, and saved in the move)
	const bool bJumpPress = Owner->bPressedJump && Owner->JumpKeyHoldTime <= 0.0f;

	FVector HatchCentre, HatchNormal;
	bool bHatchOpen = false;
	const bool bHasHatch = TTMEvaAccess::GetHatch(&Move, HatchCentre, HatchNormal, bHatchOpen);

	ETTMEvaMoveMode Mode = GetMode(Move);
	if (Mode == ETTMEvaMoveMode::None)
	{
		const bool bWalkingOrFalling = Move.MovementMode == MOVE_Walking || Move.MovementMode == MOVE_NavWalking || Move.MovementMode == MOVE_Falling;
		// Stage 11: a blown or popped rear door in flight is as open as the cycled hatch (the pawn wall decides who passes)
		if (!bWalkingOrFalling || !bHasHatch || !(bHatchOpen || TTMEvaAccess::IsRearDoorOpenInFlight(&Move)))
		{
			return;
		}
		// Through the open outer hatch: floating
		const FVector FromHatch = Centre - HatchCentre;
		const float Depth = FVector::DotProduct(FromHatch, HatchNormal);
		const float Lateral = (FromHatch - HatchNormal * Depth).Size();
		if (Depth > T.HatchExitDepthCm && Lateral <= T.HatchCrossRadiusCm)
		{
			// Stage 11: carried out by the people pull: away from the door at the ejection drift (the same on both machines:
			// the move's flag, the player id and the burst's serial), not at the pull's 7 m/s
			const UPeoplePullComponent* Pull = (Move.PeopleMoveFlags & TTMPeopleMoveFlag::Pull) != 0 ? UPeoplePullComponent::Get(&Move) : nullptr;
			if (Pull)
			{
				EnterFloat(Move, Pull->ComputeEjectDrift(UPeoplePullComponent::GetPersonSeed(Owner), Centre), false, TEXT("blown out of the rear door"));
			}
			else
			{
				EnterFloat(Move, Move.Velocity, false, TEXT("out through the hatch"));
			}
			Mode = ETTMEvaMoveMode::Float;
		}
		else
		{
			// Reaching out of the open hatch for a rail
			uint8 RailIndex = 255;
			if (bGrip && !bArrival && Move.EvaRegrabLeft <= 0.0f && FindRailInReach(Move, Centre, true, RailIndex))
			{
				EnterRail(Move, RailIndex, TEXT("grabbed a rail from the hatch"));
			}
			return;
		}
	}

	// Back into the airlock room (behind the hatch plane): gravity again
	if (bHasHatch && FVector::DotProduct(Centre - HatchCentre, HatchNormal) < 0.0 && TTMEvaAccess::IsInAirlockRoom(&Move, Centre))
	{
		ExitToFalling(Move, TEXT("into the airlock room"));
		return;
	}

	if (Mode == ETTMEvaMoveMode::Rail)
	{
		if (!bGrip)
		{
			EnterFloat(Move, Move.Velocity * T.RailReleaseSpeedScale, false, TEXT("let go"));
			return;
		}
		if (bJumpPress)
		{
			EnterFloat(Move, Move.EvaMoveView.Vector() * T.PushOffSpeedCmS, true, TEXT("pushed off"));
			if (UEvaTetherComponent* Look = UEvaTetherComponent::Get(Owner))
			{
				Look->NotifyMovePuff(Move.EvaMoveView.Vector(), true);
			}
			return;
		}
		if (bArrival)
		{
			EnterFloat(Move, FVector::ZeroVector, true, TEXT("the arrival reel-in"));
			return;
		}
		// The crank pulls an unbraced spacewalker off the rail
		FTTMEvaTetherPath Path;
		if (GetTetherPathForMove(Move, Path) && (Flags & TTMEvaMoveFlag::Brace) == 0
			&& Path.LengthTo(Centre) > static_cast<float>(Move.EvaMoveLimitCm) + T.RailPullOffSlackCm)
		{
			EnterFloat(Move, FVector::ZeroVector, true, TEXT("pulled off by the line"));
		}
		return;
	}

	// Floating. F6c: held by a rescuer (stage 11: or on the life ring), the own puffs are weak (TowedPuffScale; 0 = blocked)
	// and rails are theirs to catch
	const bool bTowed = Move.IsEvaTowed() || Move.GetLifeRingHold() != nullptr;
	// (V2: woozy puffs at the move's factor, x0.5)
	const float PuffScale = (bTowed ? T.TowedPuffScale : 1.0f) * Move.GetCrewMoveWoozy();
	// F6e: a tool-recoil kick this move carries; and while the Gibby Jets are live Space is the station hold, never a puff
	ApplyMoveKick(Move);
	if (bJumpPress && PuffScale > 0.0f && !AreJetsLiveForMove(Move))
	{
		// The owner decides (a full puff in the budget) and its move says so (TTMEvaMoveFlag::Puff). The server simulating
		// a remote client puffs only where the owner did, allowing a little clock drift in the budget, never more puffs.
		const bool bRemote = Move.IsServerForRemoteClient();
		const bool bOwnerPuffed = !bRemote || (Flags & TTMEvaMoveFlag::Puff) != 0;
		const float Needed = bRemote ? 1.0f - T.PuffServerSlack : 1.0f;
		if (bOwnerPuffed && Move.EvaPuffTokens >= Needed)
		{
			Move.bEvaMovePuffed = true;
			Move.EvaPuffTokens = FMath::Max(0.0f, Move.EvaPuffTokens - 1.0f);
			Move.Velocity = (Move.Velocity + Move.EvaMoveView.Vector() * (T.PuffSpeedCmS * PuffScale))
				.GetClampedToMaxSize(bTowed ? FMath::Max(T.FloatMaxSpeedCmS, T.TowMaxSpeedCmS) : T.FloatMaxSpeedCmS);
			LogTransition(Move, TEXT("puff"), *FString::Printf(TEXT("%.1f left"), Move.EvaPuffTokens));
			if (UEvaTetherComponent* Look = UEvaTetherComponent::Get(Owner))
			{
				Look->NotifyMovePuff(Move.EvaMoveView.Vector(), false);
			}
		}
	}
	uint8 RailIndex = 255;
	if (bGrip && !bArrival && !bTowed && Move.EvaRegrabLeft <= 0.0f && FindRailInReach(Move, Centre, false, RailIndex))
	{
		EnterRail(Move, RailIndex, TEXT("caught a rail"));
	}
}

bool FEvaMovementSim::HandleLaunch(UToTheMoonCharacterMovementComponent& Move)
{
	if (GetMode(Move) == ETTMEvaMoveMode::None || Move.PendingLaunchVelocity.IsZero())
	{
		return false;
	}
	if (Move.IsEvaSimulatedProxy())
	{
		// Never ours to decide (the server's mode and velocity arrive by replication)
		Move.PendingLaunchVelocity = FVector::ZeroVector;
		return true;
	}
	const FVector Launch = Move.PendingLaunchVelocity;
	Move.PendingLaunchVelocity = FVector::ZeroVector;
	const bool bWasOnRail = GetMode(Move) == ETTMEvaMoveMode::Rail;
	EnterFloat(Move, Launch, true, TEXT("thrown off"));
	// F6e: a shove knocks STATION HOLD's anchor loose (already floating, EnterFloat changes no mode), so the hold brakes it
	// off as a stop and bills it as one
	Move.bEvaHoldAnchored = false;
	if (bWasOnRail)
	{
		// Off a rail by a shove: the grip break (the server's ShoveCharacter, predicted on the owner by the shove id)
		TTMEvaMoveLocal::TTMEvaMoveSound(Move, ETTMEvaMoveSound::GripBreak, Launch.Size());
	}
	return true;
}

void FEvaMovementSim::Phys(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds, int32 Iterations)
{
	if (DeltaSeconds < UCharacterMovementComponent::MIN_TICK_TIME || !Move.UpdatedComponent)
	{
		return;
	}
	if (Move.IsEvaSimulatedProxy())
	{
		// A proxy in an EVA mode just glides on the replicated velocity until the next update (never changes mode)
		FHitResult Hit(1.0f);
		Move.SafeMoveUpdatedComponent(Move.Velocity * DeltaSeconds, Move.UpdatedComponent->GetComponentQuat(), true, Hit);
		return;
	}
	switch (GetMode(Move))
	{
	case ETTMEvaMoveMode::Rail:
		PhysRail(Move, DeltaSeconds);
		break;
	case ETTMEvaMoveMode::Float:
		PhysFloat(Move, DeltaSeconds);
		break;
	default:
		Move.SetMovementMode(MOVE_Falling);
		break;
	}
}

void FEvaMovementSim::MoveWithBounce(UToTheMoonCharacterMovementComponent& Move, const FVector& Delta, float DeltaSeconds, float Bounce)
{
	if (Delta.IsNearlyZero())
	{
		return;
	}
	FHitResult Hit(1.0f);
	Move.SafeMoveUpdatedComponent(Delta, Move.UpdatedComponent->GetComponentQuat(), true, Hit);
	if (Hit.IsValidBlockingHit())
	{
		Move.HandleImpact(Hit, DeltaSeconds, Delta);
		const FVector Normal = Hit.Normal;
		const float Into = FVector::DotProduct(Move.Velocity, Normal);
		if (Into < 0.0f)
		{
			TTMEvaMoveLocal::TTMEvaMoveSound(Move, ETTMEvaMoveSound::HullBump, -Into);
			Move.Velocity -= Normal * (Into * (1.0f + Bounce));
		}
		Move.SlideAlongSurface(Delta, 1.0f - Hit.Time, Normal, Hit, true);
	}
}

void FEvaMovementSim::PhysRail(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds)
{
	using namespace TTMEvaMoveLocal;
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(&Move);
	const FVector Centre = Move.UpdatedComponent->GetComponentLocation();

	const AGrabRail* Rail = Eva ? Eva->GetRail(Move.EvaRailIndex) : nullptr;
	if (!Rail)
	{
		// After a correction the rail may be unknown here: take the nearest one in reach, else float
		uint8 RailIndex = 255;
		if (FindRailInReach(Move, Centre, false, RailIndex))
		{
			Move.EvaRailIndex = RailIndex;
			Rail = Eva->GetRail(RailIndex);
		}
		if (!Rail)
		{
			EnterFloat(Move, Move.Velocity, true, TEXT("no rail in reach"));
			PhysFloat(Move, DeltaSeconds);
			return;
		}
	}

	// Where we hang now: the distance along the rail and the lean (both from the position, so a correction re-syncs them)
	const float Distance = Rail->FindDistanceClosestTo(Centre);
	const FVector RailPoint = Rail->GetPointAt(Distance);
	const FVector Tangent = Rail->GetTangentAt(Distance);
	const FVector Out = Rail->GetOutAt(Distance);
	const FVector Side = Rail->GetSideAt(Distance);
	const float Hang = CapsuleExtentAlong(Move, Out) + T.RailHangClearanceCm;
	const float Lean = FMath::Clamp(static_cast<float>(FVector::DotProduct(Centre - RailPoint, Side)), -T.RailMaxLeanCm, T.RailMaxLeanCm);

	// The stick in the move's view frame: forward = W/S, right = A/D
	const float MaxAccel = FMath::Max(Move.GetMaxAcceleration(), 1.0f);
	const FRotator YawOnly(0.0f, Move.EvaMoveView.Yaw, 0.0f);
	const FVector Forward2D = YawOnly.Vector();
	const FVector Right2D = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	const float InputForward = FMath::Clamp(static_cast<float>(FVector::DotProduct(Move.Acceleration, Forward2D)) / MaxAccel, -1.0f, 1.0f);
	const float InputRight = FMath::Clamp(static_cast<float>(FVector::DotProduct(Move.Acceleration, Right2D)) / MaxAccel, -1.0f, 1.0f);
	const FVector ViewDir = Move.EvaMoveView.Vector();
	const FVector ViewRight = FRotationMatrix(Move.EvaMoveView).GetUnitAxis(EAxis::Y);

	const bool bBraced = (Move.EvaMoveFlags & TTMEvaMoveFlag::Brace) != 0;
	// Which way W takes you: where the rail leads each way over the look-ahead, against the view
	FVector LeadsPlus = TTMEvaMoveRailHeading(*Rail, Distance, 1.0f, T.RailHeadingLookAheadCm);
	FVector LeadsMinus = TTMEvaMoveRailHeading(*Rail, Distance, -1.0f, T.RailHeadingLookAheadCm);
	if (LeadsPlus.IsNearlyZero())
	{
		LeadsPlus = LeadsMinus.IsNearlyZero() ? Tangent : -LeadsMinus;
	}
	if (LeadsMinus.IsNearlyZero())
	{
		LeadsMinus = -LeadsPlus;
	}
	float Steer = FMath::Clamp(T.RailAlongInputGain * 0.5f * static_cast<float>(FVector::DotProduct(ViewDir, LeadsPlus) - FVector::DotProduct(ViewDir, LeadsMinus)),
		-1.0f, 1.0f);
	// Round a bend: the rail turns across the view, but a climb already under way carries on the same way
	const float WasAlong = static_cast<float>(FVector::DotProduct(Move.Velocity, Tangent));
	if (InputForward != 0.0f && FMath::Abs(Steer) < T.RailBendCarry && FMath::Abs(WasAlong) > TTMEvaMoveBendCarryMinSpeedCmS)
	{
		Steer = FMath::Sign(WasAlong) * FMath::Sign(InputForward) * T.RailBendCarry;
	}
	const float AlongSpeed = bBraced ? 0.0f : T.RailSpeedCmS * InputForward * Steer;
	const float LeanStep = bBraced ? 0.0f
		: T.RailLeanSpeedCmS * InputRight * FMath::Clamp(T.RailAlongInputGain * static_cast<float>(FVector::DotProduct(ViewRight, Side)), -1.0f, 1.0f) * DeltaSeconds;

	const AGrabRail* NewRail = Rail;
	uint8 NewRailIndex = Move.EvaRailIndex;
	float NewDistance = Rail->NormalizeDistance(Distance + AlongSpeed * DeltaSeconds);

	// Junction: another rail at the hands; the branch closest to where we look wins (by a margin, so it never flickers)
	if (Eva && FMath::Abs(AlongSpeed) > TTMEvaMoveJunctionMinSpeedCmS)
	{
		const FVector Hands = Rail->GetPointAt(NewDistance);
		// At this rail's end (the way we are going) it cannot go on: any rail that carries on from here wins (a run that
		// ends where the next begins, like the hatch rail into the port flank, has the same heading on both sides)
		const bool bAtRailEnd = !Rail->IsClosedLoop() && ((AlongSpeed > 0.0f && NewDistance >= Rail->GetLengthCm() - TTMEvaMoveRailEndCm)
			|| (AlongSpeed < 0.0f && NewDistance <= TTMEvaMoveRailEndCm));
		float BestScore = bAtRailEnd ? -1.0f - T.RailJunctionSwitchMargin - 1.0f
			: static_cast<float>(FVector::DotProduct(ViewDir, TTMEvaMoveRailHeading(*Rail, NewDistance, FMath::Sign(AlongSpeed), T.RailHeadingLookAheadCm)));
		const TArray<TWeakObjectPtr<AGrabRail>>& Rails = Eva->GetRails();
		for (int32 Index = 0; Index < Rails.Num() && Index < 255; ++Index)
		{
			const AGrabRail* Other = Rails[Index].Get();
			if (!Other || Other == Rail || Other->GetCachedBounds().ComputeSquaredDistanceToPoint(Hands) > FMath::Square(T.RailJunctionRadiusCm))
			{
				continue;
			}
			const float OtherDistance = Other->FindDistanceClosestTo(Hands);
			if (FVector::Dist(Other->GetPointAt(OtherDistance), Hands) > T.RailJunctionRadiusCm)
			{
				continue;
			}
			for (const float Sign : { 1.0f, -1.0f })
			{
				// Where that branch leads (a flank rail's start hooks aft round the corner first, then runs to the nose)
				const FVector Leads = TTMEvaMoveRailHeading(*Other, OtherDistance, Sign, T.RailHeadingLookAheadCm);
				if (Leads.IsNearlyZero())
				{
					continue;	// its end: nowhere to go that way
				}
				const float Score = static_cast<float>(FVector::DotProduct(ViewDir, Leads));
				if (Score > BestScore + T.RailJunctionSwitchMargin)
				{
					BestScore = Score;
					NewRail = Other;
					NewRailIndex = static_cast<uint8>(Index);
					NewDistance = OtherDistance;
				}
			}
		}
	}

	const float NewLean = FMath::Clamp(Lean + LeanStep, -T.RailMaxLeanCm, T.RailMaxLeanCm);
	const FVector NewOut = NewRail->GetOutAt(NewDistance);
	FVector Target = NewRail->GetPointAt(NewDistance) + NewOut * (CapsuleExtentAlong(Move, NewOut) + T.RailHangClearanceCm)
		+ NewRail->GetSideAt(NewDistance) * NewLean;

	// The tether: no climbing further out than the line allows (staying put, braced against it, is fine)
	FTTMEvaTetherPath Path;
	if (GetTetherPathForMove(Move, Path))
	{
		const float Limit = static_cast<float>(Move.EvaMoveLimitCm);
		const float NewLine = Path.LengthTo(Target);
		if (NewLine > Limit && NewLine > Path.LengthTo(Centre))
		{
			NewRail = Rail;
			NewRailIndex = Move.EvaRailIndex;
			Target = RailPoint + Out * Hang + Side * Lean;
		}
	}

	// Onto the hang spot: at most the snap speed (the "clunk and lurch" of catching a rail)
	FVector Delta = Target - Centre;
	const float MaxStep = FMath::Max(T.RailSnapSpeedCmS, FMath::Abs(AlongSpeed) + T.RailLeanSpeedCmS + TTMEvaMoveRailSnapExtraCmS) * DeltaSeconds;
	Delta = Delta.GetClampedToMaxSize(MaxStep);
	if (!Delta.IsNearlyZero())
	{
		FHitResult Hit(1.0f);
		Move.SafeMoveUpdatedComponent(Delta, Move.UpdatedComponent->GetComponentQuat(), true, Hit);
		if (Hit.IsValidBlockingHit())
		{
			Move.HandleImpact(Hit, DeltaSeconds, Delta);
			Move.SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
		}
	}
	Move.EvaRailIndex = NewRailIndex;
	if (!Move.bJustTeleported)
	{
		Move.Velocity = (Move.UpdatedComponent->GetComponentLocation() - Centre) / DeltaSeconds;
	}
}

void FEvaMovementSim::ApplyDoorFunnel(const UObject* WorldContextObject, const FVector& Centre, FVector& InOutVelocity, float DeltaSeconds,
	bool bWholeStep)
{
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	if (T.DoorFunnelRadiusCm <= 0.0f || DeltaSeconds <= 0.0f)
	{
		return;
	}
	FVector Hatch, Out;
	bool bHatchOpen = false;
	if (!TTMEvaAccess::GetHatch(WorldContextObject, Hatch, Out, bHatchOpen) || !(bHatchOpen || TTMEvaAccess::IsRearDoorOpenInFlight(WorldContextObject)))
	{
		return;
	}
	Out = Out.GetSafeNormal();
	const FVector FromHatch = Centre - Hatch;
	const float Depth = static_cast<float>(FVector::DotProduct(FromHatch, Out));
	const FVector Lateral = FromHatch - Out * Depth;
	const float LateralCm = static_cast<float>(Lateral.Size());
	const float Inward = -static_cast<float>(FVector::DotProduct(InOutVelocity, Out));
	if (Depth < -20.0f || Depth > T.DoorFunnelDepthCm || LateralCm > T.DoorFunnelRadiusCm || Inward < T.DoorFunnelMinInwardCmS)
	{
		return;
	}
	// Sideways: the drift that reaches the axis by the time they reach the plane, blended in
	const float SecondsToPlane = FMath::Max(Depth, 0.0f) / Inward + 0.2f;
	const FVector LateralVelocity = InOutVelocity - Out * FVector::DotProduct(InOutVelocity, Out);
	const FVector WantedLateral = (-Lateral / SecondsToPlane).GetClampedToMaxSize(T.DoorFunnelMaxLateralCmS);
	const float Blend = bWholeStep ? 1.0f : 1.0f - FMath::Exp(-T.DoorFunnelSteerPerSecond * DeltaSeconds);
	InOutVelocity += (WantedLateral - LateralVelocity) * Blend;
	// Close to the frame and still off-centre: come in slowly until centred
	if (Depth < T.DoorFunnelSlowDepthCm && LateralCm > T.DoorFunnelPassRadiusCm && Inward > T.DoorFunnelSlowInwardCmS)
	{
		InOutVelocity += Out * (Inward - T.DoorFunnelSlowInwardCmS);
	}
}

void FEvaMovementSim::PhysFloat(UToTheMoonCharacterMovementComponent& Move, float DeltaSeconds)
{
	using namespace TTMEvaMoveLocal;
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const FVector Centre = Move.UpdatedComponent->GetComponentLocation();
	FVector Velocity = Move.Velocity;

	// The felt push: a turn left drifts you to the right of the ship
	Velocity += TTMEvaMoveFeltFromQ(Move.EvaMoveFeltX, Move.EvaMoveFeltY) * (T.FloatFeltScale * DeltaSeconds);

	// Self-reel (R): the reel owns the drift. Velocity turns toward SelfReelSpeedCmS along the line (toward where it comes
	// from) at SelfReelSteerPerSecond, so a swing round the hull's edge dies out instead of building up, and it slows over
	// the last SelfReelBrakeCm to the door (inside, to the D-ring), so the walker arrives instead of overshooting.
	FTTMEvaTetherPath Path;
	const bool bHasPath = GetTetherPathForMove(Move, Path);
	if (bHasPath && (Move.EvaMoveFlags & TTMEvaMoveFlag::Reel) != 0)
	{
		float ToGoCm = 0.0f;
		const FVector Inward = (Path.ReelAimFor(Centre, &ToGoCm) - Centre).GetSafeNormal();
		if (!Inward.IsNearlyZero())
		{
			const float Brake = T.SelfReelBrakeCm > 0.0f ? FMath::Clamp(ToGoCm / T.SelfReelBrakeCm, 0.0f, 1.0f) : 1.0f;
			const float ReelSpeed = T.SelfReelSpeedCmS * FMath::Lerp(T.SelfReelArriveFraction, 1.0f, Brake);
			if (T.SelfReelSteerPerSecond > 0.0f)
			{
				const float Blend = 1.0f - FMath::Exp(-T.SelfReelSteerPerSecond * DeltaSeconds);
				Velocity += (Inward * ReelSpeed - Velocity) * Blend;
			}
			else
			{
				const float InwardSpeed = static_cast<float>(FVector::DotProduct(Velocity, Inward));
				if (InwardSpeed < ReelSpeed)
				{
					Velocity += Inward * (ReelSpeed - InwardSpeed);
				}
			}
		}
	}
	// F6c: held by a rescuer (this machine's copy of them): the hand turns the drift toward theirs. Stage 11: the life ring
	// holds the same way (this machine's copy of the ring)
	const AActor* Rescuer = Move.GetEvaTowRescuer();
	if (!Rescuer)
	{
		Rescuer = Move.GetLifeRingHold();
	}
	if (Rescuer)
	{
		ApplyTowDrag(Move, *Rescuer, Velocity, DeltaSeconds);
	}
	else if (!bHasPath)
	{
		// Adrift (no line): far from the hull the drift away from it dies out (the tug's range rule comes first)
		ApplyDriftCap(Move, Velocity, DeltaSeconds);
	}
	// Stage 11: floating back in at the open rear door, centred onto its axis (the self-reel has its own aim)
	if ((Move.EvaMoveFlags & TTMEvaMoveFlag::Reel) == 0)
	{
		ApplyDoorFunnel(&Move, Centre, Velocity, DeltaSeconds);
	}
	// F6e: the Gibby Jets (thrust, the station hold, the tank); the speed cap below still holds them
	ApplyJets(Move, Velocity, DeltaSeconds, bHasPath && (Move.EvaMoveFlags & TTMEvaMoveFlag::Reel) != 0);
	if (T.FloatDampingPerSecond > 0.0f)
	{
		Velocity *= FMath::Max(0.0f, 1.0f - T.FloatDampingPerSecond * DeltaSeconds);
	}
	Move.Velocity = Velocity.GetClampedToMaxSize(Rescuer ? FMath::Max(T.FloatMaxSpeedCmS, T.TowMaxSpeedCmS) : T.FloatMaxSpeedCmS);

	MoveWithBounce(Move, Move.Velocity * DeltaSeconds, DeltaSeconds, T.HullBounce);
	ApplyTetherLimit(Move);
	if (Rescuer)
	{
		ApplyTowLeash(Move, *Rescuer, DeltaSeconds);
	}
}

void FEvaMovementSim::ApplyTetherLimit(UToTheMoonCharacterMovementComponent& Move)
{
	using namespace TTMEvaMoveLocal;
	FTTMEvaTetherPath Path;
	if (!GetTetherPathForMove(Move, Path))
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const FVector Centre = Move.UpdatedComponent->GetComponentLocation();
	const float Limit = static_cast<float>(Move.EvaMoveLimitCm);
	FVector Target, Outward;
	if (!Path.Constrain(Centre, Limit, Target, Outward))
	{
		return;
	}
	const float Overshoot = Path.LengthTo(Centre) - Limit;
	if (Overshoot > T.TetherMaxOvershootCm && Move.CharacterOwner && !Move.CharacterOwner->bClientUpdating)
	{
		static double LastOvershootLog = -1000.0;
		const double Now = FPlatformTime::Seconds();
		if (Now - LastOvershootLog > TTMEvaMoveOvershootLogSeconds)
		{
			LastOvershootLog = Now;
			UE_LOG(LogEVA, Warning, TEXT("[EVA] %s is %.0f cm past the end of the tether (a teleport?); pulled back."),
				*GetNameSafe(Move.CharacterOwner), Overshoot);
		}
	}
	const FVector Delta = Target - Centre;
	FHitResult Hit(1.0f);
	Move.SafeMoveUpdatedComponent(Delta, Move.UpdatedComponent->GetComponentQuat(), true, Hit);
	if (Hit.IsValidBlockingHit())
	{
		Move.SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
	}
	// The yo-yo: the outward speed comes back as a little inward speed
	const float OutSpeed = static_cast<float>(FVector::DotProduct(Move.Velocity, Outward));
	if (OutSpeed > 0.0f)
	{
		TTMEvaMoveLocal::TTMEvaMoveSound(Move, ETTMEvaMoveSound::TetherTwang, OutSpeed);
		Move.Velocity -= Outward * (OutSpeed * (1.0f + T.TetherBounce));
	}
}

void FEvaMovementSim::SerializeMoveData(FArchive& Ar, uint8& Flags, int16& FeltX, int16& FeltY, uint16& LimitCm, uint8& RailIndex,
	uint8& JetFlags, uint8& KickId)
{
	uint8 AnyBit = (Flags != 0 || FeltX != 0 || FeltY != 0 || RailIndex != 255 || JetFlags != 0 || KickId != 0) ? 1 : 0;
	Ar.SerializeBits(&AnyBit, 1);
	if ((AnyBit & 1) == 0)
	{
		Flags = 0;
		FeltX = 0;
		FeltY = 0;
		LimitCm = 0;
		RailIndex = 255;
		JetFlags = 0;
		KickId = 0;
		return;
	}
	uint8 FlagBits = Flags & TTMEvaMoveFlag::WireMask;
	Ar.SerializeBits(&FlagBits, TTMEvaMoveFlag::WireBits);
	Flags = FlagBits & TTMEvaMoveFlag::WireMask;

	uint8 FeltBit = (FeltX != 0 || FeltY != 0) ? 1 : 0;
	Ar.SerializeBits(&FeltBit, 1);
	if ((FeltBit & 1) != 0)
	{
		Ar << FeltX;
		Ar << FeltY;
	}
	else
	{
		FeltX = 0;
		FeltY = 0;
	}

	if ((Flags & TTMEvaMoveFlag::Clipped) != 0)
	{
		Ar << LimitCm;
	}
	else
	{
		LimitCm = 0;
	}

	uint8 RailBit = RailIndex != 255 ? 1 : 0;
	Ar.SerializeBits(&RailBit, 1);
	if ((RailBit & 1) != 0)
	{
		Ar << RailIndex;
	}
	else
	{
		RailIndex = 255;
	}

	// F6e: the jet inputs (3 bits) and the kick (1 bit, + 8 when set)
	uint8 JetBits = JetFlags & TTMEvaJetFlag::WireMask;
	Ar.SerializeBits(&JetBits, TTMEvaJetFlag::WireBits);
	JetFlags = JetBits & TTMEvaJetFlag::WireMask;
	uint8 KickBit = KickId != 0 ? 1 : 0;
	Ar.SerializeBits(&KickBit, 1);
	if ((KickBit & 1) != 0)
	{
		Ar << KickId;
	}
	else
	{
		KickId = 0;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// UToTheMoonCharacterMovementComponent: the F6a EVA members (kept here so the shared movement file only has the hooks)

FRotator UToTheMoonCharacterMovementComponent::QuantizeEvaView(const FRotator& View)
{
	return FRotator(FRotator::DecompressAxisFromShort(FRotator::CompressAxisToShort(View.Pitch)),
		FRotator::DecompressAxisFromShort(FRotator::CompressAxisToShort(View.Yaw)), 0.0f);
}

bool UToTheMoonCharacterMovementComponent::IsOutside() const
{
	return FEvaMovementSim::GetMode(*this) != ETTMEvaMoveMode::None;
}

bool UToTheMoonCharacterMovementComponent::IsOnRail() const
{
	return FEvaMovementSim::GetMode(*this) == ETTMEvaMoveMode::Rail;
}

bool UToTheMoonCharacterMovementComponent::IsFloating() const
{
	return FEvaMovementSim::GetMode(*this) == ETTMEvaMoveMode::Float;
}

bool UToTheMoonCharacterMovementComponent::IsEvaSimulatedProxy() const
{
	return CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy;
}

uint8 UToTheMoonCharacterMovementComponent::GetEvaQueryRailIndex() const
{
	return IsEvaSimulatedProxy() ? ReplicatedEvaRailIndex : EvaRailIndex;
}

uint8 UToTheMoonCharacterMovementComponent::GetEvaQueryFlags() const
{
	return IsEvaSimulatedProxy() ? ReplicatedEvaFlags : EvaMoveFlags;
}

bool UToTheMoonCharacterMovementComponent::IsBraced() const
{
	return IsOnRail() && (GetEvaQueryFlags() & TTMEvaMoveFlag::Brace) != 0;
}

bool UToTheMoonCharacterMovementComponent::IsSelfReeling() const
{
	const uint8 Flags = GetEvaQueryFlags();
	return IsFloating() && (Flags & TTMEvaMoveFlag::Reel) != 0 && (Flags & TTMEvaMoveFlag::Clipped) != 0;
}

int32 UToTheMoonCharacterMovementComponent::GetMaxPuffs() const
{
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	return (GetEvaQueryFlags() & TTMEvaMoveFlag::Suited) != 0 ? T.SuitPuffs : T.UnsuitedPuffs;
}

int32 UToTheMoonCharacterMovementComponent::GetPuffsLeft() const
{
	return EvaPuffTokens < 0.0f ? GetMaxPuffs() : FMath::Min(GetMaxPuffs(), FMath::FloorToInt(EvaPuffTokens + KINDA_SMALL_NUMBER));
}

AGrabRail* UToTheMoonCharacterMovementComponent::GetEvaRail() const
{
	const UEvaWorldSubsystem* Eva = IsOnRail() ? UEvaWorldSubsystem::Get(this) : nullptr;
	return Eva ? Eva->GetRail(GetEvaQueryRailIndex()) : nullptr;
}

float UToTheMoonCharacterMovementComponent::GetEvaRailDistanceCm() const
{
	const AGrabRail* Rail = GetEvaRail();
	return Rail && UpdatedComponent ? Rail->FindDistanceClosestTo(UpdatedComponent->GetComponentLocation()) : 0.0f;
}

FString UToTheMoonCharacterMovementComponent::GetEvaDebugString() const
{
	switch (FEvaMovementSim::GetMode(*this))
	{
	case ETTMEvaMoveMode::Rail:
		return FString::Printf(TEXT("rail R%d %.1f m%s"), GetEvaQueryRailIndex(), GetEvaRailDistanceCm() / 100.0f, IsBraced() ? TEXT(" BRACED") : TEXT(""));
	case ETTMEvaMoveMode::Float:
		return FString::Printf(TEXT("float %.1f m/s"), Velocity.Size() / 100.0f);
	default:
		return FString();
	}
}

bool UToTheMoonCharacterMovementComponent::HandleEvaGrabPressed()
{
	if (!CharacterOwner || !CharacterOwner->IsLocallyControlled() || !UpdatedComponent || !UEvaTetherComponent::Get(CharacterOwner))
	{
		return false;
	}
	uint8 RailIndex = 255;
	// F6c tow (EVA/EvaTow.cpp): holding a crewmate, Grab catches a rail within reach (they stay in hand), else lets them
	// go gently. The throw button lets go (tap) or throws them (hold), through UGrabberComponent's charge.
	if (IsEvaTowing())
	{
		if (IsFloating() && FEvaMovementSim::FindRailInReach(*this, UpdatedComponent->GetComponentLocation(), false, RailIndex))
		{
			bEvaGripInput = true;
		}
		else if (!IsOnRail())
		{
			RequestEvaTowRelease(0.0f);
		}
		return true;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now - EvaTowRequestTime < TTMEvaMoveLocal::TTMEvaMoveTowRequestSeconds)
	{
		return true;	// a tow request in flight: wait for the answer
	}
	// Holding a crate or a passenger: Grab drops or throws as usual. Floating, Grab catches a rail within reach and the
	// item stays in hand (carry a crate out through the hatch and along a rail); with no rail in reach it lets the item go
	// gently (the grabber's drop; outside it leaves with your own velocity, UGrabberComponent::ReleaseInternal)
	const UGrabberComponent* Grabber = GetGrabber();
	const bool bHandsFull = (Grabber && Grabber->IsHolding()) || GetPassengerCarryMode() != ETTMPassengerCarryMode::None;
	// F6c: empty hands outside, an adrift crewmate in front of you is taken before a rail (the server checks it again)
	if (!bHandsFull && IsOutside() && !IsEvaTowed())
	{
		if (ACharacter* Candidate = FindEvaTowCandidate())
		{
			EvaTowRequestTime = Now;
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s reaches for %s (tow request)."), *GetNameSafe(CharacterOwner), *GetNameSafe(Candidate));
			ServerEvaTowGrab(Candidate);
			return true;
		}
	}
	if (bHandsFull && (!IsFloating() || !FEvaMovementSim::FindRailInReach(*this, UpdatedComponent->GetComponentLocation(), false, RailIndex)))
	{
		return false;
	}
	if (IsOutside() || FEvaMovementSim::FindRailInReach(*this, UpdatedComponent->GetComponentLocation(), true, RailIndex))
	{
		bEvaGripInput = true;
		return true;
	}
	return false;
}

void UToTheMoonCharacterMovementComponent::HandleEvaGrabReleased()
{
	bEvaGripInput = false;
}

void UToTheMoonCharacterMovementComponent::SetBraceInput(bool bHeld)
{
	bEvaBraceInput = bHeld;
}

void UToTheMoonCharacterMovementComponent::SetSelfReelInput(bool bHeld)
{
	bEvaReelInput = bHeld;
}

void UToTheMoonCharacterMovementComponent::ShakeOff(const FVector& PushCmS)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || !IsOutside())
	{
		return;
	}
	const FVector Push = PushCmS.GetClampedToMaxSize(UEvaPhysicsSettings::GetTuning().FloatMaxSpeedCmS);
	LastGripBreakTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ShoveCharacter(Push, TEXT("EVA forced grip break"));
}

bool UToTheMoonCharacterMovementComponent::TryGripBreak(const FVector& PushCmS, const TCHAR* Why)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || !IsOnRail() || IsBraced())
	{
		return false;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now - LastGripBreakTime < T.ShakeCooldownSeconds)
	{
		return false;
	}
	LastGripBreakTime = Now;
	// Away from the hull as well, so a throw along the hull never pins the spacewalker against it
	FVector Push = PushCmS;
	if (const AGrabRail* Rail = GetEvaRail())
	{
		Push += Rail->GetOutAt(GetEvaRailDistanceCm()) * (PushCmS.Size() * T.GripBreakOutwardShare);
	}
	Push = Push.GetClampedToMaxSize(T.FloatMaxSpeedCmS);
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s shaken off the rail (%s): %.0f cm/s."), *GetNameSafe(CharacterOwner), Why, Push.Size());
	ShoveCharacter(Push, Why);
	return true;
}

void UToTheMoonCharacterMovementComponent::EnterEvaFloat()
{
	if (CharacterOwner && CharacterOwner->HasAuthority())
	{
		FEvaMovementSim::EnterFloat(*this, FVector::ZeroVector, true, TEXT("server: EnterEvaFloat"));
	}
}

void UToTheMoonCharacterMovementComponent::ExitEva()
{
	if (CharacterOwner && CharacterOwner->HasAuthority() && IsOutside())
	{
		FEvaMovementSim::ExitToFalling(*this, TEXT("server: ExitEva"));
	}
}

void UToTheMoonCharacterMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	FEvaMovementSim::Phys(*this, DeltaTime, Iterations);
}

bool UToTheMoonCharacterMovementComponent::HandlePendingLaunch()
{
	return FEvaMovementSim::HandleLaunch(*this) || Super::HandlePendingLaunch();
}

void UToTheMoonCharacterMovementComponent::PullLocalEvaState()
{
	uint8 Flags = 0;
	EvaMoveFeltX = 0;
	EvaMoveFeltY = 0;
	EvaMoveLimitCm = 0;
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(CharacterOwner);
	if (!Tether)
	{
		EvaMoveFlags = 0;
		return;
	}
	if (bEvaGripInput)
	{
		Flags |= TTMEvaMoveFlag::Grip;
	}
	if (bEvaBraceInput)
	{
		Flags |= TTMEvaMoveFlag::Brace;
	}
	if (bEvaReelInput || Tether->IsSelfReelInputHeld())
	{
		Flags |= TTMEvaMoveFlag::Reel;
	}
	if (TTMEvaAccess::IsSuited(CharacterOwner))
	{
		Flags |= TTMEvaMoveFlag::Suited;
	}
	if (Tether->IsClipped())
	{
		Flags |= TTMEvaMoveFlag::Clipped;
		EvaMoveLimitCm = Tether->GetLimitForMove();
		if (Tether->IsArrivalReeling())
		{
			Flags |= TTMEvaMoveFlag::Arrival;
		}
	}
	if (IsOutside())
	{
		UEvaWorldSubsystem::GetLocalFeltQ(this, EvaMoveFeltX, EvaMoveFeltY);
	}
	// V2: a limp body holds nothing, braces nothing and reels nothing
	if (IsCrewMoveLocked())
	{
		Flags = static_cast<uint8>(Flags & ~(TTMEvaMoveFlag::Grip | TTMEvaMoveFlag::Brace | TTMEvaMoveFlag::Reel));
	}
	EvaMoveFlags = Flags;
	EvaMoveView = QuantizeEvaView(CharacterOwner->GetControlRotation());
}

void UToTheMoonCharacterMovementComponent::ServerResolveClientEva(const FToTheMoonCharacterNetworkMoveData* MoveData)
{
	EvaMoveView = QuantizeEvaView(CharacterOwner->GetControlRotation());
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(CharacterOwner);
	if (!MoveData || !Tether)
	{
		// No EVA data (a legacy move RPC, or not crew): the server's own state, no inputs
		EvaMoveFlags = 0;
		EvaMoveFeltX = 0;
		EvaMoveFeltY = 0;
		EvaMoveLimitCm = 0;
		if (Tether && TTMEvaAccess::IsSuited(CharacterOwner))
		{
			EvaMoveFlags |= TTMEvaMoveFlag::Suited;
		}
		if (Tether && Tether->IsClipped())
		{
			EvaMoveFlags = static_cast<uint8>(EvaMoveFlags | TTMEvaMoveFlag::Clipped | (Tether->IsArrivalReeling() ? TTMEvaMoveFlag::Arrival : 0));
			EvaMoveLimitCm = Tether->GetLimitForMove();
		}
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const float Window = GetClientRoundTripSeconds() + T.NetValidationExtraSeconds;
	uint8 Flags = MoveData->EvaFlags & TTMEvaMoveFlag::WireMask;

	// Suit: the client's, unless the server's has been different for longer than a round trip and the grace
	const bool bServerSuited = TTMEvaAccess::IsSuited(CharacterOwner);
	const bool bClientSuited = (Flags & TTMEvaMoveFlag::Suited) != 0;
	if (bClientSuited != bServerSuited && Now - ServerSuitChangeTime > Window + T.SuitGraceSeconds)
	{
		Flags = static_cast<uint8>((Flags & ~TTMEvaMoveFlag::Suited) | (bServerSuited ? TTMEvaMoveFlag::Suited : 0));
	}

	// Tether: the client's limit if the server's was that recently
	bool bClipped = false;
	bool bArrival = false;
	uint16 Limit = 0;
	Tether->ServerResolveClientTether((Flags & TTMEvaMoveFlag::Clipped) != 0, MoveData->EvaLimitCm, (Flags & TTMEvaMoveFlag::Arrival) != 0,
		Window, bClipped, Limit, bArrival);
	Flags = static_cast<uint8>(Flags & ~(TTMEvaMoveFlag::Clipped | TTMEvaMoveFlag::Arrival));
	Flags = static_cast<uint8>(Flags | (bClipped ? TTMEvaMoveFlag::Clipped : 0) | (bArrival ? TTMEvaMoveFlag::Arrival : 0));
	EvaMoveLimitCm = bClipped ? Limit : 0;

	// Felt push: only outside, and only what the server's own was recently
	int16 FeltX = MoveData->EvaFeltX;
	int16 FeltY = MoveData->EvaFeltY;
	const UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(this);
	if (!IsOutside() || !Eva)
	{
		FeltX = 0;
		FeltY = 0;
	}
	else
	{
		Eva->ServerResolveClientFelt(FeltX, FeltY, Window);
	}
	EvaMoveFeltX = FeltX;
	EvaMoveFeltY = FeltY;

	// Rail: the client's, if that rail is in reach of where the server has us
	if (Eva && MoveData->EvaRailIndex != 255 && MoveData->EvaRailIndex != EvaRailIndex && UpdatedComponent)
	{
		if (const AGrabRail* Rail = Eva->GetRail(MoveData->EvaRailIndex))
		{
			const FVector Centre = UpdatedComponent->GetComponentLocation();
			const float Gap = FVector::Dist(Rail->GetPointAt(Rail->FindDistanceClosestTo(Centre)), Centre);
			if (Gap <= T.GrabRangeCm + FEvaMovementSim::CapsuleExtentAlong(*this, FVector::UpVector) + TTMEvaMoveLocal::TTMEvaMoveRailAcceptExtraCm)
			{
				EvaRailIndex = MoveData->EvaRailIndex;
			}
		}
	}
	// V2: a limp body holds nothing, braces nothing and reels nothing (ServerResolveClientCrewBody ran first)
	if (IsCrewMoveLocked())
	{
		Flags = static_cast<uint8>(Flags & ~(TTMEvaMoveFlag::Grip | TTMEvaMoveFlag::Brace | TTMEvaMoveFlag::Reel | TTMEvaMoveFlag::Puff));
	}
	EvaMoveFlags = Flags;
}

void UToTheMoonCharacterMovementComponent::ServerTrackSuit()
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || !UEvaTetherComponent::Get(CharacterOwner))
	{
		return;
	}
	// What other players' machines need to show a spacewalker (they never simulate EVA themselves)
	const uint8 RailForProxies = IsOnRail() ? EvaRailIndex : 255;
	if (ReplicatedEvaRailIndex != RailForProxies)
	{
		ReplicatedEvaRailIndex = RailForProxies;
	}
	const uint8 FlagsForProxies = static_cast<uint8>(EvaMoveFlags & (TTMEvaMoveFlag::Brace | TTMEvaMoveFlag::Suited | TTMEvaMoveFlag::Clipped | TTMEvaMoveFlag::Reel));
	if (ReplicatedEvaFlags != FlagsForProxies)
	{
		ReplicatedEvaFlags = FlagsForProxies;
	}
	const bool bSuited = TTMEvaAccess::IsSuited(CharacterOwner);
	bool bSuitJustOn = false;
	if (bSuited != bServerSuitSeen)
	{
		bServerSuitSeen = bSuited;
		bSuitJustOn = bSuited;
		ServerSuitChangeTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	}
	// F6e: a suit out of the locker has a full tank; the kick timeout; the jets summary for other players
	ServerUpdateEvaJets(bSuitJustOn);
}
