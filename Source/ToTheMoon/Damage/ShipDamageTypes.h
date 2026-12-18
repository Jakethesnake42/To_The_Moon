// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ShipDamageTypes.generated.h"

/** Log category for ship damage zones, the hull, fires, the repair bill and the tow. */
DECLARE_LOG_CATEGORY_EXTERN(LogShipDamage, Log, All);

/**
 *  The ship's damage zones (Docs/ShipFlightDamage_Plan.md section 3, Docs/Economy.md "Ship damage"). Names follow
 *  Data/Milestone4F_Damage.csv. The art (Docs/Art/DamageZones_Brief.md) calls two of them differently: Hold = CargoHold,
 *  ThrusterPort / ThrusterStarboard = ThrusterLeft / ThrusterRight (port is the pilot's left). The Hull Status Board's
 *  sockets keep the art names. Stored by value in replicated arrays: add new zones at the end, before Count.
 */
UENUM(BlueprintType)
enum class EShipDamageZone : uint8
{
	Nose,
	CabinPort,
	CabinStarboard,
	CargoHold,
	EngineBay,
	ThrusterLeft,
	ThrusterRight,
	Antenna,
	Count		UMETA(Hidden)
};

/**
 *  A zone's state. Hull zones (nose, cabins, hold, engine bay) go Intact -> Dented -> Holed, Holed -> Patched (inside
 *  patch, F5) -> Fixed (outside rivet, F6). Parts (thrusters, antenna) have no Patched: their Holed reads "Broken".
 *  On fire is a separate flag (cabins and engine bay only). Ordered by value for the board only; use
 *  ShipDamage::GetStateSeverity to compare how bad two states are.
 */
UENUM(BlueprintType)
enum class EShipZoneState : uint8
{
	Intact,
	Dented,
	Patched,
	/** Holed for hull zones, Broken for parts. */
	Holed,
	/** Repaired from outside (riveted plate, bent back, re-seated). Free on the bill, no hull loss. */
	Fixed
};

/** F6b: how a Fixed zone was fixed (its look: Docs/Art/EVA_Brief.md sections 15-18). Stored on FShipZoneNetState; None
 *  for every state but Fixed. Add new values at the end. */
UENUM(BlueprintType)
enum class EShipZoneFixedBy : uint8
{
	None,
	/** A hull plate riveted on outside (inside: the _Riveted panel; outside: SM_ZoneOut_RivetedPlate). */
	Riveted,
	/** A dent hammered out with the mallet (inside: the _Intact panel; outside: SM_ZoneOut_BangedOut, the chalk OK). */
	BangedOut,
	/** A thruster pod pried straight and bolted (splint and bolts). */
	Bolted,
	/** The antenna dish plugged back into the mast and bolted (taped collar). */
	Reseated
};

/** How hard a hit is. Light moves a zone one step (Intact/Fixed -> Dented, Dented/Patched -> Holed); Heavy holes it. */
UENUM(BlueprintType)
enum class EShipHitSeverity : uint8
{
	Light,
	Heavy
};

/**
 *  One zone's replicated state (one small struct per zone, Docs/ShipFlightDamage_Plan.md section 3). Clients swap meshes
 *  and effects locally from it; the scorch and worst-state fields let late joiners draw the same marks.
 */
USTRUCT(BlueprintType)
struct FShipZoneNetState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	EShipZoneState State = EShipZoneState::Intact;

	/** Burning (cabins and engine bay only). Adds hull loss and spreads to a neighbour every FireSpreadSeconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	bool bOnFire = false;

	/** Has burned this mission: the scorch marks stay until the next mission (the ship starts it repaired). */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	bool bScorched = false;

	/** The worst state this mission (Dented or Holed; Patched counts as Holed): the engine bay's box scorch stays. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	EShipZoneState WorstState = EShipZoneState::Intact;

	/** Nose only: space junk stuck on the windshield, one bit per piece (1 tray, 2 tape, 4 foil). F6 scrapes them off. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	uint8 JunkMask = 0;

	/** F7a, nose only: where each junk piece sits (ShipDamage::GetJunkSpot), 2 bits a piece (tray bits 0-1, tape 2-3,
	 *  foil 4-5): 0 the pilot's front pane over the reticle, 1 the pilot's side pane, 2 the pilot's front pane higher up.
	 *  The server gives each new piece the first free spot (ShipDamage::AssignJunkSpots), so every machine agrees. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	uint8 JunkSpots = 0;

	/** Up by one on every hit (wraps, never 0 after the first hit): every machine plays the hit burst on a change. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	uint8 HitSerial = 0;

	/** F6b: how the zone was fixed while State is Fixed (None otherwise). */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	EShipZoneFixedBy FixedBy = EShipZoneFixedBy::None;

	bool operator==(const FShipZoneNetState& Other) const
	{
		return State == Other.State && bOnFire == Other.bOnFire && bScorched == Other.bScorched
			&& WorstState == Other.WorstState && JunkMask == Other.JunkMask && JunkSpots == Other.JunkSpots && HitSerial == Other.HitSerial
			&& FixedBy == Other.FixedBy;
	}
	bool operator!=(const FShipZoneNetState& Other) const { return !(*this == Other); }
};

