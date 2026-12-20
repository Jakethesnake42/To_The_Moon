// Copyright Epic Games, Inc. All Rights Reserved.

// Headless carry test, physics-netcode (stage 14d). Not in shipping builds.
//
//   ttm.CarryTest <tuba|small>[lean] [quit]
//
// On the server of Lvl_PassengerRun (a Mixed run, the oversize item rolled with "Oversize Tuba"): the host's pawn picks the
// item up by its grip (UGrabberComponent::DebugServerGrab, as a client's request would) in the empty hold before loading, then
// walks a fixed script: pick up (looking down at the grip, as the 2-player check), stand, walk, stop, turn about (0.4 s), stand,
// walk, walk turning, stop. <item>lean: it leans 25 degrees when picked up. It logs the item's mass, centre of mass, grip and
// hold scales, its tilt (its up axis from world up) and how far its centre swings from its rest place in the hands, per
// phase, and one line:
//   LEVERTEST carry<item> PASS|FAIL max tilt <deg> (<phase>), at rest <deg>, max swing <cm>, <n> dent(s), held <yes|no>
// (the LEVERTEST prefix so Tools/Tests/mixed/lever_headless.sh can table it). PASS: tilt at most CarryTestMaxTiltDeg in every
// phase after the pick-up, at most CarryTestMaxRestTiltDeg at rest, never dropped, no dent. Run it through lever_headless.sh
// (cases carrytuba, carrytubalean, carrysmall).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Physics/CargoCrate.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"

namespace CarryTestLocal
{
	/** The most the carried item may lean in any phase (deg): a wobble, never a flip. */
	constexpr double CarryTestMaxTiltDeg = 35.0;
	/** The most it may lean at rest (deg): the last CarryTestRestSeconds of the rest phases (1-2 s after the lift, 2-3 s
	 *  after the last stop). */
	constexpr double CarryTestMaxRestTiltDeg = 15.0;
	constexpr double CarryTestRestSeconds = 1.0;
	/** The view pitch at the grab (deg): looking down at the grip from about 70 cm, as the 2-player check aims (m14d.aim). */
	constexpr float CarryTestGrabPitchDeg = -35.f;
	/** The <item>lean cases: how far the item leans at the grab (deg). */
	constexpr float CarryTestGrabLeanDeg = 25.f;

	/** Where the carry happens: the dock floor (z 0) beside the ship, clear for 3 m round from y -1750 to 2250 (a probe,
	 *  ttm.CarryTest probe). The hold is too tight for a 180 degree turn at walking speed: the tuba hit its walls and seats. */
	const FVector CarryTestPawnStart(-900.0, -1000.0, 100.0);

	struct FCarryTestPhase
	{
		const TCHAR* Name;
		double Seconds;
		double Walk;		// forward input (0 or 1)
		double TurnDeg;		// yaw turned over the phase
		float PitchDeg;		// view pitch
		bool bCounts;		// counts toward the pass (the pick-up does not: the hold presses it into the floor while looking down)
		bool bRest;			// the holder has stood still a while: its last CarryTestRestSeconds are the rest lean
	};

	const FCarryTestPhase CarryTestPhases[] = {
		// As the 2-player check (m14d_d1.sh): grab looking down at the grip, keep looking down 2.3 s, then look level
		{ TEXT("pick up"), 2.3, 0.0, 0.0, CarryTestGrabPitchDeg, false, false },
		{ TEXT("stand"), 2.0, 0.0, 0.0, 0.f, true, true },
		{ TEXT("walk"), 1.2, 1.0, 0.0, 0.f, true, false },
		{ TEXT("stop"), 1.5, 0.0, 0.0, 0.f, true, false },
		{ TEXT("turn about"), 0.4, 0.0, 180.0, 0.f, true, false },
		{ TEXT("stand 2"), 1.5, 0.0, 0.0, 0.f, true, false },
		{ TEXT("walk 2"), 1.0, 1.0, 0.0, 0.f, true, false },
		{ TEXT("walk turning"), 0.8, 1.0, 90.0, 0.f, true, false },
		{ TEXT("stop 2"), 3.0, 0.0, 0.0, 0.f, true, true },
	};

	enum class ECarryTestStep : uint8 { WaitWorld, Roll, Place, Grab, Carry, Done };

