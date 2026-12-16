// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/PreflightShipPart.h"
#include "Preflight/ShipMotionBridge.h"
#include "Mission/MissionDirectorComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "PreflightChecklist"

DEFINE_LOG_CATEGORY(LogPreflight);

namespace TTMChecklistHelpers
{
	/** Every item, in checklist order. */
	constexpr EPreflightItem AllChecklistItems[] = {
		EPreflightItem::Door, EPreflightItem::Straps, EPreflightItem::CartClamp, EPreflightItem::Gyro, EPreflightItem::FuelHose,
		EPreflightItem::SeatBelts
	};

	/** Phases after Pre-flight Checks in mission order (EMissionPhase is declared in mission order; Complete counts). */
	bool IsPhaseAfterPreflight(EMissionPhase Phase)
	{
		return static_cast<uint8>(Phase) > static_cast<uint8>(EMissionPhase::PreflightChecks);
	}

	const TCHAR* YesNoText(bool bValue)
	{
		return bValue ? TEXT("yes") : TEXT("no");
	}
}

UPreflightChecklistComponent::UPreflightChecklistComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UPreflightChecklistComponent* UPreflightChecklistComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UPreflightChecklistComponent>() : nullptr;
}

void UPreflightChecklistComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPreflightChecklistComponent, Checklist);
}

void UPreflightChecklistComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr;
	if (!Director)
	{
		UE_LOG(LogPreflight, Error, TEXT("Preflight checklist: no mission director on %s; the checklist will never open."), *GetNameSafe(GetOwner()));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &UPreflightChecklistComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &UPreflightChecklistComponent::HandlePhaseChanged);

	UE_LOG(LogPreflight, Log, TEXT("Preflight checklist ready (ship motion: %s; secure switch: %s)."),
		TTMShipMotionBridge::HasShipInteriorVolumeClass() ? TEXT("AShipInteriorVolume") : TEXT("logging fallback, AShipInteriorVolume header not found"),
		TTMShipMotionBridge::HasCrateSecureSwitch() ? TEXT("ACargoCrate::SetSecured") : TEXT("logging fallback, ACargoCrate::SetSecured not found"));
}

void UPreflightChecklistComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UPreflightChecklistComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UPreflightChecklistComponent::HandlePhaseChanged);
	}

	Super::EndPlay(EndPlayReason);
}

bool UPreflightChecklistComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UPreflightChecklistComponent::GetServerWorldSeconds(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return 0.0;
	}

	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission hooks

void UPreflightChecklistComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ResetForNewMission();
}

void UPreflightChecklistComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	const FString PhaseName = UMissionDirectorComponent::GetPhaseDisplayName(NewPhase).ToString();

	// Leaving Pre-flight Checks by any route reads the truth. Tracked with bOpen (not OldPhase): a MissionStart
	// during Pre-flight Checks resets first and then reports (Boarding, PreflightChecks), which must not snapshot.
	if (Checklist.bOpen && NewPhase != EMissionPhase::PreflightChecks)
	{
		TakeSnapshot(FString::Printf(TEXT("left Pre-flight Checks for %s"), *PhaseName));
	}
	else if (!Checklist.bSnapshotTaken && !Checklist.bOpen && TTMChecklistHelpers::IsPhaseAfterPreflight(NewPhase))
	{
		TakeSnapshot(FString::Printf(TEXT("entered %s without going through Pre-flight Checks"), *PhaseName));
	}

	if (NewPhase == EMissionPhase::PreflightChecks)
	{
		if (Checklist.bSnapshotTaken)
		{
			UE_LOG(LogPreflight, Log, TEXT("Back in Pre-flight Checks: the checklist stays closed until the next MissionStart (no second snapshot)."));
		}
		else if (!Checklist.bOpen)
		{
			Checklist.bOpen = true;
			UE_LOG(LogPreflight, Log, TEXT("Checklist open: %d item(s) to check and sign."), Checklist.Items.Num());
			MarkChecklistChanged();
		}
	}
}

