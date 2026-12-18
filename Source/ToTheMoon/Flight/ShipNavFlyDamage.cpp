// Copyright Epic Games, Inc. All Rights Reserved.

// F7a "damage changes flying", the physics half (Docs/ShipFlightDamage_Plan.md, F7a.2-F7a.4 and "F7a build split and
// interface"). UShipNavComponent reads the zone states from UShipDamageComponent every 30 Hz step on the server:
// - thruster pods: the pull (a yaw bias toward the worse pod), the weaker turn away from it, the lean (a part-held yoke
//   holds a steady bank), both pods out = heavy turns; the pull comes and goes over PodShareSlewSeconds;
// - engine bay Holed or on fire: the speed cap, the cough clock (the server's own random stream), the dip of the speed
//   target, the two kicks (Sway for passengers);
// - AUTO: the lower of cruise and the cap; with a pulling pod a scripted weave about the rail (exactly predictable: the
//   asteroid re-aim uses GetAutoWeavePath), otherwise a trim against the pull.
// The pose goes out in the nav snapshot as always; the small FShipFlyDamageState block goes out on its own and fires the
// events on every machine.

#include "Flight/ShipNavComponent.h"
#include "Flight/ShipFlyDamageTypes.h"
#include "Damage/ShipDamageComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Physics/PassengerPhysicsTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"

namespace TTMShipFlyDamageLocal
{
	/** A weave path starts only from calm flight (AUTO's normal steering brings the ship there first). */
	constexpr float FlyWeaveCalmAngleDeg = 10.0f;
	constexpr float FlyWeaveCalmRateDegS = 4.0f;

	/** A return path (no weave) hands back to the rail or to AUTO's normal steering once this close. */
	constexpr float FlyWeaveDoneOffsetM = 0.1f;
	constexpr float FlyWeaveDoneSlope = 0.002f;
	constexpr float FlyWeaveDoneRollDeg = 0.5f;

	/** A client fires a cough or relight only if it started this recently (s): a late joiner replays no old one. */
	constexpr double FlyEventFreshSeconds = 2.0;

	/** AUTO's bank follows the weave's bank target with this time constant (s). */
	constexpr float FlyWeaveRollResponseSeconds = 0.8f;

	/** AUTO's roll gain toward its lean in normal steering (1/s, like ComputeAutopilotInput's level-out). */
	constexpr float FlyAutoLeanGain = 0.8f;

	EShipPodFlyState FlyPodFromZone(EShipZoneState State)
	{
		switch (State)
		{
		case EShipZoneState::Holed:
			return EShipPodFlyState::Broken;
		case EShipZoneState::Dented:
			return EShipPodFlyState::Dented;
		default:
			return EShipPodFlyState::Working;
		}
	}

	float FlyPodShare(EShipPodFlyState Pod, const FShipFlyDamageTuning& D)
	{
		return Pod == EShipPodFlyState::Broken ? 1.0f : (Pod == EShipPodFlyState::Dented ? D.PodDentedShare : 0.0f);
	}

	const TCHAR* FlyPodName(EShipPodFlyState Pod)
	{
		switch (Pod)
		{
		case EShipPodFlyState::Dented:
			return TEXT("Dented");
		case EShipPodFlyState::Broken:
			return TEXT("Broken");
		default:
			return TEXT("ok");
		}
	}

	const TCHAR* FlyPullSideName(EShipPullSide Side)
	{
		switch (Side)
		{
		case EShipPullSide::Left:
			return TEXT("L");
		case EShipPullSide::Right:
			return TEXT("R");
		case EShipPullSide::Both:
			return TEXT("both");
		default:
			return TEXT("none");
		}
	}

