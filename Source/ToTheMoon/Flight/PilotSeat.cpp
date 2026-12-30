// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PilotSeat.h"
#include "Vitals/CrewSpectate.h"
#include "Physics/CrewBodyBridge.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Damage/ShipDamageComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Physics/GrabberComponent.h"
#include "ToTheMoonCharacter.h"
#include "ToTheMoonPlayerController.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "EVA/EvaAirlock.h"
#include "Docking/DockingControlComponent.h"
#include "Flight/HullCamMonitor.h"
#include "Flight/ShipFlyDamageTypes.h"

#define LOCTEXT_NAMESPACE "PilotSeat"

namespace TTMPilotSeatLocal
{
	/**
	 *  F7a: what the damage does to the flying, in one line for the pilot panel (empty when nothing): "Port thruster out:
	 *  she pulls left.", the engine cap and the red line, the blind glass. bOutAmber: a warning the pilot should act on.
	 */
	FString PilotSeatFlyDamageLine(const UObject* WorldContextObject, const UShipNavComponent& Nav, bool bAuto, bool& bOutAmber)
	{
		bOutAmber = false;
		const FShipFlyDamageState& Fly = Nav.GetFlyDamageState();
		TArray<FString> Parts;
		if (Fly.bActive && !Fly.bDebugOff)
		{
			const bool bLeft = Fly.PullSide == EShipPullSide::Left;
			const EShipPodFlyState Pod = bLeft ? Fly.LeftPod : Fly.RightPod;
			if (Fly.PullSide == EShipPullSide::Left || Fly.PullSide == EShipPullSide::Right)
			{
				Parts.Add(FString::Printf(TEXT("%s thruster %s: she pulls %s%s."), bLeft ? TEXT("Port") : TEXT("Starboard"),
					Pod == EShipPodFlyState::Broken ? TEXT("out") : TEXT("dented"), bLeft ? TEXT("left") : TEXT("right"),
					Pod == EShipPodFlyState::Broken ? TEXT("") : TEXT(" a little")));
				bOutAmber = !bAuto;
			}
			else if (Fly.PullSide == EShipPullSide::Both)
			{
				Parts.Add(TEXT("Both thrusters hurt: no pull, but she turns slow and heavy."));
			}
			if (bAuto && Fly.bAutoWeave)
			{
				Parts.Add(TEXT("AUTO leans and weaves to hold the line."));
			}
			if (Fly.bCapOn)
			{
				if (Fly.bOverRedLine && !bAuto)
				{
					Parts.Add(FString::Printf(TEXT("PAST THE RED LINE: no faster than %.0f m/s, and she coughs more. Ease off!"), Fly.CapSpeedMs));
					bOutAmber = true;
				}
				else
				{
					Parts.Add(FString::Printf(TEXT("ENGINE LIMIT %.0f m/s: keep the lever under the red line."), Fly.CapSpeedMs));
				}
			}
		}
		if (AHullCamMonitor::IsPilotGlassBlindInFlight(WorldContextObject))
		{
			Parts.Add(TEXT("Glass blocked: fly by the hull camera (5 NOSE) or AUTO."));
		}
		return FString::Join(Parts, TEXT("  "));
	}

	/** The brief's seat sockets (UE axes: the kit's +Y, the pilot's left, is UE -Y), used when the mesh has none. */
	const FName PilotSeatSitSocket(TEXT("SitPoint"));
	const FName PilotSeatEyeSocket(TEXT("PilotEye"));
	const FName PilotSeatExitSocket(TEXT("ExitPoint"));
	const FVector PilotSeatSitFallback(5.0f, 0.0f, 47.0f);
	const FVector PilotSeatEyeFallback(18.0f, 0.0f, 122.0f);
	const FVector PilotSeatExitFallback(0.0f, -80.0f, 0.0f);

	/** Above the pilot input contexts of the template (priority 0), so the pilot keys win while seated. */
	constexpr int32 PilotSeatInputPriority = 100;

	/** Server watchdog rate (s) and how far the pawn may be from its seated spot before it counts as moved off (cm). */
	constexpr double PilotSeatWatchdogSeconds = 0.25;
	constexpr float PilotSeatMovedOffCm = 60.0f;

	/** Stand-up spot: this far above the floor point the capsule's bottom goes (cm). */
	constexpr float PilotSeatExitLiftCm = 2.0f;

	/** Lane offset share (of the half width) that counts as "off course" on the panel hint (the console lamp has its own). */
	constexpr float PilotSeatOffCourseFraction = 0.9f;

	/** Every seat that has begun play, in any world (PIE runs several): registered in BeginPlay, removed in EndPlay. The
	 *  per-frame lookups (Use trace, prompts, HUD panel, console) walk this instead of a TActorIterator. Game thread only. */
	TArray<TWeakObjectPtr<APilotSeat>>& PilotSeatRegistry()
	{
		static TArray<TWeakObjectPtr<APilotSeat>> Seats;
		return Seats;
	}

	/** The player's display name (what the scoreboard shows), else the pawn's object name. */
	FString DescribePilot(const APawn* Pawn)
	{
		const APlayerState* State = Pawn ? Pawn->GetPlayerState() : nullptr;
		const FString Name = State ? State->GetPlayerName() : FString();
		return !Name.IsEmpty() ? Name : (Pawn ? Pawn->GetName() : FString(TEXT("someone")));
	}

	void TellPilot(APlayerController* User, const FText& Message)
	{
		if (Message.IsEmpty())
		{
			return;
		}
		UE_LOG(LogShipNav, Log, TEXT("[Deck] %s (to %s)"), *Message.ToString(), *GetNameSafe(User ? User->PlayerState.Get() : nullptr));
		if (User)
		{
			User->ClientMessage(Message.ToString());
		}
	}

	UCameraComponent* FindPawnCamera(APawn* Pawn)
	{
		if (AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(Pawn))
		{
			if (UCameraComponent* Camera = Character->GetFirstPersonCameraComponent())
			{
				return Camera;
			}
		}
		return Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	}

	const TCHAR* NavModeWord(EShipNavMode Mode)
	{
		switch (Mode)
		{
		case EShipNavMode::Parked:  return TEXT("parked");
		case EShipNavMode::Ascent:  return TEXT("launch");
		case EShipNavMode::Flight:  return TEXT("flight");
		case EShipNavMode::Docking: return TEXT("docking");
		case EShipNavMode::Docked:  return TEXT("docked");
		case EShipNavMode::Taxi:    return TEXT("taxi");
		case EShipNavMode::TakeoffRoll: return TEXT("takeoff");
		case EShipNavMode::Climb:   return TEXT("climb");
		default:                    return TEXT("?");
		}
	}
}

