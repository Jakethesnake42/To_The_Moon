// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerAIController.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerMotionBridge.h"
#include "Passengers/PassengerPoints.h"
#include "Passengers/PassengerSeat.h"
#include "Cargo/CargoItemComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/ShipMotionBridge.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMPassengerCharLocal
{
	/** Placeholder body until BP_PassengerCharacter sets its own (cooked: /Game/Characters/Mannequins is in
	 *  DirectoriesToAlwaysCook). */
	const TCHAR* const PaxDefaultMeshPath = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");

	/** Within this of a dawdle spot counts as there (cm). */
	constexpr float PaxDawdleArriveCm = 60.0f;

	/** Thrown passengers are knocked down after this long even if they never land (s). */
	constexpr double PaxThrownTimeoutSeconds = 2.5;

	/** A walk request that ended short is retried after this long (s). */
	constexpr double PaxRepathSeconds = 1.0;

	/** A step aside counts as there within this (cm). */
	constexpr float PaxStepArriveCm = 20.0f;

	/** Another passenger in front of a stuck walker counts as in the way within this gap between capsules (cm). */
	constexpr float PaxStuckBlockerGapCm = 40.0f;

	/** Within this (2D) of their seat's stand point they sit. A straight step (StepTo stops on overlap, so it ends at
	 *  its acceptance plus the capsule radius, ~44 cm) always gets this close when nothing is in the way (cm). */
	constexpr float PaxSeatStandArriveCm = 60.0f;

	/** A walk to the seat that ended short (NavMesh acceptance + capsule radius ends ~94 cm short of the stand point,
	 *  which is ~114 cm from the sit point) finishes with a straight step when the stand point is this close and a
	 *  capsule sweep to it is clear (cm). */
	constexpr float PaxSeatStraightApproachCm = 350.0f;

	/** Stuck this many times on the way to the seat: the next stuck check steps straight at the stand point instead of
	 *  re-pathing again. */
	constexpr int32 PaxSeatStraightAfterRepaths = 2;

	/** Re-paths while stuck back off (StuckRepathSeconds, then double each time) up to this (s). */
	constexpr double PaxStuckRepathMaxSeconds = 8.0;

	/** A stuck walker looks this far ahead for a bag or crate in the way (cm). */
	constexpr float PaxLuggageProbeCm = 80.0f;

	bool PaxIsPhaseAtOrAfterLaunch(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
		return Phase != EMissionPhase::None && static_cast<uint8>(Phase) >= static_cast<uint8>(EMissionPhase::Launch);
	}
}

APassengerCharacter::APassengerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UToTheMoonCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);

	// Server-only brain: an AI controller exists on the server only
	AIControllerClass = APassengerAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	GetCapsuleComponent()->InitCapsuleSize(34.0f, 88.0f);
	// Grab and Use traces (Visibility) find passengers: Grab takes their hand, Use on a seated one buckles their seat
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = true;
		Move->RotationRate = FRotator(0.0f, 360.0f, 0.0f);
		Move->MaxWalkSpeed = 220.0f;
		Move->bUseControllerDesiredRotation = false;
	}

	if (USkeletalMeshComponent* BodyMesh = GetMesh())
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> PaxDefaultMesh(TTMPassengerCharLocal::PaxDefaultMeshPath);
		if (PaxDefaultMesh.Succeeded())
		{
			BodyMesh->SetSkeletalMeshAsset(PaxDefaultMesh.Object);
		}
		BodyMesh->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -88.0f), FRotator(0.0f, -90.0f, 0.0f));
	}

#if !UE_BUILD_SHIPPING
	// Debug only: never built in Shipping (every use null-checks it)
	DebugLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DebugLabel"));
	DebugLabel->SetupAttachment(GetCapsuleComponent());
	DebugLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 118.0f));
	DebugLabel->SetHorizontalAlignment(EHTA_Center);
	DebugLabel->SetVerticalAlignment(EVRTA_TextBottom);
	DebugLabel->SetWorldSize(11.0f);
	DebugLabel->SetTextRenderColor(FColor(244, 234, 213));
	DebugLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
#endif

	HatMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HatMesh"));
	HatMesh->SetupAttachment(GetMesh(), TEXT("head"));
	HatMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HatMesh->SetCanEverAffectNavigation(false);
}

void APassengerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APassengerCharacter, NetState);
}

void APassengerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (GetMesh())
	{
		MeshBaseLocation = GetMesh()->GetRelativeLocation();
		MeshBaseRotation = GetMesh()->GetRelativeRotation();
	}
	ShownReactionTime = NetState.ReactionServerTime;
	ShownReaction = NetState.Reaction;
	bShownComplaining = NetState.bComplaining;
	RefreshBody();
}

void APassengerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The leader's capsule stops ignoring us
	if (APawn* Leader = IgnoredLeader.Get())
	{
		if (UPrimitiveComponent* LeaderRoot = Cast<UPrimitiveComponent>(Leader->GetRootComponent()))
		{
			LeaderRoot->IgnoreActorWhenMoving(this, false);
		}
	}
	IgnoredLeader.Reset();
	Super::EndPlay(EndPlayReason);
}

void APassengerCharacter::PlayStateSounds()
{
	const auto IsFall = [](EPassengerReaction R) { return R == EPassengerReaction::Thrown || R == EPassengerReaction::KnockedDown; };

	if (NetState.ReactionServerTime != ShownReactionTime)
	{
		USoundBase* Sound = nullptr;
		if (IsFall(NetState.Reaction) && !IsFall(ShownReaction))
		{
			Sound = FallSound;
		}
		else if (NetState.Reaction == EPassengerReaction::KnockedDown && ShownReaction == EPassengerReaction::Thrown)
		{
			Sound = LandSound;
		}
		if (Sound && !NetState.bRemoved)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
		}
		ShownReactionTime = NetState.ReactionServerTime;
		ShownReaction = NetState.Reaction;
	}

	if (NetState.bComplaining && !bShownComplaining && ComplainSound && !NetState.bRemoved)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ComplainSound, GetActorLocation());
	}
	bShownComplaining = NetState.bComplaining;
}

bool APassengerCharacter::IsBelted() const
{
	return NetState.Seat && NetState.Seat->GetOccupant() == this && NetState.Seat->IsBelted();
}

bool APassengerCharacter::IsOnTheFloor() const
{
	return NetState.Reaction == EPassengerReaction::KnockedDown || NetState.Reaction == EPassengerReaction::Thrown
		|| NetState.Reaction == EPassengerReaction::GettingUp;
}

// ---------------------------------------------------------------------------------------------------------------
// Every machine: body from the replicated state

void APassengerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The label turns to this machine's camera (cosmetic, local)
	if (bShowDebugLabel && DebugLabel && !NetState.bRemoved)
	{
		const APlayerController* LocalPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		if (LocalPC && LocalPC->PlayerCameraManager)
		{
			const FVector ToCamera = LocalPC->PlayerCameraManager->GetCameraLocation() - DebugLabel->GetComponentLocation();
			DebugLabel->SetWorldRotation(FRotator(0.0f, ToCamera.Rotation().Yaw, 0.0f));
		}
		UpdateLabel();
	}

	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}

	ThinkAccumulator += DeltaSeconds;
	if (ThinkAccumulator >= ThinkIntervalSeconds)
	{
		ThinkAccumulator = 0.0f;
		Think();
	}
}

void APassengerCharacter::OnRep_NetState()
{
	PlayStateSounds();
	RefreshBody();
}

void APassengerCharacter::RefreshBody()
{
	if (!bLookApplied && !NetState.PassengerId.IsNone())
	{
		ApplyLook();
	}

	if (NetState.bRemoved)
	{
		// Walked off by the ground crew: gone for everyone until MissionStart destroys it
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		if (DebugLabel)
		{
			DebugLabel->SetVisibility(false);
		}
		UpdateLeaderCollisionIgnore();
		return;
	}

	SetActorHiddenInGame(false);
	UpdateLeaderCollisionIgnore();
	SetActorEnableCollision(true);

	// Collision is not replicated: every machine sets it from the state. Carried = no collision (on the shoulder);
	// seated = traces only (the seat and the people in the aisle are not pushed)
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		const ECollisionEnabled::Type Wanted = NetState.CarriedBy ? ECollisionEnabled::NoCollision
			: (NetState.Seat ? ECollisionEnabled::QueryOnly : ECollisionEnabled::QueryAndPhysics);
		if (Capsule->GetCollisionEnabled() != Wanted)
		{
			Capsule->SetCollisionEnabled(Wanted);
		}
	}

	if (bPoseMeshForReactions && GetMesh())
	{
		FQuat Pose = MeshBaseRotation.Quaternion();
		FVector Offset = MeshBaseLocation;
		switch (NetState.Reaction)
		{
		case EPassengerReaction::KnockedDown:
		case EPassengerReaction::Thrown:
			Pose = FQuat(FVector::ForwardVector, UE_HALF_PI) * Pose;
			break;
		case EPassengerReaction::GettingUp:
			Pose = FQuat(FVector::ForwardVector, UE_HALF_PI * 0.5f) * Pose;
			break;
		case EPassengerReaction::Stumble:
			Pose = FQuat(FVector::RightVector, FMath::DegreesToRadians(15.0f)) * Pose;
			break;
		default:
			if (NetState.Seat)
			{
				Offset.Z -= SeatedMeshDropCm;
			}
			break;
		}
		GetMesh()->SetRelativeLocationAndRotation(Offset, Pose.Rotator());
	}

	UpdateLabel();
}

void APassengerCharacter::ApplyLook()
{
	bLookApplied = true;

	// The roster look (MI_Pax_* on every slot); the tint is only a fallback for a passenger without one. Tiny assets in
	// an always-cooked folder: a synchronous load once per passenger is fine.
	UMaterialInterface* Body = NetState.BodyMaterial.IsNull() ? nullptr : NetState.BodyMaterial.LoadSynchronous();
	if (USkeletalMeshComponent* BodyMesh = GetMesh())
	{
		if (Body)
		{
			for (int32 Slot = 0; Slot < BodyMesh->GetNumMaterials(); ++Slot)
			{
				BodyMesh->SetMaterial(Slot, Body);
			}
		}
		else
		{
			if (!NetState.BodyMaterial.IsNull())
			{
				UE_LOG(LogPassengers, Warning, TEXT("%s: body material %s did not load; using the tint."), *NetState.DisplayName, *NetState.BodyMaterial.ToString());
			}
			if (NetState.Tint.A > 0.0f)
			{
				BodyMesh->SetVectorParameterValueOnMaterials(TintParameterName, FVector(NetState.Tint.R, NetState.Tint.G, NetState.Tint.B));
			}
		}
	}

	if (HatMesh)
	{
		UStaticMesh* Hat = NetState.Hat.IsNull() ? nullptr : NetState.Hat.LoadSynchronous();
		if (!Hat && HatMeshes.IsValidIndex(NetState.HatIndex))
		{
			Hat = HatMeshes[NetState.HatIndex];
		}
		HatMesh->SetStaticMesh(Hat);
	}
}

void APassengerCharacter::UpdateLeaderCollisionIgnore()
{
	// Every machine, from the replicated LedBy: the leader (a predicted player) and the led passenger never block each
	// other, so a led passenger cannot stand in its own leader's way
	APawn* Wanted = (NetState.LedBy && !NetState.bRemoved) ? NetState.LedBy.Get() : nullptr;
	APawn* Old = IgnoredLeader.Get();
	if (Old == Wanted)
	{
		return;
	}

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (Old)
	{
		if (Capsule)
		{
			Capsule->IgnoreActorWhenMoving(Old, false);
		}
		// Leave the leader's side alone while we hang on its shoulder (its movement component owns that ignore)
		UPrimitiveComponent* OldRoot = Cast<UPrimitiveComponent>(Old->GetRootComponent());
		if (OldRoot && GetAttachParentActor() != Old)
		{
			OldRoot->IgnoreActorWhenMoving(this, false);
		}
	}
	if (Wanted)
	{
		if (Capsule)
		{
			Capsule->IgnoreActorWhenMoving(Wanted, true);
		}
		if (UPrimitiveComponent* WantedRoot = Cast<UPrimitiveComponent>(Wanted->GetRootComponent()))
		{
			WantedRoot->IgnoreActorWhenMoving(this, true);
		}
	}
	IgnoredLeader = Wanted;
}

