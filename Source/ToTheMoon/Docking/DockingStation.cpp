// Copyright Epic Games, Inc. All Rights Reserved.

#include "Docking/DockingStation.h"
#include "Docking/DockingControlComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/HullCamMount.h"
#include "Flight/ShipNavComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "DockingStation"

namespace TTMDockStationLocal
{
	const FName DockStationScreenSocket(TEXT("Screen"));
	const FName DockStationNeedleRangeSocket(TEXT("Needle_Range"));
	const FName DockStationNeedleClosingSocket(TEXT("Needle_Closing"));
	const FName DockStationStickSocket(TEXT("Stick"));
	const FName DockStationLeverSocket(TEXT("Lever"));
	const FName DockStationBeeperSocket(TEXT("Beeper"));
	const FName DockStationParamFeed(TEXT("Feed"));
	const FName DockStationParamPowerOn(TEXT("PowerOn"));
	const FName DockStationParamChannel(TEXT("Channel"));
	const FName DockStationParamRoll(TEXT("Roll"));

	/** The panel's screen slot (M_HullCamScreen). */
	constexpr int32 DockStationScreenSlot = 1;

	/** The tile names, in EDockStationTile order (sockets Tile_<Name>, meshes SM_DockStation_Tile_<Name>_On / _Off). */
	const TCHAR* const DockStationTileNames[] = { TEXT("StandBy"), TEXT("YouHaveControl"), TEXT("AutoHasControl"), TEXT("TugHasControl"),
		TEXT("OnCentre"), TEXT("TooFast"), TEXT("WaveOff"), TEXT("BerthClosed") };
	constexpr int32 DockStationStrikeCount = 3;

	/** The operator's points without the panel's sockets (panel space: +X out of the wall, the brief's 62 cm and Z 164). */
	const FVector DockStationEyeFallback(62.0f, 0.0f, 164.0f);
	const FVector DockStationStandFallback(62.0f, 0.0f, 0.0f);

	/** Needles swing to a new value this fast (v per second; a dead dial falls to rest). */
	constexpr float DockStationNeedleRate = 1.5f;

	/** The brief's needle sweep: angle = 135 - 270 v about local Z. */
	float DockStationNeedleYaw(float V)
	{
		return 135.0f - 270.0f * FMath::Clamp(V, 0.0f, 1.0f);
	}

	bool DockStationBlinkOn(double Time, float Hz)
	{
		return FMath::Frac(Time * FMath::Max(0.1f, Hz)) < 0.5;
	}

	USoundBase* DockStationLoadSound(const TSoftObjectPtr<USoundBase>& Sound)
	{
		if (Sound.IsNull())
		{
			return nullptr;
		}
		if (USoundBase* Loaded = Sound.Get())
		{
			return Loaded;
		}
		const FString Package = Sound.ToSoftObjectPath().GetLongPackageName();
		return FPackageName::DoesPackageExist(Package) ? Sound.LoadSynchronous() : nullptr;
	}

	UStaticMeshComponent* DockStationMakePart(AActor* Owner, USceneComponent* Parent, const FName Name)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		// Movable: its mesh swaps (lamps) and turns (needles, stick, lever) during play; a Static component refuses both
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetGenerateOverlapEvents(false);
		return Part;
	}
}

