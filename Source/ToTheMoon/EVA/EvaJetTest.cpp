// Copyright Epic Games, Inc. All Rights Reserved.

// F6e-1 headless jets test, physics-netcode (Docs/EVA_Plan.md "F6e" test checklist, the parts one machine can check):
//   ttm.EvaJetTest [quit]
// On the listen host's own pawn (no prediction here: the 2-player and lag checks are editor-operator's PIE run). Steps:
//   setup   EvaOut (suit, clip, float), 3 m further out, facing away from the hull; jets Live, tank 100
//   dirs    six 0.4 s bursts (W pitched 30 up, S, D, A, Shift, Ctrl) with STATION HOLD on: each burst's velocity points
//           the right way, the glide past after the release, and the hold anchors within EvaJetTestSettleSeconds
//   cap     D for 4 s: the speed tops out at 300 cm/s (never above); the burn is about 2.5 %/s
//   recoil  anchored: three tool kicks, the hold keeps you within 15 cm; hold off: a kick leaves you drifting at 20 cm/s
//   shove   anchored, LaunchCharacter 300 cm/s across the line: the anchor is knocked loose and the hold bills the stop as a
//           stop (at least EvaJetTestShoveMinCost %, like the 300 cm/s stop above), not at the anchored cap
//   railgrab  hold off, D for 0.4 s, then out of the float and back (what a rail grab and push-off do to the mode): the
//           spool is gone and, with no key held, the speed stays at the push-off's
//   empty   EvaJets 5: sputter pulses, the tank runs dry, then W does nothing and Jump puffs
//   cutout  refill, unclip: TetheredOnly at once, the hold drops, W does nothing
// One "JETTEST PASS|FAIL ..." summary line; JETTEST lines for each step.
//
//   ttm.EvaJetTest turn [quit]   the hard turn (the coordinator's 2P finding, 22 Dec): STATION HOLD on and anchored, then a
//           scripted felt push (ttm.Eva.TestFeltCmS2 / StartS / Seconds / RampS / DecayS / TailCmS2 / TailSeconds, server
//           time; set the same on every process, or left at 0 here for a host-only run, which scripts the 2P trace's shape
//           itself: a 2.5 s ramp to 260 cm/s2, 8 s in all, a 4 s decay to a 35 cm/s2 Cruise tail). Counts this machine's
//           corrections during and after the push, the tank from the push's start to the re-anchor (<= 12 %), the idle burn
//           with no push (<= HoldIdlePercentPerSecond) and on the anchor against the tail (<= HoldAnchoredMaxPercentPerSecond).
//           Run on a lagged client by Tools/Tests/eva/jets_lag_headless.sh.

#if !UE_BUILD_SHIPPING

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaAirlock.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

namespace EvaJetTestLocal
{
	constexpr double EvaJetTestTimeoutSeconds = 120.0;
	// The host-only turn: the 2P hard turn's peak felt push and a manual Cruise's leftover push (cm/s2)
	constexpr float TTMEvaJetTestTurnPeakCmS2 = 260.0f;
	constexpr float TTMEvaJetTestTurnTailCmS2 = 35.0f;
	constexpr double EvaJetTestBurstSeconds = 0.4;
	constexpr double EvaJetTestSettleSeconds = 3.0;
	constexpr double EvaJetTestCapSeconds = 4.0;
	constexpr float EvaJetTestDirMinCos = 0.9f;
	constexpr float EvaJetTestAnchorMaxCm = 15.0f;
	constexpr float EvaJetTestCapSlackCmS = 0.5f;
	constexpr float EvaJetTestOutCm = 300.0f;
	constexpr float EvaJetTestShoveCmS = 300.0f;
	// The anchored path bills at most 0.8 %/s (about 1.4 % for this stop); braking from 300 bills about 4.5 %
	constexpr float EvaJetTestShoveMinCost = 3.0f;

	enum class EEvaJetTestStep : uint8 { WaitWorld, Setup, Place, Dir, Cap, CapSettle, Recoil, Drift, Shove, RailGrab, Empty, Puff, CutOut, Done };

	struct FEvaJetTestDir
	{
		const TCHAR* Name;
		float Forward;
		float Right;
		float Up;
		float PitchDeg;
	};

