// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/CargoCrate.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/ShipInteriorVolume.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Passengers/PassengerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/IConsoleManager.h"
#include "PhysicsPublic.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsReplicationInterface.h"
#include "CollisionQueryParams.h"

DEFINE_LOG_CATEGORY(LogCargoPhysics);

namespace CargoCrateLocal
{
	/** Tuning aid for hard impact thresholds: logs every evaluated knock (server). */
	static int32 GCargoCrateImpactDebug = 0;
	static FAutoConsoleVariableRef CVarCargoCrateImpactDebug(
		TEXT("cargo.Crate.ImpactDebug"),
		GCargoCrateImpactDebug,
		TEXT("1 = log every crate knock of at least 100 cm/s (counted or not, and why) on the server, for tuning the hard ")
		TEXT("impact (dent) thresholds. 0 = only hard impacts are logged (default)."),
		ECVF_Default);


	/** bDentWhenToppled: standing means its up axis within 20 degrees of vertical; fallen over means past 60 degrees. */
	constexpr double CargoCrateToppleArmUpZ = 0.94;
	constexpr double CargoCrateToppleFallenUpZ = 0.5;

	/** After a topple (dent or not), knocks are part of it for at least CargoCrateToppleLandingMinSeconds, then until it
	 *  settles (under 40 cm/s and 30 deg/s for 0.3 s), for at most CargoCrateToppleLandingMaxSeconds. A loose clock still
	 *  sliding in the launch shove counts again after it. The minimum: the clock "settled" against a passenger seat 0.4 s
	 *  after its topple and the cruise jolts knocked it on the seat again at once (472 cm/s with the x10, headless). */
	constexpr double CargoCrateToppleLandingMinSeconds = 1.5;
	/** A knock while it tips (past CargoCrateToppleTippingUpZ) this soon (s) after a dent is part of that fall (the clock
	 *  hit a seat at 491 cm/s and toppled 0.8 s later, headless at 120 Hz). */
	constexpr double CargoCrateToppleFallSeconds = 1.0;
	/** One shove, one dent (bDentWhenToppled): after a dent the crate's own slide or fall into anything is the same crash
	 *  until it has stood upright and still (CargoCrateToppleSettledCmS / DegS) this long, or is picked up or strapped.
	 *  2P round: the clock by the rear door dented on the door latch 2.8 s into the launch and again on toppling (more
	 *  than a second later), or toppled and then slid on into a fixture (771 cm/s with the launch's x10) after its
	 *  landing window had closed. */
	constexpr float CargoCrateShoveRestSeconds = 1.0f;
	/** Tipping: its up axis this far over (cos 20 degrees). */
	constexpr double CargoCrateToppleTippingUpZ = 0.94;
	constexpr double CargoCrateToppleLandingMaxSeconds = 2.5;
	constexpr float CargoCrateToppleSettledCmS = 40.f;
	constexpr float CargoCrateToppleSettledDegS = 30.f;
	constexpr float CargoCrateToppleSettleSeconds = 0.3f;
	/** A long body (lying flat, its long side at least CargoCrateSmoothEdgeMinCm and this many times its short) slides
	 *  with smooth edge collisions: the canoe's corner caught the joint between two hull floor meshes at y -800 and
	 *  stopped dead from 250 cm/s (jettison headless tests at 120 Hz, 14d). Chaos calls it expensive, so only big ones
	 *  (the canoe), not the tools. */
	constexpr double CargoCrateSmoothEdgeAspect = 2.0;
	constexpr double CargoCrateSmoothEdgeMinCm = 150.0;

	/** Debug log floor for cargo.Crate.ImpactDebug (cm/s). */
	constexpr float CargoCrateImpactDebugMinCmS = 100.f;

	/** The teleport grace never hides a clean fall: this long after the teleport (s), past any depenetration pop. */
	constexpr double CargoCrateCleanFallMinSeconds = 0.3;
	/** ...and only a real drop: at least this high (cm, judged from the landing speed). The debug CargoToHold /
	 *  CargoToZone place crates ~92 cm up, and the Fragile C-03 (threshold 300) dented on that settle at 421 cm/s. */
	constexpr double CargoCrateCleanFallMinDropCm = 200.0;

	/** Inside the after-teleport grace: true if this knock is a plain fall since the teleport (mostly downward, and no
	 *  faster than gravity alone could make it in that time), so it counts. A depenetration pop is sideways or upward, or
	 *  faster than the fall time explains. The berth drop test (m14c_fret: placed 5 m up) landed at 0.97 s, inside the
	 *  1 s grace, and was never counted. */
	bool CargoCrateIsCleanFall(const FVector& PreStepVelocity, double SecondsSinceTeleport, float Gravity)
	{
		if (SecondsSinceTeleport < CargoCrateCleanFallMinSeconds)
		{
			return false;
		}
		const double Down = -PreStepVelocity.Z;
		if (Down <= 0.0 || PreStepVelocity.Size2D() > 0.5 * Down
			|| FMath::Square(Down) < 2.0 * Gravity * CargoCrateCleanFallMinDropCm)
		{
			return false;
		}
		return PreStepVelocity.Size() <= Gravity * SecondsSinceTeleport * 1.1 + 50.0;
	}

	/** A pair reported again within this many frames is the same contact (resting, sliding, pushed), not a new knock. */
	constexpr uint64 CargoCrateContactMemoryFrames = 3;

	/** Contact memory entries older than this (frames) are dropped. */
	constexpr uint64 CargoCrateContactForgetFrames = 30;

	/** Rest check: a pawn this close (cm) to the crate's box counts as in the way of a snap. */
	constexpr float CargoCratePawnClearanceCm = 3.f;

	/** R3 set-down mark states (ACargoCrate::SetDownState). */
	enum class ECargoSetDown : uint8 { None, Dropped, Settling, Set };

	/** Dropped by hand and not landed (or come to rest) within this long (s): it went somewhere odd; no mark. */
	constexpr double CargoCrateSetDownFallMaxSeconds = 3.0;

	/** Landed softly but still sliding or rocking this long (s): no mark (a crate on a slope never latches anyway). */
	constexpr double CargoCrateSetDownSettleMaxSeconds = 6.0;

	/** At rest (under this speed, cm/s, and SetDownRestDegS) for this long (s): a soft landing, or a crate let go
	 *  already touching the floor, becomes Set. The same 20 cm/s as ATieDownPoint::MaxStrapSpeedCmS. */
	constexpr float CargoCrateSetDownRestCmS = 20.f;
	constexpr float CargoCrateSetDownRestSeconds = 0.15f;

	const TCHAR* CargoCrateSetDownName(uint8 State)
	{
		static const TCHAR* const Names[] = { TEXT("none"), TEXT("dropped"), TEXT("settling"), TEXT("SET DOWN") };
		return Names[FMath::Min<uint8>(State, 3)];
	}

	/** True if any pawn's capsule touches the crate's box placed at Location / Rotation (plus the clearance). */
	bool CargoCratePawnOverlapsAt(const UWorld* World, const UPrimitiveComponent* Mesh, const FVector& Location, const FQuat& Rotation)
	{
		if (!World || !Mesh)
		{
			return false;
		}
		const FBoxSphereBounds LocalBounds = Mesh->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, Mesh->GetComponentScale()));
		const FVector Center = Location + Rotation.RotateVector(LocalBounds.Origin);
		const FCollisionShape Box = FCollisionShape::MakeBox(LocalBounds.BoxExtent + FVector(CargoCratePawnClearanceCm));
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(CargoCrateRestSnapPawnCheck), false, Mesh->GetOwner());
		return World->OverlapAnyTestByObjectType(Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn), Box, Params);
	}
}

ACargoCrate::ACargoCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;	// server only, see BeginPlay
	PrimaryActorTick.TickInterval = 0.1f;			// safety clamps only

	BumpSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_CrateBump.SFX_CrateBump")));

	CrateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrateMesh"));
	RootComponent = CrateMesh;
	CrateMesh->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	CrateMesh->BodyInstance.bSimulatePhysics = true;
	CrateMesh->SetCanEverAffectNavigation(false);
	CrateMesh->SetGenerateOverlapEvents(false);

	Grabbable = CreateDefaultSubobject<UGrabbableComponent>(TEXT("Grabbable"));

	bReplicates = true;
	SetReplicatingMovement(true);
}

void ACargoCrate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyPhysicsSettings();
}

void ACargoCrate::ApplyPhysicsSettings()
{
	if (!CrateMesh)
	{
		return;
	}
	CrateMesh->SetMassOverrideInKg(NAME_None, MassKg, true);
	CrateMesh->SetLinearDamping(LinearDamping);
	CrateMesh->SetAngularDamping(AngularDamping);
	if (PhysicalMaterial)
	{
		CrateMesh->SetPhysMaterialOverride(PhysicalMaterial);
	}
	CrateMesh->BodyInstance.SetMaxDepenetrationVelocity(MaxDepenetrationSpeedCmS);
	CrateMesh->BodyInstance.SetMaxAngularVelocityInRadians(FMath::DegreesToRadians(MaxAngularSpeedDegS), false, true);
	if (WantsContinuousCollision())
	{
		CrateMesh->SetUseCCD(true);
	}

	// Design call (stage 2): walking never climbs a crate. A client's copy of a pushed crate is not where the server's
	// is, so a step-up on one side only put the client 40+ cm up on a jammed crate and gave 108-176 cm corrections.
	// You can still jump onto a crate's flat top (see UToTheMoonCharacterMovementComponent::IsWalkable). Set in code so a
	// Blueprint value cannot turn it back on.
	CrateMesh->CanCharacterStepUpOn = ECB_No;
}

