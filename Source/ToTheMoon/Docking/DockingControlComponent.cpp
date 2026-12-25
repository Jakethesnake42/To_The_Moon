// Copyright Epic Games, Inc. All Rights Reserved.

#include "Docking/DockingControlComponent.h"
#include "Docking/DockingStation.h"
#include "Docking/DockStnLamp.h"
#include "EngineUtils.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoManifestComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Payout/PayoutComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "ToTheMoonGameMode.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "DockingControl"

namespace TTMDockControlLocal
{
	/** How long the PA lines stay up (s). */
	constexpr float DockPASeconds = 6.0f;

	/** The DOCK monitors stay on this long after the latch, so the crew sees the clamps close (s). */
	constexpr double DockMonitorAfterLatchSeconds = 4.0;

	FText DockSpeakerGibby() { return LOCTEXT("SpeakerGibby", "GIBBY (PA)"); }
	FText DockSpeakerDepot() { return LOCTEXT("SpeakerDepot", "DEPOT"); }

	/** Dented / Broken (Holed) count for the odds; Fixed, Patched and Intact do not. */
	int32 DockZoneLevel(const UShipDamageComponent* Damage, EShipDamageZone Zone)
	{
		if (!Damage)
		{
			return 0;
		}
		const EShipZoneState State = Damage->GetZoneState(Zone).State;
		return State == EShipZoneState::Holed ? 2 : (State == EShipZoneState::Dented ? 1 : 0);
	}

	/** The legs in which someone flies the back-in (the countdowns run). */
	bool DockIsFlyingPhase(EShipDockPhase Phase)
	{
		return Phase == EShipDockPhase::BackIn || Phase == EShipDockPhase::Bounce || Phase == EShipDockPhase::GoAround;
	}

	const TCHAR* DockOutcomeWord(EShipDockAutoOutcome Outcome)
	{
		switch (Outcome)
		{
		case EShipDockAutoOutcome::HardDock:	return TEXT("hard dock");
		case EShipDockAutoOutcome::Miss:		return TEXT("miss");
		default:								return TEXT("clean");
		}
	}

	const TCHAR* DockPhaseWord(EShipDockPhase Phase)
	{
		switch (Phase)
		{
		case EShipDockPhase::Approach:		return TEXT("approach");
		case EShipDockPhase::Turnaround:	return TEXT("turnaround");
		case EShipDockPhase::BackIn:		return TEXT("back-in");
		case EShipDockPhase::Bounce:		return TEXT("bounce");
		case EShipDockPhase::GoAround:		return TEXT("go-around");
		case EShipDockPhase::Latched:		return TEXT("latched");
		default:							return TEXT("none");
		}
	}

	const TCHAR* DockControllerWord(EShipDockController Controller)
	{
		switch (Controller)
		{
		case EShipDockController::Operator:	return TEXT("operator");
		case EShipDockController::Auto:		return TEXT("AUTO");
		case EShipDockController::Tug:		return TEXT("tug");
		case EShipDockController::Refused:	return TEXT("refused");
		default:							return TEXT("none (holding)");
		}
	}

	FString DockZoneName(EShipDamageZone Zone)
	{
		return StaticEnum<EShipDamageZone>()->GetNameStringByValue(static_cast<int64>(Zone));
	}
}

UDockingControlComponent::UDockingControlComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
	SetIsReplicatedByDefault(true);
}

UDockingControlComponent* UDockingControlComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UDockingControlComponent>() : nullptr;
}

void UDockingControlComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UDockingControlComponent, NetState);
	DOREPLIFETIME(UDockingControlComponent, Tuning);
}

void UDockingControlComponent::BeginPlay()
{
	Super::BeginPlay();

	// Late joiners: nothing replays for what already happened
	ShownWaveOffCount = NetState.WaveOffCount;
	ShownHardDockCount = NetState.HardDockCount;
	bShownRefused = NetState.bRefused;
	bShownSeeded = true;

	// The nav's docking events, on every machine (the PA lines are local; the rules run on the server)
	if (UShipNavComponent* Nav = GetOwner() ? GetOwner()->FindComponentByClass<UShipNavComponent>() : nullptr)
	{
		BoundNav = Nav;
		Nav->OnDockPhaseChanged.AddUniqueDynamic(this, &UDockingControlComponent::HandleDockPhaseChanged);
		Nav->OnDockContact.AddUniqueDynamic(this, &UDockingControlComponent::HandleDockContact);
		Nav->OnDockLatched.AddUniqueDynamic(this, &UDockingControlComponent::HandleDockLatched);
		Nav->OnDockWaveOff.AddUniqueDynamic(this, &UDockingControlComponent::HandleDockWaveOff);
		if (HasServerAuthority())
		{
			AutoReadyHandle = Nav->OnDockAutoReady.AddUObject(this, &UDockingControlComponent::HandleDockAutoReady);
		}
	}
	else
	{
		UE_LOG(LogDocking, Error, TEXT("Docking control: no nav state on %s; the docking station does nothing."), *GetNameSafe(GetOwner()));
	}

	if (!HasServerAuthority())
	{
		return;
	}
	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.AddUniqueDynamic(this, &UDockingControlComponent::HandleMissionStarted);
		Director->OnPhaseChanged.AddUniqueDynamic(this, &UDockingControlComponent::HandlePhaseChanged);
	}
	MissionSeed = FMath::Rand();
	DockRandom.Initialize(MissionSeed);
}

void UDockingControlComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UShipNavComponent* Nav = BoundNav.Get())
	{
		Nav->OnDockPhaseChanged.RemoveDynamic(this, &UDockingControlComponent::HandleDockPhaseChanged);
		Nav->OnDockContact.RemoveDynamic(this, &UDockingControlComponent::HandleDockContact);
		Nav->OnDockLatched.RemoveDynamic(this, &UDockingControlComponent::HandleDockLatched);
		Nav->OnDockWaveOff.RemoveDynamic(this, &UDockingControlComponent::HandleDockWaveOff);
		Nav->OnDockAutoReady.Remove(AutoReadyHandle);
	}
	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UDockingControlComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UDockingControlComponent::HandlePhaseChanged);
	}
	Super::EndPlay(EndPlayReason);
}

bool UDockingControlComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UDockingControlComponent::GetNow() const
{
	return UPreflightChecklistComponent::GetServerWorldSeconds(this);
}

