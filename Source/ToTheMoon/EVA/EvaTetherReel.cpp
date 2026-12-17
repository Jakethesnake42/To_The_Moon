// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaTetherReel.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaSuitLocker.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "EvaTetherReel"

namespace TTMEvaReelLocal
{
	/** How far a view ray reaches when picking the crank or the lever (cm). */
	constexpr float TTMEvaReelPickRangeCm = 400.0f;

	/** Look: the drum turns this fast while cranking (deg/s); the lever's two angles (deg). */
	constexpr float TTMEvaReelDrumSpinDegS = 240.0f;
	constexpr float TTMEvaReelLeverOnDeg = -40.0f;
	constexpr float TTMEvaReelLeverOffDeg = 40.0f;
	constexpr float TTMEvaReelLeverSpeedDegS = 400.0f;

	/** Art look (Docs/Art/EVA_Brief.md section 6): the drum turns once per 107 cm of line (2 pi x 17), the crank once per
	 *  0.7 s while cranked, the lever throws its 80 deg in 0.15 s, the needle reads -135 + 270 x line left (UE yaw). */
	constexpr float TTMEvaReelArtLinePerTurnCm = 107.0f;
	constexpr float TTMEvaReelArtCrankDegS = 360.0f / 0.7f;
	constexpr float TTMEvaReelArtLeverSpeedDegS = 80.0f / 0.15f;
	constexpr float TTMEvaReelArtNeedleMinYawDeg = -135.0f;
	constexpr float TTMEvaReelArtNeedleSpanDeg = 270.0f;
	/** The drum and needle follow the line out with this smoothing (1/s): a client's line out moves with the pawn. */
	constexpr float TTMEvaReelArtLineInterpSpeed = 10.0f;

	/** Art use boxes: round the crank's whole circle (arm 22 + knob), and along the lever from its pivot to its grip. */
	constexpr float TTMEvaReelArtCrankZoneOutCm = 6.0f;
	const FVector TTMEvaReelArtCrankZoneExtent(8.0f, 27.0f, 27.0f);
	const FVector TTMEvaReelArtLeverZoneExtent(9.0f, 11.0f, 12.0f);
	const FVector TTMEvaRingArtZoneExtent(8.0f, 10.0f, 12.0f);

	const FName TTMEvaReelSocketCrank(TEXT("Crank"));
	const FName TTMEvaReelSocketLever(TEXT("Lever"));
	const FName TTMEvaReelSocketNeedle(TEXT("Needle"));
	const FName TTMEvaReelSocketNumber(TEXT("Number"));
	const FName TTMEvaReelSocketUseCrank(TEXT("UsePoint_Crank"));
	const FName TTMEvaReelSocketUseLever(TEXT("UsePoint_Lever"));
	const FName TTMEvaRingSocketRing(TEXT("Ring"));
	const FName TTMEvaRingSocketUse(TEXT("UsePoint"));

	/** A socket's transform relative to the actor root (the component sits on the root). */
	FTransform TTMEvaReelSocketOnRoot(const UStaticMeshComponent* Component, FName Socket)
	{
		return Component->GetSocketTransform(Socket, RTS_Component) * Component->GetRelativeTransform();
	}

	/** The line-out rate is smoothed with this speed (1/s) before it drives the payout loop. */
	constexpr float TTMEvaReelPayoutRateInterpSpeed = 6.0f;
	/** Payout loop volume at the start speed (it rises to 1 at the full speed). */
	constexpr float TTMEvaReelPayoutMinVolume = 0.3f;
	/** A line-out change faster than this (cm/s) is a jump (clip, unclip, teleport), not the line paying out. */
	constexpr float TTMEvaReelPayoutJumpCmS = 1500.0f;

