// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/CargoManifestComponent.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/HoldVolume.h"
#include "EVA/EvaTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Preflight/ShipMotionBridge.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CargoManifest"

DEFINE_LOG_CATEGORY(LogCargo);

namespace TTMCargoOversizeLocal
{
	/** Stage 14d: the level's oversize items (manifest items whose crate type has bIsOversize), in iterator order. */
	void GatherOversizeItems(UWorld* World, TArray<UCargoItemComponent*>& OutItems)
	{
		if (!World)
		{
			return;
		}
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			UCargoItemComponent* Item = *It ? It->FindComponentByClass<UCargoItemComponent>() : nullptr;
			if (Item && Item->bCountsOnManifest && Item->CrateType && Item->CrateType->bIsOversize)
			{
				OutItems.Add(Item);
			}
		}
	}

	/** "Tuba" matches DA_CrateType_OversizeTuba or the display name "Tuba case" (case-insensitive, part of the name). */
	bool OversizeItemMatches(const UCargoItemComponent* Item, const FString& Which)
	{
		return Item && Item->CrateType && !Which.IsEmpty()
			&& (Item->CrateType->GetName().Contains(Which, ESearchCase::IgnoreCase)
				|| Item->CrateType->GetDisplayNameOrAssetName().ToString().Contains(Which, ESearchCase::IgnoreCase));
	}

	FString OversizeItemNames(const TArray<UCargoItemComponent*>& Items)
	{
		TArray<FString> Names;
		for (const UCargoItemComponent* Item : Items)
		{
			Names.Add(Item->CrateType->GetDisplayNameOrAssetName().ToString());
		}
		return Names.Num() > 0 ? FString::Join(Names, TEXT(", ")) : FString(TEXT("none placed"));
	}
}

UCargoManifestComponent::UCargoManifestComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UCargoManifestComponent* UCargoManifestComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UCargoManifestComponent>() : nullptr;
}

void UCargoManifestComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UCargoManifestComponent, Manifest);
}

void UCargoManifestComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
	if (!Director)
	{
		UE_LOG(LogCargo, Error, TEXT("Cargo manifest: no mission director on %s; the manifest will never open."), *GetNameSafe(GetOwner()));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &UCargoManifestComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &UCargoManifestComponent::HandlePhaseChanged);

	UE_LOG(LogCargo, Log, TEXT("Cargo manifest ready (crate reset path: %s)."),
		TTMCargoCrateBridge::UsesCargoCrateClass() ? TEXT("ACargoCrate::ResetToTransform") : TEXT("generic teleport fallback, ACargoCrate header not found"));
}

void UCargoManifestComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HoldCheckTimerHandle);
		World->GetTimerManager().ClearTimer(ResetSettleTimerHandle);
	}

	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UCargoManifestComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UCargoManifestComponent::HandlePhaseChanged);
	}

	Super::EndPlay(EndPlayReason);
}

bool UCargoManifestComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission hooks

void UCargoManifestComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ResetForNewMission(RunType);
}

void UCargoManifestComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	// Leaving Boarding by any route (button, MissionNext, MissionJump, Complete) closes the manifest
	if (Manifest.bOpen && NewPhase != EMissionPhase::Boarding)
	{
		CloseManifest(UMissionDirectorComponent::Get(this));
	}

	if (NewPhase == EMissionPhase::Boarding)
	{
		if (Manifest.bClosed)
		{
			UE_LOG(LogCargo, Log, TEXT("Back in Boarding: the manifest stays closed until the next MissionStart (no second forfeits)."));
		}
		else if (!Manifest.bOpen)
		{
			OpenManifest();
		}
	}

	if (NewPhase == EMissionPhase::Launch)
	{
		RemoveLeftBehindCrates();
	}
}

