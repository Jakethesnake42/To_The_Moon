// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/TTMCompanySave.h"
#include "Company/CompanyComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/Paths.h"

namespace TTMCompanySaveLocal
{
	const TCHAR* const CompanySlotPrefix = TEXT("TTM_Company_");
	const TCHAR* const CompanyTestSlotPrefix = TEXT("TTM_Test_Company_");
	constexpr int32 CompanySaveUserIndex = 0;

#if !UE_BUILD_SHIPPING
	int32 CompanyTestSavesCVarValue = 0;

	/** The cvar changed: every server world's company reloads from the set now in use (the bank on screen = the file). */
	void CompanyTestSavesChanged(IConsoleVariable* Var)
	{
		UE_LOG(LogCompany, Display, TEXT("[Company] ttm.Company.TestSaves %d: %s"), CompanyTestSavesCVarValue, *UTTMCompanySave::DescribeSaveFiles());
		if (!GEngine)
		{
			return;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_Client)
			{
				continue;
			}
			if (UCompanyComponent* Company = UCompanyComponent::Get(World))
			{
				Company->ServerReloadForSaveFiles(TEXT("ttm.Company.TestSaves changed"));
			}
		}
	}

	FAutoConsoleVariableRef CVarCompanyTestSaves(
		TEXT("ttm.Company.TestSaves"),
		CompanyTestSavesCVarValue,
		TEXT("1 = this session reads and writes the test company saves (TTM_Test_Company_<n>), never the real ones; the company ")
		TEXT("reloads at once. -unattended runs always use the test saves. Not in Shipping."),
		FConsoleVariableDelegate::CreateStatic(&CompanyTestSavesChanged),
		ECVF_Default);
#endif
}

bool UTTMCompanySave::IsUsingTestSaves()
{
	if (FApp::IsUnattended())
	{
		return true;
	}
#if !UE_BUILD_SHIPPING
	return TTMCompanySaveLocal::CompanyTestSavesCVarValue != 0;
#else
	return false;
#endif
}

FString UTTMCompanySave::GetSlotNameIn(int32 Slot, bool bTestSet)
{
	return FString::Printf(TEXT("%s%d"), bTestSet ? TTMCompanySaveLocal::CompanyTestSlotPrefix : TTMCompanySaveLocal::CompanySlotPrefix, Slot);
}

FString UTTMCompanySave::GetSlotName(int32 Slot)
{
	return GetSlotNameIn(Slot, IsUsingTestSaves());
}

FString UTTMCompanySave::GetSlotFilePath(int32 Slot, bool bTestSet)
{
	// Where the Windows save system puts a slot (FGenericSaveGameSystem: <Saved>/SaveGames/<name>.sav)
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), GetSlotNameIn(Slot, bTestSet) + TEXT(".sav")));
}

FString UTTMCompanySave::DescribeSaveFiles()
{
	const bool bTest = IsUsingTestSaves();
	const TCHAR* Why = !bTest ? TEXT("the real company saves") : FApp::IsUnattended() ? TEXT("test saves: -unattended") : TEXT("test saves: ttm.Company.TestSaves 1");
	return FString::Printf(TEXT("save files %s<n> (%s), e.g. %s"), bTest ? TTMCompanySaveLocal::CompanyTestSlotPrefix : TTMCompanySaveLocal::CompanySlotPrefix,
		Why, *GetSlotFilePath(1, bTest));
}

bool UTTMCompanySave::IsValidSlot(int32 Slot)
{
	return Slot >= 1 && Slot <= TTMCompany::CompanySlotCount;
}

bool UTTMCompanySave::DoesSlotExist(int32 Slot)
{
	return IsValidSlot(Slot) && UGameplayStatics::DoesSaveGameExist(GetSlotName(Slot), TTMCompanySaveLocal::CompanySaveUserIndex);
}

UTTMCompanySave* UTTMCompanySave::LoadSlot(int32 Slot)
{
	if (!DoesSlotExist(Slot))
	{
		return nullptr;
	}
	return Cast<UTTMCompanySave>(UGameplayStatics::LoadGameFromSlot(GetSlotName(Slot), TTMCompanySaveLocal::CompanySaveUserIndex));
}

bool UTTMCompanySave::WriteSlot(int32 Slot)
{
	if (!IsValidSlot(Slot))
	{
		return false;
	}
	LastSavedUtc = FDateTime::UtcNow();
	return UGameplayStatics::SaveGameToSlot(this, GetSlotName(Slot), TTMCompanySaveLocal::CompanySaveUserIndex);
}

bool UTTMCompanySave::DeleteSlot(int32 Slot)
{
	return DoesSlotExist(Slot) && UGameplayStatics::DeleteGameInSlot(GetSlotName(Slot), TTMCompanySaveLocal::CompanySaveUserIndex);
}

int32 UTTMCompanySave::FindMostRecentSlot()
{
	int32 Best = 0;
	FDateTime BestTime = FDateTime::MinValue();
	for (int32 Slot = 1; Slot <= TTMCompany::CompanySlotCount; ++Slot)
	{
		const UTTMCompanySave* Save = LoadSlot(Slot);
		if (Save && (Best == 0 || Save->LastSavedUtc > BestTime))
		{
			Best = Slot;
			BestTime = Save->LastSavedUtc;
		}
	}
	return Best;
}

FString UTTMCompanySave::GetDefaultCompanyName()
{
	// The test set's company says so on screen
	return IsUsingTestSaves() ? TEXT("TEST Franchise #0042") : TEXT("Gopher Spacelines Franchise #0042");
}
