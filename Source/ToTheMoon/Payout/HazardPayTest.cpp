// Copyright Epic Games, Inc. All Rights Reserved.

// Headless switch-on S1 check, gameplay-coder (Docs/SwitchOn_Plan.md 4.1). Not in shipping builds.
//
//   ttm.HazardPayTest <runs|limit> [quit]
//
// On the listen host (-game -nullrhi -unattended). The templates' own field flags (NavField template: the asset's
// setting, also in an -unattended process), no record override: the company's real record decides each field.
//   runs  (Lvl_CargoRun) a fresh test company (test save slot 3, then the test sandbox: nothing more is written) flies five
//         cargo runs to the real Payout statement: Cruise on AUTO until the field is passed (20 s with none), then the
//         phases on (MissionNext, DockNow, the unload, the refuel). Wants: fields none, light, light, full, full; hazard
//         pay 0, 40, 40, 100 and FieldRunsCompleted 0, 1, 2, 3; run 5 is a TOTAL LOSS once its field is awake (hazard
//         pay 0, FieldRunsCompleted stays 3). Pillbox P3: the ledger says NEW IN THE CATALOGUE for UPG_Pillbox on run 4 only. The PA: the maiden-run line once on run 1 only, the field call once on each
//         field run, never both on one run; when each field wakes and passes, seconds into Cruise.
//   limit (Lvl_PassengerRun) a passenger run with a full field (record override 3/2) and a blowout forced due: the
//         Cruise leg's length and the field's wake (10-30 s into Cruise, both cases); a second after the field is passed
//         the time limit fires (ttm.Nav.CruiseLimitSeconds): one
//         "[Blowout] skipped: the Cruise time limit" line, then In-flight Events runs 15 s with no warning or burst.
// Lines: HAZARDPAYTEST ok|FAIL ..., one HAZARDPAYTEST PASS|FAIL <case> <n> checks, <k> bad. Tools/Tests/payout/hazard_pay_headless.sh.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Payout/PayoutComponent.h"
#include "Payout/PayoutTypes.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Company/TTMCompanySave.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTypes.h"
#include "Passengers/InFlightEventComponent.h"
#include "Vitals/CrewSpectate.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"

namespace TTMHazardPayTestLocal
{
	/** The log lines the test counts (the PA, the time limit, the blowout). */
	class FHazardPayLogTap : public FOutputDevice
	{
	public:
		int32 MaidenLines = 0;
		int32 FieldCallLines = 0;
		int32 LimitLines = 0;
		int32 BlowoutLimitSkips = 0;
		int32 BlowoutWarnings = 0;
		int32 BlowoutDueLines = 0;
		double LastFieldCallTime = -1.0;
		double LastMaidenTime = -1.0;
		TWeakObjectPtr<UWorld> World;

