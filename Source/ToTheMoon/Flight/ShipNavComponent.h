// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Mission/MissionTypes.h"
#include "ShipNavComponent.generated.h"

struct FShipTaxiRoute;

class APawn;
class APlayerController;
enum class ELaunchStep : uint8;
class AShipInteriorVolume;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipNavAutopilotChangedSignature, bool, bAutopilotOn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipNavPilotChangedSignature, APawn*, NewPilot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipNavLaneWallBumpSignature, float, SidewaysSpeedMs);
/** Earth launch E3 (server only): a taxi event (ETaxiEvent says what Index means). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FShipTaxiEventSignature, ETaxiEvent, Event, int32, Index);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FShipDockPhaseChangedSignature, EShipDockPhase, NewPhase, EShipDockPhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FShipDockControllerChangedSignature, EShipDockController, NewController, EShipDockController, OldController);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipDockContactSignature, const FShipDockContact&, Contact);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShipDockEventSignature);
DECLARE_MULTICAST_DELEGATE(FShipDockAutoReadyNative);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipEngineCoughSignature, bool, bLong);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShipNavCruiseTimeLimitSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShipEngineCatchSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipThrusterBackOnlineSignature, bool, bLeft);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShipFlyDamageChangedSignature);

/**
 *  The ship's nav state (Docs/ShipFlightDamage_Plan.md, "The key decision" and stage F1; API in "F1 API").
 *  Lives on AToTheMoonGameState, so it exists on every machine without placing anything.
 *
 *  The shuttle never moves. This is the "virtual ship": a small kinematic sim (not Chaos) of where the ship would be on
 *  its route (distance, sideways and vertical offset in the flight lane, speed, attitude and turn rates, throttle, fuel).
 *  AShipExteriorRoot draws the sky, planet and destination around the still ship from it.
 *
 *  Server: steps the sim at a fixed 30 Hz (TG_PrePhysics). Modes follow the mission phase: Parked (pad), Ascent (Launch),
 *          Flight (Ticket check, Cruise, In-flight Events), Docking (Arrival, automatic approach), Docked. AUTO can only
 *          be off in Flight: it is forced on in every other mode and switched back on when Ascent or Docking starts.
 *          In Cruise it takes over the director's auto-advance: Cruise ends when the ship reaches the arrival distance.
 *          On AUTO for the whole leg the distance runs on rails, so the flight takes exactly the Cruise entry's
 *          AutoAdvanceSeconds (45 s cargo, 120 s passenger), as before F1. Pilot input arrives through
 *          AToTheMoonPlayerController::ServerShipPilotInput (unreliable, ~30 Hz). Hard manoeuvres and lane-wall bumps
 *          kick loose bodies through AShipInteriorVolume::KickAllLoose (which also feeds OnShipMotionImpulse).
 *  Clients: get one compact snapshot per step (the game state replicates at 30 Hz) and interpolate about 0.1 s behind
 *          the newest, extrapolating up to 0.2 s if snapshots stop.
 *  Both:   the getters read the smoothed render state of this frame (the host interpolates between its own steps).
 */
