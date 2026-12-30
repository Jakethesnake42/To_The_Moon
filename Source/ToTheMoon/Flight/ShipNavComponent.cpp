// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/ShipNavComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonPlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "HAL/IConsoleManager.h"
#include "Vitals/CrewVitalsComponent.h"

namespace TTMShipNavLocal
{
	/** The sim's fixed step: 30 Hz, the same rate the game state replicates at. */
	constexpr float NavStepSeconds = 1.0f / 30.0f;

	/** Clients render this far behind the newest snapshot (3 steps) and extrapolate at most NavMaxExtrapolateSeconds. */
	constexpr double NavInterpDelaySeconds = 0.1;
	constexpr double NavMaxExtrapolateSeconds = 0.2;
	constexpr double NavClockSnapSeconds = 0.5;
	constexpr int32 NavMaxSnapshots = 32;

	/** Pilot input older than this counts as hands off the yoke (lost packets, a frozen client). */
	constexpr double NavPilotInputStaleSeconds = 0.5;

	/** Without an AutoAdvanceSeconds on the Cruise entry the leg is drawn this long (s), but the director ends Cruise. */
	constexpr float NavFallbackLegSeconds = 45.0f;

#if !UE_BUILD_SHIPPING
	/** Tests (not in Shipping): the Cruise time limit in seconds of leg time instead of LegBackstopMultiplier x the AUTO leg. */
	TAutoConsoleVariable<float> CVarShipNavCruiseLimitSeconds(TEXT("ttm.Nav.CruiseLimitSeconds"), 0.0f,
		TEXT("Tests: the Cruise leg's time limit (s of leg time); 0 = LegBackstopMultiplier x the AUTO leg (4x). Not in Shipping."));
#endif

	/** The fuel burnt per second for the speed (percent/s; SpeedRatio = speed / AUTO speed, LegRate = the leg's per-second
	 *  burn, LegFuelPercentOnAuto / its seconds). On the Cruise leg: LegRate x speed cubed (faster costs more per km). Off
	 *  the leg (the Boarding-pass Check, In-flight Events, the docking approach) the leg's budget is not spent: AUTO speed
	 *  or slower is free and only the surplus costs, LegRate x (cube - 1) x OffLegOverspeedBurnScale, capped at
	 *  OffLegMaxBurnPercentPerMinute. The tank then reads 100 - launch - leg at the dock (25 % with the defaults,
	 *  Economy.md's arrival level) whatever the phases around the leg last, and a full-throttle Check costs about 15 %. */
	float NavSpeedFuelBurn(float LegRate, float SpeedRatio, bool bOnLeg, const FShipNavTuning& T)
	{
		const float Cubed = SpeedRatio * SpeedRatio * SpeedRatio;
		if (bOnLeg)
		{
			return LegRate * Cubed;
		}
		return FMath::Min(LegRate * FMath::Max(0.0f, Cubed - 1.0f) * T.OffLegOverspeedBurnScale, T.OffLegMaxBurnPercentPerMinute / 60.0f);
	}

	/** "Lined up" for the AUTO schedule at the start of Cruise. */
	constexpr float NavAlignedOffsetM = 1.0f;
	constexpr float NavAlignedAngleDeg = 1.0f;

	/** AUTO off schedule brings the speed back to cruise with a fore/aft felt push of at most this share of CalmG, so
	 *  pressing AUTO after fast (or slow) manual flight never wakes the hold (finding 5 of the F2 review). */
	constexpr float NavAutoSettleCalmShare = 0.8f;

	/** ...but never slower than this (m/s^2), so a CalmG of 0 cannot leave AUTO stuck at the wrong speed. */
	constexpr float NavAutoSettleMinMs2 = 2.0f;

	FString FormatNavClock(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Total / 60, Total % 60);
	}

	const TCHAR* NavModeName(EShipNavMode Mode)
	{
		switch (Mode)
		{
		case EShipNavMode::Parked:	return TEXT("Parked");
		case EShipNavMode::Ascent:	return TEXT("Ascent");
		case EShipNavMode::Flight:	return TEXT("Flight");
		case EShipNavMode::Docking:	return TEXT("Docking");
		case EShipNavMode::Docked:	return TEXT("Docked");
		case EShipNavMode::Taxi:	return TEXT("Taxi");
		case EShipNavMode::TakeoffRoll:	return TEXT("TakeoffRoll");
		case EShipNavMode::Climb:	return TEXT("Climb");
		default:					return TEXT("?");
		}
	}

	float ApproachExp(float Dt, float TimeConstant)
	{
		return 1.0f - FMath::Exp(-Dt / FMath::Max(TimeConstant, KINDA_SMALL_NUMBER));
	}

	/** Same resting state (the time stamp aside): a parked or docked ship does not resend every step. */
	bool NavRestingStateSame(const FShipNavNetState& A, const FShipNavNetState& B)
	{
		return A.Mode == B.Mode && A.bAutopilot == B.bAutopilot && A.bOnSchedule == B.bOnSchedule && A.bInLaneWall == B.bInLaneWall
			&& A.WallBumpCount == B.WallBumpCount && A.SnapCount == B.SnapCount
			&& A.Distance == B.Distance && A.Lateral == B.Lateral && A.Vertical == B.Vertical && A.Speed == B.Speed
			&& A.Attitude.Equals(B.Attitude, 0.0) && A.Throttle == B.Throttle && A.ThrottleLever == B.ThrottleLever
			&& A.YokePitch == B.YokePitch && A.YokeYaw == B.YokeYaw && A.YokeRoll == B.YokeRoll && A.FuelPercent == B.FuelPercent
			&& A.GroundX == B.GroundX && A.GroundY == B.GroundY && A.GroundHeadingDeg == B.GroundHeadingDeg
			&& A.NoseWheelDeg == B.NoseWheelDeg && A.TaxiBrake == B.TaxiBrake && A.bOnGrass == B.bOnGrass
			&& A.AltitudeM == B.AltitudeM;
	}
}

UShipNavComponent::UShipNavComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(true);
}

UShipNavComponent* UShipNavComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UShipNavComponent>() : nullptr;
}

void UShipNavComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UShipNavComponent, NetState);
	DOREPLIFETIME(UShipNavComponent, LegInfo);
	DOREPLIFETIME(UShipNavComponent, PilotPawn);
	DOREPLIFETIME(UShipNavComponent, ReplicatedTuning);
	DOREPLIFETIME(UShipNavComponent, ScriptedRoll);
	DOREPLIFETIME(UShipNavComponent, DockOperatorPawn);
	DOREPLIFETIME(UShipNavComponent, LastDockContact);
	DOREPLIFETIME(UShipNavComponent, FlyDamage);
	DOREPLIFETIME(UShipNavComponent, KnockedEdgePosts);
}

void UShipNavComponent::BeginPlay()
{
	Super::BeginPlay();

	// Seed "last shown" from what already arrived (Docs/Gotchas.md: one-shot events from replicated state)
	bShownAutopilot = NetState.bAutopilot;
	ShownWallBumpCount = NetState.WallBumpCount;
	ShownDockPhase = NetState.Mode == EShipNavMode::Docking ? NetState.DockPhase : EShipDockPhase::None;
	ShownDockController = NetState.Mode == EShipNavMode::Docking ? NetState.DockController : EShipDockController::None;
	ShownDockContactSerial = LastDockContact.Serial;
	ShownFlyDamage = FlyDamage;
	RenderState = NetState;

	if (!HasServerAuthority())
	{
		return;
	}

	LoadTuning(EMissionRunType::Cargo);
	Random.Initialize(FMath::Rand());
	ResetForNewMission();

	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		Director->OnMissionStarted.AddDynamic(this, &UShipNavComponent::HandleMissionStarted);
		Director->OnPhaseChanged.AddDynamic(this, &UShipNavComponent::HandlePhaseChanged);
	}
	else
	{
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] No mission director on the game state: the nav state stays parked."));
	}
}

void UShipNavComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (APawn* Bound = BoundPilot.Get())
	{
		Bound->OnDestroyed.RemoveDynamic(this, &UShipNavComponent::HandlePilotDestroyed);
	}
	BoundPilot.Reset();
	if (APawn* BoundOperator = BoundDockOperator.Get())
	{
		BoundOperator->OnDestroyed.RemoveDynamic(this, &UShipNavComponent::HandleDockOperatorDestroyed);
	}
	BoundDockOperator.Reset();

	Super::EndPlay(EndPlayReason);
}

bool UShipNavComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UShipNavComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

EMissionPhase UShipNavComponent::GetCurrentPhase() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return Director ? Director->GetCurrentPhase() : EMissionPhase::None;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission hooks

void UShipNavComponent::LoadTuning(EMissionRunType RunType)
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);

	ActiveTuning = Template->FlightTuning;
	ActiveTuning.Sanitize();
	ReplicatedTuning = ActiveTuning;	// clients work out the felt motion and camera with the same numbers

	LegInfo.LaneHalfWidthM = ActiveTuning.LaneHalfWidthM;
	LegInfo.LaneHalfHeightM = ActiveTuning.LaneHalfHeightM;
	LegInfo.AutoCruiseSpeedMs = ActiveTuning.AutoCruiseSpeedMs;
	LegInfo.MaxSpeedMs = ActiveTuning.MaxSpeedMs;
}

void UShipNavComponent::HandleMissionStarted(EMissionRunType RunType)
{
	LoadTuning(RunType);
	Random.Initialize(FMath::Rand());
	ResetForNewMission();
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Mission start: parked on the pad, AUTO on, fuel %.0f%%, drift bias %+.2f deg/s."),
		ActiveTuning.StartFuelPercent, DriftBiasDegS);
}

void UShipNavComponent::ResetForNewMission()
{
	const bool bMoved = Sim.Mode != EShipNavMode::Parked || Sim.Distance != 0.0f || !Sim.Attitude.IsNearlyZero() || Sim.HasGroundPose();

	FShipNavNetState Fresh;
	Fresh.WallBumpCount = Sim.WallBumpCount;
	Fresh.SnapCount = Sim.SnapCount + (bMoved ? 1 : 0);
	Fresh.Mode = EShipNavMode::Parked;
	Fresh.FuelPercent = ActiveTuning.StartFuelPercent;
	Fresh.bAutopilot = true;
	Sim = Fresh;

	bAutoWanted = true;
	LegInfo.bLegActive = false;
	LegInfo.bLegEndsCruise = false;
	LegInfo.LegStartDistance = 0.0f;
	LegInfo.LegLength = 0.0f;
	LegInfo.LegSeconds = 0.0f;
	LegInfo.LegEndServerTime = 0.0;
	LegInfo.DockDistance = 0.0f;
	LegInfo.AscentStartServerTime = 0.0;
	LegInfo.bAscentFromClimb = false;

	PilotInput = FShipPilotInput();
	PilotInputServerTime = -1.0;
	bDebugInputHeld = false;
	Wobble = WobbleTarget = WobbleTimeLeft = FVector::ZeroVector;
	DriftBiasDegS = ActiveTuning.DriftBiasDegS * (Random.FRand() < 0.5f ? -1.0f : 1.0f);
	bLateralWallContact = bVerticalWallContact = false;
	bHardManoeuvreArmed = true;
	bOutOfFuelAnnounced = false;
	FeltPushShip = FVector::ZeroVector;
	LastSwayTime = -100.0;
	StepAccumulator = 0.0;
	TaxiStats = FShipTaxiStats();
	TaxiRouteHint = -1;
	bSkipGroundPending = false;
	bTaxiAutoLastStep = false;
	bTaxiTakeoverHold = false;
	TaxiTakeoverAt = -1.0;
	TaxiTakeoverWheelDeg = 0.0f;
	bTakeoffCleared = false;
	TakeoffStats = FShipTakeoffStats();
	LaunchRoughness = 1.0f;
	if (KnockedEdgePosts.Num() > 0)
	{
		// A new mission: the ground crew stand the posts up again
		KnockedEdgePosts.Reset();
		ApplyKnockedEdgePosts();
	}
	StopScriptedRoll(TEXT("mission reset"));
	ResetDockingState();
	ResetFlyDamageState();
	if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
	{
		Volume->SetNavFeltMotion(FVector::ZeroVector, ActiveTuning.FeltMotion);
	}

	BroadcastAutopilotIfChanged();
}

void UShipNavComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	// LaunchNow's skip is for the Launch that follows it: a refused or abandoned launch must not skip the next one's taxi
	if (NewPhase != EMissionPhase::Launch && bSkipGroundPending)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Ground skip dropped: the phase went to %d, not Launch."), static_cast<int32>(NewPhase));
		bSkipGroundPending = false;
	}

	switch (NewPhase)
	{
	case EMissionPhase::None:
	case EMissionPhase::Boarding:
	case EMissionPhase::PreflightChecks:
		// Anything left of a flight (MissionStart has just reset all of this when a new mission's Boarding comes here, so a
		// fresh mission is not reset twice: that would roll the drift bias again)
		if (Sim.Mode != EShipNavMode::Parked || Sim.HasGroundPose() || Sim.Distance != 0.0f || LegInfo.AscentStartServerTime > 0.0
			|| bTakeoffCleared || LaunchRoughness != 1.0f || KnockedEdgePosts.Num() > 0 || TaxiStats.StartServerTime >= 0.0
			|| TakeoffStats.StartServerTime >= 0.0)
		{
			// Only a debug jump backwards gets here (MissionJump Boarding after Cruise): back on the pad as at MissionStart,
			// so nothing of the abandoned flight carries into the next one (the Ascent clock, the takeoff clearance, the
			// taxi and takeoff stats, a gyro-off run's rough roll, the knocked edge posts). The fuel is kept: a jump is not
			// a refuel.
			UE_LOG(LogShipNav, Log, TEXT("[Nav] %s -> Parked (jumped back to phase %d): the full mission-start reset, fuel kept at %.0f%%."),
				TTMShipNavLocal::NavModeName(Sim.Mode), static_cast<int32>(NewPhase), Sim.FuelPercent);
			const float Fuel = Sim.FuelPercent;
			ResetForNewMission();
			Sim.FuelPercent = Fuel;
		}
		break;

	case EMissionPhase::Launch:
		// Earth launch E1: off-block starts a taxi when the level has a field; LaunchNow (ServerSkipGround before this)
		// and levels without one go straight to the climb
		if (Sim.Mode == EShipNavMode::Parked && !bSkipGroundPending && CanGroundLaunch())
		{
			StartTaxi(TEXT("Launch: off-block"));
		}
		else if (!Sim.IsGroundLaunchMode())
		{
			EnterMode(EShipNavMode::Ascent, bSkipGroundPending ? TEXT("Launch, ground skipped") : TEXT("Launch"));
		}
		bSkipGroundPending = false;
		break;

	case EMissionPhase::TicketCheck:
		EnterMode(EShipNavMode::Flight, TEXT("Boarding-pass Check"));
		break;

	case EMissionPhase::Cruise:
		StartCruiseLeg();
		break;

	case EMissionPhase::InFlightEvents:
		LegInfo.bLegActive = false;
		Sim.bOnSchedule = false;
		EnterMode(EShipNavMode::Flight, TEXT("In-flight Events"));
		break;

	case EMissionPhase::Arrival:
		StartDockingApproach();
		break;

	case EMissionPhase::CargoUnload:
	case EMissionPhase::ShoreLeave:
	case EMissionPhase::Refuel:
	case EMissionPhase::Payout:
	case EMissionPhase::Complete:
		if (Sim.Mode != EShipNavMode::Docked)
		{
			// V3 (physics-netcode): a jump here out of flight (the all-dead end, the F7D.5b berth refusal, a debug jump)
			// ends the flight at once. The cabin must not feel that: no kick, jolt or motion impulse, the felt push fades and
			// anything still sliding eases to a stop (AShipInteriorVolume::BeginShipCalm)
			if (Sim.Mode != EShipNavMode::Parked && HasServerAuthority())
			{
				if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
				{
					Volume->BeginShipCalm(0.0f, FName(*FString::Printf(TEXT("flight ended from %s"), TTMShipNavLocal::NavModeName(Sim.Mode))));
				}
				StopScriptedRoll(TEXT("flight ended"));
			}
			DockAtOnce(TEXT("docked phase"));
		}
		break;

	default:
		break;
	}
}

void UShipNavComponent::EnterMode(EShipNavMode NewMode, const TCHAR* Why)
{
	if (Sim.Mode != NewMode)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] %s -> %s (%s). Distance %.0f m, speed %.0f m/s."),
			TTMShipNavLocal::NavModeName(Sim.Mode), TTMShipNavLocal::NavModeName(NewMode), Why, Sim.Distance, Sim.Speed);
	}

	// A debug jump into flight skips the climb: start at AUTO speed (E4: from the roll or the climb too, level, not at the
	// climb's 450 m/s with the nose 25 deg up)
	if ((NewMode == EShipNavMode::Flight) && (Sim.Mode == EShipNavMode::Parked || Sim.Mode == EShipNavMode::Docked || Sim.Mode == EShipNavMode::Taxi
		|| Sim.Mode == EShipNavMode::TakeoffRoll || Sim.Mode == EShipNavMode::Climb))
	{
		Sim.Speed = ActiveTuning.AutoCruiseSpeedMs;
		Sim.Throttle = Sim.ThrottleLever = GetAutoThrottle();
		if (Sim.Mode == EShipNavMode::TakeoffRoll || Sim.Mode == EShipNavMode::Climb)
		{
			Sim.Attitude = FRotator::ZeroRotator;
			Sim.PitchRate = Sim.YawRate = Sim.RollRate = 0.0f;
			Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;
			TakeoffStats.bStalling = false;
		}
	}
	// F7: a debug jump back into flight from the docking or the dock (tail-first): nose forward again, at once
	if (NewMode == EShipNavMode::Flight && (Sim.Mode == EShipNavMode::Docking || Sim.Mode == EShipNavMode::Docked)
		&& FMath::Abs(Sim.Attitude.Yaw) > ActiveTuning.MaxYawOffRouteDeg)
	{
		Sim.Attitude = FRotator::ZeroRotator;
		Sim.PitchRate = Sim.YawRate = Sim.RollRate = 0.0f;
		Sim.Lateral = Sim.Vertical = 0.0f;
		Sim.Speed = FMath::Max(Sim.Speed, ActiveTuning.AutoCruiseSpeedMs);
		++Sim.SnapCount;
	}
	// F7: leaving Docking ends the docking state (the events fire from SetDockPhase)
	if (NewMode != EShipNavMode::Docking && Sim.Mode == EShipNavMode::Docking)
	{
		SetDockPhase(EShipDockPhase::None, Why);
		SetDockController(EShipDockController::None, Why);
		bDockAutoHasPlan = false;
		bDockHardDockRelatch = false;
	}
	// The climb ends at cruise speed with the lever at full: AUTO takes over at its cruise throttle at once. Slewing the
	// real throttle down from full would briefly target top speed, a felt push aft on AUTO (F2: AUTO stays calm).
	if (NewMode == EShipNavMode::Flight && Sim.Mode == EShipNavMode::Ascent)
	{
		Sim.Throttle = GetAutoThrottle();
	}
	// Earth launch E5: the sky after the swap and the booster's delay count from here (replicated with the leg info)
	if (NewMode == EShipNavMode::Ascent && Sim.Mode != EShipNavMode::Ascent)
	{
		LegInfo.AscentStartServerTime = GetServerNow();
		LegInfo.bAscentFromClimb = Sim.Mode == EShipNavMode::Climb;
	}
	// The scripted roll only runs in Flight
	if (NewMode != EShipNavMode::Flight)
	{
		StopScriptedRoll(TEXT("left Flight"));
	}

	// AUTO can only be off in Flight, (F7) the docking approach and (E1) the taxi: every other mode (the climb, the pad, the
	// dock) puts it back on. Entering Docking keeps the pilot's choice: if AUTO is off the pilot flies the approach. The taxi
	// starts on AUTO (the pilot takes over with the yoke).
	// E4: the roll and the climb keep the pilot's choice too (whoever taxied her flies her off)
	if (NewMode != EShipNavMode::Flight && NewMode != EShipNavMode::Docking && NewMode != EShipNavMode::TakeoffRoll
		&& NewMode != EShipNavMode::Climb && !bAutoWanted)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] AUTO back on for %s."), TTMShipNavLocal::NavModeName(NewMode));
		bAutoWanted = true;
	}

	Sim.Mode = NewMode;
	Sim.bAutopilot = bAutoWanted || IsAutoForcedNow();
	if (NewMode != EShipNavMode::Flight)
	{
		Sim.bOnSchedule = false;
		Sim.bInLaneWall = false;
		bLateralWallContact = bVerticalWallContact = false;
	}
	BroadcastAutopilotIfChanged();
}

void UShipNavComponent::StartCruiseLeg()
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		return;
	}

	EnterMode(EShipNavMode::Flight, TEXT("Cruise"));

	const FMissionPhaseState& PhaseState = Director->GetPhaseState();
	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	const float AutoSeconds = Phases.IsValidIndex(PhaseState.PhaseIndex) ? Phases[PhaseState.PhaseIndex].AutoAdvanceSeconds : 0.0f;

	// The nav state ends Cruise on arrival distance instead of the director's timer
	const bool bTakeOver = AutoSeconds > 0.0f && Director->SuspendAutoAdvance(PhaseState.PhaseSerial);
	const double Now = GetServerNow();

	LegInfo.LegSeconds = AutoSeconds > 0.0f ? AutoSeconds : TTMShipNavLocal::NavFallbackLegSeconds;

	// F4: a leg with an asteroid field lasts at least the field's Cruise time (cargo 45 -> 90 s); only when the nav ends
	// Cruise itself (otherwise the director's timer would end it first)
	UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const float FieldFloorSeconds = (Field && bTakeOver) ? Field->GetCruiseSecondsFloor() : 0.0f;
	if (FieldFloorSeconds > LegInfo.LegSeconds)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Cruise with an asteroid field: AUTO leg %.0f s -> %.0f s."), LegInfo.LegSeconds, FieldFloorSeconds);
		LegInfo.LegSeconds = FieldFloorSeconds;
	}
	LegInfo.LegLength = ActiveTuning.AutoCruiseSpeedMs * LegInfo.LegSeconds;
	LegInfo.LegStartDistance = Sim.Distance;
	LegInfo.LegStartServerTime = Now;
	LegInfo.LegEndServerTime = 0.0;
	LegInfo.bLegActive = true;
	LegInfo.bLegEndsCruise = bTakeOver;
	LegPhaseSerial = PhaseState.PhaseSerial;

	// The docking stop (F7): the leg end, In-flight Events at AUTO speed, then the berth ApproachStartRangeM ahead when
	// Arrival starts (the approach funnel and gate are measured back from it)
	float InFlightSeconds = 0.0f;
	for (int32 Index = PhaseState.PhaseIndex + 1; Index < Phases.Num() && Phases[Index].Phase != EMissionPhase::Arrival; ++Index)
	{
		InFlightSeconds += Phases[Index].AutoAdvanceSeconds;
	}
	LegInfo.DockDistance = LegInfo.LegStartDistance + LegInfo.LegLength
		+ ActiveTuning.AutoCruiseSpeedMs * InFlightSeconds + ActiveTuning.Docking.ApproachStartRangeM;

	// On AUTO and lined up (the normal case after the climb): the leg runs on rails and takes exactly LegSeconds
	const bool bAligned = FMath::Abs(Sim.Lateral) < TTMShipNavLocal::NavAlignedOffsetM && FMath::Abs(Sim.Vertical) < TTMShipNavLocal::NavAlignedOffsetM
		&& FMath::Abs(Sim.Attitude.Pitch) < TTMShipNavLocal::NavAlignedAngleDeg && FMath::Abs(Sim.Attitude.Yaw) < TTMShipNavLocal::NavAlignedAngleDeg
		&& FMath::Abs(Sim.Attitude.Roll) < TTMShipNavLocal::NavAlignedAngleDeg;
	Sim.bOnSchedule = Sim.bAutopilot && bAligned;
	if (Sim.bOnSchedule)
	{
		Sim.Speed = LegInfo.LegLength / LegInfo.LegSeconds;
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	UE_LOG(LogShipNav, Log, TEXT("[Nav] Cruise leg: %.0f m (%.0f s at AUTO %.0f m/s), %s, %s. Dock stop at %.0f m."),
		LegInfo.LegLength, LegInfo.LegSeconds, ActiveTuning.AutoCruiseSpeedMs,
		bTakeOver ? TEXT("arrival distance ends Cruise") : TEXT("the director's timer ends Cruise (no AutoAdvanceSeconds)"),
		Sim.bOnSchedule ? TEXT("AUTO on schedule") : (Sim.bAutopilot ? TEXT("AUTO, off schedule") : TEXT("manual")),
		LegInfo.DockDistance);

	if (Field)
	{
		Field->OnCruiseLegStarted(LegInfo, Sim);
	}
}

