// Copyright Epic Games, Inc. All Rights Reserved.

// Headless R3 test, gameplay-coder. Not in Shipping builds (Docs/RewardLoop_Plan.md "R3 build spec").
//
//   ttm.UpgradeTest [seats] [quit]
//
// On the listen host, one process, no client. Logs UPGRADETEST ok|FAIL lines and one UPGRADETEST PASS|FAIL line.
// Tools/Tests/reward/upgrade_headless.sh runs both modes.
//
// Default (Lvl_CargoRun):
//  - FUpgradeTuning's defaults are Data/Milestone5_Rewards.csv's Upgrade rows;
//  - the Hangar: UPG_QuickRatchet ordered solo (paid at once, fitted, "Fitted: ..." line), returned; ordered with a crew of
//    two (pending, countersigned by the other, fitted), returned; IsOwned follows OwnedIds; ttm.Upgrade.Force on/off/auto;
//  - a cargo run: the tie-down hold times (1.5 / 1.0 s, x0.5 owned), a hold's time fixed at its start, the prompt, the
//    ratchet heads; the self-latch: a crate set down by hand latches (by one point only, counted), and not when the
//    upgrade isn't owned, thrown, teleported, while held, a bag, or stacked on other cargo (traced once, not every
//    0.75 s); a hand strap is counted;
//  - the refuel: the 18 m hose at the open, the collar, the clamp holding the 1st and 3rd unbraced surge and not the 2nd,
//    the port lamp's winks, and no clamp when not owned.
// seats (Lvl_PassengerRun): the cushions shown, a seated loss x0.6, a standing loss and a gain unchanged, thrown from
// the seat -20 either way.
// The company is a test sandbox (nothing saved) and every forced ownership goes back to auto at the end.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Company/Catalogue.h"
#include "Company/CompanyComponent.h"
#include "Company/TTMCompanySave.h"
#include "Company/UpgradeFit.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerSeat.h"
#include "Physics/CargoCrate.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/PeoplePullComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/FuelPortSocket.h"
#include "Preflight/TieDownPoint.h"
#include "Refuel/FuelPumpStation.h"
#include "Refuel/RefuelBridge.h"
#include "Refuel/RefuelComponent.h"
#include "Repair/ShipRepairComponent.h"
#include "Vitals/CrewSpectate.h"
#include "ToTheMoonGameMode.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/OutputDeviceRedirector.h"

namespace TTMUpgradeTestLocal
{
	const TCHAR* const UpgradeTestKeyB = TEXT("upgradetest-b");

	enum class EUpgradeLatchRelease : uint8 { Drop, Throw, Teleport };

	struct FUpgradeLatchCase
	{
		const TCHAR* Name;
		bool bOwned;
		EUpgradeLatchRelease Release;
		float HoldSeconds;		// held over the spot this long before the release
		bool bBag;
		bool bStack;			// set down on top of another crate
		bool bExpectStrapped;
	};

	const FUpgradeLatchCase UpgradeLatchCases[] = {
		{ TEXT("setdown"), true, EUpgradeLatchRelease::Drop, 1.0f, false, false, true },
		{ TEXT("not owned"), false, EUpgradeLatchRelease::Drop, 1.0f, false, false, false },
		{ TEXT("thrown"), true, EUpgradeLatchRelease::Throw, 1.0f, false, false, false },
		{ TEXT("teleported"), true, EUpgradeLatchRelease::Teleport, 0.0f, false, false, false },
		{ TEXT("held, then set down"), true, EUpgradeLatchRelease::Drop, 3.0f, false, false, true },
		{ TEXT("a bag"), true, EUpgradeLatchRelease::Drop, 1.0f, true, false, false },
		{ TEXT("stacked"), true, EUpgradeLatchRelease::Drop, 1.0f, false, true, false },
	};

	enum class EUpgradeStep : uint8
	{
		WaitWorld, Hangar, HangarFit, HangarDuo, Force, Mission, ToHold, Setup, HoldTimes, Place, Grab, Nudge, Hold, Release, Wait,
		WaitMore, CaseEnd, HandStrap, RefuelJump, RefuelSeat, Surge, SurgeWait, Seats, SeatsCheck, Done
	};

