// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxTurret.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PillboxGun.h"
#include "Flight/PillboxGunFeedback.h"
#include "Company/RewardsTuning.h"
#include "Company/CompanyComponent.h"
#include "Payout/PayoutComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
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
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Vitals/VitalsFx.h"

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


	/** Watchers keep this much of the aim's history (s of the gunner's clock), and a late joiner's first aim within this
	 *  long of the turret's BeginPlay snaps the look (s). */
	constexpr double PillboxAimHistorySeconds = 3.0;
	constexpr double PillboxAimJoinSnapSeconds = 3.0;
	/** Aim stamps are 16-bit ms (a 65.5 s wrap): after a quiet longer than this the next aim is taken as new. */
	constexpr double PillboxAimStampGapSeconds = 30.0;
	/** Extrapolation uses the last two samples only when they were sent this close together (s): a rest resend after a
	 *  pause is not a velocity. */
	constexpr double PillboxAimVelocityGapSeconds = 0.2;

	/** The bubble's seat point for the gunner's pelvis (Docs/Art/Pillbox_Brief.md, the seat pan). */
	const FName PillboxSocketSeatPose(TEXT("SeatPose"));

#if !UE_BUILD_SHIPPING
	/** Live tuning of the gunner's space exposure (EV100); this sentinel or lower = the turret's SpaceExposureEV100. */
	constexpr float PillboxSpaceEVUnset = -99.0f;
	float GPillboxSpaceEV = PillboxSpaceEVUnset;
	FAutoConsoleVariableRef CVarPillboxSpaceEV(TEXT("ttm.Pillbox.SpaceEV"), GPillboxSpaceEV,
		TEXT("The seated Rock-Buster gunner's fixed exposure in space (EV100, Min = Max). -99 = the turret's SpaceExposureEV100."));
#endif

	/** Real time on this machine (s): the aim's stamps and arrivals (never paused or dilated). */
	double PillboxRealNow(const UWorld* World)
	{
		return World ? World->GetRealTimeSeconds() : FPlatformTime::Seconds();
	}

#if !UE_BUILD_SHIPPING
	/** Test (ttm.PillboxTest aim): the gunner drops its next N aim sends, as lost packets. */
	int32 GPillboxTestDropAimSends = 0;
	FAutoConsoleVariableRef CVarPillboxTestDropAimSends(TEXT("ttm.Pillbox.TestDropAimSends"), GPillboxTestDropAimSends,
		TEXT("Test: the local gunner drops its next N pillbox aim sends (as lost packets)."));

	/** Test and shots: the repeater shows these lamps whatever the scope says (bits: 1 ROCK, 2 COLLISION, 4 left, 8 right,
	 *  16 high, 32 low; 0 = the scope's own). */
	int32 GPillboxTestRepeaterLamps = 0;
	FAutoConsoleVariableRef CVarPillboxTestRepeaterLamps(TEXT("ttm.Pillbox.TestRepeaterLamps"), GPillboxTestRepeaterLamps,
		TEXT("Test: the pillbox repeater lamps forced on (bits 1 ROCK, 2 COLLISION, 4 left, 8 right, 16 high, 32 low; 0 = off)."));
#endif

	/** The level's parts the fitted pillbox replaces. */
	const TCHAR* const PillboxCapMeshName = TEXT("SM_ShipExt_PillboxCap");
	const TCHAR* const PillboxHatchMeshName = TEXT("SM_Cabin_CeilingHatch");

	/** The Fit-Out puff's size at the collar and at the hatch. */
	constexpr float PillboxPuffScale = 1.5f;
	/** The Rock-Buster's own fit puff (/Game/Art/FirstPlayable/FX, cooked), scale 1, when it is imported. */
	const TCHAR* const PillboxFitPuffName = TEXT("NS_PillboxFitPuff");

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

	/** PillboxMeasure (local): one crosser's numbers.
	 *  M1  InRange: seconds within 450 / 300 / 150 m (true distance from GunnerEye) while it closes (receding time is not
	 *      shooting time).
	 *  M2  AngleErr: the drawn rock's direction from GunnerEye against its true direction from GunnerEye (the true nav
	 *      position at its true distance), at 450 / 150 / 50 m. FrameErr: the same two seen from the ship's pivot (the
	 *      compression's origin): 0 if the frames agree, so AngleErr is all eye parallax. ParallaxPred: the parallax the
	 *      pivot-eye offset predicts there (|offset across the ray| x (1 / drawn - 1 / true distance)).
	 *  M3  Px / PxTrue: the drawn and the true radius on a 1080-row screen at the local camera's FOV.
	 *  M4  Top: the drawn direction's angular speed from GunnerEye over windows of at least PillboxMeasureRateWindowS (one
	 *      frame's step is noise), by true distance band: 150-450 m, 50-150 m, under 50 m (the pass itself, not a shot
	 *      anyone tracks). Over120S: seconds faster than the bubble's 120 deg/s inside 50-450 m.
	 *  M5  bBlind: ever below the gun's floor (-5, the aft collar +14) within 450 m while it closes (the spec's wording);
	 *      ShootableS: seconds above the floor within 450 m while it closes; under 0.5 s counts as unshootable. */
	struct FPillboxMeasureRock
	{
		int32 Index = INDEX_NONE;
		EAsteroidRockSize Size = EAsteroidRockSize::Small;
		double FirstSeen = 0.0;
		double ContactAt = -1.0;
		double LastSeen = 0.0;
		float InRange[3] = { 0.0f, 0.0f, 0.0f };		// 450 / 300 / 150 m, closing
		float AngleErr[3] = { -1.0f, -1.0f, -1.0f };	// at 450 / 150 / 50 m
		float FrameErr[3] = { -1.0f, -1.0f, -1.0f };
		float ParallaxPred[3] = { -1.0f, -1.0f, -1.0f };
		float DrawnDistM[3] = { -1.0f, -1.0f, -1.0f };
		float Px[3] = { -1.0f, -1.0f, -1.0f };			// at 450 / 300 / 150 m (drawn)
		float PxTrue[3] = { -1.0f, -1.0f, -1.0f };
		float TopFar = 0.0f;		// 150-450 m
		float TopMid = 0.0f;		// 50-150 m
		float TopNear = 0.0f;		// under 50 m
		float Over120S = 0.0f;
		float ShootableS = 0.0f;
		float MinTrueDistM = UE_BIG_NUMBER;
		/** The drawn direction a moment ago (for the windowed rate). */
		double RateFromTime = -1.0;
		FVector RateFromDir = FVector::ZeroVector;
		bool bBlind = false;
	};

	/** M4's window (s): the angle the drawn direction turned over at least this long, divided by the time. */
	constexpr double PillboxMeasureRateWindowS = 0.1;
	/** M5: a crosser shootable for less than this inside 450 m before it passes is unshootable (s). */
	constexpr float PillboxMeasureShootableMinS = 0.5f;

	struct FPillboxMeasureState
	{
		bool bOn = false;
		double WakeTime = -1.0;
		TMap<int32, FPillboxMeasureRock> Rocks;
		int32 Done = 0;
		int32 DoneBlind = 0;
		int32 DoneHit = 0;
		int32 DoneUnshootable = 0;
		int32 DoneOver120 = 0;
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
		const bool bUnshootable = Rock.ShootableS < PillboxMeasureShootableMinS;
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] MROCK rock=%d size=%s hit=%d wake_to_contact=%s in450=%.2f in300=%.2f in150=%.2f err450=%s err150=%s err50=%s frame450=%s frame150=%s frame50=%s pred450=%s pred150=%s pred50=%s drawn450=%s drawn150=%s drawn50=%s px450=%s px300=%s px150=%s truepx450=%s truepx300=%s truepx150=%s top_far=%.1f top_mid=%.1f top_near=%.1f over120=%.2f min_dist=%.1f shootable=%.2f unshoot=%d blind=%d"),
			Rock.Index, SizeText, Rock.ContactAt >= 0.0 ? 1 : 0, *PillboxMeasureNum(WakeToContact), Rock.InRange[0], Rock.InRange[1], Rock.InRange[2],
			*PillboxMeasureNum(Rock.AngleErr[0]), *PillboxMeasureNum(Rock.AngleErr[1]), *PillboxMeasureNum(Rock.AngleErr[2]),
			*PillboxMeasureNum(Rock.FrameErr[0]), *PillboxMeasureNum(Rock.FrameErr[1]), *PillboxMeasureNum(Rock.FrameErr[2]),
			*PillboxMeasureNum(Rock.ParallaxPred[0]), *PillboxMeasureNum(Rock.ParallaxPred[1]), *PillboxMeasureNum(Rock.ParallaxPred[2]),
			*PillboxMeasureNum(Rock.DrawnDistM[0]), *PillboxMeasureNum(Rock.DrawnDistM[1]), *PillboxMeasureNum(Rock.DrawnDistM[2]),
			*PillboxMeasureNum(Rock.Px[0]), *PillboxMeasureNum(Rock.Px[1]), *PillboxMeasureNum(Rock.Px[2]),
			*PillboxMeasureNum(Rock.PxTrue[0]), *PillboxMeasureNum(Rock.PxTrue[1]), *PillboxMeasureNum(Rock.PxTrue[2]),
			Rock.TopFar, Rock.TopMid, Rock.TopNear, Rock.Over120S, Rock.MinTrueDistM < UE_BIG_NUMBER ? Rock.MinTrueDistM : -1.0f, Rock.ShootableS,
			bUnshootable ? 1 : 0, Rock.bBlind ? 1 : 0);
		++M.Done;
		M.DoneBlind += Rock.bBlind ? 1 : 0;
		M.DoneHit += Rock.ContactAt >= 0.0 ? 1 : 0;
		M.DoneUnshootable += bUnshootable ? 1 : 0;
		M.DoneOver120 += Rock.Over120S > 0.0f ? 1 : 0;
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
			UE_LOG(LogPillbox, Log, TEXT("[Pillbox] MFIELD crossers=%d hit=%d blind=%d blind_share=%.2f unshootable=%d over120=%d (%s)"), M.Done, M.DoneHit, M.DoneBlind,
				static_cast<float>(M.DoneBlind) / static_cast<float>(M.Done), M.DoneUnshootable, M.DoneOver120, Why);
		}
		M.Done = M.DoneBlind = M.DoneHit = M.DoneUnshootable = M.DoneOver120 = 0;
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
	// The dome's collision on a copy that never turns (the bubble's own hull is round, so turning moves nothing, but a
	// turning component is a moving base: a pawn standing on the crown would be carried round with the aim)
	BubbleCollision = MakeMesh(TEXT("BubbleCollision"), CollarMesh);
	BubbleCollision->SetVisibility(false);
	BubbleCollision->SetCastShadow(false);
	BarrelLeft = MakeMesh(TEXT("BarrelLeft"), BubbleMesh);
	BarrelRight = MakeMesh(TEXT("BarrelRight"), BubbleMesh);
	NeedleMesh = MakeMesh(TEXT("NeedleMesh"), BubbleMesh);
	SafeLamp = MakeMesh(TEXT("SafeLamp"), BubbleMesh);
	HotLamp = MakeMesh(TEXT("HotLamp"), BubbleMesh);
	Gun = CreateDefaultSubobject<UPillboxGunComponent>(TEXT("Gun"));
	Feedback = CreateDefaultSubobject<UPillboxGunFeedbackComponent>(TEXT("GunFeedback"));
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
	RepeaterBandMeshAsset = Kit(TEXT("SM_Pillbox_BandRepeater"));
	RepeaterBarMeshAsset = Kit(TEXT("SM_FlightDeck_ThreatBar"));
	BandRockOffMeshAsset = Kit(TEXT("SM_Pillbox_RockLamp_Off"));
	BandRockOnMeshAsset = Kit(TEXT("SM_Pillbox_RockLamp_On"));
	BandCollisionOffMeshAsset = Kit(TEXT("SM_Pillbox_CollisionLamp_Off"));
	BandCollisionOnMeshAsset = Kit(TEXT("SM_Pillbox_CollisionLamp_On"));
	BandArrowOffMeshAsset = Kit(TEXT("SM_Pillbox_ThreatArrow_Off"));
	BandArrowOnMeshAsset = Kit(TEXT("SM_Pillbox_ThreatArrow_On"));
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
	DOREPLIFETIME(APillboxTurret, ServerTuning);
}

