// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "Physics/PassengerPhysicsTypes.h"
#include "Flight/ShipNavTypes.h"
#include "ShipInteriorVolume.generated.h"

class UBoxComponent;
class UArrowComponent;
class UPrimitiveComponent;
class UPhysicalMaterial;
class UCameraShakeBase;
class APlayerController;

/**
 *  Server only: the ship moved (AShipInteriorVolume::OnShipMotionImpulse). For things that are not physics bodies
 *  (passengers) to react to the fake motion. Direction is a horizontal unit vector; Strength is about 0..1:
 *  - LaunchJolt: at each launch jolt. Direction = aft (the way loose things slide at launch; the jolt's own sideways
 *    rattle is not included). Strength = jolt speed / MotionImpulseJoltReferenceCmS (105 = the biggest jolt at
 *    Intensity 1, so 0.33-1 at full burn, less in the ramps; up to 2 with the gyro off).
 *  - DockingBrake: once when the brake starts (Strength = its push vs the launch push, 0.86 by default; x Intensity),
 *    then at each brake jolt (Strength as for LaunchJolt: 0.2-0.57). Direction = toward the nose.
 *  - DockingClunk: KickAllLoose while the brake runs or within ClunkAfterBrakeWindowSeconds of its end. Direction = the
 *    kick's horizontal direction (sideways), Strength = its horizontal speed / MotionImpulseKickReferenceCmS (80 = the
 *    stage 4 clamp clunk = 1.0).
 *  - Kick: any other KickAllLoose (debug ShipClunk, F1 hard manoeuvres and lane wall bumps), same Direction and Strength
 *    as DockingClunk.
 *  - Sway: F2 felt motion (NotifyPassengerSway): a hard bank or throttle push. Direction = downhill, Strength = felt g /
 *    FShipFeltMotionTuning::PassengerSwayG (1 at the threshold). Standing passengers stumble; nobody falls from it.
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnShipMotionImpulse, EShipMotionImpulseKind /*Kind*/, FVector /*Direction*/, float /*Strength*/);

/** Which way a ship shake pushes loose bodies along the ship's long axis. */
UENUM(BlueprintType)
enum class EShipPushDirection : uint8
{
	/** Toward the cargo door end (launch). */
	Aft,
	/** Toward the cockpit end (docking brake). */
	Nose
};

/**
 *  One ship shake: the launch, or (PushDirection Nose) the docking brake. All placeholders; tune on the placed volume
 *  (LaunchShakeTuning, DockingBrakeTuning) and pass that, changing only Intensity / DurationSeconds (gyro off, the
 *  docking timeline's brake length). See AShipInteriorVolume::GetLaunchShakeTuning / GetDockingBrakeTuning.
 */
USTRUCT(BlueprintType)
struct FShipShakeParams
{
	GENERATED_BODY()

	/** Whole shake, ramps included (s). Gyro off: +4. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0"))
	float DurationSeconds = 12.f;

	/** Ignition: everything ramps from 0 to full over this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0"))
	float RampUpSeconds = 2.f;

	/** Taper: everything fades to 0 over the last this-many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0"))
	float RampDownSeconds = 2.f;

	/** Steady push toward the aft (cargo door) end on every loose body, in g (mass independent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0", UIMax="2"))
	float AftAccelG = 0.35f;

	/** Size of a random jolt (velocity change, cm/s) at Intensity 1; each jolt is 0.5x-1.5x this. Mostly sideways. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0"))
	float JoltSpeedCmS = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0.05"))
	float JoltIntervalMinSeconds = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0.05"))
	float JoltIntervalMaxSeconds = 0.7f;

	/** Roughness: multiplies jolts and the camera shake (not the aft push). Gyro off: 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0", UIMax="4"))
	float Intensity = 1.f;

	// ---- Added by physics-netcode (not in the plan's list; defaults are the tuned values) ----

	/** The rumble makes things walk across the deck: this share (0-1) of a loose body's own floor friction (mu x g) is
	 *  added to the aft push, applied at floor level so it adds no tipping. 0.35 g alone never beats crate friction
	 *  (~0.8), so without this nothing slides. Net slide push = AftAccelG - (1 - this) x mu, in g. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0", ClampMax="1.5"))
	float FloorGripRelief = 0.75f;

	/** Top creep speed aft (cm/s): the push fades out over the top 30 % of it. Sets how far loose things travel in a
	 *  shake (about this x 7 s for a crate on open floor; 70 = about 4-5 m). 0 = no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0"))
	float AftMaxSpeedCmS = 70.f;

	/** Upward part of a jolt as a fraction of its size (the "little hop"). High values send crates airborne and tumbling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0", ClampMax="1"))
	float JoltHopRatio = 0.12f;

	/** Fore/aft wobble of a jolt's direction (0 = straight sideways, 1 = up to 45 degrees fore or aft). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake", meta=(ClampMin="0", ClampMax="1"))
	float JoltAftRatio = 0.3f;

	/** Tumble guard on shaken bodies while the ship moves (shake or draft): angular damping (1/s, mass independent).
	 *  Higher = crates rock less and settle flatter; 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Tumble", meta=(ClampMin="0", UIMax="20"))
	float AngularDamping = 4.f;

	/** Tumble guard: spin is capped at this (degrees/s) while the ship moves. A crate can still tip onto its side,
	 *  but not cartwheel. 0 = no cap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Tumble", meta=(ClampMin="0"))
	float MaxAngularSpeedDegS = 120.f;

	/** Camera shake strength at full burn and Intensity 1. Cosmetic only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Camera", meta=(ClampMin="0"))
	float CameraShakeScale = 1.f;

	// ---- Added in stage 4 (Docs/ArrivalUnload_Plan.md) ----

	/** Which way the steady push goes. AftAccelG and AftMaxSpeedCmS are the push and top creep speed in this direction
	 *  (the names date from the launch). StartDockingBrake always uses Nose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake")
	EShipPushDirection PushDirection = EShipPushDirection::Aft;

	/** Knocks count harder while the ship moves (its g-load): a loose crate's hard-impact speed inside the ship is
	 *  multiplied by up to this, following the shake envelope. The slide is capped slow for stability (AftMaxSpeedCmS),
	 *  so without it a launch slide into the door would never dent anything. Held bodies are not scaled (holding a crate
	 *  is a brace). 1 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Damage", meta=(ClampMin="1", UIMax="10"))
	float ImpactSpeedScale = 1.f;
};

/** Draft through an open cargo door. Set on the placed volume; StartDraft only says where the door is. */
USTRUCT(BlueprintType)
struct FShipDraftParams
{
	GENERATED_BODY()