void UShipNavComponent::DockAtOnce(const TCHAR* Why)
{
	// Docked where the approach would have stopped (MissionNext mid-docking), or right here (no flight, or overflown)
	LegInfo.DockDistance = FMath::Max(LegInfo.DockDistance, Sim.Distance);

	// F7: docked tail-first (the berth behind the rear door)
	const FRotator DockedAttitude(0.0f, 180.0f, 0.0f);
	const bool bJump = FMath::Abs(Sim.Distance - LegInfo.DockDistance) > 1.0f || !Sim.Attitude.Quaternion().Equals(DockedAttitude.Quaternion(), 0.01)
		|| FMath::Abs(Sim.Lateral) > 1.0f || FMath::Abs(Sim.Vertical) > 1.0f;

	LegInfo.bLegActive = false;
	Sim.Distance = LegInfo.DockDistance;
	Sim.Lateral = Sim.Vertical = 0.0f;
	Sim.Speed = 0.0f;
	Sim.Attitude = DockedAttitude;
	Sim.DockClosingMs = 0.0f;
	Sim.DockStickRight = Sim.DockStickUp = Sim.DockLeverMs = 0.0f;
	Sim.bDockCough = false;
	Sim.PitchRate = Sim.YawRate = Sim.RollRate = 0.0f;
	Sim.Throttle = Sim.ThrottleLever = 0.0f;
	Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;
	if (bJump)
	{
		++Sim.SnapCount;
	}
	EnterMode(EShipNavMode::Docked, Why);

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: cockpit

bool UShipNavComponent::SetPilot(APawn* Pawn)
{
	if (!HasServerAuthority() || !Pawn)
	{
		return false;
	}
	if (PilotPawn == Pawn)
	{
		return true;
	}

	if (APawn* Old = BoundPilot.Get())
	{
		Old->OnDestroyed.RemoveDynamic(this, &UShipNavComponent::HandlePilotDestroyed);
	}

	PilotPawn = Pawn;
	BoundPilot = Pawn;
	Pawn->OnDestroyed.AddUniqueDynamic(this, &UShipNavComponent::HandlePilotDestroyed);

	// Hands on, but nothing moves until the first packet: the lever stays where it is
	PilotInput = FShipPilotInput();
	PilotInput.Throttle = Sim.ThrottleLever;
	PilotInputServerTime = -1.0;
	bDebugInputHeld = false;

	UE_LOG(LogShipNav, Log, TEXT("[Nav] %s takes the pilot seat (AUTO %s)."), *GetNameSafe(Pawn->GetPlayerState()), Sim.bAutopilot ? TEXT("on") : TEXT("off"));

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnPilotChanged.Broadcast(PilotPawn);
	return true;
}

void UShipNavComponent::ClearPilot(APawn* Pawn)
{
	if (!HasServerAuthority() || !PilotPawn || (Pawn && Pawn != PilotPawn))
	{
		return;
	}

	if (APawn* Old = BoundPilot.Get())
	{
		Old->OnDestroyed.RemoveDynamic(this, &UShipNavComponent::HandlePilotDestroyed);
	}
	BoundPilot.Reset();

	UE_LOG(LogShipNav, Log, TEXT("[Nav] %s leaves the pilot seat (AUTO %s%s)."), *GetNameSafe(PilotPawn->GetPlayerState()),
		Sim.bAutopilot ? TEXT("on") : TEXT("off"), Sim.bAutopilot ? TEXT("") : TEXT(": the ship will drift"));

	PilotPawn = nullptr;
	PilotInput.Pitch = PilotInput.Yaw = PilotInput.Roll = 0.0f;
	PilotInputServerTime = -1.0;
	bDebugInputHeld = false;

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnPilotChanged.Broadcast(nullptr);
}

void UShipNavComponent::HandlePilotDestroyed(AActor* DestroyedActor)
{
	if (DestroyedActor && DestroyedActor == PilotPawn)
	{
		ClearPilot(PilotPawn);
	}
}

bool UShipNavComponent::SetAutopilot(bool bOn, AActor* PressedBy)
{
	if (!HasServerAuthority())
	{
		return false;
	}

	// Only Flight and the docking approach (F7) let AUTO go off (the pad, the climb, the turnaround, the back-in and the
	// dock keep it on)
	const bool bForced = IsAutoForcedNow();
	if (!bOn && bForced)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] AUTO off refused during %s (requested by %s)."), TTMShipNavLocal::NavModeName(Sim.Mode), *GetNameSafe(PressedBy));
		return false;
	}

	if (bAutoWanted != bOn)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] AUTO %s (by %s)."), bOn ? TEXT("on") : TEXT("off"), *GetNameSafe(PressedBy));
	}
	bAutoWanted = bOn;
	Sim.bAutopilot = bOn || bForced;
	if (!Sim.bAutopilot)
	{
		// Once off, this leg is no longer on today's exact schedule (AUTO back on holds course and speed instead)
		Sim.bOnSchedule = false;
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	BroadcastAutopilotIfChanged();
	return true;
}

bool UShipNavComponent::ToggleAutopilot(AActor* PressedBy, bool& bOutAutopilotOn)
{
	// The server's own wanted state, updated at once: a second press before the next step still flips it back
	const bool bDone = SetAutopilot(!bAutoWanted, PressedBy);
	bOutAutopilotOn = Sim.bAutopilot;
	return bDone;
}

FText UShipNavComponent::GetAutopilotLockedMessage() const
{
	const EShipNavMode Mode = HasServerAuthority() ? Sim.Mode : RenderState.Mode;
	switch (Mode)
	{
	case EShipNavMode::Ascent:
		return NSLOCTEXT("ShipNav", "AutoLockedLaunch", "[Ship] AUTO stays on during the launch.");
	case EShipNavMode::Docking:
		return NSLOCTEXT("ShipNav", "AutoLockedDocking", "[Ship] AUTO has the turnaround. The docking station backs her in.");
	case EShipNavMode::Docked:
		return NSLOCTEXT("ShipNav", "AutoLockedDocked", "[Ship] AUTO stays on while we're docked.");
	case EShipNavMode::Taxi:
	case EShipNavMode::TakeoffRoll:
	case EShipNavMode::Climb:
		// Earth launch: AUTO took the ground or the climb for good (a backstop, the late rotate)
		return NSLOCTEXT("ShipNav", "AutoLockedTakeoff", "[Ship] AUTO has her now. Sit back and enjoy the takeoff.");
	case EShipNavMode::Parked:
	default:
		return NSLOCTEXT("ShipNav", "AutoLockedParked", "[Ship] AUTO stays on until we're in flight.");
	}
}

void UShipNavComponent::ReceivePilotInput(APlayerController* From, const FShipPilotInput& Input)
{
	if (!HasServerAuthority() || !From)
	{
		return;
	}

	const APawn* Pawn = From->GetPawn();
	if (!Pawn || Pawn != PilotPawn)
	{
		UE_LOG(LogShipNav, Verbose, TEXT("[Nav] Pilot input from %s ignored: not the seated pilot."), *GetNameSafe(From->PlayerState));
		return;
	}
	if (bDebugInputHeld)
	{
		// NavInput holds the controls until NavInput off (or the pilot leaves): a seated pilot's own packets (the seat sends
		// its lever every frame, still at AUTO's 50 % after AUTO off) must not take them back, or "NavInput 0 0 0 0" in Cruise
		// kept the ship at AUTO speed and the leg ended on time (E6 EVA test)
		return;
	}

	PilotInput = Input;
	PilotInput.Sanitize();
	PilotInputServerTime = GetServerNow();

	// Taking the yoke in flight takes over from AUTO
	if (bAutoWanted && !IsAutoForcedNow() && PilotInput.GetYokeMagnitude() > ActiveTuning.AutoDisengageYoke)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] %s takes the yoke: AUTO off."), *GetNameSafe(From->PlayerState));
		SetAutopilot(false, From);

		// Taxi: a takeover that steers holds AUTO's nose wheel for a moment (ShipNavTaxi.cpp), so the tap does not swing
		// the nose; a pitch-only takeover has nothing to swallow
		const float TakeoverSteer = FMath::Max(FMath::Abs(PilotInput.Roll), FMath::Abs(PilotInput.Yaw));
		bTaxiTakeoverHold = Sim.Mode == EShipNavMode::Taxi && TakeoverSteer >= 0.1f;
		TaxiTakeoverAt = GetServerNow();
		TaxiTakeoverWheelDeg = Sim.NoseWheelDeg;
	}
}

bool UShipNavComponent::SendPilotInput(APlayerController* PC, const FShipPilotInput& Input)
{
	AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
	if (!TTMPC)
	{
		return false;
	}
	TTMPC->SendShipPilotInput(Input);
	return true;
}