void UPreflightChecklistComponent::ResetForNewMission()
{
	if (!HasServerAuthority())
	{
		return;
	}

	// Every part back to its start state (door open, straps off, clamp off, nozzle plugged, gyro off, key back)
	CachedParts.Reset();
	TArray<AActor*> Parts;
	GetShipParts(Parts);
	for (AActor* Part : Parts)
	{
		if (IPreflightShipPart* ShipPart = Cast<IPreflightShipPart>(Part))
		{
			ShipPart->ResetForNewMission();
		}
	}

	// Shake and draft stop (stage 3d's launch sequence starts them)
	TTMShipMotionBridge::ResetShipMotion(this);

	// The mission's items: every item some part in the level reports on
	TSet<EPreflightItem> Present;
	for (const AActor* Part : Parts)
	{
		const IPreflightShipPart* ShipPart = Cast<IPreflightShipPart>(Part);
		EPreflightItem Item = EPreflightItem::Door;
		bool bTrue = false;
		if (ShipPart && ShipPart->GetPreflightTruth(Item, bTrue))
		{
			Present.Add(Item);
		}
	}

	FPreflightChecklistState NewChecklist;
	TArray<FString> Labels;
	for (const EPreflightItem Item : TTMChecklistHelpers::AllChecklistItems)
	{
		if (Present.Contains(Item))
		{
			NewChecklist.Items.AddDefaulted_GetRef().Item = Item;
			Labels.Add(GetItemLabel(Item).ToString());
		}
	}

	Checklist = MoveTemp(NewChecklist);
	ServerTrueWhenSigned.Reset();

	UE_LOG(LogPreflight, Log, TEXT("New checklist: %d item(s)%s%s (%d ship part(s) reset)."), Checklist.Items.Num(),
		Labels.Num() > 0 ? TEXT(": ") : TEXT(""), *FString::Join(Labels, TEXT(", ")), Parts.Num());

	MarkChecklistChanged();
}

// ---------------------------------------------------------------------------------------------------------------
// Signing and the snapshot

FText UPreflightChecklistComponent::GetSignRefusal(EPreflightItem Item) const
{
	const FText Label = GetItemLabel(Item);

	if (!Checklist.bOpen)
	{
		if (Checklist.bSnapshotTaken)
		{
			return FText::Format(LOCTEXT("RefuseClosed", "[Checklist] {0}: the checklist is closed (it was read when Pre-flight Checks ended)."), Label);
		}

		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		const FText PhaseName = Director ? UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()) : LOCTEXT("NoDirector", "no mission director");
		return FText::Format(LOCTEXT("RefuseNotPreflight", "[Mission] Check refused: {0} can only be signed during Pre-flight Checks (phase: {1})."), Label, PhaseName);
	}

	const FPreflightItemState* Entry = Checklist.Find(Item);
	if (!Entry)
	{
		return FText::Format(LOCTEXT("RefuseNotOnList", "[Checklist] {0} is not on this ship's checklist."), Label);
	}

	if (Entry->bSigned)
	{
		return FText::Format(LOCTEXT("RefuseSigned", "[Checklist] {0} is already signed (by {1})."), Label, FText::FromString(Entry->SignerName));
	}

	return FText::GetEmpty();
}

bool UPreflightChecklistComponent::SignItem(EPreflightItem Item, APlayerController* Signer, FText& OutMessage)
{
	if (!HasServerAuthority())
	{
		OutMessage = LOCTEXT("ServerOnly", "[Checklist] Server only.");
		return false;
	}

	// Re-checked here, at the end of the press: a second player pressing in the same frame finds it already signed
	OutMessage = GetSignRefusal(Item);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}

	FPreflightItemState* Entry = Checklist.Find(Item);
	check(Entry);

	APlayerState* SignerState = Signer ? Signer->PlayerState.Get() : nullptr;
	Entry->bSigned = true;
	Entry->Signer = SignerState;
	Entry->SignerName = SignerState ? SignerState->GetPlayerName() : FString(TEXT("(unknown)"));
	Entry->SignedServerTime = GetServerWorldSeconds(this);

	// The truth stays on the server (log and a server-only map) until the snapshot: the replicated line only says "signed"
	const bool bTrueNow = ReadItemTruth(Item);
	ServerTrueWhenSigned.Add(Item, bTrueNow);
	UE_LOG(LogPreflight, Log, TEXT("%s signed by %s (true when signed: %s). Checklist %d/%d signed."),
		*GetItemLabel(Item).ToString(), *Entry->SignerName, TTMChecklistHelpers::YesNoText(bTrueNow),
		Checklist.CountSigned(), Checklist.Items.Num());

	OutMessage = FText::Format(LOCTEXT("Signed", "[Checklist] {0}: check!"), GetItemLabel(Item));
	MarkChecklistChanged();
	return true;
}

