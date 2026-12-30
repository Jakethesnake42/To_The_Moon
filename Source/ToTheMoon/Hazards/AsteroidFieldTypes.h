// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Damage/ShipDamageTypes.h"
#include "Flight/ShipFlyDamageTypes.h"
#include "AsteroidFieldTypes.generated.h"

/** Log category for the asteroid field (F4: generation, wake, hits, near misses). Lines start with "[Field]". */
DECLARE_LOG_CATEGORY_EXTERN(LogAsteroidField, Log, All);

/**
 *  Asteroid field (Docs/ShipFlightDamage_Plan.md, "F4 spec: asteroid field and radar"; stages F4a and F4b).
 *
 *  Nav space: X metres along the route from the home pad (the nav state's Distance), Y right, Z up (the nav state's
 *  Lateral and Vertical). Rocks live only in nav space: a rock is a straight line P0 + V x (t - BaseServerTime) with a
 *  spin. Every machine generates the same rocks from the replicated seed and wake snapshot (GenerateAsteroidField), and
 *  works out where they are at the ServerTime of the nav render state it draws, so ship and rocks are drawn at the same
 *  instant. Hits and near misses are decided on the server only.
 */

/** Where the field is in its life (replicated). */
UENUM(BlueprintType)
enum class EAsteroidFieldState : uint8
{
	/** No field this leg (template flag off, or no Cruise yet). */
	None,
	/** Cruise started with a field: it wakes when the ship is FieldSpawnLeadM short of the field start. */
	Planned,
	/** Woken: rocks exist, are drawn and can hit. */
	Active,
	/** FieldPassedAfterM behind the field end, or the ship left Flight: rocks cleared. */
	Passed
};

UENUM(BlueprintType)
enum class EAsteroidRockSize : uint8
{
	Small,
	Medium,
	Large
};

/** What a rock is for. Decor rocks are a separate list (never hit, never on the radar). */
UENUM(BlueprintType)
enum class EAsteroidRockKind : uint8
{
	/** Aimed to cross the ship's straight-ahead path at wake: the rocks that matter (about 50 % hit on AUTO). */
	Crosser,
	/** Spread through the lane, re-rolled off the straight-ahead path: only a pilot who swerves meets one. */
	Drifter,
	/** Galley trash aimed at the nose (F4.7): never damages; the server fires OnJunkContact (gameplay-coder, F4c). */
	Junk,
	/** NavRock debug rock. */
	Debug
};

/** What happened when a rock touched the hull (replicated in the hit list, and in the multicast). */
UENUM(BlueprintType)
enum class EAsteroidContactKind : uint8
{
	/** A real hit: ShipDamageComponent::ApplyHit, kick, nav jolt. */
	Hit,
	/** Inside the invulnerability window after a hit: no damage, a near-miss-sized kick and a scrape. */
	Glancing,
	/** Junk on the windshield: no damage, no kick. */
	Junk
};

/** Server-only passenger mood hooks (gameplay-coder wires them to PassengerManifestComponent, F4c). */
UENUM(BlueprintType)
enum class EAsteroidFieldMoodEvent : uint8
{
	/** A near miss, only the first MaxMoodNearMissesPerField of a field (spec: -2 each, "Whoa!"). */
	NearMiss,
	/** A damaging hit (not a glancing blow, not junk; spec: -5 to everyone aboard). */
	RockHit,
	/** The field ended with 0 hits and at least ThrillMinNearMisses near misses (Should: "What a ride!", +5). */
	ThrillRide
};

/**
 *  The rock hit shape of the 28 m ship (Docs/ShipLayout_Plan.md section 8, Docs/Art/ShipLayout_Brief.md "The ship, nose
 *  to tail"; the cabin refit, section 19.1, moved the cone joint and everything forward of it +2 m). Hull frame (HF) metres: origin at the aft bulkhead's outer face on the centre line at floor level, +X to the
 *  nose, +Y starboard, +Z up. Parts: the fuselage (a cylinder from the aft face to the cone), the nose (two tapered
 *  capsules through a mid station to the rounded tip), two engine pods (capsules under the wings at the tail) and two wings
 *  (thin plates, swept leading edge). Slightly generous on purpose: a rock that visibly touches the hull must count.
 */
USTRUCT(BlueprintType)
struct FAsteroidHullShape
{
	GENERATED_BODY()