// ---- Pillbox P2 (gameplay-coder): the Pillbox.* rows ----

bool FPillboxGunTuningNet::Matches(const FPillboxGunTuningNet& Other) const
{
	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 1.0e-4f); };
	return Near(BoltsPerSecond, Other.BoltsPerSecond) && Near(BoltSpeedMs, Other.BoltSpeedMs) && Near(BoltRangeM, Other.BoltRangeM)
		&& Near(AimHelpM, Other.AimHelpM) && MediumHits == Other.MediumHits && Near(HeatPerBolt, Other.HeatPerBolt)
		&& Near(CoolPerSecond, Other.CoolPerSecond) && Near(CoolDelaySeconds, Other.CoolDelaySeconds)
		&& Near(OverheatLockSeconds, Other.OverheatLockSeconds) && Near(HeatAfterLock, Other.HeatAfterLock)
		&& Near(RewindMaxSeconds, Other.RewindMaxSeconds) && Near(SplitSpeedMs, Other.SplitSpeedMs) && Near(FragmentOffsetM, Other.FragmentOffsetM);
}

FString FPillboxGunTuningNet::Describe() const
{
	return FString::Printf(TEXT("bolts %.2f/s %.0f m/s %.0f m help %.2f m medium %d | heat %.3f cool %.2f/s after %.2f s lock %.1f s to %.2f | rewind %.2f s | split %.1f m/s offset %.1f m"),
		BoltsPerSecond, BoltSpeedMs, BoltRangeM, AimHelpM, MediumHits, HeatPerBolt, CoolPerSecond, CoolDelaySeconds,
		OverheatLockSeconds, HeatAfterLock, RewindMaxSeconds, SplitSpeedMs, FragmentOffsetM);
}

void APillboxTurret::LoadTuning()
{
	// The components' own defaults first (they ARE the CSV's values), then any row the table has
	FPillboxGunTuningNet T;
	const UAsteroidFieldComponent* FieldDefaults = GetDefault<UAsteroidFieldComponent>();
	if (Gun)
	{
		T.BoltsPerSecond = Gun->BoltsPerSecond;
		T.BoltSpeedMs = Gun->BoltSpeedMs;
		T.BoltRangeM = Gun->BoltRangeM;
		T.AimHelpM = Gun->AimHelpM;
		T.MediumHits = Gun->MediumHits;
		T.HeatPerBolt = Gun->HeatPerBolt;
		T.CoolPerSecond = Gun->CoolPerSecond;
		T.CoolDelaySeconds = Gun->CoolDelaySeconds;
		T.OverheatLockSeconds = Gun->OverheatLockSeconds;
		T.HeatAfterLock = Gun->HeatAfterLock;
		T.RewindMaxSeconds = Gun->RewindMaxSeconds;
	}
	T.SplitSpeedMs = FieldDefaults ? FieldDefaults->PillboxSplitSpeedMs : 10.0f;
	T.FragmentOffsetM = FieldDefaults ? FieldDefaults->PillboxFragmentOffsetM : 2.0f;
	auto Row = [](const TCHAR* Name, float& InOut, float Min)
	{
		float Value = 0.0f;
		if (TTMRewardsTuning::Find(FName(Name), Value))
		{
			InOut = FMath::Max(Value, Min);
		}
	};
	Row(TEXT("Pillbox.BoltsPerSecond"), T.BoltsPerSecond, 0.5f);
	Row(TEXT("Pillbox.BoltSpeedMs"), T.BoltSpeedMs, 50.0f);
	Row(TEXT("Pillbox.BoltRangeM"), T.BoltRangeM, 50.0f);
	Row(TEXT("Pillbox.AimHelpM"), T.AimHelpM, 0.0f);
	float Medium = static_cast<float>(T.MediumHits);
	Row(TEXT("Pillbox.MediumHits"), Medium, 1.0f);
	T.MediumHits = FMath::Max(1, FMath::RoundToInt(Medium));
	Row(TEXT("Pillbox.HeatPerBolt"), T.HeatPerBolt, 0.0f);
	Row(TEXT("Pillbox.CoolPerSecond"), T.CoolPerSecond, 0.0f);
	Row(TEXT("Pillbox.CoolDelaySeconds"), T.CoolDelaySeconds, 0.0f);
	Row(TEXT("Pillbox.OverheatLockSeconds"), T.OverheatLockSeconds, 0.0f);
	Row(TEXT("Pillbox.HeatAfterLock"), T.HeatAfterLock, 0.0f);
	Row(TEXT("Pillbox.RewindMaxSeconds"), T.RewindMaxSeconds, 0.05f);
	Row(TEXT("Pillbox.SplitSpeedMs"), T.SplitSpeedMs, 0.0f);
	Row(TEXT("Pillbox.FragmentOffsetM"), T.FragmentOffsetM, 0.0f);
	T.HeatAfterLock = FMath::Clamp(T.HeatAfterLock, 0.0f, 1.0f);
	T.bValid = true;
	LocalTuning = T;
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Tuning (%s, %s): %s"), *TTMRewardsTuning::GetSourceName(),
		HasAuthority() ? TEXT("server") : TEXT("client"), *T.Describe());
	// A client that already has the server's copy keeps it
	const FPillboxGunTuningNet& Use = (!HasAuthority() && ServerTuning.bValid) ? ServerTuning : LocalTuning;
	ApplyTuning(Use);
	if (HasAuthority())
	{
		ServerTuning = LocalTuning;
		ForceNetUpdate();
	}
}

