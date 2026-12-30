// Copyright Epic Games, Inc. All Rights Reserved.

#include "Payout/PayoutComponent.h"
#include "Vitals/CrewSpectate.h"
#include "Vitals/CrewVitalsRecords.h"
#include "Payout/RunResultsWidget.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Docking/DockingControlComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/TicketCheckComponent.h"
#include "EVA/OutsideStateComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Refuel/RefuelComponent.h"
#include "ToTheMoonGameMode.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Misc/ScopeExit.h"

DEFINE_LOG_CATEGORY(LogPayout);

#define LOCTEXT_NAMESPACE "Payout"

namespace TTMPayoutHelpers
{
	/** Fee groups in statement order (Docs/RefuelPayout_Plan.md, Decision 9). */
	const EMissionFeeCategory PayoutCategoryOrder[] =
	{
		EMissionFeeCategory::LateFees,
		EMissionFeeCategory::CargoLosses,
		EMissionFeeCategory::Passengers,
		EMissionFeeCategory::AirlockRecovery,
		EMissionFeeCategory::ShipRepairs,
		EMissionFeeCategory::Consequences,
		EMissionFeeCategory::Crew,
		EMissionFeeCategory::Fuel,
		EMissionFeeCategory::Bonuses,
		EMissionFeeCategory::Other
	};

	/** Gibby's stamp lines (Decision 11 plus a few more). One is picked per mission, the same on every machine. */
	TArray<FText> PayoutGibbyLines(ECrewRating Rating)
	{
		switch (Rating)
		{
		case ECrewRating::Exemplary:
			return {
				LOCTEXT("GibbyExemplary1", "A credit to the company. Please do not ask for a raise."),
				LOCTEXT("GibbyExemplary2", "Gibby is framing this one."),
				LOCTEXT("GibbyExemplary3", "Swell work, crew! Gibby will tell the board it was his idea."),
				LOCTEXT("GibbyExemplary4", "Not a dent in sight. Gibby checked twice, out of suspicion.")
			};
		case ECrewRating::Adequate:
			return {
				LOCTEXT("GibbyAdequate1", "Gibby has seen worse. Recently."),
				LOCTEXT("GibbyAdequate2", "Satisfactory, in the loosest sense of the word."),
				LOCTEXT("GibbyAdequate3", "The customer is mostly happy. Gibby is mostly calm."),
				LOCTEXT("GibbyAdequate4", "Fine work for a Tuesday. It is not Tuesday.")
			};
		case ECrewRating::SeeMe:
			return {
				LOCTEXT("GibbySeeMe1", "Gibby would like a word. Several, actually."),
				LOCTEXT("GibbySeeMe2", "Please report to Gibby's office. Bring a mop."),
				LOCTEXT("GibbySeeMe3", "Gibby has taken this one personally."),
				LOCTEXT("GibbySeeMe4", "Gopher Spacelines thanks you for flying. Please stop.")
			};
		default:
			return {};
		}
	}

	FString PayoutCrateLabel(FName ManifestId, const UCargoCrateType* CrateType)
	{
		const FString TypeName = CrateType ? CrateType->GetDisplayNameOrAssetName().ToString() : FString(TEXT("(no type)"));
		// Stage 14d: the oversize item's pay line, "O-01 Oversize luggage: tuba case"
		if (CrateType && CrateType->bIsOversize)
		{
			return FString::Printf(TEXT("%s Oversize luggage: %s"), *ManifestId.ToString(), *TypeName.ToLower());
		}
		return FString::Printf(TEXT("%s %s"), *ManifestId.ToString(), *TypeName);
	}

	FString PayoutMoney(int32 Amount)
	{
		return UPayoutComponent::FormatMoney(Amount).ToString();
	}

	bool PayoutRunHasPhase(const UMissionDirectorComponent* Director, EMissionPhase Phase)
	{
		return Director && Director->GetActivePhases().ContainsByPredicate([Phase](const FMissionPhaseEntry& Entry) { return Entry.Phase == Phase; });
	}
}

UPayoutComponent::UPayoutComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UPayoutComponent* UPayoutComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UPayoutComponent>() : nullptr;
}

void UPayoutComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPayoutComponent, RunSummary);
}

void UPayoutComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	AActor* Owner = GetOwner();
	UMissionDirectorComponent* Director = Owner ? Owner->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
	if (!Director)
	{
		UE_LOG(LogPayout, Error, TEXT("Payout: no mission director on %s; no run summary will be built."), *GetNameSafe(Owner));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &UPayoutComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &UPayoutComponent::HandlePhaseChanged);
	Director->OnTimerExpired.AddDynamic(this, &UPayoutComponent::HandleTimerExpired);
	Director->OnFeeLedgerChanged.AddDynamic(this, &UPayoutComponent::HandleSourceChanged);

	if (UCargoDeliveryComponent* Delivery = Owner->FindComponentByClass<UCargoDeliveryComponent>())
	{
		Delivery->OnReceiptChanged.AddDynamic(this, &UPayoutComponent::HandleSourceChanged);
	}
	if (URefuelComponent* Refuel = Owner->FindComponentByClass<URefuelComponent>())
	{
		Refuel->OnRefuelStateChanged.AddDynamic(this, &UPayoutComponent::HandleSourceChanged);
	}
	if (UPreflightChecklistComponent* Checklist = Owner->FindComponentByClass<UPreflightChecklistComponent>())
	{
		Checklist->OnChecklistChanged.AddDynamic(this, &UPayoutComponent::HandleSourceChanged);
	}
	if (UAsteroidFieldComponent* Field = Owner->FindComponentByClass<UAsteroidFieldComponent>())
	{
		Field->OnFieldStateChanged.AddDynamic(this, &UPayoutComponent::HandleFieldStateChanged);
		bFieldBound = true;
	}
}

void UPayoutComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Owner = GetOwner())
	{
		if (UMissionDirectorComponent* Director = Owner->FindComponentByClass<UMissionDirectorComponent>())
		{
			Director->OnMissionStarted.RemoveDynamic(this, &UPayoutComponent::HandleMissionStarted);
			Director->OnPhaseChanged.RemoveDynamic(this, &UPayoutComponent::HandlePhaseChanged);
			Director->OnTimerExpired.RemoveDynamic(this, &UPayoutComponent::HandleTimerExpired);
			Director->OnFeeLedgerChanged.RemoveDynamic(this, &UPayoutComponent::HandleSourceChanged);
		}
		if (UCargoDeliveryComponent* Delivery = Owner->FindComponentByClass<UCargoDeliveryComponent>())
		{
			Delivery->OnReceiptChanged.RemoveDynamic(this, &UPayoutComponent::HandleSourceChanged);
		}
		if (URefuelComponent* Refuel = Owner->FindComponentByClass<URefuelComponent>())
		{
			Refuel->OnRefuelStateChanged.RemoveDynamic(this, &UPayoutComponent::HandleSourceChanged);
		}
		if (UPreflightChecklistComponent* Checklist = Owner->FindComponentByClass<UPreflightChecklistComponent>())
		{
			Checklist->OnChecklistChanged.RemoveDynamic(this, &UPayoutComponent::HandleSourceChanged);
		}
		if (bFieldBound)
		{
			if (UAsteroidFieldComponent* Field = Owner->FindComponentByClass<UAsteroidFieldComponent>())
			{
				Field->OnFieldStateChanged.RemoveDynamic(this, &UPayoutComponent::HandleFieldStateChanged);
			}
			bFieldBound = false;
		}
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LateArrivalTimer);
	}

	// Queued next-tick calls are weak lambdas on this component and check MissionSerial; nothing else to clear
	++MissionSerial;

	Super::EndPlay(EndPlayReason);
}

bool UPayoutComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UPayoutComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

const UMissionTemplate* UPayoutComponent::FindCurrentTemplate() const
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	return (GameMode && Director) ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: events

void UPayoutComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}

	// Per-mission reset (Docs/Gotchas.md: reset here, never on "entered Boarding")
	++MissionSerial;
	RunStartServerTime = GetServerNow();
	bLaunchSlotExpired = false;
	SourceWaitStartTime = -1.0;
	bGaveUpWaiting = false;
	bProcessQueued = false;
	bRunCompletedFired = false;
	bNextRunQueued = false;
	GibbyLineSeed = FMath::Rand();
	FieldLegsThisRun = 0;
	LightFieldLegsThisRun = 0;
	LastFieldLegStart = -1.0;
	bLateArrivalCharged = false;
	LegBehindAtArrival = 0.0;
	CrewFeeLines.Reset();
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LateArrivalTimer);
	}

	const bool bHadSummary = RunSummary.bBuilt;
	RunSummary = FRunSummary();
	if (bHadSummary)
	{
		UE_LOG(LogPayout, Log, TEXT("Run summary cleared (new mission)."));
	}
	MarkSummaryChanged();
}

void UPayoutComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	// F7 go-around hook: how far behind the AUTO schedule the leg was when it ended. Measured as Cruise ends (the nav ends
	// Cruise at the leg's end), never at Arrival: the phases between (In-flight Events, Ticket Check) are not the leg and
	// must not count as lateness. Whole seconds, so the 30 Hz step's rounding never makes a clean flight "late".
	if (OldPhase == EMissionPhase::Cruise && NewPhase != EMissionPhase::Cruise)
	{
		const UShipNavComponent* Nav = UShipNavComponent::Get(this);
		const FShipNavLegInfo* Leg = Nav ? &Nav->GetLegInfo() : nullptr;
		LegBehindAtArrival = (Leg && Leg->LegStartServerTime > 0.0 && Leg->LegSeconds > 0.0f)
			? FMath::FloorToDouble(FMath::Max(0.0, GetServerNow() - Leg->LegStartServerTime - Leg->LegSeconds)) : 0.0;
		UE_LOG(LogPayout, Log, TEXT("Leg ended %.0f s behind the AUTO schedule (the go-around hook counts from here)."), LegBehindAtArrival);
	}

	if (NewPhase == EMissionPhase::Payout || NewPhase == EMissionPhase::Complete)
	{
		// Queued, not now: the other listeners of this phase change (the refuel close, the receipt freeze) change the
		// sources in this same frame and queue a rebuild too; one queued process builds the summary once
		QueueProcessNextTick();
	}
}

void UPayoutComponent::HandleTimerExpired(EMissionPhase Phase)
{
	if (!HasServerAuthority() || Phase != EMissionPhase::PreflightChecks)
	{
		return;
	}

	// The launch slot ran out before the key turned: no "By the book" this mission. A jump back into Pre-flight Checks
	// after the snapshot does not count (the launch already happened).
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	if (!Checklist || !Checklist->GetChecklist().bSnapshotTaken)
	{
		bLaunchSlotExpired = true;
		UE_LOG(LogPayout, Log, TEXT("Launch slot ran out: no \"By the book\" bonus this run."));
	}
}

void UPayoutComponent::HandleSourceChanged()
{
	if (!HasServerAuthority() || RunSummary.bFinal)
	{
		return;
	}

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (Director && Director->GetCurrentPhase() == EMissionPhase::Payout)
	{
		// Several sources can change in one frame (the refuel close adds fuel lines): one rebuild next tick
		QueueProcessNextTick();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server, F4c: hazard pay and the late arrival fee (Docs/Economy.md "F4: the asteroid field")

void UPayoutComponent::HandleFieldStateChanged(EAsteroidFieldState NewState)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// Only a field that woke (Active) is paid and watched; Planned alone (a jump out of Flight first) is not
	if (NewState != EAsteroidFieldState::Active)
	{
		return;
	}
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const double LegStart = Nav ? Nav->GetLegInfo().LegStartServerTime : GetServerNow();
	if (FieldLegsThisRun > 0 && FMath::IsNearlyEqual(LegStart, LastFieldLegStart))
	{
		return;	// the same leg woke a field again (debug): paid once
	}
	++FieldLegsThisRun;
	// Switch-on S1: the run's field kind (replicated, settled at MissionStart from the company record)
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const bool bLight = Field && Field->GetFieldKind() == EAsteroidFieldKind::Light;
	LightFieldLegsThisRun += bLight ? 1 : 0;
	LastFieldLegStart = LegStart;
	UE_LOG(LogPayout, Log, TEXT("Asteroid field woke on this leg (%d this run, %s): hazard pay on the statement, late arrival watch on."),
		FieldLegsThisRun, bLight ? TEXT("light") : TEXT("full"));
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(LateArrivalTimer, this, &UPayoutComponent::CheckLateArrival, 1.0f, true);
	}
}

void UPayoutComponent::CheckLateArrival()
{
	UWorld* World = GetWorld();
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!HasServerAuthority() || !World || !Nav || !Director || bLateArrivalCharged || FieldLegsThisRun == 0)
	{
		if (World)
		{
			World->GetTimerManager().ClearTimer(LateArrivalTimer);
		}
		return;
	}
	const FShipNavLegInfo& Leg = Nav->GetLegInfo();
	if (!Leg.bLegActive)
	{
		// The leg ended (docking began) on time, or has not been laid yet: stop once it is over
		if (Leg.LegStartServerTime > 0.0 && GetServerNow() > Leg.LegStartServerTime + 1.0)
		{
			World->GetTimerManager().ClearTimer(LateArrivalTimer);
		}
		return;
	}

	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(FindCurrentTemplate());
	const FPayoutTuning& Tuning = Template->PayoutTuning;
	if (Tuning.LateArrivalFee <= 0)
	{
		return;
	}

	// The AUTO schedule is the leg time (it already has the field's 90 s); AUTO knocked off its rail by hits gets extra
	// slack per damaging hit, so flying the field on AUTO is never late, crawling through it is
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const int32 Hits = Field ? static_cast<int32>(Field->GetNetState().HitsLight) + static_cast<int32>(Field->GetNetState().HitsHeavy) : 0;
	const double Elapsed = GetServerNow() - Leg.LegStartServerTime;
	const double Allowed = Leg.LegSeconds + Tuning.LateArrivalGraceSeconds + Tuning.LateArrivalGracePerHitSeconds * Hits;
	if (Elapsed <= Allowed)
	{
		return;
	}

	bLateArrivalCharged = true;
	World->GetTimerManager().ClearTimer(LateArrivalTimer);
	const FText Reason = FText::Format(LOCTEXT("LateArrivalFee", "Late arrival: more than {0} s behind the AUTO schedule"),
		FText::AsNumber(FMath::RoundToInt(Tuning.LateArrivalGraceSeconds)));
	Director->RecordFee(Director->GetCurrentPhase(), Reason, Tuning.LateArrivalFee, EMissionFeeCategory::LateFees);
	UE_LOG(LogPayout, Log, TEXT("Late arrival fee %d: leg %.0f s so far, AUTO schedule %.0f s + grace %.0f s + %d hit(s) x %.0f s."),
		Tuning.LateArrivalFee, Elapsed, Leg.LegSeconds, Tuning.LateArrivalGraceSeconds, Hits, Tuning.LateArrivalGracePerHitSeconds);
}

void UPayoutComponent::ServerCheckLateAfterGoArounds(int32 GoArounds, float GoAroundSeconds)
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!HasServerAuthority() || !Director || bLateArrivalCharged || GoArounds <= 0)
	{
		return;
	}
	const FPayoutTuning& Tuning = UMissionTemplate::OrDefaults(FindCurrentTemplate())->PayoutTuning;
	if (Tuning.LateArrivalFee <= 0)
	{
		return;
	}
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const int32 Hits = Field ? static_cast<int32>(Field->GetNetState().HitsLight) + static_cast<int32>(Field->GetNetState().HitsHeavy) : 0;
	const double Behind = LegBehindAtArrival + GoArounds * FMath::Max(0.0f, GoAroundSeconds);
	const double Allowed = Tuning.LateArrivalGraceSeconds + Tuning.LateArrivalGracePerHitSeconds * Hits;
	if (Behind <= Allowed)
	{
		UE_LOG(LogPayout, Log, TEXT("Go-around hook: %.0f s behind (leg %.0f s + %d go-around(s) x %.0f s) within %.0f s: not late."),
			Behind, LegBehindAtArrival, GoArounds, GoAroundSeconds, Allowed);
		return;
	}
	bLateArrivalCharged = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LateArrivalTimer);
	}
	const FText Reason = FText::Format(LOCTEXT("LateArrivalGoAround", "Late arrival: more than {0} s behind the AUTO schedule ({1} go-arounds)"),
		FText::AsNumber(FMath::RoundToInt(Allowed)), FText::AsNumber(GoArounds));
	Director->RecordFee(Director->GetCurrentPhase(), Reason, Tuning.LateArrivalFee, EMissionFeeCategory::LateFees);
	UE_LOG(LogPayout, Log, TEXT("Late arrival fee %d (go-around hook): %.0f s behind (leg %.0f s + %d go-around(s) x %.0f s), grace %.0f s."),
		Tuning.LateArrivalFee, Behind, LegBehindAtArrival, GoArounds, GoAroundSeconds, Allowed);
}

void UPayoutComponent::QueueProcessNextTick()
{
	UWorld* World = GetWorld();
	if (!World || bProcessQueued)
	{
		return;
	}

	bProcessQueued = true;
	const int32 ForMissionSerial = MissionSerial;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, ForMissionSerial]()
	{
		if (ForMissionSerial != MissionSerial)
		{
			return;
		}
		bProcessQueued = false;
		ProcessCurrentPhase();
	}));
}

