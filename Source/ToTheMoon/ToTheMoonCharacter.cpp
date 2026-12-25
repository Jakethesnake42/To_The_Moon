// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaCrewLook.h"
#include "EVA/EvaJetsFXComponent.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Physics/CrewBodyBridge.h"
#include "Vitals/VitalsHud.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaToolBelt.h"
#include "EVA/EvaOuterJobPoint.h"
#include "EVA/OutsideStateComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ToTheMoon.h"
#include "Physics/GrabberComponent.h"
#include "Physics/CargoCrate.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/ShipInteriorVolume.h"
#include "Physics/HoseTetherComponent.h"
#include "Physics/GrabbableComponent.h"
#include "EngineUtils.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "ToTheMoonPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "CollisionQueryParams.h"

namespace TTMCharacterEvaGrabLocal
{
	/** F6b: outside with empty hands, Grab goes to the grabber when its trace (same ray, channel and reach) finds a prop it
	 *  can take: the antenna dish, a dangling lanyard tool, a seated plate a crewmate is holding, a crate. Else the rail. */
	bool CharEvaGrabFindsProp(const ACharacter* Character, const UGrabberComponent* Grabber)
	{
		const APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
		UWorld* World = Character ? Character->GetWorld() : nullptr;
		if (!PC || !World || !Grabber || Grabber->IsHolding())
		{
			return false;
		}
		FVector ViewLocation;
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EvaGrabPropTrace), false, Character);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * Grabber->ReachCm, ECC_Visibility, Params))
		{
			return false;
		}
		const AActor* HitActor = Hit.GetActor();
		const UGrabbableComponent* Target = HitActor ? HitActor->FindComponentByClass<UGrabbableComponent>() : nullptr;
		if (!Target)
		{
			return false;
		}
		// The grabber's own rules: a secured prop is taken only when its grab unlocks or braces it; a full prop is not
		const ACargoCrate* Crate = Cast<ACargoCrate>(HitActor);
		if (Target->IsGrabBlocked() && !(Crate && (Crate->GetGrabReleasesLock() || Crate->GetGrabKeepsLock())))
		{
			return false;
		}
		return Target->FindFreeGrabPoint(Hit.ImpactPoint) != INDEX_NONE;
	}
}

namespace TTMCharacterJetKeyLocal
{
	/** The owner's (predicted) jets are live: floating, clipped on, gas in the tank. */
	bool AreJetsLiveNow(const ACharacter* Character)
	{
		TTMEvaPhysicsBridge::FEvaJetReadout Jets;
		return TTMEvaPhysicsBridge::GetJets(Character, Jets) && Jets.bLive;
	}
}

namespace ToTheMoonCharacterLocal
{
	/** ServerShipMotionDebug commands. */
	enum class EShipDebugCmd : uint8
	{
		Shake,
		DraftBurst,
		DraftSteady,
		Stop,
		Kick,
		SecureOn,
		SecureOff,
		SecureToggle,
		Brake,
		Clunk,
		Dock
	};

	/** PropSecure reach from the eyes (cm). */
	constexpr float ShipDebugSecureReachCm = 300.f;

	/** HoseTether attach: default hose length (cm) and reel height above the feet (cm). */
	constexpr float HoseDebugDefaultLengthCm = 400.f;
	constexpr float HoseDebugReelHeightCm = 100.f;

	/** Tag on the reels HoseTether attach spawns (detach removes them). */
	const FName HoseDebugTag(TEXT("HoseTetherDebug"));

	/** The crate or prop the pawn looks at within ShipDebugSecureReachCm (server). */
	ACargoCrate* ShipDebugLookedAtCrate(APawn* Pawn)
	{
		UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
		if (!World)
		{
			return nullptr;
		}
		FVector EyeLocation;
		FRotator EyeRotation;
		Pawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipDebugLookTrace), false, Pawn);
		FHitResult Hit;
		const FVector End = EyeLocation + EyeRotation.Vector() * ShipDebugSecureReachCm;
		return World->LineTraceSingleByChannel(Hit, EyeLocation, End, ECC_Visibility, Params) ? Cast<ACargoCrate>(Hit.GetActor()) : nullptr;
	}

	/** "1"/"on" = true, "0"/"off" = false, anything else = Toggle. */
	bool ShipDebugParseOnOff(const FString& Word, bool bToggleFrom)
	{
		if (Word == TEXT("1") || Word.Equals(TEXT("on"), ESearchCase::IgnoreCase))
		{
			return true;
		}
		if (Word == TEXT("0") || Word.Equals(TEXT("off"), ESearchCase::IgnoreCase))
		{
			return false;
		}
		return !bToggleFrom;
	}

	/** ShipClunk / ShipDock: the plan's clunk (Docs/ArrivalUnload_Plan.md section 2): sideways, hop, random spread (cm/s). */
	constexpr float ShipDebugClunkSidewaysCmS = 80.f;
	constexpr float ShipDebugClunkHopCmS = 30.f;
	constexpr float ShipDebugClunkSpreadCmS = 20.f;

	/** ShipDock: the clunk comes this long after the brake ends (s), like the plan's T+7 brake end and T+8 clamp. */
	constexpr float ShipDebugDockClunkDelaySeconds = 1.f;

	/** The clamp clunk, sideways plus the hop. SignedSidewaysCmS > 0: toward GetSideDirection(), < 0: the other way,
	 *  0: the default speed toward a random side. Returns the kick's horizontal part. */
	FVector ShipDebugClunk(AShipInteriorVolume* Volume, float SignedSidewaysCmS)
	{
		if (!Volume)
		{
			return FVector::ZeroVector;
		}
		const float Sideways = FMath::IsNearlyZero(SignedSidewaysCmS)
			? ShipDebugClunkSidewaysCmS * (FMath::RandBool() ? 1.f : -1.f)
			: SignedSidewaysCmS;
		const FVector Horizontal = Volume->GetSideDirection() * Sideways;
		Volume->KickAllLoose(Horizontal + FVector::UpVector * ShipDebugClunkHopCmS, ShipDebugClunkSpreadCmS);
		return Horizontal;
	}
}

