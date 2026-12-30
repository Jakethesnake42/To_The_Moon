// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Mission/MissionTypes.h"
#include "CompanyTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogCompany, Log, All);

namespace TTMCompany
{
	/** The host's company slots (Docs/RewardLoop_Plan.md section 1): 1 to CompanySlotCount. */
	constexpr int32 CompanySlotCount = 3;

	/** The longest company name the rename takes (characters). */
	constexpr int32 CompanyNameMaxLength = 48;
}

/** R3 (Docs/RewardLoop_Plan.md "R3 build spec"): the catalogue ids of the ship upgrades that change play. */
namespace TTMUpgrades
{
	inline FName QuickRatchet() { static const FName Id(TEXT("UPG_QuickRatchet")); return Id; }
	inline FName LongHose() { static const FName Id(TEXT("UPG_LongHose")); return Id; }
	inline FName PaddedSeats() { static const FName Id(TEXT("UPG_PaddedSeats")); return Id; }
	/** Pillbox P1 (RewardLoop_Plan "Pillbox build spec"): the Rock-Buster turret. InShop 0 until P3 (ttm.Upgrade.Force). */
	inline FName Pillbox() { static const FName Id(TEXT("UPG_Pillbox")); return Id; }
}

/**
 *  R3: the ship upgrades' effects. The defaults ARE the Upgrade rows of Data/Milestone5_Rewards.csv (economy-designer owns
 *  them; keep the two in step). Upgrade.QuickRatchetSetDownMaxSpeedCmS is physics-netcode's (ACargoCrate's set-down mark),
 *  not here. On UCompanyComponent (EditDefaultsOnly); read with UCompanyComponent::GetUpgradeTuning on any side.
 */
USTRUCT(BlueprintType)
struct FUpgradeTuning
{
	GENERATED_BODY()

	/** Upgrade.QuickRatchetSelfLatch: with UPG_QuickRatchet, before lift-off a crate set down by hand on a free tie-down
	 *  spot straps itself after StrapHoldSeconds x QuickRatchetHoldMultiplier at rest with nobody holding it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrades|Quick-Ratchet")
	bool bQuickRatchetSelfLatch = true;

	/** Upgrade.QuickRatchetHoldMultiplier: the strap and unstrap holds (and the self-latch's rest time) x this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrades|Quick-Ratchet", meta = (ClampMin = "0.05", ClampMax = "1"))
	float QuickRatchetHoldMultiplier = 0.5f;

	/** Upgrade.LongHoseLengthCm: the depot hose's length at refuel open with UPG_LongHose (as built: 1200). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrades|Long-Reach Hose", meta = (ClampMin = "100", Units = "Centimeters"))
	float LongHoseLengthCm = 1800.0f;

	/** Upgrade.LongHoseClampEvery: the coupling holds the 1st, 1+N th, 1+2N th... unbraced surge of each refuel (2: every
	 *  other one). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrades|Long-Reach Hose", meta = (ClampMin = "1"))
	int32 LongHoseClampEvery = 2;

	/** Upgrade.PaddedSeatMoodLossMultiplier: a seated passenger's mood losses x this with UPG_PaddedSeats (never the
	 *  thrown-from-seat one; gains unchanged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrades|Padded Seats", meta = (ClampMin = "0", ClampMax = "1"))
	float PaddedSeatMoodLossMultiplier = 0.6f;
};

/**
 *  The bank's tuning (Docs/RewardLoop_Plan.md section 1, Docs/Economy.md "Other decisions in this pass" 4). The
 *  defaults ARE the Bank rows of Data/Milestone5_Rewards.csv (economy-designer owns them; keep the two in step). On
 *  UCompanyComponent (EditDefaultsOnly).
 */
USTRUCT(BlueprintType)
struct FCompanyTuning
{
	GENERATED_BODY()

