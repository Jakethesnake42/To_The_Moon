// Copyright Epic Games, Inc. All Rights Reserved.

#include "Repair/ShipRepairComponent.h"
#include "Repair/RepairTool.h"
#include "Repair/PatchPlateTool.h"
#include "Repair/ExtinguisherTool.h"
#include "Repair/RepairToolHome.h"
#include "Repair/RepairSfxSubsystem.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/ShipDamageZoneActor.h"
#include "Damage/ShipZoneActors.h"
#include "Damage/AirLeakComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Physics/CargoCrate.h"
#include "Preflight/TieDownPoint.h"
#include "GameFramework/Character.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerMotionBridge.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/HoldVolume.h"
#include "Flight/ShipPASubsystem.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipFlyDamageTypes.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "ShipRepair"

namespace TTMShipRepairLocal
{
	/** Server tick: the weld, foam and seat checks (s). Fast enough for a smooth weld bar, cheap enough for 2-4 players. */
	const float RepairTickSeconds = 0.05f;

	/** A refusal notice to the same plate's carrier at most this often (s). */
	const double RepairRefusalNoticeSeconds = 2.0;

	/** Foam progress replicates in steps of this (0..1), so a spray does not send a packet every tick. */
	const float RepairFoamStep = 0.05f;

	/** The jet must reach the fire point: a hit this close to it (cm) still counts (the wall behind the flames). */
	const float RepairFoamLineSlackCm = 40.0f;

	/** F5.7: the tie-down point that pops is the one nearest the hold zone actor's popped tie-down, within this (cm). */
	const float RepairRailPointSearchCm = 150.0f;

	/** F5.7: how often the server checks the popped tie-down is clear before its collision turns on (s). */
	const double RepairRailCheckSeconds = 0.1;

	/** F5.7: "a crate sits on the rail": a crate body overlaps this box over the point (half extents, cm). */
	const FVector RepairRailCrateBoxExtent(30.0f, 30.0f, 30.0f);

	/** The clamps' clunk: a felt kick for stuck plates, but it does not peel tape (the clamps lock and the bill reads the
	 *  zones then: a hole taped on approach bills "hole (taped over)", F5.17). */
	const FName RepairDockingClunkSource(TEXT("DockingClunk"));

	/** "/Game/Audio/SFX/SFX_PAChime": /Game/Audio is in DirectoriesToAlwaysCook. */
	const TCHAR* const RepairPAChimePath = TEXT("/Game/Audio/SFX/SFX_PAChime.SFX_PAChime");

	bool RepairIsValidZone(EShipDamageZone Zone)
	{
		return static_cast<int32>(Zone) >= 0 && static_cast<int32>(Zone) < ShipDamage::ZoneCount;
	}

	USoundBase* RepairLoadChime()
	{
		static TSoftObjectPtr<USoundBase> Chime{ FSoftObjectPath(RepairPAChimePath) };
		if (USoundBase* Loaded = Chime.Get())
		{
			return Loaded;
		}
		const FString PackageName = Chime.ToSoftObjectPath().GetLongPackageName();
		return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName) ? Chime.LoadSynchronous() : nullptr;
	}

	APlayerController* RepairHolderController(const ARepairTool* Tool)
	{
		const APawn* Holder = Tool ? Tool->GetHolderPawn() : nullptr;
		return Holder ? Cast<APlayerController>(Holder->GetController()) : nullptr;
	}

	/** "AFT" / "FWD" for an extinguisher, from its bracket's name tag (debug line only). */
	FString RepairToolTag(const ARepairTool* Tool)
	{
		const ARepairToolHome* Home = Tool ? Cast<ARepairToolHome>(Tool->GetHome()) : nullptr;
		return Home && !Home->GetDebugTag().IsEmpty() ? Home->GetDebugTag() : GetNameSafe(Tool);
	}
}

UShipRepairComponent::UShipRepairComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = TTMShipRepairLocal::RepairTickSeconds;
	SetIsReplicatedByDefault(true);

	PASpeaker = LOCTEXT("PASpeaker", "GIBBY (PA)");
	FirstFirePALine = LOCTEXT("PAFirstFire", "Gopher Spacelines reminds you that smoking is not permitted in the cabin. That includes the cabin.");
	FirstWeldPALine = LOCTEXT("PAFirstWeld", "And that's a genuine Gopher Spacelines Temporary Repair. Warranty void if hit.");
	FirstLeakPALine = LOCTEXT("PAFirstLeak", "Folks, that whistling is just the ship saying hello to space. Please keep your hats, and yourselves, away from it.");
	BagPlugPALine = LOCTEXT("PABagPlug", "Our thanks to the passenger who has kindly volunteered their luggage.");
}

UShipRepairComponent* UShipRepairComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UShipRepairComponent>() : nullptr;
}

void UShipRepairComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UShipRepairComponent, Zones);
	DOREPLIFETIME(UShipRepairComponent, Tuning);
	DOREPLIFETIME(UShipRepairComponent, RunSerial);
	DOREPLIFETIME(UShipRepairComponent, WeldsThisRun);
}

bool UShipRepairComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void UShipRepairComponent::BeginPlay()
{
	Super::BeginPlay();

	Zones.SetNum(ShipDamage::ZoneCount);
	FoamSeconds.Init(0.0f, ShipDamage::ZoneCount);
	FireMoodClock.Init(0.0f, ShipDamage::ZoneCount);
	RelightAt.Init(0.0, ShipDamage::ZoneCount);
	const UWorld* World = GetWorld();
	BeginPlayTime = World ? World->GetRealTimeSeconds() : 0.0;

	if (HasServerAuthority())
	{
		TiltStream.Initialize(FMath::Rand());
		LoadTuning(EMissionRunType::Cargo);
		TryBindEvents();
	}
}

void UShipRepairComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Owner = GetOwner())
	{
		if (UMissionDirectorComponent* Director = Owner->FindComponentByClass<UMissionDirectorComponent>())
		{
			Director->OnMissionStarted.RemoveDynamic(this, &UShipRepairComponent::HandleMissionStarted);
			Director->OnPhaseChanged.RemoveDynamic(this, &UShipRepairComponent::HandlePhaseChanged);
		}
		if (UShipDamageComponent* Damage = Owner->FindComponentByClass<UShipDamageComponent>())
		{
			Damage->OnZoneHit.Remove(ZoneHitHandle);
		}
		if (UAsteroidFieldComponent* Field = Owner->FindComponentByClass<UAsteroidFieldComponent>())
		{
			Field->OnRockContact.RemoveDynamic(this, &UShipRepairComponent::HandleRockContact);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UShipRepairComponent::TryBindEvents()
{
	AActor* Owner = GetOwner();
	if (!Owner || !HasServerAuthority())
	{
		return;
	}
	if (!bDamageBound)
	{
		// Bound only once both are there; until then this retries every server tick (each binding at most once)
		UMissionDirectorComponent* Director = Owner->FindComponentByClass<UMissionDirectorComponent>();
		if (Director)
		{
			Director->OnMissionStarted.AddUniqueDynamic(this, &UShipRepairComponent::HandleMissionStarted);
			Director->OnPhaseChanged.AddUniqueDynamic(this, &UShipRepairComponent::HandlePhaseChanged);
		}
		UShipDamageComponent* Damage = Owner->FindComponentByClass<UShipDamageComponent>();
		if (Damage && !ZoneHitHandle.IsValid())
		{
			ZoneHitHandle = Damage->OnZoneHit.AddUObject(this, &UShipRepairComponent::HandleZoneHit);
		}
		bDamageBound = Director != nullptr && Damage != nullptr;
	}
	if (!bFieldBound)
	{
		if (UAsteroidFieldComponent* Field = Owner->FindComponentByClass<UAsteroidFieldComponent>())
		{
			Field->OnRockContact.AddDynamic(this, &UShipRepairComponent::HandleRockContact);
			bFieldBound = true;
		}
	}
	if (!bMotionBound)
	{
		// Ship motion kicks the crew feel (launch jolt, docking clunk, a hard kick) pop a stuck plate. Bank sway and near
		// misses do not: a stuck plate is only meant to need a hand when the ship really jumps. The docking brake is a
		// gentle scripted manoeuvre: it neither peels tape nor pops a plate, so a hole taped on approach reaches the
		// yard as "open hole (taped over)" (2-player test B1).
		TWeakObjectPtr<UShipRepairComponent> WeakThis(this);
		bMotionBound = TTMPassengerMotionBridge::BindShipMotionImpulse(this, this,
			[WeakThis](TTMPassengerMotionBridge::EPaxImpulseKind Kind, const FVector& Direction, float Strength)
			{
				using EKind = TTMPassengerMotionBridge::EPaxImpulseKind;
				UShipRepairComponent* Self = WeakThis.Get();
				if (Self && (Kind == EKind::LaunchJolt || Kind == EKind::DockingClunk || Kind == EKind::Kick || Kind == EKind::RockHit))
				{
					Self->NotifyFeltKick(Kind == EKind::DockingClunk ? TTMShipRepairLocal::RepairDockingClunkSource : FName(TEXT("ShipMotion")));
				}
			});
	}
}

void UShipRepairComponent::LoadTuning(EMissionRunType RunType)
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	Tuning = Template->RepairTuning;
	Tuning.StuckTiltMaxDeg = FMath::Max(Tuning.StuckTiltMinDeg, Tuning.StuckTiltMaxDeg);
}

void UShipRepairComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// Per-mission reset (Docs/Gotchas.md): tools home and full, lost tools replaced, every job cleared
	LoadTuning(RunType);
	TiltStream.Initialize(FMath::Rand());
	WeldsThisRun = 0;
	RunSerial = RunSerial == MAX_uint8 ? 1 : RunSerial + 1;
	ResetAllTools(TEXT("mission start"));
	ResetZones();
	MarkDirty();
}

void UShipRepairComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority() || NewPhase != EMissionPhase::Launch)
	{
		return;
	}
	// Lift-off: a tool on the dock stays there (the ground crew keeps it); a tool in someone's hands goes with them
	bool bKnown = false;
	TTMShipMotionBridge::IsPointInShip(this, FVector::ZeroVector, bKnown);
	const UWorld* World = GetWorld();
	bool bHasHold = false;
	for (TActorIterator<AHoldVolume> It(World); It && !bHasHold; ++It)
	{
		bHasHold = true;
	}
	if (!bKnown && !bHasHold)
	{
		UE_LOG(LogShipRepair, Warning, TEXT("[Repair] Lift-off tool check skipped: no ship interior or hold volume."));
		return;
	}
	for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
	{
		ARepairTool* Tool = Weak.Get();
		if (!Tool || Tool->IsLost() || Tool->IsUsedUp() || Tool->IsSecured() || Tool->GetHolderPawn())
		{
			continue;	// on a hook, seated, held, or already gone
		}
		const FVector Where = Tool->GetActorLocation();
		bool bInside = TTMShipMotionBridge::IsPointInShip(this, Where, bKnown);
		for (TActorIterator<AHoldVolume> It(World); It && !bInside; ++It)
		{
			bInside = It->ContainsPoint(Where);
		}
		if (!bInside)
		{
			Tool->MarkLost(TEXT("left on the dock at lift-off"), ERepairToolLoss::LeftOnDock);
		}
	}
}

