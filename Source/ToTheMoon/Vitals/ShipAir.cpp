// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/ShipAir.h"
#include "Damage/AirLeakComponent.h"
#include "Damage/ShipDamageTypes.h"
#include "DrawDebugHelpers.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/OutsideStateComponent.h"
#include "Engine/World.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/HoldDoor.h"

namespace TTMShipAirLocal
{
	/** The rear door is not fully shut while the ship flies or docks (the vitals drain gate's two modes; the EVA rule
	 *  TTMEvaAccess::IsRearDoorOpenInFlight is Flight only). */
	bool ShipAirRearDoorOpenAloft(const UObject* WorldContextObject)
	{
		const AEvaAirlock* Airlock = AEvaAirlock::Get(WorldContextObject);
		const AHoldDoor* Door = Airlock ? Airlock->GetOuterDoor() : nullptr;
		if (!Door || Door->IsFullyClosed())
		{
			return false;
		}
		const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
		const EShipNavMode Mode = Nav ? Nav->GetNavMode() : EShipNavMode::Parked;
		return Mode == EShipNavMode::Flight || Mode == EShipNavMode::Docking;
	}

	int32 ShipAirCountLeaks(const UObject* WorldContextObject, std::initializer_list<EShipDamageZone> Zones)
	{
		const UAirLeakComponent* Leaks = UAirLeakComponent::Get(WorldContextObject);
		if (!Leaks)
		{
			return 0;
		}
		int32 Count = 0;
		for (const EShipDamageZone Zone : Zones)
		{
			Count += Leaks->IsZoneLeaking(Zone) ? 1 : 0;
		}
		return Count;
	}

	FTTMAirReading ShipAirHold(const UObject* WorldContextObject)
	{
		FTTMAirReading Out;
		Out.Space = ETTMAirSpace::Hold;
		if (TTMEvaAccess::IsHoldVented(WorldContextObject))
		{
			Out.Condition = ETTMAirCondition::Vented;
		}
		else if (ShipAirRearDoorOpenAloft(WorldContextObject))
		{
			Out.Condition = ETTMAirCondition::Drafted;
		}
		else
		{
			Out.Holes = ShipAirCountLeaks(WorldContextObject, { EShipDamageZone::CargoHold });
			Out.Condition = Out.Holes > 0 ? ETTMAirCondition::Holed : ETTMAirCondition::Good;
		}
		return Out;
	}

	FTTMAirReading ShipAirFore(const UObject* WorldContextObject)
	{
		FTTMAirReading Out;
		Out.Space = ETTMAirSpace::Fore;
		const FTTMAirReading Hold = ShipAirHold(WorldContextObject);
		const bool bHoldBad = Hold.Condition == ETTMAirCondition::Vented || Hold.Condition == ETTMAirCondition::Drafted;
		if (bHoldBad && !TTMEvaAccess::IsHoldSealedOff(WorldContextObject))
		{
			Out.Condition = ETTMAirCondition::Drafted;
			return Out;
		}
		Out.Holes = ShipAirCountLeaks(WorldContextObject, { EShipDamageZone::Nose, EShipDamageZone::CabinPort, EShipDamageZone::CabinStarboard });
		Out.Condition = Out.Holes > 0 ? ETTMAirCondition::Holed : ETTMAirCondition::Good;
		return Out;
	}

	const TCHAR* ShipAirConditionName(ETTMAirCondition Condition)
	{
		switch (Condition)
		{
		case ETTMAirCondition::Good:	return TEXT("good");
		case ETTMAirCondition::Holed:	return TEXT("holed");
		case ETTMAirCondition::Drafted:	return TEXT("drafted");
		case ETTMAirCondition::Vented:	return TEXT("vented");
		case ETTMAirCondition::Space:	return TEXT("space");
		}
		return TEXT("?");
	}

	const TCHAR* ShipAirSpaceName(ETTMAirSpace Space)
	{
		switch (Space)
		{
		case ETTMAirSpace::OffShip:	return TEXT("Off ship");
		case ETTMAirSpace::Outside:	return TEXT("Outside");
		case ETTMAirSpace::Hold:	return TEXT("Hold");
		case ETTMAirSpace::Fore:	return TEXT("Fore");
		}
		return TEXT("?");
	}
}

uint8 FTTMAirReading::Pack() const
{
	return static_cast<uint8>((static_cast<uint8>(Space) & 0x3) | ((static_cast<uint8>(Condition) & 0x7) << 2)
		| (bFloatRing ? 0x20 : 0) | ((FMath::Clamp(Holes, 0, 3) & 0x3) << 6));
}

FTTMAirReading FTTMAirReading::Unpack(uint8 Packed)
{
	FTTMAirReading Out;
	Out.Space = static_cast<ETTMAirSpace>(Packed & 0x3);
	Out.Condition = static_cast<ETTMAirCondition>((Packed >> 2) & 0x7);
	Out.bFloatRing = (Packed & 0x20) != 0;
	Out.Holes = (Packed >> 6) & 0x3;
	return Out;
}

