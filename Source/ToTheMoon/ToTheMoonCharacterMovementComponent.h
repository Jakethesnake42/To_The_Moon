// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "Physics/PassengerPhysicsTypes.h"
#include "Flight/ShipDockingTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "Physics/CrewBodyBridge.h"
#include "ToTheMoonCharacterMovementComponent.generated.h"

class UGrabberComponent;
class AGrabRail;
struct FEvaMovementSim;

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
	/** F5d server shove (the zap) applied at the start of this move: its id (0 = none) and velocity (local only). */
	uint8 ShoveId = 0;
	FVector ShoveVelocity = FVector::ZeroVector;
	/** F5 B2: the shove slide window left (s) when this move started (0 = none). */
	float ShoveSlideLeft = 0.f;
	/** F6a EVA (EVA/EvaMovement.cpp): the move's EVA inputs (TTMEvaMoveFlag), felt push (quantized), tether limit, and
	 *  the EVA state at the start of the move (rail, puff budget, regrab block) for replays. */
	bool bEvaStart = false;
	uint8 EvaFlags = 0;
	int16 EvaFeltX = 0;
	int16 EvaFeltY = 0;
	uint16 EvaLimitCm = 0;
	uint8 EvaRailIndex = 255;
	float EvaPuffTokens = -1.f;
	float EvaRegrabLeft = 0.f;
	/** F6e Gibby Jets: the move's jet inputs (TTMEvaJetFlag), the tool-recoil kick it applied (id, local velocity), and
	 *  the jets' state at the start of the move (tank, spool, hold anchor, press clock) for replays. */
	uint8 EvaJetFlags = 0;
	uint8 EvaKickId = 0;
	FVector EvaKickVelocity = FVector::ZeroVector;
	float EvaJetTank = 100.f;
	FVector EvaJetSpool = FVector::ZeroVector;
	FVector EvaHoldAnchor = FVector::ZeroVector;
	bool bEvaHoldAnchored = false;
	float EvaJetPressSeconds = 0.f;
	float EvaHoldOverpoweredSeconds = 0.f;
	bool bEvaHoldGaveUp = false;
	/** Stage 11 people pull: TTMPeopleMoveFlag (Physics/PeoplePullTypes.h) the move was simulated with. */
	uint8 PeopleFlags = 0;
	/** Stage 17 V2: TTMCrewMoveBit (input locked, limp) and the woozy factor (1/255, 255 = normal) of the move. */
	uint8 CrewBits = 0;
	uint8 CrewWoozyQ = 255;
	/** V2: how long the body had been limp when the move started (s; the blackout stop window), for replays. */
	float CrewLimpSeconds = 0.f;
	/** The owner's restart count for this pawn when it made the move (ClientRestart, 4 bits, wraps; see
	 *  ServerAckPossessionFromMove): which possession the move belongs to. */
	uint8 CrewRestartSerial = 0;

	virtual void Clear() override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
	virtual void PostUpdate(ACharacter* C, EPostUpdateMode PostUpdateMode) override;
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
	/** F5d: the server shove this move applied (1 bit, + 8 bits of id when set). The server uses its own velocity. */
	uint8 ShoveId = 0;
	/** F6a EVA (1 bit when nothing is going on; else 7 flag bits, + 32 bits of felt push outside, + 16 bits of tether limit
	 *  when clipped, + 8 bits of rail on a rail). The server validates each (UToTheMoonCharacterMovementComponent). */
	uint8 EvaFlags = 0;
	int16 EvaFeltX = 0;
	int16 EvaFeltY = 0;
	uint16 EvaLimitCm = 0;
	uint8 EvaRailIndex = 255;
	/** F6e: the jet inputs (TTMEvaJetFlag, 3 bits) and the kick the move applied (1 bit, + 8 when set), inside the EVA
	 *  block (nothing extra when the EVA block is off). */
	uint8 EvaJetFlags = 0;
	uint8 EvaKickId = 0;
	/** Stage 11 people pull: TTMPeopleMoveFlag (3 bits). The server validates them (ServerResolveClientPeople). */
	uint8 PeopleFlags = 0;
	/** Stage 17 V2: 1 bit when normal; else the 2 crew bits, 1 bit and 8 of woozy factor when woozy. Validated on the server
	 *  (ServerResolveClientCrewBody). */
	uint8 CrewBits = 0;
	uint8 CrewWoozyQ = 255;
	/** The owner's restart count for this pawn when it made the move (4 bits). */
	uint8 CrewRestartSerial = 0;

	virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType) override;
};

struct FToTheMoonCharacterNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
	FToTheMoonCharacterNetworkMoveDataContainer();

	FToTheMoonCharacterNetworkMoveData CarryMoveData[3];
};

/** Server -> client move response plus, on a correction of a floating spacewalker, the F6e jets' state at the corrected
 *  move (tank, spool, hold anchor and give-up clock), so the replay starts from the server's jets as well as its position.
 *  Without it a correction fixed the position but left the owner's anchor where it had predicted it, and the next moves
 *  were corrected again (a burst). 1 bit on acks and other corrections. */
struct FToTheMoonMoveResponseDataContainer : public FCharacterMoveResponseDataContainer
{
	typedef FCharacterMoveResponseDataContainer Super;

	bool bHasEvaJets = false;
	float EvaJetTank = 100.f;
	FVector EvaJetSpool = FVector::ZeroVector;
	FVector EvaHoldAnchor = FVector::ZeroVector;
	bool bEvaHoldAnchored = false;
	bool bEvaHoldGaveUp = false;
	float EvaJetPressSeconds = 0.f;
	float EvaHoldOverpoweredSeconds = 0.f;
	/** V2: on every correction, the server's crouch after the corrected move (1 bit), so the owner's capsule height matches
	 *  the corrected location (a limp body lies down at crouch height; across the blackout the two could differ). */
	bool bServerCrouched = false;

	virtual void ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap) override;
};

/** A server shove sent to the owning client (UToTheMoonCharacterMovementComponent::ShoveCharacter). */
USTRUCT()
struct FTTMMoveShove
{
	GENERATED_BODY()

	/** 1..255, wrapping (0 = none yet). */
	UPROPERTY()
	uint8 Id = 0;

	UPROPERTY()
	FVector_NetQuantize10 Velocity = FVector::ZeroVector;

	/** Server world time it was sent: a late joiner (or a very late packet) ignores an old shove. */
	UPROPERTY()
	float SentServerTime = 0.f;
};

/** F6c tow, on the towed person's movement (EVA/EvaTow.cpp): who holds them, and how they were let go. */
USTRUCT()
struct FTTMEvaTowState
{
	GENERATED_BODY()

	/** The spacewalker holding this person (null = not towed). */
	UPROPERTY()
	TObjectPtr<ACharacter> Rescuer = nullptr;

	/** Up by one on every grab and release (wraps). */
	UPROPERTY()
	uint8 Serial = 0;

	/** The release: the owner takes this velocity when it hears of it (a let-go or a throw). */
	UPROPERTY()
	bool bReleaseVelocity = false;

	UPROPERTY()
	FVector_NetQuantize10 ReleaseVelocity = FVector::ZeroVector;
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

	/** F2: the drift velocity (cm/s, world) the felt motion asks of this character now; zero when not applicable.
	 *  F5c: plus the drift toward leaking holes (UAirLeakComponent::ComputePlayerLeakDrift), capped together. */
	FVector GetFeltDriftVelocity() const;

	/** F5c: this player is a human cork in a leaking hole (UAirLeakComponent, replicated): no walking, no jump. */
	bool IsCorkedInHole() const;

	/** F5b: the extinguisher's recoil on this player while they spray (cm/s, world, horizontal; quantized like the drift),
	 *  zero otherwise. Locally controlled only (URepairPhysicsComponent::ComputeExtinguisherRecoil: the player's own Use
	 *  input, so it starts with the spray). Added to the input acceleration like the drift, so it is predicted: the
	 *  server replays the client's acceleration. Crouching halves it, a crew member right behind you halves it. */
	FVector GetExtinguisherRecoilVelocity() const;

	/** F5c: no jump while corked (a Jump press wriggles free instead, see UpdateCharacterStateBeforeMovement). Stage 11:
	 *  none while the people pull has you or you hold a grab handle. */
	virtual bool CanAttemptJump() const override;

