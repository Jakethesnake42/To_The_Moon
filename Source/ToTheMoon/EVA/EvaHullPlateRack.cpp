// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaHullPlateRack.h"
#include "EVA/EvaAirlock.h"
#include "Repair/RepairTool.h"
#include "EVA/EvaOutsideTools.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "EvaHullPlateRack"

namespace TTMEvaRackLocal
{
	/** Server recount period (s). */
	constexpr float EvaRackRecountPeriod = 0.5f;

	/** Most plates a rack builds hooks for (the tuning is clamped to it). */
	constexpr int32 EvaRackMaxPlates = 12;

	/** The art's plate slots: Home_Plate_1..4 (front to back). */
	constexpr int32 EvaRackArtSlots = 4;

	FName EvaRackSlotSocket(int32 Index)
	{
		return FName(*FString::Printf(TEXT("Home_Plate_%d"), Index + 1));
	}
}

AEvaHullPlateRack::AEvaHullPlateRack()
{
	DebugTag = TEXT("RACK");
	// Placeholder: a 20 x 120 x 140 cm frame on the wall (+X is the room side); plates stand in front of it
	Body->SetRelativeLocation(FVector(-10.0f, 0.0f, 90.0f));
	Body->SetRelativeScale3D(FVector(0.2f, 1.2f, 1.4f));
	Label->SetRelativeLocation(FVector(1.0f, 0.0f, 162.0f));
	Label->SetText(LOCTEXT("RackLabel", "HULL PLATES"));

	ArtBodyMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Airlock_PlateRack")));
	PlateMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_HullPlate")));
	// F6b: the hull plate (no lanyard; the rivet job's plate)
	PlateClass = AEvaHullPlateTool::StaticClass();

	DisplayPlates = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("DisplayPlates"));
	DisplayPlates->SetupAttachment(Root);
	DisplayPlates->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DisplayPlates->SetCanEverAffectNavigation(false);
	DisplayPlates->SetGenerateOverlapEvents(false);
}

void AEvaHullPlateRack::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshDisplayPlates();
}

void AEvaHullPlateRack::RefreshDisplayPlates()
{
	using namespace TTMEvaRackLocal;

	if (!DisplayPlates)
	{
		return;
	}
	DisplayPlates->ClearInstances();
	UStaticMesh* Plate = PlateClass ? nullptr : TTMFlightDeckAssets::LoadMeshIfPresent(PlateMesh);
	if (!Plate || !bBodyArt || !Body)
	{
		DisplayPlates->SetVisibility(false);
		return;
	}
	if (DisplayPlates->GetStaticMesh() != Plate)
	{
		DisplayPlates->SetStaticMesh(Plate);
	}
	// One on each of the art's slots the tuning fills (the rack's own frame: instances are relative to the root)
	const int32 Count = FMath::Min(FMath::Clamp(AEvaAirlock::GetTuningFor(this).HullPlatesOnRack, 0, EvaRackMaxPlates), EvaRackArtSlots);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FName Socket = EvaRackSlotSocket(Index);
		if (Body->DoesSocketExist(Socket))
		{
			const FTransform At = Body->GetSocketTransform(Socket, RTS_Actor);
			DisplayPlates->AddInstance(FTransform(At.GetRotation(), At.GetLocation()));
		}
	}
	DisplayPlates->SetVisibility(DisplayPlates->GetInstanceCount() > 0);
}

void AEvaHullPlateRack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvaHullPlateRack, PlatesOnRack);
}

AEvaHullPlateRack* AEvaHullPlateRack::Get(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AEvaHullPlateRack> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AEvaHullPlateRack::BeginPlay()
{
	using namespace TTMEvaRackLocal;

	// The hooks before ARepairToolHome::BeginPlay spawns the plates (server; clients only show the count). A rack whose
	// Hooks were set by hand keeps them.
	if (HasAuthority() && Hooks.Num() == 0)
	{
		const int32 Count = FMath::Clamp(AEvaAirlock::GetTuningFor(this).HullPlatesOnRack, 0, EvaRackMaxPlates);
		// Plates face out along +X like the repair locker's patch plates, standing one behind the other
		const FRotator PlateFacingOut(-90.0f, 0.0f, 0.0f);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FRepairToolHook Hook;
			Hook.ToolClass = PlateClass;
			Hook.Transform = FTransform(PlateFacingOut, FVector(8.0f + Index * PlateSpacingCm, 0.0f, 80.0f));
			// With the art: the rack's slots, front to back (past the fourth: the placeholder spots)
			Hook.Socket = Index < EvaRackArtSlots ? EvaRackSlotSocket(Index) : NAME_None;
			Hooks.Add(Hook);
		}
		if (!PlateClass)
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s: no PlateClass yet (F6b's hull plate): the rack stays empty."), *GetName());
		}
	}

	Super::BeginPlay();
	RefreshDisplayPlates();

	if (HasAuthority())
	{
		RecountPlates();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(RecountTimerHandle, this, &AEvaHullPlateRack::RecountPlates, EvaRackRecountPeriod, true);
		}
	}
	RefreshLabel();
}

void AEvaHullPlateRack::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RecountTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AEvaHullPlateRack::RecountPlates()
{
	int32 Count = 0;
	for (const ARepairTool* Tool : GetTools())
	{
		if (IsValid(Tool) && Tool->IsOnHook())
		{
			++Count;
		}
	}
	if (Count != PlatesOnRack)
	{
		PlatesOnRack = Count;
		RefreshLabel();
	}
}

void AEvaHullPlateRack::OnRep_PlatesOnRack()
{
	RefreshLabel();
}

void AEvaHullPlateRack::RefreshLabel()
{
	if (Label && !bBodyArt)
	{
		Label->SetText(FText::Format(LOCTEXT("RackLabelCount", "HULL PLATES  {0}"), PlatesOnRack));
	}
}

#undef LOCTEXT_NAMESPACE
