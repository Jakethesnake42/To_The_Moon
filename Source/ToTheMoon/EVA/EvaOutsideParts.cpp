// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaOutsideParts.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPerf.h"
#include "Damage/ShipDamageComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/HoseTetherComponent.h"
#include "Repair/RepairSfxSubsystem.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMEvaOutsidePartsLocal
{
	const TCHAR* const EvaPartsCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const FName EvaPartsKinkSocket(TEXT("Kink"));
	const FName EvaPartsLetterSocket(TEXT("Letter"));
	/** The dish's CablePoint (SM_Antenna_Dish, import_report_EVA.txt), used when the mesh has no socket. */
	const FVector EvaPartsDishCablePoint(0.0f, -5.2f, 7.0f);
	/** A dish further than this past the end of its cable (and not held) is put back near the mast (logged). */
	constexpr float EvaPartsDishLostCm = 250.0f;
	/** A locked dish within this of the seat counts as on it (cm). */
	constexpr float EvaPartsDishOnSeatCm = 3.0f;

	/** The dish cable: thin and springy, slow to tug (a 10 kg dish), no "up" in zero-g. */
	FHoseTetherFeel EvaPartsDishCableFeel()
	{
		FHoseTetherFeel Feel;
		Feel.SocketName = TEXT("CablePoint");
		Feel.LocalOffset = EvaPartsDishCablePoint;
		Feel.PullBackGain = 8.0f;
		Feel.MaxPullBackSpeedCmS = 300.0f;
		Feel.CatchBounce = 0.2f;
		Feel.SnapBackSpeedCmS = 60.0f;
		Feel.SnapBackUpSpeedCmS = 0.0f;
		Feel.TautSlackCm = 20.0f;
		Feel.HeldSlackCm = 5.0f;
		Feel.TautSlipDistanceCm = 80.0f;
		Feel.ThicknessCm = 2.5f;
		Feel.NumSegments = 16;
		Feel.FloorClearanceCm = 2.0f;
		return Feel;
	}

	UNiagaraSystem* EvaPartsLoadFx(const TSoftObjectPtr<UNiagaraSystem>& System)
	{
		if (System.IsNull())
		{
			return nullptr;
		}
		if (UNiagaraSystem* Loaded = System.Get())
		{
			return Loaded;
		}
		const FString Package = System.ToSoftObjectPath().GetLongPackageName();
		return !Package.IsEmpty() && FPackageName::DoesPackageExist(Package) ? System.LoadSynchronous() : nullptr;
	}

	/** Whoever holds Crate first (the dish), or null. */
	APawn* EvaPartsHolderPawn(const ACargoCrate* Crate)
	{
		const UGrabbableComponent* Grabbable = Crate ? Crate->GetGrabbable() : nullptr;
		if (!Grabbable)
		{
			return nullptr;
		}
		for (const UGrabberComponent* Holder : Grabbable->GetHolders())
		{
			if (Holder)
			{
				return Cast<APawn>(Holder->GetOwner());
			}
		}
		return nullptr;
	}

	/** The first static mesh part of Actor carrying Socket. */
	UStaticMeshComponent* EvaPartsFindSocketPart(const AActor* Actor, FName Socket)
	{
		if (!Actor || Socket.IsNone())
		{
			return nullptr;
		}
		TInlineComponentArray<UStaticMeshComponent*> Parts(Actor);
		for (UStaticMeshComponent* Part : Parts)
		{
			if (Part && Part->DoesSocketExist(Socket))
			{
				return Part;
			}
		}
		return nullptr;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The dish

AEvaAntennaDish::AEvaAntennaDish()
{
	MassKg = 10.0f;
	LinearDamping = 0.4f;
	AngularDamping = 2.0f;
	MaxDepenetrationSpeedCmS = 120.0f;
	MaxLinearSpeedCmS = 800.0f;
	MaxAngularSpeedDegS = 240.0f;
	bContinuousCollision = true;
	SecuredGrabRefusal = TEXT("Bolted on");

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Placeholder(TTMEvaOutsidePartsLocal::EvaPartsCylinderPath);
	if (CrateMesh && Placeholder.Get())
	{
		CrateMesh->SetStaticMesh(Placeholder.Get());
		CrateMesh->SetRelativeScale3D(PlaceholderScale);
	}
	DishMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Antenna_Dish")));
}

void AEvaAntennaDish::ApplyDishArt()
{
	if (!CrateMesh)
	{
		return;
	}
	UStaticMesh* Art = TTMFlightDeckAssets::LoadMeshIfPresent(DishMesh);
	if (Art && CrateMesh->GetStaticMesh() != Art)
	{
		CrateMesh->SetStaticMesh(Art);
		CrateMesh->SetRelativeScale3D(FVector::OneVector);
	}
}

void AEvaAntennaDish::OnConstruction(const FTransform& Transform)
{
	ApplyDishArt();
	Super::OnConstruction(Transform);
}

void AEvaAntennaDish::BeginPlay()
{
	ApplyDishArt();
	Super::BeginPlay();
}

void AEvaAntennaDish::SetLooseInSpace(bool bLoose, float LooseLinearDamping)
{
	if (!CrateMesh)
	{
		return;
	}
	const float Wanted = bLoose ? LooseLinearDamping : LinearDamping;
	if (!FMath::IsNearlyEqual(CrateMesh->GetLinearDamping(), Wanted))
	{
		CrateMesh->SetLinearDamping(Wanted);
	}
}

void AEvaAntennaDish::ApplyPhysicsSettings()
{
	Super::ApplyPhysicsSettings();
	if (CrateMesh)
	{
		CrateMesh->BodyInstance.InertiaTensorScale = FVector(InertiaScale);
		CrateMesh->BodyInstance.UpdateMassProperties();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The mount

AEvaAntennaMount::AEvaAntennaMount()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(5.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	DishSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DishSeat"));
	DishSeat->SetupAttachment(Root);

	Cable = CreateDefaultSubobject<UHoseTetherComponent>(TEXT("Cable"));
	Cable->SetupAttachment(Root);

	DishClass = AEvaAntennaDish::StaticClass();
}

void AEvaAntennaMount::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvaAntennaMount, Dish);
}

void AEvaAntennaMount::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SnapToMast();
}

void AEvaAntennaMount::SnapToMast()
{
	using namespace TTMEvaOutsidePartsLocal;
	if (UStaticMeshComponent* Part = EvaPartsFindSocketPart(MastActor, MastSeatSocket))
	{
		DishSeat->SetWorldTransform(Part->GetSocketTransform(MastSeatSocket));
	}
	if (UStaticMeshComponent* Part = EvaPartsFindSocketPart(MastActor, MastCableSocket))
	{
		Cable->SetWorldLocation(Part->GetSocketLocation(MastCableSocket));
	}
}

void AEvaAntennaMount::ApplyCableFeel()
{
	Cable->ApplyFeel(TTMEvaOutsidePartsLocal::EvaPartsDishCableFeel());
}

FTransform AEvaAntennaMount::GetSeatWorldTransform() const
{
	FTransform Seat = DishSeat->GetComponentTransform();
	Seat.SetScale3D(FVector::OneVector);
	return Seat;
}

bool AEvaAntennaMount::IsDishOnSeat() const
{
	return Dish && Dish->IsSecured()
		&& (Dish->IsLockGliding() || FVector::Dist(Dish->GetActorLocation(), GetSeatWorldTransform().GetLocation()) <= TTMEvaOutsidePartsLocal::EvaPartsDishOnSeatCm);
}

void AEvaAntennaMount::BeginPlay()
{
	Super::BeginPlay();
	SnapToMast();
	ApplyCableFeel();

	if (HasAuthority() && !Dish)
	{
		UWorld* World = GetWorld();
		UClass* Class = DishClass ? DishClass.Get() : AEvaAntennaDish::StaticClass();
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Dish = World ? World->SpawnActor<AEvaAntennaDish>(Class, GetSeatWorldTransform(), Params) : nullptr;
		if (Dish)
		{
			Dish->SecureAt(GetSeatWorldTransform());
			Dish->SetGrabReleasesLock(false);
			Dish->SetSecuredGrabRefusal(TEXT("Bolted on"));
			Cable->SetTetheredActor(Dish);
			Cable->SetMaxLengthCm(UEvaPhysicsSettings::GetJobTuning().DishCableLengthCm);
			GrabbedFromSecuredHandle = Dish->OnGrabbedFromSecured.AddUObject(this, &AEvaAntennaMount::HandleDishGrabbedFromSeat);
			UE_LOG(LogEVA, Log, TEXT("[EVA] Dish: %s on its mast seat (%s), cable %.0f cm."), *Dish->GetName(),
				*GetSeatWorldTransform().GetLocation().ToCompactString(), Cable->GetMaxLengthCm());
		}
		else
		{
			UE_LOG(LogEVA, Warning, TEXT("[EVA] Dish: %s could not spawn its dish."), *GetName());
		}
	}
	TryRegisterJobProp();
}

void AEvaAntennaMount::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Dish && GrabbedFromSecuredHandle.IsValid())
	{
		Dish->OnGrabbedFromSecured.Remove(GrabbedFromSecuredHandle);
	}
	GrabbedFromSecuredHandle.Reset();
	if (HasAuthority() && Dish && EndPlayReason == EEndPlayReason::Destroyed)
	{
		Dish->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void AEvaAntennaMount::OnRep_Dish()
{
	bJobPropRegistered = false;
	TryRegisterJobProp();
}

void AEvaAntennaMount::TryRegisterJobProp()
{
	if (!bJobPropRegistered && Dish)
	{
		bJobPropRegistered = TTMEvaAccess::RegisterJobProp(this, EShipDamageZone::Antenna, Dish);
	}
}

void AEvaAntennaMount::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::DishMount);
	TryRegisterJobProp();
	if (HasAuthority())
	{
		ServerTickDish();
	}
	UpdateDishHang();
}