UCLASS(ClassGroup = (Flight), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UShipNavComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UShipNavComponent();

	/** The nav component on the world's game state. Any side. */
	UFUNCTION(BlueprintPure, Category = "Flight", meta = (WorldContext = "WorldContextObject"))
	static UShipNavComponent* Get(const UObject* WorldContextObject);

	// ---- Server: the cockpit (gameplay-coder's seat and AUTO button call these) ----

	/** Server: Pawn sat in the pilot seat and now flies the ship. Replaces any previous pilot. False if Pawn is null. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight")
	bool SetPilot(APawn* Pawn);

	/** Server: Pawn left the pilot seat (null = whoever is seated). The yoke centres, the throttle lever stays where it is,
	 *  AUTO stays as it was: leaving without AUTO lets the ship drift. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight")
	void ClearPilot(APawn* Pawn = nullptr);

	/** Server: the AUTO button. False if refused: AUTO can only be switched off in Flight (it is forced on while Parked,
	 *  in Ascent, Docking and Docked, and switched back on when Ascent or Docking starts). Anyone may press it. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight")
	bool SetAutopilot(bool bOn, AActor* PressedBy = nullptr);

	/** Server: AUTO button as a toggle, from the server's own wanted state (not the smoothed render state, so two presses
	 *  inside one sim step both toggle). False if refused (see SetAutopilot); bOutAutopilotOn is the state afterwards. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight")
	bool ToggleAutopilot(AActor* PressedBy, bool& bOutAutopilotOn);

	/** Any side: the [Ship] line for a refused AUTO-off in the current mode (server: the sim's mode; clients: this frame's). */
	FText GetAutopilotLockedMessage() const;

	/** Server: one packet of pilot input (from AToTheMoonPlayerController::ServerShipPilotInput, or the host directly).
	 *  Ignored unless From's pawn is the seated pilot. Moving the yoke past AutoDisengageYoke switches AUTO off. While AUTO
	 *  is on the throttle lever follows AUTO, not the pilot. Input older than 0.5 s counts as hands off. */
	void ReceivePilotInput(APlayerController* From, const FShipPilotInput& Input);

	// ---- The pilot's own machine ----

	/**
	 *  Owning client or listen-server host: call every frame while the local player is seated with the controls. Rate-
	 *  limited to about 30 packets/s (sooner when the input jumps) and sent unreliable to the server. Forwards to
	 *  AToTheMoonPlayerController::SendShipPilotInput. False if PC is not an AToTheMoonPlayerController.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight")
	static bool SendPilotInput(APlayerController* PC, const FShipPilotInput& Input);

	// ---- Any side: dials, lamps and animation (this frame's smoothed state) ----

	UFUNCTION(BlueprintPure, Category = "Flight")
	EShipNavMode GetNavMode() const { return RenderState.Mode; }

	/** Forward speed (m/s). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetSpeedMs() const { return RenderState.Speed; }

	/** Real throttle (0..1) and the lever position (0..1, for the lever mesh; AUTO moves it too). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetThrottle() const { return RenderState.Throttle; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetThrottleLever() const { return RenderState.ThrottleLever; }

	/** Yoke position for the animation: X pitch (+ pulled back), Y yaw (+ right), Z roll (+ right), each -1..1. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	FVector GetYoke() const { return FVector(RenderState.YokePitch, RenderState.YokeYaw, RenderState.YokeRoll); }

	/** Attitude relative to the route (deg): pitch + nose up, yaw + nose right, roll + right wing down. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	FRotator GetAttitude() const { return RenderState.Attitude; }

	/** Turn rates (deg/s): X pitch, Y yaw, Z roll. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	FVector GetTurnRatesDegS() const { return FVector(RenderState.PitchRate, RenderState.YawRate, RenderState.RollRate); }

	/** Offset in the lane (m): X right, Y up. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	FVector2D GetLaneOffsetM() const { return FVector2D(RenderState.Lateral, RenderState.Vertical); }

	/** Lane offset as a fraction of the lane half size (+-1 = at the wall). For the course ball. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	FVector2D GetLaneOffsetNormalized() const;

	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsInLaneWall() const { return RenderState.bInLaneWall; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetFuelPercent() const { return RenderState.FuelPercent; }

	/** The tank is dry: no thrust, the ship coasts and slows gently (FShipNavTuning::OutOfFuelCoastDecelMs2). Any side;
	 *  the HUD and the nav line say OUT OF FUEL. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsOutOfFuel() const { return IsShipFuelDry(RenderState); }

	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsAutopilotOn() const { return RenderState.bAutopilot; }

	/** AUTO can be switched off now: in Flight (Ticket check, Cruise, In-flight Events) and in the docking approach (F7). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	bool CanToggleAutopilot() const
	{
		return RenderState.Mode == EShipNavMode::Flight || RenderState.Mode == EShipNavMode::Taxi
			|| (RenderState.Mode == EShipNavMode::Docking && RenderState.DockPhase == EShipDockPhase::Approach);
	}

	/** The whole leg so far on AUTO: arrival exactly on today's Cruise time. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsOnSchedule() const { return RenderState.bOnSchedule; }

	/** The seated pilot (replicated), or null. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	APawn* GetPilotPawn() const { return PilotPawn; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsPiloted() const { return PilotPawn != nullptr; }

	/** Metres along the route from the home pad. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetRouteDistanceM() const { return RenderState.Distance; }

	/** Metres to the end of the Cruise leg (Cruise), or to the docking stop (other flight modes); negative = no leg. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetDistanceToArrivalM() const;

	/** Seconds until Cruise ends at the current speed (exact on schedule); negative = no leg running. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetSecondsToArrival() const;

	UFUNCTION(BlueprintPure, Category = "Flight")
	const FShipNavLegInfo& GetLegInfo() const { return LegInfo; }

	/** The full smoothed state of this frame (what the exterior is drawn from). */
	const FShipNavNetState& GetRenderState() const { return RenderState; }

	/** Server: the sim state of the last fixed step (the asteroid field's NavRock / NavFieldNow read it). */
	const FShipNavNetState& GetServerSimState() const { return Sim; }

	/** Server (F4 asteroid hits): jolt the ship in Flight: adds yaw and roll rates (deg/s, they decay like any other rate)
	 *  and takes SpeedLossMs off the speed. A jolt takes AUTO off its exact schedule (it steers back by itself). */
	void ApplyHazardJolt(float YawDegS, float RollDegS, float SpeedLossMs, const TCHAR* Why);

	/** Server: what a loose body in the cabin "feels" from the nav motion, ship frame (X nose, Y right, Z up), cm/s^2,
	 *  pointing the way it is pushed (ComputeShipFeltSample on the sim: bank tilt downhill, throttle fore/aft). Zero on
	 *  clients (use GetFeltPushWorldCmS2 there). */
	FVector GetFeltPushShipCmS2() const { return FeltPushShip; }

	// ---- F2 felt motion, any side (this frame's smoothed state; Docs/ShipFlightDamage_Plan.md, "F2 felt motion") ----

	/** The felt push of this frame's render state in world space (cm/s^2, horizontal). Zero outside Flight, before the
	 *  ship is in space and during a scripted roll. Players' drift (UToTheMoonCharacterMovementComponent) reads this. */
	FVector GetFeltPushWorldCmS2() const { return RenderFeltWorld; }

	/** The felt sample of this frame (tilt angles, manoeuvre level). */
	const FShipFeltSample& GetRenderFeltSample() const { return RenderFelt; }

	/** The felt-motion knobs in use (server: the template's; clients: replicated from the server). */
	const FShipFeltMotionTuning& GetFeltTuning() const { return GetTuningAnySide().FeltMotion; }

	/** Camera roll (deg, added to the view) for the cabin tilt: - tilt x CameraRollPerTiltDeg. Cosmetic. */
	float GetCameraFeltRollDeg() const;

	/** Rumble strength (1 = a launch at full burn) for how hard the ship manoeuvres. Cosmetic; AShipInteriorVolume adds it. */
	float GetCameraFeltShake() const;

	// ---- F2 scripted full roll (debug prototype NavRoll) ----

	/** Server: start a scripted full roll (Seconds <= 0: the tuning's ScriptedRollSeconds; Direction +1 right, -1 left).
	 *  Only in Flight, one at a time. Starts 0.3 s from now so clients have the state before it begins. */
	bool StartScriptedRoll(float Seconds, int32 Direction, AActor* RequestedBy);

	/** Server: stop a running scripted roll at once (gravity snaps back). */
	void StopScriptedRoll(const TCHAR* Why);

	/** Any side: the scripted roll angle now (deg), false when none runs. Server time, so every machine agrees. */
	bool GetScriptedRollAngleDeg(float& OutDeg) const;

	/** Any side: true from the moment a roll is requested until it ends (including the 0.3 s lead). */
	bool IsScriptedRollPending() const { return ScriptedRoll.bActive; }

	/** Any side: when the running (or last) roll started and ended (server time), for the server's move validation. */
	const FShipScriptedRollState& GetScriptedRollState() const { return ScriptedRoll; }

	/** Any side: cabin gravity (unit, world) when the ship has rolled RollDeg: down rotated about the ship's nose axis. */
	FVector GetCabinGravityDirection(float RollDeg) const;

	/** Any side: the attitude the exterior is drawn with (the nav attitude plus the scripted roll). */
	FQuat GetDrawAttitude() const;

	/**
	 *  Server (Pillbox P2 shot rewind): the sim pose at a past server time, from a ring of the last RewindRingSeconds of
	 *  fixed steps (30 Hz), linear between the two steps either side: nav position (m), attitude (ship frame -> route
	 *  frame, the scripted roll included, as the asteroid field's hit test poses it), route velocity (m/s). A time outside
	 *  the ring is clamped to its oldest or newest step; across a snap or a mode change the nearer step is used.
	 *  OutTime is the time used. False with no history (not the server, or before the first step).
	 */
	bool GetRewoundPose(double ServerTime, FVector& OutPosition, FQuat& OutAttitude, FVector& OutRouteVelocity, double& OutTime) const;

	/** Server: how far back the rewind ring reaches (s). */
	static constexpr double RewindRingSeconds = 1.2;

	// ---- F7 docking from the docking station (Docs/ShipFlightDamage_Plan.md, "F7 build split and interface") ----
	// Operator frame: X + = the docker's right facing aft = the ship's port side (ThrusterLeft), Y + = up.

	/** Server: Pawn mans the docking station. In BackIn, Bounce or GoAround they take control at once from the current
	 *  motion (also back from AUTO); before the back-in it is stored. False (nothing stored) while the tug has it, the
	 *  berth is refused, or after an AUTO hard dock's contact (the re-latch can't be interrupted). The pawn being
	 *  destroyed clears it. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight|Docking")
	bool SetDockOperator(APawn* Pawn);

	/** Server: the operator stepped away (null = whoever). If they had control the ship holds (controller None). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight|Docking")
	void ClearDockOperator(APawn* Pawn = nullptr);

	/** Server: one packet of docking station input (from UToTheMoonCharacterMovementComponent::ServerShipDockInput, or the
	 *  host directly). Ignored unless From is the operator and has control. Clamped and sanitised. */
	void ReceiveDockInput(APawn* From, const FShipDockInput& Input);

	/** The operator's own machine (client or host): call every frame while LocalOperator mans the station. About 30
	 *  packets/s, sooner when the input jumps, unreliable. False if LocalOperator is not a locally controlled character. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Docking")
	static bool SendDockInput(APawn* LocalOperator, const FShipDockInput& Input);

	/** Server: AUTO takes the back-in now and flies Plan (gameplay's roll). Overrides an operator (who keeps the station
	 *  but not control). Before the back-in the plan waits for the turnaround's end. False while Latched, Tug or Refused,
	 *  or outside Docking. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight|Docking")
	bool StartAutoDocking(const FShipDockAutoPlan& Plan, AActor* By = nullptr);

	/** Server: the berth is closed (the third strike). Any go-around still runs; then AUTO holds at the back-in start and
	 *  nobody can take over. False outside Docking or once Latched. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight|Docking")
	bool RefuseBerth(AActor* By = nullptr);

	/** Server: the safety net (gameplay's 600 s arrival limit). Snaps the ship to the latched pose at the collar from any
	 *  dock phase and fires OnDockLatched once. No contact, no hit, no kick. No-op outside Docking, once Latched, or after
	 *  RefuseBerth. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Flight|Docking")
	void ForceDockLatch();

	/** Server (debug, not in Shipping): jump to 150 m short of the gate at 12 m/s, in the approach. */
	bool DebugJumpToGate();

	/** Server (debug): a bump now at the current motion. Side +1 port pod, -1 starboard pod, 0 the engine bay. */
	bool DebugForceBump(EShipHitSeverity Severity, int32 Side);

	/** Server (debug): set the back-in offset (operator frame, m). */
	bool DebugSetDockOffset(float RightM, float UpM);

	/** Server (debug): hold the operator's input on the server (bHold false: let go). For tests without the station. */
	bool DebugHoldDockInput(bool bHold, const FShipDockInput& Input);

	/** The operator's own client (called by UToTheMoonCharacterMovementComponent::SendShipDockInput): an input that was
	 *  just sent, for the local docking prediction. */
	void RecordLocalDockInput(const FShipDockInput& Input);

	/** The operator's own client: how far ahead of the snapshot the back-in is drawn (s); 0 when not predicting. */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	float GetDockPredictionLeadSeconds() const { return DockPredictionLeadSeconds; }

	/** Any side: where the docking is, and who flies the back-in. */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	EShipDockPhase GetDockPhase() const { return RenderState.Mode == EShipNavMode::Docking ? RenderState.DockPhase : EShipDockPhase::None; }

	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	EShipDockController GetDockController() const { return RenderState.Mode == EShipNavMode::Docking ? RenderState.DockController : EShipDockController::None; }

	/** The pawn manning the docking station (replicated), or null. It may not have control (see GetDockController). */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	APawn* GetDockOperator() const { return DockOperatorPawn; }

	/** Tail to collar along the berth axis (m); -1 outside Turnaround..Latched. */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	float GetDockRangeM() const;

	/** Closing speed toward the berth (m/s, + = in). 0 when not docking. */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	float GetDockClosingSpeedMs() const { return RenderState.Mode == EShipNavMode::Docking ? RenderState.DockClosingMs : 0.0f; }

	/** Offset from the berth axis (m, operator frame). */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	FVector2D GetDockOffsetM() const { return FVector2D(RenderState.Lateral, RenderState.Vertical); }

	/** The docking station's stick (-1..1, operator frame) and lever (m/s closing) as the sim has them (AUTO moves them). */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	FVector2D GetDockStick() const { return FVector2D(RenderState.DockStickRight, RenderState.DockStickUp); }

	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	float GetDockLeverMs() const { return RenderState.DockLeverMs; }

	/** The RCS is coughing right now (engine bay Holed): the stick does nothing. For the cough sound. */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	bool IsDockRcsCoughing() const { return RenderState.Mode == EShipNavMode::Docking && RenderState.bDockCough; }

	/** Metres to the approach gate in the approach; -1 otherwise. */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	float GetDistanceToGateM() const;

	/** The docking knobs in use (thresholds for the lamps and dials). */
	const FShipDockingFlightTuning& GetDockingTuning() const { return GetTuningAnySide().Docking; }

	/** The last touch of the collar (Serial 0 = none yet). */
	UFUNCTION(BlueprintPure, Category = "Flight|Docking")
	const FShipDockContact& GetLastDockContact() const { return LastDockContact; }

	/** Every machine: the docking phase changed (Turnaround start: the PA and the rear door; BackIn start: the hand-off). */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Docking")
	FShipDockPhaseChangedSignature OnDockPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Flight|Docking")
	FShipDockControllerChangedSignature OnDockControllerChanged;

	/** Every machine: a touch of the collar. Physics has already applied a bump's hit, kick and jolt. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Docking")
	FShipDockContactSignature OnDockContact;

	/** Every machine: the latches caught. Start the clamp clunk, the depot swap and Cargo Unload from here. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Docking")
	FShipDockEventSignature OnDockLatched;

	/** Every machine: AUTO's miss was waved off (physics has applied the brake kick). Gameplay: the strike and the lamps. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Docking")
	FShipDockEventSignature OnDockWaveOff;

	/** Server only: a go-around ended at the back-in start and AUTO has no plan. Roll and call StartAutoDocking. */
	FShipDockAutoReadyNative OnDockAutoReady;

	// ---- F7a: damage changes flying (Flight/ShipNavFlyDamage.cpp; Docs/ShipFlightDamage_Plan.md "F7a build split and
	//      interface"). Every machine: the replicated block and the events below. The server's sim applies it. ----

	/** The replicated flying-damage block: pods, pull side, the cap and red line, the cough, the relight, AUTO's weave. */
	UFUNCTION(BlueprintPure, Category = "Flight|Damage")
	const FShipFlyDamageState& GetFlyDamageState() const { return FlyDamage; }

	/** The F7a knobs in use (CapSpeedMs is also in the state). */
	const FShipFlyDamageTuning& GetFlyDamageTuning() const { return GetTuningAnySide().FlyDamage; }

	/** "pull L 2.0 | cap 105 | cough 3.2 s" (empty when nothing is damaged): the nav HUD line has it already. */
	UFUNCTION(BlueprintPure, Category = "Flight|Damage")
	FString BuildFlyDamageSummary() const;

	/** Server: AUTO's scripted weave path right now (bActive false when it is not weaving). The asteroid re-aim reads it. */
	const FShipAutoWeavePath& GetAutoWeavePath() const { return AutoWeavePath; }

	/** Every machine: the engine coughs (bLong = past the red line). Physics has kicked the loose bodies toward the nose.
	 *  Gameplay: the cough-bang, the nozzle puff, the cabin lights dip. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Damage")
	FShipEngineCoughSignature OnEngineCough;

	/** Every machine: the engine caught again after a cough (physics has kicked aft). Also fires when a reseat or a mode
	 *  change ends a cough early. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Damage")
	FShipEngineCatchSignature OnEngineCatch;

	/** Every machine: a pod went from Dented / Broken back to working (bLeft = port). The relight bang, Gibby's line. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Damage")
	FShipThrusterBackOnlineSignature OnThrusterBackOnline;

	/** Every machine: a lamp field of the block changed (pods, pull side, cap, red line, active, AUTO weave). */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Damage")
	FShipFlyDamageChangedSignature OnFlyDamageChanged;

	// ---- Earth launch E1: the taxi (Flight/ShipNavTaxi.cpp; Docs/EarthLaunch_Plan.md, "Taxi") ----
	// Launch starts with off-block (ULaunchSequenceComponent) and the nav enters Taxi when the level has a ground layer
	// (else straight to Ascent, as before). The pilot drives with the same controls as in flight (throttle = speed, yoke
	// left/right = the nose wheel, throttle at zero + yoke pulled back = brake) or AUTO follows the taxi line. Lined up and
	// stopped at the line's end, the nav enters Ascent: the launch sequence's takeoff follows (it polls the sim's mode).

	/** Server: the sim is taxiing now. */
	bool IsTaxiing() const { return Sim.Mode == EShipNavMode::Taxi; }

	/** Server: skip the ground (LaunchNow, debug jumps): Taxi goes to Ascent at once; called before the nav has handled
	 *  the Launch phase, the next Launch goes straight to Ascent. No-op in the air. Why is for the log. */
	void ServerSkipGround(const TCHAR* Why);

	/** Server (debug, tests): start a taxi from the pad now, with no Launch phase (ttm.Taxi start). False unless Parked with
	 *  a taxi line. */
	bool DebugStartTaxi(const TCHAR* Why);

	/** Any side: where the mains are on the field (m, field frame) and the heading (deg, + = right of the gate heading). */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	FVector2D GetGroundPositionM() const { return FVector2D(RenderState.GroundX, RenderState.GroundY); }

	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	float GetGroundHeadingDeg() const { return RenderState.GroundHeadingDeg; }

	/** Any side: the nose wheel's angle (deg, + = right), for the gear and yoke animation. */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	float GetNoseWheelDeg() const { return RenderState.NoseWheelDeg; }

	/** Any side: the taxi brake is on (the BRAKE lamp). */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	bool IsTaxiBraking() const { return RenderState.Mode == EShipNavMode::Taxi && RenderState.TaxiBrake > 0.05f; }

	/** Any side: the nose wheel's offset from the taxi line (m, + = right of it) and how far along it it is (m), for the
	 *  course ball in Taxi (E3). False without a taxi line or outside Taxi. */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	bool GetTaxiLineOffset(float& OutCrossM, float& OutAlongM) const;

	/** The taxi knobs in use. */
	const FShipTaxiTuning& GetTaxiTuning() const { return GetTuningAnySide().Taxi; }

	/** Any side: the takeoff and climb knobs (E4). */
	const FShipTakeoffTuning& GetTakeoffTuning() const { return GetTuningAnySide().Takeoff; }

	// ---- Earth launch E3: the taxi gameplay interface (gameplay -> nav calls, nav -> OnTaxiEvent; Flight/ShipNavTaxi.cpp) ----
	// The nav sets the launch step itself (ULaunchSequenceComponent::SetLaunchStep): Taxi at off-block, HoldShort when it
	// stops at the bar, LineUp once past it (TakeoffRoll from E4).

	/** Server only: a taxi event happened (grass, an edge post, the hold short, lined up). Bind on the server (the
	 *  clearance timer, Gibby Ground's PA lines, the fees). Clients see the results through replicated state. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Taxi")
	FShipTaxiEventSignature OnTaxiEvent;

	/** Any side: how far the nose wheel is along the taxi line (m; the server's track, clients from the render state).
	 *  0 outside Taxi or without a line. */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	float GetTaxiAlongM() const;

	/** Any side: where the hold-short bar is along the taxi line (m, the nose wheel's distance at the bar), or -1 without
	 *  one. */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	float GetHoldShortAlongM() const;

	/** Any side: a wheel is on the grass (replicated in the nav snapshot). */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	bool IsOnGrass() const { return RenderState.Mode == EShipNavMode::Taxi && RenderState.bOnGrass; }

	/** Server: Gibby Ground clears (true) or un-clears the takeoff. AUTO waits at the hold-short bar until it is true;
	 *  crossing the bar without it is an incursion (ETaxiEvent::CrossedHoldShort, Index 0). Reset at each new taxi. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Taxi")
	void SetTakeoffClearance(bool bCleared);

	/** Server: the takeoff is cleared (this taxi). */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	bool HasTakeoffClearance() const { return bTakeoffCleared; }

	/** Server: stopped at the hold-short bar now, waiting (fired StoppedAtHoldShort and not past the bar yet). */
	UFUNCTION(BlueprintPure, Category = "Flight|Taxi")
	bool IsHoldingShort() const { return TaxiStats.bHeldShort && !TaxiStats.bCrossedHoldShort && Sim.Mode == EShipNavMode::Taxi; }

	/** Any side: the edge posts knocked over this mission (indices into AShipExteriorRoot's edge posts; replicated). */
	const TArray<uint16>& GetKnockedEdgePosts() const { return KnockedEdgePosts; }

	// ---- Earth launch E4: the takeoff roll, rotate and the climb (Flight/ShipNavTakeoff.cpp). Events on OnTaxiEvent:
	// RollStarted, RotateSpeed, Rotated (1 in time / 0 late), LiftOff, GearUp, Stall (1 / 0). The nav sets the launch
	// steps TakeoffRoll (the throttle up), Climb (lift-off) and Punch (ClimbPunchAltitudeM); Ascent comes at
	// ClimbTopAltitudeM, where gameplay's takeoff (exterior Space, the booster shake) fires as before. ----

	/** Any side: on the ground or climbing off it (Taxi, TakeoffRoll, Climb). */
	UFUNCTION(BlueprintPure, Category = "Flight|Takeoff")
	bool IsGroundLaunch() const { return (HasServerAuthority() ? Sim : RenderState).IsGroundLaunchMode(); }

	/** Any side: the height of the mains over the runway (m). */
	UFUNCTION(BlueprintPure, Category = "Flight|Takeoff")
	float GetAltitudeM() const { return RenderState.AltitudeM; }

	/** Any side: lined up, waiting for the throttle (the THROTTLE UP lamp). */
	UFUNCTION(BlueprintPure, Category = "Flight|Takeoff")
	bool IsThrottleUpLampOn() const;

	/** Any side: on the runway at rotate speed, still on the wheels (the ROTATE lamp). */
	UFUNCTION(BlueprintPure, Category = "Flight|Takeoff")
	bool IsRotateLampOn() const;

	/** Any side, the climb: -1 too shallow, 0 in the green band, 1 too steep (shudder), 2 stalling; 0 outside the climb.
	 *  From the replicated pitch (the server's stall has hysteresis: GetTakeoffStats().bStalling). */
	UFUNCTION(BlueprintPure, Category = "Flight|Takeoff")
	int32 GetClimbBandState() const;

	/** Any side: the landing gear, 0 = down, 1 = up (from the mode and the altitude: the same on every machine). */
	UFUNCTION(BlueprintPure, Category = "Flight|Takeoff")
	float GetGearRetract() const;

	/** Server: the roll's push and shake x this (1 = normal, 2 = the gyro-off rough ride). Set it before the roll
	 *  (off-block); back to 1 at the mission reset. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Takeoff")
	void SetLaunchRoughness(float Scale);

	/** Server: what happened on the roll and in the climb (logs, tests). */
	struct FShipTakeoffStats
	{
		double StartServerTime = -1.0;	// lined up (TakeoffRoll)
		double RollStartedAt = -1.0;
		double RotateSpeedAt = -1.0;
		double RotatedAt = -1.0;
		double LiftOffAt = -1.0;
		double GearUpAt = -1.0;
		double PunchAt = -1.0;
		double TopAt = -1.0;			// Ascent
		bool bLateRotate = false;
		bool bRollBackstop = false;		// AUTO took the roll (nobody threw the throttle up)
		bool bClimbBackstop = false;	// AUTO took the climb
		bool bStalling = false;
		int32 StallCount = 0;
		float RunwayLeftAtRollM = 0.0f;	// tarmac ahead of the nose wheel when the roll started
		float RolledM = 0.0f;
		float LiftOffSpeedMs = 0.0f;
		float LiftOffRunwayLeftM = 0.0f;
		float MaxGroundPitchDeg = 0.0f;
		float MaxCrossM = 0.0f;			// off the runway centreline on the roll
		float MaxClimbPitchDeg = 0.0f;
		float MaxFeltG = 0.0f;
		float SecondsInBand = 0.0f;
		float SecondsClimbing = 0.0f;
		FVector2D PunchFieldM = FVector2D::ZeroVector;	// the mains over the field at the Punch (the cloud deck)
		FVector2D TopFieldM = FVector2D::ZeroVector;	// and at the top (Ascent)
		FString EndReason;
	};
	const FShipTakeoffStats& GetTakeoffStats() const { return TakeoffStats; }

	/** Any side: the landing gear legs found on the hull (0 in a level without the E2G_ gear). */
	int32 GetLandingGearLegCount() const { return GearLegs.Num(); }

	/** Server: what the current (or last) taxi did, for the logs and the headless test. */
	struct FShipTaxiStats
	{
		double StartServerTime = -1.0;
		double EndServerTime = -1.0;
		float OdometerM = 0.0f;
		float MaxSpeedMs = 0.0f;
		float MaxCrossM = 0.0f;
		float MaxLateralMs2 = 0.0f;
		float MaxBrakeMs2 = 0.0f;
		float LastAlongM = 0.0f;
		float LastCrossM = 0.0f;
		float LastHeadingErrDeg = 0.0f;
		float LastLateralMs2 = 0.0f;
		float LastLongitudinalMs2 = 0.0f;
		bool bBackstop = false;
		/** When the backstop handed the taxi to AUTO for good (server s), and the hard limit after it (s): the time AUTO
		 *  needs for the rest of the line, with slack, plus a minute. Past it the taxi ends (ServerSkipGround). */
		double BackstopAt = -1.0;
		float HardLimitSeconds = 0.0f;
		/** The furthest the nose wheel has been along the line while on it (m): AUTO never heads back behind it. */
		float ProgressM = 0.0f;
		/** The lowest along-the-line distance tracked since the last AUTO on (m), for the test. */
		float MinAlongSinceAutoM = 0.0f;
		/** AUTO is driving back to the line (rejoin), how often it started, and the last rejoin aim point (m along). */
		bool bRejoining = false;
		int32 RejoinCount = 0;
		float RejoinAimAlongM = 0.0f;
		/** The hands-off stray hold is on (StrayHoldCrossM), and how often it engaged. StrayHoldLever: the lever when it
		 *  engaged (the hold lets go when the lever goes up past it, or someone steers). */
		bool bStrayHold = false;
		int32 StrayHoldCount = 0;
		float StrayHoldLever = 0.0f;
		/** E3: on the grass now, how often she went onto it, and the edge posts hit this taxi. */
		bool bOnGrass = false;
		int32 GrassCount = 0;
		int32 PostHits = 0;
		/** E3: stopped at the hold-short bar (once), when, and crossed it (cleared or not). */
		bool bHeldShort = false;
		double HeldShortAt = -1.0;
		bool bCrossedHoldShort = false;
		bool bCrossedUncleared = false;	// a pilot's runway incursion (CrossedHoldShort 0)
		/** E4 fix: AUTO's stop at the bar: steps braking past its gentle limit (a late takeover; the cabin feels it),
		 *  how many hard stops, and an overrun (AUTO could not stop: CrossedHoldShort 2, no incursion) with where it then
		 *  stopped (m along) and when it carried on. */
		bool bAutoHardBraking = false;
		int32 AutoHardStops = 0;
		double LastAutoHardBrakeAt = -100.0;
		float MaxAutoBrakeMs2 = 0.0f;
		bool bAutoOverrun = false;
		double OverrunStoppedAt = -1.0;
		float OverrunStopAlongM = 0.0f;
		bool bOverrunReleased = false;
		/** E3: felt motion on the ground: seam ticks, grass bumps, turn kicks, and the peak felt push (g). */
		int32 SeamTicks = 0;
		int32 GrassBumps = 0;
		int32 TurnKicks = 0;
		float MaxFeltG = 0.0f;
		/** E3: the taxi events fired this taxi, in order ("EnteredGrass, HitEdgePost 3, ..."), for the logs and tests. */
		FString EventLog;
		FString EndReason;
	};
	const FShipTaxiStats& GetTaxiStats() const { return TaxiStats; }

	/** Fires on every machine when AUTO goes on or off (server at once, clients from the replicated state). */
	UPROPERTY(BlueprintAssignable, Category = "Flight")
	FShipNavAutopilotChangedSignature OnAutopilotChanged;

	/** Fires on every machine when the seated pilot changes (null = seat empty). */
	UPROPERTY(BlueprintAssignable, Category = "Flight")
	FShipNavPilotChangedSignature OnPilotChanged;

	/** Fires on every machine at a lane wall bump (clients up to a snapshot late; the speed is 0 there). */
	UPROPERTY(BlueprintAssignable, Category = "Flight")
	FShipNavLaneWallBumpSignature OnLaneWallBump;

	/** Server only (Switch-On S1): the Cruise leg's time limit (LegBackstopMultiplier x the AUTO leg) ended it before the
	 *  ship reached the leg's end. Fires after the asteroid field is passed (UAsteroidFieldComponent::PassFieldAtCruiseLimit)
	 *  and before Cruise advances to the next phase. Bind it to close what the Cruise leg's distance end would close
	 *  (gameplay-coder: the rear-door blowout window). */
	UPROPERTY(BlueprintAssignable, Category = "Flight")
	FShipNavCruiseTimeLimitSignature OnCruiseTimeLimit;

	// ---- HUD and debug ----

	/** The debug HUD line ("Nav AUTO on schedule | 120 m/s thr 50% | lane R 0 U 0 m | ..."); amber when drifting. */
	static FString BuildNavLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	void GetDebugLines(TArray<FString>& OutLines) const;

	/** Server (debug, not in Shipping): Auto <on|off>, Pilot <on|off>, Input <pitch yaw roll throttle | off>, Status.
	 *  Field, FieldStatus, FieldNow, FieldGod and Rock go to UAsteroidFieldComponent. */
	void RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	// ---- Server ----

	bool HasServerAuthority() const;
	double GetServerNow() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	UFUNCTION()
	void HandlePilotDestroyed(AActor* DestroyedActor);

	/** Reads the run type's tuning (template FlightTuning, else defaults). */
	void LoadTuning(EMissionRunType RunType);

	/** Mission reset: parked on the pad, full tank, AUTO on, no leg. */
	void ResetForNewMission();

	void EnterMode(EShipNavMode NewMode, const TCHAR* Why);
	void StartCruiseLeg();
	void StartDockingApproach();
	void DockAtOnce(const TCHAR* Why);

	/** One fixed sim step. */
	void StepSim(float Dt, double Now);
	void StepAscent(float Dt);
	void StepFlight(float Dt, double Now);
	void StepDocking(float Dt, double Now);
	void StepLaneWalls(float Dt, const FVector& RouteVelocity, double Now);
	void UpdateWobble(float Dt);
	FShipPilotInput ComputeAutopilotInput() const;
	bool HasFreshPilotInput(double Now) const;
	float GetAutoThrottle() const;
	float GetAutoFuelBurnPerSecond() const;

	/** Cruise ends: arrival distance, the rail's time, or the backstop. */
	void CheckLegEnd(double Now);

	/** Felt motion from the step that just ran: the continuous push into the interior volume, hard manoeuvre kicks,
	 *  passenger sway. */
	void UpdateFeltMotion(double Now);

	/** Server: ends the scripted roll when its time is up. */
	void UpdateScriptedRoll(double Now);

	/** Any side: the felt sample, world push, camera values of this frame's render state. */
	void UpdateRenderFelt();

	/** Any side: felt motion applies (Flight, out in space). */
	bool IsFeltAllowedAnySide(const FShipNavNetState& State) const;

	const FShipNavTuning& GetTuningAnySide() const { return HasServerAuthority() ? ActiveTuning : ReplicatedTuning; }
	void KickLoose(const FVector& ShipFrameKickCmS, float RandomSpreadCmS, const TCHAR* Why, double Now);
	bool GetShipBasis(FVector& OutForward, FVector& OutRight, FVector& OutUp) const;
	bool IsKickAllowed() const;

	/** Copies the sim into the replicated state (and keeps the previous step for the host's interpolation). */
	void PublishStep();

	void BroadcastAutopilotIfChanged();

	// ---- Any side ----

	void UpdateRenderState(float DeltaTime);
	void UpdateClientRenderState(float DeltaTime);
	EMissionPhase GetCurrentPhase() const;

	UFUNCTION()
	void OnRep_NetState();

	UFUNCTION()
	void OnRep_PilotPawn();

	/** Replicated: the newest step. */
	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FShipNavNetState NetState;

	UPROPERTY(Replicated)
	FShipNavLegInfo LegInfo;

	UPROPERTY(ReplicatedUsing = OnRep_PilotPawn)
	TObjectPtr<APawn> PilotPawn;

	/** F7: the pawn manning the docking station. */
	UPROPERTY(Replicated)
	TObjectPtr<APawn> DockOperatorPawn;

	/** F7: the last touch of the collar; clients fire OnDockContact when its Serial changes. */
	UPROPERTY(ReplicatedUsing = OnRep_LastDockContact)
	FShipDockContact LastDockContact;

	UFUNCTION()
	void OnRep_LastDockContact();

	/** F7a: the flying-damage block (server writes it every step; clients fire the events from it). */
	UPROPERTY(ReplicatedUsing = OnRep_FlyDamage)
	FShipFlyDamageState FlyDamage;

	UFUNCTION()
	void OnRep_FlyDamage();

	/** Earth launch E3: the edge posts knocked over this mission (AShipExteriorRoot's order); every machine swaps them. */
	UPROPERTY(ReplicatedUsing = OnRep_KnockedEdgePosts)
	TArray<uint16> KnockedEdgePosts;

	UFUNCTION()
	void OnRep_KnockedEdgePosts();

	/** The server's tuning (changes once per mission): clients work out the felt motion and camera from it. */
	UPROPERTY(Replicated)
	FShipNavTuning ReplicatedTuning;

	/** The scripted full roll (debug prototype). */
	UPROPERTY(Replicated)
	FShipScriptedRollState ScriptedRoll;

	/** Any side: this frame's smoothed state. */
	FShipNavNetState RenderState;

	/** Any side: this frame's felt sample and its world push. */
	FShipFeltSample RenderFelt;
	FVector RenderFeltWorld = FVector::ZeroVector;

	/** Server: felt motion bookkeeping (passenger sway cooldown, slide state for the log). */
	double LastSwayTime = -100.0;
	bool bFeltLoggedActive = false;
	float FeltPeakG = 0.0f;

	// Server sim
	FShipNavNetState Sim;
	FShipNavNetState SimPrev;
	FShipNavTuning ActiveTuning;
	double StepAccumulator = 0.0;
	bool bAutoWanted = true;
	FRandomStream Random;
	FVector Wobble = FVector::ZeroVector;
	FVector WobbleTarget = FVector::ZeroVector;
	FVector WobbleTimeLeft = FVector::ZeroVector;
	float DriftBiasDegS = 0.0f;
	FShipPilotInput PilotInput;
	double PilotInputServerTime = -1.0;
	bool bDebugInputHeld = false;
	int32 LegPhaseSerial = 0;
	bool bLateralWallContact = false;
	bool bVerticalWallContact = false;
	double LastKickTime = -100.0;
	double LastScrapeJoltTime = -100.0;
	bool bHardManoeuvreArmed = true;
	FVector FeltPushShip = FVector::ZeroVector;

	/** Server: the OUT OF FUEL line was logged for the current dry spell. */
	bool bOutOfFuelAnnounced = false;

	// ---- F7 docking (server; Flight/ShipNavDocking.cpp) ----

	/** AUTO is forced on now (every mode but Flight and the docking approach). */
	bool IsAutoForcedNow() const;

	/** Any side: the lane's half size for State (the docking funnel narrows it toward the gate). */
	void GetLaneHalfSizes(const FShipNavNetState& State, const FShipNavTuning& Tuning, float& OutHalfWidthM, float& OutHalfHeightM) const;

	/** AUTO's throttle in the docking approach: the calm braking profile to the gate. */
	float ComputeDockApproachAutoThrottle() const;

	/** AUTO's acceleration in the docking approach (m/s^2): the braking profile to the gate, flown directly. */
	float ComputeDockApproachAutoAccelMs2() const;

	void ResetDockingState();
	void StepDockApproach(float Dt, double Now);
	void StartDockTurnaround(double Now);
	void StepDockTurnaround(double Now);
	void StartDockBackIn(double Now);
	void StepDockBackIn(float Dt, double Now);
	void StepDockScripted(double Now);
	void StepDockLatched(double Now);
	void BeginDockAutoAttempt();
	FShipDockInput ComputeDockAutoInput(double Now) const;
	void DockContact(double Now);
	void DockBump(EShipDockContactResult Result, EShipHitSeverity Severity, EShipDamageZone Zone, double Now);
	void DockLatch(double Now);
	void DockWaveOff(double Now);
	void StartDockScriptedLeg(float Seconds, const FVector& EndRangeOffsets, double Now);
	void FinishDockGoAround(double Now);
	void WriteDockPose();
	void SetDockPhase(EShipDockPhase NewPhase, const TCHAR* Why);
	void SetDockController(EShipDockController NewController, const TCHAR* Why);
	void KickDockLoose(const FVector& ShipFrameKickCmS, float CameraJolt, const TCHAR* Why);

	/** Any side: fires the docking phase and controller events for a newly seen state. */
	void BroadcastDockStateChanges(const FShipNavNetState& State);

	UFUNCTION()
	void HandleDockOperatorDestroyed(AActor* DestroyedActor);

	double DockArrivalStartTime = 0.0;
	bool bDockApproachTimedOut = false;
	/** The scripted legs (turnaround, bounce, go-around): start time, length, start and end (X = route distance in the
	 *  turnaround, range otherwise; Y lateral, Z vertical) and the start velocity. */
	double DockLegStartTime = 0.0;
	float DockLegSeconds = 1.0f;
	FVector DockLegStartPos = FVector::ZeroVector;
	FVector DockLegStartVel = FVector::ZeroVector;
	FVector DockLegEndPos = FVector::ZeroVector;
	FRotator DockLegStartAttitude = FRotator::ZeroRotator;
	float DockYawSign = 1.0f;
	/** Back-in: tail to collar (m) and the sideways speeds (operator frame, m/s). The offsets are Sim.Lateral / Vertical. */
	float DockRange = 0.0f;
	FVector2D DockOffVel = FVector2D::ZeroVector;
	FVector2D DockStartOffset = FVector2D::ZeroVector;
	FVector2D DockDriftDir = FVector2D(1.0f, 0.0f);
	FShipDockInput DockInput;
	double DockInputTime = -1.0;
	bool bDockLeverNeedsHold = false;
	bool bDockDebugInputHeld = false;
	bool bDockAutoHasPlan = false;
	FShipDockAutoPlan DockAutoPlan;
	FVector2D DockAutoAim = FVector2D::ZeroVector;
	float DockAutoWobblePhase = 0.0f;
	double DockAutoStartTime = 0.0;
	bool bDockHardDockRelatch = false;
	bool bDockRefused = false;
	double DockCoughUntil = -1.0;
	double DockCoughNextRoll = -1.0;
	FVector2D DockLatchStartOffset = FVector2D::ZeroVector;
	double DockLatchTime = 0.0;
	TWeakObjectPtr<APawn> BoundDockOperator;

	/** Any side: what the docking events last reported. */
	EShipDockPhase ShownDockPhase = EShipDockPhase::None;
	EShipDockController ShownDockController = EShipDockController::None;
	uint8 ShownDockContactSerial = 0;

	/** Any side: the docking lines for NavStatus and the debug HUD, and the one-line summary for the nav HUD line. */
	void GetDockDebugLines(TArray<FString>& OutLines) const;
	FString BuildDockSummary() const;

	/** F7 [Decided by Claude, 18 Dec 2026]: the docking operator's own client draws the back-in ahead of the snapshot,
	 *  replaying its own recent inputs on the render state (cosmetic: the server stays authoritative; recomputed every
	 *  frame, so it reconciles to each snapshot by itself). Called at the end of the client's render state update. */
	void ApplyLocalDockPrediction(float DeltaTime);

	struct FLocalDockInputSample
	{
		double ServerTime = 0.0;
		FShipDockInput Input;
	};
	TArray<FLocalDockInputSample> LocalDockInputs;
	float DockPredictionLeadSeconds = 0.0f;
	/** Predicted minus snapshot at the last predicted frame: eased out when the prediction stops (a bump, a hand-off). */
	FVector2D DockPredictionOffsetDelta = FVector2D::ZeroVector;
	float DockPredictionRangeDelta = 0.0f;
	float DockPredictionClosingDelta = 0.0f;

	/** Server, Pillbox P2: the last RewindRingSeconds of sim steps, oldest first (GetRewoundPose). */
	TArray<FShipNavNetState> RewindRing;
	void PushRewindStep();

	// Client interpolation
	TArray<FShipNavNetState> Snapshots;
	double RenderClock = 0.0;
	bool bRenderClockValid = false;

	// ---- Earth launch E1: taxi (server unless noted; Flight/ShipNavTaxi.cpp) ----

	/** Launch may start with a taxi: the tuning allows it and the level has a ground layer and a taxi line. */
	bool CanGroundLaunch() const;
	void StartTaxi(const TCHAR* Why);
	void StepTaxi(float Dt, double Now);
	/** bToRoll: lined up, on to the takeoff roll (else Ascent: the ground skipped). */
	void FinishTaxi(const TCHAR* Why, bool bToRoll = false);
	/** Where the nose wheel is on the line (fills TaxiStats' Last* fields). */
	void UpdateTaxiTrack(const FShipTaxiRoute& Route);
	/** AUTO's nose wheel command (-1..1 of the lock allowed now), throttle lever and brake (0..1). */
	void ComputeTaxiAutoInput(const FShipTaxiRoute& Route, float& OutSteer, float& OutLever, float& OutBrake) const;
	/** Any side: the taxi line (AShipExteriorRoot builds it from the level), or null. */
	const FShipTaxiRoute* GetTaxiRoute() const;
	void GetTaxiDebugLines(TArray<FString>& OutLines) const;

	FShipTaxiStats TaxiStats;
	int32 TaxiRouteHint = -1;
	bool bSkipGroundPending = false;
	/** The yoke takeover: AUTO's nose wheel is held until the pilot's yoke comes back to centre or a short grace runs
	 *  out, so the tap that takes the controls does not swing the nose. */
	bool bTaxiAutoLastStep = false;
	bool bTaxiTakeoverHold = false;
	double TaxiTakeoverAt = -1.0;
	float TaxiTakeoverWheelDeg = 0.0f;
	/** Any side: the projection hint for GetTaxiLineOffset. */
	mutable int32 RenderTaxiRouteHint = -1;

	// ---- Earth launch E3 (server; Flight/ShipNavTaxi.cpp) ----
	void BroadcastTaxiEvent(ETaxiEvent Event, int32 Index, const TCHAR* Why);
	/** Grass, edge posts, the hold-short bar and the launch step, after the move (AlongBefore: the nose wheel's track
	 *  before it). */
	void UpdateTaxiGround(const FShipTaxiRoute& Route, float AlongBefore, double Now);
	/** Felt motion on the ground: the push, seam ticks, grass bumps, the turn kick. */
	void UpdateTaxiFelt(float Dt, double Now);
	/** The wheel contact points on the field (m): nose, left main, right main. */
	void GetTaxiWheelPoints(const FShipNavNetState& State, TArray<FVector2D, TInlineAllocator<4>>& OutPoints) const;
	/** Every machine: the knocked posts drawn down (AShipExteriorRoot). */
	void ApplyKnockedEdgePosts();

	bool bTakeoffCleared = false;
	/** All wheels back on the tarmac since (grass hysteresis), -1 while a wheel is off it. */
	double TaxiOnTarmacSince = -1.0;
	double TaxiNextGrassBumpAt = 0.0;
	float TaxiNextSeamOdometerM = 0.0f;
	bool bTaxiTurnKickArmed = true;
	int32 AppliedKnockedEdgePosts = 0;

	// ---- Earth launch E4 (server; Flight/ShipNavTakeoff.cpp) ----
	void StartTakeoffRoll(const TCHAR* Why);
	void StepTakeoffRoll(float Dt, double Now);
	void StepClimb(float Dt, double Now);
	/** The climb's top (or a skip from the roll or the climb): Ascent. */
	void FinishGroundLaunch(const TCHAR* Why);
	/** The cabin on the roll and in the climb: the push and tilt, the seams, the shake, the sway. */
	void UpdateLaunchFelt(float Dt, double Now);
	/** The pilot's yoke pitch and lever now (AUTO: the caller's), and whether the pilot acts. */
	bool ReadLaunchPilot(double Now, float& OutPitch, float& OutLever) const;
	void SetTakeoffStep(ELaunchStep Step, const TCHAR* Why);

	FShipTakeoffStats TakeoffStats;
	float LaunchRoughness = 1.0f;
	/** The runway centreline the roll holds (field m): through the line-up point along RunwayHeadingDeg. */
	FVector2D RunwayOriginM = FVector2D::ZeroVector;
	float RunwayHeadingDeg = 0.0f;
	float TakeoffNextSeamM = 0.0f;
	double TakeoffNextSeamAt = 0.0;
	double TakeoffNextShudderAt = 0.0;
	double TakeoffShakeRenewAt = 0.0;
	float RunwayEndAlongM = 0.0f;

	/** Any side: the landing gear legs (the E2G_ actors on the hull, found by mesh), folded from GetGearRetract. */
	void UpdateLandingGear(double Now);
	struct FTakeoffGearLeg
	{
		TWeakObjectPtr<AActor> Actor;
		FQuat RestRotation = FQuat::Identity;
		float FoldDeg = 0.0f;	// the relative roll at fully up (toward the centreline; the nose to starboard)
	};
	TArray<FTakeoffGearLeg> GearLegs;
	float AppliedGearRetract = -1.0f;
	double NextGearSearchAt = 0.0;
	int32 GearSearches = 0;

public:
	/** Debug lines for ttm.Taxi status (any side; server adds the stats). */
	void GetTaxiStatusLines(TArray<FString>& OutLines) const { GetTaxiDebugLines(OutLines); }

private:
	/** Any side: what OnAutopilotChanged / OnLaneWallBump last reported (seeded at BeginPlay). */
	bool bShownAutopilot = true;
	uint8 ShownWallBumpCount = 0;

	TWeakObjectPtr<APawn> BoundPilot;

	// ---- F7a damage changes flying (server unless noted; Flight/ShipNavFlyDamage.cpp) ----

	/** This step's flying modifiers (neutral values leave today's flying bit for bit). */
	struct FShipFlyMods
	{
		bool bActive = false;
		/** Smoothed pull (deg/s of yaw, + = right) and net pod share (right minus left, -1..1); the target share is unsmoothed. */
		float PullYawDegS = 0.0f;
		float NetShare = 0.0f;
		float TargetNetShare = 0.0f;
		/** Every turn rate x this (both pods), and turning against the pull x TurnAwayScale. */
		float TurnScale = 1.0f;
		float TurnAwayScale = 1.0f;
		/** The turn rates' response time (s), and the bank hold (1/s; 0 = today's self-level only with the yoke centred). */
		float ResponseSeconds = 0.9f;
		float RollHoldPerSecond = 0.0f;
		bool bCapOn = false;
		float CapSpeedMs = 0.0f;
		float CoughDipMs = 0.0f;
	};

	/** Server: the mods, the cough clock and the replicated block, once per step before the mode's step. */
	void UpdateFlyDamage(float Dt, double Now);
	void ResetFlyDamageState();
	/** Any side: the flying effects can run in State's mode (Flight, the docking approach). */
	static bool IsFlyDamageMode(const FShipNavNetState& State);
	void ScheduleNextCough(double Now, bool bOverRedLine);
	void StartEngineCough(bool bLong, double Now, const TCHAR* Why);
	void EndEngineCough(double Now, bool bCaught, const TCHAR* Why);
	void KickCough(float NoseKickCmS, float CameraJolt, const TCHAR* Why);
	/** The highest real throttle the engine gives now (the cap and the cough's dip), 1 = no limit. */
	float GetFlyDamageThrottleCap(float LeverThrottle, float MinSpeed) const;
	/** AUTO's speed with the cap: the lower of cruise and the cap. */
	float GetAutoCruiseSpeedWithCap() const;
	/** AUTO's extra yaw (feed-forward) and lean against a pulling pod (dynamic AUTO: the docking approach, a jolt). */
	void ApplyFlyDamageToAutopilot(FShipPilotInput& InOut) const;
	/** AUTO's scripted weave: start or stop it for this step; then fly it (bOnRail: the rail sets the distance). */
	void UpdateAutoWeave(double Now);
	void FlyAutoWeaveStep(float Dt, bool bOnRail);
	void StopAutoWeave(const TCHAR* Why, double ResumeAt);
	/** A new path from the ship's pose now (WantShare: the pull it weaves for, 0 = a return path; a rock's jolt swung in). */
	void AnchorAutoWeave(float WantShare, float JoltYawDegS, const TCHAR* Why);
	/** A rock's jolt while AUTO flies its path: the path restarts with the jolt in it (still exact for the re-aim). */
	void JoltAutoWeave(float YawDegS, float RollDegS, const TCHAR* Why);
	/** Any side: fires the F7a events for what changed since the last call. */
	void BroadcastFlyDamageChanges();
	void GetFlyDamageDebugLines(TArray<FString>& OutLines) const;
	/** The FlyDamage, Sputter and FlyDamageOff debug commands. False = not one of them. */
	bool RunFlyDamageDebugCommand(APlayerController* From, const FString& Command, const FString& Arg, TArray<FString>& OutLines);

	FShipFlyMods FlyMods;
	float PodShareLeft = 0.0f;
	float PodShareRight = 0.0f;
	bool bFlyDamageDebugOff = false;
	double CoughEndTime = -1.0;
	/** The running cough came from NavSputter (it runs to its end even without the cap). */
	bool bDebugCough = false;
	FRandomStream FlyRandom;
	FShipAutoWeavePath AutoWeavePath;
	float AutoWeaveNetShare = 0.0f;
	double AutoWeaveResumeTime = -100.0;
	float AutoWeaveRollKickDegS = 0.0f;

	/** Any side: what the F7a events last reported (seeded at BeginPlay; one-shots also need a fresh server stamp, so a
	 *  late joiner replays no old cough or relight). bShownCoughActive: a cough was reported and its catch not yet. */
	FShipFlyDamageState ShownFlyDamage;
	bool bShownCoughActive = false;

	/** Server: AUTO's path changes (+1 each new path; the asteroid field re-aims the crossers ahead on a change). */
	uint16 AutoWeavePathSerial = 0;

public:
	/** Server: the serial of AUTO's current path (changes on every new weave or return path). */
	uint16 GetAutoWeavePathSerial() const { return AutoWeavePathSerial; }

	/** Server: AUTO's path with what the re-aim needs to time the crossers (speed model, the next cough). */
	FShipAutoWeaveAim BuildAutoWeaveAim() const;
};
