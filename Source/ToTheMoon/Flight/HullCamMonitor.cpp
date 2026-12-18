// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/HullCamMonitor.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/FlightDeckConsole.h"
#include "Flight/HullCamSelector.h"
#include "Flight/ShipNavTypes.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMHullCamMonitorLocal
{
	const TCHAR* const HullCamMonitorCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FName HullCamMonitorConsoleSocket(TEXT("HullCamMonitor"));
	const FName HullCamMonitorScreenSocket(TEXT("Screen"));
	const FName HullCamParamChannel(TEXT("Channel"));
	const FName HullCamParamPowerOn(TEXT("PowerOn"));
	const FName HullCamParamRoll(TEXT("Roll"));
	const FName HullCamParamFeed(TEXT("Feed"));
	const TCHAR* const HullCamFeedPackage = TEXT("/Game/Art/FirstPlayable/Textures/RT_HullCam");

	/** The feed's size when RT_HullCam is not there (the brief's). */
	constexpr int32 HullCamFeedWidth = 160;
	constexpr int32 HullCamFeedHeight = 120;

	/** How often the crew-outside count and the lookups are refreshed (s). */
	constexpr double HullCamStatusSeconds = 0.1;
	constexpr double HullCamLookupSeconds = 2.0;
}

AHullCamMonitor::AHullCamMonitor()
{
	using namespace TTMHullCamMonitorLocal;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f / 30.0f;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	// Placeholder until SM_FlightDeck_HullCamMonitor is imported: a 36 x 30 cabinet-sized box
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> MonitorCube(HullCamMonitorCubePath);
	MonitorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MonitorMesh"));
	MonitorMesh->SetupAttachment(Root);
	MonitorMesh->SetStaticMesh(MonitorCube.Get());
	MonitorMesh->SetRelativeScale3D(FVector(0.3f, 0.36f, 0.3f));
	MonitorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MonitorMesh->SetCanEverAffectNavigation(false);

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = false;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->FOVAngle = 70.0f;
	Capture->MaxViewDistanceOverride = 1000000.0f;
	// The brief's cost rule: no dynamic shadows, fog, post process, motion blur or bloom
	Capture->ShowFlags.SetDynamicShadows(false);
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetPostProcessing(false);
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetBloom(false);

	MonitorMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_HullCamMonitor")));
}

void AHullCamMonitor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AHullCamMonitor::ApplyArt()
{
	if (MonitorMesh && TTMFlightDeckAssets::LoadMeshIfPresent(MonitorMeshAsset))
	{
		TTMFlightDeckAssets::ApplyMesh(MonitorMesh, MonitorMeshAsset);
		MonitorMesh->SetRelativeScale3D(FVector::OneVector);
	}
}

void AHullCamMonitor::BeginPlay()
{
	if (!PowerOnSound)
	{
		PowerOnSound = TTMEva::LoadEvaSfx(TEXT("SFX_HullCamOn"));
	}
	ApplyArt();
	if (bSnapToConsole)
	{
		TrySnapToConsole();
	}
	Super::BeginPlay();

	// Nothing to show on a dedicated server
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	EnsureScreen();
}

bool AHullCamMonitor::TrySnapToConsole()
{
	using namespace TTMHullCamMonitorLocal;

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
			if (Mesh && Mesh->DoesSocketExist(HullCamMonitorConsoleSocket))
			{
				const FTransform At = Mesh->GetSocketTransform(HullCamMonitorConsoleSocket, RTS_World);
				SetActorLocationAndRotation(At.GetLocation(), At.GetRotation());
				return true;
			}
		}
	}
	return false;
}

void AHullCamMonitor::SnapToConsole()
{
#if WITH_EDITOR
	Modify();
#endif
	ApplyArt();
	if (!TrySnapToConsole())
	{
		UE_LOG(LogShipNav, Warning, TEXT("[HullCam] %s: no AFlightDeckConsole with a HullCamMonitor socket in this level (import with --set F6d)."), *GetName());
	}
}