	float FlyApproachExp(float Dt, float TimeConstant)
	{
		return 1.0f - FMath::Exp(-Dt / FMath::Max(TimeConstant, KINDA_SMALL_NUMBER));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the mods and the cough clock, once per step

bool UShipNavComponent::IsFlyDamageMode(const FShipNavNetState& State)
{
	return State.Mode == EShipNavMode::Flight || (State.Mode == EShipNavMode::Docking && State.DockPhase == EShipDockPhase::Approach);
}

void UShipNavComponent::ResetFlyDamageState()
{
	const uint8 CoughSerial = FlyDamage.CoughSerial;
	const uint8 RelightSerial = FlyDamage.RelightSerial;
	const bool bRelightLeft = FlyDamage.bRelightLeft;
	if (FlyDamage.bCoughing)
	{
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Mission reset mid-cough: the cough ends (no kick)."));
	}

	FlyDamage = FShipFlyDamageState();
	FlyDamage.CoughSerial = CoughSerial;
	FlyDamage.RelightSerial = RelightSerial;
	FlyDamage.bRelightLeft = bRelightLeft;
	FlyDamage.bDebugOff = bFlyDamageDebugOff;

	FlyMods = FShipFlyMods();
	FlyMods.ResponseSeconds = ActiveTuning.AttitudeResponseSeconds;
	PodShareLeft = PodShareRight = 0.0f;
	CoughEndTime = -1.0;
	bDebugCough = false;
	FlyRandom.Initialize(FMath::Rand());
	AutoWeavePath = FShipAutoWeavePath();
	AutoWeaveNetShare = 0.0f;
	AutoWeaveResumeTime = -100.0;
	AutoWeaveRollKickDegS = 0.0f;
}

void UShipNavComponent::UpdateFlyDamage(float Dt, double Now)
{
	using namespace TTMShipFlyDamageLocal;

	const FShipNavTuning& T = ActiveTuning;
	const FShipFlyDamageTuning& D = T.FlyDamage;

	// The zone states (every mode: the lamps follow them on the pad too)
	EShipPodFlyState Left = EShipPodFlyState::Working;
	EShipPodFlyState Right = EShipPodFlyState::Working;
	bool bCapZone = false;
	if (const UShipDamageComponent* Damage = UShipDamageComponent::Get(this))
	{
		Left = FlyPodFromZone(Damage->GetZoneState(EShipDamageZone::ThrusterLeft).State);
		Right = FlyPodFromZone(Damage->GetZoneState(EShipDamageZone::ThrusterRight).State);
		// The box, not the fire, is the engine's problem: a fire put out while the bay is still Holed keeps the cap
		const FShipZoneNetState Bay = Damage->GetZoneState(EShipDamageZone::EngineBay);
		bCapZone = Bay.State == EShipZoneState::Holed || Bay.bOnFire;
	}

	const bool bMode = IsFlyDamageMode(Sim);
	const bool bActive = bMode && !bFlyDamageDebugOff;

	// A pod back to working in flight: the relight (the bang, Gibby's "back online")
	if (bMode && FlyDamage.LeftPod != EShipPodFlyState::Working && Left == EShipPodFlyState::Working)
	{
		FlyDamage.RelightSerial = static_cast<uint8>(FlyDamage.RelightSerial + 1);
		FlyDamage.bRelightLeft = true;
		FlyDamage.RelightServerTime = Now;
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Port thruster back online (was %s): the pull ends within %.1f s."),
			FlyPodName(FlyDamage.LeftPod), D.PodShareSlewSeconds);
	}
	if (bMode && FlyDamage.RightPod != EShipPodFlyState::Working && Right == EShipPodFlyState::Working)
	{
		FlyDamage.RelightSerial = static_cast<uint8>(FlyDamage.RelightSerial + 1);
		FlyDamage.bRelightLeft = false;
		FlyDamage.RelightServerTime = Now;
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Starboard thruster back online (was %s): the pull ends within %.1f s."),
			FlyPodName(FlyDamage.RightPod), D.PodShareSlewSeconds);
	}
	if (bMode && (Left != FlyDamage.LeftPod || Right != FlyDamage.RightPod))
	{
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Pods now L %s R %s: pull %+.1f deg/s (+ = right)%s."), FlyPodName(Left), FlyPodName(Right),
			(FlyPodShare(Right, D) - FlyPodShare(Left, D)) * D.PullBrokenDegS, bActive ? TEXT("") : TEXT(" (effects off)"));
	}
	if (bMode && bCapZone != FlyDamage.bCapOn)
	{
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Engine %s%s."), bCapZone ? TEXT("capped at ") : TEXT("cap off: full throttle again"),
			bCapZone ? *FString::Printf(TEXT("%.0f m/s, coughing"), D.EngineCapSpeedMs) : TEXT(""));
	}

	const float TargetLeft = bActive ? FlyPodShare(Left, D) : 0.0f;
	const float TargetRight = bActive ? FlyPodShare(Right, D) : 0.0f;
	const float ShareRate = 1.0f / FMath::Max(D.PodShareSlewSeconds, 0.05f);
	PodShareLeft = FMath::FInterpConstantTo(PodShareLeft, TargetLeft, Dt, ShareRate);
	PodShareRight = FMath::FInterpConstantTo(PodShareRight, TargetRight, Dt, ShareRate);

	// The mods (all neutral without damage: today's flying)
	FShipFlyMods Mods;
	Mods.ResponseSeconds = T.AttitudeResponseSeconds;
	Mods.bActive = bActive;
	Mods.NetShare = PodShareRight - PodShareLeft;
	Mods.TargetNetShare = TargetRight - TargetLeft;
	Mods.PullYawDegS = Mods.NetShare * D.PullBrokenDegS;
	const float BothShare = FMath::Min(PodShareLeft, PodShareRight);
	if (BothShare > 0.0f)
	{
		Mods.TurnScale = 1.0f - BothShare * (1.0f - D.BothBrokenTurnScale);
		Mods.ResponseSeconds = T.AttitudeResponseSeconds + BothShare * (D.BothBrokenResponseSeconds - T.AttitudeResponseSeconds);
	}
	if (FMath::Abs(Mods.NetShare) > 0.01f)
	{
		Mods.TurnAwayScale = 1.0f - FMath::Abs(Mods.NetShare) * (1.0f - D.TurnAwayScale);
		Mods.RollHoldPerSecond = T.MaxRollRateDegS / FMath::Max(D.PulledBankDegPerYoke, 1.0f);
	}
	Mods.bCapOn = bActive && bCapZone;
	Mods.CapSpeedMs = D.EngineCapSpeedMs;

	// Past the red line: the pilot's lever asks for more than the cap (the last step's lever). AUTO never pushes past it
	// (its lever settles at the cap; on the step the cap comes on it still shows the rail's cruise lever).
	const float MinSpeed = GetShipMinSpeedMs(Sim, T);
	const float LeverSpeed = FMath::Lerp(MinSpeed, T.MaxSpeedMs, FMath::Clamp(Sim.ThrottleLever, 0.0f, 1.0f));
	const bool bOverRedLine = Mods.bCapOn && !Sim.bAutopilot && LeverSpeed > D.EngineCapSpeedMs + D.RedLineMarginMs;
	const bool bWasOverRedLine = FlyDamage.bOverRedLine;
	FlyMods = Mods;	// the cough functions below read the cap from it

	// The replicated block (lamps first, so a cough started below sees the new red line)
	const float ShareLeftNow = FlyPodShare(Left, D);
	const float ShareRightNow = FlyPodShare(Right, D);
	const bool bCapWasOn = FlyDamage.bCapOn;
	FlyDamage.bActive = bActive;
	FlyDamage.bDebugOff = bFlyDamageDebugOff;
	FlyDamage.LeftPod = Left;
	FlyDamage.RightPod = Right;
	FlyDamage.PullSide = (ShareLeftNow <= 0.0f && ShareRightNow <= 0.0f) ? EShipPullSide::None
		: (FMath::IsNearlyEqual(ShareLeftNow, ShareRightNow) ? EShipPullSide::Both
		: (ShareLeftNow > ShareRightNow ? EShipPullSide::Left : EShipPullSide::Right));
	FlyDamage.PullDegS = (ShareRightNow - ShareLeftNow) * D.PullBrokenDegS;
	FlyDamage.bCapOn = bCapZone;
	FlyDamage.CapSpeedMs = D.EngineCapSpeedMs;
	const float LeverRange = T.MaxSpeedMs - MinSpeed;
	FlyDamage.CapLeverFraction = (bCapZone && LeverRange > KINDA_SMALL_NUMBER)
		? FMath::Clamp((D.EngineCapSpeedMs - MinSpeed) / LeverRange, 0.0f, 1.0f) : 1.0f;
	FlyDamage.bOverRedLine = bOverRedLine;
	if (bOverRedLine != bWasOverRedLine)
	{
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Lever %s the red line (%.0f m/s asked, cap %.0f)."),
			bOverRedLine ? TEXT("past") : TEXT("back under"), LeverSpeed, D.EngineCapSpeedMs);
	}

	// The cough clock
	if (!bActive)
	{
		EndEngineCough(Now, false, bFlyDamageDebugOff ? TEXT("NavFlyDamageOff") : TEXT("not flying"));
		FlyDamage.NextCoughServerTime = 0.0;
	}
	else
	{
		// A reseat stops a running cough at once, no catch kick (OnEngineCatch still fires for the lights). A NavSputter
		// cough on an uncapped engine runs out on its own, but the reseat edge stops that one too.
		if (FlyDamage.bCoughing && !Mods.bCapOn && (!bDebugCough || bCapWasOn))
		{
			EndEngineCough(Now, false, TEXT("the junction box is reseated"));
		}
		if (FlyDamage.bCoughing && Now >= CoughEndTime)
		{
			EndEngineCough(Now, true, TEXT("caught"));
		}
		if (!FlyDamage.bCoughing)
		{
			if (!Mods.bCapOn)
			{
				FlyDamage.NextCoughServerTime = 0.0;
			}
			else if (FlyDamage.NextCoughServerTime <= 0.0)
			{
				ScheduleNextCough(Now, bOverRedLine);
			}
			else if (bOverRedLine && !bWasOverRedLine)
			{
				// Pushing a sick engine: the next cough comes sooner
				const double Sooner = Now + FlyRandom.FRandRange(D.RedLineCoughMinSeconds, D.RedLineCoughMaxSeconds);
				FlyDamage.NextCoughServerTime = FMath::Min(FlyDamage.NextCoughServerTime, Sooner);
			}
			if (Mods.bCapOn && FlyDamage.NextCoughServerTime > 0.0 && Now >= FlyDamage.NextCoughServerTime)
			{
				StartEngineCough(bOverRedLine, Now, bOverRedLine ? TEXT("past the red line") : TEXT("capped engine"));
			}
		}
	}

	FlyMods.CoughDipMs = (bActive && FlyDamage.bCoughing) ? D.CoughSpeedDipMs : 0.0f;
}

