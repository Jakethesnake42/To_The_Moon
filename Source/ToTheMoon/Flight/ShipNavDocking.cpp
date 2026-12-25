// Copyright Epic Games, Inc. All Rights Reserved.

// F7 docking from the docking station, the physics half (Docs/ShipFlightDamage_Plan.md, F7D.1-F7D.12 and "F7 build split
// and interface"). UShipNavComponent's docking: the approach funnel and gate, AUTO's turnaround, the back-in sim (the
// docking station's stick and lever, drift, damage), contact (clean, bump, hard dock), AUTO's attempts (wave-off, go-around,
// re-latch), the tug, the berth refusal hold. Server-authoritative kinematics at the nav's fixed 30 Hz, not Chaos: the
// pose goes out in the nav snapshot and every machine draws the exterior from it.

#include "Flight/ShipNavComponent.h"
#include "Flight/ShipDockingTypes.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace TTMShipDockLocal
{
	/** Docked tail-first: the nav yaw in the back-in and at the dock (matches AShipExteriorRoot::DestinationDockedYawDeg). */
	constexpr float DockedYawDeg = 180.0f;

	/** Operator input older than this counts as hands off the stick (the lever stays where it was). */
	constexpr double DockInputStaleSeconds = 0.5;

	/** The back-in never goes farther out than the start plus this (m), or farther off the axis than DockMaxOffsetM. */
	constexpr float DockMaxExtraRangeM = 5.0f;
	constexpr float DockMaxOffsetM = 20.0f;

	float DockSanitizeAxis(float Value, float Min, float Max)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : 0.0f;
	}

	float DockApproachExp(float Dt, float TimeConstant)
	{
		return 1.0f - FMath::Exp(-Dt / FMath::Max(TimeConstant, KINDA_SMALL_NUMBER));
	}

	/** Cubic Hermite from P0 (velocity V0) to P1 (velocity V1) over Seconds; S in 0..1. OutVel is d/dt. */
	float DockHermite(float P0, float V0, float P1, float V1, float Seconds, float S, float& OutVel)
	{
		const float T = FMath::Max(Seconds, 0.01f);
		const float S2 = S * S;
		const float S3 = S2 * S;
		OutVel = ((6.0f * S2 - 6.0f * S) * P0 + (3.0f * S2 - 4.0f * S + 1.0f) * V0 * T
			+ (-6.0f * S2 + 6.0f * S) * P1 + (3.0f * S2 - 2.0f * S) * V1 * T) / T;
		return (2.0f * S3 - 3.0f * S2 + 1.0f) * P0 + (S3 - 2.0f * S2 + S) * V0 * T + (-2.0f * S3 + 3.0f * S2) * P1 + (S3 - S2) * V1 * T;
	}

	const TCHAR* DockPhaseName(EShipDockPhase Phase)
	{
		switch (Phase)
		{
		case EShipDockPhase::None:			return TEXT("None");
		case EShipDockPhase::Approach:		return TEXT("Approach");
		case EShipDockPhase::Turnaround:	return TEXT("Turnaround");
		case EShipDockPhase::BackIn:		return TEXT("BackIn");
		case EShipDockPhase::Bounce:		return TEXT("Bounce");
		case EShipDockPhase::GoAround:		return TEXT("GoAround");
		case EShipDockPhase::Latched:		return TEXT("Latched");
		default:							return TEXT("?");
		}
	}

	/** Local, every machine: Gibby's PA when the depot's tug comes for a dry ship in the approach (the tug in the approach
	 *  is only ever the fuel tow: the hull-zero tow takes over at the back-in). */
	void DockAnnounceFuelTug(const UObject* WorldContextObject)
	{
		if (UShipPASubsystem* PA = UShipPASubsystem::Get(WorldContextObject))
		{
			PA->Announce(NSLOCTEXT("ShipNav", "SpeakerGibbyFuelTug", "GIBBY (PA)"),
				NSLOCTEXT("ShipNav", "PAFuelTug", "Gibby's tug is coming to fetch you."), nullptr, 6.0f);
		}
	}

	const TCHAR* DockControllerName(EShipDockController Controller)
	{
		switch (Controller)
		{
		case EShipDockController::None:		return TEXT("nobody (holding)");
		case EShipDockController::Operator:	return TEXT("operator");
		case EShipDockController::Auto:		return TEXT("AUTO");
		case EShipDockController::Tug:		return TEXT("tug");
		case EShipDockController::Refused:	return TEXT("refused (holding)");
		default:							return TEXT("?");
		}
	}

	const TCHAR* DockOutcomeName(EShipDockAutoOutcome Outcome)
	{
		switch (Outcome)
		{
		case EShipDockAutoOutcome::Clean:		return TEXT("clean");
		case EShipDockAutoOutcome::HardDock:	return TEXT("hard dock");
		case EShipDockAutoOutcome::Miss:		return TEXT("miss");
		default:								return TEXT("?");
		}
	}

	const TCHAR* DockResultName(EShipDockContactResult Result)
	{
		switch (Result)
		{
		case EShipDockContactResult::Clean:		return TEXT("clean");
		case EShipDockContactResult::Bump:		return TEXT("bump");
		case EShipDockContactResult::HardDock:	return TEXT("hard dock");
		default:								return TEXT("?");
		}
	}

	const TCHAR* DockZoneName(EShipDamageZone Zone)
	{
		switch (Zone)
		{
		case EShipDamageZone::EngineBay:		return TEXT("engine bay");
		case EShipDamageZone::ThrusterLeft:		return TEXT("port pod");
		case EShipDamageZone::ThrusterRight:	return TEXT("starboard pod");
		default:								return TEXT("?");
		}
	}

	/** A docking bump only lands on the engine bay or a pod. */
	EShipDamageZone DockSanitizeZone(EShipDamageZone Zone)
	{
		return (Zone == EShipDamageZone::ThrusterLeft || Zone == EShipDamageZone::ThrusterRight) ? Zone : EShipDamageZone::EngineBay;
	}

	/** How much a pod's RCS is gone (F7D.6): Broken 1, Dented DentedShare, else 0. */
	float DockPodLoss(const UShipDamageComponent* Damage, EShipDamageZone Zone, float DentedShare)
	{
		if (!Damage)
		{
			return 0.0f;
		}
		const EShipZoneState State = Damage->GetZoneState(Zone).State;
		return State == EShipZoneState::Holed ? 1.0f : (State == EShipZoneState::Dented ? DentedShare : 0.0f);
	}

	FString DockPawnName(const APawn* Pawn)
	{
		if (!Pawn)
		{
			return TEXT("nobody");
		}
		const APlayerState* PlayerState = Pawn->GetPlayerState();
		return PlayerState ? PlayerState->GetPlayerName() : Pawn->GetName();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Types

void FShipDockInput::Sanitize()
{
	using namespace TTMShipDockLocal;
	StickRight = DockSanitizeAxis(StickRight, -1.0f, 1.0f);
	StickUp = DockSanitizeAxis(StickUp, -1.0f, 1.0f);
	LeverMs = DockSanitizeAxis(LeverMs, -0.5f, 3.0f);
}

bool FShipDockInput::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	// Stick: signed bytes (-127..127). Lever: one byte in 1/64 m/s from -0.5 (0) to 3.0 (224), so HOLD (32) and every
	// 0.25 click are exact (the old 3.5/255 scale sent HOLD as -0.006 m/s: a ship at HOLD crept out).
	int8 Right = 0;
	int8 Up = 0;
	uint8 Lever = 0;
	if (Ar.IsSaving())
	{
		Right = static_cast<int8>(FMath::RoundToInt(FMath::Clamp(StickRight, -1.0f, 1.0f) * 127.0f));
		Up = static_cast<int8>(FMath::RoundToInt(FMath::Clamp(StickUp, -1.0f, 1.0f) * 127.0f));
		Lever = static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(LeverMs, -0.5f, 3.0f) * 64.0f) + 32);
	}
	Ar << Right;
	Ar << Up;
	Ar << Lever;
	if (Ar.IsLoading())
	{
		StickRight = Right / 127.0f;
		StickUp = Up / 127.0f;
		LeverMs = FMath::Clamp((static_cast<int32>(Lever) - 32) / 64.0f, -0.5f, 3.0f);
	}
	bOutSuccess = true;
	return true;
}

