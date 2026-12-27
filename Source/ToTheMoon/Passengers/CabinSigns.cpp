// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/CabinSigns.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Sound/SoundBase.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace TTMCabinSignsLocal
{
	/** Both signs poll the replicated state this often (s): cheap, and right for late joiners without binding order. */
	constexpr float CabinSignRefreshSeconds = 0.25f;
	/** The departure board's face traces start this far out from the centre plane (the board is about 32 cm deep). */
	constexpr float BoardFaceTraceReachCm = 60.0f;
	/** The pale front's flip-card rows, taken from the mesh script (Art/FirstPlayable/build_first_playable.py,
	 *  SM_Gate_DepartureBoard): rows centred 2.9, 2.5 and 2.1 m above the pivot, cards 0.28 m tall, 14 cards of 0.18 m
	 *  every 0.19 m (2.65 m across), centred on the board. Mesh space in cm, turned into place through BoardMesh's
	 *  transform; if the mesh changes, change these with it. */
	constexpr int32 BoardCardRowCount = 3;
	constexpr float BoardCardRowCentresCm[BoardCardRowCount] = { 290.0f, 250.0f, 210.0f };
	constexpr float BoardCardHeightCm = 28.0f;
	constexpr float BoardCardSpanCm = 265.0f;
	/** A front line's type size as a share of the card height, and the margin it keeps inside the cards' span. */
	constexpr float BoardLineSizeFraction = 0.55f;
	constexpr float BoardLineSideMarginCm = 6.0f;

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
	// Its folder is in DirectoriesToAlwaysCook (Config/DefaultGame.ini)
	FaceTextMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/Materials/M_SignText_Unlit.M_SignText_Unlit")));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	BoardMesh->SetupAttachment(Root);

	HeaderText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("HeaderText"), FVector(2.0f, 0.0f, 60.0f), 14.0f);
	HeaderText->SetTextRenderColor(FColor(255, 122, 47));
	RowsText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("RowsText"), FVector(2.0f, 0.0f, 38.0f), 8.0f);
	RowsText->SetTextRenderColor(FColor(244, 234, 213));
	FrontRow3Text = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("FrontRow3Text"), FVector(2.0f, 0.0f, 20.0f), 8.0f);
	BackHeaderText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("BackHeaderText"), FVector(-2.0f, 0.0f, 60.0f), 14.0f);
	BackRowsText = TTMCabinSignsLocal::MakeSignText(this, Root, TEXT("BackRowsText"), FVector(-2.0f, 0.0f, 38.0f), 8.0f);
}

void ADepartureBoard::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	MirrorBackFaces();
}

float ADepartureBoard::FindFaceDistance(const FVector& TextAt, const FVector& Normal) const
{
	using namespace TTMCabinSignsLocal;
	if (!BoardMesh)
	{
		return -1.0f;
	}
	// A grid over the text's area (it hangs down from its top): the flip cards stand proud of the panel and have
	// 1 cm gaps, so the outermost hit of several is the face the text must clear
	const FTransform ToWorld = GetActorTransform();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Normal).GetSafeNormal();
	const FVector Base = TextAt - Normal * FVector::DotProduct(TextAt, Normal);
	const float SideSteps[] = { -90.0f, -47.0f, -3.0f, 41.0f, 88.0f };
	const float DownSteps[] = { -2.0f, -10.0f, -18.0f, -26.0f };
	float Best = -1.0f;
	for (const float Across : SideSteps)
	{
		for (const float Down : DownSteps)
		{
			const FVector Point = Base + Side * Across + FVector(0.0f, 0.0f, Down);
			FHitResult Hit;
			const FVector Start = ToWorld.TransformPosition(Point + Normal * BoardFaceTraceReachCm);
			const FVector End = ToWorld.TransformPosition(Point);
			if (BoardMesh->LineTraceComponent(Hit, Start, End, FCollisionQueryParams(SCENE_QUERY_STAT(DepartureBoardFace), true)))
			{
				Best = FMath::Max(Best, static_cast<float>(FVector::DotProduct(ToWorld.InverseTransformPosition(Hit.ImpactPoint), Normal)));
			}
		}
	}
	return Best;
}