void APillboxTurret::ApplyTuning(const FPillboxGunTuningNet& T)
{
	if (!T.bValid)
	{
		return;
	}
	if (Gun)
	{
		Gun->BoltsPerSecond = T.BoltsPerSecond;
		Gun->BoltSpeedMs = T.BoltSpeedMs;
		Gun->BoltRangeM = T.BoltRangeM;
		Gun->AimHelpM = T.AimHelpM;
		Gun->MediumHits = T.MediumHits;
		Gun->HeatPerBolt = T.HeatPerBolt;
		Gun->CoolPerSecond = T.CoolPerSecond;
		Gun->CoolDelaySeconds = T.CoolDelaySeconds;
		Gun->OverheatLockSeconds = T.OverheatLockSeconds;
		Gun->HeatAfterLock = T.HeatAfterLock;
		Gun->RewindMaxSeconds = T.RewindMaxSeconds;
	}
	bTuningOnField = false;
	if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
	{
		Field->PillboxSplitSpeedMs = T.SplitSpeedMs;
		Field->PillboxFragmentOffsetM = T.FragmentOffsetM;
		bTuningOnField = true;
	}
}

void APillboxTurret::OnRep_ServerTuning()
{
	if (!ServerTuning.bValid)
	{
		return;
	}
	if (LocalTuning.bValid && !LocalTuning.Matches(ServerTuning))
	{
		UE_LOG(LogPillbox, Warning, TEXT("[Pillbox] This client's Pillbox tuning differs from the server's: the server's is used.\n  here:   %s\n  server: %s"),
			*LocalTuning.Describe(), *ServerTuning.Describe());
	}
	ApplyTuning(ServerTuning);
}

const FPillboxGunTuningNet& APillboxTurret::GetTuningInUse() const
{
	return (!HasAuthority() && ServerTuning.bValid) ? ServerTuning : LocalTuning;
}

FTransform APillboxTurret::GetSteamVentWorld() const
{
	static const FName SteamVentSocket(TEXT("SteamVent"));
	if (CollarMesh && CollarMesh->DoesSocketExist(SteamVentSocket))
	{
		return CollarMesh->GetSocketTransform(SteamVentSocket, RTS_World);
	}
	// No socket: under the collar, pointing down into the cabin
	return FTransform(GetActorQuat() * FRotator(-90.0f, 0.0f, 0.0f).Quaternion(), GetActorTransform().TransformPosition(FVector(0.0f, 60.0f, -40.0f)));
}

FVector APillboxTurret::GetNeedleWorld() const
{
	return NeedleMesh ? NeedleMesh->GetComponentLocation() : GetActorLocation();
}

void APillboxTurret::UpdateGunLook(float DeltaSeconds, bool bSnap)
{
	// Any side: the needle on the heat this machine shows (the gunner's own prediction, the server's for everyone else)
	const float Heat = Gun ? FMath::Clamp(Gun->GetHeat01(), 0.0f, 1.0f) : 0.0f;
	const float Target = FMath::Lerp(NeedleColdDeg, NeedleHotDeg, Heat);
	ShownNeedleDeg = bSnap ? Target : FMath::FInterpConstantTo(ShownNeedleDeg, Target, FMath::Max(DeltaSeconds, 0.0f), NeedleSwingDegS);
	if (NeedleMesh)
	{
		NeedleMesh->SetRelativeRotation(FRotator(0.0f, ShownNeedleDeg, 0.0f));
	}
	// The lamps: SAFE green while the gun won't fire, HOT red through the lock
	const bool bSafe = !Gun || !Gun->IsArmed();
	const bool bHot = Gun && Gun->IsOverheated();
	if (bSafe != bSafeLampLit || bSnap)
	{
		bSafeLampLit = bSafe;
		if (SafeLamp)
		{
			if (UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(bSafe ? SafeOnMeshAsset : SafeOffMeshAsset))
			{
				SafeLamp->SetStaticMesh(Mesh);
			}
		}
	}
	if (bHot != bHotLampLit || bSnap)
	{
		bHotLampLit = bHot;
		if (HotLamp)
		{
			if (UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(bHot ? HotOnMeshAsset : HotOffMeshAsset))
			{
				HotLamp->SetStaticMesh(Mesh);
			}
		}
	}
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
	BeginPlayRealS = TTMPillboxLocal::PillboxRealNow(GetWorld());
	ApplyMeshes();
	ApplyFitted(false, false);
	LoadTuning();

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
			// SetStaticMesh moves the sockets but not what hangs on them (Docs/Gotchas.md): refresh the children now
			Mesh->UpdateChildTransforms(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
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
		// Re-attaching to the same parent and socket and setting the same relative transform both do nothing, so a
		// parent whose mesh changed since (ThreatBar to the band strip) would leave the child where the old socket was
		Child->UpdateComponentToWorld(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
	};

	Put(CollarMesh, CollarMeshAsset);
	Put(BubbleMesh, BubbleMeshAsset);
	Put(BubbleCollision, BubbleMeshAsset);
	Put(BarrelLeft, BarrelMeshAsset);
	Put(BarrelRight, BarrelMeshAsset);
	Put(NeedleMesh, NeedleMeshAsset);
	Put(SafeLamp, bSafeLampLit ? SafeOnMeshAsset : SafeOffMeshAsset);
	Put(HotLamp, bHotLampLit ? HotOnMeshAsset : HotOffMeshAsset);
	Put(LadderMesh, bLadderShownDown ? LadderDownMeshAsset : LadderRolledMeshAsset);
	// The repeater: the dome band's strip once it is imported, else the cockpit's threat bar (same socket and lens names)
	UStaticMesh* BandStrip = RepeaterBar ? TTMFlightDeckAssets::LoadMeshIfPresent(RepeaterBandMeshAsset) : nullptr;
	if (RepeaterBar && (BandStrip != nullptr) != bRepeaterOnBand)
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s: the repeater goes on %s (it was on %s; begun play %s)."), *GetName(),
			BandStrip ? TEXT("the band strip") : TEXT("the cockpit threat bar"), *GetNameSafe(RepeaterBar->GetStaticMesh()), HasActorBegunPlay() ? TEXT("yes") : TEXT("no"));
	}
	bRepeaterOnBand = BandStrip != nullptr;
	Put(RepeaterBar, BandStrip ? RepeaterBandMeshAsset : RepeaterBarMeshAsset);
	// The lenses as last shown (dark until UpdateLook lights them), in the strip's own set on the band
	Put(RepeaterRock, GetRepeaterLensAsset(0, RepeaterLamps.bRock));
	Put(RepeaterCollision, GetRepeaterLensAsset(1, RepeaterLamps.bCollisionLit));
	Put(RepeaterLeft, GetRepeaterLensAsset(2, RepeaterLamps.bLeft));
	Put(RepeaterRight, GetRepeaterLensAsset(2, RepeaterLamps.bRight));
	Put(RepeaterHigh, GetRepeaterLensAsset(2, RepeaterLamps.bHigh));
	Put(RepeaterLow, GetRepeaterLensAsset(2, RepeaterLamps.bLow));

	On(BubbleMesh, CollarMesh, PillboxSocketBubble, PillboxBubbleFallback);
	On(BubbleCollision, CollarMesh, PillboxSocketBubble, PillboxBubbleFallback);
	On(LadderMesh, CollarMesh, PillboxSocketLadderTop, PillboxLadderTopFallback);
	On(BarrelLeft, BubbleMesh, PillboxSocketBarrelL, FVector(0.0f, -86.0f, 34.0f));
	On(BarrelRight, BubbleMesh, PillboxSocketBarrelR, FVector(0.0f, 86.0f, 34.0f));
	On(NeedleMesh, BubbleMesh, PillboxSocketNeedle, FVector(39.0f, 0.0f, 25.5f));
	On(SafeLamp, BubbleMesh, PillboxSocketSafe, FVector(38.8f, -10.0f, 25.0f));
	On(HotLamp, BubbleMesh, PillboxSocketHot, FVector(38.8f, 10.0f, 25.0f));
	if (bRepeaterOnBand)
	{
		// The band strip (pipeline-artist, Review 2): its own sockets, these offsets only if a socket is missing
		On(RepeaterBar, BubbleMesh, PillboxSocketRepeater, FVector(56.0f, 0.0f, 25.4f));
		On(RepeaterRock, RepeaterBar, PillboxSocketRock, FVector(0.0f, -12.5f, 0.0f));
		On(RepeaterCollision, RepeaterBar, PillboxSocketCollision, FVector(-0.23f, 0.0f, -0.5f));
		On(RepeaterLeft, RepeaterBar, PillboxSocketLeft, FVector(0.0f, -21.0f, 0.0f));
		On(RepeaterRight, RepeaterBar, PillboxSocketRight, FVector(0.0f, 21.0f, 0.0f));
		On(RepeaterHigh, RepeaterBar, PillboxSocketHigh, FVector(0.57f, 12.5f, 1.22f));
		On(RepeaterLow, RepeaterBar, PillboxSocketLow, FVector(-0.57f, 12.5f, -1.22f));
	}
	else
	{
		On(RepeaterBar, BubbleMesh, PillboxSocketRepeater, FVector(44.5f, 2.5f, 20.0f));
		On(RepeaterRock, RepeaterBar, PillboxSocketRock, FVector(0.0f, -7.5f, 2.0f));
		On(RepeaterCollision, RepeaterBar, PillboxSocketCollision, FVector(0.0f, 1.5f, 2.0f));
		On(RepeaterLeft, RepeaterBar, PillboxSocketLeft, FVector(0.0f, -14.5f, 2.0f));
		On(RepeaterRight, RepeaterBar, PillboxSocketRight, FVector(0.0f, 14.5f, 2.0f));
		On(RepeaterHigh, RepeaterBar, PillboxSocketHigh, FVector(0.0f, 9.5f, 3.5f));
		On(RepeaterLow, RepeaterBar, PillboxSocketLow, FVector(0.0f, 9.5f, 0.5f));
	}
	for (UStaticMeshComponent* RepeaterLens : { RepeaterRock.Get(), RepeaterCollision.Get(), RepeaterLeft.Get(), RepeaterRight.Get(), RepeaterHigh.Get(), RepeaterLow.Get() })
	{
		if (RepeaterLens)
		{
			RepeaterLens->SetRelativeScale3D(RepeaterLensScale);
		}
	}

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
	OutYawDeg = PlaybackYawDeg;
	OutPitchDeg = PlaybackPitchDeg;
}

