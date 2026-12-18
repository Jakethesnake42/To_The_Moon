// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/LoungeCorridorLamp.h"
#include "EVA/EvaTypes.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace TTMCorridorLampLocal
{
	/** A stutter's blink back on, seconds. */
	constexpr float CorridorLampStutterBlinkMin = 0.05f;
	constexpr float CorridorLampStutterBlinkMax = 0.15f;
}

ALoungeCorridorLamp::ALoungeCorridorLamp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;

	LampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampMesh"));
	SetRootComponent(LampMesh);
	LampMesh->SetMobility(EComponentMobility::Movable);
	LampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LampMesh->SetCanEverAffectNavigation(false);
	LampMesh->SetCastShadow(false);

	// A small cool fill under the tube; no shadows, so the flicker stays cheap
	TubeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TubeLight"));
	TubeLight->SetupAttachment(LampMesh);
	TubeLight->SetRelativeLocation(FVector(0.0f, 0.0f, -12.0f));
	TubeLight->SetMobility(EComponentMobility::Movable);
	TubeLight->SetIntensityUnits(ELightUnits::Candelas);
	TubeLight->SetIntensity(8.0f);
	TubeLight->SetAttenuationRadius(450.0f);
	TubeLight->SetLightColor(FLinearColor(0.85f, 0.95f, 1.0f));
	TubeLight->SetCastShadows(false);

	TubeAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("TubeAudio"));
	TubeAudio->SetupAttachment(LampMesh);
	TubeAudio->bAutoActivate = false;
}

void ALoungeCorridorLamp::BeginPlay()
{
	if (!OnMesh)
	{
		OnMesh = TTMEva::LoadEvaArt(TEXT("SM_Lounge_CorridorLamp_On"));
	}
	if (!OffMesh)
	{
		OffMesh = TTMEva::LoadEvaArt(TEXT("SM_Lounge_CorridorLamp_Off"));
	}
	if (!CrackleSound)
	{
		CrackleSound = TTMEva::LoadEvaSfx(TEXT("SFX_CorridorCrackle"));
	}
	if (!TubeSound)
	{
		TubeSound = TTMEva::LoadEvaSfx(TEXT("SFX_CorridorTube"));
	}
	if (TubeAudio && TubeSound)
	{
		TubeAudio->SetSound(TubeSound);
	}

	// Sit on the corridor's lamp socket when told to (the corridor mesh carries Lamp_1 and Lamp_2)
	if (SnapToActor && !SnapSocket.IsNone())
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(SnapToActor.Get());
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->DoesSocketExist(SnapSocket))
			{
				AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SnapSocket);
				break;
			}
		}
	}

	Super::BeginPlay();

	const UWorld* World = GetWorld();
	const bool bRenders = World && World->GetNetMode() != NM_DedicatedServer;
	SetLit(bFlickers, false);
	if (bFlickers && bRenders)
	{
		SetActorTickInterval(FMath::FRandRange(LitSecondsMin, FMath::Max(LitSecondsMin, LitSecondsMax)));
		SetActorTickEnabled(true);
	}
}

void ALoungeCorridorLamp::Tick(float DeltaSeconds)
{
	using namespace TTMCorridorLampLocal;
	Super::Tick(DeltaSeconds);

	// Lit -> a dropout (crackle); out -> a stutter blink or a full lit spell
	float Next = 0.0f;
	if (bLit)
	{
		SetLit(false, true);
		Next = FMath::FRandRange(DropoutSecondsMin, FMath::Max(DropoutSecondsMin, DropoutSecondsMax));
		bStutterNext = FMath::FRand() < StutterChance;
	}
	else
	{
		SetLit(true, false);
		Next = bStutterNext ? FMath::FRandRange(CorridorLampStutterBlinkMin, CorridorLampStutterBlinkMax)
			: FMath::FRandRange(LitSecondsMin, FMath::Max(LitSecondsMin, LitSecondsMax));
		bStutterNext = false;
	}
	SetActorTickInterval(FMath::Max(Next, 0.02f));
}

void ALoungeCorridorLamp::SetLit(bool bNewLit, bool bCrackle)
{
	if (bLitApplied && bLit == bNewLit)
	{
		return;
	}
	bLitApplied = true;
	bLit = bNewLit;

	if (LampMesh)
	{
		if (UStaticMesh* Mesh = bLit ? OnMesh : OffMesh)
		{
			LampMesh->SetStaticMesh(Mesh);
		}
	}
	if (TubeLight)
	{
		TubeLight->SetVisibility(bLit);
	}

	const UWorld* World = GetWorld();
	const bool bAudible = World && World->GetNetMode() != NM_DedicatedServer && !IsHidden();
	if (TubeAudio && TubeAudio->Sound)
	{
		if (bLit && bAudible)
		{
			TubeAudio->Play();
		}
		else
		{
			TubeAudio->Stop();
		}
	}
	if (bCrackle && bAudible && CrackleSound && LampMesh)
	{
		UGameplayStatics::PlaySoundAtLocation(this, CrackleSound, LampMesh->GetComponentLocation(), 1.0f, FMath::FRandRange(0.9f, 1.1f));
	}
}
