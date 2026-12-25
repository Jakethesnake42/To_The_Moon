// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/AirLeakComponent.h"
#include "EVA/EvaGameplayAccess.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/ShipDamageZoneActor.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Cargo/HoldVolume.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Passengers/PaperCup.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Physics/CargoCrate.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Repair/PatchPlateTool.h"
#include "Repair/RepairTool.h"
#include "Repair/ShipRepairComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Vitals/CrewVitalsComponent.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"

DEFINE_LOG_CATEGORY(LogShipAirLeak);

namespace TTMAirLeakLocal
{
	/** Server: the pulled-body list is refreshed this often while anything leaks (s). */
	constexpr double AirLeakBodyRefreshSeconds = 0.1;

	/** Every machine: hole points are re-read from the zone actors this often (s). */
	constexpr double AirLeakHoleRefreshSeconds = 1.0;

	/** Player drift quantization (as F2's felt drift: Docs/Gotchas.md, saved-move acceleration must be bit-stable). */
	constexpr float AirLeakDriftSpeedStepCmS = 5.f;
	constexpr float AirLeakDriftYawStepDeg = 3.f;

	/** Player drift: closer than this (cm, horizontal) to the point under a hole there is no direction left. */
	constexpr float AirLeakDriftDeadZoneCm = 5.f;

	/** The pull fades out over the top 30 % of the speed cap (like the ship volume's pushes). */
	constexpr float AirLeakSpeedTaperBand = 0.3f;

	/** A prop plug is snapped at most this far (cm) onto the hole beyond the capture distance (safety). */
	constexpr float AirLeakMaxSnapExtraCm = 10.f;

	/** At MissionStart a plug still within this of where we pinned it (cm) is unlocked here (nobody else reset it). */
	constexpr float AirLeakPinnedToleranceCm = 2.f;

	/** A generic prop (no cargo item, not a cup) that goes out is parked this far outside the hole, hidden and locked. */
	constexpr float AirLeakParkOutsideCm = 300.f;

	/** A light body asleep is only woken by a flat pull of at least this (g): the far edge of the range leaves it asleep. */
	constexpr float AirLeakMinWakePullG = 0.02f;

	/** Line of sight from a hole starts this far in front of the hole point (cm): clear of the wall behind it. */
	constexpr float AirLeakSightStartCm = 15.f;

	/** A player's drift is checked against the line from the hole to this far below the top of their capsule (cm). */
	constexpr float AirLeakPlayerSightBelowTopCm = 15.f;

	/** Local debug draw (console LeakShow). */
	static bool GTTMAirLeakShowDebug = false;

	bool AirLeakValidIndex(int32 Index)
	{
		return Index >= 0 && Index < ShipDamage::ZoneCount;
	}

	/** Friction of a body's own physical material (0.7 if none), like the ship volume. */
	float AirLeakBodyFriction(const UPrimitiveComponent* Body)
	{
		const FBodyInstance* BodyInstance = Body ? Body->GetBodyInstance() : nullptr;
		const UPhysicalMaterial* Material = BodyInstance ? BodyInstance->GetSimplePhysicalMaterial() : nullptr;
		return Material ? FMath::Clamp(Material->Friction, 0.f, 2.f) : 0.7f;
	}

	/** 1 well below MaxSpeed, fading to 0 at MaxSpeed (speed along the pull). */
	float AirLeakSpeedTaper(float SpeedAlong, float MaxSpeed)
	{
		if (MaxSpeed <= 0.f)
		{
			return 1.f;
		}
		return FMath::Clamp((MaxSpeed - SpeedAlong) / (AirLeakSpeedTaperBand * MaxSpeed), 0.f, 1.f);
	}

	/** 1 at Full or closer, 0 at Range or further, linear between. */
	float AirLeakFalloff(float Distance, float Full, float Range)
	{
		if (Distance <= Full)
		{
			return 1.f;
		}
		if (Distance >= Range || Range <= Full)
		{
			return 0.f;
		}
		return 1.f - (Distance - Full) / (Range - Full);
	}

	/** Is there a clear line (no world static geometry: hull, bulkheads, seats) from the hole to Target? A hole never pulls
	 *  through a wall into the next room. */
	/** Is there a clear line from the hole to Target? Only static shapes that would stop the target (TargetChannel: a
	 *  pawn or a physics body) count, never the zone's own art at the hole, trigger boxes or pawn-only walls (object-type
	 *  traces otherwise hit every WorldStatic shape with queries on). OutBlocker names the first real blocker. */
	bool AirLeakHasLine(const UWorld* World, const FVector& HolePoint, const FVector& HoleNormal, const FVector& Target, const AActor* Ignore,
		ECollisionChannel TargetChannel = ECC_PhysicsBody, FString* OutBlocker = nullptr)
	{
		if (!World)
		{
			return false;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AirLeakSight), false, Ignore);
		const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		TArray<FHitResult> Hits;
		World->LineTraceMultiByObjectType(Hits, HolePoint + HoleNormal * AirLeakSightStartCm, Target, Objects, Params);
		for (const FHitResult& Hit : Hits)
		{
			const UPrimitiveComponent* Component = Hit.GetComponent();
			if (!Component || Hit.bStartPenetrating || Cast<AShipDamageZoneActor>(Component->GetOwner())
				|| Component->GetCollisionResponseToChannel(TargetChannel) != ECR_Block)
			{
				continue;
			}
			if (OutBlocker)
			{
				*OutBlocker = FString::Printf(TEXT("%s.%s at (%.0f, %.0f, %.0f)"), *GetNameSafe(Component->GetOwner()), *Component->GetName(),
					Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Hit.ImpactPoint.Z);
			}
			return false;
		}
		return true;
	}

	bool AirLeakIsHeld(const AActor* Actor)
	{
		const UGrabbableComponent* Grabbable = Actor ? Actor->FindComponentByClass<UGrabbableComponent>() : nullptr;
		return Grabbable && Grabbable->IsHeld();
	}

	/** Distance (cm) from Point to a character's capsule surface (0 inside). */
	float AirLeakCapsuleDistance(const ACharacter* Character, const FVector& Point)
	{
		const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
		if (!Capsule)
		{
			return TNumericLimits<float>::Max();
		}
		const float Radius = Capsule->GetScaledCapsuleRadius();
		const float HalfSegment = FMath::Max(0.f, Capsule->GetScaledCapsuleHalfHeight() - Radius);
		const FVector Centre = Capsule->GetComponentLocation();
		const FVector Up = Capsule->GetUpVector();
		const float ToSegment = FMath::PointDistToSegment(Point, Centre - Up * HalfSegment, Centre + Up * HalfSegment);
		return FMath::Max(0.f, ToSegment - Radius);
	}

	/** The cargo manifest's luggage entry for Actor, or null. */
	const FCargoManifestEntry* AirLeakFindLuggageEntry(const UObject* WorldContextObject, const AActor* Actor)
	{
		const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(WorldContextObject);
		const FCargoManifestEntry* Entry = Cargo ? Cargo->FindEntryForCrate(Actor) : nullptr;
		return (Entry && UCargoManifestComponent::IsLuggageEntry(*Entry)) ? Entry : nullptr;
	}

	const TCHAR* AirLeakPlugKindName(EAirLeakPlugKind Kind)
	{
		switch (Kind)
		{
		case EAirLeakPlugKind::Prop: return TEXT("prop");
		case EAirLeakPlugKind::Bag: return TEXT("bag");
		case EAirLeakPlugKind::Plate: return TEXT("plate");
		case EAirLeakPlugKind::Crew: return TEXT("crew (cork)");
		default: return TEXT("none");
		}
	}

	FString AirLeakActorLabel(const AActor* Actor)
	{
		if (!Actor)
		{
			return TEXT("(gone)");
		}
		if (const APawn* Pawn = Cast<APawn>(Actor))
		{
			if (const APlayerState* State = Pawn->GetPlayerState())
			{
				return State->GetPlayerName();
			}
		}
		if (const UCargoItemComponent* Item = Actor->FindComponentByClass<UCargoItemComponent>())
		{
			if (!Item->ManifestId.IsNone())
			{
				return FString::Printf(TEXT("%s (%s)"), *Item->ManifestId.ToString(), *Actor->GetName());
			}
		}
		return Actor->GetName();
	}

	/**
	 *  The launch sequence's lost-overboard path (removal plus the "Lost overboard: <item>" bill) when it is callable from
	 *  here. Today ULaunchSequenceComponent::LoseOverboard is private, so this compiles to "false" and the leak removes the
	 *  item itself (Docs/Gotchas.md: requires-expression bridge). It switches over by itself once gameplay-coder makes it
	 *  public with this signature.
	 */
	template <typename TSeq>
	bool AirLeakTryLoseOverboard(TSeq* Sequence, AActor* Actor, UCargoItemComponent* Item)
	{
		if constexpr (requires(TSeq* S, AActor* A, UCargoItemComponent* I) { S->LoseOverboard(A, I); })
		{
			Sequence->LoseOverboard(Actor, Item);
			return true;
		}
		else
		{
			return false;
		}
	}