void APillboxTurret::GetLatestAimDeg(float& OutYawDeg, float& OutPitchDeg) const
{
	OutYawDeg = Aim.GetYawDeg();
	OutPitchDeg = Aim.GetPitchDeg();
}

void APillboxTurret::DebugTakeAim(float YawDeg, float PitchDeg)
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority())
	{
		return;
	}
	const double Now = TTMPillboxLocal::PillboxRealNow(GetWorld());
	Aim.YawQ = FPillboxAimNet::QuantizeYaw(YawDeg);
	Aim.PitchQ = FPillboxAimNet::QuantizePitch(PitchDeg);
	Aim.StampMs = static_cast<uint16>(static_cast<int64>(Now * 1000.0) & 0xFFFF);
	Aim.bFromGunner = true;
	bServerAimStampValid = true;
	ServerAimStampMs = Aim.StampMs;
	PushAimSample(Aim);
#endif
}

void APillboxTurret::PushAimSample(const FPillboxAimNet& Sample)
{
	using namespace TTMPillboxLocal;

	const double Now = PillboxRealNow(GetWorld());
	if (!bAimEpochSeen || Sample.Epoch != AimEpochSeen)
	{
		// A new manning (or the first aim this machine sees): never blend with the last gunner's aims
		if (!bAimEpochSeen && !HasAuthority() && Now - BeginPlayRealS < PillboxAimJoinSnapSeconds)
		{
			bSnapLookPending = true;	// a late joiner: the bubble is where the gunner looks, not swinging there
		}
		bAimEpochSeen = true;
		AimEpochSeen = Sample.Epoch;
		AimSamples.Reset();
		bAimStampSeen = false;
	}
	FAimSample Entry;
	Entry.ArrivedS = Now;
	Entry.PitchDeg = Sample.GetPitchDeg();
	const float Yaw = Sample.GetYawDeg();
	if (!Sample.bFromGunner)
	{
		// The server's start aim at the man: held until the gunner's own first send
		AimSamples.Reset();
		bAimStampSeen = false;
		Entry.YawDeg = Yaw;
		AimSamples.Add(Entry);
		return;
	}
	// After a long quiet (over half the stamp wrap) the step from the last stamp means nothing: start again from this one
	if (bAimStampSeen && AimSamples.Num() > 0 && Now - AimSamples.Last().ArrivedS > PillboxAimStampGapSeconds)
	{
		bAimStampSeen = false;
	}
	if (!bAimStampSeen)
	{
		AimSamples.Reset();
		bAimStampSeen = true;
		LastAimStampMs = Sample.StampMs;
		Entry.SentS = 0.0;
		Entry.YawDeg = Yaw;
	}
	else
	{
		const int16 StepMs = static_cast<int16>(static_cast<uint16>(Sample.StampMs - LastAimStampMs));
		if (StepMs <= 0 || AimSamples.Num() == 0)
		{
			return;	// older than the newest (out of order) or the same one again
		}
		LastAimStampMs = Sample.StampMs;
		const FAimSample& Last = AimSamples.Last();
		Entry.SentS = Last.SentS + StepMs / 1000.0;
		// Unwrapped: the short way round from the last sample, so 359 -> 1 is +2, never -358
		Entry.YawDeg = Last.YawDeg + FMath::FindDeltaAngleDegrees(Last.YawDeg, Yaw);
	}
	AimSamples.Add(Entry);
	// Keep the history (at least two samples)
	int32 Drop = 0;
	while (AimSamples.Num() - Drop > 2 && AimSamples[Drop].SentS < Entry.SentS - PillboxAimHistorySeconds)
	{
		++Drop;
	}
	if (Drop > 0)
	{
		AimSamples.RemoveAt(0, Drop, EAllowShrinking::No);
	}
	// The unwrapped yaw stays small (whole turns taken off every sample together)
	if (FMath::Abs(Entry.YawDeg) > 3600.0f)
	{
		const float Turns = 360.0f * FMath::RoundToFloat(Entry.YawDeg / 360.0f);
		for (FAimSample& Each : AimSamples)
		{
			Each.YawDeg -= Turns;
		}
	}
}

