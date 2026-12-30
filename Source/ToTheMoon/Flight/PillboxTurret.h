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
class UPillboxGunComponent;
class UPillboxGunFeedbackComponent;
class URadarScopeComponent;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogPillbox, Log, All);

/** The gunner's aim, replicated as two uint16 (the turret frame: yaw 0 = the nose, 0..360; pitch -90..+90), with the
 *  gunner's send time and the manning it belongs to, so other machines can play it back smoothly. */
USTRUCT()
struct FPillboxAimNet
{
	GENERATED_BODY()

	UPROPERTY()
	uint16 YawQ = 0;

	/** 32768 = level. */
	UPROPERTY()
	uint16 PitchQ = 32768;

	/** The gunner's clock when it sent this aim (ms, wraps every 65.5 s): spaces the samples as they were sent. */
	UPROPERTY()
	uint16 StampMs = 0;

	/** Bumped by the server each time someone mans the seat: a new gunner's aims never blend with the last one's. */
	UPROPERTY()
	uint8 Epoch = 0;

	/** False for the server's own start aim at the man (no gunner clock yet). */
	UPROPERTY()
	bool bFromGunner = false;

	static uint16 QuantizeYaw(float YawDeg);
	static uint16 QuantizePitch(float PitchDeg);
	float GetYawDeg() const;
	float GetPitchDeg() const;
};

/**
 *  Pillbox P2, gameplay-coder: the gun's numbers as this game uses them (the Pillbox.* rows of Data/Milestone5_Rewards.csv
 *  through TTMRewardsTuning, over the components' own defaults). Every machine loads them itself at BeginPlay (one cooked
 *  table per build); the server's copy is replicated, and a client whose own differs takes the server's (and logs it),
 *  so the prediction, the bolts and the split fragments run on the same numbers everywhere.
 */
USTRUCT()
struct FPillboxGunTuningNet
{
	GENERATED_BODY()

	UPROPERTY() bool bValid = false;
	UPROPERTY() float BoltsPerSecond = 0.0f;
	UPROPERTY() float BoltSpeedMs = 0.0f;
	UPROPERTY() float BoltRangeM = 0.0f;
	UPROPERTY() float AimHelpM = 0.0f;
	UPROPERTY() int32 MediumHits = 0;
	UPROPERTY() float HeatPerBolt = 0.0f;
	UPROPERTY() float CoolPerSecond = 0.0f;
	UPROPERTY() float CoolDelaySeconds = 0.0f;
	UPROPERTY() float OverheatLockSeconds = 0.0f;
	UPROPERTY() float HeatAfterLock = 0.0f;
	UPROPERTY() float RewindMaxSeconds = 0.0f;
	UPROPERTY() float SplitSpeedMs = 0.0f;
	UPROPERTY() float FragmentOffsetM = 0.0f;

	bool Matches(const FPillboxGunTuningNet& Other) const;
	FString Describe() const;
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
 *  Watchers (physics-netcode): the aim is stamped with the gunner's clock and played back 0.1 s behind the newest sample,
 *  interpolated the short way round 0/360 (a lost send is bridged by its neighbours); the gunner sends at 20 Hz while
 *  it moves, once more where it stops and 4 Hz at rest, so the last aim always arrives. A new manning (Epoch) or a late
 *  joiner's first copy snaps.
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

	/** Any side: the pull cord's Use zone. Use counts only there: a trace that hits the collar, dome or barrels finds
	 *  nothing usable (AToTheMoonPlayerController::TraceForUsable). */
	UBoxComponent* GetCordUseZone() const { return CordUseZone; }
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

	/** The aim (turret frame) the bubble follows on this machine: the gunner's own camera on the gunner's machine, else
	 *  the replicated aim played back (AimPlaybackDelaySeconds behind, between the samples). */
	void GetAimDeg(float& OutYawDeg, float& OutPitchDeg) const;

	/** The newest replicated aim (turret frame), not played back. */
	void GetLatestAimDeg(float& OutYawDeg, float& OutPitchDeg) const;

	/** Tests (server, not in Shipping; does nothing there): take this aim as if the seated gunner had sent it now, gunner
	 *  or not (ttm.PillboxTest collide turns the bubble under a pawn standing on it). */
	void DebugTakeAim(float YawDeg, float PitchDeg);

	/** The dome's still collision copy (tests). */
	const UStaticMeshComponent* GetBubbleCollision() const { return BubbleCollision; }
	const UStaticMeshComponent* GetBarrel(bool bRight) const { return bRight ? BarrelRight : BarrelLeft; }