	/** Where the HF origin is in the ship frame (m from the AShipExteriorRoot pivot, X to the nose, Y right, Z up). The
	 *  default puts the pivot at HF (15.0, 0, 1.85): mid-cabin, mid-height. Set it to minus the pivot's HF position. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull")
	FVector HullFrameOriginM = FVector(-15.0, 0.0, -1.85);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Fuselage")
	float FuselageAftXM = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Fuselage")
	float FuselageForeXM = 20.5f;

	/** The tube's centre height (belly -0.2, crown 3.7) and radius (half-width 2.2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Fuselage")
	float FuselageCentreZM = 1.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Fuselage", meta = (ClampMin = "0.1"))
	float FuselageRadiusM = 2.2f;

	/** The cone narrows from the fuselage's fore end through this station (the windshield) to the tip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Nose")
	FVector NoseMidM = FVector(23.5, 0.0, 0.85);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Nose", meta = (ClampMin = "0.05"))
	float NoseMidRadiusM = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Nose")
	FVector NoseTipM = FVector(27.2, 0.0, 0.3);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Nose", meta = (ClampMin = "0.05"))
	float NoseTipRadiusM = 0.25f;

	/** Engine pods (one each side at +-PodYM), tip to tip along X: moved 83 cm forward to clear the dock and the berth (ShipLayout_Plan
	 *  section 18). The pylon up into the wing (X 1.38-2.18) is left out: the wing plate covers it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Pods")
	float PodAftXM = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Pods")
	float PodForeXM = 2.43f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Pods")
	float PodYM = 3.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Pods")
	float PodZM = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Pods", meta = (ClampMin = "0.05"))
	float PodRadiusM = 0.34f;

	/** Wings (mirrored): root chord WingRootAftXM..WingRootForeXM at Y +-WingRootYM, tip chord WingRootAftXM..WingTipForeXM
	 *  at Y +-WingTipYM (straight trailing edge, swept leading edge), a plate at WingZM. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Wings")
	float WingRootAftXM = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Wings")
	float WingRootForeXM = 7.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Wings")
	float WingRootYM = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Wings")
	float WingTipYM = 4.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Wings")
	float WingTipForeXM = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Wings")
	float WingZM = 0.53f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull|Wings", meta = (ClampMin = "0.01"))
	float WingHalfThicknessM = 0.15f;

	void Sanitize();
};

/** Which part of the hull a point is nearest to (not replicated; the zone rule and the logs). */
enum class EAsteroidHullPart : uint8
{
	Body,	// the fuselage (and the whole capsule when bCompoundHull is off)
	Cone,	// the nose cone (two tapered capsules)
	Pod,
	Wing
};

/** The hull surface nearest a point (ship frame, m). */
struct FAsteroidHullPoint
{
	/** Signed distance from the surface (negative inside). */
	float DistanceM = 0.0f;
	FVector SurfaceM = FVector::ZeroVector;
	/** Outward surface normal (toward the point). */
	FVector Normal = FVector::ForwardVector;
	EAsteroidHullPart Part = EAsteroidHullPart::Body;
};

/**
 *  One asteroid field on a contract (UMissionTemplate::AsteroidField, category "Mission|Hazards"). Off by default, so the
 *  45 s cargo and 120 s passenger Cruise do not change. All numbers are PLACEHOLDERS for playtest (Docs/ShipFlightDamage_Plan.md
 *  F4.1-F4.5). The server copies it to every client once per mission: everyone generates the same rocks from it.
 *
 *  Designer knobs that change the feel most: CrosserMissFactor (how many crossers are on a collision course: 2 = about
 *  50 %), CrosserCount (how busy), HullRadiusM (how forgiving), InvulnerabilitySeconds, the Heavy thresholds (how much fast
 *  flying hurts), NearMissDistanceM (how often the cabin flinches).
 */
USTRUCT(BlueprintType)
struct FAsteroidFieldSpec
{
	GENERATED_BODY()

