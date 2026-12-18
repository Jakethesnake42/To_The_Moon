// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/RepairPhysicsComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Physics/CargoCrate.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/ShipExteriorVolume.h"
#include "Repair/ExtinguisherTool.h"
#include "Repair/PatchPlateTool.h"
#include "Repair/RepairTool.h"
#include "Repair/ShipRepairComponent.h"
#include "EVA/EvaJobTypes.h"
#include "EVA/EvaPhysicsBridge.h"
#include "ToTheMoonPlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "CollisionQueryParams.h"

DEFINE_LOG_CATEGORY(LogRepairPhysics);

namespace TTMRepairPhysicsLocal
{
	/** The defaults, for a world without the component (tests, other game modes). */
	const FRepairPhysicsTuning RepairPhysicsDefaultTuning;

	/** Foam: line-of-sight traces start this far along the jet (cm), off the can and the hand. */
	constexpr float RepairPhysicsFoamSightStartCm = 10.f;

	/** Recoil brace: the crew member behind must be within this much height of you (cm), on the same floor. */
	constexpr float RepairPhysicsBraceMaxHeightCm = 100.f;

	/** The jet's cone half angle (degrees) from the repair tuning's full cone, with its fallback. */
	float RepairPhysicsFoamHalfAngleRad(const UShipRepairComponent* Repair)
	{
		const float FullDeg = Repair ? Repair->GetTuning().FoamConeDeg : 20.f;
		return FMath::DegreesToRadians(0.5f * FMath::Clamp(FullDeg, 1.f, 90.f));
	}
}

URepairPhysicsComponent::URepairPhysicsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;	// server only (BeginPlay)
	// Before physics: the foam push is a velocity change this step integrates
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(false);
}

URepairPhysicsComponent* URepairPhysicsComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<URepairPhysicsComponent>() : nullptr;
}

const FRepairPhysicsTuning& URepairPhysicsComponent::GetTuningFor(const UObject* WorldContextObject)
{
	const URepairPhysicsComponent* Component = Get(WorldContextObject);
	return Component ? Component->Tuning : TTMRepairPhysicsLocal::RepairPhysicsDefaultTuning;
}

void URepairPhysicsComponent::BeginPlay()
{
	Super::BeginPlay();
	const AActor* Owner = GetOwner();
	SetComponentTickEnabled(Owner && Owner->HasAuthority());
}

void URepairPhysicsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	ServerUpdatePlateBraces(DeltaTime);
	ServerUpdateFoamPush();
	ServerUpdateToolOverboard();
}

// ---------------------------------------------------------------------------------------------------------------------
// The patch plate: knock-off numbers, and the brace (hold it square with a grab)

void URepairPhysicsComponent::MakePlateKnockOff(const UObject* WorldContextObject, const FVector& Out, const FVector& Requested,
	FVector& OutLinearCmS, FVector& OutSpinDegS)
{
	const FRepairPhysicsTuning& T = GetTuningFor(WorldContextObject);
	const FVector OutDir = Out.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	FVector Side = FVector::CrossProduct(FVector::UpVector, OutDir);
	if (!Side.Normalize())
	{
		Side = FVector::RightVector;
	}
	if (!Requested.IsNearlyZero())
	{
		OutLinearCmS = Requested;
	}
	else
	{
		OutLinearCmS = OutDir * T.KnockOffOutCmS + FVector::UpVector * T.KnockOffUpCmS + Side * (FMath::FRandRange(-1.f, 1.f) * T.KnockOffSideCmS);
	}
	// Tumble about an axis in the plate's plane (the plane is the wall's: perpendicular to Out)
	const FVector PlaneUp = FVector::CrossProduct(OutDir, Side).GetSafeNormal();
	const float Angle = FMath::FRandRange(0.f, 2.f * PI);
	OutSpinDegS = (Side * FMath::Cos(Angle) + PlaneUp * FMath::Sin(Angle)) * T.KnockOffSpinDegS;
}