APilotSeat::APilotSeat()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SeatMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SeatMesh"));
	SeatMesh->SetupAttachment(Root);
	SeatMesh->SetCanEverAffectNavigation(false);

	SitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SitPoint"));
	SitPoint->SetupAttachment(SeatMesh);
	SitPoint->SetRelativeLocation(TTMPilotSeatLocal::PilotSeatSitFallback);

	PilotEye = CreateDefaultSubobject<USceneComponent>(TEXT("PilotEye"));
	PilotEye->SetupAttachment(SeatMesh);
	PilotEye->SetRelativeLocation(TTMPilotSeatLocal::PilotSeatEyeFallback);

	ExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(SeatMesh);
	ExitPoint->SetRelativeLocation(TTMPilotSeatLocal::PilotSeatExitFallback);

	// Over the pan and the back, under the eye point (the pilot's own look-down at the console never hits it)
	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(36.0f, 36.0f, 42.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 56.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetGenerateOverlapEvents(false);
	UseZone->SetCanEverAffectNavigation(false);

	SeatMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_FlightDeck_PilotSeat")));
}

void APilotSeat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APilotSeat, SeatState);
}

void APilotSeat::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	ApplySeatMesh();
	SnapPointsToSockets();
}

void APilotSeat::BeginPlay()
{
	Super::BeginPlay();

	TTMPilotSeatLocal::PilotSeatRegistry().AddUnique(this);

	// The mesh may have been imported after the seat was placed
	ApplySeatMesh();
	SnapPointsToSockets();

	// Initial replicated values arrive before BeginPlay and never fire OnRep: seed the sound counter, then pose
	ShownChangeCount = SeatState.ChangeCount;
	ApplySeatState();
}

void APilotSeat::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndLocalPilot();

	if (HasAuthority() && SeatState.Pawn && EndPlayReason == EEndPlayReason::Destroyed)
	{
		ServerLeave(TEXT("the seat was removed"), false);
	}
	if (APawn* Bound = BoundPawn.Get())
	{
		Bound->OnDestroyed.RemoveDynamic(this, &APilotSeat::HandleSeatedPawnDestroyed);
	}
	BoundPawn.Reset();

	TTMPilotSeatLocal::PilotSeatRegistry().RemoveAll([this](const TWeakObjectPtr<APilotSeat>& Seat)
	{
		return !Seat.IsValid() || Seat.Get() == this;
	});

	Super::EndPlay(EndPlayReason);
}

void APilotSeat::ApplySeatMesh()
{
	bUsingFallbackMesh = false;
	if (!SeatMesh)
	{
		return;
	}
	if (UStaticMesh* Own = TTMFlightDeckAssets::LoadMeshIfPresent(SeatMeshAsset))
	{
		if (SeatMesh->GetStaticMesh() != Own)
		{
			SeatMesh->SetStaticMesh(Own);
		}
		return;
	}
	if (UStaticMesh* Fallback = TTMFlightDeckAssets::LoadMeshIfPresent(FallbackSeatMeshAsset))
	{
		if (SeatMesh->GetStaticMesh() != Fallback)
		{
			SeatMesh->SetStaticMesh(Fallback);
		}
		bUsingFallbackMesh = true;
	}
}

void APilotSeat::SnapPointsToSockets()
{
	if (!bSnapPointsToMeshSockets || !SeatMesh)
	{
		return;
	}

	auto Snap = [this](USceneComponent* Point, const FName Socket, const FVector& Fallback)
	{
		if (!Point)
		{
			return;
		}
		if (!bUsingFallbackMesh && SeatMesh->DoesSocketExist(Socket))
		{
			Point->AttachToComponent(SeatMesh, FAttachmentTransformRules::KeepRelativeTransform, Socket);
			Point->SetRelativeTransform(FTransform::Identity);
		}
		else
		{
			Point->AttachToComponent(SeatMesh, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			Point->SetRelativeLocationAndRotation(Fallback, FRotator::ZeroRotator);
		}
	};
	Snap(SitPoint, TTMPilotSeatLocal::PilotSeatSitSocket, TTMPilotSeatLocal::PilotSeatSitFallback);
	Snap(PilotEye, EyeSocketName, TTMPilotSeatLocal::PilotSeatEyeFallback);
	Snap(ExitPoint, TTMPilotSeatLocal::PilotSeatExitSocket, ExitPointFallback);
}

// ---------------------------------------------------------------------------------------------------------------------
// Any side

APilotSeat* APilotSeat::FindSeatOccupiedBy(const APawn* Pawn)
{
	if (!Pawn)
	{
		return nullptr;
	}
	// A pawn lives in one world, so matching it is enough (no world filter needed)
	for (const TWeakObjectPtr<APilotSeat>& Weak : TTMPilotSeatLocal::PilotSeatRegistry())
	{
		APilotSeat* Seat = Weak.Get();
		if (Seat && Seat->SeatState.Pawn == Pawn)
		{
			return Seat;
		}
	}
	return nullptr;
}

FVector APilotSeat::GetSeatedPawnLocation(const APawn* Pawn) const
{
	// The capsule goes where the pawn's eyes (location + BaseEyeHeight, what the server's Use checks use) are at PilotEye.
	// The standing body sinks into the seat and the floor until there is a seated pose (placeholder).
	const FVector Eye = PilotEye ? PilotEye->GetComponentLocation() : GetActorLocation();
	return Eye - FVector(0.0f, 0.0f, Pawn ? Pawn->BaseEyeHeight : 64.0f);
}

FRotator APilotSeat::GetSeatFacing() const
{
	return FRotator(0.0f, GetActorRotation().Yaw + SeatFacingYawOffsetDeg, 0.0f);
}

void APilotSeat::OnRep_SeatState()
{
	ApplySeatState();
}

void APilotSeat::ApplySeatState()
{
	// One sound per change (never for the state a late joiner finds)
	if (static_cast<uint8>(ShownChangeCount) != SeatState.ChangeCount || ShownChangeCount < 0)
	{
		if (ShownChangeCount >= 0)
		{
			PlaySeatSound(SeatState.Pawn != nullptr);
		}
		ShownChangeCount = SeatState.ChangeCount;
	}

	APawn* Wanted = SeatState.Pawn;
	APawn* Had = AppliedPawn.Get();
	if (Had != Wanted)
	{
		if (Had)
		{
			ReleasePawnLocally(Had);
		}
		AppliedPawn = Wanted;
		if (Wanted)
		{
			SeatPawnLocally(Wanted);
		}
	}

	// The local pilot's pawn was destroyed (no release ran for it): give the input and look limits back
	if (bLocalPilotActive && (!LocalPilotPawn.IsValid() || LocalPilotPawn.Get() != Wanted))
	{
		EndLocalPilot();
	}
}

void APilotSeat::SeatPawnLocally(APawn* Pawn)
{
	if (!Pawn)
	{
		return;
	}

	// The body faces the seat's forward; looking around turns only the camera (server and owning client must agree)
	Pawn->bUseControllerRotationYaw = false;
	OnSeatedPoseChanged(Pawn, true);

	// The owning client puts itself in the seat too, so the server's next correction finds it already there
	if (!HasAuthority() && Pawn->IsLocallyControlled())
	{
		Pawn->TeleportTo(GetSeatedPawnLocation(Pawn), GetSeatFacing(), false, true);
		if (ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
				Movement->SetMovementMode(MOVE_None);
			}
		}
	}

	if (Pawn->IsLocallyControlled())
	{
		BeginLocalPilot(Pawn);
	}
}

