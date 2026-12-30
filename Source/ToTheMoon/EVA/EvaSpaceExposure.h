// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvaSpaceExposure.generated.h"

class APawn;
class APlayerCameraManager;
class UPillboxExposureModifier;

/**
 *  art-director's Pillbox Review 3, item 1 (Docs/Art/Pillbox_Brief.md), gameplay-coder: on a spacewalk, auto exposure
 *  meters the black sky and lifts the faint stars over the lit rocks. While this machine's own player is outside the
 *  ship in space, their camera gets the Rock-Buster gunner's fixed space exposure (the same EV100 and bloom, through a
 *  UPillboxExposureModifier of its own), blended in and out over BlendSeconds, about the time it takes to cross the
 *  hold door.
 *  - Local only (the owning machine's camera manager), cosmetic; nothing replicates.
 *  - On: the local pawn is outside (EVA_Rail / EVA_Float), the exterior is Space, the pawn is up (not blacked out or
 *    dead), and not seated on the Rock-Buster (the seat has its own; the two never stack).
 *  - Off: walking back in blends out. A teleport (EvaIn, a blackout rescue, a restart), going down, a new pawn and
 *    the gunner's seat drop it at once. A travel ends the world and this subsystem with it.
 *  - EV: ttm.Eva.SpaceEV (EV100, Min = Max; -99 = the gunner's, APillboxTurret::GetSpaceExposureEV100, or -1.25 with no
 *    turret), so editor-operator can compare the helmet lamp, tools and the hull in shadow.
 */
UCLASS()
class TOTHEMOON_API UEvaSpaceExposureSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static UEvaSpaceExposureSubsystem* Get(const UObject* WorldContextObject);

	// UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** Tests: the weight now (0..1) and whether the modifier is on the camera. */
	float GetWeight() const { return Weight; }
	bool HasModifier() const { return Modifier.IsValid(); }
	/** Tests: times it was dropped at once (not blended out), and why the last time. */
	int32 GetSnapOffs() const { return SnapOffs; }
	const FString& GetLastSnapReason() const { return LastSnapReason; }

	/** Blend in and out (s). */
	float BlendSeconds = 0.8f;
	/** A pawn that moves this far in one frame while inside has been teleported (cm). */
	float TeleportCm = 300.0f;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	void Remove(const TCHAR* Why, bool bSnap);

	TWeakObjectPtr<UPillboxExposureModifier> Modifier;
	TWeakObjectPtr<APlayerCameraManager> CameraManager;
	TWeakObjectPtr<APawn> LastPawn;
	FVector LastPawnLocation = FVector::ZeroVector;
	float Weight = 0.0f;
	int32 SnapOffs = 0;
	FString LastSnapReason;
};
