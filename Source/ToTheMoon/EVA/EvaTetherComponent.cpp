// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaMovement.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/EvaSuitComponent.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"

FOnEvaArrivalSetDown UEvaTetherComponent::OnArrivalSetDown;

namespace TTMEvaTetherLocal
{
	/** Server: limit history kept this long (s); the validation window is at most about 1 s. */
	constexpr double TTMEvaTetherHistorySeconds = 2.0;

	/** The constraint may still use the last reel's D-ring this long after an unclip, on top of SuitGraceSeconds (s). */
	constexpr double TTMEvaTetherUnclipGraceExtraSeconds = 0.6;

	/** The cable ends at the suit's backpack: this far behind and above the capsule centre (cm). */
	constexpr float TTMEvaTetherBackOffsetCm = 25.0f;
	constexpr float TTMEvaTetherBackUpCm = 25.0f;

	/** /Engine/BasicShapes/Cylinder: 100 cm tall and across. */
	constexpr float TTMEvaTetherCylinderSizeCm = 100.0f;

	/** SM_Tether_Segment: 100 cm along +X from its pivot. */
	constexpr float TTMEvaTetherSegmentMeshCm = 100.0f;

	/** The suit's backpack socket the line ends at (+X backward, out of the pack). */
	const FName TTMEvaTetherPointSocket(TEXT("TetherPoint"));

	/** The backpack's jet nozzle (+X backward) and NS_SuitPuff's user parameters (Art/FirstPlayable/README.md "EVA"). */
	const FName TTMEvaTetherPuffSocket(TEXT("Puff"));
	const FName TTMEvaTetherPuffDirectionParam(TEXT("User.Direction"));
	const FName TTMEvaTetherPuffBurstParam(TEXT("User.Burst"));

	/** The puff variants (Art/Audio/README.md: SFX_PuffJet_01..03, a random one each time). */
	constexpr int32 TTMEvaTetherPuffVariants = 3;

	/** The sound for a move one-shot. */
	const TCHAR* TTMEvaTetherMoveSoundName(ETTMEvaMoveSound Sound)
	{
		switch (Sound)
		{
		case ETTMEvaMoveSound::RailGrab: return TEXT("SFX_RailGrab");
		case ETTMEvaMoveSound::GripBreak: return TEXT("SFX_GripBreak");
		case ETTMEvaMoveSound::HullBump: return TEXT("SFX_HullBump");
		case ETTMEvaMoveSound::TetherTwang: return TEXT("SFX_TetherTwang");
		default: return nullptr;
		}
	}

	/** A kept looping sound on Parent: started (spawned once, then Play) while bOn, Stop()ped otherwise. A wave imported
	 *  without Looping just restarts while bOn. */
	void TTMEvaTetherUpdateLoop(TObjectPtr<UAudioComponent>& Slot, bool bOn, const TCHAR* SoundName, USceneComponent* Parent)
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

	void TTMEvaTetherDestroyLoop(TObjectPtr<UAudioComponent>& Slot)
	{
		if (Slot)
		{
			Slot->Stop();
			Slot->DestroyComponent();
			Slot = nullptr;
		}
	}

	/** No clip-on click for a line that was already clipped when this machine first saw the character (s after BeginPlay). */
	constexpr double TTMEvaTetherClipSoundQuietSeconds = 1.0;

	/** A transient, non-colliding, movable mesh in world space on the owner (the cable and the hooks). */
	UInstancedStaticMeshComponent* TTMEvaTetherMakeLookMesh(AActor* Owner, const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* Look = NewObject<UInstancedStaticMeshComponent>(Owner, Name, RF_Transient);
		Look->SetMobility(EComponentMobility::Movable);
		Look->SetUsingAbsoluteLocation(true);
		Look->SetUsingAbsoluteRotation(true);
		Look->SetUsingAbsoluteScale(true);
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Look->SetCanEverAffectNavigation(false);
		Look->SetCastShadow(false);
		Look->SetStaticMesh(Mesh);
		Look->SetupAttachment(Owner->GetRootComponent());
		Look->RegisterComponent();
		Look->SetWorldTransform(FTransform::Identity);
		Look->SetVisibility(false);
		return Look;
	}

