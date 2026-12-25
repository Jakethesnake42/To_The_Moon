// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaJetsFXComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

namespace TTMEvaJetsFXLocal
{
	const TCHAR* const EvaJetsFXJetSystemPath = TEXT("/Game/Art/FirstPlayable/FX/NS_GibbyJet.NS_GibbyJet");
	const TCHAR* const EvaJetsFXCutOutSystemPath = TEXT("/Game/Art/FirstPlayable/FX/NS_GibbyJetCutOut.NS_GibbyJetCutOut");

	/** NS_GibbyJet's user parameter: 1 = the sputter look (pulse bursts, no steady stream). */
	const FName EvaJetsFXThinParam(TEXT("User.Thin"));

	/** NS_GibbyJet's user parameter: the puffs' lifetime scale (1 = the system's own). */
	const FName EvaJetsFXLifeScaleParam(TEXT("User.LifeScale"));

	/** The cut-out plays at these two sockets (the bottles' tails). */
	const FName EvaJetsFXCutOutSocketL(TEXT("Jet_Down_L"));
	const FName EvaJetsFXCutOutSocketR(TEXT("Jet_Down_R"));

	/** The loop fades out over this when the jets stop (s): no click. */
	constexpr float EvaJetsFXLoopFadeSeconds = 0.08f;

	/** TTMEvaJetNozzle::Sockets as FNames, built once. */
	const TArray<FName>& EvaJetsFXSocketNames()
	{
		static const TArray<FName> Names = []()
		{
			TArray<FName> Out;
			for (int32 i = 0; i < TTMEvaJetNozzle::SocketCount; ++i)
			{
				Out.Add(FName(TTMEvaJetNozzle::Sockets[i].Name));
			}
			return Out;
		}();
		return Names;
	}

	/** The wearer sees only the forward pair (at the edge of the view when braking); the rest are behind them. */
	bool EvaJetsFXWearerSees(int32 SocketIndex)
	{
		return FString(TTMEvaJetNozzle::Sockets[SocketIndex].Name).StartsWith(TEXT("Jet_Fwd"));
	}

	/** The system if its package exists (no warning when it is not imported yet), else null. */
	UNiagaraSystem* EvaJetsFXLoadSystem(const TSoftObjectPtr<UNiagaraSystem>& Asset)
	{
		if (Asset.IsNull())
		{
			return nullptr;
		}
		if (UNiagaraSystem* Loaded = Asset.Get())
		{
			return Loaded;
		}
		const FString PackageName = Asset.ToSoftObjectPath().GetLongPackageName();
		return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName) ? Asset.LoadSynchronous() : nullptr;
	}

	/** The helmet's low-pass on a sound not yet playing. The setters only reach a sound already playing (UE 5.8): Play()
	 *  copies the component's own fields, so those are set here. */
	void EvaJetsFXMuffle(UAudioComponent* Audio, float Hz)
	{
		if (Audio)
		{
			Audio->bEnableLowPassFilter = true;
			Audio->LowPassFilterFrequency = Hz;
		}
	}

	bool EvaJetsFXDraws(const UWorld* World)
	{
		return World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer;
	}
}

UEvaJetsFXComponent::UEvaJetsFXComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the movement has stepped (the mask and the cues are this frame's)
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(false);

	JetSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TTMEvaJetsFXLocal::EvaJetsFXJetSystemPath));
	CutOutSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TTMEvaJetsFXLocal::EvaJetsFXCutOutSystemPath));
}

UEvaJetsFXComponent* UEvaJetsFXComponent::Get(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UEvaJetsFXComponent>() : nullptr;
}

void UEvaJetsFXComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!TTMEvaJetsFXLocal::EvaJetsFXDraws(GetWorld()))
	{
		// A dedicated server (or an editor preview): nothing to draw or hear
		SetComponentTickEnabled(false);
		return;
	}
	LoadAssets();
}

void UEvaJetsFXComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseAll();
	Super::EndPlay(EndPlayReason);
}