void AEvaAntennaMount::UpdateDishHang()
{
	UPrimitiveComponent* Body = Dish ? Dish->GetCrateMesh() : nullptr;
	if (!Body)
	{
		return;
	}
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	// Weightless (UEvaJobPhysicsSubsystem turns gravity off for the loose dish in space), loose and simulating. On the
	// pad, gravity hangs it off the mast by itself.
	const bool bLoose = Body->IsSimulatingPhysics() && !Body->IsGravityEnabled() && !Dish->IsSecured();
	Dish->SetLooseInSpace(bLoose, Tuning.DishLooseLinearDamping);
	if (!bLoose || Dish->IsHeld() || Tuning.DishHangAccelCmS2 <= 0.0f)
	{
		return;	// in someone's hands it goes where they take it (the cable still holds the hold inside its length)
	}
	// A steady pull straight off the mast: it drifts out until the cable (server, the hose rule) catches it, then hangs
	// there and swings slowly about that line. Every machine applies the same pull, so a client's copy does not sag back
	// between server updates.
	const FVector HangDirection = GetSeatWorldTransform().GetUnitAxis(EAxis::Z);
	Body->AddForce(HangDirection * Tuning.DishHangAccelCmS2, NAME_None, /*bAccelChange*/ true);
}

void AEvaAntennaMount::ServerTickDish()
{
	if (!Dish)
	{
		return;
	}
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const bool bBroken = Damage && Damage->GetZoneState(EShipDamageZone::Antenna).State == EShipZoneState::Holed;
	bool bKnown = false;
	bool bOnMast = TTMEvaAccess::IsDishOnMast(this, bKnown);
	if (!bKnown)
	{
		bOnMast = !bBroken || bFallbackSeated;
	}
	if (!bBroken)
	{
		bFallbackSeated = false;
	}
	const FTransform Seat = GetSeatWorldTransform();
	const bool bOnSeat = IsDishOnSeat();

	if (bOnMast)
	{
		ConeSince = -1.0;
		if (!bOnSeat)
		{
			ServerReturnToSeat(bBroken ? TEXT("reseated by the job") : TEXT("the antenna is not broken"));
			return;
		}
		// Seated by the job but not bolted yet: a grab pulls it back out. Otherwise bolted on.
		if (Dish->GetGrabReleasesLock() != bBroken)
		{
			Dish->SetGrabReleasesLock(bBroken);
			Dish->SetSecuredGrabRefusal(bBroken ? TEXT("Not bolted") : TEXT("Bolted on"));
		}
		return;
	}

	// Broken and not reseated: it belongs on its cable
	if (bOnSeat)
	{
		ServerRelease();
		return;
	}
	if (Dish->IsSecured())
	{
		return;	// locked somewhere else by something else: leave it
	}

	// Gone too far (a teleport, a missed pull): back near the mast
	const float Overshoot = FVector::Dist(Cable->GetHoseEndWorld(), Cable->GetAnchorWorld()) - Cable->GetMaxLengthCm();
	if (!Dish->IsHeld() && Overshoot > TTMEvaOutsidePartsLocal::EvaPartsDishLostCm)
	{
		UE_LOG(LogEVA, Warning, TEXT("[EVA] Dish: %.0f cm past the end of its cable: put back by the mast."), Overshoot);
		Dish->ResetToTransform(FTransform(Seat.GetRotation(), Seat.GetLocation() + Seat.GetUnitAxis(EAxis::Z) * 60.0f));
		return;
	}

	// The mast snap: held, lined up with the seat, pushed in
	if (!Dish->IsHeld())
	{
		ConeSince = -1.0;
		return;
	}
	const float Distance = FVector::Dist(Dish->GetActorLocation(), Seat.GetLocation());
	const float UpCos = FVector::DotProduct(Dish->GetActorUpVector(), Seat.GetUnitAxis(EAxis::Z));
	const bool bInCone = Distance <= Tuning.DishSnapDistanceCm && UpCos >= FMath::Cos(FMath::DegreesToRadians(Tuning.DishSnapAngleDeg));
	if (!bInCone)
	{
		ConeSince = -1.0;
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (ConeSince < 0.0)
	{
		ConeSince = Now;
	}
	if (Now - ConeSince >= Tuning.DishSnapHoldSeconds)
	{
		ServerSeat(TTMEvaOutsidePartsLocal::EvaPartsHolderPawn(Dish));
	}
}

void AEvaAntennaMount::ServerRelease()
{
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const FTransform Seat = GetSeatWorldTransform();
	ConeSince = -1.0;
	Dish->SetGrabReleasesLock(false);
	Dish->SetSecured(false);
	// Torn off: up off the mast and a little to one side, a slow turn; weightless, it floats out to the end of its cable
	const FVector Up = Seat.GetUnitAxis(EAxis::Z);
	const FVector Side = FVector::VectorPlaneProject(FMath::VRand(), Up).GetSafeNormal();
	Dish->Kick((Up * 0.8f + Side * 0.6f).GetSafeNormal() * Tuning.DishTearOffSpeedCmS);
	if (UPrimitiveComponent* Body = Dish->GetCrateMesh(); Body && Body->IsSimulatingPhysics())
	{
		Body->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * Tuning.DishTearOffSpinDegS);
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Dish: torn off the mast, hanging on its %.0f cm cable."), Cable->GetMaxLengthCm());
}

void AEvaAntennaMount::ServerReturnToSeat(const TCHAR* Why)
{
	ConeSince = -1.0;
	Dish->SetGrabKeepsLock(false);
	Dish->SetGrabReleasesLock(false);
	Dish->SecureAt(GetSeatWorldTransform());
	Dish->SetSecuredGrabRefusal(TEXT("Bolted on"));
	UE_LOG(LogEVA, Log, TEXT("[EVA] Dish: back on the mast seat (%s)."), Why);
}

void AEvaAntennaMount::ServerSeat(APawn* By)
{
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const FTransform Seat = GetSeatWorldTransform();
	ConeSince = -1.0;
	// Clunk: out of the holder's hands, a short glide onto the seat. Until it is bolted a grab pulls it out again.
	Dish->SetGrabKeepsLock(false);
	Dish->SetGrabReleasesLock(false);
	const FTransform Via(Seat.GetRotation(), Seat.GetLocation() + Seat.GetUnitAxis(EAxis::Z) * 10.0f);
	Dish->SecureWithGlide(Seat, Via, Tuning.DishSnapPullSeconds, Tuning.DishSnapSettleSeconds);
	Dish->SetGrabReleasesLock(true);
	Dish->SetSecuredGrabRefusal(TEXT("Not bolted"));
	bFallbackSeated = true;
	UE_LOG(LogEVA, Log, TEXT("[EVA] Dish: %s plugged it back into the mast."), *GetNameSafe(By));
	TTMEvaAccess::NotifyDishSeated(this, true, By);
}

void AEvaAntennaMount::HandleDishGrabbedFromSeat(ACargoCrate* Crate, APawn* Grabber)
{
	// Only a seated, unbolted dish lets a grab take it (GrabReleasesLock): pulled out before the bolts are done
	bFallbackSeated = false;
	ConeSince = -1.0;
	UE_LOG(LogEVA, Log, TEXT("[EVA] Dish: %s pulled it out of the mast before it was bolted."), *GetNameSafe(Grabber));
	TTMEvaAccess::NotifyDishSeated(this, false, Grabber);
}

FString AEvaAntennaMount::DescribeState() const
{
	if (!Dish)
	{
		return TEXT("dish: none");
	}
	return FString::Printf(TEXT("dish: %s%s, %.0f/%.0f cm from the mast"), IsDishOnSeat() ? TEXT("on the mast") : TEXT("on its cable"),
		Dish->IsHeld() ? TEXT(" (held)") : TEXT(""), Cable->GetDistanceCm(), Cable->GetMaxLengthCm());
}

// ---------------------------------------------------------------------------------------------------------------------
// The thruster pod

AEvaThrusterPod::AEvaThrusterPod()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PodRoot = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PodRoot"));
	PodRoot->SetupAttachment(Root);

	Tip = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tip"));
	Tip->SetupAttachment(PodRoot, TTMEvaOutsidePartsLocal::EvaPartsKinkSocket);
	Tip->SetMobility(EComponentMobility::Movable);

	Letter = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Letter"));
	Letter->SetupAttachment(Tip, TTMEvaOutsidePartsLocal::EvaPartsLetterSocket);
	Letter->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	RootMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ThrusterPod_Root")));
	TipMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ThrusterPod_Tip")));
	LetterMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ThrusterPod_Letter_P")));
	CreakFx = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/FX/NS_PryCreak.NS_PryCreak")));
}

