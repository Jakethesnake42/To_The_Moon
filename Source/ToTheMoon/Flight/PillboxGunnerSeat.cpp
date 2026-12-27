// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PillboxTurret.h"
#include "Passengers/PassengerCharacter.h"
#include "Vitals/CrewVitalsComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "PillboxGunnerSeat"

namespace TTMPillboxSeatLocal
{
	/** The stand-up spot: this far above the floor point the capsule's bottom goes (cm), as the pilot seat. */
	constexpr float PillboxSeatExitLiftCm = 2.0f;

	FString PillboxSeatPlayerName(const APawn* Pawn)
	{
		const APlayerState* State = Pawn ? Pawn->GetPlayerState() : nullptr;
		const FString Name = State ? State->GetPlayerName() : FString();
		return !Name.IsEmpty() ? Name : (Pawn ? Pawn->GetName() : FString(TEXT("someone")));
	}
}

APillboxGunnerSeat::APillboxGunnerSeat()
{
	// The pilot seat's rules, no nav controls (as the copilot seat), the look free all the way round
	bCopilotSeat = true;
	bSeatedFreeYaw = true;
	SeatedLookYawLimitDeg = 179.0f;
	SeatedLookPitchMinDeg = -5.0f;
	SeatedLookPitchMaxDeg = 85.0f;
	DefaultSeatedPitchDeg = 10.0f;

	// No seat mesh of its own (the seat is part of the turret's bubble); the points are set from the turret frame
	SeatMeshAsset.Reset();
	FallbackSeatMeshAsset.Reset();
	bSnapPointsToMeshSockets = false;
	EyeSocketName = FName(TEXT("GunnerEye"));
	ExitPointFallback = FVector(0.0f, 0.0f, -370.0f);
	if (PilotEye)
	{
		PilotEye->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	}
	if (ExitPoint)
	{
		ExitPoint->SetRelativeLocation(ExitPointFallback);
	}
	if (SitPoint)
	{
		SitPoint->SetRelativeLocation(FVector(0.0f, 0.0f, -20.0f));
	}
	// The cord is the Use target (APillboxTurret); this seat's own zone would sit in the dome
	if (UseZone)
	{
		UseZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

APillboxTurret* APillboxGunnerSeat::GetTurret() const
{
	return Cast<APillboxTurret>(GetOwner());
}

APillboxGunnerSeat* APillboxGunnerSeat::FindGunnerSeatOccupiedBy(const APawn* Pawn)
{
	return Cast<APillboxGunnerSeat>(FindSeatOccupiedBy(Pawn));
}

void APillboxGunnerSeat::SetEyeLocal(const FVector& EyeLocal)
{
	if (PilotEye)
	{
		// The seat's root is at the turret's origin with its rotation: turret frame = seat frame
		PilotEye->SetRelativeLocation(EyeLocal);
	}
}

FText APillboxGunnerSeat::GetUsePrompt() const
{
	return LOCTEXT("PromptMan", "Man the Rock-Buster");
}

FText APillboxGunnerSeat::GetUsePromptFor(const APlayerController* User) const
{
	if (User && GetSeatedPawn() && GetSeatedPawn() == User->GetPawn())
	{
		return LOCTEXT("PromptDrop", "Drop out of the Rock-Buster");
	}
	return GetUsePrompt();
}

bool APillboxGunnerSeat::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	// The gunner getting down (Use or Space)
	if (GetSeatedPawn() == Pawn)
	{
		return true;
	}
	// The cord's sit, 0.4 s after the ladder dropped: the man rules again (the state may have changed meanwhile)
	if (bSittingFromCord)
	{
		return CanMan(User, OutRefusal);
	}
	// Anyone else reaches the gun only by the cord (a Use sent at the seat is never a way up: no teleport into the dome)
	if (!CanMan(User, OutRefusal))
	{
		return false;
	}
	OutRefusal = LOCTEXT("RefuseUseCord", "[Ship] Pull the cord under the hatch to man the Rock-Buster.");
	return false;
}

bool APillboxGunnerSeat::CanMan(APlayerController* User, FText& OutRefusal) const
{
	APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	if (GetSeatedPawn() && GetSeatedPawn() != Pawn)
	{
		OutRefusal = FText::Format(LOCTEXT("RefuseOccupied", "[Ship] Rock-Buster occupied: {0} is on the gun."),
			FText::FromString(TTMPillboxSeatLocal::PillboxSeatPlayerName(GetSeatedPawn())));
		return false;
	}
	if (const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Pawn))
	{
		if (Vitals->IsDown())
		{
			OutRefusal = LOCTEXT("RefuseDown", "[Ship] You're out cold: nobody climbs a rope ladder like that.");
			return false;
		}
	}
	// It is manned from the cabin: never from the hull outside, nor with a tether clipped on (the line would run up the
	// ladder and through the dome)
	const ACharacter* Character = Cast<ACharacter>(Pawn);
	if (TTMEvaPhysicsBridge::IsOutside(Character) || TTMEvaPhysicsBridge::IsClipped(Character))
	{
		OutRefusal = LOCTEXT("RefuseOutside", "[Ship] Come in and unclip first: the Rock-Buster is manned from the cabin.");
		return false;
	}
	// The pilot seat's rules and wording: seated elsewhere, hands full, a passenger or a crewmate in hand
	return Super::CanStartUse(User, OutRefusal);
}

