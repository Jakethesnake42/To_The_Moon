// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/ShipInteriorVolume.h"
#include "Physics/CargoCrate.h"
#include "Cargo/HoldVolume.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/ShipRumbleCameraShake.h"
#include "Flight/ShipNavComponent.h"
#include "EVA/EvaGameplayAccess.h"
#include "Passengers/InFlightEventComponent.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "CollisionQueryParams.h"

namespace ShipInteriorVolumeLocal
{
	/** Every placed volume (any world: PIE runs the server and clients side by side). */
	TArray<TWeakObjectPtr<AShipInteriorVolume>> GShipInteriorVolumeRegistry;

	/** Server: the body list is refreshed this often while shake or draft runs (s). */
	constexpr double ShipVolumeBodyRefreshSeconds = 0.1;

	/** Friction of a body's own physical material (0.7 if none), like the drag code. */
	float ShipVolumeBodyFriction(const UPrimitiveComponent* Body)
	{
		const FBodyInstance* BodyInstance = Body ? Body->GetBodyInstance() : nullptr;
		const UPhysicalMaterial* Material = BodyInstance ? BodyInstance->GetSimplePhysicalMaterial() : nullptr;
		return Material ? FMath::Clamp(Material->Friction, 0.f, 2.f) : 0.7f;
	}

	/** F2: the nav's felt push counts as zero when no step fed it for this long (s). */
	constexpr double ShipVolumeNavFeltStaleSeconds = 0.25;

	/** F2: scripted roll body list refresh (s). */
	constexpr double ShipVolumeRollRefreshSeconds = 0.25;

	/** F2: 0 at CalmG, 1 at FullSlideG (smooth). */
	float ShipVolumeNavSlideFactor(float FeltG, const FShipFeltMotionTuning& Tuning)
	{
		return FMath::SmoothStep(Tuning.CalmG, FMath::Max(Tuning.FullSlideG, Tuning.CalmG + 0.01f), FeltG);
	}

	/** Share of the top speed over which a push fades out (0.3 = full push up to 70 % of the cap, none at the cap). */
	constexpr float ShipVolumeSpeedTaperBand = 0.3f;

	/** 1 well below MaxSpeed, fading to 0 at MaxSpeed (speed along the push). MaxSpeed <= 0 = no limit. */
	float ShipVolumeSpeedTaper(float SpeedAlong, float MaxSpeed)
	{
		if (MaxSpeed <= 0.f)
		{
			return 1.f;
		}
		return FMath::Clamp((MaxSpeed - SpeedAlong) / (ShipVolumeSpeedTaperBand * MaxSpeed), 0.f, 1.f);
	}

	/** Jettison steering (flat): aim at the hold's open lane LookAheadCm ahead of the body, the lane running inward from
	 *  the doorway, LaneOffsetCm sideways along Outward x Up. Past the door plane: straight out. */
	FVector ShipVolumeJettisonDirection(const FVector& Centre, const FVector& Doorway, const FVector& Outward, float LaneOffsetCm,
		float LookAheadCm)
	{
		const FVector Out2D = FVector(Outward.X, Outward.Y, 0.0).GetSafeNormal();
		if (Out2D.IsNearlyZero())
		{
			return Outward;
		}
		const double Inside = FVector::DotProduct(Doorway - Centre, Out2D);
		if (Inside <= 0.0)
		{
			return Out2D;
		}
		const FVector Lateral = FVector::CrossProduct(Out2D, FVector::UpVector).GetSafeNormal();
		const FVector Target = Doorway + Lateral * LaneOffsetCm - Out2D * FMath::Max(Inside - static_cast<double>(LookAheadCm), 0.0);
		const FVector Flat(Target.X - Centre.X, Target.Y - Centre.Y, 0.0);
		const FVector Direction = Flat.GetSafeNormal();
		return Direction.IsNearlyZero() ? Out2D : Direction;
	}

	/** Jettison steering: how far ahead a body looks for something it can't push (cm), and the turns it tries (deg). */
	constexpr float ShipVolumeJettisonProbeCm = 50.f;
	constexpr float ShipVolumeJettisonTurnsDeg[] = { 40.f, 75.f };

	/** True if a sweep of Body's lower box along Direction hits something that will not move: the hull, the rack, a
	 *  strapped crate (not the floor, not other loose bodies). OutHitSide: which side of Lateral the first such hit is. */
	bool ShipVolumeJettisonBlocked(const UWorld* World, const UPrimitiveComponent* Body, const FVector& Direction,
		const FVector& Lateral, float& OutHitSide)
	{
		const FVector Extent = Body->Bounds.BoxExtent;
		// Lifted off the floor and a little narrower than the body, so resting contacts don't count
		const FVector Half(Extent.X * 0.9, Extent.Y * 0.9, Extent.Z * 0.5);
		const FVector Start = Body->Bounds.Origin + FVector(0.0, 0.0, Extent.Z * 0.3);
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeJettisonProbe), false, Body->GetOwner());
		TArray<FHitResult> Hits;
		World->SweepMultiByObjectType(Hits, Start, Start + Direction * ShipVolumeJettisonProbeCm, FQuat::Identity, Objects,
			FCollisionShape::MakeBox(Half), Params);
		for (const FHitResult& Hit : Hits)
		{
			const UPrimitiveComponent* Other = Hit.GetComponent();
			if (!Other || Other->IsSimulatingPhysics() || Hit.ImpactNormal.Z > 0.7 || Hit.ImpactNormal.Z < -0.7
				|| !CollisionEnabledHasPhysics(Other->GetCollisionEnabled())
				|| Other->GetCollisionResponseToChannel(Body->GetCollisionObjectType()) != ECR_Block)
			{
				continue;	// another loose body (it moves too), the floor or the ceiling, or nothing that stops it (the pawn wall)
			}
			OutHitSide = FVector::DotProduct(Hit.ImpactPoint - Body->Bounds.Origin, Lateral) >= 0.0 ? 1.f : -1.f;
			return true;
		}
		return false;
	}

	/** Jettison steering: Desired, or the first of a few turns that clears whatever blocks it (away from the hit first). */
	FVector ShipVolumeJettisonClearDirection(const UWorld* World, const UPrimitiveComponent* Body, const FVector& Desired)
	{
		if (!World || !Body)
		{
			return Desired;
		}
		const FVector Lateral = FVector::CrossProduct(Desired, FVector::UpVector).GetSafeNormal();
		float HitSide = 0.f;
		if (!ShipVolumeJettisonBlocked(World, Body, Desired, Lateral, HitSide))
		{
			return Desired;
		}
		const float FirstSide = -HitSide;
		for (const float TurnDeg : ShipVolumeJettisonTurnsDeg)
		{
			for (const float Side : { FirstSide, -FirstSide })
			{
				// RotateAngleAxis by +angle about +Z turns Desired toward -Lateral (Lateral = Desired x Up), so -Side x angle
				// turns it toward the Side side
				const FVector Candidate = Desired.RotateAngleAxis(-Side * TurnDeg, FVector::UpVector);
				float Unused = 0.f;
				if (!ShipVolumeJettisonBlocked(World, Body, Candidate, Lateral, Unused))
				{
					return Candidate;
				}
			}
		}
		return Desired;
	}

	/** True if Body's actor is a crate (or prop) that is secured: strapped, clamped, plugged in. */
	/** Strapped crates and passenger bags on the hold's luggage rack: felt motion, kicks and the draft leave them alone. */
	bool ShipVolumeIsSecured(const UPrimitiveComponent* Body)
	{
		const AActor* Owner = Body ? Body->GetOwner() : nullptr;
		const ACargoCrate* Crate = Cast<ACargoCrate>(Owner);
		return (Crate && Crate->IsSecured()) || AHoldVolume::IsRackedBag(Owner);
	}

	bool ShipVolumeIsHeld(const UPrimitiveComponent* Body)
	{
		const AActor* Owner = Body ? Body->GetOwner() : nullptr;
		const UGrabbableComponent* Grabbable = Owner ? Owner->FindComponentByClass<UGrabbableComponent>() : nullptr;
		return Grabbable && Grabbable->IsHeld();
	}

	/** The simulating root body of Actor, or null (pawns never count: players are not pushed in this pass). */
	UPrimitiveComponent* ShipVolumeLooseRoot(AActor* Actor)
	{
		if (!Actor || Actor->IsA<APawn>())
		{
			return nullptr;
		}
		UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
		return (Root && Root->IsSimulatingPhysics()) ? Root : nullptr;
	}

	/** Loose body guard: a body is at rest (a spot worth going back to) under these speeds. */
	constexpr float ShipVolumeGuardRestSpeedCmS = 15.f;
	constexpr float ShipVolumeGuardRestSpinDegS = 30.f;

	/** Loose body guard: a body outside the ship this long (s) after it was last inside is forgotten (unloaded, overboard). */
	constexpr double ShipVolumeGuardForgetSeconds = 10.0;

	/** Loose body guard: a second rescue within this long (s) goes to the cabin floor instead of the last rest spot. */
	constexpr double ShipVolumeGuardRepeatSeconds = 10.0;

	/** Loose body guard: at most this many stuck-probes per look (the rest wait for the next look). */
	constexpr int32 ShipVolumeGuardMaxProbes = 96;

	/** Loose body guard: per-body rescues logged at Warning; later ones at Verbose. */
	constexpr int32 ShipVolumeGuardLoudRescues = 3;

	/** Loose body guard: a rescued body goes this far (cm) above its spot, and is lifted in these steps (up to this many
	 *  times) while something is in the way. */
	constexpr float ShipVolumeGuardRescueLiftCm = 5.f;
	constexpr float ShipVolumeGuardClearStepCm = 15.f;
	constexpr int32 ShipVolumeGuardClearTries = 6;

	/** Body's simple collision bounds in component space (scaled, not rotated), and whether that box is its exact shape:
	 *  one unrotated box, or one convex hull with 8 corners on its bounds (an imported UCX box). False = no collision. */
	bool ShipVolumeBodyLocalBox(const UPrimitiveComponent* Body, FBox& OutBox, bool& bOutBoxShaped)
	{
		bOutBoxShaped = false;
		// GetBodySetup is not const (it only reads here)
		UBodySetup* Setup = Body ? const_cast<UPrimitiveComponent*>(Body)->GetBodySetup() : nullptr;
		if (!Setup)
		{
			return false;
		}
		const FKAggregateGeom& Geom = Setup->AggGeom;
		const FVector Scale = Body->GetComponentTransform().GetScale3D();
		OutBox = Geom.CalcAABB(FTransform(FQuat::Identity, FVector::ZeroVector, Scale));
		if (!OutBox.IsValid)
		{
			return false;
		}
		if (Geom.GetElementCount() != 1)
		{
			return true;
		}
		if (Geom.BoxElems.Num() == 1)
		{
			bOutBoxShaped = Geom.BoxElems[0].Rotation.IsNearlyZero(0.5f);
		}
		else if (Geom.ConvexElems.Num() == 1)
		{
			const FKConvexElem& Convex = Geom.ConvexElems[0];
			if (Convex.VertexData.Num() == 8 && Convex.GetTransform().GetRotation().IsIdentity(1.e-3f))
			{
				const FBox& Elem = Convex.ElemBox;
				const float Tolerance = 0.5f + 0.01f * Elem.GetSize().GetMax();
				bool bAllCorners = true;
				for (const FVector& Vertex : Convex.VertexData)
				{
					const bool bCornerX = FMath::Abs(Vertex.X - Elem.Min.X) <= Tolerance || FMath::Abs(Vertex.X - Elem.Max.X) <= Tolerance;
					const bool bCornerY = FMath::Abs(Vertex.Y - Elem.Min.Y) <= Tolerance || FMath::Abs(Vertex.Y - Elem.Max.Y) <= Tolerance;
					const bool bCornerZ = FMath::Abs(Vertex.Z - Elem.Min.Z) <= Tolerance || FMath::Abs(Vertex.Z - Elem.Max.Z) <= Tolerance;
					if (!(bCornerX && bCornerY && bCornerZ))
					{
						bAllCorners = false;
						break;
					}
				}
				bOutBoxShaped = bAllCorners;
			}
		}
		return true;
	}
}

