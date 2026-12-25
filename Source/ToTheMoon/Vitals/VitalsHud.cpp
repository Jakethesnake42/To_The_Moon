// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/VitalsHud.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/AirCanister.h"
#include "ToTheMoonPlayerController.h"
#include "Physics/CrewBodyBridge.h"
#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Camera/CameraTypes.h"
#include "CanvasItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

namespace TTMVitalsHudLocal
{
	/** Others see the label on a limp crewmate this close (cm, capsule to capsule across the floor, like the lift). */
	constexpr float VitalsHudLabelReachCm = 300.0f;

	/** The label's aim cone looks this far from the eye (the flat reach above is the real limit). */
	constexpr float VitalsHudLabelAimReachCm = 500.0f;

	/** The aim cone: the body point within this of the view ray (cm) on top of the capsule radius (a lying body is long). */
	constexpr float VitalsHudAimSlackCm = 35.0f;

	/** The dark screen: 90 % black, faded in over 1 s (and out over 1 s on a wake). */
	constexpr float VitalsHudDarkAlpha = 0.9f;
	constexpr float VitalsHudFadeSeconds = 1.0f;

	/** The deceased cam's sweep radius (cm). */
	constexpr float VitalsHudCamProbeCm = 12.0f;

	const FName VitalsHudPelvisBone(TEXT("pelvis"));

	const FLinearColor VitalsHudRed(0.86f, 0.22f, 0.16f, 1.0f);
	const FLinearColor VitalsHudCream(0.98f, 0.94f, 0.84f, 1.0f);
	const FLinearColor VitalsHudDim(0.98f, 0.94f, 0.84f, 0.7f);

	struct FVitalsDeceasedCam
	{
		FVector Position = FVector::ZeroVector;
		FVector Back = FVector::ForwardVector;
		bool bValid = false;
	};

	TMap<TWeakObjectPtr<const APlayerController>, FVitalsDeceasedCam>& VitalsHudCams()
	{
		static TMap<TWeakObjectPtr<const APlayerController>, FVitalsDeceasedCam> Cams;
		return Cams;
	}

	double VitalsHudServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	FString VitalsHudClock(float Seconds)
	{
		const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	void VitalsHudCentredText(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text, float Y, const FLinearColor& Color)
	{
		float W = 0.0f;
		float H = 0.0f;
		Canvas->TextSize(Font, Text, W, H, Scale, Scale);
		FCanvasTextItem Item(FVector2D((Canvas->ClipX - W) * 0.5f, Y), FText::FromString(Text), Font, Color);
		Item.Scale = FVector2D(Scale, Scale);
		Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f), FVector2D(1.0f, 1.0f) * FMath::Max(1.0f, Scale * 0.6f));
		Canvas->DrawItem(Item);
	}

	void VitalsHudDarken(UCanvas* Canvas, float Alpha)
	{
		if (Alpha <= 0.001f)
		{
			return;
		}
		FCanvasTileItem Tile(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), FLinearColor(0.0f, 0.0f, 0.0f, Alpha));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}

	FVector VitalsHudUp(const ACharacter* Character)
	{
		const UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
		const FVector Gravity = Move ? Move->GetGravityDirection() : FVector::DownVector;
		return Gravity.IsNearlyZero() ? FVector::UpVector : -Gravity.GetSafeNormal();
	}
}

FVector TTMVitalsView::GetCrewBodyPoint(const ACharacter* Crew)
{
	if (!Crew)
	{
		return FVector::ZeroVector;
	}
	const USkeletalMeshComponent* Mesh = Crew->GetMesh();
	if (Mesh && TTMCrewBody::IsInputLocked(Crew) && Mesh->GetBoneIndex(TTMVitalsHudLocal::VitalsHudPelvisBone) != INDEX_NONE)
	{
		return Mesh->GetBoneLocation(TTMVitalsHudLocal::VitalsHudPelvisBone);
	}
	return Crew->GetActorLocation();
}

