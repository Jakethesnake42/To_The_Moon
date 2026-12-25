// Copyright Epic Games, Inc. All Rights Reserved.

// F6e Gibby Jets, physics-netcode (Docs/EVA_Plan.md "F6e: Suit thrusters, the Gibby Jets", stage F6e-1): thrust with its
// spool, the station hold, the sputter, the tank, the tool-recoil kick and the cut-out, all inside the predicted EVA_Float
// move (FEvaMovementSim::PhysFloat), plus the UToTheMoonCharacterMovementComponent jet members.
//
// Prediction: everything the jets do is a function of the move's values: the input acceleration (W/S/A/D, as on a rail),
// the view, the jet flags (Up, Down, Hold: TTMEvaJetFlag in the move), the move flags (suited, clipped, arrival, reel) and
// the jets' state at the start of the move (tank, spool, anchor, press clock: saved per move, restored on replays). The
// owner and the server run the same numbers on the same moves. The server's tank wins: a refill or reset goes to the owner
// as a serial plus level (FTTMEvaJetTankNet), and a client thrusting on a tank the server has empty is corrected by the
// usual position check. The shudder and the VFX never touch the body.

#include "EVA/EvaMovement.h"
#include "Physics/CargoPhysicsLog.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaWorldSubsystem.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"

namespace TTMEvaJetsLocal
{
	/** A spool or hold push under this (cm/s^2) counts as nothing (the hold waits for the spool to die; the mask). */
	constexpr float TTMEvaJetsIdleCmS2 = 1.0f;

	/** An input axis under this counts as released. */
	constexpr float TTMEvaJetsInputDeadZone = 0.05f;

	/** A proxy's tank under the first 5 % step with gas left: shown as "<5%", read as this (percent). */
	constexpr float TTMEvaJetsProxySliverPercent = 1.0f;

	/** Anchored and moving faster than HoldSpringMaxSpeedCmS x this (a shove, an asteroid shake-off, a tether yank): the
	 *  anchor is knocked loose, so the hold brakes (and bills) as a stop, not as holding still. A tool kick (20) stays. */
	constexpr float TTMEvaJetsAnchorBreakShare = 2.0f;

	/** The jet state from a move's values (owner and server). */
	ETTMEvaJetState TTMEvaJetsStateFor(uint8 Flags, bool bFloating, float Tank, bool bInfinite)
	{
		const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
		if ((Flags & TTMEvaMoveFlag::Suited) == 0)
		{
			return ETTMEvaJetState::None;
		}
		if (!bFloating || (Flags & TTMEvaMoveFlag::Arrival) != 0)
		{
			return ETTMEvaJetState::Standby;
		}
		if ((Flags & TTMEvaMoveFlag::Clipped) == 0)
		{
			return ETTMEvaJetState::TetheredOnly;
		}
		if (bInfinite)
		{
			return ETTMEvaJetState::Live;
		}
		if (Tank <= 0.0f)
		{
			return ETTMEvaJetState::Empty;
		}
		if (Tank < T.JetSputterPercent)
		{
			return ETTMEvaJetState::Sputter;
		}
		return Tank < T.JetLowPercent ? ETTMEvaJetState::Low : ETTMEvaJetState::Live;
	}

	bool TTMEvaJetsIsLiveState(ETTMEvaJetState State)
	{
		return State == ETTMEvaJetState::Live || State == ETTMEvaJetState::Low || State == ETTMEvaJetState::Sputter;
	}

	/** The firing mask of a world push, in the body's yaw frame. */
	uint8 TTMEvaJetsMaskFor(const FVector& PushWorld, float Yaw, float Threshold)
	{
		if (PushWorld.SizeSquared() < FMath::Square(Threshold))
		{
			return 0;
		}
		const FVector Local = FRotator(0.0f, Yaw, 0.0f).UnrotateVector(PushWorld);
		uint8 Mask = 0;
		Mask |= Local.X > Threshold ? TTMEvaJetNozzle::PushForward : (Local.X < -Threshold ? TTMEvaJetNozzle::PushBack : 0);
		Mask |= Local.Y > Threshold ? TTMEvaJetNozzle::PushRight : (Local.Y < -Threshold ? TTMEvaJetNozzle::PushLeft : 0);
		Mask |= Local.Z > Threshold ? TTMEvaJetNozzle::PushUp : (Local.Z < -Threshold ? TTMEvaJetNozzle::PushDown : 0);
		return Mask;
	}

	/** Bit 6 of the replicated mask: the station hold is on. */
	constexpr uint8 TTMEvaJetsHoldBit = 1 << 6;
}

// ---------------------------------------------------------------------------------------------------------------------
// FEvaMovementSim: the jets in the float move

bool FEvaMovementSim::AreJetsLiveForMove(const UToTheMoonCharacterMovementComponent& Move)
{
	if (GetMode(Move) != ETTMEvaMoveMode::Float || Move.IsEvaTowed() || Move.GetLifeRingHold() != nullptr)
	{
		return false;
	}
	return TTMEvaJetsLocal::TTMEvaJetsIsLiveState(TTMEvaJetsLocal::TTMEvaJetsStateFor(Move.EvaMoveFlags, true, Move.EvaJetTank,
		Move.IsEvaJetsInfinite()));
}