	/** Owner camera sway follows the felt push with this interpolation speed (1/s). */
	constexpr float TTMEvaTetherSwayInterpSpeed = 4.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// FTTMEvaTetherPath

bool FTTMEvaTetherPath::GetWrapPoint(const FVector& P, FVector& OutRim) const
{
	if (!bHasHatch || !bOutside)
	{
		return false;
	}
	const FVector FromHatch = P - Hatch;
	const double Depth = FVector::DotProduct(FromHatch, HatchNormal);
	if (Depth > 0.0)
	{
		return false;
	}
	const FVector Lateral = FromHatch - HatchNormal * Depth;
	const double LateralCm = Lateral.Size();
	if (LateralCm <= WrapRadiusCm)
	{
		return false;
	}
	OutRim = Hatch + Lateral * (WrapRadiusCm / LateralCm);
	return true;
}

bool FTTMEvaTetherPath::IsViaHatch(const FVector& P) const
{
	FVector Rim;
	return bHasHatch && (FVector::DotProduct(P - Hatch, HatchNormal) > 0.0 || GetWrapPoint(P, Rim));
}

float FTTMEvaTetherPath::LengthTo(const FVector& P) const
{
	FVector Rim;
	if (GetWrapPoint(P, Rim))
	{
		// Over the rim: the same length as straight from the hatch centre where the two meet (on the plane)
		return InsideLegCm + WrapRadiusCm + static_cast<float>(FVector::Dist(P, Rim));
	}
	return IsViaHatch(P) ? InsideLegCm + static_cast<float>(FVector::Dist(P, Hatch)) : static_cast<float>(FVector::Dist(P, DRing));
}

FVector FTTMEvaTetherPath::AnchorFor(const FVector& P) const
{
	FVector Rim;
	if (GetWrapPoint(P, Rim))
	{
		return Rim;
	}
	return IsViaHatch(P) ? Hatch : DRing;
}

FVector FTTMEvaTetherPath::ReelAimFor(const FVector& P) const
{
	if (!bHasHatch)
	{
		return DRing;
	}
	const FVector FromHatch = P - Hatch;
	const double Depth = FVector::DotProduct(FromHatch, HatchNormal);
	const double LateralCm = (FromHatch - HatchNormal * Depth).Size();
	if (Depth <= 0.0 && (!bOutside || LateralCm <= WrapRadiusCm))
	{
		// Inside, or in the doorway itself: straight in to the D-ring
		return DRing;
	}
	// Off to the side of the hatch: aim at a point out in front of it (ReelClearCm, fading in over the first ReelClearCm
	// past the rim), so the pull always has an outward part from behind the plane and lines up on the hatch smoothly
	const double Out = ReelClearCm * FMath::Clamp((LateralCm - WrapRadiusCm) / FMath::Max(static_cast<double>(ReelClearCm), 1.0), 0.0, 1.0);
	return Hatch + HatchNormal * Out;
}

bool FTTMEvaTetherPath::Constrain(const FVector& P, float LimitCm, FVector& OutTarget, FVector& OutOutward) const
{
	FVector Rim;
	if (GetWrapPoint(P, Rim))
	{
		// Wrapped over the rim: back toward the rim (which also has an outward part, never deeper into the hull)
		const FVector FromRim = P - Rim;
		const float Distance = FromRim.Size();
		const float Leg = FMath::Max(0.0f, LimitCm - InsideLegCm - WrapRadiusCm);
		if (Distance <= Leg)
		{
			return false;
		}
		OutOutward = Distance > KINDA_SMALL_NUMBER ? FromRim / Distance : -HatchNormal;
		OutTarget = Rim + OutOutward * Leg;
		return true;
	}
	if (IsViaHatch(P))
	{
		const FVector FromHatch = P - Hatch;
		const float Distance = FromHatch.Size();
		const float OutsideLimit = LimitCm - InsideLegCm;
		if (OutsideLimit >= 0.0f)
		{
			if (Distance <= OutsideLimit)
			{
				return false;
			}
			OutOutward = Distance > KINDA_SMALL_NUMBER ? FromHatch / Distance : HatchNormal;
			OutTarget = Hatch + OutOutward * OutsideLimit;
			return true;
		}
		// The line is shorter than the way to the hatch: in through the hatch, a step at a time
		OutOutward = HatchNormal;
		OutTarget = Hatch - HatchNormal * FMath::Min(-OutsideLimit, 50.0f);
		return true;
	}
	const FVector FromRing = P - DRing;
	const float Distance = FromRing.Size();
	if (Distance <= LimitCm)
	{
		return false;
	}
	OutOutward = Distance > KINDA_SMALL_NUMBER ? FromRing / Distance : FVector::UpVector;
	OutTarget = DRing + OutOutward * LimitCm;
	return true;
}

FTTMEvaTetherPath FTTMEvaTetherPath::Make(const UObject* WorldContextObject, const FVector& DRing, bool bInOutside)
{
	FTTMEvaTetherPath Path;
	Path.DRing = DRing;
	Path.bOutside = bInOutside;
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	Path.WrapRadiusCm = T.HatchWrapRadiusCm;
	Path.ReelClearCm = T.HatchReelClearCm;
	bool bOpen = false;
	if (TTMEvaAccess::GetHatch(WorldContextObject, Path.Hatch, Path.HatchNormal, bOpen))
	{
		Path.bHasHatch = true;
		Path.InsideLegCm = static_cast<float>(FVector::Dist(DRing, Path.Hatch));
	}
	return Path;
}

// ---------------------------------------------------------------------------------------------------------------------
// UEvaTetherComponent

UEvaTetherComponent::UEvaTetherComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(true);

	SegmentMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tether_Segment")));
	PuffSystemAsset = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/FX/NS_SuitPuff.NS_SuitPuff")));
	HookMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tether_Hook")));
}

UEvaTetherComponent* UEvaTetherComponent::Get(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UEvaTetherComponent>() : nullptr;
}

bool UEvaTetherComponent::IsOutside(const ACharacter* Character)
{
	const UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	return Move && Move->IsOutside();
}

void UEvaTetherComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvaTetherComponent, Reel);
	DOREPLIFETIME(UEvaTetherComponent, LimitCm);
	DOREPLIFETIME(UEvaTetherComponent, LineLengthCm);
	DOREPLIFETIME(UEvaTetherComponent, bArrivalReel);
	DOREPLIFETIME(UEvaTetherComponent, bJammed);
}

void UEvaTetherComponent::BeginPlay()
{
	Super::BeginPlay();
	BeginPlayTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		LineLengthCm = FMath::RoundToFloat(UEvaPhysicsSettings::GetTuning().TetherLengthCm);
		LimitCm = LineLengthCm;
	}
	if (!IsNetMode(NM_DedicatedServer) && GetOwner())
	{
		using namespace TTMEvaTetherLocal;
		UStaticMesh* SegmentArt = TTMFlightDeckAssets::LoadMeshIfPresent(SegmentMeshAsset);
		bSegmentArt = SegmentArt != nullptr;
		UStaticMesh* LineMesh = bSegmentArt ? SegmentArt : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		CableMesh = TTMEvaTetherMakeLookMesh(GetOwner(), TEXT("EvaTetherCable"), LineMesh);
		// The line's last stretch at the backpack: never in the spacewalker's own view (A1)
		CableNearMesh = TTMEvaTetherMakeLookMesh(GetOwner(), TEXT("EvaTetherCableNear"), LineMesh);
		CableNearMesh->SetOwnerNoSee(true);
		if (UStaticMesh* HookArt = TTMFlightDeckAssets::LoadMeshIfPresent(HookMeshAsset))
		{
			HookMesh = TTMEvaTetherMakeLookMesh(GetOwner(), TEXT("EvaTetherHooks"), HookArt);
			HookMesh->AddInstance(FTransform::Identity, /*bWorldSpace*/ true);
			HookMesh->AddInstance(FTransform::Identity, /*bWorldSpace*/ true);
		}
	}
}

void UEvaTetherComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A spacewalker who leaves gives the line back to the reel
	if (GetOwner() && GetOwner()->HasAuthority() && IsClipped())
	{
		ServerUnclip(TEXT("left the game"));
	}
	if (UCameraComponent* Camera = SwayCamera.Get())
	{
		Camera->AddRelativeLocation(-AppliedSway);
		AppliedSway = FVector::ZeroVector;
	}
	if (CableMesh)
	{
		CableMesh->DestroyComponent();
		CableMesh = nullptr;
	}
	if (CableNearMesh)
	{
		CableNearMesh->DestroyComponent();
		CableNearMesh = nullptr;
	}
	if (HookMesh)
	{
		HookMesh->DestroyComponent();
		HookMesh = nullptr;
	}
	TTMEvaTetherLocal::TTMEvaTetherDestroyLoop(RailHandsAudio);
	TTMEvaTetherLocal::TTMEvaTetherDestroyLoop(SelfReelAudio);
	Super::EndPlay(EndPlayReason);
}

void UEvaTetherComponent::OnRep_Reel(AEvaTetherReel* OldReel)
{
	if (!Reel && OldReel)
	{
		LastReel = OldReel;
		LastUnclipTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	}
	if (Reel && Reel != OldReel)
	{
		PlayClipOnSound();
	}
}

void UEvaTetherComponent::PlayClipOnSound()
{
	using namespace TTMEvaTetherLocal;
	const UWorld* World = GetWorld();
	if (!Reel || !World || IsNetMode(NM_DedicatedServer) || World->GetTimeSeconds() - BeginPlayTime < TTMEvaTetherClipSoundQuietSeconds)
	{
		return;
	}
	if (USoundBase* Sound = TTMEva::LoadEvaSfx(TEXT("SFX_ClipOn")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Reel->GetCableStartTransform().GetLocation());
	}
}

void UEvaTetherComponent::NotifyMovePuff(const FVector& ThrustDir, bool bPushOff)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	// Replayed moves (a client correcting itself) already showed their puffs
	if (!Character || Character->bClientUpdating || ThrustDir.IsNearlyZero())
	{
		return;
	}
	// The gas goes the other way
	const FVector GasDir = -ThrustDir.GetSafeNormal();
	PlayPuffLook(GasDir, bPushOff);
	if (Character->HasAuthority())
	{
		// Everyone else (the owner predicted it, the server just played it)
		MulticastPuff(GasDir, bPushOff);
	}
}

void UEvaTetherComponent::MulticastPuff_Implementation(FVector_NetQuantizeNormal GasDir, bool bPushOff)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || Character->HasAuthority() || Character->IsLocallyControlled())
	{
		return;
	}
	PlayPuffLook(GasDir, bPushOff);
}

