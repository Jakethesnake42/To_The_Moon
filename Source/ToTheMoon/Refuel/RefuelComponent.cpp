// Copyright Epic Games, Inc. All Rights Reserved.

#include "Refuel/RefuelComponent.h"
#include "Refuel/FuelPumpControls.h"
#include "Refuel/FuelPumpStation.h"
#include "Refuel/RefuelBridge.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Arrival/ArrivalTypes.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Cargo/CargoCrateBridge.h"
#include "Company/CompanyComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Preflight/FuelPortSocket.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/ShipMotionBridge.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonPlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogRefuel);

#define LOCTEXT_NAMESPACE "RefuelComponent"

namespace TTMRefuelCompHelpers
{
	/** Ticks the open waits for the exterior to become Depot before opening anyway. */
	constexpr int32 RefuelOpenMaxRetries = 10;

	/** Under this many litres counts as nothing (pumped, short). */
	constexpr float RefuelLitreEpsilon = 0.5f;

	const TCHAR* RefuelGrabRefusalNotOpen = TEXT("[Depot] The pump opens once you sign for your delivery.");
	const TCHAR* RefuelGrabRefusalClosed = TEXT("[Depot] The pump is closed: you've signed off this refuel.");

	FString RefuelPhaseName(EMissionPhase Phase)
	{
		return UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString();
	}

	FString RefuelPlayerName(const APlayerController* User)
	{
		return (User && User->PlayerState) ? User->PlayerState->GetPlayerName() : FString(TEXT("someone"));
	}

	FString RefuelClock(float Seconds)
	{
		const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	/** Server: a [Depot] notice on every player's screen. */
	void RefuelTellEveryone(const UObject* WorldContextObject, const FString& Message)
	{
		const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		if (!World)
		{
			return;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				PC->ClientMessage(Message);
			}
		}
	}

	/** Any side: the first crew member outside the ship (the whole-ship volume), or "" (also when it can't tell). */
	FString RefuelFirstCrewOutside(const UObject* WorldContextObject)
	{
		const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		if (!GameState)
		{
			return FString();
		}
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
			if (!Pawn)
			{
				continue;
			}
			bool bKnown = false;
			const bool bInside = ULaunchSequenceComponent::IsCrewPointInsideShip(WorldContextObject, Pawn->GetActorLocation(), bKnown);
			if (!bKnown)
			{
				return FString();
			}
			if (!bInside)
			{
				return PlayerState->GetPlayerName();
			}
		}
		return FString();
	}
}

URefuelComponent::URefuelComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

URefuelComponent* URefuelComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<URefuelComponent>() : nullptr;
}

void URefuelComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(URefuelComponent, RefuelState);
}

void URefuelComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
	if (!Director)
	{
		UE_LOG(LogRefuel, Error, TEXT("Refuel: no mission director on %s; the refuel will never open."), *GetNameSafe(GetOwner()));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &URefuelComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &URefuelComponent::HandlePhaseChanged);
}

void URefuelComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimerHandle);
		World->GetTimerManager().ClearTimer(OpenRetryHandle);
	}

	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &URefuelComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &URefuelComponent::HandlePhaseChanged);
	}

	Super::EndPlay(EndPlayReason);
}

bool URefuelComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void URefuelComponent::OnRep_RefuelState()
{
	OnRefuelStateChanged.Broadcast();
}

double URefuelComponent::GetNow() const
{
	return UPreflightChecklistComponent::GetServerWorldSeconds(this);
}

void URefuelComponent::MarkStateChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnRefuelStateChanged.Broadcast();
}

bool URefuelComponent::IsPastRefuel(EMissionPhase Phase) const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Phase == EMissionPhase::None || Phase == EMissionPhase::Complete)
	{
		return false;
	}
	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	const int32 RefuelIndex = Phases.IndexOfByPredicate([](const FMissionPhaseEntry& Entry) { return Entry.Phase == EMissionPhase::Refuel; });
	const int32 PhaseIndex = Phases.IndexOfByPredicate([Phase](const FMissionPhaseEntry& Entry) { return Entry.Phase == Phase; });
	return RefuelIndex != INDEX_NONE && PhaseIndex != INDEX_NONE && PhaseIndex > RefuelIndex;
}

void URefuelComponent::ReadTemplate()
{
	// Server only: the templates live on the GameMode (clients read the replicated state)
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults((GameMode && Director) ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr);
	CachedTuning = Template ? Template->RefuelTuning : FRefuelTuning();
	CachedPrices = Template ? Template->FuelPrices : FFuelPrices();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission events, open, close, reset

void URefuelComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (HasServerAuthority())
	{
		ResetRefuel(TEXT("MissionStart"));
	}
}

void URefuelComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	// Leaving Refuel by any route (own flag, never OldPhase: Docs/Gotchas.md). Stage 13: the pump opens with Shore Leave
	// and stays open into Refuel; departing from Shore Leave closes it like a jump past Refuel. Stage 14b: the same for
	// the Turnaround (shore leave inside Cargo Unload).
	const UMissionDirectorComponent* PhaseDirector = UMissionDirectorComponent::Get(this);
	const bool bShoreWindow = PhaseDirector && PhaseDirector->IsShoreLeaveWindow();
	if (RefuelState.bOpen && NewPhase != EMissionPhase::Refuel && !bShoreWindow)
	{
		const FString How = !PendingDepartHow.IsEmpty() ? PendingDepartHow
			: FString::Printf(TEXT("left Refuel for %s"), *TTMRefuelCompHelpers::RefuelPhaseName(NewPhase));
		CloseRefuel(How, true);
	}
	PendingDepartHow.Reset();

	// Stage 13: on runs with a Refuel phase, the depot pump opens when Shore Leave starts (refuel during free time);
	// stage 14b: when the Turnaround starts
	const bool bShoreLeaveOpens = bShoreWindow
		&& PhaseDirector->GetActivePhases().ContainsByPredicate([](const FMissionPhaseEntry& Entry) { return Entry.Phase == EMissionPhase::Refuel; });
	if (NewPhase == EMissionPhase::Refuel || bShoreLeaveOpens)
	{
		if (RefuelState.bClosed)
		{
			UE_LOG(LogRefuel, Log, TEXT("Back in Refuel: the refuel is already closed this mission (no reopen, no second bill)."));
		}
		else if (!RefuelState.bOpen)
		{
			OpenRetries = 0;
			TryOpenRefuel();
		}
	}
	else if (!RefuelState.bOpen && !RefuelState.bClosed && IsPastRefuel(NewPhase))
	{
		// Got past Refuel without opening it (a debug jump): nothing pumped, the whole shortfall is billed
		CloseRefuel(FString::Printf(TEXT("skipped Refuel (%s)"), *TTMRefuelCompHelpers::RefuelPhaseName(NewPhase)), false);
	}
}

