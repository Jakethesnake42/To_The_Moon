// Copyright Epic Games, Inc. All Rights Reserved.

// Headless taxi test, physics-netcode (Earth launch E1). Not in shipping builds.
//
//   ttm.TaxiTest <auto|drive|swerve|skip|launch|launchnow> [quit]
//
// On the server of Lvl_CargoRun (listen, -game -nullrhi): spawns the gray-box field (AShipExteriorRoot::SpawnGrayBoxField)
// and taxis the default line, logging the pose, speed, nose wheel, line offset and the ground root's move once a second:
//   auto       AUTO from the gate to the line-up point (ttm.Taxi start, no Launch phase)
//   drive      the host's pawn is the pilot and drives with scripted yoke and throttle (through ReceivePilotInput, as a
//              client's packets), AUTO off; a hard stop on taxiway A; brakes to a stop at the line's end
//   swerve     AUTO, then the pilot grabs the yoke on taxiway A and swerves right at full throttle for 4 s, lets go and
//              presses AUTO: AUTO must find the line again and line up
//   skip       AUTO, then ServerSkipGround (LaunchNow's path) 60 m along: Ascent at once
//   launch     the real flow: MissionStart Cargo, MissionJump Launch (off-block), AUTO taxis, Ascent, the launch
//              sequence's takeoff (exterior Space)
//   launchnow  MissionStart Cargo, LaunchNow: no taxi, takeoff at once
// Checks every frame that the ground layer is where the render state says: the field point under the mains is drawn at
// the contact point, and a gray-box actor sits at its rest place moved by the ground transform (cm error). One line:
//   LEVERTEST taxi<case> PASS|FAIL <time> s, <m> driven, max <m/s>, line max <m> (end <m>, <deg>), <g> sideways, <g> braking,
//   root error <cm>, ...
// Run through Tools/Tests/flight/taxi_headless.sh (cases x 30/60/120 Hz).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/TaxiRoute.h"
#include "Mission/MissionDirectorComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"

namespace TaxiTestLocal
{
	/** A taxi that has not lined up by then fails (s): AUTO needs about 75. */
	constexpr double TaxiTestTimeoutSeconds = 200.0;
	/** AUTO: the nose wheel may stray at most this far from the line (m), and line up within these. */
	constexpr float TaxiTestAutoMaxCrossM = 1.0f;
	constexpr float TaxiTestEndCrossM = 1.0f;
	constexpr float TaxiTestEndHeadingDeg = 2.0f;
	/** The scripted pilot may stray more: anywhere on the tarmac (taxiway A is 23 m wide). */
	constexpr float TaxiTestDriveMaxCrossM = 11.5f;
	/** The ground layer must be drawn within this of the render state (cm). */
	constexpr double TaxiTestMaxRootErrorCm = 1.0;
	/** drive: the hard stop on taxiway A starts here (m along the line); swerve: the pilot grabs the yoke here. */
	constexpr float TaxiTestHardStopAlongM = 230.0f;
	constexpr float TaxiTestSwerveAlongM = 120.0f;
	constexpr double TaxiTestSwerveSeconds = 4.0;
	constexpr float TaxiTestSkipAlongM = 60.0f;

	enum class ETaxiTestStep : uint8 { WaitWorld, Setup, Go, Run, After, Done };

