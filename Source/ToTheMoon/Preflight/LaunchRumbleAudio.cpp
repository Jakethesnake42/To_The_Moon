// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/LaunchRumbleAudio.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Flight/ShipNavComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "EVA/EvaTypes.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace TTMLaunchRumbleLocal
{
	/** Art/Audio/README.md mix: LaunchRumble 0.6 at full (under the PA's chime and the klaxon). */
	constexpr float LaunchRumbleFullVolume = 0.6f;
	/** The level eases this fast (per second, both ways): 2 s from silent to full. */
	constexpr float LaunchRumbleRisePerSecond = 0.5f;
	constexpr float LaunchRumbleFallPerSecond = 0.5f;
	/** Taxiing: the engines at idle, a little more with taxi speed (full extra at this speed, m/s). */
	constexpr float LaunchRumbleTaxiLevel = 0.2f;
	constexpr float LaunchRumbleTaxiExtra = 0.1f;
	constexpr float LaunchRumbleTaxiFullSpeedMs = 15.0f;
	/** The takeoff roll: from this level at a standstill to full at the rotate speed. */
	constexpr float LaunchRumbleRollStartLevel = 0.35f;
	/** The booster's wait in the white-out (Launch running, no shake yet). */
	constexpr float LaunchRumbleCoastLevel = 0.5f;
	/** Gyro off: a quarter louder (capped at full volume). */
	constexpr float LaunchRumbleRoughScale = 1.25f;
	/** Pitch: from this at silence to 1 at full. */
	constexpr float LaunchRumbleLowPitch = 0.85f;
	/** Below this level the loop is stopped. */
	constexpr float LaunchRumbleOffBelow = 0.01f;
}

ULaunchRumbleAudio* ULaunchRumbleAudio::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<ULaunchRumbleAudio>() : nullptr;
}

bool ULaunchRumbleAudio::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId ULaunchRumbleAudio::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(ULaunchRumbleAudio, STATGROUP_Tickables);
}

void ULaunchRumbleAudio::Deinitialize()
{
	if (RumbleAudio)
	{
		RumbleAudio->Stop();
	}
	RumbleAudio = nullptr;
	Level = 0.0f;
	Super::Deinitialize();
}

float ULaunchRumbleAudio::ComputeTargetLevel(bool& bOutSnapOff, bool& bOutRough) const
{
	using namespace TTMLaunchRumbleLocal;
	bOutSnapOff = false;
	bOutRough = false;
	const UWorld* World = GetWorld();
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(World);
	const UShipNavComponent* Nav = UShipNavComponent::Get(World);
	const EShipNavMode Mode = Nav ? Nav->GetNavMode() : EShipNavMode::Parked;

	// The Launch phase: the booster's shake (after a climb it lights in the white-out, a moment after Launch starts)
	if (Launch && Launch->IsLaunchRunning())
	{
		const FLaunchSequenceNetState& State = Launch->GetNetState();
		bOutRough = State.bRoughRide;
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
		const double Remaining = State.LaunchStartServerTime + State.LaunchSeconds - Now;
		const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(World);
		if (Volume && !Volume->IsShaking())
		{
			// Still in the climb's hand-over (the booster waits), or the shake already ended
			return Remaining > 1.0 ? LaunchRumbleCoastLevel : 0.0f;
		}
		const float RampDown = Volume ? FMath::Max(Volume->GetLaunchShakeTuning().RampDownSeconds, 0.1f) : 2.0f;
		return FMath::Clamp(static_cast<float>(Remaining) / RampDown, 0.0f, 1.0f);
	}

	// The Earth launch's ground part, from off-block
	switch (Mode)
	{
	case EShipNavMode::Taxi:
		return LaunchRumbleTaxiLevel + LaunchRumbleTaxiExtra * FMath::Clamp(FMath::Abs(Nav->GetSpeedMs()) / LaunchRumbleTaxiFullSpeedMs, 0.0f, 1.0f);
	case EShipNavMode::TakeoffRoll:
	{
		const float Rotate = FMath::Max(Nav->GetTakeoffTuning().RotateSpeedMs, 1.0f);
		return FMath::Lerp(LaunchRumbleRollStartLevel, 1.0f, FMath::Clamp(FMath::Abs(Nav->GetSpeedMs()) / Rotate, 0.0f, 1.0f));
	}
	case EShipNavMode::Climb:
		return 1.0f;
	case EShipNavMode::Parked:
		// Back on the pad with no launch running: a mission restart (or never launched): silent at once
		bOutSnapOff = true;
		return 0.0f;
	default:
		return 0.0f;
	}
}

void ULaunchRumbleAudio::Tick(float DeltaTime)
{
	using namespace TTMLaunchRumbleLocal;
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !World->HasBegunPlay())
	{
		return;
	}

	bool bSnapOff = false;
	bool bRough = false;
	const float Target = ComputeTargetLevel(bSnapOff, bRough);
	if (bSnapOff)
	{
		Level = 0.0f;
	}
	else if (Target > Level)
	{
		Level = FMath::Min(Target, Level + DeltaTime * LaunchRumbleRisePerSecond);
	}
	else
	{
		Level = FMath::Max(Target, Level - DeltaTime * LaunchRumbleFallPerSecond);
	}

	if (Level < LaunchRumbleOffBelow)
	{
		if (RumbleAudio && RumbleAudio->IsPlaying())
		{
			RumbleAudio->Stop();
			UE_LOG(LogPreflight, Verbose, TEXT("[Rumble] off."));
		}
		return;
	}

	if (!RumbleSound)
	{
		RumbleSound = TTMEva::LoadEvaSfx(TEXT("SFX_LaunchRumble"));
		if (!RumbleSound)
		{
			if (!bSoundMissingLogged)
			{
				bSoundMissingLogged = true;
				UE_LOG(LogPreflight, Warning, TEXT("[Rumble] /Game/Audio/SFX/SFX_LaunchRumble did not load: no launch rumble."));
			}
			return;
		}
	}
	const float Volume = FMath::Min(1.0f, LaunchRumbleFullVolume * Level * (bRough ? LaunchRumbleRoughScale : 1.0f));
	const float Pitch = FMath::Lerp(LaunchRumbleLowPitch, 1.0f, Level);
	if (!RumbleAudio)
	{
		RumbleAudio = UGameplayStatics::CreateSound2D(this, RumbleSound, Volume, Pitch, 0.0f, nullptr, false, /*bAutoDestroy*/ false);
		if (!RumbleAudio)
		{
			return;
		}
	}
	RumbleAudio->SetVolumeMultiplier(Volume);
	RumbleAudio->SetPitchMultiplier(Pitch);
	if (!RumbleAudio->IsPlaying())
	{
		// Starting, or a wave not set to loop ended: start it again (so either import works)
		RumbleAudio->Play();
		UE_LOG(LogPreflight, Verbose, TEXT("[Rumble] on (level %.2f)."), Level);
	}
}
