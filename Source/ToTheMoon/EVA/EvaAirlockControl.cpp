// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaAirlockControl.h"
#include "EVA/EvaAirlock.h"
#include "Preflight/HoldDoor.h"
#include "ToTheMoonPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "EvaAirlockControl"

namespace TTMEvaControlLocal
{
	const TCHAR* const EvaControlCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const EvaControlCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const EvaControlSpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");

	/** Lamp refresh period on every machine (s). */
	constexpr float EvaControlLampPeriod = 0.1f;

	/** "[Ship] INNER DOOR OPEN: ..." -> "INNER DOOR OPEN: ..." for the amber prompt warning. */
	FText EvaControlStripTag(const FText& Refusal)
	{
		FString Text = Refusal.ToString();
		Text.RemoveFromStart(TEXT("[Ship] "));
		return FText::FromString(Text);
	}

	/** The panel art's sockets, and where they are without them (panel frame: +X out of the wall, +Z up). */
	const FName EvaControlSocketButton(TEXT("Button"));
	constexpr int32 EvaControlLampCount = 4;
	const FName EvaControlLampSockets[EvaControlLampCount] = { FName(TEXT("Lamp_Sealed")), FName(TEXT("Lamp_Cycling")), FName(TEXT("Lamp_Open")), FName(TEXT("Lamp_Loose")) };
	const float EvaControlLampFallbackZ[EvaControlLampCount] = { 15.0f, 10.0f, 5.0f, 0.0f };

	/** The panel is modelled facing +X with +Z up; the control actor faces +Z with +X down: a pitch of +90. */
	const FRotator EvaControlPanelArtTurn(90.0f, 0.0f, 0.0f);

	/** The CYCLE button sinks this far into its collar while pressed (cm, along the socket's -X). */
	constexpr float EvaControlButtonTravelCm = 1.5f;

	void EvaControlSetLamp(UTextRenderComponent* Lamp, UStaticMeshComponent* LampMesh, const FText& Text, bool bLit, const FColor& LitColor, const FColor& OffColor)
	{
		if (Lamp)
		{
			Lamp->SetText(Text);
			Lamp->SetTextRenderColor(bLit ? LitColor : OffColor);
		}
		if (LampMesh)
		{
			LampMesh->SetVisibility(bLit);
		}
	}
}

AEvaAirlockControl::AEvaAirlockControl()
{
	using namespace TTMEvaControlLocal;

	// Placeholder look (the Blueprint sets the kit meshes): a panel plate and a cap. Controls face +Z, +X is down.
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ControlCube(EvaControlCubePath);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ControlCylinder(EvaControlCylinderPath);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ControlSphere(EvaControlSpherePath);
	BaseMesh->SetStaticMesh(ControlCube.Get());
	BaseMesh->SetRelativeLocation(FVector(-6.0f, 0.0f, 1.0f));
	BaseMesh->SetRelativeScale3D(FVector(0.34f, 0.24f, 0.02f));
	BaseMesh->SetCollisionProfileName(TEXT("NoCollision"));
	MovingMesh->SetStaticMesh(ControlCylinder.Get());
	MovingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));
	MovingMesh->SetRelativeScale3D(FVector(0.1f, 0.1f, 0.03f));
	MovingMesh->SetCollisionProfileName(TEXT("NoCollision"));
	MovingActiveOffset = FVector(0.0f, 0.0f, -1.5f);
	UseZone->SetBoxExtent(FVector(18.0f, 14.0f, 8.0f));
	UseZone->SetRelativeLocation(FVector(-6.0f, 0.0f, 4.0f));

	// Lamps: words above the control (-X), lit in their colour; text faces out of the wall (+Z), up = -X
	auto MakeLamp = [this](const TCHAR* Name, const TCHAR* MeshName, float X)
	{
		UTextRenderComponent* Lamp = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetRelativeLocationAndRotation(FVector(X, 0.0f, 2.5f), FRotator(90.0f, 0.0f, 0.0f));
		Lamp->SetHorizontalAlignment(EHTA_Center);
		Lamp->SetVerticalAlignment(EVRTA_TextCenter);
		Lamp->SetWorldSize(3.2f);
		Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lamp->SetCanEverAffectNavigation(false);
		return Lamp;
	};
	auto MakeLampMesh = [this](const TCHAR* Name, float X)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(ControlSphere.Get());
		Mesh->SetRelativeLocation(FVector(X, -12.0f, 2.5f));
		Mesh->SetRelativeScale3D(FVector(0.025f));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetVisibility(false);
		return Mesh;
	};
	LampA = MakeLamp(TEXT("LampA"), TEXT("LampMeshA"), -14.0f);
	LampB = MakeLamp(TEXT("LampB"), TEXT("LampMeshB"), -19.0f);
	LampC = MakeLamp(TEXT("LampC"), TEXT("LampMeshC"), -24.0f);
	LampD = MakeLamp(TEXT("LampD"), TEXT("LampMeshD"), -29.0f);
	LampMeshA = MakeLampMesh(TEXT("LampMeshA"), -14.0f);
	LampMeshB = MakeLampMesh(TEXT("LampMeshB"), -19.0f);
	LampMeshC = MakeLampMesh(TEXT("LampMeshC"), -24.0f);
	LampMeshD = MakeLampMesh(TEXT("LampMeshD"), -29.0f);
}