void APassengerCharacter::UpdateLabel()
{
	if (!DebugLabel)
	{
		return;
	}

	DebugLabel->SetVisibility(bShowDebugLabel && !NetState.bRemoved);
	if (!bShowDebugLabel || NetState.PassengerId.IsNone())
	{
		return;
	}

	FString Where;
	if (NetState.Seat)
	{
		Where = FString::Printf(TEXT("%s  %s"), *NetState.Seat->GetSeatId().ToString(), IsBelted() ? TEXT("BELT") : TEXT("NO BELT"));
	}
	else
	{
		Where = FString::Printf(TEXT("(%s)  NO BELT"), *NetState.AssignedSeat.ToString());
	}

	FString Extra;
	if (NetState.Reaction != EPassengerReaction::None)
	{
		Extra = FString::Printf(TEXT("<br>%s"), *UPassengerManifestComponent::GetReactionName(NetState.Reaction).ToUpper());
	}
	else if (NetState.bComplaining)
	{
		Extra = NetState.Seat ? FString() : FString(TEXT("<br>HMPH!"));
	}

	const FString Label = FString::Printf(TEXT("%s<br>%s%s"), *NetState.DisplayName, *Where, *Extra);
	if (Label != ShownLabel)
	{
		ShownLabel = Label;
		DebugLabel->SetText(FText::FromString(Label));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: setup and orders from the manifest

void APassengerCharacter::InitPassenger(const FPassengerRosterEntry& InRoster, const FPassengerRunTuning& InTuning)
{
	Tuning = InTuning;
	NetState.PassengerId = InRoster.PassengerId;
	NetState.DisplayName = InRoster.DisplayName;
	NetState.ShortName = InRoster.ShortName;
	NetState.AssignedSeat = InRoster.AssignedSeat;
	NetState.Tint = InRoster.Tint;
	NetState.HatIndex = InRoster.HatIndex;

	// The look: the roster's own, else the brief's fixed look for this id (P-01..P-06)
	TSoftObjectPtr<UMaterialInterface> DefaultMaterial;
	TSoftObjectPtr<UStaticMesh> DefaultHat;
	FPassengerRosterEntry::GetDefaultLook(InRoster.PassengerId, DefaultMaterial, DefaultHat);
	NetState.BodyMaterial = InRoster.BodyMaterial.IsNull() ? DefaultMaterial : InRoster.BodyMaterial;
	NetState.Hat = InRoster.Hat.IsNull() ? DefaultHat : InRoster.Hat;
	NetState.Status = EPassengerStatus::AtGate;
	Goal = EPassengerGoal::Wait;
	SetWalkSpeed(Tuning.WalkSpeedCmS);
	CommitNetState();
}

void APassengerCharacter::CommitNetState()
{
	ForceNetUpdate();
	PlayStateSounds();
	RefreshBody();
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		Manifest->NotifyPassengerChanged();
	}
}

void APassengerCharacter::SetStatus(EPassengerStatus NewStatus)
{
	if (NetState.Status != NewStatus)
	{
		NetState.Status = NewStatus;
		ForceNetUpdate();
	}
}

void APassengerCharacter::Release(bool bInDawdle, bool bInWrongSeat)
{
	if (bReleased)
	{
		return;
	}

	// Mid step-aside in the queue: back to waiting first, so the release below sees it
	if (Goal == EPassengerGoal::StepAside)
	{
		if (APassengerAIController* AI = GetPassengerController())
		{
			AI->StopWalking();
		}
		Goal = GoalBeforeStep == EPassengerGoal::StepAside ? EPassengerGoal::Wait : GoalBeforeStep;
	}

	bReleased = true;
	bWillDawdle = bInDawdle;
	bWantsWrongSeat = bInWrongSeat;
	NextRepathTime = 0.0;

	// A dawdler picks one dawdle point on the way (none in the level: straight to the seat)
	if (bWillDawdle)
	{
		TArray<APassengerDawdlePoint*> Points;
		for (TActorIterator<APassengerDawdlePoint> It(GetWorld()); It; ++It)
		{
			Points.Add(*It);
		}
		if (Points.Num() > 0)
		{
			APassengerDawdlePoint* Point = Points[FMath::RandRange(0, Points.Num() - 1)];
			DawdlePoint = Point;
			const FVector2D Spread = FMath::RandPointInCircle(Point->RadiusCm);
			DawdleSpot = Point->GetActorLocation() + FVector(Spread.X, Spread.Y, 0.0f);
			Goal = EPassengerGoal::ToDawdle;
		}
		else
		{
			bWillDawdle = false;
		}
	}

	if (!bWillDawdle && Goal == EPassengerGoal::Wait)
	{
		Goal = EPassengerGoal::ToSeat;
	}
	CommitNetState();
}

void APassengerCharacter::ForceDawdle()
{
	if (!bReleased)
	{
		Release(true, false);
		return;
	}
	if (NetState.Seat || NetState.LedBy || NetState.CarriedBy)
	{
		return;
	}
	bWillDawdle = false;
	Goal = EPassengerGoal::Wait;
	bReleased = false;
	Release(true, bWantsWrongSeat);
}

void APassengerCharacter::FinalCall(bool bOutsideShip)
{
	if (!bOutsideShip)
	{
		return;
	}

	bHurry = true;
	if (Goal == EPassengerGoal::StepAside && (GoalBeforeStep == EPassengerGoal::ToDawdle || GoalBeforeStep == EPassengerGoal::Dawdling))
	{
		GoalBeforeStep = EPassengerGoal::ToSeat;
	}
	if (Goal == EPassengerGoal::ToDawdle || Goal == EPassengerGoal::Dawdling)
	{
		Goal = EPassengerGoal::ToSeat;
		NextRepathTime = 0.0;
		if (APassengerAIController* AI = GetPassengerController())
		{
			AI->StopWalking();
		}
	}
	if (Goal != EPassengerGoal::Follow)
	{
		SetWalkSpeed(Tuning.HurrySpeedCmS);
	}
}

void APassengerCharacter::SetLeftBehind()
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	Goal = EPassengerGoal::StandStill;
	NetState.Status = EPassengerStatus::LeftBehind;
	NetState.bComplaining = true;
	CommitNetState();
}

void APassengerCharacter::RemoveFromPlay()
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	DetachFromSeatOrCarrier();
	NetState.LedBy = nullptr;
	NetState.CarriedBy = nullptr;
	NetState.bRemoved = true;
	Goal = EPassengerGoal::StandStill;
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
	CommitNetState();
}

void APassengerCharacter::DetachFromSeatOrCarrier()
{
	if (APassengerSeat* Seat = NetState.Seat)
	{
		if (Seat->GetOccupant() == this)
		{
			Seat->SetOccupant(nullptr);
		}
		NetState.Seat = nullptr;
	}
	if (GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
	}
}

