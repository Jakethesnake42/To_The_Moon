// Copyright Epic Games, Inc. All Rights Reserved.

// Headless R3 physics test, physics-netcode. Not in shipping builds.
//
//   ttm.SetDownTest [quit]
//
// On the host of Lvl_CargoRun (one process, no client): "MissionStart Cargo", "CargoToHold all", then the host's pawn
// carries a liftable manifest crate in the hold and lets go of it in each way the R3 set-down mark must tell apart,
// checking ACargoCrate::WasSetDownByHand / IsRestingUntouched / IsRestingOnCargo after each:
//   setdown   looking down, Drop: marked (and at rest, not on cargo)
//   high      looking up, Drop (a fall of over a metre): not marked
//   throw     Throw: not marked
//   shove     set down, then the pawn walks into it: not marked
//   kick      set down, then ACargoCrate::Kick: not marked
//   stack     set down, then a second crate laid gently on top: the bottom one stays marked; the top one is on cargo
//   regrab    set down, then grabbed again: not marked
// Then the 18 m hose (UHoseTetherComponent at the depot): "MissionJump Refuel", the hose's anchor, the ship's fuel port
// and the rear door; SetHoseLengthAtRest(1800) with the nozzle holstered (applies), how deep 12 m and 18 m reach inside
// the rear door, the nozzle in the port and a shorten to 1200 (refused while it is out), the nozzle 100 cm past the
// end of the 18 m hose (pulled back in), and the drawn segment count. Lines: SETDOWNTEST ok|FAIL ..., one
// SETDOWNTEST PASS|FAIL <n> checks, <k> bad. Run it with Tools/Tests/reward/setdown_headless.sh.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Physics/CargoCrate.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/HoseTetherComponent.h"
#include "Physics/PeoplePullComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Refuel/FuelPumpStation.h"
#include "Refuel/RefuelComponent.h"
#include "Preflight/FuelPortSocket.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/OutputDeviceRedirector.h"

namespace TTMSetDownTestLocal
{
	/** The latch's rest speed (ATieDownPoint::MaxStrapSpeedCmS). */
	constexpr float SetDownTestRestCmS = 20.f;

	/** UHoseTetherComponent::TautSlackCm as built (the shorten rule's spare). */
	constexpr float SetDownTestTautSlackCm = 30.f;

	/** How deep inside the rear door (cm) the cases run, and the crate's distance in front of the pawn. */
	constexpr double SetDownTestDepthCm = 380.0;
	constexpr double SetDownTestAheadCm = 110.0;

	enum class ESetDownRelease : uint8 { Drop, Throw };
	enum class ESetDownAfter : uint8 { None, Shove, Kick, Stack, Regrab };

	struct FSetDownTestCase
	{
		const TCHAR* Name;
		float HoldPitchDeg;		// the view while holding (the hold point's height)
		ESetDownRelease Release;
		ESetDownAfter After;
		bool bExpectMarked;		// the carried crate, at the end
	};

	const FSetDownTestCase SetDownTestCases[] = {
		{ TEXT("setdown"), -40.f, ESetDownRelease::Drop, ESetDownAfter::None, true },
		{ TEXT("high"), 35.f, ESetDownRelease::Drop, ESetDownAfter::None, false },
		{ TEXT("throw"), -10.f, ESetDownRelease::Throw, ESetDownAfter::None, false },
		{ TEXT("shove"), -40.f, ESetDownRelease::Drop, ESetDownAfter::Shove, false },
		{ TEXT("kick"), -40.f, ESetDownRelease::Drop, ESetDownAfter::Kick, false },
		{ TEXT("stack"), -40.f, ESetDownRelease::Drop, ESetDownAfter::Stack, true },
		{ TEXT("regrab"), -40.f, ESetDownRelease::Drop, ESetDownAfter::Regrab, false },
	};

	enum class ESetDownStep : uint8 { WaitWorld, Mission, ToHold, Setup, Place, Grab, Hold, Release, Wait, After, Check,
		HoseJump, Hose, HosePort, HosePull, Done };

