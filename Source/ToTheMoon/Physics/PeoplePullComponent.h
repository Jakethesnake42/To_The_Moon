// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Physics/PeoplePullTypes.h"
#include "PeoplePullComponent.generated.h"

class ACharacter;
class APawn;
class UToTheMoonCharacterMovementComponent;

/** Server: a person's capsule centre crossed the rear door's plane outward during a burst (crew and passengers). */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnPeoplePullEjected, APawn* /*Person*/, ETTMPullSource /*Source*/);

/** Server: an ejected passenger's capsule centre came back inside the rear door's plane (the life ring, a spacewalker's
 *  tow). Crew coming back in are told by their movement (EVA_Float ends, F6c's outside state reads Inside). */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPeoplePullReturned, APawn* /*Person*/);

/**
 *  The people pull (Docs/PassengerExtras_Plan.md section 7; stage 11 blowout and door pop, stage 9 lever and interlock),
 *  on the game state. physics-netcode.
 *
 *  - Server: StartPull starts a 3 s burst. The state (source, server start time, inner door sealed) replicates.
 *  - The flow path (every machine, from the state, the airlock and the cockpit door): in the hold, toward the rear door's
 *    opening; in the cabin, toward the inner doorway (then down the hold), unless the inner door was sealed at the start;
 *    in the cockpit, toward the cockpit doorway only while the cockpit door is open. It aims at a point past each doorway,
 *    so it funnels people through.
 *  - Crew: a predicted movement modifier (UToTheMoonCharacterMovementComponent, TTMPeopleMoveFlag::Pull in every move),
 *    the same on the owner and the server. Passengers (server-driven): the server sets the same flag on their movement.
 *  - Anchored, never pulled: belted passengers, seated people, anyone holding an AGrabHandle (and a passenger led by
 *    them), a suited crew member clipped on, anyone in the cockpit with its door shut (off the path).
 *  - Server: at the start, seated unbelted passengers on the path are thrown out of the seat, a led passenger slips out
 *    of an unanchored hand, a carried one is dropped. During the burst a capsule centre crossing the rear door's plane
 *    outward is ejected (OnPersonEjected; passengers start their drift outside here, crew float out in their own move).
 *    At the end, anyone it pulled who is still aboard tumbles. Each person's distance is logged ([Pull]).
 *  - Passengers outside (server): drift away from the door at EjectDriftCmS with a slow spin until the life ring holds
 *    them (SetPassengerHeldBy), they come back in (OnPersonReturned) or gameplay takes them (ReleaseOutsidePassenger).
 */
UCLASS(ClassGroup = (Physics), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UPeoplePullComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPeoplePullComponent();

	/** The game state's component, or null. Any side. */
	static UPeoplePullComponent* Get(const UObject* WorldContextObject);

	// ---- Server ----

	/** Server: start a burst now (3 s). bInnerDoorSealed: the inner door was sealed at the start (the path is the hold
	 *  only). A burst already running is restarted. */
	void StartPull(ETTMPullSource Source, bool bInnerDoorSealed);

	/** Server: a person crossed the rear door's plane outward during a burst. */
	FOnPeoplePullEjected OnPersonEjected;

	/** Server: an ejected passenger came back inside the rear door's plane. */
	FOnPeoplePullReturned OnPersonReturned;

	/** Server: put a passenger outside into the drift (from where they are, away from the rear door): the debug PaxEject
	 *  and the lever's callers use it; a burst does it by itself. Source only seeds the log. */
	void StartOutsideDrift(APawn* Passenger, ETTMPullSource Source);

	/** Server: stop moving an outside passenger (the tug takes them, removed from play). No OnPersonReturned. Call it
	 *  before teleporting them. */
	void ReleaseOutsidePassenger(APawn* Passenger, const TCHAR* Why);

	/** Server: the life ring (Holder) holds this outside passenger now; null = it lets go (the drift goes on). */
	void SetPassengerHeldBy(APawn* Passenger, AActor* Holder);

	/** Server: this passenger is outside and drifting (or on the ring). */
	bool IsPassengerOutside(const APawn* Passenger) const;

	/** Server: what holds this outside passenger (the life ring), or null. */
	AActor* GetPassengerHolder(const APawn* Passenger) const;

	/** Server: the passengers outside now. */
	void GetOutsidePassengers(TArray<APawn*>& OutPassengers) const;

	/** Server: end everything (mission reset): no burst, outside passengers let go of. */
	void ServerResetForMission();

	// ---- Any side ----

	/** A burst runs now (server clock). */
	UFUNCTION(BlueprintPure, Category = "People Pull")
	bool IsPullActive() const;

	/** As IsPullActive, for any world context (false without the component). */
	static bool IsPullActiveNow(const UObject* WorldContextObject);

	/** In the settle after a burst (this machine's clock, PullSettleSeconds from the burst's end) and on the pull's path at
	 *  Location: the leftover speed brakes hard (TTMPeopleMoveFlag::Settle). */
	bool IsSettlingNow(const FVector& Location) const;

	const FPeoplePullState& GetState() const { return PullState; }
	const FPeoplePullTuning& GetTuning() const { return Tuning; }

	/** The server's world time as this machine knows it (AGameStateBase::GetServerWorldTimeSeconds). */
	double GetServerTimeNow() const;

	/** The pull's direction at Location (unit, horizontal), from the replicated state and the level (the same on every
	 *  machine). False off the path (cockpit with its door shut, cabin behind a sealed inner door, outside the ship). The
	 *  burst's timing is not checked here. */
	bool GetPullDirection(const FVector& Location, FVector& OutDirection) const;

	/** Where Location is along the rear door's outward normal (cm; > 0 is past the door's plane). False without an airlock. */
	bool GetRearDoorDepth(const FVector& Location, float& OutDepthCm) const;

	/** The rear door's opening centre and its outward normal (unit). False without an airlock. */
	bool GetRearDoorFrame(FVector& OutCentre, FVector& OutOutward) const;

	/** The drift an ejected person leaves the door with (cm/s, world): EjectDriftCmS mostly aft (the rear door's
	 *  outward normal), turned by up to EjectSpreadDeg of yaw and EjectPitchSpreadDeg of pitch by Seed and the burst's
	 *  serial (the same on every machine). CrossingLocation: where they crossed the door plane; off the centre line they
	 *  turn toward their own side (plus EjectFanDegPerMetre), so people side by side stay side by side. Pass the location
	 *  the move crossed at on both machines. */
	FVector ComputeEjectDrift(uint32 Seed, const FVector& CrossingLocation) const;

	/** As above, crossing on the door's centre line (no side of its own): the seed alone picks the side. */
	FVector ComputeEjectDrift(uint32 Seed) const;

	/** A seed for ComputeEjectDrift that every machine agrees on (the player id for crew). */
	static uint32 GetPersonSeed(const APawn* Person);

	/** Is this person anchored against the pull now? Server: everyone (passengers: belted, seated, led by a handle
	 *  holder). Any side: crew from replicated state (handle, clipped on, seated). */
	static bool IsAnchored(const APawn* Person);

	/** Server: the pull flag for a server-driven (non-player) pawn's next move. */
	uint8 GetNpcMoveFlags(const ACharacter* Character) const;

	FString DescribeForDebug() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "People Pull")
	FPeoplePullTuning Tuning;

	UPROPERTY(ReplicatedUsing = OnRep_PullState)
	FPeoplePullState PullState;

	UFUNCTION()
	void OnRep_PullState();