AShipInteriorVolume::AShipInteriorVolume()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;	// forces land in this frame's physics step

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(600.f, 300.f, 200.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);
	Box->SetHiddenInGame(true);
	Box->ShapeColor = FColor(80, 200, 255);

#if WITH_EDITORONLY_DATA
	AftArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("AftArrow"));
	if (AftArrow)
	{
		AftArrow->SetupAttachment(Box);
		AftArrow->ArrowColor = FColor(255, 120, 40);
		AftArrow->ArrowSize = 4.f;
		AftArrow->bIsScreenSizeScaled = false;
	}
#endif

	CameraShakeClass = UShipRumbleCameraShake::StaticClass();

	// Launch: knocks count 10x while the ship climbs, on up to ImpactScaleMaxClosingCmS (100) of linear closing speed.
	// Round 2 test at 6x: a run's hardest knock closed at 35-60 cm/s (counted 200-330), so Fragile dented 1 run in 6 and
	// Standard never. At 10x the same knocks count 350-600: Fragile (300) dents nearly every launch, Standard (500) when its
	// knock closes at 50+ (some launches), Small (700) needs 70+ (a jolt at gyro-off intensity: rare). Heavy dented 5 runs
	// in 6 at its old 350; its threshold is now 450 (DA_CrateType_Heavy, needs 45+: some launches). Placed volumes pick
	// this up unless they override it.
	LaunchShakeTuning.ImpactSpeedScale = 10.f;

	// Docking brake (Docs/ArrivalUnload_Plan.md section 2): about 0.3 g toward the nose with small jolts, ramped in and
	// out, over the plan's T+0.5..T+7 s. Friction is not scaled by the envelope, so a crate (mu 0.8) only gains speed
	// while envelope x (0.30 + 0.75 x 0.8) > 0.8, i.e. above 89 % envelope: short ramps, so most of the 6.5 s pushes.
	// At full strength the net push is 0.1 g and the crate settles where the speed taper balances friction, about
	// 55 cm/s; 4.5 s at that is about 2.3-2.8 m up the hold (2-player test of 0.25 g / 60 cm/s / 1.5 s ramps: 1.3-1.8 m).
	// The cart (friction 0.1) runs at about 70 cm/s, about 3.4 m.
	DockingBrakeTuning.PushDirection = EShipPushDirection::Nose;
	DockingBrakeTuning.DurationSeconds = 6.5f;
	DockingBrakeTuning.RampUpSeconds = 1.f;
	DockingBrakeTuning.RampDownSeconds = 1.f;
	DockingBrakeTuning.AftAccelG = 0.3f;
	DockingBrakeTuning.AftMaxSpeedCmS = 75.f;
	DockingBrakeTuning.JoltSpeedCmS = 40.f;
	DockingBrakeTuning.JoltIntervalMinSeconds = 0.4f;
	DockingBrakeTuning.JoltIntervalMaxSeconds = 0.9f;
	DockingBrakeTuning.JoltHopRatio = 0.1f;
	DockingBrakeTuning.CameraShakeScale = 0.6f;
	DockingBrakeTuning.ImpactSpeedScale = 4.f;

	bReplicates = true;
	bAlwaysRelevant = true;	// every player needs the shake state, wherever they stand
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(10.f);	// state changes call ForceNetUpdate
}

void AShipInteriorVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AShipInteriorVolume, NetState);
}

void AShipInteriorVolume::BeginPlay()
{
	Super::BeginPlay();
	ShipInteriorVolumeLocal::GShipInteriorVolumeRegistry.AddUnique(this);
}

void AShipInteriorVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShipInteriorVolumeLocal::GShipInteriorVolumeRegistry.RemoveAll([this](const TWeakObjectPtr<AShipInteriorVolume>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == this;
	});
	for (FLocalShake& Shake : LocalShakes)
	{
		APlayerController* PC = Shake.Controller.Get();
		if (PC && PC->PlayerCameraManager && Shake.Instance.IsValid())
		{
			PC->PlayerCameraManager->StopCameraShake(Shake.Instance.Get(), true);
		}
	}
	LocalShakes.Reset();
	RestoreRollGravity();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries (any side)

AShipInteriorVolume* AShipInteriorVolume::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<AShipInteriorVolume>& Entry : ShipInteriorVolumeLocal::GShipInteriorVolumeRegistry)
	{
		if (Entry.IsValid() && Entry->GetWorld() == World)
		{
			return Entry.Get();
		}
	}
	return nullptr;
}