void FEvaMovementSim::ApplyMoveKick(UToTheMoonCharacterMovementComponent& Move)
{
	if (Move.EvaMoveKickId == 0 || Move.EvaMoveKickVelocity.IsNearlyZero())
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	Move.Velocity = (Move.Velocity + Move.EvaMoveKickVelocity).GetClampedToMaxSize(T.FloatMaxSpeedCmS);
	LogTransition(Move, TEXT("tool recoil"), *FString::Printf(TEXT("kick %d, %.0f cm/s"), Move.EvaMoveKickId, Move.EvaMoveKickVelocity.Size()));
	// One shot: a server re-run of this move (ForcePositionUpdate, no new move data) must not add it again. The saved move
	// and the move data already hold it (SetMoveFor runs before PerformMovement), and a replay's PrepMoveFor sets it back.
	Move.EvaMoveKickId = 0;
	Move.EvaMoveKickVelocity = FVector::ZeroVector;
}

void FEvaMovementSim::ApplyJets(UToTheMoonCharacterMovementComponent& Move, FVector& InOutVelocity, float DeltaSeconds, bool bReeling)
{
	using namespace TTMEvaJetsLocal;
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	Move.EvaJetPushNow = FVector::ZeroVector;
	Move.EvaJetFiringMaskNow = 0;
	if (!AreJetsLiveForMove(Move) || DeltaSeconds <= 0.0f)
	{
		// Cut out, empty, or not ours: the jets die at once (no spool-down) and the hold lets go
		Move.EvaJetSpool = FVector::ZeroVector;
		Move.bEvaHoldAnchored = false;
		Move.EvaJetPressSeconds = 0.0f;
		Move.EvaHoldOverpoweredSeconds = 0.0f;
		Move.bEvaHoldGaveUp = false;
		return;
	}
	const bool bInfinite = Move.IsEvaJetsInfinite();
	const FVector Centre = Move.UpdatedComponent->GetComponentLocation();

	// The input: W/S/A/D from the move's input acceleration in the view's yaw frame (as on a rail), Shift/Ctrl from the
	// move's jet flags. Normalised so a diagonal is no faster. Self-reel owns the drift: no thrust while reeling.
	const float MaxAccel = FMath::Max(Move.GetMaxAcceleration(), 1.0f);
	const FRotator YawOnly(0.0f, Move.EvaMoveView.Yaw, 0.0f);
	const FVector Forward2D = YawOnly.Vector();
	const FVector Right2D = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	FVector Input(
		FMath::Clamp(static_cast<float>(FVector::DotProduct(Move.Acceleration, Forward2D)) / MaxAccel, -1.0f, 1.0f),
		FMath::Clamp(static_cast<float>(FVector::DotProduct(Move.Acceleration, Right2D)) / MaxAccel, -1.0f, 1.0f),
		((Move.EvaJetMoveFlags & TTMEvaJetFlag::Up) != 0 ? 1.0f : 0.0f) - ((Move.EvaJetMoveFlags & TTMEvaJetFlag::Down) != 0 ? 1.0f : 0.0f));
	if (bReeling)
	{
		// The reel owns the drift: the jets stop at once (no spool-down glide)
		Input = FVector::ZeroVector;
		Move.EvaJetSpool = FVector::ZeroVector;
	}
	if (Input.SizeSquared() > 1.0f)
	{
		Input.Normalize();
	}
	const bool bInput = Input.GetAbsMax() > TTMEvaJetsInputDeadZone;
	Move.EvaJetPressSeconds = bInput ? Move.EvaJetPressSeconds + DeltaSeconds : 0.0f;

	// Thrust: W/S along the view (pitch included), A/D along the view's level right, Shift/Ctrl along the ship's up (the
	// ship stays upright in the world; the flight is felt, not moved). Towing x0.6, carrying something heavy x0.8.
	float Scale = 1.0f;
	if (Move.IsEvaTowing())
	{
		Scale = T.JetTowThrustScale;
	}
	else if (Move.GetCarrySpeedMultiplier() < 0.999f)
	{
		Scale = T.JetCarryThrustScale;
	}
	// V2: woozy thrust at the move's factor (x0.5)
	Scale *= Move.GetCrewMoveWoozy();
	FVector Target = (Move.EvaMoveView.Vector() * Input.X + Right2D * Input.Y + FVector::UpVector * Input.Z) * (T.JetThrustCmS2 * Scale);

	// The sputter (under JetSputterPercent): on / off pulses counted from the press, so both machines agree. An off pulse is
	// a cough: the thrust stops at once (no spool-down), then spools up again on the next on pulse.
	bool bCough = false;
	if (!bInfinite && Move.EvaJetTank < T.JetSputterPercent && bInput)
	{
		const float Period = T.JetSputterOnSeconds + T.JetSputterOffSeconds;
		bCough = Period > 0.0f && FMath::Fmod(Move.EvaJetPressSeconds, Period) >= T.JetSputterOnSeconds;
		if (bCough)
		{
			Target = FVector::ZeroVector;
			Move.EvaJetSpool = FVector::ZeroVector;
		}
	}

	// The spool: up to full in JetSpoolUpSeconds, down to nothing in JetSpoolDownSeconds (the glide past the mark).
	// Reducing the push (letting go, or reversing) goes at the spool-down rate, growing it at the spool-up rate.
	const FVector Delta = Target - Move.EvaJetSpool;
	const bool bWinding = FVector::DotProduct(Delta, Move.EvaJetSpool) < 0.0f;
	const float SpoolSeconds = bWinding ? T.JetSpoolDownSeconds : T.JetSpoolUpSeconds;
	if (SpoolSeconds <= KINDA_SMALL_NUMBER)
	{
		Move.EvaJetSpool = Target;
	}
	else
	{
		Move.EvaJetSpool += Delta.GetClampedToMaxSize(T.JetThrustCmS2 / SpoolSeconds * DeltaSeconds);
	}
	if (Move.EvaJetSpool.SizeSquared() < FMath::Square(TTMEvaJetsIdleCmS2) && Target.IsZero())
	{
		Move.EvaJetSpool = FVector::ZeroVector;
	}

	// The station hold: once the thrust has died away it brakes you (relative to the hull, so the felt push already in
	// InOutVelocity is what it fights) at up to HoldBrakeCmS2; under HoldSettleSpeedCmS it pins you to that spot with a soft
	// spring. Pushed further than HoldReanchorCm from the anchor (a hard turn wins), the anchor slides along with you.
	FVector HoldPush = FVector::ZeroVector;
	const bool bHold = (Move.EvaJetMoveFlags & TTMEvaJetFlag::Hold) != 0 && !bReeling;
	// The felt push the hold is up against (the move's, the same on both machines)
	const FVector FeltVec = FVector(Move.EvaMoveFeltX, Move.EvaMoveFeltY, 0.0f) * (UEvaWorldSubsystem::FeltStepCmS2 * T.FloatFeltScale);
	const float FeltCmS2 = static_cast<float>(FeltVec.Size());
	// The hold's useful braking this move (cm/s^2): the slowing it delivers, net of the felt push it cancels (billing)
	float HoldUsefulCmS2 = 0.0f;
	if (!bHold)
	{
		Move.EvaHoldOverpoweredSeconds = 0.0f;
		Move.bEvaHoldGaveUp = false;
	}
	else
	{
		// Overpowered for HoldGiveUpSeconds: give up gracefully (fight weakly, the anchor follows). Eased under the catch
		// share for HoldCatchSeconds: catch again. One clock (EvaHoldOverpoweredSeconds) times whichever is next, so a
		// single odd move (a bump, a felt dropout) neither gives up nor catches.
		if (!Move.bEvaHoldGaveUp)
		{
			Move.EvaHoldOverpoweredSeconds = FeltCmS2 > T.HoldBrakeCmS2 ? Move.EvaHoldOverpoweredSeconds + DeltaSeconds : 0.0f;
			if (Move.EvaHoldOverpoweredSeconds >= T.HoldGiveUpSeconds)
			{
				Move.bEvaHoldGaveUp = true;
				Move.EvaHoldOverpoweredSeconds = 0.0f;
				LogTransition(Move, TEXT("station hold overpowered"), *FString::Printf(TEXT("felt %.0f cm/s2: fighting at %.0f, the anchor follows"),
					FeltCmS2, T.HoldGiveUpBrakeCmS2));
			}
		}
		else
		{
			Move.EvaHoldOverpoweredSeconds = FeltCmS2 < T.HoldBrakeCmS2 * T.HoldCatchShare ? Move.EvaHoldOverpoweredSeconds + DeltaSeconds : 0.0f;
			if (Move.EvaHoldOverpoweredSeconds >= T.HoldCatchSeconds)
			{
				Move.bEvaHoldGaveUp = false;
				Move.EvaHoldOverpoweredSeconds = 0.0f;
				LogTransition(Move, TEXT("station hold catching"), *FString::Printf(TEXT("felt %.0f cm/s2, %.0f cm/s"), FeltCmS2, InOutVelocity.Size()));
			}
		}
	}
	if (!bHold || bInput || !Move.EvaJetSpool.IsZero())
	{
		Move.bEvaHoldAnchored = false;
	}
	else if (Move.bEvaHoldGaveUp)
	{
		Move.bEvaHoldAnchored = false;
		Move.EvaHoldAnchor = Centre;
		HoldPush = (-InOutVelocity / DeltaSeconds).GetClampedToMaxSize(T.HoldGiveUpBrakeCmS2);
	}
	else
	{
		if (Move.bEvaHoldAnchored && InOutVelocity.SizeSquared() > FMath::Square(T.HoldSpringMaxSpeedCmS * TTMEvaJetsAnchorBreakShare))
		{
			Move.bEvaHoldAnchored = false;
			LogTransition(Move, TEXT("station hold knocked loose"), *FString::Printf(TEXT("%.0f cm/s: braking"), InOutVelocity.Size()));
		}
		FVector Desired = FVector::ZeroVector;
		if (Move.bEvaHoldAnchored)
		{
			FVector ToAnchor = Move.EvaHoldAnchor - Centre;
			if (ToAnchor.Size() > T.HoldReanchorCm)
			{
				Move.EvaHoldAnchor = Centre + ToAnchor.GetSafeNormal() * T.HoldReanchorCm;
				ToAnchor = Move.EvaHoldAnchor - Centre;
			}
			Desired = (ToAnchor * T.HoldSpringPerSecond).GetClampedToMaxSize(T.HoldSpringMaxSpeedCmS);
		}
		HoldPush = ((Desired - InOutVelocity) / DeltaSeconds).GetClampedToMaxSize(T.HoldBrakeCmS2);
		if (!Move.bEvaHoldAnchored)
		{
			// Braking or catching: what slows you is the brake along your motion less the felt push that drives it
			const FVector Dir = InOutVelocity.GetSafeNormal();
			const float Along = static_cast<float>(FVector::DotProduct(HoldPush, -Dir));
			const float Driving = FMath::Max(0.0f, static_cast<float>(FVector::DotProduct(FeltVec, Dir)));
			HoldUsefulCmS2 = FMath::Clamp(Along - Driving, 0.0f, static_cast<float>(HoldPush.Size()));
		}
		if (!Move.bEvaHoldAnchored && (InOutVelocity + HoldPush * DeltaSeconds).Size() < T.HoldSettleSpeedCmS)
		{
			Move.bEvaHoldAnchored = true;
			Move.EvaHoldAnchor = Centre;
			LogTransition(Move, TEXT("station hold anchored"), *FString::Printf(TEXT("tank %.1f%%"), Move.EvaJetTank));
		}
	}

	const FVector Push = Move.EvaJetSpool + HoldPush;
	InOutVelocity += Push * DeltaSeconds;
	Move.EvaJetPushNow = Push;
	Move.EvaJetFiringMaskNow = TTMEvaJetsMaskFor(Push, Move.EvaMoveView.Yaw, T.JetThrustCmS2 * T.JetFiringMaskShare);

	// The tank (coordinator's calls, 24 Dec 2026). Thrust burns in step with the spool (full thrust = JetBurnPercentPerSecond).
	// The hold is billed by the work it does: braking or catching by its useful braking (net of the felt push it cancels),
	// given up by its small fighting push, and on the anchor at the idle rate plus the push share, at most
	// HoldAnchoredMaxPercentPerSecond. Thrust plus braking never bills above the full-thrust rate. Coasting is free.
	if (!bInfinite)
	{
		const float ThrustRef = FMath::Max(T.JetThrustCmS2, 1.0f);
		float HoldShare = 0.0f;
		float AnchoredBurn = 0.0f;
		if (Move.bEvaHoldAnchored)
		{
			AnchoredBurn = FMath::Min(static_cast<float>(HoldPush.Size()) / ThrustRef * T.JetBurnPercentPerSecond + T.HoldIdlePercentPerSecond,
				FMath::Max(T.HoldAnchoredMaxPercentPerSecond, T.HoldIdlePercentPerSecond));
		}
		else if (Move.bEvaHoldGaveUp)
		{
			HoldShare = static_cast<float>(HoldPush.Size()) / ThrustRef;
		}
		else
		{
			HoldShare = HoldUsefulCmS2 / ThrustRef;
		}
		const float PushShare = FMath::Min(static_cast<float>(Move.EvaJetSpool.Size()) / ThrustRef + HoldShare, 1.0f);
		const float Burn = PushShare * T.JetBurnPercentPerSecond + AnchoredBurn;
		const float Before = Move.EvaJetTank;
		Move.EvaJetTank = FMath::Max(0.0f, Move.EvaJetTank - Burn * DeltaSeconds);
		if (Before > 0.0f && Move.EvaJetTank <= 0.0f)
		{
			LogTransition(Move, TEXT("jets empty"), TEXT("click-click: the emergency puffs"));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The move response: the jets' state on corrections of a floating spacewalker

void FToTheMoonMoveResponseDataContainer::ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment)
{
	Super::ServerFillResponseData(CharacterMovement, PendingAdjustment);
	const UToTheMoonCharacterMovementComponent& Move = static_cast<const UToTheMoonCharacterMovementComponent&>(CharacterMovement);
	bServerCrouched = Move.GetServerCrouchAt(PendingAdjustment.TimeStamp);
	bHasEvaJets = IsCorrection() && Move.IsFloating();
	if (bHasEvaJets)
	{
		EvaJetTank = Move.EvaJetTank;
		EvaJetSpool = Move.EvaJetSpool;
		EvaHoldAnchor = Move.EvaHoldAnchor;
		bEvaHoldAnchored = Move.bEvaHoldAnchored;
		bEvaHoldGaveUp = Move.bEvaHoldGaveUp;
		EvaJetPressSeconds = Move.EvaJetPressSeconds;
		EvaHoldOverpoweredSeconds = Move.EvaHoldOverpoweredSeconds;
	}
}

bool FToTheMoonMoveResponseDataContainer::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap)
{
	const bool bSuperOk = Super::Serialize(CharacterMovement, Ar, PackageMap);
	if (IsGoodMove())
	{
		bHasEvaJets = false;
		return bSuperOk;
	}
	// V2: the server's crouch at the corrected move (Physics/CrewBody.cpp, ClientHandleMoveResponse)
	uint8 CrouchBit = bServerCrouched ? 1 : 0;
	Ar.SerializeBits(&CrouchBit, 1);
	bServerCrouched = (CrouchBit & 1) != 0;
	uint8 JetsBit = bHasEvaJets ? 1 : 0;
	Ar.SerializeBits(&JetsBit, 1);
	bHasEvaJets = (JetsBit & 1) != 0;
	if (bHasEvaJets)
	{
		// Full precision: the replay must start from exactly the server's numbers
		Ar << EvaJetTank;
		Ar << EvaJetSpool;
		Ar << EvaHoldAnchor;
		Ar << EvaJetPressSeconds;
		Ar << EvaHoldOverpoweredSeconds;
		uint8 Bits = (bEvaHoldAnchored ? 1 : 0) | (bEvaHoldGaveUp ? 2 : 0);
		Ar.SerializeBits(&Bits, 2);
		bEvaHoldAnchored = (Bits & 1) != 0;
		bEvaHoldGaveUp = (Bits & 2) != 0;
	}
	return bSuperOk && !Ar.IsError();
}

void UToTheMoonCharacterMovementComponent::ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& MoveResponse)
{
	const FToTheMoonMoveResponseDataContainer& Response = static_cast<const FToTheMoonMoveResponseDataContainer&>(MoveResponse);
	if (Response.IsCorrection())
	{
		++ClientCorrectionCount;
	}
	if (Response.IsCorrection() && Response.bHasEvaJets)
	{
		// Put the server's jets back before the engine replays the moves after the corrected one (PrepMoveFor carries on
		// from them instead of each saved move's own start values)
		const float AnchorGap = bEvaHoldAnchored == Response.bEvaHoldAnchored ? static_cast<float>(FVector::Dist(EvaHoldAnchor, Response.EvaHoldAnchor)) : -1.0f;
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: correction with the server's jets (tank %.2f -> %.2f, anchor %s, gap %.1f cm)."),
			*GetNameSafe(CharacterOwner), EvaJetTank, Response.EvaJetTank, Response.bEvaHoldAnchored ? TEXT("set") : TEXT("none"), AnchorGap);
		EvaJetTank = Response.EvaJetTank;
		EvaJetSpool = Response.EvaJetSpool;
		EvaHoldAnchor = Response.EvaHoldAnchor;
		bEvaHoldAnchored = Response.bEvaHoldAnchored;
		bEvaHoldGaveUp = Response.bEvaHoldGaveUp;
		EvaJetPressSeconds = Response.EvaJetPressSeconds;
		EvaHoldOverpoweredSeconds = Response.EvaHoldOverpoweredSeconds;
		bEvaJetStateFromServer = true;
	}
	if (Response.IsCorrection())
	{
		// V2: lie at the server's height before its location goes in (Physics/CrewBody.cpp)
		ClientMatchServerCrouch(Response.bServerCrouched);
	}
	const FVector Before = UpdatedComponent ? UpdatedComponent->GetComponentLocation() : FVector::ZeroVector;
	Super::ClientHandleMoveResponse(MoveResponse);
	if (Response.IsCorrection() && UpdatedComponent)
	{
		ClientCorrectionMaxCm = FMath::Max(ClientCorrectionMaxCm, static_cast<float>(FVector::Dist(Before, UpdatedComponent->GetComponentLocation())));
		const UWorld* World = GetWorld();
		if (World && World->GetTimeSeconds() - CrewControlChangedAt < 4.0)
		{
			// V3: corrections right after a re-possess, in detail
			UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: correction %.1f cm, %.2f s after the control change (stamp %.3f, now at %s, mode %d, vel %s)."),
				*GetNameSafe(CharacterOwner), FVector::Dist(Before, UpdatedComponent->GetComponentLocation()), World->GetTimeSeconds() - CrewControlChangedAt,
				Response.ClientAdjustment.TimeStamp, *UpdatedComponent->GetComponentLocation().ToCompactString(), static_cast<int32>(MovementMode), *Velocity.ToCompactString());
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// UToTheMoonCharacterMovementComponent: the F6e members

void UToTheMoonCharacterMovementComponent::SetEvaJetVerticalInput(float Up)
{
	EvaJetVerticalInput = FMath::Clamp(Up, -1.0f, 1.0f);
}

bool UToTheMoonCharacterMovementComponent::TryToggleEvaStationHold()
{
	if (!CharacterOwner || !CharacterOwner->IsLocallyControlled() || !AreEvaJetsLive())
	{
		return false;
	}
	bEvaHoldInput = !bEvaHoldInput;
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: station hold %s (tank %.0f%%)."), *GetNameSafe(CharacterOwner), bEvaHoldInput ? TEXT("ON") : TEXT("off"), EvaJetTank);
	return true;
}

void UToTheMoonCharacterMovementComponent::SetEvaStationHold(bool bOn)
{
	bEvaHoldInput = bOn && AreEvaJetsLive();
}

bool UToTheMoonCharacterMovementComponent::ServerSetEvaStationHold(bool bOn)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || (bOn && !AreEvaJetsLive()))
	{
		return false;
	}
	if (CharacterOwner->IsLocallyControlled())
	{
		SetEvaStationHold(bOn);
		return true;
	}
	EvaJetTankNet.HoldRequestSerial = static_cast<uint8>(EvaJetTankNet.HoldRequestSerial >= 255 ? 1 : EvaJetTankNet.HoldRequestSerial + 1);
	EvaJetTankNet.bHoldRequest = bOn;
	CharacterOwner->ForceNetUpdate();
	return true;
}

