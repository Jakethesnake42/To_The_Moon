// Copyright Epic Games, Inc. All Rights Reserved.

// Earth launch E4: the takeoff roll, rotate and the climb (Docs/EarthLaunch_Plan.md, "Takeoff roll and rotate", "Climb").
// Part of UShipNavComponent.
//
// Server: the same kinematic 30 Hz nav sim as the taxi (not Chaos; the ship never moves, the field does). Lined up at the
//         end of the taxi line, the nav is in TakeoffRoll: the throttle up starts the roll down the runway centreline
//         (the nose wheel holds it), the pilot (or AUTO) pulls back at rotate speed, the nose comes up about the mains
//         (Attitude.Pitch, at most GroundMaxPitchDeg: the tail strikes at about 12), and she lifts off. Too slow to pull
//         back with LateRotateRunwayM left: AUTO yanks her off (one big kick). In Climb the nose is flown in the climb band
//         (AUTO holds ClimbAutoPitchDeg), too steep shudders and then stalls (the nose drops by itself); AltitudeM rises at
//         speed x sin(pitch) and the field slides back at speed x cos(pitch). At ClimbTopAltitudeM: Ascent.
//         The cabin: a push aft (the old Launch push on the roll) and the nose-up floor tilt, both through the volume's
//         nav felt motion (crates and bags slide aft), a renewed volume shake for the jolts, seam ticks on the runway.
// Every machine: AShipExteriorRoot draws the field from the replicated ground pose, altitude and pitch; the felt push
//         (player drift) comes from ComputeShipFeltSample on the replicated state; the landing gear folds from the
//         replicated altitude (UpdateLandingGear), so nothing new is sent for it.

#include "Flight/ShipNavComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "Flight/TaxiRoute.h"
#include "Physics/ShipInteriorVolume.h"
#include "Physics/PassengerPhysicsTypes.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"

namespace TTMShipNavTakeoffLocal
{
	constexpr float TakeoffGravityCmS2 = 980.0f;

	/** No tarmac rectangles in the level (the gray box): the runway ahead is this long (m). */
	constexpr float TakeoffRunwayFallbackM = 1400.0f;
	constexpr float TakeoffRunwayScanStepM = 2.0f;
	constexpr float TakeoffRunwayScanMaxM = 6000.0f;

	/** The lever this far up starts the roll (the RollStarted event, the launch step). */
	constexpr float TakeoffRollLeverStart = 0.5f;

	/** Pulling back does nothing under this share of rotate speed, or under this much yoke. */
	constexpr float TakeoffRotateArmShare = 0.9f;
	constexpr float TakeoffPullDeadZone = 0.1f;

	/** The nose up this far (deg) counts as rotated (the Rotated event). */
	constexpr float TakeoffRotatedPitchDeg = 1.0f;

	/** The roll holds the runway centreline: heading = runway + clamp(-cross x gain), eased in with this time constant. */
	constexpr float TakeoffCentreGainDegPerM = 1.0f;
	constexpr float TakeoffCentreMaxDeg = 2.0f;
	constexpr float TakeoffHeadingTimeConstantS = 1.0f;

	/** Rolling, not off the ground this long after the roll started (x RollWaitSeconds): AUTO takes the roll. */
	constexpr float TakeoffRollBackstopShare = 2.0f;

	/** AUTO's climb: pitch rate = (target - pitch) x this, at most ClimbPitchRateDegS. */
	constexpr float TakeoffAutoPitchGain = 1.5f;

	/** The climb never slows under this (m/s): the field never comes back up. */
	constexpr float TakeoffClimbMinSpeedMs = 40.0f;

	/** The volume shake on the roll and in the climb: each one this long (s), renewed this often (no ramp after the first). */
	constexpr float TakeoffShakeSeconds = 6.0f;
	constexpr float TakeoffShakeRenewSeconds = 3.5f;
	constexpr float TakeoffShakeRampUpSeconds = 1.5f;

	/** Runway seams: the camera tick at most this often (s), at SeamJolt x (0.5 + speed / rotate speed), at most x 1.5. */
	constexpr float TakeoffSeamMinIntervalS = 0.15f;

	/** Too steep: a shudder every so often (s), a small vertical rattle (cm/s, Kick strength under 0.5) and a camera jolt. */
	constexpr float TakeoffShudderIntervalS = 0.35f;
	constexpr float TakeoffShudderKickCmS = 25.0f;
	constexpr float TakeoffShudderJolt = 0.5f;

	/** The late rotate's camera jolt, and the share of its kick that goes up (the rest aft). */
	constexpr float TakeoffLateRotateJolt = 2.5f;
	constexpr float TakeoffLateRotateUpShare = 0.5f;

	/** The gear's clunk: a small hop of every loose body (cm/s). */
	constexpr float TakeoffGearClunkKickCmS = 20.0f;

	/** The landing gear: looked for this often (s), this many times, until found. Legs by their mesh. */
	constexpr double TakeoffGearSearchIntervalS = 1.0;
	constexpr int32 TakeoffGearMaxSearches = 10;
	constexpr float TakeoffGearFoldDeg = 90.0f;
	constexpr float TakeoffGearCentrelineCm = 1.0f;

