// Copyright Epic Games, Inc. All Rights Reserved.

// F6b bridge calls into physics-netcode's half (Docs/EVA_Plan.md "F6b build split and interface"): tool lanyards
// (UEvaToolBeltComponent), the hull plate's clamps, knock-off and drift (UEvaJobPhysicsSubsystem). gameplay-coder wrote
// the first versions as stubs; physics-netcode owns this file.

#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaJobPhysics.h"
#include "EVA/EvaOutsideParts.h"
#include "EVA/EvaToolBelt.h"
#include "Repair/RepairTool.h"
#include "Damage/ShipDamageTypes.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

bool TTMEvaPhysicsBridge::IsToolLanyardClipped(const ARepairTool* Tool)
{
	return UEvaToolBeltComponent::FindBeltOf(Tool) != nullptr;
}

APawn* TTMEvaPhysicsBridge::GetLanyardWearer(const ARepairTool* Tool)
{
	const UEvaToolBeltComponent* Belt = UEvaToolBeltComponent::FindBeltOf(Tool);
	return Belt ? Cast<APawn>(Belt->GetOwner()) : nullptr;
}

bool TTMEvaPhysicsBridge::UnclipToolLanyard(ARepairTool* Tool, const TCHAR* Why)
{
	UEvaToolBeltComponent* Belt = UEvaToolBeltComponent::FindBeltOf(Tool);
	return Belt && Belt->ServerUnclip(Tool, Why);
}

bool TTMEvaPhysicsBridge::ClampPlate(ARepairTool* Plate, EShipDamageZone Zone, bool bClamped)
{
	UEvaJobPhysicsSubsystem* Subsystem = UEvaJobPhysicsSubsystem::Get(Plate);
	return Subsystem && Subsystem->ClampPlate(Plate, Zone, bClamped);
}

bool TTMEvaPhysicsBridge::KnockPlateOff(ARepairTool* Plate, const FVector& PushCmS, const TCHAR* Why)
{
	UEvaJobPhysicsSubsystem* Subsystem = UEvaJobPhysicsSubsystem::Get(Plate);
	return Subsystem && Subsystem->KnockPlateOff(Plate, PushCmS, Why);
}

bool TTMEvaPhysicsBridge::IsToolDriftingAway(const ARepairTool* Tool)
{
	const UEvaJobPhysicsSubsystem* Subsystem = UEvaJobPhysicsSubsystem::Get(Tool);
	return Subsystem && Subsystem->IsPlateDriftingAway(Tool);
}

void TTMEvaPhysicsBridge::GetJobPhysicsDebugLines(const UObject* WorldContextObject, TArray<FString>& OutLines)
{
	if (const UEvaJobPhysicsSubsystem* Subsystem = UEvaJobPhysicsSubsystem::Get(WorldContextObject))
	{
		Subsystem->GetDebugLines(OutLines);
	}
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TActorIterator<AEvaAntennaMount> It(World); It; ++It)
	{
		OutLines.Add(FString::Printf(TEXT("  %s %s"), *It->GetName(), *It->DescribeState()));
	}
	for (TActorIterator<AEvaThrusterPod> It(World); It; ++It)
	{
		OutLines.Add(FString::Printf(TEXT("  %s %s tip bent %.1f deg"), *It->GetName(), ShipDamage::GetZoneId(It->GetZone()), It->GetBendDeg()));
	}
}