void UCargoManifestComponent::ResetForNewMission(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(HoldCheckTimerHandle);
	World->GetTimerManager().ClearTimer(ResetSettleTimerHandle);
	CachedHoldVolumes.Reset();
	CratesLockedAtReset.Reset();
	bWarnedNoHold = false;

	// Passenger runs carry only bags, cargo runs only crates, mixed runs both (Docs/PassengerRuns_Plan.md). Everything
	// still goes back to its placed spot; what the run does not carry then sits the run out with the ground crew.
	const bool bCarriesLuggage = RunType != EMissionRunType::Cargo;
	TArray<FString> HeldOutLabels;

	// Stage 14d (Docs/MixedRuns_Plan.md, "Oversized luggage"): a mixed run carries one of the level's oversize items, the
	// Oversize debug command's pick or a roll; the others (and all of them on other runs) sit out with the ground crew
	const AActor* OversizeChoice = nullptr;
	FString OversizeWhy;
	if (RunType == EMissionRunType::Mixed)
	{
		using namespace TTMCargoOversizeLocal;
		TArray<UCargoItemComponent*> OversizeItems;
		GatherOversizeItems(World, OversizeItems);
		if (OversizeItems.Num() > 0)
		{
			UCargoItemComponent* const* Forced = ForcedOversize.IsEmpty() ? nullptr
				: OversizeItems.FindByPredicate([this](const UCargoItemComponent* Item) { return OversizeItemMatches(Item, ForcedOversize); });
			const UCargoItemComponent* Chosen = Forced ? *Forced : OversizeItems[FMath::RandRange(0, OversizeItems.Num() - 1)];
			OversizeChoice = Chosen->GetOwner();
			OversizeWhy = Forced ? FString::Printf(TEXT("forced by Oversize %s"), *ForcedOversize)
				: FString::Printf(TEXT("rolled from %d: %s%s"), OversizeItems.Num(), *OversizeItemNames(OversizeItems),
					ForcedOversize.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("; Oversize %s matches none"), *ForcedOversize));
		}
	}

	FCargoManifestState NewManifest;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Crate = *It;
		UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item)
		{
			continue;
		}

		// A crate locked (strapped) or sitting in the hold is unlocked and teleported in this one frame (the strap may be
		// released before or after this listener): the settle check redoes it next tick
		if (Item->bCountsOnManifest && !Item->IsRemovedByGroundCrew()
			&& (TTMShipMotionBridge::IsPropSecured(Crate) || IsPointInAnyHold(Item->GetCargoCentre())))
		{
			CratesLockedAtReset.Add(Crate);
		}

		// Back from the ground crew first (restores collision and physics), then onto the placed spot (releases holders)
		Item->SetRemovedByGroundCrew(false);
		TTMCargoCrateBridge::ResetCrate(Crate, Item->GetPlacedTransform());
		Item->ResetCondition();

		// Ship props (the cart, the fuel nozzle) reset with the crates but are never on the manifest
		const bool bLuggage = Item->CrateType && Item->CrateType->bIsLuggage;
		if (!Item->bCountsOnManifest)
		{
			continue;
		}

		// Stage 14a (Docs/MixedRuns_Plan.md, "The level"): one level holds both kits, so a manifest item this run does not
		// carry (crates on a passenger run, bags on a cargo run) goes to the ground crew: hidden, no collision, on its
		// placed spot, until a MissionStart that carries it. Clients and late joiners see it gone through the item's
		// replicated removal flag.
		// Switch-on S3: an item's own run-type mask (C-02 in Lvl_PassengerRun: cargo runs only) wins over its kind
		if (!Item->IsCarriedOnRun(RunType))
		{
			Item->SetRemovedByGroundCrew(true);
			HeldOutLabels.Add(FString::Printf(TEXT("%s (%s%s)"), *Item->ManifestId.ToString(), *Crate->GetName(),
				Item->RunTypeMask != 0 ? TEXT(", not on this run type") : TEXT("")));
			continue;
		}
		if (Item->CrateType && Item->CrateType->bIsOversize && Crate != OversizeChoice)
		{
			Item->SetRemovedByGroundCrew(true);
			HeldOutLabels.Add(FString::Printf(TEXT("%s (%s, oversize, not this run's)"), *Item->ManifestId.ToString(), *Crate->GetName()));
			continue;
		}

		if (NewManifest.Entries.ContainsByPredicate([Item](const FCargoManifestEntry& Existing) { return Existing.ManifestId == Item->ManifestId; }))
		{
			UE_LOG(LogCargo, Warning, TEXT("Two crates share manifest id %s (%s); give each placed crate its own id."),
				*Item->ManifestId.ToString(), *Crate->GetName());
		}

		FCargoManifestEntry& Entry = NewManifest.Entries.AddDefaulted_GetRef();
		Entry.ManifestId = Item->ManifestId;
		Entry.CrateType = Item->CrateType;
		Entry.Crate = Crate;
		if (bLuggage)
		{
			Entry.LuggageOwnerName = UPassengerManifestComponent::FindRosterShortName(this, RunType, Item->OwnerPassengerId);
		}
		else if (bCarriesLuggage)
		{
			// Stage 14c: a mixed run's crate a passenger travels with (the roster's FreightId) reads as his, like a bag
			Entry.LuggageOwnerName = UPassengerManifestComponent::FindFreightOwnerShortName(this, RunType, Item->ManifestId);
		}
	}

	NewManifest.Entries.Sort([](const FCargoManifestEntry& A, const FCargoManifestEntry& B)
	{
		return A.ManifestId.ToString() < B.ManifestId.ToString();
	});

	Manifest = MoveTemp(NewManifest);
	UpdateAboardFlags();
	bFreightLabelMeshMissing = false;

	if (CratesLockedAtReset.Num() > 0)
	{
		ResetSettleTimerHandle = World->GetTimerManager().SetTimerForNextTick(this, &UCargoManifestComponent::CheckCratesSettledAfterReset);
	}

	TArray<FString> Labels;
	for (const FCargoManifestEntry& Entry : Manifest.Entries)
	{
		Labels.Add(GetEntryLabel(Entry));
	}
	UE_LOG(LogCargo, Log, TEXT("New manifest: %d crate(s)%s%s"), Manifest.Entries.Num(),
		Labels.Num() > 0 ? TEXT(": ") : TEXT(""), *FString::Join(Labels, TEXT(", ")));
	if (const FCargoManifestEntry* Oversize = Manifest.Entries.FindByPredicate([](const FCargoManifestEntry& Entry) { return IsOversizeEntry(Entry); }))
	{
		UE_LOG(LogCargo, Log, TEXT("Oversize luggage this run: %s (%s)."), *GetEntryLabel(*Oversize), *OversizeWhy);
	}
	if (HeldOutLabels.Num() > 0)
	{
		UE_LOG(LogCargo, Log, TEXT("Not on this %s run, held by the ground crew: %s."),
			*UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString(), *FString::Join(HeldOutLabels, TEXT(", ")));
	}

	MarkManifestChanged();
}