	/** A field on this contract's Cruise leg. Off: Cruise is exactly as before F4. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field")
	bool bEnabled = false;

	/** With the field on, the Cruise leg lasts at least this long on AUTO (s): leg = AutoCruiseSpeed x max(Cruise
	 *  AutoAdvanceSeconds, this). Cargo 45 -> 90, passenger stays 120. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta = (ClampMin = "10", Units = "Seconds"))
	float CruiseSecondsWithField = 90.0f;

	/** Field start, metres into the Cruise leg (10 s on AUTO), and its length (20 s on AUTO). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta = (ClampMin = "0"))
	float FieldStartM = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta = (ClampMin = "100"))
	float FieldLengthM = 2400.0f;

	/** The rocks are generated ("wake") when the ship is this far short of the field start (more than the radar range). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta = (ClampMin = "100"))
	float FieldSpawnLeadM = 1000.0f;

	/** The field is over (rocks cleared) this far behind its end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta = (ClampMin = "0"))
	float FieldPassedAfterM = 300.0f;

	// ---- Crossers (the rocks that matter) ----

	/** Crossers with 2+ players connected at wake, and with one. Sizes come from the counts below (Large kept first,
	 *  then Medium; extra or missing ones are Small). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0", ClampMax = "32"))
	int32 CrosserCount = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0", ClampMax = "32"))
	int32 SoloCrosserCount = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0", ClampMax = "32"))
	int32 LargeCrossers = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0", ClampMax = "32"))
	int32 MediumCrossers = 3;

	/** Miss distance from the ship's straight-ahead axis: uniform in 0..this x (hull radius + rock radius). 2 = about half
	 *  of the crossers hit a ship holding course and speed. The main "how dangerous" knob. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0.5", ClampMax = "10"))
	float CrosserMissFactor = 2.0f;

	/** Drift across the lane (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0"))
	float CrosserMinSpeedMs = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0"))
	float CrosserMaxSpeedMs = 14.0f;

	/** Share of crossers drifting within CrosserHorizontalConeDeg of horizontal (the lane is wider than tall). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0", ClampMax = "1"))
	float CrosserHorizontalShare = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crossers", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float CrosserHorizontalConeDeg = 30.0f;

	// ---- Drifters (scenery that can still hurt a swerving pilot) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drifters", meta = (ClampMin = "0", ClampMax = "200"))
	int32 SmallDrifters = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drifters", meta = (ClampMin = "0", ClampMax = "200"))
	int32 MediumDrifters = 28;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drifters", meta = (ClampMin = "0", ClampMax = "200"))
	int32 LargeDrifters = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drifters", meta = (ClampMin = "0"))
	float DrifterMaxSpeedMs = 5.0f;

	/** Drifters spread this far past the lane walls (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drifters", meta = (ClampMin = "0"))
	float DrifterWallMarginM = 15.0f;

	/** A drifter whose path comes within hull + rock + this (m) of the straight-ahead path is re-rolled (AUTO never meets
	 *  one). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drifters", meta = (ClampMin = "0"))
	float DrifterClearanceM = 8.0f;

	// ---- Rocks ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocks", meta = (ClampMin = "0.1"))
	float SmallRadiusM = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocks", meta = (ClampMin = "0.1"))
	float MediumRadiusM = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocks", meta = (ClampMin = "0.1"))
	float LargeRadiusM = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocks", meta = (ClampMin = "0"))
	float MinSpinDegS = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocks", meta = (ClampMin = "0"))
	float MaxSpinDegS = 40.0f;

	/** Share of the field length taken by the entry ramp and by the exit ramp (density trapezoid; crossers: a quarter of
	 *  them in each ramp, the rest in the core). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocks", meta = (ClampMin = "0", ClampMax = "0.5"))
	float RampShare = 0.25f;

	/** Bounce of medium and large rocks off the hull (0 = they stop dead relative to the ship, 1 = elastic). Small rocks
	 *  shatter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocks", meta = (ClampMin = "0", ClampMax = "1"))
	float BounceRestitution = 0.3f;

	// ---- Junk (F4.7; gameplay-coder wires SetNoseJunk through OnJunkContact) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0", ClampMax = "1"))
	float JunkChance = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0", ClampMax = "1"))
	float SecondJunkChance = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0.05"))
	float JunkRadiusM = 0.5f;

	// ---- Decor (never hits, never on the radar) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0", ClampMax = "400"))
	int32 DecorCount = 150;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "1"))
	float DecorMinRadiusM = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "1"))
	float DecorMaxRadiusM = 40.0f;

	/** Off the lane centre (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0"))
	float DecorMinOffsetM = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0"))
	float DecorMaxOffsetM = 600.0f;

	// ---- Hull ----

	/** Hit the compound 28 m hull (HullShape; zone from the contact point and its normal, the Compound knobs under Hits).
	 *  Off: the old capsule below and its angle-round-the-axis zone rule. The capsule numbers stay the crossers' aim scale
	 *  (miss distance), the drifters' clearance and the debug rocks' fallback either way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull")
	bool bCompoundHull = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (EditCondition = "bCompoundHull"))
	FAsteroidHullShape HullShape;

	/** Capsule along the nose axis, centred HullCentreOffsetM ahead of the exterior root's pivot (the cabin middle). Length
	 *  is tip to tip. The hit shape only with bCompoundHull off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0.5"))
	float HullRadiusM = 3.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "1"))
	float HullLengthM = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull")
	float HullCentreOffsetM = 0.0f;

	// ---- Hits (server) ----

	/** No damage for this long after a hit; further contacts are glancing blows (spent, small kick, scrape, and they count
	 *  as near misses). Per severity: a contact that would be Heavy still damages after a Light hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", Units = "Seconds"))
	float InvulnerabilitySeconds = 1.5f;

	/** Closing speed (m/s) from which a rock of that size is a Heavy hit (plan F4.3, Milestone4F_Damage.csv). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float SmallHeavyClosingMs = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float MediumHeavyClosingMs = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float LargeHeavyClosingMs = 80.0f;

	/** Zone by direction: contact offset from the nose axis under this share of (hull + rock radius) is the Nose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", ClampMax = "1"))
	float NoseRho = 0.25f;

	/** Within this angle of straight up is the Antenna, of straight down the CargoHold (belly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float TopBottomHalfAngleDeg = 35.0f;

	/** A side hit: Cabin on that side this share, Thruster on that side the next share, EngineBay the rest (seeded per rock). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", ClampMax = "1"))
	float SideCabinShare = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (ClampMin = "0", ClampMax = "1"))
	float SideThrusterShare = 0.4f;

	// ---- Zones on the compound hull (bCompoundHull). Tuned with a Monte Carlo of the crossers at AUTO 120 m/s to about
	// Nose 25, Antenna 15, Hold 16, each cabin 11-12, each thruster 8, EngineBay 5 percent (target 25/15/15/11/9/5). ----

	/** A body or cone contact whose normal is within this angle of straight ahead (the cone's face) is the Nose; of straight
	 *  aft, the EngineBay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float NoseFacingDeg = 40.0f;

	/** A rock that comes in dead on: a cone contact (forward of the fuselage) with the rock's centre within this share of
	 *  (fuselage radius + rock radius) of the nose axis is the Nose, whatever way that bit of cone faces (the cone's top
	 *  slope faces mostly up). Every cone contact as Nose would make it about 85 % of all hits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "1"))
	float NoseDeadOnRho = 0.15f;

	/** A body contact whose normal is within this angle of straight up is the Antenna (the roof), of straight down the
	 *  CargoHold (the belly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float BodyTopBottomHalfAngleDeg = 25.0f;

	/** A wing hit: the Thruster on that side this share (seeded per rock), else the CargoHold. A pod hit is always its
	 *  Thruster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "1"))
	float WingThrusterShare = 0.5f;

	/** A flank hit (the rock grazes the shoulder and scrapes down the side): which part it bites, seeded per rock. Cabin on
	 *  that side, CargoHold, Thruster on that side, EngineBay, the rest the Nose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "1"))
	float ScrapeCabinShare = 0.48f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "1"))
	float ScrapeHoldShare = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "1"))
	float ScrapeThrusterShare = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Compound", meta = (ClampMin = "0", ClampMax = "1"))
	float ScrapeEngineBayShare = 0.11f;

	/** Felt kick on every loose body (cm/s, AShipInteriorVolume::KickAllLooseAs, kind RockHit) away from the impact side,
	 *  plus a random spread. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float LightKickCmS = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float LightKickSpreadCmS = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float HeavyKickCmS = 160.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float HeavyKickSpreadCmS = 40.0f;

	/** The kick is away from the impact side (the contact normal, ship frame, horizontal) plus this much of an aft push
	 *  (0 = sideways only; a roof or belly hit has no sideways part and kicks aft). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0", ClampMax = "2"))
	float KickAftBlend = 0.35f;

	/** Nav jolt: yaw and roll rate (deg/s) away from the impact, and Heavy speed loss (m/s). A hit takes AUTO off its exact
	 *  schedule; AUTO steers back by itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float LightJoltDegS = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float HeavyJoltDegS = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float HeavySpeedLossMs = 8.0f;

	/** Camera jolt on every screen (1 = a launch jolt). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float LightCameraJolt = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits|Felt", meta = (ClampMin = "0"))
	float HeavyCameraJolt = 1.0f;

	// ---- Near misses (server) ----

	/** Closest approach of the rock's surface to the hull's surface under this (m), no hit, closing faster than
	 *  NearMissMinClosingMs. One per rock, NearMissCooldownSeconds between them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Near Miss", meta = (ClampMin = "0"))
	float NearMissDistanceM = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Near Miss", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float NearMissMinClosingMs = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Near Miss", meta = (ClampMin = "0", Units = "Seconds"))
	float NearMissCooldownSeconds = 1.0f;

	/** Sideways shove away from the rock (cm/s; kind NearMiss: standing passengers stumble), and its camera jolt. Glancing
	 *  blows use the same. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Near Miss", meta = (ClampMin = "0"))
	float NearMissKickCmS = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Near Miss", meta = (ClampMin = "0"))
	float NearMissCameraJolt = 0.25f;

	/** Mood hooks: only this many near misses per field fire EAsteroidFieldMoodEvent::NearMiss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Near Miss", meta = (ClampMin = "0"))
	int32 MaxMoodNearMissesPerField = 3;

	/** ThrillRide fires at the field's end with 0 hits and at least this many near misses (0 = never). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Near Miss", meta = (ClampMin = "0"))
	int32 ThrillMinNearMisses = 3;

	// ---- Radar prediction (any side; F4.6) ----

	/** A rock is a threat when its predicted closest approach is under hull + rock + this (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Radar", meta = (ClampMin = "0"))
	float ThreatMarginM = 4.0f;

	// ---- Re-aim (crossers keep coming at a ship that sidesteps; review finding 2) ----

	/** The server snapshots the ship (position, velocity) when it is this far short of the field start, then every
	 *  ReaimEveryM. Each snapshot re-aims the crossers the ship reaches ReaimLeadM to ReaimLeadM + ReaimEveryM after it at
	 *  where the ship will be (same miss offset as generated). ReaimEveryM >= FieldLengthM: one snapshot only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Re-aim", meta = (ClampMin = "100"))
	float ReaimLeadM = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Re-aim", meta = (ClampMin = "100"))
	float ReaimEveryM = 800.0f;

	/** A re-aimed crosser never drifts faster than this across the lane (m/s); a ship far off the line gets near misses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Re-aim", meta = (ClampMin = "0"))
	float ReaimMaxDriftMs = 30.0f;

	/** Off: crossers are aimed only from the wake (one sidestep dodges them all). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Re-aim")
	bool bReaimCrossers = true;

	/** Clamps everything to a sane range (bad asset values). */
	void Sanitize();