ETTMEvaJetState UToTheMoonCharacterMovementComponent::GetEvaJetState() const
{
	if (!CharacterOwner || !UEvaTetherComponent::Get(CharacterOwner))
	{
		return ETTMEvaJetState::None;
	}
	if (IsEvaSimulatedProxy())
	{
		return ReplicatedEvaJetState;
	}
	if (IsFloating() && (IsEvaTowed() || GetLifeRingHold() != nullptr) && (EvaMoveFlags & TTMEvaMoveFlag::Clipped) != 0)
	{
		return ETTMEvaJetState::Standby;
	}
	return TTMEvaJetsLocal::TTMEvaJetsStateFor(EvaMoveFlags, IsFloating(), EvaJetTank, IsEvaJetsInfinite());
}

bool UToTheMoonCharacterMovementComponent::AreEvaJetsLive() const
{
	return TTMEvaJetsLocal::TTMEvaJetsIsLiveState(GetEvaJetState());
}

float UToTheMoonCharacterMovementComponent::GetEvaJetTankPercent() const
{
	if (IsEvaSimulatedProxy())
	{
		// 5 % steps, rounded down; under the first step with gas left reads as a sliver, never as empty
		return ReplicatedEvaJetPercent5 == 0 ? 0.0f : ReplicatedEvaJetPercent5 == 1 ? TTMEvaJetsLocal::TTMEvaJetsProxySliverPercent
			: (ReplicatedEvaJetPercent5 - 1) * 5.0f;
	}
	return EvaJetTank;
}