void UCargoManifestComponent::CheckCratesSettledAfterReset()
{
	// A body switched from locked (kinematic) to simulated and teleported in the same frame can keep its old physics
	// state for a step: put each crate that was locked or aboard on its placed spot once more, now that it simulates
	TArray<FString> Lines;
	for (const TWeakObjectPtr<AActor>& Weak : CratesLockedAtReset)
	{
		AActor* Crate = Weak.Get();
		const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item || Item->IsRemovedByGroundCrew() || TTMCargoCrateBridge::IsCrateHeld(Crate))
		{
			continue;
		}

		const double Off = FVector::Dist(Crate->GetActorLocation(), Item->GetPlacedTransform().GetLocation());
		TTMCargoCrateBridge::ResetCrate(Crate, Item->GetPlacedTransform());
		Lines.Add(FString::Printf(TEXT("%s %.0f cm off%s"), *Crate->GetName(), Off, TTMShipMotionBridge::IsPropSecured(Crate) ? TEXT(", STILL LOCKED") : TEXT("")));
	}
	CratesLockedAtReset.Reset();

	if (Lines.Num() > 0)
	{
		UE_LOG(LogCargo, Log, TEXT("Crates that were aboard or locked at MissionStart put back on their spots again: %s."), *FString::Join(Lines, TEXT(", ")));
	}
	if (UpdateAboardFlags())
	{
		MarkManifestChanged();
	}
}

void UCargoManifestComponent::OpenManifest()
{
	Manifest.bOpen = true;
	UpdateAboardFlags();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(HoldCheckTimerHandle, this, &UCargoManifestComponent::TickHoldCheck,
			FMath::Max(0.05f, HoldCheckInterval), true);
	}

	UE_LOG(LogCargo, Log, TEXT("Manifest open: loading, %d/%d aboard."), Manifest.CountAboard(), Manifest.Entries.Num());
	MarkManifestChanged();
}

void UCargoManifestComponent::CloseManifest(UMissionDirectorComponent* Director)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HoldCheckTimerHandle);
	}

	// One last count, then freeze
	UpdateAboardFlags();
	Manifest.bOpen = false;
	Manifest.bClosed = true;

	for (FCargoManifestEntry& Entry : Manifest.Entries)
	{
		if (Entry.bAboard || Entry.bForfeited)
		{
			continue;
		}

		// At most once per crate per mission: bForfeited is only cleared by MissionStart
		Entry.bForfeited = true;

		const int32 Fee = Entry.CrateType ? Entry.CrateType->ForfeitFee : 0;
		if (!Entry.CrateType)
		{
			UE_LOG(LogCargo, Warning, TEXT("Forfeited crate %s has no crate type: fee 0."), *Entry.ManifestId.ToString());
		}

		if (Director && IsLuggageEntry(Entry))
		{
			// A bag not in the rack: "Lost luggage: L-04 Fitch's trunk (left at the gate)"
			Director->RecordFee(EMissionPhase::Boarding,
				FText::Format(LOCTEXT("LostLuggageReason", "Lost luggage: {0} (left at the gate)"), FText::FromString(GetEntryLabel(Entry))),
				Fee, EMissionFeeCategory::Passengers);
		}
		else if (Director)
		{
			Director->RecordFee(EMissionPhase::Boarding,
				FText::Format(LOCTEXT("ForfeitReason", "Forfeited cargo: {0} (left on dock)"), FText::FromString(GetEntryLabel(Entry))),
				Fee, EMissionFeeCategory::CargoLosses);
		}
		else
		{
			UE_LOG(LogCargo, Error, TEXT("Forfeited crate %s but there is no mission director to charge the fee."), *Entry.ManifestId.ToString());
		}
	}

	UE_LOG(LogCargo, Log, TEXT("Manifest closed: %d/%d aboard."), Manifest.CountAboard(), Manifest.Entries.Num());
	MarkManifestChanged();
}