void ACargoCrate::ApplyCenterOfMass()
{
	if (!bOverrideCenterOfMass || !CrateMesh || !CrateMesh->BodyInstance.IsValidBodyInstance())
	{
		return;
	}
	// COMNudge moves the shapes' own centre in the mesh's unscaled space (the engine scales it with the component):
	// measure where it is now, take off the nudge already in, and nudge from there to the target
	const FTransform& Transform = CrateMesh->GetComponentTransform();
	const FVector Scale = Transform.GetScale3D();
	const FVector NowLocal = Transform.GetRotation().UnrotateVector(CrateMesh->GetCenterOfMass() - Transform.GetLocation());
	const FVector ShapesLocal = NowLocal - FVector(CrateMesh->BodyInstance.COMNudge) * Scale;
	const FVector TargetLocal = CenterOfMassCm * Scale;
	FVector Nudge = (TargetLocal - ShapesLocal) / Scale.ComponentMax(FVector(UE_KINDA_SMALL_NUMBER));
	CrateMesh->SetCenterOfMass(Nudge);
	FVector AfterLocal = Transform.GetRotation().UnrotateVector(CrateMesh->GetCenterOfMass() - Transform.GetLocation());
	// The engine's nudge space is not always the scaled mesh space (welded shapes: about unscaled), but it is linear per
	// axis: correct by the measured gain once
	FVector Corrected = Nudge;
	bool bCorrect = false;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const double Moved = AfterLocal[Axis] - ShapesLocal[Axis];
		if (FMath::Abs(Nudge[Axis]) > 0.1 && FMath::Abs(Moved) > 0.01 && FMath::Abs(AfterLocal[Axis] - TargetLocal[Axis]) > 0.25)
		{
			Corrected[Axis] = Nudge[Axis] * (TargetLocal[Axis] - ShapesLocal[Axis]) / Moved;
			bCorrect = true;
		}
	}
	if (bCorrect)
	{
		Nudge = Corrected;
		CrateMesh->SetCenterOfMass(Nudge);
		AfterLocal = Transform.GetRotation().UnrotateVector(CrateMesh->GetCenterOfMass() - Transform.GetLocation());
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s: centre of mass %s (the shapes' own %s, nudge %s)%s"), *GetName(),
		*AfterLocal.ToCompactString(), *ShapesLocal.ToCompactString(), *Nudge.ToCompactString(),
		FVector::Dist(AfterLocal, TargetLocal) > 1.0 ? TEXT(" NOT AT TARGET") : TEXT(""));
}

bool ACargoCrate::CanStrapInPose(const FVector& HoldAxis, FText& OutReason) const
{
	if (StrapAlongHoldMaxDeg <= 0.f || !CrateMesh)
	{
		return true;
	}
	// Its long side: the mesh's longest local axis (the canoe's X)
	const FBoxSphereBounds Local = CrateMesh->CalcLocalBounds();
	const FVector Extent = Local.BoxExtent * GetActorScale3D().GetAbs();
	const FQuat Rotation = CrateMesh->GetComponentQuat();
	const FVector LongAxis = Extent.X >= Extent.Y && Extent.X >= Extent.Z ? Rotation.GetAxisX()
		: (Extent.Y >= Extent.Z ? Rotation.GetAxisY() : Rotation.GetAxisZ());
	const FVector Flat = FVector(LongAxis.X, LongAxis.Y, 0.0);
	const FVector Hold = FVector(HoldAxis.X, HoldAxis.Y, 0.0).GetSafeNormal();
	// Lying: the long side within 30 degrees of level (on end it is never "along" anything)
	const bool bLying = Flat.Size() >= FMath::Cos(FMath::DegreesToRadians(30.0));
	const double Along = Hold.IsNearlyZero() ? 1.0 : FMath::Abs(FVector::DotProduct(Flat.GetSafeNormal(), Hold));
	if (bLying && Along >= FMath::Cos(FMath::DegreesToRadians(StrapAlongHoldMaxDeg)))
	{
		return true;
	}
	OutReason = NSLOCTEXT("CargoCrate", "StrapAlongHold", "[Ship] Lay it along the hold to strap it.");
	return false;
}

void ACargoCrate::BeginPlay()
{
	Super::BeginPlay();

	// The bump sound is loaded up front (never from disk mid-knock); a dedicated server plays nothing
	if (GetNetMode() != NM_DedicatedServer && !BumpSound.IsNull())
	{
		LoadedBumpSound = BumpSound.LoadSynchronous();
	}

	ApplyPhysicsSettings();
	ApplyCenterOfMass();
	SpawnTransform = GetActorTransform();
	if (CrateMesh)
	{
		const FVector Extent = CrateMesh->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, CrateMesh->GetComponentScale())).BoxExtent;
		const double Long = FMath::Max3(Extent.X, Extent.Y, Extent.Z);
		const double Short = FMath::Max(FMath::Min(Extent.X, Extent.Y), 1.0);
		if (FMath::Max(Extent.X, Extent.Y) == Long && Long / Short >= CargoCrateLocal::CargoCrateSmoothEdgeAspect
			&& Long * 2.0 >= CargoCrateLocal::CargoCrateSmoothEdgeMinCm)
		{
			CrateMesh->BodyInstance.SetSmoothEdgeCollisionsEnabled(true);
			UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s: long (%.0f x %.0f cm), smooth edge collisions on"), *GetName(), Long * 2.0, Short * 2.0);
		}
	}

	// Stage 14d: a two-person lift (crate type bTwoPersonLift) needs two holders to lift, whatever it weighs (every
	// machine: the owning client predicts its carry)
	if (Grabbable)
	{
		const UCargoItemComponent* LiftItem = FindComponentByClass<UCargoItemComponent>();
		if (LiftItem && LiftItem->CrateType && LiftItem->CrateType->bTwoPersonLift)
		{
			Grabbable->RequireHoldersToLift(2);
		}
	}

	// Server: safety clamps. Clients: rest check against the server's copy (UpdateClientRestCheck).
	SetActorTickEnabled(true);

	if (HasAuthority())
	{
		if (bStartSecured)
		{
			SetSecured(true);
		}

		// Hard impacts (server only): threshold from the crate type, teleports, grabs. No dents while it settles at spawn.
		ResolveHardImpactThreshold();
		if (CrateMesh)
		{
			TransformUpdatedHandle = CrateMesh->TransformUpdated.AddUObject(this, &ACargoCrate::OnCrateTransformUpdated);

			// Passenger knocks (stage 13) need the hit events and the per-frame velocity snapshot on every crate, also a
			// type with hard impacts off
			if (!CrateMesh->BodyInstance.bNotifyRigidBodyCollision)
			{
				CrateMesh->SetNotifyRigidBodyCollision(true);
			}
			SetActorTickInterval(0.f);
		}
		if (Grabbable)
		{
			Grabbable->OnHoldersChanged.AddDynamic(this, &ACargoCrate::OnHoldersChangedForImpacts);
			LastSeenHolderCount = Grabbable->GetNumHolders();
		}
		IgnoreHardImpactsFor(HardImpactIgnoreAfterTeleportSeconds);
	}
	else if (SecuredState.bSecured)
	{
		// The lock replicated before BeginPlay (late join): its OnRep may have run before the body was ready
		ApplySecuredState();
	}
}

void ACargoCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Every machine: a lock glide (the seated plate pulled onto its hole) plays frame by frame
	UpdateLockGlide();

	// Every machine: never simulate without physics collision (hidden with an exterior: it would fall forever)
	UpdateNoCollisionHold();

	if (!HasAuthority())
	{
		UpdateClientRestCheck();
		return;
	}

	// Stability guard: clamp runaway speed (huge impulses, constraint fights) and say so
	if (CrateMesh && CrateMesh->IsSimulatingPhysics())
	{
		const FVector Velocity = CrateMesh->GetPhysicsLinearVelocity();
		if (Velocity.SizeSquared() > FMath::Square(MaxLinearSpeedCmS))
		{
			CrateMesh->SetPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(MaxLinearSpeedCmS));
			// Say what state it was in, so a spike can be traced (the grab and shove code should keep crates well under this).
			// Rate limited: a body in free fall is clamped every frame, one line every few seconds is enough
			++SpeedClampsSinceLog;
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			if (Now - LastSpeedClampLogTime >= 3.0)
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[Crate] %s speed %.0f cm/s clamped to %.0f (%d holders, %d clamp(s) since the last line) at %s"),
					*GetName(), Velocity.Size(), MaxLinearSpeedCmS, Grabbable ? Grabbable->GetNumHolders() : 0, SpeedClampsSinceLog,
					*GetActorLocation().ToCompactString());
				LastSpeedClampLogTime = Now;
				SpeedClampsSinceLog = 0;
			}
		}
	}

	// After the clamp: what this frame's physics step starts from (hard impacts)
	SnapshotPreStepVelocity();

	UpdateToppleDent();

	// R3: the set-down mark (after the snapshot: this frame's landing reads it)
	UpdateSetDownMark(DeltaSeconds);
}

