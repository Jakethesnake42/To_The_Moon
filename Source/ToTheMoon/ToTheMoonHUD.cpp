// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonHUD.h"
#include "Mission/MissionDirectorComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Cargo/UseInteractable.h"
#include "ToTheMoonPlayerController.h"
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

FString AToTheMoonHUD::BuildManifestLine(const UObject* WorldContextObject)
{
	const UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(WorldContextObject);
	if (!ManifestComponent)
	{
		return FString();
	}

	const FCargoManifestState& Manifest = ManifestComponent->GetManifest();
	if (Manifest.Entries.Num() == 0)
	{
		return FString();
	}

	TArray<FString> NotAboard;
	for (const FCargoManifestEntry& Entry : Manifest.Entries)
	{
		if (!Entry.bAboard)
		{
			NotAboard.Add(UCargoManifestComponent::GetEntryLabel(Entry));
		}
	}

	FString Line = FString::Printf(TEXT("Manifest %s%d/%d aboard"),
		Manifest.bClosed ? TEXT("(closed) ") : TEXT(""), Manifest.CountAboard(), Manifest.Entries.Num());

	if (NotAboard.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | %s: %s"), Manifest.bClosed ? TEXT("Forfeit") : TEXT("Left"), *FString::Join(NotAboard, TEXT(", ")));
	}
	else
	{
		Line += TEXT(" | All aboard");
	}

	return Line;
}

void AToTheMoonHUD::DrawHUD()
{
	Super::DrawHUD();

	if (Canvas && GEngine)
	{
		DrawUsePrompt();
	}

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

	// Manifest line under it (amber while crates are forfeited)
	const FString ManifestLine = BuildManifestLine(this);
	if (!ManifestLine.IsEmpty())
	{
		const UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(this);
		const bool bClosedShort = ManifestComponent && ManifestComponent->GetManifest().bClosed
			&& ManifestComponent->GetManifest().CountAboard() < ManifestComponent->GetManifest().Entries.Num();

		const float ManifestY = Y + 24.0f;
		DrawText(ManifestLine, FLinearColor::Black, X + 1.0f, ManifestY + 1.0f, Font);
		DrawText(ManifestLine, bClosedShort ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, ManifestY, Font);
	}
#endif
}

void AToTheMoonHUD::DrawUsePrompt()
{
	const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayerController());
	const AActor* Target = PC ? PC->GetUseFocusActor() : nullptr;
	const IUseInteractable* Usable = Cast<IUseInteractable>(Target);
	if (!Usable || !Usable->CanUse(PC))
	{
		// Nothing to use, or not usable right now (e.g. the Ready button outside Boarding): no prompt
		return;
	}

	FString Prompt;
	const float Progress = PC->GetLocalUseProgress();
	if (Progress >= 0.0f)
	{
		Prompt = FString::Printf(TEXT("%s  %d%%"), *Usable->GetUsePrompt().ToString(), FMath::FloorToInt(FMath::Clamp(Progress, 0.0f, 1.0f) * 100.0f));
	}
	else
	{
		Prompt = FString::Printf(TEXT("[%s] %s%s"), *PC->GetUseKeyLabel().ToString(), *Usable->GetUsePrompt().ToString(), Usable->GetUseHoldSeconds() > 0.0f ? TEXT(" (hold)") : TEXT(""));
	}

	UFont* Font = GEngine->GetMediumFont();
	float TextWidth = 0.0f;
	float TextHeight = 0.0f;
	GetTextSize(Prompt, TextWidth, TextHeight, Font);

	// Just below the screen centre
	const float X = Canvas->ClipX * 0.5f - TextWidth * 0.5f;
	const float Y = Canvas->ClipY * 0.5f + 40.0f;
	DrawText(Prompt, FLinearColor::Black, X + 1.0f, Y + 1.0f, Font);
	DrawText(Prompt, Progress >= 0.0f ? FLinearColor(0.3f, 1.0f, 0.4f) : FLinearColor::White, X, Y, Font);
}
