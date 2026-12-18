// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaJobPhysics.h"
#include "EVA/EvaToolBelt.h"
#include "EVA/EvaOutsideParts.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaJobTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPerf.h"
#include "Physics/CargoCrate.h"
#include "HAL/IConsoleManager.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/ShipDamageTypes.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Repair/RepairTool.h"
#include "Physics/GrabbableComponent.h"
#include "GameFramework/Controller.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"

namespace TTMEvaJobPhysicsLocal
{
	TAutoConsoleVariable<int32> CVarEvaJobPerfLog(TEXT("ttm.Eva.PerfLog"), 0,
		TEXT("1: log the F6b EVA job physics timers (game-thread ms per frame) every 5 s."));
	TAutoConsoleVariable<int32> CVarEvaJobPlateCcd(TEXT("ttm.Eva.PlateCCD"), 1,
		TEXT("1: continuous collision on hull plates (applied on the next prop scan, every second)."));
	TAutoConsoleVariable<int32> CVarEvaJobPlateHullGuard(TEXT("ttm.Eva.PlateHullGuard"), 1,
		TEXT("1: a held plate outside that went through the hull is put back on the holder's side."));

	constexpr double EvaJobPerfWindowSeconds = 5.0;
	/** The through-the-hull guard runs at most this often per plate (s), and logs its first few moves per plate at Warning. */
	constexpr double EvaJobHullGuardSeconds = 0.25;
	constexpr int32 EvaJobHullGuardWarnings = 3;
	/** A plate that slipped during its holder's docking reel-in: put beside them this long (s) after they are aboard
	 *  while it is still outside, and forgotten after this long (s) if they never come aboard. */
	constexpr double EvaJobComeAlongDelaySeconds = 0.5;
	constexpr double EvaJobComeAlongGiveUpSeconds = 20.0;

	/** Fixed ship geometry only: not a pawn (a crewmate floating in the way), not a prop (crates, tools, the dish, a
	 *  plate on its rack), nothing simulating, nothing query-only (Use boxes, triggers). */
	bool EvaJobIsFixedGeometry(const UPrimitiveComponent* Component)
	{
		if (!Component || Component->IsSimulatingPhysics() || Component->GetCollisionEnabled() == ECollisionEnabled::QueryOnly)
		{
			return false;
		}
		const AActor* Owner = Component->GetOwner();
		return !Cast<APawn>(Owner) && !Cast<ACargoCrate>(Owner);
	}

	/** After the docking-brake set-down ends the reel-in, the come-along rules still apply this long (s). */
	constexpr double EvaJobArrivalSetDownGraceSeconds = 2.0;

	/** Being reeled in for docking (UEvaTetherComponent::IsArrivalReeling), or just set down in the airlock by it. */
	bool EvaJobIsArrivalReeling(const APawn* Pawn)
	{
		const UEvaTetherComponent* Tether = Pawn ? UEvaTetherComponent::Get(Pawn) : nullptr;
		return Tether && (Tether->IsArrivalReeling() || Tether->WasArrivalSetDownWithin(EvaJobArrivalSetDownGraceSeconds));
	}

	/** Inside the ship's interior or the airlock room (any flight phase). */
	bool EvaJobIsAboard(const UObject* WorldContextObject, const FVector& WorldPoint)
	{
		const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(WorldContextObject);
		return (Interior && Interior->ContainsPoint(WorldPoint)) || TTMEvaAccess::IsInAirlockRoom(WorldContextObject, WorldPoint);
	}

	constexpr uint8 EvaJobNoZone = 0xFF;
	constexpr double EvaJobPropScanSeconds = 1.0;
	constexpr double EvaJobWeightlessSeconds = 0.2;
	/** A seated plate further than this from its seat (and not gliding) was moved by something else (a reset). */
	constexpr float EvaJobSeatMovedCm = 5.0f;
	const FName EvaJobPeelEdgeSocket(TEXT("PeelEdge"));

	EShipDamageZone EvaJobZone(uint8 Value)
	{
		return static_cast<EShipDamageZone>(Value);
	}

	/** Fixed, physical geometry the plate itself would hit between From and To (its own channel and responses; loose
	 *  props and query-only boxes skipped). */
	bool EvaJobPlateSightBlocked(const UWorld* World, const UPrimitiveComponent* Body, const AActor* Holder, const FVector& From,
		const FVector& To, FHitResult& OutHit)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EvaPlateThroughHull), false, Holder);
		Params.AddIgnoredActor(Body->GetOwner());
		const FCollisionResponseParams Responses(Body->GetCollisionResponseToChannels());
		for (int32 Try = 0; Try < 6; ++Try)
		{
			if (!World->LineTraceSingleByChannel(OutHit, From, To, Body->GetCollisionObjectType(), Params, Responses))
			{
				return false;
			}
			UPrimitiveComponent* Component = OutHit.GetComponent();
			if (!EvaJobIsFixedGeometry(Component))
			{
				Params.AddIgnoredComponent(Component);
				continue;
			}
			return true;
		}
		return false;
	}

	/** The holder's view ray meets the seat's face within Radius of the seat (looking at it from outside, within Reach). */
	bool EvaJobAimedAtSeat(const FVector& Eye, const FVector& ViewDirection, const FTransform& Seat, float Radius, float Reach)
	{
		const FVector Normal = Seat.GetUnitAxis(EAxis::X);
		const float Denominator = FVector::DotProduct(ViewDirection, Normal);
		if (Denominator > -0.2f)
		{
			return false;	// edge-on, or from behind the hull
		}
		const float Along = FVector::DotProduct(Seat.GetLocation() - Eye, Normal) / Denominator;
		if (Along <= 0.0f || Along > Reach)
		{
			return false;
		}
		return FVector::Dist(Eye + ViewDirection * Along, Seat.GetLocation()) <= Radius;
	}

	/** A random spin vector (degrees/s) of up to MaxDegS. */
	FVector EvaJobRandomSpin(float MaxDegS)
	{
		return FMath::VRand() * FMath::FRandRange(0.4f, 1.0f) * MaxDegS;
	}
}

UEvaJobPhysicsSubsystem* UEvaJobPhysicsSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvaJobPhysicsSubsystem>() : nullptr;
}

bool UEvaJobPhysicsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UEvaJobPhysicsSubsystem::Deinitialize()
{
	Belts.Reset();
	PlateTracks.Reset();
	PendingPlateNotes.Reset();
	WeightlessBodies.Reset();
	Super::Deinitialize();
}