void AHullCamMonitor::EnsureScreen()
{
	using namespace TTMHullCamMonitorLocal;

	if (!ScreenMID && MonitorMesh && MonitorMesh->GetNumMaterials() > ScreenMaterialSlot && MonitorMesh->GetMaterial(ScreenMaterialSlot))
	{
		ScreenMID = MonitorMesh->CreateDynamicMaterialInstance(ScreenMaterialSlot);
	}
	if (FeedTarget || !Capture)
	{
		return;
	}
	// The screen material's own feed (RT_HullCam is its Feed default), else the asset, else one of our own
	if (ScreenMID)
	{
		FeedTarget = Cast<UTextureRenderTarget2D>(ScreenMID->K2_GetTextureParameterValue(HullCamParamFeed));
	}
	if (!FeedTarget && FPackageName::DoesPackageExist(HullCamFeedPackage))
	{
		FeedTarget = Cast<UTextureRenderTarget2D>(FSoftObjectPath(FString(HullCamFeedPackage) + TEXT(".RT_HullCam")).TryLoad());
	}
	if (!FeedTarget && ScreenMID)
	{
		FeedTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("HullCamFeed"));
		FeedTarget->RenderTargetFormat = RTF_RGBA8;
		FeedTarget->InitAutoFormat(HullCamFeedWidth, HullCamFeedHeight);
		FeedTarget->UpdateResourceImmediate(true);
	}
	if (FeedTarget)
	{
		Capture->TextureTarget = FeedTarget;
		if (ScreenMID)
		{
			ScreenMID->SetTextureParameterValue(HullCamParamFeed, FeedTarget);
		}
	}
}

AHullCamMount* AHullCamMonitor::GetMount(EHullCamChannel Camera)
{
	const int32 Index = static_cast<int32>(Camera);
	if (Index <= 0 || Index >= TTMHullCam::ChannelCount)
	{
		return nullptr;
	}
	if (!Mounts[Index].IsValid())
	{
		Mounts[Index] = AHullCamMount::FindForChannel(this, Camera);
	}
	return Mounts[Index].Get();
}

bool AHullCamMonitor::IsLocalPlayerNear() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC && PC->IsLocalController() ? PC->GetPawn() : nullptr;
	return Pawn && FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()) <= FMath::Square(CockpitRangeCm);
}

EHullCamChannel AHullCamMonitor::PickAutoCamera() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return EHullCamChannel::Door;
	}
	// The crew outside: adrift first, then by line out (most first)
	struct FHullCamTarget
	{
		FVector Where;
		bool bAdrift = false;
		float LineOutCm = 0.0f;
	};
	TArray<FHullCamTarget> Targets;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (!IsValid(*It) || !UEvaSuitComponent::Get(*It) || !TTMEvaPhysicsBridge::IsOutside(*It))
		{
			continue;
		}
		FHullCamTarget& Target = Targets.AddDefaulted_GetRef();
		Target.Where = It->GetActorLocation();
		Target.bAdrift = !TTMEvaPhysicsBridge::IsClipped(*It);
		float Max = 0.0f;
		TTMEvaPhysicsBridge::GetTether(*It, Target.LineOutCm, Max);
	}
	Targets.Sort([](const FHullCamTarget& A, const FHullCamTarget& B)
	{
		return A.bAdrift != B.bAdrift ? A.bAdrift : A.LineOutCm > B.LineOutCm;
	});
	for (const FHullCamTarget& Target : Targets)
	{
		// Of the cameras that see them: the one showing now if it does (no needless switch), else the nearest
		EHullCamChannel Best = EHullCamChannel::Auto;
		double BestDistSq = TNumericLimits<double>::Max();
		for (int32 Index = 1; Index < TTMHullCam::ChannelCount; ++Index)
		{
			const AHullCamMount* Mount = Mounts[Index].Get();
			if (!Mount || !Mount->Sees(Target.Where, SeeRangeCm))
			{
				continue;
			}
			const EHullCamChannel Camera = static_cast<EHullCamChannel>(Index);
			if (Camera == AutoCamera)
			{
				return Camera;
			}
			const double DistSq = FVector::DistSquared(Mount->GetLensTransform().GetLocation(), Target.Where);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Camera;
			}
		}
		if (Best != EHullCamChannel::Auto)
		{
			return Best;
		}
	}
	return EHullCamChannel::Door;
}

void AHullCamMonitor::CaptureFrom(EHullCamChannel Camera)
{
	AHullCamMount* Mount = GetMount(Camera);
	if (!Mount || !Capture || !FeedTarget)
	{
		return;
	}
	const FTransform Lens = Mount->GetLensTransform();
	Capture->SetWorldLocationAndRotation(Lens.GetLocation(), Lens.GetRotation());
	Capture->FOVAngle = Mount->GetFieldOfView();
	Capture->CaptureScene();
}

