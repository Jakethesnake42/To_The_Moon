// Copyright Epic Games, Inc. All Rights Reserved.

#include "Arrival/CargoDeliveryComponent.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Arrival/DeliveryZone.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "ToTheMoonGameMode.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CargoDelivery"

namespace TTMDeliveryHelpers
{
	FString DeliveryPhaseName(EMissionPhase Phase)
	{
		return UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString();
	}

	FString DeliveryEntryLabel(const FDeliveryReceiptEntry& Entry)
	{
		const FString TypeName = Entry.CrateType ? Entry.CrateType->GetDisplayNameOrAssetName().ToString() : FString(TEXT("(no type)"));
		return FString::Printf(TEXT("%s %s"), *Entry.ManifestId.ToString(), *TypeName);
	}

	/** "1:05" or "-0:12" */
	FString DeliveryFormatSigned(float Seconds)
	{
		const bool bNegative = Seconds < 0.0f;
		const int32 Whole = FMath::Abs(FMath::RoundToInt(Seconds));
		return FString::Printf(TEXT("%s%d:%02d"), bNegative ? TEXT("-") : TEXT(""), Whole / 60, Whole % 60);
	}
}

UCargoDeliveryComponent::UCargoDeliveryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UCargoDeliveryComponent* UCargoDeliveryComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UCargoDeliveryComponent>() : nullptr;
}

void UCargoDeliveryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UCargoDeliveryComponent, Receipt);
}

void UCargoDeliveryComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
	if (!Director)
	{
		UE_LOG(LogArrival, Error, TEXT("Cargo delivery: no mission director on %s; the unload will never open."), *GetNameSafe(GetOwner()));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &UCargoDeliveryComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &UCargoDeliveryComponent::HandlePhaseChanged);
	Director->OnTimerExpired.AddDynamic(this, &UCargoDeliveryComponent::HandleTimerExpired);
}

void UCargoDeliveryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TallyTimerHandle);
	}

	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UCargoDeliveryComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UCargoDeliveryComponent::HandlePhaseChanged);
		Director->OnTimerExpired.RemoveDynamic(this, &UCargoDeliveryComponent::HandleTimerExpired);
	}

	Super::EndPlay(EndPlayReason);
}