#if !UE_BUILD_SHIPPING
	static FAutoConsoleCommandWithWorldAndArgs GTTMAirLeakShowCommand(
		TEXT("LeakShow"),
		TEXT("LeakShow [on|off]: local debug draw of every hole (capture sphere, pull range, plug line). Any machine."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() > 0)
			{
				GTTMAirLeakShowDebug = Args[0].Equals(TEXT("on"), ESearchCase::IgnoreCase) || Args[0] == TEXT("1");
			}
			else
			{
				GTTMAirLeakShowDebug = !GTTMAirLeakShowDebug;
			}
			UE_LOG(LogShipAirLeak, Display, TEXT("[Leak] Debug draw %s."), GTTMAirLeakShowDebug ? TEXT("on") : TEXT("off"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs GTTMAirLeakStatusCommand(
		TEXT("LeakStatus"),
		TEXT("LeakStatus: each hole's leak, plug and burst as this machine sees it, plus the server's counts (log)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const UAirLeakComponent* Leak = UAirLeakComponent::Get(World);
			if (!Leak)
			{
				UE_LOG(LogShipAirLeak, Display, TEXT("[Leak] No air leak component in this world."));
				return;
			}
			TArray<FString> Lines;
			Leak->GetDebugLines(Lines);
			if (Lines.Num() == 0)
			{
				Lines.Add(TEXT("Leak | nothing open"));
			}
			for (const FString& Line : Lines)
			{
				UE_LOG(LogShipAirLeak, Display, TEXT("[Leak] %s: %s"), World && World->GetNetMode() == NM_Client ? TEXT("client") : TEXT("server"), *Line);
			}
		}));
#endif
}

UAirLeakComponent::UAirLeakComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;	// pulls land in this frame's physics step
	SetIsReplicatedByDefault(true);

	Zones.SetNum(ShipDamage::ZoneCount);
}

UAirLeakComponent* UAirLeakComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UAirLeakComponent>() : nullptr;
}

void UAirLeakComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UAirLeakComponent, Zones);
}

bool UAirLeakComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UAirLeakComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UAirLeakComponent::BeginPlay()
{
	Super::BeginPlay();

	if (Zones.Num() != ShipDamage::ZoneCount)
	{
		Zones.SetNum(ShipDamage::ZoneCount);
	}
	// Initial replicated values arrive before BeginPlay and never fire OnRep (Docs/Gotchas.md): start from them
	LastBroadcastZones = Zones;

	HolePoints.Init(FVector::ZeroVector, ShipDamage::ZoneCount);
	HoleNormals.Init(FVector::ForwardVector, ShipDamage::ZoneCount);
	bHasHole.Init(false, ShipDamage::ZoneCount);

	if (!HasServerAuthority())
	{
		return;
	}
	LastDamageState.Init(EShipZoneState::Intact, ShipDamage::ZoneCount);
	LastHitSerial.Init(0, ShipDamage::ZoneCount);
	PlugPrevGrabReleasesLock.Init(false, ShipDamage::ZoneCount);
	PlugPinnedLocation.Init(FVector::ZeroVector, ShipDamage::ZoneCount);
	CorkWriggleStart.Init(-1.0, ShipDamage::ZoneCount);
	LeakMoodClock.Init(0.f, ShipDamage::ZoneCount);

	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.AddDynamic(this, &UAirLeakComponent::HandleMissionStarted);
	}
}

void UAirLeakComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UAirLeakComponent::HandleMissionStarted);
	}
	Super::EndPlay(EndPlayReason);
}

void UAirLeakComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ServerResetAll(TEXT("mission start"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Any side

FAirLeakZoneNetState UAirLeakComponent::GetZoneLeakState(EShipDamageZone Zone) const
{
	const int32 Index = static_cast<int32>(Zone);
	return Zones.IsValidIndex(Index) ? Zones[Index] : FAirLeakZoneNetState();
}

bool UAirLeakComponent::IsZoneLeaking(EShipDamageZone Zone) const
{
	return GetZoneLeakState(Zone).bLeaking;
}

bool UAirLeakComponent::IsHoleOpen(EShipDamageZone Zone) const
{
	return GetZoneLeakState(Zone).bHoleOpen;
}

bool UAirLeakComponent::IsZonePlugged(EShipDamageZone Zone) const
{
	return GetZoneLeakState(Zone).PlugKind != EAirLeakPlugKind::None;
}

EAirLeakPlugKind UAirLeakComponent::GetPlugKind(EShipDamageZone Zone) const
{
	return GetZoneLeakState(Zone).PlugKind;
}

AActor* UAirLeakComponent::GetPlugActor(EShipDamageZone Zone) const
{
	const int32 Index = static_cast<int32>(Zone);
	return Zones.IsValidIndex(Index) ? Zones[Index].PlugActor.Get() : nullptr;
}

bool UAirLeakComponent::GetLeakingZoneList(TArray<EShipDamageZone>& OutZones) const
{
	OutZones.Reset();
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		if (Zones[Index].bLeaking)
		{
			OutZones.Add(ShipDamage::ZoneFromIndex(Index));
		}
	}
	return OutZones.Num() > 0;
}

bool UAirLeakComponent::IsPawnCorked(const APawn* Pawn)
{
	const UAirLeakComponent* Leak = Pawn ? Get(Pawn) : nullptr;
	if (!Leak)
	{
		return false;
	}
	for (const FAirLeakZoneNetState& State : Leak->Zones)
	{
		if (State.PlugKind == EAirLeakPlugKind::Crew && State.PlugActor == Pawn)
		{
			return true;
		}
	}
	return false;
}

float UAirLeakComponent::GetPlayerCombinedMaxCmS(const UObject* WorldContextObject)
{
	const UAirLeakComponent* Leak = Get(WorldContextObject);
	return Leak ? Leak->Tuning.PlayerCombinedMaxCmS : 120.f;
}

FVector UAirLeakComponent::ComputePlayerLeakDrift(const UObject* WorldContextObject, const APawn* Pawn, const FVector& PawnLocation, bool bCrouched)
{
	using namespace TTMAirLeakLocal;

	const UAirLeakComponent* Leak = Get(WorldContextObject);
	if (!Leak || Leak->bHasHole.Num() != Leak->Zones.Num() || (Pawn && IsPawnCorked(Pawn)))
	{
		return FVector::ZeroVector;
	}
	const FAirLeakTuning& T = Leak->Tuning;
	const double Now = Leak->GetServerNow();

	FVector Sum = FVector::ZeroVector;
	for (int32 Index = 0; Index < Leak->Zones.Num(); ++Index)
	{
		const FAirLeakZoneNetState& State = Leak->Zones[Index];
		if (!State.bLeaking || !Leak->bHasHole[Index])
		{
			continue;
		}
		FVector ToHole = Leak->HolePoints[Index] - PawnLocation;
		ToHole.Z = 0.0;
		const float Distance = static_cast<float>(ToHole.Size());
		if (Distance < AirLeakDriftDeadZoneCm || Distance >= T.PlayerDriftRangeCm)
		{
			continue;
		}
		// Not through a wall: the line from the hole to the player's head (static geometry is the same on every machine)
		const ACharacter* Character = Cast<ACharacter>(Pawn);
		const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
		const FVector Head = PawnLocation + FVector::UpVector * (Capsule ? Capsule->GetScaledCapsuleHalfHeight() - AirLeakPlayerSightBelowTopCm : 60.f);
		if (!AirLeakHasLine(Leak->GetWorld(), Leak->HolePoints[Index], Leak->HoleNormals[Index], Head, Pawn, ECC_Pawn))
		{
			continue;
		}
		const bool bBurst = State.BurstStartServerTime >= 0.0 && Now - State.BurstStartServerTime < T.BurstSeconds;
		Sum += (ToHole / Distance) * (T.PlayerDriftCmS * AirLeakFalloff(Distance, T.PlayerDriftFullCm, T.PlayerDriftRangeCm)
			* (bBurst ? T.BurstMultiplier : 1.f));
	}
	if (bCrouched)
	{
		Sum *= T.CrouchDriftScale;
	}

	// Quantized: speed in 5 cm/s steps, direction in 3 degrees of yaw (steady moves stay bit-identical)
	const float Speed = FMath::RoundToFloat(static_cast<float>(Sum.Size()) / AirLeakDriftSpeedStepCmS) * AirLeakDriftSpeedStepCmS;
	if (Speed <= 0.f)
	{
		return FVector::ZeroVector;
	}
	const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Sum.Y), static_cast<float>(Sum.X)));
	const float QYawRad = FMath::DegreesToRadians(FMath::RoundToFloat(YawDeg / AirLeakDriftYawStepDeg) * AirLeakDriftYawStepDeg);
	return FVector(FMath::Cos(QYawRad), FMath::Sin(QYawRad), 0.f) * Speed;
}

void UAirLeakComponent::OnRep_Zones()
{
	BroadcastChanges();
}

void UAirLeakComponent::BroadcastChanges()
{
	if (LastBroadcastZones.Num() != Zones.Num())
	{
		LastBroadcastZones.SetNum(Zones.Num());
	}
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		if (Zones[Index] != LastBroadcastZones[Index])
		{
			LastBroadcastZones[Index] = Zones[Index];
			OnLeakChanged.Broadcast(ShipDamage::ZoneFromIndex(Index));
		}
	}
}

void UAirLeakComponent::RefreshHoles(double Now)
{
	if (Now < NextHoleRefreshTime && bHasHole.Num() == ShipDamage::ZoneCount)
	{
		return;
	}
	NextHoleRefreshTime = Now + TTMAirLeakLocal::AirLeakHoleRefreshSeconds;
	if (bHasHole.Num() != ShipDamage::ZoneCount)
	{
		HolePoints.Init(FVector::ZeroVector, ShipDamage::ZoneCount);
		HoleNormals.Init(FVector::ForwardVector, ShipDamage::ZoneCount);
		bHasHole.Init(false, ShipDamage::ZoneCount);
	}
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const AShipDamageZoneActor* Actor = ShipDamage::CanZoneLeakAir(Zone) ? AShipDamageZoneActor::FindZoneActor(this, Zone) : nullptr;
		bHasHole[Index] = Actor != nullptr;
		if (Actor)
		{
			const FTransform Hole = Actor->GetHoleWorldTransform();
			HolePoints[Index] = Hole.GetLocation();
			HoleNormals[Index] = Hole.GetUnitAxis(EAxis::X);	// +X out of the surface, into the cabin
		}
	}
}

bool UAirLeakComponent::GetHole(EShipDamageZone Zone, FVector& OutPoint, FVector& OutNormal) const
{
	const int32 Index = static_cast<int32>(Zone);
	if (!bHasHole.IsValidIndex(Index) || !bHasHole[Index])
	{
		return false;
	}
	OutPoint = HolePoints[Index];
	OutNormal = HoleNormals[Index];
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UAirLeakComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double Now = GetServerNow();
	RefreshHoles(Now);

	if (HasServerAuthority())
	{
		ServerUpdateZones(Now);
		ServerTickLeakMoods(DeltaTime);
		ServerCheckPlugs();
		ServerUpdateCorks(Now);
		ServerPullBodies(DeltaTime, Now);
	}

	if (TTMAirLeakLocal::GTTMAirLeakShowDebug && GetNetMode() != NM_DedicatedServer)
	{
		DrawDebug();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: zones

bool UAirLeakComponent::IsShipDocked() const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	return (Nav && Nav->GetNavMode() == EShipNavMode::Docked) || (Damage && Damage->IsBillFrozen());
}

void UAirLeakComponent::ServerSetZone(EShipDamageZone Zone, const FAirLeakZoneNetState& NewState)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!Zones.IsValidIndex(Index) || Zones[Index] == NewState)
	{
		return;
	}
	Zones[Index] = NewState;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	BroadcastChanges();
}

