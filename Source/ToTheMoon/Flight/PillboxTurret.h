// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "Flight/RadarScopeComponent.h"
#include "Mission/MissionTypes.h"
#include "PillboxTurret.generated.h"

class AActor;
class APawn;
class APillboxGunnerSeat;
class APlayerController;
class UBoxComponent;
class URadarScopeComponent;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogPillbox, Log, All);

/** The gunner's aim, replicated as two uint16 (the turret frame: yaw 0 = the nose, 0..360; pitch -90..+90). */
USTRUCT()
struct FPillboxAimNet
{
	GENERATED_BODY()

	UPROPERTY()
	uint16 YawQ = 0;

	/** 32768 = level. */
	UPROPERTY()
	uint16 PitchQ = 32768;

	static uint16 QuantizeYaw(float YawDeg);
	static uint16 QuantizePitch(float PitchDeg);
	float GetYawDeg() const;
	float GetPitchDeg() const;
};

/**
 *  The Rock-Buster Pillbox (Pillbox P1, Docs/RewardLoop_Plan.md "Pillbox build spec", which wins; Docs/Pillbox_Plan.md;
 *  Docs/Art/Pillbox_Brief.md): the roof turret as a lookout seat with no gun yet. Placed once per ship level on the
 *  roof cap's spot (the turret frame: HF (1500, 0, 370), +X the nose; Tools/Tests/flight/place_pillbox.py).
 *
 *  Shown from UUpgradeFitSubsystem::IsFitted(UPG_Pillbox) on every machine: the collar, the bubble (yaws), two barrels
 *  (pitch, no pawn collision), the heat needle, SAFE and HOT lamps, the threat repeater (the cockpit's threat bar and
 *  lenses) and the rope ladder (rolled or down). When fitted it hides the roof cap (SM_ShipExt_PillboxCap) and the closed
 *  ceiling hatch (SM_Cabin_CeilingHatch) placed in the level; a live fit puffs at the collar and the hatch.
 *
 *  Server:  the gunner seat (spawned here, APillboxGunnerSeat), manning from the pull cord (the ladder drops 0.4 s, then
 *           the seat), the ladder state (rolls up 2 s after the seat empties), the aim (from the seated client at 20 Hz,
 *           clamped to -5..+85), putting the gunner down when the part goes away (Force off, a return) or a mission
 *           starts (a restart). Blackouts and disconnects go through the seat's own rules.
 *  Every machine: the parts' visibility, the bubble turning after the aim (120 deg/s) and the barrels (90 deg/s, the
 *           aft collar stop at +14 within 20 deg of straight aft), the repeater mirroring the cockpit scope's threat
 *           lamps (no replication), the SAFE lamp (always lit in P1), the ladder sounds.
 *  The gunner's own machine turns its bubble from its own camera, not the replicated aim.
 *  physics-netcode (later): smoothing of the replicated aim, the capsule checks, the barrels' collision, the tether wrap.
 *
 *  Debug (not in Shipping): Pillbox man|drop|status (server), PillboxMeasure on|off (this machine: M1-M5 log lines).
 */