void FShipDockingFlightTuning::Sanitize()
{
	using namespace TTMShipDockLocal;
	ApproachStartRangeM = DockSanitizeAxis(ApproachStartRangeM, 200.0f, 20000.0f);
	GateRangeM = DockSanitizeAxis(GateRangeM, 40.0f, 1000.0f);
	BackInStartRangeM = DockSanitizeAxis(BackInStartRangeM, 5.0f, 40.0f);
	GateRangeM = FMath::Max(GateRangeM, BackInStartRangeM + 10.0f);
	ApproachStartRangeM = FMath::Max(ApproachStartRangeM, GateRangeM + 100.0f);
	GateRadiusM = FMath::Max(DockSanitizeAxis(GateRadiusM, 2.0f, 200.0f), 2.0f);
	FunnelLengthM = FMath::Max(DockSanitizeAxis(FunnelLengthM, 50.0f, 20000.0f), 50.0f);
	GateMaxSpeedMs = FMath::Max(DockSanitizeAxis(GateMaxSpeedMs, 1.0f, 200.0f), 1.0f);
	GateOverspeedKickCmS = DockSanitizeAxis(GateOverspeedKickCmS, 0.0f, 400.0f);
	ApproachTimeoutSeconds = FMath::Max(DockSanitizeAxis(ApproachTimeoutSeconds, 5.0f, 600.0f), 5.0f);
	AutoApproachDecelMs2 = FMath::Max(DockSanitizeAxis(AutoApproachDecelMs2, 0.5f, 50.0f), 0.5f);
	AutoGateSpeedMs = FMath::Clamp(DockSanitizeAxis(AutoGateSpeedMs, 1.0f, 200.0f), 1.0f, GateMaxSpeedMs);
	TurnaroundSeconds = FMath::Max(DockSanitizeAxis(TurnaroundSeconds, 2.0f, 60.0f), 2.0f);
	StartOffsetMaxM = DockSanitizeAxis(StartOffsetMaxM, 0.0f, 20.0f);
	StickAccelMs2 = FMath::Max(DockSanitizeAxis(StickAccelMs2, 0.01f, 10.0f), 0.01f);
	MaxLateralSpeedMs = FMath::Max(DockSanitizeAxis(MaxLateralSpeedMs, 0.05f, 10.0f), 0.05f);
	LateralDampingSeconds = FMath::Max(DockSanitizeAxis(LateralDampingSeconds, 0.1f, 60.0f), 0.1f);
	DriftAccelMs2 = DockSanitizeAxis(DriftAccelMs2, 0.0f, 2.0f);
	HoldDampingSeconds = FMath::Max(DockSanitizeAxis(HoldDampingSeconds, 0.1f, 60.0f), 0.1f);
	LeverMinMs = DockSanitizeAxis(LeverMinMs, -0.5f, 0.0f);
	LeverMaxMs = FMath::Max(DockSanitizeAxis(LeverMaxMs, 0.1f, 3.0f), 0.1f);
	LeverStepMs = FMath::Max(DockSanitizeAxis(LeverStepMs, 0.01f, 1.0f), 0.01f);
	ClosingResponseSeconds = FMath::Max(DockSanitizeAxis(ClosingResponseSeconds, 0.1f, 10.0f), 0.1f);
	CleanMaxClosingMs = FMath::Max(DockSanitizeAxis(CleanMaxClosingMs, 0.05f, 5.0f), 0.05f);
	CleanMaxOffsetM = FMath::Max(DockSanitizeAxis(CleanMaxOffsetM, 0.05f, 5.0f), 0.05f);
	TooFastRangeM = DockSanitizeAxis(TooFastRangeM, 0.0f, 40.0f);
	HeavyMinClosingMs = FMath::Max(DockSanitizeAxis(HeavyMinClosingMs, 0.1f, 10.0f), CleanMaxClosingMs);
	EngineBayMaxOffsetM = DockSanitizeAxis(EngineBayMaxOffsetM, 0.0f, 10.0f);
	BounceRangeM = FMath::Clamp(DockSanitizeAxis(BounceRangeM, 1.0f, 40.0f), 1.0f, BackInStartRangeM);
	BounceSeconds = FMath::Max(DockSanitizeAxis(BounceSeconds, 0.5f, 20.0f), 0.5f);
	BumpKickLightCmS = DockSanitizeAxis(BumpKickLightCmS, 0.0f, 400.0f);
	BumpKickHeavyCmS = DockSanitizeAxis(BumpKickHeavyCmS, 0.0f, 400.0f);
	BumpCameraJoltLight = DockSanitizeAxis(BumpCameraJoltLight, 0.0f, 4.0f);
	BumpCameraJoltHeavy = DockSanitizeAxis(BumpCameraJoltHeavy, 0.0f, 4.0f);
	LatchPullSeconds = FMath::Max(DockSanitizeAxis(LatchPullSeconds, 0.1f, 10.0f), 0.1f);
	BrokenPodDriftMs2 = DockSanitizeAxis(BrokenPodDriftMs2, 0.0f, 2.0f);
	BrokenPodStickScale = DockSanitizeAxis(BrokenPodStickScale, 0.0f, 1.0f);
	DentedPodShare = DockSanitizeAxis(DentedPodShare, 0.0f, 1.0f);
	CoughShare = DockSanitizeAxis(CoughShare, 0.0f, 1.0f);
	CoughBlipSeconds = FMath::Max(DockSanitizeAxis(CoughBlipSeconds, 0.05f, 5.0f), 0.05f);
	AutoFarClosingMs = FMath::Clamp(DockSanitizeAxis(AutoFarClosingMs, 0.1f, 3.0f), 0.1f, LeverMaxMs);
	AutoSlowRangeM = FMath::Max(DockSanitizeAxis(AutoSlowRangeM, 1.0f, 40.0f), 1.0f);
	AutoCleanContactMs = FMath::Clamp(DockSanitizeAxis(AutoCleanContactMs, 0.05f, 3.0f), 0.05f, CleanMaxClosingMs);
	AutoLightBumpContactMs = FMath::Clamp(DockSanitizeAxis(AutoLightBumpContactMs, 0.05f, 3.0f), CleanMaxClosingMs + 0.1f, FMath::Max(HeavyMinClosingMs - 0.05f, CleanMaxClosingMs + 0.1f));
	AutoHeavyBumpContactMs = FMath::Clamp(DockSanitizeAxis(AutoHeavyBumpContactMs, 0.05f, 3.0f), FMath::Min(HeavyMinClosingMs + 0.1f, LeverMaxMs), LeverMaxMs);
	AutoWobbleM = DockSanitizeAxis(AutoWobbleM, 0.0f, 5.0f);
	AutoMissOffsetM = FMath::Max(DockSanitizeAxis(AutoMissOffsetM, 1.0f, 20.0f), CleanMaxOffsetM + 1.0f);
	WaveOffRangeM = FMath::Clamp(DockSanitizeAxis(WaveOffRangeM, 2.0f, 40.0f), 2.0f, BackInStartRangeM - 1.0f);
	WaveOffKickCmS = DockSanitizeAxis(WaveOffKickCmS, -400.0f, 400.0f);
	GoAroundSeconds = FMath::Max(DockSanitizeAxis(GoAroundSeconds, 4.0f, 120.0f), 4.0f);
	HardDockReboundM = FMath::Max(DockSanitizeAxis(HardDockReboundM, 0.2f, 10.0f), 0.2f);
	HardDockReboundSeconds = FMath::Max(DockSanitizeAxis(HardDockReboundSeconds, 0.3f, 10.0f), 0.3f);
	HardDockRelatchMs = FMath::Max(DockSanitizeAxis(HardDockRelatchMs, 0.05f, 3.0f), 0.05f);
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

bool UShipNavComponent::IsAutoForcedNow() const
{
	// AUTO may be off in Flight and in the docking approach (F7: AUTO is no longer forced on at Docking start). From the
	// gate on, AUTO has the ship (the turnaround, then the back-in is the docking station's or AUTO's, never the yoke's).
	if (Sim.Mode == EShipNavMode::Flight)
	{
		return false;
	}
	// Earth launch E1: the pilot may drive the taxi (AUTO takes it back for good at the taxi backstop)
	if (Sim.Mode == EShipNavMode::Taxi)
	{
		return TaxiStats.bBackstop;
	}
	// Earth launch E4: the roll and the climb too, until AUTO takes them for good (a backstop or the late rotate)
	if (Sim.Mode == EShipNavMode::TakeoffRoll || Sim.Mode == EShipNavMode::Climb)
	{
		return TaxiStats.bBackstop || TakeoffStats.bRollBackstop || TakeoffStats.bClimbBackstop || TakeoffStats.bLateRotate;
	}
	return !(Sim.Mode == EShipNavMode::Docking && (Sim.DockPhase == EShipDockPhase::Approach || Sim.DockPhase == EShipDockPhase::None));
}

void UShipNavComponent::GetLaneHalfSizes(const FShipNavNetState& State, const FShipNavTuning& Tuning, float& OutHalfWidthM, float& OutHalfHeightM) const
{
	OutHalfWidthM = Tuning.LaneHalfWidthM;
	OutHalfHeightM = Tuning.LaneHalfHeightM;
	if (State.Mode != EShipNavMode::Docking || State.DockPhase != EShipDockPhase::Approach || LegInfo.DockDistance <= 0.0f)
	{
		return;
	}

	// The funnel: the lane narrows to the gate's size over the last FunnelLengthM before the gate
	const FShipDockingFlightTuning& D = Tuning.Docking;
	const float ToGate = LegInfo.DockDistance - D.GateRangeM - State.Distance;
	const float Open = FMath::Clamp(ToGate / D.FunnelLengthM, 0.0f, 1.0f);
	OutHalfWidthM = FMath::Lerp(FMath::Min(D.GateRadiusM, Tuning.LaneHalfWidthM), Tuning.LaneHalfWidthM, Open);
	OutHalfHeightM = FMath::Lerp(FMath::Min(D.GateRadiusM, Tuning.LaneHalfHeightM), Tuning.LaneHalfHeightM, Open);
}

float UShipNavComponent::GetDockRangeM() const
{
	const EShipDockPhase Phase = GetDockPhase();
	if (Phase == EShipDockPhase::None || Phase == EShipDockPhase::Approach)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, LegInfo.DockDistance - RenderState.Distance);
}

float UShipNavComponent::GetDistanceToGateM() const
{
	if (GetDockPhase() != EShipDockPhase::Approach)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, LegInfo.DockDistance - GetDockingTuning().GateRangeM - RenderState.Distance);
}

void UShipNavComponent::BroadcastDockStateChanges(const FShipNavNetState& State)
{
	const bool bDocking = State.Mode == EShipNavMode::Docking;
	const EShipDockPhase Phase = bDocking ? State.DockPhase : EShipDockPhase::None;
	if (Phase != ShownDockPhase)
	{
		const EShipDockPhase Old = ShownDockPhase;
		ShownDockPhase = Phase;
		OnDockPhaseChanged.Broadcast(Phase, Old);
		if (Phase == EShipDockPhase::Latched)
		{
			OnDockLatched.Broadcast();
		}
		else if (Phase == EShipDockPhase::GoAround)
		{
			OnDockWaveOff.Broadcast();
		}
	}

	const EShipDockController Controller = bDocking ? State.DockController : EShipDockController::None;
	if (Controller != ShownDockController)
	{
		const EShipDockController Old = ShownDockController;
		ShownDockController = Controller;
		OnDockControllerChanged.Broadcast(Controller, Old);
		if (Controller == EShipDockController::Tug && Phase == EShipDockPhase::Approach)
		{
			TTMShipDockLocal::DockAnnounceFuelTug(this);
		}
	}
}