void AEvaThrusterPod::ApplyArt()
{
	TTMFlightDeckAssets::ApplyMesh(PodRoot, RootMesh);
	TTMFlightDeckAssets::ApplyMesh(Tip, TipMesh);
	TTMFlightDeckAssets::ApplyMesh(Letter, LetterMesh);
	// The sockets exist only once the meshes are on: attach again so the tip sits on the Kink and the letter on the tip
	Tip->AttachToComponent(PodRoot, FAttachmentTransformRules::KeepRelativeTransform, TTMEvaOutsidePartsLocal::EvaPartsKinkSocket);
	Letter->AttachToComponent(Tip, FAttachmentTransformRules::KeepRelativeTransform, TTMEvaOutsidePartsLocal::EvaPartsLetterSocket);
	Letter->SetRelativeScale3D(bMirrorLetter ? FVector(1.0f, -1.0f, 1.0f) : FVector::OneVector);
}

void AEvaThrusterPod::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	BendDeg = 0.0f;
	ShownDeg = 0.0f;
	ApplyBend();
}

void AEvaThrusterPod::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
	bBendKnown = false;
}

void AEvaThrusterPod::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetCreaking(false);
	Super::EndPlay(EndPlayReason);
}

void AEvaThrusterPod::ApplyBend()
{
	// The droop (BendAxis) plus a smaller outward turn (BendOutAxis), both growing with the bend
	const FVector Axis = BendAxis.GetSafeNormal(UE_KINDA_SMALL_NUMBER, FVector::RightVector);
	const FVector OutAxis = BendOutAxis.GetSafeNormal(UE_KINDA_SMALL_NUMBER, FVector::UpVector);
	const float OutFraction = UEvaPhysicsSettings::GetJobTuning().PodBendOutFraction;
	const FQuat Droop(Axis, FMath::DegreesToRadians(ShownDeg));
	const FQuat Outward(OutAxis, FMath::DegreesToRadians(ShownDeg * OutFraction));
	Tip->SetRelativeRotation(Outward * Droop);
}

