// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/ShipDamageZoneActor.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/AirLeakComponent.h"
#include "Repair/RepairTool.h"
#include "Repair/ShipRepairComponent.h"
#include "Repair/RepairSfxSubsystem.h"
#include "EVA/EvaOuterJobPoint.h"
#include "EVA/EvaTypes.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#define LOCTEXT_NAMESPACE "ShipDamageZone"

namespace TTMZoneActorUseLocal
{
	/** F5.5: the tape flap rests lifted this much, and flutters between the two in the tape's last seconds (degrees). */
	const float ZoneFlapRestDeg = 20.0f;
	const float ZoneFlapFlutterMinDeg = 15.0f;
	const float ZoneFlapFlutterMaxDeg = 55.0f;

	/** Placeholder flap (a flat cube 8 x 6 cm), hinge at one end. */
	const FTransform ZoneFlapPlaceholder(FQuat::Identity, FVector(4.0f, 0.0f, 0.0f), FVector(0.08f, 0.06f, 0.003f));

	/** F5 art pass: NS_Hiss "User.Mode", NS_Fire_Small "User.Size" (Docs/Art/InsideRepairs_Brief.md). */
	const FName ZoneHissModeParam(TEXT("User.Mode"));
	const FName ZoneFireSizeParam(TEXT("User.Size"));

	/** The fire's size by spread-clock third, the foam's shrink, the floor. */
	const float ZoneFireSizeSteps[3] = { 0.75f, 1.0f, 1.3f };
	const float ZoneFireFoamShrink = 0.7f;
	const float ZoneFireMinSize = 0.3f;

	/** A tape rip every this long while someone tapes the hole (s). */
	const double ZoneTapeRipSeconds = 0.6;
	const int32 ZoneTapeRipVariants = 3;

	/** F6b: the job point's Use box half size per zone, when the actor leaves OuterUseExtent at zero (cm). */
	const FVector ZoneOuterUseHull(30.0f, 60.0f, 60.0f);
	const FVector ZoneOuterUseNose(30.0f, 125.0f, 60.0f);
	const FVector ZoneOuterUseThruster(60.0f, 110.0f, 110.0f);
	const FVector ZoneOuterUseAntenna(40.0f, 60.0f, 60.0f);

	/** "[Ship] Too hot! ..." without the notice tag (for the amber warning line). */
	FText ZoneWarningFromRefusal(const FText& Refusal)
	{
		FString Text = Refusal.ToString();
		Text.RemoveFromStart(TEXT("[Ship] "));
		return FText::FromString(Text);
	}
}

AShipDamageZoneActor::AShipDamageZoneActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	WeldDoneSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_WeldDone")));
	SteamSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_Steam")));

	// F5.3: the hole's Use target, 70 x 70 cm and 6 cm deep in front of the wall; placed on the hole when it turns on
	HoleUseBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HoleUseBox"));
	HoleUseBox->SetupAttachment(Root);
	HoleUseBox->SetBoxExtent(FVector(3.0f, 35.0f, 35.0f));
	HoleUseBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HoleUseBox->SetCollisionObjectType(ECC_WorldDynamic);
	HoleUseBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HoleUseBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HoleUseBox->SetGenerateOverlapEvents(false);
	HoleUseBox->SetCanEverAffectNavigation(false);
	HoleUseBox->SetHiddenInGame(true);

	HitBurstSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_HitBurst")));
	TapePeelSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_TapePeel")));

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ZoneCubeShape(TEXT("/Engine/BasicShapes/Cube.Cube"));
	PlaceholderCube = ZoneCubeShape.Get();

	// F6b: the outside job point (editor-placed on the exterior socket; +X out of the hull) and its Fixed look
	OuterJob = CreateDefaultSubobject<USceneComponent>(TEXT("OuterJob"));
	OuterJob->SetupAttachment(Root);
	OuterFixMark = MakeVisualPart(TEXT("OuterFixMark"), OuterJob);
	OuterFixMark->SetVisibility(false);
	OuterRivetedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ZoneOut_RivetedPlate")));
	OuterBangedOutMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ZoneOut_BangedOut")));
}

FTransform AShipDamageZoneActor::GetOuterJobWorldTransform() const
{
	const FTransform At = OuterJob ? OuterJob->GetComponentTransform() : GetActorTransform();
	return FTransform(At.GetRotation(), At.GetLocation());
}

void AShipDamageZoneActor::SnapOuterJobToMount()
{
	if (!OuterJob || !OuterJobMountActor || OuterJobMountSocket.IsNone())
	{
		return;
	}
	TInlineComponentArray<UStaticMeshComponent*> Meshes(OuterJobMountActor.Get());
	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh && Mesh->DoesSocketExist(OuterJobMountSocket))
		{
			const FTransform Socket = Mesh->GetSocketTransform(OuterJobMountSocket, RTS_World);
			// The kit's job sockets are +Z out of the surface: OuterJob's +X goes on it (its +Z along the socket's +X)
			const FQuat Facing = bOuterJobSocketZOut
				? FRotationMatrix::MakeFromXZ(Socket.GetUnitAxis(EAxis::Z), Socket.GetUnitAxis(EAxis::X)).ToQuat()
				: Socket.GetRotation();
#if WITH_EDITOR
			if (!GetWorld() || !GetWorld()->IsGameWorld())
			{
				Modify();
				OuterJob->Modify();
			}
#endif
			OuterJob->SetWorldLocationAndRotation(Socket.GetLocation(), Facing);
			return;
		}
	}
	UE_LOG(LogShipDamage, Warning, TEXT("[Damage] %s: %s has no socket %s for the outer job."), *GetName(), *GetNameSafe(OuterJobMountActor), *OuterJobMountSocket.ToString());
}