	/** The repeater's lamps as shown on this machine (bCollisionLit: the repeater's own 1 Hz blink). */
	const FRadarThreatLamps& GetRepeaterLamps() const { return RepeaterLamps; }

	/** True when the repeater shows on the band strip (SM_Pillbox_BandRepeater imported), false on the cockpit bar fallback. */
	bool IsRepeaterOnBand() const { return bRepeaterOnBand; }

	/** Tests (hudshots): the repeater strip, to find its ends on screen. */
	const UStaticMeshComponent* GetRepeaterBar() const { return RepeaterBar; }

	/** Any side: where the seated gunner's pelvis goes (world: the bubble's SeatPose socket, else SeatPoseFallback in the
	 *  turret frame) and the way the body faces (world yaw, deg: the bubble's as shown here). */
	void GetSeatPose(FVector& OutPelvisWorld, float& OutFacingYawDeg) const;

	/** The heat needle (Docs/Art/Pillbox_Brief.md, build_pillbox.py PB_HEAT: 210 - 240 x heat): its turn about the dial's Z
	 *  at heat 0 and at heat 1 (deg), and how fast it swings to the heat shown (deg/s, so a pull-back never jumps). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun")
	float NeedleColdDeg = 210.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun")
	float NeedleHotDeg = -30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gun", meta = (ClampMin = "10"))
	float NeedleSwingDegS = 600.0f;

	/** The fixed exposure for the seated gunner in space (EV100): ttm.Pillbox.SpaceEV when it is set, else SpaceExposureEV100. */
	float GetSpaceExposureEV100() const;

	/** The barrels' lowest pitch at a yaw (turret frame): the collar stop aft, else the seat's -5. */
	float GetBarrelPitchFloorDeg(float YawDeg) const;

	/** Pillbox P2: the gun (heat, SAFE, the shot test, bolts; Flight/PillboxGun.h). */
	UPillboxGunComponent* GetGun() const { return Gun; }

	/** Pillbox P2: the gun's sounds, flashes, steam, SAVE cue and barks on this machine (Flight/PillboxGunFeedback.h). */
	UPillboxGunFeedbackComponent* GetFeedback() const { return Feedback; }

	/** Pillbox P2: the tuning in use on this machine (the Pillbox.* rows; see FPillboxGunTuningNet), and the server's. */
	const FPillboxGunTuningNet& GetLocalTuning() const { return LocalTuning; }
	const FPillboxGunTuningNet& GetServerTuning() const { return ServerTuning; }
	/** The one applied here: the server's once a client has it, else this machine's own. */
	const FPillboxGunTuningNet& GetTuningInUse() const;

	/** The collar (the steam is attached to its SteamVent socket). */
	UStaticMeshComponent* GetCollarMesh() const { return CollarMesh; }

	/** Any side: the collar's SteamVent (into the cabin, +X down) and the heat dial's needle hub, in the world. */
	FTransform GetSteamVentWorld() const;
	FVector GetNeedleWorld() const;

	/** Any side: the needle's turn as shown here (deg about the dial's Z) and the lamps (tests). */
	float GetShownNeedleDeg() const { return ShownNeedleDeg; }
	bool IsSafeLampLit() const { return bSafeLampLit; }
	bool IsHotLampLit() const { return bHotLampLit; }

	/** Any side: GunnerEye in the world (the seated gunner's camera; the bolts' eye line). */
	FVector GetGunnerEyeWorld() const;

	/** Any side: a barrel's muzzle in the world (its Muzzle socket, else its tip). */
	FVector GetMuzzleWorld(bool bRight) const;

	/** One line: "fitted yes | gunner Jake | ladder down | aim 123/10 | bubble 120 | barrels 10 | collar no | SAFE". */
	FString DescribeState() const;

	/** Tests: every socket-attached part (barrels, needle, SAFE / HOT, the repeater strip on the bubble and its six
	 *  lenses) against where its socket says it should be, in world space; a lens also has to sit on the strip (inside
	 *  its bounds, 1 cm slack). One line per part; returns the worst gap (cm, deg) and whether all are within MaxCm /
	 *  MaxDeg and on the strip. */
	bool CheckAttachments(TArray<FString>& OutLines, float MaxCm, float MaxDeg, float& OutWorstCm, float& OutWorstDeg) const;

	// ---- Local (the seated gunner's machine) ----

	/** The gunner's camera as an aim (world control rotation): turns this machine's bubble and sends the aim at 20 Hz. */
	void SetLocalAim(APlayerController* PC, const FRotator& ControlRotation);

	/** Pillbox P2: the gunner's machine sends this aim (turret frame) at once, ahead of a shot (UPillboxGunComponent::
	 *  LocalTryFire), so the server checks the shot against where the gunner looks now, not up to one send gap ago. */
	void SendLocalAimNow(APlayerController* PC, float YawDeg, float PitchDeg);