bool UPayoutComponent::AreSourcesReady(FString& OutWhyNot) const
{
	OutWhyNot.Reset();
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);

	if (TTMPayoutHelpers::PayoutRunHasPhase(Director, EMissionPhase::CargoUnload))
	{
		const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
		if (Delivery && !Delivery->GetReceipt().bFrozen)
		{
			OutWhyNot = TEXT("the delivery receipt is not frozen");
		}
	}

	if (TTMPayoutHelpers::PayoutRunHasPhase(Director, EMissionPhase::Refuel))
	{
		const URefuelComponent* Refuel = URefuelComponent::Get(this);
		if (Refuel && !Refuel->IsRefuelClosed())
		{
			OutWhyNot += OutWhyNot.IsEmpty() ? TEXT("") : TEXT(" and ");
			OutWhyNot += TEXT("the refuel has not closed");
		}
	}

	return OutWhyNot.IsEmpty();
}

void UPayoutComponent::ProcessCurrentPhase()
{
	if (!HasServerAuthority())
	{
		return;
	}

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	if (Phase != EMissionPhase::Payout && Phase != EMissionPhase::Complete)
	{
		SourceWaitStartTime = -1.0;
		return;
	}

	if (RunSummary.bFinal)
	{
		return;
	}

	// Build after the receipt froze and the refuel closed (listener order is not guaranteed: Docs/Gotchas.md)
	FString WhyNot;
	if (!AreSourcesReady(WhyNot) && !bGaveUpWaiting)
	{
		const double Now = GetServerNow();
		if (SourceWaitStartTime < 0.0)
		{
			SourceWaitStartTime = Now;
			UE_LOG(LogPayout, Log, TEXT("Payout: waiting for %s before closing the books."), *WhyNot);
		}

		if (Now - SourceWaitStartTime < SourceWaitSeconds)
		{
			QueueProcessNextTick();
			return;
		}

		bGaveUpWaiting = true;
		UE_LOG(LogPayout, Warning, TEXT("Payout: %s after %.1f s; building the summary with what there is (it is rebuilt if it changes during Payout)."),
			*WhyNot, SourceWaitSeconds);
	}
	SourceWaitStartTime = -1.0;

	BuildSummary();

	if (Phase == EMissionPhase::Complete)
	{
		FinaliseRun();
	}
}