	/** A kept looping sound on Parent: spawned once, Play()ed while bOn, Stop()ped otherwise. */
	void TTMEvaReelUpdateLoop(TObjectPtr<UAudioComponent>& Slot, bool bOn, const TCHAR* SoundName, USceneComponent* Parent)
	{
		if (!bOn)
		{
			if (Slot && Slot->IsPlaying())
			{
				Slot->Stop();
			}
			return;
		}
		if (Slot && Slot->IsPlaying())
		{
			return;
		}
		if (!Slot && Parent)
		{
			if (USoundBase* Sound = TTMEva::LoadEvaSfx(SoundName))
			{
				Slot = UGameplayStatics::SpawnSoundAttached(Sound, Parent, NAME_None, FVector::ZeroVector, EAttachLocation::SnapToTarget,
					/*bStopWhenAttachedToDestroyed*/ true, 1.0f, 1.0f, 0.0f, nullptr, nullptr, /*bAutoDestroy*/ false);
			}
			return;
		}
		if (Slot)
		{
			Slot->Play();
		}
	}

	/** An art-only part: no collision, hidden until the art is applied. */
	void TTMEvaReelSetupArtPart(UStaticMeshComponent* Part)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetVisibility(false);
	}

	void TTMEvaReelSetupZone(UBoxComponent* Zone)
	{
		Zone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Zone->SetCollisionResponseToAllChannels(ECR_Ignore);
		Zone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Zone->SetGenerateOverlapEvents(false);
		Zone->SetCanEverAffectNavigation(false);
	}

	ACharacter* TTMEvaReelUserCharacter(const APlayerController* User)
	{
		return User ? Cast<ACharacter>(User->GetPawn()) : nullptr;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// AEvaTetherReel

AEvaTetherReel::AEvaTetherReel()
{
	using namespace TTMEvaReelLocal;
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(10.0f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Placeholder look (pivot = the wall, +X out of the wall): a drum 50 cm across, the crank on its face, the lever beside
	Drum = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Drum"));
	Drum->SetupAttachment(Root);
	Drum->SetRelativeLocation(FVector(20.0f, 0.0f, 120.0f));
	Drum->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Drum->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.3f));
	Drum->SetCollisionProfileName(TEXT("BlockAll"));

	CrankMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrankMesh"));
	CrankMesh->SetupAttachment(Root);
	CrankMesh->SetRelativeLocation(FVector(40.0f, 15.0f, 120.0f));
	CrankMesh->SetRelativeScale3D(FVector(0.06f, 0.06f, 0.3f));
	CrankMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CrankZone = CreateDefaultSubobject<UBoxComponent>(TEXT("CrankZone"));
	CrankZone->SetupAttachment(Root);
	CrankZone->SetRelativeLocation(FVector(40.0f, 0.0f, 120.0f));
	CrankZone->SetBoxExtent(FVector(20.0f, 30.0f, 30.0f));
	TTMEvaReelSetupZone(CrankZone);

	LeverMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeverMesh"));
	LeverMesh->SetupAttachment(Root);
	LeverMesh->SetRelativeLocation(FVector(15.0f, 55.0f, 120.0f));
	LeverMesh->SetRelativeScale3D(FVector(0.05f, 0.05f, 0.35f));
	LeverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LeverZone = CreateDefaultSubobject<UBoxComponent>(TEXT("LeverZone"));
	LeverZone->SetupAttachment(Root);
	LeverZone->SetRelativeLocation(FVector(20.0f, 55.0f, 120.0f));
	LeverZone->SetBoxExtent(FVector(15.0f, 12.0f, 25.0f));
	TTMEvaReelSetupZone(LeverZone);

	DRing = CreateDefaultSubobject<USceneComponent>(TEXT("DRing"));
	DRing->SetupAttachment(Root);
	DRing->SetRelativeLocation(FVector(30.0f, 0.0f, 100.0f));

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(25.0f, 0.0f, 170.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(9.0f);
	Label->SetText(LOCTEXT("ReelLabel", "TETHER REEL"));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (CylinderMesh.Succeeded())
	{
		Drum->SetStaticMesh(CylinderMesh.Object);
		CrankMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (CubeMesh.Succeeded())
	{
		LeverMesh->SetStaticMesh(CubeMesh.Object);
	}

	// Art parts (filled in by ApplyArt once the meshes are imported)
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);

	NeedleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NeedleMesh"));
	NeedleMesh->SetupAttachment(Root);
	TTMEvaReelSetupArtPart(NeedleMesh);

	NumberPlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NumberPlate"));
	NumberPlate->SetupAttachment(Root);
	TTMEvaReelSetupArtPart(NumberPlate);

	BodyForeMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Body")));
	BodyAftMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Body_Aft")));
	DrumMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Drum")));
	CrankMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Crank")));
	LeverMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Lever")));
	NeedleMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Needle")));
	Number1MeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Number_1")));
	Number2MeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Number_2")));
}

void AEvaTetherReel::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SnapToMount();
	ApplyArt();
}

