// Copyright Epic Games, Inc. All Rights Reserved.

#include "Repair/RepairSfxSubsystem.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UObject/SoftObjectPtr.h"

namespace TTMRepairSfxLocal
{
	/** A sound that is not imported yet is looked for again after this long (s). */
	const double RepairSfxRetrySeconds = 10.0;

	/** Loops stop with this fade (s), so a stop never clicks. */
	const float RepairSfxStopFadeSeconds = 0.15f;

	FSoftObjectPath RepairSfxPath(FName Name)
	{
		const FString Text = Name.ToString();
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Audio/SFX/SFX_%s.SFX_%s"), *Text, *Text));
	}
}

const TArray<FName>& URepairSfxSubsystem::GetAllNames()
{
	// Art/Audio/README.md, the 36 F5 rows (31 sounds, the variants and 9 loops)
	static const TArray<FName> Names = {
		// Loops
		TEXT("LeakHiss"), TEXT("PlugWhistle"), TEXT("CorkWhistle"), TEXT("FireCrackle"), TEXT("BoxSparks"), TEXT("WeldBuzz"),
		TEXT("TapeFlutter"), TEXT("WrenchRatchet"), TEXT("ExtinguisherSpray"),
		// One-shots
		TEXT("LeakBurst"), TEXT("CorkThwump"), TEXT("CorkPop"), TEXT("PlateClunk"), TEXT("MagnetClack"), TEXT("PlatePopClang"),
		TEXT("WeldCrackle_01"), TEXT("WeldCrackle_02"), TEXT("WeldCrackle_03"), TEXT("WeldCrackle_04"), TEXT("WeldDone"), TEXT("CableYank"),
		TEXT("TapeRip_01"), TEXT("TapeRip_02"), TEXT("TapeRip_03"), TEXT("TapePeel"), TEXT("FuseClick"), TEXT("BoxDoorSlam"),
		TEXT("SmackThud"), TEXT("Zap"), TEXT("BoltClunk"), TEXT("StrapTwang"), TEXT("ExtinguisherEmpty"), TEXT("FireWhoomph"),
		TEXT("SteamHiss"), TEXT("FoamSplat"), TEXT("LostOverboard"),
		// F7a (damage changes flying): the cough-bang, the catch, the pod relight bang
		TEXT("EngineCough"), TEXT("EngineCatch"), TEXT("ThrusterRelight"),
	};
	return Names;
}

URepairSfxSubsystem* URepairSfxSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<URepairSfxSubsystem>() : nullptr;
}

bool URepairSfxSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool URepairSfxSubsystem::IsSilent() const
{
	const UWorld* World = GetWorld();
	return !World || World->GetNetMode() == NM_DedicatedServer;
}

void URepairSfxSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Preload();
}

void URepairSfxSubsystem::Preload()
{
	using namespace TTMRepairSfxLocal;

	if (IsSilent())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FName& Name : GetAllNames())
	{
		if (Loaded.Contains(Name))
		{
			continue;
		}
		TSoftObjectPtr<USoundBase> Sound{ RepairSfxPath(Name) };
		USoundBase* Asset = Sound.Get();
		if (!Asset)
		{
			const FString PackageName = Sound.ToSoftObjectPath().GetLongPackageName();
			Asset = !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName) ? Sound.LoadSynchronous() : nullptr;
		}
		if (Asset)
		{
			Loaded.Add(Name, Asset);
			MissingUntil.Remove(Name);
		}
		else
		{
			MissingUntil.Add(Name, Now + RepairSfxRetrySeconds);	// not imported yet: silent until then
		}
	}
}

USoundBase* URepairSfxSubsystem::Find(FName Name)
{
	using namespace TTMRepairSfxLocal;

	if (IsSilent() || Name.IsNone())
	{
		return nullptr;
	}
	if (const TObjectPtr<USoundBase>* Found = Loaded.Find(Name))
	{
		return Found->Get();
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (const double* Until = MissingUntil.Find(Name); Until && Now < *Until)
	{
		return nullptr;
	}
	TSoftObjectPtr<USoundBase> Sound{ RepairSfxPath(Name) };
	USoundBase* Asset = Sound.Get();
	if (!Asset)
	{
		const FString PackageName = Sound.ToSoftObjectPath().GetLongPackageName();
		Asset = !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName) ? Sound.LoadSynchronous() : nullptr;
	}
	if (!Asset)
	{
		MissingUntil.Add(Name, Now + RepairSfxRetrySeconds);
		return nullptr;
	}
	Loaded.Add(Name, Asset);
	MissingUntil.Remove(Name);
	return Asset;
}