void ADepartureBoard::MirrorBackFaces(bool bLog)
{
	using namespace TTMCabinSignsLocal;
	// The Blueprint's design: its archetype's text components (the instance's own front ones are moved onto the rows)
	const ADepartureBoard* Design = Cast<ADepartureBoard>(GetArchetype());
	const UTextRenderComponent* DesignHeader = (Design && Design->HeaderText) ? Design->HeaderText.Get() : HeaderText.Get();
	const UTextRenderComponent* DesignRows = (Design && Design->RowsText) ? Design->RowsText.Get() : RowsText.Get();
	if (!DesignHeader || !DesignRows || !BoardMesh)
	{
		return;
	}
	// Both faces' text: the unlit sign material when it exists, else the Blueprint's
	UMaterialInterface* FaceMaterial = FaceTextMaterial.IsNull() ? nullptr : FaceTextMaterial.LoadSynchronous();
	if (bLog)
	{
		UE_LOG(LogPassengers, Log, TEXT("[Board] %s text material: %s"), *GetName(),
			FaceMaterial ? *FaceMaterial->GetName() : *FString::Printf(TEXT("the Blueprint's (%s missing)"), *FaceTextMaterial.ToString()));
	}
	// A text component reads from its +X: the Blueprint's front text gives the front face's outward normal
	const FRotator FrontRotation = DesignHeader->GetRelativeRotation();
	const FVector Normal = FrontRotation.Vector().GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Normal).GetSafeNormal();
	const FTransform MeshToActor = BoardMesh->GetRelativeTransform();
	auto OnCentrePlane = [&Normal](const FVector& P) { return P - Normal * FVector::DotProduct(P, Normal); };

	// ---- The back: the Blueprint's design mirrored (side and height kept, turned 180 deg), just off the back face ----
	const TPair<const UTextRenderComponent*, UTextRenderComponent*> BackPairs[] = { { DesignHeader, BackHeaderText }, { DesignRows, BackRowsText } };
	for (const TPair<const UTextRenderComponent*, UTextRenderComponent*>& Pair : BackPairs)
	{
		const UTextRenderComponent* From = Pair.Key;
		UTextRenderComponent* Back = Pair.Value;
		if (!Back)
		{
			continue;
		}
		Back->SetVisibility(bTextOnBothFaces);
		const FVector Base = OnCentrePlane(From->GetRelativeLocation());
		const FVector BackBase = Base - 2.0f * Side * FVector::DotProduct(Base, Side);
		const float BackFace = FindFaceDistance(BackBase, -Normal);
		Back->SetRelativeLocationAndRotation(BackBase - Normal * ((BackFace > 0.0f ? BackFace : FallbackFaceDistanceCm) + TextStandOffCm),
			FrontRotation + FRotator(0.0f, 180.0f, 0.0f));
		Back->SetRelativeScale3D(From->GetRelativeScale3D());
		Back->SetWorldSize(From->WorldSize);
		Back->SetXScale(From->XScale);
		Back->SetYScale(From->YScale);
		Back->SetTextRenderColor(bColourByFace ? BackTextColor : From->TextRenderColor);
		Back->SetHorizontalAlignment(From->HorizontalAlignment);
		Back->SetVerticalAlignment(From->VerticalAlignment);
		if (From->Font)
		{
			Back->SetFont(From->Font);
		}
		if (UMaterialInterface* Material = FaceMaterial ? FaceMaterial : From->TextMaterial.Get())
		{
			Back->SetTextMaterial(Material);
		}
		if (bLog)
		{
			UE_LOG(LogPassengers, Log, TEXT("[Board] %s %s: back face %.1f cm (%s); the text %.1f cm off it."), *GetName(), *Back->GetName(),
				BackFace > 0.0f ? BackFace : FallbackFaceDistanceCm, BackFace > 0.0f ? TEXT("traced") : TEXT("fallback"), TextStandOffCm);
		}
	}

	// ---- The front: one line centred on each flip-card row, just off the cards ----
	const FVector TopRowTop = OnCentrePlane(MeshToActor.TransformPosition(FVector(0.0f, 0.0f, BoardCardRowCentresCm[0] + BoardCardHeightCm * 0.5f - 2.0f)));
	const float FrontFace = FindFaceDistance(TopRowTop, Normal);
	const float FrontDepth = (FrontFace > 0.0f ? FrontFace : FallbackFaceDistanceCm) + TextStandOffCm;
	for (int32 Row = 0; Row < BoardCardRowCount; ++Row)
	{
		UTextRenderComponent* Line = GetFrontLine(Row);
		if (!Line)
		{
			continue;
		}
		const FVector RowCentre = OnCentrePlane(MeshToActor.TransformPosition(FVector(0.0f, 0.0f, BoardCardRowCentresCm[Row])));
		Line->SetRelativeLocationAndRotation(RowCentre + Normal * FrontDepth, FrontRotation);
		Line->SetRelativeScale3D(FVector::OneVector);
		Line->SetXScale(1.0f);
		Line->SetYScale(1.0f);
		Line->SetHorizontalAlignment(EHTA_Center);
		Line->SetVerticalAlignment(EVRTA_TextCenter);
		Line->SetTextRenderColor(bColourByFace ? FrontTextColor : DesignHeader->TextRenderColor);
		if (DesignHeader->Font)
		{
			Line->SetFont(DesignHeader->Font);
		}
		if (UMaterialInterface* Material = FaceMaterial ? FaceMaterial : DesignHeader->TextMaterial.Get())
		{
			Line->SetTextMaterial(Material);
		}
		FitFrontLine(Line);
	}
	if (bLog)
	{
		UE_LOG(LogPassengers, Log, TEXT("[Board] %s front: %d card rows, face %.1f cm (%s), the lines %.1f cm off it."), *GetName(), BoardCardRowCount,
			FrontFace > 0.0f ? FrontFace : FallbackFaceDistanceCm, FrontFace > 0.0f ? TEXT("traced") : TEXT("fallback"), TextStandOffCm);
	}
}