	/** The trigger on SAFE: the dry click (this machine only). */
	void PlayDryClick() const;

	// ---- Server ----

	/** The cord: the ladder drops, then User is seated (0.4 s). False with a refusal. */
	bool ServerMan(APlayerController* User, FText& OutRefusal);

	/** Puts the gunner down (under the hatch). */
	void ServerDropGunner(const TCHAR* Why);

	/** The seated client's aim (AToTheMoonPlayerController::ServerPillboxAim), sent at StampMs on its clock. Ignored
	 *  unless PC's pawn is the gunner, and when older than the last one taken (unreliable sends can be lost, never
	 *  replayed). */
	void ServerReceiveAim(APlayerController* PC, uint16 YawQ, uint16 PitchQ, uint16 StampMs);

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

	/** The server takes the cord only from a player whose eyes are this close to it (cm: the Use reach and its lag slack). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "50"))
	float CordReachCm = 350.0f;

	/** The seated client sends its aim this often (Hz) while it changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox", meta = (ClampMin = "1"))
	float AimSendHz = 20.0f;

	/** And this often while it holds still: the sends are unreliable, so the last aim is sent again until one arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0.5"))
	float AimRestResendHz = 4.0f;

	/** Where the aim stops it is sent at AimSendHz for this long more (s) before falling to the rest rate: a lost stop
	 *  then costs one send gap, not a rest gap (at 200 ms and 2 % loss the bubble otherwise paused short of the stop). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0"))
	float AimStopTailSeconds = 0.2f;

	/** Other machines play the aim back this far behind the newest sample (s): two sends, so one lost send (2 % loss)
	 *  or a late packet is bridged by the samples either side instead of a stop and a jump. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0"))
	float AimPlaybackDelaySeconds = 0.1f;

	/** When the samples run out (more than one lost in a row), the aim carries on its way for at most this long (s),
	 *  then holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Net", meta = (ClampMin = "0"))
	float AimExtrapolateMaxSeconds = 0.1f;

	/** The seated gunner's pelvis (turret frame, cm) when the bubble has no SeatPose socket: HF Z 352. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Gunner")
	FVector SeatPoseFallback = FVector(-2.0f, 0.0f, -18.0f);

	/** Fixed exposure while the Rock-Buster is manned and the exterior is Space (EV100, Min = Max; Docs/Art/Pillbox_Brief.md
	 *  "Review 2"): local, on the seated gunner's camera. -1.25 measured best in the P1 visual round (editor-operator,
	 *  30 Dec). ttm.Pillbox.SpaceEV overrides it live (not in Shipping). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Exposure")
	float SpaceExposureEV100 = -1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Exposure", meta = (ClampMin = "0"))
	float SpaceBloomIntensity = 0.15f;

	/** The override blends in and out over this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Exposure", meta = (ClampMin = "0"))
	float SpaceExposureBlendSeconds = 0.3f;

	/** The repeater's COLLISION lens blinks at this rate (Hz) and duty (lit share) while a collision is called; ROCK is steady. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Repeater", meta = (ClampMin = "0.1"))
	float RepeaterCollisionBlinkHz = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Repeater", meta = (ClampMin = "0.05", ClampMax = "1"))
	float RepeaterCollisionBlinkDuty = 0.5f;

	/** The repeater's six lens meshes' scale on their sockets (the cockpit lenses on the narrower band strip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pillbox|Repeater")
	FVector RepeaterLensScale = FVector(1.0f, 1.0f, 1.0f);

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
	/** The repeater strip on the dome band (ThreatRepeater socket); RepeaterBarMeshAsset (the cockpit's bar) until it exists. */
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> RepeaterBandMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> RepeaterBarMeshAsset;
	/** The band strip's own lenses (used with RepeaterBandMeshAsset; the cockpit lenses below go with the bar fallback). */
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BandRockOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BandRockOnMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BandCollisionOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BandCollisionOnMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BandArrowOffMeshAsset;
	UPROPERTY(EditAnywhere, Category = "Pillbox|Art") TSoftObjectPtr<UStaticMesh> BandArrowOnMeshAsset;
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
	/** The dome's collision: the bubble mesh, hidden, on the collar's Bubble socket, never turning. */
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> BubbleCollision;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> BarrelLeft;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> BarrelRight;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UStaticMeshComponent> NeedleMesh;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UPillboxGunComponent> Gun;
	UPROPERTY(VisibleAnywhere, Category = "Pillbox") TObjectPtr<UPillboxGunFeedbackComponent> Feedback;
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
	void OnRep_ServerTuning();

