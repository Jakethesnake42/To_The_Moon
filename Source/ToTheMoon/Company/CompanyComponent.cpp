// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/CompanyComponent.h"
#include "Company/TTMCompanySave.h"
#include "Payout/PayoutComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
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
			&& A.bCreditHold == B.bCreditHold;
	}

	bool CompanyRecordsMatch(const FCompanyRecord& A, const FCompanyRecord& B)
	{
		return A.RunsCompleted == B.RunsCompleted && A.PassengerRunsCompleted == B.PassengerRunsCompleted
			&& A.FieldRunsCompleted == B.FieldRunsCompleted && A.ExemplaryStamps == B.ExemplaryStamps
			&& A.PlatesWelded == B.PlatesWelded && A.SpacewalksCompleted == B.SpacewalksCompleted && A.RocksBusted == B.RocksBusted;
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

	FString CompanyMoney(int32 Amount)
	{
		return FText::AsNumber(Amount).ToString();
	}

	/** How often, and how many times, a host warning waits for the host's controller (BeginPlay can run before it). */
	constexpr float CompanyTellHostRetrySeconds = 0.5f;
	constexpr int32 CompanyTellHostTries = 20;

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
}

void UCompanyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AActor* Owner = GetOwner();
	if (UMissionDirectorComponent* Director = (bDirectorBound && Owner) ? Owner->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UCompanyComponent::HandleMissionStarted);
	}
	if (UPayoutComponent* Payout = (bPayoutBound && Owner) ? Owner->FindComponentByClass<UPayoutComponent>() : nullptr)
	{
		Payout->OnRunSummaryChanged.RemoveDynamic(this, &UCompanyComponent::HandleRunSummaryChanged);
	}
	bDirectorBound = false;
	bPayoutBound = false;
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

// ---------------------------------------------------------------------------------------------------------------
// Server: the run into the bank

void UCompanyComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// A new run: the last statement is closed (the results screen closes on every machine)
	bRunBanked = false;
	bLedgerOpen = false;
	if (NetState.Ledger.bValid)
	{
		NetState.Ledger = FCompanyRunLedger();
		CommitNetState();
	}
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
	const FCompanyRunLedger Ledger = ComputeLedger(OpeningBank, Summary.NetProfit, bSolo, Tuning);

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

	FCompanyEasyCredit EasyCredit = OpeningEasyCredit;
	if (Ledger.EasyCredit > 0)
	{
		++EasyCredit.StatementsInDebt;
		EasyCredit.InterestPaid += Ledger.EasyCredit;
	}
	EasyCredit.WrittenOff += Ledger.WrittenOff;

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
	++NetState.ChangeSerial;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	// The host never gets OnRep
	OnCompanyChanged.Broadcast();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: slots

bool UCompanyComponent::WriteSave(const TCHAR* Why)
{
	if (!HasServerAuthority() || !UTTMCompanySave::IsValidSlot(NetState.Slot))
	{
		return false;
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

void UCompanyComponent::LoadActiveCompany()
{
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
	if (NetState.Company.CompanyName.IsEmpty())
	{
		NetState.Company.CompanyName = UTTMCompanySave::GetDefaultCompanyName();
	}
	// A run already banked into the old company stays there: rebuilds no longer move this one, and its ledger leaves the
	// screen (it was the old company's)
	bLedgerOpen = false;
	NetState.Ledger = FCompanyRunLedger();
	CommitNetState();
	WriteSave(TEXT("load: now the active company"));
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
	NetState.Company.CompanyName = Trimmed.IsEmpty() ? UTTMCompanySave::GetDefaultCompanyName() : Trimmed;
	NetState.Company.Bank = Tuning.StartingBalance;
	bLedgerOpen = false;
	NetState.Ledger = FCompanyRunLedger();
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
	OutLines.Add(TEXT("Company commands: CompanyList, CompanyNew <slot> [name], CompanyLoad <slot>, CompanyRename <name>, CompanyDelete <slot>, CompanyBank <n> (host only), CompanyTestFee <n>"));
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
