// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/LifeRing.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/HoseTetherComponent.h"
#include "Physics/PeoplePullComponent.h"
#include "Physics/CrewBodyBridge.h"
#include "Physics/ShipInteriorVolume.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaTetherComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Preflight/HoldDoor.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "LifeRing"

namespace TTMLifeRingLocal
{
	const FName LifeRingSocketCatch(TEXT("Catch"));
	const FName LifeRingSocketHookPoint(TEXT("HookPoint"));
	const FName LifeRingSocketRope(TEXT("RopePoint"));
	const FName LifeRingBoardSocketHook(TEXT("Hook"));
	const FName LifeRingReelSocketCrank(TEXT("Crank"));
	const FName LifeRingReelSocketLever(TEXT("Lever"));
	const FName LifeRingReelSocketNeedle(TEXT("Needle"));
	const FName LifeRingReelSocketNumber(TEXT("Number"));
	/** The body's fairlead: where the rope leaves the reel (without it, the fixed spot under the drum). */
	const FName LifeRingReelSocketLineExit(TEXT("LineExit"));
	const FVector LifeRingReelRopeFallback(12.0f, 0.0f, -20.0f);
	const FName LifeRingReelSocketUseCrank(TEXT("UsePoint_Crank"));

	/** The ring's centre is this far below its HookPoint when it hangs (cm; the art's HookPoint is (+17, 0, 0)). */
	constexpr float LifeRingHookPointCm = 17.0f;

	/** Past the rear door's plane by this much (cm) and out of the hold box = outside (no gravity). */
	constexpr float LifeRingOutsideDepthCm = 20.0f;

	/** Parked: damping that keeps it still between the server's holds. */
	constexpr float LifeRingParkedDamping = 5.0f;

	/** Parked: put back on the hook once it is this far off it (cm). */
	constexpr float LifeRingParkSlackCm = 1.0f;

	/** Catch checks (s). */
	constexpr double LifeRingCatchPeriod = 0.1;

	/** "At rest" for the walk back to the hook (cm/s). */
	constexpr float LifeRingRestSpeedCmS = 15.0f;

	/** Further than the rope plus this from the reel (cm) is a lost ring: back on the hook. */
	constexpr float LifeRingLostExtraCm = 1000.0f;

	/** The rope's length only changes when it moves this much (cm): every change is a net update. */
	constexpr float LifeRingRopeStepCm = 1.0f;

	/** The reel's steering: a person deeper than this (cm, negative = inside the door plane) is in. */
	constexpr float LifeRingPersonInsideDepthCm = -40.0f;

	/** Approach: nearer the hull than this share of the mouth's depth and off the axis = straight out first. */
	constexpr float LifeRingBackOffFraction = 0.7f;

	/** Approach: at the mouth means on the axis and no deeper than the mouth plus this (cm). */
	constexpr float LifeRingMouthDepthToleranceCm = 60.0f;

	/** Test commands: a launch from this far outside the door plane (cm), on the axis. */
	constexpr float LifeRingTestLaunchOutCm = 60.0f;

	/** The reel's art (the tether reel's family). */
	constexpr float LifeRingReelRopePerTurnCm = 107.0f;
	constexpr float LifeRingReelCrankDegS = 360.0f / 0.7f;
	constexpr float LifeRingReelLeverFreeDeg = 40.0f;
	constexpr float LifeRingReelNeedleMinYawDeg = -135.0f;
	constexpr float LifeRingReelNeedleSpanDeg = 270.0f;
	constexpr float LifeRingReelRopeInterpSpeed = 10.0f;
	const FVector LifeRingReelCrankZoneExtent(15.0f, 25.0f, 25.0f);

	/** The rope's feel: a light line, caught at its end with a small bounce, a little give in the hands. */
	FHoseTetherFeel LifeRingRopeFeel()
	{
		FHoseTetherFeel Feel;
		Feel.SocketName = LifeRingSocketRope;
		Feel.LocalOffset = FVector(-35.0f, 0.0f, 0.0f);
		Feel.PullBackGain = 10.0f;
		Feel.MaxPullBackSpeedCmS = 400.0f;
		Feel.CatchBounce = 0.2f;
		Feel.SnapBackSpeedCmS = 60.0f;
		Feel.SnapBackUpSpeedCmS = 0.0f;
		Feel.TautSlackCm = 30.0f;
		Feel.HeldSlackCm = 5.0f;
		Feel.TautSlipDistanceCm = 80.0f;
		Feel.ThicknessCm = 4.0f;
		Feel.NumSegments = 32;
		Feel.FloorClearanceCm = 2.0f;
		return Feel;
	}

	/** The rear door's plane: depth of P past it (cm). False without an airlock. */
	bool LifeRingDoorDepth(const UObject* Context, const FVector& P, float& OutDepth, FVector& OutHatch, FVector& OutOut)
	{
		const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(Context);
		if (!Airlock)
		{
			return false;
		}
		Airlock->GetHatchPlane(OutHatch, OutOut);
		OutOut = OutOut.GetSafeNormal();
		if (OutOut.IsNearlyZero())
		{
			return false;
		}
		OutDepth = static_cast<float>(FVector::DotProduct(P - OutHatch, OutOut));
		return true;
	}

	UToTheMoonCharacterMovementComponent* LifeRingMove(const APawn* Pawn)
	{
		const ACharacter* Character = Cast<ACharacter>(Pawn);
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}

	FTransform LifeRingSocketOnRoot(const UStaticMeshComponent* Component, FName Socket)
	{
		return Component->GetSocketTransform(Socket, RTS_Component) * Component->GetRelativeTransform();
	}
}

// =====================================================================================================================
// ALifeRing