void UShipRepairComponent::ResetZones()
{
	// The one-shot serials carry over (a reset to 0 would read as a weld or a pop on every machine)
	TArray<FShipZoneRepairNetState> Old = Zones;
	Zones.Reset();
	Zones.SetNum(ShipDamage::ZoneCount);
	for (int32 Index = 0; Index < Zones.Num() && Index < Old.Num(); ++Index)
	{
		Zones[Index].WeldDoneSerial = Old[Index].WeldDoneSerial;
		Zones[Index].PlatePopSerial = Old[Index].PlatePopSerial;
	}
	FoamSeconds.Init(0.0f, ShipDamage::ZoneCount);
	FireMoodClock.Init(0.0f, ShipDamage::ZoneCount);
	FoamMoodNextTime.Reset();
	WeldedPlates.Reset();
	RelightAt.Init(0.0, ShipDamage::ZoneCount);
	SmackLockoutUntil.Reset();
}

void UShipRepairComponent::ResetAllTools(const TCHAR* Why)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// Homes first: they replace tools that are gone (destroyed) and send theirs home
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<ARepairToolHome> It(World); It; ++It)
		{
			It->ResetTools(Why);
		}
	}
	// Tools without a home (placed by hand in a test level) are just refilled and dropped out of hands
	for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
	{
		ARepairTool* Tool = Weak.Get();
		if (Tool && !Tool->GetHome())
		{
			Tool->ReturnHome(Why);
			Tool->Refill();
		}
	}
	// The hook grab rule last, now and on the next tick: the air leak's MissionStarted reset may run after this one and
	// put back a plugged plate's earlier rule (a plate seated on a hole: grab keeps the lock), leaving it stuck on its hook
	ReapplyHookGrabRules();
	bReapplyGrabRulesNextTick = true;
}

void UShipRepairComponent::ReapplyHookGrabRules()
{
	if (!HasServerAuthority())
	{
		return;
	}
	for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
	{
		ARepairTool* Tool = Weak.Get();
		if (!Tool || Tool->IsUsedUp() || Tool->IsLost() || !Tool->IsOnHook())
		{
			continue;
		}
		Tool->SetGrabReleasesLock(true);	// a grab takes it off its hook
		if (APatchPlateTool* Plate = Cast<APatchPlateTool>(Tool))
		{
			Plate->SetGrabKeepsLock(false);	// the seated plate's brace rule ends on the hook
		}
	}
}

void UShipRepairComponent::RegisterTool(ARepairTool* Tool)
{
	if (Tool)
	{
		Tools.AddUnique(Tool);
	}
}

void UShipRepairComponent::UnregisterTool(ARepairTool* Tool)
{
	Tools.RemoveAll([Tool](const TWeakObjectPtr<ARepairTool>& Weak) { return !Weak.IsValid() || Weak.Get() == Tool; });
	for (FShipZoneRepairNetState& State : Zones)
	{
		if (State.Plate == Tool)
		{
			State.Plate = nullptr;
			State.PlateSeat = EPatchPlateSeat::None;
			State.bWelding = false;
		}
	}
}

void UShipRepairComponent::MarkDirty()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

const FShipZoneRepairNetState& UShipRepairComponent::GetZoneRepair(EShipDamageZone Zone) const
{
	static const FShipZoneRepairNetState Empty;
	const int32 Index = static_cast<int32>(Zone);
	return Zones.IsValidIndex(Index) ? Zones[Index] : Empty;
}

bool UShipRepairComponent::IsLeakSuppressed(EShipDamageZone Zone) const
{
	const FShipZoneRepairNetState& State = GetZoneRepair(Zone);
	if (State.PlateSeat != EPatchPlateSeat::None && State.Plate)
	{
		return true;
	}
	return IsZoneTaped(Zone);
}

bool UShipRepairComponent::IsZoneTaped(EShipDamageZone Zone) const
{
	const FShipZoneRepairNetState& State = GetZoneRepair(Zone);
	if (!State.bTaped)
	{
		return false;
	}
	return State.TapeEndServerTime <= 0.0 || GetServerNow() < State.TapeEndServerTime;
}

double UShipRepairComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

float UShipRepairComponent::GetTapeSecondsLeft(EShipDamageZone Zone) const
{
	if (!IsZoneTaped(Zone))
	{
		return -1.0f;
	}
	const FShipZoneRepairNetState& State = GetZoneRepair(Zone);
	return State.TapeEndServerTime <= 0.0 ? Tuning.TapeLastsSeconds : FMath::Max(0.0f, static_cast<float>(State.TapeEndServerTime - GetServerNow()));
}

bool UShipRepairComponent::IsTapeFluttering(EShipDamageZone Zone) const
{
	const float Left = GetTapeSecondsLeft(Zone);
	return Left >= 0.0f && Left <= Tuning.TapeFlutterSeconds;
}

FText UShipRepairComponent::GetJobRefusal(EShipDamageZone Zone, bool bFireBlocks) const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		return FText::GetEmpty();
	}
	if (Damage->IsBillFrozen())
	{
		return LOCTEXT("RefuseBillFrozen", "[Ship] The yard has it now (the bill's already sent).");
	}
	if (bFireBlocks && Damage->GetZoneState(Zone).bOnFire)
	{
		return LOCTEXT("RefuseTooHot", "[Ship] Too hot! Put the fire out first.");
	}
	return FText::GetEmpty();
}

FText UShipRepairComponent::GetHoleCoverRefusal(EShipDamageZone Zone) const
{
	const FText Refusal = GetJobRefusal(Zone, true);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	const UAirLeakComponent* Leak = UAirLeakComponent::Get(this);
	if (Leak && Leak->IsZonePlugged(Zone))
	{
		return LOCTEXT("RefusePlugged", "[Ship] Something's in the way (pull it off the hole first).");
	}
	return FText::GetEmpty();
}

FText UShipRepairComponent::GetTapeRefusal(EShipDamageZone Zone, const ARepairTool* Roll) const
{
	const FText Refusal = GetHoleCoverRefusal(Zone);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	if (GetZoneRepair(Zone).PlateSeat != EPatchPlateSeat::None)
	{
		return LOCTEXT("RefuseTapePlate", "[Ship] There's a plate on it: weld that.");
	}
	if (IsZoneTaped(Zone) && !IsTapeFluttering(Zone))
	{
		return LOCTEXT("RefuseTapeHolding", "[Ship] Already taped. It holds (for now).");
	}
	if (Roll && Roll->GetCharge() <= 0.0f)
	{
		return LOCTEXT("RefuseTapeEmpty", "[Ship] The roll's empty. Weld it instead (the locker refills at the depot).");
	}
	return FText::GetEmpty();
}

EJunctionBoxAction UShipRepairComponent::GetBoxActionFor(const APawn* Pawn) const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		return EJunctionBoxAction::None;
	}
	switch (Damage->GetZoneState(EShipDamageZone::EngineBay).State)
	{
	case EShipZoneState::Holed:
		if (GetZoneRepair(EShipDamageZone::EngineBay).bFuseReseated)
		{
			return EJunctionBoxAction::Shut;
		}
		return ARepairTool::GetHeldToolOfKind(Pawn, ERepairToolKind::Wrench) ? EJunctionBoxAction::Reseat : EJunctionBoxAction::Smack;
	case EShipZoneState::Dented:
		return EJunctionBoxAction::Smack;	// "It's fine. Probably."
	default:
		return EJunctionBoxAction::None;
	}
}

FText UShipRepairComponent::GetBoxRefusal(EJunctionBoxAction Action, const APlayerController* User) const
{
	if (Action == EJunctionBoxAction::None)
	{
		return LOCTEXT("RefuseBoxFine", "[Ship] The junction box is fine.");
	}
	const FText Refusal = GetJobRefusal(EShipDamageZone::EngineBay, true);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	if (Action == EJunctionBoxAction::Smack && User && HasServerAuthority())
	{
		const double* Until = SmackLockoutUntil.Find(const_cast<APlayerController*>(User));
		const UWorld* World = GetWorld();
		if (Until && World && World->GetTimeSeconds() < *Until)
		{
			// Only a Holed box zaps; a Dented one just rang
			const UShipDamageComponent* BoxDamage = UShipDamageComponent::Get(this);
			if (BoxDamage && BoxDamage->GetZoneState(EShipDamageZone::EngineBay).State == EShipZoneState::Dented)
			{
				return LOCTEXT("RefuseSmackRinging", "[Ship] It's still ringing. Give it a second.");
			}
			return LOCTEXT("RefuseSmackLockout", "[Ship] Your antennae are still buzzing. Someone else try!");
		}
	}
	return FText::GetEmpty();
}

bool UShipRepairComponent::IsTieDownPopped(const AActor* Point)
{
	const UShipRepairComponent* Repair = Point ? Get(Point) : nullptr;
	if (!Repair)
	{
		return false;
	}
	const FShipZoneRepairNetState& Hold = Repair->GetZoneRepair(EShipDamageZone::CargoHold);
	return Hold.bRailPopped && Hold.RailPoint == Point;
}

bool UShipRepairComponent::IsCrateOnRail(const AActor* Point)
{
	using namespace TTMShipRepairLocal;

	UWorld* World = Point ? Point->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairRailCrate), false, Point);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Point->GetActorLocation() + FVector(0.0f, 0.0f, RepairRailCrateBoxExtent.Z), FQuat::Identity, Objects,
		FCollisionShape::MakeBox(RepairRailCrateBoxExtent), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AActor* Actor = Overlap.GetActor();
		if (!Actor || Actor->IsA<ARepairTool>())
		{
			continue;	// a wrench lying on it is not a crate
		}
		if (Actor->IsA<ACargoCrate>() || Actor->FindComponentByClass<UCargoItemComponent>())
		{
			return true;
		}
	}
	return false;
}

