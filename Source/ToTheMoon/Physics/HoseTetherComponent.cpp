// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/HoseTetherComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoCrate.h"
#include "Physics/CargoPhysicsLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "CollisionQueryParams.h"

namespace HoseTetherLocal
{
	/** Default hose segment (Art/FirstPlayable kit): 1 m along +X, pivot at the start, 11 cm thick. */
	const TCHAR* const HoseTetherDefaultMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Fuel_HoseSegment.SM_Fuel_HoseSegment");

	/** Drawn hose: the floor is looked for this far above the higher end and this far below the sag (cm). */
	constexpr float HoseTetherFloorTraceUpCm = 50.f;
	constexpr float HoseTetherFloorTraceDownCm = 400.f;

	/** Drawn hose: floor sample points along the hose (fractions of the way from the anchor). */
	constexpr float HoseTetherFloorSamples[] = { 0.25f, 0.5f, 0.75f };

	/** The drawn hose never uses segments longer than this (cm): more segments for a long hose (the 12 m depot hose draws
	 *  its 20 at 60 cm; at 18 m it draws 30). Shorter hoses keep their own NumHoseSegments. */
	constexpr float HoseTetherSegmentMaxCm = 60.f;

	int32 HoseTetherSegmentsFor(int32 NumSegments, float LengthCm)
	{
		const int32 ForLength = FMath::CeilToInt(FMath::Max(LengthCm, 1.f) / HoseTetherSegmentMaxCm);
		return FMath::Clamp(FMath::Max(NumSegments, ForLength), 2, 64);
	}
}

// ---------------------------------------------------------------------------------------------------------------------

UHoseTetherComponent::UHoseTetherComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After physics: the pull reads this step's velocity (the change is integrated next step, same as a pre-physics
	// tick), and the drawn hose ends exactly where the prop is this frame, also on the holder's own predicted copy
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultHoseMesh(HoseTetherLocal::HoseTetherDefaultMeshPath);
	if (DefaultHoseMesh.Succeeded())
	{
		HoseMesh = DefaultHoseMesh.Object;
	}
}

void UHoseTetherComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UHoseTetherComponent, TetheredActor);
	DOREPLIFETIME(UHoseTetherComponent, MaxLengthCm);
}

void UHoseTetherComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsureHoseMesh();
	BindTetheredActor();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Hose] %s: %s"), *GetNameSafe(GetOwner()), *DescribeState());
}

void UHoseTetherComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindTetheredActor();
	if (HoseInstances)
	{
		HoseInstances->DestroyComponent();
		HoseInstances = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Setup

void UHoseTetherComponent::SetTetheredActor(AActor* InActor)
{
	if (TetheredActor == InActor)
	{
		return;
	}
	UnbindTetheredActor();
	TetheredActor = InActor;
	bWarnedOvershoot = false;
	if (HasBegunPlay())
	{
		BindTetheredActor();
	}
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Hose] %s: %s"), *GetNameSafe(GetOwner()), *DescribeState());
}

void UHoseTetherComponent::SetMaxLengthCm(float InLengthCm)
{
	MaxLengthCm = FMath::Max(InLengthCm, 50.f);
	bWarnedOvershoot = false;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

bool UHoseTetherComponent::SetHoseLengthAtRest(float InLengthCm)
{
	const float Wanted = FMath::Max(InLengthCm, 50.f);
	if (FMath::IsNearlyEqual(Wanted, MaxLengthCm, 0.5f))
	{
		return true;
	}
	if (Wanted < MaxLengthCm)
	{
		const UGrabbableComponent* Grabbable = BoundGrabbable.Get();
		const bool bHeld = Grabbable && Grabbable->IsHeld();
		if (bHeld || (TetheredActor && GetDistanceCm() > Wanted - TautSlackCm))
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Hose] %s: stays %.0f cm (not shortened to %.0f: %s)"), *GetNameSafe(GetOwner()), MaxLengthCm, Wanted,
				bHeld ? TEXT("held") : *FString::Printf(TEXT("its end is %.0f cm out"), GetDistanceCm()));
			return false;
		}
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Hose] %s: length %.0f -> %.0f cm (%d drawn segments)"), *GetNameSafe(GetOwner()), MaxLengthCm, Wanted,
		HoseTetherLocal::HoseTetherSegmentsFor(NumHoseSegments, Wanted));
	SetMaxLengthCm(Wanted);
	return true;
}

