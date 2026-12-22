// Copyright Epic Games, Inc. All Rights Reserved.

#include "Station/FlipBoard.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Docking/DockingControlComponent.h"
#include "EVA/EvaTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTypes.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace TTMFlipBoardLocal
{
	/** The flaps, in the order a split-flap drum turns: blank first. Anything else shows as a blank. */
	const TCHAR FlipBoardAlphabet[] = TEXT(" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:.-'/&!");
	constexpr int32 FlipBoardFlapCount = UE_ARRAY_COUNT(FlipBoardAlphabet) - 1;

	uint8 FlipBoardFlapOf(TCHAR Char)
	{
		const TCHAR Upper = FChar::ToUpper(Char);
		for (int32 Index = 0; Index < FlipBoardFlapCount; ++Index)
		{
			if (FlipBoardAlphabet[Index] == Upper)
			{
				return static_cast<uint8>(Index);
			}
		}
		return 0;
	}

	/** The brief's sockets on SM_Dome_InfoPylon (Docs/Art/EarthLaunch_DomeTerminal_Brief.md). */
	const FName FlipBoardDefaultSockets[] = { FName(TEXT("Board_N")), FName(TEXT("Board_E")), FName(TEXT("Board_S")), FName(TEXT("Board_W")) };

	FString FlipBoardClock(float Seconds)
	{
		const int32 Whole = FMath::Clamp(FMath::CeilToInt(Seconds), 0, 99 * 60 + 59);
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	FString FlipBoardRunWord(EMissionRunType RunType)
	{
		switch (RunType)
		{
		case EMissionRunType::Passenger:	return TEXT("PASSENGERS");
		case EMissionRunType::Mixed:		return TEXT("MIXED");
		default:							return TEXT("CARGO");
		}
	}
}

AFlipBoard::AFlipBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;	// only while flipping
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	BoardMesh->SetupAttachment(Root);
	BoardMesh->SetCanEverAffectNavigation(true);

	for (const FName& Socket : TTMFlipBoardLocal::FlipBoardDefaultSockets)
	{
		FaceSockets.Add(Socket);
	}
}

void AFlipBoard::BeginPlay()
{
	Super::BeginPlay();

	if (bUseKitPylonMesh && BoardMesh && !BoardMesh->GetStaticMesh())
	{
		// Soft: the pylon arrives with the T2 art kit; until then the board is text on a ring
		if (UStaticMesh* Pylon = TTMEva::LoadEvaArt(TEXT("SM_Dome_InfoPylon")))
		{
			BoardMesh->SetStaticMesh(Pylon);
		}
	}
	if (!ClackSound)
	{
		ClackSound = TTMEva::LoadEvaSfx(TEXT("SFX_FlipClack"));
	}

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BuildFaces();
	Refresh();
	World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &AFlipBoard::Refresh, FMath::Max(RefreshSeconds, 0.05f), true);
}

void AFlipBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AFlipBoard::BuildFaces()
{
	// One transform per face: the mesh's sockets (their +X out of the board), else a ring around the actor
	TArray<FTransform> Faces;
	if (BoardMesh && BoardMesh->GetStaticMesh())
	{
		for (const FName& Socket : FaceSockets)
		{
			if (!Socket.IsNone() && BoardMesh->DoesSocketExist(Socket))
			{
				Faces.Add(BoardMesh->GetSocketTransform(Socket, RTS_Actor));
			}
		}
	}
	const bool bOnSockets = Faces.Num() > 0;
	if (!bOnSockets)
	{
		for (int32 Face = 0; Face < FallbackFaceCount; ++Face)
		{
			const FRotator Yaw(0.0f, 360.0f * Face / FallbackFaceCount, 0.0f);
			Faces.Add(FTransform(Yaw, Yaw.Vector() * FallbackFaceRadiusCm + FVector(0.0f, 0.0f, FallbackBoardHeightCm)));
		}
	}

	const float Middle = 0.5f * static_cast<float>(RowCount - 1);
	for (int32 Face = 0; Face < Faces.Num(); ++Face)
	{
		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			UTextRenderComponent* Text = NewObject<UTextRenderComponent>(this, *FString::Printf(TEXT("FlipRow_%d_%d"), Face, Row));
			Text->SetupAttachment(Root);
			const FVector Local(FaceOutCm, 0.0f, (Middle - Row) * RowSpacingCm);
			Text->SetRelativeTransform(FTransform(Faces[Face].GetRotation(), Faces[Face].TransformPosition(Local)));
			Text->SetHorizontalAlignment(EHTA_Center);
			Text->SetVerticalAlignment(EVRTA_TextCenter);
			Text->SetWorldSize(TextSizeCm);
			Text->SetTextRenderColor(FigureColour);
			Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Text->SetCanEverAffectNavigation(false);
			Text->SetCastShadow(false);
			Text->RegisterComponent();
			RowTexts.Add(Text);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[FlipBoard] %s: %d face(s) %s, %d rows of %d."), *GetName(), Faces.Num(),
		bOnSockets ? TEXT("on the pylon's sockets") : TEXT("on the fallback ring"), RowCount, RowChars);
}

