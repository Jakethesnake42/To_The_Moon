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
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPtr.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "EvaSuitColourBoard"

namespace TTMColourBoardLocal
{
	const TCHAR* const ColourBoardCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const ColourBoardClickPath = TEXT("/Game/Audio/SFX/SFX_ButtonPress.SFX_ButtonPress");
	const FColor ColourBoardLabelCream(0xF4, 0xEA, 0xD5);

	/** The swatches in two rows of four on the card's face (cm, +X out of the wall), 11 cm apart. Art review (EVA_Brief,
	 *  "Review: helmet view v3 and the suit colour board"): size tells them apart head-on, the stand-off from the side:
	 *  yours 10 x 10 on a 12 x 12 mat, free 8 x 8, worn by someone else 6 x 6 (the others on 10 x 10 mats). */
	constexpr float ColourBoardPitch = 11.0f;
	constexpr float ColourBoardTileMine = 10.0f;
	constexpr float ColourBoardTileFree = 8.0f;
	constexpr float ColourBoardTileTaken = 6.0f;
	constexpr float ColourBoardMatMine = 12.0f;
	constexpr float ColourBoardMat = 10.0f;
	/** The swatch cube's depth (cm; its centre stands 2 + the stand-off out) and the mats: 0.5 thick, on the card face. */
	constexpr float ColourBoardTileDepth = 3.0f;
	constexpr float ColourBoardMatDepth = 0.5f;
	constexpr float ColourBoardCardFace = 2.0f;

	/** Kit palette materials (/Game/Art/FirstPlayable/Materials, cooked), loaded only if imported. */
	const TCHAR* const ColourBoardInkPath = TEXT("/Game/Art/FirstPlayable/Materials/MI_SuitTrim_Ink.MI_SuitTrim_Ink");
	const TCHAR* const ColourBoardCreamPath = TEXT("/Game/Art/FirstPlayable/Materials/MI_SuitTrim_HullCream.MI_SuitTrim_HullCream");

	UMaterialInterface* ColourBoardLoadMaterial(const TCHAR* Path)
	{
		const TSoftObjectPtr<UMaterialInterface> Soft{ FSoftObjectPath(Path) };
		if (UMaterialInterface* Loaded = Soft.Get())
		{
			return Loaded;
		}
		const FString Package = Soft.ToSoftObjectPath().GetLongPackageName();
		return !Package.IsEmpty() && FPackageName::DoesPackageExist(Package) ? Soft.LoadSynchronous() : nullptr;
	}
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
		Tile->SetRelativeScale3D(FVector(ColourBoardTileDepth, ColourBoardTileFree, ColourBoardTileFree) / 100.0f);
		Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tile->SetCanEverAffectNavigation(false);
		Tile->SetCastShadow(false);
		Swatches.Add(Tile);

		UStaticMeshComponent* Mat = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("SwatchMat%d"), Index));
		Mat->SetupAttachment(Root);
		Mat->SetStaticMesh(BoardCube.Get());
		Mat->SetRelativeScale3D(FVector(ColourBoardMatDepth, ColourBoardMat, ColourBoardMat) / 100.0f);
		Mat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mat->SetCanEverAffectNavigation(false);
		Mat->SetCastShadow(false);
		SwatchMats.Add(Mat);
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
	ApplyBoardMaterials();
	RefreshSwatches();
}

void AEvaSuitColourBoard::ApplyBoardMaterials()
{
	using namespace TTMColourBoardLocal;

	if (UMaterialInterface* Ink = ColourBoardLoadMaterial(ColourBoardInkPath))
	{
		if (Card && Card->GetMaterial(0) != Ink)
		{
			Card->SetMaterial(0, Ink);
		}
	}
	if (UMaterialInterface* Cream = ColourBoardLoadMaterial(ColourBoardCreamPath))
	{
		for (UStaticMeshComponent* Mat : SwatchMats)
		{
			if (Mat && Mat->GetMaterial(0) != Cream)
			{
				Mat->SetMaterial(0, Cream);
			}
		}
	}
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
		const bool bMine = Index == MyColour;
		const bool bTaken = !bMine && Mine && Mine->IsColourTakenByOther(Index);
		const float Out = bMine ? ColourBoardOutMine : (bTaken ? ColourBoardOutTaken : ColourBoardOutFree);
		const float Size = bMine ? ColourBoardTileMine : (bTaken ? ColourBoardTileTaken : ColourBoardTileFree);
		const int32 Column = Index % 4;
		const int32 Row = Index / 4;
		const float Y = (Column - 1.5f) * ColourBoardPitch;
		const float Z = (0.5f - Row) * ColourBoardPitch - 3.0f;
		const FVector Where(2.0f + Out, Y, Z);
		if (!Tile->GetRelativeLocation().Equals(Where, 0.01f))
		{
			Tile->SetRelativeLocation(Where);
		}
		const FVector TileScale = FVector(ColourBoardTileDepth, Size, Size) / 100.0f;
		if (!Tile->GetRelativeScale3D().Equals(TileScale, 0.0001f))
		{
			Tile->SetRelativeScale3D(TileScale);
		}
		// The cream mat behind it, 0.5 cm proud of the card
		if (UStaticMeshComponent* Mat = SwatchMats.IsValidIndex(Index) ? SwatchMats[Index].Get() : nullptr)
		{
			const float MatSize = bMine ? ColourBoardMatMine : ColourBoardMat;
			const FVector MatWhere(ColourBoardCardFace + ColourBoardMatDepth * 0.5f, Y, Z);
			const FVector MatScale = FVector(ColourBoardMatDepth, MatSize, MatSize) / 100.0f;
			if (!Mat->GetRelativeLocation().Equals(MatWhere, 0.01f))
			{
				Mat->SetRelativeLocation(MatWhere);
			}
			if (!Mat->GetRelativeScale3D().Equals(MatScale, 0.0001f))
			{
				Mat->SetRelativeScale3D(MatScale);
			}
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