bool UShipNavComponent::HasFreshPilotInput(double Now) const
{
	if (!PilotPawn)
	{
		return false;
	}
	return bDebugInputHeld || (PilotInputServerTime >= 0.0 && Now - PilotInputServerTime <= TTMShipNavLocal::NavPilotInputStaleSeconds);
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the sim

void UShipNavComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (HasServerAuthority())
	{
		using namespace TTMShipNavLocal;
		StepAccumulator += FMath::Min(static_cast<double>(DeltaTime), 0.25);
		while (StepAccumulator >= NavStepSeconds)
		{
			StepAccumulator -= NavStepSeconds;
			StepSim(NavStepSeconds, GetServerNow() - StepAccumulator);
			PublishStep();
		}

		// The rail's end is checked every frame, not only every step (Cruise ends within a frame of today's time)
		CheckLegEnd(GetServerNow());
	}

	UpdateRenderState(DeltaTime);
	UpdateRenderFelt();

	// Earth launch E3: knocked edge posts that came before the field was gathered
	if (AppliedKnockedEdgePosts != KnockedEdgePosts.Num())
	{
		ApplyKnockedEdgePosts();
	}

	// Earth launch E4: the landing gear folds with the replicated altitude (every machine)
	UpdateLandingGear(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

float UShipNavComponent::GetAutoThrottle() const
{
	const float Range = ActiveTuning.MaxSpeedMs - ActiveTuning.MinSpeedMs;
	return Range > KINDA_SMALL_NUMBER ? FMath::Clamp((ActiveTuning.AutoCruiseSpeedMs - ActiveTuning.MinSpeedMs) / Range, 0.0f, 1.0f) : 1.0f;
}

float UShipNavComponent::GetAutoFuelBurnPerSecond() const
{
	// The leg's own seconds once it started (kept after it, for In-flight Events and the approach). Before it (the
	// Boarding-pass Check) the mission's planned Cruise: the template's Cruise seconds, at least the asteroid field's floor
	// (StartCruiseLeg's rule). The 45 s fallback only for a mission with no timed Cruise (dome T1 playtest: the fallback
	// priced a 120 s mission's Check at 2.7 x its rate).
	float LegSeconds = LegInfo.LegSeconds;
	if (LegSeconds <= 0.0f)
	{
		if (const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			for (const FMissionPhaseEntry& Entry : Director->GetActivePhases())
			{
				if (Entry.Phase == EMissionPhase::Cruise && Entry.AutoAdvanceSeconds > 0.0f)
				{
					LegSeconds = Entry.AutoAdvanceSeconds;
					if (const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
					{
						LegSeconds = FMath::Max(LegSeconds, Field->GetCruiseSecondsFloor());
					}
					break;
				}
			}
		}
	}
	if (LegSeconds <= 0.0f)
	{
		LegSeconds = TTMShipNavLocal::NavFallbackLegSeconds;
	}
	return ActiveTuning.LegFuelPercentOnAuto / FMath::Max(LegSeconds, 1.0f);
}

void UShipNavComponent::StepSim(float Dt, double Now)
{
	const FShipNavNetState Before = Sim;	// the asteroid field sweeps rocks from the last step's pose to this one's
	Sim.ServerTime = Now;
	Sim.bAutopilot = bAutoWanted || IsAutoForcedNow();

	// F7a: what the damage does to flying this step (the pull, the cap, the cough clock)
	UpdateFlyDamage(Dt, Now);

	switch (Sim.Mode)
	{
	case EShipNavMode::Ascent:
		StepAscent(Dt);
		break;
	case EShipNavMode::Flight:
		StepFlight(Dt, Now);
		break;
	case EShipNavMode::Docking:
		StepDocking(Dt, Now);
		break;
	case EShipNavMode::Taxi:
		StepTaxi(Dt, Now);
		break;
	case EShipNavMode::TakeoffRoll:
		StepTakeoffRoll(Dt, Now);
		break;
	case EShipNavMode::Climb:
		StepClimb(Dt, Now);
		break;
	case EShipNavMode::Parked:
	case EShipNavMode::Docked:
	default:
		// At rest. The yoke still shows what the pilot does (cockpit animation on the pad). The lever stays at idle: AUTO is
		// forced here, and the seated pilot's lever follows the nav lever while AUTO is on, so taking the lever from the
		// pilot's packets only echoed the nav's own (older) value back. A mission started from flight kept the 50 % AUTO
		// lever forever (F1 test follow-up).
		if (HasFreshPilotInput(Now))
		{
			Sim.YokePitch = PilotInput.Pitch;
			Sim.YokeYaw = PilotInput.Yaw;
			Sim.YokeRoll = PilotInput.Roll;
		}
		else
		{
			Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;
		}
		Sim.Throttle = Sim.ThrottleLever = 0.0f;
		break;
	}

	UpdateScriptedRoll(Now);

	// F4: hits and near misses on this step (they may jolt Sim before the felt motion reads it)
	if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
	{
		Field->ServerNavStep(Before, Sim);
	}

	UpdateFeltMotion(Now);
	BroadcastAutopilotIfChanged();
	BroadcastFlyDamageChanges();
	CheckLegEnd(Now);
	PushRewindStep();
}

void UShipNavComponent::PushRewindStep()
{
	// Pillbox P2: the shot rewind reads the pose a client drew at its render time (at most RewindRingSeconds back)
	while (RewindRing.Num() > 0 && Sim.ServerTime - RewindRing[0].ServerTime > RewindRingSeconds)
	{
		RewindRing.RemoveAt(0, EAllowShrinking::No);
	}
	if (RewindRing.Num() > 0 && Sim.ServerTime <= RewindRing.Last().ServerTime)
	{
		RewindRing.Last() = Sim;	// a step at the same time (a restart): the newest wins
		return;
	}
	RewindRing.Add(Sim);
}

bool UShipNavComponent::GetRewoundPose(double ServerTime, FVector& OutPosition, FQuat& OutAttitude, FVector& OutRouteVelocity, double& OutTime) const
{
	if (!HasServerAuthority() || RewindRing.Num() == 0)
	{
		return false;
	}
	auto PoseOf = [this](const FShipNavNetState& State, double AtTime, FVector& Pos, FQuat& Att, FVector& Vel)
	{
		Pos = FVector(State.Distance, State.Lateral, State.Vertical);
		Att = State.Attitude.Quaternion();
		float RollDeg = 0.0f;
		if (ScriptedRoll.GetAngleDeg(AtTime, RollDeg))
		{
			Att = Att * FRotator(0.0f, 0.0f, RollDeg).Quaternion();
		}
		Vel = State.GetRouteVelocity();
	};

	const double Oldest = RewindRing[0].ServerTime;
	const double Newest = RewindRing.Last().ServerTime;
	OutTime = FMath::Clamp(ServerTime, Oldest, Newest);
	int32 Upper = 1;
	while (Upper < RewindRing.Num() && RewindRing[Upper].ServerTime < OutTime)
	{
		++Upper;
	}
	if (Upper >= RewindRing.Num())
	{
		PoseOf(RewindRing.Last(), OutTime, OutPosition, OutAttitude, OutRouteVelocity);
		return true;
	}
	const FShipNavNetState& A = RewindRing[Upper - 1];
	const FShipNavNetState& B = RewindRing[Upper];
	const double Span = B.ServerTime - A.ServerTime;
	const double Alpha = Span > UE_KINDA_SMALL_NUMBER ? FMath::Clamp((OutTime - A.ServerTime) / Span, 0.0, 1.0) : 1.0;
	if (A.Mode != B.Mode || A.SnapCount != B.SnapCount)
	{
		PoseOf(Alpha < 0.5 ? A : B, OutTime, OutPosition, OutAttitude, OutRouteVelocity);
		return true;
	}
	FVector PosA, PosB, VelA, VelB;
	FQuat AttA, AttB;
	PoseOf(A, OutTime, PosA, AttA, VelA);
	PoseOf(B, OutTime, PosB, AttB, VelB);
	OutPosition = FMath::Lerp(PosA, PosB, Alpha);
	OutAttitude = FQuat::Slerp(AttA, AttB, static_cast<float>(Alpha));
	OutRouteVelocity = FMath::Lerp(VelA, VelB, Alpha);
	return true;
}

void UShipNavComponent::ApplyHazardJolt(float YawDegS, float RollDegS, float SpeedLossMs, const TCHAR* Why)
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Flight)
	{
		return;
	}

	if (Sim.bOnSchedule)
	{
		Sim.bOnSchedule = false;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] %s: off the AUTO schedule (AUTO flies the rest of the leg; Cruise may end a little late)."), Why);
	}

	// Rates decay toward the yoke / AUTO target over AttitudeResponseSeconds, so this is a jolt, not a turn
	const FShipNavTuning& T = ActiveTuning;
	Sim.YawRate = FMath::Clamp(Sim.YawRate + YawDegS, -2.0f * T.MaxYawRateDegS - 10.0f, 2.0f * T.MaxYawRateDegS + 10.0f);
	Sim.RollRate = FMath::Clamp(Sim.RollRate + RollDegS, -2.0f * T.MaxRollRateDegS - 10.0f, 2.0f * T.MaxRollRateDegS + 10.0f);
	if (SpeedLossMs > 0.0f)
	{
		Sim.Speed = FMath::Max(T.MinSpeedMs, Sim.Speed - SpeedLossMs);
	}

	// F7a: a weaving AUTO takes the jolt inside its scripted path, anchored at the speed after the hit (felt, and the
	// crossers re-aim at the jolted path at once: Economy D31)
	if (AutoWeavePath.bActive)
	{
		JoltAutoWeave(YawDegS, RollDegS, Why);
	}

	UE_LOG(LogShipNav, Log, TEXT("[Nav] %s: jolt yaw %+.1f roll %+.1f deg/s, speed -%.1f m/s (now %.0f m/s)."),
		Why, YawDegS, RollDegS, SpeedLossMs, Sim.Speed);

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShipNavComponent::StepAscent(float Dt)
{
	const FShipNavTuning& T = ActiveTuning;

	// A straight climb to cruise speed, lined up with the lane. The yoke does nothing; the lever is at full.
	Sim.Speed += (T.AutoCruiseSpeedMs - Sim.Speed) * TTMShipNavLocal::ApproachExp(Dt, T.LaunchSpeedResponseSeconds);
	Sim.Distance += Sim.Speed * Dt;
	Sim.Lateral = Sim.Vertical = 0.0f;
	// Earth launch E4: the climb's nose-up eases off (about 2 s) instead of snapping level; otherwise level
	const float Pitch = static_cast<float>(Sim.Attitude.Pitch) * (1.0f - TTMShipNavLocal::ApproachExp(Dt, 2.0f));
	Sim.PitchRate = FMath::Abs(Pitch) > 0.01f ? (Pitch - static_cast<float>(Sim.Attitude.Pitch)) / FMath::Max(Dt, KINDA_SMALL_NUMBER) : 0.0f;
	Sim.Attitude = FRotator(FMath::Abs(Pitch) > 0.01f ? Pitch : 0.0f, 0.0f, 0.0f);
	Sim.YawRate = Sim.RollRate = 0.0f;
	Sim.Throttle = Sim.ThrottleLever = 1.0f;
	Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;

	const float Climbed = FMath::Clamp(Sim.Speed / FMath::Max(T.AutoCruiseSpeedMs, 1.0f), 0.0f, 1.0f);
	Sim.FuelPercent = FMath::Min(Sim.FuelPercent, T.StartFuelPercent - T.LaunchFuelPercent * Climbed);
}

FShipPilotInput UShipNavComponent::ComputeAutopilotInput() const
{
	const FShipNavTuning& T = ActiveTuning;
	FShipPilotInput Out;

	// Steer back to the lane centre: heading (and pitch) proportional to the offset, capped. In the docking funnel (F7) the
	// lane is narrower, so AUTO steers harder for the same offset and lines up on the gate.
	float HalfWidth = T.LaneHalfWidthM;
	float HalfHeight = T.LaneHalfHeightM;
	GetLaneHalfSizes(Sim, T, HalfWidth, HalfHeight);
	const float DesiredYaw = FMath::Clamp(-Sim.Lateral * T.AutoMaxCorrectionDeg / HalfWidth, -T.AutoMaxCorrectionDeg, T.AutoMaxCorrectionDeg);
	const float DesiredPitch = FMath::Clamp(-Sim.Vertical * T.AutoMaxCorrectionDeg / HalfHeight, -T.AutoMaxCorrectionDeg, T.AutoMaxCorrectionDeg);

	// Angle to rate (P), rate lag gives the damping (about 0.7 with the default 0.9 s response)
	constexpr float AngleGain = 0.6f;
	const float DesiredYawRate = (DesiredYaw - static_cast<float>(Sim.Attitude.Yaw)) * AngleGain;
	const float DesiredPitchRate = (DesiredPitch - static_cast<float>(Sim.Attitude.Pitch)) * AngleGain;
	const float DesiredRollRate = -static_cast<float>(Sim.Attitude.Roll) * 0.8f;

	Out.Yaw = T.MaxYawRateDegS > KINDA_SMALL_NUMBER ? FMath::Clamp(DesiredYawRate / T.MaxYawRateDegS, -T.AutoMaxYoke, T.AutoMaxYoke) : 0.0f;
	Out.Pitch = T.MaxPitchRateDegS > KINDA_SMALL_NUMBER ? FMath::Clamp(DesiredPitchRate / T.MaxPitchRateDegS, -T.AutoMaxYoke, T.AutoMaxYoke) : 0.0f;
	Out.Roll = T.MaxRollRateDegS > KINDA_SMALL_NUMBER ? FMath::Clamp(DesiredRollRate / T.MaxRollRateDegS, -T.AutoMaxYoke, T.AutoMaxYoke) : 0.0f;

	// Speed back to cruise gently: the speed model accelerates at (throttle's target speed - speed) / SpeedResponseSeconds,
	// and that same number is the felt fore/aft push (ComputeShipFeltSample, x FeltAccelScale x AutoFeltScale). So aim
	// the throttle at a speed no further than the calm gap from the current one: the push stays under CalmG on every
	// machine (they all work it out from the replicated throttle and speed), and the lever eases down instead of jumping.
	// F7a: with the engine capped AUTO flies at the lower of cruise and the cap, never past the red line
	const float CruiseSpeed = GetAutoCruiseSpeedWithCap();
	Out.Throttle = GetAutoThrottle();
	const float SpeedRange = T.MaxSpeedMs - T.MinSpeedMs;
	const float FeltCmS2PerMs2 = T.FeltAccelScale * T.FeltMotion.AutoFeltScale;
	if (SpeedRange > KINDA_SMALL_NUMBER && FeltCmS2PerMs2 > KINDA_SMALL_NUMBER)
	{
		constexpr float FeltGravityCmS2 = 980.0f;
		const float MaxChangeMs2 = FMath::Max(TTMShipNavLocal::NavAutoSettleCalmShare * T.FeltMotion.CalmG * FeltGravityCmS2 / FeltCmS2PerMs2,
			TTMShipNavLocal::NavAutoSettleMinMs2);
		const float MaxGapMs = MaxChangeMs2 * FMath::Max(T.SpeedResponseSeconds, 0.1f);
		const float SettleSpeed = FMath::Clamp(CruiseSpeed, Sim.Speed - MaxGapMs, Sim.Speed + MaxGapMs);
		Out.Throttle = FMath::Clamp((SettleSpeed - T.MinSpeedMs) / SpeedRange, 0.0f, 1.0f);
	}

	// F7a: AUTO trims out a pulling pod and holds the lean (the scripted weave replaces this in Flight)
	ApplyFlyDamageToAutopilot(Out);
	return Out;
}

void UShipNavComponent::UpdateWobble(float Dt)
{
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		WobbleTimeLeft[Axis] -= Dt;
		if (WobbleTimeLeft[Axis] <= 0.0)
		{
			WobbleTarget[Axis] = Random.FRandRange(-1.0f, 1.0f);
			WobbleTimeLeft[Axis] = Random.FRandRange(1.5f, 3.0f);
		}
		Wobble[Axis] += (WobbleTarget[Axis] - Wobble[Axis]) * TTMShipNavLocal::ApproachExp(Dt, 1.0f);
	}
}