void UEvaJetsFXComponent::LoadAssets()
{
	using namespace TTMEvaJetsFXLocal;
	JetSystemLoaded = EvaJetsFXLoadSystem(JetSystem);
	CutOutSystemLoaded = EvaJetsFXLoadSystem(CutOutSystem);

	LoopSound = TTMEva::LoadEvaSfx(TEXT("SFX_JetFwipLoop"));
	FwipSounds.Reset();
	for (const TCHAR* Take : { TEXT("SFX_JetFwipStart_01"), TEXT("SFX_JetFwipStart_02"), TEXT("SFX_JetFwipStart_03") })
	{
		if (USoundBase* Sound = TTMEva::LoadEvaSfx(Take))
		{
			FwipSounds.Add(Sound);
		}
	}
	SputterSound = TTMEva::LoadEvaSfx(TEXT("SFX_JetSputter"));
	CutOutSound = TTMEva::LoadEvaSfx(TEXT("SFX_JetCutOut"));
	EmptyClickSound = TTMEva::LoadEvaSfx(TEXT("SFX_JetEmptyClick"));
	HoldOnSound = TTMEva::LoadEvaSfx(TEXT("SFX_JetHoldOn"));
	HoldOffSound = TTMEva::LoadEvaSfx(TEXT("SFX_JetHoldOff"));
	LowBeepSound = TTMEva::LoadEvaSfx(TEXT("SFX_JetLowBeep"));
}

void UEvaJetsFXComponent::ReleaseAll()
{
	for (UNiagaraComponent* Nozzle : Nozzles)
	{
		if (Nozzle)
		{
			Nozzle->DestroyComponent();
		}
	}
	Nozzles.Reset();
	NozzleBackpack = nullptr;
	if (LoopAudio)
	{
		LoopAudio->Stop();
		LoopAudio->DestroyComponent();
		LoopAudio = nullptr;
	}
	LoopDirections = 0;
	LastMask = 0;
	bLastSputter = false;
}

void UEvaJetsFXComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	const bool bWearer = Character->IsLocallyControlled();
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
	UStaticMeshComponent* Backpack = Suit ? Suit->GetBackpackMesh() : nullptr;
	USceneComponent* Parent = Backpack ? static_cast<USceneComponent*>(Backpack) : Character->GetRootComponent();

	// Outside and suited: the mask and sputter. Inside, unsuited, or no jets: nothing fires
	TTMEvaPhysicsBridge::FEvaJetReadout Jets;
	const bool bHasJets = TTMEvaPhysicsBridge::GetJets(Character, Jets) && Jets.bHasJets;
	const uint8 Mask = bHasJets ? (Jets.FiringMask & TTMEvaJetNozzle::All) : 0;
	const bool bSputter = bHasJets && Jets.bSputtering;

	UpdateNozzles(Backpack, Mask, bSputter, bWearer);
	UpdateLoop(Parent, Mask, bSputter, bWearer);

	// A direction starts: a fwip (or a sputter pft on each pulse)
	const uint8 Rising = Mask & ~LastMask;
	if (Rising != 0)
	{
		const UWorld* World = GetWorld();
		const double Now = World ? World->GetTimeSeconds() : 0.0;
		if (LastFwipTime < 0.0 || Now - LastFwipTime >= FwipMinGapSeconds)
		{
			LastFwipTime = Now;
			USoundBase* Sound = bSputter ? SputterSound.Get()
				: FwipSounds.Num() > 0 ? FwipSounds[FMath::RandRange(0, FwipSounds.Num() - 1)].Get() : nullptr;
			PlayOneShot(Sound, Parent, bWearer, true, 1.0f);
		}
	}
	LastMask = Mask;
	bLastSputter = bSputter;

	UpdateCues(Parent, Backpack, bWearer);
}