bool APassengerCharacter::SitIn(APassengerSeat* Seat)
{
	if (!Seat || (!Seat->IsFree() && Seat->GetOccupant() != this) || NetState.bRemoved)
	{
		return false;
	}

	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	if (NetState.Seat != Seat)
	{
		DetachFromSeatOrCarrier();
	}

	Seat->SetOccupant(this);
	NetState.Seat = Seat;
	NetState.CarriedBy = nullptr;
	NetState.LedBy = nullptr;
	NetState.bComplaining = false;
	Goal = EPassengerGoal::Seated;
	bWantsWrongSeat = false;

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}

	// Collision to traces-only before the move, so nothing is pushed on the way in
	RefreshBody();
	const FTransform SitTransform = Seat->GetSitTransform();
	SetActorLocationAndRotation(SitTransform.GetLocation(), FRotator(0.0f, SitTransform.Rotator().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	AttachToComponent(Seat->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);

	UE_LOG(LogPassengers, Log, TEXT("%s sat in %s%s."), *NetState.DisplayName, *Seat->GetSeatId().ToString(),
		Seat->GetSeatId() == NetState.AssignedSeat ? TEXT(" (own seat)") : TEXT(" (NOT their seat)"));
	CommitNetState();
	return true;
}

void APassengerCharacter::StandUp(bool bInPlace)
{
	APassengerSeat* Seat = NetState.Seat;
	if (!Seat)
	{
		return;
	}

	const FVector StandLocation = Seat->GetStandLocation();
	DetachFromSeatOrCarrier();
	NetState.Seat = nullptr;
	RefreshBody();

	if (!bInPlace && !TeleportTo(StandLocation, GetActorRotation(), false, false))
	{
		UE_LOG(LogPassengers, Warning, TEXT("%s: no room in front of seat %s; stood up in place."), *NetState.DisplayName, *Seat->GetSeatId().ToString());
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	Goal = EPassengerGoal::StandStill;
	CommitNetState();
}

void APassengerCharacter::StartFollow(APawn* Leader)
{
	if (NetState.Seat)
	{
		StandUp(false);
	}

	NetState.LedBy = Leader;
	NetState.bComplaining = false;
	EnsureCanMove();
	Goal = EPassengerGoal::Follow;
	LostGripSince = -1.0;
	NextRepathTime = 0.0;
	bWantsWrongSeat = false;
	SetWalkSpeed(Tuning.LedMaxSpeedCmS);
	CommitNetState();
}

void APassengerCharacter::StopFollow()
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	NetState.LedBy = nullptr;
	LostGripSince = -1.0;
	EnsureCanMove();
	if (Goal == EPassengerGoal::Follow)
	{
		Goal = EPassengerGoal::StandStill;
	}
	SetWalkSpeed(bHurry ? Tuning.HurrySpeedCmS : Tuning.WalkSpeedCmS);
	CommitNetState();
}

void APassengerCharacter::StartCarry(APawn* Carrier)
{
	if (!Carrier)
	{
		return;
	}

	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	DetachFromSeatOrCarrier();

	NetState.LedBy = nullptr;
	NetState.CarriedBy = Carrier;
	NetState.Reaction = EPassengerReaction::None;
	NetState.bComplaining = false;
	Goal = EPassengerGoal::Carried;
	bWantsWrongSeat = false;

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}

	// Collision off first (RefreshBody), then onto the shoulder: the carrier's capsule never touches ours
	RefreshBody();
	AttachToComponent(Carrier->GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeLocation(CarryOffset);
	SetActorRelativeRotation(CarryRotation);
	CommitNetState();
}

void APassengerCharacter::PutDownAt(const FVector& Location, TOptional<float> FacingYaw)
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	const float Yaw = FacingYaw.IsSet() ? FacingYaw.GetValue() : GetActorRotation().Yaw;
	if (GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	NetState.CarriedBy = nullptr;

	// Collision back on (RefreshBody reads CarriedBy), then onto the spot the caller found clear
	RefreshBody();
	SetActorLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);

	// Falling, so they land on whatever is below (a put-down from a shoulder or a mid-air drop alike)
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Falling);
	}
	Goal = EPassengerGoal::StandStill;
	ProgressAnchorTime = -1.0;
	CommitNetState();
}

bool APassengerCharacter::IsCapsuleClearAt(const FVector& Location, const AActor* AlsoIgnore) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return false;
	}

	// A hair smaller than the capsule, so a spot touching a wall (a sweep's end) still counts as clear
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxCapsuleClear), false, this);
	if (AlsoIgnore)
	{
		Params.AddIgnoredActor(AlsoIgnore);
	}
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 1.0f),
		FMath::Max(1.0f, Capsule->GetScaledCapsuleHalfHeight() - 1.0f));
	return !World->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Pawn, Shape, Params);
}

void APassengerCharacter::EnsureCanMove()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move && Move->MovementMode == MOVE_None && !NetState.Seat && !NetState.CarriedBy && !NetState.bRemoved)
	{
		Move->SetMovementMode(MOVE_Falling);
	}
}

void APassengerCharacter::DebugPlaceAt(const FVector& Location)
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	DetachFromSeatOrCarrier();
	NetState.CarriedBy = nullptr;
	RefreshBody();
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Falling);
	}
	Goal = EPassengerGoal::StandStill;
	ProgressAnchorTime = -1.0;
	CommitNetState();
}

void APassengerCharacter::React(EPassengerReaction Reaction, const FVector& Velocity)
{
	if (NetState.bRemoved || NetState.CarriedBy || Reaction == EPassengerReaction::None)
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}

	const bool bFall = Reaction == EPassengerReaction::Thrown || Reaction == EPassengerReaction::KnockedDown;
	if (Reaction == EPassengerReaction::Thrown && NetState.Seat)
	{
		// Out of the seat (the belt was open): the seat is free again
		DetachFromSeatOrCarrier();
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->SetMovementMode(MOVE_Walking);
		}
	}

	if (bFall)
	{
		++NetState.Tumbles;
		LastFallTime = Now;
		bComplainAfterReaction = true;
		Goal = EPassengerGoal::StandStill;
	}

	SetReaction(Reaction);
	TTMPassengerMotionBridge::LaunchPassenger(this, Velocity, Reaction != EPassengerReaction::Stumble);

	UE_LOG(LogPassengers, Log, TEXT("%s: %s (tumbles %d)."), *NetState.DisplayName, *UPassengerManifestComponent::GetReactionName(Reaction), NetState.Tumbles);
}

void APassengerCharacter::SetReaction(EPassengerReaction NewReaction)
{
	NetState.Reaction = NewReaction;
	NetState.ReactionServerTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	CommitNetState();
}

void APassengerCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	// physics-netcode's launch: the caller knocks the passenger down when it lands
	if (HasAuthority() && NetState.Reaction == EPassengerReaction::Thrown)
	{
		SetReaction(EPassengerReaction::KnockedDown);
	}
}