	class FTaxiTestRun
	{
	public:
		FTaxiTestRun(UWorld* InWorld, const FString& InCase, bool bInQuit)
			: World(InWorld), Case(InCase.ToLower()), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FTaxiTestRun::Tick));
			UE_LOG(LogShipNav, Log, TEXT("TAXITEST %s: started"), *Case);
		}

		~FTaxiTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		static TUniquePtr<FTaxiTestRun>& Active()
		{
			static TUniquePtr<FTaxiTestRun> Run;
			return Run;
		}

	private:
		TWeakObjectPtr<UWorld> World;
		FString Case;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		ETaxiTestStep Step = ETaxiTestStep::WaitWorld;
		double StepAt = 0.0;
		bool bFinished = false;

		// The run
		bool bSawTaxi = false;
		double TaxiStartAt = -1.0;
		double TaxiEndAt = -1.0;
		double NextLog = 0.0;
		double MaxRootErrorCm = 0.0;
		double MaxActorErrorCm = 0.0;
		TWeakObjectPtr<AActor> Probe;
		FTransform ProbeRestRelative;
		bool bAutoOffSent = false;
		// drive
		int32 StopState = 0;		// 0 before the hard stop, 1 braking, 2 done
		float StopFromAlong = 0.0f;
		float StopFromSpeed = 0.0f;
		double StopFromTime = 0.0;
		FString StopLine;
		// swerve
		double SwerveAt = -1.0;
		bool bSwerveDone = false;
		float CrossAfterSwerve = 0.0f;
		// skip / launch
		bool bSkipSent = false;
		double SkipAt = -1.0;
		FString AfterLine;

		APlayerController* GetPC(UWorld* InWorld) const { return InWorld ? InWorld->GetFirstPlayerController() : nullptr; }

		void Exec(UWorld* InWorld, const TCHAR* Command)
		{
			UE_LOG(LogShipNav, Log, TEXT("TAXITEST exec: %s"), Command);
			if (APlayerController* PC = GetPC(InWorld))
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Next(ETaxiTestStep InStep, double Now)
		{
			Step = InStep;
			StepAt = Now;
		}

		void Finish(const FString& Summary, bool bPass)
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			Step = ETaxiTestStep::Done;
			UE_LOG(LogShipNav, Display, TEXT("%s"), *Summary);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		/** The drawn-vs-expected checks on the ground layer (cm). */
		void CheckRoot(const AShipExteriorRoot& Root, const FShipNavNetState& Render)
		{
			// 1. The layer the root applied this frame is the one for this frame's render state
			const FTransform Expected = Root.ComputeGroundLayerTransform(Render.GroundX, Render.GroundY, Render.GroundHeadingDeg);
			const FTransform& Applied = Root.GetAppliedGroundLayerTransform();
			const FVector Contact = Root.GetGroundContactPointCm();
			// 2. Geometry: the field point under the mains is drawn at the contact point (independent of the formula's form)
			const FVector UnderMains = Applied.TransformPosition(Contact + FVector(Render.GroundX * 100.0, Render.GroundY * 100.0, 0.0));
			const double Error = FMath::Max((Applied.GetLocation() - Expected.GetLocation()).Size(), (UnderMains - Contact).Size());
			MaxRootErrorCm = FMath::Max(MaxRootErrorCm, Error);
			// 3. A real gray-box actor where its rest place moved by the layer says
			if (const AActor* Actor = Probe.Get())
			{
				const FVector Want = (ProbeRestRelative * Applied * Root.GetShipPivotTransform()).GetLocation();
				MaxActorErrorCm = FMath::Max(MaxActorErrorCm, (Actor->GetActorLocation() - Want).Size());
			}
		}

		/** A rough human: aims the nose at the line 15 m ahead, full throttle on the straights, slows for corners, stops
		 *  at the end. Pitch + = pulled back (the brake with the lever at zero). */
		FShipPilotInput DriveInput(const FShipTaxiRoute& Route, const FShipNavNetState& S, const UShipNavComponent::FShipTaxiStats& St, double Now)
		{
			FShipPilotInput Input;
			const float Along = St.LastAlongM;
			const float Length = Route.GetLength();

			float Heading = 0.0f;
			const FVector2D Aim = Route.GetPointAt(Along + 20.0f, &Heading);
			const float Rad = FMath::DegreesToRadians(S.GroundHeadingDeg);
			const FVector2D Nose = FVector2D(S.GroundX, S.GroundY) + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * 10.0;
			const FVector2D To = Aim - Nose;
			const float AimHeading = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			Input.Roll = FMath::Clamp(FMath::FindDeltaAngleDegrees(S.GroundHeadingDeg, AimHeading) / 15.0f, -1.0f, 1.0f);

			// Corners: anything bending in the next 45 m
			bool bCorner = false;
			for (float Ahead = 0.0f; Ahead <= 45.0f; Ahead += 3.0f)
			{
				float Curvature = 0.0f;
				Route.GetPointAt(Along + Ahead, nullptr, &Curvature);
				bCorner |= FMath::Abs(Curvature) > 0.01f;
			}
			const float Remaining = Length - Along;
			Input.Throttle = 1.0f;
			if (bCorner)
			{
				Input.Throttle = S.Speed > 6.0f ? 0.0f : 0.3f;
				Input.Pitch = S.Speed > 7.0f ? 0.7f : 0.0f;
			}
			if (Remaining < S.Speed * S.Speed / (2.0f * 1.8f) + 4.0f)
			{
				// The stop: brake once straight on the line (or well past the end); not straight yet, roll on at idle
				const bool bStraight = FMath::Abs(St.LastHeadingErrDeg) < 3.0f && FMath::Abs(St.LastCrossM) < 2.0f;
				Input.Throttle = 0.0f;
				Input.Pitch = (bStraight && (Remaining < 1.0f || S.Speed > 1.0f)) || Remaining < -25.0f || S.Speed > 4.0f ? 1.0f : 0.0f;
			}

			// The hard stop on taxiway A (full brake from top speed), then on again
			if (StopState == 0 && Along >= TaxiTestHardStopAlongM)
			{
				StopState = 1;
				StopFromAlong = St.LastAlongM;
				StopFromSpeed = S.Speed;
				StopFromTime = Now;
			}
			if (StopState == 1)
			{
				Input.Throttle = 0.0f;
				Input.Pitch = 1.0f;
				if (S.Speed < 0.05f)
				{
					StopState = 2;
					StopLine = FString::Printf(TEXT("hard stop from %.1f m/s in %.1f m, %.1f s"), StopFromSpeed, St.LastAlongM - StopFromAlong, Now - StopFromTime);
					UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s"), *StopLine);
				}
			}
			return Input;
		}

		bool Tick(float)
		{
			UWorld* InWorld = World.Get();
			if (!InWorld)
			{
				Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL the world went away"), *Case), false);
				return false;
			}
			if (bFinished)
			{
				return true;
			}
			const double Now = InWorld->GetTimeSeconds();
			const double InStep = Now - StepAt;
			APlayerController* PC = GetPC(InWorld);
			UShipNavComponent* Nav = UShipNavComponent::Get(InWorld);
			AShipExteriorRoot* Root = AShipExteriorRoot::Get(InWorld);
			ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(InWorld);
			const bool bLaunchCase = Case == TEXT("launch") || Case == TEXT("launchnow");

			switch (Step)
			{
			case ETaxiTestStep::WaitWorld:
				if (InWorld->HasBegunPlay() && PC && PC->GetPawn() && Nav && Root && Now > 2.0)
				{
					Exec(InWorld, TEXT("EventBlowoutRoll off"));
					Exec(InWorld, TEXT("NavField off"));
					const int32 Spawned = Root->SpawnGrayBoxField();
					UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: gray box %d actor(s), ground layer %d, line %s %.1f m (hold short %.1f m), contact %s, pivot %s"),
						*Case, Spawned, Root->GetGroundLayerCount(), *Root->GetTaxiRoute().Source, Root->GetTaxiRoute().GetLength(),
						Root->GetTaxiRoute().HoldShortAlongM, *Root->GetGroundContactPointCm().ToCompactString(),
						*Root->GetShipPivotTransform().GetLocation().ToCompactString());
					// The probe: the runway slab (far from the pivot, so a turn shows up as a big move)
					for (TActorIterator<AActor> It(InWorld); It; ++It)
					{
						if (It->ActorHasTag(AShipExteriorRoot::GroundTag) && It->GetActorScale3D().X > 1000.0)
						{
							Probe = *It;
							ProbeRestRelative = It->GetActorTransform().GetRelativeTransform(Root->GetShipPivotTransform());
							break;
						}
					}
					if (bLaunchCase)
					{
						Exec(InWorld, TEXT("MissionStart Cargo"));
					}
					Next(ETaxiTestStep::Setup, Now);
				}
				else if (Now > 30.0)
				{
					Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL no world, pawn, nav or AShipExteriorRoot"), *Case), false);
				}
				break;

			case ETaxiTestStep::Setup:
				if (InStep > 1.0)
				{
					if (Case == TEXT("launch"))
					{
						Exec(InWorld, TEXT("MissionJump Launch"));
					}
					else if (Case == TEXT("launchnow"))
					{
						// The key only works in Pre-flight Checks: end Boarding first, LaunchNow a second later (Go)
						Exec(InWorld, TEXT("ReadyToLaunch"));
					}
					else if (!Nav->DebugStartTaxi(TEXT("TaxiTest")))
					{
						Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL the taxi would not start (mode %d)"), *Case, static_cast<int32>(Nav->GetServerSimState().Mode)), false);
						break;
					}
					if (Case == TEXT("drive") || Case == TEXT("swerve"))
					{
						Nav->SetPilot(PC->GetPawn());
					}
					Next(ETaxiTestStep::Go, Now);
				}
				break;

			case ETaxiTestStep::Go:
			case ETaxiTestStep::Run:
			case ETaxiTestStep::After:
			{
				const FShipNavNetState& S = Nav->GetServerSimState();
				const FShipNavNetState& R = Nav->GetRenderState();
				const UShipNavComponent::FShipTaxiStats& St = Nav->GetTaxiStats();
				const FShipTaxiRoute& Route = Root->GetTaxiRoute();
				CheckRoot(*Root, R);

				if (Case == TEXT("launchnow") && !bSkipSent && InStep > 1.0)
				{
					bSkipSent = true;
					Exec(InWorld, TEXT("LaunchNow"));
					StepAt = Now;
				}
				if (S.Mode == EShipNavMode::Taxi && !bSawTaxi)
				{
					bSawTaxi = true;
					TaxiStartAt = Now;
					Next(ETaxiTestStep::Run, Now);
				}

				// The pilot's inputs (as a client's packets through ReceivePilotInput)
				if (S.Mode == EShipNavMode::Taxi && Case == TEXT("drive"))
				{
					if (!bAutoOffSent)
					{
						bAutoOffSent = true;
						Nav->SetAutopilot(false, PC);
					}
					Nav->ReceivePilotInput(PC, DriveInput(Route, S, St, Now));
				}
				if (S.Mode == EShipNavMode::Taxi && Case == TEXT("swerve"))
				{
					if (SwerveAt < 0.0 && St.LastAlongM >= TaxiTestSwerveAlongM)
					{
						SwerveAt = Now;
						UE_LOG(LogShipNav, Display, TEXT("TAXITEST swerve: the pilot grabs the yoke at %.0f m"), St.LastAlongM);
					}
					if (SwerveAt >= 0.0 && !bSwerveDone)
					{
						if (Now - SwerveAt < TaxiTestSwerveSeconds)
						{
							FShipPilotInput Input;
							Input.Roll = 1.0f;
							Input.Throttle = 1.0f;
							Nav->ReceivePilotInput(PC, Input);
						}
						else
						{
							bSwerveDone = true;
							CrossAfterSwerve = St.LastCrossM;
							Nav->SetAutopilot(true, PC);
							UE_LOG(LogShipNav, Display, TEXT("TAXITEST swerve: let go at %.1f m off the line, %.1f m/s, heading %+.0f deg off it; AUTO on"),
								St.LastCrossM, S.Speed, St.LastHeadingErrDeg);
						}
					}
				}
				if (S.Mode == EShipNavMode::Taxi && Case == TEXT("skip") && !bSkipSent && St.LastAlongM >= TaxiTestSkipAlongM)
				{
					bSkipSent = true;
					SkipAt = Now;
					Nav->ServerSkipGround(TEXT("TaxiTest skip"));
				}

				if (Now >= NextLog)
				{
					NextLog = Now + 1.0;
					const FTransform& Applied = Root->GetAppliedGroundLayerTransform();
					UE_LOG(LogShipNav, Display, TEXT("TAXITEST t %5.1f %s %s | field (%7.2f, %7.2f) hdg %+7.2f | %5.2f m/s thr %.2f brake %.2f wheel %+5.1f | line %6.1f m along %+5.2f m %+5.1f deg | %.3f g side %+.3f g fwd | root move (%.0f, %.0f) cm yaw %+.1f | render lag %.2f m | err %.2f/%.2f cm%s"),
						bSawTaxi ? Now - TaxiStartAt : 0.0, *UEnum::GetValueAsString(S.Mode).RightChop(14), S.bAutopilot ? TEXT("AUTO") : TEXT("man "),
						S.GroundX, S.GroundY, S.GroundHeadingDeg, S.Speed, S.Throttle, S.TaxiBrake, S.NoseWheelDeg,
						St.LastAlongM, St.LastCrossM, St.LastHeadingErrDeg, St.LastLateralMs2 / 9.81f, St.LastLongitudinalMs2 / 9.81f,
						Applied.GetLocation().X, Applied.GetLocation().Y, Applied.Rotator().Yaw,
						FVector2D(S.GroundX - R.GroundX, S.GroundY - R.GroundY).Size(), MaxRootErrorCm, MaxActorErrorCm,
						Launch ? *FString::Printf(TEXT(" | step %s ext %s"), *ULaunchSequenceComponent::GetLaunchStepName(Launch->GetLaunchStep()),
							*ULaunchSequenceComponent::GetExteriorName(Launch->GetExterior())) : TEXT(""));
				}

				// The end: the nav left Taxi (or never entered it, for launchnow)
				const bool bLeftTaxi = bSawTaxi && S.Mode != EShipNavMode::Taxi;
				const bool bNeverTaxied = !bSawTaxi && InStep > 1.0 && S.Mode != EShipNavMode::Parked && (Case != TEXT("launchnow") || bSkipSent);
				if (Step != ETaxiTestStep::After && (bLeftTaxi || bNeverTaxied))
				{
					TaxiEndAt = Now;
					Next(ETaxiTestStep::After, Now);
					break;
				}
				if (Step == ETaxiTestStep::After && InStep > 2.0)
				{
					Evaluate(*Nav, Launch, S, St);
					break;
				}
				if (Step != ETaxiTestStep::After && (Now - StepAt > TaxiTestTimeoutSeconds))
				{
					Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL timeout: still %s after %.0f s, %.1f m along, %+.1f m off the line, %.1f m/s"), *Case,
						*UEnum::GetValueAsString(S.Mode), TaxiTestTimeoutSeconds, St.LastAlongM, St.LastCrossM, S.Speed), false);
				}
				break;
			}
			default:
				break;
			}
			return true;
		}

		void Evaluate(const UShipNavComponent& Nav, const ULaunchSequenceComponent* Launch, const FShipNavNetState& S, const UShipNavComponent::FShipTaxiStats& St)
		{
			const double TaxiSeconds = bSawTaxi ? St.EndServerTime - St.StartServerTime : 0.0;
			const bool bAir = S.Mode == EShipNavMode::Ascent || S.Mode == EShipNavMode::Flight;
			const bool bRootOk = MaxRootErrorCm <= TaxiTestMaxRootErrorCm && MaxActorErrorCm <= TaxiTestMaxRootErrorCm;
			const bool bLinedUp = FMath::Abs(St.LastCrossM) <= TaxiTestEndCrossM && FMath::Abs(St.LastHeadingErrDeg) <= TaxiTestEndHeadingDeg;
			const bool bTookOff = Launch && Launch->HasTakenOff() && Launch->GetExterior() == EShipExterior::Space;
			bool bPass = bAir && bRootOk;
			FString Extra;
			if (Case == TEXT("auto"))
			{
				bPass &= bSawTaxi && bLinedUp && St.MaxCrossM <= TaxiTestAutoMaxCrossM && !St.bBackstop;
			}
			else if (Case == TEXT("drive"))
			{
				bPass &= bSawTaxi && St.MaxCrossM <= TaxiTestDriveMaxCrossM && !St.bBackstop && StopState == 2;
				Extra = FString::Printf(TEXT(", %s"), StopLine.IsEmpty() ? TEXT("NO hard stop") : *StopLine);
			}
			else if (Case == TEXT("swerve"))
			{
				bPass &= bSawTaxi && bSwerveDone && bLinedUp && !St.bBackstop;
				Extra = FString::Printf(TEXT(", let go %.1f m off the line"), CrossAfterSwerve);
			}
			else if (Case == TEXT("skip"))
			{
				bPass &= bSkipSent && TaxiEndAt >= 0.0 && TaxiEndAt - SkipAt < 0.1;
				Extra = FString::Printf(TEXT(", skipped %.2f s after the call"), TaxiEndAt - SkipAt);
			}
			else if (Case == TEXT("launch"))
			{
				bPass &= bSawTaxi && bLinedUp && bTookOff;
				Extra = FString::Printf(TEXT(", takeoff %s, exterior %s, step %s"), bTookOff ? TEXT("yes") : TEXT("NO"),
					Launch ? *ULaunchSequenceComponent::GetExteriorName(Launch->GetExterior()) : TEXT("?"),
					Launch ? *ULaunchSequenceComponent::GetLaunchStepName(Launch->GetLaunchStep()) : TEXT("?"));
			}
			else if (Case == TEXT("launchnow"))
			{
				bPass = bAir && !bSawTaxi && bTookOff;
				Extra = FString::Printf(TEXT(", taxied %s, takeoff %s"), bSawTaxi ? TEXT("YES") : TEXT("no"), bTookOff ? TEXT("yes") : TEXT("NO"));
			}
			Finish(FString::Printf(TEXT("LEVERTEST taxi%s %s %.1f s, %.0f m driven, max %.1f m/s, line max %.2f m (end %+.2f m, %+.1f deg, %.1f m along), %.3f g sideways, %.3f g braking, root error %.2f/%.2f cm, now %s%s%s"),
				*Case, bPass ? TEXT("PASS") : TEXT("FAIL"), TaxiSeconds, St.OdometerM, St.MaxSpeedMs, St.MaxCrossM, St.LastCrossM, St.LastHeadingErrDeg,
				St.LastAlongM, St.MaxLateralMs2 / 9.81f, St.MaxBrakeMs2 / 9.81f, MaxRootErrorCm, MaxActorErrorCm, *UEnum::GetValueAsString(S.Mode).RightChop(14),
				St.bBackstop ? TEXT(", BACKSTOP") : TEXT(""), *Extra), bPass);
		}
	};

	void TaxiTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() == 0)
		{
			UE_LOG(LogShipNav, Warning, TEXT("ttm.TaxiTest <auto|drive|swerve|skip|launch|launchnow> [quit]"));
			return;
		}
		const bool bQuit = Args.Num() > 1 && Args[1].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		FTaxiTestRun::Active() = MakeUnique<FTaxiTestRun>(World, Args[0], bQuit);
	}

	static FAutoConsoleCommandWithWorldAndArgs GTaxiTestCommand(
		TEXT("ttm.TaxiTest"),
		TEXT("Headless Earth launch taxi test on the server: ttm.TaxiTest <auto|drive|swerve|skip|launch|launchnow> [quit]. Logs TAXITEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TaxiTestCommand));
}

#endif // !UE_BUILD_SHIPPING