	float GetRockRadiusM(EAsteroidRockSize Size) const;

	/** Half length of the hull capsule's inner segment (m). */
	float GetHullHalfSegmentM() const { return FMath::Max(0.0f, HullLengthM * 0.5f - HullRadiusM); }
};

/** One rock in nav space (generated on every machine; debug rocks also replicate in full). */
USTRUCT(BlueprintType)
struct FAsteroidRock
{
	GENERATED_BODY()

	/** Nav position (m) at BaseServerTime, and velocity (m/s). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector P0 = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector V = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	double BaseServerTime = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float RadiusM = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidRockSize Size = EAsteroidRockSize::Small;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidRockKind Kind = EAsteroidRockKind::Drifter;

	/** Spin: start rotation, axis (unit) and rate. */
	UPROPERTY()
	FQuat Rotation0 = FQuat::Identity;

	UPROPERTY()
	FVector SpinAxis = FVector::UpVector;

	UPROPERTY()
	float SpinDegS = 0.0f;

	/** 0..1, seeded: picks the zone on a side hit (cabin / thruster / engine bay). */
	UPROPERTY()
	float SideRoll = 0.0f;

	/** Mesh variant 0..2 (cosmetic). */
	UPROPERTY()
	uint8 Variant = 0;

	/** Junk only: ShipDamage::JunkTray / JunkTape / JunkFoil. */
	UPROPERTY()
	uint8 JunkBit = 0;