void APassengerCharacter::ResumeOwnGoal(bool bComplain)
{
	if (NetState.bRemoved)
	{
		return;
	}

	EnsureCanMove();
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	if (NetState.Status == EPassengerStatus::LeftBehind)
	{
		Goal = EPassengerGoal::StandStill;
	}
	else if (NetState.Seat)
	{
		Goal = EPassengerGoal::Seated;
	}
	else if (TTMPassengerCharLocal::PaxIsPhaseAtOrAfterLaunch(this))
	{
		// In flight nobody finds their own way back: the crew has to lead them ("That was rough!")
		Goal = EPassengerGoal::StandStill;
		NetState.bComplaining = bComplain;
	}
	else if (!bReleased)
	{
		Goal = EPassengerGoal::Wait;
	}
	else
	{
		Goal = EPassengerGoal::ToSeat;
		NetState.bComplaining = false;
		NextRepathTime = 0.0;
	}

	SetWalkSpeed(bHurry ? Tuning.HurrySpeedCmS : Tuning.WalkSpeedCmS);
	CommitNetState();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the brain

APassengerAIController* APassengerCharacter::GetPassengerController() const
{
	return Cast<APassengerAIController>(GetController());
}

void APassengerCharacter::SetWalkSpeed(float SpeedCmS)
{
	// A server-driven NPC: no client prediction to break, so its own walk speed is written directly (the "never write
	// MaxWalkSpeed" rule is for player characters)
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = SpeedCmS;
	}
}

bool APassengerCharacter::IsInsideShip() const
{
	bool bKnown = false;
	const bool bInside = TTMShipMotionBridge::IsPointInShip(this, GetActorLocation(), bKnown);
	return bKnown && bInside;
}

void APassengerCharacter::Think()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	if (NetState.Reaction != EPassengerReaction::None)
	{
		ThinkReaction(Now);
		return;
	}

	ThinkNudge(Now);

	APassengerAIController* AI = GetPassengerController();
	switch (Goal)
	{
	case EPassengerGoal::StepAside:
		ThinkStepAside(Now);
		break;

	case EPassengerGoal::ToDawdle:
		if (FVector::Dist2D(GetActorLocation(), DawdleSpot) <= TTMPassengerCharLocal::PaxDawdleArriveCm
			|| (AI && !AI->IsWalking() && Now >= NextRepathTime && NextRepathTime > 0.0 && FVector::Dist2D(GetActorLocation(), DawdleSpot) <= 200.0f))
		{
			if (AI)
			{
				AI->StopWalking();
			}
			Goal = EPassengerGoal::Dawdling;
			GoalUntil = Now + FMath::FRandRange(Tuning.DawdleMinSeconds, FMath::Max(Tuning.DawdleMinSeconds, Tuning.DawdleMaxSeconds));
			UE_LOG(LogPassengers, Log, TEXT("%s is dawdling at %s for %.0f s."), *NetState.DisplayName,
				DawdlePoint.IsValid() ? *DawdlePoint->Label : TEXT("a dawdle point"), GoalUntil - Now);
			CommitNetState();
		}
		else if (AI && !AI->IsWalking() && Now >= NextRepathTime)
		{
			AI->WalkTo(DawdleSpot, TTMPassengerCharLocal::PaxDawdleArriveCm * 0.5f);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
		}
		break;

	case EPassengerGoal::Dawdling:
		if (Now >= GoalUntil)
		{
			Goal = EPassengerGoal::ToSeat;
			NextRepathTime = 0.0;
		}
		break;

	case EPassengerGoal::ToSeat:
		ThinkToSeat(Now);
		break;

	case EPassengerGoal::Follow:
		ThinkFollow(Now);
		break;

	default:
		break;
	}

	ThinkStuck(Now);
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the nudge (Decision 3), stepping off bags, stuck walkers

bool APassengerCharacter::IsIdleStanding() const
{
	if (NetState.bRemoved || NetState.Seat || NetState.LedBy || NetState.CarriedBy || NetState.Reaction != EPassengerReaction::None
		|| GetAttachParentActor())
	{
		return false;
	}
	switch (Goal)
	{
	case EPassengerGoal::Wait:
	case EPassengerGoal::Dawdling:
	case EPassengerGoal::StandStill:
		return true;
	case EPassengerGoal::ToSeat:
		// Waiting by their taken seat ("That's my seat!")
		return NetState.bComplaining;
	default:
		return false;
	}
}

bool APassengerCharacter::IsStandingOnCargo() const
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround())
	{
		return false;
	}
	const UPrimitiveComponent* Floor = Move->CurrentFloor.HitResult.GetComponent();
	const AActor* FloorActor = Move->CurrentFloor.HitResult.GetActor();
	return (Floor && Floor->IsSimulatingPhysics()) || (FloorActor && FloorActor->FindComponentByClass<UCargoItemComponent>());
}

void APassengerCharacter::ThinkNudge(double Now)
{
	if (!IsIdleStanding() || Now < NextNudgeTime)
	{
		return;
	}

	const FVector Location = GetActorLocation();

	// On top of a bag or crate (pushed up by one): walk off it onto the floor
	if (IsStandingOnCargo())
	{
		RequestStepAside(Location - GetActorForwardVector() * 10.0f, GetActorForwardVector(), TEXT("off a bag"));
		return;
	}

	// A crew member walking into them (input or velocity toward them, capsules touching)
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	const float MyRadius = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
	const float MyHalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
	for (const APlayerState* CrewState : GameState->PlayerArray)
	{
		const ACharacter* Crew = CrewState ? Cast<ACharacter>(CrewState->GetPawn()) : nullptr;
		if (!Crew || Crew == NetState.LedBy || !Crew->GetCapsuleComponent())
		{
			continue;
		}

		const FVector CrewLocation = Crew->GetActorLocation();
		FVector Delta = Location - CrewLocation;
		if (FMath::Abs(Delta.Z) > MyHalfHeight + Crew->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())
		{
			continue;
		}
		Delta.Z = 0.0f;
		const float Gap = Delta.Size() - MyRadius - Crew->GetCapsuleComponent()->GetScaledCapsuleRadius();
		if (Gap > Tuning.NudgeContactCm)
		{
			continue;
		}

		// A blocked player's velocity slides along us; their input (the server has it from the moves) still points at us
		const FVector Velocity = Crew->GetVelocity().GetSafeNormal2D() * Crew->GetVelocity().Size2D();
		const FVector Accel = Crew->GetCharacterMovement() ? Crew->GetCharacterMovement()->GetCurrentAcceleration() : FVector::ZeroVector;
		const bool bPushing = !Accel.IsNearlyZero() || Velocity.Size() >= Tuning.NudgeMinCrewSpeedCmS;
		const FVector PushDir = (!Accel.IsNearlyZero() ? Accel : Velocity).GetSafeNormal2D();
		if (bPushing && FVector::DotProduct(PushDir, Delta.GetSafeNormal()) >= 0.3f)
		{
			RequestStepAside(CrewLocation, PushDir, TEXT("crew walked into them"));
			return;
		}
	}
}