bool UDockingControlComponent::IsInArrival() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return Director && Director->IsMissionActive() && Director->GetCurrentPhase() == EMissionPhase::Arrival;
}

UShipNavComponent* UDockingControlComponent::GetNav() const
{
	return BoundNav.IsValid() ? BoundNav.Get() : UShipNavComponent::Get(this);
}

ADockingStation* UDockingControlComponent::FindStation() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	if (!CachedStation.IsValid() && World->GetTimeSeconds() >= NextStationLookup)
	{
		NextStationLookup = World->GetTimeSeconds() + 2.0;
		CachedStation = ADockingStation::FindInWorld(this);
	}
	return CachedStation.Get();
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

EShipDockPhase UDockingControlComponent::GetDockPhase() const
{
	const UShipNavComponent* Nav = GetNav();
	return Nav ? Nav->GetDockPhase() : EShipDockPhase::None;
}

EDockControl UDockingControlComponent::GetControl() const
{
	if (NetState.bRefused)
	{
		return EDockControl::Refused;
	}
	const EShipDockPhase Phase = GetDockPhase();
	if (NetState.bLatched || Phase == EShipDockPhase::Latched)
	{
		return EDockControl::Latched;
	}
	const UShipNavComponent* Nav = GetNav();
	// The fuel tow (physics-netcode, 22 Dec 2026): a dry ship in the approach is the depot tug's from there on, through
	// the turnaround too (TUG HAS CONTROL, not STAND BY)
	if (Phase != EShipDockPhase::None && Nav && Nav->GetDockController() == EShipDockController::Tug)
	{
		return EDockControl::Tug;
	}
	if (!TTMDockControlLocal::DockIsFlyingPhase(Phase))
	{
		return EDockControl::StandBy;
	}
	switch (Nav ? Nav->GetDockController() : EShipDockController::None)
	{
	case EShipDockController::Operator:	return EDockControl::Manual;
	case EShipDockController::Auto:		return EDockControl::Auto;
	case EShipDockController::Tug:		return EDockControl::Tug;
	case EShipDockController::Refused:	return EDockControl::Refused;
	default:							return NetState.bOperatorHadControl ? EDockControl::Holding : EDockControl::WaitingForOperator;
	}
}

bool UDockingControlComponent::IsBackInPhase(EShipDockPhase Phase)
{
	return TTMDockControlLocal::DockIsFlyingPhase(Phase) || Phase == EShipDockPhase::Latched;
}

bool UDockingControlComponent::IsBackInShowing(const UObject* WorldContextObject)
{
	const UDockingControlComponent* Docking = Get(WorldContextObject);
	if (!Docking || Docking->NetState.bRefused)
	{
		// Refused: nothing to back into; the monitors power down
		return false;
	}
	if (Docking->NetState.bLatched)
	{
		return Docking->NetState.LatchedServerTime > 0.0 && Docking->GetNow() - Docking->NetState.LatchedServerTime < TTMDockControlLocal::DockMonitorAfterLatchSeconds;
	}
	// The nav's Latched may arrive a moment before bLatched: keep showing until the 4 s count above takes over
	return IsBackInPhase(Docking->GetDockPhase());
}

bool UDockingControlComponent::IsBerthRefused(const UObject* WorldContextObject)
{
	const UDockingControlComponent* Docking = Get(WorldContextObject);
	return Docking && Docking->NetState.bRefused;
}

float UDockingControlComponent::GetCountdownSecondsLeft() const
{
	if (NetState.CountdownEndServerTime <= 0.0)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(NetState.CountdownEndServerTime - GetNow()));
}

FString UDockingControlComponent::DescribePawn(const APawn* Pawn)
{
	const APlayerState* State = Pawn ? Pawn->GetPlayerState() : nullptr;
	const FString Name = State ? State->GetPlayerName() : FString();
	return !Name.IsEmpty() ? Name : (Pawn ? Pawn->GetName() : FString(TEXT("someone")));
}

FString UDockingControlComponent::BuildPilotPanelLine(const UObject* WorldContextObject)
{
	const UDockingControlComponent* Docking = Get(WorldContextObject);
	const UShipNavComponent* Nav = Docking ? Docking->GetNav() : nullptr;
	if (!Docking || !Nav)
	{
		return FString();
	}
	const FDockingNetState& S = Docking->NetState;
	switch (Docking->GetControl())
	{
	case EDockControl::Manual:				return FString::Printf(TEXT("Docking station has control (%s)"), *DescribePawn(Nav->GetDockOperator()));
	case EDockControl::WaitingForOperator:	return FString::Printf(TEXT("Back-in: nobody at the docking station (AUTO in %.0f s)"), Docking->GetCountdownSecondsLeft());
	case EDockControl::Holding:				return FString::Printf(TEXT("Back-in: holding, the docker stepped away (AUTO in %.0f s)"), Docking->GetCountdownSecondsLeft());
	case EDockControl::Auto:				return FString::Printf(TEXT("AUTO is backing her in (strikes %d of %d)"), S.Strikes, Docking->Tuning.AutoMaxStrikes);
	case EDockControl::Tug:					return TEXT("The tug is docking her");
	case EDockControl::Refused:				return TEXT("BERTH CLOSED: we're being sent home");
	case EDockControl::Latched:				return TEXT("Latched: the clamps are closing");
	default:
		break;
	}
	switch (Docking->GetDockPhase())
	{
	case EShipDockPhase::Approach:
	{
		const float Gate = Nav->GetDistanceToGateM();
		return Gate >= 0.0f ? FString::Printf(TEXT("Approach: gate in %.0f m, under %.0f m/s through it"), Gate, Nav->GetDockingTuning().GateMaxSpeedMs)
			: FString(TEXT("Approach: line up the gate"));
	}
	case EShipDockPhase::Turnaround:
		return TEXT("AUTO has the turnaround");
	default:
		return FString();
	}
}

