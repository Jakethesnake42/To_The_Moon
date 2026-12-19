// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaDebug.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaJobComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitColours.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaSuitLocker.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/OutsideStateComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "ToTheMoonPlayerState.h"

#if !UE_BUILD_SHIPPING

namespace TTMEvaDebugLocal
{
	/** Default sideways push of EvaShake (cm/s). */
	constexpr float EvaDebugShakeCmS = 400.0f;

	bool EvaDebugWordIs(const FString& Word, const TCHAR* What)
	{
		return Word.Equals(What, ESearchCase::IgnoreCase);
	}

	/** Suit on for Character: a free locker suit if there is one, else a debug suit. Returns a line. */
	FString EvaDebugSuitOn(ACharacter* Character)
	{
		UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
		if (!Suit)
		{
			return TEXT("your pawn has no suit component.");
		}
		if (Suit->IsSuited())
		{
			return TEXT("already suited.");
		}
		AEvaSuitLocker* Locker = AEvaSuitLocker::FindWithFreeSuit(Character);
		if (Locker && Locker->ServerTakeSuit(Suit))
		{
			Suit->ServerSetSuited(true, Locker, TEXT("EvaSuit"));
			return FString::Printf(TEXT("suit ON (from %s)."), *Locker->GetName());
		}
		Suit->ServerSetSuited(true, nullptr, TEXT("EvaSuit (debug suit)"));
		return TEXT("suit ON (debug suit: no locker suit free).");
	}
}