bool APillboxGunnerSeat::ServerSitFromCord(APlayerController* User, FText& OutRefusal)
{
	TGuardValue<bool> FromCord(bSittingFromCord, true);
	return ServerSit(User, OutRefusal);
}

FVector APillboxGunnerSeat::GetSeatedPawnLocation(const APawn* Pawn) const
{
	return GetActorTransform().TransformPosition(SeatedCapsuleCentre);
}

void APillboxGunnerSeat::OnSeatedPoseChanged(APawn* Pawn, bool bSeated)
{
	// At the sit the server calls this before the occupant is stored, so the caller's word decides here; the tick then
	// keeps the size following the pawn's state (ReconcileCapsules)
	ACharacter* Character = Cast<ACharacter>(Pawn);
	if (!Character)
	{
		return;
	}
	ApplyCapsuleFor(Character, bSeated && !UCrewVitalsComponent::IsDown(Character));
}

bool APillboxGunnerSeat::WantsShrunk(const APawn* Pawn) const
{
	return Pawn && GetSeatedPawn() == Pawn && !UCrewVitalsComponent::IsDown(Pawn);
}

void APillboxGunnerSeat::ApplyCapsuleFor(ACharacter* Character, bool bShrunk)
{
	UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return;
	}
	if (bShrunk)
	{
		ShrunkPawns.AddUnique(Character);
		if (!FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleHalfHeight(), SeatedCapsuleHalfHeight)
			|| !FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleRadius(), SeatedCapsuleRadius))
		{
			Capsule->SetCapsuleSize(SeatedCapsuleRadius, SeatedCapsuleHalfHeight, true);
		}
		return;
	}
	ShrunkPawns.Remove(Character);
	// Back to the class's own size (never a size this seat made): crouched while it is crouched (a limp body lies down,
	// and its later stand-up grows it from there)
	const ACharacter* Defaults = Character->GetClass()->GetDefaultObject<ACharacter>();
	const UCapsuleComponent* DefaultCapsule = Defaults ? Defaults->GetCapsuleComponent() : nullptr;
	if (!DefaultCapsule)
	{
		return;
	}
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const float HalfHeight = (Character->bIsCrouched && Movement) ? Movement->GetCrouchedHalfHeight() : DefaultCapsule->GetUnscaledCapsuleHalfHeight();
	if (!FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleHalfHeight(), HalfHeight)
		|| !FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleRadius(), DefaultCapsule->GetUnscaledCapsuleRadius()))
	{
		Capsule->SetCapsuleSize(DefaultCapsule->GetUnscaledCapsuleRadius(), HalfHeight, true);
	}
}

void APillboxGunnerSeat::ReconcileCapsules()
{
	// The occupant as replicated here (it may arrive before or after the pawn's own limp or crouch)
	if (ACharacter* Seated = Cast<ACharacter>(GetSeatedPawn()); Seated && WantsShrunk(Seated))
	{
		ApplyCapsuleFor(Seated, true);
	}
	for (int32 Index = ShrunkPawns.Num() - 1; Index >= 0; --Index)
	{
		ACharacter* Character = ShrunkPawns[Index].Get();
		if (!IsValid(Character))
		{
			ShrunkPawns.RemoveAt(Index);
		}
		else if (!WantsShrunk(Character))
		{
			ApplyCapsuleFor(Character, false);
		}
	}
}