		double Now() const
		{
			const UWorld* W = World.Get();
			const AGameStateBase* GameState = W ? W->GetGameState() : nullptr;
			return GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
		}

		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			if (!V)
			{
				return;
			}
			if (FCString::Strstr(V, TEXT("[PA] ")) && FCString::Strstr(V, TEXT("Clear skies on your maiden run")))
			{
				++MaidenLines;
				LastMaidenTime = Now();
			}
			if (FCString::Strstr(V, TEXT("[PA] ")) && FCString::Strstr(V, TEXT("scenic asteroid area")))
			{
				++FieldCallLines;
				LastFieldCallTime = Now();
			}
			if (FCString::Strstr(V, TEXT("[Nav] Backstop: Cruise has run")))
			{
				++LimitLines;
			}
			if (FCString::Strstr(V, TEXT("[Blowout] skipped: the Cruise time limit")))
			{
				++BlowoutLimitSkips;
			}
			if (FCString::Strstr(V, TEXT("[Blowout] Warning (")))
			{
				++BlowoutWarnings;
			}
			if (FCString::Strstr(V, TEXT("a blowout is due in In-flight Events")))
			{
				++BlowoutDueLines;
			}
		}
	};

	struct FHazardPayRun
	{
		EAsteroidFieldKind Kind;
		int32 HazardPay;
		bool bTotalLoss;
	};

	const FHazardPayRun HazardPayRuns[] = {
		{ EAsteroidFieldKind::None, 0, false },
		{ EAsteroidFieldKind::Light, 40, false },
		{ EAsteroidFieldKind::Light, 40, false },
		{ EAsteroidFieldKind::Full, 100, false },
		{ EAsteroidFieldKind::Full, 0, true },
	};

	const TCHAR* HazardPayKindName(EAsteroidFieldKind Kind)
	{
		return Kind == EAsteroidFieldKind::Light ? TEXT("light") : (Kind == EAsteroidFieldKind::Full ? TEXT("full") : TEXT("none"));
	}

	enum class EHazardPayStep : uint8 { WaitWorld, Setup, Start, Ready, Launch, Leg, InCruise, Post, PayoutWait, LimitAfter, Done };

	class FHazardPayTestRun
	{
	public:
		FHazardPayTestRun(UWorld* InWorld, const FString& InCase, bool bInQuit) : World(InWorld), Case(InCase), bQuit(bInQuit)
		{
			Tap.World = InWorld;
			GLog->AddOutputDevice(&Tap);
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FHazardPayTestRun::Tick));
			UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST started: %s"), *Case);
		}
		~FHazardPayTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
			if (GLog)
			{
				GLog->RemoveOutputDevice(&Tap);
			}
		}
		static TUniquePtr<FHazardPayTestRun>& Active() { static TUniquePtr<FHazardPayTestRun> Run; return Run; }

	private:
		TWeakObjectPtr<UWorld> World;
		FString Case;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		FHazardPayLogTap Tap;
		EHazardPayStep Step = EHazardPayStep::WaitWorld;
		double StepAt = 0.0;
		int32 RunIndex = 0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bFinished = false;
		bool bSandbox = false;
		// per run
		int32 OpeningRuns = 0;
		int32 OpeningFieldRuns = 0;
		int32 MaidenAtStart = 0;
		int32 FieldCallsAtStart = 0;
		double CruiseStart = 0.0;
		double WokeIn = -1.0;
		double PassedIn = -1.0;
		bool bLossSent = false;
		int32 PostPhaseSerial = -1;
		double PostPhaseAt = 0.0;
		int32 PostActions = 0;
		int32 PayoutSerial = -1;
		bool bLimitSet = false;
		int32 DueLinesAtStart = 0;

		void Next(EHazardPayStep InStep, double Now) { Step = InStep; StepAt = Now; }

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What);
		}

		void Finish(const TCHAR* Why)
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			if (IConsoleVariable* Limit = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Nav.CruiseLimitSeconds")))
			{
				Limit->Set(0.0f, ECVF_SetByCode);
			}
			if (UWorld* W = World.Get())
			{
				if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(W))
				{
					Field->SetDebugRecordOverride(-1, 0);
				}
				Exec(W, TEXT("NavFieldGod off"));
				Exec(W, TEXT("EventBlowoutRoll roll"));
				if (UCompanyComponent* Company = UCompanyComponent::Get(W); Company && bSandbox)
				{
					Company->EndTestSandbox();
				}
			}
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST %s %s %d checks, %d bad (%s)"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Case, Checks, Bad, Why);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		static APlayerController* PCOf(UWorld* W) { return W ? W->GetFirstPlayerController() : nullptr; }

		void Exec(UWorld* W, const TCHAR* Command)
		{
			UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST exec: %s"), Command);
			if (APlayerController* PC = PCOf(W))
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		double ServerNow(const UWorld* W) const
		{
			const AGameStateBase* GameState = W ? W->GetGameState() : nullptr;
			return GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
		}

		/** After the Cruise leg: move each phase on the way a crew would (dock, unload and sign, refuel and depart), with
		 *  MissionNext when a phase is still there 6 s later. True once in Payout. */
		bool StepPostPhases(UWorld* W, UMissionDirectorComponent& Director, double Now)
		{
			const FMissionPhaseState& State = Director.GetPhaseState();
			if (State.Phase == EMissionPhase::Payout)
			{
				return true;
			}
			if (State.PhaseSerial != PostPhaseSerial)
			{
				PostPhaseSerial = State.PhaseSerial;
				PostPhaseAt = Now;
				PostActions = 0;
			}
			const double In = Now - PostPhaseAt;
			if (PostActions == 0 && In > 1.0)
			{
				PostActions = 1;
				switch (State.Phase)
				{
				case EMissionPhase::Arrival:		Exec(W, TEXT("DockNow")); break;
				case EMissionPhase::CargoUnload:	Exec(W, TEXT("CargoToZone all")); Exec(W, TEXT("SignDelivery")); break;
				case EMissionPhase::Refuel:			Exec(W, TEXT("RefuelFill 100")); Exec(W, TEXT("Depart")); break;
				default:							Exec(W, TEXT("MissionNext")); break;
				}
			}
			else if (In > 6.0 + 6.0 * (PostActions - 1) && PostActions < 4)
			{
				++PostActions;
				Exec(W, TEXT("MissionNext"));
			}
			return false;
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			if (!W || bFinished)
			{
				return !bFinished;
			}
			const double Now = W->GetTimeSeconds();
			const double In = Now - StepAt;
			UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(W);
			UShipNavComponent* Nav = UShipNavComponent::Get(W);
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			UCompanyComponent* Company = UCompanyComponent::Get(W);
			const UPayoutComponent* Payout = UPayoutComponent::Get(W);
			if (Now > 2400.0)
			{
				Check(false, FString::Printf(TEXT("timed out in step %d (run %d)"), static_cast<int32>(Step), RunIndex + 1));
				Finish(TEXT("timeout"));
				return false;
			}
			if (!Field || !Nav || !Director || !Company || !Payout)
			{
				if (Now > 30.0)
				{
					Check(false, TEXT("no field, nav, director, company or payout component"));
					Finish(TEXT("setup"));
				}
				return true;
			}
			const bool bRuns = Case == TEXT("runs");
			const FHazardPayRun& Run = HazardPayRuns[FMath::Min<int32>(RunIndex, UE_ARRAY_COUNT(HazardPayRuns) - 1)];
			const FShipNavLegInfo& Leg = Nav->GetLegInfo();
			const EMissionPhase Phase = Director->GetCurrentPhase();
			const FCompanyRecord& Record = Company->GetNetState().Company.Record;

			switch (Step)
			{
			case EHazardPayStep::WaitWorld:
				if (W->HasBegunPlay() && PCOf(W) && PCOf(W)->GetPawn() && Now > 2.0)
				{
					Next(EHazardPayStep::Setup, Now);
				}
				break;

			case EHazardPayStep::Setup:
				if (In > 1.0)
				{
					// The runs case deletes and remakes company 3: never on the real saves
					if (bRuns && !UTTMCompanySave::IsUsingTestSaves())
					{
						Check(false, TEXT("refused: test saves are off (set ttm.Company.TestSaves 1 or run -unattended)"));
						Finish(TEXT("real saves"));
						return false;
					}
					Exec(W, TEXT("NavField template"));
					Exec(W, TEXT("NavFieldGod on"));
					Exec(W, TEXT("ttm.Field.Gentle auto"));
					if (bRuns)
					{
						Exec(W, TEXT("EventBlowoutRoll off"));
						// CompanyDelete refuses the company being flown for, and the last run left slot 3 active (the next
						// session's company): fly for slot 1 first (test saves; made if empty), then remake slot 3
						if (Company->GetNetState().Slot == 3)
						{
							Exec(W, TEXT("CompanyLoad 1"));
							Exec(W, TEXT("CompanyNew 1 Hazard Pay Scratch"));
						}
						Exec(W, TEXT("CompanyDelete 3"));
						Exec(W, TEXT("CompanyNew 3 Hazard Pay Test"));
						Field->SetDebugRecordOverride(-1, 0);
					}
					else
					{
						Exec(W, TEXT("EventBlowoutRoll on"));
						Field->SetDebugRecordOverride(3, 2);
					}
					Company->BeginTestSandbox(TEXT("ttm.HazardPayTest"));
					bSandbox = Company->IsTestSandbox();
					Check(bSandbox, TEXT("the test sandbox is on: saving off"));
					if (bRuns)
					{
						const FCompanyRecord& Fresh = Company->GetNetState().Company.Record;
						Check(Fresh.RunsCompleted == 0 && Fresh.FieldRunsCompleted == 0,
							FString::Printf(TEXT("a fresh test company \"%s\": runs %d, field runs %d"), *Company->GetNetState().Company.CompanyName,
								Fresh.RunsCompleted, Fresh.FieldRunsCompleted));
					}
					Next(EHazardPayStep::Start, Now);
				}
				break;

			case EHazardPayStep::Start:
				if (In > 1.0)
				{
					OpeningRuns = Record.RunsCompleted;
					OpeningFieldRuns = Record.FieldRunsCompleted;
					MaidenAtStart = Tap.MaidenLines;
					FieldCallsAtStart = Tap.FieldCallLines;
					WokeIn = PassedIn = -1.0;
					bLossSent = false;
					PostPhaseSerial = PayoutSerial = -1;
					bLimitSet = false;
					const int32 DueAtStart = Tap.BlowoutDueLines;
					Exec(W, bRuns ? TEXT("MissionStart Cargo") : TEXT("MissionStart Passenger"));
					const EAsteroidFieldKind Want = bRuns ? Run.Kind : EAsteroidFieldKind::Full;
					const bool bMaidenWant = bRuns && RunIndex == 0;
					Check(Field->GetFieldKind() == Want && Field->IsMaidenRunClearSkies() == bMaidenWant,
						FString::Printf(TEXT("%s run %d, record %d/%d: %s field (want %s), maiden %s (want %s)"), *Case, RunIndex + 1, OpeningRuns, OpeningFieldRuns,
							HazardPayKindName(Field->GetFieldKind()), HazardPayKindName(Want), Field->IsMaidenRunClearSkies() ? TEXT("yes") : TEXT("no"),
							bMaidenWant ? TEXT("yes") : TEXT("no")));
					DueLinesAtStart = DueAtStart;
					// Loaded and checked as a crew would (the hold door latched: no pre-flight door pop in Cruise)
					Exec(W, bRuns ? TEXT("CargoToHold all") : TEXT("PaxAboard all"));
					Exec(W, TEXT("PreflightAllDone"));
					Next(EHazardPayStep::Ready, Now);
				}
				break;

			case EHazardPayStep::Ready:
				if (In > 1.5)
				{
					if (!bRuns)
					{
						// (the log reaches the tap a moment after the command)
						Check(Tap.BlowoutDueLines > DueLinesAtStart, TEXT("limit: MissionStart Passenger has a blowout due (EventBlowoutRoll on)"));
					}
					Exec(W, TEXT("ReadyToLaunch"));
					Next(EHazardPayStep::Launch, Now);
				}
				break;

			case EHazardPayStep::Launch:
				if (In > 1.0)
				{
					Exec(W, TEXT("LaunchNow"));
					Next(EHazardPayStep::Leg, Now);
				}
				break;

			case EHazardPayStep::Leg:
				if (Leg.bLegActive && Phase == EMissionPhase::Cruise)
				{
					CruiseStart = Director->GetPhaseState().PhaseStartServerTime;
					const float WantLeg = bRuns ? (Run.Kind == EAsteroidFieldKind::None ? 45.0f : 90.0f) : 120.0f;
					Check(FMath::IsNearlyEqual(Leg.LegSeconds, WantLeg, 1.0f),
						FString::Printf(TEXT("%s run %d: the Cruise leg is %.0f s on AUTO (want %.0f), field %s"), *Case, RunIndex + 1, Leg.LegSeconds, WantLeg,
							AsteroidField::StateName(Field->GetFieldState())));
					Next(EHazardPayStep::InCruise, Now);
				}
				else if (In > 150.0)
				{
					Check(false, FString::Printf(TEXT("%s run %d: no Cruise leg 150 s after LaunchNow (phase %d)"), *Case, RunIndex + 1, static_cast<int32>(Phase)));
					Finish(TEXT("no leg"));
				}
				break;

			case EHazardPayStep::InCruise:
			{
				const double InCruise = ServerNow(W) - CruiseStart;
				const EAsteroidFieldState FieldState = Field->GetFieldState();
				if (WokeIn < 0.0 && FieldState == EAsteroidFieldState::Active)
				{
					WokeIn = InCruise;
					// The plan: Gibby's field call about 10-30 s into Cruise on AUTO (the call is the wake)
					Check(WokeIn >= 10.0 && WokeIn <= 30.0, FString::Printf(TEXT("%s run %d: the %s field woke %.1f s into Cruise (want 10-30 s)"), *Case,
						RunIndex + 1, HazardPayKindName(Field->GetFieldKind()), WokeIn));
				}
				if (WokeIn >= 0.0 && PassedIn < 0.0 && FieldState == EAsteroidFieldState::Passed)
				{
					PassedIn = InCruise;
					UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST %s run %d: the field was passed %.1f s into Cruise"), *Case, RunIndex + 1, PassedIn);
				}
				if (!bRuns)
				{
					// limit: once the field is passed the time limit fires (a crew that crawled), with the blowout still due
					if (!bLimitSet && (PassedIn >= 0.0 ? InCruise >= PassedIn + 1.0 : InCruise >= 70.0))
					{
						bLimitSet = true;
						const double Elapsed = ServerNow(W) - Leg.LegStartServerTime;
						if (IConsoleVariable* Limit = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Nav.CruiseLimitSeconds")))
						{
							Limit->Set(static_cast<float>(Elapsed + 0.5), ECVF_SetByCode);
						}
						UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST limit: the Cruise time limit set to %.1f s"), Elapsed + 0.5);
					}
					if (Tap.LimitLines > 0)
					{
						Check(Tap.BlowoutLimitSkips == 1 && Tap.BlowoutWarnings == 0,
							FString::Printf(TEXT("limit: at the time limit the due blowout is skipped (%d skip line(s), %d warning(s))"), Tap.BlowoutLimitSkips, Tap.BlowoutWarnings));
						Next(EHazardPayStep::LimitAfter, Now);
					}
					else if (InCruise > 90.0)
					{
						Check(false, TEXT("limit: the time limit never fired"));
						Finish(TEXT("no limit"));
					}
					break;
				}
				// runs 5: the TOTAL LOSS once the field is awake
				if (Run.bTotalLoss && WokeIn >= 0.0 && !bLossSent && InCruise > WokeIn + 1.0)
				{
					bLossSent = true;
					UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(W);
					Check(Loss && Loss->ServerBeginCrewLost(TEXT("ttm.HazardPayTest")),
						FString::Printf(TEXT("runs run %d: TOTAL LOSS %.1f s into Cruise, the field awake"), RunIndex + 1, InCruise));
					Next(EHazardPayStep::Post, Now);
					break;
				}
				const bool bLegDone = Run.Kind == EAsteroidFieldKind::None ? InCruise >= 20.0 : (PassedIn >= 0.0 && InCruise > PassedIn + 1.0);
				if (bLegDone && !Run.bTotalLoss)
				{
					Exec(W, TEXT("MissionNext"));
					Next(EHazardPayStep::Post, Now);
				}
				else if (InCruise > 85.0 || Phase != EMissionPhase::Cruise)
				{
					Check(false, FString::Printf(TEXT("runs run %d: the field never passed in Cruise (woke %.1f s, phase %d)"), RunIndex + 1, WokeIn, static_cast<int32>(Phase)));
					Exec(W, TEXT("MissionNext"));
					Next(EHazardPayStep::Post, Now);
				}
				break;
			}

			case EHazardPayStep::Post:
				if (StepPostPhases(W, *Director, Now))
				{
					PayoutSerial = Director->GetPhaseState().PhaseSerial;
					Next(EHazardPayStep::PayoutWait, Now);
				}
				else if (In > 180.0)
				{
					Check(false, FString::Printf(TEXT("runs run %d: no Payout 180 s after Cruise (phase %d)"), RunIndex + 1, static_cast<int32>(Phase)));
					Finish(TEXT("no payout"));
				}
				break;

			case EHazardPayStep::PayoutWait:
				if (In > 2.0)
				{
					const FRunSummary& Summary = Payout->GetRunSummary();
					const int32 Maiden = Tap.MaidenLines - MaidenAtStart;
					const int32 Calls = Tap.FieldCallLines - FieldCallsAtStart;
					const bool bField = Run.Kind != EAsteroidFieldKind::None;
					const int32 WantFieldRuns = OpeningFieldRuns + (Run.HazardPay > 0 ? 1 : 0);
					Check(Summary.bBuilt && Summary.HazardPay == Run.HazardPay && Summary.bCrewLost == Run.bTotalLoss,
						FString::Printf(TEXT("runs run %d (%s field): the statement's hazard pay %d (want %d), gross %d, net %d, TOTAL LOSS %s"), RunIndex + 1,
							HazardPayKindName(Run.Kind), Summary.HazardPay, Run.HazardPay, Summary.GrossPay, Summary.NetProfit, Summary.bCrewLost ? TEXT("yes") : TEXT("no")));
					Check(Record.FieldRunsCompleted == WantFieldRuns && Record.RunsCompleted == OpeningRuns + 1,
						FString::Printf(TEXT("runs run %d: the company record %d/%d -> %d/%d (want field runs %d)"), RunIndex + 1, OpeningRuns, OpeningFieldRuns,
							Record.RunsCompleted, Record.FieldRunsCompleted, WantFieldRuns));
					// Pillbox P3: the third hazard-pay run (run 4) unlocks the Rock-Buster on the ledger, once; the TOTAL LOSS after it doesn't
					{
						const bool bWantNew = WantFieldRuns == 3 && OpeningFieldRuns < 3 && !Company->GetNetState().Company.OwnedIds.Contains(TTMUpgrades::Pillbox());
						const bool bNew = Company->GetNetState().Ledger.NewInCatalogue.Contains(TTMUpgrades::Pillbox());
						Check(bNew == bWantNew, FString::Printf(TEXT("runs run %d: the ledger's NEW IN THE CATALOGUE for UPG_Pillbox %s (want %s)"), RunIndex + 1,
							bNew ? TEXT("yes") : TEXT("no"), bWantNew ? TEXT("yes") : TEXT("no")));
					}
					Check(Maiden == (RunIndex == 0 ? 1 : 0) && Calls == (bField ? 1 : 0) && !(Maiden > 0 && Calls > 0),
						FString::Printf(TEXT("runs run %d: PA maiden-run line x%d (want %d), field call x%d (want %d); woke %.1f s, passed %.1f s into Cruise"),
							RunIndex + 1, Maiden, RunIndex == 0 ? 1 : 0, Calls, bField ? 1 : 0, WokeIn, PassedIn));
					if (RunIndex == 0 && Maiden > 0)
					{
						UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST runs run 1: the maiden line came %.1f s into Cruise"), Tap.LastMaidenTime - CruiseStart);
					}
					if (bField && Calls > 0)
					{
						UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST runs run %d: the field call came %.1f s into Cruise"), RunIndex + 1, Tap.LastFieldCallTime - CruiseStart);
					}
					++RunIndex;
					Next(RunIndex >= UE_ARRAY_COUNT(HazardPayRuns) ? EHazardPayStep::Done : EHazardPayStep::Start, Now);
				}
				break;

			case EHazardPayStep::LimitAfter:
			{
				const FBlowoutNetState& Blowout = UInFlightEventComponent::Get(W) ? UInFlightEventComponent::Get(W)->GetBlowoutState() : FBlowoutNetState();
				if (In > 15.0)
				{
					const bool bQuiet = Tap.BlowoutWarnings == 0 && Tap.BlowoutLimitSkips == 1 && Blowout.Phase == EBlowoutPhase::Skipped;
					Check(bQuiet && Phase != EMissionPhase::Cruise,
						FString::Printf(TEXT("limit: 15 s on (phase %d): blowout %d (Skipped %d), warnings %d, skip lines %d; the field woke %.1f s and passed %.1f s into Cruise, call x%d"),
							static_cast<int32>(Phase), static_cast<int32>(Blowout.Phase), static_cast<int32>(EBlowoutPhase::Skipped), Tap.BlowoutWarnings,
							Tap.BlowoutLimitSkips, WokeIn, PassedIn, Tap.FieldCallLines - FieldCallsAtStart));
					Next(EHazardPayStep::Done, Now);
				}
				break;
			}

			case EHazardPayStep::Done:
				Finish(TEXT("done"));
				return false;

			default:
				break;
			}
			return !bFinished;
		}
	};

	void HazardPayTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		const FString Case = Args.Num() > 0 ? Args[0].ToLower() : FString();
		bool bQuit = false;
		for (int32 Index = 1; Index < Args.Num(); ++Index)
		{
			bQuit |= Args[Index].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		}
		if (Case != TEXT("runs") && Case != TEXT("limit"))
		{
			UE_LOG(LogPayout, Display, TEXT("usage: ttm.HazardPayTest <runs|limit> [quit]"));
			return;
		}
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogPayout, Display, TEXT("HAZARDPAYTEST needs the host's world"));
			return;
		}
		FHazardPayTestRun::Active() = MakeUnique<FHazardPayTestRun>(World, Case, bQuit);
	}

	static FAutoConsoleCommandWithWorldAndArgs GHazardPayTestCommand(
		TEXT("ttm.HazardPayTest"),
		TEXT("Switch-on S1 hazard pay through real statements: ttm.HazardPayTest <runs|limit> [quit] (runs: Lvl_CargoRun; limit: Lvl_PassengerRun). Logs HAZARDPAYTEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HazardPayTestCommand));
}

#endif // !UE_BUILD_SHIPPING
