// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/CartBay.h"
#include "Preflight/FuelPortSocket.h"
#include "Preflight/HoldDoor.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/ShipExteriorVolume.h"
#include "Preflight/ShipMotionBridge.h"
#include "Passengers/InFlightEventComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Preflight/GibbyGroundComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Cargo/HoldVolume.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "ToTheMoonGameMode.h"
#include "Engine/World.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "LaunchSequence"

const FName ULaunchSequenceComponent::ExteriorDockTag(TEXT("ShipExterior_Dock"));
const FName ULaunchSequenceComponent::ExteriorSpaceTag(TEXT("ShipExterior_Space"));
const FName ULaunchSequenceComponent::ExteriorDepotTag(TEXT("ShipExterior_Depot"));
const FName ULaunchSequenceComponent::CrewQuartersTag(TEXT("CrewQuarters"));
const FName ULaunchSequenceComponent::ExteriorGroundTag(TEXT("ShipExterior_Ground"));

/** E4: above this height (m) a loss on the ground exterior is "in the climb", even if the LiftOff event was missed. */
static constexpr float TTMLaunchSeqLostInClimbAltitudeM = 5.0f;

/** E5 2P round: set (scoped, synchronous) while a jump out of Launch on the ground resolves the door, so an open door is
 *  billed with the takeoff-roll label although the exterior has already turned Space. */
static bool GTTMLaunchSeqDoorOnRollLabel = false;

namespace TTMLaunchSeqHelpers
{
	constexpr EPreflightItem LaunchSeqAllItems[] = {
		EPreflightItem::Door, EPreflightItem::Straps, EPreflightItem::CartClamp, EPreflightItem::Gyro, EPreflightItem::FuelHose
	};

	/** Spacing between players shuttled to the crew quarters point at the same moment (cm). */
	constexpr float LaunchSeqShuttleSpacingCm = 90.0f;

	FString LaunchSeqPhaseName(EMissionPhase Phase)
	{
		return UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString();
	}

	FString LaunchSeqItemName(EPreflightItem Item)
	{
		return UPreflightChecklistComponent::GetItemLabel(Item).ToString();
	}

	/** "C-02 Standard" for a manifest crate, else the cargo item id (CART), else the actor name. */
	FString LaunchSeqCargoLabel(const AActor* Actor, const UCargoItemComponent* Item)
	{
		const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(Actor);
		if (const FCargoManifestEntry* Entry = Manifest ? Manifest->FindEntryForCrate(Actor) : nullptr)
		{
			return UCargoManifestComponent::GetEntryLabel(*Entry);
		}
		return (Item && !Item->ManifestId.IsNone()) ? Item->ManifestId.ToString() : GetNameSafe(Actor);
	}

	/**
	 *  The crate's teleport counter (ACargoCrate::ResetCount, bumped by every server reset), read by reflection so
	 *  this works whatever its access level and for any class that has one. -1 = no such property.
	 */
	int32 LaunchSeqReadResetCount(const AActor* Actor)
	{
		if (!Actor)
		{
			return -1;
		}

		static const FName LaunchSeqResetCountName(TEXT("ResetCount"));
		if (const FByteProperty* Property = FindFProperty<FByteProperty>(Actor->GetClass(), LaunchSeqResetCountName))
		{
			return static_cast<int32>(Property->GetPropertyValue_InContainer(Actor));
		}
		if (const FIntProperty* IntProperty = FindFProperty<FIntProperty>(Actor->GetClass(), LaunchSeqResetCountName))
		{
			return IntProperty->GetPropertyValue_InContainer(Actor);
		}
		return -1;
	}

	template <typename TActorClass>
	TActorClass* LaunchSeqFindFirst(const UObject* WorldContextObject)
	{
		UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		if (World)
		{
			for (TActorIterator<TActorClass> It(World); It; ++It)
			{
				return *It;
			}
		}
		return nullptr;
	}
}

namespace TTMFieldExposureLocal
{
	/** EndPlay: drop this component's ease guard (defined with the field exposure code below). */
	void FieldExposureForget(const ULaunchSequenceComponent* Sequence);
}

ULaunchSequenceComponent::ULaunchSequenceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

ULaunchSequenceComponent* ULaunchSequenceComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<ULaunchSequenceComponent>() : nullptr;
}

void ULaunchSequenceComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ULaunchSequenceComponent, NetState);
}

void ULaunchSequenceComponent::BeginPlay()
{
	Super::BeginPlay();

	// Every machine: the level starts at the home dock (starfield and depot hidden); a late joiner gets whatever the state says
	ApplyExteriorSwitch(NetState.Exterior, true);

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
	if (!Director)
	{
		UE_LOG(LogPreflight, Error, TEXT("Launch sequence: no mission director on %s; there will be no launch."), *GetNameSafe(GetOwner()));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &ULaunchSequenceComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &ULaunchSequenceComponent::HandlePhaseChanged);

	// Earth launch E4: the takeoff roll and the rotate (server events)
	if (UShipNavComponent* Nav = GetOwner()->FindComponentByClass<UShipNavComponent>())
	{
		Nav->OnTaxiEvent.AddDynamic(this, &ULaunchSequenceComponent::HandleTaxiEvent);
		bTaxiEventBound = true;
	}

	UE_LOG(LogPreflight, Log, TEXT("Launch sequence ready (exterior volume: %s, crew quarters: %s)."),
		AShipExteriorVolume::FindFirst(this) ? TEXT("found") : TEXT("none, nothing can be lost overboard and no pawn wall"),
		FindCrewQuarters(this) ? TEXT("found") : TEXT("none, tag a target point CrewQuarters"));
}

void ULaunchSequenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LaunchTimerHandle);
		World->GetTimerManager().ClearTimer(FlightTickHandle);
		World->GetTimerManager().ClearTimer(LiftoffTimerHandle);
	}
	TTMFieldExposureLocal::FieldExposureForget(this);

	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &ULaunchSequenceComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &ULaunchSequenceComponent::HandlePhaseChanged);
	}
	if (bTaxiEventBound)
	{
		if (UShipNavComponent* Nav = GetOwner() ? GetOwner()->FindComponentByClass<UShipNavComponent>() : nullptr)
		{
			Nav->OnTaxiEvent.RemoveDynamic(this, &ULaunchSequenceComponent::HandleTaxiEvent);
		}
		bTaxiEventBound = false;
	}

	Super::EndPlay(EndPlayReason);
}

bool ULaunchSequenceComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double ULaunchSequenceComponent::GetNow() const
{
	return UPreflightChecklistComponent::GetServerWorldSeconds(this);
}

EMissionPhase ULaunchSequenceComponent::GetCurrentPhase() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return Director ? Director->GetCurrentPhase() : EMissionPhase::None;
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: queries

bool ULaunchSequenceComponent::IsFlightPhase(EMissionPhase Phase)
{
	return Phase == EMissionPhase::Launch || Phase == EMissionPhase::TicketCheck
		|| Phase == EMissionPhase::Cruise || Phase == EMissionPhase::InFlightEvents;
}

bool ULaunchSequenceComponent::IsAwayPhase(EMissionPhase Phase)
{
	return IsFlightPhase(Phase) || Phase == EMissionPhase::Arrival || Phase == EMissionPhase::CargoUnload
		|| Phase == EMissionPhase::ShoreLeave || Phase == EMissionPhase::Refuel || Phase == EMissionPhase::Payout;
}

FString ULaunchSequenceComponent::GetExteriorName(EShipExterior InExterior)
{
	switch (InExterior)
	{
	case EShipExterior::HomeDock:	return TEXT("HomeDock");
	case EShipExterior::Space:		return TEXT("Space");
	case EShipExterior::Depot:		return TEXT("Depot");
	case EShipExterior::Ground:		return TEXT("Ground");
	default:						return TEXT("Unknown");
	}
}

FString ULaunchSequenceComponent::GetLaunchStepName(ELaunchStep Step)
{
	switch (Step)
	{
	case ELaunchStep::None:			return TEXT("None");
	case ELaunchStep::Taxi:			return TEXT("Taxi");
	case ELaunchStep::HoldShort:	return TEXT("HoldShort");
	case ELaunchStep::LineUp:		return TEXT("LineUp");
	case ELaunchStep::TakeoffRoll:	return TEXT("TakeoffRoll");
	case ELaunchStep::Climb:		return TEXT("Climb");
	case ELaunchStep::Punch:		return TEXT("Punch");
	case ELaunchStep::Ascent:		return TEXT("Ascent");
	default:						return TEXT("Unknown");
	}
}

bool ULaunchSequenceComponent::IsShipInFlight(const UObject* WorldContextObject)
{
	// Stage 4: "lifted off this mission" (the home dock is gone until MissionStart, also while docked at the depot)
	const ULaunchSequenceComponent* LaunchSequence = Get(WorldContextObject);
	return LaunchSequence && LaunchSequence->NetState.bLiftedOff;
}

AActor* ULaunchSequenceComponent::FindCrewQuarters(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(CrewQuartersTag))
		{
			return *It;
		}
	}
	return nullptr;
}

float ULaunchSequenceComponent::GetLaunchElapsedSeconds() const
{
	if (!NetState.bLaunchRunning)
	{
		return 0.0f;
	}
	return static_cast<float>(FMath::Max(0.0, GetNow() - NetState.LaunchStartServerTime));
}

FString ULaunchSequenceComponent::BuildLaunchLine(const UObject* WorldContextObject)
{
	const ULaunchSequenceComponent* LaunchSequence = Get(WorldContextObject);
	if (!LaunchSequence || !LaunchSequence->NetState.bLaunchRunning)
	{
		return FString();
	}

	const int32 Elapsed = FMath::Min(FMath::FloorToInt(LaunchSequence->GetLaunchElapsedSeconds()), FMath::CeilToInt(LaunchSequence->NetState.LaunchSeconds));
	return FString::Printf(TEXT("Launch T+%d s of %d s"), Elapsed, FMath::RoundToInt(LaunchSequence->NetState.LaunchSeconds));
}

