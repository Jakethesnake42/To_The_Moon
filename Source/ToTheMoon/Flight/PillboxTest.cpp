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
//   measure [seed <n>]  PillboxMeasure through a full field on AUTO (NavField on seed <n>): MROCK / MFIELD lines.
// physics-netcode's roles:
//   aimhost / aimclient  the watchers' aim playback: the client gunner runs a scripted sweep (through 0/360, stops, a
//           one-tick step whose first 3 sends are dropped), the host watches; then the host runs it and the client
//           watches. Each watcher checks the bubble's smoothness (stall and jump frames) against the old rule (120 deg/s
//           at the newest aim), the settle after each stop and that the last aim arrives. Run with lag on both ends.
//   latehost / lateclient  a late joiner while the host is seated (the bubble at once where the host aims, the small
//           capsule, the ladder down), the host travelling seated (servertravel), then quitting seated.
//   phases  the seated capsule through the real Earth launch (off-block, taxi, roll, climb, white-out), a door blowout,
//           rock hits and a scripted roll: seated, held, small, not outside, inside the ship volume, in the cabin's air.
//   collide a pawn standing on the dome while it turns (not carried round), walking through a barrel (not blocked) and
//           into the dome (blocked), the pawn's own sweeps through a barrel and into the dome (EVA moves the same way).
//   wrap    the tether's lines to spacewalkers passing the pillbox: none cut the collar or dome, no length jumps, the
//           bubble turning changes nothing; with the pillbox off, the cap as before.
// gameplay-coder's review-fix roles:
//   use     (solo) E through the real Use path: man at the cord, drop out with E; a blackout with no Air while seated (the
//           server's order: the seat lets go, then the body lies down: the released, crouched capsule); 40 s with every aim
//           send dropped, then the next aim is taken at once; a spacewalker at the dome gets no prompt, E and "Pillbox man"
//           do nothing, the turret and the seat refuse a forged Use; inside but clipped on, refused; 4.5 m from the cord,
//           the reach refusal.
//   usehost / useclient  the client mans and drops out with E (the host puts it under the cord); the host mans with E,
//           goes 40 s with no aim, then aims at 250 (the client's bubble follows at once); the client lays its copy of the
//           seated host down (order A), then the host blacks out seated; the client mans again with E, destroys its own
//           copy of the seat (its capsule comes back) and quits seated.
//   parts   (solo) every socket-attached part (barrels, needle, SAFE / HOT, the repeater strip and its six lenses) on its
//           socket within 0.5 cm / 1 deg and the lenses on the strip: live fit, aims level and 10 up, Force off and on,
//           a turret spawned while owned, and after a servertravel (owned at load). late checks the late joiner's too.
//   hudshots (-RenderOffscreen, pillbox_hudshots.sh) the gunner's HUD corners and the parts, shot to Saved/Shots/P1.
// One "PILLBOXTEST PASS|FAIL" line at the end of each process; PILLBOXTEST ok / BAD lines per check.

#if !UE_BUILD_SHIPPING

