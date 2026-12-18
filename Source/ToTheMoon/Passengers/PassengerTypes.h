// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "PassengerTypes.generated.h"

class APassengerCharacter;
class APassengerSeat;
class APawn;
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
	Stretch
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

	bool IsSeated() const { return Status == EPassengerStatus::Seated || Status == EPassengerStatus::Belted; }
	bool IsOwnSeat() const { return IsSeated() && SeatId == AssignedSeat; }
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
