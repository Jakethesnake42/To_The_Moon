// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Damage/ShipDamageTypes.h"
#include "Repair/RepairTypes.h"
#include "EvaJobTypes.generated.h"

class APawn;
class ARepairTool;

/** F6b: physics-netcode's plate snap asks UEvaJobComponent::ServerTrySeatPlate; this is the answer. */
UENUM(BlueprintType)
enum class EEvaPlateSeatAnswer : uint8
{
	/** Nothing to rivet here (not Patched, a plate already seated, frozen): do nothing. */
	NoJob,
	/** Snap it flush: the rivet job starts. */
	Seat,
	/** The zone is Holed: the draft blows the plate off (push it away, let it drift). The refusal is already sent. */
	BlowOff
};

/** F6b: the step a zone's outside job needs next (the HUD, the floating marker, the job point's Use box). */
enum class EEvaJobStep : uint8
{
	None,
	/** Dented: mallet hits. */
	Hit,
	/** Patched, no plate seated: bring a hull plate. */
	PlacePlate,
	/** Plate seated, waiting for the solo clamps (or a second pair of hands). */
	HoldPlate,
	/** Plate seated and held or clamped: rivet. */
	Rivet,
	/** Nose junk: scrape. */
	Scrape,
	/** Thruster Broken, not straight yet: pry. */
	Pry,
	/** Thruster straight / dish seated: wrench bolts. */
	Bolt,
	/** Antenna Broken, dish not seated: catch the dish and plug it in. */
	CatchDish,
	/** Holed: patch it inside first. */
	PatchInsideFirst
};

/** F6b: what the last step was (the one-shot sound and effect every machine plays at the job point). */
UENUM()
enum class EEvaJobStepKind : uint8
{
	None,
	Hit,
	Rivet,
	Stroke,
	JunkCleared,
	Bolt,
	PryDone,
	PlateSeated,
	PlateClamped,
	PlateBlownOff,
	DishSeated,
	Fixed
};

/**
 *  F6b outside job numbers (Docs/EVA_Plan.md "The outside jobs (F6b)"; every one a PLACEHOLDER for playtest). On the
 *  mission template (UMissionTemplate::EvaJobTuning); UEvaJobComponent copies them at MissionStart and replicates them so
 *  the HUD's counts match the server.
 */
USTRUCT(BlueprintType)
struct FEvaJobTuning
{
	GENERATED_BODY()

	/** Mallet hits that bang a dent out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Dent", meta = (ClampMin = "1", ClampMax = "20"))
	int32 DentHits = 5;

	/** The least time between two counted hits on one job point (a faster swing clangs and does nothing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Dent", meta = (ClampMin = "0", Units = "Seconds"))
	float MalletCooldownSeconds = 0.6f;

	/** Rivets that fix a seated plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Rivet", meta = (ClampMin = "1", ClampMax = "8"))
	int32 Rivets = 4;

	/** Use held with the rivet gun per rivet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Rivet", meta = (ClampMin = "0.1", Units = "Seconds"))
	float RivetSeconds = 1.5f;

	/** Rivets in a full rivet gun battery (one charge each; refilled at MissionStart). 16 = the rack's 4 plates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Rivet", meta = (ClampMin = "1"))
	int32 RivetGunBatteryRivets = 16;

	/** Solo mode: a seated plate's magnetic clamps hold it on by themselves after this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Rivet", meta = (ClampMin = "0", Units = "Seconds"))
	float SoloClampSeconds = 2.0f;

	/** The plate snaps onto the seat within this distance and angle (physics-netcode's snap reads them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Rivet", meta = (ClampMin = "1", Units = "Centimeters"))
	float PlateSnapDistanceCm = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Rivet", meta = (ClampMin = "1", ClampMax = "90", Units = "Degrees"))
	float PlateSnapAngleDeg = 30.0f;

	/** A seated plate knocked off by a new hit on its zone leaves at this speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Rivet", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float KnockOffSpeedCmS = 150.0f;

	/** Scraper strokes that peel one junk piece. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Scrape", meta = (ClampMin = "1", ClampMax = "10"))
	int32 StrokesPerPiece = 3;

	/** One stroke: Use held this long while dragging the view across the piece. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Scrape", meta = (ClampMin = "0.1", Units = "Seconds"))
	float StrokeSeconds = 0.8f;

	/** The view must sweep at least this far during a stroke (a drag, not a poke). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Scrape", meta = (ClampMin = "0", Units = "Degrees"))
	float StrokeMinDragDeg = 6.0f;

	/** Each stroke tips the piece this far off the glass about its PeelEdge (cosmetic). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Scrape", meta = (ClampMin = "0", ClampMax = "45", Units = "Degrees"))
	float PeelLiftPerStrokeDeg = 10.0f;

	/** Pry seconds that bend a pod straight (solo). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Pry", meta = (ClampMin = "0.1", Units = "Seconds"))
	float PrySeconds = 3.0f;

	/** The pry counts while the view is held at least this far below where the hold started (pull back). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Pry", meta = (ClampMin = "0", ClampMax = "60", Units = "Degrees"))
	float PryPullDownDeg = 10.0f;

	/** A second suited crew member outside within HelperReachCm of the job speeds the hold-type step by this factor
	 *  (the pry; the plate needs no clamp wait while someone else holds it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Co-op", meta = (ClampMin = "1", ClampMax = "4"))
	float TwoPersonSpeedUp = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Co-op", meta = (ClampMin = "10", Units = "Centimeters"))
	float HelperReachCm = 150.0f;

	/** Wrench bolts on a pried pod / a seated dish, and the hold per bolt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Bolts", meta = (ClampMin = "1", ClampMax = "8"))
	int32 PodBolts = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Bolts", meta = (ClampMin = "1", ClampMax = "8"))
	int32 DishBolts = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|Bolts", meta = (ClampMin = "0.1", Units = "Seconds"))
	float BoltSeconds = 1.0f;

	/** The working reach: eyes to the job point (or the junk piece), plus a little lag slack on the server. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs", meta = (ClampMin = "10", Units = "Centimeters"))
	float ReachCm = 150.0f;

	/** How long Gibby's job PA lines stay up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA Jobs|PA", meta = (ClampMin = "1", Units = "Seconds"))
	float PASeconds = 6.0f;
};

/**
 *  F6b: one zone's outside job progress (UEvaJobComponent, one per zone, replicated). Progress belongs to the zone state
 *  and junk it was made on (ForState / ForJunk): the server clears it when either changes under it (a new hit).
 */
USTRUCT(BlueprintType)
struct FEvaZoneJobNetState
{
	GENERATED_BODY()