AToTheMoonCharacter::AToTheMoonCharacter(const FObjectInitializer& ObjectInitializer)
	// Carry speed and jump block are part of the predicted move (see ToTheMoonCharacterMovementComponent.h)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UToTheMoonCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;

	// Grab, carry, throw (server authoritative, see Physics/GrabberComponent.h)
	Grabber = CreateDefaultSubobject<UGrabberComponent>(TEXT("Grabber"));

	// The space suit (F6a): server-owned flag, replicated
	EvaSuit = CreateDefaultSubobject<UEvaSuitComponent>(TEXT("EvaSuit"));

	// The EVA tether (F6a, physics-netcode): server-owned line state, replicated; found with UEvaTetherComponent::Get
	CreateDefaultSubobject<UEvaTetherComponent>(TEXT("EvaTether"));

	// F6d: the player's suit colour on the body, suit parts, tether and uniform bands (every machine, cosmetic)
	CreateDefaultSubobject<UEvaCrewLookComponent>(TEXT("EvaCrewLook"));

	// F6e-3: the Gibby Jets' plumes and sounds (every machine but a dedicated server, cosmetic, nothing replicated)
	CreateDefaultSubobject<UEvaJetsFXComponent>(TEXT("EvaJetsFX"));

	// Stage 17 V1: Air, Warmth, Health and the suit air tank (server-owned, 10 Hz; owner-only values, the state to everyone)
	CreateDefaultSubobject<UCrewVitalsComponent>(TEXT("CrewVitals"));

	// The suit belt's tool lanyards (F6b, physics-netcode): the clipped tools, replicated; found with UEvaToolBeltComponent::Get
	CreateDefaultSubobject<UEvaToolBeltComponent>(TEXT("EvaToolBelt"));

	// F6c: Inside / OutsideTethered / Adrift, the suit beacon and the tug (server-owned, replicated); UOutsideStateComponent::Get
	CreateDefaultSubobject<UOutsideStateComponent>(TEXT("OutsideState"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Your own D-ring (F6c): Use on yourself, forwarded to the outside state

#define LOCTEXT_NAMESPACE "ToTheMoonCharacterDRing"

FText AToTheMoonCharacter::GetUsePrompt() const
{
	return LOCTEXT("OwnDRingPrompt", "Unclip your tether");
}

float AToTheMoonCharacter::GetUseHoldSecondsFor(const APlayerController* User) const
{
	const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(this);
	return Outside ? Outside->GetUnclipHoldSeconds() : 1.5f;
}

bool AToTheMoonCharacter::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	OutWarning = LOCTEXT("OwnDRingWarning", "you will drift: beacon, then the tug (fees)");
	return true;
}

bool AToTheMoonCharacter::CanUse(const APlayerController* User) const
{
	const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(this);
	return Outside && Outside->CanUnclipSelf(User, false);
}

bool AToTheMoonCharacter::CanContinueUse(const APlayerController* User) const
{
	const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(this);
	return Outside && Outside->CanUnclipSelf(User, false);
}

bool AToTheMoonCharacter::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(this);
	return Outside && Outside->CanUnclipSelf(User, false);
}

void AToTheMoonCharacter::OnUseCompleted(APlayerController* User)
{
	UOutsideStateComponent* Outside = UOutsideStateComponent::Get(this);
	if (Outside && HasAuthority() && Outside->CanUnclipSelf(User, false))
	{
		Outside->ServerUnclipSelf();
	}
}

#undef LOCTEXT_NAMESPACE

void AToTheMoonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AToTheMoonCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AToTheMoonCharacter::MoveInput);
		// F6e: the jets need to hear the release (Triggered stops without a zero)
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &AToTheMoonCharacter::MoveInputEnd);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AToTheMoonCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AToTheMoonCharacter::LookInput);

		// Grab / drop toggle and throw (slots may be empty until the input assets exist)
		if (GrabAction)
		{
			EnhancedInputComponent->BindAction(GrabAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoGrab);
			// F6a: Grab is held on a rail outside; letting go releases it
			if (UToTheMoonCharacterMovementComponent* TTMMove = Cast<UToTheMoonCharacterMovementComponent>(GetCharacterMovement()))
			{
				EnhancedInputComponent->BindAction(GrabAction, ETriggerEvent::Completed, TTMMove, &UToTheMoonCharacterMovementComponent::HandleEvaGrabReleased);
			}
		}
		if (ThrowAction)
		{
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoThrow);
			// F6b: outside, the release ends the charge (a tap lets go gently, a hold throws)
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Completed, this, &AToTheMoonCharacter::DoThrowEnd);
		}

		// EVA Brace (Left Ctrl), Reel (R) and the F6e jets' up (Left Shift), down (Left Ctrl) and hold (Space): runtime
		// actions until the IA_* assets are set on the Blueprint
		SetupEvaFallbackInput();
		if (BraceAction)
		{
			EnhancedInputComponent->BindAction(BraceAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoBraceStart);
			EnhancedInputComponent->BindAction(BraceAction, ETriggerEvent::Completed, this, &AToTheMoonCharacter::DoBraceEnd);
		}
		if (ReelAction)
		{
			EnhancedInputComponent->BindAction(ReelAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoReelStart);
			EnhancedInputComponent->BindAction(ReelAction, ETriggerEvent::Completed, this, &AToTheMoonCharacter::DoReelEnd);
		}
		if (EvaUpAction)
		{
			EnhancedInputComponent->BindAction(EvaUpAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoEvaUpStart);
			EnhancedInputComponent->BindAction(EvaUpAction, ETriggerEvent::Triggered, this, &AToTheMoonCharacter::DoEvaVerticalHeld);
			EnhancedInputComponent->BindAction(EvaUpAction, ETriggerEvent::Completed, this, &AToTheMoonCharacter::DoEvaUpEnd);
		}
		if (EvaDownAction)
		{
			EnhancedInputComponent->BindAction(EvaDownAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoEvaDownStart);
			EnhancedInputComponent->BindAction(EvaDownAction, ETriggerEvent::Triggered, this, &AToTheMoonCharacter::DoEvaVerticalHeld);
			EnhancedInputComponent->BindAction(EvaDownAction, ETriggerEvent::Completed, this, &AToTheMoonCharacter::DoEvaDownEnd);
		}
		if (EvaHoldAction)
		{
			EnhancedInputComponent->BindAction(EvaHoldAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoEvaHold);
		}
	}
	else
	{
		UE_LOG(LogToTheMoon, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AToTheMoonCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AToTheMoonCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AToTheMoonCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	if (!IsLocallyControlled())
	{
		return;
	}
	const bool bDeceasedCam = TTMVitalsView::ApplyDeceasedCam(Cast<APlayerController>(GetController()), OutResult, DeltaTime);
	// Cosmetic, this machine: the deceased cam shows the owner their own body (third person) and hides the arms; back
	// to first person after (MissionStart)
	USkeletalMeshComponent* Body = GetMesh();
	if (Body && FirstPersonMesh && Body->bOwnerNoSee == bDeceasedCam)
	{
		Body->SetOwnerNoSee(!bDeceasedCam);
		Body->FirstPersonPrimitiveType = bDeceasedCam ? EFirstPersonPrimitiveType::None : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
		Body->MarkRenderStateDirty();
		FirstPersonMesh->SetVisibility(!bDeceasedCam);
	}
}

void AToTheMoonCharacter::DoAim(float Yaw, float Pitch)
{
	// Stage 17 V2: mouse look is locked while blacked out, waking or dead (the deceased cam follows the body)
	if (TTMCrewBody::IsInputLocked(this) || UCrewVitalsComponent::IsDown(this))
	{
		return;
	}
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AToTheMoonCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
	// F6e: the jets' W/S/A/D (the movement uses it only while the jets are live)
	JetMoveInput = FVector2D(FMath::Clamp(Forward, -1.0f, 1.0f), FMath::Clamp(Right, -1.0f, 1.0f));
	TTMEvaPhysicsBridge::SetJetMoveInput(this, JetMoveInput.X, JetMoveInput.Y);
}

void AToTheMoonCharacter::MoveInputEnd(const FInputActionValue& Value)
{
	JetMoveInput = FVector2D::ZeroVector;
	TTMEvaPhysicsBridge::SetJetMoveInput(this, 0.0f, 0.0f);
}

void AToTheMoonCharacter::DoJumpStart()
{
	// F6e: while the jets are live Space is STATION HOLD (IA_EvaHold on the same key toggles it), never a puff
	TTMEvaPhysicsBridge::FEvaJetReadout Jets;
	if (TTMEvaPhysicsBridge::GetJets(this, Jets) && Jets.bLive)
	{
		return;
	}
	// pass Jump to the character
	Jump();
}

void AToTheMoonCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AToTheMoonCharacter::DoGrab()
{
	// Stage 17 V2: blacked out, waking or dead: the hands do nothing
	if (TTMCrewBody::IsInputLocked(this) || UCrewVitalsComponent::IsDown(this))
	{
		return;
	}
	// F6a: outside (or reaching out of the open hatch for a rail) Grab holds a rail, not a crate
	if (UToTheMoonCharacterMovementComponent* TTMMove = Cast<UToTheMoonCharacterMovementComponent>(GetCharacterMovement()))
	{
		// F6b: outside with empty hands, a prop in the grab ray within reach wins over the rail grip (the dish, a dropped
		// lanyard tool, a crewmate's seated plate). The job points' Use boxes let this one trace through, so a tool hanging
		// in front of a dent is still taken. No prop: the rail grip below, predicted as before
		if (Grabber && TTMMove->IsOutside() && !Grabber->IsHolding())
		{
			AEvaOuterJobPoint::SuppressUseBoxesForGrab(this, true);
			const bool bProp = TTMCharacterEvaGrabLocal::CharEvaGrabFindsProp(this, Grabber);
			if (bProp)
			{
				Grabber->RequestGrabOrDrop();
			}
			AEvaOuterJobPoint::SuppressUseBoxesForGrab(this, false);
			if (bProp)
			{
				return;
			}
		}
		if (TTMMove->HandleEvaGrabPressed())
		{
			return;
		}
	}

	// Passengers first (take a hand, let go, put down): the controller sends it to the server and the grabber sits out
	AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetController());
	if (PC && PC->HandlePassengerGrabInput(false))
	{
		return;
	}

	if (Grabber)
	{
		Grabber->RequestGrabOrDrop();
	}
}