void UEvaTetherComponent::NotifyMoveSound(ETTMEvaMoveSound Sound, float Speed)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UWorld* World = GetWorld();
	const int32 Index = static_cast<int32>(Sound);
	if (!Character || !World || Character->bClientUpdating || Index < 0 || Index >= static_cast<int32>(ETTMEvaMoveSound::Count))
	{
		return;
	}
	if ((Sound == ETTMEvaMoveSound::HullBump && Speed < HullBumpMinSpeedCmS)
		|| (Sound == ETTMEvaMoveSound::TetherTwang && Speed < TetherTwangMinSpeedCmS))
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const double Repeat = MoveSoundRepeatSeconds * (Sound == ETTMEvaMoveSound::TetherTwang ? 2.0 : 1.0);
	if (Now - LastMoveSoundTime[Index] < Repeat)
	{
		return;
	}
	LastMoveSoundTime[Index] = Now;
	PlayMoveSound(Sound);
	if (Character->HasAuthority())
	{
		MulticastMoveSound(static_cast<uint8>(Sound));
	}
}

void UEvaTetherComponent::MulticastMoveSound_Implementation(uint8 Sound)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || Character->HasAuthority() || Character->IsLocallyControlled() || Sound >= static_cast<uint8>(ETTMEvaMoveSound::Count))
	{
		return;
	}
	PlayMoveSound(static_cast<ETTMEvaMoveSound>(Sound));
}

void UEvaTetherComponent::PlayMoveSound(ETTMEvaMoveSound Sound)
{
	const AActor* Owner = GetOwner();
	const TCHAR* Name = TTMEvaTetherLocal::TTMEvaTetherMoveSoundName(Sound);
	if (!Owner || !Name || IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	if (USoundBase* Wave = TTMEva::LoadEvaSfx(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Wave, Owner->GetActorLocation());
	}
}

void UEvaTetherComponent::UpdateLoopSounds()
{
	using namespace TTMEvaTetherLocal;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	const UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement());
	USceneComponent* Body = Character->GetRootComponent();
	// Hand over hand: moving on a rail (proxies: the replicated rail and velocity), with a little hysteresis
	bool bHands = false;
	if (Move && Move->IsOnRail() && !Move->IsBraced())
	{
		const float Speed = Move->Velocity.Size();
		const bool bWasOn = RailHandsAudio && RailHandsAudio->IsPlaying();
		bHands = Speed > (bWasOn ? RailHandsStopSpeedCmS : RailHandsStartSpeedCmS);
	}
	TTMEvaTetherUpdateLoop(RailHandsAudio, bHands, TEXT("SFX_RailHands"), Body);
	// The backpack winch: floating, clipped, holding self-reel (replicated to the other machines)
	TTMEvaTetherUpdateLoop(SelfReelAudio, Move && Move->IsSelfReeling() && Reel != nullptr, TEXT("SFX_SelfReel"), Body);
}

void UEvaTetherComponent::PlayPuffLook(const FVector& GasDir, bool bPushOff)
{
	using namespace TTMEvaTetherLocal;
	if (IsNetMode(NM_DedicatedServer) || !GetWorld())
	{
		return;
	}
	// The sound: a random puff variant, plus the springy shove for a push-off
	{
		const UEvaSuitComponent* SoundSuit = UEvaSuitComponent::Get(GetOwner());
		const UStaticMeshComponent* SoundPack = SoundSuit ? SoundSuit->GetBackpackMesh() : nullptr;
		const FVector At = SoundPack && SoundPack->DoesSocketExist(TTMEvaTetherPuffSocket)
			? SoundPack->GetSocketLocation(TTMEvaTetherPuffSocket) : (GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector);
		const FString Variant = FString::Printf(TEXT("SFX_PuffJet_%02d"), FMath::RandRange(1, TTMEvaTetherPuffVariants));
		if (USoundBase* Jet = TTMEva::LoadEvaSfx(*Variant))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Jet, At);
		}
		if (bPushOff)
		{
			if (USoundBase* Shove = TTMEva::LoadEvaSfx(TEXT("SFX_PushOff")))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Shove, GetOwner() ? GetOwner()->GetActorLocation() : At);
			}
		}
	}
	UNiagaraSystem* System = PuffSystemAsset.Get();
	if (!System && !PuffSystemAsset.IsNull())
	{
		// Not imported yet: skip quietly (LoadSynchronous would warn on every puff)
		const FString PackageName = PuffSystemAsset.ToSoftObjectPath().GetLongPackageName();
		if (!PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
		{
			System = PuffSystemAsset.LoadSynchronous();
		}
	}
	if (!System)
	{
		return;
	}
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(GetOwner());
	UStaticMeshComponent* Backpack = Suit ? Suit->GetBackpackMesh() : nullptr;
	UNiagaraComponent* Puff = nullptr;
	if (Backpack && Backpack->DoesSocketExist(TTMEvaTetherPuffSocket))
	{
		Puff = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Backpack, TTMEvaTetherPuffSocket, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::SnapToTarget, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
	}
	else if (const AActor* Owner = GetOwner())
	{
		// No suit art: behind the back
		const FVector Back = Owner->GetActorLocation() - Owner->GetActorForwardVector() * TTMEvaTetherBackOffsetCm
			+ FVector::UpVector * TTMEvaTetherBackUpCm;
		Puff = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Back, GasDir.Rotation(), FVector::OneVector,
			/*bAutoDestroy*/ true, /*bAutoActivate*/ false);
	}
	if (!Puff)
	{
		return;
	}
	Puff->SetVariableVec3(TTMEvaTetherPuffDirectionParam, GasDir);
	Puff->SetVariableFloat(TTMEvaTetherPuffBurstParam, bPushOff ? 1.0f : 0.0f);
	// Behind the wearer: the wearer never sees it (README "NS_SuitPuff")
	Puff->SetOwnerNoSee(Backpack != nullptr);
	Puff->Activate(true);
}