void ACargoCrate::UpdateToppleDent()
{
	using namespace CargoCrateLocal;

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (ToppleLandingUntil > 0.0)
	{
		// After a topple dent its landing (and the bounce, the roll onto its face) is the same crash: absorbed until it
		// settles or CargoCrateToppleLandingMaxSeconds have passed (14d editor round: the clock dented again 0.67 s
		// later, 1,136 cm/s against the floor with the launch's x10)
		const bool bSettled = CrateMesh && CrateMesh->GetPhysicsLinearVelocity().SizeSquared() < FMath::Square(CargoCrateToppleSettledCmS)
			&& CrateMesh->GetPhysicsAngularVelocityInDegrees().SizeSquared() < FMath::Square(CargoCrateToppleSettledDegS);
		ToppleSettledSeconds = bSettled ? ToppleSettledSeconds + GetWorld()->GetDeltaSeconds() : 0.f;
		const bool bSettledLongEnough = ToppleSettledSeconds >= CargoCrateToppleSettleSeconds
			&& Now >= ToppleLandingUntil - (CargoCrateToppleLandingMaxSeconds - CargoCrateToppleLandingMinSeconds);
		if (Now >= ToppleLandingUntil || bSettledLongEnough || IsHeld() || SecuredState.bSecured)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s: its topple is over (%s); knocks count again"), *GetName(),
				Now >= ToppleLandingUntil ? TEXT("time") : (bSettledLongEnough ? TEXT("settled") : TEXT("picked up or strapped")));
			ToppleLandingUntil = -1.0;
		}
	}
	if (bShoveDented)
	{
		const bool bStill = CrateMesh && GetActorUpVector().Z >= CargoCrateToppleArmUpZ
			&& CrateMesh->GetPhysicsLinearVelocity().SizeSquared() < FMath::Square(CargoCrateToppleSettledCmS)
			&& CrateMesh->GetPhysicsAngularVelocityInDegrees().SizeSquared() < FMath::Square(CargoCrateToppleSettledDegS);
		ShoveStillSeconds = bStill ? ShoveStillSeconds + GetWorld()->GetDeltaSeconds() : 0.f;
		if (ShoveStillSeconds >= CargoCrateShoveRestSeconds || IsHeld() || SecuredState.bSecured)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s: its shove is over (%s); its own knocks count again"), *GetName(),
				ShoveStillSeconds >= CargoCrateShoveRestSeconds ? TEXT("stood still") : TEXT("picked up or strapped"));
			bShoveDented = false;
		}
	}
	if (!bDentWhenToppled || ActiveHardImpactThresholdCmS <= 0.f || !CrateMesh || !CrateMesh->IsSimulatingPhysics()
		|| SecuredState.bSecured || IsHeld())
	{
		bToppleArmed = false;	// carried or strapped: it is never "falling over"
		return;
	}
	const double UpZ = GetActorUpVector().Z;
	if (UpZ >= CargoCrateToppleArmUpZ)
	{
		bToppleArmed = true;
		return;
	}
	if (!bToppleArmed || UpZ >= CargoCrateToppleFallenUpZ)
	{
		return;
	}
	// It stood and now lies past 60 degrees: one dent, unless a knock in the same shove already made one (it slid into the
	// door latch, then fell) or it was just teleported or grabbed
	bToppleArmed = false;
	ToppleLandingUntil = Now + CargoCrateToppleLandingMaxSeconds;
	ToppleSettledSeconds = 0.f;
	if (Now < HardImpactIgnoreUntil || bShoveDented || Now - LastHardImpactTime < HardImpactCooldownSeconds)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s toppled over (already dented in this shove, %.2f s ago, or in its grace time)"), *GetName(),
			Now - LastHardImpactTime);
		return;
	}
	// How hard: its top's speed (spin x height), at least the threshold
	const float Height = 2.f * CrateMesh->Bounds.BoxExtent.Z;
	const float TopSpeed = CrateMesh->GetPhysicsAngularVelocityInRadians().Size() * Height;
	const float Counted = FMath::Max(TopSpeed, ActiveHardImpactThresholdCmS);
	LastHardImpactTime = Now;
	const UCargoItemComponent* Item = FindComponentByClass<UCargoItemComponent>();
	const FString Label = (Item && !Item->ManifestId.IsNone()) ? FString::Printf(TEXT("%s (%s)"), *Item->ManifestId.ToString(), *GetName()) : GetName();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s HARD IMPACT %.0f cm/s: toppled over (top %.0f cm/s), threshold %.0f"), *Label, Counted,
		TopSpeed, ActiveHardImpactThresholdCmS);
	bShoveDented = true;
	ShoveStillSeconds = 0.f;
	OnHardImpact.Broadcast(this, Counted);
}

// ---------------------------------------------------------------------------------------------------------------------
// Hard impacts (server only, Docs/ArrivalUnload_Plan.md section 4)

bool ACargoCrate::WantsContinuousCollision() const
{
	if (bContinuousCollision)
	{
		return true;
	}
	const UCargoItemComponent* Item = FindComponentByClass<UCargoItemComponent>();
	const UCargoCrateType* Type = Item ? Item->CrateType.Get() : nullptr;
	return Type && Type->bIsLuggage;
}

void ACargoCrate::ResolveHardImpactThreshold()
{
	float Threshold = HardImpactThresholdOverrideCmS;
	if (Threshold <= 0.f)
	{
		const UCargoItemComponent* Item = FindComponentByClass<UCargoItemComponent>();
		const UCargoCrateType* Type = Item ? Item->CrateType.Get() : nullptr;
		Threshold = Type ? Type->HardImpactThresholdCmS : 0.f;
	}
	SetHardImpactThresholdCmS(Threshold);
}

void ACargoCrate::SetHardImpactThresholdCmS(float ThresholdCmS)
{
	if (!HasAuthority())
	{
		return;
	}
	ActiveHardImpactThresholdCmS = FMath::Max(ThresholdCmS, 0.f);
	if (ActiveHardImpactThresholdCmS > 0.f)
	{
		// Hit events on (never switched off here: a Blueprint may want them for sounds), and a snapshot every frame
		if (CrateMesh && !CrateMesh->BodyInstance.bNotifyRigidBodyCollision)
		{
			CrateMesh->SetNotifyRigidBodyCollision(true);
		}
		SetActorTickInterval(0.f);
	}
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s hard impacts: %s"), *GetName(),
		ActiveHardImpactThresholdCmS > 0.f ? *FString::Printf(TEXT("from %.0f cm/s"), ActiveHardImpactThresholdCmS) : TEXT("off"));
}

void ACargoCrate::IgnoreHardImpactsFor(float Seconds)
{
	const UWorld* World = GetWorld();
	if (!HasAuthority() || !World || Seconds <= 0.f)
	{
		return;
	}
	HardImpactIgnoreUntil = FMath::Max(HardImpactIgnoreUntil, World->GetTimeSeconds() + Seconds);
	PreStepFrame = 0;	// the snapshot is from before the move
}

void ACargoCrate::OnCrateTransformUpdated(USceneComponent* Component, EUpdateTransformFlags Flags, ETeleportType Teleport)
{
	// Any server teleport (ResetToTransform, a debug or gameplay SetActorLocation with teleport). Physics moving the body
	// syncs with SkipPhysicsUpdate and no teleport, so it never gets here.
	if (Teleport != ETeleportType::None && !EnumHasAnyFlags(Flags, EUpdateTransformFlags::SkipPhysicsUpdate))
	{
		IgnoreHardImpactsFor(HardImpactIgnoreAfterTeleportSeconds);
		bShoveDented = false;	// put somewhere new: a new shove
		ShoveStillSeconds = 0.f;
		if (HasAuthority())
		{
			ClearSetDownMark(TEXT("teleported"));
		}
	}
}

void ACargoCrate::OnHoldersChangedForImpacts(UGrabbableComponent* InGrabbable)
{
	if (!HasAuthority() || !InGrabbable)
	{
		return;
	}
	const int32 Holders = InGrabbable->GetNumHolders();
	if (Holders > LastSeenHolderCount)
	{
		// The grab spring yanks it toward the hold point: not a knock
		IgnoreHardImpactsFor(HardImpactIgnoreAfterGrabSeconds);
		// Any new grab ends the set-down; a carry that starts from nobody holding starts with no throw in it
		ClearSetDownMark(TEXT("grabbed"));
		if (LastSeenHolderCount == 0)
		{
			bThrownThisCarry = false;
		}
	}
	LastSeenHolderCount = Holders;
}

void ACargoCrate::SnapshotPreStepVelocity()
{
	// Every crate that ticks this frame (also the cart, which ticks every frame): a crate hitting it reads its snapshot
	if (!CrateMesh || !CrateMesh->IsSimulatingPhysics())
	{
		PreStepFrame = 0;
		return;
	}
	PreStepLinearVelocity = CrateMesh->GetPhysicsLinearVelocity();
	PreStepAngularVelocityRad = CrateMesh->GetPhysicsAngularVelocityInRadians();
	PreStepFrame = GFrameCounter;
}

void ACargoCrate::DispatchPhysicsCollisionHit(const FRigidBodyCollisionInfo& MyInfo, const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData)
{
	if (ActiveHardImpactThresholdCmS > 0.f && HasAuthority())
	{
		EvaluateHardImpact(OtherInfo, RigidCollisionData);
	}
	if (HasAuthority())
	{
		EvaluatePassengerKnock(OtherInfo, RigidCollisionData);
		if (SetDownState == static_cast<uint8>(CargoCrateLocal::ECargoSetDown::Dropped)
			|| SetDownState == static_cast<uint8>(CargoCrateLocal::ECargoSetDown::Settling))
		{
			EvaluateSetDownLanding(OtherInfo, RigidCollisionData);
		}
		EvaluateBump(OtherInfo, RigidCollisionData);
	}
	Super::DispatchPhysicsCollisionHit(MyInfo, OtherInfo, RigidCollisionData);
}

void ACargoCrate::EvaluateBump(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData)
{
	const UWorld* World = GetWorld();
	const AActor* OtherActor = OtherInfo.Actor.Get();
	// Pawns (a walk into it, the holder's capsule) are not a knock; without this frame's start-of-step velocity there is
	// nothing reliable to measure (the post-step one is already the bounce)
	if (!World || !CrateMesh || !CrateMesh->IsSimulatingPhysics() || SecuredState.bSecured || (OtherActor && OtherActor->IsA<APawn>())
		|| PreStepFrame != GFrameCounter || RigidCollisionData.ContactInfos.Num() == 0)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	// The rate limit; a teleport's or a grab's settle (MissionStart puts every crate down at once); a dent this step plays
	// its own sound
	if (Now - LastBumpTime < 1.0 / FMath::Max(BumpMaxPerSecond, 0.5f) || Now < HardImpactIgnoreUntil || Now - LastHardImpactTime < 0.1)
	{
		return;
	}
	const UPrimitiveComponent* OtherComp = OtherInfo.Component.Get();
	const FVector Theirs = (OtherComp && OtherComp->IsSimulatingPhysics()) ? OtherComp->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	const FVector MyCentre = CrateMesh->GetCenterOfMass();
	float Closing = 0.f;
	for (const FRigidBodyContactInfo& Contact : RigidCollisionData.ContactInfos)
	{
		if (Contact.bContactProbe)
		{
			continue;
		}
		FVector Normal = Contact.ContactNormal.GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			continue;
		}
		if (FVector::DotProduct(MyCentre - Contact.ContactPosition, Normal) < 0.f)
		{
			Normal = -Normal;
		}
		const FVector MyPoint = PreStepLinearVelocity + FVector::CrossProduct(PreStepAngularVelocityRad, Contact.ContactPosition - MyCentre);
		Closing = FMath::Max(Closing, static_cast<float>(-FVector::DotProduct(MyPoint - Theirs, Normal)));
	}
	if (Closing < BumpMinSpeedCmS)
	{
		return;
	}
	// Under the dent threshold only (a dent has its own sound); full volume at BumpFullSpeedCmS or the threshold
	const float Threshold = ActiveHardImpactThresholdCmS;
	if (Threshold > 0.f && Closing >= Threshold)
	{
		return;
	}
	const float Full = FMath::Max(Threshold > 0.f ? FMath::Min(BumpFullSpeedCmS, Threshold) : BumpFullSpeedCmS, BumpMinSpeedCmS + 1.f);
	const float Alpha = FMath::Clamp((Closing - BumpMinSpeedCmS) / (Full - BumpMinSpeedCmS), 0.f, 1.f);
	const float Volume = FMath::Lerp(BumpMinVolume, 1.f, Alpha);
	LastBumpTime = Now;
	++BumpCount;
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s bump %.0f cm/s against %s: volume %.2f."), *GetName(), Closing, *GetNameSafe(OtherActor), Volume);
	MulticastCrateBump(static_cast<uint8>(FMath::RoundToInt(Volume * 255.f)));
}