	/** Burst (door pops open): pull toward the doorway in g, for BurstSeconds, then the steady pull. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft", meta=(ClampMin="0", UIMax="3"))
	float BurstAccelG = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft", meta=(ClampMin="0"))
	float BurstSeconds = 3.f;

	/** The lever's jettison burst (the whole hold, each body on its planned path) runs this long instead of BurstSeconds.
	 *  Event blowouts and door pops keep BurstSeconds. 3.5: the Heavy from the hold's far aft corner was out at 2.98 s of a
	 *  3 s burst (headless lever test, 14d design call). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="0.5", UIMax="6"))
	float JettisonBurstSeconds = 3.5f;

	/** Steady pull while the door stays open (g). Under crate friction on its own: it moves things already sliding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft", meta=(ClampMin="0", UIMax="2"))
	float SteadyAccelG = 0.25f;

	/** Pull fades from full at the doorway to FarScale at this distance (cm) and beyond. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft", meta=(ClampMin="1"))
	float RangeCm = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft", meta=(ClampMin="0", ClampMax="1"))
	float FarScale = 0.25f;

	/** Jettison burst (the Express Disembarkation lever, sealed or with the interlock open; not a pop or an event
	 *  blowout): bodies in the hold keep this share of full strength at RangeCm instead of FarScale. 1 = the whole hold
	 *  gets the full burst (design: everything loose in the hold goes out). Bags in the luggage rack are never pulled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="0", ClampMax="1"))
	float HoldBurstFarScale = 1.f;

	/** Same jettison burst, bodies in the hold: this share of each body's own floor friction is cancelled at its base
	 *  (like the launch rumble's FloorGripRelief), so a crate far from the door slides instead of sticking or tipping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="0", UIMax="1.5"))
	float HoldBurstGripRelief = 1.f;

	/** Jettison burst, bodies in the hold: each one plans its own way to the door on a grid of this cell size (cm) over
	 *  the hold floor, around whatever won't move (the hull, the luggage rack, strapped crates), sized to its own
	 *  footprint, then follows it. Smaller = finer gaps found, more overlap queries at the start of the burst. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="10", UIMax="50"))
	float JettisonCellCm = 25.f;

	/** Jettison steering: each body aims at its path this far ahead of itself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="10", UIMax="300"))
	float JettisonLookAheadCm = 80.f;

	/** Jettison burst: the speed bodies are driven to along their path (cm/s). Bodies still hit crew on the way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="100", UIMax="1200"))
	float JettisonMaxSpeedCmS = 700.f;

	/** Jettison burst: the speed a body slows to for a bend in its path (cm/s), so it turns instead of ricocheting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="50", UIMax="700"))
	float JettisonCornerSpeedCmS = 200.f;

	/** Jettison burst: how fast a body's velocity is brought onto its path (s). The pull is capped at BurstAccelG. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="0.02", UIMax="0.5"))
	float JettisonSteerSeconds = 0.12f;

	/** Jettison burst: damping of spin about the vertical (1/s), so a long crate keeps the footprint it planned with. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Hold Burst", meta=(ClampMin="0", UIMax="20"))
	float JettisonYawDamping = 6.f;

	/** How much the pull leans out through the door rather than at its centre (0 = at the centre point). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft", meta=(ClampMin="0", UIMax="3"))
	float OutwardBias = 0.6f;

	/** The pull stops while a body already moves toward the door faster than this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft", meta=(ClampMin="0"))
	float MaxSpeedCmS = 700.f;

	/** Camera shake strength during the burst and the steady draft (cosmetic). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Camera", meta=(ClampMin="0"))
	float CameraBurstScale = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Draft|Camera", meta=(ClampMin="0"))
	float CameraSteadyScale = 0.25f;
};

/** Replicated ship motion: enough for every client to drive the same camera shake from the server's clock. */
USTRUCT()
struct FShipMotionNetState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bShaking = false;