TStatId UEvaJobPhysicsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvaJobPhysicsSubsystem, STATGROUP_Tickables);
}

bool UEvaJobPhysicsSubsystem::IsOutsideShip(const UObject* WorldContextObject, const FVector& WorldPoint)
{
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(WorldContextObject);
	if (!Launch || !Launch->IsExteriorSpace())
	{
		return false;
	}
	const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(WorldContextObject);
	if (Interior && Interior->ContainsPoint(WorldPoint))
	{
		return false;
	}
	return !TTMEvaAccess::IsInAirlockRoom(WorldContextObject, WorldPoint);
}

// ---------------------------------------------------------------------------------------------------------------------
// Belts

void UEvaJobPhysicsSubsystem::RegisterBelt(UEvaToolBeltComponent* Belt)
{
	if (Belt)
	{
		Belts.AddUnique(Belt);
	}
}

void UEvaJobPhysicsSubsystem::UnregisterBelt(UEvaToolBeltComponent* Belt)
{
	Belts.RemoveAll([Belt](const TWeakObjectPtr<UEvaToolBeltComponent>& Entry) { return !Entry.IsValid() || Entry.Get() == Belt; });
}

UEvaToolBeltComponent* UEvaJobPhysicsSubsystem::FindBeltOf(const AActor* Tool) const
{
	if (!Tool)
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<UEvaToolBeltComponent>& Entry : Belts)
	{
		UEvaToolBeltComponent* Belt = Entry.Get();
		if (Belt && Belt->IsClipped(Tool))
		{
			return Belt;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UEvaJobPhysicsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || !World->HasBegunPlay())
	{
		return;
	}
	using namespace TTMEvaPerf;
	const double Now = World->GetTimeSeconds();
	if (Now >= NextPropScanTime)
	{
		RefreshKnownProps(Now);
	}
	if (World->GetNetMode() != NM_Client)
	{
		FScope Timer(ESlot::Plates);
		ServerUpdatePlates(Now);
	}
	if (Now >= NextWeightlessTime)
	{
		FScope Timer(ESlot::Weightless);
		NextWeightlessTime = Now + TTMEvaJobPhysicsLocal::EvaJobWeightlessSeconds;
		UpdateWeightless();
	}
	{
		FScope Timer(ESlot::Junk);
		UpdateJunkTumble();
	}
	LogPerf(Now);
}

void UEvaJobPhysicsSubsystem::LogPerf(double Now)
{
	using namespace TTMEvaPerf;
	FTotals& Totals = GetTotals();
	if (TTMEvaJobPhysicsLocal::CVarEvaJobPerfLog.GetValueOnGameThread() == 0)
	{
		PerfWindowStart = -1.0;
		return;
	}
	if (PerfWindowStart < 0.0)
	{
		Totals = FTotals();
		PerfWindowStart = Now;
		PerfWindowFrames = 0;
		return;
	}
	++PerfWindowFrames;
	if (Now - PerfWindowStart < TTMEvaJobPhysicsLocal::EvaJobPerfWindowSeconds || PerfWindowFrames <= 0)
	{
		return;
	}
	const double Frames = static_cast<double>(PerfWindowFrames);
	FString Line = FString::Printf(TEXT("[EVA] Perf (%s, %d frames, %.1f ms/frame wall): "), *GetWorld()->GetName(), PerfWindowFrames,
		(Now - PerfWindowStart) * 1000.0 / Frames);
	double Total = 0.0;
	for (int32 Index = 0; Index < static_cast<int32>(ESlot::Count); ++Index)
	{
		Total += Totals.Seconds[Index];
		Line += FString::Printf(TEXT("%s %.3f ms (%.1f/frame) | "), GetSlotName(static_cast<ESlot>(Index)), Totals.Seconds[Index] * 1000.0 / Frames,
			Totals.Calls[Index] / Frames);
	}
	int32 Simulating = 0;
	for (const TWeakObjectPtr<ARepairTool>& Entry : KnownPlates)
	{
		const UPrimitiveComponent* Body = Entry.IsValid() ? Entry->GetCrateMesh() : nullptr;
		Simulating += Body && Body->IsSimulatingPhysics() ? 1 : 0;
	}
	Line += FString::Printf(TEXT("all EVA job physics %.3f ms/frame; belts %d, plates %d (%d simulating), weightless %d"),
		Total * 1000.0 / Frames, Belts.Num(), KnownPlates.Num(), Simulating, WeightlessBodies.Num());
	UE_LOG(LogEVA, Log, TEXT("%s"), *Line);
	Totals = FTotals();
	PerfWindowStart = Now;
	PerfWindowFrames = 0;
}

TTMEvaPerf::FTotals& TTMEvaPerf::GetTotals()
{
	static FTotals Totals;
	return Totals;
}

const TCHAR* TTMEvaPerf::GetSlotName(ESlot Slot)
{
	switch (Slot)
	{
	case ESlot::Belts:			return TEXT("belts");
	case ESlot::Plates:			return TEXT("plates");
	case ESlot::PlateGuard:		return TEXT("plate hull guard");
	case ESlot::Weightless:		return TEXT("weightless");
	case ESlot::Junk:			return TEXT("junk");
	case ESlot::HoldClearance:	return TEXT("hold clearance");
	case ESlot::RailSight:		return TEXT("rail sight");
	case ESlot::DishMount:		return TEXT("dish mount");
	case ESlot::Pods:			return TEXT("pods");
	case ESlot::Tow:			return TEXT("tow and drift");
	case ESlot::Hazards:		return TEXT("rock shake-off");
	default:					return TEXT("?");
	}
}

