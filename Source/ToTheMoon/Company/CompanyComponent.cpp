// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/CompanyComponent.h"
#include "Company/Catalogue.h"
#include "Company/TTMCompanySave.h"
#include "Payout/PayoutComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Damage/ShipDamageComponent.h"
#include "Docking/DockingControlComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Vitals/CrewSpectate.h"
#include "Vitals/CrewVitalsRecords.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ScopeExit.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogCompany);

#define LOCTEXT_NAMESPACE "Company"

namespace TTMCompanyLocal
{
	bool CompanyLedgersMatch(const FCompanyRunLedger& A, const FCompanyRunLedger& B)
	{
		return A.bValid == B.bValid && A.Opening == B.Opening && A.Net == B.Net && A.EasyCredit == B.EasyCredit
			&& A.WrittenOff == B.WrittenOff && A.Closing == B.Closing && A.Floor == B.Floor && A.bSolo == B.bSolo
			&& A.bCreditHold == B.bCreditHold && A.NewInCatalogue == B.NewInCatalogue;
	}

	bool CompanyRecordsMatch(const FCompanyRecord& A, const FCompanyRecord& B)
	{
		return A.RunsCompleted == B.RunsCompleted && A.PassengerRunsCompleted == B.PassengerRunsCompleted
			&& A.FieldRunsCompleted == B.FieldRunsCompleted && A.ExemplaryStamps == B.ExemplaryStamps
			&& A.PlatesWelded == B.PlatesWelded && A.SpacewalksCompleted == B.SpacewalksCompleted && A.RocksBusted == B.RocksBusted
			&& A.RocksSaved == B.RocksSaved;
	}

	/** "1", "2", "3" -> the slot; anything else 0. */
	int32 CompanyParseSlot(const FString& Text)
	{
		const FString Trimmed = Text.TrimStartAndEnd();
		return (Trimmed.Len() > 0 && Trimmed.IsNumeric()) ? FCString::Atoi(*Trimmed) : 0;
	}

	/** A whole number of credits ("-4000", "2,500"); false if it is not one. */
	bool CompanyParseCredits(const FString& Text, int32& OutCredits)
	{
		FString Clean = Text.TrimStartAndEnd().Replace(TEXT(","), TEXT(""));
		if (Clean.IsEmpty() || !Clean.IsNumeric())
		{
			return false;
		}
		const int64 Value = FCString::Atoi64(*Clean);
		OutCredits = static_cast<int32>(FMath::Clamp<int64>(Value, -100000000, 100000000));
		return true;
	}

	/** Stage 17 V4 [Claude, 2026-12-25]: stopping PIE mid-flight is routine in testing, so the abandoned-flight record
	 *  is only written there (and in commandlets and -nullrhi test runs) when this is 1. */
	TAutoConsoleVariable<int32> CVarCompanyAbandonedFlightInEditor(TEXT("ttm.Company.AbandonedFlightInEditor"), 0,
		TEXT("1: PIE, editor worlds, commandlets and -nullrhi runs also write the abandoned-flight record (a packaged or standalone game always does)."));

	FString CompanyMoney(int32 Amount)
	{
		return FText::AsNumber(Amount).ToString();
	}

	/** How often, and how many times, a host warning waits for the host's controller (BeginPlay can run before it). */
	constexpr float CompanyTellHostRetrySeconds = 0.5f;
	constexpr int32 CompanyTellHostTries = 20;

	/** How long after a join or a leave the abandoned-flight bill is refreshed (past the leave's next-tick bookkeeping). */
	constexpr float CompanyCrewRefreshSeconds = 0.5f;

	/** Server: Line on the listen-server host's screen (its ClientMessage, the HUD message path). Waits for the host's
	 *  controller if it has not logged in yet. */
	void CompanyTellHost(UWorld* World, const FString& Line, int32 TriesLeft)
	{
		if (!World)
		{
			return;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController())
			{
				PC->ClientMessage(Line);
				return;
			}
		}
		if (TriesLeft > 0)
		{
			FTimerHandle RetryHandle;
			World->GetTimerManager().SetTimer(RetryHandle, FTimerDelegate::CreateWeakLambda(World, [World, Line, TriesLeft]()
			{
				CompanyTellHost(World, Line, TriesLeft - 1);
			}), CompanyTellHostRetrySeconds, false);
		}
	}

	/** The debug commands that change the company: the listen-server host's only [Claude, 19 Dec 2026]. */
	bool CompanyIsHostOnlyCommand(const FString& Command)
	{
		return Command.Equals(TEXT("New"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("Load"), ESearchCase::IgnoreCase)
			|| Command.Equals(TEXT("Rename"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("Delete"), ESearchCase::IgnoreCase)
			|| Command.Equals(TEXT("Bank"), ESearchCase::IgnoreCase);
	}
}

UCompanyComponent::UCompanyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UCompanyComponent* UCompanyComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UCompanyComponent>() : nullptr;
}

bool UCompanyComponent::IsOwned(const UObject* WorldContextObject, FName ItemId)
{
	const UCompanyComponent* Company = Get(WorldContextObject);
	if (!Company || ItemId.IsNone())
	{
		return false;
	}
#if !UE_BUILD_SHIPPING
	if (const bool* bForced = Company->ForcedOwnership.Find(ItemId))
	{
		return *bForced;
	}
#endif
	return Company->NetState.Company.OwnedIds.Contains(ItemId);
}

const FUpgradeTuning& UCompanyComponent::GetUpgradeTuningFor(const UObject* WorldContextObject)
{
	static const FUpgradeTuning Defaults;
	const UCompanyComponent* Company = Get(WorldContextObject);
	return Company ? Company->UpgradeTuning : Defaults;
}

void UCompanyComponent::SetForcedOwnership(FName ItemId, int32 State)
{
	if (State < 0)
	{
		ForcedOwnership.Remove(ItemId);
	}
	else
	{
		ForcedOwnership.Add(ItemId, State != 0);
	}
}