bool UCargoDeliveryComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UCargoDeliveryComponent::GetNow() const
{
	return UPreflightChecklistComponent::GetServerWorldSeconds(this);
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

int32 UCargoDeliveryComponent::CountStillToDeliver() const
{
	return FMath::Max(0, Receipt.CountToDeliver() - Receipt.CountOnPad());
}

FString UCargoDeliveryComponent::GetOutcomeName(EDeliveryOutcome Outcome)
{
	switch (Outcome)
	{
	case EDeliveryOutcome::Pending:		return TEXT("Pending");
	case EDeliveryOutcome::Delivered:	return TEXT("Delivered");
	case EDeliveryOutcome::Undelivered:	return TEXT("Undelivered");
	case EDeliveryOutcome::Lost:		return TEXT("Lost");
	case EDeliveryOutcome::Forfeited:	return TEXT("Forfeited");
	default:							return TEXT("Unknown");
	}
}

FString UCargoDeliveryComponent::BuildDeliveryLine(const UObject* WorldContextObject, bool& bOutComplete)
{
	bOutComplete = false;
	const UCargoDeliveryComponent* Delivery = Get(WorldContextObject);
	if (!Delivery || !Delivery->Receipt.bOpen)
	{
		return FString();
	}

	const FDeliveryReceiptState& R = Delivery->Receipt;
	TArray<FString> StillAboard;
	TArray<FString> Damaged;
	for (const FDeliveryReceiptEntry& Entry : R.Entries)
	{
		if (!Entry.bToDeliver)
		{
			continue;
		}
		if (!Entry.bOnPad)
		{
			StillAboard.Add(Entry.ManifestId.ToString());
		}
		if (Entry.Condition != ECargoCondition::Intact)
		{
			Damaged.Add(Entry.ManifestId.ToString());
		}
	}

	bOutComplete = R.IsTallyComplete();
	FString Line = FString::Printf(TEXT("Delivery %d/%d on the pad"), R.CountOnPad(), R.CountToDeliver());
	if (StillAboard.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | Aboard: %s"), *FString::Join(StillAboard, TEXT(", ")));
	}
	if (Damaged.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | Damaged: %s"), *FString::Join(Damaged, TEXT(", ")));
	}
	return Line;
}

FString UCargoDeliveryComponent::BuildReceiptLine(const UObject* WorldContextObject)
{
	const UCargoDeliveryComponent* Delivery = Get(WorldContextObject);
	if (!Delivery || !Delivery->Receipt.bFrozen)
	{
		return FString();
	}

	const FDeliveryReceiptState& R = Delivery->Receipt;
	int32 DeliveredDamaged = 0;
	int32 DeliveredLate = 0;
	for (const FDeliveryReceiptEntry& Entry : R.Entries)
	{
		if (Entry.Outcome == EDeliveryOutcome::Delivered)
		{
			DeliveredDamaged += Entry.Condition != ECargoCondition::Intact ? 1 : 0;
			DeliveredLate += Entry.bLate ? 1 : 0;
		}
	}

	return FString::Printf(TEXT("Receipt: delivered %d/%d (%d damaged, %d late) | undelivered %d | lost %d | forfeited %d"),
		R.CountOutcome(EDeliveryOutcome::Delivered), R.CountToDeliver(), DeliveredDamaged, DeliveredLate,
		R.CountOutcome(EDeliveryOutcome::Undelivered), R.CountOutcome(EDeliveryOutcome::Lost), R.CountOutcome(EDeliveryOutcome::Forfeited));
}

void UCargoDeliveryComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	const FDeliveryReceiptState& R = Receipt;
	const TCHAR* StateText = R.bOpen ? TEXT("OPEN (tally running)") : (R.bFrozen ? TEXT("FROZEN") : TEXT("not opened"));
	OutLines.Add(FString::Printf(TEXT("Delivery: %s | %d/%d on the pad | %d crate(s) on the receipt%s"), StateText, R.CountOnPad(),
		R.CountToDeliver(), R.Entries.Num(), R.bSlotExpired ? TEXT(" | slot timer ran out (on-time set taken)") : TEXT("")));

	for (const FDeliveryReceiptEntry& Entry : R.Entries)
	{
		FString Status;
		if (R.bFrozen)
		{
			Status = GetOutcomeName(Entry.Outcome);
		}
		else if (!Entry.bToDeliver)
		{
			Status = TEXT("not to deliver (lost or forfeited)");
		}
		else
		{
			Status = Entry.bOnPad ? TEXT("ON THE PAD") : TEXT("aboard / elsewhere");
		}
		OutLines.Add(FString::Printf(TEXT("  %s: %s | %s%s"), *TTMDeliveryHelpers::DeliveryEntryLabel(Entry), *Status,
			*UCargoItemComponent::DescribeCondition(Entry.Condition, Entry.DentCount),
			Entry.bOnPadAtExpiry ? TEXT(" | on the pad at expiry") : TEXT("")));
	}

	if (HasServerAuthority())
	{
		UCargoDeliveryComponent* MutableThis = const_cast<UCargoDeliveryComponent*>(this);
		const int32 ZoneCount = MutableThis->GetZones().Num();
		OutLines.Add(FString::Printf(TEXT("  Server: %d delivery zone(s) | slot %s | delivered crates %s"),
			ZoneCount, SlotSeconds > 0.0f ? *FString::Printf(TEXT("%.0f s"), SlotSeconds) : TEXT("untimed"),
			bDeliveredRemoved ? TEXT("taken away") : TEXT("not taken yet")));
	}
}

