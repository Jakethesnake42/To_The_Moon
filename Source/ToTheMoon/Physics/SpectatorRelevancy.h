// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SpectatorRelevancy.generated.h"

class APlayerController;

/**
 *  Stage 17 V3 (Docs/Vitals_Plan.md V3.1 point 4, V3.10), physics-netcode: replication relevancy for a dead player with no
 *  pawn follows what they watch.
 *
 *  Server only. The net driver already takes the connection's view target from PC->GetViewTarget() (gameplay's
 *  UCrewSpectateComponent::ServerSetWatchTarget sets it), so the watched actor itself is always relevant. But the
 *  distance check for everything else (the spacewalker's tether reel and tools, crewmates near them, a far body) uses
 *  PC->GetPlayerViewPoint(), and on the server that is the remote client's camera as its client last reported it: the
 *  engine only sends ServerUpdateCamera while the client has a pawn, and in the Spectating state it reports its focal
 *  location (no pawn: not the watched crewmate). Left alone, a dead player's viewpoint stays where they died.
 *
 *  So every server tick, for every remote player controller with no pawn and a view target other than itself, this puts
 *  the server's camera cache (and the spectator sync location the Spectating state reads) at the view target's eyes. It
 *  runs after the frame's RPCs and before the net driver replicates, so nothing the client sends overrides it.
 *  The owner's own camera (EYES, SHOULDER) is untouched: it is local to the dead player's machine.
 */
UCLASS()
class TOTHEMOON_API UTTMSpectatorRelevancySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Server: the viewpoint the net driver uses for PC (as the relevancy check sees it). For tests and debug. */
	static bool GetServerViewPoint(const APlayerController* PC, FVector& OutLocation, FRotator& OutRotation);

private:
	/** Controllers whose viewpoint this moved last tick (logs a change of target once). */
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AActor>> Followed;
};