bool UCompanyComponent::GetForcedOwnership(FName ItemId, bool& bOutOwned) const
{
	if (const bool* bForced = ForcedOwnership.Find(ItemId))
	{
		bOutOwned = *bForced;
		return true;
	}
	return false;
}

bool UCompanyComponent::HasServerAuthority() const
{
	return GetOwner() && GetOwner()->HasAuthority();
}

void UCompanyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UCompanyComponent, NetState);
}

void UCompanyComponent::OnRep_NetState()
{
	OnCompanyChanged.Broadcast();
}

void UCompanyComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}
	LoadActiveCompany();

	if (UMissionDirectorComponent* Director = GetOwner()->FindComponentByClass<UMissionDirectorComponent>())
	{
		Director->OnMissionStarted.AddDynamic(this, &UCompanyComponent::HandleMissionStarted);
		Director->OnPhaseChanged.AddDynamic(this, &UCompanyComponent::HandlePhaseChanged);
		bDirectorBound = true;
	}
	if (UPayoutComponent* Payout = GetOwner()->FindComponentByClass<UPayoutComponent>())
	{
		Payout->OnRunSummaryChanged.AddDynamic(this, &UCompanyComponent::HandleRunSummaryChanged);
		bPayoutBound = true;
	}
	else
	{
		UE_LOG(LogCompany, Error, TEXT("[Company] No payout on %s: runs will never reach the bank."), *GetNameSafe(GetOwner()));
	}
	// V4 review: the abandoned-flight bill counts the crew, so a join or a leave refreshes it
	PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &UCompanyComponent::HandleCrewJoinOrLeave);
	LogoutHandle = FGameModeEvents::GameModeLogoutEvent.AddUObject(this, &UCompanyComponent::HandleCrewLeave);
}

void UCompanyComponent::HandleCrewJoinOrLeave(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	// R2: the host's name for clients ("<host> opens the gate"): the host logs in first
	if (HasServerAuthority() && NewPlayer && NewPlayer->IsLocalController() && NewPlayer->PlayerState
		&& NetState.HostName != NewPlayer->PlayerState->GetPlayerName())
	{
		CommitNetState();
	}
	HandleCrewLeave(GameMode, NewPlayer);
}

void UCompanyComponent::HandleCrewLeave(AGameModeBase* GameMode, AController* Exiting)
{
	UWorld* World = GetWorld();
	if (!HasServerAuthority() || !World || !GameMode || GameMode->GetWorld() != World)
	{
		return;
	}
	// R2: the requester leaving cancels their pending order (a joiner never has one)
	ShopHandleLeave(Exiting);
	// After the player array and the leave's own bookkeeping settle (a left-mid-nap record, the last leaver: next tick)
	World->GetTimerManager().SetTimer(CrewRefreshHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UpdatePendingFlight(TEXT("crew joined or left"));
	}), TTMCompanyLocal::CompanyCrewRefreshSeconds, false);
}

void UCompanyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AActor* Owner = GetOwner();
	if (UMissionDirectorComponent* Director = (bDirectorBound && Owner) ? Owner->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UCompanyComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UCompanyComponent::HandlePhaseChanged);
	}
	if (UPayoutComponent* Payout = (bPayoutBound && Owner) ? Owner->FindComponentByClass<UPayoutComponent>() : nullptr)
	{
		Payout->OnRunSummaryChanged.RemoveDynamic(this, &UCompanyComponent::HandleRunSummaryChanged);
	}
	bDirectorBound = false;
	bPayoutBound = false;
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
	FGameModeEvents::GameModeLogoutEvent.Remove(LogoutHandle);
	PostLoginHandle.Reset();
	LogoutHandle.Reset();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CrewRefreshHandle);
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// The bank math

FCompanyRunLedger UCompanyComponent::ComputeLedger(int32 Opening, int32 Net, bool bSolo, const FCompanyTuning& InTuning)
{
	FCompanyRunLedger Ledger;
	Ledger.bValid = true;
	Ledger.Opening = Opening;
	Ledger.Net = Net;
	Ledger.bSolo = bSolo;
	Ledger.Floor = FMath::Min(0, bSolo ? InTuning.DebtFloorSolo : InTuning.DebtFloor);

	int64 Balance = static_cast<int64>(Opening) + Net;
	if (Balance < 0)
	{
		// Gibby's Easy Credit: a share of the debt, never less than the minimum
		const int64 Interest = FMath::Max<int64>(InTuning.EasyCreditMinimum,
			FMath::RoundToInt64(static_cast<double>(-Balance) * InTuning.EasyCreditRatePercent / 100.0));
		Ledger.EasyCredit = static_cast<int32>(FMath::Min<int64>(Interest, MAX_int32));
		Balance -= Ledger.EasyCredit;
	}
	if (Balance < Ledger.Floor)
	{
		// "Gibby forgives. Gibby never forgets."
		Ledger.WrittenOff = static_cast<int32>(FMath::Min<int64>(Ledger.Floor - Balance, MAX_int32));
		Balance = Ledger.Floor;
	}
	Ledger.Closing = static_cast<int32>(FMath::Clamp<int64>(Balance, MIN_int32, MAX_int32));
	Ledger.bCreditHold = Ledger.Closing < InTuning.ShopClosedBelow;
	return Ledger;
}

FCompanyRunLedger UCompanyComponent::ApplyAbandonedFlight(FCompanyData& Data, const FCompanyTuning& InTuning)
{
	if (!Data.PendingFlight.bValid)
	{
		return FCompanyRunLedger();
	}
	const FCompanyPendingFlight Pending = Data.PendingFlight;
	Data.PendingFlight = FCompanyPendingFlight();
	const FCompanyRunLedger Ledger = ComputeLedger(Data.Bank, -FMath::Max(0, Pending.Amount), Pending.CrewNames.Num() <= 1, InTuning);
	Data.Bank = Ledger.Closing;
	if (Ledger.EasyCredit > 0)
	{
		++Data.EasyCredit.StatementsInDebt;
		Data.EasyCredit.InterestPaid += Ledger.EasyCredit;
	}
	Data.EasyCredit.WrittenOff += Ledger.WrittenOff;
	return Ledger;
}