void UCargoDeliveryComponent::GetReceiptTableLines(TArray<FString>& OutLines) const
{
	const FDeliveryReceiptState& R = Receipt;
	if (!R.bFrozen)
	{
		OutLines.Add(R.bOpen ? TEXT("Receipt: not signed yet (Cargo Unload is open). DeliveryStatus shows the live tally.")
			: TEXT("Receipt: none this mission yet."));
		return;
	}

	OutLines.Add(BuildReceiptLine(this));
	FString Timing;
	if (R.bSlotTimed)
	{
		Timing = R.SlotSecondsLeftAtFreeze >= 0.0f
			? FString::Printf(TEXT("%s left"), *TTMDeliveryHelpers::DeliveryFormatSigned(R.SlotSecondsLeftAtFreeze))
			: FString::Printf(TEXT("%s overtime"), *TTMDeliveryHelpers::DeliveryFormatSigned(-R.SlotSecondsLeftAtFreeze));
	}
	else
	{
		Timing = TEXT("untimed");
	}
	// FrozenHow already reads "signed by Pat" when the button ended it: name the signer only when it doesn't
	FString SignerText;
	if (R.SignedBy.IsEmpty())
	{
		SignerText = TEXT(" | not signed");
	}
	else if (!R.FrozenHow.Contains(R.SignedBy))
	{
		SignerText = FString::Printf(TEXT(" | signed by %s"), *R.SignedBy);
	}
	OutLines.Add(FString::Printf(TEXT("  Ended: %s%s | at %.1f s server time | slot %s"), *R.FrozenHow, *SignerText,
		R.FrozenServerTime, *Timing));
	OutLines.Add(TEXT("  Id    Type        Outcome      Condition            Time      Fee"));

	for (const FDeliveryReceiptEntry& Entry : R.Entries)
	{
		const FString TypeName = Entry.CrateType ? Entry.CrateType->GetDisplayNameOrAssetName().ToString() : FString(TEXT("-"));
		const bool bConditionMatters = Entry.Outcome == EDeliveryOutcome::Delivered || Entry.Outcome == EDeliveryOutcome::Undelivered;
		const FString Condition = bConditionMatters ? UCargoItemComponent::DescribeCondition(Entry.Condition, Entry.DentCount) : FString(TEXT("-"));
		const FString Time = Entry.Outcome == EDeliveryOutcome::Delivered ? FString(Entry.bLate ? TEXT("Late") : TEXT("On time")) : FString(TEXT("-"));
		OutLines.Add(FString::Printf(TEXT("  %-5s %-11s %-12s %-20s %-9s %d"), *Entry.ManifestId.ToString(), *TypeName,
			*GetOutcomeName(Entry.Outcome), *Condition, *Time, Entry.FeeCharged));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission and phase events

void UCargoDeliveryComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TallyTimerHandle);
	}

	Receipt = FDeliveryReceiptState();
	CachedZones.Reset();
	bZonesSearched = false;
	bWarnedNoZone = false;
	PendingSignerName.Reset();
	UnloadStartServerTime = 0.0;
	SlotSeconds = 0.0f;
	bDeliveredRemoved = false;
	bOpenQueued = false;
	bSkipFreezeQueued = false;
	MarkReceiptChanged();
}

void UCargoDeliveryComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	// Leaving Cargo Unload by any route (own flag, never OldPhase: Docs/Gotchas.md)
	if (Receipt.bOpen && NewPhase != EMissionPhase::CargoUnload)
	{
		const FString How = !PendingSignerName.IsEmpty()
			? FString::Printf(TEXT("signed by %s"), *PendingSignerName)
			: FString::Printf(TEXT("left Cargo Unload for %s without signing"), *TTMDeliveryHelpers::DeliveryPhaseName(NewPhase));
		FreezeReceipt(How);
	}

	if (NewPhase == EMissionPhase::CargoUnload)
	{
		if (Receipt.bFrozen)
		{
			UE_LOG(LogArrival, Log, TEXT("Back in Cargo Unload: the receipt is already frozen this mission (no reopen, no second fees)."));
		}
		else if (!Receipt.bOpen)
		{
			OpenUnload();
		}
	}
	else if (!Receipt.bFrozen && !Receipt.bOpen && IsPastCargoUnload(NewPhase))
	{
		// Got past Cargo Unload without ever opening it (a debug jump): everything aboard is undelivered
		FreezeSkippedUnload();
	}

	if ((NewPhase == EMissionPhase::Refuel || NewPhase == EMissionPhase::Payout) && Receipt.bFrozen)
	{
		RemoveDeliveredCrates();
	}
}

void UCargoDeliveryComponent::HandleTimerExpired(EMissionPhase Phase)
{
	if (!HasServerAuthority() || Phase != EMissionPhase::CargoUnload || !Receipt.bOpen)
	{
		return;
	}

	// The on-time set: what is on the pad right now
	UpdateTally();
	Receipt.bSlotExpired = true;
	int32 OnPad = 0;
	for (FDeliveryReceiptEntry& Entry : Receipt.Entries)
	{
		Entry.bOnPadAtExpiry = Entry.bToDeliver && Entry.bOnPad;
		OnPad += Entry.bOnPadAtExpiry ? 1 : 0;
	}
	UE_LOG(LogArrival, Log, TEXT("Cargo Unload slot ran out: %d/%d crate(s) on the pad on time; the rest will be late."), OnPad, Receipt.CountToDeliver());
	MarkReceiptChanged();
}

