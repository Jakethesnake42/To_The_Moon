// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/RecoveryTugVisual.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace TTMRecoveryTugLocal
{
	const FName TugNetSocket(TEXT("Net"));

	/** The approach (Docs/Art/EVA_Brief.md section 21: "flies in from 60 m along a curve over 8 s"): it sets off this long
	 *  after the call (s), starts this far out (cm, aft / up / to the side), bows through the control point, and is in
	 *  place this long before the pickup (s), when the net swing starts. */
	constexpr float TugApproachDelaySeconds = 1.0f;
	constexpr float TugStartAftCm = 6000.0f;
	constexpr float TugStartUpCm = 800.0f;
	constexpr float TugStartSideCm = 1500.0f;
	constexpr float TugCurveAftCm = 2500.0f;
	constexpr float TugCurveSideCm = 2500.0f;
	constexpr float TugBankDeg = 15.0f;

	/** The net swing round the floater (0.6 s, the brief) ends at the pickup; the floater hides half way through. */
	constexpr float TugSwingSeconds = 0.6f;
	constexpr float TugSwingYawDeg = 35.0f;

	/** No pickup seen this long after the arrival time (s): leave anyway (and show the floater again). */
	constexpr float TugNoPickupGiveUpSeconds = 3.0f;

	/** Leaving with its catch: a quick turn, then off aft and up, accelerating; gone after this long (s). */
	constexpr float TugLeaveTurnSeconds = 1.2f;
	constexpr float TugLeaveAccelCmS2 = 800.0f;
	constexpr float TugLeaveLifeSeconds = 6.0f;

	/** Turning back, disappointed: a slow turn with its nose drooping, then a dawdle away. */
	constexpr float TugSulkTurnSeconds = 2.5f;
	constexpr float TugSulkDroopDeg = 12.0f;
	constexpr float TugSulkSpeedCmS = 150.0f;
	constexpr float TugSulkAccelCmS2 = 300.0f;
	constexpr float TugSulkLifeSeconds = 8.0f;

	float TugSmooth(float Alpha)
	{
		Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);
		return Alpha * Alpha * (3.0f - 2.0f * Alpha);
	}
}

ARecoveryTugVisual::ARecoveryTugVisual()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetMobility(EComponentMobility::Movable);
}

ARecoveryTugVisual* ARecoveryTugVisual::SpawnFor(UOutsideStateComponent* Outside, double ArriveServerTime, float WaitSeconds)
{
	using namespace TTMRecoveryTugLocal;

	ACharacter* Floater = Outside ? Cast<ACharacter>(Outside->GetOwner()) : nullptr;
	UWorld* World = Floater ? Floater->GetWorld() : nullptr;
	UStaticMesh* TugMesh = TTMEva::LoadEvaArt(TEXT("SM_RecoveryTug"));
	if (!World || !TugMesh || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ARecoveryTugVisual* Tug = World->SpawnActor<ARecoveryTugVisual>(ARecoveryTugVisual::StaticClass(),
		FTransform(Floater->GetActorLocation() + FVector(0.0f, TugStartAftCm, TugStartUpCm)), Params);
	if (!Tug)
	{
		return nullptr;
	}
	Tug->Mesh->SetStaticMesh(TugMesh);
	Tug->ScoopSound = TTMEva::LoadEvaSfx(TEXT("SFX_TugScoop"));
	Tug->Outside = Outside;
	Tug->Floater = Floater;
	Tug->ArriveServerTime = ArriveServerTime;
	Tug->CallServerTime = ArriveServerTime - FMath::Max(0.0f, WaitSeconds);
	if (Tug->Mesh->DoesSocketExist(TugNetSocket))
	{
		Tug->NetLocal = Tug->Mesh->GetSocketTransform(TugNetSocket, RTS_Component).GetLocation();
	}
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(Floater))
	{
		FVector Hatch;
		FVector Outward;
		Airlock->GetHatchPlane(Hatch, Outward);
		Outward.Z = 0.0f;
		if (Outward.Normalize())
		{
			Tug->Aft = Outward;
		}
		// The curve bows to the floater's side of the door (much the same on every machine)
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Tug->Aft);
		Tug->CurveSide = FVector::DotProduct(Floater->GetActorLocation() - Hatch, Side) >= 0.0f ? 1.0f : -1.0f;
	}
	// Placed on its path at once (a late joiner sees it part way in)
	Tug->UpdatePose();
	return Tug;
}

double ARecoveryTugVisual::GetServerNow() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

bool ARecoveryTugVisual::ComputeScoopPose(FVector& OutLocation, FRotator& OutRotation) const
{
	const ACharacter* Character = Floater.Get();
	if (!Character)
	{
		return false;
	}
	// Facing the ship (it came from aft), the Net socket on the floater
	OutRotation = FRotator(0.0f, (-Aft).Rotation().Yaw, 0.0f);
	OutLocation = Character->GetActorLocation() - OutRotation.RotateVector(NetLocal);
	return true;
}

void ARecoveryTugVisual::SetFloaterHidden(bool bHide)
{
	if (bFloaterHidden == bHide)
	{
		return;
	}
	bFloaterHidden = bHide;
	if (UOutsideStateComponent* Component = Outside.Get())
	{
		Component->SetHiddenByTug(bHide);
	}
}

