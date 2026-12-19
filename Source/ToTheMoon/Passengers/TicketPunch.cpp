// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/TicketPunch.h"
#include "Passengers/WalkUpTicketBook.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "TicketPunch"

namespace TTMTicketPunchLocal
{
	const TCHAR* const TicketPunchCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FName TicketPunchLeverSocket(TEXT("Lever"));
	constexpr float TicketPunchSqueezeTickSeconds = 1.0f / 60.0f;
}

ATicketPunch::ATicketPunch()
{
	ToolKind = ERepairToolKind::TicketPunch;
	MassKg = 0.3f;
	// Placeholder: a 22 x 3 x 6 cm block (the brief's 1.5x conductor's punch), carried upright
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PunchShape(TTMTicketPunchLocal::TicketPunchCubePath);
	SetPlaceholderMesh(PunchShape.Get(), FVector(0.22f, 0.03f, 0.06f));
	// The body (sockets Grip, Hang, Die, Lever) and its lever as a part, so the punch can squeeze
	ArtMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_TicketPunch_Body")));
	LeverMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_TicketPunch_Lever")));
	Lever = MakeToolPart(TEXT("Lever"));
}

void ATicketPunch::OnToolArtApplied()
{
	PlaceToolPart(Lever, LeverMesh, TTMTicketPunchLocal::TicketPunchLeverSocket);
}

void ATicketPunch::PlaySqueeze()
{
	UWorld* World = GetWorld();
	if (!World || !Lever || !Lever->IsVisible() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	SqueezeStartTime = World->GetTimeSeconds();
	World->GetTimerManager().SetTimer(SqueezeTimer, this, &ATicketPunch::TickSqueeze, TTMTicketPunchLocal::TicketPunchSqueezeTickSeconds, true);
}

void ATicketPunch::TickSqueeze()
{
	UWorld* World = GetWorld();
	const float T = World ? static_cast<float>((World->GetTimeSeconds() - SqueezeStartTime) / FMath::Max(0.05f, SqueezeSeconds)) : 1.0f;
	if (T >= 1.0f || !Lever)
	{
		if (Lever)
		{
			Lever->SetRelativeRotation(FRotator::ZeroRotator);
		}
		if (World)
		{
			World->GetTimerManager().ClearTimer(SqueezeTimer);
		}
		return;
	}
	// Shut fast, back slower: up to SqueezePitchDeg at 30 %, home at 100 %
	const float Shut = T < 0.3f ? T / 0.3f : 1.0f - (T - 0.3f) / 0.7f;
	Lever->SetRelativeRotation(FRotator(SqueezePitchDeg * FMath::Clamp(Shut, 0.0f, 1.0f), 0.0f, 0.0f));
}

void ATicketPunch::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SqueezeTimer);
	}
	Super::EndPlay(EndPlayReason);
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
	// Home_Punch is the punch's own pivot pose on the board (not the hook point): the fallback is the same pose
	PunchHook.Transform = FTransform(FRotator(81.0f, -90.0f, 180.0f), FVector(6.0f, 10.0f, 30.8f));
	PunchHook.ArtRotation = FRotator(81.0f, -90.0f, 180.0f);
	PunchHook.Socket = TEXT("Home_Punch");
	Hooks.Add(PunchHook);
	// Stage 9: the walk-up fare ticket book on hook B (Docs/Art/Brief_Stage9_Lever.md 4a). Home_TicketBook is the book's
	// own pivot pose (its Hang on hook B's rod top, its back 1 cm off the board): the fallback is the same pose
	FRepairToolHook BookHook;
	BookHook.ToolClass = AWalkUpTicketBook::StaticClass();
	BookHook.Transform = FTransform(FRotator::ZeroRotator, FVector(4.6f, -10.0f, 35.35f));
	BookHook.ArtRotation = FRotator::ZeroRotator;
	BookHook.Socket = TEXT("Home_TicketBook");
	Hooks.Add(BookHook);
	ArtBodyMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cabin_PurserHooks")));

	BookHalo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BookHalo"));
	BookHalo->SetupAttachment(Body);
	BookHalo->SetCollisionProfileName(TEXT("NoCollision"));
	BookHalo->SetCanEverAffectNavigation(false);
	BookHalo->SetVisibility(false);
}

void APursersHookBoard::OnHomeArtApplied()
{
	Super::OnHomeArtApplied();
	UStaticMesh* Halo = TTMFlightDeckAssets::LoadMeshIfPresent(
		TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cabin_PurserHooks_BookHalo"))));
	if (BookHalo && Halo)
	{
		// Same pivot as the board (the body is at identity once the art is on)
		BookHalo->SetStaticMesh(Halo);
		BookHalo->SetRelativeTransform(FTransform::Identity);
		BookHalo->SetVisibility(true);
	}
}

#undef LOCTEXT_NAMESPACE
