// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/HullCamMonitor.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/FlightDeckConsole.h"
#include "Flight/HullCamSelector.h"
#include "Flight/ShipNavTypes.h"
#include "Docking/DockingControlComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/ShipNavComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/ShapeComponent.h"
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

	/** A sight trace blocked this close to the walker's chest or head counts as clear: their own kit (a held plate or
	 *  tool, the rail under their hand) is not hull between them and the camera (cm). */
	constexpr float HullCamSightToleranceCm = 35.0f;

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

	// The Hull-O-Vision set-up (shared with the F7 docking station's monitor: TTMHullCam::SetUpFeedCapture)
	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	TTMHullCam::SetUpFeedCapture(Capture, FeedExposureBias, FeedHighlightContrast);

	MonitorMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_HullCamMonitor")));
}

void AHullCamMonitor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	ApplyFeedExposure();
}

void AHullCamMonitor::ApplyFeedExposure()
{
	TTMHullCam::ApplyFeedExposure(Capture, FeedExposureBias, FeedHighlightContrast);
}

void AHullCamMonitor::SetFeedExposureBias(float Bias)
{
	FeedExposureBias = Bias;
	ApplyFeedExposure();
	bForceCapture = true;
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
	ApplyFeedExposure();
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
		FeedTarget = TTMHullCam::MakeFeedTarget(this, TEXT("HullCamFeed"));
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
	if (Index <= 0 || Index >= TTMHullCam::MountCount)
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

bool AHullCamMonitor::HasClearLine(const FTransform& Lens, const ACharacter* Character, const FCollisionQueryParams& BaseParams) const
{
	UWorld* World = GetWorld();
	if (!World || !Character)
	{
		return false;
	}
	const FVector Start = Lens.GetLocation();
	const float HalfHeight = Character->GetSimpleCollisionHalfHeight();
	const FVector Points[2] = {
		Character->GetActorLocation() + FVector(0.0f, 0.0f, HalfHeight * 0.3f),		// chest
		Character->GetActorLocation() + Character->GetActorUpVector() * HalfHeight * 0.8f	// head
	};
	for (const FVector& End : Points)
	{
		FCollisionQueryParams Params = BaseParams;
		bool bBlocked = false;
		// Use boxes, trigger shapes and the like block Visibility too: step past them (a few at most), stop at real geometry
		for (int32 Step = 0; Step < 4; ++Step)
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
			{
				bBlocked = false;
				break;
			}
			bBlocked = Hit.Distance < FVector::Dist(Start, End) - TTMHullCamMonitorLocal::HullCamSightToleranceCm;
			if (!bBlocked)
			{
				break;
			}
			const UPrimitiveComponent* HitComponent = Hit.GetComponent();
			const bool bShapeOnly = HitComponent && HitComponent->IsA<UShapeComponent>()
				&& HitComponent->GetCollisionEnabled() == ECollisionEnabled::QueryOnly;
			if (!bShapeOnly)
			{
				break;
			}
			Params.AddIgnoredComponent(HitComponent);
		}
		if (!bBlocked)
		{
			return true;
		}
	}
	return false;
}