	/** Server world time (AGameStateBase::GetServerWorldTimeSeconds) the shake started. */
	UPROPERTY()
	double ShakeStartServerTime = 0.0;

	UPROPERTY()
	FShipShakeParams Shake;

	UPROPERTY()
	bool bDrafting = false;

	UPROPERTY()
	bool bDraftBurst = false;

	/** The hold was already vented (no air) when this draft started. Stage 9 fix: the Express Disembarkation lever marks the
	 *  hold vented the moment its own burst starts; that vent must not quiet the burst it caused (see IsDraftQuietByVent). */
	UPROPERTY()
	bool bDraftStartVented = false;

	/** This draft's burst is the lever's jettison (latched on its first tick): it runs DraftTuning.JettisonBurstSeconds. */
	UPROPERTY()
	bool bDraftJettison = false;

	UPROPERTY()
	double DraftStartServerTime = 0.0;

	UPROPERTY()
	FVector_NetQuantize10 DraftDoorwayCentre = FVector::ZeroVector;

	UPROPERTY()
	FVector_NetQuantizeNormal DraftOutwardDir = FVector::ForwardVector;

	/** Bumped by every jolt (and PlayCameraJolt); clients kick their camera when it changes. */
	UPROPERTY()
	uint8 JoltCount = 0;

	/** Camera kick size of the latest jolt (1 = a full-size jolt at Intensity 1). */
	UPROPERTY()
	float LastJoltCameraScale = 0.f;
};

/**
 *  The ship's interior and its motion (stage 3c). Place one per ship covering the hold and cockpit, rotated so the
 *  arrow (actor +X) points aft, at the cargo door. Owns ship motion so nobody edits the game state for it.
 *
 *  Server: applies the launch shake (aft push + random jolts), the docking brake (the same toward the nose), the clamp
 *  clunk (KickAllLoose) and the door draft to every loose simulating body whose centre of mass is inside, as
 *  accelerations / velocity changes (mass independent). Secured crates (ACargoCrate::IsSecured) are skipped; held
 *  bodies get HeldBodyScale. Players are never pushed by the volume (F2: players drift through their own predicted input,
 *  UToTheMoonCharacterMovementComponent). Bodies replicate as usual (default physics replication). While the ship moves,
 *  crates' hard impacts count harder (GetImpactSpeedScale).
 *
 *  F2 (Docs/ShipFlightDamage_Plan.md): in flight the nav state feeds its felt push (SetNavFeltMotion: bank tilt downhill,
 *  throttle fore/aft) every sim step; it is applied with the same machinery as the launch push (floor-level grip relief,
 *  smooth speed cap, spin guard) but only above FShipFeltMotionTuning::CalmG, so AUTO flight leaves the hold asleep. The
 *  scripted full roll (debug NavRoll) turns world gravity off on loose bodies inside and pulls them along the rolled cabin
 *  gravity instead, on every machine (the same angle from server time), so replicated copies do not fight it.
 *
 *  Every machine: a camera shake on each local player, driven by the replicated shake / draft state and the server
 *  clock, so all screens shake together within a ping. Cosmetic only (view offset, never the control rotation).
 *
 *  Gameplay code (Preflight/ShipMotionBridge) uses only the functions under "Plan API".
 */
UCLASS()
class TOTHEMOON_API AShipInteriorVolume : public AActor
{
	GENERATED_BODY()

public:
	AShipInteriorVolume();

	// ---- Plan API (Docs/PreflightChecks_Plan.md, Work split) ----

	/** The ship volume in WorldContextObject's world, or null. Any side. */
	UFUNCTION(BlueprintPure, Category="Ship", meta=(WorldContext="WorldContextObject"))
	static AShipInteriorVolume* Get(const UObject* WorldContextObject);

	/** Is WorldPoint inside the ship? Any side. */
	UFUNCTION(BlueprintPure, Category="Ship")
	bool ContainsPoint(const FVector& WorldPoint) const;

	/** Unit vector toward the aft (cargo door) end, horizontal. Any side. */
	UFUNCTION(BlueprintPure, Category="Ship")
	FVector GetAftDirection() const;