	/** Re-aim: from TurnServerTime on the rock moves at V2. Field crossers: generated and re-aimed on every machine (never
	 *  sent). NavRock rocks: the server's late re-aim replicates with NetState.DebugRocks. CrossX and AimMissM are the
	 *  crossing point and the miss offset (Y right, Z up; NavRock: its right / up offset from the nose axis). */
	UPROPERTY()
	double TurnServerTime = 0.0;

	UPROPERTY()
	FVector V2 = FVector::ZeroVector;

	UPROPERTY()
	bool bTurned = false;

	UPROPERTY()
	float CrossX = 0.0f;

	UPROPERTY()
	FVector2D AimMissM = FVector2D::ZeroVector;

	FVector GetPositionAt(double ServerTime) const
	{
		if (bTurned && ServerTime > TurnServerTime)
		{
			return P0 + V * (TurnServerTime - BaseServerTime) + V2 * (ServerTime - TurnServerTime);
		}
		return P0 + V * (ServerTime - BaseServerTime);
	}

	FVector GetVelocityAt(double ServerTime) const { return (bTurned && ServerTime > TurnServerTime) ? V2 : V; }
	FQuat GetRotationAt(double ServerTime) const;
};

/** A non-colliding scenery rock (generated on every machine, never replicated). */
struct FAsteroidDecorRock
{
	FVector P = FVector::ZeroVector;
	float RadiusM = 10.0f;
	FQuat Rotation0 = FQuat::Identity;
	FVector SpinAxis = FVector::UpVector;
	float SpinDegS = 0.0f;
	uint8 Variant = 0;
};

/** One contact in the replicated hit list (also the "spent" list: those rocks are hidden or bounce). */
USTRUCT(BlueprintType)
struct FAsteroidFieldHit
{
	GENERATED_BODY()

	/** Rock index (field rocks from 0, debug rocks from UAsteroidFieldComponent::DebugRockIndexBase, split fragments from
	 *  AsteroidField::FragmentIndexBase). uint16 since Pillbox P2 (not Blueprint-visible: Blueprints read OnRockContact). */
	UPROPERTY()
	uint16 RockIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidContactKind Kind = EAsteroidContactKind::Hit;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EShipDamageZone Zone = EShipDamageZone::Nose;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EShipHitSeverity Severity = EShipHitSeverity::Light;

	/** Contact time, seconds after the rock's BaseServerTime. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float TimeAfterBase = 0.0f;

	/** Medium and large rocks leave on this nav velocity (m/s, 0.1 steps) from the contact point; small ones shatter. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector_NetQuantize10 BounceVelocity = FVector::ZeroVector;
};

/** What the Rock-Buster's last hit on a rock did (Pillbox P2). */
UENUM(BlueprintType)
enum class EAsteroidBustKind : uint8
{
	/** A small rock (or a split fragment) shattered: gone. */
	Shatter,
	/** A medium rock broke into two small fragments (AsteroidField::FragmentIndex(RockIndex, 0 / 1)). */
	Split
};

/**
 *  One bust (Pillbox P2, replicated in FAsteroidFieldNetState::Busts; Docs/Pillbox_Plan.md section 7). Written by the server
 *  at the bolt's contact time. A split carries the parent's nav position and velocity at the bust, quantized here (cm,
 *  cm/s), and the split axis: every machine builds the same two fragments from these numbers alone (the server too, from
 *  the same quantized values), whatever the parent's path did before (NavRock steering refolds its history).
 */
USTRUCT(BlueprintType)
struct FAsteroidBust
{
	GENERATED_BODY()

	UPROPERTY()
	uint16 RockIndex = 0;

	/** 1, 2, 3... per run (0 = none): each machine fires its bust event once per serial. */
	UPROPERTY()
	uint16 Serial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidBustKind Kind = EAsteroidBustKind::Shatter;

	/** A SAVE, once per threat: a rock on its way to touch the hit shape (its own path against the ship's straight
	 *  course) shattered; a split threat whose fragments both miss; or the last of a split threat's fragments due to hit
	 *  busted ([Claude, 30 Dec 2026]). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	bool bSave = false;

	/** A split of a threat: how many of its fragments were still due to hit at the split (0-2). Above 0, the split is not
	 *  the SAVE; busting those fragments is. */
	UPROPERTY()
	uint8 FragmentsDue = 0;

	/** The run's RocksBusted and RocksSaved right after this bust (the event's own totals, so busts shown together each
	 *  know their place: the first bust of a run says 1 even when a later one arrives in the same update). */
	UPROPERTY()
	uint8 RunBusted = 0;
	UPROPERTY()
	uint8 RunSaved = 0;