void AEvaTetherReel::SnapToMount()
{
	// Only with the reel art too: the placeholder's pivot is the wall, not the mount face
	if (!MountLocker || !TTMFlightDeckAssets::LoadMeshIfPresent(GetReelNumber() == 2 ? BodyForeMeshAsset : BodyAftMeshAsset))
	{
		return;
	}
	FTransform Mount;
	if (MountLocker->GetArtSocketTransform(GetReelNumber() == 2 ? FName(TEXT("Reel_Fore")) : FName(TEXT("Reel_Aft")), Mount))
	{
		Mount.SetScale3D(GetActorScale3D());
		if (!GetActorTransform().Equals(Mount, 0.01))
		{
			SetActorTransform(Mount);
		}
	}
}

void AEvaTetherReel::ApplyArt()
{
	using namespace TTMEvaReelLocal;
	UStaticMesh* BodyArt = TTMFlightDeckAssets::LoadMeshIfPresent(GetReelNumber() == 2 ? BodyForeMeshAsset : BodyAftMeshAsset);
	bArtLook = BodyArt != nullptr && Body && Drum && CrankMesh && LeverMesh && NeedleMesh && NumberPlate;
	if (!bArtLook)
	{
		return;
	}

	// The body is the actor's pivot; every part hangs off its sockets
	Body->SetStaticMesh(BodyArt);
	Body->SetRelativeTransform(FTransform::Identity);
	CrankSocket = TTMEvaReelSocketOnRoot(Body, TTMEvaReelSocketCrank);
	LeverSocket = TTMEvaReelSocketOnRoot(Body, TTMEvaReelSocketLever);
	NeedleSocket = TTMEvaReelSocketOnRoot(Body, TTMEvaReelSocketNeedle);

	// Each part shows its art, or nothing (never a stretched placeholder next to the real body)
	auto PlacePart = [](UStaticMeshComponent* Part, const TSoftObjectPtr<UStaticMesh>& Asset, const FTransform& At)
	{
		UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(Asset);
		if (Mesh)
		{
			Part->SetStaticMesh(Mesh);
		}
		Part->SetRelativeTransform(At);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetVisibility(Mesh != nullptr);
	};
	PlacePart(Drum, DrumMeshAsset, FTransform::Identity);
	PlacePart(CrankMesh, CrankMeshAsset, CrankSocket);
	PlacePart(LeverMesh, LeverMeshAsset, LeverSocket);
	PlacePart(NeedleMesh, NeedleMeshAsset, NeedleSocket);
	PlacePart(NumberPlate, GetReelNumber() == 2 ? Number2MeshAsset : Number1MeshAsset, TTMEvaReelSocketOnRoot(Body, TTMEvaReelSocketNumber));

	// The use boxes move onto the art's use points
	if (CrankZone)
	{
		CrankZone->SetRelativeLocation(CrankSocket.GetLocation() + CrankSocket.GetRotation().GetForwardVector() * TTMEvaReelArtCrankZoneOutCm);
		CrankZone->SetRelativeRotation(CrankSocket.GetRotation());
		CrankZone->SetBoxExtent(TTMEvaReelArtCrankZoneExtent);
	}
	if (LeverZone)
	{
		const FVector LeverGrip = TTMEvaReelSocketOnRoot(Body, TTMEvaReelSocketUseLever).GetLocation();
		LeverZone->SetRelativeLocation((LeverSocket.GetLocation() + LeverGrip) * 0.5f);
		LeverZone->SetRelativeRotation(FRotator::ZeroRotator);
		LeverZone->SetBoxExtent(TTMEvaReelArtLeverZoneExtent);
	}
	if (Label)
	{
		// The dial, the lever and the number plate carry what the label said; the HUD and the use prompt do the rest
		Label->SetVisibility(false);
	}
	LeverAngleDeg = bLocked ? TTMEvaReelLeverOnDeg : TTMEvaReelLeverOffDeg;
	ApplyLook(0.0f);
}

