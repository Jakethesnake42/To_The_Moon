// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "Physics/PassengerPhysicsTypes.h"
#include "ToTheMoonCharacterMovementComponent.generated.h"

class UGrabberComponent;

/** Saved move with the carry state the client simulated it with. */
class FSavedMove_ToTheMoon : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 CarrySpeedQ = 255;
	bool bCarryNoJump = false;
	uint8 CarryRequestId = 0;
	/** ETTMPassengerCarryMode the move was simulated with. */
	uint8 PassengerMode = 0;
	/** F2 scripted roll: cabin gravity was rotated for this move, by RollQ (angle / 360 x 256). */
	bool bRollActive = false;
	uint8 RollQ = 0;

	virtual void Clear() override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual bool IsImportantMove(const FSavedMovePtr& LastAckedMove) const override;
};

class FNetworkPredictionData_Client_ToTheMoon : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	explicit FNetworkPredictionData_Client_ToTheMoon(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}

	virtual FSavedMovePtr AllocateNewMove() override;
};

/** Client-to-server move data plus the carry state (20 bits per move, 28 during a scripted roll). */
struct FToTheMoonCharacterNetworkMoveData : public FCharacterNetworkMoveData
{
	typedef FCharacterNetworkMoveData Super;

	uint8 CarrySpeedQ = 255;
	bool bCarryNoJump = false;
	uint8 CarryRequestId = 0;
	/** ETTMPassengerCarryMode (2 bits on the wire). */
	uint8 PassengerMode = 0;
	/** F2 scripted roll (1 bit, + 8 bits of angle while active). */
	bool bRollActive = false;
	uint8 RollQ = 0;

	virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType) override;
};

struct FToTheMoonCharacterNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
	FToTheMoonCharacterNetworkMoveDataContainer();

	FToTheMoonCharacterNetworkMoveData CarryMoveData[3];
};

/**
 *  Character movement with prediction-safe carry effects (walk speed multiplier, no jump while hauling something heavy).
 *
 *  The carry state is part of every saved move and of the move data the client sends, so the server simulates each
 *  client move with the same speed and jump rule the client used. The server checks the client's values against what
 *  it allows (UGrabberComponent::ServerResolveClientCarry): slower / no-jump is always accepted, faster or jumping only
 *  within a short grace window after a server-side change or while a client request is still in flight. Anything else
 *  is clamped to the server's value and the normal correction follows.
 *
 *  Who sets the values:
 *  - Locally controlled (client or listen host): pulled from the grabber's effective (predicted) state before each new move.
 *  - Client replays: restored from the saved move (PrepMoveFor).
 *  - Server, remote client's moves: from the move data, after validation (MoveAutonomous).
 *
 *  Gameplay code: do not write MaxWalkSpeed for carry effects; use the grabber (or add another multiplier here the same way).
 *
 *  Passengers (leading by the hand, carrying) are a second, independent source with the same rules: the server sets the
 *  mode (SetPassengerCarryMode), it replicates to the owning client, rides in every move as PassengerMode and is
 *  validated on the server with its own grace window. The speed is (crate carry multiplier) x (passenger multiplier).
 *
 *  This class is also fine for server-driven NPCs (passengers): it then only adds the mass-aware crate shove (instead
 *  of the engine push, which launches a 6 kg bag at 2000+ cm/s) and the crate floor rule.
 *
 *  Ship felt motion (F2, Docs/ShipFlightDamage_Plan.md), player-controlled characters only:
 *  - Drift: inside the ship, on the floor, the cabin's felt push (UShipNavComponent::GetFeltPushWorldCmS2, worked out
 *    on each machine from the replicated nav state) adds a downhill drift to the player's own input acceleration
 *    (ScaleInputAcceleration). The engine saves that acceleration in the move and the server simulates the move with
 *    the client's acceleration, so it is predicted for free: no rubber-banding, and no more than full input can give.
 *  - Scripted full roll (debug NavRoll): the cabin gravity direction (SetGravityDirection) for each move is in the saved
 *    move and the move data (1 + 8 bits); the server accepts the client's angle within ScriptedRollAngleToleranceDeg of
 *    its own (and 1 s of grace at the edges), else uses its own. The camera follows (AToTheMoonCameraManager).
 */
