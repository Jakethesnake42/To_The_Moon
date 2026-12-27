// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/ShipPASubsystem.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace TTMShipPALocal
{
	/** Switch-on S2: the radio squelch's level (under the PA chime's 0.7). */
	constexpr float ShipPARadioCrackleVolume = 0.5f;
}

UShipPASubsystem* UShipPASubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UShipPASubsystem>() : nullptr;
}

bool UShipPASubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

double UShipPASubsystem::GetNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
}

void UShipPASubsystem::Announce(const FText& Speaker, const FText& Line, USoundBase* Chime, float Seconds)
{
	const double Now = GetNow();
	const FString Text = FString::Printf(TEXT("%s: %s"), *Speaker.ToString(), *Line.ToString());
	if (Text == CurrentText && Now - ShownAt < DedupSeconds)
	{
		return;
	}

	CurrentText = Text;
	ShownAt = Now;
	ShownUntil = Now + FMath::Max(Seconds, 1.0f);

	UWorld* World = GetWorld();
	if (Chime && World && World->GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySound2D(World, Chime);
	}

	// Switch-on S2: over the suit radio outside: a squelch now and one as the line ends (a newer line takes the end over)
	if (World)
	{
		World->GetTimerManager().ClearTimer(RadioEndTimer);
		if (IsLocalPlayerOnRadio())
		{
			PlayRadioCrackle();
			World->GetTimerManager().SetTimer(RadioEndTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (IsLocalPlayerOnRadio())
				{
					PlayRadioCrackle();
				}
			}), FMath::Max(Seconds, 1.0f), false);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[PA] %s"), *Text);
}

bool UShipPASubsystem::IsLocalPlayerOnRadio() const
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !GEngine)
	{
		return false;
	}
	const APlayerController* LocalPC = GEngine->GetFirstLocalPlayerController(World);
	const APawn* Pawn = LocalPC ? LocalPC->GetPawn() : nullptr;
	const UEvaSuitComponent* Suit = Pawn ? UEvaSuitComponent::Get(Pawn) : nullptr;
	const UOutsideStateComponent* Outside = Pawn ? UOutsideStateComponent::Get(Pawn) : nullptr;
	return Suit && Suit->IsSuited() && Outside && Outside->IsOutside();
}

void UShipPASubsystem::PlayRadioCrackle()
{
	static const TCHAR* const ShipPARadioVariants[] = { TEXT("SFX_RadioCrackle_01"), TEXT("SFX_RadioCrackle_02"), TEXT("SFX_RadioCrackle_03") };
	if (USoundBase* Crackle = TTMEva::LoadEvaSfx(ShipPARadioVariants[FMath::RandRange(0, 2)], TEXT("SFX_RadioCrackle_01")))
	{
		UGameplayStatics::PlaySound2D(this, Crackle, TTMShipPALocal::ShipPARadioCrackleVolume);
	}
}

bool UShipPASubsystem::GetCurrentLine(FString& OutText, float& OutAlpha) const
{
	const double Now = GetNow();
	if (CurrentText.IsEmpty() || Now >= ShownUntil)
	{
		return false;
	}
	OutText = CurrentText;
	OutAlpha = static_cast<float>(FMath::Clamp((ShownUntil - Now) / 0.5, 0.0, 1.0));
	return true;
}
