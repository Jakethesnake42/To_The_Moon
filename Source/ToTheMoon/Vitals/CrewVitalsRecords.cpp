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
		FTTMAirReading Where;
		Where.Space = Record.Where;
		Parts.Add(FString::Printf(TEXT("%s (%s, %d:%02d, %s, %s)"), *Record.Name, CrewRecordCauseName(Record.Cause), Whole / 60, Whole % 60,
			*TTMShipAir::Describe(Where), Record.bRecovered ? TEXT("recovered") : TEXT("not recovered")));
	}
	return FString::Printf(TEXT("Deaths %d: %s | left while down: %s"), Deaths.Num(), Parts.Num() > 0 ? *FString::Join(Parts, TEXT(", ")) : TEXT("none"),
		LeftWhileDown.Num() > 0 ? *FString::Join(LeftWhileDown, TEXT(", ")) : TEXT("none"));
}