void URefuelComponent::TryOpenRefuel()
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase OpenPhase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	if ((OpenPhase != EMissionPhase::Refuel && !(Director && Director->IsShoreLeaveWindow())) || RefuelState.bOpen || RefuelState.bClosed)
	{
		return;
	}

	// The launch sequence's listener may run after ours, or dock next tick (debug jump): wait for the depot exterior
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	if ((!Launch || !Launch->IsExteriorDepot()) && OpenRetries < TTMRefuelCompHelpers::RefuelOpenMaxRetries)
	{
		++OpenRetries;
		if (UWorld* World = GetWorld())
		{
			OpenRetryHandle = World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &URefuelComponent::TryOpenRefuel));
		}
		return;
	}

	if (!Launch || !Launch->IsExteriorDepot())
	{
		UE_LOG(LogRefuel, Warning, TEXT("Refuel opens without the depot exterior (exterior: %s)."),
			Launch ? *ULaunchSequenceComponent::GetExteriorName(Launch->GetExterior()) : TEXT("no launch sequence"));
	}
	OpenRefuel();
}

void URefuelComponent::OpenRefuel()
{
	ReadTemplate();

	const bool bWasHolstered = RefuelState.bNozzleHolstered;
	RefuelState = FRefuelState();
	RefuelState.bNozzleHolstered = bWasHolstered;
	RefuelState.bOpen = true;
	RefuelState.TankCapacityLitres = FMath::Max(1.0f, CachedTuning.TankLitres);
	RefuelState.TankLitres = RefuelState.TankCapacityLitres * FMath::Clamp(CachedTuning.ArrivalFuelPercent, 0.0f, 100.0f) / 100.0f;
	RefuelState.ArrivalLitres = RefuelState.TankLitres;
	RefuelState.DepartReadyHoldSeconds = CachedTuning.DepartReadyHoldSeconds;
	RefuelState.DepartNotReadyHoldSeconds = CachedTuning.DepartNotReadyHoldSeconds;

	SpillEvents.Reset();
	PortConeSeconds = 0.0f;
	HolsterConeSeconds = 0.0f;
	bPortConeArmed = true;
	bHolsterConeArmed = false;
	FlowSecondsSinceSurge = 0.0f;
	NextSurgeAfterFlowSeconds = CachedTuning.FirstSurgeDelaySeconds;
	LastFlowRate = 0.0f;
	SurgeWarningFlowRate = 0.0f;

	AFuelPumpStation* Station = AFuelPumpStation::FindStation(this);
	AActor* Nozzle = Station ? Station->GetDepotNozzle() : nullptr;
	AFuelPortSocket* Port = Station ? Station->GetFuelPort() : nullptr;

	// The home nozzle still plugged in (a debug jump skipped the rip): it can't share the port
	if (Port && Port->IsPlugged())
	{
		AToTheMoonPlayerController::ServerEndAllUsesOn(Port, TEXT("the refuel took over the fuel port"));
		Port->ForgetHomeNozzleAtDepot(TEXT("refuel opened"));
	}

	if (Nozzle)
	{
		if (BoundNozzle.Get() != Nozzle)
		{
			BoundNozzle = Nozzle;
			TWeakObjectPtr<URefuelComponent> WeakThis(this);
			TTMRefuelBridge::BindGrabbedFromSecured(Nozzle, this, [WeakThis](APawn* Grabber)
			{
				if (URefuelComponent* Refuel = WeakThis.Get())
				{
					Refuel->HandleNozzleGrabbedFromLock(Grabber);
				}
			});
		}
		Station->SetNozzleGrabRule(true, FString());
		if (!TTMRefuelBridge::HasGrabReleasesLock())
		{
			UE_LOG(LogRefuel, Warning, TEXT("Refuel: no grab-releases-lock in this build: the holstered nozzle can't be taken by hand (use NozzleToPort)."));
		}
	}
	else
	{
		UE_LOG(LogRefuel, Warning, TEXT("Refuel opened with %s: nothing can be seated (place BP_FuelPumpStation and BP_DepotNozzle)."),
			!Station ? TEXT("no AFuelPumpStation") : TEXT("no depot nozzle"));
	}
	if (!Port)
	{
		UE_LOG(LogRefuel, Warning, TEXT("Refuel opened with no AFuelPortSocket: nothing can be seated."));
	}
	// R3: the Long-Reach hose (the depot hands it over at the open; a change of ownership mid-refuel waits for the next)
	if (Station)
	{
		ApplyHoseLengthAtOpen(Station->GetHoseTether());
	}

	if (UWorld* World = GetWorld())
	{
		LastTickTime = GetNow();
		World->GetTimerManager().SetTimer(TickTimerHandle, this, &URefuelComponent::RefuelTick, FMath::Max(0.02f, CachedTuning.FlowTickSeconds), true);
	}

	UE_LOG(LogRefuel, Log, TEXT("Refuel open: tank %.0f of %.0f L (%.0f%%), flow %.0f / %.0f L/s, first surge after %.1f s of flow (%s)."),
		RefuelState.TankLitres, RefuelState.TankCapacityLitres, RefuelState.GetTankPercent(), CachedTuning.FullFlowLitresPerSecond,
		CachedTuning.ClippedFlowLitresPerSecond, NextSurgeAfterFlowSeconds, *TTMRefuelBridge::DescribeApis());
	MarkStateChanged();
}