	/**
	 *  Server: shove this character (a launch: the velocity replaces its own, like LaunchCharacter(V, true, true)), e.g. the
	 *  F5d junction box zap. Predicted without a correction: a remote player's own machine applies it at the start of its
	 *  next move and tags that move; the server applies the same shove (its own velocity) when it simulates that move, so
	 *  both run the identical move. Not acknowledged within ShoveAckTimeoutSeconds (a dropped client), the server launches
	 *  it itself. The host's own character and NPCs are launched at once. Why is for the log.
	 */
	void ShoveCharacter(const FVector& VelocityCmS, const TCHAR* Why);

	/** Server: a remote player's shove not applied by its machine within this long (s) is launched by the server. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Ship|Network", meta=(ClampMin="0.2"))
	float ShoveAckTimeoutSeconds = 1.0f;

	/**
	 *  F5 B2: after a shove the character skids instead of stopping dead: for this long (s) its own braking (ground
	 *  friction, BrakingDecelerationWalking and the 1500 BrakingDecelerationFalling) is replaced by ShoveSlideDecelerationCmS2.
	 *  Distance is about speed^2 / (2 x deceleration): the 300 cm/s zap with 225 slides about 2 m in about 1.3 s.
	 *  0 = old behaviour (stops in about 30 cm).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Ship|Shove", meta=(ClampMin="0", ClampMax="3"))
	float ShoveSlideSeconds = 1.5f;

	/** F5 B2: the steady slow-down during the shove skid (cm/s^2). Lower = longer, icier skid. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Ship|Shove", meta=(ClampMin="50", ClampMax="3000"))
	float ShoveSlideDecelerationCmS2 = 225.f;

	/** F5 B2: ground friction scale during the skid while the player steers (1 = full grip, 0 = no steering out of it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Ship|Shove", meta=(ClampMin="0", ClampMax="1"))
	float ShoveSlideFrictionScale = 0.15f;

	/** Friction scaled by ShoveSlideFrictionScale during a shove skid (the steering path), then the engine's. */
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;

	// Read and written by the saved move and the network move data (F5d shove): the shove applied by the move being
	// simulated (0 = none) and its velocity
	uint8 ShoveMoveId = 0;
	FVector ShoveMoveVelocity = FVector::ZeroVector;
	/** F5 B2 shove skid left (s). Set with the shove's Launch on the same move on both machines, counted down by move
	 *  time (OnMovementUpdated), saved per move and restored on replays, so client and server skid identically. */
	float ShoveSlideRemaining = 0.f;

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

	// ---- F6a EVA: moving outside (Docs/EVA_Plan.md "Moving outside"; the simulation is FEvaMovementSim in
	//      EVA/EvaMovement.cpp). Two custom modes (ETTMEvaMoveMode): Rail (hand over hand on an AGrabRail) and Float (no
	//      gravity, the felt push, puffs, the tether's length limit). Predicted by the owner like walking: the inputs,
	//      the felt push and the tether limit ride in every move; the server validates them. Grip break = a server shove
	//      (ShoveCharacter), so it is predicted too. ----

	/** Any side: outside the ship (EVA_Rail or EVA_Float). */
	bool IsOutside() const;
	bool IsOnRail() const;
	bool IsFloating() const;

	/** Any side: on a rail and bracing (the latest move's Brace input). */
	bool IsBraced() const;

	/** Any side: floating, clipped and holding self-reel (the latest move's Reel input; replicated to other players). */
	bool IsSelfReeling() const;

	/** Local (predicted) on the owner, server's on the server: the puffs left now and the budget. */
	int32 GetPuffsLeft() const;
	int32 GetMaxPuffs() const;

	/** The rail held now (null off a rail) and the distance along it (cm). */
	AGrabRail* GetEvaRail() const;
	float GetEvaRailDistanceCm() const;

	/** "rail 3 4.2 m braced" / "float 1.2 m/s" for the debug line; empty when inside. */
	FString GetEvaDebugString() const;

	/** Local input. Grab held outside (or at the open hatch with a rail in reach) holds a rail instead of grabbing a
	 *  crate: HandleEvaGrabPressed says whether it took the press (bound to the Grab action's Started; the character
	 *  falls through to the crate grab when false); HandleEvaGrabReleased is bound to Completed. */
	bool HandleEvaGrabPressed();
	void HandleEvaGrabReleased();
	void SetBraceInput(bool bHeld);
	void SetSelfReelInput(bool bHeld);

	/** Server: a forced grip break (debug EvaShake): thrown with this push (world, cm/s), braced or not. */
	void ShakeOff(const FVector& PushCmS);

	/** Server: a grip break that a brace resists (hard manoeuvres, lane wall bumps, F6c hazards). True if thrown. */
	bool TryGripBreak(const FVector& PushCmS, const TCHAR* Why);

	/** Server: into EVA_Float where the pawn is (debug EvaOut, after a teleport), and back to falling (EvaIn, set-downs).
	 *  A remote player gets one correction (a server-side mode change). */
	void EnterEvaFloat();
	void ExitEva();

	// ---- F6e Gibby Jets (Docs/EVA_Plan.md "F6e: Suit thrusters"; the simulation is in EVA/EvaJets.cpp; gameplay calls it
	//      through TTMEvaPhysicsBridge's F6e block, EVA/EvaPhysicsBridgeJets.cpp). Suited, floating and clipped on: W/S
	//      along the view (pitch included) and A/D strafe come from the move's own input acceleration (IA_Move, exactly as
	//      on a rail), Shift/Ctrl along the ship's up, Space toggles the station hold. Unclipped or an empty tank: the jets
	//      cut out and Space is the emergency puff, as before. Predicted by the owner like the rest of the float move (the
	//      jet flags ride in every move); the server's tank wins. ----

	/** Local input (the owner's machine): +1 Left Shift (up), -1 Left Ctrl (down), 0 neither. */
	void SetEvaJetVerticalInput(float Up);

	/** Local input, Space: with the jets live it toggles the station hold and returns true; otherwise false, nothing
	 *  changes (Jump as usual). */
	bool TryToggleEvaStationHold();

	/** Local: the station hold on or off. Only sticks while the jets are live. */
	void SetEvaStationHold(bool bOn);

	/** Server (debug EvaHold): asks the owner's machine to switch the hold on or off (its input, so it is predicted). */
	bool ServerSetEvaStationHold(bool bOn);

	/** Any side: the jets' state now. Simulated proxies read the replicated summary. */
	ETTMEvaJetState GetEvaJetState() const;

	/** Any side: Live, Low or Sputter (Space is the hold, not a puff). */
	bool AreEvaJetsLive() const;

	/** The tank (0..100 %): predicted on the owner, the server's on the server, 5 % steps on other machines. */
	float GetEvaJetTankPercent() const;

	/** Any side: the station hold is switched on and the jets are live. Counts as leverage for tool work
	 *  (HasEvaToolLeverage), never as a rail brace against grip breaks. */
	bool IsEvaStationHoldOn() const;

	/** Owner and server: the hold has stopped you and pins you to its anchor. */
	bool IsEvaHoldAnchored() const { return bEvaHoldAnchored; }
	FVector GetEvaHoldAnchor() const { return EvaHoldAnchor; }

	/** Any side: the nozzles firing now (TTMEvaJetNozzle bits, the body's frame). Replicated to other players. */
	uint8 GetEvaJetFiringMask() const;

	/** Any side (F6e-3): the jets are sputtering, for the coughing look (other players: the replicated mask's bit 7). */
	bool IsEvaJetSputtering() const;

	/** Any side (F6e-3): the jets' cosmetic cue counters (FTTMEvaJetCues), updated every tick on every machine. */
	const FTTMEvaJetCues& GetEvaJetCues() const { return EvaJetCues; }

	// ---- Stage 17 V2: the limp body, woozy and the crew carry (Physics/CrewBody.cpp; the API is Physics/CrewBodyBridge.h) ----