void UShipNavComponent::StepFlight(float Dt, double Now)
{
	const FShipNavTuning& T = ActiveTuning;
	// The leg's own rate (LegFuelPercentOnAuto over its LegSeconds). Off the leg it only prices the speed above AUTO's
	// (NavSpeedFuelBurn): a passenger run's 60 s Boarding-pass Check burnt the whole rate at the 45 s fallback, 47 % of the
	// tank before Cruise, and a LaunchNow run ran dry 49 s into its 120 s leg (dome T1 round)
	const float AutoBurn = GetAutoFuelBurnPerSecond();
	const bool bOnLeg = LegInfo.bLegActive;
	// A dry tank in the docking approach: the depot's tug pulls her in (StepDockApproach), so she still has "thrust"
	const bool bTugTow = Sim.Mode == EShipNavMode::Docking && Sim.DockController == EShipDockController::Tug;

	// Out of fuel (design call, 16 Dec 2026): thrust off, the ship coasts and slows gently (ComputeShipSpeedChangeMs2), so
	// the cabin stays calm, AUTO included. Said once per dry spell; a dry tank also leaves the AUTO rail (it has no thrust
	// to hold today's schedule; with the default fuel numbers the rail never runs dry).
	const bool bTankDry = IsShipFuelDry(Sim);
	const bool bDry = bTankDry && !bTugTow;
	if (bTankDry && !bOutOfFuelAnnounced)
	{
		bOutOfFuelAnnounced = true;
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] OUT OF FUEL at %.0f m/s (%s): thrust off, coasting down to %.0f m/s at most %.1f m/s^2 (felt %.2f g)."),
			Sim.Speed, Sim.bAutopilot ? TEXT("AUTO") : TEXT("manual"), T.MinSpeedMs, T.GetOutOfFuelCoastDecelMs2(),
			T.GetOutOfFuelCoastDecelMs2() * T.FeltAccelScale / 980.0f);
		if (Sim.bOnSchedule)
		{
			Sim.bOnSchedule = false;
			UE_LOG(LogShipNav, Log, TEXT("[Nav] OUT OF FUEL: off the AUTO schedule, arrival now depends on the coast."));
		}
		if (AActor* Owner = GetOwner())
		{
			Owner->ForceNetUpdate();
		}
	}
	else if (!bTankDry && bOutOfFuelAnnounced)
	{
		bOutOfFuelAnnounced = false;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Fuel back (%.1f%%): thrust on."), Sim.FuelPercent);
	}

	// F7a: an engine capped below the rail's speed cannot hold today's schedule: AUTO leaves the rail and flies at the
	// cap (the schedule does not move, so the cap costs Cruise time against the late fee)
	if (Sim.bOnSchedule && FlyMods.bCapOn && LegInfo.bLegActive && LegInfo.LegSeconds > 0.0f
		&& FlyMods.CapSpeedMs < LegInfo.LegLength / LegInfo.LegSeconds - 0.5f)
	{
		Sim.bOnSchedule = false;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Engine capped at %.0f m/s (rail %.0f m/s): off the AUTO schedule, AUTO flies at the cap."),
			FlyMods.CapSpeedMs, LegInfo.LegLength / LegInfo.LegSeconds);
		if (AActor* Owner = GetOwner())
		{
			Owner->ForceNetUpdate();
		}
	}

	// AUTO for the whole leg: on rails, exactly today's Cruise time
	if (Sim.bOnSchedule && Sim.bAutopilot && LegInfo.bLegActive && LegInfo.LegSeconds > 0.0f)
	{
		const float Elapsed = FMath::Max(0.0f, static_cast<float>(Now - LegInfo.LegStartServerTime));
		Sim.Speed = LegInfo.LegLength / LegInfo.LegSeconds;
		Sim.Distance = LegInfo.LegStartDistance + Sim.Speed * Elapsed;
		// F7a: a pulling pod makes AUTO weave about the rail (still on schedule)
		UpdateAutoWeave(Now);
		if (AutoWeavePath.bActive)
		{
			FlyAutoWeaveStep(Dt, true);
		}
		else
		{
			Sim.Lateral = Sim.Vertical = 0.0f;
			Sim.Attitude = FRotator::ZeroRotator;
			Sim.PitchRate = Sim.YawRate = Sim.RollRate = 0.0f;
			Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;
		}
		Sim.Throttle = Sim.ThrottleLever = GetAutoThrottle();
		Sim.bInLaneWall = false;
		Sim.FuelPercent = FMath::Max(0.0f, Sim.FuelPercent - AutoBurn * Dt);
		return;
	}

	// Who flies: AUTO, the pilot, or nobody (yoke centred, the lever stays where it was left)
	FShipPilotInput Command;
	const bool bDockApproach = Sim.Mode == EShipNavMode::Docking;
	if (Sim.bAutopilot)
	{
		Command = ComputeAutopilotInput();
		if (bDockApproach)
		{
			// F7: AUTO brakes calmly to the gate instead of holding cruise speed
			Command.Throttle = ComputeDockApproachAutoThrottle();
		}
	}
	else if (HasFreshPilotInput(Now))
	{
		Command = PilotInput;
	}
	else
	{
		Command.Throttle = Sim.ThrottleLever;
	}

	Sim.YokePitch = Command.Pitch;
	Sim.YokeYaw = Command.Yaw;
	Sim.YokeRoll = Command.Roll;
	Sim.ThrottleLever = Command.Throttle;

	// Throttle and speed. A dry tank has no thrust: the real throttle drops to 0 (the lever stays where it was left) and
	// the ship coasts toward the minimum speed at the gentle coast rate instead of the throttle's speed model, so running
	// dry never slams the cabin (ComputeShipFeltSample reads the same law)
	// F7: in the docking approach the throttle's low end is 0 (station-keeping) instead of the cruise floor
	const float MinSpeed = GetShipMinSpeedMs(Sim, T);
	// F7a: a capped engine gives no more than the cap, and a cough dips that target for a moment (the real throttle, so
	// every machine's felt fore/aft push follows it; the lever stays where the pilot put it)
	const float ThrottleCap = FMath::Min(bDry ? 0.0f : 1.0f, GetFlyDamageThrottleCap(Command.Throttle, MinSpeed));
	Sim.Throttle = FMath::FInterpConstantTo(Sim.Throttle, FMath::Min(Command.Throttle, ThrottleCap), Dt, T.ThrottleSlewPerSecond);
	if (bDry)
	{
		const float Gap = MinSpeed - Sim.Speed;
		const float MaxStep = T.GetOutOfFuelCoastDecelMs2() * Dt;
		Sim.Speed += FMath::Clamp(Gap * TTMShipNavLocal::ApproachExp(Dt, T.SpeedResponseSeconds), -MaxStep, MaxStep);
	}
	else if (bDockApproach && Sim.bAutopilot)
	{
		// F7: AUTO flies its approach brake directly (the throttle above only shows it): the speed model brakes at most
		// speed / SpeedResponseSeconds with the throttle shut, too weak to reach the gate speed near the gate
		Sim.Speed = FMath::Max(0.0f, Sim.Speed + ComputeDockApproachAutoAccelMs2() * Dt);
	}
	else
	{
		const float TargetSpeed = FMath::Lerp(MinSpeed, T.MaxSpeedMs, Sim.Throttle);
		Sim.Speed += (TargetSpeed - Sim.Speed) * TTMShipNavLocal::ApproachExp(Dt, T.SpeedResponseSeconds);
	}

	// Turn rates follow the yoke (heavy), plus bank-to-turn, wobble and the drift bias; hands off levels bank and pitch
	UpdateWobble(Dt);

	// F7a: AUTO with a pulling pod flies its scripted weave (exactly predictable for the asteroid re-aim)
	UpdateAutoWeave(Now);
	if (AutoWeavePath.bActive)
	{
		FlyAutoWeaveStep(Dt, false);
		const float WeaveSpeedRatio = Sim.Speed / FMath::Max(T.AutoCruiseSpeedMs, 1.0f);
		Sim.FuelPercent = FMath::Max(0.0f, Sim.FuelPercent - TTMShipNavLocal::NavSpeedFuelBurn(AutoBurn, WeaveSpeedRatio, bOnLeg, T) * Dt);
		return;
	}

	const float WobbleScale = Sim.bAutopilot ? T.AutoWobbleScale : 1.0f;
	const float RollRad = FMath::DegreesToRadians(static_cast<float>(Sim.Attitude.Roll));

	// F7a: both pods out make every turn heavy; a pulling pod adds its yaw and weakens the turn away from its side. With
	// no damage the scales are exactly 1 and the pull 0 (today's flying bit for bit).
	const float TurnScale = FlyMods.TurnScale;
	float PitchTarget = Command.Pitch * T.MaxPitchRateDegS * TurnScale + static_cast<float>(Wobble.X) * T.WobbleDegS * WobbleScale;
	float CommandYawDegS = (Command.Yaw * T.MaxYawRateDegS + FMath::Sin(RollRad) * T.BankTurnDegS) * TurnScale;
	if (CommandYawDegS * FlyMods.PullYawDegS < 0.0f)
	{
		CommandYawDegS *= FlyMods.TurnAwayScale;
	}
	float YawTarget = CommandYawDegS + (static_cast<float>(Wobble.Y) * T.WobbleDegS + DriftBiasDegS) * WobbleScale + FlyMods.PullYawDegS;
	float RollTarget = Command.Roll * T.MaxRollRateDegS * TurnScale + static_cast<float>(Wobble.Z) * T.WobbleDegS * WobbleScale;
	if (FlyMods.RollHoldPerSecond > 0.0f)
	{
		// F7a: with a pod pulling, the bank settles where the yoke holds it (the lean that flies straight)
		RollTarget -= static_cast<float>(Sim.Attitude.Roll) * FMath::Max(FlyMods.RollHoldPerSecond, T.RollSelfLevelPerSecond);
	}
	else if (FMath::Abs(Command.Roll) < 0.05f)
	{
		RollTarget -= static_cast<float>(Sim.Attitude.Roll) * T.RollSelfLevelPerSecond;
	}
	if (FMath::Abs(Command.Pitch) < 0.05f)
	{
		PitchTarget -= static_cast<float>(Sim.Attitude.Pitch) * T.PitchSelfLevelPerSecond;
	}

	const float RateAlpha = TTMShipNavLocal::ApproachExp(Dt, FlyMods.ResponseSeconds);
	Sim.PitchRate += (PitchTarget - Sim.PitchRate) * RateAlpha;
	Sim.YawRate += (YawTarget - Sim.YawRate) * RateAlpha;
	Sim.RollRate += (RollTarget - Sim.RollRate) * RateAlpha;

	// Integrate the attitude; at a limit the outward rate stops
	auto IntegrateAxis = [Dt](double& Angle, float& Rate, float Limit)
	{
		Angle += Rate * Dt;
		if (Angle > Limit)
		{
			Angle = Limit;
			Rate = FMath::Min(Rate, 0.0f);
		}
		else if (Angle < -Limit)
		{
			Angle = -Limit;
			Rate = FMath::Max(Rate, 0.0f);
		}
	};
	IntegrateAxis(Sim.Attitude.Pitch, Sim.PitchRate, T.MaxPitchDeg);
	IntegrateAxis(Sim.Attitude.Yaw, Sim.YawRate, T.MaxYawOffRouteDeg);
	IntegrateAxis(Sim.Attitude.Roll, Sim.RollRate, T.MaxRollDeg);

	// Move along the nose
	const FVector Velocity = Sim.GetRouteVelocity();
	Sim.Distance += static_cast<float>(Velocity.X) * Dt;
	Sim.Lateral += static_cast<float>(Velocity.Y) * Dt;
	Sim.Vertical += static_cast<float>(Velocity.Z) * Dt;

	StepLaneWalls(Dt, Velocity, Now);

	// Fuel: AUTO's leg burn scaled by speed cubed on the leg (only the surplus above AUTO speed off it), plus the
	// manoeuvring thrusters
	const float SpeedRatio = Sim.Speed / FMath::Max(T.AutoCruiseSpeedMs, 1.0f);
	const float Burn = TTMShipNavLocal::NavSpeedFuelBurn(AutoBurn, SpeedRatio, bOnLeg, T) + T.ManoeuvreFuelPercentPerSecond * Command.GetYokeMagnitude();
	Sim.FuelPercent = FMath::Max(0.0f, Sim.FuelPercent - Burn * Dt);
}