	/** The bust's server time (the bolt's contact). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	double ServerTime = 0.0;

	/** The rock's nav position at the bust (cm) and velocity (cm/s), quantized: the fragments start from these. */
	UPROPERTY()
	FIntVector PositionCm = FIntVector::ZeroValue;

	UPROPERTY()
	FIntVector VelocityCmS = FIntVector::ZeroValue;

	/** Split axis (nav frame, unit, at right angles to the bolt) as yaw and pitch (65536 = 360 deg). */
	UPROPERTY()
	uint16 AxisYawQ = 0;

	UPROPERTY()
	uint16 AxisPitchQ = 0;

	FVector GetPositionM() const { return FVector(PositionCm.X, PositionCm.Y, PositionCm.Z) * 0.01; }
	FVector GetVelocityMs() const { return FVector(VelocityCmS.X, VelocityCmS.Y, VelocityCmS.Z) * 0.01; }
	FVector GetAxis() const;
	void SetAxis(const FVector& Axis);
	void SetPositionAndVelocity(const FVector& PositionM, const FVector& VelocityMs);
};

/** A re-aim snapshot (replicated, bit-exact): the ship's nav position and route velocity at a server time. */
USTRUCT()
struct FAsteroidAimSnapshot
{
	GENERATED_BODY()

	/** Which snapshot of the field (0, 1, 2...): decides which crossers it re-aims. */
	UPROPERTY()
	uint8 Index = 0;

	UPROPERTY()
	double ServerTime = 0.0;

	UPROPERTY()
	FVector ShipPos = FVector::ZeroVector;

	UPROPERTY()
	FVector ShipVel = FVector::ZeroVector;

	/** F7a: AUTO's scripted weave path at the snapshot (inactive = none; one bit on the wire). While it is active the
	 *  crossers are aimed at the path's offset at their crossing point, timed along the path with AUTO's speed model,
	 *  instead of the held velocity (Economy D31: the weave is never a dodge). */
	UPROPERTY()
	FShipAutoWeaveAim Weave;

	/** F7a: not a regular snapshot (Index unused) but AUTO's path changing mid-field (a weave starting, a pod fixed, a
	 *  re-anchor): every crosser already turned and still ahead is turned again toward the new path. */
	UPROPERTY()
	bool bPathChange = false;
};

/**
 *  The replicated field (UAsteroidFieldComponent). About 50 bytes at wake, about 12 per hit; never per-rock transforms.
 *  Everything a client needs to generate the same rocks the server has (with the replicated spec).
 */
USTRUCT(BlueprintType)
struct FAsteroidFieldNetState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidFieldState State = EAsteroidFieldState::None;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 Seed = 0;

	/** Which replicated spec this field was generated from (clients wait until theirs matches). */
	UPROPERTY()
	uint8 SpecSerial = 0;

	/** Bumped per wake (NavFieldNow twice gives a new field). */
	UPROPERTY()
	uint8 WakeSerial = 0;

	/** Nav X (m) of the leg start, the field start and the field end. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float LegStartX = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float FieldStartX = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float FieldEndX = 0.0f;

	/** The wake snapshot: server time, ship nav position, speed, crosser count, lane size. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	double WakeServerTime = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector WakeShipPos = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float WakeSpeedMs = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 CrosserCount = 0;

	UPROPERTY()
	float LaneHalfWidthM = 120.0f;

	UPROPERTY()
	float LaneHalfHeightM = 80.0f;

	/** Contacts so far, up to MaxReplicatedHits (extra hits still damage; only the drawing of their rocks may differ). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	TArray<FAsteroidFieldHit> Hits;

	/** Per field (never capped): damaging hits Light / Heavy, glancing blows, near misses. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 HitsLight = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 HitsHeavy = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 Glancing = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 NearMisses = 0;

	/** NavRock rocks (debug, up to 8, a ring). */
	UPROPERTY()
	TArray<FAsteroidRock> DebugRocks;

	/** Re-aim snapshots taken so far this field (in order; every machine re-aims the same crossers from them). */
	UPROPERTY()
	TArray<FAsteroidAimSnapshot> Aims;

	/** Pillbox P2: the Rock-Buster's busts so far (field rocks: this field; NavRock rocks: until they clear), up to
	 *  UAsteroidFieldComponent::MaxReplicatedBusts. Busted rocks hide from their bust time on; splits make fragments. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	TArray<FAsteroidBust> Busts;

	/** Pillbox P2, this run (reset at MissionStart, not per field): every bust (drifters and fragments included) and the
	 *  busts that were saves. The results line and the company record read these at the run's end. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 RocksBusted = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 RocksSaved = 0;

	/** The last bust serial written this run (the server's counter; Busts may have been cleared since). */
	UPROPERTY()
	uint16 LastBustSerial = 0;
};

/** A bust as every machine's events report it (UAsteroidFieldComponent::OnRockBusted, Pillbox P2). */
USTRUCT(BlueprintType)
struct FAsteroidBustEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 RockIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidBustKind Kind = EAsteroidBustKind::Shatter;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	bool bSave = false;