bool UDockingControlComponent::BuildNextStepLines(const APlayerController* PC, TArray<FString>& OutLines)
{
	const UDockingControlComponent* Docking = Get(PC);
	const UShipNavComponent* Nav = Docking ? Docking->GetNav() : nullptr;
	if (!Docking || !Nav || !PC || (Docking->GetDockPhase() == EShipDockPhase::None && !Docking->NetState.bRefused))
	{
		return false;
	}
	const FDockingNetState& S = Docking->NetState;
	const APawn* Me = PC->GetPawn();
	const APawn* Operator = Nav->GetDockOperator();
	const bool bIAmOperator = Me && Operator == Me;
	const float Left = Docking->GetCountdownSecondsLeft();
	switch (Docking->GetControl())
	{
	case EDockControl::StandBy:
		if (bIAmOperator)
		{
			OutLines.Add(TEXT("You're at the docking station: the controls come alive after the turnaround"));
		}
		else if (Operator)
		{
			OutLines.Add(FString::Printf(TEXT("%s is at the docking station for the back-in"), *DescribePawn(Operator)));
		}
		else
		{
			OutLines.Add(TEXT("Docking soon: man the docking station (cabin, by the airlock)"));
		}
		if (Docking->GetDockPhase() == EShipDockPhase::Approach && Nav->GetPilotPawn() == Me)
		{
			OutLines.Add(FString::Printf(TEXT("Approach: line up the gate and come in under %.0f m/s"), Nav->GetDockingTuning().GateMaxSpeedMs));
		}
		return true;
	case EDockControl::WaitingForOperator:
		OutLines.Add(FString::Printf(TEXT("Man the docking station now (cabin, by the airlock): AUTO takes the back-in in %.0f s"), Left));
		return true;
	case EDockControl::Holding:
		OutLines.Add(FString::Printf(TEXT("The docker stepped away: take the docking station within %.0f s or AUTO backs her in"), Left));
		return true;
	case EDockControl::Manual:
		OutLines.Add(bIAmOperator
			? FString::Printf(TEXT("Back her in: under %.1f m/s and inside %.1f m at the collar. Watch the crosshair"),
				Nav->GetDockingTuning().CleanMaxClosingMs, Nav->GetDockingTuning().CleanMaxOffsetM)
			: FString::Printf(TEXT("%s is backing her in. Hold on to something for the clamps"), *DescribePawn(Operator)));
		return true;
	case EDockControl::Auto:
		if (S.bWaveOffLit)
		{
			OutLines.Add(FString::Printf(TEXT("Waved off! Strike %d of %d. Take the docking station to dock her yourself"), S.Strikes, Docking->Tuning.AutoMaxStrikes));
		}
		else if (S.bAutoAfterTimeout && bIAmOperator)
		{
			OutLines.Add(TEXT("AUTO took over (no dock in time): step away and back to take control again"));
		}
		else
		{
			OutLines.Add(TEXT("AUTO is backing her in. Take the docking station to dock her yourself"));
		}
		return true;
	case EDockControl::Tug:
		OutLines.Add(TEXT("The Gopher Recovery Tug is docking her. Hold on"));
		return true;
	case EDockControl::Refused:
		OutLines.Add(TEXT("Berth closed. The cargo goes back to sender"));
		return true;
	case EDockControl::Latched:
		OutLines.Add(TEXT("Docked! The clamps are closing"));
		return true;
	default:
		return false;
	}
}

FString UDockingControlComponent::BuildResultsLine() const
{
	const FDockingNetState& S = NetState;
	const FString Scuffed = S.Bumps > 0 ? FString(TEXT(" Docking collar scuffed.")) : FString();
	if (S.bRefused)
	{
		const FString After = S.Strikes > 0 ? FString::Printf(TEXT(" after %d wave-off%s"), S.Strikes, S.Strikes == 1 ? TEXT("") : TEXT("s")) : FString();
		return FString::Printf(TEXT("Berth refused%s: towed home by the Gopher Recovery Tug. Contract pay forfeited, fares refunded."), *After);
	}
	if (!S.bLatched)
	{
		return FString();
	}
	switch (S.DockedBy)
	{
	case EDockControl::Manual:
	{
		const bool bTextbook = S.ContactClosingMs <= 0.3f && S.ContactOffsetM <= 0.3f;
		return FString::Printf(TEXT("Docked by %s: %.1f m/s, %.1f m off. %s%s"), *S.DockedByName, S.ContactClosingMs, S.ContactOffsetM,
			bTextbook ? TEXT("Textbook.") : TEXT("Snug enough."), *Scuffed);
	}
	case EDockControl::Auto:
	{
		const FString GoArounds = GoAroundsThisDocking > 0
			? FString::Printf(TEXT(" after %d go-around%s"), GoAroundsThisDocking, GoAroundsThisDocking == 1 ? TEXT("") : TEXT("s")) : FString();
		return FString::Printf(TEXT("Docked by AUTO%s%s.%s"), S.HardDockCount > 0 ? TEXT(", firmly") : TEXT(""), *GoArounds, *Scuffed);
	}
	case EDockControl::Tug:
		return FString::Printf(TEXT("Docked by the Gopher Recovery Tug.%s"), *Scuffed);
	default:
		return FString();
	}
}

void UDockingControlComponent::ComputeAutoOdds(float& OutMiss, float& OutBump, bool& bOutDamaged) const
{
	using namespace TTMDockControlLocal;
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const FDockStationTuning& T = Tuning;
	float Miss = T.AutoMissChance;
	float Bump = T.AutoBumpChance;
	bOutDamaged = false;
	for (const EShipDamageZone Pod : { EShipDamageZone::ThrusterLeft, EShipDamageZone::ThrusterRight })
	{
		const int32 Level = DockZoneLevel(Damage, Pod);
		const float Add = Level == 2 ? T.PodBrokenAdd : (Level == 1 ? T.PodDentedAdd : 0.0f);
		Miss += Add;
		Bump += Add;
		bOutDamaged |= Level == 2;
	}
	// Engine bay Holed covers "the junction box not reseated" (shutting the box is what makes it Patched)
	if (DockZoneLevel(Damage, EShipDamageZone::EngineBay) == 2)
	{
		Bump += T.EngineBayHoledBumpAdd;
		bOutDamaged = true;
	}
	const int32 Antenna = DockZoneLevel(Damage, EShipDamageZone::Antenna);
	Miss += Antenna == 2 ? T.AntennaBrokenMissAdd : (Antenna == 1 ? T.AntennaDentedMissAdd : 0.0f);
	OutMiss = FMath::Clamp(Miss, 0.0f, T.AutoChanceCap);
	OutBump = FMath::Clamp(Bump, 0.0f, T.AutoChanceCap);
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission events

void UDockingControlComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	Tuning = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr)->DockStationTuning;
	MissionSeed = DebugFixedSeed >= 0 ? DebugFixedSeed : FMath::Rand();
	DockRandom.Initialize(MissionSeed);
	bForceNext = false;
	bReturnedToSenderBilled = false;
	ResetDocking();
	UE_LOG(LogDocking, Log, TEXT("Docking: new mission, seed %d (AUTO miss %.0f%%, bump %.0f%%, %d strikes)."), MissionSeed,
		Tuning.AutoMissChance * 100.0f, Tuning.AutoBumpChance * 100.0f, Tuning.AutoMaxStrikes);
}

