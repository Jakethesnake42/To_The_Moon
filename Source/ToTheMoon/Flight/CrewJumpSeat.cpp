// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/CrewJumpSeat.h"
#include "Physics/CrewBodyBridge.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/ShipNavComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Physics/GrabberComponent.h"
#include "ToTheMoonCharacter.h"
#include "ToTheMoonPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "CrewJumpSeat"

namespace TTMCrewJumpSeatLocal
{
	/** The back's sockets (Docs/Art/Brief_CabinRefit.md section 1; back pivot on the wall at floor level, +X toward the
	 *  nose) and the brief's numbers for when the back mesh is not imported yet. */
	const FName JumpSeatEyeSocket(TEXT("EyePoint"));
	const FName JumpSeatPanHingeSocket(TEXT("PanHinge"));
	const FName JumpSeatLampSocket(TEXT("Lamp"));
	const FName JumpSeatFastenSocket(TEXT("Fasten"));
	const FVector JumpSeatExitFallback(75.0f, 0.0f, 0.0f);
	const FVector JumpSeatPanHingeFallback(6.0f, 0.0f, 42.0f);
	const FVector JumpSeatLampFallback(1.0f, 18.0f, 122.0f);
	const FVector JumpSeatFastenFallback(1.0f, 0.0f, 128.0f);

	/** The use zone: over the folded pan and the back, and over the pan when it is down (X -2 to 50, Z 35 to 115). */
	const FVector JumpSeatUseZoneCentre(24.0f, 0.0f, 75.0f);
	const FVector JumpSeatUseZoneExtent(26.0f, 27.0f, 40.0f);

	const TCHAR* const JumpSeatBuckleSoundPath = TEXT("/Game/Audio/SFX/SFX_FuseClick.SFX_FuseClick");
	const TCHAR* const JumpSeatClunkSoundPath = TEXT("/Game/Audio/SFX/SFX_SeatClunk.SFX_SeatClunk");

	FString JumpSeatPersonName(const APawn* Pawn)
	{
		const APlayerState* State = Pawn ? Pawn->GetPlayerState() : nullptr;
		const FString Name = State ? State->GetPlayerName() : FString();
		return !Name.IsEmpty() ? Name : FString(TEXT("Someone"));
	}

	void JumpSeatAttach(UStaticMeshComponent* Part, UStaticMeshComponent* Back, FName Socket, const FVector& Fallback)
	{
		if (!Part || !Back)
		{
			return;
		}
		if (Back->DoesSocketExist(Socket))
		{
			Part->AttachToComponent(Back, FAttachmentTransformRules::KeepRelativeTransform, Socket);
			Part->SetRelativeLocation(FVector::ZeroVector);
		}
		else
		{
			Part->AttachToComponent(Back, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			Part->SetRelativeLocation(Fallback);
		}
	}

	UStaticMeshComponent* JumpSeatMakePart(ACrewJumpSeat* Owner, USceneComponent* Parent, const TCHAR* Name)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	}
}

ACrewJumpSeat::ACrewJumpSeat()
{
	using namespace TTMCrewJumpSeatLocal;

	// The copilot's rules: never the nav controls, no flying keys (Space gets up)
	bCopilotSeat = true;
	EyeSocketName = JumpSeatEyeSocket;
	ExitPointFallback = JumpSeatExitFallback;
	if (ExitPoint)
	{
		ExitPoint->SetRelativeLocation(ExitPointFallback);
	}
	SeatMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cockpit_JumpSeat")));

	// Docs/ShipLayout_Plan.md 19.5: the copilot seat's look limits
	SeatedLookYawLimitDeg = 110.0f;
	SeatedLookPitchMinDeg = -45.0f;
	SeatedLookPitchMaxDeg = 50.0f;

	if (UseZone)
	{
		UseZone->SetRelativeLocation(JumpSeatUseZoneCentre);
		UseZone->SetBoxExtent(JumpSeatUseZoneExtent);
	}

	PanMesh = JumpSeatMakePart(this, SeatMesh, TEXT("PanMesh"));
	PanMesh->SetRelativeLocation(JumpSeatPanHingeFallback);
	BeltLampMesh = JumpSeatMakePart(this, SeatMesh, TEXT("BeltLampMesh"));
	BeltLampMesh->SetRelativeLocation(JumpSeatLampFallback);
	BeltLampMesh->SetCastShadow(false);
	FastenMesh = JumpSeatMakePart(this, SeatMesh, TEXT("FastenMesh"));
	FastenMesh->SetRelativeLocation(JumpSeatFastenFallback);
	FastenMesh->SetCastShadow(false);

	PanMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cockpit_JumpSeat_Pan")));
	BeltLampOffAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cockpit_JumpSeat_Lamp_Off")));
	BeltLampOnAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cockpit_JumpSeat_Lamp_On")));
	FastenOffAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cockpit_JumpSeat_Fasten_Off")));
	FastenOnAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Cockpit_JumpSeat_Fasten_On")));

	// /Game/Audio is cooked (Config/DefaultGame.ini)
	static ConstructorHelpers::FObjectFinderOptional<USoundBase> BuckleFinder(JumpSeatBuckleSoundPath);
	static ConstructorHelpers::FObjectFinderOptional<USoundBase> ClunkFinder(JumpSeatClunkSoundPath);
	BuckleSound = BuckleFinder.Get();
	SitSound = ClunkFinder.Get();
	StandSound = ClunkFinder.Get();
}