#include "Flight/PillboxTurret.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PillboxSeatedPose.h"
#include "Camera/CameraComponent.h"
#include "ToTheMoonCharacter.h"
#include "ToTheMoonHUD.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Components/SkeletalMeshComponent.h"
#include "Flight/CopilotSeat.h"
#include "Flight/PilotSeat.h"
#include "Flight/PillboxGun.h"
#include "Flight/CrewJumpSeat.h"
#include "EVA/OutsideStateComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Components/BoxComponent.h"
#include "Cargo/UseInteractable.h"
#include "ToTheMoonPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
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

	/** aimhost / aimclient: the gunner's script (TickAim*): the one-tick step at this time to the final aim, the end. */
	constexpr double PillboxAimScriptStepS = 12.0;
	constexpr double PillboxAimScriptEndS = 16.0;
	constexpr float PillboxAimFinalYaw = 331.5f;
	constexpr float PillboxAimFinalPitch = 21.5f;
	/** latehost: the aims the late joiner must see at once (before the travel) and after it. */
	constexpr float PillboxLateYaw = 123.4f;
	constexpr float PillboxLatePitch = 33.0f;
	constexpr float PillboxLateYaw2 = 200.0f;
	constexpr float PillboxLatePitch2 = 20.0f;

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
		/** When to try the force again if it has not landed in this world's company yet. */
		double NextForceAt = 0.0;
		float Value = 0.0f;
		/** measure: the field's seed (NavField on seed <n>), -1 random. */
		int32 Seed = -1;
		/** When the current game world was found (a travel starts it again). */
		double WorldFoundAt = 0.0;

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

		/** Every socket-attached part of the turret on its socket (0.5 cm, 1 deg) and every lens on the strip; the parts
		 *  logged one per line, one check for the lot. */
		void CheckParts(const APillboxTurret& Turret, const FString& When)
		{
			TArray<FString> Lines;
			float WorstCm = 0.0f;
			float WorstDeg = 0.0f;
			const bool bOk = Turret.CheckAttachments(Lines, 0.5f, 1.0f, WorstCm, WorstDeg);
			for (const FString& Line : Lines)
			{
				UE_LOG(LogPillbox, Display, TEXT("PILLBOXTEST part %s: %s: %s"), *Role, *When, *Line);
			}
			Check(bOk && Lines.Num() > 0, FString::Printf(TEXT("parts %s: %d parts on their sockets and the lenses on the strip (worst %.2f cm, %.2f deg)"),
				*When, Lines.Num(), WorstCm, WorstDeg));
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
				WorldFoundAt = FPlatformTime::Seconds();
			}
			UWorld* W = World.Get();
			const double Now = FPlatformTime::Seconds();
			if (!W)
			{
				return true;
			}
			// lateclient: the host quit seated, so this client is back in a world of its own (often without a pawn or turret)
			if (Role == TEXT("lateclient") && Step == 5 && W->GetNetMode() != NM_Client && W->GetTimeSeconds() > 1.0)
			{
				Check(true, FString::Printf(TEXT("late: the host quit seated: this client fell back to %s (net mode %d)"), *W->GetMapName(), static_cast<int32>(W->GetNetMode())));
				return Finish();
			}
			if (Now - StartReal > PillboxTestTimeoutSeconds)
			{
				Check(false, FString::Printf(TEXT("timed out at step %d"), Step));
				return Finish();
			}
			if (!bForced && W->GetTimeSeconds() > 1.0)
			{
				// A client's company component arrives with the game state: under heavy lag the first force can find no
				// world to hold it ("forced ON in 0 world(s)"), so force again until this world's company holds it
				const UCompanyComponent* ForceCompany = UCompanyComponent::Get(W);
				bool bForcedOn = false;
				if (ForceCompany && ForceCompany->GetForcedOwnership(TTMUpgrades::Pillbox(), bForcedOn) && bForcedOn)
				{
					bForced = true;
				}
				else if (Now >= NextForceAt)
				{
					NextForceAt = Now + 1.0;
					Exec(*W, TEXT("ttm.Upgrade.Force pillbox on"));
				}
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
				if (Now - FMath::Max(StartReal, WorldFoundAt) > 60.0)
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
			if (Role == TEXT("aimhost"))
			{
				return TickAimHost(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("aimclient"))
			{
				return TickAimClient(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("latehost"))
			{
				return TickLateHost(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("lateclient"))
			{
				return TickLateClient(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("phases"))
			{
				return TickPhases(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("collide"))
			{
				return TickCollide(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("use"))
			{
				return TickUse(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("usehost"))
			{
				return TickUseHost(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("useclient"))
			{
				return TickUseClient(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("wrap"))
			{
				return TickWrap(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("parts"))
			{
				return TickParts(*W, *PC, Me, *Turret, Now);
			}
			if (Role == TEXT("hudshots"))
			{
				return TickHudShots(*W, *PC, Me, *Turret, Now);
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
				Exec(W, Seed >= 0 ? *FString::Printf(TEXT("NavField on seed %d"), Seed) : TEXT("NavField on"));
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
				Check(Turret.GetGunner() == Me && APillboxTurret::IsMeasureOn(), FString::Printf(TEXT("measure: manned, PillboxMeasure on, seed %d"), Seed));
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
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

		// ---- use / usehost / useclient (gameplay-coder, the P1 review fixes) ----

		double UseMark = 0.0;
		bool bUseBodyChecked = false;
		int32 UsePass = 0;

		/** The body's bones now (headless: no render, so the pose is evaluated here). */
		static USkeletalMeshComponent* RefreshedBody(const APawn* Pawn)
		{
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
			if (Mesh && Mesh->GetSkinnedAsset())
			{
				Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				Mesh->TickAnimation(0.0f, false);
				Mesh->RefreshBoneTransforms();
			}
			return Mesh;
		}

		/** The seated pose: the pelvis on the bubble's SeatPose (within 8 cm), the feet bones at HF Z 272-300 (boots in the
		 *  hatch), the thighs pointing the bubble's way (within 20 deg). OutLine has the numbers either way. */
		static bool IsSeatedBody(const APillboxTurret& Turret, const APawn* Pawn, FString& OutLine)
		{
			USkeletalMeshComponent* Mesh = RefreshedBody(Pawn);
			const UPillboxSeatedAnimInstance* Pose = Mesh ? Cast<UPillboxSeatedAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
			if (!Pose || !Pose->HasPose())
			{
				OutLine = FString::Printf(TEXT("not on the seated pose (anim %s)"), Mesh ? *GetNameSafe(Mesh->GetAnimInstance()) : TEXT("no mesh"));
				return false;
			}
			FVector SeatAt;
			float FacingYaw = 0.0f;
			Turret.GetSeatPose(SeatAt, FacingYaw);
			const FTransform Frame = Turret.GetActorTransform();
			auto HeightHF = [&Frame](const FVector& World) { return static_cast<float>(Frame.InverseTransformPosition(World).Z) + 370.0f; };
			const FVector Pelvis = Mesh->GetBoneLocation(TEXT("pelvis"));
			const FVector FootL = Mesh->GetBoneLocation(TEXT("foot_l"));
			const FVector FootR = Mesh->GetBoneLocation(TEXT("foot_r"));
			const FVector Thigh = (Mesh->GetBoneLocation(TEXT("calf_l")) + Mesh->GetBoneLocation(TEXT("calf_r")))
				- (Mesh->GetBoneLocation(TEXT("thigh_l")) + Mesh->GetBoneLocation(TEXT("thigh_r")));
			const float ThighYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Thigh.Y, Thigh.X)));
			const float YawOff = FMath::Abs(FMath::FindDeltaAngleDegrees(ThighYaw, FacingYaw));
			const float PelvisOff = static_cast<float>(FVector::Dist(Pelvis, SeatAt));
			const float FootLow = FMath::Min(HeightHF(FootL), HeightHF(FootR));
			const float FootHigh = FMath::Max(HeightHF(FootL), HeightHF(FootR));
			OutLine = FString::Printf(TEXT("pelvis HF %.0f (%.1f cm off SeatPose HF %.0f), feet HF %.0f-%.0f, thighs %.0f deg off the bubble's %.0f"),
				HeightHF(Pelvis), PelvisOff, HeightHF(SeatAt), FootLow, FootHigh, YawOff, FacingYaw);
			return PelvisOff < 8.0f && FootLow >= 272.0f && FootHigh <= 300.0f && YawOff < 20.0f;
		}

		/** A released body: its own anim class back, and (not ragdolled) the mesh where the engine puts it on this capsule:
		 *  the class's mesh Z plus the class half height minus the half height now (the crouch offset). */
		static bool IsReleasedBody(const APawn* Pawn, FString& OutLine)
		{
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			const ACharacter* Defaults = Character ? Character->GetClass()->GetDefaultObject<ACharacter>() : nullptr;
			const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
			const USkeletalMeshComponent* DefaultMesh = Defaults ? Defaults->GetMesh() : nullptr;
			if (!Mesh || !DefaultMesh || !Defaults->GetCapsuleComponent())
			{
				OutLine = TEXT("no body mesh");
				return false;
			}
			const bool bOwnAnim = Mesh->AnimClass == DefaultMesh->AnimClass
				&& !(Mesh->GetAnimInstance() && Mesh->GetAnimInstance()->IsA<UPillboxSeatedAnimInstance>());
			const double WantZ = DefaultMesh->GetRelativeLocation().Z + Defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - CapsuleHalf(Pawn);
			// The base offset the mesh rests on (a proxy's network smoothing moves the mesh itself for a moment after a teleport)
			const double Z = Character->GetBaseTranslationOffset().Z;
			const bool bRagdoll = Mesh->IsSimulatingPhysics();
			OutLine = FString::Printf(TEXT("anim %s (own %s), mesh base z %.0f (want %.0f; mesh now %.0f%s)"), *GetNameSafe(Mesh->AnimClass.Get()),
				bOwnAnim ? TEXT("yes") : TEXT("no"), Z, WantZ, Mesh->GetRelativeLocation().Z, bRagdoll ? TEXT(", ragdolled: not checked") : TEXT(""));
			return bOwnAnim && (bRagdoll || FMath::Abs(Z - WantZ) < 1.5);
		}

		/** Server: Pawn on the cabin floor under the cord, OffsetCm along the turret's X (fore +, aft -). */
		static void PutUnderCord(APillboxTurret& Turret, APawn* Pawn, float OffsetCm)
		{
			const UBoxComponent* Cord = Turret.GetCordUseZone();
			if (!Cord || !Pawn)
			{
				return;
			}
			const FTransform Frame = Turret.GetActorTransform();
			FVector Local = Frame.InverseTransformPosition(Cord->GetComponentLocation());
			Local.X += OffsetCm;
			Local.Z = -370.0f + CapsuleHalf(Pawn) + 2.0f;
			Pawn->TeleportTo(Frame.TransformPosition(Local), FRotator(0.0f, Turret.GetActorRotation().Yaw, 0.0f), false, true);
		}

		static void LookAtPoint(APlayerController& PC, const APawn* Me, const FVector& Point)
		{
			PC.SetControlRotation((Point - Me->GetPawnViewLocation()).Rotation());
		}

		static bool NearCord(const APillboxTurret& Turret, const APawn* Pawn)
		{
			const UBoxComponent* Cord = Turret.GetCordUseZone();
			return Cord && Pawn && FVector::Dist2D(Cord->GetComponentLocation(), Pawn->GetActorLocation()) < 120.0f
				&& FMath::Abs(FloorGapCm(Turret, Pawn)) < 20.0f;
		}

		/** The capsule a released (not seated) body should have now: crouched while it lies down, else its class's own. */
		static float ReleasedHalf(const APawn* Pawn)
		{
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			const ACharacter* Defaults = Character ? Character->GetClass()->GetDefaultObject<ACharacter>() : nullptr;
			if (!Character || !Defaults || !Defaults->GetCapsuleComponent())
			{
				return -1.0f;
			}
			return (Character->bIsCrouched && Character->GetCharacterMovement()) ? Character->GetCharacterMovement()->GetCrouchedHalfHeight()
				: Defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		}

		static float CapsuleRadius(const APawn* Pawn)
		{
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			return Character && Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetUnscaledCapsuleRadius() : -1.0f;
		}

		/** The seated capsule (the radius tells it from a crouch: the crouched half height is the seated one, 40). */
		static bool IsSeatedCapsule(const APillboxGunnerSeat& Seat, const APawn* Pawn)
		{
			return FMath::IsNearlyEqual(CapsuleRadius(Pawn), Seat.SeatedCapsuleRadius, 0.5f) && FMath::IsNearlyEqual(CapsuleHalf(Pawn), Seat.SeatedCapsuleHalfHeight, 0.5f);
		}

		/** The released capsule for the body's state now (the class radius; crouched or full half height). */
		static bool IsReleasedCapsule(const APawn* Pawn)
		{
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			const ACharacter* Defaults = Character ? Character->GetClass()->GetDefaultObject<ACharacter>() : nullptr;
			return Defaults && Defaults->GetCapsuleComponent() && FMath::IsNearlyEqual(CapsuleRadius(Pawn), Defaults->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), 0.5f)
				&& FMath::IsNearlyEqual(CapsuleHalf(Pawn), ReleasedHalf(Pawn), 0.5f);
		}

		static FString PillboxNameOf(const APawn* Pawn)
		{
			const APlayerState* State = Pawn ? Pawn->GetPlayerState() : nullptr;
			return State ? State->GetPlayerName() : (Pawn ? Pawn->GetName() : FString(TEXT("none")));
		}

		static APawn* OtherCrewPawn(const UWorld& W, const APawn* Me)
		{
			if (const AGameStateBase* GameState = W.GetGameState())
			{
				for (const APlayerState* State : GameState->PlayerArray)
				{
					if (State && State->GetPawn() && State->GetPawn() != Me)
					{
						return State->GetPawn();
					}
				}
			}
			return nullptr;
		}

		static FString PromptOf(const AActor* Actor, const APlayerController* PC)
		{
			const IUseInteractable* Usable = Cast<IUseInteractable>(Actor);
			return Usable ? Usable->GetUsePromptFor(PC).ToString() : FString();
		}

		bool TickUse(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(&PC);
			APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			ACharacter* MeChar = Cast<ACharacter>(Me);
			UCharacterMovementComponent* Movement = MeChar ? MeChar->GetCharacterMovement() : nullptr;
			UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me);
			if (!TTMPC || !Seat || !Movement || !Vitals)
			{
				Check(false, TEXT("use: no TTM controller, seat, movement or vitals"));
				return Finish();
			}
			const FVector CordAt = Turret.GetCordUseZone()->GetComponentLocation();
			switch (Step)
			{
			case 0:
				if (Turret.IsFittedHere())
				{
					PutUnderCord(Turret, Me, -70.0f);
					Next(Now, 0.3);
				}
				return true;
			case 1:
				LookAtPoint(PC, Me, CordAt);
				Next(Now, 0.3);
				return true;
			case 2:
				// The real Use path: the focus trace and prompt, the press (ServerBeginUse) and the release
				Check(TTMPC->GetUseFocusActor() == &Turret && PromptOf(TTMPC->GetUseFocusActor(), &PC) == TEXT("Man the Rock-Buster"),
					FString::Printf(TEXT("use: looking at the cord from the floor: focus %s, prompt \"%s\""), *GetNameSafe(TTMPC->GetUseFocusActor()),
						*PromptOf(TTMPC->GetUseFocusActor(), &PC)));
				TTMPC->TestPressUse();
				Next(Now, 0.2);
				return true;
			case 3:
				TTMPC->TestReleaseUse();
				Next(Now, 1.2);
				return true;
			case 4:
				Check(Turret.GetGunner() == Me && Seat->IsLocalPilot() && FMath::IsNearlyEqual(CapsuleHalf(Me), Seat->SeatedCapsuleHalfHeight, 0.5f),
					FString::Printf(TEXT("use: E on the cord manned it: %s, capsule %.0f"), *Turret.DescribeState(), CapsuleHalf(Me)));
				{
					FString Body;
					const bool bBodyOk1 = IsSeatedBody(Turret, Me, Body);
					Check(bBodyOk1, FString::Printf(TEXT("use: manned: the body sits on the seat pan: %s"), *Body));
				}
				Check(TTMPC->GetUseFocusActor() == Seat && PromptOf(Seat, &PC) == TEXT("Drop out of the Rock-Buster"),
					FString::Printf(TEXT("use: seated, the focus is the own seat (%s), prompt \"%s\""), *GetNameSafe(TTMPC->GetUseFocusActor()),
						*PromptOf(TTMPC->GetUseFocusActor(), &PC)));
				TTMPC->TestPressUse();
				Next(Now, 0.2);
				return true;
			case 5:
				TTMPC->TestReleaseUse();
				Next(Now, 1.0);
				return true;
			case 6:
				Check(Turret.GetGunner() == nullptr && !Seat->IsLocalPilot() && FMath::Abs(FloorGapCm(Turret, Me)) < 15.0f && IsReleasedCapsule(Me),
					FString::Printf(TEXT("use: E seated dropped out: gunner %s, %.0f cm off the floor, capsule %.0f"), *PillboxNameOf(Turret.GetGunner()),
						FloorGapCm(Turret, Me), CapsuleHalf(Me)));
				{
					FString Body;
					const bool bBodyOk2 = IsReleasedBody(Me, Body);
					Check(bBodyOk2, FString::Printf(TEXT("use: dropped out: the body is back: %s"), *Body));
				}
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 1.2);
				return true;
			case 7:
				// The server's order (B): a real blackout with no Air lets the seat go, then the body lies down
				Check(Turret.GetGunner() == Me, TEXT("use: manned for the blackout"));
				// (The cabin's air wakes a debug blackout within a few frames: read it in the same frame)
				Vitals->ServerSetVital(TEXT("Air"), 0.0f);
				Vitals->ServerBlackOut(ECrewDeathCause::Air, TEXT("PillboxTest use"));
				Check(Turret.GetGunner() == nullptr && Vitals->IsDown() && IsReleasedCapsule(Me),
					FString::Printf(TEXT("use: blacked out seated: down %s, crouched %s, capsule r%.0f hh%.0f (want the released r, hh %.0f; crouched hh %.0f)"),
						Vitals->IsDown() ? TEXT("yes") : TEXT("no"), MeChar->bIsCrouched ? TEXT("yes") : TEXT("no"), CapsuleRadius(Me), CapsuleHalf(Me), ReleasedHalf(Me),
						Movement->GetCrouchedHalfHeight()));
				{
					FString Body;
					const bool bBodyOk3 = IsReleasedBody(Me, Body);
					Check(bBodyOk3, FString::Printf(TEXT("use: blacked out seated: the body is back: %s"), *Body));
				}
				Next(Now, 0.6);
				return true;
			case 8:
				Vitals->ServerSetVital(TEXT("Air"), 100.0f);
				Vitals->ServerRevive(TEXT("PillboxTest use"));
				Next(Now, 4.0);
				return true;
			case 9:
				Check(!Vitals->IsDown() && IsReleasedCapsule(Me),
					FString::Printf(TEXT("use: revived: crouched %s, capsule %.0f"), MeChar->bIsCrouched ? TEXT("yes") : TEXT("no"), CapsuleHalf(Me)));
				{
					FString Body;
					const bool bBodyOk4 = IsReleasedBody(Me, Body);
					Check(bBodyOk4, FString::Printf(TEXT("use: revived: the body: %s"), *Body));
				}
				// The aim after a 40 s quiet: every send dropped for 40 s, then the next aim must be taken at once
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 1.2);
				return true;
			case 10:
				Check(Turret.GetGunner() == Me, TEXT("use: manned for the aim gap"));
				LookTurret(PC, Turret, 90.0f, 20.0f);
				Next(Now, 1.5);
				return true;
			case 11:
			{
				float Yaw = 0.0f, Pitch = 0.0f;
				Turret.GetLatestAimDeg(Yaw, Pitch);
				Check(FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, 90.0f)) < 0.5f, FString::Printf(TEXT("use: gap: the server has the aim at 90: %.1f"), Yaw));
				Exec(W, TEXT("ttm.Pillbox.TestDropAimSends 1000000"));
				LookTurret(PC, Turret, 150.0f, 20.0f);
				UseMark = Now;
				Next(Now, 40.0);
				return true;
			}
			case 12:
				Exec(W, TEXT("ttm.Pillbox.TestDropAimSends 0"));
				LookTurret(PC, Turret, 250.0f, 30.0f);
				Next(Now, 1.0);
				return true;
			case 13:
			{
				float Yaw = 0.0f, Pitch = 0.0f;
				Turret.GetLatestAimDeg(Yaw, Pitch);
				Check(FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, 250.0f)) < 0.5f && FMath::IsNearlyEqual(Pitch, 30.0f, 0.5f),
					FString::Printf(TEXT("use: gap: %.0f s with no aim, then the next aim is taken within 1 s: %.1f/%.1f (want 250/30)"), Now - UseMark - 1.0, Yaw, Pitch));
				{
					FString Body;
					const bool bBodyOk5 = IsSeatedBody(Turret, Me, Body);
					Check(bBodyOk5, FString::Printf(TEXT("use: aimed at 250: the body follows the bubble (shown %.0f): %s"),
						Turret.GetShownBubbleYawDeg(), *Body));
				}
				Exec(W, TEXT("Pillbox drop"));
				Next(Now, 1.0);
				return true;
			}
			case 14:
			{
				FString Body;
				const bool bBodyOk6 = IsReleasedBody(Me, Body);
				Check(bBodyOk6, FString::Printf(TEXT("use: Pillbox drop: the body is back: %s"), *Body));
			}
				// A spacewalker at the dome: no prompt, E does nothing, and the server refuses even a forged Use
				Exec(W, TEXT("EvaOut"));
				Next(Now, 1.0);
				return true;
			case 15:
			{
				const FTransform Frame = Turret.GetActorTransform();
				Me->TeleportTo(Frame.TransformPosition(FVector(130.0f, 0.0f, 90.0f)), FRotator(0.0f, Turret.GetActorRotation().Yaw + 180.0f, 0.0f), false, true);
				LookAtPoint(PC, Me, Frame.TransformPosition(FVector(0.0f, 0.0f, 50.0f)));
				Next(Now, 0.2);
				return true;
			}
			case 16:
			{
				const FTransform Frame = Turret.GetActorTransform();
				LookAtPoint(PC, Me, Frame.TransformPosition(FVector(0.0f, 0.0f, 50.0f)));
				Next(Now, 0.1);
				return true;
			}
			case 17:
			{
				AActor* Focus = TTMPC->GetUseFocusActor();
				FHitResult Hit;
				FVector ViewAt;
				FRotator ViewRot;
				PC.GetPlayerViewPoint(ViewAt, ViewRot);
				FCollisionQueryParams Params(SCENE_QUERY_STAT(PillboxTestDome), false, Me);
				const bool bHit = W.LineTraceSingleByChannel(Hit, ViewAt, ViewAt + ViewRot.Vector() * 250.0f, ECC_Visibility, Params);
				Check(bHit && Hit.GetActor() == &Turret, FString::Printf(TEXT("use: the spacewalker's view hits the turret: %s (%s)"),
					*GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent())));
				Check(TTMEvaPhysicsBridge::IsOutside(MeChar) && Focus != &Turret && Focus != Seat,
					FString::Printf(TEXT("use: a spacewalker looking at the dome: outside %s, clipped %s, focus %s, prompt \"%s\" (want not the turret)"),
						TTMEvaPhysicsBridge::IsOutside(MeChar) ? TEXT("yes") : TEXT("no"), TTMEvaPhysicsBridge::IsClipped(MeChar) ? TEXT("yes") : TEXT("no"),
						*GetNameSafe(Focus), *PromptOf(Focus, &PC)));
				FText TurretRefusal;
				FText SeatRefusal;
				FText ManRefusal;
				const bool bTurret = Turret.CanStartUse(&PC, TurretRefusal);
				const bool bSeat = Seat->CanStartUse(&PC, SeatRefusal);
				const bool bMan = Seat->CanMan(&PC, ManRefusal);
				Check(!bTurret && !bSeat && !bMan, FString::Printf(TEXT("use: the server refuses the spacewalker a forged Use: turret \"%s\", seat \"%s\", man \"%s\""),
					*TurretRefusal.ToString(), *SeatRefusal.ToString(), *ManRefusal.ToString()));
				TTMPC->TestPressUse();
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 0.2);
				return true;
			}
			case 18:
				TTMPC->TestReleaseUse();
				Next(Now, 1.0);
				return true;
			case 19:
				Check(Turret.GetGunner() == nullptr && TTMEvaPhysicsBridge::IsOutside(MeChar),
					FString::Printf(TEXT("use: E and \"Pillbox man\" at the dome put nobody in the seat: gunner %s"), *PillboxNameOf(Turret.GetGunner())));
				Exec(W, TEXT("EvaIn"));
				Next(Now, 1.5);
				return true;
			case 20:
			{
				// Back inside, still clipped on: refused (the line would run up the ladder)
				if (!TTMEvaPhysicsBridge::IsClipped(MeChar))
				{
					TTMEvaPhysicsBridge::ClipOn(MeChar, nullptr);
				}
				FText Refusal;
				const bool bClipped = TTMEvaPhysicsBridge::IsClipped(MeChar);
				const bool bMan = Seat->CanMan(&PC, Refusal);
				Check(bClipped && !TTMEvaPhysicsBridge::IsOutside(MeChar) && !bMan,
					FString::Printf(TEXT("use: inside, clipped %s, outside %s: man %s \"%s\""), bClipped ? TEXT("yes") : TEXT("no"),
						TTMEvaPhysicsBridge::IsOutside(MeChar) ? TEXT("yes") : TEXT("no"), bMan ? TEXT("allowed") : TEXT("refused"), *Refusal.ToString()));
				// Too far from the cord (and inside, unclipped): the reach refusal has its own line
				Exec(W, TEXT("EvaUnclip"));
				Next(Now, 1.0);
				return true;
			}
			case 21:
			{
				const FTransform Frame = Turret.GetActorTransform();
				Me->TeleportTo(Frame.TransformPosition(FVector(-450.0f, 0.0f, -370.0f + CapsuleHalf(Me) + 2.0f)), Me->GetActorRotation(), false, true);
				Next(Now, 0.3);
				return true;
			}
			case 22:
			{
				FText Refusal;
				const bool bCan = Turret.CanStartUse(&PC, Refusal);
				Check(!TTMEvaPhysicsBridge::IsClipped(MeChar) && !bCan && Refusal.ToString().Contains(TEXT("reach the cord")),
					FString::Printf(TEXT("use: 4.5 m from the cord, unclipped %s: refused \"%s\""), TTMEvaPhysicsBridge::IsClipped(MeChar) ? TEXT("no") : TEXT("yes"), *Refusal.ToString()));
				Next(Now);
				return true;
			}
			default:
				return Finish();
			}
		}

		bool TickUseHost(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(&PC);
			APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			const AGameStateBase* GameState = W.GetGameState();
			const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
			APawn* Gunner = Turret.GetGunner();
			APawn* ClientPawn = OtherCrewPawn(W, Me);
			if (!TTMPC || !Seat)
			{
				Check(false, TEXT("usehost: no TTM controller or seat"));
				return Finish();
			}
			switch (Step)
			{
			case 0:
				// The server puts the client under the cord (its own teleport would be corrected away)
				if (Players >= 2 && ClientPawn && Turret.IsFittedHere() && W.GetTimeSeconds() > 6.0)
				{
					PutUnderCord(Turret, ClientPawn, 70.0f);
					Next(Now);
				}
				else if (Now - StartReal > 200.0)
				{
					Check(false, TEXT("usehost: the client never joined"));
					return Finish();
				}
				return true;
			case 1:
				if (Gunner && Gunner == ClientPawn)
				{
					Check(FMath::IsNearlyEqual(CapsuleHalf(Gunner), Seat->SeatedCapsuleHalfHeight, 0.5f),
						FString::Printf(TEXT("usehost: the client's E manned it: capsule %.0f on the host"), CapsuleHalf(Gunner)));
					Next(Now, 0.5);
				}
				else if (Now - StepStart > 40.0)
				{
					Check(false, TEXT("usehost: the client's E never manned it"));
					return Finish();
				}
				return true;
			case 2:
				if (Gunner && !bUseBodyChecked)
				{
					bUseBodyChecked = true;
					FString Body;
					const bool bBodyOk7 = IsSeatedBody(Turret, Gunner, Body);
					Check(bBodyOk7, FString::Printf(TEXT("usehost: the client's body sits on the seat pan here: %s"), *Body));
				}
				if (!Gunner)
				{
					Check(ClientPawn && IsReleasedCapsule(ClientPawn),
						FString::Printf(TEXT("usehost: the client's E dropped it out: capsule %.0f on the host"), ClientPawn ? CapsuleHalf(ClientPawn) : -1.0f));
					{
						FString Body;
						const bool bBodyOk8 = ClientPawn && IsReleasedBody(ClientPawn, Body);
						Check(bBodyOk8, FString::Printf(TEXT("usehost: the client's body is back here: %s"), *Body));
					}
					PutUnderCord(Turret, Me, -70.0f);
					Next(Now, 0.3);
				}
				else if (Now - StepStart > 40.0)
				{
					Check(false, TEXT("usehost: the client's E never dropped it out"));
					return Finish();
				}
				return true;
			case 3:
				LookAtPoint(PC, Me, Turret.GetCordUseZone()->GetComponentLocation());
				Next(Now, 0.3);
				return true;
			case 4:
				Check(TTMPC->GetUseFocusActor() == &Turret, FString::Printf(TEXT("usehost: the host looks at the cord: focus %s"), *GetNameSafe(TTMPC->GetUseFocusActor())));
				TTMPC->TestPressUse();
				Next(Now, 0.2);
				return true;
			case 5:
				TTMPC->TestReleaseUse();
				Next(Now, 1.2);
				return true;
			case 6:
				Check(Turret.GetGunner() == Me, FString::Printf(TEXT("usehost: the host's E manned it: %s"), *Turret.DescribeState()));
				LookTurret(PC, Turret, 90.0f, 20.0f);
				Next(Now, 3.0);
				return true;
			case 7:
				// 40 s with no aim leaving the host, then a new aim: the client must see it straight away
				Exec(W, TEXT("ttm.Pillbox.TestDropAimSends 1000000"));
				LookTurret(PC, Turret, 150.0f, 20.0f);
				Next(Now, 40.0);
				return true;
			case 8:
				Exec(W, TEXT("ttm.Pillbox.TestDropAimSends 0"));
				LookTurret(PC, Turret, 250.0f, 30.0f);
				Next(Now, 5.0);
				return true;
			case 9:
				// Order A twice on the client (it lays its copy of the host down first): a plain drop out (no ragdoll), then a
				// blackout. The drop and the second man first
				if (UsePass == 0)
				{
					Exec(W, TEXT("Pillbox drop"));
					UsePass = 1;
					WaitUntil = Now + 3.0;
					return true;
				}
				if (UsePass == 1)
				{
					Check(Turret.GetGunner() == nullptr, TEXT("usehost: dropped out for the client's order A without a ragdoll"));
					Exec(W, TEXT("Pillbox man"));
					UsePass = 2;
					WaitUntil = Now + 2.5;
					return true;
				}
				// The host blacks out seated (the client lay its copy of the host down first: order A there)
				if (UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me))
				{
					Vitals->ServerSetVital(TEXT("Air"), 0.0f);
					Vitals->ServerBlackOut(ECrewDeathCause::Air, TEXT("PillboxTest usehost"));
				}
				Check(Turret.GetGunner() == nullptr, TEXT("usehost: the host blacked out seated: the seat is free"));
				Next(Now, 3.0);
				return true;
			case 10:
				if (UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me))
				{
					Vitals->ServerSetVital(TEXT("Air"), 100.0f);
					Vitals->ServerRevive(TEXT("PillboxTest usehost"));
				}
				Next(Now, 1.0);
				return true;
			case 11:
				if (Gunner && Gunner == ClientPawn)
				{
					Check(true, TEXT("usehost: the client mans it again (it destroys its own copy of the seat next, then quits)"));
					Next(Now);
				}
				else if (Now - StepStart > 40.0)
				{
					Check(false, TEXT("usehost: the client never manned it again"));
					return Finish();
				}
				return true;
			case 12:
				if (Players < 2 || !Gunner)
				{
					Check(!Gunner, TEXT("usehost: the client quit seated: the seat is free"));
					return Finish();
				}
				else if (Now - StepStart > 60.0)
				{
					Check(false, TEXT("usehost: the client never left"));
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}

		bool TickUseClient(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(&PC);
			APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			if (!TTMPC || !Seat)
			{
				return true;
			}
			APawn* Gunner = Turret.GetGunner();
			APawn* Host = OtherCrewPawn(W, Me);
			ACharacter* HostChar = Cast<ACharacter>(Host);
			switch (Step)
			{
			case 0:
				if (Turret.IsFittedHere() && NearCord(Turret, Me))
				{
					Next(Now, 0.5);
				}
				return true;
			case 1:
				LookAtPoint(PC, Me, Turret.GetCordUseZone()->GetComponentLocation());
				Next(Now, 0.3);
				return true;
			case 2:
				LookAtPoint(PC, Me, Turret.GetCordUseZone()->GetComponentLocation());
				Check(TTMPC->GetUseFocusActor() == &Turret && PromptOf(&Turret, &PC) == TEXT("Man the Rock-Buster"),
					FString::Printf(TEXT("useclient: looking at the cord: focus %s"), *GetNameSafe(TTMPC->GetUseFocusActor())));
				TTMPC->TestPressUse();
				Next(Now, 0.3);
				return true;
			case 3:
				TTMPC->TestReleaseUse();
				Next(Now, 2.0);
				return true;
			case 4:
				Check(Seat->IsLocalPilot() && FMath::IsNearlyEqual(CapsuleHalf(Me), Seat->SeatedCapsuleHalfHeight, 0.5f),
					FString::Printf(TEXT("useclient: E on the cord manned it: seated %s, capsule %.0f"), Seat->IsLocalPilot() ? TEXT("yes") : TEXT("no"), CapsuleHalf(Me)));
				{
					FString Body;
					const bool bBodyOk9 = IsSeatedBody(Turret, Me, Body);
					Check(bBodyOk9, FString::Printf(TEXT("useclient: manned: the body sits on the seat pan: %s"), *Body));
				}
				Check(TTMPC->GetUseFocusActor() == Seat && PromptOf(Seat, &PC) == TEXT("Drop out of the Rock-Buster"),
					FString::Printf(TEXT("useclient: seated, the focus is the own seat: %s"), *GetNameSafe(TTMPC->GetUseFocusActor())));
				TTMPC->TestPressUse();
				Next(Now, 0.3);
				return true;
			case 5:
				TTMPC->TestReleaseUse();
				Next(Now, 2.0);
				return true;
			case 6:
				Check(!Seat->IsLocalPilot() && FMath::Abs(FloorGapCm(Turret, Me)) < 20.0f && IsReleasedCapsule(Me),
					FString::Printf(TEXT("useclient: E seated dropped out: %.0f cm off the floor, capsule %.0f"), FloorGapCm(Turret, Me), CapsuleHalf(Me)));
				{
					FString Body;
					const bool bBodyOk10 = IsReleasedBody(Me, Body);
					Check(bBodyOk10, FString::Printf(TEXT("useclient: dropped out: the body is back: %s"), *Body));
				}
				Next(Now);
				return true;
			case 7:
				// The host mans it and aims at 90
				if (Gunner && Gunner != Me && BubbleAt(Turret, 90.0f, 1.0f))
				{
					UseMark = Now;
					Next(Now);
				}
				else if (Now - StepStart > 60.0)
				{
					Check(false, FString::Printf(TEXT("useclient: never saw the host's aim at 90: %s"), *Turret.DescribeState()));
					Next(Now);
				}
				return true;
			case 8:
				// The host goes quiet for 40 s, then aims at 250: seen at once (the old stamp rule lost up to 25 s more here)
				if (BubbleAt(Turret, 250.0f, 2.0f))
				{
					const double Took = Now - UseMark;
					Check(Took < 47.0, FString::Printf(TEXT("useclient: after the host's 40 s quiet the bubble reached 250 %.1f s after it settled at 90 (want under 47)"), Took));
					Next(Now);
				}
				else if (Now - UseMark > 80.0)
				{
					Check(false, FString::Printf(TEXT("useclient: the bubble never reached 250 after the quiet: %s"), *Turret.DescribeState()));
					Next(Now);
				}
				return true;
			case 9:
				// Order A, forced here: the host's copy lies down while this machine still has it seated
				if (HostChar && Gunner == Host && HostChar->GetCharacterMovement())
				{
					// What OnRep_IsCrouched does on a proxy (the engine's Crouch(true) skips the flag when the half height
					// already matches the crouched one, and the seated half height is the crouched one, 40)
					HostChar->GetCharacterMovement()->Crouch(true);
					HostChar->bIsCrouched = true;
					Next(Now, 0.3);
				}
				else if (UsePass == 0 || Now - StepStart > 20.0)
				{
					Check(false, TEXT("useclient: order A: the host was no longer seated here"));
					Next(Now);
				}
				return true;
			case 10:
				if (HostChar && Gunner == Host)
				{
					Check(IsSeatedCapsule(*Seat, Host),
						FString::Printf(TEXT("useclient: order A: the host's copy lies down while seated: capsule r%.0f hh%.0f (want the seated r%.0f hh%.0f), crouched %s"),
							CapsuleRadius(Host), CapsuleHalf(Host), Seat->SeatedCapsuleRadius, Seat->SeatedCapsuleHalfHeight, HostChar->bIsCrouched ? TEXT("yes") : TEXT("no")));
					FString Body;
					const bool bBodyOk11 = IsSeatedBody(Turret, Host, Body);
					Check(bBodyOk11, FString::Printf(TEXT("useclient: the host's copy sits on the seat pan here (bubble at 250): %s"), *Body));
				}
				Next(Now);
				return true;
			case 11:
				// The host's real blackout: the seat lets go here after the copy already lay down
				if (!Gunner)
				{
					// The frame the seat lets go here: a copy still lying down must sit on its crouched capsule, not 56 cm under it
					FString Body;
					const bool bBodyOkRelease = Host && IsReleasedBody(Host, Body);
					Check(bBodyOkRelease, FString::Printf(TEXT("useclient: order A (%s): the host's copy's body the frame the seat let go (crouched %s, capsule hh%.0f): %s"),
						UsePass == 0 ? TEXT("drop out") : TEXT("blackout"), (HostChar && HostChar->bIsCrouched) ? TEXT("yes") : TEXT("no"), Host ? CapsuleHalf(Host) : -1.0f, *Body));
					if (UsePass == 0)
					{
						// The drop-out pass: stand the copy up and wait for the host to man it again
						if (HostChar && HostChar->bIsCrouched && HostChar->GetCharacterMovement())
						{
							HostChar->GetCharacterMovement()->UnCrouch(true);
							HostChar->bIsCrouched = false;
						}
						UsePass = 1;
						Step = 9;
						StepStart = Now;
						WaitUntil = Now;
						return true;
					}
					Next(Now, 1.0);
				}
				return true;
			case 12:
				Check(Host && IsReleasedCapsule(Host),
					FString::Printf(TEXT("useclient: order A: the host's copy 1 s after the seat let go: capsule r%.0f hh%.0f (want hh %.0f, crouched %s)"), CapsuleRadius(Host), Host ? CapsuleHalf(Host) : -1.0f,
						Host ? ReleasedHalf(Host) : -1.0f, (HostChar && HostChar->bIsCrouched) ? TEXT("yes") : TEXT("no")));
				{
					FString Body;
					const bool bBodyOk12 = Host && IsReleasedBody(Host, Body);
					Check(bBodyOk12, FString::Printf(TEXT("useclient: order A: the host's copy's body on its capsule (crouched %s): %s"),
						(HostChar && HostChar->bIsCrouched) ? TEXT("yes") : TEXT("no"), *Body));
				}
				// The forced lie-down is this machine's alone (the host never lay down): stand the copy up again
				if (HostChar && HostChar->bIsCrouched && HostChar->GetCharacterMovement())
				{
					HostChar->GetCharacterMovement()->UnCrouch(true);
					HostChar->bIsCrouched = false;
				}
				Next(Now, 5.0);
				return true;
			case 13:
				// Man again with E, then this machine's copy of the seat goes away: the body is given back here
				if (!Gunner && NearCord(Turret, Me))
				{
					LookAtPoint(PC, Me, Turret.GetCordUseZone()->GetComponentLocation());
					Next(Now, 0.3);
				}
				else if (Now - StepStart > 20.0)
				{
					Check(false, FString::Printf(TEXT("useclient: not under the cord for the second man: %.0f cm off the floor"), FloorGapCm(Turret, Me)));
					return Finish();
				}
				return true;
			case 14:
				LookAtPoint(PC, Me, Turret.GetCordUseZone()->GetComponentLocation());
				TTMPC->TestPressUse();
				Next(Now, 0.3);
				return true;
			case 15:
				TTMPC->TestReleaseUse();
				Next(Now, 2.0);
				return true;
			case 16:
				Check(Seat->IsLocalPilot() && FMath::IsNearlyEqual(CapsuleHalf(Me), Seat->SeatedCapsuleHalfHeight, 0.5f), TEXT("useclient: manned again with E"));
				Seat->Destroy(true);
				Next(Now, 0.5);
				return true;
			case 17:
				Check(IsReleasedCapsule(Me),
					FString::Printf(TEXT("useclient: this machine's copy of the seat went away: capsule %.0f (want %.0f)"), CapsuleHalf(Me), ReleasedHalf(Me)));
				{
					FString Body;
					const bool bBodyOk13 = IsReleasedBody(Me, Body);
					Check(bBodyOk13, FString::Printf(TEXT("useclient: the seat's copy went away: the body is back: %s"), *Body));
				}
				return Finish();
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

		// ---- physics-netcode: aim playback (aimhost / aimclient), late joiner (latehost / lateclient), seated phases,
		// collision (collide), the tether wrap (wrap) ----

		/** The gunner's scripted sweep (turret frame, yaw unwrapped): hold 300; 60 deg/s through 360 to 540 (180); hold;
		 *  90 deg/s back to 360 with the pitch up to 20; hold; 60 deg/s back through 360 to 330; hold; at 12 s a one-tick
		 *  step to (331.5, 21.5) whose first three sends are dropped (the last aim must still arrive); hold to 16 s. */
		static void AimScriptAt(double T, float& OutYaw, float& OutPitch)
		{
			struct FKey { double T; float Yaw; float Pitch; };
			static const FKey Keys[] = { { 0.0, 300.0f, 10.0f }, { 1.0, 300.0f, 10.0f }, { 5.0, 540.0f, 10.0f }, { 6.5, 540.0f, 10.0f },
				{ 8.5, 360.0f, 20.0f }, { 10.0, 360.0f, 20.0f }, { 10.5, 330.0f, 20.0f }, { 12.0, 330.0f, 20.0f } };
			if (T >= PillboxAimScriptStepS)
			{
				OutYaw = PillboxAimFinalYaw;
				OutPitch = PillboxAimFinalPitch;
				return;
			}
			OutYaw = Keys[0].Yaw;
			OutPitch = Keys[0].Pitch;
			for (int32 Index = 1; Index < UE_ARRAY_COUNT(Keys); ++Index)
			{
				if (T <= Keys[Index].T)
				{
					const float Alpha = static_cast<float>((T - Keys[Index - 1].T) / FMath::Max(Keys[Index].T - Keys[Index - 1].T, 1e-6));
					OutYaw = FMath::Lerp(Keys[Index - 1].Yaw, Keys[Index].Yaw, Alpha);
					OutPitch = FMath::Lerp(Keys[Index - 1].Pitch, Keys[Index].Pitch, Alpha);
					return;
				}
			}
		}

		/** Gunner side: one tick of the script (true while it runs). */
		bool RunAimScript(APlayerController& PC, const APillboxTurret& Turret, double T)
		{
			if (T >= PillboxAimScriptStepS && !bAimDropArmed)
			{
				bAimDropArmed = true;
				if (IConsoleVariable* Drop = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Pillbox.TestDropAimSends")))
				{
					Drop->Set(3, ECVF_SetByCode);
				}
			}
			float Yaw = 0.0f, Pitch = 0.0f;
			AimScriptAt(T, Yaw, Pitch);
			LookTurret(PC, Turret, Yaw, Pitch);
			return T < PillboxAimScriptEndS;
		}

		struct FAimFrame
		{
			double T = 0.0;
			float Shown = 0.0f;
			float ShownPitch = 0.0f;
			float Latest = 0.0f;
			float LatestPitch = 0.0f;
			float Old = 0.0f;
		};

		/** Watcher side: the frames from the script's start (the newest aim at its first hold) to 2.5 s after the final aim
		 *  arrived; the shown bubble and the old rule (120 deg/s straight at the newest aim) unwrapped. */
		struct FAimWatch
		{
			TArray<FAimFrame> Frames;
			bool bStarted = false;
			double StartAt = 0.0;
			double FinalAt = -1.0;
			float RawShown = 0.0f;
			float RawOld = 0.0f;
			float OldWrapped = 0.0f;
			float UShown = 0.0f;
			float UOld = 0.0f;
			double LastT = 0.0;

			/** True once it has all it needs (or ran out of time). */
			bool Tick(const APillboxTurret& Turret, double Now)
			{
				float LatestYaw = 0.0f, LatestPitch = 0.0f;
				Turret.GetLatestAimDeg(LatestYaw, LatestPitch);
				const float Shown = Turret.GetShownBubbleYawDeg();
				if (!bStarted)
				{
					if (FMath::Abs(FMath::FindDeltaAngleDegrees(LatestYaw, 300.0f)) < 0.05f && FMath::Abs(LatestPitch - 10.0f) < 0.05f)
					{
						bStarted = true;
						StartAt = Now;
						RawShown = Shown;
						UShown = 300.0f + FMath::FindDeltaAngleDegrees(300.0f, Shown);
						OldWrapped = Shown;
						RawOld = Shown;
						UOld = UShown;
						LastT = Now;
					}
					return false;
				}
				const float Dt = static_cast<float>(FMath::Max(Now - LastT, 0.0));
				LastT = Now;
				UShown += FMath::FindDeltaAngleDegrees(RawShown, Shown);
				RawShown = Shown;
				OldWrapped = FMath::Fmod(FMath::FixedTurn(OldWrapped, LatestYaw, 120.0f * Dt) + 360.0f, 360.0f);
				UOld += FMath::FindDeltaAngleDegrees(RawOld, OldWrapped);
				RawOld = OldWrapped;
				FAimFrame& Frame = Frames.AddDefaulted_GetRef();
				Frame.T = Now - StartAt;
				Frame.Shown = UShown;
				Frame.ShownPitch = Turret.GetShownBarrelPitchDeg();
				Frame.Latest = LatestYaw;
				Frame.LatestPitch = LatestPitch;
				Frame.Old = UOld;
				if (FinalAt < 0.0 && FMath::Abs(FMath::FindDeltaAngleDegrees(LatestYaw, PillboxAimFinalYaw)) < 0.02f && FMath::Abs(LatestPitch - PillboxAimFinalPitch) < 0.02f)
				{
					FinalAt = Now;
				}
				return (FinalAt >= 0.0 && Now - FinalAt > 2.5) || Now - StartAt > 40.0;
			}
		};
		FAimWatch AimWatch;
		bool bAimDropArmed = false;
		double PhaseMark = 0.0;
		float PhaseCamWeight = -1.0f;
		bool bPhaseCamMinOverride = false;

		static UCameraComponent* PhaseCamera(APawn* Pawn)
		{
			AToTheMoonCharacter* Crew = Cast<AToTheMoonCharacter>(Pawn);
			return Crew ? Crew->GetFirstPersonCameraComponent() : (Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr);
		}

		/** The gunner's space exposure: in the camera manager's post-process blends this frame (the modifier's layer) at
		 *  full weight with Min = Max = EV and the bloom, and the camera component's own settings as they were at Boarding. */
		bool IsSpaceExposure(const APlayerController& PC, APawn* Pawn, const APillboxTurret& Turret, float EV, FString& OutLine) const
		{
			const APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			const UCameraComponent* Camera = PhaseCamera(Pawn);
			const TArray<FPostProcessSettings>* Blends = nullptr;
			const TArray<float>* Weights = nullptr;
			if (PC.PlayerCameraManager)
			{
				PC.PlayerCameraManager->GetCachedPostProcessBlends(Blends, Weights);
			}
			int32 Found = INDEX_NONE;
			for (int32 Index = 0; Blends && Weights && Index < Blends->Num(); ++Index)
			{
				if ((*Blends)[Index].bOverride_AutoExposureMinBrightness && (*Blends)[Index].bOverride_AutoExposureMaxBrightness)
				{
					Found = Index;
				}
			}
			if (!Seat || !Seat->GetExposureModifier() || Found == INDEX_NONE || !Camera)
			{
				OutLine = FString::Printf(TEXT("modifier %s, blends %d, exposure blend %s"), (Seat && Seat->GetExposureModifier()) ? TEXT("on") : TEXT("off"),
					Blends ? Blends->Num() : -1, Found != INDEX_NONE ? TEXT("found") : TEXT("missing"));
				return false;
			}
			const FPostProcessSettings& Post = (*Blends)[Found];
			const float Weight = (*Weights)[Found];
			const bool bCameraUntouched = FMath::IsNearlyEqual(Camera->PostProcessBlendWeight, PhaseCamWeight, 0.001f)
				&& Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness == bPhaseCamMinOverride;
			OutLine = FString::Printf(TEXT("blend weight %.2f, EV100 min %.2f max %.2f, bloom %s%.2f (want %.2f / %.2f); camera's own weight %.2f, untouched %s"),
				Weight, Post.AutoExposureMinBrightness, Post.AutoExposureMaxBrightness, Post.bOverride_BloomIntensity ? TEXT("") : TEXT("(off) "),
				Post.BloomIntensity, EV, Turret.SpaceBloomIntensity, Camera->PostProcessBlendWeight, bCameraUntouched ? TEXT("yes") : TEXT("no"));
			return FMath::IsNearlyEqual(Weight, 1.0f, 0.01f) && FMath::IsNearlyEqual(Post.AutoExposureMinBrightness, EV, 0.01f)
				&& FMath::IsNearlyEqual(Post.AutoExposureMaxBrightness, EV, 0.01f) && Post.bOverride_BloomIntensity
				&& FMath::IsNearlyEqual(Post.BloomIntensity, Turret.SpaceBloomIntensity, 0.01f) && bCameraUntouched;
		}
		double ScriptStart = 0.0;

		/** One sweep's smoothness: frames whose rate is under half or over 1.6x the script's, the largest step past the
		 *  expected one (deg), between the shown bubble leaving From and reaching To (unwrapped), trimmed 0.3 s each end. */
		struct FSweepStats
		{
			bool bFound = false;
			int32 Frames = 0;
			int32 Stalls = 0;
			int32 Jumps = 0;
			float MaxExcessDeg = 0.0f;
			int32 OldStalls = 0;
			int32 OldJumps = 0;
			float OldMaxExcessDeg = 0.0f;
			int32 EndIndex = INDEX_NONE;
			/** The first stalls: time into the sweep and how old the newest replicated aim was then (s). */
			FString StallNote;
			float Share() const { return Frames > 0 ? static_cast<float>(Stalls + Jumps) / Frames : 1.0f; }
			float OldShare() const { return Frames > 0 ? static_cast<float>(OldStalls + OldJumps) / Frames : 1.0f; }
		};

		static FSweepStats SweepStats(const TArray<FAimFrame>& F, int32 From, float FromYaw, float ToYaw, float RateDegS)
		{
			FSweepStats S;
			const float Sign = ToYaw > FromYaw ? 1.0f : -1.0f;
			int32 Leave = INDEX_NONE;
			int32 Reach = INDEX_NONE;
			bool bAtFrom = false;
			for (int32 Index = FMath::Max(From, 1); Index < F.Num(); ++Index)
			{
				// First at From (the bubble may still be swinging there when the watch starts), then away from it
				bAtFrom |= FMath::Abs(F[Index].Shown - FromYaw) < 0.5f;
				if (!bAtFrom)
				{
					continue;
				}
				if (Leave == INDEX_NONE && (F[Index].Shown - FromYaw) * Sign > 1.0f)
				{
					Leave = Index;
				}
				if (Leave != INDEX_NONE && (F[Index].Shown - ToYaw) * Sign > -1.0f)
				{
					Reach = Index;
					break;
				}
			}
			if (Leave == INDEX_NONE || Reach == INDEX_NONE)
			{
				return S;
			}
			S.bFound = true;
			S.EndIndex = Reach;
			const double T0 = F[Leave].T + 0.3;
			const double T1 = F[Reach].T - 0.3;
			double LatestChangedT = F[Leave].T;
			int32 StallsNoted = 0;
			for (int32 Index = Leave + 1; Index <= Reach; ++Index)
			{
				const double Dt = F[Index].T - F[Index - 1].T;
				if (F[Index].Latest != F[Index - 1].Latest || F[Index].LatestPitch != F[Index - 1].LatestPitch)
				{
					LatestChangedT = F[Index].T;
				}
				if (F[Index].T < T0 || F[Index].T > T1 || Dt <= 1e-5)
				{
					continue;
				}
				++S.Frames;
				if (StallsNoted < 6 && (F[Index].Shown - F[Index - 1].Shown) * Sign / static_cast<float>(Dt) < 0.5f * RateDegS)
				{
					++StallsNoted;
					S.StallNote += FString::Printf(TEXT(" %.2f(dt %.3f, aim age %.2f)"), F[Index].T - F[Leave].T, Dt, F[Index].T - LatestChangedT);
				}
				auto Judge = [&](float Delta, int32& Stalls, int32& Jumps, float& MaxExcess)
				{
					const float Rate = Delta * Sign / static_cast<float>(Dt);
					Stalls += Rate < 0.5f * RateDegS ? 1 : 0;
					Jumps += Rate > 1.6f * RateDegS ? 1 : 0;
					MaxExcess = FMath::Max(MaxExcess, FMath::Abs(Delta) - RateDegS * static_cast<float>(Dt));
				};
				Judge(F[Index].Shown - F[Index - 1].Shown, S.Stalls, S.Jumps, S.MaxExcessDeg);
				Judge(F[Index].Old - F[Index - 1].Old, S.OldStalls, S.OldJumps, S.OldMaxExcessDeg);
			}
			return S;
		}

		/** From the newest aim first reading (Yaw, Pitch) to the shown bubble and barrels within 0.5 deg of it (s; -1 never,
		 *  -2 the aim never arrived). From: the frame to search from. */
		static double SettleSeconds(const TArray<FAimFrame>& F, int32 From, float Yaw, float Pitch, float BarrelPitch, double& OutArrivedT)
		{
			OutArrivedT = -1.0;
			int32 Arrived = INDEX_NONE;
			for (int32 Index = FMath::Max(From, 0); Index < F.Num(); ++Index)
			{
				if (FMath::Abs(FMath::FindDeltaAngleDegrees(F[Index].Latest, Yaw)) < 0.02f && FMath::Abs(F[Index].LatestPitch - Pitch) < 0.02f)
				{
					Arrived = Index;
					break;
				}
			}
			if (Arrived == INDEX_NONE)
			{
				return -2.0;
			}
			OutArrivedT = F[Arrived].T;
			for (int32 Index = Arrived; Index < F.Num(); ++Index)
			{
				const float ShownWrapped = FMath::Fmod(FMath::Fmod(F[Index].Shown, 360.0f) + 360.0f, 360.0f);
				if (FMath::Abs(FMath::FindDeltaAngleDegrees(ShownWrapped, Yaw)) <= 0.5f && FMath::Abs(F[Index].ShownPitch - BarrelPitch) <= 0.5f)
				{
					return F[Index].T - F[Arrived].T;
				}
			}
			return -1.0;
		}

		void EvaluateAimWatch(const TCHAR* Who)
		{
			const TArray<FAimFrame>& F = AimWatch.Frames;
			const FSweepStats Up = SweepStats(F, 0, 300.0f, 540.0f, 60.0f);
			const FSweepStats Back = SweepStats(F, Up.bFound ? Up.EndIndex : 0, 540.0f, 360.0f, 90.0f);
			for (const TPair<const FSweepStats*, const TCHAR*>& Entry : { TPair<const FSweepStats*, const TCHAR*>(&Up, TEXT("300 -> 540 (through 0/360) at 60 deg/s")),
				TPair<const FSweepStats*, const TCHAR*>(&Back, TEXT("540 -> 360 at 90 deg/s")) })
			{
				const FSweepStats& S = *Entry.Key;
				Check(S.bFound && S.Frames >= 20 && S.Share() <= 0.05f && S.MaxExcessDeg <= 1.5f,
					FString::Printf(TEXT("%s: sweep %s: %d frames, stalls %d, jumps %d (%.1f %%), worst extra step %.2f deg | old rule: stalls %d, jumps %d (%.1f %%), worst %.2f deg%s%s"),
						Who, Entry.Value, S.Frames, S.Stalls, S.Jumps, 100.0f * S.Share(), S.MaxExcessDeg, S.OldStalls, S.OldJumps, 100.0f * S.OldShare(), S.OldMaxExcessDeg,
						S.StallNote.IsEmpty() ? TEXT("") : TEXT(" | stalls at"), *S.StallNote));
			}
			// Barrels: aft (180) the collar holds them at +14 whatever the aim's 10
			struct FStop { float Yaw; float Pitch; float BarrelPitch; const TCHAR* Name; };
			const FStop Stops[] = { { 180.0f, 10.0f, 14.0f, TEXT("stop at 180 (the collar: barrels +14)") }, { 0.0f, 20.0f, 20.0f, TEXT("stop at 0 (pitch 20)") },
				{ 330.0f, 20.0f, 20.0f, TEXT("stop at 330 (back through 0)") },
				{ PillboxAimFinalYaw, PillboxAimFinalPitch, PillboxAimFinalPitch, TEXT("final one-tick step, its first 3 sends lost") } };
			int32 From = Up.bFound ? Up.EndIndex : 0;
			for (const FStop& Stop : Stops)
			{
				double ArrivedT = -1.0;
				const double Settle = SettleSeconds(F, From, Stop.Yaw, Stop.Pitch, Stop.BarrelPitch, ArrivedT);
				Check(Settle >= 0.0 && Settle <= 1.0, FString::Printf(TEXT("%s: %s: the aim arrived at %.2f s, the bubble within 0.5 deg %s"), Who, Stop.Name, ArrivedT,
					Settle >= 0.0 ? *FString::Printf(TEXT("%.2f s later"), Settle) : (Settle < -1.5 ? TEXT("(the aim NEVER arrived)") : TEXT("NEVER"))));
				for (int32 Index = From; Index < F.Num(); ++Index)
				{
					if (F[Index].T >= ArrivedT && ArrivedT >= 0.0)
					{
						From = Index;
						break;
					}
				}
			}
		}

		/** The seated capsule audit, one phase at a time. */
		struct FSeatAudit
		{
			FString Phase;
			int32 Frames = 0;
			int32 Unseated = 0;
			int32 BadCapsule = 0;
			int32 NotNone = 0;
			int32 Outside = 0;
			int32 NotInShip = 0;
			int32 BadAirSpace = 0;
			float MaxOffCm = 0.0f;
			float MinAir = 100.0f;
			bool bInShipKnown = true;
			int32 PointOut[3] = { 0, 0, 0 };	// centre, top, bottom
			float VolumeTopAboveCentreCm = -1.0f;
			int32 ShuttleOut = 0;
		};
		FSeatAudit Audit;

		void AuditSeated(UWorld& W, const APillboxTurret& Turret, APawn* Me)
		{
			const APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			const ACharacter* Character = Cast<ACharacter>(Me);
			if (!Seat || !Character)
			{
				return;
			}
			++Audit.Frames;
			Audit.Unseated += Turret.GetGunner() == Me ? 0 : 1;
			const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
			Audit.BadCapsule += (Capsule && FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleHalfHeight(), Seat->SeatedCapsuleHalfHeight, 0.5f)
				&& FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleRadius(), Seat->SeatedCapsuleRadius, 0.5f)) ? 0 : 1;
			Audit.NotNone += (Character->GetCharacterMovement() && Character->GetCharacterMovement()->MovementMode == MOVE_None) ? 0 : 1;
			Audit.Outside += IsOutside(Me) ? 1 : 0;
			const FVector Want = Seat->GetActorTransform().TransformPosition(Seat->SeatedCapsuleCentre);
			Audit.MaxOffCm = FMath::Max(Audit.MaxOffCm, static_cast<float>(FVector::Dist(Want, Me->GetActorLocation())));
			// The whole capsule inside the ship volume (centre, top and bottom)
			const float Half = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
			bool bAllIn = true;
			int32 Point = 0;
			for (const float Z : { 0.0f, Half, -Half })
			{
				bool bKnown = false;
				const bool bIn = ULaunchSequenceComponent::IsCrewPointInsideShip(&W, Me->GetActorLocation() + FVector(0.0, 0.0, Z), bKnown);
				Audit.bInShipKnown &= bKnown;
				bAllIn &= !bKnown || bIn || Point == 1;	// the top is reported, not judged
				Audit.PointOut[Point++] += (!bKnown || bIn) ? 0 : 1;
			}
			Audit.NotInShip += bAllIn ? 0 : 1;
			if (Audit.VolumeTopAboveCentreCm < 0.0f)
			{
				// Where the ship volume ends above the seated capsule's centre (its top pokes into the hatch well)
				for (float Up = 0.0f; Up <= 200.0f; Up += 1.0f)
				{
					bool bKnown = false;
					if (!ULaunchSequenceComponent::IsCrewPointInsideShip(&W, Me->GetActorLocation() + FVector(0.0, 0.0, Up), bKnown) && bKnown)
					{
						Audit.VolumeTopAboveCentreCm = Up;
						break;
					}
				}
			}
			// The shuttle's own test is the pawn's location: that is what moves a crew member at the off-block
			bool bCentreKnown = false;
			Audit.ShuttleOut += (ULaunchSequenceComponent::IsCrewPointInsideShip(&W, Me->GetActorLocation(), bCentreKnown) || !bCentreKnown) ? 0 : 1;
			const FTTMAirReading Air = TTMShipAir::Read(Me);
			Audit.BadAirSpace += (Air.Space == ETTMAirSpace::Fore || Air.Space == ETTMAirSpace::Hold) ? 0 : 1;
			FCrewVitalsView View;
			const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me);
			if (Vitals && Vitals->GetView(View))
			{
				Audit.MinAir = FMath::Min(Audit.MinAir, View.Air);
			}
		}

		void BeginAudit(const TCHAR* Phase)
		{
			Audit = FSeatAudit();
			Audit.Phase = Phase;
		}

		void EndAudit(bool bWantAirFull)
		{
			const FSeatAudit& A = Audit;
			const bool bOk = A.Frames > 0 && A.Unseated == 0 && A.BadCapsule == 0 && A.NotNone == 0 && A.Outside == 0 && A.NotInShip == 0
				&& A.BadAirSpace == 0 && A.MaxOffCm < 2.0f && (!bWantAirFull || A.MinAir >= 99.0f);
			Check(bOk, FString::Printf(TEXT("seated through %s: %d frames, unseated %d, capsule wrong %d, movement not None %d, outside %d, out of the ship volume %d (centre %d, top %d [info: the volume ends %.0f cm above the centre], bottom %d)%s, air space not cabin/hold %d, max %.1f cm off the seat, Air min %.0f%s"),
				*A.Phase, A.Frames, A.Unseated, A.BadCapsule, A.NotNone, A.Outside, A.NotInShip, A.PointOut[0], A.PointOut[1], A.VolumeTopAboveCentreCm, A.PointOut[2],
				A.bInShipKnown ? TEXT("") : TEXT(" (no ship volume)"), A.BadAirSpace,
				A.MaxOffCm, A.MinAir, bWantAirFull ? TEXT(" (want 99+)") : TEXT(" (the cabin's own air: not judged)")));
		}

		// ---- hudshots (-RenderOffscreen, Tools/Tests/flight/pillbox_hudshots.sh): the seated gunner's HUD clear of the band
		// repeater (the panel in the left GunnerCornerWidthShare, the vitals row in the right one), shot to Saved/Shots/P1 ----

		// ---- parts (solo): every socket-attached part on its socket (0.5 cm, 1 deg) and every lens on the strip, through a
		// live fit, level and 10 deg aims, Force off and on, a test-spawned turret, and after a servertravel (owned when the
		// level loads). The repeater strip swaps from the cockpit's ThreatBar to the band once the band mesh loads ----

		TWeakObjectPtr<APillboxTurret> PartsSpawned;
		TWeakObjectPtr<UWorld> PartsFirstWorld;

		static FString PartsWhichTurret(const APillboxTurret& Turret)
		{
			return Turret.IsNetStartupActor() ? FString(TEXT("placed turret")) : FString(TEXT("test-spawned turret"));
		}

		bool TickParts(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			switch (Step)
			{
			case 0:
				if (Turret.IsFittedHere())
				{
					PartsFirstWorld = &W;
					CheckParts(Turret, FString::Printf(TEXT("live fit (Force on after load), %s, level"), *PartsWhichTurret(Turret)));
					Turret.DebugTakeAim(0.0f, 10.0f);
					Next(Now, 1.5);
				}
				return true;
			case 1:
				CheckParts(Turret, TEXT("aim 0 / 10"));
				Turret.DebugTakeAim(90.0f, 10.0f);
				Next(Now, 2.0);
				return true;
			case 2:
				CheckParts(Turret, TEXT("aim 90 / 10"));
				Turret.DebugTakeAim(0.0f, 0.0f);
				Exec(W, TEXT("ttm.Upgrade.Force pillbox off"));
				Next(Now, 2.0);
				return true;
			case 3:
				CheckParts(Turret, FString::Printf(TEXT("Force off (fitted %s)"), Turret.IsFittedHere() ? TEXT("yes") : TEXT("no")));
				Exec(W, TEXT("ttm.Upgrade.Force pillbox on"));
				Next(Now, 2.0);
				return true;
			case 4:
			{
				CheckParts(Turret, FString::Printf(TEXT("Force on again (fitted %s)"), Turret.IsFittedHere() ? TEXT("yes") : TEXT("no")));
				// A second turret spawned now, on the first one's transform moved 5 m up, owned from its first frame
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				FTransform At = Turret.GetActorTransform();
				At.AddToTranslation(FVector(0.0f, 0.0f, 500.0f));
				PartsSpawned = W.SpawnActor<APillboxTurret>(APillboxTurret::StaticClass(), At, Params);
				Next(Now, 1.5);
				return true;
			}
			case 5:
				if (APillboxTurret* Spawned = PartsSpawned.Get())
				{
					CheckParts(*Spawned, FString::Printf(TEXT("a turret spawned while owned (fitted %s)"), Spawned->IsFittedHere() ? TEXT("yes") : TEXT("no")));
					Spawned->Destroy();
				}
				else
				{
					Check(false, TEXT("parts: the second turret did not spawn"));
				}
				Exec(W, *FString::Printf(TEXT("servertravel %s"), *UWorld::RemovePIEPrefix(W.GetOutermost()->GetName())));
				Next(Now);
				return true;
			case 6:
				// After the travel: the upgrade is still forced (per process), so the turret is fitted as the level loads
				if (&W != PartsFirstWorld.Get() && W.GetTimeSeconds() > 6.0 && Turret.IsFittedHere())
				{
					CheckParts(Turret, FString::Printf(TEXT("after a servertravel (owned at load), %s"), *PartsWhichTurret(Turret)));
					return Finish();
				}
				if (Now - StepStart > 120.0)
				{
					Check(false, FString::Printf(TEXT("parts: the travel never came back fitted: %s"), *Turret.DescribeState()));
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}

		bool TickHudShots(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			const AToTheMoonHUD* Hud = Cast<AToTheMoonHUD>(PC.GetHUD());
			switch (Step)
			{
			case 0:
				if (Turret.IsFittedHere())
				{
					Exec(W, TEXT("MissionStart Cargo"));
					Next(Now, 3.0);
				}
				return true;
			case 1:
				Exec(W, TEXT("Pillbox man"));
				Exec(W, TEXT("ttm.Pillbox.TestRepeaterLamps 23"));
				Next(Now, 1.5);
				return true;
			case 2:
				Check(Turret.GetGunner() == Me, FString::Printf(TEXT("hudshots: manned: %s"), *Turret.DescribeState()));
				if (UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Me))
				{
					// Two alarms on the vitals row (HURT and COLD), the longest it gets in the cabin
					Vitals->ServerSetVital(TEXT("Health"), 20.0f);
					Vitals->ServerSetVital(TEXT("Warmth"), 25.0f);
				}
				LookTurret(PC, Turret, 0.0f, -2.5f);
				Next(Now, 2.0);
				return true;
			case 3:
				CheckParts(Turret, TEXT("hudshots, manned, aim 0/-2.5"));
				// The keys are still listed (12 s after sitting): the panel at its tallest, SAFE on the ground
				HudShotState(W, PC, Turret, Hud, TEXT("SAFE"), TEXT("safe"));
				// Pillbox P2: the other states in space (ARMED, HEAT, OVERHEATED), each clear of the repeater
				Exec(W, TEXT("EventBlowoutRoll off"));
				Exec(W, TEXT("NavFieldGod on"));
				Exec(W, TEXT("PreflightAllDone"));
				Exec(W, TEXT("ReadyToLaunch"));
				Next(Now, 1.5);
				return true;
			case 4:
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
				Next(Now, 1.0);
				return true;
			case 5:
				if (Turret.GetGun() && Turret.GetGun()->IsArmed())
				{
					Exec(W, TEXT("PillboxHeat 0"));
					LookTurret(PC, Turret, 0.0f, -2.5f);
					Next(Now, 2.0);
				}
				else if (Now - StepStart > 200.0)
				{
					Check(false, TEXT("hudshots: never ARMED after the launch"));
					return Finish();
				}
				return true;
			case 6:
				HudShotState(W, PC, Turret, Hud, TEXT("ARMED"), TEXT("armed"));
				Exec(W, TEXT("PillboxHeat 85"));
				Next(Now, 0.4);
				return true;
			case 7:
				HudShotState(W, PC, Turret, Hud, TEXT("HEAT"), TEXT("heat"));
				Exec(W, TEXT("PillboxHeat 100"));
				Next(Now, 0.6);
				return true;
			case 8:
				HudShotState(W, PC, Turret, Hud, TEXT("OVERHEATED"), TEXT("hot"));
				Next(Now, 1.5);
				return true;
			case 9:
				Exec(W, TEXT("ttm.Pillbox.TestRepeaterLamps 0"));
				return Finish();
			default:
				return Finish();
			}
		}

		/** hudshots: the panel says Want, stays in its corner and left of the repeater's left end on screen; the vitals row
		 *  in its corner; a shot pb_hud_<W>x<H>_<Tag>.png. */
		void HudShotState(UWorld& W, APlayerController& PC, const APillboxTurret& Turret, const AToTheMoonHUD* Hud, const TCHAR* Want, const TCHAR* Tag)
		{
			if (UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(PC.GetPawn()))
			{
				// Two alarms on the vitals row (HURT and COLD), the longest it gets in the cabin
				Vitals->ServerSetVital(TEXT("Health"), 20.0f);
				Vitals->ServerSetVital(TEXT("Warmth"), 25.0f);
			}
			TArray<FString> Lines;
			bool bAmber = false;
			APilotSeat::BuildPilotPanelLines(&PC, Lines, bAmber, true);
			const FString First = Lines.Num() > 0 ? Lines[0] : FString();
			const FVector2D Size = Hud ? Hud->GetLastCanvasSize() : FVector2D::ZeroVector;
			const FBox2D Panel = Hud ? Hud->GetLastGunnerPanelRect() : FBox2D(ForceInit);
			const FBox2D Row = Hud ? Hud->GetLastGunnerVitalsRect() : FBox2D(ForceInit);
			const float Share = Hud ? Hud->GetGunnerCornerWidthShare() : 0.26f;
			// The repeater strip's left end on screen: the least X of its bounds' corners in front of the camera
			float RepeaterLeftX = -1.0f;
			if (const UStaticMeshComponent* Bar = Turret.GetRepeaterBar())
			{
				const FBox Box = Bar->Bounds.GetBox();
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					const FVector P((Corner & 1) ? Box.Max.X : Box.Min.X, (Corner & 2) ? Box.Max.Y : Box.Min.Y, (Corner & 4) ? Box.Max.Z : Box.Min.Z);
					FVector2D Screen;
					if (PC.ProjectWorldLocationToScreen(P, Screen, false))
					{
						RepeaterLeftX = RepeaterLeftX < 0.0f ? Screen.X : FMath::Min(RepeaterLeftX, static_cast<float>(Screen.X));
					}
				}
			}
			Check(First.Contains(Want), FString::Printf(TEXT("hudshots %s: the panel says '%s'"), Tag, *First));
			Check(Size.X > 0.0f && Panel.bIsValid && Panel.Max.X <= Size.X * Share + 1.0f && Panel.Max.Y <= Size.Y && Panel.Min.Y >= 0.0f,
				FString::Printf(TEXT("hudshots %.0fx%.0f %s: the ROCK-BUSTER panel x %.0f-%.0f (%.1f-%.1f %%), y %.0f-%.0f (want right edge within %.0f %%)"),
					Size.X, Size.Y, Tag, Panel.Min.X, Panel.Max.X, 100.0f * Panel.Min.X / FMath::Max(1.0f, Size.X), 100.0f * Panel.Max.X / FMath::Max(1.0f, Size.X),
					Panel.Min.Y, Panel.Max.Y, 100.0f * Share));
			// Windows narrower than 1280 are allowed to overlap (Jake's call via the coordinator, 30 Dec 2026)
			const bool bRepeaterChecked = Size.X >= 1279.0f && RepeaterLeftX > 0.0f;
			Check(!bRepeaterChecked || Panel.Max.X < RepeaterLeftX,
				FString::Printf(TEXT("hudshots %.0fx%.0f %s: the panel's right edge %.0f, the repeater's left end %.0f%s"), Size.X, Size.Y, Tag, Panel.Max.X, RepeaterLeftX,
					bRepeaterChecked ? TEXT("") : TEXT(" (not checked under 1280 wide)")));
			Check(Row.bIsValid && Row.Min.X >= Size.X * (1.0f - Share) - 1.0f && Row.Max.X <= Size.X && Row.Max.Y <= Size.Y,
				FString::Printf(TEXT("hudshots %.0fx%.0f %s: the vitals row x %.0f-%.0f (%.1f-%.1f %%), y %.0f-%.0f (want left edge from %.0f %%)"),
					Size.X, Size.Y, Tag, Row.Min.X, Row.Max.X, 100.0f * Row.Min.X / FMath::Max(1.0f, Size.X), 100.0f * Row.Max.X / FMath::Max(1.0f, Size.X),
					Row.Min.Y, Row.Max.Y, 100.0f * (1.0f - Share)));
			const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Shots/P1")
				/ FString::Printf(TEXT("pb_hud_%.0fx%.0f_%s.png"), Size.X, Size.Y, Tag));
			FScreenshotRequest::RequestScreenshot(File, true, false);
			Check(true, FString::Printf(TEXT("hudshots: shot %s"), *File));
		}

		bool TickPhases(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(&W);
			if (Step >= 3 && Step <= 7)
			{
				AuditSeated(W, Turret, Me);
			}
			switch (Step)
			{
			case 0:
				if (AShipExteriorRoot* Root = AShipExteriorRoot::Get(&W))
				{
					const int32 Spawned = Root->SpawnGrayBoxField();
					Check(true, FString::Printf(TEXT("phases: gray-box field %d actor(s)"), Spawned));
				}
				Exec(W, TEXT("EventBlowoutRoll off"));
				Exec(W, TEXT("NavField off"));
				Exec(W, TEXT("MissionStart Cargo"));
				Next(Now, 3.0);
				return true;
			case 1:
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 1.5);
				return true;
			case 2:
				Check(Turret.GetGunner() == Me, FString::Printf(TEXT("phases: manned at Boarding: %s"), *Turret.DescribeState()));
				if (const UCameraComponent* Camera = PhaseCamera(Me))
				{
					PhaseCamWeight = Camera->PostProcessBlendWeight;
					bPhaseCamMinOverride = Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness;
				}
				Check(Turret.GetGunnerSeat() && Turret.GetGunnerSeat()->GetExposureModifier() == nullptr,
					FString::Printf(TEXT("phases: on the ground, no space exposure on the gunner (camera weight %.2f)"), PhaseCamWeight));
				{
					FString Body;
					const bool bBodyOk14 = IsSeatedBody(Turret, Me, Body);
					Check(bBodyOk14, FString::Printf(TEXT("phases: manned at Boarding: the body on the seat pan: %s"), *Body));
				}
				BeginAudit(TEXT("Boarding, the off-block, the taxi, the takeoff roll, the climb and the white-out"));
				Exec(W, TEXT("MissionJump Launch"));
				Next(Now);
				return true;
			case 3:
				LookTurret(PC, Turret, FMath::Fmod(static_cast<float>(Now - StepStart) * 30.0f, 360.0f), 15.0f);
				if (Launch && Launch->HasTakenOff() && Launch->GetExterior() == EShipExterior::Space)
				{
					if (PhaseMark <= 0.0)
					{
						PhaseMark = Now;
						Check(true, FString::Printf(TEXT("phases: off the ground and in Space after %.0f s"), Now - StepStart));
					}
					if (Now - PhaseMark > 5.0)
					{
						FString Exposure;
						const bool bExposureOk = IsSpaceExposure(PC, Me, Turret, Turret.GetSpaceExposureEV100(), Exposure);
						Check(bExposureOk,
							FString::Printf(TEXT("phases: in Space the gunner's camera has the fixed exposure: %s"), *Exposure));
						// Live tuning: the cvar wins over the property at once
						Exec(W, TEXT("ttm.Pillbox.SpaceEV -2.5"));
						EndAudit(true);
						BeginAudit(TEXT("a door blowout (the decompression draft)"));
						Exec(W, TEXT("EventBlowout"));
						PhaseMark = 0.0;
						Next(Now);
					}
				}
				else if (Now - StepStart > 300.0)
				{
					EndAudit(true);
					Check(false, FString::Printf(TEXT("phases: no takeoff to Space in 300 s (exterior %s)"), Launch ? *ULaunchSequenceComponent::GetExteriorName(Launch->GetExterior()) : TEXT("?")));
					return Finish();
				}
				return true;
			case 4:
				if (Now - StepStart > 12.0)
				{
					{
						FString Exposure;
						const bool bExposureOk = IsSpaceExposure(PC, Me, Turret, -2.5f, Exposure);
						Check(bExposureOk,
							FString::Printf(TEXT("phases: ttm.Pillbox.SpaceEV -2.5 takes over: %s"), *Exposure));
						Exec(W, TEXT("ttm.Pillbox.SpaceEV -99"));
					}
					EndAudit(false);
					BeginAudit(TEXT("rock hits (ShipHit Antenna heavy, Nose, CabinPort)"));
					Exec(W, TEXT("ShipHit Antenna heavy"));
					Exec(W, TEXT("ShipHit Nose"));
					Exec(W, TEXT("ShipHit CabinPort"));
					Next(Now);
				}
				return true;
			case 5:
				if (Now - StepStart > 5.0)
				{
					EndAudit(false);
					BeginAudit(TEXT("felt motion (NavRoll 6 right: the cabin's gravity turns)"));
					Exec(W, TEXT("NavRoll 6 right"));
					Next(Now);
				}
				return true;
			case 6:
				if (Now - StepStart > 9.0)
				{
					EndAudit(false);
					Exec(W, TEXT("ShipRepairAll"));
					Exec(W, TEXT("Pillbox drop"));
					Next(Now, 1.0);
				}
				return true;
			case 7:
				Check(Turret.GetGunner() == nullptr && FMath::Abs(FloorGapCm(Turret, Me)) < 20.0f,
					FString::Printf(TEXT("phases: dropped out in flight: %.0f cm off the floor, capsule %.0f"), FloorGapCm(Turret, Me), CapsuleHalf(Me)));
				if (const UCameraComponent* Camera = PhaseCamera(Me))
				{
					Check(Turret.GetGunnerSeat() && Turret.GetGunnerSeat()->GetExposureModifier() == nullptr
						&& FMath::IsNearlyEqual(Camera->PostProcessBlendWeight, PhaseCamWeight, 0.001f)
						&& Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness == bPhaseCamMinOverride,
						FString::Printf(TEXT("phases: 1 s after dropping out the exposure is given back: weight %.2f (was %.2f), min override %s (was %s)"),
							Camera->PostProcessBlendWeight, PhaseCamWeight, Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness ? TEXT("on") : TEXT("off"),
							bPhaseCamMinOverride ? TEXT("on") : TEXT("off")));
				}
				{
					FString Body;
					const bool bBodyOk15 = IsReleasedBody(Me, Body);
					Check(bBodyOk15, FString::Printf(TEXT("phases: dropped out in flight: the body is back: %s"), *Body));
				}
				return Finish();
			default:
				return Finish();
			}
		}

		bool TickAimHost(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			const AGameStateBase* GameState = W.GetGameState();
			const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
			APawn* Gunner = Turret.GetGunner();
			switch (Step)
			{
			case 0:
				if (Players >= 2 && Gunner && Gunner != Me)
				{
					Next(Now);
				}
				else if (Now - StartReal > 200.0)
				{
					Check(false, TEXT("aim: the client never manned it"));
					return Finish();
				}
				return true;
			case 1:
				if (AimWatch.Tick(Turret, Now) || Now - StepStart > 60.0)
				{
					EvaluateAimWatch(TEXT("the host watches the client gunner"));
					Next(Now);
				}
				return true;
			case 2:
				if (!Gunner)
				{
					Exec(W, TEXT("Pillbox man"));
					Next(Now, 1.5);
				}
				return true;
			case 3:
				Check(Turret.GetGunner() == Me, TEXT("aim: the host mans it for the client to watch"));
				ScriptStart = Now;
				bAimDropArmed = false;
				Next(Now);
				return true;
			case 4:
				if (!RunAimScript(PC, Turret, Now - ScriptStart) && Now - ScriptStart > PillboxAimScriptEndS + 1.0)
				{
					Exec(W, TEXT("Pillbox drop"));
					Next(Now, 0.5);
				}
				return true;
			case 5:
				if (Players < 2 || Now - StepStart > 60.0)
				{
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}

		bool TickAimClient(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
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
					Next(Now, 1.0);
				}
				else if (Now - StepStart > 10.0)
				{
					Check(false, TEXT("aim: never seated on the client"));
					return Finish();
				}
				return true;
			case 2:
				ScriptStart = Now;
				bAimDropArmed = false;
				Next(Now);
				return true;
			case 3:
				if (!RunAimScript(PC, Turret, Now - ScriptStart) && Now - ScriptStart > PillboxAimScriptEndS + 1.0)
				{
					Exec(W, TEXT("Pillbox drop"));
					Next(Now, 1.0);
				}
				return true;
			case 4:
				if (Turret.GetGunner() && Turret.GetGunner() != Me)
				{
					Next(Now);
				}
				else if (Now - StepStart > 30.0)
				{
					Check(false, TEXT("aim: the host never manned it"));
					return Finish();
				}
				return true;
			case 5:
				if (AimWatch.Tick(Turret, Now) || Now - StepStart > 60.0)
				{
					EvaluateAimWatch(TEXT("the client watches the host gunner"));
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}

		TWeakObjectPtr<UWorld> FirstWorld;

		bool TickLateHost(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			const AGameStateBase* GameState = W.GetGameState();
			const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
			switch (Step)
			{
			case 0:
				FirstWorld = &W;
				Exec(W, TEXT("Pillbox man"));
				Next(Now, 1.5);
				return true;
			case 1:
				Check(Turret.GetGunner() == Me, TEXT("late: the host is on the gun before anyone joins"));
				Next(Now);
				return true;
			case 2:
				LookTurret(PC, Turret, PillboxLateYaw, PillboxLatePitch);
				if (Players >= 2)
				{
					Next(Now);
				}
				else if (Now - StepStart > 200.0)
				{
					Check(false, TEXT("late: nobody joined"));
					return Finish();
				}
				return true;
			case 3:
				LookTurret(PC, Turret, PillboxLateYaw, PillboxLatePitch);
				if (Now - StepStart > 12.0)
				{
					Check(Turret.GetGunner() == Me, TEXT("late: still on the gun, the host travels seated (servertravel)"));
					W.ServerTravel(TEXT("/Game/Maps/Test/Lvl_CargoRun?listen"));
					Next(Now, 2.0);
				}
				return true;
			case 4:
				if (&W != FirstWorld.Get() && Players >= 2 && W.GetTimeSeconds() > 8.0)
				{
					const UCharacterMovementComponent* Move = Cast<ACharacter>(Me) ? Cast<ACharacter>(Me)->GetCharacterMovement() : nullptr;
					const float FullHalf = Me->GetClass()->GetDefaultObject<ACharacter>() && Me->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()
						? Me->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 96.0f;
					Check(Turret.GetGunner() == nullptr && !Turret.IsLadderDown() && FMath::IsNearlyEqual(CapsuleHalf(Me), FullHalf, 0.5f) && Move && Move->MovementMode != MOVE_None,
						FString::Printf(TEXT("late: after the travel the host is off the gun: %s, capsule %.0f, movement %d"), *Turret.DescribeState(), CapsuleHalf(Me), Move ? static_cast<int32>(Move->MovementMode) : -1));
					Exec(W, TEXT("Pillbox man"));
					Next(Now, 1.5);
				}
				else if (Now - StepStart > 120.0)
				{
					Check(false, FString::Printf(TEXT("late: the travel never finished with the client back (players %d)"), Players));
					return Finish();
				}
				return true;
			case 5:
				LookTurret(PC, Turret, PillboxLateYaw2, PillboxLatePitch2);
				if (Now - StepStart > 8.0)
				{
					Check(Turret.GetGunner() == Me, TEXT("late: the host quits seated"));
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}

		bool TickLateClient(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			APawn* Gunner = Turret.GetGunner();
			switch (Step)
			{
			case 0:
				FirstWorld = &W;
				if (Gunner && Gunner != Me)
				{
					Next(Now, 0.3);
				}
				else if (Now - StartReal > 60.0)
				{
					Check(false, FString::Printf(TEXT("late: the host's gunner never showed here: %s"), *Turret.DescribeState()));
					return Finish();
				}
				return true;
			case 1:
				// 0.3 s after the gunner showed: the bubble is where the gunner looks (snapped, not swinging from 0 at 120 deg/s)
				Check(BubbleAt(Turret, PillboxLateYaw, 1.0f) && FMath::IsNearlyEqual(Turret.GetShownBarrelPitchDeg(), PillboxLatePitch, 1.0f),
					FString::Printf(TEXT("late joiner: the bubble at once where the host aims: %s (want %.1f / %.1f)"), *Turret.DescribeState(), PillboxLateYaw, PillboxLatePitch));
				Check(Gunner && FMath::IsNearlyEqual(CapsuleHalf(Gunner), 40.0f, 0.5f) && Turret.IsLadderDown(),
					FString::Printf(TEXT("late joiner: the host gunner's capsule %.0f here, ladder %s"), CapsuleHalf(Gunner), Turret.IsLadderDown() ? TEXT("down") : TEXT("ROLLED")));
				CheckParts(Turret, TEXT("late joiner"));
				Next(Now);
				return true;
			case 2:
				if (&W != FirstWorld.Get())
				{
					Next(Now, 2.0);
				}
				else if (Now - StepStart > 120.0)
				{
					Check(false, TEXT("late: the host's travel never came"));
					return Finish();
				}
				return true;
			case 3:
				if (&W != FirstWorld.Get() && W.GetNetMode() == NM_Client)
				{
					FirstWorld = &W;
					Check(Gunner == nullptr || (Gunner != Me && FMath::IsNearlyEqual(CapsuleHalf(Gunner), 40.0f, 0.5f) && Turret.IsLadderDown()),
						FString::Printf(TEXT("late: followed the travel: %s"), *Turret.DescribeState()));
					CheckParts(Turret, TEXT("late joiner after the travel"));
					Next(Now);
				}
				return true;
			case 4:
				if (Gunner && Gunner != Me && Now - StepStart > 4.0)
				{
					if (BubbleAt(Turret, PillboxLateYaw2, 1.0f))
					{
						Check(true, FString::Printf(TEXT("late: after the travel the bubble follows the host again: %s"), *Turret.DescribeState()));
						Next(Now);
					}
				}
				if (Now - StepStart > 60.0)
				{
					Check(false, FString::Printf(TEXT("late: after the travel the bubble never followed: %s"), *Turret.DescribeState()));
					Next(Now);
				}
				return true;
			case 5:
				// The host quits seated: this client is dropped (back to a standalone world), with no crash
				if (W.GetNetMode() != NM_Client)
				{
					Check(true, FString::Printf(TEXT("late: the host quit seated: this client fell back to %s"), *W.GetMapName()));
					return Finish();
				}
				if (Now - StepStart > 90.0)
				{
					Check(false, TEXT("late: the host never quit"));
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}

		/** A sweep with the pawn's own capsule channel and responses (what its movement's sweeps use): the hit, if any. */
		static bool PawnSweep(UWorld& W, const APawn* Pawn, const FVector& From, const FVector& To, float Radius, FHitResult& OutHit)
		{
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
			if (!Capsule)
			{
				return false;
			}
			FCollisionQueryParams Params(TEXT("PillboxTestSweep"), false, Pawn);
			FCollisionResponseParams Responses;
			Responses.CollisionResponse = Capsule->GetCollisionResponseToChannels();
			return W.SweepSingleByChannel(OutHit, From, To, FQuat::Identity, Capsule->GetCollisionObjectType(), FCollisionShape::MakeSphere(Radius), Params, Responses);
		}

		FVector CollideStart = FVector::ZeroVector;
		float CollideYaw = 0.0f;

		bool TickCollide(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			ACharacter* Character = Cast<ACharacter>(Me);
			UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
			const FTransform TF = Turret.GetActorTransform();
			const float Half = CapsuleHalf(Me);
			auto PlaceAt = [&](const FVector& Local)
			{
				Me->SetActorLocation(TF.TransformPosition(Local), false, nullptr, ETeleportType::TeleportPhysics);
				if (Move)
				{
					Move->StopMovementImmediately();
					Move->SetMovementMode(MOVE_Falling);
				}
			};
			auto LocalOf = [&TF, Me]() { return TF.InverseTransformPosition(Me->GetActorLocation()); };
			switch (Step)
			{
			case 0:
				Check(Turret.IsFittedHere() && Move, TEXT("collide: fitted, a walking pawn"));
				Exec(W, TEXT("EventBlowoutRoll off"));
				Turret.DebugTakeAim(0.0f, 10.0f);
				// On the crown of the dome (its still copy's top is TF Z 96)
				PlaceAt(FVector(0.0f, 0.0f, 96.0f + Half + 15.0f));
				Next(Now, 2.0);
				return true;
			case 1:
			{
				const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(Character->GetMovementBaseObject());
				Check(Move->MovementMode == MOVE_Walking && Base == Turret.GetBubbleCollision(),
					FString::Printf(TEXT("collide: standing on the dome (mode %d, base %s, turret Z %.0f)"), static_cast<int32>(Move->MovementMode), *GetNameSafe(Base), LocalOf().Z - Half));
				CollideStart = Me->GetActorLocation();
				CollideYaw = Me->GetActorRotation().Yaw;
				Next(Now);
				return true;
			}
			case 2:
			{
				// The bubble turns 180 under the pawn (120 deg/s, as a gunner would turn it)
				const float T = static_cast<float>(Now - StepStart);
				Turret.DebugTakeAim(FMath::Min(180.0f, 120.0f * T), 10.0f);
				if (T > 3.0f)
				{
					const float Moved = static_cast<float>(FVector::Dist2D(CollideStart, Me->GetActorLocation()));
					const float Turned = FMath::Abs(FMath::FindDeltaAngleDegrees(CollideYaw, Me->GetActorRotation().Yaw));
					Check(BubbleAt(Turret, 180.0f, 1.0f) && Moved < 3.0f && Turned < 1.0f,
						FString::Printf(TEXT("collide: the bubble turned 180 under the pawn on the dome (shown %.1f): moved %.1f cm, turned %.1f deg"), Turret.GetShownBubbleYawDeg(), Moved, Turned));
					Turret.DebugTakeAim(0.0f, 0.0f);
					Next(Now, 2.5);
				}
				return true;
			}
			case 3:
				// Beside the dome on the crown, in line with the left barrel (Y -86), 2.5 m forward: walk aft through the barrel
				Turret.DebugTakeAim(0.0f, 0.0f);
				PlaceAt(FVector(250.0f, -86.0f, 10.0f + Half));
				Next(Now, 1.5);
				return true;
			case 4:
				Turret.DebugTakeAim(0.0f, 0.0f);
				Check(Move->MovementMode == MOVE_Walking && BubbleAt(Turret, 0.0f, 0.5f),
					FString::Printf(TEXT("collide: on the crown beside the dome (turret %s), capsule r %.0f, the barrels forward (%.1f)"), *LocalOf().ToCompactString(),
						Character->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), Turret.GetShownBubbleYawDeg()));
				Next(Now);
				return true;
			case 5:
				Me->AddMovementInput(-TF.GetUnitAxis(EAxis::X), 1.0f);
				if (Now - StepStart > 3.0)
				{
					const FVector L = LocalOf();
					// Through the barrel (it spans X 0..100 at Y -86): the capsule's centre gets past X 100 + its radius
					const float Radius = Character->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
					Check(L.X < 100.0f, FString::Printf(TEXT("collide: walked aft through the left barrel (barrels at %.1f): at turret X %.0f after 3 s (a blocking barrel would stop it at X 100 + r %.0f)"),
						Turret.GetShownBubbleYawDeg(), L.X, Radius));
					PlaceAt(FVector(250.0f, 0.0f, 10.0f + Half));
					Next(Now, 1.5);
				}
				return true;
			case 6:
				Me->AddMovementInput(-TF.GetUnitAxis(EAxis::X), 1.0f);
				if (Now - StepStart > 3.0)
				{
					const FVector L = LocalOf();
					Check(L.X > 110.0f, FString::Printf(TEXT("collide: walked aft at the dome: the collar stops it at turret X %.0f (want > 110)"), L.X));
					Next(Now);
				}
				return true;
			case 7:
			{
				// EVA: the pawn's own sweeps (rail, float and jets all move with these): through the barrel, into the dome
				FHitResult Hit;
				// The barrel's box (body and fins, X -16..44 from the trunnion at Y -86, Z 46) crossed straight down at X 20,
				// stopping above the band and clear of the dome
				const FVector SweepTop = TF.TransformPosition(FVector(20.0f, -86.0f, 150.0f));
				const FVector SweepEnd = TF.TransformPosition(FVector(20.0f, -86.0f, 55.0f));
				const bool bBarrel = PawnSweep(W, Me, SweepTop, SweepEnd, 20.0f, Hit);
				FHitResult Seen;
				FCollisionQueryParams TraceParams(TEXT("PillboxTestTrace"), false, Me);
				const bool bVisible = W.SweepSingleByChannel(Seen, SweepTop, SweepEnd, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(20.0f), TraceParams);
				Check(!bBarrel && bVisible && Seen.GetComponent() && (Seen.GetComponent() == Turret.GetBarrel(false) || Seen.GetComponent() == Turret.GetBarrel(true)),
					FString::Printf(TEXT("collide: a pawn sweep down through the barrel hits %s (want nothing); a Visibility sweep there hits %s (the barrel)"),
						bBarrel ? *GetNameSafe(Hit.GetComponent()) : TEXT("nothing"), bVisible ? *GetNameSafe(Seen.GetComponent()) : TEXT("nothing")));
				const bool bDome = PawnSweep(W, Me, TF.TransformPosition(FVector(250.0f, 0.0f, 70.0f)), TF.TransformPosition(FVector(0.0f, 0.0f, 70.0f)), 30.0f, Hit);
				Check(bDome && Hit.GetComponent() == Turret.GetBubbleCollision(),
					FString::Printf(TEXT("collide: a pawn sweep into the dome hits %s at turret X %.0f (want BubbleCollision)"), bDome ? *GetNameSafe(Hit.GetComponent()) : TEXT("nothing"),
						bDome ? TF.InverseTransformPosition(Hit.Location).X : 0.0f));
				return Finish();
			}
			default:
				return Finish();
			}
		}

		/** Inside the collar and dome as built (turret frame, cm; Docs/Art/Pillbox_Brief.md), less Margin. */
		static bool InsideDomeSolid(const FVector& L, float Margin)
		{
			const float R = FVector2D(L.X, L.Y).Size();
			if (L.Z >= -22.0f + Margin && L.Z <= 12.0f && R < 94.0f - Margin)
			{
				return true;
			}
			if (L.Z > 12.0f && L.Z <= 28.0f && R < 80.0f - Margin)
			{
				return true;
			}
			return L.Z > 28.0f && FVector::Dist(L, FVector(0.0f, 0.0f, 28.0f)) < 66.0f - Margin;
		}

		/** The wrap's lines to spacewalkers walking or jetting past the pillbox: lines cut through the dome, length jumps. */
		void WrapSurvey(UWorld& W, const APillboxTurret& Turret, const FVector& DRing, const TCHAR* Label, int32& OutCuts, int32& OutLines, float& OutWorstJump,
			float& OutDeepest, TArray<float>* OutLengths)
		{
			const FTTMEvaTetherPath Path = FTTMEvaTetherPath::Make(&W, DRing, true);
			const FTransform TF = Turret.GetActorTransform();
			OutCuts = 0;
			OutLines = 0;
			OutWorstJump = 0.0f;
			OutDeepest = 0.0f;
			// (lateral, height above the crown there): along the crown line, beside the dome, over its top, a jet pass wide
			const FVector2D Lanes[] = { FVector2D(0.0, 40.0), FVector2D(0.0, 130.0), FVector2D(50.0, 60.0), FVector2D(-110.0, 30.0), FVector2D(120.0, 90.0), FVector2D(-200.0, 60.0) };
			for (const FVector2D& Lane : Lanes)
			{
				const float CrownZ = 150.0f + FMath::Sqrt(FMath::Max(220.0f * 220.0f - static_cast<float>(Lane.X * Lane.X), 0.0f)) - 370.0f;
				float LastLength = -1.0f;
				for (float X = -400.0f; X <= 700.0f; X += 10.0f)
				{
					const FVector Local(X, static_cast<float>(Lane.X), CrownZ + static_cast<float>(Lane.Y));
					if (InsideDomeSolid(Local, -35.0f))
					{
						LastLength = -1.0f;	// a pawn can't be here (inside the dome grown by a capsule)
						continue;
					}
					const FVector P = TF.TransformPosition(Local);
					FTTMEvaTetherPath::FBends Bends;
					Path.GetBends(P, Bends);
					Bends.Add(P);
					++OutLines;
					bool bCut = false;
					FVector Prev = Path.DRing;
					for (const FVector& Bend : Bends)
					{
						const float Span = static_cast<float>(FVector::Dist(Prev, Bend));
						for (float S = 0.0f; S <= Span; S += 2.0f)
						{
							const FVector At = TF.InverseTransformPosition(FMath::Lerp(Prev, Bend, S / FMath::Max(Span, 1.0f)));
							if (InsideDomeSolid(At, 1.0f))
							{
								bCut = true;
								const float Depth = FMath::Min(94.0f - FVector2D(At.X, At.Y).Size(), 66.0f - static_cast<float>(FVector::Dist(At, FVector(0.0f, 0.0f, 28.0f))));
								OutDeepest = FMath::Max(OutDeepest, At.Z > 28.0f ? 66.0f - static_cast<float>(FVector::Dist(At, FVector(0.0f, 0.0f, 28.0f))) : Depth);
							}
						}
						Prev = Bend;
					}
					OutCuts += bCut ? 1 : 0;
					const float Length = Path.LengthTo(P);
					if (OutLengths)
					{
						OutLengths->Add(Length);
					}
					if (LastLength >= 0.0f)
					{
						OutWorstJump = FMath::Max(OutWorstJump, FMath::Abs(Length - LastLength) - 10.0f);
					}
					LastLength = Length;
				}
			}
			UE_LOG(LogPillbox, Display, TEXT("PILLBOXTEST wrap %s: pillbox in the wrap %s, %d lines, %d cut the collar or dome (deepest %.0f cm), worst length jump %.1f cm past the 10 cm step"),
				Label, Path.bPillboxInWrap ? TEXT("yes") : TEXT("no"), OutLines, OutCuts, OutDeepest, OutWorstJump);
		}

		TArray<float> WrapLengths;

		bool TickWrap(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, double Now)
		{
			AEvaTetherReel* Reel = nullptr;
			for (TActorIterator<AEvaTetherReel> It(&W); It; ++It)
			{
				Reel = *It;
				break;
			}
			if (!Reel)
			{
				Check(false, TEXT("wrap: no tether reel in the level"));
				return Finish();
			}
			const FVector DRing = Reel->GetDRingLocation();
			int32 Cuts = 0, Lines = 0;
			float Jump = 0.0f, Deep = 0.0f;
			switch (Step)
			{
			case 0:
				WrapLengths.Reset();
				WrapSurvey(W, Turret, DRing, TEXT("fitted"), Cuts, Lines, Jump, Deep, &WrapLengths);
				Check(Turret.IsFittedHere() && Lines > 100 && Cuts == 0 && Jump < 25.0f,
					FString::Printf(TEXT("wrap fitted: %d lines past the pillbox, %d cut the collar or dome (deepest %.0f cm), worst jump %.1f cm"), Lines, Cuts, Deep, Jump));
				// The bubble turns: the wrap is the still collar and dome, so nothing changes
				Turret.DebugTakeAim(135.0f, 40.0f);
				Next(Now, 2.0);
				return true;
			case 1:
			{
				TArray<float> Turned;
				WrapSurvey(W, Turret, DRing, TEXT("fitted, bubble turned"), Cuts, Lines, Jump, Deep, &Turned);
				float Worst = 0.0f;
				for (int32 Index = 0; Index < FMath::Min(Turned.Num(), WrapLengths.Num()); ++Index)
				{
					Worst = FMath::Max(Worst, FMath::Abs(Turned[Index] - WrapLengths[Index]));
				}
				Check(Turned.Num() == WrapLengths.Num() && Worst < 0.01f && BubbleAt(Turret, 135.0f, 1.0f),
					FString::Printf(TEXT("wrap: the bubble turned to %.0f: the lines are unchanged (worst %.3f cm)"), Turret.GetShownBubbleYawDeg(), Worst));
				Exec(W, TEXT("ttm.Upgrade.Force pillbox off"));
				Next(Now, 2.0);
				return true;
			}
			case 2:
				WrapSurvey(W, Turret, DRing, TEXT("not fitted (the cap)"), Cuts, Lines, Jump, Deep, nullptr);
				Check(!Turret.IsFittedHere() && !FTTMEvaTetherPath::Make(&W, DRing, true).bPillboxInWrap && Jump < 25.0f,
					FString::Printf(TEXT("wrap not fitted: the cap as before (no pillbox obstacle); %d of %d lines would pass where the dome stands (deepest %.0f cm)"), Cuts, Lines, Deep));
				return Finish();
			default:
				return Finish();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs PillboxTestCommand(
		TEXT("ttm.PillboxTest"),
		TEXT("Headless Pillbox P1 test: ttm.PillboxTest <solo|host|client|measure [seed <n>]|aimhost|aimclient|latehost|lateclient|phases|collide|wrap|use|usehost|useclient|parts|hudshots> [quit]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Role = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("solo"));
			FPillboxTestRun::Active() = MakeUnique<FPillboxTestRun>(World, Role, Args.Contains(TEXT("quit")));
			const int32 SeedAt = Args.IndexOfByKey(TEXT("seed"));
			if (SeedAt != INDEX_NONE && Args.IsValidIndex(SeedAt + 1))
			{
				FPillboxTestRun::Active()->Seed = FCString::Atoi(*Args[SeedAt + 1]);
			}
		}));
}

#endif // !UE_BUILD_SHIPPING