void ARecoveryTugVisual::EndTug()
{
	using namespace TTMRecoveryTugLocal;

	if (Phase != ETugVisualPhase::Approach)
	{
		return;
	}
	// Shown again: the server's pickup has put them inside (or they were rescued)
	SetFloaterHidden(false);
	const bool bTurnedBack = !bScooped && GetServerNow() < ArriveServerTime - TugSwingSeconds;
	StartLeaving(bTurnedBack ? ETugVisualPhase::TurningBack : ETugVisualPhase::Leaving);
}

void ARecoveryTugVisual::Abandon()
{
	SetFloaterHidden(false);
	Outside = nullptr;
	Floater = nullptr;
	if (Phase == ETugVisualPhase::Approach)
	{
		StartLeaving(ETugVisualPhase::Leaving);
	}
}

void ARecoveryTugVisual::StartLeaving(ETugVisualPhase How)
{
	Phase = How;
	LeaveStartLocation = GetActorLocation();
	LeaveStartRotation = GetActorRotation();
	LeaveStartWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

void ARecoveryTugVisual::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdatePose();
}

void ARecoveryTugVisual::UpdatePose()
{
	using namespace TTMRecoveryTugLocal;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (Phase == ETugVisualPhase::Approach)
	{
		const double Now = GetServerNow();
		if (Now > ArriveServerTime + TugNoPickupGiveUpSeconds)
		{
			// The pickup never showed up here (a lost update): go, and show them again
			SetFloaterHidden(false);
			StartLeaving(ETugVisualPhase::Leaving);
			return;
		}
		FVector Scoop = CaughtScoop;
		FRotator Facing = CaughtFacing;
		FVector Pivot = CaughtPivot;
		if (!bScooped)
		{
			if (!ComputeScoopPose(Scoop, Facing))
			{
				StartLeaving(ETugVisualPhase::Leaving);
				return;
			}
			Pivot = Floater->GetActorLocation();
		}
		// In along a curve from far aft, above and to one side, nose to the ship, banking out of the turn
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Aft) * CurveSide;
		const FVector P0 = Scoop + Aft * TugStartAftCm + FVector::UpVector * TugStartUpCm + Side * TugStartSideCm;
		const FVector P1 = Scoop + Aft * TugCurveAftCm + Side * TugCurveSideCm;
		const double Start = CallServerTime + TugApproachDelaySeconds;
		const double End = ArriveServerTime - TugSwingSeconds;
		const float Alpha = TugSmooth(End > Start ? static_cast<float>((Now - Start) / (End - Start)) : 1.0f);
		const float Inv = 1.0f - Alpha;
		FVector Location = P0 * (Inv * Inv) + P1 * (2.0f * Inv * Alpha) + Scoop * (Alpha * Alpha);
		FRotator Rotation = Facing;
		Rotation.Roll = TugBankDeg * Inv * CurveSide;

		// The swing (the last 0.6 s): the tug sweeps round the floater with the net on them, one way and back
		const float Swing = FMath::Clamp(static_cast<float>((Now - End) / TugSwingSeconds), 0.0f, 1.0f);
		if (Swing > 0.0f)
		{
			const float YawDeg = TugSwingYawDeg * FMath::Sin(2.0f * UE_PI * Swing);
			const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(YawDeg));
			Location = Pivot + Turn.RotateVector(Location - Pivot);
			Rotation = (Turn * Rotation.Quaternion()).Rotator();
		}
		if (!bScooped && Swing >= 0.5f)
		{
			// Caught: the scoop, and they vanish into the net
			bScooped = true;
			CaughtScoop = Scoop;
			CaughtFacing = Facing;
			CaughtPivot = Pivot;
			if (ScoopSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, ScoopSound, Pivot);
			}
			SetFloaterHidden(true);
		}
		SetActorLocationAndRotation(Location, Rotation);
		return;
	}

	const float Since = static_cast<float>(World->GetTimeSeconds() - LeaveStartWorldTime);
	const FRotator Away(0.0f, Aft.Rotation().Yaw, 0.0f);
	if (Phase == ETugVisualPhase::Leaving)
	{
		// Turns round and heads off aft and a little up, accelerating
		const float Turn = TugSmooth(Since / TugLeaveTurnSeconds);
		const FRotator Rotation = FQuat::Slerp(LeaveStartRotation.Quaternion(), Away.Quaternion(), Turn).Rotator();
		const float Distance = 0.5f * TugLeaveAccelCmS2 * Since * Since;
		SetActorLocationAndRotation(LeaveStartLocation + (Aft + FVector::UpVector * 0.2f).GetSafeNormal() * Distance, Rotation);
		if (Since > TugLeaveLifeSeconds)
		{
			Destroy();
		}
		return;
	}

	// Turning back, disappointed: a slow turn, the nose drooping, then a dawdle away
	const float Turn = TugSmooth(Since / TugSulkTurnSeconds);
	FRotator Rotation = FQuat::Slerp(LeaveStartRotation.Quaternion(), Away.Quaternion(), Turn).Rotator();
	Rotation.Pitch -= TugSulkDroopDeg * Turn;
	const float Moving = FMath::Max(0.0f, Since - TugSulkTurnSeconds * 0.5f);
	const float Distance = TugSulkSpeedCmS * Moving + 0.5f * TugSulkAccelCmS2 * Moving * Moving;
	SetActorLocationAndRotation(LeaveStartLocation + Aft * Distance, Rotation);
	if (Since > TugSulkLifeSeconds)
	{
		Destroy();
	}
}

void ARecoveryTugVisual::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetFloaterHidden(false);
	Super::EndPlay(EndPlayReason);
}
