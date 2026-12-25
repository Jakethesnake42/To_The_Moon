// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/SpectateViewBridge.h"
#include "Physics/RemoteEyeView.h"
#include "GameFramework/Pawn.h"

// physics-netcode owns this body (V3.10): the smoothed eye view (Physics/RemoteEyeView.h). Roll stays level, as in the
// stand-in: a spacewalker's roll is not forced on the watcher.
void TTMSpectateView::GetRemoteEyeView(const APawn* Watched, float DeltaTime, FVector& OutLocation, FRotator& OutRotation)
{
	if (!Watched)
	{
		return;
	}
	if (!TTMRemoteEyeSmooth::GetEyeView(Watched, DeltaTime, OutLocation, OutRotation))
	{
		OutLocation = Watched->GetPawnViewLocation();
		OutRotation = Watched->GetBaseAimRotation();
	}
	OutRotation.Roll = 0.0f;
}
