// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PaperCup.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

const FName APaperCup::CupTag(TEXT("GibbyFizzCup"));

namespace TTMPaperCupLocal
{
	/** The art kit's cup (pivot bottom centre, 8 cm, one simple collision box; /Game/Art/FirstPlayable/Meshes is in
	 *  DirectoriesToAlwaysCook). The engine cylinder stands in if it is missing. */
	const TCHAR* const PaperCupMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Galley_Cup.SM_Galley_Cup");
	const TCHAR* const PaperCupPlaceholderMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** The engine cylinder is 100 x 100 x 100 cm: about 8 cm tall and 7 cm across (art brief: 0.08 m, r 0.03-0.04 m). */
	const FVector PaperCupPlaceholderScale(0.07f, 0.07f, 0.08f);
}

APaperCup::APaperCup()
{
	Tags.Add(CupTag);

	// physics-netcode's cup settings (CargoCrate's fields; a Blueprint child may tune them)
	MassKg = 0.3f;
	LinearDamping = 0.3f;
	AngularDamping = 1.0f;
	MaxAngularSpeedDegS = 540.0f;
	MaxLinearSpeedCmS = 1500.0f;
	MaxDepenetrationSpeedCmS = 150.0f;
	HardImpactThresholdOverrideCmS = 0.0f;

	if (CrateMesh)
	{
		static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PaperCupMesh(TTMPaperCupLocal::PaperCupMeshPath);
		if (UStaticMesh* KitCup = PaperCupMesh.Get())
		{
			CrateMesh->SetStaticMesh(KitCup);
		}
		else
		{
			static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PaperCupPlaceholder(TTMPaperCupLocal::PaperCupPlaceholderMeshPath);
			if (UStaticMesh* Placeholder = PaperCupPlaceholder.Get())
			{
				CrateMesh->SetStaticMesh(Placeholder);
				CrateMesh->SetRelativeScale3D(TTMPaperCupLocal::PaperCupPlaceholderScale);
			}
		}
		// A small, fast prop: continuous collision so a throw never tunnels through a wall
		CrateMesh->BodyInstance.bUseCCD = true;
	}
}
