// Copyright Epic Games, Inc. All Rights Reserved.

// Headless switch-on S3 check, gameplay-coder (Docs/SwitchOn_Plan.md 6.8). Not in shipping builds.
//
//   ttm.DispatchTest host [players 2] [quit]     on the listen host of Lvl_PassengerRun (-game -nullrhi -unattended)
//   ttm.DispatchTest watch                       on a client: logs what it sees, quits when the host goes
//
// The host, in the test sandbox (nothing saved) with records set by hand (UCompanyComponent::DebugSetRecordForTest):
//  - a fresh record: only FREIGHT open, PASSENGERS "Fly 1 run first: 0/1", COMBO taped; the session start picks FREIGHT;
//    every field band CLEAR SKIES; a locked press buzzes and changes nothing;
//  - the pay lines from the statement's own rules: 3,100 / 3,100 / 5,100 (COMBO within 3: per-line rounding);
//  - record 1/0: PASSENGERS opens with "NEW AT GATE 3", the light field (+40) on the cards; record 3/1 (field runs 2):
//    COMBO opens, the full field (+100); the session start picks the newest open key;
//  - a pending lava-lamp order (crew of 2), FREIGHT -> COMBO -> PASSENGERS, countersign: paid once; -> FREIGHT: the
//    return still offered; the dock 4 crates / 3 crates, the bags and one oversize item / the bags / 4 crates; no
//    passenger spawned; the checklist, the board and the HUD line follow each switch; a second press inside 1 s refused;
//  - a client's press (players 2: the real client's controller; solo: no controller): the bell once in 5 s, no change;
//  - the gate open: a press buzzes quietly and changes nothing, no roster for FREIGHT; a new Hangar on PASSENGERS:
//    nothing spawned until the gate, then the roster once.
// Host and client both log "DISPATCHTEST view <side>: ..." each time what they see settles (0.5 s), so the script can
// compare the client's views with the host's; the client also logs what it saw on joining (no clunk or flip replayed).
// Lines: DISPATCHTEST ok|FAIL|note ..., one DISPATCHTEST PASS|FAIL <n> checks, <k> bad. Tools/Tests/mission/dispatch_headless.sh.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Mission/DispatchConsole.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Mission/MissionTypes.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Company/HangarGate.h"
#include "Company/TTMCompanySave.h"
#include "Passengers/CabinSigns.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Vitals/CrewSpectate.h"
#include "ToTheMoonGameMode.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"

namespace TTMDispatchTestLocal
{
	const FName DispatchTestLamp(TEXT("DECOR_LavaLamp"));
	const TCHAR* const DispatchTestKeyB = TEXT("dispatchtest-b");
	/** Seconds between the host's steps: past the console's 1 s settle and the buzz's 0.3 s. */
	constexpr double DispatchTestStepSeconds = 1.3;
	constexpr double DispatchTestSettleSeconds = 0.5;
	constexpr int32 DispatchTestPayTolerance = 3;

