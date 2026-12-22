// Copyright Epic Games, Inc. All Rights Reserved.

#include "Station/DomeHornSpeaker.h"
#include "EVA/EvaTypes.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Preflight/ShipMotionBridge.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace TTMDomeHornLocal
{
	const FName DomeHornSocket(TEXT("HornSpeaker"));
	const FName DomeHornSocketOut(TEXT("HornSpeaker_Out"));
}

ADomeHornSpeaker::ADomeHornSpeaker()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SpeakerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpeakerMesh"));
	SpeakerMesh->SetupAttachment(Root);
	SpeakerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpeakerMesh->SetCanEverAffectNavigation(false);
}

void ADomeHornSpeaker::BeginPlay()
{
	Super::BeginPlay();

	if (SpeakerMesh)
	{
		if (!bShowMesh)
		{
			SpeakerMesh->SetVisibility(false);
		}
		else if (!SpeakerMesh->GetStaticMesh())
		{
			// The lounge's horn until the dome kit has its own (the pylon's horns are part of SM_Dome_InfoPylon)
			if (UStaticMesh* Horn = TTMEva::LoadEvaArt(TEXT("SM_Lounge_HornSpeaker")))
			{
				SpeakerMesh->SetStaticMesh(Horn);
			}
		}
	}
	if (!HornSound)
	{
		HornSound = TTMEva::LoadEvaSfx(TEXT("SFX_ShoreHorn"), TEXT("SFX_TugHonk"));
	}
	if (!ChimeSound)
	{
		ChimeSound = TTMEva::LoadEvaSfx(TEXT("SFX_PAChime"));
	}

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Heard in and near the dome only: full volume inside InnerRadiusCm, silent FalloffCm further out
	Falloff = NewObject<USoundAttenuation>(this, TEXT("DomeHornFalloff"));
	FSoundAttenuationSettings& Settings = Falloff->Attenuation;
	Settings.bAttenuate = true;
	Settings.bSpatialize = true;
	Settings.AttenuationShape = EAttenuationShape::Sphere;
	Settings.AttenuationShapeExtents = FVector(InnerRadiusCm, 0.0f, 0.0f);
	Settings.FalloffDistance = FMath::Max(FalloffCm, 1.0f);
	Settings.DistanceAlgorithm = EAttenuationDistanceModel::Linear;

	World->GetTimerManager().SetTimer(PollTimerHandle, this, &ADomeHornSpeaker::Poll, FMath::Max(PollSeconds, 0.05f), true);
	Poll();
}

void ADomeHornSpeaker::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PollTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

FVector ADomeHornSpeaker::GetSpeakerLocation() const
{
	using namespace TTMDomeHornLocal;
	if (SpeakerMesh && SpeakerMesh->GetStaticMesh())
	{
		if (SpeakerMesh->DoesSocketExist(DomeHornSocket))
		{
			return SpeakerMesh->GetSocketLocation(DomeHornSocket);
		}
		if (SpeakerMesh->DoesSocketExist(DomeHornSocketOut))
		{
			return SpeakerMesh->GetSocketLocation(DomeHornSocketOut);
		}
	}
	return GetActorLocation();
}

bool ADomeHornSpeaker::CoversLocalListener(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return false;
	}
	FVector Listener;
	FVector Front;
	FVector Right;
	PC->GetAudioListenerPosition(Listener, Front, Right);

	// Aboard the ship the ship PA is the speaker (unchanged), even docked by the dome
	bool bKnown = false;
	if (TTMShipMotionBridge::IsPointInShip(WorldContextObject, Listener, bKnown) && bKnown)
	{
		return false;
	}
	for (TActorIterator<ADomeHornSpeaker> It(World); It; ++It)
	{
		const ADomeHornSpeaker* Speaker = *It;
		if (Speaker && !Speaker->IsHidden() && Speaker->ChimeSound && Speaker->ChimeVolume > 0.0f
			&& FVector::Dist(Listener, Speaker->GetSpeakerLocation()) <= Speaker->InnerRadiusCm + Speaker->FalloffCm * 0.5f)
		{
			return true;
		}
	}
	return false;
}

void ADomeHornSpeaker::PlayHere(USoundBase* Sound, float Volume) const
{
	if (Sound && Volume > 0.0f)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetSpeakerLocation(), FRotator::ZeroRotator, Volume, 1.0f, 0.0f, Falloff);
	}
}

void ADomeHornSpeaker::Poll()
{
	const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	if (!Shore)
	{
		return;
	}
	const FShoreLeaveNetState& State = Shore->GetShoreState();

	// Baseline first (BeginPlay, a late joiner, or the shore leave state not replicated yet): nothing old replays
	if (!bBaselineTaken)
	{
		bBaselineTaken = true;
		ShownHornCount = State.HornCount;
		ShownPACount = State.PACount;
		return;
	}

	// A counter back at 0 is MissionStart's reset: silent (as shore leave's own cues)
	if (State.HornCount != ShownHornCount)
	{
		ShownHornCount = State.HornCount;
		if (State.HornCount != 0 && !IsHidden())
		{
			PlayHere(HornSound, HornVolume);
		}
	}
	if (State.PACount != ShownPACount)
	{
		ShownPACount = State.PACount;
		if (State.PACount != 0 && State.LastPA != EShoreLeavePA::None && State.LastPA != EShoreLeavePA::Recall && !IsHidden())
		{
			PlayHere(ChimeSound, ChimeVolume);
		}
	}
}