ADockingStation::ADockingStation()
{
	using namespace TTMDockStationLocal;

	// The pilot seat's rules, standing: no nav controls (bCopilotSeat), the stick and lever keys (bDockingStation)
	bCopilotSeat = true;
	bDockingStation = true;
	SeatFacingYawOffsetDeg = 180.0f;	// the operator faces the wall (+X is out of it)
	EyeSocketName = FName(TEXT("OperatorEye"));
	ExitPointFallback = DockStationStandFallback;
	DefaultSeatedPitchDeg = -8.0f;
	SeatedLookYawLimitDeg = 75.0f;
	SeatedLookPitchMinDeg = -55.0f;
	SeatedLookPitchMaxDeg = 35.0f;
	if (PilotEye)
	{
		PilotEye->SetRelativeLocation(DockStationEyeFallback);
	}
	if (ExitPoint)
	{
		ExitPoint->SetRelativeLocation(ExitPointFallback);
	}
	// The Use box covers the panel face (70 x 114, Z 88-202)
	if (UseZone)
	{
		UseZone->SetBoxExtent(FVector(10.0f, 36.0f, 58.0f));
		UseZone->SetRelativeLocation(FVector(8.0f, 0.0f, 145.0f));
	}

	SeatMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_DockStation_Panel")));
	FallbackSeatMeshAsset.Reset();

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("DockCapture"));
	Capture->SetupAttachment(SeatMesh);
	TTMHullCam::SetUpFeedCapture(Capture, FeedExposureBias, FeedHighlightContrast);

	NeedleRange = DockStationMakePart(this, SeatMesh, TEXT("NeedleRange"));
	NeedleClosing = DockStationMakePart(this, SeatMesh, TEXT("NeedleClosing"));
	StickMesh = DockStationMakePart(this, SeatMesh, TEXT("StickMesh"));
	LeverMesh = DockStationMakePart(this, SeatMesh, TEXT("LeverMesh"));
	for (int32 Index = 0; Index < static_cast<int32>(EDockStationTile::Count); ++Index)
	{
		TileMeshes.Add(DockStationMakePart(this, SeatMesh, FName(*FString::Printf(TEXT("Tile_%s"), DockStationTileNames[Index]))));
	}
	for (int32 Index = 0; Index < DockStationStrikeCount; ++Index)
	{
		StrikeMeshes.Add(DockStationMakePart(this, SeatMesh, FName(*FString::Printf(TEXT("Strike_%d"), Index + 1))));
	}

	NeedleAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_DockStation_DialNeedle")));
	StickAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_DockStation_Stick")));
	LeverAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_DockStation_Lever")));
	StrikeOnAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_DockStation_Strike_On")));
	StrikeOffAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_DockStation_Strike_Off")));

	BeepSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_DockBeep.SFX_DockBeep")));
	HandOffChime = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_DockChime.SFX_DockChime")));
	WaveOffBuzzer = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_DockWaveOff.SFX_DockWaveOff")));
	BumpSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_DockBonk.SFX_DockBonk")));
}

void ADockingStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyStationArt();
	TTMHullCam::ApplyFeedExposure(Capture, FeedExposureBias, FeedHighlightContrast);
}

void ADockingStation::BeginPlay()
{
	Super::BeginPlay();
	ApplyStationArt();
	if (const UDockingControlComponent* Docking = UDockingControlComponent::Get(this))
	{
		ShownHandOffCount = Docking->GetNetState().HandOffCount;
		ShownWaveOffCount = Docking->GetNetState().WaveOffCount;
		bShownSeeded = true;
	}
	if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		SeenContactSerial = Nav->GetLastDockContact().Serial;
		LastBonkSerial = SeenContactSerial;
	}
}

FDockStationReadout ADockingStation::ReadDials() const
{
	FDockStationReadout Out;
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav || !UDockingControlComponent::IsBackInPhase(Nav->GetDockPhase()))
	{
		return Out;
	}
	Out.bLive = true;
	Out.RangeM = FMath::Max(0.0f, Nav->GetDockRangeM());
	Out.ClosingMs = Nav->GetDockClosingSpeedMs();
	Out.OffsetM = Nav->GetDockOffsetM();
	Out.Stick = Nav->GetDockStick();
	Out.LeverMs = Nav->GetDockLeverMs();
	return Out;
}

bool ADockingStation::IsLocalOperatorInControl() const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const APawn* Seated = GetSeatedPawn();
	return bLocalOperator && Nav && Seated && Seated->IsLocallyControlled() && Nav->GetDockOperator() == Seated
		&& Nav->GetDockController() == EShipDockController::Operator && UDockingControlComponent::IsBackInPhase(Nav->GetDockPhase());
}

