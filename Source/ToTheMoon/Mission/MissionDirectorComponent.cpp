// Copyright Epic Games, Inc. All Rights Reserved.

#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Flight/ShipNavComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "MissionDirector"

UMissionDirectorComponent::UMissionDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UMissionDirectorComponent* UMissionDirectorComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
}

void UMissionDirectorComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UMissionDirectorComponent, PhaseState);
	DOREPLIFETIME(UMissionDirectorComponent, ActivePhases);
	DOREPLIFETIME(UMissionDirectorComponent, FeeLedger);
}

void UMissionDirectorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

bool UMissionDirectorComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UMissionDirectorComponent::GetServerWorldTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}

	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

// ---------------------------------------------------------------------------------------------------------------
// Server

bool UMissionDirectorComponent::StartMission(EMissionRunType RunType, const UMissionTemplate* Template, bool bHoldInHangar)
{
	if (!HasServerAuthority())
	{
		UE_LOG(LogMission, Warning, TEXT("StartMission called without authority; ignored."));
		return false;
	}

	if (IsMissionActive())
	{
		UE_LOG(LogMission, Log, TEXT("Restarting: the mission in progress (%s) is dropped."), *GetPhaseDisplayName(PhaseState.Phase).ToString());
	}

	// Pick the phase list: the template's, or the built-in fallback
	TArray<FMissionPhaseEntry> SourcePhases;
	FString SourceName;
	if (Template && Template->Phases.Num() > 0)
	{
		SourcePhases = Template->Phases;
		SourceName = Template->GetName();
	}
	else
	{
		SourcePhases = UMissionTemplate::MakeDefaultPhases(RunType);
		SourceName = TEXT("built-in fallback");
	}

	// Sanitise: drop None/Complete, keep a single Payout and make it the last phase
	TArray<FMissionPhaseEntry> CleanPhases;
	FMissionPhaseEntry PayoutEntry(EMissionPhase::Payout, 0.0f, 0);
	bool bFoundPayout = false;
	for (const FMissionPhaseEntry& Entry : SourcePhases)
	{
		if (Entry.Phase == EMissionPhase::None || Entry.Phase == EMissionPhase::Complete)
		{
			UE_LOG(LogMission, Warning, TEXT("Template %s lists %s; skipped."), *SourceName, *GetPhaseDisplayName(Entry.Phase).ToString());
			continue;
		}

		if (Entry.Phase == EMissionPhase::Payout)
		{
			if (!bFoundPayout)
			{
				PayoutEntry = Entry;
				bFoundPayout = true;
			}
			continue;
		}

		CleanPhases.Add(Entry);
	}

	if (!bFoundPayout)
	{
		UE_LOG(LogMission, Warning, TEXT("Template %s has no Payout phase; one was added at the end."), *SourceName);
	}
	CleanPhases.Add(PayoutEntry);

	// Reset the mission
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	}

	ActivePhases = MoveTemp(CleanPhases);
	PhaseState.RunType = RunType;
	PhaseState.SelectedTemplate = const_cast<UMissionTemplate*>(Template);
	PhaseState.bCrewLost = false;
	PhaseState.CrewLostServerTime = 0.0;
	PhaseState.CrewLostWhere = 0;
	SoloTimerMultiplier = FMath::Max(0.01f, UMissionTemplate::OrDefaults(Template)->SoloTimerMultiplier);

	if (FeeLedger.Num() > 0)
	{
		FeeLedger.Reset();
		OnFeeLedgerChanged.Broadcast();
	}

	UE_LOG(LogMission, Log, TEXT("Mission started: %s run, %d phases (%s)."),
		*GetRunTypeDisplayName(RunType).ToString(), ActivePhases.Num(), *SourceName);

	// Per-mission systems reset before the first phase change goes out (OnMissionStarting first: stage 17 V2)
	bStartingIntoHangar = bHoldInHangar;
	OnMissionStarting.Broadcast();
	OnMissionStarted.Broadcast(RunType);
	bStartingIntoHangar = false;

	if (bHoldInHangar)
	{
		// R2: the Hangar: every reset is done; hold with the phase None (IsMissionActive false) until the gate opens
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(PhaseTimerHandle);
			World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
		}
		const EMissionPhase OldPhase = PhaseState.Phase;
		PhaseState.Phase = EMissionPhase::None;
		PhaseState.PhaseIndex = INDEX_NONE;
		PhaseState.PhaseStartServerTime = GetServerWorldTime();
		PhaseState.PhaseDuration = 0.0f;
		PhaseState.bTimerExpired = false;
		PhaseState.bAutoAdvanceSuspended = false;
		PhaseState.bTimerStopped = false;
		PhaseState.TimerStoppedSecondsLeft = 0.0f;
		PhaseState.bInHangar = true;
		++PhaseState.PhaseSerial;
		UE_LOG(LogMission, Log, TEXT("Hangar: the %s run waits on the Gate 3 deck until the host opens the gate."),
			*GetRunTypeDisplayName(RunType).ToString());
		BroadcastPhaseChange(OldPhase);
		return true;
	}

	EnterPhaseAtIndex(0);
	return true;
}