void AEvaThrusterPod::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Pods);

	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const UWorld* World = GetWorld();
	if (!Damage || !World)
	{
		return;
	}
	const bool bBroken = Damage->GetZoneState(Zone).State == EShipZoneState::Holed;
	const float Pry = TTMEvaAccess::GetPryProgress01(this, Zone);
	const bool bPrying = bBroken && TTMEvaAccess::IsPrying(this, Zone);
	const float Target = bBroken ? Tuning.PodBentDeg * (1.0f - Pry) : 0.0f;

	const float Before = BendDeg;
	if (!bBendKnown)
	{
		BendDeg = Target;	// joined or loaded mid-flight: no animation
		bBendKnown = true;
	}
	else if (Target > BendDeg)
	{
		BendDeg = FMath::Min(Target, BendDeg + Tuning.PodBendDegS * DeltaSeconds);
	}
	else
	{
		BendDeg = FMath::Max(Target, BendDeg - Tuning.PodStraightenDegS * DeltaSeconds);
	}
	const float Wobble = bPrying ? Tuning.PodPryWobbleDeg * FMath::Sin(2.0 * PI * Tuning.PodPryWobbleHz * World->GetTimeSeconds()) : 0.0f;
	const float Shown = BendDeg + Wobble;
	if (!FMath::IsNearlyEqual(Shown, ShownDeg, 0.001f))
	{
		ShownDeg = Shown;
		ApplyBend();
	}
	// The creak: while someone pries, or while it is still easing back into line
	const bool bStraightening = BendDeg < Before - 0.01f;
	SetCreaking(bPrying || bStraightening);
}

void AEvaThrusterPod::SetCreaking(bool bOn)
{
	const UWorld* World = GetWorld();
	if (bCreaking == bOn || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	bCreaking = bOn;
	URepairSfxSubsystem::SetLoop(CreakLoop, Tip, NAME_None, FVector::ZeroVector, TEXT("PryCreak"), bOn);
	if (bOn)
	{
		if (!CreakFxComponent)
		{
			if (UNiagaraSystem* System = TTMEvaOutsidePartsLocal::EvaPartsLoadFx(CreakFx))
			{
				CreakFxComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Tip, NAME_None, FVector::ZeroVector,
					FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
			}
		}
		else
		{
			CreakFxComponent->Activate(true);
		}
	}
	else if (CreakFxComponent)
	{
		CreakFxComponent->Deactivate();
	}
}