ALifeRing::ALifeRing()
{
	PrimaryActorTick.bCanEverTick = true;
	CatchSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_RingCatch.SFX_RingCatch")));
	bReplicates = true;
	SetReplicatingMovement(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	RingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RingMesh"));
	SetRootComponent(RingMesh);
	if (CylinderMesh.Succeeded())
	{
		RingMesh->SetStaticMesh(CylinderMesh.Object);
	}
	// Placeholder: a disc 70 across, 18 thick, its axis along +Z (the art's ring axis)
	RingMesh->SetRelativeScale3D(FVector(0.7f, 0.7f, 0.18f));
	RingMesh->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	RingMesh->BodyInstance.bSimulatePhysics = true;
	RingMesh->SetCanEverAffectNavigation(false);
	RingMesh->SetGenerateOverlapEvents(false);

	Grabbable = CreateDefaultSubobject<UGrabbableComponent>(TEXT("Grabbable"));
	// Hold Throw to throw harder (a 900 cm/s crate throw overshoots most floaters)
	Grabbable->ChargedThrowMinSpeedCmS = 200.0f;
	Grabbable->ChargedThrowMaxSpeedCmS = 500.0f;
	Grabbable->ChargedThrowFullSeconds = 1.0f;

	RingArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_LifeRing")));
}

void ALifeRing::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALifeRing, bParked);
	DOREPLIFETIME(ALifeRing, HeldPerson);
}

void ALifeRing::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void ALifeRing::ApplyArt()
{
	if (!RingMesh)
	{
		return;
	}
	if (UStaticMesh* Art = TTMFlightDeckAssets::LoadMeshIfPresent(RingArt))
	{
		RingMesh->SetStaticMesh(Art);
		RingMesh->SetRelativeScale3D(FVector::OneVector);
		bPlaceholder = false;
	}
	RingMesh->SetMassOverrideInKg(NAME_None, MassKg, true);
	RingMesh->SetLinearDamping(InsideLinearDamping);
	RingMesh->SetAngularDamping(0.5f);
}

void ALifeRing::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
	ApplyZone();
	RingBeganPlayTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	// Loaded up front, so a catch never loads from disk; a dedicated server plays nothing
	if (GetNetMode() != NM_DedicatedServer && !CatchSound.IsNull())
	{
		LoadedCatchSound = CatchSound.LoadSynchronous();
	}
}

void ALifeRing::OnRep_HeldPerson(APawn* PreviousHeld)
{
	// Only a catch seen happening: not the first replication of a late joiner (before or just after BeginPlay), not a
	// let-go, and not one person swapped for another in one update (no new WHUMP for that)
	const UWorld* World = GetWorld();
	const bool bJustJoined = !HasActorBegunPlay() || !World || World->GetTimeSeconds() - RingBeganPlayTime < 0.5;
	if (HeldPerson && !PreviousHeld && !bJustJoined)
	{
		PlayCatchSound();
	}
}

void ALifeRing::PlayCatchSound()
{
	if (GetNetMode() == NM_DedicatedServer || !LoadedCatchSound)
	{
		return;
	}
	const FVector Where = RingMesh ? RingMesh->Bounds.Origin : GetActorLocation();
	UGameplayStatics::PlaySoundAtLocation(this, LoadedCatchSound, Where, CatchVolume);
}

void ALifeRing::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		ServerReleasePerson(TEXT("the ring is gone"));
	}
	Super::EndPlay(EndPlayReason);
}

FVector ALifeRing::GetCatchPoint() const
{
	using namespace TTMLifeRingLocal;
	if (RingMesh && !bPlaceholder && RingMesh->DoesSocketExist(LifeRingSocketCatch))
	{
		return RingMesh->GetSocketLocation(LifeRingSocketCatch);
	}
	return GetActorLocation();
}

bool ALifeRing::IsOutsideShip() const
{
	using namespace TTMLifeRingLocal;
	float Depth = 0.0f;
	FVector Hatch, Out;
	if (!LifeRingDoorDepth(this, GetActorLocation(), Depth, Hatch, Out) || Depth <= LifeRingOutsideDepthCm)
	{
		return false;
	}
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this);
	return !(Airlock && Airlock->ContainsPoint(GetActorLocation()));
}

void ALifeRing::ApplyZone()
{
	using namespace TTMLifeRingLocal;
	if (!RingMesh)
	{
		return;
	}
	const bool bOutside = !bParked && IsOutsideShip();
	const bool bHeld = HeldPerson != nullptr;
	// No gravity with someone on it (they are outside): reeled through the door it stays at the door's mid-height on the
	// axis until they have crossed, instead of dropping to the floor and towing them down into the sill
	const bool bGravity = !bParked && !bOutside && !bHeld;
	if (bZoneApplied && bOutside == bZoneOutside && bHeld == bZoneHeld && RingMesh->IsGravityEnabled() == bGravity)
	{
		return;
	}
	bZoneApplied = true;
	bZoneOutside = bOutside;
	bZoneHeld = bHeld;
	RingMesh->SetEnableGravity(bGravity);
	// Outside with someone on it: hard damping (ring and person come to rest together); else a free throw carries
	RingMesh->SetLinearDamping(bParked ? LifeRingParkedDamping
		: (bOutside ? (bHeld ? HeldLinearDamping : OutsideLinearDamping) : InsideLinearDamping));
	RingMesh->SetAngularDamping(bParked ? LifeRingParkedDamping : 0.5f);
}

void ALifeRing::OnRep_Parked()
{
	ApplyZone();
}

void ALifeRing::ServerPark(const FTransform& At, const TCHAR* Why)
{
	if (!HasAuthority() || !RingMesh)
	{
		return;
	}
	if (Grabbable)
	{
		Grabbable->ReleaseAllHolders();
	}
	ServerReleasePerson(Why);
	bParked = true;
	ParkTransform = At;
	RestSince = -1.0;
	SetActorTransform(At, false, nullptr, ETeleportType::TeleportPhysics);
	if (RingMesh->IsSimulatingPhysics())
	{
		RingMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		RingMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		RingMesh->PutRigidBodyToSleep();
	}
	ApplyZone();
	ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s back on its hook (%s)."), *GetName(), Why ? Why : TEXT(""));
}

void ALifeRing::ServerReleasePerson(const TCHAR* Why)
{
	APawn* Person = HeldPerson;
	if (!HasAuthority() || !Person)
	{
		HeldPerson = nullptr;
		return;
	}
	HeldPerson = nullptr;
	if (UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this))
	{
		if (Pull->GetPassengerHolder(Person) == this)
		{
			Pull->SetPassengerHeldBy(Person, nullptr);
		}
	}
	if (UToTheMoonCharacterMovementComponent* Move = TTMLifeRingLocal::LifeRingMove(Person))
	{
		if (Move->GetLifeRingHold() == this)
		{
			Move->ServerSetLifeRingHold(nullptr);
		}
	}
	ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s lets go of %s (%s)."), *GetName(), *GetNameSafe(Person), Why ? Why : TEXT(""));
}