void UCargoManifestComponent::RemoveLeftBehindCrates()
{
	bool bChanged = false;
	for (FCargoManifestEntry& Entry : Manifest.Entries)
	{
		if (!Entry.bForfeited || Entry.bRemoved)
		{
			continue;
		}

		AActor* Crate = Entry.Crate;
		UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (Item)
		{
			// Release any holder where it stands, then the ground crew takes it away
			TTMCargoCrateBridge::ResetCrate(Crate, Crate->GetActorTransform());
			Item->SetRemovedByGroundCrew(true);
		}

		Entry.bRemoved = true;
		bChanged = true;
		UE_LOG(LogCargo, Log, TEXT("Ground crew took %s back (left behind at Launch)."), *GetEntryLabel(Entry));
	}

	if (bChanged)
	{
		MarkManifestChanged();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: hold check

void UCargoManifestComponent::TickHoldCheck()
{
	if (!Manifest.bOpen)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(HoldCheckTimerHandle);
		}
		return;
	}

	if (UpdateAboardFlags())
	{
		MarkManifestChanged();
	}
}

bool UCargoManifestComponent::UpdateAboardFlags()
{
	// Ship layout section 18: the LUGGAGE rack stands in the hold. When a volume is ticked as the rack, a bag is "in the
	// rack" only inside it (a bag on the hold floor is aboard but loose); without one, any hold volume is the rack.
	TArray<const AHoldVolume*, TInlineAllocator<4>> RackVolumes;
	for (const TWeakObjectPtr<AHoldVolume>& Hold : GetHoldVolumes())
	{
		if (Hold.IsValid() && Hold->IsLuggageRack())
		{
			RackVolumes.Add(Hold.Get());
		}
	}

	bool bChanged = false;
	for (FCargoManifestEntry& Entry : Manifest.Entries)
	{
		const AActor* Crate = Entry.Crate;
		const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;

		// Centre of the crate's bounds inside the hold; it may be moving or held
		const bool bAvailable = Item && !Item->IsRemovedByGroundCrew();
		const bool bLuggage = IsLuggageEntry(Entry);
		const bool bInAnyHold = bAvailable && IsPointInAnyHold(Item->GetCargoCentre());
		bool bNowInHold = bInAnyHold;
		if (bLuggage && bInAnyHold && RackVolumes.Num() > 0)
		{
			const FVector Centre = Item->GetCargoCentre();
			bNowInHold = RackVolumes.ContainsByPredicate([&Centre](const AHoldVolume* Rack) { return Rack->ContainsPoint(Centre); });
		}

		// Bags (Docs/PassengerRuns_Plan.md, stage 7): in the LUGGAGE rack (a hold volume) = aboard and stowed; anywhere
		// else inside the ship interior = aboard but loose (it slides at launch, but is never forfeited). Passenger levels
		// have no cargo-hold volume, so the cabin floor must count. Crates still need the hold.
		bool bNowAboard = bInAnyHold;
		if (!bNowAboard && bAvailable && bLuggage)
		{
			bool bKnown = false;
			bNowAboard = TTMShipMotionBridge::IsPointInShip(this, Item->GetCargoCentre(), bKnown) && bKnown;
		}

		if (bNowInHold != Entry.bInHold)
		{
			Entry.bInHold = bNowInHold;
			bChanged = true;
		}
		if (bNowAboard != Entry.bAboard)
		{
			Entry.bAboard = bNowAboard;
			bChanged = true;
			// Log level while loading (a crate leaving the hold then is a forfeit in the making), Verbose otherwise
			if (Manifest.bOpen)
			{
				UE_LOG(LogCargo, Log, TEXT("%s %s the hold (centre %s)."), *GetEntryLabel(Entry), bNowAboard ? TEXT("entered") : TEXT("left"),
					Item ? *Item->GetCargoCentre().ToCompactString() : TEXT("?"));
			}
			else
			{
				UE_LOG(LogCargo, Verbose, TEXT("%s %s the hold."), *GetEntryLabel(Entry), bNowAboard ? TEXT("entered") : TEXT("left"));
			}
		}
	}
	return bChanged;
}

