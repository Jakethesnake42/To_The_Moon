// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "PassengerTypes.generated.h"

class APassengerCharacter;
class APassengerSeat;
class APawn;
class APlayerState;
class UMaterialInterface;
class UStaticMesh;

/** Log category for passengers, seats, belts and the passenger manifest. */
DECLARE_LOG_CATEGORY_EXTERN(LogPassengers, Log, All);

/**
 *  Where a passenger is in the run (Docs/PassengerRuns_Plan.md, Decision 2). Player-facing names come from
 *  UPassengerManifestComponent::GetStatusName (UMETA names are editor-only). Ashore and Outside are for stages 13 and
 *  11; stage 7 never sets them. Assets never store these.
 */
UENUM(BlueprintType)
enum class EPassengerStatus : uint8
{
	/** Spawned in the gate queue, not released yet. */
	AtGate,
	/** Released and walking toward the ship (or a dawdle point), not inside the ship yet. */
	Walking,
	/** Inside the ship, on their feet (walking to a seat, led, after a fall, or waiting for their seat). */
	AboardStanding,
	/** Sitting in a seat (own or not), belt open. */
	Seated,
	/** Sitting in a seat with the belt buckled. */
	Belted,
	/** Outside the ship when Boarding closed (or at lift-off): rebooked, removed at lift-off. */
	LeftBehind,
	Ashore,
	Outside
};

/** What every machine shows on a passenger's body (Decision 6). Replicated; the animation (or the placeholder mesh
 *  pose) follows it. */
UENUM(BlueprintType)
enum class EPassengerReaction : uint8
{
	None,
	/** A short stagger (docking brake while standing). */
	Stumble,
	/** On the floor for KnockedDownSeconds. */
	KnockedDown,
	/** Launched out of the seat; becomes KnockedDown on landing. */
	Thrown,
	/** Back on their feet over GettingUpSeconds, then None. */
	GettingUp
};

/** Mood band (Docs/PassengerRuns_Plan.md, stage 12; ArtStyle's five). Player-facing names and colours come from
 *  UPassengerManifestComponent::GetMoodBandName / GetMoodBandColor (UMETA names are editor-only). */
UENUM(BlueprintType)
enum class EPassengerMoodBand : uint8
{
	Happy,
	Fine,
	Uneasy,
	Upset,
	Furious
};

/** What a passenger wants from the crew (one at a time, a bubble over the head). */
UENUM(BlueprintType)
enum class EPassengerWant : uint8
{
	None,
	/** A Gibby Fizz: bring a cup from the dispenser and hold Use on them ("Serve"). */
	Drink,
	/** Hold Use on them ("There, there"). After a tumble in flight. */
	Calm,
	/** Belted and restless with the sign off: unbuckle them ("Unbuckle to stretch"). */
	Stretch,
	/** Stage 14c (Docs/MixedRuns_Plan.md, the passenger with freight): "Is my crate all right back there?" Hold Use on
	 *  them ("Reassure"); works only on a strapped, undented crate. Ignored, they walk to it. */
	CheckCrate
};

/** Stage 14c: what the receipt did to a freight owner (the results note). Replicated on the manifest entry. */
UENUM(BlueprintType)
enum class EPassengerFreightNote : uint8
{
	None,
	/** Delivered and not damaged (late still counts): "Crate arrived intact." */
	Intact,
	/** Damaged, undelivered, lost or forfeited: mood set to Furious ("Saw his crate. Furious."). */
	Ruined
};

/** How a speech line sounds (every machine plays the matching sound with the line). */
UENUM()
enum class EPassengerSpeechTone : uint8
{
	Neutral,
	Grumble,
	Happy,
	/** A cup was served: the serve sound and the "ahh". */
	Served,
	/** Stage 13: knocking on a shut door ("Hello? Is this the way out?"): the knock sound. */
	Knock,
	/** Stage 13: asleep on a bench ("Zzz..."): the snore sound (if set). */
	Snore
};

/** Stage 13 (Docs/PassengerExtras_Plan.md section 3): where a passenger is on shore leave. Replicated. */
UENUM(BlueprintType)
enum class EPassengerShoreState : uint8
{
	/** In the ship (or no shore leave running). */
	Aboard,
	/** On the way out to an attraction (still inside, or crossing the berth). */
	WalkingOut,
	/** Outside the ship, not at an attraction (let go on the berth, waiting at the shut rear door, led about). */
	Ashore,
	/** At an attraction in the lounge (the STAFF ONLY corridor and asleep on a bench count). */
	AtAttraction,
	/** On the way back to their own seat. */
	WalkingBack
};

/** Stage 13: what a passenger ashore does when the recall horn sounds (rolled once, at the horn). Replicated. */
UENUM(BlueprintType)
enum class EPassengerRoundUp : uint8
{
	/** No roll yet (before the horn, or never went ashore). */
	None,
	/** Walks back aboard to their own seat by themselves. */
	ComesBack,
	/** Glued to a telescope or the photo booth: hold Use 1 s ("Time to go!"), then they walk back. */
	Engrossed,
	/** "Five more minutes!": must be led (drags the leader). */
	Stubborn,
	/** Asleep on a bench: carry only. */
	Asleep,
	/** Walked into the STAFF ONLY corridor: find them, then lead them. */
	Lost
};

/** Stage 13: a lounge attraction (APassengerAttractionPoint). None = not at one. */
UENUM(BlueprintType)
enum class EPassengerAttractionType : uint8
{
	None,
	Telescope,
	Vending,
	PhotoBooth,
	Bench,
	/** The STAFF ONLY corridor: never picked for free time; where Lost passengers go. */
	StaffOnly
};

/** Stage 8: where a stowaway is in its run (Docs/PassengerExtras_Plan.md section 5). None = not a stowaway. */
UENUM(BlueprintType)
enum class EStowawayState : uint8
{
	None,
	/** In the toilet cubicle or standing in the hold's luggage rack as a suitcase with legs. */
	Hidden,
	/** Found: running from the crew (a Grab cannot take its hand). */
	Bolting,
	/** Out of breath (or cornered): standing still; a Grab takes its hand. */
	Tired,
	/** Led by a crew member. */
	Caught,
	/** In a seat (buckled or not): not fined at the clamp. */
	Seated
};