bool UCargoDeliveryComponent::IsPastCargoUnload(EMissionPhase Phase) const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Phase == EMissionPhase::None || Phase == EMissionPhase::Complete)
	{
		return false;
	}
	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	const int32 UnloadIndex = Phases.IndexOfByPredicate([](const FMissionPhaseEntry& Entry) { return Entry.Phase == EMissionPhase::CargoUnload; });
	const int32 PhaseIndex = Phases.IndexOfByPredicate([Phase](const FMissionPhaseEntry& Entry) { return Entry.Phase == Phase; });
	return UnloadIndex != INDEX_NONE && PhaseIndex != INDEX_NONE && PhaseIndex > UnloadIndex;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: open, tally, freeze

void UCargoDeliveryComponent::OpenUnload()
{
	bOpenQueued = false;
	UWorld* World = GetWorld();
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!World || !Director || Director->GetCurrentPhase() != EMissionPhase::CargoUnload || Receipt.bOpen || Receipt.bFrozen)
	{
		return;
	}

	// The manifest closes when Boarding ends; a jump straight from Boarding may call us first (listener order)
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (Manifest && Manifest->GetManifest().bOpen)
	{
		bOpenQueued = true;
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UCargoDeliveryComponent::OpenUnload));
		return;
	}

	BuildEntriesFromManifest();
	Receipt.bOpen = true;
	UnloadStartServerTime = GetNow();
	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	const FMissionPhaseEntry* UnloadEntry = Phases.FindByPredicate([](const FMissionPhaseEntry& Entry) { return Entry.Phase == EMissionPhase::CargoUnload; });
	// The live length when the phase is running (it carries the solo timer multiplier), else the authored one
	const FMissionPhaseState& PhaseNow = Director->GetPhaseState();
	SlotSeconds = (PhaseNow.Phase == EMissionPhase::CargoUnload && PhaseNow.PhaseDuration > 0.0f) ? PhaseNow.PhaseDuration
		: (UnloadEntry ? UnloadEntry->TimerSeconds : 0.0f);
	Receipt.bSlotTimed = SlotSeconds > 0.0f;
	UpdateTally();

	if (GetZones().Num() == 0 && !bWarnedNoZone)
	{
		bWarnedNoZone = true;
		UE_LOG(LogArrival, Warning, TEXT("Cargo Unload: no ADeliveryZone in the level; nothing can be delivered (place one on the depot pad)."));
	}

	World->GetTimerManager().SetTimer(TallyTimerHandle, this, &UCargoDeliveryComponent::TickTally, TallyInterval, true);
	UE_LOG(LogArrival, Log, TEXT("Cargo Unload open: %d crate(s) to deliver, %d on the pad (slot %s)."), Receipt.CountToDeliver(), Receipt.CountOnPad(),
		SlotSeconds > 0.0f ? *FString::Printf(TEXT("%.0f s"), SlotSeconds) : TEXT("untimed"));
	MarkReceiptChanged();
}

void UCargoDeliveryComponent::BuildEntriesFromManifest()
{
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (!Manifest)
	{
		return;
	}

	TArray<FDeliveryReceiptEntry> NewEntries;
	for (const FCargoManifestEntry& Source : Manifest->GetManifest().Entries)
	{
		// Passengers' bags are never delivered cargo (no pay, never "undelivered"; Docs/PassengerRuns_Plan.md)
		if (UCargoManifestComponent::IsLuggageEntry(Source))
		{
			continue;
		}

		FDeliveryReceiptEntry& Entry = NewEntries.AddDefaulted_GetRef();
		if (const FDeliveryReceiptEntry* Existing = Receipt.Entries.FindByPredicate([&Source](const FDeliveryReceiptEntry& E) { return E.ManifestId == Source.ManifestId; }))
		{
			Entry = *Existing;
		}
		Entry.ManifestId = Source.ManifestId;
		Entry.CrateType = Source.CrateType;
		Entry.Crate = Source.Crate;
	}
	Receipt.Entries = MoveTemp(NewEntries);
}