void APillboxTurret::UpdateAimPlayback()
{
	using namespace TTMPillboxLocal;

	if (AimSamples.Num() == 0)
	{
		PlaybackYawDeg = Aim.GetYawDeg();
		PlaybackPitchDeg = Aim.GetPitchDeg();
		return;
	}
	const FAimSample& Last = AimSamples.Last();
	float Yaw = Last.YawDeg;
	float Pitch = Last.PitchDeg;
	if (bAimStampSeen && AimSamples.Num() >= 2)
	{
		// The gunner's clock on this machine: the smallest arrival lag seen (the jitter only ever adds to it)
		double Offset = UE_BIG_NUMBER;
		for (const FAimSample& Each : AimSamples)
		{
			Offset = FMath::Min(Offset, Each.ArrivedS - Each.SentS);
		}
		const double Target = PillboxRealNow(GetWorld()) - Offset - FMath::Max(AimPlaybackDelaySeconds, 0.0f);
		if (Target <= AimSamples[0].SentS)
		{
			Yaw = AimSamples[0].YawDeg;
			Pitch = AimSamples[0].PitchDeg;
		}
		else if (Target >= Last.SentS)
		{
			// Ran out (more than one lost, or a late packet): carry on the last way for a moment, then hold. Never further
			// than the last step itself (a flick between two close samples is not a speed to project)
			const FAimSample& Prev = AimSamples[AimSamples.Num() - 2];
			const double Gap = Last.SentS - Prev.SentS;
			if (Gap > UE_KINDA_SMALL_NUMBER && Gap <= PillboxAimVelocityGapSeconds)
			{
				// ...and never faster than the bubble and barrels can turn anyway
				const float AheadS = static_cast<float>(FMath::Min3(Target - Last.SentS, static_cast<double>(FMath::Max(AimExtrapolateMaxSeconds, 0.0f)), Gap));
				const float YawRate = FMath::Clamp(static_cast<float>((Last.YawDeg - Prev.YawDeg) / Gap), -BubbleYawRateDegS, BubbleYawRateDegS);
				const float PitchRate = FMath::Clamp(static_cast<float>((Last.PitchDeg - Prev.PitchDeg) / Gap), -BarrelPitchRateDegS, BarrelPitchRateDegS);
				Yaw = Last.YawDeg + YawRate * AheadS;
				Pitch = Last.PitchDeg + PitchRate * AheadS;
			}
		}
		else
		{
			int32 Index = AimSamples.Num() - 2;
			while (Index > 0 && AimSamples[Index].SentS > Target)
			{
				--Index;
			}
			const FAimSample& A = AimSamples[Index];
			const FAimSample& B = AimSamples[Index + 1];
			const float Alpha = static_cast<float>(FMath::Clamp((Target - A.SentS) / FMath::Max(B.SentS - A.SentS, 1.0e-4), 0.0, 1.0));
			Yaw = FMath::Lerp(A.YawDeg, B.YawDeg, Alpha);
			Pitch = FMath::Lerp(A.PitchDeg, B.PitchDeg, Alpha);
		}
	}
	PlaybackYawDeg = FMath::Fmod(FMath::Fmod(Yaw, 360.0f) + 360.0f, 360.0f);
	PlaybackPitchDeg = Pitch;
}

FVector APillboxTurret::GetGunnerEyeWorld() const
{
	return GetActorTransform().TransformPosition(TTMPillboxLocal::PillboxEyeLocal(CollarMesh, BubbleMesh));
}

FVector APillboxTurret::GetMuzzleWorld(bool bRight) const
{
	static const FName MuzzleSocket(TEXT("Muzzle"));
	const UStaticMeshComponent* Barrel = bRight ? BarrelRight.Get() : BarrelLeft.Get();
	if (!Barrel)
	{
		return GetGunnerEyeWorld();
	}
	if (Barrel->DoesSocketExist(MuzzleSocket))
	{
		return Barrel->GetSocketLocation(MuzzleSocket);
	}
	return Barrel->GetComponentTransform().TransformPosition(FVector(100.0f, 0.0f, 0.0f));
}

float APillboxTurret::GetBarrelPitchFloorDeg(float YawDeg) const
{
	const float FromAft = FMath::Abs(FMath::FindDeltaAngleDegrees(YawDeg, 180.0f));
	const float SeatMin = GunnerSeat ? GunnerSeat->GetPitchMinDeg() : -5.0f;
	return FromAft <= CollarHalfArcDeg ? FMath::Max(SeatMin, CollarMinPitchDeg) : SeatMin;
}

void APillboxTurret::GetSeatPose(FVector& OutPelvisWorld, float& OutFacingYawDeg) const
{
	using namespace TTMPillboxLocal;
	// The bubble turns with the aim as shown here, so its socket and its forward carry the yaw
	if (BubbleMesh && BubbleMesh->DoesSocketExist(PillboxSocketSeatPose))
	{
		OutPelvisWorld = BubbleMesh->GetSocketLocation(PillboxSocketSeatPose);
	}
	else
	{
		OutPelvisWorld = GetActorTransform().TransformPosition(FRotator(0.0f, ShownYawDeg, 0.0f).RotateVector(SeatPoseFallback));
	}
	OutFacingYawDeg = BubbleMesh ? BubbleMesh->GetComponentRotation().Yaw : GetActorRotation().Yaw + ShownYawDeg;
}

const TSoftObjectPtr<UStaticMesh>& APillboxTurret::GetRepeaterLensAsset(int32 Kind, bool bLit) const
{
	// Kind 0 ROCK, 1 COLLISION, 2 an arrow; the band strip's own set, or the cockpit's on the bar fallback
	if (bRepeaterOnBand)
	{
		return Kind == 0 ? (bLit ? BandRockOnMeshAsset : BandRockOffMeshAsset)
			: Kind == 1 ? (bLit ? BandCollisionOnMeshAsset : BandCollisionOffMeshAsset)
			: (bLit ? BandArrowOnMeshAsset : BandArrowOffMeshAsset);
	}
	return Kind == 0 ? (bLit ? RockOnMeshAsset : RockOffMeshAsset)
		: Kind == 1 ? (bLit ? CollisionOnMeshAsset : CollisionOffMeshAsset)
		: (bLit ? ArrowOnMeshAsset : ArrowOffMeshAsset);
}

