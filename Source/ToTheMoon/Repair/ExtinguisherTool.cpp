// Copyright Epic Games, Inc. All Rights Reserved.

#include "Repair/ExtinguisherTool.h"
#include "Repair/ShipRepairComponent.h"
#include "Repair/RepairSfxSubsystem.h"
#include "Flight/FlightDeckAssets.h"
#include "Physics/GrabbableComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ExtinguisherTool"

namespace TTMExtinguisherLocal
{
	const FName ExtinguisherNozzleSocket(TEXT("Nozzle"));
	const FName ExtinguisherGaugeSocket(TEXT("Gauge"));
	const FName ExtinguisherPressureParam(TEXT("User.Pressure"));

	/** The placeholder can's +Z end (mesh units) and its nozzle pointing along +Z. */
	const FVector ExtinguisherNozzlePlaceholder(0.0f, 0.0f, 50.0f);

	/** The gauge: -135 (empty) to +135 (full) about the Gauge socket's +Z. */
	const float ExtinguisherNeedleMinYawDeg = -135.0f;
	const float ExtinguisherNeedleSpanDeg = 270.0f;

	/** The jet weakens over the last 2 s (pressure 1 to 0.4); empty: 0.15 for 0.4 s, then off. */
	const float ExtinguisherLowChargeSeconds = 2.0f;
	const float ExtinguisherLowPressure = 0.4f;
	const float ExtinguisherEmptyPressure = 0.15f;
	const double ExtinguisherEmptyDroopSeconds = 0.4;
}

AExtinguisherTool::AExtinguisherTool()
{
	ToolKind = ERepairToolKind::Extinguisher;
	MassKg = 6.0f;
	// Placeholder: a 50 cm can, the nozzle (+Z) along the view
	HeldAimAxis = FVector(0.0f, 0.0f, 1.0f);
	HeldAimUp = FVector(1.0f, 0.0f, 0.0f);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CanShape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	SetPlaceholderMesh(CanShape.Get(), FVector(0.16f, 0.16f, 0.5f));
	// F5 art: carry-handle grip pivot, +X = the jet (Nozzle and Gauge sockets)
	ArtMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_Extinguisher")));
	NeedleMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_Extinguisher_Needle")));
	FoamJetSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/FX/NS_FoamJet.NS_FoamJet")));
	Needle = MakeToolPart(TEXT("Needle"));
}

void AExtinguisherTool::OnToolArtApplied()
{
	PlaceToolPart(Needle, NeedleMesh, TTMExtinguisherLocal::ExtinguisherGaugeSocket);
	OnChargeChanged();
}

void AExtinguisherTool::OnChargeChanged()
{
	using namespace TTMExtinguisherLocal;
	if (Needle && Needle->IsVisible())
	{
		const float Full = MaxCharge > 0.0f ? FMath::Clamp(Charge / MaxCharge, 0.0f, 1.0f) : 1.0f;
		Needle->SetRelativeRotation(FRotator(0.0f, ExtinguisherNeedleMinYawDeg + ExtinguisherNeedleSpanDeg * Full, 0.0f));
	}
}

FTransform AExtinguisherTool::GetNozzleWorldTransform() const
{
	using namespace TTMExtinguisherLocal;
	if (!CrateMesh)
	{
		return GetActorTransform();
	}
	if (CrateMesh->DoesSocketExist(ExtinguisherNozzleSocket))
	{
		return CrateMesh->GetSocketTransform(ExtinguisherNozzleSocket, RTS_World);
	}
	// The placeholder: the can's top, +X turned to its +Z
	return FTransform(FRotator(90.0f, 0.0f, 0.0f), ExtinguisherNozzlePlaceholder) * CrateMesh->GetComponentTransform();
}

void AExtinguisherTool::UpdateSprayLook()
{
	using namespace TTMExtinguisherLocal;
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || !CrateMesh)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const bool bEmpty = Charge <= 0.0f;
	if (bSpraying && !bEmpty)
	{
		EmptyDroopUntil = Now + ExtinguisherEmptyDroopSeconds;	// the droop after the last of it
	}
	const bool bJet = !IsHidden() && ((bSpraying && !bEmpty) || (bEmpty && Now < EmptyDroopUntil));
	const float Pressure = bEmpty ? ExtinguisherEmptyPressure
		: Charge >= ExtinguisherLowChargeSeconds ? 1.0f : FMath::Lerp(ExtinguisherLowPressure, 1.0f, Charge / ExtinguisherLowChargeSeconds);

	// The spray loop (the can's own hiss) while foam comes out
	const bool bHasNozzle = CrateMesh->DoesSocketExist(ExtinguisherNozzleSocket);
	URepairSfxSubsystem::SetLoop(SprayLoop, CrateMesh, ExtinguisherNozzleSocket, ExtinguisherNozzlePlaceholder, TEXT("ExtinguisherSpray"), bJet && !bEmpty, Pressure);

	if (!bJet)
	{
		if (FoamJetFx && FoamJetFx->IsActive())
		{
			FoamJetFx->Deactivate();
		}
		return;
	}
	if (!FoamJetFx)
	{
		UNiagaraSystem* System = FoamJetSystem.Get();
		const FString PackageName = FoamJetSystem.ToSoftObjectPath().GetLongPackageName();
		if (!System && !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
		{
			System = FoamJetSystem.LoadSynchronous();
		}
		if (!System)
		{
			return;	// not built yet: no jet, nothing else changes
		}
		FoamJetFx = UNiagaraFunctionLibrary::SpawnSystemAttached(System, CrateMesh, bHasNozzle ? ExtinguisherNozzleSocket : NAME_None,
			bHasNozzle ? FVector::ZeroVector : ExtinguisherNozzlePlaceholder, bHasNozzle ? FRotator::ZeroRotator : FRotator(90.0f, 0.0f, 0.0f),
			FVector::OneVector, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false, ENCPoolMethod::None, /*bAutoActivate*/ true, /*bPreCullCheck*/ false);
		if (FoamJetFx)
		{
			FoamJetFx->SetUsingAbsoluteScale(true);
			FoamJetFx->SetWorldScale3D(FVector::OneVector);
		}
	}
	if (FoamJetFx)
	{
		FoamJetFx->SetVariableFloat(ExtinguisherPressureParam, Pressure);
		if (!FoamJetFx->IsActive())
		{
			FoamJetFx->Activate(true);
		}
	}
}