bool UCargoDeliveryComponent::UpdateTally()
{
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (!Manifest)
	{
		return false;
	}

	bool bChanged = false;
	for (FDeliveryReceiptEntry& Entry : Receipt.Entries)
	{
		bool bToDeliver = false;
		bool bOnPad = false;
		ReadEntryTally(Manifest, Entry, bToDeliver, bOnPad);
		const AActor* Crate = Entry.Crate;
		const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		const ECargoCondition Condition = Item ? Item->GetCondition() : ECargoCondition::Intact;
		const int32 Dents = Item ? Item->GetDentCount() : 0;

		if (Entry.bToDeliver != bToDeliver || Entry.bOnPad != bOnPad || Entry.Condition != Condition || Entry.DentCount != Dents)
		{
			Entry.bToDeliver = bToDeliver;
			Entry.bOnPad = bOnPad;
			Entry.Condition = Condition;
			Entry.DentCount = Dents;
			bChanged = true;
		}
	}
	return bChanged;
}

void UCargoDeliveryComponent::ReadEntryTally(const UCargoManifestComponent* Manifest, const FDeliveryReceiptEntry& Entry, bool& bOutToDeliver, bool& bOutOnPad)
{
	const FCargoManifestEntry* Source = Manifest ? Manifest->FindEntry(Entry.ManifestId) : nullptr;
	bOutToDeliver = Source && Source->bAboard && !Source->bLost && !Source->bForfeited && !Source->bRemoved;
	const AActor* Crate = Entry.Crate;
	const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
	bOutOnPad = bOutToDeliver && Item && !Item->IsRemovedByGroundCrew() && IsPointInAnyZone(Item->GetCargoCentre());
}

int32 UCargoDeliveryComponent::GetUndeliveredFee(const UCargoCrateType* CrateType, const FDeliveryFees& Fees)
{
	const int32 BaseFee = CrateType ? CrateType->ForfeitFee : 0;
	return FMath::Max(0, FMath::RoundToInt(static_cast<float>(BaseFee) * Fees.UndeliveredFeeMultiplier));
}

int32 UCargoDeliveryComponent::EstimateUndeliveredFees()
{
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	// Frozen: already on the ledger. Not open and Payout not past Cargo Unload: a jump to Payout bills no crate
	if (!HasServerAuthority() || !Manifest || Receipt.bFrozen || (!Receipt.bOpen && !IsPastCargoUnload(EMissionPhase::Payout)))
	{
		return 0;
	}
	const FDeliveryFees Fees = GetDeliveryFees();
	int64 Total = 0;
	for (const FCargoManifestEntry& Source : Manifest->GetManifest().Entries)
	{
		// The entries the freeze would build (BuildEntriesFromManifest: no bags)
		if (UCargoManifestComponent::IsLuggageEntry(Source))
		{
			continue;
		}
		FDeliveryReceiptEntry Entry;
		Entry.ManifestId = Source.ManifestId;
		Entry.CrateType = Source.CrateType;
		Entry.Crate = Source.Crate;
		bool bToDeliver = false;
		bool bOnPad = false;
		ReadEntryTally(Manifest, Entry, bToDeliver, bOnPad);
		if (bToDeliver && !bOnPad)
		{
			Total += GetUndeliveredFee(Entry.CrateType, Fees);
		}
	}
	return static_cast<int32>(FMath::Clamp<int64>(Total, 0, MAX_int32));
}

void UCargoDeliveryComponent::TickTally()
{
	if (!Receipt.bOpen)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(TallyTimerHandle);
		}
		return;
	}

	const int32 OnPadBefore = Receipt.CountOnPad();
	if (UpdateTally())
	{
		const int32 OnPadNow = Receipt.CountOnPad();
		if (OnPadNow != OnPadBefore)
		{
			UE_LOG(LogArrival, Log, TEXT("Delivery %d/%d on the pad."), OnPadNow, Receipt.CountToDeliver());
		}
		MarkReceiptChanged();
	}
}