void AEvaAirlockControl::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AEvaAirlockControl::ApplyArt()
{
	using namespace TTMEvaControlLocal;

	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		// The door art carries the wheels and the seal lenses: this control is only its Use zone then
		bWheelOnDoorArt = TTMEva::LoadEvaArt(TEXT("SM_Airlock_InnerDoor_Frame")) && TTMEva::LoadEvaArt(TEXT("SM_Airlock_InnerDoor_Leaf"));
		if (bWheelOnDoorArt)
		{
			for (USceneComponent* Part : { static_cast<USceneComponent*>(BaseMesh.Get()), static_cast<USceneComponent*>(MovingMesh.Get()),
				static_cast<USceneComponent*>(LampA.Get()), static_cast<USceneComponent*>(LampB.Get()), static_cast<USceneComponent*>(LampC.Get()),
				static_cast<USceneComponent*>(LampD.Get()), static_cast<USceneComponent*>(LampMeshA.Get()), static_cast<USceneComponent*>(LampMeshB.Get()),
				static_cast<USceneComponent*>(LampMeshC.Get()), static_cast<USceneComponent*>(LampMeshD.Get()) })
			{
				if (Part)
				{
					Part->SetVisibility(false);
				}
			}
		}
		return;
	}

	UStaticMesh* Panel = TTMEva::LoadEvaArt(TEXT("SM_Airlock_CyclePanel"));
	if (!Panel || !BaseMesh || !MovingMesh)
	{
		return;	// not imported yet: the placeholder plate, cap and words stay
	}
	bPanelArt = true;
	if (BaseMesh->GetStaticMesh() != Panel)
	{
		BaseMesh->SetStaticMesh(Panel);
	}
	BaseMesh->SetRelativeTransform(FTransform(EvaControlPanelArtTurn));
	if (UStaticMesh* Button = TTMEva::LoadEvaArt(TEXT("SM_Airlock_CycleButton")))
	{
		MovingMesh->SetStaticMesh(Button);
	}
	MovingMesh->SetRelativeScale3D(FVector::OneVector);
	TTMEva::AttachEvaArt(MovingMesh, BaseMesh, EvaControlSocketButton, FTransform(FVector(3.0f, 0.0f, -5.5f)));
	MovingActiveOffset = FVector(-EvaControlButtonTravelCm, 0.0f, 0.0f);
	MovingActiveRotation = FRotator::ZeroRotator;

	LensOffMeshes.Reset();
	LensOnMeshes.Reset();
	const TCHAR* const LensNames[EvaControlLampCount] = { TEXT("SM_Airlock_Lens_Green"), TEXT("SM_Airlock_Lens_Orange"), TEXT("SM_Airlock_Lens_Red"), TEXT("SM_Airlock_Lens_Orange") };
	UStaticMeshComponent* const LensParts[EvaControlLampCount] = { LampMeshA.Get(), LampMeshB.Get(), LampMeshC.Get(), LampMeshD.Get() };
	for (int32 Index = 0; Index < EvaControlLampCount; ++Index)
	{
		LensOffMeshes.Add(TTMEva::LoadEvaArt(*FString::Printf(TEXT("%s_Off"), LensNames[Index])));
		LensOnMeshes.Add(TTMEva::LoadEvaArt(*FString::Printf(TEXT("%s_On"), LensNames[Index])));
		if (UStaticMeshComponent* Lens = LensParts[Index])
		{
			Lens->SetStaticMesh(LensOffMeshes[Index]);
			Lens->SetRelativeScale3D(FVector::OneVector);
			TTMEva::AttachEvaArt(Lens, BaseMesh, EvaControlLampSockets[Index], FTransform(FVector(3.1f, 6.0f, EvaControlLampFallbackZ[Index])));
			Lens->SetVisibility(true);
		}
	}
	// The legends are printed on the panel
	for (UTextRenderComponent* Lamp : { LampA.Get(), LampB.Get(), LampC.Get(), LampD.Get() })
	{
		if (Lamp)
		{
			Lamp->SetVisibility(false);
		}
	}
	// The Use box over the 24 x 36 panel (actor frame: +X down the wall, +Z out of it)
	if (UseZone)
	{
		UseZone->SetBoxExtent(FVector(19.0f, 13.0f, 6.0f));
		UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));
	}
}