void AEvaTetherReel::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvaTetherReel, bLocked);
	DOREPLIFETIME(AEvaTetherReel, CrankCount);
	DOREPLIFETIME(AEvaTetherReel, ClippedCharacter);
}

void AEvaTetherReel::BeginPlay()
{
	Super::BeginPlay();
	SnapToMount();
	ApplyArt();
	// Placing either link is enough: the other end is filled in here
	// (No ClipPoint on either side: the line runs from the reel's own DRing marker.)
	if (ClipPoint)
	{
		ClipPoint->LinkReelIfUnset(this);
	}
}

void AEvaTetherReel::LinkClipPointIfUnset(AEvaTetherClipPoint* InClipPoint)
{
	if (!ClipPoint && InClipPoint)
	{
		ClipPoint = InClipPoint;
	}
}

void AEvaTetherReel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Crankers.Reset();
	for (TObjectPtr<UAudioComponent>* Slot : { &RatchetAudio, &PayoutAudio })
	{
		if (*Slot)
		{
			(*Slot)->Stop();
			(*Slot)->DestroyComponent();
			*Slot = nullptr;
		}
	}
	Super::EndPlay(EndPlayReason);
}

FVector AEvaTetherReel::GetDRingLocation() const
{
	if (ClipPoint)
	{
		return ClipPoint->GetActorLocation();
	}
	return DRing ? DRing->GetComponentLocation() : GetActorLocation();
}

FTransform AEvaTetherReel::GetCableStartTransform() const
{
	if (ClipPoint)
	{
		return ClipPoint->GetRingTransform();
	}
	// No D-ring actor: the marker, the hook hanging straight down
	return FTransform(FRotator(-90.0f, 0.0f, 0.0f), GetDRingLocation());
}

ETTMEvaReelPart AEvaTetherReel::PickPart(const FVector& ViewStart, const FVector& ViewDir) const
{
	using namespace TTMEvaReelLocal;
	const FVector End = ViewStart + ViewDir.GetSafeNormal() * TTMEvaReelPickRangeCm;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvaReelPick), false);
	ETTMEvaReelPart Best = ETTMEvaReelPart::None;
	float BestTime = TNumericLimits<float>::Max();
	const TPair<UBoxComponent*, ETTMEvaReelPart> Parts[] = { { CrankZone, ETTMEvaReelPart::Crank }, { LeverZone, ETTMEvaReelPart::LockLever } };
	for (const TPair<UBoxComponent*, ETTMEvaReelPart>& Part : Parts)
	{
		FHitResult Hit;
		if (Part.Key && Part.Key->LineTraceComponent(Hit, ViewStart, End, Params) && Hit.Time < BestTime)
		{
			BestTime = Hit.Time;
			Best = Part.Value;
		}
	}
	if (Best == ETTMEvaReelPart::None && CrankZone && LeverZone)
	{
		// Looking at the reel but at neither box exactly (the drum): the closer one to the view ray
		const FVector CrankAt = CrankZone->GetComponentLocation();
		const FVector LeverAt = LeverZone->GetComponentLocation();
		const float CrankDist = FMath::PointDistToLine(CrankAt, ViewDir, ViewStart);
		const float LeverDist = FMath::PointDistToLine(LeverAt, ViewDir, ViewStart);
		Best = CrankDist <= LeverDist ? ETTMEvaReelPart::Crank : ETTMEvaReelPart::LockLever;
	}
	return Best;
}

