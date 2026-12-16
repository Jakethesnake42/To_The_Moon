// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PreflightTypes.generated.h"

class APlayerState;

/** Log category for the pre-flight checklist, its ship parts (door, straps, clamp, gyro, fuel port) and the launch key. */
DECLARE_LOG_CATEGORY_EXTERN(LogPreflight, Log, All);

/**
 *  One line of the pre-flight checklist (Docs/PreflightChecks_Plan.md, Decision 1), in checklist order.
 *  An item is on a mission's checklist only if a ship part that reports it is in the level.
 *  Player-facing names come from UPreflightChecklistComponent::GetItemLabel (UMETA names are editor-only).
 */
UENUM(BlueprintType)
enum class EPreflightItem : uint8
{
	Door,
	Straps,
	CartClamp,
	Gyro,
	FuelHose,
	/** Passenger and mixed runs (Docs/PassengerRuns_Plan.md, stage 7): every passenger aboard is seated and belted.
	 *  Reported by APassengerSeat; its consequence (thrown from the seat) is run by UPassengerManifestComponent. */
	SeatBelts
};

/** What the snapshot made of an item (Decision 3). Pending = no snapshot yet this mission. */
UENUM(BlueprintType)
enum class EPreflightOutcome : uint8
{
	Pending,
	/** Signed, and true at the snapshot. */
	Done,
	/** Not signed, but true at the snapshot ("forgot the paperwork"): counts as done. */
	DoneNotSigned,
	/** Signed while false, and still false at the snapshot. */
	Faked,
	/** Signed while true, but false at the snapshot (someone undid it). */
	CameUndone,
	/** Not signed and false at the snapshot. */
	Skipped
};

/** Consequence of an item that was false at the snapshot (Decision 6). Fired / fizzled / got away with it are set by the launch sequence (stage 3d). */
UENUM(BlueprintType)
enum class EPreflightConsequenceState : uint8
{
	None,
	Armed,
	Fired,
	/** The crew fixed it before it fired ("fixed in flight"). */
	Fizzled,
	/** Armed, but nothing happened (e.g. a loose crate that happened not to move). */
	GotAwayWithIt
};

/** One checklist line, replicated on the checklist component. */
USTRUCT(BlueprintType)
struct FPreflightItemState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	EPreflightItem Item = EPreflightItem::Door;

	/** The check button was pressed (lit green). Cannot be un-pressed until MissionStart. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	bool bSigned = false;

	/** Who pressed it (null once they leave; SignerName stays). */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	TObjectPtr<APlayerState> Signer = nullptr;

	/** The signer's name when they signed (kept for the blame line after they leave). */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	FString SignerName;

	/** Server's truth for the item at the moment it was signed (false = the signature was a fake at the time).
	 *  Filled in at the snapshot only (kept server-side until then); read it through UPreflightChecklistComponent::GetTrueWhenSigned. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	bool bTrueWhenSigned = false;

	/** Server world time of the signature. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	double SignedServerTime = 0.0;

	/** Server's truth when the snapshot was taken (set at the snapshot, false before; valid once Outcome is not Pending). */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	bool bTrueAtSnapshot = false;

	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	EPreflightOutcome Outcome = EPreflightOutcome::Pending;

	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	EPreflightConsequenceState Consequence = EPreflightConsequenceState::None;

	/** Server world time the consequence fired or fizzled (stage 3d), 0 if not yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	double ConsequenceServerTime = 0.0;

	/** Fees this item's consequence charged so far (stage 3d), for the results and ChecklistStatus. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	int32 ConsequenceFees = 0;

	/** Faked, came undone or skipped (the results line's "skipped"). */
	bool CountsAsSkipped() const
	{
		return Outcome == EPreflightOutcome::Faked || Outcome == EPreflightOutcome::CameUndone || Outcome == EPreflightOutcome::Skipped;
	}
};

/** The whole checklist, replicated as one struct so clients get the lines and the open/closed flags together. */
USTRUCT(BlueprintType)
struct FPreflightChecklistState
{
	GENERATED_BODY()

	/** This mission's items, in checklist order (only items whose ship parts are in the level). */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	TArray<FPreflightItemState> Items;

	/** True during Pre-flight Checks until the snapshot: buttons can be signed. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	bool bOpen = false;

	/** True once the truth has been read (once per mission). Outcomes are final; signing is closed. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	bool bSnapshotTaken = false;

	/** Server world time of the snapshot. */
	UPROPERTY(BlueprintReadOnly, Category = "Preflight")
	double SnapshotServerTime = 0.0;

	int32 CountSigned() const
	{
		int32 Count = 0;
		for (const FPreflightItemState& Entry : Items)
		{
			Count += Entry.bSigned ? 1 : 0;
		}
		return Count;
	}

	bool AreAllSigned() const { return CountSigned() == Items.Num(); }

	const FPreflightItemState* Find(EPreflightItem Item) const
	{
		return Items.FindByPredicate([Item](const FPreflightItemState& Entry) { return Entry.Item == Item; });
	}

	FPreflightItemState* Find(EPreflightItem Item)
	{
		return Items.FindByPredicate([Item](const FPreflightItemState& Entry) { return Entry.Item == Item; });
	}
};