void ADockingStation::ApplyStationArt()
{
	using namespace TTMDockStationLocal;
	if (!SeatMesh)
	{
		return;
	}
	auto Seat = [this](UStaticMeshComponent* Part, const FName Socket, const TSoftObjectPtr<UStaticMesh>& Asset)
	{
		if (!Part)
		{
			return;
		}
		if (!Asset.IsNull())
		{
			TTMFlightDeckAssets::ApplyMesh(Part, Asset);
		}
		const bool bSocket = SeatMesh->GetStaticMesh() && SeatMesh->DoesSocketExist(Socket);
		Part->AttachToComponent(SeatMesh, FAttachmentTransformRules::KeepRelativeTransform, bSocket ? Socket : NAME_None);
		Part->SetVisibility(bSocket && Part->GetStaticMesh() != nullptr);
	};

	Seat(NeedleRange, DockStationNeedleRangeSocket, NeedleAsset);
	Seat(NeedleClosing, DockStationNeedleClosingSocket, NeedleAsset);
	Seat(StickMesh, DockStationStickSocket, StickAsset);
	Seat(LeverMesh, DockStationLeverSocket, LeverAsset);

	TileOn.SetNum(static_cast<int32>(EDockStationTile::Count));
	TileOff.SetNum(static_cast<int32>(EDockStationTile::Count));
	for (int32 Index = 0; Index < TileMeshes.Num() && Index < static_cast<int32>(EDockStationTile::Count); ++Index)
	{
		const FString Base = FString::Printf(TEXT("SM_DockStation_Tile_%s"), DockStationTileNames[Index]);
		TileOn[Index] = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(*(Base + TEXT("_On")))));
		TileOff[Index] = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(*(Base + TEXT("_Off")))));
		Seat(TileMeshes[Index], FName(*FString::Printf(TEXT("Tile_%s"), DockStationTileNames[Index])), TSoftObjectPtr<UStaticMesh>());
		SetLit(TileMeshes[Index], TileOn[Index], TileOff[Index], Index == static_cast<int32>(EDockStationTile::StandBy));
	}
	StrikeOn = TTMFlightDeckAssets::LoadMeshIfPresent(StrikeOnAsset);
	StrikeOff = TTMFlightDeckAssets::LoadMeshIfPresent(StrikeOffAsset);
	for (int32 Index = 0; Index < StrikeMeshes.Num(); ++Index)
	{
		Seat(StrikeMeshes[Index], FName(*FString::Printf(TEXT("Strike_%d"), Index + 1)), TSoftObjectPtr<UStaticMesh>());
		SetLit(StrikeMeshes[Index], StrikeOn, StrikeOff, false);
	}

	// The needles at rest (v = 0)
	if (NeedleRange) { NeedleRange->SetRelativeRotation(FRotator(0.0f, DockStationNeedleYaw(0.0f), 0.0f)); }
	if (NeedleClosing) { NeedleClosing->SetRelativeRotation(FRotator(0.0f, DockStationNeedleYaw(0.0f), 0.0f)); }
}

void ADockingStation::SetLit(UStaticMeshComponent* Mesh, UStaticMesh* On, UStaticMesh* Off, bool bLit)
{
	if (!Mesh)
	{
		return;
	}
	UStaticMesh* Wanted = bLit ? On : Off;
	if (Wanted && Mesh->GetStaticMesh() != Wanted)
	{
		Mesh->SetStaticMesh(Wanted);
	}
	const bool bSeated = Mesh->GetAttachSocketName() != NAME_None;
	Mesh->SetVisibility(bSeated && Mesh->GetStaticMesh() != nullptr);
}

// ---------------------------------------------------------------------------------------------------------------
// IUseInteractable

FText ADockingStation::GetUsePrompt() const
{
	return LOCTEXT("PromptMan", "Take the docking controls");
}

FText ADockingStation::GetUsePromptFor(const APlayerController* User) const
{
	if (User && GetSeatedPawn() && GetSeatedPawn() == User->GetPawn())
	{
		return LOCTEXT("PromptStepAway", "Step away from the docking controls");
	}
	// The tow: nobody takes over (the station says so instead of offering the controls)
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	if (Docking && Docking->GetControl() == EDockControl::Tug)
	{
		return LOCTEXT("PromptTug", "The tug has her. Hands off");
	}
	return GetUsePrompt();
}

bool ADockingStation::IsStationDone() const
{
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	if (!Docking)
	{
		return false;
	}
	const EDockControl Control = Docking->GetControl();
	return Control == EDockControl::Refused || Control == EDockControl::Latched;
}

bool ADockingStation::CanUse(const APlayerController* User) const
{
	// The operator can always step away; nobody new mans it once the berth is closed or she is latched
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (Pawn && GetSeatedPawn() == Pawn)
	{
		return true;
	}
	return !IsStationDone() && Super::CanUse(User);
}

bool ADockingStation::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	if (GetSeatedPawn() == Pawn)
	{
		return true;
	}
	if (IsStationDone())
	{
		return false;
	}
	if (GetSeatedPawn())
	{
		OutRefusal = FText::Format(LOCTEXT("RefuseManned", "[Ship] {0} has the docking controls."),
			FText::FromString(UDockingControlComponent::DescribePawn(GetSeatedPawn())));
		return false;
	}
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	if (Docking && Docking->GetControl() == EDockControl::Tug)
	{
		OutRefusal = LOCTEXT("RefuseTug", "[Ship] The tug has her. Hands off the docking controls till she's latched.");
		return false;
	}
	if (FindSeatOccupiedBy(Pawn))
	{
		OutRefusal = LOCTEXT("RefuseSeated", "[Ship] Get up first ([Space]), then take the docking controls.");
		return false;
	}
	// The seat's other rules (hands empty, no passenger in tow)
	return Super::CanStartUse(User, OutRefusal);
}

