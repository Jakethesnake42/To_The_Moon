// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PillboxTurret.h"
#include "Flight/PillboxSeatedPose.h"
#include "Flight/PillboxExposureModifier.h"
#include "Flight/PillboxGun.h"
#include "Flight/PillboxGunFeedback.h"
#include "HAL/IConsoleManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Components/SkeletalMeshComponent.h"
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

	/** The pose's pelvis point (turret frame) when the seat has no turret: HF Z 352, as the bubble's SeatPose. */
	const FVector PillboxSeatPelvisNoTurret(-2.0f, 0.0f, -18.0f);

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
		CrouchWatch.Remove(Character);
		if (!FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleHalfHeight(), SeatedCapsuleHalfHeight)
			|| !FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleRadius(), SeatedCapsuleRadius))
		{
			Capsule->SetCapsuleSize(SeatedCapsuleRadius, SeatedCapsuleHalfHeight, true);
		}
		// The body on the seat pan (bones only: the capsule above and the mesh component stay where they are)
		ApplyPoseFor(Character, bSeatedPose);
		return;
	}
	ShrunkPawns.Remove(Character);
	ApplyPoseFor(Character, false);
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
	// And the body on the capsule: crouched, the engine's crouch mesh offset (watched until they stand: a ragdoll may
	// put its own saved place back after this)
	if (Character->bIsCrouched)
	{
		CrouchWatch.AddUnique(Character);
		FixCrouchMeshOffset(Character);
	}
}

void APillboxGunnerSeat::FixCrouchMeshOffset(ACharacter* Character) const
{
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const ACharacter* Defaults = Character ? Character->GetClass()->GetDefaultObject<ACharacter>() : nullptr;
	const USkeletalMeshComponent* DefaultMesh = Defaults ? Defaults->GetMesh() : nullptr;
	const UCapsuleComponent* DefaultCapsule = Defaults ? Defaults->GetCapsuleComponent() : nullptr;
	if (!Mesh || !Capsule || !Movement || !DefaultMesh || !DefaultCapsule || !Character->bIsCrouched
		|| Mesh->IsSimulatingPhysics() || Mesh->GetAttachParent() != Capsule
		|| !FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleHalfHeight(), Movement->GetCrouchedHalfHeight()))
	{
		return;
	}
	// The engine's crouch at an already crouch-sized capsule (the seated one is the same height) sets no offset: the body
	// would hang the difference under the capsule until the stand-up. Read from the base offset the engine keeps for the
	// mesh (a proxy's network smoothing adds its own offset on the mesh after the drop-out teleport), and only that exact
	// case (the standing offset): never while ragdolled (above)
	const float Adjust = DefaultCapsule->GetUnscaledCapsuleHalfHeight() - Movement->GetCrouchedHalfHeight();
	const double StandingZ = DefaultMesh->GetRelativeLocation().Z;
	const double Z = Character->GetBaseTranslationOffset().Z;
	if (FMath::Abs(Adjust) < 0.5f || FMath::IsNearlyEqual(Z, StandingZ + Adjust, 1.0) || !FMath::IsNearlyEqual(Z, StandingZ, 1.0))
	{
		return;
	}
	Character->OnStartCrouch(Adjust, Adjust * Capsule->GetShapeScale());
	Mesh->UpdateComponentToWorld();
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s: crouched off the gun, the body back on its crouched capsule (+%.0f cm)."),
		*TTMPillboxSeatLocal::PillboxSeatPlayerName(Character), Adjust);
}

void APillboxGunnerSeat::ApplyPoseFor(ACharacter* Character, bool bPosed)
{
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	if (!bPosed)
	{
		FPillboxPosedBody Saved;
		if (PosedPawns.RemoveAndCopyValue(Character, Saved))
		{
			if (Saved.AnimationMode == static_cast<uint8>(EAnimationMode::AnimationBlueprint))
			{
				Mesh->SetAnimInstanceClass(Saved.AnimClass);
			}
			else
			{
				Mesh->SetAnimInstanceClass(nullptr);
				Mesh->SetAnimationMode(static_cast<EAnimationMode::Type>(Saved.AnimationMode));
			}
		}
		return;
	}
	if (!Mesh->GetSkinnedAsset())
	{
		return;
	}
	if (!PosedPawns.Contains(Character))
	{
		FPillboxPosedBody Saved;
		Saved.AnimClass = Mesh->GetAnimClass();
		Saved.AnimationMode = static_cast<uint8>(Mesh->GetAnimationMode());
		if (Saved.AnimClass && Saved.AnimClass->IsChildOf(UPillboxSeatedAnimInstance::StaticClass()))
		{
			// Never save our own pose as the body's: the class's own instead
			const ACharacter* Defaults = Character->GetClass()->GetDefaultObject<ACharacter>();
			Saved.AnimClass = (Defaults && Defaults->GetMesh()) ? Defaults->GetMesh()->GetAnimClass() : nullptr;
			Saved.AnimationMode = static_cast<uint8>(EAnimationMode::AnimationBlueprint);
		}
		PosedPawns.Add(Character, Saved);
		Mesh->SetAnimInstanceClass(UPillboxSeatedAnimInstance::StaticClass());
	}
	UpdatePoseTarget(Character);
}