void UPayoutComponent::FinaliseRun()
{
	if (!HasServerAuthority())
	{
		return;
	}

	if (!RunSummary.bBuilt)
	{
		BuildSummary();
	}

	if (!RunSummary.bFinal)
	{
		RunSummary.bFinal = true;
		MarkSummaryChanged();
	}

	if (!bRunCompletedFired)
	{
		bRunCompletedFired = true;
		UE_LOG(LogPayout, Log, TEXT("Run complete: net %s, %s (OnRunCompleted)."),
			*TTMPayoutHelpers::PayoutMoney(RunSummary.NetProfit), *GetRatingText(RunSummary.Rating).ToString());
		OnRunCompleted.Broadcast(RunSummary);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the summary

FString UPayoutComponent::BuildCrewSummaryText(const FRunSummary& Summary, int32 MaxDeathLines)
{
	if (Summary.CrewLine.IsEmpty())
	{
		return FString();
	}
	TArray<FString> Lines;
	Lines.Add(Summary.CrewLine);
	const int32 Shown = FMath::Min(Summary.CrewDeathLines.Num(), FMath::Max(0, MaxDeathLines));
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		Lines.Add(Summary.CrewDeathLines[Index]);
	}
	if (Summary.CrewDeathLines.Num() > Shown)
	{
		Lines.Add(FString::Printf(TEXT("+%d more"), Summary.CrewDeathLines.Num() - Shown));
	}
	return FString::Join(Lines, TEXT("\n"));
}

void UPayoutComponent::BuildCrewFeeLines(const UObject* WorldContextObject, const FPayoutTuning& Tuning, TArray<FRunMoneyLine>& OutLines)
{
	OutLines.Reset();
	const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(WorldContextObject);
	if (!Records)
	{
		return;
	}
	const auto AddLine = [&OutLines](const FText& Reason, int32 Amount)
	{
		if (Amount <= 0)
		{
			return;
		}
		FRunMoneyLine& Line = OutLines.AddDefaulted_GetRef();
		Line.Category = EMissionFeeCategory::AirlockRecovery;
		Line.Phase = EMissionPhase::Payout;
		Line.Reason = Reason;
		Line.Amount = Amount;
	};
	for (const FCrewDeathRecord& Record : Records->GetDeaths())
	{
		const FText Name = FText::FromString(Record.Name);
		if (Record.bLoneCrewPolicy)
		{
			AddLine(FText::Format(LOCTEXT("FeeLoneCrew", "Gibby's Lone Crew Policy: {0}"), Name), Tuning.LoneCrewPolicyFee);
			continue;
		}
		AddLine(FText::Format(LOCTEXT("FeeCrewDeath", "Crew replacement and paperwork: {0}"), Name), Tuning.CrewDeathFee);
		if (!Record.bRecovered || Record.bLeftWhileDown)
		{
			AddLine(FText::Format(LOCTEXT("FeeBodyLost", "Body not recovered: {0}"), Name), Tuning.BodyNotRecoveredFee);
		}
	}
	if (!Records->GetLastLeaverName().IsEmpty())
	{
		const FText Name = FText::FromString(Records->GetLastLeaverName());
		AddLine(FText::Format(LOCTEXT("FeeCrewDeath", "Crew replacement and paperwork: {0}"), Name), Tuning.CrewDeathFee);
		AddLine(FText::Format(LOCTEXT("FeeBodyLost", "Body not recovered: {0}"), Name), Tuning.BodyNotRecoveredFee);
	}
}

void UPayoutComponent::ServerRebuildSummary(const TCHAR* Why, bool bRefreshCrewLines)
{
	if (!HasServerAuthority())
	{
		return;
	}
	bRefreshCrewLinesNext |= bRefreshCrewLines;
	UE_LOG(LogPayout, Log, TEXT("Payout: rebuild asked (%s)."), Why ? Why : TEXT(""));
	HandleSourceChanged();
}

void UPayoutComponent::BuildSummary()
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!HasServerAuthority() || !Director)
	{
		return;
	}
	ON_SCOPE_EXIT { bRefreshCrewLinesNext = false; };

	const UMissionTemplate* FoundTemplate = FindCurrentTemplate();
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(FoundTemplate);
	const EMissionRunType SummaryRunType = Director->GetPhaseState().RunType;
	const FDeliveryFees& DeliveryFees = Template->DeliveryFees;
	const FPayoutTuning& Tuning = Template->PayoutTuning;
	const FRefuelTuning& RefuelTuning = Template->RefuelTuning;
	const FFuelPrices& FuelPrices = Template->FuelPrices;
	// Without an asset a Mixed run still pays Gibby's Combo Saver x0.85 (stage 14a)
	const float ContractPayMultiplier = UMissionTemplate::GetContractPayMultiplier(FoundTemplate, SummaryRunType);

	FRunSummary Summary;
	Summary.bBuilt = true;
	Summary.bFinal = false;
	Summary.BuildSerial = RunSummary.BuildSerial + 1;

	// ---- Header (run time and crew are taken at the first build and kept: a player who drops stays on the bill) ----
	Summary.RunType = SummaryRunType;
	Summary.ContractName = UMissionTemplate::GetContractName(FoundTemplate, SummaryRunType);
	Summary.ContractPayMultiplier = ContractPayMultiplier;
	Summary.DestinationName = Template->DestinationName.IsEmpty() ? UMissionTemplate::GetDefaultDestinationName() : Template->DestinationName;
	if (RunSummary.bBuilt)
	{
		Summary.RunTimeSeconds = RunSummary.RunTimeSeconds;
		Summary.CrewNames = RunSummary.CrewNames;
		Summary.HostName = RunSummary.HostName;
		Summary.CrewLine = RunSummary.CrewLine;
		Summary.CrewDeathLines = RunSummary.CrewDeathLines;
		// Stage 17 V3 (review): the all-dead end reached during Payout (a last leaver) takes the CREW row once more
		if (bRefreshCrewLinesNext)
		{
			if (const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
			{
				Records->BuildResultsLines(Summary.CrewLine, Summary.CrewDeathLines);
			}
			BuildCrewFeeLines(this, Tuning, CrewFeeLines);
		}
	}
	else
	{
		// Stage 17 V4: the crew's fee lines, kept with the CREW row (a body carried in during Payout changes neither)
		BuildCrewFeeLines(this, Tuning, CrewFeeLines);
		// Stage 17 V3.5: the CREW row from the death records, kept from here on (a body carried in during Payout must
		// not change the lines)
		if (const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
		{
			Records->BuildResultsLines(Summary.CrewLine, Summary.CrewDeathLines);
		}
		Summary.RunTimeSeconds = RunStartServerTime >= 0.0 ? static_cast<float>(FMath::Max(0.0, GetServerNow() - RunStartServerTime)) : 0.0f;
		if (const UWorld* World = GetWorld())
		{
			if (const AGameStateBase* GameState = World->GetGameState())
			{
				for (const APlayerState* PlayerState : GameState->PlayerArray)
				{
					if (PlayerState)
					{
						Summary.CrewNames.Add(PlayerState->GetPlayerName());
					}
				}
			}
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				const APlayerController* PC = It->Get();
				if (PC && PC->IsLocalController() && PC->PlayerState)
				{
					Summary.HostName = PC->PlayerState->GetPlayerName();
					break;
				}
			}
		}
	}

	// ---- Crates: the frozen receipt (or the manifest when there is no receipt: a jump that skipped the freeze) ----
	int32 BestPay = 0;
	// F7D.5b: a refused berth pays no contract pay and refunds every fare (TOWED wins: the tug docks it)
	const UShipDamageComponent* DamageForRefusal = UShipDamageComponent::Get(this);
	// Stage 17 V3.8 until V4: the all-dead end pays as a refused berth (and the tow, if towed, is on the bill)
	Summary.bCrewLost = Director->IsCrewLost();
	const bool bNoContractPay = (UDockingControlComponent::IsBerthRefused(this) && !(DamageForRefusal && DamageForRefusal->IsTowed()))
		|| Summary.bCrewLost;
	auto AddCrateLine = [&](FName ManifestId, UCargoCrateType* CrateType, EDeliveryOutcome Outcome, ECargoCondition Condition, int32 DentCount, bool bLate)
	{
		FRunCrateLine& Line = Summary.Crates.AddDefaulted_GetRef();
		Line.ManifestId = ManifestId;
		Line.CrateType = CrateType;
		Line.Label = TTMPayoutHelpers::PayoutCrateLabel(ManifestId, CrateType);
		Line.Outcome = Outcome;
		Line.Condition = Condition;
		Line.DentCount = DentCount;
		Line.bLate = bLate;

		const float RawBasePay = (CrateType ? CrateType->DeliveryPay : 0) * ContractPayMultiplier;
		Line.BasePay = FMath::RoundToInt(RawBasePay);
		BestPay += Line.BasePay;

		if (Outcome == EDeliveryOutcome::Delivered && Condition != ECargoCondition::Smashed && !bNoContractPay)
		{
			Line.PayMultiplier = (Condition == ECargoCondition::Damaged ? DeliveryFees.DamagedPayMultiplier : 1.0f)
				* (bLate ? DeliveryFees.LatePayMultiplier : 1.0f);
			Line.Pay = FMath::RoundToInt(RawBasePay * Line.PayMultiplier);
			++Summary.CratesDelivered;
		}
		else
		{
			// Undelivered, lost, forfeited, smashed or never unloaded: no pay (the fees are already on the ledger)
			Line.PayMultiplier = 0.0f;
			Line.Pay = 0;
			++Summary.CratesLost;
		}
		Summary.GrossPay += Line.Pay;
	};

	const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	const FDeliveryReceiptState* Receipt = Delivery ? &Delivery->GetReceipt() : nullptr;
	if (Receipt && Receipt->bFrozen && Receipt->Entries.Num() > 0)
	{
		for (const FDeliveryReceiptEntry& Entry : Receipt->Entries)
		{
			if (Entry.CrateType && Entry.CrateType->bIsLuggage)
			{
				continue;
			}
			AddCrateLine(Entry.ManifestId, Entry.CrateType, Entry.Outcome, Entry.Condition, Entry.DentCount, Entry.bLate);
		}
	}
	else if (const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this))
	{
		for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
		{
			// Bags are not cargo: no pay, never undelivered (their losses are counted below)
			if (UCargoManifestComponent::IsLuggageEntry(Entry))
			{
				continue;
			}
			const EDeliveryOutcome Outcome = Entry.bForfeited ? EDeliveryOutcome::Forfeited
				: (Entry.bLost ? EDeliveryOutcome::Lost : EDeliveryOutcome::Pending);
			AddCrateLine(Entry.ManifestId, Entry.CrateType, Outcome, ECargoCondition::Intact, 0, false);
		}
	}

	// ---- Passengers and their bags (stage 7): fare x ContractPayMultiplier for everyone aboard at lift-off, x their
	// mood band's multiplier (stage 12). The best possible counts everyone at Fine (EXEMPLARY without perfect service).
	if (const UPassengerManifestComponent* PassengerManifest = UPassengerManifestComponent::Get(this))
	{
		const FPassengerRunTuning& PaxTuning = Template->PassengerTuning;
		const bool bFaresRefunded = bNoContractPay;
		const int32 RosterBaseFare = FMath::RoundToInt(PaxTuning.Fare * ContractPayMultiplier);
		// Stage 9: a stowaway who bought a walk-up ticket pays the walk-up fare (x the pay multiplier and its mood band)
		const int32 WalkUpBaseFare = FMath::RoundToInt(PaxTuning.WalkUpFare * ContractPayMultiplier);
		for (const FPassengerManifestEntry& Entry : PassengerManifest->GetManifest().Entries)
		{
			const int32 BaseFare = Entry.bWalkUp ? WalkUpBaseFare : RosterBaseFare;
			FRunPassengerLine& Line = Summary.Passengers.AddDefaulted_GetRef();
			Line.Label = Entry.bWalkUp ? FString::Printf(TEXT("%s %s (walk-up fare: stowaway)"), *Entry.PassengerId.ToString(), *Entry.DisplayName)
				: FString::Printf(TEXT("%s %s"), *Entry.PassengerId.ToString(), *Entry.DisplayName);
			Line.bWalkUp = Entry.bWalkUp;
			Line.bJettisoned = Entry.bJettisoned;
			Line.bFlew = Entry.bAboardAtLiftoff;
			Line.bLeftBehind = Entry.bLeftBehind;
			Line.bFetchedByTug = Entry.bFetchedByTug;
			Line.bTowedFromSpace = Entry.bTowedFromSpace;
			Line.Tumbles = Entry.Tumbles;
			Line.BaseFare = BaseFare;
			Line.Mood = Entry.Mood;
			Line.MoodBand = Entry.MoodBand;
			Line.MoodMultiplier = PaxTuning.GetFareMultiplier(Line.MoodBand);
			// F7D.5b: berth refused, every fare refunded. Stage 13: fetched from the depot by the tug, that fare refunded.
			// Stage 11: towed back from space by the tug, that fare refunded too. Stage 9: jettisoned by the lever or the
			// interlock, refunded whether rescued or towed.
			Line.Fare = (Entry.bAboardAtLiftoff && !bFaresRefunded && !Entry.bFetchedByTug && !Entry.bTowedFromSpace && !Entry.bJettisoned)
				? FMath::RoundToInt(BaseFare * Line.MoodMultiplier) : 0;
			Line.bVerified = Entry.bVerified;
			Line.FreightNote = Entry.FreightNote;
			// Stage 14d: an oversize owner's note names the item ("Tuba case arrived intact.")
			if (Entry.FreightNote != EPassengerFreightNote::None)
			{
				const UCargoManifestComponent* CargoForNote = UCargoManifestComponent::Get(this);
				const FCargoManifestEntry* FreightForNote = CargoForNote ? CargoForNote->FindEntry(Entry.FreightId) : nullptr;
				if (FreightForNote && UCargoManifestComponent::IsOversizeEntry(*FreightForNote))
				{
					Line.FreightItemName = UCargoManifestComponent::GetOwnedItemNoun(FreightForNote);
				}
			}
			Summary.PassengerFares += Line.Fare;
			Summary.PassengersLeftBehind += Entry.bLeftBehind ? 1 : 0;
			BestPay += FMath::RoundToInt(BaseFare * PaxTuning.FareMultiplierFine);
		}
		Summary.GrossPay += Summary.PassengerFares;

		// Stage 8: stowaways, listed apart (no fare; a missed one's fine is already on the ledger)
		for (const FStowawayManifestEntry& Entry : PassengerManifest->GetManifest().Stowaways)
		{
			// Stage 9: a walk-up buyer is on the passenger list (with its fare) instead
			if (Entry.Offer == EStowawayOffer::Bought)
			{
				continue;
			}
			FRunStowawayLine& Line = Summary.Stowaways.AddDefaulted_GetRef();
			Line.Label = FString::Printf(TEXT("%s %s"), *Entry.PassengerId.ToString(), *Entry.DisplayName);
			Line.Spot = Entry.Spot;
			Line.State = Entry.State;
			Line.bFined = Entry.bFined;
			Line.Fine = Entry.bFined ? PaxTuning.MissedStowawayFine : 0;
			Line.Offer = Entry.Offer;
			Line.bJettisoned = Entry.bJettisoned;
			Line.Bounty = Entry.Bounty;
		}
	}
	if (const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this))
	{
		for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
		{
			Summary.LuggageLost += (UCargoManifestComponent::IsLuggageEntry(Entry) && (Entry.bForfeited || Entry.bLost)) ? 1 : 0;
		}
	}

	// ---- Pre-flight ----
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	bool bAllChecksDone = false;
	if (Checklist)
	{
		const FPreflightChecklistState& State = Checklist->GetChecklist();
		bAllChecksDone = State.bSnapshotTaken && State.Items.Num() > 0;
		for (const FPreflightItemState& Item : State.Items)
		{
			Summary.ChecksSkipped += Item.CountsAsSkipped() ? 1 : 0;
			Summary.ChecksFaked += Item.Outcome == EPreflightOutcome::Faked ? 1 : 0;
			Summary.ConsequencesFired += Item.Consequence == EPreflightConsequenceState::Fired ? 1 : 0;
			Summary.FixedInFlight += Item.Consequence == EPreflightConsequenceState::Fizzled ? 1 : 0;
			// Done = signed and true at the snapshot; "done, not signed" does not count (Docs/Economy.md)
			bAllChecksDone &= Item.Outcome == EPreflightOutcome::Done;
		}
		Summary.ChecklistLine = UPreflightChecklistComponent::BuildResultsLine(this);
	}

	// ---- Bonuses (stage 6d Should items, numbers in Docs/Economy.md). Stage 17 V4: a TOTAL LOSS pays no bonus at all ----
	const bool bBonusesAllowed = !Summary.bCrewLost;
	if (bBonusesAllowed && Tuning.ByTheBookBonus > 0 && bAllChecksDone && !bLaunchSlotExpired)
	{
		FRunMoneyLine& Line = Summary.Bonuses.AddDefaulted_GetRef();
		Line.Category = EMissionFeeCategory::Bonuses;
		Line.Phase = EMissionPhase::PreflightChecks;
		Line.Reason = LOCTEXT("BonusByTheBook", "By the book: all checks signed, launched on time");
		Line.Amount = Tuning.ByTheBookBonus;
	}

	if (bBonusesAllowed && DeliveryFees.QuickTurnaroundBonus > 0 && Receipt && Receipt->bFrozen && Receipt->Entries.Num() > 0
		&& !Receipt->SignedBy.IsEmpty() && Receipt->bSlotTimed && Receipt->SlotSecondsLeftAtFreeze >= DeliveryFees.QuickTurnaroundMinSecondsLeft)
	{
		const bool bAllIntactOnTime = !Receipt->Entries.ContainsByPredicate([](const FDeliveryReceiptEntry& Entry)
		{
			return Entry.Outcome != EDeliveryOutcome::Delivered || Entry.Condition != ECargoCondition::Intact || Entry.bLate;
		});
		if (bAllIntactOnTime)
		{
			FRunMoneyLine& Line = Summary.Bonuses.AddDefaulted_GetRef();
			Line.Category = EMissionFeeCategory::Bonuses;
			Line.Phase = EMissionPhase::CargoUnload;
			Line.Reason = FText::Format(LOCTEXT("BonusQuickTurnaround", "Quick turnaround: every crate intact, signed with {0} to spare"),
				FText::FromString(FormatRunTime(Receipt->SlotSecondsLeftAtFreeze)));
			Line.Amount = DeliveryFees.QuickTurnaroundBonus;
		}
	}

	// ---- Stage 9: the stowaway bounty (Bonuses; the lever or the interlock put it out, once per stowaway id) ----
	if (const UPassengerManifestComponent* BountyManifest = UPassengerManifestComponent::Get(this))
	{
		for (const FStowawayManifestEntry& Entry : BountyManifest->GetManifest().Stowaways)
		{
			if (bBonusesAllowed && Entry.Bounty > 0)
			{
				FRunMoneyLine& Bonus = Summary.Bonuses.AddDefaulted_GetRef();
				Bonus.Category = EMissionFeeCategory::Bonuses;
				Bonus.Phase = EMissionPhase::InFlightEvents;
				Bonus.Reason = FText::Format(Entry.Offer == EStowawayOffer::Refused
					? LOCTEXT("BonusBountyRefused", "Stowaway bounty: {0} {1} (refused a ticket, took the Express Disembarkation)")
					: LOCTEXT("BonusBountyNoOffer", "Stowaway bounty: {0} {1} (took the Express Disembarkation)"),
					FText::FromName(Entry.PassengerId), FText::FromString(Entry.DisplayName));
				Bonus.Amount = Entry.Bounty;
			}
		}
	}

	// ---- Stage 11: out of the rear door. A rescue from a blowout (cause Event) pays a bonus (once per person, set when
	// they came back in); every trip outside gets a gag line ----
	if (const UOutsideStateRecords* OutsideRecords = UOutsideStateRecords::Get(this))
	{
		for (const FOutsideRunRecord& Record : OutsideRecords->GetRunRecords())
		{
			const FString Why = Record.Cause == EOutsideCause::Event ? FString(TEXT("the blowout"))
				: (Record.Cause == EOutsideCause::Consequence ? FString(TEXT("the popped door"))
				: FString(UOutsideStateComponent::GetCauseName(Record.Cause)).ToLower());
			// Stage 9: the lever and the interlock have their own gag. "Disembarked early. Very early." only ever follows
			// the line that says they are safe (Docs/Art/Brief_Stage9_Lever.md section 8)
			const bool bExpress = Record.Cause == EOutsideCause::Lever || Record.Cause == EOutsideCause::Interlock;
			const FString Safe = Record.Outcome == EOutsideRunOutcome::Rescued
				? FString(Record.bTugTurnedBack ? TEXT("reeled back in by the crew, unharmed, just as the tug arrived. The tug turned around, disappointed.")
					: TEXT("reeled back in by the crew, unharmed."))
				: FString(TEXT("picked up by Gopher Recovery Tug #7, unharmed."));
			const TCHAR* Tail = Record.Outcome == EOutsideRunOutcome::Rescued ? TEXT("")
				: (Record.bStowaway ? TEXT(" Declined our fare. Accepted our tug.") : (Record.bPassenger ? TEXT(" Fare refunded.") : TEXT(" Invoiced for the tow.")));
			FString Line = FString::Printf(TEXT("%s took the Express Disembarkation%s: %s Disembarked early. Very early.%s"), *Record.Who,
				Record.Cause == EOutsideCause::Interlock ? TEXT(" during an interlock hiccup") : TEXT(""), *Safe, Tail);
			if (!bExpress)
			{
				// The built wording for everything else (stage 11)
				Line = Record.Outcome == EOutsideRunOutcome::Rescued
					? FString::Printf(TEXT("%s went for a float (%s): hauled back in by the crew%s"), *Record.Who, *Why,
						Record.bTugTurnedBack ? TEXT(" just as the tug arrived. The tug turned around, disappointed.") : TEXT("."))
					: (Record.bPassenger
						? FString::Printf(TEXT("%s went for a float (%s): towed home by Gopher Recovery Tug #7. %s"), *Record.Who, *Why,
							Record.bStowaway ? TEXT("Furious. No ticket, nothing to refund.") : TEXT("Furious. Fare refunded."))
						: FString::Printf(TEXT("%s went for a float (%s): towed home by Gopher Recovery Tug #7. Invoiced."), *Record.Who, *Why));
			}
			if (Record.JettisonPenalty > 0)
			{
				Line += FString::Printf(TEXT(" Wrongful jettison penalty $%d."), Record.JettisonPenalty);
			}
			if (bBonusesAllowed && Record.RescueBonus > 0)
			{
				FRunMoneyLine& Bonus = Summary.Bonuses.AddDefaulted_GetRef();
				Bonus.Category = EMissionFeeCategory::Bonuses;
				Bonus.Phase = EMissionPhase::InFlightEvents;
				Bonus.Reason = FText::Format(LOCTEXT("BonusRescue", "Rescue: {0} pulled back aboard after the blowout"), FText::FromString(Record.Who));
				Bonus.Amount = Record.RescueBonus;
				Line += FString::Printf(TEXT(" +$%d rescue bonus."), Record.RescueBonus);
			}
			Summary.OutsideLines.Add(Line);
		}
	}

	for (const FRunMoneyLine& Bonus : Summary.Bonuses)
	{
		Summary.BonusTotal += Bonus.Amount;
	}

	// ---- F4c: hazard pay for a leg with an asteroid field (pay, so it is in the best possible net too) ----
	// Switch-on S1: a light field leg pays AsteroidHazardPayLight. UCompanyComponent counts a field run only when this is
	// above 0, so a TOTAL LOSS (no hazard pay) is not a field run
	const int32 FieldHazardPay = Tuning.AsteroidHazardPay * (FieldLegsThisRun - LightFieldLegsThisRun) + Tuning.AsteroidHazardPayLight * LightFieldLegsThisRun;
	if (FieldLegsThisRun > 0 && FieldHazardPay > 0 && !Summary.bCrewLost)	// V4: no hazard pay on a TOTAL LOSS
	{
		Summary.HazardPay = FieldHazardPay;
		Summary.GrossPay += Summary.HazardPay;
		BestPay += Summary.HazardPay;
	}
	// Pillbox P2: the Rock-Buster's run totals (reset at the mission's start; no money)
	if (const UAsteroidFieldComponent* RockField = UAsteroidFieldComponent::Get(this))
	{
		Summary.RocksBusted = RockField->GetNetState().RocksBusted;
		Summary.RocksSaved = FMath::Min<int32>(RockField->GetNetState().RocksSaved, Summary.RocksBusted);
	}

	// ---- Ship damage (F3): the bill froze at the docking clamps; if the ship never docked (a debug jump), freeze it now so
	// the "Ship repairs" lines are on the ledger before it is read below ----
	if (UShipDamageComponent* ShipDamage = UShipDamageComponent::Get(this))
	{
		ShipDamage->FreezeBillIfOpen(TEXT("payout"));
		const FShipDamageStatus& DamageStatus = ShipDamage->GetStatus();
		Summary.bTowed = DamageStatus.bTowed;
		Summary.HullPercentAtDocking = DamageStatus.HullMax > 0
			? FMath::RoundToInt(100.0f * static_cast<float>(DamageStatus.bBillFrozen ? DamageStatus.HullAtFreeze : DamageStatus.Hull) / static_cast<float>(DamageStatus.HullMax))
			: 100;
	}

	// ---- F7: the docking (who docked her, the refusal). TOWED wins over a refusal (the tug docks it) ----
	if (const UDockingControlComponent* Docking = UDockingControlComponent::Get(this))
	{
		Summary.bBerthRefused = Docking->GetNetState().bRefused && !Summary.bTowed;
		Summary.DockingLine = Docking->BuildResultsLine();
		Summary.DockingGoArounds = Docking->GetGoArounds();
	}

	// ---- Fees: every ledger line, whatever recorded it, grouped by category ----
	for (const FMissionFeeEntry& Entry : Director->GetFeeLedger())
	{
		FRunMoneyLine& Line = Summary.Fees.AddDefaulted_GetRef();
		Line.Category = Entry.Category;
		Line.Phase = Entry.Phase;
		Line.Reason = Entry.Reason;
		Line.Amount = Entry.Amount;
		Summary.FeeTotal += Entry.Amount;
		Summary.ShipRepairTotal += Entry.Category == EMissionFeeCategory::ShipRepairs ? Entry.Amount : 0;
	}
	// Stage 17 V4: the crew's death fee lines (not on the director's ledger: taken with the CREW row)
	for (const FRunMoneyLine& CrewFee : CrewFeeLines)
	{
		Summary.Fees.Add(CrewFee);
		Summary.FeeTotal += CrewFee.Amount;
	}
	for (const EMissionFeeCategory Category : TTMPayoutHelpers::PayoutCategoryOrder)
	{
		FRunCategoryTotal Total;
		Total.Category = Category;
		for (const FRunMoneyLine& Fee : Summary.Fees)
		{
			if (Fee.Category == Category)
			{
				Total.Total += Fee.Amount;
				++Total.LineCount;
			}
		}
		if (Total.LineCount > 0)
		{
			Summary.CategoryTotals.Add(Total);
		}
	}

	// ---- Fuel ----
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	const FRefuelState* RefuelState = Refuel ? &Refuel->GetRefuelState() : nullptr;
	Summary.ArrivalFuelPercent = RefuelTuning.ArrivalFuelPercent;
	Summary.DepartureFuelPercent = RefuelTuning.ArrivalFuelPercent;
	if (RefuelState)
	{
		Summary.bRefuelClosed = RefuelState->bClosed;
		if (RefuelState->TankCapacityLitres > 0.0f)
		{
			Summary.ArrivalFuelPercent = RefuelState->GetArrivalPercent();
			Summary.DepartureFuelPercent = RefuelState->GetTankPercent();
		}
		Summary.LitresPumped = RefuelState->PumpedLitres;
		Summary.LitresSpilled = RefuelState->SpilledLitres;
		Summary.Surges = RefuelState->Surges;
		Summary.SurgesBraced = RefuelState->SurgesBraced;
		Summary.PopOuts = RefuelState->PopOuts;
	}

	// ---- Money and the stamp ----
	Summary.NetProfit = Summary.GrossPay + Summary.BonusTotal - Summary.FeeTotal;

	// Best possible net: every manifest crate delivered intact and on time and every passenger's fare (stage 7), minus a full fill from the arrival level at
	// the depot price (the template's tank and arrival level, the same every run in milestone 3). Bonuses not counted.
	const float FullFillLitres = RefuelTuning.TankLitres * FMath::Clamp(100.0f - RefuelTuning.ArrivalFuelPercent, 0.0f, 100.0f) / 100.0f;
	Summary.BestPossiblePay = BestPay;
	Summary.BestPossibleFuelBill = TTMPayoutHelpers::PayoutRunHasPhase(Director, EMissionPhase::Refuel)
		? FMath::RoundToInt(FullFillLitres * FuelPrices.DepotFuelPricePerLitre) : 0;
	Summary.BestPossibleNet = Summary.BestPossiblePay - Summary.BestPossibleFuelBill;
	Summary.RatingRatio = Summary.BestPossibleNet > 0 ? static_cast<float>(Summary.NetProfit) / static_cast<float>(Summary.BestPossibleNet) : 0.0f;

	if (Summary.NetProfit < 0 || Summary.bBerthRefused || Summary.bCrewLost)	// F7D.5b: a refused berth is always SEE ME; V3.8 TOTAL LOSS too
	{
		Summary.Rating = ECrewRating::SeeMe;
	}
	else if (Summary.BestPossibleNet <= 0)
	{
		// Nothing to measure against (no contract pay on this run): not negative, so no complaint
		Summary.Rating = ECrewRating::Adequate;
	}
	else if (Summary.RatingRatio >= Tuning.RatingExemplaryRatio && Summary.CratesLost == 0
		&& Summary.PassengersLeftBehind == 0 && Summary.LuggageLost == 0 && !Summary.bTowed	// TOWED is never EXEMPLARY
		&& CrewFeeLines.Num() == 0	// Stage 17 V4: any death record (Lone Crew Policy, left mid-nap, the last leaver) blocks it
		// Stage 11 (Docs/Economy.md): a passenger the tug brought back is never EXEMPLARY either (a rescued one is fine)
		&& !Summary.Passengers.ContainsByPredicate([](const FRunPassengerLine& Line) { return Line.bTowedFromSpace || Line.bFetchedByTug; }))
	{
		Summary.Rating = ECrewRating::Exemplary;
	}
	else if (Summary.RatingRatio >= Tuning.RatingAdequateRatio)
	{
		Summary.Rating = ECrewRating::Adequate;
	}
	else
	{
		Summary.Rating = ECrewRating::SeeMe;
	}

	const TArray<FText> Lines = TTMPayoutHelpers::PayoutGibbyLines(Summary.Rating);
	Summary.GibbyLine = Lines.Num() > 0 ? Lines[FMath::Abs(GibbyLineSeed) % Lines.Num()] : FText::GetEmpty();

	RunSummary = MoveTemp(Summary);

	UE_LOG(LogPayout, Log, TEXT("Run summary built (#%d): pay %s + bonuses %s - fees %s = NET %s | best %s (pay %s - fuel %s) | ratio %.2f | %s."),
		RunSummary.BuildSerial, *TTMPayoutHelpers::PayoutMoney(RunSummary.GrossPay), *TTMPayoutHelpers::PayoutMoney(RunSummary.BonusTotal),
		*TTMPayoutHelpers::PayoutMoney(RunSummary.FeeTotal), *TTMPayoutHelpers::PayoutMoney(RunSummary.NetProfit),
		*TTMPayoutHelpers::PayoutMoney(RunSummary.BestPossibleNet), *TTMPayoutHelpers::PayoutMoney(RunSummary.BestPossiblePay),
		*TTMPayoutHelpers::PayoutMoney(RunSummary.BestPossibleFuelBill), RunSummary.RatingRatio, *GetRatingText(RunSummary.Rating).ToString());

	MarkSummaryChanged();
}

