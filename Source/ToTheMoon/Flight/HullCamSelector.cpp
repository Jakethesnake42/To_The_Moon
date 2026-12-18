// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/HullCamSelector.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/FlightDeckConsole.h"
#include "Flight/ShipNavTypes.h"
#include "EVA/EvaTypes.h"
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

#define LOCTEXT_NAMESPACE "HullCamSelector"

namespace TTMHullCamSelectorLocal
{
	const TCHAR* const HullCamSelectorCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FName HullCamSelectorKnobSocket(TEXT("Knob"));
	const FName HullCamSelectorConsoleSocket(TEXT("HullCamSelector"));

	/** Without the plate's Knob socket: the plate centre, on its face. */
	const FVector HullCamSelectorKnobFallback(0.0f, 0.0f, 0.6f);
	/** The detent spacing (deg) when DetentYawDeg has a single entry. */
	constexpr float HullCamSelectorDetentStepDeg = 30.0f;
}

AHullCamSelector::AHullCamSelector()
{
	using namespace TTMHullCamSelectorLocal;

	// A plate about 12 x 12 cm on the console face (+Z out, +X up); the Use box covers it and the knob
	UseZone->SetBoxExtent(FVector(7.0f, 7.0f, 3.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));

	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MovingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Placeholders until the F6d art is imported: a thin plate and a pointer bar
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> SelectorCube(HullCamSelectorCubePath);
	BaseMesh->SetStaticMesh(SelectorCube.Get());
	BaseMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.008f));
	MovingMesh->SetStaticMesh(SelectorCube.Get());
	MovingMesh->SetRelativeScale3D(FVector(0.05f, 0.012f, 0.02f));

	PlateMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_HullCamPlate")));
	KnobMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_RadarKnob")));
}

void AHullCamSelector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHullCamSelector, KnobState);
}

void AHullCamSelector::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
}

void AHullCamSelector::ApplyMeshes()
{
	using namespace TTMHullCamSelectorLocal;

	if (!MovingMesh || !BaseMesh)
	{
		return;
	}
	const bool bPlateArt = TTMFlightDeckAssets::LoadMeshIfPresent(PlateMeshAsset) != nullptr;
	const bool bKnobArt = TTMFlightDeckAssets::LoadMeshIfPresent(KnobMeshAsset) != nullptr;
	TTMFlightDeckAssets::ApplyMesh(BaseMesh, PlateMeshAsset);
	TTMFlightDeckAssets::ApplyMesh(MovingMesh, KnobMeshAsset);
	if (bPlateArt)
	{
		BaseMesh->SetRelativeScale3D(FVector::OneVector);
	}
	if (BaseMesh->DoesSocketExist(HullCamSelectorKnobSocket))
	{
		MovingMesh->AttachToComponent(BaseMesh, FAttachmentTransformRules::KeepRelativeTransform, HullCamSelectorKnobSocket);
		MovingMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	else
	{
		// The placeholder plate is scaled: hang the knob off the root instead
		MovingMesh->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
		MovingMesh->SetRelativeLocationAndRotation(HullCamSelectorKnobFallback, FRotator::ZeroRotator);
	}
	if (bKnobArt)
	{
		MovingMesh->SetRelativeScale3D(FVector::OneVector);
	}
	KnobRestRotation = MovingMesh->GetRelativeRotation();
	bKnobRestRecorded = true;
	ApplyKnob(false);
}

void AHullCamSelector::BeginPlay()
{
	if (!ClickSound)
	{
		ClickSound = TTMEva::LoadEvaSfx(TEXT("SFX_HullCamChannel"), TEXT("SFX_ButtonPress"));
	}
	ApplyMeshes();
	if (bSnapToConsole)
	{
		TrySnapToConsole();
	}
	Super::BeginPlay();

	// The state may have arrived before BeginPlay (no OnRep for that): show it, silently
	ShownTurnCount = KnobState.TurnCount;
	ApplyKnob(false);
}

bool AHullCamSelector::TrySnapToConsole()
{
	using namespace TTMHullCamSelectorLocal;

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	for (TActorIterator<AFlightDeckConsole> It(World); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh->DoesSocketExist(HullCamSelectorConsoleSocket))
			{
				const FTransform At = Mesh->GetSocketTransform(HullCamSelectorConsoleSocket, RTS_World);
				SetActorLocationAndRotation(At.GetLocation(), At.GetRotation());
				return true;
			}
		}
	}
	return false;
}

