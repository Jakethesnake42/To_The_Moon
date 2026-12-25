// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/SpectateViewBridge.h"
#include "GameFramework/Pawn.h"

void TTMSpectateView::GetRemoteEyeView(const APawn* Watched, float DeltaTime, FVector& OutLocation, FRotator& OutRotation)
{
	if (!Watched)
	{
		return;
	}
	OutLocation = Watched->GetPawnViewLocation();
	OutRotation = Watched->GetBaseAimRotation();
	OutRotation.Roll = 0.0f;
}
