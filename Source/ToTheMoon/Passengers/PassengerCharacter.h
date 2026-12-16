// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Passengers/PassengerTypes.h"
#include "PassengerCharacter.generated.h"

class APassengerAIController;
class APassengerDawdlePoint;
class APassengerSeat;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/** What the passenger is doing (server only, never replicated: clients see FPassengerNetState). */
enum class EPassengerGoal : uint8
{
	/** In the gate queue, or standing where they are. */
	Wait,
	/** Walking to a dawdle point. */
	ToDawdle,
	/** Standing at a dawdle point until GoalUntil. */
	Dawdling,
	/** Walking to their own seat (or a free one, if they picked the wrong seat). */
	ToSeat,
	/** Holding a crew member's hand. */
	Follow,
	/** Over a crew member's shoulder. */
	Carried,
	/** In a seat. */
	Seated,
	/** Stands where they are (after a fall in flight, left behind, or put down in flight). */
	StandStill,
	/** A short straight walk out of someone's way (the nudge), then back to GoalBeforeStep. */
	StepAside
};

/**
 *  A passenger (Docs/PassengerRuns_Plan.md, Decisions 1-6, stage 7). A server-driven character: the server walks it
 *  (APassengerAIController, NavMesh), seats it, attaches it to a carrier's shoulder, launches its capsule when the ship
 *  jolts (physics-netcode's UPassengerPhysics through TTMPassengerMotionBridge); clients see replicated movement,
 *  attachment and FPassengerNetState, and set the body pose, collision and debug label from it on every machine.
 *
 *  Placeholder look: the mannequin with a tint and a hat; knocked down = the mesh laid on its side (no AnimBP needed).
 *  A real AnimBP should read GetNetState(): Reaction (+ ReactionServerTime), Seat != null (sitting), bBelted on the
 *  seat, CarriedBy != null (over the shoulder), LedBy != null (holding a hand), bComplaining, and the movement speed.
 *  Then turn bPoseMeshForReactions off.
 */
UCLASS()
class APassengerCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	APassengerCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

	const FPassengerNetState& GetNetState() const { return NetState; }
	FName GetPassengerId() const { return NetState.PassengerId; }
	bool IsBelted() const;

	/** Any side: re-applies pose, collision, visibility and label from the replicated state. */
	void RefreshBody();

	// ---- Server (UPassengerManifestComponent) ----

	/** Right after spawning: who this is and the run's tuning. */
	void InitPassenger(const FPassengerRosterEntry& InRoster, const FPassengerRunTuning& InTuning);

	/** Leaves the gate queue, with this run's rolls. */
	void Release(bool bInDawdle, bool bInWrongSeat);

	bool IsReleased() const { return bReleased; }

	/** FINAL CALL: hurry, and stop dawdling if outside the ship. */
	void FinalCall(bool bOutsideShip);

	/** Boarding closed with them outside, or removed at lift-off. */
	void SetLeftBehind();

	/** Lift-off: hidden, no collision, no AI, on every machine. */
	void RemoveFromPlay();

	/** Sits in Seat (false if it is taken). Leaves any hand or shoulder first. */
	bool SitIn(APassengerSeat* Seat);

	/** Out of the seat to the seat's stand spot (or where they are when bInPlace). */
	void StandUp(bool bInPlace);

	void StartFollow(APawn* Leader);
	void StopFollow();

	void StartCarry(APawn* Carrier);

	/** Off the shoulder onto Location (already swept clear by the caller): collision and movement back on, falling so
	 *  they land on whatever is below. FacingYaw: the way they face (default: their own yaw). */
	void PutDownAt(const FVector& Location, TOptional<float> FacingYaw = TOptional<float>());

	/** True if this passenger's capsule fits at Location (ECC_Pawn overlap; ignores itself and AlsoIgnore). Any side. */
	bool IsCapsuleClearAt(const FVector& Location, const AActor* AlsoIgnore = nullptr) const;

	/** Nudge (Decision 3): an idle standing passenger steps out of the way of someone coming from BlockerLocation and
	 *  heading along BlockerDirection (2D). False if they are busy, on cooldown or have nowhere to go. */
	bool RequestStepAside(const FVector& BlockerLocation, const FVector& BlockerDirection, const TCHAR* Why);

	/** Standing, idle and free to step aside (not seated, led, carried, on the floor, walking or removed). */
	bool IsIdleStanding() const;

	/** Reacts to the ship moving: Stumble (pushed, stays up), KnockedDown (down where they are, slides), Thrown (out of
	 *  a seat, lands KnockedDown). Velocity is the capsule launch. */
	void React(EPassengerReaction Reaction, const FVector& Velocity);

	/** Back to what they were doing (own seat during boarding; stand still in flight). bComplain: "That was rough!" */
	void ResumeOwnGoal(bool bComplain);

	/** Debug: teleport (no sweep) and stop. */
	void DebugPlaceAt(const FVector& Location);

	/** Server: what they are doing, for PaxStatus. */
	FString DescribeGoal() const;

	EPassengerGoal GetGoal() const { return Goal; }
	double GetLastFallTime() const { return LastFallTime; }
	void SetLastFallTime(double Time) { LastFallTime = Time; }
	bool IsOnTheFloor() const;

	/** Status written by the manifest (aboard, left behind...). */
	void SetStatus(EPassengerStatus NewStatus);

	void ForceDawdle();