	/** Server: start (or restart) the launch shake. Ends by itself after Params.DurationSeconds. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void StartLaunchShake(const FShipShakeParams& Params);

	/** Server: stop the shake now. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void StopShake();

	/** Server: air rushes out of the doorway (DoorwayCentre, OutwardDir = out of the ship). bBurst: strong for
	 *  DraftTuning.BurstSeconds first, then the steady pull; otherwise the steady pull only. Runs until StopDraft. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void StartDraft(const FVector& DoorwayCentre, const FVector& OutwardDir, bool bBurst);

	/** Server: the door is shut, the draft stops. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void StopDraft();

	/** Server: velocity change (cm/s, mass independent) on Prop's root body. Ignored for secured crates and non-simulating
	 *  bodies; clamped to MaxKickSpeedCmS. Works anywhere in the world, not only inside the volume. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void KickActor(AActor* Prop, const FVector& DeltaVelocityCmS);

	/** Server: stop shake and draft (mission restart). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void ResetMotion();

	// ---- Plan API, stage 4 (Docs/ArrivalUnload_Plan.md, Work split) ----

	/** Server: start (or restart) the docking brake: the launch shake's machinery pushing toward the nose (same floor-level
	 *  grip relief, smooth speed cap, jolts, spin guard and camera rumble on every screen). Params.PushDirection is forced
	 *  to Nose. Pass GetDockingBrakeTuning(), changing DurationSeconds / Intensity if needed. Ends by itself; StopShake
	 *  or ResetMotion end it early. Replaces a running launch shake. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void StartDockingBrake(const FShipShakeParams& Params);

	/** Server: one velocity change on every loose body in the ship (the docking clamp's clunk): DeltaVelocityCmS plus a
	 *  random extra of up to RandomSpreadCmS per body (mostly horizontal). Secured bodies are skipped, held ones get
	 *  HeldBodyScale; each kick is clamped to MaxKickSpeedCmS (logged). Also a camera jolt on every screen
	 *  (KickAllCameraJolt; a PlayCameraJolt right after overrides its size) and, for KickImpactWindowSeconds, harder
	 *  counted knocks (KickImpactSpeedScale). Use GetSideDirection / GetNoseDirection to aim it. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void KickAllLoose(const FVector& DeltaVelocityCmS, float RandomSpreadCmS);

	/** Server: KickAllLoose with the passengers' impulse kind given (F4 asteroids: RockHit, NearMiss) and its own camera
	 *  jolt (0 = none) instead of KickAllCameraJolt. A NearMiss does not open the harder-knock window. */
	void KickAllLooseAs(EShipMotionImpulseKind Kind, const FVector& DeltaVelocityCmS, float RandomSpreadCmS, float CameraJolt);

	/** The docking brake tuned on this volume (PushDirection Nose). Copy it, change DurationSeconds if the timeline
	 *  needs, pass to StartDockingBrake. */
	UFUNCTION(BlueprintPure, Category="Ship")
	FShipShakeParams GetDockingBrakeTuning() const { return DockingBrakeTuning; }

	/** Unit vector toward the nose (cockpit) end, horizontal: -GetAftDirection(). Any side. */
	UFUNCTION(BlueprintPure, Category="Ship")
	FVector GetNoseDirection() const { return -GetAftDirection(); }

	/** Unit vector across the ship (horizontal, right of the aft direction when looking aft from above). Any side. */
	UFUNCTION(BlueprintPure, Category="Ship")
	FVector GetSideDirection() const;

	/** True while the docking brake runs (a shake with PushDirection Nose). Any side (replicated). */
	UFUNCTION(BlueprintPure, Category="Ship")
	bool IsDockingBraking() const { return NetState.bShaking && NetState.Shake.PushDirection == EShipPushDirection::Nose; }

	/** Server: how much harder a knock on Body counts right now (>= 1): the running shake's ImpactSpeedScale (with its
	 *  envelope) or the KickAllLoose window, for loose, unheld bodies whose centre of mass is inside. Read by ACargoCrate. */
	float GetImpactSpeedScale(const UPrimitiveComponent* Body) const;

	/** How much of a knock's linear closing speed the scale above applies to (cm/s); the rest counts once. Any side. */
	float GetImpactScaleMaxClosingCmS() const { return ImpactScaleMaxClosingCmS; }

	// ---- Extras (optional for gameplay code) ----

	/** The shake tuned on this volume. Copy it, change Intensity / DurationSeconds for gyro off, pass to StartLaunchShake. */
	UFUNCTION(BlueprintPure, Category="Ship")
	FShipShakeParams GetLaunchShakeTuning() const { return LaunchShakeTuning; }

	/** Server: one camera jolt on every screen (hose rip, door bang). 1 = a full-size launch jolt. Cosmetic. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void PlayCameraJolt(float Strength = 1.f);

	UFUNCTION(BlueprintPure, Category="Ship")
	bool IsShaking() const { return NetState.bShaking; }

	UFUNCTION(BlueprintPure, Category="Ship")
	bool IsDrafting() const { return NetState.bDrafting; }

	// ---- Passengers (Docs/PassengerRuns_Plan.md, Decision 6) ----

	/** Server only: fires at each launch jolt, at the docking brake's start and jolts, and on KickAllLoose (clunk). See
	 *  FOnShipMotionImpulse for Direction and Strength. Characters are never pushed by the volume: listeners move them. */
	FOnShipMotionImpulse OnShipMotionImpulse;

	// ---- F2 felt motion (physics-netcode; UShipNavComponent calls these) ----