void APillboxGunnerSeat::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The seat going away on this machine (the turret removed, a client's copy destroyed) gives every body back
	const TArray<TWeakObjectPtr<ACharacter>> Shrunk = ShrunkPawns;
	for (const TWeakObjectPtr<ACharacter>& Weak : Shrunk)
	{
		if (ACharacter* Character = Weak.Get(); IsValid(Character))
		{
			ApplyCapsuleFor(Character, false);
		}
	}
	ShrunkPawns.Reset();
	Super::EndPlay(EndPlayReason);
}

bool APillboxGunnerSeat::ServerMoveToExit(APawn* Pawn)
{
	using namespace TTMPillboxSeatLocal;
	if (!Pawn)
	{
		return false;
	}
	UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(Pawn->GetRootComponent());
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
	const FVector Lift(0.0f, 0.0f, HalfHeight + PillboxSeatExitLiftCm);
	const FTransform Frame = GetActorTransform();
	const FVector Under = Frame.TransformPosition(DropOutFloorPoint);
	const FVector AisleStep = Frame.TransformVector(FVector(DropOutAisleStepCm, 0.0f, 0.0f));

	// A standing passenger under the hatch is asked to step aside (stage 12's nudge); the gunner lands beside them anyway
	if (World)
	{
		for (TActorIterator<APassengerCharacter> It(World); It; ++It)
		{
			APassengerCharacter* Passenger = *It;
			if (Passenger && FVector::DistSquared2D(Passenger->GetActorLocation(), Under) < FMath::Square(DropOutNudgeRadiusCm)
				&& FMath::Abs(Passenger->GetActorLocation().Z - Under.Z) < 200.0f)
			{
				Passenger->RequestStepAside(Under + FVector(0.0f, 0.0f, 100.0f), FVector(0.0f, 0.0f, -1.0f), TEXT("the gunner drops out of the hatch"));
			}
		}
	}

	const FRotator Facing(0.0f, GetActorRotation().Yaw, 0.0f);
	const FVector Candidates[] = { Under + Lift, Under + AisleStep + Lift, Under - AisleStep + Lift };
	for (const FVector& Candidate : Candidates)
	{
		// With the check: the engine refuses the spot if someone or something is in the way
		if (Pawn->TeleportTo(Candidate, Facing, false, false))
		{
			UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s drops out of the hatch at %s."), *PillboxSeatPlayerName(Pawn), *Candidate.ToCompactString());
			return true;
		}
	}
	UE_LOG(LogPillbox, Warning, TEXT("[Pillbox] No free spot under the hatch: %s lands under it anyway."), *PillboxSeatPlayerName(Pawn));
	Pawn->TeleportTo(Under + Lift, Facing, false, true);
	return false;
}

bool APillboxGunnerSeat::BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const
{
	const APillboxTurret* Turret = GetTurret();
	bOutHintAmber = false;
	OutLines.Add(FString::Printf(TEXT("ROCK-BUSTER  |  SAFE (no gun fitted yet)%s"),
		(Turret && Turret->IsCollarStopShown()) ? TEXT("  |  COLLAR") : TEXT("")));
	OutLines.Add(bShowKeys ? TEXT("[Mouse] look all round   [Space] drop out to the cabin") : TEXT("[Space] drop out"));
	return true;
}

void APillboxGunnerSeat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ReconcileCapsules();
	if (IsLocalPilot())
	{
		UpdateLocalGunner(DeltaSeconds);
	}
	else
	{
		bTriggerWasDown = false;
	}
}

void APillboxGunnerSeat::UpdateLocalGunner(float DeltaSeconds)
{
	APawn* Pawn = GetSeatedPawn();
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	APillboxTurret* Turret = GetTurret();
	if (!PC || !Turret)
	{
		return;
	}
	Turret->SetLocalAim(PC, PC->GetControlRotation());

	// P1: the gun is SAFE everywhere: the trigger only clicks (the raw key: the seat's context eats it for the grabber)
	const bool bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::Gamepad_RightTrigger);
	if (bDown && !bTriggerWasDown)
	{
		Turret->PlayDryClick();
	}
	bTriggerWasDown = bDown;
}

#undef LOCTEXT_NAMESPACE