	/** Bank.StartingBalance: Gibby's start-up float on a new company (credits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company")
	int32 StartingBalance = 1000;

	/** Bank.DebtFloor: a statement never closes below this (credits); the rest is written off. Economy R2 (f889184):
	 *  -2,250 for a crew of two or more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company")
	int32 DebtFloor = -2250;

	/** Bank.DebtFloorSolo: the floor for a crew of one (credits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company")
	int32 DebtFloorSolo = -2000;

	/** Bank.EasyCreditRate: Gibby's Easy Credit interest, percent of the debt, on each statement that ends in debt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company", meta = (ClampMin = "0"))
	float EasyCreditRatePercent = 10.0f;

	/** Bank.EasyCreditMinimum: the smallest Easy Credit line (credits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company", meta = (ClampMin = "0"))
	int32 EasyCreditMinimum = 50;

	/** Bank.ShopClosedBelow: CREDIT HOLD (team purchases refused, R2) while the bank is below this (credits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company")
	int32 ShopClosedBelow = 0;

	/** Shop.CountersignSeconds (R2): a team order waits this long for a second crew member's signature (solo needs none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company|Shop", meta = (ClampMin = "1", Units = "Seconds"))
	float CountersignWindowSeconds = 20.0f;

	/** Shop.RefundFullUntilGate (R2): purchases from this Hangar visit can be returned for the price paid until the gate opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company|Shop")
	bool bFullRefundUntilGateOpens = true;

	/** R2 [Claude, 25 Dec 2026]: the hold on the lectern that countersigns (or cancels your own order), and on the gate lever. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company|Shop", meta = (ClampMin = "0.1", Units = "Seconds"))
	float CountersignHoldSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company|Shop", meta = (ClampMin = "0.1", Units = "Seconds"))
	float GateLeverHoldSeconds = 1.0f;

	/** R2 review [Claude, 25 Dec 2026]: letting go of the lectern's hold within this long is a tap and opens the book (so
	 *  a crewmate can read before signing and the requester can reach CANCEL). Server time, so lag barely moves it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Company|Shop", meta = (ClampMin = "0.05", Units = "Seconds"))
	float LecternTapSeconds = 0.4f;
};

/** R2: what a player does at Gibby's Wish Book (UCompanyComponent::ServerShopAction). */
UENUM(BlueprintType)
enum class EWishBookAction : uint8
{
	/** ORDER: solo, paid and fitted at once; two or more, a pending order for another crew member to countersign. */
	Order,
	/** Another crew member's 1 s hold on the lectern: the pending order is paid and fitted. */
	Countersign,
	/** The requester or the host drops the pending order (nothing was spent). */
	Cancel,
	/** RETURN: an item bought in this Hangar visit goes back for the price paid (the buyer or the host). */
	Return
};

/** R2 (Docs/RewardLoop_Plan.md "R2 build spec" 5): a team order waiting for a countersign. Replicated, never saved. */
USTRUCT(BlueprintType)
struct FCompanyPendingOrder
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	FName ItemId;

	/** The price at the order (credits). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 Price = 0;

	/** UCrewLossSubsystem::GetPlayerKey of the requester (the net id, else the name) and their name. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	FString RequesterKey;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	FString RequesterName;

	/** Server world time the window closes (AGameStateBase::GetServerWorldTimeSeconds). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	double EndServerTime = 0.0;

	/** "REQUISITION No. 0042". */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 RequisitionNo = 0;
};

/**
 *  The company record (Docs/RewardLoop_Plan.md section 4): every finished run counts, whatever the stamp. R1 counts the
 *  four the run summary gives; PlatesWelded, SpacewalksCompleted and RocksBusted stay 0 until their stage (R2) counts
 *  them. Saved and replicated.
 */
USTRUCT(BlueprintType)
struct FCompanyRecord
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 RunsCompleted = 0;

	/** Passenger and mixed runs. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 PassengerRunsCompleted = 0;

	/** Runs that went through an asteroid field (the statement paid hazard pay). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 FieldRunsCompleted = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 ExemplaryStamps = 0;

	/** R2. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 PlatesWelded = 0;

	/** R2. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 SpacewalksCompleted = 0;

	/** R2; Pillbox P2 counts it (every rock the Rock-Buster busted, at each banked run). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 RocksBusted = 0;

	/** Pillbox P2: busts that were saves (a rock that would have hit the ship). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 RocksSaved = 0;
};

/** Gibby's Easy Credit, over the company's life (saved; the per-statement lines are on FCompanyRunLedger). */
USTRUCT(BlueprintType)
struct FCompanyEasyCredit
{
	GENERATED_BODY()

	/** Statements that ended in debt (each one billed interest). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 StatementsInDebt = 0;

	/** Every Easy Credit line ever billed (credits). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 InterestPaid = 0;

	/** Every credit Gibby wrote off at the floor ("Gibby forgives. Gibby never forgets."). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 WrittenOff = 0;
};

/**
 *  Stage 17 V4, the abandoned flight (Docs/Economy.md "Vitals and death: the money", Quitting): from lift-off the host's
 *  save holds the bill a TOTAL LOSS would make now, with no body recovered. Refreshed at every phase change, cleared when
 *  Payout banks the statement. A save that still holds one on load is applied as the statement "Abandoned flight".
 */
USTRUCT(BlueprintType)
struct FCompanyPendingFlight
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	bool bValid = false;

