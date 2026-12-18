// Copyright Epic Games, Inc. All Rights Reserved.

#include "Arrival/ArrivalSequenceComponent.h"
#include "Arrival/ArrivalMotionBridge.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Flight/ShipNavComponent.h"
#include "Docking/DockingControlComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/ShipMotionBridge.h"
#include "ToTheMoonGameMode.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Physics/ShipInteriorVolume.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogArrival);

namespace TTMArrivalSeqHelpers
{
	/** The docking timeline's step (s). */
	constexpr float ArrivalTimelineStepSeconds = 0.1f;

	const TCHAR* const ArrivalClampClunkSoundPath = TEXT("/Game/Audio/SFX/SFX_ClampClunk.SFX_ClampClunk");

	FString ArrivalPhaseName(EMissionPhase Phase)
	{
		return UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString();
	}

	/** F7: nothing latched this long after Arrival began (a stuck nav): dock anyway (s). */
	constexpr float ArrivalBackInSafetySeconds = 600.0f;

	const TCHAR* ArrivalDockPhaseWord(EShipDockPhase Phase)
	{
		switch (Phase)
		{
		case EShipDockPhase::Approach:		return TEXT("approach");
		case EShipDockPhase::Turnaround:	return TEXT("turnaround");
		case EShipDockPhase::BackIn:		return TEXT("back-in");
		case EShipDockPhase::Bounce:		return TEXT("bump!");
		case EShipDockPhase::GoAround:		return TEXT("go-around");
		case EShipDockPhase::Latched:		return TEXT("latched");
		default:							return TEXT("docking");
		}
	}

	/** "0:31" */
	FString ArrivalFormatClock(float Seconds)
	{
		const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}
}

UArrivalSequenceComponent::UArrivalSequenceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	NetState.DestinationName = UMissionTemplate::GetDefaultDestinationName().ToString();

	// The game state has no Blueprint to set it on: a code default (cooked via DirectoriesToAlwaysCook /Game/Audio)
	static ConstructorHelpers::FObjectFinder<USoundBase> ArrivalClunkSoundFinder(TTMArrivalSeqHelpers::ArrivalClampClunkSoundPath);
	if (ArrivalClunkSoundFinder.Succeeded())
	{
		ClampClunkSound = ArrivalClunkSoundFinder.Object;
	}
}

void UArrivalSequenceComponent::OnRep_NetState()
{
	// A new mission resets the count to 0: silent, and the next mission's first clunk (1) plays again. Only a change to
	// a non-zero count is a clunk.
	if (NetState.ClunkCount == 0)
	{
		ShownClunkCount = 0;
	}
	else if (ShownClunkCount != NetState.ClunkCount)
	{
		ShownClunkCount = NetState.ClunkCount;
		PlayClunkSound();
	}
}

void UArrivalSequenceComponent::PlayClunkSound() const
{
	if (!ClampClunkSound)
	{
		return;
	}
	// At the ship (the interior volume), else 2D
	if (const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
	{
		UGameplayStatics::PlaySoundAtLocation(this, ClampClunkSound, Volume->GetActorLocation());
	}
	else
	{
		UGameplayStatics::PlaySound2D(this, ClampClunkSound);
	}
}

UArrivalSequenceComponent* UArrivalSequenceComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UArrivalSequenceComponent>() : nullptr;
}

void UArrivalSequenceComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UArrivalSequenceComponent, NetState);
}