bool AShipInteriorVolume::ContainsPoint(const FVector& WorldPoint) const
{
	if (!Box)
	{
		return false;
	}
	const FVector Local = Box->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector Extent = Box->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FVector AShipInteriorVolume::GetAftDirection() const
{
	// Horizontal: gravity stays world -Z in the hold; the "climb" is the aft push
	const FVector Aft = GetActorForwardVector().GetSafeNormal2D();
	return Aft.IsNearlyZero() ? FVector::ForwardVector : Aft;
}

FVector AShipInteriorVolume::GetSideDirection() const
{
	return FVector::CrossProduct(FVector::UpVector, GetAftDirection()).GetSafeNormal();
}

FVector AShipInteriorVolume::GetAftFaceCentre() const
{
	if (!Box)
	{
		return GetActorLocation();
	}
	return Box->GetComponentTransform().TransformPosition(FVector(Box->GetUnscaledBoxExtent().X, 0.f, 0.f));
}

double AShipInteriorVolume::GetMotionTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

float AShipInteriorVolume::ComputeShakeEnvelope(const FShipShakeParams& Params, double Elapsed)
{
	const float Duration = FMath::Max(Params.DurationSeconds, 0.f);
	if (Elapsed < 0.0 || Elapsed >= Duration)
	{
		return 0.f;
	}
	// Ramps never overlap: if they add up to more than the shake, they share it
	float RampUp = FMath::Max(Params.RampUpSeconds, 0.f);
	float RampDown = FMath::Max(Params.RampDownSeconds, 0.f);
	if (RampUp + RampDown > Duration && RampUp + RampDown > 0.f)
	{
		const float Squeeze = Duration / (RampUp + RampDown);
		RampUp *= Squeeze;
		RampDown *= Squeeze;
	}
	const float T = static_cast<float>(Elapsed);
	float Envelope = 1.f;
	if (RampUp > 0.f && T < RampUp)
	{
		Envelope = T / RampUp;
	}
	if (RampDown > 0.f && T > Duration - RampDown)
	{
		Envelope = FMath::Min(Envelope, (Duration - T) / RampDown);
	}
	return FMath::Clamp(Envelope, 0.f, 1.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Server API

void AShipInteriorVolume::StartLaunchShake(const FShipShakeParams& Params)
{
	// As given: a caller may also pass PushDirection Nose here (the plan's "direction option" route to the brake)
	StartShakeInternal(Params, Params.PushDirection == EShipPushDirection::Nose ? TEXT("Docking brake") : TEXT("Launch shake"));
}

void AShipInteriorVolume::StartDockingBrake(const FShipShakeParams& Params)
{
	FShipShakeParams Brake = Params;
	Brake.PushDirection = EShipPushDirection::Nose;
	StartShakeInternal(Brake, TEXT("Docking brake"));
}

void AShipInteriorVolume::StartShakeInternal(const FShipShakeParams& Params, const TCHAR* Label)
{
	if (!HasAuthority())
	{
		return;
	}
	NetState.bShaking = Params.DurationSeconds > 0.f;
	NetState.ShakeStartServerTime = GetMotionTime();
	NetState.Shake = Params;
	NextJoltTime = NetState.ShakeStartServerTime + FMath::FRandRange(Params.JoltIntervalMinSeconds, FMath::Max(Params.JoltIntervalMinSeconds, Params.JoltIntervalMaxSeconds));
	NextBodyRefreshTime = 0.0;
	PeakPushedBodies = 0;
	SpinClampCount = 0;
	RefreshBodies();
	ForceNetUpdate();

	// Passengers: the brake starts (its jolts follow in ServerTickMotion)
	if (Params.PushDirection == EShipPushDirection::Nose && NetState.bShaking)
	{
		LastDockingBrakeTime = NetState.ShakeStartServerTime;
		const float LaunchAccel = FMath::Max(LaunchShakeTuning.AftAccelG, 0.01f);
		BroadcastMotionImpulse(EShipMotionImpulseKind::DockingBrake, GetNoseDirection(), Params.Intensity * Params.AftAccelG / LaunchAccel);
	}

	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] %s started: %.1f s, %s %.2f g (+%.2f friction relief at the floor) up to %.0f cm/s, jolts %.0f cm/s (hop %.2f) every %.1f-%.1f s, intensity %.1f, spin damping %.1f / cap %.0f deg/s, knocks x%.1f, %d body candidate(s) in the volume"),
		Label, Params.DurationSeconds, Params.PushDirection == EShipPushDirection::Nose ? TEXT("nose") : TEXT("aft"), Params.AftAccelG,
		Params.FloorGripRelief, Params.AftMaxSpeedCmS, Params.JoltSpeedCmS, Params.JoltHopRatio, Params.JoltIntervalMinSeconds,
		Params.JoltIntervalMaxSeconds, Params.Intensity, Params.AngularDamping, Params.MaxAngularSpeedDegS, Params.ImpactSpeedScale,
		CachedBodies.Num());
}

void AShipInteriorVolume::StopShake()
{
	if (!HasAuthority() || !NetState.bShaking)
	{
		return;
	}
	NetState.bShaking = false;
	ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] %s stopped (peak %d bodies pushed in one frame, %d spin clamps)"),
		NetState.Shake.PushDirection == EShipPushDirection::Nose ? TEXT("Docking brake") : TEXT("Launch shake"), PeakPushedBodies, SpinClampCount);
}

void AShipInteriorVolume::StartDraft(const FVector& DoorwayCentre, const FVector& OutwardDir, bool bBurst)
{
	if (!HasAuthority())
	{
		return;
	}
	FVector Outward = OutwardDir.GetSafeNormal();
	if (Outward.IsNearlyZero())
	{
		Outward = GetAftDirection();
	}
	NetState.bDrafting = true;
	NetState.bDraftBurst = bBurst;
	NetState.bDraftStartVented = TTMEvaAccess::IsHoldVented(this);
	NetState.DraftStartServerTime = GetMotionTime();
	NetState.DraftDoorwayCentre = DoorwayCentre;
	NetState.DraftOutwardDir = Outward;
	NextBodyRefreshTime = 0.0;
	RefreshBodies();
	ForceNetUpdate();
	bLoggedDraftJettison = false;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft started (%s) at %s, outward %s, %d body candidate(s)%s"),
		bBurst ? TEXT("burst, then steady") : TEXT("steady"), *DoorwayCentre.ToCompactString(), *Outward.ToCompactString(), CachedBodies.Num(),
		NetState.bDraftStartVented ? TEXT(", the hold already vented (quiet)") : TEXT(""));
}

bool AShipInteriorVolume::IsJettisonBurstNow() const
{
	// The burst's cause lives with the in-flight events (the lever path sets it the same frame it pops the door, after
	// StartDraft): asked here each tick instead of passed through the door pop
	const UInFlightEventComponent* Events = UInFlightEventComponent::Get(this);
	if (!Events)
	{
		return false;
	}
	const FBlowoutNetState& State = Events->GetBlowoutState();
	return State.Phase == EBlowoutPhase::Burst && UInFlightEventComponent::IsJettisonSource(State.Source);
}

bool AShipInteriorVolume::IsDraftQuietByVent(double Now) const
{
	if (!NetState.bDrafting || !TTMEvaAccess::IsHoldVented(this))
	{
		return false;
	}
	// The lever vents the hold in the same frame its burst starts the draft: that burst is the air leaving, so it blows for
	// its BurstSeconds; the steady draft after it is quiet. A hold vented before the draft (the cycle) is quiet at once.
	const bool bInBurst = NetState.bDraftBurst && Now - NetState.DraftStartServerTime < DraftTuning.BurstSeconds;
	return NetState.bDraftStartVented || !bInBurst;
}

void AShipInteriorVolume::StopDraft()
{
	if (!HasAuthority() || !NetState.bDrafting)
	{
		return;
	}
	NetState.bDrafting = false;
	ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft stopped"));
}

void AShipInteriorVolume::KickActor(AActor* Prop, const FVector& DeltaVelocityCmS)
{
	if (!HasAuthority() || !Prop)
	{
		return;
	}
	FVector DeltaV = DeltaVelocityCmS;
	if (MaxKickSpeedCmS > 0.f && DeltaV.SizeSquared() > FMath::Square(MaxKickSpeedCmS))
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] Kick on %s clamped from %.0f to %.0f cm/s"), *GetNameSafe(Prop), DeltaV.Size(), MaxKickSpeedCmS);
		DeltaV = DeltaV.GetClampedToMaxSize(MaxKickSpeedCmS);
	}

	// Crates and props: their own kick (ignores secured, applies their own clamp)
	if (ACargoCrate* Crate = Cast<ACargoCrate>(Prop))
	{
		if (Crate->IsSecured() || AHoldVolume::IsRackedBag(Crate))
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Kick on %s ignored (secured)"), *GetNameSafe(Prop));
			return;
		}
		Crate->Kick(DeltaV);
		return;
	}

	UPrimitiveComponent* Body = ShipInteriorVolumeLocal::ShipVolumeLooseRoot(Prop);
	if (!Body)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Kick on %s ignored (no simulating root body)"), *GetNameSafe(Prop));
		return;
	}
	Body->WakeAllRigidBodies();
	Body->AddImpulse(DeltaV, NAME_None, true);
	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Kicked %s by %s cm/s"), *GetNameSafe(Prop), *DeltaV.ToCompactString());
}

void AShipInteriorVolume::ResetMotion()
{
	if (!HasAuthority())
	{
		return;
	}
	const bool bWasActive = NetState.bShaking || NetState.bDrafting;
	NetState.bShaking = false;
	NetState.bDrafting = false;
	NetState.bDraftBurst = false;
	KickImpactUntilTime = -1.0;
	ActiveKickImpactScale = 1.f;
	LastDockingBrakeTime = -1000.0;
	CachedBodies.Reset();
	GuardedBodies.Reset();	// a new mission puts everything somewhere new: old rest spots mean nothing
	ForceNetUpdate();
	if (bWasActive)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Motion reset (shake and draft stopped)"));
	}
}

void AShipInteriorVolume::PlayCameraJolt(float Strength)
{
	if (!HasAuthority() || Strength <= 0.f)
	{
		return;
	}
	++NetState.JoltCount;
	NetState.LastJoltCameraScale = Strength;
	ForceNetUpdate();
}

void AShipInteriorVolume::BroadcastMotionImpulse(EShipMotionImpulseKind Kind, const FVector& Direction, float Strength)
{
	if (!HasAuthority())
	{
		return;
	}
	FVector Horizontal = Direction;
	Horizontal.Z = 0.f;
	Horizontal = Horizontal.GetSafeNormal();
	if (Horizontal.IsNearlyZero())
	{
		Horizontal = GetAftDirection();
	}
	const float SafeStrength = FMath::Clamp(Strength, 0.f, 4.f);
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Motion impulse %d dir %s strength %.2f (bound %d)"),
		static_cast<int32>(Kind), *Horizontal.ToCompactString(), SafeStrength, OnShipMotionImpulse.IsBound() ? 1 : 0);
	OnShipMotionImpulse.Broadcast(Kind, Horizontal, SafeStrength);
}