	/** Server: the nav's felt push for this step (world, horizontal, cm/s^2) and its knobs. UShipNavComponent calls it
	 *  every sim step (30 Hz); zero stops it, and a value older than 0.25 s counts as zero. Applied every frame to loose
	 *  bodies inside: nothing under Tuning.CalmG (bodies sleep), above it the push (TipShare at the centre of mass, the
	 *  rest at floor level) plus floor grip relief rising to full at Tuning.FullSlideG, faded out toward
	 *  Tuning.MaxSlideSpeedCmS. A body whose friction the push cannot beat is left alone (asleep). Strapped crates and the
	 *  clamped cart are skipped (secured); held bodies get HeldBodyScale. */
	void SetNavFeltMotion(const FVector& WorldPushCmS2, const FShipFeltMotionTuning& Tuning);

	/** Server: standing passengers stumble along WorldDirection (OnShipMotionImpulse, kind Sway). Strength ~ 1 at the
	 *  threshold. */
	void NotifyPassengerSway(const FVector& WorldDirection, float Strength);

	/** Server: the felt push applied this frame (cm/s^2, world; zero when calm or stale) and how hard it slides (0..1). */
	FVector GetActiveNavFeltPush() const;
	float GetNavFeltSlideFactor() const;

	// ---- Stage 17 V3: the ship comes to rest (physics-netcode) ----

	/** Server: the ship stops being felt, with no jolt (V3 all-dead end; UShipNavComponent starts it by itself on any jump
	 *  to a docked phase out of flight, the F7D.5b berth refusal included). For Seconds (<= 0: CalmSeconds), extending a
	 *  calm already running: every KickAllLoose / KickAllLooseAs, OnShipMotionImpulse (so no limp body, passenger or crate
	 *  is shoved) and camera jolt is dropped (one log line counts them); a running launch shake or docking brake stops;
	 *  the nav felt push fades out over CalmFadeSeconds; loose bodies and limp crew bodies (no controller) faster than
	 *  CalmMaxSpeedCmS are eased down to it (never sped up). The door draft is left alone (it is not ship motion). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Ship")
	void BeginShipCalm(float Seconds, FName Why);

	/** Server: the calm is running. */
	UFUNCTION(BlueprintPure, Category="Ship")
	bool IsShipCalm() const;

	/** Centre of the volume's aft face (debug draft doorway). */
	FVector GetAftFaceCentre() const;

	/** Server: loose (simulating, not secured) root bodies whose centre of mass is inside. Query, not cached. */
	void GatherLooseBodies(TArray<UPrimitiveComponent*>& OutBodies) const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The interior. Scale or set the extent to cover hold and cockpit. No collision; queries only. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Ship")
	TObjectPtr<UBoxComponent> Box;

#if WITH_EDITORONLY_DATA
	/** Points aft (at the cargo door). */
	UPROPERTY(VisibleAnywhere, Category="Ship")
	TObjectPtr<UArrowComponent> AftArrow;
#endif