	/** Server: the body state (TTMCrewBody::EBodyState). False when not on the server. */
	bool ServerSetCrewBodyState(TTMCrewBody::EBodyState State, const TCHAR* Why);
	/** Any side: the replicated body state. */
	TTMCrewBody::EBodyState GetCrewBodyState() const { return static_cast<TTMCrewBody::EBodyState>(ReplicatedCrewBodyState); }
	/** Any side: Limp or Waking (no input). */
	bool IsCrewInputLocked() const { return ReplicatedCrewBodyState != 0; }
	/** Server: the woozy factor (0.05..1). */
	bool ServerSetCrewWoozyFactor(float Factor);
	/** Any side: the replicated woozy factor (1 = normal). */
	float GetCrewWoozyFactor() const { return static_cast<float>(FMath::Max<uint8>(ReplicatedCrewWoozyQ, 1)) / 255.f; }
	/** Server, on the carrier's movement: lift Body over the shoulder. */
	bool ServerBeginCrewCarry(ACharacter* Body, FString* OutWhyNot);
	/** Server, on the carrier's movement: can it lift Body now (TTMCrewBody::CanBeginCrewCarry). */
	bool CanServerBeginCrewCarry(const ACharacter* Body, FString* OutWhyNot) const;
	/** Server, on the carried body's movement: end its carry. */
	bool ServerEndCrewCarry(TTMCrewBody::ECarryEnd How, const FVector& TossDirection);
	/** Any side: who carries this body, and whom this carrier carries (null = none). */
	ACharacter* GetCrewCarrier() const { return ReplicatedCrewCarrier; }
	ACharacter* GetCarriedCrew() const { return ReplicatedCarriedCrew; }

	/** Limp inside: walking braking (cm/s^2) and ground friction scale while sliding as a loose body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body", meta=(ClampMin="0"))
	float LimpBrakingDecelerationCmS2 = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body", meta=(ClampMin="0", ClampMax="1"))
	float LimpFrictionScale = 0.25f;

	/** The blackout stop: for this long (s) after the move goes limp the body brakes at LimpStopDecelerationCmS2 with full
	 *  friction (a walker at 600 cm/s stops in about 30 cm), then slides loose. Shove slides (jolts) are not affected. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body", meta=(ClampMin="0"))
	float LimpStopSeconds = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body", meta=(ClampMin="0"))
	float LimpStopDecelerationCmS2 = 6000.f;

	/** A limp body that lands (a toss, a drop, a fall) stops like at the blackout (the stop window starts again) instead
	 *  of sliding on: the toss ends about where it lands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body")
	bool bLimpLandingStops = true;

	/** Limp inside: a ship jolt (launch shake, docking brake, clunk, hits) shoves the body at the passengers' standing knock
	 *  slide x this (UPassengerPhysics::GetSuggestedReactionVelocity), capped at LimpJoltMaxSpeedCmS. 0 = no jolts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body", meta=(ClampMin="0", ClampMax="3"))
	float LimpJoltScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body", meta=(ClampMin="0"))
	float LimpJoltMaxSpeedCmS = 150.f;

	/** Server: after a body state or woozy change, the owner's moves made with the old value are accepted this long (s,
	 *  plus its round trip) without a correction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Network", meta=(ClampMin="0"))
	float CrewBodyGraceSeconds = 0.3f;

	/** The carried body: where it sits over the carrier's shoulder (carrier capsule space, cm) and its rotation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry")
	FVector CrewCarryOffset = FVector(-10.f, 30.f, 55.f);

	/** V5 fireman's carry: belly down on the shoulder, the torso hanging 30 deg down the carrier's back, head behind and
	 *  down, legs in front (they dangle as ragdoll). V2 was (0, 90, 80): the torso level, lying on its side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry")
	FRotator CrewCarryRotation = FRotator(-30.f, 0.f, 180.f);

	/** Set-down: in front of the carrier this far (cm, from the carrier's centre); the search tries the sides and behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry", meta=(ClampMin="30"))
	float CrewSetDownDistanceCm = 90.f;

	/** Toss (Throw held): forward speed and up speed (cm/s) from the set-down spot (about 90 cm ahead). With the landing
	 *  stop the body comes to rest about 1.5 m from the carrier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry", meta=(ClampMin="0"))
	float CrewTossSpeedCmS = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry", meta=(ClampMin="0"))
	float CrewTossUpSpeedCmS = 150.f;

	/** The carrier this far (cm) past the rear door plane ends the carry: the body is set down inside the plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry", meta=(ClampMin="-100"))
	float CrewCarryDoorPlaneCm = -20.f;

	/** Cosmetic ragdoll: the pelvis is pulled to the capsule by this spring (1/s^2) and damping ratio; past
	 *  RagdollSnapDistanceCm it is teleported. Blend back to the animation on waking over RagdollBlendOutSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollLeashStiffness = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollLeashDampingRatio = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="10"))
	float RagdollSnapDistanceCm = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0.05"))
	float RagdollBlendOutSeconds = 0.5f;

	/** The pelvis bone the leash pulls (the Manny skeleton's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll")
	FName RagdollLeashBone = TEXT("pelvis");

	/** Lying still against something (luggage, a wall) the leash may never settle: once the capsule has been still this
	 *  long (s) and no bone moves faster than RagdollForceSleepMaxBoneCmS, the ragdoll is put to sleep anyway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0.5"))
	float RagdollForceSleepSeconds = 0.8f;

	/** Both sleeps (the leash at rest, the forced one) wait until no bone moves faster than this (cm/s): the settle ramp
	 *  brings them down first, so going to sleep is never a visible stop (V5 slept limbs moving 80-200 cm/s; 30 is a head twitch, a few mm a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollForceSleepMaxBoneCmS = 30.f;

	/** Inside: the leash pulls the pelvis only once it is this far (cm) from its spot by the capsule. Within it the body
	 *  lies where it fell: V5's leash dragged a body that landed 30 cm off across the floor, the slow second flop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollLeashSlackCm = 35.f;

	/** The settle (inside): once the capsule has been still RagdollSettleDelaySeconds, every bone's damping ramps over
	 *  RagdollSettleRampSeconds to these (linear, angular), so the body comes to rest smoothly at the same pace whatever
	 *  the frame rate, then sleeps. Any capsule move (a jolt, a carry) puts the normal damping back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollSettleDelaySeconds = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0.05"))
	float RagdollSettleRampSeconds = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollSettleLinearDamping = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollSettleAngularDamping = 15.f;

	/** The settle's linear damping for a loose tip (hand, forearm, head) while it rests on the body's own hips, thighs or
	 *  shoulders. Lying still, such a tip slides down that slick slope at about g sin(slope) / damping (40-60 cm/s at 4),
	 *  which angular damping cannot stop; this caps it. A tip touching only its own limb keeps RagdollSettleLinearDamping,
	 *  so a hand still hanging in the air does not fall in slow motion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollSettleTipLinearDamping = 16.f;

	/** Never face down or kneeling (both bury the halo): for RagdollRightingSeconds after falling inside, while the body's
	 *  front points below RagdollRightingBelowZ (world Z of the face direction, -1 face down) the torso is rolled about its
	 *  long axis toward its side at this angular acceleration (rad/s^2); 0 turns that off. The body does not sleep while
	 *  kneeling inside that time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollRightingAccel = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollRightingSeconds = 4.0f;

	/** Kneeling: the hips this far (cm) over the floor, or the head this far below the hips. The hips are then eased
	 *  down at half RagdollKneelPushAccel (cm/s^2), and when the head is below them also sideways at the full value,
	 *  while the leg joints are driven toward the reference pose (RagdollKneelLegDriveStiffness, 1/s^2; 0 turns the
	 *  drive off) so the legs unfold from under the hips. Lying inside, the hips are also always pulled down to their
	 *  rest height (the leash's slack is across the floor only). RagdollKneelPushAccel 0 turns all of it off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="5"))
	float RagdollKneelPelvisCm = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollKneelHeadBelowCm = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollKneelPushAccel = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollKneelLegDriveStiffness = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollKneelLegDriveDamping = 15.f;

	/** The safety net: kneeling (or face down) this long (s) despite the above, the whole body is tipped over onto its
	 *  side (or turned face up) at RagdollKneelTipAccel (rad/s^2; 0 turns it off). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollKneelTipAfterSeconds = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float RagdollKneelTipAccel = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="-1", ClampMax="1"))
	float RagdollRightingBelowZ = -0.15f;

	/** Carried: the body is posed over the shoulder (the torso and head follow the carried capsule, the pelvis at its centre
	 *  plus CrewCarryPoseOffset, capsule space cm); only the limbs under these bones dangle as ragdoll. The lift and the
	 *  set-down blend over CrewLiftBlendSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry")
	TArray<FName> CrewCarryLimbBones = { TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("thigh_l"), TEXT("thigh_r") };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry")
	FVector CrewCarryPoseOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Carry", meta=(ClampMin="0"))
	float CrewLiftBlendSeconds = 0.3f;

	/** The owner's camera while the ragdoll is on: it leaves the head bone and stays inside the capsule (this far in from
	 *  its skin, cm), at least LimpCameraMinHeightCm above the capsule bottom when lying; back on the head on waking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float LimpCameraCapsuleMarginCm = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll", meta=(ClampMin="0"))
	float LimpCameraMinHeightCm = 25.f;

	// ---- V5 poses (Docs/Art/Brief_Stage17V5_Vitals.md section 5). Applied to the cosmetic ragdoll at runtime: the
	// physics asset's limits are only ever tightened (each limit is the smaller of the asset's and these) ----

	/** Asleep, never broken: the knees and elbows (calf, lowerarm) keep at most this total bend range on their hinge axis
	 *  (deg; the asset's widest axis) and RagdollHingeSideLimitDeg on the other two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="10", ClampMax="180"))
	float RagdollHingeRangeDeg = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0", ClampMax="45"))
	float RagdollHingeSideLimitDeg = 5.f;

	/** The elbows' total bend range (deg), narrower than the knees': PA_Mannequin's elbow frame lets a +-60 limit
	 *  over-straighten about 10 deg (V5 editor round), so +-50 ends at straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="10", ClampMax="180"))
	float RagdollElbowRangeDeg = 100.f;

	/** Falling down inside: the legs are swept forward and the upper body pushed back (cm/s, on top of the capsule's
	 *  speed), so the body lands on its back or side (a slip, never a kneeling face-down slump), turned
	 *  RagdollFallSideDeg to one side. 0 and 0 turn it off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float RagdollFallSweepCmS = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float RagdollFallBackCmS = 140.f;

	/** The fall kick's turn to one side (deg about up, + to the body's left as seen from above): one fixed value, the
	 *  same for every body on every machine and in every build (the old per-body seed, a hash of the actor's FName,
	 *  differed between server and client and between runs). Crewfall (Lvl_CargoRun, 60 Hz): under about 10 deg the
	 *  body settles slowly (median 1.3 s, 1 in 10 over 2.4 s); 17-35 deg settles in a median 1.1 s, and +-17 behave alike;
	 *  at 30 (60 falls) none bad, median 1.06 s, max 1.50 s (25: max 1.97 s, 3 over 1.8 s). With a 100 ms client the server's
	 *  copy is not mirror-alike: +30 lay face down 13 times in 60, +20 6 in 30, -30 1 in 30, so the default turns right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="-90", ClampMax="90"))
	float RagdollFallSideDeg = -30.f;

	/** The neck (neck_01, neck_02, head) and each spine joint (spine_02..05): plus or minus this on every axis (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="5", ClampMax="90"))
	float RagdollNeckLimitDeg = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="5", ClampMax="90"))
	float RagdollSpineLimitDeg = 20.f;

	/** Inside (and the toss): each bone's angular damping, and every joint's damping (a velocity drive to zero, 1/s): the
	 *  body settles like a laundry sack in under a second, no twitching. Linear damping is left alone (it still slides). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float RagdollAngularDamping = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float RagdollJointDamping = 8.f;

	/** Outside (zero g): a slow drift, never a tumble. Every bone spins at most this fast (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="1"))
	float OutsideSpinMaxDegS = 20.f;

	/** Outside: the arms (upperarm_l/r joints) drift toward the skeleton's reference A-pose, up from the sides, on a soft
	 *  spring (1/s^2) with this joint damping; the other joints only damp (OutsideJointDamping) and bones OutsideAngularDamping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float OutsideArmDriveStiffness = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float OutsideArmDriveDamping = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float OutsideJointDamping = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float OutsideAngularDamping = 1.f;

	/** Carried: the dangling limbs' bone and joint damping. Lower swings more (the comedy); higher hangs stiller. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float CarryLimbAngularDamping = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Ragdoll Pose", meta=(ClampMin="0"))
	float CarryLimbJointDamping = 3.f;

	/** Any side, for tests: the ragdoll's carried pose is on (the torso posed on the shoulder). */
	bool IsCrewCarryPoseOn() const { return bCrewCarryPose; }

