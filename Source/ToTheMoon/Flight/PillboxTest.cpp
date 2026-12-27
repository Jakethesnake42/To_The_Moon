// Copyright Epic Games, Inc. All Rights Reserved.

// Headless Pillbox P1 test (not in Shipping), gameplay-coder: ttm.PillboxTest <solo|host|client> [quit]
// (Tools/Tests/flight/pillbox_headless.sh). Every process forces UPG_Pillbox on (ttm.Upgrade.Force pillbox on).
//   solo    the host alone: pilot and copilot look limits unchanged; man it (seated, capsule shrunk in the hatch well,
//           not outside, look limits -5..85 and free yaw, ladder down); look round (the bubble follows at 120 deg/s,
//           pitch clamped); the collar stop aft; drop out (on the floor under the hatch, full capsule, ladder rolls up
//           after 2 s); a blackout while seated (down under the hatch, revived); MissionStart Cargo, man it, LaunchNow
//           (the off-block): still seated, not outside, Air full a few seconds into the flight.
//   host    the listen host with a client (players 2): sees the client gunner (shrunk capsule, the bubble following the
//           client's aim), its own man refused ("occupied"), the seat free when the client drops, mans and drops itself,
//           then sees the seat freed and the ladder rolled up when the client disconnects while seated.
//   client  mans it, looks to yaw 90, checks its own limits, the collar stop aft, drops out, mans again and quits seated.
// One "PILLBOXTEST PASS|FAIL" line at the end of each process; PILLBOXTEST ok / BAD lines per check.

#if !UE_BUILD_SHIPPING

#include "Flight/PillboxTurret.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/CopilotSeat.h"
#include "Flight/PilotSeat.h"
#include "Flight/CrewJumpSeat.h"
#include "EVA/OutsideStateComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreMisc.h"

namespace TTMPillboxTestLocal
{
	constexpr double PillboxTestTimeoutSeconds = 420.0;

	struct FPillboxTestRun
	{
		TWeakObjectPtr<UWorld> World;
		FString Role;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		int32 Step = 0;
		double StepStart = 0.0;
		double WaitUntil = 0.0;
		double StartReal = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bForced = false;
		float Value = 0.0f;

		static TUniquePtr<FPillboxTestRun>& Active() { static TUniquePtr<FPillboxTestRun> Run; return Run; }