float TTMVitalsView::GetCrewFlatGapCm(const ACharacter* A, const ACharacter* B)
{
	using namespace TTMVitalsHudLocal;
	const UCapsuleComponent* CapA = A ? A->GetCapsuleComponent() : nullptr;
	const UCapsuleComponent* CapB = B ? B->GetCapsuleComponent() : nullptr;
	if (!CapA || !CapB)
	{
		return TNumericLimits<float>::Max();
	}
	const FVector Flat = FVector::VectorPlaneProject(CapB->GetComponentLocation() - CapA->GetComponentLocation(), VitalsHudUp(A));
	return Flat.Size() - CapA->GetScaledCapsuleRadius() - CapB->GetScaledCapsuleRadius();
}

bool TTMVitalsView::IsWithinCrewLiftReach(const ACharacter* Carrier, const ACharacter* Body, float SlackCm)
{
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Carrier);
	const float Reach = (Vitals ? Vitals->Tuning.CrewLiftReachCm : 150.0f) + SlackCm;
	return GetCrewFlatGapCm(Carrier, Body) <= Reach;
}

ACharacter* TTMVitalsView::FindAimedCrew(const APawn* Viewer, const FVector& ViewLocation, const FVector& ViewDirection, float ReachCm, bool bDownOnly)
{
	using namespace TTMVitalsHudLocal;
	UWorld* World = Viewer ? Viewer->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	const FVector Dir = ViewDirection.GetSafeNormal();
	ACharacter* Best = nullptr;
	float BestAlong = TNumericLimits<float>::Max();
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* Crew = *It;
		if (!Crew || Crew == Viewer || !IsValid(Crew))
		{
			continue;
		}
		const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Crew);
		if (!Vitals || (bDownOnly && !Vitals->IsDown()) || TTMCrewBody::GetCrewCarrier(Crew) == Viewer)
		{
			continue;
		}
		const FVector Point = GetCrewBodyPoint(Crew);
		const FVector To = Point - ViewLocation;
		const float Along = To | Dir;
		if (Along <= 0.0f || To.SizeSquared() > FMath::Square(ReachCm))
		{
			continue;
		}
		const float Radius = Crew->GetCapsuleComponent() ? Crew->GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
		if ((To - Dir * Along).SizeSquared() > FMath::Square(Radius + VitalsHudAimSlackCm))
		{
			continue;
		}
		if (Along >= BestAlong)
		{
			continue;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMVitalsAimSight), false, Viewer);
		Params.AddIgnoredActor(Crew);
		if (AActor* Carrier = TTMCrewBody::GetCrewCarrier(Crew))
		{
			Params.AddIgnoredActor(Carrier);
		}
		TArray<AActor*> Attached;
		Viewer->GetAttachedActors(Attached);
		Params.AddIgnoredActors(Attached);
		// What the viewer holds (the canister itself, a crate on the physics hold) never blocks the sight line
		if (const UGrabberComponent* Grabber = Viewer->FindComponentByClass<UGrabberComponent>())
		{
			if (const UGrabbableComponent* Held = Grabber->GetHeldGrabbable())
			{
				Params.AddIgnoredActor(Held->GetOwner());
			}
		}
		if (World->LineTraceTestByChannel(ViewLocation, Point, ECC_Visibility, Params))
		{
			continue;
		}
		Best = Crew;
		BestAlong = Along;
	}
	return Best;
}

