// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "Mission/MissionTypes.h"
#include "PillboxGun.generated.h"

class APillboxTurret;
class APlayerController;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
struct FAsteroidShotQuery;

/** What a pull of the trigger did on the gunner's machine (UPillboxGunComponent::LocalTryFire). */
UENUM(BlueprintType)
enum class EPillboxFireResult : uint8
{
	/** A bolt left (predicted here; the server has the final word). */
	Fired,
	/** Not the seated gunner on this machine. */
	NotGunner,
	/** SAFE: not in space in a flight phase, or docked (play the dry click). */
	Safe,
	/** Overheated: locked until the dial falls back (play the dry click). */
	Overheated,
	/** Between bolts (BoltsPerSecond): nothing, hold the trigger and the next one goes. */
	Cooldown,
	/** The Rock-Buster is not fitted. */
	NotFitted
};

/** Why the server refused a shot (logged and counted; the gunner's client is told nothing: its prediction just misses). */
UENUM()
enum class EPillboxShotRefusal : uint8
{
	None,
	NotGunner,
	Safe,
	Overheated,
	Rate,
	Stale,
	Duplicate,
	Aim,
	NoField
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FPillboxPredictedSparkSignature, int32, RockIndex, FVector, WorldLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPillboxShotFiredSignature, bool, bRightBarrel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPillboxOverheatSignature, bool, bOverheated);

/**
 *  Pillbox P2: the Rock-Buster's gun (Docs/Pillbox_Plan.md sections 4, 5 and 7; Docs/RewardLoop_Plan.md section 12
 *  "P2: the gun"). physics-netcode. A replicated component on APillboxTurret.
 *
 *  Who runs what:
 *  - The gunner's machine: LocalTryFire predicts locally (rate, SAFE, heat) and draws the bolt at once, runs the same shot
 *    test on what it draws (UAsteroidFieldComponent::TraceShot at its nav render time) for the predicted spark, and sends
 *    AToTheMoonPlayerController::ServerPillboxFire (unreliable: a lost shot is a missed shot, never a late one).
 *  - The server: ServerHandleShot checks the seat, SAFE, rate (a token bucket), heat, the shot time (clamped to
 *    RewindMaxSeconds behind now), the sequence (no replays) and the aim (look limits, and near the last aim sent); then
 *    rewinds the ship to the shot time (UShipNavComponent::GetRewoundPose) and runs the same TraceShot. A hit is applied by
 *    the field (UAsteroidFieldComponent::ServerApplyBoltHit: chips, busts, splits, the SAVE bit). Heat lives here.
 *  - Watchers: ShotCounter steps; each step draws a bolt along the turret's played-back aim.
 *  Heat on the gunner's machine is predicted with the same model and pulled back to the server's when they disagree.
 */