ADockingStation* ADockingStation::FindInWorld(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ADockingStation> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Local operator

void ADockingStation::UpdateLocalStationControls(APlayerController* PC, const FVector2D& StickKeys, float LeverRateKeys, float LeverSteps, float DeltaSeconds)
{
	bLocalOperator = true;
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Nav || !Pawn)
	{
		return;
	}
	const FShipDockingFlightTuning& NT = Nav->GetDockingTuning();
	const float Dt = FMath::Max(DeltaSeconds, 0.0f);
	const bool bControl = IsLocalOperatorInControl();

	// Taking control: start from what the ship is being flown with (no snap, like the throttle after AUTO)
	if (bControl && !bLocalHadControl)
	{
		LocalStick = Nav->GetDockStick();
		LocalLeverMs = Nav->GetDockLeverMs();
		LeverAccumMs = LocalLeverMs;
	}
	bLocalHadControl = bControl;

	// A bump: the lever goes back to HOLD (the server ignores it until it is)
	const FShipDockContact& Contact = Nav->GetLastDockContact();
	if (Contact.Serial != SeenContactSerial)
	{
		SeenContactSerial = Contact.Serial;
		if (Contact.Result != EShipDockContactResult::Clean)
		{
			LocalLeverMs = 0.0f;
			LeverAccumMs = 0.0f;
		}
	}

	if (!bControl)
	{
		// Not ours (STAND BY, AUTO, the tug, holding without us): the hand rests, nothing is sent
		LocalStick = FVector2D::ZeroVector;
		LocalLeverMs = 0.0f;
		LeverAccumMs = 0.0f;
		return;
	}

	// The stick follows the keys and springs back to centre
	const float RateX = FMath::IsNearlyZero(StickKeys.X) ? StickReturnPerSecond : StickRampPerSecond;
	const float RateY = FMath::IsNearlyZero(StickKeys.Y) ? StickReturnPerSecond : StickRampPerSecond;
	LocalStick.X = FMath::FInterpConstantTo(LocalStick.X, FMath::Clamp(StickKeys.X, -1.0f, 1.0f), Dt, RateX);
	LocalStick.Y = FMath::FInterpConstantTo(LocalStick.Y, FMath::Clamp(StickKeys.Y, -1.0f, 1.0f), Dt, RateY);

	// The lever: held keys slide it, the wheel clicks it; it sits in the nav's 0.25 m/s clicks
	const float Step = FMath::Max(NT.LeverStepMs, 0.05f);
	LeverAccumMs = FMath::Clamp(LeverAccumMs + LeverRateKeys * LeverRatePerSecond * Dt + LeverSteps * Step, NT.LeverMinMs, NT.LeverMaxMs);
	LocalLeverMs = FMath::Clamp(FMath::RoundToFloat(LeverAccumMs / Step) * Step, NT.LeverMinMs, NT.LeverMaxMs);

	// The nav rate-limits and sends it (unreliable, through the pawn's movement component)
	FShipDockInput Input;
	Input.StickRight = LocalStick.X;
	Input.StickUp = LocalStick.Y;
	Input.LeverMs = LocalLeverMs;
	UShipNavComponent::SendDockInput(Pawn, Input);
}

void ADockingStation::OnLocalControlsEnded()
{
	bLocalOperator = false;
	bLocalHadControl = false;
	LocalStick = FVector2D::ZeroVector;
	LocalLeverMs = 0.0f;
	LeverAccumMs = 0.0f;
}