UCLASS()
class TOTHEMOON_API UToTheMoonCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UToTheMoonCharacterMovementComponent(const FObjectInitializer& ObjectInitializer);

	/** Carry speed multiplier quantized to 1/255 (255 = full speed). Quantized so client and server use the identical value. */
	static uint8 QuantizeCarrySpeed(float Multiplier);
	static float DequantizeCarrySpeed(uint8 Quantized) { return static_cast<float>(FMath::Max<uint8>(Quantized, 1)) / 255.f; }

	/** Carry multiplier in use for the move being simulated. */
	float GetCarrySpeedMultiplier() const { return DequantizeCarrySpeed(CarrySpeedQ); }

	/** True when the move being simulated may not jump (CanJumpInternal reads this): a heavy crate or a carried passenger. */
	bool IsCarryJumpBlocked() const { return bCarryNoJump || bPassengerMoveNoJump; }

	virtual float GetMaxSpeed() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	/** F2: the player's input acceleration plus the ship's felt drift (see the class comment). */
	virtual FVector ScaleInputAcceleration(const FVector& InputAcceleration) const override;

	/** F2: the drift velocity (cm/s, world) the felt motion asks of this character now; zero when not applicable. */
	FVector GetFeltDriftVelocity() const;

	// Read and written by the saved move and the network move data (F2 scripted roll)
	bool bRollMoveActive = false;
	uint8 RollMoveQ = 0;

	/** F2 scripted roll: angle <-> 8 bits. The decoded angle is never exactly 180 (the gravity frame is degenerate there). */
	static uint8 QuantizeRollAngle(float Deg);
	static float DequantizeRollAngle(uint8 Quantized) { return (static_cast<float>(Quantized) + 0.5f) * (360.f / 256.f); }

	/** Any side: set the gravity direction (and the rotation rules) for the move values bRollMoveActive / RollMoveQ.
	 *  Called per move (new local moves, the server's copy of a client move, replays via the saved move). */
	void ApplyRollMoveGravity();

	/** Server: a client's scripted roll angle is accepted within this many degrees of the server's own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Ship|Network", meta=(ClampMin="1", ClampMax="90"))
	float ScriptedRollAngleToleranceDeg = 30.f;

	/** Server: around the start and end of a scripted roll a client's moves may disagree about whether it runs (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Ship|Network", meta=(ClampMin="0"))
	float ScriptedRollGraceSeconds = 1.f;

	/** Yaw turn rate while the scripted roll turns the character with its gravity (deg/s; the view drives the yaw). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Ship", meta=(ClampMin="90"))
	float ScriptedRollYawRateDegS = 1440.f;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Read and written by the saved move and the network move data
	uint8 CarrySpeedQ = 255;
	bool bCarryNoJump = false;
	/** Client's latest grab request id (lets the server tell "request still in flight" from "cheating"). */
	uint8 CarryRequestId = 0;
	/** ETTMPassengerCarryMode of the move being simulated, and its (validated) jump block. */
	uint8 PassengerMoveMode = 0;
	bool bPassengerMoveNoJump = false;

	// ---- Passengers (Docs/PassengerRuns_Plan.md, Decision 3; physics-netcode API for Passengers/) ----

	/** Server (any crew character, listen host included): this crew member now leads (Leading, x0.85 speed) or carries
	 *  (Carrying, x0.5 speed and no jump) a passenger, or neither (None). Prediction-safe: the mode goes into every
	 *  saved move and the move data, never into MaxWalkSpeed. Replicated to the owning client; for PassengerCarryGraceSeconds
	 *  the server still accepts the client's moves made with the previous mode (no correction on a server-side change).
	 *  Owning client: may also be called to predict a change; only a slower mode takes effect before the server
	 *  confirms (a faster one waits for the server, so it never causes a correction). Ignored on simulated proxies. */
	void SetPassengerCarryMode(ETTMPassengerCarryMode Mode);

	/** The server's mode for this crew member (on the owning client: the replicated value). */
	ETTMPassengerCarryMode GetPassengerCarryMode() const { return ReplicatedPassengerCarryMode; }

	/** Speed multiplier for a passenger carry mode (PassengerLeadingSpeedMultiplier / PassengerCarryingSpeedMultiplier). */
	float GetPassengerSpeedMultiplier(ETTMPassengerCarryMode Mode) const;

	/** Walk speed while leading a passenger by the hand (x base speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Passengers", meta=(ClampMin="0.05", ClampMax="1"))
	float PassengerLeadingSpeedMultiplier = 0.85f;

	/** Walk speed while carrying a passenger over the shoulder (x base speed). Jumping is blocked too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Passengers", meta=(ClampMin="0.05", ClampMax="1"))
	float PassengerCarryingSpeedMultiplier = 0.5f;

	/** Server: after SetPassengerCarryMode, a client's moves may still use the previous mode for this long (s) without a
	 *  correction (they were made before the client heard of the change). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Passengers|Network", meta=(ClampMin="0.1"))
	float PassengerCarryGraceSeconds = 1.0f;

	/** Owning client: a predicted mode (SetPassengerCarryMode called on the client) is dropped after this long (s) if the
	 *  server has not replicated a change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Passengers|Network", meta=(ClampMin="0.2"))
	float PassengerPredictionTimeoutSeconds = 1.5f;

	/** Server: touching (or within PhysicsContactProbeMarginCm of) a non-player character, such as a passenger, a
	 *  client's position is accepted up to this far (cm) from the server's, like the crate trust above (same budget, same
	 *  wall sweep). A passenger is a server-moved simulated proxy on the client, shown a ping or more late, so bumping a
	 *  walking or side-stepping passenger otherwise corrects the crew member by (passenger speed x lag), 20-45 cm at
	 *  100 ms. Never adopts a spot that sinks more than NpcTrustMaxOverlapCm into a passenger's real capsule. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Passengers|Network", meta=(ClampMin="0"))
	float NpcContactClientTrustCm = 60.f;

	/** Server: the NPC trust above refuses a client spot that overlaps a non-player character's capsule by more than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Passengers|Network", meta=(ClampMin="0"))
	float NpcTrustMaxOverlapCm = 10.f;

	// ---- Crates (edit on BP_FirstPersonCharacter > Character Movement) ----

	/** Walking into a loose crate shoves it: it is set sliding away at (your speed into it) x
	 *  min(CrateShoveStrengthKg / crate mass, CrateShoveMaxSpeedFactor). Light crates scoot ahead of you, the heavy one
	 *  creeps and slows you right down. Replaces the engine's push force for crates. 0 = walking never moves crates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates", meta=(ClampMin="0"))
	float CrateShoveStrengthKg = 25.f;

	/** Cap on the shove speed as a fraction of your speed into the crate (keeps you pushing, not punting). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates", meta=(ClampMin="0", ClampMax="1"))
	float CrateShoveMaxSpeedFactor = 0.9f;

	/** Owning client: while you push a crate, and for the round-trip time plus this long (s) after the last contact, its
	 *  copy ignores the server's (older) position unless the two disagree by more than the allowance below. Then the next
	 *  server update is taken as usual. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float CrateShovePredictionSeconds = 0.25f;

	/** Owning client: the shoved copy may be this far (cm) from the server's crate, on top of the lead expected from the
	 *  ping (crate speed x round trip), before the server's position is taken anyway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float CrateShovePredictionMaxErrorCm = 100.f;

	/** Server: around simulating physics bodies (touching or standing on one within PhysicsContactTrustSeconds, or one
	 *  within PhysicsContactProbeMarginCm) a client's position is accepted up to this far from the server's (cm) and the
	 *  server adopts it, instead of correcting the client, if the straight path there is clear of walls. The client and
	 *  server copies of a moving crate never match exactly, so without this every crate contact snaps the client.
	 *  0 = always correct. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float PhysicsContactClientTrustCm = 100.f;

	/** Server: the total distance adopted this way refills at this rate (cm/s), up to PhysicsContactClientTrustCm. Caps
	 *  how much faster than allowed a client could move by leaning on crates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float PhysicsContactTrustCmPerSecond = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float PhysicsContactTrustSeconds = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float PhysicsContactProbeMarginCm = 25.f;

	/** Server: the trust above only covers height differences up to this (cm). A client up on a crate (or down beside
	 *  one) where the server's character is not is corrected, never adopted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float PhysicsContactTrustMaxVerticalCm = 30.f;

	/** Server: after the server teleports this (remote) player (TeleportTo, the ground crew shuttle, a debug or gameplay
	 *  SetActorLocation), the trust above is off until the client is back in sync (a move within the normal error
	 *  tolerance) or this many seconds pass. Moves sent before the client heard of the teleport carry its old position;
	 *  trusting them undid up to PhysicsContactClientTrustCm of the teleport. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="0"))
	float TeleportTrustBlockMaxSeconds = 2.f;

	/** Server: the remote player's character moved by more than this (cm) between its own moves = a server teleport. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates|Network", meta=(ClampMin="1"))
	float ServerTeleportDetectCm = 30.f;

	/** A crate surface is a floor only when it is this flat (gravity-space normal Z; 0.9 is about 25 degrees). A crate
	 *  tipped or jammed at an angle is never a ramp to walk up. You can still jump onto a crate's flat top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crates", meta=(ClampMin="0", ClampMax="1"))
	float CrateWalkableFloorZ = 0.9f;

	/** Walkable as usual, except crate surfaces steeper than CrateWalkableFloorZ (crates also refuse step-up). */
	virtual bool IsWalkable(const FHitResult& Hit) const override;

	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: a TeleportTo of a remote player blocks the trust until the client is back in sync. */
	virtual void OnTeleported() override;

	/** Server: notes teleports that happened between the client's moves (see ServerTeleportDetectCm). */
	virtual void ServerMove_PerformMovement(const FCharacterNetworkMoveData& MoveData) override;

