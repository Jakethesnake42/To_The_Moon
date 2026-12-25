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
// Stage 17 V2 (blackout, revive, death):
//  - Air 0 with drains on blacks out (limp, row hidden), the 15 s clock, a canister wakes (Waking 2 s, Woozy 3 s at
//    x0.5, the WOOZY row, the floor of 1), the clock at 0 kills (cause Air, a death record), dead freezes the values;
//  - Revive, Kill (Health 0 from Fine), the drain gate waking a blackout, the MissionStart return to normal
//    (OnMissionStarting bound, the records cleared), the canister's tool kind and lost value.
// Logs VITALSTEST lines. Tools/Tests/vitals/vitals_headless.sh.

#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "Vitals/CrewVitalsRecords.h"
#include "Vitals/AirCanister.h"
#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Physics/CrewBodyBridge.h"
#include "Repair/RepairTypes.h"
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
#include "Vitals/CrewSpectate.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Payout/PayoutComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Arrival/ArrivalTypes.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonPlayerState.h"
#include "Company/CompanyComponent.h"
#include "Company/TTMCompanySave.h"
#include "Docking/DockingControlComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoTypes.h"
#include "Damage/ShipDamageTypes.h"
#include "Payout/PayoutTypes.h"

#if !UE_BUILD_SHIPPING

namespace TTMVitalsTestLocal
{
	/** A measured rate must be within this of the expected one (per second). */
	constexpr float VitalsTestRateTolerance = 0.05f;