void UEvaJetsFXComponent::UpdateNozzles(UStaticMeshComponent* Backpack, uint8 Mask, bool bSputter, bool bWearer)
{
	using namespace TTMEvaJetsFXLocal;

	// The suit came off or the backpack was rebuilt: the old nozzles go with it
	if (NozzleBackpack != Backpack)
	{
		for (UNiagaraComponent* Nozzle : Nozzles)
		{
			if (Nozzle)
			{
				Nozzle->DestroyComponent();
			}
		}
		Nozzles.Reset();
		NozzleBackpack = Backpack;
	}
	if (!Backpack || !JetSystemLoaded)
	{
		return;
	}
	Nozzles.SetNum(TTMEvaJetNozzle::SocketCount);
	const TArray<FName>& Sockets = EvaJetsFXSocketNames();
	for (int32 i = 0; i < TTMEvaJetNozzle::SocketCount; ++i)
	{
		const bool bFire = TTMEvaJetNozzle::IsSocketFiring(i, Mask);
		const bool bWasFiring = TTMEvaJetNozzle::IsSocketFiring(i, LastMask);
		UNiagaraComponent* Nozzle = Nozzles[i];
		bool bNew = false;
		if (bFire && !Nozzle)
		{
			// Made on first use and kept for the suit (an old backpack without the socket: no plume there)
			if (!Backpack->DoesSocketExist(Sockets[i]))
			{
				continue;
			}
			Nozzle = UNiagaraFunctionLibrary::SpawnSystemAttached(JetSystemLoaded, Backpack, Sockets[i], FVector::ZeroVector,
				FRotator::ZeroRotator, EAttachLocation::SnapToTarget, /*bAutoDestroy*/ false, /*bAutoActivate*/ false);
			if (!Nozzle)
			{
				continue;
			}
			Nozzle->SetOwnerNoSee(bWearer && !EvaJetsFXWearerSees(i));
			Nozzles[i] = Nozzle;
			bNew = true;
		}
		if (!Nozzle)
		{
			continue;
		}
		if (bFire && (bNew || !bWasFiring || bSputter != bLastSputter))
		{
			Nozzle->SetVariableFloat(EvaJetsFXThinParam, bSputter ? 1.0f : 0.0f);
			// Art Review 1 (J4): the wearer's own braking puffs live longer, so they drift into the edges of the view
			Nozzle->SetVariableFloat(EvaJetsFXLifeScaleParam, bWearer && EvaJetsFXWearerSees(i) ? WearerBrakeLifeScale : 1.0f);
			// Each sputter pulse (and each new start) is the system's onset burst
			Nozzle->Activate(true);
		}
		else if (!bFire && bWasFiring)
		{
			// The puffs in the air finish; no new ones
			Nozzle->Deactivate();
		}
	}
}

void UEvaJetsFXComponent::UpdateLoop(USceneComponent* Parent, uint8 Mask, bool bSputter, bool bWearer)
{
	using namespace TTMEvaJetsFXLocal;

	// Sputtering is pulses of pft, not the steady hiss
	const int32 Directions = bSputter ? 0 : FMath::CountBits(static_cast<uint32>(Mask));
	if (Directions == 0)
	{
		if (LoopAudio && LoopDirections > 0)
		{
			LoopAudio->FadeOut(EvaJetsFXLoopFadeSeconds, 0.0f);
		}
		LoopDirections = 0;
		return;
	}
	if (!LoopSound || !Parent)
	{
		return;
	}
	// The wearer's is 2D and muffled, everyone else's 3D on the backpack: remade if that changes (possession)
	if (LoopAudio && (bLoopIsWearer != bWearer || (!bWearer && LoopAudio->GetAttachParent() != Parent)))
	{
		LoopAudio->Stop();
		LoopAudio->DestroyComponent();
		LoopAudio = nullptr;
	}
	if (!LoopAudio)
	{
		if (bWearer)
		{
			LoopAudio = UGameplayStatics::CreateSound2D(this, LoopSound, 1.0f, 1.0f, 0.0f, nullptr, false, /*bAutoDestroy*/ false);
			if (LoopAudio)
			{
				TTMEvaJetsFXLocal::EvaJetsFXMuffle(LoopAudio, WearerLowPassHz);
			}
		}
		else
		{
			LoopAudio = UGameplayStatics::SpawnSoundAttached(LoopSound, Parent, NAME_None, FVector::ZeroVector,
				EAttachLocation::SnapToTarget, /*bStopWhenAttachedToDestroyed*/ true, 1.0f, 1.0f, 0.0f, nullptr, nullptr,
				/*bAutoDestroy*/ false);
			if (LoopAudio)
			{
				LoopAudio->Stop();
			}
		}
		bLoopIsWearer = bWearer;
		LoopDirections = 0;
	}
	if (!LoopAudio)
	{
		return;
	}
	const float Extra = static_cast<float>(Directions - 1);
	const float Volume = (bWearer ? WearerJetVolume : 1.0f) * FMath::Pow(10.0f, LoopExtraDirectionDb * Extra / 20.0f);
	LoopAudio->SetVolumeMultiplier(Volume);
	LoopAudio->SetPitchMultiplier(1.0f + LoopExtraDirectionPitch * Extra);
	if (LoopDirections == 0 || !LoopAudio->IsPlaying())
	{
		LoopAudio->Play();
	}
	LoopDirections = Directions;
}