void UShipNavComponent::ScheduleNextCough(double Now, bool bOverRedLine)
{
	const FShipFlyDamageTuning& D = ActiveTuning.FlyDamage;
	const float Gap = bOverRedLine ? FlyRandom.FRandRange(D.RedLineCoughMinSeconds, D.RedLineCoughMaxSeconds)
		: FlyRandom.FRandRange(D.CoughMinSeconds, D.CoughMaxSeconds);
	FlyDamage.NextCoughServerTime = Now + Gap;
}

void UShipNavComponent::StartEngineCough(bool bLong, double Now, const TCHAR* Why)
{
	const FShipFlyDamageTuning& D = ActiveTuning.FlyDamage;
	FlyDamage.bCoughing = true;
	FlyDamage.bCoughLong = bLong;
	FlyDamage.CoughSerial = static_cast<uint8>(FlyDamage.CoughSerial + 1);
	FlyDamage.CoughServerTime = Now;
	FlyDamage.NextCoughServerTime = 0.0;
	CoughEndTime = Now + (bLong ? D.RedLineCoughSeconds : D.CoughSeconds);
	FlyMods.CoughDipMs = D.CoughSpeedDipMs;

	UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Engine cough #%d (%s, %.1f s): speed target -%.0f m/s at %.0f m/s, %s."),
		FlyDamage.CoughSerial, Why, bLong ? D.RedLineCoughSeconds : D.CoughSeconds, D.CoughSpeedDipMs, Sim.Speed,
		Sim.bAutopilot ? TEXT("AUTO") : TEXT("manual"));
	KickCough(D.CoughKickNoseCmS, D.CoughCameraJolt, TEXT("engine cough"));

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShipNavComponent::EndEngineCough(double Now, bool bCaught, const TCHAR* Why)
{
	if (!FlyDamage.bCoughing)
	{
		return;
	}
	const FShipFlyDamageTuning& D = ActiveTuning.FlyDamage;
	FlyDamage.bCoughing = false;
	CoughEndTime = -1.0;
	bDebugCough = false;
	FlyMods.CoughDipMs = 0.0f;

	UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Engine cough #%d over: %s%s."), FlyDamage.CoughSerial, Why, bCaught ? TEXT(" (kick aft)") : TEXT(" (no kick)"));
	if (bCaught)
	{
		KickCough(-D.CatchKickAftCmS, D.CatchCameraJolt, TEXT("engine catches"));
	}
	if (FlyMods.bCapOn)
	{
		ScheduleNextCough(Now, FlyDamage.bOverRedLine);
	}
	else
	{
		FlyDamage.NextCoughServerTime = 0.0;
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShipNavComponent::KickCough(float NoseKickCmS, float CameraJolt, const TCHAR* Why)
{
	if (FMath::IsNearlyZero(NoseKickCmS) && CameraJolt <= 0.0f)
	{
		return;
	}
	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	FVector Forward, Right, Up;
	if (!Volume || !GetShipBasis(Forward, Right, Up) || !IsKickAllowed())
	{
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] %s: no kick (no interior volume, or not out in space)."), Why);
		return;
	}

	// Damage, not a manoeuvre: it kicks whoever is flying, AUTO too. Passengers stumble (Sway), nobody is thrown
	// (Economy: Flight.CoughPassengerSway). Not routed through the felt-kick path.
	const FShipFlyDamageTuning& D = ActiveTuning.FlyDamage;
	const FVector World = Forward * NoseKickCmS;
	LastKickTime = GetServerNow();
	UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] %s: every loose body kicked %.0f cm/s %s, passengers %s, camera jolt %.2f."), Why,
		FMath::Abs(NoseKickCmS), NoseKickCmS >= 0.0f ? TEXT("toward the nose") : TEXT("aft"),
		D.bCoughPassengerSway ? TEXT("sway") : TEXT("kick"), CameraJolt);
	Volume->KickAllLooseAs(D.bCoughPassengerSway ? EShipMotionImpulseKind::Sway : EShipMotionImpulseKind::Kick, World,
		D.CoughKickSpreadCmS, CameraJolt);
}