FText AToTheMoonCharacter::GetThrowKeyLabel() const
{
	// Same pick as the controller's Use key label: the first keyboard or mouse key mapped to the action
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (ThrowAction && Subsystem)
	{
		const TArray<FKey> Keys = Subsystem->QueryKeysMappedToAction(ThrowAction);
		const FKey* Picked = Keys.FindByPredicate([](const FKey& Key) { return !Key.IsGamepadKey() && !Key.IsTouch(); });
		if (!Picked && Keys.Num() > 0)
		{
			Picked = &Keys[0];
		}
		if (Picked)
		{
			return Picked->GetDisplayName(false);
		}
	}
	return NSLOCTEXT("ToTheMoon", "ThrowKeyUnbound", "Throw");
}

void AToTheMoonCharacter::DoThrow()
{
	if (TTMCrewBody::IsInputLocked(this) || UCrewVitalsComponent::IsDown(this))
	{
		return;
	}
	// Stage 17 V2.6: a limp crewmate first (lift; carrying, the tap-or-hold), then passengers (pick up, put down)
	AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetController());
	if (PC && PC->HandleCrewBodyThrowInput(true))
	{
		return;
	}
	if (PC && PC->HandlePassengerGrabInput(true))
	{
		return;
	}

	// Inside this throws at once; outside, with something in hand, it starts the charge that the release ends
	if (Grabber)
	{
		Grabber->BeginThrowCharge();
		LocalThrowChargeStart = Grabber->IsChargingThrow() && GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;
	}
}

void AToTheMoonCharacter::DoThrowEnd()
{
	LocalThrowChargeStart = -1.0;
	AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetController());
	if (PC && PC->HandleCrewBodyThrowInput(false))
	{
		return;
	}
	if (Grabber)
	{
		Grabber->EndThrowCharge();
	}
}

float AToTheMoonCharacter::GetThrowCharge01() const
{
	const UWorld* World = GetWorld();
	if (!Grabber || !World || !Grabber->IsChargingThrow() || LocalThrowChargeStart < 0.0)
	{
		return -1.0f;
	}
	// The grabber's own timing: a tap up to OutsideThrowTapSeconds, full at OutsideThrowFullChargeSeconds
	const float Held = static_cast<float>(World->GetTimeSeconds() - LocalThrowChargeStart);
	const float Span = FMath::Max(0.01f, Grabber->OutsideThrowFullChargeSeconds - Grabber->OutsideThrowTapSeconds);
	return FMath::Clamp((Held - Grabber->OutsideThrowTapSeconds) / Span, 0.0f, 1.0f);
}

bool AToTheMoonCharacter::CanJumpInternal_Implementation() const
{
	const UToTheMoonCharacterMovementComponent* Movement = Cast<UToTheMoonCharacterMovementComponent>(GetCharacterMovement());
	if (Movement && Movement->IsCarryJumpBlocked())
	{
		return false;
	}
	return Super::CanJumpInternal_Implementation();
}

void AToTheMoonCharacter::UnPossessed()
{
	if (HasAuthority() && Grabber)
	{
		Grabber->ForceRelease(EGrabReleaseReason::HolderLeft);
	}
	// EVA input: nothing stays held, and the runtime mapping leaves with the player
	if (bBraceInputHeld) { DoBraceEnd(); }
	if (bReelInputHeld) { DoReelEnd(); }
	if (bEvaUpInputHeld) { DoEvaUpEnd(); }
	if (bEvaDownInputHeld) { DoEvaDownEnd(); }
	if (!JetMoveInput.IsZero()) { MoveInputEnd(FInputActionValue()); }
	RemoveEvaFallbackInput();
	Super::UnPossessed();
}

void AToTheMoonCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveEvaFallbackInput();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------------
// EVA input (F6a): Brace and Reel, local. The held flags go to physics-netcode's movement and tether through the bridge.

void AToTheMoonCharacter::DoBraceStart()
{
	bBraceInputHeld = true;
	TTMEvaPhysicsBridge::SetBraceInput(this, true);
}

void AToTheMoonCharacter::DoBraceEnd()
{
	bBraceInputHeld = false;
	TTMEvaPhysicsBridge::SetBraceInput(this, false);
}