void ULaunchSequenceComponent::GetDebugStatusLines(TArray<FString>& OutLines) const
{
	FString Launch = TEXT("not running");
	if (NetState.bLaunchRunning)
	{
		Launch = FString::Printf(TEXT("running, T+%.1f s of %.1f s%s"), GetLaunchElapsedSeconds(), NetState.LaunchSeconds, NetState.bRoughRide ? TEXT(", rough ride (gyro off)") : TEXT(""));
	}
	else if (NetState.bLiftedOff && !NetState.bTookOff)
	{
		Launch = TEXT("waits for the takeoff (on the ground)");
	}
	else if (NetState.bLiftedOff)
	{
		Launch = NetState.LaunchSeconds > 0.0f
			? FString::Printf(TEXT("done (%.0f s%s)"), NetState.LaunchSeconds, NetState.bRoughRide ? TEXT(", rough ride") : TEXT(""))
			: FString(TEXT("skipped (debug jump past Launch)"));
	}

	const TCHAR* ExteriorText = TEXT("home dock");
	if (NetState.Exterior == EShipExterior::Space)
	{
		ExteriorText = TEXT("SPACE (dock hidden, pawn wall on, lost overboard checked)");
	}
	else if (NetState.Exterior == EShipExterior::Depot)
	{
		ExteriorText = TEXT("DEPOT (docked, no pawn wall)");
	}
	else if (NetState.Exterior == EShipExterior::Ground)
	{
		ExteriorText = TEXT("GROUND (off-block: field without collision, pawn wall on, lost on the runway checked)");
	}

	OutLines.Add(FString::Printf(TEXT("Launch sequence: off-block %s | took off %s | step %s | exterior %s | launch %s"),
		NetState.bLiftedOff ? TEXT("yes") : TEXT("no"), NetState.bTookOff ? TEXT("yes") : TEXT("no"),
		*GetLaunchStepName(NetState.LaunchStep), ExteriorText, *Launch));

	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("  (pending events are only known on the server; run LaunchStatus on the host for them)"));
		return;
	}

	const double Now = GetNow();
	TArray<FString> Pending;
	if (CartKickAtTime >= 0.0)
	{
		Pending.Add(FString::Printf(TEXT("cart kick in %.1f s"), CartKickAtTime - Now));
	}
	if (NextCartSwayTime >= 0.0)
	{
		Pending.Add(FString::Printf(TEXT("cart sway in %.1f s"), NextCartSwayTime - Now));
	}
	if (DoorPopAtTime >= 0.0)
	{
		Pending.Add(FString::Printf(TEXT("door pop in %.1f s"), DoorPopAtTime - Now));
	}
	else if (bDoorPopPending)
	{
		Pending.Add(TEXT("door pop waits for Cruise"));
	}
	OutLines.Add(FString::Printf(TEXT("  Server: %s | draft %s | %d cargo item(s) watched for overboard%s%s%s"),
		Pending.Num() > 0 ? *FString::Join(Pending, TEXT(", ")) : TEXT("nothing pending"),
		bDraftOn ? TEXT("on") : TEXT("off"), CargoTracks.Num(), bLanded ? TEXT(" | out of flight (consequences settled)") : TEXT(""),
		bDockedAtDepot ? TEXT(" | docked at the depot") : TEXT(""),
		(NetState.bLiftedOff && !bFlewThisMission) ? TEXT(" | lifted off by a debug jump past the flight") : TEXT("")));
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission hooks

void ULaunchSequenceComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ResetForNewMission();
}

void ULaunchSequenceComponent::ResetForNewMission()
{
	if (!HasServerAuthority())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LaunchTimerHandle);
		World->GetTimerManager().ClearTimer(FlightTickHandle);
		World->GetTimerManager().ClearTimer(LiftoffTimerHandle);
	}

	const bool bWasAway = NetState.bLiftedOff;
	NetState = FLaunchSequenceNetState();

	LooseCratesAtLiftoff.Reset();
	CargoTracks.Reset();
	CartKickAtTime = -1.0;
	NextCartSwayTime = -1.0;
	DoorPopAtTime = -1.0;
	CruisingEnteredTime = -1.0;
	LastOverboardCheckTime = -1.0;
	CartSwaySign = -1.0f;
	bDoorPopPending = false;
	bInCruise = false;
	bLanded = false;
	bLiftoffQueued = false;
	bFlewThisMission = false;
	bDockedAtDepot = false;
	bSkipGroundRequested = false;
	bStrapsMeasurePending = false;
	bRollResolved = false;
	bWheelsUp = false;

	// The checklist's reset already stops ship motion; the draft flag and the door's "against the wind" go here
	if (bDraftOn)
	{
		TTMShipMotionBridge::StopDraft(this);
		bDraftOn = false;
	}
	if (AHoldDoor* Door = FindDoor())
	{
		Door->SetAgainstDraft(false);
	}

	ApplyExteriorSwitch(EShipExterior::HomeDock, true);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	UE_LOG(LogPreflight, Log, TEXT("Launch sequence reset (%s)."), bWasAway ? TEXT("the ship is back at the home dock") : TEXT("at the home dock"));
}

void ULaunchSequenceComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	const FString PhaseName = TTMLaunchSeqHelpers::LaunchSeqPhaseName(NewPhase);

	// E6: a debug jump back to before the Launch (MissionJump Boarding after Cruise): back at the gate as at MissionStart.
	// The exterior goes back to HomeDock (replicated: every machine's field, sky and exposure follow it), the nav parks
	// itself on the pad (its own phase handler), Gibby Ground forgets the taxi. No fees for the abandoned flight.
	const bool bBeforeLaunch = NewPhase == EMissionPhase::None || NewPhase == EMissionPhase::Boarding || NewPhase == EMissionPhase::PreflightChecks;
	if (bBeforeLaunch && (NetState.bLiftedOff || ComputeExterior() != EShipExterior::HomeDock))
	{
		UE_LOG(LogPreflight, Log, TEXT("Jumped back to %s after the gate: the launch sequence resets as at MissionStart."), *PhaseName);
		TTMShipMotionBridge::StopShake(this);
		ResetForNewMission();
		if (UGibbyGroundComponent* Ground = GetOwner() ? GetOwner()->FindComponentByClass<UGibbyGroundComponent>() : nullptr)
		{
			Ground->ServerResetRun();
		}
		return;
	}

	// Leaving Launch by any route (timer, MissionNext, MissionJump, Complete): stop the shake, count shifted crates (also
	// when the Launch ends before the takeoff: the start points were taken at off-block)
	if ((NetState.bLaunchRunning || bStrapsMeasurePending) && NewPhase != EMissionPhase::Launch)
	{
		FinishLaunch(FString::Printf(TEXT("left Launch for %s"), *PhaseName));
	}

	// The unlatched door goes at Cruise + delay, or at once if the crew leaves Cruise first
	if (bInCruise && NewPhase != EMissionPhase::Cruise)
	{
		bInCruise = false;
		if (bDoorPopPending)
		{
			FireDoorConsequence(TEXT("the crew left Cruise before it went"));
		}
	}

	if (IsFlightPhase(NewPhase))
	{
		if (!NetState.bLiftedOff)
		{
			// Lift-off does the rest (exterior, flight check, cruising) itself, now or next tick
			RequestLiftoff();
			return;
		}

		if (NewPhase == EMissionPhase::Launch)
		{
			UE_LOG(LogPreflight, Log, TEXT("Back in Launch: the ship already left the gate this mission (no second launch until MissionStart)."));
		}
		else if (!NetState.bTookOff)
		{
			// Out of Launch while still on the ground (MissionNext, MissionJump, the Launch timer): off the ground now.
			// Takeoff does the cruising, the flight check, the exterior and the draft itself.
			// [Claude, 20 Dec 2026]: the roll consequences bill as with LaunchNow (once each), not "no Launch"
			Takeoff(TEXT("left Launch before the nav took off"), true);
			return;
		}

		EnterCruisingIfNeeded(NewPhase);
		StartFlightTick();
		UpdateDraft();
	}
	else if (IsAwayPhase(NewPhase) && !NetState.bLiftedOff)
	{
		// A debug jump into Arrival or later without a launch: lift-off bookkeeping (no flight), the ship arrives docked
		RequestLiftoff();
		return;
	}
	else if (NetState.bLiftedOff)
	{
		if (!NetState.bTookOff && IsAwayPhase(NewPhase))
		{
			// A debug jump from the taxi straight into Arrival or later: off the ground quietly (Land settles the rest)
			NetState.bTookOff = true;
			NetState.LaunchStep = ELaunchStep::Ascent;
			UE_LOG(LogPreflight, Log, TEXT("Jumped into %s from the ground: taken off with no flight events."), *PhaseName);
		}
		Land(NewPhase);
	}

	UpdateExteriorAndReplicate();
}

void ULaunchSequenceComponent::DockAtDepot(const FString& Why)
{
	if (!HasServerAuthority() || bDockedAtDepot)
	{
		return;
	}

	bDockedAtDepot = true;
	if (bDraftOn)
	{
		StopDraftNow(TEXT("docked"));
	}

	UE_LOG(LogPreflight, Log, TEXT("Docked at the depot (%s)%s."), *Why,
		NetState.bLiftedOff ? TEXT(": depot outside the door, pawn wall off, lost overboard stops") : TEXT(" before lift-off: the ship arrives docked"));
	UpdateExteriorAndReplicate();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: lift-off and the Launch

void ULaunchSequenceComponent::RequestLiftoff()
{
	if (bLiftoffQueued)
	{
		return;
	}

	// A debug jump straight out of Boarding: let the manifest close (forfeits) before the ground crew sweeps
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	UWorld* World = GetWorld();
	if (Manifest && Manifest->GetManifest().bOpen && World)
	{
		bLiftoffQueued = true;
		LiftoffTimerHandle = World->GetTimerManager().SetTimerForNextTick(this, &ULaunchSequenceComponent::DoDeferredLiftoff);
		UE_LOG(LogPreflight, Log, TEXT("Lift-off next tick (the manifest closes first)."));
		return;
	}

	Liftoff();
}

void ULaunchSequenceComponent::DoDeferredLiftoff()
{
	bLiftoffQueued = false;
	if (!NetState.bLiftedOff && IsAwayPhase(GetCurrentPhase()))
	{
		Liftoff();
	}
}

void ULaunchSequenceComponent::Liftoff()
{
	const EMissionPhase Phase = GetCurrentPhase();
	const bool bWithLaunch = Phase == EMissionPhase::Launch;
	const FString PhaseName = TTMLaunchSeqHelpers::LaunchSeqPhaseName(Phase);

	NetState.bLiftedOff = true;
	bLanded = false;

	// A debug jump straight into Arrival or later: the bookkeeping only (Docs/ArrivalUnload_Plan.md, Decision 2)
	if (!IsFlightPhase(Phase))
	{
		LiftoffWithoutFlight(Phase);
		return;
	}
	bFlewThisMission = true;

	UE_LOG(LogPreflight, Log, TEXT("Off-block into %s%s: the gate closes."), *PhaseName, bWithLaunch ? TEXT("") : TEXT(" (Launch skipped by a debug jump: no taxi, no shake)"));

	// 1. The truth that counts (no-op if leaving Pre-flight Checks already took it)
	if (UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this))
	{
		Checklist->TakeSnapshot(FString::Printf(TEXT("off-block into %s"), *PhaseName));
	}

	// 2. The fuel hose rips off the truck (before the sweep, so the torn-off nozzle goes with the rest)
	GatherCargoActors();
	ResolveHoseAtLiftoff();

	// 3. Ground crew: loose cargo outside the ship is taken away, players outside ride the baggage tug aboard
	GroundCrewSweep();
	ShuttlePlayersAboard();

	// 4. Straps: where each loose crate starts the Launch (measured when the Launch ends: the taxi turns count too)
	bStrapsMeasurePending = false;
	if (IsArmed(EPreflightItem::Straps))
	{
		if (bWithLaunch)
		{
			RecordLooseCrates();
			bStrapsMeasurePending = true;
		}
		else
		{
			SettleQuietly(EPreflightItem::Straps, TEXT("no Launch (debug jump)"));
		}
	}

	// 5. The rear door shuts by itself (unlatched stays unlatched); the dock-only actors go with the exterior switch
	CloseRearDoorAtOffBlock();

	// 6. Exterior Ground (the field stays, no collision, pawn wall on after the tug), the flight check polls the nav
	NetState.LaunchStep = ELaunchStep::Taxi;
	StartFlightTick();
	UpdateExteriorAndReplicate();

	// 7. Off the ground: now for a debug jump past Launch or LaunchNow, else when the nav leaves the ground modes
	const bool bSkipGround = bSkipGroundRequested;
	bSkipGroundRequested = false;
	if (!bWithLaunch)
	{
		Takeoff(TEXT("debug jump past Launch"));
	}
	else if (bSkipGround)
	{
		// The nav skips its taxi too (Taxi -> Ascent now, or straight to Ascent if it has not seen the Launch yet)
		if (UShipNavComponent* SkipNav = UShipNavComponent::Get(this))
		{
			SkipNav->ServerSkipGround(TEXT("LaunchNow skips the taxi"));
		}
		Takeoff(TEXT("LaunchNow skips the taxi"));
	}
	else
	{
		CheckForTakeoff();
	}
}