void UDockingControlComponent::ResetDocking()
{
	NetState = FDockingNetState();
	CurrentPlan = FShipDockAutoPlan();
	AttemptsThisDocking = 0;
	GoAroundsThisDocking = 0;
	LastController = EShipDockController::None;
	bTrackingController = false;
	ReplicateNow();
	PlayStateEvents();
}

void UDockingControlComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// A new docking (or a jump back into Arrival after leaving it without a latch): strikes are per docking
	if (NewPhase == EMissionPhase::Arrival && !NetState.bLatched && !NetState.bRefused)
	{
		ResetDocking();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The nav's events

void UDockingControlComponent::HandleDockPhaseChanged(EShipDockPhase NewPhase, EShipDockPhase OldPhase)
{
	// Local: Gibby's turnaround PA on every machine
	if (NewPhase == EShipDockPhase::Turnaround && OldPhase == EShipDockPhase::Approach)
	{
		if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
		{
			PA->Announce(TTMDockControlLocal::DockSpeakerGibby(),
				LOCTEXT("PATurnaround", "Gibby's Patented Turnaround! Please keep your arms, legs and luggage inside the vehicle."), nullptr, TTMDockControlLocal::DockPASeconds);
		}
	}
	if (!HasServerAuthority())
	{
		return;
	}
	// The go-around is over: WAVE-OFF goes out
	if (OldPhase == EShipDockPhase::GoAround && NetState.bWaveOffLit)
	{
		NetState.bWaveOffLit = false;
		ReplicateNow();
	}
	UE_LOG(LogDocking, Log, TEXT("Docking: phase %s -> %s."), TTMDockControlLocal::DockPhaseWord(OldPhase), TTMDockControlLocal::DockPhaseWord(NewPhase));
}

void UDockingControlComponent::HandleDockContact(const FShipDockContact& Contact)
{
	if (!HasServerAuthority() || Contact.Result == EShipDockContactResult::Clean)
	{
		return;
	}
	// Physics applied the hit, the kick and the jolt; here only the counts (the collar flavour line, the PA)
	NetState.Bumps = static_cast<uint8>(FMath::Min(255, NetState.Bumps + 1));
	if (Contact.Result == EShipDockContactResult::HardDock)
	{
		++NetState.HardDockCount;
	}
	UE_LOG(LogDocking, Log, TEXT("Docking: %s at %.2f m/s, %.2f m off (%s %s)."), Contact.Result == EShipDockContactResult::HardDock ? TEXT("AUTO hard dock") : TEXT("bump"),
		Contact.ClosingSpeedMs, Contact.OffsetM.Size(), Contact.Severity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"),
		*TTMDockControlLocal::DockZoneName(Contact.Zone));
	ReplicateNow();
	PlayStateEvents();
}

void UDockingControlComponent::HandleDockLatched()
{
	const UShipNavComponent* Nav = GetNav();
	if (!HasServerAuthority() || !Nav || NetState.bLatched || NetState.bRefused)
	{
		return;
	}
	const FShipDockContact& Contact = Nav->GetLastDockContact();
	const EShipDockController Controller = Nav->GetDockController();
	NetState.bLatched = true;
	NetState.LatchedServerTime = GetNow();
	NetState.CountdownEndServerTime = 0.0;
	NetState.bWaveOffLit = false;
	NetState.DockedBy = Controller == EShipDockController::Tug ? EDockControl::Tug
		: (Contact.bByAuto || Controller == EShipDockController::Auto ? EDockControl::Auto : EDockControl::Manual);
	NetState.DockedByName = NetState.DockedBy == EDockControl::Manual ? DescribePawn(Nav->GetDockOperator())
		: (NetState.DockedBy == EDockControl::Tug ? FString(TEXT("the tug")) : FString(TEXT("AUTO")));
	NetState.ContactClosingMs = Contact.ClosingSpeedMs;
	NetState.ContactOffsetM = Contact.OffsetM.Size();
	ReplicateNow();
	UE_LOG(LogDocking, Log, TEXT("Docking: LATCHED by %s (%.2f m/s, %.2f m off, %d bump(s), %d go-around(s))."), *NetState.DockedByName,
		NetState.ContactClosingMs, NetState.ContactOffsetM, NetState.Bumps, GoAroundsThisDocking);

	// The go-around hook: GoAroundSeconds per AUTO go-around on top of the leg's lateness, the late fee checked again
	if (GoAroundsThisDocking > 0)
	{
		if (UPayoutComponent* Payout = UPayoutComponent::Get(this))
		{
			Payout->ServerCheckLateAfterGoArounds(GoAroundsThisDocking, Tuning.GoAroundSeconds);
		}
	}
}

void UDockingControlComponent::HandleDockWaveOff()
{
	// Only during Arrival: a late wave-off must never count a strike or jump to Payout mid unload
	if (!HasServerAuthority() || NetState.bRefused || NetState.bLatched || !IsInArrival())
	{
		return;
	}
	NetState.Strikes = static_cast<uint8>(FMath::Min(255, NetState.Strikes + 1));
	++GoAroundsThisDocking;
	NetState.bWaveOffLit = true;
	++NetState.WaveOffCount;
	UE_LOG(LogDocking, Log, TEXT("Docking: WAVE-OFF, strike %d of %d."), NetState.Strikes, Tuning.AutoMaxStrikes);
	ReplicateNow();
	PlayStateEvents();

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (NetState.Strikes >= Tuning.AutoMaxStrikes && !(Damage && Damage->IsTowed()))
	{
		BeginRefusal(TEXT("AUTO's last strike"));
	}
}

void UDockingControlComponent::HandleDockAutoReady()
{
	if (!HasServerAuthority() || NetState.bRefused || NetState.bLatched || !IsInArrival())
	{
		return;
	}
	StartAutoAttempt(TEXT("go-around done"));
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the rules

void UDockingControlComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (HasServerAuthority())
	{
		ServerTick();
	}
}

void UDockingControlComponent::ServerTick()
{
	UShipNavComponent* Nav = GetNav();
	if (!Nav)
	{
		return;
	}

	// The station's operator goes to the nav (any time: before the back-in it is stored; stepping away and back after
	// the 90 s fallback takes control back from AUTO)
	const ADockingStation* Station = FindStation();
	APawn* Operator = Station ? Station->GetSeatedPawn() : nullptr;
	if (Operator != PushedOperator.Get())
	{
		if (APawn* Old = PushedOperator.Get())
		{
			Nav->ClearDockOperator(Old);
		}
		PushedOperator = Operator;
		if (Operator)
		{
			Nav->SetDockOperator(Operator);
		}
		if (NetState.bAutoAfterTimeout)
		{
			NetState.bAutoAfterTimeout = false;
			ReplicateNow();
		}
	}
	else if (Operator && Nav->GetDockOperator() != Operator && Nav->GetDockPhase() != EShipDockPhase::None
		&& Nav->GetDockPhase() != EShipDockPhase::Latched && Nav->GetDockController() != EShipDockController::Tug
		&& Nav->GetDockController() != EShipDockController::Refused && GetNow() >= NextOperatorRetry)
	{
		NextOperatorRetry = GetNow() + 1.0;
		// The nav did not take them (it refuses outside Docking, or it lost them): try again while they stand there.
		// Never while it still has them: a second call with the same pawn takes control back from AUTO.
		Nav->SetDockOperator(Operator);
	}

	const double Now = GetNow();
	if (NetState.bRefused)
	{
		if (NetState.RefusalEndServerTime > 0.0 && Now >= NetState.RefusalEndServerTime)
		{
			FinishRefusal();
		}
		return;
	}
	if (NetState.bLatched)
	{
		return;
	}

	const EShipDockPhase Phase = Nav->GetDockPhase();
	const EShipDockController Controller = Nav->GetDockController();
	if (!TTMDockControlLocal::DockIsFlyingPhase(Phase))
	{
		bTrackingController = false;
		return;
	}

	// Controller changes (and the back-in's start): the hand-off chime and the countdowns
	if (!bTrackingController || Controller != LastController)
	{
		bTrackingController = true;
		const EShipDockController Old = LastController;
		LastController = Controller;
		switch (Controller)
		{
		case EShipDockController::Operator:
			NetState.bOperatorHadControl = true;
			NetState.bWaveOffLit = false;
			NetState.bAutoAfterTimeout = false;
			NetState.CountdownEndServerTime = Now + Tuning.ManualTimeoutSeconds;
			++NetState.HandOffCount;
			UE_LOG(LogDocking, Log, TEXT("Docking: hand-off to %s (from %s); %.0f s to dock."), *DescribePawn(Nav->GetDockOperator()),
				TTMDockControlLocal::DockControllerWord(Old), Tuning.ManualTimeoutSeconds);
			break;
		case EShipDockController::None:
			NetState.CountdownEndServerTime = Now + Tuning.HandOffSeconds;
			UE_LOG(LogDocking, Log, TEXT("Docking: nobody has control (%s); AUTO in %.0f s."),
				NetState.bOperatorHadControl ? TEXT("the docker stepped away") : TEXT("nobody at the station"), Tuning.HandOffSeconds);
			break;
		default:
			NetState.CountdownEndServerTime = 0.0;
			break;
		}
		ReplicateNow();
		PlayStateEvents();
	}

	// The countdowns run out: AUTO
	if (NetState.CountdownEndServerTime > 0.0 && Now >= NetState.CountdownEndServerTime)
	{
		if (Controller == EShipDockController::None)
		{
			NetState.CountdownEndServerTime = 0.0;
			StartAutoAttempt(NetState.bOperatorHadControl ? TEXT("the docker stepped away for too long") : TEXT("nobody manned the station"));
		}
		else if (Controller == EShipDockController::Operator)
		{
			NetState.CountdownEndServerTime = 0.0;
			NetState.bAutoAfterTimeout = true;
			StartAutoAttempt(TEXT("no dock in the time allowed"));
		}
	}
}

bool UDockingControlComponent::StartAutoAttempt(const TCHAR* Why)
{
	UShipNavComponent* Nav = GetNav();
	if (!Nav)
	{
		return false;
	}
	float Miss = 0.0f;
	float Bump = 0.0f;
	CurrentPlan = RollAttempt(Miss, Bump);
	++AttemptsThisDocking;
	NetState.bWaveOffLit = false;
	const bool bStarted = Nav->StartAutoDocking(CurrentPlan, GetOwner());
	UE_LOG(LogDocking, Log, TEXT("Docking: AUTO attempt %d (%s): rolled %s%s (miss %.0f%%, bump %.0f%%, strikes %d)%s."), AttemptsThisDocking, Why,
		TTMDockControlLocal::DockOutcomeWord(CurrentPlan.Outcome),
		CurrentPlan.Outcome == EShipDockAutoOutcome::HardDock ? *FString::Printf(TEXT(", %s on %s"),
			CurrentPlan.Severity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"), *TTMDockControlLocal::DockZoneName(CurrentPlan.Zone)) : TEXT(""),
		Miss * 100.0f, Bump * 100.0f, NetState.Strikes, bStarted ? TEXT("") : TEXT(" [the nav refused it]"));
	ReplicateNow();
	return bStarted;
}

FShipDockAutoPlan UDockingControlComponent::RollAttempt(float& OutMiss, float& OutBump)
{
	using namespace TTMDockControlLocal;
	FShipDockAutoPlan Plan;
	bool bDamaged = false;
	ComputeAutoOdds(OutMiss, OutBump, bDamaged);

	// Always the same four draws per attempt, so a forced outcome doesn't shift the rest of the seed's rolls
	const float OutcomeDraw = DockRandom.FRand();
	const float HeavyDraw = DockRandom.FRand();
	const float ZoneDraw = DockRandom.FRand();
	const float SideDraw = DockRandom.FRand();

	if (bForceNext)
	{
		Plan.Outcome = ForcedNextOutcome;
		bForceNext = false;
	}
	else
	{
		Plan.Outcome = OutcomeDraw < OutMiss ? EShipDockAutoOutcome::Miss
			: (OutcomeDraw < OutMiss + OutBump ? EShipDockAutoOutcome::HardDock : EShipDockAutoOutcome::Clean);
	}

	// The hard dock's hit: Heavy 1 in 2 (3 in 4 damaged); the engine bay 60 %, else a pod (a Broken pod takes every pod hit)
	Plan.Severity = HeavyDraw < (bDamaged ? Tuning.AutoHeavyShareDamaged : Tuning.AutoHeavyShare) ? EShipHitSeverity::Heavy : EShipHitSeverity::Light;
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const bool bLeftBroken = DockZoneLevel(Damage, EShipDamageZone::ThrusterLeft) == 2;
	const bool bRightBroken = DockZoneLevel(Damage, EShipDamageZone::ThrusterRight) == 2;
	if (ZoneDraw < Tuning.HardDockEngineBayShare)
	{
		Plan.Zone = EShipDamageZone::EngineBay;
	}
	else if (bLeftBroken != bRightBroken)
	{
		Plan.Zone = bLeftBroken ? EShipDamageZone::ThrusterLeft : EShipDamageZone::ThrusterRight;
	}
	else
	{
		Plan.Zone = SideDraw < 0.5f ? EShipDamageZone::ThrusterLeft : EShipDamageZone::ThrusterRight;
	}
	return Plan;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the berth refusal (F7D.5b)

void UDockingControlComponent::BeginRefusal(const TCHAR* Why)
{
	if (!IsInArrival() || NetState.bRefused || NetState.bLatched)
	{
		UE_LOG(LogDocking, Log, TEXT("Docking: no refusal (%s): not in Arrival, or already latched or refused."), Why);
		return;
	}
	NetState.bRefused = true;
	NetState.CountdownEndServerTime = 0.0;
	NetState.RefusalEndServerTime = GetNow() + Tuning.RefusalSeconds;
	if (UShipNavComponent* Nav = GetNav())
	{
		Nav->RefuseBerth(GetOwner());
	}
	// The bill freezes at the refusal (there are no clamps)
	if (UShipDamageComponent* Damage = UShipDamageComponent::Get(this))
	{
		Damage->FreezeBillIfOpen(TEXT("berth refused"));
	}
	// Arrival must not dock her
	if (UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this))
	{
		Arrival->ServerAbortForRefusal();
	}
	UE_LOG(LogDocking, Log, TEXT("Docking: BERTH CLOSED (%s); Payout in %.0f s."), Why, Tuning.RefusalSeconds);
	ReplicateNow();
	PlayStateEvents();
}

int32 UDockingControlComponent::ServerBillReturnedToSender(const FText& Why)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || bReturnedToSenderBilled)
	{
		return 0;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsMissionActive())
	{
		return 0;
	}
	bReturnedToSenderBilled = true;
	return ReturnedToSenderLines(Why, true);
}

