// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Physics/PassengerPhysicsTypes.h"
#include "PassengerPhysics.generated.h"

class ACharacter;
class UPrimitiveComponent;

/**
 *  Physics for passengers (Docs/PassengerRuns_Plan.md, Decisions 1 and 6). A passenger is a server-driven ACharacter,
 *  never a physics body: its "physics comedy" is the server launching its capsule (thrown from a seat, knocked down,
 *  stumbling) and clients seeing ordinary replicated character movement.
 *
 *  Tuning lives on this class's defaults, read from Config/DefaultGame.ini, section [/Script/ToTheMoon.PassengerPhysics]
 *  (same names as below). All PLACEHOLDER.
 */
UCLASS(Config=Game)
class TOTHEMOON_API UPassengerPhysics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 *  Server: launch a passenger's capsule. Velocity in cm/s (world).
	 *  - bKnockDown true (thrown from a seat, knocked down): Velocity replaces the current velocity, the AI's path is
	 *    stopped, the horizontal speed is capped at KnockMaxHorizontalSpeedCmS and the vertical at KnockMaxUpSpeedCmS.
	 *  - bKnockDown false (stumble): Velocity is added to the current velocity, total capped at the Stumble caps.
	 *  Robust start: if the passenger is attached (seat, carrier) it is detached (world transform kept, upright); its
	 *  capsule collision and movement are switched back on if off (logged); if it was attached or its capsule overlaps
	 *  anything, it is first moved (capsule overlap tests, no wall between, inside the ship if it started inside) to the
	 *  nearest clear spot within SeatExitMaxDistanceCm, preferring the launch direction. "Overlaps anything" includes any colliding mesh
	 *  (the seat it was just detached from, even one that lets pawns through). A knock-down that had to be moved clear
	 *  gets at least SeatExitMinUpSpeedCmS upward so it clears the seat. It is in Falling afterwards; the flight is a
	 *  normal swept character move, so it cannot leave through a wall or the in-flight doorway pawn wall. The caller
	 *  knocks it down when it lands (ACharacter::LandedDelegate / Landed).
	 *  Floor rules (inside the ship): a passenger only ever lands on the ship floor, never on a seat, rack, bag, crate
	 *  or another pawn (IsNotPassengerFloor, or more than FloorToleranceCm above the floor found under it at launch):
	 *  - the start spot must have ship floor under it (falls back to any clear spot if none has);
	 *  - a knock-down is aimed (bAimThrowsAtFreeFloor): the horizontal velocity is aimed at the best free floor spot
	 *    within AimSearchRadiusCm of the start, reachable in a straight line: closest to where it would have landed, but
	 *    the aisle (ship centre line, AisleSideWeight) beats the gaps by the hull, and level footprint and NavMesh spots
	 *    beat the rest (UnevenFootprintPenaltyCm, OffNavMeshPenaltyCm);
	 *  - a UPassengerLandingWatchComponent then watches it land and hops it off (or, last resort, teleports it) onto the
	 *    nearest free floor if it still ends up on something.
	 *  Clamps, aims, spot moves and slide-offs are logged (LogCargoPhysics, "[Pax]").
	 */
	UFUNCTION(BlueprintCallable, Category="Passengers")
	static void LaunchCharacter(ACharacter* Passenger, FVector Velocity, bool bKnockDown);

	/**
	 *  Optional helper: the launch velocity this class's tuning suggests for a passenger reacting to a ship motion event
	 *  (AShipInteriorVolume::OnShipMotionImpulse), Direction and Strength as received. bFromSeat: thrown out of a seat
	 *  (unbelted) rather than standing. Who reacts (belted, seated, standing, the 50 % roll) is the caller's rule.
	 *  - LaunchJolt / DockingClunk / Kick, from a seat: Direction x (SeatThrowBaseSpeedCmS + SeatThrowSpeedPerStrengthCmS
	 *    x Strength) + up SeatThrowUpSpeedCmS (bKnockDown true). Lands about 1-1.5 m away.
	 *  - Same kinds, standing: Direction x StandingKnockSlideSpeedCmS x clamp(Strength, 0.5, 1.5) + up
	 *    StandingKnockUpSpeedCmS (bKnockDown true): a short slide at the crates' launch slide speed.
	 *  - DockingBrake and Sway (F2 felt motion): Direction x StumbleSpeedCmS x clamp(Strength, 0.5, 1.5), no hop
	 *    (bKnockDown false).
	 */
	static FVector GetSuggestedReactionVelocity(EShipMotionImpulseKind Kind, const FVector& Direction, float Strength, bool bFromSeat);

	/**
	 *  Server: make sure a passenger that has just stood up (or otherwise ended up free and not attached) is on passenger
	 *  floor. If it stands or rests on something that is not floor (a seat cushion after "stood up in place", a bag, a
	 *  rack), the landing watch (UPassengerLandingWatchComponent) is started: it hops the passenger to the best free floor
	 *  spot (the aisle first), up to MaxSlideOffHops times, then teleports it there. Cheap when it is already on the floor
	 *  (one sphere sweep and a few floor line traces; nothing is started or logged). Never restarts a watch that is already
	 *  running (a launch's), so a hop's own Walking -> Falling change cannot reset the hop count.
	 *  Ignored (false) on clients, for attached passengers (seated, carried), with movement off (MOVE_None) or capsule
	 *  query collision off. Returns true if a watch was started.
	 *  Called by UToTheMoonCharacterMovementComponent when a passenger goes from Walking to Falling (the safety net), and
	 *  meant to be called by the passenger code right after any stand-up (APassengerCharacter::StandUp).
	 */
	UFUNCTION(BlueprintCallable, Category="Passengers")
	static bool EnsureOnPassengerFloor(ACharacter* Passenger);

	/**
	 *  Is this surface never a floor for a passenger? Same answer on every machine (no state). True for: a component
	 *  with CanCharacterStepUpOn = No (crates, bags), a simulating body, anything owned by a pawn or an APassengerSeat,
	 *  an actor with a UGrabbableComponent, or a component or actor tagged NotFloorTag ("PaxNotFloor": racks, frames,
	 *  tables; set in the level or Blueprint). Used by the passenger launch and by UToTheMoonCharacterMovementComponent::
	 *  IsWalkable for passengers (they never stand on one: they slide off).
	 */
	static bool IsNotPassengerFloor(const UPrimitiveComponent* Component);

	/** Does this character follow the passenger floor rules (it is an APassengerCharacter)? */
	static bool UsesPassengerFloorRules(const ACharacter* Character);

	/** Tag (component or actor) that makes a surface "not a floor" for passengers: PaxNotFloor. */
	static FName GetNotFloorTag();

	// ---- Caps (stability) ----

	/** Knock-down launch: horizontal speed cap (cm/s). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Caps", meta=(ClampMin="0"))
	float KnockMaxHorizontalSpeedCmS = 300.f;

	/** Knock-down launch: upward speed cap (cm/s). 350 = about 60 cm of hop. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Caps", meta=(ClampMin="0"))
	float KnockMaxUpSpeedCmS = 350.f;

	/** Any launch: downward speed cap (cm/s). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Caps", meta=(ClampMin="0"))
	float MaxDownSpeedCmS = 200.f;

	/** Stumble: horizontal speed cap of the result (current velocity + push), cm/s. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Caps", meta=(ClampMin="0"))
	float StumbleMaxHorizontalSpeedCmS = 150.f;

	/** Stumble: upward speed cap (cm/s). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Caps", meta=(ClampMin="0"))
	float StumbleMaxUpSpeedCmS = 60.f;

	/** Launched out of a seat (was attached): at least this upward speed (cm/s), so it clears the seat. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Seat exit", meta=(ClampMin="0"))
	float SeatExitMinUpSpeedCmS = 120.f;

	/** Clear-spot search radius around the capsule (cm) when it starts in a seat or overlapping something. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Seat exit", meta=(ClampMin="0"))
	float SeatExitMaxDistanceCm = 90.f;

	// ---- Landing on the floor (aim, landing watch) ----

	/** Knock-downs inside the ship are re-aimed at free floor when they would land on a seat, rack, bag or behind a seat back. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing")
	bool bAimThrowsAtFreeFloor = true;

	/** How far from the launch start (cm) the aim looks for free floor. 200 covers the aisle from any seat. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="25"))
	float AimSearchRadiusCm = 200.f;

	/** Spacing of the free-floor search grid (cm), aligned with the ship's long axis. 10 always samples the narrow aisle;
	 *  larger is cheaper (one line trace per cell, nearest-first, stops at the first free spot). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="5"))
	float FloorSearchStepCm = 10.f;

	/** A surface more than this above the ship floor found under the passenger at launch is not floor (cm). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="1"))
	float FloorToleranceCm = 15.f;

	/** Landing watch: a passenger whose capsule bottom rests more than this above the launch floor height (cm) is not on
	 *  the floor, whatever it touches (the curved lower hull beside a window seat holds it about 20 cm up). Standing on the
	 *  floor it is about 2 cm up (the movement's floor distance). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="3"))
	float LandedMaxRiseCm = 10.f;

	/** Free-floor spots: the ship's centre line (from the AShipInteriorVolume) is the aisle. A spot more than
	 *  AisleHalfWidthCm to the side of it costs AisleSideWeight cm of extra distance per cm further out, so the aim and the
	 *  slide-off prefer the aisle over the gaps by the hull (1.5, half width 40: a gap by the hull right at the landing
	 *  point, 170 cm off the centre line, costs 195; the aisle 170 cm away costs 170 and wins). 0 = nearest spot only. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	float AisleSideWeight = 1.5f;

	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	float AisleHalfWidthCm = 40.f;

	/** Free-floor spots (throw aim, slide-off hops): the best spot found is then pulled up to this far (cm) toward the
	 *  ship's centre line (never past it), if the pulled spot is still free (floor, clear, straight path, level if the
	 *  original was). The plain search takes the spot nearest the landing point, which in the narrow aisle is its edge, so
	 *  a capsule landing there clips the seat edge (seat collision reaches x ±67, a passenger is 34 wide: an aim at ±30
	 *  landed on seat edges at Z 142-154). 12 aims a sideways throw at about ±18 (15 cm clear of the seat). 0 = off. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	float AisleCentrePullCm = 12.f;

	/** Free-floor spots: the floor under the capsule's footprint (4 points at 0.8 x its radius, along and across the ship)
	 *  must be within FootprintMaxRiseCm of the floor height, seats and bags skipped; else the spot costs
	 *  UnevenFootprintPenaltyCm extra (it is half on the curved hull or a ledge). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="1"))
	float FootprintMaxRiseCm = 6.f;

	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	float UnevenFootprintPenaltyCm = 150.f;

	/** Free-floor spots: when the level has a NavMesh, a spot whose floor point does not project onto it (within 15 cm
	 *  sideways) costs this much extra. The aisle is navigable; tight gaps by the hull usually are not. 0 = ignore. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	float OffNavMeshPenaltyCm = 100.f;

	/** The landing watch gives up after this long (s). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0.5"))
	float LandingWatchSeconds = 4.f;

	/** Falling but moving slower than this (cm/s) for LandingStallSeconds = stuck on top of something. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="1"))
	float LandingStallSpeedCmS = 30.f;

	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0.05"))
	float LandingStallSeconds = 0.25f;

	/** Landed on something that is not floor: hop toward the nearest free floor within this (cm). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="25"))
	float SlideOffSearchRadiusCm = 200.f;

	/** Slide-off hop: horizontal speed cap and upward speed (cm/s). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	float SlideOffMaxSpeedCmS = 250.f;

	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	float SlideOffUpSpeedCmS = 120.f;

	/** Hops before the last resort (teleport onto the free floor spot). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Landing", meta=(ClampMin="0"))
	int32 MaxSlideOffHops = 2;

	// ---- Suggested reactions (GetSuggestedReactionVelocity) ----

	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Reactions", meta=(ClampMin="0"))
	float SeatThrowBaseSpeedCmS = 160.f;

	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Reactions", meta=(ClampMin="0"))
	float SeatThrowSpeedPerStrengthCmS = 100.f;

	/** Up speed of a throw from a seat (cm/s). 150 = about 11 cm of hop: it does not sail over the next seat pan. */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Reactions", meta=(ClampMin="0"))
	float SeatThrowUpSpeedCmS = 150.f;

	/** Standing passenger knocked down: slide speed (cm/s). 70 = the crates' launch slide speed (AftMaxSpeedCmS). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Reactions", meta=(ClampMin="0"))
	float StandingKnockSlideSpeedCmS = 70.f;

	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Reactions", meta=(ClampMin="0"))
	float StandingKnockUpSpeedCmS = 100.f;

	/** Docking brake stumble toward the nose (cm/s). */
	UPROPERTY(Config, EditDefaultsOnly, Category="Passengers|Reactions", meta=(ClampMin="0"))
	float StumbleSpeedCmS = 80.f;
};