void AShipInteriorVolume::KickAllLoose(const FVector& DeltaVelocityCmS, float RandomSpreadCmS)
{
	KickAllLooseInternal(DeltaVelocityCmS, RandomSpreadCmS, nullptr, KickAllCameraJolt);
}

void AShipInteriorVolume::KickAllLooseAs(EShipMotionImpulseKind Kind, const FVector& DeltaVelocityCmS, float RandomSpreadCmS, float CameraJolt)
{
	KickAllLooseInternal(DeltaVelocityCmS, RandomSpreadCmS, &Kind, CameraJolt);
}

void AShipInteriorVolume::KickAllLooseInternal(const FVector& DeltaVelocityCmS, float RandomSpreadCmS, const EShipMotionImpulseKind* ForcedKind, float CameraJolt)
{
	using namespace ShipInteriorVolumeLocal;

	if (!HasAuthority())
	{
		return;
	}

	TArray<UPrimitiveComponent*> Bodies;
	GatherLooseBodies(Bodies);	// fresh query: secured bodies are already left out
	if (Bodies.Num() > MaxPushedBodies)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] KickAllLoose: %d loose bodies in the ship; only %d are kicked (MaxPushedBodies)"), Bodies.Num(), MaxPushedBodies);
		Bodies.SetNum(MaxPushedBodies);
	}

	const float Spread = FMath::Max(RandomSpreadCmS, 0.f);
	int32 Kicked = 0;
	int32 Held = 0;
	int32 Clamped = 0;
	float Largest = 0.f;
	int32 Stuck = 0;
	for (UPrimitiveComponent* Body : Bodies)
	{
		if (!Body || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body))
		{
			continue;
		}
		if (IsGuardEmbedded(Body))
		{
			++Stuck;	// stuck in the hull: a kick would drive it further in (the guard puts it back)
			continue;
		}
		// Random extra per body, mostly horizontal (a big vertical part would send crates tumbling)
		FVector Extra = FVector::ZeroVector;
		if (Spread > 0.f)
		{
			Extra = FMath::VRand() * FMath::FRandRange(0.f, Spread);
			Extra.Z *= 0.3f;
		}
		const bool bHeld = ShipVolumeIsHeld(Body);
		FVector DeltaV = (DeltaVelocityCmS + Extra) * (bHeld ? HeldBodyScale : 1.f);
		if (MaxKickSpeedCmS > 0.f && DeltaV.SizeSquared() > FMath::Square(MaxKickSpeedCmS))
		{
			DeltaV = DeltaV.GetClampedToMaxSize(MaxKickSpeedCmS);
			++Clamped;
		}
		if (DeltaV.IsNearlyZero())
		{
			continue;
		}
		Body->WakeAllRigidBodies();
		Body->AddImpulse(DeltaV, NAME_None, true);
		Largest = FMath::Max(Largest, DeltaV.Size());
		++Kicked;
		Held += bHeld ? 1 : 0;
	}
	if (Clamped > 0)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] KickAllLoose: %d kick(s) clamped to %.0f cm/s"), Clamped, MaxKickSpeedCmS);
	}
	if (Stuck > 0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] KickAllLoose: %d bod%s stuck in the hull not kicked"), Stuck, Stuck == 1 ? TEXT("y") : TEXT("ies"));
	}

	// Knocks right after the clunk count harder (the shock through the hull); not for an F4 near miss (nothing touched)
	const bool bNearMissKick = ForcedKind && *ForcedKind == EShipMotionImpulseKind::NearMiss;
	if (KickImpactWindowSeconds > 0.f && KickImpactSpeedScale > 1.f && !bNearMissKick)
	{
		KickImpactUntilTime = GetMotionTime() + KickImpactWindowSeconds;
		ActiveKickImpactScale = KickImpactSpeedScale;
	}

	// Every screen jolts with it (cosmetic)
	if (CameraJolt > 0.f)
	{
		PlayCameraJolt(CameraJolt);
	}

	// Passengers: a clunk right after (or during) the docking brake, else a generic kick (or the caller's kind: F4 RockHit,
	// NearMiss)
	{
		FVector KickHorizontal = DeltaVelocityCmS;
		KickHorizontal.Z = 0.f;
		const bool bClunk = IsDockingBraking() || GetMotionTime() - LastDockingBrakeTime <= ClunkAfterBrakeWindowSeconds;
		const EShipMotionImpulseKind Kind = ForcedKind ? *ForcedKind : (bClunk ? EShipMotionImpulseKind::DockingClunk : EShipMotionImpulseKind::Kick);
		BroadcastMotionImpulse(Kind,
			KickHorizontal.IsNearlyZero() ? GetSideDirection() : KickHorizontal.GetSafeNormal(),
			KickHorizontal.Size() / FMath::Max(MotionImpulseKickReferenceCmS, 1.f));
	}

	UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] KickAllLoose %s cm/s (+ up to %.0f random): %d bod%s kicked (%d held, at x%.2f), largest %.0f cm/s; knocks x%.1f for %.1f s"),
		*DeltaVelocityCmS.ToCompactString(), Spread, Kicked, Kicked == 1 ? TEXT("y") : TEXT("ies"), Held, HeldBodyScale, Largest,
		KickImpactSpeedScale, KickImpactWindowSeconds);
}

float AShipInteriorVolume::GetImpactSpeedScale(const UPrimitiveComponent* Body) const
{
	using namespace ShipInteriorVolumeLocal;

	if (!HasAuthority() || !Body || !Body->IsSimulatingPhysics() || ShipVolumeIsHeld(Body) || !ContainsPoint(Body->GetCenterOfMass()))
	{
		return 1.f;
	}
	const double Now = GetMotionTime();
	float Scale = 1.f;
	if (NetState.bShaking)
	{
		const float Envelope = ComputeShakeEnvelope(NetState.Shake, Now - NetState.ShakeStartServerTime);
		Scale = FMath::Max(Scale, 1.f + (FMath::Max(NetState.Shake.ImpactSpeedScale, 1.f) - 1.f) * Envelope);
	}
	if (Now < KickImpactUntilTime)
	{
		Scale = FMath::Max(Scale, ActiveKickImpactScale);
	}
	// F2: knocks count harder while a hard bank slides things across the hold
	const float Slide = GetNavFeltSlideFactor();
	if (Slide > 0.f)
	{
		Scale = FMath::Max(Scale, 1.f + (NavFeltTuning.ImpactSpeedScaleAtFullSlide - 1.f) * Slide);
	}
	return Scale;
}

// ---------------------------------------------------------------------------------------------------------------------
// F2 felt motion (server)

void AShipInteriorVolume::SetNavFeltMotion(const FVector& WorldPushCmS2, const FShipFeltMotionTuning& Tuning)
{
	if (!HasAuthority())
	{
		return;
	}
	NavFeltPush = FVector(WorldPushCmS2.X, WorldPushCmS2.Y, 0.f);
	NavFeltTuning = Tuning;
	NavFeltTime = GetMotionTime();
}

void AShipInteriorVolume::NotifyPassengerSway(const FVector& WorldDirection, float Strength)
{
	BroadcastMotionImpulse(EShipMotionImpulseKind::Sway, WorldDirection, Strength);
}

FVector AShipInteriorVolume::GetActiveNavFeltPush() const
{
	using namespace ShipInteriorVolumeLocal;
	if (!HasAuthority() || GetMotionTime() - NavFeltTime > ShipVolumeNavFeltStaleSeconds)
	{
		return FVector::ZeroVector;
	}
	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	return NavFeltPush.Size() >= NavFeltTuning.CalmG * Gravity ? NavFeltPush : FVector::ZeroVector;
}

float AShipInteriorVolume::GetNavFeltSlideFactor() const
{
	using namespace ShipInteriorVolumeLocal;
	const FVector Push = GetActiveNavFeltPush();
	if (Push.IsNearlyZero())
	{
		return 0.f;
	}
	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	return ShipVolumeNavSlideFactor(Push.Size() / FMath::Max(Gravity, 1.f), NavFeltTuning);
}

void AShipInteriorVolume::GatherLooseBodies(TArray<UPrimitiveComponent*>& OutBodies) const
{
	using namespace ShipInteriorVolumeLocal;

	OutBodies.Reset();
	const UWorld* World = GetWorld();
	if (!World || !Box)
	{
		return;
	}
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipInteriorVolumeBodies), false, this);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Box->GetComponentLocation(), Box->GetComponentQuat(), ObjectParams,
		FCollisionShape::MakeBox(Box->GetScaledBoxExtent()), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Body = ShipVolumeLooseRoot(Overlap.GetActor());
		if (Body && !OutBodies.Contains(Body) && !ShipVolumeIsSecured(Body) && ContainsPoint(Body->GetCenterOfMass()))
		{
			OutBodies.Add(Body);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void AShipInteriorVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		ServerTickMotion(DeltaSeconds);
	}
	TickScriptedRollGravity(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateLocalCameraShakes(DeltaSeconds);
	}
}

