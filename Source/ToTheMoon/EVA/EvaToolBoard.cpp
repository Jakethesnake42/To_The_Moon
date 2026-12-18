// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaToolBoard.h"
#include "EVA/EvaOutsideTools.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"

#define LOCTEXT_NAMESPACE "EvaToolBoard"

namespace TTMEvaToolBoardLocal
{
	FRepairToolHook EvaBoardHook(TSubclassOf<ARepairTool> ToolClass, const FRotator& Rotation, const FVector& Location,
		const TCHAR* Socket, const FRotator& ArtRotation)
	{
		FRepairToolHook Hook;
		Hook.ToolClass = ToolClass;
		Hook.Transform = FTransform(Rotation, Location);
		Hook.Socket = FName(Socket);
		Hook.ArtRotation = ArtRotation;
		return Hook;
	}
}

AEvaToolBoard::AEvaToolBoard()
{
	using namespace TTMEvaToolBoardLocal;

	DebugTag = TEXT("TOOLBOARD");
	// Placeholder: a 3 x 120 x 80 cm board on the wall (+X is the hold side), tools hanging in front of it
	Body->SetRelativeLocation(FVector(-1.5f, 0.0f, 40.0f));
	Body->SetRelativeScale3D(FVector(0.03f, 1.2f, 0.8f));
	Label->SetRelativeLocation(FVector(1.0f, 0.0f, 92.0f));
	Label->SetText(LOCTEXT("BoardLabel", "OUTSIDE TOOLS"));

	// As seen from the hold, left to right (-Y to +Y): the scraper across the top, then the mallet (head up), the rivet
	// gun, the pry bar and the wrench. On the art board each hangs on its Home_* socket.
	const FRotator Up(90.0f, 0.0f, 0.0f);
	const FRotator Across(0.0f, 90.0f, 0.0f);
	Hooks.Add(EvaBoardHook(AEvaScraperTool::StaticClass(), Across, FVector(8.0f, 0.0f, 72.0f), TEXT("Home_Scraper"), Across));
	Hooks.Add(EvaBoardHook(AEvaMalletTool::StaticClass(), Up, FVector(8.0f, -40.0f, 32.0f), TEXT("Home_Mallet"), Up));
	Hooks.Add(EvaBoardHook(AEvaRivetGunTool::StaticClass(), FRotator::ZeroRotator, FVector(10.0f, -12.0f, 36.0f), TEXT("Home_RivetGun"), FRotator::ZeroRotator));
	Hooks.Add(EvaBoardHook(AEvaPryBarTool::StaticClass(), FRotator(0.0f, 0.0f, 25.0f), FVector(8.0f, 16.0f, 34.0f), TEXT("Home_PryBar"), Up));
	Hooks.Add(EvaBoardHook(AWrenchTool::StaticClass(), FRotator::ZeroRotator, FVector(8.0f, 42.0f, 36.0f), TEXT("Home_Wrench"), Up));
	ArtBodyMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Airlock_ToolBoard")));
}

#undef LOCTEXT_NAMESPACE