void ULaunchSequenceComponent::Takeoff(const TCHAR* Why, bool bLeftLaunch)
{
	if (!NetState.bLiftedOff || NetState.bTookOff)
	{
		return;
	}

	const EMissionPhase Phase = GetCurrentPhase();
	const bool bWithLaunch = Phase == EMissionPhase::Launch;

	NetState.bTookOff = true;
	NetState.LaunchStep = ELaunchStep::Ascent;
	UE_LOG(LogPreflight, Log, TEXT("Takeoff in %s (%s)%s."), *TTMLaunchSeqHelpers::LaunchSeqPhaseName(Phase), Why,
		bWithLaunch ? TEXT("") : TEXT(": no Launch shake"));

	// 1-3. Gyro, door, cart: done at the start of the takeoff roll (E4) if there was one, else now
	ResolveRollConsequences(Why, bLeftLaunch);

	// 4. The booster's shake and the Launch timer (from the takeoff, never from off-block: the phase must not end
	// mid-taxi); double with the gyro off
	if (bWithLaunch)
	{
		StartLaunch(NetState.bRoughRide);
	}

	EnterCruisingIfNeeded(Phase);
	StartFlightTick();

	// 5. Field gone, stars out (the pawn wall has been on since off-block), then the draft if the door is open
	UpdateExteriorAndReplicate();
	UpdateDraft();
}

void ULaunchSequenceComponent::ResolveRollConsequences(const TCHAR* Why, bool bLeftLaunch)
{
	if (bRollResolved || !NetState.bLiftedOff)
	{
		return;
	}
	bRollResolved = true;

	// bLeftLaunch: off-block was in Launch, but the phase moved on (MissionNext) before the roll: still billed
	const bool bWithLaunch = bLeftLaunch || GetCurrentPhase() == EMissionPhase::Launch;
	const FPreflightConsequenceFees Fees = GetFees();
	const FLaunchSequenceTuning Tuning = GetTuning();
	UE_LOG(LogPreflight, Log, TEXT("Roll consequences (%s)."), Why);

	// 1. Gyro: rough ride for the roll, the climb (the nav's roughness) and the booster
	bool bRoughRide = false;
	if (IsArmed(EPreflightItem::Gyro))
	{
		if (ReadTruth(EPreflightItem::Gyro))
		{
			SettleQuietly(EPreflightItem::Gyro, TEXT("switched on before the takeoff roll"));
		}
		else if (bWithLaunch)
		{
			bRoughRide = true;
			FireConsequence(EPreflightItem::Gyro, LOCTEXT("FeeRoughRide", "Rough ride: hull stress inspection"), Fees.RoughRideFee);
		}
		else
		{
			SettleQuietly(EPreflightItem::Gyro, TEXT("no Launch (debug jump)"));
		}
	}
	NetState.bRoughRide = bRoughRide;
	if (bRoughRide)
	{
		if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			Nav->SetLaunchRoughness(2.0f);
		}
	}

	// 2. Door: open now = fires now (on the roll: things slide out onto the runway); shut but unlatched = pops in Cruise.
	// A jump out of Launch on the ground is still "on the takeoff roll" (the exterior is already Space by now)
	{
		TGuardValue<bool> DoorLabelGuard(GTTMLaunchSeqDoorOnRollLabel, bLeftLaunch);
		ResolveDoorAtLiftoff();
	}

	// 3. Cart: the runaway kick 2 s into the roll (or the Launch)
	if (IsArmed(EPreflightItem::CartClamp) && bWithLaunch)
	{
		CartKickAtTime = GetNow() + Tuning.CartKickDelaySeconds;
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void ULaunchSequenceComponent::HandleTaxiEvent(ETaxiEvent Event, int32 Index)
{
	if (!HasServerAuthority() || !NetState.bLiftedOff)
	{
		return;
	}

	switch (Event)
	{
	case ETaxiEvent::RollStarted:
		ResolveRollConsequences(TEXT("the takeoff roll started"));
		break;
	case ETaxiEvent::LiftOff:
		bWheelsUp = true;
		break;
	case ETaxiEvent::Rotated:
		if (Index == 0)
		{
			// Late rotate: AUTO yanked the nose up. No fee: the lesson is the jolt (the nav's kick throws the unbelted)
			UE_LOG(LogPreflight, Log, TEXT("Late rotate: rough rotation mood for everyone aboard."));
			if (UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this))
			{
				Passengers->ServerApplyRoughRotation();
			}
		}
		break;
	default:
		break;
	}
}

void ULaunchSequenceComponent::CheckForTakeoff()
{
	if (!NetState.bLiftedOff || NetState.bTookOff || bDockedAtDepot || !IsFlightPhase(GetCurrentPhase()))
	{
		return;
	}

	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		Takeoff(TEXT("no nav state: straight off the ground"));
		return;
	}

	// Only the modes after the ground count, so the ground modes (Taxi, later TakeoffRoll and Climb) need no code here.
	// A level without a ground layer goes straight to Ascent (physics-netcode), so the takeoff follows at once.
	switch (Nav->GetServerSimState().Mode)
	{
	case EShipNavMode::Ascent:
	case EShipNavMode::Flight:
	case EShipNavMode::Docking:
	case EShipNavMode::Docked:
		Takeoff(TEXT("the nav left the ground"));
		break;
	default:
		break;
	}
}

void ULaunchSequenceComponent::CloseRearDoorAtOffBlock()
{
	AHoldDoor* Door = FindDoor();
	if (!Door || Door->IsClosingOrClosed() || Door->IsAirlockVented())
	{
		return;
	}

	// The takeoff follows in the same call (LaunchNow, a debug jump past Launch): shut at once, so the takeoff never finds
	// it still sliding (no "open in flight" fee, no draft through a closing door). Else the normal travel time.
	const bool bInstant = bSkipGroundRequested || GetCurrentPhase() != EMissionPhase::Launch;
	FText Refusal;
	if (Door->StartClosing(bInstant ? 0.0f : -1.0f, Refusal))
	{
		UE_LOG(LogPreflight, Log, TEXT("Off-block: the rear cargo door shuts by itself%s (not latched)."), bInstant ? TEXT(" at once") : TEXT(""));
	}
	else
	{
		UE_LOG(LogPreflight, Log, TEXT("Off-block: the rear cargo door could not shut by itself (%s)."), *Refusal.ToString());
	}
}

void ULaunchSequenceComponent::SetLaunchStep(ELaunchStep NewStep, const TCHAR* Why)
{
	if (!HasServerAuthority() || NetState.LaunchStep == NewStep || NetState.bTookOff || NewStep == ELaunchStep::Ascent
		|| (!NetState.bLiftedOff && NewStep != ELaunchStep::None))
	{
		return;
	}

	UE_LOG(LogPreflight, Log, TEXT("Launch step %s -> %s (%s)."), *GetLaunchStepName(NetState.LaunchStep), *GetLaunchStepName(NewStep), Why);
	NetState.LaunchStep = NewStep;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void ULaunchSequenceComponent::LiftoffWithoutFlight(EMissionPhase Phase)
{
	const FString PhaseName = TTMLaunchSeqHelpers::LaunchSeqPhaseName(Phase);
	UE_LOG(LogPreflight, Log, TEXT("Lift-off by a debug jump straight into %s: bookkeeping only (no flight, no shake); the ship arrives docked."), *PhaseName);

	// The truth that counts (no-op if leaving Pre-flight Checks already took it)
	if (UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this))
	{
		Checklist->TakeSnapshot(FString::Printf(TEXT("lift-off into %s (debug jump past the flight)"), *PhaseName));
	}

	// Ground crew: forfeited crates and loose cargo outside the ship are taken away (players are not shuttled: they
	// stand on the depot berth, which is where the home dock was)
	GatherCargoActors();
	GroundCrewSweep();

	// No flight happened: no hose rip, no open door, no rough ride, no shifted load, no runaway cart. Land settles every
	// armed item by what is true now.
	bDockedAtDepot = true;
	NetState.bTookOff = true;
	NetState.LaunchStep = ELaunchStep::Ascent;
	Land(Phase);
	UpdateExteriorAndReplicate();
}

EShipExterior ULaunchSequenceComponent::ComputeExterior() const
{
	if (!NetState.bLiftedOff)
	{
		return EShipExterior::HomeDock;
	}
	if (bDockedAtDepot)
	{
		return EShipExterior::Depot;
	}
	return NetState.bTookOff ? EShipExterior::Space : EShipExterior::Ground;
}

