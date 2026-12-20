// Copyright Epic Games, Inc. All Rights Reserved.

// Headless lever (jettison) test, physics-netcode. Not in shipping builds.
//
//   ttm.LeverTest <case> [quit]
//
// Runs the m14b_lever.sh flow on the server of the loaded map (Lvl_PassengerRun, or Lvl_CargoRun for case f) without
// anyone driving it: MissionStart, the first crate strapped (PreflightAllDone), the second moved to the hold loose, the
// case's bodies placed, LaunchNow, Cruise, the inner door sealed (unless the case leaves it open), the Express
// Disembarkation lever pulled (AirlockLever). It then logs each loose body in the hold leaving ("OUT <s>" after the draft
// started, the same moment as the "Lost overboard" line) or "STUCK at (x,y)" after LeverTestWatchSeconds, and one line:
//   LEVERTEST <case> PASS|FAIL <out>/<tracked> out, worst <s> s, <stays>
// With "quit" the process exits afterwards (exit code 0 on PASS, 1 on FAIL). Run it headless with
//   UnrealEditor-Cmd.exe ToTheMoon.uproject /Game/Maps/Test/Lvl_PassengerRun?listen -game -nullrhi -nosound -unattended
//     -UseFixedTimeStep -FPS=60 -ExecCmds="ttm.LeverTest d43 quit"
// (Tools/Tests/mixed/lever_headless.sh runs every case and prints a table).
//
// Cases: a (C-04 by the inner door before launch: the launch shift moves it), b (a, then C-04 at (-80,-1500) in Cruise),
// a62 / a116 (C-04 against strapped C-01 at x -62 / -116 in Cruise), c (the hold cart unclamped in Cruise), d22 / d43 / d64 (C-03 at x 22 / 43 / 64, y -1035 in Cruise), dil (d43 with the
// inner door left open), e (bags L-01..L-03 racked, L-04 on the floor), f (Lvl_CargoRun: C-02 loose).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Physics/ShipInteriorVolume.h"
#include "Physics/CargoCrate.h"
#include "Physics/CargoPhysicsLog.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/HoldVolume.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaGameplayAccess.h"
#include "Mission/MissionDirectorComponent.h"
#include "Preflight/CartBay.h"
#include "Preflight/HoldDoor.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"

namespace LeverTestLocal
{
	/** How long after the draft starts a body may take (s): the target. */
	constexpr double LeverTestPassSeconds = 3.0;
	/** How long the test watches after the draft starts (s); still aboard then = STUCK. */
	constexpr double LeverTestWatchSeconds = 4.5;
	/** Trace lines (each tracked body's position and speed) this often during the burst (s). */
	constexpr double LeverTestTraceSeconds = 0.25;
	/** Give up waiting for Cruise after this long (game s). */
	constexpr double LeverTestCruiseTimeoutSeconds = 240.0;

	struct FLeverTestPlace
	{
		FString Id;
		FVector Location = FVector::ZeroVector;
	};

	struct FLeverTestCase
	{
		FString Name;
		FString RunType = TEXT("Mixed");
		TArray<FLeverTestPlace> BeforeLaunch;
		TArray<FLeverTestPlace> InCruise;
		TArray<FString> ToHoldBeforeLaunch;
		bool bUnclampCart = false;
		bool bInterlockOpen = false;
		bool bBags = false;
	};