EHullCamChannel AHullCamMonitor::PickAutoCamera() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return EHullCamChannel::Door;
	}
	// F7: during the back-in AUTO shows the DOCK camera (the pilot watches the docker's view and shouts)
	if (UDockingControlComponent::IsBackInShowing(this) && Mounts[static_cast<int32>(EHullCamChannel::Dock)].IsValid())
	{
		return EHullCamChannel::Dock;
	}
	// The crew outside: adrift first, then by line out (most first). Every pawn (and so its tether cable) is ignored by
	// the sight traces
	struct FHullCamTarget
	{
		const ACharacter* Character = nullptr;
		bool bAdrift = false;
		float LineOutCm = 0.0f;
	};
	TArray<FHullCamTarget> Targets;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HullCamSight), false);
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		TraceParams.AddIgnoredActor(*It);
		// Stage 11: anyone outside, passengers too (their replicated outside state; crew also by the EVA movement)
		const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(*It);
		const bool bCrew = UEvaSuitComponent::Get(*It) != nullptr;
		if (!(Outside && Outside->IsOutside()) && !(bCrew && TTMEvaPhysicsBridge::IsOutside(*It)))
		{
			continue;
		}
		FHullCamTarget& Target = Targets.AddDefaulted_GetRef();
		Target.Character = *It;
		Target.bAdrift = Outside ? Outside->IsAdrift() : !TTMEvaPhysicsBridge::IsClipped(*It);
		float Max = 0.0f;
		TTMEvaPhysicsBridge::GetTether(*It, Target.LineOutCm, Max);
	}
	// F7a: with the glass blind in Flight and nobody to show, the NOSE camera (fly by TV)
	const EHullCamChannel Fallback = bGlassBlind && Mounts[static_cast<int32>(EHullCamChannel::Nose)].IsValid()
		? EHullCamChannel::Nose : EHullCamChannel::Door;
	if (Targets.Num() == 0)
	{
		return Fallback;
	}
	// Every mount, DOCK included, is ignored by the line-of-sight trace
	for (int32 Index = 1; Index < TTMHullCam::MountCount; ++Index)
	{
		if (const AHullCamMount* Mount = Mounts[Index].Get())
		{
			TraceParams.AddIgnoredActor(Mount);
		}
	}
	Targets.Sort([](const FHullCamTarget& A, const FHullCamTarget& B)
	{
		return A.bAdrift != B.bAdrift ? A.bAdrift : A.LineOutCm > B.LineOutCm;
	});

	// First pass: only cameras with a clear line to the target. Second (nobody in clear sight anywhere): the view cone alone
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const bool bNeedClearLine = Pass == 0;
		for (const FHullCamTarget& Target : Targets)
		{
			const FVector Where = Target.Character->GetActorLocation();
			// Of the cameras that see them: the one showing now if it does (no needless switch), else the nearest
			EHullCamChannel Best = EHullCamChannel::Auto;
			double BestDistSq = TNumericLimits<double>::Max();
			for (int32 Index = 1; Index < TTMHullCam::ChannelCount; ++Index)
			{
				const AHullCamMount* Mount = Mounts[Index].Get();
				if (!Mount || !Mount->Sees(Where, SeeRangeCm))
				{
					continue;
				}
				const FTransform Lens = Mount->GetLensTransform();
				if (bNeedClearLine && !HasClearLine(Lens, Target.Character, TraceParams))
				{
					continue;
				}
				const EHullCamChannel Camera = static_cast<EHullCamChannel>(Index);
				if (Camera == AutoCamera)
				{
					return Camera;
				}
				const double DistSq = FVector::DistSquared(Lens.GetLocation(), Where);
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
	}
	return Fallback;
}

bool AHullCamMonitor::IsPilotGlassBlindInFlight(const UObject* WorldContextObject)
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(WorldContextObject);
	if (!Nav || !Damage || Nav->GetNavMode() != EShipNavMode::Flight)
	{
		return false;
	}
	// Junk only (it all lands on the pilot's panes). The taped Holed windshield is the copilot's pane: the pilot still
	// sees out (main session's call, 18 Dec 2026)
	return Damage->GetZoneState(EShipDamageZone::Nose).JunkMask != 0;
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
		for (int32 Index = 1; Index < TTMHullCam::MountCount; ++Index)
		{
			GetMount(static_cast<EHullCamChannel>(Index));
		}
	}
	if (Now >= NextStatusTime)
	{
		NextStatusTime = Now + HullCamStatusSeconds;
		// Stage 11: anyone outside (crew and passengers)
		int32 Total = 0;
		int32 Passengers = 0;
		int32 Adrift = 0;
		AEvaAirlock::CountPeopleOutside(this, Total, Passengers, Adrift);
		bAnyoneOutside = Total > 0;
		bGlassBlind = IsPilotGlassBlindInFlight(this);
	}

	// On while anyone is outside, or for a while after a knob turn
	const AHullCamSelector* Knob = Selector.Get();
	const EHullCamChannel KnobChannel = Knob ? Knob->GetChannel() : EHullCamChannel::Auto;
	const bool bTurnedLately = Knob && Now - Knob->GetLocalTurnTime() < KnobOnSeconds;
	// F7: on through the back-in too (its AUTO channel shows DOCK); F7a: and while the glass is blind in Flight (NOSE)
	const bool bWantOn = bAnyoneOutside || bTurnedLately || bGlassBlind || UDockingControlComponent::IsBackInShowing(this);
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
	for (int32 Index = 1; Index < TTMHullCam::MountCount; ++Index)
	{
		Cameras += Mounts[Index].IsValid() ? 1 : 0;
	}
	return FString::Printf(TEXT("Hull cam %s > %s | %s%s%s | %d/%d cameras (NOSE %s, DOCK %s) | exposure %.1f EV%s%s"), TTMHullCam::ChannelLabel(KnobChannel), TTMHullCam::ChannelLabel(ShownCamera),
		bPowered ? TEXT("on") : TEXT("off"), bCapturing ? TEXT(", capturing") : TEXT(""), bGlassBlind ? TEXT(", glass blind") : TEXT(""),
		Cameras, TTMHullCam::MountCount - 1,
		Mounts[static_cast<int32>(EHullCamChannel::Nose)].IsValid() ? TEXT("found") : TEXT("missing"),
		Mounts[static_cast<int32>(EHullCamChannel::Dock)].IsValid() ? TEXT("found") : TEXT("missing"), FeedExposureBias,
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
