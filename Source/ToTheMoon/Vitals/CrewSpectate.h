// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Vitals/CrewVitalsTypes.h"
#include "CrewSpectate.generated.h"

class AHUD;
class APawn;
class APlayerController;
class UCanvas;
class UCrewVitalsComponent;
class UInputAction;
class UInputMappingContext;
class USkeletalMeshComponent;
struct FMinimalViewInfo;
struct FTViewTarget;

/** Stage 17 V3.2: how a spectator watches a crewmate (local to the dead player's camera, no RPC). */
UENUM()
enum class ECrewSpectateView : uint8
{
	/** Their first-person view (the default). */
	Eyes,
	/** Behind and above them on a spring arm. */
	Shoulder
};

/** Stage 17 V3.8: where the ship was at the all-dead end (FMissionPhaseState::CrewLostWhere). */
UENUM()
enum class ECrewLostWhere : uint8
{
	Pad,
	Towed,
	Docked,
	/** Review V3: the berth was refused (BERTH CLOSED), the ship never latched. */
	RefusedAtBerth
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FTTMCrewWatchTargetChanged, APlayerController* /*Spectator*/, AActor* /*NewTarget*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTTMCrewPossessionChanged, APlayerController* /*PC*/, APawn* /*Body*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTTMCrewLostBegin, ECrewLostWhere /*Where*/);

/**
 *  Stage 17 V3 (Docs/Vitals_Plan.md V3.1-V3.4): a dead player's spectating, on their player controller (created by
 *  AToTheMoonPlayerController). The PC only replicates to its owner, so everything here is server + owner.
 *  - Server: the watch list (living crew in player order, the hull cameras DOOR TAIL PORT STBD NOSE, your remains), the
 *    view target (set on the server with SetViewTarget, so relevancy and sound follow it), stepping, re-targeting within
 *    WatchRecheckSeconds when the watched one goes, the heckle ping (rate limit, trace, the marker actor).
 *  - Owner client: the spectate input context (LMB next, RMB back, Space EYES/SHOULDER, E ping; built at runtime, priority
 *    2, so a pawnless controller has keys), the EYES / SHOULDER / ship cam / remains camera (AToTheMoonCameraManager
 *    calls ApplyCamera), the watched pawn's body mesh hidden on this machine only in EYES, the spectator HUD.
 */
UCLASS(ClassGroup = (Vitals))
class TOTHEMOON_API UCrewSpectateComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCrewSpectateComponent();

	static UCrewSpectateComponent* Get(const AController* Controller);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Server and owner ----

	bool IsSpectating() const { return bSpectating; }
	AActor* GetWatchTarget() const { return WatchTarget; }
	APawn* GetRemains() const { return Remains; }

	// ---- Server ----

	/** V3.1: spectating with no pawn (the caller unpossessed the body; InRemains may be null). The first view: the first
	 *  living crewmate, else the TAIL camera, else the remains. */
	void ServerBeginSpectating(APawn* InRemains, const TCHAR* Why);

	/** Back to playing (the caller possesses a pawn next). */
	void ServerEndSpectating(const TCHAR* Why);

	/** Seam (physics-netcode relevancy): the server sets the view target here (SetViewTarget, sent to the owner) and fires
	 *  OnWatchTargetChanged. */
	void ServerSetWatchTarget(AActor* Target, const TCHAR* Why);

	/** Move along the current watch list (+1 next, -1 back). */
	void ServerStepWatch(int32 Direction);

	/** The watched one went (died, left, destroyed): the next entry. Called by UCrewLossSubsystem's poll. */
	void ServerRecheckWatch();

	/** The watch list now, in order (V3.2). */
	void BuildWatchList(TArray<AActor*>& OutList) const;

	/** The heckle ping from the current view (V3.4). False when rate-limited or not watching a crewmate. */
	bool ServerDoHecklePing();

	/** Seam: every server-side view target change (spectator, new target). */
	static FTTMCrewWatchTargetChanged& OnWatchTargetChanged();

	UFUNCTION(Server, Reliable)
	void ServerSpectateStep(int8 Direction);

	UFUNCTION(Server, Reliable)
	void ServerHecklePing();

	// ---- Owner client (local, cosmetic) ----

	ECrewSpectateView GetViewMode() const { return ViewMode; }
	void LocalToggleView();

	/** The camera manager, after the engine's view update: the spectator's POV. True when it replaced it. */
	bool ApplyCamera(FTViewTarget& InOutViewTarget, float DeltaSeconds);

	/** "Zib  (BLACKED OUT 0:09)", "SHIP CAM: TAIL", "YOUR REMAINS" (any side, from replicated state). */
	FString DescribeWatchTarget() const;

	/** The watching line at the bottom centre (V3.3). */
	void DrawSpectatorHud(UCanvas* Canvas, float TextScale) const;