void UShipNavComponent::StepLaneWalls(float Dt, const FVector& RouteVelocity, double Now)
{
	const FShipNavTuning& T = ActiveTuning;

	// One soft wall per axis: push back (capped), turn the nose back, a hard stop behind it, and a bump on contact.
	// Returns the outward speed at a new contact (for the bump), or 0.
	auto WallAxis = [&](float& Offset, float Velocity, float HalfSize, float& Rate, bool& bContact, float TurnSign) -> float
	{
		const float Over = FMath::Abs(Offset) - HalfSize;
		if (Over <= 0.0f)
		{
			bContact = false;
			return 0.0f;
		}

		const float Side = Offset > 0.0f ? 1.0f : -1.0f;
		const float Push = FMath::Min(Over * T.LaneWallStiffness, T.LaneWallMaxPushMs);
		Offset -= Side * Push * Dt;
		Rate -= TurnSign * Side * T.LaneWallTurnBackDegS2 * Dt;

		const float HardLimit = HalfSize + T.LaneWallHardMarginM;
		if (FMath::Abs(Offset) > HardLimit)
		{
			Offset = Side * HardLimit;
		}

		const float Outward = Side * Velocity;
		const bool bNewContact = !bContact;
		bContact = true;
		return (bNewContact && Outward > T.LaneWallBumpMinSpeedMs) ? Outward * Side : 0.0f;
	};

	// Right of the lane: turn the nose left (yaw -). Above it: nose down (pitch -). F7: the docking funnel narrows the lane.
	float HalfWidth = T.LaneHalfWidthM;
	float HalfHeight = T.LaneHalfHeightM;
	GetLaneHalfSizes(Sim, T, HalfWidth, HalfHeight);
	const float LateralBump = WallAxis(Sim.Lateral, static_cast<float>(RouteVelocity.Y), HalfWidth, Sim.YawRate, bLateralWallContact, 1.0f);
	const float VerticalBump = WallAxis(Sim.Vertical, static_cast<float>(RouteVelocity.Z), HalfHeight, Sim.PitchRate, bVerticalWallContact, 1.0f);
	Sim.bInLaneWall = bLateralWallContact || bVerticalWallContact;

	if (LateralBump != 0.0f || VerticalBump != 0.0f)
	{
		const float Speed = FMath::Max(FMath::Abs(LateralBump), FMath::Abs(VerticalBump));
		++Sim.WallBumpCount;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Lane wall bump: %s at %.1f m/s (offset R %.0f U %.0f m)."),
			FMath::Abs(LateralBump) >= FMath::Abs(VerticalBump) ? (LateralBump > 0.0f ? TEXT("right wall") : TEXT("left wall"))
				: (VerticalBump > 0.0f ? TEXT("ceiling") : TEXT("floor")), Speed, Sim.Lateral, Sim.Vertical);

		// Loose things keep going toward the wall the ship just bounced off
		const float Kick = FMath::Clamp(Speed * T.WallBumpKickCmSPerMs, T.WallBumpMinKickCmS, T.WallBumpMaxKickCmS);
		const FVector ShipKick(0.0f, LateralBump != 0.0f ? FMath::Sign(LateralBump) * Kick : 0.0f, VerticalBump != 0.0f ? FMath::Sign(VerticalBump) * Kick * 0.5f : 0.0f);
		KickLoose(ShipKick, 10.0f, TEXT("lane wall bump"), Now);
		LastScrapeJoltTime = Now;

		ShownWallBumpCount = Sim.WallBumpCount;
		OnLaneWallBump.Broadcast(Speed);
	}
	else if (Sim.bInLaneWall && Now - LastScrapeJoltTime >= T.WallScrapeJoltSeconds && IsKickAllowed())
	{
		// Scraping along the wall: a rumble on every screen
		LastScrapeJoltTime = Now;
		if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
		{
			Volume->PlayCameraJolt(T.WallScrapeJolt);
		}
	}
}

void UShipNavComponent::CheckLegEnd(double Now)
{
	if (!LegInfo.bLegActive || Sim.Mode != EShipNavMode::Flight)
	{
		return;
	}

	const float LegEnd = LegInfo.LegStartDistance + LegInfo.LegLength;
	const double Elapsed = Now - LegInfo.LegStartServerTime;
	const bool bRailDone = Sim.bOnSchedule && Elapsed >= LegInfo.LegSeconds;
	const bool bReached = Sim.Distance >= LegEnd || bRailDone;
	double LimitSeconds = LegInfo.LegSeconds * ActiveTuning.LegBackstopMultiplier;
#if !UE_BUILD_SHIPPING
	if (const float LimitOverride = TTMShipNavLocal::CVarShipNavCruiseLimitSeconds.GetValueOnGameThread(); LimitOverride > 0.0f)
	{
		LimitSeconds = LimitOverride;	// tests: the time limit without a 6-minute crawl
	}
#endif
	const bool bBackstop = Elapsed >= LimitSeconds;
	if (!bReached && !bBackstop)
	{
		return;
	}

	LegInfo.bLegActive = false;
	LegInfo.LegEndServerTime = Now;
	if (bRailDone)
	{
		Sim.Distance = FMath::Max(Sim.Distance, LegEnd);
	}

	if (bReached)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Arrival distance reached after %.2f s (AUTO leg %.0f s, %s)."),
			Elapsed, LegInfo.LegSeconds, Sim.bOnSchedule ? TEXT("on schedule") : TEXT("flown"));
	}
	else
	{
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] Backstop: Cruise has run %.0f s (%.1fx the AUTO leg) at %.0f of %.0f m; arriving anyway."),
			Elapsed, ActiveTuning.LegBackstopMultiplier, Sim.Distance - LegInfo.LegStartDistance, LegInfo.LegLength);

		// Switch-On S1: the time limit passes the asteroid field (a crawling crew may still be in it), then the hook
		if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
		{
			Field->PassFieldAtCruiseLimit(TEXT("the Cruise time limit"));
		}
		OnCruiseTimeLimit.Broadcast();
	}
	Sim.bOnSchedule = false;

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (LegInfo.bLegEndsCruise && Director && Director->GetCurrentPhase() == EMissionPhase::Cruise
		&& Director->GetPhaseState().PhaseSerial == LegPhaseSerial)
	{
		Director->AdvancePhase();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: felt motion (F1 minimum: kicks on hard manoeuvres and wall bumps; F2 does the rest)

bool UShipNavComponent::IsKickAllowed() const
{
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const EMissionPhase Phase = GetCurrentPhase();
	return Launch && Launch->IsExteriorSpace()
		&& (Phase == EMissionPhase::Cruise || Phase == EMissionPhase::InFlightEvents || Phase == EMissionPhase::TicketCheck
			|| Phase == EMissionPhase::Arrival);
}

bool UShipNavComponent::GetShipBasis(FVector& OutForward, FVector& OutRight, FVector& OutUp) const
{
	if (const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this))
	{
		const FTransform Pivot = Exterior->GetShipPivotTransform();
		OutForward = Pivot.GetUnitAxis(EAxis::X);
		OutRight = Pivot.GetUnitAxis(EAxis::Y);
		OutUp = Pivot.GetUnitAxis(EAxis::Z);
		return true;
	}
	if (const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
	{
		OutForward = Volume->GetNoseDirection();
		OutUp = FVector::UpVector;
		OutRight = FVector::CrossProduct(OutUp, OutForward).GetSafeNormal();
		return !OutForward.IsNearlyZero();
	}
	return false;
}

void UShipNavComponent::KickLoose(const FVector& ShipFrameKickCmS, float RandomSpreadCmS, const TCHAR* Why, double Now)
{
	if (!IsKickAllowed() || Now - LastKickTime < ActiveTuning.KickCooldownSeconds * 0.5)
	{
		return;
	}

	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	FVector Forward, Right, Up;
	if (!Volume || !GetShipBasis(Forward, Right, Up))
	{
		return;
	}

	const FVector World = Forward * ShipFrameKickCmS.X + Right * ShipFrameKickCmS.Y + Up * ShipFrameKickCmS.Z;
	LastKickTime = Now;
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Felt motion: %s, kick %.0f cm/s (ship frame %s)."), Why, World.Size(), *ShipFrameKickCmS.ToCompactString());
	Volume->KickAllLoose(World, RandomSpreadCmS);
}

bool UShipNavComponent::IsFeltAllowedAnySide(const FShipNavNetState& State) const
{
	// Flight and (F7) the docking approach, out in space, no scripted roll running. The climb has its own shake; the
	// turnaround and the back-in are gentle (only a bump is felt, as a kick).
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const bool bFlying = State.Mode == EShipNavMode::Flight || (State.Mode == EShipNavMode::Docking && State.DockPhase == EShipDockPhase::Approach);
	// Earth launch E4: the roll and the climb (exterior Ground): the launch push and the nose-up tilt
	if (State.Mode == EShipNavMode::TakeoffRoll || State.Mode == EShipNavMode::Climb)
	{
		return true;
	}
	return bFlying && !ScriptedRoll.bActive && (!Launch || Launch->IsExteriorSpace());
}

void UShipNavComponent::UpdateFeltMotion(double Now)
{
	const FShipNavTuning& T = ActiveTuning;
	const FShipFeltMotionTuning& F = T.FeltMotion;
	constexpr float FeltGravityCmS2 = 980.0f;

	// The same felt push every machine works out from its render state (bank tilt downhill, throttle fore/aft); the
	// attitude and speed model are smooth already, so no extra filtering
	if (Sim.IsGroundLaunchMode())
	{
		return;	// Earth launch E3/E4: the ground launch feels its own (UpdateTaxiFelt, UpdateLaunchFelt, in their steps)
	}
	const bool bAllowed = IsKickAllowed() && IsFeltAllowedAnySide(Sim);
	const FShipFeltSample Sample = bAllowed ? ComputeShipFeltSample(Sim, T) : FShipFeltSample();
	FeltPushShip = Sample.PushShipCmS2;

	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	FVector Forward, Right, Up;
	const bool bBasis = GetShipBasis(Forward, Right, Up);
	const FVector World = bBasis ? Forward * FeltPushShip.X + Right * FeltPushShip.Y : FVector::ZeroVector;

	// Continuous push on loose bodies (the volume skips strapped ones and lets everything sleep under CalmG)
	if (Volume)
	{
		Volume->SetNavFeltMotion(World, F);
	}

	const float Horizontal = static_cast<float>(FVector2D(FeltPushShip.X, FeltPushShip.Y).Size());
	const float HorizontalG = Horizontal / FeltGravityCmS2;

	// Log when the cabin starts and stops feeling it (not every step)
	if (!bFeltLoggedActive && HorizontalG >= F.CalmG)
	{
		bFeltLoggedActive = true;
		FeltPeakG = HorizontalG;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Felt motion on: %.2f g (bank tilt %+.1f, pitch tilt %+.1f deg, %s)."),
			HorizontalG, Sample.BankTiltDeg, Sample.PitchTiltDeg, Sim.bAutopilot ? TEXT("AUTO") : TEXT("manual"));
	}
	else if (bFeltLoggedActive)
	{
		FeltPeakG = FMath::Max(FeltPeakG, HorizontalG);
		if (HorizontalG < F.CalmG * 0.8f)
		{
			bFeltLoggedActive = false;
			UE_LOG(LogShipNav, Log, TEXT("[Nav] Felt motion calm again (peak %.2f g; crates slide from about %.2f g)."), FeltPeakG, F.FullSlideG);
		}
	}

	// Hard manoeuvre: one kick along the felt push when either axis crosses its own threshold (re-armed once both are under
	// 70 % of theirs). Design call (16 Dec 2026): sideways (the bank) at HardManoeuvreThresholdCmS2, fore/aft (throttle,
	// pitch) at the much higher HardManoeuvreForeAftThresholdCmS2, so a throttle chop alone never kicks; only an extreme
	// slam does. A threshold of 0 turns its axis off. AUTO never kicks.
	const float SideLevel = T.HardManoeuvreThresholdCmS2 > KINDA_SMALL_NUMBER
		? FMath::Abs(static_cast<float>(FeltPushShip.Y)) / T.HardManoeuvreThresholdCmS2 : 0.0f;
	const float ForeAftLevel = T.HardManoeuvreForeAftThresholdCmS2 > KINDA_SMALL_NUMBER
		? FMath::Abs(static_cast<float>(FeltPushShip.X)) / T.HardManoeuvreForeAftThresholdCmS2 : 0.0f;
	const float KickLevel = FMath::Max(SideLevel, ForeAftLevel);
	if (KickLevel < 0.7f)
	{
		bHardManoeuvreArmed = true;
	}
	if (bAllowed && bHardManoeuvreArmed && KickLevel > 1.0f && !Sim.bAutopilot
		&& Now - LastKickTime >= T.KickCooldownSeconds)
	{
		bHardManoeuvreArmed = false;
		const FVector Direction = FVector(FeltPushShip.X, FeltPushShip.Y, 0.0f).GetSafeNormal();
		KickLoose(Direction * FMath::Min(Horizontal * T.FeltKickSeconds, T.FeltKickMaxCmS), 10.0f,
			SideLevel >= ForeAftLevel ? TEXT("hard manoeuvre (bank)") : TEXT("hard manoeuvre (throttle slam)"), Now);
	}

	// Standing passengers sway (stumble downhill) on a hard push; seated and belted ones hold on
	if (bAllowed && Volume && bBasis && F.PassengerSwayG > 0.0f && HorizontalG >= F.PassengerSwayG
		&& Now - LastSwayTime >= F.PassengerSwayCooldownSeconds && Now - LastKickTime >= 0.5)
	{
		LastSwayTime = Now;
		Volume->NotifyPassengerSway(World, HorizontalG / F.PassengerSwayG);
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Felt motion: passengers sway (%.2f g)."), HorizontalG);
	}
}