void ACargoCrate::MulticastCrateBump_Implementation(uint8 Volume255)
{
	if (GetNetMode() == NM_DedicatedServer || !LoadedBumpSound || IsHidden())
	{
		return;
	}
	const FVector Where = CrateMesh ? CrateMesh->Bounds.Origin : GetActorLocation();
	UGameplayStatics::PlaySoundAtLocation(this, LoadedBumpSound, Where, static_cast<float>(Volume255) / 255.f);
}

void ACargoCrate::EvaluatePassengerKnock(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData)
{
	APassengerCharacter* Passenger = Cast<APassengerCharacter>(OtherInfo.Actor.Get());
	// Only a free crate flying on its own: not one in a crew member's hands (walking with it is not a knock), not locked,
	// and only with this frame's pre-step velocity (the post-step one is already the bounce)
	if (!Passenger || !CrateMesh || !CrateMesh->IsSimulatingPhysics() || SecuredState.bSecured || IsHeld()
		|| PreStepFrame != GFrameCounter || RigidCollisionData.ContactInfos.Num() == 0)
	{
		return;
	}
	if (PreStepLinearVelocity.SizeSquared() < FMath::Square(100.f))
	{
		return;	// resting against them, rocking, or a gentle bump: never worth a look
	}

	// The crate's own speed into the capsule (its velocity along the contact normal; the passenger's walk does not count,
	// so walking into a crate is never a knock). The hardest contact point counts.
	const FVector PassengerCentre = Passenger->GetActorLocation();
	float HeadOn = 0.f;
	for (const FRigidBodyContactInfo& Contact : RigidCollisionData.ContactInfos)
	{
		if (Contact.bContactProbe)
		{
			continue;
		}
		FVector Normal = Contact.ContactNormal.GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			continue;
		}
		if (FVector::DotProduct(PassengerCentre - Contact.ContactPosition, Normal) < 0.f)
		{
			Normal = -Normal;
		}
		HeadOn = FMath::Max(HeadOn, static_cast<float>(FVector::DotProduct(PreStepLinearVelocity, Normal)));
	}
	if (HeadOn <= 0.f)
	{
		return;
	}
	// The passenger applies its threshold (CrateKnockMinSpeedCmS, 300) and its rules (standing only, a 2 s cooldown);
	// hand it the head-on speed along the crate's direction of travel
	const FVector Struck = PreStepLinearVelocity.GetSafeNormal() * HeadOn;
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s hits passenger %s: %.0f cm/s head-on (%.0f cm/s travel)."),
		*GetName(), *Passenger->GetName(), HeadOn, PreStepLinearVelocity.Size());
	Passenger->OnStruckByCargo(this, Struck);
}

void ACargoCrate::EvaluateHardImpact(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData)
{
	using namespace CargoCrateLocal;

	const UWorld* World = GetWorld();
	if (!World || !CrateMesh || !CrateMesh->IsSimulatingPhysics() || SecuredState.bSecured || RigidCollisionData.ContactInfos.Num() == 0)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const bool bDebug = GCargoCrateImpactDebug != 0;

	// Players never dent crates in stage 4 (walking into one, the holder's capsule, a crate thrown at a friend)
	AActor* OtherActor = OtherInfo.Actor.Get();
	if (OtherActor && OtherActor->IsA<APawn>())
	{
		return;
	}

	// Only a new contact is a knock. Chaos reports a pair every step while it touches, so a crate already against the wall
	// that a player keeps shoving (its velocity is set into the wall every move) would otherwise dent itself repeatedly.
	UPrimitiveComponent* OtherComp = OtherInfo.Component.Get();
	const uint64 Frame = GFrameCounter;
	bool bWasTouching = false;
	{
		FCrateRecentContact* Entry = RecentContacts.FindByPredicate([OtherComp](const FCrateRecentContact& Item) { return Item.Component.Get() == OtherComp; });
		if (Entry)
		{
			bWasTouching = Entry->Frame != Frame && Frame - Entry->Frame <= CargoCrateContactMemoryFrames;
			Entry->Frame = Frame;
		}
		else
		{
			RecentContacts.Add({ OtherComp, Frame });
		}
		RecentContacts.RemoveAllSwap([Frame](const FCrateRecentContact& Item)
		{
			return Frame - Item.Frame > CargoCrateContactForgetFrames;
		});
	}
	if (bWasTouching)
	{
		return;
	}

	// Its topple's own landing (bDentWhenToppled): one topple, one dent. Also a knock while it is already tipping (past
	// CargoCrateToppleTippingUpZ) within CargoCrateToppleFallSeconds of a dent: the clock hit a seat at 30 degrees, then
	// the same seat again 0.77 s later on its way down (headless, 60 Hz)
	const UWorld* KnockWorld = GetWorld();
	const bool bTippingAfterDent = bDentWhenToppled && GetActorUpVector().Z < CargoCrateToppleTippingUpZ && KnockWorld
		&& KnockWorld->GetTimeSeconds() - LastHardImpactTime < CargoCrateToppleFallSeconds;
	if (ToppleLandingUntil > 0.0 || bTippingAfterDent)
	{
		if (bDebug)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s knock against %s: part of its topple, not counted"), *GetName(), *GetNameSafe(OtherActor));
		}
		return;
	}

	if (Now - LastHardImpactTime < HardImpactCooldownSeconds)
	{
		return;
	}

	// Velocities at the start of this step: the post-step velocity is already the bounce. Without this frame's snapshot
	// (it ticked late, or just teleported) there is nothing reliable to measure.
	if (PreStepFrame != GFrameCounter)
	{
		return;
	}

	// The grace after a teleport or a grab (settling, depenetration, the grab spring's yank), except a clean fall since
	// the teleport: a crate put down high up and let go still dents where it lands
	if (Now < HardImpactIgnoreUntil)
	{
		const double SinceTeleport = Now - (HardImpactIgnoreUntil - HardImpactIgnoreAfterTeleportSeconds);
		if (IsHeld() || !CargoCrateIsCleanFall(PreStepLinearVelocity, SinceTeleport, FMath::Abs(World->GetGravityZ())))
		{
			return;
		}
		if (PreStepLinearVelocity.SizeSquared() >= FMath::Square(ActiveHardImpactThresholdCmS))
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s lands at %.0f cm/s %.2f s after a teleport: a clean fall, it counts"),
				*GetName(), PreStepLinearVelocity.Size(), SinceTeleport);
		}
	}
	const FVector MyCentre = CrateMesh->GetCenterOfMass();
	const float MyMass = FMath::Max(CrateMesh->GetMass(), 0.1f);

	// The other body: another crate's own snapshot, another simulating body's current velocity, else immovable (floor,
	// walls, the door leaf, a secured crate: velocity 0, and a knock on it counts in full)
	FVector OtherLinear = FVector::ZeroVector;
	FVector OtherAngular = FVector::ZeroVector;
	FVector OtherCentre = FVector::ZeroVector;
	float OtherMass = 0.f;
	if (OtherComp && OtherComp->IsSimulatingPhysics())
	{
		const ACargoCrate* OtherCrate = Cast<ACargoCrate>(OtherActor);
		if (OtherCrate && OtherCrate->CrateMesh == OtherComp && OtherCrate->PreStepFrame == GFrameCounter)
		{
			OtherLinear = OtherCrate->PreStepLinearVelocity;
			OtherAngular = OtherCrate->PreStepAngularVelocityRad;
		}
		else
		{
			OtherLinear = OtherComp->GetPhysicsLinearVelocity();
			OtherAngular = OtherComp->GetPhysicsAngularVelocityInRadians();
		}
		OtherCentre = OtherComp->GetCenterOfMass();
		OtherMass = FMath::Max(OtherComp->GetMass(), 0.1f);
	}

	// The ship's motion makes knocks count harder (the slide itself is capped slow for stability). The multiplier only
	// applies to the linear closing speed up to ScaleCap (what the creep and the jolts cause): a rocking crate's spin
	// (up to ~130 cm/s at a Standard's corner at the 120 deg/s spin cap) and faster hits (the runaway cart) count once.
	// Scaling all of it made a rocking Standard log 1182 cm/s in a launch.
	const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(this);
	const float ShipScale = Ship ? Ship->GetImpactSpeedScale(CrateMesh) : 1.f;
	const float ScaleCap = Ship ? Ship->GetImpactScaleMaxClosingCmS() : 0.f;

	// Per contact point of this pair this step: closing speed along the normal at the point (spin included), plus the
	// ship bonus on its linear part. The hardest point counts.
	const bool bHeld = IsHeld();
	// Held: only its own motion in the hands counts, not the walk carrying it (players never dent crates, and brushing a
	// wall or the hanging fuel nozzle while walking with it is the player's walk; 14d editor round: the tuba dented at
	// 572 cm/s while carried). Its swing still counts.
	FVector CarryVelocity = FVector::ZeroVector;
	if (bHeld && Grabbable)
	{
		int32 Carriers = 0;
		for (const UGrabberComponent* Holder : Grabbable->GetHolders())
		{
			if (const AActor* HolderActor = Holder ? Holder->GetOwner() : nullptr)
			{
				CarryVelocity += HolderActor->GetVelocity();
				++Carriers;
			}
		}
		CarryVelocity = Carriers > 0 ? CarryVelocity / Carriers : FVector::ZeroVector;
	}
	const FVector MyLinear = PreStepLinearVelocity - CarryVelocity;
	float Closing = 0.f;		// raw closing speed of the hardest point (for the log)
	float LinearClosing = 0.f;	// its centre-of-mass part
	float Scaled = 0.f;			// closing + ship bonus, the hardest point
	float HardestMineIn = 0.f;	// the hardest point: how fast this crate moves into the other (along the normal)
	float HardestOtherIn = 0.f;	// and the other into this crate
	bool bSetDownSkipped = false;
	for (const FRigidBodyContactInfo& Contact : RigidCollisionData.ContactInfos)
	{
		if (Contact.bContactProbe)
		{
			continue;
		}
		// Normal pointing from the other body into this crate (don't rely on the pair order)
		FVector Normal = Contact.ContactNormal.GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			continue;
		}
		if (FVector::DotProduct(MyCentre - Contact.ContactPosition, Normal) < 0.f)
		{
			Normal = -Normal;
		}
		// A holder lowering it onto the floor or a stack sets it down, however fast they look down
		if (bHeld && Normal.Z >= HeldSetDownMinNormalZ)
		{
			bSetDownSkipped = true;
			continue;
		}
		const FVector MyPointVelocity = MyLinear + FVector::CrossProduct(PreStepAngularVelocityRad, Contact.ContactPosition - MyCentre);
		const FVector OtherPointVelocity = OtherMass > 0.f
			? OtherLinear + FVector::CrossProduct(OtherAngular, Contact.ContactPosition - OtherCentre)
			: FVector::ZeroVector;
		const float PointClosing = -FVector::DotProduct(MyPointVelocity - OtherPointVelocity, Normal);
		if (PointClosing <= 0.f)
		{
			continue;
		}
		const float PointLinear = -FVector::DotProduct(MyLinear - (OtherMass > 0.f ? OtherLinear : FVector::ZeroVector), Normal);
		const float PointScaled = PointClosing + (ShipScale - 1.f) * FMath::Clamp(PointLinear, 0.f, ScaleCap);
		if (PointScaled > Scaled)
		{
			Scaled = PointScaled;
			Closing = PointClosing;
			LinearClosing = PointLinear;
			HardestMineIn = -FVector::DotProduct(MyPointVelocity, Normal);
			HardestOtherIn = FVector::DotProduct(OtherPointVelocity, Normal);
		}
	}
	if (Scaled <= 0.f)
	{
		return;
	}

	// A lighter body knocks this crate less: as heavy or heavier counts in full (like a wall), lighter by
	// 2 x other / (mine + other). A thrown Small crate (10 kg) barely moves the Heavy (120 kg): 600 cm/s counts 92 on the
	// Heavy, and in full on the Small.
	const float MassWeight = OtherMass > 0.f ? FMath::Min(1.f, 2.f * OtherMass / (MyMass + OtherMass)) : 1.f;

	const float Counted = Scaled * MassWeight;
	const UCargoItemComponent* Item = FindComponentByClass<UCargoItemComponent>();
	const FString Label = (Item && !Item->ManifestId.IsNone()) ? FString::Printf(TEXT("%s (%s)"), *Item->ManifestId.ToString(), *GetName()) : GetName();
	if (Counted < ActiveHardImpactThresholdCmS)
	{
		if (bDebug && Counted >= CargoCrateImpactDebugMinCmS)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s knock %.0f cm/s (closing %.0f, linear %.0f, ship x%.1f on up to %.0f, mass x%.2f) against %s: under %.0f%s"),
				*Label, Counted, Closing, LinearClosing, ShipScale, ScaleCap, MassWeight, *GetNameSafe(OtherActor), ActiveHardImpactThresholdCmS,
				bSetDownSkipped ? TEXT(" (set-down contact skipped)") : TEXT(""));
		}
		return;
	}

	// One shove, one dent (bDentWhenToppled): already dented in this shove, its own slide or fall into something (a wall,
	// a fixture, the floor) is the same crash. Something else driven into it harder than it moves (a loose crate sliding
	// into it) is a dent of its own.
	if (bShoveDented && HardestOtherIn <= HardestMineIn)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s knock %.0f cm/s against %s: its own slide after its dent in this shove (%.2f s ago), not counted"),
			*Label, Counted, *GetNameSafe(OtherActor), Now - LastHardImpactTime);
		return;
	}

	LastHardImpactTime = Now;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s HARD IMPACT %.0f cm/s (closing %.0f, linear %.0f, ship x%.1f on up to %.0f, mass x%.2f) against %s, threshold %.0f%s"),
		*Label, Counted, Closing, LinearClosing, ShipScale, ScaleCap, MassWeight, *GetNameSafe(OtherActor), ActiveHardImpactThresholdCmS,
		bHeld ? TEXT(", held") : TEXT(""));
	if (bDentWhenToppled)
	{
		bShoveDented = true;
		ShoveStillSeconds = 0.f;
	}
	OnHardImpact.Broadcast(this, Counted);
}

