// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/SeatBeltSignSwitch.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "SeatBeltSignSwitch"

namespace TTMSeatBeltSwitchLocal
{
	/** /Game/Audio is in DirectoriesToAlwaysCook. */
	const TCHAR* const SignSwitchFlipSoundPath = TEXT("/Game/Audio/SFX/SFX_ButtonPress.SFX_ButtonPress");

	/** Art kit (/Game/Art/FirstPlayable/Meshes is always cooked): the label plate and the repeater lens. */
	const TCHAR* const SignSwitchPlateMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Ctrl_SeatBeltPlate.SM_Ctrl_SeatBeltPlate");
	const TCHAR* const SignSwitchLensOffMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Ctrl_IndicatorLens_Off.SM_Ctrl_IndicatorLens_Off");
	const TCHAR* const SignSwitchLensOnMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Ctrl_IndicatorLens_On.SM_Ctrl_IndicatorLens_On");

	/** The plate's sockets (import report): the toggle sits at its centre, 0.6 cm out; the repeater lens beside it. */
	const FVector SignSwitchLensOffset(5.8f, -5.5f, 0.6f);

	/** The manifest may not exist yet at BeginPlay (game state components): retry this often (s). */
	constexpr float SignSwitchPollSeconds = 0.25f;
}

ASeatBeltSignSwitch::ASeatBeltSignSwitch()
{
	// The arm flips about its hinge like the gyro toggle (placeholder angle; match the kit's toggle on the Blueprint)
	MovingActiveRotation = FRotator(-40.0f, 0.0f, 0.0f);

	// The "SEAT BELTS" plate under the toggle (kit frame: +Z out of the panel; put Base / Moving Mesh 0.6 cm out)
	PlateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlateMesh"));
	PlateMesh->SetupAttachment(Root);
	PlateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlateMesh->SetCanEverAffectNavigation(false);
	ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PlateFinder(TTMSeatBeltSwitchLocal::SignSwitchPlateMeshPath);
	PlateMesh->SetStaticMesh(PlateFinder.Get());

	RepeaterLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RepeaterLamp"));
	RepeaterLamp->SetupAttachment(Root);
	RepeaterLamp->SetRelativeLocation(TTMSeatBeltSwitchLocal::SignSwitchLensOffset);
	RepeaterLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RepeaterLamp->SetCanEverAffectNavigation(false);
	ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LensOffFinder(TTMSeatBeltSwitchLocal::SignSwitchLensOffMeshPath);
	ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LensOnFinder(TTMSeatBeltSwitchLocal::SignSwitchLensOnMeshPath);
	RepeaterOffMesh = LensOffFinder.Get();
	RepeaterOnMesh = LensOnFinder.Get();
	RepeaterLamp->SetStaticMesh(RepeaterOnMesh);

	ConstructorHelpers::FObjectFinderOptional<USoundBase> FlipFinder(TTMSeatBeltSwitchLocal::SignSwitchFlipSoundPath);
	FlipSound = FlipFinder.Get();
}

void ASeatBeltSignSwitch::BeginPlay()
{
	Super::BeginPlay();
	PollSign();
	// Polled on every machine (cheap): the manifest's switch, and the sign itself for the repeater (it also changes with
	// the phase)
	GetWorldTimerManager().SetTimer(PollTimerHandle, this, &ASeatBeltSignSwitch::PollSign, TTMSeatBeltSwitchLocal::SignSwitchPollSeconds, true);
}

void ASeatBeltSignSwitch::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PollTimerHandle);
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		Manifest->OnManifestChanged.Remove(ManifestChangedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ASeatBeltSignSwitch::PollSign()
{
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (Manifest && !ManifestChangedHandle.IsValid())
	{
		ManifestChangedHandle = Manifest->OnManifestChanged.AddUObject(this, &ASeatBeltSignSwitch::HandleManifestChanged);
	}
	HandleManifestChanged();
}

void ASeatBeltSignSwitch::HandleManifestChanged()
{
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	const bool bOn = Manifest ? Manifest->IsSignSwitchOn() : true;
	if (bOn != bShownOn || !bShownSeen)
	{
		// The click on every machine when it flips (not on this machine's first look; MissionStart's reset to on clicks too)
		if (bShownSeen && FlipSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, FlipSound, GetActorLocation());
		}
		bShownOn = bOn;
		bShownSeen = true;
		RefreshMovingPart();
	}

	const bool bLit = UPassengerManifestComponent::IsSeatBeltSignLit(this);
	UStaticMesh* Wanted = bLit ? RepeaterOnMesh.Get() : RepeaterOffMesh.Get();
	if (RepeaterLamp && (bLit != bRepeaterLit || RepeaterLamp->GetStaticMesh() != Wanted))
	{
		bRepeaterLit = bLit;
		RepeaterLamp->SetStaticMesh(Wanted);
		RepeaterLamp->SetVisibility(Wanted != nullptr);
	}
}

bool ASeatBeltSignSwitch::IsMovingPartActive() const
{
	// Arm up (active pose) = ON
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	return Manifest ? Manifest->IsSignSwitchOn() : true;
}

FText ASeatBeltSignSwitch::GetUsePrompt() const
{
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	const bool bOn = Manifest ? Manifest->IsSignSwitchOn() : true;
	return bOn ? LOCTEXT("PromptOff", "Seat belt sign off") : LOCTEXT("PromptOn", "Seat belt sign on");
}

bool ASeatBeltSignSwitch::CanUse(const APlayerController* User) const
{
	return UPassengerManifestComponent::Get(this) != nullptr;
}

void ASeatBeltSignSwitch::OnUseCompleted(APlayerController* User)
{
	if (!IsServer())
	{
		return;
	}
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		Manifest->SetSignSwitch(!Manifest->IsSignSwitchOn(), User);
	}
}

#undef LOCTEXT_NAMESPACE