	static TAutoConsoleVariable<int32> CVarTakeoffGearFoldSign(
		TEXT("ttm.Takeoff.GearFoldSign"),
		1,
		TEXT("Earth launch E4: 1 = the gear folds as built (mains inward, the nose to starboard), -1 = the other way (if the\n")
		TEXT("legs fold out through the wings in the editor)."),
		ECVF_Default);

	const TCHAR* TakeoffOnOff(bool bOn)
	{
		return bOn ? TEXT("on") : TEXT("off");
	}

	float TakeoffSmoothStep(float Edge0, float Edge1, float X)
	{
		const float T = FMath::Clamp((X - Edge0) / FMath::Max(Edge1 - Edge0, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: queries and the landing gear

bool UShipNavComponent::IsThrottleUpLampOn() const
{
	const FShipNavNetState& State = HasServerAuthority() ? Sim : RenderState;
	return State.Mode == EShipNavMode::TakeoffRoll && State.ThrottleLever < TTMShipNavTakeoffLocal::TakeoffRollLeverStart && State.Speed < 1.0f;
}

bool UShipNavComponent::IsRotateLampOn() const
{
	const FShipNavNetState& State = HasServerAuthority() ? Sim : RenderState;
	return State.Mode == EShipNavMode::TakeoffRoll && State.Speed >= GetTuningAnySide().Takeoff.RotateSpeedMs;
}

int32 UShipNavComponent::GetClimbBandState() const
{
	const FShipNavNetState& State = HasServerAuthority() ? Sim : RenderState;
	if (State.Mode != EShipNavMode::Climb)
	{
		return 0;
	}
	const FShipTakeoffTuning& K = GetTuningAnySide().Takeoff;
	const float Pitch = static_cast<float>(State.Attitude.Pitch);
	if (Pitch > K.ClimbBandMaxDeg + K.StallMarginDeg || (HasServerAuthority() && TakeoffStats.bStalling))
	{
		return 2;
	}
	return Pitch > K.ClimbBandMaxDeg ? 1 : (Pitch < K.ClimbBandMinDeg ? -1 : 0);
}

float UShipNavComponent::GetGearRetract() const
{
	const FShipNavNetState& State = RenderState;
	switch (State.Mode)
	{
	case EShipNavMode::Climb:
	{
		const FShipTakeoffTuning& K = GetTuningAnySide().Takeoff;
		return TTMShipNavTakeoffLocal::TakeoffSmoothStep(K.GearUpStartAltitudeM, K.GearUpEndAltitudeM, State.AltitudeM);
	}
	case EShipNavMode::Ascent:
	case EShipNavMode::Flight:
	case EShipNavMode::Docking:
	case EShipNavMode::Docked:
		// Up from the climb on (a later landing lowers it: not yet)
		return 1.0f;
	default:
		return 0.0f;
	}
}

void UShipNavComponent::UpdateLandingGear(double Now)
{
	using namespace TTMShipNavTakeoffLocal;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Find the legs once (level actors attached to the hull, the same on every machine): by their mesh, as the labels are
	// editor-only. Each folds about the fuselage axis toward the centreline; the nose leg (on the centreline) to starboard.
	if (GearLegs.Num() == 0)
	{
		if (GearSearches >= TakeoffGearMaxSearches || Now < NextGearSearchAt)
		{
			return;
		}
		++GearSearches;
		NextGearSearchAt = Now + TakeoffGearSearchIntervalS;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			AStaticMeshActor* Leg = *It;
			const UStaticMeshComponent* Mesh = Leg ? Leg->GetStaticMeshComponent() : nullptr;
			const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
			if (!Asset || !Leg->GetAttachParentActor())
			{
				continue;
			}
			const FString Name = Asset->GetName();
			if (Name != TEXT("SM_ShipExt_GearNose") && Name != TEXT("SM_ShipExt_GearMain"))
			{
				continue;
			}
			USceneComponent* Root = Leg->GetRootComponent();
			if (!Root)
			{
				continue;
			}
			// Placed static: the leg and its wheels must move now
			TArray<AActor*> Attached;
			Leg->GetAttachedActors(Attached, true, true);
			Attached.Add(Leg);
			for (AActor* Part : Attached)
			{
				if (USceneComponent* PartRoot = Part ? Part->GetRootComponent() : nullptr)
				{
					if (PartRoot->Mobility != EComponentMobility::Movable)
					{
						PartRoot->SetMobility(EComponentMobility::Movable);
					}
				}
			}
			// A positive relative roll swings a hanging leg toward -Y (port): port legs and the nose fold with -90, starboard
			// legs with +90 (the mirrored starboard main too: its scale comes before the rotation)
			const double SideY = Root->GetRelativeLocation().Y;
			FTakeoffGearLeg& Entry = GearLegs.AddDefaulted_GetRef();
			Entry.Actor = Leg;
			Entry.RestRotation = Root->GetRelativeRotation().Quaternion();
			Entry.FoldDeg = SideY > TakeoffGearCentrelineCm ? TakeoffGearFoldDeg : -TakeoffGearFoldDeg;
		}
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Landing gear: %d legs found on the hull (search %d)."), GearLegs.Num(), GearSearches);
		AppliedGearRetract = -1.0f;
		if (GearLegs.Num() == 0)
		{
			return;
		}
	}

	const float Retract = GetGearRetract();
	const bool bEnd = Retract <= 0.0f || Retract >= 1.0f;	// always land exactly on down and up
	if (Retract == AppliedGearRetract || (!bEnd && FMath::Abs(Retract - AppliedGearRetract) < 0.001f))
	{
		return;
	}
	AppliedGearRetract = Retract;
	const float Sign = CVarTakeoffGearFoldSign.GetValueOnGameThread() < 0 ? -1.0f : 1.0f;
	// E6 (art Review 5): no wheel wells, so the gear is hidden once fully up (legs and wheels; there are no door meshes),
	// and shown again the moment it starts down or at the reset to the gate. From the retract, which every machine (and a
	// late joiner) derives from the replicated mode and altitude: no event to miss
	const bool bStowed = Retract >= 1.0f;
	for (const FTakeoffGearLeg& Entry : GearLegs)
	{
		if (AActor* Leg = Entry.Actor.Get())
		{
			TArray<AActor*> Parts;
			Leg->GetAttachedActors(Parts, true, true);
			Parts.Add(Leg);
			for (AActor* Part : Parts)
			{
				if (Part && Part->IsHidden() != bStowed)
				{
					Part->SetActorHiddenInGame(bStowed);
				}
			}
			const FQuat Fold = FRotator(0.0f, 0.0f, Sign * Entry.FoldDeg * Retract).Quaternion();
			Leg->SetActorRelativeRotation(Fold * Entry.RestRotation);
			// Once fully up (or down again): where the leg's bounds sit in the hull's frame (Y toward 0 = folded inward)
			const AActor* Hull = Leg->GetAttachParentActor();
			if (Hull && (Retract >= 1.0f || Retract <= 0.0f))
			{
				FVector Origin, Extent;
				Leg->GetActorBounds(false, Origin, Extent, true);
				const FVector Local = Hull->GetActorTransform().InverseTransformPosition(Origin);
				UE_LOG(LogShipNav, Log, TEXT("[Nav] Landing gear %s: leg at hull Y %+.0f cm, %s: its bounds' centre at hull (%.0f, %+.0f, %.0f) cm."),
					*GetNameSafe(Leg), Leg->GetRootComponent()->GetRelativeLocation().Y, Retract >= 1.0f ? TEXT("UP") : TEXT("down"), Local.X, Local.Y, Local.Z);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server

void UShipNavComponent::SetLaunchRoughness(float Scale)
{
	if (!HasServerAuthority())
	{
		return;
	}
	const float Clamped = FMath::Clamp(FMath::IsFinite(Scale) ? Scale : 1.0f, 0.0f, 3.0f);
	if (Clamped != LaunchRoughness)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: launch roughness %.2f -> %.2f."), LaunchRoughness, Clamped);
		LaunchRoughness = Clamped;
		TakeoffShakeRenewAt = 0.0;	// the next step's shake takes it
	}
}

void UShipNavComponent::SetTakeoffStep(ELaunchStep Step, const TCHAR* Why)
{
	if (ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this))
	{
		Launch->SetLaunchStep(Step, Why);
	}
}

bool UShipNavComponent::ReadLaunchPilot(double Now, float& OutPitch, float& OutLever) const
{
	if (HasFreshPilotInput(Now))
	{
		OutPitch = PilotInput.Pitch;
		OutLever = PilotInput.Throttle;
		return true;
	}
	// Hands off (stale input): the yoke centres, the lever stays where it was
	OutPitch = 0.0f;
	OutLever = Sim.ThrottleLever;
	return false;
}

void UShipNavComponent::StartTakeoffRoll(const TCHAR* Why)
{
	using namespace TTMShipNavTakeoffLocal;
	const double Now = GetServerNow();
	TakeoffStats = FShipTakeoffStats();
	TakeoffStats.StartServerTime = Now;

	// The runway centreline: the taxi line's end, along its last heading (the line ends lined up on the runway)
	const FShipTaxiRoute* Route = GetTaxiRoute();
	if (Route && Route->Points.Num() > 0 && Route->Headings.Num() == Route->Points.Num())
	{
		RunwayOriginM = Route->Points.Last();
		RunwayHeadingDeg = Route->Headings.Last();
	}
	else
	{
		RunwayOriginM = FVector2D(Sim.GroundX, Sim.GroundY);
		RunwayHeadingDeg = Sim.GroundHeadingDeg;
	}

	// The runway's end: walk the centreline until it leaves the tarmac (no tarmac in the level: a fixed length)
	const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(RunwayHeadingDeg)), FMath::Sin(FMath::DegreesToRadians(RunwayHeadingDeg)));
	RunwayEndAlongM = TakeoffRunwayFallbackM;
	if (const AShipExteriorRoot* Root = AShipExteriorRoot::Get(this))
	{
		float Along = 0.0f;
		while (Along < TakeoffRunwayScanMaxM && Root->IsOnTarmac(RunwayOriginM + Dir * (Along + TakeoffRunwayScanStepM)))
		{
			Along += TakeoffRunwayScanStepM;
		}
		RunwayEndAlongM = Along >= TakeoffRunwayScanMaxM ? TakeoffRunwayFallbackM : Along;
	}

	Sim.Speed = 0.0f;
	Sim.Throttle = Sim.ThrottleLever = 0.0f;
	Sim.Attitude = FRotator::ZeroRotator;
	Sim.PitchRate = Sim.YawRate = Sim.RollRate = 0.0f;
	Sim.NoseWheelDeg = 0.0f;
	Sim.TaxiBrake = 0.0f;
	Sim.AltitudeM = 0.0f;
	TakeoffNextSeamM = ActiveTuning.Taxi.SeamSpacingM;
	TakeoffNextSeamAt = 0.0;
	TakeoffNextShudderAt = 0.0;
	TakeoffShakeRenewAt = 0.0;
	EnterMode(EShipNavMode::TakeoffRoll, Why);
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: lined up at field (%.1f, %.1f) heading %+.1f deg; runway centreline from (%.1f, %.1f) at %+.1f deg, %.0f m of it; THROTTLE UP (AUTO %s)."),
		Sim.GroundX, Sim.GroundY, Sim.GroundHeadingDeg, RunwayOriginM.X, RunwayOriginM.Y, RunwayHeadingDeg, RunwayEndAlongM, TakeoffOnOff(Sim.bAutopilot));
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShipNavComponent::StepTakeoffRoll(float Dt, double Now)
{
	using namespace TTMShipNavTakeoffLocal;
	const FShipTakeoffTuning& K = ActiveTuning.Takeoff;
	const float Wheelbase = ActiveTuning.Taxi.WheelbaseM;

	// Nobody in the seat: AUTO. The backstops: AUTO for good (nobody threw the throttle up, or the roll goes nowhere).
	if (!PilotPawn && !bAutoWanted)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: the pilot seat is empty, AUTO takes the roll."));
		bAutoWanted = true;
	}
	const bool bRolling = TakeoffStats.RollStartedAt >= 0.0;
	const double WaitedS = Now - (bRolling ? TakeoffStats.RollStartedAt : TakeoffStats.StartServerTime);
	const double WaitLimitS = K.RollWaitSeconds * (bRolling ? TakeoffRollBackstopShare : 1.0f);
	if (!TakeoffStats.bRollBackstop && WaitedS > WaitLimitS)
	{
		TakeoffStats.bRollBackstop = true;
		bAutoWanted = true;
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] Takeoff: %.0f s %s: AUTO takes the roll for good (backstop)."),
			WaitedS, bRolling ? TEXT("rolling and still on the runway") : TEXT("lined up and nobody threw the throttle up"));
	}
	Sim.bAutopilot = bAutoWanted || IsAutoForcedNow();