void ALifeRing::ServerReelToward(const FVector& Target, float SpeedCmS)
{
	if (!HasAuthority() || bParked || !RingMesh || !RingMesh->IsSimulatingPhysics() || (Grabbable && Grabbable->IsHeld()))
	{
		return;
	}
	const FVector To = Target - GetActorLocation();
	FVector Velocity = To.GetSafeNormal() * SpeedCmS;
	if (RingMesh->IsGravityEnabled())
	{
		// Inside: dragged along the floor (gravity keeps its own say on the way down)
		Velocity.Z = FMath::Min(Velocity.Z, RingMesh->GetPhysicsLinearVelocity().Z);
	}
	RingMesh->SetPhysicsLinearVelocity(Velocity);
	RingMesh->WakeRigidBody();
}

void ALifeRing::Tick(float DeltaSeconds)
{
	using namespace TTMLifeRingLocal;
	Super::Tick(DeltaSeconds);
	ApplyZone();
	if (!HasAuthority() || !RingMesh)
	{
		return;
	}
	if (bParked)
	{
		if (Grabbable && Grabbable->IsHeld())
		{
			bParked = false;
			ApplyZone();
			ForceNetUpdate();
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s taken off its hook."), *GetName());
			return;
		}
		// Held on the hook: anything that nudged it (the door's burst, a bump) is undone at once
		const bool bMoved = FVector::DistSquared(GetActorLocation(), ParkTransform.GetLocation()) > FMath::Square(LifeRingParkSlackCm)
			|| !GetActorQuat().Equals(ParkTransform.GetRotation(), 0.01f);
		if (bMoved || RingMesh->IsAnyRigidBodyAwake())
		{
			SetActorTransform(ParkTransform, false, nullptr, ETeleportType::TeleportPhysics);
			if (RingMesh->IsSimulatingPhysics())
			{
				RingMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
				RingMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				RingMesh->PutRigidBodyToSleep();
			}
		}
		return;
	}
	ServerCheckHeldPerson();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextCatchCheckTime)
	{
		NextCatchCheckTime = Now + LifeRingCatchPeriod;
		ServerTryCatch();
	}
	ServerCheckHome(DeltaSeconds);
}

void ALifeRing::ServerTryCatch()
{
	if (HeldPerson)
	{
		return;
	}
	const FVector Catch = GetCatchPoint();
	const double RadiusSq = FMath::Square(static_cast<double>(CatchRadiusCm));

	// Passengers outside (the people pull moves them)
	if (UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this))
	{
		TArray<APawn*> OutsidePassengers;
		Pull->GetOutsidePassengers(OutsidePassengers);
		for (APawn* Passenger : OutsidePassengers)
		{
			if (Passenger && !Pull->GetPassengerHolder(Passenger) && FVector::DistSquared(Passenger->GetActorLocation(), Catch) <= RadiusSq)
			{
				HeldPerson = Passenger;
				Pull->SetPassengerHeldBy(Passenger, this);
				ServerSettleOnCatch(Passenger);
				ForceNetUpdate();
				UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s catches the life ring."), *GetNameSafe(Passenger));
				return;
			}
		}
	}

	// Crew floating free (not clipped on, not in someone's hands)
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (const APlayerState* State : GameState->PlayerArray)
	{
		APawn* Pawn = State ? State->GetPawn() : nullptr;
		UToTheMoonCharacterMovementComponent* Move = TTMLifeRingLocal::LifeRingMove(Pawn);
		if (!Move || !Move->IsFloating() || Move->IsEvaTowed() || Move->IsEvaTowing() || Move->GetLifeRingHold())
		{
			continue;
		}
		const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Pawn);
		if ((Tether && Tether->IsClipped()) || FVector::DistSquared(Pawn->GetActorLocation(), Catch) > RadiusSq)
		{
			continue;
		}
		HeldPerson = Pawn;
		Move->ServerSetLifeRingHold(this);
		ServerSettleOnCatch(Pawn);
		ForceNetUpdate();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s catches the life ring."), *GetNameSafe(Pawn));
		return;
	}
}

void ALifeRing::ServerSettleOnCatch(APawn* Person)
{
	// The host hears the catch here (clients through OnRep_HeldPerson)
	PlayCatchSound();
	if (!Person || !RingMesh || !RingMesh->IsSimulatingPhysics())
	{
		return;
	}
	// A 2 kg ring hardly moves an 80 kg person: the pair goes on at about the person's own velocity
	const FVector PersonVelocity = Person->GetVelocity();
	const FVector RingVelocity = RingMesh->GetPhysicsLinearVelocity();
	const FVector Handoff = ((RingVelocity - PersonVelocity) * CatchVelocityShare).GetClampedToMaxSize(CatchMaxHandoffCmS);
	RingMesh->SetPhysicsLinearVelocity(PersonVelocity + Handoff);
	RingMesh->SetPhysicsAngularVelocityInDegrees(RingMesh->GetPhysicsAngularVelocityInDegrees() * 0.2f);
	ApplyZone();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] Catch: ring %.0f cm/s, %s %.0f cm/s; the pair goes on at %.0f cm/s."),
		RingVelocity.Size(), *GetNameSafe(Person), PersonVelocity.Size(), (PersonVelocity + Handoff).Size());
}

void ALifeRing::ServerDebugLaunch(const FVector& From, const FVector& Velocity)
{
	if (!HasAuthority() || !RingMesh)
	{
		return;
	}
	if (Grabbable)
	{
		Grabbable->ReleaseAllHolders();
	}
	ServerReleasePerson(TEXT("test launch"));
	bParked = false;
	RestSince = -1.0;
	SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics);
	ApplyZone();
	if (RingMesh->IsSimulatingPhysics())
	{
		RingMesh->WakeRigidBody();
		RingMesh->SetPhysicsLinearVelocity(Velocity);
		RingMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}
	ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s launched (test) from (%.0f, %.0f, %.0f) at %.0f cm/s."), *GetName(), From.X, From.Y, From.Z, Velocity.Size());
}

