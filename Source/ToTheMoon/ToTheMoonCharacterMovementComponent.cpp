// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonCharacterMovementComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoCrate.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/PassengerPhysics.h"
#include "Physics/ShipInteriorVolume.h"
#include "Passengers/PassengerCharacter.h"
#include "Damage/AirLeakComponent.h"
#include "Physics/CrewBodyBridge.h"
#include "Physics/RepairPhysicsComponent.h"
#include "Flight/ShipNavComponent.h"
#include "EVA/EvaMovement.h"
#include "EVA/EvaPhysicsTypes.h"
#include "Physics/PeoplePullComponent.h"
#include "Flight/PilotSeat.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "CollisionQueryParams.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "Chaos/Collision/CollisionConstraintFlags.h"
#include "Chaos/Collision/SpatialAccelerationBroadPhase.h"
#include "PBDRigidsSolver.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"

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

#if !UE_BUILD_SHIPPING
	/** The possession ack from a move (ServerAckPossessionFromMove): 1 on (always in Shipping), 0 the engine's own wait. */
	static int32 GTTMCrewAckFromMove = 1;
	static FAutoConsoleVariableRef CVarTTMCrewAckFromMove(
		TEXT("ttm.CrewBody.AckFromMove"),
		GTTMCrewAckFromMove,
		TEXT("1 = a remote owner's move that says it acknowledged its pawn acks the possession on the server (default). 0 = wait for the ack RPC (engine)."),
		ECVF_Default);
	/** Test: hold a remote owner's possession ack back this long (s) after a control change, as a lost and resent RPC does. */
	static float GTTMCrewTestLateAckSeconds = 0.f;
	static FAutoConsoleVariableRef CVarTTMCrewTestLateAckSeconds(
		TEXT("ttm.CrewBody.TestLateAckSeconds"),
		GTTMCrewTestLateAckSeconds,
		TEXT("Test: the server holds a remote owner's possession ack (ServerAcknowledgePossession) back this long (s) after a control change. 0 = off."),
		ECVF_Default);
#endif
	/** The owner's restart count in each move (ServerAckPossessionFromMove): 4 bits, wrapping; a count is newer than
	 *  another when it is 1..7 ahead. */
	constexpr uint8 TTMCrewRestartSerialMask = 15;
	/** The first move of a possession can't carry a stamp beyond the time since the possession began plus this (s): the
	 *  owner's stamps start at 0 at its ClientRestart, which comes after the possession. */
	constexpr double TTMCrewAckStampMarginSeconds = 1.0;
	/** Moves with an older restart count are dropped only this long (real s) after the possession began, long enough for
	 *  the old possession's moves in flight; after that any count is taken as this possession's (a count that restarted or
	 *  wrapped must never stop the server running the owner's moves for good). */
	constexpr double TTMCrewOldMoveDropSeconds = 2.0;

	static bool TTMCrewRestartSerialNewer(uint8 A, uint8 B)
	{
		const uint8 Ahead = static_cast<uint8>((A - B) & TTMCrewRestartSerialMask);
		return Ahead >= 1 && Ahead <= 7;
	}

	/** "Trusted client position" log: at most once per this many seconds, and only for errors at least this big. */
	constexpr double TTMMoveTrustLogIntervalSeconds = 0.25;
	constexpr float TTMMoveTrustLogMinErrorCm = 10.f;

	/** Shove only when the push direction is mostly horizontal (not when standing on or landing on a crate). */
	constexpr float TTMMoveShoveMinHorizontalSq = 0.25f;

	/** Round trips above this (s) are treated as this (packet loss spikes must not open huge shove windows). */
	constexpr float TTMMoveMaxRoundTripSeconds = 0.6f;

	/** F2 roll validation. A client works out its roll angle from its own estimate of server time (AGameStateBase:
	 *  about one way behind, plus the age of the last clock update), and its move reaches the server one way later. So
	 *  by the time the server runs the move, the client's angle belongs to a server time about a round trip ago. The
	 *  server accepts any angle the roll had between Now - (round trip + this allowance) and Now + the lead, plus
	 *  ScriptedRollAngleToleranceDeg. The round trip is capped at TTMMoveMaxRoundTripSeconds, so a client can at most
	 *  claim an angle the roll really had within the last 0.75 s: no better than a laggy player, never a free angle. */
	constexpr double TTMMoveRollLatencyAllowanceSeconds = 0.15;
	constexpr double TTMMoveRollClockLeadSeconds = 0.05;

	/** The accepted arc (half width + tolerance) never reaches a half turn, or every angle would pass. */
	constexpr float TTMMoveRollMaxAcceptHalfArcDeg = 170.f;

	/** Trusted-move wall sweep: the capsule is shrunk by this much (cm) so the floor it stands on does not count. */
	constexpr float TTMMoveTrustSweepShrinkCm = 4.f;

	/** Trusted-move wall sweep: a move up to this far (cm) into something we already touch is still allowed (slop). */
	constexpr float TTMMoveTrustPenetrationToleranceCm = 1.f;

	/** Crate copies under the feet: a crate counts when its top is at most this far above our feet (cm), and while
	 *  falling we look this far down plus TTMMoveStandProbeFallSeconds of fall. */
	constexpr float TTMMoveStandTopToleranceCm = 10.f;
	constexpr float TTMMoveStandProbeDownCm = 20.f;
	constexpr float TTMMoveStandProbeFallSeconds = 0.15f;

	/** F2 felt drift is quantized (speed to this many cm/s, direction to this many degrees of yaw) so that it stays
	 *  bit-identical from move to move while the felt push only creeps. The drift is part of the saved move's
	 *  acceleration: un-quantized, every move differed from the last acked one by a few cm/s^2, so every move was
	 *  "important", none combined, and a lost packet at a turnaround (walking uphill against the drift) was simulated on
	 *  the server with the next move's acceleration, which put the server a step ahead: a burst of small corrections at
	 *  100 ms lag (F2 2-player test, 16 Dec 2026). */
	constexpr float TTMMoveDriftSpeedStepCmS = 5.f;
	constexpr float TTMMoveDriftYawStepDeg = 3.f;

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
		return Value <= static_cast<uint8>(ETTMPassengerCarryMode::Dragging) ? static_cast<ETTMPassengerCarryMode>(Value) : ETTMPassengerCarryMode::None;
	}

	/** Server: how often a leading crew member's passenger is re-checked for a drag change (s). */
	constexpr double TTMMoveLeadDragCheckSeconds = 0.25;

	const TCHAR* TTMMovePassengerModeName(ETTMPassengerCarryMode Mode)
	{
		switch (Mode)
		{
		case ETTMPassengerCarryMode::Leading: return TEXT("Leading");
		case ETTMPassengerCarryMode::Carrying: return TEXT("Carrying");
		case ETTMPassengerCarryMode::Dragging: return TEXT("Dragging");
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
	SetMoveResponseDataContainer(EvaMoveResponseContainer);
	// Only for the passenger carry mode (owner only, a byte that rarely changes)
	SetIsReplicatedByDefault(true);
}

void UToTheMoonCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Stage 17 V2 crew body: everyone (the limp look, the carry, the woozy prediction)
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, ReplicatedCrewBodyState);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, ReplicatedCrewWoozyQ);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, bReplicatedCrewLimpMoving);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, ReplicatedCrewCarrier);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, ReplicatedCarriedCrew);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, ReplicatedPassengerCarryMode, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, ReplicatedPassengerDragScale, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, ReplicatedShove, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, ReplicatedEvaRailIndex, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, ReplicatedEvaFlags, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, EvaJetTankNet, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, EvaKickNet, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UToTheMoonCharacterMovementComponent, ReplicatedEvaJetMask, COND_SkipOwner);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, ReplicatedEvaJetPercent5);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, ReplicatedEvaJetState);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, EvaTowState);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, EvaTowTarget);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, AnchorHandle);
	DOREPLIFETIME(UToTheMoonCharacterMovementComponent, LifeRingHold);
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
		// F6a: x0.8 in a suit (the move's suited flag, so it is predicted)
		// V2: woozy x0.5 (the move's factor, so it is predicted)
		return Base * GetCarrySpeedMultiplier() * GetPassengerSpeedMultiplier(ToTheMoonMovementLocal::TTMMovePassengerModeFromByte(PassengerMoveMode))
			* FEvaMovementSim::GetWalkSpeedMultiplier(*this) * GetCrewMoveWoozy();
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
	// (V2: also a crew body with no controller, which the server moves through here with bRunPhysicsWithNoController)
	if (CharacterOwner && (CharacterOwner->IsLocallyControlled() || (!CharacterOwner->GetController() && CharacterOwner->HasAuthority())))
	{
		PullLocalCarryState();
		PullLocalRollState();
		PullLocalCrewBodyState();
		PullLocalEvaState();
		PullLocalEvaJetState();
		PullLocalPeopleState();

		// F5d: a server shove waiting for us starts this move (the saved move and the move data carry it, so replays
		// redo it and the server applies the same shove when it simulates this move)
		ShoveMoveId = 0;
		ShoveMoveVelocity = FVector::ZeroVector;
		if (LocalPendingShoveId != 0 && !CharacterOwner->HasAuthority())
		{
			ShoveMoveId = LocalPendingShoveId;
			ShoveMoveVelocity = LocalPendingShoveVelocity;
			LocalAppliedShoveId = LocalPendingShoveId;
			LocalPendingShoveId = 0;
			Launch(ShoveMoveVelocity);
			// F5 B2: the skid window starts on this move (SetMoveFor saves it, so replays and the server match)
			StartShoveSlide(ShoveMoveId, TEXT("client"));
			UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s applies shove %d (%.0f cm/s) on its own move."), *GetNameSafe(CharacterOwner),
				ShoveMoveId, ShoveMoveVelocity.Size());
		}
	}
	ApplyRollMoveGravity();
	Super::ControlledCharacterMove(InputVector, DeltaSeconds);
}

// ---------------------------------------------------------------------------------------------------------------------
// F5d: predicted server shove (the junction box zap)

bool UToTheMoonCharacterMovementComponent::IsSeatAnchored(const APawn* Pawn)
{
	const ACharacter* Character = Cast<ACharacter>(Pawn);
	if (!Character)
	{
		return false;
	}
	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	if (Move && Move->MovementMode == MOVE_None)
	{
		return true;	// held by a seat (APilotSeat keeps its occupant at MOVE_None)
	}
	return APilotSeat::FindSeatOccupiedBy(Pawn) != nullptr;
}

