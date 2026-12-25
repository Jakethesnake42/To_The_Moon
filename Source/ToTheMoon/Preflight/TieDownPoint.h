// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "TieDownPoint.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A tie-down point on the hold floor beside a modelled D-ring (checklist item CARGO STRAPS, Docs/PreflightChecks_Plan.md
 *  Decision 2). One point straps one crate.
 *   - Strap: hold Use StrapHoldSeconds (1.5 s). The server picks the nearest manifest crate whose centre is within
 *     StrapRangeCm (1.6 m) of the point that is not held, not already strapped and moving slower than
 *     MaxStrapSpeedCmS (20 cm/s); in flight InFlightStrapRangeCm (2.5 m) and InFlightMaxStrapSpeedCmS (80 cm/s).
 *     Refusals: "No crate close enough", "Someone is holding it", "Let it settle",
 *     "Already strapped down", "This point is in use".
 *   - Unstrap: hold Use UnstrapHoldSeconds (1 s) on a point that holds a crate; the crate is let go where it is.
 *   - A strapped crate is locked through TTMShipMotionBridge::SetPropSecured (physics-netcode's secure switch).
 *  Item truth (every tie-down point reports the same): every crate aboard on the manifest (not forfeited, not removed)
 *  is strapped at some point. No crate aboard = true.
 *
 *  Server: strap rules, StrappedCrate, the secure switch; lets go of a crate that ends up far away (debug teleports).
 *  Clients: StrappedCrate replicates; each machine stretches the Hi-Vis band (two scaled segments of StrapBandMesh:
 *           point to the crate's near top edge, then across the top) while it is strapped. Cosmetic.
 *
 *  R3 Quick-Ratchet (UPG_QuickRatchet, Docs/RewardLoop_Plan.md "R3 build spec" 1), read live through
 *  UCompanyComponent::IsOwned:
 *   - the strap and unstrap holds x QuickRatchetHoldMultiplier (0.75 s / 0.5 s), fixed when each hold starts (server:
 *     OnUseStarted; client: the first read of its local hold), so a change mid-hold never cuts a hold short;
 *   - server, before lift-off: the self-latch. The candidate FindStrapCandidate picks (the nearest strappable crate in
 *     reach) straps itself when it is a cargo crate (never a bag) that was set down by hand
 *     (ACargoCrate::WasSetDownByHand) and has rested untouched (IsRestingUntouched, MaxStrapSpeedCmS) for
 *     StrapHoldSeconds x the multiplier, unless it rests on other cargo (IsRestingOnCargo, checked once per rest). When
 *     two free points both have the crate as their candidate, the nearer one latches it. Not while the point is pressed,
 *     popped or holds a crate.
 *   - every machine: the ratchet head (SM_TieDown_QuickRatchet) beside the D-ring while fitted, hidden while the point
 *     is popped, yawed 180 deg when its tag would face away from the aisle; the Fit-Out ripple; "zip-zip-clack"
 *     (SFX_QuickRatchetStrap) and a lever dip on a strap with the upgrade, SFX_QuickRatchetRelease on a hand unstrap
 *     (an unreliable multicast: live only).
 *  Place the actor on the floor at the D-ring (its location is the strap anchor). Never place one in the cargo doorway
 *  or the leaf's path: the kinematic door leaf passes through a strapped (secured) crate. Set Strap Band Mesh to a cube
 *  centred on its pivot (e.g. /Engine/BasicShapes/Cube) with a Hi-Vis material.
 */
UCLASS()
class ATieDownPoint : public APreflightControlBase
{
	GENERATED_BODY()

public:

	ATieDownPoint();

	virtual void Tick(float DeltaSeconds) override;

	// IUseInteractable. F5.7: while this is the hold's popped rail point (UShipRepairComponent::IsTieDownPopped) Use is
	// the wrench job "Bolt the rail" (RailBoltSeconds, refused with a crate on it) and the point cannot be strapped.
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSeconds() const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;
	virtual bool GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const override;
	virtual void DebugMakeTrue(TArray<FString>& OutLines) override;

	/** Any side: the crate strapped here, or null. */
	AActor* GetStrappedCrate() const { return StrappedCrate; }

	/** Any side: the point the crate is strapped to, or null. */
	static ATieDownPoint* FindPointStrapping(const AActor* Crate);

	/** Any side: every crate aboard on the manifest is strapped (the CARGO STRAPS truth). True with none aboard. */
	static bool AreAllAboardCratesStrapped(const UObject* WorldContextObject);

	/** Server: lets go of the strapped crate, if any (unstrap, mission reset). */
	void ReleaseStrap(const TCHAR* Why);

	/** Any side: the Quick-Ratchet's ratchet head is drawn here now (fitted, the mesh imported, the point not popped). */
	bool IsRatchetShown() const;

	/** Any side: the ratchet head is turned 180 deg (its tag faces the aisle). */
	bool IsRatchetFlipped() const { return bRatchetFlipped; }

	/** Local (the HUD, R3 editor round): how to let go of the held cargo crate so the Quick-Ratchet straps it. True with
	 *  OutHint ("Look down and let go: it straps itself" when the drop from where it is held would land faster than the
	 *  crate's SetDownMaxSpeedCmS, else "Let go: it straps itself") while Pawn holds a manifest cargo crate (never a bag),
	 *  the Quick-Ratchet is owned and self-latching, the ship has not lifted off, the crate would land on the floor (not
	 *  on cargo) and a free, unpopped point is within StrapRangeCm of where it would land. A guide only: the server's
	 *  set-down mark and self-latch decide. One down trace per call. */
	static bool GetLatchHintFor(const APawn* Pawn, FText& OutHint);

	/** Server: the crate the self-latch is timing here and for how long it has rested (s; -1 = none). Tests and logs. */
	AActor* GetSelfLatchCandidate(float& OutRestSeconds) const;

	/** Server, tests: the self-latch's rest check runs every tick instead of at SelfLatchCheckSeconds. */
	static void SetSelfLatchEveryTickForTest(bool bEveryTick);

	/** Tests: how many times a self-latch has run the crate's on-cargo traces in this process (once per rest). */
	static int32 GetOnCargoChecksForTest();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** A crate's centre must be this close to the point to be strapped (cm). Tuning (spec: 1.6 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down", meta = (ClampMin = "10", Units = "Centimeters"))
	float StrapRangeCm = 160.0f;

	/** A crate faster than this can't be strapped ("Let it settle"). Tuning (spec: 20 cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down", meta = (ClampMin = "0"))
	float MaxStrapSpeedCmS = 20.0f;

	/** In flight (lifted off, Launch to In-flight Events) the strap reach is longer: loose crates slide away from the rings (cm). Design call: 2.5 m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|In flight", meta = (ClampMin = "10", Units = "Centimeters"))
	float InFlightStrapRangeCm = 250.0f;

	/** In flight a crate slower than this counts as settled (the shake keeps everything creeping) (cm/s). Design call: 80 cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|In flight", meta = (ClampMin = "0"))
	float InFlightMaxStrapSpeedCmS = 80.0f;

	/** Any side: the strap reach and settle limit right now (in-flight values while the ship is away from the dock). */
	float GetCurrentStrapRangeCm() const;
	float GetCurrentMaxStrapSpeedCmS() const;

	/** Hold time to strap. Tuning (spec: 1.5 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down", meta = (ClampMin = "0", Units = "Seconds"))
	float StrapHoldSeconds = 1.5f;

	/** Hold time to unstrap. Tuning (spec: 1 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down", meta = (ClampMin = "0", Units = "Seconds"))
	float UnstrapHoldSeconds = 1.0f;

	/** R3: the Quick-Ratchet's ratchet head (SM_TieDown_QuickRatchet, pivot at the D-ring, +X along the rail). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tie-down|Quick-Ratchet")
	TObjectPtr<UStaticMeshComponent> RatchetMesh;

	/** R3: turn the ratchet head 180 deg where its tag (+Y face) would point away from the hold's centre line (art brief
	 *  R3.1). Off: the tag keeps whichever side the along-rail yaw gives it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|Quick-Ratchet")
	bool bRatchetFacesAisle = true;

	/** R3: extra yaw on the ratchet head (deg), on top of the yaw the code derives: the head's +X is laid along the ship's
	 *  aft axis (the rails run fore-aft), whatever the point's own yaw. Replaces RatchetYawDeg (R3 editor round), whose
	 *  saved 90 on BP_TieDownPoint no longer loads, so the heads are not turned twice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|Quick-Ratchet")
	float RatchetExtraYawDeg = 0.0f;

	/** R3: the self-latch's rest check runs this often on the server (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|Quick-Ratchet", meta = (ClampMin = "0", Units = "Seconds"))
	float SelfLatchCheckSeconds = 0.05f;

	/** Server: a strapped crate whose centre ends up further than this from the point is let go (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down", meta = (ClampMin = "50", Units = "Centimeters"))
	float StrapBreakDistanceCm = 300.0f;

	/** Band mesh (a box centred on its pivot, long along X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|Band")
	TObjectPtr<UStaticMesh> StrapBandMesh;

	/** Size of StrapBandMesh at scale 1 (cm). The engine cube is 100 x 100 x 100. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|Band")
	FVector StrapBandMeshSizeCm = FVector(100.0f, 100.0f, 100.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|Band", meta = (ClampMin = "0.1", Units = "Centimeters"))
	float StrapBandWidthCm = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tie-down|Band", meta = (ClampMin = "0.1", Units = "Centimeters"))
	float StrapBandThicknessCm = 1.0f;

	/** Band from the point to the crate's near top edge. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tie-down|Band")
	TObjectPtr<UStaticMeshComponent> BandRise;

	/** Band across the crate's top. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tie-down|Band")
	TObjectPtr<UStaticMeshComponent> BandTop;

private:

	/** Server (F5 art pass): players holding Use to bolt the popped rail (the hold's ratchet sound while any do). */
	TSet<TWeakObjectPtr<APlayerController>> RailBolters;

	/** Server: the crate Use would strap now, or null with the player-facing reason. */
	AActor* FindStrapCandidate(FText& OutRefusal) const;

	/** Server: straps Crate here and locks it. */
	void StrapCrate(AActor* Crate, const TCHAR* Why);

	/** The strap and unstrap hold right now (x QuickRatchetHoldMultiplier when the Quick-Ratchet is owned). */
	float GetStrapHoldSecondsNow() const;
	float GetUnstrapHoldSecondsNow() const;

	/** Server: one step of the self-latch (see the class comment). */
	void UpdateSelfLatch();
	void ResetSelfLatch();

	/** Server: the free point (no crate, not pressed, not popped) nearest to Crate whose own candidate is Crate. */
	ATieDownPoint* FindNearestPointLatching(AActor* Crate) const;

	/** Any side: the ratchet head's mesh, yaw and visibility from the fit, the popped state and the art. */
	void RefreshRatchet();

	/** UUpgradeFitSubsystem: an upgrade was fitted or removed on this machine. */
	void HandleUpgradeFit(FName ItemId, bool bOwned, bool bLive);
	FDelegateHandle UpgradeFitHandle;

	/** Every machine, live only: the Quick-Ratchet's strap (zip-zip-clack and the lever dip) or release sound. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastQuickRatchetCue(bool bStrap);

	void UpdateTickEnabled();

	UFUNCTION()
	void OnRep_StrappedCrate();

	/** Any side: band visibility and shape; tick on while strapped. */
	void RefreshBand();

	void PlaceBandSegment(UStaticMeshComponent* Segment, const FVector& From, const FVector& To) const;

	UPROPERTY(ReplicatedUsing = OnRep_StrappedCrate)
	TObjectPtr<AActor> StrappedCrate;

	/** R3: hold times fixed at the start of each hold. Server: per player (OnUseStarted to OnUseStopped). Client: the
	 *  local player's current hold (by its hold number). */
	TMap<TWeakObjectPtr<const APlayerController>, float> LockedHoldSeconds;
	mutable TWeakObjectPtr<const APlayerController> ClientLockedUser;
	mutable uint8 ClientLockedHoldId = 0;
	mutable float ClientLockedSeconds = -1.0f;

	/** Server: the self-latch's rest timer. LatchRestedCargo: the crate timed here was found resting on cargo (no new
	 *  traces until it is disturbed or another crate takes its place). */
	TWeakObjectPtr<AActor> LatchCandidate;
	double LatchRestStart = -1.0;
	double NextLatchCheckTime = 0.0;
	TWeakObjectPtr<AActor> LatchRestedOnCargo;

	/** Every machine: the Quick-Ratchet is fitted here (UUpgradeFitSubsystem). */
	bool bQuickRatchetFitted = false;
	bool bRatchetFlipped = false;
	bool bRatchetYawSet = false;
	/** The head's yaw relative to the point, before the flip: along the ship's aft axis plus RatchetExtraYawDeg. */
	float RatchetYawRel = 0.0f;
	/** Cosmetic: the lever dip on a strap (world time it started, -1 = none). */
	double RatchetDipStart = -1.0;
	double FitPuffAt = -1.0;
	bool bFitPuffClatter = false;
	double NextRatchetRefreshTime = 0.0;
};