void UShipNavComponent::OnRep_LastDockContact()
{
	if (LastDockContact.Serial != 0 && LastDockContact.Serial != ShownDockContactSerial)
	{
		ShownDockContactSerial = LastDockContact.Serial;
		OnDockContact.Broadcast(LastDockContact);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The operator's machine

bool UShipNavComponent::SendDockInput(APawn* LocalOperator, const FShipDockInput& Input)
{
	const ACharacter* Character = Cast<ACharacter>(LocalOperator);
	UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	if (!Move || !LocalOperator->IsLocallyControlled())
	{
		return false;
	}
	Move->SendShipDockInput(Input);
	return true;
}

void UShipNavComponent::RecordLocalDockInput(const FShipDockInput& Input)
{
	if (HasServerAuthority())
	{
		return;
	}
	const double Now = GetServerNow();
	FLocalDockInputSample& Sample = LocalDockInputs.AddDefaulted_GetRef();
	Sample.ServerTime = Now;
	Sample.Input = Input;

	// About 1.5 s of history (the prediction looks back one ping plus the interpolation delay), plus one older sample
	int32 Drop = 0;
	while (Drop + 1 < LocalDockInputs.Num() && LocalDockInputs[Drop + 1].ServerTime < Now - 1.5)
	{
		++Drop;
	}
	if (Drop > 0)
	{
		LocalDockInputs.RemoveAt(0, Drop);
	}
}

void UShipNavComponent::ApplyLocalDockPrediction(float DeltaTime)
{
	using namespace TTMShipDockLocal;

	// The operator's own client only, in its own back-in: the snapshot is the server's state about one ping plus the
	// interpolation delay ago (300-400 ms at 100-200 ms ping), so the stick's effect would show that late. Replay this
	// client's own inputs over that gap on the render state. Recomputed every frame from the newest render state, so it
	// reconciles to the server by itself; what the client can't know (the random drift, a cough) is corrected smoothly.
	APawn* Operator = DockOperatorPawn;
	const bool bPredict = Operator && Operator->IsLocallyControlled() && RenderState.Mode == EShipNavMode::Docking
		&& RenderState.DockPhase == EShipDockPhase::BackIn && RenderState.DockController == EShipDockController::Operator
		&& LocalDockInputs.Num() > 0 && LocalDockInputs.Last().ServerTime > GetServerNow() - 0.5 && LegInfo.DockDistance > 0.0f;
	if (!bPredict)
	{
		// Ease the last prediction out instead of snapping back (a bump, a hand-off, the latch)
		const float Ease = FMath::Exp(-DeltaTime / 0.2f);
		DockPredictionOffsetDelta *= Ease;
		DockPredictionRangeDelta *= Ease;
		DockPredictionClosingDelta *= Ease;
		DockPredictionLeadSeconds = 0.0f;
		if (RenderState.Mode == EShipNavMode::Docking && (DockPredictionOffsetDelta.SizeSquared() > 1.e-6 || FMath::Abs(DockPredictionRangeDelta) > 1.e-3f))
		{
			RenderState.Lateral += static_cast<float>(DockPredictionOffsetDelta.X);
			RenderState.Vertical += static_cast<float>(DockPredictionOffsetDelta.Y);
			RenderState.Distance = FMath::Min(RenderState.Distance - DockPredictionRangeDelta, LegInfo.DockDistance);
			RenderState.DockClosingMs += DockPredictionClosingDelta;
		}
		else
		{
			DockPredictionOffsetDelta = FVector2D::ZeroVector;
			DockPredictionRangeDelta = DockPredictionClosingDelta = 0.0f;
		}
		return;
	}

	const FShipDockingFlightTuning& D = GetTuningAnySide().Docking;
	const APlayerState* PlayerState = Operator->GetPlayerState();
	const double OneWay = PlayerState ? 0.0005 * PlayerState->GetPingInMilliseconds() : 0.05;
	const double Now = GetServerNow();

	// How far ahead: to when the server will apply what is sent now. Smoothed, so a ping wobble doesn't shake the view.
	const float WantedLead = FMath::Clamp(static_cast<float>(Now + OneWay - RenderClock), 0.0f, 0.75f);
	DockPredictionLeadSeconds = DockPredictionLeadSeconds <= 0.0f ? WantedLead : FMath::FInterpTo(DockPredictionLeadSeconds, WantedLead, DeltaTime, 4.0f);
	const float Lead = DockPredictionLeadSeconds;

	// The input the server was applying at the render state's moment (sent one-way earlier), and the latest one
	auto InputAt = [this](double Time, FShipDockInput& Out)
	{
		for (int32 Index = LocalDockInputs.Num() - 1; Index >= 0; --Index)
		{
			if (LocalDockInputs[Index].ServerTime <= Time)
			{
				Out = LocalDockInputs[Index].Input;
				return true;
			}
		}
		return false;
	};
	const double ReplayStart = RenderClock - OneWay;
	FShipDockInput Echo;
	Echo.StickRight = RenderState.DockStickRight;
	Echo.StickUp = RenderState.DockStickUp;
	Echo.LeverMs = RenderState.DockLeverMs;

	// The server ignoring the lever (after a bump, until HOLD) or clamping it: replay its lever, not ours. Only when the
	// lever had been steady for a while (a click still on its way also differs from the echo for a moment)
	FShipDockInput Applied;
	FShipDockInput Before;
	const bool bLeverIgnored = InputAt(ReplayStart, Applied) && InputAt(ReplayStart - 0.25, Before)
		&& FMath::Abs(Applied.LeverMs - Before.LeverMs) < 0.5f * D.LeverStepMs
		&& FMath::Abs(Applied.LeverMs - Echo.LeverMs) > 0.5f * D.LeverStepMs;

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const float PortLoss = DockPodLoss(Damage, EShipDamageZone::ThrusterLeft, D.DentedPodShare);
	const float StarboardLoss = DockPodLoss(Damage, EShipDamageZone::ThrusterRight, D.DentedPodShare);

	const FVector2D SnapshotOffset(RenderState.Lateral, RenderState.Vertical);
	const float SnapshotRange = FMath::Max(0.0f, LegInfo.DockDistance - RenderState.Distance);
	const float SnapshotClosing = RenderState.DockClosingMs;
	FVector2D Offset = SnapshotOffset;
	FVector2D Vel(RenderState.DockLatVelMs, RenderState.DockVertVelMs);
	float Closing = SnapshotClosing;
	float Range = SnapshotRange;

	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Lead * 30.0f));
	const float StepDt = Lead / Steps;
	FShipDockInput Input = Echo;
	for (int32 Step = 0; Step < Steps && Lead > 0.0f; ++Step)
	{
		if (!InputAt(ReplayStart + (Step + 0.5) * StepDt, Input))
		{
			Input = Echo;
		}
		FVector2D Stick(Input.StickRight, Input.StickUp);
		Stick.X *= 1.0f - (Stick.X < 0.0f ? PortLoss : StarboardLoss) * (1.0f - D.BrokenPodStickScale);
		Vel += Stick * (D.StickAccelMs2 * StepDt);
		const float Damp = FMath::Exp(-StepDt / D.LateralDampingSeconds);
		if (FMath::Abs(Stick.X) < 0.05f)
		{
			Vel.X *= Damp;
		}
		if (FMath::Abs(Stick.Y) < 0.05f)
		{
			Vel.Y *= Damp;
		}
		Vel.X = FMath::Clamp(Vel.X, -static_cast<double>(D.MaxLateralSpeedMs), static_cast<double>(D.MaxLateralSpeedMs));
		Vel.Y = FMath::Clamp(Vel.Y, -static_cast<double>(D.MaxLateralSpeedMs), static_cast<double>(D.MaxLateralSpeedMs));
		Offset += Vel * StepDt;
		const float Lever = bLeverIgnored ? Echo.LeverMs : FMath::Clamp(Input.LeverMs, D.LeverMinMs, D.LeverMaxMs);
		Closing += (Lever - Closing) * DockApproachExp(StepDt, D.ClosingResponseSeconds);
		Range = FMath::Max(0.0f, Range - Closing * StepDt);
	}

	// The newest input drives the panel (stick and lever move at once)
	FShipDockInput Latest = LocalDockInputs.Last().Input;
	RenderState.Lateral = static_cast<float>(Offset.X);
	RenderState.Vertical = static_cast<float>(Offset.Y);
	RenderState.DockLatVelMs = static_cast<float>(Vel.X);
	RenderState.DockVertVelMs = static_cast<float>(Vel.Y);
	RenderState.Distance = LegInfo.DockDistance - Range;
	RenderState.DockClosingMs = Closing;
	RenderState.Speed = -Closing;
	RenderState.DockStickRight = Latest.StickRight;
	RenderState.DockStickUp = Latest.StickUp;
	RenderState.DockLeverMs = bLeverIgnored ? Echo.LeverMs : Latest.LeverMs;

	DockPredictionOffsetDelta = Offset - SnapshotOffset;
	DockPredictionRangeDelta = Range - SnapshotRange;
	DockPredictionClosingDelta = Closing - SnapshotClosing;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: state changes

void UShipNavComponent::SetDockPhase(EShipDockPhase NewPhase, const TCHAR* Why)
{
	if (Sim.DockPhase == NewPhase)
	{
		return;
	}
	const EShipDockPhase Old = Sim.DockPhase;
	Sim.DockPhase = NewPhase;
	UE_LOG(LogShipNav, Log, TEXT("[Dock] Phase %s -> %s (%s). Range %.1f m, closing %.2f m/s, offset R %+.2f U %+.2f m."),
		TTMShipDockLocal::DockPhaseName(Old), TTMShipDockLocal::DockPhaseName(NewPhase), Why,
		FMath::Max(0.0f, LegInfo.DockDistance - Sim.Distance), Sim.DockClosingMs, Sim.Lateral, Sim.Vertical);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	// The server's own listeners hear it at once (clients from the snapshot, BroadcastDockStateChanges)
	if (HasServerAuthority() && NewPhase != ShownDockPhase)
	{
		const EShipDockPhase Shown = ShownDockPhase;
		ShownDockPhase = NewPhase;
		OnDockPhaseChanged.Broadcast(NewPhase, Shown);
		if (NewPhase == EShipDockPhase::Latched)
		{
			OnDockLatched.Broadcast();
		}
		else if (NewPhase == EShipDockPhase::GoAround)
		{
			OnDockWaveOff.Broadcast();
		}
	}
}

void UShipNavComponent::SetDockController(EShipDockController NewController, const TCHAR* Why)
{
	if (Sim.DockController == NewController)
	{
		return;
	}
	const EShipDockController Old = Sim.DockController;
	Sim.DockController = NewController;
	UE_LOG(LogShipNav, Log, TEXT("[Dock] Control: %s -> %s (%s)."), TTMShipDockLocal::DockControllerName(Old),
		TTMShipDockLocal::DockControllerName(NewController), Why);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	if (HasServerAuthority() && NewController != ShownDockController)
	{
		const EShipDockController Shown = ShownDockController;
		ShownDockController = NewController;
		OnDockControllerChanged.Broadcast(NewController, Shown);
		if (NewController == EShipDockController::Tug && Sim.DockPhase == EShipDockPhase::Approach)
		{
			TTMShipDockLocal::DockAnnounceFuelTug(this);
		}
	}
}

void UShipNavComponent::ResetDockingState()
{
	// The station's claim (DockOperatorPawn) survives: only the station (or the pawn's end) clears it
	Sim.DockPhase = EShipDockPhase::None;
	Sim.DockController = EShipDockController::None;
	Sim.DockClosingMs = 0.0f;
	Sim.DockStickRight = Sim.DockStickUp = Sim.DockLeverMs = 0.0f;
	Sim.DockLatVelMs = Sim.DockVertVelMs = 0.0f;
	Sim.bDockCough = false;

	bDockApproachTimedOut = false;
	DockRange = 0.0f;
	DockOffVel = FVector2D::ZeroVector;
	DockInput = FShipDockInput();
	DockInputTime = -1.0;
	bDockLeverNeedsHold = false;
	bDockDebugInputHeld = false;
	bDockAutoHasPlan = false;
	DockAutoPlan = FShipDockAutoPlan();
	bDockHardDockRelatch = false;
	bDockRefused = false;
	DockCoughUntil = DockCoughNextRoll = -1.0;
	DockYawSign = 1.0f;

	if (HasServerAuthority())
	{
		if (ShownDockPhase != EShipDockPhase::None)
		{
			const EShipDockPhase Old = ShownDockPhase;
			ShownDockPhase = EShipDockPhase::None;
			OnDockPhaseChanged.Broadcast(EShipDockPhase::None, Old);
		}
		if (ShownDockController != EShipDockController::None)
		{
			const EShipDockController Old = ShownDockController;
			ShownDockController = EShipDockController::None;
			OnDockControllerChanged.Broadcast(EShipDockController::None, Old);
		}
	}
}

void UShipNavComponent::KickDockLoose(const FVector& ShipFrameKickCmS, float CameraJolt, const TCHAR* Why)
{
	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	FVector Forward, Right, Up;
	if (!Volume || !GetShipBasis(Forward, Right, Up) || !IsKickAllowed())
	{
		UE_LOG(LogShipNav, Log, TEXT("[Dock] %s: no kick (no interior volume, or not out in space)."), Why);
		return;
	}
	const FVector World = Forward * ShipFrameKickCmS.X + Right * ShipFrameKickCmS.Y + Up * ShipFrameKickCmS.Z;
	UE_LOG(LogShipNav, Log, TEXT("[Dock] %s: every loose body kicked %.0f cm/s %s, camera jolt %.2f."), Why, World.Size(),
		ShipFrameKickCmS.X >= 0.0f ? TEXT("toward the nose") : TEXT("toward the rear door"), CameraJolt);
	Volume->KickAllLooseAs(EShipMotionImpulseKind::Kick, World, 10.0f, CameraJolt);
}

void UShipNavComponent::HandleDockOperatorDestroyed(AActor* DestroyedActor)
{
	if (DestroyedActor && DestroyedActor == DockOperatorPawn)
	{
		ClearDockOperator(DockOperatorPawn);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the docking station and AUTO (gameplay's entry points)

bool UShipNavComponent::SetDockOperator(APawn* Pawn)
{
	if (!HasServerAuthority() || !Pawn)
	{
		return false;
	}
	const bool bDocking = Sim.Mode == EShipNavMode::Docking;
	if (bDocking && (Sim.DockController == EShipDockController::Tug || Sim.DockController == EShipDockController::Refused || bDockHardDockRelatch || bDockRefused))
	{
		UE_LOG(LogShipNav, Log, TEXT("[Dock] %s can't take the docking controls: %s."), *TTMShipDockLocal::DockPawnName(Pawn),
			bDockRefused ? TEXT("the berth is refused") : (bDockHardDockRelatch ? TEXT("AUTO is re-latching after its hard dock") : TTMShipDockLocal::DockControllerName(Sim.DockController)));
		return false;
	}

	if (DockOperatorPawn != Pawn)
	{
		if (APawn* Old = BoundDockOperator.Get())
		{
			Old->OnDestroyed.RemoveDynamic(this, &UShipNavComponent::HandleDockOperatorDestroyed);
		}
		DockOperatorPawn = Pawn;
		Pawn->OnDestroyed.AddUniqueDynamic(this, &UShipNavComponent::HandleDockOperatorDestroyed);
		BoundDockOperator = Pawn;
		UE_LOG(LogShipNav, Log, TEXT("[Dock] %s mans the docking station."), *TTMShipDockLocal::DockPawnName(Pawn));
	}

	// Take control at once in the back-in (from AUTO too), from the current motion: the lever starts at the speed the ship
	// is closing at now, so nothing jumps; a go-around stops where it is
	const EShipDockPhase Phase = Sim.DockPhase;
	if (bDocking && (Phase == EShipDockPhase::Approach || Phase == EShipDockPhase::Turnaround) && bDockAutoHasPlan)
	{
		// Manned before the back-in after AUTO was handed a plan: the later call wins, the operator gets it at 35 m
		UE_LOG(LogShipNav, Log, TEXT("[Dock] AUTO's pending %s attempt dropped: the station is manned before the back-in."),
			TTMShipDockLocal::DockOutcomeName(DockAutoPlan.Outcome));
		bDockAutoHasPlan = false;
	}
	if (bDocking && (Phase == EShipDockPhase::BackIn || Phase == EShipDockPhase::Bounce || Phase == EShipDockPhase::GoAround))
	{
		if (Phase == EShipDockPhase::GoAround)
		{
			SetDockPhase(EShipDockPhase::BackIn, TEXT("taken over mid go-around"));
		}
		if (bDockAutoHasPlan)
		{
			UE_LOG(LogShipNav, Log, TEXT("[Dock] AUTO's %s attempt abandoned: the operator takes over."), TTMShipDockLocal::DockOutcomeName(DockAutoPlan.Outcome));
		}
		bDockAutoHasPlan = false;
		bDockDebugInputHeld = false;
		DockInput = FShipDockInput();
		const FShipDockingFlightTuning& D = ActiveTuning.Docking;
		DockInput.LeverMs = FMath::Clamp(FMath::RoundToFloat(Sim.DockClosingMs / D.LeverStepMs) * D.LeverStepMs, D.LeverMinMs, D.LeverMaxMs);
		DockInputTime = GetServerNow();
		SetDockController(EShipDockController::Operator, TEXT("the docking station is manned"));
	}
	return true;
}

void UShipNavComponent::ClearDockOperator(APawn* Pawn)
{
	if (!HasServerAuthority() || !DockOperatorPawn || (Pawn && Pawn != DockOperatorPawn))
	{
		return;
	}
	UE_LOG(LogShipNav, Log, TEXT("[Dock] %s steps away from the docking station."), *TTMShipDockLocal::DockPawnName(DockOperatorPawn));
	if (APawn* Old = BoundDockOperator.Get())
	{
		Old->OnDestroyed.RemoveDynamic(this, &UShipNavComponent::HandleDockOperatorDestroyed);
	}
	BoundDockOperator.Reset();
	DockOperatorPawn = nullptr;
	DockInput = FShipDockInput();
	DockInputTime = -1.0;
	bDockDebugInputHeld = false;
	if (Sim.Mode == EShipNavMode::Docking && Sim.DockController == EShipDockController::Operator)
	{
		SetDockController(EShipDockController::None, TEXT("the operator stepped away: holding"));
	}
}

void UShipNavComponent::ReceiveDockInput(APawn* From, const FShipDockInput& Input)
{
	if (!HasServerAuthority() || !From || From != DockOperatorPawn || Sim.Mode != EShipNavMode::Docking
		|| Sim.DockController != EShipDockController::Operator)
	{
		return;
	}

	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	DockInput = Input;
	DockInput.Sanitize();
	DockInput.LeverMs = FMath::Clamp(DockInput.LeverMs, D.LeverMinMs, D.LeverMaxMs);
	DockInputTime = GetServerNow();
	bDockDebugInputHeld = false;

	// After a bump the lever only counts again once the operator has put it back to HOLD
	if (bDockLeverNeedsHold && FMath::Abs(DockInput.LeverMs) <= D.LeverStepMs * 0.5f)
	{
		bDockLeverNeedsHold = false;
		UE_LOG(LogShipNav, Log, TEXT("[Dock] Lever back at HOLD after the bump: the lever counts again."));
	}
}

bool UShipNavComponent::StartAutoDocking(const FShipDockAutoPlan& Plan, AActor* By)
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Docking)
	{
		return false;
	}
	const EShipDockPhase Phase = Sim.DockPhase;
	if (Phase == EShipDockPhase::Latched || Sim.DockController == EShipDockController::Tug || Sim.DockController == EShipDockController::Refused
		|| bDockRefused || bDockHardDockRelatch)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Dock] AUTO attempt (%s) refused by %s: %s."), TTMShipDockLocal::DockOutcomeName(Plan.Outcome), *GetNameSafe(By),
			Phase == EShipDockPhase::Latched ? TEXT("already latched") : (bDockHardDockRelatch ? TEXT("re-latching") : TTMShipDockLocal::DockControllerName(Sim.DockController)));
		return false;
	}

	DockAutoPlan = Plan;
	DockAutoPlan.Zone = TTMShipDockLocal::DockSanitizeZone(Plan.Zone);
	bDockAutoHasPlan = true;

	if (Phase == EShipDockPhase::BackIn)
	{
		SetDockController(EShipDockController::Auto, TEXT("AUTO takes the back-in"));
		BeginDockAutoAttempt();
	}
	else
	{
		// The approach, the turnaround, a bounce or a go-around: AUTO starts the attempt when that ends
		UE_LOG(LogShipNav, Log, TEXT("[Dock] AUTO attempt (%s) from %s waits for the end of the %s."), TTMShipDockLocal::DockOutcomeName(Plan.Outcome),
			*GetNameSafe(By), TTMShipDockLocal::DockPhaseName(Phase));
	}
	return true;
}