bool UMissionDirectorComponent::ServerChangeRunTypeInHangar(EMissionRunType RunType, const UMissionTemplate* Template, const TCHAR* Why)
{
	if (!HasServerAuthority() || !PhaseState.bInHangar || bKeepingHangarVisit)
	{
		return false;
	}
	UE_LOG(LogMission, Log, TEXT("Hangar: the run type changes to %s (%s); the Hangar visit stays open."),
		*GetRunTypeDisplayName(RunType).ToString(), Why ? Why : TEXT(""));
	bKeepingHangarVisit = true;
	const bool bStarted = StartMission(RunType, Template, true);
	bKeepingHangarVisit = false;
	return bStarted;
}

bool UMissionDirectorComponent::ServerOpenGate(const TCHAR* Why)
{
	if (!HasServerAuthority() || !PhaseState.bInHangar || ActivePhases.Num() == 0)
	{
		return false;
	}
	UE_LOG(LogMission, Log, TEXT("Hangar: the gate opens (%s)."), Why ? Why : TEXT(""));
	EnterPhaseAtIndex(0);
	return true;
}

bool UMissionDirectorComponent::AdvancePhase()
{
	if (!HasServerAuthority())
	{
		return false;
	}

	if (!IsMissionActive())
	{
		UE_LOG(LogMission, Warning, TEXT("AdvancePhase: no mission in progress."));
		return false;
	}

	// Payout finishes the mission
	if (PhaseState.Phase == EMissionPhase::Payout)
	{
		CompleteMission();
		return true;
	}

	// No played return flight: refuel cuts straight to the payout
	if (PhaseState.Phase == EMissionPhase::Refuel)
	{
		const int32 PayoutIndex = ActivePhases.IndexOfByPredicate([](const FMissionPhaseEntry& Entry) { return Entry.Phase == EMissionPhase::Payout; });
		if (PayoutIndex != INDEX_NONE)
		{
			EnterPhaseAtIndex(PayoutIndex);
			return true;
		}
	}

	const int32 NextIndex = PhaseState.PhaseIndex + 1;
	if (ActivePhases.IsValidIndex(NextIndex))
	{
		EnterPhaseAtIndex(NextIndex);
	}
	else
	{
		CompleteMission();
	}

	return true;
}

bool UMissionDirectorComponent::JumpToPhase(EMissionPhase Phase)
{
	if (!HasServerAuthority())
	{
		return false;
	}

	if (ActivePhases.Num() == 0)
	{
		UE_LOG(LogMission, Warning, TEXT("JumpToPhase: no mission has been started."));
		return false;
	}

	if (PhaseState.Phase == EMissionPhase::Complete)
	{
		UE_LOG(LogMission, Warning, TEXT("JumpToPhase: the mission is complete; use StartMission for a new one."));
		return false;
	}

	if (Phase == EMissionPhase::Complete)
	{
		CompleteMission();
		return true;
	}

	const int32 Index = ActivePhases.IndexOfByPredicate([Phase](const FMissionPhaseEntry& Entry) { return Entry.Phase == Phase; });
	if (Index == INDEX_NONE)
	{
		UE_LOG(LogMission, Warning, TEXT("JumpToPhase: %s is not part of this %s run."),
			*GetPhaseDisplayName(Phase).ToString(), *GetRunTypeDisplayName(PhaseState.RunType).ToString());
		return false;
	}

	EnterPhaseAtIndex(Index);
	return true;
}