const TArray<TWeakObjectPtr<AHoldVolume>>& UCargoManifestComponent::GetHoldVolumes()
{
	CachedHoldVolumes.RemoveAll([](const TWeakObjectPtr<AHoldVolume>& Hold) { return !Hold.IsValid(); });

	if (CachedHoldVolumes.Num() == 0)
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AHoldVolume> It(World); It; ++It)
			{
				CachedHoldVolumes.Add(*It);
			}
		}

		if (CachedHoldVolumes.Num() == 0 && !bWarnedNoHold && Manifest.Entries.Num() > 0)
		{
			bWarnedNoHold = true;
			UE_LOG(LogCargo, Warning, TEXT("The level has no AHoldVolume: no crate can count as aboard."));
		}
	}

	return CachedHoldVolumes;
}

bool UCargoManifestComponent::IsPointInAnyHold(const FVector& WorldPoint)
{
	for (const TWeakObjectPtr<AHoldVolume>& Hold : GetHoldVolumes())
	{
		if (Hold.IsValid() && Hold->ContainsPoint(WorldPoint))
		{
			return true;
		}
	}
	return false;
}

void UCargoManifestComponent::MarkManifestChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	RefreshFreightLabels();
	OnManifestChanged.Broadcast();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: debug commands

bool UCargoManifestComponent::ResolveDebugTargets(const FString& IdOrAll, TArray<int32>& OutIndices, FString& OutMessage) const
{
	const FString Trimmed = IdOrAll.TrimStartAndEnd();
	if (Manifest.Entries.Num() == 0)
	{
		OutMessage = TEXT("the manifest is empty (start a Cargo mission with MissionStart Cargo, and check the crates have a Cargo Item component).");
		return false;
	}

	TArray<FString> Ids;
	for (const FCargoManifestEntry& Entry : Manifest.Entries)
	{
		Ids.Add(Entry.ManifestId.ToString());
	}

	if (Trimmed.IsEmpty())
	{
		OutMessage = FString::Printf(TEXT("give a crate id or All. Manifest: %s"), *FString::Join(Ids, TEXT(", ")));
		return false;
	}

	if (Trimmed.Equals(TEXT("All"), ESearchCase::IgnoreCase))
	{
		for (int32 Index = 0; Index < Manifest.Entries.Num(); ++Index)
		{
			OutIndices.Add(Index);
		}
		return true;
	}

	const int32 Found = Manifest.Entries.IndexOfByPredicate([&Trimmed](const FCargoManifestEntry& Entry)
	{
		return Entry.ManifestId.ToString().Equals(Trimmed, ESearchCase::IgnoreCase);
	});

	if (Found == INDEX_NONE)
	{
		OutMessage = FString::Printf(TEXT("no crate '%s' on the manifest. Manifest: %s"), *Trimmed, *FString::Join(Ids, TEXT(", ")));
		return false;
	}

	OutIndices.Add(Found);
	return true;
}

bool UCargoManifestComponent::DebugMoveCrateToHold(const FString& IdOrAll, FString& OutMessage)
{
	if (!HasServerAuthority())
	{
		OutMessage = TEXT("server only.");
		return false;
	}

	TArray<int32> Indices;
	if (!ResolveDebugTargets(IdOrAll, Indices, OutMessage))
	{
		return false;
	}

	// The cargo hold, not the LUGGAGE rack (both are hold volumes in Lvl_PassengerRun); the rack only if it is all there is
	const AHoldVolume* Hold = nullptr;
	for (const TWeakObjectPtr<AHoldVolume>& Candidate : GetHoldVolumes())
	{
		if (Candidate.IsValid() && (!Hold || (Hold->IsLuggageRack() && !Candidate->IsLuggageRack())))
		{
			Hold = Candidate.Get();
		}
	}
	if (!Hold)
	{
		OutMessage = TEXT("the level has no Hold Volume.");
		return false;
	}

	TArray<FString> Moved;
	TArray<FString> Skipped;
	for (const int32 Index : Indices)
	{
		const FCargoManifestEntry& Entry = Manifest.Entries[Index];
		const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item || Item->IsRemovedByGroundCrew())
		{
			Skipped.Add(FString::Printf(TEXT("%s (removed)"), *Entry.ManifestId.ToString()));
			continue;
		}

		// One slot per manifest entry so crates don't land on each other
		TTMCargoCrateBridge::ResetCrate(Entry.Crate, Hold->GetDebugDropTransform(Index, Manifest.Entries.Num()));
		Moved.Add(Entry.ManifestId.ToString());
	}

	// Count right away instead of waiting for the next check
	if (Manifest.bOpen && UpdateAboardFlags())
	{
		MarkManifestChanged();
	}

	OutMessage = FString::Printf(TEXT("moved into the hold: %s%s%s"),
		Moved.Num() > 0 ? *FString::Join(Moved, TEXT(", ")) : TEXT("none"),
		Skipped.Num() > 0 ? *FString::Printf(TEXT("; skipped %s"), *FString::Join(Skipped, TEXT(", "))) : TEXT(""),
		Manifest.bClosed ? TEXT(" (manifest closed: counts unchanged)") : TEXT(""));
	return Moved.Num() > 0;
}