float UShipNavComponent::GetFlyDamageThrottleCap(float LeverThrottle, float MinSpeed) const
{
	if (!FlyMods.bCapOn && FlyMods.CoughDipMs <= 0.0f)
	{
		return 1.0f;
	}
	const FShipNavTuning& T = ActiveTuning;
	const float Range = T.MaxSpeedMs - MinSpeed;
	if (Range <= KINDA_SMALL_NUMBER)
	{
		return 1.0f;
	}
	float TargetSpeed = FMath::Lerp(MinSpeed, T.MaxSpeedMs, FMath::Clamp(LeverThrottle, 0.0f, 1.0f));
	if (FlyMods.bCapOn)
	{
		TargetSpeed = FMath::Min(TargetSpeed, FlyMods.CapSpeedMs);
	}
	TargetSpeed -= FlyMods.CoughDipMs;
	return FMath::Clamp((TargetSpeed - MinSpeed) / Range, 0.0f, 1.0f);
}

float UShipNavComponent::GetAutoCruiseSpeedWithCap() const
{
	return FlyMods.bCapOn ? FMath::Min(ActiveTuning.AutoCruiseSpeedMs, FlyMods.CapSpeedMs) : ActiveTuning.AutoCruiseSpeedMs;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: AUTO against a pulling pod

void UShipNavComponent::ApplyFlyDamageToAutopilot(FShipPilotInput& InOut) const
{
	using namespace TTMShipFlyDamageLocal;

	if (!FlyMods.bActive || FMath::Abs(FlyMods.NetShare) <= 0.01f)
	{
		return;
	}
	const FShipNavTuning& T = ActiveTuning;
	const FShipFlyDamageTuning& D = T.FlyDamage;
	const float Roll = static_cast<float>(Sim.Attitude.Roll);

	// Hold the lean toward the good side (the bank hold is on while a pod pulls, so cancel it in the command)
	const float Lean = -D.AutoLeanDeg * FlyMods.NetShare;
	const float Hold = FMath::Max(FlyMods.RollHoldPerSecond, T.RollSelfLevelPerSecond);
	const float RollRate = (Lean - Roll) * FlyAutoLeanGain + Roll * Hold;
	const float RollAuthority = FMath::Max(T.MaxRollRateDegS * FlyMods.TurnScale, KINDA_SMALL_NUMBER);
	InOut.Roll = FMath::Clamp(RollRate / RollAuthority, -T.AutoMaxYoke, T.AutoMaxYoke);

	// Trim: the yoke yaw that cancels the pull at this bank (turning away from the pull is weaker, both pods slower)
	if (T.MaxYawRateDegS > KINDA_SMALL_NUMBER)
	{
		const float Needed = -FlyMods.PullYawDegS / FMath::Max(FlyMods.TurnScale * FlyMods.TurnAwayScale, 0.1f);
		const float BankYaw = FMath::Sin(FMath::DegreesToRadians(Roll)) * T.BankTurnDegS;
		const float Trim = (Needed - BankYaw) / T.MaxYawRateDegS;
		InOut.Yaw = FMath::Clamp(FMath::Clamp(InOut.Yaw, -T.AutoMaxYoke, T.AutoMaxYoke) + Trim, -1.0f, 1.0f);
	}
}

void UShipNavComponent::StopAutoWeave(const TCHAR* Why, double ResumeAt)
{
	if (AutoWeavePath.bActive)
	{
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] AUTO weave path ends (%s) at %.0f m, R %+.1f U %+.1f m%s."), Why, Sim.Distance,
			Sim.Lateral, Sim.Vertical, ResumeAt > GetServerNow() ? *FString::Printf(TEXT(", normal steering for %.1f s"), ResumeAt - GetServerNow()) : TEXT(""));
	}
	AutoWeavePath = FShipAutoWeavePath();
	AutoWeaveNetShare = 0.0f;
	AutoWeaveResumeTime = ResumeAt;
	FlyDamage.bAutoWeave = false;
}

