// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/TicketPunch.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "TicketPunch"

namespace TTMTicketPunchLocal
{
	const TCHAR* const TicketPunchCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
}

ATicketPunch::ATicketPunch()
{
	ToolKind = ERepairToolKind::TicketPunch;
	MassKg = 0.3f;
	// Placeholder: a 22 x 3 x 6 cm block (the brief's 1.5x conductor's punch), carried upright
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PunchShape(TTMTicketPunchLocal::TicketPunchCubePath);
	SetPlaceholderMesh(PunchShape.Get(), FVector(0.22f, 0.03f, 0.06f));
	ArtMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_TicketPunch")));
}

ATicketPunch* ATicketPunch::GetHeldPunch(const APawn* Pawn)
{
	return Cast<ATicketPunch>(GetHeldToolOfKind(Pawn, ERepairToolKind::TicketPunch));
}

FVector ATicketPunch::GetDieLocation() const
{
	static const FName TicketPunchDieSocket(TEXT("Die"));
	const UStaticMeshComponent* Mesh = GetCrateMesh();
	return (Mesh && Mesh->DoesSocketExist(TicketPunchDieSocket)) ? Mesh->GetSocketLocation(TicketPunchDieSocket) : GetActorLocation();
}

APursersHookBoard::APursersHookBoard()
{
	DebugTag = TEXT("PURSER");
	// Placeholder (the brief's board, Docs/Art/Brief_Stage8_Stowaway.md section 2): 40 W x 60 H x 2 cm, pivot at the back
	// face's bottom centre, +X out into the cabin; the punch hangs from hook A (Y +10, Z 48)
	Body->SetRelativeLocation(FVector(1.0f, 0.0f, 30.0f));
	Body->SetRelativeScale3D(FVector(0.02f, 0.4f, 0.6f));
	Label->SetRelativeLocation(FVector(2.5f, 0.0f, 52.0f));
	Label->SetText(LOCTEXT("PurserLabel", "PURSER"));

	FRepairToolHook PunchHook;
	PunchHook.ToolClass = ATicketPunch::StaticClass();
	PunchHook.Transform = FTransform(FRotator::ZeroRotator, FVector(7.0f, 10.0f, 42.0f));
	PunchHook.Socket = TEXT("Home_Punch");
	Hooks.Add(PunchHook);
	// Stage 9 adds the ticket book on Home_TicketBook
	ArtBodyMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cabin_PurserHooks")));
}

#undef LOCTEXT_NAMESPACE
