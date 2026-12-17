// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonHUD.h"
#include "Mission/MissionDirectorComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Refuel/RefuelComponent.h"
#include "Payout/PayoutComponent.h"
#include "Cargo/UseInteractable.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/PilotSeat.h"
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
	TArray<FString> Lost;
	TArray<FString> Damaged;
	for (const FCargoManifestEntry& Entry : Manifest.Entries)
	{
		// Condition replicates on each crate's cargo item (stage 4b)
		const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (Item && Item->IsDamaged() && !Entry.bLost && !Entry.bForfeited)
		{
			Damaged.Add(Entry.ManifestId.ToString());
		}

		if (!Entry.bAboard)
		{
			NotAboard.Add(UCargoManifestComponent::GetEntryLabel(Entry));
		}
		else if (Entry.bLost)
		{
			Lost.Add(Entry.ManifestId.ToString());
		}
	}

	FString Line = FString::Printf(TEXT("Manifest %s%d/%d aboard"),
		Manifest.bClosed ? TEXT("(closed) ") : TEXT(""), Manifest.CountAboard(), Manifest.Entries.Num());

	if (NotAboard.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | %s: %s"), Manifest.bClosed ? TEXT("Forfeit") : TEXT("Left"), *FString::Join(NotAboard, TEXT(", ")));
	}
	else if (Lost.Num() == 0)
	{
		Line += TEXT(" | All aboard");
	}

	// Gone in flight (overboard, or left on the dock at lift-off)
	if (Lost.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | Lost: %s"), *FString::Join(Lost, TEXT(", ")));
	}

	// Dented on the way (stage 4b)
	if (Damaged.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | Damaged: %s"), *FString::Join(Damaged, TEXT(", ")));
	}

	return Line;
}

