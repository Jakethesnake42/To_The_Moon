// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ToTheMoon.h"
#include "Physics/GrabberComponent.h"
#include "ToTheMoonCharacterMovementComponent.h"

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
}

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

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AToTheMoonCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AToTheMoonCharacter::LookInput);

		// Grab / drop toggle and throw (slots may be empty until the input assets exist)
		if (GrabAction)
		{
			EnhancedInputComponent->BindAction(GrabAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoGrab);
		}
		if (ThrowAction)
		{
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Started, this, &AToTheMoonCharacter::DoThrow);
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

void AToTheMoonCharacter::DoAim(float Yaw, float Pitch)
{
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
}

void AToTheMoonCharacter::DoJumpStart()
{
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
	if (Grabber)
	{
		Grabber->RequestGrabOrDrop();
	}
}

void AToTheMoonCharacter::DoThrow()
{
	if (Grabber)
	{
		Grabber->RequestThrow();
	}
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
	Super::UnPossessed();
}