void UHoseTetherComponent::SetHoseAttachPoint(FName SocketName, FVector LocalOffset)
{
	HoseSocketName = SocketName;
	HoseLocalOffset = LocalOffset;
}

void UHoseTetherComponent::ApplyFeel(const FHoseTetherFeel& Feel)
{
	SetHoseAttachPoint(Feel.SocketName, Feel.LocalOffset);
	PullBackGain = FMath::Max(Feel.PullBackGain, 0.f);
	MaxPullBackSpeedCmS = FMath::Max(Feel.MaxPullBackSpeedCmS, 0.f);
	CatchBounce = FMath::Clamp(Feel.CatchBounce, 0.f, 1.f);
	SnapBackSpeedCmS = FMath::Max(Feel.SnapBackSpeedCmS, 0.f);
	SnapBackUpSpeedCmS = FMath::Max(Feel.SnapBackUpSpeedCmS, 0.f);
	TautSlackCm = FMath::Max(Feel.TautSlackCm, 0.f);
	HeldSlackCm = FMath::Max(Feel.HeldSlackCm, 0.f);
	TautSlipDistanceCm = FMath::Max(Feel.TautSlipDistanceCm, 10.f);
	HoseThicknessCm = FMath::Max(Feel.ThicknessCm, 0.1f);
	NumHoseSegments = FMath::Clamp(Feel.NumSegments, 2, 64);
	HoseFloorClearanceCm = FMath::Max(Feel.FloorClearanceCm, 0.f);
}

void UHoseTetherComponent::SetHoseMesh(UStaticMesh* InMesh, float InMeshThicknessCm)
{
	if (!InMesh)
	{
		return;
	}
	HoseMesh = InMesh;
	HoseMeshAxis = EHoseMeshAxis::X;
	bHoseMeshPivotAtStart = true;
	HoseMeshLengthCm = 100.f;
	HoseMeshThicknessCm = FMath::Max(InMeshThicknessCm, 0.1f);
	if (HoseInstances)
	{
		HoseInstances->SetStaticMesh(InMesh);
	}
}

FHoseTetherFeel FHoseTetherFeel::WelderCable()
{
	FHoseTetherFeel Feel;
	Feel.SocketName = TEXT("CablePoint");
	// Placeholder welder: the engine cylinder (100 cm along +Z, pivot centred) scaled to 45 cm, tip +Z: its back end
	Feel.LocalOffset = FVector(0.f, 0.f, -50.f);
	Feel.PullBackGain = 12.f;
	Feel.MaxPullBackSpeedCmS = 350.f;
	Feel.CatchBounce = 0.35f;		// a cord rebounds more than a fuel hose
	Feel.SnapBackSpeedCmS = 320.f;	// yanked out of your hands, it swings back toward the locker
	Feel.SnapBackUpSpeedCmS = 140.f;
	Feel.TautSlackCm = 25.f;
	Feel.HeldSlackCm = 5.f;
	Feel.TautSlipDistanceCm = 45.f;	// out of your hands sooner than the nozzle (60): "always a little too short"
	Feel.ThicknessCm = 3.f;			// r 1.4 in the brief, a hair thicker so it reads on the carpet
	Feel.NumSegments = 24;
	Feel.FloorClearanceCm = 1.5f;
	return Feel;
}

void UHoseTetherComponent::OnRep_TetheredActor()
{
	UnbindTetheredActor();
	BindTetheredActor();
}

void UHoseTetherComponent::BindTetheredActor()
{
	AActor* Actor = TetheredActor;
	if (!Actor || BoundActor.Get() == Actor)
	{
		return;
	}
	BoundActor = Actor;
	if (UGrabbableComponent* Grabbable = Actor->FindComponentByClass<UGrabbableComponent>())
	{
		// Every machine: the hold that runs here (server, or the owning client's prediction) keeps inside the hose
		Grabbable->SetHoldTether(this);
		Grabbable->OnHoldersChanged.AddUniqueDynamic(this, &UHoseTetherComponent::OnTetheredHoldersChanged);
		BoundGrabbable = Grabbable;
		LastHolderCount = Grabbable->GetNumHolders();
	}
	else
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Hose] %s: %s has no UGrabbableComponent; its hold cannot be kept inside the hose"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Actor));
	}
}