void UShipNavComponent::UpdateScriptedRoll(double Now)
{
	if (!ScriptedRoll.bActive)
	{
		return;
	}
	if (Now >= ScriptedRoll.StartServerTime + ScriptedRoll.DurationSeconds)
	{
		StopScriptedRoll(TEXT("done"));
	}
}

bool UShipNavComponent::StartScriptedRoll(float Seconds, int32 Direction, AActor* RequestedBy)
{
	if (!HasServerAuthority() || ScriptedRoll.bActive || Sim.Mode != EShipNavMode::Flight)
	{
		return false;
	}

	ScriptedRoll.bActive = true;
	ScriptedRoll.StartServerTime = GetServerNow() + 0.3;	// clients get the state before it begins
	ScriptedRoll.DurationSeconds = Seconds > 0.0f ? FMath::Clamp(Seconds, 2.0f, 60.0f) : ActiveTuning.FeltMotion.ScriptedRollSeconds;
	ScriptedRoll.Direction = Direction < 0 ? -1 : 1;
	++ScriptedRoll.Serial;
	if (ScriptedRoll.Serial == 0)
	{
		ScriptedRoll.Serial = 1;	// a byte: skip 0 on the wrap, which means "no roll yet" (the movement's roll check needs it)
	}
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	// The gravity generator lets go: one sideways kick (unbelted passengers are thrown, standing ones may fall; passengers
	// keep normal gravity in this prototype)
	FVector Forward, Right, Up;
	if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
	{
		if (GetShipBasis(Forward, Right, Up))
		{
			Volume->KickAllLoose(Right * (50.0f * ScriptedRoll.Direction), 10.0f);
		}
		Volume->SetNavFeltMotion(FVector::ZeroVector, ActiveTuning.FeltMotion);
	}

	UE_LOG(LogShipNav, Log, TEXT("[Nav] Scripted roll #%d (%s, %.1f s) requested by %s: players and loose bodies fall round the cabin."),
		ScriptedRoll.Serial, ScriptedRoll.Direction > 0 ? TEXT("right") : TEXT("left"), ScriptedRoll.DurationSeconds, *GetNameSafe(RequestedBy));
	return true;
}

void UShipNavComponent::StopScriptedRoll(const TCHAR* Why)
{
	if (!HasServerAuthority() || !ScriptedRoll.bActive)
	{
		return;
	}
	ScriptedRoll.bActive = false;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Scripted roll #%d ended (%s)."), ScriptedRoll.Serial, Why);
}

bool UShipNavComponent::GetScriptedRollAngleDeg(float& OutDeg) const
{
	return ScriptedRoll.GetAngleDeg(GetServerNow(), OutDeg);
}

FVector UShipNavComponent::GetCabinGravityDirection(float RollDeg) const
{
	// The ship rolled right by RollDeg: the outside "down" seen from the cabin swings toward the right wall
	FVector Forward, Right, Up;
	if (!GetShipBasis(Forward, Right, Up))
	{
		Right = FVector::RightVector;
		Up = FVector::UpVector;
	}
	const float Rad = FMath::DegreesToRadians(RollDeg);
	return (Right * FMath::Sin(Rad) - Up * FMath::Cos(Rad)).GetSafeNormal();
}

FQuat UShipNavComponent::GetDrawAttitude() const
{
	const FQuat Attitude = RenderState.Attitude.Quaternion();
	float RollDeg = 0.0f;
	if (GetScriptedRollAngleDeg(RollDeg))
	{
		return Attitude * FRotator(0.0f, 0.0f, RollDeg).Quaternion();
	}
	return Attitude;
}

void UShipNavComponent::UpdateRenderFelt()
{
	if (!IsFeltAllowedAnySide(RenderState))
	{
		RenderFelt = FShipFeltSample();
		RenderFeltWorld = FVector::ZeroVector;
		return;
	}

	RenderFelt = ComputeShipFeltSample(RenderState, GetTuningAnySide());
	FVector Forward, Right, Up;
	RenderFeltWorld = GetShipBasis(Forward, Right, Up)
		? Forward * RenderFelt.PushShipCmS2.X + Right * RenderFelt.PushShipCmS2.Y : FVector::ZeroVector;
}

float UShipNavComponent::GetCameraFeltRollDeg() const
{
	return -RenderFelt.BankTiltDeg * GetFeltTuning().CameraRollPerTiltDeg;
}

float UShipNavComponent::GetCameraFeltShake() const
{
	const FShipFeltMotionTuning& F = GetFeltTuning();
	const float Level = (RenderFelt.ManoeuvreLevel - F.ShakeDeadZone) / FMath::Max(1.0f - F.ShakeDeadZone, 0.05f);
	return FMath::Clamp(Level, 0.0f, 1.5f) * F.CameraShakeAtFullManoeuvre;
}

// ---------------------------------------------------------------------------------------------------------------
// Replication and smoothing

void UShipNavComponent::PublishStep()
{
	SimPrev = NetState;

	const bool bResting = Sim.Mode == EShipNavMode::Parked || Sim.Mode == EShipNavMode::Docked;
	if (bResting && TTMShipNavLocal::NavRestingStateSame(Sim, NetState))
	{
		// Nothing moved: keep the old snapshot (and its time stamp) so nothing is resent
		return;
	}
	NetState = Sim;
}

void UShipNavComponent::BroadcastAutopilotIfChanged()
{
	if (Sim.bAutopilot != bShownAutopilot)
	{
		bShownAutopilot = Sim.bAutopilot;
		OnAutopilotChanged.Broadcast(bShownAutopilot);
	}
}

void UShipNavComponent::OnRep_NetState()
{
	using namespace TTMShipNavLocal;

	if (Snapshots.Num() > 0 && NetState.ServerTime < Snapshots.Last().ServerTime)
	{
		// Time went backwards (should not happen): start over
		Snapshots.Reset();
		bRenderClockValid = false;
	}

	if (Snapshots.Num() > 0 && NetState.ServerTime == Snapshots.Last().ServerTime)
	{
		Snapshots.Last() = NetState;
	}
	else
	{
		Snapshots.Add(NetState);
		if (Snapshots.Num() > NavMaxSnapshots)
		{
			Snapshots.RemoveAt(0, Snapshots.Num() - NavMaxSnapshots);
		}
	}

	if (NetState.bAutopilot != bShownAutopilot)
	{
		bShownAutopilot = NetState.bAutopilot;
		OnAutopilotChanged.Broadcast(bShownAutopilot);
	}

	// A counter, not a reset to 0: any change is a new bump (it only goes up and wraps)
	if (NetState.WallBumpCount != ShownWallBumpCount)
	{
		ShownWallBumpCount = NetState.WallBumpCount;
		OnLaneWallBump.Broadcast(0.0f);
	}

	BroadcastDockStateChanges(NetState);
}

void UShipNavComponent::OnRep_PilotPawn()
{
	OnPilotChanged.Broadcast(PilotPawn);
}

void UShipNavComponent::UpdateRenderState(float DeltaTime)
{
	if (HasServerAuthority())
	{
		// The host draws between its last two steps (one step behind, smooth at any frame rate)
		const float Alpha = static_cast<float>(StepAccumulator / TTMShipNavLocal::NavStepSeconds);
		RenderState = FShipNavNetState::Interpolate(SimPrev, NetState, Alpha);
		return;
	}

	UpdateClientRenderState(DeltaTime);
}

void UShipNavComponent::UpdateClientRenderState(float DeltaTime)
{
	using namespace TTMShipNavLocal;

	if (Snapshots.Num() == 0)
	{
		RenderState = NetState;
		return;
	}

	// The render clock runs at real speed, nudged (+-10%) toward "newest snapshot minus the delay"; a big gap snaps it
	const double Newest = Snapshots.Last().ServerTime;
	const double Target = Newest - NavInterpDelaySeconds;
	if (!bRenderClockValid || FMath::Abs(RenderClock - Target) > NavClockSnapSeconds)
	{
		RenderClock = Target;
		bRenderClockValid = true;
	}
	else
	{
		const double Rate = FMath::Clamp(1.0 + (Target - RenderClock), 0.9, 1.1);
		RenderClock += static_cast<double>(DeltaTime) * Rate;
	}
	RenderClock = FMath::Min(RenderClock, Newest + NavMaxExtrapolateSeconds);

	if (RenderClock <= Snapshots[0].ServerTime)
	{
		RenderState = Snapshots[0];
	}
	else if (RenderClock >= Newest)
	{
		RenderState = Snapshots.Last().Extrapolated(static_cast<float>(RenderClock - Newest));
	}
	else
	{
		int32 Index = 0;
		while (Index + 1 < Snapshots.Num() && Snapshots[Index + 1].ServerTime <= RenderClock)
		{
			++Index;
		}
		const FShipNavNetState& A = Snapshots[Index];
		const FShipNavNetState& B = Snapshots[Index + 1];
		const double Span = B.ServerTime - A.ServerTime;
		const float Alpha = Span > KINDA_SMALL_NUMBER ? static_cast<float>((RenderClock - A.ServerTime) / Span) : 1.0f;
		RenderState = FShipNavNetState::Interpolate(A, B, Alpha);

		// Drop what the clock has passed (keep the one before it)
		if (Index > 0)
		{
			Snapshots.RemoveAt(0, Index);
		}
	}

	// F7: the docking operator's own view runs ahead on its own inputs
	ApplyLocalDockPrediction(DeltaTime);
}

// ---------------------------------------------------------------------------------------------------------------
// Queries

FVector2D UShipNavComponent::GetLaneOffsetNormalized() const
{
	float HalfWidth = LegInfo.LaneHalfWidthM;
	float HalfHeight = LegInfo.LaneHalfHeightM;
	GetLaneHalfSizes(RenderState, GetTuningAnySide(), HalfWidth, HalfHeight);
	return FVector2D(RenderState.Lateral / FMath::Max(HalfWidth, 1.0f), RenderState.Vertical / FMath::Max(HalfHeight, 1.0f));
}

float UShipNavComponent::GetDistanceToArrivalM() const
{
	if (RenderState.Mode == EShipNavMode::Flight && LegInfo.bLegActive)
	{
		return FMath::Max(0.0f, LegInfo.LegStartDistance + LegInfo.LegLength - RenderState.Distance);
	}
	if (RenderState.Mode == EShipNavMode::Docking || RenderState.Mode == EShipNavMode::Flight)
	{
		return FMath::Max(0.0f, LegInfo.DockDistance - RenderState.Distance);
	}
	return -1.0f;
}

float UShipNavComponent::GetSecondsToArrival() const
{
	if (RenderState.Mode != EShipNavMode::Flight || !LegInfo.bLegActive)
	{
		return -1.0f;
	}

	if (RenderState.bOnSchedule && LegInfo.LegSeconds > 0.0f)
	{
		return FMath::Max(0.0f, static_cast<float>(LegInfo.LegStartServerTime + LegInfo.LegSeconds - GetServerNow()));
	}

	const float Remaining = FMath::Max(0.0f, LegInfo.LegStartDistance + LegInfo.LegLength - RenderState.Distance);
	const float Forward = static_cast<float>(RenderState.GetRouteVelocity().X);
	return Remaining / FMath::Max(Forward, 1.0f);
}