void URepairPhysicsComponent::ServerUpdatePlateBraces(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ActiveBraces = 0;
	for (TActorIterator<APatchPlateTool> It(World); It; ++It)
	{
		APatchPlateTool* Plate = *It;
		const UGrabbableComponent* Grabbable = Plate ? Plate->GetGrabbable() : nullptr;
		if (!Plate || !Grabbable)
		{
			continue;
		}
		const bool bSeated = Plate->IsSeated();
		const bool bHeld = bSeated && Grabbable->IsHeld();

		// A change (seated or not, held or not) sets the plate's "a grab holds it square". The first sight only notes it:
		// SeatOnHole already took a kept grab into account.
		FPlateBraceSeen* Seen = PlateBraceSeen.Find(Plate);
		if (!Seen)
		{
			FPlateBraceSeen& Added = PlateBraceSeen.Add(Plate);
			Added.bSeated = bSeated;
			Added.bHeld = bHeld;
		}
		else if (Seen->bSeated != bSeated || Seen->bHeld != bHeld)
		{
			Seen->bSeated = bSeated;
			Seen->bHeld = bHeld;
			Plate->SetGrabHoldsSquare(bHeld);
			if (bSeated)
			{
				UE_LOG(LogRepairPhysics, Log, TEXT("[RepairPhys] %s on %s: %s"), *Plate->GetName(), ShipDamage::GetZoneId(Plate->GetSeatedZone()),
					bHeld ? TEXT("braced by a grab: held square") : TEXT("the grab let go"));
			}
		}

		if (!bHeld)
		{
			continue;
		}
		++ActiveBraces;

		// The holder must stay within reach (the brace has no hold spring, so the grabber's own slip rule never fires)
		for (UGrabberComponent* Grabber : Grabbable->GetHolders())
		{
			const APawn* Pawn = Grabber ? Cast<APawn>(Grabber->GetOwner()) : nullptr;
			if (!Pawn)
			{
				continue;
			}
			FVector Eyes;
			FRotator EyesRotation;
			Pawn->GetActorEyesViewPoint(Eyes, EyesRotation);
			float& OutSeconds = BraceOutOfReachSeconds.FindOrAdd(Grabber);
			if (FVector::DistSquared(Eyes, Plate->GetActorLocation()) <= FMath::Square(Tuning.BraceReachCm))
			{
				OutSeconds = 0.f;
				continue;
			}
			OutSeconds += DeltaTime;
			if (OutSeconds > Tuning.BraceSlipGraceSeconds)
			{
				OutSeconds = 0.f;
				UE_LOG(LogRepairPhysics, Log, TEXT("[RepairPhys] %s walked away from the plate on %s: the brace slips."),
					*GetNameSafe(Pawn->GetPlayerState()), ShipDamage::GetZoneId(Plate->GetSeatedZone()));
				if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
				{
					PC->ClientMessage(TEXT("[Ship] You let go of the plate. It slips crooked on its magnets."));
				}
				Grabber->ForceRelease(EGrabReleaseReason::Slipped);
				break;	// the holder list changed
			}
		}
	}

	// Forget plates and grabbers that are gone
	for (auto It = PlateBraceSeen.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = BraceOutOfReachSeconds.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Extinguisher: recoil (predicted by the sprayer's movement) and the foam push (server)

bool URepairPhysicsComponent::IsBracedFromBehind(const ACharacter* Character, const FVector& Back)
{
	const UWorld* World = Character ? Character->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return false;
	}
	const FRepairPhysicsTuning& T = GetTuningFor(Character);
	const FVector BackFlat = FVector(Back.X, Back.Y, 0.f).GetSafeNormal();
	if (BackFlat.IsNearlyZero())
	{
		return false;
	}
	const float CosCone = FMath::Cos(FMath::DegreesToRadians(T.RecoilBraceConeDeg));
	const FVector Me = Character->GetActorLocation();
	const float MyRadius = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.f;
	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		const ACharacter* Other = PlayerState ? Cast<ACharacter>(PlayerState->GetPawn()) : nullptr;
		if (!Other || Other == Character)
		{
			continue;
		}
		const FVector Delta = Other->GetActorLocation() - Me;
		if (FMath::Abs(Delta.Z) > TTMRepairPhysicsLocal::RepairPhysicsBraceMaxHeightCm)
		{
			continue;
		}
		const FVector Flat(Delta.X, Delta.Y, 0.f);
		const float Distance = Flat.Size();
		const float OtherRadius = Other->GetCapsuleComponent() ? Other->GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.f;
		if (Distance < KINDA_SMALL_NUMBER || Distance - MyRadius - OtherRadius > T.RecoilBraceGapCm)
		{
			continue;
		}
		if (FVector::DotProduct(Flat / Distance, BackFlat) >= CosCone)
		{
			return true;
		}
	}
	return false;
}

FVector URepairPhysicsComponent::ComputeExtinguisherRecoil(const ACharacter* Character, bool bCrouched)
{
	if (!Character || !Character->IsLocallyControlled())
	{
		return FVector::ZeroVector;
	}
	// Spraying, on this machine's own input: Use held (with the can in hand, Use always sprays it) and charge left
	const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(Character->GetController());
	if (!PC || PC->GetLocalUseProgress() < 0.f)
	{
		return FVector::ZeroVector;
	}
	const ARepairTool* Can = ARepairTool::GetHeldToolOfKind(Character, ERepairToolKind::Extinguisher);
	if (!Can || Can->GetCharge() <= 0.f || Can->IsLost() || Can->IsUsedUp())
	{
		return FVector::ZeroVector;
	}
	FVector Flat = PC->GetControlRotation().Vector();
	Flat.Z = 0.f;
	if (!Flat.Normalize())
	{
		return FVector::ZeroVector;	// aiming straight down or up: no flat part to push against
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(Character);
	float Speed = Repair ? Repair->GetTuning().RecoilCmS : 150.f;
	const FRepairPhysicsTuning& T = GetTuningFor(Character);
	const FVector Back = -Flat;
	if (bCrouched)
	{
		Speed *= T.RecoilCrouchScale;
	}
	if (IsBracedFromBehind(Character, Back))
	{
		Speed *= T.RecoilBraceScale;
	}
	return Back * FMath::Max(Speed, 0.f);
}

void URepairPhysicsComponent::ServerUpdateFoamPush()
{
	using namespace TTMRepairPhysicsLocal;

	UWorld* World = GetWorld();
	FoamPushedNow = 0;
	if (!World || Tuning.FoamPushCmS <= 0.f)
	{
		return;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	const float Range = Repair ? Repair->GetTuning().FoamRangeCm : 300.f;
	const float TanHalf = FMath::Tan(RepairPhysicsFoamHalfAngleRad(Repair));

	for (TActorIterator<AExtinguisherTool> It(World); It; ++It)
	{
		AExtinguisherTool* Can = *It;
		FVector Origin;
		FVector Direction;
		if (!Can || !Can->IsSpraying() || Can->GetCharge() <= 0.f || !Can->GetJet(Origin, Direction) || !Direction.Normalize())
		{
			continue;
		}
		const APawn* Sprayer = Can->GetHolderPawn();

		// Loose physics bodies within the jet's reach (crates, bags, cups, tools: PhysicsBody objects)
		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairPhysicsFoam), false, Can);
		if (Sprayer)
		{
			Params.AddIgnoredActor(Sprayer);
		}
		World->OverlapMultiByObjectType(Overlaps, Origin + Direction * (0.5f * Range), FQuat::Identity,
			FCollisionObjectQueryParams(ECC_PhysicsBody), FCollisionShape::MakeSphere(0.5f * Range + 30.f), Params);

		int32 Pushed = 0;
		TSet<const UPrimitiveComponent*> Seen;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			UPrimitiveComponent* Body = Overlap.GetComponent();
			const AActor* Owner = Body ? Body->GetOwner() : nullptr;
			if (!Body || !Owner || Seen.Contains(Body) || !Body->IsSimulatingPhysics() || Owner->IsA<APawn>())
			{
				continue;
			}
			Seen.Add(Body);
			const ACargoCrate* Crate = Cast<ACargoCrate>(Owner);
			if (Crate && (Crate->IsHeld() || Crate->IsSecured()))
			{
				continue;	// held: the holder moves it; secured: locked
			}
			const float Mass = Body->GetMass();
			if (Mass <= KINDA_SMALL_NUMBER || Mass > Tuning.FoamMaxMassKg)
			{
				continue;
			}

			// Inside the cone (the body's size counts: a crate's edge in the jet is in the jet)
			const FVector Centre = Body->Bounds.Origin;
			const FVector ToBody = Centre - Origin;
			const float Along = FVector::DotProduct(ToBody, Direction);
			if (Along <= 0.f || Along > Range + Body->Bounds.SphereRadius)
			{
				continue;
			}
			const float Off = (ToBody - Direction * Along).Size();
			if (Off > Along * TanHalf + 0.5f * Body->Bounds.SphereRadius)
			{
				continue;
			}
			// Clear line (walls and the ship, not other loose things)
			FCollisionQueryParams SightParams(SCENE_QUERY_STAT(RepairPhysicsFoamSight), false, Can);
			SightParams.AddIgnoredActor(Owner);
			if (Sprayer)
			{
				SightParams.AddIgnoredActor(Sprayer);
			}
			if (World->LineTraceTestByObjectType(Origin + Direction * RepairPhysicsFoamSightStartCm, Centre,
				FCollisionObjectQueryParams(ECC_WorldStatic), SightParams))
			{
				continue;
			}

			// Velocity level: bring its speed along the jet up to the push speed (never slows it, never adds past it)
			const float Wanted = Tuning.FoamPushCmS * FMath::Min(1.f, Tuning.FoamFullPushMassKg / Mass);
			const FVector Velocity = Body->GetPhysicsLinearVelocity();
			const float AlongSpeed = FVector::DotProduct(Velocity, Direction);
			if (AlongSpeed < Wanted)
			{
				Body->WakeAllRigidBodies();
				Body->SetPhysicsLinearVelocity(Velocity + Direction * (Wanted - AlongSpeed));
			}
			if (++Pushed >= Tuning.FoamMaxBodies)
			{
				break;
			}
		}
		FoamPushedNow += Pushed;
	}
	if (FoamPushedNow > FoamPushedPeak)
	{
		FoamPushedPeak = FoamPushedNow;
		UE_LOG(LogRepairPhysics, Log, TEXT("[RepairPhys] Foam push: %d bodies in the jet (new peak)."), FoamPushedPeak);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tools out of the cargo door (server, in space)

void URepairPhysicsComponent::ServerUpdateToolOverboard()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const bool bActive = Launch && Launch->HasLiftedOff() && Launch->IsExteriorSpace();
	if (!bActive)
	{
		if (bToolCheckActive)
		{
			ToolDoorTracks.Reset();
			bToolCheckActive = false;
		}
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (bToolCheckActive && Now - LastToolCheckTime < Tuning.ToolOverboardCheckSeconds)
	{
		return;
	}
	const double SinceLast = bToolCheckActive ? Now - LastToolCheckTime : 0.0;
	LastToolCheckTime = Now;
	const bool bFirstCheck = !bToolCheckActive;
	bToolCheckActive = true;

	TArray<const AShipExteriorVolume*, TInlineAllocator<4>> Volumes;
	for (TActorIterator<AShipExteriorVolume> It(World); It; ++It)
	{
		Volumes.Add(*It);
	}
	if (Volumes.Num() == 0)
	{
		return;	// ULaunchSequenceComponent already warns about the missing volume
	}
	const double MaxHonestMoveCm = static_cast<double>(Tuning.ToolMaxHonestSpeedCmS) * FMath::Max(SinceLast, static_cast<double>(Tuning.ToolOverboardCheckSeconds));

	for (TActorIterator<ARepairTool> It(World); It; ++It)
	{
		ARepairTool* Tool = *It;
		if (!Tool || Tool->IsLost() || Tool->IsUsedUp())
		{
			ToolDoorTracks.Remove(Tool);
			continue;
		}
		const FVector Location = Tool->GetActorLocation();
		const int32 ResetCount = Tool->GetResetCount();
		FToolDoorTrack* Track = ToolDoorTracks.Find(Tool);
		if (!Track || bFirstCheck)
		{
			FToolDoorTrack& Added = ToolDoorTracks.FindOrAdd(Tool);
			Added.LastLocation = Location;
			Added.LastResetCount = ResetCount;
			continue;
		}
		const FVector Last = Track->LastLocation;
		const bool bTeleported = ResetCount != Track->LastResetCount || FVector::Dist(Last, Location) > MaxHonestMoveCm;
		Track->LastResetCount = ResetCount;
		// A tool in a player's hand is never lost (held out past the door line, it is still in hand; 2-player test B4).
		// Its track only follows it while it is inside the ship, so the first check after it is let go runs from the
		// last in-ship point to where it is then: dropped out there, it is lost; pulled back in, it is not.
		if (Tool->GetHolderPawn() != nullptr)
		{
			if (bTeleported || !Volumes.ContainsByPredicate([&Location](const AShipExteriorVolume* Volume) { return Volume->ContainsPoint(Location); }))
			{
				Track->LastLocation = Location;
			}
			continue;
		}
		Track->LastLocation = Location;
		if (bTeleported)
		{
			continue;	// sent home, a reset, a debug move: not a trip through the doorway
		}
		// F6b: an outside tool on its lanyard or a hull plate seated on a job belongs outside (in hold mode the rear door is
		// the airlock hatch); a let-go plate drifting off is lost by its own drift rule (Docs/EVA_Plan.md F6b)
		if (TTMEvaJobs::IsKeptOutside(Tool) || TTMEvaPhysicsBridge::IsToolDriftingAway(Tool))
		{
			continue;
		}
		for (const AShipExteriorVolume* Volume : Volumes)
		{
			if (Volume->DoesSegmentTouch(Last, Location))
			{
				++ToolsLostOutOfDoor;
				UE_LOG(LogRepairPhysics, Warning, TEXT("[RepairPhys] %s went out of the cargo door: lost overboard."), *Tool->GetName());
				ToolDoorTracks.Remove(Tool);
				Tool->MarkLost(TEXT("out of the cargo door"), ERepairToolLoss::Overboard);
				break;
			}
		}
	}

	for (auto It = ToolDoorTracks.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

FString URepairPhysicsComponent::GetDebugLine() const
{
	return FString::Printf(TEXT("RepairPhys | braces %d | foam %d (peak %d) | tools out of the door %d"),
		ActiveBraces, FoamPushedNow, FoamPushedPeak, ToolsLostOutOfDoor);
}