bool UMissionDirectorComponent::ServerSetCrewLost(uint8 Where)
{
	if (!HasServerAuthority() || !IsMissionActive() || PhaseState.bCrewLost)
	{
		return false;
	}
	PhaseState.bCrewLost = true;
	PhaseState.CrewLostServerTime = GetServerWorldTime();
	PhaseState.CrewLostWhere = Where;
	UE_LOG(LogMission, Log, TEXT("CREW LOST during %s (where %d)."), *GetPhaseDisplayName(PhaseState.Phase).ToString(), static_cast<int32>(Where));
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	return true;
}

bool UMissionDirectorComponent::SuspendAutoAdvance(int32 PhaseSerial)
{
	if (!HasServerAuthority() || !IsMissionActive() || PhaseSerial != PhaseState.PhaseSerial
		|| !ActivePhases.IsValidIndex(PhaseState.PhaseIndex) || ActivePhases[PhaseState.PhaseIndex].AutoAdvanceSeconds <= 0.0f)
	{
		return false;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	}

	if (!PhaseState.bAutoAdvanceSuspended)
	{
		PhaseState.bAutoAdvanceSuspended = true;
		UE_LOG(LogMission, Log, TEXT("%s: the auto-advance is taken over by another system (it ends the phase itself)."),
			*GetPhaseDisplayName(PhaseState.Phase).ToString());
		if (AActor* Owner = GetOwner())
		{
			Owner->ForceNetUpdate();
		}
	}
	return true;
}

bool UMissionDirectorComponent::ForceExpireTimer()
{
	if (!HasServerAuthority())
	{
		return false;
	}

	if (PhaseState.bTimerStopped)
	{
		UE_LOG(LogMission, Warning, TEXT("%s timer was stopped; nothing to expire."), *GetPhaseNameForRun(PhaseState.Phase).ToString());
		return false;
	}

	return ExpireCurrentTimer(true);
}

bool UMissionDirectorComponent::StopPhaseTimer(const TCHAR* Why)
{
	if (!HasServerAuthority() || !IsMissionActive() || PhaseState.PhaseDuration <= 0.0f || PhaseState.bTimerStopped)
	{
		return false;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
	}
	PhaseState.TimerStoppedSecondsLeft = GetTimeLeftSeconds();
	PhaseState.bTimerStopped = true;
	const float StoppedLeft = PhaseState.TimerStoppedSecondsLeft;
	UE_LOG(LogMission, Log, TEXT("%s timer stopped (%s) %s: no late fee from here on."),
		*GetPhaseNameForRun(PhaseState.Phase).ToString(), Why ? Why : TEXT("?"),
		StoppedLeft >= 0.0f ? *FString::Printf(TEXT("with %.0f s left"), StoppedLeft) : *FString::Printf(TEXT("after running over by %.0f s"), -StoppedLeft));
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	return true;
}

float UMissionDirectorComponent::GetTimerScaleForPhaseStart() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	// PlayerArray holds the connected players (the listen-server host included; ones who left are not in it)
	const int32 PlayerCount = GameState ? GameState->PlayerArray.Num() : 0;
	return PlayerCount == 1 ? SoloTimerMultiplier : 1.0f;
}