FText UShipRepairComponent::GetRailBoltRefusal(const AActor* Point, const APawn* Pawn) const
{
	if (!IsTieDownPopped(Point))
	{
		return LOCTEXT("RefuseRailFine", "[Ship] The rail is fine.");
	}
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (Damage && Damage->IsBillFrozen())
	{
		return LOCTEXT("RefuseRailBill", "[Ship] The yard has it now (the bill's already sent).");
	}
	if (!ARepairTool::GetHeldToolOfKind(Pawn, ERepairToolKind::Wrench))
	{
		return LOCTEXT("RefuseRailWrench", "[Ship] Needs the wrench (repair locker).");
	}
	if (IsCrateOnRail(Point))
	{
		return LOCTEXT("RefuseRailCrate", "[Ship] Move the crate off the rail.");
	}
	return FText::GetEmpty();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: events

void UShipRepairComponent::HandleZoneHit(EShipDamageZone Zone, EShipHitSeverity Severity, FName Source)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// F5.5: any hit anywhere on the ship peels every tape. F5.4: a new hit on a zone knocks its plate off and starts the
	// weld again (and pops the engine bay's fuse out again)
	const FString Why = FString::Printf(TEXT("new hit (%s)"), *Source.ToString());
	PeelAllTape(*Why);
	ResetZoneJob(Zone, *Why);

	// F5.7: the first hit that leaves the hold Dented or Holed pops a tie-down
	const UShipDamageComponent* HitDamage = UShipDamageComponent::Get(this);
	if (Zone == EShipDamageZone::CargoHold && HitDamage)
	{
		const EShipZoneState HoldState = HitDamage->GetZoneState(Zone).State;
		if (HoldState == EShipZoneState::Dented || HoldState == EShipZoneState::Holed)
		{
			PopRail(*Why);
		}
	}

	// A welded patch that popped (Patched -> Holed) drops its plate, usable again ("WARRANTY VOID IF HIT")
	TWeakObjectPtr<APatchPlateTool> Welded;
	if (WeldedPlates.RemoveAndCopyValue(Zone, Welded) && Welded.IsValid())
	{
		const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
		const AShipDamageZoneActor* ZoneActor = AShipDamageZoneActor::FindZoneActor(this, Zone);
		if (Damage && ZoneActor && Damage->GetZoneState(Zone).State == EShipZoneState::Holed)
		{
			Welded->PopOffWeldedPatch(ZoneActor->GetHoleWorldTransform());
			if (Zones.IsValidIndex(static_cast<int32>(Zone)))
			{
				++Zones[static_cast<int32>(Zone)].PlatePopSerial;	// it clangs across the floor too
				MarkDirty();
			}
			UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s welded patch popped: %s is back on the floor."), ShipDamage::GetZoneId(Zone), *Welded->GetName());
		}
	}
	NotifyFeltKick(Source);
}

void UShipRepairComponent::HandleRockContact(const FAsteroidContactEvent& Contact)
{
	// Hits arrive through HandleZoneHit; a glancing blow is still a kick the crew feels
	if (HasServerAuthority() && Contact.Kind == EAsteroidContactKind::Glancing)
	{
		NotifyFeltKick(FName(TEXT("RockGlancing")));
	}
}

void UShipRepairComponent::NotifyFeltKick(FName Source)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// F5.5: any felt kick peels the tape (not the clamps' clunk: the yard reads the bill then)
	if (Source != TTMShipRepairLocal::RepairDockingClunkSource)
	{
		PeelAllTape(*FString::Printf(TEXT("felt kick %s"), *Source.ToString()));
	}
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		FShipZoneRepairNetState& State = Zones[Index];
		APatchPlateTool* Plate = Cast<APatchPlateTool>(State.Plate);
		// A stuck plate under the tack point pops; one held square or tacked stays
		if (Plate && State.PlateSeat == EPatchPlateSeat::Stuck && State.WeldProgress < Tuning.TackedFraction)
		{
			Plate->KnockOff(FVector::ZeroVector, *FString::Printf(TEXT("felt kick %s, weld %.0f%%"), *Source.ToString(), State.WeldProgress * 100.0f));
		}
	}
}

void UShipRepairComponent::ResetZoneJob(EShipDamageZone Zone, const TCHAR* Why)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!Zones.IsValidIndex(Index))
	{
		return;
	}
	FShipZoneRepairNetState& State = Zones[Index];
	if (APatchPlateTool* Plate = Cast<APatchPlateTool>(State.Plate))
	{
		Plate->KnockOff(FVector::ZeroVector, Why);	// clears State.Plate through NotePlateRemoved
	}
	if (State.WeldProgress > 0.0f || State.bTaped || State.bFuseReseated)
	{
		UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s job reset (%s): weld %.0f%% -> 0%s%s."), ShipDamage::GetZoneId(Zone), Why, State.WeldProgress * 100.0f,
			State.bTaped ? TEXT(", tape off") : TEXT(""), State.bFuseReseated ? TEXT(", fuse out again") : TEXT(""));
	}
	State.WeldProgress = 0.0f;
	State.bWelding = false;
	State.bTaped = false;
	State.TapeEndServerTime = 0.0;
	State.bFuseReseated = false;
	MarkDirty();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: tape (F5.5)

bool UShipRepairComponent::ServerTapeHole(EShipDamageZone Zone, APlayerController* By, const TCHAR* Source)
{
	const int32 Index = static_cast<int32>(Zone);
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!HasServerAuthority() || !Damage || !Zones.IsValidIndex(Index) || !ShipRepair::HasPlateJob(Zone)
		|| Damage->GetZoneState(Zone).State != EShipZoneState::Holed)
	{
		return false;
	}
	ARepairTool* Roll = By ? ARepairTool::GetHeldToolOfKind(By->GetPawn(), ERepairToolKind::DuctTape) : nullptr;
	if (By && !Roll)
	{
		return false;
	}
	const FText Refusal = GetTapeRefusal(Zone, Roll);
	if (!Refusal.IsEmpty())
	{
		if (By)
		{
			By->ClientMessage(Refusal.ToString());
		}
		return false;
	}
	if (Roll)
	{
		Roll->SpendCharge(1.0f);
	}
	FShipZoneRepairNetState& State = Zones[Index];
	State.bTaped = true;
	State.TapeEndServerTime = GetServerNow() + Tuning.TapeLastsSeconds;
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s taped by %s (%s): holds %.0f s%s."), ShipDamage::GetZoneId(Zone),
		*GetNameSafe(By ? By->PlayerState.Get() : nullptr), Source, Tuning.TapeLastsSeconds,
		Roll ? *FString::Printf(TEXT(", roll %.0f/%.0f left"), Roll->GetCharge(), Roll->GetMaxCharge()) : TEXT(""));
	MarkDirty();
	return true;
}

void UShipRepairComponent::PeelTape(EShipDamageZone Zone, const TCHAR* Why)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index) || !Zones[Index].bTaped)
	{
		return;
	}
	// After the clamps the bill is read and nothing changes any more (the yard takes the tape off)
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (Damage && Damage->IsBillFrozen() && FCString::Strstr(Why, TEXT("NoTape")) == nullptr)
	{
		return;
	}
	Zones[Index].bTaped = false;
	Zones[Index].TapeEndServerTime = 0.0;
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s tape peeled (%s)."), ShipDamage::GetZoneId(Zone), Why);
	MarkDirty();
}

void UShipRepairComponent::PeelAllTape(const TCHAR* Why)
{
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		PeelTape(ShipDamage::ZoneFromIndex(Index), Why);
	}
}

void UShipRepairComponent::TickTapeAndBox()
{
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const UWorld* World = GetWorld();
	if (!Damage || !World)
	{
		return;
	}
	const double ServerNow = GetServerNow();
	const double Now = World->GetTimeSeconds();
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		FShipZoneRepairNetState& State = Zones[Index];
		const FShipZoneNetState ZoneState = Damage->GetZoneState(Zone);
		if (State.bTaped)
		{
			if (ZoneState.State != EShipZoneState::Holed)
			{
				// Welded, riveted or set by a debug command: the tape went with it (no peel)
				State.bTaped = false;
				State.TapeEndServerTime = 0.0;
				MarkDirty();
			}
			else if (State.TapeEndServerTime > 0.0 && ServerNow >= State.TapeEndServerTime)
			{
				PeelTape(Zone, TEXT("60 s up"));
			}
		}
		if (State.bFuseReseated && ZoneState.State != EShipZoneState::Holed)
		{
			State.bFuseReseated = false;
			MarkDirty();
		}

		// F5.6 Should: the box's sparks relight a fire put out while the fuse is still out
		if (RelightAt.IsValidIndex(Index) && RelightAt[Index] > 0.0 && Now >= RelightAt[Index])
		{
			RelightAt[Index] = 0.0;
			if (ZoneState.State == EShipZoneState::Holed && !ZoneState.bOnFire && !State.bFuseReseated && !Damage->IsBillFrozen())
			{
				UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s: the junction box sparks relit the fire."), ShipDamage::GetZoneId(Zone));
				Damage->SetZoneOnFire(Zone, true, FName(TEXT("BoxSparks")));
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the junction box (F5.6)

bool UShipRepairComponent::ServerBoxAction(EJunctionBoxAction Action, APlayerController* By)
{
	if (!HasServerAuthority() || !By)
	{
		return false;
	}
	// The box may have changed during the hold (someone else got there first)
	if (GetBoxActionFor(By->GetPawn()) != Action)
	{
		return false;
	}
	const FText Refusal = GetBoxRefusal(Action, By);
	if (!Refusal.IsEmpty())
	{
		By->ClientMessage(Refusal.ToString());
		return false;
	}
	switch (Action)
	{
	case EJunctionBoxAction::Reseat:	return ReseatFuse(*FString::Printf(TEXT("wrench, %s"), *GetNameSafe(By->PlayerState.Get())));
	case EJunctionBoxAction::Shut:		return ShutBox(*FString::Printf(TEXT("shut by %s"), *GetNameSafe(By->PlayerState.Get())));
	case EJunctionBoxAction::Smack:		Smack(By); return true;
	default:							return false;
	}
}

bool UShipRepairComponent::ReseatFuse(const TCHAR* Source)
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const int32 Index = static_cast<int32>(EShipDamageZone::EngineBay);
	if (!HasServerAuthority() || !Damage || !Zones.IsValidIndex(Index) || Damage->GetZoneState(EShipDamageZone::EngineBay).State != EShipZoneState::Holed)
	{
		return false;
	}
	Zones[Index].bFuseReseated = true;
	if (RelightAt.IsValidIndex(Index))
	{
		RelightAt[Index] = 0.0;	// the sparks stopped: nothing to relight it
	}
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] EngineBay fuse reseated (%s): sparks off, shut the box."), Source);
	MarkDirty();
	return true;
}

bool UShipRepairComponent::ShutBox(const TCHAR* Source)
{
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const int32 Index = static_cast<int32>(EShipDamageZone::EngineBay);
	if (!HasServerAuthority() || !Damage || !Zones.IsValidIndex(Index) || Damage->GetZoneState(EShipDamageZone::EngineBay).State != EShipZoneState::Holed)
	{
		return false;
	}
	Zones[Index].bFuseReseated = false;
	if (RelightAt.IsValidIndex(Index))
	{
		RelightAt[Index] = 0.0;
	}
	const bool bPatched = Damage->SetZoneState(EShipDamageZone::EngineBay, EShipZoneState::Patched, FName(TEXT("JunctionBox")));
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] EngineBay junction box reset (%s): %s."), Source, bPatched ? TEXT("Patched") : TEXT("no change"));
	MarkDirty();
	return bPatched;
}