UTextRenderComponent* ADepartureBoard::GetFrontLine(int32 Row) const
{
	switch (Row)
	{
	case 0: return HeaderText;
	case 1: return RowsText;
	case 2: return FrontRow3Text;
	default: return nullptr;
	}
}

void ADepartureBoard::FitFrontLine(UTextRenderComponent* Line) const
{
	using namespace TTMCabinSignsLocal;
	if (!Line || !BoardMesh)
	{
		return;
	}
	const FVector MeshScale = BoardMesh->GetRelativeScale3D();
	const float Size = BoardCardHeightCm * FMath::Abs(MeshScale.Z) * BoardLineSizeFraction;
	const float Room = (BoardCardSpanCm - 2.0f * BoardLineSideMarginCm) * FMath::Abs(MeshScale.X);
	Line->SetWorldSize(Size);
	// The text box is measured in the text's own space: Y across, Z up
	const float Wide = Line->GetTextLocalSize().Y;
	if (Wide > Room && Wide > 0.0f)
	{
		Line->SetWorldSize(Size * Room / Wide);
	}
}

FString ADepartureBoard::GetFrontLineText(int32 Row) const
{
	const UTextRenderComponent* Line = GetFrontLine(Row);
	return Line ? Line->Text.ToString() : FString();
}