	/** Any side: the Pillbox.* rows over the gun's and field's defaults (LocalTuning), applied; the server replicates it. */
	void LoadTuning();
	void ApplyTuning(const FPillboxGunTuningNet& Tuning);
	/** The field (on the game state) can arrive after the turret on a client: the split numbers go on it once it is here. */
	bool bTuningOnField = false;

	/** Any side: the needle, SAFE and HOT lamps from the gun (UpdateLook). */
	void UpdateGunLook(float DeltaSeconds, bool bSnap);

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Any side: the meshes on their components and sockets (again once they are imported). */
	void ApplyMeshes();

	/** The repeater lens mesh for Kind (0 ROCK, 1 COLLISION, 2 an arrow) lit or dark, from the band's set or the bar's. */
	const TSoftObjectPtr<UStaticMesh>& GetRepeaterLensAsset(int32 Kind, bool bLit) const;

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

	UPROPERTY(ReplicatedUsing = OnRep_ServerTuning)
	FPillboxGunTuningNet ServerTuning;

	FPillboxGunTuningNet LocalTuning;
	float ShownNeedleDeg = 210.0f;
	bool bSafeLampLit = true;
	bool bHotLampLit = false;

	// ---- Any side ----

	bool bShownFitted = false;
	bool bFitSeen = false;
	float ShownYawDeg = 0.0f;
	float ShownPitchDeg = 0.0f;
	bool bCollarStopShown = false;
	bool bLadderShownDown = false;
	bool bLookInitialised = false;
	FRadarThreatLamps RepeaterLamps;
	double RepeaterCollisionSince = 0.0;
	bool bRepeaterOnBand = false;
	TWeakObjectPtr<URadarScopeComponent> CachedScope;
	double NextScopeSearchTime = 0.0;
	TArray<TWeakObjectPtr<AActor>> ReplacedParts;
	bool bReplacedPartsFound = false;

	/** The local gunner's own aim (this machine draws it instead of the replicated one while it is seated here). */
	bool bLocalAimActive = false;
	float LocalYawDeg = 0.0f;
	float LocalPitchDeg = 0.0f;
	double NextAimSendTime = 0.0;
	double LastAimSendTime = -1.0e9;
	uint16 LastSentYawQ = 0;
	uint16 LastSentPitchQ = 0;
	/** SendLocalAimNow's last stamp (one forced send per ms). */
	uint16 LastForcedStampMs = 0;
	/** The last send that carried a change: AimStopTailSeconds after it the 20 Hz slots still send (the stop, repeated). */
	double LastAimMoveSendTime = -1.0e9;

	/** Watchers: the aim samples as sent (the gunner's clock unwrapped, s; yaw unwrapped, deg) and when they arrived
	 *  here (real time, s). Played back AimPlaybackDelaySeconds behind the newest (APillboxTurret::UpdateAimPlayback). */
	struct FAimSample
	{
		double SentS = 0.0;
		double ArrivedS = 0.0;
		float YawDeg = 0.0f;
		float PitchDeg = 0.0f;
	};
	TArray<FAimSample, TInlineAllocator<48>> AimSamples;
	bool bAimStampSeen = false;
	uint16 LastAimStampMs = 0;
	uint8 AimEpochSeen = 0;
	bool bAimEpochSeen = false;
	float PlaybackYawDeg = 0.0f;
	float PlaybackPitchDeg = 10.0f;
	/** The look snaps to the next playback (the first aim this machine sees: a late joiner). */
	bool bSnapLookPending = false;
	double BeginPlayRealS = 0.0;

	/** Watchers: one replicated aim in (server: from ServerReceiveAim and the man; clients: OnRep_Aim). */
	void PushAimSample(const FPillboxAimNet& Sample);

	/** Watchers: PlaybackYawDeg / PlaybackPitchDeg for this frame. */
	void UpdateAimPlayback();

	// ---- Server ----

	/** The last stamp taken from this manning's gunner (older or equal sends are dropped). */
	bool bServerAimStampValid = false;
	uint16 ServerAimStampMs = 0;
	/** Real time (s) the last gunner aim was taken: after a long gap the 16-bit stamp may have wrapped past half. */
	double ServerAimTakenRealS = -1.0;

	bool bServerSeatWasOccupied = false;
	/** Pillbox P3, server: UCompanyComponent::GetLoadSerial last seen; a company load (CompanyLoad, CompanyNew) puts the
	 *  gunner down. -1 before the first look. */
	int32 SeenCompanyLoadSerial = -1;
	double LadderRollUpAt = -1.0;
	bool bManPending = false;
	FTimerHandle ManTimer;
};