void UShipRepairComponent::Smack(APlayerController* By)
{
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	APawn* Pawn = By ? By->GetPawn() : nullptr;
	if (!HasServerAuthority() || !Damage || !Pawn)
	{
		return;
	}
	const FString Name = GetNameSafe(By->PlayerState.Get());
	if (Damage->GetZoneState(EShipDamageZone::EngineBay).State != EShipZoneState::Holed)
	{
		// Dented: a hollow bonk and nothing else (the same lockout, so a held E cannot flood the bonk)
		SmackLockoutUntil.Add(By, GetWorld()->GetTimeSeconds() + Tuning.SmackLockoutSeconds);
		By->ClientMessage(LOCTEXT("SmackDented", "[Ship] BONK. It's fine. Probably.").ToString());
		MulticastBoxSmack(false, true, Pawn, FVector::ZeroVector);
		return;
	}
	if (TiltStream.FRand() < Tuning.SmackWorkChance)
	{
		UE_LOG(LogShipRepair, Log, TEXT("[Repair] EngineBay smacked by %s: it worked."), *Name);
		MulticastBoxSmack(true, false, Pawn, FVector::ZeroVector);
		ShutBox(*FString::Printf(TEXT("smacked by %s"), *Name));
		return;
	}

	// ZAP: shoved back, drops what it holds, can't smack again for a moment (anyone else can)
	SmackLockoutUntil.Add(By, GetWorld()->GetTimeSeconds() + Tuning.SmackLockoutSeconds);
	if (UGrabberComponent* Grabber = Pawn->FindComponentByClass<UGrabberComponent>())
	{
		Grabber->ForceRelease(EGrabReleaseReason::Dropped);
	}
	const AShipDamageZoneActor* Box = AShipDamageZoneActor::FindZoneActor(this, EShipDamageZone::EngineBay);
	FVector Away = Box ? Pawn->GetActorLocation() - Box->GetHoleWorldTransform().GetLocation() : -Pawn->GetActorForwardVector();
	Away.Z = 0.0f;
	if (!Away.Normalize())
	{
		Away = -Pawn->GetActorForwardVector();
	}
	const FVector Shove = Away * Tuning.ZapShoveCmS + FVector(0.0f, 0.0f, Tuning.ZapShoveCmS * 0.3f);
	// physics-netcode: a predicted shove (the zapped player's own move takes it, the server applies it on that move)
	if (UToTheMoonCharacterMovementComponent* Movement = Cast<UToTheMoonCharacterMovementComponent>(Pawn->GetMovementComponent()))
	{
		Movement->ShoveCharacter(Shove, TEXT("junction box zap"));
	}
	else if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		Character->LaunchCharacter(Shove, true, true);
	}
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] EngineBay smacked by %s: ZAP (shoved %.0f cm/s, dropped what they held, %.0f s lockout)."),
		*Name, Tuning.ZapShoveCmS, Tuning.SmackLockoutSeconds);
	By->ClientMessage(LOCTEXT("SmackZap", "[Ship] ZAP! Someone else try.").ToString());
	MulticastBoxSmack(false, false, Pawn, Shove);
}

void UShipRepairComponent::MulticastBoxSmack_Implementation(bool bWorked, bool bDented, APawn* Smacker, FVector_NetQuantize10 Shove)
{
	// The shove itself is UToTheMoonCharacterMovementComponent::ShoveCharacter (predicted on the zapped player's own move);
	// launching here as well would shove them twice. Shove stays in the call for the effects.
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (AShipEngineBayZoneActor* Box = Cast<AShipEngineBayZoneActor>(AShipDamageZoneActor::FindZoneActor(this, EShipDamageZone::EngineBay)))
	{
		Box->PlayBoxSmack(bWorked, bDented, Smacker);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the tie-down rail (F5.7)

bool UShipRepairComponent::PopRail(const TCHAR* Why, bool bForce)
{
	using namespace TTMShipRepairLocal;

	const int32 Index = static_cast<int32>(EShipDamageZone::CargoHold);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index))
	{
		return false;
	}
	FShipZoneRepairNetState& Hold = Zones[Index];
	if (!bForce && (Hold.bRailPopped || Hold.bRailBolted))
	{
		return false;	// the first hold hit only (the Should: more pops per hit, is not built)
	}
	// Only where the hold shows a popped tie-down (the cargo level); the passenger level has no tie-downs
	const AShipWallZoneActor* HoldActor = Cast<AShipWallZoneActor>(AShipDamageZoneActor::FindZoneActor(this, EShipDamageZone::CargoHold));
	if (!HoldActor || !HoldActor->UsesPoppedTieDown())
	{
		return false;
	}
	const FVector RailWhere = HoldActor->GetTieDownWorldTransform().GetLocation();
	ATieDownPoint* Point = nullptr;
	double BestDistanceSquared = FMath::Square(static_cast<double>(RepairRailPointSearchCm));
	for (TActorIterator<ATieDownPoint> It(GetWorld()); It; ++It)
	{
		const double DistanceSquared = FVector::DistSquared(It->GetActorLocation(), RailWhere);
		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			Point = *It;
		}
	}
	if (!Point)
	{
		UE_LOG(LogShipRepair, Warning, TEXT("[Repair] Rail pop skipped (%s): no tie-down point within %.0f cm of %s's popped tie-down."),
			Why, RepairRailPointSearchCm, *HoldActor->GetName());
		return false;
	}

	Hold.bRailPopped = true;
	Hold.bRailBolted = false;
	Hold.bRailSolid = false;	// TickRailSolid turns the collision on once the crate has hopped clear
	Hold.RailPoint = Point;
	NextRailCheckTime = 0.0;

	// The crate strapped there comes loose with a small hop (never a throw); physics-netcode may refine the hop
	AActor* Crate = Point->GetStrappedCrate();
	Point->ReleaseStrap(TEXT("tie-down popped"));
	if (ACargoCrate* CrateBody = Cast<ACargoCrate>(Crate))
	{
		// physics-netcode: unlocked here too (Kick is ignored while secured), whatever path the strap release takes
		CrateBody->SetSecured(false);
		CrateBody->Kick(FVector(0.0f, 0.0f, Tuning.RailHopCmS));
	}
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] Hold tie-down %s popped (%s)%s."), *Point->GetName(), Why,
		Crate ? *FString::Printf(TEXT(": %s came loose"), *Crate->GetName()) : TEXT(""));
	MarkDirty();
	return true;
}

bool UShipRepairComponent::BoltRail(const TCHAR* Source)
{
	const int32 Index = static_cast<int32>(EShipDamageZone::CargoHold);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index) || !Zones[Index].bRailPopped)
	{
		return false;
	}
	FShipZoneRepairNetState& Hold = Zones[Index];
	Hold.bRailPopped = false;
	Hold.bRailBolted = true;
	Hold.bRailSolid = false;
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] Hold tie-down %s bolted back (%s)."), *GetNameSafe(Hold.RailPoint), Source);
	MarkDirty();
	return true;
}

void UShipRepairComponent::TickRailSolid(double Now)
{
	using namespace TTMShipRepairLocal;

	const int32 Index = static_cast<int32>(EShipDamageZone::CargoHold);
	if (!Zones.IsValidIndex(Index) || !Zones[Index].bRailPopped || Zones[Index].bRailSolid || Now < NextRailCheckTime)
	{
		return;
	}
	NextRailCheckTime = Now + RepairRailCheckSeconds;
	// The server's overlap test is the only one: every machine's hold actor turns the collision on from bRailSolid
	const AShipWallZoneActor* HoldActor = Cast<AShipWallZoneActor>(AShipDamageZoneActor::FindZoneActor(this, EShipDamageZone::CargoHold));
	if (HoldActor && HoldActor->IsPoppedTieDownClear())
	{
		Zones[Index].bRailSolid = true;
		UE_LOG(LogShipRepair, Log, TEXT("[Repair] Hold popped tie-down is clear: its collision is on."));
		MarkDirty();
	}
}

void UShipRepairComponent::DebugSetTape(EShipDamageZone Zone, bool bTaped, TArray<FString>& OutLines)
{
	if (bTaped)
	{
		const bool bOk = ServerTapeHole(Zone, nullptr, TEXT("ShipDamage Taped"));
		OutLines.Add(FString::Printf(TEXT("%s: %s"), ShipDamage::GetZoneId(Zone), bOk ? TEXT("taped (60 s)")
			: TEXT("not taped (needs a Holed nose, cabin or hold, not burning, nothing plugging it, no plate)")));
	}
	else
	{
		PeelTape(Zone, TEXT("ShipDamage NoTape"));
		OutLines.Add(FString::Printf(TEXT("%s: no tape"), ShipDamage::GetZoneId(Zone)));
	}
}

void UShipRepairComponent::DebugSetRail(bool bPopped, TArray<FString>& OutLines)
{
	const int32 Index = static_cast<int32>(EShipDamageZone::CargoHold);
	if (!Zones.IsValidIndex(Index))
	{
		return;
	}
	if (bPopped)
	{
		OutLines.Add(PopRail(TEXT("ShipDamage Rail"), true) ? FString::Printf(TEXT("hold rail popped at %s"), *GetNameSafe(Zones[Index].RailPoint))
			: FString(TEXT("no rail here (needs the hold zone actor's bUsePoppedTieDown and a tie-down point near it)")));
	}
	else
	{
		Zones[Index].bRailPopped = false;
		Zones[Index].bRailBolted = false;
		Zones[Index].bRailSolid = false;
		Zones[Index].RailPoint = nullptr;
		MarkDirty();
		OutLines.Add(TEXT("hold rail as new"));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: plates

void UShipRepairComponent::NotePlateSeated(EShipDamageZone Zone, APatchPlateTool* Plate, bool bHeldSquare)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index))
	{
		return;
	}
	Zones[Index].Plate = Plate;
	Zones[Index].PlateSeat = bHeldSquare ? EPatchPlateSeat::Held : EPatchPlateSeat::Stuck;
	MarkDirty();
}