void UShipNavComponent::UpdateAutoWeave(double Now)
{
	using namespace TTMShipFlyDamageLocal;

	const FShipNavTuning& T = ActiveTuning;
	const FShipFlyDamageTuning& D = T.FlyDamage;

	// Only AUTO in Flight (the docking approach lines up on the gate: AUTO trims the pull there instead)
	if (!Sim.bAutopilot || Sim.Mode != EShipNavMode::Flight)
	{
		if (AutoWeavePath.bActive)
		{
			StopAutoWeave(!Sim.bAutopilot ? TEXT("AUTO off") : TEXT("left Flight"), -100.0);
		}
		return;
	}
	if (Now < AutoWeaveResumeTime)
	{
		return;	// after a jolt: normal steering for a moment
	}

	const bool bPull = FlyMods.bActive && FMath::Abs(FlyMods.TargetNetShare) > KINDA_SMALL_NUMBER && D.AutoWeaveAmplitudeM > 0.0f;
	const float WantShare = bPull ? FlyMods.TargetNetShare : 0.0f;

	if (AutoWeavePath.bActive && FMath::IsNearlyEqual(WantShare, AutoWeaveNetShare))
	{
		// Running as wanted. A return path (no weave) ends once back on the rail (or close to the centre off the rail).
		if (!bPull)
		{
			FVector2D Offset, Slope;
			float Share = 0.0f;
			AutoWeavePath.Evaluate(Sim.Distance, Offset, Slope, Share);
			if (Offset.GetAbsMax() < FlyWeaveDoneOffsetM && Slope.GetAbsMax() < FlyWeaveDoneSlope
				&& FMath::Abs(Sim.Attitude.Roll) < FlyWeaveDoneRollDeg)
			{
				StopAutoWeave(TEXT("back on the centre line"), -100.0);
			}
		}
		return;
	}
	if (!AutoWeavePath.bActive && !bPull)
	{
		return;	// nothing to do: today's AUTO
	}

	// Start a new path from where the ship is (always smooth from a running path; from normal steering only when calm)
	if (!AutoWeavePath.bActive)
	{
		float HalfWidth = T.LaneHalfWidthM;
		float HalfHeight = T.LaneHalfHeightM;
		GetLaneHalfSizes(Sim, T, HalfWidth, HalfHeight);
		const bool bCalm = FMath::Abs(Sim.Attitude.Yaw) <= FlyWeaveCalmAngleDeg && FMath::Abs(Sim.Attitude.Pitch) <= FlyWeaveCalmAngleDeg
			&& FMath::Abs(Sim.YawRate) <= FlyWeaveCalmRateDegS && FMath::Abs(Sim.PitchRate) <= FlyWeaveCalmRateDegS
			&& FMath::Abs(Sim.Lateral) <= HalfWidth && FMath::Abs(Sim.Vertical) <= HalfHeight;
		if (!bCalm)
		{
			return;	// AUTO's normal steering (with the trim) brings it back first
		}
	}

	AnchorAutoWeave(WantShare, 0.0f, AutoWeavePath.bActive ? TEXT("re-anchored") : TEXT("new"));
}

void UShipNavComponent::JoltAutoWeave(float YawDegS, float RollDegS, const TCHAR* Why)
{
	// The jolt stays inside the scripted path (exact for the re-aim): the path restarts from here with the jolt's turn as
	// a smooth sideways swing, and the bank kick decays in FlyAutoWeaveStep
	AutoWeaveRollKickDegS += RollDegS;
	AnchorAutoWeave(AutoWeaveNetShare, YawDegS, Why);
}

void UShipNavComponent::AnchorAutoWeave(float WantShare, float JoltYawDegS, const TCHAR* Why)
{
	const FShipNavTuning& T = ActiveTuning;
	const FShipFlyDamageTuning& D = T.FlyDamage;
	const bool bPull = !FMath::IsNearlyZero(WantShare);

	const float Speed = FMath::Max(Sim.Speed, 10.0f);
	const double YawRad = FMath::DegreesToRadians(FMath::Clamp(Sim.Attitude.Yaw, -30.0, 30.0));
	const double PitchRad = FMath::DegreesToRadians(FMath::Clamp(Sim.Attitude.Pitch, -30.0, 30.0));

	FShipAutoWeavePath Path;
	Path.bActive = true;
	Path.AnchorX = Sim.Distance;
	Path.Offset0 = FVector2D(Sim.Lateral, Sim.Vertical);
	Path.Slope0 = FVector2D(FMath::Tan(YawRad), FMath::Tan(PitchRad) / FMath::Max(FMath::Cos(YawRad), 0.5));
	Path.DecayM = D.AutoWeaveReturnSeconds * Speed;
	Path.AmplitudeM = D.AutoWeaveAmplitudeM * WantShare;	// signed: the first swing goes toward the pulling side
	Path.WavelengthM = D.AutoWeavePeriodSeconds * Speed;
	Path.FadeM = D.AutoWeaveFadeInCycles * Path.WavelengthM;
	Path.JoltCurvature = FMath::DegreesToRadians(JoltYawDegS) / Speed;	// yaw rate / speed = d slope / d X
	Path.JoltLengthM = D.AutoWeaveJoltSeconds * Speed;

	AutoWeavePath = Path;
	AutoWeaveNetShare = WantShare;
	AutoWeavePathSerial = static_cast<uint16>(AutoWeavePathSerial + 1);
	FlyDamage.bAutoWeave = bPull;

	UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] AUTO %s at %.0f m (R %+.1f U %+.1f m, %.0f m/s): weave %+.1f m every %.0f m, lean %+.1f deg%s (%s)."),
		bPull ? TEXT("weave path") : TEXT("return path (no weave)"), Path.AnchorX, Sim.Lateral, Sim.Vertical, Speed,
		Path.AmplitudeM, Path.WavelengthM, -D.AutoLeanDeg * WantShare,
		JoltYawDegS != 0.0f ? *FString::Printf(TEXT(", jolt %+.1f deg/s swung in"), JoltYawDegS) : TEXT(""), Why ? Why : TEXT(""));
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