	/** The vitals row as BuildVitalsRow joins it, without the solo LIVES section (the host runs these checks solo, so the
	 *  Lone Crew Policy's LIVES is always on; its own checks are in V3). False when nothing else is left. */
	bool VitalsTestRowNoLives(const APawn* Pawn, bool bSeatedPilot, FString& OutLine, bool& bOutRed, bool& bOutDim)
	{
		TArray<FCrewVitalsRowSection> Sections;
		OutLine.Reset();
		if (!UCrewVitalsComponent::BuildVitalsRowSections(Pawn, bSeatedPilot, Sections, bOutRed, bOutDim))
		{
			return false;
		}
		TArray<FString> Texts;
		bool bLivesOnly = true;
		for (const FCrewVitalsRowSection& Section : Sections)
		{
			if (Section.PipsTotal == 0)
			{
				Texts.Add(Section.Text);
				bLivesOnly = false;
			}
		}
		OutLine = FString::Join(Texts, TEXT("  |  "));
		return !bLivesOnly;
	}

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
			// The company back as it was before the test (its runs, fees and payouts were never saved)
			if (UCompanyComponent* SandboxCompany = World.IsValid() ? UCompanyComponent::Get(World.Get()) : nullptr)
			{
				SandboxCompany->EndTestSandbox();
			}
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
			// Once the V3 steps run the host may spectate with no pawn (the all-dead end): only the start needs one
			if (V3Step < 0 && (W->GetTimeSeconds() < 5.0 || !Character))
			{
				if (W->GetTimeSeconds() > 60.0)
				{
					Check(false, TEXT("no pawn after 60 s"));
					return Finish();
				}
				return true;
			}
			if (V3Step < 0)
			{
				// Nothing this test does reaches the company save on disk (a crash midway leaves it as it was)
				if (UCompanyComponent* SandboxCompany = UCompanyComponent::Get(W))
				{
					SandboxCompany->BeginTestSandbox(TEXT("ttm.VitalsTest"));
				}
				Run(W, PC, Character);
				V3Step = 0;
				V3NextAt = 0.0;
				return true;
			}
			if (W->GetTimeSeconds() < V3NextAt)
			{
				return true;
			}
			const float Wait = RunV3Step(W, PC);
			if (Wait < 0.0f)
			{
				return Finish();
			}
			V3NextAt = W->GetTimeSeconds() + Wait;
			return true;
		}

		// ---- Stage 17 V3 (solo: the Lone Crew Policy, then the all-dead end mid-flight, then MissionStart) ----
		int32 V3Step = -1;
		double V3NextAt = 0.0;
		TWeakObjectPtr<APawn> V3Body;
		bool bV4CratesLoaded = false;
		/** V4 review: the crate estimate just before the all-dead end in step 2, against the lines it bills (step 3). */
		int32 V4CrateEstimate = -1;

		/** V4: the abandoned-flight bill rebuilt from its parts (ledger, repair bill, returned to sender, crates, crew lines,
		 *  400 a living crew member). */
		static int32 V4ExpectedAbandonedBill(UWorld* W, bool bAsTowed, FString& OutParts)
		{
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			int32 Ledger = 0;
			for (const FMissionFeeEntry& Entry : Director ? Director->GetFeeLedger() : TArray<FMissionFeeEntry>())
			{
				Ledger += Entry.Amount;
			}
			const UShipDamageComponent* Damage = UShipDamageComponent::Get(W);
			const int32 Repairs = Damage ? Damage->EstimateOpenBill(bAsTowed) : 0;
			const UDockingControlComponent* Docking = UDockingControlComponent::Get(W);
			const int32 Returned = Docking ? Docking->EstimateReturnedToSender() : 0;
			UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(W);
			const int32 Crates = Delivery ? Delivery->EstimateUndeliveredFees() : 0;
			const FPayoutTuning PayTuning;
			TArray<FRunMoneyLine> CrewLines;
			UPayoutComponent::BuildCrewFeeLines(W, PayTuning, CrewLines);
			int32 Crew = 0;
			for (const FRunMoneyLine& Line : CrewLines)
			{
				Crew += Line.Amount;
			}
			const int32 Living = UCompanyComponent::CountLivingCrew(W);
			// Co-op: 400 a living crew member; solo: every life left (V4ExpectSoloLivingBill checks the numbers)
			const int32 LivingBill = UCompanyComponent::EstimateLivingCrewBill(W, PayTuning);
			OutParts = FString::Printf(TEXT("ledger %d + repairs %d + returned %d + crates %d + crew lines %d + %d living for %d"), Ledger, Repairs, Returned,
				Crates, Crew, Living, LivingBill);
			return Ledger + Repairs + Returned + Crates + Crew + LivingBill;
		}

		/** [Jake, 25 Dec 2026] the solo abandoned-flight bill charges every life left: 1,400 / 900 / 400 after 0 / 1 / 2 Lone
		 *  Crew Policy uses (3 lives; the uses left x 500, then 400 for the last), and the crew total (the death lines plus
		 *  that) stays 1,400 whatever the uses. */
		void V4ExpectSoloLivingBill(UWorld* W, int32 Uses, int32 Expected)
		{
			const FPayoutTuning PayTuning;
			const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(W);
			const UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(W);
			TArray<FRunMoneyLine> CrewLines;
			UPayoutComponent::BuildCrewFeeLines(W, PayTuning, CrewLines);
			int32 Crew = 0;
			for (const FRunMoneyLine& Line : CrewLines)
			{
				Crew += Line.Amount;
			}
			const int32 Living = UCompanyComponent::EstimateLivingCrewBill(W, PayTuning);
			Check(Records && Records->GetLoneCrewPolicyUses() == Uses && Loss && Loss->GetLoneCrewLivesLeft() == 3 - Uses && Living == Expected && Crew + Living == 1400,
				FString::Printf(TEXT("V4: solo abandoned bill after %d use(s): living %d (expected %d), crew lines %d, total %d (1400), lives left %d"), Uses, Living,
					Expected, Crew, Crew + Living, Loss ? Loss->GetLoneCrewLivesLeft() : -9));
		}

		/** One V3 step; returns the wait before the next (s), or -1 when done. */
		float RunV3Step(UWorld* W, APlayerController* PC)
		{
			AToTheMoonGameMode* GameMode = W->GetAuthGameMode<AToTheMoonGameMode>();
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(W);
			UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(W);
			UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC);
			const AToTheMoonPlayerState* PS = PC ? PC->GetPlayerState<AToTheMoonPlayerState>() : nullptr;
			const UShipNavComponent* Nav = UShipNavComponent::Get(W);
			const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(W);
			const UShipDamageComponent* Damage = UShipDamageComponent::Get(W);
			if (!GameMode || !Director || !Loss || !Records || !Spectate || !PS || !Nav || !Launch)
			{
				Check(false, FString::Printf(TEXT("V3: pieces (game mode %d, director %d, loss %d, records %d, spectate %d, player state %d, nav %d, launch %d)"),
					GameMode != nullptr, Director != nullptr, Loss != nullptr, Records != nullptr, Spectate != nullptr, PS != nullptr, Nav != nullptr, Launch != nullptr));
				return -1.0f;
			}
			const int32 Step = V3Step++;
			if (Step == 0 && !bV4CratesLoaded)
			{
				// V4 review: the crates go aboard first (the abandoned bill counts them as undelivered); step 0 again after
				UCrewVitalsComponent::SetGodMode(W, true);
				Check(GameMode->StartMission(EMissionRunType::Cargo), TEXT("V3: MissionStart Cargo"));
				FString HoldMessage;
				UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(W);
				Check(Manifest && Manifest->DebugMoveCrateToHold(TEXT("All"), HoldMessage), FString::Printf(TEXT("V4: every crate into the hold (%s)"), *HoldMessage));
				bV4CratesLoaded = true;
				V3Step = 0;
				return 2.0f;
			}
			if (Step == 0)
			{
				V3Body = PC->GetPawn();
				Check(!Director->IsCrewLost() && !Records->IsLoneCrewPolicyUsed() && Records->GetCrewCount() >= 1,
					FString::Printf(TEXT("V3: fresh mission: no crew lost, policy unused, crew %d"), Records->GetCrewCount()));
				// V4: this -nullrhi run does not write the abandoned-flight record unless the cvar says so; on for the check in step 1
				if (IConsoleVariable* InEditorVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Company.AbandonedFlightInEditor")))
				{
					InEditorVar->Set(0, ECVF_SetByCode);
					Check(!UCompanyComponent::IsAbandonedFlightBilled(W), TEXT("V4: no abandoned-flight record in a -nullrhi test world by default"));
					InEditorVar->Set(1, ECVF_SetByCode);
				}
				Check(Director->JumpToPhase(EMissionPhase::Cruise), TEXT("V3: jump to Cruise (lift-off)"));
				return 3.0f;
			}
			UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(V3Body.Get());
			if (!Vitals)
			{
				Check(false, TEXT("V3: the host's body has no vitals"));
				return -1.0f;
			}
			if (Step == 1)
			{
				Check(ULaunchSequenceComponent::IsShipInFlight(W) && Nav->GetNavMode() != EShipNavMode::Parked && Director->GetCurrentPhase() == EMissionPhase::Cruise,
					FString::Printf(TEXT("V3: in flight (nav mode %d, phase %s)"), static_cast<int32>(Nav->GetNavMode()),
						*UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString()));
				// [Jake, 25 Dec 2026] three solo lives: all three left before the first death
				V4ExpectSoloLivingBill(W, 0, 1400);
				// First solo death: Gibby's Lone Crew Policy
				Vitals->ServerApplyHit(1000.0f, FName(TEXT("Debug")));
				// Inside the delay the record is a policy use already: the bill does not move
				V4ExpectSoloLivingBill(W, 1, 900);
				int32 Connected = 0;
				Check(Vitals->GetVitalState() == EVitalState::Dead && Records->IsLoneCrewPolicyUsed() && Loss->CountAliveCrew(nullptr, &Connected) == 0 && Connected == 1,
					FString::Printf(TEXT("V3: solo death 1: dead, policy taken (%s)"), *Loss->Describe()));
				Loss->TestFlushPending();
				FCrewVitalsView View;
				Vitals->GetView(View);
				const AActor* Quarters = ULaunchSequenceComponent::FindCrewQuarters(W);
				const float QuartersGap = Quarters ? FVector::Dist2D(Quarters->GetActorLocation(), V3Body->GetActorLocation()) : -1.0f;
				Check(PC->GetPawn() == V3Body.Get() && !Vitals->IsDown() && FMath::IsNearlyEqual(View.Air, Vitals->Tuning.LoneCrewAir, 0.5f)
					&& FMath::IsNearlyEqual(View.Health, Vitals->Tuning.LoneCrewHealth, 0.5f) && Vitals->GetWakePhase() == ECrewWakePhase::Woozy
					&& !Spectate->IsSpectating() && !PS->IsCrewDead(),
					FString::Printf(TEXT("V3: Lone Crew Policy: up, Air %.0f, Warmth %.0f, Health %.0f, woozy (%s)"), View.Air, View.Warmth, View.Health, *Vitals->DescribeForDebug()));
				Check(QuartersGap >= 0.0f && QuartersGap < 400.0f, FString::Printf(TEXT("V3: Lone Crew Policy: in the crew quarters (%.0f cm off)"), QuartersGap));
				Check(Records->GetDeaths().Num() == 1 && Records->GetDeaths()[0].bLoneCrewPolicy && !Records->IsDeadThisMission(Records->GetDeaths()[0].NetId, Records->GetDeaths()[0].Name),
					TEXT("V3: Lone Crew Policy: record flagged, not on the dead list"));
				V4ExpectSoloLivingBill(W, 1, 900);
				// V4: in flight the abandoned-flight bill is live (fees so far, the tow, 400 a crew member)
				{
					const FCompanyPendingFlight Pending = UCompanyComponent::BuildPendingFlight(W);
					const int32 Floor = (Damage ? Damage->GetTuning().TowFee : 0) + 400;
					Check(Pending.bValid && Pending.Amount >= Floor && Pending.CrewNames.Num() >= 1 && !Pending.ContractName.IsEmpty(),
						FString::Printf(TEXT("V4: abandoned-flight bill in Cruise: valid %d, %d (at least %d), %s, crew %d"), Pending.bValid ? 1 : 0,
							Pending.Amount, Floor, *Pending.ContractName, Pending.CrewNames.Num()));
					// V4 review 1: the crates aboard, worked out here from the manifest (ForfeitFee x UndeliveredFeeMultiplier)
					UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(W);
					const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(W);
					int32 CratesAboard = 0, CrateFees = 0;
					if (Delivery && Manifest)
					{
						const FDeliveryFees Fees = Delivery->GetDeliveryFees();
						for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
						{
							if (!UCargoManifestComponent::IsLuggageEntry(Entry) && Entry.bAboard && !Entry.bLost && !Entry.bForfeited && !Entry.bRemoved)
							{
								++CratesAboard;
								CrateFees += FMath::RoundToInt(static_cast<float>(Entry.CrateType ? Entry.CrateType->ForfeitFee : 0) * Fees.UndeliveredFeeMultiplier);
							}
						}
					}
					Check(Delivery && CratesAboard > 0 && CrateFees > 0 && Delivery->EstimateUndeliveredFees() == CrateFees,
						FString::Printf(TEXT("V4: the abandoned bill's crates: %d aboard, %d from the manifest, estimate %d"), CratesAboard, CrateFees,
							Delivery ? Delivery->EstimateUndeliveredFees() : -1));
					// The exact total; review 3: solo after the Lone Crew Policy, its 500 plus 400 for the one living crew member
					FString Parts;
					const int32 Expected = V4ExpectedAbandonedBill(W, true, Parts);
					TArray<FRunMoneyLine> SoloCrewLines;
					UPayoutComponent::BuildCrewFeeLines(W, FPayoutTuning(), SoloCrewLines);
					Check(Pending.Amount == Expected && SoloCrewLines.Num() == 1 && SoloCrewLines[0].Amount == 500 && UCompanyComponent::CountLivingCrew(W) == 1,
						FString::Printf(TEXT("V4: the exact abandoned total in Cruise %d = %d (%s); solo after the Lone Crew Policy: %d crew line(s)"),
							Pending.Amount, Expected, *Parts, SoloCrewLines.Num()));
					// Review 2: the hull-zero tow still bills the tow once (not none); repaired again after
					if (UShipDamageComponent* LiveDamage = UShipDamageComponent::Get(W))
					{
						const int32 TowFee = LiveDamage->GetTuning().TowFee;
						const int32 BeforeTow = UCompanyComponent::ComputeAbandonedFlightBill(W);
						for (int32 Index = 0; Index < ShipDamage::ZoneCount && LiveDamage->GetHullIntegrity() > 0; ++Index)
						{
							LiveDamage->SetZoneState(ShipDamage::ZoneFromIndex(Index), EShipZoneState::Holed, FName(TEXT("VitalsTest")));
						}
						const int32 AfterTow = UCompanyComponent::ComputeAbandonedFlightBill(W);
						Check(LiveDamage->IsTowed() && !LiveDamage->IsBillFrozen() && AfterTow == BeforeTow && TowFee > 0,
							FString::Printf(TEXT("V4: hull-zero tow: towed %d, the bill %d (before %d: the %d tow once)"), LiveDamage->IsTowed() ? 1 : 0,
								AfterTow, BeforeTow, TowFee));
						LiveDamage->RepairAll(FName(TEXT("VitalsTest")));
						Check(!LiveDamage->IsTowed() && LiveDamage->GetHullIntegrity() == LiveDamage->GetStatus().HullMax,
							TEXT("V4: repaired after the hull-zero check (not towed)"));
					}
					const UCompanyComponent* Company = UCompanyComponent::Get(W);
					Check(!Company || Company->GetNetState().Slot == 0 || Company->GetNetState().Company.PendingFlight.bValid,
						TEXT("V4: the company holds the pending-flight record in Cruise"));
					// Off again: the next phase change, or Payout, clears the record from the save
					if (IConsoleVariable* InEditorVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Company.AbandonedFlightInEditor")))
					{
						InEditorVar->Set(0, ECVF_SetByCode);
					}
				}
				return 0.5f;
			}
			if (Step == 2)
			{
				// [Jake, 25 Dec 2026] the owner's row shows the lives left: LIVES 2, three pips
				{
					TArray<FCrewVitalsRowSection> Sections;
					bool bRed = false, bDim = false;
					UCrewVitalsComponent::BuildVitalsRowSections(V3Body.Get(), false, Sections, bRed, bDim);
					const FCrewVitalsRowSection* Lives = Sections.FindByPredicate([](const FCrewVitalsRowSection& S) { return S.Text.StartsWith(TEXT("LIVES")); });
					Check(Lives && Lives->Text == TEXT("LIVES 2") && Lives->PipsFilled == 2 && Lives->PipsTotal == 3,
						FString::Printf(TEXT("V3: the vitals row shows the lives left (%s, pips %d of %d)"), Lives ? *Lives->Text : TEXT("none"),
							Lives ? Lives->PipsFilled : -1, Lives ? Lives->PipsTotal : -1));
				}
				// Second solo death: the Lone Crew Policy again (the last spare), its own 500
				Vitals->ServerApplyHit(1000.0f, FName(TEXT("Debug")));
				Check(Vitals->GetVitalState() == EVitalState::Dead && !Loss->IsCrewLostWaitPending() && Records->GetLoneCrewPolicyUses() == 2,
					FString::Printf(TEXT("V3: solo death 2: the policy again, no all-dead wait (%s)"), *Loss->Describe()));
				Loss->TestFlushPending();
				{
					TArray<FRunMoneyLine> TwoLines;
					UPayoutComponent::BuildCrewFeeLines(W, FPayoutTuning(), TwoLines);
					int32 LoneCount = 0;
					for (const FRunMoneyLine& Line : TwoLines)
					{
						LoneCount += Line.Reason.ToString().StartsWith(TEXT("Gibby's Lone Crew Policy: ")) && Line.Amount == 500 ? 1 : 0;
					}
					Check(PC->GetPawn() == V3Body.Get() && !Vitals->IsDown() && !Spectate->IsSpectating() && !PS->IsCrewDead() && LoneCount == 2 && TwoLines.Num() == 2,
						FString::Printf(TEXT("V3: solo death 2: up again, two Lone Crew Policy lines of 500 (%d of %d lines)"), LoneCount, TwoLines.Num()));
				}
				V4ExpectSoloLivingBill(W, 2, 400);

				// Review V3 (blocker, recount): death 3, the last life: dead and still in the body (inside the spectate delay),
				// the all-dead wait running: a debug Revive resets that body, and the end of the wait recounts and cancels
				Vitals->ServerApplyHit(1000.0f, FName(TEXT("Debug")));
				Check(Vitals->GetVitalState() == EVitalState::Dead && PC->GetPawn() == V3Body.Get() && Loss->IsCrewLostWaitPending() && Records->GetLoneCrewPolicyUses() == 2,
					FString::Printf(TEXT("V3: solo death 3: no policy left, in the body, the all-dead wait running (%s)"), *Loss->Describe()));
				Check(Loss->ServerReviveSpectator(PC, TEXT("test revive in the delay")), TEXT("V3: revive inside the spectate delay"));
				Check(PC->GetPawn() == V3Body.Get() && Vitals->GetVitalState() == EVitalState::Fine && !Spectate->IsSpectating() && !PS->IsCrewDead()
					&& !Records->IsDeadThisMission(Records->GetDeaths().Last().NetId, Records->GetDeaths().Last().Name),
					FString::Printf(TEXT("V3: revive inside the delay: back up in the own body, off the dead list (%s)"), *Vitals->DescribeForDebug()));
				Loss->TestFlushPending();
				Check(!Director->IsCrewLost() && Director->GetCurrentPhase() == EMissionPhase::Cruise && !Loss->IsCrewLostWaitPending() && !Spectate->IsSpectating(),
					FString::Printf(TEXT("V3: the wait's end recounts: someone is alive, no CREW LOST (phase %s)"),
						*UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString()));

				// Fourth solo death (the last life again, after the debug revive), then the last living crew member "leaves" (review V3 item 4): the all-dead end, mid-flight.
				// The death's own wait is dropped first, so the leave has to start it.
				Vitals->ServerApplyHit(1000.0f, FName(TEXT("Debug")));
				Check(Vitals->GetVitalState() == EVitalState::Dead && Loss->Describe().Contains(TEXT("crew lost in")),
					FString::Printf(TEXT("V3: solo death 4: the all-dead end pending (%s)"), *Loss->Describe()));
				Loss->TestCancelCrewLostWait();
				if (UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(W))
				{
					V4CrateEstimate = Delivery->EstimateUndeliveredFees();
				}
				Loss->ServerNoteLeave(TEXT("TestLeaverKey"), TEXT("Kit"));
				Check(Loss->IsCrewLostWaitPending() && Records->GetLastLeaverName() == TEXT("Kit"),
					FString::Printf(TEXT("V3: the last living leaver starts the all-dead wait (%s)"), *Loss->Describe()));
				Loss->TestFlushPending();
				TArray<AActor*> List;
				Spectate->BuildWatchList(List);
				Check(!PC->GetPawn() && Spectate->IsSpectating() && PS->IsCrewDead() && Spectate->GetRemains() == V3Body.Get() && List.Contains(V3Body.Get()),
					FString::Printf(TEXT("V3: spectating with no pawn, remains in the list (%d entries), watching %s"), List.Num(), *Spectate->DescribeWatchTarget()));
				Check(Spectate->GetWatchTarget() != nullptr && (List.Num() < 2 || Spectate->GetWatchTarget() != V3Body.Get()),
					FString::Printf(TEXT("V3: the first view is a ship camera when nobody is alive (%s)"), *Spectate->DescribeWatchTarget()));
				const AActor* Before = Spectate->GetWatchTarget();
				Spectate->ServerStepWatch(1);
				Check(List.Num() < 2 || Spectate->GetWatchTarget() != Before, FString::Printf(TEXT("V3: step next: %s"), *Spectate->DescribeWatchTarget()));
				Spectate->ServerStepWatch(-1);
				Check(Spectate->GetWatchTarget() == Before, TEXT("V3: step back returns"));
				Check(!Spectate->ServerDoHecklePing(), TEXT("V3: no heckle ping without a crewmate to watch"));
				// Review V3 item 3: no ServerRestartPlayer out of spectating
				Check(!GameMode->PlayerCanRestart(PC) && !PC->bPlayerIsWaiting, TEXT("V3: a spectator cannot restart (PlayerCanRestart false, not waiting)"));
				Check(Director->IsCrewLost() && Director->GetCurrentPhase() == EMissionPhase::Payout
					&& Director->GetPhaseState().CrewLostWhere == static_cast<uint8>(ECrewLostWhere::Towed) && Damage && Damage->IsTowed(),
					FString::Printf(TEXT("V3: CREW LOST in flight: Payout, towed (phase %s, where %d)"),
						*UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString(), Director->GetPhaseState().CrewLostWhere));
				return 2.0f;
			}
			if (Step == 3)
			{
				const UPayoutComponent* Payout = UPayoutComponent::Get(W);
				const FRunSummary* Summary = Payout ? &Payout->GetRunSummary() : nullptr;
				FString CrewLine;
				TArray<FString> DeathLines;
				Records->BuildResultsLines(CrewLine, DeathLines);
				Check(Summary && Summary->bBuilt && Summary->bCrewLost && Summary->bTowed && Summary->Rating == ECrewRating::SeeMe,
					TEXT("V3: results: built, TOTAL LOSS, TOWED, SEE ME"));
				// Deaths: the two Lone Crew Policy ones (each listed), the revived one, the last one; then the last leaver's line
				Check(Summary && Summary->CrewLine == TEXT("Crew: 0 of 2 reported for duty") && Summary->CrewDeathLines.Num() == 5
					&& Summary->CrewDeathLines[0].Contains(TEXT("Lone Crew Policy")) && Summary->CrewDeathLines[1].Contains(TEXT("Lone Crew Policy"))
					&& Summary->CrewDeathLines[2].Contains(TEXT("Revived.")) && Summary->CrewDeathLines[3].Contains(TEXT("deleted by management"))
					&& Summary->CrewDeathLines[3].Contains(TEXT("Body"))
					&& Summary->CrewDeathLines[4] == TEXT("Kit: the last one out didn't turn off the lights."),
					FString::Printf(TEXT("V3: CREW row \"%s\" | %s"), Summary ? *Summary->CrewLine : TEXT(""),
						Summary ? *FString::Join(Summary->CrewDeathLines, TEXT(" | ")) : TEXT("")));
				Check(Summary && Summary->CrewLine == CrewLine && Summary->CrewDeathLines == DeathLines, TEXT("V3: the CREW row builds the same text again"));
				// V4: the TOTAL LOSS bill: the death lines (Lone Crew Policy 500 each use; the revived and the last death 250 each, plus
				// 150 where the body was not recovered; the last leaver 250 + 150), no bonus, no hazard pay, no emergency top-up
				if (Summary)
				{
					int32 LoneLines = 0, LoneAmount = 0, DeathFeeLines = 0, BodyLines = 0, TopUps = 0;
					bool bKitBody = false;
					FString FeeDump;
					for (const FRunMoneyLine& Fee : Summary->Fees)
					{
						const FString Reason = Fee.Reason.ToString();
						FeeDump += FString::Printf(TEXT("%s %d | "), *Reason, Fee.Amount);
						if (Reason.StartsWith(TEXT("Gibby's Lone Crew Policy: ")))
						{
							++LoneLines;
							LoneAmount += Fee.Amount;
						}
						DeathFeeLines += Reason.StartsWith(TEXT("Crew replacement and paperwork: ")) && Fee.Amount == 250 ? 1 : 0;
						BodyLines += Reason.StartsWith(TEXT("Body not recovered: ")) && Fee.Amount == 150 ? 1 : 0;
						bKitBody |= Reason == TEXT("Body not recovered: Kit");
						TopUps += Reason.Contains(TEXT("Emergency top-up")) ? 1 : 0;
						if (Reason.StartsWith(TEXT("Gibby's")) || Reason.StartsWith(TEXT("Crew replacement")) || Reason.StartsWith(TEXT("Body not")))
						{
							Check(Fee.Category == EMissionFeeCategory::AirlockRecovery, FString::Printf(TEXT("V4: \"%s\" is under Accidents and recovery"), *Reason));
						}
					}
					Check(LoneLines == 2 && LoneAmount == 1000, FString::Printf(TEXT("V4: two Lone Crew Policy lines of 500 (%d lines, %d)"), LoneLines, LoneAmount));
					Check(DeathFeeLines == 3 && BodyLines >= 1 && bKitBody, FString::Printf(TEXT("V4: death lines 3 (%d), body lines %d, the last leaver's body line %d"),
						DeathFeeLines, BodyLines, bKitBody ? 1 : 0));
					Check(Summary->Bonuses.Num() == 0 && Summary->BonusTotal == 0 && Summary->HazardPay == 0 && TopUps == 0 && Summary->GrossPay == 0,
						FString::Printf(TEXT("V4: TOTAL LOSS pays nothing: bonuses %d, hazard %d, gross %d, top-ups %d"), Summary->Bonuses.Num(), Summary->HazardPay,
							Summary->GrossPay, TopUps));
					Check(UMissionDirectorComponent::GetFeeCategoryDisplayName(EMissionFeeCategory::AirlockRecovery).ToString() == TEXT("Accidents and recovery"),
						TEXT("V4: the category reads Accidents and recovery"));
					UE_LOG(LogVitals, Display, TEXT("VITALSTEST info: V4 fees: %s"), *FeeDump);
					// V4 review 1: the crate estimate before the end is what the jump to Payout billed
					int32 UndeliveredBilled = 0;
					for (const FMissionFeeEntry& Entry : Director->GetFeeLedger())
					{
						UndeliveredBilled += Entry.Reason.ToString().StartsWith(TEXT("Undelivered: ")) ? Entry.Amount : 0;
					}
					Check(V4CrateEstimate > 0 && UndeliveredBilled == V4CrateEstimate,
						FString::Printf(TEXT("V4: the crate estimate %d is what the TOTAL LOSS billed (%d)"), V4CrateEstimate, UndeliveredBilled));
				}
				// Review V3 nit: the name whenever the id misses (a rejoin with another id)
				const FCrewDeathRecord& LastDeath = Records->GetDeaths().Last();
				Check(Records->IsDeadThisMission(TEXT("some-other-net-id"), LastDeath.Name) && !Records->IsDeadThisMission(TEXT("some-other-net-id"), TEXT("Nobody Here")),
					FString::Printf(TEXT("V3: dead-list lookup falls back to the name (%s)"), *LastDeath.Name));
				// Review V3 item 4: a join during the all-dead end's Payout spectates (the host stands in for the joiner)
				Check(Loss->ServerHandleJoin(PC) && !PC->GetPawn() && Spectate->IsSpectating() && !GameMode->PlayerCanRestart(PC),
					TEXT("V3: a join during the all-dead end's Payout spectates"));
				FCrewDeathRecord Nap;
				Nap.Name = TEXT("Zib");
				Nap.bLeftWhileDown = true;
				Nap.MissionSeconds = 252.0;
				Check(UCrewVitalsRecords::BuildDeathLine(Nap) == TEXT("Zib: left mid-nap. Presumed deceased. 4:12 into the flight. Body not recovered."),
					FString::Printf(TEXT("V3: left-while-down line \"%s\""), *UCrewVitalsRecords::BuildDeathLine(Nap)));
				// The riskiest join: MissionStart after an all-dead Payout in mid-flight
				Check(GameMode->StartMission(EMissionRunType::Cargo), TEXT("V3: MissionStart after the all-dead Payout"));
				return 2.0f;
			}
			if (Step == 4)
			{
				Check(PC->GetPawn() == V3Body.Get() && !Spectate->IsSpectating() && !PS->IsCrewDead() && Vitals->GetVitalState() == EVitalState::Fine
					&& !TTMCrewBody::IsLimp(Cast<ACharacter>(V3Body.Get())),
					FString::Printf(TEXT("V3: MissionStart: back in the own body, Fine, not limp (%s)"), *Vitals->DescribeForDebug()));
				Check(!Director->IsCrewLost() && Director->GetCurrentPhase() != EMissionPhase::Payout && Records->GetDeaths().Num() == 0 && !Records->IsLoneCrewPolicyUsed(),
					FString::Printf(TEXT("V3: MissionStart: crew lost, records and policy cleared (phase %s)"),
						*UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString()));
				// [Jake, 25 Dec 2026] a new mission: all three lives back, the abandoned bill's 1,400 with no death yet
				Check(Records->GetLoneCrewPolicyUses() == 0 && Loss->GetLoneCrewLivesLeft() == 3,
					FString::Printf(TEXT("V3: MissionStart: policy uses 0, lives left %d of 3"), Loss->GetLoneCrewLivesLeft()));
				V4ExpectSoloLivingBill(W, 0, 1400);
				Check(!ULaunchSequenceComponent::IsShipInFlight(W) && !Launch->HasLiftedOff() && Launch->GetExterior() == EShipExterior::HomeDock,
					FString::Printf(TEXT("V3: MissionStart: the ship is home (exterior %d)"), static_cast<int32>(Launch->GetExterior())));
				Check(Nav->GetNavMode() == EShipNavMode::Parked && FMath::IsNearlyZero(Nav->GetRouteDistanceM(), 1.0f),
					FString::Printf(TEXT("V3: MissionStart: the nav is parked at home (mode %d, distance %.1f m)"), static_cast<int32>(Nav->GetNavMode()),
						Nav->GetRouteDistanceM()));
				Check(Damage && !Damage->IsTowed(), TEXT("V3: MissionStart: not towed"));

				// V4: no flight in progress at home
				Check(!UCompanyComponent::BuildPendingFlight(W).bValid, TEXT("V4: no abandoned-flight bill in Boarding"));
				// V4: the pending record survives a save round trip (in memory: the real slots are left alone)
				{
					UTTMCompanySave* Save = NewObject<UTTMCompanySave>();
					Save->Company.CompanyName = TEXT("Test Co");
					Save->Company.Bank = 1000;
					Save->Company.PendingFlight.bValid = true;
					Save->Company.PendingFlight.Amount = 7100;
					Save->Company.PendingFlight.ContractName = TEXT("Depot Run 001");
					Save->Company.PendingFlight.CrewNames = { TEXT("Zib"), TEXT("Kit") };
					Save->Company.PendingFlight.RunType = EMissionRunType::Mixed;
					TArray<uint8> Bytes;
					const bool bSaved = UGameplayStatics::SaveGameToMemory(Save, Bytes);
					const UTTMCompanySave* Loaded = Cast<UTTMCompanySave>(UGameplayStatics::LoadGameFromMemory(Bytes));
					const FCompanyPendingFlight* P = Loaded ? &Loaded->Company.PendingFlight : nullptr;
					Check(bSaved && Loaded && Loaded->SaveVersion == 2 && P->bValid && P->Amount == 7100 && P->ContractName == TEXT("Depot Run 001")
						&& P->CrewNames.Num() == 2 && P->CrewNames[1] == TEXT("Kit") && P->RunType == EMissionRunType::Mixed,
						FString::Printf(TEXT("V4: the pending flight survives a save round trip (%d bytes, version %d)"), Bytes.Num(), Loaded ? Loaded->SaveVersion : -1));
					// On load it is applied as the statement: 1,000 - 7,100 is below the floor (2 crew: -2,250); cleared after
					FCompanyData Data = Loaded ? Loaded->Company : Save->Company;
					const FCompanyTuning CompanyTuning;
					const FCompanyRunLedger Ledger = UCompanyComponent::ApplyAbandonedFlight(Data, CompanyTuning);
					Check(Ledger.bValid && Ledger.Net == -7100 && Data.Bank == CompanyTuning.DebtFloor && Ledger.WrittenOff > 0 && !Data.PendingFlight.bValid,
						FString::Printf(TEXT("V4: the abandoned flight on load: net %d, closing %d (floor %d), written off %d, cleared %d"), Ledger.Net, Data.Bank,
							CompanyTuning.DebtFloor, Ledger.WrittenOff, Data.PendingFlight.bValid ? 0 : 1));
					Check(!UCompanyComponent::ApplyAbandonedFlight(Data, CompanyTuning).bValid && Data.Bank == CompanyTuning.DebtFloor,
						TEXT("V4: applied once (nothing left on the second load)"));
				}

				// V4: a body reeled in after a blowout earns no rescue bonus. Blown out (Event), dies outside (the first solo
				// death of this mission: the Lone Crew Policy is pending), then back inside before the policy runs
				UInFlightEventComponent* Events = UInFlightEventComponent::Get(W);
				UOutsideStateComponent* Outside = UOutsideStateComponent::Get(V3Body.Get());
				ACharacter* BodyChar = Cast<ACharacter>(V3Body.Get());
				if (Events && Outside && BodyChar)
				{
					TArray<FString> Lines;
					Events->RunDebugCommand(PC, TEXT("CrewEject"), TEXT("me Event"), Lines);
					Check(Outside->IsAdrift() && Outside->GetCause() == EOutsideCause::Event,
						FString::Printf(TEXT("V4: blown out (Event): adrift %d (%s)"), Outside->IsAdrift() ? 1 : 0, Lines.Num() > 0 ? *Lines[0] : TEXT("")));
					Vitals->ServerApplyHit(1000.0f, FName(TEXT("Debug")));
					TTMEvaPhysicsBridge::ExitToWalking(BodyChar);
					UCrewVitalsComponent::ServerMoveToCrewQuarters(BodyChar);
					Outside->ServerNotifyReturned();
					const UOutsideStateRecords* OutsideRecords = UOutsideStateRecords::Get(W);
					const FOutsideRunRecord* Last = (OutsideRecords && OutsideRecords->GetRunRecords().Num() > 0) ? &OutsideRecords->GetRunRecords().Last() : nullptr;
					Check(Vitals->GetVitalState() == EVitalState::Dead && Last && Last->Outcome == EOutsideRunOutcome::Rescued && Last->RescueBonus == 0,
						FString::Printf(TEXT("V4: a body hauled in: rescued %d, bonus %d (dead %d, inside %d)"),
							Last && Last->Outcome == EOutsideRunOutcome::Rescued ? 1 : 0, Last ? Last->RescueBonus : -1,
							Vitals->GetVitalState() == EVitalState::Dead ? 1 : 0, Outside->IsOutside() ? 0 : 1));
					Loss->TestFlushPending();
				}
				else
				{
					Check(false, TEXT("V4: pieces for the body rescue (events, outside state)"));
				}
				return 0.5f;
			}
			if (Step == 5)
			{
				// V4: a TOTAL LOSS on the pad (the debug CrewLostNow): no emergency top-up, everything not delivered returned
				// to sender (the crates through the skipped unload, the returned-to-sender pass run once)
				Check(Loss->ServerBeginCrewLost(TEXT("ttm.VitalsTest pad")), TEXT("V4: CrewLostNow on the pad"));
				Check(Director->IsCrewLost() && Director->GetPhaseState().CrewLostWhere == static_cast<uint8>(ECrewLostWhere::Pad)
					&& Director->GetCurrentPhase() == EMissionPhase::Payout,
					FString::Printf(TEXT("V4: pad TOTAL LOSS: Payout, where %d"), Director->GetPhaseState().CrewLostWhere));
				UDockingControlComponent* Docking = UDockingControlComponent::Get(W);
				Check(Docking && Docking->ServerBillReturnedToSender(FText::FromString(TEXT("test"))) == 0 && Docking->EstimateReturnedToSender() == 0,
					TEXT("V4: returned to sender already billed on the pad (once a mission)"));
				return 2.0f;
			}
			if (Step == 6)
			{
				const UPayoutComponent* Payout = UPayoutComponent::Get(W);
				const FRunSummary* Summary = Payout ? &Payout->GetRunSummary() : nullptr;
				int32 TopUps = 0, Undelivered = 0, Lone = 0;
				FString PadLedger;
				for (const FMissionFeeEntry& Entry : Director->GetFeeLedger())
				{
					const FString Reason = Entry.Reason.ToString();
					TopUps += Reason.Contains(TEXT("Emergency top-up")) ? 1 : 0;
					// Crates left on the dock are forfeited, crates aboard undelivered ("returned to sender"), bags returned to sender
					Undelivered += Reason.Contains(TEXT("returned to sender")) || Reason.Contains(TEXT("Returned to sender"))
						|| Reason.StartsWith(TEXT("Forfeited cargo")) ? 1 : 0;
					PadLedger += FString::Printf(TEXT("%s %d | "), *Reason, Entry.Amount);
				}
				if (Summary)
				{
					for (const FRunMoneyLine& Fee : Summary->Fees)
					{
						Lone += Fee.Reason.ToString().StartsWith(TEXT("Gibby's Lone Crew Policy: ")) && Fee.Amount == 500 ? 1 : 0;
					}
				}
				Check(Summary && Summary->bBuilt && Summary->bCrewLost && TopUps == 0 && Summary->Bonuses.Num() == 0 && Summary->Rating == ECrewRating::SeeMe,
					FString::Printf(TEXT("V4: pad TOTAL LOSS results: no top-up (%d), no bonus (%d), SEE ME"), TopUps, Summary ? Summary->Bonuses.Num() : -1));
				Check(Summary && (Summary->Crates.Num() == 0 || Undelivered > 0),
					FString::Printf(TEXT("V4: pad: %d crates on the manifest, %d not-delivered lines (%s)"), Summary ? Summary->Crates.Num() : -1, Undelivered, *PadLedger));
				Check(Lone == 1, FString::Printf(TEXT("V4: the body's Lone Crew Policy line (500) is on this run (%d)"), Lone));
				// V4 review 4: a blacked-out last leaver (left mid-nap: a still-dead record) is billed once, not again as the
				// last one out; the left player's record is in the abandoned bill's crew lines (review 3)
				{
					FCrewDeathRecord Nap;
					Nap.NetId = TEXT("NapTestKey");
					Nap.Name = TEXT("Nap Test");
					Nap.bLeftWhileDown = true;
					Records->AddDeath(Nap);
					Records->NoteLastLeaver(TEXT("NapTestKey"), TEXT("Nap Test"));
					TArray<FRunMoneyLine> NapLines;
					UPayoutComponent::BuildCrewFeeLines(W, FPayoutTuning(), NapLines);
					int32 NapLineCount = 0, NapAmount = 0;
					for (const FRunMoneyLine& Line : NapLines)
					{
						if (Line.Reason.ToString().EndsWith(TEXT(": Nap Test")))
						{
							++NapLineCount;
							NapAmount += Line.Amount;
						}
					}
					Check(Records->GetLastLeaverName().IsEmpty() && NapLineCount == 2 && NapAmount == 400,
						FString::Printf(TEXT("V4: a blacked-out last leaver is billed once: last leaver \"%s\", %d line(s), %d"),
							*Records->GetLastLeaverName(), NapLineCount, NapAmount));
				}
				Check(GameMode->StartMission(EMissionRunType::Cargo), TEXT("V4: MissionStart after the pad TOTAL LOSS"));
				if (const UCompanyComponent* EndCompany = UCompanyComponent::Get(W))
				{
					Check(!EndCompany->GetNetState().Company.PendingFlight.bValid, TEXT("V4: the test leaves no abandoned-flight record in the company save"));
				}
				UCrewVitalsComponent::SetGodMode(W, false);
				return -1.0f;
			}
			return -1.0f;
		}

		/** Stage 17 V2.7: a held canister on a blacked-out second crew body, through the use calls the controller makes. */
		void RunCanisterUsePath(ACharacter* Character, APlayerController* PC, UWorld* W)
		{
			const FVector Front = Character->GetActorLocation() + Character->GetActorForwardVector() * 120.0f;
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			ACharacter* Body = W->SpawnActor<ACharacter>(Character->GetClass(), Front, Character->GetActorRotation(), SpawnParams);
			UCrewVitalsComponent* BodyVitals = UCrewVitalsComponent::Get(Body);
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AAirCanisterTool* Canister = W->SpawnActor<AAirCanisterTool>(AAirCanisterTool::StaticClass(),
				Character->GetActorLocation() + Character->GetActorForwardVector() * 60.0f + FVector(0.0f, 0.0f, 40.0f), FRotator::ZeroRotator, SpawnParams);
			UGrabberComponent* Grabber = Character->FindComponentByClass<UGrabberComponent>();
			UGrabbableComponent* Grabbable = Canister ? Canister->FindComponentByClass<UGrabbableComponent>() : nullptr;
			if (Grabber && Grabber->IsHolding())
			{
				Grabber->ForceRelease(EGrabReleaseReason::Dropped);
			}
			const bool bHeld = Grabber && Grabbable && Grabber->ServerGiveToHands(Grabbable);
			Check(BodyVitals && Canister && bHeld && AAirCanisterTool::GetHeldCanister(Character) == Canister,
				FString::Printf(TEXT("V2 canister: second body %s, canister %s, in the host's hands %d"), *GetNameSafe(Body), *GetNameSafe(Canister), bHeld ? 1 : 0));
			if (!BodyVitals || !Canister || !bHeld)
			{
				if (Body) { Body->Destroy(); }
				if (Canister) { Canister->Destroy(); }
				return;
			}
			BodyVitals->SetComponentTickEnabled(false);
			const FTTMAirReading Vented = MakeReading(ETTMAirSpace::Hold, ETTMAirCondition::Vented);
			BodyVitals->TestSetAirOverride(&Vented);
			BodyVitals->ServerSetVital(TEXT("Air"), 0.0f);
			BodyVitals->ServerBlackOut(ECrewDeathCause::Air, TEXT("ttm.VitalsTest canister"));

			// Aimed at nobody: refused at the start
			AAirCanisterTool::TestAimOverride() = nullptr;
			const FRotator Away = (Character->GetActorLocation() - Front).Rotation();
			PC->SetControlRotation(Away);
			if (PC->PlayerCameraManager)
			{
				PC->PlayerCameraManager->UpdateCamera(0.0f);
			}
			FText Refusal;
			const bool bStartAway = Canister->CanStartUse(PC, Refusal);
			Check(!bStartAway && Refusal.ToString() == TEXT("Aim at a blacked-out crewmate."),
				FString::Printf(TEXT("V2 canister aimed away: refused \"%s\""), *Refusal.ToString()));

			// The use path (aim forced: a headless camera is not the point here)
			AAirCanisterTool::TestAimOverride() = Body;
			Refusal = FText::GetEmpty();
			// The controller's order: CanStartUse, OnUseStarted (sets the target), then CanContinueUse every tick
			const bool bStart = Canister->CanStartUse(PC, Refusal);
			if (bStart)
			{
				Canister->OnUseStarted(PC);
			}
			Check(bStart && Canister->CanContinueUse(PC), FString::Printf(TEXT("V2 canister: use starts on the blacked-out body (%s)"), *Refusal.ToString()));
			Canister->OnUseStopped(PC, true);
			Canister->OnUseCompleted(PC);
			FCrewVitalsView View;
			BodyVitals->GetView(View);
			Check(View.Air >= BodyVitals->Tuning.CanisterFloor && View.Warmth >= BodyVitals->Tuning.CanisterFloor && Canister->IsEmpty(),
				FString::Printf(TEXT("V2 canister: completed: Air %.0f Warmth %.0f, canister empty %d"), View.Air, View.Warmth, Canister->IsEmpty() ? 1 : 0));
			BodyVitals->TestStep(0.1f);
			Check(BodyVitals->GetVitalState() != EVitalState::BlackedOut && BodyVitals->GetWakePhase() == ECrewWakePhase::Waking,
				FString::Printf(TEXT("V2 canister: the body wakes (%s)"), *BodyVitals->DescribeForDebug()));
			// An empty canister refuses
			BodyVitals->ServerBlackOut(ECrewDeathCause::Air, TEXT("ttm.VitalsTest canister again"));
			Refusal = FText::GetEmpty();
			Check(!Canister->CanStartUse(PC, Refusal) && Refusal.ToString().StartsWith(TEXT("The canister is empty")),
				FString::Printf(TEXT("V2 canister empty: refused \"%s\""), *Refusal.ToString()));

			AAirCanisterTool::TestAimOverride() = nullptr;
			Grabber->ForceRelease(EGrabReleaseReason::Dropped);
			BodyVitals->ServerRevive(TEXT("ttm.VitalsTest canister end"));
			Canister->Destroy();
			Body->Destroy();
		}

		/** Stage 17 V2 on the (unsuited, inside) host pawn, drains forced on, stepped by hand. */
		void RunV2Checks(UCrewVitalsComponent* Vitals, ACharacter* Character, APlayerController* PC, UWorld* W)
		{
			const FCrewVitalsTuning& T = Vitals->Tuning;
			const FTTMAirReading Good = MakeReading(ETTMAirSpace::Fore, ETTMAirCondition::Good);
			const FTTMAirReading Vented = MakeReading(ETTMAirSpace::Hold, ETTMAirCondition::Vented);
			UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(W);
			Check(Records != nullptr, TEXT("V2: UCrewVitalsRecords subsystem"));
			if (Records)
			{
				Records->NoteMissionStart(W->GetTimeSeconds() - 1.0);
			}
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			Check(Director && Director->OnMissionStarting.IsBound(), TEXT("V2: OnMissionStarting bound (the return to normal runs first)"));
			UCrewVitalsComponent::TestForceDrains() = true;

			// Blackout: Air 0 in a vented hold
			Vitals->TestSetAirOverride(&Vented);
			Vitals->ServerResetToFull(TEXT("ttm.VitalsTest V2"));
			Vitals->ServerSetVital(TEXT("Air"), 0.05f);
			Vitals->TestStep(0.1f);
			Check(Vitals->GetVitalState() == EVitalState::BlackedOut && FMath::IsNearlyEqual(Vitals->TestGetBlackoutLeft(), T.BlackoutSeconds, 0.15f),
				FString::Printf(TEXT("V2: Air 0, vented hold: BLACKED OUT, clock %.1f s"), Vitals->TestGetBlackoutLeft()));
			Check(TTMCrewBody::IsLimp(Character), FString::Printf(TEXT("V2: limp (body %s)"), TTMCrewBody::BodyStateName(TTMCrewBody::GetBodyState(Character))));
			FString What;
			Check(!Vitals->IsRescueInProgress(&What), FString::Printf(TEXT("V2: no rescue in progress (%s)"), *What));
			StepSeconds(Vitals, 5.0f);
			Check(FMath::IsNearlyEqual(Vitals->TestGetBlackoutLeft(), T.BlackoutSeconds - 5.0f, 0.25f) && Vitals->GetVitalState() == EVitalState::BlackedOut,
				FString::Printf(TEXT("V2: 5 s later the clock reads %.1f s"), Vitals->TestGetBlackoutLeft()));
			Check(Vitals->BuildDownLabel().Contains(TEXT("is blacked out (0:")) && Vitals->BuildPilotTag().StartsWith(TEXT(", BLACKED OUT 0:")),
				FString::Printf(TEXT("V2: label \"%s\", pilot tag \"%s\""), *Vitals->BuildDownLabel(), *Vitals->BuildPilotTag()));

			// The canister: Air and Warmth to 50, a wake (Waking 2 s, Woozy 3 s at x0.5)
			Check(Vitals->ServerGiveCanister(nullptr) && ViewOf(Vitals).Air >= T.CanisterFloor, TEXT("V2: canister: Air to 50"));
			Vitals->TestStep(0.1f);
			Check(Vitals->GetVitalState() != EVitalState::BlackedOut && Vitals->GetWakePhase() == ECrewWakePhase::Waking
				&& TTMCrewBody::GetBodyState(Character) == TTMCrewBody::EBodyState::Waking,
				FString::Printf(TEXT("V2: woke: phase %d, body %s"), static_cast<int32>(Vitals->GetWakePhase()), TTMCrewBody::BodyStateName(TTMCrewBody::GetBodyState(Character))));
			// The floor: waking in a vented hold, Air can't reach 0 again
			Vitals->ServerSetVital(TEXT("Air"), 0.0f);
			StepSeconds(Vitals, 1.0f);
			Check(ViewOf(Vitals).Air >= T.WakeFloor - 0.01f && !Vitals->IsDown(), FString::Printf(TEXT("V2: waking: Air held at %.2f, not down"), ViewOf(Vitals).Air));
			StepSeconds(Vitals, T.WakeStandSeconds);
			FString Row;
			bool bRed = false;
			bool bDim = false;
			const bool bRow = VitalsTestRowNoLives(Character, false, Row, bRed, bDim);
			Check(Vitals->GetWakePhase() == ECrewWakePhase::Woozy && FMath::IsNearlyEqual(TTMCrewBody::GetWoozyFactor(Character), T.WoozySpeedMultiplier, 0.02f)
				&& !TTMCrewBody::IsInputLocked(Character), FString::Printf(TEXT("V2: woozy, factor %.2f"), TTMCrewBody::GetWoozyFactor(Character)));
			Check(bRow && Row.StartsWith(TEXT("WOOZY")), FString::Printf(TEXT("V2: row \"%s\""), *Row));
			StepSeconds(Vitals, T.WoozySeconds + 0.2f);
			Check(Vitals->GetWakePhase() == ECrewWakePhase::None && TTMCrewBody::GetWoozyFactor(Character) >= 0.99f,
				TEXT("V2: woozy over, factor 1"));

			// Out again: Air 0 after the floor is gone, then the clock runs out: dead (Air), a record, values frozen
			StepSeconds(Vitals, 2.0f);
			Check(Vitals->GetVitalState() == EVitalState::BlackedOut, FString::Printf(TEXT("V2: no floor after woozy: blacked out again (%s)"), *Vitals->DescribeForDebug()));
			const int32 DeathsBefore = Records ? Records->GetDeaths().Num() : 0;
			StepSeconds(Vitals, T.BlackoutSeconds + 0.3f);
			Check(Vitals->GetVitalState() == EVitalState::Dead && Vitals->GetPublicNet().DeathCause == ECrewDeathCause::Air,
				FString::Printf(TEXT("V2: the clock ran out: %s"), *Vitals->DescribeForDebug()));
			Check(Records && Records->GetDeaths().Num() == DeathsBefore + 1 && Records->GetDeaths().Last().Cause == ECrewDeathCause::Air,
				FString::Printf(TEXT("V2: death record (%s)"), Records ? *Records->Describe() : TEXT("none")));
			Check(Vitals->BuildDownLabel().EndsWith(TEXT("(deceased)")) && Vitals->BuildPilotTag() == TEXT(", DECEASED") && TTMCrewBody::IsLimp(Character),
				FString::Printf(TEXT("V2: \"%s\", limp"), *Vitals->BuildDownLabel()));
			Vitals->TestSetAirOverride(&Good);
			const float DeadWarmth = ViewOf(Vitals).Warmth;
			StepSeconds(Vitals, 2.0f);
			Check(FMath::IsNearlyEqual(ViewOf(Vitals).Warmth, DeadWarmth, 0.01f) && Vitals->GetVitalState() == EVitalState::Dead,
				TEXT("V2: dead: good air does nothing (values frozen)"));
			Check(Vitals->ServerRevive(TEXT("ttm.VitalsTest")) && Vitals->GetVitalState() == EVitalState::Fine && ViewOf(Vitals).Air >= 100.0f
				&& !TTMCrewBody::IsInputLocked(Character) && Vitals->GetWakePhase() == ECrewWakePhase::None,
				TEXT("V2: Revive: Fine, full, up at once"));

			// Kill: Health 0 from Fine kills at once (cause Debug)
			TArray<FString> Lines;
			UCrewVitalsComponent::RunDebugCommand(PC, TEXT("Kill"), TEXT(""), Lines);
			Check(Vitals->GetVitalState() == EVitalState::Dead && Vitals->GetPublicNet().DeathCause == ECrewDeathCause::Debug,
				FString::Printf(TEXT("V2: Kill: %s"), Lines.Num() > 0 ? *Lines[0] : TEXT("")));
			// MissionStart: back to normal and the records cleared
			if (Records)
			{
				Records->NoteMissionStart(W->GetTimeSeconds());
			}
			Vitals->ServerResetToFull(TEXT("ttm.VitalsTest MissionStart"), true);
			Check(Vitals->GetVitalState() == EVitalState::Fine && !TTMCrewBody::IsInputLocked(Character) && Records && Records->GetDeaths().Num() == 0,
				TEXT("V2: MissionStart: up, full, records cleared"));

			// The drain gate turning off wakes a blackout (Air and Warmth to 25)
			Lines.Reset();
			UCrewVitalsComponent::RunDebugCommand(PC, TEXT("Blackout"), TEXT(""), Lines);
			Check(Vitals->GetVitalState() == EVitalState::BlackedOut, FString::Printf(TEXT("V2: Blackout command: %s"), Lines.Num() > 0 ? *Lines[0] : TEXT("")));
			UCrewVitalsComponent::TestForceDrains() = false;
			Vitals->TestSetAirOverride(&Vented);
			Vitals->TestStep(0.1f);
			Check(UCrewVitalsComponent::AreDrainsOn(W) || (Vitals->GetVitalState() != EVitalState::BlackedOut && ViewOf(Vitals).Air >= T.GateWakeFloor - 0.01f),
				FString::Printf(TEXT("V2: drains off: woke (%s)"), *Vitals->DescribeForDebug()));
			UCrewVitalsComponent::TestForceDrains() = true;

			// The canister as a tool
			FShipRepairTuning RepairTuning;
			ERepairToolKind Parsed = ERepairToolKind::Wrench;
			Check(RepairTuning.GetLostValue(ERepairToolKind::AirCanister) == 50 && ShipRepair::ParseToolId(TEXT("AirCanister"), Parsed)
				&& Parsed == ERepairToolKind::AirCanister, TEXT("V2: AirCanister tool kind, lost value 50"));

			Vitals->ServerResetToFull(TEXT("ttm.VitalsTest V2 end"), false);
			Vitals->TestSetAirOverride(&Good);
			Vitals->TestStep(0.1f);

			// The canister's whole use path, in the controller's order (StartUse, Stopped(true), Completed), on a second
			// crew body blacked out in front of the (now normal) host
			RunCanisterUsePath(Character, PC, W);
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
			// V2: at 0 with drains on, a blackout (the row hides for the dark screen)
			Check(ViewOf(Vitals).Air == 0.0f && Vitals->GetVitalState() == EVitalState::BlackedOut,
				FString::Printf(TEXT("Air 0 (%.2f): BLACKED OUT"), ViewOf(Vitals).Air));
			FString Row;
			bool bRed = false;
			bool bDim = false;
			const bool bRow = VitalsTestRowNoLives(Character, false, Row, bRed, bDim);
			Check(!bRow, FString::Printf(TEXT("blacked out: no row (\"%s\")"), *Row));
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
				VitalsTestRowNoLives(Character, false, Row, bRed, bDim);
				Check(Row.StartsWith(TEXT("AIR 3:")) && Row.Contains(TEXT("|  hold vented")) && !bDim,
					FString::Printf(TEXT("row feeding: \"%s\""), *Row));
			}
			// Good air: the tank is not used, the row is dim, the seated pilot doesn't see it
			Vitals->TestSetAirOverride(&Good);
			{
				const float TankBefore = ViewOf(Vitals).SuitTank;
				StepSeconds(Vitals, 2.0f);
				Check(FMath::IsNearlyEqual(ViewOf(Vitals).SuitTank, TankBefore, 0.01f), TEXT("suited, good air: tank unused"));
				const bool bShown = VitalsTestRowNoLives(Character, false, Row, bRed, bDim);
				FString PilotRow;
				bool bPilotRed = false;
				bool bPilotDim = false;
				const bool bPilotShown = VitalsTestRowNoLives(Character, true, PilotRow, bPilotRed, bPilotDim);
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
				VitalsTestRowNoLives(Character, false, Row, bRed, bDim);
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
				const bool bShown = VitalsTestRowNoLives(Character, false, Row, bRed, bDim);
				Check(bShown && Row.StartsWith(TEXT("AIR 4")) && !Row.Contains(TEXT(":")) && !bDim && Vitals->GetVitalState() == EVitalState::Fine,
					FString::Printf(TEXT("tank empty in good air, refilling: \"%s\", state %d"), *Row, static_cast<int32>(Vitals->GetVitalState())));
				StepSeconds(Vitals, 4.0f);
				FString FullRow;
				const bool bFullShown = VitalsTestRowNoLives(Character, false, FullRow, bRed, bDim);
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

			// ---- Stage 17 V2: blackout, revive, death ----
			RunV2Checks(Vitals, Character, PC, W);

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
			if (Vitals->IsDown())
			{
				Vitals->ServerRevive(TEXT("ttm.VitalsTest end"));
			}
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
