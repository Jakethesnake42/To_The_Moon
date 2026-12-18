// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/LifeRing.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/HoseTetherComponent.h"
#include "Physics/PeoplePullComponent.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaTetherComponent.h"
#include "Flight/FlightDeckAssets.h"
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
	const bool bGravity = !bParked && !bOutside;
	if (bZoneApplied && bOutside == bZoneOutside && RingMesh->IsGravityEnabled() == bGravity)
	{
		return;
	}
	bZoneApplied = true;
	bZoneOutside = bOutside;
	RingMesh->SetEnableGravity(bGravity);
	RingMesh->SetLinearDamping(bParked ? LifeRingParkedDamping : (bOutside ? OutsideLinearDamping : InsideLinearDamping));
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
		ForceNetUpdate();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s catches the life ring."), *GetNameSafe(Pawn));
		return;
	}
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
	if (const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this); Pull && !Person->IsPlayerControlled())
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
	Rope->SetRelativeLocation(FVector(12.0f, 0.0f, -20.0f));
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
		return;
	}
	Body->SetStaticMesh(BodyMesh);
	Body->SetRelativeTransform(FTransform::Identity);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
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
		return;
	}
	const bool bInHands = OwnRing->GetGrabbable() && OwnRing->GetGrabbable()->IsHeld();
	const float Distance = Rope->GetDistanceCm();
	if (IsReeling() && !bInHands)
	{
		if (Distance <= MinRopeCm)
		{
			return;	// all in
		}
		// Outside: along the rear door's axis (so it comes in through the door, not against the hull beside it); then to us
		FVector Target = GetRopeAnchor();
		float Depth = 0.0f;
		FVector Hatch, Out;
		if (LifeRingDoorDepth(this, OwnRing->GetActorLocation(), Depth, Hatch, Out) && Depth > 0.0f)
		{
			Target = Hatch + Out * (Depth - DoorAxisLeadCm);
		}
		OwnRing->ServerReelToward(Target, ReelSpeedCmS);
		SetLength(FMath::Min(Rope->GetMaxLengthCm(), Distance + 20.0f) - ReelSpeedCmS * DeltaSeconds);
		if (!bLoggedReeling)
		{
			bLoggedReeling = true;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ring] %s reels in from %.0f cm%s."), *GetName(), Distance,
				OwnRing->GetHeldPerson() ? *FString::Printf(TEXT(" with %s on the ring"), *GetNameSafe(OwnRing->GetHeldPerson())) : TEXT(""));
		}
		return;
	}
	// Not reeling: in someone's hands or with nobody on it the rope pays out (a throw); with someone on it, it holds
	if (bInHands || !OwnRing->GetHeldPerson())
	{
		SetLength(RopeLengthCm);
	}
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

#undef LOCTEXT_NAMESPACE
