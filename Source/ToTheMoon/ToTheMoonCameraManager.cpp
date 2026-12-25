// Copyright Epic Games, Inc. All Rights Reserved.


#include "ToTheMoonCameraManager.h"
#include "Vitals/CrewSpectate.h"
#include "Vitals/VitalsFx.h"
#include "Flight/ShipNavComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

AToTheMoonCameraManager::AToTheMoonCameraManager()
{
	// set the min/max pitch
	ViewPitchMin = -70.0f;
	ViewPitchMax = 80.0f;
}

void AToTheMoonCameraManager::ProcessViewRotation(float DeltaTime, FRotator& OutViewRotation, FRotator& OutDeltaRot)
{
	const ACharacter* Character = PCOwner ? Cast<ACharacter>(PCOwner->GetPawn()) : nullptr;
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const FVector Gravity = Movement ? Movement->GetGravityDirection() : FVector::DownVector;
	const bool bCustom = Movement && Movement->HasCustomGravity();

	// Normal gravity (and not just back from a custom one): the engine's view rotation as usual
	if (!bCustom && !bLastViewGravityCustom)
	{
		LastViewGravity = Gravity;
		Super::ProcessViewRotation(DeltaTime, OutViewRotation, OutDeltaRot);
		return;
	}

	// The view turns with the gravity since the last frame, then the look input and pitch limits apply in the gravity
	// frame, with no roll there (so the view is level with the floor under the character)
	FQuat View = OutViewRotation.Quaternion();
	if (!LastViewGravity.IsNearlyZero() && !LastViewGravity.Equals(Gravity))
	{
		View = FQuat::FindBetweenNormals(LastViewGravity, Gravity) * View;
	}
	LastViewGravity = Gravity;
	bLastViewGravityCustom = bCustom;

	// Same frame as the movement component's (FindBetweenNormals(Up, -Gravity) inverted)
	const FQuat WorldToGravity = FQuat::FindBetweenNormals(Gravity, FVector::DownVector);
	FRotator Relative = (WorldToGravity * View).Rotator();
	Super::ProcessViewRotation(DeltaTime, Relative, OutDeltaRot);
	Relative.Roll = 0.0f;
	OutViewRotation = (WorldToGravity.Inverse() * Relative.Quaternion()).Rotator();
}

void AToTheMoonCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	Super::UpdateViewTarget(OutVT, DeltaTime);

	// Bank roll: the view leans against the cabin tilt while the viewed pawn is inside the ship
	float TargetRoll = 0.0f;
	float SmoothingSeconds = 0.3f;
	if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		SmoothingSeconds = Nav->GetFeltTuning().CameraRollSmoothingSeconds;
		const APawn* Pawn = PCOwner ? PCOwner->GetPawn() : nullptr;
		const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
		if (Pawn && Volume && Volume->ContainsPoint(Pawn->GetActorLocation()))
		{
			TargetRoll = Nav->GetCameraFeltRollDeg();
		}
	}
	const float Alpha = 1.0f - FMath::Exp(-FMath::Max(DeltaTime, 0.0f) / FMath::Max(SmoothingSeconds, 0.01f));
	FeltRollDeg += (TargetRoll - FeltRollDeg) * Alpha;
	if (FMath::Abs(FeltRollDeg) > 0.01f)
	{
		OutVT.POV.Rotation.Roll += FeltRollDeg;
	}

	// Stage 17 V5: the woozy roll, plus or minus 2 deg at 0.5 Hz (local, cosmetic; off under reduced motion)
	const float WoozyRoll = TTMVitalsFx::GetWoozyRollDeg(PCOwner);
	if (WoozyRoll != 0.0f)
	{
		OutVT.POV.Rotation.Roll += WoozyRoll;
	}

	// Stage 17 V3: a spectator's EYES / SHOULDER / ship cam / remains view (local)
	if (UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PCOwner))
	{
		Spectate->ApplyCamera(OutVT, DeltaTime);
	}
}