	/** A split of a threat with fragments still due to hit (0-2): the SAVE waits for them (a "not yet" cue). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 FragmentsDue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidRockSize Size = EAsteroidRockSize::Small;

	/** A split's two fragments (INDEX_NONE for a shatter). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 FragmentA = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 FragmentB = INDEX_NONE;

	/** Where the rock is drawn on this machine at the bust (world), and its draw scale there (1 = true size). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float DrawScale = 1.0f;

	/** This run's totals after this bust (as replicated). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 RocksBusted = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 RocksSaved = 0;
};

/** A non-final bolt hit (a chip on a medium, or any hit on a large rock), Pillbox P2: cosmetic, every machine. */
USTRUCT(BlueprintType)
struct FAsteroidChipEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 RockIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidRockSize Size = EAsteroidRockSize::Medium;

	/** Hits on it so far (a medium busts on its MediumHits-th). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 Hits = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector WorldLocation = FVector::ZeroVector;
};

/** One hazard rock as the radar sees it (UAsteroidFieldComponent::GetRadarContacts). Any side, from the render state. */
USTRUCT(BlueprintType)
struct FAsteroidRadarContact
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 RockIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidRockSize Size = EAsteroidRockSize::Small;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidRockKind Kind = EAsteroidRockKind::Drifter;

	/** Junk: draw it as a hollow blip. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	bool bJunk = false;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float RadiusM = 1.0f;

	/** Nav position (m): X along the route from the pad, Y right, Z up. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector NavPositionM = FVector::ZeroVector;

	/** Rock minus ship in route axes (m): X ahead along the route, Y right, Z up. The top-down scope uses this (the lane
	 *  walls are at Y = +-LaneHalfWidth - ship lateral). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector RouteRelativeM = FVector::ZeroVector;

	/** The same in the ship's own frame (X nose, Y right wing, Z roof): for "LEFT / RIGHT / HIGH / LOW" lamps. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector ShipFrameM = FVector::ZeroVector;

	/** Rock velocity and rock-minus-ship velocity, route axes (m/s). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector VelocityMs = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector RelativeVelocityMs = FVector::ZeroVector;

	/** Collision-course prediction at the current relative velocity (ship holds speed and heading): time to the closest
	 *  approach (s, 0 if receding), the gap between the surfaces there (m, negative = it would hit), time to first contact
	 *  (s, -1 if it misses), and bThreat = the gap is under the spec's ThreatMarginM. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float TimeToClosestS = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float ClosestGapM = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	float TimeToContactS = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	bool bThreat = false;
};

/** A contact as every machine's events report it (UAsteroidFieldComponent::OnRockContact). */
USTRUCT(BlueprintType)
struct FAsteroidContactEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	int32 RockIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidContactKind Kind = EAsteroidContactKind::Hit;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EShipDamageZone Zone = EShipDamageZone::Nose;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EShipHitSeverity Severity = EShipHitSeverity::Light;

	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	EAsteroidRockSize Size = EAsteroidRockSize::Small;

	/** Junk only: the junk bit (ShipDamage::JunkTray / JunkTape / JunkFoil). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	uint8 JunkBit = 0;

	/** Unit vector in the ship frame (X nose, Y right, Z up) from the hull toward where the rock touched. */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector ImpactDirectionShip = FVector::ForwardVector;

	/** World position of the contact on this machine (the rock's drawn spot at the contact time). */
	UPROPERTY(BlueprintReadOnly, Category = "Asteroid")
	FVector WorldLocation = FVector::ZeroVector;
};

/** A ship pose in nav space for the hit tests and predictions. */
struct FAsteroidShipPose
{
	FVector Position = FVector::ZeroVector;	// nav m
	FQuat Rotation = FQuat::Identity;		// ship frame -> route frame
	FVector Velocity = FVector::ZeroVector;	// route m/s
};

namespace AsteroidField
{
	/**
	 *  Every machine: the field's rocks from the replicated spec and wake snapshot (F4.2). Pure and deterministic: crossers
	 *  and drifters from one FRandomStream(Seed); junk and decor from their own streams (so adding junk never moves a rock).
	 *  OutRocks: crossers, then drifters, then junk. Returns the number of drifters dropped after too many re-rolls.
	 */
	TOTHEMOON_API int32 GenerateAsteroidField(const FAsteroidFieldSpec& Spec, const FAsteroidFieldNetState& Wake,
		TArray<FAsteroidRock>& OutRocks, TArray<FAsteroidDecorRock>& OutDecor);

	/** Pillbox P2: split fragments have rock indices FragmentIndexBase + 2 x parent + k (k 0 or 1). Parents are field
	 *  rocks (below 240) or NavRock rocks (240-247), so fragments are 256-751: clear of both, and never parents
	 *  themselves (they are small). */
	constexpr int32 FragmentIndexBase = 256;
	constexpr int32 MaxRockIndex = FragmentIndexBase + 2 * 248;

	inline int32 FragmentIndex(int32 ParentIndex, int32 K) { return FragmentIndexBase + 2 * ParentIndex + (K & 1); }
	inline bool IsFragmentIndex(int32 RockIndex) { return RockIndex >= FragmentIndexBase && RockIndex < MaxRockIndex; }
	inline int32 FragmentParent(int32 RockIndex) { return (RockIndex - FragmentIndexBase) / 2; }