void ACargoCrate::ResetToTransform(const FTransform& Transform)
{
	if (!HasAuthority())
	{
		return;
	}

	// A reset always comes back loose (the strap / clamp / port reset secures it again if it should be)
	if (SecuredState.bSecured)
	{
		SetSecured(false);
	}
	if (Grabbable)
	{
		Grabbable->ReleaseAllHolders();
	}
	if (CrateMesh && CrateMesh->IsSimulatingPhysics())
	{
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}
	SetActorTransform(Transform, false, nullptr, ETeleportType::ResetPhysics);
	if (CrateMesh && CrateMesh->IsSimulatingPhysics())
	{
		// A sleeping body stays asleep through a teleport and would hang in the air where it was put
		CrateMesh->WakeAllRigidBodies();
	}
	// Wherever it was put (CargoToHold drops it from 1 m above the floor), settling there is not a dent
	IgnoreHardImpactsFor(HardImpactIgnoreAfterTeleportSeconds);
	++ResetCount;	// clients snap instead of sliding (OnRep_ResetCount)
	ForceNetUpdate();
}

void ACargoCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACargoCrate, ResetCount);
	DOREPLIFETIME(ACargoCrate, SecuredState);
	DOREPLIFETIME(ACargoCrate, SecuredGrabRefusal);
	DOREPLIFETIME(ACargoCrate, bGrabReleasesLock);
	DOREPLIFETIME(ACargoCrate, bGrabKeepsLock);
	DOREPLIFETIME(ACargoCrate, LockGlide);
}

// ---------------------------------------------------------------------------------------------------------------------
// Secured lock (straps, cart clamp, plugged-in nozzle)

void ACargoCrate::SetSecured(bool bInSecured)
{
	if (!HasAuthority() || !CrateMesh || SecuredState.bSecured == bInSecured)
	{
		return;
	}
	// Strapped, clamped or seated, or let go of a lock: either way the set-down is over (re-placing needs a new carry)
	ClearSetDownMark(bInSecured ? TEXT("secured") : TEXT("released from a lock"));

	if (bInSecured)
	{
		// Out of everyone's hands first (server-initiated release: holders keep passing through it briefly)
		if (Grabbable)
		{
			Grabbable->ReleaseAllHolders();
		}
		const FVector Speed = CrateMesh->IsSimulatingPhysics() ? CrateMesh->GetPhysicsLinearVelocity() : FVector::ZeroVector;
		SecuredState.bSecured = true;
		SecuredState.Location = GetActorLocation();
		SecuredState.Rotation = GetActorQuat();
		ApplySecuredState();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s secured at %s (was moving %.0f cm/s)"), *GetName(),
			*SecuredState.Location.ToCompactString(), Speed.Size());
	}
	else
	{
		SecuredState.bSecured = false;
		// The brace rule belongs to one lock (the seated plate): any unlock clears it
		bGrabKeepsLock = false;
		ApplySecuredState();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s released from its lock at %s"), *GetName(), *GetActorLocation().ToCompactString());
	}

	ForceNetUpdate();
}

void ACargoCrate::OnRep_SecuredState()
{
	ApplySecuredState();
}

void ACargoCrate::SetGrabReleasesLock(bool bInGrabReleasesLock)
{
	if (!HasAuthority() || bGrabReleasesLock == bInGrabReleasesLock)
	{
		return;
	}
	bGrabReleasesLock = bInGrabReleasesLock;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s: a grab %s its lock"), *GetName(), bGrabReleasesLock ? TEXT("releases") : TEXT("no longer releases"));
	ForceNetUpdate();
}

void ACargoCrate::SetGrabKeepsLock(bool bInGrabKeepsLock)
{
	if (!HasAuthority() || bGrabKeepsLock == bInGrabKeepsLock)
	{
		return;
	}
	bGrabKeepsLock = bInGrabKeepsLock;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s: a grab %s"), *GetName(), bGrabKeepsLock ? TEXT("braces it in its lock") : TEXT("no longer braces its lock"));
	ForceNetUpdate();
}

void ACargoCrate::SecureWithGlide(const FTransform& Lock, const FTransform& Via, float PullSeconds, float SettleSeconds)
{
	if (!HasAuthority() || !CrateMesh)
	{
		return;
	}
	const FTransform From = GetActorTransform();
	const bool bKeepHolders = bGrabKeepsLock && !bGrabReleasesLock;
	if (!bKeepHolders && Grabbable)
	{
		Grabbable->ReleaseAllHolders();
	}
	const FVector Speed = CrateMesh->IsSimulatingPhysics() ? CrateMesh->GetPhysicsLinearVelocity() : FVector::ZeroVector;

	// The lock first (gameplay sees it secured now; the body goes kinematic where it is), then the glide onto it
	SecuredState.bSecured = true;
	SecuredState.Location = Lock.GetLocation();
	SecuredState.Rotation = Lock.GetRotation().GetNormalized();
	ApplySecuredState();

	LockGlide.FromLocation = From.GetLocation();
	LockGlide.FromRotation = From.GetRotation().GetNormalized();
	LockGlide.ViaLocation = Via.GetLocation();
	LockGlide.ViaRotation = Via.GetRotation().GetNormalized();
	LockGlide.PullSeconds = FMath::Max(PullSeconds, 0.f);
	LockGlide.SettleSeconds = FMath::Max(SettleSeconds, 0.f);
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	LockGlide.StartServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
	LockGlide.Serial = static_cast<uint8>(LockGlide.Serial == 255 ? 1 : LockGlide.Serial + 1);
	BeginLocalLockGlide();

	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s secured at %s, gliding %.0f cm in %.2f + %.2f s (was moving %.0f cm/s, %d holder(s) bracing)"),
		*GetName(), *SecuredState.Location.ToCompactString(), FVector::Dist(From.GetLocation(), SecuredState.Location),
		LockGlide.PullSeconds, LockGlide.SettleSeconds, Speed.Size(), Grabbable ? Grabbable->GetNumHolders() : 0);
	ForceNetUpdate();
}