ETTMEvaReelPart AEvaTetherReel::PickPartFor(const APlayerController* User) const
{
	if (!User)
	{
		return ETTMEvaReelPart::None;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	User->GetPlayerViewPoint(ViewLocation, ViewRotation);
	return PickPart(ViewLocation, ViewRotation.Vector());
}

void AEvaTetherReel::SetLocked(bool bInLocked)
{
	if (!HasAuthority() || bLocked == bInLocked)
	{
		return;
	}
	bLocked = bInLocked;
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: LOCK %s."), *GetName(), bLocked ? TEXT("on") : TEXT("off"));
	ForceNetUpdate();
}

void AEvaTetherReel::ServerSetClippedCharacter(ACharacter* Character)
{
	if (HasAuthority() && ClippedCharacter != Character)
	{
		ClippedCharacter = Character;
		ForceNetUpdate();
	}
}

FText AEvaTetherReel::GetUsePrompt() const
{
	return LOCTEXT("CrankPrompt", "Crank: reel in");
}

FText AEvaTetherReel::GetUsePromptFor(const APlayerController* User) const
{
	if (PickPartFor(User) == ETTMEvaReelPart::LockLever)
	{
		return bLocked ? LOCTEXT("LockOffPrompt", "LOCK: release the line") : LOCTEXT("LockOnPrompt", "LOCK: hold the line");
	}
	return GetUsePrompt();
}

bool AEvaTetherReel::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(ClippedCharacter);
	if (Tether && Tether->IsLineJammed())
	{
		OutWarning = LOCTEXT("Jammed", "LINE JAMMED: they're braced");
		return true;
	}
	if (!ClippedCharacter && PickPartFor(User) == ETTMEvaReelPart::Crank)
	{
		OutWarning = LOCTEXT("NoLine", "nobody on this line");
		return true;
	}
	return false;
}

bool AEvaTetherReel::CanUse(const APlayerController* User) const
{
	// The pawn on the line can't crank itself (it is outside anyway); anyone else can
	return User && User->GetPawn() && User->GetPawn() != ClippedCharacter;
}

bool AEvaTetherReel::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!CanUse(User))
	{
		OutRefusal = LOCTEXT("OwnLine", "[Ship] You can't crank your own line. Hold R to reel yourself in.");
		return false;
	}
	return true;
}

void AEvaTetherReel::OnUseStarted(APlayerController* User)
{
	if (!HasAuthority() || !User)
	{
		return;
	}
	if (PickPartFor(User) == ETTMEvaReelPart::LockLever)
	{
		SetLocked(!bLocked);
		return;
	}
	Crankers.RemoveAll([User](const TWeakObjectPtr<APlayerController>& Entry) { return !Entry.IsValid() || Entry.Get() == User; });
	Crankers.Add(User);
	CrankCount = static_cast<uint8>(FMath::Min(Crankers.Num(), 255));
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: %s starts cranking (%d on the crank)."), *GetName(), *GetNameSafe(User), CrankCount);
	ForceNetUpdate();
}

void AEvaTetherReel::OnUseStopped(APlayerController* User, bool bCompleted)
{
	if (!HasAuthority())
	{
		return;
	}
	const int32 Removed = Crankers.RemoveAll([User](const TWeakObjectPtr<APlayerController>& Entry) { return !Entry.IsValid() || Entry.Get() == User; });
	CrankCount = static_cast<uint8>(FMath::Min(Crankers.Num(), 255));
	if (Removed > 0)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: %s stops cranking."), *GetName(), *GetNameSafe(User));
		ForceNetUpdate();
	}
}

void AEvaTetherReel::OnRep_ReelState()
{
}

void AEvaTetherReel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		const int32 Before = Crankers.Num();
		Crankers.RemoveAll([](const TWeakObjectPtr<APlayerController>& Entry) { return !Entry.IsValid(); });
		if (Crankers.Num() != Before)
		{
			CrankCount = static_cast<uint8>(FMath::Min(Crankers.Num(), 255));
		}
	}
	ApplyLook(DeltaSeconds);
	UpdateSounds(DeltaSeconds);
}

