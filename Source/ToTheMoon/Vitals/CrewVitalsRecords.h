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

	// ---- Stage 17 V3 (Docs/Vitals_Plan.md V3.5, V3.6, V3.8) ----

	/** Server, V3.5: is this player on the dead list (a death this mission, not brought back)? NetId first, then the name
	 *  whenever the id misses. */
	bool IsDeadThisMission(const FString& NetId, const FString& Name) const;

	/** Server: the record index of this player's last death still on the dead list, or INDEX_NONE. */
	int32 FindStillDead(const FString& NetId, const FString& Name) const;

	/** Server: the record at Index is off the dead list (a debug Revive, a re-possess at MissionStart). The record stays for the results. */
	void SetRevived(int32 Index);
	void SetLoneCrewPolicy(int32 Index, bool bOn = true);

	/** Server, V3.8: the crew this mission (aboard at MissionStart or joined later; "Crew: 2 of 3"). Once per key. */
	void NoteCrewMember(const FString& NetIdOrName);
	int32 GetCrewCount() const { return CrewSeen.Num(); }

	/** Server, V3.8: Gibby's Lone Crew Policy uses this mission ([Jake, 25 Dec 2026] a solo crew has LoneCrewLives lives:
	 *  every death but the last is a use). Cleared at MissionStart; a join mid-mission keeps it. */
	int32 GetLoneCrewPolicyUses() const { return LoneCrewPolicyUses; }
	bool IsLoneCrewPolicyUsed() const { return LoneCrewPolicyUses > 0; }
	void NoteLoneCrewPolicyUse() { ++LoneCrewPolicyUses; }

	/** Server, V3.5: the results' CREW row, the same text however often it is built: "Crew: 2 of 3 reported for duty",
	 *  then one line per death in record order ("Kit: forgot that the hold is the airlock. 4:12 into the flight. Body
	 *  recovered."). */
	void BuildResultsLines(FString& OutCrewLine, TArray<FString>& OutDeathLines) const;

	/** Server (review V3): the last living crew member left with dead crew still here and started the all-dead end. The
	 *  results add "Kit: the last one out didn't turn off the lights." and count them as not reporting for duty. Ignored
	 *  for a leaver already on the dead list (left mid-nap: billed and listed once, by that record). */
	void NoteLastLeaver(const FString& NetIdOrName, const FString& Name);
	const FString& GetLastLeaverName() const { return LastLeaverName; }
	static FString BuildLastLeaverLine(const FString& Name);

	/** One death's results line. */
	static FString BuildDeathLine(const FCrewDeathRecord& Record);
	const TArray<FString>& GetLeftWhileDown() const { return LeftWhileDown; }

	/** "Deaths 1: Zib (Air, 4:12, outside, not recovered) | left while down: Kit" (debug). */
	FString Describe() const;

private:

	TArray<FCrewDeathRecord> Deaths;
	TArray<FString> LeftWhileDown;
	double MissionStartTime = -1.0;
	TArray<FString> CrewSeen;
	int32 LoneCrewPolicyUses = 0;
	FString LastLeaverKey;
	FString LastLeaverName;
};