/** Stage 8: the stowaway's hiding spot (the server rolls 50/50 at MissionStart). */
UENUM(BlueprintType)
enum class EStowawaySpot : uint8
{
	None,
	/** The cabin toilet cubicle (AToiletCubicle): OCCUPIED, Use rattles the door and it bursts out. */
	Toilet,
	/** The hold's luggage rack (AStowawayRackSpot): a suitcase with legs; Grab and it stands up and runs. */
	Rack
};

/** Stage 9: the walk-up ticket offer to a caught stowaway (Docs/PassengerExtras_Plan.md section 6). Stored by value in
 *  replicated state: add new values at the end. */
UENUM(BlueprintType)
enum class EStowawayOffer : uint8
{
	/** No offer made yet. */
	None,
	/** Offered: the 3 s thinking beat (pats its pockets). The roll is server-only and lands at its end. */
	Thinking,
	/** Bought a walk-up ticket: an ordinary passenger from then on (its manifest entry pays the walk-up fare). */
	Bought,
	/** Said no ("I'll take my chances."). One offer per stowaway: the book refuses a second try. */
	Refused
};

/** A short line over a passenger's head ("That's my seat!"), replicated: every machine shows it for a few seconds
 *  when Count changes (a late joiner's first copy is silent and not shown). */
USTRUCT(BlueprintType)
struct FPassengerSpeech
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString Text;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerSpeechTone Tone = EPassengerSpeechTone::Neutral;

	/** Bumped for every line (so the same line twice still shows). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	uint8 Count = 0;
};

/** One passenger of a contract (the template's roster). Text is easy to change; names are 60s and silly, never real. */
USTRUCT(BlueprintType)
struct FPassengerRosterEntry
{
	GENERATED_BODY()

	/** P-01..P-06. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FName PassengerId;

	/** "Mrs. Dorothy Ploom". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FString DisplayName;

	/** "Ploom": HUD lists and luggage labels ("Ploom's suitcase"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FString ShortName;

	/** The seat on their ticket (APassengerSeat::SeatId, 1A..3B). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FName AssignedSeat;

	/** The bag they own (the placed bag's manifest id, L-01..). None = no bag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FName BagId;

	/** Stage 14c: the crate they travel with (a placed crate's manifest id, C-03 for Mr. Vandersnoot on a mixed run).
	 *  None = no freight. Only on runs that carry both: the crate must be on this run's cargo manifest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FName FreightId;

	/** Chance to stop at one dawdle point on the way aboard (rolled at release). PLACEHOLDER (game-designer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers", meta = (ClampMin = "0", ClampMax = "1"))
	float DawdleChance = 0.35f;

	/** Chance to sit in the first free seat they pass (rolled at release). PLACEHOLDER (game-designer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers", meta = (ClampMin = "0", ClampMax = "1"))
	float WrongSeatChance = 0.25f;

	/** Body material on every slot of the passenger mesh (MI_Pax_*, Docs/Art/PassengerBoarding_Brief.md). Empty = the
	 *  fixed look for this id from GetDefaultLook (P-01..P-06), else Tint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	TSoftObjectPtr<UMaterialInterface> BodyMaterial;

	/** Hat mesh (SM_Pax_Hat_*). Empty = the fixed look for this id from GetDefaultLook, else HatIndex. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	TSoftObjectPtr<UStaticMesh> Hat;

	/** Fallback body tint (only when there is no body material; needs a "Tint" vector parameter). Alpha 0 = no tint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	FLinearColor Tint = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);

	/** Fallback hat: index into APassengerCharacter::HatMeshes (only when there is no Hat; -1 = no hat). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	int32 HatIndex = -1;

	FPassengerRosterEntry() = default;
	FPassengerRosterEntry(const TCHAR* InId, const TCHAR* InName, const TCHAR* InShort, const TCHAR* InSeat, const TCHAR* InBag,
		const FLinearColor& InTint, int32 InHat)
		: PassengerId(InId), DisplayName(InName), ShortName(InShort), AssignedSeat(InSeat), BagId(InBag), Tint(InTint), HatIndex(InHat) {}

	/**
	 *  The art brief's fixed look for a roster id (P-01 Regolith + Pillbox ... P-06 Station Panel + Bowler), as asset
	 *  paths under /Game/Art/FirstPlayable (always cooked, Config/DefaultGame.ini). False for other ids.
	 */
	static bool GetDefaultLook(FName InPassengerId, TSoftObjectPtr<UMaterialInterface>& OutMaterial, TSoftObjectPtr<UStaticMesh>& OutHat);
};

/**
 *  Passenger run tuning (Docs/PassengerRuns_Plan.md, stage 7 "Numbers"). On UMissionTemplate (PassengerTuning); read
 *  through UMissionTemplate::OrDefaults. Every number is a PLACEHOLDER: money for economy-designer, speeds and
 *  distances for physics-netcode, chances and timings for game-designer. The default roster is the four passengers of
 *  "Depot Shuttle 001".
 */
USTRUCT(BlueprintType)
struct FPassengerRunTuning
{
	GENERATED_BODY()

	FPassengerRunTuning();

	/** The band for a mood (0-100) from the thresholds below. */
	EPassengerMoodBand GetMoodBand(float Mood) const;

	/** The fare multiplier for a band. */
	float GetFareMultiplier(EPassengerMoodBand Band) const;

