// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaSuitColourBoard.h"
#include "EVA/EvaSuitColours.h"
#include "EVA/EvaTypes.h"
#include "ToTheMoonPlayerState.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "EvaSuitColourBoard"

namespace TTMColourBoardLocal
{
	const TCHAR* const ColourBoardCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const ColourBoardClickPath = TEXT("/Game/Audio/SFX/SFX_ButtonPress.SFX_ButtonPress");
	const FColor ColourBoardLabelCream(0xF4, 0xEA, 0xD5);

	/** The swatches: 8 x 8 cm tiles in two rows of four on the card's face (cm, +X out of the wall). */
	constexpr float ColourBoardTile = 8.0f;
	constexpr float ColourBoardPitch = 11.0f;
	/** How far a tile stands off the card: yours, free, worn by someone else. */
	constexpr float ColourBoardOutMine = 3.0f;
	constexpr float ColourBoardOutFree = 1.5f;
	constexpr float ColourBoardOutTaken = 0.3f;
}

AEvaSuitColourBoard::AEvaSuitColourBoard()
{
	using namespace TTMColourBoardLocal;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	bReplicates = true;
	SetNetUpdateFrequency(1.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> BoardCube(ColourBoardCubePath);
	ConstructorHelpers::FObjectFinderOptional<USoundBase> ClickFinder(ColourBoardClickPath);
	ClickSound = ClickFinder.Get();

	// Placeholder card: 50 wide, 36 tall, 2 thick, on the wall
	Card = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Card"));
	Card->SetupAttachment(Root);
	Card->SetStaticMesh(BoardCube.Get());
	Card->SetRelativeLocation(FVector(1.0f, 0.0f, 0.0f));
	Card->SetRelativeScale3D(FVector(0.02f, 0.5f, 0.36f));
	Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Card->SetCanEverAffectNavigation(false);

	for (int32 Index = 0; Index < TTMSuitColours::Count; ++Index)
	{
		UStaticMeshComponent* Tile = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Swatch%d"), Index));
		Tile->SetupAttachment(Root);
		Tile->SetStaticMesh(BoardCube.Get());
		Tile->SetRelativeScale3D(FVector(0.03f, ColourBoardTile / 100.0f, ColourBoardTile / 100.0f));
		Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tile->SetCanEverAffectNavigation(false);
		Tile->SetCastShadow(false);
		Swatches.Add(Tile);
	}

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(5.0f, 26.0f, 20.0f));
	UseZone->SetRelativeLocation(FVector(5.0f, 0.0f, 0.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetGenerateOverlapEvents(false);
	UseZone->SetCanEverAffectNavigation(false);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(2.5f, 0.0f, 12.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(5.0f);
	Label->SetTextRenderColor(ColourBoardLabelCream);
	Label->SetText(LOCTEXT("BoardLabel", "SUIT COLOUR"));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCanEverAffectNavigation(false);
}

void AEvaSuitColourBoard::BeginPlay()
{
	Super::BeginPlay();
	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	RefreshSwatches();
}

void AEvaSuitColourBoard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RefreshSwatches();
}

void AEvaSuitColourBoard::RefreshSwatches()
{
	using namespace TTMColourBoardLocal;

	// From the local player's view: which colour is mine, which do others wear
	const APlayerController* LocalPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AToTheMoonPlayerState* Mine = LocalPC ? LocalPC->GetPlayerState<AToTheMoonPlayerState>() : nullptr;
	const int32 MyColour = Mine ? Mine->GetSuitColour() : INDEX_NONE;
	for (int32 Index = 0; Index < Swatches.Num(); ++Index)
	{
		UStaticMeshComponent* Tile = Swatches[Index];
		if (!Tile)
		{
			continue;
		}
		if (UMaterialInterface* Material = TTMSuitColours::LoadMaterial(Index, TTMSuitColours::ESlotRole::Body))
		{
			if (Tile->GetMaterial(0) != Material)
			{
				Tile->SetMaterial(0, Material);
			}
		}
		const bool bTaken = Mine ? Mine->IsColourTakenByOther(Index) : false;
		const float Out = Index == MyColour ? ColourBoardOutMine : (bTaken ? ColourBoardOutTaken : ColourBoardOutFree);
		const int32 Column = Index % 4;
		const int32 Row = Index / 4;
		const FVector Where(2.0f + Out, (Column - 1.5f) * ColourBoardPitch, (0.5f - Row) * ColourBoardPitch - 3.0f);
		if (!Tile->GetRelativeLocation().Equals(Where, 0.01f))
		{
			Tile->SetRelativeLocation(Where);
		}
	}
}

FText AEvaSuitColourBoard::GetUsePrompt() const
{
	return LOCTEXT("PromptGeneric", "Change suit colour");
}

FText AEvaSuitColourBoard::GetUsePromptFor(const APlayerController* User) const
{
	const AToTheMoonPlayerState* State = User ? User->GetPlayerState<AToTheMoonPlayerState>() : nullptr;
	if (!State)
	{
		return GetUsePrompt();
	}
	const int32 Next = State->FindNextFreeColour();
	const FText Current = TTMSuitColours::GetDisplayName(State->GetSuitColour());
	if (Next < 0)
	{
		return FText::Format(LOCTEXT("PromptNoneFree", "Suit colour: {0} (every other colour is worn)"), Current);
	}
	return FText::Format(LOCTEXT("PromptNext", "Suit colour: {0}. Change to {1}"), Current, TTMSuitColours::GetDisplayName(Next));
}

bool AEvaSuitColourBoard::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const AToTheMoonPlayerState* State = User ? User->GetPlayerState<AToTheMoonPlayerState>() : nullptr;
	if (State && State->FindNextFreeColour() < 0)
	{
		OutRefusal = LOCTEXT("RefuseNoneFree", "Every other suit colour is worn by the crew.");
		return false;
	}
	return true;
}

void AEvaSuitColourBoard::OnUseCompleted(APlayerController* User)
{
	if (!HasAuthority())
	{
		return;
	}
	AToTheMoonPlayerState* State = User ? User->GetPlayerState<AToTheMoonPlayerState>() : nullptr;
	if (State && State->ServerCycleColour())
	{
		MulticastClick();
	}
}

void AEvaSuitColourBoard::MulticastClick_Implementation()
{
	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer)
	{
		RefreshSwatches();
		if (ClickSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetActorLocation());
		}
	}
}

#undef LOCTEXT_NAMESPACE