void ACargoCrate::MoveLockKeepingHolders(const FTransform& Transform, float GlideSeconds)
{
	if (!HasAuthority() || !SecuredState.bSecured)
	{
		return;
	}
	const FTransform From = GetActorTransform();
	SecuredState.Location = Transform.GetLocation();
	SecuredState.Rotation = Transform.GetRotation().GetNormalized();
	if (GlideSeconds <= 0.f)
	{
		LockGlideLocalStart = -1.0;
		SetActorLocationAndRotation(SecuredState.Location, SecuredState.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	}
	else
	{
		// One leg: from where it is now (Via = From, no pull) to the new lock
		LockGlide.FromLocation = From.GetLocation();
		LockGlide.FromRotation = From.GetRotation().GetNormalized();
		LockGlide.ViaLocation = LockGlide.FromLocation;
		LockGlide.ViaRotation = LockGlide.FromRotation;
		LockGlide.PullSeconds = 0.f;
		LockGlide.SettleSeconds = GlideSeconds;
		const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		LockGlide.StartServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
		LockGlide.Serial = static_cast<uint8>(LockGlide.Serial == 255 ? 1 : LockGlide.Serial + 1);
		BeginLocalLockGlide();
	}
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s lock re-posed (holders kept: %d)"), *GetName(), Grabbable ? Grabbable->GetNumHolders() : 0);
	ForceNetUpdate();
}

void ACargoCrate::OnRep_LockGlide()
{
	BeginLocalLockGlide();
}

void ACargoCrate::BeginLocalLockGlide()
{
	UWorld* World = GetWorld();
	const double Total = static_cast<double>(LockGlide.PullSeconds) + static_cast<double>(LockGlide.SettleSeconds);
	if (!World || LockGlide.Serial == 0 || Total <= 0.0)
	{
		return;
	}
	// A late joiner (or a very late packet) gets the lock as it is now, not a replay of an old glide
	if (!HasAuthority())
	{
		const AGameStateBase* GameState = World->GetGameState();
		if (GameState && GameState->GetServerWorldTimeSeconds() - LockGlide.StartServerTime > Total + 1.0)
		{
			return;
		}
	}
	if (LockGlideLocalStart < 0.0)
	{
		// Every frame while it glides (the crate ticks at 0.1 s otherwise)
		LockGlideSavedTickInterval = GetActorTickInterval();
		SetActorTickInterval(0.f);
	}
	LockGlideLocalStart = World->GetTimeSeconds();
	SetActorLocationAndRotation(LockGlide.FromLocation, LockGlide.FromRotation, false, nullptr, ETeleportType::TeleportPhysics);
}

void ACargoCrate::UpdateLockGlide()
{
	if (LockGlideLocalStart < 0.0)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const bool bEnd = !World || !SecuredState.bSecured;
	const double Elapsed = World ? World->GetTimeSeconds() - LockGlideLocalStart : 0.0;
	const double Pull = LockGlide.PullSeconds;
	const double Settle = LockGlide.SettleSeconds;

	FVector Location = SecuredState.Location;
	FQuat Rotation = SecuredState.Rotation;
	bool bDone = bEnd;
	if (!bEnd && Elapsed < Pull)
	{
		// The magnets: slow at first, then faster as it nears the wall
		const float Alpha = FMath::Square(static_cast<float>(Elapsed / Pull));
		Location = FMath::Lerp(LockGlide.FromLocation, LockGlide.ViaLocation, Alpha);
		Rotation = FQuat::Slerp(LockGlide.FromRotation, LockGlide.ViaRotation, Alpha);
	}
	else if (!bEnd && Elapsed < Pull + Settle)
	{
		// The clunk: quick, then easing onto the lock
		const float Linear = static_cast<float>((Elapsed - Pull) / Settle);
		const float Alpha = 1.f - FMath::Square(1.f - Linear);
		Location = FMath::Lerp(LockGlide.ViaLocation, SecuredState.Location, Alpha);
		Rotation = FQuat::Slerp(LockGlide.ViaRotation, SecuredState.Rotation, Alpha);
	}
	else
	{
		bDone = true;
	}

	if (bDone)
	{
		LockGlideLocalStart = -1.0;
		SetActorTickInterval(LockGlideSavedTickInterval);
		if (SecuredState.bSecured)
		{
			SetActorLocationAndRotation(SecuredState.Location, SecuredState.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		}
		return;
	}
	// Server: a kinematic move (it nudges loose things it passes); clients: a plain teleport of the copy
	SetActorLocationAndRotation(Location, Rotation.GetNormalized(), false, nullptr, HasAuthority() ? ETeleportType::None : ETeleportType::TeleportPhysics);
}

void ACargoCrate::SetSecuredGrabRefusal(const FString& Reason)
{
	if (!HasAuthority() || SecuredGrabRefusal == Reason)
	{
		return;
	}
	SecuredGrabRefusal = Reason;
	OnRep_GrabLockRules();
	ForceNetUpdate();
}

void ACargoCrate::OnRep_GrabLockRules()
{
	if (Grabbable)
	{
		Grabbable->SetGrabBlocked(SecuredState.bSecured, SecuredGrabRefusal);
	}
}

bool ACargoCrate::ReleaseLockForGrab()
{
	if (!HasAuthority() || !SecuredState.bSecured || !bGrabReleasesLock)
	{
		return false;
	}
	SetSecured(false);
	return !SecuredState.bSecured && CrateMesh && CrateMesh->IsSimulatingPhysics();
}

void ACargoCrate::SecureAt(const FTransform& Transform)
{
	if (!HasAuthority())
	{
		return;
	}
	// Re-pose (the seated plate going square or crooked): same spot, new turn, the bracing holders keep their grab
	constexpr float CargoCrateRePoseMaxMoveCm = 5.f;
	if (SecuredState.bSecured && bGrabKeepsLock && !bGrabReleasesLock
		&& FVector::DistSquared(Transform.GetLocation(), SecuredState.Location) <= FMath::Square(CargoCrateRePoseMaxMoveCm))
	{
		MoveLockKeepingHolders(Transform, LockMoveGlideSeconds);
		return;
	}
	// Out of the hands, zero speed, teleport (clients snap through ResetCount), then the lock replicates its exact transform
	ResetToTransform(Transform);
	SetSecured(true);
}

void ACargoCrate::TakeOutOfHands()
{
	if (HasAuthority() && Grabbable)
	{
		Grabbable->ReleaseAllHolders();
	}
}

void ACargoCrate::ApplySecuredState()
{
	if (!CrateMesh)
	{
		return;
	}
	UWorld* World = GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr;

	if (SecuredState.bSecured)
	{
		// Kinematic: still blocks players and crates, but nothing moves it. The engine would also switch a client's copy
		// off through FRepMovement::bRepPhysics, but only when that flag changes within one update; do it here too.
		if (CrateMesh->IsSimulatingPhysics())
		{
			CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
			CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			CrateMesh->SetSimulatePhysics(false);
		}
		// The lock owns the body now: nothing to resume when collision comes back
		bHeldStillNoCollision = false;
		if (!HasAuthority())
		{
			if (Replication)
			{
				Replication->RemoveReplicatedTarget(CrateMesh);
			}
			// The server's exact spot (a client copy may be a few cm off a crate that was still settling). A lock glide
			// ends there by itself.
			if (!IsLockGliding())
			{
				SetActorLocationAndRotation(SecuredState.Location, SecuredState.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
	else if (!CrateMesh->IsSimulatingPhysics() && !HasPhysicsCollision())
	{
		// Released while it has no collision (a mission reset of the hidden depot nozzle, the frame before it is holstered
		// again): simulating would only drop it. UpdateNoCollisionHold lets it go once its collision is back.
		bHeldStillNoCollision = true;
		if (!HasAuthority() && Replication)
		{
			Replication->RemoveReplicatedTarget(CrateMesh);
		}
	}
	else if (!CrateMesh->IsSimulatingPhysics())
	{
		// Released where it is, at rest: no jump
		CrateMesh->SetSimulatePhysics(true);
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		CrateMesh->WakeAllRigidBodies();
		if (!HasAuthority() && Replication)
		{
			Replication->RemoveReplicatedTarget(CrateMesh);
		}
	}

	RestMismatchStartTime = -1.0;
	if (Grabbable)
	{
		Grabbable->SetGrabBlocked(SecuredState.bSecured, SecuredGrabRefusal);
	}
	OnSecuredChanged.Broadcast(this, SecuredState.bSecured);
}

void ACargoCrate::Kick(const FVector& DeltaVelocityCmS)
{
	if (!HasAuthority() || !CrateMesh || SecuredState.bSecured || !CrateMesh->IsSimulatingPhysics())
	{
		return;
	}
	FVector DeltaV = DeltaVelocityCmS;
	if (MaxKickSpeedCmS > 0.f && DeltaV.SizeSquared() > FMath::Square(MaxKickSpeedCmS))
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Crate] %s kick clamped from %.0f to %.0f cm/s"), *GetName(), DeltaV.Size(), MaxKickSpeedCmS);
		DeltaV = DeltaV.GetClampedToMaxSize(MaxKickSpeedCmS);
	}
	CrateMesh->WakeAllRigidBodies();
	CrateMesh->AddImpulse(DeltaV, NAME_None, true);
	ClearSetDownMark(TEXT("kicked"));
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s kicked by %s cm/s (%d holders)"), *GetName(), *DeltaV.ToCompactString(),
		Grabbable ? Grabbable->GetNumHolders() : 0);
}

void ACargoCrate::PostNetReceiveLocationAndRotation()
{
	if (SecuredState.bSecured)
	{
		// Gliding into the lock: the glide owns the transform (the server's in-between spots arrive a ping late)
		if (IsLockGliding())
		{
			return;
		}
		// FRepMovement's location and rotation are rounded; the lock carries the exact transform
		if (!GetActorLocation().Equals(SecuredState.Location, 0.01) || !GetActorQuat().Equals(SecuredState.Rotation, 1.e-5))
		{
			SetActorLocationAndRotation(SecuredState.Location, SecuredState.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		}
		return;
	}
	Super::PostNetReceiveLocationAndRotation();
}

bool ACargoCrate::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	// The engine drops a hidden actor whose collision is off (AActor::IsNetRelevantFor). Its channel closes after
	// RelevantTimeout and a late joiner never gets one, so that client never hears the crate is locked: its level copy
	// keeps simulating with no collision and falls forever (the depot nozzle at the home dock). A hidden crate sits still
	// and sends nothing, so keeping it relevant costs next to nothing.
	if (IsHidden())
	{
		return true;
	}
	return Super::IsNetRelevantFor(RealViewer, ViewTarget, SrcLocation);
}

// ---------------------------------------------------------------------------------------------------------------------
// No collision, no simulation

bool ACargoCrate::HasPhysicsCollision() const
{
	return CrateMesh && CollisionEnabledHasPhysics(CrateMesh->GetCollisionEnabled());
}

void ACargoCrate::UpdateNoCollisionHold()
{
	if (!CrateMesh)
	{
		return;
	}
	if (!HasPhysicsCollision())
	{
		// Something switched collision off under a loose body (an exterior set hiding, the engine turning a client copy's
		// simulation on from bRepPhysics while it is hidden): stop it before it drops through the world
		if (CrateMesh->IsSimulatingPhysics())
		{
			HoldStillWithoutCollision(TEXT("simulating with its collision off"));
		}
		return;
	}
	if (bHeldStillNoCollision)
	{
		ReleaseNoCollisionHold();
	}
}

void ACargoCrate::HoldStillWithoutCollision(const TCHAR* Why)
{
	if (!CrateMesh)
	{
		return;
	}
	const FVector From = GetActorLocation();
	float Speed = 0.f;
	if (CrateMesh->IsSimulatingPhysics())
	{
		Speed = CrateMesh->GetPhysicsLinearVelocity().Size();
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		CrateMesh->SetSimulatePhysics(false);
	}
	bHeldStillNoCollision = true;

	if (!HasAuthority())
	{
		if (UWorld* World = GetWorld())
		{
			FPhysScene* Scene = World->GetPhysicsScene();
			if (IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr)
			{
				Replication->RemoveReplicatedTarget(CrateMesh);
			}
		}
		// Back onto the server's spot: the lock's exact transform, else the last replicated one, else where the level put it
		if (SecuredState.bSecured)
		{
			if (!IsLockGliding())
			{
				SetActorLocationAndRotation(SecuredState.Location, SecuredState.Rotation, false, nullptr, ETeleportType::ResetPhysics);
			}
		}
		else if (LastRepMovementTime > 0.0)
		{
			const FRepMovement& Rep = GetReplicatedMovement();
			SetActorLocationAndRotation(FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this), Rep.Rotation, false, nullptr, ETeleportType::ResetPhysics);
		}
		else
		{
			SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::ResetPhysics);
		}
	}

	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s (%s) %s: held still at %s (moved %.0f cm back, was falling at %.0f cm/s)"),
		*GetName(), HasAuthority() ? TEXT("server") : TEXT("client"), Why, *GetActorLocation().ToCompactString(),
		FVector::Dist(From, GetActorLocation()), Speed);
}

