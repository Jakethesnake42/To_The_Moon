// Copyright Epic Games, Inc. All Rights Reserved.


#include "ToTheMoonPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "ToTheMoonCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "ToTheMoon.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonHUD.h"
#include "Mission/MissionDirectorComponent.h"
#include "Engine/Console.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

AToTheMoonPlayerController::AToTheMoonPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AToTheMoonCameraManager::StaticClass();
}

void AToTheMoonPlayerController::BeginPlay()
{
	Super::BeginPlay();

	
	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogToTheMoon, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AToTheMoonPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}

bool AToTheMoonPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

// ---------------------------------------------------------------------------------------------------------------
// Mission debug commands. The exec side runs on the typing player's machine; the Server RPCs run on the server.

namespace TTMMissionCmdHelpers
{
	/** Case-insensitive match of a typed name against an enum's value names (e.g. "cargounload"). */
	template <typename TEnum>
	bool ParseMissionEnumName(const FString& InName, TEnum& OutValue)
	{
		const UEnum* Enum = StaticEnum<TEnum>();
		const FString Trimmed = InName.TrimStartAndEnd();
		if (!Enum || Trimmed.IsEmpty())
		{
			return false;
		}

		// NumEnums() includes the hidden _MAX entry
		for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
		{
			if (Enum->GetNameStringByIndex(Index).Equals(Trimmed, ESearchCase::IgnoreCase))
			{
				OutValue = static_cast<TEnum>(Enum->GetValueByIndex(Index));
				return true;
			}
		}
		return false;
	}

	template <typename TEnum>
	FString ListMissionEnumNames()
	{
		const UEnum* Enum = StaticEnum<TEnum>();
		TArray<FString> Names;
		for (int32 Index = 0; Enum && Index < Enum->NumEnums() - 1; ++Index)
		{
			Names.Add(Enum->GetNameStringByIndex(Index));
		}
		return FString::Join(Names, TEXT(", "));
	}

	/** Server: tells the player who typed a mission command why it was rejected (prints in their console via the ClientMessage RPC). */
	void ReplyMissionRejected(APlayerController* Requester, const FString& Message)
	{
		UE_LOG(LogMission, Warning, TEXT("%s (requested by %s)"), *Message, *GetNameSafe(Requester ? Requester->PlayerState : nullptr));
		if (Requester)
		{
			Requester->ClientMessage(FString::Printf(TEXT("[Mission] %s"), *Message));
		}
	}
}

void AToTheMoonPlayerController::MissionStart(const FString& RunTypeName)
{
#if !UE_BUILD_SHIPPING
	EMissionRunType RunType = EMissionRunType::Cargo;
	if (!RunTypeName.TrimStartAndEnd().IsEmpty() && !TTMMissionCmdHelpers::ParseMissionEnumName(RunTypeName, RunType))
	{
		PrintMissionDebug(FString::Printf(TEXT("MissionStart: unknown run type '%s'. Use one of: %s"),
			*RunTypeName, *TTMMissionCmdHelpers::ListMissionEnumNames<EMissionRunType>()));
		return;
	}
	ServerMissionStart(RunType);
#endif
}

void AToTheMoonPlayerController::MissionNext()
{
#if !UE_BUILD_SHIPPING
	ServerMissionNext();
#endif
}

void AToTheMoonPlayerController::MissionJump(const FString& PhaseName)
{
#if !UE_BUILD_SHIPPING
	EMissionPhase Phase = EMissionPhase::None;
	if (!TTMMissionCmdHelpers::ParseMissionEnumName(PhaseName, Phase) || Phase == EMissionPhase::None)
	{
		PrintMissionDebug(FString::Printf(TEXT("MissionJump: unknown phase '%s'. Use one of: %s"),
			*PhaseName, *TTMMissionCmdHelpers::ListMissionEnumNames<EMissionPhase>()));
		return;
	}
	ServerMissionJump(Phase);
#endif
}

void AToTheMoonPlayerController::MissionExpire()
{
#if !UE_BUILD_SHIPPING
	ServerMissionExpire();
#endif
}

void AToTheMoonPlayerController::MissionStatus()
{
#if !UE_BUILD_SHIPPING
	PrintMissionDebug(AToTheMoonHUD::BuildMissionLine(this));

	if (const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
		TArray<FString> PhaseNames;
		for (const FMissionPhaseEntry& Entry : Phases)
		{
			PhaseNames.Add(Entry.TimerSeconds > 0.0f
				? FString::Printf(TEXT("%s (%.0fs, fee %d)"), *UMissionDirectorComponent::GetPhaseDisplayName(Entry.Phase).ToString(), Entry.TimerSeconds, Entry.LateFee)
				: UMissionDirectorComponent::GetPhaseDisplayName(Entry.Phase).ToString());
		}
		if (PhaseNames.Num() > 0)
		{
			PrintMissionDebug(FString::Printf(TEXT("  Phases: %s"), *FString::Join(PhaseNames, TEXT(" > "))));
		}

		for (const FMissionFeeEntry& Fee : Director->GetFeeLedger())
		{
			PrintMissionDebug(FString::Printf(TEXT("  Fee: %d  %s"), Fee.Amount, *Fee.Reason.ToString()));
		}
	}
#endif
}