FVector AShipDamageZoneActor::GetOuterUseExtent() const
{
	using namespace TTMZoneActorUseLocal;

	if (!OuterUseExtent.IsNearlyZero())
	{
		return OuterUseExtent;
	}
	switch (Zone)
	{
	case EShipDamageZone::Nose:				return ZoneOuterUseNose;
	case EShipDamageZone::ThrusterLeft:
	case EShipDamageZone::ThrusterRight:	return ZoneOuterUseThruster;
	case EShipDamageZone::Antenna:			return ZoneOuterUseAntenna;
	default:								return ZoneOuterUseHull;
	}
}

void AShipDamageZoneActor::SpawnOuterJobPoint()
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority() || !bHasOuterJob || OuterJobPoint.IsValid() || !IsGameWorldActor())
	{
		return;
	}
	// One per zone: a second zone actor of the same zone (an overlay) shares the first one's point
	for (TActorIterator<AEvaOuterJobPoint> It(World); It; ++It)
	{
		if (It->GetZone() == Zone)
		{
			return;
		}
	}
	const FTransform At = GetOuterJobWorldTransform();
	AEvaOuterJobPoint* Point = World->SpawnActorDeferred<AEvaOuterJobPoint>(AEvaOuterJobPoint::StaticClass(), At, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Point)
	{
		Point->InitJobPoint(Zone, this, GetOuterUseExtent());
		Point->FinishSpawning(At);
		OuterJobPoint = Point;
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: outer job point for %s at %s."), *GetName(), ShipDamage::GetZoneId(Zone), *At.GetLocation().ToCompactString());
	}
}

void AShipDamageZoneActor::ApplyOuterVisual(const FShipZoneNetState& State)
{
	if (!OuterFixMark || !bHasOuterJob)
	{
		return;
	}
	// The nose keeps its clean glass outside too (the riveted gasket, SM_ZoneOut_Reglazed, is a Should not built yet)
	const bool bRiveted = State.State == EShipZoneState::Fixed && State.FixedBy == EShipZoneFixedBy::Riveted
		&& !ShipDamage::IsPartZone(Zone) && Zone != EShipDamageZone::Nose;
	const bool bBanged = State.State == EShipZoneState::Fixed && State.FixedBy == EShipZoneFixedBy::BangedOut;
	UStaticMesh* Mesh = bRiveted ? TTMFlightDeckAssets::LoadMeshIfPresent(OuterRivetedMesh)
		: bBanged ? TTMFlightDeckAssets::LoadMeshIfPresent(OuterBangedOutMesh) : nullptr;
	if (!Mesh)
	{
		OuterFixMark->SetVisibility(false);
		return;
	}
	if (OuterFixMark->GetStaticMesh() != Mesh)
	{
		OuterFixMark->SetStaticMesh(Mesh);
	}
	// The riveted plate: the hull plate's frame (+X out, +Z up the face). Banged out: the Hole_Out frame (+Z out).
	const FTransform Job = GetOuterJobWorldTransform();
	const FVector Out = Job.GetUnitAxis(EAxis::X);
	FVector Up = FVector::VectorPlaneProject(FVector::UpVector, Out);
	if (!Up.Normalize())
	{
		Up = Job.GetUnitAxis(EAxis::Z);
	}
	const FQuat Facing = bRiveted ? FRotationMatrix::MakeFromXZ(Out, Up).ToQuat() : FRotationMatrix::MakeFromZX(Out, Up).ToQuat();
	OuterFixMark->SetWorldLocationAndRotation(Job.GetLocation(), Facing);
	OuterFixMark->SetVisibility(true);
}

UStaticMesh* AShipDamageZoneActor::LoadKitMeshIfPresent(const TCHAR* Name)
{
	return TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name)));
}

