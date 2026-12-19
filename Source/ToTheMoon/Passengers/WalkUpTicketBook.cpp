// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/WalkUpTicketBook.h"
#include "Flight/FlightDeckAssets.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMWalkUpTicketBookLocal
{
	const TCHAR* const WalkUpBookCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
}

AWalkUpTicketBook::AWalkUpTicketBook()
{
	ToolKind = ERepairToolKind::TicketBook;
	MassKg = 0.4f;
	// Placeholder: the brief's 3.2 deep x 12 W x 20 H pad (+X out of the front face, +Z up the book)
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> BookShape(TTMWalkUpTicketBookLocal::WalkUpBookCubePath);
	SetPlaceholderMesh(BookShape.Get(), FVector(0.032f, 0.12f, 0.2f));
	ArtMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_TicketBook")));
}

AWalkUpTicketBook* AWalkUpTicketBook::GetHeldBook(const APawn* Pawn)
{
	return Cast<AWalkUpTicketBook>(GetHeldToolOfKind(Pawn, ERepairToolKind::TicketBook));
}