void UPayoutComponent::MarkSummaryChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnRunSummaryChanged.Broadcast();
}

void UPayoutComponent::OnRep_RunSummary()
{
	OnRunSummaryChanged.Broadcast();
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

bool UPayoutComponent::ShouldShowRunResults(const UObject* WorldContextObject)
{
	const UPayoutComponent* Payout = Get(WorldContextObject);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Payout || !Director || !Payout->RunSummary.bBuilt)
	{
		return false;
	}
	const EMissionPhase Phase = Director->GetCurrentPhase();
	// Stage 17 V3.8: the CREW LOST card shows first
	if (TTMCrewSpectate::IsCrewLostCardShowing(WorldContextObject))
	{
		return false;
	}
	return Phase == EMissionPhase::Payout || Phase == EMissionPhase::Complete;
}

TSubclassOf<UUserWidget> UPayoutComponent::GetDefaultRunResultsWidgetClass()
{
	return URunResultsWidget::StaticClass();
}

bool UPayoutComponent::IsLocalPlayerTheHost(const APlayerController* LocalPlayerController)
{
	// The listen-server host's (or a standalone player's) machine is the server
	return LocalPlayerController && LocalPlayerController->IsLocalController() && LocalPlayerController->GetNetMode() != NM_Client;
}

FText UPayoutComponent::GetRatingText(ECrewRating Rating)
{
	switch (Rating)
	{
	case ECrewRating::Exemplary:	return LOCTEXT("RatingExemplary", "EXEMPLARY");
	case ECrewRating::Adequate:		return LOCTEXT("RatingAdequate", "ADEQUATE");
	case ECrewRating::SeeMe:		return LOCTEXT("RatingSeeMe", "SEE ME");
	default:						return FText::GetEmpty();
	}
}