bool UMissionDirectorComponent::RescaleTimerForCrewSize()
{
	if (!HasServerAuthority() || !IsMissionActive() || PhaseState.bTimerExpired || PhaseState.bTimerStopped || PhaseState.PhaseDuration <= 0.0f
		|| !ActivePhases.IsValidIndex(PhaseState.PhaseIndex))
	{
		return false;
	}
	const FMissionPhaseEntry& Entry = ActivePhases[PhaseState.PhaseIndex];
	float NewDuration = Entry.TimerSeconds * GetTimerScaleForPhaseStart();
	if (Entry.TimerSeconds <= 0.0f || FMath::IsNearlyEqual(NewDuration, PhaseState.PhaseDuration))
	{
		return false;
	}

	// Keep the start time (the clock already run stays run)
	const double Elapsed = GetServerWorldTime() - PhaseState.PhaseStartServerTime;
	if (NewDuration > PhaseState.PhaseDuration)
	{
		// Someone left: give the solo time back only in the first half, so leave-and-rejoin late in the phase
		// cannot dodge the late fee
		if (Elapsed > 0.5 * PhaseState.PhaseDuration)
		{
			return false;
		}
	}
	else
	{
		// Someone joined: never shrink below what has run plus a grace, so a friend joining late never ends
		// the timer on the spot
		NewDuration = FMath::Max(NewDuration, static_cast<float>(Elapsed) + RescaleMinRemainingSeconds);
		if (NewDuration >= PhaseState.PhaseDuration - 0.5f)
		{
			return false;
		}
	}
	const float Remaining = FMath::Max(0.05f, static_cast<float>(NewDuration - Elapsed));
	UE_LOG(LogMission, Log, TEXT("Crew size changed: %s timer %.0f s -> %.0f s (%.0f s elapsed, %.0f s left)."),
		*GetPhaseDisplayName(PhaseState.Phase).ToString(), PhaseState.PhaseDuration, NewDuration, Elapsed, Remaining);
	PhaseState.PhaseDuration = NewDuration;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(PhaseTimerHandle, this, &UMissionDirectorComponent::HandlePhaseTimerElapsed, Remaining, false);
	}
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	return true;
}

void UMissionDirectorComponent::RecordFee(EMissionPhase Phase, const FText& Reason, int32 Amount, EMissionFeeCategory FeeCategory)
{
	if (!HasServerAuthority())
	{
		return;
	}

	FMissionFeeEntry& Entry = FeeLedger.AddDefaulted_GetRef();
	Entry.Phase = Phase;
	Entry.Category = FeeCategory;
	Entry.Reason = Reason;
	Entry.Amount = Amount;

	if (FeeCategory == EMissionFeeCategory::Other)
	{
		UE_LOG(LogMission, Warning, TEXT("Fee \"%s\" was recorded without a category (Other); give its RecordFee call one."), *Reason.ToString());
	}

	UE_LOG(LogMission, Warning, TEXT("Fee recorded: %d (%s) in %s [%s]. Total fees: %d."),
		Amount, *Reason.ToString(), *GetPhaseDisplayName(Phase).ToString(), *GetFeeCategoryDisplayName(FeeCategory).ToString(), GetTotalFees());

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	OnFeeLedgerChanged.Broadcast();
}