void UCargoDeliveryComponent::FreezeReceipt(const FString& How)
{
	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(TallyTimerHandle);
	}
	if (Receipt.bFrozen)
	{
		return;
	}

	// One last count, then the outcomes
	UpdateTally();

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const FDeliveryFees Fees = GetDeliveryFees();
	int32 TotalFees = 0;
	for (FDeliveryReceiptEntry& Entry : Receipt.Entries)
	{
		const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
		const FCargoManifestEntry* Source = Manifest ? Manifest->FindEntry(Entry.ManifestId) : nullptr;

		if (Entry.bToDeliver && Entry.bOnPad)
		{
			Entry.Outcome = EDeliveryOutcome::Delivered;
			Entry.bLate = Receipt.bSlotExpired && !Entry.bOnPadAtExpiry;
		}
		else if (Entry.bToDeliver)
		{
			Entry.Outcome = EDeliveryOutcome::Undelivered;
			Entry.FeeCharged = GetUndeliveredFee(Entry.CrateType, Fees);
			if (Director && Entry.FeeCharged > 0)
			{
				const FText Reason = FText::Format(LOCTEXT("UndeliveredFee", "Undelivered: {0} (returned to sender)"),
					FText::FromString(TTMDeliveryHelpers::DeliveryEntryLabel(Entry)));
				Director->RecordFee(EMissionPhase::CargoUnload, Reason, Entry.FeeCharged, EMissionFeeCategory::CargoLosses);
				TotalFees += Entry.FeeCharged;
			}
		}
		else if (Source && Source->bLost)
		{
			Entry.Outcome = EDeliveryOutcome::Lost;
		}
		else
		{
			Entry.Outcome = EDeliveryOutcome::Forfeited;
		}
	}

	Receipt.bOpen = false;
	Receipt.bFrozen = true;
	Receipt.SignedBy = PendingSignerName;
	Receipt.FrozenHow = How;
	Receipt.FrozenServerTime = GetNow();
	Receipt.SlotSecondsLeftAtFreeze = Receipt.bSlotTimed ? static_cast<float>(SlotSeconds - (GetNow() - UnloadStartServerTime)) : 0.0f;

	UE_LOG(LogArrival, Log, TEXT("Receipt frozen (%s): %s; undelivered fees %d."), *How, *BuildReceiptLine(this), TotalFees);

	// Stage 14c: a passenger travelling with a crate learns its fate now ("Splendid!" or Furious). Before the change
	// broadcast: a skipped unload (FreezeSkippedUnload, a jump straight to Payout) builds the payout summary from that
	// broadcast, and it must already carry his mood and results note. A skipped unload's crate is Undelivered: Furious.
	if (UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this))
	{
		Passengers->SettleFreightAtReceipt(Receipt);
	}
	MarkReceiptChanged();
}

void UCargoDeliveryComponent::FreezeSkippedUnload()
{
	bSkipFreezeQueued = false;
	UWorld* World = GetWorld();
	if (!World || Receipt.bFrozen || Receipt.bOpen)
	{
		return;
	}

	// The manifest may still be closing this frame (a jump from Boarding): wait a tick
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (Manifest && Manifest->GetManifest().bOpen)
	{
		bSkipFreezeQueued = true;
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UCargoDeliveryComponent::FreezeSkippedUnload));
		return;
	}

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	BuildEntriesFromManifest();
	SlotSeconds = 0.0f;
	Receipt.bSlotTimed = false;
	FreezeReceipt(FString::Printf(TEXT("Cargo Unload skipped (jumped to %s)"), *TTMDeliveryHelpers::DeliveryPhaseName(Phase)));

	if (Phase == EMissionPhase::Refuel || Phase == EMissionPhase::Payout)
	{
		RemoveDeliveredCrates();
	}
}

void UCargoDeliveryComponent::RemoveDeliveredCrates()
{
	if (bDeliveredRemoved || !Receipt.bFrozen)
	{
		return;
	}
	bDeliveredRemoved = true;

	UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (!Manifest)
	{
		return;
	}

	int32 Count = 0;
	for (const FDeliveryReceiptEntry& Entry : Receipt.Entries)
	{
		if (Entry.Outcome == EDeliveryOutcome::Delivered && Manifest->RemoveDeliveredCrate(Entry.Crate))
		{
			++Count;
		}
	}
	UE_LOG(LogArrival, Log, TEXT("Depot crew took %d delivered crate(s) away."), Count);
}

// ---------------------------------------------------------------------------------------------------------------
// Server: sign-off and debug