void URefuelComponent::CloseRefuel(const FString& How, bool bWasOpen)
{
	if (RefuelState.bClosed)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimerHandle);
		World->GetTimerManager().ClearTimer(OpenRetryHandle);
	}

	// Holds first (the port's brace mode reads the seat), then the state
	EndAllRefuelHolds(FString::Printf(TEXT("the refuel closed (%s)"), *How));

	if (!bWasOpen)
	{
		// Skipped: the ship leaves with what it arrived with
		ReadTemplate();
		RefuelState.TankCapacityLitres = FMath::Max(1.0f, CachedTuning.TankLitres);
		RefuelState.TankLitres = RefuelState.TankCapacityLitres * FMath::Clamp(CachedTuning.ArrivalFuelPercent, 0.0f, 100.0f) / 100.0f;
		RefuelState.ArrivalLitres = RefuelState.TankLitres;
		RefuelState.PumpedLitres = 0.0f;
	}

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	AFuelPumpStation* Station = AFuelPumpStation::FindStation(this);
	const FFuelPrices& Prices = CachedPrices;
	const UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
	const FText DepotName = Arrival ? FText::FromString(Arrival->GetDestinationName()) : LOCTEXT("DepotFallbackName", "the depot");

	const auto Bill = [Director](const FText& Reason, int32 Amount)
	{
		if (Director && Amount > 0)
		{
			Director->RecordFee(EMissionPhase::Refuel, Reason, Amount, EMissionFeeCategory::Fuel);
		}
	};

	// Fuel bought at the pump
	const int32 PumpedWhole = FMath::RoundToInt(RefuelState.PumpedLitres);
	if (RefuelState.PumpedLitres >= TTMRefuelCompHelpers::RefuelLitreEpsilon)
	{
		Bill(FText::Format(LOCTEXT("FeeFuel", "Fuel: {0} L at {1}"), FText::AsNumber(PumpedWhole), DepotName),
			FMath::RoundToInt(RefuelState.PumpedLitres * Prices.DepotFuelPricePerLitre));
	}

	// One line per pop-out
	for (const float Spilled : SpillEvents)
	{
		Bill(FText::Format(LOCTEXT("FeeSpill", "Fuel spill: {0} L"), FText::AsNumber(FMath::RoundToInt(Spilled))),
			FMath::RoundToInt(Spilled * Prices.DepotFuelPricePerLitre) + Prices.SpillCleaningFee);
	}

	// Leaving short: the rest by tanker on the way home
	const float Shortfall = FMath::Max(0.0f, RefuelState.TankCapacityLitres - RefuelState.TankLitres);
	// Stage 17 V4 (Data/Milestone5_Vitals.csv TotalLoss.EmergencyTopUp): no top-up on a TOTAL LOSS, anywhere (the tow
	// "and yard repairs" brings her home fuelled)
	const bool bCrewLostNoTopUp = Director && Director->IsCrewLost();
	if (bCrewLostNoTopUp && Shortfall >= TTMRefuelCompHelpers::RefuelLitreEpsilon)
	{
		UE_LOG(LogRefuel, Log, TEXT("Refuel: crew lost: no emergency top-up (%.0f L short)."), Shortfall);
	}
	if (!bCrewLostNoTopUp && Shortfall >= TTMRefuelCompHelpers::RefuelLitreEpsilon)
	{
		Bill(FText::Format(LOCTEXT("FeeTopUp", "Emergency top-up on the way home: {0} L + tanker call-out"), FText::AsNumber(FMath::RoundToInt(Shortfall))),
			FMath::RoundToInt(Shortfall * Prices.EmergencyFuelPricePerLitre) + Prices.EmergencyCallOutFee);
	}

	// The depot nozzle: still in the port (drove off with it), or left lying about
	const bool bDroveOff = RefuelState.SeatedNozzle != nullptr;
	const bool bLeftOut = bWasOpen && !bDroveOff && !RefuelState.bNozzleHolstered;
	if (bDroveOff)
	{
		Bill(LOCTEXT("FeeDroveOff", "Drove off with the depot's fuel hose (depot bill)"), Prices.DroveOffWithHoseFee);
		RefuelState.bDroveOffWithHose = true;
		if (Station)
		{
			Station->PlayDroveOffJolt(CachedTuning.DroveOffCameraJolt);
		}
		TTMRefuelCompHelpers::RefuelTellEveryone(this, FString::Printf(TEXT("[Depot] You drove off with the depot's fuel hose still plugged in (fee %d)."), Prices.DroveOffWithHoseFee));
	}
	else if (bLeftOut)
	{
		Bill(LOCTEXT("FeeHoseLeftOut", "Hose left out (depot tidy-up)"), Prices.HoseLeftOutFee);
	}
	RefuelState.SeatedNozzle = nullptr;
	ClearBracers();

	// The depot crew reels the hose in and locks the nozzle in the holster (no loose prop while the results show)
	if (Station && (bDroveOff || !RefuelState.bNozzleHolstered))
	{
		HolsterNozzle(bDroveOff ? TEXT("ripped out at departure, reeled in by the depot crew") : TEXT("tidied away by the depot crew"));
	}
	if (Station)
	{
		Station->SetNozzleGrabRule(false, TTMRefuelCompHelpers::RefuelGrabRefusalClosed);
	}

	// Crew left on the berth
	TArray<FString> Shuttled;
	if (bWasOpen)
	{
		if (ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this))
		{
			Shuttled = Launch->ShuttleCrewAboardAtDepot(EMissionPhase::Refuel);
		}
	}

	RefuelState.bOpen = false;
	RefuelState.bClosed = true;
	RefuelState.ClosedHow = How;
	RefuelState.FlowLitresPerSecond = 0.0f;
	RefuelState.bPumpOn = false;
	RefuelState.bHandleHeld = false;
	RefuelState.SurgeState = ERefuelSurgeState::None;
	RefuelState.SurgeStateServerTime = GetNow();

	UE_LOG(LogRefuel, Log, TEXT("Refuel closed (%s): tank %.0f%% (arrived %.0f%%), %d L pumped, %d pop-out(s) %.0f L spilled, %d of %d surges braced, short %.0f L%s%s%s."),
		*How, RefuelState.GetTankPercent(), RefuelState.GetArrivalPercent(), PumpedWhole, RefuelState.PopOuts, RefuelState.SpilledLitres,
		RefuelState.SurgesBraced, RefuelState.Surges, Shortfall, bDroveOff ? TEXT(", DROVE OFF WITH THE HOSE") : TEXT(""),
		bLeftOut ? TEXT(", hose left out") : TEXT(""),
		Shuttled.Num() > 0 ? *FString::Printf(TEXT(", shuttled: %s"), *FString::Join(Shuttled, TEXT(", "))) : TEXT(""));
	MarkStateChanged();
}

void URefuelComponent::ResetRefuel(const TCHAR* Why)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimerHandle);
		World->GetTimerManager().ClearTimer(OpenRetryHandle);
	}

	EndAllRefuelHolds(FString::Printf(TEXT("refuel reset (%s)"), Why));

	RefuelState = FRefuelState();
	RefuelState.bNozzleHolstered = true;
	SpillEvents.Reset();
	PortConeSeconds = 0.0f;
	HolsterConeSeconds = 0.0f;
	bPortConeArmed = true;
	bHolsterConeArmed = false;
	FlowSecondsSinceSurge = 0.0f;
	NextSurgeAfterFlowSeconds = 0.0f;
	LastFlowRate = 0.0f;
	SurgeWarningFlowRate = 0.0f;
	OpenRetries = 0;
	PendingDepartHow.Reset();

	// The cargo manifest's reset may move the nozzle (a cargo item) this frame: the station holsters it next tick
	if (AFuelPumpStation* Station = AFuelPumpStation::FindStation(this))
	{
		Station->SetNozzleGrabRule(false, TTMRefuelCompHelpers::RefuelGrabRefusalNotOpen);
		Station->HolsterNozzleNextTick(Why);
	}

	UE_LOG(LogRefuel, Log, TEXT("Refuel reset (%s): pump off, clip off, nozzle to the holster."), Why);
	MarkStateChanged();
}