void ULaunchSequenceComponent::StartLaunch(bool bRoughRide)
{
	const FLaunchSequenceTuning Tuning = GetTuning();
	const float TunedSeconds = TTMShipMotionBridge::GetLaunchShakeSeconds(this, Tuning.FallbackLaunchSeconds);
	const float Seconds = FMath::Max(0.5f, TunedSeconds + (bRoughRide ? Tuning.GyroOffExtraSeconds : 0.0f));
	const float Intensity = bRoughRide ? Tuning.GyroOffIntensity : 1.0f;

	// Earth launch E5: after a climb the booster lights BoosterDelaySeconds after the swap (in the white-out); the Launch
	// phase runs that much longer so it never cuts the shake short. No climb (LaunchNow, jumps): at once, as before.
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	float BoosterDelay = (Nav && Nav->GetLegInfo().bAscentFromClimb) ? FMath::Max(0.0f, Nav->GetTakeoffTuning().BoosterDelaySeconds) : 0.0f;
	if (BoosterDelay > 0.0f && Nav->GetLegInfo().AscentStartServerTime > 0.0)
	{
		// Count from the nav's Ascent (the sky's Booster key), not from this 4 Hz poll seeing it (up to 0.25 s later)
		BoosterDelay = FMath::Max(0.0f, BoosterDelay - static_cast<float>(GetNow() - Nav->GetLegInfo().AscentStartServerTime));
	}
	UWorld* World = GetWorld();

	NetState.bLaunchRunning = true;
	NetState.bRoughRide = bRoughRide;
	NetState.LaunchStartServerTime = GetNow();
	NetState.LaunchSeconds = Seconds + BoosterDelay;

	if (BoosterDelay > 0.0f && World)
	{
		const double LaunchStartedAt = NetState.LaunchStartServerTime;
		FTimerHandle BoosterHandle;
		World->GetTimerManager().SetTimer(BoosterHandle, FTimerDelegate::CreateWeakLambda(this, [this, Intensity, Seconds, LaunchStartedAt]()
		{
			// Only this Launch's booster (not after a finish or a mission reset)
			if (NetState.bLaunchRunning && NetState.LaunchStartServerTime == LaunchStartedAt)
			{
				UE_LOG(LogPreflight, Log, TEXT("Launch: the booster lights (%.1f s shake at intensity %.1f)."), Seconds, Intensity);
				TTMShipMotionBridge::StartLaunchShake(this, Intensity, Seconds);
			}
		}), BoosterDelay, false);
	}
	else
	{
		TTMShipMotionBridge::StartLaunchShake(this, Intensity, Seconds);
	}

	if (World)
	{
		World->GetTimerManager().SetTimer(LaunchTimerHandle, this, &ULaunchSequenceComponent::OnLaunchTimerElapsed, Seconds + BoosterDelay, false);
	}

	UE_LOG(LogPreflight, Log, TEXT("Launch: %.1f s shake at intensity %.1f%s%s."), Seconds, Intensity, bRoughRide ? TEXT(" (gyro off: rough ride)") : TEXT(""),
		BoosterDelay > 0.0f ? *FString::Printf(TEXT(", the booster %.2f s after the climb"), BoosterDelay) : TEXT(""));
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void ULaunchSequenceComponent::OnLaunchTimerElapsed()
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (Director && Director->GetCurrentPhase() == EMissionPhase::Launch)
	{
		UE_LOG(LogPreflight, Log, TEXT("Launch timer done: on to the next phase."));
		Director->AdvancePhase();	// leaving Launch runs FinishLaunch through HandlePhaseChanged
	}

	if (NetState.bLaunchRunning)
	{
		FinishLaunch(TEXT("launch timer (the phase did not change)"));
	}
}

void ULaunchSequenceComponent::FinishLaunch(const FString& Why)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LaunchTimerHandle);
	}

	const float Elapsed = GetLaunchElapsedSeconds();
	NetState.bLaunchRunning = false;
	TTMShipMotionBridge::StopShake(this);

	// A Launch cut short before T+2 s: the cart's turn comes with the cruise sways instead
	CartKickAtTime = -1.0;

	// CARGO STRAPS: which loose crates shifted
	if (IsArmed(EPreflightItem::Straps))
	{
		const FPreflightConsequenceFees Fees = GetFees();
		const FLaunchSequenceTuning Tuning = GetTuning();

		int32 ShiftedCount = 0;
		int32 GoneCount = 0;
		int32 TotalFees = 0;
		for (const FLooseCrateRecord& Record : LooseCratesAtLiftoff)
		{
			const AActor* Crate = Record.Crate.Get();
			const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
			if (!Item || Item->IsRemovedByGroundCrew())
			{
				// Gone out of the door: the lost-overboard fee already covers it
				++GoneCount;
				continue;
			}

			const double Moved = FVector::Dist(Item->GetCargoCentre(), Record.StartCentre);
			if (Moved > Tuning.LoadShiftedDistanceCm)
			{
				++ShiftedCount;
				TotalFees += FMath::Max(0, Fees.LoadShiftedFeePerCrate);
				ChargeFee(FText::Format(LOCTEXT("FeeLoadShifted", "Load shifted in launch: {0}"), FText::FromString(Record.Label)),
					Fees.LoadShiftedFeePerCrate, EMissionFeeCategory::Consequences, EMissionPhase::Launch);
				UE_LOG(LogPreflight, Log, TEXT("  %s shifted %.0f cm in the launch."), *Record.Label, Moved);
			}
		}

		if (ShiftedCount + GoneCount > 0)
		{
			if (UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this))
			{
				Checklist->SetConsequenceState(EPreflightItem::Straps, EPreflightConsequenceState::Fired, TotalFees);
			}
			UE_LOG(LogPreflight, Log, TEXT("CARGO STRAPS: %d loose crate(s) shifted, %d went overboard."), ShiftedCount, GoneCount);
		}
		else
		{
			SettleQuietly(EPreflightItem::Straps, TEXT("no loose crate moved far"));
		}
	}
	LooseCratesAtLiftoff.Reset();
	bStrapsMeasurePending = false;

	UE_LOG(LogPreflight, Log, TEXT("Launch over after %.1f s (%s)."), Elapsed, *Why);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void ULaunchSequenceComponent::EnterCruisingIfNeeded(EMissionPhase Phase)
{
	if (Phase != EMissionPhase::Cruise && Phase != EMissionPhase::InFlightEvents)
	{
		return;
	}

	if (Phase == EMissionPhase::Cruise)
	{
		bInCruise = true;
	}

	// The first time only: a debug re-entry does not restart the clocks
	if (CruisingEnteredTime >= 0.0)
	{
		return;
	}

	const FLaunchSequenceTuning Tuning = GetTuning();
	const double Now = GetNow();
	CruisingEnteredTime = Now;

	if (bDoorPopPending)
	{
		DoorPopAtTime = Now + Tuning.DoorPopDelaySeconds;
		UE_LOG(LogPreflight, Log, TEXT("The unlatched cargo door will pop in %.0f s."), Tuning.DoorPopDelaySeconds);
	}

	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const FPreflightItemState* CartEntry = Checklist ? Checklist->GetChecklist().Find(EPreflightItem::CartClamp) : nullptr;
	if (CartEntry && (CartEntry->Consequence == EPreflightConsequenceState::Armed || CartEntry->Consequence == EPreflightConsequenceState::Fired))
	{
		NextCartSwayTime = Now + Tuning.CartSwayIntervalSeconds;
	}
}

void ULaunchSequenceComponent::Land(EMissionPhase NewPhase)
{
	// Lost overboard keeps being checked while the exterior is still space (Arrival until the clamp); the flight check
	// stops itself once the ship is docked
	const EShipExterior LandExterior = ComputeExterior();
	if (LandExterior != EShipExterior::Space && LandExterior != EShipExterior::Ground)
	{
		StopFlightTick();
	}
	if (bDraftOn)
	{
		StopDraftNow(TEXT("out of flight"));
	}
	TTMShipMotionBridge::StopShake(this);
	CartKickAtTime = -1.0;
	NextCartSwayTime = -1.0;

	if (bLanded)
	{
		return;
	}
	bLanded = true;

	// The unlatched door still goes (it was armed); the rest settles by what is true now
	if (bDoorPopPending)
	{
		FireDoorConsequence(TEXT("the ship left flight before it went"));
	}
	DoorPopAtTime = -1.0;

	for (const EPreflightItem Item : TTMLaunchSeqHelpers::LaunchSeqAllItems)
	{
		if (IsArmed(Item))
		{
			SettleQuietly(Item, TEXT("left flight"));
		}
	}

	UE_LOG(LogPreflight, Log, TEXT("Out of flight (%s): ship motion stopped, consequences settled."), *TTMLaunchSeqHelpers::LaunchSeqPhaseName(NewPhase));
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the flight check

void ULaunchSequenceComponent::StartFlightTick()
{
	UWorld* World = GetWorld();
	if (!World || World->GetTimerManager().IsTimerActive(FlightTickHandle))
	{
		return;
	}

	World->GetTimerManager().SetTimer(FlightTickHandle, this, &ULaunchSequenceComponent::FlightTick,
		FMath::Max(0.05f, GetTuning().FlightCheckIntervalSeconds), true);
}

void ULaunchSequenceComponent::StopFlightTick()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FlightTickHandle);
	}
}

void ULaunchSequenceComponent::FlightTick()
{
	const EMissionPhase Phase = GetCurrentPhase();

	// Earth launch E1: on the ground after off-block. Wait for the nav to take off; things through the door are lost
	// on the runway (no draft: there is air outside)
	if (NetState.bLiftedOff && ComputeExterior() == EShipExterior::Ground)
	{
		CheckForTakeoff();
		if (ComputeExterior() == EShipExterior::Ground)
		{
			// E4: the runaway cart's kick 2 s into the takeoff roll
			if (CartKickAtTime >= 0.0 && GetNow() >= CartKickAtTime)
			{
				CartKickAtTime = -1.0;
				if (Phase == EMissionPhase::Launch && IsArmed(EPreflightItem::CartClamp))
				{
					KickCart(GetTuning().CartKickSpeedCmS, 1.0f, TEXT("takeoff roll + 2 s"));
				}
			}
			CheckOverboard();
			return;
		}
	}

	if (!NetState.bLiftedOff || ComputeExterior() != EShipExterior::Space)
	{
		StopFlightTick();
		return;
	}

	// Out of flight but not docked yet (Arrival before the clamp): only lost overboard (and the draft stays off)
	if (!IsFlightPhase(Phase))
	{
		UpdateDraft();
		CheckOverboard();
		return;
	}

	const FLaunchSequenceTuning Tuning = GetTuning();
	const double Now = GetNow();

	// Cart: the runaway kick at T+2 s (Launch only)
	if (CartKickAtTime >= 0.0 && Now >= CartKickAtTime)
	{
		CartKickAtTime = -1.0;
		// Any flight phase: FinishLaunch clears the timer when the Launch ends, so a timer still set here was armed by a
		// jump out of Launch before the takeoff (the roll consequences billed as with LaunchNow)
		if (IsArmed(EPreflightItem::CartClamp))
		{
			KickCart(Tuning.CartKickSpeedCmS, 1.0f, Phase == EMissionPhase::Launch ? TEXT("launch T+2 s") : TEXT("takeoff + 2 s (left Launch on the ground)"));
		}
	}

	// Door: the unlatched door pops. Not while the EVA airlock has it open for a spacewalk (ship layout L2: the hold is the
	// airlock): the moment waits, and the CYCLE in latches the door, which settles it quietly ("fixed in flight")
	if (DoorPopAtTime >= 0.0 && Now >= DoorPopAtTime)
	{
		const AHoldDoor* PopDoor = FindDoor();
		if (PopDoor && PopDoor->IsAirlockVented())
		{
			DoorPopAtTime = Now + 1.0;
		}
		else
		{
			FireDoorConsequence(TEXT("Cruise + delay"));
		}
	}

	// Cart: sways while it is loose in flight after the Launch
	if (NextCartSwayTime >= 0.0 && Now >= NextCartSwayTime && (Phase == EMissionPhase::Cruise || Phase == EMissionPhase::InFlightEvents))
	{
		NextCartSwayTime = Now + Tuning.CartSwayIntervalSeconds;
		KickCart(Tuning.CartSwaySpeedCmS, CartSwaySign, TEXT("cruise sway"));
		CartSwaySign = -CartSwaySign;
	}

	UpdateDraft();
	CheckOverboard();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: consequences

void ULaunchSequenceComponent::ResolveHoseAtLiftoff()
{
	if (!IsArmed(EPreflightItem::FuelHose))
	{
		return;
	}

	TArray<AFuelPortSocket*> PluggedPorts;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AFuelPortSocket> It(World); It; ++It)
		{
			if (It->IsPlugged())
			{
				PluggedPorts.Add(*It);
			}
		}
	}

	if (PluggedPorts.Num() == 0)
	{
		SettleQuietly(EPreflightItem::FuelHose, TEXT("unplugged before lift-off"));
		return;
	}

	for (AFuelPortSocket* Port : PluggedPorts)
	{
		// Torn out, not popped: the ground crew sweep takes the nozzle away right after
		Port->Unplug(false, TEXT("ripped off at lift-off"));
	}

	TTMShipMotionBridge::PlayCameraJolt(this, GetTuning().HoseRipCameraJolt);
	UE_LOG(LogPreflight, Warning, TEXT("FUEL HOSE was still plugged in: ripped off the pump at lift-off."));
	FireConsequence(EPreflightItem::FuelHose, LOCTEXT("FeeHoseRip", "Ripped the fuel hose off the pump (ground crew bill)"), GetFees().HoseRipFee);
}