void UAirLeakComponent::ServerUpdateZones(double Now)
{
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage || LastDamageState.Num() != ShipDamage::ZoneCount)
	{
		return;
	}
	const bool bDocked = IsShipDocked();
	// Ship layout pass: the hold is the airlock. While its cycle has it vented there is no air in it to leak.
	const bool bHoldVented = TTMEvaAccess::IsHoldVented(this);

	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (!ShipDamage::CanZoneLeakAir(Zone))
		{
			continue;
		}
		const FShipZoneNetState DamageState = Damage->GetZoneState(Zone);
		const bool bHoled = DamageState.State == EShipZoneState::Holed;
		if (!bServerSeeded)
		{
			LastDamageState[Index] = DamageState.State;
			LastHitSerial[Index] = DamageState.HitSerial;
		}
		const bool bNewHole = bHoled && LastDamageState[Index] != EShipZoneState::Holed;
		const bool bHit = DamageState.HitSerial != LastHitSerial[Index];
		LastDamageState[Index] = DamageState.State;
		LastHitSerial[Index] = DamageState.HitSerial;

		// A hit on the zone knocks whatever sits in the hole out of it (a cork pops free)
		if (bHit && Zones[Index].PlugKind != EAirLeakPlugKind::None)
		{
			AActor* Plug = Zones[Index].PlugActor;
			const bool bCrew = Zones[Index].PlugKind == EAirLeakPlugKind::Crew;
			ServerReleasePlug(Zone, false, TEXT("hit on the zone"));
			FVector Point, Normal;
			ACargoCrate* Crate = Cast<ACargoCrate>(Plug);
			if (!bCrew && Crate && GetHole(Zone, Point, Normal))
			{
				Crate->Kick(Normal * Tuning.HitKnockOffSpeedCmS);
			}
		}

		// Open: Holed, not sealed by a repair (UShipDamageComponent::IsZoneLeakingAir: tape, a seated plate; plugs are not
		// part of it), not docked. While something of ours plugs it only the zone state and docking count, so a plate the
		// repair component seats under our plug (it releases the plug first) never makes us unlock its plate.
		FAirLeakZoneNetState State = Zones[Index];
		bool bOpen = false;
		const bool bNoAir = bDocked || (bHoldVented && Zone == EShipDamageZone::CargoHold);
		if (State.PlugKind != EAirLeakPlugKind::None)
		{
			bOpen = bHoled && !bNoAir;
			if (!bOpen)
			{
				ServerReleasePlug(Zone, false, bDocked ? TEXT("the ship docked") : (bNoAir ? TEXT("the hold is vented") : TEXT("the hole was closed")));
				State = Zones[Index];
			}
		}
		else
		{
			bOpen = bHoled && !bNoAir && Damage->IsZoneLeakingAir(Zone);
		}
		State.bHoleOpen = bOpen;
		State.bLeaking = bOpen && State.PlugKind == EAirLeakPlugKind::None;
		if (!bHoled)
		{
			State.BurstStartServerTime = -1.0;
		}

		// The burst: the zone just went Holed (any cause)
		if (bNewHole && bOpen && bServerSeeded)
		{
			State.BurstStartServerTime = Now;
			UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s holed: air rushing out (burst %.1f s at x%.1f)."), ShipDamage::GetZoneId(Zone),
				Tuning.BurstSeconds, Tuning.BurstMultiplier);
			if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
			{
				if (Tuning.BurstCameraJolt > 0.f)
				{
					Volume->PlayCameraJolt(Tuning.BurstCameraJolt);
				}
				FVector Point, Normal;
				if (Tuning.BurstPassengerSway > 0.f && GetHole(Zone, Point, Normal))
				{
					const FVector Toward = (Point - Volume->GetActorLocation()).GetSafeNormal2D();
					if (!Toward.IsNearlyZero())
					{
						Volume->NotifyPassengerSway(Toward, Tuning.BurstPassengerSway);
					}
				}
			}
		}
		else if (bNewHole && !bOpen && bDocked)
		{
			UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s holed while docked: the depot berth is pressurised, no leak."), ShipDamage::GetZoneId(Zone));
		}
		ServerSetZone(Zone, State);
	}
	bServerSeeded = true;
}

void UAirLeakComponent::ServerReleasePlug(EShipDamageZone Zone, bool bLeaveLocked, const TCHAR* Why)
{
	using namespace TTMAirLeakLocal;

	const int32 Index = static_cast<int32>(Zone);
	if (!HasServerAuthority() || !Zones.IsValidIndex(Index) || Zones[Index].PlugKind == EAirLeakPlugKind::None)
	{
		return;
	}
	FAirLeakZoneNetState State = Zones[Index];
	AActor* Actor = State.PlugActor;
	const EAirLeakPlugKind Kind = State.PlugKind;

	if (Kind == EAirLeakPlugKind::Crew)
	{
		if (CorkWriggleStart.IsValidIndex(Index))
		{
			CorkWriggleStart[Index] = -1.0;
		}
		if (APawn* Pawn = Cast<APawn>(Actor))
		{
			CorkCooldownUntil.Add(Pawn, GetServerNow() + Tuning.CorkCooldownSeconds);
		}
		UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s: %s pops free of the hole (%s). *pop*"), ShipDamage::GetZoneId(Zone), *AirLeakActorLabel(Actor), Why);
	}
	else
	{
		if (ACargoCrate* Crate = Cast<ACargoCrate>(Actor))
		{
			if (!bLeaveLocked)
			{
				// Only our own lock: still where we pinned it and not taken away (a used-up or lost tool, a reset elsewhere)
				const bool bStillOurs = PlugPinnedLocation.IsValidIndex(Index)
					&& FVector::Dist(Crate->GetActorLocation(), PlugPinnedLocation[Index]) <= AirLeakPinnedToleranceCm;
				if (Crate->IsSecured() && bStillOurs && !Crate->IsHidden())
				{
					Crate->SetSecured(false);
				}
				if (PlugPrevGrabReleasesLock.IsValidIndex(Index))
				{
					Crate->SetGrabReleasesLock(PlugPrevGrabReleasesLock[Index]);
				}
			}
		}
		UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s unplugged: %s %s (%s)."), ShipDamage::GetZoneId(Zone), AirLeakPlugKindName(Kind), *AirLeakActorLabel(Actor), Why);
	}

	State.PlugKind = EAirLeakPlugKind::None;
	State.PlugActor = nullptr;
	State.bLeaking = State.bHoleOpen;
	ServerSetZone(Zone, State);
	OnHoleUnplugged.Broadcast(Zone, Actor, Kind);
}

void UAirLeakComponent::ServerCheckPlugs()
{
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		const FAirLeakZoneNetState& State = Zones[Index];
		if (State.PlugKind == EAirLeakPlugKind::None || State.PlugKind == EAirLeakPlugKind::Crew)
		{
			continue;
		}
		const ACargoCrate* Crate = Cast<ACargoCrate>(State.PlugActor.Get());
		if (!Crate || !IsValid(Crate))
		{
			ServerReleasePlug(ShipDamage::ZoneFromIndex(Index), false, TEXT("plug gone"));
		}
		else if (!Crate->IsSecured())
		{
			// Grabbed off (the grab releases our lock) or unlocked by someone else (a reset)
			ServerReleasePlug(ShipDamage::ZoneFromIndex(Index), false, Crate->IsHeld() ? TEXT("pulled off by hand") : TEXT("unlocked"));
		}
		else if (Crate->IsHidden())
		{
			ServerReleasePlug(ShipDamage::ZoneFromIndex(Index), false, TEXT("removed"));
		}
	}
}