/** The ship-wide damage summary, replicated with the zones. */
USTRUCT(BlueprintType)
struct FShipDamageStatus
{
	GENERATED_BODY()

	/** Hull integrity in hull points: HullMax minus every zone's loss (state plus fire), floored at 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 Hull = 100;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 HullMax = 100;

	/** The hull reached 0 before the docking clamps locked: the Gopher Recovery Tug tows the ship in (one tow line). */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	bool bTowed = false;

	/** The repair bill was read from the zones when the nav mode went Docked (or at Payout): later repairs don't count. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	bool bBillFrozen = false;

	/** What the frozen bill came to (credits), and the hull at that moment. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 FrozenBill = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 HullAtFreeze = 100;
};

/**
 *  Repair prices and hull loss for one zone (Data/Milestone4F_Damage.csv: RepairPrice.<Zone>.<State>,
 *  HullLoss.<Zone>.<State>). Intact and Fixed are always 0. Parts have no Patched state; zones that cannot burn have no
 *  fire crew fee or fire loss.
 */
USTRUCT(BlueprintType)
struct FShipZoneDamageTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Repair", meta = (ClampMin = "0"))
	int32 RepairDented = 0;

	/** Hull zones only (parts can't be patched). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Repair", meta = (ClampMin = "0"))
	int32 RepairPatched = 0;

	/** Holed (hull zones) or Broken (parts). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Repair", meta = (ClampMin = "0"))
	int32 RepairHoled = 0;

	/** "Depot fire crew": billed if the zone is still burning when the clamps lock, on top of the state's price. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Repair", meta = (ClampMin = "0"))
	int32 FireCrewFee = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Hull", meta = (ClampMin = "0"))
	int32 HullLossDented = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Hull", meta = (ClampMin = "0"))
	int32 HullLossPatched = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Hull", meta = (ClampMin = "0"))
	int32 HullLossHoled = 0;

	/** Extra loss while burning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Hull", meta = (ClampMin = "0"))
	int32 HullLossOnFire = 0;

	static FShipZoneDamageTuning Make(int32 InRepairDented, int32 InRepairPatched, int32 InRepairHoled, int32 InFireCrewFee,
		int32 InLossDented, int32 InLossPatched, int32 InLossHoled, int32 InLossOnFire)
	{
		FShipZoneDamageTuning Tuning;
		Tuning.RepairDented = InRepairDented;
		Tuning.RepairPatched = InRepairPatched;
		Tuning.RepairHoled = InRepairHoled;
		Tuning.FireCrewFee = InFireCrewFee;
		Tuning.HullLossDented = InLossDented;
		Tuning.HullLossPatched = InLossPatched;
		Tuning.HullLossHoled = InLossHoled;
		Tuning.HullLossOnFire = InLossOnFire;
		return Tuning;
	}
};

/**
 *  Ship damage numbers (Docs/Economy.md "Ship damage", Data/Milestone4F_Damage.csv; economy-designer owns them). On
 *  UMissionTemplate (DamageTuning); without a template asset (or on an asset saved before F3) these CSV defaults are used.
 */
USTRUCT(BlueprintType)
struct FShipDamageTuning
{
	GENERATED_BODY()

	FShipDamageTuning();

	/** Hull points of an undamaged ship (the hull dial's full scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Hull", meta = (ClampMin = "1"))
	int32 HullMax = 100;

	/** Hull at 0 before the clamps lock: one "Recovery tug" line replaces every zone and fire line. Must stay above the
	 *  largest possible repair bill (4,250). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Tow", meta = (ClampMin = "0"))
	int32 TowFee = 4500;

	/** A hit that leaves the engine bay Holed starts a fire this often (0-1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Fire", meta = (ClampMin = "0", ClampMax = "1"))
	float FireChanceEngineBay = 0.5f;

	/** A hit that leaves either cabin Holed starts a fire this often (0-1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Fire", meta = (ClampMin = "0", ClampMax = "1"))
	float FireChanceCabin = 0.2f;

	/** Every this long a fire burns, it hits one neighbouring zone once (a Light hit). 0 = fires never spread. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Fire", meta = (ClampMin = "0", Units = "Seconds"))
	float FireSpreadSeconds = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning Nose;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning CabinPort;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning CabinStarboard;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning CargoHold;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning EngineBay;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning ThrusterLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning ThrusterRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage|Zones")
	FShipZoneDamageTuning Antenna;

	const FShipZoneDamageTuning& GetZone(EShipDamageZone Zone) const;

	/** The bill's price for a zone left in State (0 for Intact, Fixed and states the zone doesn't have). */
	int32 GetRepairPrice(EShipDamageZone Zone, EShipZoneState State) const;