bool UCargoDeliveryComponent::TrySignDelivery(APlayerController* User, const UObject* WorldContextObject, const TCHAR* Source, FString& OutMessage)
{
	UCargoDeliveryComponent* Delivery = Get(WorldContextObject);
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Delivery || !Director || !Delivery->HasServerAuthority())
	{
		OutMessage = TEXT("[Mission] Nothing to sign: no delivery on this server.");
		return false;
	}
	if (Director->GetCurrentPhase() != EMissionPhase::CargoUnload || !Delivery->Receipt.bOpen)
	{
		OutMessage = (Director->IsTurnaround() && Delivery->Receipt.bFrozen)
			? FString(TEXT("[Cargo] The freight is already signed for."))
			: FString::Printf(TEXT("[Mission] Nothing to sign for: deliveries are signed during %s (now %s)."),
				*Director->GetPhaseNameForRun(EMissionPhase::CargoUnload).ToString(), *Director->GetPhaseNameForRun(Director->GetCurrentPhase()).ToString());
		return false;
	}

	Delivery->UpdateTally();
	const int32 Undelivered = Delivery->CountStillToDeliver();
	const APlayerState* PlayerState = User ? User->PlayerState : nullptr;
	const FString Signer = PlayerState ? PlayerState->GetPlayerName() : FString(TEXT("the crew"));

	// Stage 14b (Docs/MixedRuns_Plan.md rule 3): in the Turnaround the signature freezes the receipt and stops the dock
	// clock (no dock fee after it) but does not end the phase: the run moves on when shore leave is done too (rule 5).
	// The depot crew takes the delivered crates at once (Should), so the berth is clear for the round-up.
	if (Director->IsTurnaround())
	{
		Delivery->PendingSignerName = Signer;
		Delivery->FreezeReceipt(FString::Printf(TEXT("signed by %s in the Turnaround"), *Signer));
		Delivery->PendingSignerName.Reset();
		Director->StopPhaseTimer(TEXT("freight signed"));
		Delivery->RemoveDeliveredCrates();
		UE_LOG(LogArrival, Log, TEXT("%s signed for delivery in the Turnaround (%s)%s."), *Signer, Source ? Source : TEXT("?"),
			Undelivered > 0 ? *FString::Printf(TEXT(" with %d undelivered"), Undelivered) : TEXT(""));
		UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(WorldContextObject);
		if (Shore)
		{
			Shore->TryFinishTurnaround(true);
		}
		const bool bShoreDone = Shore && Shore->IsShoreHalfDone();
		OutMessage = Undelivered > 0
			? FString::Printf(TEXT("[Cargo] Signed with %d undelivered: returned to sender.%s"), Undelivered, bShoreDone ? TEXT("") : TEXT(" Now the round-up."))
			: FString::Printf(TEXT("[Cargo] Freight signed. %s"), bShoreDone ? TEXT("Refuel and go!") : TEXT("Now get the passengers back aboard."));
		return true;
	}

	// The freeze reads the signer when the director leaves Cargo Unload
	Delivery->PendingSignerName = Signer;
	const bool bAdvanced = Director->AdvancePhase();
	Delivery->PendingSignerName.Reset();

	if (!bAdvanced)
	{
		OutMessage = TEXT("[Mission] Could not sign: the mission did not move on.");
		return false;
	}

	UE_LOG(LogArrival, Log, TEXT("%s signed for delivery (%s)%s."), *Signer, Source ? Source : TEXT("?"),
		Undelivered > 0 ? *FString::Printf(TEXT(" with %d undelivered"), Undelivered) : TEXT(""));
	OutMessage = Undelivered > 0
		? FString::Printf(TEXT("[Cargo] Signed with %d undelivered: returned to sender."), Undelivered)
		: FString(TEXT("[Cargo] Signed for delivery. Gibby thanks you for flying Gopher Spacelines!"));
	return true;
}

int32 UCargoDeliveryComponent::RecountStillToDeliverNow()
{
	if (HasServerAuthority() && Receipt.bOpen && UpdateTally())
	{
		MarkReceiptChanged();
	}
	return CountStillToDeliver();
}