void UArrivalSequenceComponent::BeginPlay()
{
	Super::BeginPlay();

	// Clunks after this play (initial values never fire OnRep)
	ShownClunkCount = NetState.ClunkCount;

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
	if (!Director)
	{
		UE_LOG(LogArrival, Error, TEXT("Arrival sequence: no mission director on %s; the ship will never dock."), *GetNameSafe(GetOwner()));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &UArrivalSequenceComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &UArrivalSequenceComponent::HandlePhaseChanged);

	// F7: the latch starts the clunk, the depot swap and the unload
	if (UShipNavComponent* Nav = GetOwner()->FindComponentByClass<UShipNavComponent>())
	{
		Nav->OnDockLatched.AddUniqueDynamic(this, &UArrivalSequenceComponent::HandleDockLatched);
	}

	UE_LOG(LogArrival, Log, TEXT("Arrival sequence ready (docking brake: %s, clamp clunk: %s, crate hard impacts: %s)."),
		TTMArrivalMotionBridge::HasDockingBrake() ? TEXT("physics-netcode API") : TEXT("fallback, no brake"),
		TTMArrivalMotionBridge::HasKickAllLoose() ? TEXT("physics-netcode API") : TEXT("fallback, KickActor per body"),
		TTMArrivalMotionBridge::HasCrateHardImpactEvent() ? TEXT("physics-netcode API") : TEXT("not built yet, only CrateDamage dents"));
}

void UArrivalSequenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DockingTimerHandle);
	}

	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UArrivalSequenceComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UArrivalSequenceComponent::HandlePhaseChanged);
	}

	Super::EndPlay(EndPlayReason);
}

bool UArrivalSequenceComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UArrivalSequenceComponent::GetNow() const
{
	return UPreflightChecklistComponent::GetServerWorldSeconds(this);
}

EMissionPhase UArrivalSequenceComponent::GetCurrentPhase() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return Director ? Director->GetCurrentPhase() : EMissionPhase::None;
}

bool UArrivalSequenceComponent::IsAfterArrivalPhase(EMissionPhase Phase)
{
	return Phase == EMissionPhase::CargoUnload || Phase == EMissionPhase::ShoreLeave || Phase == EMissionPhase::Refuel
		|| Phase == EMissionPhase::Payout;
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

FString UArrivalSequenceComponent::GetDestinationName() const
{
	return NetState.DestinationName.IsEmpty() ? UMissionTemplate::GetDefaultDestinationName().ToString() : NetState.DestinationName;
}

float UArrivalSequenceComponent::GetDockingElapsedSeconds() const
{
	if (!NetState.bDocking)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(GetNow() - NetState.DockingStartServerTime));
}

float UArrivalSequenceComponent::GetSecondsUntilArrival(const UObject* WorldContextObject)
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Director || !Director->IsMissionActive())
	{
		return -1.0f;
	}

	const FMissionPhaseState& State = Director->GetPhaseState();
	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	if (!Phases.IsValidIndex(State.PhaseIndex))
	{
		return -1.0f;
	}

	// The current phase's own countdown, then every phase before Arrival must move on by itself too
	float CurrentLeft = Director->GetAutoAdvanceSecondsLeft();

	// Since F1 the nav state ends Cruise on arrival distance (Docs/ShipFlightDamage_Plan.md): its own estimate
	if (CurrentLeft < 0.0f && State.Phase == EMissionPhase::Cruise && State.bAutoAdvanceSuspended)
	{
		const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
		CurrentLeft = Nav ? Nav->GetSecondsToArrival() : -1.0f;
	}
	if (CurrentLeft < 0.0f)
	{
		return -1.0f;
	}

	float Total = CurrentLeft;
	for (int32 Index = State.PhaseIndex + 1; Index < Phases.Num(); ++Index)
	{
		const FMissionPhaseEntry& Entry = Phases[Index];
		if (Entry.Phase == EMissionPhase::Arrival)
		{
			return Total;
		}
		if (Entry.AutoAdvanceSeconds <= 0.0f)
		{
			return -1.0f;
		}
		Total += Entry.AutoAdvanceSeconds;
	}
	return -1.0f;
}