void ULaunchSequenceComponent::ResolveDoorAtLiftoff()
{
	bDoorPopPending = false;
	if (!IsArmed(EPreflightItem::Door))
	{
		return;
	}

	if (ReadTruth(EPreflightItem::Door))
	{
		SettleQuietly(EPreflightItem::Door, TEXT("latched before lift-off"));
		return;
	}

	const AHoldDoor* Door = FindDoor();
	if (!Door)
	{
		SettleQuietly(EPreflightItem::Door, TEXT("no door in the level"));
		return;
	}

	// Shutting counts as shut (the off-block auto-close may still be sliding when the takeoff comes: no fee for that). A
	// door reopened before the pop is billed then, as "open in flight".
	if (Door->IsClosingOrClosed())
	{
		bDoorPopPending = true;
		UE_LOG(LogPreflight, Log, TEXT("CARGO DOOR is %s but not latched: it will pop %.0f s into Cruise unless someone latches it."),
			Door->IsFullyClosed() ? TEXT("shut") : TEXT("shutting"), GetTuning().DoorPopDelaySeconds);
		return;
	}

	if (ComputeExterior() == EShipExterior::Ground || GTTMLaunchSeqDoorOnRollLabel)
	{
		// E4: on the takeoff roll; loose things slide out onto the runway (lost on the runway), then open to space
		UE_LOG(LogPreflight, Warning, TEXT("CARGO DOOR is open on the takeoff roll: anything loose slides out onto the runway."));
		FireConsequence(EPreflightItem::Door, LOCTEXT("FeeDoorOpenRoll", "Cargo door open on the takeoff roll"), GetFees().DoorOpenInFlightFee);
		return;
	}
	UE_LOG(LogPreflight, Warning, TEXT("CARGO DOOR is open at takeoff: the hold is open to space."));
	FireConsequence(EPreflightItem::Door, LOCTEXT("FeeDoorOpen", "Cargo door open in flight"), GetFees().DoorOpenInFlightFee);
}

void ULaunchSequenceComponent::FireDoorConsequence(const TCHAR* Why)
{
	bDoorPopPending = false;
	DoorPopAtTime = -1.0;

	if (!IsArmed(EPreflightItem::Door))
	{
		return;
	}

	if (ReadTruth(EPreflightItem::Door))
	{
		SettleQuietly(EPreflightItem::Door, TEXT("latched in flight"));
		return;
	}

	AHoldDoor* Door = FindDoor();
	if (!Door)
	{
		SettleQuietly(EPreflightItem::Door, TEXT("no door in the level"));
		return;
	}

	const FPreflightConsequenceFees Fees = GetFees();
	if (Door->IsFullyClosed())
	{
		// Bang: the latch gives, the leaf slams open, a strong draft for a few seconds
		Door->PopOpen();
		TTMShipMotionBridge::PlayCameraJolt(this, GetTuning().DoorPopCameraJolt);
		if (NetState.bLiftedOff && IsFlightPhase(GetCurrentPhase()) && ComputeExterior() == EShipExterior::Space)
		{
			StartDraftNow(true);
			// Stage 11: the pop pulls people toward the open door too (the people pull, cause Consequence)
			if (UInFlightEventComponent* Events = UInFlightEventComponent::Get(this))
			{
				Events->ServerStartPopPull(Why);
			}
		}
		UE_LOG(LogPreflight, Warning, TEXT("CARGO DOOR popped open in flight (%s)."), Why);
		FireConsequence(EPreflightItem::Door, LOCTEXT("FeeDoorPopped", "Cargo door popped in flight"), Fees.DoorPoppedFee);
	}
	else
	{
		// Someone opened it meanwhile: it is open in flight either way
		UE_LOG(LogPreflight, Warning, TEXT("CARGO DOOR was open when its moment came (%s)."), Why);
		FireConsequence(EPreflightItem::Door, LOCTEXT("FeeDoorOpenLate", "Cargo door open in flight"), Fees.DoorOpenInFlightFee);
	}
}

void ULaunchSequenceComponent::KickCart(float SpeedCmS, float DirectionSign, const TCHAR* Why)
{
	// Clamped in its bay since: fixed in flight, the sways stop
	if (ReadTruth(EPreflightItem::CartClamp))
	{
		if (IsArmed(EPreflightItem::CartClamp))
		{
			SettleQuietly(EPreflightItem::CartClamp, TEXT("clamped in flight"));
		}
		NextCartSwayTime = -1.0;
		return;
	}

	const ACartBay* Bay = TTMLaunchSeqHelpers::LaunchSeqFindFirst<ACartBay>(this);
	AActor* Cart = Bay ? Bay->GetCart() : nullptr;
	const UCargoItemComponent* Item = Cart ? Cart->FindComponentByClass<UCargoItemComponent>() : nullptr;
	if (!Cart || (Item && Item->IsRemovedByGroundCrew()))
	{
		// Left on the dock or gone out of the door: losing it was the consequence (its own fee line covers it)
		if (IsArmed(EPreflightItem::CartClamp))
		{
			FireConsequence(EPreflightItem::CartClamp, FText::GetEmpty(), 0);
		}
		NextCartSwayTime = -1.0;
		return;
	}

	const FVector Kick = GetAftDirection() * (SpeedCmS * DirectionSign);
	TTMShipMotionBridge::KickProp(this, Cart, Kick);
	UE_LOG(LogPreflight, Log, TEXT("Loose cart kicked %s (%s, %.0f cm/s)."), DirectionSign >= 0.0f ? TEXT("aft") : TEXT("toward the nose"), Why, SpeedCmS);

	if (IsArmed(EPreflightItem::CartClamp))
	{
		FireConsequence(EPreflightItem::CartClamp, LOCTEXT("FeeRunawayCart", "Runaway cart: dents and scuffs"), GetFees().RunawayCartFee);
	}
}

void ULaunchSequenceComponent::RecordLooseCrates()
{
	LooseCratesAtLiftoff.Reset();

	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (!Manifest)
	{
		return;
	}

	TArray<FString> Labels;
	for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
	{
		AActor* Crate = Entry.Crate;
		const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		// Bags are not strapped (they go in the rack), so a mixed run's bags are never "Load shifted" under CARGO STRAPS
		if (!Item || !Entry.bAboard || Entry.bForfeited || Entry.bRemoved || Entry.bLost || Item->IsRemovedByGroundCrew()
			|| TTMShipMotionBridge::IsPropSecured(Crate) || UCargoManifestComponent::IsLuggageEntry(Entry))
		{
			continue;
		}

		FLooseCrateRecord& Record = LooseCratesAtLiftoff.AddDefaulted_GetRef();
		Record.Crate = Crate;
		Record.Label = UCargoManifestComponent::GetEntryLabel(Entry);
		Record.StartCentre = Item->GetCargoCentre();
		Labels.Add(Entry.ManifestId.ToString());
	}

	UE_LOG(LogPreflight, Log, TEXT("CARGO STRAPS: %d loose crate(s) at lift-off%s%s."), LooseCratesAtLiftoff.Num(),
		Labels.Num() > 0 ? TEXT(": ") : TEXT(""), *FString::Join(Labels, TEXT(", ")));
}

// ---------------------------------------------------------------------------------------------------------------
// Server: ground crew, lost overboard, draft

void ULaunchSequenceComponent::GatherCargoActors()
{
	CargoTracks.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
		if (Item)
		{
			FCargoTrack& Track = CargoTracks.AddDefaulted_GetRef();
			Track.Actor = *It;
			Track.LastCentre = Item->GetCargoCentre();
			Track.LastResetCount = TTMLaunchSeqHelpers::LaunchSeqReadResetCount(*It);
		}
	}
	LastOverboardCheckTime = GetNow();
}

bool ULaunchSequenceComponent::CanJudgeInsideShip() const
{
	bool bKnown = false;
	TTMShipMotionBridge::IsPointInShip(this, FVector::ZeroVector, bKnown);
	return bKnown || TTMLaunchSeqHelpers::LaunchSeqFindFirst<AHoldVolume>(this) != nullptr;
}

bool ULaunchSequenceComponent::IsInsideShip(const FVector& WorldPoint) const
{
	bool bKnown = false;
	if (TTMShipMotionBridge::IsPointInShip(this, WorldPoint, bKnown))
	{
		return true;
	}

	// The hold counts too, so a crate the manifest calls aboard is never swept off a ship volume drawn a bit small
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AHoldVolume> It(World); It; ++It)
		{
			if (It->ContainsPoint(WorldPoint))
			{
				return true;
			}
		}
	}
	return false;
}

void ULaunchSequenceComponent::GroundCrewSweep()
{
	UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	const FPreflightConsequenceFees Fees = GetFees();
	const bool bCanJudge = CanJudgeInsideShip();
	if (!bCanJudge)
	{
		UE_LOG(LogPreflight, Warning, TEXT("Ground crew sweep skipped: no AShipInteriorVolume or AHoldVolume to tell inside from outside."));
	}

	int32 Swept = 0;
	for (const FCargoTrack& Track : CargoTracks)
	{
		AActor* Actor = Track.Actor.Get();
		UCargoItemComponent* Item = Actor ? Actor->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item || Item->IsRemovedByGroundCrew())
		{
			continue;
		}

		// The depot's own props (the depot nozzle) are hidden and locked at home: never the ground crew's to take
		if (Actor->ActorHasTag(ExteriorDepotTag))
		{
			continue;
		}

		const FCargoManifestEntry* Entry = Manifest ? Manifest->FindEntryForCrate(Actor) : nullptr;

		// Forfeited crates: the manifest charged them and takes them back on entering Launch; this covers a debug
		// jump past Launch. No fee here.
		if (Entry && Entry->bForfeited)
		{
			TTMCargoCrateBridge::ResetCrate(Actor, Actor->GetActorTransform());
			Item->SetRemovedByGroundCrew(true);
			continue;
		}

		if (!bCanJudge || IsInsideShip(Item->GetCargoCentre()))
		{
			continue;
		}

		const FString Label = TTMLaunchSeqHelpers::LaunchSeqCargoLabel(Actor, Item);
		int32 Fee = 0;
		if (Entry)
		{
			Fee = Entry->CrateType ? Entry->CrateType->ForfeitFee : 0;
		}
		else if (const int32* PropFee = Fees.LostPropFees.Find(Item->ManifestId))
		{
			Fee = *PropFee;
		}

		// Out of anyone's hands (and out of any lock), then away
		TTMCargoCrateBridge::ResetCrate(Actor, Actor->GetActorTransform());
		Item->SetRemovedByGroundCrew(true);
		if (Entry && Manifest)
		{
			Manifest->MarkCrateLost(Actor);
		}
		++Swept;

		UE_LOG(LogPreflight, Log, TEXT("Ground crew took %s off the dock at off-block%s."), *Label, Fee > 0 ? *FString::Printf(TEXT(" (fee %d)"), Fee) : TEXT(""));
		if (Entry && UCargoManifestComponent::IsLuggageEntry(*Entry))
		{
			// A passenger's bag (stage 7): a Passengers line
			ChargeFee(FText::Format(LOCTEXT("FeeLuggageLeftOnDock", "Lost luggage: {0} (left on the dock at launch)"), FText::FromString(Label)), Fee, EMissionFeeCategory::Passengers);
		}
		else
		{
			ChargeFee(FText::Format(LOCTEXT("FeeLeftOnDock", "Left on the dock at launch: {0}"), FText::FromString(Label)), Fee, EMissionFeeCategory::CargoLosses);
		}
	}

	if (Swept > 0)
	{
		UE_LOG(LogPreflight, Log, TEXT("Ground crew sweep: %d item(s) taken off the dock."), Swept);
	}
}