bool UToTheMoonCharacterMovementComponent::IsEvaStationHoldOn() const
{
	if (IsEvaSimulatedProxy())
	{
		return (ReplicatedEvaJetMask & TTMEvaJetsLocal::TTMEvaJetsHoldBit) != 0;
	}
	return (EvaJetMoveFlags & TTMEvaJetFlag::Hold) != 0 && AreEvaJetsLive();
}

uint8 UToTheMoonCharacterMovementComponent::GetEvaJetFiringMask() const
{
	if (IsEvaSimulatedProxy())
	{
		return ReplicatedEvaJetMask & TTMEvaJetNozzle::All;
	}
	return AreEvaJetsLive() ? EvaJetFiringMaskNow : 0;
}

bool UToTheMoonCharacterMovementComponent::IsEvaJetSputtering() const
{
	if (IsEvaSimulatedProxy())
	{
		return (ReplicatedEvaJetMask & TTMEvaJetNozzle::SputterBit) != 0;
	}
	return GetEvaJetState() == ETTMEvaJetState::Sputter;
}

void UToTheMoonCharacterMovementComponent::UpdateEvaJetCues(float DeltaTime)
{
	// F6e-3, every machine (proxies from the replicated state and hold bit): edges of the jets' state as cue counters
	using namespace TTMEvaJetsLocal;
	const ETTMEvaJetState State = GetEvaJetState();
	const bool bHold = IsEvaStationHoldOn();
	if (bEvaCuePrimed)
	{
		if (TTMEvaJetsIsLiveState(EvaCueLastState) && State == ETTMEvaJetState::TetheredOnly)
		{
			++EvaJetCues.CutOut;
		}
		if (bHold != EvaJetCues.bHoldOn)
		{
			++EvaJetCues.HoldChanged;
		}
	}
	EvaJetCues.bHoldOn = bHold;
	EvaCueLastState = State;
	bEvaCuePrimed = true;

	// The beep: the first on entering Low, then every JetLowBeepSeconds (a local clock: cosmetic, not in step)
	if (State == ETTMEvaJetState::Low || State == ETTMEvaJetState::Sputter)
	{
		EvaCueBeepLeft -= DeltaTime;
		if (EvaCueBeepLeft <= 0.0f)
		{
			++EvaJetCues.LowBeep;
			EvaCueBeepLeft = FMath::Max(0.2f, UEvaPhysicsSettings::GetTuning().JetLowBeepSeconds);
		}
	}
	else if (IsEvaJetsInfinite() || GetEvaJetTankPercent() >= UEvaPhysicsSettings::GetTuning().JetLowPercent)
	{
		// Only a refill above Low restarts the clock: a rail grab and let-go (Standby and back) keeps its place
		EvaCueBeepLeft = 0.0f;
	}

	// The owner only: a thrust press on an empty tank (Space is the puff then, not a press)
	if (CharacterOwner && CharacterOwner->IsLocallyControlled())
	{
		const bool bPress = State == ETTMEvaJetState::Empty
			&& (GetCurrentAcceleration().SizeSquared() > 1.0 || FMath::Abs(EvaJetVerticalInput) > 0.5f);
		if (bPress && !bEvaCueLastPress)
		{
			++EvaJetCues.EmptyPress;
		}
		bEvaCueLastPress = bPress;
	}
}