void AShipDamageZoneActor::PlayKitSound(const TCHAR* Name, const FVector& At) const
{
	const UWorld* World = GetWorld();
	if (!IsGameWorldActor() || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// The F5 sound set (preloaded, a missing sound skipped quietly and checked again every 10 s)
	URepairSfxSubsystem::PlayAt(this, FName(Name), At);
}

UNiagaraComponent* AShipDamageZoneActor::SpawnKitFxOnce(const TSoftObjectPtr<UNiagaraSystem>& System, const FTransform& At) const
{
	const UWorld* World = GetWorld();
	if (!IsGameWorldActor() || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	UNiagaraSystem* Loaded = LoadSystemIfPresent(System);
	return Loaded ? UNiagaraFunctionLibrary::SpawnSystemAtLocation(const_cast<AShipDamageZoneActor*>(this), Loaded, At.GetLocation(), At.Rotator(),
		FVector::OneVector, true, true, ENCPoolMethod::None, false) : nullptr;
}

FSoftObjectPath AShipDamageZoneActor::KitFxPath(const TCHAR* Name)
{
	return FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/FX/%s.%s"), Name, Name));
}

UNiagaraSystem* AShipDamageZoneActor::LoadSystemIfPresent(const TSoftObjectPtr<UNiagaraSystem>& System)
{
	if (System.IsNull())
	{
		return nullptr;
	}
	if (UNiagaraSystem* Loaded = System.Get())
	{
		return Loaded;
	}
	// Not built yet (editor-operator authors the systems): skip quietly, LoadSynchronous would warn every time
	const FString PackageName = System.ToSoftObjectPath().GetLongPackageName();
	if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
	{
		return nullptr;
	}
	return System.LoadSynchronous();
}

bool AShipDamageZoneActor::IsGameWorldActor() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld();
}

UStaticMeshComponent* AShipDamageZoneActor::MakeVisualPart(const TCHAR* Name, USceneComponent* Parent)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetGenerateOverlapEvents(false);
	return Part;
}

void AShipDamageZoneActor::ShowMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh, bool bShow)
{
	if (!Component)
	{
		return;
	}
	if (Mesh && Component->GetStaticMesh() != Mesh)
	{
		Component->SetStaticMesh(Mesh);
	}
	Component->SetVisibility(bShow && Mesh != nullptr);
}

void AShipDamageZoneActor::AttachToSocketOr(USceneComponent* Child, UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset)
{
	if (!Child || !Parent)
	{
		return;
	}
	if (Parent->DoesSocketExist(Socket))
	{
		Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, Socket);
		Child->SetRelativeTransform(Offset);
	}
	else
	{
		Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
		Child->SetRelativeTransform(Offset * Fallback);
	}
}

FTransform AShipDamageZoneActor::GetSocketOr(const UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback)
{
	if (!Parent)
	{
		return Fallback;
	}
	if (Parent->DoesSocketExist(Socket))
	{
		return Parent->GetSocketTransform(Socket, RTS_World);
	}
	return Fallback * Parent->GetComponentTransform();
}

UNiagaraComponent* AShipDamageZoneActor::SetEffect(TObjectPtr<UNiagaraComponent>& Slot, const TSoftObjectPtr<UNiagaraSystem>& System,
	UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset, bool bActive)
{
	if (!bActive)
	{
		if (Slot && Slot->IsActive())
		{
			// Let the live particles finish (smoke drifts off, the last sparks fall)
			Slot->Deactivate();
		}
		return Slot;
	}

	if (!IsGameWorldActor() || !Parent)
	{
		return Slot;
	}

	if (!Slot)
	{
		UNiagaraSystem* Loaded = LoadSystemIfPresent(System);
		if (!Loaded)
		{
			return nullptr;
		}
		const bool bHasSocket = Parent->DoesSocketExist(Socket);
		const FTransform Relative = bHasSocket ? Offset : Offset * Fallback;
		Slot = UNiagaraFunctionLibrary::SpawnSystemAttached(Loaded, Parent, bHasSocket ? Socket : NAME_None,
			Relative.GetLocation(), Relative.Rotator(), Relative.GetScale3D(), EAttachLocation::KeepRelativeOffset,
			/*bAutoDestroy*/ false, ENCPoolMethod::None, /*bAutoActivate*/ true, /*bPreCullCheck*/ false);
		return Slot;
	}

	if (!Slot->IsActive())
	{
		Slot->Activate(true);
	}
	return Slot;
}

void AShipDamageZoneActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadArt();
	// The editor shows the intact zone while placing
	ApplyZoneVisual(FShipZoneNetState(), true);
}

void AShipDamageZoneActor::BeginPlay()
{
	Super::BeginPlay();
	// Meshes may have been imported after the actor was placed
	LoadArt();
	bApplied = false;
	bSeenHitSerial = false;

	// F6b: the job point follows its exterior socket (if mounted), then the server spawns the replicated Use target
	SnapOuterJobToMount();
	SpawnOuterJobPoint();
}

void AShipDamageZoneActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const FShipZoneNetState State = Damage ? Damage->GetZoneState(Zone) : FShipZoneNetState();
	const UAirLeakComponent* Leak = UAirLeakComponent::Get(this);
	const bool bLeakNow = Leak ? Leak->IsZoneLeaking(Zone) : (!Damage || Damage->IsZoneLeakingAir(Zone));
	const bool bLeakChanged = bLeakNow != bLeakShown;
	bLeakShown = bLeakNow;

	// F5d: tape, the box's fuse, the rail
	FTTMZoneRepairShown RepairNow;
	if (const UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
	{
		const FShipZoneRepairNetState& Job = Repair->GetZoneRepair(Zone);
		RepairNow.bTaped = Repair->IsZoneTaped(Zone);
		RepairNow.bTapeFlutter = Repair->IsTapeFluttering(Zone);
		RepairNow.bFuseIn = Job.bFuseReseated;
		RepairNow.bRailPopped = Job.bRailPopped;
		RepairNow.bRailBolted = Job.bRailBolted;
		RepairNow.bRailSolid = Job.bRailSolid;
		RepairNow.bPlateSeated = Job.PlateSeat != EPatchPlateSeat::None && Job.Plate != nullptr;
		RepairNow.PlateSeat = static_cast<uint8>(Job.PlateSeat);
		RepairNow.WeldDoneSerial = Job.WeldDoneSerial;
		RepairNow.PlatePopSerial = Job.PlatePopSerial;
	}
	// The hole's hiss: the leak, or the edge whistle round a plug, a seated plate or the tape's last seconds
	if (State.State == EShipZoneState::Holed)
	{
		const EAirLeakPlugKind Plug = Leak ? Leak->GetPlugKind(Zone) : EAirLeakPlugKind::None;
		RepairNow.HissMode = bLeakNow ? 1 : (Plug != EAirLeakPlugKind::None || RepairNow.bPlateSeated || RepairNow.bTapeFlutter) ? 2 : 0;
	}
	const FTTMZoneRepairShown RepairOld = RepairShown;
	const bool bRepairChanged = RepairNow != RepairShown;
	RepairShown = RepairNow;

	if (!bApplied || State != Applied || bLeakChanged || bRepairChanged)
	{
		const bool bFirstLook = !bApplied;
		ApplyZoneVisual(State, bFirstLook);
		ApplyOuterVisual(State);
		Applied = State;
		bApplied = true;
		if (bRepairChanged && !bFirstLook)
		{
			OnRepairShownChanged(RepairOld, State);
		}
	}
	UpdateHoleUseBox();

	// A hit: the burst on every machine. Seeded with the first value seen, so a late joiner or a reset plays nothing.
	if (Damage)
	{
		if (!bSeenHitSerial)
		{
			bSeenHitSerial = true;
			SeenHitSerial = State.HitSerial;
		}
		else if (State.HitSerial != SeenHitSerial)
		{
			SeenHitSerial = State.HitSerial;
			if (UNiagaraSystem* Burst = LoadSystemIfPresent(HitBurstSystem))
			{
				const FTransform At = GetHitBurstWorldTransform();
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Burst, At.GetLocation(), At.Rotator(), FVector::OneVector, true, true, ENCPoolMethod::None, false);
			}
		}
	}

	UpdateZoneSounds(State);
	AnimateVisual(DeltaSeconds);
}

void AShipDamageZoneActor::ApplyHissMode(UNiagaraComponent* Hiss, int32 Mode)
{
	if (Hiss)
	{
		Hiss->SetVariableInt(TTMZoneActorUseLocal::ZoneHissModeParam, Mode);
	}
}