protected:
	/** Owning client: no standing weight on crate copies (the server's character presses the real crate; see
	 *  UpdateClientCrateStandIgnores). Everyone else: engine default. */
	virtual void ApplyDownwardForce(float DeltaSeconds) override;

	/** Server, passengers only: walking -> falling (stood up on a seat cushion, walked onto a bag) starts the passenger
	 *  landing watch if it is not on passenger floor (UPassengerPhysics::EnsureOnPassengerFloor). A safety net for every
	 *  way a passenger can end up on a seat or other not-floor; IsWalkable refuses those, so it would otherwise stay
	 *  falling there at zero speed forever. */
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;

	virtual void ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds) override;
	virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;

	/** Notes contact with simulating bodies (server trust window), then the engine's impact handling. */
	virtual void HandleImpact(const FHitResult& Hit, float TimeSlice = 0.f, const FVector& MoveDelta = FVector::ZeroVector) override;

	/** Crates (anything with a UGrabbableComponent): the shove above. Other physics bodies: engine default. */
	virtual void ApplyImpactPhysicsForces(const FHitResult& Impact, const FVector& ImpactAcceleration, const FVector& ImpactVelocity) override;

	/** Server: a position error near physics bodies within PhysicsContactClientTrustCm is not an error (see above). */
	virtual bool ServerExceedsAllowablePositionError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;

	/** Server: adopt the client's position (teleporting the capsule, so its physics body does not ram crates) when the
	 *  error check above trusted it. */
	virtual bool ServerShouldUseAuthoritativePosition(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;

private:
	UGrabberComponent* GetGrabber() const;

	/** Server's passenger carry mode for this crew member (owning client: replicated). */
	UPROPERTY(ReplicatedUsing=OnRep_PassengerCarryMode)
	ETTMPassengerCarryMode ReplicatedPassengerCarryMode = ETTMPassengerCarryMode::None;

	UFUNCTION()
	void OnRep_PassengerCarryMode();

	/** Owning client: mode predicted by a client-side SetPassengerCarryMode (see there). */
	ETTMPassengerCarryMode PredictedPassengerCarryMode = ETTMPassengerCarryMode::None;
	bool bHasPassengerPrediction = false;
	double PassengerPredictionDeadline = 0.0;

	/** Mode a new local move uses: the replicated one, or a slower predicted one. */
	ETTMPassengerCarryMode GetLocalPassengerCarryMode() const;

	/** Server: the move values (PassengerMoveMode, bPassengerMoveNoJump) for a remote client's move made with ClientMode. */
	void ServerResolveClientPassengerMode(uint8 ClientMode);

	/** Server: passenger modes that were current recently (a client's moves may still use them until they expire). */
	struct FRecentPassengerMode
	{
		ETTMPassengerCarryMode Mode = ETTMPassengerCarryMode::None;
		double ExpireTime = 0.0;
	};
	TArray<FRecentPassengerMode> RecentPassengerModes;

	/** World time of the last blocking hit on a non-player character (passenger), any machine. */
	double LastNpcContactTime = -1000.0;

	/** Server: is a non-player character (passenger) touching us recently or near either position? */
	bool IsNearNonPlayerPawns(const FVector& ClientWorldLocation) const;

	/** Server: does a capsule at ClientWorldLocation sink more than NpcTrustMaxOverlapCm into a non-player character? */
	bool OverlapsNonPlayerPawnDeeply(const FVector& ClientWorldLocation) const;

	/** Is Actor a pawn not controlled by a player (and not carried by / attached to us)? */
	bool IsNonPlayerPawn(const AActor* Actor) const;

	/** Every machine: pawns attached to our character (a carried passenger) are ignored by our movement sweeps, whatever
	 *  their collision settings, so a carried passenger never blocks or shoves its carrier. */
	void UpdateAttachedPawnIgnores();
	TArray<TWeakObjectPtr<AActor>> AttachedPawnIgnores;

	/** Server: was this character in contact with a simulating physics body recently, or is one near either position? */
	bool IsNearPhysicsBodies(const FVector& ClientWorldLocation) const;

	/** Server: can the capsule slide in a straight line from where the server has it to ClientWorldLocation without
	 *  passing through a wall? (An adopted position is a teleport, so it must not cross one.) */
	bool IsTrustedMoveClear(const FVector& ClientWorldLocation) const;

	/** Owning client: crate copies under our feet (stood on, or about to be landed on) are not pushed by our capsule's
	 *  physics body, only by the server's crate through replication. Our capsule landing on the edge of a Small crate
	 *  tipped the copy while the server's stayed flat (58-133 cm corrections). Movement sweeps still stand on them. */
	void UpdateClientCrateStandIgnores();

	/** Owning client: physics collision between our capsule and one crate copy off (true) or back on (false). */
	void SetCrateCopyCollisionIgnored(UPrimitiveComponent* CrateBody, bool bIgnore);

	UFUNCTION()
	void OnStandIgnoredCrateEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason);

	/** Owning client: crate copies currently ignored by UpdateClientCrateStandIgnores. */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> StandIgnoredCrates;

	/** Owning client: round trip to the server (s, from the player state's ping; 0 if unknown). */
	float GetClientRoundTripSeconds() const;

	/** Server: adoption budget left (cm) and when it was last refilled (see PhysicsContactTrustCmPerSecond). */
	float TrustBudgetCm = -1.f;
	double TrustBudgetTime = 0.0;

	/** World time of the last blocking hit on, or floor of, a simulating physics body (any machine). */
	double LastPhysicsContactTime = -1000.0;

	/** Server: set by ServerExceedsAllowablePositionError when it trusted the client; read by ServerShouldUseAuthoritativePosition. */
	bool bTrustClientPositionThisMove = false;

	/** Server: throttle for the "trusted client position" log line. */
	double LastTrustLogTime = -1000.0;

	/** Server, remote player: true for the character of a remote (autonomous proxy) client. */
	bool IsServerForRemoteClient() const;

	/** Server, remote player: a teleport happened (How for the log); blocks the trust (TeleportTrustBlockMaxSeconds). */
	void NoteServerTeleport(const TCHAR* How, float DistanceCm);

	/** Server, remote player: compare where the character is with where our own movement code left it. */
	void CheckServerDisplacement(const TCHAR* Where);
	void TrackServerLocation();

	/** Server: world time the current teleport block started (< 0 = none), and whether it was logged as used. */
	double TeleportTrustBlockStart = -1.0;
	bool bLoggedTeleportTrustBlock = false;

	/** Server: where our own movement code last left the capsule (teleport detection). */
	FVector ServerTrackedLocation = FVector::ZeroVector;
	bool bServerTrackedLocationValid = false;

	/** Locally controlled: copy the grabber's effective carry state into the move values. */
	void PullLocalCarryState();

	// ---- F2 felt motion ----

	/** Locally controlled: the scripted roll state for a new move (nav angle now, if this character takes part). */
	void PullLocalRollState();

	/** Server, remote client's move: the client's roll state if close enough to the server's, else the server's. */
	void ServerResolveClientRoll(bool bClientActive, uint8 ClientQ);

	/** Can this character take part in felt motion (player controlled, walking or falling, inside the ship)? */
	bool IsInShipForFeltMotion() const;

	/** Rotation rules saved while the roll gravity is applied. */
	bool bRollGravityApplied = false;
	bool bSavedUseControllerRotationYaw = true;
	bool bSavedUseControllerDesiredRotation = false;
	bool bSavedOrientRotationToMovement = false;
	FRotator SavedRotationRate = FRotator::ZeroRotator;
	double LastRollRejectLogTime = -1000.0;

	mutable TWeakObjectPtr<UGrabberComponent> CachedGrabber;

	FToTheMoonCharacterNetworkMoveDataContainer CarryMoveDataContainer;
};
