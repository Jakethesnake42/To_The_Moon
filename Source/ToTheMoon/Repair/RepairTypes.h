// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Damage/ShipDamageTypes.h"
#include "RepairTypes.generated.h"

class AActor;

/** Log category for inside repairs (F5): tools, plates, welds, foam. Lines start with "[Repair]". */
DECLARE_LOG_CATEGORY_EXTERN(LogShipRepair, Log, All);

/**
 *  The repair tools (Docs/ShipFlightDamage_Plan.md F5.2). F6's outside tools extend ARepairTool with their own kinds:
 *  add new kinds at the end (stored by value in replicated state).
 */
UENUM(BlueprintType)
enum class ERepairToolKind : uint8
{
	PatchPlate,
	Welder,
	DuctTape,
	Wrench,
	Extinguisher,
	/** F6b outside tools (Docs/EVA_Plan.md "The outside jobs"): on the outside tool board, with lanyards. */
	Mallet,
	RivetGun,
	Scraper,
	PryBar,
	/** F6b: the 1 m hull plate from the airlock's rack (no lanyard: let go outside, it drifts off). */
	HullPlate,
	/** Stage 8: the purser's ticket punch (cheap stationery: lost value 0, a spare at the next MissionStart). */
	TicketPunch,
	/** Stage 9: the walk-up fare ticket book on the purser's hooks (stationery too: lost value 0). */
	TicketBook,
	/** Stage 17 V2.7: the spare air canister on the SPARE AIR rack (Vitals/AirCanister.h). */
	AirCanister
};

/** How a tool was lost (the bill line's wording). */
enum class ERepairToolLoss : uint8
{
	/** Out through a hole or the cargo door: "Lost overboard: wrench". */
	Overboard,
	/** Not aboard at lift-off: "Left on the dock at launch: wrench". */
	LeftOnDock,
	/** Debug or a reset: no bill. */
	NoBill
};

/** How a patch plate sits on its hole (F5.4). */
UENUM(BlueprintType)
enum class EPatchPlateSeat : uint8
{
	/** No plate on the hole. */
	None,
	/** Seated and held square by a crew member: the 10 s weld. */
	Held,
	/** Seated, nobody holding it: crooked on its magnets, the 20 s weld, pops off on a felt kick under 50 % welded. */
	Stuck
};

/**
 *  One zone's inside-repair state (F5.15), replicated by UShipRepairComponent, one per EShipDamageZone. F3's
 *  FShipZoneNetState is unchanged: the zone's damage state stays there; this is the job in progress on it.
 *  F5d adds the tape, the junction box step and the rail. Plugs (bags, crates, the human cork) live on F5c's
 *  UAirLeakComponent.
 */
USTRUCT(BlueprintType)
struct FShipZoneRepairNetState
{
	GENERATED_BODY()

	/** The plate on this zone's hole, and how it sits. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	EPatchPlateSeat PlateSeat = EPatchPlateSeat::None;

	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	TObjectPtr<AActor> Plate = nullptr;

	/** Weld progress 0..1. Stays on the zone when welding stops; a new hit on the zone sets it back to 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	float WeldProgress = 0.0f;

	/** Someone is welding this zone's plate right now (sparks, buzz). */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bWelding = false;

	/** Foam on the fire 0..1 (1 = out). Falls back while nobody sprays it. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	float FoamProgress = 0.0f;

	/** F5.5: tape over the hole (no leak, no draft) until TapeEndServerTime (game state server time). Still Holed. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bTaped = false;

	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	double TapeEndServerTime = 0.0;

	/** F5.6 (engine bay): the box step. The fuse is reseated with the wrench (sparks stop); the box door still has to be
	 *  shut ("Shut the box") for Patched. Cleared when the zone leaves Holed or is hit again. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bFuseReseated = false;

	/** F5.7 (cargo hold, cargo level): a tie-down point popped (separate from the zone state; never billed). */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bRailPopped = false;

	/** F5.7: bolted back with the wrench this mission (the splice plate shows until MissionStart). */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bRailBolted = false;