void ALifeRing::ServerCheckHeldPerson()
{
	APawn* Person = HeldPerson;
	if (!Person)
	{
		return;
	}
	if (!IsValid(Person))
	{
		HeldPerson = nullptr;
		return;
	}
	// A passenger is held through the people pull. Crew by their own move, possessed or not: a crew member who dies on the
	// ring is unpossessed 2 s later (V3 spectating) and must stay on it to be reeled in (TTMCrewBody::IsCrewPawn)
	if (const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this); Pull && !TTMCrewBody::IsCrewPawn(Person))
	{
		if (!Pull->IsPassengerOutside(Person) || Pull->GetPassengerHolder(Person) != this)
		{
			ServerReleasePerson(TEXT("back inside, or taken"));
		}
		return;
	}
	const UToTheMoonCharacterMovementComponent* Move = TTMLifeRingLocal::LifeRingMove(Person);
	if (!Move || !Move->IsOutside() || Move->GetLifeRingHold() != this)
	{
		ServerReleasePerson(TEXT("back inside, or taken"));
		return;
	}
	// Clipped on (as the tow lets go, EvaTow): the line has them now, and their Gibby Jets and puffs come back
	if (const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Person); Tether && Tether->IsClipped())
	{
		ServerReleasePerson(TEXT("clipped on"));
	}
}

void ALifeRing::ServerCheckHome(float DeltaSeconds)
{
	using namespace TTMLifeRingLocal;
	ALifeRingReel* OwnReel = Reel.Get();
	if (!OwnReel)
	{
		return;
	}
	const float FromReel = static_cast<float>(FVector::Dist(GetActorLocation(), OwnReel->GetRopeAnchor()));
	if (FromReel > OwnReel->RopeLengthCm + LifeRingLostExtraCm)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ring] %s is %.0f cm from its reel (past its rope): put back on the hook."), *GetName(), FromReel);
		ServerPark(OwnReel->GetHookTransform(), TEXT("found far away"));
		return;
	}
	if (ReturnToHookSeconds <= 0.0f || (Grabbable && Grabbable->IsHeld()) || HeldPerson || IsOutsideShip()
		|| RingMesh->GetPhysicsLinearVelocity().SizeSquared() > FMath::Square(LifeRingRestSpeedCmS))
	{
		RestSince = -1.0;
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (RestSince < 0.0)
	{
		RestSince = Now;
	}
	else if (Now - RestSince >= ReturnToHookSeconds)
	{
		ServerPark(OwnReel->GetHookTransform(), TEXT("left lying in the ship"));
	}
}

// =====================================================================================================================
// ALifeRingReel

ALifeRingReel::ALifeRingReel()
{
	using namespace TTMLifeRingLocal;
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(10.0f);
	RingClass = ALifeRing::StaticClass();

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakePart = [this](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Root);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetGenerateOverlapEvents(false);
		return Part;
	};
	WallMount = MakePart(TEXT("WallMount"));
	Body = MakePart(TEXT("Body"));
	Drum = MakePart(TEXT("Drum"));
	CrankMesh = MakePart(TEXT("CrankMesh"));
	LeverMesh = MakePart(TEXT("LeverMesh"));
	NeedleMesh = MakePart(TEXT("NeedleMesh"));
	Plate = MakePart(TEXT("Plate"));
	Board = MakePart(TEXT("Board"));

	// Placeholder look (pivot = the axle on the wall, +X out of the wall): a drum 44 across, a crank stub, a slate board
	if (CylinderMesh.Succeeded())
	{
		Drum->SetStaticMesh(CylinderMesh.Object);
		CrankMesh->SetStaticMesh(CylinderMesh.Object);
	}
	Drum->SetRelativeLocation(FVector(12.0f, 0.0f, 0.0f));
	Drum->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Drum->SetRelativeScale3D(FVector(0.44f, 0.44f, 0.2f));
	Drum->SetCollisionProfileName(TEXT("BlockAll"));
	CrankMesh->SetRelativeLocation(FVector(28.0f, 12.0f, 0.0f));
	CrankMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	CrankMesh->SetRelativeScale3D(FVector(0.05f, 0.05f, 0.12f));
	if (CubeMesh.Succeeded())
	{
		Board->SetStaticMesh(CubeMesh.Object);
	}
	// The board: world (191, -700, 243) for a reel at (200, -632, 130) facing world -X (yaw 180); pitched to the wall
	Board->SetRelativeLocation(FVector(9.0f, 68.0f, 113.0f));
	Board->SetRelativeRotation(FRotator(-17.0f, 0.0f, 0.0f));
	Board->SetRelativeScale3D(FVector(0.03f, 0.84f, 1.12f));
	Board->SetCollisionProfileName(TEXT("BlockAll"));

	CrankZone = CreateDefaultSubobject<UBoxComponent>(TEXT("CrankZone"));
	CrankZone->SetupAttachment(Root);
	CrankZone->SetRelativeLocation(FVector(28.0f, 0.0f, 0.0f));
	CrankZone->SetBoxExtent(LifeRingReelCrankZoneExtent);
	CrankZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CrankZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	CrankZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CrankZone->SetCanEverAffectNavigation(false);

	Rope = CreateDefaultSubobject<UHoseTetherComponent>(TEXT("Rope"));
	Rope->SetupAttachment(Root);
	Rope->SetRelativeLocation(LifeRingReelRopeFallback);
	Rope->ApplyFeel(LifeRingRopeFeel());

	WallMountArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_WallMount")));
	BodyArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Body")));
	DrumArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_LifeRing_RopeDrum")));
	CrankArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Crank")));
	LeverArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Lever")));
	NeedleArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Needle")));
	PlateArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_LifeRing_ReelPlate")));
	BoardArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_LifeRing_Board")));
	RopeSegmentArt = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_LifeRing_RopeSegment")));
}

void ALifeRingReel::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALifeRingReel, Ring);
	DOREPLIFETIME(ALifeRingReel, ReelerCount);
}