	/** Hull points lost by a zone in State, plus the fire loss while it burns. */
	int32 GetHullLoss(EShipDamageZone Zone, EShipZoneState State, bool bOnFire) const;

	/** A hit just left Zone Holed: the chance it catches fire (0 for zones that cannot burn). */
	float GetFireChance(EShipDamageZone Zone) const;
};

namespace ShipDamage
{
	constexpr int32 ZoneCount = static_cast<int32>(EShipDamageZone::Count);

	/** Junk pieces on the windshield (FShipZoneNetState::JunkMask bits). */
	constexpr uint8 JunkTray = 1;
	constexpr uint8 JunkTape = 2;
	constexpr uint8 JunkFoil = 4;
	constexpr uint8 JunkAll = JunkTray | JunkTape | JunkFoil;

	/** F7a junk spots (FShipZoneNetState::JunkSpots): the pilot's front pane, the pilot's side pane, the front pane higher. */
	constexpr int32 JunkSpotPilotFront = 0;
	constexpr int32 JunkSpotPilotSide = 1;
	constexpr int32 JunkSpotPilotFrontHigh = 2;

	/** Any side: the spot of one piece (a JunkMask bit) from JunkSpots. */
	TOTHEMOON_API int32 GetJunkSpot(uint8 JunkSpots, uint8 PieceBit);

	/** Server: JunkSpots after the mask goes from OldMask to NewMask: pieces that stay keep their spot, each new piece (tray,
	 *  tape, foil order) takes the first spot no remaining piece holds. */
	TOTHEMOON_API uint8 AssignJunkSpots(uint8 OldMask, uint8 OldSpots, uint8 NewMask);

	TOTHEMOON_API EShipDamageZone ZoneFromIndex(int32 Index);

	/** Thrusters and antenna: no Patched state, Holed reads "Broken", outside repairs only. */
	TOTHEMOON_API bool IsPartZone(EShipDamageZone Zone);

	/** Cabins and the engine bay. */
	TOTHEMOON_API bool CanZoneBurn(EShipDamageZone Zone);

	/** Nose, cabins, hold: a hole here leaks air (F5 builds the draft; Docs/ShipFlightDamage_Plan.md section 3). */
	TOTHEMOON_API bool CanZoneLeakAir(EShipDamageZone Zone);

	/** Where a fire in Zone spreads to (engine bay: hold or a thruster; a cabin: nose, hold or the other cabin). */
	TOTHEMOON_API void GetFireNeighbours(EShipDamageZone Zone, TArray<EShipDamageZone>& OutNeighbours);

	/** 0 Intact/Fixed, 1 Dented, 2 Patched, 3 Holed: "how bad". */
	TOTHEMOON_API int32 GetStateSeverity(EShipZoneState State);

	/** Player-facing names ("Cabin, port"; "patched hole"); UMETA names are editor-only (Docs/Gotchas.md). */
	TOTHEMOON_API FText GetZoneDisplayName(EShipDamageZone Zone);
	TOTHEMOON_API FText GetStateDisplayName(EShipDamageZone Zone, EShipZoneState State);

	/** Short ids for logs and debug commands: "Nose", "CabinPort", ...; "Dented", "Broken", ... */
	TOTHEMOON_API const TCHAR* GetZoneId(EShipDamageZone Zone);
	TOTHEMOON_API const TCHAR* GetStateId(EShipDamageZone Zone, EShipZoneState State);

	/** Debug parsing: zone ids plus the art names (Hold, ThrusterPort, ThrusterStarboard) and a few short forms. */
	TOTHEMOON_API bool ParseZone(const FString& Text, EShipDamageZone& OutZone);

	/** F6b: the FixedBy a plain SetZoneState(Fixed) gives a zone (hull: Riveted; thrusters: Bolted; antenna: Reseated). */
	TOTHEMOON_API EShipZoneFixedBy GetDefaultFixedBy(EShipDamageZone Zone);

	/** "riveted", "banged out", ... for logs and debug. */
	TOTHEMOON_API const TCHAR* GetFixedById(EShipZoneFixedBy FixedBy);
}