void APilotSeat::ReleasePawnLocally(APawn* Pawn)
{
	if (!IsValid(Pawn))
	{
		return;
	}
	OnSeatedPoseChanged(Pawn, false);

	// Give the body its yaw rule back, unless a scripted roll has the cabin gravity turned (F2): the roll owns the rotation
	// rules then (controller yaw off) and restores the yaw rule itself when it ends. Only the roll turns a crew member's
	// gravity (UToTheMoonCharacterMovementComponent::ApplyRollMoveGravity). Same on the server and the owning client.
	const ACharacter* SeatedCharacter = Cast<ACharacter>(Pawn);
	const UCharacterMovementComponent* SeatedMovement = SeatedCharacter ? SeatedCharacter->GetCharacterMovement() : nullptr;
	if (SeatedMovement && SeatedMovement->HasCustomGravity())
	{
		Pawn->bUseControllerRotationYaw = false;
	}
	else if (const APawn* Defaults = Pawn->GetClass()->GetDefaultObject<APawn>())
	{
		Pawn->bUseControllerRotationYaw = Defaults->bUseControllerRotationYaw;
	}

	if (!HasAuthority() && Pawn->IsLocallyControlled())
	{
		if (ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->SetMovementMode(MOVE_Walking);
			}
		}
		const FVector Exit = SeatState.ExitLocation;
		if (!Exit.IsNearlyZero())
		{
			Pawn->TeleportTo(Exit, Pawn->GetActorRotation(), false, true);
		}
	}

	if (bLocalPilotActive && LocalPilotPawn.Get() == Pawn)
	{
		EndLocalPilot();
	}
}

void APilotSeat::PlaySeatSound(bool bSat) const
{
	USoundBase* Sound = bSat ? SitSound.Get() : (StandSound ? StandSound.Get() : SitSound.Get());
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}

void APilotSeat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority() && SeatState.Pawn)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now >= NextWatchdogTime)
		{
			NextWatchdogTime = Now + TTMPilotSeatLocal::PilotSeatWatchdogSeconds;
			ServerCheckSeated();
		}
	}

	// A client whose own pawn was seated before its controller arrived (rare): start flying once it is ours
	APawn* Seated = SeatState.Pawn;
	if (!bLocalPilotActive && Seated && AppliedPawn.Get() == Seated && Seated->IsLocallyControlled())
	{
		Seated->bUseControllerRotationYaw = false;
		if (!HasAuthority())
		{
			// The server's corrections bring the pawn to the seat; just stop the client walking away from it
			ACharacter* Character = Cast<ACharacter>(Seated);
			UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
			if (Movement && Movement->MovementMode != MOVE_None)
			{
				Movement->StopMovementImmediately();
				Movement->SetMovementMode(MOVE_None);
			}
		}
		BeginLocalPilot(Seated);
	}

	if (bLocalPilotActive)
	{
		UpdateLocalPilot(DeltaSeconds);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// IUseInteractable

FText APilotSeat::GetUsePrompt() const
{
	return bCopilotSeat ? LOCTEXT("PromptSitCopilot", "Sit in the copilot seat") : LOCTEXT("PromptSit", "Sit in the pilot seat");
}

FText APilotSeat::GetUsePromptFor(const APlayerController* User) const
{
	if (User && SeatState.Pawn && SeatState.Pawn == User->GetPawn())
	{
		return bCopilotSeat ? LOCTEXT("PromptLeaveCopilot", "Leave the copilot seat") : LOCTEXT("PromptLeave", "Leave the pilot seat");
	}
	return GetUsePrompt();
}

bool APilotSeat::CanUse(const APlayerController* User) const
{
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	if (SeatState.Pawn)
	{
		return SeatState.Pawn == Pawn;
	}
	return FindSeatOccupiedBy(Pawn) == nullptr;
}

bool APilotSeat::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}

	// The pilot getting up
	if (SeatState.Pawn == Pawn)
	{
		return true;
	}

	if (SeatState.Pawn)
	{
		OutRefusal = FText::Format(bCopilotSeat ? LOCTEXT("RefuseTakenCopilot", "[Ship] {0} is in the copilot seat.") : LOCTEXT("RefuseTaken", "[Ship] {0} is in the pilot seat."),
			FText::FromString(TTMPilotSeatLocal::DescribePilot(SeatState.Pawn)));
		return false;
	}
	if (FindSeatOccupiedBy(Pawn))
	{
		// Seated in the other seat: no swapping across the pedestal
		OutRefusal = bCopilotSeat ? LOCTEXT("RefuseSeatedCopilot", "[Ship] Get up first ([Space]), then take the copilot seat.")
			: LOCTEXT("RefuseSeatedPilot", "[Ship] Get up first ([Space]), then take the pilot seat.");
		return false;
	}

	// Both hands go on the yoke
	if (const AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(Pawn))
	{
		if (Character->GetGrabber() && Character->GetGrabber()->IsHolding())
		{
			OutRefusal = LOCTEXT("RefuseHolding", "[Ship] Put down what you're holding before you take the controls.");
			return false;
		}
	}
	if (const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		if (Manifest->FindLedBy(Pawn) || Manifest->FindCarriedBy(Pawn))
		{
			OutRefusal = LOCTEXT("RefusePassenger", "[Ship] Let go of the passenger before you take the controls.");
			return false;
		}
	}
	// Stage 17 V2.6: a crewmate over the shoulder
	if (TTMCrewBody::GetCarriedCrew(Cast<ACharacter>(Pawn)))
	{
		OutRefusal = LOCTEXT("RefuseCarryingCrew", "[Ship] Set your crewmate down before you take the controls.");
		return false;
	}
	return true;
}