void URefuelComponent::EndAllRefuelHolds(const FString& Why) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AFuelPumpHandle> It(World); It; ++It)
	{
		AToTheMoonPlayerController::ServerEndAllUsesOn(*It, Why);
	}
	for (TActorIterator<AFuelPumpClip> It(World); It; ++It)
	{
		AToTheMoonPlayerController::ServerEndAllUsesOn(*It, Why);
	}
	for (TActorIterator<AFuelPortSocket> It(World); It; ++It)
	{
		AToTheMoonPlayerController::ServerEndAllUsesOn(*It, Why);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: 10 Hz while open

void URefuelComponent::RefuelTick()
{
	if (!RefuelState.bOpen)
	{
		return;
	}

	const double Now = GetNow();
	const float DeltaSeconds = static_cast<float>(FMath::Clamp(Now - LastTickTime, 0.0, 0.5));
	LastTickTime = Now;

	// Bracers who left the game
	if (PruneBracers() > 0)
	{
		MarkStateChanged();
	}

	UpdateSeatChecks(DeltaSeconds);
	UpdateFlow(DeltaSeconds);
	UpdateSurges(DeltaSeconds);
}

void URefuelComponent::UpdateSeatChecks(float DeltaSeconds)
{
	AFuelPumpStation* Station = AFuelPumpStation::FindStation(this);
	AActor* Nozzle = Station ? Station->GetDepotNozzle() : nullptr;
	AFuelPortSocket* Port = Station ? Station->GetFuelPort() : nullptr;
	if (!Nozzle)
	{
		return;
	}

	// The locks tell what grabs did (the safety net under OnGrabbedFromSecured)
	if (RefuelState.SeatedNozzle && !TTMShipMotionBridge::IsPropSecured(Nozzle))
	{
		UnseatNozzle(false, TEXT("pulled out (no longer locked)"));
	}
	if (RefuelState.bNozzleHolstered && !TTMShipMotionBridge::IsPropSecured(Nozzle))
	{
		RefuelState.bNozzleHolstered = false;
		bHolsterConeArmed = false;
		UE_LOG(LogRefuel, Log, TEXT("Depot nozzle out of the holster."));
		MarkStateChanged();
	}

	if (RefuelState.SeatedNozzle || RefuelState.bNozzleHolstered)
	{
		PortConeSeconds = 0.0f;
		HolsterConeSeconds = 0.0f;
		return;
	}

	// A nozzle just pulled out is still in the cone: it seats again only after it has left it once
	float TipDistance = 0.0f;
	float Angle = 0.0f;
	const bool bInPortCone = Port && Station->IsInSeatCone(Nozzle, Port->GetDepotSeatTransform(Station->GetSpoutTipLocal()), TipDistance, Angle);
	float HolsterTipDistance = 0.0f;
	float HolsterAngle = 0.0f;
	const bool bInHolsterCone = Station->IsInSeatCone(Nozzle, Station->GetHolsterTransform(), HolsterTipDistance, HolsterAngle);
	bPortConeArmed |= !bInPortCone;
	bHolsterConeArmed |= !bInHolsterCone;

	// Only a nozzle in someone's hands seats (a thrown one doesn't, Must)
	if (!TTMCargoCrateBridge::IsCrateHeld(Nozzle))
	{
		PortConeSeconds = 0.0f;
		HolsterConeSeconds = 0.0f;
		return;
	}

	if (bInPortCone && bPortConeArmed)
	{
		PortConeSeconds += DeltaSeconds;
		if (PortConeSeconds >= Station->GetSeatHoldSeconds())
		{
			SeatNozzle(Nozzle, *FString::Printf(TEXT("plugged in by hand (tip %.0f cm, %.0f deg)"), TipDistance, Angle));
			return;
		}
	}
	else
	{
		PortConeSeconds = 0.0f;
	}

	if (bInHolsterCone && bHolsterConeArmed)
	{
		HolsterConeSeconds += DeltaSeconds;
		if (HolsterConeSeconds >= Station->GetSeatHoldSeconds())
		{
			HolsterNozzle(TEXT("hung back on the holster"));
		}
	}
	else
	{
		HolsterConeSeconds = 0.0f;
	}
}

void URefuelComponent::UpdateFlow(float DeltaSeconds)
{
	bool bHandleHeld = false;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AFuelPumpHandle> It(World); It; ++It)
		{
			bHandleHeld |= It->IsHandleHeld();
		}
	}

	const bool bFull = RefuelState.IsTankFull();
	const bool bPumpOn = (bHandleHeld || RefuelState.bClipped) && !bFull;
	const bool bFlowing = bPumpOn && RefuelState.SeatedNozzle != nullptr;
	const float Rate = bFlowing ? (bHandleHeld ? CachedTuning.FullFlowLitresPerSecond : CachedTuning.ClippedFlowLitresPerSecond) : 0.0f;

	const bool bDiscreteChange = bHandleHeld != RefuelState.bHandleHeld || bPumpOn != RefuelState.bPumpOn
		|| (Rate > 0.0f) != (RefuelState.FlowLitresPerSecond > 0.0f) || !FMath::IsNearlyEqual(Rate, RefuelState.FlowLitresPerSecond);
	RefuelState.bHandleHeld = bHandleHeld;
	RefuelState.bPumpOn = bPumpOn;
	RefuelState.FlowLitresPerSecond = Rate;

	if (Rate > 0.0f && DeltaSeconds > 0.0f)
	{
		LastFlowRate = Rate;
		const float Added = FMath::Min(Rate * DeltaSeconds, RefuelState.TankCapacityLitres - RefuelState.TankLitres);
		RefuelState.TankLitres += Added;
		RefuelState.PumpedLitres += Added;
		FlowSecondsSinceSurge += DeltaSeconds;

		if (RefuelState.IsTankFull())
		{
			// Auto shut-off
			RefuelState.TankLitres = RefuelState.TankCapacityLitres;
			RefuelState.FlowLitresPerSecond = 0.0f;
			RefuelState.bPumpOn = false;
			UE_LOG(LogRefuel, Log, TEXT("Tank FULL: the pump shuts off (%.0f L pumped)."), RefuelState.PumpedLitres);
			MarkStateChanged();
			return;
		}
	}

	if (bDiscreteChange)
	{
		MarkStateChanged();
	}
}

void URefuelComponent::UpdateSurges(float DeltaSeconds)
{
	const double Now = GetNow();
	switch (RefuelState.SurgeState)
	{
	case ERefuelSurgeState::None:
		if (RefuelState.FlowLitresPerSecond > 0.0f && FlowSecondsSinceSurge >= NextSurgeAfterFlowSeconds)
		{
			RefuelState.SurgeState = ERefuelSurgeState::Warning;
			RefuelState.SurgeStateServerTime = Now;
			SurgeWarningFlowRate = RefuelState.FlowLitresPerSecond;
			UE_LOG(LogRefuel, Log, TEXT("SURGE warning (%.1f s): %d bracing."), CachedTuning.SurgeWarningSeconds, RefuelState.Bracers.Num());
			MarkStateChanged();
		}
		break;

	case ERefuelSurgeState::Warning:
		if (!RefuelState.SeatedNozzle)
		{
			// Pulled out during the warning: nothing to pop; the pressure is still there when it flows again
			RefuelState.SurgeState = ERefuelSurgeState::None;
			RefuelState.SurgeStateServerTime = Now;
			UE_LOG(LogRefuel, Log, TEXT("Surge warning cancelled: the nozzle came out first."));
			MarkStateChanged();
		}
		else if (Now - RefuelState.SurgeStateServerTime >= CachedTuning.SurgeWarningSeconds)
		{
			// Once warned, the surge comes even if the handle was let go
			ResolveSurge();
		}
		break;

	case ERefuelSurgeState::Surge:
		if (Now - RefuelState.SurgeStateServerTime >= CachedTuning.SurgeShowSeconds)
		{
			RefuelState.SurgeState = ERefuelSurgeState::None;
			RefuelState.SurgeStateServerTime = Now;
			MarkStateChanged();
		}
		break;
	}
}