protected:

	UFUNCTION()
	void OnRep_Spectating();

	/** Owner: the spectate context on or off, the hidden mesh restored. */
	void ApplyLocalSpectating();
	void SetUpLocalInput();
	void OnNextPressed();
	void OnBackPressed();
	void OnViewPressed();
	void OnPingPressed();
	/** Both hidden meshes back (the watched player's and the body they carry). */
	void RestoreHiddenMesh();
	/** The watched player's mesh only. */
	void RestoreWatchedMesh();
	/** V5 editor round: the body the watched player carries hidden on this machine (EYES and SHOULDER); null restores. */
	void SetHiddenCarriedMesh(USkeletalMeshComponent* Mesh);

	UPROPERTY(ReplicatedUsing = OnRep_Spectating)
	bool bSpectating = false;

	UPROPERTY(Replicated)
	TObjectPtr<AActor> WatchTarget;

	UPROPERTY(Replicated)
	TObjectPtr<APawn> Remains;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> SpectateContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BackAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ViewAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PingAction;

private:

	ECrewSpectateView ViewMode = ECrewSpectateView::Eyes;
	bool bLocalContextAdded = false;
	bool bLocalBound = false;
	double LastPingServerTime = -1000.0;
	TWeakObjectPtr<USkeletalMeshComponent> HiddenMesh;
	TWeakObjectPtr<USkeletalMeshComponent> HiddenCarriedMesh;
	/** Owner: the smoothed SHOULDER / remains camera. */
	FVector LastArmLocation = FVector::ZeroVector;
	bool bHaveArm = false;
};

/**
 *  Stage 17 V3.4: the heckle ping's "!" marker ("Kit says: look!"), spawned by the server, seen by everyone for
 *  HeckleMarkerSeconds (its life span). Moves nothing. Drawn by the HUD (TTMCrewSpectate::DrawHeckleMarkers). V5: a Signal Blue
 *  diamond (TTMVitalsFx::DrawHeckleDiamond) and SFX_HeckleBoop (a quiet 2D cue, every machine, only when it is new: a late joiner
 *  gets no boop).
 */
UCLASS(NotBlueprintable)
class TOTHEMOON_API AHecklePingMarker : public AActor
{
	GENERATED_BODY()

public:

	AHecklePingMarker();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	UPROPERTY(Replicated)
	FString Label;

	/** V5: the server time it was spawned and its life span (the diamond's pop-in, bob and fade on every machine). */
	UPROPERTY(Replicated)
	double SpawnServerTime = 0.0;

	UPROPERTY(Replicated)
	float LifeSeconds = 3.0f;
};

/**
 *  Stage 17 V3 (Docs/Vitals_Plan.md V3.1, V3.5-V3.9): who is left, on the server. Nothing replicates from here (the
 *  replicated copies are AToTheMoonPlayerState::bCrewDead, FMissionPhaseState::bCrewLost and UCrewSpectateComponent).
 *  - A death: after SpectateDelaySeconds the player becomes a spectator, or (solo, once per mission) Gibby's Lone Crew
 *    Policy puts them back up in the crew quarters; a death that leaves nobody alive starts the all-dead end after
 *    CrewLostDelaySeconds (bCrewLost, the tow in flight, JumpToPhase(Payout)).
 *  - A leave: the last living crew member leaving with dead crew still here is the all-dead end too (a rejoin during
 *    it, or its Payout, spectates until MissionStart).
 *  - A join: on the dead list, straight to spectating with no pawn (AToTheMoonGameMode::HandleStartingNewPlayer).
 *  - MissionStart (OnMissionStarting): every dead controller back in its own body, or RestartPlayer; bodies of players
 *    who are gone are destroyed.
 *  [Claude, 25 Dec 2026] one 10 Hz server poll for the delays and the watch re-target, not a timer per death: the test
 *  can flush it (TestFlushPending) and nothing dangles when a player leaves mid-delay.
 */