	/** The launch shake for this ship (see GetLaunchShakeTuning). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning")
	FShipShakeParams LaunchShakeTuning;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning")
	FShipDraftParams DraftTuning;

	/** The docking brake for this ship (see GetDockingBrakeTuning). PushDirection is always treated as Nose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning")
	FShipShakeParams DockingBrakeTuning;

	/** KickAllLoose (the clamp clunk): camera jolt on every screen, 1 = a full-size launch jolt. 0 = none. Cosmetic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning", meta=(ClampMin="0", UIMax="5"))
	float KickAllCameraJolt = 2.5f;

	/** KickAllLoose: knocks on loose bodies in the ship count this much harder for KickImpactWindowSeconds after (the
	 *  clamp's shock through the hull). 1 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning", meta=(ClampMin="1", UIMax="10"))
	float KickImpactSpeedScale = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning", meta=(ClampMin="0", UIMax="5"))
	float KickImpactWindowSeconds = 1.f;

	/** The ship-motion multiplier (ImpactSpeedScale, KickImpactSpeedScale) only applies to this much of a knock's linear
	 *  closing speed (cm/s): about the creep plus a jolt, what the ship's motion itself causes. A faster hit (the runaway
	 *  cart, a throw) and a rocking crate's spin count once, unscaled. Without the cap a Standard crate rocking at the
	 *  spin cap logged 1182 cm/s in a launch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning", meta=(ClampMin="0"))
	float ImpactScaleMaxClosingCmS = 100.f;

	/** Held bodies get this share of the shake, jolts and draft (the holder's spring fights it anyway). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Tuning", meta=(ClampMin="0", ClampMax="1"))
	float HeldBodyScale = 0.3f;

	/** OnShipMotionImpulse: a jolt of this speed (cm/s) has Strength 1. Default 105 = the biggest launch jolt at Intensity 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Passengers", meta=(ClampMin="1"))
	float MotionImpulseJoltReferenceCmS = 105.f;

	/** OnShipMotionImpulse: a KickAllLoose of this horizontal speed (cm/s) has Strength 1. Default 80 = the clamp clunk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Passengers", meta=(ClampMin="1"))
	float MotionImpulseKickReferenceCmS = 80.f;

	/** A KickAllLoose up to this long (s) after the docking brake ends is a DockingClunk (else a Kick). The stage 4
	 *  timeline brakes T+0.5..T+7 and clunks at T+8. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Passengers", meta=(ClampMin="0"))
	float ClunkAfterBrakeWindowSeconds = 3.f;

	/** Stability: one jolt is clamped (and logged) to this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety", meta=(ClampMin="0"))
	float MaxJoltSpeedCmS = 400.f;

	/** Stability: KickActor is clamped (and logged) to this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety", meta=(ClampMin="0"))
	float MaxKickSpeedCmS = 800.f;

	/** Stability: at most this many bodies are pushed (the nearest to the volume centre win; logged once). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety", meta=(ClampMin="1"))
	int32 MaxPushedBodies = 64;

	/** Stability net (server): watch loose bodies in the ship and put one back when it sinks into the hull or falls
	 *  through it (F2 test: a carry-on bag on the thin luggage rack plate was pushed through the floor and fell to
	 *  z -13,000). A body is put back where it last rested (or, the second time within 10 s, on the floor in the middle of
	 *  the cabin), once per incident, with one log line. Bodies stuck in the hull are also left out of the ship pushes
	 *  and kicks so the push does not drive them further in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety")
	bool bLooseBodyGuard = true;

	/** Loose body guard: how often it looks (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety", meta=(ClampMin="0.05", EditCondition="bLooseBodyGuard"))
	float LooseGuardIntervalSeconds = 0.2f;

	/** Loose body guard: a box-shaped body whose shape, shrunk by EmbeddedProbeInsetCm, still overlaps the hull (world
	 *  static geometry) is stuck in it; stuck for this long (s) and it is put back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety", meta=(ClampMin="0.05", EditCondition="bLooseBodyGuard"))
	float EmbeddedRescueSeconds = 0.4f;

	/** Loose body guard: resting contacts sink a fraction of a cm; deeper than this (cm) counts as stuck. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety", meta=(ClampMin="0.5", EditCondition="bLooseBodyGuard"))
	float EmbeddedProbeInsetCm = 2.f;

	/** Loose body guard: a body whose centre is this far (cm) below the bottom of the volume, under the cabin, fell
	 *  through (also caught when it leaves the volume through static geometry). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Safety", meta=(ClampMin="0", EditCondition="bLooseBodyGuard"))
	float BelowFloorRescueCm = 100.f;

	/** V3 calm (BeginShipCalm): how long it lasts when the caller gives no time (s). Covers the jump, the docked snap
	 *  and bodies settling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Calm", meta=(ClampMin="0.5", UIMax="15"))
	float CalmSeconds = 4.f;

	/** V3 calm: the nav felt push (bank tilt, throttle) fades to nothing over this long (s), so sliding crates ease off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Calm", meta=(ClampMin="0", UIMax="3"))
	float CalmFadeSeconds = 1.f;

	/** V3 calm: loose bodies and limp crew faster than this (cm/s) are eased down to it. 0 = no speed cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Calm", meta=(ClampMin="0", UIMax="600"))
	float CalmMaxSpeedCmS = 150.f;

	/** V3 calm: the speed above the cap halves about every this long (s); small = a firmer stop, never a snap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Calm", meta=(ClampMin="0.02", UIMax="1"))
	float CalmEaseSeconds = 0.2f;

	/** V3 calm: spin faster than this (deg/s) is eased down the same way. 0 = no spin cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Calm", meta=(ClampMin="0", UIMax="720"))
	float CalmMaxSpinDegS = 180.f;

	/** Camera shake played on each local player (cosmetic). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Camera")
	TSubclassOf<UCameraShakeBase> CameraShakeClass;

	/** Extra camera kick per jolt, on top of the rumble, as a share of a full-size jolt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Camera", meta=(ClampMin="0"))
	float CameraJoltKickScale = 0.7f;

	/** A camera kick fades out over this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship|Camera", meta=(ClampMin="0.05"))
	float CameraJoltDecaySeconds = 0.3f;

	UPROPERTY(Replicated)
	FShipMotionNetState NetState;

private:
	/** Server clock on any side (the game state's replicated server time; world time if there is none). */
	double GetMotionTime() const;

	/** KickAllLoose / KickAllLooseAs: ForcedKind null = DockingClunk or Kick by timing. */
	void KickAllLooseInternal(const FVector& DeltaVelocityCmS, float RandomSpreadCmS, const EShipMotionImpulseKind* ForcedKind, float CameraJolt);

	/** 0..1 shake strength at Elapsed seconds into Params (ramps up, holds, tapers). */
	static float ComputeShakeEnvelope(const FShipShakeParams& Params, double Elapsed);

	/** Server: push loose bodies for this frame (shake, jolts, draft). */
	void ServerTickMotion(float DeltaSeconds);

	/** Server: refresh the cached body list (overlap query). */
	void RefreshBodies();

	/** Every machine: start / scale / stop the camera shake on local players. */
	void UpdateLocalCameraShakes(float DeltaSeconds);

