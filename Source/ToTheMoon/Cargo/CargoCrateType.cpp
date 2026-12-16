// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/CargoCrateType.h"

FText UCargoCrateType::GetDisplayNameOrAssetName() const
{
	return DisplayName.IsEmpty() ? FText::FromString(GetName()) : DisplayName;
}
