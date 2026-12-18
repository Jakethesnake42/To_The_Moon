// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaJobComponent.h"
#include "EVA/EvaJobTypes.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/ShipDamageZoneActor.h"
#include "Damage/ShipZoneActors.h"
#include "Repair/RepairTool.h"
#include "Preflight/HoldDoor.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "GameFramework/Actor.h"

bool TTMEvaAccess::GetHatch(const UObject* WorldContextObject, FVector& OutCentre, FVector& OutOutwardNormal, bool& bOutOpen)
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(WorldContextObject);
	if (!Airlock)
	{
		return false;
	}
	// One source of truth for the plane: the airlock's (in hold mode the rear cargo door's plane, AHoldDoor)
	Airlock->GetHatchPlane(OutCentre, OutOutwardNormal);
	OutOutwardNormal = OutOutwardNormal.GetSafeNormal();
	bOutOpen = Airlock->IsHatchOpen();
	return !OutOutwardNormal.IsNearlyZero();
}

bool TTMEvaAccess::IsHatchOnRearDoor(const UObject* WorldContextObject)
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(WorldContextObject);
	return Airlock && Airlock->GetOuterDoor() != nullptr;
}

bool TTMEvaAccess::IsHoldVented(const UObject* WorldContextObject)
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(WorldContextObject);
	return Airlock && Airlock->IsHoldVented();
}

bool TTMEvaAccess::IsHoldSealedOff(const UObject* WorldContextObject)
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(WorldContextObject);
	return Airlock && Airlock->GetOuterDoor() != nullptr && Airlock->IsInnerSealed();
}

bool TTMEvaAccess::IsRearDoorOpenInFlight(const UObject* WorldContextObject)
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(WorldContextObject);
	const AHoldDoor* Door = Airlock ? Airlock->GetOuterDoor() : nullptr;
	if (!Door || Door->IsFullyClosed())
	{
		return false;
	}
	const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
	return Nav && Nav->GetNavMode() == EShipNavMode::Flight;
}

bool TTMEvaAccess::IsInAirlockRoom(const UObject* WorldContextObject, const FVector& WorldPoint)
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(WorldContextObject);
	return Airlock && Airlock->ContainsPoint(WorldPoint);
}

bool TTMEvaAccess::GetInsideSetDownLocation(const UObject* WorldContextObject, int32 Slot, FVector& OutLocation)
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(WorldContextObject);
	if (!Airlock)
	{
		return false;
	}
	OutLocation = Airlock->GetInsideSetDownLocation(Slot);
	return true;
}

bool TTMEvaAccess::IsSuited(const AActor* Character)
{
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
	return Suit && Suit->IsSuited();
}

float TTMEvaAccess::GetSuitedWalkMultiplier(const AActor* Character, float Fallback)
{
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
	return Suit && Suit->IsSuited() ? Suit->GetWalkSpeedMultiplier() : Fallback;
}

// ---------------------------------------------------------------------------------------------------------------------
// F6b: the outside jobs (gameplay-coder's UEvaJobComponent and TTMEvaJobs)

bool TTMEvaAccess::HasLanyard(const ARepairTool* Tool)
{
	return Tool && TTMEvaJobs::HasLanyard(Tool);
}

bool TTMEvaAccess::IsHullPlate(const ARepairTool* Tool)
{
	return Tool && Tool->GetToolKind() == ERepairToolKind::HullPlate;
}

bool TTMEvaAccess::GetPlateSnapCone(const UObject* WorldContextObject, float& OutDistanceCm, float& OutAngleDeg)
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	if (!Jobs)
	{
		return false;
	}
	OutDistanceCm = Jobs->GetTuning().PlateSnapDistanceCm;
	OutAngleDeg = Jobs->GetTuning().PlateSnapAngleDeg;
	return true;
}

float TTMEvaAccess::GetPlateKnockOffSpeedCmS(const UObject* WorldContextObject, float Fallback)
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	return Jobs ? Jobs->GetTuning().KnockOffSpeedCmS : Fallback;
}

bool TTMEvaAccess::GetPlateSeatWorldTransform(const UObject* WorldContextObject, EShipDamageZone Zone, FTransform& OutTransform)
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	return Jobs && Jobs->GetPlateSeatWorldTransform(Zone, OutTransform);
}

EEvaPlateSeatAnswer TTMEvaAccess::TrySeatPlate(const UObject* WorldContextObject, EShipDamageZone Zone, ARepairTool* Plate, APawn* By)
{
	UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	return Jobs ? Jobs->ServerTrySeatPlate(Zone, Plate, By) : EEvaPlateSeatAnswer::NoJob;
}

void TTMEvaAccess::NotifyPlateUnseated(const UObject* WorldContextObject, EShipDamageZone Zone, ARepairTool* Plate, FName Why)
{
	if (UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject))
	{
		Jobs->ServerPlateUnseated(Zone, Plate, Why);
	}
}

void TTMEvaAccess::NotifyDishSeated(const UObject* WorldContextObject, bool bSeated, APawn* By)
{
	if (UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject))
	{
		Jobs->ServerDishSeated(bSeated, By);
	}
}

bool TTMEvaAccess::RegisterJobProp(const UObject* WorldContextObject, EShipDamageZone Zone, AActor* Prop)
{
	UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	if (!Jobs || !Prop)
	{
		return false;
	}
	Jobs->RegisterJobProp(Zone, Prop);
	return true;
}

bool TTMEvaAccess::IsDishOnMast(const UObject* WorldContextObject, bool& bOutKnown)
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	bOutKnown = Jobs != nullptr;
	return Jobs && Jobs->IsDishOnMast();
}

float TTMEvaAccess::GetPryProgress01(const UObject* WorldContextObject, EShipDamageZone Zone)
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	return Jobs ? FMath::Clamp(Jobs->GetPryProgress01(Zone), 0.0f, 1.0f) : 0.0f;
}

bool TTMEvaAccess::IsPrying(const UObject* WorldContextObject, EShipDamageZone Zone)
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	return Jobs && Jobs->IsPrying(Zone);
}

bool TTMEvaAccess::GetJunkPeelLiftDeg(const UObject* WorldContextObject, uint8 JunkBit, float& OutLiftDeg)
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(WorldContextObject);
	if (!Jobs)
	{
		return false;
	}
	OutLiftDeg = Jobs->GetTuning().PeelLiftPerStrokeDeg * static_cast<float>(Jobs->GetJob(EShipDamageZone::Nose).GetStrokes(JunkBit));
	return true;
}

UStaticMeshComponent* TTMEvaAccess::GetJunkComponent(const UObject* WorldContextObject, uint8 JunkBit)
{
	const AShipNoseZoneActor* Nose = Cast<AShipNoseZoneActor>(AShipDamageZoneActor::FindZoneActor(WorldContextObject, EShipDamageZone::Nose));
	return Nose ? Nose->GetJunkComponent(JunkBit) : nullptr;
}