void AEvaAirlockControl::OnPressedChanged()
{
	Super::OnPressedChanged();
	// The door art's wheels spin on every machine while someone holds a wheel (PressedCount replicates)
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		if (AEvaAirlock* Lock = GetAirlock())
		{
			Lock->SetWheelTurning(this, IsPressed());
		}
	}
}

AEvaAirlock* AEvaAirlockControl::GetAirlock() const
{
	return Airlock ? Airlock.Get() : AEvaAirlock::Get(this);
}

void AEvaAirlockControl::BeginPlay()
{
	// The art before the base records the button's rest pose
	ApplyArt();
	if (ControlRole == EEvaAirlockControlRole::InnerWheel && !bWheelOnDoorArt)
	{
		// The wheel shows the seal: a quarter turn while sealed, no press offset
		MovingActiveOffset = FVector::ZeroVector;
		if (MovingActiveRotation.IsNearlyZero())
		{
			MovingActiveRotation = FRotator(0.0f, 90.0f, 0.0f);
		}
		if (MovingMesh)
		{
			MovingMesh->SetRelativeScale3D(FVector(0.4f, 0.4f, 0.04f));
		}
		// Two seal lamps: SAFE (green) and VACUUM (red)
		if (LampC) { LampC->SetVisibility(false); }
		if (LampD) { LampD->SetVisibility(false); }
	}
	else if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		MovingActiveOffset = FVector::ZeroVector;
	}
	if (!PressSound)
	{
		PressSound = TTMEva::LoadEvaSfx(TEXT("SFX_ButtonPress"));
	}

	Super::BeginPlay();

	if (!GetAirlock())
	{
		UE_LOG(LogEVA, Warning, TEXT("[EVA] %s: no AEvaAirlock in the level (set Airlock on the instance)."), *GetName());
	}
	RefreshLamps();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(LampTimerHandle, this, &AEvaAirlockControl::RefreshLamps, TTMEvaControlLocal::EvaControlLampPeriod, true);
	}
}