void UEvaJobPhysicsSubsystem::RefreshKnownProps(double Now)
{
	NextPropScanTime = Now + TTMEvaJobPhysicsLocal::EvaJobPropScanSeconds;
	UWorld* World = GetWorld();
	KnownPlates.Reset();
	KnownDishes.Reset();
	const float PlateClearanceCm = UEvaPhysicsSettings::GetJobTuning().PlateHoldClearanceCm;
	for (TActorIterator<ARepairTool> It(World); It; ++It)
	{
		if (TTMEvaAccess::IsHullPlate(*It))
		{
			KnownPlates.Add(*It);
			// Every machine runs the hold (server and the holder's prediction): held from closer than the hold distance,
			// the plate stops short of the hull instead of being pressed in and jammed backwards
			if (UGrabbableComponent* Grabbable = It->GetGrabbable())
			{
				Grabbable->SetHoldClearanceCm(PlateClearanceCm);
			}
			// A thin plate pushed at the thin hull skin must not tunnel through it (ttm.Eva.PlateCCD to compare the cost)
			const bool bWantCcd = TTMEvaJobPhysicsLocal::CVarEvaJobPlateCcd.GetValueOnGameThread() != 0;
			if (UPrimitiveComponent* Body = It->GetCrateMesh(); Body && Body->BodyInstance.bUseCCD != bWantCcd)
			{
				Body->SetUseCCD(bWantCcd);
			}
		}
	}
	for (TActorIterator<AEvaAntennaDish> It(World); It; ++It)
	{
		KnownDishes.Add(*It);
	}
	const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(this);
	const FBox ShipBox = Interior ? Interior->GetComponentsBoundingBox(true) : FBox(ForceInit);
	bShipFloorKnown = ShipBox.IsValid != 0;
	ShipFloorZ = bShipFloorKnown ? ShipBox.Min.Z : 0.0;
	for (auto It = PlateTracks.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Weightless outside (every machine, the same test on each)

void UEvaJobPhysicsSubsystem::UpdateWeightless()
{
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const bool bSpace = Launch && Launch->IsExteriorSpace();

	TArray<UPrimitiveComponent*, TInlineAllocator<16>> Wanted;
	if (bSpace)
	{
		// A lanyard tool floats while its belt's wearer is outside (the cord keeps it within 60 cm of them)
		for (const TWeakObjectPtr<UEvaToolBeltComponent>& Entry : Belts)
		{
			const UEvaToolBeltComponent* Belt = Entry.Get();
			const ACharacter* Wearer = Belt ? Cast<ACharacter>(Belt->GetOwner()) : nullptr;
			if (!Wearer || !UEvaTetherComponent::IsOutside(Wearer))
			{
				continue;
			}
			for (const TObjectPtr<ARepairTool>& Tool : Belt->GetClippedTools())
			{
				UPrimitiveComponent* Body = Tool ? Tool->GetCrateMesh() : nullptr;
				if (Body && Body->IsSimulatingPhysics() && !Tool->IsSecured())
				{
					Wanted.AddUnique(Body);
				}
			}
		}
		// A hull plate whose centre is outside the ship
		for (const TWeakObjectPtr<ARepairTool>& Entry : KnownPlates)
		{
			const ARepairTool* Plate = Entry.Get();
			UPrimitiveComponent* Body = Plate ? Plate->GetCrateMesh() : nullptr;
			if (Body && Body->IsSimulatingPhysics() && !Plate->IsSecured() && IsOutsideShip(this, Body->GetCenterOfMass()))
			{
				Wanted.AddUnique(Body);
			}
		}
		// The antenna dish (always on the roof)
		for (const TWeakObjectPtr<AActor> Entry : KnownDishes)
		{
			const AEvaAntennaDish* Dish = Cast<AEvaAntennaDish>(Entry.Get());
			UPrimitiveComponent* Body = Dish ? Dish->GetCrateMesh() : nullptr;
			if (Body && Body->IsSimulatingPhysics() && !Dish->IsSecured())
			{
				Wanted.AddUnique(Body);
			}
		}
	}

	for (UPrimitiveComponent* Body : Wanted)
	{
		if (Body->IsGravityEnabled())
		{
			Body->SetEnableGravity(false);
			WeightlessBodies.AddUnique(Body);
		}
	}
	for (int32 Index = WeightlessBodies.Num() - 1; Index >= 0; --Index)
	{
		UPrimitiveComponent* Body = WeightlessBodies[Index].Get();
		if (!Body)
		{
			WeightlessBodies.RemoveAtSwap(Index);
			continue;
		}
		if (!Wanted.Contains(Body))
		{
			Body->SetEnableGravity(true);
			Body->WakeAllRigidBodies();
			WeightlessBodies.RemoveAtSwap(Index);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Hull plates (server)

FVector UEvaJobPhysicsSubsystem::AwayFromShip(const FVector& WorldPoint, float Speed) const
{
	const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(this);
	if (!Interior)
	{
		return FVector::UpVector * Speed;
	}
	const FBox Box = Interior->GetComponentsBoundingBox(true);
	if (!Box.IsValid)
	{
		return FVector::UpVector * Speed;
	}
	// Radial from the ship's long axis (the longest side of its interior box)
	const FVector Extent = Box.GetExtent();
	const int32 LongAxis = Extent.X >= Extent.Y ? (Extent.X >= Extent.Z ? 0 : 2) : (Extent.Y >= Extent.Z ? 1 : 2);
	FVector Away = WorldPoint - Box.GetCenter();
	Away[LongAxis] = 0.0;
	return Away.GetSafeNormal(UE_KINDA_SMALL_NUMBER, FVector::UpVector) * Speed;
}

void UEvaJobPhysicsSubsystem::FlushPlateNotes()
{
	if (PendingPlateNotes.Num() == 0)
	{
		return;
	}
	TArray<FEvaPlateNote> Notes = MoveTemp(PendingPlateNotes);
	PendingPlateNotes.Reset();
	for (const FEvaPlateNote& Note : Notes)
	{
		if (ARepairTool* Plate = Note.Plate.Get())
		{
			TTMEvaAccess::NotifyPlateUnseated(this, TTMEvaJobPhysicsLocal::EvaJobZone(Note.Zone), Plate, Note.Why);
		}
	}
}

void UEvaJobPhysicsSubsystem::ServerUpdatePlates(double Now)
{
	FlushPlateNotes();
	for (const TWeakObjectPtr<ARepairTool>& Entry : KnownPlates)
	{
		ARepairTool* Plate = Entry.Get();
		if (IsValid(Plate))
		{
			ServerUpdatePlate(Plate, PlateTracks.FindOrAdd(Plate), Now);
		}
	}
}

void UEvaJobPhysicsSubsystem::ServerUpdatePlate(ARepairTool* Plate, FEvaPlateTrack& Track, double Now)
{
	using namespace TTMEvaJobPhysicsLocal;

	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	UPrimitiveComponent* Body = Plate->GetCrateMesh();

	// Used up by the rivets (hidden), lost, back home hidden: nothing to do
	if (Plate->IsLost() || Plate->IsUsedUp() || Plate->IsHidden() || !Body)
	{
		Track.SeatedZone = EvaJobNoZone;
		Track.bClamped = false;
		Track.bJobReleased = false;
		Track.ConeZone = EvaJobNoZone;
		Track.DriftSince = -1.0;
		return;
	}

	// ---- Seated ----
	if (Track.SeatedZone != EvaJobNoZone)
	{
		const bool bMoved = !Plate->IsSecured()
			|| (!Plate->IsLockGliding() && FVector::Dist(Plate->GetActorLocation(), Track.Seat.GetLocation()) > EvaJobSeatMovedCm);
		if (bMoved)
		{
			// Something else moved it (a reset to the rack, a debug command): forget the seat
			const uint8 Zone = Track.SeatedZone;
			const bool bTell = !Track.bJobReleased;
			Track.SeatedZone = EvaJobNoZone;
			Track.bClamped = false;
			Track.bJobReleased = false;
			if (bTell)
			{
				PendingPlateNotes.Add({ Plate, Zone, TEXT("Moved") });
			}
			return;
		}
		// A seated plate is braced, never taken off, by any grab (the seater, or a crewmate on a handle): keep the rule even
		// if something re-locked it in between
		if (!Plate->GetGrabKeepsLock() || Plate->GetGrabReleasesLock())
		{
			Plate->SetGrabReleasesLock(false);
			Plate->SetGrabKeepsLock(true);
		}
		if (Track.bJobReleased)
		{
			return;	// the job ended it: gameplay hides it (riveted) or knocks it off
		}
		if (!Track.bClamped && !Plate->IsHeld())
		{
			// Let go before the clamps: it slides off the seat and drifts away
			const FVector Out = Track.Seat.GetUnitAxis(EAxis::X) * Tuning.PlateDriftSpeedCmS;
			ServerUnseat(Plate, Track, Out, EvaJobRandomSpin(Tuning.PlateBlowOffSpinDegS * 0.25f), TEXT("LetGo"), Now);
		}
		return;
	}

	// ---- Docking reel-in: a plate held by someone being reeled in comes along with them ----
	{
		APawn* HolderNow = Plate->IsHeld() ? Plate->GetHolderPawn() : nullptr;
		const bool bReeling = EvaJobIsArrivalReeling(HolderNow);
		// Snagged on the hatch on the way in: the grabber moves it back into their hands instead of letting it slip
		if (UGrabbableComponent* Grabbable = Plate->GetGrabbable())
		{
			Grabbable->SetTeleportOnSnag(bReeling);
		}
		if (HolderNow)
		{
			Track.ComeAlongWith.Reset();
		}
		else if (Track.LastHolder.IsValid() && Track.bLastHolderArrivalReeling && !Plate->IsSecured())
		{
			// It got out of their hands anyway: it still comes along, no drift, no loss
			Track.ComeAlongWith = Track.LastHolder;
			Track.ComeAlongSince = Now;
			Track.ComeAlongOutsideSince = -1.0;
			Track.DriftSince = -1.0;
			UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s left %s's hands during the docking reel-in: it comes along with them."),
				*Plate->GetName(), *GetNameSafe(Track.LastHolder.Get()));
		}
		Track.LastHolder = HolderNow;
		Track.bLastHolderArrivalReeling = bReeling;
	}
	if (Track.ComeAlongWith.IsValid() && !Plate->IsHeld() && !Plate->IsSecured() && ServerUpdateComeAlong(Plate, Track, Now))
	{
		return;
	}

	// ---- On the rack, or locked by something else ----
	if (Plate->IsSecured())
	{
		Track.ConeZone = EvaJobNoZone;
		Track.DriftSince = -1.0;
		return;
	}

	// ---- Held: the aim-and-push snap ----
	if (Plate->IsHeld())
	{
		Track.DriftSince = -1.0;
		if (Now < Track.NoSnapUntil)
		{
			Track.ConeZone = EvaJobNoZone;
			return;
		}
		APawn* Holder = Plate->GetHolderPawn();
		const FVector Eye = Holder ? Holder->GetPawnViewLocation() : Plate->GetActorLocation();
		const FVector ViewDirection = Holder ? Holder->GetViewRotation().Vector() : FVector::ForwardVector;

		// Never through the hull: a held plate the holder cannot see past fixed geometry went through it (held from
		// right against the skin): put it back on the holder's side, still in their hands
		// Only fixed ship geometry counts (a crewmate or a prop in between does not), at most every 0.25 s per plate
		const ACharacter* HolderCharacter = Cast<ACharacter>(Holder);
		FHitResult Through;
		if (HolderCharacter && Now >= Track.NextHullGuardTime && CVarEvaJobPlateHullGuard.GetValueOnGameThread() != 0
			&& UEvaTetherComponent::IsOutside(HolderCharacter))
		{
			TTMEvaPerf::FScope GuardTimer(TTMEvaPerf::ESlot::PlateGuard);
			Track.NextHullGuardTime = Now + EvaJobHullGuardSeconds;
			if (EvaJobPlateSightBlocked(GetWorld(), Body, Holder, Eye, Body->GetCenterOfMass(), Through))
			{
				const FVector Back = Through.ImpactPoint + Through.ImpactNormal * (Tuning.PlateHoldClearanceCm + 8.0f);
				const FVector Move = Back - Body->GetCenterOfMass();
				Plate->SetActorLocation(Plate->GetActorLocation() + Move, false, nullptr, ETeleportType::ResetPhysics);
				Body->WakeAllRigidBodies();
				++PlatesPulledOutOfHull;
				++Track.HullGuardMoves;
				UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s was through %s (%s, held by %s): put back %.0f cm on the holder's side (%d)."),
					*Plate->GetName(), *GetNameSafe(Through.GetActor()), *GetNameSafe(Through.GetComponent()), *GetNameSafe(Holder),
					Move.Size(), Track.HullGuardMoves);
				if (Track.HullGuardMoves == EvaJobHullGuardWarnings)
				{
					UE_LOG(LogEVA, Warning, TEXT("[EVA] Plate: %s has been put back through the hull %d times."), *Plate->GetName(), Track.HullGuardMoves);
				}
			}
		}

		float SnapDistanceCm = 40.0f;
		float SnapAngleDeg = 30.0f;
		TTMEvaAccess::GetPlateSnapCone(this, SnapDistanceCm, SnapAngleDeg);
		const float MinCos = FMath::Cos(FMath::DegreesToRadians(SnapAngleDeg));
		const float AimedMinCos = FMath::Cos(FMath::DegreesToRadians(FMath::Max(SnapAngleDeg, Tuning.PlateAimSnapAngleDeg)));
		const float AimedDistanceCm = FMath::Max(SnapDistanceCm, Tuning.PlateAimSnapDistanceCm);
		const FVector Location = Plate->GetActorLocation();
		const FVector Facing = Plate->GetActorForwardVector();

		uint8 BestZone = EvaJobNoZone;
		float BestDistance = SnapDistanceCm;
		FTransform BestSeat;
		for (uint8 ZoneIndex = 0; ZoneIndex < static_cast<uint8>(EShipDamageZone::Count); ++ZoneIndex)
		{
			FTransform Seat;
			if (!TTMEvaAccess::GetPlateSeatWorldTransform(this, EvaJobZone(ZoneIndex), Seat))
			{
				continue;
			}
			bool bTaken = false;
			for (const TPair<TWeakObjectPtr<ARepairTool>, FEvaPlateTrack>& Other : PlateTracks)
			{
				bTaken |= Other.Key.Get() != Plate && Other.Value.SeatedZone == ZoneIndex;
			}
			// Facing either way: a plate pressed on back to front still snaps (the glide turns it the right way out). Aimed
			// at the seat (the holder looks at it), the cone is wider: a plate held from the side still goes on.
			const bool bAimed = Holder && EvaJobAimedAtSeat(Eye, ViewDirection, Seat, Tuning.PlateAimSnapRadiusCm, 400.0f);
			const float Distance = FVector::Dist(Location, Seat.GetLocation());
			const float FacingCos = FMath::Abs(FVector::DotProduct(Facing, Seat.GetUnitAxis(EAxis::X)));
			if (bTaken || Distance > BestDistance || Distance > (bAimed ? AimedDistanceCm : SnapDistanceCm)
				|| FacingCos < (bAimed ? AimedMinCos : MinCos))
			{
				continue;
			}
			BestZone = ZoneIndex;
			BestDistance = Distance;
			BestSeat = Seat;
		}
		if (BestZone == EvaJobNoZone)
		{
			Track.ConeZone = EvaJobNoZone;
			return;
		}
		if (Track.ConeZone != BestZone)
		{
			Track.ConeZone = BestZone;
			Track.ConeSince = Now;
		}
		if (Now - Track.ConeSince < Tuning.PlateSnapHoldSeconds)
		{
			return;
		}

		APawn* By = Plate->GetHolderPawn();
		switch (TTMEvaAccess::TrySeatPlate(this, EvaJobZone(BestZone), Plate, By))
		{
		case EEvaPlateSeatAnswer::Seat:
			ServerSeat(Plate, Track, EvaJobZone(BestZone), BestSeat, Now);
			break;
		case EEvaPlateSeatAnswer::BlowOff:
		{
			// The draft from the hole throws it off the hull: out of their hands, away from the hole, tumbling
			const FVector Out = BestSeat.GetUnitAxis(EAxis::X);
			const FVector Side = FVector::VectorPlaneProject(FMath::VRand(), Out).GetSafeNormal();
			const FVector Push = (Out + Side * Tuning.PlateBlowOffSideFraction) * Tuning.PlateBlowOffSpeedCmS;
			Plate->TakeOutOfHands();
			Plate->Kick(Push);
			Body->SetPhysicsAngularVelocityInDegrees(EvaJobRandomSpin(Tuning.PlateBlowOffSpinDegS));
			Track.ConeZone = EvaJobNoZone;
			Track.NoSnapUntil = Now + Tuning.PlateRetrySeconds;
			Track.DriftSince = Now;
			++PlatesBlownOff;
			UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s blown off %s by the draft (%.0f cm/s)."), *Plate->GetName(),
				ShipDamage::GetZoneId(EvaJobZone(BestZone)), Push.Size());
			break;
		}
		case EEvaPlateSeatAnswer::NoJob:
		default:
			Track.ConeZone = EvaJobNoZone;
			Track.NoSnapUntil = Now + Tuning.PlateRetrySeconds;
			break;
		}
		return;
	}

	// ---- Loose and fallen far below the ship (let go docked or on the pad, off the edge): once ----
	{
		if (Body->GetCenterOfMass().Z < (bShipFloorKnown ? ShipFloorZ : 0.0) - Tuning.PlateFallLostBelowCm)
		{
			Track.DriftSince = -1.0;
			const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
			if ((Launch && Launch->IsExteriorSpace()) || !Plate->GetHome())
			{
				// In space it is gone; with no rack to go back to, it is put away unbilled (MarkLost stops it either way)
				UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s fell away from the ship (z %.0f): lost."), *Plate->GetName(), Body->GetCenterOfMass().Z);
				const bool bInSpace = Launch && Launch->IsExteriorSpace();
				Plate->MarkLost(TEXT("fell away from the ship"), bInSpace ? ERepairToolLoss::Overboard : ERepairToolLoss::NoBill);
			}
			else
			{
				UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s fell off the ship (z %.0f): back on its rack."), *Plate->GetName(), Body->GetCenterOfMass().Z);
				Plate->ReturnHome(TEXT("fell off the ship"));
			}
			++PlatesFellOff;
			return;
		}
	}

	// ---- Loose: outside, it drifts away and is lost unless caught ----
	if (IsOutsideShip(this, Body->GetCenterOfMass()))
	{
		if (Track.DriftSince < 0.0)
		{
			Track.DriftSince = Now;
			if (Body->IsSimulatingPhysics() && Body->GetPhysicsLinearVelocity().Size() < Tuning.PlateDriftSpeedCmS)
			{
				Plate->Kick(AwayFromShip(Body->GetCenterOfMass(), Tuning.PlateDriftSpeedCmS));
			}
		}
		else if (Now - Track.DriftSince >= Tuning.PlateDriftLoseSeconds)
		{
			Track.DriftSince = -1.0;
			++PlatesDriftedAway;
			UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s drifted away outside: lost."), *Plate->GetName());
			Plate->MarkLost(TEXT("drifted away outside"), ERepairToolLoss::Overboard);
		}
	}
	else
	{
		Track.DriftSince = -1.0;
	}
}

void UEvaJobPhysicsSubsystem::ServerSeat(ARepairTool* Plate, FEvaPlateTrack& Track, EShipDamageZone Zone, const FTransform& Seat, double Now)
{
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	// Flush on the seat, and whoever held it keeps their grab: they hold it on (the brace grab of the F5 plate). The
	// rack's "a grab takes it off the hook" rule must not release them.
	Plate->SetGrabReleasesLock(false);
	Plate->SetGrabKeepsLock(true);
	const FTransform Via(Seat.GetRotation(), Seat.GetLocation() + Seat.GetUnitAxis(EAxis::X) * Tuning.PlateSnapViaOutCm);
	Plate->SecureWithGlide(Seat, Via, Tuning.PlateSnapPullSeconds, Tuning.PlateSnapSettleSeconds);
	Track.SeatedZone = static_cast<uint8>(Zone);
	Track.Seat = Seat;
	Track.bClamped = false;
	Track.bJobReleased = false;
	Track.ConeZone = TTMEvaJobPhysicsLocal::EvaJobNoZone;
	Track.DriftSince = -1.0;
	++PlatesSeated;
	UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s snapped flush on %s."), *Plate->GetName(), ShipDamage::GetZoneId(Zone));
}

void UEvaJobPhysicsSubsystem::ServerUnseat(ARepairTool* Plate, FEvaPlateTrack& Track, const FVector& Push, const FVector& SpinDegS, FName Why, double Now)
{
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const uint8 Zone = Track.SeatedZone;
	Track.SeatedZone = TTMEvaJobPhysicsLocal::EvaJobNoZone;
	Track.bClamped = false;
	Track.bJobReleased = false;
	Track.ConeZone = TTMEvaJobPhysicsLocal::EvaJobNoZone;
	Track.NoSnapUntil = Now + Tuning.PlateRetrySeconds;
	Track.DriftSince = Now;

	Plate->SetGrabKeepsLock(false);
	Plate->TakeOutOfHands();
	Plate->SetSecured(false);
	if (!Push.IsNearlyZero())
	{
		Plate->Kick(Push);
	}
	if (UPrimitiveComponent* Body = Plate->GetCrateMesh(); Body && Body->IsSimulatingPhysics() && !SpinDegS.IsNearlyZero())
	{
		Body->SetPhysicsAngularVelocityInDegrees(SpinDegS);
	}
	if (Zone != TTMEvaJobPhysicsLocal::EvaJobNoZone)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s left the seat on %s (%s), drifting at %.0f cm/s."), *Plate->GetName(),
			ShipDamage::GetZoneId(TTMEvaJobPhysicsLocal::EvaJobZone(Zone)), *Why.ToString(), Push.Size());
		PendingPlateNotes.Add({ Plate, Zone, Why });
	}
}

