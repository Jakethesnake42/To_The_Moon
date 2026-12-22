// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EVA/EvaJobTypes.h"
#include "Mission/MissionTypes.h"
#include "EvaJobComponent.generated.h"

class AActor;
class AEvaOuterJobPoint;
class APawn;
class APlayerController;
class ARepairTool;

/**
 *  F6b: the outside jobs (Docs/EVA_Plan.md "The outside jobs (F6b)" and "F6b build split and interface"). Lives on
 *  AToTheMoonGameState next to UShipDamageComponent (found with Get), so it exists on every machine without placing
 *  anything.
 *
 *  Server (owns everything): one FEvaZoneJobNetState per zone. Each zone's job point (AEvaOuterJobPoint, spawned by its
 *  zone actor) sends the Use hold here; the server checks the tool, the zone state, the reach (1.5 m), the cooldown and
 *  the freeze (the bill froze at Docked), advances the progress and fixes the zone:
 *   - Dent (any Dented zone): mallet hits (instant Use, MalletCooldownSeconds apart) -> SetZoneFixed(BangedOut).
 *   - Rivet (Patched hull zone): physics-netcode's snap asks ServerTrySeatPlate (Holed: BlowOff + "the plate won't seat
 *     against the draft"); the solo clamps hold it after SoloClampSeconds (bridge ClampPlate); rivets need the plate
 *     clamped or held by someone else, and one battery charge each -> SetZoneFixed(Riveted), the plate used up.
 *   - Scrape (nose junk): held strokes that drag the view across the piece -> ClearNoseJunkPiece.
 *   - Pry (Broken thruster): a continuous hold, braced or on a rail, the view pulled down; twice as fast with a second
 *     suited crew member outside at the job. Then wrench bolts -> SetZoneFixed(Bolted).
 *   - Dish (Broken antenna): physics-netcode's mast snap calls ServerDishSeated; then wrench bolts -> SetZoneFixed(Reseated).
 *  Progress belongs to the zone state it was made on: a new hit (any state change) clears it and knocks a seated plate
 *  off (bridge KnockPlateOff).
 *  Every machine: the replicated progress (the panels and parts step from it), the one-shot sounds and effects at the job
 *  point (skipped where the local player already predicted them), Gibby's PA lines, the HUD lines and the floating tool
 *  marker. MissionStart: every job cleared (the tools come home with the repair kit, ARepairToolHome).
 */