void UToTheMoonCharacterMovementComponent::ShoveCharacter(const FVector& VelocityCmS, const TCHAR* Why)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}
	// Strapped in (pilot, copilot, jump seat, docking station): the seat holds them; a launch would pull them out of it
	if (CharacterOwner->IsPlayerControlled() && IsSeatAnchored(CharacterOwner))
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s not shoved (%s): strapped into a seat."), *GetNameSafe(CharacterOwner), Why);
		return;
	}
	// The exact numbers the owning client will get (FVector_NetQuantize10: 0.1 cm/s), so both simulate the same move
	const FVector ShoveVel(FMath::RoundToFloat(VelocityCmS.X * 10.f) / 10.f, FMath::RoundToFloat(VelocityCmS.Y * 10.f) / 10.f,
		FMath::RoundToFloat(VelocityCmS.Z * 10.f) / 10.f);
	if (!IsServerForRemoteClient())
	{
		// The host's own character, or an NPC: the server simulates it, so launch it now
		CharacterOwner->LaunchCharacter(ShoveVel, true, true);
		StartShoveSlide(0, TEXT("here"));
		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s shoved %.0f cm/s (%s, launched here)."), *GetNameSafe(CharacterOwner), ShoveVel.Size(), Why);
		return;
	}
	if (bServerShovePending)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: shove %d replaced before its move arrived."), *GetNameSafe(CharacterOwner), ReplicatedShove.Id);
	}
	ReplicatedShove.Id = static_cast<uint8>(ReplicatedShove.Id >= 255 ? 1 : ReplicatedShove.Id + 1);
	ReplicatedShove.Velocity = ShoveVel;
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	ReplicatedShove.SentServerTime = GameState ? static_cast<float>(GameState->GetServerWorldTimeSeconds()) : 0.f;
	bServerShovePending = true;
	ServerPendingShoveVelocity = ShoveVel;
	ServerShoveSentTime = World ? World->GetTimeSeconds() : 0.0;
	CharacterOwner->ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s shoved %.0f cm/s (%s): shove %d sent to its machine."), *GetNameSafe(CharacterOwner),
		ShoveVel.Size(), Why, ReplicatedShove.Id);
}

void UToTheMoonCharacterMovementComponent::OnRep_Shove()
{
	if (!CharacterOwner || CharacterOwner->HasAuthority() || !CharacterOwner->IsLocallyControlled() || ReplicatedShove.Id == 0
		|| ReplicatedShove.Id == LocalAppliedShoveId)
	{
		return;
	}
	// A late joiner (or a packet later than the server waits) gets no old shove: the server has launched it by then
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (GameState && GameState->GetServerWorldTimeSeconds() - ReplicatedShove.SentServerTime > ShoveAckTimeoutSeconds)
	{
		LocalAppliedShoveId = ReplicatedShove.Id;
		return;
	}
	LocalPendingShoveId = ReplicatedShove.Id;
	LocalPendingShoveVelocity = ReplicatedShove.Velocity;
}

void UToTheMoonCharacterMovementComponent::ServerCheckShoveTimeout()
{
	const UWorld* World = GetWorld();
	if (!bServerShovePending || !World || !CharacterOwner || World->GetTimeSeconds() - ServerShoveSentTime < ShoveAckTimeoutSeconds)
	{
		return;
	}
	bServerShovePending = false;
	CharacterOwner->LaunchCharacter(ServerPendingShoveVelocity, true, true);
	UE_LOG(LogCargoPhysics, Warning, TEXT("[Move] %s: shove %d not applied by its machine within %.1f s; launched by the server (a correction follows)."),
		*GetNameSafe(CharacterOwner), ReplicatedShove.Id, ShoveAckTimeoutSeconds);
	// (No skid window here: the client never ran this shove, so a server-only skid would only add corrections.)
}

// F5 B2: the shove skid. Launch alone stopped in about 30 cm (BrakingDecelerationFalling 1500 in the short hop, then
// ground friction). For ShoveSlideSeconds after a shove, braking is one steady deceleration. The window starts on the
// shove's move on both machines and counts down by move time, so the predicted move and the server's match.

bool UToTheMoonCharacterMovementComponent::IsShoveSliding() const
{
	return ShoveSlideRemaining > 0.f
		&& (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking || MovementMode == MOVE_Falling);
}

void UToTheMoonCharacterMovementComponent::StartShoveSlide(uint8 Id, const TCHAR* Side)
{
	ShoveSlideRemaining = ShoveSlideSeconds;
	if (CharacterOwner && !CharacterOwner->bClientUpdating && UpdatedComponent)
	{
		bShoveLogActive = true;
		ShoveLogStart = UpdatedComponent->GetComponentLocation();
		ShoveLogId = Id;
		ShoveLogSide = Side;
		ShoveLogSeconds = 0.f;
	}
}

void UToTheMoonCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	// Stage 11: an ejected passenger outside drifts as the people pull says (server, NPCs only)
	if (bNpcOutsideDrift)
	{
		Velocity = NpcDriftVelocity;
		return;
	}
	// Stage 11: holding a grab handle, no walking (the move's flag, so the owner and the server stop alike); the people
	// pull carries everyone else along the flow path
	if ((PeopleMoveFlags & TTMPeopleMoveFlag::Anchored) != 0)
	{
		Acceleration = FVector::ZeroVector;
	}
	else if ((PeopleMoveFlags & TTMPeopleMoveFlag::Pull) != 0 && ApplyPeoplePullVelocity(DeltaTime))
	{
		return;
	}
	else if ((PeopleMoveFlags & TTMPeopleMoveFlag::Settle) != 0 && ApplyPeopleSettleVelocity(DeltaTime))
	{
		// (Over a shove slide too: the after-burst stumble shove can land on a lagged owner's last Pull moves, and its low
		// slide friction let the pull's speed run on to the door)
		return;
	}
	if (IsShoveSliding())
	{
		Friction *= ShoveSlideFrictionScale;
	}
	else if ((CrewMoveBits & TTMCrewMoveBit::Limp) != 0)
	{
		if (CrewLimpMoveSeconds < LimpStopSeconds)
		{
			// V2: the blackout stops the walker where it dropped
			BrakingDeceleration = FMath::Max(BrakingDeceleration, LimpStopDecelerationCmS2);
		}
		else
		{
			// V2: a limp body slides like a loose body
			Friction *= LimpFrictionScale;
			BrakingDeceleration = FMath::Min(BrakingDeceleration, LimpBrakingDecelerationCmS2);
		}
	}
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}

void UToTheMoonCharacterMovementComponent::ApplyVelocityBraking(float DeltaTime, float Friction, float BrakingDeceleration)
{
	if (IsShoveSliding())
	{
		Super::ApplyVelocityBraking(DeltaTime, 0.f, ShoveSlideDecelerationCmS2);
		return;
	}
	if ((CrewMoveBits & TTMCrewMoveBit::Limp) != 0)
	{
		if (CrewLimpMoveSeconds < LimpStopSeconds)
		{
			Super::ApplyVelocityBraking(DeltaTime, Friction, FMath::Max(BrakingDeceleration, LimpStopDecelerationCmS2));
		}
		else
		{
			Super::ApplyVelocityBraking(DeltaTime, Friction * LimpFrictionScale, FMath::Min(BrakingDeceleration, LimpBrakingDecelerationCmS2));
		}
		return;
	}
	Super::ApplyVelocityBraking(DeltaTime, Friction, BrakingDeceleration);
}

void UToTheMoonCharacterMovementComponent::ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations)
{
	// V2: a limp body lands like a sack (the stop window again, so a toss ends about where it lands, no long slide)
	if (bLimpLandingStops && (CrewMoveBits & TTMCrewMoveBit::Limp) != 0 && !IsShoveSliding())
	{
		CrewLimpMoveSeconds = 0.f;
	}
	Super::ProcessLanded(Hit, RemainingTime, Iterations);
}

void UToTheMoonCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);
	// V2: the limp clock of the move (the blackout stop window), replayed from the saved move
	CrewLimpMoveSeconds = (CrewMoveBits & TTMCrewMoveBit::Limp) != 0 ? FMath::Min(CrewLimpMoveSeconds + DeltaSeconds, 60.f) : 0.f;
	if (ShoveSlideRemaining > 0.f)
	{
		ShoveSlideRemaining = FMath::Max(0.f, ShoveSlideRemaining - DeltaSeconds);
	}
	// The distance line, once per shove per machine (replays re-simulate moves already counted, so they are skipped)
	if (bShoveLogActive && CharacterOwner && !CharacterOwner->bClientUpdating && UpdatedComponent)
	{
		ShoveLogSeconds += DeltaSeconds;
		const float Speed2D = Velocity.Size2D();
		if ((ShoveLogSeconds > 0.1f && Speed2D < 5.f) || ShoveSlideRemaining <= 0.f)
		{
			bShoveLogActive = false;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s shove %d carried %.0f cm in %.2f s (%s)%s."), *GetNameSafe(CharacterOwner), ShoveLogId,
				FVector::Dist2D(UpdatedComponent->GetComponentLocation(), ShoveLogStart), ShoveLogSeconds, ShoveLogSide,
				Speed2D >= 5.f ? TEXT(", still moving when the skid window ended") : TEXT(""));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// F2 felt motion: drift (predicted through the input acceleration) and the scripted full roll (gravity in the move)

bool UToTheMoonCharacterMovementComponent::IsInShipForFeltMotion() const
{
	if (!CharacterOwner || !UpdatedComponent || !CharacterOwner->IsPlayerControlled())
	{
		return false;
	}
	if (MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking && MovementMode != MOVE_Falling)
	{
		return false;	// seated (MOVE_None), flying debug modes
	}
	const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	return Volume && Volume->ContainsPoint(UpdatedComponent->GetComponentLocation());
}

FVector UToTheMoonCharacterMovementComponent::GetFeltDriftVelocity() const
{
	const FVector NavDrift = GetNavFeltDriftVelocity();

	// F5c: leaking holes pull standing players toward them (already quantized, zero while corked), capped together with
	// the felt drift. Normal gravity only (a scripted roll is a debug view).
	if (!IsMovingOnGround() || !IsInShipForFeltMotion() || FMath::Abs(GetGravityDirection().Z) < 0.99f)
	{
		return NavDrift;
	}
	const FVector LeakDrift = UAirLeakComponent::ComputePlayerLeakDrift(this, CharacterOwner, UpdatedComponent->GetComponentLocation(), IsCrouching());
	if (LeakDrift.IsNearlyZero())
	{
		return NavDrift;
	}
	return (NavDrift + LeakDrift).GetClampedToMaxSize(UAirLeakComponent::GetPlayerCombinedMaxCmS(this));
}

FVector UToTheMoonCharacterMovementComponent::GetExtinguisherRecoilVelocity() const
{
	if (!CharacterOwner || !CharacterOwner->IsPlayerControlled() || MovementMode == MOVE_None)
	{
		return FVector::ZeroVector;
	}
	const FVector Raw = URepairPhysicsComponent::ComputeExtinguisherRecoil(CharacterOwner, IsCrouching());
	const float RawSpeed = Raw.Size2D();
	using namespace ToTheMoonMovementLocal;
	// Quantized like the drift (speed and yaw steps), so a steady spray gives the same acceleration move after move
	const float Speed = FMath::RoundToFloat(RawSpeed / TTMMoveDriftSpeedStepCmS) * TTMMoveDriftSpeedStepCmS;
	if (Speed <= 0.f)
	{
		return FVector::ZeroVector;
	}
	const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Raw.Y, Raw.X));
	const float QYawRad = FMath::DegreesToRadians(FMath::RoundToFloat(YawDeg / TTMMoveDriftYawStepDeg) * TTMMoveDriftYawStepDeg);
	return FVector(FMath::Cos(QYawRad), FMath::Sin(QYawRad), 0.f) * Speed;
}

