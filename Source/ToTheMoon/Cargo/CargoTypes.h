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

	/** Centre of the crate is inside the hold (live during Boarding, final once the manifest is closed). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bAboard = false;

	/** Not in the hold when Boarding ended: its forfeit fee has been charged (once per mission). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bForfeited = false;

	/** Taken away by the ground crew at Launch (hidden until the next MissionStart). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	bool bRemoved = false;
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

	int32 CountAboard() const
	{
		int32 Count = 0;
		for (const FCargoManifestEntry& Entry : Entries)
		{
			Count += Entry.bAboard ? 1 : 0;
		}
		return Count;
	}
};
