// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaTypes.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UObject/SoftObjectPtr.h"

DEFINE_LOG_CATEGORY(LogEVA);

namespace TTMEvaTypesLocal
{
	template <typename TAsset>
	TAsset* EvaTypesLoadIfPresent(const FString& Folder, const TCHAR* Name)
	{
		if (!Name || !*Name)
		{
			return nullptr;
		}
		const TSoftObjectPtr<TAsset> Asset{ FSoftObjectPath(FString::Printf(TEXT("%s/%s.%s"), *Folder, Name, Name)) };
		if (TAsset* Loaded = Asset.Get())
		{
			return Loaded;
		}
		// Not imported yet: skip it quietly (LoadSynchronous would log a warning every time)
		const FString PackageName = Asset.ToSoftObjectPath().GetLongPackageName();
		return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName) ? Asset.LoadSynchronous() : nullptr;
	}
}

USoundBase* TTMEva::LoadEvaSfx(const TCHAR* Name, const TCHAR* Fallback)
{
	// /Game/Audio is in DirectoriesToAlwaysCook
	if (USoundBase* Sound = TTMEvaTypesLocal::EvaTypesLoadIfPresent<USoundBase>(TEXT("/Game/Audio/SFX"), Name))
	{
		return Sound;
	}
	return TTMEvaTypesLocal::EvaTypesLoadIfPresent<USoundBase>(TEXT("/Game/Audio/SFX"), Fallback);
}

UStaticMesh* TTMEva::LoadEvaArt(const TCHAR* Name)
{
	// /Game/Art/FirstPlayable/Meshes is in DirectoriesToAlwaysCook
	return Name && *Name ? TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name))) : nullptr;
}

UTexture2D* TTMEva::LoadEvaIcon(const TCHAR* Name)
{
	// /Game/Art/FirstPlayable/Textures/Icons is in DirectoriesToAlwaysCook
	return TTMEvaTypesLocal::EvaTypesLoadIfPresent<UTexture2D>(TEXT("/Game/Art/FirstPlayable/Textures/Icons"), Name);
}

bool TTMEva::AttachEvaArt(USceneComponent* Child, USceneComponent* Parent, FName Socket, const FTransform& Fallback)
{
	if (!Child || !Parent)
	{
		return false;
	}
	const bool bSocket = !Socket.IsNone() && Parent->DoesSocketExist(Socket);
	Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, bSocket ? Socket : NAME_None);
	const FTransform& At = bSocket ? FTransform::Identity : Fallback;
	Child->SetRelativeLocationAndRotation(At.GetLocation(), At.GetRotation());
	return bSocket;
}

const TCHAR* TTMEva::CycleWord(EEvaAirlockCycle Cycle)
{
	switch (Cycle)
	{
	case EEvaAirlockCycle::Pressurised:		return TEXT("pressurised");
	case EEvaAirlockCycle::Depressurising:	return TEXT("CYCLING OUT");
	case EEvaAirlockCycle::HatchOpen:		return TEXT("HATCH OPEN");
	case EEvaAirlockCycle::Repressurising:	return TEXT("CYCLING IN");
	default:								return TEXT("?");
	}
}

bool TTMEva::IsAdriftBlinkOn(double WorldTimeSeconds, const FEvaAirlockTuning& Tuning)
{
	const double Hz = FMath::Clamp(static_cast<double>(Tuning.AdriftBlinkHz), 0.1, 5.0);
	return FMath::Frac(WorldTimeSeconds * Hz) < FMath::Clamp(static_cast<double>(Tuning.AdriftBlinkOnFraction), 0.1, 0.9);
}

int64 TTMEva::GetAdriftBlinkIndex(double WorldTimeSeconds, const FEvaAirlockTuning& Tuning)
{
	const double Hz = FMath::Clamp(static_cast<double>(Tuning.AdriftBlinkHz), 0.1, 5.0);
	return static_cast<int64>(FMath::FloorToDouble(WorldTimeSeconds * Hz));
}