	class FUpgradeTestRun
	{
	public:
		FUpgradeTestRun(UWorld* InWorld, bool bInQuit, bool bInSeats) : World(InWorld), bQuit(bInQuit), bSeats(bInSeats)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FUpgradeTestRun::Tick));
			UE_LOG(LogCompany, Display, TEXT("UPGRADETEST started (%s)"), bSeats ? TEXT("seats") : TEXT("cargo"));
		}
		~FUpgradeTestRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }
		static TUniquePtr<FUpgradeTestRun>& Active() { static TUniquePtr<FUpgradeTestRun> Run; return Run; }

	private:
		TWeakObjectPtr<UWorld> World;
		bool bQuit = false;
		bool bSeats = false;
		FTSTicker::FDelegateHandle Handle;
		EUpgradeStep Step = EUpgradeStep::WaitWorld;
		double StepAt = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bFinished = false;
		bool bSandbox = false;
		int64 RealSaveSize = -1;
		FDateTime RealSaveTime;

		// The cargo cases
		int32 CaseIndex = 0;
		int32 NudgeTries = 0;
		/** The latch hint's look-up check in the long-hold case: 0 not yet, 1 looking straight ahead, 2 done. */
		int32 HintPhase = 0;
		TWeakObjectPtr<ATieDownPoint> Point;
		TWeakObjectPtr<ACargoCrate> CrateA;
		TWeakObjectPtr<ACargoCrate> Bag;
		TWeakObjectPtr<ACargoCrate> Base;		// the stack's bottom crate (spawned, not on the manifest)
		FVector PointFloor = FVector::ZeroVector;
		FVector Inward = FVector::YAxisVector;	// from the point toward the hold's centre line
		int32 SelfLatchBefore = 0;
		int32 OnCargoBefore = 0;
		int32 OnCargoAfterFirst = 0;

		// The refuel
		int32 SurgeIndex = 0;
		int32 ClampBefore = 0;
		int32 PopBefore = 0;
		bool bSawWink = false;

		// The seats
		TWeakObjectPtr<APassengerCharacter> Pax;
		TWeakObjectPtr<APassengerSeat> Seat;

		void Next(EUpgradeStep InStep, double Now) { Step = InStep; StepAt = Now; }

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogCompany, Display, TEXT("UPGRADETEST %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What);
		}

		void Note(const FString& What)
		{
			UE_LOG(LogCompany, Display, TEXT("UPGRADETEST note %s"), *What);
		}

		void Exec(UWorld* W, const TCHAR* Command)
		{
			UE_LOG(LogCompany, Display, TEXT("UPGRADETEST exec: %s"), Command);
			if (APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr)
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		static void Force(UWorld* W, FName Id, int32 State)
		{
			if (UCompanyComponent* Company = UCompanyComponent::Get(W))
			{
				Company->SetForcedOwnership(Id, State);
			}
		}

		void Finish(UWorld* W, const TCHAR* Why)
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			if (W)
			{
				for (const FName& Id : UUpgradeFitSubsystem::GetWatchedIds())
				{
					Force(W, Id, -1);
				}
				if (ACargoCrate* Spawned = Base.Get())
				{
					Spawned->Destroy();
				}
				ATieDownPoint::SetSelfLatchEveryTickForTest(false);
				if (UCompanyComponent* Company = UCompanyComponent::Get(W); Company && bSandbox)
				{
					Company->EndTestSandbox();
				}
			}
			if (FApp::IsUnattended() && bSandbox)
			{
				const FString RealPath = UTTMCompanySave::GetSlotFilePath(1, false);
				const int64 Size = IFileManager::Get().FileSize(*RealPath);
				const FDateTime Time = IFileManager::Get().GetTimeStamp(*RealPath);
				Check(Size == RealSaveSize && Time == RealSaveTime, FString::Printf(TEXT("the real save %s is untouched"), *RealPath));
			}
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogCompany, Display, TEXT("UPGRADETEST %s %d checks, %d bad (%s)"), bPass ? TEXT("PASS") : TEXT("FAIL"), Checks, Bad, Why);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		static APlayerController* PCOf(UWorld* W) { return W ? W->GetFirstPlayerController() : nullptr; }
		static ACharacter* PawnOf(UWorld* W) { const APlayerController* PC = PCOf(W); return PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr; }

		static FVector FloorUnder(UWorld* W, const FVector& At, const AActor* Ignore)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(UpgradeTestFloor), false, Ignore);
			if (W->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 150), At - FVector(0, 0, 400), ECC_WorldStatic, Params))
			{
				return Hit.ImpactPoint;
			}
			return At;
		}

		static float HalfHeightOf(const ACargoCrate& Crate)
		{
			const UPrimitiveComponent* Body = Crate.GetCrateMesh();
			return Body ? static_cast<float>(Body->CalcBounds(FTransform::Identity).BoxExtent.Z) : 25.f;
		}

		static void PlaceCrate(ACargoCrate& Crate, const FVector& FloorPoint, float Yaw)
		{
			if (Crate.IsSecured())
			{
				Crate.SetSecured(false);
			}
			Crate.SetActorLocationAndRotation(FloorPoint + FVector(0, 0, HalfHeightOf(Crate) + 1.0f), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::ResetPhysics);
			if (UPrimitiveComponent* Body = Crate.GetCrateMesh(); Body && Body->IsSimulatingPhysics())
			{
				Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				Body->WakeAllRigidBodies();
			}
		}

		static FVector CentreOf(const AActor* Actor)
		{
			const UCargoItemComponent* Item = Actor ? Actor->FindComponentByClass<UCargoItemComponent>() : nullptr;
			return Item ? Item->GetCargoCentre() : (Actor ? Actor->GetActorLocation() : FVector::ZeroVector);
		}

		static int32 PointsStrapping(UWorld* W, const AActor* Crate)
		{
			int32 Count = 0;
			for (TActorIterator<ATieDownPoint> It(W); It; ++It)
			{
				Count += (Crate && It->GetStrappedCrate() == Crate) ? 1 : 0;
			}
			return Count;
		}

		static void ReleaseAllStraps(UWorld* W)
		{
			for (TActorIterator<ATieDownPoint> It(W); It; ++It)
			{
				if (It->GetStrappedCrate())
				{
					It->ReleaseStrap(TEXT("ttm.UpgradeTest"));
				}
			}
		}

		const FUpgradeLatchCase& CurrentCase() const
		{
			return UpgradeLatchCases[FMath::Min<int32>(CaseIndex, UE_ARRAY_COUNT(UpgradeLatchCases) - 1)];
		}

		ACargoCrate* CaseCrate() const
		{
			return CurrentCase().bBag ? Bag.Get() : CrateA.Get();
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			if (!W || bFinished)
			{
				return !bFinished;
			}
			const double Now = W->GetTimeSeconds();
			const double In = Now - StepAt;
			if (Now > 500.0)
			{
				Check(false, FString::Printf(TEXT("timed out in step %d"), static_cast<int32>(Step)));
				Finish(W, TEXT("timeout"));
				return false;
			}
			APlayerController* PC = PCOf(W);
			ACharacter* Me = PawnOf(W);
			UCompanyComponent* Company = UCompanyComponent::Get(W);
			UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(W);
			if (Step != EUpgradeStep::WaitWorld && (!PC || !Company || !Fit))
			{
				Check(false, TEXT("lost the controller, the company or the fit subsystem"));
				Finish(W, TEXT("lost"));
				return false;
			}
			switch (Step)
			{
			case EUpgradeStep::WaitWorld:
				if (W->HasBegunPlay() && Me && PC && PC->PlayerState && Company && Fit && Company->GetNetState().Slot != 0 && Now > 4.0)
				{
					RealSaveSize = IFileManager::Get().FileSize(*UTTMCompanySave::GetSlotFilePath(1, false));
					RealSaveTime = IFileManager::Get().GetTimeStamp(*UTTMCompanySave::GetSlotFilePath(1, false));
					Company->BeginTestSandbox(TEXT("ttm.UpgradeTest"));
					bSandbox = Company->IsTestSandbox();
					Check(bSandbox, TEXT("the test sandbox is on: saving off"));
					for (const FName& Id : UUpgradeFitSubsystem::GetWatchedIds())
					{
						Force(W, Id, 0);
					}
					if (bSeats)
					{
						Force(W, TTMUpgrades::PaddedSeats(), 1);
						Exec(W, TEXT("MissionStart Passenger"));
						Next(EUpgradeStep::Seats, Now);
						break;
					}
					StepTuningAndHangar(W, PC, Company, Fit);
					Next(EUpgradeStep::HangarFit, Now);
				}
				else if (Now > 60.0)
				{
					Check(false, TEXT("no pawn, company slot or fit subsystem after 60 s"));
					Finish(W, TEXT("setup"));
				}
				break;
			case EUpgradeStep::HangarFit:
				if (In > 0.3)
				{
					StepHangarFitted(W, PC, Company, Fit);
					Next(EUpgradeStep::HangarDuo, Now);
				}
				break;
			case EUpgradeStep::HangarDuo:
				if (In > 0.3)
				{
					StepHangarDuo(W, PC, Company);
					Next(EUpgradeStep::Force, Now);
				}
				break;
			case EUpgradeStep::Force:
				if (In > 0.3)
				{
					StepForceCommand(W);
					Exec(W, TEXT("EventBlowoutRoll off"));
					Exec(W, TEXT("MissionStart Cargo"));
					Next(EUpgradeStep::Mission, Now);
				}
				break;
			case EUpgradeStep::Mission:
				if (In > 2.0)
				{
					Exec(W, TEXT("CargoToHold all"));
					Next(EUpgradeStep::ToHold, Now);
				}
				break;
			case EUpgradeStep::ToHold:
				if (In > 3.0)
				{
					Next(StepSetup(W, Me) ? EUpgradeStep::HoldTimes : EUpgradeStep::Done, Now);
				}
				break;
			case EUpgradeStep::HoldTimes:
				if (In > 0.3)
				{
					StepHoldTimes(W, PC);
					SelfLatchBefore = Fit->GetStrapCount(ETTMStrapKind::SelfLatch);
					Next(EUpgradeStep::Place, Now);
				}
				break;
			case EUpgradeStep::Place:
			{
				const FUpgradeLatchCase& Case = CurrentCase();
				ACargoCrate* Crate = CaseCrate();
				ATieDownPoint* P = Point.Get();
				if (!Crate || !P || !Me)
				{
					if (Case.bBag && !Bag.IsValid())
					{
						Note(TEXT("a bag: no liftable bag in this level, not checked"));
						Next(EUpgradeStep::CaseEnd, Now);
						break;
					}
					Check(false, TEXT("lost the crate, the point or the pawn"));
					Finish(W, TEXT("lost"));
					return false;
				}
				ReleaseAllStraps(W);
				const float Half = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				const FVector Facing = -Inward;
				Me->SetActorLocationAndRotation(FloorUnder(W, PointFloor + Inward * 190.0, Me) + FVector(0, 0, Half + 2.0f), Facing.Rotation(), false, nullptr,
					ETeleportType::TeleportPhysics);
				Me->GetCharacterMovement()->Velocity = FVector::ZeroVector;
				PC->SetControlRotation(FRotator(-35.f, Facing.Rotation().Yaw, 0.f));
				if (Case.Release == EUpgradeLatchRelease::Teleport)
				{
					Force(W, TTMUpgrades::QuickRatchet(), Case.bOwned ? 1 : 0);
					PlaceCrate(*Crate, FloorUnder(W, PointFloor + Inward * 40.0, Crate), Facing.Rotation().Yaw);
					Next(EUpgradeStep::Wait, Now);
					break;
				}
				PlaceCrate(*Crate, FloorUnder(W, PointFloor + Inward * 90.0, Crate), Facing.Rotation().Yaw);
				Next(EUpgradeStep::Grab, Now);
				break;
			}
			case EUpgradeStep::Grab:
				if (In > 1.2)
				{
					const FUpgradeLatchCase& Case = CurrentCase();
					ACargoCrate* Crate = CaseCrate();
					UGrabberComponent* Grabber = Me ? Me->FindComponentByClass<UGrabberComponent>() : nullptr;
					UGrabbableComponent* Grab = Crate ? Crate->GetGrabbable() : nullptr;
					// Owned or not from here: the teleport above was before it (an owned latch can't take the old rest)
					Force(W, TTMUpgrades::QuickRatchet(), Case.bOwned ? 1 : 0);
					if (!Grabber || !Grab || !Grabber->DebugServerGrab(Grab, Grab->GetGrabPointWorld(0)))
					{
						Check(false, FString::Printf(TEXT("%s: the grab was refused (see [Grab] lines)"), Case.Name));
						Next(EUpgradeStep::CaseEnd, Now);
						break;
					}
					PC->SetControlRotation(FRotator(Case.bStack ? 0.f : -40.f, (-Inward).Rotation().Yaw, 0.f));
					NudgeTries = 0;
					HintPhase = 0;
					Next(EUpgradeStep::Nudge, Now);
				}
				break;
			case EUpgradeStep::Nudge:
				if (In > 0.6)
				{
					// The held crate over the tie-down spot: the pawn moves by the crate's miss (the crate follows the hands)
					const FUpgradeLatchCase& Case = CurrentCase();
					ACargoCrate* Crate = CaseCrate();
					const FVector Target = PointFloor + Inward * 35.0;
					const FVector Miss = FVector(Target.X, Target.Y, 0.0) - FVector(CentreOf(Crate).X, CentreOf(Crate).Y, 0.0);
					const UPrimitiveComponent* Body = Crate ? Crate->GetCrateMesh() : nullptr;
					const float Bottom = Body ? static_cast<float>(Body->Bounds.Origin.Z - Body->Bounds.BoxExtent.Z - PointFloor.Z) : 0.f;
					const float BaseHeight = Crate ? 2.0f * HalfHeightOf(*Crate) : 50.f;
					bool bReady = Miss.Size() < 12.0;
					if (Case.bStack)
					{
						// The crate's bottom 3-9 cm over the top of a same-sized crate: about 1.75 cm per degree of pitch
						const float Want = BaseHeight + 6.0f;
						bReady &= FMath::Abs(Bottom - Want) < 3.0f;
						if (FMath::Abs(Bottom - Want) >= 3.0f)
						{
							const FRotator View = PC->GetControlRotation();
							PC->SetControlRotation(FRotator(FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) + FMath::Clamp((Want - Bottom) / 1.75f, -12.f, 12.f), -60.f, 40.f),
								View.Yaw, 0.f));
						}
					}
					if (!bReady && ++NudgeTries < 10)
					{
						Me->SetActorLocation(Me->GetActorLocation() + Miss, false, nullptr, ETeleportType::TeleportPhysics);
						StepAt = Now;
						break;
					}
					Note(FString::Printf(TEXT("%s: held %.0f cm off the spot, bottom %.0f cm up (%d nudges)"), Case.Name, Miss.Size(), Bottom, NudgeTries));
					if (Case.bStack && Crate && CrateA.IsValid())
					{
						// The bottom crate: a copy of the crate's class put under it (not on the manifest, so the top is the candidate)
						FActorSpawnParameters Params;
						Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
						const FVector Under = FloorUnder(W, CentreOf(Crate), Crate);
						ACargoCrate* Spawned = W->SpawnActor<ACargoCrate>(Crate->GetClass(), Under + FVector(0, 0, HalfHeightOf(*Crate) + 0.5f),
							FRotator(0, Crate->GetActorRotation().Yaw, 0), Params);
						Base = Spawned;
						Check(Spawned != nullptr, FString::Printf(TEXT("stacked: a bottom crate spawned under it (%s)"), *GetNameSafe(Spawned)));
					}
					Next(EUpgradeStep::Hold, Now);
				}
				break;
			case EUpgradeStep::Hold:
			{
				const FUpgradeLatchCase& Case = CurrentCase();
				if (Case.HoldSeconds > 2.0f && Case.Release == EUpgradeLatchRelease::Drop && !Case.bBag && !Case.bStack && HintPhase < 2)
				{
					// The latch hint, held straight ahead (a drop of about a metre): look down first; then back to the floor
					if (HintPhase == 0 && In > 0.6)
					{
						PC->SetControlRotation(FRotator(0.f, (-Inward).Rotation().Yaw, 0.f));
						HintPhase = 1;
					}
					else if (HintPhase == 1 && In > 1.3)
					{
						FText Hint;
						const bool bHint = ATieDownPoint::GetLatchHintFor(Me, Hint);
						const bool bLookDown = bHint && Hint.ToString().StartsWith(TEXT("Look down"));
						Check(bLookDown, FString::Printf(TEXT("%s: held straight ahead, the latch hint reads \"%s\""), Case.Name, bHint ? *Hint.ToString() : TEXT("(none)")));
						PC->SetControlRotation(FRotator(-40.f, (-Inward).Rotation().Yaw, 0.f));
						HintPhase = 2;
					}
				}
				if (In > Case.HoldSeconds)
				{
					ACargoCrate* Crate = CaseCrate();
					UGrabberComponent* Grabber = Me ? Me->FindComponentByClass<UGrabberComponent>() : nullptr;
					if (Case.Release != EUpgradeLatchRelease::Teleport)
					{
						// The latch hint just before letting go: "Let go" over the floor at the lowest hold; none for a bag,
						// over another crate, or without the upgrade
						FText Hint;
						const bool bHint = ATieDownPoint::GetLatchHintFor(Me, Hint);
						const bool bWant = Case.bOwned && !Case.bBag && !Case.bStack;
						const bool bHintRight = bWant ? (bHint && Hint.ToString().StartsWith(TEXT("Let go"))) : !bHint;
						Check(bHintRight, FString::Printf(TEXT("%s: the latch hint reads \"%s\" (want %s)"), Case.Name,
							bHint ? *Hint.ToString() : TEXT("(none)"), bWant ? TEXT("\"Let go: it straps itself\"") : TEXT("none")));
					}
					if (Case.HoldSeconds > 2.0f)
					{
						Check(PointsStrapping(W, Crate) == 0 && Grabber && Grabber->IsHolding(),
							FString::Printf(TEXT("%s: held over the spot %.0f s, no self-latch"), Case.Name, Case.HoldSeconds));
					}
					OnCargoBefore = ATieDownPoint::GetOnCargoChecksForTest();
					if (Grabber && Case.Release == EUpgradeLatchRelease::Throw)
					{
						Grabber->DebugServerThrow();
					}
					else if (Grabber)
					{
						Grabber->DebugServerDrop();
					}
					Next(EUpgradeStep::Wait, Now);
				}
				break;
			}
			case EUpgradeStep::Wait:
				if (In > 3.0)
				{
					StepCaseCheck(W, Fit);
					Next(CurrentCase().bStack ? EUpgradeStep::WaitMore : EUpgradeStep::CaseEnd, Now);
				}
				break;
			case EUpgradeStep::WaitMore:
				if (In > 3.0)
				{
					const int32 After = ATieDownPoint::GetOnCargoChecksForTest();
					Check(After == OnCargoAfterFirst && PointsStrapping(W, CrateA.Get()) == 0,
						FString::Printf(TEXT("stacked: 3 s more at rest, the on-cargo traces not run again (%d then %d) and still not strapped"), OnCargoAfterFirst, After));
					Next(EUpgradeStep::CaseEnd, Now);
				}
				break;
			case EUpgradeStep::CaseEnd:
			{
				UGrabberComponent* Grabber = Me ? Me->FindComponentByClass<UGrabberComponent>() : nullptr;
				if (Grabber && Grabber->IsHolding())
				{
					Grabber->ForceRelease(EGrabReleaseReason::CrateReset);
				}
				if (ACargoCrate* Spawned = Base.Get())
				{
					Spawned->Destroy();
					Base.Reset();
				}
				ReleaseAllStraps(W);
				Next(++CaseIndex < static_cast<int32>(UE_ARRAY_COUNT(UpgradeLatchCases)) ? EUpgradeStep::Place : EUpgradeStep::HandStrap, Now);
				break;
			}
			case EUpgradeStep::HandStrap:
				if (In > 0.5)
				{
					StepHandStrap(W, PC, Fit);
					// The Long-Reach hose: owned before the refuel opens
					Force(W, TTMUpgrades::LongHose(), 1);
					Exec(W, TEXT("MissionJump Refuel"));
					Next(EUpgradeStep::RefuelJump, Now);
				}
				break;
			case EUpgradeStep::RefuelJump:
				if (In > 5.0)
				{
					Next(StepRefuelOpen(W) ? EUpgradeStep::RefuelSeat : EUpgradeStep::Done, Now);
				}
				break;
			case EUpgradeStep::RefuelSeat:
				if (In > 1.0)
				{
					const URefuelComponent* Refuel = URefuelComponent::Get(W);
					if (!Refuel || !Refuel->GetRefuelState().SeatedNozzle)
					{
						Check(false, TEXT("refuel: the nozzle is not seated for the surge"));
						Next(EUpgradeStep::Done, Now);
						break;
					}
					Next(EUpgradeStep::Surge, Now);
				}
				break;
			case EUpgradeStep::Surge:
				if (In > 1.0)
				{
					const URefuelComponent* Refuel = URefuelComponent::Get(W);
					FString Message;
					if (SurgeIndex == 3)
					{
						Force(W, TTMUpgrades::LongHose(), 0);
					}
					if (Refuel && !Refuel->GetRefuelState().SeatedNozzle)
					{
						URefuelComponent::DebugNozzleToPort(W, Message);
						StepAt = Now;	// a second for the seat
						break;
					}
					ClampBefore = Refuel ? Refuel->GetRefuelState().ClampHolds : 0;
					PopBefore = Refuel ? Refuel->GetRefuelState().PopOuts : 0;
					bSawWink = false;
					const bool bSurge = URefuelComponent::DebugForceSurge(W, Message);
					Note(FString::Printf(TEXT("surge %d: %s"), SurgeIndex + 1, *Message));
					if (!bSurge)
					{
						Check(false, FString::Printf(TEXT("refuel: surge %d could not be forced"), SurgeIndex + 1));
						Next(EUpgradeStep::Done, Now);
						break;
					}
					Next(EUpgradeStep::SurgeWait, Now);
				}
				break;
			case EUpgradeStep::SurgeWait:
			{
				const URefuelComponent* Refuel = URefuelComponent::Get(W);
				const AFuelPumpStation* Station = AFuelPumpStation::FindStation(W);
				bSawWink |= Station && Station->IsClampWinking();
				if (In > 2.0 && Refuel)
				{
					const FRefuelState& State = Refuel->GetRefuelState();
					// Owned: the 1st and 3rd unbraced surge held, the 2nd pops; the 4th, not owned, pops
					const bool bWantHold = SurgeIndex == 0 || SurgeIndex == 2;
					const bool bHeld = State.ClampHolds == ClampBefore + 1 && State.PopOuts == PopBefore && State.SeatedNozzle != nullptr;
					const bool bPopped = State.ClampHolds == ClampBefore && State.PopOuts == PopBefore + 1;
					Check(bWantHold ? bHeld : bPopped, FString::Printf(TEXT("refuel: unbraced surge %d %s: %s (clamp holds %d, pop-outs %d, unbraced %d)"), SurgeIndex + 1,
						SurgeIndex == 3 ? TEXT("(not owned)") : TEXT("(owned)"), bHeld ? TEXT("the clamp HELD") : bPopped ? TEXT("popped out") : TEXT("neither"),
						State.ClampHolds, State.PopOuts, State.UnbracedSurges));
					if (bWantHold)
					{
						Check(bSawWink, FString::Printf(TEXT("refuel: surge %d: the port lamp's two winks ran"), SurgeIndex + 1));
					}
					Next(++SurgeIndex < 4 ? EUpgradeStep::Surge : EUpgradeStep::Done, Now);
				}
				break;
			}
			case EUpgradeStep::Seats:
				if (In > 3.0)
				{
					Next(StepSeats(W) ? EUpgradeStep::SeatsCheck : EUpgradeStep::Done, Now);
				}
				break;
			case EUpgradeStep::SeatsCheck:
				if (In > 0.5)
				{
					StepSeatsMood(W);
					Next(EUpgradeStep::Done, Now);
				}
				break;
			case EUpgradeStep::Done:
			default:
				Finish(W, TEXT("done"));
				return false;
			}
			return !bFinished;
		}

		// ---- The steps ----

		void StepTuningAndHangar(UWorld* W, APlayerController* PC, UCompanyComponent* Company, UUpgradeFitSubsystem* Fit)
		{
			const FUpgradeTuning Defaults;
			Check(Defaults.bQuickRatchetSelfLatch && Defaults.QuickRatchetHoldMultiplier == 0.5f && Defaults.LongHoseLengthCm == 1800.0f
				&& Defaults.LongHoseClampEvery == 2 && Defaults.PaddedSeatMoodLossMultiplier == 0.6f,
				TEXT("FUpgradeTuning defaults = Milestone5_Rewards.csv (self-latch on, x0.5, 1800 cm, every 2nd, x0.6)"));
			const FUpgradeTuning& Live = UCompanyComponent::GetUpgradeTuningFor(W);
			Note(FString::Printf(TEXT("live tuning: x%.2f, %.0f cm, every %d, x%.2f"), Live.QuickRatchetHoldMultiplier, Live.LongHoseLengthCm, Live.LongHoseClampEvery,
				Live.PaddedSeatMoodLossMultiplier));

			AToTheMoonGameMode* GameMode = W->GetAuthGameMode<AToTheMoonGameMode>();
			Check(GameMode && GameMode->StartMission(EMissionRunType::Cargo, true), TEXT("StartMission Cargo with the Hangar hold"));
			const FString KeyA = UCrewLossSubsystem::GetPlayerKey(PC->PlayerState);
			const FString NameA = PC->PlayerState->GetPlayerName();
			const FName Ratchet = TTMUpgrades::QuickRatchet();
			const FCompanyNetState& Net = Company->GetNetState();
			TArray<FString> Lines;
			Company->RunDebugCommand(TEXT("Take"), Ratchet.ToString(), PC, Lines);
			Company->RunDebugCommand(TEXT("Bank"), TEXT("2000"), PC, Lines);
			Force(W, Ratchet, -1);
			Check(!UCompanyComponent::IsOwned(W, Ratchet), TEXT("not owned at the start (auto): IsOwned false"));
			Company->DebugShopCrewOverride = 1;
			FString Line;
			bool bMoney = false;
			const bool bOrdered = Company->ServerShopAction(EWishBookAction::Order, Ratchet, KeyA, NameA, true, Line, bMoney);
			Check(bOrdered && Net.Company.Bank == 800 && Net.Company.OwnedIds.Contains(Ratchet) && UCompanyComponent::IsOwned(W, Ratchet),
				FString::Printf(TEXT("solo order of UPG_QuickRatchet: paid 1,200 at once (bank %d), owned (%s)"), Net.Company.Bank, *Line));
			(void)Fit;
		}

		void StepHangarFitted(UWorld* W, APlayerController* PC, UCompanyComponent* Company, UUpgradeFitSubsystem* Fit)
		{
			const FName Ratchet = TTMUpgrades::QuickRatchet();
			FString FitLine;
			const bool bFitted = Fit->IsFitted(Ratchet) && Fit->GetRecentFitLine(FitLine) && FitLine == TEXT("Fitted: Quick-Ratchet Tie-Downs");
			Check(bFitted, FString::Printf(TEXT("the fit seen live: fitted, the HUD line \"%s\""), *FitLine));
			const FString KeyA = UCrewLossSubsystem::GetPlayerKey(PC->PlayerState);
			FString Line;
			bool bMoney = false;
			const bool bReturned = Company->ServerShopAction(EWishBookAction::Return, Ratchet, KeyA, PC->PlayerState->GetPlayerName(), true, Line, bMoney);
			Check(bReturned && Company->GetNetState().Company.Bank == 2000 && !UCompanyComponent::IsOwned(W, Ratchet),
				FString::Printf(TEXT("returned: bank %d, not owned"), Company->GetNetState().Company.Bank));
		}

		void StepHangarDuo(UWorld* W, APlayerController* PC, UCompanyComponent* Company)
		{
			const FName Ratchet = TTMUpgrades::QuickRatchet();
			const FString KeyA = UCrewLossSubsystem::GetPlayerKey(PC->PlayerState);
			const FString NameA = PC->PlayerState->GetPlayerName();
			const FCompanyNetState& Net = Company->GetNetState();
			UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(W);
			Check(Fit && !Fit->IsFitted(Ratchet), TEXT("the part is off after the return"));
			Company->DebugShopCrewOverride = 2;
			FString Line;
			bool bMoney = false;
			const bool bPending = Company->ServerShopAction(EWishBookAction::Order, Ratchet, KeyA, NameA, true, Line, bMoney) && Net.PendingOrder.bValid
				&& Net.Company.Bank == 2000 && !UCompanyComponent::IsOwned(W, Ratchet);
			Check(bPending, FString::Printf(TEXT("a crew of two: the order is pending, nothing paid, not owned (%s)"), *Line));
			const bool bSigned = Company->ServerShopAction(EWishBookAction::Countersign, NAME_None, UpgradeTestKeyB, TEXT("Bee"), false, Line, bMoney) && !Net.PendingOrder.bValid
				&& Net.Company.Bank == 800 && UCompanyComponent::IsOwned(W, Ratchet);
			Check(bSigned, FString::Printf(TEXT("countersigned by the other: paid, owned (bank %d)"), Net.Company.Bank));
			const bool bBack = Company->ServerShopAction(EWishBookAction::Return, Ratchet, KeyA, NameA, true, Line, bMoney) && Net.Company.Bank == 2000
				&& !UCompanyComponent::IsOwned(W, Ratchet);
			Check(bBack, FString::Printf(TEXT("returned by the host: refunded, not owned (bank %d)"), Net.Company.Bank));
			Company->DebugShopCrewOverride = 0;
		}

		void StepForceCommand(UWorld* W)
		{
			const FName Ratchet = TTMUpgrades::QuickRatchet();
			Exec(W, TEXT("ttm.Upgrade.Force ratchet on"));
			const bool bOn = UCompanyComponent::IsOwned(W, Ratchet);
			Exec(W, TEXT("ttm.Upgrade.Force UPG_QuickRatchet off"));
			const bool bOff = !UCompanyComponent::IsOwned(W, Ratchet);
			Exec(W, TEXT("ttm.Upgrade.Force ratchet auto"));
			bool bForced = true;
			const UCompanyComponent* Company = UCompanyComponent::Get(W);
			const bool bAuto = Company && !Company->GetForcedOwnership(Ratchet, bForced) && !UCompanyComponent::IsOwned(W, Ratchet);
			Check(bOn && bOff && bAuto, FString::Printf(TEXT("ttm.Upgrade.Force: on owned %s, off not owned %s, auto back to the company %s"), bOn ? TEXT("yes") : TEXT("NO"),
				bOff ? TEXT("yes") : TEXT("NO"), bAuto ? TEXT("yes") : TEXT("NO")));
			Exec(W, TEXT("ttm.Upgrade.Status"));
		}

		bool StepSetup(UWorld* W, ACharacter* Me)
		{
			const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(W);
			UGrabberComponent* Grabber = Me ? Me->FindComponentByClass<UGrabberComponent>() : nullptr;
			if (!Ship || !Grabber)
			{
				Check(false, TEXT("no ship interior or grabber"));
				return false;
			}
			ATieDownPoint::SetSelfLatchEveryTickForTest(false);
			ReleaseAllStraps(W);
			// The liftable crates on the manifest (the ones a tie-down sees; not bags, not the depot nozzle) and one bag, if any
			TArray<ACargoCrate*> Liftable;
			const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(W);
			for (const FCargoManifestEntry& Entry : Manifest ? Manifest->GetManifest().Entries : TArray<FCargoManifestEntry>())
			{
				ACargoCrate* Crate = Cast<ACargoCrate>(Entry.Crate);
				const UGrabbableComponent* Grab = Crate ? Crate->GetGrabbable() : nullptr;
				if (!Crate || Entry.bRemoved || Crate->IsHidden() || !Grab || !Grab->CanLiftWith(1, Grabber->LiftCapacityKg) || Grab->GetMassKg() <= 0.0f)
				{
					continue;
				}
				if (UCargoManifestComponent::IsLuggageEntry(Entry))
				{
					Bag = Bag.IsValid() ? Bag : TWeakObjectPtr<ACargoCrate>(Crate);
					continue;
				}
				Liftable.Add(Crate);
			}
			Liftable.Sort([](const ACargoCrate& X, const ACargoCrate& Y) { return X.GetGrabbable()->GetMassKg() < Y.GetGrabbable()->GetMassKg(); });
			// The point nearest the hold's middle that isn't popped
			const FVector Aft = Ship->GetAftDirection();
			const FVector Origin = Ship->GetActorLocation();
			ATieDownPoint* Best = nullptr;
			double BestScore = TNumericLimits<double>::Max();
			for (TActorIterator<ATieDownPoint> It(W); It; ++It)
			{
				const double Score = FMath::Abs(FVector::DotProduct(It->GetActorLocation() - Origin, Aft));
				if (Score < BestScore && !UShipRepairComponent::IsTieDownPopped(*It) && It->GetActorLocation().Z < Origin.Z + 200.0)
				{
					BestScore = Score;
					Best = *It;
				}
			}
			if (!Best)
			{
				for (TActorIterator<ATieDownPoint> It(W); It; ++It)
				{
					Best = Best ? Best : *It;
				}
			}
			if (!Best || Liftable.Num() < 1)
			{
				Check(false, FString::Printf(TEXT("need a tie-down point and a liftable crate (%d crates)"), Liftable.Num()));
				return false;
			}
			Point = Best;
			CrateA = Liftable[0];
			FVector Lateral = Origin - Best->GetActorLocation();
			Lateral -= Aft * FVector::DotProduct(Lateral, Aft);
			Lateral.Z = 0.0;
			Inward = Lateral.SizeSquared() > 1.0 ? Lateral.GetSafeNormal() : FVector::CrossProduct(FVector::UpVector, Aft).GetSafeNormal();
			PointFloor = FloorUnder(W, Best->GetActorLocation() + Inward * 10.0, Me);
			// Every other manifest crate out of the way (300 cm round the spot): out of the rear door
			FVector DoorCentre = FVector::ZeroVector;
			FVector DoorOut = FVector::YAxisVector;
			const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(W);
			const bool bDoor = Pull && Pull->GetRearDoorFrame(DoorCentre, DoorOut);
			DoorOut = DoorOut.GetSafeNormal2D();
			int32 Moved = 0;
			for (TActorIterator<ACargoCrate> It(W); It; ++It)
			{
				if (*It == CrateA.Get() || *It == Bag.Get() || !It->FindComponentByClass<UCargoItemComponent>()
					|| FVector::Dist2D(CentreOf(*It), PointFloor) > 300.0 || !bDoor)
				{
					continue;
				}
				PlaceCrate(**It, FloorUnder(W, DoorCentre + DoorOut * (500.0 + 120.0 * Moved), *It), 0.f);
				++Moved;
			}
			UE_LOG(LogCompany, Display, TEXT("UPGRADETEST setup: point %s at %s, inward %s; crate %s (%.0f kg); bag %s; %d crates moved off the spot"),
				*Best->GetName(), *PointFloor.ToCompactString(), *Inward.ToCompactString(), *CrateA->GetName(), CrateA->GetGrabbable()->GetMassKg(),
				*GetNameSafe(Bag.Get()), Moved);
			Force(W, TTMUpgrades::QuickRatchet(), 1);
			return true;
		}

		void StepHoldTimes(UWorld* W, APlayerController* PC)
		{
			ATieDownPoint* P = Point.Get();
			if (!P)
			{
				return;
			}
			const FName Ratchet = TTMUpgrades::QuickRatchet();
			Check(P->IsRatchetShown(), FString::Printf(TEXT("owned: the ratchet head is drawn on %s (flipped %s)"), *P->GetName(), P->IsRatchetFlipped() ? TEXT("yes") : TEXT("no")));
			const USceneComponent* Head = Cast<USceneComponent>(P->GetDefaultSubobjectByName(TEXT("RatchetMesh")));
			if (const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(W); Ship && Head)
			{
				// Along the rail: the head's +X on the ship's aft axis (either way), whatever the point's own yaw
				const double Along = FMath::Abs(FVector::DotProduct(Head->GetForwardVector(), Ship->GetAftDirection()));
				Check(Along > 0.99, FString::Printf(TEXT("owned: the ratchet head lies along the ship's aft axis (|cos| %.3f, point yaw %.0f)"), Along, P->GetActorRotation().Yaw));
			}
			const float Owned = P->GetUseHoldSeconds();
			const FString Prompt = P->GetUsePromptFor(PC).ToString();
			// A hold started owned keeps its time when the ownership changes under it
			P->OnUseStarted(PC);
			Force(W, Ratchet, 0);
			const float Locked = P->GetUseHoldSecondsFor(PC);
			const float Off = P->GetUseHoldSeconds();
			P->OnUseStopped(PC, false);
			const float AfterStop = P->GetUseHoldSecondsFor(PC);
			Check(FMath::IsNearlyEqual(Owned, 0.75f) && FMath::IsNearlyEqual(Off, 1.5f), FString::Printf(TEXT("strap hold: %.2f s owned, %.2f s not (want 0.75 / 1.50)"), Owned, Off));
			Check(FMath::IsNearlyEqual(Locked, 0.75f) && FMath::IsNearlyEqual(AfterStop, 1.5f),
				FString::Printf(TEXT("a hold started owned keeps %.2f s after the upgrade goes; the next hold %.2f s"), Locked, AfterStop));
			Check(Prompt.Contains(TEXT("Quick-Ratchet")), FString::Printf(TEXT("the owned prompt: \"%s\""), *Prompt));
			Force(W, Ratchet, 1);
		}

		void StepCaseCheck(UWorld* W, UUpgradeFitSubsystem* Fit)
		{
			const FUpgradeLatchCase& Case = CurrentCase();
			ACargoCrate* Crate = Case.bStack ? CrateA.Get() : CaseCrate();
			ATieDownPoint* P = Point.Get();
			const int32 Straps = PointsStrapping(W, Crate);
			const double Distance = Crate && P ? FVector::Dist(CentreOf(Crate), P->GetActorLocation()) : -1.0;
			const bool bMarked = Crate && Crate->WasSetDownByHand();
			Check(Case.bExpectStrapped ? Straps == 1 : Straps == 0, FString::Printf(TEXT("%s: %s (by %d point(s); %.0f cm from the point, marked %s, on cargo %s)"), Case.Name,
				Straps > 0 ? TEXT("SELF-LATCHED") : TEXT("not strapped"), Straps, Distance, bMarked ? TEXT("yes") : TEXT("no"),
				Crate && Crate->IsRestingOnCargo() ? TEXT("yes") : TEXT("no")));
			if (Case.bExpectStrapped)
			{
				const int32 Latched = Fit->GetStrapCount(ETTMStrapKind::SelfLatch);
				Check(Latched == SelfLatchBefore + 1, FString::Printf(TEXT("%s: counted as self-latched (%s)"), Case.Name, *Fit->DescribeStrapCounts()));
				SelfLatchBefore = Latched;
				if (P && P->GetStrappedCrate() == Crate)
				{
					Check(FMath::IsNearlyEqual(P->GetUseHoldSeconds(), 0.5f), FString::Printf(TEXT("unstrap hold owned: %.2f s (want 0.50)"), P->GetUseHoldSeconds()));
					Force(W, TTMUpgrades::QuickRatchet(), 0);
					Check(FMath::IsNearlyEqual(P->GetUseHoldSeconds(), 1.0f), FString::Printf(TEXT("unstrap hold not owned: %.2f s (want 1.00)"), P->GetUseHoldSeconds()));
					Force(W, TTMUpgrades::QuickRatchet(), 1);
				}
			}
			if (Case.bStack)
			{
				OnCargoAfterFirst = ATieDownPoint::GetOnCargoChecksForTest();
				Check(bMarked && OnCargoAfterFirst == OnCargoBefore + 1, FString::Printf(TEXT("stacked: set down by hand (marked %s), its on-cargo traces run once (%d)"),
					bMarked ? TEXT("yes") : TEXT("NO"), OnCargoAfterFirst - OnCargoBefore));
			}
		}

		void StepHandStrap(UWorld* W, APlayerController* PC, UUpgradeFitSubsystem* Fit)
		{
			ATieDownPoint* P = Point.Get();
			ACargoCrate* Crate = CrateA.Get();
			if (!P || !Crate)
			{
				return;
			}
			ReleaseAllStraps(W);
			Force(W, TTMUpgrades::QuickRatchet(), 0);
			PlaceCrate(*Crate, FloorUnder(W, PointFloor + Inward * 40.0, Crate), (-Inward).Rotation().Yaw);
			const int32 Before = Fit->GetStrapCount(ETTMStrapKind::HandBeforeLiftOff);
			P->OnUseStarted(PC);
			P->OnUseCompleted(PC);
			P->OnUseStopped(PC, true);
			Check(P->GetStrappedCrate() == Crate && Fit->GetStrapCount(ETTMStrapKind::HandBeforeLiftOff) == Before + 1,
				FString::Printf(TEXT("a hand strap before lift-off is counted (%s)"), *Fit->DescribeStrapCounts()));
			ReleaseAllStraps(W);
		}

		bool StepRefuelOpen(UWorld* W)
		{
			AFuelPumpStation* Station = AFuelPumpStation::FindStation(W);
			const URefuelComponent* Refuel = URefuelComponent::Get(W);
			const AFuelPortSocket* Port = Station ? Station->GetFuelPort() : nullptr;
			if (!Station || !Refuel || !Port || !Refuel->GetRefuelState().bOpen)
			{
				Check(false, TEXT("refuel: no open refuel, station or port after MissionJump Refuel"));
				return false;
			}
			const float Length = TTMRefuelBridge::GetHoseLengthCm(Station->GetHoseTether());
			Check(FMath::IsNearlyEqual(Length, 1800.0f, 1.0f), FString::Printf(TEXT("refuel: owned, the depot hose at the open is %.0f cm (want 1800)"), Length));
			Check(Port->IsCollarShown(), TEXT("refuel: owned, the Long-Reach collar is drawn on the port"));
			FString Message;
			const bool bSeated = URefuelComponent::DebugNozzleToPort(W, Message);
			Note(FString::Printf(TEXT("NozzleToPort: %s"), *Message));
			return bSeated;
		}

		bool StepSeats(UWorld* W)
		{
			APassengerCharacter* Found = nullptr;
			for (TActorIterator<APassengerCharacter> It(W); It && !Found; ++It)
			{
				if (!It->GetNetState().bRemoved && !It->GetNetState().bStowaway)
				{
					Found = *It;
				}
			}
			APassengerSeat* Free = nullptr;
			int32 Seats = 0;
			int32 Cushioned = 0;
			for (TActorIterator<APassengerSeat> It(W); It; ++It)
			{
				++Seats;
				Cushioned += It->IsCushionShown() ? 1 : 0;
				Free = (!Free && It->IsFree()) ? *It : Free;
			}
			Check(Seats > 0 && Cushioned == Seats, FString::Printf(TEXT("seats: owned, the cushions drawn on %d of %d seats"), Cushioned, Seats));
			if (!Found || !Free)
			{
				Check(false, FString::Printf(TEXT("seats: need a passenger and a free seat (%s, %s)"), *GetNameSafe(Found), *GetNameSafe(Free)));
				return false;
			}
			Pax = Found;
			Seat = Free;
			Check(Found->SitIn(Free), FString::Printf(TEXT("seats: %s sits in %s"), *Found->GetNetState().DisplayName, *Free->GetName()));
			return true;
		}

		void StepSeatsMood(UWorld* W)
		{
			APassengerCharacter* P = Pax.Get();
			if (!P)
			{
				Check(false, TEXT("seats: lost the passenger"));
				return;
			}
			const FName Seats = TTMUpgrades::PaddedSeats();
			auto Delta = [P](float Start, float By, bool bThrown)
			{
				P->SetMood(Start);
				if (bThrown)
				{
					P->React(EPassengerReaction::Thrown, FVector::ZeroVector);
				}
				else
				{
					P->AddMood(By, TEXT("ttm.UpgradeTest"));
				}
				return P->GetMood() - Start;
			};
			const bool bSeated = P->GetNetState().Seat != nullptr;
			const float SeatedOwned = Delta(80.f, -10.f, false);
			const float SeatedGain = Delta(50.f, 10.f, false);
			Force(W, Seats, 0);
			const float SeatedNotOwned = Delta(80.f, -10.f, false);
			Force(W, Seats, 1);
			Check(bSeated && FMath::IsNearlyEqual(SeatedOwned, -6.f, 0.01f) && FMath::IsNearlyEqual(SeatedNotOwned, -10.f, 0.01f) && FMath::IsNearlyEqual(SeatedGain, 10.f, 0.01f),
				FString::Printf(TEXT("seats: a -10 loss seated is %+.1f owned, %+.1f not owned; a +10 gain is %+.1f"), SeatedOwned, SeatedNotOwned, SeatedGain));
			const float Thrown = Delta(80.f, 0.f, true);
			Check(FMath::IsNearlyEqual(Thrown, -20.f, 0.01f), FString::Printf(TEXT("seats: thrown from the seat with the cushions: %+.1f (want -20, never cushioned)"), Thrown));
			if (P->GetNetState().Seat)
			{
				P->StandUp(true);
			}
			const float Standing = Delta(80.f, -10.f, false);
			Check(!P->GetNetState().Seat && FMath::IsNearlyEqual(Standing, -10.f, 0.01f), FString::Printf(TEXT("seats: standing, a -10 loss is %+.1f"), Standing));
		}
	};

	void UpgradeTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		bool bQuit = false;
		bool bSeats = false;
		for (const FString& Arg : Args)
		{
			bQuit |= Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase);
			bSeats |= Arg.Equals(TEXT("seats"), ESearchCase::IgnoreCase);
		}
		if (World)
		{
			FUpgradeTestRun::Active() = MakeUnique<FUpgradeTestRun>(World, bQuit, bSeats);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GUpgradeTestCommand(
		TEXT("ttm.UpgradeTest"),
		TEXT("R3 ship upgrades: ttm.UpgradeTest [seats] [quit] on the host (Lvl_CargoRun; seats: Lvl_PassengerRun). Logs UPGRADETEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&UpgradeTestCommand));
}

#endif // !UE_BUILD_SHIPPING
