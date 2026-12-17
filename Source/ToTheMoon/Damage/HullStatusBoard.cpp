// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/HullStatusBoard.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/AirLeakComponent.h"
#include "Repair/ShipRepairComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace TTMHullBoardLocal
{
	/** The board's lamp socket per zone (the art's ids: Hold, ThrusterPort, ThrusterStarboard). */
	const TCHAR* BoardSocketName(EShipDamageZone Zone)
	{
		switch (Zone)
		{
		case EShipDamageZone::Nose:				return TEXT("Zone_Nose");
		case EShipDamageZone::CabinPort:		return TEXT("Zone_CabinPort");
		case EShipDamageZone::CabinStarboard:	return TEXT("Zone_CabinStarboard");
		case EShipDamageZone::CargoHold:		return TEXT("Zone_Hold");
		case EShipDamageZone::EngineBay:		return TEXT("Zone_EngineBay");
		case EShipDamageZone::ThrusterLeft:		return TEXT("Zone_ThrusterPort");
		case EShipDamageZone::ThrusterRight:	return TEXT("Zone_ThrusterStarboard");
		case EShipDamageZone::Antenna:			return TEXT("Zone_Antenna");
		default:								return TEXT("None");
		}
	}

	/** Socket positions from Art/FirstPlayable/import_report_DamageZones.txt, used while the board mesh is missing. */
	FVector BoardSocketFallback(EShipDamageZone Zone)
	{
		switch (Zone)
		{
		case EShipDamageZone::Nose:				return FVector(11.4f, 0.0f, 8.1f);
		case EShipDamageZone::CabinPort:		return FVector(3.8f, -6.5f, 8.1f);
		case EShipDamageZone::CabinStarboard:	return FVector(3.8f, 6.5f, 8.1f);
		case EShipDamageZone::CargoHold:		return FVector(-3.6f, 0.0f, 8.1f);
		case EShipDamageZone::EngineBay:		return FVector(-11.4f, 0.0f, 8.1f);
		case EShipDamageZone::ThrusterLeft:		return FVector(-7.5f, -34.0f, 8.1f);
		case EShipDamageZone::ThrusterRight:	return FVector(-7.5f, 34.0f, 8.1f);
		case EShipDamageZone::Antenna:			return FVector(10.5f, 17.0f, 8.1f);
		default:								return FVector::ZeroVector;
		}
	}

	bool BoardBlinkOn(double TimeSeconds, float Period, float OnTime)
	{
		const double SafePeriod = FMath::Max(0.05, static_cast<double>(Period));
		return FMath::Fmod(TimeSeconds, SafePeriod) < static_cast<double>(OnTime);
	}
}

AHullStatusBoard::AHullStatusBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = false;

	Board = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Board"));
	SetRootComponent(Board);
	Board->SetMobility(EComponentMobility::Movable);
	Board->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);	// the mesh's UCX: a thrown cup bounces off
	Board->SetCanEverAffectNavigation(false);

	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		UStaticMeshComponent* Lens = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Lens_%s"), ShipDamage::GetZoneId(Zone)));
		Lens->SetupAttachment(Board, FName(TTMHullBoardLocal::BoardSocketName(Zone)));
		Lens->SetMobility(EComponentMobility::Movable);
		Lens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lens->SetCanEverAffectNavigation(false);
		Lens->SetGenerateOverlapEvents(false);
		Lenses.Add(Lens);
	}

	BoardMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard")));
	LensOffMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard_Lens_Off")));
	LensOkMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard_Lens_Ok")));
	LensDentMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard_Lens_Dent")));
	LensPatchMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard_Lens_Patch")));
	LensHoleMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard_Lens_Hole")));
	LensFireMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard_Lens_Fire")));
	LensHoleHeldMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_HullBoard_Lens_HoleHeld")));
}