void APilotSeat::OnUseCompleted(APlayerController* User)
{
	if (!HasAuthority() || !User)
	{
		return;
	}

	if (SeatState.Pawn && SeatState.Pawn == User->GetPawn())
	{
		ServerLeave(TEXT("used the seat"));
		return;
	}

	FText Refusal;
	if (!ServerSit(User, Refusal))
	{
		TTMPilotSeatLocal::TellPilot(User, Refusal);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Server

bool APilotSeat::ServerSit(APlayerController* User, FText& OutRefusal)
{
	APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!HasAuthority() || !Pawn)
	{
		return false;
	}
	if (SeatState.Pawn == Pawn)
	{
		return true;
	}
	if (!CanStartUse(User, OutRefusal))
	{
		return false;
	}

	ServerSitFromLocation = Pawn->GetActorLocation();
	OnSeatedPoseChanged(Pawn, true);

	// Teleport first, then movement None: the teleport's floor check would switch a None character to Falling
	Pawn->TeleportTo(GetSeatedPawnLocation(Pawn), GetSeatFacing(), false, true);
	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_None);
		}
	}

	SeatState.Pawn = Pawn;
	SeatState.ExitLocation = FVector::ZeroVector;
	++SeatState.ChangeCount;

	BoundPawn = Pawn;
	Pawn->OnDestroyed.AddUniqueDynamic(this, &APilotSeat::HandleSeatedPawnDestroyed);

	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (bCopilotSeat)
	{
		// The copilot never takes the nav controls (eyes and hands for the pilot)
	}
	else if (Nav)
	{
		Nav->SetPilot(Pawn);
	}
	else
	{
		UE_LOG(LogShipNav, Warning, TEXT("[Deck] %s sat in %s, but there is no nav state (game state is not AToTheMoonGameState): the controls do nothing."),
			*TTMPilotSeatLocal::DescribePilot(Pawn), *GetName());
	}

	NextWatchdogTime = GetWorld()->GetTimeSeconds() + 2.0 * TTMPilotSeatLocal::PilotSeatWatchdogSeconds;
	UE_LOG(LogShipNav, Log, TEXT("[Deck] %s sits in %s (nav %s, AUTO %s)."), *TTMPilotSeatLocal::DescribePilot(Pawn), *GetName(),
		Nav ? TTMPilotSeatLocal::NavModeWord(Nav->GetNavMode()) : TEXT("none"), (Nav && Nav->IsAutopilotOn()) ? TEXT("on") : TEXT("off"));

	ForceNetUpdate();
	ApplySeatState();
	return true;
}

void APilotSeat::ServerLeave(const TCHAR* Why, bool bMoveToExit)
{
	if (!HasAuthority() || !SeatState.Pawn)
	{
		return;
	}

	APawn* Pawn = SeatState.Pawn;
	const bool bPawnAlive = IsValid(Pawn) && !Pawn->IsActorBeingDestroyed();

	if (APawn* Bound = BoundPawn.Get())
	{
		Bound->OnDestroyed.RemoveDynamic(this, &APilotSeat::HandleSeatedPawnDestroyed);
	}
	BoundPawn.Reset();

	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (Nav && !bCopilotSeat)
	{
		// Only clears the nav pilot if it is still this pawn (NavPilot debug may have handed it to someone else)
		Nav->ClearPilot(Pawn);
	}

	FVector Exit = FVector::ZeroVector;
	if (bPawnAlive)
	{
		// The seat's pose off first (the gunner seat's capsule back to full size before the stand-up teleport)
		OnSeatedPoseChanged(Pawn, false);
		if (ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				// Walking before the teleport, so the teleport's floor check keeps them on their feet
				Movement->SetMovementMode(MOVE_Walking);
			}
		}
		if (bMoveToExit)
		{
			ServerMoveToExit(Pawn);
		}
		Exit = Pawn->GetActorLocation();
	}

	const bool bDrifting = !bCopilotSeat && Nav && !Nav->IsAutopilotOn() && Nav->GetNavMode() == EShipNavMode::Flight;
	APlayerController* PC = bPawnAlive ? Cast<APlayerController>(Pawn->GetController()) : nullptr;

	UE_LOG(LogShipNav, Log, TEXT("[Deck] %s leaves %s: %s%s."), *TTMPilotSeatLocal::DescribePilot(bPawnAlive ? Pawn : nullptr), *GetName(), Why,
		bDrifting ? TEXT(" (AUTO off: the ship drifts)") : TEXT(""));

	SeatState.Pawn = nullptr;
	SeatState.ExitLocation = Exit;
	++SeatState.ChangeCount;
	ForceNetUpdate();
	ApplySeatState();

	if (bDrifting && PC)
	{
		TTMPilotSeatLocal::TellPilot(PC, LOCTEXT("LeftDrifting", "[Ship] You left the controls with AUTO off: the ship will drift."));
	}
}

void APilotSeat::HandleSeatedPawnDestroyed(AActor* DestroyedActor)
{
	if (DestroyedActor && DestroyedActor == SeatState.Pawn)
	{
		ServerLeave(TEXT("pilot gone (disconnected or destroyed)"), false);
	}
}

void APilotSeat::ServerCheckSeated()
{
	APawn* Pawn = SeatState.Pawn;
	if (!Pawn)
	{
		return;
	}
	if (!IsValid(Pawn) || Pawn->IsActorBeingDestroyed())
	{
		ServerLeave(TEXT("pilot gone"), false);
		return;
	}
	if (!Pawn->GetController())
	{
		ServerLeave(TEXT("pilot lost their controller"), false);
		return;
	}
	if (FVector::DistSquared(Pawn->GetActorLocation(), GetSeatedPawnLocation(Pawn)) > FMath::Square(TTMPilotSeatLocal::PilotSeatMovedOffCm))
	{
		ServerLeave(TEXT("moved out of the seat"), false);
		return;
	}
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!bCopilotSeat && Nav && Nav->GetPilotPawn() != Pawn)
	{
		ServerLeave(TEXT("someone else has the nav controls"));
		return;
	}

	// Something switched the seated character out of None (a teleport's floor check): put it back
	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		if (Movement && Movement->MovementMode != MOVE_None)
		{
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_None);
		}
	}
}