void ULaunchSequenceComponent::ShuttlePlayersAboard()
{
	ShuttleOutsidePlayers(false, EMissionPhase::None);
}

TArray<FString> ULaunchSequenceComponent::ShuttleCrewAboardAtDepot(EMissionPhase FeePhase)
{
	return HasServerAuthority() ? ShuttleOutsidePlayers(true, FeePhase) : TArray<FString>();
}

bool ULaunchSequenceComponent::IsCrewPointInsideShip(const UObject* WorldContextObject, const FVector& WorldPoint, bool& bOutKnown)
{
	// Players need the whole-ship volume: the hold alone would count the pilot in the cockpit as outside
	bOutKnown = false;
	return TTMShipMotionBridge::IsPointInShip(WorldContextObject, WorldPoint, bOutKnown);
}

TArray<FString> ULaunchSequenceComponent::ShuttleOutsidePlayers(bool bAtDepot, EMissionPhase FeePhase)
{
	TArray<FString> Shuttled;
	const TCHAR* CrewName = bAtDepot ? TEXT("Depot crew") : TEXT("Ground crew");
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return Shuttled;
	}

	// Players need the whole-ship volume: the hold alone would shuttle the pilot out of the cockpit
	bool bShipVolumeKnown = false;
	TTMShipMotionBridge::IsPointInShip(this, FVector::ZeroVector, bShipVolumeKnown);
	if (!bShipVolumeKnown)
	{
		UE_LOG(LogPreflight, Warning, TEXT("%s shuttle skipped: no AShipInteriorVolume to tell inside the ship from outside."), CrewName);
		return Shuttled;
	}

	FVector Base = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	if (!FindShuttleDestination(Base, Facing))
	{
		return Shuttled;
	}

	const FPreflightConsequenceFees Fees = GetFees();
	int32 Index = 0;
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
		if (!Pawn || IsInsideShip(Pawn->GetActorLocation()))
		{
			continue;
		}

		const FString PlayerName = PlayerState->GetPlayerName();
		const bool bMoved = ShuttlePawn(Pawn, Index++, Base, Facing);
		Shuttled.Add(PlayerName);
		UE_LOG(LogPreflight, Log, TEXT("%s shuttle: %s was outside at %s, %s."), CrewName, *PlayerName, bAtDepot ? TEXT("departure") : TEXT("off-block"),
			bMoved ? TEXT("moved to crew quarters") : TEXT("NO ROOM at crew quarters (left where they are)"));

		if (APlayerController* PlayerController = Cast<APlayerController>(Pawn->GetController()))
		{
			PlayerController->ClientMessage(bAtDepot
				? FString::Printf(TEXT("[Depot] You were left on the berth at departure: the depot crew shuttled you aboard (fee %d)."), Fees.GroundCrewShuttleFee)
				: FString::Printf(TEXT("[Ship] You were left outside when the engines started: the ground crew drove you aboard in the baggage tug (fee %d)."), Fees.GroundCrewShuttleFee));
		}

		const FText Reason = bAtDepot
			? FText::Format(LOCTEXT("FeeDepotShuttle", "Depot crew shuttle: {0}"), FText::FromString(PlayerName))
			: FText::Format(LOCTEXT("FeeBaggageTug", "Baggage tug ride: {0}"), FText::FromString(PlayerName));
		ChargeFee(Reason, Fees.GroundCrewShuttleFee, EMissionFeeCategory::Crew, FeePhase);
	}
	return Shuttled;
}

bool ULaunchSequenceComponent::FindShuttleDestination(FVector& OutBase, FRotator& OutFacing) const
{
	// The crew quarters point, else the hold's middle
	if (const AActor* Quarters = FindCrewQuarters(this))
	{
		OutBase = Quarters->GetActorLocation();
		OutFacing = FRotator(0.0f, Quarters->GetActorRotation().Yaw, 0.0f);
		return true;
	}

	if (const AHoldVolume* Hold = TTMLaunchSeqHelpers::LaunchSeqFindFirst<AHoldVolume>(this))
	{
		const FTransform Drop = Hold->GetDebugDropTransform(0, 1);
		OutBase = Drop.GetLocation();
		OutFacing = FRotator(0.0f, Drop.Rotator().Yaw, 0.0f);
		UE_LOG(LogPreflight, Warning, TEXT("No actor tagged %s: players are shuttled to the middle of the hold."), *CrewQuartersTag.ToString());
		return true;
	}

	UE_LOG(LogPreflight, Warning, TEXT("No actor tagged %s and no hold: players can't be shuttled aboard (left where they are)."), *CrewQuartersTag.ToString());
	return false;
}

bool ULaunchSequenceComponent::ShuttlePawn(APawn* Pawn, int32 SlotIndex, const FVector& Base, const FRotator& Facing)
{
	if (!Pawn)
	{
		return false;
	}

	// Side by side across the point: 0, +1, -1, +2, ...
	const float Step = static_cast<float>((SlotIndex + 1) / 2) * ((SlotIndex % 2) == 1 ? 1.0f : -1.0f);
	const FVector Destination = Base + Facing.RotateVector(FVector(0.0f, Step * TTMLaunchSeqHelpers::LaunchSeqShuttleSpacingCm, 0.0f));

	const bool bMoved = Pawn->TeleportTo(Destination, Facing, false, false);
	if (bMoved)
	{
		if (APlayerController* PlayerController = Cast<APlayerController>(Pawn->GetController()))
		{
			PlayerController->ClientSetRotation(Facing);
		}
	}
	return bMoved;
}

void ULaunchSequenceComponent::ClearPawnsFromDoorways()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}

	TArray<const AShipExteriorVolume*> Volumes;
	for (TActorIterator<AShipExteriorVolume> It(World); It; ++It)
	{
		Volumes.Add(*It);
	}
	if (Volumes.Num() == 0)
	{
		return;
	}

	FVector Base = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	bool bHaveDestination = false;
	int32 ShuttleIndex = 0;

	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}

		float Radius = 0.0f;
		float HalfHeight = 0.0f;
		Pawn->GetSimpleCollisionCylinder(Radius, HalfHeight);

		for (const AShipExteriorVolume* Volume : Volumes)
		{
			FVector SafeLocation = FVector::ZeroVector;
			const AShipExteriorVolume::EPawnDoorwayClearance Clearance = Volume->GetPawnClearance(Pawn->GetActorLocation(), Radius, HalfHeight, SafeLocation);
			if (Clearance == AShipExteriorVolume::EPawnDoorwayClearance::Clear)
			{
				continue;
			}

			const FString PlayerName = PlayerState->GetPlayerName();
			const double StepCm = FVector::Dist(SafeLocation, Pawn->GetActorLocation());
			if (Clearance == AShipExteriorVolume::EPawnDoorwayClearance::InDoorway
				&& Pawn->TeleportTo(SafeLocation, Pawn->GetActorRotation(), false, false))
			{
				UE_LOG(LogPreflight, Log, TEXT("%s was in the doorway as the pawn wall came on: stepped inward %.0f cm."), *PlayerName, StepCm);
				break;
			}

			// Beyond the doorway plane (or no room to step in): crew quarters, no fee (the ship's own wall did this)
			if (!bHaveDestination)
			{
				bHaveDestination = FindShuttleDestination(Base, Facing);
			}
			const bool bMoved = bHaveDestination && ShuttlePawn(Pawn, ShuttleIndex++, Base, Facing);
			UE_LOG(LogPreflight, Log, TEXT("%s was outside the doorway as the pawn wall came on: %s."), *PlayerName,
				bMoved ? TEXT("moved to crew quarters (no fee)") : TEXT("could NOT be moved (may be pushed out)"));
			break;
		}
	}
}

void ULaunchSequenceComponent::CheckOverboard()
{
	TArray<const AShipExteriorVolume*> Volumes;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AShipExteriorVolume> It(World); It; ++It)
		{
			Volumes.Add(*It);
		}
	}

	if (Volumes.Num() == 0)
	{
		if (!bWarnedNoExteriorVolume)
		{
			bWarnedNoExteriorVolume = true;
			UE_LOG(LogPreflight, Warning, TEXT("No AShipExteriorVolume in the level: nothing can be lost overboard."));
		}
		return;
	}

	// The furthest a thrown, blown or falling item can honestly go since the last check; more = it was teleported
	const double Now = GetNow();
	const double SinceLastCheck = LastOverboardCheckTime >= 0.0 ? FMath::Max(0.0, Now - LastOverboardCheckTime) : 0.0;
	LastOverboardCheckTime = Now;
	const FLaunchSequenceTuning Tuning = GetTuning();
	const double MaxHonestMoveCm = static_cast<double>(Tuning.MaxPlausibleCargoSpeedCmS)
		* FMath::Max(SinceLastCheck, static_cast<double>(Tuning.FlightCheckIntervalSeconds));

	for (FCargoTrack& Track : CargoTracks)
	{
		AActor* Actor = Track.Actor.Get();
		UCargoItemComponent* Item = Actor ? Actor->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item || Item->IsRemovedByGroundCrew())
		{
			continue;
		}

		const FVector Centre = Item->GetCargoCentre();
		const int32 ResetCount = TTMLaunchSeqHelpers::LaunchSeqReadResetCount(Actor);
		const bool bReset = ResetCount != Track.LastResetCount;
		const bool bJumped = FVector::Dist(Track.LastCentre, Centre) > MaxHonestMoveCm;
		Track.LastResetCount = ResetCount;

		// A server teleport (CargoToHold / CargoToDock, PreflightAllDone, a reset, fell out of the world) is not a
		// trip through the doorway: start following it from where it landed
		if (bReset || bJumped)
		{
			UE_LOG(LogPreflight, Verbose, TEXT("Overboard check: %s was teleported (%s), not counted."), *GetNameSafe(Actor),
				bReset ? TEXT("reset") : TEXT("moved too far in one check"));
			Track.LastCentre = Centre;
			continue;
		}

		// A prop in a player's hands is never lost (held out past the door line; 2-player test B4). Its track only follows
		// it inside the ship, so the first check after it is let go runs from the last in-ship point: dropped outside, lost
		if (TTMCargoCrateBridge::IsCrateHeld(Actor))
		{
			bool bHeldOutside = false;
			for (const AShipExteriorVolume* Volume : Volumes)
			{
				bHeldOutside = bHeldOutside || Volume->ContainsPoint(Centre);
			}
			if (!bHeldOutside)
			{
				Track.LastCentre = Centre;
			}
			continue;
		}

		bool bOut = false;
		for (const AShipExteriorVolume* Volume : Volumes)
		{
			if (Volume->DoesSegmentTouch(Track.LastCentre, Centre))
			{
				bOut = true;
				break;
			}
		}
		Track.LastCentre = Centre;

		if (bOut)
		{
			LoseOverboard(Actor, Item);
		}
	}
}