void UPreflightChecklistComponent::TakeSnapshot(const FString& Why)
{
	if (!HasServerAuthority() || Checklist.bSnapshotTaken)
	{
		return;
	}

	Checklist.bOpen = false;
	Checklist.bSnapshotTaken = true;
	Checklist.SnapshotServerTime = GetServerWorldSeconds(this);

	UE_LOG(LogPreflight, Log, TEXT("Checklist snapshot (%s): %d/%d signed."), *Why, Checklist.CountSigned(), Checklist.Items.Num());

	for (FPreflightItemState& Entry : Checklist.Items)
	{
		// The signature truths go on the wire now, with the outcomes
		const bool* TrueWhenSigned = ServerTrueWhenSigned.Find(Entry.Item);
		Entry.bTrueWhenSigned = Entry.bSigned && TrueWhenSigned && *TrueWhenSigned;
		Entry.bTrueAtSnapshot = ReadItemTruth(Entry.Item);

		if (Entry.bTrueAtSnapshot)
		{
			Entry.Outcome = Entry.bSigned ? EPreflightOutcome::Done : EPreflightOutcome::DoneNotSigned;
		}
		else if (!Entry.bSigned)
		{
			Entry.Outcome = EPreflightOutcome::Skipped;
		}
		else
		{
			Entry.Outcome = Entry.bTrueWhenSigned ? EPreflightOutcome::CameUndone : EPreflightOutcome::Faked;
		}

		// The physics decides, the paperwork only blames: every false item arms its consequence
		Entry.Consequence = Entry.bTrueAtSnapshot ? EPreflightConsequenceState::None : EPreflightConsequenceState::Armed;

		UE_LOG(LogPreflight, Log, TEXT("  %s: %s%s, true at snapshot: %s -> %s, consequence %s."),
			*GetItemLabel(Entry.Item).ToString(),
			Entry.bSigned ? *FString::Printf(TEXT("signed by %s"), *Entry.SignerName) : TEXT("not signed"),
			Entry.bSigned ? *FString::Printf(TEXT(" (true when signed: %s)"), TTMChecklistHelpers::YesNoText(Entry.bTrueWhenSigned)) : TEXT(""),
			TTMChecklistHelpers::YesNoText(Entry.bTrueAtSnapshot), *GetOutcomeName(Entry.Outcome), *GetConsequenceName(Entry.Consequence));
	}

	MarkChecklistChanged();
	OnSnapshotTaken.Broadcast();
}

void UPreflightChecklistComponent::SetConsequenceState(EPreflightItem Item, EPreflightConsequenceState NewState, int32 AddedFees)
{
	if (!HasServerAuthority())
	{
		return;
	}

	FPreflightItemState* Entry = Checklist.Find(Item);
	if (!Entry)
	{
		UE_LOG(LogPreflight, Warning, TEXT("SetConsequenceState: %s is not on this mission's checklist."), *GetItemLabel(Item).ToString());
		return;
	}

	Entry->Consequence = NewState;
	Entry->ConsequenceServerTime = GetServerWorldSeconds(this);
	Entry->ConsequenceFees += AddedFees;

	UE_LOG(LogPreflight, Log, TEXT("%s consequence: %s (fees so far %d)."), *GetItemLabel(Item).ToString(), *GetConsequenceName(NewState), Entry->ConsequenceFees);
	MarkChecklistChanged();
}

// ---------------------------------------------------------------------------------------------------------------
// Truth and parts (any side)