void ALifeRingReel::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void ALifeRingReel::ApplyArt()
{
	using namespace TTMLifeRingLocal;
	if (!Body || !Board)
	{
		return;
	}
	// The board shows its art on its own (it is placed by its component's transform)
	if (UStaticMesh* BoardMesh = TTMFlightDeckAssets::LoadMeshIfPresent(BoardArt))
	{
		Board->SetStaticMesh(BoardMesh);
		Board->SetRelativeScale3D(FVector::OneVector);
	}
	UStaticMesh* BodyMesh = TTMFlightDeckAssets::LoadMeshIfPresent(BodyArt);
	bArtLook = BodyMesh != nullptr;
	if (!bArtLook)
	{
		if (Rope)
		{
			Rope->SetRelativeLocation(LifeRingReelRopeFallback);
		}
		return;
	}
	Body->SetStaticMesh(BodyMesh);
	Body->SetRelativeTransform(FTransform::Identity);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	// The rope leaves from the fairlead (the anchor the reel's pull and the drawn rope both use)
	if (Rope)
	{
		Rope->SetRelativeLocation(Body->DoesSocketExist(LifeRingReelSocketLineExit)
			? LifeRingSocketOnRoot(Body, LifeRingReelSocketLineExit).GetLocation() : LifeRingReelRopeFallback);
	}
	CrankSocket = LifeRingSocketOnRoot(Body, LifeRingReelSocketCrank);
	LeverSocket = LifeRingSocketOnRoot(Body, LifeRingReelSocketLever);
	NeedleSocket = LifeRingSocketOnRoot(Body, LifeRingReelSocketNeedle);
	auto PlacePart = [](UStaticMeshComponent* Part, const TSoftObjectPtr<UStaticMesh>& Asset, const FTransform& At)
	{
		UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(Asset);
		if (Mesh)
		{
			Part->SetStaticMesh(Mesh);
		}
		Part->SetRelativeTransform(At);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetVisibility(Mesh != nullptr);
	};
	PlacePart(WallMount, WallMountArt, FTransform::Identity);
	PlacePart(Drum, DrumArt, FTransform::Identity);
	PlacePart(CrankMesh, CrankArt, CrankSocket);
	PlacePart(LeverMesh, LeverArt, FTransform(FRotator(LifeRingReelLeverFreeDeg, 0.0f, 0.0f)) * LeverSocket);	// fixed at FREE
	PlacePart(NeedleMesh, NeedleArt, NeedleSocket);
	PlacePart(Plate, PlateArt, LifeRingSocketOnRoot(Body, LifeRingReelSocketNumber));
	if (CrankZone && Body->DoesSocketExist(LifeRingReelSocketUseCrank))
	{
		CrankZone->SetRelativeLocation(LifeRingSocketOnRoot(Body, LifeRingReelSocketUseCrank).GetLocation());
	}
}

void ALifeRingReel::BeginPlay()
{
	using namespace TTMLifeRingLocal;
	ApplyArt();
	if (Rope)
	{
		// Before the components' BeginPlay, so the rope is drawn with its own segment from the start
		Rope->SetHoseMesh(TTMFlightDeckAssets::LoadMeshIfPresent(RopeSegmentArt), 4.0f);
	}
	Super::BeginPlay();
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	if (Rope)
	{
		Rope->SetMaxLengthCm(RopeLengthCm);
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform Hook = GetHookTransform();
	Ring = GetWorld()->SpawnActor<ALifeRing>(RingClass ? *RingClass : ALifeRing::StaticClass(), Hook, Params);
	if (!Ring)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ring] %s could not spawn its ring."), *GetName());
		return;
	}
	Ring->SetReel(this);
	Ring->ServerPark(Hook, TEXT("start"));
	if (Rope)
	{
		Rope->SetTetheredActor(Ring);
	}
}

void ALifeRingReel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && Ring && EndPlayReason == EEndPlayReason::Destroyed)
	{
		Ring->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

FTransform ALifeRingReel::GetHookTransform() const
{
	using namespace TTMLifeRingLocal;
	if (!Board)
	{
		return GetActorTransform();
	}
	// The hook's frame: +X out of the board, +Z up the board (the art's Hook socket, else 14 out and 28 up on the board)
	FTransform HookFrame;
	if (Board->DoesSocketExist(LifeRingBoardSocketHook))
	{
		HookFrame = Board->GetSocketTransform(LifeRingBoardSocketHook, RTS_World);
	}
	else
	{
		const FTransform BoardWorld = Board->GetComponentTransform();
		HookFrame = FTransform(BoardWorld.GetRotation(), BoardWorld.GetLocation() + BoardWorld.GetRotation().RotateVector(FVector(14.0f, 0.0f, 28.0f)));
	}
	const FVector Out = HookFrame.GetRotation().GetForwardVector();
	const FVector Up = HookFrame.GetRotation().GetUpVector();
	// The ring hangs with its +X up the board and its axis (+Z) out of it; its HookPoint (17 above its centre) on the hook
	const FQuat RingRotation = FRotationMatrix::MakeFromXZ(Up, Out).ToQuat();
	float Drop = LifeRingHookPointCm;
	if (const ALifeRing* OwnRing = Ring.Get(); OwnRing && OwnRing->GetRingMesh() && OwnRing->GetRingMesh()->DoesSocketExist(LifeRingSocketHookPoint))
	{
		Drop = static_cast<float>(OwnRing->GetRingMesh()->GetSocketTransform(LifeRingSocketHookPoint, RTS_Component).GetLocation().X);
	}
	return FTransform(RingRotation, HookFrame.GetLocation() - Up * Drop + Out * 10.0f);
}

FVector ALifeRingReel::GetRopeAnchor() const
{
	return Rope ? Rope->GetAnchorWorld() : GetActorLocation();
}

float ALifeRingReel::GetRopeOutCm() const
{
	const ALifeRing* OwnRing = Ring.Get();
	return (OwnRing && Rope && !OwnRing->IsParked()) ? Rope->GetDistanceCm() : 0.0f;
}

FText ALifeRingReel::GetUsePrompt() const
{
	return LOCTEXT("ReelPrompt", "Reel in the life ring");
}

bool ALifeRingReel::CanUse(const APlayerController* User) const
{
	const ACharacter* Character = User ? Cast<ACharacter>(User->GetPawn()) : nullptr;
	const UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	return Ring != nullptr && Move && !Move->IsOutside();
}

bool ALifeRingReel::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!CanUse(User))
	{
		OutRefusal = LOCTEXT("CantReel", "[Ship] You can't reel from here.");
		return false;
	}
	return true;
}