float APillboxTurret::GetSpaceExposureEV100() const
{
#if !UE_BUILD_SHIPPING
	if (TTMPillboxLocal::GPillboxSpaceEV > TTMPillboxLocal::PillboxSpaceEVUnset + 0.5f)
	{
		return TTMPillboxLocal::GPillboxSpaceEV;
	}
#endif
	return SpaceExposureEV100;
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

bool APillboxTurret::CheckAttachments(TArray<FString>& OutLines, float MaxCm, float MaxDeg, float& OutWorstCm, float& OutWorstDeg) const
{
	using namespace TTMPillboxLocal;
	OutWorstCm = 0.0f;
	OutWorstDeg = 0.0f;
	bool bAllOk = true;
	const FBox StripBox = (RepeaterBar && RepeaterBar->GetStaticMesh()) ? RepeaterBar->GetStaticMesh()->GetBoundingBox() : FBox(ForceInit);
	auto One = [&](const TCHAR* What, const UStaticMeshComponent* Child, const UStaticMeshComponent* Parent, const FName Socket, bool bLens)
	{
		if (!Child || !Parent)
		{
			return;
		}
		const bool bSocket = Parent->DoesSocketExist(Socket);
		const bool bParentOk = Child->GetAttachParent() == Parent && Child->GetAttachSocketName() == (bSocket ? Socket : NAME_None);
		FString Line = FString::Printf(TEXT("%s (%s) on %s.%s"), What, *GetNameSafe(Child->GetStaticMesh()), *GetNameSafe(Parent->GetStaticMesh()),
			bSocket ? *Socket.ToString() : TEXT("(no socket)"));
		bool bOk = bParentOk;
		if (bSocket)
		{
			// Where the socket and the part's own relative turn put it (the barrels pitch and the needle swings on their
			// sockets by design; everything else sits square on its socket), against where it is drawn
			const FTransform Socketed = Parent->GetSocketTransform(Socket, RTS_World);
			const FTransform Want = FTransform(Child->GetRelativeRotation()) * Socketed;
			const FTransform Have = Child->GetComponentTransform();
			const bool bDesignedTurn = Child == BarrelLeft || Child == BarrelRight || Child == NeedleMesh;
			bOk = bOk && Child->GetRelativeLocation().IsNearlyZero(0.01) && (bDesignedTurn || Child->GetRelativeRotation().IsNearlyZero(0.01f));
			const float GapCm = static_cast<float>(FVector::Dist(Socketed.GetLocation(), Have.GetLocation()));
			const float GapDeg = FMath::RadiansToDegrees(static_cast<float>(Want.GetRotation().AngularDistance(Have.GetRotation())));
			OutWorstCm = FMath::Max(OutWorstCm, GapCm);
			OutWorstDeg = FMath::Max(OutWorstDeg, GapDeg);
			bOk = bOk && GapCm <= MaxCm && GapDeg <= MaxDeg;
			Line += FString::Printf(TEXT(": %.2f cm, %.2f deg off the socket"), GapCm, GapDeg);
		}
		if (bLens && StripBox.IsValid && RepeaterBar)
		{
			const FVector Local = RepeaterBar->GetComponentTransform().InverseTransformPosition(Child->GetComponentLocation());
			const bool bOnStrip = StripBox.ExpandBy(1.0f).IsInsideOrOn(Local);
			bOk = bOk && bOnStrip;
			Line += FString::Printf(TEXT(", strip-local %s (strip %s .. %s) %s"), *Local.ToCompactString(), *StripBox.Min.ToCompactString(),
				*StripBox.Max.ToCompactString(), bOnStrip ? TEXT("on the strip") : TEXT("OFF THE STRIP"));
		}
		if (!bParentOk)
		{
			Line += FString::Printf(TEXT(", attached to %s.%s"), *GetNameSafe(Child->GetAttachParent()), *Child->GetAttachSocketName().ToString());
		}
		OutLines.Add(FString::Printf(TEXT("%s %s"), bOk ? TEXT("ok") : TEXT("BAD"), *Line));
		bAllOk = bAllOk && bOk;
	};
	One(TEXT("barrel L"), BarrelLeft, BubbleMesh, PillboxSocketBarrelL, false);
	One(TEXT("barrel R"), BarrelRight, BubbleMesh, PillboxSocketBarrelR, false);
	One(TEXT("needle"), NeedleMesh, BubbleMesh, PillboxSocketNeedle, false);
	One(TEXT("SAFE"), SafeLamp, BubbleMesh, PillboxSocketSafe, false);
	One(TEXT("HOT"), HotLamp, BubbleMesh, PillboxSocketHot, false);
	One(TEXT("strip"), RepeaterBar, BubbleMesh, PillboxSocketRepeater, false);
	One(TEXT("ROCK"), RepeaterRock, RepeaterBar, PillboxSocketRock, true);
	One(TEXT("COLLISION"), RepeaterCollision, RepeaterBar, PillboxSocketCollision, true);
	One(TEXT("left"), RepeaterLeft, RepeaterBar, PillboxSocketLeft, true);
	One(TEXT("right"), RepeaterRight, RepeaterBar, PillboxSocketRight, true);
	One(TEXT("high"), RepeaterHigh, RepeaterBar, PillboxSocketHigh, true);
	One(TEXT("low"), RepeaterLow, RepeaterBar, PillboxSocketLow, true);
	return bAllOk;
}

void APillboxTurret::OnRep_Aim()
{
	PushAimSample(Aim);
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
	// The collar and the dome block like the cap did (EVA walkers, rocks' queries): the dome on its still copy, the turning
	// bubble none (never a moving base under a pawn); the barrels never push a pawn
	if (CollarMesh)
	{
		CollarMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		CollarMesh->SetCollisionEnabled(bFitted ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (BubbleCollision)
	{
		BubbleCollision->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		BubbleCollision->SetCollisionEnabled(bFitted ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (BubbleMesh)
	{
		BubbleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
		// Review 2: one NS_PillboxFitPuff at the hatch (the collar's LadderTop socket), else the shared puff twice as before
		UNiagaraSystem* OwnPuff = GetNetMode() != NM_DedicatedServer
			? Cast<UNiagaraSystem>(TTMVitalsFx::FindAsset(PillboxFitPuffName, TEXT("/Game/Art/FirstPlayable/FX"))) : nullptr;
		if (OwnPuff)
		{
			const FVector PuffAt = (CollarMesh && CollarMesh->DoesSocketExist(PillboxSocketLadderTop)) ? CollarMesh->GetSocketLocation(PillboxSocketLadderTop)
				: (LadderMesh ? LadderMesh->GetComponentLocation() : GetActorLocation());
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, OwnPuff, PuffAt, FRotator::ZeroRotator, FVector(1.0f));
		}
		else
		{
			UUpgradeFitSubsystem::PlayFitOutPuff(this, CollarMesh ? CollarMesh->GetComponentLocation() : GetActorLocation(), PillboxPuffScale);
			UUpgradeFitSubsystem::PlayFitOutPuff(this, LadderMesh ? LadderMesh->GetComponentLocation() : GetActorLocation(), PillboxPuffScale);
		}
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

	// The split numbers on the field (on the game state, which a client may get after the turret)
	if (!bTuningOnField && LocalTuning.bValid)
	{
		ApplyTuning(GetTuningInUse());
	}

	// The fit, on every machine (the replicated ownership plus ttm.Upgrade.Force)
	const UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this);
	if (Fit && Fit->IsSeeded())
	{
		const bool bFitted = Fit->IsFitted(TTMUpgrades::Pillbox());
		if (!bFitSeen || bFitted != bShownFitted)
		{
			// Pillbox P3: a return before the gate (or Force off) puts a seated gunner down first, then the parts hide
			if (HasAuthority() && bFitSeen && !bFitted)
			{
				ServerDropGunner(TEXT("the Rock-Buster was removed"));
			}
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

	if (!bLocalAimActive)
	{
		UpdateAimPlayback();
	}
	UpdateLook(DeltaSeconds, !bLookInitialised || bSnapLookPending);
	bLookInitialised = true;
	bSnapLookPending = false;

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
		UpdateGunLook(DeltaSeconds, bSnap);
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
				LadderMesh->UpdateChildTransforms(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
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
	FRadarThreatLamps Lamps = (bShownFitted && CachedScope.IsValid()) ? CachedScope->GetThreatLamps() : FRadarThreatLamps();
#if !UE_BUILD_SHIPPING
	if (const int32 Forced = TTMPillboxLocal::GPillboxTestRepeaterLamps; Forced != 0 && bShownFitted)
	{
		Lamps.bRock = (Forced & 1) != 0;
		Lamps.bCollision = (Forced & 2) != 0;
		Lamps.bLeft = (Forced & 4) != 0;
		Lamps.bRight = (Forced & 8) != 0;
		Lamps.bHigh = (Forced & 16) != 0;
		Lamps.bLow = (Forced & 32) != 0;
	}
#endif
	// ROCK steady; COLLISION on the repeater's own blink (RepeaterCollisionBlinkHz from the moment it is called), not the
	// cockpit lamp's klaxon-timed one (Docs/Art/Pillbox_Brief.md "Review 2")
	if (Lamps.bCollision && !RepeaterLamps.bCollision)
	{
		RepeaterCollisionSince = Now;
	}
	Lamps.bCollisionLit = Lamps.bCollision
		&& FMath::Frac((Now - RepeaterCollisionSince) * FMath::Max(RepeaterCollisionBlinkHz, 0.1f)) < FMath::Clamp(RepeaterCollisionBlinkDuty, 0.05f, 1.0f);
	auto Lens = [this](UStaticMeshComponent* Comp, int32 Kind, bool bLit, bool bWas, bool bForce)
	{
		if (Comp && (bForce || bLit != bWas))
		{
			if (UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(GetRepeaterLensAsset(Kind, bLit)))
			{
				Comp->SetStaticMesh(Mesh);
			}
		}
	};
	Lens(RepeaterRock, 0, Lamps.bRock, RepeaterLamps.bRock, bSnap);
	Lens(RepeaterCollision, 1, Lamps.bCollisionLit, RepeaterLamps.bCollisionLit, bSnap);
	Lens(RepeaterLeft, 2, Lamps.bLeft, RepeaterLamps.bLeft, bSnap);
	Lens(RepeaterRight, 2, Lamps.bRight, RepeaterLamps.bRight, bSnap);
	Lens(RepeaterHigh, 2, Lamps.bHigh, RepeaterLamps.bHigh, bSnap);
	Lens(RepeaterLow, 2, Lamps.bLow, RepeaterLamps.bLow, bSnap);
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

	// 20 Hz while the aim changes and for AimStopTailSeconds where it stops; at rest AimRestResendHz (the sends are
	// unreliable: a lost last aim is sent again), each stamped with this machine's clock
	const double Now = TTMPillboxLocal::PillboxRealNow(GetWorld());
	const uint16 YawQ = FPillboxAimNet::QuantizeYaw(LocalYawDeg);
	const uint16 PitchQ = FPillboxAimNet::QuantizePitch(LocalPitchDeg);
	const bool bChanged = YawQ != LastSentYawQ || PitchQ != LastSentPitchQ;
	const bool bMoveSend = Now >= NextAimSendTime && (bChanged || Now - LastAimMoveSendTime <= FMath::Max(AimStopTailSeconds, 0.0f) + 1.0e-3);
	const bool bRestSend = Now >= LastAimSendTime + 1.0 / FMath::Max(AimRestResendHz, 0.5f);
	if (!bMoveSend && !bRestSend)
	{
		return;
	}
	NextAimSendTime = Now + 1.0 / FMath::Max(AimSendHz, 1.0f);
	LastAimSendTime = Now;
	if (bChanged)
	{
		LastAimMoveSendTime = Now;
	}
	LastSentYawQ = YawQ;
	LastSentPitchQ = PitchQ;
	const uint16 StampMs = static_cast<uint16>(static_cast<int64>(Now * 1000.0) & 0xFFFF);
#if !UE_BUILD_SHIPPING
	if (TTMPillboxLocal::GPillboxTestDropAimSends > 0)
	{
		--TTMPillboxLocal::GPillboxTestDropAimSends;
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Test: aim send %.1f/%.1f dropped."), LocalYawDeg, LocalPitchDeg);
		return;
	}
#endif
	if (HasAuthority())
	{
		ServerReceiveAim(PC, YawQ, PitchQ, StampMs);
	}
	else if (AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC))
	{
		TTMPC->ServerPillboxAim(YawQ, PitchQ, StampMs);
	}
}

void APillboxTurret::SendLocalAimNow(APlayerController* PC, float YawDeg, float PitchDeg)
{
	if (!PC)
	{
		return;
	}
	const double Now = TTMPillboxLocal::PillboxRealNow(GetWorld());
	const uint16 YawQ = FPillboxAimNet::QuantizeYaw(FMath::Fmod(YawDeg + 360.0f, 360.0f));
	const uint16 PitchQ = FPillboxAimNet::QuantizePitch(PitchDeg);
	// A new stamp (the server drops a stamp that is not newer than the last it took)
	const uint16 StampMs = static_cast<uint16>(static_cast<int64>(Now * 1000.0) & 0xFFFF);
	if (YawQ == LastSentYawQ && PitchQ == LastSentPitchQ && StampMs == LastForcedStampMs)
	{
		return;
	}
	LastForcedStampMs = StampMs;
	if (YawQ != LastSentYawQ || PitchQ != LastSentPitchQ)
	{
		LastAimMoveSendTime = Now;
	}
	LastSentYawQ = YawQ;
	LastSentPitchQ = PitchQ;
	LastAimSendTime = Now;
	if (HasAuthority())
	{
		ServerReceiveAim(PC, YawQ, PitchQ, StampMs);
	}
	else if (AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC))
	{
		TTMPC->ServerPillboxAim(YawQ, PitchQ, StampMs);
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
	// The man rules first (an outside or clipped player gets that reason), then the reach: the cord hangs in the cabin and
	// the eyes must be near it (the collar and the dome are no way in from the hull)
	if (!GunnerSeat->CanMan(User, OutRefusal))
	{
		return false;
	}
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (Pawn && CordUseZone && GunnerSeat->GetSeatedPawn() != Pawn
		&& CordUseZone->Bounds.GetBox().ComputeSquaredDistanceToPoint(Pawn->GetPawnViewLocation()) > FMath::Square(static_cast<double>(CordReachCm)))
	{
		OutRefusal = LOCTEXT("RefuseCordReach", "[Ship] Stand under the hatch to reach the cord.");
		return false;
	}
	return true;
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
	if (!GunnerSeat->ServerSitFromCord(PC, Refusal))
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Seat refused: %s"), *Refusal.ToString());
		if (!Refusal.IsEmpty())
		{
			PC->ClientMessage(Refusal.ToString());
		}
		return;
	}
	// The aim starts where the gunner's camera starts (straight ahead, a little up); a new manning (Epoch), so the
	// watchers never blend it with the last gunner's aims, and the gunner's clock is learned from its first send
	Aim.YawQ = FPillboxAimNet::QuantizeYaw(0.0f);
	Aim.PitchQ = FPillboxAimNet::QuantizePitch(10.0f);
	Aim.StampMs = 0;
	Aim.bFromGunner = false;
	++Aim.Epoch;
	bServerAimStampValid = false;
	PushAimSample(Aim);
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

void APillboxTurret::ServerReceiveAim(APlayerController* PC, uint16 YawQ, uint16 PitchQ, uint16 StampMs)
{
	if (!HasAuthority() || !PC || !GunnerSeat || !PC->GetPawn() || GunnerSeat->GetSeatedPawn() != PC->GetPawn())
	{
		return;
	}
	// Unreliable sends arrive out of order now and then: an older one than the last taken is dropped
	// After a long quiet (over half the 65.5 s stamp wrap) the comparison means nothing: the first aim is new
	const double RealNow = TTMPillboxLocal::PillboxRealNow(GetWorld());
	const bool bLongGap = ServerAimTakenRealS < 0.0 || RealNow - ServerAimTakenRealS > TTMPillboxLocal::PillboxAimStampGapSeconds;
	if (bServerAimStampValid && !bLongGap && static_cast<int16>(static_cast<uint16>(StampMs - ServerAimStampMs)) <= 0)
	{
		return;
	}
	ServerAimTakenRealS = RealNow;
	bServerAimStampValid = true;
	ServerAimStampMs = StampMs;
	FPillboxAimNet Clamped = Aim;
	Clamped.YawQ = YawQ;
	Clamped.PitchQ = PitchQ;
	Clamped.PitchQ = FPillboxAimNet::QuantizePitch(FMath::Clamp(Clamped.GetPitchDeg(), GunnerSeat->GetPitchMinDeg(), GunnerSeat->GetPitchMaxDeg()));
	Clamped.StampMs = StampMs;
	Clamped.bFromGunner = true;
	// Every send is taken (the rest resends too: they carry a new stamp, so the watchers' clocks stay fresh)
	Aim = Clamped;
	PushAimSample(Aim);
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
	// Pillbox P3: another company (CompanyLoad, CompanyNew): the gunner comes down; the parts follow its ownership
	if (const UCompanyComponent* Company = UCompanyComponent::Get(this))
	{
		const bool bSwitched = SeenCompanyLoadSerial >= 0 && Company->GetLoadSerial() != SeenCompanyLoadSerial;
		SeenCompanyLoadSerial = Company->GetLoadSerial();
		if (bSwitched && GetGunner())
		{
			ServerDropGunner(TEXT("a company load"));
		}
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
		// Debug convenience: a crew member inside and unclipped is first put on the floor under the hatch (the cord's reach
		// rule stays for the real Use); outside or clipped on, the refusal stands
		ACharacter* Character = Cast<ACharacter>(PC->GetPawn());
		if (Character && Turret->CordUseZone && !TTMEvaPhysicsBridge::IsOutside(Character) && !TTMEvaPhysicsBridge::IsClipped(Character)
			&& Turret->CordUseZone->Bounds.GetBox().ComputeSquaredDistanceToPoint(Character->GetPawnViewLocation()) > FMath::Square(static_cast<double>(Turret->CordReachCm)))
		{
			const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.0f;
			const FVector Under = Turret->GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, -370.0f)) + FVector(0.0f, 0.0f, HalfHeight + 2.0f);
			Character->TeleportTo(Under, FRotator(0.0f, Turret->GetActorRotation().Yaw, 0.0f), false, true);
			OutLines.Add(TEXT("man: moved you under the hatch first (debug)."));
		}
		FText Refusal;
		const bool bOk = Turret->ServerMan(PC, Refusal);
		OutLines.Add(bOk ? TEXT("man: the ladder drops.") : FString::Printf(TEXT("man refused: %s"), *Refusal.ToString()));
	}
	else if (First == TEXT("bot") || First == TEXT("gun") || First == TEXT("fire"))
	{
		// Pillbox P2 (physics-netcode): bot on|off, gun (state and counters), fire [yaw pitch] (one shot as the seated
		// gunner, through the server's checks, at the server's render time)
		UPillboxGunComponent* GunComponent = Turret->Gun;
		if (!GunComponent)
		{
			OutLines.Add(TEXT("no gun."));
			return;
		}
		if (First == TEXT("bot"))
		{
			const bool bOn = Words.Num() > 1 ? (Words[1].Equals(TEXT("on"), ESearchCase::IgnoreCase) || Words[1] == TEXT("1")) : !GunComponent->IsBotOn();
			GunComponent->SetBot(bOn);
			OutLines.Add(FString::Printf(TEXT("bot %s."), bOn ? TEXT("ON") : TEXT("off")));
		}
		else if (First == TEXT("fire"))
		{
			float Yaw = 0.0f;
			float Pitch = 0.0f;
			Turret->GetLatestAimDeg(Yaw, Pitch);
			if (Words.Num() > 2)
			{
				Yaw = FCString::Atof(*Words[1]);
				Pitch = FCString::Atof(*Words[2]);
			}
			const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(PC);
			const double ShotTime = Field ? Field->GetRenderServerTime() : 0.0;
			// Outside the gunner's shot sequence (a debug sequence would block the gunner's real shots after it)
			const EPillboxShotRefusal Refusal = GunComponent->ServerDebugFire(PC, ShotTime,
				FPillboxAimNet::QuantizeYaw(Yaw), FPillboxAimNet::QuantizePitch(Pitch));
			OutLines.Add(FString::Printf(TEXT("fire %.1f/%.1f: %s"), Yaw, Pitch,
				Refusal == EPillboxShotRefusal::None ? TEXT("taken") : *StaticEnum<EPillboxShotRefusal>()->GetNameStringByValue(static_cast<int64>(Refusal))));
		}
		if (First == TEXT("gun") || Words.Num() > 0)
		{
			OutLines.Add(GunComponent->DescribeState());
		}
	}
	else if (First == TEXT("heat"))
	{
		// Pillbox P2 (gameplay-coder): PillboxHeat <0-100>; 100 overheats as a bolt would
		UPillboxGunComponent* GunComponent = Turret->Gun;
		if (!GunComponent || Words.Num() < 2 || !Words[1].IsNumeric())
		{
			OutLines.Add(TEXT("usage: Pillbox heat <0-100>"));
			return;
		}
		GunComponent->ServerDebugSetHeat(FCString::Atof(*Words[1]) / 100.0f);
		OutLines.Add(GunComponent->DescribeState());
	}
	else if (First == TEXT("tuning"))
	{
		OutLines.Add(FString::Printf(TEXT("tuning (%s): %s"), *TTMRewardsTuning::GetSourceName(), *Turret->GetTuningInUse().Describe()));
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
		// Pillbox P2 (gameplay-coder): the gun, the run's busts and saves, the tuning, what the host's machine played
		if (Turret->Gun)
		{
			OutLines.Add(Turret->Gun->DescribeState());
		}
		if (const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(PC))
		{
			OutLines.Add(FString::Printf(TEXT("field: busted %d, saved %d this run."), Field->GetNetState().RocksBusted, Field->GetNetState().RocksSaved));
		}
		{
			const UPayoutComponent* Payout = UPayoutComponent::Get(PC);
			const UCompanyComponent* Company = UCompanyComponent::Get(PC);
			OutLines.Add(FString::Printf(TEXT("results: busted %d, saved %d | record: busted %d, saved %d."),
				Payout ? Payout->GetRunSummary().RocksBusted : -1, Payout ? Payout->GetRunSummary().RocksSaved : -1,
				Company ? Company->GetNetState().Company.Record.RocksBusted : -1, Company ? Company->GetNetState().Company.Record.RocksSaved : -1));
		}
		OutLines.Add(FString::Printf(TEXT("tuning (%s): %s"), *TTMRewardsTuning::GetSourceName(), *Turret->GetTuningInUse().Describe()));
		if (const UPillboxGunFeedbackComponent* Fx = Turret->Feedback)
		{
			const UPillboxGunFeedbackComponent::FPillboxFeedbackCounts& C = Fx->GetCounts();
			OutLines.Add(FString::Printf(TEXT("host feedback: shots %d flashes %d sparks %d steams %d busts %d chips %d saves %d barks %d dry clicks %d."),
				C.Shots, C.Flashes, C.Sparks, C.Steams, C.Busts, C.Chips, C.Saves, C.Barks, C.DryClicks));
		}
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
		const bool bClosing = Contact.TimeToClosestS > 0.0f;
		Rock.MinTrueDistM = FMath::Min(Rock.MinTrueDistM, TrueDistM);

		for (int32 Band = 0; Band < 3; ++Band)
		{
			if (TrueDistM <= PillboxMeasureRanges[Band])
			{
				Rock.InRange[Band] += bClosing ? Dt : 0.0f;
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
				// The frame check: from the pivot (the compression's origin) the drawn and true rock lie on one ray
				const FVector PivotAt = DrawActor ? DrawActor->GetActorLocation() : Pivot.GetLocation();
				const FVector TrueFromPivot = (TrueWorld - PivotAt).GetSafeNormal();
				Rock.FrameErr[Band] = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(TrueFromPivot, (DrawnWorld - PivotAt).GetSafeNormal()), -1.0f, 1.0f)));
				// The parallax the eye's offset from that origin predicts (small angles)
				const FVector Offset = Eye - PivotAt;
				const float Across = (Offset - FVector::DotProduct(Offset, TrueFromPivot) * TrueFromPivot).Size();
				const float DrawnFromPivotCm = FMath::Max((DrawnWorld - PivotAt).Size(), 1.0f);
				const float TrueFromPivotCm = FMath::Max((TrueWorld - PivotAt).Size(), 1.0f);
				Rock.ParallaxPred[Band] = FMath::RadiansToDegrees(Across * (1.0f / DrawnFromPivotCm - 1.0f / TrueFromPivotCm));
				Rock.DrawnDistM[Band] = DrawnDistCm / Scale;
			}
		}
		// M4: the drawn direction's angular speed from the dome over a window (one frame's step is noise), by band
		if (Rock.RateFromTime < 0.0)
		{
			Rock.RateFromTime = RenderTime;
			Rock.RateFromDir = DrawnDir;
		}
		else if (RenderTime - Rock.RateFromTime >= PillboxMeasureRateWindowS)
		{
			const double Span = RenderTime - Rock.RateFromTime;
			const float Rate = static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Rock.RateFromDir, DrawnDir), -1.0f, 1.0f))) / Span);
			float& Top = TrueDistM >= 150.0f ? Rock.TopFar : (TrueDistM >= 50.0f ? Rock.TopMid : Rock.TopNear);
			if (TrueDistM <= 450.0f)
			{
				Top = FMath::Max(Top, Rate);
				if (TrueDistM >= 50.0f && Rate > 120.0f)
				{
					Rock.Over120S += static_cast<float>(Span);
				}
			}
			Rock.RateFromTime = RenderTime;
			Rock.RateFromDir = DrawnDir;
		}

		// M5: the gun's blind zone (below -5 deg, or the aft collar below +14) while it closes inside 450 m
		const FVector TurretDir = GetActorTransform().InverseTransformVectorNoScale(DrawnDir);
		const FRotator DirRot = TurretDir.Rotation();
		const float YawDeg = FMath::Fmod(DirRot.Yaw + 360.0f, 360.0f);
		if (TrueDistM <= 450.0f && bClosing)
		{
			if (DirRot.Pitch < GetBarrelPitchFloorDeg(YawDeg))
			{
				Rock.bBlind = true;
			}
			else
			{
				Rock.ShootableS += Dt;
			}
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