void UMissionDirectorComponent::EnterPhaseAtIndex(int32 Index)
{
	check(ActivePhases.IsValidIndex(Index));

	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	}

	const EMissionPhase OldPhase = PhaseState.Phase;
	const FMissionPhaseEntry& Entry = ActivePhases[Index];
	// R2: any phase entry leaves the Hangar (the gate, a debug jump)
	PhaseState.bInHangar = false;

	PhaseState.Phase = Entry.Phase;
	PhaseState.PhaseIndex = Index;
	PhaseState.PhaseStartServerTime = GetServerWorldTime();
	// Solo gets longer soft timers; read once here, so a player joining mid-phase does not change the running timer
	PhaseState.PhaseDuration = Entry.TimerSeconds > 0.0f ? Entry.TimerSeconds * GetTimerScaleForPhaseStart() : 0.0f;
	PhaseState.bTimerExpired = false;
	PhaseState.bAutoAdvanceSuspended = false;
	PhaseState.bTimerStopped = false;
	PhaseState.TimerStoppedSecondsLeft = 0.0f;
	++PhaseState.PhaseSerial;

	if (World && PhaseState.PhaseDuration > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimerHandle, this, &UMissionDirectorComponent::HandlePhaseTimerElapsed, PhaseState.PhaseDuration, false);
	}

	// The phase ends by itself (flight length): tagged with the serial so a stale timer never moves a later phase on
	if (World && Entry.AutoAdvanceSeconds > 0.0f)
	{
		World->GetTimerManager().SetTimer(AutoAdvanceTimerHandle,
			FTimerDelegate::CreateUObject(this, &UMissionDirectorComponent::HandleAutoAdvanceElapsed, PhaseState.PhaseSerial),
			Entry.AutoAdvanceSeconds, false);
	}
	// The listeners first: on the server the nav state takes Cruise over in its phase handler (StartCruiseLeg), so the
	// line below can say how the phase really ends. Cruise on a leg the nav ends lasts the leg (at least the asteroid
	// field's Cruise floor), not the template's AutoAdvanceSeconds (27 Dec 2026 two-player round: "45 s", ran 73-90 s)
	// Copies: a listener may move the run on or end it (ActivePhases can change under the Entry reference)
	const int32 SerialAtEntry = PhaseState.PhaseSerial;
	const FMissionPhaseEntry EntryAtStart = Entry;
	const float DurationAtStart = PhaseState.PhaseDuration;
	const int32 PhaseCount = ActivePhases.Num();
	BroadcastPhaseChange(OldPhase);

	FString AutoText;
	if (PhaseState.PhaseSerial != SerialAtEntry || !IsMissionActive())
	{
		AutoText = TEXT(", left at once by a listener");	// the next phase's line is already out
	}
	else if (EntryAtStart.AutoAdvanceSeconds > 0.0f && !PhaseState.bAutoAdvanceSuspended)
	{
		AutoText = FString::Printf(TEXT(", moves on by itself in %.0f s"), EntryAtStart.AutoAdvanceSeconds);
	}
	else if (EntryAtStart.AutoAdvanceSeconds > 0.0f)
	{
		const UShipNavComponent* Nav = UShipNavComponent::Get(this);
		const FShipNavLegInfo* Leg = Nav && Nav->GetLegInfo().bLegActive && Nav->GetLegInfo().bLegEndsCruise ? &Nav->GetLegInfo() : nullptr;
		if (Leg && Leg->LegSeconds > EntryAtStart.AutoAdvanceSeconds + 0.5f)
		{
			AutoText = FString::Printf(TEXT(", ends at the arrival distance: %.0f s at AUTO speed, held from %.0f s by the asteroid field"),
				Leg->LegSeconds, EntryAtStart.AutoAdvanceSeconds);
		}
		else if (Leg)
		{
			AutoText = FString::Printf(TEXT(", ends at the arrival distance: %.0f s at AUTO speed"), Leg->LegSeconds);
		}
		else
		{
			AutoText = TEXT(", ends when another system says so (auto-advance taken over)");
		}
	}

	if (DurationAtStart > 0.0f)
	{
		const FString SoloText = !FMath::IsNearlyEqual(DurationAtStart, EntryAtStart.TimerSeconds)
			? FString::Printf(TEXT(", solo x%.2f of %.0f s"), DurationAtStart / EntryAtStart.TimerSeconds, EntryAtStart.TimerSeconds) : FString();
		UE_LOG(LogMission, Log, TEXT("Phase %d/%d: %s (timer %.0f s%s, late fee %d%s)."),
			Index + 1, PhaseCount, *GetPhaseDisplayName(EntryAtStart.Phase).ToString(), DurationAtStart, *SoloText, EntryAtStart.LateFee, *AutoText);
	}
	else
	{
		UE_LOG(LogMission, Log, TEXT("Phase %d/%d: %s (untimed%s)."),
			Index + 1, PhaseCount, *GetPhaseDisplayName(EntryAtStart.Phase).ToString(), *AutoText);
	}
}

void UMissionDirectorComponent::CompleteMission()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	}

	const EMissionPhase OldPhase = PhaseState.Phase;

	PhaseState.Phase = EMissionPhase::Complete;
	PhaseState.bInHangar = false;
	PhaseState.PhaseIndex = INDEX_NONE;
	PhaseState.PhaseStartServerTime = GetServerWorldTime();
	PhaseState.PhaseDuration = 0.0f;
	PhaseState.bTimerExpired = false;
	PhaseState.bAutoAdvanceSuspended = false;
	PhaseState.bTimerStopped = false;
	PhaseState.TimerStoppedSecondsLeft = 0.0f;
	++PhaseState.PhaseSerial;

	UE_LOG(LogMission, Log, TEXT("Mission complete (%s run). Fees: %d across %d line(s)."),
		*GetRunTypeDisplayName(PhaseState.RunType).ToString(), GetTotalFees(), FeeLedger.Num());

	BroadcastPhaseChange(OldPhase);
}