void UAirLeakComponent::ServerResetAll(const TCHAR* Why)
{
	using namespace TTMAirLeakLocal;

	if (!HasServerAuthority())
	{
		return;
	}
	// Plugs: the mission reset puts crates, bags and tools back itself (and releases their locks). One still sitting where
	// we pinned it (nothing reset it, or not yet) is unlocked here; its grab rule goes back either way.
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		const FAirLeakZoneNetState& State = Zones[Index];
		if (State.PlugKind == EAirLeakPlugKind::None || State.PlugKind == EAirLeakPlugKind::Crew)
		{
			continue;
		}
		if (ACargoCrate* Crate = Cast<ACargoCrate>(State.PlugActor.Get()))
		{
			if (PlugPrevGrabReleasesLock.IsValidIndex(Index))
			{
				Crate->SetGrabReleasesLock(PlugPrevGrabReleasesLock[Index]);
			}
			if (Crate->IsSecured() && PlugPinnedLocation.IsValidIndex(Index)
				&& FVector::Dist(Crate->GetActorLocation(), PlugPinnedLocation[Index]) <= AirLeakPinnedToleranceCm)
			{
				Crate->SetSecured(false);
			}
		}
	}

	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		ServerSetZone(ShipDamage::ZoneFromIndex(Index), FAirLeakZoneNetState());
	}
	if (CorkWriggleStart.Num() == ShipDamage::ZoneCount)
	{
		CorkWriggleStart.Init(-1.0, ShipDamage::ZoneCount);
	}
	CorkCooldownUntil.Reset();
	BagPlugCharged.Reset();
	if (LeakMoodClock.Num() == ShipDamage::ZoneCount)
	{
		LeakMoodClock.Init(0.f, ShipDamage::ZoneCount);
	}
	CachedBodies.Reset();
	CachedBodyHoleMask.Reset();
	bServerSeeded = false;
	if (LostCount + PlugCount + CorkCount > 0)
	{
		UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] Reset (%s): last mission %d lost through holes, %d plugs, %d corks, peak %d bodies pulled."),
			Why, LostCount, PlugCount, CorkCount, PeakPulledBodies);
	}
	LostCount = 0;
	PlugCount = 0;
	CorkCount = 0;
	PeakPulledBodies = 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: the pull, losses and plugs

void UAirLeakComponent::ServerPullBodies(float DeltaSeconds, double Now)
{
	using namespace TTMAirLeakLocal;

	struct FLeakHole
	{
		EShipDamageZone Zone;
		FVector Point;
		FVector Normal;
		float Multiplier;
	};
	TArray<FLeakHole, TInlineAllocator<4>> Holes;
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		const FAirLeakZoneNetState& State = Zones[Index];
		FLeakHole Hole;
		Hole.Zone = ShipDamage::ZoneFromIndex(Index);
		if (State.bLeaking && GetHole(Hole.Zone, Hole.Point, Hole.Normal))
		{
			const bool bBurst = State.BurstStartServerTime >= 0.0 && Now - State.BurstStartServerTime < Tuning.BurstSeconds;
			Hole.Multiplier = bBurst ? Tuning.BurstMultiplier : 1.f;
			Holes.Add(Hole);
		}
	}

	if (Holes.Num() == 0)
	{
		if (bWasLeaking)
		{
			bWasLeaking = false;
			bLoggedPullCensus = false;
			UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] No hole leaks now (peak %d bodies pulled in one frame, cap %d)."), PeakPulledBodies, Tuning.MaxPulledBodies);
		}
		CachedBodies.Reset();
		CachedBodyHoleMask.Reset();
		return;
	}
	bWasLeaking = true;

	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	if (!Volume)
	{
		return;
	}

	const float Reach = FMath::Max(Tuning.PullRangeCm, Tuning.NearLiftRangeCm);
	if (Now >= NextBodyRefreshTime)
	{
		NextBodyRefreshTime = Now + AirLeakBodyRefreshSeconds;
		TArray<UPrimitiveComponent*> Bodies;
		Volume->GatherLooseBodies(Bodies);	// loose (simulating, not secured) roots inside the ship, pawns excluded

		struct FInRange
		{
			float Nearest;
			UPrimitiveComponent* Body;
			uint8 Mask;
		};
		TArray<FInRange> InRange;
		const UWorld* SightWorld = GetWorld();
		int32 InReach = 0;
		int32 Blocked = 0;
		FString FirstBlock;
		for (UPrimitiveComponent* Body : Bodies)
		{
			// The holes it can see (no pull through walls into the next room), and the nearest of them
			const FVector Centre = Body->GetCenterOfMass();
			float Nearest = TNumericLimits<float>::Max();
			uint8 Mask = 0;
			for (const FLeakHole& Hole : Holes)
			{
				const float Distance = static_cast<float>(FVector::Dist(Hole.Point, Centre));
				if (Distance > Reach + Body->Bounds.SphereRadius)
				{
					continue;
				}
				++InReach;
				FString Blocker;
				if (AirLeakHasLine(SightWorld, Hole.Point, Hole.Normal, Centre, Body->GetOwner(), Body->GetCollisionObjectType(), &Blocker))
				{
					Mask |= static_cast<uint8>(1u << static_cast<uint32>(Hole.Zone));
					Nearest = FMath::Min(Nearest, Distance);
				}
				else
				{
					++Blocked;
					if (FirstBlock.IsEmpty())
					{
						FirstBlock = FString::Printf(TEXT("%s blocked by %s"), *GetNameSafe(Body->GetOwner()), *Blocker);
					}
				}
			}
			if (Mask != 0)
			{
				InRange.Add({ Nearest, Body, Mask });
			}
		}
		if (!bLoggedPullCensus)
		{
			// Once per leak: what the pull sees (a leak that pulls nothing says why)
			bLoggedPullCensus = true;
			UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] Pull census: %d loose bod%s in the interior volume, %d hole sighting(s) in reach, %d in sight, %d blocked%s%s."),
				Bodies.Num(), Bodies.Num() == 1 ? TEXT("y") : TEXT("ies"), InReach, InRange.Num(), Blocked,
				FirstBlock.IsEmpty() ? TEXT("") : TEXT(": "), *FirstBlock);
		}
		InRange.Sort([](const FInRange& A, const FInRange& B) { return A.Nearest < B.Nearest; });
		if (InRange.Num() > Tuning.MaxPulledBodies)
		{
			if (!bLoggedBodyCap)
			{
				bLoggedBodyCap = true;
				UE_LOG(LogShipAirLeak, Warning, TEXT("[Leak] %d loose bodies near leaking holes; only the nearest %d are pulled (MaxPulledBodies)."),
					InRange.Num(), Tuning.MaxPulledBodies);
			}
			InRange.SetNum(Tuning.MaxPulledBodies);
		}
		CachedBodies.Reset(InRange.Num());
		CachedBodyHoleMask.Reset(InRange.Num());
		for (const FInRange& Entry : InRange)
		{
			CachedBodies.Add(Entry.Body);
			CachedBodyHoleMask.Add(Entry.Mask);
		}
	}

	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;

	struct FCapture
	{
		EShipDamageZone Zone;
		TWeakObjectPtr<UPrimitiveComponent> Body;
		FVector ClosestPoint;
	};
	TArray<FCapture, TInlineAllocator<4>> Captures;
	int32 Pulled = 0;

	for (int32 BodyIndex = 0; BodyIndex < CachedBodies.Num(); ++BodyIndex)
	{
		UPrimitiveComponent* Body = CachedBodies[BodyIndex].Get();
		const uint8 VisibleMask = CachedBodyHoleMask.IsValidIndex(BodyIndex) ? CachedBodyHoleMask[BodyIndex] : 0;
		AActor* Owner = Body ? Body->GetOwner() : nullptr;
		if (!Body || !Owner || !Body->IsSimulatingPhysics() || Owner->IsHidden())
		{
			continue;
		}
		const ACargoCrate* Crate = Cast<ACargoCrate>(Owner);
		// Ship layout section 18: a bag on the LUGGAGE rack (in the hold) is secured like a strapped crate
		if (Crate && (Crate->IsSecured() || AHoldVolume::IsRackedBag(Crate)))
		{
			continue;
		}
		const FVector Centre = Body->GetCenterOfMass();
		const bool bHeld = AirLeakIsHeld(Owner);
		const float Share = bHeld ? Tuning.HeldShare : 1.f;
		const float Mass = Body->GetMass();
		const bool bLight = Mass <= Tuning.LightMaxMassKg;

		FVector PullG = FVector::ZeroVector;
		float LiftG = 0.f;
		float NearestDistance = TNumericLimits<float>::Max();
		const FLeakHole* Nearest = nullptr;
		for (const FLeakHole& Hole : Holes)
		{
			if ((VisibleMask & (1u << static_cast<uint32>(Hole.Zone))) == 0)
			{
				continue;
			}
			const FVector ToHole = Hole.Point - Centre;
			const float Distance = static_cast<float>(ToHole.Size());
			if (Distance < NearestDistance)
			{
				NearestDistance = Distance;
				Nearest = &Hole;
			}
			if (Distance < 1.f)
			{
				continue;
			}
			PullG += (ToHole / Distance) * (Tuning.SteadyPullG * Hole.Multiplier * AirLeakFalloff(Distance, Tuning.FullPullDistanceCm, Tuning.PullRangeCm));
			if (bLight)
			{
				LiftG = FMath::Max(LiftG, Tuning.NearLiftG * AirLeakFalloff(Distance, Tuning.NearLiftFullCm, Tuning.NearLiftRangeCm));
			}
		}
		if (!Nearest)
		{
			continue;
		}
		const float PullSize = static_cast<float>(PullG.Size());
		if (PullSize > Tuning.MaxTotalPullG && PullSize > KINDA_SMALL_NUMBER)
		{
			PullG *= Tuning.MaxTotalPullG / PullSize;
		}

		// At the hole: an unheld body touching it is taken (after the loop: a plug changes what leaks)
		if (!bHeld && NearestDistance - Body->Bounds.SphereRadius <= Tuning.CaptureDistanceCm)
		{
			FVector Closest = Nearest->Point;
			const float ToCollision = Body->GetClosestPointOnCollision(Nearest->Point, Closest);
			if (ToCollision >= 0.f && ToCollision <= Tuning.CaptureDistanceCm)
			{
				Captures.Add({ Nearest->Zone, Body, Closest });
				continue;
			}
		}

		if (PullG.IsNearlyZero(1.e-4) && LiftG <= 0.f)
		{
			continue;
		}

		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		const FVector TowardNearest = (Nearest->Point - Centre).GetSafeNormal();
		const float Taper = AirLeakSpeedTaper(static_cast<float>(FVector::DotProduct(Velocity, TowardNearest)), Tuning.MaxPullSpeedCmS);
		if (Taper <= 0.f)
		{
			continue;
		}
		const float Friction = AirLeakBodyFriction(Body);
		const FVector PullFlat(PullG.X, PullG.Y, 0.0);
		const float PullFlatG = static_cast<float>(PullFlat.Size());
		// Grip relief only cancels floor friction: none once the near lift carries the body (it is off the floor)
		const float ReliefG = bLight ? Tuning.LightGripRelief * Friction * (1.f - FMath::Clamp(LiftG, 0.f, 1.f)) : 0.f;

		// A body that cannot move with this pull stays asleep (Docs/Gotchas.md: a push that cannot win still wakes it
		// every frame): heavy bodies need the bare pull to beat their friction, light ones always come loose in range.
		if (!Body->IsAnyRigidBodyAwake())
		{
			const bool bCanMove = LiftG > 0.f || (PullFlatG >= AirLeakMinWakePullG && PullFlatG + ReliefG > Friction);
			if (!bCanMove)
			{
				continue;
			}
			Body->WakeAllRigidBodies();
		}

		const FVector Accel = (PullG + FVector::UpVector * LiftG) * (Gravity * Taper * Share);
		Body->AddForce(Accel, NAME_None, true);	// acceleration change: mass independent
		if (ReliefG > 0.f && !PullFlat.IsNearlyZero(1.e-4))
		{
			// Grip relief at floor level, under the centre of mass (no tipping couple), along the flat part of the pull
			const FVector BasePoint(Centre.X, Centre.Y, Body->Bounds.Origin.Z - Body->Bounds.BoxExtent.Z);
			Body->AddForceAtLocation(PullFlat.GetSafeNormal() * (ReliefG * Gravity * Taper * Share * Mass), BasePoint);
		}
		++Pulled;
	}
	PeakPulledBodies = FMath::Max(PeakPulledBodies, Pulled);

	for (const FCapture& Capture : Captures)
	{
		UPrimitiveComponent* Body = Capture.Body.Get();
		if (Body && IsZoneLeaking(Capture.Zone))
		{
			ServerTakeBody(Capture.Zone, Body, Capture.ClosestPoint);
		}
	}
}