void ACargoCrate::ReleaseNoCollisionHold()
{
	bHeldStillNoCollision = false;
	if (!CrateMesh || SecuredState.bSecured || CrateMesh->IsSimulatingPhysics())
	{
		// Locked (stays kinematic), or something already turned it back on (a ground-crew restore)
		return;
	}

	if (!HasAuthority() && LastRepMovementTime > 0.0)
	{
		const FRepMovement& Rep = GetReplicatedMovement();
		if (!Rep.bRepPhysics)
		{
			// The server's copy does not simulate either: stay put. The engine switches the copy on when the server's
			// does (a bRepPhysics change, AActor::OnRep_ReplicatedMovement).
			return;
		}
		SetActorLocationAndRotation(FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this), Rep.Rotation, false, nullptr, ETeleportType::ResetPhysics);
	}

	CrateMesh->SetSimulatePhysics(true);
	CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
	CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	CrateMesh->WakeAllRigidBodies();
	if (!HasAuthority())
	{
		if (UWorld* World = GetWorld())
		{
			FPhysScene* Scene = World->GetPhysicsScene();
			if (IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr)
			{
				Replication->RemoveReplicatedTarget(CrateMesh);
			}
		}
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s (%s) collision is back: simulating again at %s"),
		*GetName(), HasAuthority() ? TEXT("server") : TEXT("client"), *GetActorLocation().ToCompactString());
}

void ACargoCrate::OnRep_ResetCount()
{
	// All properties of this update are applied before rep notifies run, so ReplicatedMovement already holds the
	// server's transform after the reset (or a newer one). Snap there; physics replication would otherwise move the
	// crate there over several frames (anything under its 400 cm hard-snap distance), straight through players.
	if (!CrateMesh || !IsReplicatingMovement())
	{
		return;
	}
	const FRepMovement& Rep = GetReplicatedMovement();
	const FVector Location = FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this);
	SetActorLocationAndRotation(Location, Rep.Rotation, false, nullptr, ETeleportType::ResetPhysics);
	if (CrateMesh->IsSimulatingPhysics())
	{
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		CrateMesh->WakeAllRigidBodies();
	}
	// Nothing left to chase: we are on the server's state
	if (UWorld* World = GetWorld())
	{
		FPhysScene* Scene = World->GetPhysicsScene();
		if (IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr)
		{
			Replication->RemoveReplicatedTarget(CrateMesh);
		}
	}
	UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s reset: snapped to the server transform"), *GetName());
}

void ACargoCrate::PostNetReceivePhysicState()
{
	if (SecuredState.bSecured)
	{
		// A physics state sent just before the lock (or out of order): the lock's transform wins
		return;
	}
	const FRepMovement& Rep = GetReplicatedMovement();
	if (Grabbable && Grabbable->ShouldSkipReplicatedTarget(FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this), FVector(Rep.LinearVelocity)))
	{
		// Also drop any target taken earlier: physics replication keeps chasing a target until it reaches it, and one that
		// cannot be reached (the pusher stands in the way) is hard-snapped to after 0.5 s of no progress. That was the
		// one-frame jump back to a 0.3-0.5 s old server position while shoving Small and Fragile crates.
		Grabbable->ClearReplicatedTarget();
		return;
	}
	Super::PostNetReceivePhysicState();
}

void ACargoCrate::OnRep_ReplicatedMovement()
{
	if (const UWorld* World = GetWorld())
	{
		LastRepMovementTime = World->GetTimeSeconds();
	}
	Super::OnRep_ReplicatedMovement();
}

void ACargoCrate::UpdateClientRestCheck()
{
	UWorld* World = GetWorld();
	if (!World || !CrateMesh || !CrateMesh->IsSimulatingPhysics() || !IsReplicatingMovement())
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const FRepMovement& Rep = GetReplicatedMovement();

	// Only for a crate the server has at rest and has gone quiet about, and that nobody is moving: anything moving on the
	// server streams updates that correct the copy anyway. A resting server crate sends nothing, so a copy that only
	// this client nudged (its predicted held crate brushing it) would keep its own resting spot (issue: 73-183 cm gaps).
	constexpr double QuietSeconds = 0.5;
	constexpr float ServerRestSpeedCmS = 5.f;
	const bool bServerResting = Rep.bSimulatedPhysicSleep || FVector(Rep.LinearVelocity).SizeSquared() < FMath::Square(ServerRestSpeedCmS);
	// LastRepMovementTime > 0: never "correct" towards a replicated state that has not arrived yet (it would be the origin)
	if (LastRepMovementTime <= 0.0 || !bServerResting || IsHeld() || (Grabbable && Grabbable->IsLocallyPredicting())
		|| Now - LastRepMovementTime < QuietSeconds)
	{
		RestMismatchStartTime = -1.0;
		return;
	}

	const FVector ServerLocation = FRepMovement::RebaseOntoLocalOrigin(Rep.Location, this);
	const float Distance = FVector::Dist(GetActorLocation(), ServerLocation);
	const float AngleDeg = FMath::RadiansToDegrees(GetActorQuat().AngularDistance(Rep.Rotation.Quaternion()));
	if (Distance <= RestMismatchToleranceCm && AngleDeg <= RestMismatchToleranceDeg)
	{
		RestMismatchStartTime = -1.0;
		return;
	}

	if (RestMismatchStartTime < 0.0)
	{
		// Wait while our copy is still being knocked about locally (a held crate leaning on it): fix it once it settles
		constexpr float LocalSettledSpeedCmS = 20.f;
		if (CrateMesh->GetPhysicsLinearVelocity().SizeSquared() > FMath::Square(LocalSettledSpeedCmS))
		{
			return;
		}
		// Small gap: physics replication would call it close enough and leave it; snap now (barely visible)
		const bool bSmallGap = Distance <= RestMismatchSnapBelowCm && AngleDeg <= 2.f * RestMismatchToleranceDeg;
		if (!bSmallGap)
		{
			// Larger gap: first glide back by re-applying the server's resting state as a physics replication target
			RestMismatchStartTime = Now;
			CrateMesh->WakeAllRigidBodies();
			Super::PostNetReceivePhysicState();
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[Crate] %s client copy %.0f cm / %.0f deg off the resting server crate; converging"),
				*GetName(), Distance, AngleDeg);
			return;
		}
		RestMismatchStartTime = Now - RestMismatchSnapSeconds;
	}

	if (Now - RestMismatchStartTime >= RestMismatchSnapSeconds)
	{
		// Never snap into or out from under a player (standing on it, leaning on it, or where it would land): the teleport
		// would pop them out of the crate or drop them. Try again next tick; the glide (if any) keeps working meanwhile.
		if (CargoCrateLocal::CargoCratePawnOverlapsAt(World, CrateMesh, GetActorLocation(), GetActorQuat())
			|| CargoCrateLocal::CargoCratePawnOverlapsAt(World, CrateMesh, ServerLocation, Rep.Rotation.Quaternion()))
		{
			return;
		}

		// Small gap, or still off after the glide (wedged on another crate, held up by a wall): snap it
		SetActorLocationAndRotation(ServerLocation, Rep.Rotation, false, nullptr, ETeleportType::ResetPhysics);
		CrateMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		CrateMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		if (FPhysScene* Scene = World->GetPhysicsScene())
		{
			if (IPhysicsReplication* Replication = Scene->GetPhysicsReplication())
			{
				Replication->RemoveReplicatedTarget(CrateMesh);
			}
		}
		CrateMesh->PutAllRigidBodiesToSleep();
		UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s client copy was %.0f cm / %.0f deg off the resting server crate; snapped"),
			*GetName(), Distance, AngleDeg);
		RestMismatchStartTime = -1.0;
	}
}