void URepairSfxSubsystem::PlayAt(const UObject* WorldContextObject, FName Name, const FVector& At, float VolumeMultiplier)
{
	URepairSfxSubsystem* Sfx = Get(WorldContextObject);
	if (USoundBase* Sound = Sfx ? Sfx->Find(Name) : nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContextObject, Sound, At, FMath::Max(VolumeMultiplier, 0.0f));
	}
}

void URepairSfxSubsystem::PlayVariantAt(const UObject* WorldContextObject, const TCHAR* Stem, int32 Variants, const FVector& At, float VolumeMultiplier)
{
	if (Variants <= 0)
	{
		return;
	}
	const int32 Pick = FMath::RandRange(1, Variants);
	PlayAt(WorldContextObject, FName(*FString::Printf(TEXT("%s_%02d"), Stem, Pick)), At, VolumeMultiplier);
}

UAudioComponent* URepairSfxSubsystem::SetLoop(TObjectPtr<UAudioComponent>& Slot, USceneComponent* Parent, FName Socket, const FVector& RelativeLocation,
	FName Name, bool bOn, float VolumeMultiplier)
{
	using namespace TTMRepairSfxLocal;

	if (!bOn)
	{
		// Once: a fade already under way is left to finish (FadeOut every tick would restart it)
		const EAudioComponentPlayState PlayState = Slot ? Slot->GetPlayState() : EAudioComponentPlayState::Stopped;
		if (PlayState == EAudioComponentPlayState::Playing || PlayState == EAudioComponentPlayState::FadingIn)
		{
			Slot->FadeOut(RepairSfxStopFadeSeconds, 0.0f);
		}
		return Slot;
	}
	if (!Slot)
	{
		URepairSfxSubsystem* Sfx = Get(Parent);
		USoundBase* Sound = Sfx ? Sfx->Find(Name) : nullptr;
		AActor* Owner = Parent ? Parent->GetOwner() : nullptr;
		if (!Sound || !Owner)
		{
			return nullptr;
		}
		Slot = NewObject<UAudioComponent>(Owner);
		Slot->bAutoActivate = false;
		Slot->bAutoDestroy = false;
		Slot->SetSound(Sound);
		const bool bHasSocket = !Socket.IsNone() && Parent->DoesSocketExist(Socket);
		Slot->SetupAttachment(Parent, bHasSocket ? Socket : NAME_None);
		Slot->SetRelativeLocation(bHasSocket ? FVector::ZeroVector : RelativeLocation);
		Slot->RegisterComponent();
	}
	if (!FMath::IsNearlyEqual(Slot->VolumeMultiplier, FMath::Max(VolumeMultiplier, 0.0f), 0.01f))
	{
		Slot->SetVolumeMultiplier(FMath::Max(VolumeMultiplier, 0.0f));
	}
	const EAudioComponentPlayState PlayState = Slot->GetPlayState();
	if (PlayState == EAudioComponentPlayState::Stopped || PlayState == EAudioComponentPlayState::FadingOut)
	{
		Slot->Play();	// on again (also mid-fade)
	}
	return Slot;
}

UAudioComponent* URepairSfxSubsystem::SetLoopAt(TObjectPtr<UAudioComponent>& Slot, USceneComponent* Parent, const FVector& WorldLocation,
	FName Name, bool bOn, float VolumeMultiplier)
{
	UAudioComponent* Loop = SetLoop(Slot, Parent, NAME_None, FVector::ZeroVector, Name, bOn, VolumeMultiplier);
	if (bOn && Loop)
	{
		Loop->SetWorldLocation(WorldLocation);
	}
	return Loop;
}
