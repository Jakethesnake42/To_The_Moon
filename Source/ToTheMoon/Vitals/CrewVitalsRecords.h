// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Vitals/CrewVitalsTypes.h"
#include "CrewVitalsRecords.generated.h"

/**
 *  Stage 17 V2 (Docs/Vitals_Plan.md V2.5, V2.8): the server's death records and the left-while-down list, for V3 (the
 *  dead list, rejoin rules) and V4 (the bill). Server only, nothing replicates. Cleared at MissionStart (the first crew
 *  vitals component to see the new mission calls NoteMissionStart).
 *  [Claude, 24 Dec 2026] a world subsystem in Vitals/ rather than a field on the game state: same lifetime on the
 *  server, and the game state stays untouched.
 */
UCLASS()
class TOTHEMOON_API UCrewVitalsRecords : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static UCrewVitalsRecords* Get(const UObject* WorldContextObject);

	/** Server: a new mission at server time Now (idempotent for the same Now): records and the list cleared. */
	void NoteMissionStart(double Now);

	/** Seconds since the last MissionStart (0 before the first). */
	double GetMissionSeconds(double Now) const { return MissionStartTime >= 0.0 ? FMath::Max(0.0, Now - MissionStartTime) : 0.0; }

	/** Server: one death; returns its index. */
	int32 AddDeath(const FCrewDeathRecord& Record);

	/** Server: the record at Index is recovered or not (the body lies in the ship, or has left it). */
	void SetRecovered(int32 Index, bool bRecovered);

	/** Server: NetId (or Name with no id) left the game while blacked out or dead (once per id). */
	void AddLeftWhileDown(const FString& NetIdOrName, EVitalState StateWhenLeft);

	const TArray<FCrewDeathRecord>& GetDeaths() const { return Deaths; }
	const TArray<FString>& GetLeftWhileDown() const { return LeftWhileDown; }

	/** "Deaths 1: Zib (Air, 4:12, outside, not recovered) | left while down: Kit" (debug). */
	FString Describe() const;

private:

	TArray<FCrewDeathRecord> Deaths;
	TArray<FString> LeftWhileDown;
	double MissionStartTime = -1.0;
};