ACharacter* TTMVitalsView::FindAimedCrewFor(const APlayerController* PC, float ReachCm, bool bDownOnly)
{
	const APawn* Viewer = PC ? PC->GetPawn() : nullptr;
	if (!Viewer)
	{
		return nullptr;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	return FindAimedCrew(Viewer, ViewLocation, ViewRotation.Vector(), ReachCm, bDownOnly);
}

bool TTMVitalsView::IsLookLocked(const APlayerController* PC)
{
	const ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	return Character && (TTMCrewBody::IsInputLocked(Character) || UCrewVitalsComponent::IsDown(Character));
}

bool TTMVitalsView::IsOwnerDeceased(const APlayerController* PC)
{
	const UCrewVitalsComponent* Vitals = PC ? UCrewVitalsComponent::Get(PC->GetPawn()) : nullptr;
	return Vitals && Vitals->GetVitalState() == EVitalState::Dead;
}

bool TTMVitalsView::IsOwnerDown(const APlayerController* PC)
{
	return PC && UCrewVitalsComponent::IsDown(PC->GetPawn());
}

bool TTMVitalsView::ApplyDeceasedCam(const APlayerController* PC, FMinimalViewInfo& InOutPOV, float DeltaSeconds)
{
	using namespace TTMVitalsHudLocal;
	TMap<TWeakObjectPtr<const APlayerController>, FVitalsDeceasedCam>& Cams = VitalsHudCams();
	const ACharacter* Body = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Body);
	UWorld* World = Body ? Body->GetWorld() : nullptr;
	if (!Vitals || !World || Vitals->GetVitalState() != EVitalState::Dead)
	{
		if (PC && Cams.Num() > 0)
		{
			Cams.Remove(PC);
		}
		return false;
	}
	const FCrewVitalsTuning& T = Vitals->Tuning;
	const FVector Up = VitalsHudUp(Body);
	const FVector BodyPoint = GetCrewBodyPoint(Body);
	FVitalsDeceasedCam& Cam = Cams.FindOrAdd(PC);
	if (!Cam.bValid)
	{
		// "Behind" is the way the view faced at death, kept for the rest of it
		const FVector Forward = FVector::VectorPlaneProject(InOutPOV.Rotation.Vector(), Up).GetSafeNormal();
		Cam.Back = Forward.IsNearlyZero() ? FVector::VectorPlaneProject(Body->GetActorForwardVector(), Up).GetSafeNormal() : Forward;
		Cam.Position = InOutPOV.Location;
		Cam.bValid = true;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMVitalsDeceasedCam), false, Body);
	if (AActor* Carrier = TTMCrewBody::GetCrewCarrier(Body))
	{
		Params.AddIgnoredActor(Carrier);
	}
	const FCollisionShape Probe = FCollisionShape::MakeSphere(VitalsHudCamProbeCm);
	auto Clear = [World, &Params, &Probe](const FVector& From, const FVector& To)
	{
		FHitResult Hit;
		return World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Camera, Probe, Params) ? Hit.Location : To;
	};
	const FVector Desired = Clear(BodyPoint, BodyPoint + Up * T.DeceasedCamUpCm - Cam.Back * T.DeceasedCamBackCm);
	const float Alpha = 1.0f - FMath::Exp(-FMath::Max(DeltaSeconds, 0.0f) / FMath::Max(T.DeceasedCamLagSeconds, 0.01f));
	// The lagged spot is swept again from the body, so the soft follow never cuts through a wall
	Cam.Position = Clear(BodyPoint, FMath::Lerp(Cam.Position, Desired, Alpha));
	InOutPOV.Location = Cam.Position;
	const FVector Look = BodyPoint - Cam.Position;
	if (!Look.IsNearlyZero())
	{
		InOutPOV.Rotation = FRotationMatrix::MakeFromXZ(Look, Up).Rotator();
	}
	return true;
}

void TTMVitalsView::DrawDeceasedBanner(UCanvas* Canvas, float TextScale)
{
	using namespace TTMVitalsHudLocal;
	if (!Canvas || !GEngine)
	{
		return;
	}
	VitalsHudCentredText(Canvas, GEngine->GetLargeFont(), TextScale, TEXT("You are deceased. Gibby is sorry for your loss."), Canvas->ClipY * 0.14f,
		VitalsHudCream);
}