bool APassengerCharacter::RequestStepAside(const FVector& BlockerLocation, const FVector& BlockerDirection, const TCHAR* Why)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!HasAuthority() || !IsIdleStanding() || Now < NextNudgeTime)
	{
		return false;
	}

	FVector Spot;
	if (!FindStepSpot(BlockerLocation, BlockerDirection, Spot))
	{
		// Nowhere to go: try again a little later
		NextNudgeTime = Now + Tuning.NudgeCooldownSeconds;
		UE_LOG(LogPassengers, Verbose, TEXT("%s: nudged (%s) but has nowhere to step."), *NetState.DisplayName, Why);
		return false;
	}

	GoalBeforeStep = Goal;
	GoalUntilBeforeStep = GoalUntil;
	StartStepTo(Spot, Why);
	return true;
}

void APassengerCharacter::StartStepTo(const FVector& Spot, const TCHAR* Why)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Goal = EPassengerGoal::StepAside;
	StepSpot = Spot;
	StepUntil = Now + Tuning.NudgeStepSeconds;
	NextNudgeTime = StepUntil + Tuning.NudgeCooldownSeconds;
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StepTo(Spot, TTMPassengerCharLocal::PaxStepArriveCm * 0.5f);
	}
	UE_LOG(LogPassengers, Log, TEXT("%s steps aside (%s) to %s."), *NetState.DisplayName, Why, *Spot.ToCompactString());
}

void APassengerCharacter::ThinkStepAside(double Now)
{
	APassengerAIController* AI = GetPassengerController();
	const bool bThere = FVector::Dist2D(GetActorLocation(), StepSpot) <= TTMPassengerCharLocal::PaxStepArriveCm;
	const bool bStopped = AI && !AI->IsWalking() && Now >= StepUntil - Tuning.NudgeStepSeconds + 0.3;
	if (!bThere && !bStopped && Now < StepUntil)
	{
		return;
	}

	if (AI)
	{
		AI->StopWalking();
	}
	// Back to what they were doing (a dawdle keeps its end time; a walk re-paths from here)
	Goal = GoalBeforeStep == EPassengerGoal::StepAside ? EPassengerGoal::StandStill : GoalBeforeStep;
	GoalUntil = GoalUntilBeforeStep;
	NextRepathTime = 0.0;
	ProgressAnchorTime = -1.0;
}

bool APassengerCharacter::FindStepSpot(const FVector& BlockerLocation, const FVector& BlockerDirection, FVector& OutSpot) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return false;
	}

	const FVector Location = GetActorLocation();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	FVector Dir = BlockerDirection.GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = (Location - BlockerLocation).GetSafeNormal2D();
	}
	if (Dir.IsNearlyZero())
	{
		Dir = GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Side(-Dir.Y, Dir.X, 0.0f);
	// The side we already lean toward first, out of the blocker's line
	const float Sign = FVector::DotProduct(Location - BlockerLocation, Side) >= 0.0f ? 1.0f : -1.0f;
	const float Step = Tuning.NudgeStepCm;

	// Sideways (into a seat row gap or against the wall), twice as far, diagonally ahead, then ahead up the aisle
	const FVector Candidates[] = {
		Location + Side * Sign * Step,
		Location - Side * Sign * Step,
		Location + Side * Sign * Step * 2.0f,
		Location - Side * Sign * Step * 2.0f,
		Location + (Dir + Side * Sign).GetSafeNormal() * Step * 1.4f,
		Location + (Dir - Side * Sign).GetSafeNormal() * Step * 1.4f,
		Location + Dir * Step * 2.5f,
	};

	bool bKnown = false;
	const bool bInside = TTMShipMotionBridge::IsPointInShip(this, Location, bKnown) && bKnown;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxStepAside), false, this);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Radius - 2.0f), FMath::Max(1.0f, HalfHeight - 2.0f));

	for (const FVector& Candidate : Candidates)
	{
		// Never out of the ship (through the doorway) from inside it
		bool bCandidateKnown = false;
		if (bInside && !(TTMShipMotionBridge::IsPointInShip(this, Candidate, bCandidateKnown) && bCandidateKnown))
		{
			continue;
		}

		// Room to stand there, and a clear straight walk to it (walls, seats, crew, other passengers, bags)
		if (!IsCapsuleClearAt(Candidate))
		{
			continue;
		}
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, Location, Candidate, FQuat::Identity, ECC_Pawn, Shape, Params))
		{
			continue;
		}

		// Real floor under it (not a bag or crate, not a deep drop); from on top of a trunk the floor is up to ~60 cm lower
		FHitResult Floor;
		const FVector FeetEnd = Candidate - FVector(0.0f, 0.0f, HalfHeight + 120.0f);
		if (!World->LineTraceSingleByChannel(Floor, Candidate, FeetEnd, ECC_WorldStatic, Params)
			|| (Floor.GetComponent() && Floor.GetComponent()->IsSimulatingPhysics())
			|| (Floor.GetActor() && Floor.GetActor()->FindComponentByClass<UCargoItemComponent>()))
		{
			continue;
		}

		OutSpot = Candidate;
		return true;
	}
	return false;
}

