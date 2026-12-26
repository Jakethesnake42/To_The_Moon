// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/FuelPortSocket.h"
#include "Preflight/PreflightTypes.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoItemComponent.h"
#include "Refuel/RefuelComponent.h"
#include "Company/CompanyTypes.h"
#include "Company/UpgradeFit.h"
#include "EVA/EvaTypes.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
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

	// The port mouth (X out of the hull): the depot nozzle's spout tip seats here, not on the home nozzle's grip point
	DepotSeatPoint = CreateDefaultSubobject<USceneComponent>(TEXT("DepotSeatPoint"));
	DepotSeatPoint->SetupAttachment(Root);

	RingLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RingLamp"));
	RingLamp->SetupAttachment(Root);
	RingLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// R3: the Long-Reach collar, on the port plate's own pivot (hidden until fitted; no collision: the seat is unchanged)
	CollarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CollarMesh"));
	CollarMesh->SetupAttachment(BaseMesh);
	CollarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CollarMesh->SetGenerateOverlapEvents(false);
	CollarMesh->SetCanEverAffectNavigation(false);
	CollarMesh->SetVisibility(false);

	DialReadout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DialReadout"));
	DialReadout->SetupAttachment(Root);
	// Under the port (beside it at local y -52 it ran into the FUEL HOSE label)
	DialReadout->SetRelativeLocation(FVector(5.0f, 0.0f, -38.0f));
	DialReadout->SetHorizontalAlignment(EHTA_Center);
	DialReadout->SetWorldSize(8.0f);
	DialReadout->SetText(FText::GetEmpty());
}

void AFuelPortSocket::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFuelPortSocket, bPlugged);
}

void AFuelPortSocket::BeginPlay()
{
	Super::BeginPlay();

	if (CollarMesh && !CollarMesh->GetStaticMesh())
	{
		CollarMesh->SetStaticMesh(TTMEva::LoadEvaArt(TEXT("SM_Fuel_LongReachCollar")));
	}
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		UpgradeFitHandle = Fit->OnFitChanged.AddUObject(this, &AFuelPortSocket::HandleUpgradeFit);
		if (CollarMesh)
		{
			CollarMesh->SetVisibility(Fit->IsFitted(TTMUpgrades::LongHose()));
		}
	}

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
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		Fit->OnFitChanged.Remove(UpgradeFitHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void AFuelPortSocket::HandleUpgradeFit(FName ItemId, bool bOwned, bool bLive)
{
	if (ItemId != TTMUpgrades::LongHose() || !CollarMesh)
	{
		return;
	}
	CollarMesh->SetVisibility(bOwned);
	// The Fit-Out Crew: one puff and one clatter at the port (art brief R3.4)
	if (bLive && bOwned && CollarMesh->GetStaticMesh())
	{
		UUpgradeFitSubsystem::PlayFitOutPuff(this, CollarMesh->Bounds.Origin, 1.0f);
		UUpgradeFitSubsystem::PlayFitOutClatter(this, CollarMesh->Bounds.Origin);
	}
}

bool AFuelPortSocket::IsCollarShown() const
{
	return CollarMesh && CollarMesh->IsVisible() && CollarMesh->GetStaticMesh() != nullptr;
}

UMaterialInterface* AFuelPortSocket::GetRingLampMaterial() const
{
	return RingLamp ? RingLamp->GetMaterial(0) : nullptr;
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
	if (IsDepotBraceMode())
	{
		return LOCTEXT("PromptBrace", "Hold the nozzle in");
	}
	return LOCTEXT("PromptUnplug", "Unplug fuel hose");
}

bool AFuelPortSocket::IsDepotBraceMode() const
{
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	return Refuel && Refuel->IsRefuelOpen() && Refuel->GetRefuelState().SeatedNozzle != nullptr;
}

bool AFuelPortSocket::CanContinueUse(const APlayerController* User) const
{
	// A brace lasts while the nozzle stays seated (the refuel also ends the holds before it unseats it)
	return !IsContinuousHold() || IsDepotBraceMode();
}

void AFuelPortSocket::OnUseStarted(APlayerController* User)
{
	Super::OnUseStarted(User);

	if (IsServer() && IsDepotBraceMode())
	{
		if (URefuelComponent* Refuel = URefuelComponent::Get(this))
		{
			Refuel->AddBracer(User);
		}
	}
}

void AFuelPortSocket::OnUseStopped(APlayerController* User, bool bCompleted)
{
	Super::OnUseStopped(User, bCompleted);

	// Always: a brace may end after the seat is gone (the refuel ends the holds first, then unseats)
	if (IsServer())
	{
		if (URefuelComponent* Refuel = URefuelComponent::Get(this))
		{
			Refuel->RemoveBracer(User);
		}
	}
}

bool AFuelPortSocket::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (IsDepotBraceMode())
	{
		return true;
	}
	if (!bPlugged)
	{
		OutRefusal = LOCTEXT("RefuseUnplugged", "[Ship] The fuel hose is already unplugged.");
		return false;
	}
	return true;
}

