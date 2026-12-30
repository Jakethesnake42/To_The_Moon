// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "Flight/ShipNavTypes.h"
#include "Mission/MissionTypes.h"
#include "AsteroidFieldComponent.generated.h"

class AAsteroidFieldActor;
class APlayerController;
class UShipNavComponent;
class USoundBase;
struct FShipNavLegInfo;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAsteroidFieldStateChangedSignature, EAsteroidFieldState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAsteroidContactSignature, const FAsteroidContactEvent&, Contact);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAsteroidNearMissSignature, int32, RockIndex, FVector, RockDirectionShip);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAsteroidMoodSignature, EAsteroidFieldMoodEvent, Event, int32, CountThisField);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAsteroidJunkContactSignature, int32, RockIndex, uint8, JunkBit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAsteroidBustSignature, const FAsteroidBustEvent&, Bust);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAsteroidChipSignature, const FAsteroidChipEvent&, Chip);

/**
 *  One Rock-Buster bolt for the shot test (Pillbox P2, Docs/Pillbox_Plan.md section 7, the drawn-space call of 30 Dec
 *  2026). Everything in the still ship frame at the exterior pivot, world cm (as AAsteroidFieldActor draws the rocks).
 */
struct FAsteroidShotQuery
{
	/** The server time of the nav render state the gunner drew (the server: rewound to it, clamped). */
	double ShotServerTime = 0.0;
	/** GunnerEye and the aim (unit), pivot frame. */
	FVector EyeLocalCm = FVector::ZeroVector;
	FVector AimDirLocal = FVector::ForwardVector;
	/** The bolt's speed in the ship's frame and its reach (true metres). */
	float BoltSpeedMs = 600.0f;
	float RangeM = 450.0f;
	/** Added to the rock's radius (true metres, scaled with the rock where it is drawn compressed). */
	float AimHelpM = 1.5f;
	/** The draw compression in use on this machine (AAsteroidFieldActor) and world cm per nav metre. */
	float TrueDistanceCm = 2500.0f;
	float MaxDrawDistanceCm = 4500.0f;
	float NavToWorldScale = 100.0f;
};

/** What a bolt met first (FAsteroidShotQuery). */
struct FAsteroidShotHit
{
	bool bHit = false;
	int32 RockIndex = INDEX_NONE;
	/** Seconds after the shot, and the server time of the contact. */
	float FlightSeconds = 0.0f;
	double ContactServerTime = 0.0;
	/** True distance from the eye (m) and where the drawn rock is (pivot frame, cm) at the contact. */
	float TrueDistanceM = 0.0f;
	FVector DrawnLocalCm = FVector::ZeroVector;
	/** The bolt's direction in the route frame (nav), for the split axis. */
	FVector BoltDirNav = FVector::ForwardVector;
};

/** Which field this run has (Docs/SwitchOn_Plan.md 4.1, "Gentler fields on a company's first runs"). */
UENUM(BlueprintType)
enum class EAsteroidFieldKind : uint8
{
	/** No field this run: the template has none (or an -unattended process), NavField off, or the maiden run. */
	None,
	/** The light field: LightCrosserCount crossers (LightSoloCrosserCount solo), LightMediumCrossers medium, no large. */
	Light,
	/** The template's field as built. */
	Full
};

/**
 *  The asteroid field (Docs/ShipFlightDamage_Plan.md "F4 spec", stages F4a and F4b). Lives on AToTheMoonGameState next to
 *  the nav and damage components, so it exists on every machine with nothing to place.
 *
 *  Server: UShipNavComponent drives it. Cruise start plans the field from the contract (UMissionTemplate::AsteroidField,
 *          or the NavField override) and lengthens the leg to CruiseSecondsWithField; every 30 Hz nav step wakes it at
 *          FieldStart - FieldSpawnLead, runs the swept hit test of every rock near the ship against the hull capsule,
 *          picks the zone and severity, calls UShipDamageComponent::ApplyHit, kicks loose bodies
 *          (AShipInteriorVolume::KickAllLooseAs, kinds RockHit / NearMiss), jolts the nav state, detects near misses,
 *          and fires the mood hooks. It replicates only the spec (once a mission), the wake snapshot and the hit list.
 *  Every machine: generates the same rocks from the replicated spec and snapshot, and draws them through a local
 *          AAsteroidFieldActor at the ServerTime of the nav render state (ship and rocks drawn at the same instant).
 *          Hit and near-miss cosmetics (sounds, events) wait until this machine's render clock reaches the contact.
 *          The radar API (GetRadarContacts, GetNearestThreat) reads the same render state.
 */