float UEvaTetherComponent::GetLineOutCm() const
{
	const AActor* Owner = GetOwner();
	if (!Reel || !Owner)
	{
		return 0.0f;
	}
	return FTTMEvaTetherPath::Make(this, Reel->GetDRingLocation(), IsOutside(Cast<ACharacter>(Owner))).LengthTo(Owner->GetActorLocation());
}

bool UEvaTetherComponent::GetConstraintDRing(FVector& OutDRing) const
{
	if (Reel)
	{
		OutDRing = Reel->GetDRingLocation();
		return true;
	}
	const AEvaTetherReel* Last = LastReel.Get();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Last && Now - LastUnclipTime <= UEvaPhysicsSettings::GetTuning().SuitGraceSeconds + TTMEvaTetherLocal::TTMEvaTetherUnclipGraceExtraSeconds)
	{
		OutDRing = Last->GetDRingLocation();
		return true;
	}
	return false;
}

uint16 UEvaTetherComponent::GetLimitForMove() const
{
	return static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(LimitCm), 0, 65535));
}

bool UEvaTetherComponent::ServerClipOn(AEvaTetherReel* InReel)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!InReel || !Character || !Character->HasAuthority())
	{
		return false;
	}
	if (Reel == InReel)
	{
		return true;
	}
	if (InReel->GetClippedCharacter() && InReel->GetClippedCharacter() != Character)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s can't clip on to %s: %s is on that line."), *GetNameSafe(Character), *GetNameSafe(InReel),
			*GetNameSafe(InReel->GetClippedCharacter()));
		return false;
	}
	if (Reel)
	{
		ServerUnclip(TEXT("clipping on to another reel"));
	}
	Reel = InReel;
	InReel->ServerSetClippedCharacter(Character);
	// The listen host hears it here (OnRep_Reel is the clients')
	PlayClipOnSound();
	LimitCm = LineLengthCm;
	bLockHeld = false;
	bArrivalReel = false;
	bJammed = false;
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s clipped on to %s (line %.0f m)."), *GetNameSafe(Character), *GetNameSafe(InReel), LineLengthCm / 100.0f);
	return true;
}

void UEvaTetherComponent::ServerUnclip(const TCHAR* Why)
{
	if (!Reel || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (Reel->GetClippedCharacter() == GetOwner())
	{
		Reel->ServerSetClippedCharacter(nullptr);
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s unclipped from %s (%s)."), *GetNameSafe(GetOwner()), *GetNameSafe(Reel), Why);
	LastReel = Reel;
	LastUnclipTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Reel = nullptr;
	bArrivalReel = false;
	bJammed = false;
	bLockHeld = false;
	LimitCm = LineLengthCm;
}

void UEvaTetherComponent::SetMaxLengthCm(float LengthCm)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	LineLengthCm = FMath::RoundToFloat(FMath::Clamp(LengthCm, 200.0f, 6000.0f));
	LimitCm = FMath::Min(LimitCm, LineLengthCm);
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: tether line set to %.1f m."), *GetNameSafe(GetOwner()), LineLengthCm / 100.0f);
}

int32 UEvaTetherComponent::ArrivalReelIn(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 0;
	}
	int32 Count = 0;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		UEvaTetherComponent* Tether = Get(*It);
		if (Tether && Tether->IsClipped() && IsOutside(*It))
		{
			Tether->ServerSetArrivalReel(true);
			++Count;
		}
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Arrival: reeling in %d spacewalker(s)."), Count);
	return Count;
}

void UEvaTetherComponent::ServerSetArrivalReel(bool bOn)
{
	if (GetOwner() && GetOwner()->HasAuthority() && bArrivalReel != bOn)
	{
		bArrivalReel = bOn && IsClipped();
	}
}

void UEvaTetherComponent::ServerSetDownInAirlock(int32 Slot)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	if (UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()))
	{
		Move->ExitEva();
		Move->Velocity = FVector::ZeroVector;
	}
	FVector Spot;
	if (TTMEvaAccess::GetInsideSetDownLocation(this, Slot, Spot))
	{
		Character->TeleportTo(Spot, Character->GetActorRotation(), false, true);
	}
	ServerUnclip(TEXT("set down in the airlock at the docking brake"));
	UE_LOG(LogEVA, Log, TEXT("[EVA] Hauled in by the tether: %s (set down in the airlock)."), *GetNameSafe(Character));
	OnArrivalSetDown.Broadcast(Character);
}