FString AFlipBoard::FitRow(const FString& Text) const
{
	FString Row = Text.ToUpper().Left(RowChars);
	while (Row.Len() < RowChars)
	{
		Row.AppendChar(TEXT(' '));
	}
	return Row;
}

void AFlipBoard::BuildTargetRows(TArray<FString>& OutRows) const
{
	using namespace TTMFlipBoardLocal;
	OutRows.Reset();

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	const UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
	const FString Here = Arrival ? Arrival->GetDestinationName() : FString(TEXT("THE STATION"));

	if (Phase == EMissionPhase::None || Phase == EMissionPhase::Complete)
	{
		OutRows.Add(TEXT("WELCOME TO"));
		OutRows.Add(Here);
		OutRows.Add(TEXT("NO ARRIVALS DUE"));
	}
	else
	{
		OutRows.Add(FString::Printf(TEXT("%s  FROM %s"), *FlightCode, *OriginName));
		OutRows.Add(FString::Printf(TEXT("%s  %s"), *GateName, *FlipBoardRunWord(Director->GetPhaseState().RunType)));

		// The status: the flight as the station sees it, then shore leave's own clock (it repeats the post). Shore leave
		// goes active at the latch, so ARRIVED holds for a few seconds after it first (dome T3 review)
		FString Status;
		const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
		bool bJustDocked = false;
		if (const UDockingControlComponent* Docking = UDockingControlComponent::Get(this))
		{
			const FDockingNetState& Dock = Docking->GetNetState();
			const double SinceLatch = UPreflightChecklistComponent::GetServerWorldSeconds(this) - Dock.LatchedServerTime;
			bJustDocked = Dock.bLatched && Dock.LatchedServerTime > 0.0 && SinceLatch >= 0.0 && SinceLatch < ArrivedHoldSeconds
				&& (Phase == EMissionPhase::Arrival || Phase == EMissionPhase::CargoUnload || Phase == EMissionPhase::ShoreLeave);
		}
		if (bJustDocked)
		{
			Status = TEXT("ARRIVED");
		}
		else if (Shore && Shore->IsActive())
		{
			const FShoreLeaveNetState& State = Shore->GetShoreState();
			if (State.bAllAboard)
			{
				Status = TEXT("ALL ABOARD");
			}
			else if (State.bHornSounded)
			{
				Status = TEXT("RECALL  BOARD NOW");
			}
			else
			{
				Status = FString::Printf(TEXT("SHORE LEAVE %s"),
					*FlipBoardClock(State.bFreeTimeStarted ? Shore->GetFreeTimeLeftSeconds() : State.FreeTimeSeconds));
			}
		}
		else
		{
			switch (Phase)
			{
			case EMissionPhase::Boarding:
			case EMissionPhase::PreflightChecks:
				Status = TEXT("ON TIME");
				break;
			case EMissionPhase::Launch:
			case EMissionPhase::TicketCheck:
			case EMissionPhase::Cruise:
			case EMissionPhase::InFlightEvents:
				Status = TEXT("EN ROUTE");
				break;
			case EMissionPhase::Arrival:
				Status = TEXT("ARRIVING");
				break;
			case EMissionPhase::CargoUnload:
			case EMissionPhase::ShoreLeave:
				Status = TEXT("ARRIVED");
				break;
			case EMissionPhase::Refuel:
				Status = TEXT("REFUELLING");
				break;
			case EMissionPhase::Payout:
			default:
				Status = TEXT("DEPARTED");
				break;
			}
		}
		OutRows.Add(Status);
	}

	while (OutRows.Num() < RowCount)
	{
		OutRows.Add(FString());
	}
	OutRows.SetNum(RowCount);
	for (FString& Row : OutRows)
	{
		Row = FitRow(Row);
	}
}