void URefuelComponent::ApplyHoseLengthAtOpen(USceneComponent* Tether)
{
	if (!Tether)
	{
		return;
	}
	if (AsBuiltHoseLengthCm < 0.0f)
	{
		AsBuiltHoseLengthCm = TTMRefuelBridge::GetHoseLengthCm(Tether);
	}
	const bool bLong = UCompanyComponent::IsOwned(this, TTMUpgrades::LongHose());
	const float Wanted = bLong ? UCompanyComponent::GetUpgradeTuningFor(this).LongHoseLengthCm : AsBuiltHoseLengthCm;
	if (Wanted > 0.0f && !FMath::IsNearlyEqual(TTMRefuelBridge::GetHoseLengthCm(Tether), Wanted, 0.5f))
	{
		const bool bApplied = TTMRefuelBridge::SetHoseLengthCm(Tether, Wanted);
		UE_LOG(LogRefuel, Log, TEXT("Depot hose %.0f m (%s)%s."), Wanted / 100.0f, bLong ? TEXT("Long-Reach Fuel Hose") : TEXT("as built"),
			bApplied ? TEXT("") : TEXT(": NOT applied now (the nozzle is out past it; the next refuel open tries again)"));
	}
}

void URefuelComponent::ResolveSurge()
{
	++RefuelState.Surges;
	PruneBracers();
	// R3: the Long-Reach coupling's spring clamp holds the 1st, 3rd, 5th... unbraced surge of each refuel (read live)
	bool bClampHolds = false;
	if (RefuelState.Bracers.Num() == 0)
	{
		++RefuelState.UnbracedSurges;
		const int32 Every = FMath::Max(1, UCompanyComponent::GetUpgradeTuningFor(this).LongHoseClampEvery);
		bClampHolds = UCompanyComponent::IsOwned(this, TTMUpgrades::LongHose()) && (RefuelState.UnbracedSurges - 1) % Every == 0;
	}
	if (bClampHolds)
	{
		++RefuelState.ClampHolds;
		UE_LOG(LogRefuel, Log, TEXT("Surge %d: nobody bracing, the Long-Reach clamp HOLDS it (unbraced surge %d, clamp hold %d)."),
			RefuelState.Surges, RefuelState.UnbracedSurges, RefuelState.ClampHolds);
	}
	else if (RefuelState.Bracers.Num() > 0)
	{
		++RefuelState.SurgesBraced;
		TArray<FString> Names;
		for (const APlayerState* Bracer : RefuelState.Bracers)
		{
			Names.Add(Bracer ? Bracer->GetPlayerName() : FString(TEXT("?")));
		}
		UE_LOG(LogRefuel, Log, TEXT("Surge %d: BRACED by %s, the nozzle stays."), RefuelState.Surges, *FString::Join(Names, TEXT(", ")));
	}
	else
	{
		// The rate when the warning started (letting go of the handle during the warning doesn't shrink the spray),
		// never under the clipped rate
		const float Spill = FMath::Max(SurgeWarningFlowRate, CachedTuning.ClippedFlowLitresPerSecond) * CachedTuning.PopOutSpraySeconds;
		++RefuelState.PopOuts;
		RefuelState.SpilledLitres += Spill;
		SpillEvents.Add(Spill);
		UE_LOG(LogRefuel, Log, TEXT("Surge %d: nobody bracing, the nozzle POPS OUT (%.0f L spilled)."), RefuelState.Surges, Spill);
		UnseatNozzle(true, TEXT("popped out by a surge"));
	}

	RefuelState.SurgeState = ERefuelSurgeState::Surge;
	RefuelState.SurgeStateServerTime = GetNow();
	FlowSecondsSinceSurge = 0.0f;
	NextSurgeAfterFlowSeconds = FMath::FRandRange(CachedTuning.SurgeIntervalMinSeconds, FMath::Max(CachedTuning.SurgeIntervalMinSeconds, CachedTuning.SurgeIntervalMaxSeconds));
	MarkStateChanged();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: seat, unseat, holster

void URefuelComponent::SeatNozzle(AActor* Nozzle, const TCHAR* Why)
{
	AFuelPumpStation* Station = AFuelPumpStation::FindStation(this);
	AFuelPortSocket* Port = Station ? Station->GetFuelPort() : nullptr;
	if (!Nozzle || !Port || RefuelState.SeatedNozzle)
	{
		return;
	}

	// The port's Use mode changes with the seat: no hold may span it
	AToTheMoonPlayerController::ServerEndAllUsesOn(Port, TEXT("a depot nozzle seated"));
	TTMRefuelBridge::SecureAt(Nozzle, Port->GetDepotSeatTransform(Station->GetSpoutTipLocal()));

	RefuelState.SeatedNozzle = Nozzle;
	RefuelState.bNozzleHolstered = false;
	ClearBracers();
	PortConeSeconds = 0.0f;
	HolsterConeSeconds = 0.0f;
	UE_LOG(LogRefuel, Log, TEXT("Depot nozzle SEATED in %s (%s)."), *Port->GetName(), Why);
	MarkStateChanged();
}

void URefuelComponent::UnseatNozzle(bool bPop, const TCHAR* Why)
{
	AActor* Nozzle = RefuelState.SeatedNozzle;
	if (!Nozzle)
	{
		return;
	}

	AFuelPumpStation* Station = AFuelPumpStation::FindStation(this);
	AFuelPortSocket* Port = Station ? Station->GetFuelPort() : nullptr;
	if (Port)
	{
		AToTheMoonPlayerController::ServerEndAllUsesOn(Port, FString::Printf(TEXT("the depot nozzle came out (%s)"), Why));
	}

	RefuelState.SeatedNozzle = nullptr;
	ClearBracers();
	bPortConeArmed = false;
	if (bPop && Port)
	{
		Port->PopDepotNozzle(Nozzle);
	}
	UE_LOG(LogRefuel, Log, TEXT("Depot nozzle out of the port (%s)."), Why);
	UpdateFlow(0.0f);
	MarkStateChanged();
}

void URefuelComponent::HolsterNozzle(const TCHAR* Why)
{
	AFuelPumpStation* Station = AFuelPumpStation::FindStation(this);
	if (!Station || !Station->GetDepotNozzle())
	{
		return;
	}

	Station->HolsterNozzleNow(Why);
	RefuelState.bNozzleHolstered = true;
	HolsterConeSeconds = 0.0f;
	MarkStateChanged();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: calls from the placed actors

void URefuelComponent::NotifyPumpInputsChanged()
{
	if (HasServerAuthority() && RefuelState.bOpen)
	{
		UpdateFlow(0.0f);
	}
}

bool URefuelComponent::ToggleClip(APlayerController* User)
{
	if (!HasServerAuthority() || !RefuelState.bOpen)
	{
		return RefuelState.bClipped;
	}

	RefuelState.bClipped = !RefuelState.bClipped;
	UE_LOG(LogRefuel, Log, TEXT("Handle %s by %s."), RefuelState.bClipped ? TEXT("CLIPPED on") : TEXT("unclipped"), *TTMRefuelCompHelpers::RefuelPlayerName(User));
	UpdateFlow(0.0f);
	MarkStateChanged();
	return RefuelState.bClipped;
}

void URefuelComponent::AddBracer(APlayerController* User)
{
	APlayerState* PlayerState = User ? User->PlayerState.Get() : nullptr;
	if (!HasServerAuthority() || !IsValid(PlayerState) || !RefuelState.SeatedNozzle)
	{
		return;
	}
	BracerControllers.Add(User, PlayerState);
	if (!RefuelState.Bracers.Contains(PlayerState))
	{
		RefuelState.Bracers.Add(PlayerState);
		UE_LOG(LogRefuel, Log, TEXT("%s braces the nozzle (%d bracing)."), *PlayerState->GetPlayerName(), RefuelState.Bracers.Num());
		MarkStateChanged();
	}
}

void URefuelComponent::RemoveBracer(APlayerController* User)
{
	if (!HasServerAuthority() || !User)
	{
		return;
	}

	// By the controller: on a disconnect AController::Destroyed clears the PlayerState before the hold ends
	APlayerState* PlayerState = User->PlayerState.Get();
	if (const TWeakObjectPtr<APlayerState>* Recorded = BracerControllers.Find(User))
	{
		PlayerState = Recorded->Get(true);
	}
	BracerControllers.Remove(User);

	const int32 Removed = PlayerState ? RefuelState.Bracers.Remove(PlayerState) : 0;
	const int32 Pruned = PruneBracers();
	if (Removed > 0 || Pruned > 0)
	{
		UE_LOG(LogRefuel, Log, TEXT("%s stops bracing (%d bracing)."), *TTMRefuelCompHelpers::RefuelPlayerName(User), RefuelState.Bracers.Num());
		MarkStateChanged();
	}
}

int32 URefuelComponent::PruneBracers()
{
	// A destroyed PlayerState stays non-null until GC: test validity, not null
	for (auto It = BracerControllers.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	return RefuelState.Bracers.RemoveAll([](const TObjectPtr<APlayerState>& Bracer) { return !IsValid(Bracer); });
}

void URefuelComponent::ClearBracers()
{
	RefuelState.Bracers.Reset();
	BracerControllers.Reset();
}

void URefuelComponent::HandleNozzleGrabbedFromLock(APawn* Grabber)
{
	if (!HasServerAuthority())
	{
		return;
	}

	const APlayerState* PlayerState = Grabber ? Grabber->GetPlayerState() : nullptr;
	const FString Who = PlayerState ? PlayerState->GetPlayerName() : GetNameSafe(Grabber);
	if (RefuelState.SeatedNozzle)
	{
		UnseatNozzle(false, *FString::Printf(TEXT("pulled out by %s"), *Who));
	}
	else if (RefuelState.bNozzleHolstered)
	{
		RefuelState.bNozzleHolstered = false;
		bHolsterConeArmed = false;
		UE_LOG(LogRefuel, Log, TEXT("Depot nozzle taken from the holster by %s."), *Who);
		MarkStateChanged();
	}
}

AActor* URefuelComponent::GetUseRedirect(const AActor* HitActor)
{
	if (!HitActor)
	{
		return nullptr;
	}
	const URefuelComponent* Refuel = Get(HitActor);
	if (!Refuel || !Refuel->RefuelState.bOpen || Refuel->RefuelState.SeatedNozzle != HitActor)
	{
		return nullptr;
	}
	const AFuelPumpStation* Station = AFuelPumpStation::FindStation(HitActor);
	return Station ? Station->GetFuelPort() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Departure

float URefuelComponent::GetDepartHoldSeconds(const UObject* WorldContextObject, FText& OutNotReadyReason)
{
	OutNotReadyReason = FText::GetEmpty();
	const URefuelComponent* Refuel = Get(WorldContextObject);
	const FRefuelState State = Refuel ? Refuel->RefuelState : FRefuelState();

	// Stage 14b (rule 6): from the Turnaround the reasons go crew outside, passengers ashore, delivery not signed, tank,
	// hose (the halves first: they cost the most)
	const UMissionDirectorComponent* ReasonDirector = UMissionDirectorComponent::Get(WorldContextObject);
	if (ReasonDirector && ReasonDirector->IsTurnaround())
	{
		const FString TurnOutside = TTMRefuelCompHelpers::RefuelFirstCrewOutside(WorldContextObject);
		const FString TurnAshore = UShoreLeaveComponent::GetFirstPassengerAshoreName(WorldContextObject);
		const UCargoDeliveryComponent* TurnDelivery = UCargoDeliveryComponent::Get(WorldContextObject);
		if (!TurnOutside.IsEmpty())
		{
			OutNotReadyReason = FText::Format(LOCTEXT("NotReadyCrew", "Depart with {0} outside"), FText::FromString(TurnOutside));
		}
		else if (!TurnAshore.IsEmpty())
		{
			OutNotReadyReason = FText::Format(LOCTEXT("NotReadyAshore", "Depart with {0} ashore"), FText::FromString(TurnAshore));
		}
		else if (TurnDelivery && !TurnDelivery->GetReceipt().bFrozen)
		{
			OutNotReadyReason = LOCTEXT("NotReadyUnsigned", "Depart with the delivery not signed");
		}
		else if (State.TankCapacityLitres > 0.0f && !State.IsTankFull())
		{
			OutNotReadyReason = FText::Format(LOCTEXT("NotReadyTank", "Depart with the tank at {0}%"), FText::AsNumber(FMath::FloorToInt(State.GetTankPercent())));
		}
		else if (State.SeatedNozzle)
		{
			OutNotReadyReason = LOCTEXT("NotReadyHose", "Depart with the hose plugged in");
		}
		return OutNotReadyReason.IsEmpty() ? State.DepartReadyHoldSeconds : State.DepartNotReadyHoldSeconds;
	}

	// The first reason, in the plan's order: fuel, hose, crew
	if (State.TankCapacityLitres > 0.0f && !State.IsTankFull())
	{
		OutNotReadyReason = FText::Format(LOCTEXT("NotReadyTank", "Depart with the tank at {0}%"), FText::AsNumber(FMath::FloorToInt(State.GetTankPercent())));
	}
	else if (State.SeatedNozzle)
	{
		OutNotReadyReason = LOCTEXT("NotReadyHose", "Depart with the hose plugged in");
	}
	else
	{
		const FString Outside = TTMRefuelCompHelpers::RefuelFirstCrewOutside(WorldContextObject);
		const FString Ashore = Outside.IsEmpty() ? UShoreLeaveComponent::GetFirstPassengerAshoreName(WorldContextObject) : FString();
		if (!Outside.IsEmpty())
		{
			OutNotReadyReason = FText::Format(LOCTEXT("NotReadyCrew", "Depart with {0} outside"), FText::FromString(Outside));
		}
		else if (!Ashore.IsEmpty())
		{
			// Stage 13: a passenger still ashore (the tug fetches them for a fee)
			OutNotReadyReason = FText::Format(LOCTEXT("NotReadyAshore", "Depart with {0} ashore"), FText::FromString(Ashore));
		}
	}

	return OutNotReadyReason.IsEmpty() ? State.DepartReadyHoldSeconds : State.DepartNotReadyHoldSeconds;
}

bool URefuelComponent::TryDepart(APlayerController* User, const UObject* WorldContextObject, const TCHAR* Source, FString& OutMessage)
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	URefuelComponent* Refuel = Get(WorldContextObject);
	if (!Director || !Refuel || !Director->GetOwner() || !Director->GetOwner()->HasAuthority())
	{
		OutMessage = TEXT("[Mission] Depart refused: no mission director or refuel.");
		return false;
	}

	// Re-checked at the end of the hold: a second player finishing in the same moment finds the phase over. Stage 13:
	// the ship departs from Shore Leave too (a jump to Payout; anyone still ashore is fetched by the tug).
	// Stage 14b: and from the Turnaround (rule 6), a jump to Payout like a Shore Leave depart
	const EMissionPhase DepartPhase = Director->GetCurrentPhase();
	const bool bFromShoreWindow = Director->IsShoreLeaveWindow();
	if (!Director->IsMissionActive() || (DepartPhase != EMissionPhase::Refuel && !bFromShoreWindow))
	{
		OutMessage = FString::Printf(TEXT("[Mission] Depart refused: the ship departs during Shore Leave, the Turnaround or Refuel (phase: %s)."),
			*Director->GetPhaseNameForRun(Director->GetCurrentPhase()).ToString());
		UE_LOG(LogRefuel, Log, TEXT("%s (%s, requested by %s)"), *OutMessage, Source, *TTMRefuelCompHelpers::RefuelPlayerName(User));
		return false;
	}

	FText NotReady;
	GetDepartHoldSeconds(WorldContextObject, NotReady);
	const FString Who = TTMRefuelCompHelpers::RefuelPlayerName(User);
	UE_LOG(LogRefuel, Log, TEXT("Depart (%s) by %s: %s."), Source, *Who, NotReady.IsEmpty() ? TEXT("ready") : *NotReady.ToString());

	// The close (on the phase change) bills fuel, hose and crew
	Refuel->PendingDepartHow = FString::Printf(TEXT("departed by %s (%s)"), *Who, Source);
	const bool bAdvanced = bFromShoreWindow ? Director->JumpToPhase(EMissionPhase::Payout) : Director->AdvancePhase();
	Refuel->PendingDepartHow.Reset();
	OutMessage = bAdvanced ? FString::Printf(TEXT("[Depot] Departed (%s)."), NotReady.IsEmpty() ? TEXT("all ready") : *NotReady.ToString())
		: FString(TEXT("[Mission] Depart refused: the phase did not advance."));
	return bAdvanced;
}

// ---------------------------------------------------------------------------------------------------------------
// HUD and debug

FString URefuelComponent::BuildRefuelLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	OutColor = FLinearColor::White;
	const URefuelComponent* Refuel = Get(WorldContextObject);
	if (!Refuel || !Refuel->RefuelState.bOpen)
	{
		return FString();
	}
	const FRefuelState& State = Refuel->RefuelState;

	FString Tank;
	if (State.IsTankFull())
	{
		Tank = TEXT("Tank FULL");
		OutColor = FLinearColor(0.3f, 1.0f, 0.4f);
	}
	else
	{
		Tank = FString::Printf(TEXT("Tank %d%%"), FMath::FloorToInt(State.GetTankPercent()));
		if (State.FlowLitresPerSecond > 0.0f)
		{
			Tank += FString::Printf(TEXT(" (+%.0f L/s)"), State.FlowLitresPerSecond);
		}
	}

	const TCHAR* Pump = State.bHandleHeld ? TEXT("HELD") : State.bClipped ? TEXT("CLIPPED") : TEXT("OFF");

	FString Nozzle;
	if (State.SeatedNozzle)
	{
		Nozzle = TEXT("SEATED");
		if (State.Bracers.Num() > 0)
		{
			TArray<FString> Names;
			for (const APlayerState* Bracer : State.Bracers)
			{
				if (IsValid(Bracer))
				{
					Names.Add(Bracer->GetPlayerName());
				}
			}
			if (Names.Num() > 0)
			{
				Nozzle += FString::Printf(TEXT(" (braced: %s)"), *FString::Join(Names, TEXT(", ")));
			}
		}
	}
	else
	{
		Nozzle = State.bNozzleHolstered ? TEXT("holstered") : TEXT("OUT");
	}

	FString Line = FString::Printf(TEXT("Refuel | %s | Pump %s | Nozzle %s"), *Tank, Pump, *Nozzle);

	if (const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject))
	{
		if (Director->GetCurrentPhase() == EMissionPhase::Refuel)
		{
			const float Left = Director->GetTimeLeftSeconds();
			Line += Left > 0.0f ? FString::Printf(TEXT(" | Pump slot %s"), *TTMRefuelCompHelpers::RefuelClock(Left)) : FString(TEXT(" | Pump slot OVERTIME"));
		}
	}

	if (State.SurgeState == ERefuelSurgeState::Warning)
	{
		Line += TEXT(" | SURGE!");
		OutColor = FLinearColor(1.0f, 0.65f, 0.0f);
	}
	else if (State.SurgeState == ERefuelSurgeState::Surge)
	{
		Line += State.SeatedNozzle ? TEXT(" | Braced") : TEXT(" | POPPED!");
	}
	return Line;
}

void URefuelComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	const FRefuelState& State = RefuelState;
	OutLines.Add(FString::Printf(TEXT("Refuel: %s%s"), State.bOpen ? TEXT("OPEN") : State.bClosed ? TEXT("CLOSED") : TEXT("not open"),
		State.bClosed ? *FString::Printf(TEXT(" (%s)"), *State.ClosedHow) : TEXT("")));
	OutLines.Add(FString::Printf(TEXT("  Tank %.0f / %.0f L (%.1f%%), arrived %.0f%%, pumped %.0f L, flow %.0f L/s"),
		State.TankLitres, State.TankCapacityLitres, State.GetTankPercent(), State.GetArrivalPercent(), State.PumpedLitres, State.FlowLitresPerSecond));
	OutLines.Add(FString::Printf(TEXT("  Pump %s | handle %s | clip %s | nozzle %s | bracers %d"),
		State.bPumpOn ? TEXT("ON") : TEXT("off"), State.bHandleHeld ? TEXT("HELD") : TEXT("free"), State.bClipped ? TEXT("ON") : TEXT("off"),
		State.SeatedNozzle ? *FString::Printf(TEXT("SEATED (%s)"), *State.SeatedNozzle->GetName()) : State.bNozzleHolstered ? TEXT("holstered") : TEXT("out"),
		State.Bracers.Num()));
	const TCHAR* SurgeName = State.SurgeState == ERefuelSurgeState::Warning ? TEXT("WARNING") : State.SurgeState == ERefuelSurgeState::Surge ? TEXT("surge") : TEXT("none");
	OutLines.Add(FString::Printf(TEXT("  Surges %d (braced %d, pop-outs %d, clamp held %d of %d unbraced), spilled %.0f L, surge state %s%s"),
		State.Surges, State.SurgesBraced, State.PopOuts, State.ClampHolds, State.UnbracedSurges, State.SpilledLitres, SurgeName,
		State.bDroveOffWithHose ? TEXT(" | DROVE OFF WITH THE HOSE") : TEXT("")));

	FText NotReady;
	const float Hold = GetDepartHoldSeconds(this, NotReady);
	OutLines.Add(FString::Printf(TEXT("  Depart hold %.1f s (%s)"), Hold, NotReady.IsEmpty() ? TEXT("ready") : *NotReady.ToString()));

	if (HasServerAuthority())
	{
		OutLines.Add(FString::Printf(TEXT("  Server: flow %.1f s since the last surge, next warning at %.1f s; %d spill line(s); %s"),
			FlowSecondsSinceSurge, NextSurgeAfterFlowSeconds, SpillEvents.Num(), *TTMRefuelBridge::DescribeApis()));
		const AFuelPumpStation* Station = AFuelPumpStation::FindStation(this);
		const AActor* Nozzle = Station ? Station->GetDepotNozzle() : nullptr;
		OutLines.Add(FString::Printf(TEXT("  Station %s | nozzle %s%s | port %s | hose %.0f of %.0f cm%s"),
			*GetNameSafe(Station), *GetNameSafe(Nozzle), Nozzle && TTMCargoCrateBridge::IsCrateHeld(Nozzle) ? TEXT(" (held)") : TEXT(""),
			Station ? *GetNameSafe(Station->GetFuelPort()) : TEXT("None"),
			Station ? TTMRefuelBridge::GetHoseDistanceCm(Station->GetHoseTether()) : 0.0f,
			Station ? TTMRefuelBridge::GetHoseLengthCm(Station->GetHoseTether()) : 0.0f,
			Station && TTMRefuelBridge::IsHoseTaut(Station->GetHoseTether()) ? TEXT(" TAUT") : TEXT("")));
	}
}

