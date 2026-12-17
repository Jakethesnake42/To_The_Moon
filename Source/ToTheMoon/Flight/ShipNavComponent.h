// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Mission/MissionTypes.h"
#include "ShipNavComponent.generated.h"

class APawn;
class APlayerController;
class AShipInteriorVolume;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipNavAutopilotChangedSignature, bool, bAutopilotOn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipNavPilotChangedSignature, APawn*, NewPilot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipNavLaneWallBumpSignature, float, SidewaysSpeedMs);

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

	/** AUTO can be switched off now (only in Flight: Ticket check, Cruise, In-flight Events). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	bool CanToggleAutopilot() const { return RenderState.Mode == EShipNavMode::Flight; }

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

	/** Fires on every machine when AUTO goes on or off (server at once, clients from the replicated state). */
	UPROPERTY(BlueprintAssignable, Category = "Flight")
	FShipNavAutopilotChangedSignature OnAutopilotChanged;

	/** Fires on every machine when the seated pilot changes (null = seat empty). */
	UPROPERTY(BlueprintAssignable, Category = "Flight")
	FShipNavPilotChangedSignature OnPilotChanged;

	/** Fires on every machine at a lane wall bump (clients up to a snapshot late; the speed is 0 there). */
	UPROPERTY(BlueprintAssignable, Category = "Flight")
	FShipNavLaneWallBumpSignature OnLaneWallBump;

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
	void StepDocking(double Now);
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

	// Docking approach
	double DockStartServerTime = 0.0;
	float DockStartDistance = 0.0f;
	float DockStartSpeed = 0.0f;
	float DockHoldSpeed = 0.0f;
	/** Extra seconds at DockHoldSpeed before the brake (a far dock stop with the hold speed capped at MaxSpeedMs). */
	float DockHoldSeconds = 0.0f;
	float DockBrakeStartSeconds = 0.5f;
	float DockBrakeEndSeconds = 7.0f;
	FShipNavNetState DockStartState;

	// Client interpolation
	TArray<FShipNavNetState> Snapshots;
	double RenderClock = 0.0;
	bool bRenderClockValid = false;

	/** Any side: what OnAutopilotChanged / OnLaneWallBump last reported (seeded at BeginPlay). */
	bool bShownAutopilot = true;
	uint8 ShownWallBumpCount = 0;

	TWeakObjectPtr<APawn> BoundPilot;
};