UCLASS()
class TOTHEMOON_API APillboxTurret : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	APillboxTurret();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IUseInteractable (the pull cord) ----

	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// ---- Any side ----

	/** The first turret in the world (one per ship level), or null. */
	static APillboxTurret* Get(const UObject* WorldContextObject);

	/** The upgrade is fitted on this machine (the parts show). */
	bool IsFittedHere() const { return bShownFitted; }

	APillboxGunnerSeat* GetGunnerSeat() const { return GunnerSeat; }
	APawn* GetGunner() const;

	bool IsLadderDown() const { return bLadderDown; }

	/** This machine's bubble yaw (turret frame, 0..360) and barrel pitch (deg), and whether the aft collar stops them. */
	float GetShownBubbleYawDeg() const { return ShownYawDeg; }
	float GetShownBarrelPitchDeg() const { return ShownPitchDeg; }
	bool IsCollarStopShown() const { return bCollarStopShown; }

	/** The aim (turret frame) the bubble follows on this machine. */
	void GetAimDeg(float& OutYawDeg, float& OutPitchDeg) const;

	/** The repeater's lamps as shown on this machine. */
	const FRadarThreatLamps& GetRepeaterLamps() const { return RepeaterLamps; }

	/** The barrels' lowest pitch at a yaw (turret frame): the collar stop aft, else the seat's -5. */
	float GetBarrelPitchFloorDeg(float YawDeg) const;

	/** One line: "fitted yes | gunner Jake | ladder down | aim 123/10 | bubble 120 | barrels 10 | collar no | SAFE". */
	FString DescribeState() const;

	// ---- Local (the seated gunner's machine) ----

	/** The gunner's camera as an aim (world control rotation): turns this machine's bubble and sends the aim at 20 Hz. */
	void SetLocalAim(APlayerController* PC, const FRotator& ControlRotation);

	/** The trigger on SAFE: the dry click (this machine only). */
	void PlayDryClick() const;

	// ---- Server ----

	/** The cord: the ladder drops, then User is seated (0.4 s). False with a refusal. */
	bool ServerMan(APlayerController* User, FText& OutRefusal);

	/** Puts the gunner down (under the hatch). */
	void ServerDropGunner(const TCHAR* Why);

	/** The seated client's aim (AToTheMoonPlayerController::ServerPillboxAim). Ignored unless PC's pawn is the gunner. */
	void ServerReceiveAim(APlayerController* PC, uint16 YawQ, uint16 PitchQ);

	/** Debug (not in Shipping): man, drop, status. Lines for the caller. */
	static void RunServerCommand(APlayerController* PC, const FString& Args, TArray<FString>& OutLines);

	/** Debug, local: PillboxMeasure on|off (M1-M5 lines in the log). */
	static void SetMeasure(const UObject* WorldContextObject, bool bOn);
	static bool IsMeasureOn();

	// ---- Settings ----

	/** The bubble's turn rate after the aim (deg/s) and the barrels' pitch rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "1"))
	float BubbleYawRateDegS = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "1"))
	float BarrelPitchRateDegS = 90.0f;

	/** The safety collar: within this many degrees of straight aft the barrels stay at or above CollarMinPitchDeg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "0", ClampMax = "90"))
	float CollarHalfArcDeg = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox")
	float CollarMinPitchDeg = 14.0f;

	/** The ladder drops this long before the seat takes you (s), and rolls up this long after the seat empties. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "0"))
	float LadderDropSeconds = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "0"))
	float LadderRollUpSeconds = 2.0f;

	/** The seated client sends its aim this often (Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "1"))
	float AimSendHz = 20.0f;

	/** The level's roof cap and closed hatch within this distance of the turret are hidden while fitted (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "10"))
	float ReplacedPartsRadiusCm = 400.0f;

	// Meshes (soft; /Game/Art/FirstPlayable/Meshes)
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> CollarMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BubbleMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BarrelMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> NeedleMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> SafeOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> SafeOnMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> HotOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> HotOnMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> LadderRolledMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> LadderDownMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> RepeaterBarMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> RockOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> RockOnMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> CollisionOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> CollisionOnMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> ArrowOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> ArrowOnMeshAsset;

	/** Sounds (soft; /Game/Audio/SFX placeholders): the ladder dropping ("frrrp-thump"), rolling up, the dry click. */
	UPROPERTY(EditAnywhere, Category = "Pillbox|Sound") TSoftObjectPtr<USoundBase> LadderDropSound;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Sound") TSoftObjectPtr<USoundBase> LadderRollSound;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Sound") TSoftObjectPtr<USoundBase> DryClickSound;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> CollarMesh;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> BubbleMesh;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> BarrelLeft;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> BarrelRight;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> NeedleMesh;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> SafeLamp;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> HotLamp;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> LadderMesh;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> RepeaterBar;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> RepeaterRock;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> RepeaterCollision;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> RepeaterLeft;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> RepeaterRight;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> RepeaterHigh;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> RepeaterLow;

	/** The pull cord's Use target (Visibility only) round the rolled ladder's Use socket (HF 187). */
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UBoxComponent> CordUseZone;

private:

	UFUNCTION()
	void OnRep_LadderDown();

	UFUNCTION()
	void OnRep_Aim();

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Any side: the meshes on their components and sockets (again once they are imported). */
	void ApplyMeshes();

	/** Any side: the parts' visibility and collision, the level's cap and hatch. */
	void ApplyFitted(bool bFitted, bool bLive);
	void FindReplacedParts();

	/** Any side: the bubble and barrels toward the aim, the lamps, the repeater, the ladder mesh. */
	void UpdateLook(float DeltaSeconds, bool bSnap);

	/** Server: the 0.4 s ladder drop is over: seat the user. */
	void ServerFinishMan(TWeakObjectPtr<APlayerController> User);

	/** Server: the seat emptied / filled (the ladder roll-up timer). */
	void ServerWatchSeat();

	void SetLadderDown(bool bDown);
	void PlaySoundHere(const TSoftObjectPtr<USoundBase>& Sound, const USceneComponent* At) const;

	/** Local, PillboxMeasure: M1-M5 sampling and lines. */
	void TickMeasure(float DeltaSeconds);

	UPROPERTY(Replicated)
	TObjectPtr<APillboxGunnerSeat> GunnerSeat;

	UPROPERTY(ReplicatedUsing = OnRep_Aim)
	FPillboxAimNet Aim;

	UPROPERTY(ReplicatedUsing = OnRep_LadderDown)
	bool bLadderDown = false;

	// ---- Any side ----

	bool bShownFitted = false;
	bool bFitSeen = false;
	float ShownYawDeg = 0.0f;
	float ShownPitchDeg = 0.0f;
	bool bCollarStopShown = false;
	bool bLadderShownDown = false;
	bool bLookInitialised = false;
	FRadarThreatLamps RepeaterLamps;
	TWeakObjectPtr<URadarScopeComponent> CachedScope;
	double NextScopeSearchTime = 0.0;
	TArray<TWeakObjectPtr<AActor>> ReplacedParts;
	bool bReplacedPartsFound = false;

	/** The local gunner's own aim (this machine draws it instead of the replicated one while it is seated here). */
	bool bLocalAimActive = false;
	float LocalYawDeg = 0.0f;
	float LocalPitchDeg = 0.0f;
	double NextAimSendTime = 0.0;
	uint16 LastSentYawQ = 0;
	uint16 LastSentPitchQ = 0;

	// ---- Server ----

	bool bServerSeatWasOccupied = false;
	double LadderRollUpAt = -1.0;
	bool bManPending = false;
	FTimerHandle ManTimer;
};