void UPreflightChecklistComponent::GetShipParts(TArray<AActor*>& OutParts) const
{
	CachedParts.RemoveAll([](const TWeakObjectPtr<AActor>& Part) { return !Part.IsValid(); });

	if (CachedParts.Num() == 0)
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->Implements<UPreflightShipPart>())
				{
					CachedParts.Add(*It);
				}
			}
		}
	}

	for (const TWeakObjectPtr<AActor>& Part : CachedParts)
	{
		if (AActor* PartActor = Part.Get())
		{
			OutParts.Add(PartActor);
		}
	}
}

bool UPreflightChecklistComponent::GetTrueWhenSigned(EPreflightItem Item, bool& bOutTrue) const
{
	bOutTrue = false;
	const FPreflightItemState* Entry = Checklist.Find(Item);
	if (!Entry || !Entry->bSigned)
	{
		return false;
	}

	if (Checklist.bSnapshotTaken)
	{
		bOutTrue = Entry->bTrueWhenSigned;
		return true;
	}

	if (HasServerAuthority())
	{
		if (const bool* TrueWhenSigned = ServerTrueWhenSigned.Find(Item))
		{
			bOutTrue = *TrueWhenSigned;
			return true;
		}
	}
	return false;
}

bool UPreflightChecklistComponent::ReadItemTruth(EPreflightItem Item) const
{
	TArray<AActor*> Parts;
	GetShipParts(Parts);

	// All parts that report the item must be true; no part = false
	bool bAnyReported = false;
	for (const AActor* Part : Parts)
	{
		const IPreflightShipPart* ShipPart = Cast<IPreflightShipPart>(Part);
		EPreflightItem PartItem = EPreflightItem::Door;
		bool bPartTrue = false;
		if (ShipPart && ShipPart->GetPreflightTruth(PartItem, bPartTrue) && PartItem == Item)
		{
			if (!bPartTrue)
			{
				return false;
			}
			bAnyReported = true;
		}
	}
	return bAnyReported;
}

void UPreflightChecklistComponent::DebugMakeAllTrue(TArray<FString>& OutLines)
{
	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("server only."));
		return;
	}

	TArray<AActor*> Parts;
	GetShipParts(Parts);
	if (Parts.Num() == 0)
	{
		OutLines.Add(TEXT("no checklist ship parts in this level."));
		return;
	}

	for (AActor* Part : Parts)
	{
		if (IPreflightShipPart* ShipPart = Cast<IPreflightShipPart>(Part))
		{
			ShipPart->DebugMakeTrue(OutLines);
		}
	}

	for (const FPreflightItemState& Entry : Checklist.Items)
	{
		OutLines.Add(FString::Printf(TEXT("%s now %s."), *GetItemLabel(Entry.Item).ToString(), ReadItemTruth(Entry.Item) ? TEXT("true") : TEXT("STILL FALSE")));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Names and lines

FText UPreflightChecklistComponent::GetItemLabel(EPreflightItem Item)
{
	// Spelled out here (not UEnum display names) because those are editor-only metadata in game builds
	switch (Item)
	{
	case EPreflightItem::Door:		return LOCTEXT("ItemDoor", "CARGO DOOR");
	case EPreflightItem::Straps:	return LOCTEXT("ItemStraps", "CARGO STRAPS");
	case EPreflightItem::CartClamp:	return LOCTEXT("ItemCart", "CART CLAMP");
	case EPreflightItem::Gyro:		return LOCTEXT("ItemGyro", "GYRO");
	case EPreflightItem::FuelHose:	return LOCTEXT("ItemFuel", "FUEL HOSE");
	case EPreflightItem::SeatBelts:	return LOCTEXT("ItemBelts", "SEAT BELTS");
	default:						return LOCTEXT("ItemUnknown", "UNKNOWN");
	}
}

FString UPreflightChecklistComponent::GetItemShortName(EPreflightItem Item)
{
	switch (Item)
	{
	case EPreflightItem::Door:		return TEXT("DOOR");
	case EPreflightItem::Straps:	return TEXT("STRAPS");
	case EPreflightItem::CartClamp:	return TEXT("CART");
	case EPreflightItem::Gyro:		return TEXT("GYRO");
	case EPreflightItem::FuelHose:	return TEXT("HOSE");
	case EPreflightItem::SeatBelts:	return TEXT("BELTS");
	default:						return TEXT("?");
	}
}

FString UPreflightChecklistComponent::GetOutcomeName(EPreflightOutcome Outcome)
{
	switch (Outcome)
	{
	case EPreflightOutcome::Pending:		return TEXT("pending");
	case EPreflightOutcome::Done:			return TEXT("done");
	case EPreflightOutcome::DoneNotSigned:	return TEXT("done, not signed");
	case EPreflightOutcome::Faked:			return TEXT("FAKED");
	case EPreflightOutcome::CameUndone:		return TEXT("came undone");
	case EPreflightOutcome::Skipped:		return TEXT("skipped");
	default:								return TEXT("?");
	}
}

FString UPreflightChecklistComponent::GetConsequenceName(EPreflightConsequenceState State)
{
	switch (State)
	{
	case EPreflightConsequenceState::None:			return TEXT("none");
	case EPreflightConsequenceState::Armed:			return TEXT("armed");
	case EPreflightConsequenceState::Fired:			return TEXT("fired");
	case EPreflightConsequenceState::Fizzled:		return TEXT("fizzled (fixed in flight)");
	case EPreflightConsequenceState::GotAwayWithIt:	return TEXT("got away with it");
	default:										return TEXT("?");
	}
}

bool UPreflightChecklistComponent::ParseItemName(const FString& Name, EPreflightItem& OutItem)
{
	const FString Trimmed = Name.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return false;
	}

	const UEnum* Enum = StaticEnum<EPreflightItem>();
	for (const EPreflightItem Item : TTMChecklistHelpers::AllChecklistItems)
	{
		const FString EnumName = Enum ? Enum->GetNameStringByValue(static_cast<int64>(Item)) : FString();
		if (Trimmed.Equals(EnumName, ESearchCase::IgnoreCase)
			|| Trimmed.Equals(GetItemShortName(Item), ESearchCase::IgnoreCase)
			|| Trimmed.Equals(GetItemLabel(Item).ToString(), ESearchCase::IgnoreCase))
		{
			OutItem = Item;
			return true;
		}
	}
	return false;
}

