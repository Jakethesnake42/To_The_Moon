// Copyright Epic Games, Inc. All Rights Reserved.

// Headless check (not in Shipping): ttm.VitalsTest [quit] on the listen host's pawn (stage 17 V1, Docs/Vitals_Plan.md).
// Waits for world time 5 s (after MissionStart), turns the pawn's UCrewVitalsComponent tick off and steps it by hand
// with a forced air reading, 1 s at a time:
//  - the gate: no drain with the mission not flying (unless forced), refills still run;
//  - every unsuited air space's Air and Warmth rates (worst wins, holes add);
//  - the suit tank: full on suit-up, 4 min in bad air with Air held full, then -10/s once empty, dropped on suit-off;
//  - Low under 30, the vitals row text, the pilot line's 10 s tank steps;
//  - the locker: the prompt ("Refill your Gibby Jets (72%)" for jets only, "Refill your suit (air 40%, jets ...)") and one
//    completed hold filling both tanks;
//  - the resets: bound to OnMissionStarted, and ServerResetToFull puts everything back.
// Logs VITALSTEST lines. Tools/Tests/vitals/vitals_headless.sh.

#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "Containers/Ticker.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaSuitLocker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "EVA/OutsideStateComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Passengers/InFlightEventComponent.h"

#if !UE_BUILD_SHIPPING

namespace TTMVitalsTestLocal
{
	/** A measured rate must be within this of the expected one (per second). */
	constexpr float VitalsTestRateTolerance = 0.05f;

	struct FVitalsTestRun
	{
		TWeakObjectPtr<UWorld> World;
		FTSTicker::FDelegateHandle Handle;
		bool bQuit = false;
		int32 Failures = 0;
		int32 Checks = 0;

		static TUniquePtr<FVitalsTestRun>& Active()
		{
			static TUniquePtr<FVitalsTestRun> Run;
			return Run;
		}

		FVitalsTestRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FVitalsTestRun::Tick));
		}

		~FVitalsTestRun()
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
			UE_LOG(LogVitals, Display, TEXT("VITALSTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *What);
		}

		static FTTMAirReading MakeReading(ETTMAirSpace Space, ETTMAirCondition Condition, int32 Holes = 0, bool bRing = false)
		{
			FTTMAirReading Out;
			Out.Space = Space;
			Out.Condition = Condition;
			Out.Holes = Holes;
			Out.bFloatRing = bRing;
			return Out;
		}

		static void StepSeconds(UCrewVitalsComponent* Vitals, float Seconds)
		{
			const int32 Steps = FMath::RoundToInt(Seconds / 0.1f);
			for (int32 Index = 0; Index < Steps; ++Index)
			{
				Vitals->TestStep(0.1f);
			}
		}

		static FCrewVitalsView ViewOf(const UCrewVitalsComponent* Vitals)
		{
			FCrewVitalsView View;
			Vitals->GetView(View);
			return View;
		}

		/** Air at Start, Warmth at Start, one step to settle, then 1 s: the measured rates. */
		void CheckRates(UCrewVitalsComponent* Vitals, const TCHAR* Name, const FTTMAirReading& Reading, float WantAir, float WantWarmth,
			const TCHAR* WantCause)
		{
			CheckRatesWith(Vitals, Name, &Reading, WantAir, WantWarmth, WantCause);
		}

		/** Reading null: the world's own air (TTMShipAir::Read). */
		void CheckRatesWith(UCrewVitalsComponent* Vitals, const TCHAR* Name, const FTTMAirReading* Reading, float WantAir, float WantWarmth,
			const TCHAR* WantCause)
		{
			Vitals->TestSetAirOverride(Reading);
			Vitals->ServerSetVital(TEXT("Air"), 50.0f);
			Vitals->ServerSetVital(TEXT("Warmth"), 50.0f);
			Vitals->TestStep(0.1f);
			const FCrewVitalsView Before = ViewOf(Vitals);
			StepSeconds(Vitals, 1.0f);
			const FCrewVitalsView After = ViewOf(Vitals);
			const float AirRate = After.Air - Before.Air;
			const float WarmthRate = After.Warmth - Before.Warmth;
			const FString Cause = TTMShipAir::CauseText(After.Reading, After.bSuited);
			Check(FMath::Abs(AirRate - WantAir) <= VitalsTestRateTolerance && FMath::Abs(WarmthRate - WantWarmth) <= VitalsTestRateTolerance
				&& Cause == WantCause,
				FString::Printf(TEXT("%s: Air %+.3f/s (want %+.3f), Warmth %+.3f/s (want %+.3f), cause \"%s\" (want \"%s\")"), Name,
					AirRate, WantAir, WarmthRate, WantWarmth, *Cause, WantCause));
		}

		bool Finish()
		{
			const bool bPass = Failures == 0 && Checks > 0;
			UE_LOG(LogVitals, Display, TEXT("VITALSTEST %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), Checks, Failures);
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
			APlayerController* PC = W->GetFirstPlayerController();
			ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			if (W->GetTimeSeconds() < 5.0 || !Character)
			{
				if (W->GetTimeSeconds() > 60.0)
				{
					Check(false, TEXT("no pawn after 60 s"));
					return Finish();
				}
				return true;
			}
			Run(W, PC, Character);
			return Finish();
		}

		void Run(UWorld* W, APlayerController* PC, ACharacter* Character)
		{
			UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Character);
			UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
			Check(Vitals != nullptr && Suit != nullptr, TEXT("the pawn has UCrewVitalsComponent and UEvaSuitComponent"));
			if (!Vitals || !Suit)
			{
				return;
			}
			Vitals->SetComponentTickEnabled(false);
			const FCrewVitalsTuning& T = Vitals->Tuning;
			if (Suit->IsSuited())
			{
				Suit->ServerSetSuited(false, nullptr, TEXT("ttm.VitalsTest"));
			}
			Vitals->TestStep(0.1f);

			// Information: where the pawn really is, and the ship's two air spaces
			UE_LOG(LogVitals, Display, TEXT("VITALSTEST info: pawn air %s | hold %s | fore %s | drains %s"),
				*TTMShipAir::Describe(TTMShipAir::Read(Character)), *TTMShipAir::Describe(TTMShipAir::ReadSpace(W, ETTMAirSpace::Hold)),
				*TTMShipAir::Describe(TTMShipAir::ReadSpace(W, ETTMAirSpace::Fore)),
				UCrewVitalsComponent::AreDrainsOn(W) ? TEXT("on") : TEXT("off"));

			// The resets: bound to MissionStart
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			Check(Director && Director->OnMissionStarted.Contains(Vitals, FName(TEXT("HandleMissionStarted"))),
				TEXT("bound to the director's OnMissionStarted"));

			// The gate: on the pad (not flying) nothing drains, refills still run
			UCrewVitalsComponent::TestForceDrains() = false;
			const bool bDrainsNow = UCrewVitalsComponent::AreDrainsOn(W);
			Check(!bDrainsNow, TEXT("drains off on the pad (no flight yet)"));
			if (!bDrainsNow)
			{
				CheckRates(Vitals, TEXT("gate: unsuited outside, no ring, not flying"), MakeReading(ETTMAirSpace::Outside, ETTMAirCondition::Space),
					0.0f, 0.0f, TEXT("outside, no suit"));
				CheckRates(Vitals, TEXT("gate: good air still refills"), MakeReading(ETTMAirSpace::Fore, ETTMAirCondition::Good),
					T.GoodAirRefillPerSecond, T.GoodWarmthRefillPerSecond, TEXT(""));
			}
			UCrewVitalsComponent::SetGodMode(W, true);
			Check(!UCrewVitalsComponent::AreDrainsOn(W) && UCrewVitalsComponent::IsGodMode(W), TEXT("VitalsGod: drains off"));
			UCrewVitalsComponent::SetGodMode(W, false);

			// Every unsuited air space (drains forced on)
			UCrewVitalsComponent::TestForceDrains() = true;
			CheckRates(Vitals, TEXT("good air (fore)"), MakeReading(ETTMAirSpace::Fore, ETTMAirCondition::Good),
				T.GoodAirRefillPerSecond, T.GoodWarmthRefillPerSecond, TEXT(""));
			CheckRates(Vitals, TEXT("off ship"), MakeReading(ETTMAirSpace::OffShip, ETTMAirCondition::Good),
				T.GoodAirRefillPerSecond, T.GoodWarmthRefillPerSecond, TEXT(""));
			CheckRates(Vitals, TEXT("outside, float ring"), MakeReading(ETTMAirSpace::Outside, ETTMAirCondition::Space, 0, true),
				-T.RingAirDrainPerSecond, -T.RingWarmthDrainPerSecond, TEXT("outside, no suit"));
			CheckRates(Vitals, TEXT("outside, no ring"), MakeReading(ETTMAirSpace::Outside, ETTMAirCondition::Space),
				-T.OutsideAirDrainPerSecond, -T.OutsideWarmthDrainPerSecond, TEXT("outside, no suit"));
			CheckRates(Vitals, TEXT("hold vented"), MakeReading(ETTMAirSpace::Hold, ETTMAirCondition::Vented),
				-T.DraftAirDrainPerSecond, -T.DraftWarmthDrainPerSecond, TEXT("hold vented"));
			CheckRates(Vitals, TEXT("hold open (draft)"), MakeReading(ETTMAirSpace::Hold, ETTMAirCondition::Drafted),
				-T.DraftAirDrainPerSecond, -T.DraftWarmthDrainPerSecond, TEXT("hold open"));
			CheckRates(Vitals, TEXT("fore draft"), MakeReading(ETTMAirSpace::Fore, ETTMAirCondition::Drafted),
				-T.DraftAirDrainPerSecond, -T.DraftWarmthDrainPerSecond, TEXT("cabin draft"));
			CheckRates(Vitals, TEXT("fore, 1 hole"), MakeReading(ETTMAirSpace::Fore, ETTMAirCondition::Holed, 1),
				-T.HoleAirDrainPerSecond, 0.0f, TEXT("hull hole"));
			CheckRates(Vitals, TEXT("hold, 2 holes add"), MakeReading(ETTMAirSpace::Hold, ETTMAirCondition::Holed, 2),
				-2.0f * T.HoleAirDrainPerSecond, 0.0f, TEXT("2 hull holes"));

			// Low under 30, at 0 it sits at 0
			const FTTMAirReading NoRing = MakeReading(ETTMAirSpace::Outside, ETTMAirCondition::Space);
			Vitals->TestSetAirOverride(&NoRing);
			Vitals->ServerSetVital(TEXT("Air"), 25.0f);
			Vitals->TestStep(0.1f);
			Check(Vitals->GetVitalState() == EVitalState::Low, TEXT("Air 25: state Low"));
			StepSeconds(Vitals, 4.0f);
			Check(ViewOf(Vitals).Air == 0.0f && Vitals->GetVitalState() == EVitalState::Low,
				FString::Printf(TEXT("Air sits at 0 (%.2f), still Low (V1: no blackout)"), ViewOf(Vitals).Air));
			FString Row;
			bool bRed = false;
			bool bDim = false;
			const bool bRow = UCrewVitalsComponent::BuildVitalsRow(Character, false, Row, bRed, bDim);
			Check(bRow && Row.StartsWith(TEXT("AIR 0  |  outside, no suit")) && bRed, FString::Printf(TEXT("row at 0: \"%s\" red %d"), *Row, bRed ? 1 : 0));
			const FTTMAirReading Good = MakeReading(ETTMAirSpace::Fore, ETTMAirCondition::Good);
			Vitals->TestSetAirOverride(&Good);
			Vitals->ServerResetToFull(TEXT("ttm.VitalsTest"));
			Vitals->TestStep(0.1f);
			Check(ViewOf(Vitals).Air >= 100.0f && Vitals->GetVitalState() == EVitalState::Fine, TEXT("ServerResetToFull: full and Fine"));

			// The suit tank
			Suit->ServerSetSuited(true, nullptr, TEXT("ttm.VitalsTest"));
			Vitals->ServerSetVital(TEXT("Tank"), 30.0f);
			Vitals->TestStep(0.1f);
			Check(FMath::IsNearlyEqual(ViewOf(Vitals).SuitTank, 100.0f, 0.5f), FString::Printf(TEXT("suit on: tank full (%.1f%%)"), ViewOf(Vitals).SuitTank));
			const FTTMAirReading Vented = MakeReading(ETTMAirSpace::Hold, ETTMAirCondition::Vented);
			Vitals->TestSetAirOverride(&Vented);
			Vitals->TestStep(0.1f);
			{
				const FCrewVitalsView Before = ViewOf(Vitals);
				StepSeconds(Vitals, 10.0f);
				const FCrewVitalsView After = ViewOf(Vitals);
				const float TankRate = (After.SuitTank - Before.SuitTank) / 10.0f;
				Check(FMath::Abs(TankRate + T.GetSuitTankDrainPerSecond()) < 0.01f && After.Air >= 100.0f && After.Warmth >= 100.0f,
					FString::Printf(TEXT("suited, hold vented: tank %+.3f%%/s (want %+.3f, 4 min), Air %.0f and Warmth %.0f held full"), TankRate,
						-T.GetSuitTankDrainPerSecond(), After.Air, After.Warmth));
				UCrewVitalsComponent::BuildVitalsRow(Character, false, Row, bRed, bDim);
				Check(Row.StartsWith(TEXT("AIR 3:")) && Row.Contains(TEXT("|  hold vented")) && !bDim,
					FString::Printf(TEXT("row feeding: \"%s\""), *Row));
			}
			// Good air: the tank is not used, the row is dim, the seated pilot doesn't see it
			Vitals->TestSetAirOverride(&Good);
			{
				const float TankBefore = ViewOf(Vitals).SuitTank;
				StepSeconds(Vitals, 2.0f);
				Check(FMath::IsNearlyEqual(ViewOf(Vitals).SuitTank, TankBefore, 0.01f), TEXT("suited, good air: tank unused"));
				const bool bShown = UCrewVitalsComponent::BuildVitalsRow(Character, false, Row, bRed, bDim);
				FString PilotRow;
				bool bPilotRed = false;
				bool bPilotDim = false;
				const bool bPilotShown = UCrewVitalsComponent::BuildVitalsRow(Character, true, PilotRow, bPilotRed, bPilotDim);
				Check(bShown && bDim && !bRed && Row.StartsWith(TEXT("AIR ")) && !Row.Contains(TEXT("|")) && !bPilotShown,
					FString::Printf(TEXT("row suited in good air: \"%s\" dim %d; seated pilot hidden %d"), *Row, bDim ? 1 : 0, bPilotShown ? 0 : 1));
			}
			// Outside suited: the pilot line's tank time in 10 s steps
			const FTTMAirReading Outside = MakeReading(ETTMAirSpace::Outside, ETTMAirCondition::Space);
			Vitals->TestSetAirOverride(&Outside);
			Vitals->ServerSetVital(TEXT("Tank"), 50.0f);
			Vitals->TestStep(0.1f);
			{
				float Seconds = -1.0f;
				const bool bHave = Vitals->GetOutsideTankSeconds(Seconds);
				Check(bHave && FMath::IsNearlyEqual(Seconds, 110.0f, 0.5f),
					FString::Printf(TEXT("pilot line, tank 50%% outside: %.0f s (want 110, 10 s steps under 120)"), Seconds));
			}
			// Tank under 25 % in use: Low
			Vitals->ServerSetVital(TEXT("Tank"), 20.0f);
			Vitals->TestStep(0.1f);
			Check(Vitals->GetVitalState() == EVitalState::Low, TEXT("tank 20% in use: Low"));
			// Tank empty: Air -10/s
			Vitals->ServerSetVital(TEXT("Tank"), 0.2f);
			StepSeconds(Vitals, 1.0f);
			{
				const FCrewVitalsView Before = ViewOf(Vitals);
				StepSeconds(Vitals, 1.0f);
				const FCrewVitalsView After = ViewOf(Vitals);
				Check(After.SuitTank == 0.0f && FMath::Abs((After.Air - Before.Air) + T.SuitEmptyAirDrainPerSecond) <= VitalsTestRateTolerance
					&& After.Warmth >= 100.0f,
					FString::Printf(TEXT("suited, tank empty: Air %+.2f/s (want %+.2f), Warmth %.0f"), After.Air - Before.Air,
						-T.SuitEmptyAirDrainPerSecond, After.Warmth));
				UCrewVitalsComponent::BuildVitalsRow(Character, false, Row, bRed, bDim);
				Check(Row.StartsWith(TEXT("AIR 0:")) && Row.Contains(TEXT("outside")), FString::Printf(TEXT("row tank empty: \"%s\""), *Row));
				// Low holds through the tank running dry (Air still above 30): no flicker to Fine
				Check(After.Air > T.LowVitalBelow && Vitals->GetVitalState() == EVitalState::Low,
					FString::Printf(TEXT("tank empty, Air %.0f: still Low"), After.Air));
			}
			// Tank empty, back in good air: the row shows Air coming back, then hides (no dim "AIR 0:00")
			Vitals->TestSetAirOverride(&Good);
			Vitals->ServerSetVital(TEXT("Air"), 40.0f);
			Vitals->TestStep(0.1f);
			{
				const bool bShown = UCrewVitalsComponent::BuildVitalsRow(Character, false, Row, bRed, bDim);
				Check(bShown && Row.StartsWith(TEXT("AIR 4")) && !Row.Contains(TEXT(":")) && !bDim && Vitals->GetVitalState() == EVitalState::Fine,
					FString::Printf(TEXT("tank empty in good air, refilling: \"%s\", state %d"), *Row, static_cast<int32>(Vitals->GetVitalState())));
				StepSeconds(Vitals, 4.0f);
				FString FullRow;
				const bool bFullShown = UCrewVitalsComponent::BuildVitalsRow(Character, false, FullRow, bRed, bDim);
				Check(!bFullShown, FString::Printf(TEXT("tank empty in good air, Air full: row hidden (\"%s\")"), bFullShown ? *FullRow : TEXT("")));
			}

			// The locker: prompts and one hold for both tanks
			Vitals->TestSetAirOverride(&Good);
			Vitals->ServerResetToFull(TEXT("ttm.VitalsTest locker"));
			Vitals->TestStep(0.1f);
			AEvaSuitLocker* Locker = nullptr;
			for (TActorIterator<AEvaSuitLocker> It(W); It; ++It)
			{
				Locker = *It;
				break;
			}
			if (!Locker)
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				Locker = W->SpawnActor<AEvaSuitLocker>(Character->GetActorLocation() + FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
				UE_LOG(LogVitals, Display, TEXT("VITALSTEST info: no locker in the level, spawned one"));
			}
			Check(Locker != nullptr, TEXT("a suit locker"));
			if (Locker)
			{
				TTMEvaPhysicsBridge::SetJetTank(Character, 0.72f, TEXT("ttm.VitalsTest"));
				const FString JetsOnly = Locker->GetUsePromptFor(PC).ToString();
				Check(JetsOnly == TEXT("Refill your Gibby Jets (72%)"), FString::Printf(TEXT("locker prompt, jets low only: \"%s\""), *JetsOnly));
				Vitals->ServerSetVital(TEXT("Tank"), 40.0f);
				const FString Both = Locker->GetUsePromptFor(PC).ToString();
				Check(Both == TEXT("Refill your suit (air 40%, jets 72%)"), FString::Printf(TEXT("locker prompt, air low: \"%s\""), *Both));
				TTMEvaPhysicsBridge::SetJetTank(Character, 1.0f, TEXT("ttm.VitalsTest"));
				const FString AirOnly = Locker->GetUsePromptFor(PC).ToString();
				const float HoldSeconds = Locker->GetUseHoldSecondsFor(PC);
				Check(AirOnly == TEXT("Refill your suit (air 40%, jets 100%)") && HoldSeconds < 4.5f,
					FString::Printf(TEXT("locker prompt, air low only: \"%s\", hold %.1f s"), *AirOnly, HoldSeconds));
				TTMEvaPhysicsBridge::SetJetTank(Character, 0.5f, TEXT("ttm.VitalsTest"));
				FText Refusal;
				const bool bCan = Locker->CanStartUse(PC, Refusal);
				Locker->OnUseStarted(PC);
				Locker->OnUseStopped(PC, true);
				Locker->OnUseCompleted(PC);
				float Jets = 0.0f;
				bool bInfinite = false;
				TTMEvaPhysicsBridge::GetJetTankPercent(Character, Jets, bInfinite);
				float AirTank = 0.0f;
				UCrewVitalsComponent::GetSuitTankPercent(Character, AirTank);
				Check(bCan && Suit->IsSuited() && AirTank >= 99.5f && Jets >= 99.5f,
					FString::Printf(TEXT("one locker hold: suited %d, air tank %.0f%%, jets %.0f%%"), Suit->IsSuited() ? 1 : 0, AirTank, Jets));
				const FString Full = Locker->GetUsePromptFor(PC).ToString();
				Check(Full == TEXT("Take off the space suit"), FString::Printf(TEXT("locker prompt, both full: \"%s\""), *Full));
			}

			// Suit off: the tank goes with it
			Suit->ServerSetSuited(false, nullptr, TEXT("ttm.VitalsTest"));
			Vitals->TestStep(0.1f);
			float Dropped = 0.0f;
			Check(!UCrewVitalsComponent::GetSuitTankPercent(Character, Dropped) && !ViewOf(Vitals).bSuited, TEXT("suit off: no tank"));

			// The real outside state, unsuited (CrewEject): a lever ejection gets the hood's slower rates, walking or
			// unclipping out (Self) the bare 10 s / 30 s ones
			if (UInFlightEventComponent* Events = UInFlightEventComponent::Get(W))
			{
				TArray<FString> Lines;
				Events->RunDebugCommand(PC, TEXT("CrewEject"), TEXT("me Lever"), Lines);
				const UOutsideStateComponent* OutsideState = UOutsideStateComponent::Get(Character);
				const FTTMAirReading Real = TTMShipAir::Read(Character);
				Check(OutsideState && OutsideState->IsOutside() && Real.Space == ETTMAirSpace::Outside && Real.bFloatRing,
					FString::Printf(TEXT("CrewEject Lever, unsuited: %s (%s)"), *TTMShipAir::Describe(Real), Lines.Num() > 0 ? *Lines[0] : TEXT("")));
				CheckRatesWith(Vitals, TEXT("real: lever ejection, hood"), nullptr, -T.RingAirDrainPerSecond, -T.RingWarmthDrainPerSecond,
					TEXT("outside, no suit"));
				Lines.Reset();
				Events->RunDebugCommand(PC, TEXT("CrewEject"), TEXT("me Self"), Lines);
				const FTTMAirReading RealSelf = TTMShipAir::Read(Character);
				Check(OutsideState && OutsideState->GetNetState().bFloatRing && OutsideState->GetCause() == EOutsideCause::Self && !RealSelf.bFloatRing,
					FString::Printf(TEXT("CrewEject Self: float ring %d, %s (no hood)"), OutsideState && OutsideState->GetNetState().bFloatRing ? 1 : 0,
						*TTMShipAir::Describe(RealSelf)));
				CheckRatesWith(Vitals, TEXT("real: out on their own, no hood"), nullptr, -T.OutsideAirDrainPerSecond, -T.OutsideWarmthDrainPerSecond,
					TEXT("outside, no suit"));
			}
			else
			{
				Check(false, TEXT("no UInFlightEventComponent for CrewEject"));
			}
			Check(TTMShipAir::HasEconomyHood(true, EOutsideCause::Event) && TTMShipAir::HasEconomyHood(true, EOutsideCause::Consequence)
				&& TTMShipAir::HasEconomyHood(true, EOutsideCause::Interlock) && !TTMShipAir::HasEconomyHood(true, EOutsideCause::Self)
				&& !TTMShipAir::HasEconomyHood(false, EOutsideCause::Lever), TEXT("hood causes: Event, Consequence, Lever, Interlock; not Self"));

			// Back to the world
			Vitals->TestSetAirOverride(nullptr);
			UCrewVitalsComponent::TestForceDrains() = false;
			Vitals->ServerResetToFull(TEXT("ttm.VitalsTest end"));
			Vitals->SetComponentTickEnabled(true);
			UE_LOG(LogVitals, Display, TEXT("VITALSTEST info: %s"), *Vitals->DescribeForDebug());
		}
	};

	FAutoConsoleCommandWithWorldAndArgs VitalsTestCommand(
		TEXT("ttm.VitalsTest"),
		TEXT("Stage 17 V1 headless check on the listen host's pawn: air rates per space, the suit tank, the locker refill, the resets. "
			"\"quit\" exits with 0 on PASS."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bQuit = Args.ContainsByPredicate([](const FString& Arg) { return Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase); });
			FVitalsTestRun::Active() = MakeUnique<FVitalsTestRun>(World, bQuit);
		}));
}

#endif