	class FSetDownTestRun
	{
	public:
		FSetDownTestRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FSetDownTestRun::Tick));
			UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST started"));
		}
		~FSetDownTestRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }
		static TUniquePtr<FSetDownTestRun>& Active() { static TUniquePtr<FSetDownTestRun> Run; return Run; }

	private:
		TWeakObjectPtr<UWorld> World;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		ESetDownStep Step = ESetDownStep::WaitWorld;
		double StepAt = 0.0;
		int32 CaseIndex = 0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bFinished = false;
		TWeakObjectPtr<ACargoCrate> CrateA;
		TWeakObjectPtr<ACargoCrate> CrateB;
		FVector DoorCentre = FVector::ZeroVector;
		FVector DoorOut = FVector::YAxisVector;
		FVector Floor = FVector::ZeroVector;	// the case spot on the hold floor
		TWeakObjectPtr<UHoseTetherComponent> Hose;
		FTransform NozzleHome;

		void Next(ESetDownStep InStep, double Now) { Step = InStep; StepAt = Now; }

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What);
		}

		void Finish(const TCHAR* Why)
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST %s %d checks, %d bad (%s)"), Bad == 0 && Checks > 0 ? TEXT("PASS") : TEXT("FAIL"), Checks, Bad, Why);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, Bad == 0 && Checks > 0 ? 0 : 1);
			}
		}

		static APlayerController* PCOf(UWorld* W) { return W ? W->GetFirstPlayerController() : nullptr; }
		static ACharacter* PawnOf(UWorld* W) { const APlayerController* PC = PCOf(W); return PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr; }

		void Exec(UWorld* W, const TCHAR* Command)
		{
			UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST exec: %s"), Command);
			if (APlayerController* PC = PCOf(W))
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		/** The case spot's floor (a trace down), so crates and the pawn are placed on it, not in it. */
		static FVector FloorUnder(UWorld* W, const FVector& At, const AActor* Ignore)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(SetDownTestFloor), false, Ignore);
			if (W->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 150), At - FVector(0, 0, 400), ECC_WorldStatic, Params))
			{
				return Hit.ImpactPoint;
			}
			return At;
		}

		static void PlaceCrate(ACargoCrate& Crate, const FVector& FloorPoint, const FRotator& Facing)
		{
			UPrimitiveComponent* Body = Crate.GetCrateMesh();
			const float HalfHeight = Body ? static_cast<float>(Body->CalcBounds(FTransform::Identity).BoxExtent.Z) : 25.f;
			if (Crate.IsSecured())
			{
				Crate.SetSecured(false);
			}
			Crate.SetActorLocationAndRotation(FloorPoint + FVector(0, 0, HalfHeight + 1.0f), FRotator(0, Facing.Yaw, 0), false, nullptr, ETeleportType::ResetPhysics);
			if (Body && Body->IsSimulatingPhysics())
			{
				Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				Body->WakeAllRigidBodies();
			}
		}

		static float TopOf(const ACargoCrate& Crate)
		{
			const UPrimitiveComponent* Body = Crate.GetCrateMesh();
			return Body ? static_cast<float>(Body->Bounds.Origin.Z + Body->Bounds.BoxExtent.Z) : static_cast<float>(Crate.GetActorLocation().Z);
		}

		bool Tick(float)
		{
			using namespace TTMSetDownTestLocal;
			UWorld* W = World.Get();
			if (!W || bFinished)
			{
				return !bFinished;
			}
			const double Now = W->GetTimeSeconds();
			const double In = Now - StepAt;
			if (Now > 400.0)
			{
				Check(false, FString::Printf(TEXT("timed out in step %d"), static_cast<int32>(Step)));
				Finish(TEXT("timeout"));
				return false;
			}
			ACharacter* Me = PawnOf(W);
			APlayerController* PC = PCOf(W);
			UGrabberComponent* Grabber = Me ? Me->FindComponentByClass<UGrabberComponent>() : nullptr;
			const FVector Facing = -DoorOut;	// into the hold
			const FSetDownTestCase& Case = SetDownTestCases[FMath::Min<int32>(CaseIndex, UE_ARRAY_COUNT(SetDownTestCases) - 1)];
			ACargoCrate* A = CrateA.Get();
			ACargoCrate* B = CrateB.Get();
			switch (Step)
			{
			case ESetDownStep::WaitWorld:
				if (W->HasBegunPlay() && Me && Now > 2.0)
				{
					Exec(W, TEXT("EventBlowoutRoll off"));
					Exec(W, TEXT("MissionStart Cargo"));
					Next(ESetDownStep::Mission, Now);
				}
				else if (Now > 60.0)
				{
					Check(false, TEXT("no player pawn"));
					Finish(TEXT("setup"));
				}
				break;
			case ESetDownStep::Mission:
				if (In > 2.0)
				{
					Exec(W, TEXT("CargoToHold all"));
					Next(ESetDownStep::ToHold, Now);
				}
				break;
			case ESetDownStep::ToHold:
				if (In > 3.0)
				{
					Next(ESetDownStep::Setup, Now);
				}
				break;
			case ESetDownStep::Setup:
			{
				const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(W);
				if (!Pull || !Pull->GetRearDoorFrame(DoorCentre, DoorOut) || !Grabber || !PC)
				{
					Check(false, TEXT("no rear door frame, grabber or controller"));
					Finish(TEXT("setup"));
					return false;
				}
				DoorOut = DoorOut.GetSafeNormal2D();
				// The two lightest manifest crates one player can lift (BP_Crate_*: not bags, not the nozzles)
				TArray<ACargoCrate*> Liftable;
				for (TActorIterator<ACargoCrate> It(W); It; ++It)
				{
					const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
					const UGrabbableComponent* Grab = It->GetGrabbable();
					if (It->IsHidden() || !Item || Item->ManifestId.IsNone() || !It->GetClass()->GetName().StartsWith(TEXT("BP_Crate_")) || !Grab
						|| !Grab->CanLiftWith(1, Grabber->LiftCapacityKg) || (Item->CrateType && Item->CrateType->bIsLuggage))
					{
						continue;
					}
					Liftable.Add(*It);
				}
				Liftable.Sort([](const ACargoCrate& X, const ACargoCrate& Y) { return X.GetGrabbable()->GetMassKg() < Y.GetGrabbable()->GetMassKg(); });
				if (Liftable.Num() < 2)
				{
					Check(false, FString::Printf(TEXT("need 2 liftable crates, found %d"), Liftable.Num()));
					Finish(TEXT("setup"));
					return false;
				}
				CrateA = Liftable[0];
				CrateB = Liftable[1];
				Floor = FloorUnder(W, DoorCentre - DoorOut * SetDownTestDepthCm, Me);
				UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST setup: door %s out %s, floor %s; crates %s (%.0f kg) and %s (%.0f kg)"),
					*DoorCentre.ToCompactString(), *DoorOut.ToCompactString(), *Floor.ToCompactString(), *Liftable[0]->GetName(),
					Liftable[0]->GetGrabbable()->GetMassKg(), *Liftable[1]->GetName(), Liftable[1]->GetGrabbable()->GetMassKg());
				Next(ESetDownStep::Place, Now);
				break;
			}
			case ESetDownStep::Place:
				if (In < 0.05)
				{
					break;
				}
				if (!A || !B || !Me || !PC)
				{
					Check(false, TEXT("lost a crate or the pawn"));
					Finish(TEXT("lost"));
					return false;
				}
				{
					// The pawn on the spot looking into the hold, A on the floor in front, B out of the way to the side
					const float Half = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
					const FVector Side = FVector::CrossProduct(FVector::UpVector, Facing);
					Me->SetActorLocationAndRotation(Floor + FVector(0, 0, Half + 2.0f), Facing.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
					Me->GetCharacterMovement()->Velocity = FVector::ZeroVector;
					PC->SetControlRotation(FRotator(-35.f, Facing.Rotation().Yaw, 0.f));
					PlaceCrate(*A, FloorUnder(W, Floor + Facing * SetDownTestAheadCm, Me), Facing.Rotation());
					PlaceCrate(*B, FloorUnder(W, Floor + Side * 130.0, Me), Facing.Rotation()); // inside the hull (its wall is about 220 out)
				}
				Next(ESetDownStep::Grab, Now);
				break;
			case ESetDownStep::Grab:
				if (In > 1.2)
				{
					UGrabbableComponent* Grab = A ? A->GetGrabbable() : nullptr;
					if (!Grab || !Grabber->DebugServerGrab(Grab, Grab->GetGrabPointWorld(0)))
					{
						Check(false, FString::Printf(TEXT("%s: the grab was refused (see [Grab] lines)"), Case.Name));
						Next(ESetDownStep::Check, Now);
						break;
					}
					PC->SetControlRotation(FRotator(Case.HoldPitchDeg, Facing.Rotation().Yaw, 0.f));
					Next(ESetDownStep::Hold, Now);
				}
				break;
			case ESetDownStep::Hold:
				if (In > 1.5)
				{
					const UPrimitiveComponent* Body = A ? A->GetCrateMesh() : nullptr;
					UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST %s: let go %s with its bottom %.0f cm above the floor (pitch %.0f)"), Case.Name,
						Case.Release == ESetDownRelease::Drop ? TEXT("(Drop)") : TEXT("(Throw)"),
						Body ? Body->Bounds.Origin.Z - Body->Bounds.BoxExtent.Z - Floor.Z : -1.0, Case.HoldPitchDeg);
					if (Case.Release == ESetDownRelease::Drop)
					{
						Grabber->DebugServerDrop();
					}
					else
					{
						Grabber->DebugServerThrow();
					}
					Next(ESetDownStep::Wait, Now);
				}
				break;
			case ESetDownStep::Wait:
				if (In > 2.5)
				{
					if (Case.After == ESetDownAfter::None)
					{
						Next(ESetDownStep::Check, Now);
						break;
					}
					Check(A && A->WasSetDownByHand(), FString::Printf(TEXT("%s: marked after the set-down, before the %s"), Case.Name,
						Case.After == ESetDownAfter::Shove ? TEXT("shove") : Case.After == ESetDownAfter::Kick ? TEXT("kick")
						: Case.After == ESetDownAfter::Stack ? TEXT("stack") : TEXT("regrab")));
					if (Case.After == ESetDownAfter::Kick && A)
					{
						A->Kick(Facing * 150.0);
					}
					else if (Case.After == ESetDownAfter::Stack && A && B)
					{
						// B laid on A's top, 2 cm up, at rest: it settles onto it
						const UPrimitiveComponent* BBody = B->GetCrateMesh();
						const float BHalf = BBody ? static_cast<float>(BBody->CalcBounds(FTransform::Identity).BoxExtent.Z) : 25.f;
						B->SetActorLocationAndRotation(FVector(A->GetActorLocation().X, A->GetActorLocation().Y, TopOf(*A) + BHalf + 2.0f),
							A->GetActorRotation(), false, nullptr, ETeleportType::ResetPhysics);
						if (UPrimitiveComponent* Body = B->GetCrateMesh())
						{
							Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
							Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
							Body->WakeAllRigidBodies();
						}
					}
					else if (Case.After == ESetDownAfter::Regrab && A)
					{
						PC->SetControlRotation(FRotator(-35.f, Facing.Rotation().Yaw, 0.f));
						Grabber->DebugServerGrab(A->GetGrabbable(), A->GetGrabbable()->GetGrabPointWorld(0));
					}
					Next(ESetDownStep::After, Now);
				}
				break;
			case ESetDownStep::After:
				// The shove: the pawn walks at the crate for a second (the crate shove in the movement component)
				if (Case.After == ESetDownAfter::Shove && In < 1.0 && A)
				{
					Me->AddMovementInput((A->GetActorLocation() - Me->GetActorLocation()).GetSafeNormal2D(), 1.f);
				}
				if (Case.After == ESetDownAfter::Regrab && In > 0.2 && Grabber->IsHolding() && A)
				{
					Check(!A->WasSetDownByHand() && !A->IsRestingUntouched(SetDownTestRestCmS),
						FString::Printf(TEXT("regrab: held, the mark is %s and resting-untouched is %s"), A->WasSetDownByHand() ? TEXT("STILL SET") : TEXT("cleared"),
							A->IsRestingUntouched(SetDownTestRestCmS) ? TEXT("TRUE") : TEXT("false")));
					PC->SetControlRotation(FRotator(-40.f, Facing.Rotation().Yaw, 0.f));
					Grabber->DebugServerDrop();
				}
				if (In > 2.5)
				{
					Next(ESetDownStep::Check, Now);
				}
				break;
			case ESetDownStep::Check:
				if (A)
				{
					const bool bMarked = A->WasSetDownByHand();
					const bool bResting = A->IsRestingUntouched(SetDownTestRestCmS);
					const bool bOnCargo = A->IsRestingOnCargo();
					if (Case.After == ESetDownAfter::Regrab)
					{
						// Grabbed and dropped again after the check: that new looking-down set-down is marked again
						Check(bMarked, FString::Printf(TEXT("regrab: set down again after the regrab: marked %s"), bMarked ? TEXT("yes") : TEXT("NO")));
					}
					else
					{
						Check(bMarked == Case.bExpectMarked, FString::Printf(TEXT("%s: marked %s (want %s), resting untouched %s, on cargo %s"), Case.Name,
							bMarked ? TEXT("yes") : TEXT("no"), Case.bExpectMarked ? TEXT("yes") : TEXT("no"), bResting ? TEXT("yes") : TEXT("no"),
							bOnCargo ? TEXT("yes") : TEXT("no")));
					}
					if (Case.After == ESetDownAfter::None && Case.bExpectMarked)
					{
						Check(bResting && !bOnCargo, FString::Printf(TEXT("%s: at rest and untouched %s, on the floor %s"), Case.Name,
							bResting ? TEXT("yes") : TEXT("NO"), bOnCargo ? TEXT("NO (on cargo)") : TEXT("yes")));
					}
					if (Case.After == ESetDownAfter::Stack && B)
					{
						Check(B->IsRestingOnCargo() && !bOnCargo, FString::Printf(TEXT("stack: the top crate is on cargo %s, the bottom one on the floor %s"),
							B->IsRestingOnCargo() ? TEXT("yes") : TEXT("NO"), bOnCargo ? TEXT("NO") : TEXT("yes")));
					}
				}
				if (Grabber->IsHolding())
				{
					Grabber->ForceRelease(EGrabReleaseReason::CrateReset);
				}
				if (++CaseIndex < static_cast<int32>(UE_ARRAY_COUNT(SetDownTestCases)))
				{
					Next(ESetDownStep::Place, Now);
				}
				else
				{
					Exec(W, TEXT("MissionJump Refuel"));
					Next(ESetDownStep::HoseJump, Now);
				}
				break;
			case ESetDownStep::HoseJump:
				if (In > 5.0)
				{
					AFuelPumpStation* Station = AFuelPumpStation::FindStation(W);
					UHoseTetherComponent* Tether = Station ? Cast<UHoseTetherComponent>(Station->GetHoseTether()) : nullptr;
					const AFuelPortSocket* Port = Station ? Station->GetFuelPort() : nullptr;
					AActor* Nozzle = Station ? Station->GetDepotNozzle() : nullptr;
					if (!Tether || !Port || !Nozzle)
					{
						Check(false, FString::Printf(TEXT("hose: no pump station hose, port or nozzle (%s %s %s)"), Tether ? TEXT("hose") : TEXT("-"),
							Port ? TEXT("port") : TEXT("-"), Nozzle ? TEXT("nozzle") : TEXT("-")));
						Finish(TEXT("no hose"));
						return false;
					}
					Hose = Tether;
					NozzleHome = Nozzle->GetActorTransform();
					const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(W);
					if (Pull)
					{
						Pull->GetRearDoorFrame(DoorCentre, DoorOut);
						DoorOut = DoorOut.GetSafeNormal2D();
					}
					const FVector Anchor = Tether->GetAnchorWorld();
					const float ToPort = static_cast<float>(FVector::Dist(Anchor, Port->GetActorLocation()));
					UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST hose: %s; anchor %s, port %s (%.0f cm), rear door %s (%.0f cm)"),
						*Tether->DescribeState(), *Anchor.ToCompactString(), *Port->GetActorLocation().ToCompactString(), ToPort,
						*DoorCentre.ToCompactString(), FVector::Dist(Anchor, DoorCentre));
					// How deep inside the rear door each length reaches, straight in along the hold's axis
					for (const float Length : { 1200.f, 1800.f })
					{
						const FVector V = DoorCentre - Anchor;
						const double VO = FVector::DotProduct(V, DoorOut);
						const double Disc = VO * VO - V.SizeSquared() + static_cast<double>(Length) * Length;
						const double Depth = Disc >= 0.0 ? VO + FMath::Sqrt(Disc) : -1.0;
						UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST hose: %.0f m reaches %s"), Length / 100.f,
							Depth >= 0.0 ? *FString::Printf(TEXT("%.0f cm inside the rear door"), Depth) : TEXT("not the rear door"));
					}
					FHitResult Hit;
					FCollisionQueryParams Params(SCENE_QUERY_STAT(SetDownTestHoseLine), false, Station);
					Params.AddIgnoredActor(Nozzle);
					const bool bBlocked = W->LineTraceSingleByChannel(Hit, Anchor, Port->GetActorLocation(), ECC_WorldStatic, Params)
						&& Hit.GetActor() != Port && Hit.GetActor() != Port->GetOwner();
					UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST hose: the straight line pump -> port is %s"),
						bBlocked ? *FString::Printf(TEXT("blocked by %s at %s, %.0f cm before the port"), *GetNameSafe(Hit.GetActor()),
							*Hit.ImpactPoint.ToCompactString(), FVector::Dist(Hit.ImpactPoint, Port->GetActorLocation())) : TEXT("clear"));
					Check(ToPort < Tether->GetMaxLengthCm() - 50.f, FString::Printf(TEXT("hose: the port (%.0f cm) is in reach of the %.0f cm hose"), ToPort, Tether->GetMaxLengthCm()));
					const bool bLonger = Tether->SetHoseLengthAtRest(1800.f);
					Check(bLonger && FMath::IsNearlyEqual(Tether->GetMaxLengthCm(), 1800.f), FString::Printf(TEXT("hose: SetHoseLengthAtRest(1800) with the nozzle home: %s, length %.0f"),
						bLonger ? TEXT("applied") : TEXT("REFUSED"), Tether->GetMaxLengthCm()));
					Next(ESetDownStep::Hose, Now);
				}
				break;
			case ESetDownStep::Hose:
				if (In > 0.5)
				{
					UHoseTetherComponent* Tether = Hose.Get();
					Check(Tether && Tether->GetDrawnSegmentCount() == 30, FString::Printf(TEXT("hose: %d drawn segments at 18 m (want 30)"),
						Tether ? Tether->GetDrawnSegmentCount() : -1));
					FString Message;
					const bool bSeated = URefuelComponent::DebugNozzleToPort(W, Message);
					UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST hose: NozzleToPort: %s"), *Message);
					Check(bSeated, TEXT("hose: the nozzle seats in the port"));
					Next(ESetDownStep::HosePort, Now);
				}
				break;
			case ESetDownStep::HosePort:
				if (In > 1.0)
				{
					UHoseTetherComponent* Tether = Hose.Get();
					if (!Tether)
					{
						Finish(TEXT("lost the hose"));
						return false;
					}
					const float Out = Tether->GetDistanceCm();
					// Shorter than where the nozzle is: refused; then 1200 (the port is inside it): applied
					const float Short = FMath::Max(Out - 100.f, 100.f);
					const bool bRefused = !Tether->SetHoseLengthAtRest(Short);
					Check(bRefused && FMath::IsNearlyEqual(Tether->GetMaxLengthCm(), 1800.f), FString::Printf(TEXT("hose: shorten to %.0f with the nozzle in the port %.0f cm out: %s"),
						Short, Out, bRefused ? TEXT("refused, still 1800") : TEXT("APPLIED")));
					const bool bShorter = Tether->SetHoseLengthAtRest(1200.f);
					const bool bWant = Out <= 1200.f - SetDownTestTautSlackCm;
					Check(bShorter == bWant, FString::Printf(TEXT("hose: shorten to 1200 with the nozzle in the port %.0f cm out: %s (want %s)"), Out,
						bShorter ? TEXT("applied") : TEXT("refused"), bWant ? TEXT("applied") : TEXT("refused")));
					Tether->SetHoseLengthAtRest(1800.f);
					// The nozzle loose, 100 cm past the end of the 18 m hose, straight out from the anchor at its height: the
					// hose pulls it back in (no launch, no snap)
					if (ACargoCrate* Nozzle = Cast<ACargoCrate>(Tether->GetTetheredActor()))
					{
						if (Nozzle->IsSecured())
						{
							Nozzle->SetSecured(false);
						}
						const FVector Anchor = Tether->GetAnchorWorld();
						const FVector Away = (Nozzle->GetActorLocation() - Anchor).GetSafeNormal2D();
						const FVector Spot = FloorUnder(W, Anchor + (Away.IsNearlyZero() ? FVector::XAxisVector : Away) * 1900.0, Nozzle) + FVector(0, 0, 30);
						Nozzle->SetActorLocation(Spot, false, nullptr, ETeleportType::ResetPhysics);
						UE_LOG(LogCargoPhysics, Display, TEXT("SETDOWNTEST hose: nozzle put %.0f cm from the anchor"), Tether->GetDistanceCm());
					}
					Next(ESetDownStep::HosePull, Now);
				}
				break;
			case ESetDownStep::HosePull:
				if (In > 2.0)
				{
					const UHoseTetherComponent* Tether = Hose.Get();
					const AActor* Nozzle = Tether ? Tether->GetTetheredActor() : nullptr;
					const UPrimitiveComponent* Body = Nozzle ? Cast<UPrimitiveComponent>(Nozzle->GetRootComponent()) : nullptr;
					const float Distance = Tether ? Tether->GetDistanceCm() : -1.f;
					const float Speed = Body && Body->IsSimulatingPhysics() ? static_cast<float>(Body->GetPhysicsLinearVelocity().Size()) : 0.f;
					Check(Tether && Distance <= Tether->GetMaxLengthCm() + 10.f && Speed < 200.f,
						FString::Printf(TEXT("hose: 2 s after putting the nozzle 100 cm past the 18 m end: %.0f cm out, %.0f cm/s"), Distance, Speed));
					Next(ESetDownStep::Done, Now);
				}
				break;
			case ESetDownStep::Done:
				Finish(TEXT("done"));
				return false;
			}
			return !bFinished;
		}
	};

	void SetDownTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		bool bQuit = false;
		for (const FString& Arg : Args)
		{
			bQuit |= Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		}
		if (World)
		{
			FSetDownTestRun::Active() = MakeUnique<FSetDownTestRun>(World, bQuit);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GSetDownTestCommand(
		TEXT("ttm.SetDownTest"),
		TEXT("R3 set-down mark and 18 m hose: ttm.SetDownTest [quit] on the host of Lvl_CargoRun. Logs SETDOWNTEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetDownTestCommand));
}

#endif // !UE_BUILD_SHIPPING
