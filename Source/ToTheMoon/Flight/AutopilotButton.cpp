// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/AutopilotButton.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AutopilotButton"

namespace TTMAutoButtonLocal
{
	/** /Game/Audio is in DirectoriesToAlwaysCook. */
	const TCHAR* const AutoButtonClickSoundPath = TEXT("/Game/Audio/SFX/SFX_ButtonPress.SFX_ButtonPress");

	/** The nav state lives on the game state (late on clients) and AUTO is read from its smoothed state: poll this often (s). */
	constexpr float AutoButtonPollSeconds = 0.1f;
}

AAutopilotButton::AAutopilotButton()
{
	// The brief's Use box: 13 x 13 x 5 over the cap (panel frame, +Z out)
	UseZone->SetBoxExtent(FVector(7.0f, 7.0f, 3.5f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 3.5f));

	// Controls on the console's slope: the console's own collision sits under them
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MovingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BaseMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_AutoBase")));
	CapOffMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_AutoCap_Off")));
	CapOnMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_AutoCap_On")));

	ConstructorHelpers::FObjectFinderOptional<USoundBase> ClickFinder(TTMAutoButtonLocal::AutoButtonClickSoundPath);
	ClickSound = ClickFinder.Get();
}

void AAutopilotButton::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
}

void AAutopilotButton::ApplyMeshes()
{
	TTMFlightDeckAssets::ApplyMesh(BaseMesh, BaseMeshAsset);
	LoadedCapOff = TTMFlightDeckAssets::LoadMeshIfPresent(CapOffMeshAsset);
	LoadedCapOn = TTMFlightDeckAssets::LoadMeshIfPresent(CapOnMeshAsset);

	// Off cap in the editor (AUTO starts on at MissionStart, but the default look is "a button")
	if (MovingMesh && !MovingMesh->GetStaticMesh() && LoadedCapOff)
	{
		MovingMesh->SetStaticMesh(LoadedCapOff);
	}
}

void AAutopilotButton::BeginPlay()
{
	ApplyMeshes();
	Super::BeginPlay();

	// The base put the cap at its placed spot: that is the rest pose
	if (MovingMesh)
	{
		CapRestLocation = MovingMesh->GetRelativeLocation();
		bCapRestRecorded = true;
	}

	PollAutopilot();
	GetWorldTimerManager().SetTimer(PollTimerHandle, this, &AAutopilotButton::PollAutopilot, TTMAutoButtonLocal::AutoButtonPollSeconds, true);
}

void AAutopilotButton::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PollTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AAutopilotButton::PollAutopilot()
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const bool bOn = Nav ? Nav->IsAutopilotOn() : true;
	if (bOn != bShownAuto || !bShownSeen)
	{
		// The click on every machine when it changes (not on this machine's first look)
		if (bShownSeen && ClickSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetActorLocation());
		}
		bShownAuto = bOn;
		bShownSeen = true;
		ApplyCap();
	}
}

void AAutopilotButton::OnPressedChanged()
{
	ApplyCap();
}

void AAutopilotButton::ApplyCap()
{
	if (!MovingMesh)
	{
		return;
	}

	// Lit and latched while on (three reads: hue, value, sunk); a press dips further
	UStaticMesh* Wanted = bShownAuto ? LoadedCapOn.Get() : LoadedCapOff.Get();
	if (Wanted && MovingMesh->GetStaticMesh() != Wanted)
	{
		MovingMesh->SetStaticMesh(Wanted);
	}

	if (bCapRestRecorded)
	{
		const float Depth = IsPressed() ? PressDepthCm : (bShownAuto ? LatchDepthCm : 0.0f);
		MovingMesh->SetRelativeLocation(CapRestLocation - FVector(0.0f, 0.0f, Depth));
	}
}

FText AAutopilotButton::GetUsePrompt() const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return LOCTEXT("PromptNoNav", "AUTO");
	}
	if (!Nav->IsAutopilotOn())
	{
		return LOCTEXT("PromptOn", "AUTO on");
	}
	return Nav->CanToggleAutopilot() ? LOCTEXT("PromptOff", "AUTO off") : LOCTEXT("PromptLocked", "AUTO (locked on)");
}

bool AAutopilotButton::CanUse(const APlayerController* User) const
{
	return UShipNavComponent::Get(this) != nullptr;
}

bool AAutopilotButton::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return false;
	}
	if (Nav->IsAutopilotOn() && !Nav->CanToggleAutopilot())
	{
		// AUTO only goes off in flight (the nav state owns the rule and the line)
		OutRefusal = Nav->GetAutopilotLockedMessage();
		return false;
	}
	return true;
}

void AAutopilotButton::OnUseCompleted(APlayerController* User)
{
	if (!IsServer())
	{
		return;
	}
	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return;
	}

	// The server's own AUTO state decides the direction (not the smoothed one: two quick presses both toggle)
	bool bNowOn = true;
	if (!Nav->ToggleAutopilot(User, bNowOn))
	{
		TellUser(User, Nav->GetAutopilotLockedMessage());
		return;
	}
	UE_LOG(LogShipNav, Log, TEXT("[Deck] AUTO button: %s by %s."), bNowOn ? TEXT("on") : TEXT("off"), *GetNameSafe(User ? User->PlayerState.Get() : nullptr));

	// The host sees the change at once
	PollAutopilot();
}

#undef LOCTEXT_NAMESPACE