void ACrewJumpSeat::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	PlaceJumpSeatParts();
	UpdateJumpSeatLook(0.0f, true);
}

void ACrewJumpSeat::BeginPlay()
{
	Super::BeginPlay();
	PlaceJumpSeatParts();
	// A late joiner finds the pan where it is, with no click
	UpdateJumpSeatLook(0.0f, true);
}

void ACrewJumpSeat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateJumpSeatLook(DeltaSeconds, false);
}

void ACrewJumpSeat::PlaceJumpSeatParts()
{
	using namespace TTMCrewJumpSeatLocal;

	TTMFlightDeckAssets::ApplyMesh(PanMesh, PanMeshAsset);
	JumpSeatAttach(PanMesh, SeatMesh, JumpSeatPanHingeSocket, JumpSeatPanHingeFallback);
	JumpSeatAttach(BeltLampMesh, SeatMesh, JumpSeatLampSocket, JumpSeatLampFallback);
	JumpSeatAttach(FastenMesh, SeatMesh, JumpSeatFastenSocket, JumpSeatFastenFallback);
}

void ACrewJumpSeat::UpdateJumpSeatLook(float DeltaSeconds, bool bSnap)
{
	const bool bOccupied = IsOccupied();

	// The pan: down while someone sits, folded up otherwise
	const float Target = bOccupied ? 0.0f : 1.0f;
	const float Before = PanFold01;
	PanFold01 = bSnap ? Target : FMath::FInterpConstantTo(PanFold01, Target, DeltaSeconds, 1.0f / FMath::Max(PanFlipSeconds, 0.01f));
	if (PanMesh && (bSnap || !bLookInitialised || !FMath::IsNearlyEqual(Before, PanFold01)))
	{
		PanMesh->SetRelativeRotation(FRotator(PanFoldedPitchDeg * PanFold01, 0.0f, 0.0f));
	}

	// The belt lamp and the buckle click (once per sit; never for the state a late joiner finds)
	if (bOccupied != bShownOccupied || !bLookInitialised)
	{
		if (!bSnap && bLookInitialised && bOccupied && BuckleSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, BuckleSound, GetActorLocation() + FVector(0.0f, 0.0f, 50.0f));
		}
		bShownOccupied = bOccupied;
		UStaticMesh* Lamp = TTMFlightDeckAssets::LoadMeshIfPresent(bOccupied ? BeltLampOnAsset : BeltLampOffAsset);
		if (BeltLampMesh)
		{
			if (Lamp && BeltLampMesh->GetStaticMesh() != Lamp)
			{
				BeltLampMesh->SetStaticMesh(Lamp);
			}
			BeltLampMesh->SetVisibility(Lamp != nullptr);
		}
	}

	// Should: the mini FASTEN sign follows the cabin seat belt sign (the console switch)
	const bool bFastenLit = UPassengerManifestComponent::IsSeatBeltSignLit(this);
	if (bFastenLit != bShownFastenLit || !bLookInitialised)
	{
		bShownFastenLit = bFastenLit;
		UStaticMesh* Sign = TTMFlightDeckAssets::LoadMeshIfPresent(bFastenLit ? FastenOnAsset : FastenOffAsset);
		if (FastenMesh)
		{
			if (Sign && FastenMesh->GetStaticMesh() != Sign)
			{
				FastenMesh->SetStaticMesh(Sign);
			}
			FastenMesh->SetVisibility(Sign != nullptr);
		}
	}
	bLookInitialised = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// IUseInteractable