bool UShipNavComponent::RefuseBerth(AActor* By)
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Docking || Sim.DockPhase == EShipDockPhase::Latched)
	{
		return false;
	}
	UE_LOG(LogShipNav, Log, TEXT("[Dock] Berth refused (by %s): AUTO holds the ship %.0f m off."), *GetNameSafe(By), ActiveTuning.Docking.BackInStartRangeM);
	bDockRefused = true;
	bDockAutoHasPlan = false;
	bDockHardDockRelatch = false;
	// From the turnaround's end on (the back-in, a bounce, the go-around of the third wave-off) the refusal takes the
	// controls at once: nobody can take over and latch. A go-around still runs to 35 m first. Before that,
	// StartDockBackIn picks Refused. The tug is exempt (TOWED ships never miss, so are never refused by the strikes).
	const EShipDockPhase Phase = Sim.DockPhase;
	if ((Phase == EShipDockPhase::BackIn || Phase == EShipDockPhase::Bounce || Phase == EShipDockPhase::GoAround)
		&& Sim.DockController != EShipDockController::Tug)
	{
		SetDockController(EShipDockController::Refused, TEXT("berth refused"));
	}
	return true;
}

void UShipNavComponent::ForceDockLatch()
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Docking || Sim.DockPhase == EShipDockPhase::Latched || bDockRefused)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Dock] ForceDockLatch ignored (%s)."), Sim.Mode != EShipNavMode::Docking ? TEXT("not docking")
			: (Sim.DockPhase == EShipDockPhase::Latched ? TEXT("already latched") : TEXT("berth refused")));
		return;
	}
	UE_LOG(LogShipNav, Warning, TEXT("[Dock] ForceDockLatch: snapping to the collar from %s (range %.1f m, offset %.2f m)."),
		TTMShipDockLocal::DockPhaseName(Sim.DockPhase), DockRange, FVector2D(Sim.Lateral, Sim.Vertical).Size());
	bDockAutoHasPlan = false;
	bDockHardDockRelatch = false;
	Sim.Lateral = Sim.Vertical = 0.0f;
	Sim.bAutopilot = true;
	++Sim.SnapCount;
	DockLatch(GetServerNow());	// zeroes the range and the motion, writes the tail-first pose, fires OnDockLatched
	DockLatchStartOffset = FVector2D::ZeroVector;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the approach and the gate

void UShipNavComponent::StartDockingApproach()
{
	if (Sim.Mode == EShipNavMode::Parked || Sim.Mode == EShipNavMode::Docked)
	{
		DockAtOnce(TEXT("Arrival without a flight"));
		return;
	}

	const FShipNavTuning& T = ActiveTuning;
	const FShipDockingFlightTuning& D = T.Docking;
	const double Now = GetServerNow();
	LegInfo.bLegActive = false;

	// The throttle's low end becomes 0 (station-keeping): keep the speed the throttle asks for across the change, so the
	// ship doesn't lurch at Arrival
	if (Sim.Mode == EShipNavMode::Flight && ActiveTuning.MaxSpeedMs > KINDA_SMALL_NUMBER)
	{
		const float Target = FMath::Lerp(ActiveTuning.MinSpeedMs, ActiveTuning.MaxSpeedMs, Sim.Throttle);
		Sim.Throttle = FMath::Clamp(Target / ActiveTuning.MaxSpeedMs, 0.0f, 1.0f);
		if (Sim.bAutopilot)
		{
			Sim.ThrottleLever = Sim.Throttle;
		}
	}

	ResetDockingState();
	Sim.DockPhase = EShipDockPhase::Approach;	// before EnterMode, so AUTO is never forced on for a step
	EnterMode(EShipNavMode::Docking, TEXT("Arrival"));
	ShownDockPhase = EShipDockPhase::Approach;
	OnDockPhaseChanged.Broadcast(EShipDockPhase::Approach, EShipDockPhase::None);

	// The berth ApproachStartRangeM ahead (planned at Cruise start). Too close (overflown, a debug jump) or absurdly far: put
	// it ApproachStartRangeM ahead now (the destination jumps; logged)
	// AUTO (or the tug, or the timeout) must always be able to brake to the gate speed from the Arrival speed: if the berth
	// is closer than that (a fast manual arrival), it moves out
	const float Remaining = LegInfo.DockDistance - Sim.Distance;
	const float ArrivalSpeed = FMath::Max3(Sim.Speed, T.AutoCruiseSpeedMs, D.AutoGateSpeedMs);
	const float BrakeM = (ArrivalSpeed * ArrivalSpeed - D.AutoGateSpeedMs * D.AutoGateSpeedMs) / (2.0f * 0.8f * D.AutoApproachDecelMs2);
	const float NeededM = D.GateRangeM + BrakeM + 2.0f * ArrivalSpeed;
	if (Remaining < NeededM || Remaining > 4.0f * FMath::Max(D.ApproachStartRangeM, NeededM))
	{
		const float NewRemaining = FMath::Max(D.ApproachStartRangeM, NeededM);
		UE_LOG(LogShipNav, Warning, TEXT("[Dock] The berth was %.0f m ahead at Arrival (%.0f m/s needs %.0f m); moved to %.0f m ahead."),
			Remaining, Sim.Speed, NeededM, NewRemaining);
		LegInfo.DockDistance = Sim.Distance + NewRemaining;
	}

	DockArrivalStartTime = Now;
	DockStartOffset = FVector2D(Random.FRandRange(-D.StartOffsetMaxM, D.StartOffsetMaxM), Random.FRandRange(-D.StartOffsetMaxM, D.StartOffsetMaxM));
	const float DriftAngle = Random.FRandRange(0.0f, 2.0f * PI);
	DockDriftDir = FVector2D(FMath::Cos(DriftAngle), FMath::Sin(DriftAngle));

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (Damage && Damage->IsTowed() && !bAutoWanted)
	{
		bAutoWanted = true;
		UE_LOG(LogShipNav, Log, TEXT("[Dock] TOWED: the tug flies the approach."));
	}
	Sim.bAutopilot = bAutoWanted || IsAutoForcedNow();
	BroadcastAutopilotIfChanged();

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	UE_LOG(LogShipNav, Log, TEXT("[Dock] Approach: berth %.0f m ahead, gate at %.0f m off it (%.0f m wide), %.0f m/s, %s. Back-in start offset R %+.1f U %+.1f m, drift %.2f m/s^2 toward (%.2f, %.2f)."),
		LegInfo.DockDistance - Sim.Distance, D.GateRangeM, 2.0f * D.GateRadiusM, Sim.Speed, Sim.bAutopilot ? TEXT("AUTO flies it") : TEXT("the pilot flies it"),
		DockStartOffset.X, DockStartOffset.Y, D.DriftAccelMs2, DockDriftDir.X, DockDriftDir.Y);
}

float UShipNavComponent::ComputeDockApproachAutoAccelMs2() const
{
	const FShipNavTuning& T = ActiveTuning;
	const FShipDockingFlightTuning& D = T.Docking;

	// Cross the gate at AutoGateSpeedMs on a constant-deceleration profile (v^2 = vg^2 + 2 x 0.8 x decel x distance), at
	// most AUTO cruise speed before it. On the profile: its own deceleration (feed-forward) plus a 1/s correction toward
	// it, so the ship sits on the line instead of lagging it (the lag was what overspeeded the gate).
	const float ToGate = FMath::Max(0.0f, LegInfo.DockDistance - D.GateRangeM - Sim.Distance);
	const float Profile = 0.8f * D.AutoApproachDecelMs2;
	const float OnProfile = FMath::Sqrt(D.AutoGateSpeedMs * D.AutoGateSpeedMs + 2.0f * Profile * ToGate);
	const float Cruise = FMath::Max(T.AutoCruiseSpeedMs, D.AutoGateSpeedMs);
	const bool bBraking = OnProfile < Cruise;
	const float Wanted = bBraking ? OnProfile : Cruise;
	const float FeedForward = bBraking ? -Profile : 0.0f;
	return FMath::Clamp(FeedForward + (Wanted - Sim.Speed), -D.AutoApproachDecelMs2, D.AutoApproachDecelMs2);
}

float UShipNavComponent::ComputeDockApproachAutoThrottle() const
{
	// What the throttle lever shows while AUTO brakes (the speed model would give this acceleration where it can)
	const FShipNavTuning& T = ActiveTuning;
	const float TargetSpeed = Sim.Speed + ComputeDockApproachAutoAccelMs2() * T.SpeedResponseSeconds;
	return T.MaxSpeedMs > KINDA_SMALL_NUMBER ? FMath::Clamp(TargetSpeed / T.MaxSpeedMs, 0.0f, 1.0f) : 0.0f;
}

