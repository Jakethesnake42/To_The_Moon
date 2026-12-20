// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ArrivalTypes.generated.h"

class AActor;
class UCargoCrateType;

/** Log category for the arrival (docking), crate condition, the delivery zone, sign-off and receipt. */
DECLARE_LOG_CATEGORY_EXTERN(LogArrival, Log, All);

/**
 *  What is outside the cargo door (Docs/ArrivalUnload_Plan.md, Decision 3). Replicated on the launch sequence; every
 *  machine shows the matching set of level actors (tags ShipExterior_Dock / ShipExterior_Space / ShipExterior_Depot).
 */
UENUM(BlueprintType)
enum class EShipExterior : uint8
{
	/** Not lifted off this mission: the home dock (Boarding, Pre-flight Checks, after MissionStart). */
	HomeDock,
	/** Lifted off and not docked: starfield, pawn wall in the doorway, lost overboard checked. */
	Space,
	/** Docked at the destination depot (after the clamp): the depot berth outside the same door, no pawn wall. */
	Depot,
	/** Earth launch E1 (Docs/EarthLaunch_Plan.md): off-block until the takeoff. The field (ShipExterior_Ground) stays in
	 *  view with no collision, the home dock is gone, the pawn wall is on and lost overboard is checked ("lost on the
	 *  runway"). Appended last so Blueprint ordinals do not move. */
	Ground
};

/** A cargo crate's condition (Decision 4). Smashed is a Should (fragile crates, second hard impact); not used yet. */
UENUM(BlueprintType)
enum class ECargoCondition : uint8
{
	Intact,
	Damaged,
	Smashed
};

/** One crate's line on the delivery receipt (Decision 5). Pending = the receipt is not frozen yet. */
UENUM(BlueprintType)
enum class EDeliveryOutcome : uint8
{
	Pending,
	/** On the pad at sign-off. */
	Delivered,
	/** Aboard at lift-off, not lost, not on the pad at sign-off: "returned to sender" (fee now, no pay). */
	Undelivered,
	/** Lost overboard in flight or left on the dock at lift-off (stage 3): already charged. */
	Lost,
	/** Left on the dock at the end of Boarding (stage 2): already charged. */
	Forfeited
};

/** A crate's replicated condition (on UCargoItemComponent). */
USTRUCT(BlueprintType)
struct FCargoConditionState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	ECargoCondition Condition = ECargoCondition::Intact;

	/** Hard impacts counted this mission (the first one damages the crate). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	int32 DentCount = 0;

	/** Impact speed of the latest dent (cm/s), for the logs and CrateStatus. */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	float LastDentSpeedCmS = 0.0f;

	/** Server world time of the latest dent: machines only play the dent sound for a fresh one (a late joiner's first
	 *  update carries old dents and stays silent). */
	UPROPERTY(BlueprintReadOnly, Category = "Cargo")
	double LastDentServerTime = -1.0;
};

/** One crate on the delivery receipt. Live during Cargo Unload (bToDeliver, bOnPad), final once the receipt is frozen. */
USTRUCT(BlueprintType)
struct FDeliveryReceiptEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	FName ManifestId;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	TObjectPtr<UCargoCrateType> CrateType = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	TObjectPtr<AActor> Crate = nullptr;

	/** Aboard at lift-off and not lost since: counts toward the tally. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bToDeliver = false;

	/** The crate's centre is inside a delivery zone (live during Cargo Unload, final at the freeze). */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bOnPad = false;

	/** Was on the pad when the slot timer ran out (on time if delivered). */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bOnPadAtExpiry = false;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	EDeliveryOutcome Outcome = EDeliveryOutcome::Pending;

	/** Delivered after the slot timer ran out (pay cut at Payout, stage 6). */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bLate = false;

	/** Condition and dents (live copy during Cargo Unload, frozen with the receipt). */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	ECargoCondition Condition = ECargoCondition::Intact;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	int32 DentCount = 0;

	/** Fee charged at the freeze for this crate (undelivered), 0 otherwise. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	int32 FeeCharged = 0;
};

/** The whole delivery receipt, replicated as one struct on the game state (UCargoDeliveryComponent). Stage 6 reads it. */
USTRUCT(BlueprintType)
struct FDeliveryReceiptState
{
	GENERATED_BODY()

	/** Every crate on the manifest, sorted by id. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	TArray<FDeliveryReceiptEntry> Entries;

	/** True during Cargo Unload until the freeze: the 4 Hz tally runs and the sign button works. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bOpen = false;

	/** True once the receipt is frozen (once per mission, cleared by MissionStart). Outcomes are final. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bFrozen = false;

	/** The Cargo Unload slot timer ran out while the unload was open (crates not on the pad then are Late). */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bSlotExpired = false;

	/** Who signed ("" when the unload ended another way). */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	FString SignedBy;

	/** How the unload ended: "signed by Pat", "MissionNext to Refuel", "skipped Cargo Unload", ... */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	FString FrozenHow;

