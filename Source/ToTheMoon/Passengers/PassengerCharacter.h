// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Passengers/PassengerTypes.h"
#include "Cargo/UseInteractable.h"
#include "PassengerCharacter.generated.h"

class APassengerAIController;
class APassengerAttractionPoint;
class APassengerDawdlePoint;
class APassengerSeat;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialBillboardComponent;
class UMaterialInterface;
class UTexture2D;
class UMaterialInstanceDynamic;
class UAudioComponent;
class APlayerState;

/** What a crew member's Use on a passenger does (stage 12). Seated passengers with no action stand for their seat. */
enum class EPassengerUseAction : uint8
{
	None,
	/** Holding a Gibby Fizz cup: hold Use ServeHoldSeconds. */
	Serve,
	/** A Calm want, or Furious: hold Use CalmHoldSeconds (CalmFuriousHoldSeconds when Furious). */
	Calm,
	/** Stage 13: Engrossed at a telescope or the photo booth after the horn: hold Use RecallHoldSeconds ("Time to go!"). */
	Recall,
	/** Stage 8: holding the ticket punch: hold Use TicketPunchHoldSeconds to punch their ticket (in flight). */
	Punch,
	/** Stage 9: holding the walk-up ticket book on a stowaway: hold Use TicketOfferHoldSeconds to offer a ticket (caught:
	 *  seated, standing or led; once per stowaway). */
	OfferTicket,
	/** Stage 14c: a CheckCrate want, at the seat or at the crate: hold Use FreightReassureHoldSeconds ("Reassure"). */
	Reassure
};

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
	/** Stage 12: Furious, marching to the cockpit doorway ("I want to speak to the captain!"). */
	ToCockpit,
	/** Stage 12: Furious, standing in the cockpit doorway (blocks it; never steps aside). */
	BlockCockpit,
	/** Stage 12: unbuckled for a Stretch want, stretching in the aisle until GoalUntil. */
	Stretching,
	/** Holding a crew member's hand. */
	Follow,
	/** Over a crew member's shoulder. */
	Carried,
	/** In a seat. */
	Seated,
	/** Stands where they are (after a fall in flight, left behind, or put down in flight). */
	StandStill,
	/** A short straight walk out of someone's way (the nudge), then back to GoalBeforeStep. */
	StepAside,
	/** Stage 13: walking to a lounge attraction (AttractionPoint). */
	ToAttraction,
	/** Stage 13: at the attraction (free time, or Engrossed / Stubborn / Lost after the horn). */
	AtAttraction,
	/** Stage 13: in front of a shut door on the way out or back, knocking; then back to GoalBeforeDoor. */
	WaitAtDoor,
	/** Stage 13: asleep (on a bench, or where they were put down outside). Carry only. */
	Asleep,
	/** Stage 8, a stowaway: hidden in the toilet cubicle or the luggage rack (no movement, no AI). */
	StowawayHidden,
	/** Stage 8: found, running from the nearest crew member until GoalUntil. */
	Bolt,
	/** Stage 8: out of breath (or cornered), standing until GoalUntil; a Grab takes its hand. */
	Tired,
	/** Stage 9: a refuser let go in the hold, arms folded, until GoalUntil; then it walks back to the cabin. */
	Sulk,
	/** Stage 14c: walking aft to their crate in the hold (a CheckCrate want ignored or not believed). */
	ToCrate,
	/** Stage 14c: standing by their crate, wringing their hands (the worry tick), until reassured, led or the sign. */
	AtCrate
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
class APassengerCharacter : public ACharacter, public IUseInteractable
{
	GENERATED_BODY()

public:

	APassengerCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void PostInitializeComponents() override;