void UAirLeakComponent::ServerTakeBody(EShipDamageZone Zone, UPrimitiveComponent* Body, const FVector& ClosestPoint)
{
	AActor* Prop = Body ? Body->GetOwner() : nullptr;
	if (!Prop || Prop->IsA<APawn>())
	{
		return;
	}
	// A patch plate sucked onto the hole is a seated, stuck plate (F5.4): the repair component takes it if it can
	if (APatchPlateTool* Plate = Cast<APatchPlateTool>(Prop))
	{
		UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		if (Repair && Repair->ServerSeatPlate(Plate, Zone, false))
		{
			UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s: a patch plate was sucked onto the hole and seats there, crooked (stuck)."), ShipDamage::GetZoneId(Zone));
			return;
		}
	}
	if (Body->Bounds.SphereRadius < Tuning.SmallMaxRadiusCm)
	{
		ServerLoseThroughHole(Zone, Prop);
	}
	else
	{
		ServerPlugWithProp(Zone, Prop, ClosestPoint);
	}
}

void UAirLeakComponent::ServerLoseThroughHole(EShipDamageZone Zone, AActor* Prop)
{
	using namespace TTMAirLeakLocal;

	const int32 Index = static_cast<int32>(Zone);
	if (!Prop || !Zones.IsValidIndex(Index))
	{
		return;
	}
	const FString Label = AirLeakActorLabel(Prop);

	// Listeners (the bill, the run's stats) see the prop before it goes
	OnPropLostThroughHole.Broadcast(Zone, Prop);

	const TCHAR* How = TEXT("removed");
	if (ARepairTool* Tool = Cast<ARepairTool>(Prop))
	{
		// A tool: gone for this run (hidden, no collision); its home replaces it at MissionStart
		if (Tool->IsLost())
		{
			return;
		}
		Tool->MarkLost(TEXT("lost through a hole"));
		How = TEXT("tool lost for this run");
	}
	else if (UCargoItemComponent* Item = Prop->FindComponentByClass<UCargoItemComponent>())
	{
		if (Item->IsRemovedByGroundCrew())
		{
			return;
		}
		ULaunchSequenceComponent* Sequence = ULaunchSequenceComponent::Get(this);
		if (Sequence && AirLeakTryLoseOverboard(Sequence, Prop, Item))
		{
			How = TEXT("lost overboard, billed");
		}
		else
		{
			// The ground crew's removal (out of hands, hidden, no collision); the manifest marks it lost. Not billed here:
			// the launch sequence's lost-overboard path is not public yet (OnPropLostThroughHole carries it).
			TTMCargoCrateBridge::ResetCrate(Prop, Prop->GetActorTransform());
			Item->SetRemovedByGroundCrew(true);
			if (UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this))
			{
				Manifest->MarkCrateLost(Prop);
			}
			How = TEXT("removed (cargo item; bill via OnPropLostThroughHole)");
		}
	}
	else if (Prop->ActorHasTag(APaperCup::CupTag))
	{
		Prop->Destroy();
		How = TEXT("cup destroyed");
	}
	else if (ACargoCrate* Crate = Cast<ACargoCrate>(Prop))
	{
		// A generic prop: parked outside the hull, hidden and locked (a later reset puts it back and shows it)
		FVector Point, Normal;
		FTransform Parked = Prop->GetActorTransform();
		if (GetHole(Zone, Point, Normal))
		{
			Parked.SetLocation(Point - Normal * AirLeakParkOutsideCm);
		}
		Crate->SecureAt(Parked);
		Prop->SetActorHiddenInGame(true);
		Prop->SetActorEnableCollision(false);
		How = TEXT("parked outside, hidden");
	}
	else
	{
		Prop->Destroy();
		How = TEXT("destroyed");
	}

	FAirLeakZoneNetState State = Zones[Index];
	++State.LossSerial;
	ServerSetZone(Zone, State);
	++LostCount;
	UE_LOG(LogShipAirLeak, Warning, TEXT("[Leak] Lost through the hole (%s): %s (%s)."), ShipDamage::GetZoneId(Zone), *Label, How);
}

