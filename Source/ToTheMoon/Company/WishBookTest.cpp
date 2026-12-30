// Copyright Epic Games, Inc. All Rights Reserved.

// Headless check (not in Shipping): ttm.WishBookTest [quit] on the listen host (reward loop R2, Docs/RewardLoop_Plan.md
// "R2 build spec"). Tools/Tests/wishbook/wishbook_headless.sh. Logs WISHBOOKTEST lines.
//  - the catalogue (DT_Catalogue, else the CSV, said plainly), the six InShop rows (R3: three ship upgrades, P3: the pillbox; two decor), the
//    unlock rule and its progress text; R3: the SHIP and CABIN tabs clicked through Slate;
//  - the Hangar hold (StartMission with the hold: phase None, not active), freight locked, the HUD line;
//  - solo: an order pays at once, a return refunds exactly the charge;
//  - CREDIT HOLD and "not enough" refused as money refusals; a return allowed on CREDIT HOLD;
//  - two or more (the crew override, made-up second and third players): one pending order, a second refused, no own
//    countersign, another's countersign charges once, a second countersign refused, a return only by the buyer or the host,
//    cancel only by the requester or the host, the lapse spends nothing;
//  - the lectern's prompts, the lever's host rule and its completion (the gate opens), the gate cancelling a pending
//    order and closing the returns; the pair debt floor -2,250 and the solo floor -2,000;
//  - the book's panel through Slate itself (R2 editor round): pointer clicks on ORDER, RETURN, CANCEL and CLOSE, then Esc
//    and the Use key, each close giving the input back to the game. Slate skips drawing under -nullrhi, so the run turns
//    Slate.SkipWidgetDrawingInHeadlessMode off for these steps (the hit-test grid is built while drawing), after switching
//    world rendering off (FViewport::SetGameRenderingEnabled) so the sized game viewport never asks for a back buffer.
// The bank and the owned items are put back at the end.

#include "Company/Catalogue.h"
#include "Company/CompanyComponent.h"
#include "Company/HangarGate.h"
#include "Company/WishBookLectern.h"
#include "Company/WishBookWidget.h"
#include "Components/Button.h"
#include "Framework/Application/SlateApplication.h"
#include "Mission/MissionDirectorComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Vitals/CrewSpectate.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonPlayerController.h"
#include "Algo/Find.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "UnrealClient.h"
#include "Company/TTMCompanySave.h"

#if !UE_BUILD_SHIPPING

// The condition first, then the description (it reads OutLine, which the condition's shop action fills in)
#define WISHBOOKTEST_CHECK(Condition, Description) do { const bool bWishTestOk = (Condition); Check(bWishTestOk, (Description)); } while (0)

namespace TTMWishBookTestLocal
{
	const FName WishTestLamp(TEXT("DECOR_LavaLamp"));
	const FName WishTestBobble(TEXT("DECOR_Bobblehead"));
	/** The made-up crew for the multi-player checks (keys never match a real player's). */
	const TCHAR* const WishTestKeyB = TEXT("wishtest-b");
	const TCHAR* const WishTestKeyC = TEXT("wishtest-c");

	struct FWishBookTestRun
	{
		TWeakObjectPtr<UWorld> World;
		FTSTicker::FDelegateHandle Handle;
		bool bQuit = false;
		int32 Failures = 0;
		int32 Checks = 0;
		int32 Step = 0;
		double WaitUntil = 0.0;
		int32 SavedBank = 0;
		TArray<FName> SavedOwned;
		bool bSaved = false;
		/** The real save TTM_Company_1.sav before the test (size -1 = missing): an unattended run must leave it alone. */
		int64 RealSaveSize = -1;
		FDateTime RealSaveTime;

		static TUniquePtr<FWishBookTestRun>& Active()
		{
			static TUniquePtr<FWishBookTestRun> Run;
			return Run;
		}

		FWishBookTestRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FWishBookTestRun::Tick));
		}

		~FWishBookTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			if (!bOk)
			{
				++Failures;
			}
			UE_LOG(LogCompany, Display, TEXT("WISHBOOKTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *What);
		}

		void Note(const FString& What)
		{
			UE_LOG(LogCompany, Display, TEXT("WISHBOOKTEST note %s"), *What);
		}

		bool Finish(UCompanyComponent* Company, APlayerController* PC)
		{
			EndUiChecks();
			if (Company && bSaved)
			{
				// The company back as it was, in memory; the save on disk was never written (the sandbox)
				Company->EndTestSandbox();
				Check(Company->GetNetState().Company.Bank == SavedBank && Company->GetNetState().Company.OwnedIds == SavedOwned && !Company->IsTestSandbox(),
					FString::Printf(TEXT("the sandbox ends: bank %d and the owned items as before"), Company->GetNetState().Company.Bank));
			}
			if (FApp::IsUnattended() && bSaved)
			{
				const FString RealPath = UTTMCompanySave::GetSlotFilePath(1, false);
				const int64 Size = IFileManager::Get().FileSize(*RealPath);
				const FDateTime Time = IFileManager::Get().GetTimeStamp(*RealPath);
				Check(Size == RealSaveSize && Time == RealSaveTime, FString::Printf(TEXT("the real save %s is untouched (size %lld, %s)"), *RealPath, Size,
					Size < 0 ? TEXT("missing") : *Time.ToString()));
			}
			const bool bPass = Failures == 0 && Checks > 0;
			UE_LOG(LogCompany, Display, TEXT("WISHBOOKTEST %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), Checks, Failures);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		/** A shop action; returns the line. */
		bool Act(UCompanyComponent* Company, EWishBookAction Action, FName Id, const FString& Key, const FString& Name, bool bHost, FString& OutLine, bool& bOutMoney,
			int32 ExpectedNo = 0)
		{
			return Company->ServerShopAction(Action, Id, Key, Name, bHost, OutLine, bOutMoney, ExpectedNo);
		}

		// ---- The panel through Slate (pointer and key events), steps 1-6 ----

		/** Slate.SkipWidgetDrawingInHeadlessMode before the UI steps (-1 = not changed). */
		int32 SavedSkipDrawing = -1;
		bool bUiSkipped = false;
		TWeakObjectPtr<AWishBookLectern> UiLectern;

		static IConsoleVariable* SkipDrawingCVar()
		{
			return IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.SkipWidgetDrawingInHeadlessMode"));
		}

		void EndUiChecks()
		{
			if (IConsoleVariable* CVar = SkipDrawingCVar(); CVar && SavedSkipDrawing >= 0)
			{
				CVar->Set(SavedSkipDrawing, ECVF_SetByCode);
				SavedSkipDrawing = -1;
			}
			if (AWishBookLectern* Lectern = UiLectern.Get())
			{
				Lectern->Destroy();
			}
			UiLectern.Reset();
		}

		/** A left click at the widget's centre through FSlateApplication: move, down, up (hover, capture, click). */
		static bool ClickSlate(UWidget* Widget, FString& OutWhere)
		{
			const TSharedPtr<SWidget> Slate = Widget ? Widget->GetCachedWidget() : nullptr;
			if (!Slate.IsValid() || !Widget->IsVisible() || !FSlateApplication::IsInitialized())
			{
				OutWhere = TEXT("not shown");
				return false;
			}
			const FGeometry Geometry = Slate->GetTickSpaceGeometry();
			const FVector2D Size = FVector2D(Geometry.GetLocalSize());
			if (Size.X < 1.0 || Size.Y < 1.0)
			{
				OutWhere = TEXT("no layout yet (not drawn)");
				return false;
			}
			const FVector2D At = FVector2D(Geometry.LocalToAbsolute(Size * 0.5));
			FSlateApplication& App = FSlateApplication::Get();
			const uint32 User = static_cast<uint32>(App.GetUserIndexForMouse());
			const uint32 Pointer = FSlateApplicationBase::CursorPointerIndex;
			App.ProcessMouseMoveEvent(FPointerEvent(User, Pointer, At, At, TSet<FKey>(), EKeys::Invalid, 0.0f, FModifierKeysState()));
			App.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(User, Pointer, At, At, TSet<FKey>({ EKeys::LeftMouseButton }), EKeys::LeftMouseButton, 0.0f,
				FModifierKeysState()));
			App.ProcessMouseButtonUpEvent(FPointerEvent(User, Pointer, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.0f, FModifierKeysState()));
			OutWhere = FString::Printf(TEXT("at %.0f,%.0f"), At.X, At.Y);
			return true;
		}

		static void PressKeySlate(const FKey& Key)
		{
			FSlateApplication& App = FSlateApplication::Get();
			const uint32 User = 0;
			App.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), User, false, 0, 0));
			App.ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), User, false, 0, 0));
		}

		/** The book closed and the game has the input: no widget, no cursor, Game Only. */
		void CheckInputBack(AToTheMoonPlayerController* TTMPC, const TCHAR* How)
		{
			FString Mode = TEXT("?");
#if UE_ENABLE_DEBUG_DRAWING
			Mode = TTMPC->GetCurrentInputModeDebugString();
#endif
			WISHBOOKTEST_CHECK(!TTMPC->IsWishBookShown() && !TTMPC->ShouldShowMouseCursor() && (Mode == TEXT("?") || Mode.StartsWith(TEXT("Game Only"))),
				FString::Printf(TEXT("%s closes the book; the input is the game's (cursor %s, %s)"), How, TTMPC->ShouldShowMouseCursor() ? TEXT("on") : TEXT("off"),
				*Mode.Left(9)));
		}

		UWishBookWidget* OpenBookForUi(AToTheMoonPlayerController* TTMPC)
		{
			TTMPC->ShowWishBook(true);
			UWishBookWidget* Book = Cast<UWishBookWidget>(TTMPC->GetWishBookWidget());
			if (Book)
			{
				Book->bDebugKeepOpen = true;
				Book->ShowItemForTest(TTMWishBookTestLocal::WishTestLamp);
			}
			return Book;
		}

		/** Sub-step 0-5 of the Slate checks; returns the seconds to wait. */
		float UiStep(UWorld* W, APlayerController* PC, UCompanyComponent* Company, int32 Sub)
		{
			using namespace TTMWishBookTestLocal;
			AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
			const FCompanyNetState& Net = Company->GetNetState();
			const FString KeyA = UCrewLossSubsystem::GetPlayerKey(PC->PlayerState);
			const FString NameA = PC->PlayerState->GetPlayerName();
			FString Line;
			FString Where;
			bool bMoney = false;
			if (bUiSkipped)
			{
				return 0.0f;
			}
			if (Sub == 0)
			{
				IConsoleVariable* CVar = SkipDrawingCVar();
				if (!TTMPC || !TTMPC->GetPawn() || !FSlateApplication::IsInitialized() || !CVar)
				{
					Note(TEXT("no pawn, Slate or Slate.SkipWidgetDrawingInHeadlessMode: the panel's Slate checks are not run"));
					bUiSkipped = true;
					return 0.0f;
				}
				// Under -nullrhi, Slate's layout gives the game viewport a real size, and FViewport::Draw then asks the null
				// renderer for a back buffer it doesn't have (check(Target), SceneViewport.cpp). World rendering is switched off
				// first: Slate still lays out, ticks and hit-tests. It stays off for the rest of this headless process (the
				// viewport keeps its size). Not touched when the process can render (PIE, a windowed run).
				if (!FApp::CanEverRender())
				{
					FViewport::SetGameRenderingEnabled(false);
				}
				SavedSkipDrawing = CVar->GetInt();
				CVar->Set(0, ECVF_SetByCode);
				// A lectern in reach (the book's buttons work at a lectern only)
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				const APawn* Pawn = TTMPC->GetPawn();
				UiLectern = W->SpawnActor<AWishBookLectern>(Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 120.0f - FVector(0.0f, 0.0f, 90.0f),
					FRotator::ZeroRotator, Params);
				Company->DebugShopCrewOverride = 1;
				UWishBookWidget* Book = OpenBookForUi(TTMPC);
				FString Mode = TEXT("?");
#if UE_ENABLE_DEBUG_DRAWING
				Mode = TTMPC->GetCurrentInputModeDebugString();
#endif
				WISHBOOKTEST_CHECK(Book && TTMPC->ShouldShowMouseCursor() && (Mode == TEXT("?") || Mode.StartsWith(TEXT("UI Only"))),
					FString::Printf(TEXT("the book opens: UI input, the cursor on (%s)"), *Mode.Left(7)));
				if (!Book)
				{
					bUiSkipped = true;
				}
				return 0.5f;
			}
			UWishBookWidget* Book = TTMPC ? Cast<UWishBookWidget>(TTMPC->GetWishBookWidget()) : nullptr;
			switch (Sub)
			{
			case 1:
			{
				// R3: the SHIP and CABIN tabs, clicked through Slate (the lamp's page opened on CABIN)
				WISHBOOKTEST_CHECK(Book && Book->GetTabForTest() == 1, TEXT("the lava lamp's page is on the CABIN tab"));
				const bool bShip = Book && ClickSlate(Book->GetButtonForTest(TEXT("SHIP")), Where);
				WISHBOOKTEST_CHECK(bShip && Book->GetTabForTest() == 0 && Book->GetShownItemForTest() == FName(TEXT("UPG_QuickRatchet")),
					FString::Printf(TEXT("SHIP tab clicked (%s): its first page is %s"), *Where, Book ? *Book->GetShownItemForTest().ToString() : TEXT("?")));
				const bool bCabin = Book && ClickSlate(Book->GetButtonForTest(TEXT("CABIN")), Where);
				WISHBOOKTEST_CHECK(bCabin && Book->GetTabForTest() == 1 && UWishBookWidget::GetTabForId(Book->GetShownItemForTest()) == 1,
					FString::Printf(TEXT("CABIN tab clicked (%s): its first page is %s"), *Where, Book ? *Book->GetShownItemForTest().ToString() : TEXT("?")));
				if (Book)
				{
					Book->ShowItemForTest(WishTestLamp);
				}
				const bool bClicked = Book && ClickSlate(Book->GetButtonForTest(TEXT("ORDER")), Where);
				WISHBOOKTEST_CHECK(bClicked && Net.Company.OwnedIds.Contains(WishTestLamp) && Net.Company.Bank == 600,
					FString::Printf(TEXT("ORDER clicked through Slate (%s): solo, paid at once (bank %d)"), *Where, Net.Company.Bank));
				if (!bClicked)
				{
					Note(TEXT("the pointer click did not reach the button: the rest of the panel's clicks are not run"));
					bUiSkipped = true;
					TTMPC->ShowWishBook(false);
				}
				return 0.4f;
			}
			case 2:
			{
				const bool bClicked = Book && ClickSlate(Book->GetButtonForTest(TEXT("RETURN")), Where);
				WISHBOOKTEST_CHECK(bClicked && !Net.Company.OwnedIds.Contains(WishTestLamp) && Net.Company.Bank == 1000,
					FString::Printf(TEXT("RETURN clicked through Slate (%s): refunded (bank %d)"), *Where, Net.Company.Bank));
				// Bee's order, pending: the host may CANCEL it from the slip
				Company->DebugShopCrewOverride = 2;
				Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
				return 0.4f;
			}
			case 3:
			{
				const bool bClicked = Book && ClickSlate(Book->GetButtonForTest(TEXT("CANCEL")), Where);
				WISHBOOKTEST_CHECK(bClicked && !Net.PendingOrder.bValid && Net.Company.Bank == 1000,
					FString::Printf(TEXT("CANCEL clicked through Slate (%s): Bee's order cancelled by the host"), *Where));
				return 0.3f;
			}
			case 4:
			{
				const bool bClicked = Book && ClickSlate(Book->GetButtonForTest(TEXT("CLOSE")), Where);
				WISHBOOKTEST_CHECK(bClicked, FString::Printf(TEXT("CLOSE clicked through Slate (%s)"), *Where));
				CheckInputBack(TTMPC, TEXT("CLOSE"));
				OpenBookForUi(TTMPC);
				return 0.4f;
			}
			case 5:
			{
				WISHBOOKTEST_CHECK(Book != nullptr, TEXT("the book reopened for Esc"));
				PressKeySlate(EKeys::Escape);
				CheckInputBack(TTMPC, TEXT("Esc"));
				OpenBookForUi(TTMPC);
				return 0.4f;
			}
			case 6:
			{
				const FKey Candidates[] = { EKeys::E, EKeys::F, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Bottom };
				const FKey* UseKey = Algo::FindByPredicate(Candidates, [TTMPC](const FKey& Key) { return TTMPC->IsUseKey(Key); });
				if (Book && UseKey)
				{
					PressKeySlate(*UseKey);
					CheckInputBack(TTMPC, *FString::Printf(TEXT("The Use key (%s)"), *UseKey->ToString()));
				}
				else
				{
					Note(Book ? TEXT("no Use key bound in the mapping contexts: the Use-key close is not checked") : TEXT("the book did not reopen for the Use key"));
					TTMPC->ShowWishBook(false);
				}
				EndUiChecks();
				return 0.1f;
			}
			default:
				return 0.0f;
			}
		}

		void SetBank(UCompanyComponent* Company, APlayerController* PC, int32 Bank)
		{
			TArray<FString> Lines;
			Company->RunDebugCommand(TEXT("Bank"), FString::FromInt(Bank), PC, Lines);
		}

		void Take(UCompanyComponent* Company, APlayerController* PC, FName Id)
		{
			TArray<FString> Lines;
			Company->RunDebugCommand(TEXT("Take"), Id.ToString(), PC, Lines);
		}

		bool Tick(float DeltaSeconds)
		{
			UWorld* W = World.Get();
			if (!W)
			{
				return false;
			}
			APlayerController* PC = W->GetFirstPlayerController();
			UCompanyComponent* Company = UCompanyComponent::Get(W);
			if (W->GetTimeSeconds() < 5.0 || !PC || !PC->PlayerState || !Company)
			{
				if (W->GetTimeSeconds() > 60.0)
				{
					Check(false, TEXT("no player or company after 60 s"));
					return Finish(Company, PC);
				}
				return true;
			}
			if (W->GetTimeSeconds() < WaitUntil)
			{
				return true;
			}
			const float Wait = RunStep(W, PC, Company);
			if (Wait < 0.0f)
			{
				return Finish(Company, PC);
			}
			WaitUntil = W->GetTimeSeconds() + Wait;
			++Step;
			return true;
		}

		/** One step; returns the seconds to wait before the next, or < 0 when done. */
		float RunStep(UWorld* W, APlayerController* PC, UCompanyComponent* Company)
		{
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			AToTheMoonGameMode* GameMode = W->GetAuthGameMode<AToTheMoonGameMode>();
			const FString KeyA = UCrewLossSubsystem::GetPlayerKey(PC->PlayerState);
			const FString NameA = PC->PlayerState->GetPlayerName();
			const FCompanyNetState& Net = Company->GetNetState();
			FString Line;
			bool bMoney = false;

			switch (Step)
			{
			case 0:
			{
				if (!Director || !GameMode || Net.Slot == 0)
				{
					WISHBOOKTEST_CHECK(false, TEXT("a director, the game mode and a company slot"));
					return -1.0f;
				}
				SavedBank = Net.Company.Bank;
				SavedOwned = Net.Company.OwnedIds;
				bSaved = true;
				RealSaveSize = IFileManager::Get().FileSize(*UTTMCompanySave::GetSlotFilePath(1, false));
				RealSaveTime = IFileManager::Get().GetTimeStamp(*UTTMCompanySave::GetSlotFilePath(1, false));
				if (FApp::IsUnattended())
				{
					WISHBOOKTEST_CHECK(UTTMCompanySave::IsUsingTestSaves() && UTTMCompanySave::GetSlotName(Net.Slot).StartsWith(TEXT("TTM_Test_Company_")),
						FString::Printf(TEXT("-unattended: the test saves (%s)"), *UTTMCompanySave::GetSlotName(Net.Slot)));
				}
				// Nothing below touches the save on disk (a crash midway leaves it as it was)
				Company->BeginTestSandbox(TEXT("ttm.WishBookTest"));
				WISHBOOKTEST_CHECK(Company->IsTestSandbox(), TEXT("the test sandbox is on: saving off"));

				// ---- The catalogue ----
				const FString Source = TTMCatalogue::GetSourceName();
				if (Source != TEXT("DT_Catalogue"))
				{
					Note(FString::Printf(TEXT("DT_Catalogue is MISSING (/Game/Data/DT_Catalogue): rows from %s"), *Source));
				}
				WISHBOOKTEST_CHECK(true, FString::Printf(TEXT("catalogue rows: %d from %s"), TTMCatalogue::GetRows().Num(), *Source));
				TArray<FName> Ids;
				TTMCatalogue::GetShopIds(Ids);
				// R3: the three ship upgrades first (table order), Pillbox P3's Rock-Buster, then the two R2 decor items
				WISHBOOKTEST_CHECK(Ids.Num() == 6 && Ids.Contains(WishTestLamp) && Ids.Contains(WishTestBobble) && Ids.Contains(FName(TEXT("UPG_QuickRatchet")))
					&& Ids.Contains(FName(TEXT("UPG_LongHose"))) && Ids.Contains(FName(TEXT("UPG_PaddedSeats"))) && Ids.Contains(FName(TEXT("UPG_Pillbox"))),
					FString::Printf(TEXT("the book lists the three R3 upgrades, the Rock-Buster and the two R2 items (%d listed)"), Ids.Num()));
				{
					struct FWishTestUpgradeRow { const TCHAR* Id; int32 Price; const TCHAR* Unlock; int32 Count; };
					const FWishTestUpgradeRow Upgrades[] = { { TEXT("UPG_QuickRatchet"), 1200, TEXT("None"), 0 }, { TEXT("UPG_LongHose"), 1500, TEXT("RunsCompleted"), 2 },
						{ TEXT("UPG_PaddedSeats"), 2000, TEXT("PassengerRunsCompleted"), 1 }, { TEXT("UPG_Pillbox"), 7500, TEXT("FieldRunsCompleted"), 3 } };
					for (const FWishTestUpgradeRow& Want : Upgrades)
					{
						const FCatalogueRow* Row = TTMCatalogue::FindRow(FName(Want.Id));
						const bool bUnlockOk = Row && (Want.Count == 0 ? (Row->UnlockType.IsEmpty() || Row->UnlockType == Want.Unlock)
							: (Row->UnlockType == Want.Unlock && Row->UnlockCount == Want.Count));
						WISHBOOKTEST_CHECK(Row && Row->Price == Want.Price && bUnlockOk && Row->Kind == TEXT("ShipUpgrade") && UWishBookWidget::GetTabForId(FName(Want.Id)) == 0,
							FString::Printf(TEXT("%s: %d, %s %d, ShipUpgrade on the SHIP tab (got %d, %s %d)"), Want.Id, Want.Price, Want.Unlock, Want.Count,
							Row ? Row->Price : -1, Row ? *Row->UnlockType : TEXT("?"), Row ? Row->UnlockCount : -1));
					}
					WISHBOOKTEST_CHECK(UWishBookWidget::GetTabForId(WishTestLamp) == 1 && UWishBookWidget::GetTabForId(WishTestBobble) == 1,
						TEXT("the decor items are on the CABIN tab"));
				}
				const FCatalogueRow* Lamp = TTMCatalogue::FindRow(WishTestLamp);
				const FCatalogueRow* Bobble = TTMCatalogue::FindRow(WishTestBobble);
				WISHBOOKTEST_CHECK(Lamp && Lamp->Price == 400 && Lamp->UnlockType == TEXT("None") && !Lamp->FinePrint.IsEmpty(),
					FString::Printf(TEXT("the lava lamp: 400, no unlock, fine print \"%s\""), Lamp ? *Lamp->FinePrint : TEXT("?")));
				WISHBOOKTEST_CHECK(Bobble && Bobble->Price == 0 && Bobble->UnlockType == TEXT("RunsCompleted") && Bobble->UnlockCount == 1,
					TEXT("the bobblehead: 0, RunsCompleted 1"));
				WISHBOOKTEST_CHECK(TTMCatalogue::ResolveId(TEXT("lavalamp")) == WishTestLamp, TEXT("\"lavalamp\" resolves to DECOR_LavaLamp"));
				if (Bobble)
				{
					FCompanyData Fresh;
					FString Progress;
					WISHBOOKTEST_CHECK(!TTMCatalogue::IsUnlocked(*Bobble, Fresh, &Progress) && Progress == TEXT("Complete your first run: 0/1"),
						FString::Printf(TEXT("a fresh company: the bobblehead COMING SOON (\"%s\")"), *Progress));
					Fresh.Record.RunsCompleted = 1;
					WISHBOOKTEST_CHECK(TTMCatalogue::IsUnlocked(*Bobble, Fresh, &Progress) && Progress.IsEmpty(), TEXT("after one run: unlocked"));
				}
				WISHBOOKTEST_CHECK(TTMCatalogue::GetShortName(*Lamp) == TEXT("Lava lamp"), TEXT("short name \"Lava lamp\""));

				// ---- The floors (economy R2) ----
				const FCompanyTuning Defaults;
				WISHBOOKTEST_CHECK(Defaults.DebtFloor == -2250 && Defaults.DebtFloorSolo == -2000,
					FString::Printf(TEXT("debt floors: pair %d, solo %d"), Defaults.DebtFloor, Defaults.DebtFloorSolo));
				WISHBOOKTEST_CHECK(UCompanyComponent::ComputeLedger(0, -10000, false, Defaults).Closing == -2250
					&& UCompanyComponent::ComputeLedger(0, -10000, true, Defaults).Closing == -2000, TEXT("a huge loss closes on the floor (-2,250 / -2,000)"));
				WISHBOOKTEST_CHECK(Defaults.CountersignWindowSeconds == 20.0f && Defaults.bFullRefundUntilGateOpens, TEXT("countersign window 20 s, full refund until the gate"));

				// ---- The Hangar ----
				WISHBOOKTEST_CHECK(GameMode->StartMission(EMissionRunType::Cargo, true), TEXT("StartMission Cargo with the Hangar hold"));
				WISHBOOKTEST_CHECK(Director->IsInHangar() && Director->GetCurrentPhase() == EMissionPhase::None && !Director->IsMissionActive(),
					TEXT("the Hangar: phase None, not active"));
				WISHBOOKTEST_CHECK(Director->GetPhaseState().bInHangar, TEXT("bInHangar on the phase state"));
				const AActor* Freight = nullptr;
				for (TActorIterator<AActor> It(W); It; ++It)
				{
					if (It->FindComponentByClass<UCargoItemComponent>())
					{
						Freight = *It;
						break;
					}
				}
				FString Reason;
				if (Freight)
				{
					WISHBOOKTEST_CHECK(TTMHangar::IsFreightLocked(Freight, &Reason) && Reason.Contains(TEXT("Open the gate first")),
						FString::Printf(TEXT("freight locked in the Hangar (%s): %s"), *GetNameSafe(Freight), *Reason));
				}
				else
				{
					Note(TEXT("no manifest crate in this level: the freight lock is not checked"));
				}
				TArray<FString> Hud;
				WISHBOOKTEST_CHECK(TTMHangar::BuildHudLines(PC, Hud) && Hud.Num() > 0 && Hud[0].StartsWith(TEXT("Hangar: shop at the Wish Book")),
					FString::Printf(TEXT("the HUD's Hangar line: \"%s\""), Hud.Num() ? *Hud[0] : TEXT("")));
				FString BankLine;
				bool bRed = false;
				WISHBOOKTEST_CHECK(TTMHangar::GetBankReadout(PC, BankLine, bRed), FString::Printf(TEXT("the bank readout: %s"), *BankLine));

				// ---- Solo: paid at once, returned for the charge ----
				Company->DebugShopCrewOverride = 1;
				Take(Company, PC, WishTestLamp);
				Take(Company, PC, WishTestBobble);
				SetBank(Company, PC, 1000);
				const int32 PaidBefore = Net.PaidSerial;
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney) && Net.Company.Bank == 600
					&& Net.Company.OwnedIds.Contains(WishTestLamp) && Net.ReturnableIds.Contains(WishTestLamp) && !Net.PendingOrder.bValid
					&& Net.PaidSerial == PaidBefore + 1, FString::Printf(TEXT("solo order: paid at once, bank %d (%s)"), Net.Company.Bank, *Line));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney) && Line.Contains(TEXT("already fitted")),
					FString::Printf(TEXT("ordering it again: refused (%s)"), *Line));
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Return, WishTestLamp, KeyA, NameA, true, Line, bMoney) && Net.Company.Bank == 1000
					&& !Net.Company.OwnedIds.Contains(WishTestLamp) && !Net.ReturnableIds.Contains(WishTestLamp),
					FString::Printf(TEXT("solo return: bank back to %d"), Net.Company.Bank));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Return, WishTestLamp, KeyA, NameA, true, Line, bMoney), TEXT("a second return: refused"));

				// ---- Money refusals ----
				SetBank(Company, PC, -500);
				WISHBOOKTEST_CHECK(Net.bCreditHold, TEXT("bank -500: CREDIT HOLD"));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney) && bMoney && Line.StartsWith(TEXT("CREDIT HOLD")),
					FString::Printf(TEXT("CREDIT HOLD refuses the order with the honk (%s)"), *Line));
				SetBank(Company, PC, 300);
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney) && bMoney && Line.StartsWith(TEXT("Not enough in the bank")),
					FString::Printf(TEXT("bank 300, lamp 400: refused (%s)"), *Line));
				SetBank(Company, PC, 400);
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney) && Net.Company.Bank == 0,
					TEXT("bank 400, lamp 400: allowed down to exactly 0"));
				SetBank(Company, PC, -500);
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Return, WishTestLamp, KeyA, NameA, true, Line, bMoney) && Net.Company.Bank == -100,
					FString::Printf(TEXT("a return on CREDIT HOLD still works (bank %d)"), Net.Company.Bank));

				// ---- Two or more ----
				Company->DebugShopCrewOverride = 2;
				SetBank(Company, PC, 1000);
				const int32 TubeBefore = Net.TubeSerial;
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney) && Net.PendingOrder.bValid
					&& Net.PendingOrder.ItemId == WishTestLamp && Net.PendingOrder.RequesterKey == KeyA && Net.Company.Bank == 1000
					&& Net.TubeSerial == TubeBefore + 1, FString::Printf(TEXT("crew of 2: a pending order, nothing spent (%s)"), *Line));
				WISHBOOKTEST_CHECK(Net.PendingOrder.RequisitionNo >= 42, FString::Printf(TEXT("requisition No. %04d"), Net.PendingOrder.RequisitionNo));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney) && Line.Contains(TEXT("already pending")),
					FString::Printf(TEXT("a second order: refused (%s)"), *Line));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Countersign, NAME_None, KeyA, NameA, true, Line, bMoney) && Net.PendingOrder.bValid,
					FString::Printf(TEXT("own countersign: refused (%s)"), *Line));
				Hud.Reset();
				TTMHangar::BuildHudLines(PC, Hud);
				WISHBOOKTEST_CHECK(Hud.Num() == 2 && Hud[1].StartsWith(TEXT("Your order: the Lava lamp (400)")), FString::Printf(TEXT("the HUD's pending line: \"%s\""),
					Hud.Num() > 1 ? *Hud[1] : TEXT("")));
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Countersign, NAME_None, WishTestKeyB, TEXT("Bee"), false, Line, bMoney) && !Net.PendingOrder.bValid
					&& Net.Company.Bank == 600 && Net.Company.OwnedIds.Contains(WishTestLamp), FString::Printf(TEXT("another's countersign: charged once, bank %d"), Net.Company.Bank));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Countersign, NAME_None, WishTestKeyC, TEXT("Cee"), false, Line, bMoney) && Net.Company.Bank == 600,
					TEXT("a second countersign: refused, no second charge"));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Return, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney) && Net.Company.OwnedIds.Contains(WishTestLamp),
					FString::Printf(TEXT("return by someone else: refused (%s)"), *Line));
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Return, WishTestLamp, WishTestKeyC, TEXT("Cee"), true, Line, bMoney) && Net.Company.Bank == 1000,
					TEXT("return by the host: allowed, the charge back"));

				// Cancel
				Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Cancel, NAME_None, WishTestKeyC, TEXT("Cee"), false, Line, bMoney) && Net.PendingOrder.bValid,
					FString::Printf(TEXT("cancel by a third player: refused (%s)"), *Line));
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Cancel, NAME_None, KeyA, NameA, true, Line, bMoney) && !Net.PendingOrder.bValid && Net.Company.Bank == 1000,
					TEXT("cancel by the host: nothing spent"));
				Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
				WISHBOOKTEST_CHECK(Act(Company, EWishBookAction::Cancel, NAME_None, WishTestKeyB, TEXT("Bee"), false, Line, bMoney) && !Net.PendingOrder.bValid,
					TEXT("cancel by the requester"));
				// The countersign re-checks the bank
				Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
				SetBank(Company, PC, 100);
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Countersign, NAME_None, KeyA, NameA, true, Line, bMoney) && bMoney && !Net.PendingOrder.bValid
					&& Net.Company.Bank == 100, FString::Printf(TEXT("the countersign re-checks the bank: refused, order dropped (%s)"), *Line));
				SetBank(Company, PC, 1000);

				// The lectern's prompts (spawned here: the level may not have one)
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AWishBookLectern* Lectern = W->SpawnActor<AWishBookLectern>(FVector(0.0f, 0.0f, -10000.0f), FRotator::ZeroRotator, Params);
				if (Lectern)
				{
					WISHBOOKTEST_CHECK(Lectern->CanUse(PC) && Lectern->GetUsePromptFor(PC).ToString() == TEXT("Read Gibby's Wish Book") && Lectern->GetUseHoldSecondsFor(PC) == 0.0f,
						TEXT("lectern: Read (a tap)"));
					Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
					WISHBOOKTEST_CHECK(Lectern->GetUsePromptFor(PC).ToString() == TEXT("Tap: read \u00B7 Hold: countersign Bee's Lava lamp (400)")
						&& Lectern->GetUseHoldSecondsFor(PC) == 1.0f,
						FString::Printf(TEXT("lectern with Bee's order: \"%s\", 1 s hold"), *Lectern->GetUsePromptFor(PC).ToString()));
					// A tap reads (the book opens on this machine), even with an order pending; nothing is signed
					AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
					Lectern->OnUseStarted(PC);
					Lectern->OnUseStopped(PC, false);
					WISHBOOKTEST_CHECK(TTMPC && TTMPC->IsWishBookShown() && Net.PendingOrder.bValid && Net.Company.Bank == 1000,
						TEXT("a tap with Bee's order pending: the book opens, nothing signed"));
					if (TTMPC)
					{
						TTMPC->ShowWishBook(false);
					}
					// Review 2: the hold signs the order it started on, not one that replaced it mid-hold
					const int32 HeldNo = Net.PendingOrder.RequisitionNo;
					Lectern->OnUseStarted(PC);
					Act(Company, EWishBookAction::Cancel, NAME_None, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
					Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
					const int32 NewNo = Net.PendingOrder.RequisitionNo;
					Lectern->OnUseStopped(PC, true);
					Lectern->OnUseCompleted(PC);
					WISHBOOKTEST_CHECK(Net.PendingOrder.bValid && NewNo != HeldNo && Net.PendingOrder.RequisitionNo == NewNo && Net.Company.Bank == 1000
						&& !Net.Company.OwnedIds.Contains(WishTestLamp), FString::Printf(TEXT("a hold started on No. %04d, the order replaced by No. %04d: refused, nothing spent"),
						HeldNo, NewNo));
					WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Countersign, NAME_None, KeyA, NameA, true, Line, bMoney, HeldNo) && Line.Contains(TEXT("changed")),
						FString::Printf(TEXT("a countersign naming the old number: refused (%s)"), *Line));
					WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Cancel, NAME_None, WishTestKeyB, TEXT("Bee"), false, Line, bMoney, HeldNo) && Net.PendingOrder.bValid,
						TEXT("a cancel naming the old number: refused"));
					Lectern->OnUseStarted(PC);
					Lectern->OnUseStopped(PC, true);
					Lectern->OnUseCompleted(PC);
					WISHBOOKTEST_CHECK(!Net.PendingOrder.bValid && Net.Company.OwnedIds.Contains(WishTestLamp) && Net.Company.Bank == 600,
						TEXT("lectern countersign hold completes: paid"));
					WISHBOOKTEST_CHECK(Company->GetReturnBuyerKey(WishTestLamp) == WishTestKeyB && Net.ReturnableBuyerKeys.Num() == Net.ReturnableIds.Num(),
						TEXT("the buyer (Bee, not the signer) replicated for RETURN"));
					Act(Company, EWishBookAction::Return, WishTestLamp, KeyA, NameA, true, Line, bMoney);
					Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney);
					WISHBOOKTEST_CHECK(Lectern->GetUsePromptFor(PC).ToString() == TEXT("Tap: read \u00B7 Hold: cancel your order"),
						TEXT("lectern with your own order: Tap: read | Hold: cancel your order"));
					Lectern->OnUseStarted(PC);
					Lectern->OnUseStopped(PC, true);
					Lectern->OnUseCompleted(PC);
					WISHBOOKTEST_CHECK(!Net.PendingOrder.bValid && Net.Company.Bank == 1000, TEXT("lectern cancel hold: order cancelled"));

					// Review 3: the book's buttons (ServerWishBookAction) work at a lectern only, and never countersign
					if (TTMPC && TTMPC->GetPawn())
					{
						bool bLevelLecternNear = false;
						for (TActorIterator<AWishBookLectern> It(W); It; ++It)
						{
							// Generous: the reach is the Use reach (250) plus 100 of slack, from the eyes to the bounds
							bLevelLecternNear |= (*It != Lectern && FVector::Dist(It->GetActorLocation(), TTMPC->GetPawn()->GetActorLocation()) < 800.0f);
						}
						if (bLevelLecternNear)
						{
							Note(TEXT("the level's own lectern is in reach of the start: the far-away refusal is not checked"));
						}
						else
						{
							TTMPC->ServerWishBookAction(EWishBookAction::Order, WishTestLamp);
							WISHBOOKTEST_CHECK(!Net.PendingOrder.bValid && !Net.Company.OwnedIds.Contains(WishTestLamp), TEXT("ORDER from 100 m away: refused"));
						}
						const APawn* Pawn = TTMPC->GetPawn();
						Lectern->SetActorLocation(Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 120.0f - FVector(0.0f, 0.0f, 90.0f));
						TTMPC->ServerWishBookAction(EWishBookAction::Order, WishTestLamp);
						WISHBOOKTEST_CHECK(Net.PendingOrder.bValid && Net.PendingOrder.RequesterKey == KeyA, TEXT("ORDER at the lectern: a pending order"));
						Act(Company, EWishBookAction::Cancel, NAME_None, KeyA, NameA, true, Line, bMoney);
						Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
						TTMPC->ServerWishBookAction(EWishBookAction::Countersign, NAME_None);
						WISHBOOKTEST_CHECK(Net.PendingOrder.bValid && Net.Company.Bank == 1000, TEXT("a Countersign from the book's RPC: refused (the lectern hold only)"));
						TTMPC->ServerWishBookAction(EWishBookAction::Cancel, NAME_None);
						WISHBOOKTEST_CHECK(!Net.PendingOrder.bValid && Net.Company.Bank == 1000, TEXT("CANCEL at the lectern by the host: cancelled"));
					}
					else
					{
						Note(TEXT("no pawn: the book's reach check is not run"));
					}
					Lectern->Destroy();
				}
				else
				{
					WISHBOOKTEST_CHECK(false, TEXT("spawn a lectern"));
				}

				// The lapse: an order, then wait out the window
				Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
				WISHBOOKTEST_CHECK(Net.PendingOrder.bValid, TEXT("an order to lapse"));
				return Company->GetTuning().CountersignWindowSeconds + 1.0f;
			}
			case 1:
			{
				WISHBOOKTEST_CHECK(!Net.PendingOrder.bValid && Net.Company.Bank == 1000 && !Net.Company.OwnedIds.Contains(WishTestLamp),
					TEXT("the order lapsed: nothing spent"));
				return UiStep(W, PC, Company, 0);
			}
			case 2: case 3: case 4: case 5: case 6: case 7:
				return UiStep(W, PC, Company, Step - 1);
			case 8:
			{
				// After the panel's checks: the crew of 2 again, the book shut, the bank as it was
				Company->DebugShopCrewOverride = 2;
				if (AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC))
				{
					TTMPC->ShowWishBook(false);
				}
				SetBank(Company, PC, 1000);
				Take(Company, PC, WishTestLamp);

				// The gate: a purchase stops being returnable, a pending order is cancelled
				Act(Company, EWishBookAction::Order, WishTestLamp, KeyA, NameA, true, Line, bMoney);
				Act(Company, EWishBookAction::Countersign, NAME_None, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
				WISHBOOKTEST_CHECK(Net.ReturnableIds.Contains(WishTestLamp), TEXT("bought: returnable in the Hangar"));
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AHangarGateLever* Lever = W->SpawnActor<AHangarGateLever>(FVector(0.0f, 0.0f, -10000.0f), FRotator::ZeroRotator, Params);
				if (Lever)
				{
					FText Refusal;
					WISHBOOKTEST_CHECK(Lever->CanUse(PC) && Lever->CanStartUse(PC, Refusal) && Lever->GetUseHoldSeconds() == 1.0f, TEXT("lever: the host may pull it (1 s)"));
					Lever->OnUseStarted(PC);
					Lever->OnUseStopped(PC, true);
					Lever->OnUseCompleted(PC);
					Lever->Destroy();
				}
				else
				{
					WISHBOOKTEST_CHECK(false, TEXT("spawn a lever"));
					Director->ServerOpenGate(TEXT("test"));
				}
				WISHBOOKTEST_CHECK(!Director->IsInHangar() && Director->GetCurrentPhase() == EMissionPhase::Boarding && Director->IsMissionActive(),
					FString::Printf(TEXT("the gate opened: Boarding (%s)"), *UEnum::GetValueAsString(Director->GetCurrentPhase())));
				WISHBOOKTEST_CHECK(Net.ReturnableIds.Num() == 0 && !Act(Company, EWishBookAction::Return, WishTestLamp, KeyA, NameA, true, Line, bMoney)
					&& Net.Company.OwnedIds.Contains(WishTestLamp), TEXT("after the gate: no returns, the lamp stays"));
				WISHBOOKTEST_CHECK(!Act(Company, EWishBookAction::Order, WishTestBobble, KeyA, NameA, true, Line, bMoney) && Line.Contains(TEXT("Hangar only")),
					FString::Printf(TEXT("after the gate: orders closed (%s)"), *Line));
				if (Freight())
				{
					WISHBOOKTEST_CHECK(!TTMHangar::IsFreightLocked(Freight()), TEXT("after the gate: freight free"));
				}
				TArray<FString> Hud;
				WISHBOOKTEST_CHECK(!TTMHangar::BuildHudLines(PC, Hud), TEXT("after the gate: no Hangar line"));

				// A pending order when the gate opens is cancelled
				GameMode->StartMission(EMissionRunType::Cargo, true);
				Take(Company, PC, WishTestLamp);
				SetBank(Company, PC, 1000);
				Act(Company, EWishBookAction::Order, WishTestLamp, WishTestKeyB, TEXT("Bee"), false, Line, bMoney);
				WISHBOOKTEST_CHECK(Net.PendingOrder.bValid, TEXT("back in the Hangar: a pending order"));
				Director->ServerOpenGate(TEXT("test"));
				WISHBOOKTEST_CHECK(!Net.PendingOrder.bValid && Net.Company.Bank == 1000 && !Net.Company.OwnedIds.Contains(WishTestLamp),
					TEXT("the gate opening cancels it: nothing spent"));

				// The debug skip: the plain StartMission goes straight to Boarding
				GameMode->StartMission(EMissionRunType::Cargo);
				WISHBOOKTEST_CHECK(!Director->IsInHangar() && Director->GetCurrentPhase() == EMissionPhase::Boarding, TEXT("StartMission without the hold: Boarding"));
				return -1.0f;
			}
			default:
				return -1.0f;
			}
		}

		static const AActor* Freight()
		{
			UWorld* W = Active() ? Active()->World.Get() : nullptr;
			for (TActorIterator<AActor> It(W); W && It; ++It)
			{
				if (It->FindComponentByClass<UCargoItemComponent>())
				{
					return *It;
				}
			}
			return nullptr;
		}
	};

	/** ttm.WishBookClientClicks: the panel's clicks on this machine's own player (a client in 2-player PIE, or the host),
	 *  through FSlateApplication like the headless steps. Stand at a lectern in the Hangar with the money first. ORDER;
	 *  solo it is paid at once, with a crew a crewmate has 25 s to countersign at the lectern; once bought, RETURN; then
	 *  CLOSE and the input back. Not for -nullrhi (the headless test covers that). WISHBOOKCLIENT lines. */
	struct FWishBookClientClicks
	{
		TWeakObjectPtr<UWorld> World;
		FTSTicker::FDelegateHandle Handle;
		int32 Step = 0;
		int32 Failures = 0;
		int32 Checks = 0;
		double WaitUntil = 0.0;
		double OrderedAt = 0.0;
		bool bToldCountersign = false;

		static TUniquePtr<FWishBookClientClicks>& Active()
		{
			static TUniquePtr<FWishBookClientClicks> Run;
			return Run;
		}

		explicit FWishBookClientClicks(UWorld* InWorld) : World(InWorld)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FWishBookClientClicks::Tick));
		}

		~FWishBookClientClicks()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		void Say(const TCHAR* Kind, const FString& What)
		{
			UE_LOG(LogCompany, Display, TEXT("WISHBOOKCLIENT %s %s"), Kind, *What);
		}

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Failures += bOk ? 0 : 1;
			Say(bOk ? TEXT("ok  ") : TEXT("BAD "), What);
		}

		bool Done()
		{
			Say(Failures == 0 && Checks > 0 ? TEXT("PASS") : TEXT("FAIL"), FString::Printf(TEXT("%d checks, %d bad"), Checks, Failures));
			return false;
		}

		bool Tick(float DeltaSeconds)
		{
			UWorld* W = World.Get();
			AToTheMoonPlayerController* PC = W ? Cast<AToTheMoonPlayerController>(W->GetFirstPlayerController()) : nullptr;
			const UCompanyComponent* Company = UCompanyComponent::Get(W);
			if (!PC || !PC->IsLocalController() || !PC->PlayerState || !Company)
			{
				Check(false, TEXT("a local player and the company"));
				return Done();
			}
			if (W->GetTimeSeconds() < WaitUntil)
			{
				return true;
			}
			const FCompanyNetState& Net = Company->GetNetState();
			const FString Me = UCrewLossSubsystem::GetPlayerKey(PC->PlayerState);
			const FName Lamp = TTMWishBookTestLocal::WishTestLamp;
			UWishBookWidget* Book = Cast<UWishBookWidget>(PC->GetWishBookWidget());
			FString Where;
			WaitUntil = W->GetTimeSeconds() + 0.5;
			switch (Step)
			{
			case 0:
				if (Net.Company.OwnedIds.Contains(Lamp))
				{
					Check(false, TEXT("the Lava lamp is not owned yet (CompanyTake DECOR_LavaLamp on the host first)"));
					return Done();
				}
				PC->ShowWishBook(true);
				Book = Cast<UWishBookWidget>(PC->GetWishBookWidget());
				Check(Book != nullptr, TEXT("the book opens"));
				if (!Book)
				{
					return Done();
				}
				Book->ShowItemForTest(Lamp);
				++Step;
				return true;
			case 1:
				Check(Book && FWishBookTestRun::ClickSlate(Book->GetButtonForTest(TEXT("ORDER")), Where), FString::Printf(TEXT("ORDER clicked (%s)"), *Where));
				OrderedAt = W->GetTimeSeconds();
				WaitUntil = W->GetTimeSeconds() + 1.0;
				++Step;
				return true;
			case 2:
			{
				const bool bBought = Net.Company.OwnedIds.Contains(Lamp) && Company->GetReturnBuyerKey(Lamp) == Me;
				const bool bMine = Net.PendingOrder.bValid && Net.PendingOrder.RequesterKey == Me;
				if (bBought)
				{
					Check(true, TEXT("bought (solo at once, or countersigned): RETURN shows"));
					Check(Book && FWishBookTestRun::ClickSlate(Book->GetButtonForTest(TEXT("RETURN")), Where), FString::Printf(TEXT("RETURN clicked (%s)"), *Where));
					WaitUntil = W->GetTimeSeconds() + 1.0;
					++Step;
					return true;
				}
				if (bMine && W->GetTimeSeconds() - OrderedAt < 25.0)
				{
					if (!bToldCountersign)
					{
						bToldCountersign = true;
						Say(TEXT("note"), FString::Printf(TEXT("order No. %04d pending: a crewmate holds Use 1 s on the lectern to countersign"), Net.PendingOrder.RequisitionNo));
					}
					return true;
				}
				Check(false, bMine ? TEXT("not countersigned within 25 s: RETURN not checked")
					: TEXT("ORDER changed nothing (stand at a lectern, in the Hangar, with the money)"));
				Step = 4;
				return true;
			}
			case 3:
				Check(!Net.Company.OwnedIds.Contains(Lamp), TEXT("returned: the lamp is gone, the charge back"));
				++Step;
				return true;
			case 4:
			{
				Check(Book && FWishBookTestRun::ClickSlate(Book->GetButtonForTest(TEXT("CLOSE")), Where), FString::Printf(TEXT("CLOSE clicked (%s)"), *Where));
				FString Mode = TEXT("?");
#if UE_ENABLE_DEBUG_DRAWING
				Mode = PC->GetCurrentInputModeDebugString();
#endif
				Check(!PC->IsWishBookShown() && !PC->ShouldShowMouseCursor() && (Mode == TEXT("?") || Mode.StartsWith(TEXT("Game Only"))),
					FString::Printf(TEXT("the book closed; the input is the game's (%s)"), *Mode.Left(9)));
				return Done();
			}
			default:
				return Done();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs WishBookClientClicksCommand(
		TEXT("ttm.WishBookClientClicks"),
		TEXT("On this machine's player (a client in 2-player PIE): ORDER, RETURN (once bought) and CLOSE clicked through Slate. Stand at a lectern in the Hangar."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FWishBookClientClicks::Active() = MakeUnique<FWishBookClientClicks>(World);
		}));

	FAutoConsoleCommandWithWorldAndArgs WishBookTestCommand(
		TEXT("ttm.WishBookTest"),
		TEXT("R2 headless check on the listen host: the catalogue, the Hangar hold, orders, countersign, cancel, returns, refusals, the gate. "
			"\"quit\" exits with 0 on PASS."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bQuit = Args.ContainsByPredicate([](const FString& Arg) { return Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase); });
			FWishBookTestRun::Active() = MakeUnique<FWishBookTestRun>(World, bQuit);
		}));
}

#undef WISHBOOKTEST_CHECK

#endif