void AExtinguisherTool::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SprayLoop)
	{
		SprayLoop->Stop();
	}
	if (FoamJetFx)
	{
		FoamJetFx->Deactivate();
	}
	Super::EndPlay(EndPlayReason);
}

void AExtinguisherTool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AExtinguisherTool, bSpraying);
}

void AExtinguisherTool::Refill()
{
	if (HasAuthority())
	{
		const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		MaxCharge = Repair ? Repair->GetTuning().ExtinguisherChargeSeconds : 12.0f;
		Charge = MaxCharge;
		OnChargeChanged();
	}
}

FText AExtinguisherTool::GetUsePrompt() const
{
	return LOCTEXT("PromptSpray", "Spray");
}

bool AExtinguisherTool::CanUse(const APlayerController* User) const
{
	return User && GetHolderPawn() == User->GetPawn() && !IsUsedUp() && !IsLost();
}

bool AExtinguisherTool::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	if (Charge <= 0.0f)
	{
		OutWarning = LOCTEXT("WarnEmpty", "empty");
		return true;
	}
	return false;
}

bool AExtinguisherTool::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!CanUse(User))
	{
		OutRefusal = LOCTEXT("RefuseNotHeld", "[Ship] Pick the extinguisher up first.");
		return false;
	}
	if (Charge <= 0.0f)
	{
		// F5.8: empty: "pfft" and a sad puff
		OutRefusal = LOCTEXT("RefuseEmpty", "[Ship] Pfft. The extinguisher is empty (a full one is on the other bracket).");
		if (UShipRepairComponent* Repair = HasAuthority() ? UShipRepairComponent::Get(this) : nullptr)
		{
			Repair->ServerPlaySfx(TEXT("ExtinguisherEmpty"), GetNozzleWorldTransform().GetLocation());
		}
		return false;
	}
	return true;
}

bool AExtinguisherTool::CanContinueUse(const APlayerController* User) const
{
	return CanUse(User) && Charge > 0.0f;
}

void AExtinguisherTool::OnUseStarted(APlayerController* User)
{
	SprayerPC = User;
	bSpraying = true;
	bToldEmpty = false;
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s sprays %s (%.1f s left)."), *GetNameSafe(User ? User->GetPlayerState<APlayerState>() : nullptr), *GetName(), Charge);
	ForceNetUpdate();
}

void AExtinguisherTool::OnUseStopped(APlayerController* User, bool bCompleted)
{
	if (SprayerPC.Get() == User)
	{
		SprayerPC.Reset();
		bSpraying = false;
		ForceNetUpdate();
	}
}

APlayerController* AExtinguisherTool::GetSprayer() const
{
	if (SprayerPC.IsValid())
	{
		return SprayerPC.Get();
	}
	const APawn* Holder = bSpraying ? GetHolderPawn() : nullptr;
	return Holder ? Cast<APlayerController>(Holder->GetController()) : nullptr;
}

bool AExtinguisherTool::GetJet(FVector& OutOrigin, FVector& OutDirection) const
{
	const APawn* Holder = GetHolderPawn();
	if (!Holder)
	{
		return false;
	}
	OutOrigin = UsesArtMesh() ? GetNozzleWorldTransform().GetLocation() : GetActorLocation();
	OutDirection = Holder->GetBaseAimRotation().Vector();
	return true;
}

void AExtinguisherTool::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateSprayLook();
	if (!HasAuthority() || !bSpraying)
	{
		return;
	}
	// The can runs down while sprayed; empty ends the hold (CanContinueUse) with a "pfft"
	SpendCharge(DeltaSeconds);
	if (Charge <= 0.0f && !bToldEmpty)
	{
		bToldEmpty = true;
		if (APlayerController* User = SprayerPC.Get())
		{
			User->ClientMessage(TEXT("[Ship] Pfft. The extinguisher is empty."));
		}
		if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
		{
			Repair->ServerPlaySfx(TEXT("ExtinguisherEmpty"), GetNozzleWorldTransform().GetLocation());
		}
		UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s is empty."), *GetName());
	}
}

#undef LOCTEXT_NAMESPACE