bool APilotSeat::ServerMoveToExit(APawn* Pawn)
{
	if (!Pawn)
	{
		return false;
	}

	const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(Pawn->GetRootComponent());
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
	const FVector Lift(0.0f, 0.0f, HalfHeight + TTMPilotSeatLocal::PilotSeatExitLiftCm);
	const FRotator Facing = GetSeatFacing();

	// The brief's stand point (the pilot's left), the same spot on the right, then where they sat down from
	const FVector ExitWorld = ExitPoint ? ExitPoint->GetComponentLocation() : GetActorLocation();
	const FVector ExitLocal = GetActorTransform().InverseTransformPosition(ExitWorld);
	const FVector MirrorWorld = GetActorTransform().TransformPosition(FVector(ExitLocal.X, -ExitLocal.Y, ExitLocal.Z));
	const FVector Candidates[] = { ExitWorld + Lift, MirrorWorld + Lift, ServerSitFromLocation };

	for (const FVector& Candidate : Candidates)
	{
		// With the check: the engine nudges the spot or refuses it if someone or something is in the way
		if (!Candidate.IsNearlyZero() && Pawn->TeleportTo(Candidate, Facing, false, false))
		{
			return true;
		}
	}

	UE_LOG(LogShipNav, Warning, TEXT("[Deck] No free stand-up spot by %s: %s goes back where they sat down from."), *GetName(), *TTMPilotSeatLocal::DescribePilot(Pawn));
	Pawn->TeleportTo(ServerSitFromLocation, Facing, false, true);
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Local pilot

void APilotSeat::BuildPilotInput()
{
	if (PilotMappingContext)
	{
		return;
	}

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type, bool bCumulative)
	{
		UInputAction* Action = NewObject<UInputAction>(this, FName(Name), RF_Transient);
		Action->ValueType = Type;
		Action->bConsumeInput = true;
		if (bCumulative)
		{
			// W and S together cancel out
			Action->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
		}
		return Action;
	};

	// The copilot has no flying keys (it never takes the nav controls): only Space to get up and busy hands. The docking
	// station keeps them (stick and lever, F7).
	if (!bCopilotSeat || bDockingStation)
	{
		PitchAction = MakeAction(TEXT("IA_PilotPitch"), EInputActionValueType::Axis1D, true);
		RollAction = MakeAction(TEXT("IA_PilotRoll"), EInputActionValueType::Axis1D, true);
		ThrottleRateAction = MakeAction(TEXT("IA_PilotThrottleRate"), EInputActionValueType::Axis1D, true);
		ThrottleStepAction = MakeAction(TEXT("IA_PilotThrottleStep"), EInputActionValueType::Axis1D, false);
	}
	LeaveAction = MakeAction(TEXT("IA_PilotLeave"), EInputActionValueType::Boolean, false);
	HandsBusyAction = MakeAction(TEXT("IA_PilotHandsBusy"), EInputActionValueType::Boolean, false);

	PilotMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Pilot"), RF_Transient);
	UInputMappingContext* Context = PilotMappingContext;
	auto Map = [Context](UInputAction* Action, const FKey& Key, bool bNegate, bool bDeadZone)
	{
		if (!Action)
		{
			return;
		}
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
		if (bDeadZone)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierDeadZone>(Context));
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
		}
	};

	// Pitch: + = pull back (nose up). W pushes the nose down, S pulls it up; stick forward pushes.
	Map(PitchAction, EKeys::W, true, false);
	Map(PitchAction, EKeys::S, false, false);
	Map(PitchAction, EKeys::Gamepad_LeftY, true, true);

	// Bank: + = right wing down
	Map(RollAction, EKeys::A, true, false);
	Map(RollAction, EKeys::D, false, false);
	Map(RollAction, EKeys::Gamepad_LeftX, false, true);

	// Throttle: held keys move the lever; the wheel steps it
	Map(ThrottleRateAction, EKeys::LeftShift, false, false);
	Map(ThrottleRateAction, EKeys::LeftControl, true, false);
	Map(ThrottleRateAction, EKeys::Gamepad_RightTriggerAxis, false, true);
	Map(ThrottleRateAction, EKeys::Gamepad_LeftTriggerAxis, true, true);
	Map(ThrottleStepAction, EKeys::MouseWheelAxis, false, false);

	// Jump gets you up
	Map(LeaveAction, EKeys::SpaceBar, false, false);
	Map(LeaveAction, EKeys::Gamepad_FaceButton_Bottom, false, false);

	// Hands on the yoke: grab and throw (mouse buttons, digital triggers) do nothing while seated
	Map(HandsBusyAction, EKeys::LeftMouseButton, false, false);
	Map(HandsBusyAction, EKeys::RightMouseButton, false, false);
	Map(HandsBusyAction, EKeys::Gamepad_LeftTrigger, false, false);
	Map(HandsBusyAction, EKeys::Gamepad_RightTrigger, false, false);
}

void APilotSeat::BeginLocalPilot(APawn* Pawn)
{
	if (bLocalPilotActive || !Pawn)
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	bLocalPilotActive = true;
	LocalPilotPC = PC;
	LocalPilotPawn = Pawn;

	// Camera at PilotEye: no head bob, and the brief's reticle lines up. The control rotation still aims it.
	if (UCameraComponent* Camera = TTMPilotSeatLocal::FindPawnCamera(Pawn))
	{
		MovedCamera = Camera;
		SavedCameraParent = Camera->GetAttachParent();
		SavedCameraSocket = Camera->GetAttachSocketName();
		SavedCameraRelative = Camera->GetRelativeTransform();
		Camera->AttachToComponent(PilotEye, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	if (bHideFirstPersonArmsWhileSeated)
	{
		if (AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(Pawn))
		{
			if (USkeletalMeshComponent* Arms = Character->GetFirstPersonMesh())
			{
				bSavedArmsVisible = Arms->IsVisible();
				Arms->SetVisibility(false);
				bArmsHidden = true;
			}
		}
	}

	// Look ahead and a little down at the instrument row; head turns limited around the seat's forward
	const FRotator Facing = GetSeatFacing();
	PC->SetControlRotation(FRotator(DefaultSeatedPitchDeg, Facing.Yaw, 0.0f));
	if (APlayerCameraManager* CameraManager = PC->PlayerCameraManager)
	{
		SavedViewPitchMin = CameraManager->ViewPitchMin;
		SavedViewPitchMax = CameraManager->ViewPitchMax;
		SavedViewYawMin = CameraManager->ViewYawMin;
		SavedViewYawMax = CameraManager->ViewYawMax;
		bCameraLimitsSaved = true;
		CameraManager->ViewPitchMin = SeatedLookPitchMinDeg;
		CameraManager->ViewPitchMax = SeatedLookPitchMaxDeg;
		// Pillbox P1: the gunner's look is free all the way round (only that seat sets bSeatedFreeYaw)
		CameraManager->ViewYawMin = bSeatedFreeYaw ? 0.0f : Facing.Yaw - SeatedLookYawLimitDeg;
		CameraManager->ViewYawMax = bSeatedFreeYaw ? 359.999f : Facing.Yaw + SeatedLookYawLimitDeg;
	}

	// The pilot's keys (consumes W/A/S/D, Shift, Ctrl, the wheel, Space and the mouse buttons while seated)
	BuildPilotInput();
	if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->AddMappingContext(PilotMappingContext, TTMPilotSeatLocal::PilotSeatInputPriority);
		}
	}
	const bool bFreshComponent = InputComponent == nullptr;
	EnableInput(PC);
	if (bFreshComponent)
	{
		if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
		{
			if (!bCopilotSeat || bDockingStation)
			{
				Input->BindAction(PitchAction, ETriggerEvent::Triggered, this, &APilotSeat::OnPilotPitch);
				Input->BindAction(PitchAction, ETriggerEvent::Completed, this, &APilotSeat::OnPilotPitchReleased);
				Input->BindAction(RollAction, ETriggerEvent::Triggered, this, &APilotSeat::OnPilotRoll);
				Input->BindAction(RollAction, ETriggerEvent::Completed, this, &APilotSeat::OnPilotRollReleased);
				Input->BindAction(ThrottleRateAction, ETriggerEvent::Triggered, this, &APilotSeat::OnPilotThrottleRate);
				Input->BindAction(ThrottleRateAction, ETriggerEvent::Completed, this, &APilotSeat::OnPilotThrottleRateReleased);
				Input->BindAction(ThrottleStepAction, ETriggerEvent::Triggered, this, &APilotSeat::OnPilotThrottleStep);
			}
			Input->BindAction(LeaveAction, ETriggerEvent::Started, this, &APilotSeat::OnPilotLeave);
		}
		else
		{
			UE_LOG(LogShipNav, Warning, TEXT("[Deck] %s: the input component is not an Enhanced Input component; the pilot keys will not work."), *GetName());
		}
	}
	bInputPushed = true;

	// Hands on: the yoke centred, the lever where it is now (the first packet must not slam the throttle)
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	PitchKeys = RollKeys = ThrottleRateKeys = PendingThrottleSteps = 0.0f;
	LocalYoke = FVector::ZeroVector;
	LocalThrottleLever = Nav ? Nav->GetThrottleLever() : 0.0f;
	bLeaveRequested = false;

	UE_LOG(LogShipNav, Log, TEXT("[Deck] Local pilot controls on (%s)."), *TTMPilotSeatLocal::DescribePilot(Pawn));
}