void ALifeRingReel::OnUseStarted(APlayerController* User)
{
	if (!HasAuthority() || !User)
	{
		return;
	}
	Reelers.RemoveAll([User](const TWeakObjectPtr<APlayerController>& Entry) { return !Entry.IsValid() || Entry.Get() == User; });
	Reelers.Add(User);
	ReelerCount = static_cast<uint8>(FMath::Min(Reelers.Num(), 255));
	bLoggedReeling = false;
	ForceNetUpdate();
}

void ALifeRingReel::OnUseStopped(APlayerController* User, bool bCompleted)
{
	if (!HasAuthority())
	{
		return;
	}
	Reelers.RemoveAll([User](const TWeakObjectPtr<APlayerController>& Entry) { return !Entry.IsValid() || Entry.Get() == User; });
	ReelerCount = static_cast<uint8>(FMath::Min(Reelers.Num(), 255));
	ForceNetUpdate();
}

void ALifeRingReel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		ServerTickRope(DeltaSeconds);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		ApplyLook(DeltaSeconds);
	}
}

void ALifeRingReel::ServerTickRope(float DeltaSeconds)
{
	using namespace TTMLifeRingLocal;
	ALifeRing* OwnRing = Ring.Get();
	if (!OwnRing || !Rope)
	{
		return;
	}
	auto SetLength = [this](float Length)
	{
		Length = FMath::Clamp(Length, FMath::Min(MinRopeCm, RopeLengthCm), RopeLengthCm);
		if (FMath::Abs(Length - Rope->GetMaxLengthCm()) >= LifeRingRopeStepCm || (Length == RopeLengthCm && Rope->GetMaxLengthCm() != RopeLengthCm))
		{
			Rope->SetMaxLengthCm(Length);
		}
	};
	if (OwnRing->IsParked())
	{
		SetLength(RopeLengthCm);
		SetReelPhase(ETTMRingReelPhase::Approach, nullptr);
		return;
	}
	const bool bInHands = OwnRing->GetGrabbable() && OwnRing->GetGrabbable()->IsHeld();
	const float Distance = Rope->GetDistanceCm();
	if (IsReeling() && !bInHands)
	{
		const FVector Target = ServerReelTarget(*OwnRing);
		const bool bHome = ReelPhase == ETTMRingReelPhase::Home;
		if (bHome && Distance <= MinRopeCm)
		{
			OwnRing->ServerReelToward(Target, 0.0f);	// all in: stop it here
			SetLength(Distance + RopeReelSlackCm);
			return;
		}
		// The steering pulls (the rope stays a little slack: pulled straight to the reel it would drag the ring and the
		// person through the hull); it slows into each steering point
		const float ToTarget = static_cast<float>(FVector::Dist(Target, OwnRing->GetActorLocation()));
		OwnRing->ServerReelToward(Target, FMath::Min(ReelSpeedCmS, ToTarget * ReelArriveGain));
		SetLength(FMath::Min(RopeLengthCm, Distance + RopeReelSlackCm));
		if (!bLoggedReeling)
		{
			bLoggedReeling = true;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s reels in from %.0f cm%s."), *GetName(), Distance,
				OwnRing->GetHeldPerson() ? *FString::Printf(TEXT(" with %s on the ring"), *GetNameSafe(OwnRing->GetHeldPerson())) : TEXT(""));
		}
		return;
	}
	// Not reeling: in someone's hands or with nobody on it the rope pays out (a throw); with someone on it, it holds
	MouthWaitSince = -1.0;
	if (bInHands || !OwnRing->GetHeldPerson())
	{
		SetLength(RopeLengthCm);
		SetReelPhase(ETTMRingReelPhase::Approach, nullptr);
	}
}

void ALifeRingReel::SetReelPhase(ETTMRingReelPhase NewPhase, const TCHAR* Why)
{
	if (ReelPhase == NewPhase)
	{
		return;
	}
	ReelPhase = NewPhase;
	MouthWaitSince = -1.0;
	if (Why)
	{
		static const TCHAR* const PhaseNames[] = { TEXT("approach"), TEXT("through the door"), TEXT("home") };
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s reel: %s (%s)."), *GetName(), PhaseNames[static_cast<uint8>(NewPhase)], Why);
	}
}