bool UToTheMoonCharacterMovementComponent::IsCorkedInHole() const
{
	// Crew, possessed or not: a cork who blacks out or dies stays in the hole (V2), and V3 unpossesses the dead
	return CharacterOwner && TTMCrewBody::IsCrewPawn(CharacterOwner) && UAirLeakComponent::IsPawnCorked(CharacterOwner);
}

bool UToTheMoonCharacterMovementComponent::CanAttemptJump() const
{
	// V2: no jump limp, waking or woozy
	return !IsCorkedInHole() && (PeopleMoveFlags & TTMPeopleMoveFlag::All) == 0 && CrewMoveBits == 0 && CrewMoveWoozyQ == 255
		&& Super::CanAttemptJump();
}

void UToTheMoonCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	// V2: a limp body presses nothing (no jump, no puff) and lies down (crouch height) inside (Physics/CrewBody.cpp)
	ApplyCrewMoveBeforeState();
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	// F5c: the move that carries a Jump press (the client's move replayed here, or the host's own) starts the cork's
	// wriggle on the server. The jump itself is refused (CanAttemptJump) on both sides from the replicated cork state.
	if (CharacterOwner && CharacterOwner->bPressedJump && CharacterOwner->HasAuthority() && IsCorkedInHole())
	{
		if (UAirLeakComponent* Leak = UAirLeakComponent::Get(this))
		{
			Leak->ServerNotifyCorkJump(CharacterOwner);
		}
	}

	// Stage 11: a server-driven pawn (a passenger) takes the people pull from the server's own state
	if (CharacterOwner && CharacterOwner->HasAuthority() && !CharacterOwner->IsPlayerControlled())
	{
		const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
		PeopleMoveFlags = Pull ? Pull->GetNpcMoveFlags(CharacterOwner) : 0;
	}

	// F6a: EVA transitions (through the open hatch, into the airlock room, grab / let go of a rail, push off, puffs)
	FEvaMovementSim::UpdateState(*this, DeltaSeconds);
}

FVector UToTheMoonCharacterMovementComponent::GetNavFeltDriftVelocity() const
{
	if (!IsMovingOnGround() || !IsInShipForFeltMotion())
	{
		return FVector::ZeroVector;
	}
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return FVector::ZeroVector;
	}
	using namespace ToTheMoonMovementLocal;
	const FVector Push = ProjectToGravityFloor(Nav->GetFeltPushWorldCmS2());
	const float PushG = Push.Size() / 980.f;
	const FShipFeltMotionTuning& Tuning = Nav->GetFeltTuning();
	const float RawSpeed = FMath::Min((PushG - Tuning.PlayerCalmG) * Tuning.PlayerDriftCmSPerG, Tuning.PlayerMaxDriftCmS);

	// Quantized (see TTMMoveDriftSpeedStepCmS): steady drift gives the same acceleration move after move
	const float DriftSpeed = FMath::RoundToFloat(RawSpeed / TTMMoveDriftSpeedStepCmS) * TTMMoveDriftSpeedStepCmS;
	if (DriftSpeed <= 0.f)
	{
		return FVector::ZeroVector;
	}
	const FVector GravityDir = GetGravityDirection();
	if (FMath::Abs(GravityDir.Z) > 0.99f)
	{
		// Normal gravity (the felt push is horizontal): quantize the direction's yaw
		const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Push.Y, Push.X));
		const float QYawRad = FMath::DegreesToRadians(FMath::RoundToFloat(YawDeg / TTMMoveDriftYawStepDeg) * TTMMoveDriftYawStepDeg);
		return FVector(FMath::Cos(QYawRad), FMath::Sin(QYawRad), 0.f) * DriftSpeed;
	}
	// Custom gravity (a roll; the felt push is normally off then): quantize each component instead
	const FVector Raw = Push.GetSafeNormal() * DriftSpeed;
	return FVector(FMath::RoundToFloat(Raw.X / TTMMoveDriftSpeedStepCmS), FMath::RoundToFloat(Raw.Y / TTMMoveDriftSpeedStepCmS),
		FMath::RoundToFloat(Raw.Z / TTMMoveDriftSpeedStepCmS)) * TTMMoveDriftSpeedStepCmS;
}

FVector UToTheMoonCharacterMovementComponent::ScaleInputAcceleration(const FVector& InputAcceleration) const
{
	// F5c: a human cork cannot walk (zero input in the saved move, so the server replays the same standstill)
	if (IsCorkedInHole())
	{
		return FVector::ZeroVector;
	}
	// V2: a limp body takes no input (the felt drift below still slides it)
	const FVector Scaled = IsCrewMoveLocked() ? FVector::ZeroVector : Super::ScaleInputAcceleration(InputAcceleration);

	// F6a: outside, the input is only the rail controls (no drift, no recoil: the EVA modes have their own felt push)
	if (IsOutside())
	{
		return Scaled;
	}

	// Only new local moves come through here (the server and replays use the acceleration saved in the move), so the
	// drift is part of the predicted move like the player's own stick. Its size asks for DriftSpeed through the analog
	// input modifier (|accel| / max accel scales the max speed); with input the two add and are clamped to full input.
	// F5b: the extinguisher's recoil rides the same way (walking at the fire still gets you there, slower).
	const FVector Drift = GetFeltDriftVelocity() + GetExtinguisherRecoilVelocity();
	if (Drift.IsNearlyZero())
	{
		return Scaled;
	}
	const float MaxSpeed = FMath::Max(GetMaxSpeed(), 1.f);
	const FVector DriftAccel = Drift * (GetMaxAcceleration() / MaxSpeed);
	return (Scaled + DriftAccel).GetClampedToMaxSize(GetMaxAcceleration());
}

uint8 UToTheMoonCharacterMovementComponent::QuantizeRollAngle(float Deg)
{
	const float Wrapped = FMath::Fmod(FMath::Fmod(Deg, 360.f) + 360.f, 360.f);
	return static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Wrapped * (256.f / 360.f)), 0, 255));
}

void UToTheMoonCharacterMovementComponent::PullLocalRollState()
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	float Deg = 0.f;
	if (Nav && Nav->GetScriptedRollAngleDeg(Deg) && (bRollGravityApplied || IsInShipForFeltMotion()))
	{
		bRollMoveActive = true;
		RollMoveQ = QuantizeRollAngle(Deg);
	}
	else
	{
		bRollMoveActive = false;
		RollMoveQ = 0;
	}
}

void UToTheMoonCharacterMovementComponent::ServerResolveClientRoll(bool bClientActive, uint8 ClientQ)
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		bRollMoveActive = false;
		RollMoveQ = 0;
		return;
	}

	using namespace ToTheMoonMovementLocal;
	const FShipScriptedRollState& Roll = Nav->GetScriptedRollState();
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	const double Start = Roll.StartServerTime;
	const double End = Roll.StartServerTime + Roll.DurationSeconds;
	const double Grace = ScriptedRollGraceSeconds;

	// The server times the client's angle can belong to (see TTMMoveRollLatencyAllowanceSeconds): the move's own time
	// is about a round trip ago, give or take the clock estimate's jitter
	const double LatencyWindow = static_cast<double>(GetClientRoundTripSeconds()) + TTMMoveRollLatencyAllowanceSeconds;
	const double EarliestMoveTime = Now - LatencyWindow;
	const double LatestMoveTime = Now + TTMMoveRollClockLeadSeconds;

	float ServerDeg = 0.f;
	const bool bServerRolling = Nav->GetScriptedRollAngleDeg(ServerDeg);

	bool bAccept = false;
	float AcceptMidDeg = 0.f;
	float AcceptHalfArcDeg = 0.f;
	if (bClientActive)
	{
		// A roll ran (or runs) around the move's time, and the client's angle is on (or near) the arc the roll swept
		// in that time window (clamped to its span). The eased angle only ever grows (or shrinks, rolling left), so the
		// arc is the angles at the two ends of the window.
		if (Roll.Serial != 0 && LatestMoveTime >= Start - Grace && EarliestMoveTime <= End + Grace)
		{
			FShipScriptedRollState Clamped = Roll;
			Clamped.bActive = true;
			float EarlyDeg = 0.f;
			float LateDeg = 0.f;
			Clamped.GetAngleDeg(FMath::Clamp(EarliestMoveTime, Start, End - 0.001), EarlyDeg);
			Clamped.GetAngleDeg(FMath::Clamp(LatestMoveTime, Start, End - 0.001), LateDeg);
			AcceptMidDeg = 0.5f * (EarlyDeg + LateDeg);
			AcceptHalfArcDeg = FMath::Min(0.5f * FMath::Abs(LateDeg - EarlyDeg) + ScriptedRollAngleToleranceDeg, TTMMoveRollMaxAcceptHalfArcDeg);
			const float Diff = FMath::Abs(FMath::FindDeltaAngleDegrees(DequantizeRollAngle(ClientQ), AcceptMidDeg));
			bAccept = Diff <= AcceptHalfArcDeg;
		}
	}
	else
	{
		// Not rolling: fine unless the server is in the middle of a roll (the client may not have heard of it yet at
		// the start, or stopped a moment early at the end: the angle is near 0 there anyway; both edges are a latency
		// window wider). A client outside the cabin, or seated, does not take part either.
		bAccept = !bServerRolling || EarliestMoveTime - Start < Grace || End - LatestMoveTime < Grace || !IsInShipForFeltMotion();
	}

	if (bAccept)
	{
		bRollMoveActive = bClientActive;
		RollMoveQ = bClientActive ? ClientQ : 0;
		return;
	}

	bRollMoveActive = bServerRolling;
	RollMoveQ = bServerRolling ? QuantizeRollAngle(ServerDeg) : 0;
	if (World && World->GetTimeSeconds() - LastRollRejectLogTime > 1.0)
	{
		LastRollRejectLogTime = World->GetTimeSeconds();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: client's scripted roll state (%s, %.0f deg) refused; server's used (%s, %.0f deg; accepted %.0f +- %.0f deg, latency window %.0f ms)."),
			*GetNameSafe(CharacterOwner), bClientActive ? TEXT("on") : TEXT("off"), DequantizeRollAngle(ClientQ),
			bServerRolling ? TEXT("on") : TEXT("off"), ServerDeg, AcceptMidDeg, AcceptHalfArcDeg, LatencyWindow * 1000.0);
	}
}

