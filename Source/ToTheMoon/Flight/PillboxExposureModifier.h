// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "Engine/Scene.h"
#include "PillboxExposureModifier.generated.h"

/**
 *  The seated Rock-Buster gunner's fixed space exposure (Docs/Art/Pillbox_Brief.md "Review 2"), as a camera modifier on
 *  the gunner's own camera manager (local only). APillboxGunnerSeat adds it, sets its settings and weight each tick
 *  (the 0.3 s blend) and removes it on every way out. A modifier's post-process is its own layer over the view target's
 *  camera, so the camera component's own settings are never touched or blended.
 */
UCLASS(Transient, NotBlueprintable)
class TOTHEMOON_API UPillboxExposureModifier : public UCameraModifier
{
	GENERATED_BODY()

public:

	/** The override (only the fields with their bOverride_ set apply) and its weight, 0..1. */
	FPostProcessSettings Settings;
	float Weight = 0.0f;

protected:

	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;
};