FShipAutoWeaveAim UShipNavComponent::BuildAutoWeaveAim() const
{
	FShipAutoWeaveAim Aim;
	if (!AutoWeavePath.bActive)
	{
		return Aim;
	}
	const FShipNavTuning& T = ActiveTuning;
	const FShipFlyDamageTuning& D = T.FlyDamage;
	const double Now = GetServerNow();

	Aim.Path = AutoWeavePath;
	Aim.SpeedMs = Sim.Speed;
	Aim.bOnRail = Sim.bOnSchedule && Sim.bAutopilot && LegInfo.bLegActive && LegInfo.LegSeconds > 0.0f;
	if (Aim.bOnRail)
	{
		Aim.SpeedMs = LegInfo.LegLength / LegInfo.LegSeconds;
	}
	Aim.TargetSpeedMs = GetAutoCruiseSpeedWithCap();
	Aim.SpeedResponseSeconds = T.SpeedResponseSeconds;

	// The cough the server already knows of: the running one (the rest of its dip) or the next one. AUTO never coughs
	// long. Later coughs are at least CoughMinSeconds after that, past most re-aim leads.
	if (FlyMods.bActive && FlyDamage.bCoughing && CoughEndTime > Now)
	{
		Aim.CoughInSeconds = 0.0f;
		Aim.CoughLossM = D.CoughSpeedDipMs * static_cast<float>(CoughEndTime - Now);
	}
	else if (FlyMods.bCapOn && FlyDamage.NextCoughServerTime > Now)
	{
		Aim.CoughInSeconds = static_cast<float>(FlyDamage.NextCoughServerTime - Now) + 0.5f * D.CoughSeconds;
		Aim.CoughLossM = D.CoughSpeedDipMs * D.CoughSeconds;
	}
	Aim.RoundForNet();
	return Aim;
}

void UShipNavComponent::FlyAutoWeaveStep(float Dt, bool bOnRail)
{
	using namespace TTMShipFlyDamageLocal;

	const FShipNavTuning& T = ActiveTuning;
	const FShipFlyDamageTuning& D = T.FlyDamage;
	const FRotator Old = Sim.Attitude;

	// Along the route: the rail sets the distance; off the rail the speed model's speed along the nose
	if (!bOnRail)
	{
		const double YawRad = FMath::DegreesToRadians(Old.Yaw);
		const double PitchRad = FMath::DegreesToRadians(Old.Pitch);
		Sim.Distance += static_cast<float>(Sim.Speed * FMath::Cos(YawRad) * FMath::Cos(PitchRad) * Dt);
	}

	FVector2D Offset, Slope;
	float Share = 0.0f;
	AutoWeavePath.Evaluate(Sim.Distance, Offset, Slope, Share);
	Sim.Lateral = static_cast<float>(Offset.X);
	Sim.Vertical = static_cast<float>(Offset.Y);

	// The nose along the path; the bank: the lean toward the good side plus a little into each weave turn
	const double NewYaw = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Slope.X)), -static_cast<double>(T.MaxYawOffRouteDeg), static_cast<double>(T.MaxYawOffRouteDeg));
	const double NewPitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Slope.Y * FMath::Cos(FMath::DegreesToRadians(NewYaw)))),
		-static_cast<double>(T.MaxPitchDeg), static_cast<double>(T.MaxPitchDeg));
	const float RollTarget = -D.AutoLeanDeg * AutoWeaveNetShare - D.AutoWeaveBankDeg * AutoWeaveNetShare * Share;
	// A rock's bank kick decays like the normal turn response
	const double NewRoll = Old.Roll + (RollTarget - Old.Roll) * FlyApproachExp(Dt, FlyWeaveRollResponseSeconds) + AutoWeaveRollKickDegS * Dt;
	AutoWeaveRollKickDegS *= FMath::Exp(-Dt / FMath::Max(T.AttitudeResponseSeconds, 0.1f));
	if (FMath::Abs(AutoWeaveRollKickDegS) < 0.01f)
	{
		AutoWeaveRollKickDegS = 0.0f;
	}

	Sim.Attitude = FRotator(NewPitch, NewYaw, NewRoll);
	const float InvDt = Dt > KINDA_SMALL_NUMBER ? 1.0f / Dt : 0.0f;
	Sim.PitchRate = static_cast<float>(NewPitch - Old.Pitch) * InvDt;
	Sim.YawRate = static_cast<float>(NewYaw - Old.Yaw) * InvDt;
	Sim.RollRate = static_cast<float>(NewRoll - Old.Roll) * InvDt;

	// The cockpit yoke shows AUTO working it
	Sim.YokeYaw = T.MaxYawRateDegS > KINDA_SMALL_NUMBER ? FMath::Clamp(Sim.YawRate / T.MaxYawRateDegS, -1.0f, 1.0f) : 0.0f;
	Sim.YokeRoll = Sim.YokeYaw;
	Sim.YokePitch = T.MaxPitchRateDegS > KINDA_SMALL_NUMBER ? FMath::Clamp(Sim.PitchRate / T.MaxPitchRateDegS, -1.0f, 1.0f) : 0.0f;
	Sim.bInLaneWall = false;
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: events, HUD and debug