bool UCargoManifestComponent::DebugMoveCrateToDock(const FString& IdOrAll, FString& OutMessage)
{
	if (!HasServerAuthority())
	{
		OutMessage = TEXT("server only.");
		return false;
	}

	TArray<int32> Indices;
	if (!ResolveDebugTargets(IdOrAll, Indices, OutMessage))
	{
		return false;
	}

	TArray<FString> Moved;
	TArray<FString> Skipped;
	for (const int32 Index : Indices)
	{
		const FCargoManifestEntry& Entry = Manifest.Entries[Index];
		const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item || Item->IsRemovedByGroundCrew())
		{
			Skipped.Add(FString::Printf(TEXT("%s (removed)"), *Entry.ManifestId.ToString()));
			continue;
		}

		TTMCargoCrateBridge::ResetCrate(Entry.Crate, Item->GetPlacedTransform());
		Moved.Add(Entry.ManifestId.ToString());
	}

	if (Manifest.bOpen && UpdateAboardFlags())
	{
		MarkManifestChanged();
	}

	OutMessage = FString::Printf(TEXT("moved back to the dock: %s%s%s"),
		Moved.Num() > 0 ? *FString::Join(Moved, TEXT(", ")) : TEXT("none"),
		Skipped.Num() > 0 ? *FString::Printf(TEXT("; skipped %s"), *FString::Join(Skipped, TEXT(", "))) : TEXT(""),
		Manifest.bClosed ? TEXT(" (manifest closed: counts unchanged)") : TEXT(""));
	return Moved.Num() > 0;
}