void AHullCamMonitor::Tick(float DeltaSeconds)
{
	using namespace TTMHullCamMonitorLocal;

	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();

	// Lookups (the art, the selector, the cameras) now and then: the level's actors are all there from the start
	if (Now >= NextLookupTime)
	{
		NextLookupTime = Now + HullCamLookupSeconds;
		EnsureScreen();
		if (!Selector.IsValid())
		{
			Selector = AHullCamSelector::FindInWorld(this);
		}
		for (int32 Index = 1; Index < TTMHullCam::ChannelCount; ++Index)
		{
			GetMount(static_cast<EHullCamChannel>(Index));
		}
	}
	if (Now >= NextStatusTime)
	{
		NextStatusTime = Now + HullCamStatusSeconds;
		int32 Clipped = 0;
		int32 Adrift = 0;
		AEvaAirlock::CountCrewOutside(this, Clipped, Adrift);
		bAnyoneOutside = Clipped + Adrift > 0;
	}

	// On while anyone is outside, or for a while after a knob turn
	const AHullCamSelector* Knob = Selector.Get();
	const EHullCamChannel KnobChannel = Knob ? Knob->GetChannel() : EHullCamChannel::Auto;
	const bool bTurnedLately = Knob && Now - Knob->GetLocalTurnTime() < KnobOnSeconds;
	const bool bWantOn = bAnyoneOutside || bTurnedLately;
	if (bWantOn && !bPowered)
	{
		bForceCapture = true;
		if (PowerOnSound)
		{
			const FVector Where = MonitorMesh && MonitorMesh->DoesSocketExist(HullCamMonitorScreenSocket)
				? MonitorMesh->GetSocketLocation(HullCamMonitorScreenSocket) : GetActorLocation();
			UGameplayStatics::PlaySoundAtLocation(this, PowerOnSound, Where);
		}
	}
	bPowered = bWantOn;
	Power01 = bPowered ? FMath::Min(1.0f, Power01 + DeltaSeconds / FMath::Max(WarmUpSeconds, 0.01f))
		: FMath::Max(0.0f, Power01 - DeltaSeconds / FMath::Max(OffSeconds, 0.01f));

	// AUTO's pick, held a while so the picture doesn't flick between cameras
	if (Now >= NextAutoPickTime)
	{
		NextAutoPickTime = Now + 1.0 / FMath::Max(AutoPickHz, 0.1f);
		const EHullCamChannel Wanted = PickAutoCamera();
		if (Wanted != AutoCamera && Now - AutoSwitchTime >= AutoHoldSeconds)
		{
			AutoCamera = Wanted;
			AutoSwitchTime = Now;
		}
	}
	const EHullCamChannel Camera = KnobChannel == EHullCamChannel::Auto ? AutoCamera : KnobChannel;
	if (Camera != ShownCamera || KnobChannel != ShownKnob)
	{
		ShownCamera = Camera;
		ShownKnob = KnobChannel;
		RollStartTime = Now;
		bForceCapture = true;
	}
	const float Roll = Now - RollStartTime < RollSeconds ? static_cast<float>((Now - RollStartTime) / FMath::Max(RollSeconds, 0.01f)) : 0.0f;

	if (ScreenMID)
	{
		ScreenMID->SetScalarParameterValue(HullCamParamChannel, static_cast<float>(static_cast<int32>(KnobChannel)));
		ScreenMID->SetScalarParameterValue(HullCamParamPowerOn, Power01);
		ScreenMID->SetScalarParameterValue(HullCamParamRoll, Roll);
	}

	// The feed: only on a machine whose player is in the cockpit, only while the screen shows something
	bCapturing = Power01 > 0.0f && IsLocalPlayerNear();
	if (!bCapturing)
	{
		bForceCapture = true;
		CaptureAccum = 0.0f;
		return;
	}
	CaptureAccum += DeltaSeconds;
	const float Period = 1.0f / FMath::Max(CaptureHz, 1.0f);
	if (bForceCapture || CaptureAccum >= Period)
	{
		bForceCapture = false;
		CaptureAccum = FMath::Fmod(CaptureAccum, Period);
		CaptureFrom(ShownCamera);
	}
}

FString AHullCamMonitor::DescribeState() const
{
	const AHullCamSelector* Knob = Selector.Get();
	const EHullCamChannel KnobChannel = Knob ? Knob->GetChannel() : EHullCamChannel::Auto;
	int32 Cameras = 0;
	for (int32 Index = 1; Index < TTMHullCam::ChannelCount; ++Index)
	{
		Cameras += Mounts[Index].IsValid() ? 1 : 0;
	}
	return FString::Printf(TEXT("Hull cam %s > %s | %s%s | %d/4 cameras%s%s"), TTMHullCam::ChannelLabel(KnobChannel), TTMHullCam::ChannelLabel(ShownCamera),
		bPowered ? TEXT("on") : TEXT("off"), bCapturing ? TEXT(", capturing") : TEXT(""), Cameras,
		ScreenMID ? TEXT("") : TEXT(" | no screen material"), Knob ? TEXT("") : TEXT(" | no selector"));
}

AHullCamMonitor* AHullCamMonitor::FindInWorld(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AHullCamMonitor> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}