void ULaunchSequenceComponent::LoseOverboard(AActor* Actor, UCargoItemComponent* Item)
{
	UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	const FCargoManifestEntry* Entry = Manifest ? Manifest->FindEntryForCrate(Actor) : nullptr;
	const FString Label = TTMLaunchSeqHelpers::LaunchSeqCargoLabel(Actor, Item);
	const FPreflightConsequenceFees Fees = GetFees();
	const bool bLuggage = Entry && UCargoManifestComponent::IsLuggageEntry(*Entry);

	int32 Fee = 0;
	if (Entry)
	{
		Fee = Entry->CrateType ? Entry->CrateType->DeclaredValue : 0;
	}
	else if (const int32* PropFee = Fees.LostPropFees.Find(Item->ManifestId))
	{
		Fee = *PropFee;
	}

	// Same removal as the ground crew's: out of anyone's hands, hidden, no collision
	TTMCargoCrateBridge::ResetCrate(Actor, Actor->GetActorTransform());
	Item->SetRemovedByGroundCrew(true);
	if (Entry && Manifest)
	{
		Manifest->MarkCrateLost(Actor);
	}

	// Earth launch: out of the door on the ground (the taxi, the roll) is lost on the runway; after the wheels leave
	// it (the nav's LiftOff, or the altitude as a backstop) it is lost in the climb. The same price either way.
	bool bOnRunway = false;
	bool bInClimb = false;
	if (ComputeExterior() == EShipExterior::Ground)
	{
		const UShipNavComponent* Nav = UShipNavComponent::Get(this);
		bInClimb = bWheelsUp || (Nav && Nav->GetAltitudeM() > TTMLaunchSeqLostInClimbAltitudeM);
		bOnRunway = !bInClimb;
	}
	UE_LOG(LogPreflight, Warning, TEXT("Lost %s: %s%s."), bOnRunway ? TEXT("on the runway") : bInClimb ? TEXT("in the climb") : TEXT("overboard"),
		*Label, Fee > 0 ? *FString::Printf(TEXT(" (fee %d)"), Fee) : TEXT(""));
	if (bLuggage)
	{
		// A passenger's bag (stage 7): its declared value, under Passengers
		ChargeFee(bOnRunway
			? FText::Format(LOCTEXT("FeeLuggageRunway", "Lost luggage: {0} (on the runway)"), FText::FromString(Label))
			: bInClimb
			? FText::Format(LOCTEXT("FeeLuggageClimb", "Lost luggage: {0} (in the climb)"), FText::FromString(Label))
			: FText::Format(LOCTEXT("FeeLuggageOverboard", "Lost luggage: {0} (overboard)"), FText::FromString(Label)), Fee, EMissionFeeCategory::Passengers);
	}
	else
	{
		ChargeFee(bOnRunway
			? FText::Format(LOCTEXT("FeeLostRunway", "Lost on the runway: {0}"), FText::FromString(Label))
			: bInClimb
			? FText::Format(LOCTEXT("FeeLostClimb", "Lost in the climb: {0}"), FText::FromString(Label))
			: FText::Format(LOCTEXT("FeeLostOverboard", "Lost overboard: {0}"), FText::FromString(Label)), Fee, EMissionFeeCategory::CargoLosses);
	}

	// The loose cart rolling out of the door is the runaway cart's consequence
	const ACartBay* Bay = TTMLaunchSeqHelpers::LaunchSeqFindFirst<ACartBay>(this);
	if (Bay && Bay->GetCart() == Actor && IsArmed(EPreflightItem::CartClamp))
	{
		FireConsequence(EPreflightItem::CartClamp, FText::GetEmpty(), 0);
	}
}

void ULaunchSequenceComponent::UpdateDraft()
{
	const AHoldDoor* Door = FindDoor();
	const bool bWantDraft = NetState.bLiftedOff && IsFlightPhase(GetCurrentPhase()) && ComputeExterior() == EShipExterior::Space
		&& Door && !Door->IsFullyClosed();
	if (bWantDraft && !bDraftOn)
	{
		StartDraftNow(false);
	}
	else if (!bWantDraft && bDraftOn)
	{
		StopDraftNow((Door && Door->IsFullyClosed()) ? TEXT("the cargo door is shut") : TEXT("out of flight"));
	}
}

void ULaunchSequenceComponent::StartDraftNow(bool bBurst)
{
	const AShipExteriorVolume* Volume = AShipExteriorVolume::FindFirst(this);
	AHoldDoor* Door = FindDoor();
	if (!Volume && !Door)
	{
		return;
	}

	const FVector Centre = Volume ? Volume->GetDoorwayCentre() : Door->GetDoorwayCentre();
	const FVector Outward = Volume ? Volume->GetOutwardDirection() : GetAftDirection();
	TTMShipMotionBridge::StartDraft(this, Centre, Outward, bBurst);
	bDraftOn = true;
	if (Door)
	{
		Door->SetAgainstDraft(true);
	}
	UE_LOG(LogPreflight, Log, TEXT("Draft through the cargo doorway: %s."), bBurst ? TEXT("burst, then steady") : TEXT("steady"));
}

void ULaunchSequenceComponent::StopDraftNow(const TCHAR* Why)
{
	TTMShipMotionBridge::StopDraft(this);
	bDraftOn = false;
	if (AHoldDoor* Door = FindDoor())
	{
		Door->SetAgainstDraft(false);
	}
	UE_LOG(LogPreflight, Log, TEXT("Draft stopped (%s)."), Why);
}

// ---------------------------------------------------------------------------------------------------------------
// Server: debug

bool ULaunchSequenceComponent::DebugPopDoor(FString& OutMessage)
{
	if (!HasServerAuthority())
	{
		OutMessage = TEXT("server only.");
		return false;
	}

	if (bDoorPopPending && IsArmed(EPreflightItem::Door))
	{
		FireDoorConsequence(TEXT("DoorPop command"));
		OutMessage = TEXT("fired the armed CARGO DOOR consequence now (see ChecklistStatus and MissionStatus for the fee).");
		return true;
	}

	AHoldDoor* Door = FindDoor();
	if (!Door)
	{
		OutMessage = TEXT("no AHoldDoor in the level.");
		return false;
	}

	Door->PopOpen();
	TTMShipMotionBridge::PlayCameraJolt(this, GetTuning().DoorPopCameraJolt);
	const bool bInFlight = NetState.bLiftedOff && IsFlightPhase(GetCurrentPhase()) && ComputeExterior() == EShipExterior::Space;
	if (bInFlight)
	{
		StartDraftNow(true);
		// Stage 11: the people pull (cause Consequence), as the armed pop does
		if (UInFlightEventComponent* Events = UInFlightEventComponent::Get(this))
		{
			Events->ServerStartPopPull(TEXT("DoorPop command"));
		}
	}
	OutMessage = bInFlight
		? FString(TEXT("cargo door popped (debug: no armed consequence, no fee); burst draft and people pull on."))
		: FString(TEXT("cargo door popped (debug: no armed consequence, no fee); no draft, the ship is not in flight."));
	return true;
}

bool ULaunchSequenceComponent::ServerPopDoorForEvent(const TCHAR* Why)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	AHoldDoor* Door = FindDoor();
	if (!Door)
	{
		UE_LOG(LogPreflight, Warning, TEXT("No AHoldDoor in the level: %s cannot pop the rear door."), Why);
		return false;
	}
	Door->PopOpen();
	TTMShipMotionBridge::PlayCameraJolt(this, GetTuning().DoorPopCameraJolt);
	const bool bInFlight = NetState.bLiftedOff && IsFlightPhase(GetCurrentPhase()) && ComputeExterior() == EShipExterior::Space;
	if (bInFlight)
	{
		StartDraftNow(true);
	}
	UE_LOG(LogPreflight, Warning, TEXT("Rear door popped open by %s%s."), Why, bInFlight ? TEXT(" (burst draft on)") : TEXT(" (not in flight: no draft)"));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Helpers

bool ULaunchSequenceComponent::IsArmed(EPreflightItem Item) const
{
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const FPreflightItemState* Entry = Checklist ? Checklist->GetChecklist().Find(Item) : nullptr;
	return Entry && Entry->Consequence == EPreflightConsequenceState::Armed;
}

bool ULaunchSequenceComponent::ReadTruth(EPreflightItem Item) const
{
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	return Checklist && Checklist->ReadItemTruth(Item);
}

void ULaunchSequenceComponent::FireConsequence(EPreflightItem Item, const FText& FeeReason, int32 Fee, EMissionPhase FeePhase)
{
	const int32 Charged = (!FeeReason.IsEmpty() && Fee > 0) ? Fee : 0;
	if (Charged > 0)
	{
		ChargeFee(FeeReason, Charged, EMissionFeeCategory::Consequences, FeePhase);
	}

	if (UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this))
	{
		Checklist->SetConsequenceState(Item, EPreflightConsequenceState::Fired, Charged);
	}
}

void ULaunchSequenceComponent::SettleQuietly(EPreflightItem Item, const TCHAR* Why)
{
	UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	if (!Checklist)
	{
		return;
	}

	// True now = the crew fixed it in flight; still false = nothing happened this time
	bool bFixed = Checklist->ReadItemTruth(Item);

	// CARGO STRAPS reads only the crates still aboard: one that was aboard at boarding's end and is gone since (left on
	// the dock at lift-off, lost overboard) drops out of that test, so "all strapped" now is no fix
	if (bFixed && Item == EPreflightItem::Straps)
	{
		const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
		if (Manifest && Manifest->GetManifest().CountLost() > 0)
		{
			bFixed = false;
		}
	}

	UE_LOG(LogPreflight, Log, TEXT("%s: %s (%s)."), *TTMLaunchSeqHelpers::LaunchSeqItemName(Item), bFixed ? TEXT("fixed in flight") : TEXT("got away with it"), Why);
	Checklist->SetConsequenceState(Item, bFixed ? EPreflightConsequenceState::Fizzled : EPreflightConsequenceState::GotAwayWithIt, 0);
}