void AFlipBoard::Refresh()
{
	using namespace TTMFlipBoardLocal;

	TArray<FString> Rows;
	BuildTargetRows(Rows);
	if (bHasSnapped && Rows == TargetRows)
	{
		return;
	}

	TargetRows = Rows;
	TargetFlaps.SetNum(RowCount);
	for (int32 Row = 0; Row < RowCount; ++Row)
	{
		TargetFlaps[Row].SetNum(RowChars);
		for (int32 Index = 0; Index < RowChars; ++Index)
		{
			TargetFlaps[Row][Index] = FlipBoardFlapOf(TargetRows[Row][Index]);
		}
	}

	if (!bHasSnapped)
	{
		// The first read (BeginPlay, a late joiner): the board is simply showing it
		bHasSnapped = true;
		ShownFlaps = TargetFlaps;
		ApplyShownText();
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[FlipBoard] %s -> %s | %s | %s"), *GetName(), *TargetRows[0].TrimEnd(),
		RowCount > 1 ? *TargetRows[1].TrimEnd() : TEXT(""), RowCount > 2 ? *TargetRows[2].TrimEnd() : TEXT(""));
	bFlipping = true;
	FlipAccumulator = 0.0;
	SetActorTickEnabled(true);
}

void AFlipBoard::Tick(float DeltaSeconds)
{
	using namespace TTMFlipBoardLocal;
	Super::Tick(DeltaSeconds);

	if (!bFlipping)
	{
		SetActorTickEnabled(false);
		return;
	}

	FlipAccumulator += DeltaSeconds;
	const double Step = FMath::Max(FlipStepSeconds, 0.01f);
	bool bAnyMoved = false;
	bool bAnyLeft = true;
	while (bAnyLeft && FlipAccumulator >= Step)
	{
		FlipAccumulator -= Step;
		bAnyLeft = false;
		for (int32 Row = 0; Row < ShownFlaps.Num() && Row < TargetFlaps.Num(); ++Row)
		{
			for (int32 Index = 0; Index < ShownFlaps[Row].Num() && Index < TargetFlaps[Row].Num(); ++Index)
			{
				uint8& Shown = ShownFlaps[Row][Index];
				if (Shown != TargetFlaps[Row][Index])
				{
					// One flap on (the drum only turns one way)
					Shown = static_cast<uint8>((Shown + 1) % FlipBoardFlapCount);
					bAnyMoved = true;
					bAnyLeft |= Shown != TargetFlaps[Row][Index];
				}
			}
		}
	}

	if (bAnyMoved)
	{
		ApplyShownText();
		UWorld* World = GetWorld();
		const double Now = World ? World->GetTimeSeconds() : 0.0;
		if (ClackSound && !IsHidden() && World && Now - LastClackTime >= ClackIntervalSeconds)
		{
			LastClackTime = Now;
			UGameplayStatics::PlaySoundAtLocation(this, ClackSound, GetActorLocation() + FVector(0.0f, 0.0f, FallbackBoardHeightCm),
				ClackVolume, FMath::FRandRange(0.85f, 1.15f));
		}
	}
	if (!bAnyLeft)
	{
		bFlipping = false;
		SetActorTickEnabled(false);
	}
}

FString AFlipBoard::GetShownRow(int32 Row) const
{
	using namespace TTMFlipBoardLocal;
	FString Out;
	if (ShownFlaps.IsValidIndex(Row))
	{
		for (const uint8 Flap : ShownFlaps[Row])
		{
			Out.AppendChar(FlipBoardAlphabet[FMath::Min<int32>(Flap, FlipBoardFlapCount - 1)]);
		}
	}
	return Out;
}

void AFlipBoard::ApplyShownText()
{
	for (int32 Row = 0; Row < RowCount; ++Row)
	{
		const FText Text = FText::FromString(GetShownRow(Row));
		for (int32 Index = Row; Index < RowTexts.Num(); Index += RowCount)
		{
			if (UTextRenderComponent* RowText = RowTexts[Index])
			{
				RowText->SetText(Text);
			}
		}
	}
}