void AEvaTetherReel::UpdateSounds(float DeltaSeconds)
{
	using namespace TTMEvaReelLocal;
	if (IsNetMode(NM_DedicatedServer) || DeltaSeconds <= 0.0f)
	{
		return;
	}
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(ClippedCharacter);
	const bool bJammed = Tether && Tether->IsLineJammed();

	// The LOCK lever: a clack when it changes (not for the state it had when this machine first saw the reel)
	if (bHeardLockedValid && bHeardLocked != bLocked)
	{
		if (USoundBase* Clack = TTMEva::LoadEvaSfx(TEXT("SFX_ReelLever")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Clack, LeverMesh ? LeverMesh->GetComponentLocation() : GetActorLocation());
		}
	}
	bHeardLocked = bLocked;
	bHeardLockedValid = true;

	// The ratchet: cranked (and the line not jammed), or the automatic arrival reel-in
	const bool bRatchet = (IsCranking() && !bJammed) || (Tether && Tether->IsArrivalReeling());
	TTMEvaReelUpdateLoop(RatchetAudio, bRatchet, TEXT("SFX_ReelRatchet"), CrankZone ? static_cast<USceneComponent*>(CrankZone) : Root.Get());

	// The payout: the line going out, louder the faster
	const float LineOut = Tether ? Tether->GetLineOutCm() : 0.0f;
	float Rate = SoundLineOutCm >= 0.0f ? (LineOut - SoundLineOutCm) / DeltaSeconds : 0.0f;
	if (FMath::Abs(Rate) > TTMEvaReelPayoutJumpCmS)
	{
		// A clip-on, an unclip or a teleport, not the line running
		Rate = 0.0f;
	}
	SoundLineOutCm = LineOut;
	PayoutRateCmS = FMath::FInterpTo(PayoutRateCmS, Tether ? Rate : 0.0f, DeltaSeconds, TTMEvaReelPayoutRateInterpSpeed);
	const bool bPayout = Tether && !bLocked && PayoutRateCmS > PayoutStartSpeedCmS;
	TTMEvaReelUpdateLoop(PayoutAudio, bPayout, TEXT("SFX_ReelPayout"), Root);
	if (bPayout && PayoutAudio)
	{
		const float Alpha = FMath::Clamp((PayoutRateCmS - PayoutStartSpeedCmS) / FMath::Max(PayoutFullSpeedCmS - PayoutStartSpeedCmS, 1.0f), 0.0f, 1.0f);
		PayoutAudio->SetVolumeMultiplier(FMath::Lerp(TTMEvaReelPayoutMinVolume, 1.0f, Alpha));
	}
}