void AEvaAirlockControl::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		if (AEvaAirlock* Lock = GetAirlock())
		{
			Lock->SetWheelTurning(this, false);
		}
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LampTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool AEvaAirlockControl::IsMovingPartActive() const
{
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		const AEvaAirlock* Lock = GetAirlock();
		return Lock && Lock->IsInnerSealed();
	}
	return Super::IsMovingPartActive();
}

void AEvaAirlockControl::RefreshLamps()
{
	using namespace TTMEvaControlLocal;

	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		EvaControlSetLamp(LampA, LampMeshA, LOCTEXT("LampNoAirlock", "NO AIRLOCK"), false, LampOffColor, LampOffColor);
		return;
	}
	const FEvaAirlockNetState& State = Lock->GetNetState();
	const bool bPressurised = State.Cycle == EEvaAirlockCycle::Pressurised;

	if (bWheelOnDoorArt)
	{
		return;	// the door's own seal lenses show it
	}
	if (bPanelArt)
	{
		// The panel's lenses: the _On mesh swapped in for the lit one (SEALED / CYCLING / OPEN, steady)
		const bool bLit[EvaControlLampCount] = { bPressurised && State.bInnerSealed, Lock->IsCycling(), Lock->IsHatchOpen(), Lock->GetLooseCargoCount() > 0 };
		UStaticMeshComponent* const LensParts[EvaControlLampCount] = { LampMeshA.Get(), LampMeshB.Get(), LampMeshC.Get(), LampMeshD.Get() };
		for (int32 Index = 0; Index < EvaControlLampCount; ++Index)
		{
			UStaticMesh* Off = LensOffMeshes.IsValidIndex(Index) ? LensOffMeshes[Index].Get() : nullptr;
			UStaticMesh* On = LensOnMeshes.IsValidIndex(Index) ? LensOnMeshes[Index].Get() : nullptr;
			UStaticMesh* Want = bLit[Index] && On ? On : Off;
			if (LensParts[Index] && LensParts[Index]->GetStaticMesh() != Want)
			{
				LensParts[Index]->SetStaticMesh(Want);
			}
		}
		return;
	}

	// Steady lamps only (ArtStyle "EVA (F6)": only red blinks, and these never do; Docs/Art/EVA_Brief.md sections 2, 4)
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		// SAFE (green): the room is at pressure, the inner door may open. VACUUM (red): cycling or the hatch is open.
		EvaControlSetLamp(LampA, LampMeshA, LOCTEXT("LampWheelSafe", "SAFE"), bPressurised, LampGreenColor, LampOffColor);
		EvaControlSetLamp(LampB, LampMeshB, LOCTEXT("LampWheelVacuum", "VACUUM"), !bPressurised, LampRedColor, LampOffColor);
	}
	else
	{
		// Inner door open: all off. Sealed at pressure: SEALED. Cycling out or in: CYCLING. Hatch open: OPEN.
		EvaControlSetLamp(LampA, LampMeshA, LOCTEXT("LampSealed", "SEALED"), bPressurised && State.bInnerSealed, LampGreenColor, LampOffColor);
		EvaControlSetLamp(LampB, LampMeshB, LOCTEXT("LampCycling", "CYCLING"), Lock->IsCycling(), LampAmberColor, LampOffColor);
		EvaControlSetLamp(LampC, LampMeshC, LOCTEXT("LampOpen", "OPEN"), Lock->IsHatchOpen(), LampRedColor, LampOffColor);
		EvaControlSetLamp(LampD, LampMeshD, LOCTEXT("LampLoose", "LOOSE CARGO"), Lock->GetLooseCargoCount() > 0, LampAmberColor, LampOffColor);
	}
	// The wheel's quarter turn follows the seal on every machine
	RefreshMovingPart();
}

// ---------------------------------------------------------------------------------------------------------------------
// IUseInteractable