	bool LeverTestMakeCase(const FString& Name, FLeverTestCase& Out)
	{
		Out = FLeverTestCase();
		Out.Name = Name;
		const FString Lower = Name.ToLower();
		auto C03At = [](double X) { return FLeverTestPlace{ TEXT("C-03"), FVector(X, -1035.0, 40.0) }; };
		if (Lower == TEXT("a"))
		{
			Out.ToHoldBeforeLaunch.Add(TEXT("C-04"));
			Out.BeforeLaunch.Add({ TEXT("C-04"), FVector(-80.0, -1500.0, 40.0) });
		}
		else if (Lower == TEXT("b"))
		{
			Out.ToHoldBeforeLaunch.Add(TEXT("C-04"));
			Out.BeforeLaunch.Add({ TEXT("C-04"), FVector(-80.0, -1500.0, 40.0) });
			Out.InCruise.Add({ TEXT("C-04"), FVector(-80.0, -1500.0, 40.0) });
		}
		else if (Lower.Len() > 1 && Lower[0] == TEXT('a') && Lower.RightChop(1).IsNumeric())
		{
			// a62 / a116: C-04 placed in Cruise up against strapped C-01's aft side at x -62 / -116, where the launch shift
			// left it in 2 of 6 runs of a (a 21 cm gap to the clamped cart that the 25 cm planning grid missed)
			Out.ToHoldBeforeLaunch.Add(TEXT("C-04"));
			Out.BeforeLaunch.Add({ TEXT("C-04"), FVector(-80.0, -1500.0, 40.0) });
			Out.InCruise.Add({ TEXT("C-04"), FVector(-FCString::Atod(*Lower.RightChop(1)), -1327.0, 40.0) });
		}
		else if (Lower == TEXT("c"))
		{
			Out.bUnclampCart = true;
		}
		else if (Lower == TEXT("d22") || Lower == TEXT("d43") || Lower == TEXT("d64"))
		{
			Out.InCruise.Add(C03At(FCString::Atod(*Lower.RightChop(1))));
		}
		else if (Lower == TEXT("dil"))
		{
			Out.InCruise.Add(C03At(43.0));
			Out.bInterlockOpen = true;
		}
		else if (Lower == TEXT("e"))
		{
			Out.bBags = true;
			Out.BeforeLaunch.Add({ TEXT("L-01"), FVector(102.0, -840.0, 45.0) });
			Out.BeforeLaunch.Add({ TEXT("L-02"), FVector(102.0, -900.0, 45.0) });
			Out.BeforeLaunch.Add({ TEXT("L-03"), FVector(102.0, -960.0, 45.0) });
			Out.BeforeLaunch.Add({ TEXT("L-04"), FVector(-40.0, -1150.0, 40.0) });
		}
		else if (Lower == TEXT("f"))
		{
			Out.RunType = TEXT("Cargo");
		}
		else
		{
			return false;
		}
		return true;
	}