void APilotSeat::EndLocalPilot()
{
	if (!bLocalPilotActive)
	{
		return;
	}
	bLocalPilotActive = false;

	APlayerController* PC = LocalPilotPC.Get();
	if (PC)
	{
		if (bInputPushed)
		{
			if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
			{
				if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
				{
					Subsystem->RemoveMappingContext(PilotMappingContext);
				}
			}
			DisableInput(PC);
		}
		if (bCameraLimitsSaved && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->ViewPitchMin = SavedViewPitchMin;
			PC->PlayerCameraManager->ViewPitchMax = SavedViewPitchMax;
			PC->PlayerCameraManager->ViewYawMin = SavedViewYawMin;
			PC->PlayerCameraManager->ViewYawMax = SavedViewYawMax;
		}
	}
	bInputPushed = false;
	bCameraLimitsSaved = false;

	// Camera back on the head (skipped if the pawn and its camera are gone)
	if (UCameraComponent* Camera = MovedCamera.Get())
	{
		if (USceneComponent* Parent = SavedCameraParent.Get())
		{
			Camera->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, SavedCameraSocket);
			Camera->SetRelativeTransform(SavedCameraRelative);
		}
	}
	MovedCamera.Reset();
	SavedCameraParent.Reset();

	if (bArmsHidden)
	{
		if (AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(LocalPilotPawn.Get()))
		{
			if (USkeletalMeshComponent* Arms = Character->GetFirstPersonMesh())
			{
				Arms->SetVisibility(bSavedArmsVisible);
			}
		}
	}
	bArmsHidden = false;

	PitchKeys = RollKeys = ThrottleRateKeys = PendingThrottleSteps = 0.0f;
	LocalYoke = FVector::ZeroVector;
	bLeaveRequested = false;
	LocalPilotPC.Reset();
	OnLocalControlsEnded();
	LocalPilotPawn.Reset();

	UE_LOG(LogShipNav, Log, TEXT("[Deck] Local pilot controls off."));
}

void APilotSeat::UpdateLocalPilot(float DeltaSeconds)
{
	APlayerController* PC = LocalPilotPC.Get();
	APawn* Pawn = LocalPilotPawn.Get();
	if (!PC || !Pawn || Pawn->GetController() != PC)
	{
		EndLocalPilot();
		return;
	}

	// The results screen (Payout / Complete) owns the input (UI only): its CONTINUE click is Slate's and never reaches the
	// pilot keys. Keys it leaves unhandled can still bubble to the game, so the pilot's keys do nothing under it (no
	// stand-up on Space, no throttle from the wheel, yoke centred).
	AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
	if (TTMPC && TTMPC->IsRunResultsShown())
	{
		PitchKeys = RollKeys = ThrottleRateKeys = PendingThrottleSteps = 0.0f;
		bLeaveRequested = false;
	}

	if (bLeaveRequested)
	{
		bLeaveRequested = false;
		if (TTMPC)
		{
			TTMPC->RequestLeavePilotSeat();
		}
	}

	// F7: the docking station's stick (W up, A left) and lever (the throttle keys); never the nav's pilot input
	if (bDockingStation)
	{
		UpdateLocalStationControls(PC, FVector2D(RollKeys, -PitchKeys), ThrottleRateKeys, PendingThrottleSteps, DeltaSeconds);
		PendingThrottleSteps = 0.0f;
		return;
	}

	// The copilot sends no pilot input (the nav controls are the pilot's)
	if (bCopilotSeat)
	{
		return;
	}

	// The yoke follows the keys (or sticks) quickly and springs back to centre when they are let go
	const float Dt = FMath::Max(DeltaSeconds, 0.0f);
	LocalYoke.X = FMath::FInterpConstantTo(LocalYoke.X, PitchKeys, Dt, FMath::IsNearlyZero(PitchKeys) ? YokeReturnPerSecond : YokeRampPerSecond);
	LocalYoke.Z = FMath::FInterpConstantTo(LocalYoke.Z, RollKeys, Dt, FMath::IsNearlyZero(RollKeys) ? YokeReturnPerSecond : YokeRampPerSecond);
	LocalYoke.Y = FMath::Clamp(LocalYoke.Z * BankToYawMix, -1.0f, 1.0f);

	// While AUTO flies, the lever is AUTO's (the server ignores the pilot's throttle then); taking over starts from it
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav || Nav->IsAutopilotOn())
	{
		if (Nav)
		{
			LocalThrottleLever = Nav->GetThrottleLever();
		}
	}
	else
	{
		LocalThrottleLever += ThrottleRateKeys * ThrottleLeverPerSecond * Dt + PendingThrottleSteps * ThrottleWheelStep;
	}
	LocalThrottleLever = FMath::Clamp(LocalThrottleLever, 0.0f, 1.0f);
	PendingThrottleSteps = 0.0f;

	FShipPilotInput Input;
	Input.Pitch = LocalYoke.X;
	Input.Yaw = LocalYoke.Y;
	Input.Roll = LocalYoke.Z;
	Input.Throttle = LocalThrottleLever;
	UShipNavComponent::SendPilotInput(PC, Input);
}

void APilotSeat::OnPilotPitch(const FInputActionValue& Value)
{
	PitchKeys = FMath::Clamp(Value.Get<float>(), -1.0f, 1.0f);
}

void APilotSeat::OnPilotPitchReleased(const FInputActionValue& Value)
{
	PitchKeys = 0.0f;
}

void APilotSeat::OnPilotRoll(const FInputActionValue& Value)
{
	RollKeys = FMath::Clamp(Value.Get<float>(), -1.0f, 1.0f);
}

