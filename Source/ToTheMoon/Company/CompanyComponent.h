// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Company/CompanyTypes.h"
#include "Mission/MissionTypes.h"
#include "CompanyComponent.generated.h"

class AController;
class AGameModeBase;
class APlayerController;
class UTTMCompanySave;
struct FRunSummary;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCompanyStateChangedSignature);

/**
 *  The company and its bank (Docs/RewardLoop_Plan.md sections 1, 9 and 10; stage R1). On the game state (found with
 *  Get). Replicated to everyone, late joiners included.
 *
 *  Server (the listen-server host):
 *  - BeginPlay loads the host's active company (the slot saved most recently, UTTMCompanySave). With none on disk it
 *    makes a new one in slot 1 ("Gopher Spacelines Franchise #0042", Bank.StartingBalance) and saves it.
 *  - Payout starts (the first build of this mission's run summary): opening = the bank; the statement's net goes in,
 *    then Gibby's Easy Credit and the floor (ComputeLedger). The bank, the record and the Easy Credit totals are written
 *    to the save at once. Any rebuild of the statement in Payout is applied against the same opening, so a late fee
 *    moves the bank once and the run is never paid twice. MissionStart clears the ledger and opens the next run.
 *  - Stage 17 V4: from lift-off the save holds the abandoned-flight bill (refreshed at every phase change, cleared when
 *    Payout banks); a host who quits mid-run gets it as the statement "Abandoned flight" (SEE ME) on the next load.
 *  - The debug company menu (RunDebugCommand) until there is a main menu.
 *  Clients: read the replicated FCompanyNetState (the ledger strip, CREDIT HOLD).
 */