void UEvaTetherComponent::ServerResolveClientTether(bool bClientClipped, uint16 ClientLimitCm, bool bClientArrival, float WindowSeconds,
	bool& bOutClipped, uint16& OutLimitCm, bool& bOutArrival) const
{
	bOutClipped = IsClipped();
	OutLimitCm = bOutClipped ? GetLimitForMove() : 0;
	bOutArrival = bOutClipped && bArrivalReel;

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Oldest = Now - WindowSeconds;
	const float Tolerance = UEvaPhysicsSettings::GetTuning().TetherLimitToleranceCm;

	bool bClippedMatch = bClientClipped == bOutClipped;
	bool bArrivalMatch = bClientArrival == bOutArrival;
	float MinLimit = bOutClipped ? static_cast<float>(OutLimitCm) : TNumericLimits<float>::Max();
	float MaxLimit = bOutClipped ? static_cast<float>(OutLimitCm) : -TNumericLimits<float>::Max();
	for (const FTetherSample& Sample : History)
	{
		if (Sample.Time < Oldest)
		{
			continue;
		}
		bClippedMatch |= Sample.bClipped == bClientClipped;
		if (Sample.bClipped)
		{
			bArrivalMatch |= Sample.bArrival == bClientArrival;
			MinLimit = FMath::Min(MinLimit, static_cast<float>(Sample.LimitCm));
			MaxLimit = FMath::Max(MaxLimit, static_cast<float>(Sample.LimitCm));
		}
	}
	if (!bClippedMatch)
	{
		return;
	}
	if (!bClientClipped)
	{
		bOutClipped = false;
		OutLimitCm = 0;
		bOutArrival = false;
		return;
	}
	const float ClientLimit = static_cast<float>(ClientLimitCm);
	if (MinLimit <= MaxLimit && ClientLimit >= MinLimit - Tolerance && ClientLimit <= MaxLimit + Tolerance)
	{
		bOutClipped = true;
		OutLimitCm = ClientLimitCm;
		bOutArrival = bArrivalMatch ? bClientArrival : bOutArrival;
	}
}

void UEvaTetherComponent::SetSelfReelInput(bool bHeld)
{
	bSelfReelInput = bHeld;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()))
		{
			Move->SetSelfReelInput(bHeld);
		}
	}
}

void UEvaTetherComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		ServerUpdateLimit(DeltaTime);
		ServerRecordHistory();
	}
	UpdateCable();
	UpdateCameraSway(DeltaTime);
	UpdateLoopSounds();
	// The rear door's pawn wall for other players' spacewalkers (the owner and the server do it in the move)
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && Character->GetLocalRole() == ROLE_SimulatedProxy)
	{
		FEvaMovementSim::SyncDoorPawnWall(Character, TTMEvaAccess::IsSuited(Character), IsOutside(Character));
	}
}

void UEvaTetherComponent::ServerUpdateLimit(float DeltaTime)
{
	if (!Reel)
	{
		bJammed = false;
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	const float LineOut = GetLineOutCm();
	const float MinLength = FMath::Min(T.TetherMinLengthCm, LineLengthCm);
	float NewLimit = LimitCm;
	bool bNewJammed = false;

	if (bArrivalReel && Move && !Move->IsOutside())
	{
		// Home: back inside the airlock room
		bArrivalReel = false;
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s reeled back inside by the arrival reel-in."), *GetNameSafe(Character));
	}
	if (bArrivalReel)
	{
		NewLimit = FMath::Max(MinLength, FMath::Min(LimitCm, LineOut) - T.ArrivalReelSpeedCmS * DeltaTime);
	}
	else if (Reel->IsCranking())
	{
		if (Move && Move->IsBraced())
		{
			// A braced spacewalker holds the line: the crank stalls ("LINE JAMMED")
			NewLimit = FMath::Min(LimitCm, FMath::Max(LineOut, MinLength));
			bNewJammed = true;
		}
		else
		{
			NewLimit = FMath::Max(MinLength, FMath::Min(LimitCm, LineOut) - T.CrankSpeedCmS * DeltaTime);
		}
		bLockHeld = Reel->IsLocked();
	}
	else if (Reel->IsLocked())
	{
		if (!bLockHeld)
		{
			// LOCK: the line is held at the length out now
			NewLimit = FMath::Clamp(LineOut, MinLength, LineLengthCm);
			bLockHeld = true;
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s: LOCK holds the line at %.1f m."), *GetNameSafe(Character), NewLimit / 100.0f);
		}
	}
	else
	{
		// Free: the line pays out as they move
		NewLimit = LineLengthCm;
		bLockHeld = false;
	}
	LimitCm = FMath::RoundToFloat(FMath::Clamp(NewLimit, 0.0f, LineLengthCm));
	bJammed = bNewJammed;
}

void UEvaTetherComponent::ServerRecordHistory()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	FTetherSample Sample;
	Sample.Time = Now;
	Sample.bClipped = IsClipped();
	Sample.LimitCm = Sample.bClipped ? GetLimitForMove() : 0;
	Sample.bArrival = Sample.bClipped && bArrivalReel;
	History.Add(Sample);
	int32 Expired = 0;
	while (Expired < History.Num() && History[Expired].Time < Now - TTMEvaTetherLocal::TTMEvaTetherHistorySeconds)
	{
		++Expired;
	}
	if (Expired > 0)
	{
		History.RemoveAt(0, Expired, EAllowShrinking::No);
	}
}