	// Where she is on the runway
	const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(RunwayHeadingDeg)), FMath::Sin(FMath::DegreesToRadians(RunwayHeadingDeg)));
	const FVector2D RightDir(-Dir.Y, Dir.X);
	const FVector2D Mains(Sim.GroundX, Sim.GroundY);
	const float AlongM = static_cast<float>(FVector2D::DotProduct(Mains - RunwayOriginM, Dir));
	const float CrossM = static_cast<float>(FVector2D::DotProduct(Mains - RunwayOriginM, RightDir));
	const float RunwayLeftM = RunwayEndAlongM - (AlongM + Wheelbase);
	TakeoffStats.MaxCrossM = FMath::Max(TakeoffStats.MaxCrossM, FMath::Abs(CrossM));

	// The late rotate: rolling and not off with LateRotateRunwayM left: AUTO yanks her off (IsAutoForcedNow from now on)
	if (bRolling && !TakeoffStats.bLateRotate && RunwayLeftM <= K.LateRotateRunwayM)
	{
		TakeoffStats.bLateRotate = true;
		bAutoWanted = true;
		Sim.bAutopilot = true;
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] Takeoff: LATE ROTATE: %.0f m of runway left at %.1f m/s, nose up %.1f deg: AUTO yanks her off."),
			RunwayLeftM, Sim.Speed, Sim.Attitude.Pitch);
		FVector Forward, Right, Up;
		AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
		if (Volume && GetShipBasis(Forward, Right, Up) && K.LateRotateKickCmS > 0.0f)
		{
			const FVector Kick = (-Forward * (1.0f - TakeoffLateRotateUpShare) + Up * TakeoffLateRotateUpShare).GetSafeNormal() * K.LateRotateKickCmS * LaunchRoughness;
			Volume->KickAllLooseAs(EShipMotionImpulseKind::Kick, Kick, 15.0f, TakeoffLateRotateJolt);
		}
		if (TakeoffStats.RotatedAt < 0.0)
		{
			TakeoffStats.RotatedAt = Now;
			BroadcastTaxiEvent(ETaxiEvent::Rotated, 0, TEXT("the late rotate: AUTO yanked her off near the runway's end"));
		}
	}

	// ---- Controls: the lever and the pull ----
	float Lever = Sim.ThrottleLever;
	float Pull = 0.0f;
	float PitchRateLimit = K.RotatePitchRateDegS;
	if (Sim.bAutopilot)
	{
		Lever = (bRolling || Now - TakeoffStats.StartServerTime >= K.AutoRollDelaySeconds) ? 1.0f : 0.0f;
		const bool bRotate = TakeoffStats.bLateRotate || Sim.Speed >= K.RotateSpeedMs;
		Pull = bRotate ? 1.0f : 0.0f;
		PitchRateLimit = TakeoffStats.bLateRotate ? K.LateRotatePitchRateDegS : K.AutoRotatePitchRateDegS;
	}
	else
	{
		ReadLaunchPilot(Now, Pull, Lever);
	}
	Sim.YokePitch = Pull;
	Sim.YokeYaw = Sim.YokeRoll = 0.0f;

	// The engines spool to the lever
	Sim.ThrottleLever = FMath::Clamp(Lever, 0.0f, 1.0f);
	Sim.Throttle = FMath::FInterpConstantTo(Sim.Throttle, Sim.ThrottleLever, Dt, K.ThrottleSlewPerSecond);
	if (!bRolling && Sim.ThrottleLever >= TakeoffRollLeverStart)
	{
		TakeoffStats.RollStartedAt = Now;
		TakeoffStats.RunwayLeftAtRollM = RunwayLeftM;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: throttle up, the roll starts (%.0f m of runway ahead, AUTO %s, roughness %.2f)."),
			RunwayLeftM, TakeoffOnOff(Sim.bAutopilot), LaunchRoughness);
		BroadcastTaxiEvent(ETaxiEvent::RollStarted, -1, TEXT("throttle up"));
		SetTakeoffStep(ELaunchStep::TakeoffRoll, TEXT("throttle up on the runway"));
	}

	// Speed: the throttle pushes, idle coasts
	const float Accel = K.RollAccelMs2 * Sim.Throttle - (Sim.Throttle < 0.05f ? K.CoastDecelMs2 : 0.0f);
	const float SpeedBefore = Sim.Speed;
	Sim.Speed = FMath::Max(Sim.Speed + Accel * Dt, 0.0f);
	if (TakeoffStats.RotateSpeedAt < 0.0 && Sim.Speed >= K.RotateSpeedMs)
	{
		TakeoffStats.RotateSpeedAt = Now;
		BroadcastTaxiEvent(ETaxiEvent::RotateSpeed, -1, TEXT("ROTATE"));
	}

	// The nose: pulled back at rotate speed it comes up about the mains (at most GroundMaxPitchDeg on the wheels); let go,
	// it settles back on the nose wheel
	const float PitchBefore = static_cast<float>(Sim.Attitude.Pitch);
	const bool bArmed = TakeoffStats.bLateRotate || Sim.Speed >= K.RotateSpeedMs * TakeoffRotateArmShare;
	const float PitchRate = (bArmed && Pull > TakeoffPullDeadZone) ? Pull * PitchRateLimit : -K.RotatePitchRateDegS;
	const float Pitch = FMath::Clamp(PitchBefore + PitchRate * Dt, 0.0f, K.GroundMaxPitchDeg);
	Sim.Attitude = FRotator(Pitch, 0.0f, 0.0f);
	Sim.PitchRate = (Pitch - PitchBefore) / FMath::Max(Dt, KINDA_SMALL_NUMBER);
	TakeoffStats.MaxGroundPitchDeg = FMath::Max(TakeoffStats.MaxGroundPitchDeg, Pitch);
	if (TakeoffStats.RotatedAt < 0.0 && Pitch >= TakeoffRotatedPitchDeg)
	{
		TakeoffStats.RotatedAt = Now;
		BroadcastTaxiEvent(ETaxiEvent::Rotated, 1, Sim.bAutopilot ? TEXT("AUTO rotates") : TEXT("the pilot rotates"));
	}

	// Down the centreline: the heading eases back onto the runway (any line-up error is taken out on the roll)
	const float Correction = FMath::Clamp(-CrossM * TakeoffCentreGainDegPerM, -TakeoffCentreMaxDeg, TakeoffCentreMaxDeg);
	const float WantHeading = FRotator::NormalizeAxis(RunwayHeadingDeg + (Sim.Speed > 1.0f ? Correction : 0.0f));
	const float HeadingErr = FMath::FindDeltaAngleDegrees(Sim.GroundHeadingDeg, WantHeading);
	const float HeadingStep = Sim.Speed > 0.5f ? HeadingErr * FMath::Min(Dt / TakeoffHeadingTimeConstantS, 1.0f) : 0.0f;
	Sim.GroundHeadingDeg = FRotator::NormalizeAxis(Sim.GroundHeadingDeg + HeadingStep);
	Sim.YawRate = HeadingStep / FMath::Max(Dt, KINDA_SMALL_NUMBER);
	Sim.NoseWheelDeg = FMath::FInterpTo(Sim.NoseWheelDeg, 0.0f, Dt, 4.0f);
	const float StepM = 0.5f * (SpeedBefore + Sim.Speed) * Dt;
	const float Rad = FMath::DegreesToRadians(Sim.GroundHeadingDeg);
	Sim.GroundX += FMath::Cos(Rad) * StepM;
	Sim.GroundY += FMath::Sin(Rad) * StepM;
	TakeoffStats.RolledM += StepM;

	UpdateLaunchFelt(Dt, Now);

	// Lift-off: the nose up and the speed there (the late rotate lifts her off whatever the speed: AUTO's last resort)
	if (Pitch >= K.LiftOffPitchDeg && (TakeoffStats.bLateRotate || Sim.Speed >= K.RotateSpeedMs * TakeoffRotateArmShare))
	{
		TakeoffStats.LiftOffAt = Now;
		TakeoffStats.LiftOffSpeedMs = Sim.Speed;
		TakeoffStats.LiftOffRunwayLeftM = RunwayLeftM;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: LIFT-OFF at %.1f m/s, nose up %.1f deg, %.0f m rolled, %.0f m of runway left, %+.2f m off the centreline at most%s (AUTO %s)."),
			Sim.Speed, Pitch, TakeoffStats.RolledM, RunwayLeftM, TakeoffStats.MaxCrossM, TakeoffStats.bLateRotate ? TEXT(", LATE ROTATE") : TEXT(""),
			TakeoffOnOff(Sim.bAutopilot));
		BroadcastTaxiEvent(ETaxiEvent::LiftOff, -1, TakeoffStats.bLateRotate ? TEXT("off the runway (late)") : TEXT("off the runway"));
		SetTakeoffStep(ELaunchStep::Climb, TEXT("lift-off"));
		EnterMode(EShipNavMode::Climb, TEXT("lift-off"));
		if (AActor* Owner = GetOwner())
		{
			Owner->ForceNetUpdate();
		}
	}
}