UCLASS(ClassGroup = (Ship), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UPillboxGunComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UPillboxGunComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	static UPillboxGunComponent* Get(const UObject* WorldContextObject);

	// ---- Local (the seated gunner's machine): gameplay-coder's API ----

	/**
	 *  The trigger (call it every frame it is held; it fires at BoltsPerSecond). AimDirWorld: the gunner's camera
	 *  forward. Fired: a bolt is drawn here, OnShotFired fires, the predicted heat rises, and OnPredictedSpark fires if this
	 *  machine's shot test meets a rock. Safe / Overheated: play the dry click (once per pull).
	 */
	UFUNCTION(BlueprintCallable, Category = "Pillbox|Gun")
	EPillboxFireResult LocalTryFire(APlayerController* PC, FVector AimDirWorld);

	/** The heat to show on this machine (0..1): predicted on the gunner's machine, the server's elsewhere. */
	UFUNCTION(BlueprintPure, Category = "Pillbox|Gun")
	float GetHeat01() const;

	/** Overheated (the HOT lamp, the steam) as shown on this machine. */
	UFUNCTION(BlueprintPure, Category = "Pillbox|Gun")
	bool IsOverheated() const;

	/** Armed (SAFE lamp off): the server's rule, replicated. */
	UFUNCTION(BlueprintPure, Category = "Pillbox|Gun")
	bool IsArmed() const { return bArmed; }

	/** Seconds until the overheat lock ends (0 if none), on this machine. */
	UFUNCTION(BlueprintPure, Category = "Pillbox|Gun")
	float GetOverheatSecondsLeft() const;

	/** The gunner's machine: its shot test met a rock (the spark at the rock's drawn spot). Cosmetic, a guess: the
	 *  field's OnRockBusted / OnRockChipped are the truth. */
	UPROPERTY(BlueprintAssignable, Category = "Pillbox|Gun")
	FPillboxPredictedSparkSignature OnPredictedSpark;

	/** Every machine: a bolt left a barrel (the gunner's at the trigger, the others when the shot counter steps). */
	UPROPERTY(BlueprintAssignable, Category = "Pillbox|Gun")
	FPillboxShotFiredSignature OnShotFired;

	/** Every machine: the gun overheated (true) or the lock ended (false), once per machine per change. The gunner's
	 *  machine fires it predicted (or on adopting the server's lock while it still runs); a listen host fires it once even
	 *  when its own prediction and the server's lock both change. */
	UPROPERTY(BlueprintAssignable, Category = "Pillbox|Gun")
	FPillboxOverheatSignature OnOverheat;

	// ---- Server ----

	/** A shot from the gunner (the PC's ServerPillboxFire, or the host's own LocalTryFire). AimYawQ / AimPitchQ: the
	 *  camera in the turret frame (FPillboxAimNet quantization). ShotServerTime: the nav render time the gunner drew.
	 *  Returns the refusal (None = taken, hit or miss). */
	EPillboxShotRefusal ServerHandleShot(APlayerController* PC, uint16 Seq, double ShotServerTime, uint16 AimYawQ, uint16 AimPitchQ);

	/** Server debug (Pillbox fire [yaw pitch]): a shot for the seated gunner outside the shot sequence, so the gunner's own
	 *  sequence goes on untouched (every other check as a real shot). */
	EPillboxShotRefusal ServerDebugFire(APlayerController* PC, double ShotServerTime, uint16 AimYawQ, uint16 AimPitchQ);

	/** Server: the armed rule now (in space, flying, not latched). */
	bool ServerComputeArmed() const;

	/** Server debug: PillboxBot on|off (aims and fires itself through ServerHandleShot; no gunner needed). */
	void SetBot(bool bOn);
	bool IsBotOn() const { return bBot; }

	/** Server debug (PillboxHeat <0-100>, gameplay-coder): set the heat; 100 overheats (the lock, as a bolt would). */
	void ServerDebugSetHeat(float Heat01);

	/** Server debug: one line of state, and the counters since the last reset. */
	FString DescribeState() const;
	void ResetStats();

	/** Server stats (tests): shots taken, hits, busts, refusals by kind, seconds overheated, the oldest shot age taken. */
	struct FPillboxGunStats
	{
		int32 Taken = 0;
		int32 Hits = 0;
		int32 Busts = 0;
		int32 Refused[10] = {};
		float OverheatedSeconds = 0.0f;
		float MaxShotAgeS = 0.0f;
		float SumShotAgeS = 0.0f;
		int32 Clamped = 0;
	};
	const FPillboxGunStats& GetStats() const { return Stats; }

	/** Tests: the client's predicted hits (rock index per shot, INDEX_NONE for a predicted miss). */
	int32 GetPredictedHits() const { return PredictedHits; }
	int32 GetPredictedShots() const { return PredictedShots; }

	/** Tests: bolts being drawn on this machine now. */
	int32 GetDrawnBoltCount() const { return Bolts.Num(); }
	/** The server's taken-shot counter as replicated here (wraps at 256; tests tell a shot lost on the way from a miss). */
	uint8 GetServerShotCounter() const { return ShotCounter; }

	/** Tests: the next local shot sequence (a forged send continues the gunner's own, so the real ones after it are new). */
	uint16 TakeLocalSeqForTest() { return ++LocalSeq; }

	/** Tests: OnOverheat and OnShotFired broadcasts on this machine so far, and predicted sparks skipped because the
	 *  shot would reach the server too old to count. */
	int32 GetOverheatEventCount() const { return OverheatEvents; }
	int32 GetShotFiredEventCount() const { return ShotFiredEvents; }
	int32 GetSkippedSparkCount() const { return SkippedSparks; }
	/** Tests: what this machine shows (the steam): the last OnOverheat it fired. */
	bool IsOverheatShown() const { return bShownOverheated; }

	/** The trigger's rate, the same token bucket on both sides (TTMPillboxGunLocal::PillboxGunRateRefill): the gunner's
	 *  machine at BoltsPerSecond, at most this many bolts deep (a held trigger keeps an even 5/s whatever the frame rate;
	 *  a tap after a pause can't come sooner than half a gap); the server at BoltsPerSecond x (1 + RateSlack), RateBurst
	 *  deep, so a gunner keeping to the local rule is never refused while network bunching stays under
	 *  RateBurst - LocalRateBurst bolts. */
	static constexpr float LocalRateBurst = 1.5f;

	/** Builds the shot query for this machine (the eye and aim in the pivot frame, the tuning, this machine's draw
	 *  compression). False without a field or exterior. */
	bool MakeShotQuery(const FVector& AimDirWorld, double ShotServerTime, FAsteroidShotQuery& OutQuery) const;

	/** The aim (world) for turret-frame yaw / pitch. */
	FVector TurretAimToWorld(float YawDeg, float PitchDeg) const;

	// ---- Tuning (the defaults ARE the Data/Milestone5_Rewards.csv Pillbox.* rows of the same names; APillboxTurret
	// applies the rows over them on every machine from TTMRewardsTuning, the server's values replicated) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "0.5"))
	float BoltsPerSecond = 5.0f;

	/** In the ship's frame (m/s, true metres). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "50"))
	float BoltSpeedMs = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "10"))
	float BoltRangeM = 450.0f;

	/** Added to a rock's radius for the shot test (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "0"))
	float AimHelpM = 1.5f;

	/** Bolts a medium takes before it splits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "1"))
	int32 MediumHits = 3;

	/** Heat per bolt (0..1), cooling per second after CoolDelaySeconds without a shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "0"))
	float HeatPerBolt = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "0"))
	float CoolPerSecond = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "0"))
	float CoolDelaySeconds = 0.5f;

	/** At full heat the gun locks this long (s), then comes back at HeatAfterLock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "0"))
	float OverheatLockSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "0", ClampMax = "1"))
	float HeatAfterLock = 0.4f;

	/** The server rewinds a shot at most this far (s); an older shot is clamped to it, one older still by StaleSlackSeconds
	 *  is refused. A shot arrives the nav interpolation delay (0.1 s) + a round trip + a send gap after the moment it
	 *  drew: measured 340-410 ms at 100 ms each way and 537-586 ms at 200 ms each way (2 % loss), so 0.65 s keeps a
	 *  400 ms round trip unclamped (started at 0.4: every 400 ms shot was clamped, and a swerve then cost hits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0"))
	float RewindMaxSeconds = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0"))
	float StaleSlackSeconds = 0.3f;

	/** The gunner's machine: a predicted overheat the server never confirmed (its shots refused or lost) is let go this
	 *  long after the last bolt (s), back to the server's heat, so a refused shot can't leave the gun locked here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0.2"))
	float PredictedLockReleaseSeconds = 1.0f;

	/** A shot's aim must be within this of the last aim the gunner sent (deg; the aim sends are 20 Hz while moving). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "1"))
	float AimToleranceDeg = 30.0f;

	/** The server's rate allowance over BoltsPerSecond (jitter bunches unreliable sends), and the burst it takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0"))
	float RateSlack = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "1"))
	float RateBurst = 3.0f;

	/** PillboxBot: reaction before it engages a new target (s), aim error (deg, each axis, seeded), turn rate (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Bot", meta = (ClampMin = "0"))
	float BotReactionSeconds = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Bot", meta = (ClampMin = "0"))
	float BotAimErrorDeg = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Bot", meta = (ClampMin = "1"))
	float BotTurnRateDegS = 120.0f;

	/** The bolt mesh (SM_Pillbox_Bolt, +X travel) and its size on screen. */
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art")
	TSoftObjectPtr<UStaticMesh> BoltMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Pillbox|Art", meta = (ClampMin = "0.01"))
	float BoltDrawScale = 1.0f;

	/** The bolt leaves the muzzle and joins the eye line over this long (s). */
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art", meta = (ClampMin = "0"))
	float BoltMergeSeconds = 0.08f;

	/** And shrinks away over its last this-many seconds. */
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art", meta = (ClampMin = "0"))
	float BoltFadeSeconds = 0.2f;

protected:

	UFUNCTION()
	void OnRep_ShotCounter();

	UFUNCTION()
	void OnRep_Overheated();

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	APillboxTurret* GetTurret() const;

	/** The heat model (one function for the server and the gunner's prediction). */
	struct FPillboxHeat
	{
		float Heat = 0.0f;
		bool bOverheated = false;
		double LockEndTime = 0.0;
		double LastShotTime = -1000.0;
	};
	static void StepHeat(FPillboxHeat& State, double Now, float DeltaSeconds, float CoolDelay, float CoolRate, float AfterLock, bool& bOutLockEnded);
	void AddShotHeat(FPillboxHeat& State, double Now) const;

	/** A bolt to draw (this machine). Pivot frame; true distance grows at BoltSpeedMs. */
	struct FPillboxBolt
	{
		FVector EyeLocalCm = FVector::ZeroVector;
		FVector DirLocal = FVector::ForwardVector;
		FVector MuzzleLocalCm = FVector::ZeroVector;
		double StartRealTime = 0.0;
		float MaxFlightSeconds = 0.75f;
	};
	TArray<FPillboxBolt> Bolts;
	void AddBolt(const FVector& AimDirWorld, bool bRightBarrel, float MaxFlightSeconds);
	void DrawBolts();

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> BoltIsm;

	// ---- Replicated ----

	UPROPERTY(Replicated)
	uint8 HeatQ = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Overheated)
	bool bOverheatedRep = false;

	UPROPERTY(ReplicatedUsing = OnRep_ShotCounter)
	uint8 ShotCounter = 0;

	UPROPERTY(Replicated)
	bool bArmed = false;

	/** Server: the run's overheat end (server time), replicated so a late joiner and the gunner see the time left. */
	UPROPERTY(Replicated)
	float OverheatEndServerTime = 0.0f;

	// ---- Server ----
	FPillboxHeat ServerHeat;
	float RateTokens = 3.0f;
	double RateLastTime = 0.0;
	uint16 LastSeq = 0;
	bool bSeqValid = false;
	TWeakObjectPtr<APlayerController> SeqOwner;
	FPillboxGunStats Stats;
	bool bServerRightBarrel = false;

	// ---- Local prediction (the gunner's machine) ----
	FPillboxHeat LocalHeat;
	bool bLocalActive = false;
	float LocalRateTokens = LocalRateBurst;
	double LocalRateLastReal = 0.0;
	uint16 LocalSeq = 0;
	bool bLocalRightBarrel = false;
	uint8 ShownShotCounter = 0;
	bool bShotCounterSeen = false;
	/** Shots this machine fired itself and has not seen the counter step for yet (so it does not draw them twice). */
	int32 LocalUnackedShots = 0;
	double LocalLastFireReal = -1000.0;
	bool bShownOverheated = false;
	int32 PredictedHits = 0;
	int32 PredictedShots = 0;
	int32 OverheatEvents = 0;
	int32 ShotFiredEvents = 0;
	int32 SkippedSparks = 0;
	/** ServerDebugFire: the next ServerHandleShot skips the sequence check and leaves the gunner's sequence alone. */
	bool bDebugShotNoSeq = false;

	/** OnOverheat, once per machine per change (the server's and the gunner's prediction both call it on a host). */
	void ShowOverheat(bool bOn);
	/** OnShotFired, counted. */
	void BroadcastShotFired(bool bRightBarrel);

	// ---- PillboxBot (server debug) ----
	bool bBot = false;
	int32 BotTarget = INDEX_NONE;
	double BotTargetSince = 0.0;
	float BotYawDeg = 0.0f;
	float BotPitchDeg = 10.0f;
	double BotNextShotTime = 0.0;
	uint16 BotSeq = 0;
	FRandomStream BotStream;
	void TickBot(float DeltaSeconds);

	double ServerNow() const;
};