	/** Who flies (in release order). Contracts set the count, up to the seats in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers", meta = (TitleProperty = "DisplayName"))
	TArray<FPassengerRosterEntry> Roster;

	/** Passenger class to spawn (BP_PassengerCharacter). Empty = the spawn point's class, else the native placeholder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	TSubclassOf<APassengerCharacter> PassengerClass;

	// ---- Boarding ----

	/** The first passenger leaves the gate queue this long after Boarding starts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Boarding", meta = (ClampMin = "0", Units = "Seconds"))
	float FirstReleaseSeconds = 5.0f;

	/** Then one more every this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Boarding", meta = (ClampMin = "0", Units = "Seconds"))
	float ReleaseIntervalSeconds = 10.0f;

	/** FINAL CALL for the last this-many seconds of the Boarding timer: passengers outside hurry, dawdlers outside stop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Boarding", meta = (ClampMin = "0", Units = "Seconds"))
	float FinalCallSeconds = 30.0f;

	/** A dawdle lasts a random time in this range (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Boarding", meta = (ClampMin = "0", Units = "Seconds"))
	float DawdleMinSeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Boarding", meta = (ClampMin = "0", Units = "Seconds"))
	float DawdleMaxSeconds = 20.0f;

	/** Passenger manifest aboard check while Boarding is open (s; 4 Hz in the spec). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Boarding", meta = (ClampMin = "0.05", Units = "Seconds"))
	float AboardCheckIntervalSeconds = 0.25f;

	// ---- Walking, leading, seats ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Movement", meta = (ClampMin = "10", Units = "CentimetersPerSecond"))
	float WalkSpeedCmS = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Movement", meta = (ClampMin = "10", Units = "CentimetersPerSecond"))
	float HurrySpeedCmS = 330.0f;

	/** A led passenger keeps up with the leader up to this speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Movement", meta = (ClampMin = "10", Units = "CentimetersPerSecond"))
	float LedMaxSpeedCmS = 400.0f;

	/** A led passenger follows this far behind the leader. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Movement", meta = (ClampMin = "0", Units = "Centimeters"))
	float LeadFollowDistanceCm = 110.0f;

	/** Further than this from the leader for LostGripSeconds: they let go ("Oh! Where did you go?"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Movement", meta = (ClampMin = "0", Units = "Centimeters"))
	float LostGripDistanceCm = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Movement", meta = (ClampMin = "0", Units = "Seconds"))
	float LostGripSeconds = 0.5f;

	/** A passenger walking to their own seat sits within this distance of its sit point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Seats", meta = (ClampMin = "0", Units = "Centimeters"))
	float OwnSeatSitRadiusCm = 120.0f;

	/** Let go of (or put down) within this distance of a free seat: they sit in it, own seat or not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Seats", meta = (ClampMin = "0", Units = "Centimeters"))
	float FreeSeatSitRadiusCm = 150.0f;

	/** A wrong-seat passenger takes the first free seat that comes within this distance on the way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Seats", meta = (ClampMin = "0", Units = "Centimeters"))
	float WrongSeatNoticeRadiusCm = 150.0f;

	// ---- Nudge and stuck walkers (Decision 3) ----

	/** A standing passenger steps aside when a crew member walks into them (capsules this close, cm) or a walking
	 *  passenger is stuck behind them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "0", Units = "Centimeters"))
	float NudgeContactCm = 12.0f;

	/** Crew slower than this toward the passenger do not nudge (standing next to them is fine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float NudgeMinCrewSpeedCmS = 40.0f;

	/** How far to the side they try to step (the nearer clear spot wins; then twice as far, then the aisle ahead). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "10", Units = "Centimeters"))
	float NudgeStepCm = 75.0f;

	/** A step aside gives up after this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "0.1", Units = "Seconds"))
	float NudgeStepSeconds = 1.5f;

	/** No second step aside for this long after one (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "0", Units = "Seconds"))
	float NudgeCooldownSeconds = 1.0f;

	/** A walking passenger that moved less than StuckDistanceCm in this long is stuck: it asks a passenger in front to
	 *  step aside (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "0.1", Units = "Seconds"))
	float StuckAskSeconds = 0.5f;

	/** Stuck this long: it re-paths; stuck twice on the way to a dawdle point: it gives the dawdle up (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "0.1", Units = "Seconds"))
	float StuckRepathSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Nudge", meta = (ClampMin = "1", Units = "Centimeters"))
	float StuckDistanceCm = 20.0f;

	// ---- Reactions to the ship moving (Decision 6) ----

	/** On the floor this long after a fall (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "Seconds"))
	float KnockedDownSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "Seconds"))
	float GettingUpSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "Seconds"))
	float StumbleSeconds = 0.8f;

	/** A standing passenger falls at a launch jolt with this chance, at most once per StandingFallCooldownSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", ClampMax = "1"))
	float StandingFallChance = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "Seconds"))
	float StandingFallCooldownSeconds = 3.0f;

	/** Earth launch, on the ground (off-block to the takeoff): a standing passenger stumbles at most once per this (s).
	 *  Grass bumps and seam ticks never make anyone stumble; only a hard brake or turn does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "Seconds"))
	float GroundStumbleCooldownSeconds = 3.0f;

	/** On the ground, a felt-motion Sway stumbles standing passengers only at this strength or more (felt g /
	 *  PassengerSwayG; 1 = the nav's hard-stop/hard-turn level at the default tuning, TurnKickG = PassengerSwayG = 0.22 g). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0"))
	float GroundStumbleMinSwayStrength = 1.0f;

	/** Seated, unbelted passengers are thrown at the first launch jolt this long after the Launch starts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "Seconds"))
	float ThrowFromSeatAfterLaunchSeconds = 1.0f;

	/** Only launch jolts at least this strong throw people out of seats (physics-netcode's Strength: 1 = the biggest jolt
	 *  at full burn, 0.33-1 during it; their suggested 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0"))
	float ThrowMinJoltStrength = 0.5f;

	/** Fallback only (physics-netcode's UPassengerPhysics::GetSuggestedReactionVelocity is used when it is in the module):
	 *  launch velocity of a passenger thrown out of a seat, along the push plus up (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float ThrownSpeedCmS = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float ThrownUpSpeedCmS = 250.0f;

	/** Fallback only: a standing passenger knocked down slides along the push at this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float KnockdownSlideSpeedCmS = 150.0f;

	/** Fallback only: a stumble steps the passenger along the push at this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float StumbleSpeedCmS = 120.0f;

	/** Without physics-netcode's motion event: seconds between the synthesized launch jolts (fallback only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Reactions", meta = (ClampMin = "0.1", Units = "Seconds"))
	float FallbackJoltIntervalSeconds = 1.2f;

	// ---- Money (economy-designer: Data/Milestone4_Passengers.csv). The SEAT BELTS fee is
	// FPreflightConsequenceFees::PassengerThrownFee on the template's ConsequenceFees. ----

	/** Fare per passenger aboard at lift-off (x the template's ContractPayMultiplier). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Economy", meta = (ClampMin = "0"))
	int32 Fare = 775;

	/** "Left at the gate: P-04 Dr. Ambrose Fitch (rebooked)", per passenger, category Passengers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Economy", meta = (ClampMin = "0"))
	int32 LeftAtGateFee = 500;

	// ---- Moods (stage 12; Docs/Economy.md "Passenger runs", Data/Milestone4_Passengers.csv rows Mood.*). Band
	// thresholds and fare multipliers are economy-designer's; the deltas are game-designer's. ----

	/** Every passenger starts the run at this mood (0-100). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0", ClampMax = "100"))
	float MoodStart = 70.0f;

	/** Lowest mood of each band (Furious is below BandMinUpset). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0", ClampMax = "100"))
	float BandMinHappy = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0", ClampMax = "100"))
	float BandMinFine = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0", ClampMax = "100"))
	float BandMinUneasy = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0", ClampMax = "100"))
	float BandMinUpset = 20.0f;

	/** Fare x this at Payout, by the band at the end of the run. The best possible net uses Fine. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0"))
	float FareMultiplierHappy = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0"))
	float FareMultiplierFine = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0"))
	float FareMultiplierUneasy = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0"))
	float FareMultiplierUpset = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood", meta = (ClampMin = "0"))
	float FareMultiplierFurious = 0.3f;

	/** Mood deltas (PLACEHOLDERS, game-designer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodThrownFromSeat = -20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodKnockedDown = -10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodStumble = -3.0f;

	/** Everyone aboard, once, when the launch runs with the gyro off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodRoughRide = -10.0f;

	/** Everyone aboard, once, when AUTO has to rotate late (Earth launch E4, "Late rotate"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodRoughRotation = -10.0f;

	/** Once per pick-up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodCarried = -10.0f;

	/** Found their seat taken ("That's my seat!"), once per run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodSatIn = -8.0f;

	/** Led (or carried) out of a seat that is not theirs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodLedOutOfWrongSeat = -3.0f;

	/** Their bag forfeited at the gate or lost overboard (once per bag). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodOwnBagLost = -25.0f;

	/** Per dent on their bag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodOwnBagDented = -8.0f;

	/** Aboard, unbelted and waiting (seated, or standing idle) under the lit sign, per MoodTickSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodUnbeltedUnderSign = -3.0f;

	/** Belted with the sign off in Cruise, per MoodTickSeconds, up to MoodSmoothFlightCap per flight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodSmoothFlight = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas", meta = (ClampMin = "0"))
	float MoodSmoothFlightCap = 10.0f;

	/** The two "per 30 s" ticks above (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas", meta = (ClampMin = "1", Units = "Seconds"))
	float MoodTickSeconds = 30.0f;

	/** A want served before it times out (a Calm want included). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodWantServed = 15.0f;

	/** A want left for WantIgnoredSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodWantIgnored = -10.0f;

	/** Calming a Furious passenger who had no Calm want. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodCalmed = 10.0f;

	/** A drink served with no Drink want; at most MoodDrinkNoWantCap per passenger per run (no drink farming). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodDrinkNoWant = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas", meta = (ClampMin = "0"))
	float MoodDrinkNoWantCap = 3.0f;

	/** The call button: every neighbour seated within CallButtonNeighbourRadiusCm, every CallButtonNeighbourSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodCallButtonNeighbour = -2.0f;

	/** Asteroid field (F4.4, Data/Milestone4F_Damage.csv Delta.NearMiss): a near miss, everyone aboard, at most the
	 *  field's MaxMoodNearMissesPerField (3) times per field, with a "Whoa!". A glancing blow counts as a near miss (the field
	 *  sends it as a NearMiss event, under the same cap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodNearMiss = -1.0f;

	/** Asteroid field (Delta.RockHit): every damaging rock hit, Light or Heavy, everyone aboard (on top of any throw). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodRockHit = -2.0f;

	/** Asteroid field (Delta.ThrillRide, Should): "What a ride!", everyone aboard at the end of a field with no hits and
	 *  enough near misses (the field decides: ThrillMinNearMisses). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Mood|Deltas")
	float MoodThrillRide = 5.0f;

	// ---- Wants (stage 12, PLACEHOLDERS, game-designer) ----

	/** In Cruise with the sign off, each passenger rolls for a want every this many seconds (random in the range). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "1", Units = "Seconds"))
	float WantRollMinSeconds = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "1", Units = "Seconds"))
	float WantRollMaxSeconds = 50.0f;

	/** Chance a roll gives a want at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "0", ClampMax = "1"))
	float WantChance = 0.75f;

	/** Of the wants a belted passenger rolls, this share is Stretch (the rest Drink). Unbelted: always Drink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "0", ClampMax = "1"))
	float StretchShare = 0.4f;

	/** A want not served in this long is ignored (MoodWantIgnored) and goes away (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "1", Units = "Seconds"))
	float WantIgnoredSeconds = 60.0f;

	/** A Stretch want nobody answered: they press the call button after this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "0", Units = "Seconds"))
	float CallButtonAfterSeconds = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "1", Units = "Seconds"))
	float CallButtonNeighbourSeconds = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "0", Units = "Centimeters"))
	float CallButtonNeighbourRadiusCm = 250.0f;

	/** Unbuckled to stretch: they stand in the aisle this long, then walk back and sit (and need buckling). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "0", Units = "Seconds"))
	float StretchMinSeconds = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "0", Units = "Seconds"))
	float StretchMaxSeconds = 40.0f;

	/** A Furious passenger who was calmed, led or carried waits this long before marching to the cockpit again (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Wants", meta = (ClampMin = "0", Units = "Seconds"))
	float FuriousCooldownSeconds = 45.0f;

	// ---- Stage 14c: the passenger with freight (Docs/MixedRuns_Plan.md; Data/Milestone5_Mixed.csv Freight.*). His
	// crate's dents and loss reuse MoodOwnBagDented and MoodOwnBagLost ----

	/** Standing by his crate in the hold: this much mood each FreightWorryTickSeconds (CSV Freight.WorryDelta). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight")
	float FreightWorryDelta = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0.5", Units = "Seconds"))
	float FreightWorryTickSeconds = 5.0f;

	/** The most the worry takes on one trip to the crate (negative; CSV Freight.WorryCapPerTrip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight")
	float FreightWorryCapPerTrip = -15.0f;

	/** At the receipt freeze: his crate Delivered and not Damaged (late counts as intact): "Splendid!" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight")
	float FreightIntactDelta = 10.0f;

	/** At the receipt freeze: Damaged, Undelivered, Lost or Forfeited: his mood is SET to this (Furious). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0", ClampMax = "100"))
	float FreightBadReceiptMood = 0.0f;

	/** Once per flight, at a random time in Cruise with the sign off, strapped or not: the CheckCrate want. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0", ClampMax = "1"))
	float FreightCheckRollChance = 0.5f;

	/** The roll's time, this long after Cruise starts (random in the range; waits for the sign to go off). Not in the CSV
	 *  (game-designer timing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0", Units = "Seconds"))
	float FreightRollMinSeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0", Units = "Seconds"))
	float FreightRollMaxSeconds = 60.0f;

	/** An open CheckCrate want unanswered this long with the sign off: he walks to his crate. Paused while the sign is
	 *  lit (he presses the call button instead). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0", Units = "Seconds"))
	float FreightIgnoreSeconds = 20.0f;

	/** After a CheckCrate want closes, the dent and slide triggers can open it again after this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0", Units = "Seconds"))
	float FreightCooldownSeconds = 30.0f;

	/** His crate unstrapped and moved at least this far since the last check opens the want. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "1", Units = "Centimeters"))
	float FreightSlideCm = 30.0f;

	/** The slide check's interval (server, his crate only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0.1", Units = "Seconds"))
	float FreightSlideCheckSeconds = 0.5f;

	/** Hold Use this long on him to Reassure (at his seat or at the crate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "0", Units = "Seconds"))
	float FreightReassureHoldSeconds = 1.0f;

	/** He counts as at his crate within this distance of its centre (cm), and walks again if it slides further than
	 *  FreightFollowCm from him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "50", Units = "Centimeters"))
	float FreightAtCrateCm = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight", meta = (ClampMin = "50", Units = "Centimeters"))
	float FreightFollowCm = 250.0f;

	/** Stage 14d (Docs/MixedRuns_Plan.md, economy item 6): on, an oversize item's owner frets like any freight owner (the
	 *  CheckCrate want, the walk aft, the receipt verdict). Off, the fallback: she keeps the bag rules only (dents
	 *  MoodOwnBagDented, loss MoodOwnBagLost), with no want and nothing at the receipt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Freight")
	bool bOversizeOwnerFrets = true;

	// ---- Shore leave and the round-up (stage 13, Docs/PassengerExtras_Plan.md section 3). Money and the mood rows are
	// Data/Milestone4_Passengers.csv (economy-designer); the rest are game-designer placeholders. ----

	/** Free time, from the first passenger stepping onto the berth to the recall horn (CSV Shore.FreeTimeSeconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "1", Units = "Seconds"))
	float FreeTimeSeconds = 90.0f;

	/** At an attraction during free time: this much mood per ShoreLeaveMoodTickSeconds (CSV Mood.Delta.ShoreLeavePer10s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave")
	float MoodShoreLeave = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "1", Units = "Seconds"))
	float ShoreLeaveMoodTickSeconds = 10.0f;

	/** Most mood one passenger gains on one shore leave (CSV Mood.Delta.ShoreLeaveCap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float MoodShoreLeaveCap = 20.0f;

	/** Stage 14d (economy, MixedRuns_Plan economy item 7): once, to each passenger still belted in their seat when the
	 *  recall horn sounds: the crew never let them off (CSV Mood.Delta.DeniedShoreLeave). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave")
	float MoodDeniedShoreLeave = -5.0f;

	/** Still ashore when the Shore Leave timer runs out (CSV Mood.Delta.LateBack). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave")
	float MoodLateBack = -10.0f;

	/** "Waiting at a shut door", per ShutDoorWaitTickSeconds of waiting (the call button's size). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave")
	float MoodShutDoorWait = -2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "1", Units = "Seconds"))
	float ShutDoorWaitTickSeconds = 20.0f;

	/** A passenger waiting at a shut door knocks (a line and the knock sound) every this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0.5", Units = "Seconds"))
	float DoorKnockSeconds = 4.0f;

	/** "Gopher Recovery Tug: fetched ... from the lounge", per passenger still ashore at departure, category Airlock and
	 *  recovery; their fare is refunded too (CSV Shore.TugFetchFee). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	int32 TugFetchFee = 400;

	/** Unbuckled passengers set off for the lounge one at a time, this far apart (single file through the doors). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0", Units = "Seconds"))
	float ShoreSendIntervalSeconds = 1.5f;

	/** Time at one attraction before (maybe) moving on to a second one (random in the range, s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "1", Units = "Seconds"))
	float AttractionStayMinSeconds = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "1", Units = "Seconds"))
	float AttractionStayMaxSeconds = 45.0f;

	/** Chance a passenger moves on to a second attraction (each picks one or two). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0", ClampMax = "1"))
	float SecondAttractionChance = 0.5f;

	/** Which attraction a passenger picks (weights; types with no free point in the level are skipped). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float AttractionWeightTelescope = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float AttractionWeightVending = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float AttractionWeightPhotoBooth = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float AttractionWeightBench = 20.0f;

	/** Round-up behaviour chances at the horn (weights; they need not add up to 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float RoundUpChanceComesBack = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float RoundUpChanceEngrossed = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float RoundUpChanceStubborn = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float RoundUpChanceAsleep = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	float RoundUpChanceLost = 0.05f;

	/** With a roster this big, the horn roll guarantees at least one passenger who needs fetching and at most one asleep. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0"))
	int32 RoundUpGuaranteeMinPassengers = 4;

	/** A Stubborn passenger drags the crew member leading them: their speed x this (physics-netcode applies it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0.1", ClampMax = "1"))
	float StubbornLeadSpeedMultiplier = 0.7f;

	/** Should, "I forgot my hat": a passenger who came back by themselves turns round at their seat once per run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0", ClampMax = "1"))
	float HatChance = 0.1f;

	/** Should (Must on mixed runs): a crate or bag moving at least this fast that hits a standing passenger knocks them
	 *  down (the knocked down mood hit and a tumble). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float CrateKnockMinSpeedCmS = 300.0f;

	/** Asleep on a bench: "Zzz..." every this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Shore Leave", meta = (ClampMin = "1", Units = "Seconds"))
	float SnoreSeconds = 4.0f;

	// ---- Stage 11: the rear door blowout (Docs/PassengerExtras_Plan.md section 4; CSV "Event" and "Mood" rows) ----
	// The roll itself is UMissionTemplate::BlowoutChance (CSV Event.BlowoutChance).

	/** The warning starts this far into In-flight Events when the checks pass (CSV Event.BlowoutWarningStartSeconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout", meta = (ClampMin = "0", Units = "Seconds"))
	float BlowoutWarningStartSeconds = 10.0f;

	/** A failed check is tried again this often (plan: every 2 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout", meta = (ClampMin = "0.5", Units = "Seconds"))
	float BlowoutRetrySeconds = 2.0f;

	/** No warning started by this far into In-flight Events: the blowout is skipped this run (CSV Event.BlowoutLastTrySeconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout", meta = (ClampMin = "0", Units = "Seconds"))
	float BlowoutLastTrySeconds = 25.0f;

	/** The hiss and the SEAL WARNING lamps before the burst (CSV Event.BlowoutWarningSeconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout", meta = (ClampMin = "0.5", Units = "Seconds"))
	float BlowoutWarningSeconds = 3.0f;

	/** People are only ejected while the burst lasts (CSV Event.BlowoutBurstSeconds); the pre-flight door pop uses it too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout", meta = (ClampMin = "0.5", Units = "Seconds"))
	float BlowoutBurstSeconds = 3.0f;

	/** Ejected out of the rear door (CSV Mood.Delta.Ejected). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout")
	float MoodEjected = -30.0f;

	/** Rescued without the tug (CSV Mood.Delta.Rescued). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout")
	float MoodRescued = 15.0f;

	/** Every passenger aboard who saw someone go out (once per burst; CSV Mood.Delta.WitnessEjection). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Blowout")
	float MoodWitnessEjection = -5.0f;

	// ---- Stage 8: the ticket check (Docs/PassengerExtras_Plan.md section 5). PLACEHOLDER timings (game-designer) ----

	/** Holding the ticket punch, hold Use this long on a passenger to punch their ticket (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Ticket Check", meta = (ClampMin = "0", Units = "Seconds"))
	float TicketPunchHoldSeconds = 1.0f;

	/** The boarding pass close-up stays on the puncher's screen this long (s; it never blocks movement). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Ticket Check", meta = (ClampMin = "0.1", Units = "Seconds"))
	float PassCloseUpSeconds = 2.0f;

	// ---- Stage 8: the stowaway. The fine is economy-designer's (CSV Stowaway.MissedStowawayFine); the rest is
	// game-designer's PLACEHOLDER tuning ----

	/** A stowaway still hidden or loose (bolting or tired) at the docking clamp: depot security's ledger line, category
	 *  Passengers (CSV Stowaway.MissedStowawayFine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0"))
	int32 MissedStowawayFine = 400;

	/** Who the stowaway is and how it looks (no seat, no bag). Empty body material and hat: MI_Pax_RockDust and
	 *  SM_Pax_Hat_SnapBrim (the tilt is in the mesh), resolved at the spawn by UTicketCheckComponent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway")
	FPassengerRosterEntry StowawayLook;

	/** Running speed: this times the crew's walk speed (the crew pawn's MaxWalkSpeed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0.1", ClampMax = "2"))
	float StowawayBoltSpeedMultiplier = 0.9f;

	/** The crew walk speed used when no crew pawn is found (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float StowawayFallbackCrewWalkSpeedCmS = 500.0f;

	/** Found: it runs this long before it tires (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Seconds"))
	float StowawayFirstBoltSeconds = 15.0f;

	/** Tired (or cornered, or let go without a seat): stands panting this long, when a Grab takes its hand (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Seconds"))
	float StowawayTiredSeconds = 8.0f;

	/** Not caught while tired: it runs again this long, then tires again (repeats) (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Seconds"))
	float StowawayReboltSeconds = 10.0f;

	/** Cornered: a crew member within this (2D) and another crew member ahead blocking the way: it gives up and stands
	 *  (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayCornerRadiusCm = 150.0f;

	/** The other crew member counts as "ahead" within this (2D) on the far side from the near one (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayCornerAheadCm = 500.0f;

	/** Flee targets: NavMesh points inside the ship within this radius (cm), at least the min distance away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "100", Units = "Centimeters"))
	float StowawayFleeSearchRadiusCm = 1500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayFleeMinDistanceCm = 300.0f;

	/** A flee line passing within this of a crew member (2D) runs past them: taken only when nothing else is left (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayFleePathClearCm = 120.0f;

	/** "Prefers the longer room": a flee target in the cabin (not the hold) scores this much extra (cm of distance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayLongRoomBonusCm = 300.0f;

	/** While running it picks a new flee target this often, or sooner when the walk ends (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0.1", Units = "Seconds"))
	float StowawayRepathSeconds = 0.8f;

	/** Once it picks a flee target it keeps running for it at least this long (no shuttling back and forth between two
	 *  crew), unless a crew member steps into its way (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Seconds"))
	float StowawayFleeCommitSeconds = 3.0f;

	/** "In its way": a crew member within this (2D) ahead of it, toward its flee target, breaks the commitment (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayFleeBlockedAheadCm = 200.0f;

	/** Pinched: two crew members in its room (hold or cabin), both within this (2D) and on opposite sides of it, one of
	 *  them closing in: it gives up as if cornered (cm). Standing guard at two doors is not a pinch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayPinchRadiusCm = 300.0f;

	/** "Closing in" for the pinch: a crew member walking toward it at least this fast (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float StowawayPinchClosingSpeedCmS = 50.0f;

	/** Second wind: for this long after a tired spell ends, cornering and the pinch cannot tire it again (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Seconds"))
	float StowawaySecondWindSeconds = 4.0f;

	/** It crosses the hold/cabin inner door at most once in this long (no ping-pong through the door) (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Seconds"))
	float StowawayDoorCrossGapSeconds = 5.0f;

	/** After a reversal it ducks off the aisle (a seat row or a corner, farthest from the crew) until a crew member
	 *  comes within this (2D), then bolts past (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Centimeters"))
	float StowawayDuckFlushRadiusCm = 300.0f;

	/** The toilet door rattles this long before it bursts open (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", Units = "Seconds"))
	float CubicleRattleSeconds = 1.0f;

	/** Caught and seated: its mood (a sulking face; the mood pays nothing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Stowaway", meta = (ClampMin = "0", ClampMax = "100"))
	float StowawayCaughtMood = 30.0f;

	// ---- Stage 9: the ticket offer and Express Disembarkation (Docs/PassengerExtras_Plan.md section 6). The money is
	// economy-designer's (Data/Milestone4_Passengers.csv); the timings are game-designer's PLACEHOLDER tuning ----

	/** A caught stowaway who buys: the pay line "Walk-up fare: stowaway", x ContractPayMultiplier, then x its mood band
	 *  like any fare (CSV Stowaway.WalkUpFare). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Walk-up Fare", meta = (ClampMin = "0"))
	int32 WalkUpFare = 500;

	/** The hidden roll after the thinking beat: the chance it buys (CSV Stowaway.BuyChance; never shown to players). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Walk-up Fare", meta = (ClampMin = "0", ClampMax = "1"))
	float WalkUpBuyChance = 0.8f;

	/** A buyer's mood from the sale on (Fine, the bottom of it; plan section 6). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Walk-up Fare", meta = (ClampMin = "0", ClampMax = "100"))
	float WalkUpStartMood = 60.0f;

	/** Holding the walk-up ticket book, hold Use this long on a caught stowaway to offer a ticket (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Walk-up Fare", meta = (ClampMin = "0", Units = "Seconds"))
	float TicketOfferHoldSeconds = 1.0f;

	/** The thinking beat (pats its pockets) before the roll lands (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Walk-up Fare", meta = (ClampMin = "0", Units = "Seconds"))
	float TicketOfferThinkSeconds = 3.0f;

	/** A refuser let go in the hold stands sulking this long, arms folded, then walks back to the cabin (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Walk-up Fare", meta = (ClampMin = "0", Units = "Seconds"))
	float RefuserSulkSeconds = 5.0f;

	/** Stowaway bounty (Bonuses), once per stowaway id per mission, one or the other: jettisoned by the lever or the
	 *  interlock after refusing the offer, or with no offer made (CSV Stowaway.Bounty.Refused / Bounty.NoOffer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Express Disembarkation", meta = (ClampMin = "0"))
	int32 StowawayBountyRefused = 200;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Express Disembarkation", meta = (ClampMin = "0"))
	int32 StowawayBountyNoOffer = 50;

	/** A paying passenger (a walk-up buyer too) out by the lever or the interlock: the fare is refunded and this goes on
	 *  the ledger (Passengers) when the tug brings them back; WrongfulJettisonPenaltyRescued if the crew rescues them
	 *  (CSV Airlock.WrongfulJettisonPenalty / WrongfulJettisonPenaltyRescued). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Express Disembarkation", meta = (ClampMin = "0"))
	int32 WrongfulJettisonPenalty = 500;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Express Disembarkation", meta = (ClampMin = "0"))
	int32 WrongfulJettisonPenaltyRescued = 150;

	/** Every passenger aboard and not in the hold, for each lever or interlock cycle that puts at least one person out
	 *  (stacking; in place of the blowout's MoodWitnessEjection; CSV Mood.Delta.WitnessJettison). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers|Express Disembarkation")
	float MoodWitnessJettison = -15.0f;
};

/** One passenger's replicated state (on the passenger pawn). Every machine shows the body from it. */
USTRUCT(BlueprintType)
struct FPassengerNetState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName PassengerId;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString ShortName;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName AssignedSeat;