void AToTheMoonCharacter::DoReelStart()
{
	bReelInputHeld = true;
	TTMEvaPhysicsBridge::SetReelInput(this, true);
}

void AToTheMoonCharacter::DoReelEnd()
{
	bReelInputHeld = false;
	TTMEvaPhysicsBridge::SetReelInput(this, false);
}

void AToTheMoonCharacter::DoEvaUpStart()
{
	bEvaUpInputHeld = true;
	bEvaUpInputStale = !TTMCharacterJetKeyLocal::AreJetsLiveNow(this);
	SendJetVerticalInput();
}

void AToTheMoonCharacter::DoEvaUpEnd()
{
	bEvaUpInputHeld = false;
	bEvaUpInputStale = false;
	SendJetVerticalInput();
}

void AToTheMoonCharacter::DoEvaDownStart()
{
	bEvaDownInputHeld = true;
	bEvaDownInputStale = !TTMCharacterJetKeyLocal::AreJetsLiveNow(this);
	SendJetVerticalInput();
}

void AToTheMoonCharacter::DoEvaDownEnd()
{
	bEvaDownInputHeld = false;
	bEvaDownInputStale = false;
	SendJetVerticalInput();
}

void AToTheMoonCharacter::DoEvaVerticalHeld()
{
	// Grab a rail with Ctrl (brace) and push off still holding it: the jets come live with Ctrl down, and that must not
	// be down-thrust. Any frame the jets are off while a key is held marks it stale until it is pressed again.
	if (!(bEvaUpInputHeld && !bEvaUpInputStale) && !(bEvaDownInputHeld && !bEvaDownInputStale))
	{
		return;
	}
	if (!TTMCharacterJetKeyLocal::AreJetsLiveNow(this))
	{
		bEvaUpInputStale = bEvaUpInputStale || bEvaUpInputHeld;
		bEvaDownInputStale = bEvaDownInputStale || bEvaDownInputHeld;
		SendJetVerticalInput();
	}
}

void AToTheMoonCharacter::SendJetVerticalInput()
{
	TTMEvaPhysicsBridge::SetJetVerticalInput(this, GetJetVerticalInput());
}

void AToTheMoonCharacter::DoEvaHold()
{
	// Not live (inside, on a rail, unclipped, empty): nothing here; Jump on the same key puffs as before
	TTMEvaPhysicsBridge::ToggleStationHold(this);
}

void AToTheMoonCharacter::SetupEvaFallbackInput()
{
	// Every asset set: nothing to do. (Once made, the runtime context is added again on every possession.)
	if (!EvaFallbackInputContext && BraceAction && ReelAction && EvaUpAction && EvaDownAction && EvaHoldAction)
	{
		return;
	}
	const APlayerController* PC = Cast<APlayerController>(GetController());
	ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem)
	{
		return;
	}
	// Runtime stand-ins (Digital), like the pilot seat's: work in PIE before IA_Brace / IA_Reel exist
	auto MakeEvaAction = [this](const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(this, FName(Name), RF_Transient);
		Action->ValueType = EInputActionValueType::Boolean;
		return Action;
	};
	if (!EvaFallbackInputContext)
	{
		EvaFallbackInputContext = NewObject<UInputMappingContext>(this, TEXT("IMC_EvaFallback"), RF_Transient);
		if (!BraceAction)
		{
			BraceAction = MakeEvaAction(TEXT("IA_Brace_Runtime"));
			// F6e-2: never consumes Ctrl, so an IA_EvaDown in a lower context (IMC_Default) still hears it
			BraceAction->bConsumeInput = false;
			EvaFallbackInputContext->MapKey(BraceAction, EKeys::LeftControl);
		}
		if (!ReelAction)
		{
			ReelAction = MakeEvaAction(TEXT("IA_Reel_Runtime"));
			EvaFallbackInputContext->MapKey(ReelAction, EKeys::R);
		}
		// F6e: Jake's binding (Left Shift up, Left Ctrl down, Space hold); Ctrl and Space share keys with Brace and Jump.
		// They never consume their key: this context sits above IMC_Default, and a consuming Space here would swallow Jump
		if (!EvaUpAction)
		{
			EvaUpAction = MakeEvaAction(TEXT("IA_EvaUp_Runtime"));
			EvaUpAction->bConsumeInput = false;
			EvaFallbackInputContext->MapKey(EvaUpAction, EKeys::LeftShift);
		}
		if (!EvaDownAction)
		{
			EvaDownAction = MakeEvaAction(TEXT("IA_EvaDown_Runtime"));
			EvaDownAction->bConsumeInput = false;
			EvaFallbackInputContext->MapKey(EvaDownAction, EKeys::LeftControl);
		}
		if (!EvaHoldAction)
		{
			EvaHoldAction = MakeEvaAction(TEXT("IA_EvaHold_Runtime"));
			EvaHoldAction->bConsumeInput = false;
			EvaFallbackInputContext->MapKey(EvaHoldAction, EKeys::SpaceBar);
		}
	}
	// Priority 1: above IMC_Default (0), under the pilot seat's (it takes Left Ctrl while seated)
	Subsystem->AddMappingContext(EvaFallbackInputContext, 1);
	EvaFallbackInputPlayer = LocalPlayer;
	UE_LOG(LogToTheMoon, Log, TEXT("%s: EVA input from runtime actions (set IA_Brace / IA_Reel / IA_EvaUp / IA_EvaDown / IA_EvaHold on the character Blueprint)."), *GetNameSafe(this));
}

