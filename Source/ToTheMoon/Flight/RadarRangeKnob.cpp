// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/RadarRangeKnob.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/RadarScopeComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "RadarRangeKnob"

namespace TTMRangeKnobLocal
{
	/** /Game/Audio is in DirectoriesToAlwaysCook. */
	const TCHAR* const RangeKnobClickSoundPath = TEXT("/Game/Audio/SFX/SFX_ButtonPress.SFX_ButtonPress");

	const FName RangeKnobSocket(TEXT("Knob"));

	/** Without the plate's Knob socket: 1.5 cm below the plate centre (+X is up the plate), on its 0.4 cm face. */
	const FVector RangeKnobFallbackLocation(-1.5f, 0.0f, 0.4f);
}

ARadarRangeKnob::ARadarRangeKnob()
{
	// The brief's plate is 11 x 11 cm; the Use box covers it and the knob (panel frame, +Z out)
	UseZone->SetBoxExtent(FVector(6.0f, 6.0f, 3.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));

	// On the console's hood face: the console's own collision sits under it
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MovingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PlateMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_RadarKnobPlate")));
	KnobMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_RadarKnob")));

	ConstructorHelpers::FObjectFinderOptional<USoundBase> ClickFinder(TTMRangeKnobLocal::RangeKnobClickSoundPath);
	ClickSound = ClickFinder.Get();
}

void ARadarRangeKnob::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ARadarRangeKnob, KnobState);
}

void ARadarRangeKnob::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
}

void ARadarRangeKnob::ApplyMeshes()
{
	using namespace TTMRangeKnobLocal;

	TTMFlightDeckAssets::ApplyMesh(BaseMesh, PlateMeshAsset);
	TTMFlightDeckAssets::ApplyMesh(MovingMesh, KnobMeshAsset);
	if (!MovingMesh || !BaseMesh)
	{
		return;
	}
	if (BaseMesh->DoesSocketExist(RangeKnobSocket))
	{
		MovingMesh->AttachToComponent(BaseMesh, FAttachmentTransformRules::KeepRelativeTransform, RangeKnobSocket);
		MovingMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	else
	{
		MovingMesh->AttachToComponent(BaseMesh, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
		MovingMesh->SetRelativeLocationAndRotation(RangeKnobFallbackLocation, FRotator::ZeroRotator);
	}
	KnobRestRotation = MovingMesh->GetRelativeRotation();
	bKnobRestRecorded = true;
	ApplyKnob(false);
}

void ARadarRangeKnob::BeginPlay()
{
	ApplyMeshes();
	Super::BeginPlay();

	// The state may have arrived before BeginPlay (no OnRep for that): show it, silently
	ShownTurnCount = KnobState.TurnCount;
	ApplyKnob(false);
}

void ARadarRangeKnob::OnPressedChanged()
{
	// The base put the pointer back at its rest pose: turn it to the setting again
	ApplyKnob(false);
}

void ARadarRangeKnob::OnRep_KnobState()
{
	// A late joiner gets the state before BeginPlay: show it without a click
	if (!HasActorBegunPlay())
	{
		ShownTurnCount = KnobState.TurnCount;
	}
	ApplyKnob(HasActorBegunPlay());
}

void ARadarRangeKnob::ApplyKnob(bool bClickIfTurned)
{
	if (MovingMesh && bKnobRestRecorded)
	{
		const float Yaw = KnobState.bNear ? NearYawDeg : FarYawDeg;
		MovingMesh->SetRelativeRotation((KnobRestRotation.Quaternion() * FRotator(0.0f, Yaw, 0.0f).Quaternion()).Rotator());
	}
	if (bClickIfTurned && KnobState.TurnCount != ShownTurnCount)
	{
		ShownTurnCount = KnobState.TurnCount;
		if (ClickSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetActorLocation());
		}
	}
}

FText ARadarRangeKnob::GetUsePrompt() const
{
	// The setting a turn would give, with the scope's live range (a dented antenna sees half as far)
	const bool bToNear = !KnobState.bNear;
	const FText Setting = bToNear ? LOCTEXT("SettingNear", "NEAR") : LOCTEXT("SettingFar", "FAR");
	if (const URadarScopeComponent* Scope = LinkedScope.Get())
	{
		const int32 Metres = FMath::RoundToInt(Scope->GetAheadRangeM(bToNear) / 10.0f) * 10;
		return FText::Format(LOCTEXT("PromptRange", "Radar range {0} ({1} m)"), Setting, FText::AsNumber(Metres));
	}
	return FText::Format(LOCTEXT("PromptRangeNoScope", "Radar range {0}"), Setting);
}

void ARadarRangeKnob::OnUseCompleted(APlayerController* User)
{
	if (!IsServer())
	{
		return;
	}
	KnobState.bNear = !KnobState.bNear;
	++KnobState.TurnCount;
	UE_LOG(LogShipNav, Log, TEXT("[Deck] Radar range %s by %s."), KnobState.bNear ? TEXT("NEAR") : TEXT("FAR"),
		*GetNameSafe(User ? User->PlayerState.Get() : nullptr));
	ForceNetUpdate();

	// The host never gets the OnRep: turn and click here
	ApplyKnob(true);
}

ARadarRangeKnob* ARadarRangeKnob::FindInWorld(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ARadarRangeKnob> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

#undef LOCTEXT_NAMESPACE
