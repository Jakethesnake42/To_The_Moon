// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxTurret.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/RadarScopeComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "Company/CompanyTypes.h"
#include "Company/UpgradeFit.h"
#include "Hazards/AsteroidFieldActor.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogPillbox);

#define LOCTEXT_NAMESPACE "PillboxTurret"

namespace TTMPillboxLocal
{
	// The meshes' sockets (Docs/Art/Pillbox_Brief.md; the imported meshes, UE cm) and the brief's numbers without them
	const FName PillboxSocketBubble(TEXT("Bubble"));
	const FName PillboxSocketLadderTop(TEXT("LadderTop"));
	const FName PillboxSocketEye(TEXT("GunnerEye"));
	const FName PillboxSocketBarrelL(TEXT("Barrel_L"));
	const FName PillboxSocketBarrelR(TEXT("Barrel_R"));
	const FName PillboxSocketNeedle(TEXT("HeatNeedle"));
	const FName PillboxSocketSafe(TEXT("Lamp_Safe"));
	const FName PillboxSocketHot(TEXT("Lamp_Hot"));
	const FName PillboxSocketRepeater(TEXT("ThreatRepeater"));
	const FName PillboxSocketUse(TEXT("Use"));
	const FName PillboxSocketRock(TEXT("Lamp_Rock"));
	const FName PillboxSocketCollision(TEXT("Lamp_Collision"));
	const FName PillboxSocketLeft(TEXT("Arrow_Left"));
	const FName PillboxSocketRight(TEXT("Arrow_Right"));
	const FName PillboxSocketHigh(TEXT("Arrow_High"));
	const FName PillboxSocketLow(TEXT("Arrow_Low"));

	const FVector PillboxBubbleFallback(0.0f, 0.0f, 12.0f);
	const FVector PillboxLadderTopFallback(0.0f, 0.0f, -28.0f);
	const FVector PillboxEyeOnBubbleFallback(0.0f, 0.0f, 48.0f);
	const FVector PillboxUseOnLadderFallback(-30.0f, 0.0f, -155.0f);

	/** The heat needle's angle at heat 0 (deg about the dial's Z: 210 - 240 x heat). P1 has no heat. */
	constexpr float PillboxNeedleColdDeg = 210.0f;

	/** The level's parts the fitted pillbox replaces. */
	const TCHAR* const PillboxCapMeshName = TEXT("SM_ShipExt_PillboxCap");
	const TCHAR* const PillboxHatchMeshName = TEXT("SM_Cabin_CeilingHatch");

	/** The Fit-Out puff's size at the collar and at the hatch. */
	constexpr float PillboxPuffScale = 1.5f;

	/** GunnerEye in the turret frame: the collar's Bubble socket plus the bubble's GunnerEye (on the yaw axis). */
	FVector PillboxEyeLocal(const UStaticMeshComponent* Collar, const UStaticMeshComponent* Bubble)
	{
		if (Collar && Bubble && Collar->DoesSocketExist(PillboxSocketBubble) && Bubble->DoesSocketExist(PillboxSocketEye))
		{
			return Collar->GetSocketTransform(PillboxSocketBubble, RTS_Component).GetLocation()
				+ Bubble->GetSocketTransform(PillboxSocketEye, RTS_Component).GetLocation();
		}
		return PillboxBubbleFallback + PillboxEyeOnBubbleFallback;
	}

	FSoftObjectPath PillboxSoundPath(const TCHAR* Name)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Audio/SFX/%s.%s"), Name, Name));
	}

	FString PillboxPlayerName(const APawn* Pawn)
	{
		const APlayerState* State = Pawn ? Pawn->GetPlayerState() : nullptr;
		const FString Name = State ? State->GetPlayerName() : FString();
		return !Name.IsEmpty() ? Name : (Pawn ? Pawn->GetName() : FString(TEXT("nobody")));
	}

	/** PillboxMeasure (local): one crosser's numbers. */
	struct FPillboxMeasureRock
	{
		int32 Index = INDEX_NONE;
		EAsteroidRockSize Size = EAsteroidRockSize::Small;
		double FirstSeen = 0.0;
		double ContactAt = -1.0;
		double LastSeen = 0.0;
		float InRange[3] = { 0.0f, 0.0f, 0.0f };		// 450 / 300 / 150 m
		float AngleErr[3] = { -1.0f, -1.0f, -1.0f };	// at 450 / 150 / 50 m
		float Px[3] = { -1.0f, -1.0f, -1.0f };			// at 450 / 300 / 150 m (drawn)
		float PxTrue[3] = { -1.0f, -1.0f, -1.0f };
		float TopDegS = 0.0f;
		FVector LastDir = FVector::ZeroVector;
		bool bBlind = false;
	};

	struct FPillboxMeasureState
	{
		bool bOn = false;
		double WakeTime = -1.0;
		TMap<int32, FPillboxMeasureRock> Rocks;
		int32 Done = 0;
		int32 DoneBlind = 0;
		int32 DoneHit = 0;
	};

	FPillboxMeasureState& PillboxMeasure()
	{
		static FPillboxMeasureState State;
		return State;
	}

	const float PillboxMeasureRanges[3] = { 450.0f, 300.0f, 150.0f };
	const float PillboxMeasureErrRanges[3] = { 450.0f, 150.0f, 50.0f };

	FString PillboxMeasureNum(float Value)
	{
		return Value < 0.0f ? FString(TEXT("-1")) : FString::Printf(TEXT("%.2f"), Value);
	}

	void PillboxMeasureEmit(const FPillboxMeasureRock& Rock)
	{
		FPillboxMeasureState& M = PillboxMeasure();
		const float WakeToContact = (Rock.ContactAt >= 0.0 && M.WakeTime >= 0.0) ? static_cast<float>(Rock.ContactAt - M.WakeTime) : -1.0f;
		const TCHAR* SizeText = Rock.Size == EAsteroidRockSize::Small ? TEXT("S") : (Rock.Size == EAsteroidRockSize::Medium ? TEXT("M") : TEXT("L"));
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] MROCK rock=%d size=%s hit=%d wake_to_contact=%s in450=%.2f in300=%.2f in150=%.2f err450=%s err150=%s err50=%s px450=%s px300=%s px150=%s truepx450=%s truepx300=%s truepx150=%s top_degs=%.1f blind=%d"),
			Rock.Index, SizeText, Rock.ContactAt >= 0.0 ? 1 : 0, *PillboxMeasureNum(WakeToContact), Rock.InRange[0], Rock.InRange[1], Rock.InRange[2],
			*PillboxMeasureNum(Rock.AngleErr[0]), *PillboxMeasureNum(Rock.AngleErr[1]), *PillboxMeasureNum(Rock.AngleErr[2]),
			*PillboxMeasureNum(Rock.Px[0]), *PillboxMeasureNum(Rock.Px[1]), *PillboxMeasureNum(Rock.Px[2]),
			*PillboxMeasureNum(Rock.PxTrue[0]), *PillboxMeasureNum(Rock.PxTrue[1]), *PillboxMeasureNum(Rock.PxTrue[2]),
			Rock.TopDegS, Rock.bBlind ? 1 : 0);
		++M.Done;
		M.DoneBlind += Rock.bBlind ? 1 : 0;
		M.DoneHit += Rock.ContactAt >= 0.0 ? 1 : 0;
	}

	void PillboxMeasureFlush(const TCHAR* Why)
	{
		FPillboxMeasureState& M = PillboxMeasure();
		for (const TPair<int32, FPillboxMeasureRock>& Pair : M.Rocks)
		{
			PillboxMeasureEmit(Pair.Value);
		}
		M.Rocks.Reset();
		if (M.Done > 0)
		{
			UE_LOG(LogPillbox, Log, TEXT("[Pillbox] MFIELD crossers=%d hit=%d blind=%d blind_share=%.2f (%s)"), M.Done, M.DoneHit, M.DoneBlind,
				static_cast<float>(M.DoneBlind) / static_cast<float>(M.Done), Why);
		}
		M.Done = M.DoneBlind = M.DoneHit = 0;
		M.WakeTime = -1.0;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// FPillboxAimNet

uint16 FPillboxAimNet::QuantizeYaw(float YawDeg)
{
	const float Wrapped = FMath::Fmod(FMath::Fmod(YawDeg, 360.0f) + 360.0f, 360.0f);
	return static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(Wrapped / 360.0f * 65536.0f), 0, 65535));
}