private:
	/** Server: one person during a burst. */
	struct FPullTrack
	{
		TWeakObjectPtr<APawn> Person;
		FVector Start = FVector::ZeroVector;
		FVector Last = FVector::ZeroVector;
		float StartDepthCm = 0.0f;
		float LastDepthCm = 0.0f;
		float TravelledCm = 0.0f;
		/** On the path and not anchored at some point of the burst. */
		bool bPulled = false;
		bool bEjected = false;
		bool bPassenger = false;
	};

	/** Server: one passenger outside. */
	struct FOutsideTrack
	{
		TWeakObjectPtr<APawn> Person;
		TWeakObjectPtr<AActor> Holder;
		FVector DriftVelocity = FVector::ZeroVector;
		FVector LastLocation = FVector::ZeroVector;
		float SpinDegS = 0.0f;
		double Since = 0.0;
		bool bLeftDoor = false;
	};

	/** Server: the burst's people (set at StartPull, ended in FinishBurst). */
	TArray<FPullTrack> Tracks;
	bool bServerBurstOpen = false;

	/** Server: people the burst left near the rear door, watched for a few seconds after it (AfterWatchUntil, server
	 *  time): one who slides out on what is left of their speed is ejected like the burst's own, never silently. */
	TArray<FPullTrack> AfterTracks;
	double AfterWatchUntil = 0.0;

	TArray<FOutsideTrack> Outside;

	/** Server: the start of a burst: who is on the path, seats, hands and shoulders, the pawn wall for passengers. */
	void BeginBurst();

	/** Server, each tick of a burst: distances, who is pulled, ejections. */
	void TickBurst();

	/** Server: the burst ended: the tumble, the log, the pawn wall. */
	void FinishBurst();

	/** Server, each tick after a burst: AfterTracks' crossings of the door plane. */
	void TickAfterBurst();

	/** Server: Track's person crossed the rear door plane (When: for the log). */
	void EjectTrack(FPullTrack& Track, const TCHAR* When);

	/** Server, each tick: the passengers outside. */
	void TickOutside(float DeltaSeconds);

	FOutsideTrack* FindOutside(const APawn* Passenger);
	const FOutsideTrack* FindOutside(const APawn* Passenger) const;

	/** Server: a passenger leaves the drift (the movement back to falling, the pawn wall back). */
	void EndOutsideMotion(APawn* Passenger);

	/** Is this passenger (server) anchored: belted, seated, led by a handle holder, carried by an anchored crew member? */
	static bool IsPassengerAnchoredServer(const APawn* Passenger);

	/** The rear door's pawn wall ignored by Character's capsule (passengers; crew do it in their move). */
	void SetPawnWallIgnored(ACharacter* Character, bool bIgnore) const;

	/** The cockpit door (cached), if any. */
	const AActor* GetCockpitDoor() const;
	mutable TWeakObjectPtr<AActor> CachedCockpitDoor;
	mutable bool bCockpitDoorSearched = false;
};