bool UCargoManifestComponent::DebugForceOversize(const FString& Which, FString& OutMessage)
{
	using namespace TTMCargoOversizeLocal;

	if (!HasServerAuthority())
	{
		OutMessage = TEXT("server only.");
		return false;
	}
	TArray<UCargoItemComponent*> OversizeItems;
	GatherOversizeItems(GetWorld(), OversizeItems);
	const FString Arg = Which.TrimStartAndEnd();
	if (Arg.IsEmpty())
	{
		OutMessage = FString::Printf(TEXT("Oversize <Tuba|Clock|Canoe|Random>: in this level %s; now %s."), *OversizeItemNames(OversizeItems),
			ForcedOversize.IsEmpty() ? TEXT("rolled") : *FString::Printf(TEXT("forced to %s"), *ForcedOversize));
		return false;
	}
	if (Arg.Equals(TEXT("Random"), ESearchCase::IgnoreCase))
	{
		ForcedOversize.Reset();
		OutMessage = TEXT("Oversize: rolled again from the next MissionStart Mixed.");
		return true;
	}
	UCargoItemComponent* const* Found = OversizeItems.FindByPredicate([&Arg](const UCargoItemComponent* Item) { return OversizeItemMatches(Item, Arg); });
	if (!Found)
	{
		OutMessage = FString::Printf(TEXT("Oversize: no oversize item matches %s (in this level: %s)."), *Arg, *OversizeItemNames(OversizeItems));
		return false;
	}
	UCargoItemComponent* NewItem = *Found;
	AActor* NewCrate = NewItem->GetOwner();
	ForcedOversize = Arg;
	const FString NewName = NewItem->CrateType->GetDisplayNameOrAssetName().ToString();

	// This run: only a mixed run's Boarding (the manifest open) swaps the item now; later it waits for the next MissionStart
	FCargoManifestEntry* Entry = Manifest.Entries.FindByPredicate([](const FCargoManifestEntry& Candidate) { return IsOversizeEntry(Candidate); });
	if (!Entry)
	{
		OutMessage = FString::Printf(TEXT("Oversize: %s from the next MissionStart Mixed (none on this run's manifest)."), *NewName);
		return true;
	}
	if (Entry->Crate == NewCrate)
	{
		OutMessage = FString::Printf(TEXT("Oversize: %s is already this run's item (%s), and stays for the next MissionStart Mixed."), *NewName, *Entry->ManifestId.ToString());
		return true;
	}
	if (!Manifest.bOpen)
	{
		OutMessage = FString::Printf(TEXT("Oversize: %s from the next MissionStart Mixed (this run is past Boarding)."), *NewName);
		return true;
	}
	AActor* OldCrate = Entry->Crate;
	UCargoItemComponent* OldItem = OldCrate ? OldCrate->FindComponentByClass<UCargoItemComponent>() : nullptr;
	if (OldCrate && TTMShipMotionBridge::IsPropSecured(OldCrate))
	{
		OutMessage = FString::Printf(TEXT("Oversize: %s from the next MissionStart Mixed (unstrap %s to swap it now)."), *NewName, *GetEntryLabel(*Entry));
		return true;
	}
	if (OldItem)
	{
		// Out of any hands onto its own spot, then the ground crew takes it
		TTMCargoCrateBridge::ResetCrate(OldCrate, OldItem->GetPlacedTransform());
		OldItem->ResetCondition();
		OldItem->SetRemovedByGroundCrew(true);
	}
	NewItem->SetRemovedByGroundCrew(false);
	TTMCargoCrateBridge::ResetCrate(NewCrate, NewItem->GetPlacedTransform());
	NewItem->ResetCondition();

	const FString OldLabel = GetEntryLabel(*Entry);
	if (Entry->ManifestId != NewItem->ManifestId)
	{
		UE_LOG(LogCargo, Warning, TEXT("Oversize items %s and %s have different manifest ids: give all of them the same id (O-01), or the owner's freight link breaks."),
			*Entry->ManifestId.ToString(), *NewItem->ManifestId.ToString());
		Entry->ManifestId = NewItem->ManifestId;
		Entry->LuggageOwnerName = UPassengerManifestComponent::FindFreightOwnerShortName(this, EMissionRunType::Mixed, NewItem->ManifestId);
	}
	Entry->Crate = NewCrate;
	Entry->CrateType = NewItem->CrateType;
	UpdateAboardFlags();
	MarkManifestChanged();
	OutMessage = FString::Printf(TEXT("Oversize: %s is now %s, on the bag drop (and for the next MissionStart Mixed)."), *OldLabel, *GetEntryLabel(*Entry));
	UE_LOG(LogCargo, Log, TEXT("%s"), *OutMessage);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Queries and clients

const FCargoManifestEntry* UCargoManifestComponent::FindEntry(FName ManifestId) const
{
	return Manifest.Entries.FindByPredicate([ManifestId](const FCargoManifestEntry& Entry) { return Entry.ManifestId == ManifestId; });
}

const FCargoManifestEntry* UCargoManifestComponent::FindEntryForCrate(const AActor* Crate) const
{
	if (!Crate)
	{
		return nullptr;
	}
	return Manifest.Entries.FindByPredicate([Crate](const FCargoManifestEntry& Entry) { return Entry.Crate == Crate; });
}

bool UCargoManifestComponent::MarkCrateLost(const AActor* Crate)
{
	if (!HasServerAuthority() || !Crate)
	{
		return false;
	}

	FCargoManifestEntry* Entry = Manifest.Entries.FindByPredicate([Crate](const FCargoManifestEntry& Candidate) { return Candidate.Crate == Crate; });
	if (!Entry || Entry->bLost)
	{
		return false;
	}

	Entry->bLost = true;
	UE_LOG(LogCargo, Log, TEXT("%s marked lost (%d lost, %d/%d aboard)."), *GetEntryLabel(*Entry), Manifest.CountLost(), Manifest.CountAboard(), Manifest.Entries.Num());
	MarkManifestChanged();
	return true;
}

bool UCargoManifestComponent::RemoveDeliveredCrate(const AActor* Crate)
{
	if (!HasServerAuthority() || !Crate)
	{
		return false;
	}

	FCargoManifestEntry* Entry = Manifest.Entries.FindByPredicate([Crate](const FCargoManifestEntry& Candidate) { return Candidate.Crate == Crate; });
	if (!Entry || Entry->bDelivered)
	{
		return false;
	}

	AActor* MutableCrate = Entry->Crate;
	if (UCargoItemComponent* Item = MutableCrate ? MutableCrate->FindComponentByClass<UCargoItemComponent>() : nullptr)
	{
		// Release any holder where it stands, then the depot crew takes it away
		TTMCargoCrateBridge::ResetCrate(MutableCrate, MutableCrate->GetActorTransform());
		Item->SetRemovedByGroundCrew(true);
	}

	Entry->bDelivered = true;
	UE_LOG(LogCargo, Log, TEXT("Depot crew took %s away (delivered)."), *GetEntryLabel(*Entry));
	MarkManifestChanged();
	return true;
}

FString UCargoManifestComponent::GetEntryLabel(const FCargoManifestEntry& Entry)
{
	const FString TypeName = Entry.CrateType ? Entry.CrateType->GetDisplayNameOrAssetName().ToString() : FString(TEXT("(no type)"));

	// Bags read as the owner's: "L-04 Fitch's trunk"; stage 14c: so does a passenger's crate ("C-03 Vandersnoot's Fragile
	// crate")
	if (!Entry.LuggageOwnerName.IsEmpty())
	{
		// Stage 14d: an oversize item reads like a bag ("O-01 Kowalski's tuba case")
		return (IsLuggageEntry(Entry) || IsOversizeEntry(Entry))
			? FString::Printf(TEXT("%s %s's %s"), *Entry.ManifestId.ToString(), *Entry.LuggageOwnerName, *TypeName.ToLower())
			: FString::Printf(TEXT("%s %s's %s crate"), *Entry.ManifestId.ToString(), *Entry.LuggageOwnerName, *TypeName);
	}
	return FString::Printf(TEXT("%s %s"), *Entry.ManifestId.ToString(), *TypeName);
}

bool UCargoManifestComponent::IsLuggageEntry(const FCargoManifestEntry& Entry)
{
	return Entry.CrateType && Entry.CrateType->bIsLuggage;
}

bool UCargoManifestComponent::IsOversizeEntry(const FCargoManifestEntry& Entry)
{
	return Entry.CrateType && Entry.CrateType->bIsOversize;
}

FString UCargoManifestComponent::GetOwnedItemNoun(const FCargoManifestEntry* Entry)
{
	return (Entry && IsOversizeEntry(*Entry)) ? Entry->CrateType->GetDisplayNameOrAssetName().ToString().ToLower() : FString(TEXT("crate"));
}

void UCargoManifestComponent::OnRep_Manifest()
{
	RefreshFreightLabels();
	OnManifestChanged.Broadcast();
}

namespace TTMCargoFreightLocal
{
	const FName FreightLabelTag(TEXT("TTMFreightLabel"));
}

void UCargoManifestComponent::SetFreightOwnerName(FName CrateId, const FString& OwnerName)
{
	if (!HasServerAuthority())
	{
		return;
	}
	for (FCargoManifestEntry& Entry : Manifest.Entries)
	{
		if (Entry.ManifestId == CrateId && !IsLuggageEntry(Entry) && Entry.LuggageOwnerName != OwnerName)
		{
			Entry.LuggageOwnerName = OwnerName;
			UE_LOG(LogCargo, Log, TEXT("%s: freight owner %s."), *CrateId.ToString(), OwnerName.IsEmpty() ? TEXT("cleared") : *OwnerName);
			MarkManifestChanged();
			return;
		}
	}
}

void UCargoManifestComponent::RefreshFreightLabels()
{
	using namespace TTMCargoFreightLocal;

	for (const FCargoManifestEntry& Entry : Manifest.Entries)
	{
		AActor* Crate = Entry.Crate;
		USceneComponent* Root = Crate ? Crate->GetRootComponent() : nullptr;
		// Stage 14d: an oversize item wears its own OVERSIZE hang tag (UCargoItemComponent), not the freight label
		if (!Root || IsLuggageEntry(Entry) || IsOversizeEntry(Entry))
		{
			continue;
		}
		UStaticMeshComponent* Label = nullptr;
		TArray<UActorComponent*> Tagged = Crate->GetComponentsByTag(UStaticMeshComponent::StaticClass(), FreightLabelTag);
		if (Tagged.Num() > 0)
		{
			Label = Cast<UStaticMeshComponent>(Tagged[0]);
		}

		const bool bWanted = !Entry.LuggageOwnerName.IsEmpty();
		if (!bWanted)
		{
			if (Label)
			{
				Label->DestroyComponent();
			}
			continue;
		}
		if (Label || bFreightLabelMeshMissing)
		{
			continue;
		}
		// Docs/Art/Brief_Stage14c_Freight.md: one mesh with both faces' labels, its pivot the crate's (soft: no label
		// until pipeline-artist's mesh is imported; /Game/Art/FirstPlayable/Meshes is always cooked)
		UStaticMesh* Mesh = TTMEva::LoadEvaArt(TEXT("SM_Decal_FreightLabel"));
		if (!Mesh)
		{
			bFreightLabelMeshMissing = true;
			UE_LOG(LogCargo, Log, TEXT("%s is %s's freight; SM_Decal_FreightLabel is not imported yet, so no label."),
				*Entry.ManifestId.ToString(), *Entry.LuggageOwnerName);
			continue;
		}
		Label = NewObject<UStaticMeshComponent>(Crate, MakeUniqueObjectName(Crate, UStaticMeshComponent::StaticClass(), TEXT("FreightLabel")));
		Label->ComponentTags.Add(FreightLabelTag);
		Label->SetStaticMesh(Mesh);
		Label->SetMobility(EComponentMobility::Movable);
		Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Label->SetGenerateOverlapEvents(false);
		Label->SetCanEverAffectNavigation(false);
		Label->SetupAttachment(Root);
		// Built in metres for the 0.7 m crate: world scale 1 whatever the crate root's scale
		Label->SetUsingAbsoluteScale(true);
		Label->SetRelativeTransform(FTransform::Identity);
		Label->RegisterComponent();
		Crate->AddInstanceComponent(Label);
	}
}

#undef LOCTEXT_NAMESPACE