void AShipInteriorVolume::RefreshBodies()
{
	TArray<UPrimitiveComponent*> Bodies;
	GatherLooseBodies(Bodies);

	// Stability / perf cap: nearest to the centre first
	if (Bodies.Num() > MaxPushedBodies)
	{
		const FVector Centre = GetActorLocation();
		Bodies.Sort([&Centre](const UPrimitiveComponent& A, const UPrimitiveComponent& B)
		{
			return FVector::DistSquared(A.GetComponentLocation(), Centre) < FVector::DistSquared(B.GetComponentLocation(), Centre);
		});
		if (!bLoggedBodyCap)
		{
			bLoggedBodyCap = true;
			UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] %d loose bodies in the ship; only the nearest %d are pushed (MaxPushedBodies)"),
				Bodies.Num(), MaxPushedBodies);
		}
		Bodies.SetNum(MaxPushedBodies);
	}

	CachedBodies.Reset(Bodies.Num());
	for (UPrimitiveComponent* Body : Bodies)
	{
		CachedBodies.Add(Body);
	}
}

void AShipInteriorVolume::ServerTickMotion(float DeltaSeconds)
{
	using namespace ShipInteriorVolumeLocal;

	const double Now = GetMotionTime();

	// Stability net: bodies stuck in or fallen through the hull go back (always on, a few looks a second)
	TickLooseBodyGuard(Now);

	// The shake ends by itself
	if (NetState.bShaking && Now - NetState.ShakeStartServerTime >= NetState.Shake.DurationSeconds)
	{
		NetState.bShaking = false;
		ForceNetUpdate();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] %s finished (peak %d bodies pushed in one frame, %d spin clamps)"),
			NetState.Shake.PushDirection == EShipPushDirection::Nose ? TEXT("Docking brake") : TEXT("Launch shake"), PeakPushedBodies, SpinClampCount);
	}

	// F2: the nav's felt push (zero under CalmG: AUTO leaves the hold asleep)
	const FVector NavPush = GetActiveNavFeltPush();
	const bool bNavFelt = !NavPush.IsNearlyZero();
	if (bNavFelt != bNavFeltWasActive)
	{
		bNavFeltWasActive = bNavFelt;
		if (bNavFelt)
		{
			NavFeltPeakBodies = 0;
		}
		else
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Felt motion (nav) stopped: peak %d bod%s sliding in one frame (cap %d)."),
				NavFeltPeakBodies, NavFeltPeakBodies == 1 ? TEXT("y") : TEXT("ies"), MaxPushedBodies);
		}
	}

	if (!NetState.bShaking && !NetState.bDrafting && !bNavFelt)
	{
		CachedBodies.Reset();
		NavFeltPushedBodies = 0;
		return;
	}

	if (Now >= NextBodyRefreshTime)
	{
		NextBodyRefreshTime = Now + ShipVolumeBodyRefreshSeconds;
		RefreshBodies();
	}

	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	const FVector Aft = GetAftDirection();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Aft).GetSafeNormal();

	// ---- Shake: envelope and this frame's jolt ----
	const FShipShakeParams& Shake = NetState.Shake;
	const float ShakeEnvelope = NetState.bShaking ? ComputeShakeEnvelope(Shake, Now - NetState.ShakeStartServerTime) : 0.f;
	// Launch pushes aft (toward the door), the docking brake toward the nose; everything else is the same
	const FVector PushDir = Shake.PushDirection == EShipPushDirection::Nose ? -Aft : Aft;

	bool bJolt = false;
	FVector JoltDeltaV = FVector::ZeroVector;
	if (NetState.bShaking && Now >= NextJoltTime)
	{
		const float MinInterval = FMath::Max(Shake.JoltIntervalMinSeconds, 0.05f);
		NextJoltTime = Now + FMath::FRandRange(MinInterval, FMath::Max(MinInterval, Shake.JoltIntervalMaxSeconds));

		const float Speed = Shake.JoltSpeedCmS * Shake.Intensity * ShakeEnvelope * FMath::FRandRange(0.5f, 1.5f);
		if (Speed > 1.f)
		{
			// Mostly sideways (random side), a little fore/aft, a little hop
			const float SideSign = FMath::RandBool() ? 1.f : -1.f;
			const FVector Horizontal = (Side * SideSign + Aft * FMath::FRandRange(-Shake.JoltAftRatio, Shake.JoltAftRatio)).GetSafeNormal();
			JoltDeltaV = Horizontal * Speed + FVector::UpVector * (Speed * Shake.JoltHopRatio);
			if (MaxJoltSpeedCmS > 0.f && JoltDeltaV.SizeSquared() > FMath::Square(MaxJoltSpeedCmS))
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] Jolt clamped from %.0f to %.0f cm/s (intensity %.1f)"),
					JoltDeltaV.Size(), MaxJoltSpeedCmS, Shake.Intensity);
				JoltDeltaV = JoltDeltaV.GetClampedToMaxSize(MaxJoltSpeedCmS);
			}
			bJolt = true;

			// Every screen kicks with it (cosmetic)
			++NetState.JoltCount;
			NetState.LastJoltCameraScale = Shake.JoltSpeedCmS > KINDA_SMALL_NUMBER ? Speed / Shake.JoltSpeedCmS : 1.f;
			ForceNetUpdate();

			// Passengers react along the ship's push (aft at launch, nose in the brake)
			BroadcastMotionImpulse(Shake.PushDirection == EShipPushDirection::Nose ? EShipMotionImpulseKind::DockingBrake : EShipMotionImpulseKind::LaunchJolt,
				PushDir, FMath::Min(Speed, MaxJoltSpeedCmS > 0.f ? MaxJoltSpeedCmS : Speed) / FMath::Max(MotionImpulseJoltReferenceCmS, 1.f));
		}
	}
	if (NetState.bShaking && Shake.PushDirection == EShipPushDirection::Nose)
	{
		LastDockingBrakeTime = Now;
	}

	// ---- Draft: strength this frame ----
	// Ship layout pass (the hold is the airlock): the CYCLE pumps the hold down before the rear door opens, so while it is
	// vented there is no air to blow anything out; with the inner door sealed a pop drafts only the hold.
	float DraftAccelG = 0.f;
	const bool bDraftVented = IsDraftQuietByVent(Now);
	const bool bDraftHoldOnly = NetState.bDrafting && !bDraftVented && TTMEvaAccess::IsHoldSealedOff(this);
	bool bDraftJettisonBurst = false;
	if (NetState.bDrafting && !bDraftVented)
	{
		const bool bInBurst = NetState.bDraftBurst && Now - NetState.DraftStartServerTime < DraftTuning.BurstSeconds;
		DraftAccelG = bInBurst ? DraftTuning.BurstAccelG : DraftTuning.SteadyAccelG;
		// A jettison (the lever) empties the hold through the door: the whole hold gets the burst, not only the first
		// metres. With the plain distance fade a crate 6 m in (Lvl_PassengerRun's hold centre) felt 0.8 g against floor
		// friction 0.8 and never moved. Design call [19 Dec 2026]: lever and interlock only; a pop or an event blowout
		// keeps the fade, sealed hold or not.
		bDraftJettisonBurst = bInBurst && IsJettisonBurstNow();
		if (bDraftJettisonBurst && !bLoggedDraftJettison)
		{
			bLoggedDraftJettison = true;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft: jettison burst, the whole hold at x%.2f to %.0f cm, grip relief %.2f, lane %.0f cm (look-ahead %.0f), cap %.0f cm/s (racked bags stay)"),
				DraftTuning.HoldBurstFarScale, DraftTuning.RangeCm, DraftTuning.HoldBurstGripRelief, DraftTuning.JettisonLaneOffsetCm,
				DraftTuning.JettisonLookAheadCm, DraftTuning.JettisonMaxSpeedCmS);
		}
	}
	if (!NetState.bDrafting)
	{
		bLoggedDraftVented = false;	// every draft (each door opening) logs its own "quiet" line
	}
	else if (bDraftVented != bLoggedDraftVented)
	{
		bLoggedDraftVented = bDraftVented;
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Draft %s"), bDraftVented ? TEXT("quiet: the hold is vented by the airlock cycle (no air)")
			: TEXT("blowing again: the hold has air"));
	}
	const FVector Doorway = NetState.DraftDoorwayCentre;
	const FVector Outward = FVector(NetState.DraftOutwardDir).GetSafeNormal();

	// ---- F2 felt motion: how hard, which way ----
	const float NavPushSize = NavPush.Size();
	const FVector NavDir = bNavFelt ? NavPush / NavPushSize : FVector::ZeroVector;
	const float NavFeltG = NavPushSize / FMath::Max(Gravity, 1.f);
	const float NavSlide = bNavFelt ? ShipVolumeNavSlideFactor(NavFeltG, NavFeltTuning) : 0.f;

	// ---- Apply to every loose body inside ----
	int32 Pushed = 0;
	int32 NavPushed = 0;
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : CachedBodies)
	{
		UPrimitiveComponent* Body = Entry.Get();
		if (!Body || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body))
		{
			continue;
		}
		const FVector Centre = Body->GetCenterOfMass();
		if (!ContainsPoint(Centre))
		{
			continue;
		}
		if (IsGuardEmbedded(Body))
		{
			// Stuck in the hull (deeper than a resting contact): pushing at its base drove a bag on the thin luggage rack
			// through the floor (F2 test). Leave it to depenetrate; the loose body guard puts it back if it stays stuck.
			continue;
		}
		const float Scale = ShipVolumeIsHeld(Body) ? HeldBodyScale : 1.f;
		if (Scale <= 0.f)
		{
			continue;
		}
		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		FVector Accel = FVector::ZeroVector;		// at the centre of mass (no torque)
		FVector BaseAccel = FVector::ZeroVector;	// at the contact level, under the centre of mass

		// Launch: aft push plus friction relief (the rumble lets things walk). The relief goes in at the floor, where the
		// friction it cancels acts: applied at the centre of mass, friction at the base and the push at the centre made a
		// tipping couple of about mu x g x COM height, and tall crates cartwheeled down the hold (3c test, 0 ms).
		// Both fade out smoothly over the top of the speed band instead of switching off at the cap (on/off pulses).
		if (ShakeEnvelope > 0.f)
		{
			const float SpeedScale = ShipVolumeSpeedTaper(FVector::DotProduct(Velocity, PushDir), Shake.AftMaxSpeedCmS);
			const float Strength = Gravity * ShakeEnvelope * SpeedScale;
			Accel += PushDir * (Shake.AftAccelG * Strength);
			BaseAccel += PushDir * (Shake.FloorGripRelief * ShipVolumeBodyFriction(Body) * Strength);
		}

		// Draft: toward the doorway, leaning out through it, fading with distance (only the hold's air while bulkhead A is sealed)
		if (DraftAccelG > 0.f && (!bDraftHoldOnly || TTMEvaAccess::IsInAirlockRoom(this, Centre)))
		{
			const FVector ToDoor = Doorway - Centre;
			const float Distance = ToDoor.Size();
			// The jettison's whole-hold pull is for the hold only (with the interlock open the cabin keeps the fade). It
			// steers along the hold's open lane: straight at the door, a crate behind the luggage rack's aft end (C-03 at
			// x 22-64) or the cart (x 140) jammed against the rack and stayed aboard.
			const bool bWholeHold = bDraftJettisonBurst && (bDraftHoldOnly || TTMEvaAccess::IsInAirlockRoom(this, Centre));
			// Then around anything it can't push (a strapped crate on the lane's tie-downs, the hull, the rack's corner)
			const FVector Direction = bWholeHold
				? ShipVolumeJettisonClearDirection(GetWorld(), Body,
					ShipVolumeJettisonDirection(Centre, Doorway, Outward, DraftTuning.JettisonLaneOffsetCm, DraftTuning.JettisonLookAheadCm))
				: (ToDoor.GetSafeNormal() + Outward * DraftTuning.OutwardBias).GetSafeNormal();
			if (!Direction.IsNearlyZero())
			{
				const float MaxSpeed = bWholeHold ? DraftTuning.JettisonMaxSpeedCmS : DraftTuning.MaxSpeedCmS;
				const float SpeedScale = ShipVolumeSpeedTaper(FVector::DotProduct(Velocity, Direction), MaxSpeed);
				const float FarScale = bWholeHold ? DraftTuning.HoldBurstFarScale : DraftTuning.FarScale;
				const float Falloff = FMath::Lerp(1.f, FarScale, FMath::Clamp(Distance / DraftTuning.RangeCm, 0.f, 1.f));
				// An acceleration (AddForce with bAccelChange below): a 120 kg crate goes like a 10 kg one
				Accel += Direction * (DraftAccelG * Gravity * Falloff * SpeedScale);
				// Hold burst: cancel the floor friction at the base (where it acts), so the burst slides a crate toward the
				// door instead of only tipping it over its bottom edge (see the launch rumble's FloorGripRelief). Applied as
				// a force x mass below, so it is mass independent too.
				if (bWholeHold && DraftTuning.HoldBurstGripRelief > 0.f)
				{
					const FVector Flat = Direction.GetSafeNormal2D();
					BaseAccel += Flat * (DraftTuning.HoldBurstGripRelief * ShipVolumeBodyFriction(Body) * Gravity * SpeedScale);
				}
			}
		}

		// F2 felt motion: the tilted cabin's downhill push (and throttle fore/aft). Most of it at floor level with grip
		// relief like the launch rumble, a share at the centre of mass so tall things lean. A body that cannot beat its
		// own friction with it is left alone (and stays asleep), so a gentle bank moves only the cart and loose cups.
		if (bNavFelt)
		{
			const float Friction = ShipVolumeBodyFriction(Body);
			const float ReliefG = NavSlide * NavFeltTuning.SlideGripRelief * Friction;
			const bool bCanSlide = NavFeltG + ReliefG > Friction;
			if (bCanSlide || Velocity.SizeSquared() > FMath::Square(5.f))
			{
				const float SpeedScale = ShipVolumeSpeedTaper(FVector::DotProduct(Velocity, NavDir), NavFeltTuning.MaxSlideSpeedCmS);
				Accel += NavPush * (NavFeltTuning.TipShare * SpeedScale);
				BaseAccel += NavPush * ((1.f - NavFeltTuning.TipShare) * SpeedScale) + NavDir * (ReliefG * Gravity * SpeedScale);
				++NavPushed;
			}
		}

		const bool bPush = !Accel.IsNearlyZero() || !BaseAccel.IsNearlyZero();
		if (!Body->IsAnyRigidBodyAwake())
		{
			if (!bPush && !bJolt)
			{
				continue;	// asleep and nothing to do: let it sleep
			}
			Body->WakeAllRigidBodies();
		}
		if (!Accel.IsNearlyZero())
		{
			// Acceleration change: mass independent (a 120 kg crate slides like a 10 kg one)
			Body->AddForce(Accel * Scale, NAME_None, true);
		}
		if (!BaseAccel.IsNearlyZero())
		{
			// No acceleration-change variant at a location: scale by mass. Lowest point of the body, under its centre.
			const FVector BasePoint(Centre.X, Centre.Y, Body->Bounds.Origin.Z - Body->Bounds.BoxExtent.Z);
			Body->AddForceAtLocation(BaseAccel * (Scale * Body->GetMass()), BasePoint);
		}
		if (bJolt)
		{
			Body->AddImpulse(JoltDeltaV * Scale, NAME_None, true);
		}

		// Tumble guard while the ship moves: extra angular damping and a spin cap. Crates still slide, hop and can tip
		// onto a side; they don't cartwheel. (The cart's own upright drive keeps it flat as before.)
		const FShipShakeParams& Spin = NetState.bShaking ? Shake : LaunchShakeTuning;
		FVector AngularVelocity = Body->GetPhysicsAngularVelocityInRadians();
		const float MaxSpin = FMath::DegreesToRadians(Spin.MaxAngularSpeedDegS);
		if (MaxSpin > 0.f && AngularVelocity.SizeSquared() > FMath::Square(MaxSpin))
		{
			AngularVelocity = AngularVelocity.GetClampedToMaxSize(MaxSpin);
			Body->SetPhysicsAngularVelocityInRadians(AngularVelocity);
			++SpinClampCount;
		}
		if (Spin.AngularDamping > 0.f && !AngularVelocity.IsNearlyZero(1.e-3f))
		{
			Body->AddTorqueInRadians(-AngularVelocity * (Spin.AngularDamping * Scale), NAME_None, true);
		}
		++Pushed;
	}
	PeakPushedBodies = FMath::Max(PeakPushedBodies, Pushed);
	NavFeltPushedBodies = NavPushed;
	NavFeltPeakBodies = FMath::Max(NavFeltPeakBodies, NavPushed);
}