bool UCargoDeliveryComponent::DebugMoveCrateToZone(const FString& IdOrAll, FString& OutMessage)
{
	if (!HasServerAuthority())
	{
		OutMessage = TEXT("CargoToZone: server only.");
		return false;
	}

	const ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	if (!LaunchSequence || !LaunchSequence->IsExteriorDepot())
	{
		OutMessage = TEXT("CargoToZone: the ship is not docked at the depot (the pad is not there). Use DockNow or MissionJump CargoUnload.");
		return false;
	}

	ADeliveryZone* Zone = GetFirstZone();
	if (!Zone)
	{
		OutMessage = TEXT("CargoToZone: no ADeliveryZone in the level.");
		return false;
	}

	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (!Manifest || Manifest->GetManifest().Entries.Num() == 0)
	{
		OutMessage = TEXT("CargoToZone: the manifest is empty.");
		return false;
	}

	const bool bAll = IdOrAll.Equals(TEXT("All"), ESearchCase::IgnoreCase);
	TArray<const FCargoManifestEntry*> Targets;
	for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
	{
		const bool bAvailable = Entry.Crate && !Entry.bRemoved && !Entry.bLost && !Entry.bDelivered;
		if (bAll)
		{
			if (bAvailable && Entry.bAboard)
			{
				Targets.Add(&Entry);
			}
		}
		else if (Entry.ManifestId.ToString().Equals(IdOrAll, ESearchCase::IgnoreCase))
		{
			if (!bAvailable)
			{
				OutMessage = FString::Printf(TEXT("CargoToZone: %s is not available (removed, lost or delivered)."), *Entry.ManifestId.ToString());
				return false;
			}
			Targets.Add(&Entry);
		}
	}

	if (Targets.Num() == 0)
	{
		OutMessage = bAll ? TEXT("CargoToZone: no crate aboard to move.") : FString::Printf(TEXT("CargoToZone: no crate %s on the manifest."), *IdOrAll);
		return false;
	}

	TArray<FString> Moved;
	for (int32 Index = 0; Index < Targets.Num(); ++Index)
	{
		AActor* Crate = Targets[Index]->Crate;
		if (UCargoItemComponent* Item = Crate->FindComponentByClass<UCargoItemComponent>())
		{
			// The teleport and the landing must not dent it
			Item->SuppressImpactsFor(1.5f);
		}
		TTMCargoCrateBridge::ResetCrate(Crate, Zone->GetDebugDropTransform(Index, Targets.Num()));
		Moved.Add(Targets[Index]->ManifestId.ToString());
	}

	if (Receipt.bOpen)
	{
		UpdateTally();
		MarkReceiptChanged();
	}

	OutMessage = FString::Printf(TEXT("CargoToZone: %s on the pad."), *FString::Join(Moved, TEXT(", ")));
	return true;
}

FDeliveryFees UCargoDeliveryComponent::GetDeliveryFees() const
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UMissionTemplate* Template = (GameMode && Director) ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr;
	return Template ? Template->DeliveryFees : FDeliveryFees();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: zones

const TArray<TWeakObjectPtr<ADeliveryZone>>& UCargoDeliveryComponent::GetZones()
{
	// Search once per mission (also when nothing was found); again only if a cached zone went away
	bool bStale = !bZonesSearched;
	for (const TWeakObjectPtr<ADeliveryZone>& Zone : CachedZones)
	{
		bStale |= !Zone.IsValid();
	}

	if (bStale)
	{
		bZonesSearched = true;
		CachedZones.Reset();
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ADeliveryZone> It(World); It; ++It)
			{
				CachedZones.Add(*It);
			}
		}
	}
	return CachedZones;
}

ADeliveryZone* UCargoDeliveryComponent::GetFirstZone()
{
	for (const TWeakObjectPtr<ADeliveryZone>& Zone : GetZones())
	{
		if (Zone.IsValid())
		{
			return Zone.Get();
		}
	}
	return nullptr;
}

bool UCargoDeliveryComponent::IsPointInAnyZone(const FVector& WorldPoint)
{
	for (const TWeakObjectPtr<ADeliveryZone>& Zone : GetZones())
	{
		if (Zone.IsValid() && Zone->ContainsPoint(WorldPoint))
		{
			return true;
		}
	}
	return false;
}

void UCargoDeliveryComponent::MarkReceiptChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnReceiptChanged.Broadcast();
}

void UCargoDeliveryComponent::OnRep_Receipt()
{
	OnReceiptChanged.Broadcast();
}

#undef LOCTEXT_NAMESPACE