	/** Camera shake strength the replicated state asks for right now (rumble + draft, no jolt kick). */
	float ComputeCameraScale(double Now) const;

	/** Every machine: the draft is quiet because the hold has no air: vented before the draft started, or vented and past
	 *  the draft's burst (a vent that came with the burst itself, the lever's, keeps the burst blowing). */
	bool IsDraftQuietByVent(double Now) const;

	/** Server: cached loose-body candidates (refreshed at 10 Hz while anything is active). */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> CachedBodies;
	double NextBodyRefreshTime = 0.0;
	double NextJoltTime = 0.0;
	/** Last draft state logged: quiet because the hold is vented by the airlock cycle (ship layout pass). */
	bool bLoggedDraftVented = false;

	/** Server: the current draft has logged its jettison (whole-hold) burst line. */
	bool bLoggedDraftJettison = false;

	/** Server: a jettison burst is running now (the lever's burst phase, UInFlightEventComponent::IsJettisonSource). */
	bool IsJettisonBurstNow() const;

	/** How long this draft's burst runs: DraftTuning.JettisonBurstSeconds for the lever's jettison, else BurstSeconds. */
	float GetDraftBurstSeconds() const;

	/** Server, jettison burst: one body's planned way out (flat world points, the first its centre when planned, the last
	 *  outside the door), and how it is following it. */
	struct FJettisonPath
	{
		TArray<FVector> Points;
		/** The segment it is on (Points[Segment] to Points[Segment + 1]). */
		int32 Segment = 0;
		double PlannedAt = -1000.0;
		double SlowSince = -1.0;
		int32 Plans = 0;
		/** The heading (deg) the path was planned for; the steering holds it (the footprint fits the gaps at that yaw). */
		float PlanYaw = 0.f;
		bool bHoldYaw = false;
		/** A manoeuvre (cells x headings): a heading (deg, unwrapped) for each of Points; empty for one-heading paths. */
		TArray<float> PointYaws;
		bool bNoPath = false;
		/** Wedged (no motion under the full pull): it slides on JettisonSlipperyMaterial until it has moved
		 *  ShipVolumeJettisonSlipperyFreeCm from SlipperyFrom; PreviousMaterial is its own override, put back then. */
		bool bSlippery = false;
		FVector SlipperyFrom = FVector::ZeroVector;
		TWeakObjectPtr<UPhysicalMaterial> PreviousMaterial;
		/** Seconds it has waited for each long body turning ahead of it (capped: ShipVolumeJettisonYieldMaxSeconds). */
		TMap<TWeakObjectPtr<const UPrimitiveComponent>, float> YieldWaited;
		double LastYieldAt = -1.0;
	};
	TMap<TWeakObjectPtr<UPrimitiveComponent>, FJettisonPath> JettisonPaths;

	/** Server: grid search (A*) from Body's centre to past the door plane, each cell tested with Body's own footprint
	 *  against what won't move. Tries its current heading, then turned lengthwise to the door, then a little narrower.
	 *  False if there is no way out. */
	bool PlanJettisonPath(const UPrimitiveComponent* Body, const FVector& Doorway, const FVector& Outward, FJettisonPath& Path);

	/** Server: Body's jettison pull this frame: follow its path at a speed it can turn at, its velocity brought onto the
	 *  path (no ricochet). Adds to Accel (centre of mass), BaseAccel (floor friction relief) and TorqueAccel (holds the
	 *  planned heading), all accelerations. MaxAccel = the burst's strength (cm/s2). */
	void SteerJettison(UPrimitiveComponent* Body, const FVector& Centre, const FVector& Velocity, const FVector& Doorway,
		const FVector& Outward, float MaxAccel, double Now, FVector& Accel, FVector& BaseAccel, FVector& TorqueAccel);

	/** Server: end of a jettison burst: one summary line, paths dropped. */
	void EndJettisonPaths(const TCHAR* Why);

	/** Server: Body is wedged under the jettison pull (pinched between the hull floor and the luggage rack's base, 120 Hz):
	 *  it slides on a nearly frictionless material until it has moved clear. SetJettisonSlippery(false) puts its own back. */
	void SetJettisonSlippery(UPrimitiveComponent* Body, FJettisonPath& Path, bool bSlippery, const TCHAR* Why);

	/** Server: the nearly frictionless material for wedged jettison bodies (made on first use). */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> JettisonSlipperyMaterial;

	/** Server, jettison stats for the summary line, and the per-frame plan budget (a plan is up to ~1500 overlaps). */
	int32 JettisonPlansThisFrame = 0;
	int32 JettisonPlanTotal = 0;
	int32 JettisonNoPathTotal = 0;
	double JettisonPlanMaxMs = 0.0;
	double JettisonPlanTotalMs = 0.0;
	bool bLoggedBodyCap = false;

	/** Server: most bodies pushed in one frame during the current shake/draft (for the stop log). */
	int32 PeakPushedBodies = 0;

	/** Server: how often the spin cap fired during the current shake (for the stop log). */
	int32 SpinClampCount = 0;