FTTMAirReading TTMShipAir::Read(const AActor* Person)
{
	using namespace TTMShipAirLocal;
	FTTMAirReading Out;
	if (!Person)
	{
		return Out;
	}
	const UOutsideStateComponent* OutsideState = UOutsideStateComponent::Get(Person);
	const ACharacter* Character = Cast<ACharacter>(Person);
	if ((OutsideState && OutsideState->IsOutside()) || (Character && TTMEvaPhysicsBridge::IsOutside(Character)))
	{
		Out.Space = ETTMAirSpace::Outside;
		Out.Condition = ETTMAirCondition::Space;
		Out.bFloatRing = OutsideState && HasEconomyHood(OutsideState->GetNetState().bFloatRing, OutsideState->GetCause());
		return Out;
	}
	const FVector At = Person->GetActorLocation();
	if (TTMEvaAccess::IsInAirlockRoom(Person, At))
	{
		return ShipAirHold(Person);
	}
	const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(Person);
	if (Interior && Interior->ContainsPoint(At))
	{
		return ShipAirFore(Person);
	}
	return Out;
}

FTTMAirReading TTMShipAir::ReadSpace(const UObject* WorldContextObject, ETTMAirSpace Space)
{
	using namespace TTMShipAirLocal;
	switch (Space)
	{
	case ETTMAirSpace::Hold:	return ShipAirHold(WorldContextObject);
	case ETTMAirSpace::Fore:	return ShipAirFore(WorldContextObject);
	case ETTMAirSpace::Outside:
	{
		FTTMAirReading Out;
		Out.Space = ETTMAirSpace::Outside;
		Out.Condition = ETTMAirCondition::Space;
		return Out;
	}
	default:					return FTTMAirReading();
	}
}

FString TTMShipAir::CauseText(const FTTMAirReading& Reading, bool bSuited)
{
	switch (Reading.Condition)
	{
	case ETTMAirCondition::Space:	return bSuited ? TEXT("outside") : TEXT("outside, no suit");
	case ETTMAirCondition::Vented:	return TEXT("hold vented");
	case ETTMAirCondition::Drafted:	return Reading.Space == ETTMAirSpace::Hold ? TEXT("hold open") : TEXT("cabin draft");
	case ETTMAirCondition::Holed:	return Reading.Holes > 1 ? FString::Printf(TEXT("%d hull holes"), Reading.Holes) : FString(TEXT("hull hole"));
	default:						return FString();
	}
}

FString TTMShipAir::Describe(const FTTMAirReading& Reading)
{
	using namespace TTMShipAirLocal;
	FString Out = FString::Printf(TEXT("%s, %s"), ShipAirSpaceName(Reading.Space), ShipAirConditionName(Reading.Condition));
	if (Reading.Condition == ETTMAirCondition::Holed)
	{
		Out += FString::Printf(TEXT(" (%d)"), Reading.Holes);
	}
	if (Reading.bFloatRing)
	{
		Out += TEXT(", ring");
	}
	return Out;
}

bool TTMShipAir::HasEconomyHood(bool bFloatRing, EOutsideCause Cause)
{
	// [Coordinator, 24 Dec 2026] the crew economy hood comes only with a blowout ejection (the burst, the door pop, the
	// lever, the interlock); someone who walked or unclipped out unsuited (Self) has the float ring but no hood
	return bFloatRing && Cause != EOutsideCause::None && Cause != EOutsideCause::Self;
}

bool& TTMShipAir::AirShowEnabled()
{
	static bool bEnabled = false;
	return bEnabled;
}

void TTMShipAir::DrawAirShow(const UWorld* World)
{
#if !UE_BUILD_SHIPPING
	using namespace TTMShipAirLocal;
	if (!AirShowEnabled() || !World)
	{
		return;
	}
	auto ColourFor = [](const FTTMAirReading& Reading)
	{
		switch (Reading.Condition)
		{
		case ETTMAirCondition::Good:	return FColor::Green;
		case ETTMAirCondition::Holed:	return FColor::Yellow;
		case ETTMAirCondition::Drafted:	return FColor::Orange;
		default:						return FColor::Red;
		}
	};
	auto DrawSpace = [World, &ColourFor](const AActor* Volume, const FTTMAirReading& Reading, const TCHAR* Label)
	{
		if (!Volume)
		{
			return;
		}
		FVector Centre;
		FVector Extent;
		Volume->GetActorBounds(true, Centre, Extent);
		const FColor Colour = ColourFor(Reading);
		DrawDebugBox(World, Centre, Extent, Colour, false, -1.0f, 0, 2.0f);
		DrawDebugString(World, Centre + FVector(0.0f, 0.0f, Extent.Z), FString::Printf(TEXT("%s: %s"), Label, *Describe(Reading)),
			nullptr, Colour, 0.0f, true);
	};
	DrawSpace(AEvaAirlock::Get(World), ShipAirHold(World), TEXT("HOLD"));
	DrawSpace(AShipInteriorVolume::Get(World), ShipAirFore(World), TEXT("FORE (ship interior)"));
#endif
}