	/** Server: after a carry ends for a remote player's body, its owner is sent the spot and speed (it moves itself from
	 *  there) and its moves are not corrected for its round trip plus this long (s), so the toss or the drop settles on
	 *  both sides before the positions are compared again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character Movement: Crew Body|Network", meta=(ClampMin="0"))
	float CrewCarryEndSettleSeconds = 1.5f;

	/** Owner and server: the jets' push now (world cm/s^2, thrust and hold braking) and the thrust spool 0..1. */
	FVector GetEvaJetPushNow() const { return EvaJetPushNow; }
	float GetEvaJetSpool() const;

	/** Any side: leverage for the pry and the mallet: braced, on a rail, or the station hold. */
	bool HasEvaToolLeverage() const;

	/** Server: set the tank (debug EvaJets, the suit going on, the F6e-2 refills). The owner's prediction jumps with it.
	 *  Why goes in the log line; null logs nothing (the valve's flushes: it logs the fill's start and stop itself). */
	void ServerSetEvaJetTank(float Percent, const TCHAR* Why);

	/** Server (debug EvaJetsInfinite): the tank never goes down. */
	void ServerSetEvaJetsInfinite(bool bInfinite);
	bool IsEvaJetsInfinite() const { return EvaJetTankNet.bInfinite; }

	/** Server: tool recoil (each mallet hit, each pry pull): a floating spacewalker gets ToolRecoilCmS along AwayDirection
	 *  (normalised here), added to their speed on their own next move (predicted, like a shove, but added). The station
	 *  hold soaks it. On a rail or inside: nothing. True if a kick was sent or applied. */
	bool ServerApplyEvaToolRecoil(const FVector& AwayDirection, const TCHAR* Why);

	// ---- F6c tow (EVA/EvaTow.cpp, Docs/EVA_Plan.md "Rescue without the life ring"): a spacewalker outside grabs an adrift
	//      crewmate (floating, unclipped) and brings them back. The towed person floats on a short hand-hold (a damped
	//      leash, TowLeashCm) behind the rescuer, simulated in their own predicted EVA_Float move against this machine's
	//      copy of the rescuer; the server takes the towed owner's position within TowClientTrustCm (no corrections from
	//      the copies being a ping apart). The rescuer moves as usual (rails, reel). Ends on a let-go or throw, inside the
	//      hatch (gameplay's outside state reads Inside), clipped on, snagged, or either one leaving. ----

	/** Any side (replicated): this rescuer holds someone / this person is held. */
	bool IsEvaTowing() const { return GetEvaTowTarget() != nullptr; }
	bool IsEvaTowed() const { return GetEvaTowRescuer() != nullptr; }
	ACharacter* GetEvaTowTarget() const;
	ACharacter* GetEvaTowRescuer() const;

	/** Local: the crewmate Grab would take now (outside, hands empty, an adrift floater in reach and in the view cone). */
	ACharacter* FindEvaTowCandidate() const;

	/** Local: towing, the throw button (UGrabberComponent's charge): a tap lets go gently, a longer hold throws them. */
	void RequestEvaTowRelease(float ChargeSeconds);

	/** Server: Rescuer (this component's character) takes Target. False if not allowed (logged). */
	bool ServerStartEvaTow(ACharacter* Target, const TCHAR* Why);

	/** Server, on the towed person's component: the tow ends; bSetVelocity = they leave at Velocity (else as they are). */
	void ServerEndEvaTow(bool bSetVelocity, const FVector& NewVelocity, const TCHAR* Why);

	// ---- Stage 11 people pull (Physics/PeoplePullComponent.h, Docs/PassengerExtras_Plan.md section 7). The pull and the
	//      handle anchor ride in every move as PeopleMoveFlags (TTMPeopleMoveFlag: Pull, Anchored), set by the owner from
	//      the replicated pull state and anchor, validated by the server within a grace window (ServerResolveClientPeople).
	//      Pull: CalcVelocity carries the character along the flow path (PullAccelCmS2 up to PullMaxSpeedCmS, its own
	//      walking at most OwnMaxSpeedCmS). Anchored: no walking, no jump, no pull. ----