// ---------------------------------------------------------------------------------------------------------------------
// Loose body guard (server): nothing sinks into or falls through the hull for good

bool AShipInteriorVolume::IsGuardEmbedded(const UPrimitiveComponent* Body) const
{
	const FLooseBodyGuard* Guard = Body ? GuardedBodies.Find(TWeakObjectPtr<UPrimitiveComponent>(const_cast<UPrimitiveComponent*>(Body))) : nullptr;
	return Guard && Guard->bEmbedded;
}

bool AShipInteriorVolume::ProbeBodyEmbedded(const UPrimitiveComponent* Body) const
{
	using namespace ShipInteriorVolumeLocal;

	const UWorld* World = GetWorld();
	FBox LocalBox;
	bool bBoxShaped = false;
	if (!World || !ShipVolumeBodyLocalBox(Body, LocalBox, bBoxShaped) || !bBoxShaped)
	{
		return false;	// only exact boxes: a probe from a hull's bounds would see a resting cup or cart as stuck
	}
	const FVector Half = LocalBox.GetExtent();
	const FVector Inset(FMath::Min(EmbeddedProbeInsetCm, Half.X * 0.3f), FMath::Min(EmbeddedProbeInsetCm, Half.Y * 0.3f),
		FMath::Min(EmbeddedProbeInsetCm, Half.Z * 0.3f));
	const FVector ProbeHalf = Half - Inset;
	if (ProbeHalf.GetMin() < 0.5f)
	{
		return false;
	}
	const FTransform& Transform = Body->GetComponentTransform();
	const FVector Centre = Transform.GetLocation() + Transform.GetRotation().RotateVector(LocalBox.GetCenter());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeEmbedProbe), false, Body->GetOwner());
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Centre, Transform.GetRotation(), FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeBox(ProbeHalf), Params);
	// Only hull that blocks this body counts: pawn-only walls (the rear door's PawnBlocker in space) and other static
	// shapes the body passes through are not "the hull"
	const ECollisionChannel BodyChannel = Body->GetCollisionObjectType();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Other = Overlap.GetComponent();
		if (Other && Other->GetCollisionResponseToChannel(BodyChannel) == ECR_Block
			&& Body->GetCollisionResponseToChannel(Other->GetCollisionObjectType()) == ECR_Block)
		{
			return true;
		}
	}
	return false;
}