void AToTheMoonCharacter::RemoveEvaFallbackInput()
{
	ULocalPlayer* LocalPlayer = EvaFallbackInputPlayer.Get();
	if (EvaFallbackInputContext && LocalPlayer)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->RemoveMappingContext(EvaFallbackInputContext);
		}
	}
	EvaFallbackInputPlayer.Reset();
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug: ship motion (not in Shipping)

void AToTheMoonCharacter::ShipShake(const FString& Intensity)
{
#if !UE_BUILD_SHIPPING
	// String, not float: a missing float argument fails to import and the command never runs
	const float Value = FCString::Atof(*Intensity);
	ServerShipMotionDebug(static_cast<uint8>(ToTheMoonCharacterLocal::EShipDebugCmd::Shake), Value > 0.f ? FMath::Min(Value, 10.f) : 1.f);
#endif
}

void AToTheMoonCharacter::ShipDraft(const FString& Mode)
{
#if !UE_BUILD_SHIPPING
	using ToTheMoonCharacterLocal::EShipDebugCmd;
	const FString Trimmed = Mode.TrimStartAndEnd();
	const bool bSteady = Trimmed.Equals(TEXT("steady"), ESearchCase::IgnoreCase) || Trimmed == TEXT("0");
	ServerShipMotionDebug(static_cast<uint8>(bSteady ? EShipDebugCmd::DraftSteady : EShipDebugCmd::DraftBurst), 0.f);
#endif
}

void AToTheMoonCharacter::ShipStop()
{
#if !UE_BUILD_SHIPPING
	ServerShipMotionDebug(static_cast<uint8>(ToTheMoonCharacterLocal::EShipDebugCmd::Stop), 0.f);
#endif
}

void AToTheMoonCharacter::ShipKick(const FString& SpeedCmS)
{
#if !UE_BUILD_SHIPPING
	const float Value = FCString::Atof(*SpeedCmS);
	ServerShipMotionDebug(static_cast<uint8>(ToTheMoonCharacterLocal::EShipDebugCmd::Kick), Value > 0.f ? Value : 300.f);
#endif
}

void AToTheMoonCharacter::PropSecure(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	using ToTheMoonCharacterLocal::EShipDebugCmd;
	const FString Trimmed = OnOff.TrimStartAndEnd();
	EShipDebugCmd Command = EShipDebugCmd::SecureToggle;
	if (Trimmed == TEXT("1") || Trimmed.Equals(TEXT("on"), ESearchCase::IgnoreCase))
	{
		Command = EShipDebugCmd::SecureOn;
	}
	else if (Trimmed == TEXT("0") || Trimmed.Equals(TEXT("off"), ESearchCase::IgnoreCase))
	{
		Command = EShipDebugCmd::SecureOff;
	}
	ServerShipMotionDebug(static_cast<uint8>(Command), 0.f);
#endif
}

void AToTheMoonCharacter::ShipBrake(const FString& Intensity)
{
#if !UE_BUILD_SHIPPING
	const float Value = FCString::Atof(*Intensity);
	ServerShipMotionDebug(static_cast<uint8>(ToTheMoonCharacterLocal::EShipDebugCmd::Brake), Value > 0.f ? FMath::Min(Value, 10.f) : 1.f);
#endif
}

void AToTheMoonCharacter::ShipClunk(const FString& SidewaysCmS)
{
#if !UE_BUILD_SHIPPING
	// Signed: + toward the volume's side direction, - the other way, none (0) a random side at the default speed
	const float Value = FCString::Atof(*SidewaysCmS.TrimStartAndEnd());
	ServerShipMotionDebug(static_cast<uint8>(ToTheMoonCharacterLocal::EShipDebugCmd::Clunk), FMath::IsFinite(Value) ? Value : 0.f);
#endif
}

void AToTheMoonCharacter::ShipDock()
{
#if !UE_BUILD_SHIPPING
	ServerShipMotionDebug(static_cast<uint8>(ToTheMoonCharacterLocal::EShipDebugCmd::Dock), 0.f);
#endif
}