void UShipNavComponent::OnRep_FlyDamage()
{
	BroadcastFlyDamageChanges();
}

void UShipNavComponent::BroadcastFlyDamageChanges()
{
	using namespace TTMShipFlyDamageLocal;

	const FShipFlyDamageState Now = FlyDamage;
	const FShipFlyDamageState Was = ShownFlyDamage;
	ShownFlyDamage = Now;

	// One-shots need a fresh server stamp on clients: a late joiner (whose first copy of the block may arrive after
	// BeginPlay) plays no old cough, catch or relight. Lamps (OnFlyDamageChanged) always follow the state.
	const bool bServer = HasServerAuthority();
	const double ServerNow = GetServerNow();
	// Both ways: a joiner's clock may not be synced yet on its very first copy (then the age is far off either way)
	auto IsFresh = [bServer, ServerNow](double Stamp) { return bServer || FMath::Abs(ServerNow - Stamp) <= FlyEventFreshSeconds; };

	const bool bNewCough = Now.CoughSerial != Was.CoughSerial;
	if (bShownCoughActive && (bNewCough || !Now.bCoughing))
	{
		bShownCoughActive = false;
		OnEngineCatch.Broadcast();
	}
	if (bNewCough && IsFresh(Now.CoughServerTime))
	{
		OnEngineCough.Broadcast(Now.bCoughLong);
		bShownCoughActive = Now.bCoughing;
		if (!Now.bCoughing)
		{
			OnEngineCatch.Broadcast();	// the whole cough fell between two updates
		}
	}
	if (Now.RelightSerial != Was.RelightSerial && IsFresh(Now.RelightServerTime))
	{
		OnThrusterBackOnline.Broadcast(Now.bRelightLeft);
	}
	if (Now.LampsDiffer(Was))
	{
		OnFlyDamageChanged.Broadcast();
	}
}

FString UShipNavComponent::BuildFlyDamageSummary() const
{
	using namespace TTMShipFlyDamageLocal;

	const FShipFlyDamageState& S = FlyDamage;
	if (S.bDebugOff)
	{
		return S.HasAnyDamage() ? TEXT("FLY DAMAGE OFF (debug)") : TEXT("fly damage off (debug)");
	}
	if (!S.HasAnyDamage())
	{
		return FString();
	}

	TArray<FString> Parts;
	if (S.PullSide == EShipPullSide::Both)
	{
		Parts.Add(TEXT("pods out: heavy turns"));
	}
	else if (S.PullSide != EShipPullSide::None)
	{
		Parts.Add(FString::Printf(TEXT("pull %s %.1f"), FlyPullSideName(S.PullSide), FMath::Abs(S.PullDegS)));
	}
	if (S.bCapOn)
	{
		Parts.Add(FString::Printf(TEXT("cap %.0f%s"), S.CapSpeedMs, S.bOverRedLine ? TEXT(" PAST RED LINE") : TEXT("")));
		if (S.bCoughing)
		{
			Parts.Add(S.bCoughLong ? TEXT("COUGH (long)") : TEXT("COUGH"));
		}
		else if (S.NextCoughServerTime > 0.0)
		{
			Parts.Add(FString::Printf(TEXT("cough %.1f s"), FMath::Max(0.0, S.NextCoughServerTime - GetServerNow())));
		}
	}
	if (S.bAutoWeave)
	{
		Parts.Add(TEXT("AUTO weave"));
	}
	if (!S.bActive)
	{
		Parts.Add(TEXT("(not flying)"));
	}
	return FString::Join(Parts, TEXT(" | "));
}