void AHullStatusBoard::LoadArt()
{
	TTMFlightDeckAssets::ApplyMesh(Board, BoardMesh);

	// Index = EHullBoardLens
	LensMeshes.Reset();
	LensMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(LensOffMesh));
	LensMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(LensOkMesh));
	LensMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(LensDentMesh));
	LensMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(LensPatchMesh));
	LensMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(LensHoleMesh));
	LensMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(LensFireMesh));
	UStaticMesh* HoleHeld = TTMFlightDeckAssets::LoadMeshIfPresent(LensHoleHeldMesh);
	LensMeshes.Add(HoleHeld ? HoleHeld : LensMeshes[static_cast<int32>(EHullBoardLens::Hole)].Get());	// the steady Hole lens until it is made
	static_assert(static_cast<int32>(EHullBoardLens::HoleHeld) == 6, "LensMeshes is indexed by EHullBoardLens");

	// Lamps on their sockets (or the import report's positions while the board mesh is missing)
	for (int32 Index = 0; Index < Lenses.Num() && Index < ShipDamage::ZoneCount; ++Index)
	{
		UStaticMeshComponent* Lens = Lenses[Index];
		if (!Lens)
		{
			continue;
		}
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const FName Socket(TTMHullBoardLocal::BoardSocketName(Zone));
		if (Board->DoesSocketExist(Socket))
		{
			Lens->AttachToComponent(Board, FAttachmentTransformRules::KeepRelativeTransform, Socket);
			Lens->SetRelativeTransform(FTransform::Identity);
		}
		else
		{
			Lens->AttachToComponent(Board, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			Lens->SetRelativeTransform(FTransform(TTMHullBoardLocal::BoardSocketFallback(Zone)));
		}
	}
	ShownLens.Reset();
}

void AHullStatusBoard::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadArt();
	ShowLenses(0.0, true);
}

void AHullStatusBoard::BeginPlay()
{
	Super::BeginPlay();
	LoadArt();
	ShowLenses(0.0, true);
}

EHullBoardLens AHullStatusBoard::GetLensFor(EShipDamageZone Zone, const FShipZoneNetState& State, double TimeSeconds) const
{
	if (!bPowered)
	{
		return EHullBoardLens::Off;
	}
	if (State.bOnFire)
	{
		return TTMHullBoardLocal::BoardBlinkOn(TimeSeconds, FirePeriodSeconds, FireOnSeconds) ? EHullBoardLens::Fire : EHullBoardLens::Off;
	}
	switch (State.State)
	{
	case EShipZoneState::Dented:	return EHullBoardLens::Dent;
	case EShipZoneState::Patched:	return EHullBoardLens::Patch;
	case EShipZoneState::Holed:
	{
		// F5.10: a hull hole blinks only while air goes out; held (plate, tape, a plug) or docked it is a steady red
		const UAirLeakComponent* Leak = ShipDamage::CanZoneLeakAir(Zone) ? UAirLeakComponent::Get(this) : nullptr;
		if (Leak && !Leak->IsZoneLeaking(Zone))
		{
			// Held by tape, a plate or a plug: the held lens; docked (no pull) just the steady hole
			const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
			const bool bHeld = Leak->IsZonePlugged(Zone) || (Repair && Repair->IsLeakSuppressed(Zone));
			return bHeld ? EHullBoardLens::HoleHeld : EHullBoardLens::Hole;
		}
		return TTMHullBoardLocal::BoardBlinkOn(TimeSeconds, HolePeriodSeconds, HoleOnSeconds) ? EHullBoardLens::Hole : EHullBoardLens::Off;
	}
	default:						return EHullBoardLens::Ok;
	}
}

void AHullStatusBoard::ShowLenses(double TimeSeconds, bool bForce)
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (ShownLens.Num() != Lenses.Num())
	{
		ShownLens.Init(EHullBoardLens::Off, Lenses.Num());
		bForce = true;
	}

	for (int32 Index = 0; Index < Lenses.Num() && Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const FShipZoneNetState State = Damage ? Damage->GetZoneState(Zone) : FShipZoneNetState();
		// No damage component (the editor viewport): the lamps show Ok so the board reads as "on" while placing
		const EHullBoardLens Lens = GetLensFor(Zone, State, TimeSeconds);
		if (!bForce && ShownLens[Index] == Lens)
		{
			continue;
		}
		ShownLens[Index] = Lens;

		UStaticMeshComponent* LensComponent = Lenses[Index];
		const int32 LensIndex = static_cast<int32>(Lens);
		UStaticMesh* Mesh = LensMeshes.IsValidIndex(LensIndex) ? LensMeshes[LensIndex] : nullptr;
		if (LensComponent)
		{
			if (Mesh && LensComponent->GetStaticMesh() != Mesh)
			{
				LensComponent->SetStaticMesh(Mesh);
			}
			LensComponent->SetVisibility(Mesh != nullptr);
		}
	}
}

void AHullStatusBoard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	ShowLenses(World ? World->GetRealTimeSeconds() : 0.0, false);
}

void AHullStatusBoard::SnapToMount()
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