FText ACrewJumpSeat::GetUsePrompt() const
{
	return LOCTEXT("PromptSit", "Pull down the jump seat and strap in");
}

FText ACrewJumpSeat::GetUsePromptFor(const APlayerController* User) const
{
	if (User && GetSeatedPawn() && GetSeatedPawn() == User->GetPawn())
	{
		return LOCTEXT("PromptLeave", "Unbuckle and get up");
	}
	return GetUsePrompt();
}

bool ACrewJumpSeat::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	// Getting up
	if (GetSeatedPawn() == Pawn)
	{
		return true;
	}
	// Crew only (a passenger is never a player's pawn; belt and braces)
	if (Cast<APassengerCharacter>(Pawn))
	{
		OutRefusal = LOCTEXT("RefusePassengerPawn", "[Ship] CREW ONLY. Passengers ride in the cabin seats.");
		return false;
	}
	if (GetSeatedPawn())
	{
		OutRefusal = FText::Format(LOCTEXT("RefuseTaken", "[Ship] {0} is strapped into that jump seat."),
			FText::FromString(TTMCrewJumpSeatLocal::JumpSeatPersonName(GetSeatedPawn())));
		return false;
	}
	if (FindSeatOccupiedBy(Pawn))
	{
		OutRefusal = LOCTEXT("RefuseSeated", "[Ship] Get up first ([Space]), then take the jump seat.");
		return false;
	}
	// A passenger led or carried here is not crew either
	if (const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		if (Manifest->FindLedBy(Pawn) || Manifest->FindCarriedBy(Pawn))
		{
			OutRefusal = LOCTEXT("RefuseLeading", "[Ship] CREW ONLY: passengers ride in the cabin seats. Let go of them first.");
			return false;
		}
	}
	// Stage 17 V2.6: a crewmate over the shoulder
	if (TTMCrewBody::GetCarriedCrew(Cast<ACharacter>(Pawn)))
	{
		OutRefusal = LOCTEXT("RefuseCarryingCrew", "[Ship] Set your crewmate down before you strap in.");
		return false;
	}
	if (const AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(Pawn))
	{
		if (Character->GetGrabber() && Character->GetGrabber()->IsHolding())
		{
			OutRefusal = LOCTEXT("RefuseHolding", "[Ship] Put down what you're holding before you strap in.");
			return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Any side

ACrewJumpSeat* ACrewJumpSeat::FindJumpSeatOccupiedBy(const APawn* Pawn)
{
	return Cast<ACrewJumpSeat>(FindSeatOccupiedBy(Pawn));
}

FText ACrewJumpSeat::GetNoControlsRefusal()
{
	return LOCTEXT("RefuseNoControls", "[Ship] You're strapped into the jump seat: nothing in reach. [Space] to get up.");
}

bool ACrewJumpSeat::BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const
{
	bOutHintAmber = false;
	const UShipNavComponent* Nav = UShipNavComponent::Get(PC);
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(PC);
	const int32 Hull = Damage ? FMath::RoundToInt(Damage->GetHullIntegrity01() * 100.0f) : 100;
	OutLines.Add(FString::Printf(TEXT("JUMP SEAT  |  belted in  |  hull %d%%%s"), Hull,
		Nav ? *FString::Printf(TEXT("  |  %s  |  %.0f m/s"), Nav->IsAutopilotOn() ? TEXT("AUTO ON") : TEXT("AUTO OFF"), Nav->GetSpeedMs()) : TEXT("")));
	const AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
	const FString UseKey = TTMPC ? TTMPC->GetUseKeyLabel().ToString() : FString(TEXT("E"));
	OutLines.Add(bShowKeys ? FString::Printf(TEXT("[Space] or [%s]: unbuckle and get up"), *UseKey) : FString(TEXT("[Space]: get up")));
	OutLines.Add(TEXT("Strapped in: bumps, rocks and the draft can't throw you. Nothing in reach: call out what you see."));
	return true;
}

#undef LOCTEXT_NAMESPACE