float UToTheMoonCharacterMovementComponent::GetEvaJetSpool() const
{
	return FMath::Clamp(EvaJetSpool.Size() / FMath::Max(UEvaPhysicsSettings::GetTuning().JetThrustCmS2, 1.0f), 0.0f, 1.0f);
}

bool UToTheMoonCharacterMovementComponent::HasEvaToolLeverage() const
{
	return IsBraced() || IsOnRail() || IsEvaStationHoldOn();
}

void UToTheMoonCharacterMovementComponent::ServerSetEvaJetTank(float Percent, const TCHAR* Why)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}
	const uint16 LevelQ = static_cast<uint16>(FMath::RoundToInt(FMath::Clamp(Percent, 0.0f, 100.0f) * 100.0f));
	EvaJetTank = LevelQ / 100.0f;
	EvaJetTankNet.LevelQ = LevelQ;
	EvaJetTankNet.Serial = static_cast<uint8>(EvaJetTankNet.Serial >= 255 ? 1 : EvaJetTankNet.Serial + 1);
	CharacterOwner->ForceNetUpdate();
	if (Why)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: jets tank %.0f%% (%s)."), *GetNameSafe(CharacterOwner), EvaJetTank, Why);
	}
}

void UToTheMoonCharacterMovementComponent::ServerSetEvaJetsInfinite(bool bInfinite)
{
	if (CharacterOwner && CharacterOwner->HasAuthority() && EvaJetTankNet.bInfinite != bInfinite)
	{
		EvaJetTankNet.bInfinite = bInfinite;
		CharacterOwner->ForceNetUpdate();
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: jets infinite %s."), *GetNameSafe(CharacterOwner), bInfinite ? TEXT("on") : TEXT("off"));
	}
}