int32 UDockingControlComponent::EstimateReturnedToSender() const
{
	return bReturnedToSenderBilled ? 0 : ReturnedToSenderLines(FText::GetEmpty(), false);
}

int32 UDockingControlComponent::ReturnedToSenderLines(const FText& Why, bool bRecord) const
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsMissionActive())
	{
		return 0;
	}
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr);
	int32 Billed = 0;
	const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(this);
	if (Cargo)
	{
		for (const FCargoManifestEntry& Entry : Cargo->GetManifest().Entries)
		{
			if (!UCargoManifestComponent::IsLuggageEntry(Entry) || Entry.bForfeited || Entry.bLost || Entry.bRemoved || Entry.bDelivered)
			{
				continue;
			}
			const int32 Fee = Entry.CrateType ? Entry.CrateType->ForfeitFee : 0;
			if (Fee > 0 && !bRecord)
			{
				Billed += Fee;
			}
			else if (Fee > 0)
			{
				Director->RecordFee(EMissionPhase::Arrival,
					FText::Format(LOCTEXT("RefusedBag", "Returned to sender: {0} ({1})"), FText::FromString(UCargoManifestComponent::GetEntryLabel(Entry)), Why),
					Fee, EMissionFeeCategory::Passengers);
				Billed += Fee;
			}
		}
	}
	if (const UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this))
	{
		const int32 Fee = Template->PassengerTuning.LeftAtGateFee;
		// Stage 17 V4: once the ship latched the passengers were delivered (a crew loss while docked bills only the bags)
		const EMissionPhase PhaseNow = Director->GetCurrentPhase();
		const bool bDelivered = NetState.bLatched || PhaseNow == EMissionPhase::CargoUnload || PhaseNow == EMissionPhase::ShoreLeave
			|| PhaseNow == EMissionPhase::Refuel;
		for (const FPassengerManifestEntry& Entry : Passengers->GetManifest().Entries)
		{
			// Aboard at lift-off, or aboard on the pad now (a crew loss before lift-off)
			if (!(Entry.bAboardAtLiftoff || Entry.bAboard) || Entry.bLeftBehind || Fee <= 0 || bDelivered)
			{
				continue;
			}
			if (!bRecord)
			{
				Billed += Fee;
				continue;
			}
			Director->RecordFee(EMissionPhase::Arrival,
				FText::Format(LOCTEXT("RefusedPassenger", "Returned to sender: {0} {1} ({2})"), FText::FromName(Entry.PassengerId), FText::FromString(Entry.DisplayName), Why),
				Fee, EMissionFeeCategory::Passengers);
			Billed += Fee;
		}
	}
	return Billed;
}