bool URefuelComponent::DebugNozzleToPort(const UObject* WorldContextObject, FString& OutMessage)
{
	URefuelComponent* Refuel = Get(WorldContextObject);
	if (!Refuel || !Refuel->HasServerAuthority())
	{
		OutMessage = TEXT("[Depot] NozzleToPort: no refuel on the server.");
		return false;
	}
	if (!Refuel->RefuelState.bOpen)
	{
		OutMessage = TEXT("[Depot] NozzleToPort: the refuel is not open (MissionJump Refuel first).");
		return false;
	}
	if (Refuel->RefuelState.SeatedNozzle)
	{
		OutMessage = TEXT("[Depot] NozzleToPort: the depot nozzle is already seated.");
		return false;
	}

	AFuelPumpStation* Station = AFuelPumpStation::FindStation(WorldContextObject);
	AActor* Nozzle = Station ? Station->GetDepotNozzle() : nullptr;
	if (!Nozzle || !Station->GetFuelPort())
	{
		OutMessage = TEXT("[Depot] NozzleToPort: no pump station, depot nozzle or fuel port in this level.");
		return false;
	}

	TTMRefuelBridge::TakeOutOfHands(Nozzle);
	Refuel->SeatNozzle(Nozzle, TEXT("NozzleToPort"));
	OutMessage = TEXT("[Depot] Depot nozzle seated in the fuel port.");
	return true;
}