void UToTheMoonCharacterMovementComponent::OnRep_EvaJetTankNet()
{
	if (!CharacterOwner || CharacterOwner->HasAuthority() || !CharacterOwner->IsLocallyControlled())
	{
		return;
	}
	if (EvaJetTankNet.Serial != 0 && EvaJetTankNet.Serial != LocalEvaJetTankSerial)
	{
		LocalEvaJetTankSerial = EvaJetTankNet.Serial;
		EvaJetTank = EvaJetTankNet.LevelQ / 100.0f;
		// The moves not yet acked would put the old level back on a replay: they start from the new one too
		if (FNetworkPredictionData_Client_Character* Data = GetPredictionData_Client_Character())
		{
			for (FSavedMovePtr& Saved : Data->SavedMoves)
			{
				if (Saved.IsValid())
				{
					static_cast<FSavedMove_ToTheMoon*>(Saved.Get())->EvaJetTank = EvaJetTank;
				}
			}
			if (Data->PendingMove.IsValid())
			{
				static_cast<FSavedMove_ToTheMoon*>(Data->PendingMove.Get())->EvaJetTank = EvaJetTank;
			}
		}
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: jets tank set by the server: %.0f%%."), *GetNameSafe(CharacterOwner), EvaJetTank);
	}
	if (EvaJetTankNet.HoldRequestSerial != LocalEvaHoldRequestSerial)
	{
		LocalEvaHoldRequestSerial = EvaJetTankNet.HoldRequestSerial;
		SetEvaStationHold(EvaJetTankNet.bHoldRequest);
	}
}