void UHoseTetherComponent::UnbindTetheredActor()
{
	if (UGrabbableComponent* Grabbable = BoundGrabbable.Get())
	{
		if (Grabbable->GetHoldTether() == this)
		{
			Grabbable->SetHoldTether(nullptr);
		}
		Grabbable->OnHoldersChanged.RemoveDynamic(this, &UHoseTetherComponent::OnTetheredHoldersChanged);
	}
	BoundGrabbable.Reset();
	BoundActor.Reset();
	LastHolderCount = 0;
	bPendingSnapBack = false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries

UPrimitiveComponent* UHoseTetherComponent::GetTetheredBody() const
{
	return TetheredActor ? Cast<UPrimitiveComponent>(TetheredActor->GetRootComponent()) : nullptr;
}

FVector UHoseTetherComponent::GetHoseEndWorld() const
{
	if (const UPrimitiveComponent* Body = GetTetheredBody())
	{
		if (!HoseSocketName.IsNone() && Body->DoesSocketExist(HoseSocketName))
		{
			return Body->GetSocketLocation(HoseSocketName);
		}
		if (!HoseSocketFallbackName.IsNone() && Body->DoesSocketExist(HoseSocketFallbackName))
		{
			return Body->GetSocketLocation(HoseSocketFallbackName);
		}
		return Body->GetComponentTransform().TransformPosition(HoseLocalOffset);
	}
	return TetheredActor ? TetheredActor->GetActorLocation() : GetAnchorWorld();
}

float UHoseTetherComponent::GetDistanceCm() const
{
	return TetheredActor ? FVector::Dist(GetAnchorWorld(), GetHoseEndWorld()) : 0.f;
}

FString UHoseTetherComponent::DescribeState() const
{
	if (!TetheredActor)
	{
		return FString::Printf(TEXT("%s: no prop, length %.0f cm"), *GetName(), MaxLengthCm);
	}
	const UPrimitiveComponent* Body = GetTetheredBody();
	const UGrabbableComponent* Grabbable = BoundGrabbable.Get();
	const float Distance = GetDistanceCm();
	return FString::Printf(TEXT("%s -> %s: length %.0f cm, distance %.0f (slack %.0f)%s, %s, held by %d, aim %s"),
		*GetName(), *GetNameSafe(TetheredActor), MaxLengthCm, Distance, MaxLengthCm - Distance,
		IsTaut() ? TEXT(" TAUT") : TEXT(""),
		(Body && Body->IsSimulatingPhysics()) ? TEXT("loose") : TEXT("locked"),
		Grabbable ? Grabbable->GetNumHolders() : 0,
		(Grabbable && Grabbable->IsAimAlongView()) ? TEXT("on") : TEXT("off"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Held prop: keep the hold inside the hose (every machine that runs the hold)

bool UHoseTetherComponent::ConstrainHoldTarget(FVector& InOutTarget, const FVector& HandleLocalPoint) const
{
	const UPrimitiveComponent* Body = GetTetheredBody();
	if (!Body || MaxLengthCm <= 0.f)
	{
		return false;
	}

	// Where the hose end would be with the held point at the target (the prop's current turn)
	const FVector HandleNow = Body->GetComponentTransform().TransformPosition(HandleLocalPoint);
	const FVector HoseOffset = GetHoseEndWorld() - HandleNow;
	const FVector Anchor = GetAnchorWorld();
	const FVector HoseTarget = InOutTarget + HoseOffset;
	const float Reach = FMath::Max(MaxLengthCm - HeldSlackCm, 1.f);
	const FVector FromAnchor = HoseTarget - Anchor;
	if (FromAnchor.SizeSquared() <= FMath::Square(Reach))
	{
		return false;
	}
	InOutTarget = Anchor + FromAnchor.GetSafeNormal() * Reach - HoseOffset;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: the length rule

void UHoseTetherComponent::OnTetheredHoldersChanged(UGrabbableComponent* Grabbable)
{
	if (!Grabbable)
	{
		return;
	}
	const int32 Holders = Grabbable->GetNumHolders();
	const bool bAuthority = TetheredActor && TetheredActor->HasAuthority();
	if (bAuthority && Holders == 0 && LastHolderCount > 0)
	{
		// Checked next tick: a lock or a seat (SetSecured, ResetToTransform) also takes it out of the hands, and those
		// zero its speed and stop its simulation right after this callback
		bPendingSnapBack = true;
	}
	LastHolderCount = Holders;
}

void UHoseTetherComponent::ApplyPull(float DeltaTime)
{
	UPrimitiveComponent* Body = GetTetheredBody();
	if (!Body || !Body->IsSimulatingPhysics())
	{
		bPendingSnapBack = false;
		return;
	}
	const UGrabbableComponent* Grabbable = BoundGrabbable.Get();
	const FVector Anchor = GetAnchorWorld();
	const FVector HoseEnd = GetHoseEndWorld();

	// Let go at the end of the hose: the hose tugs it back toward the pump
	if (bPendingSnapBack)
	{
		bPendingSnapBack = false;
		const bool bHeld = Grabbable && Grabbable->IsHeld();
		if (!bHeld && GetSlackCm() <= TautSlackCm)
		{
			const FVector Back = (Anchor - HoseEnd).GetSafeNormal2D();
			const FVector Tug = Back * SnapBackSpeedCmS + FVector::UpVector * SnapBackUpSpeedCmS;
			if (ACargoCrate* Crate = Cast<ACargoCrate>(TetheredActor))
			{
				Crate->Kick(Tug);
			}
			else
			{
				Body->WakeAllRigidBodies();
				Body->AddImpulse(Tug, NAME_None, true);
			}
			UE_LOG(LogCargoPhysics, Log, TEXT("[Hose] %s: %s let go at the end of the hose (slack %.0f cm); tugged back at %.0f cm/s"),
				*GetNameSafe(GetOwner()), *GetNameSafe(TetheredActor), GetSlackCm(), Tug.Size());
			OnTautRelease.Broadcast(this);
		}
	}

	const FVector FromAnchor = HoseEnd - Anchor;
	const float Distance = FromAnchor.Size();
	const float Overshoot = Distance - MaxLengthCm;
	if (Overshoot <= 0.f)
	{
		bWarnedOvershoot = false;
		return;
	}
	if (Overshoot > MaxOvershootCm)
	{
		// Not a hose pulling: a teleport or a reset elsewhere. Yanking it back across the berth would be a launcher.
		if (!bWarnedOvershoot)
		{
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Hose] %s: %s is %.0f cm past the end of the hose (more than %.0f): not pulled; reset it"),
				*GetNameSafe(GetOwner()), *GetNameSafe(TetheredActor), Overshoot, MaxOvershootCm);
			bWarnedOvershoot = true;
		}
		return;
	}

	// Velocity level (stable at any frame rate): take the outward speed away and pull back by the overshoot. A prop flying
	// out is caught and bounces back a little (CatchBounce). Applied at the centre of mass (no spin from the hose).
	const FVector Out = FromAnchor / Distance;
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const float OutSpeed = FVector::DotProduct(Velocity, Out);
	float WantedOutSpeed = -FMath::Min(Overshoot * PullBackGain, MaxPullBackSpeedCmS);
	if (OutSpeed > 0.f)
	{
		WantedOutSpeed = FMath::Min(WantedOutSpeed, -CatchBounce * OutSpeed);
	}
	if (OutSpeed > WantedOutSpeed)
	{
		Body->WakeAllRigidBodies();
		Body->SetPhysicsLinearVelocity(Velocity + Out * (WantedOutSpeed - OutSpeed));
		UE_LOG(LogCargoPhysics, VeryVerbose, TEXT("[Hose] %s: %s %.0f cm past the end, out speed %.0f -> %.0f cm/s"),
			*GetNameSafe(GetOwner()), *GetNameSafe(TetheredActor), Overshoot, OutSpeed, WantedOutSpeed);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UHoseTetherComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// A replicated prop pointer can arrive before the prop has begun play here: bind when both are ready
	if (TetheredActor && BoundActor.Get() != TetheredActor)
	{
		BindTetheredActor();
	}

	if (TetheredActor && TetheredActor->HasAuthority())
	{
		ApplyPull(DeltaTime);
	}
	UpdateHoseMesh();
}

// ---------------------------------------------------------------------------------------------------------------------
// The drawn hose (every machine, cosmetic)

void UHoseTetherComponent::EnsureHoseMesh()
{
	if (HoseInstances || !bDrawHose || !HoseMesh || !GetOwner() || IsRunningDedicatedServer())
	{
		return;
	}
	// Local to each machine and never seen by replication: transient, not replicated, and NOT attached to this (replicated)
	// component, whose AttachChildren list replicates and would hand the cable to the net GUID cache ("NOT Supported").
	UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(GetOwner(),
		MakeUniqueObjectName(GetOwner(), UInstancedStaticMeshComponent::StaticClass(), TEXT("HoseCable")), RF_Transient);
	Instances->SetIsReplicated(false);
	Instances->SetStaticMesh(HoseMesh);
	if (HoseMaterial)
	{
		Instances->SetMaterial(0, HoseMaterial);
	}
	// Cosmetic only: no collision, no navigation, no overlaps. It never pushes, blocks or trips anything.
	Instances->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCanEverAffectNavigation(false);
	Instances->SetGenerateOverlapEvents(false);
	Instances->SetMobility(EComponentMobility::Movable);
	// Instances are placed in world space; the component itself sits unattached at the world origin (hiding the actor
	// still hides it)
	Instances->SetUsingAbsoluteLocation(true);
	Instances->SetUsingAbsoluteRotation(true);
	Instances->SetUsingAbsoluteScale(true);
	Instances->SetRelativeTransform(FTransform::Identity);
	Instances->RegisterComponent();

	HoseInstanceTransforms.Init(FTransform(FQuat::Identity, GetAnchorWorld(), FVector(KINDA_SMALL_NUMBER)),
		HoseTetherLocal::HoseTetherSegmentsFor(NumHoseSegments, MaxLengthCm));
	Instances->AddInstances(HoseInstanceTransforms, false, true, false);
	HoseInstances = Instances;
}

float UHoseTetherComponent::TraceFloorZ(const FVector& Top, float BottomZ) const
{
	using namespace HoseTetherLocal;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return -UE_BIG_NUMBER;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HoseTetherFloorTrace), false, GetOwner());
	if (TetheredActor)
	{
		Params.AddIgnoredActor(TetheredActor);
	}
	FHitResult Hit;
	const FVector Start = Top + FVector(0.f, 0.f, HoseTetherFloorTraceUpCm);
	const FVector End(Top.X, Top.Y, FMath::Min(static_cast<double>(BottomZ), Top.Z) - HoseTetherFloorTraceDownCm);
	if (World->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return -UE_BIG_NUMBER;
}

void UHoseTetherComponent::UpdateHoseMesh()
{
	using namespace HoseTetherLocal;
	if (!HoseInstances || (GetOwner() && GetOwner()->IsHidden()))
	{
		// Hidden with its station (the depot before the clamp): nothing to draw or trace
		return;
	}
	if (!TetheredActor || !bDrawHose)
	{
		HoseInstances->SetVisibility(false);
		return;
	}
	HoseInstances->SetVisibility(true);

	// The length changed (the replicated MaxLengthCm, R3 Long-Reach): as many segments as the new length needs
	const int32 WantedSegments = HoseTetherSegmentsFor(NumHoseSegments, MaxLengthCm);
	if (WantedSegments != HoseInstanceTransforms.Num())
	{
		HoseInstances->ClearInstances();
		HoseInstanceTransforms.Init(FTransform(FQuat::Identity, GetAnchorWorld(), FVector(KINDA_SMALL_NUMBER)), WantedSegments);
		HoseInstances->AddInstances(HoseInstanceTransforms, false, true, false);
	}

	const FVector Anchor = GetAnchorWorld();
	const FVector HoseEnd = GetHoseEndWorld();
	const FVector Chord = HoseEnd - Anchor;
	const float Distance = Chord.Size();

	// Sag of a parabola whose arc is the hose length: arc ~ chord + 8 sag^2 / (3 chord), so sag = sqrt(3 chord slack / 8).
	// Capped at half the length (hanging straight down when the ends meet).
	const float Slack = FMath::Max(MaxLengthCm - Distance, 0.f);
	const float Sag = FMath::Min(FMath::Sqrt(3.f * FMath::Max(Distance, 1.f) * Slack / 8.f), 0.5f * MaxLengthCm);

	// The hose lies on the floor rather than through it: a few cheap traces under the sag. Each goes down from the straight
	// line between the ends, not from the sagged point: a slack 12 m hose sags up to 6 m, and a trace starting under the
	// berth deck missed it (the depot hose hung 2.6 m below the deck, out of sight, on both machines).
	float FloorZ[UE_ARRAY_COUNT(HoseTetherFloorSamples)];
	const bool bTraceFloor = Sag > HoseFloorClearanceCm;
	for (int32 Sample = 0; Sample < UE_ARRAY_COUNT(HoseTetherFloorSamples); ++Sample)
	{
		const float T = HoseTetherFloorSamples[Sample];
		const FVector OnChord = Anchor + Chord * T;
		FloorZ[Sample] = bTraceFloor ? TraceFloorZ(OnChord, static_cast<float>(OnChord.Z) - 4.f * Sag * T * (1.f - T)) : -UE_BIG_NUMBER;
	}
	auto FloorAt = [&FloorZ](float T)
	{
		// Nearest sample's floor (the berth is flat; this only stops the drawn hose sinking through it)
		int32 Best = 0;
		for (int32 Sample = 1; Sample < UE_ARRAY_COUNT(HoseTetherFloorSamples); ++Sample)
		{
			if (FMath::Abs(HoseTetherFloorSamples[Sample] - T) < FMath::Abs(HoseTetherFloorSamples[Best] - T))
			{
				Best = Sample;
			}
		}
		return FloorZ[Best];
	};

	const int32 Segments = HoseInstanceTransforms.Num();
	const float MinZOffset = HoseFloorClearanceCm + 0.5f * HoseThicknessCm;
	auto PointAt = [&](int32 Index)
	{
		const float T = static_cast<float>(Index) / Segments;
		FVector Point = Anchor + Chord * T - FVector(0.f, 0.f, 4.f * Sag * T * (1.f - T));
		if (Index > 0 && Index < Segments)
		{
			Point.Z = FMath::Max(Point.Z, FloorAt(T) + MinZOffset);
		}
		return Point;
	};

	const float Thickness = HoseThicknessCm / FMath::Max(HoseMeshThicknessCm, 0.1f);
	FVector Start = PointAt(0);
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const FVector End = PointAt(Index + 1);
		const FVector Along = End - Start;
		const float Length = Along.Size();
		const FVector Direction = Length > KINDA_SMALL_NUMBER ? Along / Length : FVector::DownVector;
		const float Stretch = FMath::Max(Length, 0.01f) / FMath::Max(HoseMeshLengthCm, 1.f);
		FQuat Rotation;
		FVector Scale;
		if (HoseMeshAxis == EHoseMeshAxis::Z)
		{
			Rotation = FRotationMatrix::MakeFromZ(Direction).ToQuat();
			Scale = FVector(Thickness, Thickness, Stretch);
		}
		else
		{
			Rotation = FRotationMatrix::MakeFromX(Direction).ToQuat();
			Scale = FVector(Stretch, Thickness, Thickness);
		}
		const FVector Location = bHoseMeshPivotAtStart ? Start : 0.5f * (Start + End);
		HoseInstanceTransforms[Index] = FTransform(Rotation, Location, Scale);
		Start = End;
	}
	HoseInstances->BatchUpdateInstancesTransforms(0, HoseInstanceTransforms, true, true, true);
}

// ---------------------------------------------------------------------------------------------------------------------

AHoseTetherAnchor::AHoseTetherAnchor()
{
	Tether = CreateDefaultSubobject<UHoseTetherComponent>(TEXT("Tether"));
	RootComponent = Tether;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);
}