void APilotSeat::OnPilotRollReleased(const FInputActionValue& Value)
{
	RollKeys = 0.0f;
}

void APilotSeat::OnPilotThrottleRate(const FInputActionValue& Value)
{
	ThrottleRateKeys = FMath::Clamp(Value.Get<float>(), -1.0f, 1.0f);
}

void APilotSeat::OnPilotThrottleRateReleased(const FInputActionValue& Value)
{
	ThrottleRateKeys = 0.0f;
}

void APilotSeat::OnPilotThrottleStep(const FInputActionValue& Value)
{
	const float Notches = Value.Get<float>();
	if (FMath::IsFinite(Notches))
	{
		PendingThrottleSteps += FMath::Clamp(Notches, -5.0f, 5.0f);
	}
}

void APilotSeat::OnPilotLeave(const FInputActionValue& Value)
{
	bLeaveRequested = true;
}

bool APilotSeat::GetLocalPilotControls(const UObject* WorldContextObject, FVector& OutYoke, float& OutThrottleLever)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	// Several PIE worlds share the registry: only this world's seats count
	for (const TWeakObjectPtr<APilotSeat>& Weak : TTMPilotSeatLocal::PilotSeatRegistry())
	{
		const APilotSeat* Seat = Weak.Get();
		if (Seat && Seat->bLocalPilotActive && !Seat->bCopilotSeat && Seat->GetWorld() == World)
		{
			OutYoke = Seat->LocalYoke;
			OutThrottleLever = Seat->LocalThrottleLever;
			return true;
		}
	}
	return false;
}

FString APilotSeat::GetTakeOverText()
{
	return TEXT("AUTO is flying. Move the yoke (W/S or A/D) to take over.");
}

FString APilotSeat::GetFlightKeysText()
{
	return TEXT("W/S pitch   A/D bank   Shift/Ctrl or wheel: throttle   mouse: look");
}