void AFuelPortSocket::OnUseCompleted(APlayerController* User)
{
	// A brace never completes; the unplug is only for the home nozzle
	if (!bPlugged || IsDepotBraceMode())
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

FTransform AFuelPortSocket::GetDepotSeatTransform(const FVector& SpoutTipLocal) const
{
	if (!DepotSeatPoint)
	{
		return GetActorTransform();
	}

	// Turned into the hull, then moved so the spout tip sits on the port mouth
	const FQuat SeatRotation = DepotSeatPoint->GetComponentQuat() * DepotNozzleSeatRotation.Quaternion();
	const FVector Pivot = DepotSeatPoint->GetComponentLocation() - SeatRotation.RotateVector(SpoutTipLocal);
	return FTransform(SeatRotation, Pivot);
}

void AFuelPortSocket::PopDepotNozzle(AActor* DepotNozzle)
{
	if (!IsServer() || !DepotNozzle)
	{
		return;
	}

	TTMShipMotionBridge::SetPropSecured(DepotNozzle, false);
	if (DepotSeatPoint)
	{
		TTMShipMotionBridge::PopProp(DepotNozzle, DepotSeatPoint->GetComponentQuat().RotateVector(DepotPopVelocityCmS));
	}
}

void AFuelPortSocket::ForgetHomeNozzleAtDepot(const TCHAR* Why)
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
	UE_LOG(LogPreflight, Warning, TEXT("%s: the home nozzle was still plugged in at the depot (%s): counted unplugged, left locked where it is until MissionStart."), *GetName(), Why);
}

void AFuelPortSocket::ApplyRefuelVisuals(bool bActive, bool bSeated, bool bWarning, bool bBlinkOn, const FString& DialText,
	UMaterialInterface* OffMaterial, UMaterialInterface* GreenMaterial, UMaterialInterface* AmberMaterial, bool bWinkDark)
{
	// Dark / steady green seated / the warning blink (R3: Hazard Red, the station's warning material) / R3: two green
	// winks (dark in between) when the Long-Reach clamp holds a surge
	UMaterialInterface* Wanted = OffMaterial;
	if (bActive && bWarning && bSeated)
	{
		Wanted = bBlinkOn ? AmberMaterial : OffMaterial;
	}
	else if (bActive && bSeated)
	{
		Wanted = bWinkDark ? OffMaterial : GreenMaterial;
	}
	if (RingLamp && Wanted && RingLamp->GetMaterial(0) != Wanted)
	{
		RingLamp->SetMaterial(0, Wanted);
	}

	const FString Dial = bActive ? DialText : FString();
	if (DialReadout && !DialReadout->Text.ToString().Equals(Dial))
	{
		DialReadout->SetText(FText::FromString(Dial));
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