void AToTheMoonHUD::DrawHUD()
{
	Super::DrawHUD();

	if (Canvas && GEngine)
	{
		DrawUsePrompt();

		// The latest notice for this player ([Ship] refusals, shuttled aboard, ...), amber, under the prompt for 4 s
		const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayerController());
		FString Notice;
		if (PC && PC->GetRecentNotice(Notice))
		{
			UFont* NoticeFont = GEngine->GetMediumFont();
			float NoticeWidth = 0.0f;
			float NoticeHeight = 0.0f;
			GetTextSize(Notice, NoticeWidth, NoticeHeight, NoticeFont);
			const float NoticeX = Canvas->ClipX * 0.5f - NoticeWidth * 0.5f;
			const float NoticeY = Canvas->ClipY * 0.5f + 72.0f;
			DrawText(Notice, FLinearColor::Black, NoticeX + 1.0f, NoticeY + 1.0f, NoticeFont);
			DrawText(Notice, FLinearColor(1.0f, 0.75f, 0.3f), NoticeX, NoticeY, NoticeFont);
		}

		// Seated pilot (F1): status, keys and a hint, centred at the bottom of the screen (ships in Shipping)
		TArray<FString> PilotLines;
		bool bPilotHintAmber = false;
		if (PC && APilotSeat::BuildPilotPanelLines(PC, PilotLines, bPilotHintAmber))
		{
			UFont* PilotFont = GEngine->GetMediumFont();
			const float LineStep = 22.0f;
			float PilotY = Canvas->ClipY - 32.0f - LineStep * PilotLines.Num();
			for (int32 Index = 0; Index < PilotLines.Num(); ++Index)
			{
				const FString& PilotLine = PilotLines[Index];
				float LineWidth = 0.0f;
				float LineHeight = 0.0f;
				GetTextSize(PilotLine, LineWidth, LineHeight, PilotFont);
				const float LineX = Canvas->ClipX * 0.5f - LineWidth * 0.5f;
				const bool bAmber = bPilotHintAmber && Index == PilotLines.Num() - 1;
				const FLinearColor Color = bAmber ? FLinearColor(1.0f, 0.55f, 0.1f) : (Index == 0 ? FLinearColor(0.3f, 1.0f, 0.4f) : FLinearColor::White);
				DrawText(PilotLine, FLinearColor::Black, LineX + 1.0f, PilotY + 1.0f, PilotFont);
				DrawText(PilotLine, Color, LineX, PilotY, PilotFont);
				PilotY += LineStep;
			}
		}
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

	// Checklist line during Pre-flight Checks and Launch (signatures only, never truth); results line after Launch
	float NextY = Y + (ManifestLine.IsEmpty() ? 24.0f : 48.0f);

	// Passenger line (stage 7): boarding, closed (amber when someone was left behind or luggage lost), then the cabin
	bool bPassengersAmber = false;
	const FString PassengerLine = UPassengerManifestComponent::BuildPassengerLine(this, bPassengersAmber);
	if (!PassengerLine.IsEmpty())
	{
		DrawText(PassengerLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(PassengerLine, bPassengersAmber ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;

		// Moods (stage 12): "Moods: Ploom Happy 84 | Vandersnoot Upset 31 (wants: Drink)"
		const FString MoodLine = UPassengerManifestComponent::BuildMoodLine(this);
		if (!MoodLine.IsEmpty())
		{
			DrawText(MoodLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(MoodLine, FLinearColor::White, X, NextY, Font);
			NextY += 24.0f;
		}
	}
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	if (Phase == EMissionPhase::PreflightChecks || Phase == EMissionPhase::Launch)
	{
		const FString ChecklistLine = UPreflightChecklistComponent::BuildChecklistLine(this);
		if (!ChecklistLine.IsEmpty())
		{
			const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
			const bool bAllSigned = Checklist && Checklist->AreAllSigned();
			DrawText(ChecklistLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(ChecklistLine, bAllSigned ? FLinearColor(0.3f, 1.0f, 0.4f) : FLinearColor::White, X, NextY, Font);
			NextY += 24.0f;
		}

		// "Launch T+4 s of 12 s" while the shake runs
		const FString LaunchLine = ULaunchSequenceComponent::BuildLaunchLine(this);
		if (!LaunchLine.IsEmpty())
		{
			DrawText(LaunchLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(LaunchLine, FLinearColor(1.0f, 0.55f, 0.1f), X, NextY, Font);
			NextY += 24.0f;
		}
	}
	else if (static_cast<uint8>(Phase) > static_cast<uint8>(EMissionPhase::Launch))
	{
		const FString ResultsLine = UPreflightChecklistComponent::BuildResultsLine(this);
		if (!ResultsLine.IsEmpty())
		{
			DrawText(ResultsLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(ResultsLine, FLinearColor::White, X, NextY, Font);
			NextY += 24.0f;
		}
	}

	// "Arriving at Gibby's Orbital Depot in 0:31" / "Docking T+3 s of 12 s" (amber) / "Docked at ..." (stage 4a)
	const FString ArrivalLine = UArrivalSequenceComponent::BuildArrivalLine(this);
	if (!ArrivalLine.IsEmpty())
	{
		const UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
		const bool bDocking = Arrival && Arrival->GetNetState().bDocking;
		DrawText(ArrivalLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(ArrivalLine, bDocking ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Nav Flight AUTO on schedule | pilot: none | 120 m/s ..." in flight (F1; amber when drifting or in the lane wall)
	FLinearColor NavColor = FLinearColor::White;
	const FString NavLine = UShipNavComponent::BuildNavLine(this, NavColor);
	if (!NavLine.IsEmpty())
	{
		DrawText(NavLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(NavLine, NavColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Hull 87% | Nose dent | CabinPort open hole +FIRE | bill frozen: 725 | TOWED" while anything is damaged (F3; red
	// with a fire or TOWED, amber with a hole)
	FLinearColor DamageColor = FLinearColor::White;
	const FString DamageLine = UShipDamageComponent::BuildDamageLine(this, DamageColor);
	if (!DamageLine.IsEmpty())
	{
		DrawText(DamageLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(DamageLine, DamageColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Delivery 2/3 on the pad | Aboard: C-02 | Damaged: C-03" during Cargo Unload (green when all on the pad), then
	// "Receipt: delivered 3/3 (...)" until MissionStart (stage 4c)
	bool bDeliveryComplete = false;
	const FString DeliveryLine = UCargoDeliveryComponent::BuildDeliveryLine(this, bDeliveryComplete);
	if (!DeliveryLine.IsEmpty())
	{
		DrawText(DeliveryLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(DeliveryLine, bDeliveryComplete ? FLinearColor(0.3f, 1.0f, 0.4f) : FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;
	}
	const FString ReceiptLine = UCargoDeliveryComponent::BuildReceiptLine(this);
	if (!ReceiptLine.IsEmpty())
	{
		DrawText(ReceiptLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(ReceiptLine, FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Refuel | Tank 62% (+40 L/s) | Pump HELD | ..." while the refuel is open (stage 5); the component picks the colour
	FLinearColor RefuelColor = FLinearColor::White;
	const FString RefuelLine = URefuelComponent::BuildRefuelLine(this, RefuelColor);
	if (!RefuelLine.IsEmpty())
	{
		DrawText(RefuelLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(RefuelLine, RefuelColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Payout: pay 3,100 | fees 750 | NET 2,350 | EXEMPLARY" during Payout and Complete (stage 6; the results screen's fallback)
	FLinearColor PayoutColor = FLinearColor::White;
	const FString PayoutLine = UPayoutComponent::BuildPayoutLine(this, PayoutColor);
	if (!PayoutLine.IsEmpty())
	{
		DrawText(PayoutLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(PayoutLine, PayoutColor, X, NextY, Font);
		NextY += 24.0f;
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
	if (Progress >= 0.0f && Usable->IsContinuousHold())
	{
		// Continuous hold (pump handle, bracing): no bar, it lasts as long as the button is down
		Prompt = FString::Printf(TEXT("%s  (holding)"), *Usable->GetUsePromptFor(PC).ToString());
	}
	else if (Progress >= 0.0f)
	{
		Prompt = FString::Printf(TEXT("%s  %d%%"), *Usable->GetUsePromptFor(PC).ToString(), FMath::FloorToInt(FMath::Clamp(Progress, 0.0f, 1.0f) * 100.0f));
	}
	else
	{
		Prompt = FString::Printf(TEXT("[%s] %s%s"), *PC->GetUseKeyLabel().ToString(), *Usable->GetUsePromptFor(PC).ToString(), (Usable->IsContinuousHold() || Usable->GetUseHoldSecondsFor(PC) > 0.0f) ? TEXT(" (hold)") : TEXT(""));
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