void UAirLeakComponent::ServerPlugWithProp(EShipDamageZone Zone, AActor* Prop, const FVector& ClosestPoint)
{
	using namespace TTMAirLeakLocal;

	const int32 Index = static_cast<int32>(Zone);
	ACargoCrate* Crate = Cast<ACargoCrate>(Prop);
	FVector Point, Normal;
	if (!Crate || !Zones.IsValidIndex(Index) || Zones[Index].PlugKind != EAirLeakPlugKind::None || Crate->IsSecured() || Crate->IsHeld()
		|| !GetHole(Zone, Point, Normal))
	{
		return;
	}

	EAirLeakPlugKind Kind = EAirLeakPlugKind::Prop;
	if (Prop->IsA<APatchPlateTool>())
	{
		Kind = EAirLeakPlugKind::Plate;
	}
	else if (AirLeakFindLuggageEntry(this, Prop))
	{
		Kind = EAirLeakPlugKind::Bag;
	}

	// Snap it onto the hole: its nearest point to the hole point moves to just in front of it (a short, clamped move),
	// then lock it there with the crates' replicated secured lock (clients snap, no slide). A grab pulls it off.
	FVector Delta = (Point + Normal * Tuning.PlugSurfaceGapCm) - ClosestPoint;
	Delta = Delta.GetClampedToMaxSize(Tuning.CaptureDistanceCm + AirLeakMaxSnapExtraCm);
	FTransform Pinned = Prop->GetActorTransform();
	Pinned.AddToTranslation(Delta);

	PlugPrevGrabReleasesLock[Index] = Crate->GetGrabReleasesLock();
	Crate->SecureAt(Pinned);
	Crate->SetGrabReleasesLock(true);
	PlugPinnedLocation[Index] = Pinned.GetLocation();

	FAirLeakZoneNetState State = Zones[Index];
	State.PlugKind = Kind;
	State.PlugActor = Prop;
	State.bLeaking = false;
	ServerSetZone(Zone, State);
	++PlugCount;
	UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s plugged by a %s: %s (snapped %.0f cm). The leak stops; grab it to pull it off."),
		ShipDamage::GetZoneId(Zone), AirLeakPlugKindName(Kind), *AirLeakActorLabel(Prop), Delta.Size());

	if (Kind == EAirLeakPlugKind::Bag)
	{
		ServerChargeBagPlug(Prop);
	}
	OnHolePlugged.Broadcast(Zone, Prop, Kind);
}

void UAirLeakComponent::ServerTickLeakMoods(float DeltaSeconds)
{
	if (LeakMoodClock.Num() != Zones.Num() || LastDamageState.Num() != Zones.Num())
	{
		return;
	}
	UPassengerManifestComponent* Passengers = nullptr;
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		// Only a weld (the zone no longer Holed) resets the clock; anything that stops the air only pauses it
		if (LastDamageState[Index] != EShipZoneState::Holed)
		{
			LeakMoodClock[Index] = 0.f;
			continue;
		}
		if (!Zones[Index].bLeaking)
		{
			continue;
		}
		LeakMoodClock[Index] += DeltaSeconds;
		const float Every = FMath::Max(Tuning.LeakMoodEverySeconds, 1.f);
		if (LeakMoodClock[Index] < Every)
		{
			continue;
		}
		LeakMoodClock[Index] -= Every;
		if (!Passengers)
		{
			Passengers = UPassengerManifestComponent::Get(this);
		}
		if (Passengers && Tuning.LeakMoodTick != 0.f)
		{
			const int32 Count = Passengers->ApplyCabinMood(Tuning.LeakMoodTick, TEXT("air leak"), TEXT("Is it me, or is it drafty in here?"),
				EPassengerSpeechTone::Grumble);
			if (Count > 0)
			{
				UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s leaking: mood %+.0f to %d passenger(s) aboard."),
					ShipDamage::GetZoneId(ShipDamage::ZoneFromIndex(Index)), Tuning.LeakMoodTick, Count);
			}
		}
	}
}

void UAirLeakComponent::ServerChargeBagPlug(AActor* Bag)
{
	using namespace TTMAirLeakLocal;

	const FCargoManifestEntry* Entry = AirLeakFindLuggageEntry(this, Bag);
	if (!Entry || BagPlugCharged.Contains(Entry->ManifestId))
	{
		return;
	}
	BagPlugCharged.Add(Entry->ManifestId);

	const UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this);
	if (!Passengers)
	{
		return;
	}
	const FName BagId = Entry->ManifestId;
	const FPassengerManifestEntry* Owner = Passengers->GetManifest().Entries.FindByPredicate([BagId](const FPassengerManifestEntry& E) { return E.BagId == BagId; });
	APassengerCharacter* Passenger = Owner ? Owner->Passenger.Get() : nullptr;
	if (!Passenger || Owner->bLeftBehind || Passenger->GetNetState().bRemoved)
	{
		return;
	}
	Passenger->AddMood(Tuning.BagPlugMood, TEXT("own bag plugged a hole"));
	Passenger->Say(TEXT("My suitcase is NOT a hull plate!"), EPassengerSpeechTone::Grumble);
	UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] Bag %s plugs a hole: its owner %s takes %.0f mood."), *BagId.ToString(), *Passenger->GetName(), Tuning.BagPlugMood);
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: the human cork