void APillboxGunnerSeat::UpdatePoseTarget(ACharacter* Character) const
{
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	UPillboxSeatedAnimInstance* Pose = Mesh ? Cast<UPillboxSeatedAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	if (!Pose)
	{
		return;
	}
	FVector Pelvis = GetActorTransform().TransformPosition(TTMPillboxSeatLocal::PillboxSeatPelvisNoTurret);
	float Yaw = GetActorRotation().Yaw;
	if (const APillboxTurret* Turret = GetTurret())
	{
		Turret->GetSeatPose(Pelvis, Yaw);
	}
	Pose->SetSeatedTarget(Pelvis, Yaw, SeatedThighPitchDeg, SeatedShinPitchDeg, SeatedPoseBones);
}

TSubclassOf<UAnimInstance> APillboxGunnerSeat::GetSavedAnimClass(const ACharacter* Character) const
{
	const FPillboxPosedBody* Saved = PosedPawns.Find(const_cast<ACharacter*>(Character));
	return Saved ? Saved->AnimClass : nullptr;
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
			PosedPawns.Remove(ShrunkPawns[Index]);
			ShrunkPawns.RemoveAt(Index);
		}
		else if (!WantsShrunk(Character))
		{
			ApplyCapsuleFor(Character, false);
		}
	}
	// Bodies let go crouched: the crouch mesh offset until they stand
	for (int32 Index = CrouchWatch.Num() - 1; Index >= 0; --Index)
	{
		ACharacter* Character = CrouchWatch[Index].Get();
		if (!IsValid(Character) || !Character->bIsCrouched)
		{
			CrouchWatch.RemoveAt(Index);
		}
		else
		{
			FixCrouchMeshOffset(Character);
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
	TArray<TWeakObjectPtr<ACharacter>> Posed;
	PosedPawns.GetKeys(Posed);
	for (const TWeakObjectPtr<ACharacter>& Weak : Posed)
	{
		ApplyPoseFor(Weak.Get(), false);
	}
	PosedPawns.Reset();
	CrouchWatch.Reset();
	RestoreExposure();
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

#if !UE_BUILD_SHIPPING
namespace TTMPillboxSeatLocal
{
	/** Tests: hold the trigger on this machine's seated gunner (as if LMB were held). Per process. */
	int32 PillboxSeatTestTrigger = 0;
	FAutoConsoleVariableRef CVarPillboxSeatTestTrigger(TEXT("ttm.Pillbox.HoldTrigger"), PillboxSeatTestTrigger,
		TEXT("Tests: 1 holds the Rock-Buster's trigger for this machine's seated gunner (0 lets go)."));
}
#endif

bool APillboxGunnerSeat::BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const
{
	const APillboxTurret* Turret = GetTurret();
	const UPillboxGunComponent* Gun = Turret ? Turret->GetGun() : nullptr;
	bOutHintAmber = false;
	// Pillbox P2: the gun's state as this machine shows it (the gunner's own predicted heat)
	FString State;
	if (!Gun || !Gun->IsArmed())
	{
		State = TEXT("SAFE (arms in space flight)");
	}
	else if (Gun->IsOverheated())
	{
		State = FString::Printf(TEXT("OVERHEATED  %.0f s"), FMath::CeilToFloat(Gun->GetOverheatSecondsLeft()));
		bOutHintAmber = true;
	}
	else
	{
		State = FString::Printf(TEXT("ARMED  |  HEAT %d %%"), FMath::RoundToInt(Gun->GetHeat01() * 100.0f));
	}
	OutLines.Add(FString::Printf(TEXT("ROCK-BUSTER  |  %s%s"), *State,
		(Turret && Turret->IsCollarStopShown()) ? TEXT("  |  COLLAR") : TEXT("")));
	OutLines.Add(bShowKeys ? TEXT("[LMB] hold to fire   [Mouse] look all round   [Space] drop out to the cabin") : TEXT("[LMB] fire   [Space] drop out"));
	return true;
}

void APillboxGunnerSeat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ReconcileCapsules();
	UpdateExposure(DeltaSeconds);
	if (IsLocalPilot())
	{
		UpdateLocalGunner(DeltaSeconds);
	}
	else
	{
		bTriggerWasDown = false;
	}
}

void APillboxGunnerSeat::UpdateExposure(float DeltaSeconds)
{
	// Local: the seated gunner in space gets a fixed exposure (auto exposure meters the black sky and clips the sunlit
	// nose and the stars; Docs/Art/Pillbox_Brief.md "Review 2"), blended in and out. A camera modifier of its own: the
	// camera's own post-process settings are never touched
	const APillboxTurret* Turret = GetTurret();
	APawn* Pawn = IsLocalPilot() ? GetSeatedPawn() : nullptr;
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const ULaunchSequenceComponent* Launch = PC ? ULaunchSequenceComponent::Get(this) : nullptr;
	APlayerCameraManager* Wanted = (PC && Turret && Launch && Launch->IsExteriorSpace()) ? PC->PlayerCameraManager.Get() : nullptr;
	if (!ExposureModifier.IsValid() || !ExposureCameraManager.IsValid())
	{
		ExposureModifier.Reset();
		ExposureCameraManager.Reset();
		ExposureWeight = 0.0f;
	}
	if (Wanted && ExposureCameraManager.IsValid() && ExposureCameraManager.Get() != Wanted)
	{
		RestoreExposure();
	}
	if (Wanted && !ExposureModifier.IsValid())
	{
		ExposureModifier = Cast<UPillboxExposureModifier>(Wanted->AddNewCameraModifier(UPillboxExposureModifier::StaticClass()));
		ExposureCameraManager = Wanted;
		ExposureWeight = 0.0f;
	}
	UPillboxExposureModifier* Modifier = ExposureModifier.Get();
	if (!Modifier)
	{
		return;
	}
	const float BlendSeconds = Turret ? Turret->SpaceExposureBlendSeconds : 0.3f;
	const float Step = BlendSeconds > UE_KINDA_SMALL_NUMBER ? DeltaSeconds / BlendSeconds : 1.0f;
	ExposureWeight = FMath::Clamp(ExposureWeight + (Wanted ? Step : -Step), 0.0f, 1.0f);
	if (!Wanted && ExposureWeight <= 0.0f)
	{
		RestoreExposure();
		return;
	}
	if (Turret)
	{
		FPostProcessSettings Settings;
		const float EV100 = Turret->GetSpaceExposureEV100();
		Settings.bOverride_AutoExposureMethod = true;
		Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
		Settings.bOverride_AutoExposureMinBrightness = true;
		Settings.AutoExposureMinBrightness = EV100;
		Settings.bOverride_AutoExposureMaxBrightness = true;
		Settings.AutoExposureMaxBrightness = EV100;
		Settings.bOverride_AutoExposureBias = true;
		Settings.AutoExposureBias = 0.0f;
		Settings.bOverride_BloomIntensity = true;
		Settings.BloomIntensity = Turret->SpaceBloomIntensity;
		Modifier->Settings = Settings;
	}
	Modifier->Weight = ExposureWeight;
}

void APillboxGunnerSeat::RestoreExposure()
{
	if (APlayerCameraManager* CameraManager = ExposureCameraManager.Get())
	{
		if (UPillboxExposureModifier* Modifier = ExposureModifier.Get())
		{
			Modifier->Weight = 0.0f;
			CameraManager->RemoveCameraModifier(Modifier);
		}
	}
	ExposureModifier.Reset();
	ExposureCameraManager.Reset();
	ExposureWeight = 0.0f;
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

	// Pillbox P2: hold to fire (LMB or the gamepad's right trigger; the raw key: the seat's context eats it for the
	// grabber). The gun paces the bolts; SAFE or locked gives one dry click per pull, never silence.
	bool bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::Gamepad_RightTrigger);
#if !UE_BUILD_SHIPPING
	bDown = bDown || TTMPillboxSeatLocal::PillboxSeatTestTrigger != 0;
#endif
	if (!bDown)
	{
		bTriggerWasDown = false;
		bDryClickedThisPull = false;
		return;
	}
	UPillboxGunComponent* Gun = Turret->GetGun();
	const FVector AimDir = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Vector() : PC->GetControlRotation().Vector();
	const EPillboxFireResult Result = Gun ? Gun->LocalTryFire(PC, AimDir) : EPillboxFireResult::NotFitted;
	LastFireResult = Result;
	const bool bRefused = Result == EPillboxFireResult::Safe || Result == EPillboxFireResult::Overheated
		|| Result == EPillboxFireResult::NotFitted;
	if (bRefused && !bDryClickedThisPull)
	{
		bDryClickedThisPull = true;
		if (UPillboxGunFeedbackComponent* Fx = Turret->GetFeedback())
		{
			Fx->PlayDryClick();
		}
		else
		{
			Turret->PlayDryClick();
		}
	}
	bTriggerWasDown = true;
}

#undef LOCTEXT_NAMESPACE