void AEvaTetherReel::ApplyLook(float DeltaSeconds)
{
	using namespace TTMEvaReelLocal;
	if (bArtLook)
	{
		// Everything from replicated state: the clipped character's line, LOCK, cranking
		const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(ClippedCharacter);
		const float LineLength = FMath::Max(Tether ? Tether->GetLineLengthCm() : UEvaPhysicsSettings::GetTuning().TetherLengthCm, 1.0f);
		const float LineOut = Tether ? FMath::Clamp(Tether->GetLineOutCm(), 0.0f, LineLength) : 0.0f;
		ShownLineOutCm = DeltaSeconds > 0.0f ? FMath::FInterpTo(ShownLineOutCm, LineOut, DeltaSeconds, TTMEvaReelArtLineInterpSpeed) : LineOut;
		if (IsCranking() && !(Tether && Tether->IsLineJammed()))
		{
			CrankAngleDeg = FMath::Fmod(CrankAngleDeg + TTMEvaReelArtCrankDegS * DeltaSeconds, 360.0f);
		}
		const float LeverTarget = bLocked ? TTMEvaReelLeverOnDeg : TTMEvaReelLeverOffDeg;
		LeverAngleDeg = FMath::FInterpConstantTo(LeverAngleDeg, LeverTarget, DeltaSeconds, TTMEvaReelArtLeverSpeedDegS);

		const float DrumRollDeg = FMath::Fmod(360.0f * ShownLineOutCm / TTMEvaReelArtLinePerTurnCm, 360.0f);
		const float NeedleYawDeg = TTMEvaReelArtNeedleMinYawDeg + TTMEvaReelArtNeedleSpanDeg * (1.0f - ShownLineOutCm / LineLength);
		Drum->SetRelativeRotation(FRotator(0.0f, 0.0f, DrumRollDeg));
		CrankMesh->SetRelativeTransform(FTransform(FRotator(0.0f, 0.0f, CrankAngleDeg)) * CrankSocket);
		// Lever: pitch about the socket's +Y, +40 = FREE (up), -40 = LOCK (down)
		LeverMesh->SetRelativeTransform(FTransform(FRotator(LeverAngleDeg, 0.0f, 0.0f)) * LeverSocket);
		NeedleMesh->SetRelativeTransform(FTransform(FRotator(0.0f, NeedleYawDeg, 0.0f)) * NeedleSocket);
		return;
	}
	if (Drum && IsCranking())
	{
		const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(ClippedCharacter);
		if (!Tether || !Tether->IsLineJammed())
		{
			DrumAngleDeg = FMath::Fmod(DrumAngleDeg + TTMEvaReelDrumSpinDegS * DeltaSeconds, 360.0f);
			Drum->SetRelativeRotation(FRotator(90.0f, 0.0f, DrumAngleDeg));
		}
	}
	if (LeverMesh)
	{
		const float Target = bLocked ? TTMEvaReelLeverOnDeg : TTMEvaReelLeverOffDeg;
		LeverAngleDeg = FMath::FInterpConstantTo(LeverAngleDeg, Target, DeltaSeconds, TTMEvaReelLeverSpeedDegS);
		LeverMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, LeverAngleDeg));
	}
	if (Label)
	{
		const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(ClippedCharacter);
		FString Text = TEXT("TETHER REEL");
		if (Tether)
		{
			Text = FString::Printf(TEXT("%s %.0f/%.0f m%s%s"), *GetNameSafe(ClippedCharacter), Tether->GetLineOutCm() / 100.0f,
				Tether->GetMaxLengthCm() / 100.0f, bLocked ? TEXT(" LOCK") : TEXT(""), Tether->IsLineJammed() ? TEXT(" JAMMED") : TEXT(""));
		}
		else if (bLocked)
		{
			Text += TEXT(" LOCK");
		}
		Label->SetText(FText::FromString(Text));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// AEvaTetherClipPoint

AEvaTetherClipPoint::AEvaTetherClipPoint()
{
	using namespace TTMEvaReelLocal;
	PrimaryActorTick.bCanEverTick = false;
	// Nothing of its own to replicate, but a Use target goes to the server in an RPC: replicated and dormant
	bReplicates = true;
	NetDormancy = DORM_Initial;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	RingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RingMesh"));
	RingMesh->SetupAttachment(Root);
	RingMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	RingMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.04f));
	RingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CylinderMesh.Succeeded())
	{
		RingMesh->SetStaticMesh(CylinderMesh.Object);
	}

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(10.0f, 12.0f, 12.0f));
	TTMEvaReelSetupZone(UseZone);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(5.0f, 0.0f, 20.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(6.0f);
	Label->SetText(LOCTEXT("DRingLabel", "D-RING"));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NumberPlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NumberPlate"));
	NumberPlate->SetupAttachment(Root);
	TTMEvaReelSetupArtPart(NumberPlate);

	RingMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Airlock_DRing")));
	Number1MeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Number_1")));
	Number2MeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_TetherReel_Number_2")));
}

void AEvaTetherClipPoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AEvaTetherClipPoint::ApplyArt()
{
	using namespace TTMEvaReelLocal;
	UStaticMesh* RingArt = TTMFlightDeckAssets::LoadMeshIfPresent(RingMeshAsset);
	bArtLook = RingArt != nullptr && RingMesh;
	if (!bArtLook)
	{
		return;
	}
	// SM_Airlock_DRing's pivot is the actor's: the base plate centre on the wall, +X out of the wall, +Z up
	RingMesh->SetStaticMesh(RingArt);
	RingMesh->SetRelativeTransform(FTransform::Identity);
	if (UseZone)
	{
		UseZone->SetRelativeLocation(TTMEvaReelSocketOnRoot(RingMesh, TTMEvaRingSocketUse).GetLocation());
		UseZone->SetBoxExtent(TTMEvaRingArtZoneExtent);
	}
	if (NumberPlate)
	{
		const bool bSecond = Reel && Reel->GetReelNumber() == 2;
		UStaticMesh* Number = TTMFlightDeckAssets::LoadMeshIfPresent(bSecond ? Number2MeshAsset : Number1MeshAsset);
		if (Number)
		{
			NumberPlate->SetStaticMesh(Number);
		}
		NumberPlate->SetRelativeTransform(TTMEvaReelSocketOnRoot(RingMesh, TTMEvaReelSocketNumber));
		NumberPlate->SetVisibility(Number != nullptr);
	}
	if (Label)
	{
		// The CLIP ON card is baked into the room
		Label->SetVisibility(false);
	}
}