int32 UCompanyComponent::ComputeAbandonedFlightBill(const UObject* WorldContextObject)
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!Director || !World)
	{
		return 0;
	}
	int64 Bill = 0;
	for (const FMissionFeeEntry& Entry : Director->GetFeeLedger())
	{
		Bill += Entry.Amount;
	}
	// The repair bill as the all-dead end would freeze it (UCrewLossSubsystem::ServerBeginCrewLost): nothing once frozen
	// (docked: on the ledger already); the tow in flight, not in a docked phase and not refused at the berth, or after a
	// hull-zero tow; else the zone repairs (the pad, the berth refusal, a docked phase before the clamps)
	const EMissionPhase Phase = Director->GetCurrentPhase();
	const bool bDockedPhase = Phase == EMissionPhase::CargoUnload || Phase == EMissionPhase::ShoreLeave || Phase == EMissionPhase::Refuel;
	if (const UShipDamageComponent* Damage = UShipDamageComponent::Get(WorldContextObject))
	{
		const bool bTugNow = ULaunchSequenceComponent::IsShipInFlight(WorldContextObject) && !bDockedPhase
			&& !UDockingControlComponent::IsBerthRefused(WorldContextObject);
		Bill += Damage->EstimateOpenBill(bTugNow);
	}
	if (const UDockingControlComponent* Docking = UDockingControlComponent::Get(WorldContextObject))
	{
		Bill += Docking->EstimateReturnedToSender();
	}
	// Crates still aboard: undelivered, as the jump to Payout freezes them (UCargoDeliveryComponent's own tally and fee)
	if (UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(WorldContextObject))
	{
		Bill += Delivery->EstimateUndeliveredFees();
	}
	// The crew: every death record as the results would bill it (dead players who left included, the last leaver), plus
	// each living crew member as a death with no body (400 at the V4 numbers)
	const AToTheMoonGameMode* GameMode = World->GetAuthGameMode<AToTheMoonGameMode>();
	const FPayoutTuning& PayTuning = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr)->PayoutTuning;
	TArray<FRunMoneyLine> CrewLines;
	UPayoutComponent::BuildCrewFeeLines(WorldContextObject, PayTuning, CrewLines);
	for (const FRunMoneyLine& Line : CrewLines)
	{
		Bill += Line.Amount;
	}
	Bill += EstimateLivingCrewBill(WorldContextObject, PayTuning);
	return static_cast<int32>(FMath::Clamp<int64>(Bill, 0, MAX_int32));
}

int32 UCompanyComponent::EstimateLivingCrewBill(const UObject* WorldContextObject, const FPayoutTuning& PayTuning)
{
	const int64 Living = CountLivingCrew(WorldContextObject);
	const int64 DeathWithNoBody = static_cast<int64>(PayTuning.CrewDeathFee) + PayTuning.BodyNotRecoveredFee;
	const UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(WorldContextObject);
	const int32 LivesLeft = Loss ? Loss->GetLoneCrewLivesLeft() : -1;
	int64 Bill = Living * DeathWithNoBody;
	if (LivesLeft >= 1 && Living == 1)
	{
		// Solo: the spares still left, each a Lone Crew Policy use, then the last death with no body
		Bill = static_cast<int64>(LivesLeft - 1) * PayTuning.LoneCrewPolicyFee + DeathWithNoBody;
	}
	return static_cast<int32>(FMath::Clamp<int64>(Bill, 0, MAX_int32));
}

int32 UCompanyComponent::CountLivingCrew(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return 0;
	}
	const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(WorldContextObject);
	int32 Living = 0;
	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		if (PlayerState && !PlayerState->IsInactive()
			&& !(Records && Records->IsDeadThisMission(UCrewLossSubsystem::GetPlayerKey(PlayerState), PlayerState->GetPlayerName())))
		{
			++Living;
		}
	}
	return Living;
}

FCompanyPendingFlight UCompanyComponent::BuildPendingFlight(const UObject* WorldContextObject)
{
	FCompanyPendingFlight Pending;
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!Director || !World || !Director->IsMissionActive())
	{
		return Pending;
	}
	// From lift-off (off-block: the first away phase) until Payout
	const EMissionPhase Phase = Director->GetCurrentPhase();
	if (!ULaunchSequenceComponent::IsAwayPhase(Phase) || Phase == EMissionPhase::Payout || Phase == EMissionPhase::Complete)
	{
		return Pending;
	}
	Pending.bValid = true;
	Pending.Amount = ComputeAbandonedFlightBill(WorldContextObject);
	Pending.RunType = Director->GetPhaseState().RunType;
	const AToTheMoonGameMode* GameMode = World->GetAuthGameMode<AToTheMoonGameMode>();
	Pending.ContractName = UMissionTemplate::GetContractName(GameMode ? GameMode->FindMissionTemplate(Pending.RunType) : nullptr, Pending.RunType).ToString();
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState)
			{
				Pending.CrewNames.Add(PlayerState->GetPlayerName());
			}
		}
	}
	return Pending;
}

bool UCompanyComponent::IsAbandonedFlightBilled(const UObject* WorldContextObject)
{
	if (TTMCompanyLocal::CVarCompanyAbandonedFlightInEditor.GetValueOnGameThread() != 0)
	{
		return true;
	}
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->IsPlayInEditor() || World->WorldType == EWorldType::Editor || World->WorldType == EWorldType::EditorPreview)
	{
		return false;
	}
	// Headless test runs: commandlets, and -game -nullrhi processes
	return !IsRunningCommandlet() && FApp::CanEverRender();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the run into the bank

void UCompanyComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// R2: a new mission drops any pending order and the last visit's returns (the Hangar, if any, opens a new visit).
	// Switch-on S3: a run-type change at the Dispatch Console is the same Hangar visit: the order and returns stay.
	const UMissionDirectorComponent* VisitDirector = UMissionDirectorComponent::Get(this);
	if (VisitDirector && VisitDirector->IsKeepingHangarVisit())
	{
		UE_LOG(LogCompany, Log, TEXT("[WishBook] Run type changed in the Hangar (%s run): the visit stays open (order %s, %d return(s))."),
			*UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString(), NetState.PendingOrder.bValid ? TEXT("pending") : TEXT("none"),
			NetState.ReturnableIds.Num());
	}
	else
	{
		ShopResetVisit(TEXT("a new mission"), true);
	}
	// A new run: the last statement is closed (the results screen closes on every machine)
	bRunBanked = false;
	bLedgerOpen = false;
	if (NetState.Ledger.bValid)
	{
		NetState.Ledger = FCompanyRunLedger();
		CommitNetState();
	}
	// A new mission starts at home: no flight in progress
	UpdatePendingFlight(TEXT("MissionStart"));
}

void UCompanyComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	// R2: into the Hangar opens a shop visit; out of it (the gate, a debug jump) closes it
	if (HasServerAuthority())
	{
		ShopHandleHangarChange();
	}
	if (!HasServerAuthority() || NewPhase == EMissionPhase::Payout)
	{
		return;	// Payout clears it when it banks the statement
	}
	UpdatePendingFlight(TEXT("phase change"));
}

void UCompanyComponent::UpdatePendingFlight(const TCHAR* Why)
{
	if (!HasServerAuthority() || NetState.Slot == 0)
	{
		return;
	}
	// Not billed here (PIE, editor, test runs): no record, and one left over from the cvar is cleared
	const FCompanyPendingFlight Pending = IsAbandonedFlightBilled(this) ? BuildPendingFlight(this) : FCompanyPendingFlight();
	const FCompanyPendingFlight& Old = NetState.Company.PendingFlight;
	if (Pending.bValid == Old.bValid && (!Pending.bValid || (Pending.Amount == Old.Amount && Pending.CrewNames == Old.CrewNames
		&& Pending.ContractName == Old.ContractName && Pending.RunType == Old.RunType)))
	{
		return;
	}
	NetState.Company.PendingFlight = Pending;
	WriteSave(Pending.bValid ? *FString::Printf(TEXT("abandoned-flight bill %d (%s)"), Pending.Amount, Why) : TEXT("no flight in progress"));
}

void UCompanyComponent::HandleRunSummaryChanged()
{
	const UPayoutComponent* Payout = HasServerAuthority() ? UPayoutComponent::Get(this) : nullptr;
	if (!Payout || !Payout->GetRunSummary().bBuilt)
	{
		return;	// cleared by MissionStart
	}
	BankRun(Payout->GetRunSummary());
}

void UCompanyComponent::BankRun(const FRunSummary& Summary)
{
	using namespace TTMCompanyLocal;

	if (NetState.Slot == 0)
	{
		UE_LOG(LogCompany, Warning, TEXT("[Company] No company loaded: the statement (net %d) was not banked."), Summary.NetProfit);
		return;
	}
	if (!bRunBanked)
	{
		// Payout starts: this run is paid once, against the bank as it stands now
		bRunBanked = true;
		bLedgerOpen = true;
		// Stage 17 V4: the run reached Payout, so there is no abandoned flight (saved with the statement below)
		NetState.Company.PendingFlight = FCompanyPendingFlight();
		OpeningBank = NetState.Company.Bank;
		OpeningRecord = NetState.Company.Record;
		OpeningEasyCredit = NetState.Company.EasyCredit;
	}
	if (!bLedgerOpen)
	{
		return;	// the company was switched or the bank set by hand after this run was banked
	}

	// A crew of one gets the solo floor (the crew on the statement) [Claude, 19 Dec 2026]
	const bool bSolo = Summary.CrewNames.Num() <= 1;
	FCompanyRunLedger Ledger = ComputeLedger(OpeningBank, Summary.NetProfit, bSolo, Tuning);

	FCompanyRecord Record = OpeningRecord;
	++Record.RunsCompleted;
	if (Summary.RunType != EMissionRunType::Cargo)
	{
		++Record.PassengerRunsCompleted;
	}
	if (Summary.HazardPay > 0)
	{
		++Record.FieldRunsCompleted;
	}
	if (Summary.Rating == ECrewRating::Exemplary)
	{
		++Record.ExemplaryStamps;
	}
	// Pillbox P2: from the opening record, so a rebuilt summary never counts a rock twice
	Record.RocksBusted += FMath::Max(0, Summary.RocksBusted);
	Record.RocksSaved += FMath::Max(0, Summary.RocksSaved);

	FCompanyEasyCredit EasyCredit = OpeningEasyCredit;
	if (Ledger.EasyCredit > 0)
	{
		++EasyCredit.StatementsInDebt;
		EasyCredit.InterestPaid += Ledger.EasyCredit;
	}
	EasyCredit.WrittenOff += Ledger.WrittenOff;

	// Pillbox P3: what this run unlocked in the book, from the opening record (a rebuild gives the same list)
	TTMCatalogue::GetNewlyUnlockedIds(NetState.Company, OpeningRecord, Record, Ledger.NewInCatalogue);
	if (Ledger.NewInCatalogue != NetState.Ledger.NewInCatalogue)
	{
		for (const FName& Id : Ledger.NewInCatalogue)
		{
			const FCatalogueRow* Row = TTMCatalogue::FindRow(Id);
			UE_LOG(LogCompany, Log, TEXT("[Company] %s: %s (%s)."), *NetState.Company.CompanyName,
				Row ? *TTMCatalogue::GetUnlockLine(*Row) : *Id.ToString(), *Id.ToString());
		}
	}

	const bool bSame = CompanyLedgersMatch(Ledger, NetState.Ledger) && CompanyRecordsMatch(Record, NetState.Company.Record)
		&& NetState.Company.Bank == Ledger.Closing && NetState.Company.EasyCredit.InterestPaid == EasyCredit.InterestPaid
		&& NetState.Company.EasyCredit.WrittenOff == EasyCredit.WrittenOff && NetState.Company.EasyCredit.StatementsInDebt == EasyCredit.StatementsInDebt;
	if (bSame)
	{
		return;	// a rebuild that changed nothing the bank sees
	}
	const bool bClosingChanged = !NetState.Ledger.bValid || NetState.Ledger.Closing != Ledger.Closing;
	NetState.Ledger = Ledger;
	NetState.Company.Bank = Ledger.Closing;
	NetState.Company.Record = Record;
	NetState.Company.EasyCredit = EasyCredit;
	CommitNetState();
	WriteSave(TEXT("payout"));
	if (!bClosingChanged)
	{
		UE_LOG(LogCompany, Verbose, TEXT("[Company] Statement rebuilt: the record changed, the closing did not (%d)."), Ledger.Closing);
		return;
	}
	UE_LOG(LogCompany, Log, TEXT("[Company] %s: opening %d + net %d - Easy Credit %d + written off %d = closing %d%s%s (runs %d)."),
		*NetState.Company.CompanyName, Ledger.Opening, Ledger.Net, Ledger.EasyCredit, Ledger.WrittenOff, Ledger.Closing,
		Ledger.bSolo ? TEXT(", solo floor") : TEXT(""), Ledger.bCreditHold ? TEXT(", CREDIT HOLD") : TEXT(""), Record.RunsCompleted);
}