bool URefuelComponent::DebugSetTankPercent(const UObject* WorldContextObject, float Percent, FString& OutMessage)
{
	URefuelComponent* Refuel = Get(WorldContextObject);
	if (!Refuel || !Refuel->HasServerAuthority() || !Refuel->RefuelState.bOpen)
	{
		OutMessage = TEXT("[Depot] RefuelFill: the refuel is not open (MissionJump Refuel first).");
		return false;
	}

	FRefuelState& State = Refuel->RefuelState;
	const float Target = State.TankCapacityLitres * FMath::Clamp(Percent, 0.0f, 100.0f) / 100.0f;
	State.PumpedLitres = FMath::Max(0.0f, State.PumpedLitres + (Target - State.TankLitres));
	State.TankLitres = Target;
	Refuel->UpdateFlow(0.0f);
	Refuel->MarkStateChanged();
	OutMessage = FString::Printf(TEXT("[Depot] Tank set to %.0f%% (%.0f L, billed as %.0f L pumped)."), State.GetTankPercent(), State.TankLitres, State.PumpedLitres);
	return true;
}

bool URefuelComponent::DebugForceSurge(const UObject* WorldContextObject, FString& OutMessage)
{
	URefuelComponent* Refuel = Get(WorldContextObject);
	if (!Refuel || !Refuel->HasServerAuthority() || !Refuel->RefuelState.bOpen)
	{
		OutMessage = TEXT("[Depot] FuelSurge: the refuel is not open (MissionJump Refuel first).");
		return false;
	}
	if (!Refuel->RefuelState.SeatedNozzle)
	{
		OutMessage = TEXT("[Depot] FuelSurge: no nozzle seated (NozzleToPort first).");
		return false;
	}
	if (Refuel->RefuelState.SurgeState == ERefuelSurgeState::Warning)
	{
		OutMessage = TEXT("[Depot] FuelSurge: a surge warning is already running.");
		return false;
	}

	// The spill uses the flow rate now (a forced surge with no flow spills at the clipped rate, the floor)
	Refuel->SurgeWarningFlowRate = FMath::Max(Refuel->RefuelState.FlowLitresPerSecond, Refuel->LastFlowRate);
	Refuel->RefuelState.SurgeState = ERefuelSurgeState::Warning;
	Refuel->RefuelState.SurgeStateServerTime = Refuel->GetNow();
	Refuel->MarkStateChanged();
	OutMessage = FString::Printf(TEXT("[Depot] SURGE warning: %.1f s to brace."), Refuel->CachedTuning.SurgeWarningSeconds);
	return true;
}

#undef LOCTEXT_NAMESPACE