FString UPreflightChecklistComponent::BuildChecklistLine(const UObject* WorldContextObject)
{
	const UPreflightChecklistComponent* Component = Get(WorldContextObject);
	if (!Component || Component->Checklist.Items.Num() == 0)
	{
		return FString();
	}

	const FPreflightChecklistState& State = Component->Checklist;
	FString Line = FString::Printf(TEXT("Checklist %d/%d signed"), State.CountSigned(), State.Items.Num());
	for (const FPreflightItemState& Entry : State.Items)
	{
		Line += FString::Printf(TEXT(" | %s %s"), *GetItemShortName(Entry.Item), Entry.bSigned ? TEXT("ok") : TEXT("-"));
	}
	return Line;
}

FString UPreflightChecklistComponent::BuildResultsLine(const UObject* WorldContextObject)
{
	const UPreflightChecklistComponent* Component = Get(WorldContextObject);
	if (!Component || !Component->Checklist.bSnapshotTaken)
	{
		return FString();
	}

	int32 Skipped = 0;
	int32 Faked = 0;
	int32 Consequences = 0;
	int32 Fixed = 0;
	for (const FPreflightItemState& Entry : Component->Checklist.Items)
	{
		Skipped += Entry.CountsAsSkipped() ? 1 : 0;
		Faked += Entry.Outcome == EPreflightOutcome::Faked ? 1 : 0;
		Consequences += Entry.Consequence == EPreflightConsequenceState::Fired ? 1 : 0;
		Fixed += Entry.Consequence == EPreflightConsequenceState::Fizzled ? 1 : 0;
	}

	return FString::Printf(TEXT("Checks skipped: %d%s | consequences: %d | fixed in flight: %d"),
		Skipped, Faked > 0 ? *FString::Printf(TEXT(" (%d faked)"), Faked) : TEXT(""), Consequences, Fixed);
}

// ---------------------------------------------------------------------------------------------------------------
// Replication

void UPreflightChecklistComponent::MarkChecklistChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnChecklistChanged.Broadcast();
}

void UPreflightChecklistComponent::OnRep_Checklist()
{
	OnChecklistChanged.Broadcast();
}

#undef LOCTEXT_NAMESPACE