void UShipRepairComponent::NotePlateRemoved(EShipDamageZone Zone, APatchPlateTool* Plate)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index) || Zones[Index].Plate != Plate)
	{
		return;
	}
	Zones[Index].Plate = nullptr;
	Zones[Index].PlateSeat = EPatchPlateSeat::None;
	Zones[Index].bWelding = false;
	// Off the wall and loose (KnockOff unlocks it first): the ploink and clang on every machine. Sent home (still
	// locked) or used up by a weld: no pop.
	if (Plate && !Plate->IsSecured() && !Plate->IsUsedUp())
	{
		++Zones[Index].PlatePopSerial;
	}
	MarkDirty();
}

void UShipRepairComponent::NotePlateSquare(EShipDamageZone Zone, bool bHeldSquare)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index) || !Zones[Index].Plate)
	{
		return;
	}
	Zones[Index].PlateSeat = bHeldSquare ? EPatchPlateSeat::Held : EPatchPlateSeat::Stuck;
	MarkDirty();
}

bool UShipRepairComponent::ServerSeatPlate(APatchPlateTool* Plate, EShipDamageZone Zone, bool bHeldSquare)
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const int32 Index = static_cast<int32>(Zone);
	if (!HasServerAuthority() || !Plate || !Damage || !Zones.IsValidIndex(Index) || !ShipRepair::HasPlateJob(Zone)
		|| Plate->IsSeated() || Plate->IsUsedUp() || Plate->IsLost() || Zones[Index].Plate)
	{
		return false;
	}
	if (Damage->GetZoneState(Zone).State != EShipZoneState::Holed || !GetHoleCoverRefusal(Zone).IsEmpty())
	{
		return false;
	}
	const AShipDamageZoneActor* ZoneActor = AShipDamageZoneActor::FindZoneActor(this, Zone);
	if (!ZoneActor)
	{
		return false;
	}
	if (bHeldSquare)
	{
		Plate->SetGrabHoldsSquare(true);
	}
	Plate->SeatOnHole(Zone, ZoneActor->GetPatchSeatWorldTransform(), TiltStream.FRandRange(Tuning.StuckTiltMinDeg, Tuning.StuckTiltMaxDeg)
		* (TiltStream.FRand() < 0.5f ? -1.0f : 1.0f));
	return Plate->IsSeated();
}

void UShipRepairComponent::TickPlateSeats(double Now)
{
	using namespace TTMShipRepairLocal;

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		return;
	}
	// Holed hull zones with a plate job and no plate yet
	TArray<EShipDamageZone, TInlineAllocator<4>> OpenZones;
	TArray<FTransform, TInlineAllocator<4>> Holes;
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (ShipRepair::HasPlateJob(Zone) && !Zones[Index].Plate && Damage->GetZoneState(Zone).State == EShipZoneState::Holed)
		{
			if (const AShipDamageZoneActor* ZoneActor = AShipDamageZoneActor::FindZoneActor(this, Zone))
			{
				OpenZones.Add(Zone);
				Holes.Add(ZoneActor->GetPatchSeatWorldTransform());
			}
		}
	}
	if (OpenZones.Num() == 0)
	{
		return;
	}

	for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
	{
		APatchPlateTool* Plate = Cast<APatchPlateTool>(Weak.Get());
		// Carried or loose plates (not on the hook, not already on a hole, not parked used up)
		if (!Plate || Plate->IsSeated() || Plate->IsSecured() || Plate->IsUsedUp() || Plate->IsLost() || !Plate->CanSeatNow(GetWorld()->GetTimeSeconds()))
		{
			continue;
		}
		for (int32 Slot = 0; Slot < OpenZones.Num(); ++Slot)
		{
			const float SeatAngle = OpenZones[Slot] == EShipDamageZone::Nose ? FMath::Max(Tuning.SeatAngleDeg, Tuning.SeatAngleDegNose) : Tuning.SeatAngleDeg;
			if (!Plate->IsInSeatCone(Holes[Slot], Tuning.SeatDistanceCm, SeatAngle))
			{
				continue;
			}
			const FText Refusal = GetHoleCoverRefusal(OpenZones[Slot]);
			if (!Refusal.IsEmpty())
			{
				// "Too hot!" / "The yard has it now" to whoever is pressing it there, now and then
				double& NextTime = PlateRefusalNoticeTime.FindOrAdd(Plate);
				if (Now >= NextTime)
				{
					NextTime = Now + RepairRefusalNoticeSeconds;
					if (APlayerController* Holder = RepairHolderController(Plate))
					{
						Holder->ClientMessage(Refusal.ToString());
					}
				}
				continue;
			}
			ServerSeatPlate(Plate, OpenZones[Slot], false);
			break;
		}
	}
}

void UShipRepairComponent::TickWelds(float DeltaTime)
{
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		FShipZoneRepairNetState& State = Zones[Index];
		const APatchPlateTool* Plate = Cast<APatchPlateTool>(State.Plate);
		const bool bWelding = Plate && Plate->GetNumWelders() > 0;
		if (bWelding != State.bWelding)
		{
			State.bWelding = bWelding;
			MarkDirty();
		}
		if (!bWelding)
		{
			continue;
		}
		// Held square: WeldSecondsHeld (10 s); stuck crooked: WeldSecondsStuck (20 s). Progress stays on the zone.
		const float Seconds = State.PlateSeat == EPatchPlateSeat::Held ? Tuning.WeldSecondsHeld : Tuning.WeldSecondsStuck;
		State.WeldProgress = FMath::Min(1.0f, State.WeldProgress + DeltaTime / FMath::Max(0.1f, Seconds));
		if (State.WeldProgress >= 1.0f)
		{
			FinishWeld(ShipDamage::ZoneFromIndex(Index), TEXT("Weld"));
		}
	}
}

bool UShipRepairComponent::FinishWeld(EShipDamageZone Zone, const TCHAR* Source)
{
	const int32 Index = static_cast<int32>(Zone);
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!HasServerAuthority() || !Damage || !Zones.IsValidIndex(Index))
	{
		return false;
	}
	// The plate is used up only by a weld that patches a hole. A zone that left Holed under the torch (a debug command,
	// the yard) keeps its plate: knocked off the wall, usable again.
	if (Damage->GetZoneState(Zone).State != EShipZoneState::Holed)
	{
		UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s weld done (%s) but the zone is no longer Holed: no patch, the plate comes off."),
			ShipDamage::GetZoneId(Zone), Source);
		ResetZoneJob(Zone, TEXT("weld done on a zone no longer Holed"));
		return false;
	}
	FShipZoneRepairNetState& State = Zones[Index];
	APatchPlateTool* Plate = Cast<APatchPlateTool>(State.Plate);
	State.Plate = nullptr;
	State.PlateSeat = EPatchPlateSeat::None;
	State.bWelding = false;
	State.WeldProgress = 0.0f;
	State.bTaped = false;	// F5.5: a plate seats over tape; the tape goes when the weld completes
	State.TapeEndServerTime = 0.0;
	const bool bPatched = Damage->SetZoneState(Zone, EShipZoneState::Patched, FName(Source));
	if (bPatched)
	{
		++WeldsThisRun;
		++State.WeldDoneSerial;	// the KA-CLANK and NS_WeldDone on every machine
	}
	if (Plate && bPatched)
	{
		Plate->ConsumeByWeld();
		WeldedPlates.Add(Zone, Plate);
	}
	else if (Plate)
	{
		Plate->KnockOff(FVector::ZeroVector, TEXT("weld did not patch the zone"));
	}
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s welded (%s): %s."), ShipDamage::GetZoneId(Zone), Source, bPatched ? TEXT("Patched") : TEXT("no change"));
	MarkDirty();
	return bPatched;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: fire

void UShipRepairComponent::ApplyJet(AExtinguisherTool* Extinguisher, float DeltaTime, TArray<bool>& InOutSprayed)
{
	using namespace TTMShipRepairLocal;

	FVector Origin;
	FVector Direction;
	if (!Extinguisher || !Extinguisher->GetJet(Origin, Direction))
	{
		return;
	}
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	UWorld* World = GetWorld();
	if (!Damage || !World)
	{
		return;
	}
	const float HalfConeCos = FMath::Cos(FMath::DegreesToRadians(Tuning.FoamConeDeg * 0.5f));
	const APawn* Sprayer = Extinguisher->GetHolderPawn();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairFoamJet), false, Extinguisher);
	Params.AddIgnoredActor(Sprayer);

	// Fires: the jet reaches the base of the flames (inside the cone, or within FoamFireRadiusCm of its centre line)
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (!Damage->GetZoneState(Zone).bOnFire)
		{
			continue;
		}
		const AShipDamageZoneActor* ZoneActor = AShipDamageZoneActor::FindZoneActor(this, Zone);
		if (!ZoneActor)
		{
			continue;
		}
		const FVector FirePoint = ZoneActor->GetFireWorldTransform().GetLocation();
		const FVector ToFire = FirePoint - Origin;
		const float Along = ToFire | Direction;
		if (Along <= 0.0f || Along > Tuning.FoamRangeCm)
		{
			continue;
		}
		const float OffLine = (ToFire - Direction * Along).Size();
		if ((ToFire.GetSafeNormal() | Direction) < HalfConeCos && OffLine > Tuning.FoamFireRadiusCm)
		{
			continue;
		}
		FHitResult Hit;
		Params.AddIgnoredActor(ZoneActor);
		if (World->LineTraceSingleByChannel(Hit, Origin, FirePoint, ECC_Visibility, Params) && Hit.Distance < ToFire.Size() - RepairFoamLineSlackCm)
		{
			continue;
		}
		InOutSprayed[Index] = true;
		FoamSeconds[Index] += DeltaTime;
	}

	// Passengers in the jet: "Hey!" and a mood hit, at most once every MoodFoamCooldownSeconds each. Only passengers
	// aboard (the manifest's ApplyCabinMood test): one at the gate or left behind is not this run's mood.
	const double Now = World->GetTimeSeconds();
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	for (TActorIterator<APassengerCharacter> It(World); It; ++It)
	{
		APassengerCharacter* Passenger = *It;
		if (!Manifest || !Manifest->IsPassengerAboard(Passenger))
		{
			continue;
		}
		const FVector ToPax = Passenger->GetActorLocation() - Origin;
		const float Along = ToPax | Direction;
		if (Along <= 0.0f || Along > Tuning.FoamRangeCm)
		{
			continue;
		}
		const float OffLine = (ToPax - Direction * Along).Size();
		if ((ToPax.GetSafeNormal() | Direction) < HalfConeCos && OffLine > 45.0f)
		{
			continue;
		}
		double& NextTime = FoamMoodNextTime.FindOrAdd(Passenger);
		if (Now < NextTime)
		{
			continue;
		}
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Origin, Passenger->GetActorLocation(), ECC_Visibility, Params) && Hit.GetActor() != Passenger)
		{
			continue;
		}
		NextTime = Now + Tuning.MoodFoamCooldownSeconds;
		Passenger->AddMood(Tuning.MoodFoamed, TEXT("foamed"));
		Passenger->Say(TEXT("Hey!"), EPassengerSpeechTone::Grumble);
		ServerPlaySfx(TEXT("FoamSplat"), Passenger->GetActorLocation());
	}
}