FVector ALifeRingReel::ServerReelTarget(const ALifeRing& OwnRing)
{
	using namespace TTMLifeRingLocal;
	const FVector Anchor = GetRopeAnchor();
	float Depth = 0.0f;
	FVector Hatch, Out;
	const FVector RingAt = OwnRing.GetActorLocation();
	if (!LifeRingDoorDepth(this, RingAt, Depth, Hatch, Out))
	{
		SetReelPhase(ETTMRingReelPhase::Home, TEXT("no rear door"));
		return Anchor;
	}
	const FVector Lateral = (RingAt - Hatch) - Out * Depth;
	const float LateralCm = static_cast<float>(Lateral.Size());

	// Inside the ship: the hold (the airlock room) or the cabin's interior volume
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this);
	const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(this);
	const bool bRingInside = Depth < 0.0f && ((Airlock && Airlock->ContainsPoint(RingAt)) || (Interior && Interior->ContainsPoint(RingAt)));

	// The person on it: inside yet? (Crew are let go of as they cross; a passenger crosses as the rescue)
	const APawn* Person = OwnRing.GetHeldPerson();
	float PersonDepth = -1000.0f;
	float PersonLateralCm = 0.0f;
	if (Person)
	{
		const FVector PersonAt = Person->GetActorLocation();
		PersonDepth = static_cast<float>(FVector::DotProduct(PersonAt - Hatch, Out));
		PersonLateralCm = static_cast<float>(((PersonAt - Hatch) - Out * PersonDepth).Size());
	}
	const bool bPersonInside = !Person || PersonDepth < LifeRingPersonInsideDepthCm;

	if (bRingInside && bPersonInside)
	{
		SetReelPhase(ETTMRingReelPhase::Home, Person ? TEXT("both inside") : TEXT("inside"));
		return Anchor;
	}

	// Someone on the ring outside a shut rear door: the ring holds them against it (say so once, not silently)
	const AHoldDoor* OuterDoor = Airlock ? Airlock->GetOuterDoor() : nullptr;
	const bool bDoorShut = OuterDoor && OuterDoor->IsFullyClosed();
	if (bDoorShut && Person && !bPersonInside)
	{
		if (!bLoggedDoorShut)
		{
			bLoggedDoorShut = true;
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Ring] %s reel: the rear door is shut, so %s is held outside it (%.0f cm out); open the door to bring them in."),
				*GetName(), *GetNameSafe(Person), PersonDepth);
		}
	}
	else
	{
		bLoggedDoorShut = false;
	}
	if (ReelPhase == ETTMRingReelPhase::Home && !bRingInside)
	{
		SetReelPhase(ETTMRingReelPhase::Approach, TEXT("out of the ship again"));
	}

	const FVector ThroughPoint = Hatch - Out * DoorThroughCm;
	if (ReelPhase == ETTMRingReelPhase::Through || ReelPhase == ETTMRingReelPhase::Home)
	{
		// Knocked off the axis outside: back to the approach
		if (Depth > 0.0f && LateralCm > DoorAxisReleaseCm)
		{
			SetReelPhase(ETTMRingReelPhase::Approach, TEXT("off the door's axis"));
		}
		else
		{
			if (ReelPhase == ETTMRingReelPhase::Home)
			{
				SetReelPhase(ETTMRingReelPhase::Through, TEXT("the person is still outside"));
			}
			return ThroughPoint;
		}
	}

	// Approach. Close to the hull and off the axis: straight out first (away from the aft face or along the hull's side),
	// so the line to the axis clears the door frame and the hull
	if (Depth < DoorMouthOutCm * LifeRingBackOffFraction && LateralCm > DoorAxisCaptureCm)
	{
		MouthWaitSince = -1.0;
		return Hatch + Lateral + Out * DoorMouthOutCm;
	}
	// Onto the axis, coming closer along it, no nearer than the mouth
	const FVector AxisPoint = Hatch + Out * FMath::Max(DoorMouthOutCm, Depth - DoorAxisLeadCm);
	const bool bAtMouth = LateralCm <= DoorAxisCaptureCm && Depth <= DoorMouthOutCm + LifeRingMouthDepthToleranceCm;
	if (!bAtMouth)
	{
		MouthWaitSince = -1.0;
		return AxisPoint;
	}
	// At the mouth: in through the door once the person hangs near the axis (or after a short wait)
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (MouthWaitSince < 0.0)
	{
		MouthWaitSince = Now;
	}
	const bool bPersonReady = !Person || PersonLateralCm <= PersonAxisCaptureCm;
	if (bPersonReady || Now - MouthWaitSince >= DoorWaitSeconds)
	{
		SetReelPhase(ETTMRingReelPhase::Through, bPersonReady ? TEXT("lined up at the door") : TEXT("waited at the door"));
		return ThroughPoint;
	}
	return AxisPoint;
}

void ALifeRingReel::ServerResetForMission()
{
	if (!HasAuthority())
	{
		return;
	}
	bDebugReel = false;
	bLoggedReeling = false;
	bLoggedDoorShut = false;
	SetReelPhase(ETTMRingReelPhase::Approach, nullptr);
	if (ALifeRing* OwnRing = Ring.Get(); OwnRing && !OwnRing->IsParked())
	{
		OwnRing->ServerPark(GetHookTransform(), TEXT("mission start"));
	}
	if (Rope && Rope->GetMaxLengthCm() != RopeLengthCm)
	{
		Rope->SetMaxLengthCm(RopeLengthCm);
	}
}

FString ALifeRingReel::DescribeForDebug() const
{
	using namespace TTMLifeRingLocal;
	const ALifeRing* OwnRing = Ring.Get();
	if (!OwnRing)
	{
		return FString::Printf(TEXT("%s: no ring"), *GetName());
	}
	float Depth = 0.0f;
	FVector Hatch, Out;
	float LateralCm = 0.0f;
	if (LifeRingDoorDepth(this, OwnRing->GetActorLocation(), Depth, Hatch, Out))
	{
		LateralCm = static_cast<float>(((OwnRing->GetActorLocation() - Hatch) - Out * Depth).Size());
	}
	static const TCHAR* const PhaseNames[] = { TEXT("approach"), TEXT("through"), TEXT("home") };
	const FVector At = OwnRing->GetActorLocation();
	return FString::Printf(TEXT("%s: ring %s at (%.0f, %.0f, %.0f) depth %.0f off-axis %.0f, %.0f cm/s, on it %s; rope %.0f / %.0f cm; reeling %s (%s)"),
		*GetName(), OwnRing->IsParked() ? TEXT("parked") : TEXT("free"), At.X, At.Y, At.Z, Depth, LateralCm, OwnRing->GetVelocity().Size(),
		OwnRing->GetHeldPerson() ? *GetNameSafe(OwnRing->GetHeldPerson()) : TEXT("nobody"), Rope ? Rope->GetDistanceCm() : 0.0f,
		Rope ? Rope->GetMaxLengthCm() : 0.0f, IsReeling() ? TEXT("yes") : TEXT("no"), PhaseNames[static_cast<uint8>(ReelPhase)]);
}

void ALifeRingReel::ApplyLook(float DeltaSeconds)
{
	using namespace TTMLifeRingLocal;
	const float RopeOut = FMath::Clamp(GetRopeOutCm(), 0.0f, RopeLengthCm);
	ShownRopeOutCm = DeltaSeconds > 0.0f ? FMath::FInterpTo(ShownRopeOutCm, RopeOut, DeltaSeconds, LifeRingReelRopeInterpSpeed) : RopeOut;
	if (IsReeling() && RopeOut > MinRopeCm)
	{
		CrankAngleDeg = FMath::Fmod(CrankAngleDeg + LifeRingReelCrankDegS * DeltaSeconds, 360.0f);
	}
	const float DrumRollDeg = FMath::Fmod(360.0f * ShownRopeOutCm / LifeRingReelRopePerTurnCm, 360.0f);
	if (bArtLook)
	{
		// The tether reel's dial rule with this rope's length
		const float NeedleYawDeg = LifeRingReelNeedleMinYawDeg + LifeRingReelNeedleSpanDeg * (1.0f - ShownRopeOutCm / FMath::Max(RopeLengthCm, 1.0f));
		Drum->SetRelativeRotation(FRotator(0.0f, 0.0f, DrumRollDeg));
		CrankMesh->SetRelativeTransform(FTransform(FRotator(0.0f, 0.0f, CrankAngleDeg)) * CrankSocket);
		NeedleMesh->SetRelativeTransform(FTransform(FRotator(0.0f, NeedleYawDeg, 0.0f)) * NeedleSocket);
		return;
	}
	Drum->SetRelativeRotation(FRotator(90.0f, 0.0f, DrumRollDeg));
	CrankMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, CrankAngleDeg));
}