	// ---- IUseInteractable (stage 12: Serve and Calm; a seated passenger with neither stands for its seat) ----

	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** Any side, replicated state only: what User's Use on this passenger would do now (None = not a Use target; a seated
	 *  one then stands for its seat). */
	EPassengerUseAction GetUseActionFor(const APlayerController* User) const;

	/** Any side: User's pawn holds a Gibby Fizz cup (APaperCup). */
	static bool IsHoldingCup(const APlayerController* User);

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

	// ---- Stage 12: mood, wants, speech (server unless marked) ----

	/** Mood change with a reason for the log; clamps 0-100, updates the band (a band change says a line). R3: a loss
	 *  while seated (NetState.Seat set, belted or not; not a stowaway) is x PaddedSeatMoodLossMultiplier when
	 *  UPG_PaddedSeats is owned. */
	void AddMood(float Delta, const TCHAR* Why);

	/** AddMood without the padded seats (being thrown from the seat, led or carried out of one, falls, debug sets). */
	void AddMoodUncushioned(float Delta, const TCHAR* Why);

	/** Any side: Delta as a seated passenger would take it now (the padded seats on a loss), for logs and tests. */
	float GetCushionedMoodDelta(float Delta) const;

	/** Debug: set the mood outright. */
	void SetMood(float NewMood);

	float GetMood() const { return Mood; }

	/** Opens a want bubble (replaces any open one without a penalty). None closes it silently. */
	void SetWant(EPassengerWant NewWant, const TCHAR* Why);

	/** A line over the head on every machine (and the tone's sound). */
	void Say(const FString& Text, EPassengerSpeechTone Tone = EPassengerSpeechTone::Neutral);

	/** Unbuckled while wanting to stretch (or by the crew's "Unbuckle to stretch"): served, stands and stretches. */
	void OnUnbuckled();

	/** Once per manifest tick (4 Hz): mood ticks, want rolls and timeouts, the call button, the seat belt sign rule, the
	 *  Furious march. bSignLit / bInFlight / bCruise: this machine's view of the cabin, from the manifest. */
	void TickMood(double Now, float DeltaSeconds, bool bSignLit, bool bInFlight, bool bCruise);

	/** Debug: make them Furious now (and march if unbelted). */
	void DebugMakeFurious();

	// ---- Stage 14c: the passenger with freight (server; Docs/MixedRuns_Plan.md, "The passenger with freight") ----

	/** Their crate this run (the cargo manifest entry named by FreightId, still aboard: not lost, delivered or held by the
	 *  ground crew), or null. Any side (the manifests replicate). */
	AActor* FindFreightCrate() const;

	/** Server: opens the CheckCrate want (Why for the log). bIgnoreCooldown: the once-per-flight roll and PaxFret. Refused
	 *  outside flight, Furious, with a Calm want, on a trip to the crate, or in the cooldown. Replaces Drink or Stretch.
	 *  Line: what he says (null: nothing, e.g. the dent line was just said). */
	bool OpenCheckCrateWant(const TCHAR* Why, bool bIgnoreCooldown, const TCHAR* Line = nullptr);

	/** Server: the crate link for this run (roster FreightId at spawn; PaxOwnCrate). */
	void SetFreightId(FName InFreightId);

	/** Server, at the receipt freeze: +FreightIntactDelta ("Splendid!") or mood set to FreightBadReceiptMood. */
	void SettleFreightAtReceipt(bool bIntact);

	/** Server: mood set to a value with a reason (the receipt's Furious). */
	void SetMoodTo(float NewMood, const TCHAR* Why);

	/** Any side: the cockpit point exists and they are heading for or standing in it. */
	bool IsAtCockpit() const { return NetState.bAtCockpit; }

	// ---- Stage 13: shore leave (server, UShoreLeaveComponent; Docs/PassengerExtras_Plan.md section 3) ----

	/** Free to set off for the lounge now: unbelted, inside the ship, seated or standing about, nobody has them. */
	bool CanStartShoreOuting() const;

	/** Sets off for Point (null: out onto the berth), standing up first; Line is said as they go ("Finally!"). */
	void ShoreGoTo(APassengerAttractionPoint* Point, const TCHAR* Line);

	/** Stage 14c (Should): in the Turnaround his crate is still to be signed for (on the receipt to deliver, not frozen). */
	bool IsWaitingForFreightSignature() const;

	/** Stage 14c (Should): instead of the lounge, out to stand by the DELIVERIES pad (beside it, off the crate lane) until
	 *  his crate is signed for; then the lounge. */
	void ShoreWaitForFreight();

	/** Walks back to their own seat by themselves (sits unbelted). */
	void ShoreHeadHome(const TCHAR* Line);

	/** The horn sounded while they were still in the ship: anyone on the way out turns round. */
	void ShoreRecalledInside();

	/** The horn's roll. Target: where they need to be for it (the telescope, the bench, the corridor; null = here). */
	void ShoreApplyRoundUp(EPassengerRoundUp Behaviour, APassengerAttractionPoint* Target);

	/** Once per shore leave tick: attraction mood (bFreeTimeRunning), snoring, the hat. */
	void TickShoreLeave(double Now, float DeltaSeconds, bool bFreeTimeRunning);

	/** Debug: teleported to Point, at the attraction. */
	void ShoreDebugPlaceAt(APassengerAttractionPoint* Point);

	/** Still ashore at departure: the tug fetches them, Furious (the manifest removes them from play after this). */
	void ShoreFetchedByTug();

	// ---- Stage 11: out of the rear door (server; UInFlightEventComponent and UOutsideStateComponent) ----

	/** Let go of everything before going outside: out of the seat, off the shoulder, off the lead, out of the cockpit,
	 *  no reaction, no walking. The people pull's drift (physics-netcode) does the moving from here. */
	void OutsidePrepareEject();

	/** Went out of the rear door: OutsidePrepareEject, mood MoodEjected (-30) and a line. Once per trip outside. */
	void OutsideEjected();

	/** Saw someone go out of the rear door: mood Delta (the blowout's MoodWitnessEjection -5; stage 9's lever and interlock
	 *  MoodWitnessJettison -15). */
	void OutsideWitnessedEjection(float Delta, const TCHAR* Why);

	/** Pulled back in by the crew (the life ring, a reel, a push): mood MoodRescued (+15), a line, back to their own goal. */
	void OutsideRescued();

	/** The tug brought them back: set down at Location in the hold facing FacingYaw, Furious, a line. */
	void OutsideTowedBack(const FVector& Location, float FacingYaw);

	/** Any side (replicated outside state; the server also asks the people pull): outside the ship now. */
	bool IsOutsideShip() const;

	/** Server: the attraction they are at or heading for (null: none). */
	APassengerAttractionPoint* GetAttractionPoint() const { return AttractionPoint.Get(); }

	/** Server: walks back to the seat by themselves when free (came back, recalled, or let go inside after the horn). */
	bool IsShoreHeadingHome() const { return bShoreHeadingHome; }

	/** Any side, replicated state: the speed multiplier for the crew member leading this passenger (stage 13: a Stubborn
	 *  one drags, x StubbornLeadSpeedMultiplier, 0.7). physics-netcode's lead code applies it; 1 otherwise. */
	float GetLeadSpeedMultiplier() const
	{
		return NetState.RoundUpBehaviour == EPassengerRoundUp::Stubborn ? FMath::Clamp(Tuning.StubbornLeadSpeedMultiplier, 0.1f, 1.0f) : 1.0f;
	}

	/** Server: about to go back out for their hat, or on the way (the "All aboard!" check waits for them). */
	bool HasShoreErrandPending() const { return bHatPending || bHatTrip; }

	/** Server: a crate or bag (Cargo) moving at CargoVelocity hit them. A standing passenger is knocked down when it moves
	 *  at least CrateKnockMinSpeedCmS (stage 13 Should; physics-netcode can call this from the crate's own hit too). */
	void OnStruckByCargo(AActor* Cargo, const FVector& CargoVelocity);

	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation,
		FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

	// ---- Stage 8: the ticket check and the stowaway (Docs/PassengerExtras_Plan.md section 5) ----

	/** Server: ticket punched by By (replicated; By's machine shows the pass card, every machine the tick). */
	void SetVerified(APlayerState* By);

	/** Server (UPassengerManifestComponent::SpawnStowaway): this is the stowaway, hidden at HideAt (the floor point of
	 *  the cubicle's StowawaySpot or the rack spot). No movement, no AI; hidden in the cubicle, a suitcase with legs in the
	 *  rack (capsule sized to the case). Marks its outside state as a stowaway (no spacewalk report, no rescue bonus). */
	void InitStowaway(const FPassengerRosterEntry& InLook, const FPassengerRunTuning& InTuning, EStowawaySpot Spot, const FTransform& HideAt);

	/** Server: found: out at At (a floor point, facing its yaw), and it runs after RunDelaySeconds (the burst / stand-up
	 *  beat) for StowawayFirstBoltSeconds. Line is said as it goes. StepOutDir (not zero): its run starts with a straight
	 *  step along it (out of the rack, into the aisle) before the flee pathing. */
	void StowawayReveal(const FTransform& At, float RunDelaySeconds, const TCHAR* Line, const FVector& StepOutDir = FVector::ZeroVector);

	/** Debug (server): tired now (catchable). */
	void StowawayDebugTire();

	/** Any side: a stowaway still hidden. */
	bool IsStowawayHidden() const { return NetState.bStowaway && NetState.StowawayState == EStowawayState::Hidden; }

	// ---- Stage 9: the walk-up ticket offer (Docs/PassengerExtras_Plan.md section 6; UPassengerManifestComponent rolls) ----

	/** Any side: a caught stowaway (seated by the crew once, or led or carried now), so the ticket book's offer can be made. */
	bool IsStowawayCaughtForOffer() const;

	/** Server: the offer was made: the thinking beat (it pats its pockets; replicated Thinking). Caught once is caught. */
	void StowawayOfferStarted();

	/** Server: the roll said no: arms folded, "I'll take my chances." (replicated Refused; the book refuses a second try). */
	void StowawayOfferRefused();

	/** Server: the beat ended with it gone (outside, removed): no offer was made after all (None again). */
	void StowawayOfferLapsed();

	/** Server: the roll said yes: an ordinary passenger from now on (no longer a stowaway, mood StartMood, its ticket
	 *  verified by SoldBy). Seated: it stays in its seat (the manifest buckles it). Standing: it walks to a seat (its own,
	 *  else the nearest free one) and buckles itself when it sits. Led: it stays in hand and buckles itself when sat. */
	void BecomeWalkUpPassenger(float StartMood, APlayerState* SoldBy);

	/** Every machine (UOutsideStateComponent, stage 9 brief section 6): while the bubble helmet is on, the hat rides on
	 *  its HatTop socket (Bubble); null puts it back on the head. Nothing happens until the bubble has the socket. */
	void SetHatOnBubble(UStaticMeshComponent* Bubble);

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

	// ---- Stage 12: over-head mood, want and speech (every machine, also in Shipping: gameplay, not debug) ----

	/** Hold Use this long on a passenger to serve a held cup (s). PLACEHOLDER (game-designer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Service", meta = (ClampMin = "0", Units = "Seconds"))
	float ServeHoldSeconds = 0.5f;

	/** Hold Use this long to calm a passenger with a Calm want (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Service", meta = (ClampMin = "0", Units = "Seconds"))
	float CalmHoldSeconds = 2.0f;

	/** Hold Use this long to calm a Furious passenger (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Service", meta = (ClampMin = "0", Units = "Seconds"))
	float CalmFuriousHoldSeconds = 3.0f;

	/** Stage 13: hold Use this long on an Engrossed passenger to get them going ("Time to go!", s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Service", meta = (ClampMin = "0", Units = "Seconds"))
	float RecallHoldSeconds = 1.0f;

	/** Stage 13: knocking on a shut door (every machine). Empty: /Game/Audio/SFX/SFX_CockpitDoorKnock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> KnockSound;

	/** Stage 13: snoring on a bench (every machine). Empty: /Game/Audio/SFX/SFX_PaxSnore if it exists, else silent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> SnoreSound;

	/** Stage 13: the asleep sticker, shown where the want bubble sits (with IconBaseMaterial). Empty:
	 *  /Game/Art/FirstPlayable/Textures/Icons/T_Pax_Asleep_Zzz if it exists, else "ZZZ" as text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	TObjectPtr<UTexture2D> AsleepIconTexture;

	/** A speech line stays over the head this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Speech", meta = (ClampMin = "0.5", Units = "Seconds"))
	float SpeechSeconds = 3.5f;

	/** Played with a grumbling line (every machine). Empty = ComplainSound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> GrumbleSound;

	/** Played with a happy line ("Ahh, Gibby Fizz!"; every machine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> AhhSound;

	/** Played when a cup is served (every machine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> ServeSound;

	/**
	 *  Face icons: a sprite material (unlit, translucent or masked) with a texture parameter IconTextureParameter, plus one
	 *  texture per band (T_Mood_*) and per want (T_Want_*). Or set a ready material per band / want in the *Materials
	 *  maps (wins over the texture). Without either, the band name and want show as coloured text.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	TObjectPtr<UMaterialInterface> IconBaseMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	FName IconTextureParameter = TEXT("Icon");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	TMap<EPassengerMoodBand, TObjectPtr<UTexture2D>> MoodIconTextures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	TMap<EPassengerWant, TObjectPtr<UTexture2D>> WantIconTextures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	TMap<EPassengerMoodBand, TObjectPtr<UMaterialInterface>> MoodIconMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	TMap<EPassengerWant, TObjectPtr<UMaterialInterface>> WantIconMaterials;

	/** World size of the face icon and the want bubble (cm; the art brief: 35 and 40). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons", meta = (ClampMin = "1"))
	float MoodIconSizeCm = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons", meta = (ClampMin = "1"))
	float WantIconSizeCm = 40.0f;

	/** Face icon (centred ~45 cm over the head top; the want bubble beside it). Shown only when an icon is set. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UMaterialBillboardComponent> MoodIcon;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UMaterialBillboardComponent> WantIcon;

	/** Fallback text over the head: band name in the band colour, and "WANTS A DRINK" (when no icons are set). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UTextRenderComponent> MoodText;

	/** The speech line over the head. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UTextRenderComponent> SpeechText;

	// ---- Stage 8 (every machine) ----

	/** The verified tick (T_Pax_Verified, 16 cm) at the mood face's lower left (the reader's left). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UMaterialBillboardComponent> VerifiedIcon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	TObjectPtr<UTexture2D> VerifiedIconTexture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons", meta = (ClampMin = "1"))
	float VerifiedIconSizeCm = 16.0f;

	/** The tick's offset from the face: to the reader's left and down (cm; the brief: 22 and 10). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Mood Icons")
	FVector2D VerifiedIconOffsetCm = FVector2D(22.0f, 10.0f);

	/** The stowaway hidden in the rack: the suitcase with legs (SM_Stowaway_Case; SM_Bag_Suitcase until it is imported). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UStaticMeshComponent> StowawayCase;

	/** Stage 8: the stowaway's hat pulled low (brim to the top of the shades), HatMesh's whole transform relative to the
	 *  head bone, in place of the passenger default (loc 12, -1.3, -0.3; rot P -4.2, Y 76.7, R -91). Measured by
	 *  pipeline-artist on the mannequin with SM_Pax_Hat_SnapBrim. On the character, not in FPassengerRunTuning next to
	 *  StowawayLook: the run tuning lives on the server, and every machine poses the hat. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Passenger|Stowaway")
	FTransform StowawayHatTransform = FTransform(FRotator(-4.07f, 82.71f, -91.43f), FVector(10.74f, 2.07f, -0.48f));

	/** Stage 8 (Should): the boarding pass held out to the punch, on the body's PassHand socket (hand_r until it is
	 *  added); SM_Pax_BoardingPass, then _Punched once verified. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passenger")
	TObjectPtr<UStaticMeshComponent> PassProp;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Passenger|Art")
	TSoftObjectPtr<UStaticMesh> PassMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Passenger|Art")
	TSoftObjectPtr<UStaticMesh> PassPunchedMesh;

	/** The stowaway's sounds: panting while tired, scampering while running (loops; every machine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> PantSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger|Sound")
	TObjectPtr<class USoundBase> ScamperSound;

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

	/** Every machine: icons / text over the head from the replicated mood, want and speech. */
	void UpdateMoodDisplay();
	void PlaySpeechSound(EPassengerSpeechTone Tone);
	UMaterialInterface* ResolveIconMaterial(bool bWant, uint8 Key);

	/** Server: helpers of TickMood. */
	void TickWants(double Now, bool bSignLit, bool bInFlight, bool bCruise);
	/** Stage 14c: the roll, the slide check, the ignore count and lamp, the worry tick. */
	void TickFreight(double Now, float DeltaSeconds, bool bSignLit, bool bInFlight, bool bCruise);
	/** Stage 14c: up out of the seat and off to the crate. */
	void StartFretWalk(const TCHAR* Why);
	/** Stage 14c: the trip is over (sat down, led, carried, sent back): the open CheckCrate want closes quietly. */
	void EndFretTrip(const TCHAR* Why);
	void ThinkToCrate(double Now);
	void ThinkAtCrate(double Now);
	void Reassure(APlayerController* By);
	/** The call button's ding-ding-ding: everyone seated near the lamp loses MoodCallButtonNeighbour. */
	void DingCallButtonNeighbours(double Now);
	void TickFurious(double Now, bool bSignLit, bool bInFlight);
	void ClearWant(bool bIgnored);
	void SetCallLamp(bool bOn);
	void ServeDrink(APlayerController* By);
	void Calm(APlayerController* By);
	void StartStretching();
	void ThinkCockpit(double Now);

	/** Server: no longer marching on / blocking the cockpit (starts the Furious cooldown). The goal is the caller's. */
	void LeaveCockpit();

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

	/** Server, stage 13: shore leave goals and helpers. */
	void ThinkToAttraction(double Now);
	void ThinkAtAttraction(double Now);
	void ThinkWaitAtDoor(double Now);
	void ThinkAsleep(double Now);
	/** Walking out or back through the ship: a shut door ahead (wait and knock) or someone in the doorway (let them
	 *  through). True if this Think is spent on it. */
	bool ThinkShoreDoors(double Now);
	/** Where a walk with ForGoal is going (the attraction spot or the seat's stand point); false if it is not a shore walk. */
	bool GetShoreWalkTarget(EPassengerGoal ForGoal, FVector& OutTarget) const;
	/** ResumeOwnGoal's shore leave branch (true = it set the goal). */
	bool ResumeShoreGoal(bool bComplain);
	/** The shore state from the goal and where they are (replicated when it changes). */
	void RefreshShoreState();
	void SetAttraction(APassengerAttractionPoint* Point);
	void FallAsleepHere();
	void WakeUp(const TCHAR* Line);
	void ShoreRecall(APlayerController* By);
	void StartHatTrip();
	/** Server: StartFollow / StartCarry after the horn (the crew has them: no hat trip, a let-go inside walks home). */
	void NoteShoreHandled();
	bool IsShoreLeaveRunning() const;
	bool HasHornSounded() const;

	/** Every machine: the leader and the led passenger never block each other (from the replicated LedBy). */
	void UpdateLeaderCollisionIgnore();
	/** Every machine: while the replicated bSlipPastCrew holds, the stowaway and every crew pawn ignore each other. */
	void UpdateSlipPastCollision();
	/** Every machine: the slip-past collision ignore is wanted now (the flag, and loose: not hidden, led, carried or removed). */
	bool WantsSlipPastCollision() const;
	/** Server: the reveal's slip-past run is on (the flag set and the reveal's second wind not over). */
	bool IsSlipPastRunning() const;
	/** Server: its capsule overlaps a crew member's (the slip-past ignore must hold until it is clear). */
	bool OverlapsCrewCapsule() const;
	/** Server: ends the slip past once the reveal's second wind is over (or it stops running) and it overlaps nobody. */
	void ThinkSlipPast(double Now);

	// ---- Stage 8, server: the stowaway's run ----
	void ThinkBolt(double Now);
	void ThinkTired(double Now);
	void StowawayStartBolt(float Seconds, const TCHAR* Line);
	void StowawayStartTired(const TCHAR* Line);
	/** The stowaway's own goal (ResumeOwnGoal's branch): seated stays seated, hidden stays hidden, anything else tires. */
	void ResumeStowawayGoal();
	/** A NavMesh point inside the ship away from the crew (never the cockpit side, never across a sealed inner door; not
	 *  across the open one unless bAllowOtherRoom). */
	bool PickFleeTarget(FVector& OutTarget, const TArray<APawn*>& Crew, bool bAllowOtherRoom, FString* OutWhyNot = nullptr,
		bool* bOutBoxedIn = nullptr) const;
	/** Boxed in: duck if a duck spot passes, else cower (stand facing the nearest crew member, the waiting state). */
	void DuckOrCower(double Now, const TArray<APawn*>& Crew, const TCHAR* Why);
	void FaceNearestCrew(const TArray<APawn*>& Crew);
	/** In a seat gap off the aisle with a crew member in the aisle at its mouth: no way out (counts as cornered). */
	bool IsTrappedInSeatRow(const TArray<APawn*>& Crew) const;
	/** Stalled: the next way out not yet tried from this spot (a step to the aisle, a path to it, the aisle fore and
	 *  aft, a flee target, a step clear of the crew). */
	void UnstickBolt(double Now, const TArray<APawn*>& Crew, float NearestCrew);
	/** A new stuck spot (or the crew moved): every rung of the unstick ladder is open again. */
	void ResetStallLadder();
	/** After a reversal: a NavMesh point in its own room off the aisle, farthest from the crew, outside the flush radius. */
	bool PickDuckSpot(FVector& OutSpot, const TArray<APawn*>& Crew) const;
	/** The NavMesh point under it (searched in a box round it). */
	bool GetBoltNavOrigin(FVector& OutOrigin) const;
	/** How far a straight step along Dir (up to Length) is clear of pawns. */
	float GetClearStepLength(const FVector& Dir, float Length) const;
	/** Bolting: the capsule's moves ignore loose bags near it (it shoves through them); cleared when it tires. */
	void IgnoreBagsWhileBolting();
	void ClearBoltBagIgnores();
	/** A fresh run: no target, no duck, no stall history. */
	void ResetBoltPlan(double StartTime);
	/** Caught stowaway: its seat (AssignedSeat) if free, else any free seat becomes its seat. False: none free. */
	bool ReclaimStowawaySeat();
	/** 2D distance from the aisle line (through the inner door's centre along the airlock's X); 0 without an airlock. */
	float GetOffAisleCm(const FVector& Point) const;
	/** The aisle line's point level with Point, projected to the NavMesh. */
	bool GetAislePointNear(const FVector& Point, FVector& OutAislePoint) const;
	void GetSeatSpots(TArray<FVector>& OutSpots) const;
	/** A window-side gap inside the seat rows (never a flee or duck target). */
	bool IsWindowSeatGap(const FVector& Point, const TArray<FVector>& SeatSpots, float OffAisleLimitCm) const;
	/** Within PaxDuckDoorClearCm of the inner door, the cockpit door or a toilet cubicle's door. */
	bool IsNearShipDoor(const FVector& Point) const;
	/** A crew member within StowawayCornerRadiusCm and another one ahead on the far side; or pinched: two crew members in
	 *  its room within StowawayPinchRadiusCm on opposite sides of it. */
	bool IsCornered(const TArray<APawn*>& Crew) const;
	/** A crew member within StowawayFleeBlockedAheadCm, ahead of it toward its committed flee target. */
	bool IsFleeBlocked(const TArray<APawn*>& Crew) const;
	/** Led: 0 = plain follow; else the leader is across the hold/cabin inner door and OutGoal is the line-up point on
	 *  this side (1, pathed) or the straight step through the door's centre (2). */
	uint8 PickLeadDoorWaypoint(const APawn* Leader, FVector& OutGoal) const;
	/** The crew pawns inside the ship. */
	void GetCrewInShip(TArray<APawn*>& OutCrew) const;
	float GetStowawayRunSpeed() const;

	// ---- Stage 8, every machine ----
	/** The stowaway's coat, collar and shades on the body (once, with the look). */
	void ApplyStowawayProps();
	/** The pant / scamper loops from the replicated state. */
	void UpdateStowawayLoops();
	/** Tick: the loop restarted if its wave ended (a wave imported without Looping still keeps going). */
	void KeepStowawayLoopPlaying();

	// ---- Switch-on S2, every machine (Passengers/PassengerShoreSounds.cpp): sounds from the replicated state ----
	/** Arriving at a telescope (SFX_TelescopeCoin at the prop's Eyepiece, then SFX_TelescopeTick looped there while they
	 *  look), a vending machine (SFX_VendingUse at its Button) or the photo booth (SFX_PhotoBooth at its Flash); sitting
	 *  down in a padded seat (SFX_CushionSit, Deluxe Padded Seats fitted). Called from PlayStateSounds. */
	void UpdateShoreSounds();
	/** BeginPlay: a late joiner hears no old arrival or sit-down, but does hear a telescope tick already running. */
	void SeedShoreSounds();
	/** The telescope tick stopped (leaving, removed, EndPlay). */
	void StopTelescopeTick();
	/** Tick: the tick loop restarted if its wave ended. */
	void KeepTelescopeTickPlaying();
	/** The tired stowaway stands panting (the procedural pant pose and its tick). */
	bool IsStowawayPanting() const;
	/** The mesh's pose from the replicated state (reaction, asleep, seated drop, the stowaway's pant). Every machine. */
	void ApplyMeshPose();
	/** The boarding pass in hand from the replicated state. */
	void UpdatePassProp();
	/** Server: the pass goes back in the pocket. */
	void PutPassAway();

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

	// ---- Stage 12, server ----
	float Mood = 70.0f;
	double WantSince = 0.0;
	double NextWantRollTime = -1.0;
	double CallLampSince = -1.0;
	double NextNeighbourPenaltyTime = 0.0;
	float UnbeltedUnderSignSeconds = 0.0f;
	float SmoothFlightSeconds = 0.0f;
	float SmoothFlightGained = 0.0f;
	float DrinkNoWantGained = 0.0f;
	bool bSatInPenaltyDone = false;
	bool bWarnedNoCockpitPoint = false;
	double LastSayTime = -1000.0;
	double NextFuriousMarchTime = 0.0;
	/** Furious march: when it last stopped making progress (-1 = moving); stuck too long, they give up (ThinkStuck). */
	double MarchStuckSince = -1.0;
	TWeakObjectPtr<APassengerSeat> CallLampSeat;

	// ---- Stage 14c, server ----
	/** When the last CheckCrate want closed (the dent and slide triggers' cooldown). */
	double CheckCrateClosedTime = -1000.0;
	/** Seconds the open CheckCrate want went unanswered with the sign off. */
	float FreightIgnoredSeconds = 0.0f;
	/** The once-per-flight roll: rolled, and when (-1 = not picked yet). bFreightRollHitPending: the roll hit but the
	 *  want was refused (a Calm want open): it opens at the next chance instead of rolling again. */
	bool bFreightRolled = false;
	bool bFreightRollHitPending = false;
	double FreightRollTime = -1.0;
	/** The served CheckCrate's +15 was paid this flight (later serves only close the want: no farming). */
	bool bCheckCrateServedPaid = false;
	/** "I can't get near it!" cost its mood this flight (a crate wedged out of reach that keeps sliding: once a flight). */
	bool bFreightGiveUpPaid = false;
	/** The slide check (physics-netcode's rules): next sample time, the rest anchor (bFreightSampleValid false = none
	 *  yet), the crate's secured state and reset count at the last sample, and the quiet time after a shake or draft. */
	double NextFreightSampleTime = 0.0;
	FVector LastFreightSample = FVector::ZeroVector;
	bool bFreightSampleValid = false;
	bool bFreightWasSecured = false;
	uint8 FreightResetCount = 0;
	double FreightQuietUntil = 0.0;
	/** The worry tick on this trip: time banked and mood taken (capped per trip). */
	float FreightWorrySeconds = 0.0f;
	float FreightWorryTaken = 0.0f;

	// ---- Stage 13, server ----
	TWeakObjectPtr<APassengerAttractionPoint> AttractionPoint;
	/** The last attraction they were at or heading for (the hat is left there). */
	TWeakObjectPtr<APassengerAttractionPoint> LastAttractionPoint;
	FVector AttractionSpot = FVector::ZeroVector;
	/** Attractions reached this shore leave (one or two on free time). */
	int32 AttractionsVisited = 0;
	bool bSecondAttractionDecided = false;
	/** Walks back to the seat by themselves (came back, recalled, put down or let go inside after the horn). */
	bool bShoreHeadingHome = false;
	/** Stage 14c: out by the DELIVERIES pad, waiting for his crate to be signed for. */
	bool bWaitingAtFreightPad = false;

	/** Stage 11: OutsideEjected already ran for this trip outside (cleared when they are back in). */
	bool bOutsideEjectedThisTrip = false;
	/** Led, carried or recalled by the crew after the horn: no "I forgot my hat". */
	bool bShoreHandled = false;
	bool bHatRolled = false;
	bool bHatPending = false;
	bool bHatTrip = false;
	double HatLeaveTime = 0.0;
	/** Shore mood gained this shore leave (capped) and the time banked toward the next gain. */
	float ShoreMoodGained = 0.0f;
	float ShoreMoodSeconds = 0.0f;
	// Waiting at a shut door
	EPassengerGoal GoalBeforeDoor = EPassengerGoal::StandStill;
	FVector DoorWaitSpot = FVector::ZeroVector;
	bool bDoorWaitGoingOut = true;
	bool bAtDoorWaitSpot = false;
	double NextDoorCheckTime = 0.0;
	double NextKnockTime = 0.0;
	double DoorWaitPenaltySince = -1.0;
	double DoorYieldUntil = 0.0;
	double NextSnoreTime = 0.0;
	double LastCargoKnockTime = -1000.0;

	// ---- Stage 9, server ----
	/** A walk-up buyer buckles itself the next time it sits. */
	bool bBuckleOnSit = false;
	/** This let-go's sulk is over (reset when it is taken by the hand or picked up again). */
	bool bSulkSpent = false;

	// ---- Stage 8, server ----
	FTimerHandle PassAwayTimer;
	double BoltStartTime = 0.0;
	double NextFleePlanTime = 0.0;
	bool bStowawayMoodSet = false;
	/** The flee target it is committed to until FleeCommitUntil (re-planned sooner only when blocked or there). */
	FVector FleeTarget = FVector::ZeroVector;
	bool bHasFleeTarget = false;
	double FleeCommitUntil = 0.0;
	/** Rack reveal: first a straight step out of the rack along this (not zero), then normal flee pathing. */
	FVector BoltStepOutDir = FVector::ZeroVector;
	double LastFleePlanTime = -1000.0;
	/** The run's direction at the last plan (a new one pointing back is a reversal); zero = none yet. */
	FVector LastRunDir = FVector::ZeroVector;
	/** Ducking off the aisle after a reversal, at DuckSpot, until the crew come within StowawayDuckFlushRadiusCm. */
	bool bDucking = false;
	FVector DuckSpot = FVector::ZeroVector;
	/** The room it was in at the last think (hold or cabin) and when it last crossed the inner door. */
	bool bBoltRoomKnown = false;
	bool bBoltInHold = false;
	double LastDoorCrossTime = -1000.0;
	/** Second wind: until then cornering and the pinch cannot tire it. */
	double SecondWindUntil = 0.0;
	/** The reveal's second wind only (round 7): until then it slips past the crew (NetState.bSlipPastCrew). */
	double SlipPastUntil = 0.0;
	/** It said "Pardon me! Coming through!" on this slip past; not before SlipBarkNotBefore (the reveal line is read first). */
	bool bSlipPastBarked = false;
	double SlipBarkNotBefore = 0.0;
	/** Headway: where it was and when (the stall guard and the step-out's cut-off). */
	FVector BoltProgressAnchor = FVector::ZeroVector;
	double BoltProgressTime = 0.0;
	/** Stalls in a row at about the same spot (the second one paths to the aisle). */
	int32 BoltStallStreak = 0;
	FVector LastBoltStallLocation = FVector(BIG_NUMBER);
	/** Goals already tried from the current stuck spot (never re-issued); the flee and step-clear rungs, once each. */
	TArray<FVector> TriedStallGoals;
	bool bStallFleeTried = false;
	bool bStallStepClearTried = false;
	/** The ladder ran out: it waits until a crew member moves from where they were (StallWaitCrewSpots). */
	bool bStallWaiting = false;
	TArray<FVector> StallWaitCrewSpots;
	/** Recent stalls (time, where) and reversals (times), for the rolling windows. */
	TArray<TPair<double, FVector>> RecentStalls;
	TArray<double> ReversalTimes;
	/** When the current bolt runs out (a knock-down mid-run resumes it until then). */
	double BoltEndTime = 0.0;
	/** "No flee target" logged once per failing spell. */
	bool bFleePlanFailing = false;
	/** Loose bags its capsule ignores while it bolts. */
	TArray<TWeakObjectPtr<AActor>> BoltIgnoredBags;
	/** Led with the leader on the other side of the hold/cabin doorway: 0 = plain follow, 1 = walking to the line-up point
	 *  on its own side of the inner door, 2 = stepping straight through the door's centre. */
	uint8 LeadDoorPhase = 0;

	// ---- Stage 8, every machine ----
	/** The pass card was started for this verification (seeded at BeginPlay: a late joiner sees no old card). */
	bool bShownVerified = false;
	bool bStowawayPropsApplied = false;
	bool bStowawayCaseShape = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StowawayLoopAudio;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> StowawayLoopSound;

	// ---- Switch-on S2, every machine ----
	/** The attraction whose arrival sound this machine played (None = not at one). */
	EPassengerAttractionType ShownSoundAttraction = EPassengerAttractionType::None;
	/** The seat whose sit-down sound this machine played. */
	TWeakObjectPtr<APassengerSeat> ShownSoundSeat;
	/** Inside SeedShoreSounds: loops start, one-shots stay quiet. */
	bool bShoreSoundsSeeding = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TelescopeTickAudio;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VerifiedIconInstance;

	/** Locked Use action per crew member while they hold Use on this passenger. */
	TMap<TWeakObjectPtr<const APlayerController>, EPassengerUseAction> LockedUseActions;
	TMap<TWeakObjectPtr<const APlayerController>, float> LockedCalmSeconds;

	/** Icon sprites built from IconBaseMaterial + a texture (one each, the texture swapped on change). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MoodIconInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WantIconInstance;

	// ---- Stage 12, every machine ----
	uint8 ShownSpeechCount = 0;
	double SpeechShownUntil = -1.0;
	EPassengerMoodBand ShownIconBand = EPassengerMoodBand::Fine;
	EPassengerWant ShownIconWant = EPassengerWant::None;
	bool bShownIconAsleep = false;

	// ---- Stage 9, every machine: the offer beats (Docs/Art/Brief_Stage9_Lever.md section 5; procedural) ----
	/** The offer state last shown and when its beat started (local clock). */
	EStowawayOffer ShownOffer = EStowawayOffer::None;
	double OfferBeatStartTime = -1.0;
	int32 ShownThinkingDots = 0;
	/** The hat's pose before a lift or the bubble (relative to its parent). */
	FTransform HatRestTransform = FTransform::Identity;
	bool bHatRestCaptured = false;
	bool bHatOnBubble = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> ThinkingIconTextures;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CashWadProp;
	UPROPERTY(Transient)
	TObjectPtr<class USoundBase> WalkUpFareSound;
	UPROPERTY(Transient)
	TObjectPtr<class USoundBase> PocketPatSound;
	/** The beats from the replicated offer state: sounds and the start time (RefreshBody). */
	void UpdateOfferBeats();
	/** Tick: an offer beat is still moving the body, the hat or the props. */
	bool IsOfferBeatAnimating() const;
	/** Tick: the hat lift and the cash wad of a buy. */
	void TickOfferProps();
	double GetOfferBeatElapsed() const;

	/** Every machine (stage 11 art Review 3 item 4): outside the ship or the tug is coming: the HUD's float pill is the one
	 *  label, so the seat tag, the mood face, the want bubble and the mood text hide. Read each tick from the outside state. */
	bool bLabelsHiddenOutside = false;
	bool bIconsApplied = false;
	FString ShownMoodText;
	bool bMeshBaseCaptured = false;

	// ---- Every machine ----

	/** The pawn this passenger's capsule currently ignores (its leader). */
	TWeakObjectPtr<APawn> IgnoredLeader;
	/** The crew pawns this stowaway's capsule ignores while it slips past them (round 7). */
	TArray<TWeakObjectPtr<APawn>> SlipIgnoredCrew;

	FVector MeshBaseLocation = FVector::ZeroVector;
	FRotator MeshBaseRotation = FRotator::ZeroRotator;
	bool bLookApplied = false;
	FString ShownLabel;
};