bool ACargoCrate::IsHeld() const
{
	return Grabbable && Grabbable->IsHeld();
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: the R3 set-down mark (Quick-Ratchet self-latch). Nothing here replicates.

bool ACargoCrate::WasSetDownByHand() const
{
	return HasAuthority() && SetDownState == static_cast<uint8>(CargoCrateLocal::ECargoSetDown::Set);
}

bool ACargoCrate::IsRestingUntouched(float MaxSpeedCmS) const
{
	const UWorld* World = GetWorld();
	if (!World || !CrateMesh || !CrateMesh->IsSimulatingPhysics() || IsHeld() || SecuredState.bSecured || IsLockGliding())
	{
		return false;
	}
	if (World->GetTimeSeconds() - LastCharacterShoveTime < SetDownShoveGraceSeconds)
	{
		return false;
	}
	return CrateMesh->GetPhysicsLinearVelocity().SizeSquared() <= FMath::Square(MaxSpeedCmS)
		&& CrateMesh->GetPhysicsAngularVelocityInDegrees().SizeSquared() <= FMath::Square(SetDownRestDegS);
}

bool ACargoCrate::IsRestingOnCargo() const
{
	const UWorld* World = GetWorld();
	if (!World || !CrateMesh)
	{
		return false;
	}
	// Its bottom face from the body's local bounds (the box as placed, any turn), the points inset a quarter of the way in
	const FBoxSphereBounds Local = CrateMesh->CalcBounds(FTransform::Identity);
	const FTransform& ToWorld = CrateMesh->GetComponentTransform();
	const FVector Down = FVector::DownVector;
	// The local axis that points most downward is the face it stands on
	const FVector Axes[3] = { ToWorld.GetUnitAxis(EAxis::X), ToWorld.GetUnitAxis(EAxis::Y), ToWorld.GetUnitAxis(EAxis::Z) };
	int32 DownAxis = 0;
	double Best = 0.0;
	double Sign = 1.0;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const double Along = FVector::DotProduct(Axes[Axis], Down);
		if (FMath::Abs(Along) > Best)
		{
			Best = FMath::Abs(Along);
			DownAxis = Axis;
			Sign = Along >= 0.0 ? 1.0 : -1.0;
		}
	}
	const FVector Extent = Local.BoxExtent;
	FVector FaceCentre = Local.Origin;
	FaceCentre[DownAxis] += Sign * Extent[DownAxis];
	const int32 U = (DownAxis + 1) % 3;
	const int32 V = (DownAxis + 2) % 3;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CargoCrateRestingOnCargo), false, this);
	const FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::AllObjects);
	for (int32 Point = 0; Point < 5; ++Point)
	{
		FVector LocalPoint = FaceCentre;
		if (Point > 0)
		{
			LocalPoint[U] += (Point & 1 ? 0.5 : -0.5) * Extent[U];
			LocalPoint[V] += (Point & 2 ? 0.5 : -0.5) * Extent[V];
		}
		// From a little inside the face to SetDownStackTraceCm under it
		const FVector Start = ToWorld.TransformPosition(LocalPoint) - Down * 2.0;
		const FVector End = Start + Down * (SetDownStackTraceCm + 2.0);
		FHitResult Hit;
		if (World->LineTraceSingleByObjectType(Hit, Start, End, Objects, Params))
		{
			const AActor* Under = Hit.GetActor();
			if (Under && Under != this && (Under->IsA<ACargoCrate>() || Under->FindComponentByClass<UGrabbableComponent>()))
			{
				return true;
			}
		}
	}
	return false;
}

void ACargoCrate::NoteHandRelease(EGrabReleaseReason Reason, bool bLastHolder)
{
	using namespace CargoCrateLocal;
	if (!HasAuthority())
	{
		return;
	}
	if (Reason == EGrabReleaseReason::Thrown)
	{
		bThrownThisCarry = true;
		ClearSetDownMark(TEXT("thrown"));
		return;
	}
	if (Reason != EGrabReleaseReason::Dropped)
	{
		ClearSetDownMark(TEXT("let go by force (slipped, reset or holder left)"));
		return;
	}
	if (!bLastHolder)
	{
		return;	// a co-lift: the last holder's Drop decides
	}
	if (bThrownThisCarry)
	{
		ClearSetDownMark(TEXT("dropped after a throw in the same carry"));
		return;
	}
	SetSetDownState(static_cast<uint8>(ECargoSetDown::Dropped), TEXT("dropped by its last holder"));
}

void ACargoCrate::NoteShovedByCharacter()
{
	if (const UWorld* World = GetWorld())
	{
		LastCharacterShoveTime = World->GetTimeSeconds();
	}
	ClearSetDownMark(TEXT("walked into (a shove)"));
}

void ACargoCrate::ClearSetDownMark(const TCHAR* Why)
{
	if (SetDownState != static_cast<uint8>(CargoCrateLocal::ECargoSetDown::None))
	{
		SetSetDownState(static_cast<uint8>(CargoCrateLocal::ECargoSetDown::None), Why);
	}
}

void ACargoCrate::SetSetDownState(uint8 InState, const TCHAR* Why)
{
	const UWorld* World = GetWorld();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Crate] %s set-down: %s -> %s (%s)"), *GetName(), CargoCrateLocal::CargoCrateSetDownName(SetDownState),
		CargoCrateLocal::CargoCrateSetDownName(InState), Why);
	SetDownState = InState;
	SetDownStateSince = World ? World->GetTimeSeconds() : 0.0;
	SetDownStillSeconds = 0.f;
}

void ACargoCrate::EvaluateSetDownLanding(const FRigidBodyCollisionInfo& OtherInfo, const FCollisionImpactData& RigidCollisionData)
{
	using namespace CargoCrateLocal;
	// The dropper's own capsule (it was against the crate in their hands) and other pawns are not a landing
	const AActor* OtherActor = OtherInfo.Actor.Get();
	if (!CrateMesh || (OtherActor && OtherActor->IsA<APawn>()) || RigidCollisionData.ContactInfos.Num() == 0)
	{
		return;
	}
	// The start-of-step velocity (the post-step one is already the bounce); without this frame's snapshot, the current one
	const FVector Mine = PreStepFrame == GFrameCounter ? PreStepLinearVelocity : CrateMesh->GetPhysicsLinearVelocity();
	const UPrimitiveComponent* OtherComp = OtherInfo.Component.Get();
	const FVector Theirs = (OtherComp && OtherComp->IsSimulatingPhysics()) ? OtherComp->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	const FVector MyCentre = CrateMesh->GetCenterOfMass();
	float Closing = 0.f;
	bool bAny = false;
	for (const FRigidBodyContactInfo& Contact : RigidCollisionData.ContactInfos)
	{
		if (Contact.bContactProbe)
		{
			continue;
		}
		FVector Normal = Contact.ContactNormal.GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			continue;
		}
		// From the other body into this crate
		if (FVector::DotProduct(MyCentre - Contact.ContactPosition, Normal) < 0.f)
		{
			Normal = -Normal;
		}
		bAny = true;
		Closing = FMath::Max(Closing, static_cast<float>(-FVector::DotProduct(Mine - Theirs, Normal)));
	}
	if (!bAny)
	{
		return;
	}
	// Settling: only a hard contact matters (it brushed a wall softly on the way down, then hit the floor hard)
	const bool bSettling = SetDownState == static_cast<uint8>(ECargoSetDown::Settling);
	if (Closing >= SetDownMaxSpeedCmS)
	{
		ClearSetDownMark(*FString::Printf(TEXT("%s at %.0f cm/s on %s: a dropped crate, not set down (limit %.0f)"),
			bSettling ? TEXT("hit again") : TEXT("landed"), Closing, *GetNameSafe(OtherActor), SetDownMaxSpeedCmS));
		return;
	}
	if (bSettling)
	{
		return;
	}
	SetDownLandingCmS = Closing;
	SetSetDownState(static_cast<uint8>(ECargoSetDown::Settling), *FString::Printf(TEXT("landed at %.0f cm/s on %s"), Closing, *GetNameSafe(OtherActor)));
}

void ACargoCrate::UpdateSetDownMark(float DeltaSeconds)
{
	using namespace CargoCrateLocal;
	const ECargoSetDown State = static_cast<ECargoSetDown>(SetDownState);
	const UWorld* World = GetWorld();
	if (State == ECargoSetDown::None || !World)
	{
		return;
	}
	if (!CrateMesh || !CrateMesh->IsSimulatingPhysics() || IsHeld() || SecuredState.bSecured)
	{
		ClearSetDownMark(TEXT("held, locked or not simulating"));
		return;
	}
	const double InState = World->GetTimeSeconds() - SetDownStateSince;
	const float Speed = static_cast<float>(CrateMesh->GetPhysicsLinearVelocity().Size());
	const float Spin = static_cast<float>(CrateMesh->GetPhysicsAngularVelocityInDegrees().Size());
	if (State == ECargoSetDown::Set)
	{
		// Sideways or spin is a knock or a push. Straight down is the jolt of a crate set on top (it can't sink
		// through the floor), so only a fast upward move (a bounce up, a launch) counts vertically.
		const FVector SetDownVel = CrateMesh->GetPhysicsLinearVelocity();
		const float SideSpeed = static_cast<float>(SetDownVel.Size2D());
		if (SideSpeed > SetDownDisturbCmS || SetDownVel.Z > SetDownMaxSpeedCmS || Spin > SetDownDisturbDegS)
		{
			ClearSetDownMark(*FString::Printf(TEXT("disturbed: moving %.0f cm/s (%.0f sideways, %.0f up), spinning %.0f deg/s"),
				Speed, SideSpeed, SetDownVel.Z, Spin));
		}
		return;
	}
	// Dropped (no landing contact yet: it may have been let go already touching the floor) or Settling: at rest is set down
	const bool bStill = Speed <= CargoCrateSetDownRestCmS && Spin <= SetDownRestDegS;
	SetDownStillSeconds = bStill ? SetDownStillSeconds + DeltaSeconds : 0.f;
	if (SetDownStillSeconds >= CargoCrateSetDownRestSeconds)
	{
		SetSetDownState(static_cast<uint8>(ECargoSetDown::Set), State == ECargoSetDown::Dropped
			? TEXT("let go resting on a surface") : *FString::Printf(TEXT("at rest after a %.0f cm/s landing"), SetDownLandingCmS));
		return;
	}
	if (State == ECargoSetDown::Dropped && InState > CargoCrateSetDownFallMaxSeconds)
	{
		ClearSetDownMark(TEXT("never landed"));
	}
	else if (State == ECargoSetDown::Settling && InState > CargoCrateSetDownSettleMaxSeconds)
	{
		ClearSetDownMark(TEXT("never came to rest"));
	}
}

void ACargoCrate::FellOutOfWorld(const UDamageType& DamageType)
{
	// Never destroy a manifest crate: put it back where it started
	if (HasAuthority())
	{
		UE_LOG(LogCargoPhysics, Warning, TEXT("[Crate] %s fell out of the world; returned to its start"), *GetName());
		ResetToTransform(SpawnTransform);
	}
}