uint16 FPillboxAimNet::QuantizePitch(float PitchDeg)
{
	return static_cast<uint16>(FMath::Clamp(FMath::RoundToInt((FMath::Clamp(PitchDeg, -90.0f, 90.0f) + 90.0f) / 180.0f * 65535.0f), 0, 65535));
}

float FPillboxAimNet::GetYawDeg() const
{
	return static_cast<float>(YawQ) / 65536.0f * 360.0f;
}

float FPillboxAimNet::GetPitchDeg() const
{
	return static_cast<float>(PitchQ) / 65535.0f * 180.0f - 90.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Construction

APillboxTurret::APillboxTurret()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetHiddenInGame(true);
		return Mesh;
	};
	CollarMesh = MakeMesh(TEXT("CollarMesh"), Root);
	BubbleMesh = MakeMesh(TEXT("BubbleMesh"), CollarMesh);
	BarrelLeft = MakeMesh(TEXT("BarrelLeft"), BubbleMesh);
	BarrelRight = MakeMesh(TEXT("BarrelRight"), BubbleMesh);
	NeedleMesh = MakeMesh(TEXT("NeedleMesh"), BubbleMesh);
	SafeLamp = MakeMesh(TEXT("SafeLamp"), BubbleMesh);
	HotLamp = MakeMesh(TEXT("HotLamp"), BubbleMesh);
	LadderMesh = MakeMesh(TEXT("LadderMesh"), CollarMesh);
	RepeaterBar = MakeMesh(TEXT("RepeaterBar"), BubbleMesh);
	RepeaterRock = MakeMesh(TEXT("RepeaterRock"), RepeaterBar);
	RepeaterCollision = MakeMesh(TEXT("RepeaterCollision"), RepeaterBar);
	RepeaterLeft = MakeMesh(TEXT("RepeaterLeft"), RepeaterBar);
	RepeaterRight = MakeMesh(TEXT("RepeaterRight"), RepeaterBar);
	RepeaterHigh = MakeMesh(TEXT("RepeaterHigh"), RepeaterBar);
	RepeaterLow = MakeMesh(TEXT("RepeaterLow"), RepeaterBar);

	CordUseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("CordUseZone"));
	CordUseZone->SetupAttachment(LadderMesh);
	CordUseZone->SetRelativeLocation(TTMPillboxLocal::PillboxUseOnLadderFallback);
	CordUseZone->SetBoxExtent(FVector(14.0f, 14.0f, 22.0f));
	CordUseZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CordUseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	CordUseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CordUseZone->SetGenerateOverlapEvents(false);
	CordUseZone->SetCanEverAffectNavigation(false);

	auto Kit = [](const TCHAR* Name) { return TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name)); };
	CollarMeshAsset = Kit(TEXT("SM_Pillbox_Collar"));
	BubbleMeshAsset = Kit(TEXT("SM_Pillbox_Bubble"));
	BarrelMeshAsset = Kit(TEXT("SM_Pillbox_Barrel"));
	NeedleMeshAsset = Kit(TEXT("SM_Pillbox_HeatNeedle"));
	SafeOffMeshAsset = Kit(TEXT("SM_Pillbox_Lamp_Safe_Off"));
	SafeOnMeshAsset = Kit(TEXT("SM_Pillbox_Lamp_Safe_On"));
	HotOffMeshAsset = Kit(TEXT("SM_Pillbox_Lamp_Hot_Off"));
	HotOnMeshAsset = Kit(TEXT("SM_Pillbox_Lamp_Hot_On"));
	LadderRolledMeshAsset = Kit(TEXT("SM_Pillbox_RopeLadder_Rolled"));
	LadderDownMeshAsset = Kit(TEXT("SM_Pillbox_RopeLadder_Down"));
	RepeaterBarMeshAsset = Kit(TEXT("SM_FlightDeck_ThreatBar"));
	RockOffMeshAsset = Kit(TEXT("SM_FlightDeck_RockLamp_Off"));
	RockOnMeshAsset = Kit(TEXT("SM_FlightDeck_RockLamp_On"));
	CollisionOffMeshAsset = Kit(TEXT("SM_FlightDeck_CollisionLamp_Off"));
	CollisionOnMeshAsset = Kit(TEXT("SM_FlightDeck_CollisionLamp_On"));
	ArrowOffMeshAsset = Kit(TEXT("SM_FlightDeck_ThreatArrow_Off"));
	ArrowOnMeshAsset = Kit(TEXT("SM_FlightDeck_ThreatArrow_On"));

	// Placeholders until the brief's sounds exist: the reel's payout for the ladder ("frrrp-thump"), its ratchet for the
	// roll-up, the jets' empty click for the trigger on SAFE
	LadderDropSound = TSoftObjectPtr<USoundBase>(TTMPillboxLocal::PillboxSoundPath(TEXT("SFX_ReelPayout")));
	LadderRollSound = TSoftObjectPtr<USoundBase>(TTMPillboxLocal::PillboxSoundPath(TEXT("SFX_ReelRatchet")));
	DryClickSound = TSoftObjectPtr<USoundBase>(TTMPillboxLocal::PillboxSoundPath(TEXT("SFX_JetEmptyClick")));
}