void AHullCamSelector::SnapToConsole()
{
#if WITH_EDITOR
	Modify();
#endif
	if (!TrySnapToConsole())
	{
		UE_LOG(LogShipNav, Warning, TEXT("[HullCam] %s: no AFlightDeckConsole with a HullCamSelector socket in this level (import with --set F6d)."), *GetName());
	}
}

void AHullCamSelector::OnPressedChanged()
{
	// The base put the pointer back at its rest pose: turn it to the position again
	ApplyKnob(false);
}

void AHullCamSelector::OnRep_KnobState()
{
	// A late joiner gets the state before BeginPlay: show it without a clunk
	if (!HasActorBegunPlay())
	{
		ShownTurnCount = KnobState.TurnCount;
	}
	ApplyKnob(HasActorBegunPlay());
}

void AHullCamSelector::ApplyKnob(bool bClickIfTurned)
{
	if (MovingMesh && bKnobRestRecorded)
	{
		const int32 Index = static_cast<int32>(GetChannel());
		// A placed selector may have saved the F6d 5-entry array: past its end, keep stepping by its last spacing (30 deg),
		// so 5 NOSE still gets its own detent
		float Yaw = 0.0f;
		if (DetentYawDeg.IsValidIndex(Index))
		{
			Yaw = DetentYawDeg[Index];
		}
		else if (DetentYawDeg.Num() > 0)
		{
			const int32 Last = DetentYawDeg.Num() - 1;
			const float Step = Last > 0 ? DetentYawDeg[Last] - DetentYawDeg[Last - 1] : TTMHullCamSelectorLocal::HullCamSelectorDetentStepDeg;
			Yaw = DetentYawDeg[Last] + Step * static_cast<float>(Index - Last);
		}
		MovingMesh->SetRelativeRotation((KnobRestRotation.Quaternion() * FRotator(0.0f, Yaw, 0.0f).Quaternion()).Rotator());
	}
	if (bClickIfTurned && KnobState.TurnCount != ShownTurnCount)
	{
		ShownTurnCount = KnobState.TurnCount;
		LocalTurnTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		if (ClickSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetActorLocation());
		}
	}
}

FText AHullCamSelector::GetUsePrompt() const
{
	const EHullCamChannel Next = static_cast<EHullCamChannel>((static_cast<int32>(GetChannel()) + 1) % TTMHullCam::ChannelCount);
	return FText::Format(LOCTEXT("Prompt", "Hull camera {0} (now {1})"),
		FText::FromString(TTMHullCam::ChannelLabel(Next)), FText::FromString(TTMHullCam::ChannelLabel(GetChannel())));
}

void AHullCamSelector::OnUseCompleted(APlayerController* User)
{
	if (!IsServer())
	{
		return;
	}
	KnobState.Channel = static_cast<uint8>((static_cast<int32>(GetChannel()) + 1) % TTMHullCam::ChannelCount);
	++KnobState.TurnCount;
	UE_LOG(LogShipNav, Log, TEXT("[HullCam] Selector to %s by %s."), TTMHullCam::ChannelLabel(GetChannel()),
		*GetNameSafe(User ? User->PlayerState.Get() : nullptr));
	ForceNetUpdate();

	// The host never gets the OnRep: turn and clunk here
	ApplyKnob(true);
}

AHullCamSelector* AHullCamSelector::FindInWorld(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AHullCamSelector> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

#undef LOCTEXT_NAMESPACE