UCLASS()
class TOTHEMOON_API UCrewLossSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static UCrewLossSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Seams (server) ----

	/** The all-dead end starts (after the delay, before the tow and the jump to Payout). */
	FTTMCrewLostBegin OnCrewLostBegin;

	/** Right after a dead player's controller let go of the body (spectating starts). */
	FTTMCrewPossessionChanged OnCrewUnpossessed;

	/** Right after a controller took its body back (MissionStart, a debug Revive). */
	FTTMCrewPossessionChanged OnCrewRepossessed;

	// ---- Server ----

	/** UCrewVitalsComponent::ServerDie, after the record. */
	void ServerNoteDeath(UCrewVitalsComponent* Vitals);

	/** AToTheMoonGameMode::Logout, the tick after (the leaver is gone from the controller list). The last living crew member
	 *  leaving with dead crew still here starts the all-dead end, as a death does. */
	void ServerNoteLeave(const FString& LeaverKey, const FString& LeaverName);

	/** Server: this player may not be (re)started now: spectating, on the dead list, or joined during the all-dead end
	 *  (AToTheMoonGameMode::PlayerCanRestart). */
	bool IsBarredFromRestart(const APlayerController* PC) const;

	/** Tests: drop a pending all-dead wait (to start it another way). */
	void TestCancelCrewLostWait() { CrewLostDueTime = -1.0; }
	bool IsCrewLostWaitPending() const { return CrewLostDueTime >= 0.0; }

	/** AToTheMoonGameMode::HandleStartingNewPlayer: true when the player is on the dead list and now spectates with no
	 *  pawn (the caller must not spawn one). */
	bool ServerHandleJoin(APlayerController* PC);

	/** Seam: PC takes its body back (reset by ServerResetToFull first: limp off, the crew quarters spot). */
	void ServerRepossessBody(APlayerController* PC, APawn* Body, const TCHAR* Why);

	/** The all-dead end now (the debug CrewLostNow skips the delay and the check). False if not allowed now. */
	bool ServerBeginCrewLost(const TCHAR* Why, bool bFromWait = false);

	/** Server, [Jake, 25 Dec 2026]: solo (one connected crew member) with Gibby's Lone Crew Policy on, in a running
	 *  mission: the lives left this mission, this one included (LoneCrewLives - uses, at least 1). -1 when that does not
	 *  apply (co-op, the policy off or LoneCrewLives 1, no running mission, the all-dead end). OutMax: LoneCrewLives. */
	int32 GetLoneCrewLivesLeft(int32* OutMax = nullptr) const;

	/** Connected crew who are alive (a pawn and not Dead; blacked out counts). OutDeadConnected: connected and dead. */
	int32 CountAliveCrew(int32* OutDeadConnected = nullptr, int32* OutConnected = nullptr) const;

	/** Server, debug and the test: a dead (spectating) player back up in their own body (or a new pawn). */
	bool ServerReviveSpectator(APlayerController* PC, const TCHAR* Why);

	/** Debug: "dead list ... | pending ... | crew lost in 1.2 s | spectators: Kit watching SHIP CAM: TAIL". */
	FString Describe() const;

	/** Tests: run every pending delay now (the spectate step, the Lone Crew Policy, the all-dead end). */
	void TestFlushPending();

	/** Tuning: a crew pawn's vitals tuning in this world (the Blueprint's values), else the C++ defaults. */
	static const FCrewVitalsTuning& FindTuning(const UObject* WorldContextObject);

	/** "Kit" or the record key of a player state: the unique net id, else the name. */
	static FString GetPlayerKey(const APlayerState* PlayerState);

private:

	struct FPendingDeath
	{
		TWeakObjectPtr<APlayerController> PC;
		TWeakObjectPtr<APawn> Body;
		double DueTime = 0.0;
		bool bLoneCrewPolicy = false;
		/** The death's record (UCrewVitalsRecords), flagged as a policy use at once (off the dead list in the delay). */
		int32 RecordIndex = INDEX_NONE;
		ECrewDeathCause Cause = ECrewDeathCause::None;
	};

	void Poll();
	void RunPending(bool bFlushAll);
	void ServerBeginSpectatingNow(APlayerController* PC, APawn* Body, bool bAnnounce, ECrewDeathCause Cause);
	void ServerApplyLoneCrewPolicy(APlayerController* PC, APawn* Body);
	void CheckAllDeadAfterDeath(const FCrewVitalsTuning& Tuning);
	void StartCrewLostWait(const FCrewVitalsTuning& Tuning);
	void HandleMissionStarting();
	void TryBindMission();
	double GetServerNow() const;
	bool IsServer() const;

	TArray<FPendingDeath> Pending;
	double CrewLostDueTime = -1.0;
	FTimerHandle PollHandle;
	FDelegateHandle MissionStartingHandle;
	TWeakObjectPtr<class UMissionDirectorComponent> BoundDirector;
	double NextWatchRecheck = 0.0;
};

/** Stage 17 V3, local HUD pieces any player sees. */
namespace TTMCrewSpectate
{
	/** The owner is a spectator now (no pawn, spectating; or bCrewDead on their player state). */
	TOTHEMOON_API bool IsLocalSpectator(const APlayerController* PC);

	/** Every live heckle marker: "!" and "Kit says: look!" at its point. */
	TOTHEMOON_API void DrawHeckleMarkers(AHUD* HUD, UCanvas* Canvas, float TextScale);

	/** The CREW LOST card for CrewLostCardSeconds after the all-dead end ("CREW LOST", then the tow / pad / docked line). */
	TOTHEMOON_API void DrawCrewLostCard(const UObject* WorldContextObject, UCanvas* Canvas, float TextScale);

	/** Any side: the card is still up (the results wait for it). */
	TOTHEMOON_API bool IsCrewLostCardShowing(const UObject* WorldContextObject);

	/** V3.5, the pilot panel: "CREW DOWN: Kit DECEASED (hold) | Zib BLACKED OUT 0:09 (cabin)" for down crew inside the
	 *  ship (outside crew keep their CREW OUTSIDE tags). False when nobody is down inside. */
	TOTHEMOON_API bool BuildCrewDownLine(const UObject* WorldContextObject, FString& OutLine);
}
