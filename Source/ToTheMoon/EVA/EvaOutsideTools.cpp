// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaOutsideTools.h"
#include "EVA/EvaJobComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Physics/GrabbableComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMEvaToolsLocal
{
	/** The engine's placeholder shapes (100 cm across) until the SM_Tool_* art is imported. */
	const TCHAR* const EvaToolCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const EvaToolCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	TSoftObjectPtr<UStaticMesh> EvaToolArt(const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name));
	}

	/** The hull plate's rivet sockets (SM_Tool_HullPlate), one per rivet in order. */
	const FName EvaPlateRivetSockets[4] = { TEXT("Rivet_1"), TEXT("Rivet_2"), TEXT("Rivet_3"), TEXT("Rivet_4") };
}

// Mallet

AEvaMalletTool::AEvaMalletTool()
{
	ToolKind = ERepairToolKind::Mallet;
	MassKg = 2.0f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> MalletShape(TTMEvaToolsLocal::EvaToolCubePath);
	SetPlaceholderMesh(MalletShape.Get(), FVector(0.46f, 0.05f, 0.05f));
	ArtMesh = TTMEvaToolsLocal::EvaToolArt(TEXT("SM_Tool_Mallet"));
	// The striking face (+Z) toward the view, the handle (+X) up: the head stands above the frame's bottom right
	ArtAimAxis = FVector(0.0f, 0.0f, 1.0f);
	ArtAimUp = FVector(1.0f, 0.0f, 0.0f);
	HeldAimAxis = FVector(0.0f, 0.0f, 1.0f);
	HeldAimUp = FVector(1.0f, 0.0f, 0.0f);
}

// Rivet gun

AEvaRivetGunTool::AEvaRivetGunTool()
{
	ToolKind = ERepairToolKind::RivetGun;
	MassKg = 3.0f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> GunShape(TTMEvaToolsLocal::EvaToolCubePath);
	SetPlaceholderMesh(GunShape.Get(), FVector(0.38f, 0.10f, 0.16f));
	ArtMesh = TTMEvaToolsLocal::EvaToolArt(TEXT("SM_Tool_RivetGun"));
	ArtAimAxis = FVector(1.0f, 0.0f, 0.0f);
	ArtAimUp = FVector(0.0f, 0.0f, 1.0f);
	HeldAimAxis = FVector(1.0f, 0.0f, 0.0f);
}

void AEvaRivetGunTool::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && MaxCharge <= 0.0f)
	{
		Refill();
	}
}

void AEvaRivetGunTool::Refill()
{
	if (HasAuthority())
	{
		// The battery: one charge per rivet (the mission's job tuning)
		const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
		MaxCharge = static_cast<float>(FMath::Max(1, Jobs ? Jobs->GetTuning().RivetGunBatteryRivets : FEvaJobTuning().RivetGunBatteryRivets));
		Charge = MaxCharge;
		OnChargeChanged();
	}
}

// Scraper

AEvaScraperTool::AEvaScraperTool()
{
	ToolKind = ERepairToolKind::Scraper;
	MassKg = 1.0f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ScraperShape(TTMEvaToolsLocal::EvaToolCubePath);
	SetPlaceholderMesh(ScraperShape.Get(), FVector(1.04f, 0.04f, 0.04f));
	ArtMesh = TTMEvaToolsLocal::EvaToolArt(TEXT("SM_Tool_Scraper"));
	ArtAimAxis = FVector(1.0f, 0.0f, 0.0f);
	ArtAimUp = FVector(0.0f, 0.0f, 1.0f);
	HeldAimAxis = FVector(1.0f, 0.0f, 0.0f);
}

// Pry bar

AEvaPryBarTool::AEvaPryBarTool()
{
	ToolKind = ERepairToolKind::PryBar;
	MassKg = 3.0f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> BarShape(TTMEvaToolsLocal::EvaToolCylinderPath);
	SetPlaceholderMesh(BarShape.Get(), FVector(0.035f, 0.035f, 0.65f));
	ArtMesh = TTMEvaToolsLocal::EvaToolArt(TEXT("SM_Tool_PryBar"));
	// The claw forward and down (+Z, the claw's curl, points down)
	ArtAimAxis = FVector(1.0f, 0.0f, 0.0f);
	ArtAimUp = FVector(0.0f, 0.0f, -1.0f);
	// The placeholder cylinder runs along +Z
	HeldAimAxis = FVector(0.0f, 0.0f, 1.0f);
}

// Hull plate

AEvaHullPlateTool::AEvaHullPlateTool()
{
	PrimaryActorTick.bCanEverTick = true;
	ToolKind = ERepairToolKind::HullPlate;
	MassKg = 6.0f;
	// No lanyard: let go outside, it drifts off (a hook on the rack only snaps it back in the airlock)
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PlateShape(TTMEvaToolsLocal::EvaToolCubePath);
	SetPlaceholderMesh(PlateShape.Get(), FVector(0.025f, 1.0f, 1.0f));
	ArtMesh = TTMEvaToolsLocal::EvaToolArt(TEXT("SM_Tool_HullPlate"));
	// Carried face away from you so its front (+X, out of the hull once seated) faces back at you
	ArtAimAxis = FVector(-1.0f, 0.0f, 0.0f);
	ArtAimUp = FVector(0.0f, 0.0f, 1.0f);
	HeldAimAxis = FVector(-1.0f, 0.0f, 0.0f);
	RivetMesh = TTMEvaToolsLocal::EvaToolArt(TEXT("SM_ZoneOut_Rivet"));
	RivetHead1 = MakeToolPart(TEXT("RivetHead1"));
	RivetHead2 = MakeToolPart(TEXT("RivetHead2"));
	RivetHead3 = MakeToolPart(TEXT("RivetHead3"));
	RivetHead4 = MakeToolPart(TEXT("RivetHead4"));
	// Two players on one plate (a crewmate holds it seated while the other rivets): the centre plus the two handles at
	// y +-30 (EVA brief: bars 8.5 cm proud of the back plane). Each grab point takes one holder
	if (UGrabbableComponent* PlateGrab = GetGrabbable())
	{
		PlateGrab->GrabPoints = { FVector(1.75f, 0.0f, 0.0f), FVector(8.5f, -30.0f, 0.0f), FVector(8.5f, 30.0f, 0.0f) };
	}
}

void AEvaHullPlateTool::OnToolArtApplied()
{
	RivetsShown = -1;
}

void AEvaHullPlateTool::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The rivets done on the job this plate is seated on (replicated progress)
	int32 Count = 0;
	if (const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this))
	{
		for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
		{
			const FEvaZoneJobNetState& Job = Jobs->GetJob(ShipDamage::ZoneFromIndex(Index));
			if (Job.bPlateSeated && Job.SeatedPlate == this)
			{
				Count = Job.Rivets;
				break;
			}
		}
	}
	if (Count != RivetsShown)
	{
		ShowRivets(Count);
	}
}

void AEvaHullPlateTool::ShowRivets(int32 Count)
{
	RivetsShown = Count;
	UStaticMeshComponent* Heads[4] = { RivetHead1, RivetHead2, RivetHead3, RivetHead4 };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (!Heads[Index])
		{
			continue;
		}
		if (Index < Count && bUsesArtMesh)
		{
			PlaceToolPart(Heads[Index], RivetMesh, TTMEvaToolsLocal::EvaPlateRivetSockets[Index]);
		}
		else
		{
			Heads[Index]->SetVisibility(false);
		}
	}
}
