// Copyright Epic Games, Inc. All Rights Reserved.

#include "Docking/DockStnLamp.h"
#include "Docking/DockingControlComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

ADockStnLamp::ADockStnLamp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	bReplicates = false;

	Lamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lamp"));
	RootComponent = Lamp;
	Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lamp->SetCanEverAffectNavigation(false);
	Lamp->SetGenerateOverlapEvents(false);

	OnAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_DockStnLamp_On")));
	OffAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_DockStnLamp_Off")));
}

void ADockStnLamp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadLampMeshes();
	SetLampLit(false);
}

void ADockStnLamp::BeginPlay()
{
	Super::BeginPlay();
	LoadLampMeshes();
	SetLampLit(false);
}

void ADockStnLamp::LoadLampMeshes()
{
	OnMesh = TTMFlightDeckAssets::LoadMeshIfPresent(OnAsset);
	OffMesh = TTMFlightDeckAssets::LoadMeshIfPresent(OffAsset);
}

void ADockStnLamp::SetLampLit(bool bLit)
{
	bShownLit = bLit;
	UStaticMesh* Wanted = bLit ? OnMesh : OffMesh;
	if (Lamp && Wanted && Lamp->GetStaticMesh() != Wanted)
	{
		Lamp->SetStaticMesh(Wanted);
	}
}

void ADockStnLamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	const bool bLit = Docking && Docking->GetControl() == EDockControl::Manual;
	if (bLit != bShownLit)
	{
		SetLampLit(bLit);
	}
}