UCLASS(ClassGroup = (Flight), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UAsteroidFieldComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAsteroidFieldComponent();

	/** NavRock rocks have rock indices from here (a ring of MaxDebugRocks). Field rocks stay below it. */
	static constexpr int32 DebugRockIndexBase = 240;
	static constexpr int32 MaxDebugRocks = 8;
	static constexpr int32 MaxReplicatedHits = 16;
	/** Pillbox P2: busts kept in the replicated list (the plan's 48 raised: a busy gunner on a full field busts more). At
	 *  the cap a bust is refused: the rock stays whole and solid everywhere, the bolt only chips it. */
	static constexpr int32 MaxReplicatedBusts = 96;

	/** The field component on the world's game state. Any side. */
	UFUNCTION(BlueprintPure, Category = "Asteroids", meta = (WorldContext = "WorldContextObject"))
	static UAsteroidFieldComponent* Get(const UObject* WorldContextObject);

	// ---- Server: called by UShipNavComponent ----

	/** Server: the Cruise leg's minimum AUTO time (s) for this run: CruiseSecondsWithField with a field, else 0. */
	float GetCruiseSecondsFloor() const;

	/** Server: Cruise started (the leg is laid): plans this leg's field (or none). */
	void OnCruiseLegStarted(const FShipNavLegInfo& Leg, const FShipNavNetState& Sim);

	/** Server: one nav step from Before to After (both server sim states; After.ServerTime = this step's time). Wakes the
	 *  field, runs hits and near misses, passes the field, expires debug rocks. */
	void ServerNavStep(const FShipNavNetState& Before, const FShipNavNetState& After);

	// ---- Any side: which field this run has (Switch-On S1) ----

	/**
	 *  Any side (replicated): the field this run has. The server settles it at MissionStart from the template, the debug
	 *  overrides and the company record (RunsCompleted 0: None; FieldRunsCompleted 0-1: Light; 2+: Full), and again when
	 *  a debug command changes those before the field wakes. Read it for the maiden-run PA line, the hazard pay
	 *  (Field.HazardPayLight on Light) and the run cards.
	 */
	UFUNCTION(BlueprintPure, Category = "Asteroids")
	EAsteroidFieldKind GetFieldKind() const { return FieldKind; }

	/** Any side (replicated): the template would have a field, but this is the company's maiden run (RunsCompleted 0), so
	 *  there is none: the "Clear skies on your maiden run, folks!" PA line. */
	UFUNCTION(BlueprintPure, Category = "Asteroids")
	bool IsMaidenRunClearSkies() const { return bMaidenRunClearSkies; }

	/** Pure: the record rule (RunsCompleted 0: None; FieldRunsCompleted 0 or 1: Light; else Full). */
	static EAsteroidFieldKind KindForCompanyRecord(int32 RunsCompleted, int32 FieldRunsCompleted);

	/** Server: the Cruise time limit fired (UShipNavComponent's backstop) with Cruise still in the field: the field is passed
	 *  now (rocks cleared on every machine, nothing more can hit). Hazard pay earned at the wake stays. */
	void PassFieldAtCruiseLimit(const TCHAR* Why);

	/** The light field (Data/Milestone4F_Damage.csv Field.LightCrosserCount, Field.LightCrosserCountSolo,
	 *  Field.LightLargeCrossers): 4 crossers with 2+ players (3 small, 1 medium), 3 solo (2 small, 1 medium), no large. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Light field", meta = (ClampMin = "0", ClampMax = "32"))
	int32 LightCrosserCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Light field", meta = (ClampMin = "0", ClampMax = "32"))
	int32 LightSoloCrosserCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Light field", meta = (ClampMin = "0", ClampMax = "32"))
	int32 LightMediumCrossers = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Light field", meta = (ClampMin = "0", ClampMax = "32"))
	int32 LightLargeCrossers = 0;

	/** Server (debug, not in Shipping): ttm.Field.Gentle. 0 auto (the record rule on template fields only), 1 off (never),
	 *  2 on (also on NavField on). */
	void SetGentleMode(int32 InMode, const TCHAR* Why);
	int32 GetGentleMode() const { return GentleMode; }

	/** Server (debug, tests): use this record instead of the company's for the rule (RunsCompleted < 0: the company's). */
	void SetDebugRecordOverride(int32 RunsCompleted, int32 FieldRunsCompleted);

	// ---- Any side: the radar (gameplay-coder, F4c) and other readers ----

	UFUNCTION(BlueprintPure, Category = "Asteroids")
	EAsteroidFieldState GetFieldState() const { return NetState.State; }

	/** The replicated field (seed, wake snapshot, hit list and counts). */
	const FAsteroidFieldNetState& GetNetState() const { return NetState; }

	/** The spec in use (server: this mission's; clients: replicated). Hull size, radii, threat margin. */
	const FAsteroidFieldSpec& GetSpec() const { return ReplicatedSpec; }

	/** Rocks exist on this machine (Active and generated, or debug rocks in flight). */
	UFUNCTION(BlueprintPure, Category = "Asteroids")
	bool HasLiveRocks() const;

	/** The server time this machine draws (the nav render state's ServerTime). */
	double GetRenderServerTime() const;

	/** Where the ship is in the field this frame: "approach", "entry", "core", "exit", "behind" (or "" with no field). */
	FString GetFieldSectionName() const;

	/**
	 *  Any side: every live hazard rock (no decor, no spent rocks) within AheadM / BehindM along the route and SideM to
	 *  either side or above / below of the ship, at this frame's render time, with the collision-course prediction filled
	 *  in. Returns the count. Defaults: the scope's 900 m ahead, 400 m behind, 600 m either side.
	 */
	UFUNCTION(BlueprintCallable, Category = "Asteroids")
	int32 GetRadarContacts(TArray<FAsteroidRadarContact>& OutContacts, float AheadM = 900.0f, float BehindM = 400.0f, float SideM = 600.0f) const;

	/** Any side: the threat (bThreat) with the soonest closest approach within MaxSeconds; false if none. */
	UFUNCTION(BlueprintCallable, Category = "Asteroids")
	bool GetNearestThreat(FAsteroidRadarContact& OutThreat, float MaxSeconds = 8.0f) const;

	/** Any side: one rock (field or debug index) at ServerTime: nav position, rotation, whether it is drawn (spent small
	 *  rocks are not; medium and large ones follow their bounce). False for an unknown index. */
	bool EvaluateRock(int32 RockIndex, double ServerTime, FVector& OutPosition, FQuat& OutRotation, bool& bOutVisible) const;

	/** Any side: the rock definition (field, debug or fragment index), or null. */
	const FAsteroidRock* FindRock(int32 RockIndex) const;

	// ---- Pillbox P2: busts, splits and the shot test (physics-netcode) ----

	/** Any side: the split fragments built on this machine from the bust records, and their rock indices (same order). */
	const TArray<FAsteroidRock>& GetFragmentRocks() const { return FragmentRocks; }
	const TArray<int32>& GetFragmentIndices() const { return FragmentIds; }

	/** Any side: the bust record of a rock (null if none). */
	const FAsteroidBust* FindBust(int32 RockIndex) const;

	/** Any side: the rock is busted at ServerTime (its bust record's time has come). */
	bool IsRockBustedAt(int32 RockIndex, double ServerTime) const;

	/** Any side: the draw compression this machine uses (the drawing actor's, else its class defaults) and cm per nav m. */
	void GetDrawCompression(float& OutTrueDistanceCm, float& OutMaxDrawDistanceCm, float& OutNavToWorldScale) const;

	/**
	 *  Any side, pure (the server's shot test; the gunner's client predicts its spark with it): the first live hazard
	 *  rock (no decor, no junk, not spent or busted by then) the bolt meets. The ship is posed at the shot time (Pose:
	 *  nav position, attitude, route velocity) and flies straight during the bolt's flight. The bolt meets a rock when its
	 *  true travel reaches the rock's true distance from the eye; it hits if the DRAWN rock (compressed as this machine
	 *  draws it) is within the drawn (radius + aim help) of the aim ray from the eye. The earliest contact wins.
	 */
	bool TraceShot(const FAsteroidShotQuery& Query, const FAsteroidShipPose& Pose, FAsteroidShotHit& OutHit) const;

	/** Any side (PillboxBot, tests): the aim (pivot frame, unit) from the query's eye that meets the drawn rock, led for
	 *  the bolt's flight, and that flight (s). False if the rock is gone or out of range. */
	bool SolveLeadAim(int32 RockIndex, const FAsteroidShotQuery& Query, const FAsteroidShipPose& Pose, FVector& OutAimDirLocal, float& OutFlightSeconds) const;

	/** Server: a bolt hit (from TraceShot on the rewound pose): counts it; a small rock or fragment shatters, a medium chips
	 *  and splits on its MediumHits-th hit, a large one only chips. Writes the bust record (the SAVE bit from the rock's
	 *  own path against the ship's straight course from ShotPose), the run's counters, and the chip cosmetic. Returns
	 *  true on a bust. */
	bool ServerApplyBoltHit(const FAsteroidShotHit& Hit, const FAsteroidShipPose& ShotPose, double ShotServerTime, int32 MediumHits,
		EAsteroidBustKind& OutKind, bool& bOutSave);

	/** Tests only: the bust cap in use when >= 0 (MaxReplicatedBusts otherwise), so a headless test reaches the cap. */
	int32 DebugBustCapForTest = -1;

	/** Pillbox P2 (Data/Milestone5_Rewards.csv Pillbox.SplitSpeedMs, Pillbox.FragmentOffsetM): a split's two small rocks
	 *  leave at the parent's velocity plus and minus this along the split axis (m/s), starting this far either side of
	 *  its centre (m). Every machine builds the fragments with them: change them on the class, not per instance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Asteroids|Pillbox", meta = (ClampMin = "0"))
	float PillboxSplitSpeedMs = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Asteroids|Pillbox", meta = (ClampMin = "0"))
	float PillboxFragmentOffsetM = 2.0f;

	/** Server: bolt hits counted on a rock so far (0 if none). */
	int32 GetServerBoltHits(int32 RockIndex) const;

	/** Server: the rock's own path (re-aims included) from FromTime against the ship flying straight from Pose (at
	 *  FromTime): does it touch the hit shape within HorizonSeconds? The SAVE test. */
	bool WouldRockHitShip(const FAsteroidRock& Rock, double FromTime, const FAsteroidShipPose& Pose, float HorizonSeconds = 20.0f) const;

	/** Any side: the generated field rocks and decor on this machine (empty until generated). */
	const TArray<FAsteroidRock>& GetFieldRocks() const { return Rocks; }
	const TArray<FAsteroidDecorRock>& GetDecorRocks() const { return Decor; }

	/** Any side: the ship pose of the render state (nav space), with the scripted roll. */
	bool GetRenderShipPose(FAsteroidShipPose& OutPose) const;

	/** Every machine: the field changed state (server at once, clients from replication). */
	UPROPERTY(BlueprintAssignable, Category = "Asteroids")
	FAsteroidFieldStateChangedSignature OnFieldStateChanged;

	/** Every machine, cosmetic: a rock touched the hull (hit, glancing blow or junk), fired when this machine's render
	 *  clock reaches the contact (so it matches what is drawn). Not replayed for late joiners. Sounds are played already
	 *  (optional SFX slots below); bind for the klaxon reset, scope flash, junk splat and so on. */
	UPROPERTY(BlueprintAssignable, Category = "Asteroids")
	FAsteroidContactSignature OnRockContact;

	/** Every machine, cosmetic: a near miss (RockDirectionShip: unit vector, ship frame, toward the rock at its closest). */
	UPROPERTY(BlueprintAssignable, Category = "Asteroids")
	FAsteroidNearMissSignature OnNearMiss;

	/** Server only: passenger mood hooks (F4.4). NearMiss only for the first MaxMoodNearMissesPerField of a field. */
	UPROPERTY(BlueprintAssignable, Category = "Asteroids")
	FAsteroidMoodSignature OnFieldMoodEvent;

	/** Server only: junk reached the windshield. Bind it to UShipDamageComponent::SetNoseJunk (gameplay-coder, F4c). */
	UPROPERTY(BlueprintAssignable, Category = "Asteroids")
	FAsteroidJunkContactSignature OnJunkContact;

	/** Every machine, cosmetic, Pillbox P2: a rock was busted (shattered or split), fired once per machine when its
	 *  render clock reaches the bust. Never for busts already made when this machine joined, never on a replay of the
	 *  replicated list. The shatter chunks and sound are played already; bind for the SAVE cue, the bark and the like. */
	UPROPERTY(BlueprintAssignable, Category = "Asteroids")
	FAsteroidBustSignature OnRockBusted;

	/** Every machine, cosmetic, Pillbox P2: a bolt chipped a medium or large rock without busting it (the chip chunks
	 *  are played already). Unreliable: a lost one is just a missing spark. */
	UPROPERTY(BlueprintAssignable, Category = "Asteroids")
	FAsteroidChipSignature OnRockChipped;

	// ---- Cosmetic slots (optional: missing assets stay silent). Names from Docs/Art/AsteroidField_Brief.md section 6,
	// under /Game/Audio/SFX/ like the rest of the kit's SFX. ----

	/** SFX_RockHitLight: "CLANG". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Sound")
	TSoftObjectPtr<USoundBase> HitLightSound;

	/** SFX_RockHitHeavy: "KA-RUNCH" plus a bell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Sound")
	TSoftObjectPtr<USoundBase> HitHeavySound;

	/** SFX_RockGlance: the scrape of a glancing blow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Sound")
	TSoftObjectPtr<USoundBase> GlancingSound;

	/** SFX_RockShatter: gravel burst layered on the hit sound when a small rock breaks on the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Sound")
	TSoftObjectPtr<USoundBase> ShatterSound;

	/** SFX_RockWhoosh: a near miss, at the rock (volume by size below). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Sound")
	TSoftObjectPtr<USoundBase> NearMissSound;

	/** Near-miss whoosh volume for a small, medium and large rock (brief: 0.6 / 0.8 / 1.0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Sound")
	FVector NearMissVolumeBySize = FVector(0.6, 0.8, 1.0);

	/** SFX_JunkSplat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroids|Sound")
	TSoftObjectPtr<USoundBase> JunkSplatSound;

	// ---- Debug and HUD ----

	/** "Field core | rocks 88 (12 in range) | hits 2 (L1 H1) | near 3 | threat 4.2 s", or "" with no field. */
	static FString BuildFieldLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	void GetDebugLines(TArray<FString>& OutLines) const;

	/** Server (debug, not in Shipping): Field <on|off|template [enabled|asset]> [seed <n>], FieldStatus, FieldNow, FieldGod [on|off],
	 *  Rock <small|medium|large> [y z] [seconds]. */
	void RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines);

	/** Local: NavFieldShow (debug draw of the hull capsule, lane walls and closest-approach lines). */
	void SetDebugShow(bool bShow) { bDebugShow = bShow; }
	bool IsDebugShow() const { return bDebugShow; }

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

	void LoadSpec(EMissionRunType RunType);
	bool IsFieldWantedThisLeg() const;

	/** Server: the template (or an override) asks for a field, before the record rule. */
	bool IsFieldWantedBeforeRecord() const;

	/** Server: settles FieldKind and the spec in use (TemplateSpec, ReplicatedSpec) from BaseSpec; not while a field is
	 *  awake. Logs a change. */
	void ResolveFieldKind(const TCHAR* Why, bool bSpecReloaded = false);

	/** Server: the record the rule reads (the company's, read at MissionStart, or the debug override). */
	void ReadCompanyRecord();
	void SetState(EAsteroidFieldState NewState, const TCHAR* Why);
	void Wake(const FShipNavNetState& Sim, const TCHAR* Why);
	void ResetFieldCounters();

	/** Server: one rock's contact test over the step (index: field or debug). */
	/** NavRock final approach: re-aims each debug rock at its ship-frame aim point every server step (server only). */
	void SteerDebugRocks(const FAsteroidShipPose& Pose1, double T1);
	void TestRock(int32 RockIndex, const FAsteroidRock& Rock, const FAsteroidShipPose& Pose0, const FAsteroidShipPose& Pose1,
		double T0, double T1, float Dt);

	void ResolveContact(int32 RockIndex, const FAsteroidRock& Rock, const FVector& ContactShip, const FVector& RelVelShip,
		const FAsteroidShipPose& PoseAtContact, double ContactTime);

	void ResolveNearMiss(int32 RockIndex, const FAsteroidRock& Rock, const FVector& ClosestShip, float GapM, float ClosingMs, double Now);

	/** Server: KickAllLooseAs on the interior volume, ship-frame direction (horizontal part used). */
	void KickLooseShipFrame(bool bRockHit, const FVector& ShipFrameDirection, float SpeedCmS, float SpreadCmS, float CameraJolt);

	bool GetShipBasis(FVector& OutForward, FVector& OutRight, FVector& OutUp) const;

	/** Server: the pose of a sim state (scripted roll included). */
	FAsteroidShipPose MakeServerPose(const FShipNavNetState& State) const;

	void AddHitRecord(const FAsteroidFieldHit& Hit);
	void ExpireDebugRocks(const FShipNavNetState& Sim);
	void ClearDebugRocks(const TCHAR* Why);
	void MarkNetDirty();

	/** Server: this mission's spec as the template has it (or the defaults). */
	FAsteroidFieldSpec BaseSpec;

	/** Server: the spec in use this run: BaseSpec, with the light field's crossers on a Light run. */
	FAsteroidFieldSpec TemplateSpec;

	/** Server: NavField override (0 template, but off in an -unattended process; 1 on; 2 off; 3 the template, also
	 *  -unattended: NavField template) and a fixed seed (-1 none). Stick until changed. */
	int32 DebugFieldOverride = 0;

	/** Server: NavField template enabled: the template counts as having a field (until DA_Mission_* turn it on); kept by
	 *  NavField default (the real-run rule: then off in an -unattended process), cleared by NavField template / asset. */
	bool bDebugTemplateEnabled = false;

	/** Server: ttm.Field.Gentle (0 auto, 1 off, 2 on). */
	int32 GentleMode = 0;

	/** Server: the record read at MissionStart (or the debug override; -1: none). */
	int32 RecordRunsCompleted = 0;
	int32 RecordFieldRunsCompleted = 0;
	int32 DebugRecordRuns = -1;
	int32 DebugRecordFieldRuns = 0;

	UPROPERTY(Replicated)
	EAsteroidFieldKind FieldKind = EAsteroidFieldKind::None;

	UPROPERTY(Replicated)
	bool bMaidenRunClearSkies = false;
	int32 DebugFixedSeed = -1;
	bool bGodMode = false;

	int32 MissionSeed = 0;
	int32 LegIndex = 0;
	FRandomStream DebugStream;

	/** Server: per field rock and per debug slot (spent, near miss done, approaching last step). */
	struct FRockServerFlags
	{
		bool bSpent = false;
		bool bNearMissDone = false;
		bool bApproaching = false;
		/** NavRock only: when the ship was due at the rock (command time + seconds), for steering it back after a big turn. */
		double ArriveServerTime = 0.0;
		/** NavRock only: steered at least once (logs the first and the last steer). */
		bool bSteered = false;
		bool bSteerClamped = false;
	};
	TArray<FRockServerFlags> RockFlags;
	FRockServerFlags DebugFlags[MaxDebugRocks];
	int32 NextDebugSlot = 0;

	double LastDamageTime = -100.0;
	EShipHitSeverity LastDamageSeverity = EShipHitSeverity::Light;
	double LastNearMissTime = -100.0;
	int32 MoodNearMissesThisField = 0;

	/** Server: counts a near miss (or a glancing blow): counter, mood hook (capped per field). */
	void CountNearMiss(double Now);

	/** Server: AUTO's recovery after a hit (logged for the test: peak lane offset and time back on the axis). */
	bool bTrackingRecovery = false;
	double RecoveryHitTime = 0.0;
	float RecoveryPeakOffsetM = 0.0f;
	float RecoveryStartOffsetM = 0.0f;
	bool bRecoveryMidLogged = false;
	void UpdateRecoveryLog(const FShipNavNetState& Sim);

	/** Session totals for the soak (since the level started; NavFieldStatus server). */
	int32 SessionFields = 0;
	int32 SessionHits = 0;
	int32 SessionHeavy = 0;
	int32 SessionNearMisses = 0;
	int32 SessionZoneHits[::ShipDamage::ZoneCount] = {};
	int32 FieldZoneHits[::ShipDamage::ZoneCount] = {};

	// ---- Multicasts (cosmetic) ----

	UFUNCTION(NetMulticast, Reliable)
	void MulticastRockHit(uint16 RockIndex, EAsteroidContactKind Kind, EShipDamageZone Zone, EShipHitSeverity Severity,
		FVector_NetQuantizeNormal ImpactDirectionShip, FVector_NetQuantize ContactShipCm, double ContactServerTime);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastNearMiss(uint16 RockIndex, FVector_NetQuantizeNormal RockDirectionShip, double ServerTime);

	/** Pillbox P2: a non-final bolt hit (cosmetic chip; unreliable). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastRockChip(uint16 RockIndex, uint8 Hits, double ContactServerTime);

	// ---- Pillbox P2 (any side unless noted) ----

	/** The fragments from the bust records (this machine). */
	TArray<FAsteroidRock> FragmentRocks;
	TArray<int32> FragmentIds;
	/** Rock index -> index in NetState.Busts (or INDEX_NONE). */
	TArray<int16> BustLookup;
	/** Which bust records FragmentRocks was built from (count and the last serial). */
	int32 FragmentsBuiltFrom = -1;
	uint16 FragmentsBuiltSerial = 0;
	/** The split numbers the fragments were built with: a change (the server's tuning reaching a late joiner after its
	 *  first copy) builds them again, so every machine draws the same paths. */
	float FragmentsBuiltSpeedMs = -1.0f;
	float FragmentsBuiltOffsetM = -1.0f;
	/** The last bust serial whose event this machine queued, and whether the list was seen at all (a late joiner's first
	 *  copy is taken silently). */
	uint16 BustSerialSeen = 0;
	bool bBustsSeeded = false;

	/** Rebuilds BustLookup and the fragments when the bust list changed; queues new busts' events. */
	void RefreshBusts();
	/** True for the NavRock rocks and their fragments (they outlive a field's wake). */
	static bool IsDebugFamily(int32 RockIndex);

	/** Server: bolt hits per rock (this field / these debug rocks), per-fragment flags. */
	TMap<int32, uint8> ServerBoltHits;
	TMap<int32, FRockServerFlags> FragmentFlags;
	/** Server: a split threat whose fragments still hit (parent -> fragments due to hit not yet busted). Its one SAVE comes
	 *  when the last of them is busted ([Claude, 30 Dec 2026], Docs/Pillbox_Plan.md). */
	TMap<int32, uint8> PendingSplitSaves;
	/** Server: the fragments due to hit that owe their parent's SAVE. */
	TSet<int32> SaveOwingFragments;
	/** Server: drops the pending split saves of the rocks Pred picks (and their fragments). */
	template <typename PredType>
	void RemovePendingSaves(PredType Pred)
	{
		for (auto It = PendingSplitSaves.CreateIterator(); It; ++It)
		{
			if (Pred(It.Key()))
			{
				It.RemoveCurrent();
			}
		}
		for (auto It = SaveOwingFragments.CreateIterator(); It; ++It)
		{
			if (Pred(*It))
			{
				It.RemoveCurrent();
			}
		}
	}
	/** Server: the rock touched the hull already (its hit may not be in the replicated list: that keeps 16). */
	bool IsServerSpent(int32 RockIndex) const;
	bool IsServerBusted(int32 RockIndex) const;
	FRockServerFlags& FlagsFor(int32 RockIndex);

	// ---- Any side ----

	UFUNCTION()
	void OnRep_NetState();

	UFUNCTION()
	void OnRep_Spec();

	/** Regenerates the rocks when the wake (or the spec) changed; rebuilds the hit lookup. */
	void RefreshGenerated();
	void RebuildHitLookup();

	/** Spawns or updates the local drawing actor (not on a dedicated server). */
	void UpdateDrawActor();

	/** Plays queued cosmetics whose time this machine's render clock has reached. */
	void FlushPendingCosmetics();

	void PlayCosmeticSound(const TSoftObjectPtr<USoundBase>& Sound, const FVector& Location, float VolumeMultiplier = 1.0f);

	/** Loads the imported sound slots up front (BeginPlay, and again at most every 10 s while one is missing), so a hit
	 *  never loads from disk mid-field and a missing sound is not looked up every time (F4c review). */
	void PreloadCosmeticSounds();

	/** Keeps the preloaded sounds alive (the slots are soft pointers). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> PreloadedSounds;

	/** World time of the next retry for a missing sound (local). */
	double NextSoundPreloadTime = 0.0;

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FAsteroidFieldNetState NetState;

	/** The server's spec (once per mission) and its serial; clients generate only when it matches NetState.SpecSerial. */
	UPROPERTY(ReplicatedUsing = OnRep_Spec)
	FAsteroidFieldSpec ReplicatedSpec;

	UPROPERTY(Replicated)
	uint8 ReplicatedSpecSerial = 0;

	/** Generated on this machine. */
	TArray<FAsteroidRock> Rocks;
	TArray<FAsteroidDecorRock> Decor;
	int32 GeneratedSeed = 0;
	uint8 GeneratedWakeSerial = 0;
	uint8 GeneratedSpecSerial = 0;
	bool bGenerated = false;

	/** Server, F7a: the nav's AUTO path serial the last aim snapshot saw (a change adds a path-change snapshot). */
	uint16 SeenWeavePathSerial = 0;

	/** How many of NetState.Aims are applied to Rocks on this machine (re-aim snapshots). */
	int32 AppliedAimCount = 0;
	void ApplyNewAims();

	/** Any side: the first net state was seen (a late joiner's first OnRep seeds ShownState without firing events). */
	bool bHaveNetState = false;

	/** Rock index -> index in NetState.Hits (or INDEX_NONE); debug rocks at DebugRockIndexBase + slot. */
	TArray<int16> HitLookup;

	EAsteroidFieldState ShownState = EAsteroidFieldState::None;

	struct FPendingCosmetic
	{
		double ServerTime = 0.0;
		double QueuedRealTime = 0.0;
		bool bNearMiss = false;
		/** Pillbox P2: a bust (by serial) or a chip (Hits) instead of a contact. */
		bool bBust = false;
		bool bChip = false;
		uint16 BustSerial = 0;
		uint8 ChipHits = 0;
		FAsteroidContactEvent Contact;
		FVector NearMissDirection = FVector::RightVector;
		/** Hits: the touching point on the hull capsule, ship frame (cm from the exterior root's pivot). */
		FVector ContactShipCm = FVector::ZeroVector;
	};
	TArray<FPendingCosmetic> PendingCosmetics;

	UPROPERTY(Transient)
	TObjectPtr<AAsteroidFieldActor> DrawActor;

	bool bDebugShow = false;
};