UCLASS(ClassGroup = (Company), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UCompanyComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCompanyComponent();

	/** Finds the company on the world's game state. Works on server and clients. */
	static UCompanyComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	UFUNCTION(BlueprintPure, Category = "Company")
	const FCompanyNetState& GetNetState() const { return NetState; }

	UFUNCTION(BlueprintPure, Category = "Company")
	int32 GetBank() const { return NetState.Company.Bank; }

	/** CREDIT HOLD: the bank is below Bank.ShopClosedBelow (R2's catalogue refuses team purchases). */
	UFUNCTION(BlueprintPure, Category = "Company")
	bool IsCreditHold() const { return NetState.bCreditHold; }

	const FCompanyTuning& GetTuning() const { return Tuning; }

	// ---- R3: ship upgrades (Docs/RewardLoop_Plan.md "R3 build spec", "Shared code") ----

	/**
	 *  Any side, static: the replicated company's OwnedIds holds ItemId, unless ttm.Upgrade.Force overrides it in this
	 *  world (not in Shipping). Every upgrade reads ownership through this one call, live at the moment of use (never the
	 *  save, never cached at MissionStart). False with no company yet (a client before its first update).
	 */
	static bool IsOwned(const UObject* WorldContextObject, FName ItemId);

	/** Any side: the upgrades' tuning (Data/Milestone5_Rewards.csv Upgrade rows); the defaults with no company yet. */
	static const FUpgradeTuning& GetUpgradeTuningFor(const UObject* WorldContextObject);
	const FUpgradeTuning& GetUpgradeTuning() const { return UpgradeTuning; }

	/** Debug (ttm.Upgrade.Force, tests): this world's override for ItemId: 1 owned, 0 not owned, -1 back to the company. */
	void SetForcedOwnership(FName ItemId, int32 State);

	/** The override for ItemId, if any (OutOwned is it). */
	bool GetForcedOwnership(FName ItemId, bool& bOutOwned) const;

	/**
	 *  The statement's bank math (Economy decision 4, Tools/EconomySim/reward_sim.py career()): closing = opening + net;
	 *  if that is below zero, Easy Credit takes EasyCreditRatePercent of the debt (rounded to whole credits, at least
	 *  EasyCreditMinimum); anything below the floor (DebtFloorSolo for a crew of one) is written off.
	 */
	static FCompanyRunLedger ComputeLedger(int32 Opening, int32 Net, bool bSolo, const FCompanyTuning& InTuning);

	/**
	 *  Stage 17 V4, the abandoned flight: applies Data's leftover PendingFlight as a statement (the bill through Easy
	 *  Credit and the debt floor, solo floor for a crew of one; not a completed run) and clears it. Returns the ledger
	 *  (bValid false when there was none).
	 */
	static FCompanyRunLedger ApplyAbandonedFlight(FCompanyData& Data, const FCompanyTuning& InTuning);

	/** Server, stage 17 V4: the bill a TOTAL LOSS would make now with no body recovered: fees so far, the repair bill as
	 *  the all-dead end would freeze it (the tow in flight), returned to sender, crates still aboard as undelivered, the
	 *  crew fee lines for every death record (UPayoutComponent::BuildCrewFeeLines), and CrewDeathFee + BodyNotRecoveredFee
	 *  for each living crew member. */
	static int32 ComputeAbandonedFlightBill(const UObject* WorldContextObject);

	/** Server: connected crew not on the dead list (each bills as a death with no body in the abandoned-flight bill). */
	static int32 CountLivingCrew(const UObject* WorldContextObject);

	/** Server: the abandoned-flight bill's living crew. Co-op: CountLivingCrew x (CrewDeathFee + BodyNotRecoveredFee).
	 *  [Jake, 25 Dec 2026] solo under Gibby's Lone Crew Policy, every life still left: the uses left x LoneCrewPolicyFee,
	 *  plus CrewDeathFee + BodyNotRecoveredFee for the last (1,400 / 900 / 400 after 0 / 1 / 2 uses at 3 lives), so
	 *  quitting is never cheaper than dying out. */
	static int32 EstimateLivingCrewBill(const UObject* WorldContextObject, const struct FPayoutTuning& PayTuning);

	/** Server, stage 17 V4: the pending-flight record for this moment (bValid false before lift-off or from Payout on). */
	static FCompanyPendingFlight BuildPendingFlight(const UObject* WorldContextObject);

	/** Server, stage 17 V4: true when this world writes the pending-flight record. A packaged or standalone game always
	 *  does; PIE, editor worlds, commandlets and -nullrhi runs only with ttm.Company.AbandonedFlightInEditor 1. */
	static bool IsAbandonedFlightBilled(const UObject* WorldContextObject);

	/** Lines for CompanyStatus (the company as this machine sees it). */
	void GetDebugLines(TArray<FString>& OutLines) const;

	/** Fires when the company changes (server on commit, clients on replication). */
	UPROPERTY(BlueprintAssignable, Category = "Company")
	FCompanyStateChangedSignature OnCompanyChanged;

	// ---- R2: Gibby's Wish Book (Docs/RewardLoop_Plan.md "R2 build spec"; Company/CompanyShop.cpp) ----

	/** Any side: the crew for the shop's solo rule (exactly one: no countersign), from the game state's player list. */
	int32 GetShopCrewCount() const;

	/** Any side: Key (UCrewLossSubsystem::GetPlayerKey) placed the pending order. */
	bool IsPendingOrderBy(const FString& PlayerKey) const;

	/**
	 *  Server: a Wish Book action by a player. PlayerKey / PlayerName say who (UCrewLossSubsystem::GetPlayerKey and the
	 *  name; the test passes made-up ones), bHost the listen-server host. Every rule is checked here (the panel's state
	 *  is only a hint). OutLine is the reply for that player; bOutMoneyRefusal for CREDIT HOLD and "not enough" (the honk).
	 *  Lines for everyone go out as [Company] notices. True when it did something.
	 *  ExpectedRequisitionNo (Countersign, Cancel): the pending order's number when the lectern hold started; a different
	 *  order now is refused (0 = whatever is pending: the debug commands).
	 */
	bool ServerShopAction(EWishBookAction Action, FName ItemId, const FString& PlayerKey, const FString& PlayerName, bool bHost,
		FString& OutLine, bool& bOutMoneyRefusal, int32 ExpectedRequisitionNo = 0);

	/** Server: ServerShopAction for a player controller (its key, name and host flag); the reply line and the honk go
	 *  to it (a [Company] notice). */
	bool ServerShopActionBy(APlayerController* By, EWishBookAction Action, FName ItemId, int32 ExpectedRequisitionNo = 0);

	/** Server: the save set changed (ttm.Company.TestSaves): drops this session's company (an open run statement, the
	 *  shop visit, a test sandbox) and loads the most recent company of the set now in use, or makes a new one. */
	void ServerReloadForSaveFiles(const TCHAR* Why);

	/** Any side: the buyer's key of a purchase that can still go back (empty if it can't). */
	FString GetReturnBuyerKey(FName ItemId) const;

#if !UE_BUILD_SHIPPING
	/**
	 *  Tests: the test sandbox. Begin keeps a copy of the company and turns saving off, so a test (or a crash in one)
	 *  never touches the save on disk; End puts the copy back (nothing written) and saving on. Server.
	 */
	void BeginTestSandbox(const TCHAR* Who);
	void EndTestSandbox();

	/** Tests, inside the sandbox only (false otherwise): sets the company record (the Dispatch Console's unlocks) and
	 *  commits it, so clients see it. Nothing is written. */
	bool DebugSetRecordForTest(const FCompanyRecord& Record);

	/** Pillbox P3 tests, in the sandbox or on the -unattended test saves only (false otherwise): banks Summary as Payout
	 *  does, with no mission flown. bNewRun first closes the last statement as MissionStart does (a new run); false is a
	 *  rebuild of the same statement. */
	bool DebugBankRunForTest(const FRunSummary& Summary, bool bNewRun);
#endif
	bool IsTestSandbox() const { return bTestSandbox; }

	/** Server, Pillbox P3: goes up each time a company is loaded or made (CompanyLoad, CompanyNew, the first load, a save
	 *  set change), so a seated gunner can be put down. Not replicated. */
	int32 GetLoadSerial() const { return LoadSerial; }

	/** Server, tests only: counts this many crew for the solo rule (0 = the real count). */
	int32 DebugShopCrewOverride = 0;

	// ---- Server only ----

	/**
	 *  The debug company menu (not in Shipping; any player may run it, as NextRun): "List", "New <slot> [name]",
	 *  "Load <slot>", "Rename <name>", "Delete <slot>", "Bank <credits>", "TestFee <credits>". Reply lines in OutLines.
	 */
	void RunDebugCommand(const FString& Command, const FString& Args, APlayerController* By, TArray<FString>& OutLines);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool HasServerAuthority() const;

	UFUNCTION()
	void OnRep_NetState();

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FCompanyNetState NetState;

	/** The bank's numbers (defaults = Data/Milestone5_Rewards.csv). */
	UPROPERTY(EditDefaultsOnly, Category = "Company")
	FCompanyTuning Tuning;

	/** R3: the ship upgrades' numbers (defaults = Data/Milestone5_Rewards.csv, the Upgrade rows). */
	UPROPERTY(EditDefaultsOnly, Category = "Company")
	FUpgradeTuning UpgradeTuning;

private:

	int32 LoadSerial = 0;

	/** R3 debug: ttm.Upgrade.Force overrides in this world (never replicated, never saved; Shipping never sets any). */
	TMap<FName, bool> ForcedOwnership;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Stage 17 V4: the pending-flight record refreshed (and saved) at every phase change. */
	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	/** Server: PendingFlight from BuildPendingFlight (none where IsAbandonedFlightBilled is false), saved when it changed. */
	void UpdatePendingFlight(const TCHAR* Why);

	/** The run summary was built or rebuilt (or cleared). */
	UFUNCTION()
	void HandleRunSummaryChanged();

	/** Server: the host's active company, or a new default one. */
	void LoadActiveCompany();

	/** Server: Slot's company becomes the active one (and is written, so it stays active). */
	bool LoadCompany(int32 Slot, FString& OutWhy);

	/** Server: a new company in an empty Slot becomes the active one. */
	bool MakeNewCompany(int32 Slot, const FString& Name, FString& OutWhy);

	/** Server: the statement into the bank (first build: the opening snapshot; rebuilds: against the same opening). */
	void BankRun(const FRunSummary& Summary);

	/** Server: writes the active company to its slot. */
	bool WriteSave(const TCHAR* Why);

	/** Server: CREDIT HOLD from the bank, the serial, the broadcast. */
	void CommitNetState();

	// ---- R2 shop, server (Company/CompanyShop.cpp) ----

	/** One purchase of this Hangar visit: what it cost (a return gives back exactly this) and who bought it. Not saved. */
	struct FShopReturn
	{
		FName Id;
		int32 Price = 0;
		FString BuyerKey;
	};
	TArray<FShopReturn> ShopReturns;

	/** "REQUISITION No. 0042": the next number (this session). */
	int32 NextRequisitionNo = 42;

	FTimerHandle ShopLapseHandle;

	/** A Hangar visit is open (orders and returns allowed until the gate opens). */
	bool bShopVisitOpen = false;

	/** The Hangar was entered or left (HandlePhaseChanged): a visit opens, or closes (the pending order cancelled, the
	 *  return list dropped). */
	void ShopHandleHangarChange();

	/** NetState.ReturnableIds / ReturnableBuyerKeys from ShopReturns (call after any change to it). */
	void ShopSyncReturnables();

	/** Tests: saving off and the company copy to put back (BeginTestSandbox). */
	bool bTestSandbox = false;
	FCompanyData TestSandboxCompany;
	int32 TestSandboxSlot = 0;
	FString TestSandboxWho;

	/** Drops the pending order and this visit's returns (a new mission, a company switch). bCommit commits NetState. */
	void ShopResetVisit(const TCHAR* Why, bool bCommit);

	/** Pays for Id (bank, OwnedIds, the return list, the save, the till) and clears the pending order. */
	void ShopPay(FName Id, int32 Price, const FString& BuyerKey, const FString& BuyerName, const FString& SignerName);

	/** The pending order's window closed. */
	void ShopLapse(int32 RequisitionNo);

	/** A [Company] notice to every player (and the log). */
	void ShopTellAll(const FString& Line) const;

	/** The rejected honk for one player (by key), at Volume. */
	void ShopHonk(const FString& PlayerKey, float Volume) const;

	/** The requester left: their order is cancelled. */
	void ShopHandleLeave(AController* Exiting);

	/** The R2 debug commands (WishBook*, HangarOpen, Give, Take). True when Command was one of them. */
	bool RunShopDebugCommand(const FString& Command, const FString& Args, APlayerController* By, TArray<FString>& OutLines);

	bool bDirectorBound = false;
	bool bPayoutBound = false;

	/** V4 review: a join or a leave refreshes the abandoned-flight bill (FGameModeEvents, this world's game mode only). */
	void HandleCrewJoinOrLeave(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void HandleCrewLeave(AGameModeBase* GameMode, AController* Exiting);
	FDelegateHandle PostLoginHandle;
	FDelegateHandle LogoutHandle;
	FTimerHandle CrewRefreshHandle;

	/** Server: a debug command is running (its own reply reports a failed save, so WriteSave sends no separate notice). */
	bool bInDebugCommand = false;

	/** Server: failed writes this session (a command compares it before and after to mark its reply NOT SAVED). */
	int32 SaveFailures = 0;

	/** Server: this mission's statement went into the bank (cleared by MissionStart). */
	bool bRunBanked = false;

	/** Server: rebuilds of this mission's statement still move the bank (closed by a company switch or CompanyBank). */
	bool bLedgerOpen = false;

	/** Server: the company as it was when Payout started (rebuilds apply against it). */
	int32 OpeningBank = 0;
	FCompanyRecord OpeningRecord;
	FCompanyEasyCredit OpeningEasyCredit;
};