	/** The look (resolved by the server from the roster entry or its default look; every machine applies it). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TSoftObjectPtr<UMaterialInterface> BodyMaterial;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TSoftObjectPtr<UStaticMesh> Hat;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FLinearColor Tint = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	int32 HatIndex = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerStatus Status = EPassengerStatus::AtGate;

	/** The seat they sit in (null while standing). The belt state is on the seat. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TObjectPtr<APassengerSeat> Seat = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerReaction Reaction = EPassengerReaction::None;

	/** Server world time the reaction started. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	double ReactionServerTime = 0.0;

	/** Crew member holding their hand (null = nobody). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TObjectPtr<APawn> LedBy = nullptr;

	/** Crew member carrying them over the shoulder (null = nobody). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TObjectPtr<APawn> CarriedBy = nullptr;

	/** Standing by their own seat because someone else sits in it ("That's my seat!"). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bComplaining = false;

	/** Walked off by the ground crew (left behind, at lift-off): hidden, no collision, no AI, for everyone. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bRemoved = false;

	/** Falls this mission (thrown from the seat, knocked down). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	int32 Tumbles = 0;

	/** Mood 0-100, rounded (the server keeps the exact value). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	uint8 Mood = 70;

	/** The band the server computed from Mood (clients have no thresholds). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerMoodBand MoodBand = EPassengerMoodBand::Fine;

	/** The want bubble (None = no bubble). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerWant Want = EPassengerWant::None;

	/** Furious and on the way to, or standing in, the cockpit doorway. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bAtCockpit = false;

	/** Standing in the aisle stretching (unbuckled for a Stretch want). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bStretching = false;

	/** The latest line over their head. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FPassengerSpeech Speech;

	/** Stage 13: shore leave state, the round-up roll (None before the horn), the attraction they are at or heading to,
	 *  and asleep (lying down; carry only). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerShoreState ShoreState = EPassengerShoreState::Aboard;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerRoundUp RoundUpBehaviour = EPassengerRoundUp::None;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerAttractionType AttractionType = EPassengerAttractionType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bAsleep = false;

	/** Stage 8: ticket punched this run, and by whom (the puncher's machine shows the pass close-up from it). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bVerified = false;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TObjectPtr<APlayerState> VerifiedBy = nullptr;

	/** Stage 8 (Should): holding their boarding pass out to the punch (during the hold, and for the card's 2 s after). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bPassOut = false;

	/** Stage 8: a stowaway (no manifest entry, no fare), its state and its hiding spot. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bStowaway = false;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EStowawayState StowawayState = EStowawayState::None;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EStowawaySpot StowawaySpot = EStowawaySpot::None;

	/** Stage 8: the crew seated it once this run. Caught once is caught: it never bolts again and is never fined; thrown
	 *  out of its seat it walks back to it (or any free seat). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bStowawayCaught = false;

	/** Stage 8 (round 7): just revealed, it slips past the crew: its capsule and the crew's ignore each other on every
	 *  machine (so a client's predicted walk does not snag on it). Set at the reveal, cleared by the server once the
	 *  reveal's second wind is over and it overlaps nobody. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bSlipPastCrew = false;

	/** Stage 9: the walk-up ticket offer (Thinking during the beat; the roll itself is never replicated before it lands).
	 *  Bought stays set on the passenger it became. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EStowawayOffer StowawayOffer = EStowawayOffer::None;

	/** Stage 9: a refuser let go in the hold, sulking with its arms folded (then it walks back to the cabin). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bSulking = false;

	/** Stage 14c: the crate they travel with (cargo manifest id; None = no freight). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName FreightId;

	/** Stage 14c: on a trip to their crate (walking there, standing by it wringing their hands, or walking back). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bFretting = false;
};

/** One passenger on the mission's passenger manifest (replicated on the game state as one struct). */
USTRUCT(BlueprintType)
struct FPassengerManifestEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName PassengerId;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString ShortName;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName AssignedSeat;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName BagId;

