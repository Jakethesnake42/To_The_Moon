// Copyright Epic Games, Inc. All Rights Reserved.

// Headless taxi test, physics-netcode (Earth launch E1). Not in shipping builds.
//
//   ttm.TaxiTest <auto|drive|swerve|skip|launch|launchnow|stray|uturn|tap|end90|idle|hold|incursion|grass|laterotate|stall|lateauto|latehard|overrun|fast83|fast87|cruise0|paxnow|paxtaxi|checkfull|drycruise|drytow> [quit]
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
//   cruise0    E6 follow-up: LaunchNow, then at the Cruise leg's start AUTO off and NavInput 0 0 0 0 while the "seat" keeps
//              sending its lever at AUTO's 50 % every frame (a seated pilot who never touched it). The debug hold must win:
//              the ship slows to the minimum speed (40 m/s) and the leg is still running TaxiTestCruiseHoldSeconds in (the AUTO leg
//              is 45 s), with Cruise still the phase. Then MissionJump Boarding: the nav must be parked and fresh as at
//              MissionStart (no leg, no Ascent clock, no taxi or takeoff stats, no knocked posts), the fuel kept
//   paxnow     dome T1 fuel bug: MissionStart Passenger, LaunchNow, then AUTO flies the whole run (the 60 s Boarding-pass
//              Check, the 120 s leg, In-flight Events, the docking). She must dock without running dry, the Check must burn
//              no fuel and nor may anything after the leg (In-flight Events, the docking), so the tank at the dock reads
//              100 - launch - leg (25 % with the defaults)
//   paxtaxi    the same on the real flow: MissionStart Passenger, MissionJump Launch (AUTO taxis, rolls, climbs)
//   checkfull  Jake's dome T1 playtest: MissionStart Passenger, LaunchNow, then the pilot holds full throttle for the whole
//              Boarding-pass Check (AUTO off). The Check must cost about 15 % (TaxiTestCheckBurnMin..Max) and leave at
//              least TaxiTestCheckMinFuel at the Cruise leg's start
//   drycruise  MissionStart Cargo, LaunchNow, NavFuel 0 as the Cruise leg starts: she coasts at the minimum speed, the leg
//              must end on its distance (not the backstop), then the depot's tug must tow her in the approach (TUG HAS
//              CONTROL), back her in and latch, with one "Towed in: out of fuel" line under Accidents and recovery
//   drytow     the same, the tank emptied as the docking approach starts
//   stray      the pilot drives straight on past the taxiway turn, swings right and away until 65+ m off the line, lets
//              go (the stray hold must stop her), then AUTO: it must turn round, rejoin the line ahead of where she got
//              to (never behind the progress or back past the gate) and line up without the backstop
//   uturn      AUTO to 150 m, the pilot turns her round and drives 60 m back down taxiway A, then AUTO: the same checks
//   tap        AUTO to 150 m, a small 0.3 s yoke tap (0.45, under the 0.5 that counts as deliberate steering) takes the
//              controls, then the yoke is held centred for 5 s: the heading may move at most 1.5 deg off the line (the
//              takeover hold), then AUTO lines up
//   idle       the pilot holds her on the brake at the gate until the backstop (shortened to 20 s with
//              ttm.Taxi.BackstopOverride): AUTO, now for good, must taxi the whole line and line up, not be cut off by
//              the hard limit (sized from the backstop: the rest of the line at AutoSpeedMs, with slack, plus a minute)
//   end90      AUTO to 25 m short of the line's end, the pilot swings her 90 deg off at full lock and stops, then AUTO:
//              it must turn round onto the runway and line up (not circle; not the hard limit) without the backstop
//   hold       (E3) AUTO: it must stop with the nose wheel just before the hold-short bar and sit there, not moving, until
//              the clearance: Gibby Ground's (3-8 s) when the game state has it, else the test's 10 s after the stop (the
//              nav's own no-tower clearance is off: ttm.Taxi.TowerlessClearSeconds -1); then line up
//   incursion  (E3) the drive pilot, never stopping at the bar: crossing it uncleared fires CrossedHoldShort 0
//   grass      (E3) AUTO to 110 m, then the pilot steers the nose wheel down the right-hand edge posts at full throttle:
//              EnteredGrass, the speed held to GrassMaxSpeedMs, each post hit once (HitEdgePost, knocked), then AUTO
//   lateauto   (E4 fix) AUTO taxis to 60 m before the bar, the pilot holds 5 m/s, then full throttle from 24 m (the 2P
//              run: off the grass at full throttle), AUTO back on 18 m before the bar at about 5.4 m/s with the engine
//              spooled up: AUTO must stop before the bar (braking hard if it must), wait, cross cleared
//   fast83, fast87 (E4 2P fix) AUTO taxis to 60 m before the bar, the pilot drives on at 8.3 / 8.7 m/s (the engine
//              spooled up), AUTO back on 10 m before the bar: it stops before the bar if the full brake can (v^2 / 6 m),
//              else it overruns (CrossedHoldShort 2) and stops under 3 m past it
//   latehard   the same, AUTO back on 11 m before the bar (about 6.5 m/s, the engine spooled up): only a hard stop (over
//              1.5 m/s^2, up to the full brake) makes it; it must stop before the bar
//   overrun    the same, AUTO back on 3 m before the bar: it cannot stop; CrossedHoldShort 2 (no incursion), it stops
//              as soon as it can past the bar, waits, lines up
//   laterotate (E4) AUTO taxis; on the runway the pilot takes the controls, throttles up and never pulls back: AUTO must
//              yank her off (Rotated 0) with runway to spare
//   stall      (E4) AUTO taxis; the pilot flies the roll, then holds the yoke full back for 8 s in the climb: the stall
//              (the nose drops by itself), then flies the band to the top
// Every AUTO case that reaches the bar also checks (E3) the stop at the bar, CrossedHoldShort 1, LinedUp, and that AUTO
// never went on the grass, hit a post or kicked the cabin.
// E4: every case that lines up goes on through the takeoff roll and the climb to Ascent (the evaluation waits for it) and
// checks: the roll started, lift-off on the runway, the nose under the tail-strike angle on the wheels, the gear up, the
// top reached, the felt push in bounds; the AUTO cases also no late rotate, no stall, the climb in the band and on time.
// drive and incursion fly the roll and the climb as the pilot (pull back at the ROTATE lamp, hold 25 deg).
// E6 (art Review 5): every case that climbs also checks the gear's legs and wheels were all shown at the taxi's start and
// are all hidden at the end (fully up: no wheel wells).
// E5 (the sky): every case that climbs checks the level's sky pieces were found (the field dome, the white-out volume,
// the punch shell) and that the white-out never fell while it ramped up to its peak at the top. launch and launchnow
// (the cases whose exterior swaps to Space) also check: the swap came under a white-out of at least 0.8, the white had
// cleared by the end (the evaluation waits 3 s after the ground), the Origin Earth showed and stayed inside the
// starfield sphere, and no fog or light tagged ShipExterior_Ground was left on in space.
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
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"

namespace TaxiTestLocal
{
	/** A taxi that has not reached the air by then fails (s): AUTO needs about 75 to line up, 35 more to the climb's top. */
	constexpr double TaxiTestTimeoutSeconds = 260.0;
	/** E4: the scripted pilot's pull at the ROTATE lamp, its climb pitch and gain, the stall case's full-back time (s). */
	constexpr float TaxiTestRotatePull = 0.7f;
	constexpr float TaxiTestClimbPitchDeg = 25.0f;
	constexpr float TaxiTestClimbGain = 0.3f;
	constexpr double TaxiTestStallPullSeconds = 8.0;
	/** E4: AUTO's climb takes about 12.5 s (accepted 9-17), in the band at least this share; the felt push at most (g). */
	constexpr double TaxiTestClimbMinSeconds = 9.0;
	constexpr double TaxiTestClimbMaxSeconds = 17.0;
	constexpr float TaxiTestClimbMinBandShare = 0.7f;
	constexpr float TaxiTestMaxLaunchFeltG = 0.6f;