bool UEvaJobPhysicsSubsystem::ClampPlate(ARepairTool* Plate, EShipDamageZone Zone, bool bClamped)
{
	const UWorld* World = GetWorld();
	if (!Plate || !World || World->GetNetMode() == NM_Client)
	{
		return false;
	}
	FEvaPlateTrack* Track = PlateTracks.Find(Plate);
	if (!Track || Track->SeatedZone != static_cast<uint8>(Zone))
	{
		return !bClamped;	// letting go of a plate that is not seated is fine; clamping one is not
	}
	if (bClamped)
	{
		Track->bClamped = true;
		Track->bJobReleased = false;
		UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s clamped on %s (holds by itself)."), *Plate->GetName(), ShipDamage::GetZoneId(Zone));
	}
	else
	{
		// The job is over (riveted: gameplay hides it) or it is about to be knocked off (KnockPlateOff): stop holding,
		// but leave it where it is for them
		Track->bClamped = false;
		Track->bJobReleased = true;
		UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s released by the job on %s."), *Plate->GetName(), ShipDamage::GetZoneId(Zone));
	}
	return true;
}

bool UEvaJobPhysicsSubsystem::KnockPlateOff(ARepairTool* Plate, const FVector& PushCmS, const TCHAR* Why)
{
	UWorld* World = GetWorld();
	if (!Plate || !World || World->GetNetMode() == NM_Client || Plate->IsLost() || Plate->IsUsedUp())
	{
		return false;
	}
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	FEvaPlateTrack& Track = PlateTracks.FindOrAdd(Plate);
	const double Now = World->GetTimeSeconds();
	const bool bSeated = Track.SeatedZone != TTMEvaJobPhysicsLocal::EvaJobNoZone;
	if (!bSeated && Plate->IsSecured())
	{
		return false;	// on the rack: nothing to knock
	}
	FVector Push = PushCmS;
	if (Push.IsNearlyZero())
	{
		const float Speed = TTMEvaAccess::GetPlateKnockOffSpeedCmS(this, Tuning.PlateBlowOffSpeedCmS);
		Push = bSeated ? Track.Seat.GetUnitAxis(EAxis::X) * Speed : AwayFromShip(Plate->GetActorLocation(), Speed);
	}
	const FVector Spin = TTMEvaJobPhysicsLocal::EvaJobRandomSpin(Tuning.PlateBlowOffSpinDegS);
	const FName WhyName(Why ? Why : TEXT("KnockedOff"));
	if (bSeated)
	{
		ServerUnseat(Plate, Track, Push, Spin, WhyName, Now);
	}
	else
	{
		Plate->TakeOutOfHands();
		Plate->Kick(Push);
		if (UPrimitiveComponent* Body = Plate->GetCrateMesh(); Body && Body->IsSimulatingPhysics())
		{
			Body->SetPhysicsAngularVelocityInDegrees(Spin);
		}
		Track.DriftSince = Now;
		Track.NoSnapUntil = Now + Tuning.PlateRetrySeconds;
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s knocked off (%s) at %.0f cm/s."), *Plate->GetName(), *WhyName.ToString(), Push.Size());
	return true;
}

bool UEvaJobPhysicsSubsystem::IsPlateDriftingAway(const ARepairTool* Plate) const
{
	const FEvaPlateTrack* Track = Plate ? PlateTracks.Find(const_cast<ARepairTool*>(Plate)) : nullptr;
	if (!Track || Plate->IsSecured() || Plate->IsHeld() || Plate->IsLost())
	{
		return false;
	}
	// Drifting off (the 3 s before it is lost), or coming along with its holder after a docking reel-in slip
	return (Track->DriftSince >= 0.0 && Track->SeatedZone == TTMEvaJobPhysicsLocal::EvaJobNoZone) || Track->ComeAlongWith.IsValid();
}

bool UEvaJobPhysicsSubsystem::ServerUpdateComeAlong(ARepairTool* Plate, FEvaPlateTrack& Track, double Now)
{
	using namespace TTMEvaJobPhysicsLocal;

	APawn* Pawn = Track.ComeAlongWith.Get();
	UPrimitiveComponent* Body = Plate->GetCrateMesh();
	if (!Pawn || !Body || Now - Track.ComeAlongSince > EvaJobComeAlongGiveUpSeconds)
	{
		Track.ComeAlongWith.Reset();
		return false;
	}
	Track.DriftSince = -1.0;
	const bool bPawnAboard = EvaJobIsAboard(this, Pawn->GetActorLocation());
	const bool bPlateAboard = EvaJobIsAboard(this, Body->GetCenterOfMass());
	if (bPlateAboard)
	{
		if (bPawnAboard)
		{
			Track.ComeAlongWith.Reset();	// both in: done
			return false;
		}
		return true;
	}
	if (!bPawnAboard)
	{
		// Still being hauled in: it trails them instead of floating off (beyond 2 m, a pull back toward them)
		const FVector ToPawn = Pawn->GetActorLocation() - Body->GetCenterOfMass();
		const float Excess = ToPawn.Size() - 200.0f;
		if (Body->IsSimulatingPhysics() && Excess > 0.0f)
		{
			Body->WakeAllRigidBodies();
			Body->SetPhysicsLinearVelocity(Pawn->GetVelocity() + ToPawn.GetSafeNormal() * FMath::Min(Excess * 3.0f, 300.0f));
		}
		return true;
	}
	// They are aboard and it is still outside: after a moment it is put beside them
	if (Track.ComeAlongOutsideSince < 0.0)
	{
		Track.ComeAlongOutsideSince = Now;
	}
	if (Now - Track.ComeAlongOutsideSince < EvaJobComeAlongDelaySeconds)
	{
		return true;
	}
	FVector Spot = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 70.0f;
	if (!EvaJobIsAboard(this, Spot))
	{
		Spot = Pawn->GetActorLocation() + Pawn->GetActorUpVector() * 120.0f;
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Plate: %s came in with %s after the docking reel-in."), *Plate->GetName(), *GetNameSafe(Pawn));
	Plate->ResetToTransform(FTransform(Plate->GetActorQuat(), Spot));
	++PlatesBroughtAlong;
	Track.ComeAlongWith.Reset();
	return true;
}

bool UEvaJobPhysicsSubsystem::GetPlateSeat(const ARepairTool* Plate, EShipDamageZone& OutZone) const
{
	const FEvaPlateTrack* Track = Plate ? PlateTracks.Find(const_cast<ARepairTool*>(Plate)) : nullptr;
	if (!Track || Track->SeatedZone == TTMEvaJobPhysicsLocal::EvaJobNoZone)
	{
		return false;
	}
	OutZone = TTMEvaJobPhysicsLocal::EvaJobZone(Track->SeatedZone);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Junk tumble (every machine)

FTransform UEvaJobPhysicsSubsystem::GetJunkRestWorld(const UStaticMeshComponent* Piece, uint8 Bit) const
{
	const USceneComponent* Parent = Piece->GetAttachParent();
	const FTransform ParentWorld = Parent ? Parent->GetSocketTransform(Piece->GetAttachSocketName()) : FTransform::Identity;
	if (const FTransform* Rest = JunkRestRelative.Find(Bit))
	{
		return *Rest * ParentWorld;
	}
	// Never seen flat (joined mid-scrape): take the shown lift back out of the live pose. AShipNoseZoneActor shows
	// Relative = Edge^-1 * Lift * Edge * Rest, so Rest = Edge^-1 * Lift^-1 * Edge * Relative.
	float LiftDeg = 0.0f;
	TTMEvaAccess::GetJunkPeelLiftDeg(this, Bit, LiftDeg);
	const FTransform Edge = Piece->GetStaticMesh() && Piece->DoesSocketExist(TTMEvaJobPhysicsLocal::EvaJobPeelEdgeSocket)
		? Piece->GetSocketTransform(TTMEvaJobPhysicsLocal::EvaJobPeelEdgeSocket, RTS_Component) : FTransform::Identity;
	const FTransform EdgeNoScale(Edge.GetRotation(), Edge.GetLocation());
	const FTransform Unlift(FRotator(-LiftDeg, 0.0f, 0.0f));
	return EdgeNoScale.Inverse() * Unlift * EdgeNoScale * Piece->GetRelativeTransform() * ParentWorld;
}

void UEvaJobPhysicsSubsystem::UpdateJunkTumble()
{
	UWorld* World = GetWorld();
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!World || !Damage)
	{
		return;
	}
	int32 BitCount = 0;
	const uint8* Bits = TTMEvaJobs::GetJunkBits(BitCount);
	const uint8 Mask = Damage->GetZoneState(EShipDamageZone::Nose).JunkMask;
	const uint8 Cleared = bJunkSeen ? (LastJunkMask & ~Mask) : 0;
	LastJunkMask = Mask;
	bJunkSeen = true;

	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const bool bShow = Cleared != 0 && World->GetNetMode() != NM_DedicatedServer && Launch && Launch->IsExteriorSpace();
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	for (int32 Index = 0; Index < BitCount; ++Index)
	{
		const uint8 Bit = Bits[Index];
		const UStaticMeshComponent* Piece = TTMEvaAccess::GetJunkComponent(this, Bit);
		if (!Piece)
		{
			continue;
		}

		// Still on the glass and not lifted (no strokes): remember the rest pose. Actors tick before this subsystem, so
		// the nose actor already shows this frame's strokes.
		if ((Mask & Bit) != 0)
		{
			float LiftDeg = 0.0f;
			if (TTMEvaAccess::GetJunkPeelLiftDeg(this, Bit, LiftDeg) && FMath::IsNearlyZero(LiftDeg))
			{
				JunkRestRelative.Add(Bit, Piece->GetRelativeTransform());
			}
			continue;
		}
		if (!bShow || (Cleared & Bit) == 0 || !Piece->GetStaticMesh())
		{
			continue;	// a reset on the pad or at the depot clears the glass without a show
		}

		// Aimed from the piece's REST frame, the same on every machine whatever each one shows of the peel right now.
		// PeelEdge: +Z out of the glass, +Y along the edge the scraper lifts (Art/FirstPlayable/README.md, junk sockets).
		const FTransform RestWorld = GetJunkRestWorld(Piece, Bit);
		FVector Out = RestWorld.GetUnitAxis(EAxis::Z);
		FVector Along = RestWorld.GetUnitAxis(EAxis::Y);
		if (Piece->DoesSocketExist(TTMEvaJobPhysicsLocal::EvaJobPeelEdgeSocket))
		{
			const FQuat EdgeRotation = Piece->GetSocketTransform(TTMEvaJobPhysicsLocal::EvaJobPeelEdgeSocket, RTS_Component).GetRotation();
			const FQuat EdgeWorld = RestWorld.GetRotation() * EdgeRotation;
			Out = EdgeWorld.GetAxisZ();
			Along = EdgeWorld.GetAxisY();
		}
		// The same throw on every machine: the seed is the piece
		FRandomStream Random(7919 * Bit + 17);
		const float Speed = Random.FRandRange(Tuning.JunkTumbleMinSpeedCmS, FMath::Max(Tuning.JunkTumbleMinSpeedCmS, Tuning.JunkTumbleMaxSpeedCmS));
		const float Sideways = (Random.FRand() < 0.5f ? -1.0f : 1.0f) * Tuning.JunkTumbleSideFraction * Speed;
		const FVector Velocity = Out * Speed + Along * Sideways;
		const FVector SpinAxis = (Along + Random.GetUnitVector() * 0.35f).GetSafeNormal(UE_KINDA_SMALL_NUMBER, Along);
		const float SpinDegS = Random.FRandRange(Tuning.JunkTumbleMinSpinDegS, FMath::Max(Tuning.JunkTumbleMinSpinDegS, Tuning.JunkTumbleMaxSpinDegS));

		// It starts where this machine shows it (no pop): a few cm apart at most between machines, then the same path
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		AEvaJunkTumbler* Tumbler = World->SpawnActor<AEvaJunkTumbler>(AEvaJunkTumbler::StaticClass(), Piece->Bounds.Origin, FRotator::ZeroRotator, Params);
		if (Tumbler)
		{
			Tumbler->Launch(Piece, Velocity, SpinAxis, SpinDegS, Tuning.JunkTumbleLifeSeconds, Tuning.JunkTumbleShrinkSeconds);
			++JunkTumbled;
			UE_LOG(LogEVA, Log, TEXT("[EVA] Junk: the %s peels off the glass and tumbles away (%.0f cm/s along %s, rest pose %s)."),
				TTMEvaJobs::GetJunkId(Bit), Velocity.Size(), *Velocity.GetSafeNormal().ToCompactString(),
				JunkRestRelative.Contains(Bit) ? TEXT("seen") : TEXT("rebuilt"));
		}
	}
}

void UEvaJobPhysicsSubsystem::GetDebugLines(TArray<FString>& OutLines) const
{
	int32 Seated = 0;
	int32 Clamped = 0;
	int32 Drifting = 0;
	for (const TPair<TWeakObjectPtr<ARepairTool>, FEvaPlateTrack>& Entry : PlateTracks)
	{
		Seated += Entry.Value.SeatedZone != TTMEvaJobPhysicsLocal::EvaJobNoZone ? 1 : 0;
		Clamped += Entry.Value.bClamped ? 1 : 0;
		Drifting += IsPlateDriftingAway(Entry.Key.Get()) ? 1 : 0;
	}
	OutLines.Add(FString::Printf(TEXT("EVA jobs (physics): plates %d known, %d seated (%d clamped), %d drifting | seated %d, blown off %d, drifted away %d, fell off %d, pulled out of the hull %d | weightless %d | junk tumbled %d"),
		KnownPlates.Num(), Seated, Clamped, Drifting, PlatesSeated, PlatesBlownOff, PlatesDriftedAway, PlatesFellOff, PlatesPulledOutOfHull,
		WeightlessBodies.Num(), JunkTumbled));
	for (const TWeakObjectPtr<UEvaToolBeltComponent>& Entry : Belts)
	{
		if (const UEvaToolBeltComponent* Belt = Entry.Get(); Belt && Belt->GetClippedTools().Num() > 0)
		{
			OutLines.Add(FString::Printf(TEXT("  %s %s"), *GetNameSafe(Belt->GetOwner()), *Belt->DescribeState()));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Junk tumbler (local, cosmetic)

AEvaJunkTumbler::AEvaJunkTumbler()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);

	USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	RootComponent = Pivot;
	Pivot->SetMobility(EComponentMobility::Movable);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Pivot);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
}

void AEvaJunkTumbler::Launch(const UStaticMeshComponent* Piece, const FVector& VelocityCmS, const FVector& SpinAxis, float SpinDegS,
	float LifeSeconds, float ShrinkSeconds)
{
	if (!Piece || !Mesh)
	{
		Destroy();
		return;
	}
	Mesh->SetStaticMesh(Piece->GetStaticMesh());
	for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
	{
		Mesh->SetMaterial(Slot, Piece->GetMaterial(Slot));
	}
	// The actor sits at the piece's centre (it spins about that); the mesh keeps the piece's exact pose
	SetActorLocationAndRotation(Piece->Bounds.Origin, FQuat::Identity);
	Mesh->SetWorldTransform(Piece->GetComponentTransform());
	StartScale = GetActorScale3D();
	Velocity = VelocityCmS;
	Axis = SpinAxis.GetSafeNormal(UE_KINDA_SMALL_NUMBER, FVector::UpVector);
	SpinRadS = FMath::DegreesToRadians(SpinDegS);
	Life = FMath::Max(LifeSeconds, 0.1f);
	Shrink = FMath::Clamp(ShrinkSeconds, 0.0f, Life);
	Age = 0.0f;
}

void AEvaJunkTumbler::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Life)
	{
		Destroy();
		return;
	}
	AddActorWorldOffset(Velocity * DeltaSeconds);
	AddActorWorldRotation(FQuat(Axis, SpinRadS * DeltaSeconds));
	if (Shrink > 0.0f && Age > Life - Shrink)
	{
		SetActorScale3D(StartScale * FMath::Max((Life - Age) / Shrink, 0.01f));
	}
}