protected:

	/** Fallback hats by roster HatIndex, for roster entries with no Hat and no default look (P-01..P-06 have one). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Look")
	TArray<TObjectPtr<UStaticMesh>> HatMeshes;

	/** Fallback: vector parameter set to the roster tint on every mesh material, only when the passenger has no body
	 *  material (the MI_Pax_* looks are their own colour). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Look")
	FName TintParameterName = TEXT("Tint");

	/** Placeholder poses by turning the mesh (knocked down on its side, sitting lower). Off when an AnimBP does it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Look")
	bool bPoseMeshForReactions = true;

	/** Sitting: the mesh drops this far (cm) so the hips meet the cushion (placeholder pose). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Look")
	float SeatedMeshDropCm = 40.0f;

	/** Carried: offset from the carrier's capsule centre (carrier space, cm) and rotation (over the shoulder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Carry")
	FVector CarryOffset = FVector(-10.0f, 38.0f, 45.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Carry")
	FRotator CarryRotation = FRotator(0.0f, 90.0f, 80.0f);

	/** Debug label over the head: name, seat, BELT / NO BELT (every machine). The label component is not created in
	 *  Shipping builds, so this does nothing there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Debug")
	bool bShowDebugLabel = true;

	/** A cartoon "oof" as they fall or are thrown (every machine). Placeholder until passenger voice lines exist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> FallSound;

	/** Thud when a thrown passenger lands in the aisle (every machine). Suggested: /Game/Audio/SFX/SFX_BraceThunk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> LandSound;

	/** A grumble when they start complaining ("That's my seat!", "Put me down!"; every machine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> ComplainSound;

	/** Server brain rate (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger", meta = (ClampMin = "0.02", Units = "Seconds"))
	float ThinkIntervalSeconds = 0.1f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UTextRenderComponent> DebugLabel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UStaticMeshComponent> HatMesh;

private:

	UFUNCTION()
	void OnRep_NetState();

	/** Server: replicate now and tell the manifest. */
	void CommitNetState();

	APassengerAIController* GetPassengerController() const;
	void Think();
	void ThinkToSeat(double Now);
	void ThinkFollow(double Now);
	void ThinkReaction(double Now);
	void SetWalkSpeed(float SpeedCmS);
	void SetReaction(EPassengerReaction NewReaction);
	void DetachFromSeatOrCarrier();
	bool IsInsideShip() const;
	void UpdateLabel();
	void ApplyLook();

	/** Server: movement back on (falling, so they settle) if something left it off (MOVE_None). */
	void EnsureCanMove();

	/** Server: the nudge, the step-off-a-bag and the stuck-walker checks (every Think). */
	void ThinkNudge(double Now);
	void ThinkStepAside(double Now);
	void ThinkStuck(double Now);
	bool IsStandingOnCargo() const;
	bool FindStepSpot(const FVector& BlockerLocation, const FVector& BlockerDirection, FVector& OutSpot) const;
	void StartStepTo(const FVector& Spot, const TCHAR* Why);

	/** Server: a capsule sweep (ECC_Pawn, at the capsule's height) from here to To is clear (ignores AlsoIgnore). */
	bool HasClearStraightWalk(const FVector& To, const AActor* AlsoIgnore = nullptr) const;

	/** Server: a bag or crate (cargo or a simulating body) within PaxLuggageProbeCm along Dir (2D). */
	bool IsLuggageAhead(const FVector& Dir) const;

	/** Server: the last bit to the seat's stand point, straight (no NavMesh). */
	void StepToSeatStand(const APassengerSeat* Seat);

	/** Every machine: the leader and the led passenger never block each other (from the replicated LedBy). */
	void UpdateLeaderCollisionIgnore();

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FPassengerNetState NetState;

	/** Any side: plays the fall, land and complain sounds for what changed since the last call. */
	void PlayStateSounds();

	// ---- Any side: what this machine last played sounds for (seeded at BeginPlay) ----
	double ShownReactionTime = -1.0;
	EPassengerReaction ShownReaction = EPassengerReaction::None;
	bool bShownComplaining = false;

	// ---- Server only ----

	FPassengerRunTuning Tuning;
	EPassengerGoal Goal = EPassengerGoal::Wait;
	double GoalUntil = 0.0;
	bool bReleased = false;
	bool bWillDawdle = false;
	bool bWantsWrongSeat = false;
	bool bHurry = false;
	TWeakObjectPtr<APassengerDawdlePoint> DawdlePoint;
	FVector DawdleSpot = FVector::ZeroVector;
	double LostGripSince = -1.0;
	double LastFallTime = -1000.0;
	double NextRepathTime = 0.0;
	float ThinkAccumulator = 0.0f;
	bool bComplainAfterReaction = false;

	// Nudge (StepAside goal)
	EPassengerGoal GoalBeforeStep = EPassengerGoal::StandStill;
	double GoalUntilBeforeStep = 0.0;
	FVector StepSpot = FVector::ZeroVector;
	double StepUntil = 0.0;
	double NextNudgeTime = 0.0;

	// Stuck walker: where it was when progress was last measured
	FVector ProgressAnchor = FVector::ZeroVector;
	double ProgressAnchorTime = -1.0;
	double LastStuckAskTime = -1000.0;
	int32 StuckRepaths = 0;

	/** Straight steps at the seat's stand point since the last NavMesh walk to it (one done: close enough sits). */
	int32 SeatStraightSteps = 0;

	/** "Someone's luggage is in the aisle!" said once. */
	bool bComplainedAboutLuggage = false;

	// ---- Every machine ----

	/** The pawn this passenger's capsule currently ignores (its leader). */
	TWeakObjectPtr<APawn> IgnoredLeader;

	FVector MeshBaseLocation = FVector::ZeroVector;
	FRotator MeshBaseRotation = FRotator::ZeroRotator;
	bool bLookApplied = false;
	FString ShownLabel;
};
