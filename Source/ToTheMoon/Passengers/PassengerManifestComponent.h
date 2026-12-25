// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Passengers/PassengerTypes.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "PassengerManifestComponent.generated.h"

class APassengerCharacter;
class APassengerSeat;
class APawn;
class APlayerController;
class UMissionDirectorComponent;
class UMissionTemplate;
struct FDeliveryReceiptState;
enum class EOutsideCause : uint8;

DECLARE_MULTICAST_DELEGATE(FOnPassengerManifestChanged);
/** Server: this run's roster has spawned (at MissionStart, or when the gate opens on a run that starts in the Hangar). */
DECLARE_MULTICAST_DELEGATE(FOnPassengerRosterStarted);

/** What a crew member asked to do with a passenger (Grab / Throw on a passenger; ServerPassengerAction). */
enum class EPassengerHandAction : uint8
{
	/** Grab on a passenger: hold their hand (a seated, unbelted one stands up). */
	TakeHand,
	/** Throw on a passenger (or while leading them): over the shoulder. */
	PickUp,
	/** Grab while leading: let go (they sit in a free seat within 150 cm). */
	LetGo,
	/** Grab or Throw while carrying: put down in front (they sit in a free seat within 150 cm). */
	PutDown
};

/**
 *  The passenger manifest (Docs/PassengerRuns_Plan.md, stage 7), on the game state next to the cargo manifest.
 *
 *  Server:
 *   - MissionStart (Passenger or Mixed): destroys last mission's passengers, spawns the template's roster at the
 *     APassengerSpawnPoint queue, rolls dawdle and wrong seat at release. Cargo runs: no passengers.
 *   - Boarding: releases one passenger every ReleaseIntervalSeconds from FirstReleaseSeconds, checks who is aboard at
 *     4 Hz, FINAL CALL for the last FinalCallSeconds (hurry, dawdlers come back, everyone left at the gate released).
 *   - Leaving Boarding by any route (Ready button, timer, MissionJump): freezes the manifest; anyone outside the ship
 *     is left behind ("Left at the gate: P-04 Dr. Ambrose Fitch (rebooked)", Passengers). Bags are the cargo
 *     manifest's (luggage crate types).
 *   - Lift-off (the launch sequence's): doorway passengers stepped in, anyone outside left behind, left-behind
 *     passengers removed for everyone; the fare is fixed for everyone aboard.
 *   - Ship motion (physics-netcode's AShipInteriorVolume::OnShipMotionImpulse, or a synthesized fallback): belted
 *     passengers stay put, seated unbelted ones are thrown at the first strong launch jolt after T+1 s and at the
 *     clunk, standing ones fall (50 % per jolt, once per 3 s), stumble at the brake and fall at the clunk. SEAT BELTS
 *     false at the snapshot: "Passenger thrown from seat: Mrs. Ploom" (Consequences, once per passenger, launch only).
 *   - Hands: take hand, let go, pick up, put down (ServerPassengerAction), with the crew's carry speed.
 *  Every machine: the replicated FPassengerManifestState (HUD line, departure board, PaxStatus).
 */