/**
 *  Server only, added at runtime by UPassengerPhysics::LaunchCharacter to a passenger launched inside the ship (never
 *  replicated: clients see the result as ordinary replicated character movement). Watches the passenger land; if it
 *  ends up on something that is not floor (walking on it, or stuck falling on top of it), or its capsule rests more
 *  than LandedMaxRiseCm above the launch floor height (on the curved hull), hops it toward the best free floor spot
 *  (same scoring as the aim: the aisle first), up to MaxSlideOffHops times, then teleports it there. Stops when it is on the floor, attached again
 *  (seated, carried), or after LandingWatchSeconds. Logged as "[Pax]".
 */
UCLASS(ClassGroup=(Passengers))
class TOTHEMOON_API UPassengerLandingWatchComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPassengerLandingWatchComponent();

	/** Start (or restart) watching. FloorZ: the ship floor height found under the passenger at launch, if any. */
	void StartWatch(bool bInHasFloorZ, float InFloorZ);

	/** Is a watch running (a launch's or a stand-up's)? */
	bool IsWatching() const { return IsComponentTickEnabled(); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void StopWatch();

	bool bHasFloorZ = false;
	float FloorZ = 0.f;
	double WatchedSeconds = 0.0;
	double StalledSeconds = 0.0;
	int32 SlideOffHops = 0;
	FVector LastLocation = FVector::ZeroVector;
};
