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

	UFUNCTION()
	void OnRep_StrappedCrate();

	/** Any side: band visibility and shape; tick on while strapped. */
	void RefreshBand();

	void PlaceBandSegment(UStaticMeshComponent* Segment, const FVector& From, const FVector& To) const;

	UPROPERTY(ReplicatedUsing = OnRep_StrappedCrate)
	TObjectPtr<AActor> StrappedCrate;
};