void UCompanyComponent::CommitNetState()
{
	NetState.bCreditHold = NetState.Company.Bank < Tuning.ShopClosedBelow;
	if (const UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && PC->PlayerState)
			{
				NetState.HostName = PC->PlayerState->GetPlayerName();
				break;
			}
		}
	}
	++NetState.ChangeSerial;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	// The host never gets OnRep
	OnCompanyChanged.Broadcast();
}

// ---------------------------------------------------------------------------------------------------------------
// Tests: the sandbox (nothing written while a test runs)

#if !UE_BUILD_SHIPPING
void UCompanyComponent::BeginTestSandbox(const TCHAR* Who)
{
	if (!HasServerAuthority() || bTestSandbox)
	{
		return;
	}
	bTestSandbox = true;
	TestSandboxCompany = NetState.Company;
	TestSandboxSlot = NetState.Slot;
	TestSandboxWho = Who ? Who : TEXT("a");
	UE_LOG(LogCompany, Display, TEXT("[Company] Test sandbox on (%s): %s (slot %d, bank %d) is kept in memory; nothing is saved until it ends."),
		*TestSandboxWho, *NetState.Company.CompanyName, NetState.Slot, NetState.Company.Bank);
}

void UCompanyComponent::EndTestSandbox()
{
	if (!HasServerAuthority() || !bTestSandbox)
	{
		return;
	}
	// The company as it was: this visit's shop state and an open run statement go with it
	ShopResetVisit(TEXT("the test sandbox ended"), false);
	NetState.Company = TestSandboxCompany;
	NetState.Slot = TestSandboxSlot;
	bLedgerOpen = false;
	bTestSandbox = false;
	DebugShopCrewOverride = 0;
	CommitNetState();
	UE_LOG(LogCompany, Display, TEXT("[Company] Test sandbox off (%s): %s is back as it was (bank %d); the save was never written."),
		*TestSandboxWho, *NetState.Company.CompanyName, NetState.Company.Bank);
}

bool UCompanyComponent::DebugSetRecordForTest(const FCompanyRecord& Record)
{
	if (!HasServerAuthority() || !bTestSandbox)
	{
		return false;
	}
	NetState.Company.Record = Record;
	CommitNetState();
	UE_LOG(LogCompany, Log, TEXT("[Company] Test (%s): record set to runs %d, passenger runs %d, field runs %d."), *TestSandboxWho,
		Record.RunsCompleted, Record.PassengerRunsCompleted, Record.FieldRunsCompleted);
	return true;
}

bool UCompanyComponent::DebugBankRunForTest(const FRunSummary& Summary, bool bNewRun)
{
	if (!HasServerAuthority() || (!bTestSandbox && !UTTMCompanySave::IsUsingTestSaves()))
	{
		return false;
	}
	if (bNewRun)
	{
		bRunBanked = false;
		bLedgerOpen = false;
	}
	BankRun(Summary);
	return NetState.Ledger.bValid;
}
#endif

// ---------------------------------------------------------------------------------------------------------------
// Server: slots

bool UCompanyComponent::WriteSave(const TCHAR* Why)
{
	if (!HasServerAuthority() || !UTTMCompanySave::IsValidSlot(NetState.Slot))
	{
		return false;
	}
	if (bTestSandbox)
	{
		// A test runs: the save on disk stays as it was (EndTestSandbox puts the company back)
		UE_LOG(LogCompany, Verbose, TEXT("[Company] Not saved (%s): the %s test sandbox is on."), Why, *TestSandboxWho);
		return true;
	}
	UTTMCompanySave* Save = NewObject<UTTMCompanySave>(GetTransientPackage());
	Save->Company = NetState.Company;
	const bool bOk = Save->WriteSlot(NetState.Slot);
	// Everyone sees whether the bank on screen is on disk (the strip's NOT SAVED tag)
	if (NetState.bSaveFailed == bOk)
	{
		NetState.bSaveFailed = !bOk;
		CommitNetState();
	}
	if (bOk)
	{
		UE_LOG(LogCompany, Log, TEXT("[Company] Saved %s to %s (%s): bank %d."), *NetState.Company.CompanyName,
			*UTTMCompanySave::GetSlotName(NetState.Slot), Why, NetState.Company.Bank);
	}
	else
	{
		UE_LOG(LogCompany, Error, TEXT("[Company] Could not save %s to %s (%s)."), *NetState.Company.CompanyName,
			*UTTMCompanySave::GetSlotName(NetState.Slot), Why);
		++SaveFailures;
		// A command's own reply says it (the HUD keeps only the newest notice); a save with no reply (start-up, Payout:
		// the strip shows NOT SAVED too, as notices draw behind the results card) gets the notice
		if (!bInDebugCommand)
		{
			TTMCompanyLocal::CompanyTellHost(GetWorld(), FString::Printf(TEXT("[Company] Company save failed: the bank (%s) is NOT saved (disk?)."),
				*TTMCompanyLocal::CompanyMoney(NetState.Company.Bank)), TTMCompanyLocal::CompanyTellHostTries);
		}
	}
	return bOk;
}