	/** F5.7: the popped tie-down's collision is on (server-decided once no body or player overlaps it; every machine
	 *  turns the collision on from this flag, so no machine decides it alone). Cleared on pop, bolt and reset. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bRailSolid = false;

	// ---- F5 art pass: cosmetic cues every machine reads (sounds and effects only; no rule depends on them) ----

	/** Someone is holding Use on this zone's tape job (the tape rips), or on its wrench job (the ratchet: the engine
	 *  bay's fuse, the hold's rail bolt). Server, from the Use hold's start and stop. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bTaping = false;

	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	bool bWrenching = false;

	/** The fire's size step on its spread clock (0, 1, 2 = the thirds: NS_Fire_Small User.Size 0.75 / 1.0 / 1.3; a step
	 *  up whoomphs). Server, from UShipDamageComponent's spread clock. 0 while not burning. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	uint8 FireSizeStep = 0;

	/** Up by one on each weld that patched this zone (the KA-CLANK and NS_WeldDone), and on each unwelded plate that
	 *  popped off the hole (the ploink and clang). Every machine plays them on a change (none on the first look). */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	uint8 WeldDoneSerial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	uint8 PlatePopSerial = 0;

	/** F5.7: the ATieDownPoint that popped (it refuses a strap and takes the bolt job), or null. */
	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	TObjectPtr<AActor> RailPoint = nullptr;
};

/**
 *  Inside-repair numbers (F5 spec, PLACEHOLDERS for playtest; economy-designer checks them, Docs/ShipFlightDamage_Plan.md
 *  F5.20). On the mission template (RepairTuning), so a designer changes them without code.
 */
USTRUCT(BlueprintType)
struct FShipRepairTuning
{
	GENERATED_BODY()

	// ---- Patch plate and welder (F5.4) ----