	class FCarryTestRun
	{
	public:
		FCarryTestRun(UWorld* InWorld, const FString& InItem, bool bInQuit)
			: World(InWorld), Item(InItem.ToLower()), Kind(InItem.ToLower()), bQuit(bInQuit)
		{
			// <item>lean: picked up while it leans (a regression case: the hold must stand it up, not keep the lean)
			if (Kind.EndsWith(TEXT("lean")))
			{
				Kind.LeftChopInline(4);
				GrabLeanDeg = CarryTestGrabLeanDeg;
			}
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FCarryTestRun::Tick));
			UE_LOG(LogCargoPhysics, Log, TEXT("CARRYTEST %s: started"), *Item);
		}

		~FCarryTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		static TUniquePtr<FCarryTestRun>& Active()
		{
			static TUniquePtr<FCarryTestRun> Run;
			return Run;
		}

	private:
		TWeakObjectPtr<UWorld> World;
		FString Item;		// the case name (the LEVERTEST line)
		FString Kind;		// the item: tuba, small or probe
		float GrabLeanDeg = 0.f;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		ECarryTestStep Step = ECarryTestStep::WaitWorld;
		double StepAt = 0.0;
		bool bFinished = false;
		TWeakObjectPtr<ACargoCrate> Crate;
		int32 Phase = 0;
		double PhaseAt = 0.0;
		float StartYaw = 0.f;
		double PhaseMaxTilt[UE_ARRAY_COUNT(CarryTestPhases)] = {};
		double PhaseMaxSwing[UE_ARRAY_COUNT(CarryTestPhases)] = {};
		double PhaseRestTilt[UE_ARRAY_COUNT(CarryTestPhases)] = {};	// stand-still phases: max tilt in their last second
		FVector RestLocal = FVector::ZeroVector;	// the item's centre in the pawn's frame at the end of the first stand
		bool bHaveRest = false;
		int32 Dents = 0;
		float FirstDent = 0.f;
		bool bDropped = false;
		double NextTrace = 0.0;

		APlayerController* GetPC(UWorld* InWorld) const { return InWorld ? InWorld->GetFirstPlayerController() : nullptr; }
		ACharacter* GetCharacter(UWorld* InWorld) const
		{
			const APlayerController* PC = GetPC(InWorld);
			return PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		}

		void Exec(UWorld* InWorld, const TCHAR* Command)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("CARRYTEST exec: %s"), Command);
			if (APlayerController* PC = GetPC(InWorld))
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Next(ECarryTestStep InStep, double Now)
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
			Step = ECarryTestStep::Done;
			UE_LOG(LogCargoPhysics, Display, TEXT("%s"), *Summary);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		ACargoCrate* FindItem(UWorld* InWorld) const
		{
			for (TActorIterator<ACargoCrate> It(InWorld); It; ++It)
			{
				if (It->IsHidden())
				{
					continue;
				}
				const FString ClassName = It->GetClass()->GetName();
				if (Kind == TEXT("tuba") && ClassName.StartsWith(TEXT("BP_Crate_OversizeTuba")))
				{
					return *It;
				}
				const UCargoItemComponent* Cargo = It->FindComponentByClass<UCargoItemComponent>();
				if (Kind == TEXT("small") && Cargo && ClassName.StartsWith(TEXT("BP_Crate_Small")))
				{
					return *It;
				}
			}
			return nullptr;
		}

		static double TiltDeg(const AActor* Actor)
		{
			return Actor ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Actor->GetActorUpVector().Z, -1.0, 1.0))) : 0.0;
		}

		bool Tick(float)
		{
			UWorld* InWorld = World.Get();
			if (!InWorld)
			{
				Finish(FString::Printf(TEXT("LEVERTEST carry%s FAIL the world went away"), *Item), false);
				return false;
			}
			if (bFinished)
			{
				return true;
			}
			const double Now = InWorld->GetTimeSeconds();
			const double InStep = Now - StepAt;
			ACharacter* Character = GetCharacter(InWorld);
			APlayerController* PC = GetPC(InWorld);
			switch (Step)
			{
			case ECarryTestStep::WaitWorld:
				if (InWorld->HasBegunPlay() && Character && Now > 2.0 && Kind == TEXT("probe"))
				{
					for (int32 PX = -1200; PX <= 1200; PX += 200)
					{
						FString Row;
						for (int32 PY = -2000; PY <= 3000; PY += 250)
						{
							FHitResult Hit;
							FCollisionQueryParams Params(SCENE_QUERY_STAT(CarryTestProbe), false, Character);
							const bool bHit = InWorld->LineTraceSingleByChannel(Hit, FVector(PX, PY, 1500.0), FVector(PX, PY, -1000.0), ECC_Pawn, Params);
							bool bClear = false;
							if (bHit)
							{
								bClear = !InWorld->OverlapAnyTestByChannel(Hit.ImpactPoint + FVector(0, 0, 160.0), FQuat::Identity, ECC_Pawn,
									FCollisionShape::MakeBox(FVector(150.0, 150.0, 140.0)), Params);
							}
							Row += bHit ? FString::Printf(TEXT(" %d:%.0f%s"), PY, Hit.ImpactPoint.Z, bClear ? TEXT("o") : TEXT("x")) : FString::Printf(TEXT(" %d:-"), PY);
						}
						UE_LOG(LogCargoPhysics, Display, TEXT("CARRYTEST probe x %d:%s"), PX, *Row);
					}
					Finish(TEXT("LEVERTEST carryprobe PASS probe done"), true);
				}
				else if (InWorld->HasBegunPlay() && Character && Now > 2.0)
				{
					Exec(InWorld, TEXT("EventBlowoutRoll off"));
					Exec(InWorld, TEXT("MissionStart Mixed"));
					Next(ECarryTestStep::Roll, Now);
				}
				else if (Now > 60.0)
				{
					Finish(FString::Printf(TEXT("LEVERTEST carry%s FAIL no player pawn after 60 s"), *Item), false);
				}
				break;
			case ECarryTestStep::Roll:
				if (InStep > 1.5)
				{
					if (Kind == TEXT("tuba"))
					{
						Exec(InWorld, TEXT("Oversize Tuba"));
					}
					Next(ECarryTestStep::Place, Now);
				}
				break;
			case ECarryTestStep::Place:
				if (InStep > 1.5)
				{
					ACargoCrate* Found = FindItem(InWorld);
					if (!Found || !Character || !PC)
					{
						Finish(FString::Printf(TEXT("LEVERTEST carry%s FAIL no item or no pawn"), *Item), false);
						break;
					}
					if (Found->IsSecured())
					{
						Found->SetSecured(false);
					}
					// The item on the floor 110 cm in front of the pawn (facing +Y, along the ship toward its door)
					Character->SetActorLocation(CarryTestPawnStart, false, nullptr, ETeleportType::TeleportPhysics);
					PC->SetControlRotation(FRotator(-35.f, 90.f, 0.f));
					Found->SetActorLocationAndRotation(CarryTestPawnStart + FVector(0.0, 110.0, -93.0), FRotator(0.f, 0.f, 0.f), false, nullptr,
						ETeleportType::TeleportPhysics);
					if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Found->GetRootComponent()))
					{
						Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
						Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
						Body->WakeAllRigidBodies();
					}
					Found->OnHardImpact.AddLambda([this](ACargoCrate*, float Speed)
					{
						if (Dents++ == 0)
						{
							FirstDent = Speed;
						}
						UE_LOG(LogCargoPhysics, Display, TEXT("CARRYTEST dent %.0f cm/s in phase %s"), Speed,
							CarryTestPhases[FMath::Min(Phase, static_cast<int32>(UE_ARRAY_COUNT(CarryTestPhases)) - 1)].Name);
					});
					Crate = Found;
					Next(ECarryTestStep::Grab, Now);
				}
				break;
			case ECarryTestStep::Grab:
				if (InStep > 1.5)
				{
					ACargoCrate* Held = Crate.Get();
					UGrabberComponent* Grabber = Character ? Character->FindComponentByClass<UGrabberComponent>() : nullptr;
					UGrabbableComponent* Grabbable = Held ? Held->FindComponentByClass<UGrabbableComponent>() : nullptr;
					if (!Grabber || !Grabbable)
					{
						Finish(FString::Printf(TEXT("LEVERTEST carry%s FAIL no grabber or grabbable"), *Item), false);
						break;
					}
					if (GrabLeanDeg != 0.f)
					{
						// Leaning back from the pawn about its base, as if it rested against something
						UPrimitiveComponent* Body = Grabbable->GetPhysicsBody();
						const FVector Base = Held->GetActorLocation();
						Held->SetActorLocationAndRotation(Base + FVector(0.0, 0.0, 2.0), FRotator(0.f, 0.f, -GrabLeanDeg), false, nullptr,
							ETeleportType::TeleportPhysics);
						if (Body)
						{
							Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
							Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
						}
					}
					// As a client request: the grip (grab point 0), from where the pawn stands
					if (!Grabber->DebugServerGrab(Grabbable, Grabbable->GetGrabPointWorld(0)))
					{
						Finish(FString::Printf(TEXT("LEVERTEST carry%s FAIL the grab was refused (see [Grab] lines)"), *Item), false);
						break;
					}
					PC->SetControlRotation(FRotator(CarryTestGrabPitchDeg, 90.f, 0.f));
					if (const UPrimitiveComponent* Body = Grabbable->GetPhysicsBody())
					{
						// What the real item brings (its BP): mass, centre of mass and grip in its own frame, its carry feel
						const FTransform& BodyFrame = Body->GetComponentTransform();
						UE_LOG(LogCargoPhysics, Display, TEXT("CARRYTEST %s: %.1f kg, centre of mass %s, grip %s (local), inertia %s, hold stiffness x%.2f damping x%.2f, tilt at the grab %.0f deg"),
							*Item, Body->GetMass(), *BodyFrame.InverseTransformPosition(Body->GetCenterOfMass()).ToCompactString(),
							*BodyFrame.InverseTransformPosition(Grabbable->GetGrabPointWorld(0)).ToCompactString(),
							*Body->GetInertiaTensor().ToCompactString(), Grabbable->HoldAngularStiffnessScale, Grabbable->HoldAngularDampingScale, TiltDeg(Held));
					}
					StartYaw = 90.f;
					Phase = 0;
					PhaseAt = Now;
					Next(ECarryTestStep::Carry, Now);
				}
				break;
			case ECarryTestStep::Carry:
			{
				ACargoCrate* Held = Crate.Get();
				UGrabberComponent* Grabber = Character ? Character->FindComponentByClass<UGrabberComponent>() : nullptr;
				if (!Held || !Grabber || !Character || !PC)
				{
					Finish(FString::Printf(TEXT("LEVERTEST carry%s FAIL lost the item or the pawn"), *Item), false);
					break;
				}
				if (!Grabber->IsHolding())
				{
					bDropped = true;
				}
				const FCarryTestPhase& Current = CarryTestPhases[Phase];
				const double InPhase = Now - PhaseAt;
				// Turn: the control yaw eased over the phase
				double YawSoFar = 0.0;
				for (int32 Index = 0; Index < Phase; ++Index)
				{
					YawSoFar += CarryTestPhases[Index].TurnDeg;
				}
				const double Alpha = FMath::Clamp(InPhase / Current.Seconds, 0.0, 1.0);
				const float Yaw = StartYaw + static_cast<float>(YawSoFar + Current.TurnDeg * Alpha);
				PC->SetControlRotation(FRotator(Current.PitchDeg, Yaw, 0.f));
				if (Current.Walk > 0.0)
				{
					Character->AddMovementInput(FRotator(0.f, Yaw, 0.f).Vector(), static_cast<float>(Current.Walk));
				}

				// The item's lean and where its centre is in the pawn's frame
				const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Held->GetRootComponent());
				const FVector Centre = Body ? Body->GetCenterOfMass() : Held->GetActorLocation();
				const FTransform PawnFrame(FRotator(0.f, Yaw, 0.f), Character->GetActorLocation());
				const FVector Local = PawnFrame.InverseTransformPosition(Centre);
				const double Tilt = TiltDeg(Held);
				PhaseMaxTilt[Phase] = FMath::Max(PhaseMaxTilt[Phase], Tilt);
				if (Current.bRest && InPhase >= Current.Seconds - CarryTestRestSeconds)
				{
					PhaseRestTilt[Phase] = FMath::Max(PhaseRestTilt[Phase], Tilt);
				}
				if (bHaveRest)
				{
					PhaseMaxSwing[Phase] = FMath::Max(PhaseMaxSwing[Phase], FVector::Dist(Local, RestLocal));
				}
				if (Now >= NextTrace)
				{
					NextTrace = Now + 0.1;
					// Where the hands want the grip (the handle's target), in the pawn's frame
					FVector HandsLocal = FVector::ZeroVector;
					if (const UPhysicsHandleComponent* Hands = Character->FindComponentByClass<UPhysicsHandleComponent>())
					{
						FVector HandsAt;
						FRotator HandsRotation;
						Hands->GetTargetLocationAndRotation(HandsAt, HandsRotation);
						HandsLocal = PawnFrame.InverseTransformPosition(HandsAt);
					}
					UE_LOG(LogCargoPhysics, Log, TEXT("CARRYTEST trace %s t %.1f tilt %.0f centre (%.0f,%.0f,%.0f) in the hands, target (%.0f,%.0f,%.0f), pawn speed %.0f, spin %.0f deg/s"),
						Current.Name, InPhase, Tilt, Local.X, Local.Y, Local.Z, HandsLocal.X, HandsLocal.Y, HandsLocal.Z, Character->GetVelocity().Size2D(),
						Body ? Body->GetPhysicsAngularVelocityInDegrees().Size() : 0.0);
				}
				if (InPhase >= Current.Seconds)
				{
					if (Phase == 1)
					{
						RestLocal = Local;
						bHaveRest = true;
					}
					UE_LOG(LogCargoPhysics, Display, TEXT("CARRYTEST phase %s: max tilt %.0f deg, at rest %.0f deg, max swing %.0f cm"), Current.Name,
						PhaseMaxTilt[Phase], PhaseRestTilt[Phase], PhaseMaxSwing[Phase]);
					++Phase;
					PhaseAt = Now;
					if (Phase >= static_cast<int32>(UE_ARRAY_COUNT(CarryTestPhases)))
					{
						double WorstTilt = 0.0;
						double WorstSwing = 0.0;
						double WorstRest = 0.0;
						const TCHAR* WorstPhase = TEXT("");
						for (int32 Index = 0; Index < Phase; ++Index)
						{
							if (CarryTestPhases[Index].bCounts && PhaseMaxTilt[Index] > WorstTilt)
							{
								WorstTilt = PhaseMaxTilt[Index];
								WorstPhase = CarryTestPhases[Index].Name;
							}
							WorstSwing = CarryTestPhases[Index].bCounts ? FMath::Max(WorstSwing, PhaseMaxSwing[Index]) : WorstSwing;
							WorstRest = CarryTestPhases[Index].bCounts ? FMath::Max(WorstRest, PhaseRestTilt[Index]) : WorstRest;
						}
						const bool bPass = WorstTilt <= CarryTestMaxTiltDeg && WorstRest <= CarryTestMaxRestTiltDeg && !bDropped && Dents == 0;
						Finish(FString::Printf(TEXT("LEVERTEST carry%s %s max tilt %.0f deg (%s), at rest %.0f deg, max swing %.0f cm, %d dent(s)%s, held %s"), *Item,
							bPass ? TEXT("PASS") : TEXT("FAIL"), WorstTilt, WorstPhase, WorstRest, WorstSwing, Dents,
							Dents > 0 ? *FString::Printf(TEXT(" (first %.0f cm/s)"), FirstDent) : TEXT(""), bDropped ? TEXT("no (dropped)") : TEXT("yes")),
							bPass);
					}
				}
				break;
			}
			default:
				break;
			}
			return true;
		}
	};

	void CarryTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() == 0)
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("ttm.CarryTest <tuba|small>[lean] [quit]"));
			return;
		}
		const bool bQuit = Args.Num() > 1 && Args[1].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		FCarryTestRun::Active() = MakeUnique<FCarryTestRun>(World, Args[0], bQuit);
	}

	static FAutoConsoleCommandWithWorldAndArgs GCarryTestCommand(
		TEXT("ttm.CarryTest"),
		TEXT("Headless carry test on the server: ttm.CarryTest <tuba|small>[lean] [quit]. The host picks the item up and walks a fixed script; logs CARRYTEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CarryTestCommand));
}

#endif // !UE_BUILD_SHIPPING
