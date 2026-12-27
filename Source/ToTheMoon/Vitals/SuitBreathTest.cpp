// Copyright Epic Games, Inc. All Rights Reserved.

// Headless suit-breath check (not in Shipping), gameplay-coder: ttm.SuitBreathTest [quit] on the listen host
// (Tools/Tests/vitals/suit_breath_headless.sh). Switch-on S2: a healthy suit outside gives the calm SFX_SuitBreath; the
// strained SFX_BreathLoop only when the suit's tank runs low or the wearer is short of air; never both.
//   1. UVitalsFxSubsystem::PickBreathLoops on made-up views: calm outside, low tank outside, an empty tank outside (rate
//      0) with Air still 100, short of air outside, inside on the tank in bad air (V5), inside in good air, out cold;
//   2. live, on the host's own pawn with the drains forced on: EvaOut (suit, clip, outside) with a full tank, then the
//      tank at 15 %, then an empty tank with Air at 100, then an empty tank with Air at 20, then EvaIn; each time the loop
//      this machine wants (IsBreathLoopWanted and IsSuitBreathWanted, kept with -nosound too).
// The forced drains go back off at the end, on a timeout, if the world goes away mid-run, and when the run is destroyed.
// One "SUITBREATHTEST PASS|FAIL" line at the end; SUITBREATHTEST ok/BAD lines for each check.

#if !UE_BUILD_SHIPPING

#include "Vitals/VitalsFx.h"
#include "Vitals/CrewVitalsComponent.h"
#include "EVA/OutsideStateComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreMisc.h"

namespace TTMSuitBreathTestLocal
{
	constexpr double SuitBreathTestStepSeconds = 2.0;
	constexpr double SuitBreathTestTimeoutSeconds = 90.0;

	struct FSuitBreathRun
	{
		TWeakObjectPtr<UWorld> World;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		int32 Step = 0;
		double WaitUntil = 0.0;
		double StartReal = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;

		static TUniquePtr<FSuitBreathRun>& Active() { static TUniquePtr<FSuitBreathRun> Run; return Run; }

		FSuitBreathRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			StartReal = FPlatformTime::Seconds();
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FSuitBreathRun::Tick));
		}
		~FSuitBreathRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
			UCrewVitalsComponent::TestForceDrains() = false;
		}

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogTemp, Display, TEXT("SUITBREATHTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *What);
		}

		bool Finish()
		{
			UCrewVitalsComponent::TestForceDrains() = false;
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogTemp, Display, TEXT("SUITBREATHTEST %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), Checks, Bad);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		void Pure()
		{
			FCrewVitalsView Base;
			Base.Air = 100.0f;
			Base.SuitTank = 100.0f;
			Base.bSuited = true;
			Base.TankRate = -0.5f;
			Base.Reading.Condition = ETTMAirCondition::Space;	// vacuum: a bad reading
			struct FCase { const TCHAR* Name; float Tank; float Air; bool bOutside; bool bGoodAir; bool bAwake; bool bWantBreath; bool bWantSuit; };
			const FCase Cases[] = {
				{ TEXT("calm outside (tank 100)"), 100.0f, 100.0f, true, false, true, false, true },
				{ TEXT("outside, tank 30 (not low yet)"), 30.0f, 100.0f, true, false, true, false, true },
				{ TEXT("low tank outside (15)"), 15.0f, 100.0f, true, false, true, true, false },
				{ TEXT("empty tank outside (rate 0), Air 100"), 0.0f, 100.0f, true, false, true, true, false },
				{ TEXT("short of air outside (Air 20)"), 100.0f, 20.0f, true, false, true, true, false },
				{ TEXT("inside on the tank in bad air (V5)"), 100.0f, 100.0f, false, false, true, true, false },
				{ TEXT("inside in good air"), 100.0f, 100.0f, false, true, true, false, false },
				{ TEXT("blacked out outside"), 100.0f, 100.0f, true, false, false, false, false },
			};
			for (const FCase& C : Cases)
			{
				FCrewVitalsView V = Base;
				V.SuitTank = C.Tank;
				V.Air = C.Air;
				if (C.Tank <= 0.0f)
				{
					V.TankRate = 0.0f;	// an empty tank no longer drains (the live view reads 0)
				}
				if (C.bGoodAir)
				{
					V.Reading = FTTMAirReading();
					V.TankRate = 0.0f;
				}
				bool bBreath = false;
				bool bSuit = false;
				UVitalsFxSubsystem::PickBreathLoops(V, C.bAwake, C.bOutside, 25.0f, bBreath, bSuit);
				Check(bBreath == C.bWantBreath && bSuit == C.bWantSuit && !(bBreath && bSuit),
					FString::Printf(TEXT("pick, %s: breath %s, suit breath %s (want %s / %s; bad reading %s)"), C.Name, bBreath ? TEXT("on") : TEXT("off"),
						bSuit ? TEXT("on") : TEXT("off"), C.bWantBreath ? TEXT("on") : TEXT("off"), C.bWantSuit ? TEXT("on") : TEXT("off"),
						V.Reading.IsBad() ? TEXT("yes") : TEXT("no")));
			}
		}

		void Exec(UWorld& W, const TCHAR* Command)
		{
			if (APlayerController* PC = W.GetFirstPlayerController())
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		FString Describe(const UCrewVitalsComponent& Vitals, const UOutsideStateComponent* Outside, const UVitalsFxSubsystem& Fx) const
		{
			FCrewVitalsView V;
			Vitals.GetView(V);
			return FString::Printf(TEXT("outside %s, suited %s, bad air %s, tank %.0f (rate %.2f), Air %.0f: breath %s, suit breath %s"),
				Outside && Outside->IsOutside() ? TEXT("yes") : TEXT("no"), V.bSuited ? TEXT("yes") : TEXT("no"), V.Reading.IsBad() ? TEXT("yes") : TEXT("no"),
				V.SuitTank, V.TankRate, V.Air, Fx.IsBreathLoopWanted() ? TEXT("on") : TEXT("off"), Fx.IsSuitBreathWanted() ? TEXT("on") : TEXT("off"));
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			if (!W)
			{
				// The world went away mid-run (map change, PIE ended): no forced drains left behind
				Check(false, TEXT("the world went away mid-run"));
				return Finish();
			}
			const double Now = FPlatformTime::Seconds();
			if (Now - StartReal > SuitBreathTestTimeoutSeconds)
			{
				Check(false, TEXT("timed out"));
				return Finish();
			}
			APlayerController* PC = W->GetFirstPlayerController();
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me);
			UVitalsFxSubsystem* Fx = UVitalsFxSubsystem::Get(W);
			if (W->GetTimeSeconds() < 4.0 || !Me || !Vitals || !Fx || Now < WaitUntil)
			{
				return true;
			}
			const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Me);
			WaitUntil = Now + SuitBreathTestStepSeconds;
			switch (Step++)
			{
			case 0:
				Pure();
				UCrewVitalsComponent::TestForceDrains() = true;
				Exec(*W, TEXT("EvaOut"));
				return true;
			case 1:
				Vitals->ServerSetVital(TEXT("Tank"), 100.0f);
				Vitals->ServerSetVital(TEXT("Air"), 100.0f);
				return true;
			case 2:
				Check(Outside && Outside->IsOutside() && Fx->IsSuitBreathWanted() && !Fx->IsBreathLoopWanted(),
					FString::Printf(TEXT("live, calm outside: %s (want suit breath only)"), *Describe(*Vitals, Outside, *Fx)));
				Vitals->ServerSetVital(TEXT("Tank"), 15.0f);
				// Read soon: under -UseFixedTimeStep the game clock outruns real time, and 15 % runs dry in seconds
				WaitUntil = Now + 0.2;
				return true;
			case 3:
				Check(Fx->IsBreathLoopWanted() && !Fx->IsSuitBreathWanted(),
					FString::Printf(TEXT("live, low tank outside: %s (want the strained breath only)"), *Describe(*Vitals, Outside, *Fx)));
				// An empty tank with Air still full: the rate reads 0, the strained breath all the same
				Vitals->ServerSetVital(TEXT("Tank"), 0.0f);
				Vitals->ServerSetVital(TEXT("Air"), 100.0f);
				WaitUntil = Now + 0.2;
				return true;
			case 4:
				Check(Fx->IsBreathLoopWanted() && !Fx->IsSuitBreathWanted(),
					FString::Printf(TEXT("live, empty tank outside, Air full: %s (want the strained breath only)"), *Describe(*Vitals, Outside, *Fx)));
				// Short of air: the tank empty (a fed suit refills Air at once) and Air at 20
				Vitals->ServerSetVital(TEXT("Tank"), 0.0f);
				Vitals->ServerSetVital(TEXT("Air"), 20.0f);
				WaitUntil = Now + 0.2;
				return true;
			case 5:
				Check(Fx->IsBreathLoopWanted() && !Fx->IsSuitBreathWanted(),
					FString::Printf(TEXT("live, short of air outside: %s (want the strained breath only)"), *Describe(*Vitals, Outside, *Fx)));
				Vitals->ServerSetVital(TEXT("Tank"), 100.0f);
				Vitals->ServerSetVital(TEXT("Air"), 100.0f);
				Exec(*W, TEXT("EvaIn"));
				WaitUntil = Now + 3.0;
				return true;
			case 6:
				Check(Outside && !Outside->IsOutside() && !Fx->IsSuitBreathWanted(),
					FString::Printf(TEXT("live, back inside: %s (want no suit breath)"), *Describe(*Vitals, Outside, *Fx)));
				return true;
			default:
				return Finish();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs SuitBreathTestCommand(
		TEXT("ttm.SuitBreathTest"),
		TEXT("Headless check of the owner's breath loops: calm suit breath outside, the strained breath on a low tank or low Air, none inside. \"quit\" exits."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FSuitBreathRun::Active() = MakeUnique<FSuitBreathRun>(World, Args.Contains(TEXT("quit")));
		}));
}

#endif // !UE_BUILD_SHIPPING