	/** Weld time with the plate held square (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "0.5", Units = "Seconds"))
	float WeldSecondsHeld = 10.0f;

	/** Weld time on a stuck, crooked plate (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "0.5", Units = "Seconds"))
	float WeldSecondsStuck = 20.0f;

	/** A stuck plate welded this far (0..1) is tacked: felt kicks no longer pop it off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "0", ClampMax = "1"))
	float TackedFraction = 0.5f;

	/** A plate seats when its centre comes this close to the hole point (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "1", Units = "Centimeters"))
	float SeatDistanceCm = 40.0f;

	/** ... facing the wall within this angle (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "1", ClampMax = "89"))
	float SeatAngleDeg = 30.0f;

	/** The nose's windshield hole sits low: a plate carried at a downward look meets it 40-50 degrees off, so the nose
	 *  takes a wider cone (2-player test). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "1", ClampMax = "89"))
	float SeatAngleDegNose = 55.0f;

	/** The welder works from this far: eyes to the plate (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "50", Units = "Centimeters"))
	float WeldReachCm = 150.0f;

	/** A stuck plate sits crooked by this much (degrees, random in the range, in the plate's plane). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "0", ClampMax = "45"))
	float StuckTiltMinDeg = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "0", ClampMax = "45"))
	float StuckTiltMaxDeg = 12.0f;

	/** The welder's cable from its SHIP POWER outlet (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Weld", meta = (ClampMin = "100", Units = "Centimeters"))
	float WelderCableCm = 900.0f;

	// ---- Duct tape (F5.5) ----

	/** Hold Use this long with the roll in hand to tape a hole (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Tape", meta = (ClampMin = "0.1", Units = "Seconds"))
	float TapeHoldSeconds = 3.0f;

	/** Tape holds this long, then peels off with a raspberry (s). Any hit on the ship or felt kick peels it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Tape", meta = (ClampMin = "1", Units = "Seconds"))
	float TapeLastsSeconds = 60.0f;

	/** The loose flap flutters (and the hiss creeps back) for the last this-many seconds; re-taping is allowed then (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Tape", meta = (ClampMin = "0", Units = "Seconds"))
	float TapeFlutterSeconds = 10.0f;

	// ---- Junction box (F5.6) ----

	/** Wrench: hold Use this long to reseat the fuse (s); then "Shut the box" (instant) for Patched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Junction box", meta = (ClampMin = "0.1", Units = "Seconds"))
	float BoxReseatSeconds = 3.0f;

	/** Smack it: chance it works (0..1, rolled on the server). Economy: stays 0.5 (Docs/Economy.md F5 item 8). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Junction box", meta = (ClampMin = "0", ClampMax = "1"))
	float SmackWorkChance = 0.5f;

	/** After a zap, that player cannot smack again for this long (anyone else can) (s). The lever if everyone smacks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Junction box", meta = (ClampMin = "0", Units = "Seconds"))
	float SmackLockoutSeconds = 3.0f;

	/** A zap shoves the smacker away from the box at this speed (cm/s; about 2 m) and they drop what they hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Junction box", meta = (ClampMin = "0"))
	float ZapShoveCmS = 300.0f;

	/** An engine bay fire put out while the box is still broken (fuse out) comes back after this long (s; 0 = never). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Junction box", meta = (ClampMin = "0", Units = "Seconds"))
	float FireRelightSeconds = 30.0f;

	// ---- The tie-down rail (F5.7) ----

	/** Wrench: hold Use this long on the popped tie-down to bolt it back (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Rail", meta = (ClampMin = "0.1", Units = "Seconds"))
	float RailBoltSeconds = 3.0f;

	/** The crate strapped to the popped point hops up this fast as it comes loose (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Rail", meta = (ClampMin = "0"))
	float RailHopCmS = 120.0f;

	// ---- Extinguisher (F5.8) ----

	/** Seconds of foam in a full extinguisher. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "0.5", Units = "Seconds"))
	float ExtinguisherChargeSeconds = 12.0f;

	/** Foam seconds on the fire's base that put a cabin fire out ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "0.1", Units = "Seconds"))
	float FoamSecondsCabin = 4.0f;

	/** ... and the engine bay fire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "0.1", Units = "Seconds"))
	float FoamSecondsEngineBay = 6.0f;

	/** Not sprayed, the foam count falls back this many seconds every second (dabbing does not work). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "0"))
	float FoamDecayPerSecond = 0.5f;

	/** The foam jet's length from the can (cm) and its full cone angle (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "50", Units = "Centimeters"))
	float FoamRangeCm = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "1", ClampMax = "90"))
	float FoamConeDeg = 20.0f;

	/** The flames have a size: the fire's base counts as inside the jet within this distance of its centre line (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "0", Units = "Centimeters"))
	float FoamFireRadiusCm = 30.0f;

	/** Recoil while spraying (cm/s), opposite the flat part of the aim. physics-netcode refines it (crouch, brace). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Fire", meta = (ClampMin = "0"))
	float RecoilCmS = 150.0f;

	// ---- Moods (F5.8; economy-designer prices them) ----

	/** Every passenger aboard loses MoodFireTick every this many seconds per burning cabin ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Moods", meta = (ClampMin = "0.5", Units = "Seconds"))
	float MoodFireCabinEverySeconds = 4.0f;

	/** ... and every this many seconds while the engine bay burns (smoke). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Moods", meta = (ClampMin = "0.5", Units = "Seconds"))
	float MoodFireEngineBayEverySeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Moods")
	float MoodFireTick = -1.0f;

	/** A passenger in the foam jet ("Hey!"), at most once every MoodFoamCooldownSeconds each. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Moods")
	float MoodFoamed = -2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Moods", meta = (ClampMin = "0", Units = "Seconds"))
	float MoodFoamCooldownSeconds = 10.0f;

	// ---- Lost tools (Docs/Economy.md "F5: inside repairs" item 4, Data/Milestone4F_Damage.csv LostToolValue.*): billed
	//      "Lost overboard: <tool>" (Cargo losses) when a tool goes out a hole or the door, or is left on the dock at
	//      lift-off. Not manifest cargo, so it never blocks EXEMPLARY: the fee is the sting. ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValuePlate = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueWelder = 500;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueDuctTape = 25;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueWrench = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueExtinguisher = 250;

	// F6b outside tools: values from Data/Milestone4F_Damage.csv LostToolValue.* rows (economy-designer, 17 Dec 2026). The lanyard tools are only lost
	// if their lanyard was never clipped (taken out by someone unsuited) or overboard through a hole inside.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueMallet = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueRivetGun = 300;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueScraper = 25;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValuePryBar = 50;

	/** A hull plate let go outside drifts away: billed like the inside patch plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueHullPlate = 100;

	/** Stage 17 V2.7: a spare air canister lost overboard. PLACEHOLDER (Docs/Vitals_Plan.md V2 numbers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Lost tools", meta = (ClampMin = "0"))
	int32 LostValueAirCanister = 50;

	int32 GetLostValue(ERepairToolKind Kind) const;

	/** Foam seconds that put Zone's fire out. */
	float GetFoamSecondsToPutOut(EShipDamageZone Zone) const;
};

namespace ShipRepair
{
	/** Zones with a plate job (F5.4): the nose and the walls (cabins, hold). The engine bay's "hole" is the junction box. */
	TOTHEMOON_API bool HasPlateJob(EShipDamageZone Zone);

	/** "Patch plate", "Welder", ... */
	TOTHEMOON_API FText GetToolDisplayName(ERepairToolKind Kind);

	/** "Plate", "Welder", "Tape", "Wrench", "Extinguisher" (debug commands). */
	TOTHEMOON_API const TCHAR* GetToolId(ERepairToolKind Kind);
	TOTHEMOON_API bool ParseToolId(const FString& Text, ERepairToolKind& OutKind);
}