	/** Stage 14c: the crate they travel with (the roster's FreightId; PaxOwnCrate can change it for the run). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName FreightId;

	/** Stage 14c: what the receipt freeze did to them (the results note). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerFreightNote FreightNote = EPassengerFreightNote::None;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TObjectPtr<APassengerCharacter> Passenger = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerStatus Status = EPassengerStatus::AtGate;

	/** The seat they sit in now (None while standing). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName SeatId;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bBelted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString LedByName;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString CarriedByName;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	int32 Tumbles = 0;

	/** Released from the gate queue. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bReleased = false;

	/** Capsule centre inside the ship (live while Boarding is open, frozen at its close). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bAboard = false;

	/** Outside the ship when Boarding closed or at lift-off: fee charged once, no fare. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bLeftBehind = false;

	/** Aboard at lift-off: pays the fare at Payout. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bAboardAtLiftoff = false;

	/** The SEAT BELTS consequence fee was charged for this passenger (once per mission). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bThrownFeeCharged = false;

	/** Mood 0-100 (rounded) and its band, and the open want (stage 12). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	int32 Mood = 70;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerMoodBand MoodBand = EPassengerMoodBand::Fine;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerWant Want = EPassengerWant::None;

	/** Stage 13 (from the passenger's net state): shore state, round-up roll, attraction, asleep. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerShoreState ShoreState = EPassengerShoreState::Aboard;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerRoundUp RoundUp = EPassengerRoundUp::None;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EPassengerAttractionType AttractionType = EPassengerAttractionType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bAsleep = false;

	/** Stage 13: still ashore at departure, fetched by the Gopher Recovery Tug (fee charged, fare refunded, Furious). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bFetchedByTug = false;

	/** Stage 11: ejected in flight and brought back to the hold by the Gopher Recovery Tug (tow fee charged, fare refunded,
	 *  Furious). Still aboard. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bTowedFromSpace = false;

	/** Stage 8: ticket punched (the M clipboard's punched hole) and who punched it. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bVerified = false;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString VerifiedByName;

	/** Stage 9: a caught stowaway who bought a walk-up ticket (its fare is the WalkUpFare; the statement says so). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bWalkUp = false;

	/** Stage 9: put out of the ship by the lever or the interlock (a wrongful jettison): the fare is refunded. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bJettisoned = false;

	/** Stage 9: jettisoned and not back yet: the wrongful jettison penalty is billed when they come back (rescued: the
	 *  lower one; the tug: the full one). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bJettisonPenaltyPending = false;

	bool IsSeated() const { return Status == EPassengerStatus::Seated || Status == EPassengerStatus::Belted; }
	bool IsOwnSeat() const { return IsSeated() && SeatId == AssignedSeat; }
};

/** Stage 8: one stowaway this run. Never on the passenger list (the clipboard says MANIFEST 4); the results list them
 *  apart, and the debug line shows them. */
USTRUCT(BlueprintType)
struct FStowawayManifestEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FName PassengerId;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TObjectPtr<APassengerCharacter> Passenger = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EStowawaySpot Spot = EStowawaySpot::None;

	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EStowawayState State = EStowawayState::None;

