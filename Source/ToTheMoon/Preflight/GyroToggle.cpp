// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/GyroToggle.h"
#include "Preflight/PreflightTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "GyroToggle"

AGyroToggle::AGyroToggle()
{
	// The arm flips about its hinge (placeholder angle; set it on the Blueprint to match the kit's toggle)
	MovingActiveRotation = FRotator(-40.0f, 0.0f, 0.0f);
}

void AGyroToggle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AGyroToggle, bOn);
}

FText AGyroToggle::GetUsePrompt() const
{
	return bOn ? LOCTEXT("PromptOff", "Gyro off") : LOCTEXT("PromptOn", "Gyro on");
}

void AGyroToggle::OnUseCompleted(APlayerController* User)
{
	SetOn(!bOn);
	UE_LOG(LogPreflight, Log, TEXT("Gyro switched %s by %s."), bOn ? TEXT("on") : TEXT("off"), *GetNameSafe(User ? User->PlayerState.Get() : nullptr));
}

void AGyroToggle::SetOn(bool bNewOn)
{
	if (!IsServer() || bOn == bNewOn)
	{
		return;
	}

	bOn = bNewOn;
	RefreshMovingPart();
	ForceNetUpdate();
}

void AGyroToggle::OnRep_On()
{
	RefreshMovingPart();
}

void AGyroToggle::ResetForNewMission()
{
	SetOn(false);
}

bool AGyroToggle::GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const
{
	OutItem = EPreflightItem::Gyro;
	bOutTrue = bOn;
	return true;
}

void AGyroToggle::DebugMakeTrue(TArray<FString>& OutLines)
{
	if (!bOn)
	{
		SetOn(true);
		OutLines.Add(TEXT("gyro switched on."));
	}
}

#undef LOCTEXT_NAMESPACE