void UCompanyComponent::ServerReloadForSaveFiles(const TCHAR* Why)
{
	if (!HasServerAuthority())
	{
		return;
	}
	if (bTestSandbox)
	{
		UE_LOG(LogCompany, Warning, TEXT("[Company] The %s test sandbox is dropped: the save files changed."), *TestSandboxWho);
		bTestSandbox = false;
		DebugShopCrewOverride = 0;
	}
	if (bLedgerOpen)
	{
		UE_LOG(LogCompany, Warning, TEXT("[Company] This run's statement is dropped (%s): it banks into no company."), Why);
	}
	ShopResetVisit(Why, false);
	bLedgerOpen = false;
	NetState.Ledger = FCompanyRunLedger();
	NetState.Slot = 0;
	NetState.Company = FCompanyData();
	LoadActiveCompany();
	CommitNetState();
	TTMCompanyLocal::CompanyTellHost(GetWorld(), FString::Printf(TEXT("[Company] %s: %s, bank %s (%s)."), Why, *NetState.Company.CompanyName,
		*TTMCompanyLocal::CompanyMoney(NetState.Company.Bank), *UTTMCompanySave::GetSlotName(NetState.Slot)), TTMCompanyLocal::CompanyTellHostTries);
}

void UCompanyComponent::LoadActiveCompany()
{
	// The one line that says which files this session reads and writes
	UE_LOG(LogCompany, Display, TEXT("[Company] Active %s"), *UTTMCompanySave::DescribeSaveFiles());
	FString Why;
	const int32 Slot = UTTMCompanySave::FindMostRecentSlot();
	if (Slot != 0 && LoadCompany(Slot, Why))
	{
		return;
	}
	if (Slot != 0)
	{
		UE_LOG(LogCompany, Warning, TEXT("[Company] %s"), *Why);
	}
	// No company on this machine yet: the debug default (until the main menu's company screen exists)
	for (int32 Free = 1; Free <= TTMCompany::CompanySlotCount; ++Free)
	{
		if (!UTTMCompanySave::DoesSlotExist(Free))
		{
			if (MakeNewCompany(Free, UTTMCompanySave::GetDefaultCompanyName(), Why))
			{
				return;
			}
			break;
		}
	}
	UE_LOG(LogCompany, Error, TEXT("[Company] No company could be loaded or made (%s): the bank is not saved this session."), *Why);
	TTMCompanyLocal::CompanyTellHost(GetWorld(), TEXT("[Company] No company could be loaded or made: runs are NOT banked or saved this session."),
		TTMCompanyLocal::CompanyTellHostTries);
}

bool UCompanyComponent::LoadCompany(int32 Slot, FString& OutWhy)
{
	const UTTMCompanySave* Save = UTTMCompanySave::LoadSlot(Slot);
	if (!Save)
	{
		OutWhy = FString::Printf(TEXT("slot %d has no company"), Slot);
		return false;
	}
	NetState.Slot = Slot;
	NetState.Company = Save->Company;
	// R2: an order or a return of the old company never carries over
	ShopResetVisit(TEXT("company switched"), false);
	if (NetState.Company.CompanyName.IsEmpty())
	{
		NetState.Company.CompanyName = UTTMCompanySave::GetDefaultCompanyName();
	}
	// A run already banked into the old company stays there: rebuilds no longer move this one, and its ledger leaves the
	// screen (it was the old company's)
	bLedgerOpen = false;
	NetState.Ledger = FCompanyRunLedger();
	++LoadSerial;
	// Stage 17 V4: a flight that never reached Payout (the host quit or crashed) is billed now as "Abandoned flight"
	// (V4 review: not in PIE, editor or test worlds unless the cvar is on, as the write; the next refresh drops the record)
	const FCompanyPendingFlight Abandoned = NetState.Company.PendingFlight;
	const bool bApplyAbandoned = IsAbandonedFlightBilled(this);
	if (Abandoned.bValid && !bApplyAbandoned)
	{
		UE_LOG(LogCompany, Log, TEXT("[Company] Abandoned flight (%s, bill %d) not applied in this world (ttm.Company.AbandonedFlightInEditor 0): dropped at the next refresh."),
			*Abandoned.ContractName, Abandoned.Amount);
	}
	const FCompanyRunLedger AbandonedLedger = bApplyAbandoned ? ApplyAbandonedFlight(NetState.Company, Tuning) : FCompanyRunLedger();
	CommitNetState();
	WriteSave(TEXT("load: now the active company"));
	if (AbandonedLedger.bValid)
	{
		UE_LOG(LogCompany, Log, TEXT("[Company] Abandoned flight (%s, crew %s): bill %d, opening %d - Easy Credit %d + written off %d = closing %d. SEE ME."),
			*Abandoned.ContractName, *FString::Join(Abandoned.CrewNames, TEXT(", ")), Abandoned.Amount, AbandonedLedger.Opening,
			AbandonedLedger.EasyCredit, AbandonedLedger.WrittenOff, AbandonedLedger.Closing);
		TTMCompanyLocal::CompanyTellHost(GetWorld(), FString::Printf(TEXT("[Company] Abandoned flight: %s billed %s. SEE ME. Bank %s."),
			*Abandoned.ContractName, *TTMCompanyLocal::CompanyMoney(Abandoned.Amount), *TTMCompanyLocal::CompanyMoney(AbandonedLedger.Closing)),
			TTMCompanyLocal::CompanyTellHostTries);
	}
	UE_LOG(LogCompany, Log, TEXT("[Company] Flying for %s (slot %d): bank %d, %d runs."), *NetState.Company.CompanyName, Slot,
		NetState.Company.Bank, NetState.Company.Record.RunsCompleted);
	return true;
}