FLinearColor UPayoutComponent::GetRatingColor(ECrewRating Rating)
{
	switch (Rating)
	{
	case ECrewRating::Exemplary:	return FLinearColor(FColor::FromHex(TEXT("1F7A8C")));	// Cabin Teal
	case ECrewRating::Adequate:		return FLinearColor(FColor::FromHex(TEXT("FF7A2F")));	// Shuttle Orange
	case ECrewRating::SeeMe:		return FLinearColor(FColor::FromHex(TEXT("E63946")));	// Hazard Red
	default:						return FLinearColor(FColor::FromHex(TEXT("4A5266")));	// Panel Slate
	}
}

FText UPayoutComponent::GetCrateOutcomeText(EDeliveryOutcome Outcome)
{
	switch (Outcome)
	{
	case EDeliveryOutcome::Delivered:	return LOCTEXT("OutcomeDelivered", "Delivered");
	case EDeliveryOutcome::Undelivered:	return LOCTEXT("OutcomeUndelivered", "Undelivered (returned to sender)");
	case EDeliveryOutcome::Lost:		return LOCTEXT("OutcomeLost", "Lost");
	case EDeliveryOutcome::Forfeited:	return LOCTEXT("OutcomeForfeited", "Forfeited (left at the gate)");
	default:							return LOCTEXT("OutcomePending", "Not unloaded");
	}
}