	/** Any side: is this pawn strapped into a seat that anchors it: seated in any APilotSeat (the pilot, the copilot, the
	 *  docking station, the cabin refit's crew jump seats, ACrewJumpSeat : APilotSeat), or held at MOVE_None by one. Such a
	 *  pawn feels no felt motion (the move skips MOVE_None), no shove (ShoveCharacter), and no people pull. */
	static bool IsSeatAnchored(const APawn* Pawn);

	/** Any side (replicated): the grab handle (AGrabHandle) this crew member holds, or null. */
	AActor* GetAnchorHandle() const { return AnchorHandle; }
	bool IsAnchoredToHandle() const { return AnchorHandle != nullptr; }

	/** Server (AGrabHandle's hold): hang on to Handle; null lets go. */
	void ServerSetAnchorHandle(AActor* Handle);

	/** Any side (replicated): the life ring (ALifeRing) this floating crew member hangs on, or null. Their float move
	 *  follows its copy like the F6c tow follows a rescuer. */
	AActor* GetLifeRingHold() const { return LifeRingHold; }

	/** Server (ALifeRing): Ring holds this floating crew member now; null lets go. */
	void ServerSetLifeRingHold(AActor* Ring);

	/** Server, non-player pawns only (an ejected passenger outside, UPeoplePullComponent): moves at Velocity, turning at
	 *  SpinDegS of yaw, whatever its controller asks. Off: back to the usual movement. */
	void SetNpcOutsideDrift(bool bOn, const FVector& Velocity = FVector::ZeroVector, float SpinDegS = 0.f);
	bool IsNpcOutsideDrift() const { return bNpcOutsideDrift; }

	/** Stage 11: the ejected passenger's spin, else the engine's. */
	virtual void PhysicsRotation(float DeltaTime) override;

	// Read and written by the saved move and the network move data (stage 11): TTMPeopleMoveFlag for the move
	uint8 PeopleMoveFlags = 0;

	// Read and written by the saved move and the network move data (F6a EVA): the move's flags (TTMEvaMoveFlag), felt
	// push (FeltStepCmS2 steps), tether limit (cm), view (quantized like the engine's wire format); the EVA state
	// (rail index, puff budget, regrab block) is the state at the start of the move in the saved move.
	uint8 EvaMoveFlags = 0;
	int16 EvaMoveFeltX = 0;
	int16 EvaMoveFeltY = 0;
	uint16 EvaMoveLimitCm = 0;
	FRotator EvaMoveView = FRotator::ZeroRotator;
	uint8 EvaRailIndex = 255;
	float EvaPuffTokens = -1.f;
	float EvaRegrabLeft = 0.f;
	/** This move puffed (reset at the start of each EVA update; the saved move records it as TTMEvaMoveFlag::Puff). */
	bool bEvaMovePuffed = false;

	// Read and written by the saved move and the network move data (F6e jets): the move's jet inputs (TTMEvaJetFlag) and
	// the kick it applies (0 = none) with its velocity; the jets' state (tank, spool, anchor, press clock) is the state
	// at the start of the move in the saved move.
	uint8 EvaJetMoveFlags = 0;
	uint8 EvaMoveKickId = 0;
	FVector EvaMoveKickVelocity = FVector::ZeroVector;
	float EvaJetTank = 100.f;
	/** The jets' spooled thrust (world, cm/s^2; the hold's braking is on top). */
	FVector EvaJetSpool = FVector::ZeroVector;
	FVector EvaHoldAnchor = FVector::ZeroVector;
	bool bEvaHoldAnchored = false;
	/** How long thrust has been held (s; the sputter pulses count from the press). */
	float EvaJetPressSeconds = 0.f;
	/** STATION HOLD's give-up clock (s): how long the felt push has beaten its brake, or once given up, how long it has
	 *  been eased under the catch share. And whether it has given up (it fights at HoldGiveUpBrakeCmS2 and its anchor
	 *  follows you until the push eases). */
	float EvaHoldOverpoweredSeconds = 0.f;
	bool bEvaHoldGaveUp = false;
	/** Owning client: the jets' state came with a correction, so the replay now running starts from it (the saved moves'
	 *  start values are rewritten as they replay). Cleared on the next new move. */
	bool bEvaJetStateFromServer = false;
	/** The latest move (not replayed; cosmetic and debug): the jets' whole push, the nozzles firing. */
	FVector EvaJetPushNow = FVector::ZeroVector;
	uint8 EvaJetFiringMaskNow = 0;

	/** F6e-3 cosmetic cues (any machine, every tick: UpdateEvaJetCues) and what they were last seen as. */
	FTTMEvaJetCues EvaJetCues;
	ETTMEvaJetState EvaCueLastState = ETTMEvaJetState::None;
	bool bEvaCuePrimed = false;
	bool bEvaCueLastPress = false;
	float EvaCueBeepLeft = 0.f;
	void UpdateEvaJetCues(float DeltaTime);

	/** The view as the server gets it (pitch and yaw through 16-bit shorts, no roll). */
	static FRotator QuantizeEvaView(const FRotator& View);

	// Read and written by the saved move and the network move data
	uint8 CarrySpeedQ = 255;
	bool bCarryNoJump = false;
	/** Client's latest grab request id (lets the server tell "request still in flight" from "cheating"). */
	uint8 CarryRequestId = 0;
	/** ETTMPassengerCarryMode of the move being simulated, and its (validated) jump block. */
	uint8 PassengerMoveMode = 0;
	bool bPassengerMoveNoJump = false;
	/** Stage 17 V2: the crew body bits (TTMCrewMoveBit) and woozy factor (1/255) of the move being simulated. */
	uint8 CrewMoveBits = 0;
	uint8 CrewMoveWoozyQ = 255;
	/** The time this move has been limp (s, 0 when not limp): the blackout stop window. Part of the saved move. */
	float CrewLimpMoveSeconds = 0.f;
	/** Owner: its restart count (AToTheMoonPlayerController::CrewOwnerRestartCount) as of this copy's last ClientRestart
	 *  (4 bits, wraps), sent with each move (ServerAckPossessionFromMove). With another controller class, the count itself. */
	uint8 CrewClientRestartSerial = 0;
	bool IsCrewMoveLocked() const;
	float GetCrewMoveWoozy() const { return static_cast<float>(FMath::Max<uint8>(CrewMoveWoozyQ, 1)) / 255.f; }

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

	/** F6a: the EVA modes (FEvaMovementSim). */
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;

	/** F6a: a launch (a shove, a grip break) in an EVA mode throws the spacewalker off into EVA_Float (not falling). */
	virtual bool HandlePendingLaunch() override;

	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	/** Server: follows the pawn's controller changes (OnCrewControllerChanged) for the possession ack from a move. */
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: a TeleportTo of a remote player blocks the trust until the client is back in sync. */
	virtual void OnTeleported() override;

	/** Server: notes teleports that happened between the client's moves (see ServerTeleportDetectCm). */
	virtual void ServerMove_PerformMovement(const FCharacterNetworkMoveData& MoveData) override;

	/** Logged for a few seconds after a control change (the possession ack resets the server's, ClientRestart the client's). */
	virtual void ResetPredictionData_Client() override;
	virtual void ResetPredictionData_Server() override;

	/** Owning client: a correction that carries the F6e jets' state (FToTheMoonMoveResponseDataContainer) puts it back too. */
	virtual void ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& MoveResponse) override;

	/** V2: a limp body's landing restarts the blackout stop (bLimpLandingStops), in the move on every side. */
	virtual void ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations) override;

	/** Owning client (tests): corrections received since spawn. */
	int32 GetClientCorrectionCount() const { return ClientCorrectionCount; }
	/** Owning client (tests): the largest jump a correction made (cm, before and after its replay) since the reset. */
	float GetClientCorrectionMaxCm() const { return ClientCorrectionMaxCm; }
	void ResetClientCorrectionMax() { ClientCorrectionMaxCm = 0.f; }
	/** Server (the move response): the crouch after the remote client's move with this time stamp (the latest if unknown). */
	bool GetServerCrouchAt(float ClientTimeStamp) const;

	// ---- F7 docking station input (UShipNavComponent::SendDockInput routes through the operator's own pawn) ----

	/** Owning client or host: rate-limited send (about 30/s, sooner on a jump). The host applies it directly. */
	void SendShipDockInput(const FShipDockInput& Input);

	UFUNCTION(Server, Unreliable)
	void ServerShipDockInput(FShipDockInput Input);