bool UCompanyComponent::MakeNewCompany(int32 Slot, const FString& Name, FString& OutWhy)
{
	if (!UTTMCompanySave::IsValidSlot(Slot))
	{
		OutWhy = FString::Printf(TEXT("no slot %d (1-%d)"), Slot, TTMCompany::CompanySlotCount);
		return false;
	}
	if (UTTMCompanySave::DoesSlotExist(Slot))
	{
		OutWhy = FString::Printf(TEXT("slot %d already has a company (CompanyDelete %d first)"), Slot, Slot);
		return false;
	}
	const FString Trimmed = Name.TrimStartAndEnd().Left(TTMCompany::CompanyNameMaxLength);
	NetState.Slot = Slot;
	NetState.Company = FCompanyData();
	ShopResetVisit(TEXT("company switched"), false);
	NetState.Company.CompanyName = Trimmed.IsEmpty() ? UTTMCompanySave::GetDefaultCompanyName() : Trimmed;
	NetState.Company.Bank = Tuning.StartingBalance;
	bLedgerOpen = false;
	NetState.Ledger = FCompanyRunLedger();
	++LoadSerial;
	CommitNetState();
	UE_LOG(LogCompany, Log, TEXT("[Company] New company %s in slot %d: Gibby's start-up float %d."), *NetState.Company.CompanyName, Slot,
		NetState.Company.Bank);
	// A failed write keeps the new company active (in memory) and warns (bSaveFailed, the notice or the command's reply);
	// every later change tries the save again [Claude, 19 Dec 2026]
	WriteSave(TEXT("new company"));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Debug

void UCompanyComponent::GetDebugLines(TArray<FString>& OutLines) const
{
#if !UE_BUILD_SHIPPING
	using namespace TTMCompanyLocal;

	const FCompanyData& Company = NetState.Company;
	OutLines.Add(FString::Printf(TEXT("%s (slot %d) | bank %s%s%s"), *Company.CompanyName, NetState.Slot, *CompanyMoney(Company.Bank),
		NetState.bCreditHold ? TEXT(" | CREDIT HOLD") : TEXT(""), NetState.bSaveFailed ? TEXT(" | NOT SAVED (the last save failed)") : TEXT("")));
	OutLines.Add(FString::Printf(TEXT("Record: %d runs, %d passenger, %d field, %d EXEMPLARY | Easy Credit: %d statements in debt, %s paid, %s written off"),
		Company.Record.RunsCompleted, Company.Record.PassengerRunsCompleted, Company.Record.FieldRunsCompleted, Company.Record.ExemplaryStamps,
		Company.EasyCredit.StatementsInDebt, *CompanyMoney(Company.EasyCredit.InterestPaid), *CompanyMoney(Company.EasyCredit.WrittenOff)));
	const FCompanyRunLedger& Ledger = NetState.Ledger;
	if (Ledger.bValid)
	{
		OutLines.Add(FString::Printf(TEXT("Ledger: opening %s + net %s - Easy Credit %s + written off %s = closing %s (floor %s%s)"),
			*CompanyMoney(Ledger.Opening), *CompanyMoney(Ledger.Net), *CompanyMoney(Ledger.EasyCredit), *CompanyMoney(Ledger.WrittenOff),
			*CompanyMoney(Ledger.Closing), *CompanyMoney(Ledger.Floor), Ledger.bSolo ? TEXT(", solo") : TEXT("")));
	}
	else
	{
		OutLines.Add(TEXT("Ledger: this run is not banked yet (Payout banks it)."));
	}
	for (const FName& Id : Ledger.NewInCatalogue)
	{
		const FCatalogueRow* Row = TTMCatalogue::FindRow(Id);
		OutLines.Add(FString::Printf(TEXT("Ledger: %s (%s)"), Row ? *TTMCatalogue::GetUnlockLine(*Row) : TEXT("NEW IN THE CATALOGUE"), *Id.ToString()));
	}
	const FCompanyPendingFlight& Pending = Company.PendingFlight;
	OutLines.Add(Pending.bValid
		? FString::Printf(TEXT("Abandoned-flight bill if the host quits now: %s (%s, crew %s)"), *CompanyMoney(Pending.Amount), *Pending.ContractName,
			*FString::Join(Pending.CrewNames, TEXT(", ")))
		: (IsAbandonedFlightBilled(this) ? FString(TEXT("Abandoned-flight bill: none (not in flight)"))
			: FString(TEXT("Abandoned-flight bill: off in PIE, editor and test worlds (ttm.Company.AbandonedFlightInEditor 1 turns it on)"))));
#endif
}

void UCompanyComponent::RunDebugCommand(const FString& Command, const FString& Args, APlayerController* By, TArray<FString>& OutLines)
{
	using namespace TTMCompanyLocal;

#if !UE_BUILD_SHIPPING
	if (!HasServerAuthority())
	{
		return;
	}
	// Changing the company is the listen-server host's call; the list and a run's test fee are open to everyone
	if (CompanyIsHostOnlyCommand(Command) && !(By && By->IsLocalController()))
	{
		OutLines.Add(TEXT("Only the host can change the company."));
		return;
	}
	// A save that fails inside this command is reported on the command's own reply (the line the host sees)
	TGuardValue<bool> InCommandGuard(bInDebugCommand, true);
	const int32 FailuresBefore = SaveFailures;
	ON_SCOPE_EXIT
	{
		if (SaveFailures != FailuresBefore && OutLines.Num() > 0)
		{
			OutLines[0] += TEXT(" (NOT SAVED: the save failed)");
		}
	};
	// R2: WishBookList, WishBookOrder, WishBookSign, WishBookCancel, WishBookReturn, HangarOpen, Give, Take
	if (RunShopDebugCommand(Command, Args, By, OutLines))
	{
		return;
	}
	FString Why;
	if (Command.Equals(TEXT("List"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("Status"), ESearchCase::IgnoreCase))
	{
		GetDebugLines(OutLines);
		for (int32 Slot = 1; Slot <= TTMCompany::CompanySlotCount; ++Slot)
		{
			const UTTMCompanySave* Save = UTTMCompanySave::LoadSlot(Slot);
			OutLines.Add(Save
				? FString::Printf(TEXT("Slot %d%s: %s | bank %s | %d runs | saved %s UTC"), Slot, Slot == NetState.Slot ? TEXT(" (active)") : TEXT(""),
					*Save->Company.CompanyName, *CompanyMoney(Save->Company.Bank), Save->Company.Record.RunsCompleted,
					*Save->LastSavedUtc.ToString(TEXT("%Y-%m-%d %H:%M:%S")))
				: FString::Printf(TEXT("Slot %d: empty"), Slot));
		}
		return;
	}
	if (Command.Equals(TEXT("New"), ESearchCase::IgnoreCase))
	{
		FString SlotText;
		FString Name;
		if (!Args.TrimStartAndEnd().Split(TEXT(" "), &SlotText, &Name))
		{
			SlotText = Args;
		}
		const int32 Slot = CompanyParseSlot(SlotText);
		if (Slot == 0)
		{
			OutLines.Add(TEXT("CompanyNew <slot 1-3> [name]"));
			return;
		}
		if (!MakeNewCompany(Slot, Name, Why))
		{
			OutLines.Add(FString::Printf(TEXT("Refused: %s."), *Why));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("New company %s in slot %d, bank %s. Now flying for it."), *NetState.Company.CompanyName, Slot,
				*CompanyMoney(NetState.Company.Bank)));
		}
		return;
	}
	if (Command.Equals(TEXT("Load"), ESearchCase::IgnoreCase))
	{
		const int32 Slot = CompanyParseSlot(Args);
		if (Slot == 0)
		{
			OutLines.Add(TEXT("CompanyLoad <slot 1-3>"));
			return;
		}
		OutLines.Add(LoadCompany(Slot, Why)
			? FString::Printf(TEXT("Flying for %s (slot %d), bank %s."), *NetState.Company.CompanyName, Slot, *CompanyMoney(NetState.Company.Bank))
			: FString::Printf(TEXT("Refused: %s."), *Why));
		return;
	}
	if (Command.Equals(TEXT("Rename"), ESearchCase::IgnoreCase))
	{
		const FString Name = Args.TrimStartAndEnd().Left(TTMCompany::CompanyNameMaxLength);
		if (Name.IsEmpty() || NetState.Slot == 0)
		{
			OutLines.Add(TEXT("CompanyRename <name> (renames the active company)"));
			return;
		}
		NetState.Company.CompanyName = Name;
		CommitNetState();
		WriteSave(TEXT("rename"));
		OutLines.Add(FString::Printf(TEXT("Renamed: %s."), *Name));
		return;
	}
	if (Command.Equals(TEXT("Delete"), ESearchCase::IgnoreCase))
	{
		const int32 Slot = CompanyParseSlot(Args);
		if (Slot == 0)
		{
			OutLines.Add(TEXT("CompanyDelete <slot 1-3>"));
		}
		else if (Slot == NetState.Slot)
		{
			OutLines.Add(TEXT("Refused: that is the company you are flying for (CompanyLoad another first)."));
		}
		else
		{
			OutLines.Add(UTTMCompanySave::DeleteSlot(Slot) ? FString::Printf(TEXT("Slot %d deleted."), Slot)
				: FString::Printf(TEXT("Slot %d has no company."), Slot));
		}
		return;
	}
	if (Command.Equals(TEXT("Bank"), ESearchCase::IgnoreCase))
	{
		int32 Credits = 0;
		if (!CompanyParseCredits(Args, Credits) || NetState.Slot == 0)
		{
			OutLines.Add(TEXT("CompanyBank <credits> (sets the active company's bank, for tests)"));
			return;
		}
		NetState.Company.Bank = Credits;
		// Set by hand: a rebuild of this run's statement no longer moves the bank
		bLedgerOpen = false;
		CommitNetState();
		WriteSave(TEXT("CompanyBank"));
		OutLines.Add(FString::Printf(TEXT("Bank set to %s%s."), *CompanyMoney(Credits), NetState.bCreditHold ? TEXT(" (CREDIT HOLD)") : TEXT("")));
		return;
	}
	if (Command.Equals(TEXT("TestFee"), ESearchCase::IgnoreCase))
	{
		int32 Credits = 0;
		UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		if (!CompanyParseCredits(Args, Credits) || Credits <= 0 || !Director)
		{
			OutLines.Add(TEXT("CompanyTestFee <credits> (a fee line on this run's statement, to force a loss)"));
			return;
		}
		if (Director->GetCurrentPhase() == EMissionPhase::None || Director->GetCurrentPhase() == EMissionPhase::Complete)
		{
			OutLines.Add(TEXT("Refused: no run open (start a mission; Complete is closed)."));
			return;
		}
		Director->RecordFee(Director->GetCurrentPhase(), LOCTEXT("TestFee", "Test fee (CompanyTestFee)"), Credits, EMissionFeeCategory::Other);
		OutLines.Add(FString::Printf(TEXT("Fee of %s on this run's statement."), *CompanyMoney(Credits)));
		return;
	}
	OutLines.Add(TEXT("Company commands: CompanyList, CompanyNew <slot> [name], CompanyLoad <slot>, CompanyRename <name>, CompanyDelete <slot>, CompanyBank <n> (host only), CompanyTestFee <n>; R2: WishBookList, WishBookOrder <id>, WishBookSign, WishBookCancel, WishBookReturn <id>, HangarOpen, CompanyGive <id>, CompanyTake <id> (host only)"));
#endif
}

#if !UE_BUILD_SHIPPING
namespace TTMCompanyLocal
{
	/** TTM.CompanyBank <credits>: the console alias of CompanyBank, through this machine's own controller (a client's goes
	 *  to the server through its Server RPC). */
	FAutoConsoleCommandWithWorldAndArgs GTTMCompanyBankCmd(
		TEXT("TTM.CompanyBank"),
		TEXT("TTM.CompanyBank <credits>: sets the active company's bank (server, saved). Any machine."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			AToTheMoonPlayerController* PC = (World && GEngine) ? Cast<AToTheMoonPlayerController>(GEngine->GetFirstLocalPlayerController(World)) : nullptr;
			if (!PC)
			{
				UE_LOG(LogCompany, Display, TEXT("[Company] TTM.CompanyBank: no local player controller in this world."));
				return;
			}
			PC->CompanyBank(Args.Num() > 0 ? Args[0] : FString());
		}));
}
#endif

#undef LOCTEXT_NAMESPACE