void APassengerCharacter::ThinkStuck(double Now)
{
	// Only walkers that want to move: to a seat (not waiting by a taken one), to a dawdle point, after a leader
	const bool bWantsToMove = NetState.Reaction == EPassengerReaction::None && !NetState.Seat && !NetState.CarriedBy
		&& (Goal == EPassengerGoal::ToDawdle || (Goal == EPassengerGoal::ToSeat && !NetState.bComplaining)
			|| (Goal == EPassengerGoal::Follow && NetState.LedBy
				&& FVector::Dist2D(GetActorLocation(), NetState.LedBy->GetActorLocation()) > Tuning.LeadFollowDistanceCm + 40.0f));
	if (!bWantsToMove)
	{
		ProgressAnchorTime = -1.0;
		StuckRepaths = 0;
		return;
	}

	const FVector Location = GetActorLocation();
	if (ProgressAnchorTime < 0.0 || FVector::Dist2D(Location, ProgressAnchor) >= Tuning.StuckDistanceCm)
	{
		ProgressAnchor = Location;
		ProgressAnchorTime = Now;
		return;
	}

	const double StuckFor = Now - ProgressAnchorTime;
	APassengerAIController* AI = GetPassengerController();

	FVector WantDir = FVector::ZeroVector;
	if (Goal == EPassengerGoal::Follow && NetState.LedBy)
	{
		WantDir = NetState.LedBy->GetActorLocation() - Location;
	}
	else if (AI)
	{
		WantDir = AI->GetImmediateMoveDestination() - Location;
	}
	WantDir = WantDir.GetSafeNormal2D();

	// Ask a standing passenger in front to step aside
	if (StuckFor >= Tuning.StuckAskSeconds && Now - LastStuckAskTime >= Tuning.StuckAskSeconds)
	{
		LastStuckAskTime = Now;
		const float MyRadius = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
		for (TActorIterator<APassengerCharacter> It(GetWorld()); It; ++It)
		{
			APassengerCharacter* Other = *It;
			if (Other == this || !Other->IsIdleStanding())
			{
				continue;
			}
			const FVector ToOther = Other->GetActorLocation() - Location;
			const float OtherRadius = Other->GetCapsuleComponent() ? Other->GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
			if (FMath::Abs(ToOther.Z) > 100.0f || ToOther.Size2D() - MyRadius - OtherRadius > TTMPassengerCharLocal::PaxStuckBlockerGapCm)
			{
				continue;
			}
			if (WantDir.IsNearlyZero() || FVector::DotProduct(ToOther.GetSafeNormal2D(), WantDir) >= 0.3f)
			{
				Other->RequestStepAside(Location, WantDir, TEXT("a passenger needs to pass"));
			}
		}
	}

	// Still stuck: re-path (from on top of a bag: walk off it first); twice on the way to a dawdle point: give it up;
	// twice on the way to the seat: step straight at it. Re-paths back off (2, 4, 8, 8... s): a passenger jammed behind
	// a bag in the aisle waits for the crew to clear it without spamming the log.
	const double MaxRepathAfter = FMath::Max(static_cast<double>(Tuning.StuckRepathSeconds), TTMPassengerCharLocal::PaxStuckRepathMaxSeconds);
	const double RepathAfter = FMath::Min(static_cast<double>(Tuning.StuckRepathSeconds) * static_cast<double>(1 << FMath::Clamp(StuckRepaths, 0, 6)),
		MaxRepathAfter);
	if (StuckFor >= RepathAfter)
	{
		const double NextRepathAfter = FMath::Min(RepathAfter * 2.0, MaxRepathAfter);
		++StuckRepaths;
		ProgressAnchor = Location;
		ProgressAnchorTime = Now;

		if (!bComplainedAboutLuggage && IsLuggageAhead(WantDir))
		{
			bComplainedAboutLuggage = true;
			UE_LOG(LogPassengers, Log, TEXT("%s: Someone's luggage is in the aisle!"), *NetState.DisplayName);
		}

		APassengerSeat* OwnSeat = Goal == EPassengerGoal::ToSeat ? APassengerSeat::FindById(this, NetState.AssignedSeat) : nullptr;
		if (Goal == EPassengerGoal::ToDawdle && StuckRepaths >= 2)
		{
			UE_LOG(LogPassengers, Log, TEXT("%s gives up on dawdling (stuck); heading to the seat."), *NetState.DisplayName);
			Goal = EPassengerGoal::ToSeat;
			StuckRepaths = 0;
		}
		else if (OwnSeat && StuckRepaths >= TTMPassengerCharLocal::PaxSeatStraightAfterRepaths && !IsStandingOnCargo())
		{
			// Re-pathing has not got them there: straight at the stand point; ThinkToSeat sits them once it ends close
			UE_LOG(LogPassengers, Log, TEXT("%s is stuck (%s); stepping straight to the seat (next try in %.0f s)."), *NetState.DisplayName,
				*DescribeGoal(), NextRepathAfter);
			StepToSeatStand(OwnSeat);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
			return;
		}
		else
		{
			UE_LOG(LogPassengers, Log, TEXT("%s is stuck (%s); re-pathing (next try in %.0f s)."), *NetState.DisplayName, *DescribeGoal(),
				NextRepathAfter);
		}

		if (AI)
		{
			AI->StopWalking();
		}
		NextRepathTime = 0.0;

		FVector Spot;
		if (Goal != EPassengerGoal::Follow && IsStandingOnCargo() && FindStepSpot(Location - GetActorForwardVector() * 10.0f, GetActorForwardVector(), Spot))
		{
			GoalBeforeStep = Goal;
			GoalUntilBeforeStep = GoalUntil;
			StartStepTo(Spot, TEXT("off a bag"));
		}
	}
}

void APassengerCharacter::ThinkToSeat(double Now)
{
	APassengerAIController* AI = GetPassengerController();
	const FVector Location = GetActorLocation();
	APassengerSeat* OwnSeat = APassengerSeat::FindById(this, NetState.AssignedSeat);

	// Wrong seat: the first free seat that comes close once inside
	if (bWantsWrongSeat && IsInsideShip())
	{
		if (APassengerSeat* Wrong = APassengerSeat::FindFreeSeatNear(this, Location, Tuning.WrongSeatNoticeRadiusCm, OwnSeat))
		{
			SitIn(Wrong);
			return;
		}
	}

	if (!OwnSeat)
	{
		// No seat with their ticket's id: walk into the cabin and wait
		const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
		if (Volume && AI && !AI->IsWalking() && Now >= NextRepathTime && !IsInsideShip())
		{
			AI->WalkTo(Volume->GetActorLocation(), 100.0f);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
		}
		return;
	}

	// At the seat: near its sit point, at its stand point, or a walk there ended within the sit radius of the stand point
	// after a straight step (a bag, a passenger or a seat corner in the way: as close as it gets). Never needs the exact
	// stand point: a NavMesh walk stops its acceptance radius + capsule radius short of it (Docs/Gotchas.md).
	const FVector StandLocation = OwnSeat->GetStandLocation();
	const float DistSit = FVector::Dist2D(Location, OwnSeat->GetSitTransform().GetLocation());
	const float DistStand = FVector::Dist2D(Location, StandLocation);
	const bool bWalkEnded = AI && !AI->IsWalking() && Now >= NextRepathTime;
	const bool bAtSeat = DistSit <= Tuning.OwnSeatSitRadiusCm || DistStand <= TTMPassengerCharLocal::PaxSeatStandArriveCm
		|| (bWalkEnded && SeatStraightSteps > 0 && DistStand <= Tuning.OwnSeatSitRadiusCm);
	if (bAtSeat)
	{
		if (OwnSeat->IsFree())
		{
			SitIn(OwnSeat);
			return;
		}

		// "That's my seat!": wait by it until the crew sorts it out
		if (!NetState.bComplaining)
		{
			if (AI)
			{
				AI->StopWalking();
			}
			NetState.bComplaining = true;
			UE_LOG(LogPassengers, Log, TEXT("%s: someone is in my seat (%s)!"), *NetState.DisplayName, *OwnSeat->GetSeatId().ToString());
			CommitNetState();
		}
		return;
	}

	if (NetState.bComplaining)
	{
		NetState.bComplaining = false;
		CommitNetState();
	}

	if (!bWalkEnded)
	{
		return;
	}

	// Close: the last bit straight when nothing is in the way (the NavMesh walk ends short of the stand point; a re-path
	// from there is already "at goal" and goes nowhere). Within the sit radius but blocked: sit from here.
	const FVector StandAtMyHeight(StandLocation.X, StandLocation.Y, Location.Z);
	if (DistStand <= TTMPassengerCharLocal::PaxSeatStraightApproachCm && HasClearStraightWalk(StandAtMyHeight, OwnSeat))
	{
		StepToSeatStand(OwnSeat);
	}
	else if (DistStand <= Tuning.OwnSeatSitRadiusCm)
	{
		// Counts as the straight step: sits (or complains) next Think through bAtSeat
		SeatStraightSteps = FMath::Max(SeatStraightSteps, 1);
		return;
	}
	else
	{
		SeatStraightSteps = 0;
		AI->WalkTo(StandLocation, Tuning.OwnSeatSitRadiusCm * 0.5f);
	}
	NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
}