	/** Credits the statement bills (positive). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 Amount = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	FString ContractName;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	TArray<FString> CrewNames;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	EMissionRunType RunType = EMissionRunType::Cargo;
};

/** One company: what UTTMCompanySave holds and UCompanyComponent replicates. */
USTRUCT(BlueprintType)
struct FCompanyData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	FString CompanyName;

	/** Credits. Can be below zero (never below the debt floor after a statement). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 Bank = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	FCompanyRecord Record;

	/** R2-R5: owned upgrades, decor and liveries (catalogue ids). Empty in R1. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	TArray<FName> OwnedIds;

	/** R5: the chosen livery (None = the house paint). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	FName PaintId;

	/** R2: upgrade vouchers held (SideGigs, at most 3). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	int32 Vouchers = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	FCompanyEasyCredit EasyCredit;

	/** Stage 17 V4 (save version 2): the flight in progress, if the host never reached Payout. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Company")
	FCompanyPendingFlight PendingFlight;
};

/**
 *  The ledger strip for this run's statement (Docs/RewardLoop_Plan.md section 10): opening + net - Easy Credit +
 *  written off = closing. Built on the server when Payout starts, kept in step with any rebuild of the statement while in
 *  Payout, cleared by MissionStart.
 */
USTRUCT(BlueprintType)
struct FCompanyRunLedger
{
	GENERATED_BODY()

	/** False until this mission's statement was banked (the strip stays hidden). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 Opening = 0;

	/** The statement's NetProfit, as built (never recomputed here). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 Net = 0;

	/** Gibby's Easy Credit interest taken (a positive amount; 0 when the statement does not end in debt). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 EasyCredit = 0;

	/** Credits written off at the floor (a positive amount). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 WrittenOff = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 Closing = 0;

	/** The floor this statement used (solo or crew). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 Floor = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	bool bSolo = false;

	/** The closing balance is below ShopClosedBelow. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	bool bCreditHold = false;

	/** Pillbox P3: the book's pages this run's record unlocked (TTMCatalogue::GetNewlyUnlockedIds against the opening
	 *  record), each shown as TTMCatalogue::GetUnlockLine. Only a statement that crosses the threshold has one, so a
	 *  company gets each line once (not after a load, not again for a late joiner after the run). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	TArray<FName> NewInCatalogue;
};

/** UCompanyComponent's replicated state: everyone sees the company (late joiners too). */
USTRUCT(BlueprintType)
struct FCompanyNetState
{
	GENERATED_BODY()

	/** The host's slot (1-3); 0 before the company is loaded. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 Slot = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	FCompanyData Company;

	/** CREDIT HOLD: the bank is below ShopClosedBelow. R2's catalogue reads it; nothing else uses it yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	bool bCreditHold = false;

	/** The last write of the company save failed (set on a failure, cleared by the next successful write): the bank on
	 *  screen is not on disk. The ledger strip shows NOT SAVED; only the host can do anything about it. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	bool bSaveFailed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	FCompanyRunLedger Ledger;

	/** Goes up on every change (UI refreshes on it). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 ChangeSerial = 0;

	/** R2: the team order waiting for a countersign (one per company). Not saved. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	FCompanyPendingOrder PendingOrder;

	/** R2: the ids bought in this Hangar visit (RETURN on their pages); cleared when the gate opens. The prices paid stay on
	 *  the server. Not saved. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	TArray<FName> ReturnableIds;

	/** R2: who bought each of ReturnableIds (same order; UCrewLossSubsystem::GetPlayerKey), so the panel shows RETURN to the
	 *  buyer and the host only. */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	TArray<FString> ReturnableBuyerKeys;

	/** R2 cosmetics, every machine (seeded at the first read, so a late joiner hears nothing): the capsule went up the
	 *  tube (an order sent, a countersign, a return), a purchase was paid (the till). */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 TubeSerial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Company")
	int32 PaidSerial = 0;

	/** R2: the listen-server host's name (the company and its save are theirs), for "<host> opens the gate". */
	UPROPERTY(BlueprintReadOnly, Category = "Company")
	FString HostName;
};