void AShipDamageZoneActor::UpdateZoneSounds(const FShipZoneNetState& State)
{
	using namespace TTMZoneActorUseLocal;
	const UWorld* World = GetWorld();
	if (!IsGameWorldActor() || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	const UAirLeakComponent* Leak = UAirLeakComponent::Get(this);
	const FShipZoneRepairNetState Job = Repair ? Repair->GetZoneRepair(Zone) : FShipZoneRepairNetState();
	const FAirLeakZoneNetState LeakState = Leak ? Leak->GetZoneLeakState(Zone) : FAirLeakZoneNetState();
	const bool bHoled = State.State == EShipZoneState::Holed;
	const bool bCork = bHoled && LeakState.PlugKind == EAirLeakPlugKind::Crew;
	const FVector HoleAt = GetHoleWorldTransform().GetLocation();

	// The fire's size: the spread clock's third, shrunk by the foam on it
	const int32 Step = FMath::Clamp<int32>(Job.FireSizeStep, 0, 2);
	FireSizeShown = FMath::Max(ZoneFireMinSize, ZoneFireSizeSteps[Step] * (1.0f - ZoneFireFoamShrink * FMath::Clamp(Job.FoamProgress, 0.0f, 1.0f)));
	if (UNiagaraComponent* Fire = GetFireEffect())
	{
		if (FMath::Abs(FireSizeShown - FireSizeApplied) > 0.01f || !Fire->IsActive())
		{
			FireSizeApplied = FireSizeShown;
			Fire->SetVariableFloat(ZoneFireSizeParam, FireSizeShown);
		}
	}

	// Loops (each stops itself with a short fade when its condition ends)
	const uint8 HissMode = RepairShown.HissMode;
	const bool bPlugWhistle = HissMode == 2 && !bCork && !RepairShown.bTapeFlutter;
	URepairSfxSubsystem::SetLoopAt(LeakLoop, Root, HoleAt, TEXT("LeakHiss"), bHoled && HissMode == 1);
	URepairSfxSubsystem::SetLoopAt(WhistleLoop, Root, HoleAt, TEXT("PlugWhistle"), bPlugWhistle);
	URepairSfxSubsystem::SetLoopAt(CorkLoop, Root, HoleAt, TEXT("CorkWhistle"), bCork);
	URepairSfxSubsystem::SetLoopAt(FlutterLoop, Root, HoleAt, TEXT("TapeFlutter"), bHoled && RepairShown.bTapeFlutter);
	URepairSfxSubsystem::SetLoopAt(RatchetLoop, Root, GetWrenchJobWorldTransform().GetLocation(), TEXT("WrenchRatchet"), Job.bWrenching);
	URepairSfxSubsystem::SetLoopAt(FireLoop, Root, GetFireWorldTransform().GetLocation(), TEXT("FireCrackle"), State.bOnFire, FireSizeShown);

	// Tape rips while someone tapes the hole
	const double Now = World->GetTimeSeconds();
	if (Job.bTaping)
	{
		if (Now >= NextTapeRipTime)
		{
			NextTapeRipTime = Now + ZoneTapeRipSeconds;
			URepairSfxSubsystem::PlayVariantAt(this, TEXT("TapeRip"), ZoneTapeRipVariants, HoleAt);
		}
	}
	else
	{
		NextTapeRipTime = 0.0;
	}

	// One-shots from replicated changes; seeded with the first values seen so a late joiner or a reset plays nothing
	if (!bSoundsSeeded)
	{
		bSoundsSeeded = true;
		SoundSeenBurstTime = LeakState.BurstStartServerTime;
		bSoundSeenFire = State.bOnFire;
		SoundSeenFireStep = Job.FireSizeStep;
		SoundSeenLossSerial = LeakState.LossSerial;
		bSoundSeenCork = bCork;
		return;
	}
	if (LeakState.BurstStartServerTime != SoundSeenBurstTime)
	{
		// A new hole: the decompression bang
		SoundSeenBurstTime = LeakState.BurstStartServerTime;
		if (SoundSeenBurstTime >= 0.0)
		{
			PlayKitSound(TEXT("LeakBurst"), HoleAt);
		}
	}
	if (LeakState.LossSerial != SoundSeenLossSerial)
	{
		SoundSeenLossSerial = LeakState.LossSerial;
		PlayKitSound(TEXT("LostOverboard"), HoleAt);
	}
	if (bCork != bSoundSeenCork)
	{
		bSoundSeenCork = bCork;
		PlayKitSound(bCork ? TEXT("CorkThwump") : TEXT("CorkPop"), HoleAt);
	}
	if (State.bOnFire && bSoundSeenFire && Job.FireSizeStep > SoundSeenFireStep)
	{
		PlayKitSound(TEXT("FireWhoomph"), GetFireWorldTransform().GetLocation());
	}
	SoundSeenFireStep = Job.FireSizeStep;
	if (State.bOnFire != bSoundSeenFire)
	{
		bSoundSeenFire = State.bOnFire;
		if (!State.bOnFire)
		{
			// Put out (or burnt out): a puff of steam straight up and the hiss
			const FVector FireAt = GetFireWorldTransform().GetLocation();
			SpawnKitFxOnce(SteamSystem, FTransform(FRotator(90.0f, 0.0f, 0.0f), FireAt));
			PlayKitSound(TEXT("SteamHiss"), FireAt);
		}
		else
		{
			PlayKitSound(TEXT("FireWhoomph"), GetFireWorldTransform().GetLocation());
		}
	}
}

FTransform AShipDamageZoneActor::GetHoleWorldTransform() const
{
	return GetActorTransform();
}

// ---------------------------------------------------------------------------------------------------------------
// F5.3: Use on the open hole

void AShipDamageZoneActor::UpdateHoleUseBox()
{
	if (!HoleUseBox || !IsGameWorldActor())
	{
		return;
	}
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	bool bOn = false;
	if (Damage && Repair)
	{
		const EShipZoneState ZoneState = Damage->GetZoneState(Zone).State;
		// The open hole (no plate on it), or the engine bay's junction box while it is broken or dented (F5.6)
		bOn = (ShipRepair::HasPlateJob(Zone) && ZoneState == EShipZoneState::Holed && Repair->GetZoneRepair(Zone).PlateSeat == EPatchPlateSeat::None)
			|| (Zone == EShipDamageZone::EngineBay && (ZoneState == EShipZoneState::Holed || ZoneState == EShipZoneState::Dented));
	}
	if (bOn == bHoleUseBoxOn)
	{
		return;
	}
	bHoleUseBoxOn = bOn;
	if (bOn)
	{
		FVector Extent;
		const FTransform At = GetUseBoxWorldTransform(Extent);
		HoleUseBox->SetBoxExtent(Extent);
		HoleUseBox->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation());
	}
	HoleUseBox->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

FTransform AShipDamageZoneActor::GetUseBoxWorldTransform(FVector& OutExtent) const
{
	// 3 cm in front of the hole point, square to the wall, 70 x 70 cm
	OutExtent = FVector(3.0f, 35.0f, 35.0f);
	const FTransform Hole = GetHoleWorldTransform();
	return FTransform(Hole.GetRotation(), Hole.GetLocation() + Hole.GetUnitAxis(EAxis::X) * 3.0f);
}

ETTMZoneUseAction AShipDamageZoneActor::GetUseActionFor(const APlayerController* User) const
{
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Repair || !bHoleUseBoxOn)
	{
		return ETTMZoneUseAction::None;
	}
	if (Zone == EShipDamageZone::EngineBay)
	{
		switch (Repair->GetBoxActionFor(Pawn))
		{
		case EJunctionBoxAction::Reseat:	return ETTMZoneUseAction::BoxReseat;
		case EJunctionBoxAction::Shut:		return ETTMZoneUseAction::BoxShut;
		case EJunctionBoxAction::Smack:		return ETTMZoneUseAction::BoxSmack;
		default:							return ETTMZoneUseAction::None;
		}
	}
	return ARepairTool::GetHeldToolOfKind(Pawn, ERepairToolKind::DuctTape) ? ETTMZoneUseAction::Tape : ETTMZoneUseAction::None;
}