void UToTheMoonCharacterMovementComponent::ApplyRollMoveGravity()
{
	if (!CharacterOwner)
	{
		return;
	}

	if (bRollMoveActive)
	{
		const UShipNavComponent* Nav = UShipNavComponent::Get(this);
		if (!Nav)
		{
			return;
		}
		if (!bRollGravityApplied)
		{
			// Turn with the gravity: PhysicsRotation keeps the capsule upright in the gravity frame and takes its yaw from
			// the view (AToTheMoonCameraManager warps the view with the gravity). Same rules on the server and the client.
			bRollGravityApplied = true;
			bSavedUseControllerRotationYaw = CharacterOwner->bUseControllerRotationYaw;
			bSavedUseControllerDesiredRotation = bUseControllerDesiredRotation;
			bSavedOrientRotationToMovement = bOrientRotationToMovement;
			SavedRotationRate = RotationRate;
			CharacterOwner->bUseControllerRotationYaw = false;
			bUseControllerDesiredRotation = true;
			bOrientRotationToMovement = false;
			RotationRate = FRotator(RotationRate.Pitch, FMath::Max(static_cast<float>(RotationRate.Yaw), ScriptedRollYawRateDegS), RotationRate.Roll);
			UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: scripted roll gravity on (%s)."), *GetNameSafe(CharacterOwner),
				CharacterOwner->IsLocallyControlled() ? TEXT("local") : TEXT("server, remote client"));
		}
		else if (MovementMode != MOVE_None)
		{
			// The roll owns the rotation rules until it ends, so it takes them again every move, on both sides, in case
			// something put them back mid-roll (APilotSeat keeps them while seated and leaves them alone on getting up
			// while the gravity is turned, but other code might not). The values restored at the end stay the ones saved
			// when the roll started.
			CharacterOwner->bUseControllerRotationYaw = false;
			bUseControllerDesiredRotation = true;
			bOrientRotationToMovement = false;
		}
		SetGravityDirection(Nav->GetCabinGravityDirection(DequantizeRollAngle(RollMoveQ)));
		return;
	}

	if (bRollGravityApplied)
	{
		bRollGravityApplied = false;
		SetGravityDirection(DefaultGravityDirection);
		bUseControllerDesiredRotation = bSavedUseControllerDesiredRotation;
		bOrientRotationToMovement = bSavedOrientRotationToMovement;
		RotationRate = SavedRotationRate;
		if (MovementMode != MOVE_None)	// a pilot seat owns this flag while seated
		{
			CharacterOwner->bUseControllerRotationYaw = bSavedUseControllerRotationYaw;
		}
		// Stand upright again (an early stop leaves the capsule tilted)
		if (UpdatedComponent)
		{
			const FRotator Current = UpdatedComponent->GetComponentRotation();
			UpdatedComponent->SetWorldRotation(FRotator(0.f, Current.Yaw, 0.f));
		}
		UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: scripted roll gravity off."), *GetNameSafe(CharacterOwner));
	}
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

		// V2 crew body: limp (no input) and woozy, the client's within the grace (before the EVA inputs, which it masks)
		ServerResolveClientCrewBody(CarryData);

		// F2 scripted roll: the client's gravity angle, if close to the server's
		ServerResolveClientRoll(CarryData ? CarryData->bRollActive : false, CarryData ? CarryData->RollQ : 0);

		// F6a EVA: the client's inputs, felt push and tether limit, validated
		ServerResolveClientEva(CarryData);
		ServerResolveClientEvaJets(CarryData);
		ApplyRollMoveGravity();

		// Stage 11 people pull: the client's pull and anchor flags, within the grace window (after the EVA flags: a
		// clipped-on spacewalker is never pulled)
		if (CarryData)
		{
			ServerResolveClientPeople(CarryData->PeopleFlags, DeltaTime);
		}
		else
		{
			PullLocalPeopleState();
		}

		// F5d: the move the client applied our shove on gets the same shove here (our velocity, not the client's)
		ShoveMoveId = CarryData ? CarryData->ShoveId : 0;
		if (ShoveMoveId != 0 && bServerShovePending && ShoveMoveId == ReplicatedShove.Id)
		{
			bServerShovePending = false;
			Launch(ServerPendingShoveVelocity);
			StartShoveSlide(ShoveMoveId, TEXT("server"));
			UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: shove %d applied on the client's move."), *GetNameSafe(CharacterOwner), ShoveMoveId);
		}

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
		// V2: a limp body takes no input (whatever the move says; the drift of the felt push is lost for that move)
		if (IsCrewMoveLocked())
		{
			Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, FVector::ZeroVector);
			ServerRecordCrewMoveCrouch(ClientTimeStamp);
			return;
		}
	}
	Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
	ServerRecordCrewMoveCrouch(ClientTimeStamp);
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

	// R3: a crate walked into is shoved, not set down (the Quick-Ratchet self-latch skips it until it is carried again)
	if (bAuthority)
	{
		if (ACargoCrate* ShovedCrate = Cast<ACargoCrate>(BodyOwner))
		{
			ShovedCrate->NoteShovedByCharacter();
		}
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

	// F6e: leaving the float (a rail, inside, a correction) ends the jets' transient state, which only the float move
	// updates: else a rail grab mid-thrust plays the leftover spool out after the push-off with no key held
	const bool bWasFloat = PreviousMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(ETTMEvaMoveMode::Float);
	const bool bIsFloat = MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(ETTMEvaMoveMode::Float);
	if (bWasFloat && !bIsFloat)
	{
		EvaJetSpool = FVector::ZeroVector;
		EvaJetPushNow = FVector::ZeroVector;
		EvaJetFiringMaskNow = 0;
		EvaJetPressSeconds = 0.0f;
		bEvaHoldAnchored = false;
		EvaHoldOverpoweredSeconds = 0.0f;
		bEvaHoldGaveUp = false;
	}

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
	// Nobody stands on a passenger (or other NPC pawn): never a base, so a crew member never rides up on one (stage 8
	// round 8: a client rode up on the stowaway's capsule)
	if (IsNonPlayerPawn(Hit.GetActor()))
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
	case ETTMPassengerCarryMode::Dragging: return PassengerLeadingSpeedMultiplier * FMath::Clamp(ReplicatedPassengerDragScale, 0.1f, 1.f);
	default: return 1.f;
	}
}

ETTMPassengerCarryMode UToTheMoonCharacterMovementComponent::ServerResolveLeadDrag(ETTMPassengerCarryMode Requested)
{
	if (Requested != ETTMPassengerCarryMode::Leading && Requested != ETTMPassengerCarryMode::Dragging)
	{
		return Requested;
	}
	// The passenger whose hand we hold (a handful of passengers at most; server only, a few times a second)
	float Drag = 1.f;
	for (TActorIterator<APassengerCharacter> It(GetWorld()); It; ++It)
	{
		const FPassengerNetState& State = It->GetNetState();
		if (State.LedBy == CharacterOwner && !State.bRemoved)
		{
			Drag = FMath::Clamp(It->GetLeadSpeedMultiplier(), 0.1f, 1.f);
			break;
		}
	}
	if (Drag >= 0.999f)
	{
		return ETTMPassengerCarryMode::Leading;
	}
	// The scale only ever changes together with a mode change (or while not Dragging), so a move never sees a new
	// scale under its old mode
	if (ReplicatedPassengerCarryMode != ETTMPassengerCarryMode::Dragging)
	{
		ReplicatedPassengerDragScale = Drag;
	}
	return ETTMPassengerCarryMode::Dragging;
}

void UToTheMoonCharacterMovementComponent::ServerUpdateLeadDrag()
{
	using namespace ToTheMoonMovementLocal;

	const UWorld* World = GetWorld();
	if (!CharacterOwner || !World || CharacterOwner->GetLocalRole() != ROLE_Authority
		|| (ReplicatedPassengerCarryMode != ETTMPassengerCarryMode::Leading && ReplicatedPassengerCarryMode != ETTMPassengerCarryMode::Dragging))
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now - LastLeadDragCheckTime < TTMMoveLeadDragCheckSeconds)
	{
		return;
	}
	LastLeadDragCheckTime = Now;
	// Turned Stubborn while led (the horn's roll), or calmed down: switch modes (the grace window covers the client)
	SetPassengerCarryMode(ETTMPassengerCarryMode::Leading);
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
		// Stage 13: leading a Stubborn passenger is Dragging (the passenger's drag rides with the mode)
		Mode = ServerResolveLeadDrag(Mode);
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

		LastLeadDragCheckTime = Now;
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
	const bool bValidByte = ClientModeByte <= static_cast<uint8>(ETTMPassengerCarryMode::Dragging);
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
	// A pawn our moves ignore (the stowaway slipping past at its reveal) is overlapped on purpose: not a reason to refuse
	Params.AddIgnoredActors(Capsule->GetMoveIgnoreActors());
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
	UpdateCrewControlChange();	// V3: a re-possess or an unpossess resets the crew-body move state before this tick's move
	// Server, remote player: a teleport between its moves (a debug command RPC, a timer) shows up here at the latest
	CheckServerDisplacement(TEXT("tick"));
	ServerCheckShoveTimeout();
	ServerTrackSuit();
	ServerUpdateEvaTow();
	ServerUpdateLeadDrag();
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TrackServerLocation();	// based movement (standing on a moving crate) moves it inside the tick
	UpdateClientCrateStandIgnores();
	UpdateAttachedPawnIgnores();
	UpdateEvaTowIgnores();
	UpdateEvaJetCues(DeltaTime);
	// V2 crew body: the carry's end rules (server), then the look on every machine
	ServerUpdateCrewCarry();
	UpdateCrewBodyLocal(DeltaTime);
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
	UpdateCrewControlChange();	// V3: a re-possess seen before its first move judges anything
	CheckServerDisplacement(TEXT("between moves"));
	if (!ServerAckPossessionFromMove(MoveData))	// before the engine's possession check in Super
	{
		return;	// a move from before this possession: never run (its stamp is the old possession's)
	}
	const FVector BeforeMove = UpdatedComponent ? UpdatedComponent->GetComponentLocation() : FVector::ZeroVector;
