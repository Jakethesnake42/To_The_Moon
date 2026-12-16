// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerPoints.h"
#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

APassengerSpawnPoint::APassengerSpawnPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetHidden(true);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

#if WITH_EDITORONLY_DATA
	FacingArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	if (FacingArrow)
	{
		FacingArrow->SetupAttachment(Root);
		FacingArrow->SetRelativeLocation(FVector(0.0f, 0.0f, 90.0f));
		FacingArrow->ArrowColor = FColor(255, 122, 47);
		FacingArrow->bIsScreenSizeScaled = true;
	}
#endif
}

APassengerDawdlePoint::APassengerDawdlePoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetHidden(true);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

APassengerCockpitPoint::APassengerCockpitPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetHidden(true);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

#if WITH_EDITORONLY_DATA
	FacingArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	if (FacingArrow)
	{
		FacingArrow->SetupAttachment(Root);
		FacingArrow->SetRelativeLocation(FVector(0.0f, 0.0f, 90.0f));
		FacingArrow->ArrowColor = FColor(230, 57, 70);
		FacingArrow->bIsScreenSizeScaled = true;
	}
#endif
}

APassengerCockpitPoint* APassengerCockpitPoint::Find(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<APassengerCockpitPoint> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}