void APillboxTurret::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APillboxTurret, GunnerSeat);
	DOREPLIFETIME(APillboxTurret, Aim);
	DOREPLIFETIME(APillboxTurret, bLadderDown);
}

void APillboxTurret::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// The editor shows the parts (hidden in game until the fit), so it can be placed against the cap
	ApplyMeshes();
}

void APillboxTurret::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
	ApplyFitted(false, false);

	if (HasAuthority())
	{
		// The gunner seat: one per turret, at the turret's origin with its facing (the turret frame)
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GunnerSeat = GetWorld()->SpawnActor<APillboxGunnerSeat>(APillboxGunnerSeat::StaticClass(), GetActorTransform(), Params);
		if (GunnerSeat)
		{
			GunnerSeat->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		}
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddDynamic(this, &APillboxTurret::HandleMissionStarted);
		}
	}
}

void APillboxTurret::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.RemoveDynamic(this, &APillboxTurret::HandleMissionStarted);
		}
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().ClearTimer(ManTimer);
		}
		if (GunnerSeat && EndPlayReason == EEndPlayReason::Destroyed)
		{
			GunnerSeat->Destroy();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void APillboxTurret::ApplyMeshes()
{
	using namespace TTMPillboxLocal;
	auto Put = [](UStaticMeshComponent* Mesh, const TSoftObjectPtr<UStaticMesh>& Asset)
	{
		UStaticMesh* Loaded = Mesh ? TTMFlightDeckAssets::LoadMeshIfPresent(Asset) : nullptr;
		if (Loaded && Mesh->GetStaticMesh() != Loaded)
		{
			Mesh->SetStaticMesh(Loaded);
		}
	};
	auto On = [](UStaticMeshComponent* Child, UStaticMeshComponent* Parent, const FName Socket, const FVector& Fallback)
	{
		if (!Child || !Parent)
		{
			return;
		}
		if (Parent->DoesSocketExist(Socket))
		{
			Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, Socket);
			Child->SetRelativeTransform(FTransform::Identity);
		}
		else
		{
			Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			Child->SetRelativeLocationAndRotation(Fallback, FRotator::ZeroRotator);
		}
	};

	Put(CollarMesh, CollarMeshAsset);
	Put(BubbleMesh, BubbleMeshAsset);
	Put(BarrelLeft, BarrelMeshAsset);
	Put(BarrelRight, BarrelMeshAsset);
	Put(NeedleMesh, NeedleMeshAsset);
	Put(SafeLamp, SafeOnMeshAsset);
	Put(HotLamp, HotOffMeshAsset);
	Put(LadderMesh, bLadderShownDown ? LadderDownMeshAsset : LadderRolledMeshAsset);
	Put(RepeaterBar, RepeaterBarMeshAsset);
	Put(RepeaterRock, RockOffMeshAsset);
	Put(RepeaterCollision, CollisionOffMeshAsset);
	for (UStaticMeshComponent* Arrow : { RepeaterLeft.Get(), RepeaterRight.Get(), RepeaterHigh.Get(), RepeaterLow.Get() })
	{
		Put(Arrow, ArrowOffMeshAsset);
	}

	On(BubbleMesh, CollarMesh, PillboxSocketBubble, PillboxBubbleFallback);
	On(LadderMesh, CollarMesh, PillboxSocketLadderTop, PillboxLadderTopFallback);
	On(BarrelLeft, BubbleMesh, PillboxSocketBarrelL, FVector(0.0f, -86.0f, 34.0f));
	On(BarrelRight, BubbleMesh, PillboxSocketBarrelR, FVector(0.0f, 86.0f, 34.0f));
	On(NeedleMesh, BubbleMesh, PillboxSocketNeedle, FVector(39.0f, 0.0f, 25.5f));
	On(SafeLamp, BubbleMesh, PillboxSocketSafe, FVector(38.8f, -10.0f, 25.0f));
	On(HotLamp, BubbleMesh, PillboxSocketHot, FVector(38.8f, 10.0f, 25.0f));
	On(RepeaterBar, BubbleMesh, PillboxSocketRepeater, FVector(44.5f, 2.5f, 20.0f));
	On(RepeaterRock, RepeaterBar, PillboxSocketRock, FVector(0.0f, -7.5f, 2.0f));
	On(RepeaterCollision, RepeaterBar, PillboxSocketCollision, FVector(0.0f, 1.5f, 2.0f));
	On(RepeaterLeft, RepeaterBar, PillboxSocketLeft, FVector(0.0f, -14.5f, 2.0f));
	On(RepeaterRight, RepeaterBar, PillboxSocketRight, FVector(0.0f, 14.5f, 2.0f));
	On(RepeaterHigh, RepeaterBar, PillboxSocketHigh, FVector(0.0f, 9.5f, 3.5f));
	On(RepeaterLow, RepeaterBar, PillboxSocketLow, FVector(0.0f, 9.5f, 0.5f));

	// The cord's Use zone on the rolled ladder's handle (HF 187)
	if (CordUseZone && LadderMesh)
	{
		if (LadderMesh->DoesSocketExist(PillboxSocketUse))
		{
			CordUseZone->AttachToComponent(LadderMesh, FAttachmentTransformRules::KeepRelativeTransform, PillboxSocketUse);
			CordUseZone->SetRelativeTransform(FTransform::Identity);
		}
		else
		{
			CordUseZone->AttachToComponent(LadderMesh, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			CordUseZone->SetRelativeLocationAndRotation(PillboxUseOnLadderFallback, FRotator::ZeroRotator);
		}
	}

	// The eye in the turret frame (the bubble's yaw doesn't move it: GunnerEye is on the axis)
	if (GunnerSeat)
	{
		GunnerSeat->SetEyeLocal(PillboxEyeLocal(CollarMesh, BubbleMesh));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Any side

APillboxTurret* APillboxTurret::Get(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<APillboxTurret> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

APawn* APillboxTurret::GetGunner() const
{
	return GunnerSeat ? GunnerSeat->GetSeatedPawn() : nullptr;
}

void APillboxTurret::GetAimDeg(float& OutYawDeg, float& OutPitchDeg) const
{
	if (bLocalAimActive)
	{
		OutYawDeg = LocalYawDeg;
		OutPitchDeg = LocalPitchDeg;
		return;
	}
	OutYawDeg = Aim.GetYawDeg();
	OutPitchDeg = Aim.GetPitchDeg();
}

float APillboxTurret::GetBarrelPitchFloorDeg(float YawDeg) const
{
	const float FromAft = FMath::Abs(FMath::FindDeltaAngleDegrees(YawDeg, 180.0f));
	const float SeatMin = GunnerSeat ? GunnerSeat->GetPitchMinDeg() : -5.0f;
	return FromAft <= CollarHalfArcDeg ? FMath::Max(SeatMin, CollarMinPitchDeg) : SeatMin;
}

FString APillboxTurret::DescribeState() const
{
	float AimYaw = 0.0f;
	float AimPitch = 0.0f;
	GetAimDeg(AimYaw, AimPitch);
	return FString::Printf(TEXT("fitted %s | gunner %s | ladder %s | aim %.1f/%.1f | bubble %.1f | barrels %.1f | collar %s | SAFE | repeater %s"),
		bShownFitted ? TEXT("yes") : TEXT("no"), *TTMPillboxLocal::PillboxPlayerName(GetGunner()), bLadderDown ? TEXT("down") : TEXT("rolled"),
		AimYaw, AimPitch, ShownYawDeg, ShownPitchDeg, bCollarStopShown ? TEXT("yes") : TEXT("no"),
		RepeaterLamps.bRock ? (RepeaterLamps.bCollision ? TEXT("ROCK COLLISION") : TEXT("ROCK")) : TEXT("dark"));
}

void APillboxTurret::OnRep_Aim()
{
}

void APillboxTurret::OnRep_LadderDown()
{
	// The look follows in UpdateLook (with the sound once per change, never for a late joiner's first copy)
}

void APillboxTurret::PlaySoundHere(const TSoftObjectPtr<USoundBase>& Sound, const USceneComponent* At) const
{
	if (Sound.IsNull())
	{
		return;
	}
	if (USoundBase* Loaded = Sound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Loaded, At ? At->GetComponentLocation() : GetActorLocation());
	}
}

void APillboxTurret::PlayDryClick() const
{
	if (!DryClickSound.IsNull())
	{
		if (USoundBase* Loaded = DryClickSound.LoadSynchronous())
		{
			UGameplayStatics::PlaySound2D(this, Loaded);
		}
	}
	UE_LOG(LogPillbox, Verbose, TEXT("[Pillbox] Trigger: click (SAFE)."));
}

void APillboxTurret::FindReplacedParts()
{
	using namespace TTMPillboxLocal;
	bReplacedPartsFound = true;
	ReplacedParts.Reset();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector Here = GetActorLocation();
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
		const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
		if (!Asset || FVector::Dist(It->GetActorLocation(), Here) > ReplacedPartsRadiusCm)
		{
			continue;
		}
		const FString Name = Asset->GetName();
		if (Name == PillboxCapMeshName || Name == PillboxHatchMeshName)
		{
			ReplacedParts.Add(*It);
		}
	}
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s replaces %d level part(s) (cap and hatch) when fitted."), *GetName(), ReplacedParts.Num());
}

void APillboxTurret::ApplyFitted(bool bFitted, bool bLive)
{
	using namespace TTMPillboxLocal;
	const bool bChanged = bFitted != bShownFitted;
	bShownFitted = bFitted;
	if (!bReplacedPartsFound)
	{
		FindReplacedParts();
	}

	for (UStaticMeshComponent* Mesh : { CollarMesh.Get(), BubbleMesh.Get(), BarrelLeft.Get(), BarrelRight.Get(), NeedleMesh.Get(), SafeLamp.Get(),
		HotLamp.Get(), LadderMesh.Get(), RepeaterBar.Get(), RepeaterRock.Get(), RepeaterCollision.Get(), RepeaterLeft.Get(), RepeaterRight.Get(),
		RepeaterHigh.Get(), RepeaterLow.Get() })
	{
		if (Mesh)
		{
			Mesh->SetHiddenInGame(!bFitted);
		}
	}
	// The collar and the bubble block like the cap did (EVA walkers, rocks' queries); the barrels never push a pawn
	if (CollarMesh)
	{
		CollarMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		CollarMesh->SetCollisionEnabled(bFitted ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (BubbleMesh)
	{
		BubbleMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		BubbleMesh->SetCollisionEnabled(bFitted ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	for (UStaticMeshComponent* Barrel : { BarrelLeft.Get(), BarrelRight.Get() })
	{
		if (Barrel)
		{
			Barrel->SetCollisionEnabled(bFitted ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
			Barrel->SetCollisionResponseToAllChannels(ECR_Block);
			Barrel->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Barrel->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		}
	}
	if (CordUseZone)
	{
		CordUseZone->SetCollisionEnabled(bFitted ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}

	for (const TWeakObjectPtr<AActor>& Weak : ReplacedParts)
	{
		if (AActor* Part = Weak.Get())
		{
			Part->SetActorHiddenInGame(bFitted);
			const UStaticMeshComponent* Mesh = Part->FindComponentByClass<UStaticMeshComponent>();
			const bool bCap = Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == PillboxCapMeshName;
			if (bCap)
			{
				Part->SetActorEnableCollision(!bFitted);
			}
		}
	}

	if (bChanged && bLive)
	{
		UUpgradeFitSubsystem::PlayFitOutPuff(this, CollarMesh ? CollarMesh->GetComponentLocation() : GetActorLocation(), PillboxPuffScale);
		UUpgradeFitSubsystem::PlayFitOutPuff(this, LadderMesh ? LadderMesh->GetComponentLocation() : GetActorLocation(), PillboxPuffScale);
		UUpgradeFitSubsystem::PlayFitOutClatter(this, CollarMesh ? CollarMesh->GetComponentLocation() : GetActorLocation());
	}
	if (bChanged)
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s %s (%s)."), *GetName(), bFitted ? TEXT("fitted") : TEXT("removed"), bLive ? TEXT("live") : TEXT("first read"));
	}
}

void APillboxTurret::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The fit, on every machine (the replicated ownership plus ttm.Upgrade.Force)
	const UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this);
	if (Fit && Fit->IsSeeded())
	{
		const bool bFitted = Fit->IsFitted(TTMUpgrades::Pillbox());
		if (!bFitSeen || bFitted != bShownFitted)
		{
			ApplyFitted(bFitted, bFitSeen);
			bFitSeen = true;
			// The meshes may have been imported after the level loaded; the seat's eye comes with the sockets
			ApplyMeshes();
		}
	}

	// The seat may have arrived after the meshes (a client): put its eye on the sockets once
	static const FName EyeDoneTag(TEXT("PillboxEyeSet"));
	if (GunnerSeat && !GunnerSeat->Tags.Contains(EyeDoneTag))
	{
		GunnerSeat->Tags.Add(EyeDoneTag);
		ApplyMeshes();
	}

	if (HasAuthority())
	{
		ServerWatchSeat();
	}

	// The local gunner's own aim stops when they are no longer the seated local player
	if (bLocalAimActive && !(GunnerSeat && GunnerSeat->IsLocalPilot()))
	{
		bLocalAimActive = false;
	}

	UpdateLook(DeltaSeconds, !bLookInitialised);
	bLookInitialised = true;

	if (TTMPillboxLocal::PillboxMeasure().bOn)
	{
		TickMeasure(DeltaSeconds);
	}
}

void APillboxTurret::UpdateLook(float DeltaSeconds, bool bSnap)
{
	float AimYaw = 0.0f;
	float AimPitch = 0.0f;
	GetAimDeg(AimYaw, AimPitch);

	// The bubble after the camera (yaw), the barrels after the pitch with the aft collar stop
	const float Dt = FMath::Max(DeltaSeconds, 0.0f);
	ShownYawDeg = bSnap ? AimYaw : FMath::Fmod(FMath::FixedTurn(ShownYawDeg, AimYaw, BubbleYawRateDegS * Dt) + 360.0f, 360.0f);
	const float Floor = GetBarrelPitchFloorDeg(ShownYawDeg);
	const float MaxPitch = GunnerSeat ? GunnerSeat->GetPitchMaxDeg() : 85.0f;
	const float TargetPitch = FMath::Clamp(AimPitch, Floor, MaxPitch);
	bCollarStopShown = GetGunner() != nullptr && AimPitch < Floor - 0.01f && Floor > (GunnerSeat ? GunnerSeat->GetPitchMinDeg() : -5.0f);
	ShownPitchDeg = bSnap ? TargetPitch : FMath::FInterpConstantTo(ShownPitchDeg, TargetPitch, Dt, BarrelPitchRateDegS);

	if (bShownFitted)
	{
		if (BubbleMesh)
		{
			BubbleMesh->SetRelativeRotation(FRotator(0.0f, ShownYawDeg, 0.0f));
		}
		for (UStaticMeshComponent* Barrel : { BarrelLeft.Get(), BarrelRight.Get() })
		{
			if (Barrel)
			{
				Barrel->SetRelativeRotation(FRotator(ShownPitchDeg, 0.0f, 0.0f));
			}
		}
		if (NeedleMesh)
		{
			NeedleMesh->SetRelativeRotation(FRotator(0.0f, TTMPillboxLocal::PillboxNeedleColdDeg, 0.0f));
		}
	}

	// The ladder (and its sound once per change after the first look)
	if (bLadderShownDown != bLadderDown)
	{
		bLadderShownDown = bLadderDown;
		if (LadderMesh)
		{
			if (UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(bLadderDown ? LadderDownMeshAsset : LadderRolledMeshAsset))
			{
				LadderMesh->SetStaticMesh(Mesh);
			}
		}
		if (!bSnap && bShownFitted)
		{
			PlaySoundHere(bLadderDown ? LadderDropSound : LadderRollSound, LadderMesh);
		}
	}

	// The threat repeater: the cockpit scope's lamps, as they are on this machine (dark with a broken antenna)
	const double Now = GetWorld()->GetTimeSeconds();
	if (!CachedScope.IsValid() && Now >= NextScopeSearchTime)
	{
		NextScopeSearchTime = Now + 2.0;
		URadarScopeComponent::ForEachScope(this, [this](URadarScopeComponent& Scope) { if (!CachedScope.IsValid()) { CachedScope = &Scope; } });
	}
	const FRadarThreatLamps Lamps = (bShownFitted && CachedScope.IsValid()) ? CachedScope->GetThreatLamps() : FRadarThreatLamps();
	auto Lens = [](UStaticMeshComponent* Comp, const TSoftObjectPtr<UStaticMesh>& Off, const TSoftObjectPtr<UStaticMesh>& On, bool bLit, bool bWas, bool bForce)
	{
		if (Comp && (bForce || bLit != bWas))
		{
			if (UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(bLit ? On : Off))
			{
				Comp->SetStaticMesh(Mesh);
			}
		}
	};
	Lens(RepeaterRock, RockOffMeshAsset, RockOnMeshAsset, Lamps.bRock, RepeaterLamps.bRock, bSnap);
	Lens(RepeaterCollision, CollisionOffMeshAsset, CollisionOnMeshAsset, Lamps.bCollisionLit, RepeaterLamps.bCollisionLit, bSnap);
	Lens(RepeaterLeft, ArrowOffMeshAsset, ArrowOnMeshAsset, Lamps.bLeft, RepeaterLamps.bLeft, bSnap);
	Lens(RepeaterRight, ArrowOffMeshAsset, ArrowOnMeshAsset, Lamps.bRight, RepeaterLamps.bRight, bSnap);
	Lens(RepeaterHigh, ArrowOffMeshAsset, ArrowOnMeshAsset, Lamps.bHigh, RepeaterLamps.bHigh, bSnap);
	Lens(RepeaterLow, ArrowOffMeshAsset, ArrowOnMeshAsset, Lamps.bLow, RepeaterLamps.bLow, bSnap);
	RepeaterLamps = Lamps;
}

// ---------------------------------------------------------------------------------------------------------------------
// Local gunner

void APillboxTurret::SetLocalAim(APlayerController* PC, const FRotator& ControlRotation)
{
	if (!PC)
	{
		return;
	}
	// The camera in the turret frame (yaw 0 = the nose), pitch to the seat's limits
	const FRotator Local = (GetActorQuat().Inverse() * ControlRotation.Quaternion()).Rotator();
	LocalYawDeg = FMath::Fmod(Local.Yaw + 360.0f, 360.0f);
	LocalPitchDeg = FMath::Clamp(Local.Pitch, GunnerSeat ? GunnerSeat->GetPitchMinDeg() : -5.0f, GunnerSeat ? GunnerSeat->GetPitchMaxDeg() : 85.0f);
	bLocalAimActive = true;

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const uint16 YawQ = FPillboxAimNet::QuantizeYaw(LocalYawDeg);
	const uint16 PitchQ = FPillboxAimNet::QuantizePitch(LocalPitchDeg);
	if (Now < NextAimSendTime || (YawQ == LastSentYawQ && PitchQ == LastSentPitchQ))
	{
		return;
	}
	NextAimSendTime = Now + 1.0 / FMath::Max(AimSendHz, 1.0f);
	LastSentYawQ = YawQ;
	LastSentPitchQ = PitchQ;
	if (HasAuthority())
	{
		ServerReceiveAim(PC, YawQ, PitchQ);
	}
	else if (AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC))
	{
		TTMPC->ServerPillboxAim(YawQ, PitchQ);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// IUseInteractable (the pull cord)

FText APillboxTurret::GetUsePrompt() const
{
	return LOCTEXT("PromptMan", "Man the Rock-Buster");
}

FText APillboxTurret::GetUsePromptFor(const APlayerController* User) const
{
	return GunnerSeat ? GunnerSeat->GetUsePromptFor(User) : GetUsePrompt();
}

bool APillboxTurret::CanUse(const APlayerController* User) const
{
	// Shown to everyone while fitted: a taken seat is refused with its line ("Rock-Buster occupied")
	return bShownFitted && GunnerSeat && User && User->GetPawn();
}

bool APillboxTurret::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!bShownFitted || !GunnerSeat)
	{
		OutRefusal = LOCTEXT("RefuseNotFitted", "[Ship] No Rock-Buster fitted.");
		return false;
	}
	if (bManPending)
	{
		OutRefusal = LOCTEXT("RefuseClimbing", "[Ship] Rock-Buster occupied: someone is climbing up.");
		return false;
	}
	return GunnerSeat->CanStartUse(User, OutRefusal);
}

void APillboxTurret::OnUseCompleted(APlayerController* User)
{
	if (!HasAuthority() || !User || !GunnerSeat)
	{
		return;
	}
	if (GunnerSeat->GetSeatedPawn() && GunnerSeat->GetSeatedPawn() == User->GetPawn())
	{
		GunnerSeat->ServerLeave(TEXT("used the cord"));
		return;
	}
	FText Refusal;
	if (!ServerMan(User, Refusal) && !Refusal.IsEmpty())
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s (to %s)"), *Refusal.ToString(), *GetNameSafe(User->PlayerState.Get()));
		User->ClientMessage(Refusal.ToString());
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Server

bool APillboxTurret::ServerMan(APlayerController* User, FText& OutRefusal)
{
	if (!HasAuthority() || !User)
	{
		return false;
	}
	if (!CanStartUse(User, OutRefusal))
	{
		return false;
	}
	bManPending = true;
	SetLadderDown(true);
	LadderRollUpAt = -1.0;
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s pulls the cord: the ladder drops."), *TTMPillboxLocal::PillboxPlayerName(User->GetPawn()));
	const TWeakObjectPtr<APlayerController> WeakUser(User);
	if (LadderDropSeconds <= 0.0f)
	{
		ServerFinishMan(WeakUser);
	}
	else
	{
		GetWorld()->GetTimerManager().SetTimer(ManTimer, FTimerDelegate::CreateUObject(this, &APillboxTurret::ServerFinishMan, WeakUser), LadderDropSeconds, false);
	}
	return true;
}

void APillboxTurret::ServerFinishMan(TWeakObjectPtr<APlayerController> User)
{
	bManPending = false;
	APlayerController* PC = User.Get();
	if (!PC || !GunnerSeat || !bShownFitted)
	{
		return;
	}
	FText Refusal;
	if (!GunnerSeat->ServerSit(PC, Refusal))
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Seat refused: %s"), *Refusal.ToString());
		if (!Refusal.IsEmpty())
		{
			PC->ClientMessage(Refusal.ToString());
		}
		return;
	}
	// The aim starts where the gunner's camera starts (straight ahead, a little up)
	Aim.YawQ = FPillboxAimNet::QuantizeYaw(0.0f);
	Aim.PitchQ = FPillboxAimNet::QuantizePitch(10.0f);
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s mans the Rock-Buster."), *TTMPillboxLocal::PillboxPlayerName(PC->GetPawn()));
	ForceNetUpdate();
}

void APillboxTurret::ServerDropGunner(const TCHAR* Why)
{
	if (!HasAuthority())
	{
		return;
	}
	if (bManPending)
	{
		GetWorld()->GetTimerManager().ClearTimer(ManTimer);
		bManPending = false;
	}
	if (GunnerSeat && GunnerSeat->GetSeatedPawn())
	{
		GunnerSeat->ServerLeave(Why, true);
	}
}

void APillboxTurret::ServerReceiveAim(APlayerController* PC, uint16 YawQ, uint16 PitchQ)
{
	if (!HasAuthority() || !PC || !GunnerSeat || !PC->GetPawn() || GunnerSeat->GetSeatedPawn() != PC->GetPawn())
	{
		return;
	}
	FPillboxAimNet Clamped;
	Clamped.YawQ = YawQ;
	Clamped.PitchQ = PitchQ;
	Clamped.PitchQ = FPillboxAimNet::QuantizePitch(FMath::Clamp(Clamped.GetPitchDeg(), GunnerSeat->GetPitchMinDeg(), GunnerSeat->GetPitchMaxDeg()));
	if (Clamped.YawQ != Aim.YawQ || Clamped.PitchQ != Aim.PitchQ)
	{
		Aim = Clamped;
	}
}

void APillboxTurret::SetLadderDown(bool bDown)
{
	if (bLadderDown != bDown)
	{
		bLadderDown = bDown;
		ForceNetUpdate();
	}
}

void APillboxTurret::ServerWatchSeat()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bOccupied = GetGunner() != nullptr;

	// The part went away (Force off, a return before the gate): the gunner comes down first
	if (bOccupied && bFitSeen && !bShownFitted)
	{
		ServerDropGunner(TEXT("the Rock-Buster was removed"));
	}

	if (bOccupied)
	{
		SetLadderDown(true);
		LadderRollUpAt = -1.0;
	}
	else if (bLadderDown && !bManPending)
	{
		if (LadderRollUpAt < 0.0)
		{
			LadderRollUpAt = Now + LadderRollUpSeconds;
		}
		else if (Now >= LadderRollUpAt)
		{
			LadderRollUpAt = -1.0;
			SetLadderDown(false);
			UE_LOG(LogPillbox, Log, TEXT("[Pillbox] The ladder rolls up."));
		}
	}
	if (bServerSeatWasOccupied && !bOccupied)
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] The gunner seat is free."));
	}
	bServerSeatWasOccupied = bOccupied;
}

void APillboxTurret::HandleMissionStarted(EMissionRunType RunType)
{
	ServerDropGunner(TEXT("a new mission (restart)"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug

void APillboxTurret::RunServerCommand(APlayerController* PC, const FString& Args, TArray<FString>& OutLines)
{
#if !UE_BUILD_SHIPPING
	APillboxTurret* Turret = Get(PC);
	if (!PC || !PC->HasAuthority())
	{
		return;
	}
	if (!Turret)
	{
		OutLines.Add(TEXT("no APillboxTurret in this level."));
		return;
	}
	TArray<FString> Words;
	Args.TrimStartAndEnd().ParseIntoArrayWS(Words);
	const FString First = Words.Num() > 0 ? Words[0].ToLower() : FString(TEXT("status"));
	if (First == TEXT("man"))
	{
		FText Refusal;
		const bool bOk = Turret->ServerMan(PC, Refusal);
		OutLines.Add(bOk ? TEXT("man: the ladder drops.") : FString::Printf(TEXT("man refused: %s"), *Refusal.ToString()));
	}
	else if (First == TEXT("drop"))
	{
		const bool bHad = Turret->GetGunner() != nullptr;
		Turret->ServerDropGunner(TEXT("Pillbox drop (debug)"));
		OutLines.Add(bHad ? TEXT("drop: the gunner is down.") : TEXT("drop: nobody on the gun."));
	}
	else
	{
		OutLines.Add(FString::Printf(TEXT("Status: %s"), *Turret->DescribeState()));
	}
#endif
}

void APillboxTurret::SetMeasure(const UObject* WorldContextObject, bool bOn)
{
	TTMPillboxLocal::FPillboxMeasureState& M = TTMPillboxLocal::PillboxMeasure();
	if (M.bOn && !bOn)
	{
		TTMPillboxLocal::PillboxMeasureFlush(TEXT("PillboxMeasure off"));
	}
	M.bOn = bOn;
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] PillboxMeasure %s."), bOn ? TEXT("on") : TEXT("off"));
}

bool APillboxTurret::IsMeasureOn()
{
	return TTMPillboxLocal::PillboxMeasure().bOn;
}

void APillboxTurret::TickMeasure(float DeltaSeconds)
{
	using namespace TTMPillboxLocal;
	FPillboxMeasureState& M = PillboxMeasure();
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this);
	if (!Field || !Exterior)
	{
		return;
	}
	if (Field->GetFieldState() != EAsteroidFieldState::Active)
	{
		if (M.WakeTime >= 0.0)
		{
			PillboxMeasureFlush(TEXT("the field passed"));
		}
		return;
	}
	const double RenderTime = Field->GetRenderServerTime();
	if (M.WakeTime < 0.0 || !FMath::IsNearlyEqual(M.WakeTime, Field->GetNetState().WakeServerTime))
	{
		if (M.WakeTime >= 0.0)
		{
			PillboxMeasureFlush(TEXT("a new field"));
		}
		M.WakeTime = Field->GetNetState().WakeServerTime;
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] MWAKE wake=%.2f"), M.WakeTime);
	}

	AAsteroidFieldActor* DrawActor = nullptr;
	for (TActorIterator<AAsteroidFieldActor> It(GetWorld()); It; ++It)
	{
		DrawActor = *It;
		break;
	}
	FAsteroidShipPose Pose;
	const bool bPose = Field->GetRenderShipPose(Pose);
	const float Scale = Exterior->GetNavToWorldScale();
	const FTransform Pivot = Exterior->GetShipPivotTransform();
	const FVector Eye = GetActorTransform().TransformPosition(PillboxEyeLocal(CollarMesh, BubbleMesh));

	// The screen: the local camera's horizontal FOV at 16:9, 1080 rows
	float HFovDeg = 90.0f;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
	{
		HFovDeg = PC->PlayerCameraManager->GetFOVAngle();
	}
	const float VFovRad = 2.0f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HFovDeg) * 0.5f) * 9.0f / 16.0f);

	TArray<FAsteroidRadarContact> Contacts;
	Field->GetRadarContacts(Contacts, 2500.0f, 800.0f, 1500.0f);
	TSet<int32> Seen;
	const float Dt = FMath::Max(DeltaSeconds, 1e-4f);
	for (const FAsteroidRadarContact& Contact : Contacts)
	{
		if (Contact.Kind != EAsteroidRockKind::Crosser)
		{
			continue;
		}
		Seen.Add(Contact.RockIndex);
		FPillboxMeasureRock& Rock = M.Rocks.FindOrAdd(Contact.RockIndex);
		if (Rock.Index == INDEX_NONE)
		{
			Rock.Index = Contact.RockIndex;
			Rock.Size = Contact.Size;
			Rock.FirstSeen = RenderTime;
		}
		Rock.LastSeen = RenderTime;

		const FVector TrueWorld = Pivot.TransformPosition(Contact.ShipFrameM * Scale);
		FVector DrawnWorld = TrueWorld;
		float DrawScale = 1.0f;
		if (DrawActor && bPose)
		{
			DrawActor->NavToWorld(Pose, Contact.NavPositionM, Contact.RadiusM, DrawnWorld, DrawScale);
		}
		const float TrueDistM = (TrueWorld - Eye).Size() / Scale;
		const FVector TrueDir = (TrueWorld - Eye).GetSafeNormal();
		const FVector DrawnDir = (DrawnWorld - Eye).GetSafeNormal();
		const float DrawnDistCm = FMath::Max((DrawnWorld - Eye).Size(), 1.0f);

		for (int32 Band = 0; Band < 3; ++Band)
		{
			if (TrueDistM <= PillboxMeasureRanges[Band])
			{
				Rock.InRange[Band] += Dt;
				if (Rock.Px[Band] < 0.0f)
				{
					const float DrawnRadiusCm = Contact.RadiusM * Scale * DrawScale;
					Rock.Px[Band] = 1080.0f * 2.0f * FMath::Atan(DrawnRadiusCm / DrawnDistCm) / VFovRad;
					Rock.PxTrue[Band] = 1080.0f * 2.0f * FMath::Atan(Contact.RadiusM / FMath::Max(TrueDistM, 0.01f)) / VFovRad;
				}
			}
			if (TrueDistM <= PillboxMeasureErrRanges[Band] && Rock.AngleErr[Band] < 0.0f)
			{
				Rock.AngleErr[Band] = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(TrueDir, DrawnDir), -1.0f, 1.0f)));
			}
		}
		// M4: the drawn rock's angular speed seen from the dome (inside 600 m, where it matters)
		if (!Rock.LastDir.IsNearlyZero() && TrueDistM < 600.0f)
		{
			const float Deg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Rock.LastDir, DrawnDir), -1.0f, 1.0f)));
			Rock.TopDegS = FMath::Max(Rock.TopDegS, Deg / Dt);
		}
		Rock.LastDir = DrawnDir;

		// M5: the gun's blind zone (below -5 deg, or the aft collar below +14) while it closes inside 450 m
		const FVector TurretDir = GetActorTransform().InverseTransformVectorNoScale(DrawnDir);
		const FRotator DirRot = TurretDir.Rotation();
		const float YawDeg = FMath::Fmod(DirRot.Yaw + 360.0f, 360.0f);
		if (TrueDistM <= 450.0f && Contact.TimeToClosestS > 0.0f && DirRot.Pitch < GetBarrelPitchFloorDeg(YawDeg))
		{
			Rock.bBlind = true;
		}
		// M1: the contact moment (the prediction's time to contact runs out)
		if (Rock.ContactAt < 0.0 && Contact.TimeToContactS >= 0.0f && Contact.TimeToContactS <= Dt * 1.5f)
		{
			Rock.ContactAt = RenderTime + Contact.TimeToContactS;
		}
	}

	// A crosser gone from the list (spent on the hull, or behind) is done: its line
	TArray<int32> Gone;
	for (const TPair<int32, FPillboxMeasureRock>& Pair : M.Rocks)
	{
		if (!Seen.Contains(Pair.Key) && RenderTime - Pair.Value.LastSeen > 0.5)
		{
			Gone.Add(Pair.Key);
		}
	}
	for (const int32 Index : Gone)
	{
		PillboxMeasureEmit(M.Rocks[Index]);
		M.Rocks.Remove(Index);
	}
}

#undef LOCTEXT_NAMESPACE
