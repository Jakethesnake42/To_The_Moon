// Copyright Epic Games, Inc. All Rights Reserved.

#include "Refuel/FuelPumpStation.h"
#include "Refuel/RefuelBridge.h"
#include "Refuel/RefuelComponent.h"
#include "Preflight/FuelPortSocket.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/CargoItemComponent.h"
#include "EVA/EvaTypes.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace TTMPumpStationHelpers
{
	const FName PumpStationNozzleTag(TEXT("DepotNozzle"));
}

AFuelPumpStation::AFuelPumpStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);

	HolsterSocket = CreateDefaultSubobject<USceneComponent>(TEXT("HolsterSocket"));
	HolsterSocket->SetupAttachment(Root);
	HolsterSocket->SetRelativeLocation(FVector(30.0f, 0.0f, 110.0f));

	HoseReel = CreateDefaultSubobject<USceneComponent>(TEXT("HoseReel"));
	HoseReel->SetupAttachment(Root);
	HoseReel->SetRelativeLocation(FVector(0.0f, 40.0f, 90.0f));

	// physics-netcode's tether, when the class is in the build (Refuel/RefuelBridge)
	HoseTether = TTMRefuelBridge::CreateHoseTether(this, HoseReel);

	PressureLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PressureLamp"));
	PressureLamp->SetupAttachment(Root);
	PressureLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PressureLamp->SetRelativeLocation(FVector(42.0f, -20.0f, 150.0f));

	TankReadout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("TankReadout"));
	TankReadout->SetupAttachment(Root);
	TankReadout->SetRelativeLocation(FVector(42.0f, 0.0f, 165.0f));
	TankReadout->SetHorizontalAlignment(EHTA_Center);
	TankReadout->SetWorldSize(12.0f);
	TankReadout->SetText(FText::FromString(TEXT("TANK --")));

	PumpReadout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PumpReadout"));
	PumpReadout->SetupAttachment(Root);
	PumpReadout->SetRelativeLocation(FVector(42.0f, 0.0f, 150.0f));
	PumpReadout->SetHorizontalAlignment(EHTA_Center);
	PumpReadout->SetWorldSize(10.0f);
	PumpReadout->SetText(FText::FromString(TEXT("PUMP OFF")));

	PumpAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("PumpAudio"));
	PumpAudio->SetupAttachment(Root);
	PumpAudio->bAutoActivate = false;
}

AFuelPumpStation* AFuelPumpStation::FindStation(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<AFuelPumpStation> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void AFuelPumpStation::BeginPlay()
{
	Super::BeginPlay();

	if (!ClampHeldSound)
	{
		ClampHeldSound = TTMEva::LoadEvaSfx(TEXT("SFX_ClampHeld"));
	}

	if (!HasAuthority())
	{
		return;
	}

	AActor* Nozzle = GetDepotNozzle();
	if (!Nozzle)
	{
		UE_LOG(LogRefuel, Warning, TEXT("%s: no depot nozzle (set Depot Nozzle, or give a prop the Cargo Item id %s or the tag %s). The refuel can't seat anything."),
			*GetName(), *DepotNozzleItemId.ToString(), *TTMPumpStationHelpers::PumpStationNozzleTag.ToString());
		return;
	}

	// The hose, the aim along the view, and the lock rule (closed until the refuel opens)
	TTMRefuelBridge::SetHoseTetheredActor(HoseTether, Nozzle);
	TTMRefuelBridge::SetAimAlongView(Nozzle, true, NozzleSpoutAxisLocal, NozzleUpAxisLocal);
	SetNozzleGrabRule(false, TEXT("[Depot] The pump opens once you sign for your delivery."));
	HolsterNozzleNextTick(TEXT("start of play"));
	UE_LOG(LogRefuel, Log, TEXT("%s: depot nozzle %s on a %.0f cm hose (%s)."), *GetName(), *Nozzle->GetName(),
		TTMRefuelBridge::GetHoseLengthCm(HoseTether), *TTMRefuelBridge::DescribeApis());
}

void AFuelPumpStation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HolsterTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

AActor* AFuelPumpStation::GetDepotNozzle() const
{
	if (DepotNozzle)
	{
		return DepotNozzle;
	}

	if (!CachedNozzle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
				if ((Item && !DepotNozzleItemId.IsNone() && Item->ManifestId == DepotNozzleItemId) || It->ActorHasTag(TTMPumpStationHelpers::PumpStationNozzleTag))
				{
					CachedNozzle = *It;
					break;
				}
			}
		}
	}
	return CachedNozzle.Get();
}