void UShipRepairComponent::TickFoam(float DeltaTime)
{
	using namespace TTMShipRepairLocal;

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		return;
	}
	TArray<bool> Sprayed;
	Sprayed.Init(false, ShipDamage::ZoneCount);
	for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
	{
		AExtinguisherTool* Extinguisher = Cast<AExtinguisherTool>(Weak.Get());
		if (Extinguisher && Extinguisher->IsSpraying() && Extinguisher->GetCharge() > 0.0f)
		{
			ApplyJet(Extinguisher, DeltaTime, Sprayed);
		}
	}

	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		FShipZoneRepairNetState& State = Zones[Index];
		if (!Damage->GetZoneState(Zone).bOnFire)
		{
			FoamSeconds[Index] = 0.0f;
		}
		else if (!Sprayed[Index])
		{
			// Dabbing does not work: the count falls back while nobody sprays this fire
			FoamSeconds[Index] = FMath::Max(0.0f, FoamSeconds[Index] - Tuning.FoamDecayPerSecond * DeltaTime);
		}
		const float Target = Tuning.GetFoamSecondsToPutOut(Zone);
		if (FoamSeconds[Index] >= Target && Damage->GetZoneState(Zone).bOnFire)
		{
			PutOutFire(Zone, TEXT("Extinguisher"));
			continue;
		}
		const float Shown = FMath::FloorToFloat(FMath::Clamp(FoamSeconds[Index] / FMath::Max(0.1f, Target), 0.0f, 1.0f) / RepairFoamStep) * RepairFoamStep;
		if (!FMath::IsNearlyEqual(Shown, State.FoamProgress))
		{
			State.FoamProgress = Shown;
			MarkDirty();
		}
	}
}

bool UShipRepairComponent::PutOutFire(EShipDamageZone Zone, const TCHAR* Source)
{
	const int32 Index = static_cast<int32>(Zone);
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!HasServerAuthority() || !Damage || !Zones.IsValidIndex(Index))
	{
		return false;
	}
	FoamSeconds[Index] = 0.0f;
	Zones[Index].FoamProgress = 0.0f;
	FireMoodClock[Index] = 0.0f;
	const bool bWasBurning = Damage->GetZoneState(Zone).bOnFire;
	const bool bOut = Damage->SetZoneOnFire(Zone, false, FName(Source));

	// F5.6 Should: an engine bay fire put out while the box still sparks (Holed, fuse out) comes back unless it is reset
	const bool bRelights = bWasBurning && Zone == EShipDamageZone::EngineBay && Tuning.FireRelightSeconds > 0.0f
		&& Damage->GetZoneState(Zone).State == EShipZoneState::Holed && !Zones[Index].bFuseReseated;
	if (RelightAt.IsValidIndex(Index))
	{
		RelightAt[Index] = bRelights ? GetWorld()->GetTimeSeconds() + Tuning.FireRelightSeconds : 0.0;
	}
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s fire out (%s)%s."), ShipDamage::GetZoneId(Zone), Source,
		bRelights ? *FString::Printf(TEXT(": the box still sparks, it relights in %.0f s unless reset"), Tuning.FireRelightSeconds) : TEXT(""));
	MarkDirty();
	return bOut;
}

void UShipRepairComponent::TickFireMoods(float DeltaTime)
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (!Damage || !Manifest)
	{
		return;
	}
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (!Damage->GetZoneState(Zone).bOnFire)
		{
			FireMoodClock[Index] = 0.0f;
			continue;
		}
		const bool bCabin = Zone == EShipDamageZone::CabinPort || Zone == EShipDamageZone::CabinStarboard;
		const bool bBay = Zone == EShipDamageZone::EngineBay;
		if (!bCabin && !bBay)
		{
			continue;
		}
		const float Every = bCabin ? Tuning.MoodFireCabinEverySeconds : Tuning.MoodFireEngineBayEverySeconds;
		FireMoodClock[Index] += DeltaTime;
		if (FireMoodClock[Index] >= Every)
		{
			FireMoodClock[Index] -= Every;
			Manifest->ApplyCabinMood(Tuning.MoodFireTick, bCabin ? TEXT("cabin fire") : TEXT("engine bay smoke"),
				bCabin ? TEXT("*cough* Is something burning?") : TEXT("What's that smell?"), EPassengerSpeechTone::Grumble);
		}
	}
}

void UShipRepairComponent::ServerTick(float DeltaTime)
{
	TryBindEvents();
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	TickPlateSeats(Now);
	TickWelds(DeltaTime);
	TickFoam(DeltaTime);
	TickFireMoods(DeltaTime);
	TickTapeAndBox();
	TickRailSolid(Now);
	TickFireSizes();
	TickWelderArcs();
	if (bReapplyGrabRulesNextTick)
	{
		bReapplyGrabRulesNextTick = false;
		ReapplyHookGrabRules();
	}
}

void UShipRepairComponent::TickFireSizes()
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		return;
	}
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		// The spread clock in thirds (Docs/Art/InsideRepairs_Brief.md "the fire's size"): 0.75, 1.0, 1.3
		const float Fraction = Damage->GetFireSpreadFraction(ShipDamage::ZoneFromIndex(Index));
		const uint8 Step = Fraction < 0.0f ? 0 : static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Fraction * 3.0f), 0, 2));
		if (Zones[Index].FireSizeStep != Step)
		{
			Zones[Index].FireSizeStep = Step;
			MarkDirty();
		}
	}
}

void UShipRepairComponent::TickWelderArcs()
{
	// Which welders are on a plate right now: the held welder of every player in a seated plate's weld list
	TSet<AWelderTool*> Arcing;
	for (const FShipZoneRepairNetState& State : Zones)
	{
		const APatchPlateTool* Plate = Cast<APatchPlateTool>(State.Plate);
		if (!Plate || Plate->GetNumWelders() == 0)
		{
			continue;
		}
		for (const TWeakObjectPtr<APlayerController>& Welder : Plate->GetWelders())
		{
			const APlayerController* PC = Welder.Get();
			if (AWelderTool* Tool = Cast<AWelderTool>(ARepairTool::GetHeldToolOfKind(PC ? PC->GetPawn() : nullptr, ERepairToolKind::Welder)))
			{
				Arcing.Add(Tool);
			}
		}
	}
	for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
	{
		if (AWelderTool* Tool = Cast<AWelderTool>(Weak.Get()))
		{
			Tool->SetWelding(Arcing.Contains(Tool));
		}
	}
}

void UShipRepairComponent::SetJobSoundCue(EShipDamageZone Zone, bool bWrench, bool bOn)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index))
	{
		return;
	}
	bool& Cue = bWrench ? Zones[Index].bWrenching : Zones[Index].bTaping;
	if (Cue != bOn)
	{
		Cue = bOn;
		MarkDirty();
	}
}

void UShipRepairComponent::ServerPlaySfx(FName Name, const FVector& At)
{
	if (HasServerAuthority())
	{
		MulticastRepairSfx(Name, At);
	}
}

void UShipRepairComponent::MulticastRepairSfx_Implementation(FName Name, FVector_NetQuantize At)
{
	URepairSfxSubsystem::PlayAt(this, Name, At);
}

void UShipRepairComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Zones.Num() != ShipDamage::ZoneCount)
	{
		return;	// not replicated yet
	}
	if (HasServerAuthority())
	{
		ServerTick(DeltaTime);
	}
	TickPA();
}

// ---------------------------------------------------------------------------------------------------------------
// Every machine: PA