	/** Server: start any shake (launch or brake) from Params as given; Label is for the log. */
	void StartShakeInternal(const FShipShakeParams& Params, const TCHAR* Label);

	/** Server: motion-clock time the docking brake last ran (DockingClunk vs Kick). */
	double LastDockingBrakeTime = -1000.0;

	/** Server: broadcast OnShipMotionImpulse (logged at Verbose). */
	void BroadcastMotionImpulse(EShipMotionImpulseKind Kind, const FVector& Direction, float Strength);

	/** Server: the KickAllLoose harder-knock window (motion clock) and its scale. */
	double KickImpactUntilTime = -1.0;
	float ActiveKickImpactScale = 1.f;

	/** Every machine: camera shake instance per local player. */
	struct FLocalShake
	{
		TWeakObjectPtr<APlayerController> Controller;
		TWeakObjectPtr<UCameraShakeBase> Instance;
	};
	TArray<FLocalShake> LocalShakes;

	/** Every machine: jolt camera kick (decays), and the jolt count last seen (-1 = none yet: no kick on join). */
	float CameraKick = 0.f;
	int32 LastSeenJoltCount = -1;

	// ---- F2 felt motion (server) ----

	/** The nav's latest felt push (world cm/s^2), its knobs and when it came (motion clock). */
	FVector NavFeltPush = FVector::ZeroVector;
	FShipFeltMotionTuning NavFeltTuning;
	double NavFeltTime = -1000.0;

	/** Bodies the felt push moved in the last frame, and the most in one frame since it started (log). */
	int32 NavFeltPushedBodies = 0;
	int32 NavFeltPeakBodies = 0;
	bool bNavFeltWasActive = false;

	// ---- V3 calm (server) ----

	/** Motion clock: when the calm started and ends (-1 = none). */
	double CalmStartTime = -1000.0;
	double CalmUntilTime = -1.0;
	/** What the calm dropped and eased (logged when it ends). */
	int32 CalmDroppedKicks = 0;
	int32 CalmDroppedImpulses = 0;
	int32 CalmDroppedJolts = 0;
	int32 CalmEasedBodies = 0;
	float CalmFastestCmS = 0.f;
	FName CalmWhy = NAME_None;
	/** Server tick: ease fast bodies and limp crew while the calm runs; log its end once. */
	void ServerTickCalm(float DeltaSeconds, double Now);

	// ---- F2 scripted full roll (every machine) ----

	/** Every machine: pull loose bodies inside along the rolled cabin gravity while the nav's scripted roll runs. */
	void TickScriptedRollGravity(float DeltaSeconds);

	/** Every machine: world gravity back on for every body the roll turned it off for. */
	void RestoreRollGravity();

	/** Bodies whose world gravity the roll switched off (restored when the roll ends or they leave the ship). */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> RollGravityBodies;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> RollCandidates;
	double NextRollRefreshTime = 0.0;

	// ---- Loose body guard (server; see bLooseBodyGuard) ----

	struct FLooseBodyGuard
	{
		/** Where it last rested inside, not stuck (body = actor transform: loose bodies are their actor's root). */
		FTransform SafeTransform = FTransform::Identity;
		bool bHasSafe = false;

		/** Centre of mass at the last look while inside, and when that was (motion clock). */
		FVector LastInsideCom = FVector::ZeroVector;
		double LastSeenInside = -1000.0;

		/** Stuck in the hull now, and since when (-1 = not stuck). */
		bool bEmbedded = false;
		double EmbeddedSince = -1.0;

		/** Seen outside since it was last inside (its way out was already checked). */
		bool bOutside = false;

		double LastRescueTime = -1000.0;
		int32 RecentRescues = 0;
		int32 TotalRescues = 0;
	};

	/** Server: one look (rate limited by LooseGuardIntervalSeconds). Runs whatever the ship does, except in a scripted roll. */
	void TickLooseBodyGuard(double Now);

	/** Server: is a box-shaped Body deeper than EmbeddedProbeInsetCm in world static geometry? (Other shapes: never.) */
	bool ProbeBodyEmbedded(const UPrimitiveComponent* Body) const;

	/** Server: the guard's last look found Body stuck in the hull (pushes and kicks leave it alone). */
	bool IsGuardEmbedded(const UPrimitiveComponent* Body) const;

	/** Server: put Body back inside (last rest spot, or the cabin floor in the middle when that keeps failing); logs. */
	void RescueLooseBody(UPrimitiveComponent* Body, FLooseBodyGuard& Guard, const TCHAR* Why, double Now);

	/** Server: where a rescue puts Body (bUseSafe: its last rest spot, else the floor under the volume centre), lifted
	 *  clear of anything already there. */
	FTransform FindRescueTransform(const UPrimitiveComponent* Body, const FLooseBodyGuard& Guard, bool bUseSafe) const;

	TMap<TWeakObjectPtr<UPrimitiveComponent>, FLooseBodyGuard> GuardedBodies;
	double NextGuardTime = 0.0;
	int32 GuardRescueCount = 0;
};