void UDockingControlComponent::FinishRefusal()
{
	NetState.RefusalEndServerTime = 0.0;
	ReplicateNow();
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsMissionActive())
	{
		return;
	}
	// Stage 17 V3 (review): something else left Arrival during the 6 s (the all-dead end jumps to Payout and bills
	// returned-to-sender itself): no second bill, no second jump
	if (!IsInArrival())
	{
		UE_LOG(LogDocking, Log, TEXT("Docking: the refusal ended after the run left Arrival (%s): nothing more to bill."),
			*UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString());
		return;
	}

	// Everything aboard is returned to sender with its existing fine (economy-designer, rule D5b). Crates: the skipped
	// unload freezes the receipt with every crate Undelivered (UCargoDeliveryComponent). Bags and passengers: here.
	// TOWED during the 6 s wins (F7D.5b): the tug brings everyone in, so nothing is returned to sender here (the tow
	// line is on the repair bill; Payout shows TOWED, not BERTH REFUSED)
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const bool bTowedNow = Damage && Damage->IsTowed();
	if (bTowedNow)
	{
		UE_LOG(LogDocking, Log, TEXT("Docking: the ship went TOWED during the refusal: no returned-to-sender fees."));
	}
	const int32 Billed = bTowedNow ? 0 : ServerBillReturnedToSender(LOCTEXT("RefusedWhy", "berth refused"));
	UE_LOG(LogDocking, Log, TEXT("Docking: berth refused, straight to Payout (bags and passengers returned to sender: %d)."), Billed);

	// Cargo Unload, shore leave and the refuel are skipped
	if (!Director->JumpToPhase(EMissionPhase::Payout))
	{
		UE_LOG(LogDocking, Warning, TEXT("Docking: the jump to Payout after the refusal failed (phase %s)."),
			*UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString());
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Local

void UDockingControlComponent::OnRep_NetState()
{
	PlayStateEvents();
}

void UDockingControlComponent::PlayStateEvents()
{
	if (!bShownSeeded)
	{
		return;
	}
	using namespace TTMDockControlLocal;
	UShipPASubsystem* PA = UShipPASubsystem::Get(this);

	if (NetState.WaveOffCount != ShownWaveOffCount)
	{
		const bool bNew = NetState.WaveOffCount != 0;
		ShownWaveOffCount = NetState.WaveOffCount;
		if (bNew && PA && !NetState.bRefused)
		{
			PA->Announce(DockSpeakerDepot(), LOCTEXT("PAWaveOff", "Gopher shuttle, wave off, go around."), nullptr, DockPASeconds);
		}
	}
	if (NetState.HardDockCount != ShownHardDockCount)
	{
		const bool bNew = NetState.HardDockCount != 0;
		ShownHardDockCount = NetState.HardDockCount;
		if (bNew && PA)
		{
			PA->Announce(DockSpeakerGibby(), LOCTEXT("PAFirmly", "Docked! Firmly."), nullptr, DockPASeconds);
		}
	}
	if (NetState.bRefused != bShownRefused)
	{
		bShownRefused = NetState.bRefused;
		if (NetState.bRefused && PA)
		{
			// The line fits the run: cargo, passengers, or both
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
			const EMissionRunType RunType = Director ? Director->GetPhaseState().RunType : EMissionRunType::Cargo;
			const FText Line = RunType == EMissionRunType::Passenger
				? LOCTEXT("PARefusedPax", "Gibby's Orbital Depot to Gopher shuttle: your berth is closed. Your passengers will be returned to sender. Have a nice day.")
				: (RunType == EMissionRunType::Mixed
					? LOCTEXT("PARefusedMixed", "Gibby's Orbital Depot to Gopher shuttle: your berth is closed. Your cargo and passengers will be returned to sender. Have a nice day.")
					: LOCTEXT("PARefused", "Gibby's Orbital Depot to Gopher shuttle: your berth is closed. Your cargo will be returned to sender. Have a nice day."));
			PA->Announce(DockSpeakerDepot(), Line, nullptr, DockPASeconds);
		}
	}
}

void UDockingControlComponent::ReplicateNow()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Debug

void UDockingControlComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	using namespace TTMDockControlLocal;
	const FDockingNetState& S = NetState;
	const UShipNavComponent* Nav = GetNav();
	const float Left = GetCountdownSecondsLeft();
	OutLines.Add(FString::Printf(TEXT("Docking: %s | phase %s | nav controller %s | operator %s | strikes %d/%d | bumps %d | wave-off lamp %s | countdown %s"),
		TTMDocking::ControlWord(GetControl()), DockPhaseWord(GetDockPhase()), Nav ? DockControllerWord(Nav->GetDockController()) : TEXT("(no nav)"),
		Nav && Nav->GetDockOperator() ? *DescribePawn(Nav->GetDockOperator()) : TEXT("nobody"), S.Strikes, Tuning.AutoMaxStrikes, S.Bumps,
		S.bWaveOffLit ? TEXT("on") : TEXT("off"), Left >= 0.0f ? *FString::Printf(TEXT("%.1f s"), Left) : TEXT("none")));
	if (Nav && IsBackInPhase(GetDockPhase()))
	{
		const FVector2D Off = Nav->GetDockOffsetM();
		const FVector2D Stick = Nav->GetDockStick();
		OutLines.Add(FString::Printf(TEXT("  Back-in: range %.1f m | closing %.2f m/s | off %.2f m right, %.2f m up | stick (%.2f, %.2f) | lever %.2f m/s%s"),
			Nav->GetDockRangeM(), Nav->GetDockClosingSpeedMs(), Off.X, Off.Y, Stick.X, Stick.Y, Nav->GetDockLeverMs(), Nav->IsDockRcsCoughing() ? TEXT(" | RCS coughing") : TEXT("")));
	}
	float Miss = 0.0f;
	float Bump = 0.0f;
	bool bDamaged = false;
	ComputeAutoOdds(Miss, Bump, bDamaged);
	OutLines.Add(FString::Printf(TEXT("  AUTO odds now: miss %.0f%% | bump %.0f%% | clean %.0f%% | Heavy share %.0f%%%s"), Miss * 100.0f, Bump * 100.0f,
		FMath::Max(0.0f, 100.0f - (Miss + Bump) * 100.0f), (bDamaged ? Tuning.AutoHeavyShareDamaged : Tuning.AutoHeavyShare) * 100.0f,
		bDamaged ? TEXT(" (damaged)") : TEXT("")));
	if (HasServerAuthority())
	{
		OutLines.Add(FString::Printf(TEXT("  Server: seed %d%s | attempts %d | go-arounds %d | last roll %s | forced next %s | latched %s | refused %s"),
			MissionSeed, DebugFixedSeed >= 0 ? TEXT(" (fixed)") : TEXT(""), AttemptsThisDocking, GoAroundsThisDocking, DockOutcomeWord(CurrentPlan.Outcome),
			bForceNext ? DockOutcomeWord(ForcedNextOutcome) : TEXT("no"), S.bLatched ? TEXT("yes") : TEXT("no"), S.bRefused ? TEXT("yes") : TEXT("no")));
	}
	const FString Results = BuildResultsLine();
	if (!Results.IsEmpty())
	{
		OutLines.Add(FString::Printf(TEXT("  Results line: %s"), *Results));
	}
	if (const ADockingStation* Station = FindStation())
	{
		OutLines.Add(FString::Printf(TEXT("  %s"), *Station->DescribeLocal()));
	}
	else
	{
		OutLines.Add(TEXT("  No docking station in this level."));
	}
	bool bLamp = false;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ADockStnLamp> It(World); It; ++It)
		{
			OutLines.Add(FString::Printf(TEXT("  %s"), *It->DescribeLamp()));
			bLamp = true;
		}
	}
	if (!bLamp)
	{
		OutLines.Add(TEXT("  No cockpit DOCKING STN lamp in this level."));
	}
}