FText AEvaAirlockControl::GetUsePrompt() const
{
	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		return LOCTEXT("PromptNoAirlock", "Airlock control (not connected)");
	}
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		return Lock->IsInnerSealed() ? LOCTEXT("PromptUnseal", "Unseal and open the inner door") : LOCTEXT("PromptSeal", "Seal the inner door");
	}
	switch (Lock->GetNetState().Cycle)
	{
	case EEvaAirlockCycle::Pressurised:
		// Stage 11: the rear door blown or popped open: CYCLE shuts it
		if (Lock->GetOuterDoor() && !Lock->GetOuterDoor()->IsFullyClosed())
		{
			return Lock->IsInnerSealed() ? LOCTEXT("PromptCycleBlownSealed", "CYCLE: shut the open rear door and fill the hold")
				: LOCTEXT("PromptCycleBlown", "CYCLE: shut the open rear door");
		}
		return Lock->GetOuterDoor() ? LOCTEXT("PromptCycleOutHold", "CYCLE: vent the hold and open the rear door")
			: LOCTEXT("PromptCycleOut", "CYCLE: open the outer hatch");
	case EEvaAirlockCycle::HatchOpen:
		return Lock->GetOuterDoor() ? LOCTEXT("PromptCycleInHold", "CYCLE: shut the rear door and fill the hold")
			: LOCTEXT("PromptCycleIn", "CYCLE: shut the hatch and fill the airlock");
	default:
		return LOCTEXT("PromptCycling", "Airlock cycling");
	}
}

float AEvaAirlockControl::GetUseHoldSeconds() const
{
	if (ControlRole != EEvaAirlockControlRole::InnerWheel)
	{
		return 0.0f;
	}
	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		return 0.0f;
	}
	// Stage 11: sealing against the draft of an open rear door in flight takes longer (InnerSealAgainstDraftSeconds)
	return Lock->IsInnerSealed() ? Lock->GetTuning().InnerUnsealSeconds : Lock->GetInnerSealSecondsNow();
}

float AEvaAirlockControl::GetUseHoldSecondsFor(const APlayerController* User) const
{
	// While a player holds the wheel, its job (and so its time) is locked (Docs/Gotchas.md)
	if (const float* Seconds = LockedWheelSeconds.Find(User))
	{
		return *Seconds;
	}
	if (const bool* bSeal = LockedWheelSeal.Find(User))
	{
		const AEvaAirlock* Lock = GetAirlock();
		return Lock ? (*bSeal ? Lock->GetInnerSealSecondsNow() : Lock->GetTuning().InnerUnsealSeconds) : 0.0f;
	}
	return GetUseHoldSeconds();
}

bool AEvaAirlockControl::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		return false;
	}
	FText Refusal;
	const bool bRefused = ControlRole == EEvaAirlockControlRole::InnerWheel ? Lock->GetWheelRefusal(Refusal) : Lock->GetCycleRefusal(Refusal);
	if (!bRefused)
	{
		// Ship layout L2: loose things in the hold never refuse the cycle out, but the prompt says so first
		const int32 Loose = Lock->GetLooseCargoCount();
		if (ControlRole == EEvaAirlockControlRole::CyclePanel && Loose > 0 && Lock->GetNetState().Cycle == EEvaAirlockCycle::Pressurised)
		{
			OutWarning = FText::Format(LOCTEXT("WarnLoose", "LOOSE CARGO: {0} loose in there. Strap it or wave goodbye"), FText::AsNumber(Loose));
			return true;
		}
		return false;
	}
	// While cycling the prompt says so already (with the step's %)
	OutWarning = Lock->IsCycling() && ControlRole == EEvaAirlockControlRole::CyclePanel ? FText::GetEmpty() : TTMEvaControlLocal::EvaControlStripTag(Refusal);
	return true;
}

float AEvaAirlockControl::GetUseProgressFor(const APlayerController* User) const
{
	const AEvaAirlock* Lock = GetAirlock();
	return Lock && Lock->IsCycling() && ControlRole == EEvaAirlockControlRole::CyclePanel ? Lock->GetStepProgress01() : -1.0f;
}

bool AEvaAirlockControl::CanUse(const APlayerController* User) const
{
	return GetAirlock() != nullptr;
}

