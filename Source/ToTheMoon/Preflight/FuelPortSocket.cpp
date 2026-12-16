// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/FuelPortSocket.h"
#include "Preflight/PreflightTypes.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoItemComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "FuelPortSocket"

AFuelPortSocket::AFuelPortSocket()
{
	UseZone->SetBoxExtent(FVector(15.0f, 15.0f, 15.0f));
	UseZone->SetRelativeLocation(FVector::ZeroVector);

	NozzleSocket = CreateDefaultSubobject<USceneComponent>(TEXT("NozzleSocket"));
	NozzleSocket->SetupAttachment(Root);
}

void AFuelPortSocket::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFuelPortSocket, bPlugged);
}

void AFuelPortSocket::BeginPlay()
{
	Super::BeginPlay();

	if (!IsServer())
	{
		return;
	}

	bPlugged = bStartsPlugged;
	if (bStartsPlugged)
	{
		PlugInNextTick();
	}
}

void AFuelPortSocket::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PlugTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

AActor* AFuelPortSocket::GetNozzle() const
{
	if (Nozzle)
	{
		return Nozzle;
	}

	if (!CachedNozzle.IsValid() && !NozzleItemId.IsNone())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
				if (Item && Item->ManifestId == NozzleItemId)
				{
					CachedNozzle = *It;
					break;
				}
			}
		}
	}
	return CachedNozzle.Get();
}

FText AFuelPortSocket::GetUsePrompt() const
{
	return LOCTEXT("PromptUnplug", "Unplug fuel hose");
}

bool AFuelPortSocket::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!bPlugged)
	{
		OutRefusal = LOCTEXT("RefuseUnplugged", "[Ship] The fuel hose is already unplugged.");
		return false;
	}
	return true;
}

void AFuelPortSocket::OnUseCompleted(APlayerController* User)
{
	if (!bPlugged)
	{
		return;
	}

	Unplug(true, *FString::Printf(TEXT("unplugged by %s"), *GetNameSafe(User ? User->PlayerState.Get() : nullptr)));
}

void AFuelPortSocket::Unplug(bool bPop, const TCHAR* Why)
{
	if (!IsServer() || !bPlugged)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PlugTimerHandle);
	}

	bPlugged = false;
	ForceNetUpdate();

	AActor* NozzleActor = GetNozzle();
	UE_LOG(LogPreflight, Log, TEXT("Fuel hose %s (%s)."), NozzleActor ? TEXT("unplugged") : TEXT("unplugged (no nozzle actor)"), Why);
	if (!NozzleActor)
	{
		return;
	}

	TTMShipMotionBridge::SetPropSecured(NozzleActor, false);
	if (bPop && NozzleSocket)
	{
		TTMShipMotionBridge::PopProp(NozzleActor, NozzleSocket->GetComponentQuat().RotateVector(PopVelocityCmS));
	}
}

void AFuelPortSocket::PlugInNextTick()
{
	if (UWorld* World = GetWorld())
	{
		PlugTimerHandle = World->GetTimerManager().SetTimerForNextTick(this, &AFuelPortSocket::PlugInNow);
	}
}

void AFuelPortSocket::PlugInNow()
{
	if (!IsServer() || !bPlugged)
	{
		return;
	}

	AActor* NozzleActor = GetNozzle();
	if (!NozzleActor || !NozzleSocket)
	{
		UE_LOG(LogPreflight, Warning, TEXT("%s: no nozzle to plug in (set Nozzle, or give the nozzle's Cargo Item the id %s). The hose counts as plugged."),
			*GetName(), *NozzleItemId.ToString());
		return;
	}

	// Into the socket (lets go of any holder), then locked
	const FTransform SocketTransform(NozzleSocket->GetComponentQuat() * NozzlePlugRotation.Quaternion(), NozzleSocket->GetComponentLocation());
	TTMCargoCrateBridge::ResetCrate(NozzleActor, SocketTransform);
	TTMShipMotionBridge::SetPropSecured(NozzleActor, true);
	UE_LOG(LogPreflight, Log, TEXT("Fuel nozzle %s plugged into %s."), *NozzleActor->GetName(), *GetName());
}

void AFuelPortSocket::ResetForNewMission()
{
	if (!IsServer())
	{
		return;
	}

	CachedNozzle.Reset();
	bPlugged = bStartsPlugged;
	ForceNetUpdate();

	// The cargo manifest's reset also moves the nozzle (a "not on manifest" cargo item) this frame; plug in after it
	if (bStartsPlugged)
	{
		PlugInNextTick();
	}
}

bool AFuelPortSocket::GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const
{
	OutItem = EPreflightItem::FuelHose;
	bOutTrue = !bPlugged;
	return true;
}

void AFuelPortSocket::DebugMakeTrue(TArray<FString>& OutLines)
{
	if (bPlugged)
	{
		Unplug(true, TEXT("PreflightAllDone"));
		OutLines.Add(TEXT("fuel hose unplugged."));
	}
}

#undef LOCTEXT_NAMESPACE