#if !UE_BUILD_SHIPPING
	const FNetworkPredictionData_Server_Character* StampData = HasPredictionData_Server() ? GetPredictionData_Server_Character() : nullptr;
	const float StampBefore = StampData ? StampData->CurrentClientTimeStamp : -1.0f;
	const APlayerController* StampPC = CharacterOwner ? Cast<APlayerController>(CharacterOwner->GetController()) : nullptr;
	const bool bStampAcked = StampPC && StampPC->AcknowledgedPawn == CharacterOwner;
#endif
	Super::ServerMove_PerformMovement(MoveData);
	if (const UWorld* World = GetWorld(); World && UpdatedComponent && World->GetTimeSeconds() - CrewControlChangedAt < 4.0)
	{
		// V3: the first moves after a re-possess, in detail
#if !UE_BUILD_SHIPPING
		const FNetworkPredictionData_Server_Character* StampAfterData = HasPredictionData_Server() ? GetPredictionData_Server_Character() : nullptr;
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: move stamp %.3f after the control change (+%.2f s): client at %s, server %s -> %s, mode %d; server stamp %.3f -> %.3f, possession acked %d, accel %.0f."),
			*GetNameSafe(CharacterOwner), MoveData.TimeStamp, World->GetTimeSeconds() - CrewControlChangedAt, *MoveData.Location.ToCompactString(),
			*BeforeMove.ToCompactString(), *UpdatedComponent->GetComponentLocation().ToCompactString(), static_cast<int32>(MovementMode),
			StampBefore, StampAfterData ? StampAfterData->CurrentClientTimeStamp : -1.0f, bStampAcked ? 1 : 0, MoveData.Acceleration.Size());
#else
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: move stamp %.3f after the control change (+%.2f s): client at %s, server %s -> %s, mode %d."),
			*GetNameSafe(CharacterOwner), MoveData.TimeStamp, World->GetTimeSeconds() - CrewControlChangedAt, *MoveData.Location.ToCompactString(),
			*BeforeMove.ToCompactString(), *UpdatedComponent->GetComponentLocation().ToCompactString(), static_cast<int32>(MovementMode));
#endif
	}
	// After the move and its error handling (a trusted or engine adopt moves the capsule too)
	TrackServerLocation();
}

void UToTheMoonCharacterMovementComponent::ResetPredictionData_Client()
{
#if !UE_BUILD_SHIPPING
	if (const UWorld* World = GetWorld(); World && CharacterOwner && World->GetTimeSeconds() - CrewControlChangedAt < 4.0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: client prediction data reset (+%.2f s after the control change, role %d)."),
			*GetNameSafe(CharacterOwner), World->GetTimeSeconds() - CrewControlChangedAt, static_cast<int32>(CharacterOwner->GetLocalRole()));
	}
#endif
	// The owner's ClientRestart of this pawn (APlayerController::ClientRestart: AcknowledgePossession, then
	// PawnClientRestart, which resets here): a new restart count, sent with every move from now on
	// The count lives on the controller (it outlives this copy of the pawn, which relevancy can cull and send again fresh)
	APlayerController* RestartPC = CharacterOwner ? Cast<APlayerController>(CharacterOwner->GetController()) : nullptr;
	if (RestartPC && RestartPC->IsLocalController() && RestartPC->AcknowledgedPawn == CharacterOwner && !CharacterOwner->HasAuthority())
	{
		AToTheMoonPlayerController* CountPC = Cast<AToTheMoonPlayerController>(RestartPC);
		uint8& Count = CountPC ? CountPC->CrewOwnerRestartCount : CrewClientRestartSerial;
		Count = static_cast<uint8>((Count + 1) & ToTheMoonMovementLocal::TTMCrewRestartSerialMask);
		CrewClientRestartSerial = Count;
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: owner restart %d (its move stamps start at 0)."), *GetNameSafe(CharacterOwner),
			static_cast<int32>(CrewClientRestartSerial));
	}
	Super::ResetPredictionData_Client();
}

void UToTheMoonCharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	if (CharacterOwner && CharacterOwner->HasAuthority())
	{
		CharacterOwner->ReceiveControllerChangedDelegate.AddUniqueDynamic(this, &UToTheMoonCharacterMovementComponent::OnCrewControllerChanged);
	}
}

void UToTheMoonCharacterMovementComponent::OnCrewControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	// Each possession is acked on its own: nothing of the old one's ack carries over, and this runs before
	// APlayerController::OnPossess resets the prediction data (that reset is never skipped)
	bCrewAckedFromMove = false;
	CrewSerialNow = -1;
	APlayerController* NewPC = Cast<APlayerController>(NewController);
	if (const AToTheMoonPlayerController* CountPC = Cast<AToTheMoonPlayerController>(NewPC))
	{
		CrewSerialBase = CountPC->CrewServerRestartCountSeen;
	}
	else
	{
		CrewSerialBase = (NewPC && NewPC == CrewSerialPC.Get()) ? static_cast<int32>(CrewSerialLast) : -1;
	}
	CrewPossessedAt = FPlatformTime::Seconds();
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: controller %s -> %s (server); the owner's moves before restart count %d are from before."),
		*GetNameSafe(CharacterOwner), *GetNameSafe(OldController), *GetNameSafe(NewController), CrewSerialBase);
}

bool UToTheMoonCharacterMovementComponent::ServerAckPossessionFromMove(const FCharacterNetworkMoveData& MoveData)
{
	using namespace ToTheMoonMovementLocal;
	const UWorld* World = GetWorld();
	APlayerController* PC = CharacterOwner ? Cast<APlayerController>(CharacterOwner->GetController()) : nullptr;
	if (!World || !PC || PC->GetPawn() != CharacterOwner || !IsServerForRemoteClient())
	{
		return true;
	}
	const double Now = World->GetTimeSeconds();
	bool bAckFromMove = true;
#if !UE_BUILD_SHIPPING
	bAckFromMove = GTTMCrewAckFromMove != 0;
	if (CrewTestAckHoldUntil >= 0.0)
	{
		if (Now < CrewTestAckHoldUntil)
		{
			if (PC->AcknowledgedPawn == CharacterOwner && !bCrewAckedFromMove)
			{
				// The RPC "has not arrived yet"
				PC->AcknowledgedPawn = nullptr;
				if (!bCrewTestAckHeld)
				{
					UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: test: the possession ack is held back until +%.2f s."), *GetNameSafe(CharacterOwner),
						CrewTestAckHoldUntil - CrewControlChangedAt);
				}
				bCrewTestAckHeld = true;
			}
		}
		else
		{
			CrewTestAckHoldUntil = -1.0;
			if (bCrewTestAckHeld)
			{
				// The held RPC arrives now, late: what APlayerController::ServerAcknowledgePossession does
				bCrewTestAckHeld = false;
				PC->AcknowledgedPawn = CharacterOwner;
				UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: test: the held possession ack arrives (+%.2f s)."), *GetNameSafe(CharacterOwner),
					Now - CrewControlChangedAt);
				ResetPredictionData_Server();
			}
		}
	}
#endif
	if (!bAckFromMove)
	{
		return true;	// the engine's own wait (test)
	}
	const uint8 Serial = static_cast<uint8>(static_cast<const FToTheMoonCharacterNetworkMoveData&>(MoveData).CrewRestartSerial & TTMCrewRestartSerialMask);
	const double Into = FPlatformTime::Seconds() - CrewPossessedAt;
	const bool bFirst = CrewSerialNow < 0;
	// From before this possession: older than (or the same as) the owner's last restart count before it, or older than the
	// one this possession was acked with. Moves come in order, so none of the new possession's is ever taken for one
	const bool bOld = bFirst ? (CrewSerialBase >= 0 && !TTMCrewRestartSerialNewer(Serial, static_cast<uint8>(CrewSerialBase)))
		: TTMCrewRestartSerialNewer(static_cast<uint8>(CrewSerialNow), Serial);
	// Only for a short while: moves of the old possession in flight are in by then, so an "old" count that still comes is
	// the owner's count that restarted or wrapped; it is taken as this possession's (once), never dropped for good
	const bool bTakeLate = bOld && Into > TTMCrewOldMoveDropSeconds;
	if (bOld && !bTakeLate)
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[CrewBody] %s: a move from before this possession dropped (restart %d, stamp %.3f, +%.2f s)."),
			*GetNameSafe(CharacterOwner), static_cast<int32>(Serial), MoveData.TimeStamp, Into);
		return false;
	}
	if (bTakeLate)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[CrewBody] %s: moves with restart %d (older than %d) still come %.1f s into the possession: taken as this possession's."),
			*GetNameSafe(CharacterOwner), static_cast<int32>(Serial), bFirst ? CrewSerialBase : CrewSerialNow, Into);
	}
	const bool bRestarted = bFirst || bTakeLate || TTMCrewRestartSerialNewer(Serial, static_cast<uint8>(CrewSerialNow));
	if (bRestarted && bFirst && !bTakeLate && CrewSerialBase < 0 && MoveData.TimeStamp > Into + TTMCrewAckStampMarginSeconds)
	{
		// No restart count from this owner to compare with (a new owner): a stamp the new possession can't have yet is
		// not taken as its ack. The engine's wait (the ack RPC) handles this one
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: a move with stamp %.3f, %.2f s into the possession, not taken as its ack."),
			*GetNameSafe(CharacterOwner), MoveData.TimeStamp, Into);
		return true;
	}
	CrewSerialPC = PC;
	CrewSerialLast = Serial;
	if (AToTheMoonPlayerController* CountPC = Cast<AToTheMoonPlayerController>(PC))
	{
		CountPC->CrewServerRestartCountSeen = Serial;
	}
	if (bRestarted)
	{
		// The owner restarted with this pawn (this possession's first move, or a resent ClientRestart): its stamps start at
		// 0 again. Ack here, as its ack RPC would (it may be late: the packet that had it lost and resent), so this move and
		// the ones after it run (not taken with no movement), and that RPC's reset is skipped (ResetPredictionData_Server)
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: possession acked from the owner's move (restart %d, stamp %.3f, +%.2f s into the possession; ack RPC %s)."),
			*GetNameSafe(CharacterOwner), static_cast<int32>(Serial), MoveData.TimeStamp, Into,
			PC->AcknowledgedPawn == CharacterOwner ? TEXT("in already") : TEXT("not in yet"));
		CrewSerialNow = Serial;
		PC->AcknowledgedPawn = CharacterOwner;
		bCrewOwnServerReset = true;
		ResetPredictionData_Server();
		bCrewOwnServerReset = false;
		bCrewAckedFromMove = true;
	}
	return true;
}

