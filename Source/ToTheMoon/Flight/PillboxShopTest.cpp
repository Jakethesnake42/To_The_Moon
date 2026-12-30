// Copyright Epic Games, Inc. All Rights Reserved.

// Headless Pillbox P3 shop test (not in Shipping), gameplay-coder (Docs/RewardLoop_Plan.md "Pillbox build spec", P3):
//   ttm.PillboxShopTest <host|client|latehost|lateclient> [quit]   (Tools/Tests/flight/pillbox_shop_headless.sh)
// On -game -nullrhi -unattended listen servers of Lvl_CargoRun. The host uses the -unattended TEST company saves
// (TTM_Test_Company_<n>, never the real ones): company 2 is deleted and made again, company 1 is a scratch one. Run it
// ALONE (the test saves are shared). Statements are banked through UCompanyComponent::DebugBankRunForTest (no run is
// flown; ttm.HazardPayTest runs covers the real Payout path, where a TOTAL LOSS pays no hazard pay).
//   host / client (2 players; the host waits for the client):
//     - the row: InShop 1, 7,500, FieldRunsCompleted 3, its UnlockNote; a fresh company: locked "0/3", not fitted;
//     - statements: hazard pay, hazard pay, a TOTAL LOSS (no hazard pay), hazard pay: field runs 1, 2, 2, 3; the ledger's
//       NEW IN THE CATALOGUE line for UPG_Pillbox on the fourth only, the same after a rebuild of it, not on the fifth;
//       the client sees the line (the same text) and the page unlocked;
//     - the Hangar: ordered and countersigned (paid 7,500), fitted live on both machines ("Fitted: Rock-Buster Pillbox");
//     - the client mans it; RETURN before the gate: the gunner is put down before the parts hide (the host checks every
//       frame), refunded, the cap back on both;
//     - bought again, manned; a mission restart: the gunner is put down, the parts stay (owned);
//     - manned; CompanyLoad of the same company: the gunner is put down, the parts stay; CompanyLoad 1 (owns nothing):
//       the parts hide; CompanyLoad 2 again: from disk, owned, fitted, no NEW IN THE CATALOGUE line; one more hazard-pay
//       statement: still no line.
//   latehost / lateclient: the host unlocks and buys it alone, restarts the mission, says "SHOPLATE ready" and waits for
//     a joiner; the late joiner sees the parts with no fit line (no puff), owned, no gunner, no unlock line.
// One "SHOPTEST PASS|FAIL <role>" line at the end of each process; SHOPTEST ok / BAD lines per check.

#if !UE_BUILD_SHIPPING

#include "Flight/PillboxTurret.h"
#include "Company/Catalogue.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Company/TTMCompanySave.h"
#include "Company/UpgradeFit.h"
#include "Payout/PayoutTypes.h"
#include "Vitals/CrewSpectate.h"
#include "ToTheMoonGameMode.h"
#include "Containers/Ticker.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/OutputDeviceRedirector.h"

namespace TTMPillboxShopTestLocal
{
	constexpr double ShopTestTimeoutSeconds = 600.0;
	constexpr double ShopTestWaitSeconds = 60.0;
	constexpr double ShopTestManEverySeconds = 4.0;
	constexpr double ShopTestJoinSeconds = 240.0;
	const TCHAR* const ShopTestKeyB = TEXT("pillboxshop-b");
	const TCHAR* const ShopTestUnlockLine = TEXT("NEW IN THE CATALOGUE: the Rock-Buster Pillbox! (Gibby noticed the dents.)");
	constexpr int32 ShopTestBank = 20000;
	constexpr int32 ShopTestPrice = 7500;

