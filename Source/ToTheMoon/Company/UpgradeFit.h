// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UpgradeFit.generated.h"

/**
 *  R3: a ship upgrade's part was fitted or removed on this machine (UUpgradeFitSubsystem). bLive false = the first read
 *  of the company (a late joiner, a level start): show it, no puff. bLive true = bought, returned, a company switch or a
 *  debug change seen live: the Fit-Out Crew ripple.
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnUpgradeFitChanged, FName /*ItemId*/, bool /*bOwned*/, bool /*bLive*/);

/** R3: how a crate got strapped (the per-run count economy-designer asked for). */
enum class ETTMStrapKind : uint8
{
	/** The Quick-Ratchet's self-latch (before lift-off). */
	SelfLatch,
	/** Hold Use by hand before lift-off. */
	HandBeforeLiftOff,
	/** Hold Use by hand in flight (after lift-off). */
	HandInFlight
};

/**
 *  R3 (Docs/RewardLoop_Plan.md "R3 build spec"): watches the ship upgrades' ownership on this machine and tells the parts.
 *
 *  Every machine, local: polls UCompanyComponent::IsOwned for the three R3 upgrades each frame (the replicated OwnedIds
 *  plus the ttm.Upgrade.Force override) and broadcasts OnFitChanged when one changes; the tie-down ratchets, the fuel
 *  port's collar and the seat cushions show from IsFitted. A live fit to owned also gives the HUD its 4 s
 *  "Fitted: Quick-Ratchet Tie-Downs" line (GetRecentFitLine). Nothing here replicates or decides a rule: the effects
 *  read UCompanyComponent::IsOwned themselves at the moment of use.
 *  Server: the per-run strap count (self-latched / by hand before lift-off / by hand in flight), reset at MissionStart
 *  by the tie-downs, logged once at lift-off and listed by ttm.Upgrade.Status.
 *  Debug (not in Shipping): ttm.Upgrade.Force <Id> <on|off|auto>, ttm.Upgrade.Status.
 */
UCLASS()
class TOTHEMOON_API UUpgradeFitSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static UUpgradeFitSubsystem* Get(const UObject* WorldContextObject);

	// UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Any side: the part for ItemId shows on this machine (false until the company has been read). */
	bool IsFitted(FName ItemId) const;

	/** Any side: the company has been read once (the first broadcast went out). */
	bool IsSeeded() const { return bSeeded; }

	FOnUpgradeFitChanged OnFitChanged;

	/** Local: "Fitted: Quick-Ratchet Tie-Downs" for FitLineSeconds after a live fit (the HUD). */
	bool GetRecentFitLine(FString& OutLine) const;

	/** Any side, cosmetic: the Fit-Out Crew's puff (NS_FitOutPuff, at Scale) and clatter (SFX_FitOutClatter), when imported. */
	static void PlayFitOutPuff(const UObject* WorldContextObject, const FVector& At, float Scale);
	static void PlayFitOutClatter(const UObject* WorldContextObject, const FVector& At);

	/** Any side: the ripple order of Actor among the actors of its class (sorted by X, then Y, then name), for the
	 *  staggered puffs; OutCount is how many there are. */
	static int32 GetRippleIndex(const AActor* Actor, int32& OutCount);

	// ---- Server: the per-run strap count ----

	void NoteStrap(ETTMStrapKind Kind);
	void ResetStrapCounts();
	int32 GetStrapCount(ETTMStrapKind Kind) const { return StrapCounts[static_cast<int32>(Kind)]; }

	/** "Straps this run: 3 self-latched, 1 by hand before lift-off, 0 by hand in flight". */
	FString DescribeStrapCounts() const;

	/** Lines for ttm.Upgrade.Status (this world). */
	void GetDebugLines(TArray<FString>& OutLines) const;

	/** The upgrades this watches (R3). */
	static const TArray<FName>& GetWatchedIds();

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	TMap<FName, bool> Fitted;
	bool bSeeded = false;

	FString FitLine;
	double FitLineTime = -1.0;

	int32 StrapCounts[3] = { 0, 0, 0 };
	/** Server: lift-off seen this mission (the strap count is logged once). */
	bool bLiftOffLogged = false;
};