UCLASS(ClassGroup = (Passengers), meta = (BlueprintSpawnableComponent))
class UPassengerManifestComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UPassengerManifestComponent();

	/** The game state's passenger manifest, or null. Any side. */
	static UPassengerManifestComponent* Get(const UObject* WorldContextObject);

	/** Server (F5 repairs): Delta to every passenger aboard (a fire's smoke); one of them says Bark (if any). Returns how
	 *  many were aboard. */
	int32 ApplyCabinMood(float Delta, const TCHAR* Why, const TCHAR* Bark, EPassengerSpeechTone BarkTone);

	/** Server (launch sequence, Earth launch E4): a late rotate yanked the nose up. MoodRoughRotation to everyone aboard,
	 *  once per mission. No fee. */
	void ServerApplyRoughRotation();

	/** Any side: Passenger is aboard this run (on the manifest, aboard, not left behind, not removed): the same test as
	 *  ApplyCabinMood (F5 foam moods). */
	bool IsPassengerAboard(const APassengerCharacter* Passenger) const;

	const FPassengerManifestState& GetManifest() const { return Manifest; }

	/** Any side: fires when the replicated manifest changes. */
	FOnPassengerManifestChanged OnManifestChanged;

	/** Server: fires once per run when the roster spawns. Anything that needs this run's passengers (the stowaway roll)
	 *  starts from here, not from OnMissionStarted: on a Hangar run the roster waits for the gate. */
	FOnPassengerRosterStarted OnRosterStarted;

	/** Server, tests: how often the roster has spawned since the last MissionStart (1 once it has; never 2). */
	int32 GetRosterStartsThisMission() const { return RosterStartsThisMission; }

	/** Any side: every passenger aboard is seated and belted (true with nobody aboard). SEAT BELTS truth. */
	bool AreAllAboardBelted() const;

	/** Any side: the passenger this crew member leads / carries (replicated state), or null. */
	APassengerCharacter* FindLedBy(const APawn* Crew) const;
	APassengerCharacter* FindCarriedBy(const APawn* Crew) const;

	// ---- Names and lines (any side) ----

	static FString GetStatusName(EPassengerStatus Status);
	static FString GetReactionName(EPassengerReaction Reaction);

	/** Server: a roster passenger's short name ("Fitch") for the run type's template, or empty. */
	static FString FindRosterShortName(const UObject* WorldContextObject, EMissionRunType RunType, FName PassengerId);

	/** Server, stage 14c: the short name of the roster passenger whose FreightId names this crate, or empty. */
	static FString FindFreightOwnerShortName(const UObject* WorldContextObject, EMissionRunType RunType, FName CrateId);

	/** Server, stage 14c (the cargo delivery's receipt freeze): each freight owner aboard gets his crate's verdict
	 *  (Delivered and not damaged: +FreightIntactDelta; anything else: mood set to FreightBadReceiptMood). Once a run. */
	void SettleFreightAtReceipt(const FDeliveryReceiptState& Receipt);

	/**
	 *  The HUD's passenger line (empty on runs without passengers). bOutAmber: closed with someone left behind or
	 *  luggage lost.
	 *  Boarding: "Passengers 2/4 aboard | seated 2 (own seat 1) | belted 1 | At gate: P-04 Fitch | Bags 3/4 in rack"
	 *  Closed: "Passengers (closed) 3/4 aboard | Left behind: P-04 Fitch | Lost luggage: L-04 Trunk"
	 *  In flight: "Cabin: seated 3/3 | belted 2 | standing: P-02 Vandersnoot | tumbles 1"
	 */
	static FString BuildPassengerLine(const UObject* WorldContextObject, bool& bOutAmber);

	// ---- Stage 12: moods and the seat belt sign (any side) ----

	/** "Happy" .. "Furious". */
	static FString GetMoodBandName(EPassengerMoodBand Band);

	/** The ArtStyle mood colour of a band (Happy #2EC4B6, Fine #F4EAD5, Uneasy #FFC93C, Upset #FF7A2F, Furious #E63946). */
	static FLinearColor GetMoodBandColor(EPassengerMoodBand Band);

	/** "Drink" / "Calm" / "Stretch" / "CheckCrate" (empty for None). */
	static FString GetWantName(EPassengerWant Want);

	/** The HUD's mood line (empty with no passengers): "Moods: Ploom Happy 84 | Vandersnoot Upset 31 (wants: Drink)". */
	static FString BuildMoodLine(const UObject* WorldContextObject);

	/** The cabin seat belt sign is lit: a passenger run and Boarding to Launch, or Arrival, or Ticket Check / Cruise /
	 *  In-flight Events with the cockpit switch on. */
	static bool IsSeatBeltSignLit(const UObject* WorldContextObject);

	/** The cockpit switch position (replicated; on at MissionStart). */
	bool IsSignSwitchOn() const { return Manifest.bSignSwitchOn; }

	/** Server: the cockpit seat belt sign switch (ASeatBeltSignSwitch, SeatBeltSign debug). */
	void SetSignSwitch(bool bOn, APlayerController* By);

	// ---- Server ----

	/** A passenger's state changed: rebuild the replicated entries. */
	void NotifyPassengerChanged();

	/** Grab / Throw on a passenger, validated (reach, sight, one-to-one, belted). Replies go to User as [Cabin]. */
	void HandlePassengerAction(APlayerController* User, APassengerCharacter* Passenger, EPassengerHandAction Action);

	/** Lets go of a led passenger (they sit in a free seat within FreeSeatSitRadiusCm if they can). bLostGrip: the
	 *  leader walked off ("Oh! Where did you go?"). */
	void ReleaseLead(APassengerCharacter* Passenger, bool bLostGrip);

	/** Server (stage 17 V2, a crew member blacking out or dying): Crew lets go of the passenger they lead ("Oh! Where did
	 *  you go?") and sets down the one they carry (the usual set-down in front). Returns how many were let go. */
	int32 ServerCrewLetGo(APawn* Crew, const TCHAR* Why);

	/** Stage 13: still ashore at departure: the Gopher Recovery Tug takes them home (whoever had them lets go; Furious;
	 *  removed from play; the entry is marked bFetchedByTug for the payout). UShoreLeaveComponent records the fee. */
	void FetchByTug(APassengerCharacter* Passenger);

	/** Stage 11: the Gopher Recovery Tug towed them back from space (blown out of the rear door, not rescued): the entry
	 *  is marked bTowedFromSpace, so the payout refunds the fare. They stay in play (set down in the hold). Server. */
	void MarkTowedFromSpace(APassengerCharacter* Passenger);

	/** Buckles or unbuckles a seated passenger (the seat's Use). */
	void SetPassengerBelted(APassengerCharacter* Passenger, bool bBelted, APlayerController* By);

	/** Checklist DebugMakeTrue (CheckMakeTrue): every passenger aboard into a seat and belted. Once per frame. */
	void DebugMakeBeltsTrue(TArray<FString>& OutLines);

	/** Pax* debug commands (server). Returns the reply lines. */
	void RunDebugCommand(const FString& Command, const FString& Args, TArray<FString>& OutLines);

	// ---- Stage 8: the ticket check and the stowaway (Docs/PassengerExtras_Plan.md section 5) ----

	/** Server: this run's passenger tuning, template and run type. */
	const FPassengerRunTuning& GetTuning() const { return Tuning; }
	const UMissionTemplate* GetRunTemplate() const { return GetTemplate(); }
	EMissionRunType GetRunType() const { return CurrentRunType; }

	/** Server (UTicketCheckComponent): spawns a stowaway hidden at HideAt (the passenger class, the tuning's StowawayLook
	 *  with the resolved body and hat). It is kept apart from the passengers: no manifest entry, no fare, never on the
	 *  clipboard; the hands (Grab, lead, seat), the ship's jolts and the souls count include it. Null on failure. */
	APassengerCharacter* SpawnStowaway(const FTransform& HideAt, EStowawaySpot Spot, const FPassengerRosterEntry& Look);

	/** Server: this run's stowaway pawns. */
	const TArray<TObjectPtr<APassengerCharacter>>& GetStowawayPawns() const { return Stowaways; }

	/** Server: one of this run's passengers or stowaways. */
	bool IsManagedPerson(const APassengerCharacter* Person) const;

	/** Server: punches Passenger's ticket (By's player state shows the pass card). False if not a passenger here. */
	bool SetPassengerVerified(APassengerCharacter* Passenger, APlayerController* By);

	/** Server: depot security found this stowaway at the clamp (the ticket check records the fee). */
	void MarkStowawayFined(APassengerCharacter* Stowaway);

	/** Server: this stowaway was jettisoned (the lever or the interlock put it out of the ship; its bounty is set). */
	bool IsStowawayJettisoned(const APassengerCharacter* Stowaway) const;

	/** Server: a passenger or stowaway by id ("P-02", "S-01") or name, or null. */
	APassengerCharacter* FindPerson(const FString& IdOrName) const;

	// ---- Stage 9: the walk-up ticket and the Express Disembarkation (Docs/PassengerExtras_Plan.md section 6) ----

	/** Server (the ticket book's completed hold on a caught stowaway): the thinking beat (TicketOfferThinkSeconds), then
	 *  the hidden roll (WalkUpBuyChance; the debug OfferRoll forces the next one). A buy moves it onto the passenger list
	 *  (fare WalkUpFare x ContractPayMultiplier x its mood band, the seller's name on its ticket, buckled in a seat);
	 *  a refusal is final for this stowaway. */
	void ServerStartTicketOffer(APassengerCharacter* Stowaway, APlayerController* By);

	/** Server, debug: the next offer's roll is a buy (true) or a refusal (false), once. */
	void ServerForceNextOfferRoll(bool bBuy) { ForcedOfferRoll = bBuy ? 1 : 0; }

	/** Server (UInFlightEventComponent, when the lever or the interlock puts Person out): a stowaway's bounty (once per
	 *  stowaway id: StowawayBountyRefused after a refusal, StowawayBountyNoOffer if never asked), or a paying passenger's
	 *  refund and pending wrongful jettison penalty (billed when they are back: ServerSettleJettison). */
	void ServerNoteJettisoned(APassengerCharacter* Person, EOutsideCause Cause);

	/** Server (UOutsideStateComponent, a passenger back inside): bills a pending wrongful jettison penalty, the lower
	 *  WrongfulJettisonPenaltyRescued when the crew rescued them, else WrongfulJettisonPenalty (the tug). Returns it (0: none). */
	int32 ServerSettleJettison(APassengerCharacter* Person, bool bRescued);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Native fallback passenger class (no spawn point or template class set). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers")
	TSubclassOf<APassengerCharacter> DefaultPassengerClass;

	/** Put down: the passenger lands this far in front of the carrier (cm), swept so it never goes through a wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passengers", meta = (ClampMin = "0", Units = "Centimeters"))
	float PutDownDistanceCm = 80.0f;

private:

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	UFUNCTION()
	void OnRep_Manifest();

	/** Server (F4c): the asteroid field's mood hooks (UAsteroidFieldComponent::OnFieldMoodEvent): near miss, rock hit,
	 *  "What a ride!". */
	UFUNCTION()
	void HandleFieldMoodEvent(EAsteroidFieldMoodEvent Event, int32 CountThisField);

	/** Server (F4c): a new field woke: the per-field near-miss mood count starts again. */
	UFUNCTION()
	void HandleFieldStateChanged(EAsteroidFieldState NewState);

	/** Server: a crew member who leads or carries a passenger is being destroyed (left the game, died): put down or let
	 *  go from their last spot while they are still valid. */
	UFUNCTION()
	void HandleCrewDestroyed(AActor* DestroyedActor);

	bool HasServerAuthority() const;
	void MarkManifestChanged();
	void ResetForNewMission(EMissionRunType RunType);
	void DestroyPassengers();
	void SpawnRoster();
	/** The roster at the gate, the ship-motion bind and the tick (MissionStart, or the gate opening after the Hangar). */
	void StartRoster();
	void OpenBoarding();
	void CloseBoarding(const TCHAR* Why);
	void DoLiftoff();
	void ServerTick();
	void ReleaseNext();
	void ReleasePassenger(APassengerCharacter* Passenger, bool bForceNoRolls = false);
	void StartFinalCall();
	void RebuildEntries();
	void CheckHandlers();
	void SettleSeatBelts(const TCHAR* Why);
	void TryBindShipMotion();
	void HandleShipMotion(uint8 Kind, const FVector& Direction, float Strength);
	void FallbackMotionTick();
	void ChargeThrownFee(APassengerCharacter* Passenger);
	void LeaveBehind(FPassengerManifestEntry& Entry, const TCHAR* Why);

	/** Server, stage 12: mood ticks, wants and the Furious march for everyone aboard; rough ride; bag losses and dents. */
	void TickMoods();
	void CheckOwnBags();
	/** Stage 14c: the freight owner's crate, the bag rules (dent, forfeit, loss); in flight a dent opens CheckCrate. */
	void CheckOwnFreight();
	void DestroyLooseCups();

	/** Server (F4c): binds the asteroid field's server events (once). */
	void TryBindAsteroidField();

	/** Server (F4c): Delta to every passenger aboard; one of them says Bark (if any). Returns how many were aboard. */
	int32 ApplyFieldMood(float Delta, const TCHAR* Why, const TCHAR* Bark, EPassengerSpeechTone BarkTone);

	/** Server (F4c): a near miss, capped per field. */
	void ApplyFieldNearMissMood(const TCHAR* Why);

	/** Off the shoulder at a clear spot near the carrier (PlaceDown), then into a free seat nearby or back to their goal. */
	void PutDown(APassengerCharacter* Passenger, APawn* Carrier);

	/** Off the shoulder at a clear spot near the carrier (or near where they hang, if the carrier is gone), facing the
	 *  carrier; the carrier's carry mode back to None. */
	void PlaceDown(APassengerCharacter* Passenger, APawn* Carrier);

	/** A capsule-sized spot clear of walls, people and the carrier: in front, then the sides, behind, from a lifted start;
	 *  last resort just clear of the carrier's capsule. Origin: the carrier's centre (or the passenger's). */
	FVector FindPutDownSpot(const APassengerCharacter* Passenger, const FVector& Origin, const FVector& Forward, const APawn* Carrier) const;

	/** The carrier left or lost its controller (or is gone): the same put-down as a normal drop. */
	void DropFromLostCarrier(APassengerCharacter* Passenger, APawn* Carrier);
	void SitNearbyOrResume(APassengerCharacter* Passenger);
	void SetCrewMode(APawn* Crew, uint8 Mode);
	void ReplyToUser(APlayerController* User, const FString& Message) const;
	/** Stage 9: the thinking beat is over: roll, then buy or refuse (or lapse if the stowaway left the ship). */
	void ServerResolveTicketOffer(TWeakObjectPtr<APassengerCharacter> WeakStowaway, TWeakObjectPtr<APlayerController> WeakBy);
	FStowawayManifestEntry* FindStowawayEntry(const APassengerCharacter* Stowaway);
	bool IsCarryingPassengers() const;
	bool IsPassengerInsideShip(const APassengerCharacter* Passenger, bool& bOutKnown) const;
	const UMissionTemplate* GetTemplate() const;
	APassengerCharacter* FindPassenger(const FString& IdOrName) const;

	UPROPERTY(ReplicatedUsing = OnRep_Manifest)
	FPassengerManifestState Manifest;

	// ---- Server only ----

	UPROPERTY(Transient)
	TArray<TObjectPtr<APassengerCharacter>> Passengers;

	/** Stage 8: this run's stowaways (no manifest entries; Manifest.Stowaways mirrors them). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<APassengerCharacter>> Stowaways;

	/** Passengers and stowaways (a copy: the loops below may change the lists). */
	TArray<APassengerCharacter*> GetManagedPeople() const;
	void DestroyStowaways();

	FPassengerRunTuning Tuning;
	EMissionRunType CurrentRunType = EMissionRunType::Cargo;
	int32 NextReleaseIndex = 0;
	double NextReleaseTime = 0.0;
	double BoardingOpenedTime = 0.0;
	double LiftoffTime = -1.0;
	bool bShipMotionBound = false;
	bool bLaunchSeenRunning = false;
	double FallbackNextJoltTime = 0.0;
	bool bFallbackBrakeDone = false;
	bool bFallbackClunkDone = false;
	uint64 LastDebugBeltFrame = 0;

	// ---- Server, stage 12 ----
	double LastMoodTickTime = -1.0;
	bool bRoughRideApplied = false;
	bool bRoughRotationApplied = false;

	/** R2: a passenger run that started into the Hangar: the roster spawns when the gate opens (the spec: nobody queues
	 *  while the crew shops). */
	bool bRosterWaitsForGate = false;
	int32 RosterStartsThisMission = 0;
	/** Earth launch: each standing passenger's last stumble on the ground (GroundStumbleCooldownSeconds). */
	TMap<TWeakObjectPtr<APassengerCharacter>, double> LastGroundStumbleTime;
	/** Per bag or freight crate (cargo ManifestId): dents already charged to the owner's mood, and those whose loss was
	 *  charged. */
	TMap<FName, int32> BagDentsSeen;
	TSet<FName> BagLossSeen;

	// ---- Server, F4c (asteroid field moods) ----
	bool bAsteroidFieldBound = false;
	/** Near-miss moods applied in the current field. */
	int32 FieldNearMissMoods = 0;
	FRandomStream FieldBarkStream;
	FTimerHandle TickTimerHandle;
	FTimerHandle FallbackTimerHandle;

	/** Stage 9: the running thinking beats (cleared at a new mission). */
	TArray<FTimerHandle> OfferTimerHandles;
	/** Stage 9, debug OfferRoll: -1 roll, 0 refuse, 1 buy (the next offer only). */
	int8 ForcedOfferRoll = -1;
};