void UShipNavComponent::StepClimb(float Dt, double Now)
{
	using namespace TTMShipNavTakeoffLocal;
	const FShipTakeoffTuning& K = ActiveTuning.Takeoff;

	if (!PilotPawn && !bAutoWanted)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: the pilot seat is empty, AUTO takes the climb."));
		bAutoWanted = true;
	}
	if (!TakeoffStats.bClimbBackstop && TakeoffStats.LiftOffAt >= 0.0 && Now - TakeoffStats.LiftOffAt > K.ClimbBackstopSeconds)
	{
		TakeoffStats.bClimbBackstop = true;
		bAutoWanted = true;
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] Takeoff: %.0f s after lift-off and only %.0f m up: AUTO takes the climb for good (backstop)."),
			Now - TakeoffStats.LiftOffAt, Sim.AltitudeM);
	}
	Sim.bAutopilot = bAutoWanted || IsAutoForcedNow();

	// ---- The nose ----
	const float PitchBefore = static_cast<float>(Sim.Attitude.Pitch);
	float Lever = Sim.ThrottleLever;
	float Pull = 0.0f;
	float WantRate = 0.0f;
	if (Sim.bAutopilot)
	{
		Lever = 1.0f;
		WantRate = FMath::Clamp((K.ClimbAutoPitchDeg - PitchBefore) * TakeoffAutoPitchGain, -K.ClimbPitchRateDegS, K.ClimbPitchRateDegS);
		Pull = WantRate / K.ClimbPitchRateDegS;
	}
	else
	{
		ReadLaunchPilot(Now, Pull, Lever);
		WantRate = (FMath::Abs(Pull) > TakeoffPullDeadZone ? Pull : 0.0f) * K.ClimbPitchRateDegS;
	}
	Sim.YokePitch = Pull;
	Sim.YokeYaw = Sim.YokeRoll = 0.0f;

	// The stall: over the band by StallMarginDeg; the nose drops by itself until back in the band
	const float StallAt = K.ClimbBandMaxDeg + K.StallMarginDeg;
	if (!TakeoffStats.bStalling && PitchBefore > StallAt)
	{
		TakeoffStats.bStalling = true;
		++TakeoffStats.StallCount;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: STALL at %.1f deg nose up, %.0f m/s, %.0f m up: the nose drops."), PitchBefore, Sim.Speed, Sim.AltitudeM);
		BroadcastTaxiEvent(ETaxiEvent::Stall, 1, TEXT("too steep: the stall"));
	}
	else if (TakeoffStats.bStalling && PitchBefore <= K.ClimbBandMaxDeg)
	{
		TakeoffStats.bStalling = false;
		BroadcastTaxiEvent(ETaxiEvent::Stall, 0, TEXT("back in the band"));
	}
	if (TakeoffStats.bStalling)
	{
		WantRate = -K.StallDropDegS;
	}
	const float Pitch = FMath::Clamp(PitchBefore + WantRate * Dt, K.ClimbMinPitchDeg, 80.0f);
	Sim.Attitude = FRotator(Pitch, 0.0f, 0.0f);
	Sim.PitchRate = (Pitch - PitchBefore) / FMath::Max(Dt, KINDA_SMALL_NUMBER);
	TakeoffStats.MaxClimbPitchDeg = FMath::Max(TakeoffStats.MaxClimbPitchDeg, Pitch);
	TakeoffStats.SecondsClimbing += Dt;
	if (Pitch >= K.ClimbBandMinDeg && Pitch <= K.ClimbBandMaxDeg)
	{
		TakeoffStats.SecondsInBand += Dt;
	}

	// ---- Speed: the throttle pushes; too steep bleeds it ----
	Sim.ThrottleLever = FMath::Clamp(Lever, 0.0f, 1.0f);
	Sim.Throttle = FMath::FInterpConstantTo(Sim.Throttle, Sim.ThrottleLever, Dt, K.ThrottleSlewPerSecond);
	const float Steep = FMath::Max(Pitch - K.ClimbBandMaxDeg, 0.0f) / K.StallMarginDeg;
	float Accel = Steep > 0.0f ? -K.ClimbSteepDecelMs2 * FMath::Min(Steep, 1.5f) : K.ClimbAccelMs2 * Sim.Throttle;
	if (Steep <= 0.0f && Sim.Throttle < 0.05f)
	{
		Accel -= K.CoastDecelMs2;
	}
	const float SpeedBefore = Sim.Speed;
	Sim.Speed = FMath::Clamp(Sim.Speed + Accel * Dt, TakeoffClimbMinSpeedMs, K.ClimbMaxSpeedMs);

	// ---- Up and away: the field drops and slides back (the heading stays on the runway's) ----
	const float MidSpeed = 0.5f * (SpeedBefore + Sim.Speed);
	const float MidPitchRad = FMath::DegreesToRadians(0.5f * (PitchBefore + Pitch));
	const float AltitudeBefore = Sim.AltitudeM;
	Sim.AltitudeM += MidSpeed * FMath::Sin(MidPitchRad) * Dt;
	const float HeadingErr = FMath::FindDeltaAngleDegrees(Sim.GroundHeadingDeg, RunwayHeadingDeg);
	const float HeadingStep = HeadingErr * FMath::Min(Dt / TakeoffHeadingTimeConstantS, 1.0f);
	Sim.GroundHeadingDeg = FRotator::NormalizeAxis(Sim.GroundHeadingDeg + HeadingStep);
	Sim.YawRate = HeadingStep / FMath::Max(Dt, KINDA_SMALL_NUMBER);
	const float Rad = FMath::DegreesToRadians(Sim.GroundHeadingDeg);
	const float StepM = MidSpeed * FMath::Cos(MidPitchRad) * Dt;
	Sim.GroundX += FMath::Cos(Rad) * StepM;
	Sim.GroundY += FMath::Sin(Rad) * StepM;

	UpdateLaunchFelt(Dt, Now);

	// The gear: up with the clunk (it folds on every machine from the altitude; the clunk is the server's)
	if (TakeoffStats.GearUpAt < 0.0 && Sim.AltitudeM >= K.GearUpEndAltitudeM)
	{
		TakeoffStats.GearUpAt = Now;
		if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
		{
			FVector Forward, Right, Up;
			if (GetShipBasis(Forward, Right, Up))
			{
				Volume->KickAllLooseAs(EShipMotionImpulseKind::NearMiss, Up * TakeoffGearClunkKickCmS, 5.0f, K.GearClunkJolt);
			}
		}
		BroadcastTaxiEvent(ETaxiEvent::GearUp, -1, TEXT("the gear is up (clunk)"));
	}

	// The cloud deck (E5's white-out) and the top
	if (TakeoffStats.PunchAt < 0.0 && AltitudeBefore < K.ClimbPunchAltitudeM && Sim.AltitudeM >= K.ClimbPunchAltitudeM)
	{
		TakeoffStats.PunchAt = Now;
		TakeoffStats.PunchFieldM = FVector2D(Sim.GroundX, Sim.GroundY);
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff: the cloud deck (Punch) at %.0f m up, the mains over field (%.0f, %.0f) m, %.0f m/s, nose up %.1f deg."),
			Sim.AltitudeM, Sim.GroundX, Sim.GroundY, Sim.Speed, Sim.Attitude.Pitch);
		SetTakeoffStep(ELaunchStep::Punch, TEXT("the cloud deck"));
	}
	if (Sim.AltitudeM >= K.ClimbTopAltitudeM)
	{
		FinishGroundLaunch(TEXT("the top of the climb"));
	}
}