bool UToTheMoonCharacterMovementComponent::ServerApplyEvaToolRecoil(const FVector& AwayDirection, const TCHAR* Why)
{
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const FVector Dir = AwayDirection.GetSafeNormal();
	if (!CharacterOwner || !CharacterOwner->HasAuthority() || !IsFloating() || Dir.IsNearlyZero() || T.ToolRecoilCmS <= 0.0f)
	{
		return false;
	}
	// The exact numbers the owner gets (FVector_NetQuantize10), so both add the same kick
	const FVector Kick = Dir * T.ToolRecoilCmS;
	const FVector KickQ(FMath::RoundToFloat(Kick.X * 10.f) / 10.f, FMath::RoundToFloat(Kick.Y * 10.f) / 10.f, FMath::RoundToFloat(Kick.Z * 10.f) / 10.f);
	if (!IsServerForRemoteClient())
	{
		// The host's own spacewalker: the server simulates it, so add it now
		Velocity = (Velocity + KickQ).GetClampedToMaxSize(T.FloatMaxSpeedCmS);
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: tool recoil %.0f cm/s (%s, here)."), *GetNameSafe(CharacterOwner), KickQ.Size(), Why);
		return true;
	}
	if (bServerEvaKickPending)
	{
		// Two hits before the first kick's move came in: the older one is applied here (a small correction may follow)
		Velocity = (Velocity + ServerPendingEvaKickVelocity).GetClampedToMaxSize(T.FloatMaxSpeedCmS);
	}
	EvaKickNet.Id = static_cast<uint8>(EvaKickNet.Id >= 255 ? 1 : EvaKickNet.Id + 1);
	EvaKickNet.Velocity = KickQ;
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	EvaKickNet.SentServerTime = GameState ? static_cast<float>(GameState->GetServerWorldTimeSeconds()) : 0.f;
	bServerEvaKickPending = true;
	ServerPendingEvaKickVelocity = KickQ;
	ServerEvaKickSentTime = World ? World->GetTimeSeconds() : 0.0;
	CharacterOwner->ForceNetUpdate();
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: tool recoil %.0f cm/s (%s): kick %d sent to its machine."), *GetNameSafe(CharacterOwner),
		KickQ.Size(), Why, EvaKickNet.Id);
	return true;
}

