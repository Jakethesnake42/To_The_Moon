// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/HullCamMount.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/ShipNavTypes.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMHullCamMountLocal
{
	const TCHAR* const HullCamCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FName HullCamLensSocket(TEXT("Lens"));
	const FName HullCamBoomCamSocket(TEXT("CamMount"));
	const FName HullCamBoomHullSocket(TEXT("HullCamBoom"));
	const FName HullCamTailSocket(TEXT("HullCam_Tail"));
	const FName HullCamPortSocket(TEXT("HullCam_Port"));
	const FName HullCamStbdSocket(TEXT("HullCam_Stbd"));
	/** F7a: on SM_ShipExt_NoseCone, under the cone (+X straight ahead). */
	const FName HullCamNoseSocket(TEXT("HullCam_Nose"));

	/** The brief's fields of view (degrees): 1 DOOR 80, the rest 70. */
	constexpr float HullCamDoorFov = 80.0f;
	constexpr float HullCamOtherFov = 70.0f;
	/** F7: the DOCK camera's narrower lens (Docking_Brief section 3). */
	constexpr float HullCamDockFov = 40.0f;

	/** The feed's aspect (FeedWidth x FeedHeight, 4:3): the vertical view from the horizontal one. */
	constexpr float HullCamAspect = static_cast<float>(TTMHullCam::FeedWidth) / static_cast<float>(TTMHullCam::FeedHeight);

	/** Dynamic shadows in the feed (local, cosmetic; read before every capture so it can be measured live). */
	TAutoConsoleVariable<int32> CVarHullCamShadows(
		TEXT("ttm.HullCam.Shadows"), 1,
		TEXT("Hull-O-Vision feed: 1 = dynamic shadows in the capture (default), 0 = off (the old cheap feed)."),
		ECVF_Default);
}

const TCHAR* TTMHullCam::ChannelLabel(EHullCamChannel Channel)
{
	switch (Channel)
	{
	case EHullCamChannel::Door:	return TEXT("1 DOOR");
	case EHullCamChannel::Tail:	return TEXT("2 TAIL");
	case EHullCamChannel::Port:	return TEXT("3 PORT");
	case EHullCamChannel::Stbd:	return TEXT("4 STBD");
	case EHullCamChannel::Nose:	return TEXT("5 NOSE");
	case EHullCamChannel::Dock:	return TEXT("DOCK");
	default:					return TEXT("AUTO");
	}
}

void TTMHullCam::PrepareFeedCapture(USceneCaptureComponent2D* Capture)
{
	if (Capture)
	{
		Capture->ShowFlags.SetDynamicShadows(TTMHullCamMountLocal::CVarHullCamShadows.GetValueOnGameThread() != 0);
	}
}

void TTMHullCam::SetUpFeedCapture(USceneCaptureComponent2D* Capture, float ExposureBias, float HighlightContrast)
{
	if (!Capture)
	{
		return;
	}
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = false;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->FOVAngle = 70.0f;
	Capture->MaxViewDistanceOverride = 1000000.0f;
	// Cost rule: no fog, motion blur or bloom. Dynamic shadows are on since the clear 512 x 384 feed (20 Dec 2026: a walker's
	// shadow on the hull reads; the capture only runs while someone is outside and a viewer is near a monitor, at most
	// two captures); ttm.HullCam.Shadows 0 turns them off. Post processing stays on for one thing only, a fixed exposure
	// and the tone curve (without it the sunlit hull clipped to flat white); the rest of it is off. Any-thread read: this
	// runs in actor constructors (AHullCamMonitor, ADockingStation), which a packaged build calls on the async loading
	// thread (GetValueOnGameThread ensures there); PrepareFeedCapture sets the flag again on the game thread per capture
	Capture->ShowFlags.SetDynamicShadows(TTMHullCamMountLocal::CVarHullCamShadows.GetValueOnAnyThread() != 0);
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetBloom(false);
	Capture->ShowFlags.SetLensFlares(false);
	Capture->ShowFlags.SetVignette(false);
	Capture->ShowFlags.SetGrain(false);
	Capture->ShowFlags.SetDepthOfField(false);
	Capture->ShowFlags.SetEyeAdaptation(true);
	Capture->PostProcessBlendWeight = 1.0f;
	FPostProcessSettings& Post = Capture->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	// Keep the highlights' shading (the cream hull in full sun) rather than lifting the shadows
	Post.bOverride_LocalExposureHighlightContrastScale = true;
	ApplyFeedExposure(Capture, ExposureBias, HighlightContrast);
}

