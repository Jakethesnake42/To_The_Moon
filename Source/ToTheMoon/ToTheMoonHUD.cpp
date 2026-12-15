// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonHUD.h"
#include "Mission/MissionDirectorComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

namespace TTMMissionHUDHelpers
{
	FString FormatMissionClock(float Seconds)
	{
		const int32 TotalSeconds = FMath::Max(0, FMath::FloorToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), TotalSeconds / 60, TotalSeconds % 60);
	}
}

FString AToTheMoonHUD::BuildMissionLine(const UObject* WorldContextObject)
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Director)
	{
		return TEXT("Mission: no director (game state is not AToTheMoonGameState)");
	}

	const FMissionPhaseState& State = Director->GetPhaseState();
	const FString PhaseName = UMissionDirectorComponent::GetPhaseDisplayName(State.Phase).ToString();
	const FString FeeText = FString::Printf(TEXT("Fees: %d"), Director->GetTotalFees());

	if (State.Phase == EMissionPhase::None)
	{
		return TEXT("Mission: none (MissionStart Cargo)");
	}

	const FString RunName = UMissionDirectorComponent::GetRunTypeDisplayName(State.RunType).ToString();

	if (!Director->IsMissionActive())
	{
		return FString::Printf(TEXT("%s run | %s | %s"), *RunName, *PhaseName, *FeeText);
	}

	FString TimeText;
	if (!Director->IsCurrentPhaseTimed())
	{
		TimeText = TEXT("untimed");
	}
	else if (State.bTimerExpired)
	{
		// Soft timer: the phase carries on, the fee has already been charged
		TimeText = FString::Printf(TEXT("OVERTIME +%s (late)"), *TTMMissionHUDHelpers::FormatMissionClock(-Director->GetTimeLeftSeconds()));
	}
	else
	{
		// Clamp at 0:00 until the server says the timer ran out (client clock is only approximately in sync)
		TimeText = FString::Printf(TEXT("%s left"), *TTMMissionHUDHelpers::FormatMissionClock(Director->GetTimeLeftSeconds()));
	}

	return FString::Printf(TEXT("%s run | Phase %d/%d: %s | %s | %s"),
		*RunName, State.PhaseIndex + 1, Director->GetActivePhases().Num(), *PhaseName, *TimeText, *FeeText);
}

void AToTheMoonHUD::DrawHUD()
{
	Super::DrawHUD();

#if !UE_BUILD_SHIPPING
	// Debug mission line: compiled out of Shipping builds
	if (!bShowMissionLine || !Canvas || !GEngine)
	{
		return;
	}

	const FString Line = BuildMissionLine(this);

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const bool bLate = Director && Director->IsMissionActive() && Director->GetPhaseState().bTimerExpired;

	UFont* Font = GEngine->GetMediumFont();
	const float X = 24.0f;
	const float Y = 24.0f;

	// Drop shadow, then the line (amber when the phase is running late)
	DrawText(Line, FLinearColor::Black, X + 1.0f, Y + 1.0f, Font);
	DrawText(Line, bLate ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, Y, Font);
#endif
}