	/** Pillbox P2: fragment K of a split (deterministic from the bust record and the parent rock's spin and seed only):
	 *  a small rock at the bust position +- FragmentOffsetM along the axis, leaving at the parent's velocity +-
	 *  SplitSpeedMs along it, spin and variant seeded from the field seed and the parent. */
	TOTHEMOON_API FAsteroidRock MakeFragment(const FAsteroidFieldSpec& Spec, int32 FieldSeed, int32 ParentIndex, const FAsteroidRock& Parent,
		const FAsteroidBust& Bust, int32 K, float SplitSpeedMs, float FragmentOffsetM);

	/**
	 *  The draw compression (AAsteroidFieldActor, any side; the Pillbox shot test reads it too): a point LocalCm from the
	 *  ship pivot (cm, the still ship frame) with radius RadiusCm. Its far side beyond TrueCm is pulled in toward the
	 *  pivot onto TrueCm..MaxCm (an exponential approach), the rock shrunk by the same ratio. Returns the ratio (1 = true).
	 */
	TOTHEMOON_API float DrawCompressionScale(const FVector& LocalCm, float RadiusCm, float TrueCm, float MaxCm);

	/** Seed for a leg: hash of the mission seed and the leg index. */
	TOTHEMOON_API int32 MakeFieldSeed(int32 MissionSeed, int32 LegIndex);

	/** Nav X (m) where re-aim snapshot Index is taken, or false past the field (any side, from the spec and net state). */
	TOTHEMOON_API bool GetReaimSnapshotX(const FAsteroidFieldSpec& Spec, const FAsteroidFieldNetState& Net, int32 Index, float& OutX);

	/** Every machine: turns the crossers snapshot Aim re-aims (those the ship reaches in its window) toward where the ship
	 *  will be. Deterministic: only the generated rocks and the replicated snapshot. Returns how many turned. */
	TOTHEMOON_API int32 ApplyReaim(const FAsteroidFieldSpec& Spec, const FAsteroidFieldNetState& Net, const FAsteroidAimSnapshot& Aim,
		TArray<FAsteroidRock>& Rocks);

	/** The hit shape's surface nearest PointShip (compound hull or capsule, by the spec; ship frame, m). */
	TOTHEMOON_API FAsteroidHullPoint QueryHull(const FAsteroidFieldSpec& Spec, const FVector& PointShip);

	/** Signed distance from PointShip to the hit shape's surface (ship frame, m; negative inside). */
	TOTHEMOON_API float DistanceToHull(const FAsteroidFieldSpec& Spec, const FVector& PointShip);

	/** The first X (ship frame, m) at which a rock of RockRadiusM moving straight aft along the line (Y, Z) touches the
	 *  hull; false if that line misses. For the debug rocks' aim and the NavRock forecast. */
	TOTHEMOON_API bool FrontContactX(const FAsteroidFieldSpec& Spec, float Y, float Z, float RockRadiusM, float& OutX);

	/** Distance from Point to the hull capsule's inner segment (ship frame, m). The capsule only (generator, aim scale). */
	TOTHEMOON_API float DistanceToHullSegment(const FAsteroidFieldSpec& Spec, const FVector& PointShip);

	/** The capsule segment point closest to PointShip (ship frame, m). */
	TOTHEMOON_API FVector ClosestPointOnHullSegment(const FAsteroidFieldSpec& Spec, const FVector& PointShip);

	/**
	 *  The rock (ship frame) moving straight from R0 to R1 over one step: the smallest gap between the rock's surface and
	 *  the hull (m; distance to the hit shape minus RockRadiusM) and where on the step it is (0..1); the first contact (0..1,
	 *  < 0 if none).
	 */
	TOTHEMOON_API void SweepAgainstHull(const FAsteroidFieldSpec& Spec, const FVector& R0, const FVector& R1, float RockRadiusM,
		float& OutMinGapM, float& OutMinAlpha, float& OutContactAlpha);

	/** F4.3 zone: the rock's centre at contact and the relative velocity in the ship frame. Compound hull: from the part
	 *  touched and its normal (Hits|Compound); capsule: from the angle round the axis. */
	TOTHEMOON_API EShipDamageZone ZoneForContact(const FAsteroidFieldSpec& Spec, const FVector& ContactShip, const FVector& RelVelShip,
		float RockRadiusM, float SideRoll);

	TOTHEMOON_API EShipHitSeverity SeverityForContact(const FAsteroidFieldSpec& Spec, EAsteroidRockSize Size, float ClosingSpeedMs);

	/** Radar prediction (any side): fills the prediction fields of Contact from the ship pose and the rock. */
	TOTHEMOON_API void PredictCollision(const FAsteroidFieldSpec& Spec, const FAsteroidShipPose& Ship, const FAsteroidRock& Rock,
		const FVector& RockPos, const FVector& RockVel, FAsteroidRadarContact& Contact);

	TOTHEMOON_API const TCHAR* StateName(EAsteroidFieldState State);
	TOTHEMOON_API const TCHAR* SizeName(EAsteroidRockSize Size);
	TOTHEMOON_API const TCHAR* KindName(EAsteroidRockKind Kind);
	TOTHEMOON_API bool ParseSize(const FString& Text, EAsteroidRockSize& OutSize);
}