void TTMHullCam::ApplyFeedExposure(USceneCaptureComponent2D* Capture, float ExposureBias, float HighlightContrast)
{
	if (Capture)
	{
		Capture->PostProcessSettings.AutoExposureBias = ExposureBias;
		Capture->PostProcessSettings.LocalExposureHighlightContrastScale = HighlightContrast;
	}
}

UTextureRenderTarget2D* TTMHullCam::MakeFeedTarget(UObject* Outer, FName Name)
{
	if (!Outer)
	{
		return nullptr;
	}
	UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(Outer, Name);
	Target->RenderTargetFormat = RTF_RGBA8;
	Target->InitAutoFormat(FeedWidth, FeedHeight);
	Target->UpdateResourceImmediate(true);
	return Target;
}

AHullCamMount::AHullCamMount()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	BoomMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoomMesh"));
	BoomMesh->SetupAttachment(Root);
	BoomMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoomMesh->SetCanEverAffectNavigation(false);

	// Placeholder until SM_ShipExt_HullCam is imported: a 15 cm box
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> HullCamCube(TTMHullCamMountLocal::HullCamCubePath);
	CameraMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CameraMesh"));
	CameraMesh->SetupAttachment(Root);
	CameraMesh->SetStaticMesh(HullCamCube.Get());
	CameraMesh->SetRelativeScale3D(FVector(0.15f));
	CameraMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CameraMesh->SetCanEverAffectNavigation(false);

	CameraMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ShipExt_HullCam")));
	BoomMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ShipExt_HullCamBoom")));
	DockCameraMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ShipExt_DockCam")));
	NoseCameraMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_ShipExt_NoseCam")));
}

void AHullCamMount::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AHullCamMount::BeginPlay()
{
	ApplyArt();
	Super::BeginPlay();
	// DOCK has no hull socket: it stays where editor-operator placed it
	if (bSnapToHull && Channel != EHullCamChannel::Dock && !TrySnapToHull())
	{
		UE_LOG(LogShipNav, Log, TEXT("[HullCam] %s (%s): no %s socket on the hull yet; the camera stays where it was placed."),
			*GetName(), TTMHullCam::ChannelLabel(Channel), *GetHullSocket().ToString());
	}
}

void AHullCamMount::ApplyArt()
{
	using namespace TTMHullCamMountLocal;

	const bool bBoom = Channel == EHullCamChannel::Door;
	UStaticMesh* Boom = bBoom ? TTMFlightDeckAssets::LoadMeshIfPresent(BoomMeshAsset) : nullptr;
	if (BoomMesh)
	{
		BoomMesh->SetStaticMesh(Boom);
		BoomMesh->SetVisibility(Boom != nullptr);
	}
	if (!CameraMesh)
	{
		return;
	}
	UStaticMesh* Camera = TTMFlightDeckAssets::LoadMeshIfPresent(Channel == EHullCamChannel::Dock ? DockCameraMeshAsset : CameraMeshAsset);
	if (Channel == EHullCamChannel::Nose)
	{
		// F7a: the NOSE pod, else the F6d camera
		if (UStaticMesh* NosePod = TTMFlightDeckAssets::LoadMeshIfPresent(NoseCameraMeshAsset))
		{
			Camera = NosePod;
		}
	}
	if (Camera)
	{
		CameraMesh->SetStaticMesh(Camera);
		CameraMesh->SetRelativeScale3D(FVector::OneVector);
	}
	// The camera on the boom's end (1 DOOR), else on the actor; the aim offset on top
	if (Boom && BoomMesh->DoesSocketExist(HullCamBoomCamSocket))
	{
		CameraMesh->AttachToComponent(BoomMesh, FAttachmentTransformRules::KeepRelativeTransform, HullCamBoomCamSocket);
	}
	else
	{
		CameraMesh->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
	}
	CameraMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, AimOffset);
}

