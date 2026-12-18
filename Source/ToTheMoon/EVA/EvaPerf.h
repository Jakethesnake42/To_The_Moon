// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"

/**
 *  F6b frame-time timers (physics-netcode). Each EVA job physics piece adds its game-thread time to a slot; with
 *  ttm.Eva.PerfLog 1 the job physics subsystem logs the averages every 5 s ("[EVA] Perf: ..."). Cheap: two clock reads a
 *  scope.
 */
namespace TTMEvaPerf
{
	enum class ESlot : uint8
	{
		Belts,			// UEvaToolBeltComponent ticks (clips, dangles, bring-along, cords)
		Plates,			// the server plate update (snap cone, guards, drift)
		PlateGuard,		// the held plate's through-the-hull check
		Weightless,		// the weightless pass
		Junk,			// the junk tumble watch
		HoldClearance,	// the grabber's hold clearance trace (hull plates)
		RailSight,		// EVA movement: rail line-of-sight
		DishMount,		// AEvaAntennaMount ticks
		Pods,			// AEvaThrusterPod ticks
		Tow,			// F6c: the tow hand-hold and the adrift drift cap in the EVA move, the server's tow checks
		Hazards,		// F6c: the asteroid shake-off and near-miss shove (server, per event)
		Count
	};

	struct FTotals
	{
		double Seconds[static_cast<int32>(ESlot::Count)] = {};
		int32 Calls[static_cast<int32>(ESlot::Count)] = {};
	};

	TOTHEMOON_API FTotals& GetTotals();
	TOTHEMOON_API const TCHAR* GetSlotName(ESlot Slot);

	struct FScope
	{
		explicit FScope(ESlot InSlot) : Slot(InSlot), Start(FPlatformTime::Seconds()) {}
		~FScope()
		{
			FTotals& Totals = GetTotals();
			Totals.Seconds[static_cast<int32>(Slot)] += FPlatformTime::Seconds() - Start;
			++Totals.Calls[static_cast<int32>(Slot)];
		}
		ESlot Slot;
		double Start;
	};
}
