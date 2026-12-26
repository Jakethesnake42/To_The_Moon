// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LaunchRumbleAudio.generated.h"

class UAudioComponent;
class USoundBase;

/**
 *  Switch-on S2 (Docs/SwitchOn_Plan.md section 5): SFX_LaunchRumble, the ship-wide engine bed (2D, no attenuation, 0.6 at
 *  full). Every machine, local and cosmetic, from replicated state only:
 *   - the Earth launch's felt motion from off-block (UShipNavComponent's nav mode and speed): a low idle while taxiing,
 *     rising with speed on the takeoff roll (full at the rotate speed), full in the climb;
 *   - the Launch phase (ULaunchSequenceComponent's bLaunchRunning, start and length): half while the booster waits in the
 *     white-out, full once the launch shake runs (AShipInteriorVolume::IsShaking), tapering over the shake's ramp-down to
 *     the launch's end. The rough ride (gyro off) is a quarter louder.
 *  The level eases (2 s up, 2 s down) so the hand-overs never jump; it snaps to silent when the ship is parked again with
 *  no launch running (a mission restart). A wave imported without Looping is started again when it ends.
 */
UCLASS()
class TOTHEMOON_API ULaunchRumbleAudio : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static ULaunchRumbleAudio* Get(const UObject* WorldContextObject);

	// UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** Local: the rumble level now (0-1, before the 0.6 mix level), for tests and logs. */
	float GetLevel() const { return Level; }

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	/** Local: what the rumble should be at now (0-1), and bOutSnapOff when it must stop at once (parked, no launch). */
	float ComputeTargetLevel(bool& bOutSnapOff, bool& bOutRough) const;

	float Level = 0.0f;
	bool bSoundMissingLogged = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RumbleAudio;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> RumbleSound;
};