FString UShipNavComponent::BuildNavLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	OutColor = FLinearColor::White;
	const UShipNavComponent* Nav = Get(WorldContextObject);
	if (!Nav)
	{
		return FString();
	}

	const FShipNavNetState& S = Nav->RenderState;
	if (S.Mode == EShipNavMode::Parked || S.Mode == EShipNavMode::Docked)
	{
		return FString();
	}

	const APawn* Pilot = Nav->PilotPawn;
	const FString PilotName = Pilot ? UCrewVitalsComponent::GetCrewNameFor(Pilot) : FString(TEXT("none"));
	if (S.Mode == EShipNavMode::Taxi)
	{
		// Earth launch E1: the taxi line
		float Cross = 0.0f;
		float Along = 0.0f;
		const bool bLine = Nav->GetTaxiLineOffset(Cross, Along);
		return FString::Printf(TEXT("Nav Taxi %s | pilot: %s | %.1f m/s thr %.0f%%%s | nose wheel %+.0f deg | field (%.0f, %.0f) m hdg %+.0f | %s"),
			S.bAutopilot ? TEXT("AUTO") : TEXT("manual"), *PilotName, S.Speed, S.Throttle * 100.0f, S.TaxiBrake > 0.05f ? TEXT(" BRAKE") : TEXT(""),
			S.NoseWheelDeg, S.GroundX, S.GroundY, S.GroundHeadingDeg,
			bLine ? *FString::Printf(TEXT("line %s %.1f m, %.0f m along"), Cross >= 0.0f ? TEXT("R") : TEXT("L"), FMath::Abs(Cross), Along) : TEXT("no taxi line"));
	}
	const bool bDrifting = S.Mode == EShipNavMode::Flight && !S.bAutopilot && !Pilot;

	FString Line = FString::Printf(TEXT("Nav %s %s | pilot: %s | %.0f m/s thr %.0f%% | lane R %.0f U %.0f m | P %.0f Y %.0f R %.0f | fuel %.0f%%"),
		TTMShipNavLocal::NavModeName(S.Mode),
		S.bAutopilot ? (S.bOnSchedule ? TEXT("AUTO on schedule") : TEXT("AUTO")) : (bDrifting ? TEXT("DRIFTING") : TEXT("manual")),
		*PilotName, S.Speed, S.Throttle * 100.0f, S.Lateral, S.Vertical,
		S.Attitude.Pitch, S.Attitude.Yaw, S.Attitude.Roll, S.FuelPercent);

	const float Seconds = Nav->GetSecondsToArrival();
	const float Metres = Nav->GetDistanceToArrivalM();
	if (Seconds >= 0.0f)
	{
		Line += FString::Printf(TEXT(" | arrive %s (%.1f km)"), *TTMShipNavLocal::FormatNavClock(Seconds), Metres / 1000.0f);
	}
	else if (Metres >= 0.0f)
	{
		Line += FString::Printf(TEXT(" | dock in %.0f m"), Metres);
	}
	if (S.bInLaneWall)
	{
		Line += TEXT(" | LANE WALL");
	}
	if (S.Mode == EShipNavMode::Docking)
	{
		Line += FString::Printf(TEXT(" | dock %s"), *Nav->BuildDockSummary());
	}
	const FString FlyDamageSummary = Nav->BuildFlyDamageSummary();
	if (!FlyDamageSummary.IsEmpty())
	{
		Line += TEXT(" | ") + FlyDamageSummary;
	}
	const bool bOutOfFuel = (S.Mode == EShipNavMode::Flight || S.Mode == EShipNavMode::Docking) && IsShipFuelDry(S);
	if (bOutOfFuel)
	{
		Line += TEXT(" | OUT OF FUEL: coasting");
	}

	if (S.bInLaneWall || bDrifting || bOutOfFuel)
	{
		OutColor = FLinearColor(1.0f, 0.55f, 0.1f);
	}
	return Line;
}

void UShipNavComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	FLinearColor Unused;
	const FString Line = BuildNavLine(this, Unused);
	OutLines.Add(Line.IsEmpty() ? FString::Printf(TEXT("Nav %s | AUTO %s | pilot: %s | fuel %.0f%% | distance %.0f m"),
		TTMShipNavLocal::NavModeName(RenderState.Mode), RenderState.bAutopilot ? TEXT("on") : TEXT("off"),
		*GetNameSafe(PilotPawn ? PilotPawn->GetPlayerState() : nullptr), RenderState.FuelPercent, RenderState.Distance) : Line);

	OutLines.Add(FString::Printf(TEXT("  Leg: %s%s, start %.0f m, length %.0f m (%.0f s on AUTO), dock stop %.0f m, route distance %.0f m"),
		LegInfo.bLegActive ? TEXT("active") : TEXT("none"), LegInfo.bLegEndsCruise ? TEXT(" (ends Cruise)") : TEXT(""),
		LegInfo.LegStartDistance, LegInfo.LegLength, LegInfo.LegSeconds, LegInfo.DockDistance, RenderState.Distance));
	OutLines.Add(FString::Printf(TEXT("  Rates P %.1f Y %.1f R %.1f deg/s | yoke P %.2f Y %.2f R %.2f | lever %.2f | wall bumps %d | snaps %d"),
		RenderState.PitchRate, RenderState.YawRate, RenderState.RollRate, RenderState.YokePitch, RenderState.YokeYaw, RenderState.YokeRoll,
		RenderState.ThrottleLever, RenderState.WallBumpCount, RenderState.SnapCount));

	{
		float RollDeg = 0.0f;
		const bool bRolling = GetScriptedRollAngleDeg(RollDeg);
		const FVector Push = RenderFelt.PushShipCmS2;
		OutLines.Add(FString::Printf(TEXT("  Felt: push fwd %+.0f right %+.0f cm/s^2 (%.2f g) | tilt bank %+.1f pitch %+.1f deg | manoeuvre %.2f | camera roll %+.1f shake %.2f | roll %s"),
			Push.X, Push.Y, FVector2D(Push.X, Push.Y).Size() / 980.0f, RenderFelt.BankTiltDeg, RenderFelt.PitchTiltDeg,
			RenderFelt.ManoeuvreLevel, GetCameraFeltRollDeg(), GetCameraFeltShake(),
			bRolling ? *FString::Printf(TEXT("%.0f deg"), RollDeg) : (ScriptedRoll.bActive ? TEXT("pending") : TEXT("none"))));
	}

	GetDockDebugLines(OutLines);
	GetFlyDamageDebugLines(OutLines);
	if (RenderState.Mode == EShipNavMode::Taxi || RenderState.HasGroundPose())
	{
		GetTaxiDebugLines(OutLines);
	}

	if (HasServerAuthority())
	{
		OutLines.Add(FString::Printf(TEXT("  Server: felt push %s cm/s^2 | drift bias %+.2f deg/s | pilot input %s"),
			*FeltPushShip.ToCompactString(), DriftBiasDegS,
			bDebugInputHeld ? TEXT("debug held") : (PilotInputServerTime >= 0.0 ? *FString::Printf(TEXT("%.2f s old"), GetServerNow() - PilotInputServerTime) : TEXT("none"))));
	}
	else
	{
		OutLines.Add(FString::Printf(TEXT("  Client: %d snapshots, render %.3f s behind the newest"),
			Snapshots.Num(), Snapshots.Num() > 0 ? Snapshots.Last().ServerTime - RenderClock : 0.0));
	}
}

void UShipNavComponent::RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
#if !UE_BUILD_SHIPPING
	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("not the server."));
		return;
	}

	const FString Arg = Args.TrimStartAndEnd();
	auto ParseOnOff = [&Arg](bool bCurrent) -> bool
	{
		if (Arg.Equals(TEXT("on"), ESearchCase::IgnoreCase) || Arg == TEXT("1"))
		{
			return true;
		}
		if (Arg.Equals(TEXT("off"), ESearchCase::IgnoreCase) || Arg == TEXT("0"))
		{
			return false;
		}
		return !bCurrent;
	};

	// F7a: NavFlyDamage, NavSputter, NavFlyDamageOff
	if (RunFlyDamageDebugCommand(From, Command, Arg, OutLines))
	{
		return;
	}

	// F4 asteroid field commands (NavField, NavFieldStatus, NavFieldNow, NavFieldGod, NavRock)
	if (Command.StartsWith(TEXT("Field"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("Rock"), ESearchCase::IgnoreCase))
	{
		if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
		{
			Field->RunDebugCommand(From, Command, Args, OutLines);
		}
		else
		{
			OutLines.Add(TEXT("no asteroid field component on the game state."));
		}
		return;
	}

	if (Command.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
	{
		const bool bWant = ParseOnOff(bAutoWanted);
		const bool bDone = SetAutopilot(bWant, From);
		OutLines.Add(bDone ? FString::Printf(TEXT("AUTO %s."), Sim.bAutopilot ? TEXT("on") : TEXT("off"))
			: FString::Printf(TEXT("AUTO can't be switched off during %s."), TTMShipNavLocal::NavModeName(Sim.Mode)));
	}
	else if (Command.Equals(TEXT("Pilot"), ESearchCase::IgnoreCase))
	{
		APawn* Pawn = From ? From->GetPawn() : nullptr;
		const bool bWant = ParseOnOff(Pawn && PilotPawn == Pawn);
		if (bWant)
		{
			OutLines.Add(SetPilot(Pawn) ? TEXT("you are the pilot (no seat; NavInput to fly).") : TEXT("no pawn."));
		}
		else
		{
			ClearPilot(Pawn);
			OutLines.Add(TEXT("you left the pilot seat."));
		}
	}
	else if (Command.Equals(TEXT("Roll"), ESearchCase::IgnoreCase))
	{
		// NavRoll [seconds] [left|right] | stop
		TArray<FString> Parts;
		Arg.ParseIntoArrayWS(Parts);
		if (Parts.Num() > 0 && Parts[0].Equals(TEXT("stop"), ESearchCase::IgnoreCase))
		{
			StopScriptedRoll(TEXT("NavRoll stop"));
			OutLines.Add(TEXT("scripted roll stopped."));
		}
		else
		{
			float Seconds = 0.0f;
			int32 Direction = 1;
			for (const FString& Part : Parts)
			{
				if (Part.Equals(TEXT("left"), ESearchCase::IgnoreCase))
				{
					Direction = -1;
				}
				else if (Part.Equals(TEXT("right"), ESearchCase::IgnoreCase))
				{
					Direction = 1;
				}
				else if (Part.IsNumeric())
				{
					Seconds = FCString::Atof(*Part);
				}
			}
			if (StartScriptedRoll(Seconds, Direction, From))
			{
				OutLines.Add(FString::Printf(TEXT("scripted full roll %s over %.1f s (debug prototype)."),
					Direction > 0 ? TEXT("right") : TEXT("left"), ScriptedRoll.DurationSeconds));
			}
			else
			{
				OutLines.Add(ScriptedRoll.bActive ? TEXT("a roll is already running (NavRoll stop).")
					: FString::Printf(TEXT("only in Flight (now %s)."), TTMShipNavLocal::NavModeName(Sim.Mode)));
			}
		}
	}
	else if (Command.Equals(TEXT("Fuel"), ESearchCase::IgnoreCase))
	{
		// NavFuel <percent>: set the tank (test the OUT OF FUEL coast with NavFuel 0)
		if (Arg.IsNumeric())
		{
			Sim.FuelPercent = FMath::Clamp(FCString::Atof(*Arg), 0.0f, 100.0f);
			if (AActor* Owner = GetOwner())
			{
				Owner->ForceNetUpdate();
			}
			UE_LOG(LogShipNav, Log, TEXT("[Nav] Debug: fuel set to %.1f%% (requested by %s)."), Sim.FuelPercent, *GetNameSafe(From ? From->PlayerState : nullptr));
			OutLines.Add(FString::Printf(TEXT("fuel %.1f%%%s."), Sim.FuelPercent, IsShipFuelDry(Sim) ? TEXT(": OUT OF FUEL, the ship coasts") : TEXT("")));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("usage: NavFuel <percent 0-100> (now %.1f%%)."), Sim.FuelPercent));
		}
	}
	else if (Command.Equals(TEXT("Input"), ESearchCase::IgnoreCase))
	{
		if (Arg.Equals(TEXT("off"), ESearchCase::IgnoreCase) || Arg.IsEmpty())
		{
			bDebugInputHeld = false;
			PilotInput.Pitch = PilotInput.Yaw = PilotInput.Roll = 0.0f;
			OutLines.Add(TEXT("debug input released (yoke centred)."));
		}
		else
		{
			TArray<FString> Parts;
			Arg.ParseIntoArrayWS(Parts);
			FShipPilotInput Input;
			Input.Pitch = Parts.IsValidIndex(0) ? FCString::Atof(*Parts[0]) : 0.0f;
			Input.Yaw = Parts.IsValidIndex(1) ? FCString::Atof(*Parts[1]) : 0.0f;
			Input.Roll = Parts.IsValidIndex(2) ? FCString::Atof(*Parts[2]) : 0.0f;
			Input.Throttle = Parts.IsValidIndex(3) ? FCString::Atof(*Parts[3]) : Sim.ThrottleLever;
			if (From && From->GetPawn() && PilotPawn != From->GetPawn())
			{
				SetPilot(From->GetPawn());
			}
			bDebugInputHeld = false;	// a held input is replaced by the new one (ReceivePilotInput skips packets while held)
			ReceivePilotInput(From, Input);
			bDebugInputHeld = PilotPawn != nullptr && From && PilotPawn == From->GetPawn();
			OutLines.Add(bDebugInputHeld ? FString::Printf(TEXT("holding yoke P %.2f Y %.2f R %.2f, throttle %.2f (AUTO %s)."),
				PilotInput.Pitch, PilotInput.Yaw, PilotInput.Roll, PilotInput.Throttle, Sim.bAutopilot ? TEXT("on: AUTO flies") : TEXT("off"))
				: TEXT("no pawn to fly with."));
		}
	}
	else
	{
		GetDebugLines(OutLines);
	}
#endif
}