bool TTMEvaDebug::RunServerCommand(APlayerController* PC, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
	using namespace TTMEvaDebugLocal;

	UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World || !PC->HasAuthority())
	{
		return false;
	}
	ACharacter* Character = Cast<ACharacter>(PC->GetPawn());
	AEvaAirlock* Airlock = AEvaAirlock::Get(PC);
	TArray<FString> Words;
	Args.TrimStartAndEnd().ParseIntoArrayWS(Words);
	const FString First = Words.Num() > 0 ? Words[0] : FString();

	// Stage 9: AirlockLever (pull the Express Disembarkation lever now: no hold, no gauge; every other refusal stands),
	// AirlockRefill (the air tank full now), AirlockStatus (the gauge, the cycles and fees, the interlock)
	if (Command == TEXT("Lever") || Command == TEXT("Refill") || Command == TEXT("LeverStatus"))
	{
		if (!Airlock)
		{
			OutLines.Add(TEXT("no AEvaAirlock in the level."));
			return true;
		}
		if (Command == TEXT("Lever"))
		{
			FText Refusal;
			OutLines.Add(Airlock->ServerLeverCycle(PC, Refusal, true)
				? FString::Printf(TEXT("Express Disembarkation: cycle %d fired (fee %d)."), Airlock->GetLeverState().Cycles, Airlock->GetLeverState().LastFee)
				: FString::Printf(TEXT("refused: %s"), *Refusal.ToString()));
		}
		else if (Command == TEXT("Refill"))
		{
			Airlock->ServerLeverRefill(TEXT("AirlockRefill"));
			OutLines.Add(TEXT("The Express Disembarkation air tank is full."));
		}
		Airlock->GetLeverDebugLines(OutLines);
		return true;
	}

	if (Command == TEXT("Status"))
	{
		AEvaAirlock::GetDebugLines(PC, OutLines);
		if (const UEvaJobComponent* Jobs = UEvaJobComponent::Get(PC))
		{
			Jobs->GetDebugLines(OutLines);
		}
		TTMEvaPhysicsBridge::GetJobPhysicsDebugLines(PC, OutLines);
		return true;
	}

	// F6d: EvaColour [<name or 0-7>|next]: your suit colour (refused if another player wears it)
	if (Command == TEXT("Colour"))
	{
		AToTheMoonPlayerState* State = PC->GetPlayerState<AToTheMoonPlayerState>();
		if (!State)
		{
			OutLines.Add(TEXT("no AToTheMoonPlayerState (is the game mode's PlayerStateClass set?)."));
			return true;
		}
		bool bDone = false;
		if (First.IsEmpty() || EvaDebugWordIs(First, TEXT("next")))
		{
			bDone = State->ServerCycleColour();
		}
		else
		{
			const int32 Wanted = TTMSuitColours::Parse(Args);
			if (Wanted < 0)
			{
				OutLines.Add(FString::Printf(TEXT("no colour \"%s\" (black, red, blue, purple, green, orange, yellow, white or 0-7)."), *Args));
				return true;
			}
			bDone = State->ServerSetColour(Wanted, TEXT("EvaColour"));
			if (!bDone)
			{
				OutLines.Add(FString::Printf(TEXT("%s is taken."), TTMSuitColours::GetId(Wanted)));
				return true;
			}
		}
		OutLines.Add(bDone ? FString::Printf(TEXT("you wear %s (%d)."), TTMSuitColours::GetId(State->GetSuitColour()), State->GetSuitColour())
			: FString(TEXT("every other colour is taken.")));
		return true;
	}

	// F6b: EvaJob <Zone|Junk> [seat]
	if (Command == TEXT("Job"))
	{
		if (UEvaJobComponent* Jobs = UEvaJobComponent::Get(PC))
		{
			Jobs->RunDebugCommand(PC, Args, OutLines);
		}
		else
		{
			OutLines.Add(TEXT("no outside job state (game state is not AToTheMoonGameState)."));
		}
		return true;
	}

	if (Command == TEXT("Cycle"))
	{
		if (!Airlock)
		{
			OutLines.Add(TEXT("no AEvaAirlock in this level."));
			return true;
		}
		const bool bForce = Words.ContainsByPredicate([](const FString& Word) { return EvaDebugWordIs(Word, TEXT("force")); });
		const bool bWantOpen = EvaDebugWordIs(First, TEXT("open")) || (!EvaDebugWordIs(First, TEXT("close")) && !Airlock->IsHatchOpen()
			&& Airlock->GetNetState().Cycle != EEvaAirlockCycle::Depressurising);
		if (bForce)
		{
			Airlock->ServerForceState(bWantOpen ? EEvaAirlockCycle::HatchOpen : EEvaAirlockCycle::Pressurised, true, TEXT("EvaCycle force"));
			OutLines.Add(FString::Printf(TEXT("forced: %s (rules skipped)."), TTMEva::CycleWord(Airlock->GetNetState().Cycle)));
			return true;
		}
		if (bWantOpen == Airlock->IsHatchOpen() && !Airlock->IsCycling())
		{
			OutLines.Add(FString::Printf(TEXT("already %s."), TTMEva::CycleWord(Airlock->GetNetState().Cycle)));
			return true;
		}
		// With the rules, no timer. The inner door seals itself first (the debug shortcut for the wheel).
		FText Refusal;
		if (bWantOpen && !Airlock->IsInnerSealed())
		{
			Airlock->ServerToggleInnerSeal(PC, Refusal);
		}
		if (Airlock->IsCycling())
		{
			Airlock->ServerPressCycle(PC, Refusal, true, true);
			OutLines.Add(FString::Printf(TEXT("step skipped: %s."), TTMEva::CycleWord(Airlock->GetNetState().Cycle)));
			return true;
		}
		if (Airlock->ServerPressCycle(PC, Refusal, true, false))
		{
			OutLines.Add(FString::Printf(TEXT("done: %s (timer skipped)."), TTMEva::CycleWord(Airlock->GetNetState().Cycle)));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("refused: %s (add \"force\" to skip the rules)"), *Refusal.ToString()));
		}
		return true;
	}

	if (!Character)
	{
		OutLines.Add(TEXT("you have no character pawn."));
		return true;
	}
	UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);

	if (Command == TEXT("Suit"))
	{
		const bool bOn = EvaDebugWordIs(First, TEXT("on")) || (!EvaDebugWordIs(First, TEXT("off")) && !(Suit && Suit->IsSuited()));
		if (bOn)
		{
			OutLines.Add(EvaDebugSuitOn(Character));
		}
		else if (Suit && Suit->IsSuited())
		{
			Suit->ServerSetSuited(false, nullptr, TEXT("EvaSuit"));
			OutLines.Add(TEXT("suit off (back in its locker)."));
		}
		else
		{
			OutLines.Add(TEXT("not suited."));
		}
		return true;
	}

	if (Command == TEXT("Out"))
	{
		if (!Airlock)
		{
			OutLines.Add(TEXT("no AEvaAirlock in this level."));
			return true;
		}
		OutLines.Add(EvaDebugSuitOn(Character));
		if (!TTMEvaPhysicsBridge::IsClipped(Character))
		{
			OutLines.Add(TTMEvaPhysicsBridge::ClipOn(Character, nullptr) ? TEXT("clipped on to the first reel.")
				: TEXT("could not clip on (no reel with a free line, or no suit)."));
		}
		if (!Airlock->IsHatchOpen())
		{
			Airlock->ServerForceState(EEvaAirlockCycle::HatchOpen, true, TEXT("EvaOut"));
		}
		FVector Hatch;
		FVector Outward;
		Airlock->GetHatchPlane(Hatch, Outward);
		FVector Spot = Airlock->GetOutsideLocation();
		FVector RailPoint;
		const bool bRail = TTMEvaPhysicsBridge::FindRailPointNear(PC, Spot, RailPoint);
		if (bRail)
		{
			Spot = RailPoint + Outward * 60.0f;
		}
		const FRotator Facing = (-Outward).Rotation();
		Character->TeleportTo(Spot, FRotator(0.0f, Facing.Yaw, 0.0f), false, true);
		const bool bFloat = TTMEvaPhysicsBridge::EnterFloat(Character);
		OutLines.Add(FString::Printf(TEXT("outside at %s%s%s."), *Spot.ToCompactString(), bRail ? TEXT(" (by a rail)") : TEXT(""),
			bFloat ? TEXT(", floating") : TEXT(" (no EVA movement component)")));
		return true;
	}

	if (Command == TEXT("In"))
	{
		if (!Airlock)
		{
			OutLines.Add(TEXT("no AEvaAirlock in this level."));
			return true;
		}
		TTMEvaPhysicsBridge::ExitToWalking(Character);
		const FVector Spot = Airlock->GetInsideSetDownLocation(0, Character);
		const FRotator Facing = (-Airlock->GetActorForwardVector()).Rotation();
		Character->TeleportTo(Spot, FRotator(0.0f, Facing.Yaw, 0.0f), false, true);
		OutLines.Add(FString::Printf(TEXT("back in the airlock room (%s), walking. The hatch is still %s."), *Spot.ToCompactString(),
			TTMEva::CycleWord(Airlock->GetNetState().Cycle)));
		return true;
	}

	if (Command == TEXT("Tether"))
	{
		if (First.IsEmpty() || !First.IsNumeric())
		{
			OutLines.Add(TEXT("usage: EvaTether <metres>"));
			return true;
		}
		const float Metres = FMath::Clamp(FCString::Atof(*First), 1.0f, 100.0f);
		OutLines.Add(TTMEvaPhysicsBridge::SetTetherMaxLength(Character, Metres * 100.0f)
			? FString::Printf(TEXT("tether line limit %.1f m."), Metres)
			: TEXT("could not set the line (no tether component)."));
		return true;
	}

	if (Command == TEXT("Lock"))
	{
		AEvaTetherReel* Reel = TTMEvaPhysicsBridge::GetClippedReel(Character);
		if (!Reel)
		{
			TArray<AEvaTetherReel*> Reels;
			TTMEvaPhysicsBridge::GetAllReels(PC, Reels);
			Reel = Reels.Num() > 0 ? Reels[0] : nullptr;
		}
		if (!Reel)
		{
			OutLines.Add(TEXT("no tether reel in this level (physics-netcode's AEvaTetherReel)."));
			return true;
		}
		bool bLocked = false;
		const bool bKnown = TTMEvaPhysicsBridge::GetReelLocked(Reel, bLocked);
		const bool bOn = EvaDebugWordIs(First, TEXT("on")) || (!EvaDebugWordIs(First, TEXT("off")) && !(bKnown && bLocked));
		OutLines.Add(TTMEvaPhysicsBridge::SetReelLocked(Reel, bOn) ? FString::Printf(TEXT("%s LOCK %s."), *Reel->GetName(), bOn ? TEXT("on") : TEXT("off"))
			: TEXT("could not set LOCK."));
		return true;
	}

	if (Command == TEXT("Shake"))
	{
		const float Push = First.IsNumeric() ? FMath::Clamp(FCString::Atof(*First), 0.0f, 2000.0f) : EvaDebugShakeCmS;
		int32 Count = 0;
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			if (!UEvaSuitComponent::Get(*It) || !TTMEvaPhysicsBridge::IsOutside(*It))
			{
				continue;
			}
			// Sideways from the ship's view: across the hatch's outward direction
			FVector Side = Airlock ? Airlock->GetActorRightVector() : It->GetActorRightVector();
			if (TTMEvaPhysicsBridge::ShakeOff(*It, Side * Push))
			{
				++Count;
				// F6c: unclipped = the cause becomes Event (a clipped one just swings)
				if (UOutsideStateComponent* Outside = UOutsideStateComponent::Get(*It))
				{
					Outside->NotifyShakenOff(Side * Push);
				}
			}
		}
		OutLines.Add(FString::Printf(TEXT("shook %d spacewalker(s) off at %.0f cm/s%s."), Count, Push,
			Count == 0 ? TEXT(" (nobody outside)") : TEXT("")));
		return true;
	}

	if (Command == TEXT("Unclip"))
	{
		// F6c: the same as the own-D-ring hold (adrift, cause Self, once outside)
		if (!TTMEvaPhysicsBridge::IsClipped(Character))
		{
			OutLines.Add(TEXT("not clipped."));
			return true;
		}
		if (UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Character))
		{
			Outside->ServerUnclipSelf();
		}
		else
		{
			TTMEvaPhysicsBridge::Unclip(Character, TEXT("EvaUnclip"));
		}
		OutLines.Add(TTMEvaPhysicsBridge::IsOutside(Character) ? TEXT("unclipped outside: ADRIFT (Self).") : TEXT("unclipped (inside: not adrift)."));
		return true;
	}

	// ---- F6c: adrift and the tug ----

	if (Command == TEXT("AdriftStatus"))
	{
		const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(PC);
		OutLines.Add(FString::Printf(TEXT("beacon %.0f s, tug range %.0f m, tug wait %.0f s, unclip hold %.1f s, report %d, crew tow %d"),
			Tuning.BeaconSeconds, Tuning.TugCallRangeCm / 100.0f, Tuning.TugWaitSeconds, Tuning.UnclipHoldSeconds, Tuning.SpacewalkReportFee, Tuning.CrewTowFee));
		int32 Count = 0;
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			if (const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(*It))
			{
				OutLines.Add(TEXT("  ") + Outside->DescribeForDebug());
				++Count;
			}
		}
		if (Count == 0)
		{
			OutLines.Add(TEXT("  nobody has an outside-state component."));
		}
		return true;
	}

	if (Command == TEXT("Beacon"))
	{
		UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Character);
		const float Seconds = First.IsNumeric() ? FMath::Clamp(FCString::Atof(*First), 0.0f, 600.0f) : 5.0f;
		if (!Outside || !Outside->IsAdrift())
		{
			OutLines.Add(TEXT("you are not adrift (EvaUnclip outside first)."));
		}
		else if (!Outside->ServerSetBeaconSecondsLeft(Seconds))
		{
			OutLines.Add(Outside->IsTugCalled() ? TEXT("the tug is already coming.") : TEXT("you hold a rail: the beacon is stopped (let go first)."));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("your beacon has %.0f s left."), Seconds));
		}
		return true;
	}

	if (Command == TEXT("TugNow"))
	{
		// No argument: honk and the usual wait for everyone adrift; "now": picked up at once (the arrival rule)
		const bool bNow = EvaDebugWordIs(First, TEXT("now"));
		int32 Count = 0;
		if (bNow)
		{
			Count = UOutsideStateComponent::ServerTugEveryoneAdrift(PC, TEXT("EvaTugNow now"));
		}
		else
		{
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				UOutsideStateComponent* Outside = UOutsideStateComponent::Get(*It);
				if (Outside && Outside->ServerCallTug(TEXT("EvaTugNow"), false))
				{
					++Count;
				}
			}
		}
		OutLines.Add(FString::Printf(TEXT("tug called for %d adrift crew member(s)%s."), Count, bNow ? TEXT(", picked up at once") : TEXT("")));
		return true;
	}

	return false;
}

#else

bool TTMEvaDebug::RunServerCommand(APlayerController* PC, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
	return false;
}

#endif
