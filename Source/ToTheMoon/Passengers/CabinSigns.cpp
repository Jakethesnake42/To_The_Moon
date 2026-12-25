// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/CabinSigns.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace TTMCabinSignsLocal
{
	/** Both signs poll the replicated state this often (s): cheap, and right for late joiners without binding order. */
	constexpr float CabinSignRefreshSeconds = 0.25f;

	UTextRenderComponent* MakeSignText(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const FVector& Location, float Size)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Parent);
		Text->SetRelativeLocation(Location);
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextTop);
		Text->SetWorldSize(Size);
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Text;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Departure board

ADepartureBoard::ADepartureBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	BoardMesh->SetupAttachment(Root);

	HeaderText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("HeaderText"), FVector(2.0f, 0.0f, 60.0f), 14.0f);
	HeaderText->SetTextRenderColor(FColor(255, 122, 47));
	RowsText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("RowsText"), FVector(2.0f, 0.0f, 38.0f), 8.0f);
	RowsText->SetTextRenderColor(FColor(244, 234, 213));
	BackHeaderText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("BackHeaderText"), FVector(-2.0f, 0.0f, 60.0f), 14.0f);
	BackRowsText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("BackRowsText"), FVector(-2.0f, 0.0f, 38.0f), 8.0f);
}

void ADepartureBoard::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	MirrorBackFaces();
}

void ADepartureBoard::MirrorBackFaces()
{
	const TPair<UTextRenderComponent*, UTextRenderComponent*> Pairs[] = { { HeaderText, BackHeaderText }, { RowsText, BackRowsText } };
	for (const TPair<UTextRenderComponent*, UTextRenderComponent*>& Pair : Pairs)
	{
		UTextRenderComponent* Front = Pair.Key;
		UTextRenderComponent* Back = Pair.Value;
		if (!Front || !Back)
		{
			continue;
		}
		Back->SetVisibility(bTextOnBothFaces);
		const FVector At = Front->GetRelativeLocation();
		Back->SetRelativeLocationAndRotation(FVector(-At.X, -At.Y, At.Z), Front->GetRelativeRotation() + FRotator(0.0f, 180.0f, 0.0f));
		Back->SetRelativeScale3D(Front->GetRelativeScale3D());
		Back->SetWorldSize(Front->WorldSize);
		Back->SetXScale(Front->XScale);
		Back->SetYScale(Front->YScale);
		Back->SetTextRenderColor(Front->TextRenderColor);
		Back->SetHorizontalAlignment(Front->HorizontalAlignment);
		Back->SetVerticalAlignment(Front->VerticalAlignment);
		if (Front->Font)
		{
			Back->SetFont(Front->Font);
		}
		if (Front->TextMaterial)
		{
			Back->SetTextMaterial(Front->TextMaterial);
		}
		Back->SetText(Front->Text);
	}
}

void ADepartureBoard::SetBoardText(const FString& Header, const FString& Rows)
{
	HeaderText->SetText(FText::FromString(Header));
	RowsText->SetText(FText::FromString(Rows));
	if (bTextOnBothFaces)
	{
		BackHeaderText->SetText(FText::FromString(Header));
		BackRowsText->SetText(FText::FromString(Rows));
	}
}

void ADepartureBoard::BeginPlay()
{
	Super::BeginPlay();
	MirrorBackFaces();
	Refresh();
	GetWorldTimerManager().SetTimer(RefreshTimerHandle, this, &ADepartureBoard::Refresh, TTMCabinSignsLocal::CabinSignRefreshSeconds, true);
}

void ADepartureBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RefreshTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void ADepartureBoard::Refresh()
{
	const UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this);
	if (!Passengers)
	{
		return;
	}
	const FPassengerManifestState& State = Passengers->GetManifest();

	// R2: the Hangar holds: the gate stays closed until the host opens it (no chimes; boarding starts at the gate)
	if (const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this); Director && Director->IsInHangar())
	{
		SetBoardText(TEXT("GATE 3  CLOSED"), TEXT("BOARDING SOON"));
		return;
	}

	FString Header;
	if (State.Entries.Num() == 0)
	{
		Header = TEXT("GOPHER SPACELINES");
	}
	else if (State.bLiftedOff)
	{
		Header = FString::Printf(TEXT("%s  DEPARTED"), *FlightName);
	}
	else if (State.bClosed)
	{
		Header = FString::Printf(TEXT("%s  GATE CLOSED"), *FlightName);
	}
	else if (State.bFinalCall)
	{
		Header = FString::Printf(TEXT("%s  FINAL CALL"), *FlightName);
	}
	else
	{
		Header = FString::Printf(TEXT("%s  BOARDING"), *FlightName);
	}

	TArray<FString> Rows;
	bool bAnyReleased = false;
	for (const FPassengerManifestEntry& Entry : State.Entries)
	{
		bAnyReleased |= Entry.bReleased;
		const TCHAR* Word = Entry.bLeftBehind ? TEXT("REBOOKED") : (Entry.bAboard ? TEXT("ABOARD") : (Entry.bReleased ? TEXT("BOARDING") : TEXT("WAITING")));
		Rows.Add(FString::Printf(TEXT("%s  %-12s  %s  %s"), *Entry.PassengerId.ToString(), *Entry.ShortName.ToUpper(), *Entry.AssignedSeat.ToString(), Word));
	}

	SetBoardText(Header, FString::Join(Rows, TEXT("<br>")));

	// Chimes on changes only (a late joiner's first look is silent)
	const bool bBoardingStarted = bAnyReleased && State.bOpen;
	const bool bFinalCall = State.bFinalCall;
	if (bSeenState)
	{
		if (bBoardingStarted && !bShownBoardingStarted && BoardingChimeSound)
		{
			UGameplayStatics::PlaySound2D(this, BoardingChimeSound);
		}
		if (bFinalCall && !bShownFinalCall)
		{
			if (USoundBase* Sound = FinalCallSound ? FinalCallSound.Get() : BoardingChimeSound.Get())
			{
				UGameplayStatics::PlaySound2D(this, Sound);
			}
		}
	}
	bSeenState = true;
	bShownBoardingStarted = bBoardingStarted;
	bShownFinalCall = bFinalCall;
}

// ---------------------------------------------------------------------------------------------------------------
// Seat belt sign

ASeatBeltSign::ASeatBeltSign()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	HousingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HousingMesh"));
	HousingMesh->SetupAttachment(Root);
	HousingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampMesh"));
	LampMesh->SetupAttachment(Root);
	LampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LampMesh->SetVisibility(false);

	SignText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("SignText"), FVector(2.0f, 0.0f, 6.0f), 7.0f);
	SignText->SetVerticalAlignment(EVRTA_TextCenter);
	SignText->SetText(FText::FromString(TEXT("FASTEN SEAT BELTS")));
}

void ASeatBeltSign::BeginPlay()
{
	Super::BeginPlay();
	ApplyLit();
	Refresh();
	GetWorldTimerManager().SetTimer(RefreshTimerHandle, this, &ASeatBeltSign::Refresh, TTMCabinSignsLocal::CabinSignRefreshSeconds, true);
}

void ASeatBeltSign::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RefreshTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void ASeatBeltSign::Refresh()
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		return;
	}

	// Docs/PassengerRuns_Plan.md, Decision 4 and stage 12: Boarding to the end of Launch and Arrival always; Ticket
	// Check, Cruise and In-flight Events follow the cockpit switch (the replicated manifest)
	const bool bWantLit = UPassengerManifestComponent::IsSeatBeltSignLit(this);

	if (bWantLit != bLit)
	{
		bLit = bWantLit;
		ApplyLit();
		if (bLit && bSeenState && LightOnSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, LightOnSound, GetActorLocation());
		}
	}
	bSeenState = true;
}

void ASeatBeltSign::ApplyLit()
{
	LampMesh->SetVisibility(bLit);
	SignText->SetTextRenderColor(bLit ? LitColor : UnlitColor);
}