void APassengerCharacter::StepToSeatStand(const APassengerSeat* Seat)
{
	APassengerAIController* AI = GetPassengerController();
	if (!AI || !Seat)
	{
		return;
	}
	const FVector Stand = Seat->GetStandLocation();
	++SeatStraightSteps;
	AI->StepTo(FVector(Stand.X, Stand.Y, GetActorLocation().Z), TTMPassengerCharLocal::PaxStepArriveCm * 0.5f);
	UE_LOG(LogPassengers, Verbose, TEXT("%s steps straight to seat %s (%.0f cm)."), *NetState.DisplayName, *Seat->GetSeatId().ToString(),
		FVector::Dist2D(GetActorLocation(), Stand));
}

bool APassengerCharacter::HasClearStraightWalk(const FVector& To, const AActor* AlsoIgnore) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxStraightWalk), false, this);
	if (AlsoIgnore)
	{
		Params.AddIgnoredActor(AlsoIgnore);
	}
	// A little thinner and shorter than the capsule, so the floor and a wall it already touches do not count
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 4.0f),
		FMath::Max(1.0f, Capsule->GetScaledCapsuleHalfHeight() - 4.0f));
	FHitResult Hit;
	return !World->SweepSingleByChannel(Hit, GetActorLocation(), To, FQuat::Identity, ECC_Pawn, Shape, Params);
}

bool APassengerCharacter::IsLuggageAhead(const FVector& Dir) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Dir2D = Dir.GetSafeNormal2D();
	if (!World || !Capsule || Dir2D.IsNearlyZero())
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxLuggageAhead), false, this);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 2.0f),
		FMath::Max(1.0f, Capsule->GetScaledCapsuleHalfHeight() - 4.0f));
	const FVector Start = GetActorLocation();
	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Start, Start + Dir2D * TTMPassengerCharLocal::PaxLuggageProbeCm, FQuat::Identity, ECC_Pawn, Shape, Params);
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Component = Hit.GetComponent();
		const AActor* Actor = Hit.GetActor();
		if ((Component && Component->IsSimulatingPhysics()) || (Actor && Actor->FindComponentByClass<UCargoItemComponent>()))
		{
			return true;
		}
	}
	return false;
}

void APassengerCharacter::ThinkFollow(double Now)
{
	APawn* Leader = NetState.LedBy;
	if (!Leader)
	{
		ResumeOwnGoal(false);
		return;
	}

	const float Dist = FVector::Dist(GetActorLocation(), Leader->GetActorLocation());
	if (Dist > Tuning.LostGripDistanceCm)
	{
		if (LostGripSince < 0.0)
		{
			LostGripSince = Now;
		}
		else if (Now - LostGripSince >= Tuning.LostGripSeconds)
		{
			if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
			{
				Manifest->ReleaseLead(this, /*bLostGrip*/ true);
			}
			return;
		}
	}
	else
	{
		LostGripSince = -1.0;
	}

	APassengerAIController* AI = GetPassengerController();
	if (AI && Dist > Tuning.LeadFollowDistanceCm + 15.0f && (!AI->IsWalking() || Now >= NextRepathTime))
	{
		AI->FollowActor(Leader, Tuning.LeadFollowDistanceCm);
		NextRepathTime = Now + 0.5;
	}
}

void APassengerCharacter::ThinkReaction(double Now)
{
	const double Elapsed = Now - NetState.ReactionServerTime;
	switch (NetState.Reaction)
	{
	case EPassengerReaction::Stumble:
		if (Elapsed >= Tuning.StumbleSeconds)
		{
			SetReaction(EPassengerReaction::None);
			NextRepathTime = 0.0;
		}
		break;

	case EPassengerReaction::Thrown:
		if ((Elapsed > 0.3 && GetCharacterMovement() && !GetCharacterMovement()->IsFalling()) || Elapsed > TTMPassengerCharLocal::PaxThrownTimeoutSeconds)
		{
			SetReaction(EPassengerReaction::KnockedDown);
		}
		break;

	case EPassengerReaction::KnockedDown:
		if (Elapsed >= Tuning.KnockedDownSeconds)
		{
			SetReaction(EPassengerReaction::GettingUp);
		}
		break;

	case EPassengerReaction::GettingUp:
		if (Elapsed >= Tuning.GettingUpSeconds)
		{
			NetState.Reaction = EPassengerReaction::None;
			ResumeOwnGoal(bComplainAfterReaction);
			bComplainAfterReaction = false;
		}
		break;

	default:
		break;
	}
}

FString APassengerCharacter::DescribeGoal() const
{
	switch (Goal)
	{
	case EPassengerGoal::Wait:			return bReleased ? TEXT("waiting") : TEXT("in the gate queue");
	case EPassengerGoal::ToDawdle:		return FString::Printf(TEXT("wandering to %s"), DawdlePoint.IsValid() ? *DawdlePoint->Label : TEXT("a dawdle point"));
	case EPassengerGoal::Dawdling:		return FString::Printf(TEXT("dawdling at %s"), DawdlePoint.IsValid() ? *DawdlePoint->Label : TEXT("a dawdle point"));
	case EPassengerGoal::ToSeat:		return FString::Printf(TEXT("walking to seat %s%s%s"), *NetState.AssignedSeat.ToString(),
											bHurry ? TEXT(" (hurrying)") : TEXT(""), bWantsWrongSeat ? TEXT(" (will take a wrong seat)") : TEXT(""));
	case EPassengerGoal::Follow:		return FString::Printf(TEXT("led by %s"), *GetNameSafe(NetState.LedBy));
	case EPassengerGoal::Carried:		return FString::Printf(TEXT("carried by %s"), *GetNameSafe(NetState.CarriedBy));
	case EPassengerGoal::Seated:		return TEXT("seated");
	case EPassengerGoal::StandStill:	return NetState.bComplaining ? TEXT("standing, complaining") : TEXT("standing");
	case EPassengerGoal::StepAside:		return TEXT("stepping aside");
	default:							return TEXT("?");
	}
}