FTransform AShipInteriorVolume::FindRescueTransform(const UPrimitiveComponent* Body, const FLooseBodyGuard& Guard, bool bUseSafe) const
{
	using namespace ShipInteriorVolumeLocal;

	const UWorld* World = GetWorld();
	const FTransform BoxTransform = Box ? Box->GetComponentTransform() : GetActorTransform();
	const FVector Extent = Box ? Box->GetUnscaledBoxExtent() : FVector(100.f);
	const float Top = BoxTransform.TransformPosition(FVector(0.f, 0.f, Extent.Z)).Z;
	const float Bottom = BoxTransform.TransformPosition(FVector(0.f, 0.f, -Extent.Z)).Z;

	FBox LocalBox(FVector(-10.f), FVector(10.f));
	bool bBoxShapedUnused = false;
	ShipVolumeBodyLocalBox(Body, LocalBox, bBoxShapedUnused);

	FTransform Target;
	if (bUseSafe && Guard.bHasSafe)
	{
		Target = Guard.SafeTransform;
		Target.AddToTranslation(FVector(0.f, 0.f, ShipVolumeGuardRescueLiftCm));
	}
	else
	{
		// The floor under the middle of the volume, upright, keeping the body's heading
		const FRotator Upright(0.f, Body->GetComponentRotation().Yaw, 0.f);
		const FVector Middle = BoxTransform.GetLocation();
		float FloorZ = Bottom;
		if (World)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeRescueFloor), false, Body->GetOwner());
			if (World->LineTraceSingleByObjectType(Hit, FVector(Middle.X, Middle.Y, Top - 5.f), FVector(Middle.X, Middle.Y, Bottom - 50.f),
				FCollisionObjectQueryParams(ECC_WorldStatic), Params))
			{
				FloorZ = Hit.ImpactPoint.Z;
			}
		}
		// Upright: the body's lowest point is LocalBox.Min.Z below its origin
		Target = FTransform(Upright, FVector(Middle.X, Middle.Y, FloorZ - LocalBox.Min.Z + ShipVolumeGuardRescueLiftCm),
			Body->GetComponentTransform().GetScale3D());
	}

	// Lift it clear of anything already there (another bag on the rack, a player), up to the volume top
	if (World)
	{
		FCollisionObjectQueryParams Blockers;
		Blockers.AddObjectTypesToQuery(ECC_WorldStatic);
		Blockers.AddObjectTypesToQuery(ECC_WorldDynamic);
		Blockers.AddObjectTypesToQuery(ECC_PhysicsBody);
		Blockers.AddObjectTypesToQuery(ECC_Pawn);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeRescueClear), false, Body->GetOwner());
		const FVector ClearHalf = (LocalBox.GetExtent() - FVector(1.f)).ComponentMax(FVector(0.5f));
		for (int32 Try = 0; Try < ShipVolumeGuardClearTries; ++Try)
		{
			const FVector Centre = Target.GetLocation() + Target.GetRotation().RotateVector(LocalBox.GetCenter());
			if (!World->OverlapAnyTestByObjectType(Centre, Target.GetRotation(), Blockers, FCollisionShape::MakeBox(ClearHalf), Params)
				|| Target.GetLocation().Z + ShipVolumeGuardClearStepCm > Top)
			{
				break;
			}
			Target.AddToTranslation(FVector(0.f, 0.f, ShipVolumeGuardClearStepCm));
		}
	}
	return Target;
}

void AShipInteriorVolume::RescueLooseBody(UPrimitiveComponent* Body, FLooseBodyGuard& Guard, const TCHAR* Why, double Now)
{
	using namespace ShipInteriorVolumeLocal;

	AActor* BodyActor = Body ? Body->GetOwner() : nullptr;
	if (!BodyActor)
	{
		return;
	}
	if (Now - Guard.LastRescueTime > ShipVolumeGuardRepeatSeconds)
	{
		Guard.RecentRescues = 0;
	}
	// First time: back where it last rested. Again within 10 s (that spot keeps failing): the cabin floor in the middle
	const bool bUseSafe = Guard.bHasSafe && Guard.RecentRescues == 0;
	const FVector From = Body->GetComponentLocation();
	const FTransform Target = FindRescueTransform(Body, Guard, bUseSafe);

	if (ACargoCrate* Crate = Cast<ACargoCrate>(BodyActor))
	{
		Crate->ResetToTransform(Target);	// zero velocity, wakes it, clients snap, no dent for the drop
	}
	else
	{
		Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		BodyActor->SetActorTransform(Target, false, nullptr, ETeleportType::ResetPhysics);
		Body->WakeAllRigidBodies();
		BodyActor->ForceNetUpdate();
	}

	++Guard.RecentRescues;
	++Guard.TotalRescues;
	++GuardRescueCount;
	Guard.LastRescueTime = Now;
	Guard.bEmbedded = false;
	Guard.EmbeddedSince = -1.0;
	Guard.bOutside = false;
	Guard.LastSeenInside = Now;
	Guard.LastInsideCom = Target.GetLocation();

	if (Guard.TotalRescues <= ShipVolumeGuardLoudRescues)
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Ship] Loose body guard: %s %s at %s; put back %s at %s (rescue %d for it, %d in all)%s"),
			*GetNameSafe(BodyActor), Why, *From.ToCompactString(), bUseSafe ? TEXT("where it last rested") : TEXT("on the cabin floor"),
			*Target.GetLocation().ToCompactString(), Guard.TotalRescues, GuardRescueCount,
			Guard.TotalRescues == ShipVolumeGuardLoudRescues ? TEXT("; further rescues of it are logged at Verbose") : TEXT(""));
	}
	else
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Loose body guard: %s %s; put back (rescue %d)"), *GetNameSafe(BodyActor), Why, Guard.TotalRescues);
	}
}