AFuelPortSocket* AFuelPumpStation::GetFuelPort() const
{
	if (FuelPort)
	{
		return FuelPort;
	}

	if (!CachedPort.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AFuelPortSocket> It(World); It; ++It)
			{
				CachedPort = *It;
				break;
			}
		}
	}
	return CachedPort.Get();
}

FTransform AFuelPumpStation::GetHolsterTransform() const
{
	return HolsterSocket ? HolsterSocket->GetComponentTransform() : GetActorTransform();
}

bool AFuelPumpStation::IsInSeatCone(const AActor* Nozzle, const FTransform& SeatTransform, float& OutTipDistanceCm, float& OutAngleDeg) const
{
	OutTipDistanceCm = TNumericLimits<float>::Max();
	OutAngleDeg = 180.0f;
	if (!Nozzle)
	{
		return false;
	}

	// Compare the nozzle as it is with the nozzle as it would sit: tip position and spout direction
	const FTransform NozzleTransform = Nozzle->GetActorTransform();
	const FVector Axis = NozzleSpoutAxisLocal.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	OutTipDistanceCm = static_cast<float>(FVector::Dist(NozzleTransform.TransformPosition(NozzleSpoutTipLocal), SeatTransform.TransformPosition(NozzleSpoutTipLocal)));
	const double Dot = FVector::DotProduct(NozzleTransform.TransformVectorNoScale(Axis), SeatTransform.TransformVectorNoScale(Axis));
	OutAngleDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot, -1.0, 1.0))));
	return OutTipDistanceCm <= SeatTipDistanceCm && OutAngleDeg <= SeatMaxAngleDeg;
}

void AFuelPumpStation::HolsterNozzleNextTick(const TCHAR* Why)
{
	if (!HasAuthority())
	{
		return;
	}
	PendingHolsterWhy = Why;
	if (UWorld* World = GetWorld())
	{
		HolsterTimerHandle = World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			HolsterNozzleNow(*PendingHolsterWhy);
		}));
	}
}

void AFuelPumpStation::HolsterNozzleNow(const TCHAR* Why)
{
	AActor* Nozzle = GetDepotNozzle();
	if (!HasAuthority() || !Nozzle)
	{
		return;
	}

	TTMRefuelBridge::SecureAt(Nozzle, GetHolsterTransform());
	UE_LOG(LogRefuel, Log, TEXT("Depot nozzle %s in the holster, locked (%s)."), *Nozzle->GetName(), Why);
}

void AFuelPumpStation::SetNozzleGrabRule(bool bGrabAllowed, const FString& Refusal)
{
	if (AActor* Nozzle = HasAuthority() ? GetDepotNozzle() : nullptr)
	{
		TTMRefuelBridge::SetGrabReleasesLock(Nozzle, bGrabAllowed, Refusal);
	}
}

void AFuelPumpStation::PlayDroveOffJolt(float Strength)
{
	if (HasAuthority() && Strength > 0.0f)
	{
		TTMShipMotionBridge::PlayCameraJolt(this, Strength);
	}
}

void AFuelPumpStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateCosmetics(DeltaSeconds);
}

void AFuelPumpStation::ApplyLamp(UStaticMeshComponent* Lamp, UMaterialInterface* Material) const
{
	if (Lamp && Material && Lamp->GetMaterial(0) != Material)
	{
		Lamp->SetMaterial(0, Material);
	}
}

void AFuelPumpStation::PlayAt(USoundBase* Sound, const FVector& Location) const
{
	if (Sound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location);
	}
}