	AActor* LeverTestFindItem(UWorld* World, const FString& Id)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
			if (Item && Item->ManifestId.ToString() == Id)
			{
				return *It;
			}
		}
		return nullptr;
	}

	UPrimitiveComponent* LeverTestBody(AActor* Actor)
	{
		return Actor ? Cast<UPrimitiveComponent>(Actor->GetRootComponent()) : nullptr;
	}

	void LeverTestPlaceItem(UWorld* World, const FLeverTestPlace& Place)
	{
		AActor* Actor = LeverTestFindItem(World, Place.Id);
		if (!Actor)
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("LEVERTEST place: no item %s"), *Place.Id);
			return;
		}
		Actor->SetActorLocationAndRotation(Place.Location, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		if (UPrimitiveComponent* Body = LeverTestBody(Actor); Body && Body->IsSimulatingPhysics())
		{
			Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}
		UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST place %s at %s"), *Place.Id, *Place.Location.ToCompactString());
	}

	struct FLeverTestTracked
	{
		TWeakObjectPtr<AActor> Actor;
		FString Id;
		double OutAt = -1.0;
		double PlaneAt = -1.0;	// its centre of mass crossed the door plane (the OUT time waits for the game's own check)
		FVector Start = FVector::ZeroVector;
	};

	enum class ELeverTestStep : uint8
	{
		WaitWorld,
		Start,
		ToHold,
		Strap,
		Loose,
		BeforeLaunch,
		Launch,
		WaitCruise,
		InCruise,
		Seal,
		Pull,
		Watch,
		Done
	};

	class FLeverTestRun
	{
	public:
		FLeverTestRun(UWorld* InWorld, const FLeverTestCase& InCase, bool bInQuit)
			: World(InWorld), Case(InCase), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FLeverTestRun::Tick));
			UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST %s: started (%s run)"), *Case.Name, *Case.RunType);
		}

		~FLeverTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		static TUniquePtr<FLeverTestRun>& Active()
		{
			static TUniquePtr<FLeverTestRun> Run;
			return Run;
		}

	private:
		TWeakObjectPtr<UWorld> World;
		FLeverTestCase Case;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		ELeverTestStep Step = ELeverTestStep::WaitWorld;
		double StepAt = 0.0;
		double DraftAt = -1.0;
		FVector DoorPlanePoint = FVector::ZeroVector;
		FVector DoorOutward = FVector::ZeroVector;
		double PulledAt = -1.0;
		double NextTrace = 0.0;
		TArray<FLeverTestTracked> Tracked;
		TArray<TWeakObjectPtr<AActor>> MustStay;
		bool bFinished = false;
		FString StrapId;
		FString LooseId;

		APlayerController* GetPC(UWorld* InWorld) const
		{
			return InWorld ? InWorld->GetFirstPlayerController() : nullptr;
		}

		void Exec(UWorld* InWorld, const TCHAR* Command)
		{
			APlayerController* PC = GetPC(InWorld);
			UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST exec: %s"), Command);
			if (PC)
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Next(ELeverTestStep NewStep, double Now)
		{
			Step = NewStep;
			StepAt = Now;
		}

		void TeleportCrewToCabin(UWorld* InWorld)
		{
			APlayerController* PC = GetPC(InWorld);
			if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
			{
				Pawn->SetActorLocation(FVector(60.0, -2100.0, 133.0), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}

		void Finish(const FString& Summary, bool bPass)
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			UE_LOG(LogCargoPhysics, Display, TEXT("%s"), *Summary);
			Step = ELeverTestStep::Done;
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		void PickTracked(UWorld* InWorld)
		{
			const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(InWorld);
			for (TActorIterator<AActor> It(InWorld); It; ++It)
			{
				AActor* Actor = *It;
				const UCargoItemComponent* Item = Actor->FindComponentByClass<UCargoItemComponent>();
				UPrimitiveComponent* Body = LeverTestBody(Actor);
				if (!Item || !Body || Item->IsRemovedByGroundCrew() || Actor->IsHidden())
				{
					continue;
				}
				const FVector Centre = Body->GetCenterOfMass();
				const bool bInHold = (!Ship || Ship->ContainsPoint(Centre)) && TTMEvaAccess::IsInAirlockRoom(InWorld, Centre);
				if (!bInHold)
				{
					continue;
				}
				const ACargoCrate* Crate = Cast<ACargoCrate>(Actor);
				if ((Crate && Crate->IsSecured()) || AHoldVolume::IsRackedBag(Actor) || !Body->IsSimulatingPhysics())
				{
					MustStay.Add(Actor);
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST stays: %s at %s"), *Item->ManifestId.ToString(), *Centre.ToCompactString());
					continue;
				}
				FLeverTestTracked& Entry = Tracked.AddDefaulted_GetRef();
				Entry.Actor = Actor;
				Entry.Id = Item->ManifestId.ToString();
				Entry.Start = Centre;
				UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST tracks: %s at %s (%.0f kg)"), *Entry.Id, *Centre.ToCompactString(), Body->GetMass());
			}
		}

		bool Tick(float)
		{
			UWorld* InWorld = World.Get();
			if (!InWorld)
			{
				Finish(FString::Printf(TEXT("LEVERTEST %s FAIL the world went away"), *Case.Name), false);
				return false;
			}
			if (bFinished)
			{
				return true;
			}
			const double Now = InWorld->GetTimeSeconds();
			const double InStep = Now - StepAt;
			switch (Step)
			{
			case ELeverTestStep::WaitWorld:
				if (InWorld->HasBegunPlay() && GetPC(InWorld) && GetPC(InWorld)->GetPawn() && Now > 2.0)
				{
					Exec(InWorld, TEXT("EventBlowoutRoll off"));
					Exec(InWorld, TEXT("NavField off"));
					Exec(InWorld, *FString::Printf(TEXT("MissionStart %s"), *Case.RunType));
					Next(ELeverTestStep::Start, Now);
				}
				else if (Now > 60.0)
				{
					Finish(FString::Printf(TEXT("LEVERTEST %s FAIL no player pawn after 60 s"), *Case.Name), false);
				}
				break;
			case ELeverTestStep::Start:
				if (InStep > 1.5)
				{
					// The manifest's first two crates (as m14b_lever.sh): the first strapped, the second loose in the hold
					// (Mixed: C-01 and C-03; Cargo: C-01 and C-02)
					TArray<FString> CrateIds;
					for (TActorIterator<AActor> It(InWorld); It; ++It)
					{
						const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
						const FString Id = Item ? Item->ManifestId.ToString() : FString();
						if (Id.StartsWith(TEXT("C-")))
						{
							CrateIds.AddUnique(Id);
						}
					}
					CrateIds.Sort();
					StrapId = CrateIds.Num() > 0 ? CrateIds[0] : FString(TEXT("C-01"));
					LooseId = CrateIds.Num() > 1 ? CrateIds[1] : FString(TEXT("C-02"));
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST crates: strapped %s, loose %s"), *StrapId, *LooseId);
					TeleportCrewToCabin(InWorld);
					Exec(InWorld, *FString::Printf(TEXT("CargoToHold %s"), *StrapId));
					Next(ELeverTestStep::Strap, Now);
				}
				break;
			case ELeverTestStep::Strap:
				if (InStep > 1.5)
				{
					Exec(InWorld, TEXT("PreflightAllDone"));
					Next(ELeverTestStep::Loose, Now);
				}
				break;
			case ELeverTestStep::Loose:
				if (InStep > 1.5)
				{
					Exec(InWorld, *FString::Printf(TEXT("CargoToHold %s"), *LooseId));
					Next(ELeverTestStep::ToHold, Now);
				}
				break;
			case ELeverTestStep::ToHold:
				if (InStep > 1.5)
				{
					for (const FString& Id : Case.ToHoldBeforeLaunch)
					{
						Exec(InWorld, *FString::Printf(TEXT("CargoToHold %s"), *Id));
					}
					Next(ELeverTestStep::BeforeLaunch, Now);
				}
				break;
			case ELeverTestStep::BeforeLaunch:
				if (InStep > 1.5)
				{
					for (const FLeverTestPlace& Place : Case.BeforeLaunch)
					{
						LeverTestPlaceItem(InWorld, Place);
					}
					Exec(InWorld, TEXT("ReadyToLaunch"));
					Next(ELeverTestStep::Launch, Now);
				}
				break;
			case ELeverTestStep::Launch:
				if (InStep > 2.0)
				{
					TeleportCrewToCabin(InWorld);
					Exec(InWorld, TEXT("CheckSign All"));
					Exec(InWorld, TEXT("LaunchNow"));
					Next(ELeverTestStep::WaitCruise, Now);
				}
				break;
			case ELeverTestStep::WaitCruise:
			{
				const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(InWorld);
				if (Director && Director->GetCurrentPhase() == EMissionPhase::Cruise)
				{
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST cruise after %.1f s"), InStep);
					Exec(InWorld, TEXT("NavFuel 100"));
					Next(ELeverTestStep::InCruise, Now);
				}
				else if (InStep > LeverTestCruiseTimeoutSeconds)
				{
					Finish(FString::Printf(TEXT("LEVERTEST %s FAIL no Cruise after %.0f s"), *Case.Name, InStep), false);
				}
				break;
			}
			case ELeverTestStep::InCruise:
				if (InStep > 1.0)
				{
					for (const FLeverTestPlace& Place : Case.InCruise)
					{
						LeverTestPlaceItem(InWorld, Place);
					}
					if (Case.bUnclampCart)
					{
						for (TActorIterator<ACartBay> It(InWorld); It; ++It)
						{
							FText Message;
							It->SetClamp(false, Message);
							UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST cart unclamped: %s"), *Message.ToString());
						}
					}
					TeleportCrewToCabin(InWorld);
					Next(ELeverTestStep::Seal, Now);
				}
				break;
			case ELeverTestStep::Seal:
				if (InStep > 2.0)
				{
					AEvaAirlock* Airlock = AEvaAirlock::Get(InWorld);
					if (!Case.bInterlockOpen && Airlock && !Airlock->IsInnerSealed())
					{
						FText Refusal;
						const bool bSealed = Airlock->ServerToggleInnerSeal(GetPC(InWorld), Refusal, true);
						UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST inner door %s %s"), bSealed ? TEXT("sealed") : TEXT("NOT sealed:"), *Refusal.ToString());
					}
					Next(ELeverTestStep::Pull, Now);
				}
				break;
			case ELeverTestStep::Pull:
				if (InStep > 1.0)
				{
					PickTracked(InWorld);
					Exec(InWorld, TEXT("AirlockLever"));
					PulledAt = Now;
					Next(ELeverTestStep::Watch, Now);
				}
				break;
			case ELeverTestStep::Watch:
				TickWatch(InWorld, Now);
				break;
			default:
				break;
			}
			return true;
		}

		void TickWatch(UWorld* InWorld, double Now)
		{
			const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(InWorld);
			if (DraftAt < 0.0)
			{
				if (Ship && Ship->IsDrafting())
				{
					DraftAt = Now;
					NextTrace = Now;
					// The door plane: the leaf's centre, outward away from the hold's middle
					for (TActorIterator<AHoldDoor> It(InWorld); It; ++It)
					{
						TArray<UPrimitiveComponent*> Parts;
						It->GetComponents(Parts);
						for (const UPrimitiveComponent* Part : Parts)
						{
							if (Part && Part->GetFName() == TEXT("LeafMesh"))
							{
								DoorPlanePoint = Part->Bounds.Origin;
								const FVector FromHold = DoorPlanePoint - Ship->GetComponentsBoundingBox(true).GetCenter();
								DoorOutward = FVector(FromHold.X, FromHold.Y, 0.0).GetSafeNormal();
								// Snap to the leaf's thin axis (the doorway faces along it)
								const FVector Extent = Part->Bounds.BoxExtent;
								DoorOutward = Extent.X < Extent.Y ? FVector(FMath::Sign(DoorOutward.X), 0.0, 0.0) : FVector(0.0, FMath::Sign(DoorOutward.Y), 0.0);
							}
						}
						break;
					}
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST draft started %.2f s after the pull"), Now - PulledAt);
				}
				else if (Now - PulledAt > 3.0)
				{
					Finish(FString::Printf(TEXT("LEVERTEST %s FAIL no draft after the pull"), *Case.Name), false);
				}
				return;
			}
			const double Since = Now - DraftAt;
			const bool bTrace = Now >= NextTrace;
			if (bTrace)
			{
				NextTrace = Now + LeverTestTraceSeconds;
			}
			bool bAllOut = true;
			for (FLeverTestTracked& Entry : Tracked)
			{
				AActor* Actor = Entry.Actor.Get();
				const UCargoItemComponent* Item = Actor ? Actor->FindComponentByClass<UCargoItemComponent>() : nullptr;
				if (Entry.OutAt >= 0.0)
				{
					continue;
				}
				if (!Actor || !Item || Item->IsRemovedByGroundCrew() || Actor->IsHidden())
				{
					Entry.OutAt = Since;
					UE_LOG(LogCargoPhysics, Display, TEXT("LEVERTEST_BODY %s %s OUT %.2f s"), *Case.Name, *Entry.Id, Since);
					continue;
				}
				bAllOut = false;
				if (Entry.PlaneAt < 0.0 && !DoorOutward.IsNearlyZero())
				{
					const UPrimitiveComponent* PlaneBody = LeverTestBody(Actor);
					const FVector Com = PlaneBody ? PlaneBody->GetCenterOfMass() : Actor->GetActorLocation();
					if (FVector::DotProduct(Com - DoorPlanePoint, DoorOutward) > 0.0)
					{
						Entry.PlaneAt = Since;
						UE_LOG(LogCargoPhysics, Display, TEXT("LEVERTEST_BODY %s %s PLANE %.2f s"), *Case.Name, *Entry.Id, Since);
					}
				}
				if (bTrace)
				{
					const UPrimitiveComponent* Body = LeverTestBody(Actor);
					const FVector At = Body ? Body->GetCenterOfMass() : Actor->GetActorLocation();
					const FVector Velocity = Body ? Body->GetPhysicsLinearVelocity() : FVector::ZeroVector;
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST_TRACE %s %s t %.2f at (%.0f,%.0f,%.0f) v (%.0f,%.0f) yaw %.0f"), *Case.Name, *Entry.Id,
						Since, At.X, At.Y, At.Z, Velocity.X, Velocity.Y, Actor->GetActorRotation().Yaw);
				}
			}
			if (!bAllOut && Since < LeverTestWatchSeconds)
			{
				return;
			}

			// The verdict
			int32 Out = 0;
			double Worst = 0.0;
			bool bPass = Tracked.Num() > 0;
			FString Bodies;
			for (const FLeverTestTracked& Entry : Tracked)
			{
				if (Entry.OutAt >= 0.0)
				{
					++Out;
					Worst = FMath::Max(Worst, Entry.OutAt);
					bPass &= Entry.OutAt <= LeverTestPassSeconds;
					Bodies += Entry.PlaneAt >= 0.0 ? FString::Printf(TEXT(" %s=%.2f(plane %.2f)"), *Entry.Id, Entry.OutAt, Entry.PlaneAt)
						: FString::Printf(TEXT(" %s=%.2f"), *Entry.Id, Entry.OutAt);
				}
				else
				{
					bPass = false;
					const AActor* Actor = Entry.Actor.Get();
					const UPrimitiveComponent* Body = LeverTestBody(const_cast<AActor*>(Actor));
					const FVector At = Body ? Body->GetCenterOfMass() : FVector::ZeroVector;
					UE_LOG(LogCargoPhysics, Display, TEXT("LEVERTEST_BODY %s %s STUCK at (%.0f,%.0f)"), *Case.Name, *Entry.Id, At.X, At.Y);
					Bodies += FString::Printf(TEXT(" %s=STUCK(%.0f,%.0f)"), *Entry.Id, At.X, At.Y);
					if (Body && Body->GetWorld())
					{
						// What it rests against: everything blocking within 3 cm of its box (Verbose)
						TArray<FOverlapResult> Touching;
						FCollisionObjectQueryParams Objects(ECC_WorldStatic);
						Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
						Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
						FCollisionQueryParams Params(SCENE_QUERY_STAT(LeverTestStuck), true, Actor);
						const FBoxSphereBounds Local = Body->CalcLocalBounds();
						Body->GetWorld()->OverlapMultiByObjectType(Touching, Body->GetComponentTransform().TransformPosition(Local.Origin),
							Body->GetComponentQuat(), Objects, FCollisionShape::MakeBox(Local.BoxExtent * Body->GetComponentScale().GetAbs() + FVector(3.0)), Params);
						UE_LOG(LogCargoPhysics, Verbose, TEXT("LEVERTEST stuck %s: box z %.0f..%.0f yaw %.0f"), *Entry.Id,
							Body->Bounds.GetBox().Min.Z, Body->Bounds.GetBox().Max.Z, Body->GetComponentRotation().Yaw);
						for (const FOverlapResult& Overlap : Touching)
						{
							const UPrimitiveComponent* Other = Overlap.GetComponent();
							if (Other && Other->GetCollisionResponseToChannel(Body->GetCollisionObjectType()) == ECR_Block)
							{
								UE_LOG(LogCargoPhysics, Verbose, TEXT("LEVERTEST stuck %s touches %s.%s bounds %s +- %s"), *Entry.Id,
									*GetNameSafe(Overlap.GetActor()), *GetNameSafe(Other), *Other->Bounds.Origin.ToCompactString(),
									*Other->Bounds.BoxExtent.ToCompactString());
							}
						}
					}
				}
			}
			int32 Lost = 0;
			for (const TWeakObjectPtr<AActor>& Stay : MustStay)
			{
				const AActor* Actor = Stay.Get();
				const UCargoItemComponent* Item = Actor ? Actor->FindComponentByClass<UCargoItemComponent>() : nullptr;
				if (!Actor || !Item || Item->IsRemovedByGroundCrew() || Actor->IsHidden())
				{
					++Lost;
					bPass = false;
					Bodies += FString::Printf(TEXT(" %s=LOST(should stay)"), Item ? *Item->ManifestId.ToString() : TEXT("?"));
				}
			}
			Finish(FString::Printf(TEXT("LEVERTEST %s %s %d/%d out, worst %.2f s, %d/%d stayed:%s"), *Case.Name, bPass ? TEXT("PASS") : TEXT("FAIL"),
				Out, Tracked.Num(), Worst, MustStay.Num() - Lost, MustStay.Num(), *Bodies), bPass);
		}
	};

	void LeverTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() == 0)
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("ttm.LeverTest <a|b|c|d22|d43|d64|dil|e|f> [quit]"));
			return;
		}
		FLeverTestCase Case;
		if (!LeverTestMakeCase(Args[0], Case))
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("LEVERTEST %s FAIL unknown case"), *Args[0]);
			return;
		}
		const bool bQuit = Args.Num() > 1 && Args[1].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		FLeverTestRun::Active() = MakeUnique<FLeverTestRun>(World, Case, bQuit);
	}

	static FAutoConsoleCommandWithWorldAndArgs GLeverTestCommand(
		TEXT("ttm.LeverTest"),
		TEXT("Headless lever (jettison) test on the server: ttm.LeverTest <a|b|c|d22|d43|d64|dil|e|f> [quit]. Logs LEVERTEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LeverTestCommand));
}

#endif // !UE_BUILD_SHIPPING