FName AHullCamMount::GetHullSocket() const
{
	using namespace TTMHullCamMountLocal;

	switch (Channel)
	{
	case EHullCamChannel::Tail:	return HullCamTailSocket;
	case EHullCamChannel::Port:	return HullCamPortSocket;
	case EHullCamChannel::Stbd:	return HullCamStbdSocket;
	case EHullCamChannel::Nose:	return HullCamNoseSocket;
	case EHullCamChannel::Dock:	return NAME_None;
	default:					return HullCamBoomHullSocket;
	}
}

bool AHullCamMount::TrySnapToHull()
{
	UWorld* World = GetWorld();
	const FName Socket = GetHullSocket();
	if (!World || Socket.IsNone())
	{
		return false;
	}
	// The nearest static mesh with the socket (the fin, or the wing on this side)
	const FVector Here = GetActorLocation();
	const UStaticMeshComponent* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (*It == this)
		{
			continue;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh->GetStaticMesh() && Mesh->DoesSocketExist(Socket))
			{
				const double DistSq = FVector::DistSquared(Here, Mesh->GetSocketLocation(Socket));
				if (DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					Best = Mesh;
				}
			}
		}
	}
	if (!Best)
	{
		return false;
	}
	const FTransform At = Best->GetSocketTransform(Socket, RTS_World);
	SetActorLocationAndRotation(At.GetLocation(), At.GetRotation());
	return true;
}

void AHullCamMount::SnapToHull()
{
#if WITH_EDITOR
	Modify();
#endif
	ApplyArt();
	if (!TrySnapToHull())
	{
		UE_LOG(LogShipNav, Warning, TEXT("[HullCam] %s: no static mesh in this level has the %s socket (import the ship art with --set F6d)."),
			*GetName(), *GetHullSocket().ToString());
	}
}

FTransform AHullCamMount::GetLensTransform() const
{
	if (CameraMesh && CameraMesh->GetStaticMesh() && CameraMesh->DoesSocketExist(TTMHullCamMountLocal::HullCamLensSocket))
	{
		FTransform Lens = CameraMesh->GetSocketTransform(TTMHullCamMountLocal::HullCamLensSocket, RTS_World);
		Lens.SetScale3D(FVector::OneVector);
		return Lens;
	}
	// No art: the placeholder box's front face, along its +X
	const FTransform Box = CameraMesh ? CameraMesh->GetComponentTransform() : GetActorTransform();
	return FTransform(Box.GetRotation(), Box.GetLocation() + Box.GetRotation().GetForwardVector() * 10.0f);
}

float AHullCamMount::GetFieldOfView() const
{
	if (FieldOfViewDeg > 1.0f)
	{
		return FieldOfViewDeg;
	}
	if (Channel == EHullCamChannel::Dock)
	{
		return TTMHullCamMountLocal::HullCamDockFov;
	}
	return Channel == EHullCamChannel::Door ? TTMHullCamMountLocal::HullCamDoorFov : TTMHullCamMountLocal::HullCamOtherFov;
}

bool AHullCamMount::Sees(const FVector& Point, float MaxRangeCm) const
{
	const FTransform Lens = GetLensTransform();
	const FVector Local = Lens.InverseTransformPositionNoScale(Point);
	if (Local.X <= 1.0f || Local.SizeSquared() > FMath::Square(MaxRangeCm))
	{
		return false;
	}
	const float TanHalfH = FMath::Tan(FMath::DegreesToRadians(GetFieldOfView() * 0.5f));
	const float TanHalfV = TanHalfH / TTMHullCamMountLocal::HullCamAspect;
	return FMath::Abs(Local.Y) <= Local.X * TanHalfH && FMath::Abs(Local.Z) <= Local.X * TanHalfV;
}

AHullCamMount* AHullCamMount::FindForChannel(const UObject* WorldContextObject, EHullCamChannel Channel)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || Channel == EHullCamChannel::Auto)
	{
		return nullptr;
	}
	for (TActorIterator<AHullCamMount> It(World); It; ++It)
	{
		if (It->GetChannel() == Channel)
		{
			return *It;
		}
	}
	return nullptr;
}