void UToTheMoonCharacterMovementComponent::OnRep_EvaKickNet()
{
	if (!CharacterOwner || CharacterOwner->HasAuthority() || !CharacterOwner->IsLocallyControlled() || EvaKickNet.Id == 0
		|| EvaKickNet.Id == LocalAppliedEvaKickId)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (GameState && GameState->GetServerWorldTimeSeconds() - EvaKickNet.SentServerTime > UEvaPhysicsSettings::GetTuning().KickAckTimeoutSeconds)
	{
		LocalAppliedEvaKickId = EvaKickNet.Id;	// too old: the server has applied it by now
		return;
	}
	LocalPendingEvaKickId = EvaKickNet.Id;
	LocalPendingEvaKickVelocity = EvaKickNet.Velocity;
}

void UToTheMoonCharacterMovementComponent::PullLocalEvaJetState()
{
	// A new move: any replay from a correction's jets is over
	bEvaJetStateFromServer = false;
	uint8 Flags = 0;
	if (EvaJetVerticalInput > 0.5f)
	{
		Flags |= TTMEvaJetFlag::Up;
	}
	else if (EvaJetVerticalInput < -0.5f)
	{
		Flags |= TTMEvaJetFlag::Down;
	}
	// The hold switches itself off when the jets go (a rail, the arrival reel-in, an empty tank, unclipped, inside)
	if (bEvaHoldInput && !AreEvaJetsLive())
	{
		bEvaHoldInput = false;
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: station hold off (the jets are off)."), *GetNameSafe(CharacterOwner));
	}
	// V2: a limp body fires nothing, and its hold goes off
	if (IsCrewMoveLocked())
	{
		Flags = 0;
		bEvaHoldInput = false;
	}
	if (bEvaHoldInput)
	{
		Flags |= TTMEvaJetFlag::Hold;
	}
	EvaJetMoveFlags = Flags;

	// A tool-recoil kick from the server starts this move (the saved move and the move data carry it)
	EvaMoveKickId = 0;
	EvaMoveKickVelocity = FVector::ZeroVector;
	if (LocalPendingEvaKickId != 0 && CharacterOwner && !CharacterOwner->HasAuthority())
	{
		EvaMoveKickId = LocalPendingEvaKickId;
		EvaMoveKickVelocity = LocalPendingEvaKickVelocity;
		LocalAppliedEvaKickId = LocalPendingEvaKickId;
		LocalPendingEvaKickId = 0;
	}
}

void UToTheMoonCharacterMovementComponent::ServerResolveClientEvaJets(const FToTheMoonCharacterNetworkMoveData* MoveData)
{
	EvaJetMoveFlags = MoveData && !IsCrewMoveLocked() ? static_cast<uint8>(MoveData->EvaJetFlags & TTMEvaJetFlag::WireMask) : 0;
	EvaMoveKickId = 0;
	EvaMoveKickVelocity = FVector::ZeroVector;
	if (MoveData && MoveData->EvaKickId != 0 && bServerEvaKickPending && MoveData->EvaKickId == EvaKickNet.Id)
	{
		// The move the client added our kick on gets the same kick here
		bServerEvaKickPending = false;
		EvaMoveKickId = MoveData->EvaKickId;
		EvaMoveKickVelocity = ServerPendingEvaKickVelocity;
	}
}

void UToTheMoonCharacterMovementComponent::ServerUpdateEvaJets(bool bSuitJustOn)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	if (bSuitJustOn)
	{
		ServerSetEvaJetTank(100.0f, TEXT("a suit on: full tank"));
	}
	// A kick the owner's machine never took: the server adds it (a correction follows)
	const UWorld* World = GetWorld();
	if (bServerEvaKickPending && World && World->GetTimeSeconds() - ServerEvaKickSentTime > T.KickAckTimeoutSeconds)
	{
		bServerEvaKickPending = false;
		if (IsFloating())
		{
			Velocity = (Velocity + ServerPendingEvaKickVelocity).GetClampedToMaxSize(T.FloatMaxSpeedCmS);
		}
		UE_LOG(LogEVA, Warning, TEXT("[EVA] %s: kick %d not taken by its machine within %.1f s; added by the server."),
			*GetNameSafe(CharacterOwner), EvaKickNet.Id, T.KickAckTimeoutSeconds);
	}
	// What other players' machines show (the nozzles, HOLD, the pilot's jets figure)
	// (bit 7, F6e-3: sputtering, for the coughing look)
	const uint8 Mask = AreEvaJetsLive() ? static_cast<uint8>(EvaJetFiringMaskNow | (IsEvaStationHoldOn() ? TTMEvaJetsLocal::TTMEvaJetsHoldBit : 0)
		| (GetEvaJetState() == ETTMEvaJetState::Sputter ? TTMEvaJetNozzle::SputterBit : 0)) : 0;
	if (ReplicatedEvaJetMask != Mask)
	{
		ReplicatedEvaJetMask = Mask;
	}
	// 0 = empty, else 1 + the 5 % step rounded down (never more gas than there is; the pilot's CREW OUTSIDE line floors
	// too), so a sliver under 5 % (1) is never read as empty
	const uint8 Percent5 = EvaJetTank <= 0.0f ? 0 : static_cast<uint8>(1 + FMath::Clamp(FMath::FloorToInt(EvaJetTank / 5.0f + 0.001f), 0, 20));
	if (ReplicatedEvaJetPercent5 != Percent5)
	{
		ReplicatedEvaJetPercent5 = Percent5;
	}
	const ETTMEvaJetState State = GetEvaJetState();
	if (ReplicatedEvaJetState != State)
	{
		ReplicatedEvaJetState = State;
	}
}