	/** The notices the test counts. */
	class FDispatchLogTap : public FOutputDevice
	{
	public:
		int32 NewPassenger = 0;
		int32 NewCombo = 0;
		int32 WouldLike = 0;
		int32 NextRun = 0;
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type, const FName&) override
		{
			if (!V || !FCString::Strstr(V, TEXT("[Dispatch] Notice to all:")))
			{
				return;
			}
			NewPassenger += FCString::Strstr(V, TEXT("NEW AT GATE 3: passenger runs")) ? 1 : 0;
			NewCombo += FCString::Strstr(V, TEXT("NEW AT GATE 3: combo runs")) ? 1 : 0;
			WouldLike += FCString::Strstr(V, TEXT(" would like: ")) ? 1 : 0;
			NextRun += FCString::Strstr(V, TEXT("[Mission] Next run: ")) ? 1 : 0;
		}
	};

	struct FDispatchDock
	{
		int32 Crates = 0;
		int32 Bags = 0;
		int32 Oversize = 0;
		/** The level's totals (held out or not). */
		int32 AllCrates = 0;
		int32 CargoOnlyCrates = 0;
		int32 AllBags = 0;
		int32 AllOversize = 0;
	};

	FDispatchDock DispatchReadDock(UWorld* W)
	{
		FDispatchDock Dock;
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
			if (!Item || !Item->bCountsOnManifest || !Item->CrateType)
			{
				continue;
			}
			const bool bShown = !Item->IsRemovedByGroundCrew();
			if (Item->CrateType->bIsLuggage)
			{
				++Dock.AllBags;
				Dock.Bags += bShown ? 1 : 0;
			}
			else if (Item->CrateType->bIsOversize)
			{
				++Dock.AllOversize;
				Dock.Oversize += bShown ? 1 : 0;
			}
			else
			{
				++Dock.AllCrates;
				Dock.Crates += bShown ? 1 : 0;
				Dock.CargoOnlyCrates += (Item->IsCarriedOnRun(EMissionRunType::Cargo) && !Item->IsCarriedOnRun(EMissionRunType::Mixed)) ? 1 : 0;
			}
		}
		return Dock;
	}

	FString DispatchChecklistText(UWorld* W)
	{
		const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(W);
		if (!Checklist)
		{
			return TEXT("none");
		}
		TArray<FString> Labels;
		for (const FPreflightItemState& Item : Checklist->GetChecklist().Items)
		{
			Labels.Add(UPreflightChecklistComponent::GetItemLabel(Item.Item).ToString());
		}
		return FString::Join(Labels, TEXT(","));
	}

	/** One line of what this machine sees (the same on host and client when replication has caught up). */
	FString DispatchDescribeView(UWorld* W)
	{
		const ADispatchConsole* Console = ADispatchConsole::Find(W);
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
		if (!Console || !Director)
		{
			return FString();
		}
		const int32 Key = Console->GetSelectedKey();
		FDispatchCardView View;
		Console->BuildCardView(FMath::Max(0, Key), View);
		const FDispatchDock Dock = DispatchReadDock(W);
		TArray<FString> Locks;
		TArray<FString> Bordered;
		for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
		{
			FDispatchCardView Each;
			Console->BuildCardView(K, Each);
			Locks.Add(Each.bLocked ? TEXT("taped") : TEXT("open"));
			if (Console->IsCardDrawnSelected(K))
			{
				Bordered.Add(ADispatchConsole::KeyWord(K));
			}
		}
		return FString::Printf(TEXT("hangar %s, key %s (%s, %s), keys %s, border %s, dock %dc/%db/%do, checklist [%s]"),
			Director->IsInHangar() ? TEXT("yes") : TEXT("no"), Key >= 0 ? ADispatchConsole::KeyWord(Key) : TEXT("none"), *View.Name, *View.FieldLine1,
			*FString::Join(Locks, TEXT("/")), Bordered.Num() > 0 ? *FString::Join(Bordered, TEXT("/")) : TEXT("none"), Dock.Crates, Dock.Bags, Dock.Oversize, *DispatchChecklistText(W));
	}

	/** Logs DispatchDescribeView each time it settles. */
	struct FDispatchViewLogger
	{
		FString Pending;
		FString Logged;
		double PendingSince = 0.0;
		void Tick(UWorld* W, const TCHAR* Side)
		{
			const FString Now = DispatchDescribeView(W);
			const double T = W->GetTimeSeconds();
			if (Now != Pending)
			{
				Pending = Now;
				PendingSince = T;
			}
			else if (!Now.IsEmpty() && Now != Logged && T - PendingSince >= DispatchTestSettleSeconds)
			{
				Logged = Now;
				UE_LOG(LogMission, Display, TEXT("DISPATCHTEST view %s: %s"), Side, *Now);
			}
		}
	};

	/** The client: logs what it sees until the host goes. */
	class FDispatchWatchRun
	{
	public:
		explicit FDispatchWatchRun(UWorld* InWorld) : World(InWorld)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDispatchWatchRun::Tick));
			UE_LOG(LogMission, Display, TEXT("DISPATCHTEST client watching"));
		}
		~FDispatchWatchRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }
		static TUniquePtr<FDispatchWatchRun>& Active() { static TUniquePtr<FDispatchWatchRun> Run; return Run; }

	private:
		TWeakObjectPtr<UWorld> World;
		FTSTicker::FDelegateHandle Handle;
		FDispatchViewLogger Logger;
		bool bSeedLogged = false;
		bool bWasClient = false;
		double SeedAt = -1.0;

		bool Tick(float)
		{
			// ExecCmds runs in the start-up world: follow the game world, and quit once it is no longer a client's after
			// having been one (Docs/Gotchas.md, ttm.FieldTest watch)
			UWorld* W = nullptr;
			if (GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (Context.WorldType == EWorldType::Game && Context.World())
					{
						W = Context.World();
						break;
					}
				}
			}
			World = W;
			const bool bClient = W && W->GetNetMode() == NM_Client;
			bWasClient |= bClient;
			if (bWasClient && !bClient)
			{
				UE_LOG(LogMission, Display, TEXT("DISPATCHTEST client: no longer connected to the host, quitting"));
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, 0);
				return false;
			}
			if (!bClient)
			{
				return true;
			}
			const ADispatchConsole* Console = ADispatchConsole::Find(W);
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			if (!Console || !Director || Director->GetPhaseState().PhaseSerial == 0)
			{
				return true;
			}
			if (!bSeedLogged)
			{
				// What a late joiner saw on arrival: the key, and no clunk or card flip replayed (after a second)
				if (SeedAt < 0.0)
				{
					SeedAt = W->GetTimeSeconds();
				}
				else if (W->GetTimeSeconds() - SeedAt > 1.0)
				{
					bSeedLogged = true;
					int32 Flips = 0;
					for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
					{
						Flips += Console->GetCardFlipCount(K);
					}
					UE_LOG(LogMission, Display, TEXT("DISPATCHTEST client joined: key %s, clunks %d, flips %d, lamp %s, border %s"),
						Console->GetSelectedKey() >= 0 ? ADispatchConsole::KeyWord(Console->GetSelectedKey()) : TEXT("none"), Console->GetClunkCount(), Flips,
						Console->IsLampLit(FMath::Max(0, Console->GetSelectedKey())) ? TEXT("lit") : TEXT("off"),
						Console->IsCardDrawnSelected(FMath::Max(0, Console->GetSelectedKey())) ? TEXT("drawn") : TEXT("missing"));
				}
			}
			Logger.Tick(W, TEXT("client"));
			return true;
		}
	};

	/** The host's steps. */
	class FDispatchTestRun
	{
	public:
		FDispatchTestRun(UWorld* InWorld, int32 InPlayers, bool bInQuit) : World(InWorld), Players(InPlayers), bQuit(bInQuit)
		{
			GLog->AddOutputDevice(&Tap);
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDispatchTestRun::Tick));
			UE_LOG(LogMission, Display, TEXT("DISPATCHTEST started: host, %d player(s)"), Players);
		}
		~FDispatchTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
			if (GLog)
			{
				GLog->RemoveOutputDevice(&Tap);
			}
		}
		static TUniquePtr<FDispatchTestRun>& Active() { static TUniquePtr<FDispatchTestRun> Run; return Run; }

	private:
		TWeakObjectPtr<UWorld> World;
		int32 Players = 1;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		FDispatchLogTap Tap;
		FDispatchViewLogger Logger;
		int32 Step = 0;
		double NextAt = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bFinished = false;
		bool bSandbox = false;
		bool bSpawnedConsole = false;
		int32 PaidBefore = 0;
		int32 BellsBefore = 0;
		int32 BuzzBefore = 0;
		int32 FlipsBefore = 0;
		int32 WouldLikeBefore = 0;
		int32 SerialBefore = 0;

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogMission, Display, TEXT("DISPATCHTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What);
		}

		void Note(const FString& What) { UE_LOG(LogMission, Display, TEXT("DISPATCHTEST note %s"), *What); }

		void Finish(const TCHAR* Why)
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			if (UWorld* W = World.Get())
			{
				if (UCompanyComponent* Company = UCompanyComponent::Get(W))
				{
					Company->DebugShopCrewOverride = 0;
					if (bSandbox)
					{
						Company->EndTestSandbox();
					}
				}
			}
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogMission, Display, TEXT("DISPATCHTEST %s %d checks, %d bad (%s)"), bPass ? TEXT("PASS") : TEXT("FAIL"), Checks, Bad, Why);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		static APlayerController* HostPC(UWorld* W)
		{
			for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
			{
				if (APlayerController* PC = It->Get(); PC && PC->IsLocalController())
				{
					return PC;
				}
			}
			return nullptr;
		}

		static APlayerController* RemotePC(UWorld* W)
		{
			for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
			{
				if (APlayerController* PC = It->Get(); PC && !PC->IsLocalController() && PC->PlayerState)
				{
					return PC;
				}
			}
			return nullptr;
		}

		void SetRecord(UCompanyComponent& Company, int32 Runs, int32 PassengerRuns, int32 FieldRuns)
		{
			FCompanyRecord Record = Company.GetNetState().Company.Record;
			Record.RunsCompleted = Runs;
			Record.PassengerRunsCompleted = PassengerRuns;
			Record.FieldRunsCompleted = FieldRuns;
			Check(Company.DebugSetRecordForTest(Record), FString::Printf(TEXT("the record set to runs %d, passenger runs %d, field runs %d"), Runs, PassengerRuns, FieldRuns));
		}

		/** The locks, unlock lines, prompts and field bands for a record. FieldWant: 0 none, 1 light, 2 full. */
		void CheckCards(UWorld* W, const ADispatchConsole& Console, const TCHAR* When, bool bPassOpen, bool bComboOpen, uint8 FieldWant, EMissionRunType PickWant)
		{
			const APlayerController* PC = HostPC(W);
			const bool bOpenWant[ADispatchConsole::KeyCount] = { true, bPassOpen, bComboOpen };
			const TCHAR* const UnlockWant[ADispatchConsole::KeyCount] = { TEXT(""), TEXT("Fly 1 run first: 0/1"), TEXT("Fly 1 passenger run first: 0/1") };
			for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
			{
				FDispatchCardView View;
				Console.BuildCardView(K, View);
				const FString Prompt = Console.GetKeyPrompt(K, PC).ToString();
				const bool bLineOk = bOpenWant[K] ? View.UnlockLine.IsEmpty() : View.UnlockLine == UnlockWant[K];
				FString PromptWant;
				if (!bOpenWant[K])
				{
					PromptWant = FString::Printf(TEXT("%s: %s"), ADispatchConsole::KeyWord(K), K == 1 ? TEXT("fly 1 run first") : TEXT("fly 1 passenger run first"));
				}
				else
				{
					PromptWant = FString::Printf(TEXT("%s: %s"), ADispatchConsole::KeyWord(K), View.bSelected ? TEXT("the next run") : TEXT("pick this run"));
				}
				Check(View.bLocked == !bOpenWant[K] && bLineOk && Prompt == PromptWant,
					FString::Printf(TEXT("%s: %s %s (want %s), unlock \"%s\", prompt \"%s\" (want \"%s\")"), When, ADispatchConsole::KeyWord(K),
						View.bLocked ? TEXT("taped") : TEXT("open"), bOpenWant[K] ? TEXT("open") : TEXT("taped"), *View.UnlockLine, *Prompt, *PromptWant));

				// The field band (S1's rule), only where the template flies a field
				const UMissionTemplate* Data = UMissionTemplate::OrDefaults(View.Template);
				const uint8 Want = Data->AsteroidField.bEnabled ? FieldWant : 0;
				if (!Data->AsteroidField.bEnabled && FieldWant > 0)
				{
					Note(FString::Printf(TEXT("%s: %s's template (%s) has no asteroid field: CLEAR SKIES expected"), When, ADispatchConsole::KeyWord(K), *GetNameSafe(View.Template)));
				}
				const TCHAR* const Line1Want = Want == 2 ? TEXT("ASTEROID AREA") : (Want == 1 ? TEXT("LIGHT ASTEROID AREA") : TEXT("CLEAR SKIES"));
				const FString Line2Want = Want == 2 ? TEXT("HAZARD PAY +100") : (Want == 1 ? TEXT("HAZARD PAY +40") : FString());
				Check(View.FieldKind == Want && View.FieldLine1 == Line1Want && View.FieldLine2 == Line2Want,
					FString::Printf(TEXT("%s: %s's field band \"%s\" / \"%s\" (want \"%s\" / \"%s\")"), When, ADispatchConsole::KeyWord(K), *View.FieldLine1, *View.FieldLine2,
						Line1Want, *Line2Want));
				Check(Console.IsTapeShown(K) == View.bLocked || !Console.HasCardTexture(K),
					FString::Printf(TEXT("%s: %s's Gibby tape %s"), When, ADispatchConsole::KeyWord(K), Console.IsTapeShown(K) ? TEXT("shown") : TEXT("hidden")));
			}
			EMissionRunType Picked = EMissionRunType::Cargo;
			Check(ADispatchConsole::PickSessionStartRunType(W, Picked) && Picked == PickWant,
				FString::Printf(TEXT("%s: a session's first Hangar opens on %s (want %s)"), When,
					ADispatchConsole::KeyWord(ADispatchConsole::KeyIndexForRunType(Picked)), ADispatchConsole::KeyWord(ADispatchConsole::KeyIndexForRunType(PickWant))));
		}

		/** After a switch: the key, the dock, the checklist, the board, the HUD line, no passengers. */
		void CheckSwitched(UWorld* W, const ADispatchConsole& Console, int32 KeyWant)
		{
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			const EMissionRunType RunType = ADispatchConsole::KeyRunType(KeyWant);
			const TCHAR* const Word = ADispatchConsole::KeyWord(KeyWant);
			FDispatchCardView View;
			Console.BuildCardView(KeyWant, View);
			Check(Console.GetSelectedKey() == KeyWant && Director->IsInHangar() && Director->GetPhaseState().RunType == RunType
				&& Director->GetSelectedTemplate() == Console.GetKeyTemplate(KeyWant) && View.bSelected && Console.IsLampLit(KeyWant),
				FString::Printf(TEXT("%s: chosen, still in the Hangar, the director's template %s, the lamp %s"), Word, *GetNameSafe(Director->GetSelectedTemplate()),
					Console.IsLampLit(KeyWant) ? TEXT("lit") : TEXT("off")));
			bool bBorderOnlyHere = true;
			for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
			{
				bBorderOnlyHere &= Console.IsCardDrawnSelected(K) == (K == KeyWant);
			}
			Check(bBorderOnlyHere, FString::Printf(TEXT("%s: only its card is drawn with the Signal Blue border"), Word));

			const FDispatchDock Dock = DispatchReadDock(W);
			const int32 CratesWant = RunType == EMissionRunType::Cargo ? Dock.AllCrates : (RunType == EMissionRunType::Mixed ? Dock.AllCrates - Dock.CargoOnlyCrates : 0);
			const int32 BagsWant = RunType == EMissionRunType::Cargo ? 0 : Dock.AllBags;
			const int32 OversizeWant = (RunType == EMissionRunType::Mixed && Dock.AllOversize > 0) ? 1 : 0;
			Check(Dock.Crates == CratesWant && Dock.Bags == BagsWant && Dock.Oversize == OversizeWant,
				FString::Printf(TEXT("%s: the dock shows %d crate(s), %d bag(s), %d oversize item(s) (want %d, %d, %d)"), Word, Dock.Crates, Dock.Bags, Dock.Oversize,
					CratesWant, BagsWant, OversizeWant));

			const FString Checklist = DispatchChecklistText(W);
			const FString Straps = UPreflightChecklistComponent::GetItemLabel(EPreflightItem::Straps).ToString();
			const FString Belts = UPreflightChecklistComponent::GetItemLabel(EPreflightItem::SeatBelts).ToString();
			TArray<FString> Items;
			Checklist.ParseIntoArray(Items, TEXT(","));
			const bool bStrapsWant = RunType != EMissionRunType::Passenger;
			const bool bBeltsWant = RunType != EMissionRunType::Cargo;
			Check(Items.Contains(Straps) == bStrapsWant && Items.Contains(Belts) == bBeltsWant,
				FString::Printf(TEXT("%s: the checklist [%s] (%s %s, %s %s)"), Word, *Checklist, *Straps, bStrapsWant ? TEXT("listed") : TEXT("not listed"),
					*Belts, bBeltsWant ? TEXT("listed") : TEXT("not listed")));

			const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(W);
			Check(Manifest && Manifest->GetRosterStartsThisMission() == 0 && Manifest->GetManifest().Entries.Num() == 0,
				FString::Printf(TEXT("%s: nobody spawned in the Hangar (roster starts %d, %d passenger(s))"), Word, Manifest ? Manifest->GetRosterStartsThisMission() : -1,
					Manifest ? Manifest->GetManifest().Entries.Num() : -1));

			int32 Boards = 0;
			for (TActorIterator<ADepartureBoard> It(W); It; ++It)
			{
				++Boards;
				Check(It->GetFrontLineText(0) == TEXT("GATE 3  CLOSED") && It->GetFrontLineText(1) == View.Name.ToUpper() && It->GetFrontLineText(2) == TEXT("BOARDING SOON"),
					FString::Printf(TEXT("%s: the board %s reads \"%s\" / \"%s\" / \"%s\""), Word, *It->GetName(), *It->GetFrontLineText(0), *It->GetFrontLineText(1),
						*It->GetFrontLineText(2)));
			}
			if (Boards == 0)
			{
				Note(TEXT("no departure board in this level"));
			}
			TArray<FString> Hud;
			TTMHangar::BuildHudLines(HostPC(W), Hud);
			const FString HudWant = FString::Printf(TEXT("Next run: %s (%s)."), *ADispatchConsole::KeyTitle(KeyWant), *View.Name);
			Check(Hud.Num() > 0 && Hud.Last().StartsWith(HudWant), FString::Printf(TEXT("%s: the HUD's last Hangar line \"%s\""), Word, Hud.Num() ? *Hud.Last() : TEXT("")));
		}

		static int32 SumFlips(const ADispatchConsole& Console)
		{
			int32 Flips = 0;
			for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
			{
				Flips += Console.GetCardFlipCount(K);
			}
			return Flips;
		}

		void Press(ADispatchConsole& Console, int32 Key, APlayerController* By, const TCHAR* Who)
		{
			UE_LOG(LogMission, Display, TEXT("DISPATCHTEST press %s by %s"), ADispatchConsole::KeyWord(Key), Who);
			Console.ServerPressKey(Key, By);
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			if (!W || bFinished)
			{
				return !bFinished && W;
			}
			const double Now = W->GetTimeSeconds();
			AToTheMoonGameMode* GameMode = W->GetAuthGameMode<AToTheMoonGameMode>();
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			UCompanyComponent* Company = UCompanyComponent::Get(W);
			UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(W);
			APlayerController* Host = HostPC(W);
			if (Now > 600.0)
			{
				Check(false, FString::Printf(TEXT("timed out at step %d"), Step));
				Finish(TEXT("timeout"));
				return false;
			}
			if (!GameMode || !Director || !Company || !Manifest || !Host || !Host->GetPawn() || Now < 4.0)
			{
				if (Now > 60.0)
				{
					Check(false, TEXT("a game mode, the director, the company, the passenger manifest and the host's pawn after 60 s"));
					Finish(TEXT("setup"));
				}
				return true;
			}
			Logger.Tick(W, TEXT("host"));
			if (Now < NextAt)
			{
				return true;
			}
			NextAt = Now + DispatchTestStepSeconds;
			ADispatchConsole* Console = ADispatchConsole::Find(W);
			const FCompanyNetState& Net = Company->GetNetState();
			const FString HostKey = UCrewLossSubsystem::GetPlayerKey(Host->PlayerState);
			const FString HostName = Host->PlayerState ? Host->PlayerState->GetPlayerName() : FString(TEXT("Host"));
			FString Line;
			bool bMoney = false;

			switch (Step++)
			{
			case 0:
			{
				if (!UTTMCompanySave::IsUsingTestSaves())
				{
					Check(false, TEXT("refused: test saves are off (run -unattended or set ttm.Company.TestSaves 1)"));
					Finish(TEXT("real saves"));
					return false;
				}
				Company->BeginTestSandbox(TEXT("ttm.DispatchTest"));
				bSandbox = Company->IsTestSandbox();
				Check(bSandbox, TEXT("the test sandbox is on: saving off"));
				SetRecord(*Company, 0, 0, 0);
				if (!Console)
				{
					// Before editor-operator places it: a console beside the host, so the rules can still be checked
					const APawn* Pawn = Host->GetPawn();
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					const FRotator Facing(0.0f, Pawn->GetActorRotation().Yaw + 180.0f, 0.0f);
					W->SpawnActor<ADispatchConsole>(ADispatchConsole::StaticClass(), Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 250.0f - FVector(0, 0, 90),
						Facing, Params);
					bSpawnedConsole = true;
					Note(TEXT("no Dispatch Console in this level: one spawned for the test (run Tools/Tests/mission/s3_place_console.py)"));
				}
				Check(GameMode->StartMission(EMissionRunType::Cargo, true) && Director->IsInHangar(), TEXT("into the Hangar on a freight run"));
				break;
			}
			case 1:
			{
				// players 2: wait for the client (it joins into the Hangar: the late joiner)
				if (Players > 1 && !RemotePC(W))
				{
					--Step;
					if (Now > 150.0)
					{
						Check(false, TEXT("no client joined within 150 s"));
						Finish(TEXT("no client"));
						return false;
					}
					return true;
				}
				Check(Console != nullptr, TEXT("a Dispatch Console in the world"));
				if (!Console)
				{
					Finish(TEXT("no console"));
					return false;
				}
				const FDispatchDock Dock = DispatchReadDock(W);
				Check(Dock.AllCrates == 4 && Dock.AllCrates - Dock.CargoOnlyCrates == 3,
					FString::Printf(TEXT("the level's crates: %d, %d of them on combo runs (want 4 and 3: C-02 freight only, s3_place_console.py)"), Dock.AllCrates,
						Dock.AllCrates - Dock.CargoOnlyCrates));
				for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
				{
					Check(Console->GetKeyTemplate(K) != nullptr && Console->GetKeyTarget(K) != nullptr,
						FString::Printf(TEXT("%s: template %s, a Use target"), ADispatchConsole::KeyWord(K), *GetNameSafe(Console->GetKeyTemplate(K))));
				}
				// The pay lines: the statement's best gross (per-line rounding, as PayoutComponent builds it)
				const int32 PayWant[ADispatchConsole::KeyCount] = { 3100, 3100, 5100 };
				const TCHAR* const NameWant[ADispatchConsole::KeyCount] = { TEXT("Gibby Freight 001"), TEXT("Depot Shuttle 001"), TEXT("Depot Combo 001") };
				for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
				{
					FDispatchCardView View;
					Console->BuildCardView(K, View);
					const int32 Tolerance = K == 2 ? DispatchTestPayTolerance : 0;
					Check(FMath::Abs(View.BestPay - PayWant[K]) <= Tolerance && View.PayLine == FString::Printf(TEXT("Pays up to %s"), *FText::AsNumber(View.BestPay).ToString()),
						FString::Printf(TEXT("%s: \"%s\" (want %d, within %d)"), ADispatchConsole::KeyWord(K), *View.PayLine, PayWant[K], Tolerance));
					Check(View.Name == NameWant[K], FString::Printf(TEXT("%s: contract \"%s\" (want \"%s\")"), ADispatchConsole::KeyWord(K), *View.Name, NameWant[K]));
					Note(FString::Printf(TEXT("%s card: \"%s\" / \"%s\" / advice \"%s\" / %d head(s)"), ADispatchConsole::KeyWord(K), *View.Name, *View.Aboard,
						*FString::Join(View.AdviceLines, TEXT(" | ")), View.CrewHeads));
				}
				CheckCards(W, *Console, TEXT("fresh"), false, false, 0, EMissionRunType::Cargo);
				CheckSwitched(W, *Console, 0);
				BuzzBefore = Console->GetBuzzCount();
				SerialBefore = Director->GetPhaseState().PhaseSerial;
				Press(*Console, 1, Host, TEXT("the host (locked)"));
				break;
			}
			case 2:
				Check(Console->GetSelectedKey() == 0 && Director->GetPhaseState().PhaseSerial == SerialBefore && Console->GetBuzzCount() == BuzzBefore + 1,
					FString::Printf(TEXT("a locked PASSENGERS press: buzzed (%d), nothing changed"), Console->GetBuzzCount() - BuzzBefore));
				SetRecord(*Company, 1, 0, 0);
				break;
			case 3:
				Check(Tap.NewPassenger == 1 && Tap.NewCombo == 0, FString::Printf(TEXT("after run 1: \"NEW AT GATE 3: passenger runs!\" x%d, combo x%d"), Tap.NewPassenger, Tap.NewCombo));
				CheckCards(W, *Console, TEXT("record 1/0"), true, false, 1, EMissionRunType::Passenger);
				SetRecord(*Company, 3, 1, 2);
				break;
			case 4:
				Check(Tap.NewPassenger == 1 && Tap.NewCombo == 1, FString::Printf(TEXT("after a passenger run: \"NEW AT GATE 3: combo runs!\" x%d"), Tap.NewCombo));
				CheckCards(W, *Console, TEXT("record 3/1"), true, true, 2, EMissionRunType::Mixed);
				// The pending order (a crew of two)
				Company->DebugShopCrewOverride = 2;
				{
					TArray<FString> Lines;
					Company->RunDebugCommand(TEXT("Take"), DispatchTestLamp.ToString(), Host, Lines);
					Company->RunDebugCommand(TEXT("Bank"), TEXT("1000"), Host, Lines);
				}
			{
				// (the action before the message: a Check's two arguments are evaluated in either order)
				const bool bOrdered = Company->ServerShopAction(EWishBookAction::Order, DispatchTestLamp, HostKey, HostName, true, Line, bMoney);
				Check(bOrdered && Net.PendingOrder.bValid && Net.Company.Bank == 1000,
					FString::Printf(TEXT("the lava lamp ordered, pending a countersign (bank %d, \"%s\")"), Net.Company.Bank, *Line));
			}
				PaidBefore = Net.PaidSerial;
				Press(*Console, 2, Host, TEXT("the host"));
				break;
			case 5:
				CheckSwitched(W, *Console, 2);
				Check(Net.PendingOrder.bValid && Net.Company.Bank == 1000, TEXT("COMBO: the order still pending, the bank untouched"));
				FlipsBefore = SumFlips(*Console);
				Press(*Console, 1, Host, TEXT("the host"));
				break;
			case 6:
				// Two switches (COMBO, PASSENGERS), then the countersign
				CheckSwitched(W, *Console, 1);
				Check(SumFlips(*Console) == FlipsBefore, FString::Printf(TEXT("COMBO to PASSENGERS: the border moved with no card flip (%d flip(s))"),
					SumFlips(*Console) - FlipsBefore));
				Check(Net.PendingOrder.bValid && Net.Company.Bank == 1000, TEXT("PASSENGERS: the order still pending after two switches"));
			{
				const bool bSigned = Company->ServerShopAction(EWishBookAction::Countersign, NAME_None, DispatchTestKeyB, TEXT("Bee"), false, Line, bMoney);
				Check(bSigned && !Net.PendingOrder.bValid
					&& Net.Company.Bank == 600 && Net.PaidSerial == PaidBefore + 1 && Net.ReturnableIds.Contains(DispatchTestLamp),
					FString::Printf(TEXT("countersigned: paid once (bank %d, paid serial +%d), returnable"), Net.Company.Bank, Net.PaidSerial - PaidBefore));
			}
				// FREIGHT, then COMBO at once: the second inside the 1 s settle is refused
				Press(*Console, 0, Host, TEXT("the host"));
				Press(*Console, 2, Host, TEXT("the host, at once"));
				Check(Console->GetSelectedKey() == 0 && Director->GetPhaseState().RunType == EMissionRunType::Cargo,
					TEXT("two presses at once: the first taken (FREIGHT), the second refused inside 1 s"));
				break;
			case 7:
			{
				CheckSwitched(W, *Console, 0);
				Check(Net.Company.Bank == 600 && Net.ReturnableIds.Contains(DispatchTestLamp) && Net.Company.OwnedIds.Contains(DispatchTestLamp),
					FString::Printf(TEXT("FREIGHT again: the lamp owned and still returnable, bank %d"), Net.Company.Bank));
				// A client's press: the bell, no change
				APlayerController* Client = Players > 1 ? RemotePC(W) : nullptr;
				BellsBefore = Console->GetBellCount();
				WouldLikeBefore = Tap.WouldLike;
				SerialBefore = Director->GetPhaseState().PhaseSerial;
				Press(*Console, 1, Client, Client ? TEXT("the client") : TEXT("a client (no controller)"));
				Press(*Console, 1, Client, TEXT("the same client again"));
				Check(Console->GetSelectedKey() == 0 && Director->GetPhaseState().PhaseSerial == SerialBefore && Console->GetBellCount() == BellsBefore + 1,
					FString::Printf(TEXT("a client's PASSENGERS twice: no change, the bell x%d (once in 5 s)"), Console->GetBellCount() - BellsBefore));
				// The host's own selected key: nothing
				Press(*Console, 0, Host, TEXT("the host (already down)"));
				Check(Director->GetPhaseState().PhaseSerial == SerialBefore, TEXT("FREIGHT again by the host: already the next run, nothing restarted"));
				break;
			}
			case 8:
				// (the log tap sees a line a moment late: counted a step on)
				Check(Tap.WouldLike == WouldLikeBefore + 1, FString::Printf(TEXT("\"<name> would like: PASSENGERS\" to all x%d (want 1)"), Tap.WouldLike - WouldLikeBefore));
				Check(Director->ServerOpenGate(TEXT("DispatchTest")) && !Director->IsInHangar(), TEXT("the gate opens on FREIGHT"));
				break;
			case 9:
				Check(Manifest->GetRosterStartsThisMission() == 0 && Manifest->GetManifest().Entries.Num() == 0, TEXT("FREIGHT boarding: no roster"));
				BuzzBefore = Console->GetBuzzCount();
				SerialBefore = Director->GetPhaseState().PhaseSerial;
				Press(*Console, 2, Host, TEXT("the host (gate open)"));
				Check(Director->GetPhaseState().PhaseSerial == SerialBefore && Director->GetPhaseState().RunType == EMissionRunType::Cargo
					&& Console->GetBuzzCount() == BuzzBefore + 1 && Console->GetKeyPrompt(2, Host).ToString() == TEXT("The gate is open: next Hangar"),
					TEXT("the gate open: COMBO buzzes, nothing changes, the prompt says next Hangar"));
				Check(GameMode->StartMission(EMissionRunType::Passenger, true) && Director->IsInHangar(), TEXT("a new Hangar on PASSENGERS"));
				break;
			case 10:
				CheckSwitched(W, *Console, 1);
				Check(Director->ServerOpenGate(TEXT("DispatchTest")), TEXT("the gate opens on PASSENGERS"));
				break;
			case 11:
				Check(Manifest->GetRosterStartsThisMission() == 1 && Manifest->GetManifest().Entries.Num() > 0,
					FString::Printf(TEXT("PASSENGERS boarding: the roster once (%d start(s), %d passenger(s))"), Manifest->GetRosterStartsThisMission(),
						Manifest->GetManifest().Entries.Num()));
				// One per accepted switch (COMBO, PASSENGERS, FREIGHT); none for a refused, a locked or an already-down press
				Check(Tap.NextRun == 3, FString::Printf(TEXT("\"Next run:\" notices to all: %d (want 3)"), Tap.NextRun));
				NextAt = Now + 3.0;	// the client's views settle
				break;
			default:
				if (bSpawnedConsole)
				{
					Note(TEXT("the console was spawned by the test: place it in the level"));
				}
				Finish(TEXT("done"));
				return false;
			}
			return !bFinished;
		}
	};

	void DispatchTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		const FString Case = Args.Num() > 0 ? Args[0].ToLower() : FString();
		bool bQuit = false;
		int32 Players = 1;
		for (int32 Index = 1; Index < Args.Num(); ++Index)
		{
			bQuit |= Args[Index].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
			if (Args[Index].Equals(TEXT("players"), ESearchCase::IgnoreCase) && Args.IsValidIndex(Index + 1))
			{
				Players = FMath::Clamp(FCString::Atoi(*Args[Index + 1]), 1, 4);
			}
		}
		if (Case == TEXT("watch"))
		{
			FDispatchWatchRun::Active() = MakeUnique<FDispatchWatchRun>(World);
			return;
		}
		if (Case != TEXT("host"))
		{
			UE_LOG(LogMission, Display, TEXT("usage: ttm.DispatchTest host [players 2] [quit] | ttm.DispatchTest watch"));
			return;
		}
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogMission, Display, TEXT("DISPATCHTEST host needs the host's world"));
			return;
		}
		FDispatchTestRun::Active() = MakeUnique<FDispatchTestRun>(World, Players, bQuit);
	}

	static FAutoConsoleCommandWithWorldAndArgs GDispatchTestCommand(
		TEXT("ttm.DispatchTest"),
		TEXT("Switch-on S3, the Dispatch Console (Lvl_PassengerRun): ttm.DispatchTest host [players 2] [quit] on the host, ttm.DispatchTest watch on a client. "
			"Logs DISPATCHTEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DispatchTestCommand));
}

#endif // !UE_BUILD_SHIPPING
