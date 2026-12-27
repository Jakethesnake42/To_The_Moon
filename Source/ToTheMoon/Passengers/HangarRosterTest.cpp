// Copyright Epic Games, Inc. All Rights Reserved.

// Headless check (not in Shipping): ttm.HangarRosterTest [quit] on the listen host (R2 review). Tools/Tests/passengers/
// hangar_roster_headless.sh. Logs HANGARROSTERTEST lines. -unattended skips the Hangar on the auto-start, so this starts
// each run by hand:
//  - Passenger and Mixed runs into the Hangar: no roster, no stowaway roll and no stowaway until the gate opens; then
//    the roster once and the roll once (the template's stowaway count decides whether there is a roll at all);
//  - Passenger and Mixed runs without the Hangar: the roster and the roll once each, at the start, as before R2;
//  - a second later nothing has spawned or rolled twice;
//  - the departure board's pale front (R2 recheck 2): every line sits inside its flip-card row (no line crosses a gap
//    or overhangs the cards), the Hangar shows GATE 3 CLOSED / BOARDING SOON, and 4 passengers page two at a time.
// ttm.Stowaway.ForceRoll 1 for the run (put back at the end), so a rolled stowaway is always aboard.

#include "Passengers/CabinSigns.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerTypes.h"
#include "Passengers/TicketCheckComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "ToTheMoonGameMode.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

#if !UE_BUILD_SHIPPING

namespace TTMHangarRosterTestLocal
{
	struct FHangarRosterCase
	{
		EMissionRunType RunType;
		bool bHangar;
	};

	const FHangarRosterCase HangarRosterCases[] = {
		{ EMissionRunType::Passenger, true }, { EMissionRunType::Mixed, true },
		{ EMissionRunType::Passenger, false }, { EMissionRunType::Mixed, false } };

	/** Seconds between the steps (the roll runs the tick after the roster). */
	constexpr float HangarRosterStepSeconds = 1.0f;

	struct FHangarRosterTestRun
	{
		TWeakObjectPtr<UWorld> World;
		FTSTicker::FDelegateHandle Handle;
		bool bQuit = false;
		int32 Failures = 0;
		int32 Checks = 0;
		int32 CaseIndex = 0;
		int32 Sub = 0;
		double WaitUntil = 0.0;
		int32 SavedForceRoll = -2;
		int32 StowawaysAfterRoll = 0;

		static TUniquePtr<FHangarRosterTestRun>& Active()
		{
			static TUniquePtr<FHangarRosterTestRun> Run;
			return Run;
		}

		FHangarRosterTestRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FHangarRosterTestRun::Tick));
		}

		~FHangarRosterTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Failures += bOk ? 0 : 1;
			UE_LOG(LogPassengers, Display, TEXT("HANGARROSTERTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *What);
		}

		void Note(const FString& What)
		{
			UE_LOG(LogPassengers, Display, TEXT("HANGARROSTERTEST note %s"), *What);
		}

		static IConsoleVariable* ForceRollCVar()
		{
			return IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Stowaway.ForceRoll"));
		}

		bool Finish()
		{
			if (IConsoleVariable* CVar = ForceRollCVar(); CVar && SavedForceRoll != -2)
			{
				CVar->Set(SavedForceRoll, ECVF_SetByCode);
			}
			const bool bPass = Failures == 0 && Checks > 0;
			UE_LOG(LogPassengers, Display, TEXT("HANGARROSTERTEST %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), Checks, Failures);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		bool Tick(float DeltaSeconds)
		{
			UWorld* W = World.Get();
			if (!W)
			{
				return false;
			}
			AToTheMoonGameMode* GameMode = W->GetAuthGameMode<AToTheMoonGameMode>();
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(W);
			const UTicketCheckComponent* Tickets = Manifest && Manifest->GetOwner() ? Manifest->GetOwner()->FindComponentByClass<UTicketCheckComponent>() : nullptr;
			if (W->GetTimeSeconds() < 5.0 || !GameMode || !Director || !Manifest || !Tickets)
			{
				if (W->GetTimeSeconds() > 60.0)
				{
					Check(false, TEXT("a game mode, the mission director, the passenger manifest and the ticket check after 60 s"));
					return Finish();
				}
				return true;
			}
			if (W->GetTimeSeconds() < WaitUntil)
			{
				return true;
			}
			if (SavedForceRoll == -2)
			{
				IConsoleVariable* CVar = ForceRollCVar();
				if (!CVar)
				{
					Check(false, TEXT("ttm.Stowaway.ForceRoll exists"));
					return Finish();
				}
				SavedForceRoll = CVar->GetInt();
				CVar->Set(1, ECVF_SetByCode);
			}
			if (CaseIndex >= UE_ARRAY_COUNT(HangarRosterCases))
			{
				return Finish();
			}
			RunStep(GameMode, Director, Manifest, Tickets);
			WaitUntil = W->GetTimeSeconds() + HangarRosterStepSeconds;
			return true;
		}

		/** The board's front lines against its card rows (every board in the level). */
		void CheckBoards(UWorld* W, const FString& When, bool bHangar)
		{
			int32 Boards = 0;
			for (TActorIterator<ADepartureBoard> It(W); It; ++It)
			{
				++Boards;
				TArray<FString> Lines;
				const bool bIn = It->DescribeFrontLayout(Lines);
				for (const FString& Line : Lines)
				{
					Note(FString::Printf(TEXT("%s board %s: %s"), *When, *It->GetName(), *Line));
				}
				Check(bIn, FString::Printf(TEXT("%s: every line of %s's front sits on its own flip-card row"), *When, *It->GetName()));
				if (bHangar)
				{
					// Switch-on S3: the contract's name sits between them
					Check(It->GetFrontLineText(0) == TEXT("GATE 3  CLOSED") && !It->GetFrontLineText(1).IsEmpty() && It->GetFrontLineText(2) == TEXT("BOARDING SOON"),
						FString::Printf(TEXT("%s: the front reads GATE 3 CLOSED / <contract> / BOARDING SOON (\"%s\" / \"%s\" / \"%s\")"), *When,
							*It->GetFrontLineText(0), *It->GetFrontLineText(1), *It->GetFrontLineText(2)));
				}
				else
				{
					const bool bPaged = It->GetFrontLineText(0).EndsWith(TEXT("/2"));
					Check(bPaged && !It->GetFrontLineText(1).IsEmpty() && !It->GetFrontLineText(2).IsEmpty(),
						FString::Printf(TEXT("%s: 4 passengers page two to a row pair (header \"%s\")"), *When, *It->GetFrontLineText(0)));
				}
			}
			if (Boards == 0)
			{
				Note(FString::Printf(TEXT("%s: no departure board in this level"), *When));
			}
		}

		/** Rolls the run should have: 1 when the template (or, without one, a Passenger run) carries a stowaway. */
		static int32 ExpectedRolls(const UPassengerManifestComponent* Manifest, EMissionRunType RunType)
		{
			const UMissionTemplate* Template = Manifest->GetRunTemplate();
			const int32 Count = Template ? FMath::Clamp(Template->StowawayCount, 0, 1) : (RunType == EMissionRunType::Passenger ? 1 : 0);
			return Count > 0 ? 1 : 0;
		}

		void RunStep(AToTheMoonGameMode* GameMode, UMissionDirectorComponent* Director, UPassengerManifestComponent* Manifest, const UTicketCheckComponent* Tickets)
		{
			const FHangarRosterCase& Case = HangarRosterCases[CaseIndex];
			const FString Name = FString::Printf(TEXT("%s%s"), *UMissionDirectorComponent::GetRunTypeDisplayName(Case.RunType).ToString(),
				Case.bHangar ? TEXT(" into the Hangar") : TEXT(" without the Hangar"));
			const int32 Starts = Manifest->GetRosterStartsThisMission();
			const int32 Entries = Manifest->GetManifest().Entries.Num();
			const int32 Rolls = Tickets->GetRunRollsThisMission();
			const int32 Stowaways = Manifest->GetManifest().Stowaways.Num();
			const int32 Expected = ExpectedRolls(Manifest, Case.RunType);
			// The steps: 0 start; Hangar: 1 before the gate (then open it), 2 after it, 3 a second later; without: 1, 2
			const int32 AfterStep = Case.bHangar ? 2 : 1;
			if (Sub == 0)
			{
				Check(GameMode->StartMission(Case.RunType, Case.bHangar), FString::Printf(TEXT("%s: StartMission"), *Name));
				++Sub;
				return;
			}
			if (Case.bHangar && Sub == 1)
			{
				CheckBoards(Director->GetWorld(), Name + TEXT(", the gate shut"), true);
				Check(Director->IsInHangar() && Starts == 0 && Entries == 0 && Rolls == 0 && Stowaways == 0,
					FString::Printf(TEXT("%s, the gate shut: no roster yet (starts %d, %d passenger(s)), no roll (%d), no stowaway (%d)"),
					*Name, Starts, Entries, Rolls, Stowaways));
				Check(Director->ServerOpenGate(TEXT("HangarRosterTest")) && !Director->IsInHangar(), FString::Printf(TEXT("%s: the gate opens"), *Name));
				++Sub;
				return;
			}
			if (Sub == AfterStep)
			{
				Check(Starts == 1 && Entries > 0, FString::Printf(TEXT("%s: the roster spawned once (starts %d, %d passenger(s))"), *Name, Starts, Entries));
				Check(Rolls == Expected, FString::Printf(TEXT("%s: the stowaway roll ran %d time(s), expected %d (template %s)"), *Name, Rolls, Expected,
					*GetNameSafe(Manifest->GetRunTemplate())));
				if (Expected == 1 && Stowaways == 0)
				{
					Note(FString::Printf(TEXT("%s: rolled aboard but no stowaway spawned (no toilet cubicle or rack spot in this level?)"), *Name));
				}
				Check(Stowaways <= Expected, FString::Printf(TEXT("%s: %d stowaway(s), at most %d"), *Name, Stowaways, Expected));
				StowawaysAfterRoll = Stowaways;
				if (Entries == 4)
				{
					CheckBoards(Director->GetWorld(), Name + TEXT(", boarding"), false);
				}
				else
				{
					Note(FString::Printf(TEXT("%s: %d passenger(s), not 4: the board's paging is not checked"), *Name, Entries));
				}
				++Sub;
				return;
			}
			Check(Starts == 1 && Rolls == Expected && Stowaways == StowawaysAfterRoll,
				FString::Printf(TEXT("%s, a second later: still once (starts %d, rolls %d, stowaways %d)"), *Name, Starts, Rolls, Stowaways));
			++CaseIndex;
			Sub = 0;
		}
	};

	FAutoConsoleCommandWithWorldAndArgs HangarRosterTestCommand(
		TEXT("ttm.HangarRosterTest"),
		TEXT("R2 review headless check on the listen host: a run into the Hangar spawns the roster and rolls the stowaway once, when the gate "
			"opens; a run without the Hangar does both once at the start. \"quit\" exits with 0 on PASS."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bQuit = Args.ContainsByPredicate([](const FString& Arg) { return Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase); });
			FHangarRosterTestRun::Active() = MakeUnique<FHangarRosterTestRun>(World, bQuit);
		}));
}

#endif