void UToTheMoonCharacterMovementComponent::ResetPredictionData_Server()
{
	const UWorld* ResetWorld = GetWorld();
	const APlayerController* ResetPC = CharacterOwner ? Cast<APlayerController>(CharacterOwner->GetController()) : nullptr;
	const bool bAckReset = !bCrewOwnServerReset && ResetPC && ResetPC->AcknowledgedPawn == CharacterOwner && ResetPC->GetPawn() == CharacterOwner;
#if !UE_BUILD_SHIPPING
	if (bAckReset && ResetWorld && CrewTestAckHoldUntil >= 0.0 && ResetWorld->GetTimeSeconds() < CrewTestAckHoldUntil && !bCrewAckedFromMove)
	{
		// Test: the ack RPC came in during the hold; it is delivered (with this reset) when the hold ends
		bCrewTestAckHeld = true;
		return;
	}
#endif
	if (bAckReset && bCrewAckedFromMove)
	{
		// An ack RPC of this possession, which is acked from the owner's moves (each restart of it resets there): its reset
		// would throw away the moves since. The flag goes with the possession (OnCrewControllerChanged)
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: a possession ack RPC arrived; its server move reset skipped (acked from the owner's moves)."),
			*GetNameSafe(CharacterOwner));
		return;
	}
#if !UE_BUILD_SHIPPING
	if (const UWorld* World = ResetWorld; World && CharacterOwner && World->GetTimeSeconds() - CrewControlChangedAt < 4.0)
	{
		const FNetworkPredictionData_Server_Character* Data = HasPredictionData_Server() ? GetPredictionData_Server_Character() : nullptr;
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: server prediction data reset (+%.2f s after the control change, server stamp was %.3f)."),
			*GetNameSafe(CharacterOwner), World->GetTimeSeconds() - CrewControlChangedAt, Data ? Data->CurrentClientTimeStamp : -1.0f);
	}
#endif
	Super::ResetPredictionData_Server();
}

void UToTheMoonCharacterMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// V2: a carry ends with either person (Physics/CrewBody.cpp)
	EndCrewBodyOnEndPlay();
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
	// F6c: a tow ends with either person (EVA/EvaTow.cpp)
	if (CharacterOwner && CharacterOwner->HasAuthority())
	{
		if (ACharacter* Towed = GetEvaTowTarget())
		{
			if (UToTheMoonCharacterMovementComponent* TowedMove = Cast<UToTheMoonCharacterMovementComponent>(Towed->GetCharacterMovement()))
			{
				TowedMove->ServerEndEvaTow(false, FVector::ZeroVector, TEXT("the rescuer left"));
			}
		}
		if (IsEvaTowed())
		{
			ServerEndEvaTow(false, FVector::ZeroVector, TEXT("the towed person left"));
		}
	}
	if (AActor* TowIgnored = EvaTowIgnoredActor.Get())
	{
		if (UPrimitiveComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr)
		{
			Capsule->IgnoreActorWhenMoving(TowIgnored, false);
		}
	}
	EvaTowIgnoredActor.Reset();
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

	// F6c tow: the towed owner tows against its own copy of the rescuer (a ping from the server's): take its position,
	// whatever the mode (it may cross the hatch a move before or after the server's copy). From the same budget as the
	// crate trust, sized for the tow: it holds up to TowClientTrustCm and refills at twice the tow's top speed, so a
	// client can never gain more than its own legal speed again through it (each adopt re-syncs the two copies, so a
	// tow's per-move error is a few cm).
	if (ServerTrustsEvaTowClient(ClientWorldLocation))
	{
		const FEvaPhysicsTuning& TowTuning = UEvaPhysicsSettings::GetTuning();
		const float TowError = static_cast<float>(FVector::Dist(ClientWorldLocation, UpdatedComponent->GetComponentLocation()));
		const float TowCap = FMath::Max(PhysicsContactClientTrustCm, TowTuning.TowClientTrustCm);
		const float TowRefill = FMath::Max(PhysicsContactTrustCmPerSecond, 2.f * TowTuning.TowMaxSpeedCmS);
		TrustBudgetCm = TrustBudgetCm < 0.f ? TowCap
			: FMath::Min(TowCap, FMath::Max(TrustBudgetCm, 0.f) + static_cast<float>(Now - TrustBudgetTime) * TowRefill);
		TrustBudgetTime = Now;
		if (TowError <= TrustBudgetCm && IsTrustedMoveClear(ClientWorldLocation))
		{
			TrustBudgetCm -= TowError;
			bTrustClientPositionThisMove = true;
			bNetworkLargeClientCorrection = false;
			return false;
		}
		if (Now - LastTrustLogTime >= TTMMoveTrustLogIntervalSeconds)
		{
			LastTrustLogTime = Now;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Move] %s: did not trust towed client position (error %.1f cm, %s); corrected"),
				*GetNameSafe(CharacterOwner), TowError, TowError > TrustBudgetCm ? TEXT("over the tow budget") : TEXT("a wall is in the way"));
		}
		return true;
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
	bRollActive = false;
	RollQ = 0;
	ShoveId = 0;
	ShoveVelocity = FVector::ZeroVector;
	ShoveSlideLeft = 0.f;
	bEvaStart = false;
	EvaFlags = 0;
	EvaFeltX = 0;
	EvaFeltY = 0;
	EvaLimitCm = 0;
	EvaRailIndex = 255;
	EvaPuffTokens = -1.f;
	EvaRegrabLeft = 0.f;
	EvaJetFlags = 0;
	EvaKickId = 0;
	EvaKickVelocity = FVector::ZeroVector;
	EvaJetTank = 100.f;
	EvaJetSpool = FVector::ZeroVector;
	EvaHoldAnchor = FVector::ZeroVector;
	bEvaHoldAnchored = false;
	EvaJetPressSeconds = 0.f;
	EvaHoldOverpoweredSeconds = 0.f;
	bEvaHoldGaveUp = false;
	PeopleFlags = 0;
	CrewBits = 0;
	CrewWoozyQ = 255;
	CrewLimpSeconds = 0.f;
	CrewRestartSerial = 0;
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
		bRollActive = Movement->bRollMoveActive;
		RollQ = Movement->RollMoveQ;
		ShoveId = Movement->ShoveMoveId;
		ShoveVelocity = Movement->ShoveMoveVelocity;
		ShoveSlideLeft = Movement->ShoveSlideRemaining;
		bEvaStart = Movement->IsOutside();
		EvaFlags = Movement->EvaMoveFlags;
		EvaFeltX = Movement->EvaMoveFeltX;
		EvaFeltY = Movement->EvaMoveFeltY;
		EvaLimitCm = Movement->EvaMoveLimitCm;
		EvaRailIndex = Movement->EvaRailIndex;
		EvaPuffTokens = Movement->EvaPuffTokens;
		EvaRegrabLeft = Movement->EvaRegrabLeft;
		EvaJetFlags = Movement->EvaJetMoveFlags;
		EvaKickId = Movement->EvaMoveKickId;
		EvaKickVelocity = Movement->EvaMoveKickVelocity;
		EvaJetTank = Movement->EvaJetTank;
		EvaJetSpool = Movement->EvaJetSpool;
		EvaHoldAnchor = Movement->EvaHoldAnchor;
		bEvaHoldAnchored = Movement->bEvaHoldAnchored;
		EvaJetPressSeconds = Movement->EvaJetPressSeconds;
		EvaHoldOverpoweredSeconds = Movement->EvaHoldOverpoweredSeconds;
		bEvaHoldGaveUp = Movement->bEvaHoldGaveUp;
		PeopleFlags = Movement->PeopleMoveFlags;
		CrewBits = Movement->CrewMoveBits;
		CrewWoozyQ = Movement->CrewMoveWoozyQ;
		CrewLimpSeconds = Movement->CrewLimpMoveSeconds;
	}
	if (const UToTheMoonCharacterMovementComponent* SerialMovement = C ? Cast<UToTheMoonCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		CrewRestartSerial = SerialMovement->CrewClientRestartSerial;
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
		Movement->bRollMoveActive = bRollActive;
		Movement->RollMoveQ = RollQ;
		Movement->ApplyRollMoveGravity();
		// F5d: a replay of the move that took a shove takes it again
		Movement->ShoveMoveId = ShoveId;
		Movement->ShoveMoveVelocity = ShoveVelocity;
		Movement->ShoveSlideRemaining = ShoveSlideLeft;
		if (ShoveId != 0)
		{
			Movement->Launch(ShoveVelocity);
		}
		// F6a EVA: the move's inputs and the EVA state it started from
		Movement->EvaMoveFlags = EvaFlags;
		Movement->EvaMoveFeltX = EvaFeltX;
		Movement->EvaMoveFeltY = EvaFeltY;
		Movement->EvaMoveLimitCm = EvaLimitCm;
		Movement->EvaMoveView = UToTheMoonCharacterMovementComponent::QuantizeEvaView(SavedControlRotation);
		Movement->EvaRailIndex = EvaRailIndex;
		Movement->EvaPuffTokens = EvaPuffTokens;
		Movement->EvaRegrabLeft = EvaRegrabLeft;
		// F6e: the jet inputs, the kick, and the jets' state the move started from
		Movement->EvaJetMoveFlags = EvaJetFlags;
		Movement->EvaMoveKickId = EvaKickId;
		Movement->EvaMoveKickVelocity = EvaKickVelocity;
		if (C->bClientUpdating && Movement->bEvaJetStateFromServer)
		{
			// A replay after a correction that brought the server's jets: carry on from them, and this move starts from
			// them from now on (a later replay of it must not put the owner's old prediction back)
			EvaJetTank = Movement->EvaJetTank;
			EvaJetSpool = Movement->EvaJetSpool;
			EvaHoldAnchor = Movement->EvaHoldAnchor;
			bEvaHoldAnchored = Movement->bEvaHoldAnchored;
			EvaJetPressSeconds = Movement->EvaJetPressSeconds;
			EvaHoldOverpoweredSeconds = Movement->EvaHoldOverpoweredSeconds;
			bEvaHoldGaveUp = Movement->bEvaHoldGaveUp;
		}
		else
		{
			Movement->EvaJetTank = EvaJetTank;
			Movement->EvaJetSpool = EvaJetSpool;
			Movement->EvaHoldAnchor = EvaHoldAnchor;
			Movement->bEvaHoldAnchored = bEvaHoldAnchored;
			Movement->EvaJetPressSeconds = EvaJetPressSeconds;
			Movement->EvaHoldOverpoweredSeconds = EvaHoldOverpoweredSeconds;
			Movement->bEvaHoldGaveUp = bEvaHoldGaveUp;
		}
		// Stage 11: the pull and anchor the move was made with
		Movement->PeopleMoveFlags = PeopleFlags;
		// V2: limp and woozy as the move was made
		Movement->CrewMoveBits = CrewBits;
		Movement->CrewMoveWoozyQ = CrewWoozyQ;
		Movement->CrewLimpMoveSeconds = CrewLimpSeconds;
	}
}