bool ADepartureBoard::DescribeFrontLayout(TArray<FString>& OutLines) const
{
	using namespace TTMCabinSignsLocal;
	if (!BoardMesh)
	{
		OutLines.Add(TEXT("no board mesh"));
		return false;
	}
	bool bAllIn = true;
	const FTransform MeshToWorld = BoardMesh->GetComponentTransform();
	const float HalfSpan = BoardCardSpanCm * 0.5f * FMath::Abs(MeshToWorld.GetScale3D().X);
	for (int32 Row = 0; Row < BoardCardRowCount; ++Row)
	{
		const UTextRenderComponent* Line = GetFrontLine(Row);
		const FString Text = Line ? Line->Text.ToString() : FString();
		if (Text.IsEmpty())
		{
			OutLines.Add(FString::Printf(TEXT("row %d: empty"), Row + 1));
			continue;
		}
		const float CardBottom = MeshToWorld.TransformPosition(FVector(0.0f, 0.0f, BoardCardRowCentresCm[Row] - BoardCardHeightCm * 0.5f)).Z;
		const float CardTop = MeshToWorld.TransformPosition(FVector(0.0f, 0.0f, BoardCardRowCentresCm[Row] + BoardCardHeightCm * 0.5f)).Z;
		// The line's box in its own space (Y across, Z up), placed at its world height (the text stands upright).
		// CalcBounds always boxes the text as top-aligned; the render lifts a centred line by half its height
		// (ComputeVerticalAlignmentOffset in TextRenderComponent.cpp), so the same lift is applied here.
		const FBox Box = Line->CalcBounds(FTransform::Identity).GetBox();
		const float Height = Box.Max.Z - Box.Min.Z;
		const float Lift = Line->VerticalAlignment == EVRTA_TextCenter ? Height * 0.5f : (Line->VerticalAlignment == EVRTA_TextBottom ? Height : 0.0f);
		const float Z = Line->GetComponentLocation().Z + Lift;
		const float LineBottom = Z + Box.Min.Z;
		const float LineTop = Z + Box.Max.Z;
		const float HalfWide = FMath::Max(FMath::Abs(Box.Min.Y), FMath::Abs(Box.Max.Y));
		const bool bIn = LineBottom >= CardBottom && LineTop <= CardTop && HalfWide <= HalfSpan;
		bAllIn &= bIn;
		OutLines.Add(FString::Printf(TEXT("row %d \"%s\": z %.1f-%.1f in card row %.1f-%.1f, %.0f cm wide of %.0f: %s"), Row + 1, *Text,
			LineBottom, LineTop, CardBottom, CardTop, HalfWide * 2.0f, HalfSpan * 2.0f, bIn ? TEXT("on its row") : TEXT("CROSSES a gap or the edge")));
	}
	return bAllIn;
}

void ADepartureBoard::SetBoardText(const FString& Header, const TArray<FString>& Rows, const TArray<FString>* FrontRows)
{
	using namespace TTMCabinSignsLocal;
	// The front: the header in the top card row, a passenger in each row below; more passengers page (server time)
	constexpr int32 PerPage = BoardCardRowCount - 1;
	const int32 Pages = FMath::Max(1, FMath::DivideAndRoundUp(Rows.Num(), PerPage));
	int32 Page = 0;
	if (Pages > 1)
	{
		const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
		Page = static_cast<int32>(FMath::FloorToDouble(Now / FMath::Max(1.0f, BoardPageSeconds))) % Pages;
	}
	auto SetFront = [this](int32 Row, const FString& Text)
	{
		if (UTextRenderComponent* Line = GetFrontLine(Row); Line && !Line->Text.ToString().Equals(Text, ESearchCase::CaseSensitive))
		{
			Line->SetText(FText::FromString(Text));
			FitFrontLine(Line);
		}
	};
	SetFront(0, Pages > 1 ? FString::Printf(TEXT("%s  %d/%d"), *Header, Page + 1, Pages) : Header);
	const TArray<FString>& Front = (FrontRows && FrontRows->Num() == Rows.Num()) ? *FrontRows : Rows;
	for (int32 Slot = 0; Slot < PerPage; ++Slot)
	{
		const int32 Index = Page * PerPage + Slot;
		SetFront(Slot + 1, Front.IsValidIndex(Index) ? Front[Index] : FString());
	}
	// The back: everything, in the Blueprint's block
	if (bTextOnBothFaces)
	{
		BackHeaderText->SetText(FText::FromString(Header));
		BackRowsText->SetText(FText::FromString(FString::Join(Rows, TEXT("<br>"))));
	}
}