void AFuelPumpStation::UpdateCosmetics(float DeltaSeconds)
{
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	if (!Refuel)
	{
		return;
	}

	const FRefuelState& State = Refuel->GetRefuelState();
	AFuelPortSocket* Port = GetFuelPort();
	const FVector PortLocation = Port ? Port->GetActorLocation() : GetActorLocation();
	const FVector PumpLocation = GetActorLocation();

	BlinkClock += DeltaSeconds;
	const bool bBlinkOn = FMath::Fmod(BlinkClock * WarningBlinkHz, 1.0) < 0.5;
	const bool bWarning = State.bOpen && State.SurgeState == ERefuelSurgeState::Warning;
	const bool bFlowing = State.FlowLitresPerSecond > 0.0f;

	// Readouts and the pressure lamp
	const int32 Percent = FMath::RoundToInt(State.GetTankPercent());
	const FString TankText = State.TankCapacityLitres <= 0.0f ? FString(TEXT("TANK --"))
		: State.IsTankFull() ? FString(TEXT("TANK FULL")) : FString::Printf(TEXT("TANK %d%%"), Percent);
	if (TankReadout && !TankReadout->Text.ToString().Equals(TankText))
	{
		TankReadout->SetText(FText::FromString(TankText));
	}
	const FString PumpText = State.bPumpOn ? TEXT("PUMP ON") : TEXT("PUMP OFF");
	if (PumpReadout && !PumpReadout->Text.ToString().Equals(PumpText))
	{
		PumpReadout->SetText(FText::FromString(PumpText));
	}
	ApplyLamp(PressureLamp, bWarning ? (bBlinkOn ? LampAmberMaterial : LampOffMaterial) : (bFlowing ? LampGreenMaterial : LampOffMaterial));

	// R3: the Long-Reach clamp held a surge: two green winks (dark ClampWinkSeconds, twice) and the clack, live only
	if (bHaveLastState && State.bOpen && State.ClampHolds > LastState.ClampHolds)
	{
		ClampWinkStart = BlinkClock;
		PlayAt(ClampHeldSound, PortLocation);
	}
	bool bWinkDark = false;
	if (ClampWinkStart >= 0.0)
	{
		const double Age = BlinkClock - ClampWinkStart;
		const double Wink = FMath::Max(0.02, static_cast<double>(ClampWinkSeconds));
		bWinkDark = Age < Wink || (Age >= 2.0 * Wink && Age < 3.0 * Wink);
		if (Age >= 3.0 * Wink)
		{
			ClampWinkStart = -1.0;
		}
	}

	if (Port)
	{
		Port->ApplyRefuelVisuals(State.bOpen || State.bClosed, State.SeatedNozzle != nullptr, bWarning, bBlinkOn, TankText,
			LampOffMaterial, LampGreenMaterial, LampAmberMaterial, bWinkDark);
	}

	// The pump thrum while fuel flows
	if (PumpAudio && PumpThrumSound && GetNetMode() != NM_DedicatedServer)
	{
		if (bFlowing && !PumpAudio->IsPlaying())
		{
			PumpAudio->SetSound(PumpThrumSound);
			PumpAudio->Play();
		}
		else if (!bFlowing && PumpAudio->IsPlaying())
		{
			PumpAudio->Stop();
		}
	}

	// One-shots on changes (the first sample after joining stays silent)
	if (bHaveLastState && State.bOpen)
	{
		if (State.SurgeState == ERefuelSurgeState::Warning && LastState.SurgeState != ERefuelSurgeState::Warning)
		{
			PlayAt(SurgeWarningSound, PumpLocation);
			PlayAt(SurgeWarningSound, PortLocation);
		}
		if (State.SurgesBraced > LastState.SurgesBraced)
		{
			PlayAt(BraceThunkSound, PortLocation);
		}
		if (State.PopOuts > LastState.PopOuts)
		{
			PlayAt(PopSpraySound, PortLocation);
		}
		if (State.SeatedNozzle && !LastState.SeatedNozzle)
		{
			PlayAt(SeatClunkSound, PortLocation);
		}
		if (State.IsTankFull() && !LastState.IsTankFull() && State.PumpedLitres > 0.0f)
		{
			PlayAt(FullDingSound, PumpLocation);
		}
	}
	if (bHaveLastState && State.bDroveOffWithHose && !LastState.bDroveOffWithHose)
	{
		PlayAt(HoseRipSound, PortLocation);
	}

	LastState = State;
	bHaveLastState = true;
}
