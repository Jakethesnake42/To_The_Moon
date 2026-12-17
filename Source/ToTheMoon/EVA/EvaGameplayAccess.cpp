// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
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