FTransform AEvaTetherClipPoint::GetRingTransform() const
{
	if (bArtLook && RingMesh && RingMesh->DoesSocketExist(TTMEvaReelLocal::TTMEvaRingSocketRing))
	{
		return RingMesh->GetSocketTransform(TTMEvaReelLocal::TTMEvaRingSocketRing, RTS_World);
	}
	return FTransform(FRotator(-90.0f, 0.0f, 0.0f), GetActorLocation());
}

void AEvaTetherClipPoint::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
	if (Reel)
	{
		Reel->LinkClipPointIfUnset(this);
	}
}

void AEvaTetherClipPoint::LinkReelIfUnset(AEvaTetherReel* InReel)
{
	if (!Reel && InReel)
	{
		Reel = InReel;
		ApplyArt();
	}
}

FText AEvaTetherClipPoint::GetUsePrompt() const
{
	return LOCTEXT("ClipOnPrompt", "Clip on");
}

FText AEvaTetherClipPoint::GetUsePromptFor(const APlayerController* User) const
{
	const ACharacter* Character = TTMEvaReelLocal::TTMEvaReelUserCharacter(User);
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Character);
	return Tether && Reel && Tether->GetReel() == Reel ? LOCTEXT("UnclipPrompt", "Unclip") : GetUsePrompt();
}

float AEvaTetherClipPoint::GetUseHoldSecondsFor(const APlayerController* User) const
{
	return UEvaPhysicsSettings::GetTuning().ClipHoldSeconds;
}

bool AEvaTetherClipPoint::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const ACharacter* Character = TTMEvaReelLocal::TTMEvaReelUserCharacter(User);
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Character);
	if (Tether && Tether->GetReel() == Reel)
	{
		return false;
	}
	if (Character && !TTMEvaAccess::IsSuited(Character))
	{
		OutWarning = LOCTEXT("NeedSuit", "suit up first");
		return true;
	}
	if (Reel && Reel->GetClippedCharacter())
	{
		OutWarning = LOCTEXT("LineTaken", "this line is in use");
		return true;
	}
	return false;
}

bool AEvaTetherClipPoint::CanUse(const APlayerController* User) const
{
	return Reel && UEvaTetherComponent::Get(TTMEvaReelLocal::TTMEvaReelUserCharacter(User)) != nullptr;
}

bool AEvaTetherClipPoint::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	ACharacter* Character = TTMEvaReelLocal::TTMEvaReelUserCharacter(User);
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Character);
	if (!Reel || !Tether)
	{
		OutRefusal = LOCTEXT("NoReel", "[Ship] This D-ring has no reel behind it.");
		return false;
	}
	if (Tether->GetReel() == Reel)
	{
		return true;
	}
	if (!TTMEvaAccess::IsSuited(Character))
	{
		OutRefusal = LOCTEXT("SuitFirst", "[Ship] Suit up first: the clip goes on the suit's harness.");
		return false;
	}
	if (Reel->GetClippedCharacter() && Reel->GetClippedCharacter() != Character)
	{
		OutRefusal = LOCTEXT("Taken", "[Ship] Someone else is on this line. Use the other D-ring.");
		return false;
	}
	return true;
}

void AEvaTetherClipPoint::OnUseCompleted(APlayerController* User)
{
	ACharacter* Character = TTMEvaReelLocal::TTMEvaReelUserCharacter(User);
	UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Character);
	if (!Reel || !Tether || !HasAuthority())
	{
		return;
	}
	if (Tether->GetReel() == Reel)
	{
		Tether->ServerUnclip(TEXT("D-ring"));
	}
	else
	{
		Tether->ServerClipOn(Reel);
	}
}

#undef LOCTEXT_NAMESPACE