void UShipRepairComponent::TickPA()
{
	const UWorld* World = GetWorld();
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!World || !Damage || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const double Now = World->GetRealTimeSeconds();

	if (!bSeenRunSerial || SeenRunSerial != RunSerial)
	{
		// A new run (or this machine's first look): no lines owed from before
		const bool bFirstLook = !bSeenRunSerial;
		bSeenRunSerial = true;
		SeenRunSerial = RunSerial;
		bFirePAThisRun = false;
		bWeldPAThisRun = false;
		bLeakPAThisRun = false;
		bLeakPAOwed = false;
		bBagPAOwed = false;
		SeenWelds = bFirstLook ? WeldsThisRun : 0;
		bSeenFireInit = false;
	}

	bool bNewFire = false;
	if (SeenFire.Num() != ShipDamage::ZoneCount)
	{
		SeenFire.Init(false, ShipDamage::ZoneCount);
	}
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const bool bOnFire = Damage->GetZoneState(ShipDamage::ZoneFromIndex(Index)).bOnFire;
		if (bOnFire && !SeenFire[Index] && bSeenFireInit)
		{
			bNewFire = true;
		}
		SeenFire[Index] = bOnFire;
	}
	// F5 art pass: holes leaking air and bags plugging them (F5c's replicated leak state)
	bool bNewLeak = false;
	bool bNewBagPlug = false;
	bool bAnyLeak = false;
	bool bAnyBagPlug = false;
	const UAirLeakComponent* Leak = UAirLeakComponent::Get(this);
	if (SeenLeak.Num() != ShipDamage::ZoneCount || SeenBagPlug.Num() != ShipDamage::ZoneCount)
	{
		SeenLeak.Init(false, ShipDamage::ZoneCount);
		SeenBagPlug.Init(false, ShipDamage::ZoneCount);
	}
	for (int32 Index = 0; Index < ShipDamage::ZoneCount && Leak; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const bool bLeaking = Leak->IsZoneLeaking(Zone);
		const bool bBagPlug = Leak->GetPlugKind(Zone) == EAirLeakPlugKind::Bag;
		bNewLeak |= bLeaking && !SeenLeak[Index] && bSeenFireInit;
		bNewBagPlug |= bBagPlug && !SeenBagPlug[Index] && bSeenFireInit;
		bAnyLeak |= bLeaking;
		bAnyBagPlug |= bBagPlug;
		SeenLeak[Index] = bLeaking;
		SeenBagPlug[Index] = bBagPlug;
	}

	const bool bJustJoined = Now - BeginPlayTime < PALateJoinQuietSeconds;
	if (!bSeenFireInit || bJustJoined)
	{
		// Late join: what is already burning, leaking or plugged is not news; and no lines in the first few seconds
		bSeenFireInit = true;
		if (bJustJoined)
		{
			SeenWelds = WeldsThisRun;
			bFirePAThisRun = bFirePAThisRun || Damage->IsAnyZoneOnFire();
			bLeakPAThisRun = bLeakPAThisRun || bAnyLeak;
		}
		return;
	}

	UShipPASubsystem* PA = UShipPASubsystem::Get(this);
	if (!PA)
	{
		return;
	}
	// One F5 line every PAMinGapSeconds; a line held back plays when the gap clears (first fire only while it burns)
	const bool bGapClear = Now - LastPATime >= PAMinGapSeconds;
	if (bNewFire && !bFirePAThisRun)
	{
		bFirePAThisRun = true;
		bFirePAOwed = true;
	}
	if (WeldsThisRun > SeenWelds && !bWeldPAThisRun)
	{
		bWeldPAThisRun = true;
		bWeldPAOwed = true;
	}
	SeenWelds = WeldsThisRun;
	if (bNewLeak && !bLeakPAThisRun)
	{
		bLeakPAThisRun = true;
		bLeakPAOwed = true;
	}
	if (bNewBagPlug)
	{
		bBagPAOwed = true;	// each bag that plugs a hole (still held back by the 30 s gap)
	}
	if (bFirePAOwed && !Damage->IsAnyZoneOnFire())
	{
		bFirePAOwed = false;
	}
	if (bLeakPAOwed && !bAnyLeak)
	{
		bLeakPAOwed = false;	// only while it still whistles
	}
	if (bBagPAOwed && !bAnyBagPlug)
	{
		bBagPAOwed = false;	// only while the bag is still in the hole
	}
	if (!bGapClear)
	{
		return;
	}
	if (bFirePAOwed)
	{
		bFirePAOwed = false;
		LastPATime = Now;
		PA->Announce(PASpeaker, FirstFirePALine, TTMShipRepairLocal::RepairLoadChime(), PASeconds);
	}
	else if (bLeakPAOwed)
	{
		bLeakPAOwed = false;
		LastPATime = Now;
		PA->Announce(PASpeaker, FirstLeakPALine, TTMShipRepairLocal::RepairLoadChime(), PASeconds);
	}
	else if (bBagPAOwed)
	{
		bBagPAOwed = false;
		LastPATime = Now;
		PA->Announce(PASpeaker, BagPlugPALine, TTMShipRepairLocal::RepairLoadChime(), PASeconds);
	}
	else if (bWeldPAOwed)
	{
		bWeldPAOwed = false;
		LastPATime = Now;
		PA->Announce(PASpeaker, FirstWeldPALine, TTMShipRepairLocal::RepairLoadChime(), PASeconds);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// HUD and debug

FString UShipRepairComponent::BuildRepairLine(const UObject* WorldContextObject)
{
	const UShipRepairComponent* Repair = Get(WorldContextObject);
	if (!Repair || Repair->Zones.Num() != ShipDamage::ZoneCount)
	{
		return FString();
	}
	TArray<FString> Parts;
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const FShipZoneRepairNetState& State = Repair->Zones[Index];
		const TCHAR* ZoneId = ShipDamage::GetZoneId(ShipDamage::ZoneFromIndex(Index));
		if (State.PlateSeat != EPatchPlateSeat::None || State.WeldProgress > 0.0f)
		{
			Parts.Add(FString::Printf(TEXT("%s plate %s weld %.0f%%%s"), ZoneId,
				State.PlateSeat == EPatchPlateSeat::Held ? TEXT("held") : State.PlateSeat == EPatchPlateSeat::Stuck ? TEXT("stuck") : TEXT("off"),
				State.WeldProgress * 100.0f, State.bWelding ? TEXT(" WELDING") : TEXT("")));
		}
		if (State.FoamProgress > 0.0f)
		{
			Parts.Add(FString::Printf(TEXT("%s foam %.0f%%"), ZoneId, State.FoamProgress * 100.0f));
		}
		const float TapeLeft = Repair->GetTapeSecondsLeft(ShipDamage::ZoneFromIndex(Index));
		if (TapeLeft >= 0.0f)
		{
			Parts.Add(FString::Printf(TEXT("%s taped %.0f s"), ZoneId, TapeLeft));
		}
	}
	const UShipDamageComponent* LineDamage = UShipDamageComponent::Get(WorldContextObject);
	if (LineDamage && LineDamage->GetZoneState(EShipDamageZone::EngineBay).State == EShipZoneState::Holed)
	{
		Parts.Add(Repair->GetZoneRepair(EShipDamageZone::EngineBay).bFuseReseated ? TEXT("EngineBay box: fuse in, shut it") : TEXT("EngineBay box: fuse out"));
	}
	const FShipZoneRepairNetState& HoldRepair = Repair->GetZoneRepair(EShipDamageZone::CargoHold);
	if (HoldRepair.bRailPopped || HoldRepair.bRailBolted)
	{
		Parts.Add(HoldRepair.bRailPopped ? TEXT("Hold rail popped") : TEXT("Hold rail bolted"));
	}

	// The kit as this machine sees it (replicated tools): extinguisher charges, plates left, tape
	bool bKitUsed = false;
	TArray<FString> Cans;
	int32 PlatesLeft = 0;
	int32 PlatesTotal = 0;
	FString Tape;
	for (TActorIterator<ARepairTool> It(Repair->GetWorld()); It; ++It)
	{
		const ARepairTool* Tool = *It;
		switch (Tool->GetToolKind())
		{
		case ERepairToolKind::Extinguisher:
			Cans.Add(FString::Printf(TEXT("%.1f"), Tool->GetCharge()));
			bKitUsed = bKitUsed || Tool->GetCharge() < Tool->GetMaxCharge();
			break;
		case ERepairToolKind::PatchPlate:
			++PlatesTotal;
			PlatesLeft += Tool->IsUsedUp() || Tool->IsLost() ? 0 : 1;
			break;
		case ERepairToolKind::DuctTape:
			Tape = FString::Printf(TEXT("tape %.0f/%.0f"), Tool->GetCharge(), Tool->GetMaxCharge());
			break;
		default:
			break;
		}
		bKitUsed = bKitUsed || Tool->IsUsedUp() || Tool->IsLost();
	}
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(WorldContextObject);
	bool bHoleOrFire = false;
	for (int32 Index = 0; Damage && Index < ShipDamage::ZoneCount; ++Index)
	{
		const FShipZoneNetState ZoneState = Damage->GetZoneState(ShipDamage::ZoneFromIndex(Index));
		bHoleOrFire = bHoleOrFire || ZoneState.bOnFire || ZoneState.State == EShipZoneState::Holed;
	}
	if (Parts.Num() == 0 && !bKitUsed && !bHoleOrFire)
	{
		return FString();
	}
	if (Cans.Num() > 0)
	{
		Parts.Add(FString::Printf(TEXT("Ext %s s"), *FString::Join(Cans, TEXT(" "))));
	}
	if (!Tape.IsEmpty())
	{
		Parts.Add(Tape);
	}
	Parts.Add(FString::Printf(TEXT("plates %d/%d"), PlatesLeft, PlatesTotal));
	return FString::Printf(TEXT("Repair | %s | welds %d"), *FString::Join(Parts, TEXT(" | ")), Repair->WeldsThisRun);
}

bool UShipRepairComponent::BuildHeldToolLine(const APawn* Pawn, FString& OutLine, bool& bOutAmber)
{
	const ARepairTool* Tool = ARepairTool::GetHeldTool(Pawn);
	bOutAmber = false;
	if (!Tool)
	{
		return false;
	}
	switch (Tool->GetToolKind())
	{
	case ERepairToolKind::Extinguisher:
		OutLine = FString::Printf(TEXT("Extinguisher %.1f s"), Tool->GetCharge());
		bOutAmber = Tool->GetCharge() <= 0.0f;
		break;
	case ERepairToolKind::Welder:
	{
		float Distance = 0.0f;
		float MaxLength = 0.0f;
		const ARepairLocker* Locker = ARepairLocker::FindCableFor(Tool);
		if (Locker && Locker->GetCableLength(Distance, MaxLength) && MaxLength > 0.0f)
		{
			OutLine = FString::Printf(TEXT("Welder: cable %d/%d m"), FMath::RoundToInt(Distance / 100.0f), FMath::RoundToInt(MaxLength / 100.0f));
			bOutAmber = Distance > MaxLength - 100.0f;	// past 8 of 9 m
		}
		else
		{
			OutLine = TEXT("Welder");
		}
		break;
	}
	case ERepairToolKind::DuctTape:
		OutLine = FString::Printf(TEXT("Tape %d/%d"), FMath::RoundToInt(Tool->GetCharge()), FMath::RoundToInt(Tool->GetMaxCharge()));
		bOutAmber = Tool->GetCharge() <= 0.0f;
		break;
	default:
		OutLine = ShipRepair::GetToolDisplayName(Tool->GetToolKind()).ToString();
		break;
	}
	return true;
}

FString UShipRepairComponent::BuildNextStepHint(const UObject* WorldContextObject)
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(WorldContextObject);
	if (!Damage || Damage->IsBillFrozen())
	{
		return FString();
	}
	// A fire first (it blocks the plate), then a hull breach
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (Damage->GetZoneState(Zone).bOnFire)
		{
			return FString::Printf(TEXT("Fire in the %s! Extinguishers: by the rear door and by the cockpit door"), *ShipDamage::GetZoneDisplayName(Zone).ToString().ToLower());
		}
	}
	const UShipRepairComponent* Repair = Get(WorldContextObject);
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (!ShipRepair::HasPlateJob(Zone) || Damage->GetZoneState(Zone).State != EShipZoneState::Holed)
		{
			continue;
		}
		const FShipZoneRepairNetState* State = Repair ? &Repair->GetZoneRepair(Zone) : nullptr;
		if (State && State->PlateSeat != EPatchPlateSeat::None)
		{
			return FString::Printf(TEXT("Plate on the %s hole: weld it (welder from the repair locker), someone hold it square"),
				*ShipDamage::GetZoneDisplayName(Zone).ToString().ToLower());
		}
		const float TapeLeft = Repair ? Repair->GetTapeSecondsLeft(Zone) : -1.0f;
		if (TapeLeft >= 0.0f)
		{
			return FString::Printf(TEXT("The %s hole is taped (%.0f s left): weld a plate over it before it peels"),
				*ShipDamage::GetZoneDisplayName(Zone).ToString().ToLower(), TapeLeft);
		}
		return FString::Printf(TEXT("Hull breach, %s: patch plate and welder in the repair kit (port, by the cockpit door)"),
			*ShipDamage::GetZoneDisplayName(Zone).ToString().ToLower());
	}
	if (Damage->GetZoneState(EShipDamageZone::EngineBay).State == EShipZoneState::Holed)
	{
		// F7a: while the engine is capped and coughing, say so (the box, not the fire, is the engine's problem)
		const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
		const bool bCoughing = Nav && Nav->GetFlyDamageState().bCapOn;
		const bool bFuseIn = Repair && Repair->GetZoneRepair(EShipDamageZone::EngineBay).bFuseReseated;
		if (bCoughing)
		{
			return bFuseIn ? FString(TEXT("Engine coughing: the fuse is in, shut the junction box in the engine bay"))
				: FString(TEXT("Engine coughing: reseat the junction box in the engine bay (wrench, or smack it)"));
		}
		return bFuseIn ? FString(TEXT("Engine bay: fuse is in, shut the junction box"))
			: FString(TEXT("Engine bay: reset the junction box (wrench, or smack it)"));
	}
	if (Repair && Repair->GetZoneRepair(EShipDamageZone::CargoHold).bRailPopped)
	{
		return TEXT("Tie-down popped in the hold: bolt it back with the wrench");
	}
	return FString();
}

void UShipRepairComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	OutLines.Add(FString::Printf(TEXT("tuning: weld %.0f/%.0f s, tack %.0f%%, seat %.0f cm %.0f deg, cable %.0f cm, ext %.0f s, foam %.0f/%.0f s"),
		Tuning.WeldSecondsHeld, Tuning.WeldSecondsStuck, Tuning.TackedFraction * 100.0f, Tuning.SeatDistanceCm, Tuning.SeatAngleDeg,
		Tuning.WelderCableCm, Tuning.ExtinguisherChargeSeconds, Tuning.FoamSecondsCabin, Tuning.FoamSecondsEngineBay));
	OutLines.Add(FString::Printf(TEXT("tuning: tape %.0f s hold, lasts %.0f s (flutter %.0f s); box reseat %.0f s, smack %.0f%% lockout %.0f s, zap %.0f cm/s, relight %.0f s; rail bolt %.0f s, hop %.0f cm/s"),
		Tuning.TapeHoldSeconds, Tuning.TapeLastsSeconds, Tuning.TapeFlutterSeconds, Tuning.BoxReseatSeconds, Tuning.SmackWorkChance * 100.0f,
		Tuning.SmackLockoutSeconds, Tuning.ZapShoveCmS, Tuning.FireRelightSeconds, Tuning.RailBoltSeconds, Tuning.RailHopCmS));
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		const FShipZoneRepairNetState& State = Zones[Index];
		if (State.PlateSeat == EPatchPlateSeat::None && State.WeldProgress <= 0.0f && State.FoamProgress <= 0.0f && !State.bTaped
			&& !State.bFuseReseated && !State.bRailPopped && !State.bRailBolted)
		{
			continue;
		}
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		OutLines.Add(FString::Printf(TEXT("%s: plate %s (%s) weld %.0f%%%s foam %.0f%%%s%s%s"), ShipDamage::GetZoneId(Zone),
			State.PlateSeat == EPatchPlateSeat::Held ? TEXT("HELD") : State.PlateSeat == EPatchPlateSeat::Stuck ? TEXT("STUCK") : TEXT("none"),
			*GetNameSafe(State.Plate), State.WeldProgress * 100.0f, State.bWelding ? TEXT(" welding") : TEXT(""), State.FoamProgress * 100.0f,
			State.bTaped ? *FString::Printf(TEXT(" taped %.0f s"), GetTapeSecondsLeft(Zone)) : TEXT(""),
			State.bFuseReseated ? TEXT(" fuse in (shut the box)") : TEXT(""),
			State.bRailPopped ? *FString::Printf(TEXT(" rail POPPED at %s (%s)"), *GetNameSafe(State.RailPoint), State.bRailSolid ? TEXT("solid") : TEXT("no collision yet"))
				: State.bRailBolted ? TEXT(" rail bolted") : TEXT("")));
	}
	if (HasServerAuthority())
	{
		for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
		{
			if (const ARepairTool* Tool = Weak.Get())
			{
				OutLines.Add(FString::Printf(TEXT("  %s [%s]"), *Tool->DescribeForStatus(), *TTMShipRepairLocal::RepairToolTag(Tool)));
			}
		}
	}
	OutLines.Add(FString::Printf(TEXT("welds this run %d, run %d"), WeldsThisRun, RunSerial));
}

FString UShipRepairComponent::GiveTool(APlayerController* To, ERepairToolKind Kind)
{
	APawn* Pawn = To ? To->GetPawn() : nullptr;
	UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	if (!Grabber)
	{
		return TEXT("no pawn or grabber");
	}
	// The best free one: on its hook first, then loose; never one someone holds, a seated plate or a used one
	ARepairTool* Best = nullptr;
	for (const TWeakObjectPtr<ARepairTool>& Weak : Tools)
	{
		ARepairTool* Tool = Weak.Get();
		const APatchPlateTool* Plate = Cast<APatchPlateTool>(Tool);
		if (!Tool || Tool->GetToolKind() != Kind || Tool->IsUsedUp() || Tool->IsLost() || Tool->GetHolderPawn() || (Plate && Plate->IsSeated()))
		{
			continue;
		}
		if (!Best || (Tool->IsOnHook() && !Best->IsOnHook()))
		{
			Best = Tool;
		}
	}
	if (!Best)
	{
		return FString::Printf(TEXT("no free %s (RepairReset brings them all back)"), ShipRepair::GetToolId(Kind));
	}
	Grabber->ForceRelease(EGrabReleaseReason::Dropped);
	FVector EyeLocation;
	FRotator EyeRotation;
	Pawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	Best->SetSecured(false);
	Best->ResetToTransform(FTransform(EyeRotation, EyeLocation + EyeRotation.Vector() * 80.0f, Best->GetActorScale3D()));
	UGrabbableComponent* Grabbable = Best->FindComponentByClass<UGrabbableComponent>();
	const bool bGiven = Grabbable && Grabber->ServerGiveToHands(Grabbable);
	return FString::Printf(TEXT("%s %s"), *Best->GetName(), bGiven ? TEXT("in your hands") : TEXT("dropped in front of you (hands refused)"));
}

void UShipRepairComponent::RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("server only"));
		return;
	}
	TArray<FString> Words;
	Args.ParseIntoArrayWS(Words);

	if (Command.Equals(TEXT("Status"), ESearchCase::IgnoreCase))
	{
		GetDebugLines(OutLines);
	}
	else if (Command.Equals(TEXT("Give"), ESearchCase::IgnoreCase))
	{
		ERepairToolKind Kind;
		if (Words.Num() < 1 || !ShipRepair::ParseToolId(Words[0], Kind))
		{
			OutLines.Add(TEXT("usage: RepairGive <Plate|Welder|Tape|Wrench|Extinguisher>"));
			return;
		}
		OutLines.Add(GiveTool(From, Kind));
	}
	else if (Command.Equals(TEXT("Job"), ESearchCase::IgnoreCase))
	{
		// RepairJob <Zone> [weld|tape|box|fire|rail]: finish that job now, through the job's own server path
		EShipDamageZone Zone = EShipDamageZone::Count;
		for (int32 Index = 0; Words.Num() > 0 && Index < ShipDamage::ZoneCount; ++Index)
		{
			if (Words[0].Equals(ShipDamage::GetZoneId(ShipDamage::ZoneFromIndex(Index)), ESearchCase::IgnoreCase))
			{
				Zone = ShipDamage::ZoneFromIndex(Index);
			}
		}
		if (Zone == EShipDamageZone::Count)
		{
			OutLines.Add(TEXT("usage: RepairJob <Nose|CabinPort|CabinStarboard|CargoHold|EngineBay|...> [weld|tape|box|fire|rail]"));
			return;
		}
		const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
		const FString Job = Words.Num() > 1 ? Words[1] : (Damage && Damage->GetZoneState(Zone).bOnFire ? TEXT("fire")
			: Zone == EShipDamageZone::EngineBay ? TEXT("box") : TEXT("weld"));
		if (Job.Equals(TEXT("fire"), ESearchCase::IgnoreCase))
		{
			OutLines.Add(FString::Printf(TEXT("%s fire: %s"), ShipDamage::GetZoneId(Zone), PutOutFire(Zone, TEXT("RepairJob")) ? TEXT("out") : TEXT("was not burning")));
		}
		else if (Job.Equals(TEXT("weld"), ESearchCase::IgnoreCase))
		{
			if (!ShipRepair::HasPlateJob(Zone) || !Damage || Damage->GetZoneState(Zone).State != EShipZoneState::Holed)
			{
				OutLines.Add(FString::Printf(TEXT("%s has no plate job now (needs a Holed nose, cabin or hold)"), ShipDamage::GetZoneId(Zone)));
				return;
			}
			OutLines.Add(FString::Printf(TEXT("%s weld: %s"), ShipDamage::GetZoneId(Zone), FinishWeld(Zone, TEXT("RepairJob")) ? TEXT("Patched") : TEXT("refused")));
		}
		else if (Job.Equals(TEXT("tape"), ESearchCase::IgnoreCase))
		{
			DebugSetTape(Zone, true, OutLines);
		}
		else if (Job.Equals(TEXT("box"), ESearchCase::IgnoreCase))
		{
			if (!Damage || Damage->GetZoneState(EShipDamageZone::EngineBay).State != EShipZoneState::Holed)
			{
				OutLines.Add(TEXT("the junction box is not broken (needs EngineBay Holed)"));
				return;
			}
			const FText Refusal = GetBoxRefusal(EJunctionBoxAction::Shut, nullptr);
			if (!Refusal.IsEmpty())
			{
				OutLines.Add(FString::Printf(TEXT("box refused: %s"), *Refusal.ToString()));
				return;
			}
			ReseatFuse(TEXT("RepairJob"));
			OutLines.Add(FString::Printf(TEXT("junction box: %s"), ShutBox(TEXT("RepairJob")) ? TEXT("fuse in, shut: Patched") : TEXT("refused")));
		}
		else if (Job.Equals(TEXT("rail"), ESearchCase::IgnoreCase))
		{
			OutLines.Add(BoltRail(TEXT("RepairJob")) ? TEXT("hold rail bolted back") : TEXT("the hold rail is not popped"));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("unknown job '%s' (weld, tape, box, fire, rail)"), *Job));
		}
	}
	else if (Command.Equals(TEXT("Reset"), ESearchCase::IgnoreCase))
	{
		ResetAllTools(TEXT("RepairReset"));
		ResetZones();
		MarkDirty();
		OutLines.Add(TEXT("every tool home and full, every job cleared"));
	}
	else
	{
		OutLines.Add(TEXT("commands: RepairStatus, RepairGive <tool>, RepairJob <Zone> [weld|tape|box|fire|rail], RepairReset"));
	}
}

#undef LOCTEXT_NAMESPACE
