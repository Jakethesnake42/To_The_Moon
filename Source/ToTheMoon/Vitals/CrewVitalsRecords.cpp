// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/CrewVitalsRecords.h"
#include "Vitals/ShipAir.h"
#include "Engine/World.h"

namespace TTMCrewVitalsRecordsLocal
{
	const TCHAR* CrewRecordCauseName(ECrewDeathCause Cause)
	{
		switch (Cause)
		{
		case ECrewDeathCause::Air:		return TEXT("Air");
		case ECrewDeathCause::Cold:		return TEXT("Cold");
		case ECrewDeathCause::Health:	return TEXT("Health");
		case ECrewDeathCause::Debug:	return TEXT("Debug");
		default:						return TEXT("None");
		}
	}
}

UCrewVitalsRecords* UCrewVitalsRecords::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UCrewVitalsRecords>() : nullptr;
}

void UCrewVitalsRecords::NoteMissionStart(double Now)
{
	if (FMath::IsNearlyEqual(MissionStartTime, Now))
	{
		return;
	}
	MissionStartTime = Now;
	Deaths.Reset();
	LeftWhileDown.Reset();
	CrewSeen.Reset();
	bLoneCrewPolicyUsed = false;
}

bool UCrewVitalsRecords::IsDeadThisMission(const FString& NetId, const FString& Name) const
{
	return FindStillDead(NetId, Name) != INDEX_NONE;
}

int32 UCrewVitalsRecords::FindStillDead(const FString& NetId, const FString& Name) const
{
	for (int32 Index = Deaths.Num() - 1; Index >= 0; --Index)
	{
		const FCrewDeathRecord& Record = Deaths[Index];
		if (!Record.IsStillDead())
		{
			continue;
		}
		const bool bIdMatch = !NetId.IsEmpty() && !Record.NetId.IsEmpty() && Record.NetId == NetId;
		const bool bNameMatch = (NetId.IsEmpty() || Record.NetId.IsEmpty()) && !Name.IsEmpty() && Record.Name == Name;
		if (bIdMatch || bNameMatch)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void UCrewVitalsRecords::SetRevived(int32 Index)
{
	if (Deaths.IsValidIndex(Index))
	{
		Deaths[Index].bRevived = true;
	}
}

void UCrewVitalsRecords::SetLoneCrewPolicy(int32 Index)
{
	if (Deaths.IsValidIndex(Index))
	{
		Deaths[Index].bLoneCrewPolicy = true;
	}
}

void UCrewVitalsRecords::NoteCrewMember(const FString& NetIdOrName)
{
	if (!NetIdOrName.IsEmpty())
	{
		CrewSeen.AddUnique(NetIdOrName);
	}
}

FString UCrewVitalsRecords::BuildDeathLine(const FCrewDeathRecord& Record)
{
	// PLACEHOLDER copy for the art-director's tone pass (Docs/Vitals_Plan.md V3.5)
	const FString& Name = Record.Name.IsEmpty() ? FString(TEXT("Crew")) : Record.Name;
	FString Cause;
	if (Record.bLeftWhileDown)
	{
		Cause = TEXT("left mid-nap. Presumed deceased.");
	}
	else
	{
		switch (Record.Cause)
		{
		case ECrewDeathCause::Air:
			Cause = Record.Where == ETTMAirSpace::Hold ? TEXT("forgot that the hold is the airlock.")
				: Record.Where == ETTMAirSpace::Fore ? TEXT("couldn't find the hole in time.")
				: TEXT("ran out of air outside. The view was lovely.");
			break;
		case ECrewDeathCause::Cold:		Cause = TEXT("froze solid. Brave, though."); break;
		case ECrewDeathCause::Debug:	Cause = TEXT("deleted by management."); break;
		default:						Cause = TEXT("had an accident."); break;
		}
	}
	const int32 Whole = FMath::FloorToInt(Record.MissionSeconds);
	FString Line = FString::Printf(TEXT("%s: %s %d:%02d into the flight."), *Name, *Cause, Whole / 60, Whole % 60);
	if (Record.bLoneCrewPolicy)
	{
		Line += TEXT(" Revived under Gibby's Lone Crew Policy.");
	}
	else if (Record.bRevived)
	{
		Line += TEXT(" Revived.");
	}
	else
	{
		Line += (Record.bRecovered && !Record.bLeftWhileDown) ? TEXT(" Body recovered.") : TEXT(" Body not recovered.");
	}
	return Line;
}

void UCrewVitalsRecords::BuildResultsLines(FString& OutCrewLine, TArray<FString>& OutDeathLines) const
{
	OutDeathLines.Reset();
	TArray<FString> DeadKeys;
	for (const FCrewDeathRecord& Record : Deaths)
	{
		OutDeathLines.Add(BuildDeathLine(Record));
		if (Record.IsStillDead())
		{
			DeadKeys.AddUnique(Record.NetId.IsEmpty() ? Record.Name : Record.NetId);
		}
	}
	const int32 Crew = FMath::Max(CrewSeen.Num(), DeadKeys.Num());
	OutCrewLine = FString::Printf(TEXT("Crew: %d of %d reported for duty"), FMath::Max(0, Crew - DeadKeys.Num()), Crew);
}

int32 UCrewVitalsRecords::AddDeath(const FCrewDeathRecord& Record)
{
	return Deaths.Add(Record);
}

void UCrewVitalsRecords::SetRecovered(int32 Index, bool bRecovered)
{
	if (Deaths.IsValidIndex(Index))
	{
		Deaths[Index].bRecovered = bRecovered;
	}
}

void UCrewVitalsRecords::AddLeftWhileDown(const FString& NetIdOrName, EVitalState StateWhenLeft)
{
	if (!NetIdOrName.IsEmpty())
	{
		LeftWhileDown.AddUnique(NetIdOrName);
	}
}

FString UCrewVitalsRecords::Describe() const
{
	using namespace TTMCrewVitalsRecordsLocal;
	TArray<FString> Parts;
	for (const FCrewDeathRecord& Record : Deaths)
	{
		const int32 Whole = FMath::FloorToInt(Record.MissionSeconds);
		const FTTMAirReading& Where = Record.Air;
		Parts.Add(FString::Printf(TEXT("%s (%s, %d:%02d, %s, %s)"), *Record.Name, CrewRecordCauseName(Record.Cause), Whole / 60, Whole % 60,
			*TTMShipAir::Describe(Where), Record.bRecovered ? TEXT("recovered") : TEXT("not recovered")));
	}
	TArray<FString> Dead;
	for (const FCrewDeathRecord& Record : Deaths)
	{
		if (Record.IsStillDead())
		{
			Dead.AddUnique(Record.Name);
		}
	}
	return FString::Printf(TEXT("Deaths %d: %s | dead list: %s | left while down: %s | crew %d | Lone Crew Policy %s"), Deaths.Num(),
		Parts.Num() > 0 ? *FString::Join(Parts, TEXT(", ")) : TEXT("none"), Dead.Num() > 0 ? *FString::Join(Dead, TEXT(", ")) : TEXT("none"),
		LeftWhileDown.Num() > 0 ? *FString::Join(LeftWhileDown, TEXT(", ")) : TEXT("none"), CrewSeen.Num(),
		bLoneCrewPolicyUsed ? TEXT("used") : TEXT("unused"));
}