void UMissionDirectorComponent::HandlePhaseTimerElapsed()
{
	ExpireCurrentTimer(false);
}

void UMissionDirectorComponent::HandleAutoAdvanceElapsed(int32 PhaseSerial)
{
	if (!IsMissionActive() || PhaseSerial != PhaseState.PhaseSerial)
	{
		return;
	}

	UE_LOG(LogMission, Log, TEXT("%s is over (auto-advance): on to the next phase."), *GetPhaseDisplayName(PhaseState.Phase).ToString());
	AdvancePhase();
}

bool UMissionDirectorComponent::ExpireCurrentTimer(bool bForced)
{
	if (!IsMissionActive() || !ActivePhases.IsValidIndex(PhaseState.PhaseIndex))
	{
		UE_LOG(LogMission, Warning, TEXT("No mission phase in progress; no timer to expire."));
		return false;
	}

	if (PhaseState.PhaseDuration <= 0.0f)
	{
		UE_LOG(LogMission, Warning, TEXT("%s is untimed; no timer to expire."), *GetPhaseDisplayName(PhaseState.Phase).ToString());
		return false;
	}

	if (PhaseState.bTimerExpired)
	{
		UE_LOG(LogMission, Log, TEXT("%s timer already ran out; no second fee."), *GetPhaseDisplayName(PhaseState.Phase).ToString());
		return false;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
	}

	PhaseState.bTimerExpired = true;

	if (bForced)
	{
		// Move the deadline to now so overtime counts up from the moment it was forced
		// (the authored length stays in ActivePhases[PhaseIndex].TimerSeconds). Kept above 0 so the phase still reads as timed.
		const double Elapsed = GetServerWorldTime() - PhaseState.PhaseStartServerTime;
		PhaseState.PhaseDuration = FMath::Max(0.01f, static_cast<float>(Elapsed));
	}

	const FMissionPhaseEntry& Entry = ActivePhases[PhaseState.PhaseIndex];
	UE_LOG(LogMission, Warning, TEXT("%s timer ran out%s. The phase carries on (soft timer)."),
		*GetPhaseNameForRun(Entry.Phase).ToString(), bForced ? TEXT(" (forced by debug command)") : TEXT(""));

	// A phase's late fee is charged at most once per mission, even if the phase is re-entered (debug jumps).
	// The ledger is cleared by StartMission, so it doubles as the "already fined" record.
	const FText LateFeeReason = FText::Format(LOCTEXT("LateFeeReason", "Late: {0}"), GetPhaseNameForRun(Entry.Phase));
	const bool bAlreadyFined = FeeLedger.ContainsByPredicate([&Entry, &LateFeeReason](const FMissionFeeEntry& Fee)
	{
		return Fee.Phase == Entry.Phase && Fee.Reason.EqualTo(LateFeeReason);
	});

	if (Entry.LateFee > 0 && bAlreadyFined)
	{
		UE_LOG(LogMission, Log, TEXT("%s late fee was already charged this mission; not charged again."), *GetPhaseDisplayName(Entry.Phase).ToString());
		if (AActor* Owner = GetOwner())
		{
			Owner->ForceNetUpdate();
		}
	}
	else if (Entry.LateFee > 0)
	{
		// RecordFee forces the net update and broadcasts the ledger change
		RecordFee(Entry.Phase, LateFeeReason, Entry.LateFee, EMissionFeeCategory::LateFees);
	}
	else if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	bLastSeenTimerExpired = true;
	OnTimerExpired.Broadcast(Entry.Phase);
	return true;
}

void UMissionDirectorComponent::BroadcastPhaseChange(EMissionPhase OldPhase)
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}

	LastSeenPhase = PhaseState.Phase;
	LastSeenPhaseSerial = PhaseState.PhaseSerial;
	bLastSeenTimerExpired = PhaseState.bTimerExpired;

	OnPhaseChanged.Broadcast(PhaseState.Phase, OldPhase);
}

