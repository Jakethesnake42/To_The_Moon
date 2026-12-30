// Copyright Epic Games, Inc. All Rights Reserved.

// Headless spacewalk exposure test (not in Shipping), gameplay-coder: ttm.EvaExposureTest [quit]
// (Tools/Tests/eva/eva_exposure_headless.sh), solo on a listen host. UEvaSpaceExposureSubsystem (EVA/EvaSpaceExposure.h):
//   - outside on the ground: off;
//   - in space, EvaOut: on (weight 1, the gunner's EV), one exposure modifier on the camera;
//   - EvaIn (back in the hold, a few metres: as through the door): blended out over BlendSeconds, no snap;
//   - out again, Blackout: off at once (down); Revive, EvaIn;
//   - out again, MissionStart (a restart): off at once; launch again;
//   - out again, Kill: off at once (a dead pawn); Revive;
//   - out again, servertravel: the new world starts with none.
// The company runs in the test sandbox (nothing saved). One "EVAEXPTEST PASS|FAIL" line; EVAEXPTEST ok / BAD per check.

#if !UE_BUILD_SHIPPING

#include "EVA/EvaSpaceExposure.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Flight/PillboxExposureModifier.h"
#include "Flight/ShipNavComponent.h"
#include "Company/CompanyComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogEvaExposureTest, Log, All);

namespace TTMEvaExposureTestLocal
{
	constexpr double EvaExposureTestTimeoutSeconds = 600.0;

	struct FEvaExposureTestRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<UWorld> TravelFrom;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		int32 Step = 0;
		double StepStart = 0.0;
		double WaitUntil = 0.0;
		double StartReal = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bSandboxed = false;
		bool bDone = false;
		int32 SnapsBefore = 0;
		/** After the launch, the step to go to once in Flight. */
		int32 AfterLaunch = 0;

		static TUniquePtr<FEvaExposureTestRun>& Active() { static TUniquePtr<FEvaExposureTestRun> Run; return Run; }

		FEvaExposureTestRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			StartReal = FPlatformTime::Seconds();
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FEvaExposureTestRun::Tick));
		}
		~FEvaExposureTestRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogEvaExposureTest, Display, TEXT("EVAEXPTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *What);
		}

		bool Finish()
		{
			bDone = true;
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogEvaExposureTest, Display, TEXT("EVAEXPTEST %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), Checks, Bad);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		void Exec(UWorld& W, const TCHAR* Command)
		{
			UE_LOG(LogEvaExposureTest, Display, TEXT("EVAEXPTEST exec: %s"), Command);
			if (APlayerController* PC = W.GetFirstPlayerController())
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Next(double Now, double Wait = 0.0, int32 To = -1)
		{
			Step = To >= 0 ? To : Step + 1;
			StepStart = Now;
			WaitUntil = Now + Wait;
		}

		FString Describe(const UEvaSpaceExposureSubsystem* Sub, const APlayerController& PC) const
		{
			const ACharacter* Me = Cast<ACharacter>(PC.GetPawn());
			return FString::Printf(TEXT("weight %.2f, modifier %s, outside %s, snaps %d (last: %s)"), Sub ? Sub->GetWeight() : -1.0f,
				(Sub && Sub->HasModifier()) ? TEXT("on") : TEXT("none"), (Me && TTMEvaPhysicsBridge::IsOutside(Me)) ? TEXT("yes") : TEXT("no"),
				Sub ? Sub->GetSnapOffs() : -1, Sub ? *Sub->GetLastSnapReason() : TEXT(""));
		}

		/** On: the full weight, one exposure modifier on the camera, the right EV. */
		void CheckOn(const UEvaSpaceExposureSubsystem* Sub, const APlayerController& PC, const TCHAR* Where)
		{
			const UPillboxExposureModifier* Mod = PC.PlayerCameraManager
				? Cast<UPillboxExposureModifier>(PC.PlayerCameraManager->FindCameraModifierByClass(UPillboxExposureModifier::StaticClass())) : nullptr;
			Check(Sub && Sub->GetWeight() > 0.99f && Sub->HasModifier() && Mod && Mod->Weight > 0.99f && Mod->Settings.bOverride_AutoExposureMinBrightness
				&& FMath::IsNearlyEqual(Mod->Settings.AutoExposureMinBrightness, Mod->Settings.AutoExposureMaxBrightness),
				FString::Printf(TEXT("%s: on (%s, EV %.2f)"), Where, *Describe(Sub, PC), Mod ? Mod->Settings.AutoExposureMinBrightness : 0.0f));
		}

		void CheckOffAtOnce(const UEvaSpaceExposureSubsystem* Sub, const APlayerController& PC, const TCHAR* Where)
		{
			Check(Sub && !Sub->HasModifier() && Sub->GetWeight() <= 0.0f && Sub->GetSnapOffs() == SnapsBefore + 1,
				FString::Printf(TEXT("%s: off at once (%s)"), Where, *Describe(Sub, PC)));
		}

		bool Tick(float)
		{
			if (bDone)
			{
				return false;
			}
			if (!World.IsValid() || World->bIsTearingDown)
			{
				World.Reset();
				if (GEngine)
				{
					for (const FWorldContext& Context : GEngine->GetWorldContexts())
					{
						UWorld* Candidate = Context.World();
						if (Candidate && Candidate->IsGameWorld() && !Candidate->bIsTearingDown)
						{
							World = Candidate;
							break;
						}
					}
				}
			}
			UWorld* W = World.Get();
			const double Now = FPlatformTime::Seconds();
			if (!W)
			{
				return true;
			}
			if (Now - StartReal > EvaExposureTestTimeoutSeconds)
			{
				Check(false, FString::Printf(TEXT("timed out at step %d"), Step));
				return Finish();
			}
			if (!bSandboxed)
			{
				if (UCompanyComponent* Company = UCompanyComponent::Get(W))
				{
					Company->BeginTestSandbox(TEXT("ttm.EvaExposureTest"));
					bSandboxed = true;
				}
			}
			APlayerController* PC = W->GetFirstPlayerController();
			if (W->GetTimeSeconds() < 4.0 || !PC || !PC->GetPawn() || Now < WaitUntil)
			{
				return true;
			}
			UEvaSpaceExposureSubsystem* Sub = UEvaSpaceExposureSubsystem::Get(W);
			const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(W);
			const UShipNavComponent* Nav = UShipNavComponent::Get(W);
			switch (Step)
			{
			case 0:
				Exec(*W, TEXT("EventBlowoutRoll off"));
				Exec(*W, TEXT("NavFieldGod on"));
				Exec(*W, TEXT("NavField off"));
				Exec(*W, TEXT("MissionStart Cargo"));
				Next(Now, 3.0);
				return true;
			case 1:
				Exec(*W, TEXT("EvaOut"));
				Next(Now, 2.0);
				return true;
			case 2:
				Check(Sub && !Sub->HasModifier() && !(Launch && Launch->IsExteriorSpace()), FString::Printf(TEXT("outside on the ground: off (%s)"), *Describe(Sub, *PC)));
				Exec(*W, TEXT("EvaIn"));
				AfterLaunch = 4;
				Next(Now, 1.0, 50);
				return true;
			case 4:
				Exec(*W, TEXT("EvaOut"));
				Next(Now, 2.0);
				return true;
			case 5:
				CheckOn(Sub, *PC, TEXT("outside in space"));
				SnapsBefore = Sub ? Sub->GetSnapOffs() : 0;
				Exec(*W, TEXT("EvaIn"));
				Next(Now, 0.3);
				return true;
			case 6:
				// Back in the hold a few metres away, as if through the door: it blends out (BlendSeconds), no snap
				Check(Sub && Sub->HasModifier() && Sub->GetWeight() < 0.95f && Sub->GetWeight() > 0.0f,
					FString::Printf(TEXT("EvaIn: blending out after 0.3 s (%s)"), *Describe(Sub, *PC)));
				Next(Now, 0.9, 30);
				return true;
			case 30:
				Check(Sub && !Sub->HasModifier() && Sub->GetWeight() <= 0.0f && Sub->GetSnapOffs() == SnapsBefore,
					FString::Printf(TEXT("EvaIn: off after the blend, no snap (%s)"), *Describe(Sub, *PC)));
				Exec(*W, TEXT("EvaOut"));
				Next(Now, 2.0, 7);
				return true;
			case 7:
				CheckOn(Sub, *PC, TEXT("out again"));
				SnapsBefore = Sub ? Sub->GetSnapOffs() : 0;
				Exec(*W, TEXT("Blackout"));
				Next(Now, 0.5);
				return true;
			case 8:
				CheckOffAtOnce(Sub, *PC, TEXT("blacked out outside"));
				Exec(*W, TEXT("Revive"));
				Exec(*W, TEXT("EvaIn"));
				Next(Now, 1.5);
				return true;
			case 9:
				Exec(*W, TEXT("EvaOut"));
				Next(Now, 2.0);
				return true;
			case 10:
				CheckOn(Sub, *PC, TEXT("out before the restart"));
				SnapsBefore = Sub ? Sub->GetSnapOffs() : 0;
				Exec(*W, TEXT("MissionStart Cargo"));
				Next(Now, 1.0);
				return true;
			case 11:
				CheckOffAtOnce(Sub, *PC, TEXT("a restart"));
				AfterLaunch = 12;
				Next(Now, 2.0, 50);
				return true;
			case 12:
				Exec(*W, TEXT("EvaOut"));
				Next(Now, 2.0);
				return true;
			case 13:
				CheckOn(Sub, *PC, TEXT("out before Kill"));
				SnapsBefore = Sub ? Sub->GetSnapOffs() : 0;
				Exec(*W, TEXT("Kill"));
				Next(Now, 0.5);
				return true;
			case 14:
				CheckOffAtOnce(Sub, *PC, TEXT("killed outside"));
				Exec(*W, TEXT("Revive"));
				Next(Now, 2.0);
				return true;
			case 15:
				Exec(*W, TEXT("EvaOut"));
				Next(Now, 2.0);
				return true;
			case 16:
				if (Sub && Sub->HasModifier())
				{
					CheckOn(Sub, *PC, TEXT("out before the travel"));
				}
				else
				{
					UE_LOG(LogEvaExposureTest, Display, TEXT("EVAEXPTEST note: not on before the travel (%s); the travel check still runs"), *Describe(Sub, *PC));
				}
				TravelFrom = W;
				Exec(*W, *FString::Printf(TEXT("servertravel %s"), *UWorld::RemovePIEPrefix(W->GetOutermost()->GetName())));
				Next(Now);
				return true;
			case 17:
				if (W != TravelFrom.Get() && W->GetTimeSeconds() > 6.0)
				{
					Check(Sub && !Sub->HasModifier() && Sub->GetWeight() <= 0.0f
						&& !(PC->PlayerCameraManager && PC->PlayerCameraManager->FindCameraModifierByClass(UPillboxExposureModifier::StaticClass())),
						FString::Printf(TEXT("after a servertravel: none (%s)"), *Describe(Sub, *PC)));
					return Finish();
				}
				if (Now - StepStart > 120.0)
				{
					Check(false, TEXT("the travel never arrived"));
					return Finish();
				}
				return true;

			// ---- The launch (then AfterLaunch) ----
			case 50:
				Exec(*W, TEXT("PreflightAllDone"));
				Exec(*W, TEXT("ReadyToLaunch"));
				Next(Now, 1.5);
				return true;
			case 51:
				Exec(*W, TEXT("LaunchNow"));
				Exec(*W, TEXT("NavAuto on"));
				Next(Now, 1.0);
				return true;
			case 52:
				if (Launch && Launch->IsExteriorSpace() && Nav && Nav->GetRenderState().Mode == EShipNavMode::Flight)
				{
					Next(Now, 2.0, AfterLaunch);
				}
				else if (Now - StepStart > 200.0)
				{
					Check(false, TEXT("never in Flight after the launch"));
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs EvaExposureTestCommand(
		TEXT("ttm.EvaExposureTest"),
		TEXT("Headless spacewalk exposure test: ttm.EvaExposureTest [quit]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FEvaExposureTestRun::Active() = MakeUnique<FEvaExposureTestRun>(World, Args.Contains(TEXT("quit")));
		}));
}

#endif // !UE_BUILD_SHIPPING