void UEvaTetherComponent::UpdateCable()
{
	using namespace TTMEvaTetherLocal;
	if (!CableMesh)
	{
		return;
	}
	const AActor* Owner = GetOwner();
	if (!Reel || !Owner)
	{
		if (CableInstances > 0)
		{
			CableMesh->ClearInstances();
			CableInstances = 0;
		}
		CableMesh->SetVisibility(false);
		if (CableNearMesh)
		{
			if (CableNearInstances > 0)
			{
				CableNearMesh->ClearInstances();
				CableNearInstances = 0;
			}
			CableNearMesh->SetVisibility(false);
		}
		if (HookMesh)
		{
			HookMesh->SetVisibility(false);
		}
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	// Cosmetic ends: the D-ring mesh's Ring socket and the suit's TetherPoint (the physics path decides the bends: the
	// hatch centre outside, and the hatch rim for a spacewalker behind the hatch plane)
	const FTransform StartAt = Reel->GetCableStartTransform();
	const FTransform EndAt = GetSuitEndTransform();
	const FVector Start = StartAt.GetLocation();
	const FVector Back = EndAt.GetLocation();
	const FVector PawnAt = Owner->GetActorLocation();
	const FTTMEvaTetherPath Path = FTTMEvaTetherPath::Make(this, Reel->GetDRingLocation(), IsOutside(Cast<ACharacter>(Owner)));
	TArray<FVector, TInlineAllocator<4>> Bends;
	Bends.Add(Start);
	if (Path.IsViaHatch(PawnAt))
	{
		Bends.Add(Path.Hatch);
		FVector Rim;
		if (Path.GetWrapPoint(PawnAt, Rim))
		{
			Bends.Add(Rim);
		}
	}
	Bends.Add(Back);
	const int32 Legs = Bends.Num() - 1;
	float Total = 0.0f;
	for (int32 Leg = 0; Leg < Legs; ++Leg)
	{
		Total += static_cast<float>(FVector::Dist(Bends[Leg], Bends[Leg + 1]));
	}
	const float Sag = FMath::Clamp(LimitCm - Total, 0.0f, T.CableMaxSagCm);
	Total = FMath::Max(Total, 1.0f);

	// The art line keeps its 1 m pieces about 1 m long (its twist stays even); the placeholder uses the tuning count.
	// Each leg gets its share (at least one piece); only the last, free leg sags.
	const int32 Segments = FMath::Max(bSegmentArt ? FMath::Clamp(FMath::CeilToInt(Total / TTMEvaTetherSegmentMeshCm), 2, 48)
		: FMath::Clamp(T.CableSegments, 2, 48), Legs);
	TArray<FVector, TInlineAllocator<52>> Points;
	Points.Add(Start);
	int32 Used = 0;
	for (int32 Leg = 0; Leg < Legs; ++Leg)
	{
		const bool bLast = Leg == Legs - 1;
		const float LegCm = static_cast<float>(FVector::Dist(Bends[Leg], Bends[Leg + 1]));
		const int32 Pieces = bLast ? Segments - Used
			: FMath::Clamp(FMath::RoundToInt(Segments * LegCm / Total), 1, Segments - Used - (Legs - 1 - Leg));
		Used += Pieces;
		for (int32 Index = 1; Index <= Pieces; ++Index)
		{
			const float Alpha = static_cast<float>(Index) / Pieces;
			const float Drop = bLast ? 4.0f * Alpha * (1.0f - Alpha) * Sag : 0.0f;
			Points.Add(FMath::Lerp(Bends[Leg], Bends[Leg + 1], Alpha) - FVector::UpVector * Drop);
		}
	}

	// A1: the last CableOwnerHideCm (from the backpack) goes to the owner-no-see mesh, split exactly there
	int32 FirstNear = Points.Num() - 1;
	if (CableNearMesh && T.CableOwnerHideCm > 0.0f)
	{
		float FromBack = 0.0f;
		for (int32 Index = Points.Num() - 1; Index > 0; --Index)
		{
			const float Piece = static_cast<float>(FVector::Dist(Points[Index], Points[Index - 1]));
			if (FromBack + Piece >= T.CableOwnerHideCm)
			{
				const float Cut = (T.CableOwnerHideCm - FromBack) / FMath::Max(Piece, KINDA_SMALL_NUMBER);
				if (Cut > KINDA_SMALL_NUMBER && Cut < 1.0f - KINDA_SMALL_NUMBER)
				{
					Points.Insert(FMath::Lerp(Points[Index], Points[Index - 1], Cut), Index);
					FirstNear = Index;
				}
				else
				{
					FirstNear = Cut >= 1.0f - KINDA_SMALL_NUMBER ? Index - 1 : Index;
				}
				break;
			}
			FromBack += Piece;
			FirstNear = Index - 1;
		}
	}

	const float Thick = T.CableThicknessCm / TTMEvaTetherCylinderSizeCm;
	auto MakePiece = [this, Thick](const FVector& From, const FVector& To)
	{
		const FVector Along = To - From;
		const float Length = Along.Size();
		if (bSegmentArt)
		{
			// SM_Tether_Segment: pivot at the start, 1 m along +X, stretched to the piece
			const FQuat Rotation = Length > KINDA_SMALL_NUMBER ? FRotationMatrix::MakeFromX(Along / Length).ToQuat() : FQuat::Identity;
			return FTransform(Rotation, From, FVector(FMath::Max(Length, 0.1f) / TTMEvaTetherSegmentMeshCm, 1.0f, 1.0f));
		}
		// The cylinder: centred, its axis is Z
		const FQuat Rotation = Length > KINDA_SMALL_NUMBER ? FQuat::FindBetweenNormals(FVector::UpVector, Along / Length) : FQuat::Identity;
		return FTransform(Rotation, (From + To) * 0.5f, FVector(Thick, Thick, FMath::Max(Length, 0.1f) / TTMEvaTetherCylinderSizeCm));
	};
	auto FillMesh = [&Points, &MakePiece](UInstancedStaticMeshComponent* Mesh, int32& InUse, int32 FirstPoint, int32 LastPoint)
	{
		const int32 Needed = FMath::Max(LastPoint - FirstPoint, 0);
		if (InUse != Needed)
		{
			Mesh->ClearInstances();
			for (int32 Index = 0; Index < Needed; ++Index)
			{
				Mesh->AddInstance(FTransform::Identity, true);
			}
			InUse = Needed;
		}
		for (int32 Index = 0; Index < Needed; ++Index)
		{
			Mesh->UpdateInstanceTransform(Index, MakePiece(Points[FirstPoint + Index], Points[FirstPoint + Index + 1]), true,
				Index == Needed - 1, true);
		}
		Mesh->SetVisibility(Needed > 0);
	};
	FillMesh(CableMesh, CableInstances, 0, FirstNear);
	if (CableNearMesh)
	{
		FillMesh(CableNearMesh, CableNearInstances, FirstNear, Points.Num() - 1);
	}

	if (HookMesh && HookMesh->GetInstanceCount() == 2)
	{
		FTransform RingHook = StartAt;
		RingHook.SetScale3D(FVector::OneVector);
		HookMesh->UpdateInstanceTransform(0, RingHook, true, false, true);
		HookMesh->UpdateInstanceTransform(1, EndAt, true, true, true);
		HookMesh->SetVisibility(true);
	}
}

FTransform UEvaTetherComponent::GetSuitEndTransform()
{
	using namespace TTMEvaTetherLocal;
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FTransform::Identity;
	}
	// The suit's backpack (gameplay-coder's UEvaSuitComponent), else any part with the TetherPoint socket
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Owner);
	UStaticMeshComponent* Backpack = Suit ? Suit->GetBackpackMesh() : nullptr;
	if (Backpack && Backpack->DoesSocketExist(TTMEvaTetherPointSocket))
	{
		TetherPointPart = Backpack;
	}
	UStaticMeshComponent* Part = TetherPointPart.Get();
	if (!Part || !Part->IsVisible() || !Part->DoesSocketExist(TTMEvaTetherPointSocket))
	{
		Part = nullptr;
		TInlineComponentArray<UStaticMeshComponent*> Parts(Owner);
		for (UStaticMeshComponent* Candidate : Parts)
		{
			if (Candidate && Candidate != CableMesh && Candidate != CableNearMesh && Candidate != HookMesh && Candidate->IsVisible()
				&& Candidate->DoesSocketExist(TTMEvaTetherPointSocket))
			{
				Part = Candidate;
				break;
			}
		}
		TetherPointPart = Part;
	}
	if (Part)
	{
		FTransform At = Part->GetSocketTransform(TTMEvaTetherPointSocket, RTS_World);
		At.SetScale3D(FVector::OneVector);
		return At;
	}
	// No suit art: behind and above the capsule centre, the hook pointing backward
	const FVector Backward = -Owner->GetActorForwardVector();
	const FVector Back = Owner->GetActorLocation() + Backward * TTMEvaTetherBackOffsetCm + FVector::UpVector * TTMEvaTetherBackUpCm;
	return FTransform(FRotationMatrix::MakeFromX(Backward).ToQuat(), Back);
}

void UEvaTetherComponent::UpdateCameraSway(float DeltaTime)
{
	using namespace TTMEvaTetherLocal;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->IsLocallyControlled())
	{
		return;
	}
	if (!SwayCamera.IsValid())
	{
		SwayCamera = Character->FindComponentByClass<UCameraComponent>();
	}
	UCameraComponent* Camera = SwayCamera.Get();
	if (!Camera)
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement());
	FVector TargetWorld = FVector::ZeroVector;
	if (Move && Move->IsOnRail())
	{
		if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			TargetWorld = (Nav->GetFeltPushWorldCmS2() * T.RailSwayCmPerCmS2).GetClampedToMaxSize(T.RailMaxSwayCm);
		}
	}
	SmoothedSway = FMath::VInterpTo(SmoothedSway, TargetWorld, DeltaTime, TTMEvaTetherSwayInterpSpeed);
	const USceneComponent* Parent = Camera->GetAttachParent();
	const FVector Local = Parent ? Parent->GetComponentTransform().InverseTransformVectorNoScale(SmoothedSway) : SmoothedSway;
	if (!Local.Equals(AppliedSway, 0.01f))
	{
		Camera->AddRelativeLocation(Local - AppliedSway);
		AppliedSway = Local;
	}
}