void FSavedMove_ToTheMoon::PostUpdate(ACharacter* C, EPostUpdateMode PostUpdateMode)
{
	Super::PostUpdate(C, PostUpdateMode);
	// F6a B2: tell the server this move puffed (it never puffs a move the owner refused)
	const UToTheMoonCharacterMovementComponent* Movement = C ? Cast<UToTheMoonCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr;
	if (PostUpdateMode == PostUpdate_Record && Movement && Movement->bEvaMovePuffed)
	{
		EvaFlags |= TTMEvaMoveFlag::Puff;
	}
}

bool FSavedMove_ToTheMoon::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_ToTheMoon* Other = static_cast<const FSavedMove_ToTheMoon*>(NewMove.Get());
	if (CarrySpeedQ != Other->CarrySpeedQ || bCarryNoJump != Other->bCarryNoJump || CarryRequestId != Other->CarryRequestId
		|| PassengerMode != Other->PassengerMode || bRollActive != Other->bRollActive || RollQ != Other->RollQ
		|| ShoveId != 0 || Other->ShoveId != 0 || ShoveSlideLeft > 0.f || Other->ShoveSlideLeft > 0.f
		// F6a: never outside (the EVA start state of the older move would be lost), nor across an EVA input change
		|| bEvaStart || Other->bEvaStart || EvaFlags != Other->EvaFlags || EvaFeltX != Other->EvaFeltX || EvaFeltY != Other->EvaFeltY
		|| EvaLimitCm != Other->EvaLimitCm || EvaJetFlags != Other->EvaJetFlags || EvaKickId != 0 || Other->EvaKickId != 0
		// Stage 11: never across a pull or anchor change
		|| PeopleFlags != Other->PeopleFlags
		// V2: nor a limp or woozy change
		|| CrewBits != Other->CrewBits || CrewWoozyQ != Other->CrewWoozyQ
		// nor across the owner's restart (a new possession)
		|| CrewRestartSerial != Other->CrewRestartSerial)
	{
		return false;
	}
	// V2: nor inside the blackout stop window (the older move's limp clock would be counted twice)
	if ((CrewBits & TTMCrewMoveBit::Limp) != 0)
	{
		const UToTheMoonCharacterMovementComponent* Movement = InCharacter ? Cast<UToTheMoonCharacterMovementComponent>(InCharacter->GetCharacterMovement()) : nullptr;
		if (!Movement || CrewLimpSeconds <= Movement->LimpStopSeconds)
		{
			return false;
		}
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

bool FSavedMove_ToTheMoon::IsImportantMove(const FSavedMovePtr& LastAckedMove) const
{
	// F5d: the move that took a server shove is resent until acked (the server applies the shove on it)
	if (ShoveId != 0 || EvaKickId != 0)
	{
		return true;
	}
	// Resend the first move after a carry change until acked, so the server sees the change even with packet loss
	if (const FSavedMove_ToTheMoon* Acked = static_cast<const FSavedMove_ToTheMoon*>(LastAckedMove.Get()))
	{
		if (CarrySpeedQ != Acked->CarrySpeedQ || bCarryNoJump != Acked->bCarryNoJump || PassengerMode != Acked->PassengerMode
			|| bRollActive != Acked->bRollActive || EvaFlags != Acked->EvaFlags || EvaJetFlags != Acked->EvaJetFlags
			|| PeopleFlags != Acked->PeopleFlags || CrewBits != Acked->CrewBits || CrewWoozyQ != Acked->CrewWoozyQ
			|| CrewRestartSerial != Acked->CrewRestartSerial)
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
	bRollActive = Move.bRollActive;
	RollQ = Move.RollQ;
	ShoveId = Move.ShoveId;
	EvaFlags = Move.EvaFlags;
	EvaFeltX = Move.EvaFeltX;
	EvaFeltY = Move.EvaFeltY;
	EvaLimitCm = Move.EvaLimitCm;
	EvaRailIndex = Move.bEvaStart ? Move.EvaRailIndex : 255;
	EvaJetFlags = Move.EvaJetFlags;
	EvaKickId = Move.EvaKickId;
	PeopleFlags = Move.PeopleFlags;
	CrewBits = Move.CrewBits;
	CrewWoozyQ = Move.CrewWoozyQ;
	CrewRestartSerial = Move.CrewRestartSerial;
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
	uint8 RollBit = bRollActive ? 1 : 0;
	Ar.SerializeBits(&RollBit, 1);
	bRollActive = (RollBit & 1) != 0;
	if (bRollActive)
	{
		Ar << RollQ;
	}
	else
	{
		RollQ = 0;
	}
	uint8 ShoveBit = ShoveId != 0 ? 1 : 0;
	Ar.SerializeBits(&ShoveBit, 1);
	if ((ShoveBit & 1) != 0)
	{
		Ar << ShoveId;
	}
	else
	{
		ShoveId = 0;
	}

	// F6a EVA: one bit when there is nothing (inside, no suit, no tether), else the flags and what they need
	FEvaMovementSim::SerializeMoveData(Ar, EvaFlags, EvaFeltX, EvaFeltY, EvaLimitCm, EvaRailIndex, EvaJetFlags, EvaKickId);

	// Stage 11 people pull: 3 bits
	uint8 PeopleBits = PeopleFlags & TTMPeopleMoveFlag::All;
	Ar.SerializeBits(&PeopleBits, TTMPeopleMoveFlag::NumBits);
	PeopleFlags = PeopleBits & TTMPeopleMoveFlag::All;

	// V2 crew body: 1 bit when normal; else the 2 bits and, woozy, 8 bits of factor
	TTMCrewBody::SerializeMoveBits(Ar, CrewBits, CrewWoozyQ);

	// The owner's restart count: 4 bits
	uint8 SerialBits = CrewRestartSerial & ToTheMoonMovementLocal::TTMCrewRestartSerialMask;
	Ar.SerializeBits(&SerialBits, 4);
	CrewRestartSerial = SerialBits & ToTheMoonMovementLocal::TTMCrewRestartSerialMask;

	return bSuperOk && !Ar.IsError();
}

FToTheMoonCharacterNetworkMoveDataContainer::FToTheMoonCharacterNetworkMoveDataContainer()
{
	NewMoveData = &CarryMoveData[0];
	PendingMoveData = &CarryMoveData[1];
	OldMoveData = &CarryMoveData[2];
}

// ---------------------------------------------------------------------------------------------------------------
// F7 docking station input (Docs/ShipFlightDamage_Plan.md, "F7 build split and interface")

void UToTheMoonCharacterMovementComponent::SendShipDockInput(const FShipDockInput& Input)
{
	APawn* Pawn = CharacterOwner;
	if (!Pawn || !Pawn->IsLocallyControlled())
	{
		return;
	}

	FShipDockInput Clean = Input;
	Clean.Sanitize();

	if (Pawn->HasAuthority())
	{
		// Listen-server host: no RPC
		if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			Nav->ReceiveDockInput(Pawn, Clean);
		}
		return;
	}

	// About 30 packets a second (the pilot yoke's pattern); a big jump of the stick or a lever click goes out at once
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	const float Jump = FMath::Max3(FMath::Abs(Clean.StickRight - LastShipDockInputSent.StickRight),
		FMath::Abs(Clean.StickUp - LastShipDockInputSent.StickUp), FMath::Abs(Clean.LeverMs - LastShipDockInputSent.LeverMs));
	if (LastShipDockInputSendTime >= 0.0 && Now - LastShipDockInputSendTime < 1.0 / 30.0 && Jump < 0.2f)
	{
		return;
	}

	LastShipDockInputSendTime = Now;
	LastShipDockInputSent = Clean;
	ServerShipDockInput(Clean);

	// F7: the operator's own docking view runs ahead on what was sent (UShipNavComponent's local prediction)
	if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		Nav->RecordLocalDockInput(Clean);
	}
}

void UToTheMoonCharacterMovementComponent::ServerShipDockInput_Implementation(FShipDockInput Input)
{
	if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		Input.Sanitize();
		Nav->ReceiveDockInput(CharacterOwner, Input);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Stage 11 people pull (Physics/PeoplePullComponent.h): the predicted pull, the grab handle anchor, the life ring hold,
// the ejected passenger's drift

void UToTheMoonCharacterMovementComponent::ServerSetAnchorHandle(AActor* Handle)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || AnchorHandle == Handle)
	{
		return;
	}
	if (AnchorHandle && !Handle)
	{
		ServerAnchorEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	}
	AnchorHandle = Handle;
	CharacterOwner->ForceNetUpdate();
}

void UToTheMoonCharacterMovementComponent::ServerSetLifeRingHold(AActor* Ring)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || LifeRingHold == Ring)
	{
		return;
	}
	if (LifeRingHold && !Ring)
	{
		// The owner's moves made on the ring are still trusted for a moment (the F6c tow's release window)
		EvaTowEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	}
	LifeRingHold = Ring;
	CharacterOwner->ForceNetUpdate();
}

void UToTheMoonCharacterMovementComponent::SetNpcOutsideDrift(bool bOn, const FVector& InVelocity, float SpinDegS)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || TTMCrewBody::IsCrewPawn(CharacterOwner))
	{
		return;
	}
	bNpcOutsideDrift = bOn;
	NpcDriftVelocity = bOn ? InVelocity : FVector::ZeroVector;
	NpcDriftSpinDegS = bOn ? SpinDegS : 0.f;
}

void UToTheMoonCharacterMovementComponent::PhysicsRotation(float DeltaTime)
{
	if (bNpcOutsideDrift)
	{
		if (UpdatedComponent && !FMath::IsNearlyZero(NpcDriftSpinDegS))
		{
			FRotator Rotation = UpdatedComponent->GetComponentRotation();
			Rotation.Yaw = FRotator::NormalizeAxis(Rotation.Yaw + NpcDriftSpinDegS * DeltaTime);
			MoveUpdatedComponent(FVector::ZeroVector, Rotation, false);
		}
		return;
	}
	Super::PhysicsRotation(DeltaTime);
}

void UToTheMoonCharacterMovementComponent::PullLocalPeopleState()
{
	PeopleMoveFlags = 0;
	if (IsAnchoredToHandle())
	{
		PeopleMoveFlags |= TTMPeopleMoveFlag::Anchored;
	}
	// Pulled: the burst runs on the server clock and nothing anchors us (handle, seat, clipped on); outside, the float
	// move has its own rules
	const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
	if (Pull && !IsOutside() && !UPeoplePullComponent::IsAnchored(CharacterOwner))
	{
		if (Pull->IsPullActive())
		{
			PeopleMoveFlags |= TTMPeopleMoveFlag::Pull;
		}
		else if (UpdatedComponent && Pull->IsSettlingNow(UpdatedComponent->GetComponentLocation()))
		{
			// The settle: the burst's leftover speed dies here, by the same clock that ended the pull
			PeopleMoveFlags |= TTMPeopleMoveFlag::Settle;
		}
	}
}