bool ADockingStation::BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const
{
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
	const FString UseKey = TTMPC ? TTMPC->GetUseKeyLabel().ToString() : FString(TEXT("E"));
	if (!Docking || !Nav)
	{
		OutLines.Add(TEXT("DOCKING  |  no docking control on this game state"));
		OutLines.Add(FString::Printf(TEXT("[%s] or [Space]: step away"), *UseKey));
		return true;
	}
	const FDockingNetState& S = Docking->GetNetState();
	const FDockStationTuning& T = Docking->GetTuning();
	const FShipDockingFlightTuning& NT = Nav->GetDockingTuning();
	const EDockControl Control = Docking->GetControl();

	// "DOCKING  |  range 12.4 m  |  closing 0.8 m/s  |  off 0.4 m left  |  lever IN 0.75"
	const FDockStationReadout R = ReadDials();
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const bool bDialsDead = Damage && Damage->GetZoneState(EShipDamageZone::Antenna).State == EShipZoneState::Holed;
	const float Lever = IsLocalOperatorInControl() ? LocalLeverMs : R.LeverMs;
	const FString LeverWord = FMath::IsNearlyZero(Lever) ? FString(TEXT("HOLD"))
		: FString::Printf(TEXT("%s %.2f"), Lever > 0.0f ? TEXT("IN") : TEXT("OUT"), FMath::Abs(Lever));
	if (R.bLive && !bDialsDead)
	{
		FString Off = FString::Printf(TEXT("off %.1f m %s"), FMath::Abs(R.OffsetM.X), R.OffsetM.X >= 0.0f ? TEXT("right") : TEXT("left"));
		if (FMath::Abs(R.OffsetM.Y) >= 0.05f)
		{
			Off += FString::Printf(TEXT(", %.1f m %s"), FMath::Abs(R.OffsetM.Y), R.OffsetM.Y >= 0.0f ? TEXT("high") : TEXT("low"));
		}
		OutLines.Add(FString::Printf(TEXT("DOCKING  |  range %.1f m  |  closing %.1f m/s  |  %s  |  lever %s"), R.RangeM, R.ClosingMs, *Off, *LeverWord));
	}
	else if (R.bLive)
	{
		OutLines.Add(FString::Printf(TEXT("DOCKING  |  dials dead (antenna broken): dock by the camera  |  lever %s"), *LeverWord));
	}
	else
	{
		OutLines.Add(FString::Printf(TEXT("DOCKING  |  %s"), TTMDocking::ControlWord(Control)));
	}

	// The lamps in words, the strikes and any countdown
	FString State = TTMDocking::ControlWord(Control);
	const float Left = Docking->GetCountdownSecondsLeft();
	if ((Control == EDockControl::WaitingForOperator || Control == EDockControl::Holding) && Left >= 0.0f)
	{
		State += FString::Printf(TEXT(": AUTO in %.0f s"), Left);
	}
	else if (Control == EDockControl::Manual && Left >= 0.0f)
	{
		State += FString::Printf(TEXT(" (%.0f s left before AUTO)"), Left);
	}
	if (S.Strikes > 0)
	{
		State += FString::Printf(TEXT("  |  strikes %d of %d"), S.Strikes, T.AutoMaxStrikes);
	}
	if (S.bWaveOffLit)
	{
		State += TEXT("  |  WAVE-OFF");
	}
	OutLines.Add(State);

	if (bShowKeys)
	{
		OutLines.Add(TEXT("[W] [S] stick up / down   [A] [D] sideways   [Shift] [Ctrl] or wheel: lever IN / OUT"));
		OutLines.Add(FString::Printf(TEXT("[%s] or [Space]: step away"), *UseKey));
	}
	else
	{
		OutLines.Add(TEXT("[Space]: step away"));
	}

	// The hint
	const bool bTooFast = R.bLive && R.ClosingMs > NT.CleanMaxClosingMs && R.RangeM < NT.TooFastRangeM;
	const bool bMine = Nav->GetDockOperator() && Nav->GetDockOperator() == GetSeatedPawn();
	switch (Control)
	{
	case EDockControl::Manual:
		if (bTooFast)
		{
			OutLines.Add(FString::Printf(TEXT("TOO FAST: lever back, under %.1f m/s at the collar."), NT.CleanMaxClosingMs));
			bOutHintAmber = true;
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("Back her in: under %.1f m/s and inside %.1f m at the collar. Keep the cross in the circle."),
				NT.CleanMaxClosingMs, NT.CleanMaxOffsetM));
		}
		break;
	case EDockControl::Auto:
		OutLines.Add(S.bAutoAfterTimeout && bMine ? TEXT("AUTO took over (no dock in time): step away and back to take control again.")
			: TEXT("AUTO has her: you take over at once while you man the station."));
		bOutHintAmber = S.bWaveOffLit;
		break;
	case EDockControl::Refused:
		OutLines.Add(TEXT("BERTH CLOSED: the depot sent us home."));
		bOutHintAmber = true;
		break;
	case EDockControl::Latched:
		OutLines.Add(TEXT("Latched! The clamps are closing."));
		break;
	case EDockControl::Tug:
		OutLines.Add(TEXT("The tug has her. Hands off."));
		break;
	case EDockControl::Holding:
	case EDockControl::WaitingForOperator:
		OutLines.Add(TEXT("Taking control..."));
		break;
	default:
		OutLines.Add(TEXT("The controls come alive after the turnaround (STAND BY)."));
		break;
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Local visuals

void ADockingStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateVisuals(DeltaSeconds);
}

bool ADockingStation::IsLocalPlayerNear(float RangeCm) const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC && PC->IsLocalController() ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	const FVector Screen = SeatMesh && SeatMesh->DoesSocketExist(TTMDockStationLocal::DockStationScreenSocket)
		? SeatMesh->GetSocketLocation(TTMDockStationLocal::DockStationScreenSocket) : GetActorLocation();
	return FVector::DistSquared(Pawn->GetActorLocation(), Screen) <= FMath::Square(RangeCm);
}

void ADockingStation::UpdateVisuals(float DeltaSeconds)
{
	using namespace TTMDockStationLocal;
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const UWorld* World = GetWorld();
	if (!Docking || !Nav || !World || IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	const FDockingNetState& S = Docking->GetNetState();
	const FDockStationTuning& T = Docking->GetTuning();
	const FShipDockingFlightTuning& NT = Nav->GetDockingTuning();
	const EDockControl Control = Docking->GetControl();
	const double Time = World->GetTimeSeconds();
	const FDockStationReadout R = ReadDials();

	// Tiles (TOO FAST and BERTH CLOSED blink: the "only red blinks" rule)
	const bool bFlying = R.bLive && Control != EDockControl::Latched && Control != EDockControl::StandBy;
	const bool bOnCentre = bFlying && R.OffsetM.Size() <= NT.CleanMaxOffsetM;
	const bool bTooFast = bFlying && R.ClosingMs > NT.CleanMaxClosingMs && R.RangeM < NT.TooFastRangeM;
	const bool bBlink = DockStationBlinkOn(Time, T.BlinkHz);
	bool Lit[static_cast<int32>(EDockStationTile::Count)] = {};
	Lit[static_cast<int32>(EDockStationTile::StandBy)] = Control == EDockControl::StandBy || Control == EDockControl::WaitingForOperator || Control == EDockControl::Holding;
	Lit[static_cast<int32>(EDockStationTile::YouHaveControl)] = Control == EDockControl::Manual;
	Lit[static_cast<int32>(EDockStationTile::AutoHasControl)] = Control == EDockControl::Auto;
	Lit[static_cast<int32>(EDockStationTile::TugHasControl)] = Control == EDockControl::Tug;
	Lit[static_cast<int32>(EDockStationTile::OnCentre)] = bOnCentre;
	Lit[static_cast<int32>(EDockStationTile::TooFast)] = bTooFast && bBlink;
	Lit[static_cast<int32>(EDockStationTile::WaveOff)] = S.bWaveOffLit;
	Lit[static_cast<int32>(EDockStationTile::BerthClosed)] = Control == EDockControl::Refused && bBlink;
	for (int32 Index = 0; Index < TileMeshes.Num() && Index < TileOn.Num(); ++Index)
	{
		SetLit(TileMeshes[Index], TileOn[Index], TileOff[Index], Lit[Index]);
	}
	for (int32 Index = 0; Index < StrikeMeshes.Num(); ++Index)
	{
		SetLit(StrikeMeshes[Index], StrikeOn, StrikeOff, S.Strikes > Index);
	}

	// Needles: the depot's beacon by radio (antenna Broken: dead at rest; Dented: they jitter)
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const EShipZoneState Antenna = Damage ? Damage->GetZoneState(EShipDamageZone::Antenna).State : EShipZoneState::Intact;
	float RangeV = 0.0f;
	float ClosingV = 0.0f;
	if (R.bLive && Antenna != EShipZoneState::Holed)
	{
		RangeV = R.RangeM / FMath::Max(T.RangeDialMaxM, 1.0f);
		ClosingV = FMath::Max(0.0f, R.ClosingMs) / FMath::Max(T.ClosingDialMaxMs, 0.5f);
		if (Antenna == EShipZoneState::Dented)
		{
			RangeV += FMath::Sin(Time * 23.0) * 0.03f;
			ClosingV += FMath::Sin(Time * 31.0 + 1.0) * 0.04f;
		}
	}
	NeedleRangeV = FMath::FInterpConstantTo(NeedleRangeV, FMath::Clamp(RangeV, 0.0f, 1.0f), DeltaSeconds, DockStationNeedleRate);
	NeedleClosingV = FMath::FInterpConstantTo(NeedleClosingV, FMath::Clamp(ClosingV, 0.0f, 1.0f), DeltaSeconds, DockStationNeedleRate);
	if (NeedleRange) { NeedleRange->SetRelativeRotation(FRotator(0.0f, DockStationNeedleYaw(NeedleRangeV), 0.0f)); }
	if (NeedleClosing) { NeedleClosing->SetRelativeRotation(FRotator(0.0f, DockStationNeedleYaw(NeedleClosingV), 0.0f)); }

	// The stick and lever: the local operator's own hand, else what the ship is being flown with (AUTO moves them too).
	// The engine bay's RCS cough shudders the stick.
	const bool bOwnHand = IsLocalOperatorInControl();
	FVector2D Stick = bOwnHand ? LocalStick : (R.bLive ? R.Stick : FVector2D::ZeroVector);
	const float Lever = bOwnHand ? LocalLeverMs : (R.bLive ? R.LeverMs : 0.0f);
	if (Nav->IsDockRcsCoughing())
	{
		Stick += FVector2D(FMath::Sin(Time * 61.0), FMath::Sin(Time * 47.0 + 2.0)) * 0.15f;
	}
	// Tilt about local X sideways and local Y up / down; the lever about local Y (IN negative)
	if (StickMesh) { StickMesh->SetRelativeRotation(FRotator(Stick.Y * StickTiltDeg, 0.0f, Stick.X * StickTiltDeg)); }
	if (LeverMesh) { LeverMesh->SetRelativeRotation(FRotator(-Lever * LeverDegPerMs, 0.0f, 0.0f)); }

	const bool bNear = IsLocalPlayerNear(T.MonitorRangeCm);
	UpdateMonitor(DeltaSeconds, bNear);
	UpdateSounds(DeltaSeconds, bNear, R);
}

void ADockingStation::UpdateMonitor(float DeltaSeconds, bool bNear)
{
	using namespace TTMDockStationLocal;
	const UWorld* World = GetWorld();
	if (!World || !SeatMesh || !Capture)
	{
		return;
	}
	if (!ScreenMID && SeatMesh->GetNumMaterials() > DockStationScreenSlot && SeatMesh->GetMaterial(DockStationScreenSlot))
	{
		ScreenMID = SeatMesh->CreateDynamicMaterialInstance(DockStationScreenSlot);
	}
	if (!FeedTarget && ScreenMID)
	{
		// Its own target: the cockpit monitor keeps RT_HullCam
		FeedTarget = TTMHullCam::MakeFeedTarget(this, TEXT("DockFeed"));
		Capture->TextureTarget = FeedTarget;
		ScreenMID->SetTextureParameterValue(DockStationParamFeed, FeedTarget);
		// The label atlas row = the EHullCamChannel value: 6 reads DOCK
		ScreenMID->SetScalarParameterValue(DockStationParamChannel, static_cast<float>(EHullCamChannel::Dock));
		ScreenMID->SetScalarParameterValue(DockStationParamRoll, 0.0f);
	}
	if (!DockMount.IsValid() && World->GetTimeSeconds() >= NextMountLookup)
	{
		NextMountLookup = World->GetTimeSeconds() + 2.0;
		DockMount = AHullCamMount::FindForChannel(this, EHullCamChannel::Dock);
	}
	const AHullCamMount* Mount = DockMount.Get();
	// On for the back-in (and a few seconds after the latch); off before it, after it and when the berth is refused
	const bool bShowing = UDockingControlComponent::IsBackInShowing(this);
	if (ScreenMID)
	{
		ScreenMID->SetScalarParameterValue(DockStationParamPowerOn, Mount && bShowing ? 1.0f : 0.0f);
	}

	// Only on a machine whose player stands at the station (the brief's cost rule)
	bCapturing = bNear && bShowing && Mount && FeedTarget;
	if (!bCapturing)
	{
		bForceCapture = true;
		CaptureAccum = 0.0f;
		return;
	}
	CaptureAccum += DeltaSeconds;
	const float Period = 1.0f / FMath::Max(CaptureHz, 1.0f);
	if (bForceCapture || CaptureAccum >= Period)
	{
		bForceCapture = false;
		CaptureAccum = FMath::Fmod(CaptureAccum, Period);
		const FTransform Lens = Mount->GetLensTransform();
		Capture->SetWorldLocationAndRotation(Lens.GetLocation(), Lens.GetRotation());
		Capture->FOVAngle = Mount->GetFieldOfView();
		TTMHullCam::PrepareFeedCapture(Capture);
		Capture->CaptureScene();
	}
}

void ADockingStation::PlayAtStation(const TSoftObjectPtr<USoundBase>& Sound, FName Socket) const
{
	USoundBase* Loaded = TTMDockStationLocal::DockStationLoadSound(Sound);
	if (!Loaded)
	{
		return;
	}
	const FVector Where = SeatMesh && SeatMesh->DoesSocketExist(Socket) ? SeatMesh->GetSocketLocation(Socket) : GetActorLocation();
	UGameplayStatics::PlaySoundAtLocation(this, Loaded, Where);
}

void ADockingStation::UpdateSounds(float DeltaSeconds, bool bNear, const FDockStationReadout& Readout)
{
	using namespace TTMDockStationLocal;
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	if (!Docking)
	{
		return;
	}
	const FDockingNetState& S = Docking->GetNetState();
	const FDockStationTuning& T = Docking->GetTuning();
	const EDockControl Control = Docking->GetControl();
	if (!bShownSeeded)
	{
		ShownHandOffCount = S.HandOffCount;
		ShownWaveOffCount = S.WaveOffCount;
		bShownSeeded = true;
	}

	// The hand-off chime and the wave-off buzzer (at the station: attenuation does the rest)
	if (S.HandOffCount != ShownHandOffCount)
	{
		ShownHandOffCount = S.HandOffCount;
		if (S.HandOffCount != 0)
		{
			PlayAtStation(HandOffChime, DockStationScreenSocket);
		}
	}
	if (S.WaveOffCount != ShownWaveOffCount)
	{
		ShownWaveOffCount = S.WaveOffCount;
		if (S.WaveOffCount != 0)
		{
			PlayAtStation(WaveOffBuzzer, DockStationBeeperSocket);
		}
	}

	// The BONK of a bump or hard dock: every machine, ship-wide (physics already applied the hit, kick and jolt)
	if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		const FShipDockContact& Contact = Nav->GetLastDockContact();
		if (Contact.Serial != LastBonkSerial)
		{
			LastBonkSerial = Contact.Serial;
			USoundBase* Bonk = Contact.Result != EShipDockContactResult::Clean ? DockStationLoadSound(BumpSound) : nullptr;
			if (Bonk)
			{
				UGameplayStatics::PlaySound2D(this, Bonk);
			}
		}
	}

	// The parking beeper: faster as the range closes; silent when refused, latched or far away
	const bool bBeeping = bNear && Readout.bLive && Control != EDockControl::Refused && Control != EDockControl::Latched
		&& Control != EDockControl::StandBy && Readout.RangeM < T.BeeperStartM;
	if (!bBeeping)
	{
		BeepAccum = 0.0f;
		return;
	}
	const float Closeness = 1.0f - FMath::Clamp(Readout.RangeM / FMath::Max(T.BeeperStartM, 1.0f), 0.0f, 1.0f);
	const float Hz = FMath::Lerp(T.BeeperSlowHz, T.BeeperFastHz, Closeness);
	BeepAccum += DeltaSeconds * Hz;
	if (BeepAccum >= 1.0f)
	{
		BeepAccum = FMath::Fmod(BeepAccum, 1.0f);
		PlayAtStation(BeepSound, DockStationBeeperSocket);
	}
}

FString ADockingStation::DescribeLocal() const
{
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	return FString::Printf(TEXT("Dock station %s: operator %s | monitor %s%s | DOCK camera %s | panel mesh %s | local lever %.2f m/s, stick (%.2f, %.2f)"),
		*GetName(), GetSeatedPawn() ? *UDockingControlComponent::DescribePawn(GetSeatedPawn()) : TEXT("nobody"),
		ScreenMID ? TEXT("ready") : TEXT("NO SCREEN MATERIAL"), bCapturing ? TEXT(", capturing") : TEXT(""),
		DockMount.IsValid() ? TEXT("found") : TEXT("NOT PLACED"), SeatMesh && SeatMesh->GetStaticMesh() ? *SeatMesh->GetStaticMesh()->GetName() : TEXT("none"),
		LocalLeverMs, LocalStick.X, LocalStick.Y);
}

#undef LOCTEXT_NAMESPACE