FString UArrivalSequenceComponent::BuildArrivalLine(const UObject* WorldContextObject)
{
	const UArrivalSequenceComponent* Arrival = Get(WorldContextObject);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Arrival || !Director || !Director->IsMissionActive())
	{
		return FString();
	}

	const EMissionPhase Phase = Director->GetCurrentPhase();
	const FString Destination = Arrival->GetDestinationName();

	if (Phase == EMissionPhase::Cruise || Phase == EMissionPhase::InFlightEvents || Phase == EMissionPhase::TicketCheck)
	{
		const float Seconds = GetSecondsUntilArrival(WorldContextObject);
		if (Seconds < 0.0f)
		{
			return FString();
		}
		return FString::Printf(TEXT("Arriving at %s in %s"), *Destination, *TTMArrivalSeqHelpers::ArrivalFormatClock(Seconds));
	}

	if (Phase == EMissionPhase::Arrival && Arrival->NetState.bDocking && Arrival->NetState.bBackInMode)
	{
		if (Arrival->NetState.LatchServerTime > 0.0)
		{
			return FString::Printf(TEXT("Docking at %s: latched, clamps closing"), *Destination);
		}
		const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
		return FString::Printf(TEXT("Docking at %s: %s"), *Destination,
			TTMArrivalSeqHelpers::ArrivalDockPhaseWord(Nav ? Nav->GetDockPhase() : EShipDockPhase::None));
	}

	if (Phase == EMissionPhase::Arrival && Arrival->NetState.bDocking)
	{
		const int32 Elapsed = FMath::FloorToInt(Arrival->GetDockingElapsedSeconds());
		return FString::Printf(TEXT("Docking T+%d s of %.0f s"), FMath::Min(Elapsed, FMath::RoundToInt(Arrival->NetState.DockingSeconds)),
			Arrival->NetState.DockingSeconds);
	}

	const ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(WorldContextObject);
	if ((Phase == EMissionPhase::Arrival || IsAfterArrivalPhase(Phase)) && LaunchSequence && LaunchSequence->IsExteriorDepot())
	{
		return FString::Printf(TEXT("Docked at %s"), *Destination);
	}

	return FString();
}

void UArrivalSequenceComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	const ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	const FString Exterior = LaunchSequence ? ULaunchSequenceComponent::GetExteriorName(LaunchSequence->GetExterior()) : FString(TEXT("(no launch sequence)"));

	OutLines.Add(FString::Printf(TEXT("Arrival: destination %s | exterior %s | phase %s"), *GetDestinationName(), *Exterior,
		*TTMArrivalSeqHelpers::ArrivalPhaseName(GetCurrentPhase())));

	if (NetState.bDocking)
	{
		OutLines.Add(FString::Printf(TEXT("  Docking T+%.1f s of %.0f s (%s)"), GetDockingElapsedSeconds(), NetState.DockingSeconds,
			NetState.bBackInMode ? (NetState.LatchServerTime > 0.0 ? TEXT("F7 back-in: latched, depot and unload follow") : TEXT("F7 back-in: waiting for the nav's latch"))
			: (NetState.bWithMotion ? TEXT("with motion: brake, clunk") : TEXT("no motion: docked at once"))));
	}
	else
	{
		OutLines.Add(TEXT("  Not docking."));
	}

	const float UntilArrival = GetSecondsUntilArrival(this);
	if (UntilArrival >= 0.0f)
	{
		OutLines.Add(FString::Printf(TEXT("  Arrival in %.1f s (auto-advance)."), UntilArrival));
	}

	if (HasServerAuthority())
	{
		const FDockingTuning& T = ActiveTuning;
		OutLines.Add(FString::Printf(TEXT("  Server: brake %s%s | clunk %s | docked %s | lifted off %s, flew %s | timeline: brake %.1f-%.1f s, clunk %.1f s, depot %.1f s, move on %.1f s"),
			bBrakeStarted ? TEXT("started") : TEXT("not started"), bBrakeRunning ? TEXT(" (running)") : TEXT(""),
			bClunkDone ? TEXT("done") : TEXT("not yet"),
			(LaunchSequence && LaunchSequence->IsDockedAtDepot()) ? TEXT("yes") : TEXT("no"),
			(LaunchSequence && LaunchSequence->HasLiftedOff()) ? TEXT("yes") : TEXT("no"),
			(LaunchSequence && LaunchSequence->HasFlown()) ? TEXT("yes") : TEXT("no"),
			T.BrakeStartSeconds, T.BrakeEndSeconds, T.ClampSeconds, T.ExteriorSwitchSeconds, T.DockingSeconds));
		OutLines.Add(FString::Printf(TEXT("  Physics APIs: docking brake %s, KickAllLoose %s, crate hard impact %s"),
			TTMArrivalMotionBridge::HasDockingBrake() ? TEXT("yes") : TEXT("FALLBACK"),
			TTMArrivalMotionBridge::HasKickAllLoose() ? TEXT("yes") : TEXT("FALLBACK"),
			TTMArrivalMotionBridge::HasCrateHardImpactEvent() ? TEXT("yes") : TEXT("FALLBACK")));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission and phase events

void UArrivalSequenceComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DockingTimerHandle);
	}
	if (bBrakeRunning)
	{
		TTMArrivalMotionBridge::StopDockingBrake(this);
	}

	bBrakeStarted = false;
	bBrakeRunning = false;
	bClunkDone = false;
	bDockDone = false;
	ActiveTuning = GetDockingTuning(RunType);

	NetState = FArrivalNetState();
	ShownClunkCount = 0;
	NetState.DockingSeconds = ActiveTuning.DockingSeconds;
	NetState.DestinationName = GetTemplateDestinationName(RunType);
	ReplicateNow();
}

void UArrivalSequenceComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	// Leaving Arrival while the timeline runs (own flag, never OldPhase: Docs/Gotchas.md)
	if (NetState.bDocking && NewPhase != EMissionPhase::Arrival)
	{
		StopDocking(IsAfterArrivalPhase(NewPhase), TEXT("left Arrival early"));
	}

	if (NewPhase == EMissionPhase::Arrival)
	{
		StartDocking();
	}
	else if (IsAfterArrivalPhase(NewPhase))
	{
		// Got here without docking (a debug jump past Arrival): the ship is at the depot
		DockShip(TEXT("arrived by a phase jump"));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the docking timeline

void UArrivalSequenceComponent::StartDocking()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(DockingTimerHandle);
	if (bBrakeRunning)
	{
		TTMArrivalMotionBridge::StopDockingBrake(this);
	}

	ActiveTuning = GetDockingTuning(GetCurrentRunType());
	bBrakeStarted = false;
	bBrakeRunning = false;
	bClunkDone = false;
	bDockDone = false;

	// Motion only after a real flight, and only once per mission (a jump back into Arrival after docking: no second clunk)
	const ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	const bool bWithMotion = LaunchSequence && LaunchSequence->HasFlown() && !LaunchSequence->IsDockedAtDepot();

	NetState.bDocking = true;
	NetState.bWithMotion = bWithMotion;
	// F7: a new docking (also a jump back into Arrival) decides back-in mode and waits for its own latch again
	NetState.bBackInMode = false;
	NetState.LatchServerTime = 0.0;
	NetState.DockingStartServerTime = GetNow();
	NetState.DockingSeconds = ActiveTuning.DockingSeconds;
	ReplicateNow();

	TellAllPlayers(FString::Printf(TEXT("[Ship] Now docking at %s. Please hold on to something you are not delivering."), *GetDestinationName()));

	if (!bWithMotion)
	{
		DockShip(LaunchSequence && LaunchSequence->IsDockedAtDepot() ? TEXT("already docked") : TEXT("no flight this mission (debug jump): docked at once"));
	}

	UE_LOG(LogArrival, Log, TEXT("Arrival: docking at %s, %.0f s (%s)."), *GetDestinationName(), ActiveTuning.DockingSeconds,
		bWithMotion ? TEXT("brake, clunk, depot") : TEXT("no motion"));

	World->GetTimerManager().SetTimer(DockingTimerHandle, this, &UArrivalSequenceComponent::TickDocking, TTMArrivalSeqHelpers::ArrivalTimelineStepSeconds, true);
	TickDocking();
}