bool AEvaAirlockControl::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		OutRefusal = LOCTEXT("RefuseNoAirlock", "[Ship] This control is not connected to an airlock.");
		return false;
	}
	// The wheel is checked up front so nobody holds 2 s for nothing (and again at the end). The CYCLE button is an
	// instant press: its rules run at completion, with the buzz.
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		return !Lock->GetWheelRefusal(OutRefusal);
	}
	return true;
}

void AEvaAirlockControl::OnUseStarted(APlayerController* User)
{
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		// A controller that left mid-hold leaves a stale key behind: drop those
		for (auto It = LockedWheelSeal.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		for (auto It = LockedWheelSeconds.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		const AEvaAirlock* Lock = GetAirlock();
		LockedWheelSeal.Add(User, Lock ? !Lock->IsInnerSealed() : true);
		LockedWheelSeconds.Add(User, GetUseHoldSeconds());
	}
	Super::OnUseStarted(User);
	if (PressSound && GetNetMode() != NM_DedicatedServer && ControlRole == EEvaAirlockControlRole::CyclePanel)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PressSound, GetActorLocation());
	}
}

void AEvaAirlockControl::OnUseStopped(APlayerController* User, bool bCompleted)
{
	// OnUseStopped(true) comes before OnUseCompleted: keep the lock until then (Docs/Gotchas.md)
	if (!bCompleted)
	{
		LockedWheelSeal.Remove(User);
		LockedWheelSeconds.Remove(User);
	}
	Super::OnUseStopped(User, bCompleted);
}

void AEvaAirlockControl::OnUseCompleted(APlayerController* User)
{
	AEvaAirlock* Lock = GetAirlock();
	LockedWheelSeconds.Remove(User);
	if (!Lock)
	{
		LockedWheelSeal.Remove(User);
		return;
	}
	FText Refusal;
	bool bDone = false;
	if (ControlRole == EEvaAirlockControlRole::InnerWheel)
	{
		const bool* bLockedSeal = LockedWheelSeal.Find(User);
		const bool bWantSeal = bLockedSeal ? *bLockedSeal : !Lock->IsInnerSealed();
		LockedWheelSeal.Remove(User);
		if (bWantSeal == Lock->IsInnerSealed())
		{
			// Someone else turned it first: it is already how this player wanted it
			RefreshMovingPart();
			return;
		}
		bDone = Lock->ServerToggleInnerSeal(User, Refusal);
	}
	else
	{
		bDone = Lock->ServerPressCycle(User, Refusal);
	}
	if (!bDone)
	{
		TellUser(User, Refusal);
		Lock->ServerBuzz(GetActorLocation());
	}
	RefreshMovingPart();
}

void AEvaAirlockControl::ServerTearFromHands(const FText& Message)
{
	if (!HasAuthority() || ControlRole != EEvaAirlockControlRole::InnerWheel)
	{
		return;
	}
	TArray<APlayerController*> Holders;
	for (const TPair<TWeakObjectPtr<const APlayerController>, bool>& Pair : LockedWheelSeal)
	{
		if (const APlayerController* Holder = Pair.Key.Get())
		{
			Holders.Add(const_cast<APlayerController*>(Holder));
		}
	}
	if (Holders.Num() == 0)
	{
		return;
	}
	for (APlayerController* Holder : Holders)
	{
		TellUser(Holder, Message);
	}
	// Ends every hold on this wheel unfinished (OnUseStopped(false) drops the locks)
	AToTheMoonPlayerController::ServerEndAllUsesOn(this, TEXT("the blowout tore the wheel out of their hands"));
	LockedWheelSeal.Reset();
	LockedWheelSeconds.Reset();
	RefreshMovingPart();
	UE_LOG(LogEVA, Log, TEXT("[EVA] The burst tore the inner wheel out of %d pair(s) of hands."), Holders.Num());
}

#undef LOCTEXT_NAMESPACE