	/** Server world time of the freeze. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	double FrozenServerTime = 0.0;

	/** Slot time left at the freeze (s); negative = overtime. Only meaningful when bSlotTimed. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	float SlotSecondsLeftAtFreeze = 0.0f;

	/** Cargo Unload had a slot timer. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bSlotTimed = false;

	int32 CountToDeliver() const
	{
		int32 Count = 0;
		for (const FDeliveryReceiptEntry& Entry : Entries)
		{
			Count += Entry.bToDeliver ? 1 : 0;
		}
		return Count;
	}

	int32 CountOnPad() const
	{
		int32 Count = 0;
		for (const FDeliveryReceiptEntry& Entry : Entries)
		{
			Count += (Entry.bToDeliver && Entry.bOnPad) ? 1 : 0;
		}
		return Count;
	}

	int32 CountOutcome(EDeliveryOutcome Outcome) const
	{
		int32 Count = 0;
		for (const FDeliveryReceiptEntry& Entry : Entries)
		{
			Count += Entry.Outcome == Outcome ? 1 : 0;
		}
		return Count;
	}

	/** Every crate still to deliver is on the pad (also true with nothing to deliver): the 1 s sign-off. */
	bool IsTallyComplete() const { return CountOnPad() >= CountToDeliver(); }
};

/**
 *  Delivery money rules (Docs/ArrivalUnload_Plan.md, "Economy hooks"). Numbers: Docs/Economy.md
 *  (Data/Milestone3_Economy.csv), on UMissionTemplate (DeliveryFees). The undelivered fee is the crate type's ForfeitFee x UndeliveredFeeMultiplier.
 *  The pay multipliers are read by Payout (stage 6); stage 4 only records outcomes. Server only.
 */
USTRUCT(BlueprintType)
struct FDeliveryFees
{
	GENERATED_BODY()

	/** Undelivered crate ("returned to sender"): this x the type's forfeit fee, charged at the freeze. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees", meta = (ClampMin = "0"))
	float UndeliveredFeeMultiplier = 1.0f;

	/** Payout (stage 6): a Damaged crate is paid this share of its delivery pay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pay", meta = (ClampMin = "0", ClampMax = "1"))
	float DamagedPayMultiplier = 0.5f;

	/** Payout (stage 6): a Late crate is paid this share of its delivery pay (stacks with damage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pay", meta = (ClampMin = "0", ClampMax = "1"))
	float LatePayMultiplier = 0.8f;

	/** Should (not built): bonus for signing with every crate delivered intact and at least QuickTurnaroundMinSecondsLeft left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pay", meta = (ClampMin = "0"))
	int32 QuickTurnaroundBonus = 200;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pay", meta = (ClampMin = "0", Units = "Seconds"))
	float QuickTurnaroundMinSecondsLeft = 60.0f;
};

/**
 *  The docking timeline at Arrival (Docs/ArrivalUnload_Plan.md, Decision 2). PLACEHOLDERS, on UMissionTemplate
 *  (DockingTuning). Times are seconds after Arrival starts. The brake's push and jolts are tuned by physics-netcode on
 *  the placed AShipInteriorVolume; BrakeAccelG is only used when the volume has no docking brake tuning of its own.
 */
USTRUCT(BlueprintType)
struct FDockingTuning
{
	GENERATED_BODY()

	/** Whole Arrival: the director moves on at this time (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking", meta = (ClampMin = "1", Units = "Seconds"))
	float DockingSeconds = 12.0f;

	/** The nose-ward brake runs from BrakeStartSeconds to BrakeEndSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking", meta = (ClampMin = "0", Units = "Seconds"))
	float BrakeStartSeconds = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking", meta = (ClampMin = "0", Units = "Seconds"))
	float BrakeEndSeconds = 7.0f;

	/** Fallback brake push toward the nose (g) when the ship volume has no docking brake tuning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking", meta = (ClampMin = "0", UIMax = "1"))
	float BrakeAccelG = 0.25f;

	/** The clamps close: one kick to every loose body, a camera jolt on every screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clunk", meta = (ClampMin = "0", Units = "Seconds"))
	float ClampSeconds = 8.0f;

	/** Clunk kick sideways (velocity change, cm/s; across the ship's long axis). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clunk", meta = (ClampMin = "0"))
	float ClunkSidewaysCmS = 80.0f;

	/** Clunk kick upward (the little hop, cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clunk", meta = (ClampMin = "0"))
	float ClunkHopCmS = 30.0f;

	/** Random spread added per body (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clunk", meta = (ClampMin = "0"))
	float ClunkRandomSpreadCmS = 20.0f;

	/** Camera jolt at the clunk (1 = a full launch jolt). Cosmetic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clunk", meta = (ClampMin = "0"))
	float ClunkCameraJolt = 2.5f;

	/** The depot replaces the stars outside the door (exterior switch to Depot, pawn wall off). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking", meta = (ClampMin = "0", Units = "Seconds"))
	float ExteriorSwitchSeconds = 9.0f;
};