void AShipInteriorVolume::TickLooseBodyGuard(double Now)
{
	using namespace ShipInteriorVolumeLocal;

	if (!bLooseBodyGuard || Now < NextGuardTime || !Box)
	{
		return;
	}
	NextGuardTime = Now + LooseGuardIntervalSeconds;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// A scripted roll carries everything round the cabin on purpose: no rest spots, no rescues while it runs
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	float RollDeg = 0.f;
	if (Nav && Nav->GetScriptedRollAngleDeg(RollDeg))
	{
		for (TPair<TWeakObjectPtr<UPrimitiveComponent>, FLooseBodyGuard>& Pair : GuardedBodies)
		{
			Pair.Value.bEmbedded = false;
			Pair.Value.EmbeddedSince = -1.0;
			Pair.Value.bHasSafe = false;
		}
		return;
	}

	// Inside: note where each loose body rests, and whether it is stuck in the hull
	TArray<UPrimitiveComponent*> Inside;
	GatherLooseBodies(Inside);
	TSet<const UPrimitiveComponent*> SeenInside;
	int32 Probes = 0;
	for (UPrimitiveComponent* Body : Inside)
	{
		if (!Body || ShipVolumeIsHeld(Body) || !Body->IsGravityEnabled())
		{
			// Held: the holder has it (and it goes wherever they carry it). No gravity: someone else moves it.
			GuardedBodies.Remove(Body);
			continue;
		}
		SeenInside.Add(Body);
		FLooseBodyGuard& Guard = GuardedBodies.FindOrAdd(Body);
		Guard.LastSeenInside = Now;
		Guard.bOutside = false;
		Guard.LastInsideCom = Body->GetCenterOfMass();

		if (!Body->IsAnyRigidBodyAwake())
		{
			// Asleep = at rest, and nothing sinks while asleep
			Guard.bEmbedded = false;
			Guard.EmbeddedSince = -1.0;
			Guard.SafeTransform = Body->GetComponentTransform();
			Guard.bHasSafe = true;
			continue;
		}

		Guard.bEmbedded = Probes < ShipVolumeGuardMaxProbes && ProbeBodyEmbedded(Body);
		++Probes;
		if (Guard.bEmbedded)
		{
			if (Guard.EmbeddedSince < 0.0)
			{
				Guard.EmbeddedSince = Now;
			}
			else if (Now - Guard.EmbeddedSince >= EmbeddedRescueSeconds)
			{
				RescueLooseBody(Body, Guard, TEXT("stuck in the hull"), Now);
			}
			continue;
		}
		Guard.EmbeddedSince = -1.0;
		if (Body->GetPhysicsLinearVelocity().SizeSquared() < FMath::Square(ShipVolumeGuardRestSpeedCmS)
			&& Body->GetPhysicsAngularVelocityInDegrees().SizeSquared() < FMath::Square(ShipVolumeGuardRestSpinDegS))
		{
			Guard.SafeTransform = Body->GetComponentTransform();
			Guard.bHasSafe = true;
		}
	}

	// Gone from inside: through the hull (put back) or out of a door (left alone, forgotten after a while)
	const FTransform BoxTransform = Box->GetComponentTransform();
	const FVector Extent = Box->GetUnscaledBoxExtent();
	for (auto It = GuardedBodies.CreateIterator(); It; ++It)
	{
		UPrimitiveComponent* Body = It.Key().Get();
		if (!Body || !Body->GetOwner() || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body) || ShipVolumeIsHeld(Body))
		{
			It.RemoveCurrent();
			continue;
		}
		if (SeenInside.Contains(Body))
		{
			continue;
		}
		FLooseBodyGuard& Guard = It.Value();
		const FVector Com = Body->GetCenterOfMass();
		if (ContainsPoint(Com))
		{
			Guard.LastSeenInside = Now;	// inside but not gathered this time (e.g. no overlap reported): keep it
			continue;
		}

		const TCHAR* Why = nullptr;
		const FVector Local = BoxTransform.InverseTransformPosition(Com);
		const bool bWithinLength = FMath::Abs(Local.X) <= Extent.X;
		if (!Guard.bOutside && bWithinLength)
		{
			// Its first look outside, through the floor, the side walls or the roof (not the ends: the cabin goes on past
			// them, through hatches with sills): did the way out from its last spot inside cross the hull? A door is open.
			Guard.bOutside = true;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipVolumeGuardExit), false, Body->GetOwner());
			if (World->LineTraceSingleByObjectType(Hit, Guard.LastInsideCom, Com, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
			{
				Why = TEXT("went through the hull");
			}
		}
		Guard.bOutside = true;
		if (!Why)
		{
			// Under the cabin floor, inside its footprint: nothing gets there except through the floor
			if (bWithinLength && FMath::Abs(Local.Y) <= Extent.Y && Local.Z < -Extent.Z - BelowFloorRescueCm)
			{
				Why = TEXT("fell through the floor");
			}
		}
		if (Why)
		{
			RescueLooseBody(Body, Guard, Why, Now);
			continue;
		}
		if (Now - Guard.LastSeenInside > ShipVolumeGuardForgetSeconds)
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// F2 scripted full roll (every machine: the same angle from server time, so replicated bodies don't fight it)

void AShipInteriorVolume::TickScriptedRollGravity(float DeltaSeconds)
{
	using namespace ShipInteriorVolumeLocal;

	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	float RollDeg = 0.f;
	if (!Nav || !Nav->GetScriptedRollAngleDeg(RollDeg))
	{
		if (RollGravityBodies.Num() > 0)
		{
			RestoreRollGravity();
		}
		RollCandidates.Reset();
		return;
	}

	const double Now = GetMotionTime();
	if (Now >= NextRollRefreshTime || RollCandidates.Num() == 0)
	{
		NextRollRefreshTime = Now + ShipVolumeRollRefreshSeconds;
		TArray<UPrimitiveComponent*> Bodies;
		GatherLooseBodies(Bodies);	// secured bodies are left out: strapped cargo rolls with the ship
		if (Bodies.Num() > MaxPushedBodies)
		{
			Bodies.SetNum(MaxPushedBodies);
		}
		RollCandidates.Reset(Bodies.Num());
		for (UPrimitiveComponent* Body : Bodies)
		{
			RollCandidates.Add(Body);
		}
	}

	const UWorld* World = GetWorld();
	const float Gravity = World ? FMath::Abs(World->GetGravityZ()) : 980.f;
	const FVector GravityDir = Nav->GetCabinGravityDirection(RollDeg);
	const float MaxSpeed = Nav->GetFeltTuning().ScriptedRollMaxBodySpeedCmS;

	// Bodies that left the cabin (or got secured or picked up) get world gravity back
	for (int32 Index = RollGravityBodies.Num() - 1; Index >= 0; --Index)
	{
		UPrimitiveComponent* Body = RollGravityBodies[Index].Get();
		if (!Body)
		{
			RollGravityBodies.RemoveAtSwap(Index);
			continue;
		}
		if (!Body->IsSimulatingPhysics() || !ContainsPoint(Body->GetCenterOfMass()) || ShipVolumeIsSecured(Body) || ShipVolumeIsHeld(Body))
		{
			Body->SetEnableGravity(true);
			RollGravityBodies.RemoveAtSwap(Index);
		}
	}

	int32 Clamped = 0;
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : RollCandidates)
	{
		UPrimitiveComponent* Body = Entry.Get();
		if (!Body || !Body->IsSimulatingPhysics() || ShipVolumeIsSecured(Body) || ShipVolumeIsHeld(Body) || !ContainsPoint(Body->GetCenterOfMass()))
		{
			continue;
		}
		if (Body->IsGravityEnabled())
		{
			Body->SetEnableGravity(false);
			RollGravityBodies.AddUnique(Body);
		}
		Body->WakeAllRigidBodies();
		Body->AddForce(GravityDir * Gravity, NAME_None, true);
		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		if (Velocity.SizeSquared() > FMath::Square(MaxSpeed))
		{
			Body->SetPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(MaxSpeed));
			++Clamped;
		}
	}
	if (Clamped > 0)
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[Ship] Scripted roll: %d bod%s clamped to %.0f cm/s"), Clamped, Clamped == 1 ? TEXT("y") : TEXT("ies"), MaxSpeed);
	}
}

void AShipInteriorVolume::RestoreRollGravity()
{
	int32 Restored = 0;
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : RollGravityBodies)
	{
		if (UPrimitiveComponent* Body = Entry.Get())
		{
			Body->SetEnableGravity(true);
			Body->WakeAllRigidBodies();
			++Restored;
		}
	}
	RollGravityBodies.Reset();
	if (Restored > 0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Ship] Scripted roll over: world gravity back on for %d bod%s"), Restored, Restored == 1 ? TEXT("y") : TEXT("ies"));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Camera (every machine with local players; cosmetic)

float AShipInteriorVolume::ComputeCameraScale(double Now) const
{
	float Scale = 0.f;
	if (NetState.bShaking)
	{
		const FShipShakeParams& Shake = NetState.Shake;
		Scale += ComputeShakeEnvelope(Shake, Now - NetState.ShakeStartServerTime) * Shake.Intensity * Shake.CameraShakeScale;
	}
	if (NetState.bDrafting && !IsDraftQuietByVent(Now))
	{
		const bool bInBurst = NetState.bDraftBurst && Now - NetState.DraftStartServerTime < DraftTuning.BurstSeconds;
		Scale += bInBurst ? DraftTuning.CameraBurstScale : DraftTuning.CameraSteadyScale;
	}
	// F2: hard manoeuvres rumble (every machine, from the replicated nav state)
	if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		Scale += Nav->GetCameraFeltShake();
	}
	return Scale;
}

void AShipInteriorVolume::UpdateLocalCameraShakes(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Jolt kicks: react to a changed count, but not to the count a late joiner first receives
	const int32 JoltCount = NetState.JoltCount;
	if (LastSeenJoltCount >= 0 && JoltCount != LastSeenJoltCount)
	{
		CameraKick = FMath::Max(CameraKick, NetState.LastJoltCameraScale * CameraJoltKickScale);
	}
	LastSeenJoltCount = JoltCount;
	CameraKick = FMath::Max(0.f, CameraKick - DeltaSeconds * (CameraJoltKickScale / CameraJoltDecaySeconds));

	const float Scale = ComputeCameraScale(GetMotionTime()) + CameraKick;
	const bool bWantShake = Scale > 0.001f && CameraShakeClass;

	// Nothing running and nothing wanted: done
	if (!bWantShake && LocalShakes.Num() == 0)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager)
		{
			continue;
		}
		FLocalShake* Entry = LocalShakes.FindByPredicate([PC](const FLocalShake& Item) { return Item.Controller.Get() == PC; });
		if (!Entry)
		{
			if (!bWantShake)
			{
				continue;
			}
			Entry = &LocalShakes.AddDefaulted_GetRef();
			Entry->Controller = PC;
		}

		UCameraShakeBase* Instance = Entry->Instance.Get();
		const bool bInstanceLive = Instance && Instance->IsActive() && Instance->GetCameraManager() == PC->PlayerCameraManager;
		if (bWantShake)
		{
			if (!bInstanceLive)
			{
				Entry->Instance = PC->PlayerCameraManager->StartCameraShake(CameraShakeClass, Scale);
			}
			else
			{
				Instance->ShakeScale = Scale;
			}
		}
		else if (bInstanceLive)
		{
			PC->PlayerCameraManager->StopCameraShake(Instance, true);
			Entry->Instance = nullptr;
		}
	}

	// Forget controllers that left, and entries with no shake once nothing is wanted
	LocalShakes.RemoveAll([bWantShake](const FLocalShake& Item)
	{
		return !Item.Controller.IsValid() || (!bWantShake && !Item.Instance.IsValid());
	});
}