FText AShipDamageZoneActor::GetUsePrompt() const
{
	return Zone == EShipDamageZone::EngineBay ? LOCTEXT("PromptBox", "Junction box") : LOCTEXT("PromptHole", "Hull breach");
}

FText AShipDamageZoneActor::GetUsePromptFor(const APlayerController* User) const
{
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	const FShipRepairTuning Tuning = Repair ? Repair->GetTuning() : FShipRepairTuning();
	switch (GetUseActionFor(User))
	{
	case ETTMZoneUseAction::Tape:
		return FText::Format(LOCTEXT("PromptTape", "Tape over the hole ({0} s)"), FText::AsNumber(FMath::RoundToInt(Tuning.TapeHoldSeconds)));
	case ETTMZoneUseAction::BoxReseat:
		return FText::Format(LOCTEXT("PromptReseat", "Reseat the fuse ({0} s)"), FText::AsNumber(FMath::RoundToInt(Tuning.BoxReseatSeconds)));
	case ETTMZoneUseAction::BoxShut:
		return LOCTEXT("PromptShut", "Shut the box");
	case ETTMZoneUseAction::BoxSmack:
		return LOCTEXT("PromptSmack", "Smack it (works half the time)");
	default:
		break;
	}
	const ARepairTool* Held = ARepairTool::GetHeldTool(User ? User->GetPawn() : nullptr);
	if (Held && Held->GetToolKind() == ERepairToolKind::Welder)
	{
		return LOCTEXT("PromptHoleWeld", "Weld");
	}
	if (Held && Held->GetToolKind() == ERepairToolKind::PatchPlate)
	{
		return LOCTEXT("PromptHolePlate", "Press the plate flat on the hole");
	}
	const float TapeLeft = Repair ? Repair->GetTapeSecondsLeft(Zone) : -1.0f;
	if (TapeLeft >= 0.0f)
	{
		return FText::Format(LOCTEXT("PromptHoleTaped", "Hull breach (taped, {0} s)"), FText::AsNumber(FMath::CeilToInt(TapeLeft)));
	}
	return GetUsePrompt();
}

float AShipDamageZoneActor::GetUseHoldSecondsFor(const APlayerController* User) const
{
	const ETTMZoneUseAction* Locked = LockedUseAction.Find(User);
	const ETTMZoneUseAction Action = Locked ? *Locked : GetUseActionFor(User);
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	const FShipRepairTuning Tuning = Repair ? Repair->GetTuning() : FShipRepairTuning();
	switch (Action)
	{
	case ETTMZoneUseAction::Tape:		return Tuning.TapeHoldSeconds;
	case ETTMZoneUseAction::BoxReseat:	return Tuning.BoxReseatSeconds;
	default:							return 0.0f;
	}
}

bool AShipDamageZoneActor::CanUse(const APlayerController* User) const
{
	return bHoleUseBoxOn;
}

bool AShipDamageZoneActor::CanContinueUse(const APlayerController* User) const
{
	// The hold ends if what it started as is no longer the job (the roll or wrench dropped, the zone changed, a fire)
	const ETTMZoneUseAction* Locked = LockedUseAction.Find(User);
	if (!Locked || *Locked == ETTMZoneUseAction::None)
	{
		return true;
	}
	if (GetUseActionFor(User) != *Locked)
	{
		return false;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (!Repair)
	{
		return false;
	}
	if (*Locked == ETTMZoneUseAction::Tape)
	{
		return Repair->GetTapeRefusal(Zone, ARepairTool::GetHeldToolOfKind(User->GetPawn(), ERepairToolKind::DuctTape)).IsEmpty();
	}
	return Repair->GetBoxRefusal(EJunctionBoxAction::Reseat, nullptr).IsEmpty();
}

bool AShipDamageZoneActor::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	using namespace TTMZoneActorUseLocal;

	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	const ETTMZoneUseAction Action = GetUseActionFor(User);
	const ARepairTool* Held = ARepairTool::GetHeldTool(User ? User->GetPawn() : nullptr);

	// The junction box: the fire, the bill
	if (Zone == EShipDamageZone::EngineBay)
	{
		const FText Refusal = Repair ? Repair->GetJobRefusal(Zone, true) : FText::GetEmpty();
		if (!Refusal.IsEmpty())
		{
			OutWarning = ZoneWarningFromRefusal(Refusal);
			return true;
		}
		if (Action == ETTMZoneUseAction::BoxSmack && Repair)
		{
			const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
			if (Damage && Damage->GetZoneState(Zone).State == EShipZoneState::Holed)
			{
				// The wrong-tool hint (amber, F5.14): the sure way needs the wrench
				OutWarning = LOCTEXT("WarnSmackWrench", "the sure way needs the wrench");
				return true;
			}
		}
		return false;
	}

	if (Action == ETTMZoneUseAction::Tape)
	{
		const FText Refusal = Repair ? Repair->GetTapeRefusal(Zone, Held) : FText::GetEmpty();
		if (!Refusal.IsEmpty())
		{
			OutWarning = ZoneWarningFromRefusal(Refusal);
			return true;
		}
		return false;
	}

	const FText Refusal = Repair ? Repair->GetHoleCoverRefusal(Zone) : FText::GetEmpty();
	if (!Refusal.IsEmpty())
	{
		OutWarning = ZoneWarningFromRefusal(Refusal);
		return true;
	}
	const ERepairToolKind Kind = Held ? Held->GetToolKind() : ERepairToolKind::Wrench;
	if (Held && Kind == ERepairToolKind::Welder)
	{
		OutWarning = LOCTEXT("WarnNeedPlate", "Hold a patch plate over the hole first");
	}
	else if (Held && Kind == ERepairToolKind::PatchPlate)
	{
		OutWarning = LOCTEXT("WarnPressPlate", "it clunks on by itself");
		return false;
	}
	else if (Repair && Repair->IsZoneTaped(Zone))
	{
		OutWarning = LOCTEXT("WarnTaped", "weld a plate over the tape before it peels");
	}
	else
	{
		OutWarning = LOCTEXT("WarnNeedKit", "patch plate and welder, or tape: repair locker");
	}
	return true;
}

