// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CargoTypes.generated.h"

class AActor;
class UCargoCrateType;

/** Log category for the cargo manifest, crates and the Ready to Launch button. */
DECLARE_LOG_CATEGORY_EXTERN(LogCargo, Log, All);

/** One crate on the mission's manifest. */
USTRUCT(BlueprintType)
struct FCargoManifestEntry
{
	GENERATED_BODY()

	/** Manifest id, e.g. C-01. */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	FName ManifestId;

	/** Crate type (display name, value, forfeit fee). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCargoCrateType> CrateType = nullptr;

	/** The crate actor in the level. */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<AActor> Crate = nullptr;

	/** Aboard (live during Boarding, final once the manifest is closed): a crate's centre is inside a hold volume; a bag's
	 *  is inside a hold volume (the LUGGAGE rack) or anywhere else inside the ship interior (aboard but loose). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bAboard = false;

	/** Centre inside a hold volume right now (for a bag: stowed in the LUGGAGE rack; the HUD's "Bags 3/4 in rack").
	 *  Live while the manifest is open, frozen with bAboard at its close. */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bInHold = false;

	/** Not in the hold when Boarding ended: its forfeit fee has been charged (once per mission). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bForfeited = false;

	/** Taken away by the ground crew at Launch (hidden until the next MissionStart). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bRemoved = false;

	/** Aboard when Boarding ended, but gone since: lost overboard in flight, or left on the dock at lift-off (hidden until the next MissionStart). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bLost = false;

	/** Signed for at the destination and taken away by the depot crew on entering Refuel (stage 4c; hidden until the
	 *  next MissionStart). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bDelivered = false;

	/** Bags (passenger runs): the owner's short name from the roster ("Fitch"), for "L-04 Fitch's trunk". Stage 14c: also a
	 *  crate a passenger travels with on a mixed run (the roster's FreightId: "C-03 Vandersnoot's fragile"); on a crate
	 *  it also puts the freight label on it (every machine). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	FString LuggageOwnerName;
};

/** The whole manifest, replicated as one struct so clients get the count and the closed flag together. */
USTRUCT(BlueprintType)
struct FCargoManifestState
{
	GENERATED_BODY()

	/** Crates on this mission's manifest, sorted by id. */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	TArray<FCargoManifestEntry> Entries;

	/** True while Boarding is loading (the hold check runs). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bOpen = false;

	/** True once Boarding has ended: the counts no longer change until the next MissionStart. */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bClosed = false;

	/** Crates aboard now: in the hold (live during Boarding, frozen at its end) and not lost since. */
	int32 CountAboard() const
	{
		int32 Count = 0;
		for (const FCargoManifestEntry& Entry : Entries)
		{
			Count += (Entry.bAboard && !Entry.bLost) ? 1 : 0;
		}
		return Count;
	}

	int32 CountLost() const
	{
		int32 Count = 0;
		for (const FCargoManifestEntry& Entry : Entries)
		{
			Count += Entry.bLost ? 1 : 0;
		}
		return Count;
	}
};