FText UPayoutComponent::FormatMoney(int32 Amount)
{
	return FText::AsNumber(Amount);
}

FString UPayoutComponent::FormatRunTime(float Seconds)
{
	const int32 Whole = FMath::Max(0, FMath::RoundToInt(Seconds));
	return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
}

FString UPayoutComponent::BuildPayoutLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	OutColor = FLinearColor::White;

	const UPayoutComponent* Payout = Get(WorldContextObject);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Payout || !Director)
	{
		return FString();
	}

	const EMissionPhase Phase = Director->GetCurrentPhase();
	if (Phase != EMissionPhase::Payout && Phase != EMissionPhase::Complete)
	{
		return FString();
	}

	const FRunSummary& Summary = Payout->RunSummary;
	if (!Summary.bBuilt)
	{
		return TEXT("Payout: closing the books...");
	}

	if (Summary.NetProfit < 0)
	{
		OutColor = FLinearColor(1.0f, 0.25f, 0.25f);
	}

	const FString BonusText = Summary.BonusTotal > 0 ? FString::Printf(TEXT(" | bonus %s"), *TTMPayoutHelpers::PayoutMoney(Summary.BonusTotal)) : FString();
	return FString::Printf(TEXT("Payout: pay %s%s | fees %s | %s %s | %s%s%s"),
		*TTMPayoutHelpers::PayoutMoney(Summary.GrossPay), *BonusText, *TTMPayoutHelpers::PayoutMoney(Summary.FeeTotal),
		Summary.NetProfit < 0 ? TEXT("NET LOSS") : TEXT("NET"), *TTMPayoutHelpers::PayoutMoney(Summary.NetProfit),
		*GetRatingText(Summary.Rating).ToString(), Summary.bTowed ? TEXT(" | TOWED") : TEXT(""), Summary.bFinal ? TEXT(" | final") : TEXT(""));
}

void UPayoutComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	const FRunSummary& Summary = RunSummary;
	if (!Summary.bBuilt)
	{
		OutLines.Add(TEXT("Payout: no run summary yet (built on entering Payout)."));
		if (HasServerAuthority())
		{
			FString WhyNot;
			const bool bReady = AreSourcesReady(WhyNot);
			OutLines.Add(FString::Printf(TEXT("  Server: sources %s%s%s."), bReady ? TEXT("ready") : TEXT("not ready: "), *WhyNot,
				SourceWaitStartTime >= 0.0 ? TEXT(" (waiting)") : TEXT("")));
		}
		return;
	}

	OutLines.Add(FString::Printf(TEXT("Statement #%d%s: %s | %s run to %s | run time %s | crew: %s | host: %s"),
		Summary.BuildSerial, Summary.bFinal ? TEXT(" (FINAL)") : TEXT(""), *Summary.ContractName.ToString(),
		*UMissionDirectorComponent::GetRunTypeDisplayName(Summary.RunType).ToString(), *Summary.DestinationName.ToString(),
		*FormatRunTime(Summary.RunTimeSeconds), *FString::Join(Summary.CrewNames, TEXT(", ")),
		Summary.HostName.IsEmpty() ? TEXT("-") : *Summary.HostName));

	// Stage 17 V3: the CREW row, every death line
	if (!Summary.CrewLine.IsEmpty())
	{
		OutLines.Add(FString::Printf(TEXT("CREW%s: %s"), Summary.bCrewLost ? TEXT(" (TOTAL LOSS)") : TEXT(""), *Summary.CrewLine));
		for (const FString& DeathLine : Summary.CrewDeathLines)
		{
			OutLines.Add(FString::Printf(TEXT("  %s"), *DeathLine));
		}
	}

	OutLines.Add(FString::Printf(TEXT("Crates (%d delivered, %d lost/forfeited/undelivered):"), Summary.CratesDelivered, Summary.CratesLost));
	for (const FRunCrateLine& Line : Summary.Crates)
	{
		OutLines.Add(FString::Printf(TEXT("  %s: %s | %s (%d dents) | %s | base %s x%.2f = %s"),
			*Line.Label, *GetCrateOutcomeText(Line.Outcome).ToString(),
			Line.Condition == ECargoCondition::Intact ? TEXT("Intact") : (Line.Condition == ECargoCondition::Damaged ? TEXT("Damaged") : TEXT("Smashed")),
			Line.DentCount, Line.bLate ? TEXT("late") : TEXT("on time"),
			*TTMPayoutHelpers::PayoutMoney(Line.BasePay), Line.PayMultiplier, *TTMPayoutHelpers::PayoutMoney(Line.Pay)));
	}

	if (Summary.Passengers.Num() > 0)
	{
		OutLines.Add(FString::Printf(TEXT("Passengers (fares %s, %d left behind, %d bag(s) lost):"),
			*TTMPayoutHelpers::PayoutMoney(Summary.PassengerFares), Summary.PassengersLeftBehind, Summary.LuggageLost));
		for (const FRunPassengerLine& Line : Summary.Passengers)
		{
			OutLines.Add(FString::Printf(TEXT("  %s: %s | tumbles %d | mood %d %s x%.2f | fare %s"), *Line.Label,
				Line.bJettisoned ? TEXT("jettisoned by the lever (fare refunded)") : Line.bFetchedByTug ? TEXT("fetched by tug (fare refunded)") : Line.bTowedFromSpace ? TEXT("towed back from space (fare refunded)") : (Line.bFlew ? TEXT("flew") : (Line.bLeftBehind ? TEXT("left at the gate") : TEXT("did not fly"))),
				Line.Tumbles, Line.Mood, *UPassengerManifestComponent::GetMoodBandName(Line.MoodBand), Line.MoodMultiplier,
				*TTMPayoutHelpers::PayoutMoney(Line.Fare)));
		}
	}
	// Stage 8: stowaways, apart from the passengers
	for (const FRunStowawayLine& Line : Summary.Stowaways)
	{
		OutLines.Add(FString::Printf(TEXT("Stowaway %s (%s): %s%s%s"), *Line.Label, *UTicketCheckComponent::GetStowawaySpotName(Line.Spot),
			*UTicketCheckComponent::GetStowawayStateName(Line.State),
			Line.bFined ? *FString::Printf(TEXT(" | found by depot security, fine %s"), *TTMPayoutHelpers::PayoutMoney(Line.Fine)) : TEXT(" | caught, no fine"),
			Line.bJettisoned ? *FString::Printf(TEXT(" | jettisoned (%s), bounty %s"), Line.Offer == EStowawayOffer::Refused ? TEXT("refused a ticket") : TEXT("no offer"),
				*TTMPayoutHelpers::PayoutMoney(Line.Bounty)) : (Line.Offer == EStowawayOffer::Refused ? TEXT(" | refused a ticket") : TEXT(""))));
	}
	if (Summary.HazardPay > 0)
	{
		OutLines.Add(FString::Printf(TEXT("  Asteroid zone hazard pay: %s"), *TTMPayoutHelpers::PayoutMoney(Summary.HazardPay)));
	}
	if (Summary.RocksBusted > 0)
	{
		OutLines.Add(FString::Printf(TEXT("  Rocks busted: %d (%d save%s)"), Summary.RocksBusted, Summary.RocksSaved, Summary.RocksSaved == 1 ? TEXT("") : TEXT("s")));
	}
	OutLines.Add(FString::Printf(TEXT("  Contract pay: %s"), *TTMPayoutHelpers::PayoutMoney(Summary.GrossPay)));

	for (const FRunMoneyLine& Bonus : Summary.Bonuses)
	{
		OutLines.Add(FString::Printf(TEXT("Bonus: %s +%s"), *Bonus.Reason.ToString(), *TTMPayoutHelpers::PayoutMoney(Bonus.Amount)));
	}
	for (const FString& OutsideLine : Summary.OutsideLines)
	{
		OutLines.Add(FString::Printf(TEXT("Outside: %s"), *OutsideLine));
	}

	OutLines.Add(FString::Printf(TEXT("Pre-flight: %s"), Summary.ChecklistLine.IsEmpty() ? TEXT("(no snapshot)") : *Summary.ChecklistLine));
	OutLines.Add(FString::Printf(TEXT("Fuel%s: arrived %.0f%% | left %.0f%% | %.0f L pumped | %.0f L spilled | surges braced %d of %d | pop-outs %d"),
		Summary.bRefuelClosed ? TEXT("") : TEXT(" (refuel not closed)"), Summary.ArrivalFuelPercent, Summary.DepartureFuelPercent,
		Summary.LitresPumped, Summary.LitresSpilled, Summary.SurgesBraced, Summary.Surges, Summary.PopOuts));
	OutLines.Add(FString::Printf(TEXT("Ship: hull %d%% at docking | ship repairs %s%s"), Summary.HullPercentAtDocking,
		*TTMPayoutHelpers::PayoutMoney(Summary.ShipRepairTotal), Summary.bTowed ? TEXT(" | TOWED (no EXEMPLARY)") : TEXT("")));

	OutLines.Add(FString::Printf(TEXT("Fees (%d line(s)):"), Summary.Fees.Num()));
	for (const FRunCategoryTotal& Total : Summary.CategoryTotals)
	{
		OutLines.Add(FString::Printf(TEXT("  %s: %s"), *UMissionDirectorComponent::GetFeeCategoryDisplayName(Total.Category).ToString(),
			*TTMPayoutHelpers::PayoutMoney(Total.Total)));
		for (const FRunMoneyLine& Fee : Summary.Fees)
		{
			if (Fee.Category == Total.Category)
			{
				OutLines.Add(FString::Printf(TEXT("    %s (%s) %s"), *Fee.Reason.ToString(),
					*UMissionDirectorComponent::GetPhaseDisplayName(Fee.Phase).ToString(), *TTMPayoutHelpers::PayoutMoney(Fee.Amount)));
			}
		}
	}

	OutLines.Add(FString::Printf(TEXT("Pay %s + bonuses %s - fees %s = %s %s"),
		*TTMPayoutHelpers::PayoutMoney(Summary.GrossPay), *TTMPayoutHelpers::PayoutMoney(Summary.BonusTotal),
		*TTMPayoutHelpers::PayoutMoney(Summary.FeeTotal), Summary.NetProfit < 0 ? TEXT("NET LOSS") : TEXT("NET PROFIT"),
		*TTMPayoutHelpers::PayoutMoney(Summary.NetProfit)));
	OutLines.Add(FString::Printf(TEXT("Best possible net %s (pay %s - full fill %s) | ratio %.2f | stamp %s: \"%s\""),
		*TTMPayoutHelpers::PayoutMoney(Summary.BestPossibleNet), *TTMPayoutHelpers::PayoutMoney(Summary.BestPossiblePay),
		*TTMPayoutHelpers::PayoutMoney(Summary.BestPossibleFuelBill), Summary.RatingRatio,
		*GetRatingText(Summary.Rating).ToString(), *Summary.GibbyLine.ToString()));

	if (HasServerAuthority())
	{
		OutLines.Add(FString::Printf(TEXT("Server: launch slot ran out %s | gave up waiting %s | OnRunCompleted fired %s | next run queued %s"),
			bLaunchSlotExpired ? TEXT("yes") : TEXT("no"), bGaveUpWaiting ? TEXT("yes") : TEXT("no"),
			bRunCompletedFired ? TEXT("yes") : TEXT("no"), bNextRunQueued ? TEXT("yes") : TEXT("no")));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: next run

bool UPayoutComponent::IsHostController(const APlayerController* PlayerController)
{
	// On the listen server the host's controller is the local one; a remote client's controller is not
	return PlayerController && PlayerController->HasAuthority() && PlayerController->IsLocalController();
}

bool UPayoutComponent::TryRequestNextRun(APlayerController* User, const UObject* WorldContextObject, bool bRequireHost, const TCHAR* Source, FString& OutMessage)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	UPayoutComponent* Payout = Get(WorldContextObject);
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	if (!World || !Payout || !Director || !Payout->HasServerAuthority())
	{
		OutMessage = TEXT("[Mission] Next run rejected: no payout or mission director (see the server log).");
		return false;
	}
	if (!GameMode)
	{
		OutMessage = TEXT("[Mission] Next run rejected: the game mode is not AToTheMoonGameMode.");
		return false;
	}

	const EMissionPhase Phase = Director->GetCurrentPhase();
	if (Phase != EMissionPhase::Payout && Phase != EMissionPhase::Complete)
	{
		OutMessage = FString::Printf(TEXT("[Mission] Next run rejected: only from the results screen (now in %s)."),
			*UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString());
		return false;
	}

	const FString UserName = GetNameSafe(User ? User->PlayerState.Get() : nullptr);
	if (bRequireHost && !IsHostController(User))
	{
		UE_LOG(LogPayout, Warning, TEXT("%s from %s refused: only the host starts the next run."), Source, *UserName);
		OutMessage = TEXT("[Mission] Only the host can start the next run.");
		return false;
	}

	if (Payout->bNextRunQueued)
	{
		OutMessage = TEXT("[Mission] The next run is already on its way.");
		return false;
	}

	// Payout -> Complete (the director finishes the mission; our Complete handler finalises the summary)
	if (Phase == EMissionPhase::Payout)
	{
		Director->AdvancePhase();
	}

	// Never start the next run on an unfinished bill: if the Complete handler is still waiting, close it now
	if (!Payout->RunSummary.bFinal || !Payout->bRunCompletedFired)
	{
		Payout->FinaliseRun();
	}

	const EMissionRunType RunType = Director->GetPhaseState().RunType;
	Payout->bNextRunQueued = true;
	const int32 ForMissionSerial = Payout->MissionSerial;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Payout, [Payout, RunType, ForMissionSerial]()
	{
		Payout->StartQueuedNextRun(RunType, ForMissionSerial);
	}));

	UE_LOG(LogPayout, Log, TEXT("%s by %s: run complete, a new %s run starts next tick."), Source, *UserName,
		*UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString());
	OutMessage = FString::Printf(TEXT("[Mission] %s: next run. A new %s run starts at the boarding gate."), Source,
		*UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString());
	return true;
}

void UPayoutComponent::StartQueuedNextRun(EMissionRunType RunType, int32 ForMissionSerial)
{
	if (ForMissionSerial != MissionSerial)
	{
		UE_LOG(LogPayout, Log, TEXT("Next run: another mission started first; nothing to do."));
		return;
	}
	bNextRunQueued = false;

	UWorld* World = GetWorld();
	AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	// R2: CONTINUE (and NextRun) opens the Hangar first, unless ttm.SkipHangar 1
	if (!GameMode || !GameMode->StartMission(RunType, AToTheMoonGameMode::ShouldUseHangar()))
	{
		UE_LOG(LogPayout, Error, TEXT("Next run: StartMission failed (see the mission log)."));
	}
}

#undef LOCTEXT_NAMESPACE