void AToTheMoonPlayerController::MissionHUD()
{
	if (AToTheMoonHUD* MissionHUDActor = Cast<AToTheMoonHUD>(GetHUD()))
	{
		MissionHUDActor->ToggleMissionLine();
		PrintMissionDebug(MissionHUDActor->IsMissionLineVisible() ? TEXT("Mission HUD line on.") : TEXT("Mission HUD line off."));
	}
	else
	{
		PrintMissionDebug(TEXT("MissionHUD: the HUD is not AToTheMoonHUD (check the game mode Blueprint's HUD Class)."));
	}
}

void AToTheMoonPlayerController::ServerMissionStart_Implementation(EMissionRunType RunType)
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionStart %s requested by %s."),
		*UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString(), *GetNameSafe(PlayerState));

	if (!StaticEnum<EMissionRunType>()->IsValidEnumValue(static_cast<int64>(RunType)))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionStart rejected: unknown run type."));
		return;
	}

	AToTheMoonGameMode* GameMode = GetWorld()->GetAuthGameMode<AToTheMoonGameMode>();
	if (!GameMode)
	{
		UE_LOG(LogMission, Error, TEXT("MissionStart: the game mode is not AToTheMoonGameMode."));
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionStart rejected: the game mode is not AToTheMoonGameMode."));
		return;
	}

	if (!GameMode->StartMission(RunType))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionStart rejected: no mission director (see the server log)."));
	}
#endif
}

void AToTheMoonPlayerController::ServerMissionNext_Implementation()
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionNext requested by %s."), *GetNameSafe(PlayerState));

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionNext rejected: no mission director."));
		return;
	}

	if (!Director->IsMissionActive())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionNext rejected: no mission in progress (try MissionStart Cargo)."));
		return;
	}

	if (!Director->AdvancePhase())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionNext rejected (see the server log)."));
	}
#endif
}

void AToTheMoonPlayerController::ServerMissionJump_Implementation(EMissionPhase Phase)
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionJump %s requested by %s."),
		*UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString(), *GetNameSafe(PlayerState));

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected: no mission director."));
		return;
	}

	if (Phase == EMissionPhase::None || !StaticEnum<EMissionPhase>()->IsValidEnumValue(static_cast<int64>(Phase)))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionJump rejected: unknown phase. Use one of: %s"),
			*TTMMissionCmdHelpers::ListMissionEnumNames<EMissionPhase>()));
		return;
	}

	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	if (Phases.Num() == 0)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected: no mission has been started (try MissionStart Cargo)."));
		return;
	}

	if (Director->GetCurrentPhase() == EMissionPhase::Complete)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected: the mission is complete, use MissionStart for a new one."));
		return;
	}

	if (Phase != EMissionPhase::Complete && !Phases.ContainsByPredicate([Phase](const FMissionPhaseEntry& Entry) { return Entry.Phase == Phase; }))
	{
		TArray<FString> PhaseNames;
		for (const FMissionPhaseEntry& Entry : Phases)
		{
			PhaseNames.Add(StaticEnum<EMissionPhase>()->GetNameStringByValue(static_cast<int64>(Entry.Phase)));
		}
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionJump rejected: %s is not part of this %s run. This run has: %s"),
			*StaticEnum<EMissionPhase>()->GetNameStringByValue(static_cast<int64>(Phase)),
			*UMissionDirectorComponent::GetRunTypeDisplayName(Director->GetPhaseState().RunType).ToString(),
			*FString::Join(PhaseNames, TEXT(", "))));
		return;
	}

	if (!Director->JumpToPhase(Phase))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected (see the server log)."));
	}
#endif
}

void AToTheMoonPlayerController::ServerMissionExpire_Implementation()
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionExpire requested by %s."), *GetNameSafe(PlayerState));

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionExpire rejected: no mission director."));
		return;
	}

	const FString PhaseName = UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString();
	if (!Director->IsMissionActive())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionExpire rejected: no mission in progress (try MissionStart Cargo)."));
		return;
	}

	if (!Director->IsCurrentPhaseTimed())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionExpire rejected: %s is untimed."), *PhaseName));
		return;
	}

	if (Director->GetPhaseState().bTimerExpired)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionExpire rejected: the %s timer already ran out (no second fee)."), *PhaseName));
		return;
	}

	if (!Director->ForceExpireTimer())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionExpire rejected (see the server log)."));
	}
#endif
}

void AToTheMoonPlayerController::PrintMissionDebug(const FString& Line)
{
	const TCHAR* Side = GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server");
	UE_LOG(LogMission, Display, TEXT("[%s %s] %s"), Side, *GetNameSafe(PlayerState), *Line);

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (LocalPlayer && LocalPlayer->ViewportClient && LocalPlayer->ViewportClient->ViewportConsole)
	{
		LocalPlayer->ViewportClient->ViewportConsole->OutputText(Line);
	}
}