	const FEvaJetTestDir EvaJetTestDirs[] = {
		{ TEXT("W+30"), 1.0f, 0.0f, 0.0f, 30.0f },
		{ TEXT("S"), -1.0f, 0.0f, 0.0f, 0.0f },
		{ TEXT("D"), 0.0f, 1.0f, 0.0f, 0.0f },
		{ TEXT("A"), 0.0f, -1.0f, 0.0f, 0.0f },
		{ TEXT("Shift"), 0.0f, 0.0f, 1.0f, 0.0f },
		{ TEXT("Ctrl"), 0.0f, 0.0f, -1.0f, 0.0f },
	};

	class FEvaJetTestRun
	{
	public:
		FEvaJetTestRun(UWorld* InWorld, bool bInQuit, bool bInTurn) : World(InWorld), bQuit(bInQuit), bTurn(bInTurn)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FEvaJetTestRun::Tick));
			UE_LOG(LogEVA, Log, TEXT("JETTEST started"));
		}

		~FEvaJetTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		static TUniquePtr<FEvaJetTestRun>& Active()
		{
			static TUniquePtr<FEvaJetTestRun> Run;
			return Run;
		}

	private:
		TWeakObjectPtr<UWorld> World;
		bool bQuit = false;
		bool bTurn = false;
		int32 TurnPhase = 0;
		double TurnStart = 0.0;
		double TurnSeconds = 0.0;
		int32 Corr0 = 0;
		int32 Corr1 = 0;
		int32 Corr2 = 0;
		float Tank0 = 0.0f;
		float Tank1 = 0.0f;
		float Tank2 = 0.0f;
		float IdleTank0 = 0.0f;
		float IdleRate = -1.0f;
		float TailTank0 = -1.0f;
		float TurnTailCmS2 = 0.0f;
		double TurnTailEnd = 0.0;
		double ReanchorSeconds = 0.0;
		FTSTicker::FDelegateHandle Handle;
		EEvaJetTestStep Step = EEvaJetTestStep::WaitWorld;
		double StepAt = 0.0;
		double StartAt = -1.0;
		bool bFinished = false;
		TArray<FString> Fails;
		FString Results;

		FVector OutDir = FVector::ForwardVector;
		float BaseYaw = 0.0f;
		int32 DirIndex = 0;
		int32 DirPhase = 0;
		FVector ReleasePos = FVector::ZeroVector;
		FVector ReleaseVel = FVector::ZeroVector;
		float MaxSpeed = 0.0f;
		float TankAt = 0.0f;
		double ShoveAt = 0.0;
		float SpoolAt = 0.0f;
		int32 Kicks = 0;
		float MaxAnchorOffset = 0.0f;
		int32 MaskFlips = 0;
		uint8 LastMask = 0;
		bool bSawSputter = false;
		int32 PuffsBefore = 0;
		FVector StartPos = FVector::ZeroVector;
		/** One-shot actions done in the current step (bits). */
		uint32 Done = 0;

		/** True the first time it is asked for Bit in this step. */
		bool Once(uint32 Bit)
		{
			const bool bFirst = (Done & Bit) == 0;
			Done |= Bit;
			return bFirst;
		}

		/** Back to the start spot, still: the tether's end never gets in the way of a step. */
		void Reset(ACharacter& Character, UToTheMoonCharacterMovementComponent& Move)
		{
			Character.TeleportTo(StartPos, FRotator(0.0f, BaseYaw, 0.0f), false, true);
			Move.Velocity = FVector::ZeroVector;
		}

		ACharacter* GetCharacter(UWorld* InWorld) const
		{
			APlayerController* PC = InWorld ? InWorld->GetFirstPlayerController() : nullptr;
			return PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		}

		void Exec(UWorld* InWorld, const TCHAR* Command)
		{
			UE_LOG(LogEVA, Log, TEXT("JETTEST exec: %s"), Command);
			if (APlayerController* PC = InWorld ? InWorld->GetFirstPlayerController() : nullptr)
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Next(EEvaJetTestStep InStep, double Now)
		{
			Step = InStep;
			StepAt = Now;
			Done = 0;
		}

		void Check(bool bOk, const FString& What)
		{
			UE_LOG(LogEVA, Display, TEXT("JETTEST %s %s"), bOk ? TEXT("ok") : TEXT("FAIL"), *What);
			if (!bOk)
			{
				Fails.Add(What);
			}
		}

		void Finish()
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			Step = EEvaJetTestStep::Done;
			const bool bPass = Fails.Num() == 0;
			UE_LOG(LogEVA, Display, TEXT("JETTEST %s %s%s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Results,
				bPass ? TEXT("") : *FString::Printf(TEXT(" | fails: %s"), *FString::Join(Fails, TEXT("; "))));
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		/** Drive the inputs: W/S/A/D through the pawn's movement input (in the view's yaw frame), Shift/Ctrl. */
		void Drive(ACharacter& Character, float Forward, float Right, float Up)
		{
			const FRotator Yaw(0.0f, Character.GetControlRotation().Yaw, 0.0f);
			if (Forward != 0.0f)
			{
				Character.AddMovementInput(Yaw.Vector(), Forward);
			}
			if (Right != 0.0f)
			{
				Character.AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Right);
			}
			TTMEvaPhysicsBridge::SetJetVerticalInput(&Character, Up);
		}

		void Look(ACharacter& Character, float PitchDeg)
		{
			if (AController* C = Character.GetController())
			{
				C->SetControlRotation(FRotator(PitchDeg, BaseYaw, 0.0f));
			}
		}

		static IConsoleVariable* FindCVar(const TCHAR* Name)
		{
			return IConsoleManager::Get().FindConsoleVariable(Name);
		}

		void TickTurn(UWorld& W, ACharacter& Character, UToTheMoonCharacterMovementComponent& Move, double Now)
		{
			const AGameStateBase* GameState = W.GetGameState();
			if (!GameState)
			{
				return;
			}
			const double ServerNow = GameState->GetServerWorldTimeSeconds();
			const double In = Now - StepAt;
			const float Speed = Move.Velocity.Size();
			const float Tank = Move.GetEvaJetTankPercent();
			switch (TurnPhase)
			{
			case 0:	// wait for the world (a client: the server's map, not its startup one), then out
				if (W.GetNetMode() == NM_Standalone)
				{
					StartAt = Now;
				}
				else if (Now - StartAt > 3.0)
				{
					Exec(&W, TEXT("EvaOut"));
					TurnPhase = 1;
					StepAt = Now;
				}
				break;
			case 1:	// floating: hold on
				if (In > 1.5 && Move.AreEvaJetsLive() && Once(1))
				{
					Check(TTMEvaPhysicsBridge::ToggleStationHold(&Character), TEXT("turn: STATION HOLD on"));
				}
				if (Move.IsEvaStationHoldOn() && Move.IsEvaHoldAnchored() && In > 3.0)
				{
					IConsoleVariable* Push = FindCVar(TEXT("ttm.Eva.TestFeltCmS2"));
					IConsoleVariable* Start = FindCVar(TEXT("ttm.Eva.TestFeltStartS"));
					IConsoleVariable* Secs = FindCVar(TEXT("ttm.Eva.TestFeltSeconds"));
					IConsoleVariable* Ramp = FindCVar(TEXT("ttm.Eva.TestFeltRampS"));
					IConsoleVariable* Decay = FindCVar(TEXT("ttm.Eva.TestFeltDecayS"));
					IConsoleVariable* Tail = FindCVar(TEXT("ttm.Eva.TestFeltTailCmS2"));
					IConsoleVariable* TailS = FindCVar(TEXT("ttm.Eva.TestFeltTailSeconds"));
					if (Push && Start && Secs && Ramp && Decay && Tail && TailS && Push->GetFloat() == 0.0f)
					{
						// Host-only run: script the 2P hard turn's shape here (ramp, hold, decay, a Cruise's tail)
						Push->Set(TTMEvaJetTestTurnPeakCmS2, ECVF_SetByConsole);
						Start->Set(static_cast<float>(ServerNow + 5.0), ECVF_SetByConsole);
						Secs->Set(8.0f, ECVF_SetByConsole);
						Ramp->Set(2.5f, ECVF_SetByConsole);
						Decay->Set(4.0f, ECVF_SetByConsole);
						Tail->Set(TTMEvaJetTestTurnTailCmS2, ECVF_SetByConsole);
						TailS->Set(25.0f, ECVF_SetByConsole);
					}
					TurnStart = Start ? Start->GetFloat() : 0.0;
					TurnSeconds = (Secs ? Secs->GetFloat() : 0.0) + (Decay ? Decay->GetFloat() : 0.0);
					TurnTailCmS2 = Tail ? Tail->GetFloat() : 0.0f;
					TurnTailEnd = TurnStart + TurnSeconds + (TailS ? TailS->GetFloat() : 0.0);
					if (TurnStart <= ServerNow + 0.5)
					{
						Check(false, FString::Printf(TEXT("turn: the scripted push starts at %.1f, server time is already %.1f"), TurnStart, ServerNow));
						Finish();
						break;
					}
					TurnPhase = 2;
					StepAt = Now;
					IdleTank0 = Tank;
				}
				else if (In > 20.0)
				{
					Check(false, FString::Printf(TEXT("turn: no anchored hold (jets %d, hold %d)"), static_cast<int32>(Move.GetEvaJetState()), Move.IsEvaStationHoldOn() ? 1 : 0));
					Finish();
				}
				break;
			case 2:	// anchored, no push: the idle burn, then wait for the push
				if (ServerNow >= TurnStart)
				{
					IdleRate = In > 1.5 ? (IdleTank0 - Tank) / static_cast<float>(In) : -1.0f;
					Corr0 = Move.GetClientCorrectionCount();
					Tank0 = Tank;
					MaxSpeed = 0.0f;
					TurnPhase = 3;
					StepAt = Now;
				}
				break;
			case 3:	// the push: ramp, hold, decay (the hold gives up, slides, then catches)
				MaxSpeed = FMath::Max(MaxSpeed, Speed);
				if (ServerNow >= TurnStart + TurnSeconds)
				{
					Corr1 = Move.GetClientCorrectionCount();
					Tank1 = Tank;
					TurnPhase = 4;
					StepAt = Now;
				}
				break;
			case 4:	// eased to the tail: the hold re-anchors
				if (Move.IsEvaHoldAnchored() && In > 0.5)
				{
					TurnPhase = 5;
					ReanchorSeconds = In;
					StepAt = Now;
					Corr2 = Move.GetClientCorrectionCount();
					Tank2 = Tank;
				}
				else if (In > 15.0)
				{
					Check(false, FString::Printf(TEXT("turn: no re-anchor 15 s after the push (%.0f cm/s)"), Speed));
					Finish();
				}
				break;
			case 5:	// 1 s to settle, then 4 s on the anchor against the tail: its burn, and late corrections count too
				if (In > 1.0 && TailTank0 < 0.0f)
				{
					TailTank0 = Tank;
				}
				if (In > 5.0 || ServerNow >= TurnTailEnd)
				{
					const float TailRate = TailTank0 >= 0.0f && In > 2.0 ? (TailTank0 - Tank) / static_cast<float>(In - 1.0) : -1.0f;
					const int32 During = Corr1 - Corr0;
					const int32 After = Move.GetClientCorrectionCount() - Corr1;
					const float Cost = Tank0 - Tank2;
					const APlayerController* PC = W.GetFirstPlayerController();
					const float PingMs = PC && PC->PlayerState ? PC->PlayerState->GetPingInMilliseconds() : 0.0f;
					Results += FString::Printf(TEXT("ping %.0f ms | "), PingMs);
					const FString Line = FString::Printf(TEXT("turn %s: push %.1f s, top %.0f cm/s, corrections during %d after %d (at the anchor %d), turn %.1f%% (push %.1f, catch %.1f), re-anchor %.2f s after, idle %.2f%%/s, tail %.0f cm/s2 on the anchor %.2f%%/s"),
						Character.HasAuthority() ? TEXT("host") : TEXT("client"), TurnSeconds, MaxSpeed, During, After, Move.GetClientCorrectionCount() - Corr2,
						Cost, Tank0 - Tank1, Tank1 - Tank2, ReanchorSeconds, IdleRate, TurnTailCmS2, TailRate);
					Results += Line;
					const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
					Check(During <= 1 && After <= 1, FString::Printf(TEXT("turn: at most one correction during and after (%d / %d)"), During, After));
					Check(Cost <= 12.0f, FString::Printf(TEXT("turn: the hard turn and catch cost %.1f%% of the tank (<= 12)"), Cost));
					Check(IdleRate < 0.0f || IdleRate <= T.HoldIdlePercentPerSecond + 0.02f,
						FString::Printf(TEXT("turn: idle hold, no push %.2f%%/s (<= %.2f)"), IdleRate, T.HoldIdlePercentPerSecond + 0.02f));
					Check(TailRate < 0.0f || TailRate <= T.HoldAnchoredMaxPercentPerSecond + 0.02f,
						FString::Printf(TEXT("turn: on the anchor against the tail %.2f%%/s (<= %.2f)"), TailRate, T.HoldAnchoredMaxPercentPerSecond + 0.02f));
					Finish();
				}
				break;
			default:
				break;
			}
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			if (!W && GEngine)
			{
				// A client's test starts in its startup world; follow the map it travels to
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (Context.WorldType == EWorldType::Game && Context.World())
					{
						W = Context.World();
						World = W;
						StartAt = -1.0;
						break;
					}
				}
			}
			if (!W || bFinished)
			{
				return !bFinished;
			}
			const double Now = W->GetTimeSeconds();
			if (StartAt < 0.0)
			{
				StartAt = Now;
			}
			if (Now - StartAt > EvaJetTestTimeoutSeconds)
			{
				Check(false, FString::Printf(TEXT("timeout in step %d"), static_cast<int32>(Step)));
				Finish();
				return false;
			}
			ACharacter* Character = GetCharacter(W);
			UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
			if (!Move)
			{
				return true;
			}
			if (bTurn)
			{
				TickTurn(*W, *Character, *Move, Now);
				return !bFinished;
			}
			const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
			const double In = Now - StepAt;
			const FVector Pos = Character->GetActorLocation();
			const float Speed = Move->Velocity.Size();

			switch (Step)
			{
			case EEvaJetTestStep::WaitWorld:
				if (Now - StartAt > 2.0)
				{
					Exec(W, TEXT("EvaOut"));
					Next(EEvaJetTestStep::Setup, Now);
				}
				break;

			case EEvaJetTestStep::Setup:
				if (In > 1.0)
				{
					AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(W);
					FVector Hatch;
					if (Airlock)
					{
						Airlock->GetHatchPlane(Hatch, OutDir);
					}
					OutDir = OutDir.GetSafeNormal2D();
					BaseYaw = OutDir.Rotation().Yaw;
					StartPos = Pos + OutDir * EvaJetTestOutCm;
					Character->TeleportTo(StartPos, FRotator(0.0f, BaseYaw, 0.0f), false, true);
					Move->Velocity = FVector::ZeroVector;
					Look(*Character, 0.0f);
					Next(EEvaJetTestStep::Place, Now);
				}
				break;

			case EEvaJetTestStep::Place:
				Move->Velocity = FVector::ZeroVector;
				if (In > 0.5)
				{
					Check(Move->IsFloating(), TEXT("setup: floating"));
					Check(TTMEvaPhysicsBridge::IsClipped(Character), TEXT("setup: clipped"));
					Check(Move->GetEvaJetState() == ETTMEvaJetState::Live, FString::Printf(TEXT("setup: jets Live (state %d, tank %.1f)"),
						static_cast<int32>(Move->GetEvaJetState()), Move->GetEvaJetTankPercent()));
					Check(TTMEvaPhysicsBridge::ToggleStationHold(Character), TEXT("setup: Space toggles STATION HOLD on"));
					DirIndex = 0;
					DirPhase = 0;
					Next(EEvaJetTestStep::Dir, Now);
				}
				break;

			case EEvaJetTestStep::Dir:
			{
				const FEvaJetTestDir& D = EvaJetTestDirs[DirIndex];
				Look(*Character, D.PitchDeg);
				if (DirPhase == 0)
				{
					Drive(*Character, D.Forward, D.Right, D.Up);
					if (In >= EvaJetTestBurstSeconds)
					{
						Drive(*Character, 0.0f, 0.0f, 0.0f);
						const FRotator View(D.PitchDeg, BaseYaw, 0.0f);
						const FVector Expected = (View.Vector() * D.Forward + FRotationMatrix(FRotator(0.0f, BaseYaw, 0.0f)).GetUnitAxis(EAxis::Y) * D.Right
							+ FVector::UpVector * D.Up).GetSafeNormal();
						ReleasePos = Pos;
						ReleaseVel = Move->Velocity;
						const float Cos = static_cast<float>(FVector::DotProduct(ReleaseVel.GetSafeNormal(), Expected));
						Check(Cos >= EvaJetTestDirMinCos && Speed > 10.0f, FString::Printf(TEXT("dir %s: %.0f cm/s after %.1f s, cos %.3f"),
							D.Name, Speed, EvaJetTestBurstSeconds, Cos));
						DirPhase = 1;
						StepAt = Now;
					}
				}
				else
				{
					Drive(*Character, 0.0f, 0.0f, 0.0f);
					if (Move->IsEvaHoldAnchored())
					{
						const float Glide = static_cast<float>(FVector::DotProduct(Move->GetEvaHoldAnchor() - ReleasePos, ReleaseVel.GetSafeNormal()));
						Check(true, FString::Printf(TEXT("dir %s: anchored %.2f s after the release, glide past %.0f cm"), D.Name, In, Glide));
						Results += FString::Printf(TEXT("%s %.0fcm/s glide %.0fcm settle %.2fs | "), D.Name, ReleaseVel.Size(), Glide, In);
						DirPhase = 0;
						++DirIndex;
						StepAt = Now;
						if (DirIndex >= UE_ARRAY_COUNT(EvaJetTestDirs))
						{
							Look(*Character, 0.0f);
							TankAt = Move->GetEvaJetTankPercent();
							MaxSpeed = 0.0f;
							Next(EEvaJetTestStep::Cap, Now);
						}
					}
					else if (In > EvaJetTestSettleSeconds)
					{
						Check(false, FString::Printf(TEXT("dir %s: hold not anchored %.1f s after the release (%.0f cm/s)"), D.Name, In, Speed));
						DirPhase = 0;
						++DirIndex;
						StepAt = Now;
						if (DirIndex >= UE_ARRAY_COUNT(EvaJetTestDirs))
						{
							Finish();
						}
					}
				}
				break;
			}

			case EEvaJetTestStep::Cap:
				if (Once(1))
				{
					Reset(*Character, *Move);
					break;
				}
				// Across the line (strafe), so the tether's end never brakes the run
				Drive(*Character, 0.0f, 1.0f, 0.0f);
				MaxSpeed = FMath::Max(MaxSpeed, Speed);
				if (In >= EvaJetTestCapSeconds)
				{
					Drive(*Character, 0.0f, 0.0f, 0.0f);
					const float Burn = (TankAt - Move->GetEvaJetTankPercent()) / static_cast<float>(In);
					Check(MaxSpeed <= T.FloatMaxSpeedCmS + EvaJetTestCapSlackCmS && MaxSpeed >= T.FloatMaxSpeedCmS - 5.0f,
						FString::Printf(TEXT("cap: top speed %.1f cm/s (cap %.0f)"), MaxSpeed, T.FloatMaxSpeedCmS));
					Check(FMath::Abs(Burn - T.JetBurnPercentPerSecond) < 0.3f, FString::Printf(TEXT("cap: burn %.2f %%/s at full thrust"), Burn));
					Results += FString::Printf(TEXT("cap %.1fcm/s burn %.2f%%/s | "), MaxSpeed, Burn);
					TankAt = Move->GetEvaJetTankPercent();
					Next(EEvaJetTestStep::CapSettle, Now);
				}
				break;

			case EEvaJetTestStep::CapSettle:
				if (Move->IsEvaHoldAnchored() && In > 0.5)
				{
					Check(true, FString::Printf(TEXT("cap: the hold stopped 300 cm/s in %.2f s, %.1f %% tank"), In, TankAt - Move->GetEvaJetTankPercent()));
					Results += FString::Printf(TEXT("stop from 300 %.2fs %.1f%% | "), In, TankAt - Move->GetEvaJetTankPercent());
					Kicks = 0;
					MaxAnchorOffset = 0.0f;
					Next(EEvaJetTestStep::Recoil, Now);
				}
				else if (In > 6.0)
				{
					Check(false, FString::Printf(TEXT("cap: hold not anchored after 6 s (%.0f cm/s)"), Speed));
					Finish();
				}
				break;

			case EEvaJetTestStep::Recoil:
				if (Move->IsEvaHoldAnchored())
				{
					MaxAnchorOffset = FMath::Max(MaxAnchorOffset, static_cast<float>(FVector::Dist(Pos, Move->GetEvaHoldAnchor())));
				}
				if (Kicks < 3 && In > 0.5 * (Kicks + 1))
				{
					Check(TTMEvaPhysicsBridge::ApplyToolRecoil(Character, -OutDir, TEXT("JetTest mallet")), FString::Printf(TEXT("recoil: kick %d sent"), Kicks + 1));
					++Kicks;
				}
				if (In > 3.0)
				{
					Check(MaxAnchorOffset <= EvaJetTestAnchorMaxCm && Move->IsEvaHoldAnchored(),
						FString::Printf(TEXT("recoil: hold on, 3 kicks, at most %.1f cm off the anchor"), MaxAnchorOffset));
					Results += FString::Printf(TEXT("recoil held %.1fcm | "), MaxAnchorOffset);
					Check(TTMEvaPhysicsBridge::ToggleStationHold(Character), TEXT("recoil: Space toggles the hold off"));
					Next(EEvaJetTestStep::Drift, Now);
				}
				break;

			case EEvaJetTestStep::Drift:
				if (In > 0.3 && Kicks == 3)
				{
					Reset(*Character, *Move);
					TTMEvaPhysicsBridge::ApplyToolRecoil(Character, OutDir, TEXT("JetTest mallet, hold off"));
					Kicks = 4;
				}
				if (Kicks == 4 && FMath::Fmod(In, 0.2) < 0.02)
				{
					UE_LOG(LogEVA, Log, TEXT("JETTEST drift t %.2f speed %.1f vel %s hold %d jets %d mode %d"), In, Speed, *Move->Velocity.ToCompactString(),
						Move->IsEvaStationHoldOn() ? 1 : 0, static_cast<int32>(Move->GetEvaJetState()), static_cast<int32>(Move->MovementMode.GetValue()));
				}
				if (In > 1.5)
				{
					Check(FMath::Abs(Speed - T.ToolRecoilCmS) < 1.0f, FString::Printf(TEXT("recoil: hold off, drifting at %.1f cm/s after a kick"), Speed));
					Reset(*Character, *Move);
					Next(EEvaJetTestStep::Shove, Now);
				}
				break;

			case EEvaJetTestStep::Shove:
				// Hold on (after the teleport, so the anchor is here), anchored, then a shove across the line
				if (In > 0.2 && Once(1))
				{
					Check(TTMEvaPhysicsBridge::ToggleStationHold(Character), TEXT("shove: STATION HOLD on"));
				}
				if (In > 1.0 && Move->IsEvaHoldAnchored() && Once(2))
				{
					const FVector Across = FRotationMatrix(FRotator(0.0f, BaseYaw, 0.0f)).GetUnitAxis(EAxis::Y);
					TankAt = Move->GetEvaJetTankPercent();
					Character->LaunchCharacter(Across * EvaJetTestShoveCmS, true, true);
					ShoveAt = Now;
				}
				if ((Done & 2) != 0 && Now - ShoveAt > 0.5 && Move->IsEvaHoldAnchored())
				{
					const float Cost = TankAt - Move->GetEvaJetTankPercent();
					Check(Cost >= EvaJetTestShoveMinCost, FString::Printf(TEXT("shove: anchored, %.0f cm/s: re-anchored after %.2f s for %.1f %% (>= %.1f: billed as a stop)"),
						EvaJetTestShoveCmS, Now - ShoveAt, Cost, EvaJetTestShoveMinCost));
					Results += FString::Printf(TEXT("shove %.2fs %.1f%% | "), Now - ShoveAt, Cost);
					Check(TTMEvaPhysicsBridge::ToggleStationHold(Character), TEXT("shove: Space toggles the hold off"));
					Reset(*Character, *Move);
					Next(EEvaJetTestStep::RailGrab, Now);
				}
				else if (In > 10.0)
				{
					Check(false, FString::Printf(TEXT("shove: no re-anchor (%.0f cm/s, anchored %d)"), Speed, Move->IsEvaHoldAnchored() ? 1 : 0));
					Finish();
				}
				break;

			case EEvaJetTestStep::RailGrab:
				if (In < EvaJetTestBurstSeconds)
				{
					Move->Velocity = FVector::ZeroVector;
					Drive(*Character, 0.0f, 1.0f, 0.0f);
					break;
				}
				if (Once(1))
				{
					// Mid-thrust: what a rail grab then a push-off do to the mode (no rail physics runs in between)
					SpoolAt = Move->GetEvaJetSpool();
					Drive(*Character, 0.0f, 0.0f, 0.0f);
					Move->SetMovementMode(MOVE_Custom, static_cast<uint8>(ETTMEvaMoveMode::Rail));
					Move->SetMovementMode(MOVE_Custom, static_cast<uint8>(ETTMEvaMoveMode::Float));
					Move->Velocity = FVector::ZeroVector;
					break;
				}
				Drive(*Character, 0.0f, 0.0f, 0.0f);
				if (In > EvaJetTestBurstSeconds + 0.6)
				{
					Check(SpoolAt > 0.9f && Move->GetEvaJetSpool() <= 0.0f && Speed < 1.0f,
						FString::Printf(TEXT("railgrab: spool %.2f before, %.2f after; %.1f cm/s 0.6 s after the push-off with no key"),
							SpoolAt, Move->GetEvaJetSpool(), Speed));
					Results += FString::Printf(TEXT("railgrab leftover %.1fcm/s | "), Speed);
					Reset(*Character, *Move);
					TTMEvaPhysicsBridge::SetJetTank(Character, 0.05f);
					MaskFlips = 0;
					LastMask = 0;
					bSawSputter = false;
					TankAt = -1.0f;
					Next(EEvaJetTestStep::Empty, Now);
				}
				break;

			case EEvaJetTestStep::Empty:
			{
				// Thrust sideways-ish (away from the hull) until it runs dry
				Drive(*Character, 1.0f, 0.0f, 0.0f);
				bSawSputter |= Move->GetEvaJetState() == ETTMEvaJetState::Sputter;
				const uint8 Mask = Move->GetEvaJetFiringMask();
				MaskFlips += (Mask != 0) != (LastMask != 0) ? 1 : 0;
				LastMask = Mask;
				if (Move->GetEvaJetState() == ETTMEvaJetState::Empty)
				{
					Reset(*Character, *Move);
					Check(bSawSputter && MaskFlips >= 4, FString::Printf(TEXT("empty: sputtered (%d firing flips) then ran dry after %.1f s"), MaskFlips, In));
					Results += FString::Printf(TEXT("5%% lasted %.1fs, %d flips | "), In, MaskFlips);
					TankAt = 0.0f;
					PuffsBefore = Move->GetPuffsLeft();
					Next(EEvaJetTestStep::Puff, Now);
				}
				else if (In > 10.0)
				{
					Check(false, FString::Printf(TEXT("empty: never ran dry (tank %.2f)"), Move->GetEvaJetTankPercent()));
					Finish();
				}
				break;
			}

			case EEvaJetTestStep::Puff:
				Drive(*Character, 1.0f, 0.0f, 0.0f);
				if (In > 0.5 && Once(1))
				{
					Check(FMath::Abs(Speed - TankAt) < 0.5f && !TTMEvaPhysicsBridge::ToggleStationHold(Character),
						FString::Printf(TEXT("empty: W does nothing (%.1f -> %.1f cm/s), Space is not the hold"), TankAt, Speed));
					Character->Jump();
				}
				if (In > 0.8 && Once(2))
				{
					Character->StopJumping();
				}
				if (In > 1.2 && Once(4))
				{
					Drive(*Character, 0.0f, 0.0f, 0.0f);
					Check(Move->GetPuffsLeft() == PuffsBefore - 1, FString::Printf(TEXT("empty: Jump puffs (%d -> %d)"), PuffsBefore, Move->GetPuffsLeft()));
					TTMEvaPhysicsBridge::SetJetTank(Character, 1.0f);
					Reset(*Character, *Move);
					Next(EEvaJetTestStep::CutOut, Now);
				}
				break;

			case EEvaJetTestStep::CutOut:
				if (In > 0.3 && Once(1))
				{
					Check(Move->GetEvaJetState() == ETTMEvaJetState::Live && TTMEvaPhysicsBridge::ToggleStationHold(Character),
						TEXT("cutout: refilled, Live, STATION HOLD on"));
				}
				if (In > 0.6 && Once(2))
				{
					Check(Move->IsEvaStationHoldOn(), TEXT("cutout: the hold is on before the unclip"));
					TTMEvaPhysicsBridge::Unclip(Character, TEXT("JetTest"));
					Move->Velocity = FVector::ZeroVector;
				}
				if (In > 0.8)
				{
					Drive(*Character, 1.0f, 0.0f, 0.0f);
				}
				if (In > 1.5 && Once(4))
				{
					Drive(*Character, 0.0f, 0.0f, 0.0f);
					Check(Move->GetEvaJetState() == ETTMEvaJetState::TetheredOnly && !Move->IsEvaStationHoldOn() && Speed < 0.5f,
						FString::Printf(TEXT("cutout: unclipped -> state %d, hold %d, W gives %.1f cm/s"), static_cast<int32>(Move->GetEvaJetState()),
							Move->IsEvaStationHoldOn() ? 1 : 0, Speed));
					Finish();
				}
				break;

			default:
				break;
			}
			return !bFinished;
		}
	};

	void EvaJetTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		bool bQuit = false;
		bool bTurn = false;
		for (const FString& Arg : Args)
		{
			bQuit |= Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase);
			bTurn |= Arg.Equals(TEXT("turn"), ESearchCase::IgnoreCase);
		}
		if (World)
		{
			FEvaJetTestRun::Active() = MakeUnique<FEvaJetTestRun>(World, bQuit, bTurn);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GEvaJetTestCommand(
		TEXT("ttm.EvaJetTest"),
		TEXT("F6e-1 headless jets test on the listen host's pawn: ttm.EvaJetTest [turn] [quit]. Logs JETTEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EvaJetTestCommand));
}

#endif // !UE_BUILD_SHIPPING