void UArrivalSequenceComponent::TickDocking()
{
	if (!NetState.bDocking)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(DockingTimerHandle);
		}
		return;
	}

	const FDockingTuning& T = ActiveTuning;
	const float Elapsed = static_cast<float>(GetNow() - NetState.DockingStartServerTime);

	// F7: the nav flies this docking (approach, turnaround, back-in): no brake, no clunk at T+8, no T+12. The latch
	// (HandleDockLatched) starts the rest. Decided before the clunk; a stubbed nav never leaves dock phase None.
	if (NetState.bWithMotion && !NetState.bBackInMode && !bClunkDone && IsNavDocking())
	{
		NetState.bBackInMode = true;
		if (bBrakeRunning)
		{
			TTMArrivalMotionBridge::StopDockingBrake(this);
			bBrakeRunning = false;
		}
		ReplicateNow();
		UE_LOG(LogArrival, Log, TEXT("Docking T+%.1f s: the nav flies the docking (F7); the clunk, depot and unload wait for the latch."), Elapsed);
	}
	if (NetState.bBackInMode)
	{
		TickBackIn(Elapsed);
		return;
	}

	if (NetState.bWithMotion)
	{
		// Brake: physics-netcode's volume runs it for its duration (and ramps it out). Not with the F7 nav (above).
		if (!bBrakeStarted && Elapsed >= T.BrakeStartSeconds && T.BrakeEndSeconds > T.BrakeStartSeconds)
		{
			bBrakeStarted = true;
			bBrakeRunning = TTMArrivalMotionBridge::StartDockingBrake(this, T.BrakeEndSeconds - T.BrakeStartSeconds, T.BrakeAccelG);
			UE_LOG(LogArrival, Log, TEXT("Docking T+%.1f s: brake toward the nose for %.1f s%s."), Elapsed, T.BrakeEndSeconds - T.BrakeStartSeconds,
				bBrakeRunning ? TEXT("") : TEXT(" (fallback: not applied)"));
		}
		if (bBrakeRunning && Elapsed >= T.BrakeEndSeconds)
		{
			// The volume ends it by itself at its duration; only the flag here
			bBrakeRunning = false;
		}

		if (!bClunkDone && Elapsed >= T.ClampSeconds)
		{
			bClunkDone = true;
			DoClunk();
		}
	}

	if (!bDockDone && Elapsed >= T.ExteriorSwitchSeconds)
	{
		DockShip(TEXT("clamps closed"));
	}

	if (Elapsed >= T.DockingSeconds)
	{
		StopDocking(true, TEXT("docking complete"));

		UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		if (Director && Director->IsMissionActive() && Director->GetCurrentPhase() == EMissionPhase::Arrival)
		{
			UE_LOG(LogArrival, Log, TEXT("Docking T+%.1f s: docked at %s, on to the next phase."), Elapsed, *GetDestinationName());
			Director->AdvancePhase();
		}
	}
}

void UArrivalSequenceComponent::StopDocking(bool bDock, const TCHAR* Why)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DockingTimerHandle);
	}

	if (bBrakeRunning)
	{
		TTMArrivalMotionBridge::StopDockingBrake(this);
		bBrakeRunning = false;
	}

	const bool bWasDocking = NetState.bDocking;
	NetState.bDocking = false;
	ReplicateNow();

	if (bDock)
	{
		DockShip(Why);
	}

	if (bWasDocking)
	{
		UE_LOG(LogArrival, Log, TEXT("Docking timeline stopped (%s)%s."), Why, (!bClunkDone && NetState.bWithMotion) ? TEXT(": clunk skipped") : TEXT(""));
	}
}

