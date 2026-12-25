// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Company/CompanyTypes.h"
#include "TTMCompanySave.generated.h"

/**
 *  One company on the host's machine (Docs/RewardLoop_Plan.md section 1): slots "TTM_Company_1" to "TTM_Company_3",
 *  user index 0. Holds the bank, the record, owned ids, paint, vouchers and the Easy Credit state. Only the server
 *  (the listen-server host) reads or writes it, through UCompanyComponent.
 *  The active company is the one saved most recently (LastSavedUtc): loading a company writes it, so the next session
 *  starts with it. [Claude, 19 Dec 2026]
 *
 *  Test saves (R2 review, [Claude, 25 Dec 2026]): any -unattended process (every headless test) and, outside Shipping,
 *  any session with ttm.Company.TestSaves 1 (PIE rounds) reads and writes "TTM_Test_Company_<Slot>" instead, and never
 *  touches the real "TTM_Company_<Slot>". A missing test save starts as a new company at the start-up float. Switching
 *  the cvar reloads the company on every server world at once (UCompanyComponent::ServerReloadForSaveFiles).
 */
UCLASS()
class TOTHEMOON_API UTTMCompanySave : public USaveGame
{
	GENERATED_BODY()

public:

	/** The active file name: "TTM_Company_<Slot>", or "TTM_Test_Company_<Slot>" with test saves on. */
	static FString GetSlotName(int32 Slot);

	/** The file name in one set, whichever is active: bTestSet "TTM_Test_Company_<Slot>", else "TTM_Company_<Slot>". */
	static FString GetSlotNameIn(int32 Slot, bool bTestSet);

	/** The .sav path on disk (<project>/Saved/SaveGames/<name>.sav on Windows). */
	static FString GetSlotFilePath(int32 Slot, bool bTestSet);

	/** True while the test set is in use: -unattended, or ttm.Company.TestSaves 1 (not in Shipping). */
	static bool IsUsingTestSaves();

	/** One line for the log: the active files and why ("TTM_Test_Company_<n> (-unattended) in C:/.../SaveGames"). */
	static FString DescribeSaveFiles();

	static bool IsValidSlot(int32 Slot);

	static bool DoesSlotExist(int32 Slot);

	/** The company in Slot, or null (no save, or not a company save). */
	static UTTMCompanySave* LoadSlot(int32 Slot);

	/** Writes this company to Slot now (synchronous), stamping LastSavedUtc. */
	bool WriteSlot(int32 Slot);

	static bool DeleteSlot(int32 Slot);

	/** The slot saved most recently, or 0 when there is none. */
	static int32 FindMostRecentSlot();

	/** "Gopher Spacelines Franchise #0042". */
	static FString GetDefaultCompanyName();

	/** Bumped when the layout changes in a way a loader must handle. 2 (stage 17 V4): FCompanyData::PendingFlight (a
	 *  version 1 save loads with none). */
	UPROPERTY(SaveGame)
	int32 SaveVersion = 2;

	UPROPERTY(SaveGame)
	FCompanyData Company;

	UPROPERTY(SaveGame)
	FDateTime LastSavedUtc;
};
