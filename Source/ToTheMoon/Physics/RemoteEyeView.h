// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class APawn;
class UWorld;

/**
 *  Stage 17 V3 (Docs/Vitals_Plan.md V3.2 "EYES on a remote crewmate", V3.10), physics-netcode: the smoothed first-person
 *  view of a crewmate seen from another machine, for the dead player's EYES camera. Any machine that draws; called by
 *  TTMSpectateView::GetRemoteEyeView (Vitals/SpectateViewBridge.cpp) every frame while EYES is on.
 *
 *  Why it shakes without this: on a client the watched pawn is a simulated proxy. Its actor (capsule) location jumps to
 *  each net update and only the mesh is smoothed by the movement component; its view pitch (RemoteViewPitch) is one byte
 *  (1.4 deg steps) arriving at the net rate; its yaw is the actor's, which also jumps. On the listen host the watched
 *  client's pawn moves in steps as its moves arrive, and the aim is its controller's, updated per move.
 *
 *  What it does:
 *  - Location: the actor location the movement component's mesh smoothing implies (the capsule plus the mesh's smoothing
 *    offset), at the pawn's eye height, then a light extra low-pass (EyeLocationSeconds). A teleport (over
 *    SnapDistanceCm in a frame) or a gap in calls snaps instead.
 *  - Rotation: the replicated aim (pitch from RemoteViewPitch or the server's controller, yaw and roll from the smoothed
 *    mesh), slerped toward with EyeRotationSeconds.
 *  - Eye height (crouching, the limp lie-down): its own low-pass (EyeHeightSeconds), no pop.
 *  One state per world (PIE runs several clients in one process), reset when the watched pawn changes.
 *
 *  Knobs (console variables, PLACEHOLDER defaults): ttm.Spectate.EyeLocationSeconds 0.05, ttm.Spectate.EyeRotationSeconds
 *  0.08, ttm.Spectate.EyeHeightSeconds 0.12, ttm.Spectate.EyeSnapDistanceCm 300.
 */
namespace TTMRemoteEyeSmooth
{
	/** The smoothed eye view of Watched for this frame. False (outputs untouched) if Watched is null. */
	TOTHEMOON_API bool GetEyeView(const APawn* Watched, float DeltaTime, FVector& OutLocation, FRotator& OutRotation);

	/** Drop the smoothing state of World's watcher (the next call snaps). Null: every world. */
	TOTHEMOON_API void Reset(const UWorld* World = nullptr);

	/** The unsmoothed target this frame (the same inputs, no low-pass): for tests. */
	TOTHEMOON_API bool GetRawEyeView(const APawn* Watched, FVector& OutLocation, FRotator& OutRotation);
}