void TTMVitalsView::DrawVitalsOverlay(const APlayerController* PC, UCanvas* Canvas, float TextScale)
{
	using namespace TTMVitalsHudLocal;
	const ACharacter* Own = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	const UCrewVitalsComponent* OwnVitals = UCrewVitalsComponent::Get(Own);
	UWorld* World = Own ? Own->GetWorld() : nullptr;
	if (!Canvas || !GEngine || !OwnVitals || !World)
	{
		return;
	}
	const double Now = VitalsHudServerNow(World);
	const FCrewVitalsPublicNet& Net = OwnVitals->GetPublicNet();
	const float Since = static_cast<float>(FMath::Max(0.0, Now - Net.StateStartServerTime));
	if (OwnVitals->GetVitalState() == EVitalState::BlackedOut)
	{
		VitalsHudDarken(Canvas, VitalsHudDarkAlpha * FMath::Clamp(Since / VitalsHudFadeSeconds, 0.0f, 1.0f));
		float Seconds = 0.0f;
		bool bStopped = false;
		OwnVitals->GetBlackoutSecondsLeft(Seconds, bStopped);
		const FString Line = FString::Printf(TEXT("BLACKED OUT  %s%s"), *VitalsHudClock(Seconds), bStopped ? TEXT("  (someone's got you)") : TEXT(""));
		VitalsHudCentredText(Canvas, GEngine->GetLargeFont(), TextScale, Line, Canvas->ClipY * 0.44f, VitalsHudRed);
		if (!bStopped)
		{
			VitalsHudCentredText(Canvas, GEngine->GetMediumFont(), TextScale, TEXT("hang on, help is coming"), Canvas->ClipY * 0.50f, VitalsHudDim);
		}
		return;
	}
	if (OwnVitals->GetWakePhase() == ECrewWakePhase::Waking)
	{
		// The dark lifts over the first second of the wake
		VitalsHudDarken(Canvas, VitalsHudDarkAlpha * (1.0f - FMath::Clamp(Since / VitalsHudFadeSeconds, 0.0f, 1.0f)));
	}
	if (OwnVitals->IsDown())
	{
		return;
	}

	// Holding a canister with nothing to give it to and no other Use in view: a quiet hint where the prompt goes
	if (const AAirCanisterTool* HeldCanister = AAirCanisterTool::GetHeldCanister(Own))
	{
		const AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
		ACharacter* CanCrew = nullptr;
		AActor* CanPassenger = nullptr;
		if ((!TTMPC || !TTMPC->GetUseFocusActor()) && !HeldCanister->FindAimTarget(PC, CanCrew, CanPassenger))
		{
			VitalsHudCentredText(Canvas, GEngine->GetMediumFont(), TextScale * 0.85f,
				HeldCanister->IsEmpty() ? TEXT("Canister empty") : TEXT("Aim at a blacked-out crewmate"), Canvas->ClipY * 0.55f, VitalsHudDim);
		}
	}

	// Others: the label on an aimed limp crewmate within 3 m
	ACharacter* Aimed = FindAimedCrewFor(PC, VitalsHudLabelAimReachCm, true);
	if (Aimed && GetCrewFlatGapCm(Own, Aimed) > VitalsHudLabelReachCm)
	{
		Aimed = nullptr;
	}
	const UCrewVitalsComponent* AimedVitals = UCrewVitalsComponent::Get(Aimed);
	if (!AimedVitals)
	{
		return;
	}
	TArray<FString> Lines;
	Lines.Add(AimedVitals->BuildDownLabel());
	const UGrabberComponent* Grabber = Own->FindComponentByClass<UGrabberComponent>();
	const bool bEmptyHands = (!Grabber || !Grabber->IsHolding()) && !TTMCrewBody::GetCarriedCrew(Own);
	// The name shows from 3 m, the prompt only where RMB would take them (the lift's flat capsule reach)
	const bool bInLiftReach = IsWithinCrewLiftReach(Own, Aimed);
	if (bEmptyHands && bInLiftReach && !TTMEvaPhysicsBridge::IsOutside(Aimed) && !TTMCrewBody::IsBeingCarried(Aimed))
	{
		Lines.Add(TEXT("RMB: carry"));
	}
	float Y = Canvas->ClipY * 0.38f;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		VitalsHudCentredText(Canvas, GEngine->GetMediumFont(), TextScale, Lines[Index], Y, Index == 0 ? VitalsHudRed : VitalsHudCream);
		Y += Canvas->ClipY * 0.035f;
	}
}