protected:
	friend struct FEvaMovementSim;

	/** Owning client: no standing weight on crate copies (the server's character presses the real crate; see
	 *  UpdateClientCrateStandIgnores). Everyone else: engine default. */
	virtual void ApplyDownwardForce(float DeltaSeconds) override;

	/** Server, passengers only: walking -> falling (stood up on a seat cushion, walked onto a bag) starts the passenger
	 *  landing watch if it is not on passenger floor (UPassengerPhysics::EnsureOnPassengerFloor). A safety net for every
	 *  way a passenger can end up on a seat or other not-floor; IsWalkable refuses those, so it would otherwise stay
	 *  falling there at zero speed forever. */
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;

	virtual void ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds) override;

	/** F5c, server: a Jump press on a move while corked starts the wriggle free (UAirLeakComponent::ServerNotifyCorkJump). */
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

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

	/** Stage 13: the led passenger's drag in Dragging mode (APassengerCharacter::GetLeadSpeedMultiplier on the server, so
	 *  the run's tuning, not the client's defaults). Replicated with the mode in the same update, so both sides always
	 *  simulate a move with the same pair. */
	UPROPERTY(Replicated)
	float ReplicatedPassengerDragScale = 1.f;

	/** Server: when the led passenger's drag was last checked (it can turn Stubborn while led, at the horn). */
	double LastLeadDragCheckTime = -1000.0;

	/** Server: Leading or Dragging, from the passenger this crew member leads now (Requested: Leading / Dragging / else as is). */
	ETTMPassengerCarryMode ServerResolveLeadDrag(ETTMPassengerCarryMode Requested);

	/** Server tick: re-checks the led passenger's drag a few times a second while leading. */
	void ServerUpdateLeadDrag();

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

	/** F2's own drift (the nav's felt push), without the F5c leak drift. */
	FVector GetNavFeltDriftVelocity() const;

	/** Rotation rules saved while the roll gravity is applied. */
	bool bRollGravityApplied = false;
	bool bSavedUseControllerRotationYaw = true;
	bool bSavedUseControllerDesiredRotation = false;
	bool bSavedOrientRotationToMovement = false;
	FRotator SavedRotationRate = FRotator::ZeroRotator;
	double LastRollRejectLogTime = -1000.0;

	mutable TWeakObjectPtr<UGrabberComponent> CachedGrabber;

	// ---- F5d server shove (ShoveCharacter) ----

	/** Owner only: the latest shove for this player's own machine to apply. */
	UPROPERTY(ReplicatedUsing=OnRep_Shove)
	FTTMMoveShove ReplicatedShove;

	UFUNCTION()
	void OnRep_Shove();

	/** Owning client: the last shove id applied by a move, and one waiting for the next new move (0 = none). */
	uint8 LocalAppliedShoveId = 0;
	uint8 LocalPendingShoveId = 0;
	FVector LocalPendingShoveVelocity = FVector::ZeroVector;

	/** Server, remote player: the shove waiting for the client's tagged move, and when it was sent. */
	bool bServerShovePending = false;
	FVector ServerPendingShoveVelocity = FVector::ZeroVector;
	double ServerShoveSentTime = 0.0;

	/** Server: a pending shove past ShoveAckTimeoutSeconds is launched by the server (tick). */
	void ServerCheckShoveTimeout();

	/** F5 B2: during a shove skid (walking or falling), braking is ShoveSlideDecelerationCmS2 only, no friction. */
	virtual void ApplyVelocityBraking(float DeltaTime, float Friction, float BrakingDeceleration) override;

	/** F5 B2: counts the shove skid down by the move's time and writes the [Move] shove distance log line. */
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;

	/** F5 B2: a shove skid is active and the character walks or falls. */
	bool IsShoveSliding() const;

	/** F5 B2: starts the skid window with a shove (and the distance log, unless this is a client replay). */
	void StartShoveSlide(uint8 Id, const TCHAR* Side);

	/** F5 B2 distance log (not touched by replays): where the shove started, its id, who logs it and the time since. */
	bool bShoveLogActive = false;
	FVector ShoveLogStart = FVector::ZeroVector;
	uint8 ShoveLogId = 0;
	const TCHAR* ShoveLogSide = TEXT("");
	float ShoveLogSeconds = 0.f;

	// ---- F6a EVA (private state) ----

	/** Locally controlled: the EVA values for a new move (inputs, suit, tether, felt push, view). */
	void PullLocalEvaState();

	/** Server, remote client's move: the client's EVA values, validated (see the class comment above IsOutside). */
	void ServerResolveClientEva(const FToTheMoonCharacterNetworkMoveData* MoveData);

	/** Server: notes suit changes (a client may use the old suit state for SuitGraceSeconds + a round trip), and copies
	 *  the rail and the EVA flags into the replicated fields below. */
	void ServerTrackSuit();

	/** A simulated proxy (another player's pawn on this machine): it never changes EVA mode by itself, it follows the
	 *  replicated movement mode and position, and reads the replicated rail and flags. */
	bool IsEvaSimulatedProxy() const;

	/** The rail index and move flags for queries: the replicated ones on a simulated proxy, the move's otherwise. */
	uint8 GetEvaQueryRailIndex() const;
	uint8 GetEvaQueryFlags() const;

	/** Server -> everyone but the owner: the rail held (255 = none) and the latest move's EVA flags (brace, suited), so
	 *  other players' machines show the same rail and brace state. */
	UPROPERTY(Replicated)
	uint8 ReplicatedEvaRailIndex = 255;

	UPROPERTY(Replicated)
	uint8 ReplicatedEvaFlags = 0;

	/** Local input (the owner's machine). */
	bool bEvaGripInput = false;
	bool bEvaBraceInput = false;
	bool bEvaReelInput = false;
	/** F6e local input: Shift / Ctrl (+1 / -1), the station hold toggle. */
	float EvaJetVerticalInput = 0.f;
	bool bEvaHoldInput = false;

	// ---- F6e jets (private, EVA/EvaJets.cpp) ----

	/** Server -> owner: the tank (serial, level, infinite) and the debug hold request. */
	UPROPERTY(ReplicatedUsing = OnRep_EvaJetTankNet)
	FTTMEvaJetTankNet EvaJetTankNet;

	UFUNCTION()
	void OnRep_EvaJetTankNet();

	/** Owner: the tank serial and the hold request serial its simulation has taken. */
	uint8 LocalEvaJetTankSerial = 0;
	uint8 LocalEvaHoldRequestSerial = 0;

	/** Server -> everyone but the owner: the firing nozzles (bits 0-5), hold on (bit 6). */
	UPROPERTY(Replicated)
	uint8 ReplicatedEvaJetMask = 0;

	/** Server -> everyone: the tank in 5 % steps (the pilot's CREW OUTSIDE line): 0 empty, else 1 + the step rounded down
	 *  (1 = gas left, under 5 %; 21 = full). And the jet state. */
	UPROPERTY(Replicated)
	uint8 ReplicatedEvaJetPercent5 = 21;

	UPROPERTY(Replicated)
	ETTMEvaJetState ReplicatedEvaJetState = ETTMEvaJetState::None;

	/** Server -> owner: the latest tool-recoil kick. */
	UPROPERTY(ReplicatedUsing = OnRep_EvaKickNet)
	FTTMEvaKickNet EvaKickNet;

	UFUNCTION()
	void OnRep_EvaKickNet();

	/** Owner: the last kick id applied by a move, and one waiting for the next new move. */
	uint8 LocalAppliedEvaKickId = 0;
	uint8 LocalPendingEvaKickId = 0;
	FVector LocalPendingEvaKickVelocity = FVector::ZeroVector;

	/** Server, remote player: the kick waiting for the client's tagged move, and when it was sent. */
	bool bServerEvaKickPending = false;
	FVector ServerPendingEvaKickVelocity = FVector::ZeroVector;
	double ServerEvaKickSentTime = 0.0;

	/** Locally controlled, new move: the jet inputs and a waiting kick into the move (from PullLocalEvaState). */
	void PullLocalEvaJetState();

	/** Server, remote client's move: its jet flags and kick id (the kick's velocity is the server's own). */
	void ServerResolveClientEvaJets(const FToTheMoonCharacterNetworkMoveData* MoveData);

	/** Server tick (from ServerTrackSuit): the kick timeout, the suit-on refill, the summary for other players. */
	void ServerUpdateEvaJets(bool bSuitJustOn);

	/** Server: the suit state last seen and when it changed. */
	bool bServerSuitSeen = false;
	double ServerSuitChangeTime = -1000.0;

	/** Server: the last grip break (ShakeCooldownSeconds). */
	double LastGripBreakTime = -1000.0;

	// ---- F6c tow (private) ----

	/** On the towed person: who holds them (everyone sees it: the cable-free hand-hold, the ignores). */
	UPROPERTY(ReplicatedUsing = OnRep_EvaTowState)
	FTTMEvaTowState EvaTowState;

	/** On the rescuer: whom they hold. */
	UPROPERTY(Replicated)
	TObjectPtr<ACharacter> EvaTowTarget = nullptr;

	UFUNCTION()
	void OnRep_EvaTowState();

	UFUNCTION(Server, Reliable)
	void ServerEvaTowGrab(ACharacter* Target);

	UFUNCTION(Server, Reliable)
	void ServerEvaTowRelease(uint8 ChargeCentis);

	/** Server tick: ends a tow that no longer holds (towed side). */
	void ServerUpdateEvaTow();

	/** Every machine: the rescuer and the towed person's capsules ignore each other in movement sweeps while towing. */
	void UpdateEvaTowIgnores();
	TWeakObjectPtr<AActor> EvaTowIgnoredActor;

	/** Server: a remote towed player's position is trusted (see TowClientTrustCm). */
	bool ServerTrustsEvaTowClient(const FVector& ClientWorldLocation) const;

	/** Owning client: a tow request in flight (no second one, Grab does nothing until the answer or 1 s). */
	double EvaTowRequestTime = -1000.0;

	// ---- Stage 11 people pull (private) ----

	/** The grab handle held (replicated to everyone: the hand pose can read it). */
	UPROPERTY(Replicated)
	TObjectPtr<AActor> AnchorHandle;

	/** The life ring held while floating (replicated to everyone). */
	UPROPERTY(Replicated)
	TObjectPtr<AActor> LifeRingHold;

	/** Server: when the handle was last let go of (the grace for moves made before the owner heard). */
	double ServerAnchorEndTime = -1000.0;

	/** Server, NPCs: the outside drift. */
	bool bNpcOutsideDrift = false;
	FVector NpcDriftVelocity = FVector::ZeroVector;
	float NpcDriftSpinDegS = 0.f;

	/** Server: throttle for the people flag clamp log. */
	double LastPeopleClampLogTime = -1000.0;

	/** Server, remote owner: the Pull moves it has claimed in burst ServerPullClaimSerial (s of move time). */
	uint8 ServerPullClaimSerial = 0;
	float ServerPullClaimedSeconds = 0.f;

	/** Locally controlled: the people flags for a new move. */
	void PullLocalPeopleState();

	/** Server, remote client's move (DeltaTime long): the client's people flags, validated. */
	void ServerResolveClientPeople(uint8 ClientFlags, float DeltaTime);

	/** The pull's velocity for this move (walking or falling, normal gravity, on the path). False = not applied. */
	bool ApplyPeoplePullVelocity(float DeltaTime);

	/** The settle after the burst: hard braking of the flat speed, no walking (walking or falling). False = not applied. */
	bool ApplyPeopleSettleVelocity(float DeltaTime);

	/** Server: the remote owner's round trip (s, clamped to 0.5), from its player state. */
	float GetServerRoundTripSeconds() const;

	/** Owning client: the docking station input last sent and when (rate limit). */
	FShipDockInput LastShipDockInputSent;
	double LastShipDockInputSendTime = -1.0;

	/** Server: when the last tow of this person ended (TowReleaseTrustSeconds), and since when it has been stretched. */
	double EvaTowEndTime = -1000.0;
	double EvaTowStretchedSince = -1.0;

	/** The last serial whose release velocity the owner applied. */
	uint8 EvaTowAppliedSerial = 0;

	FToTheMoonCharacterNetworkMoveDataContainer CarryMoveDataContainer;

	/** F6e: the move response with the jets' state on corrections. */
	FToTheMoonMoveResponseDataContainer EvaMoveResponseContainer;

	int32 ClientCorrectionCount = 0;

	// ---- Stage 17 V2 crew body (Physics/CrewBody.cpp) ----

	/** TTMCrewBody::EBodyState, to everyone. */
	UPROPERTY(ReplicatedUsing = OnRep_CrewBody)
	uint8 ReplicatedCrewBodyState = 0;

	/** The woozy factor (1/255, 255 = normal), to everyone. */
	UPROPERTY(Replicated)
	uint8 ReplicatedCrewWoozyQ = 255;

	/** Server, to everyone: the body's capsule now moves as Limp. A remote owner's body from its first Limp move (the server
	 *  accepts the owner's old moves for a round trip, and they keep the capsule running); a body the server drives itself
	 *  (the host's own, one with no controller) at once. Where the body is not driven, the ragdoll waits for it. */
	UPROPERTY(Replicated)
	bool bReplicatedCrewLimpMoving = false;

	/** On the carried body: its carrier; on the carrier: the body. To everyone. */
	UPROPERTY(ReplicatedUsing = OnRep_CrewBody)
	TObjectPtr<ACharacter> ReplicatedCrewCarrier = nullptr;

	UPROPERTY(Replicated)
	TObjectPtr<ACharacter> ReplicatedCarriedCrew = nullptr;

	UFUNCTION()
	void OnRep_CrewBody();

	/** Server: when the state and the woozy factor last changed (the move grace), and what they were before. */
	double ServerCrewBodyChangeTime = -1000.0;
	double ServerCrewWoozyChangeTime = -1000.0;
	uint8 ServerCrewPrevBits = 0;
	uint8 ServerCrewPrevWoozyQ = 255;

	/** New local moves and the server's own pawns (the host, no controller): the move's crew values from the state. */
	void PullLocalCrewBodyState();
	/** Server, a remote client's move: the client's crew values if allowed. */
	void ServerResolveClientCrewBody(const FToTheMoonCharacterNetworkMoveData* MoveData);
	/** Every machine, every tick: the look and collision of the body (ragdoll, carry attach, crouch). */
	void UpdateCrewBodyLocal(float DeltaTime);
	/** Server, every tick: the carry's own end rules (the door plane, the carrier floating, a body no longer limp). */
	void ServerUpdateCrewCarry();
	/** Server: a ship jolt for a limp body (AShipInteriorVolume::OnShipMotionImpulse). */
	void ServerOnCrewShipJolt(EShipMotionImpulseKind Kind, FVector Direction, float Strength);
	/** Every simulating machine, before the engine's state update: a locked move presses nothing; a limp one crouches. */
	void ApplyCrewMoveBeforeState();
	/** EndPlay: a carry ends with either person. */
	void EndCrewBodyOnEndPlay();
	void ServerBindCrewShipJolts();
	/** Server: a clear spot for Body near Carrier (set-down), facing first; false = none (falls back to the carrier). */
	bool FindCrewSetDownSpot(const ACharacter* Carrier, const FVector& PreferredDirection, FVector& OutSpot) const;
	/** Every machine: the ragdoll on or off (blend out), and its leash. */
	void SetCrewRagdoll(bool bOn);
	void TickCrewRagdoll(float DeltaTime);

	bool bCrewShipJoltsBound = false;
	/** The crouch this body is in because it is limp (not the player's). */
	bool bCrewLimpCrouch = false;
	/** This machine has the carry applied (collision off, movement None, attached). */
	bool bCrewCarryApplied = false;
	/** Ragdoll: simulating, blending out (weight 1 -> 0), the mesh's collision profile before. */
	bool bCrewRagdollOn = false;
	float CrewRagdollBlendOut = 0.f;
	FName CrewSavedMeshProfile = NAME_None;
	FTransform CrewSavedMeshRelative = FTransform::Identity;
	bool bCrewRagdollGravity = true;
	FVector CrewLeashLastTarget = FVector::ZeroVector;
	bool bCrewLeashTargetValid = false;
	/** The leash rests (no force, so the ragdoll can sleep) once the capsule and the pelvis have been still a while. */
	bool bCrewLeashResting = false;
	float CrewLeashStillSeconds = 0.f;
	FVector CrewLeashRestOffset = FVector::ZeroVector;
	bool bCrewRagdollWarned = false;
	/** The capsule still this long (s): the forced sleep's clock. */
	float CrewLeashTargetStillSeconds = 0.f;
	/** Carried pose: on, the lift (or set-down) blend left (s) and the mesh's world transform it blends from, the mesh's
	 *  relative transform on the carried capsule, and the limbs switched to ragdoll after the lift. */
	bool bCrewCarryPose = false;
	float CrewLiftBlendLeft = 0.f;
	FTransform CrewLiftFromMesh = FTransform::Identity;
	FTransform CrewCarryMeshRelative = FTransform::Identity;
	bool bCrewCarryLimbsLoose = false;
	/** V5: the ragdoll pose profile applied now (TTMCrewBodyLocal::ECrewRagdollProfile; 0 = none yet). */
	uint8 CrewRagdollProfile = 0;
	/** The settle ramp's damping share applied now (0..1, in eighths). */
	float CrewSettleApplied = 0.f;
	/** Inside: seconds since the ragdoll came on (the righting's clock). */
	float CrewRagdollFallSeconds = 0.f;
	/** Kneeling or face down now (the righting's end-pose test): no sleep. Cleared once RagdollRightingSeconds is over. */
	bool bCrewRagdollKneeling = false;
	/** Limp but the ragdoll not on yet: how long (s) it has waited for the Limp move (not driven here); -1 once the wait has
	 *  ended and been logged, back to 0 when the body is not Limp. */
	float CrewRagdollWaitLieSeconds = 0.f;
	/** How long (s) the body has been face down (the righting roll grows with it). */
	float CrewRagdollFaceDownSeconds = 0.f;
	/** The kneel leg drive is on. */
	bool bCrewKneelLegDrive = false;
	/** How long (s) the body has been kneeling (the tip-over safety net after RagdollKneelTipAfterSeconds). */
	float CrewRagdollKneelSeconds = 0.f;
	void TickCrewRagdollRighting(float DeltaTime);
	void ApplyCrewRagdollSettle(float Alpha);
	float GetCrewRagdollBoneDamping() const;
	void ApplyCrewRagdollLimits();
	void ApplyCrewRagdollFallKick();
	/** A late joiner's ragdoll (the body was down before this machine first saw it): the reference pose laid on its back,
	 *  turned to where it has room. False (nothing done) when there is no room. */
	bool ApplyCrewRagdollLyingStart();
	/** This machine has seen the body up (not Limp) since it began play: else its ragdoll starts lying, not with a fall. */
	bool bCrewSawUpright = false;
	void ApplyCrewRagdollProfile(uint8 Profile);
	/** The owner's camera, held off the head bone while the ragdoll is on: where it was attached, to put it back. */
	TWeakObjectPtr<USceneComponent> CrewCamera;
	TWeakObjectPtr<USceneComponent> CrewCameraParent;
	FName CrewCameraSocket = NAME_None;
	FTransform CrewCameraRelative = FTransform::Identity;
	void SetCrewCarryPose(bool bOn);
	void TickCrewCarryPose(float DeltaTime);
	void UpdateCrewCamera(float RagdollWeight, float DeltaTime);
	void ReleaseCrewCamera();
	/** The carry's end on the owner: the server's spot and speed (ServerEndCrewCarry), ahead of the carrier link. */
	UFUNCTION(Client, Reliable)
	void ClientCrewCarryEnded(FVector_NetQuantize10 Location, float Yaw, FVector_NetQuantize10 NewVelocity);
	/** The carrier this machine treats as carrying us: the replicated one, unless the end RPC already took us off it. */
	ACharacter* GetCrewCarrierHere() const;
	/** Carried: the pawn does not turn with its controller (the view still turns), so it stays laid over the shoulder. */
	void SetCrewCarryYawLock(bool bLock);
	/** Server: remember the crouch after each remote move (for GetServerCrouchAt). */
	void ServerRecordCrewMoveCrouch(float ClientTimeStamp);
	/** Owning client, on a correction: the capsule to the server's crouch, in place (the location follows). */
	void ClientMatchServerCrouch(bool bServerCrouched);
	TWeakObjectPtr<ACharacter> CrewEndedCarrier;
	double CrewCarryEndIgnoreUntil = 0.0;
	bool bCrewYawLocked = false;
	bool bCrewSavedUseYaw = false;
	/** Hidden on the carrier's own machine (the carrier sees the floor; the body's shadow stays). */
	bool bCrewHiddenFromCarrier = false;
	/** While the ragdoll is on the mesh refreshes its bones even unseen (the owner never sees its own body, a headless
	 *  server nothing): the shoulder pose and the camera read them. The option it had before (EVisibilityBasedAnimTickOption). */
	bool bCrewAnimTickForced = false;
	uint8 CrewSavedAnimTick = 0;
	/** The held camera: last frame's spot, and a blend from where it was when it would jump (the lift, a set-down, a
	 *  correction). */
	FVector CrewCameraLastWorld = FVector::ZeroVector;
	bool bCrewCameraLastValid = false;
	float CrewCameraBlendLeft = 0.f;
	FVector CrewCameraBlendFrom = FVector::ZeroVector;
	static constexpr int32 CrewMoveCrouchRing = 16;
	float CrewMoveCrouchStamp[CrewMoveCrouchRing] = {};
	bool CrewMoveCrouched[CrewMoveCrouchRing] = {};
	int32 CrewMoveCrouchNext = 0;
	float ClientCorrectionMaxCm = 0.f;
	/** Last seen (to log transitions once per machine). */
	uint8 CrewLastSeenState = 0;
	/** V3 (re-possess at MissionStart, unpossess when spectating starts): the controller and local control seen last tick.
	 *  A change resets this machine's crew-body move state (UpdateCrewControlChange, before each tick's move). */
	TWeakObjectPtr<AController> CrewLastController;
	bool bCrewWasLocallyControlled = false;
	bool bCrewControlSeen = false;
	/** World time of the last control change here (the moves and corrections after it are logged for a few seconds). */
	double CrewControlChangedAt = -1000.0;

	/** Server, a remote owner's new pawn: the owner's possession ack (a reliable RPC) can arrive after its first moves (the
	 *  packet that had it and the first move was lost and the RPC resent). The engine takes those moves with no movement
	 *  (NotifyServerReceivedClientData) and the late ack resets the server's prediction data, so the next move runs the
	 *  whole time since the owner's restart in one step from rest: the owner saw 41 and 69 cm corrections walking off at
	 *  100 ms. Each move carries the owner's restart count (FSavedMove_ToTheMoon::CrewRestartSerial, bumped by every
	 *  ClientRestart of this pawn on the owner, which also starts its move stamps at 0). The first move of this possession
	 *  (a count newer than the owner's last before it) acks it here, as the RPC would (AcknowledgedPawn, a fresh
	 *  ResetPredictionData_Server), and so does each later restart; the ack RPCs' own resets are then skipped. A move with
	 *  an older count was made before the possession (in flight across a fast unpossess and re-possess): it is dropped,
	 *  never run, so its stamp can't stand for the new possession's. Returns false for a dropped move. */
	bool ServerAckPossessionFromMove(const FCharacterNetworkMoveData& MoveData);
	/** Server: a controller change of the pawn (APawn::ReceiveControllerChangedDelegate, before APlayerController::OnPossess
	 *  resets the prediction data): a new possession, so nothing of the old one's ack carries over. */
	UFUNCTION()
	void OnCrewControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);
	bool bCrewAckedFromMove = false;
	bool bCrewOwnServerReset = false;
	/** Server: the newest restart count from CrewSerialPC's moves (when the controller is not an AToTheMoonPlayerController,
	 *  which keeps its own), the newest before this possession (-1: none, a new owner), the one this possession was acked
	 *  with (-1: not yet), and when the possession began (FPlatformTime s, not world time: a hitching server's world time
	 *  falls behind the owner's stamps). */
	TWeakObjectPtr<APlayerController> CrewSerialPC;
	uint8 CrewSerialLast = 0;
	int32 CrewSerialBase = -1;
	int32 CrewSerialNow = -1;
	double CrewPossessedAt = -1000.0;
#if !UE_BUILD_SHIPPING
	/** Test (ttm.CrewBody.TestLateAckSeconds): the server holds the owner's possession ack back this long after a control
	 *  change, as a lost and resent RPC does. */
	double CrewTestAckHoldUntil = -1.0;
	bool bCrewTestAckHeld = false;
#endif
	void UpdateCrewControlChange();
};