	/** Inside the ship now (counts toward SOULS ABOARD). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bInside = false;

	/** Depot security found it at the clamp (the fine is on the ledger). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bFined = false;

	/** Stage 9: the walk-up ticket offer (Bought: it is on the passenger list now and not counted here any more). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	EStowawayOffer Offer = EStowawayOffer::None;

	/** Stage 9: put out by the lever or the interlock at least once this mission. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bJettisoned = false;

	/** Stage 9: the bounty paid for it (Bonuses; once per stowaway id per mission; 0 = none). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	int32 Bounty = 0;
};

/** The passenger manifest, replicated as one struct so clients get the counts and flags together. */
USTRUCT(BlueprintType)
struct FPassengerManifestState
{
	GENERATED_BODY()

	/** This mission's passengers, in roster order. Empty on cargo runs. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TArray<FPassengerManifestEntry> Entries;

	/** Boarding is open: passengers walk in, the aboard check runs. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bOpen = false;

	/** Boarding has closed this mission (left-behind fees charged, aboard frozen). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bClosed = false;

	/** The ship lifted off this mission (left-behind passengers removed, fares fixed). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bLiftedOff = false;

	/** The last FinalCallSeconds of an open Boarding: the departure board reads FINAL CALL. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bFinalCall = false;

	/** The cockpit's seat belt sign switch (stage 12). The sign follows it between Launch and Arrival (Ticket Check,
	 *  Cruise, In-flight Events); Boarding to Launch and Arrival light it whatever the switch says. On at MissionStart. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	bool bSignSwitchOn = true;

	/** Stage 8: everyone inside the ship who is not crew: passengers (not left behind or removed) and stowaways. The
	 *  cabin repeater's SOULS ABOARD in flight. */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	int32 SoulsAboard = 0;

	/** Stage 8: this run's stowaways (0 or 1). */
	UPROPERTY(BlueprintReadOnly, Category = "Passengers")
	TArray<FStowawayManifestEntry> Stowaways;

	int32 CountVerified() const
	{
		int32 Count = 0;
		for (const FPassengerManifestEntry& Entry : Entries)
		{
			Count += Entry.bVerified ? 1 : 0;
		}
		return Count;
	}

	int32 CountAboard() const
	{
		int32 Count = 0;
		for (const FPassengerManifestEntry& Entry : Entries)
		{
			Count += (Entry.bAboard && !Entry.bLeftBehind) ? 1 : 0;
		}
		return Count;
	}

	int32 CountLeftBehind() const
	{
		int32 Count = 0;
		for (const FPassengerManifestEntry& Entry : Entries)
		{
			Count += Entry.bLeftBehind ? 1 : 0;
		}
		return Count;
	}

	const FPassengerManifestEntry* Find(FName PassengerId) const
	{
		return Entries.FindByPredicate([PassengerId](const FPassengerManifestEntry& Entry) { return Entry.PassengerId == PassengerId; });
	}
};