// =====================================================================================================================
// Test commands (host / server world only): a ring rescue without hands. ttm.Ring.ThrowAt launches the ring from the door
// at an outside person, ttm.Ring.Reel turns the crank, ttm.Ring.Status logs the state.

namespace TTMLifeRingLocal
{
	ALifeRingReel* LifeRingFirstReel(UWorld* World)
	{
		for (TActorIterator<ALifeRingReel> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	bool LifeRingTestHostOnly(UWorld* World, const TCHAR* Command)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Ring] %s runs on the host (server) only."), Command);
			return false;
		}
		return true;
	}

	/** Outside people (crew floating, passengers moved outside); Filter "crew", "pax", a name part, or empty for all. */
	void LifeRingTestOutsidePeople(UWorld* World, const FString& Filter, TArray<APawn*>& OutPeople)
	{
		const bool bAll = Filter.IsEmpty() || Filter.Equals(TEXT("nearest"), ESearchCase::IgnoreCase);
		const bool bCrewOnly = Filter.Equals(TEXT("crew"), ESearchCase::IgnoreCase);
		const bool bPaxOnly = Filter.Equals(TEXT("pax"), ESearchCase::IgnoreCase);
		auto Matches = [&](const APawn* Pawn)
		{
			return bAll || bCrewOnly || bPaxOnly || Pawn->GetName().Contains(Filter)
				|| (Pawn->GetPlayerState() && Pawn->GetPlayerState()->GetPlayerName().Contains(Filter));
		};
		if (!bPaxOnly && World->GetGameState())
		{
			for (const APlayerState* State : World->GetGameState()->PlayerArray)
			{
				APawn* Pawn = State ? State->GetPawn() : nullptr;
				const UToTheMoonCharacterMovementComponent* Move = LifeRingMove(Pawn);
				if (Move && Move->IsOutside() && Matches(Pawn))
				{
					OutPeople.Add(Pawn);
				}
			}
		}
		if (!bCrewOnly)
		{
			if (const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(World))
			{
				TArray<APawn*> Passengers;
				Pull->GetOutsidePassengers(Passengers);
				for (APawn* Passenger : Passengers)
				{
					if (Passenger && Matches(Passenger))
					{
						OutPeople.Add(Passenger);
					}
				}
			}
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GTTMLifeRingThrowAtCmd(
		TEXT("ttm.Ring.ThrowAt"),
		TEXT("Stage 11: launch the life ring from just outside the rear door at an outside person [nearest|crew|pax|name] [cm/s, default 250] (host)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!LifeRingTestHostOnly(World, TEXT("ttm.Ring.ThrowAt")))
			{
				return;
			}
			ALifeRingReel* Reel = LifeRingFirstReel(World);
			ALifeRing* Ring = Reel ? Reel->GetRing() : nullptr;
			float Depth = 0.0f;
			FVector Hatch, Out;
			if (!Ring || !LifeRingDoorDepth(World, Ring->GetActorLocation(), Depth, Hatch, Out))
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[Ring] ThrowAt: no life ring reel or no rear door."));
				return;
			}
			const FString Filter = Args.Num() > 0 && !Args[0].IsNumeric() ? Args[0] : FString();
			float Speed = 250.0f;
			for (const FString& Arg : Args)
			{
				if (Arg.IsNumeric())
				{
					Speed = FMath::Clamp(FCString::Atof(*Arg), 50.0f, 1500.0f);
				}
			}
			TArray<APawn*> People;
			LifeRingTestOutsidePeople(World, Filter, People);
			const FVector From = Hatch + Out * LifeRingTestLaunchOutCm;
			APawn* Target = nullptr;
			for (APawn* Person : People)
			{
				if (!Target || FVector::DistSquared(Person->GetActorLocation(), From) < FVector::DistSquared(Target->GetActorLocation(), From))
				{
					Target = Person;
				}
			}
			if (!Target)
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[Ring] ThrowAt: nobody outside matches \"%s\"."), *Filter);
				return;
			}
			// Aim where they will be (their drift over the flight time)
			const FVector TargetAt = Target->GetActorLocation();
			const float FlightSeconds = static_cast<float>(FVector::Dist(TargetAt, From)) / Speed;
			const FVector Aim = TargetAt + Target->GetVelocity() * FlightSeconds;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] ThrowAt %s, %.0f cm away, %.0f cm/s (about %.1f s)."), *GetNameSafe(Target),
				FVector::Dist(TargetAt, From), Speed, FlightSeconds);
			Ring->ServerDebugLaunch(From, (Aim - From).GetSafeNormal() * Speed);
		}));

	FAutoConsoleCommandWithWorldAndArgs GTTMLifeRingReelCmd(
		TEXT("ttm.Ring.Reel"),
		TEXT("Stage 11: turn the life ring reel's crank as if someone held it [on|off, default on] (host)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!LifeRingTestHostOnly(World, TEXT("ttm.Ring.Reel")))
			{
				return;
			}
			ALifeRingReel* Reel = LifeRingFirstReel(World);
			if (!Reel)
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[Ring] Reel: no life ring reel."));
				return;
			}
			const bool bOn = Args.Num() == 0 || !Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase);
			Reel->SetDebugReel(bOn);
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] Test crank %s. %s"), bOn ? TEXT("on") : TEXT("off"), *Reel->DescribeForDebug());
		}));

	FAutoConsoleCommandWithWorldAndArgs GTTMLifeRingStatusCmd(
		TEXT("ttm.Ring.Status"),
		TEXT("Stage 11: log the life ring and reel state (host)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!LifeRingTestHostOnly(World, TEXT("ttm.Ring.Status")))
			{
				return;
			}
			for (TActorIterator<ALifeRingReel> It(World); It; ++It)
			{
				UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] Status: %s"), *It->DescribeForDebug());
			}
		}));
}

#undef LOCTEXT_NAMESPACE
