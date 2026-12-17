// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/ShipPASubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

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
	UE_LOG(LogTemp, Log, TEXT("[PA] %s"), *Text);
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