void UArrivalSequenceComponent::DoClunk()
{
	const FDockingTuning& T = ActiveTuning;

	// Sideways across the ship (a random side each docking), plus the little hop
	const FVector Aft = TTMShipMotionBridge::GetShipAftDirection(this);
	FVector Side = FVector::CrossProduct(FVector::UpVector, Aft).GetSafeNormal();
	if (Side.IsNearlyZero())
	{
		Side = FVector::RightVector;
	}
	if (FMath::RandBool())
	{
		Side = -Side;
	}

	const FVector DeltaV = Side * T.ClunkSidewaysCmS + FVector::UpVector * T.ClunkHopCmS;
	const int32 Kicked = TTMArrivalMotionBridge::KickAllLoose(this, DeltaV, T.ClunkRandomSpreadCmS);

	// The clunk's sound on every machine (here for the host, OnRep for clients)
	++NetState.ClunkCount;
	ShownClunkCount = NetState.ClunkCount;
	PlayClunkSound();
	ReplicateNow();

	// The real KickAllLoose plays its own camera jolt (tuned on the volume); the fallback needs one here
	if (!TTMArrivalMotionBridge::HasKickAllLoose() && T.ClunkCameraJolt > 0.0f)
	{
		TTMShipMotionBridge::PlayCameraJolt(this, T.ClunkCameraJolt);
	}

	UE_LOG(LogArrival, Log, TEXT("CLUNK: the clamps close (kick %s cm/s + up to %.0f random%s)."), *DeltaV.ToCompactString(), T.ClunkRandomSpreadCmS,
		Kicked >= 0 ? *FString::Printf(TEXT(", fallback kicked %d bodies"), Kicked) : TEXT(""));
}

bool UArrivalSequenceComponent::IsNavDocking() const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	return Nav && Nav->GetDockPhase() != EShipDockPhase::None;
}

void UArrivalSequenceComponent::HandleDockLatched()
{
	if (!HasServerAuthority() || !NetState.bDocking || NetState.LatchServerTime > 0.0 || GetCurrentPhase() != EMissionPhase::Arrival)
	{
		return;
	}
	if (!NetState.bBackInMode)
	{
		// The nav latched before the timeline noticed it was flying (a very fast debug docking)
		NetState.bBackInMode = true;
		if (bBrakeRunning)
		{
			TTMArrivalMotionBridge::StopDockingBrake(this);
			bBrakeRunning = false;
		}
	}
	NetState.LatchServerTime = GetNow();
	ReplicateNow();
	if (!bClunkDone)
	{
		bClunkDone = true;
		DoClunk();
	}
	UE_LOG(LogArrival, Log, TEXT("Docking: LATCHED at T+%.1f s; depot in %.1f s, %s in %.1f s."), GetDockingElapsedSeconds(),
		FMath::Max(0.0f, ActiveTuning.ExteriorSwitchSeconds - ActiveTuning.ClampSeconds), TEXT("the next phase"),
		FMath::Max(0.0f, ActiveTuning.DockingSeconds - ActiveTuning.ClampSeconds));
}

void UArrivalSequenceComponent::TickBackIn(float Elapsed)
{
	const FDockingTuning& T = ActiveTuning;
	if (UDockingControlComponent::IsBerthRefused(this))
	{
		StopDocking(false, TEXT("berth refused"));
		return;
	}
	if (NetState.LatchServerTime <= 0.0)
	{
		if (Elapsed >= TTMArrivalSeqHelpers::ArrivalBackInSafetySeconds)
		{
			UE_LOG(LogArrival, Warning, TEXT("Docking T+%.0f s: the nav never latched; forcing the latch (safety net)."), Elapsed);
			// The nav snaps to the latched pose and fires OnDockLatched (HandleDockLatched); if it can't, latch here anyway
			if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
			{
				Nav->ForceDockLatch();
			}
			if (NetState.LatchServerTime <= 0.0)
			{
				HandleDockLatched();
			}
		}
		return;
	}

	// The old timeline's gaps, counted from the latch: the clunk (now), the depot swap (+1 s), the unload (+4 s)
	const float SinceLatch = static_cast<float>(GetNow() - NetState.LatchServerTime);
	if (!bDockDone && SinceLatch >= FMath::Max(0.0f, T.ExteriorSwitchSeconds - T.ClampSeconds))
	{
		DockShip(TEXT("clamps closed"));
	}
	if (SinceLatch >= FMath::Max(0.0f, T.DockingSeconds - T.ClampSeconds))
	{
		StopDocking(true, TEXT("docking complete"));
		UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		if (Director && Director->IsMissionActive() && Director->GetCurrentPhase() == EMissionPhase::Arrival)
		{
			UE_LOG(LogArrival, Log, TEXT("Docking T+%.1f s (%.1f s after the latch): docked at %s, on to the next phase."), Elapsed, SinceLatch, *GetDestinationName());
			Director->AdvancePhase();
		}
	}
}