void UShipNavComponent::StepDockApproach(float Dt, double Now)
{
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;

	// TOWED: the tug flies it. Never reaching the gate: approach control (AUTO) flies the rest.
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (Damage && Damage->IsTowed() && !bAutoWanted)
	{
		bAutoWanted = true;
		UE_LOG(LogShipNav, Log, TEXT("[Dock] TOWED: the tug takes the approach."));
	}

	// Out of fuel in the approach (Jake's dome T1 playtest): the approach's speed floor is 0, so a dry ship coasted to a
	// stop 3.6 km short of the gate and the station waited for a turnaround that never came. A dry ship never gets stuck:
	// the depot's tug takes her (TUG HAS CONTROL, Gibby's PA), tows her to the gate on AUTO's approach profile (StepFlight
	// gives the tow thrust), and backs her in (StartDockBackIn keeps the tug). One fee line, never with the hull-zero tow
	// (that tow is billed already).
	if (IsShipFuelDry(Sim) && Sim.DockController != EShipDockController::Tug)
	{
		const bool bHullTow = Damage && Damage->IsTowed();
		UE_LOG(LogShipNav, Warning, TEXT("[Dock] OUT OF FUEL in the approach at %.1f m/s, %.0f m short of the gate: Gibby's tug tows her in (%s)."),
			Sim.Speed, FMath::Max(0.0f, LegInfo.DockDistance - D.GateRangeM - Sim.Distance),
			bHullTow ? TEXT("already TOWED, no fee") : *FString::Printf(TEXT("fee %d"), ActiveTuning.OutOfFuelTowFee));
		SetDockController(EShipDockController::Tug, TEXT("out of fuel: the depot's tug"));
		UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		if (Director && !bHullTow && ActiveTuning.OutOfFuelTowFee > 0)
		{
			Director->RecordFee(Director->GetCurrentPhase(), NSLOCTEXT("ShipNav", "FeeFuelTow", "Towed in: out of fuel"),
				ActiveTuning.OutOfFuelTowFee, EMissionFeeCategory::AirlockRecovery);	// V4: with the other tug lines
		}
	}
	if (Sim.DockController == EShipDockController::Tug && !bAutoWanted)
	{
		// Nobody switches the tow off
		bAutoWanted = true;
	}
	if (!bDockApproachTimedOut && Now - DockArrivalStartTime >= D.ApproachTimeoutSeconds)
	{
		bDockApproachTimedOut = true;
		if (!bAutoWanted)
		{
			bAutoWanted = true;
			UE_LOG(LogShipNav, Log, TEXT("[Dock] %.0f s and no gate: approach control (AUTO) flies the rest of the approach."), D.ApproachTimeoutSeconds);
			if (AActor* Owner = GetOwner())
			{
				Owner->ForceNetUpdate();
			}
		}
	}
	Sim.bAutopilot = bAutoWanted || IsAutoForcedNow();

	StepFlight(Dt, Now);

	Sim.DockClosingMs = static_cast<float>(Sim.GetRouteVelocity().X);
	Sim.DockStickRight = Sim.DockStickUp = Sim.DockLeverMs = 0.0f;
	Sim.bDockCough = false;

	if (Sim.Distance >= LegInfo.DockDistance - D.GateRangeM)
	{
		StartDockTurnaround(Now);
	}
}

void UShipNavComponent::StartDockTurnaround(double Now)
{
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	const FVector Velocity = Sim.GetRouteVelocity();
	const float GateSpeed = static_cast<float>(Velocity.Size());
	const float GateOffset = FVector2D(Sim.Lateral, Sim.Vertical).Size();
	const bool bOverspeed = GateSpeed > D.GateMaxSpeedMs + 0.25f;

	// Too fast at the gate: AUTO grabs it and brakes hard (things slide toward the nose)
	if (bOverspeed)
	{
		KickDockLoose(FVector(D.GateOverspeedKickCmS, 0.0f, 0.0f), 0.6f, TEXT("gate overspeed: AUTO brakes hard"));
	}

	// The turnaround leg: stop at the back-in start (BackInStartRangeM off the berth, at this mission's start offset) while
	// yawing tail-first. Never so fast that the curve overshoots the stop point toward the berth (3 x distance / time): a
	// faster ship has its speed taken off by the overspeed brake.
	const float EndDistance = LegInfo.DockDistance - D.BackInStartRangeM;
	const float Dist = FMath::Max(EndDistance - Sim.Distance, 1.0f);
	const float MaxStartSpeed = 2.9f * Dist / D.TurnaroundSeconds;
	DockLegStartTime = Now;
	DockLegSeconds = D.TurnaroundSeconds;
	DockLegStartPos = FVector(Sim.Distance, Sim.Lateral, Sim.Vertical);
	DockLegStartVel = FVector(FMath::Clamp(static_cast<float>(Velocity.X), 0.0f, MaxStartSpeed),
		FMath::Clamp(static_cast<float>(Velocity.Y), -2.0f, 2.0f), FMath::Clamp(static_cast<float>(Velocity.Z), -2.0f, 2.0f));
	DockLegEndPos = FVector(EndDistance, DockStartOffset.X, DockStartOffset.Y);
	DockLegStartAttitude = Sim.Attitude.GetNormalized();
	DockYawSign = FMath::Abs(DockLegStartAttitude.Yaw) > 1.0 ? FMath::Sign(static_cast<float>(DockLegStartAttitude.Yaw))
		: (Random.FRand() < 0.5f ? -1.0f : 1.0f);

	bAutoWanted = true;
	UE_LOG(LogShipNav, Log, TEXT("[Dock] Gate crossed at %.1f m/s (limit %.0f)%s, %.1f m off centre%s. Gibby's Patented Turnaround: %.0f s, turning %s."),
		GateSpeed, D.GateMaxSpeedMs, bOverspeed ? TEXT(": TOO FAST, AUTO braked hard") : TEXT(""), GateOffset,
		GateOffset > D.GateRadiusM ? TEXT(" (wide of the gate: AUTO lines it up)") : TEXT(""), D.TurnaroundSeconds,
		DockYawSign > 0.0f ? TEXT("right") : TEXT("left"));

	SetDockPhase(EShipDockPhase::Turnaround, bOverspeed ? TEXT("gate, too fast") : TEXT("gate"));
	Sim.bAutopilot = true;
	BroadcastAutopilotIfChanged();
}