	UPROPERTY()
	EShipZoneState ForState = EShipZoneState::Intact;

	UPROPERTY()
	uint8 ForJunk = 0;

	/** Dent: mallet hits so far. */
	UPROPERTY()
	uint8 Hits = 0;

	/** Rivet: rivets so far on the seated plate. */
	UPROPERTY()
	uint8 Rivets = 0;

	/** Thruster / dish: wrench bolts so far. */
	UPROPERTY()
	uint8 Bolts = 0;

	/** Nose junk: scraper strokes on each piece (tray, tape, foil). */
	UPROPERTY()
	uint8 StrokesTray = 0;

	UPROPERTY()
	uint8 StrokesTape = 0;

	UPROPERTY()
	uint8 StrokesFoil = 0;

	/** Thruster: 0 = kinked 25 degrees, 1 = straight (the pod's angle reads it). */
	UPROPERTY()
	float PryProgress = 0.0f;

	/** Someone is prying it right now (the creak). */
	UPROPERTY()
	bool bPrying = false;

	/** Rivet: a hull plate sits on the seat (physics-netcode's snap), and the solo clamps hold it. */
	UPROPERTY()
	bool bPlateSeated = false;

	UPROPERTY()
	bool bPlateClamped = false;

	UPROPERTY()
	TObjectPtr<ARepairTool> SeatedPlate = nullptr;

	/** Antenna: the dish is plugged into the mast socket (physics-netcode's snap). */
	UPROPERTY()
	bool bDishSeated = false;

	/** Up by one on every step (wraps): every machine plays LastStep's sound once, except the one that predicted it. */
	UPROPERTY()
	uint8 StepSerial = 0;

	UPROPERTY()
	EEvaJobStepKind LastStep = EEvaJobStepKind::None;

	/** The PlayerState id of whoever made the last step (-1 = nobody / the server). */
	UPROPERTY()
	int32 LastStepPlayerId = -1;

	/** How the last finished job fixed the zone (the Fixed step's sound and PA line; kept through ClearProgress). */
	UPROPERTY()
	EShipZoneFixedBy DoneFixedBy = EShipZoneFixedBy::None;

	/** Nose: junk pieces left after the last JunkCleared step (0: the windshield-clear PA line). */
	UPROPERTY()
	uint8 LastJunkLeft = 0;

	// ---- Server only (not replicated) ----

	/** When the plate seated (the solo clamp clock), and when the last mallet hit counted. */
	double PlateSeatedTime = -1.0;
	double LastHitTime = -1.0;

	uint8 GetStrokes(uint8 JunkBit) const;
	void SetStrokes(uint8 JunkBit, uint8 Value);

	/** Clears the progress (keeps the serials). */
	void ClearProgress();
};

/** F6b shared helpers. */
namespace TTMEvaJobs
{
	/** The tool kinds with a lanyard (mallet, rivet gun, scraper, pry bar, wrench). */
	TOTHEMOON_API bool HasLanyardKind(ERepairToolKind Kind);
	TOTHEMOON_API bool HasLanyard(const ARepairTool* Tool);

	/** Any side: a tool the overboard rules leave alone outside: its lanyard is clipped, or it is a plate seated on a job. */
	TOTHEMOON_API bool IsKeptOutside(const ARepairTool* Tool);

	/** The tool a step needs (Wrench for bolts; HullPlate for placing; PatchPlate = "none"). False for no tool. */
	TOTHEMOON_API bool GetToolForStep(EEvaJobStep Step, ERepairToolKind& OutKind);

	/** Short HUD words: "MALLET", "RIVET GUN", ... */
	TOTHEMOON_API FText GetToolMarkerText(ERepairToolKind Kind);

	/** The three junk bits in scrape order (tray, tape, foil). */
	TOTHEMOON_API const uint8* GetJunkBits(int32& OutCount);

	/** "tray", "tape", "foil". */
	TOTHEMOON_API const TCHAR* GetJunkId(uint8 JunkBit);
}