// ---------------------------------------------------------------------------------------------------------------
// Clients

void UMissionDirectorComponent::OnRep_PhaseState()
{
	if (PhaseState.PhaseSerial != LastSeenPhaseSerial)
	{
		const EMissionPhase OldPhase = LastSeenPhase;
		LastSeenPhase = PhaseState.Phase;
		LastSeenPhaseSerial = PhaseState.PhaseSerial;
		bLastSeenTimerExpired = PhaseState.bTimerExpired;

		OnPhaseChanged.Broadcast(PhaseState.Phase, OldPhase);

		// The timer may have run out before this client saw the phase (late join or a dropped update)
		if (PhaseState.bTimerExpired)
		{
			OnTimerExpired.Broadcast(PhaseState.Phase);
		}
		return;
	}

	if (PhaseState.bTimerExpired && !bLastSeenTimerExpired)
	{
		bLastSeenTimerExpired = true;
		OnTimerExpired.Broadcast(PhaseState.Phase);
	}
}

void UMissionDirectorComponent::OnRep_FeeLedger()
{
	OnFeeLedgerChanged.Broadcast();
}

// ---------------------------------------------------------------------------------------------------------------
// Queries

bool UMissionDirectorComponent::IsMissionActive() const
{
	return PhaseState.Phase != EMissionPhase::None && PhaseState.Phase != EMissionPhase::Complete;
}

int32 UMissionDirectorComponent::GetTotalFees() const
{
	int32 Total = 0;
	for (const FMissionFeeEntry& Entry : FeeLedger)
	{
		Total += Entry.Amount;
	}
	return Total;
}

bool UMissionDirectorComponent::IsCurrentPhaseTimed() const
{
	return IsMissionActive() && PhaseState.PhaseDuration > 0.0f;
}

float UMissionDirectorComponent::GetTimeLeftSeconds() const
{
	if (!IsCurrentPhaseTimed())
	{
		return 0.0f;
	}
	if (PhaseState.bTimerStopped)
	{
		return PhaseState.TimerStoppedSecondsLeft;
	}

	const double Elapsed = GetServerWorldTime() - PhaseState.PhaseStartServerTime;
	return static_cast<float>(static_cast<double>(PhaseState.PhaseDuration) - Elapsed);
}

float UMissionDirectorComponent::GetAutoAdvanceSecondsLeft() const
{
	if (!IsMissionActive() || !ActivePhases.IsValidIndex(PhaseState.PhaseIndex) || PhaseState.bAutoAdvanceSuspended)
	{
		return -1.0f;
	}

	const float AutoSeconds = ActivePhases[PhaseState.PhaseIndex].AutoAdvanceSeconds;
	if (AutoSeconds <= 0.0f)
	{
		return -1.0f;
	}

	const double Elapsed = GetServerWorldTime() - PhaseState.PhaseStartServerTime;
	return FMath::Max(0.0f, static_cast<float>(static_cast<double>(AutoSeconds) - Elapsed));
}

bool UMissionDirectorComponent::IsTurnaroundRun() const
{
	if (PhaseState.RunType == EMissionRunType::Cargo)
	{
		return false;
	}
	bool bHasUnload = false;
	for (const FMissionPhaseEntry& Entry : ActivePhases)
	{
		if (Entry.Phase == EMissionPhase::ShoreLeave)
		{
			return false;
		}
		bHasUnload |= Entry.Phase == EMissionPhase::CargoUnload;
	}
	return bHasUnload;
}

bool UMissionDirectorComponent::IsTurnaround() const
{
	return PhaseState.Phase == EMissionPhase::CargoUnload && IsTurnaroundRun();
}

bool UMissionDirectorComponent::RunHasShoreLeave() const
{
	return ActivePhases.ContainsByPredicate([](const FMissionPhaseEntry& Entry) { return Entry.Phase == EMissionPhase::ShoreLeave; })
		|| IsTurnaroundRun();
}

