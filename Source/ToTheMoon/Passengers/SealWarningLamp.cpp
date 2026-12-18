// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/SealWarningLamp.h"
#include "Passengers/InFlightEventComponent.h"
#include "EVA/EvaTypes.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace TTMSealWarningLampLocal
{
	/** Polled often enough for a clean 1 Hz blink (s). */
	constexpr float SealLampRefreshSeconds = 0.05f;

	const FName SealLampFaceSocket(TEXT("Face"));
	const FName SealLampTileSocket(TEXT("Tile"));
}

ASealWarningLamp::ASealWarningLamp()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	HousingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HousingMesh"));
	HousingMesh->SetupAttachment(Root);
	HousingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HousingMesh->SetCanEverAffectNavigation(false);

	FaceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FaceMesh"));
	FaceMesh->SetupAttachment(HousingMesh);
	FaceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FaceMesh->SetCanEverAffectNavigation(false);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(1.0f, 0.0f, -6.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextTop);
	Label->SetWorldSize(4.0f);
	Label->SetText(FText::FromString(TEXT("SEAL WARNING")));
	Label->SetTextRenderColor(FColor(0xE6, 0x39, 0x46));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ASealWarningLamp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void ASealWarningLamp::ApplyArt()
{
	using namespace TTMSealWarningLampLocal;

	const bool bDoor = Style == ESealWarningLampStyle::Door;
	UStaticMesh* Housing = TTMEva::LoadEvaArt(bDoor ? TEXT("SM_SealWarn_DoorHousing") : TEXT("SM_SealWarn_TileBracket"));
	UStaticMesh* KitOff = TTMEva::LoadEvaArt(bDoor ? TEXT("SM_SealWarn_DoorFace_Off") : TEXT("SM_SealWarn_Tile_Off"));
	UStaticMesh* KitOn = TTMEva::LoadEvaArt(bDoor ? TEXT("SM_SealWarn_DoorFace_On") : TEXT("SM_SealWarn_Tile_On"));
	const bool bKit = KitOff && KitOn;
	OffMesh = bKit ? KitOff : TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Red_Off"));
	OnMesh = bKit ? KitOn : TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Red_On"));

	HousingMesh->SetStaticMesh(bKit ? Housing : nullptr);
	// The face sits on the housing's socket (Face / Tile) when the housing has one, else at the actor's origin
	const FName Socket = bDoor ? SealLampFaceSocket : SealLampTileSocket;
	if (bKit && Housing && HousingMesh->DoesSocketExist(Socket))
	{
		FaceMesh->AttachToComponent(HousingMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	}
	else
	{
		FaceMesh->AttachToComponent(HousingMesh, FAttachmentTransformRules::KeepRelativeTransform);
		FaceMesh->SetRelativeTransform(FTransform::Identity);
	}
	FaceMesh->SetStaticMesh(OffMesh);
	Label->SetVisibility(!bKit);
	ShownOn = -1;
}

void ASealWarningLamp::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
	Refresh();
	GetWorldTimerManager().SetTimer(RefreshTimerHandle, this, &ASealWarningLamp::Refresh, TTMSealWarningLampLocal::SealLampRefreshSeconds, true);
}

void ASealWarningLamp::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RefreshTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void ASealWarningLamp::Refresh()
{
	const int8 On = UInFlightEventComponent::IsSealWarningLit(this) ? 1 : 0;
	if (On == ShownOn)
	{
		return;
	}
	ShownOn = On;
	UStaticMesh* Wanted = On ? OnMesh.Get() : OffMesh.Get();
	if (Wanted && FaceMesh->GetStaticMesh() != Wanted)
	{
		FaceMesh->SetStaticMesh(Wanted);
	}
}