void UShipNavComponent::GetFlyDamageDebugLines(TArray<FString>& OutLines) const
{
	using namespace TTMShipFlyDamageLocal;

	const FShipFlyDamageState& S = FlyDamage;
	OutLines.Add(FString::Printf(TEXT("  FlyDamage: %s | pods L %s R %s, pull %s %+.1f deg/s | cap %s %.0f m/s%s | cough #%d%s%s | relight #%d (%s) | AUTO weave %s"),
		S.bDebugOff ? TEXT("OFF (debug)") : (S.bActive ? TEXT("active") : TEXT("idle")), FlyPodName(S.LeftPod), FlyPodName(S.RightPod),
		FlyPullSideName(S.PullSide), S.PullDegS, S.bCapOn ? TEXT("on") : TEXT("off"), S.CapSpeedMs, S.bOverRedLine ? TEXT(", lever past the red line") : TEXT(""),
		S.CoughSerial, S.bCoughing ? (S.bCoughLong ? TEXT(" COUGHING (long)") : TEXT(" COUGHING")) : TEXT(""),
		S.NextCoughServerTime > 0.0 ? *FString::Printf(TEXT(", next in %.1f s"), S.NextCoughServerTime - GetServerNow()) : TEXT(""),
		S.RelightSerial, S.bRelightLeft ? TEXT("port") : TEXT("starboard"), S.bAutoWeave ? TEXT("on") : TEXT("off")));

	if (HasServerAuthority())
	{
		const FShipFlyMods& M = FlyMods;
		OutLines.Add(FString::Printf(TEXT("  FlyDamage server: shares L %.2f R %.2f | pull %+.2f deg/s | turns x%.2f, away x%.2f, response %.2f s, bank hold %.2f/s | dip %.0f m/s | path %s"),
			PodShareLeft, PodShareRight, M.PullYawDegS, M.TurnScale, M.TurnAwayScale, M.ResponseSeconds, M.RollHoldPerSecond, M.CoughDipMs,
			AutoWeavePath.bActive ? *FString::Printf(TEXT("anchor %.0f m, A %+.1f m, wave %.0f m, return %.0f m"), AutoWeavePath.AnchorX,
				AutoWeavePath.AmplitudeM, AutoWeavePath.WavelengthM, AutoWeavePath.DecayM)
				: (GetServerNow() < AutoWeaveResumeTime ? *FString::Printf(TEXT("none (resumes in %.1f s)"), AutoWeaveResumeTime - GetServerNow()) : TEXT("none"))));
	}
}

bool UShipNavComponent::RunFlyDamageDebugCommand(APlayerController* From, const FString& Command, const FString& Arg, TArray<FString>& OutLines)
{
	const FString Who = GetNameSafe(From ? From->PlayerState : nullptr);

	if (Command.Equals(TEXT("FlyDamage"), ESearchCase::IgnoreCase))
	{
		// NavFlyDamage [server]: the server's modifiers right now
		const FString Summary = BuildFlyDamageSummary();
		OutLines.Add(Summary.IsEmpty() ? TEXT("no flying damage (pods working, engine fine).") : Summary);
		GetFlyDamageDebugLines(OutLines);
		const FShipFlyDamageTuning& D = ActiveTuning.FlyDamage;
		OutLines.Add(FString::Printf(TEXT("  Knobs: pull %.1f deg/s (Dented x%.2f), away x%.2f, lean %.0f deg per yoke, both x%.2f / %.1f s | AUTO lean %.0f, weave %.0f m / %.0f s | cap %.0f, cough %.0f-%.0f s (red line %.0f-%.0f s), dip %.0f, kicks %.0f / %.0f cm/s"),
			D.PullBrokenDegS, D.PodDentedShare, D.TurnAwayScale, D.PulledBankDegPerYoke, D.BothBrokenTurnScale, D.BothBrokenResponseSeconds,
			D.AutoLeanDeg, D.AutoWeaveAmplitudeM, D.AutoWeavePeriodSeconds, D.EngineCapSpeedMs, D.CoughMinSeconds, D.CoughMaxSeconds,
			D.RedLineCoughMinSeconds, D.RedLineCoughMaxSeconds, D.CoughSpeedDipMs, D.CoughKickNoseCmS, D.CatchKickAftCmS));
		return true;
	}

	if (Command.Equals(TEXT("Sputter"), ESearchCase::IgnoreCase))
	{
		// NavSputter [long]: cough now (kicks and all), capped or not
		if (!IsFlyDamageMode(Sim))
		{
			OutLines.Add(TEXT("only in Flight or the docking approach."));
		}
		else if (bFlyDamageDebugOff)
		{
			OutLines.Add(TEXT("flying damage is off (NavFlyDamageOff off)."));
		}
		else
		{
			const double Now = GetServerNow();
			const bool bLong = Arg.Equals(TEXT("long"), ESearchCase::IgnoreCase);
			EndEngineCough(Now, false, TEXT("NavSputter restart"));
			bDebugCough = true;
			StartEngineCough(bLong, Now, *FString::Printf(TEXT("NavSputter by %s"), *Who));
			OutLines.Add(FString::Printf(TEXT("engine cough #%d (%s)%s."), FlyDamage.CoughSerial, bLong ? TEXT("long") : TEXT("short"),
				FlyMods.bCapOn ? TEXT("") : TEXT(", engine not capped: one cough only")));
		}
		return true;
	}

	if (Command.Equals(TEXT("FlyDamageOff"), ESearchCase::IgnoreCase))
	{
		// NavFlyDamageOff on|off: today's flying for A/B tests (the zone states and lamps stay)
		bool bOff = !bFlyDamageDebugOff;
		if (Arg.Equals(TEXT("on"), ESearchCase::IgnoreCase) || Arg == TEXT("1"))
		{
			bOff = true;
		}
		else if (Arg.Equals(TEXT("off"), ESearchCase::IgnoreCase) || Arg == TEXT("0"))
		{
			bOff = false;
		}
		bFlyDamageDebugOff = bOff;
		FlyDamage.bDebugOff = bOff;
		if (bOff)
		{
			EndEngineCough(GetServerNow(), false, TEXT("NavFlyDamageOff"));
		}
		UE_LOG(LogShipNav, Log, TEXT("[FlyDamage] Debug: flying damage %s (by %s)."), bOff ? TEXT("OFF, today's flying") : TEXT("on"), *Who);
		OutLines.Add(bOff ? TEXT("flying damage OFF: the pull ends within 0.4 s, no cap or cough, AUTO returns to its rail line (then today's flying exactly).")
			: TEXT("flying damage on."));
		return true;
	}

	return false;
}