void UShipNavComponent::FinishGroundLaunch(const TCHAR* Why)
{
	const double Now = GetServerNow();
	TakeoffStats.TopAt = Now;
	TakeoffStats.TopFieldM = FVector2D(Sim.GroundX, Sim.GroundY);
	TakeoffStats.EndReason = Why;
	if (TakeoffStats.bStalling)
	{
		TakeoffStats.bStalling = false;
		BroadcastTaxiEvent(ETaxiEvent::Stall, 0, TEXT("the climb ended"));
	}
	const double RollS = TakeoffStats.RollStartedAt >= 0.0 && TakeoffStats.LiftOffAt >= 0.0 ? TakeoffStats.LiftOffAt - TakeoffStats.RollStartedAt : -1.0;
	const double ClimbS = TakeoffStats.LiftOffAt >= 0.0 ? Now - TakeoffStats.LiftOffAt : -1.0;
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Takeoff done (%s): roll %.1f s, %.0f m, lift-off %.1f m/s with %.0f m left%s; climb %.1f s to %.0f m (%.0f m/s), in the band %.0f %%, steepest %.1f deg, %d stalls; felt at most %.2f g%s%s."),
		Why, RollS, TakeoffStats.RolledM, TakeoffStats.LiftOffSpeedMs, TakeoffStats.LiftOffRunwayLeftM, TakeoffStats.bLateRotate ? TEXT(" (LATE ROTATE)") : TEXT(""),
		ClimbS, Sim.AltitudeM, Sim.Speed, TakeoffStats.SecondsClimbing > 0.0f ? 100.0f * TakeoffStats.SecondsInBand / TakeoffStats.SecondsClimbing : 0.0f,
		TakeoffStats.MaxClimbPitchDeg, TakeoffStats.StallCount, TakeoffStats.MaxFeltG,
		TakeoffStats.bRollBackstop ? TEXT(", AUTO took the roll (backstop)") : TEXT(""), TakeoffStats.bClimbBackstop ? TEXT(", AUTO took the climb (backstop)") : TEXT(""));

	// The field stays where the climb left it (E5 covers the swap with the white-out); Ascent starts from rest as before,
	// its nose-up easing off (StepAscent)
	Sim.Speed = 0.0f;
	Sim.YawRate = 0.0f;
	EnterMode(EShipNavMode::Ascent, Why);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShipNavComponent::UpdateLaunchFelt(float Dt, double Now)
{
	using namespace TTMShipNavTakeoffLocal;
	const FShipNavTuning& NT = ActiveTuning;
	const FShipTakeoffTuning& K = NT.Takeoff;
	const FShipFeltMotionTuning& F = NT.FeltMotion;

	// The push and the floor tilt: the same sample every client draws its player drift from (no roughness in it, so the
	// two sides agree); bodies slide through the volume's nav felt motion
	const FShipFeltSample Sample = ComputeShipFeltSample(Sim, NT);
	FeltPushShip = Sample.PushShipCmS2;
	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	FVector Forward, Right, Up;
	const bool bBasis = GetShipBasis(Forward, Right, Up);
	const FVector World = bBasis ? Forward * FeltPushShip.X + Right * FeltPushShip.Y : FVector::ZeroVector;
	if (Volume)
	{
		Volume->SetNavFeltMotion(World, F);
	}
	const float FeltG = static_cast<float>(FeltPushShip.Size2D()) / TakeoffGravityCmS2;
	TakeoffStats.MaxFeltG = FMath::Max(TakeoffStats.MaxFeltG, FeltG);
	if (!Volume || !bBasis)
	{
		return;
	}

	// Standing passengers stumble aft on the push (seated and belted ones hold on)
	if (F.PassengerSwayG > 0.0f && FeltG >= F.PassengerSwayG && Now - LastSwayTime >= F.PassengerSwayCooldownSeconds)
	{
		LastSwayTime = Now;
		Volume->NotifyPassengerSway(World, FeltG / F.PassengerSwayG);
	}

	// The shake (jolts and the camera; no aft push of its own), renewed so it lasts as long as the roll and the climb. The
	// booster's own shake (gameplay, at Ascent) replaces it.
	const bool bRolling = Sim.Mode == EShipNavMode::Climb || TakeoffStats.RollStartedAt >= 0.0;
	if (bRolling && Now >= TakeoffShakeRenewAt)
	{
		const bool bFirst = TakeoffShakeRenewAt <= 0.0;
		TakeoffShakeRenewAt = Now + TakeoffShakeRenewSeconds;
		FShipShakeParams Shake = Volume->GetLaunchShakeTuning();
		Shake.AftAccelG = 0.0f;
		Shake.Intensity *= (Sim.Mode == EShipNavMode::Climb ? K.ClimbShakeIntensity : K.RollShakeIntensity) * LaunchRoughness;
		Shake.DurationSeconds = TakeoffShakeSeconds;
		Shake.RampUpSeconds = bFirst ? TakeoffShakeRampUpSeconds : 0.0f;
		Shake.RampDownSeconds = 2.0f;
		if (Shake.Intensity > 0.0f)
		{
			Volume->StartLaunchShake(Shake);
		}
	}

	// Runway seams on the wheels: faster with speed (never more often than TakeoffSeamMinIntervalS)
	if (Sim.Mode == EShipNavMode::TakeoffRoll && NT.Taxi.SeamJolt > 0.0f && NT.Taxi.SeamSpacingM > 0.0f
		&& TakeoffStats.RolledM >= TakeoffNextSeamM)
	{
		TakeoffNextSeamM = (FMath::FloorToFloat(TakeoffStats.RolledM / NT.Taxi.SeamSpacingM) + 1.0f) * NT.Taxi.SeamSpacingM;
		if (Now >= TakeoffNextSeamAt)
		{
			TakeoffNextSeamAt = Now + TakeoffSeamMinIntervalS;
			Volume->PlayCameraJolt(NT.Taxi.SeamJolt * FMath::Clamp(0.5f + Sim.Speed / K.RotateSpeedMs, 0.5f, 1.5f) * FMath::Max(LaunchRoughness, 0.5f));
		}
	}

	// Too steep in the climb: the shudder (a small rattle, Kick strength under 0.5, and the camera)
	if (Sim.Mode == EShipNavMode::Climb && Sim.Attitude.Pitch > K.ClimbBandMaxDeg && Now >= TakeoffNextShudderAt)
	{
		TakeoffNextShudderAt = Now + TakeoffShudderIntervalS * Random.FRandRange(0.8f, 1.2f);
		const FVector Side = Right * Random.FRandRange(-0.3f, 0.3f);
		Volume->KickAllLooseAs(EShipMotionImpulseKind::NearMiss, (Up + Side).GetSafeNormal() * TakeoffShudderKickCmS, 5.0f,
			TakeoffShudderJolt * (TakeoffStats.bStalling ? 1.5f : 1.0f));
	}
}
