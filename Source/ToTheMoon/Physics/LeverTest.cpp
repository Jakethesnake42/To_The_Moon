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
// Stage 14d oversize stand-ins (the engine cube at the item's size, mass and knobs, until the real Blueprints are placed):
// clock / clock90 (the grandfather clock standing unstrapped on open floor through the launch, two ways round: it must
// stand, then topple and dent; no lever), canoe /
// canoel (the canoe loose in Cruise across the hold / along it beside strapped C-01, then the lever: out end-first).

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
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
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
	/** The clock: dents up to this long after it passes 60 degrees (s) count as its topple (the landing came 0.67 s after,
	 *  14d editor round). */
	constexpr double LeverTestToppleDentSeconds = 1.25;
	/** How long the test watches after the draft starts (s); still aboard then = STUCK. */
	constexpr double LeverTestWatchSeconds = 4.5;
	/** Trace lines (each tracked body's position and speed) this often during the burst (s). */
	constexpr double LeverTestTraceSeconds = 0.25;
	/** clockhit: the loose crate's speed at the lying clock (cm/s; the clock dents from 350), the gap it starts at (cm) and
	 *  how high (cm): just off the floor, so it meets the clock still at speed (along the floor it caught a tie-down ring
	 *  and arrived at 50 cm/s). */
	constexpr double LeverTestHitSpeedCmS = 500.0;
	constexpr double LeverTestHitGapCm = 20.0;
	constexpr double LeverTestHitLiftCm = 6.0;
	/** clockhit: the crate driven into the clock: the Heavy (a lighter body counts less on the 70 kg clock: 2 x other /
	 *  (mine + other), so the 20 kg Fragile at 500 cm/s is under the clock's 350). */
	const TCHAR* const LeverTestHitterId = TEXT("C-04");
	/** clockhit: judged this long after the hit (s). */
	constexpr double LeverTestHitWatchSeconds = 2.5;
	/** Give up waiting for Cruise after this long (game s). */
	constexpr double LeverTestCruiseTimeoutSeconds = 240.0;

	struct FLeverTestPlace
	{
		FString Id;
		FVector Location = FVector::ZeroVector;
	};

	/** Stage 14d: a stand-in for an oversize item (the engine cube at the item's size, mass, centre of mass and knobs),
	 *  spawned by the test until the real Blueprints are in the level. */
	struct FLeverTestProxy
	{
		FString Kind;			// Clock or Canoe
		FVector Location = FVector::ZeroVector;	// on the floor (the bottom centre)
		float Yaw = 0.f;
		bool bReal = false;		// the level's BP_Crate_Oversize<Kind> (rolled with "Oversize <Kind>"), not a stand-in
	};

	struct FLeverTestCase
	{
		FString Name;
		TArray<FLeverTestProxy> ProxiesBeforeLaunch;
		TArray<FLeverTestProxy> ProxiesInCruise;
		bool bShoveOnly = false;	// no lever: judge the proxies in Cruise (the launch shove)
		bool bHitAfterShove = false;	// then the loose crate driven into the lying clock (a separate hit: a second dent)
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
		else if (Lower == TEXT("clock") || Lower == TEXT("clock90"))
		{
			// Stage 14d: the grandfather clock standing unstrapped on open floor through the launch: it must stand, then
			// topple and dent. clock: its 36 cm depth along the hold, clock90: turned (its 44 cm width along the hold)
			Out.bShoveOnly = true;
			Out.ProxiesBeforeLaunch.Add({ TEXT("Clock"), FVector(0.0, -1900.0, 40.0),
				Lower == TEXT("clock90") ? 90.f : 0.f });
		}
		else if (Lower == TEXT("clockr"))
		{
			// The real BP_Crate_OversizeClock standing unstrapped on open floor (inside the hold volume, or it is left on the
			// dock) through the launch: one topple, one dent
			Out.bShoveOnly = true;
			Out.ProxiesBeforeLaunch.Add({ TEXT("Clock"), FVector(0.0, -1530.0, 40.0), 0.f, true });
		}
		else if (Lower == TEXT("clockhit"))
		{
			// As clockr (one topple, one dent), then in Cruise the loose crate is driven into the lying clock at
			// LeverTestHitSpeedCmS: something else hitting it is a separate hit, so a second dent (one shove, one dent only
			// covers its own slide)
			Out.bShoveOnly = true;
			Out.bHitAfterShove = true;
			Out.ProxiesBeforeLaunch.Add({ TEXT("Clock"), FVector(0.0, -1530.0, 40.0), 0.f, true });
			// The hitter aboard, well aft of the clock (the launch slides both aft; it stays clear of the clock's fall)
			Out.ToHoldBeforeLaunch.Add(LeverTestHitterId);
			Out.BeforeLaunch.Add({ LeverTestHitterId, FVector(0.0, -700.0, 40.0) });
		}
		else if (Lower == TEXT("clockdoor"))
		{
			// The real clock unstrapped near the rear door, beside the plate rack (2P round: its launch slide aft banged it
			// into the door latch or the plate rack and a tool, then it toppled: two dents). Still one topple, one dent.
			Out.bShoveOnly = true;
			Out.ProxiesBeforeLaunch.Add({ TEXT("Clock"), FVector(-130.0, -650.0, 40.0), 0.f, true });
		}
		else if (Lower == TEXT("canoedoor") || Lower == TEXT("canoedoor90") || Lower == TEXT("canoemid") || Lower == TEXT("canoeslide"))
		{
			// The real BP_Crate_OversizeCanoe and the lever. canoedoor / canoedoor90: across / along the doorway's mouth in
			// Cruise (where a loose canoe ends after the launch slide, 14d editor round, fail G). canoemid: across the
			// middle of the hold, just aft of the luggage rack. canoeslide: loose mid-hold before the launch, wherever the launch puts it.
			// C-03 at the far end of the hold, out of the canoe's way
			Out.InCruise.Add({ TEXT("C-03"), FVector(-120.0, -1500.0, 40.0) });
			if (Lower == TEXT("canoeslide"))
			{
				Out.ProxiesBeforeLaunch.Add({ TEXT("Canoe"), FVector(0.0, -1100.0, 40.0), 0.f, true });	// clear of the rack (y > -1003)
			}
			else
			{
				// Along the mouth: its near end at y -420 (centred at -470 its end went through the shut door and the overlap
				// shoved it 1,868 cm/s)
				const FVector CanoeAt = Lower == TEXT("canoemid") ? FVector(0.0, -1080.0, 40.0)
					: (Lower == TEXT("canoedoor90") ? FVector(0.0, -570.0, 40.0) : FVector(0.0, -470.0, 40.0));
				Out.ProxiesInCruise.Add({ TEXT("Canoe"), CanoeAt, Lower == TEXT("canoedoor90") ? 90.f : 0.f, true });
			}
		}
		else if (Lower == TEXT("canoe") || Lower == TEXT("canoebox") || Lower == TEXT("canoel"))
		{
			// Stage 14d: the canoe loose in the hold in Cruise, then the lever: it must turn end-first for the 178 cm
			// doorway and go. canoe: the level's canoe lying across the hold, canoebox: the same with the box proxy,
			// canoel: the proxy along the hold beside strapped C-01
			if (Lower != TEXT("canoel"))
			{
				// C-03 out of its way, by the door (the launch shift can leave it just ahead of the canoe, against the bench at
				// (100,-900): the canoe then has no room to turn and the two jam). The box proxy's sharp corner can catch
				// the hull's floor joint at y -800 at 120 Hz (Docs/Gotchas.md); the level's canoe doesn't.
				Out.InCruise.Add({ TEXT("C-03"), FVector(0.0, -650.0, 40.0) });
				Out.ProxiesInCruise.Add({ TEXT("Canoe"), FVector(0.0, -1150.0, 40.0), 0.f, Lower == TEXT("canoe") });
			}
			else
			{
				Out.ProxiesInCruise.Add({ TEXT("Canoe"), FVector(10.0, -1300.0, 40.0), 90.f });
			}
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

	/** Stage 14d: spawns a proxy (see FLeverTestProxy). Server. Returns the crate, or null. */
	template <typename TValue, typename TProperty>
	void LeverTestSetProperty(UObject* Object, const TCHAR* Name, const TValue& Value)
	{
		if (TProperty* Property = FindFProperty<TProperty>(Object->GetClass(), Name))
		{
			Property->SetPropertyValue_InContainer(Object, Value);
		}
		else
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("LEVERTEST proxy: no property %s"), Name);
		}
	}

	ACargoCrate* LeverTestSpawnProxy(UWorld* World, const FLeverTestProxy& Proxy)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!World || !Cube)
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("LEVERTEST proxy: no world or no engine cube"));
			return nullptr;
		}
		// The Docs/MixedRuns_Plan.md sizes; the item values editor-operator sets on the real Blueprints
		const bool bClock = Proxy.Kind.StartsWith(TEXT("Clock"));
		// The clock is two boxes like its mesh's two UCX hulls (trunk 44 x 36 x 145, hood 50 x 40 x 55 on top): one box
		// toppling onto the floor reports one contact point per shape pair, at the pivot edge, and never dents (14d)
		const FVector Size = bClock ? FVector(44.0, 36.0, 145.0) : FVector(300.0, 80.0, 40.0);
		const FVector HoodSize(50.0, 40.0, 55.0);
		const float Mass = bClock ? 70.f : 35.f;
		const float Threshold = bClock ? 350.f : 450.f;
		// The cube's pivot is its middle: the clock's centre of mass 125 cm up is 25 cm above the middle, in unscaled cube cm
		const FVector Com = bClock ? FVector(0.0, 0.0, (125.0 - Size.Z * 0.5) * 100.0 / Size.Z) : FVector::ZeroVector;
		const FVector BottomCentre = Proxy.Location + FVector(0.0, 0.0, 2.0);
		const FTransform Transform(FRotator(0.f, Proxy.Yaw, 0.f), Proxy.Location + FVector(0.0, 0.0, Size.Z * 0.5 + 2.0), Size / 100.0);
		ACargoCrate* Crate = World->SpawnActorDeferred<ACargoCrate>(ACargoCrate::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Crate)
		{
			return nullptr;
		}
		if (UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Crate->GetRootComponent()))
		{
			Mesh->SetStaticMesh(Cube);
			if (bClock)
			{
				// Welded into the crate's one body (components are registered before FinishSpawning; BeginPlay then puts
				// the mass and the centre of mass on the welded body)
				UStaticMeshComponent* Hood = NewObject<UStaticMeshComponent>(Crate, TEXT("ProxyHood"));
				Hood->SetStaticMesh(Cube);
				Hood->SetCollisionProfileName(Mesh->GetCollisionProfileName());
				Hood->SetWorldTransform(FTransform(Transform.GetRotation(), BottomCentre + FVector(0.0, 0.0, Size.Z + HoodSize.Z * 0.5), HoodSize / 100.0));
				Crate->AddInstanceComponent(Hood);
				Hood->RegisterComponent();
				Hood->AttachToComponent(Mesh, FAttachmentTransformRules(EAttachmentRule::KeepWorld, true));
			}
		}
		LeverTestSetProperty<float, FFloatProperty>(Crate, TEXT("MassKg"), Mass);
		LeverTestSetProperty<float, FFloatProperty>(Crate, TEXT("HardImpactThresholdOverrideCmS"), Threshold);
		LeverTestSetProperty<bool, FBoolProperty>(Crate, TEXT("bOverrideCenterOfMass"), bClock);
		LeverTestSetProperty<bool, FBoolProperty>(Crate, TEXT("bDentWhenToppled"), bClock);
		LeverTestSetProperty<float, FFloatProperty>(Crate, TEXT("StrapAlongHoldMaxDeg"), bClock ? 0.f : 30.f);
		if (FStructProperty* ComProperty = FindFProperty<FStructProperty>(ACargoCrate::StaticClass(), TEXT("CenterOfMassCm")))
		{
			*ComProperty->ContainerPtrToValuePtr<FVector>(Crate) = Com;
		}
		Crate->FinishSpawning(Transform);
		if (!bClock)
		{
			// The jettison pulls cargo only: a cargo item that is on no manifest
			UCargoItemComponent* Item = NewObject<UCargoItemComponent>(Crate, TEXT("ProxyCargoItem"));
			Item->bCountsOnManifest = false;
			Item->ManifestId = FName(*FString::Printf(TEXT("P-%s"), *Proxy.Kind));
			Crate->AddInstanceComponent(Item);
			Item->RegisterComponent();
		}
		UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST proxy %s at %s yaw %.0f: %.0f x %.0f x %.0f cm, %.0f kg, dent %.0f cm/s"),
			*Proxy.Kind, *Proxy.Location.ToCompactString(), Proxy.Yaw, Size.X, Size.Y, Size.Z, Mass, Threshold);
		return Crate;
	}

	/** The level's oversize item of this kind (rolled at the start with "Oversize <Kind>"), moved to the floor at
	 *  Proxy.Location facing Proxy.Yaw, at rest. Server. */
	ACargoCrate* LeverTestPlaceReal(UWorld* World, const FLeverTestProxy& Proxy, bool bSecure = false)
	{
		const FString Prefix = TEXT("BP_Crate_Oversize") + Proxy.Kind;
		for (TActorIterator<ACargoCrate> It(World); It; ++It)
		{
			if (!It->GetClass()->GetName().StartsWith(Prefix) || It->IsHidden())
			{
				continue;
			}
			ACargoCrate* Crate = *It;
			if (Crate->IsSecured())
			{
				Crate->SetSecured(false);
			}
			Crate->SetActorLocationAndRotation(Proxy.Location + FVector(0.0, 0.0, 2.0), FRotator(0.f, Proxy.Yaw, 0.f), false, nullptr,
				ETeleportType::TeleportPhysics);
			if (UPrimitiveComponent* Body = LeverTestBody(Crate); Body && Body->IsSimulatingPhysics())
			{
				Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				Body->WakeAllRigidBodies();
				bool bInHold = false;
				FString Holds;
				for (TActorIterator<AHoldVolume> HoldIt(World); HoldIt; ++HoldIt)
				{
					bInHold |= HoldIt->ContainsPoint(Body->GetCenterOfMass());
					const FBox HoldBox = HoldIt->GetComponentsBoundingBox(true);
					Holds += FString::Printf(TEXT(" %s (%.0f..%.0f, %.0f..%.0f)"), *HoldIt->GetName(), HoldBox.Min.X, HoldBox.Max.X, HoldBox.Min.Y, HoldBox.Max.Y);
				}
				UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST real %s (%s) at %s yaw %.0f: %.0f kg, centre of mass %s, %s a hold volume:%s"), *Proxy.Kind,
					*Crate->GetName(), *Proxy.Location.ToCompactString(), Proxy.Yaw, Body->GetMass(), *Body->GetCenterOfMass().ToCompactString(),
					bInHold ? TEXT("in") : TEXT("NOT in"), *Holds);
			}
			if (bSecure)
			{
				Crate->SetSecured(true);
			}
			return Crate;
		}
		UE_LOG(LogCargoPhysics, Warning, TEXT("LEVERTEST real %s: no visible %s in the level"), *Proxy.Kind, *Prefix);
		return nullptr;
	}

	/** Degrees from upright (the body's +Z from world up). */
	double LeverTestTiltDeg(const AActor* Actor)
	{
		return Actor ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Actor->GetActorUpVector().Z, -1.0, 1.0))) : 0.0;
	}

	struct FLeverTestTracked
	{
		TWeakObjectPtr<AActor> Actor;
		FString Id;
		bool bProxy = false;	// on no manifest: OUT is its centre 150 cm past the door plane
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
		Hit,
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

		/** Stage 14d: the proxies of this case and what happened to them. */
		struct FProxyWatch
		{
			TWeakObjectPtr<ACargoCrate> Crate;
			FString Kind;
			double StandingTilt = -1.0;	// tilt just before the launch
			double MaxTilt = 0.0;
			double ToppledAt = -1.0;	// game s after LaunchNow, tilt over 60
			int32 TiltMarks = 0;		// how many of the 10 / 30 / 60 / 85 degree marks it has passed (logged)
			int32 Dents = 0;
			int32 DentsBeforeHit = -1;	// clockhit: its dents when the crate was driven into it
			float FirstDentCmS = 0.f;
			TArray<double> DentTimes;	// world s
		};
		TArray<FProxyWatch> Proxies;
		double LaunchedAt = -1.0;
		TWeakObjectPtr<UPrimitiveComponent> HitBody;	// clockhit: the crate driven into the clock
		double HitTraceAt = -1.0;

		void SpawnProxies(UWorld* InWorld, const TArray<FLeverTestProxy>& List)
		{
			for (const FLeverTestProxy& Proxy : List)
			{
				ACargoCrate* Crate = Proxy.bReal ? LeverTestPlaceReal(InWorld, Proxy) : LeverTestSpawnProxy(InWorld, Proxy);
				if (!Crate)
				{
					continue;
				}
				const int32 Index = Proxies.Num();
				FProxyWatch& Watch = Proxies.AddDefaulted_GetRef();
				Watch.Crate = Crate;
				Watch.Kind = Proxy.Kind;
				// The tie-down's pose rule as it stands (the canoe: StrapAlongHoldMaxDeg 30)
				const AShipInteriorVolume* PoseShip = AShipInteriorVolume::Get(InWorld);
				FText PoseReason;
				const bool bPoseOk = Crate->CanStrapInPose(PoseShip ? PoseShip->GetAftDirection() : FVector::ZeroVector, PoseReason);
				UE_LOG(LogCargoPhysics, Display, TEXT("LEVERTEST proxy %s strap pose at yaw %.0f: %s"), *Proxy.Kind, Proxy.Yaw,
					bPoseOk ? TEXT("strappable") : *PoseReason.ToString());
				Crate->OnHardImpact.AddLambda([this, Index](ACargoCrate*, float Speed)
				{
					if (Proxies.IsValidIndex(Index))
					{
						FProxyWatch& Hit = Proxies[Index];
						const UWorld* HitWorld = Hit.Crate.IsValid() ? Hit.Crate->GetWorld() : nullptr;
						Hit.DentTimes.Add(HitWorld ? HitWorld->GetTimeSeconds() : 0.0);
						if (Hit.Dents++ == 0)
						{
							Hit.FirstDentCmS = Speed;
						}
						UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST proxy %s dent at %.0f cm/s"), *Hit.Kind, Speed);
					}
				});
			}
		}

		void UpdateProxyTilts(double Now)
		{
			for (FProxyWatch& Watch : Proxies)
			{
				const double Tilt = LeverTestTiltDeg(Watch.Crate.Get());
				Watch.MaxTilt = FMath::Max(Watch.MaxTilt, Tilt);
				static const double Marks[4] = { 10.0, 30.0, 60.0, 85.0 };
				while (Watch.TiltMarks < 4 && Tilt >= Marks[Watch.TiltMarks] && LaunchedAt >= 0.0)
				{
					const ACargoCrate* Tilting = Watch.Crate.Get();
					const UPrimitiveComponent* TiltBody = Tilting ? Cast<UPrimitiveComponent>(Tilting->GetRootComponent()) : nullptr;
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST proxy %s tilt %.0f deg at %.2f s after LaunchNow (spin %.0f deg/s, speed %.0f cm/s)"),
						*Watch.Kind, Marks[Watch.TiltMarks], Now - LaunchedAt, TiltBody ? TiltBody->GetPhysicsAngularVelocityInDegrees().Size() : 0.0,
						TiltBody ? TiltBody->GetPhysicsLinearVelocity().Size() : 0.0);
					++Watch.TiltMarks;
				}
				if (Watch.ToppledAt < 0.0 && Tilt > 60.0 && LaunchedAt >= 0.0)
				{
					Watch.ToppledAt = Now - LaunchedAt;
					UE_LOG(LogCargoPhysics, Display, TEXT("LEVERTEST proxy %s toppled %.2f s after LaunchNow"), *Watch.Kind, Watch.ToppledAt);
				}
			}
		}

		void FinishShove(double Now)
		{
			bool bPass = Proxies.Num() > 0;
			FString Detail;
			for (const FProxyWatch& Watch : Proxies)
			{
				const ACargoCrate* Crate = Watch.Crate.Get();
				const double Tilt = LeverTestTiltDeg(Crate);
				const FVector At = Crate ? Crate->GetActorLocation() : FVector::ZeroVector;
				// The clock must stand on its own and topple in the shove (with a dent)
				const bool bExpectTopple = Watch.Kind == TEXT("Clock");
				const bool bStood = Watch.StandingTilt >= 0.0 && Watch.StandingTilt < 5.0;
				const bool bToppled = Watch.ToppledAt >= 0.0;	// past 60 degrees at some point (it may end leaning on a seat)
				// Its topple's dents: from a second before it passed 60 degrees (the topple dent comes at the tipping point)
				// to LeverTestToppleDentSeconds after (the landing came 0.67 s after, 14d editor round)
				int32 ToppleDents = 0;
				for (const double DentAt : Watch.DentTimes)
				{
					const double SinceTopple = DentAt - (LaunchedAt + Watch.ToppledAt);
					ToppleDents += bToppled && SinceTopple >= -1.0 && SinceTopple <= LeverTestToppleDentSeconds ? 1 : 0;
				}
				if (bExpectTopple && Case.bHitAfterShove)
				{
					// One dent in the shove, then the crate driven into it is a separate hit: exactly one more
					bPass &= bStood && bToppled && Watch.DentsBeforeHit == 1 && Watch.Dents == 2;
					Detail += FString::Printf(TEXT(" %d dent(s) in the shove, %d from %s driven in at %.0f cm/s;"), Watch.DentsBeforeHit,
						Watch.Dents - FMath::Max(Watch.DentsBeforeHit, 0), LeverTestHitterId, LeverTestHitSpeedCmS);
				}
				else if (bExpectTopple)
				{
					// One topple, one dent: its landing, and its slide into fixtures on the way there or after it, are part of it
					// (one shove, one dent). The dent may come from a fixture seconds before it falls (the door latch, 2P), so
					// ToppleDents is only reported. Only something else driven into it could dent it again; nothing is here.
					bPass &= bStood && bToppled && Watch.Dents == 1;
				}
				Detail += FString::Printf(TEXT(" %s: stood %.0f deg before launch, %s (now %.0f deg, max %.0f), %d dent(s)%s, %d in its topple, at (%.0f,%.0f)"),
					*Watch.Kind, Watch.StandingTilt, bToppled ? *FString::Printf(TEXT("TOPPLED %.2f s after LaunchNow"), Watch.ToppledAt) : TEXT("upright"),
					Tilt, Watch.MaxTilt, Watch.Dents, Watch.Dents > 0 ? *FString::Printf(TEXT(" (first %.0f cm/s)"), Watch.FirstDentCmS) : TEXT(""), ToppleDents,
					At.X, At.Y);
			}
			Finish(FString::Printf(TEXT("LEVERTEST %s %s%s"), *Case.Name, bPass ? TEXT("PASS") : TEXT("FAIL"), *Detail), bPass);
		}

		/** clockhit: the loose crate put LeverTestHitGapCm aft of the lying clock and sent into it. False if it can't. */
		bool StartHit(UWorld* InWorld)
		{
			const FProxyWatch* Clock = Proxies.FindByPredicate([](const FProxyWatch& Watch) { return Watch.Kind == TEXT("Clock") && Watch.Crate.IsValid(); });
			AActor* Hitter = LeverTestFindItem(InWorld, LeverTestHitterId);
			UPrimitiveComponent* HitterBody = LeverTestBody(Hitter);
			const UPrimitiveComponent* ClockBody = Clock ? Cast<UPrimitiveComponent>(Clock->Crate->GetRootComponent()) : nullptr;
			if (!ClockBody || !HitterBody || !HitterBody->IsSimulatingPhysics())
			{
				return false;
			}
			for (FProxyWatch& Watch : Proxies)
			{
				Watch.DentsBeforeHit = Watch.Dents;
			}
			// Unturned first (its bounds are then its own size), out of the way above the hold
			Hitter->SetActorLocationAndRotation(FVector(0.0, -1000.0, 2000.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			const FVector HitterHalf = HitterBody->Bounds.BoxExtent;
			// Beside it, on the first side (forward, aft, port, starboard; centred, then 30 cm either way) where it is free
			// LeverTestHitGapCm past the clock's bounds and the first thing a sweep toward the clock meets is the clock: the
			// launch leaves the clock in different places (against the luggage rack, beside strapped C-01)
			const FBox ClockBox = ClockBody->Bounds.GetBox();
			const FVector Middle = ClockBox.GetCenter();
			const FVector Sides[4] = { FVector(0.0, -1.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(-1.0, 0.0, 0.0), FVector(1.0, 0.0, 0.0) };
			FVector From = FVector::ZeroVector;
			FVector Toward = FVector::ZeroVector;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(LeverTestHitSpot), false, Hitter);
			const FCollisionShape HitterShape = FCollisionShape::MakeBox(HitterHalf + FVector(1.0));
			for (int32 Candidate = 0; Candidate < 12 && Toward.IsZero(); ++Candidate)
			{
				const FVector& Side = Sides[Candidate / 3];
				const double Offset = (Candidate % 3 == 0) ? 0.0 : (Candidate % 3 == 1 ? -30.0 : 30.0);
				const FVector Across(-Side.Y, Side.X, 0.0);
				const double Reach = FMath::Abs(Side.X) * (ClockBox.GetExtent().X + HitterHalf.X) + FMath::Abs(Side.Y) * (ClockBox.GetExtent().Y + HitterHalf.Y);
				const double Height = 40.0 + LeverTestHitLiftCm + HitterHalf.Z;
				const FVector Spot(Middle.X + Side.X * (Reach + LeverTestHitGapCm) + Across.X * Offset,
					Middle.Y + Side.Y * (Reach + LeverTestHitGapCm) + Across.Y * Offset, Height);
				const FVector Aim(Middle.X + Across.X * Offset, Middle.Y + Across.Y * Offset, Height);
				FHitResult First;
				if (InWorld->SweepSingleByChannel(First, Spot, Aim, FQuat::Identity, ECC_PhysicsBody, HitterShape, Params)
					&& !First.bStartPenetrating && First.GetActor() == Clock->Crate.Get())
				{
					From = FVector(Spot.X, Spot.Y, 40.0 + LeverTestHitLiftCm);
					Toward = -Side;
				}
			}
			if (Toward.IsZero())
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("LEVERTEST hit: no free side beside the clock at %s"), *Middle.ToCompactString());
				return false;
			}
			Hitter->SetActorLocationAndRotation(From, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			HitterBody->WakeAllRigidBodies();
			HitterBody->SetPhysicsLinearVelocity(FVector::ZeroVector);
			HitterBody->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			HitterBody->SetPhysicsLinearVelocity(Toward * LeverTestHitSpeedCmS);
			HitBody = HitterBody;
			HitTraceAt = -1.0;
			UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST hit: %s (%.0f kg) from %s at %.0f cm/s toward %s into the clock at %s (bounds %s), %d dent(s) so far"),
				LeverTestHitterId, HitterBody->GetMass(), *From.ToCompactString(), LeverTestHitSpeedCmS, *Toward.ToCompactString(), *Middle.ToCompactString(),
				*ClockBox.GetExtent().ToCompactString(), Clock->Dents);
			return true;
		}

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
				Entry.bProxy = !Item->bCountsOnManifest;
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
					for (const FLeverTestProxy& Proxy : Case.ProxiesBeforeLaunch.Num() > 0 ? Case.ProxiesBeforeLaunch : Case.ProxiesInCruise)
					{
						if (Proxy.bReal)
						{
							Exec(InWorld, *FString::Printf(TEXT("Oversize %s"), *Proxy.Kind));
							break;
						}
					}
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
					SpawnProxies(InWorld, Case.ProxiesBeforeLaunch);
					// A real item placed in Cruise goes up aboard (in the hold, or it is left on the dock), locked where it will start
					for (const FLeverTestProxy& Proxy : Case.ProxiesInCruise)
					{
						if (Proxy.bReal)
						{
							LeverTestPlaceReal(InWorld, Proxy, true);
						}
					}
					Exec(InWorld, TEXT("ReadyToLaunch"));
					Next(ELeverTestStep::Launch, Now);
				}
				break;
			case ELeverTestStep::Launch:
				if (InStep > 2.0)
				{
					TeleportCrewToCabin(InWorld);
					for (FProxyWatch& Watch : Proxies)
					{
						Watch.StandingTilt = LeverTestTiltDeg(Watch.Crate.Get());
					}
					Exec(InWorld, TEXT("CheckSign All"));
					Exec(InWorld, TEXT("LaunchNow"));
					LaunchedAt = Now;
					Next(ELeverTestStep::WaitCruise, Now);
				}
				break;
			case ELeverTestStep::WaitCruise:
			{
				UpdateProxyTilts(Now);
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
				UpdateProxyTilts(Now);
				if (Case.bShoveOnly && InStep > 2.0)
				{
					if (!Case.bHitAfterShove)
					{
						FinishShove(Now);
					}
					else if (StartHit(InWorld))
					{
						Next(ELeverTestStep::Hit, Now);
					}
					else
					{
						Finish(FString::Printf(TEXT("LEVERTEST %s FAIL no clock, or no free %s to drive into it"), *Case.Name, LeverTestHitterId), false);
					}
				}
				else if (!Case.bShoveOnly && InStep > 1.0)
				{
					for (const FLeverTestPlace& Place : Case.InCruise)
					{
						LeverTestPlaceItem(InWorld, Place);
					}
					SpawnProxies(InWorld, Case.ProxiesInCruise);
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
			case ELeverTestStep::Hit:
				UpdateProxyTilts(Now);
				if (const UPrimitiveComponent* Body = HitBody.Get(); Body && Now - HitTraceAt >= 0.1 && InStep < 1.0)
				{
					HitTraceAt = Now;
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST hit trace t %.2f %s at %s v %s"), InStep, LeverTestHitterId,
						*Body->GetComponentLocation().ToCompactString(), *Body->GetPhysicsLinearVelocity().ToCompactString());
				}
				if (InStep > LeverTestHitWatchSeconds)
				{
					FinishShove(Now);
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
						// The heading against the way out (0 = its local X along it: the canoe end-first)
						const double Across = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
							FMath::Abs(FVector::DotProduct(Actor->GetActorForwardVector().GetSafeNormal2D(), DoorOutward)), 0.0, 1.0)));
						UE_LOG(LogCargoPhysics, Display, TEXT("LEVERTEST_BODY %s %s PLANE %.2f s, its X %.0f deg off the way out"), *Case.Name,
							*Entry.Id, Since, Across);
					}
				}
				if (Entry.bProxy && !DoorOutward.IsNearlyZero())
				{
					const UPrimitiveComponent* ProxyBody = LeverTestBody(Actor);
					const FVector ProxyAt = ProxyBody ? ProxyBody->GetCenterOfMass() : Actor->GetActorLocation();
					if (FVector::DotProduct(ProxyAt - DoorPlanePoint, DoorOutward) > 150.0)
					{
						Entry.OutAt = Since;
						UE_LOG(LogCargoPhysics, Display, TEXT("LEVERTEST_BODY %s %s OUT %.2f s (proxy: 150 cm past the door plane)"), *Case.Name, *Entry.Id, Since);
						continue;
					}
				}
				if (bTrace)
				{
					const UPrimitiveComponent* Body = LeverTestBody(Actor);
					const FVector At = Body ? Body->GetCenterOfMass() : Actor->GetActorLocation();
					const FVector Velocity = Body ? Body->GetPhysicsLinearVelocity() : FVector::ZeroVector;
					UE_LOG(LogCargoPhysics, Log, TEXT("LEVERTEST_TRACE %s %s t %.2f at (%.0f,%.0f,%.0f) v (%.0f,%.0f) yaw %.0f tilt %.0f"), *Case.Name, *Entry.Id,
						Since, At.X, At.Y, At.Z, Velocity.X, Velocity.Y, Actor->GetActorRotation().Yaw, LeverTestTiltDeg(Actor));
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
		TEXT("Headless lever (jettison) test on the server: ttm.LeverTest <a|a62|a116|b|c|d22|d43|d64|dil|e|f|clock|clock90|clockr|clockdoor|clockhit|canoe|canoebox|canoel|canoedoor|canoedoor90|canoemid|canoeslide> [quit]. Logs LEVERTEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LeverTestCommand));
}

#endif // !UE_BUILD_SHIPPING