void AToTheMoonCharacter::ServerShipMotionDebug_Implementation(uint8 Command, float Value)
{
#if !UE_BUILD_SHIPPING
	using ToTheMoonCharacterLocal::EShipDebugCmd;

	APlayerController* PC = Cast<APlayerController>(GetController());
	auto Reply = [this, PC](const FString& Text)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[ShipDebug] %s: %s"), *GetNameSafe(this), *Text);
		if (PC)
		{
			PC->ClientMessage(Text);
		}
	};

	const EShipDebugCmd Cmd = static_cast<EShipDebugCmd>(Command);

	// Secure / release the prop we look at
	if (Cmd == EShipDebugCmd::SecureOn || Cmd == EShipDebugCmd::SecureOff || Cmd == EShipDebugCmd::SecureToggle)
	{
		FVector EyeLocation;
		FRotator EyeRotation;
		GetActorEyesViewPoint(EyeLocation, EyeRotation);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShipDebugSecureTrace), false, this);
		FHitResult Hit;
		const FVector End = EyeLocation + EyeRotation.Vector() * ToTheMoonCharacterLocal::ShipDebugSecureReachCm;
		ACargoCrate* Crate = (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, EyeLocation, End, ECC_Visibility, Params))
			? Cast<ACargoCrate>(Hit.GetActor()) : nullptr;
		if (!Crate)
		{
			Reply(TEXT("PropSecure: look at a crate or prop within 3 m"));
			return;
		}
		const bool bSecure = Cmd == EShipDebugCmd::SecureOn || (Cmd == EShipDebugCmd::SecureToggle && !Crate->IsSecured());
		Crate->SetSecured(bSecure);
		Reply(FString::Printf(TEXT("PropSecure: %s %s"), *Crate->GetName(), bSecure ? TEXT("secured") : TEXT("released")));
		return;
	}

	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	if (!Volume)
	{
		Reply(TEXT("No AShipInteriorVolume in this level"));
		return;
	}

	switch (Cmd)
	{
	case EShipDebugCmd::Shake:
	{
		FShipShakeParams Params = Volume->GetLaunchShakeTuning();
		Params.Intensity = FMath::Clamp(Value, 0.f, 10.f);
		Volume->StartLaunchShake(Params);
		Reply(FString::Printf(TEXT("ShipShake: %.0f s at intensity %.1f"), Params.DurationSeconds, Params.Intensity));
		break;
	}
	case EShipDebugCmd::DraftBurst:
	case EShipDebugCmd::DraftSteady:
	{
		const bool bBurst = Cmd == EShipDebugCmd::DraftBurst;
		Volume->StartDraft(Volume->GetAftFaceCentre(), Volume->GetAftDirection(), bBurst);
		Reply(FString::Printf(TEXT("ShipDraft: %s out of the aft face (ShipStop to end)"), bBurst ? TEXT("burst then steady") : TEXT("steady")));
		break;
	}
	case EShipDebugCmd::Stop:
		Volume->ResetMotion();
		Reply(TEXT("ShipStop: shake and draft stopped"));
		break;
	case EShipDebugCmd::Kick:
	{
		TArray<UPrimitiveComponent*> Bodies;
		Volume->GatherLooseBodies(Bodies);
		for (UPrimitiveComponent* Body : Bodies)
		{
			Volume->KickActor(Body->GetOwner(), Volume->GetAftDirection() * FMath::Clamp(Value, 0.f, 2000.f));
		}
		Reply(FString::Printf(TEXT("ShipKick: %d loose bod%s kicked aft at %.0f cm/s"), Bodies.Num(), Bodies.Num() == 1 ? TEXT("y") : TEXT("ies"), Value));
		break;
	}
	case EShipDebugCmd::Brake:
	{
		FShipShakeParams Params = Volume->GetDockingBrakeTuning();
		Params.Intensity = FMath::Clamp(Value, 0.f, 10.f);
		Volume->StartDockingBrake(Params);
		Reply(FString::Printf(TEXT("ShipBrake: docking brake %.1f s at intensity %.1f (loose things slide to the nose)"), Params.DurationSeconds, Params.Intensity));
		break;
	}
	case EShipDebugCmd::Clunk:
	{
		TArray<UPrimitiveComponent*> Bodies;
		Volume->GatherLooseBodies(Bodies);
		const FVector Sideways = ToTheMoonCharacterLocal::ShipDebugClunk(Volume, FMath::Clamp(Value, -2000.f, 2000.f));
		Reply(FString::Printf(TEXT("ShipClunk: %d loose bod%s kicked %s cm/s sideways + %.0f hop"), Bodies.Num(), Bodies.Num() == 1 ? TEXT("y") : TEXT("ies"),
			*Sideways.ToCompactString(), ToTheMoonCharacterLocal::ShipDebugClunkHopCmS));
		break;
	}
	case EShipDebugCmd::Dock:
	{
		const FShipShakeParams Params = Volume->GetDockingBrakeTuning();
		Volume->StartDockingBrake(Params);
		const float ClunkDelay = Params.DurationSeconds + ToTheMoonCharacterLocal::ShipDebugDockClunkDelaySeconds;
		if (UWorld* World = GetWorld())
		{
			FTimerHandle Handle;
			const TWeakObjectPtr<AShipInteriorVolume> WeakVolume(Volume);
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Volume, [WeakVolume]()
			{
				ToTheMoonCharacterLocal::ShipDebugClunk(WeakVolume.Get(), 0.f);
			}), ClunkDelay, false);
		}
		Reply(FString::Printf(TEXT("ShipDock: docking brake %.1f s, clunk at T+%.1f s (ShipStop does not cancel the clunk)"), Params.DurationSeconds, ClunkDelay));
		break;
	}
	default:
		Reply(FString::Printf(TEXT("Unknown ship debug command %d"), Command));
		break;
	}
#endif
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug: hose tether and nozzle grab rules (not in Shipping)

void AToTheMoonCharacter::HoseTether(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	// One string (a missing argument must not stop the command, see Docs/Gotchas.md)
	ServerHoseTetherDebug(Args.TrimStartAndEnd().Left(64));
#endif
}

