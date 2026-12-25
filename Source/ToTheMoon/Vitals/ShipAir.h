// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Vitals/CrewVitalsTypes.h"

class AActor;
class UWorld;
enum class EOutsideCause : uint8;

/**
 *  Stage 17 V1: the air a crew member breathes (Docs/Vitals_Plan.md "Rooms and air"). Any side: it reads only state
 *  that already replicates (outside state, the airlock and hold door, the leaks, the ship interior volume, nav mode),
 *  so every machine shows the same cause. Nothing here replicates.
 *   - Outside (UOutsideStateComponent not Inside, or the EVA bridge says outside): Space; the ring (the economy hood's
 *     slower rates) only for a blowout ejection's float ring (HasEconomyHood), not for walking or unclipping out (Self).
 *   - Hold (the airlock room): Vented, else Drafted (rear door open in Flight or Docking), else Holed (CargoHold
 *     leaking), else Good.
 *   - Fore (the ship interior, not the hold): Drafted when the hold is Vented or Drafted and the inner door is open, else
 *     Holed (Nose, CabinPort, CabinStarboard leaking), else Good.
 *   - Off ship: Good.
 */
namespace TTMShipAir
{
	/** The unsuited outside rates use the bubble hood only when the float ring came from a blowout ejection (any cause
	 *  but None and Self). */
	TOTHEMOON_API bool HasEconomyHood(bool bFloatRing, EOutsideCause Cause);

	/** Where Person breathes now and how that air is. */
	TOTHEMOON_API FTTMAirReading Read(const AActor* Person);

	/** The hold's and fore's condition right now (for AirShow and the debug). */
	TOTHEMOON_API FTTMAirReading ReadSpace(const UObject* WorldContextObject, ETTMAirSpace Space);

	/** The short cause for the vitals row: "outside", "outside, no suit", "hold vented", "hold open", "cabin draft",
	 *  "hull hole", "2 hull holes"; empty for good air. */
	TOTHEMOON_API FString CauseText(const FTTMAirReading& Reading, bool bSuited);

	/** "Outside, ring", "Hold, vented", "Fore, 2 holes" for debug lines. */
	TOTHEMOON_API FString Describe(const FTTMAirReading& Reading);

	/** Debug (local, not in Shipping): AirShow on this machine draws the hold and fore spaces and their condition. */
	TOTHEMOON_API bool& AirShowEnabled();
	TOTHEMOON_API void DrawAirShow(const UWorld* World);
}