void UArrivalSequenceComponent::ServerAbortForRefusal()
{
	if (!HasServerAuthority())
	{
		return;
	}
	StopDocking(false, TEXT("berth refused"));
}

void UArrivalSequenceComponent::DockShip(const TCHAR* Why)
{
	if (UDockingControlComponent::IsBerthRefused(this))
	{
		UE_LOG(LogArrival, Log, TEXT("Arrival: not docking (%s): the berth was refused."), Why);
		return;
	}
	bDockDone = true;
	if (ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this))
	{
		LaunchSequence->DockAtDepot(Why);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: debug

bool UArrivalSequenceComponent::DebugDockNow(FString& OutMessage)
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	if (!HasServerAuthority() || !Director || !LaunchSequence)
	{
		OutMessage = TEXT("DockNow: no mission director or launch sequence.");
		return false;
	}
	if (!Director->IsMissionActive())
	{
		OutMessage = TEXT("DockNow: no mission running (MissionStart Cargo first).");
		return false;
	}

	const EMissionPhase Phase = Director->GetCurrentPhase();
	const bool bBeforeUnload = ULaunchSequenceComponent::IsFlightPhase(Phase) || Phase == EMissionPhase::Arrival;
	if (!LaunchSequence->HasLiftedOff() || !bBeforeUnload)
	{
		OutMessage = FString::Printf(TEXT("DockNow: only after lift-off and before the unload (now %s%s). Use MissionJump Arrival from the dock."),
			*TTMArrivalSeqHelpers::ArrivalPhaseName(Phase), LaunchSequence->HasLiftedOff() ? TEXT("") : TEXT(", not lifted off"));
		return false;
	}

	// The phase after Arrival in this run's list
	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	const int32 ArrivalIndex = Phases.IndexOfByPredicate([](const FMissionPhaseEntry& Entry) { return Entry.Phase == EMissionPhase::Arrival; });
	if (ArrivalIndex == INDEX_NONE || !Phases.IsValidIndex(ArrivalIndex + 1))
	{
		OutMessage = TEXT("DockNow: this run has no phase after Arrival.");
		return false;
	}
	const EMissionPhase Target = Phases[ArrivalIndex + 1].Phase;

	// Dock first (no motion), then jump: the jump stops a running timeline, and the arrival line shows Docked
	StopDocking(true, TEXT("DockNow"));
	if (!Director->JumpToPhase(Target))
	{
		OutMessage = FString::Printf(TEXT("DockNow: docked, but the jump to %s failed."), *TTMArrivalSeqHelpers::ArrivalPhaseName(Target));
		return false;
	}

	OutMessage = FString::Printf(TEXT("DockNow: docked at %s (no motion), now %s."), *GetDestinationName(), *TTMArrivalSeqHelpers::ArrivalPhaseName(Target));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: helpers

const UMissionTemplate* UArrivalSequenceComponent::FindTemplate(EMissionRunType RunType) const
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	return GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr;
}

EMissionRunType UArrivalSequenceComponent::GetCurrentRunType() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return Director ? Director->GetPhaseState().RunType : EMissionRunType::Cargo;
}

FDockingTuning UArrivalSequenceComponent::GetDockingTuning(EMissionRunType RunType) const
{
	const UMissionTemplate* Template = FindTemplate(RunType);
	return Template ? Template->DockingTuning : FDockingTuning();
}

FString UArrivalSequenceComponent::GetTemplateDestinationName(EMissionRunType RunType) const
{
	const UMissionTemplate* Template = FindTemplate(RunType);
	const FText Name = (Template && !Template->DestinationName.IsEmpty()) ? Template->DestinationName : UMissionTemplate::GetDefaultDestinationName();
	return Name.ToString();
}

void UArrivalSequenceComponent::TellAllPlayers(const FString& Message) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PlayerController = It->Get())
		{
			PlayerController->ClientMessage(Message);
		}
	}
	UE_LOG(LogArrival, Log, TEXT("PA: %s"), *Message);
}

void UArrivalSequenceComponent::ReplicateNow()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}