void ADepartureBoard::BeginPlay()
{
	Super::BeginPlay();
	MirrorBackFaces(true);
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

	// Switch-on S3: the flight is the chosen contract's name (the Dispatch Console's card, 22 characters at most), else
	// the board's own FlightName
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	FString Flight = FlightName;
	if (Director && (Director->IsInHangar() || Director->GetSelectedTemplate()))
	{
		Flight = UMissionTemplate::GetContractName(Director->GetSelectedTemplate(), Director->GetPhaseState().RunType).ToString().ToUpper();
	}

	// R2: the Hangar holds: the gate stays closed until the host opens it (no chimes; boarding starts at the gate).
	// Switch-on S3: GATE 3 CLOSED / the contract / BOARDING SOON, one line per card row; a run-type change clacks the
	// rows over (SFX_FlipClack, one per row 40 ms apart), never for a late joiner's first look
	if (Director && Director->IsInHangar())
	{
		const TArray<FString> HangarRows = { Flight, TEXT("BOARDING SOON") };
		SetBoardText(TEXT("GATE 3  CLOSED"), HangarRows);
		if (bSeenState && !ShownHangarFlight.IsEmpty() && ShownHangarFlight != Flight)
		{
			if (!FlipClackSound)
			{
				FlipClackSound = Cast<USoundBase>(StaticLoadObject(USoundBase::StaticClass(), nullptr, TEXT("/Game/Audio/SFX/SFX_FlipClack.SFX_FlipClack"),
					nullptr, LOAD_NoWarn | LOAD_Quiet));
			}
			if (FlipClackSound && GetNetMode() != NM_DedicatedServer)
			{
				for (int32 Row = 0; Row < 3; ++Row)
				{
					FTimerHandle ClackHandle;
					GetWorldTimerManager().SetTimer(ClackHandle, FTimerDelegate::CreateWeakLambda(this, [this, Row]()
					{
						UGameplayStatics::PlaySoundAtLocation(this, FlipClackSound, GetActorLocation(), 0.7f, 1.0f + 0.04f * Row);
					}), 0.001f + 0.04f * Row, false);
				}
			}
		}
		ShownHangarFlight = Flight;
		bSeenState = true;
		return;
	}
	ShownHangarFlight.Reset();

	FString Header;
	if (State.Entries.Num() == 0)
	{
		Header = TEXT("GOPHER SPACELINES");
	}
	else if (State.bLiftedOff)
	{
		Header = FString::Printf(TEXT("%s  DEPARTED"), *Flight);
	}
	else if (State.bClosed)
	{
		Header = FString::Printf(TEXT("%s  GATE CLOSED"), *Flight);
	}
	else if (State.bFinalCall)
	{
		Header = FString::Printf(TEXT("%s  FINAL CALL"), *Flight);
	}
	else
	{
		Header = FString::Printf(TEXT("%s  BOARDING"), *Flight);
	}

	TArray<FString> Rows;
	TArray<FString> FrontRows;
	bool bAnyReleased = false;
	for (const FPassengerManifestEntry& Entry : State.Entries)
	{
		bAnyReleased |= Entry.bReleased;
		const TCHAR* Word = Entry.bLeftBehind ? TEXT("REBOOKED") : (Entry.bAboard ? TEXT("ABOARD") : (Entry.bReleased ? TEXT("BOARDING") : TEXT("WAITING")));
		const FString Id = Entry.PassengerId.ToString();
		Rows.Add(FString::Printf(TEXT("%s  %-12s  %s  %s"), *Id, *Entry.ShortName.ToUpper(), *Entry.AssignedSeat.ToString(), Word));
		// The front's flip cards: no hyphen in the number ("P03"; R3 editor round: the hyphen fell on a card's split line)
		FrontRows.Add(FString::Printf(TEXT("%s  %-12s  %s  %s"), *Id.Replace(TEXT("-"), TEXT("")), *Entry.ShortName.ToUpper(), *Entry.AssignedSeat.ToString(), Word));
	}

	SetBoardText(Header, Rows, &FrontRows);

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