void ULaunchSequenceComponent::ChargeFee(const FText& Reason, int32 Amount, EMissionFeeCategory FeeCategory, EMissionPhase Phase)
{
	if (Amount <= 0)
	{
		return;
	}

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		UE_LOG(LogPreflight, Error, TEXT("Fee %d (%s) not charged: no mission director."), Amount, *Reason.ToString());
		return;
	}

	Director->RecordFee(Phase == EMissionPhase::None ? Director->GetCurrentPhase() : Phase, Reason, Amount, FeeCategory);
}

FPreflightConsequenceFees ULaunchSequenceComponent::GetFees() const
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UMissionTemplate* Template = (GameMode && Director) ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr;
	return Template ? Template->ConsequenceFees : FPreflightConsequenceFees();
}

FLaunchSequenceTuning ULaunchSequenceComponent::GetTuning() const
{
	const AShipExteriorVolume* Volume = AShipExteriorVolume::FindFirst(this);
	return Volume ? Volume->GetLaunchTuning() : FLaunchSequenceTuning();
}

AHoldDoor* ULaunchSequenceComponent::FindDoor() const
{
	if (const AShipExteriorVolume* Volume = AShipExteriorVolume::FindFirst(this))
	{
		if (AHoldDoor* Door = Volume->GetDoor())
		{
			return Door;
		}
	}
	return TTMLaunchSeqHelpers::LaunchSeqFindFirst<AHoldDoor>(this);
}

FVector ULaunchSequenceComponent::GetAftDirection() const
{
	const FVector ShipAft = TTMShipMotionBridge::GetShipAftDirection(this);
	if (!ShipAft.IsNearlyZero())
	{
		return ShipAft;
	}

	if (const AShipExteriorVolume* Volume = AShipExteriorVolume::FindFirst(this))
	{
		return Volume->GetOutwardDirection().GetSafeNormal2D();
	}
	return FVector::ForwardVector;
}

// ---------------------------------------------------------------------------------------------------------------
// Field exposure (every machine, cosmetic): the art review's fixed-EV volume for the sunny field

namespace TTMFieldExposureLocal
{
	/** The unbound post-process volume(s) with a fixed EV for the field (art Review 2): the cockpit's auto exposure must
	 *  not meter the dark cockpit while the sunny field is outside. */
	const FName FieldExposureVolumeTag(TEXT("PPV_FieldExposure"));

	/** Blend weight change per second (0 to 1 in about 1 s). */
	constexpr float FieldExposureBlendPerSecond = 1.0f;

	/** Components whose ease is running (one next-tick chain each). */
	TSet<TWeakObjectPtr<const ULaunchSequenceComponent>> FieldExposureEasing;

	/**
	 *  The weight the field volume heads for, and how fast. 1 at the gate and on the ground (HomeDock, Ground), 0 in space
	 *  and at the depot. E5: inside the cloud white-out the sky code owns it (AShipExteriorRoot::GetFieldExposureOverride:
	 *  1 at the swap to 0 as the white clears), followed at once.
	 */
	void FieldExposureTarget(const ULaunchSequenceComponent* Sequence, float& OutWeight, float& OutPerSecond)
	{
		const AShipExteriorRoot* Root = Sequence ? AShipExteriorRoot::Get(Sequence) : nullptr;
		float SkyWeight = 1.0f;
		if (Root && Root->GetFieldExposureOverride(SkyWeight))
		{
			OutWeight = SkyWeight;
			OutPerSecond = 100.0f;
			return;
		}

		const EShipExterior Exterior = Sequence ? Sequence->GetExterior() : EShipExterior::HomeDock;
		OutWeight = (Exterior == EShipExterior::HomeDock || Exterior == EShipExterior::Ground) ? 1.0f : 0.0f;
		OutPerSecond = FieldExposureBlendPerSecond;
	}

	/** Moves every tagged volume toward the target (bSnap: at once). True when all are there (or there are none). */
	bool FieldExposureStep(const ULaunchSequenceComponent* Sequence, float DeltaSeconds, bool bSnap)
	{
		UWorld* World = Sequence ? Sequence->GetWorld() : nullptr;
		if (!World)
		{
			return true;
		}

		float Target = 1.0f;
		float PerSecond = FieldExposureBlendPerSecond;
		FieldExposureTarget(Sequence, Target, PerSecond);
		const float MaxStep = bSnap ? 1.0f : FMath::Max(0.0f, PerSecond * DeltaSeconds);

		bool bAllThere = true;
		for (TActorIterator<APostProcessVolume> It(World); It; ++It)
		{
			APostProcessVolume* Volume = *It;
			if (!Volume->ActorHasTag(FieldExposureVolumeTag))
			{
				continue;
			}
			Volume->BlendWeight = FMath::Clamp(FMath::FInterpConstantTo(Volume->BlendWeight, Target, 1.0f, MaxStep), 0.0f, 1.0f);
			bAllThere = bAllThere && FMath::IsNearlyEqual(Volume->BlendWeight, Target, KINDA_SMALL_NUMBER);
		}
		// E5: keep the chain running through the white-out (its weight moves every frame)
		const AShipExteriorRoot* Root = AShipExteriorRoot::Get(Sequence);
		return bAllThere && !(Root && Root->IsWhiteOutActive());
	}

	void FieldExposureScheduleNext(const ULaunchSequenceComponent* Sequence)
	{
		UWorld* World = Sequence ? Sequence->GetWorld() : nullptr;
		if (!World)
		{
			FieldExposureEasing.Remove(Sequence);
			return;
		}

		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Sequence, [Sequence]()
		{
			const UWorld* StepWorld = Sequence->GetWorld();
			if (StepWorld && !FieldExposureStep(Sequence, StepWorld->GetDeltaSeconds(), false))
			{
				FieldExposureScheduleNext(Sequence);
			}
			else
			{
				FieldExposureEasing.Remove(Sequence);
			}
		}));
	}

	void FieldExposureForget(const ULaunchSequenceComponent* Sequence)
	{
		FieldExposureEasing.Remove(Sequence);
	}

	/** Every machine, from the replicated exterior: start (or snap) the field volume's weight toward its target. */
	void FieldExposureKick(const ULaunchSequenceComponent* Sequence, bool bSnap)
	{
		const UWorld* World = Sequence ? Sequence->GetWorld() : nullptr;
		if (!World || World->GetNetMode() == NM_DedicatedServer)
		{
			return;
		}

		if (FieldExposureStep(Sequence, 0.0f, bSnap) || FieldExposureEasing.Contains(Sequence))
		{
			return;
		}
		FieldExposureEasing.Add(Sequence);
		FieldExposureScheduleNext(Sequence);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Exterior switch (every machine)

void ULaunchSequenceComponent::UpdateExteriorAndReplicate()
{
	if (!HasServerAuthority())
	{
		return;
	}

	NetState.Exterior = ComputeExterior();
	ApplyExteriorSwitch(NetState.Exterior, false);

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void ULaunchSequenceComponent::OnRep_NetState()
{
	ApplyExteriorSwitch(NetState.Exterior, false);
}

void ULaunchSequenceComponent::ApplyExteriorSwitch(EShipExterior InExterior, bool bForce)
{
	if (!bForce && bExteriorApplied && AppliedExterior == InExterior)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Back at the gate from anywhere else (MissionStart, or a debug jump back): the field exposure snaps on every machine,
	// not only on the server's forced reset
	const bool bBackToGate = bExteriorApplied && AppliedExterior != EShipExterior::HomeDock && InExterior == EShipExterior::HomeDock;

	bExteriorApplied = true;
	AppliedExterior = InExterior;

	const bool bSpace = InExterior == EShipExterior::Space;
	const bool bHomeDock = InExterior == EShipExterior::HomeDock;
	const bool bDepot = InExterior == EShipExterior::Depot;
	const bool bGround = InExterior == EShipExterior::Ground;
	const bool bPawnWall = bSpace || bGround;

	// The depot berth stands where the home dock stood: only one of the two sets ever has collision on
	int32 DockCount = 0;
	int32 SpaceCount = 0;
	int32 DepotCount = 0;
	int32 GroundCount = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->ActorHasTag(ExteriorGroundTag))
		{
			// Earth launch: the field (and the gate deck, tagged Ground too) is walkable at the gate, seen with no
			// collision once the ship moves (AShipExteriorRoot moves it), gone after the takeoff. Checked before the dock
			// tag, so a deck tagged both stays in view at off-block.
			Actor->SetActorHiddenInGame(!(bHomeDock || bGround));
			Actor->SetActorEnableCollision(bHomeDock);
			++GroundCount;
		}
		else if (Actor->ActorHasTag(ExteriorDockTag))
		{
			Actor->SetActorHiddenInGame(!bHomeDock);
			Actor->SetActorEnableCollision(bHomeDock);
			++DockCount;
		}
		else if (Actor->ActorHasTag(ExteriorDepotTag))
		{
			Actor->SetActorHiddenInGame(!bDepot);
			Actor->SetActorEnableCollision(bDepot);
			++DepotCount;
		}
		else if (Actor->ActorHasTag(ExteriorSpaceTag))
		{
			// Backdrops only: never collide (a starfield card must not stop crates leaving the door)
			Actor->SetActorHiddenInGame(!bSpace);
			Actor->SetActorEnableCollision(false);
			++SpaceCount;
		}
	}

	// Server, before the wall appears: nobody may be left overlapping it (the capsule would be pushed out of the ship)
	if (bPawnWall && HasServerAuthority())
	{
		ClearPawnsFromDoorways();
	}

	int32 VolumeCount = 0;
	for (TActorIterator<AShipExteriorVolume> It(World); It; ++It)
	{
		It->SetPawnBlockerEnabled(bPawnWall);
		++VolumeCount;
	}

	UE_LOG(LogPreflight, Log, TEXT("[%s] Exterior: %s (%d ground actor(s) %s, %d dock actor(s) %s, %d space actor(s) %s, %d depot actor(s) %s, pawn wall %s on %d doorway(s))."),
		GetOwner() && GetOwner()->HasAuthority() ? TEXT("Server") : TEXT("Client"), *GetExteriorName(InExterior),
		GroundCount, bHomeDock ? TEXT("shown, collision") : (bGround ? TEXT("shown, no collision") : TEXT("hidden")),
		DockCount, bHomeDock ? TEXT("shown") : TEXT("hidden"), SpaceCount, bSpace ? TEXT("shown") : TEXT("hidden"),
		DepotCount, bDepot ? TEXT("shown") : TEXT("hidden"), bPawnWall ? TEXT("on") : TEXT("off"), VolumeCount);

	if (bDepot && DepotCount == 0)
	{
		UE_LOG(LogPreflight, Warning, TEXT("Exterior is Depot but no actor is tagged %s: nothing outside the cargo door."), *ExteriorDepotTag.ToString());
	}

	// Art Review 2: the field's fixed-EV volume follows the exterior (a forced apply, BeginPlay or MissionStart on the
	// server, and any return to the gate on every machine, snaps)
	TTMFieldExposureLocal::FieldExposureKick(this, bForce || bBackToGate);
}

#undef LOCTEXT_NAMESPACE