float UToTheMoonCharacterMovementComponent::GetServerRoundTripSeconds() const
{
	const APlayerState* State = CharacterOwner ? CharacterOwner->GetPlayerState() : nullptr;
	return State ? FMath::Clamp(State->GetPingInMilliseconds() * 0.001f, 0.f, 0.5f) : 0.f;
}

void UToTheMoonCharacterMovementComponent::ServerResolveClientPeople(uint8 ClientFlags, float DeltaTime)
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
	const double Grace = static_cast<double>((Pull ? Pull->GetTuning().GraceSeconds : 0.3f) + GetServerRoundTripSeconds());
	const uint8 Asked = ClientFlags & TTMPeopleMoveFlag::All;
	uint8 Used = Asked;

	// Anchored only while the server has us on a handle (or just let go: moves made before the owner heard)
	const bool bServerAnchorRecent = IsAnchoredToHandle() || Now - ServerAnchorEndTime <= Grace;
	if ((Used & TTMPeopleMoveFlag::Anchored) != 0 && !bServerAnchorRecent)
	{
		Used &= ~TTMPeopleMoveFlag::Anchored;
	}

	// Pulled only around the burst; and never left out of it well inside the burst unless something anchors us. The
	// owner's flags are the owner's clock (its estimate of the server's): this moves' processing time here trails it by
	// the upstream lag and the estimate's own error, so the window is wide (ClockSlackSeconds) and what bounds an owner is
	// the length it claims (BurstSeconds of Pull moves per burst, plus a tolerance). Round 3: refusing a lagged owner's
	// last Pull moves on this clock corrected it up to 185 cm after the burst.
	if (Pull)
	{
		const FPeoplePullState& State = Pull->GetState();
		const FPeoplePullTuning& Tuning = Pull->GetTuning();
		const double ServerNow = Pull->GetServerTimeNow();
		const double Wide = Grace + static_cast<double>(Tuning.ClockSlackSeconds);
		if (ServerPullClaimSerial != State.Serial)
		{
			ServerPullClaimSerial = State.Serial;
			ServerPullClaimedSeconds = 0.f;
		}
		const bool bNearBurst = State.bActive && ServerNow >= State.ServerStartTime - Wide && ServerNow < State.GetEndTime() + Wide;
		const bool bOverClaim = ServerPullClaimedSeconds + DeltaTime > State.BurstSeconds + Tuning.PullClaimToleranceSeconds;
		if ((Used & TTMPeopleMoveFlag::Pull) != 0 && (!bNearBurst || bOverClaim))
		{
			Used &= ~TTMPeopleMoveFlag::Pull;
		}
		// Settle: around the burst's end and its settle only, never with Pull (never forced: it only brakes)
		const bool bNearSettle = State.bActive && ServerNow >= State.GetEndTime() - Wide
			&& ServerNow < State.GetEndTime() + Tuning.PullSettleSeconds + Wide;
		if ((Used & TTMPeopleMoveFlag::Settle) != 0 && (!bNearSettle || (Used & TTMPeopleMoveFlag::Pull) != 0))
		{
			Used &= ~TTMPeopleMoveFlag::Settle;
		}
		// Forced only well inside the burst (an owner that never heard of it)
		const double Deep = Grace + 0.5 * static_cast<double>(Tuning.ClockSlackSeconds);
		const bool bDeepInBurst = State.IsBurstRunningAt(ServerNow - Deep) && State.IsBurstRunningAt(ServerNow + Deep);
		const bool bExempt = (Used & TTMPeopleMoveFlag::Anchored) != 0 || bServerAnchorRecent || IsOutside()
			|| (EvaMoveFlags & TTMEvaMoveFlag::Clipped) != 0 || MovementMode == MOVE_None || UPeoplePullComponent::IsAnchored(CharacterOwner);
		if ((Used & TTMPeopleMoveFlag::Pull) == 0 && bDeepInBurst && !bExempt && !bOverClaim)
		{
			Used |= TTMPeopleMoveFlag::Pull;
			Used &= ~TTMPeopleMoveFlag::Settle;
		}
		if ((Used & TTMPeopleMoveFlag::Pull) != 0)
		{
			ServerPullClaimedSeconds += DeltaTime;
		}
	}
	else
	{
		Used &= ~(TTMPeopleMoveFlag::Pull | TTMPeopleMoveFlag::Settle);
	}

	if (Used != Asked && Now - LastPeopleClampLogTime > 1.0)
	{
		LastPeopleClampLogTime = Now;
		UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s move asked people flags %d, server used %d (anchor %s, burst %s)."), *GetNameSafe(CharacterOwner),
			Asked, Used, IsAnchoredToHandle() ? TEXT("held") : TEXT("none"), (Pull && Pull->IsPullActive()) ? TEXT("running") : TEXT("off"));
	}
	PeopleMoveFlags = Used;
}

bool UToTheMoonCharacterMovementComponent::ApplyPeopleSettleVelocity(float DeltaTime)
{
	if ((MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking && MovementMode != MOVE_Falling) || !UpdatedComponent
		|| FMath::Abs(GetGravityDirection().Z) < 0.99f)
	{
		return false;
	}
	const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
	if (!Pull)
	{
		return false;
	}
	// Tumbling to a stop: no walking, the flat speed brakes hard (the fall's own speed is gravity's)
	Acceleration = FVector::ZeroVector;
	const FVector Flat(Velocity.X, Velocity.Y, 0.f);
	const float Speed = static_cast<float>(Flat.Size());
	const float NewSpeed = FMath::Max(Speed - Pull->GetTuning().PullSettleDecelCmS2 * DeltaTime, 0.f);
	const FVector NewFlat = Speed > KINDA_SMALL_NUMBER ? Flat * (NewSpeed / Speed) : FVector::ZeroVector;
	Velocity.X = NewFlat.X;
	Velocity.Y = NewFlat.Y;
	return true;
}

bool UToTheMoonCharacterMovementComponent::ApplyPeoplePullVelocity(float DeltaTime)
{
	if ((MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking && MovementMode != MOVE_Falling) || !UpdatedComponent
		|| FMath::Abs(GetGravityDirection().Z) < 0.99f)
	{
		return false;
	}
	const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
	FVector Direction;
	if (!Pull || !Pull->GetPullDirection(UpdatedComponent->GetComponentLocation(), Direction))
	{
		return false;
	}
	const FPeoplePullTuning& Tuning = Pull->GetTuning();

	// Split the flat velocity into along the path and sideways
	const FVector Flat(Velocity.X, Velocity.Y, 0.f);
	float Along = static_cast<float>(FVector::DotProduct(Flat, Direction));
	FVector Side = Flat - Direction * Along;

	// Their own walking (0..1 of full input, the move's acceleration): a little along or against the flow, a little across
	FVector Own(Acceleration.X, Acceleration.Y, 0.f);
	Own = (Own / FMath::Max(GetMaxAcceleration(), 1.f)).GetClampedToMaxSize(1.f);
	const float OwnAlong = static_cast<float>(FVector::DotProduct(Own, Direction));
	const FVector OwnSide = (Own - Direction * OwnAlong) * Tuning.OwnMaxSpeedCmS;

	// Along: the rough start up to the cap (a corner's extra speed bleeds off at the same rate). The cap fades with
	// distance from the rear door, so the aft end empties and the front of the cabin only stumbles (deterministic from
	// the position: the owner's prediction and the server agree)
	float InsideCm = 0.f;
	if (Pull->GetRearDoorDepth(UpdatedComponent->GetComponentLocation(), InsideCm))
	{
		InsideCm = -InsideCm;
	}
	const float Cap = Tuning.GetPullCapAtDistance(InsideCm) + OwnAlong * Tuning.OwnMaxSpeedCmS;
	const float Step = Tuning.PullAccelCmS2 * DeltaTime;
	Along = Along < Cap ? FMath::Min(Along + Step, Cap) : FMath::Max(Along - Step, Cap);

	// Sideways: only their own wish survives (the flow funnels them)
	Side += (OwnSide - Side).GetClampedToMaxSize(Tuning.SideBrakeCmS2 * DeltaTime);

	FVector NewFlat = Direction * Along + Side;

	// The door funnel: the last few metres steer onto the opening's centre line, and anyone not centred yet near the plane
	// is slowed, so nobody pins on a jamb (position and velocity only: the owner's prediction and the server agree)
	FVector DoorCentre, DoorOut;
	if (InsideCm > 0.f && InsideCm < Tuning.DoorFunnelDepthCm && Pull->GetRearDoorFrame(DoorCentre, DoorOut))
	{
		const FVector OutFlat = FVector(DoorOut.X, DoorOut.Y, 0.f).GetSafeNormal();
		FVector FromDoor = UpdatedComponent->GetComponentLocation() - DoorCentre;
		FromDoor.Z = 0.f;
		const FVector Offset = FromDoor - OutFlat * FVector::DotProduct(FromDoor, OutFlat);
		const float OffsetCm = static_cast<float>(Offset.Size());
		if (!OutFlat.IsNearlyZero() && OffsetCm > 0.5f)
		{
			const FVector OffsetDir = Offset / OffsetCm;
			float VOut = static_cast<float>(FVector::DotProduct(NewFlat, OutFlat));
			float VOff = static_cast<float>(FVector::DotProduct(NewFlat, OffsetDir));
			const float WantOff = -FMath::Min(OffsetCm * Tuning.DoorFunnelSteerPerSecond, Tuning.DoorFunnelMaxLateralCmS);
			VOff += FMath::Clamp(WantOff - VOff, -Tuning.DoorFunnelLateralAccelCmS2 * DeltaTime, Tuning.DoorFunnelLateralAccelCmS2 * DeltaTime);
			const float Radius = CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.f;
			const float PassCm = FMath::Max(Tuning.DoorOpeningHalfWidthCm - Radius - Tuning.DoorFunnelMarginCm, 5.f);
			if (OffsetCm > PassCm)
			{
				VOut = FMath::Min(VOut, Tuning.DoorFunnelSlowSpeedCmS + InsideCm * Tuning.DoorFunnelBrakePerSecond);
			}
			NewFlat = OutFlat * VOut + OffsetDir * VOff;
		}
	}

	Velocity.X = NewFlat.X;
	Velocity.Y = NewFlat.Y;
	return true;
}