bool UMissionDirectorComponent::IsShoreLeaveWindow() const
{
	return PhaseState.Phase == EMissionPhase::ShoreLeave || IsTurnaround();
}

FText UMissionDirectorComponent::GetPhaseNameForRun(EMissionPhase Phase) const
{
	if (Phase == EMissionPhase::CargoUnload && IsTurnaroundRun())
	{
		return LOCTEXT("PhaseTurnaround", "Turnaround");
	}
	return GetPhaseDisplayName(Phase);
}

FText UMissionDirectorComponent::GetPhaseDisplayName(EMissionPhase Phase)
{
	// Spelled out here (not UEnum display names) because those are editor-only metadata in game builds
	switch (Phase)
	{
	case EMissionPhase::None:			return LOCTEXT("PhaseNone", "No Mission");
	case EMissionPhase::Boarding:		return LOCTEXT("PhaseBoarding", "Boarding");
	case EMissionPhase::PreflightChecks:return LOCTEXT("PhasePreflight", "Pre-flight Checks");
	case EMissionPhase::Launch:			return LOCTEXT("PhaseLaunch", "Launch");
	case EMissionPhase::TicketCheck:	return LOCTEXT("PhaseTicketCheck", "Boarding-pass Check");
	case EMissionPhase::Cruise:			return LOCTEXT("PhaseCruise", "Cruise");
	case EMissionPhase::InFlightEvents:	return LOCTEXT("PhaseInFlightEvents", "In-flight Events");
	case EMissionPhase::Arrival:		return LOCTEXT("PhaseArrival", "Arrival (Docking)");
	case EMissionPhase::CargoUnload:	return LOCTEXT("PhaseCargoUnload", "Cargo Unload");
	case EMissionPhase::ShoreLeave:		return LOCTEXT("PhaseShoreLeave", "Shore Leave");
	case EMissionPhase::Refuel:			return LOCTEXT("PhaseRefuel", "Refuel");
	case EMissionPhase::Payout:			return LOCTEXT("PhasePayout", "Payout");
	case EMissionPhase::Complete:		return LOCTEXT("PhaseComplete", "Mission Complete");
	default:							return LOCTEXT("PhaseUnknown", "Unknown");
	}
}

FText UMissionDirectorComponent::GetRunTypeDisplayName(EMissionRunType RunType)
{
	switch (RunType)
	{
	case EMissionRunType::Cargo:		return LOCTEXT("RunCargo", "Cargo");
	case EMissionRunType::Passenger:	return LOCTEXT("RunPassenger", "Passenger");
	case EMissionRunType::Mixed:		return LOCTEXT("RunMixed", "Mixed");
	default:							return LOCTEXT("RunUnknown", "Unknown");
	}
}

FText UMissionDirectorComponent::GetFeeCategoryDisplayName(EMissionFeeCategory FeeCategory)
{
	// Statement wording (Docs/RefuelPayout_Plan.md, Decision 9)
	switch (FeeCategory)
	{
	case EMissionFeeCategory::LateFees:		return LOCTEXT("FeeCatLate", "Late fees");
	case EMissionFeeCategory::CargoLosses:	return LOCTEXT("FeeCatCargo", "Cargo losses");
	case EMissionFeeCategory::Consequences:	return LOCTEXT("FeeCatConsequences", "Checklist consequences");
	case EMissionFeeCategory::Crew:			return LOCTEXT("FeeCatCrew", "Crew");
	case EMissionFeeCategory::Fuel:			return LOCTEXT("FeeCatFuel", "Fuel");
	case EMissionFeeCategory::Bonuses:		return LOCTEXT("FeeCatBonuses", "Bonuses");
	case EMissionFeeCategory::Passengers:	return LOCTEXT("FeeCatPassengers", "Passengers");
	case EMissionFeeCategory::ShipRepairs:	return LOCTEXT("FeeCatShipRepairs", "Ship repairs");
	case EMissionFeeCategory::AirlockRecovery:	return LOCTEXT("FeeCatAirlockRecovery", "Accidents and recovery");	// stage 17 V4: crew deaths too
	default:								return LOCTEXT("FeeCatOther", "Other");
	}
}

#undef LOCTEXT_NAMESPACE