void UAirLeakComponent::ServerNotifyCorkJump(APawn* Pawn)
{
	if (!HasServerAuthority() || !Pawn || CorkWriggleStart.Num() != Zones.Num())
	{
		return;
	}
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		if (Zones[Index].PlugKind == EAirLeakPlugKind::Crew && Zones[Index].PlugActor == Pawn && CorkWriggleStart[Index] < 0.0)
		{
			CorkWriggleStart[Index] = GetServerNow();
			UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s wriggles (%.1f s to pop free of %s)."), *TTMAirLeakLocal::AirLeakActorLabel(Pawn),
				Tuning.CorkWriggleSeconds, ShipDamage::GetZoneId(ShipDamage::ZoneFromIndex(Index)));
		}
	}
}

void UAirLeakComponent::ServerUpdateCorks(double Now)
{
	using namespace TTMAirLeakLocal;

	if (CorkWriggleStart.Num() != Zones.Num())
	{
		return;
	}

	// Existing corks: left, moved off, wriggled free, cork turned off
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		if (Zones[Index].PlugKind != EAirLeakPlugKind::Crew)
		{
			continue;
		}
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const ACharacter* Character = Cast<ACharacter>(Zones[Index].PlugActor.Get());
		FVector Point, Normal;
		if (!Tuning.bHumanCork)
		{
			ServerReleasePlug(Zone, false, TEXT("cork turned off"));
		}
		// Stage 17 V2 (Should): a cork that blacks out or dies stays a cork while the body stays within reach, with or
		// without a controller (V3 unpossesses the dead)
		else if (!Character || !IsValid(Character) || (!Character->IsPlayerControlled() && !UCrewVitalsComponent::IsDown(Character)))
		{
			ServerReleasePlug(Zone, false, TEXT("left"));
		}
		else if (!GetHole(Zone, Point, Normal) || AirLeakCapsuleDistance(Character, Point) > Tuning.CorkBreakDistanceCm)
		{
			ServerReleasePlug(Zone, false, TEXT("moved off the hole"));
		}
		else if (CorkWriggleStart[Index] >= 0.0 && Now - CorkWriggleStart[Index] >= Tuning.CorkWriggleSeconds)
		{
			ServerReleasePlug(Zone, false, TEXT("wriggled free"));
		}
	}

	if (!Tuning.bHumanCork)
	{
		return;
	}
	bool bAnyLeaking = false;
	for (const FAirLeakZoneNetState& State : Zones)
	{
		bAnyLeaking |= State.bLeaking;
	}
	if (!bAnyLeaking)
	{
		return;
	}

	// New corks: a walking player against a leaking hole, not walking away
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		ACharacter* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
		const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
		if (!Movement || !Movement->IsMovingOnGround() || IsPawnCorked(Character))
		{
			continue;
		}
		if (const double* Until = CorkCooldownUntil.Find(Character))
		{
			if (Now < *Until)
			{
				continue;
			}
		}
		for (int32 Index = 0; Index < Zones.Num(); ++Index)
		{
			const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
			FVector Point, Normal;
			if (!Zones[Index].bLeaking || !GetHole(Zone, Point, Normal) || AirLeakCapsuleDistance(Character, Point) > Tuning.CorkDistanceCm)
			{
				continue;
			}
			const FVector Away = (Character->GetActorLocation() - Point).GetSafeNormal2D();
			if (FVector::DotProduct(Movement->Velocity, Away) > Tuning.CorkMaxAwaySpeedCmS)
			{
				continue;
			}
			FAirLeakZoneNetState State = Zones[Index];
			State.PlugKind = EAirLeakPlugKind::Crew;
			State.PlugActor = Character;
			State.bLeaking = false;
			CorkWriggleStart[Index] = -1.0;
			ServerSetZone(Zone, State);
			++CorkCount;
			UE_LOG(LogShipAirLeak, Log, TEXT("[Leak] %s corked: %s is the hull now. *thwump* (Jump to wriggle free.)"), ShipDamage::GetZoneId(Zone),
				*AirLeakActorLabel(Character));
			OnHolePlugged.Broadcast(Zone, Character, EAirLeakPlugKind::Crew);
			break;
		}
	}

	// Forget old cooldowns
	for (auto It = CorkCooldownUntil.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid() || Now >= It->Value)
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug

void UAirLeakComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	using namespace TTMAirLeakLocal;

	FString Line;
	const double Now = GetServerNow();
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		const FAirLeakZoneNetState& State = Zones[Index];
		if (!State.bHoleOpen && State.PlugKind == EAirLeakPlugKind::None)
		{
			continue;
		}
		Line += FString::Printf(TEXT(" | %s "), ShipDamage::GetZoneId(ShipDamage::ZoneFromIndex(Index)));
		if (State.bLeaking)
		{
			const bool bBurst = State.BurstStartServerTime >= 0.0 && Now - State.BurstStartServerTime < Tuning.BurstSeconds;
			Line += bBurst ? TEXT("leaking (burst)") : TEXT("leaking");
		}
		else if (State.PlugKind == EAirLeakPlugKind::Crew)
		{
			Line += FString::Printf(TEXT("corked: %s"), *AirLeakActorLabel(State.PlugActor));
		}
		else if (State.PlugKind != EAirLeakPlugKind::None)
		{
			Line += FString::Printf(TEXT("plugged: %s %s"), AirLeakPlugKindName(State.PlugKind), *AirLeakActorLabel(State.PlugActor));
		}
		else
		{
			Line += TEXT("open");
		}
		if (!bHasHole.IsValidIndex(Index) || !bHasHole[Index])
		{
			Line += TEXT(" (no zone actor: no pull)");
		}
	}
	if (!Line.IsEmpty() || LostCount + PlugCount + CorkCount > 0)
	{
		if (HasServerAuthority())
		{
			Line += FString::Printf(TEXT(" | lost %d, plugs %d, corks %d, pulled %d (peak %d)"), LostCount, PlugCount, CorkCount, CachedBodies.Num(), PeakPulledBodies);
		}
		OutLines.Add(TEXT("Leak") + Line);
	}
}

void UAirLeakComponent::DrawDebug() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		FVector Point, Normal;
		if (!GetHole(ShipDamage::ZoneFromIndex(Index), Point, Normal))
		{
			continue;
		}
		const FAirLeakZoneNetState& State = Zones[Index];
		const FColor Colour = State.bLeaking ? FColor::Red : (State.PlugKind != EAirLeakPlugKind::None ? FColor::Yellow : FColor(120, 120, 120));
		DrawDebugSphere(World, Point, Tuning.CaptureDistanceCm, 12, Colour, false, -1.f, SDPG_Foreground, 1.f);
		DrawDebugDirectionalArrow(World, Point, Point + Normal * 60.f, 15.f, Colour, false, -1.f, SDPG_Foreground, 1.f);
		if (State.bLeaking)
		{
			DrawDebugSphere(World, Point, Tuning.FullPullDistanceCm, 16, FColor(255, 120, 60), false, -1.f, 0, 0.5f);
			DrawDebugSphere(World, Point, Tuning.NearLiftFullCm, 16, FColor(80, 200, 255), false, -1.f, 0, 0.5f);
			DrawDebugCircle(World, Point, Tuning.PlayerDriftRangeCm, 48, FColor(255, 60, 60), false, -1.f, 0, 1.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		}
		if (const AActor* Plug = State.PlugActor.Get())
		{
			DrawDebugLine(World, Point, Plug->GetActorLocation(), FColor::Yellow, false, -1.f, SDPG_Foreground, 2.f);
		}
	}
}