void UDockingControlComponent::RunDebugCommand(const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
#if !UE_BUILD_SHIPPING
	UShipNavComponent* Nav = GetNav();
	if (!HasServerAuthority() || !Nav)
	{
		OutLines.Add(TEXT("no docking on this server (no nav state)."));
		return;
	}
	TArray<FString> Words;
	Args.ParseIntoArrayWS(Words);
	auto HasWord = [&Words](const TCHAR* Word)
	{
		return Words.ContainsByPredicate([Word](const FString& W) { return W.Equals(Word, ESearchCase::IgnoreCase); });
	};

	if (Command.Equals(TEXT("Status"), ESearchCase::IgnoreCase))
	{
		GetDebugLines(OutLines);
	}
	else if (Command.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
	{
		if (Words.Num() >= 2 && Words[0].Equals(TEXT("seed"), ESearchCase::IgnoreCase))
		{
			DebugFixedSeed = FCString::Atoi(*Words[1]);
			MissionSeed = DebugFixedSeed >= 0 ? DebugFixedSeed : FMath::Rand();
			DockRandom.Initialize(MissionSeed);
			OutLines.Add(FString::Printf(TEXT("seed %d now and at every MissionStart%s."), MissionSeed, DebugFixedSeed >= 0 ? TEXT("") : TEXT(" (random again)")));
			return;
		}
		if (Words.Num() >= 1)
		{
			bForceNext = true;
			if (HasWord(TEXT("clean"))) { ForcedNextOutcome = EShipDockAutoOutcome::Clean; }
			else if (HasWord(TEXT("bump"))) { ForcedNextOutcome = EShipDockAutoOutcome::HardDock; }
			else if (HasWord(TEXT("miss"))) { ForcedNextOutcome = EShipDockAutoOutcome::Miss; }
			else
			{
				bForceNext = false;
				OutLines.Add(TEXT("usage: DockAuto [clean|bump|miss|seed N]"));
				return;
			}
		}
		if (NetState.bLatched || NetState.bRefused)
		{
			OutLines.Add(TEXT("already latched or refused this mission."));
			return;
		}
		const EShipDockPhase Phase = Nav->GetDockPhase();
		if (Phase == EShipDockPhase::None)
		{
			OutLines.Add(FString::Printf(TEXT("not docking; the next AUTO attempt will be %s."), bForceNext ? TTMDockControlLocal::DockOutcomeWord(ForcedNextOutcome) : TEXT("rolled")));
			return;
		}
		if (Phase == EShipDockPhase::GoAround)
		{
			OutLines.Add(FString::Printf(TEXT("AUTO is in a go-around; its next attempt will be %s."), bForceNext ? TTMDockControlLocal::DockOutcomeWord(ForcedNextOutcome) : TEXT("rolled")));
			return;
		}
		const bool bStarted = StartAutoAttempt(TEXT("DockAuto"));
		OutLines.Add(FString::Printf(TEXT("AUTO attempt %d: %s%s."), AttemptsThisDocking, TTMDockControlLocal::DockOutcomeWord(CurrentPlan.Outcome),
			bStarted ? TEXT("") : TEXT(" (the nav refused it: tug, refused, latched, or its sim is not built yet)")));
	}
	else if (Command.Equals(TEXT("Refuse"), ESearchCase::IgnoreCase))
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
		if (!Director || !Director->IsMissionActive() || Director->GetCurrentPhase() != EMissionPhase::Arrival)
		{
			OutLines.Add(TEXT("only during Arrival (MissionJump Arrival after a flight)."));
		}
		else if (NetState.bLatched || NetState.bRefused)
		{
			OutLines.Add(TEXT("already latched or refused this mission."));
		}
		else if (Damage && Damage->IsTowed())
		{
			OutLines.Add(TEXT("the ship is TOWED: the tug always docks it."));
		}
		else
		{
			// The strikes stay as they are: the results line counts only the real wave-offs
			BeginRefusal(TEXT("DockRefuse"));
			OutLines.Add(FString::Printf(TEXT("BERTH CLOSED; Payout in %.0f s."), Tuning.RefusalSeconds));
		}
	}
	else if (Command.Equals(TEXT("Bump"), ESearchCase::IgnoreCase))
	{
		const EShipHitSeverity Severity = HasWord(TEXT("heavy")) ? EShipHitSeverity::Heavy : EShipHitSeverity::Light;
		// The operator frame: + = the port pod (the docker's right facing aft)
		const int32 Side = HasWord(TEXT("left")) || HasWord(TEXT("port")) ? 1 : (HasWord(TEXT("right")) || HasWord(TEXT("starboard")) ? -1 : 0);
		const bool bDone = Nav->DebugForceBump(Severity, Side);
		OutLines.Add(FString::Printf(TEXT("%s bump on %s: %s."), Severity == EShipHitSeverity::Heavy ? TEXT("Heavy") : TEXT("Light"),
			Side > 0 ? TEXT("the port pod") : (Side < 0 ? TEXT("the starboard pod") : TEXT("the engine bay")), bDone ? TEXT("done") : TEXT("refused by the nav (not in the back-in?)")));
	}
	else if (Command.Equals(TEXT("Offset"), ESearchCase::IgnoreCase))
	{
		if (Words.Num() < 2)
		{
			OutLines.Add(TEXT("usage: DockOffset <right m> <up m> (operator frame: + right = the ship's port side)"));
			return;
		}
		const float Right = FCString::Atof(*Words[0]);
		const float Up = FCString::Atof(*Words[1]);
		OutLines.Add(FString::Printf(TEXT("offset %.2f m right, %.2f m up: %s."), Right, Up, Nav->DebugSetDockOffset(Right, Up) ? TEXT("done") : TEXT("refused by the nav")));
	}
	else if (Command.Equals(TEXT("Gate"), ESearchCase::IgnoreCase))
	{
		OutLines.Add(Nav->DebugJumpToGate() ? TEXT("150 m short of the gate at 12 m/s.") : TEXT("refused by the nav (not in the Arrival approach?)."));
	}
	else
	{
		OutLines.Add(FString::Printf(TEXT("unknown docking command %s."), *Command));
	}
#endif
}

#undef LOCTEXT_NAMESPACE