	/** E5: the white-out at the swap at least this; the launch cases wait this long after leaving the ground (s). */
	constexpr float TaxiTestSwapMinWhite = 0.8f;
	constexpr double TaxiTestLaunchAfterSeconds = 3.0;
	/** E6 follow-up, cruise0: the leg must still be running this long after it started (s; the AUTO leg is 45 s), with the
	 *  speed at most this share of AUTO's (the minimum is 40 of 120 m/s). The Cruise leg must start within
	 *  TaxiTestCruiseWaitSeconds of the Ascent. */
	constexpr double TaxiTestCruiseHoldSeconds = 55.0;
	constexpr float TaxiTestCruiseSlowShare = 0.4f;
	constexpr double TaxiTestCruiseWaitSeconds = 40.0;
	/** paxnow / paxtaxi: the ship must be docked this long after leaving the ground (s). Between the climb's end and the
	 *  leg's start (the Boarding-pass Check), and between the leg's end and the dock, at most this much fuel may go
	 *  (percent points). */
	constexpr double TaxiTestPaxDockSeconds = 600.0;
	constexpr float TaxiTestPaxCheckBurnMax = 0.5f;
	/** checkfull: the full-throttle Check's burn (percent points) and the least fuel at the leg's start. */
	constexpr float TaxiTestCheckBurnMin = 8.0f;
	constexpr float TaxiTestCheckBurnMax = 20.0f;
	constexpr float TaxiTestCheckMinFuel = 40.0f;
	/** drycruise / drytow: docked this long after leaving the ground (s). */
	constexpr double TaxiTestDryDockSeconds = 900.0;
	/** E4 fix: lateauto / overrun: the pilot takes over this far before the bar (m), holds this speed (m/s), and AUTO comes
	 *  back on this far before it (m). The overrun must stop within the full-brake distance past the bar plus this (m). */
	constexpr float TaxiTestLateTakeM = 60.0f;
	constexpr float TaxiTestLateSpeedMs = 5.4f;
	constexpr float TaxiTestLateHoldMs = 5.0f;
	constexpr float TaxiTestLateFullThrottleM = 6.0f;
	constexpr float TaxiTestLateAutoM = 18.0f;
	constexpr float TaxiTestOverrunAutoM = 3.0f;
	constexpr float TaxiTestLateHardAutoM = 11.0f;
	constexpr float TaxiTestOverrunSlackM = 2.0f;
	/** E4 2P fix: fast83 / fast87 hold these speeds (m/s), AUTO back on this far before the bar (m), and an overrun stops
	 *  under this past it (m). */
	constexpr float TaxiTestFast83Ms = 8.3f;
	constexpr float TaxiTestFast87Ms = 8.7f;
	constexpr float TaxiTestFastAutoM = 10.0f;
	constexpr float TaxiTestFastMaxPastM = 3.0f;
	/** The tail strikes at about 12 deg nose up on the wheels. */
	constexpr float TaxiTestTailStrikeDeg = 12.0f;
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
	/** stray: how far off the line the pilot drives before letting go (m). uturn/tap: where the pilot takes over (m along). */
	constexpr float TaxiTestStrayCrossM = 65.0f;
	constexpr float TaxiTestTakeoverAlongM = 150.0f;
	constexpr float TaxiTestUturnBackM = 60.0f;
	constexpr double TaxiTestTapSeconds = 0.3;
	constexpr float TaxiTestTapYoke = 0.45f;
	constexpr float TaxiTestEndShortM = 25.0f;
	constexpr double TaxiTestEndMaxSeconds = 120.0;
	constexpr float TaxiTestIdleBackstopSeconds = 20.0f;
	constexpr double TaxiTestTapWatchSeconds = 5.0;
	/** E3: hold: the test clears the takeoff this long after the stop at the bar if nobody has (s); the nose wheel may
	 *  creep at most this (m) while uncleared, and stops at most this far before the bar (m, HoldShortAutoGapM 1 plus
	 *  the stop); the wait before the clearance is at least this (s). */
	constexpr double TaxiTestHoldSeconds = 10.0;
	constexpr float TaxiTestHoldCreepM = 0.05f;
	constexpr float TaxiTestHoldMaxGapM = 2.0f;
	constexpr double TaxiTestHoldMinWaitSeconds = 2.5;
	/** E3: grass: where the pilot takes over (m along), the post line it steers down (field X, m), where it gives
	 *  AUTO the controls back (field Y, m), and how long on the grass before the speed must be down to the cap (s). */
	constexpr float TaxiTestGrassAlongM = 110.0f;
	constexpr float TaxiTestGrassPostX = 64.0f;
	constexpr float TaxiTestGrassEndY = -250.0f;
	constexpr double TaxiTestGrassSettleSeconds = 8.0;
	constexpr int32 TaxiTestGrassMinPosts = 3;
	constexpr float TaxiTestTapMaxHeadingDeg = 1.5f;
	/** After AUTO comes back on: the track may sit at most this far behind the progress at that moment (m; the slack is
	 *  10), the mains never go back past the gate (field X, m), and it must line up within this (s). */
	constexpr float TaxiTestRejoinBackMaxM = 10.5f;
	constexpr float TaxiTestRejoinMinFieldXM = -10.0f;
	constexpr double TaxiTestRejoinMaxSeconds = 150.0;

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
		// stray / uturn / tap
		int32 Phase = 0;
		double PhaseAt = 0.0;
		float PhaseHeading = 0.0f;
		FVector2D PhaseFrom = FVector2D::ZeroVector;
		double AutoOnAt = -1.0;
		float AutoOnAlong = 0.0f;
		float AutoOnProgress = 0.0f;
		float AutoOnCross = 0.0f;
		float AutoOnHeadingErr = 0.0f;
		float MinFieldXAfterAuto = 1.e9f;
		bool bStrayStopped = false;
		float StrayStopCross = 0.0f;
		float StrayHoldFromSpeed = 0.0f;
		float TapHeadingBefore = 0.0f;
		float TapMaxHeadingDeg = 0.0f;
		FString ScriptFail;
		// E3: the hold short, grass, launch steps
		double HoldAt = -1.0;
		float HoldAlong = 0.0f;
		float HoldMaxCreepM = 0.0f;
		double ClearSeenAt = -1.0;
		bool bHoldClearSent = false;
		double GrassSince = -1.0;
		float GrassSettledMaxMs = 0.0f;
		bool bGrassAtCap = false;
		FString StepsSeen;
		FString LastStepName;
		// E4 fix: lateauto / overrun
		float LateAutoSpeedMs = 0.0f;
		float LateAutoToBarM = 0.0f;
		// E4: the takeoff roll and the climb
		bool bSawRoll = false;
		bool bLaunchAutoOffSent = false;
		double ClimbSeenAt = -1.0;
		float MaxRenderPitchDeg = 0.0f;
		float MaxRenderAltitudeM = 0.0f;
		/** E6: the gear parts (legs and wheels, by mesh) shown at the taxi's start. */
		int32 GearPartsAtTaxi = 0;
		int32 GearShownAtTaxi = 0;
		// skip / launch
		bool bSkipSent = false;
		double SkipAt = -1.0;
		/** cruise0: when the Cruise leg started (the AUTO off and the debug hold), the slowest speed seen after it. */
		double CruiseHoldAt = -1.0;
		float CruiseMinSpeedMs = 1.0e6f;
		float CruiseSeatLever = 0.0f;
		double CruiseSeenAt = -1.0;
		/** paxnow / paxtaxi: the fuel when the climb ended (Flight first seen), at the leg's start and end, and at the dock. */
		float PaxFuelAfterClimb = -1.0f;
		float PaxFuelAtLegStart = -1.0f;
		float PaxFuelAtLegEnd = -1.0f;
		float PaxMinFuel = 1000.0f;
		bool bPaxWentDry = false;
		bool bPaxLegSeen = false;
		float PaxLegSeconds = 0.0f;
		/** checkfull / drycruise / drytow. */
		bool bFuelSetupDone = false;
		bool bFuelTugSeen = false;
		float FuelCaseMaxSpeedInCheck = 0.0f;
		float FuelCaseMinApproachSpeed = 1000.0f;
		double FuelCaseLegElapsed = -1.0;
		float FuelCaseLegBackstop = 0.0f;
		/** cruise0, then MissionJump Boarding: when, the hold's result line and pass, the fuel before the jump. */
		double CruiseJumpAt = -1.0;
		FString CruiseHoldLine;
		bool bCruiseHoldPass = false;
		float CruiseFuelBeforeJump = 0.0f;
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
			if (IConsoleVariable* Backstop = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Taxi.BackstopOverride")))
			{
				Backstop->Set(0.0f, ECVF_SetByConsole);
			}
			if (IConsoleVariable* Towerless = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Taxi.TowerlessClearSeconds")))
			{
				Towerless->Set(3.0f, ECVF_SetByConsole);
			}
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
			const float PitchDeg = AShipExteriorRoot::GetGroundLayerPitchDeg(Render);
			const FTransform Expected = Root.ComputeGroundLayerTransform(Render.GroundX, Render.GroundY, Render.GroundHeadingDeg, Render.AltitudeM, PitchDeg);
			const FTransform& Applied = Root.GetAppliedGroundLayerTransform();
			const FVector Contact = Root.GetGroundContactPointCm();
			// 2. Geometry: the field point under the mains is drawn at the contact point (independent of the formula's form);
			// E4: in the climb, AltitudeM straight down the field's up axis (as the ship sees it)
			const FQuat ShipOnField = FRotator(PitchDeg, Render.GroundHeadingDeg, 0.0f).Quaternion();
			const FVector MainsDrawn = Contact + ShipOnField.UnrotateVector(FVector(0.0, 0.0, -Render.AltitudeM * 100.0));
			const FVector UnderMains = Applied.TransformPosition(Contact + FVector(Render.GroundX * 100.0, Render.GroundY * 100.0, 0.0));
			const double Error = FMath::Max((Applied.GetLocation() - Expected.GetLocation()).Size(), (UnderMains - MainsDrawn).Size());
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

		/** E4 fix: the cases where the pilot drives toward the bar and AUTO comes back on late. */
		bool IsFastCase() const { return Case == TEXT("fast83") || Case == TEXT("fast87"); }
		float GetFastSpeedMs() const { return Case == TEXT("fast87") ? TaxiTestFast87Ms : TaxiTestFast83Ms; }
		bool IsLateAutoCase() const { return Case == TEXT("lateauto") || Case == TEXT("latehard") || Case == TEXT("overrun") || IsFastCase(); }

		/** E6: the landing gear's legs and wheels (static mesh actors attached to the hull, by mesh): how many, and shown. */
		static void CountGearParts(UWorld* InWorld, int32& OutParts, int32& OutShown)
		{
			OutParts = OutShown = 0;
			for (TActorIterator<AStaticMeshActor> It(InWorld); It; ++It)
			{
				const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
				const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
				if (Asset && It->GetAttachParentActor() && Asset->GetName().StartsWith(TEXT("SM_ShipExt_Gear")))
				{
					++OutParts;
					OutShown += It->IsHidden() ? 0 : 1;
				}
			}
		}

		bool IsLaunchPilotCase() const
		{
			return Case == TEXT("drive") || Case == TEXT("incursion") || Case == TEXT("laterotate") || Case == TEXT("stall");
		}

		/** E4: the scripted pilot on the runway and in the climb: full throttle, pull back at the ROTATE lamp (not in
		 *  laterotate), then the nose held at 25 deg (stall: full back for the first 8 s of the climb). */
		FShipPilotInput LaunchInput(const UShipNavComponent& Nav, const FShipNavNetState& S, double Now) const
		{
			FShipPilotInput Input;
			Input.Throttle = 1.0f;
			if (S.Mode == EShipNavMode::TakeoffRoll)
			{
				Input.Pitch = Case != TEXT("laterotate") && (Nav.IsRotateLampOn() || S.Attitude.Pitch > 0.5) ? TaxiTestRotatePull : 0.0f;
			}
			else if (Case == TEXT("stall") && ClimbSeenAt >= 0.0 && Now - ClimbSeenAt < TaxiTestStallPullSeconds)
			{
				Input.Pitch = 1.0f;
			}
			else
			{
				Input.Pitch = FMath::Clamp((TaxiTestClimbPitchDeg - static_cast<float>(S.Attitude.Pitch)) * TaxiTestClimbGain, -1.0f, 1.0f);
			}
			return Input;
		}

		void AutoOn(UShipNavComponent& Nav, APlayerController* PC, const FShipNavNetState& S, const UShipNavComponent::FShipTaxiStats& St, double Now)
		{
			AutoOnAt = Now;
			AutoOnAlong = St.LastAlongM;
			AutoOnProgress = St.ProgressM;
			AutoOnCross = St.LastCrossM;
			AutoOnHeadingErr = St.LastHeadingErrDeg;
			Nav.SetAutopilot(true, PC);
			UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: AUTO on at field (%.1f, %.1f) hdg %+.0f, %.0f m along, %+.1f m off, %+.0f deg, progress %.0f m"),
				*Case, S.GroundX, S.GroundY, S.GroundHeadingDeg, St.LastAlongM, St.LastCrossM, St.LastHeadingErrDeg, St.ProgressM);
		}

		/** stray / uturn / tap: the scripted pilot (ReceivePilotInput, as a client's packets) and AUTO back on. */
		void RunScript(UShipNavComponent& Nav, APlayerController* PC, const FShipNavNetState& S, const UShipNavComponent::FShipTaxiStats& St, double Now)
		{
			const double InPhase = Now - PhaseAt;
			auto Send = [&](float Roll, float Throttle)
			{
				FShipPilotInput Input;
				Input.Roll = Roll;
				Input.Throttle = Throttle;
				Nav.ReceivePilotInput(PC, Input);
			};
			auto SendBrake = [&]()
			{
				FShipPilotInput Input;
				Input.Pitch = 1.0f;
				Nav.ReceivePilotInput(PC, Input);
			};
			auto NextPhase = [&](int32 InPhaseIndex)
			{
				Phase = InPhaseIndex;
				PhaseAt = Now;
				PhaseHeading = S.GroundHeadingDeg;
				PhaseFrom = FVector2D(S.GroundX, S.GroundY);
				UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: phase %d at field (%.1f, %.1f) hdg %+.0f, %.1f m/s, %.0f m along, %+.1f m off"),
					*Case, Phase, S.GroundX, S.GroundY, S.GroundHeadingDeg, S.Speed, St.LastAlongM, St.LastCrossM);
			};
			if (AutoOnAt >= 0.0)
			{
				MinFieldXAfterAuto = FMath::Min(MinFieldXAfterAuto, static_cast<float>(S.GroundX));
			}

			if (Case == TEXT("stray"))
			{
				switch (Phase)
				{
				case 0:
					Nav.SetAutopilot(false, PC);
					NextPhase(1);
					break;
				case 1:	// straight on past the taxiway turn
					Send(0.0f, 0.4f);
					if (S.GroundX > 60.0f) { NextPhase(2); }
					break;
				case 2:	// swing right, away from taxiway A
					Send(0.5f, 0.4f);
					if (InPhase > 3.0) { NextPhase(3); }
					break;
				case 3:	// on and away until far off the line
					Send(0.0f, 0.4f);
					if (FMath::Abs(St.LastCrossM) > TaxiTestStrayCrossM) { StrayHoldFromSpeed = S.Speed; NextPhase(4); }
					else if (InPhase > 60.0) { ScriptFail = TEXT("never got 65 m off the line"); }
					break;
				case 4:	// hands off: the stray hold must stop her
					if (St.bStrayHold && S.Speed < 0.05f)
					{
						bStrayStopped = true;
						StrayStopCross = St.LastCrossM;
						NextPhase(5);
					}
					else if (InPhase > 30.0)
					{
						ScriptFail = FString::Printf(TEXT("hands off %+.0f m off the line: still %.1f m/s after 30 s (stray hold %s)"),
							St.LastCrossM, S.Speed, St.bStrayHold ? TEXT("on") : TEXT("off"));
					}
					break;
				case 5:
					if (InPhase > 2.0) { AutoOn(Nav, PC, S, St, Now); NextPhase(6); }
					break;
				default:
					break;
				}
			}
			else if (Case == TEXT("uturn"))
			{
				switch (Phase)
				{
				case 0:
					if (St.LastAlongM >= TaxiTestTakeoverAlongM) { NextPhase(1); }
					break;
				case 1:	// full right lock round
					Send(1.0f, 0.25f);
					if (FMath::Abs(FMath::FindDeltaAngleDegrees(PhaseHeading, S.GroundHeadingDeg)) > 170.0f) { NextPhase(2); }
					else if (InPhase > 60.0) { ScriptFail = TEXT("never turned round"); }
					break;
				case 2:	// back down taxiway A, holding the reversed heading
				{
					const float Back = FMath::FindDeltaAngleDegrees(S.GroundHeadingDeg, PhaseHeading);
					Send(FMath::Clamp(Back / 15.0f, -1.0f, 1.0f), 0.4f);
					if (FVector2D::Distance(PhaseFrom, FVector2D(S.GroundX, S.GroundY)) > TaxiTestUturnBackM) { AutoOn(Nav, PC, S, St, Now); NextPhase(3); }
					break;
				}
				default:
					break;
				}
			}
			else if (Case == TEXT("idle"))
			{
				switch (Phase)
				{
				case 0:
					Nav.SetAutopilot(false, PC);
					NextPhase(1);
					break;
				case 1:	// on the brake at the gate until the backstop takes over
					if (St.bBackstop)
					{
						AutoOnAt = Now;
						AutoOnAlong = St.LastAlongM;
						AutoOnProgress = St.ProgressM;
						AutoOnCross = St.LastCrossM;
						AutoOnHeadingErr = St.LastHeadingErrDeg;
						NextPhase(2);
					}
					else
					{
						SendBrake();
					}
					break;
				default:
					break;
				}
			}
			else if (Case == TEXT("end90"))
			{
				switch (Phase)
				{
				case 0:
					if (const FShipTaxiRoute* Route = AShipExteriorRoot::Get(Nav.GetWorld()) ? &AShipExteriorRoot::Get(Nav.GetWorld())->GetTaxiRoute() : nullptr)
					{
						if (St.LastAlongM >= Route->GetLength() - TaxiTestEndShortM) { NextPhase(1); }
					}
					break;
				case 1:	// full left lock until 90 deg off the runway
					Send(-1.0f, 0.2f);
					if (FMath::Abs(St.LastHeadingErrDeg) >= 90.0f) { NextPhase(2); }
					else if (InPhase > 30.0) { ScriptFail = TEXT("never got 90 deg off"); }
					break;
				case 2:	// stop there
					SendBrake();
					if (S.Speed < 0.05f) { NextPhase(3); }
					break;
				case 3:
					if (InPhase > 1.0) { AutoOn(Nav, PC, S, St, Now); NextPhase(4); }
					break;
				default:
					break;
				}
			}
			else if (Case == TEXT("grass"))
			{
				switch (Phase)
				{
				case 0:
					if (St.LastAlongM >= TaxiTestGrassAlongM) { Nav.SetAutopilot(false, PC); NextPhase(1); }
					break;
				case 1:	// the nose wheel down the right-hand post line at full throttle
				{
					const float Rad = FMath::DegreesToRadians(S.GroundHeadingDeg);
					const FVector2D Nose = FVector2D(S.GroundX, S.GroundY) + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * 10.0;
					const FVector2D To = FVector2D(TaxiTestGrassPostX, Nose.Y - 25.0) - Nose;
					const float AimHeading = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
					Send(FMath::Clamp(FMath::FindDeltaAngleDegrees(S.GroundHeadingDeg, AimHeading) / 15.0f, -1.0f, 1.0f), 1.0f);
					if (Nose.Y < TaxiTestGrassEndY) { AutoOn(Nav, PC, S, St, Now); NextPhase(2); }
					else if (InPhase > 90.0) { ScriptFail = TEXT("never got down the post line"); }
					break;
				}
				default:
					break;
				}
			}
			else if (Case == TEXT("tap"))
			{
				switch (Phase)
				{
				case 0:
					if (St.LastAlongM >= TaxiTestTakeoverAlongM) { TapHeadingBefore = St.LastHeadingErrDeg; NextPhase(1); }
					break;
				case 1:	// the tap
					Send(TaxiTestTapYoke, S.ThrottleLever);
					if (InPhase >= TaxiTestTapSeconds) { NextPhase(2); }
					break;
				case 2:	// hands on, yoke centred, the lever where AUTO had it
					Send(0.0f, S.ThrottleLever);
					TapMaxHeadingDeg = FMath::Max(TapMaxHeadingDeg, FMath::Abs(St.LastHeadingErrDeg));
					if (InPhase >= TaxiTestTapWatchSeconds) { AutoOn(Nav, PC, S, St, Now); NextPhase(3); }
					break;
				default:
					break;
				}
			}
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
			const bool bFuelCase = Case == TEXT("checkfull") || Case == TEXT("drycruise") || Case == TEXT("drytow");
			const bool bPaxCase = Case == TEXT("paxnow") || Case == TEXT("paxtaxi") || Case == TEXT("checkfull");
			const bool bLaunchNowFlow = Case == TEXT("launchnow") || Case == TEXT("cruise0") || Case == TEXT("paxnow") || bFuelCase;
			const bool bLaunchCase = Case == TEXT("launch") || Case == TEXT("paxtaxi") || bLaunchNowFlow;

			switch (Step)
			{
			case ETaxiTestStep::WaitWorld:
				if (InWorld->HasBegunPlay() && PC && PC->GetPawn() && Nav && Root && Now > 2.0)
				{
					Exec(InWorld, TEXT("EventBlowoutRoll off"));
					Exec(InWorld, TEXT("NavField off"));
					if (Case == TEXT("idle"))
					{
						Exec(InWorld, *FString::Printf(TEXT("ttm.Taxi.BackstopOverride %.0f"), TaxiTestIdleBackstopSeconds));
					}
					if (Case == TEXT("hold") || Case == TEXT("incursion"))
					{
						Exec(InWorld, TEXT("ttm.Taxi.TowerlessClearSeconds -1"));
					}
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
						Exec(InWorld, bPaxCase ? TEXT("MissionStart Passenger") : TEXT("MissionStart Cargo"));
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
					if (Case == TEXT("launch") || Case == TEXT("paxtaxi"))
					{
						Exec(InWorld, TEXT("MissionJump Launch"));
					}
					else if (bLaunchNowFlow)
					{
						// The key only works in Pre-flight Checks: end Boarding first, LaunchNow a second later (Go)
						Exec(InWorld, TEXT("ReadyToLaunch"));
					}
					else if (!Nav->DebugStartTaxi(TEXT("TaxiTest")))
					{
						Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL the taxi would not start (mode %d)"), *Case, static_cast<int32>(Nav->GetServerSimState().Mode)), false);
						break;
					}
					if (Case == TEXT("drive") || Case == TEXT("swerve") || Case == TEXT("stray") || Case == TEXT("uturn") || Case == TEXT("tap") || Case == TEXT("end90") || Case == TEXT("idle")
						|| Case == TEXT("incursion") || Case == TEXT("grass") || Case == TEXT("laterotate") || Case == TEXT("stall")
						|| Case == TEXT("lateauto") || Case == TEXT("latehard") || Case == TEXT("overrun") || Case == TEXT("fast83") || Case == TEXT("fast87"))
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

				if (bLaunchNowFlow && !bSkipSent && InStep > 1.0)
				{
					bSkipSent = true;
					Exec(InWorld, TEXT("LaunchNow"));
					StepAt = Now;
				}
				if (S.Mode == EShipNavMode::Taxi && !bSawTaxi)
				{
					bSawTaxi = true;
					TaxiStartAt = Now;
					CountGearParts(InWorld, GearPartsAtTaxi, GearShownAtTaxi);
					Next(ETaxiTestStep::Run, Now);
				}

				// The pilot's inputs (as a client's packets through ReceivePilotInput)
				if (S.Mode == EShipNavMode::Taxi && (Case == TEXT("drive") || Case == TEXT("incursion")))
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
				if (S.Mode == EShipNavMode::Taxi && (Case == TEXT("stray") || Case == TEXT("uturn") || Case == TEXT("tap") || Case == TEXT("end90") || Case == TEXT("idle") || Case == TEXT("grass")))
				{
					RunScript(*Nav, PC, S, St, Now);
					if (!ScriptFail.IsEmpty())
					{
						Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL %s"), *Case, *ScriptFail), false);
						break;
					}
				}
				// E3: the hold short (every case; who clears: Gibby Ground, else the test in hold), the speed on the grass, the
				// launch steps
				if (S.Mode == EShipNavMode::Taxi)
				{
					if (Nav->IsHoldingShort() || (HoldAt >= 0.0 && !St.bCrossedHoldShort))
					{
						if (HoldAt < 0.0)
						{
							HoldAt = Now;
							HoldAlong = St.LastAlongM;
							UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: holding short %.2f m before the bar (%.1f m along), %s"), *Case,
								Route.HoldShortAlongM - St.LastAlongM, St.LastAlongM, S.bAutopilot ? TEXT("AUTO") : TEXT("manual"));
						}
						if (!Nav->HasTakeoffClearance())
						{
							HoldMaxCreepM = FMath::Max(HoldMaxCreepM, FMath::Abs(St.LastAlongM - HoldAlong));
						}
						else if (ClearSeenAt < 0.0)
						{
							ClearSeenAt = Now;
							UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: cleared %.1f s after the stop at the bar (%s)"), *Case, Now - HoldAt,
								bHoldClearSent ? TEXT("by the test") : TEXT("Gibby Ground or the nav"));
						}
						if (Case == TEXT("hold") && !bHoldClearSent && !Nav->HasTakeoffClearance() && Now - HoldAt >= TaxiTestHoldSeconds)
						{
							bHoldClearSent = true;
							Nav->SetTakeoffClearance(true);
						}
					}
					// On the grass: once she is down to the cap (or after the settle time), she must stay under it
					if (St.bOnGrass)
					{
						GrassSince = GrassSince < 0.0 ? Now : GrassSince;
						bGrassAtCap |= S.Speed <= Nav->GetTaxiTuning().GrassMaxSpeedMs + 0.01f || Now - GrassSince >= TaxiTestGrassSettleSeconds;
						if (bGrassAtCap)
						{
							GrassSettledMaxMs = FMath::Max(GrassSettledMaxMs, S.Speed);
						}
					}
					else
					{
						GrassSince = -1.0;
						bGrassAtCap = false;
					}
				}
				if (Launch)
				{
					const FString StepName = ULaunchSequenceComponent::GetLaunchStepName(Launch->GetLaunchStep());
					if (StepName != LastStepName)
					{
						LastStepName = StepName;
						StepsSeen += StepName + TEXT(" ");
					}
				}
				// E4 fix: lateauto / overrun: the pilot takes over before the bar at a steady 5.4 m/s, AUTO back on late
				if (S.Mode == EShipNavMode::Taxi && IsLateAutoCase() && Route.HoldShortAlongM > 0.0f)
				{
					const float ToBar = Route.HoldShortAlongM - St.LastAlongM;
					if (Phase == 0 && ToBar <= TaxiTestLateTakeM)
					{
						Phase = 1;
						PhaseAt = Now;
						Nav->SetAutopilot(false, PC);
						UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: the pilot takes over %.1f m before the bar at %.1f m/s"), *Case, ToBar, S.Speed);
					}
					if (Phase == 1)
					{
						FShipPilotInput Input;
						float LineHeading = 0.0f;
						const FVector2D Aim = Route.GetPointAt(St.LastAlongM + 20.0f, &LineHeading);
						const float Rad = FMath::DegreesToRadians(S.GroundHeadingDeg);
						const FVector2D Nose = FVector2D(S.GroundX, S.GroundY) + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * 10.0;
						const FVector2D To = Aim - Nose;
						Input.Roll = FMath::Clamp(FMath::FindDeltaAngleDegrees(S.GroundHeadingDeg, FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X))) / 15.0f, -1.0f, 1.0f);
						const FShipTaxiTuning& TT = Nav->GetTaxiTuning();
						const bool bFast = IsFastCase();
						const float AutoAt = Case == TEXT("lateauto") ? TaxiTestLateAutoM : Case == TEXT("latehard") ? TaxiTestLateHardAutoM
							: bFast ? TaxiTestFastAutoM : TaxiTestOverrunAutoM;
						const float HoldMs = bFast ? GetFastSpeedMs() : TaxiTestLateHoldMs;
						const float TopMs = bFast ? HoldMs : TaxiTestLateSpeedMs;
						Input.Throttle = FMath::Clamp((HoldMs - TT.IdleCreepMs) / (TT.MaxSpeedMs - TT.IdleCreepMs) + 0.5f * (HoldMs - S.Speed), 0.0f, 1.0f);
						if (S.Speed > TopMs + 0.5f && (bFast || ToBar > AutoAt + TaxiTestLateFullThrottleM))
						{
							Input.Throttle = 0.0f;
							Input.Pitch = 0.8f;
						}
						else if (!bFast && ToBar <= AutoAt + TaxiTestLateFullThrottleM)
						{
							Input.Throttle = 1.0f;	// off the grass at full throttle, as in the 2P run
						}
						Nav->ReceivePilotInput(PC, Input);
						if (ToBar <= AutoAt)
						{
							Phase = 2;
							LateAutoSpeedMs = S.Speed;
							LateAutoToBarM = ToBar;
							Nav->SetAutopilot(true, PC);
							UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: AUTO back on %.1f m before the bar at %.2f m/s, throttle %.2f"), *Case, ToBar, S.Speed, S.Throttle);
						}
					}
				}
				// E4: the roll and the climb (the pilot cases fly them; the rest stay on AUTO)
				if (S.Mode == EShipNavMode::TakeoffRoll || S.Mode == EShipNavMode::Climb)
				{
					if (!bSawRoll)
					{
						bSawRoll = true;
						UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: lined up, the takeoff roll (AUTO %s, %d gear leg(s))"), *Case,
							S.bAutopilot ? TEXT("on") : TEXT("off"), Nav->GetLandingGearLegCount());
					}
					if (S.Mode == EShipNavMode::Climb && ClimbSeenAt < 0.0)
					{
						ClimbSeenAt = Now;
					}
					if (IsLaunchPilotCase())
					{
						if (!bLaunchAutoOffSent)
						{
							bLaunchAutoOffSent = true;
							Nav->SetAutopilot(false, PC);
						}
						Nav->ReceivePilotInput(PC, LaunchInput(*Nav, S, Now));
					}
				}
				if (R.IsGroundLaunchMode())
				{
					MaxRenderPitchDeg = FMath::Max(MaxRenderPitchDeg, static_cast<float>(R.Attitude.Pitch));
					MaxRenderAltitudeM = FMath::Max(MaxRenderAltitudeM, R.AltitudeM);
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
					if (S.Mode == EShipNavMode::TakeoffRoll || S.Mode == EShipNavMode::Climb)
					{
						UE_LOG(LogShipNav, Display, TEXT("TAXITEST    E4 %s | %5.1f m/s thr %.2f | nose %+5.1f deg | alt %6.1f m | gear %.2f | yoke %+.2f | felt %.2f g"),
							*UEnum::GetValueAsString(S.Mode).RightChop(14), S.Speed, S.Throttle, S.Attitude.Pitch, S.AltitudeM, Nav->GetGearRetract(), S.YokePitch,
							Nav->GetTakeoffStats().MaxFeltG);
					}
				}

				// The end: the nav left the ground (E4: the taxi, the roll and the climb; or never entered it, for launchnow)
				const bool bLeftTaxi = bSawTaxi && !S.IsGroundLaunchMode();
				const bool bNeverTaxied = !bSawTaxi && InStep > 1.0 && S.Mode != EShipNavMode::Parked && (!bLaunchNowFlow || bSkipSent);
				if (Step != ETaxiTestStep::After && (bLeftTaxi || bNeverTaxied))
				{
					TaxiEndAt = Now;
					Next(ETaxiTestStep::After, Now);
					break;
				}
				if (Step == ETaxiTestStep::After && bFuelCase)
				{
					RunFuelCase(InWorld, *Nav, PC, S, InStep);
					break;
				}
				if (Step == ETaxiTestStep::After && bPaxCase)
				{
					RunPaxToDock(InWorld, *Nav, S, InStep);
					break;
				}
				if (Step == ETaxiTestStep::After && Case == TEXT("cruise0"))
				{
					RunCruiseHold(InWorld, *Nav, PC, S, Now, InStep);
					break;
				}
				if (Step == ETaxiTestStep::After && InStep > (bLaunchCase ? TaxiTestLaunchAfterSeconds : 2.0))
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

		/** checkfull / drycruise / drytow (Jake's dome T1 playtest fuel bugs). */
		void RunFuelCase(UWorld* InWorld, UShipNavComponent& Nav, APlayerController* PC, const FShipNavNetState& S, double InStep)
		{
			const FShipNavLegInfo& Leg = Nav.GetLegInfo();
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(InWorld);
			const EMissionPhase MissionPhase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
			bPaxWentDry |= IsShipFuelDry(S);
			PaxMinFuel = FMath::Min(PaxMinFuel, S.FuelPercent);

			if (Case == TEXT("checkfull"))
			{
				// The Check: AUTO off, full throttle every frame (the seat's packets)
				if (S.Mode == EShipNavMode::Flight && MissionPhase == EMissionPhase::TicketCheck)
				{
					if (!bFuelSetupDone)
					{
						bFuelSetupDone = true;
						PaxFuelAfterClimb = S.FuelPercent;
						Nav.SetPilot(PC->GetPawn());
						Nav.SetAutopilot(false, PC);
						UE_LOG(LogShipNav, Display, TEXT("TAXITEST checkfull: the Check starts with %.1f%% fuel; full throttle, AUTO off"), S.FuelPercent);
					}
					FShipPilotInput Full;
					Full.Throttle = 1.0f;
					Nav.ReceivePilotInput(PC, Full);
					FuelCaseMaxSpeedInCheck = FMath::Max(FuelCaseMaxSpeedInCheck, S.Speed);
					return;
				}
				if (bFuelSetupDone && Leg.bLegActive)
				{
					const float Burn = PaxFuelAfterClimb - S.FuelPercent;
					const bool bPass = S.FuelPercent >= TaxiTestCheckMinFuel && Burn >= TaxiTestCheckBurnMin && Burn <= TaxiTestCheckBurnMax && !bPaxWentDry;
					Finish(FString::Printf(TEXT("LEVERTEST taxi%s %s full throttle for the whole Boarding-pass Check (top %.0f m/s): %.1f%% -> %.1f%% at the Cruise leg's start (%.0f s leg), the Check cost %.1f points (want %.0f-%.0f, at least %.0f%% left)"),
						*Case, bPass ? TEXT("PASS") : TEXT("FAIL"), FuelCaseMaxSpeedInCheck, PaxFuelAfterClimb, S.FuelPercent, Leg.LegSeconds, Burn,
						TaxiTestCheckBurnMin, TaxiTestCheckBurnMax, TaxiTestCheckMinFuel), bPass);
					return;
				}
				if (InStep > TaxiTestCruiseWaitSeconds + 90.0)
				{
					Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL no Boarding-pass Check then Cruise leg (phase %d, mode %s, setup %s)"), *Case,
						static_cast<int32>(MissionPhase), *UEnum::GetValueAsString(S.Mode), bFuelSetupDone ? TEXT("yes") : TEXT("no")), false);
				}
				return;
			}

			// drycruise / drytow: empty the tank at the leg's start or the approach's
			const bool bDryNow = Case == TEXT("drycruise") ? (Leg.bLegActive && S.Mode == EShipNavMode::Flight)
				: (S.Mode == EShipNavMode::Docking && S.DockPhase == EShipDockPhase::Approach);
			if (!bFuelSetupDone && bDryNow)
			{
				bFuelSetupDone = true;
				Exec(InWorld, TEXT("NavFuel 0"));
				UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: NavFuel 0 (mode %s, phase %d, %.0f m/s)"), *Case, *UEnum::GetValueAsString(S.Mode),
					static_cast<int32>(MissionPhase), S.Speed);
			}
			if (Leg.bLegActive)
			{
				FuelCaseLegBackstop = Leg.LegSeconds * 4.0f;
			}
			if (FuelCaseLegElapsed < 0.0 && Leg.LegEndServerTime > 0.0)
			{
				FuelCaseLegElapsed = Leg.LegEndServerTime - Leg.LegStartServerTime;
				UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: the leg ended after %.1f s at %.0f m/s"), *Case, FuelCaseLegElapsed, S.Speed);
			}
			if (S.Mode == EShipNavMode::Docking && S.DockPhase == EShipDockPhase::Approach)
			{
				FuelCaseMinApproachSpeed = FMath::Min(FuelCaseMinApproachSpeed, S.Speed);
			}
			bFuelTugSeen |= S.Mode == EShipNavMode::Docking && S.DockController == EShipDockController::Tug;

			const bool bDocked = S.Mode == EShipNavMode::Docked;
			if (!bDocked && InStep < TaxiTestDryDockSeconds)
			{
				return;
			}
			int32 TowLines = 0;
			int32 TowFee = 0;
			if (Director)
			{
				for (const FMissionFeeEntry& Fee : Director->GetFeeLedger())
				{
					// V4 (bcba075) moved the tow line to Accidents and recovery, with the other tug lines
					if (Fee.Reason.ToString() == TEXT("Towed in: out of fuel") && Fee.Category == EMissionFeeCategory::AirlockRecovery)
					{
						++TowLines;
						TowFee += Fee.Amount;
					}
				}
			}
			// drycruise: the dry leg must end on its distance, never the backstop
			const bool bLegOk = Case != TEXT("drycruise") || (FuelCaseLegElapsed > 0.0 && FuelCaseLegElapsed < FuelCaseLegBackstop - 1.0);
			const bool bPass = bFuelSetupDone && bDocked && bFuelTugSeen && TowLines == 1 && TowFee > 0 && bLegOk;
			Finish(FString::Printf(TEXT("LEVERTEST taxi%s %s %s %.0f s after the climb: tug %s, tow lines %d (%d), leg %.1f s (backstop %.0f s), slowest in the approach %.1f m/s, fuel %.1f%%"),
				*Case, bPass ? TEXT("PASS") : TEXT("FAIL"), bDocked ? TEXT("docked") : TEXT("NOT DOCKED"), InStep, bFuelTugSeen ? TEXT("yes") : TEXT("NO"),
				TowLines, TowFee, FuelCaseLegElapsed, FuelCaseLegBackstop, FuelCaseMinApproachSpeed, S.FuelPercent), bPass);
		}

		/** paxnow / paxtaxi (dome T1 fuel bug): AUTO flies the passenger run to the dock; the fuel is watched on the way. */
		void RunPaxToDock(UWorld* InWorld, UShipNavComponent& Nav, const FShipNavNetState& S, double InStep)
		{
			const FShipNavLegInfo& Leg = Nav.GetLegInfo();
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(InWorld);
			const EMissionPhase MissionPhase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
			PaxMinFuel = FMath::Min(PaxMinFuel, S.FuelPercent);
			bPaxWentDry |= IsShipFuelDry(S);
			if (PaxFuelAfterClimb < 0.0f && S.Mode == EShipNavMode::Flight)
			{
				PaxFuelAfterClimb = S.FuelPercent;
				UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: in Flight (phase %d) with %.1f%% fuel"), *Case, static_cast<int32>(MissionPhase), S.FuelPercent);
			}
			if (Leg.bLegActive && !bPaxLegSeen)
			{
				bPaxLegSeen = true;
				PaxFuelAtLegStart = S.FuelPercent;
				PaxLegSeconds = Leg.LegSeconds;
				UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: Cruise leg %.0f s starts with %.1f%% fuel"), *Case, Leg.LegSeconds, S.FuelPercent);
			}
			if (bPaxLegSeen && !Leg.bLegActive && PaxFuelAtLegEnd < 0.0f)
			{
				PaxFuelAtLegEnd = S.FuelPercent;
				UE_LOG(LogShipNav, Display, TEXT("TAXITEST %s: the leg ends with %.1f%% fuel"), *Case, S.FuelPercent);
			}

			const bool bDocked = S.Mode == EShipNavMode::Docked;
			if (!bDocked && InStep < TaxiTestPaxDockSeconds)
			{
				return;
			}
			// What the tank should read: the launch's share and one leg's budget, nothing for the phases around the leg
			FShipNavTuning Defaults;
			const float Expected = Defaults.StartFuelPercent - Defaults.LaunchFuelPercent - Defaults.LegFuelPercentOnAuto;
			const bool bCheckFree = PaxFuelAfterClimb >= 0.0f && PaxFuelAtLegStart >= 0.0f && PaxFuelAfterClimb - PaxFuelAtLegStart <= TaxiTestPaxCheckBurnMax;
			// After the leg (In-flight Events, the approach, the back-in) AUTO burns nothing either
			const bool bAfterLegFree = PaxFuelAtLegEnd >= 0.0f && PaxFuelAtLegEnd - S.FuelPercent <= TaxiTestPaxCheckBurnMax;
			const bool bPass = bDocked && !bPaxWentDry && S.FuelPercent > 0.0f && bCheckFree && bAfterLegFree;
			Finish(FString::Printf(TEXT("LEVERTEST taxi%s %s %s %.0f s after the climb (phase %d): fuel after the climb %.1f%%, at the leg's start %.1f%% (%.0f s leg), at its end %.1f%%, at the dock %.1f%% (the code defaults give %.0f%% = %.0f - %.0f launch - %.0f leg), lowest %.1f%%, %s"),
				*Case, bPass ? TEXT("PASS") : TEXT("FAIL"), bDocked ? TEXT("docked") : TEXT("NOT DOCKED"), InStep, static_cast<int32>(MissionPhase),
				PaxFuelAfterClimb, PaxFuelAtLegStart, PaxLegSeconds, PaxFuelAtLegEnd, S.FuelPercent, Expected, Defaults.StartFuelPercent,
				Defaults.LaunchFuelPercent, Defaults.LegFuelPercentOnAuto, PaxMinFuel, bPaxWentDry ? TEXT("WENT DRY") : TEXT("never dry")), bPass);
		}

		/** cruise0 (E6 follow-up): AUTO off and NavInput 0 0 0 0 at the Cruise leg's start, the seat's packets at AUTO's lever
		 *  every frame after it; the leg must not end on AUTO's schedule. */
		void RunCruiseHold(UWorld* InWorld, UShipNavComponent& Nav, APlayerController* PC, const FShipNavNetState& S, double Now, double InStep)
		{
			const FShipNavLegInfo& Leg = Nav.GetLegInfo();
			const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(InWorld);
			const EMissionPhase MissionPhase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
			// Item 2 of the E6 follow-up: then a debug jump back to Boarding must park her as at MissionStart (fuel kept)
			if (CruiseJumpAt >= 0.0)
			{
				if (Now - CruiseJumpAt >= 1.0)
				{
					const UShipNavComponent::FShipTakeoffStats& Tk = Nav.GetTakeoffStats();
					const bool bFresh = S.Mode == EShipNavMode::Parked && S.Distance == 0.0f && S.bAutopilot && !Leg.bLegActive
						&& Leg.AscentStartServerTime == 0.0 && !Leg.bAscentFromClimb && Tk.StartServerTime < 0.0 && Nav.GetTaxiStats().StartServerTime < 0.0
						&& Nav.GetKnockedEdgePosts().Num() == 0 && FMath::IsNearlyEqual(S.FuelPercent, CruiseFuelBeforeJump, 0.01f);
					Finish(FString::Printf(TEXT("%s | jump back to Boarding: %s, mode %s, distance %.0f m, %s, Ascent clock %.1f (from climb %s), fuel %.1f%% (was %.1f%%)"),
						*CruiseHoldLine, bFresh ? TEXT("fresh") : TEXT("NOT FRESH"), *UEnum::GetValueAsString(S.Mode).RightChop(14), S.Distance,
						S.bAutopilot ? TEXT("AUTO on") : TEXT("AUTO off"), Leg.AscentStartServerTime, Leg.bAscentFromClimb ? TEXT("yes") : TEXT("no"),
						S.FuelPercent, CruiseFuelBeforeJump), bCruiseHoldPass && bFresh);
				}
				return;
			}
			if (CruiseHoldAt < 0.0)
			{
				const bool bInLeg = S.Mode == EShipNavMode::Flight && Leg.bLegActive && MissionPhase == EMissionPhase::Cruise;
				if (bInLeg && CruiseSeenAt < 0.0)
				{
					CruiseSeenAt = Now;
				}
				// A second into the leg: the rail has set AUTO's lever (the first frame still has the climb's full lever)
				if (bInLeg && Now - CruiseSeenAt >= 1.0)
				{
					CruiseHoldAt = Now;
					// On the rail the lever is AUTO's: where a seated pilot's lever sits when AUTO goes off
					CruiseSeatLever = S.ThrottleLever;
					Nav.SetAutopilot(false, PC);
					Exec(InWorld, TEXT("NavInput 0 0 0 0"));
					UE_LOG(LogShipNav, Display, TEXT("TAXITEST cruise0: Cruise leg %.0f m over %.0f s; AUTO off, NavInput 0 0 0 0, the seat keeps sending lever %.2f"),
						Leg.LegLength, Leg.LegSeconds, CruiseSeatLever);
				}
				else if (InStep > TaxiTestCruiseWaitSeconds)
				{
					Finish(FString::Printf(TEXT("LEVERTEST taxi%s FAIL no Cruise leg %.0f s after the Ascent (mode %s, phase %d)"), *Case,
						TaxiTestCruiseWaitSeconds, *UEnum::GetValueAsString(S.Mode), static_cast<int32>(MissionPhase)), false);
				}
				return;
			}

			// A seated pilot who never touched the lever: the seat sends AUTO's lever every frame (APilotSeat::Tick)
			FShipPilotInput SeatInput;
			SeatInput.Throttle = CruiseSeatLever;
			Nav.ReceivePilotInput(PC, SeatInput);

			const double Held = Now - CruiseHoldAt;
			if (Held > 10.0)
			{
				CruiseMinSpeedMs = FMath::Min(CruiseMinSpeedMs, S.Speed);
			}
			const bool bLegOver = !Leg.bLegActive || MissionPhase != EMissionPhase::Cruise;
			if (bLegOver || Held >= TaxiTestCruiseHoldSeconds)
			{
				const float Travelled = S.Distance - Leg.LegStartDistance;
				bCruiseHoldPass = !bLegOver && CruiseSeatLever > 0.1f && S.Speed <= TaxiTestCruiseSlowShare * Leg.AutoCruiseSpeedMs && !S.bAutopilot && S.Throttle <= 0.01f;
				CruiseHoldLine = FString::Printf(TEXT("LEVERTEST taxi%s %s held %.1f s in Cruise at throttle 0 (the seat at lever %.2f): leg %s, phase %d, speed %.1f m/s (min %.1f, AUTO %.0f), real throttle %.2f, lever %.2f, %s, %.0f of %.0f m flown (AUTO leg %.0f s)"),
					*Case, bCruiseHoldPass ? TEXT("PASS") : TEXT("FAIL"), Held, CruiseSeatLever, Leg.bLegActive ? TEXT("still running") : TEXT("ENDED"),
					static_cast<int32>(MissionPhase), S.Speed, CruiseMinSpeedMs, Leg.AutoCruiseSpeedMs, S.Throttle, S.ThrottleLever, S.bAutopilot ? TEXT("AUTO on") : TEXT("AUTO off"),
					Travelled, Leg.LegLength, Leg.LegSeconds);
				CruiseFuelBeforeJump = S.FuelPercent;
				CruiseJumpAt = Now;
				Exec(InWorld, TEXT("MissionJump Boarding"));
			}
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

			// E3, every AUTO run that reached the bar: it stopped there, waited for the clearance, crossed cleared, lined up,
			// kept off the grass and the posts, and never kicked the cabin
			const AShipExteriorRoot* E3Root = AShipExteriorRoot::Get(Nav.GetWorld());
			const float Bar = E3Root ? E3Root->GetTaxiRoute().HoldShortAlongM : -1.0f;
			const float HoldGap = Bar - HoldAlong;
			const double Waited = ClearSeenAt >= 0.0 && HoldAt >= 0.0 ? ClearSeenAt - HoldAt : -1.0;
			const bool bHoldOk = St.bHeldShort && HoldAt >= 0.0 && HoldGap > 0.0f && HoldGap <= TaxiTestHoldMaxGapM && HoldMaxCreepM <= TaxiTestHoldCreepM
				&& Waited >= TaxiTestHoldMinWaitSeconds;
			const bool bEventsOk = St.EventLog.Contains(TEXT("StoppedAtHoldShort")) && St.EventLog.Contains(TEXT("CrossedHoldShort 1"))
				&& St.EventLog.Contains(TEXT("LinedUp"));
			const bool bCleanAuto = St.GrassCount == 0 && St.PostHits == 0 && St.TurnKicks == 0 && St.SeamTicks > 0
				&& St.MaxFeltG < Nav.GetFeltTuning().CalmG;
			if (Case == TEXT("auto") || Case == TEXT("hold") || Case == TEXT("launch"))
			{
				bPass &= bHoldOk && bEventsOk && bCleanAuto && !St.bCrossedUncleared;
			}
			const FString E3Line = FString::Printf(TEXT(" | E3: held %s %.2f m before the bar (crept %.3f m), cleared %.1f s after the stop%s, crossed %s; grass %d (settled max %.2f m/s), posts %d (knocked %d), seams %d, bumps %d, kicks %d, felt max %.2f g; events: %s"),
				St.bHeldShort ? TEXT("yes") : TEXT("no"), HoldAt >= 0.0 ? HoldGap : -1.0f, HoldMaxCreepM, Waited, bHoldClearSent ? TEXT(" (by the test)") : TEXT(""),
				!St.bCrossedHoldShort ? TEXT("no") : St.bCrossedUncleared ? TEXT("UNCLEARED") : TEXT("cleared"),
				St.GrassCount, GrassSettledMaxMs, St.PostHits, Nav.GetKnockedEdgePosts().Num(), St.SeamTicks, St.GrassBumps, St.TurnKicks, St.MaxFeltG, *St.EventLog);
			// E4: every case that lined up flew off: the roll, lift-off on the runway, no tail strike, the gear up, the top
			const UShipNavComponent::FShipTakeoffStats& TS = Nav.GetTakeoffStats();
			const FShipTakeoffTuning& K = Nav.GetTakeoffTuning();
			const bool bFlewOff = St.EventLog.Contains(TEXT("LinedUp"));
			const double ClimbSeconds = TS.LiftOffAt >= 0.0 && TS.TopAt >= 0.0 ? TS.TopAt - TS.LiftOffAt : -1.0;
			const float BandShare = TS.SecondsClimbing > 0.0f ? TS.SecondsInBand / TS.SecondsClimbing : 0.0f;
			const FString& Ev = St.EventLog;
			if (bFlewOff)
			{
				bPass &= bSawRoll && TS.RollStartedAt >= 0.0 && TS.LiftOffAt >= 0.0 && TS.TopAt >= 0.0 && TS.GearUpAt >= 0.0 && TS.LiftOffRunwayLeftM > 0.0f
					&& TS.MaxGroundPitchDeg < TaxiTestTailStrikeDeg && TS.MaxFeltG <= TaxiTestMaxLaunchFeltG && !TS.bClimbBackstop
					&& TS.EndReason.Contains(TEXT("top of the climb")) && MaxRenderAltitudeM >= K.ClimbTopAltitudeM - 50.0f
					&& Ev.Contains(TEXT("RollStarted")) && Ev.Contains(TEXT("RotateSpeed")) && Ev.Contains(TEXT("LiftOff")) && Ev.Contains(TEXT("GearUp"));
				const bool bPilotFlies = IsLaunchPilotCase();
				if (!bPilotFlies)
				{
					// AUTO: on time, in the band, nothing rough
					bPass &= !TS.bLateRotate && TS.StallCount == 0 && Ev.Contains(TEXT("Rotated 1")) && BandShare >= TaxiTestClimbMinBandShare
						&& ClimbSeconds >= TaxiTestClimbMinSeconds && ClimbSeconds <= TaxiTestClimbMaxSeconds && TS.LiftOffSpeedMs >= K.RotateSpeedMs * 0.9f
						&& TS.LiftOffRunwayLeftM > K.LateRotateRunwayM;
				}
				else if (Case == TEXT("drive") || Case == TEXT("incursion"))
				{
					bPass &= !TS.bLateRotate && TS.StallCount == 0 && Ev.Contains(TEXT("Rotated 1")) && !TS.bRollBackstop;
				}
			}
			// E6: the gear shown at the gate (the taxi's start), every part hidden once up (art Review 5: no wheel wells)
			int32 GearPartsNow = 0;
			int32 GearShownNow = 0;
			CountGearParts(Nav.GetWorld(), GearPartsNow, GearShownNow);
			if (bFlewOff && GearPartsAtTaxi > 0)
			{
				bPass &= GearShownAtTaxi == GearPartsAtTaxi && GearPartsNow == GearPartsAtTaxi && GearShownNow == 0;
			}
			const FString GearLine = FString::Printf(TEXT(" | E6 gear: %d of %d parts shown at the gate, %d of %d shown now (%s)"),
				GearShownAtTaxi, GearPartsAtTaxi, GearShownNow, GearPartsNow, *UEnum::GetValueAsString(S.Mode).RightChop(14));
			const FString E4Line = !bFlewOff ? FString(TEXT(" | E4: no takeoff roll")) : FString::Printf(
				TEXT(" | E4: roll %.1f s %.0f m, rotate at %.1f s, lift-off %.1f m/s with %.0f m left (late %s), nose on the wheels max %.1f deg; climb %.1f s, %.0f %% in the band, steepest %.1f deg, %d stall(s); top %.0f m (render max %.0f m, nose %.1f deg); felt max %.2f g; gear legs %d%s%s; punch over field (%.0f, %.0f) m, top over (%.0f, %.0f) m; steps: %s"),
				TS.RollStartedAt >= 0.0 && TS.LiftOffAt >= 0.0 ? TS.LiftOffAt - TS.RollStartedAt : -1.0, TS.RolledM,
				TS.RotatedAt >= 0.0 && TS.RollStartedAt >= 0.0 ? TS.RotatedAt - TS.RollStartedAt : -1.0, TS.LiftOffSpeedMs, TS.LiftOffRunwayLeftM,
				TS.bLateRotate ? TEXT("YES") : TEXT("no"), TS.MaxGroundPitchDeg, ClimbSeconds, 100.0f * BandShare, TS.MaxClimbPitchDeg, TS.StallCount,
				S.AltitudeM, MaxRenderAltitudeM, MaxRenderPitchDeg, TS.MaxFeltG, Nav.GetLandingGearLegCount(),
				TS.bRollBackstop ? TEXT(", ROLL BACKSTOP") : TEXT(""), TS.bClimbBackstop ? TEXT(", CLIMB BACKSTOP") : TEXT(""),
				TS.PunchFieldM.X, TS.PunchFieldM.Y, TS.TopFieldM.X, TS.TopFieldM.Y, *StepsSeen);

			// E5: the sky transition (AShipExteriorRoot's sky half; this test runs on the listen server, which draws it too)
			FString E5Line = TEXT(" | E5: no exterior root");
			if (E3Root)
			{
				const AShipExteriorRoot::FShipSkyStats& Sky = E3Root->GetSkyStats();
				const bool bSwapCase = Case == TEXT("launch") || Case == TEXT("launchnow");
				const bool bPieces = Sky.bFieldSky && Sky.bWhiteOutVolume && Sky.bPunchShell;
				if (bFlewOff)
				{
					bPass &= bPieces && Sky.ClimbSamples > 0 && Sky.MaxClimbDrop <= 0.001f && Sky.PeakAlpha >= TaxiTestSwapMinWhite;
				}
				if (bSwapCase)
				{
					bPass &= bPieces && Sky.bStarfield && Sky.Swaps >= 1 && Sky.SwapMinAlpha >= TaxiTestSwapMinWhite && E3Root->GetWhiteOutAlpha() <= 0.0f
						&& Sky.OriginActors > 0 && Sky.MaxOriginExtentCm > 0.0f && Sky.MaxOriginExtentCm <= Sky.StarfieldRadiusCm
						&& Sky.FieldFogAndLightsShownInSpace == 0;
				}
				E5Line = FString::Printf(TEXT(" | E5: pieces dome %s, starfield %s (r %.0f cm), white-out %s, shell %s, origin %d; white peak %.2f, climb drop %.3f (%d samples), swaps %d at white %.2f, white now %.2f; sky field %.2f s, space %.2f s; origin max %.0f cm; field fog and lights %d (shown in space %d frames), other fog and lights %d"),
					Sky.bFieldSky ? TEXT("yes") : TEXT("NO"), Sky.bStarfield ? TEXT("yes") : TEXT("NO"), Sky.StarfieldRadiusCm, Sky.bWhiteOutVolume ? TEXT("yes") : TEXT("NO"),
					Sky.bPunchShell ? TEXT("yes") : TEXT("NO"), Sky.OriginActors, Sky.PeakAlpha, Sky.MaxClimbDrop, Sky.ClimbSamples, Sky.Swaps,
					Sky.Swaps > 0 ? Sky.SwapMinAlpha : -1.0f, E3Root->GetWhiteOutAlpha(), E3Root->GetFieldSkySeconds(), E3Root->GetSpaceSkySeconds(), Sky.MaxOriginExtentCm,
					Sky.FieldFogAndLights, Sky.FieldFogAndLightsShownInSpace, Sky.UntaggedFogAndLights);
			}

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
			else if (Case == TEXT("stray") || Case == TEXT("uturn"))
			{
				const float BackM = AutoOnProgress - St.MinAlongSinceAutoM;
				const double AutoSeconds = St.EndServerTime - AutoOnAt;
				const bool bStrayOk = Case != TEXT("stray") || (bStrayStopped && St.StrayHoldCount > 0);
				bPass &= bSawTaxi && bLinedUp && !St.bBackstop && AutoOnAt >= 0.0 && St.RejoinCount > 0 && bStrayOk
					&& BackM <= TaxiTestRejoinBackMaxM && MinFieldXAfterAuto >= TaxiTestRejoinMinFieldXM && AutoSeconds <= TaxiTestRejoinMaxSeconds;
				Extra = FString::Printf(TEXT(", AUTO on at %.0f m along %+.1f m off %+.0f deg (progress %.0f m): lined up %.1f s later, track min %.1f m along (%.1f m behind the progress), mains min field X %.1f m, %d rejoin(s)%s"),
					AutoOnAlong, AutoOnCross, AutoOnHeadingErr, AutoOnProgress, AutoSeconds, St.MinAlongSinceAutoM, BackM, MinFieldXAfterAuto, St.RejoinCount,
					Case == TEXT("stray") ? *FString::Printf(TEXT(", stray hold %s from %.1f m/s at %+.1f m off (%d)"), bStrayStopped ? TEXT("stopped her") : TEXT("NEVER stopped her"),
						StrayHoldFromSpeed, StrayStopCross, St.StrayHoldCount) : TEXT(""));
			}
			else if (Case == TEXT("idle"))
			{
				const double AutoSeconds = St.EndServerTime - AutoOnAt;
				const bool bHardLimit = St.EndReason.Contains(TEXT("hard limit"));
				bPass &= bSawTaxi && bLinedUp && St.bBackstop && !bHardLimit && AutoOnAt >= 0.0 && AutoSeconds < St.HardLimitSeconds;
				Extra = FString::Printf(TEXT(", backstop at %.0f s (%.0f m along): hard limit %.0f s, AUTO lined up %.1f s later, ended by \"%s\""),
					AutoOnAt - TaxiStartAt, AutoOnAlong, St.HardLimitSeconds, AutoSeconds, *St.EndReason);
			}
			else if (Case == TEXT("end90"))
			{
				const double AutoSeconds = St.EndServerTime - AutoOnAt;
				const bool bHardLimit = St.EndReason.Contains(TEXT("hard limit"));
				bPass &= bSawTaxi && bLinedUp && !St.bBackstop && !bHardLimit && AutoOnAt >= 0.0 && St.RejoinCount > 0 && AutoSeconds <= TaxiTestEndMaxSeconds;
				Extra = FString::Printf(TEXT(", AUTO on at %.0f m along %+.1f m off %+.0f deg: lined up %.1f s later at %.0f m along, %d rejoin(s), ended by \"%s\""),
					AutoOnAlong, AutoOnCross, AutoOnHeadingErr, AutoSeconds, St.LastAlongM, St.RejoinCount, *St.EndReason);
			}
			else if (Case == TEXT("hold"))
			{
				bPass &= bSawTaxi && bLinedUp && !St.bBackstop && Waited <= TaxiTestHoldSeconds + 0.5;
			}
			else if (Case == TEXT("incursion"))
			{
				bPass &= bSawTaxi && !St.bBackstop && St.bCrossedHoldShort && St.bCrossedUncleared && !St.bHeldShort
					&& St.EventLog.Contains(TEXT("CrossedHoldShort 0")) && St.EventLog.Contains(TEXT("LinedUp"));
			}
			else if (Case == TEXT("grass"))
			{
				// Every knocked post once, on the right-hand line, and the events match
				bool bPostsOk = Nav.GetKnockedEdgePosts().Num() == St.PostHits && St.PostHits >= TaxiTestGrassMinPosts;
				TSet<uint16> Unique;
				for (const uint16 Index : Nav.GetKnockedEdgePosts())
				{
					bool bAlready = false;
					Unique.Add(Index, &bAlready);
					bPostsOk &= !bAlready && E3Root && FMath::Abs(E3Root->GetEdgePostFieldM(Index).X - TaxiTestGrassPostX) < 0.5;
				}
				int32 HitEvents = 0;
				for (int32 From = St.EventLog.Find(TEXT("HitEdgePost")); From != INDEX_NONE;
					From = St.EventLog.Find(TEXT("HitEdgePost"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From + 1))
				{
					++HitEvents;
				}
				const float Cap = Nav.GetTaxiTuning().GrassMaxSpeedMs;
				bPass &= bSawTaxi && bLinedUp && !St.bBackstop && Phase >= 2 && St.GrassCount > 0 && bPostsOk && HitEvents == St.PostHits
					&& GrassSettledMaxMs > 0.0f && GrassSettledMaxMs <= Cap + 0.01f && St.EventLog.Contains(TEXT("EnteredGrass"))
					&& St.EventLog.Contains(TEXT("LeftGrass")) && St.GrassBumps > 0;
				Extra = FString::Printf(TEXT(", %d post event(s), posts %s"), HitEvents, bPostsOk ? TEXT("ok") : TEXT("WRONG"));
			}
			else if (Case == TEXT("tap"))
			{
				bPass &= bSawTaxi && bLinedUp && !St.bBackstop && Phase >= 3 && TapMaxHeadingDeg <= TaxiTestTapMaxHeadingDeg;
				Extra = FString::Printf(TEXT(", tap at %.0f m: heading %+.2f deg before, at most %.2f deg off the line in the %.0f s after"),
					TaxiTestTakeoverAlongM, TapHeadingBefore, TapMaxHeadingDeg, TaxiTestTapWatchSeconds);
			}
			else if (Case == TEXT("skip"))
			{
				bPass &= bSkipSent && TaxiEndAt >= 0.0 && TaxiEndAt - SkipAt < 0.1;
				Extra = FString::Printf(TEXT(", skipped %.2f s after the call"), TaxiEndAt - SkipAt);
			}
			else if (IsLateAutoCase())
			{
				const float FullBrake = Nav.GetTaxiTuning().BrakeDecelMs2;
				const bool bSetupOk = Phase >= 2 && LateAutoSpeedMs >= (IsFastCase() ? GetFastSpeedMs() : TaxiTestLateSpeedMs) - 0.5f;
				const float BarM = E3Root ? E3Root->GetTaxiRoute().HoldShortAlongM : 0.0f;
				if (IsFastCase())
				{
					// Stop before the bar when the full brake can (from where AUTO came on), else overrun and stop under 3 m past
					const bool bCanStop = LateAutoSpeedMs * LateAutoSpeedMs / (2.0f * FullBrake) <= LateAutoToBarM - 0.1f;
					const float PastM = St.bAutoOverrun ? St.OverrunStopAlongM - BarM : -1.0f;
					bPass &= bSawTaxi && bLinedUp && bSetupOk && !St.bCrossedUncleared && !St.EventLog.Contains(TEXT("CrossedHoldShort 0"))
						&& (bCanStop ? (St.bHeldShort && !St.bAutoOverrun)
							: (St.bAutoOverrun && St.bOverrunReleased && St.EventLog.Contains(TEXT("CrossedHoldShort 2")) && PastM >= 0.0f && PastM <= TaxiTestFastMaxPastM));
					Extra = FString::Printf(TEXT(", the full brake %s (needs %.1f m), %s"), bCanStop ? TEXT("can stop her") : TEXT("cannot stop her"),
						LateAutoSpeedMs * LateAutoSpeedMs / (2.0f * FullBrake),
						St.bAutoOverrun ? *FString::Printf(TEXT("stopped %.1f m past the bar (at most %.1f)"), PastM, TaxiTestFastMaxPastM)
						: *FString::Printf(TEXT("held %s"), St.bHeldShort ? TEXT("short") : TEXT("NO")));
				}
				else if (Case == TEXT("lateauto") || Case == TEXT("latehard"))
				{
					bPass &= bSawTaxi && bLinedUp && bSetupOk && St.bHeldShort && (Case != TEXT("latehard") || St.AutoHardStops >= 1) && !St.bAutoOverrun && !St.bCrossedUncleared
						&& St.EventLog.Contains(TEXT("CrossedHoldShort 1")) && St.EventLog.Contains(TEXT("StoppedAtHoldShort"));
				}
				else
				{
					const float PastM = St.OverrunStopAlongM - (E3Root ? E3Root->GetTaxiRoute().HoldShortAlongM : 0.0f);
					const float MaxPastM = LateAutoSpeedMs * LateAutoSpeedMs / (2.0f * FullBrake) + TaxiTestOverrunSlackM;
					bPass &= bSawTaxi && bLinedUp && bSetupOk && St.bAutoOverrun && !St.bCrossedUncleared && St.bOverrunReleased
						&& St.EventLog.Contains(TEXT("CrossedHoldShort 2")) && !St.EventLog.Contains(TEXT("CrossedHoldShort 0"))
						&& St.OverrunStoppedAt >= 0.0 && PastM >= 0.0f && PastM <= MaxPastM;
					Extra = FString::Printf(TEXT(", stopped %.1f m past the bar (at most %.1f)"), PastM, MaxPastM);
				}
				Extra += FString::Printf(TEXT(", AUTO back on %.1f m before the bar at %.2f m/s: %d hard stop(s), brake max %.2f m/s^2, felt max %.2f g, kicks %d, crossed %s"),
					LateAutoToBarM, LateAutoSpeedMs, St.AutoHardStops, St.MaxAutoBrakeMs2, St.MaxFeltG, St.TurnKicks,
					St.bAutoOverrun ? TEXT("OVERRUN (2)") : St.bCrossedUncleared ? TEXT("UNCLEARED (0)") : TEXT("cleared"));
			}
			else if (Case == TEXT("laterotate"))
			{
				bPass &= bSawTaxi && bLinedUp && TS.bLateRotate && Ev.Contains(TEXT("Rotated 0")) && !Ev.Contains(TEXT("Rotated 1")) && TS.StallCount == 0;
			}
			else if (Case == TEXT("stall"))
			{
				bPass &= bSawTaxi && bLinedUp && !TS.bLateRotate && TS.StallCount >= 1 && Ev.Contains(TEXT("Stall 1")) && Ev.Contains(TEXT("Stall 0"))
					&& TS.MaxClimbPitchDeg <= K.ClimbBandMaxDeg + K.StallMarginDeg + 1.0f;
			}
			else if (Case == TEXT("launch"))
			{
				const bool bStepsOk = StepsSeen.Contains(TEXT("Taxi HoldShort LineUp TakeoffRoll Climb Punch"));
				bPass &= bSawTaxi && bLinedUp && bTookOff && bStepsOk;
				Extra = FString::Printf(TEXT(", takeoff %s, exterior %s, step %s, steps seen: %s"), bTookOff ? TEXT("yes") : TEXT("NO"),
					Launch ? *ULaunchSequenceComponent::GetExteriorName(Launch->GetExterior()) : TEXT("?"),
					Launch ? *ULaunchSequenceComponent::GetLaunchStepName(Launch->GetLaunchStep()) : TEXT("?"), *StepsSeen);
			}
			else if (Case == TEXT("launchnow"))
			{
				bPass = bAir && !bSawTaxi && bTookOff;
				Extra = FString::Printf(TEXT(", taxied %s, takeoff %s"), bSawTaxi ? TEXT("YES") : TEXT("no"), bTookOff ? TEXT("yes") : TEXT("NO"));
			}
			Finish(FString::Printf(TEXT("LEVERTEST taxi%s %s %.1f s, %.0f m driven, max %.1f m/s, line max %.2f m (end %+.2f m, %+.1f deg, %.1f m along), %.3f g sideways, %.3f g braking, root error %.2f/%.2f cm, now %s%s%s"),
				*Case, bPass ? TEXT("PASS") : TEXT("FAIL"), TaxiSeconds, St.OdometerM, St.MaxSpeedMs, St.MaxCrossM, St.LastCrossM, St.LastHeadingErrDeg,
				St.LastAlongM, St.MaxLateralMs2 / 9.81f, St.MaxBrakeMs2 / 9.81f, MaxRootErrorCm, MaxActorErrorCm, *UEnum::GetValueAsString(S.Mode).RightChop(14),
				St.bBackstop ? TEXT(", BACKSTOP") : TEXT(""), *(Extra + E3Line + E4Line + E5Line + GearLine)), bPass);
		}
	};

	void TaxiTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() == 0)
		{
			UE_LOG(LogShipNav, Warning, TEXT("ttm.TaxiTest <auto|drive|swerve|skip|launch|launchnow|stray|uturn|tap|end90|idle|hold|incursion|grass|laterotate|stall|lateauto|latehard|overrun|fast83|fast87|cruise0|paxnow|paxtaxi|checkfull|drycruise|drytow> [quit]"));
			return;
		}
		const bool bQuit = Args.Num() > 1 && Args[1].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		FTaxiTestRun::Active() = MakeUnique<FTaxiTestRun>(World, Args[0], bQuit);
	}

	static FAutoConsoleCommandWithWorldAndArgs GTaxiTestCommand(
		TEXT("ttm.TaxiTest"),
		TEXT("Headless Earth launch taxi test on the server: ttm.TaxiTest <auto|drive|swerve|skip|launch|launchnow|stray|uturn|tap|end90|idle|hold|incursion|grass|laterotate|stall|lateauto|latehard|overrun|fast83|fast87|cruise0|paxnow|paxtaxi|checkfull|drycruise|drytow> [quit]. Logs TAXITEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TaxiTestCommand));
}

#endif // !UE_BUILD_SHIPPING