		FPillboxTestRun(UWorld* InWorld, const FString& InRole, bool bInQuit) : World(InWorld), Role(InRole), bQuit(bInQuit)
		{
			StartReal = FPlatformTime::Seconds();
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FPillboxTestRun::Tick));
		}
		~FPillboxTestRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogPillbox, Display, TEXT("PILLBOXTEST %s %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *Role, *What);
		}

		bool Finish()
		{
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogPillbox, Display, TEXT("PILLBOXTEST %s %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Role, Checks, Bad);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		void Exec(UWorld& W, const TCHAR* Command)
		{
			UE_LOG(LogPillbox, Display, TEXT("PILLBOXTEST exec %s: %s"), *Role, Command);
			if (APlayerController* PC = W.GetFirstPlayerController())
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Next(double Now, double Wait = 0.0)
		{
			++Step;
			StepStart = Now;
			WaitUntil = Now + Wait;
		}

		static float CapsuleHalf(const APawn* Pawn)
		{
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			return Character && Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : -1.0f;
		}

		static bool IsOutside(const APawn* Pawn)
		{
			const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Pawn);
			return Outside && Outside->IsOutside();
		}

		/** The turret frame Z (cm) of a pawn's capsule bottom: 0 = the cabin floor is -370. */
		static float FloorGapCm(const APillboxTurret& Turret, const APawn* Pawn)
		{
			const FVector Local = Turret.GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
			return Local.Z - CapsuleHalf(Pawn) + 370.0f;
		}

		/** Seats PC in Seat for a moment and reads its camera limits (yaw half range around the facing, pitch). */
		bool ReadSeatLimits(APilotSeat* Seat, APlayerController* PC, float& OutYawHalf, float& OutPitchMin, float& OutPitchMax)
		{
			FText Refusal;
			if (!Seat || !PC || !Seat->ServerSit(PC, Refusal) || !PC->PlayerCameraManager)
			{
				return false;
			}
			const APlayerCameraManager* Cam = PC->PlayerCameraManager;
			OutYawHalf = 0.5f * (Cam->ViewYawMax - Cam->ViewYawMin);
			OutPitchMin = Cam->ViewPitchMin;
			OutPitchMax = Cam->ViewPitchMax;
			Seat->ServerLeave(TEXT("PillboxTest"));
			return true;
		}

		bool Tick(float)
		{
			// The client's command runs in its start world: the game world is the one in play now (after the travel)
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
				bForced = false;
			}
			UWorld* W = World.Get();
			const double Now = FPlatformTime::Seconds();
			if (!W)
			{
				return true;
			}
			if (Now - StartReal > PillboxTestTimeoutSeconds)
			{
				Check(false, FString::Printf(TEXT("timed out at step %d"), Step));
				return Finish();
			}
			if (!bForced && W->GetTimeSeconds() > 1.0)
			{
				bForced = true;
				Exec(*W, TEXT("ttm.Upgrade.Force pillbox on"));
			}
			APlayerController* PC = W->GetFirstPlayerController();
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			APillboxTurret* Turret = APillboxTurret::Get(W);
			if (W->GetTimeSeconds() < 4.0 || !Me || Now < WaitUntil)
			{
				return true;
			}
			if (!Turret && W->GetNetMode() != NM_Client)
			{
				// A level not yet placed (Tools/Tests/flight/place_pillbox.py): the server puts one on the cap for the test
				Turret = SpawnOnCap(*W);
				Check(Turret != nullptr, FString::Printf(TEXT("no APillboxTurret in the level: spawned one on the cap (%s)"), Turret ? TEXT("ok") : TEXT("no cap either")));
				if (!Turret)
				{
					return Finish();
				}
				WaitUntil = Now + 1.0;
				return true;
			}
			if (!Turret)
			{
				if (Now - StartReal > 60.0)
				{
					Check(false, TEXT("no APillboxTurret arrived on the client"));
					return Finish();
				}
				return true;
			}
			if (Role == TEXT("solo"))
			{
				return TickSolo(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("measure"))
			{
				return TickMeasure(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("host"))
			{
				return TickHost(*W, *PC, Me, *Turret, Now);
			}
			return TickClient(*W, *PC, Me, *Turret, Now);
		}

		static APillboxTurret* SpawnOnCap(UWorld& W)
		{
			for (TActorIterator<AStaticMeshActor> It(&W); It; ++It)
			{
				const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
				if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == TEXT("SM_ShipExt_PillboxCap"))
				{
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					return W.SpawnActor<APillboxTurret>(APillboxTurret::StaticClass(), It->GetActorTransform(), Params);
				}
			}
			return nullptr;
		}

		/** The bubble turned to Yaw within Tolerance. */
		static bool BubbleAt(const APillboxTurret& Turret, float Yaw, float Tolerance)
		{
			return FMath::Abs(FMath::FindDeltaAngleDegrees(Turret.GetShownBubbleYawDeg(), Yaw)) <= Tolerance;
		}

		void LookTurret(APlayerController& PC, const APillboxTurret& Turret, float Yaw, float Pitch)
		{
			PC.SetControlRotation((Turret.GetActorQuat() * FRotator(Pitch, Yaw, 0.0f).Quaternion()).Rotator());
		}

		bool TickSolo(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			const float FullHalf = Me->GetClass()->GetDefaultObject<ACharacter>() && Me->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()
				? Me->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 96.0f;
			switch (Step)
			{
			case 0:
			{
				// The pilot and copilot seats keep their limits (the free yaw is the gunner seat's alone)
				APilotSeat* Pilot = nullptr;
				ACopilotSeat* Copilot = nullptr;
				for (TActorIterator<APilotSeat> It(&W); It; ++It)
				{
					if (!Pilot && !It->IsCopilotSeat() && !It->IsDockingStation() && !Cast<ACrewJumpSeat>(*It))
					{
						Pilot = *It;
					}
					if (ACopilotSeat* AsCopilot = Cast<ACopilotSeat>(*It); AsCopilot && !AsCopilot->IsDockingStation())
					{
						Copilot = AsCopilot;
					}
				}
				float Yaw = 0.0f, PMin = 0.0f, PMax = 0.0f;
				const bool bPilot = ReadSeatLimits(Pilot, &PC, Yaw, PMin, PMax);
				Check(bPilot && FMath::IsNearlyEqual(Yaw, 120.0f, 0.5f) && FMath::IsNearlyEqual(PMin, -60.0f, 0.5f) && FMath::IsNearlyEqual(PMax, 50.0f, 0.5f),
					FString::Printf(TEXT("pilot seat limits: yaw +-%.1f, pitch %.1f..%.1f (want +-120, -60..50)"), Yaw, PMin, PMax));
				const bool bCopilot = ReadSeatLimits(Copilot, &PC, Yaw, PMin, PMax);
				Check(bCopilot && FMath::IsNearlyEqual(Yaw, 110.0f, 0.5f) && FMath::IsNearlyEqual(PMin, -45.0f, 0.5f) && FMath::IsNearlyEqual(PMax, 50.0f, 0.5f),
					FString::Printf(TEXT("copilot seat limits: yaw +-%.1f, pitch %.1f..%.1f (want +-110, -45..50)"), Yaw, PMin, PMax));
				Next(Now, 1.0);
				return true;
			}
			case 1:
				Check(Turret.IsFittedHere() && Seat, FString::Printf(TEXT("forced on: fitted %s, seat %s"), Turret.IsFittedHere() ? TEXT("yes") : TEXT("no"), Seat ? TEXT("yes") : TEXT("no")));
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 1.5);
				return true;
			case 2:
			{
				const APlayerCameraManager* Cam = PC.PlayerCameraManager;
				Check(Turret.GetGunner() == Me && Seat->IsLocalPilot(), FString::Printf(TEXT("manned: %s"), *Turret.DescribeState()));
				Check(FMath::IsNearlyEqual(CapsuleHalf(Me), Seat->SeatedCapsuleHalfHeight, 0.5f) && !IsOutside(Me),
					FString::Printf(TEXT("capsule half height %.0f in the hatch well (turret Z %.0f), outside %s"), CapsuleHalf(Me),
						Turret.GetActorTransform().InverseTransformPosition(Me->GetActorLocation()).Z, IsOutside(Me) ? TEXT("yes") : TEXT("no")));
				Check(Cam && FMath::IsNearlyEqual(Cam->ViewPitchMin, -5.0f, 0.1f) && FMath::IsNearlyEqual(Cam->ViewPitchMax, 85.0f, 0.1f)
					&& Cam->ViewYawMin <= 0.01f && Cam->ViewYawMax >= 359.9f,
					FString::Printf(TEXT("gunner limits: pitch %.1f..%.1f, yaw %.1f..%.1f (want -5..85, free)"), Cam ? Cam->ViewPitchMin : 0.0f,
						Cam ? Cam->ViewPitchMax : 0.0f, Cam ? Cam->ViewYawMin : 0.0f, Cam ? Cam->ViewYawMax : 0.0f));
				Check(Turret.IsLadderDown(), TEXT("the ladder is down while manned"));
				LookTurret(PC, Turret, 90.0f, 30.0f);
				Next(Now, 0.3);
				return true;
			}
			case 3:
				// 0.3 s at 120 deg/s: part of the way (not snapped)
				Check(Turret.GetShownBubbleYawDeg() > 5.0f && Turret.GetShownBubbleYawDeg() < 60.0f,
					FString::Printf(TEXT("bubble turning toward 90 at 120 deg/s: %.1f after 0.3 s"), Turret.GetShownBubbleYawDeg()));
				Next(Now, 1.5);
				return true;
			case 4:
			{
				float AimYaw = 0.0f, AimPitch = 0.0f;
				Turret.GetAimDeg(AimYaw, AimPitch);
				Check(BubbleAt(Turret, 90.0f, 1.0f) && FMath::IsNearlyEqual(Turret.GetShownBarrelPitchDeg(), 30.0f, 1.0f),
					FString::Printf(TEXT("look right and up: bubble %.1f, barrels %.1f (want 90, 30)"), Turret.GetShownBubbleYawDeg(), Turret.GetShownBarrelPitchDeg()));
				LookTurret(PC, Turret, 270.0f, -30.0f);
				Next(Now, 3.0);
				return true;
			}
			case 5:
			{
				float AimYaw = 0.0f, AimPitch = 0.0f;
				Turret.GetAimDeg(AimYaw, AimPitch);
				Check(BubbleAt(Turret, 270.0f, 1.0f) && FMath::IsNearlyEqual(AimPitch, -5.0f, 0.2f) && FMath::IsNearlyEqual(Turret.GetShownBarrelPitchDeg(), -5.0f, 1.0f),
					FString::Printf(TEXT("look round to the left and down: bubble %.1f, aim pitch %.1f, barrels %.1f (want 270, -5, -5)"),
						Turret.GetShownBubbleYawDeg(), AimPitch, Turret.GetShownBarrelPitchDeg()));
				LookTurret(PC, Turret, 180.0f, 0.0f);
				Next(Now, 2.5);
				return true;
			}
			case 6:
				Check(BubbleAt(Turret, 180.0f, 1.0f) && FMath::IsNearlyEqual(Turret.GetShownBarrelPitchDeg(), 14.0f, 0.5f) && Turret.IsCollarStopShown(),
					FString::Printf(TEXT("the collar aft: bubble %.1f, barrels %.1f, COLLAR %s (want 180, 14, yes)"), Turret.GetShownBubbleYawDeg(),
						Turret.GetShownBarrelPitchDeg(), Turret.IsCollarStopShown() ? TEXT("yes") : TEXT("no")));
				LookTurret(PC, Turret, 150.0f, 0.0f);
				Next(Now, 1.5);
				return true;
			case 7:
				Check(FMath::IsNearlyEqual(Turret.GetShownBarrelPitchDeg(), 0.0f, 0.5f) && !Turret.IsCollarStopShown(),
					FString::Printf(TEXT("30 deg off aft the barrels go level: %.1f, COLLAR %s"), Turret.GetShownBarrelPitchDeg(), Turret.IsCollarStopShown() ? TEXT("yes") : TEXT("no")));
				Exec(W, TEXT("Pillbox drop"));
				Next(Now, 0.5);
				return true;
			case 8:
				Check(Turret.GetGunner() == nullptr && FMath::IsNearlyEqual(CapsuleHalf(Me), FullHalf, 0.5f) && FMath::Abs(FloorGapCm(Turret, Me)) < 15.0f && Turret.IsLadderDown(),
					FString::Printf(TEXT("dropped out: gunner %s, capsule %.0f (full %.0f), %.0f cm off the floor, ladder %s (still down)"),
						Turret.GetGunner() ? TEXT("seated") : TEXT("none"), CapsuleHalf(Me), FullHalf, FloorGapCm(Turret, Me), Turret.IsLadderDown() ? TEXT("down") : TEXT("rolled")));
				Next(Now, 2.5);
				return true;
			case 9:
				Check(!Turret.IsLadderDown(), TEXT("the ladder rolled up 2 s later"));
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 1.5);
				return true;
			case 10:
			{
				UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me);
				Check(Turret.GetGunner() == Me, TEXT("manned again for the blackout"));
				if (Vitals)
				{
					// A debug blackout with full Air wakes a moment later: the down checks are read straight away
					Vitals->ServerBlackOut(ECrewDeathCause::Debug, TEXT("PillboxTest"));
				}
				FText Refusal;
				const bool bCan = Turret.CanStartUse(&PC, Refusal);
				Check(Vitals && Vitals->IsDown() && Turret.GetGunner() == nullptr && !bCan,
					FString::Printf(TEXT("blacked out while seated: down %s, gunner %s, the cord refused \"%s\""), (Vitals && Vitals->IsDown()) ? TEXT("yes") : TEXT("no"),
						Turret.GetGunner() ? TEXT("seated") : TEXT("none"), *Refusal.ToString()));
				Next(Now, 1.0);
				return true;
			}
			case 11:
			{
				UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me);
				const FVector Local = Turret.GetActorTransform().InverseTransformPosition(Me->GetActorLocation());
				Check(Turret.GetGunner() == nullptr && Local.Z < -250.0f && FVector2D(Local.X, Local.Y).Size() < 120.0f,
					FString::Printf(TEXT("after the blackout: gunner %s, landed under the hatch at turret (%.0f, %.0f, %.0f)"), Turret.GetGunner() ? TEXT("seated") : TEXT("none"),
						Local.X, Local.Y, Local.Z));
				if (Vitals)
				{
					Vitals->ServerRevive(TEXT("PillboxTest"));
				}
				Next(Now, 3.0);
				return true;
			}
			case 12:
				Exec(W, TEXT("MissionStart Cargo"));
				Next(Now, 3.0);
				return true;
			case 13:
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 1.5);
				return true;
			case 14:
				Check(Turret.GetGunner() == Me, TEXT("manned on the pad before the off-block"));
				Exec(W, TEXT("LaunchNow"));
				Next(Now, 8.0);
				return true;
			case 15:
			{
				const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me);
				FCrewVitalsView View;
				const bool bView = Vitals && Vitals->GetView(View);
				Check(Turret.GetGunner() == Me && !IsOutside(Me) && bView && View.Air >= 99.0f,
					FString::Printf(TEXT("8 s after the off-block: gunner %s (no shuttle), outside %s, Air %.0f"), Turret.GetGunner() == Me ? TEXT("still me") : TEXT("gone"),
						IsOutside(Me) ? TEXT("yes") : TEXT("no"), bView ? View.Air : -1.0f));
				Exec(W, TEXT("Pillbox drop"));
				Next(Now, 0.5);
				return true;
			}
			default:
				return Finish();
			}
		}

		/** PillboxMeasure through a full field with the gunner up: the readout's lines are checked by the script. */
		bool TickMeasure(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(&W);
			const EAsteroidFieldState State = Field ? Field->GetFieldState() : EAsteroidFieldState::None;
			switch (Step)
			{
			case 0:
				Exec(W, TEXT("EventBlowoutRoll off"));
				Exec(W, TEXT("ttm.Field.Gentle off"));
				Exec(W, TEXT("NavFieldGod on"));
				Exec(W, TEXT("NavField on"));
				Exec(W, TEXT("MissionStart Cargo"));
				Exec(W, TEXT("PillboxMeasure on"));
				Next(Now, 2.0);
				return true;
			case 1:
				Exec(W, TEXT("Pillbox man"));
				Exec(W, TEXT("ReadyToLaunch"));
				Next(Now, 1.5);
				return true;
			case 2:
				Check(Turret.GetGunner() == Me && APillboxTurret::IsMeasureOn(), TEXT("measure: manned, PillboxMeasure on"));
				Exec(W, TEXT("LaunchNow"));
				Next(Now, 1.0);
				return true;
			case 3:
				if (State == EAsteroidFieldState::Planned)
				{
					Exec(W, TEXT("NavFieldNow"));
					Next(Now, 1.0);
				}
				else if (Now - StepStart > 120.0)
				{
					Check(false, TEXT("measure: no field planned 120 s after LaunchNow"));
					return Finish();
				}
				return true;
			case 4:
				if (State == EAsteroidFieldState::Active)
				{
					Check(true, TEXT("measure: the field is active"));
					// The gunner looks forward and a little up the whole time (the readout is about the rocks, not the aim)
					LookTurret(PC, Turret, 0.0f, 10.0f);
					Next(Now);
				}
				else if (Now - StepStart > 20.0)
				{
					Check(false, TEXT("measure: the field never went active"));
					return Finish();
				}
				return true;
			case 5:
				if (State != EAsteroidFieldState::Active)
				{
					Check(State == EAsteroidFieldState::Passed, FString::Printf(TEXT("measure: the field passed after %.0f s"), Now - StepStart));
					Exec(W, TEXT("PillboxMeasure off"));
					Next(Now, 0.5);
				}
				else if (Now - StepStart > 160.0)
				{
					Exec(W, TEXT("PillboxMeasure off"));
					Check(true, TEXT("measure: 160 s of field (stopped there)"));
					Next(Now, 0.5);
				}
				return true;
			default:
				return Finish();
			}
		}

		bool TickHost(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			const AGameStateBase* GameState = W.GetGameState();
			const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
			APawn* Gunner = Turret.GetGunner();
			const bool bClientGunner = Gunner && Gunner != Me;
			switch (Step)
			{
			case 0:
				if (Players >= 2 && bClientGunner)
				{
					Check(FMath::IsNearlyEqual(CapsuleHalf(Gunner), 40.0f, 0.5f) && !IsOutside(Gunner),
						FString::Printf(TEXT("the client mans it: capsule %.0f on the host, outside %s"), CapsuleHalf(Gunner), IsOutside(Gunner) ? TEXT("yes") : TEXT("no")));
					Next(Now);
				}
				return true;
			case 1:
				// The client looks to yaw 90: the replicated aim, then the bubble on the host
				if (BubbleAt(Turret, 90.0f, 2.0f))
				{
					Check(true, FString::Printf(TEXT("the bubble follows the client's aim on the host: %s (%.1f s)"), *Turret.DescribeState(), Now - StepStart));
					FText Refusal;
					const bool bCan = Turret.CanStartUse(&PC, Refusal);
					Check(!bCan && Refusal.ToString().Contains(TEXT("occupied")), FString::Printf(TEXT("host tries the cord: refused \"%s\""), *Refusal.ToString()));
					Next(Now);
				}
				else if (Now - StepStart > 20.0 || !bClientGunner)
				{
					Check(false, FString::Printf(TEXT("the bubble never followed the client's aim: %s"), *Turret.DescribeState()));
					Next(Now);
				}
				return true;
			case 2:
				if (!Gunner)
				{
					Check(true, TEXT("the client dropped out: the seat is free on the host"));
					Exec(W, TEXT("Pillbox man"));
					Next(Now, 1.5);
				}
				return true;
			case 3:
				Check(Turret.GetGunner() == Me, FString::Printf(TEXT("the host takes it: %s"), *Turret.DescribeState()));
				Exec(W, TEXT("Pillbox drop"));
				Next(Now, 0.5);
				return true;
			case 4:
				if (bClientGunner)
				{
					Check(true, TEXT("the client mans it again"));
					Next(Now);
				}
				return true;
			case 5:
				if (!Gunner || Players < 2)
				{
					if (!Gunner)
					{
						Check(true, FString::Printf(TEXT("the client disconnected seated: the seat is free (players %d)"), Players));
						Next(Now, 2.6);
					}
				}
				return true;
			case 6:
				Check(!Turret.IsLadderDown() && Turret.GetGunner() == nullptr, FString::Printf(TEXT("2 s later the ladder is up: %s"), *Turret.DescribeState()));
				Next(Now);
				return true;
			default:
				return Finish();
			}
		}

		bool TickClient(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			switch (Step)
			{
			case 0:
				if (Turret.IsFittedHere() && Seat && W.GetTimeSeconds() > 8.0)
				{
					Exec(W, TEXT("Pillbox man"));
					Next(Now, 1.0);
				}
				return true;
			case 1:
				if (Seat->IsLocalPilot())
				{
					const APlayerCameraManager* Cam = PC.PlayerCameraManager;
					Check(FMath::IsNearlyEqual(CapsuleHalf(Me), Seat->SeatedCapsuleHalfHeight, 0.5f),
						FString::Printf(TEXT("seated on the client, capsule %.0f"), CapsuleHalf(Me)));
					Check(Cam && FMath::IsNearlyEqual(Cam->ViewPitchMin, -5.0f, 0.1f) && FMath::IsNearlyEqual(Cam->ViewPitchMax, 85.0f, 0.1f) && Cam->ViewYawMax >= 359.9f,
						TEXT("the client's limits: -5..85, free yaw"));
					Next(Now);
				}
				else if (Now - StepStart > 10.0)
				{
					Check(false, TEXT("never seated on the client"));
					return Finish();
				}
				return true;
			case 2:
				LookTurret(PC, Turret, 90.0f, 20.0f);
				if (Now - StepStart > 6.0)
				{
					Check(BubbleAt(Turret, 90.0f, 1.0f), FString::Printf(TEXT("the client's own bubble at 90: %.1f"), Turret.GetShownBubbleYawDeg()));
					Next(Now);
				}
				return true;
			case 3:
				LookTurret(PC, Turret, 180.0f, 0.0f);
				if (Now - StepStart > 2.5)
				{
					Check(FMath::IsNearlyEqual(Turret.GetShownBarrelPitchDeg(), 14.0f, 0.5f) && Turret.IsCollarStopShown(),
						FString::Printf(TEXT("the collar aft on the client: barrels %.1f, COLLAR %s"), Turret.GetShownBarrelPitchDeg(), Turret.IsCollarStopShown() ? TEXT("yes") : TEXT("no")));
					Exec(W, TEXT("Pillbox drop"));
					Next(Now, 1.0);
				}
				return true;
			case 4:
				if (!Turret.GetGunner())
				{
					Check(FMath::Abs(FloorGapCm(Turret, Me)) < 20.0f && !Seat->IsLocalPilot(),
						FString::Printf(TEXT("dropped out on the client: %.0f cm off the floor, capsule %.0f"), FloorGapCm(Turret, Me), CapsuleHalf(Me)));
					Next(Now, 4.0);
				}
				else if (Now - StepStart > 10.0)
				{
					Check(false, TEXT("the drop never arrived"));
					Next(Now);
				}
				return true;
			case 5:
				// The host takes it and drops in this time: man again once it is free
				if (!Turret.GetGunner() && Now - StepStart > 1.0)
				{
					Exec(W, TEXT("Pillbox man"));
					Next(Now, 3.0);
				}
				return true;
			case 6:
				Check(Seat->IsLocalPilot(), TEXT("manned again: disconnecting while seated"));
				return Finish();
			default:
				return Finish();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs PillboxTestCommand(
		TEXT("ttm.PillboxTest"),
		TEXT("Headless Pillbox P1 test: ttm.PillboxTest <solo|host|client> [quit]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Role = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("solo"));
			FPillboxTestRun::Active() = MakeUnique<FPillboxTestRun>(World, Role, Args.Contains(TEXT("quit")));
		}));
}

#endif // !UE_BUILD_SHIPPING