UCLASS(ClassGroup = (EVA), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UEvaJobComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UEvaJobComponent();

	/** The job component on the world's game state. Any side. */
	static UEvaJobComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	const FEvaJobTuning& GetTuning() const { return Tuning; }

	/** One zone's progress (defaults before the first replication). */
	const FEvaZoneJobNetState& GetJob(EShipDamageZone Zone) const;

	/** What the zone's outside job needs next (from replicated state). None when there is nothing to do outside. */
	EEvaJobStep GetStep(EShipDamageZone Zone) const;

	/** The zone's job point (its zone actor's OuterJob). False without a zone actor. */
	bool GetJobPointWorldTransform(EShipDamageZone Zone, FTransform& OutTransform) const;

	/** Where a hull plate sits when seated on Zone: the job point, plate +X out of the hull, plate +Z up the face. */
	bool GetPlateSeatWorldTransform(EShipDamageZone Zone, FTransform& OutTransform) const;

	/** Thruster: 0 kinked .. 1 straight (Fixed reads 1). */
	float GetPryProgress01(EShipDamageZone Zone) const;
	bool IsPrying(EShipDamageZone Zone) const;

	/** The antenna dish is on the mast: the antenna is not Broken, or the job reseated it. */
	bool IsDishOnMast() const;

	/** A prop (the antenna dish) stands for this zone's job point (RegisterJobProp) and still exists. */
	bool HasJobProp(EShipDamageZone Zone) const;

	/** Plate is the plate seated on some zone's job. */
	bool IsPlateSeatedOnAJob(const ARepairTool* Plate) const;

	/** Repairs stopped: the bill froze (Docked). */
	bool IsRepairFrozen() const;

	/** The spawned job point for Zone, or null (clients: once it has replicated). */
	AEvaOuterJobPoint* FindJobPoint(EShipDamageZone Zone) const;

	/** A seated plate or a registered job prop (the dish) stands for its zone's job point in the Use trace. Null for
	 *  anything else. Any side. */
	static AActor* GetUseRedirect(const AActor* HitActor);

	/** The junk piece (bit) on the nose nearest the view ray, within reach; 0 if none. */
	uint8 PickJunkPiece(const FVector& ViewLocation, const FVector& ViewDirection) const;

	// ---- The job point's Use (called by AEvaOuterJobPoint; any side reads, the server acts) ----

	FText GetUsePromptFor(EShipDamageZone Zone, const APlayerController* User) const;
	float GetUseHoldSecondsFor(EShipDamageZone Zone, const APlayerController* User) const;
	bool IsContinuousHoldFor(EShipDamageZone Zone) const;
	bool CanUseFor(EShipDamageZone Zone, const APlayerController* User) const;
	bool GetUseWarningFor(EShipDamageZone Zone, const APlayerController* User, FText& OutWarning) const;
	float GetUseProgressFor(EShipDamageZone Zone, const APlayerController* User) const;
	bool CanStartUseFor(EShipDamageZone Zone, APlayerController* User, FText& OutRefusal) const;
	bool CanContinueUseFor(EShipDamageZone Zone, const APlayerController* User) const;
	void OnUseStartedFor(EShipDamageZone Zone, APlayerController* User);
	void OnUseStoppedFor(EShipDamageZone Zone, APlayerController* User, bool bCompleted);
	void OnUseCompletedFor(EShipDamageZone Zone, APlayerController* User);

	/** Local: the player pressed Use on Zone's job point: play the swing's clang (or the rivet gun, the scrape, the
	 *  ratchet) at once. The server's step serial then skips the same sound on this machine. */
	void PredictLocalUse(EShipDamageZone Zone, APlayerController* User);

	// ---- Server API for physics-netcode (Docs/EVA_Plan.md "F6b build split and interface") ----

	/** Server: a held hull plate came within the snap distance and angle of Zone's seat. */
	EEvaPlateSeatAnswer ServerTrySeatPlate(EShipDamageZone Zone, ARepairTool* Plate, APawn* By);

	/** Server: the seated plate left the seat (let go before the clamps, pulled off, knocked). */
	void ServerPlateUnseated(EShipDamageZone Zone, ARepairTool* Plate, FName Why);

	/** Server: the dish snapped into the mast socket (true) or was pulled out before it was bolted (false). */
	void ServerDishSeated(bool bSeated, APawn* By);

	/** Every machine: Use on Prop counts as Use on Zone's job point (the dish). */
	void RegisterJobProp(EShipDamageZone Zone, AActor* Prop);

	// ---- HUD (local) ----

	/** The outside jobs line for the HUD's next-step box ("Outside: CabinPort dent 2/5 (mallet)  |  Nose junk 2 left"),
	 *  shown while the local player is suited or outside. Empty with nothing to do. */
	static FString BuildNextStepHint(const APlayerController* PC);

	/** The floating tool marker: within reach of a job whose next step needs the tool in hand. */
	static bool GetLocalToolMarker(const APlayerController* PC, FVector& OutWorldLocation, FText& OutLabel);

	/** The wrist strip's job part near a job point: "DENT 2/5", "RIVET 1/4", "PRY 40%", "BOLTS 1/3", "JUNK tray 2/3". */
	static FString BuildWristJobText(const APawn* Pawn);

	// ---- Debug (server) ----

	/** EvaJob <Zone|Junk> [seat]: finish the job now ("seat" only seats the nearest hull plate on a Patched zone). */
	void RunDebugCommand(APlayerController* From, const FString& Args, TArray<FString>& OutLines);
	void GetDebugLines(TArray<FString>& OutLines) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Gibby's F6b PA lines (local, every machine). */
	UPROPERTY(EditAnywhere, Category = "EVA Jobs|PA")
	FText PASpeaker;

	UPROPERTY(EditAnywhere, Category = "EVA Jobs|PA")
	FText PABangedOut;

	UPROPERTY(EditAnywhere, Category = "EVA Jobs|PA")
	FText PARiveted;

	UPROPERTY(EditAnywhere, Category = "EVA Jobs|PA")
	FText PABolted;

	UPROPERTY(EditAnywhere, Category = "EVA Jobs|PA")
	FText PAReseated;

	UPROPERTY(EditAnywhere, Category = "EVA Jobs|PA")
	FText PAWindshieldClear;

private:

	bool HasServerAuthority() const;
	void TryBindEvents();
	void LoadTuning(EMissionRunType RunType);

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Server, every tick: progress validity (a new hit clears it), the clamp clock, the pry and the scrape drag. */
	void ServerTick(float DeltaTime);

	/** Server: one step done on Zone by User (serial, who, the sound every machine plays). */
	void ServerStep(EShipDamageZone Zone, EEvaJobStepKind Kind, const APlayerController* User);

	/** Server: the job is done (the damage component fixes the zone; the PA line follows on every machine). */
	void ServerFinishJob(EShipDamageZone Zone, EShipZoneFixedBy FixedBy, const APlayerController* User);

	/** Server: unseat the plate on Zone (bKnock: a new hit throws it off). */
	void ServerReleasePlate(EShipDamageZone Zone, bool bKnock, const TCHAR* Why);

	/** Server: end every Use hold on Zone's job point (the step changed under it). */
	void ServerEndUsesOn(EShipDamageZone Zone, const TCHAR* Why);

	/** The step for a zone from given states (shared by GetStep and the server checks). */
	EEvaJobStep ComputeStep(EShipDamageZone Zone, const FEvaZoneJobNetState& Job) const;

	/** The step User works on at Zone (the junk piece for a scrape: OutJunkBit). */
	EEvaJobStep GetStepFor(EShipDamageZone Zone, const APlayerController* User, uint8& OutJunkBit) const;

	/** Within the job's reach (the job point, or the junk piece for a scrape). */
	bool IsInJobReach(EShipDamageZone Zone, const APawn* Pawn, uint8 JunkBit, float SlackCm) const;

	/** Another suited crew member outside, within HelperReachCm of Zone's job point (the two-person speed-up). */
	bool HasHelper(EShipDamageZone Zone, const APawn* Worker) const;

	/** Why User can't do Step at Zone now (empty = can). */
	FText GetRefusal(EShipDamageZone Zone, EEvaJobStep Step, const APlayerController* User, uint8 JunkBit) const;

	/** Every machine: the one-shot sounds and PA from step serials (seeded on the first look). */
	void TickLocalEffects();

	void MarkJobsDirty();

	UFUNCTION()
	void OnRep_Jobs();

	UPROPERTY(ReplicatedUsing = OnRep_Jobs)
	TArray<FEvaZoneJobNetState> Jobs;

	UPROPERTY(Replicated)
	FEvaJobTuning Tuning;

	/** Server: the hold each player locked at OnUseStarted (the step must not change mid-hold). */
	struct FLockedJobUse
	{
		EShipDamageZone Zone = EShipDamageZone::Nose;
		EEvaJobStep Step = EEvaJobStep::None;
		uint8 JunkBit = 0;
		float StartPitch = 0.0f;
		FRotator LastRotation = FRotator::ZeroRotator;
		float SweepDeg = 0.0f;
		/** F6e: the pry was being pulled (with leverage) last tick: a new pull kicks the floating prier back once. */
		bool bWasPulling = false;
	};

	/** Server, F6e: a mallet hit's or a pry pull's recoil on User's pawn, away from Zone's job point. */
	void ServerToolRecoil(EShipDamageZone Zone, const APlayerController* User, const TCHAR* Why) const;
	TMap<TWeakObjectPtr<const APlayerController>, FLockedJobUse> LockedUses;

	/** Every machine: the dish (and other job props) registered by physics-netcode. */
	TMap<EShipDamageZone, TWeakObjectPtr<AActor>> JobProps;

	/** Every machine: what the one-shots last saw, and this machine's predictions (world seconds, per zone). */
	TArray<uint8> SeenStepSerial;
	bool bSeenSerials = false;
	TArray<double> PredictedAt;
	TArray<double> LocalPredictHitAt;

	bool bEventsBound = false;
	double NextBindTryTime = 0.0;

	/** Every machine: the job point actors (found lazily, refreshed when one is missing). */
	mutable TArray<TWeakObjectPtr<AEvaOuterJobPoint>> JobPointCache;
	mutable double NextJobPointScanTime = 0.0;
};