bool AShipDamageZoneActor::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	const ETTMZoneUseAction Action = GetUseActionFor(User);
	const ARepairTool* Held = ARepairTool::GetHeldTool(User ? User->GetPawn() : nullptr);
	if (!Repair)
	{
		return false;
	}
	switch (Action)
	{
	case ETTMZoneUseAction::Tape:
		OutRefusal = Repair->GetTapeRefusal(Zone, Held);
		return OutRefusal.IsEmpty();
	case ETTMZoneUseAction::BoxReseat:
		OutRefusal = Repair->GetBoxRefusal(EJunctionBoxAction::Reseat, User);
		return OutRefusal.IsEmpty();
	case ETTMZoneUseAction::BoxShut:
		OutRefusal = Repair->GetBoxRefusal(EJunctionBoxAction::Shut, User);
		return OutRefusal.IsEmpty();
	case ETTMZoneUseAction::BoxSmack:
		OutRefusal = Repair->GetBoxRefusal(EJunctionBoxAction::Smack, User);
		return OutRefusal.IsEmpty();
	default:
		break;
	}

	// Nothing to do on the bare hole itself: say what it needs
	const FText Refusal = Repair->GetHoleCoverRefusal(Zone);
	if (!Refusal.IsEmpty())
	{
		OutRefusal = Refusal;
	}
	else if (Held && Held->GetToolKind() == ERepairToolKind::Welder)
	{
		OutRefusal = LOCTEXT("RefuseNeedPlate", "[Ship] Hold a patch plate over the hole first (the welder welds a seated plate).");
	}
	else if (Held && Held->GetToolKind() == ERepairToolKind::PatchPlate)
	{
		OutRefusal = LOCTEXT("RefusePressPlate", "[Ship] Push the plate flat against the hole, held level with it: it clunks on by itself.");
	}
	else
	{
		OutRefusal = LOCTEXT("RefuseNeedKit", "[Ship] Hull breach: get a patch plate and the welder (or the tape) from the repair kit (port, by the cockpit door).");
	}
	return false;
}

void AShipDamageZoneActor::OnUseStarted(APlayerController* User)
{
	const ETTMZoneUseAction Action = GetUseActionFor(User);
	LockedUseAction.Add(User, Action);
	// The job's sound on every machine (the tape rips, the ratchet), from the replicated repair state
	if (UShipRepairComponent* Repair = (Action == ETTMZoneUseAction::Tape || Action == ETTMZoneUseAction::BoxReseat) ? UShipRepairComponent::Get(this) : nullptr)
	{
		Repair->SetJobSoundCue(Zone, Action == ETTMZoneUseAction::BoxReseat, true);
	}
}

void AShipDamageZoneActor::OnUseStopped(APlayerController* User, bool bCompleted)
{
	const ETTMZoneUseAction* Action = LockedUseAction.Find(User);
	if (Action && (*Action == ETTMZoneUseAction::Tape || *Action == ETTMZoneUseAction::BoxReseat))
	{
		if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
		{
			Repair->SetJobSoundCue(Zone, *Action == ETTMZoneUseAction::BoxReseat, false);
		}
	}
	// OnUseCompleted follows a completed hold and still needs the locked action
	if (!bCompleted)
	{
		LockedUseAction.Remove(User);
	}
}

