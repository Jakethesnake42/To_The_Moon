// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaSpaceExposure.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Flight/PillboxExposureModifier.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PillboxTurret.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace TTMEvaSpaceExposureLocal
{
	/** The gunner's EV with no turret in the level (APillboxTurret::SpaceExposureEV100's default). */
	constexpr float EvaSpaceExposureDefaultEV = -1.25f;
	constexpr float EvaSpaceExposureDefaultBloom = 0.15f;
	constexpr float EvaSpaceEVUnset = -99.0f;

#if !UE_BUILD_SHIPPING
	float GEvaSpaceEV = EvaSpaceEVUnset;
	FAutoConsoleVariableRef CVarEvaSpaceEV(TEXT("ttm.Eva.SpaceEV"), GEvaSpaceEV,
		TEXT("A spacewalker's fixed exposure in space (EV100, Min = Max). -99 = the Rock-Buster gunner's (ttm.Pillbox.SpaceEV / the turret)."));
#endif
}

UEvaSpaceExposureSubsystem* UEvaSpaceExposureSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvaSpaceExposureSubsystem>() : nullptr;
}

bool UEvaSpaceExposureSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UEvaSpaceExposureSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvaSpaceExposureSubsystem, STATGROUP_Tickables);
}

void UEvaSpaceExposureSubsystem::Deinitialize()
{
	Remove(TEXT("the world ends"), true);
	Super::Deinitialize();
}

void UEvaSpaceExposureSubsystem::Remove(const TCHAR* Why, bool bSnap)
{
	if (Modifier.IsValid() && bSnap)
	{
		++SnapOffs;
		LastSnapReason = Why;
		UE_LOG(LogTemp, Verbose, TEXT("[Eva] Space exposure off at once: %s."), Why);
	}
	if (APlayerCameraManager* Manager = CameraManager.Get())
	{
		if (UPillboxExposureModifier* Mod = Modifier.Get())
		{
			Mod->Weight = 0.0f;
			Manager->RemoveCameraModifier(Mod);
		}
	}
	Modifier.Reset();
	CameraManager.Reset();
	Weight = 0.0f;
}

void UEvaSpaceExposureSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && !PC->IsLocalController())
	{
		PC = nullptr;
	}
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const ACharacter* Character = Cast<ACharacter>(Pawn);
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(World);
	const bool bOutside = Character && TTMEvaPhysicsBridge::IsOutside(Character);
	const bool bSpace = Launch && Launch->IsExteriorSpace();
	const bool bDown = Pawn && UCrewVitalsComponent::IsDown(Pawn);
	const bool bGunner = Pawn && APillboxGunnerSeat::FindGunnerSeatOccupiedBy(Pawn) != nullptr;
	APlayerCameraManager* Wanted = (bOutside && bSpace && !bDown && !bGunner && PC) ? PC->PlayerCameraManager.Get() : nullptr;

	// Dropped at once: a new pawn (death, a respawn), going down, the gunner's seat, a teleport inside (EvaIn, a rescue,
	// a restart), the camera manager gone
	const FVector Location = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	const bool bTeleported = Pawn && Pawn == LastPawn.Get() && !bOutside && FVector::DistSquared(Location, LastPawnLocation) > FMath::Square(TeleportCm);
	const TCHAR* SnapWhy = !Modifier.IsValid() ? nullptr
		: (!CameraManager.IsValid() || (Wanted && CameraManager.Get() != Wanted)) ? TEXT("the camera changed")
		: Pawn != LastPawn.Get() ? TEXT("a new pawn")
		: bDown ? TEXT("down")
		: bGunner ? TEXT("on the Rock-Buster (its own exposure)")
		: bTeleported ? TEXT("moved inside at once")
		: !bSpace ? TEXT("not in space")
		: nullptr;
	LastPawn = Pawn;
	LastPawnLocation = Location;
	if (SnapWhy)
	{
		Remove(SnapWhy, true);
	}
	if (Wanted && !Modifier.IsValid())
	{
		Modifier = Cast<UPillboxExposureModifier>(Wanted->AddNewCameraModifier(UPillboxExposureModifier::StaticClass()));
		CameraManager = Wanted;
		Weight = 0.0f;
	}
	UPillboxExposureModifier* Mod = Modifier.Get();
	if (!Mod)
	{
		return;
	}
	const float Step = BlendSeconds > UE_KINDA_SMALL_NUMBER ? DeltaTime / BlendSeconds : 1.0f;
	Weight = FMath::Clamp(Weight + (Wanted ? Step : -Step), 0.0f, 1.0f);
	if (!Wanted && Weight <= 0.0f)
	{
		Remove(TEXT("blended out"), false);
		return;
	}
	// The gunner's numbers (the turret's, with its cvar), else this cvar
	const APillboxTurret* Turret = APillboxTurret::Get(World);
	float EV100 = Turret ? Turret->GetSpaceExposureEV100() : TTMEvaSpaceExposureLocal::EvaSpaceExposureDefaultEV;
#if !UE_BUILD_SHIPPING
	if (TTMEvaSpaceExposureLocal::GEvaSpaceEV > TTMEvaSpaceExposureLocal::EvaSpaceEVUnset + 0.5f)
	{
		EV100 = TTMEvaSpaceExposureLocal::GEvaSpaceEV;
	}
#endif
	FPostProcessSettings Settings;
	Settings.bOverride_AutoExposureMethod = true;
	Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
	Settings.bOverride_AutoExposureMinBrightness = true;
	Settings.AutoExposureMinBrightness = EV100;
	Settings.bOverride_AutoExposureMaxBrightness = true;
	Settings.AutoExposureMaxBrightness = EV100;
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = 0.0f;
	Settings.bOverride_BloomIntensity = true;
	Settings.BloomIntensity = Turret ? Turret->SpaceBloomIntensity : TTMEvaSpaceExposureLocal::EvaSpaceExposureDefaultBloom;
	Mod->Settings = Settings;
	Mod->Weight = Weight;
}