void UShipNavComponent::StepDockTurnaround(double Now)
{
	using namespace TTMShipDockLocal;
	const float T = DockLegSeconds;
	const float S = FMath::Clamp(static_cast<float>((Now - DockLegStartTime) / T), 0.0f, 1.0f);

	FVector Velocity;
	float Vel = 0.0f;
	Sim.Distance = DockHermite(DockLegStartPos.X, DockLegStartVel.X, DockLegEndPos.X, 0.0f, T, S, Vel);
	Velocity.X = Vel;
	Sim.Lateral = DockHermite(DockLegStartPos.Y, DockLegStartVel.Y, DockLegEndPos.Y, 0.0f, T, S, Vel);
	Velocity.Y = Vel;
	Sim.Vertical = DockHermite(DockLegStartPos.Z, DockLegStartVel.Z, DockLegEndPos.Z, 0.0f, T, S, Vel);
	Velocity.Z = Vel;

	// Yaw round to tail-first, pitch and roll level out; smooth start and stop (the felt push stays calm: none is applied)
	const float K = FMath::SmoothStep(0.0f, 1.0f, S);
	const float DK = 6.0f * S * (1.0f - S) / T;
	const float StartYaw = static_cast<float>(DockLegStartAttitude.Yaw);
	const float EndYaw = DockedYawDeg * DockYawSign;
	const float Pitch = FMath::Lerp(static_cast<float>(DockLegStartAttitude.Pitch), 0.0f, K);
	const float Yaw = FMath::Lerp(StartYaw, EndYaw, K);
	const float Roll = FMath::Lerp(static_cast<float>(DockLegStartAttitude.Roll), 0.0f, K);
	Sim.Attitude = FRotator(Pitch, Yaw, Roll);
	Sim.YawRate = (EndYaw - StartYaw) * DK;
	Sim.PitchRate = -static_cast<float>(DockLegStartAttitude.Pitch) * DK;
	Sim.RollRate = -static_cast<float>(DockLegStartAttitude.Roll) * DK;
	Sim.Speed = static_cast<float>(FVector::DotProduct(Velocity, FRotator(Pitch, Yaw, 0.0f).Vector()));
	Sim.DockClosingMs = static_cast<float>(Velocity.X);
	Sim.Throttle = Sim.ThrottleLever = 0.0f;
	Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;
	Sim.bInLaneWall = false;

	if (S >= 1.0f)
	{
		StartDockBackIn(Now);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the back-in

void UShipNavComponent::StartDockBackIn(double Now)
{
	DockRange = FMath::Max(0.0f, LegInfo.DockDistance - Sim.Distance);
	DockOffVel = FVector2D::ZeroVector;
	Sim.DockClosingMs = 0.0f;
	DockInput = FShipDockInput();
	DockInputTime = -1.0;
	bDockLeverNeedsHold = false;

	// Who backs her in: the tug (TOWED), the refusal hold, a plan AUTO was handed early, the operator, or nobody (holding;
	// gameplay's 15 s countdown then hands it to AUTO)
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	EShipDockController Controller = EShipDockController::None;
	if (Damage && Damage->IsTowed())
	{
		Controller = EShipDockController::Tug;
		DockAutoPlan = FShipDockAutoPlan();
		bDockAutoHasPlan = true;
	}
	else if (bDockRefused)
	{
		Controller = EShipDockController::Refused;
	}
	else if (Sim.DockController == EShipDockController::Tug)
	{
		// The fuel tow (StepDockApproach): the tug that brought her to the gate backs her in, always clean
		DockAutoPlan = FShipDockAutoPlan();
		bDockAutoHasPlan = true;
		Controller = EShipDockController::Tug;
	}
	else if (bDockAutoHasPlan)
	{
		Controller = EShipDockController::Auto;
	}
	else if (DockOperatorPawn)
	{
		Controller = EShipDockController::Operator;
		DockInputTime = Now;
	}

	WriteDockPose();
	SetDockPhase(EShipDockPhase::BackIn, TEXT("turnaround done"));
	SetDockController(Controller, TEXT("the back-in starts"));
	if (Controller == EShipDockController::Auto || Controller == EShipDockController::Tug)
	{
		BeginDockAutoAttempt();
	}
}

void UShipNavComponent::BeginDockAutoAttempt()
{
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	DockAutoStartTime = GetServerNow();
	DockAutoWobblePhase = Random.FRandRange(0.0f, 2.0f * PI);
	bDockHardDockRelatch = false;

	// Where AUTO is really aiming at contact, so the DOCK camera shows the outcome it was handed
	FVector2D Aim = FVector2D::ZeroVector;
	if (Sim.DockController != EShipDockController::Tug)
	{
		switch (DockAutoPlan.Outcome)
		{
		case EShipDockAutoOutcome::HardDock:
			if (DockAutoPlan.Zone == EShipDamageZone::EngineBay)
			{
				// Off-centre but inside the engine bay's band (the tail plate meets the collar)
				const float Angle = Random.FRandRange(0.0f, 2.0f * PI);
				const float Off = FMath::Lerp(FMath::Min(D.CleanMaxOffsetM, D.EngineBayMaxOffsetM), D.EngineBayMaxOffsetM, 0.5f);
				Aim = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Off;
			}
			else
			{
				// The collar clips that pod: port is the operator's right (+X)
				const float Side = DockAutoPlan.Zone == EShipDamageZone::ThrusterLeft ? 1.0f : -1.0f;
				Aim = FVector2D(Side * (D.EngineBayMaxOffsetM + 0.4f), Random.FRandRange(-0.2f, 0.2f));
			}
			break;
		case EShipDockAutoOutcome::Miss:
			Aim = FVector2D((Random.FRand() < 0.5f ? -1.0f : 1.0f) * D.AutoMissOffsetM, Random.FRandRange(-0.5f, 0.5f));
			break;
		case EShipDockAutoOutcome::Clean:
		default:
			break;
		}
	}
	DockAutoAim = Aim;

	UE_LOG(LogShipNav, Log, TEXT("[Dock] %s attempt from %.1f m: %s%s, aiming R %+.2f U %+.2f m."),
		Sim.DockController == EShipDockController::Tug ? TEXT("Tug") : TEXT("AUTO"), DockRange,
		Sim.DockController == EShipDockController::Tug ? TEXT("clean (the tug never misses)") : TTMShipDockLocal::DockOutcomeName(DockAutoPlan.Outcome),
		DockAutoPlan.Outcome == EShipDockAutoOutcome::HardDock && Sim.DockController != EShipDockController::Tug
			? *FString::Printf(TEXT(" (%s on the %s)"), DockAutoPlan.Severity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"), TTMShipDockLocal::DockZoneName(DockAutoPlan.Zone))
			: TEXT(""),
		Aim.X, Aim.Y);
}

FShipDockInput UShipNavComponent::ComputeDockAutoInput(double Now) const
{
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	FShipDockInput Out;
	const FVector2D Offset(Sim.Lateral, Sim.Vertical);

	// Sideways: a PD toward Aim (desired speed from the error; the stick sets the acceleration toward it). A little
	// over-eager on purpose: it overshoots and corrects, AUTO's wobbly line
	auto SteerTo = [&](const FVector2D& Aim, float Gain)
	{
		const float MaxVel = 0.8f * D.MaxLateralSpeedMs;
		const FVector2D WantedVel((Aim.X - Offset.X) * Gain, (Aim.Y - Offset.Y) * Gain);
		const FVector2D ClampedVel(FMath::Clamp(static_cast<float>(WantedVel.X), -MaxVel, MaxVel), FMath::Clamp(static_cast<float>(WantedVel.Y), -MaxVel, MaxVel));
		const float StickPerMs = 1.0f / FMath::Max(0.6f * D.StickAccelMs2, 0.01f);
		Out.StickRight = FMath::Clamp(static_cast<float>(ClampedVel.X - DockOffVel.X) * StickPerMs, -1.0f, 1.0f);
		Out.StickUp = FMath::Clamp(static_cast<float>(ClampedVel.Y - DockOffVel.Y) * StickPerMs, -1.0f, 1.0f);
	};

	// The refusal hold backs out to the start and holds there; AUTO with no plan (after a go-around) holds where it is
	if (Sim.DockController == EShipDockController::Refused || !bDockAutoHasPlan)
	{
		if (Sim.DockController == EShipDockController::Refused)
		{
			Out.LeverMs = FMath::Clamp((DockRange - D.BackInStartRangeM) * 0.25f, D.LeverMinMs, 1.0f);
			SteerTo(DockStartOffset, 0.3f);
		}
		else
		{
			Out.LeverMs = 0.0f;
			SteerTo(Offset, 0.0f);
		}
		return Out;
	}

	// The hard dock's re-latch: straight back in, slowly, no correction (the latches catch on the rebound)
	if (bDockHardDockRelatch)
	{
		Out.LeverMs = D.HardDockRelatchMs;
		SteerTo(Offset, 0.0f);
		return Out;
	}

	// Closing speed by range, read one lag ahead (the closing speed follows the lever about ClosingResponseSeconds late)
	const bool bTug = Sim.DockController == EShipDockController::Tug;
	float Final = D.AutoCleanContactMs;
	if (!bTug && DockAutoPlan.Outcome == EShipDockAutoOutcome::HardDock)
	{
		Final = DockAutoPlan.Severity == EShipHitSeverity::Heavy ? D.AutoHeavyBumpContactMs : D.AutoLightBumpContactMs;
	}
	else if (!bTug && DockAutoPlan.Outcome == EShipDockAutoOutcome::Miss)
	{
		Final = 0.7f * D.AutoFarClosingMs;
	}
	const float Predicted = DockRange - Sim.DockClosingMs * D.ClosingResponseSeconds;
	const float Far = FMath::Clamp((Predicted - 1.0f) / D.AutoSlowRangeM, 0.0f, 1.0f);
	Out.LeverMs = FMath::Clamp(FMath::Lerp(Final, D.AutoFarClosingMs, Far), D.LeverMinMs, D.LeverMaxMs);

	// Sideways: the aim plus a weave that dies away as it closes (the tug flies straight)
	FVector2D Aim = DockAutoAim;
	if (!bTug)
	{
		const float Fade = FMath::Clamp(DockRange / D.BackInStartRangeM, 0.0f, 1.0f);
		const float Time = static_cast<float>(Now - DockAutoStartTime);
		Aim += FVector2D(FMath::Sin(DockAutoWobblePhase + 0.7f * Time), 0.5f * FMath::Sin(1.3f * DockAutoWobblePhase + 0.5f * Time)) * (D.AutoWobbleM * Fade);
	}
	SteerTo(Aim, bTug ? 0.35f : 0.45f);
	return Out;
}

void UShipNavComponent::StepDockBackIn(float Dt, double Now)
{
	using namespace TTMShipDockLocal;
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);

	// TOWED during the back-in: the tug takes it (not mid re-latch: that latches anyway)
	if (Damage && Damage->IsTowed() && Sim.DockController != EShipDockController::Tug && !bDockHardDockRelatch)
	{
		DockAutoPlan = FShipDockAutoPlan();
		bDockAutoHasPlan = true;
		SetDockController(EShipDockController::Tug, TEXT("TOWED"));
		BeginDockAutoAttempt();
	}

	// Who commands this step
	FShipDockInput Command;
	bool bHold = false;
	switch (Sim.DockController)
	{
	case EShipDockController::Operator:
	{
		Command = DockInput;
		const bool bFresh = bDockDebugInputHeld || (DockInputTime >= 0.0 && Now - DockInputTime <= DockInputStaleSeconds);
		if (!bFresh)
		{
			// Hands off the stick (lost packets, a frozen client); the lever stays where it was
			Command.StickRight = Command.StickUp = 0.0f;
		}
		if (bDockLeverNeedsHold)
		{
			Command.LeverMs = 0.0f;
		}
		break;
	}
	case EShipDockController::Auto:
	case EShipDockController::Tug:
	case EShipDockController::Refused:
		Command = ComputeDockAutoInput(Now);
		bHold = Sim.DockController == EShipDockController::Refused || !bDockAutoHasPlan;
		break;
	case EShipDockController::None:
	default:
		bHold = true;
		break;
	}
	Command.LeverMs = FMath::Clamp(Command.LeverMs, D.LeverMinMs, D.LeverMaxMs);
	const bool bTug = Sim.DockController == EShipDockController::Tug;

	// F7D.6: a dented or broken pod drifts the ship toward its side and weakens the stick's push away from it (that pod's
	// RCS is gone); a holed engine bay makes the RCS cough (the stick drops out in blips). The tug's own engines do the
	// work; a hold only damps.
	FVector2D Drift = FVector2D::ZeroVector;
	FVector2D Stick(Command.StickRight, Command.StickUp);
	bool bCough = false;
	if (!bTug)
	{
		const float PortLoss = DockPodLoss(Damage, EShipDamageZone::ThrusterLeft, D.DentedPodShare);
		const float StarboardLoss = DockPodLoss(Damage, EShipDamageZone::ThrusterRight, D.DentedPodShare);
		if (!bHold)
		{
			Drift = DockDriftDir * D.DriftAccelMs2 + FVector2D((PortLoss - StarboardLoss) * D.BrokenPodDriftMs2, 0.0f);
		}
		// Pushing toward starboard (-X) needs the port pod, toward port (+X) the starboard one
		const float Loss = Stick.X < 0.0f ? PortLoss : StarboardLoss;
		Stick.X *= 1.0f - Loss * (1.0f - D.BrokenPodStickScale);

		const bool bEngineBayHoled = Damage && Damage->GetZoneState(EShipDamageZone::EngineBay).State == EShipZoneState::Holed;
		if (bEngineBayHoled && !bHold)
		{
			if (Now >= DockCoughNextRoll)
			{
				DockCoughNextRoll = Now + D.CoughBlipSeconds;
				if (Random.FRand() < D.CoughShare)
				{
					DockCoughUntil = Now + D.CoughBlipSeconds;
				}
			}
			bCough = Now < DockCoughUntil;
		}
	}
	if (bCough)
	{
		Stick = FVector2D::ZeroVector;
	}

	// Sideways: the stick accelerates (heavy, up to MaxLateralSpeedMs); let go and it damps slowly (a hold damps fast)
	DockOffVel += (Stick * D.StickAccelMs2 + Drift) * Dt;
	const float Damp = FMath::Exp(-Dt / (bHold ? D.HoldDampingSeconds : D.LateralDampingSeconds));
	if (FMath::Abs(Stick.X) < 0.05f)
	{
		DockOffVel.X *= Damp;
	}
	if (FMath::Abs(Stick.Y) < 0.05f)
	{
		DockOffVel.Y *= Damp;
	}
	DockOffVel.X = FMath::Clamp(static_cast<float>(DockOffVel.X), -D.MaxLateralSpeedMs, D.MaxLateralSpeedMs);
	DockOffVel.Y = FMath::Clamp(static_cast<float>(DockOffVel.Y), -D.MaxLateralSpeedMs, D.MaxLateralSpeedMs);
	Sim.Lateral = FMath::Clamp(Sim.Lateral + static_cast<float>(DockOffVel.X) * Dt, -DockMaxOffsetM, DockMaxOffsetM);
	Sim.Vertical = FMath::Clamp(Sim.Vertical + static_cast<float>(DockOffVel.Y) * Dt, -DockMaxOffsetM, DockMaxOffsetM);

	// Closing: follows the lever about ClosingResponseSeconds late (the weak RCS; it hides the ping)
	Sim.DockClosingMs += (Command.LeverMs - Sim.DockClosingMs) * DockApproachExp(Dt, D.ClosingResponseSeconds);
	DockRange -= Sim.DockClosingMs * Dt;
	const float MaxRange = D.BackInStartRangeM + DockMaxExtraRangeM;
	if (DockRange > MaxRange)
	{
		DockRange = MaxRange;
		Sim.DockClosingMs = FMath::Max(Sim.DockClosingMs, 0.0f);
	}

	// The panel shows what was asked (a coughing stick still moves; nothing happens)
	Sim.DockStickRight = Command.StickRight;
	Sim.DockStickUp = Command.StickUp;
	Sim.DockLeverMs = Command.LeverMs;
	Sim.bDockCough = bCough;

	if (DockRange <= 0.0f)
	{
		DockRange = 0.0f;
		if (bDockHardDockRelatch)
		{
			DockLatch(Now);
		}
		else if (Sim.DockClosingMs > 0.0f)
		{
			DockContact(Now);
		}
		else
		{
			WriteDockPose();
		}
		return;
	}

	// AUTO's miss: the depot waves it off before it reaches the collar
	if (Sim.DockController == EShipDockController::Auto && bDockAutoHasPlan && DockAutoPlan.Outcome == EShipDockAutoOutcome::Miss
		&& DockRange <= D.WaveOffRangeM)
	{
		DockWaveOff(Now);
		return;
	}

	WriteDockPose();
}

void UShipNavComponent::WriteDockPose()
{
	// Tail-first on the berth axis: range back from the docked pivot, offsets in the operator frame (= route right / up
	// when the nose points back down the route). Speed is along the nose, so backing in is negative.
	Sim.Distance = LegInfo.DockDistance - DockRange;
	Sim.Attitude = FRotator(0.0f, TTMShipDockLocal::DockedYawDeg * DockYawSign, 0.0f);
	Sim.PitchRate = Sim.YawRate = Sim.RollRate = 0.0f;
	Sim.Speed = -Sim.DockClosingMs;
	Sim.DockLatVelMs = static_cast<float>(DockOffVel.X);
	Sim.DockVertVelMs = static_cast<float>(DockOffVel.Y);
	Sim.Throttle = Sim.ThrottleLever = 0.0f;
	Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;
	Sim.bInLaneWall = false;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: contact, bump, latch, wave-off

void UShipNavComponent::DockContact(double Now)
{
	using namespace TTMShipDockLocal;
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	const float Closing = FMath::Max(Sim.DockClosingMs, 0.0f);
	const FVector2D Offset(Sim.Lateral, Sim.Vertical);
	const float OffsetM = Offset.Size();

	// What the collar reads from the motion (F7D.5)
	const bool bNaturalClean = Closing <= D.CleanMaxClosingMs + 1.e-3f && OffsetM <= D.CleanMaxOffsetM + 1.e-3f;
	const EShipHitSeverity NaturalSeverity = Closing > D.HeavyMinClosingMs ? EShipHitSeverity::Heavy : EShipHitSeverity::Light;
	const EShipDamageZone NaturalZone = OffsetM <= D.EngineBayMaxOffsetM ? EShipDamageZone::EngineBay
		: (Offset.X >= 0.0f ? EShipDamageZone::ThrusterLeft : EShipDamageZone::ThrusterRight);

	// AUTO (and the tug) get the outcome they were handed, whatever the sim drifted to (logged if it differs)
	const bool bAutoFlown = (Sim.DockController == EShipDockController::Auto || Sim.DockController == EShipDockController::Tug) && bDockAutoHasPlan;
	EShipDockContactResult Result = bNaturalClean ? EShipDockContactResult::Clean : EShipDockContactResult::Bump;
	EShipHitSeverity Severity = NaturalSeverity;
	EShipDamageZone Zone = NaturalZone;
	if (bAutoFlown)
	{
		if (Sim.DockController == EShipDockController::Tug || DockAutoPlan.Outcome == EShipDockAutoOutcome::Clean)
		{
			Result = EShipDockContactResult::Clean;
		}
		else if (DockAutoPlan.Outcome == EShipDockAutoOutcome::HardDock)
		{
			Result = EShipDockContactResult::HardDock;
			Severity = DockAutoPlan.Severity;
			Zone = DockAutoPlan.Zone;
		}
		const bool bMatches = (Result == EShipDockContactResult::Clean) == bNaturalClean
			&& (Result == EShipDockContactResult::Clean || (Severity == NaturalSeverity && Zone == NaturalZone));
		if (!bMatches)
		{
			UE_LOG(LogShipNav, Log, TEXT("[Dock] AUTO flew a %s; the collar alone would have read %s (%s, %s)."), DockResultName(Result),
				bNaturalClean ? TEXT("clean") : TEXT("a bump"), NaturalSeverity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"), DockZoneName(NaturalZone));
		}
	}

	LastDockContact.Result = Result;
	LastDockContact.ClosingSpeedMs = Closing;
	LastDockContact.OffsetM = Offset;
	LastDockContact.Severity = Severity;
	LastDockContact.Zone = Zone;
	LastDockContact.bByAuto = bAutoFlown;
	LastDockContact.Serial = static_cast<uint8>(LastDockContact.Serial == 255 ? 1 : LastDockContact.Serial + 1);
	ShownDockContactSerial = LastDockContact.Serial;

	UE_LOG(LogShipNav, Log, TEXT("[Dock] CONTACT by %s: %s at %.2f m/s, %.2f m off (R %+.2f U %+.2f)%s."),
		bAutoFlown ? (Sim.DockController == EShipDockController::Tug ? TEXT("the tug") : TEXT("AUTO")) : *DockPawnName(DockOperatorPawn),
		DockResultName(Result), Closing, OffsetM, Offset.X, Offset.Y,
		Result == EShipDockContactResult::Clean ? TEXT("") : *FString::Printf(TEXT(": %s hit on the %s"),
			Severity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"), DockZoneName(Zone)));

	if (Result == EShipDockContactResult::Clean)
	{
		OnDockContact.Broadcast(LastDockContact);
		DockLatch(Now);
	}
	else
	{
		DockBump(Result, Severity, Zone, Now);
		OnDockContact.Broadcast(LastDockContact);
	}
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShipNavComponent::DockBump(EShipDockContactResult Result, EShipHitSeverity Severity, EShipDamageZone Zone, double Now)
{
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	const bool bHeavy = Severity == EShipHitSeverity::Heavy;

	// The hit (the fire roll is ApplyHit's), then every loose body keeps going aft into the stop: toward the rear door
	if (UShipDamageComponent* Damage = UShipDamageComponent::Get(this))
	{
		const EShipZoneState After = Damage->ApplyHit(Zone, Severity, FName(TEXT("Docking")));
		UE_LOG(LogShipNav, Log, TEXT("[Dock] Bump: ApplyHit(%s, %s, Docking) -> state %d."), TTMShipDockLocal::DockZoneName(Zone),
			bHeavy ? TEXT("Heavy") : TEXT("Light"), static_cast<int32>(After));
	}
	KickDockLoose(FVector(-(bHeavy ? D.BumpKickHeavyCmS : D.BumpKickLightCmS), 0.0f, 0.0f),
		bHeavy ? D.BumpCameraJoltHeavy : D.BumpCameraJoltLight, Result == EShipDockContactResult::HardDock ? TEXT("AUTO hard dock") : TEXT("docking bump"));

	// The bounce: spring back out (a hard dock only a little, then AUTO re-latches); the offsets stay
	const bool bHardDock = Result == EShipDockContactResult::HardDock;
	const float Back = bHardDock ? D.HardDockReboundM : D.BounceRangeM;
	const float Seconds = bHardDock ? D.HardDockReboundSeconds : D.BounceSeconds;
	const float EndRange = FMath::Min(DockRange + Back, D.BackInStartRangeM + TTMShipDockLocal::DockMaxExtraRangeM);
	DockLegStartVel = FVector(1.5f * (EndRange - DockRange) / Seconds, 0.0f, 0.0f);
	DockOffVel = FVector2D::ZeroVector;
	StartDockScriptedLeg(Seconds, FVector(EndRange, Sim.Lateral, Sim.Vertical), Now);

	if (bHardDock)
	{
		bDockHardDockRelatch = true;
	}
	else
	{
		// Control comes back with the lever at HOLD; the operator's lever only counts again once it is back at HOLD
		bDockLeverNeedsHold = true;
		DockInput.LeverMs = 0.0f;
	}
	SetDockPhase(EShipDockPhase::Bounce, bHardDock ? TEXT("hard dock") : TEXT("bump"));
}

void UShipNavComponent::StartDockScriptedLeg(float Seconds, const FVector& EndRangeOffsets, double Now)
{
	// DockLegStartVel is set by the caller (X = the range's rate, + = backing out)
	DockLegStartTime = Now;
	DockLegSeconds = FMath::Max(Seconds, 0.1f);
	DockLegStartPos = FVector(DockRange, Sim.Lateral, Sim.Vertical);
	DockLegEndPos = EndRangeOffsets;
}

void UShipNavComponent::StepDockScripted(double Now)
{
	using namespace TTMShipDockLocal;
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	const float T = DockLegSeconds;
	const float S = FMath::Clamp(static_cast<float>((Now - DockLegStartTime) / T), 0.0f, 1.0f);

	float RangeRate = 0.0f;
	float LateralRate = 0.0f;
	float VerticalRate = 0.0f;
	DockRange = FMath::Max(DockHermite(DockLegStartPos.X, DockLegStartVel.X, DockLegEndPos.X, 0.0f, T, S, RangeRate), 0.0f);
	Sim.Lateral = DockHermite(DockLegStartPos.Y, DockLegStartVel.Y, DockLegEndPos.Y, 0.0f, T, S, LateralRate);
	Sim.Vertical = DockHermite(DockLegStartPos.Z, DockLegStartVel.Z, DockLegEndPos.Z, 0.0f, T, S, VerticalRate);
	Sim.DockClosingMs = -RangeRate;
	DockOffVel = FVector2D(LateralRate, VerticalRate);

	// The panel: the bounce shows HOLD; the go-around AUTO's lever pulled to OUT
	Sim.DockStickRight = Sim.DockStickUp = 0.0f;
	Sim.DockLeverMs = Sim.DockPhase == EShipDockPhase::GoAround ? FMath::Clamp(-RangeRate, D.LeverMinMs, 0.0f) : 0.0f;
	Sim.bDockCough = false;
	WriteDockPose();

	if (S < 1.0f)
	{
		return;
	}

	DockOffVel = FVector2D::ZeroVector;
	Sim.DockClosingMs = 0.0f;
	if (Sim.DockPhase == EShipDockPhase::GoAround)
	{
		FinishDockGoAround(Now);
		return;
	}

	// The bounce is over: back to the back-in (the re-latch, the same controller, or AUTO with a plan handed meanwhile)
	SetDockPhase(EShipDockPhase::BackIn, bDockHardDockRelatch ? TEXT("rebound over: AUTO shoves back in") : TEXT("bounce over"));
	if (!bDockHardDockRelatch && bDockAutoHasPlan && Sim.DockController != EShipDockController::Auto && Sim.DockController != EShipDockController::Tug)
	{
		SetDockController(EShipDockController::Auto, TEXT("AUTO's plan after the bounce"));
		BeginDockAutoAttempt();
	}
}

void UShipNavComponent::FinishDockGoAround(double Now)
{
	SetDockPhase(EShipDockPhase::BackIn, TEXT("go-around done"));
	if (bDockRefused)
	{
		SetDockController(EShipDockController::Refused, TEXT("berth refused"));
	}
	else if (bDockAutoHasPlan)
	{
		SetDockController(EShipDockController::Auto, TEXT("the next attempt"));
		BeginDockAutoAttempt();
	}
	else
	{
		// AUTO holds at the start; gameplay rolls the next attempt
		SetDockController(EShipDockController::Auto, TEXT("go-around done, waiting for the next roll"));
		UE_LOG(LogShipNav, Log, TEXT("[Dock] AUTO ready for its next attempt (OnDockAutoReady)."));
		OnDockAutoReady.Broadcast();
	}
}

void UShipNavComponent::DockLatch(double Now)
{
	DockRange = 0.0f;
	Sim.DockClosingMs = 0.0f;
	DockOffVel = FVector2D::ZeroVector;
	DockLatchStartOffset = FVector2D(Sim.Lateral, Sim.Vertical);
	DockLatchTime = Now;
	bDockHardDockRelatch = false;
	bDockAutoHasPlan = false;
	bDockLeverNeedsHold = false;
	Sim.DockStickRight = Sim.DockStickUp = Sim.DockLeverMs = 0.0f;
	Sim.bDockCough = false;
	WriteDockPose();
	UE_LOG(LogShipNav, Log, TEXT("[Dock] LATCHED %.2f s after the Arrival started (%.2f m off; the latches pull it in)."),
		Now - DockArrivalStartTime, DockLatchStartOffset.Size());
	SetDockPhase(EShipDockPhase::Latched, TEXT("latches caught"));
}

void UShipNavComponent::StepDockLatched(double Now)
{
	const float K = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(static_cast<float>((Now - DockLatchTime) / ActiveTuning.Docking.LatchPullSeconds), 0.0f, 1.0f));
	Sim.Lateral = static_cast<float>(DockLatchStartOffset.X) * (1.0f - K);
	Sim.Vertical = static_cast<float>(DockLatchStartOffset.Y) * (1.0f - K);
	DockRange = 0.0f;
	Sim.DockClosingMs = 0.0f;
	WriteDockPose();
}

void UShipNavComponent::DockWaveOff(double Now)
{
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	UE_LOG(LogShipNav, Log, TEXT("[Dock] WAVE-OFF at %.1f m, %.2f m off: \"Gopher shuttle, wave off, go around\". Go-around %.0f s."),
		DockRange, FVector2D(Sim.Lateral, Sim.Vertical).Size(), D.GoAroundSeconds);

	// The brake (Decided by Claude, 18 Dec 2026: a ship backing in that brakes throws loose things toward the rear door;
	// WaveOffKickCmS is negative by default, + would kick toward the nose)
	KickDockLoose(FVector(D.WaveOffKickCmS, 0.0f, 0.0f), 0.4f, TEXT("wave-off brake"));

	bDockAutoHasPlan = false;
	DockLegStartVel = FVector(-Sim.DockClosingMs, DockOffVel.X, DockOffVel.Y);
	const FVector2D Retry(Random.FRandRange(-0.5f, 0.5f) * D.StartOffsetMaxM, Random.FRandRange(-0.5f, 0.5f) * D.StartOffsetMaxM);
	StartDockScriptedLeg(D.GoAroundSeconds, FVector(D.BackInStartRangeM, Retry.X, Retry.Y), Now);
	SetDockPhase(EShipDockPhase::GoAround, TEXT("wave-off"));
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the step

void UShipNavComponent::StepDocking(float Dt, double Now)
{
	switch (Sim.DockPhase)
	{
	case EShipDockPhase::None:
	case EShipDockPhase::Approach:
		if (Sim.DockPhase == EShipDockPhase::None)
		{
			SetDockPhase(EShipDockPhase::Approach, TEXT("docking without a phase"));
		}
		StepDockApproach(Dt, Now);
		break;
	case EShipDockPhase::Turnaround:
		StepDockTurnaround(Now);
		break;
	case EShipDockPhase::BackIn:
		StepDockBackIn(Dt, Now);
		break;
	case EShipDockPhase::Bounce:
	case EShipDockPhase::GoAround:
		StepDockScripted(Now);
		break;
	case EShipDockPhase::Latched:
	default:
		StepDockLatched(Now);
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Debug

bool UShipNavComponent::DebugJumpToGate()
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Docking)
	{
		return false;
	}
	const FShipDockingFlightTuning& D = ActiveTuning.Docking;
	ResetDockingState();
	Sim.DockPhase = EShipDockPhase::Approach;
	ShownDockPhase = EShipDockPhase::Approach;
	OnDockPhaseChanged.Broadcast(EShipDockPhase::Approach, EShipDockPhase::None);
	Sim.Distance = LegInfo.DockDistance - D.GateRangeM - 150.0f;
	Sim.Lateral = Sim.Vertical = 0.0f;
	Sim.Attitude = FRotator::ZeroRotator;
	Sim.PitchRate = Sim.YawRate = Sim.RollRate = 0.0f;
	Sim.Speed = 12.0f;
	Sim.Throttle = Sim.ThrottleLever = FMath::Clamp(12.0f / FMath::Max(ActiveTuning.MaxSpeedMs, 1.0f), 0.0f, 1.0f);
	++Sim.SnapCount;
	DockArrivalStartTime = GetServerNow();
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	UE_LOG(LogShipNav, Log, TEXT("[Dock] Debug: 150 m short of the gate at 12 m/s."));
	return true;
}

bool UShipNavComponent::DebugForceBump(EShipHitSeverity Severity, int32 Side)
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Docking || Sim.DockPhase != EShipDockPhase::BackIn || bDockHardDockRelatch)
	{
		return false;
	}
	const EShipDamageZone Zone = Side > 0 ? EShipDamageZone::ThrusterLeft : (Side < 0 ? EShipDamageZone::ThrusterRight : EShipDamageZone::EngineBay);
	LastDockContact.Result = EShipDockContactResult::Bump;
	LastDockContact.ClosingSpeedMs = FMath::Max(Sim.DockClosingMs, 0.0f);
	LastDockContact.OffsetM = FVector2D(Sim.Lateral, Sim.Vertical);
	LastDockContact.Severity = Severity;
	LastDockContact.Zone = Zone;
	LastDockContact.bByAuto = false;
	LastDockContact.Serial = static_cast<uint8>(LastDockContact.Serial == 255 ? 1 : LastDockContact.Serial + 1);
	ShownDockContactSerial = LastDockContact.Serial;
	UE_LOG(LogShipNav, Log, TEXT("[Dock] Debug bump: %s on the %s at %.1f m."), Severity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"),
		TTMShipDockLocal::DockZoneName(Zone), DockRange);
	DockBump(EShipDockContactResult::Bump, Severity, Zone, GetServerNow());
	OnDockContact.Broadcast(LastDockContact);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	return true;
}

bool UShipNavComponent::DebugSetDockOffset(float RightM, float UpM)
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Docking || Sim.DockPhase != EShipDockPhase::BackIn)
	{
		return false;
	}
	Sim.Lateral = FMath::Clamp(RightM, -TTMShipDockLocal::DockMaxOffsetM, TTMShipDockLocal::DockMaxOffsetM);
	Sim.Vertical = FMath::Clamp(UpM, -TTMShipDockLocal::DockMaxOffsetM, TTMShipDockLocal::DockMaxOffsetM);
	DockOffVel = FVector2D::ZeroVector;
	++Sim.SnapCount;
	WriteDockPose();
	return true;
}

bool UShipNavComponent::DebugHoldDockInput(bool bHold, const FShipDockInput& Input)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	bDockDebugInputHeld = bHold;
	if (bHold)
	{
		DockInput = Input;
		DockInput.Sanitize();
		DockInputTime = GetServerNow();
		if (bDockLeverNeedsHold && FMath::Abs(DockInput.LeverMs) <= ActiveTuning.Docking.LeverStepMs * 0.5f)
		{
			bDockLeverNeedsHold = false;
		}
	}
	return true;
}

FString UShipNavComponent::BuildDockSummary() const
{
	const EShipDockPhase Phase = GetDockPhase();
	if (Phase == EShipDockPhase::Approach)
	{
		return FString::Printf(TEXT("approach, gate in %.0f m"), GetDistanceToGateM());
	}
	return FString::Printf(TEXT("%s, %s | range %.1f m closing %.2f m/s off R %+.2f U %+.2f m | stick %+.2f %+.2f lever %+.2f%s"),
		TTMShipDockLocal::DockPhaseName(Phase), TTMShipDockLocal::DockControllerName(GetDockController()),
		GetDockRangeM(), GetDockClosingSpeedMs(), RenderState.Lateral, RenderState.Vertical,
		RenderState.DockStickRight, RenderState.DockStickUp, RenderState.DockLeverMs, IsDockRcsCoughing() ? TEXT(" COUGH") : TEXT(""));
}

void UShipNavComponent::GetDockDebugLines(TArray<FString>& OutLines) const
{
	if (RenderState.Mode != EShipNavMode::Docking && LastDockContact.Serial == 0 && !DockOperatorPawn)
	{
		return;
	}
	OutLines.Add(FString::Printf(TEXT("  Dock: %s | operator %s (predicted %.2f s ahead here) | last contact #%d %s %.2f m/s %.2f m off%s"),
		RenderState.Mode == EShipNavMode::Docking ? *BuildDockSummary() : TEXT("not docking"),
		*TTMShipDockLocal::DockPawnName(DockOperatorPawn), DockPredictionLeadSeconds, LastDockContact.Serial,
		TTMShipDockLocal::DockResultName(LastDockContact.Result), LastDockContact.ClosingSpeedMs, LastDockContact.OffsetM.Size(),
		LastDockContact.bByAuto ? TEXT(" (AUTO)") : TEXT("")));
	if (HasServerAuthority() && Sim.Mode == EShipNavMode::Docking)
	{
		OutLines.Add(FString::Printf(TEXT("  Dock server: plan %s%s | relatch %s | refused %s | lever needs HOLD %s | drift (%.2f, %.2f) | start offset (%.1f, %.1f) | approach %.0f s%s"),
			bDockAutoHasPlan ? TTMShipDockLocal::DockOutcomeName(DockAutoPlan.Outcome) : TEXT("none"),
			bDockAutoHasPlan && DockAutoPlan.Outcome == EShipDockAutoOutcome::HardDock
				? *FString::Printf(TEXT(" (%s, %s)"), DockAutoPlan.Severity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"), TTMShipDockLocal::DockZoneName(DockAutoPlan.Zone)) : TEXT(""),
			bDockHardDockRelatch ? TEXT("yes") : TEXT("no"), bDockRefused ? TEXT("yes") : TEXT("no"), bDockLeverNeedsHold ? TEXT("yes") : TEXT("no"),
			DockDriftDir.X, DockDriftDir.Y, DockStartOffset.X, DockStartOffset.Y, GetServerNow() - DockArrivalStartTime,
			bDockApproachTimedOut ? TEXT(" (timed out: approach control)") : TEXT("")));
	}
}

#if !UE_BUILD_SHIPPING
namespace TTMShipDockLocal
{
	/** Server console (listen-server host or the PIE server world): `ttm.Dock <command>`, for testing the physics half
	 *  without gameplay's station. Commands: status | gate | operator <player index>|off | input <right> <up> <lever>|off |
	 *  auto clean|miss|bump [heavy] [port|starboard|centre] | refuse | bump [heavy] [port|starboard|centre] |
	 *  offset <right> <up>. */
	void DockConsoleCommand(const TArray<FString>& Args, UWorld* World)
	{
		UShipNavComponent* Nav = World ? UShipNavComponent::Get(World) : nullptr;
		if (!Nav || !World->GetGameState() || !World->GetGameState()->HasAuthority())
		{
			UE_LOG(LogShipNav, Warning, TEXT("[Dock] ttm.Dock: run it on the server (the listen-server host)."));
			return;
		}
		const FString Command = Args.Num() > 0 ? Args[0].ToLower() : TEXT("status");
		auto HasWord = [&Args](const TCHAR* Word)
		{
			for (int32 Index = 1; Index < Args.Num(); ++Index)
			{
				if (Args[Index].Equals(Word, ESearchCase::IgnoreCase))
				{
					return true;
				}
			}
			return false;
		};
		auto ArgFloat = [&Args](int32 Index) { return Args.IsValidIndex(Index) ? FCString::Atof(*Args[Index]) : 0.0f; };
		const int32 Side = HasWord(TEXT("port")) || HasWord(TEXT("left")) ? 1 : (HasWord(TEXT("starboard")) || HasWord(TEXT("right")) ? -1 : 0);
		const EShipHitSeverity Severity = HasWord(TEXT("heavy")) ? EShipHitSeverity::Heavy : EShipHitSeverity::Light;

		bool bDone = true;
		if (Command == TEXT("gate"))
		{
			bDone = Nav->DebugJumpToGate();
		}
		else if (Command == TEXT("operator"))
		{
			if (Args.IsValidIndex(1) && Args[1].Equals(TEXT("off"), ESearchCase::IgnoreCase))
			{
				Nav->ClearDockOperator(nullptr);
			}
			else
			{
				const int32 Index = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0;
				const TArray<TObjectPtr<APlayerState>>& Players = World->GetGameState()->PlayerArray;
				APawn* Pawn = Players.IsValidIndex(Index) && Players[Index] ? Players[Index]->GetPawn() : nullptr;
				bDone = Nav->SetDockOperator(Pawn);
			}
		}
		else if (Command == TEXT("input"))
		{
			FShipDockInput Input;
			const bool bHold = !(Args.IsValidIndex(1) && Args[1].Equals(TEXT("off"), ESearchCase::IgnoreCase));
			Input.StickRight = ArgFloat(1);
			Input.StickUp = ArgFloat(2);
			Input.LeverMs = ArgFloat(3);
			bDone = Nav->DebugHoldDockInput(bHold, Input);
		}
		else if (Command == TEXT("auto"))
		{
			FShipDockAutoPlan Plan;
			const FString Word = Args.IsValidIndex(1) ? Args[1].ToLower() : TEXT("clean");
			Plan.Outcome = Word == TEXT("miss") ? EShipDockAutoOutcome::Miss : (Word == TEXT("bump") || Word == TEXT("hard") ? EShipDockAutoOutcome::HardDock : EShipDockAutoOutcome::Clean);
			Plan.Severity = Severity;
			Plan.Zone = Side > 0 ? EShipDamageZone::ThrusterLeft : (Side < 0 ? EShipDamageZone::ThrusterRight : EShipDamageZone::EngineBay);
			bDone = Nav->StartAutoDocking(Plan, nullptr);
		}
		else if (Command == TEXT("refuse"))
		{
			bDone = Nav->RefuseBerth(nullptr);
		}
		else if (Command == TEXT("bump"))
		{
			bDone = Nav->DebugForceBump(Severity, Side);
		}
		else if (Command == TEXT("offset"))
		{
			bDone = Nav->DebugSetDockOffset(ArgFloat(1), ArgFloat(2));
		}

		TArray<FString> Lines;
		Nav->GetDebugLines(Lines);
		UE_LOG(LogShipNav, Log, TEXT("[Dock] ttm.Dock %s: %s"), *FString::Join(Args, TEXT(" ")), bDone ? TEXT("done") : TEXT("REFUSED (see the log above)"));
		for (const FString& Line : Lines)
		{
			UE_LOG(LogShipNav, Log, TEXT("%s"), *Line);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs DockConsoleCommandRegistration(
		TEXT("ttm.Dock"),
		TEXT("F7 docking (server): status | gate | operator <player index>|off | input <right> <up> <lever>|off | auto clean|miss|bump [heavy] [port|starboard|centre] | refuse | bump [heavy] [port|starboard|centre] | offset <right> <up>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DockConsoleCommand));
}
#endif