bool APilotSeat::BuildPilotPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys)
{
	bOutHintAmber = false;
	const APilotSeat* Seat = PC ? FindSeatOccupiedBy(PC->GetPawn()) : nullptr;
	if (!Seat)
	{
		return false;
	}
	if (Seat->BuildOwnPanelLines(PC, OutLines, bOutHintAmber, bShowKeys))
	{
		return true;
	}

	const UShipNavComponent* Nav = UShipNavComponent::Get(PC);
	const AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
	const FString UseKey = TTMPC ? TTMPC->GetUseKeyLabel().ToString() : FString(TEXT("E"));

	if (!Nav)
	{
		OutLines.Add(TEXT("PILOT  |  no nav state: the controls do nothing"));
		OutLines.Add(FString::Printf(TEXT("[%s] or [Space]: leave the seat"), *UseKey));
		return true;
	}

	const bool bAuto = Nav->IsAutopilotOn();
	const EShipNavMode Mode = Nav->GetNavMode();

	// Ship layout L3: the copilot reads what the pilot reads (read-only), and works AUTO and the radar RANGE by hand
	if (Seat->IsCopilotSeat())
	{
		const UShipDamageComponent* CopilotDamage = UShipDamageComponent::Get(PC);
		const int32 CopilotHull = CopilotDamage ? FMath::RoundToInt(CopilotDamage->GetHullIntegrity01() * 100.0f) : 100;
		OutLines.Add(FString::Printf(TEXT("COPILOT  |  %s  |  %.0f m/s  |  fuel %.0f%%  |  hull %d%%%s"),
			bAuto ? TEXT("AUTO ON") : TEXT("AUTO OFF"), Nav->GetSpeedMs(), Nav->GetFuelPercent(), CopilotHull,
			CopilotDamage && CopilotDamage->IsTowed() ? TEXT(" (TOWED)") : TEXT("")));
		FString CopilotCrewLine;
		if (AEvaAirlock::BuildPilotPanelLine(PC, CopilotCrewLine))
		{
			OutLines.Add(CopilotCrewLine);
		}
		// F7a: the copilot sees what the damage does to the flying too
		bool bCopilotFlyAmber = false;
		const FString CopilotFlyLine = TTMPilotSeatLocal::PilotSeatFlyDamageLine(PC, *Nav, bAuto, bCopilotFlyAmber);
		if (!CopilotFlyLine.IsEmpty())
		{
			OutLines.Add(CopilotFlyLine);
		}
		if (bShowKeys)
		{
			OutLines.Add(FString::Printf(TEXT("[%s] on AUTO or the radar RANGE knob: use them   [%s] elsewhere or [Space]: leave the seat"), *UseKey, *UseKey));
		}
		else
		{
			OutLines.Add(TEXT("[Space]: leave the seat"));
		}
		OutLines.Add(Mode == EShipNavMode::Flight ? TEXT("Eyes on the radar and the board: call the rocks and the damage.")
			: TEXT("The pilot flies; you call what you see."));
		return true;
	}

	FString AutoText;
	if (bAuto && !Nav->CanToggleAutopilot())
	{
		AutoText = FString::Printf(TEXT("AUTO ON (locked: %s)"), TTMPilotSeatLocal::NavModeWord(Mode));
	}
	else
	{
		AutoText = bAuto ? TEXT("AUTO ON") : TEXT("AUTO OFF: you are flying");
	}

	float Lever = Nav->GetThrottleLever();
	FVector LocalYokeUnused;
	float LocalLever = 0.0f;
	if (!bAuto && Seat->IsLocalPilot() && GetLocalPilotControls(PC, LocalYokeUnused, LocalLever))
	{
		Lever = LocalLever;
	}

	// Hull (F3): the replicated hull integrity, as the console's hull dial shows it
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(PC);
	const int32 HullPercent = Damage ? FMath::RoundToInt(Damage->GetHullIntegrity01() * 100.0f) : 100;
	OutLines.Add(FString::Printf(TEXT("PILOT  |  %s  |  throttle %d%%  |  %.0f m/s  |  fuel %.0f%%  |  hull %d%%%s"),
		*AutoText, FMath::RoundToInt(Lever * 100.0f), Nav->GetSpeedMs(), Nav->GetFuelPercent(), HullPercent,
		Damage && Damage->IsTowed() ? TEXT(" (TOWED)") : TEXT("")));
	// F6a: "CREW OUTSIDE: 2  |  fly gently, call "Brace!" for rocks" while anyone is out on a tether or adrift
	FString CrewOutsideLine;
	if (AEvaAirlock::BuildPilotPanelLine(PC, CrewOutsideLine))
	{
		OutLines.Add(CrewOutsideLine);
	}
	// Stage 17 V3.5: "CREW DOWN: Kit DECEASED (hold) | Zib BLACKED OUT 0:09 (cabin)" while anyone inside is down
	FString CrewDownLine;
	if (TTMCrewSpectate::BuildCrewDownLine(PC, CrewDownLine))
	{
		OutLines.Add(CrewDownLine);
	}
	// F7a: "Port thruster out: she pulls left.", the engine limit and the red line, the blind glass
	bool bFlyAmber = false;
	const FString FlyLine = TTMPilotSeatLocal::PilotSeatFlyDamageLine(PC, *Nav, bAuto, bFlyAmber);
	if (!FlyLine.IsEmpty())
	{
		OutLines.Add(FlyLine);
	}
	if (bShowKeys)
	{
		OutLines.Add(GetFlightKeysText());
		OutLines.Add(FString::Printf(TEXT("[%s] on the AUTO button: autopilot on/off   [%s] elsewhere or [Space]: leave the seat"), *UseKey, *UseKey));
	}
	else
	{
		OutLines.Add(TEXT("[Space]: leave the seat"));
	}

	const FVector2D Lane = Nav->GetLaneOffsetNormalized();
	const bool bOffCourse = Mode == EShipNavMode::Flight
		&& (Nav->IsInLaneWall() || FMath::Max(FMath::Abs(Lane.X), FMath::Abs(Lane.Y)) >= TTMPilotSeatLocal::PilotSeatOffCourseFraction);
	switch (Mode)
	{
	case EShipNavMode::Parked:
		OutLines.Add(TEXT("On the pad: she flies after the launch."));
		break;
	case EShipNavMode::Ascent:
		OutLines.Add(TEXT("Launching: AUTO has the controls."));
		break;
	case EShipNavMode::Taxi:
	{
		// Earth launch E1: the taxi readout (speed, the line, the brake) and the controls
		float Cross = 0.0f;
		float Along = 0.0f;
		const bool bLine = Nav->GetTaxiLineOffset(Cross, Along);
		OutLines.Add(FString::Printf(TEXT("TAXI %.0f m/s%s | nose wheel %+.0f deg%s"), Nav->GetSpeedMs(), Nav->IsTaxiBraking() ? TEXT(" | BRAKE") : TEXT(""),
			Nav->GetNoseWheelDeg(), bLine ? *FString::Printf(TEXT(" | blue line %s %.1f m"), Cross >= 0.0f ? TEXT("R") : TEXT("L"), FMath::Abs(Cross)) : TEXT("")));
		const float StrayHoldCrossM = Nav->GetTaxiTuning().StrayHoldCrossM;
		if (!bAuto && bLine && StrayHoldCrossM > 0.0f && FMath::Abs(Cross) > StrayHoldCrossM && Nav->GetSpeedMs() < 0.5f)
		{
			OutLines.Add(TEXT("Off the line: she waits here until you steer or open the throttle. AUTO takes her back to the blue line."));
		}
		else
		{
			OutLines.Add(bAuto ? TEXT("AUTO taxis along the blue line. Move the yoke to drive her yourself.")
				: TEXT("Throttle: speed (she creeps at idle). Yoke left/right: steer. Throttle to zero and pull back: brake. Stop lined up at the end of the blue line."));
		}
		bOutHintAmber = bLine && FMath::Abs(Cross) > 5.0f;
		break;
	}
	case EShipNavMode::TakeoffRoll:
	{
		// Earth launch E4: the takeoff roll (the lamps, the speed, the nose)
		const FShipTakeoffTuning& K = Nav->GetTakeoffTuning();
		const bool bThrottleUp = Nav->IsThrottleUpLampOn();
		const bool bRotate = Nav->IsRotateLampOn();
		OutLines.Add(FString::Printf(TEXT("TAKEOFF %.0f m/s (rotate %.0f) | nose up %.1f deg%s%s"), Nav->GetSpeedMs(), K.RotateSpeedMs,
			Nav->GetRenderState().Attitude.Pitch, bThrottleUp ? TEXT(" | THROTTLE UP") : TEXT(""), bRotate ? TEXT(" | ROTATE") : TEXT("")));
		OutLines.Add(bAuto ? TEXT("AUTO takes her off. Move the yoke to fly her yourself.")
			: bRotate ? TEXT("ROTATE: pull back gently. Not too far: the tail scrapes past 12 degrees.")
			: TEXT("Throttle full to roll. Pull back when the ROTATE lamp lights."));
		bOutHintAmber = bThrottleUp || bRotate;
		break;
	}
	case EShipNavMode::Climb:
	{
		// Earth launch E4: the climb band
		const FShipTakeoffTuning& K = Nav->GetTakeoffTuning();
		const int32 Band = Nav->GetClimbBandState();
		OutLines.Add(FString::Printf(TEXT("CLIMB %.0f m | nose up %.0f deg (band %.0f-%.0f)%s"), Nav->GetAltitudeM(), Nav->GetRenderState().Attitude.Pitch,
			K.ClimbBandMinDeg, K.ClimbBandMaxDeg, Band >= 2 ? TEXT(" | STALL") : Band == 1 ? TEXT(" | TOO STEEP") : Band < 0 ? TEXT(" | shallow") : TEXT("")));
		OutLines.Add(bAuto ? TEXT("AUTO climbs her through the clouds.") : TEXT("Hold the nose in the band: pull back to climb steeper, push to ease off."));
		bOutHintAmber = Band >= 1;
		break;
	}
	case EShipNavMode::Docking:
	{
		// F7: the docking station's state (the station has control, AUTO backs in, the tug, berth closed)
		const FString DockLine = UDockingControlComponent::BuildPilotPanelLine(PC);
		if (!DockLine.IsEmpty())
		{
			OutLines.Add(DockLine);
			bOutHintAmber = UDockingControlComponent::IsBerthRefused(PC);
		}
		else if (Nav && Nav->GetDockPhase() != EShipDockPhase::None)
		{
			OutLines.Add(TEXT("Approach: line up the gate and slow down before it. AUTO turns her round, then the docking station backs her in."));
		}
		else
		{
			OutLines.Add(TEXT("Docking: AUTO brings her in."));
		}
		break;
	}
	case EShipNavMode::Docked:
		OutLines.Add(TEXT("Docked."));
		break;
	case EShipNavMode::Flight:
	default:
		if (Nav->IsOutOfFuel())
		{
			// Design call (16 Dec 2026): a dry tank coasts gently; the yoke still steers, the throttle does nothing
			OutLines.Add(bOffCourse ? TEXT("OUT OF FUEL: no thrust, she coasts. OFF COURSE: steer back onto the orange line.")
				: TEXT("OUT OF FUEL: no thrust, she coasts and slows. Steer to stay in the lane."));
			bOutHintAmber = true;
		}
		else if (bOffCourse)
		{
			OutLines.Add(TEXT("OFF COURSE: steer the gopher back onto the orange line."));
			bOutHintAmber = true;
		}
		else if (bAuto)
		{
			OutLines.Add(GetTakeOverText());
		}
		else
		{
			OutLines.Add(TEXT("Press AUTO before you get up, or the ship drifts."));
			bOutHintAmber = true;
		}
		break;
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