	class FShopTestRun
	{
	public:
		FShopTestRun(UWorld* InWorld, const FString& InRole, bool bInQuit) : World(InWorld), Role(InRole), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FShopTestRun::Tick));
			UE_LOG(LogPillbox, Display, TEXT("SHOPTEST started (%s)"), *Role);
		}
		~FShopTestRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }
		static TUniquePtr<FShopTestRun>& Active() { static TUniquePtr<FShopTestRun> Run; return Run; }

	private:
		TWeakObjectPtr<UWorld> World;
		FString Role;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		int32 Step = 0;
		double StepAt = 0.0;
		double WaitUntil = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bDone = false;
		/** Host: a frame where the parts were hidden while a gunner still sat in the dome. */
		bool bWatchOrder = false;
		int32 HiddenWithGunnerFrames = 0;
		double NextManAt = 0.0;

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogPillbox, Display, TEXT("SHOPTEST %s %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *Role, *What);
		}

		bool Finish()
		{
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogPillbox, Display, TEXT("SHOPTEST %s %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Role, Checks, Bad);
			bDone = true;
			if (UWorld* W = World.Get(); W && W->GetNetMode() != NM_Client)
			{
				if (UCompanyComponent* Company = UCompanyComponent::Get(W))
				{
					Company->DebugShopCrewOverride = 0;
				}
			}
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		void Exec(UWorld& W, const FString& Command)
		{
			UE_LOG(LogPillbox, Display, TEXT("SHOPTEST exec %s: %s"), *Role, *Command);
			if (APlayerController* PC = W.GetFirstPlayerController())
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Next(double Now, double Wait = 0.0)
		{
			++Step;
			StepAt = Now;
			WaitUntil = Now + Wait;
		}

		/** Waits for bCondition (true: go on); after ShopTestWaitSeconds a BAD line and the end. */
		bool Await(bool bCondition, double Now, const TCHAR* What, bool& bOutFailed)
		{
			bOutFailed = false;
			if (bCondition)
			{
				return true;
			}
			if (Now - StepAt > ShopTestWaitSeconds)
			{
				Check(false, FString::Printf(TEXT("timed out waiting for %s (step %d)"), What, Step));
				bOutFailed = true;
			}
			return false;
		}

		static APillboxTurret* SpawnOnCap(UWorld& W)
		{
			for (TActorIterator<AStaticMeshActor> It(&W); It; ++It)
			{
				const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
				if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == TEXT("SM_ShipExt_PillboxCap"))
				{
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					return W.SpawnActor<APillboxTurret>(APillboxTurret::StaticClass(), It->GetActorTransform(), Params);
				}
			}
			return nullptr;
		}

		static bool LedgerHasPillbox(const UCompanyComponent& Company)
		{
			return Company.GetNetState().Ledger.bValid && Company.GetNetState().Ledger.NewInCatalogue.Contains(TTMUpgrades::Pillbox());
		}

		static FString Describe(const UCompanyComponent& Company, const APillboxTurret& Turret)
		{
			const FCompanyNetState& Net = Company.GetNetState();
			return FString::Printf(TEXT("slot %d, bank %d, field runs %d, owned %s, fitted here %s, gunner %s, ledger %s with %d new"), Net.Slot,
				Net.Company.Bank, Net.Company.Record.FieldRunsCompleted, Net.Company.OwnedIds.Contains(TTMUpgrades::Pillbox()) ? TEXT("yes") : TEXT("no"),
				Turret.IsFittedHere() ? TEXT("yes") : TEXT("no"), Turret.GetGunner() ? TEXT("seated") : TEXT("none"), Net.Ledger.bValid ? TEXT("valid") : TEXT("none"),
				Net.Ledger.NewInCatalogue.Num());
		}

		/** Host: a statement banked as a new run (or a rebuild of the last one). */
		bool Bank(UCompanyComponent& Company, int32 HazardPay, bool bTotalLoss, bool bNewRun)
		{
			FRunSummary Summary;
			Summary.bBuilt = true;
			Summary.RunType = EMissionRunType::Cargo;
			Summary.CrewNames = { TEXT("Host"), TEXT("Client") };
			Summary.HazardPay = HazardPay;
			Summary.bCrewLost = bTotalLoss;
			Summary.NetProfit = 0;
			return Company.DebugBankRunForTest(Summary, bNewRun);
		}

		bool ShopAct(UWorld& W, UCompanyComponent& Company, EWishBookAction Action, bool bAsB, FString& OutLine)
		{
			APlayerController* PC = W.GetFirstPlayerController();
			const FString Key = bAsB ? FString(ShopTestKeyB) : UCrewLossSubsystem::GetPlayerKey(PC ? PC->PlayerState.Get() : nullptr);
			const FString Name = bAsB ? FString(TEXT("Bee")) : (PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString(TEXT("Host")));
			bool bMoney = false;
			return Company.ServerShopAction(Action, Action == EWishBookAction::Countersign ? NAME_None : TTMUpgrades::Pillbox(), Key, Name, !bAsB, OutLine, bMoney);
		}

		/** Host: order the pillbox and have "Bee" countersign it (a crew of two). */
		void Buy(UWorld& W, UCompanyComponent& Company, const TCHAR* What)
		{
			FString Line;
			Company.DebugShopCrewOverride = 2;
			const bool bOrdered = ShopAct(W, Company, EWishBookAction::Order, false, Line);
			const bool bPending = Company.GetNetState().PendingOrder.bValid;
			FString SignLine;
			const bool bSigned = ShopAct(W, Company, EWishBookAction::Countersign, true, SignLine);
			const FCompanyNetState& Net = Company.GetNetState();
			Check(bOrdered && bPending && bSigned && Net.Company.OwnedIds.Contains(TTMUpgrades::Pillbox()) && Net.Company.Bank == ShopTestBank - ShopTestPrice,
				FString::Printf(TEXT("%s: ordered (pending %s), countersigned, paid 7,500 (bank %d), owned (%s / %s)"), What, bPending ? TEXT("yes") : TEXT("no"),
					Net.Company.Bank, *Line, *SignLine));
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			if (!W || bDone)
			{
				return false;
			}
			const double Now = W->GetTimeSeconds();
			if (Now > ShopTestTimeoutSeconds)
			{
				Check(false, FString::Printf(TEXT("timed out in step %d"), Step));
				return Finish();
			}
			APlayerController* PC = W->GetFirstPlayerController();
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			UCompanyComponent* Company = UCompanyComponent::Get(W);
			UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(W);
			APillboxTurret* Turret = APillboxTurret::Get(W);
			const bool bServer = W->GetNetMode() != NM_Client;
			if (Now < 4.0 || !PC || !Me || !Company || !Fit || Company->GetNetState().Slot == 0 || !Fit->IsSeeded())
			{
				return true;
			}
			if (!Turret)
			{
				if (bServer)
				{
					Turret = SpawnOnCap(*W);
					Check(Turret != nullptr, TEXT("no APillboxTurret in the level: spawned one on the cap"));
					if (!Turret)
					{
						return Finish();
					}
					WaitUntil = Now + 1.0;
				}
				return true;
			}
			// The return's order, every frame on the host: never hidden with a gunner still in the dome
			if (bServer && bWatchOrder && !Turret->IsFittedHere() && Turret->GetGunner())
			{
				++HiddenWithGunnerFrames;
			}
			if (Now < WaitUntil)
			{
				return true;
			}
			if (Role == TEXT("host") || Role == TEXT("latehost"))
			{
				return TickHost(*W, *PC, *Company, *Fit, *Turret, Now);
			}
			if (Role == TEXT("client"))
			{
				return TickClient(*W, Me, *Company, *Fit, *Turret, Now);
			}
			if (Role == TEXT("lateclient"))
			{
				return TickLateClient(*Company, *Fit, *Turret, Now);
			}
			Check(false, FString::Printf(TEXT("unknown role %s"), *Role));
			return Finish();
		}

		// ---- The host ----

		bool TickHost(UWorld& W, APlayerController& PC, UCompanyComponent& Company, UUpgradeFitSubsystem& Fit, APillboxTurret& Turret, double Now)
		{
			const bool bLate = Role == TEXT("latehost");
			const FCompanyNetState& Net = Company.GetNetState();
			const FName Pillbox = TTMUpgrades::Pillbox();
			bool bFailed = false;
			switch (Step)
			{
			case 0:
				if (!bLate && !(W.GetGameState() && W.GetGameState()->PlayerArray.Num() >= 2))
				{
					if (Now > ShopTestJoinSeconds)
					{
						Check(false, TEXT("no client joined"));
						return Finish();
					}
					return true;
				}
				if (!UTTMCompanySave::IsUsingTestSaves())
				{
					Check(false, TEXT("refused: test saves are off (run -unattended or set ttm.Company.TestSaves 1)"));
					return Finish();
				}
				Exec(W, TEXT("ttm.Upgrade.Force pillbox auto"));
				if (Net.Slot == 2)
				{
					Exec(W, TEXT("CompanyLoad 1"));
					Exec(W, TEXT("CompanyNew 1 Pillbox Shop Scratch"));
				}
				Exec(W, TEXT("CompanyDelete 2"));
				Exec(W, TEXT("CompanyNew 2 Pillbox Shop Test"));
				Exec(W, FString::Printf(TEXT("CompanyBank %d"), ShopTestBank));
				// The joiner's world gets a few seconds before the first statements (its checks start 4 s in)
				Next(Now, bLate ? 1.5 : 8.0);
				return true;
			case 1:
			{
				const FCatalogueRow* Row = TTMCatalogue::FindRow(Pillbox);
				Check(Row && Row->InShop == 1 && Row->Price == ShopTestPrice && Row->UnlockType == TEXT("FieldRunsCompleted") && Row->UnlockCount == 3,
					FString::Printf(TEXT("the row (%s): InShop %d, %d, %s %d"), *TTMCatalogue::GetSourceName(), Row ? Row->InShop : -1, Row ? Row->Price : -1,
						Row ? *Row->UnlockType : TEXT("?"), Row ? Row->UnlockCount : -1));
				Check(Row && TTMCatalogue::GetUnlockLine(*Row) == ShopTestUnlockLine,
					FString::Printf(TEXT("the unlock line \"%s\""), Row ? *TTMCatalogue::GetUnlockLine(*Row) : TEXT("?")));
				FWishBookItemView View;
				const bool bView = TTMCatalogue::BuildItemView(&W, Pillbox, View);
				Check(Net.Slot == 2 && Net.Company.Record.FieldRunsCompleted == 0 && Net.Company.Bank == ShopTestBank && bView && View.bLocked && !View.bOwned
					&& View.Progress.Contains(TEXT("0/3")) && !Turret.IsFittedHere(),
					FString::Printf(TEXT("a fresh company: locked \"%s\", not fitted (%s)"), *View.Progress, *Describe(Company, Turret)));
				// Hazard pay, hazard pay, a TOTAL LOSS, hazard pay
				const int32 Pays[] = { 100, 40, 0, 100 };
				const int32 WantRuns[] = { 1, 2, 2, 3 };
				for (int32 Index = 0; Index < 4; ++Index)
				{
					const bool bBanked = Bank(Company, Pays[Index], Pays[Index] == 0, true);
					const bool bNew = LedgerHasPillbox(Company);
					Check(bBanked && Net.Company.Record.FieldRunsCompleted == WantRuns[Index] && bNew == (Index == 3),
						FString::Printf(TEXT("statement %d (hazard pay %d%s): field runs %d (want %d), NEW IN THE CATALOGUE %s (want %s)"), Index + 1, Pays[Index],
							Pays[Index] == 0 ? TEXT(", TOTAL LOSS") : TEXT(""), Net.Company.Record.FieldRunsCompleted, WantRuns[Index], bNew ? TEXT("yes") : TEXT("no"),
							Index == 3 ? TEXT("yes") : TEXT("no")));
				}
				Bank(Company, 100, false, false);
				const int32 Lines = Net.Ledger.NewInCatalogue.FilterByPredicate([Pillbox](const FName& Id) { return Id == Pillbox; }).Num();
				Check(Lines == 1 && Net.Company.Record.FieldRunsCompleted == 3, FString::Printf(TEXT("a rebuild of it: the line once (%d), field runs %d"), Lines,
					Net.Company.Record.FieldRunsCompleted));
				TArray<FString> Status;
				Company.GetDebugLines(Status);
				Check(Status.ContainsByPredicate([](const FString& L) { return L.Contains(ShopTestUnlockLine); }), TEXT("CompanyStatus shows the line"));
				// The client reads it before the next statement
				Next(Now, bLate ? 0.5 : 5.0);
				return true;
			}
			case 2:
				Bank(Company, 100, false, true);
				Check(Net.Company.Record.FieldRunsCompleted == 4 && !LedgerHasPillbox(Company), FString::Printf(TEXT("statement 5: no line again (%s)"),
					*Describe(Company, Turret)));
				{
					AToTheMoonGameMode* GameMode = W.GetAuthGameMode<AToTheMoonGameMode>();
					Check(GameMode && GameMode->StartMission(EMissionRunType::Cargo, true), TEXT("StartMission Cargo with the Hangar hold"));
				}
				Next(Now, 1.0);
				return true;
			case 3:
				Buy(W, Company, TEXT("bought in the Hangar"));
				Next(Now, 1.0);
				return true;
			case 4:
			{
				FString FitLine;
				Check(Turret.IsFittedHere() && Fit.GetRecentFitLine(FitLine) && FitLine == TEXT("Fitted: Rock-Buster Pillbox"),
					FString::Printf(TEXT("fitted live here, \"%s\" (%s)"), *FitLine, *Describe(Company, Turret)));
				if (bLate)
				{
					AToTheMoonGameMode* GameMode = W.GetAuthGameMode<AToTheMoonGameMode>();
					Check(GameMode && GameMode->StartMission(EMissionRunType::Cargo, true), TEXT("a restart before the joiner"));
					Step = 100;
					StepAt = Now;
					WaitUntil = Now + 2.0;
					return true;
				}
				Next(Now);
				return true;
			}
			case 5:
				// The client mans it
				if (!Await(Turret.GetGunner() && Turret.GetGunner() != PC.GetPawn(), Now, TEXT("the client on the gun"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				{
					FString Line;
					bWatchOrder = true;
					HiddenWithGunnerFrames = 0;
					const bool bReturned = ShopAct(W, Company, EWishBookAction::Return, false, Line);
					Check(bReturned && Net.Company.Bank == ShopTestBank && !Net.Company.OwnedIds.Contains(Pillbox),
						FString::Printf(TEXT("RETURN before the gate with the client seated: refunded (bank %d), not owned (%s)"), Net.Company.Bank, *Line));
				}
				Next(Now, 1.5);
				return true;
			case 6:
				bWatchOrder = false;
				Check(!Turret.GetGunner() && !Turret.IsFittedHere() && HiddenWithGunnerFrames == 0,
					FString::Printf(TEXT("the gunner put down first (frames hidden with a gunner: %d), the parts off (%s)"), HiddenWithGunnerFrames,
						*Describe(Company, Turret)));
				Buy(W, Company, TEXT("bought again"));
				Next(Now, 1.0);
				return true;
			case 7:
				if (!Await(Turret.GetGunner() && Turret.GetGunner() != PC.GetPawn(), Now, TEXT("the client on the gun again"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				{
					AToTheMoonGameMode* GameMode = W.GetAuthGameMode<AToTheMoonGameMode>();
					Check(GameMode && GameMode->StartMission(EMissionRunType::Cargo, true), TEXT("a mission restart with the client seated"));
				}
				Next(Now, 1.5);
				return true;
			case 8:
				Check(!Turret.GetGunner() && Turret.IsFittedHere() && Net.Company.OwnedIds.Contains(Pillbox),
					FString::Printf(TEXT("restart: the gunner put down, the parts stay (%s)"), *Describe(Company, Turret)));
				Next(Now);
				return true;
			case 9:
				if (!Await(Turret.GetGunner() && Turret.GetGunner() != PC.GetPawn(), Now, TEXT("the client on the gun before the load"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Exec(W, TEXT("CompanyLoad 2"));
				Next(Now, 1.5);
				return true;
			case 10:
				Check(!Turret.GetGunner() && Turret.IsFittedHere() && Net.Slot == 2,
					FString::Printf(TEXT("CompanyLoad of the same company: the gunner put down, the parts stay (%s)"), *Describe(Company, Turret)));
				Exec(W, TEXT("CompanyLoad 1"));
				Next(Now, 1.5);
				return true;
			case 11:
				Check(Net.Slot == 1 && !Turret.IsFittedHere(), FString::Printf(TEXT("CompanyLoad 1 (owns nothing): the parts hide (%s)"), *Describe(Company, Turret)));
				Exec(W, TEXT("CompanyLoad 2"));
				Next(Now, 1.5);
				return true;
			case 12:
				Check(Net.Slot == 2 && Turret.IsFittedHere() && Net.Company.OwnedIds.Contains(Pillbox) && Net.Company.Record.FieldRunsCompleted == 4 && !LedgerHasPillbox(Company),
					FString::Printf(TEXT("CompanyLoad 2 from disk: owned, fitted, field runs 4, no line (%s)"), *Describe(Company, Turret)));
				Bank(Company, 100, false, true);
				Check(Net.Company.Record.FieldRunsCompleted == 5 && !LedgerHasPillbox(Company),
					FString::Printf(TEXT("after the load, one more hazard-pay statement: no line (%s)"), *Describe(Company, Turret)));
				// The client's last checks
				Next(Now, 8.0);
				return true;
			case 13:
				return Finish();

			// ---- latehost: wait for the joiner ----
			case 100:
				Check(Turret.IsFittedHere() && !Turret.GetGunner() && !Net.Ledger.bValid, FString::Printf(TEXT("before the joiner (%s)"), *Describe(Company, Turret)));
				UE_LOG(LogPillbox, Display, TEXT("SHOPLATE ready"));
				Next(Now);
				return true;
			case 101:
				if (!(W.GetGameState() && W.GetGameState()->PlayerArray.Num() >= 2))
				{
					if (Now - StepAt > ShopTestJoinSeconds)
					{
						Check(false, TEXT("no late joiner"));
						return Finish();
					}
					return true;
				}
				Next(Now, 20.0);
				return true;
			default:
				return Finish();
			}
		}

		// ---- The client ----

		/** Client: "Pillbox man" every ShopTestManEverySeconds until seated (the climb takes a moment). */
		bool Man(UWorld& W, APawn* Me, APillboxTurret& Turret, double Now, const TCHAR* What, bool& bOutFailed)
		{
			bOutFailed = false;
			if (Turret.GetGunner() == Me)
			{
				NextManAt = 0.0;
				return true;
			}
			if (Now >= NextManAt)
			{
				NextManAt = Now + ShopTestManEverySeconds;
				Exec(W, TEXT("Pillbox man"));
			}
			if (Now - StepAt > ShopTestWaitSeconds)
			{
				Check(false, FString::Printf(TEXT("never seated: %s"), What));
				bOutFailed = true;
			}
			return false;
		}

		bool TickClient(UWorld& W, APawn* Me, UCompanyComponent& Company, UUpgradeFitSubsystem& Fit, APillboxTurret& Turret, double Now)
		{
			const FCompanyNetState& Net = Company.GetNetState();
			const FName Pillbox = TTMUpgrades::Pillbox();
			bool bFailed = false;
			switch (Step)
			{
			case 0:
				if (!Await(LedgerHasPillbox(Company), Now, TEXT("the NEW IN THE CATALOGUE line"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				{
					const FCatalogueRow* Row = TTMCatalogue::FindRow(Pillbox);
					FWishBookItemView View;
					const bool bView = TTMCatalogue::BuildItemView(&W, Pillbox, View);
					Check(Row && TTMCatalogue::GetUnlockLine(*Row) == ShopTestUnlockLine && Net.Company.Record.FieldRunsCompleted == 3 && bView && !View.bLocked,
						FString::Printf(TEXT("the ledger's line here: \"%s\", field runs %d, the page unlocked"), Row ? *TTMCatalogue::GetUnlockLine(*Row) : TEXT("?"),
							Net.Company.Record.FieldRunsCompleted));
				}
				Next(Now);
				return true;
			case 1:
				if (!Await(Turret.IsFittedHere() && Net.Company.OwnedIds.Contains(Pillbox), Now, TEXT("the purchase"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				{
					FString FitLine;
					Check(Fit.GetRecentFitLine(FitLine) && FitLine == TEXT("Fitted: Rock-Buster Pillbox"),
						FString::Printf(TEXT("bought: fitted live here, \"%s\" (%s)"), *FitLine, *Describe(Company, Turret)));
				}
				Next(Now);
				return true;
			case 2:
			case 6:
			case 9:
				if (!Man(W, Me, Turret, Now, Step == 2 ? TEXT("after the purchase") : (Step == 6 ? TEXT("after the second purchase") : TEXT("after the restart")), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Next(Now);
				return true;
			case 3:
				if (!Await(!Turret.IsFittedHere(), Now, TEXT("the return"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Next(Now, 3.0);
				return true;
			case 4:
				Check(!Turret.IsFittedHere() && !Turret.GetGunner() && !Net.Company.OwnedIds.Contains(Pillbox),
					FString::Printf(TEXT("returned: put down, the parts off, not owned (%s)"), *Describe(Company, Turret)));
				Next(Now);
				return true;
			case 5:
				if (!Await(Turret.IsFittedHere(), Now, TEXT("the second purchase"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Next(Now);
				return true;
			case 7:
				if (!Await(!Turret.GetGunner(), Now, TEXT("the restart"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Next(Now, 1.0);
				return true;
			case 8:
				Check(Turret.IsFittedHere() && !Turret.GetGunner(), FString::Printf(TEXT("restart: put down, the parts stay (%s)"), *Describe(Company, Turret)));
				Next(Now);
				return true;
			case 10:
				if (!Await(!Turret.GetGunner(), Now, TEXT("the company load"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Next(Now, 1.0);
				return true;
			case 11:
				Check(Turret.IsFittedHere() && !Turret.GetGunner(), FString::Printf(TEXT("CompanyLoad of the same company: put down, the parts stay (%s)"),
					*Describe(Company, Turret)));
				Next(Now);
				return true;
			case 12:
				if (!Await(!Turret.IsFittedHere(), Now, TEXT("CompanyLoad 1"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Next(Now);
				return true;
			case 13:
				if (!Await(Turret.IsFittedHere() && Net.Slot == 2 && Net.Ledger.bValid && Net.Company.Record.FieldRunsCompleted == 5, Now,
					TEXT("CompanyLoad 2 and the last statement"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Check(Net.Company.OwnedIds.Contains(Pillbox) && !LedgerHasPillbox(Company),
					FString::Printf(TEXT("after the load and one more statement: owned, fitted, no line again (%s)"), *Describe(Company, Turret)));
				return Finish();
			default:
				return Finish();
			}
		}

		bool TickLateClient(UCompanyComponent& Company, UUpgradeFitSubsystem& Fit, APillboxTurret& Turret, double Now)
		{
			const FCompanyNetState& Net = Company.GetNetState();
			bool bFailed = false;
			if (Step == 0)
			{
				if (!Await(Turret.IsFittedHere(), Now, TEXT("the parts"), bFailed))
				{
					return bFailed ? Finish() : true;
				}
				Next(Now, 3.0);
				return true;
			}
			FString FitLine;
			Check(Net.Company.OwnedIds.Contains(TTMUpgrades::Pillbox()) && Turret.IsFittedHere() && !Fit.GetRecentFitLine(FitLine) && !Turret.GetGunner(),
				FString::Printf(TEXT("late joiner: owned, the parts with no fit line or puff (\"%s\"), no gunner (%s)"), *FitLine, *Describe(Company, Turret)));
			Check(!LedgerHasPillbox(Company) && Net.Company.Record.FieldRunsCompleted == 4,
				FString::Printf(TEXT("late joiner: no NEW IN THE CATALOGUE line, field runs %d"), Net.Company.Record.FieldRunsCompleted));
			return Finish();
		}
	};

	FAutoConsoleCommandWithWorldAndArgs PillboxShopTestCommand(
		TEXT("ttm.PillboxShopTest"),
		TEXT("Headless Pillbox P3 shop test (writes the -unattended TEST company saves; run alone): ttm.PillboxShopTest <host|client|latehost|lateclient> [quit]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Role = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("host"));
			FShopTestRun::Active() = MakeUnique<FShopTestRun>(World, Role, Args.Contains(TEXT("quit")));
		}));
}

#endif // !UE_BUILD_SHIPPING