void AShipDamageZoneActor::OnUseCompleted(APlayerController* User)
{
	ETTMZoneUseAction Action = ETTMZoneUseAction::None;
	LockedUseAction.RemoveAndCopyValue(User, Action);
	UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (!Repair || !User)
	{
		return;
	}
	switch (Action)
	{
	case ETTMZoneUseAction::Tape:		Repair->ServerTapeHole(Zone, User, TEXT("Tape")); break;
	case ETTMZoneUseAction::BoxReseat:	Repair->ServerBoxAction(EJunctionBoxAction::Reseat, User); break;
	case ETTMZoneUseAction::BoxShut:	Repair->ServerBoxAction(EJunctionBoxAction::Shut, User); break;
	case ETTMZoneUseAction::BoxSmack:	Repair->ServerBoxAction(EJunctionBoxAction::Smack, User); break;
	default:							break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// F5d cosmetics (every machine)

void AShipDamageZoneActor::OnRepairShownChanged(const FTTMZoneRepairShown& Old, const FShipZoneNetState& State)
{
	// F5.5: the tape peeled (60 s, a hit, a kick): the strips go out of the hole with a raspberry. Not when a weld or a
	// state change took it (the zone is no longer Holed then).
	if (Old.bTaped && !RepairShown.bTaped && State.State == EShipZoneState::Holed)
	{
		const FTransform Hole = GetHoleWorldTransform();
		SpawnKitFxOnce(TapePeelSystem, Hole);
		PlayKitSound(TEXT("TapePeel"), Hole.GetLocation());
	}

	// F5.4: the plate. Seated: the clunk; let go of (Held to Stuck): the magnets clack crooked; knocked off: the clang.
	const FTransform Seat = GetPatchSeatWorldTransform();
	if (RepairShown.bPlateSeated && !Old.bPlateSeated)
	{
		PlayKitSound(TEXT("PlateClunk"), Seat.GetLocation());
	}
	else if (RepairShown.bPlateSeated && Old.PlateSeat == static_cast<uint8>(EPatchPlateSeat::Held) && RepairShown.PlateSeat == static_cast<uint8>(EPatchPlateSeat::Stuck))
	{
		PlayKitSound(TEXT("MagnetClack"), Seat.GetLocation());
	}
	if (RepairShown.PlatePopSerial != Old.PlatePopSerial)
	{
		PlayKitSound(TEXT("PlatePopClang"), Seat.GetLocation());
	}
	// The weld is done: KA-CLANK and the ring of sparks round the plate
	if (RepairShown.WeldDoneSerial != Old.WeldDoneSerial)
	{
		SpawnKitFxOnce(WeldDoneSystem, Seat);
		PlayKitSound(TEXT("WeldDone"), Seat.GetLocation());
	}
}

void AShipDamageZoneActor::PlaceTapeFlap(UStaticMeshComponent* Flap, UStaticMeshComponent* Parent, bool bShow, bool bPlaceholder, const FTransform& Fallback)
{
	using namespace TTMZoneActorUseLocal;

	if (!Flap || !Parent)
	{
		return;
	}
	static const FName FlapSocket(TEXT("Flap"));
	const bool bHasSocket = Parent->DoesSocketExist(FlapSocket);
	// The rebuilt taped meshes carry the loose end as SM_Zone_TapeFlap at "Flap"; the old ones have it baked in
	const bool bVisible = bShow && (bHasSocket || bPlaceholder) && Flap->GetStaticMesh() != nullptr;
	Flap->SetVisibility(bVisible);
	if (!bVisible)
	{
		return;
	}
	AttachToSocketOr(Flap, Parent, FlapSocket, Fallback);
	FlapRestRelative = Flap->GetRelativeTransform();
	if (Flap->GetStaticMesh() == PlaceholderCube)
	{
		FlapRestRelative = ZoneFlapPlaceholder * FlapRestRelative;
	}
	Flap->SetRelativeTransform(FTransform(FRotator(ZoneFlapRestDeg, 0.0f, 0.0f)) * FlapRestRelative);
}

void AShipDamageZoneActor::AnimateTapeFlap(UStaticMeshComponent* Flap, float DeltaSeconds)
{
	using namespace TTMZoneActorUseLocal;

	if (!Flap || !Flap->IsVisible() || !RepairShown.bTapeFlutter)
	{
		return;
	}
	// A 4-6 Hz wobble between 15 and 55 degrees (two sines so it never looks like a metronome)
	FlapClock += DeltaSeconds;
	const float Wobble = 0.6f * FMath::Sin(FlapClock * 2.0f * PI * 4.3f) + 0.4f * FMath::Sin(FlapClock * 2.0f * PI * 5.9f + 1.3f);
	const float Angle = FMath::Lerp(ZoneFlapFlutterMinDeg, ZoneFlapFlutterMaxDeg, 0.5f + 0.5f * Wobble);
	Flap->SetRelativeTransform(FTransform(FRotator(Angle, 0.0f, 0.0f)) * FlapRestRelative);
}

AShipDamageZoneActor* AShipDamageZoneActor::FindZoneActor(const UObject* WorldContextObject, EShipDamageZone InZone)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AShipDamageZoneActor> It(World); It; ++It)
	{
		if (It->Zone == InZone)
		{
			return *It;
		}
	}
	return nullptr;
}

void AShipDamageZoneActor::SnapToMount()
{
	if (!MountActor || MountSocket.IsNone())
	{
		return;
	}
	TInlineComponentArray<UStaticMeshComponent*> Meshes(MountActor);
	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh && Mesh->DoesSocketExist(MountSocket))
		{
			const FTransform Target = Mesh->GetSocketTransform(MountSocket, RTS_World);
#if WITH_EDITOR
			Modify();
#endif
			SetActorLocationAndRotation(Target.GetLocation(), Target.GetRotation());
			return;
		}
	}
	UE_LOG(LogShipDamage, Warning, TEXT("[Damage] %s: %s has no socket %s to snap to."), *GetName(), *GetNameSafe(MountActor), *MountSocket.ToString());
}

#undef LOCTEXT_NAMESPACE