void UEvaJetsFXComponent::UpdateCues(USceneComponent* Parent, UStaticMeshComponent* Backpack, bool bWearer)
{
	FTTMEvaJetCues Cues;
	if (!TTMEvaPhysicsBridge::GetJetCues(Cast<ACharacter>(GetOwner()), Cues))
	{
		return;
	}
	// The first look only learns the counters (a late joiner hears no old cues)
	if (!bCuesPrimed)
	{
		LastCues = Cues;
		bCuesPrimed = true;
		return;
	}
	const bool bCutOut = Cues.CutOut != LastCues.CutOut;
	if (bCutOut)
	{
		PlayOneShot(CutOutSound, Parent, bWearer, true, 1.0f);
		PlayCutOutFX(Backpack, bWearer);
	}
	// The hold also goes off with the cut-out in the same frame: the cough says it, no ding
	if (Cues.HoldChanged != LastCues.HoldChanged && !bCutOut)
	{
		PlayOneShot(Cues.bHoldOn ? HoldOnSound.Get() : HoldOffSound.Get(), Parent, bWearer, false, OthersCueVolume);
	}
	if (Cues.LowBeep != LastCues.LowBeep)
	{
		PlayOneShot(LowBeepSound, Parent, bWearer, false, OthersCueVolume);
	}
	// Owner only (the counter stays 0 elsewhere): the dry click
	if (Cues.EmptyPress != LastCues.EmptyPress && bWearer && EmptyClickSound)
	{
		UGameplayStatics::PlaySound2D(this, EmptyClickSound);
	}
	LastCues = Cues;
}

void UEvaJetsFXComponent::PlayCutOutFX(UStaticMeshComponent* Backpack, bool bWearer)
{
	using namespace TTMEvaJetsFXLocal;
	if (!Backpack || !CutOutSystemLoaded)
	{
		return;
	}
	for (const FName& Socket : { EvaJetsFXCutOutSocketL, EvaJetsFXCutOutSocketR })
	{
		if (!Backpack->DoesSocketExist(Socket))
		{
			continue;
		}
		if (UNiagaraComponent* Wisp = UNiagaraFunctionLibrary::SpawnSystemAttached(CutOutSystemLoaded, Backpack, Socket,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, /*bAutoDestroy*/ true,
			/*bAutoActivate*/ false))
		{
			Wisp->SetOwnerNoSee(bWearer);
			Wisp->Activate(true);
		}
	}
}

void UEvaJetsFXComponent::PlayOneShot(USoundBase* Sound, USceneComponent* Parent, bool bWearer, bool bMuffle, float OthersVolume) const
{
	if (!Sound)
	{
		return;
	}
	if (bWearer)
	{
		UAudioComponent* Audio = UGameplayStatics::CreateSound2D(this, Sound,
			bMuffle ? WearerJetVolume : 1.0f, 1.0f, 0.0f, nullptr, false, /*bAutoDestroy*/ true);
		if (Audio)
		{
			if (bMuffle)
			{
				TTMEvaJetsFXLocal::EvaJetsFXMuffle(Audio, WearerLowPassHz);
			}
			Audio->Play();
		}
		return;
	}
	if (Parent)
	{
		UGameplayStatics::SpawnSoundAttached(Sound, Parent, NAME_None, FVector::ZeroVector, EAttachLocation::SnapToTarget,
			/*bStopWhenAttachedToDestroyed*/ true, OthersVolume);
	}
}