void AToTheMoonCharacter::ServerHoseTetherDebug_Implementation(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	using namespace ToTheMoonCharacterLocal;

	APlayerController* PC = Cast<APlayerController>(GetController());
	auto Reply = [this, PC](const FString& Text)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[HoseDebug] %s: %s"), *GetNameSafe(this), *Text);
		if (PC)
		{
			PC->ClientMessage(Text);
		}
	};
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<FString> Words;
	Args.ParseIntoArrayWS(Words);
	const FString Sub = Words.Num() > 0 ? Words[0].ToLower() : FString(TEXT("status"));
	const FString Value = Words.Num() > 1 ? Words[1] : FString();

	if (Sub == TEXT("status"))
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			TInlineComponentArray<UHoseTetherComponent*> Tethers(*It);
			for (const UHoseTetherComponent* Tether : Tethers)
			{
				Reply(FString::Printf(TEXT("HoseTether %s: %s"), *It->GetName(), *Tether->DescribeState()));
				++Count;
			}
		}
		if (Count == 0)
		{
			Reply(TEXT("HoseTether: no hoses in this level (HoseTether attach tethers the prop you look at)"));
		}
		return;
	}

	if (Sub == TEXT("attach"))
	{
		ACargoCrate* Crate = ShipDebugLookedAtCrate(this);
		if (!Crate)
		{
			Reply(TEXT("HoseTether attach: look at a crate or prop within 3 m"));
			return;
		}
		const float Length = Value.IsEmpty() ? HoseDebugDefaultLengthCm : FMath::Clamp(FCString::Atof(*Value), 50.f, 3000.f);
		const UCapsuleComponent* Capsule = GetCapsuleComponent();
		const float FeetZ = GetActorLocation().Z - (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.f);
		const FVector ReelLocation(GetActorLocation().X, GetActorLocation().Y, FeetZ + HoseDebugReelHeightCm);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AHoseTetherAnchor* Reel = World->SpawnActor<AHoseTetherAnchor>(ReelLocation, FRotator::ZeroRotator, Spawn);
		if (!Reel || !Reel->GetTether())
		{
			Reply(TEXT("HoseTether attach: could not spawn a hose reel"));
			return;
		}
		Reel->Tags.Add(HoseDebugTag);
		Reel->GetTether()->SetMaxLengthCm(Length);
		Reel->GetTether()->SetTetheredActor(Crate);
		Reply(FString::Printf(TEXT("HoseTether attach: %s on a %.0f cm hose from %s (walk away with it: it slips out at the end and swings back)"),
			*Crate->GetName(), Length, *ReelLocation.ToCompactString()));
		return;
	}

	if (Sub == TEXT("detach"))
	{
		int32 Removed = 0;
		for (TActorIterator<AHoseTetherAnchor> It(World); It; ++It)
		{
			if (It->ActorHasTag(HoseDebugTag))
			{
				It->Destroy();
				++Removed;
			}
		}
		Reply(FString::Printf(TEXT("HoseTether detach: %d debug hose reel%s removed"), Removed, Removed == 1 ? TEXT("") : TEXT("s")));
		return;
	}

	if (Sub == TEXT("length"))
	{
		const float Length = FMath::Clamp(FCString::Atof(*Value), 50.f, 3000.f);
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			TInlineComponentArray<UHoseTetherComponent*> Tethers(*It);
			for (UHoseTetherComponent* Tether : Tethers)
			{
				Tether->SetMaxLengthCm(Length);
				++Count;
			}
		}
		Reply(FString::Printf(TEXT("HoseTether length: %d hose%s set to %.0f cm (a non-replicated pump station's hose only changes on the server)"),
			Count, Count == 1 ? TEXT("") : TEXT("s"), Length));
		return;
	}

	if (Sub == TEXT("aim") || Sub == TEXT("lockgrab"))
	{
		ACargoCrate* Crate = ShipDebugLookedAtCrate(this);
		UGrabbableComponent* Grabbable = Crate ? Crate->GetGrabbable() : nullptr;
		if (!Grabbable)
		{
			Reply(FString::Printf(TEXT("HoseTether %s: look at a crate or prop within 3 m"), *Sub));
			return;
		}
		if (Sub == TEXT("aim"))
		{
			const bool bOn = ShipDebugParseOnOff(Value, Grabbable->IsAimAlongView());
			Grabbable->SetAimAlongView(bOn);
			Reply(FString::Printf(TEXT("HoseTether aim: %s held aim %s (spout +X along the view; takes effect at the next grab)"),
				*Crate->GetName(), bOn ? TEXT("on") : TEXT("off")));
		}
		else
		{
			const bool bOn = ShipDebugParseOnOff(Value, Crate->GetGrabReleasesLock());
			Crate->SetGrabReleasesLock(bOn);
			Reply(FString::Printf(TEXT("HoseTether lockgrab: a grab %s %s's lock (secured: %s)"),
				bOn ? TEXT("releases") : TEXT("no longer releases"), *Crate->GetName(), Crate->IsSecured() ? TEXT("yes") : TEXT("no")));
		}
		return;
	}

	Reply(TEXT("HoseTether [status|attach [LengthCm]|detach|length <Cm>|aim [1|0]|lockgrab [1|0]]"));
#endif
}
