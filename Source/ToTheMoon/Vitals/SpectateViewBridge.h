// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class APawn;

/**
 *  Stage 17 V3.2 seam: the EYES view of a watched crewmate on the spectator's machine (local, cosmetic).
 *  gameplay-coder's stand-in: the pawn's view location and its base aim rotation (the replicated RemoteViewPitch and the
 *  actor yaw on a simulated proxy; the controller's rotation on the server). physics-netcode owns the body of
 *  SpectateViewBridge.cpp from here on (smoothing a simulated proxy's corrections and the aim pitch).
 */
namespace TTMSpectateView
{
	TOTHEMOON_API void GetRemoteEyeView(const APawn* Watched, float DeltaTime, FVector& OutLocation, FRotator& OutRotation);
}
