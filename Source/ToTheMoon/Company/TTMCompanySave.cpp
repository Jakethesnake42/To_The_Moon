// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/TTMCompanySave.h"
#include "Kismet/GameplayStatics.h"

namespace TTMCompanySaveLocal
{
	const TCHAR* const CompanySlotPrefix = TEXT("TTM_Company_");
	constexpr int32 CompanySaveUserIndex = 0;
}

FString UTTMCompanySave::GetSlotName(int32 Slot)
{
	return FString::Printf(TEXT("%s%d"), TTMCompanySaveLocal::CompanySlotPrefix, Slot);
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
	return TEXT("Gopher Spacelines Franchise #0042");
}
