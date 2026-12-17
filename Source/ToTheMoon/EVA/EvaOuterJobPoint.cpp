// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaOuterJobPoint.h"
#include "EVA/EvaJobComponent.h"
#include "EVA/EvaTypes.h"
#include "Damage/ShipDamageZoneActor.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "EvaOuterJobPoint"

namespace TTMEvaJobPointLocal
{
	/** A kit Niagara system (/Game/Art/FirstPlayable/FX/<Name>) if it is built, else null without a warning. */
	UNiagaraSystem* EvaJobFx(const TCHAR* Name)
	{
		const FString PackageName = FString::Printf(TEXT("/Game/Art/FirstPlayable/FX/%s"), Name);
		if (!FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("%s.%s"), *PackageName, Name));
	}

	/** The F6b sound (Art/Audio/README.md) or the nearest F5 sound until it is imported. */
	struct FEvaJobSound { const TCHAR* Name; const TCHAR* Fallback; };

	FEvaJobSound EvaJobSoundFor(EEvaJobStepKind Kind, EShipZoneFixedBy FixedBy)
	{
		static int32 ClangVariant = 0;
		switch (Kind)
		{
		case EEvaJobStepKind::Hit:
		{
			ClangVariant = (ClangVariant + 1) % 3;
			static const TCHAR* Clangs[3] = { TEXT("SFX_MalletClang_01"), TEXT("SFX_MalletClang_02"), TEXT("SFX_MalletClang_03") };
			return { Clangs[ClangVariant], TEXT("SFX_PlatePopClang") };
		}
		case EEvaJobStepKind::Rivet:			return { TEXT("SFX_RivetGun"), TEXT("SFX_WrenchRatchet") };
		case EEvaJobStepKind::Stroke:			return { TEXT("SFX_Scrape"), TEXT("SFX_JunkSplat") };
		case EEvaJobStepKind::JunkCleared:		return { TEXT("SFX_JunkPeel"), TEXT("SFX_JunkSplat") };
		case EEvaJobStepKind::Bolt:				return { TEXT("SFX_BoltClunk"), nullptr };
		case EEvaJobStepKind::PryDone:			return { TEXT("SFX_PodClunk"), TEXT("SFX_ClampClunk") };
		case EEvaJobStepKind::PlateSeated:		return { TEXT("SFX_PlateSnap"), TEXT("SFX_PlateClunk") };
		case EEvaJobStepKind::PlateClamped:		return { TEXT("SFX_MagClamps"), TEXT("SFX_ClampClunk") };
		case EEvaJobStepKind::PlateBlownOff:	return { TEXT("SFX_PlateBlownOff"), TEXT("SFX_PlatePopClang") };
		case EEvaJobStepKind::DishSeated:		return { TEXT("SFX_DishClunk"), TEXT("SFX_BoltClunk") };
		case EEvaJobStepKind::Fixed:
			return FixedBy == EShipZoneFixedBy::Riveted ? FEvaJobSound{ TEXT("SFX_RivetDone"), TEXT("SFX_PlateClunk") }
				: FEvaJobSound{ TEXT("SFX_BoltClunk"), nullptr };
		default:								return { nullptr, nullptr };
		}
	}

	const TCHAR* EvaJobFxFor(EEvaJobStepKind Kind, EShipZoneFixedBy FixedBy)
	{
		switch (Kind)
		{
		case EEvaJobStepKind::Hit:				return TEXT("NS_MalletClang");
		case EEvaJobStepKind::Rivet:			return TEXT("NS_RivetSparks");
		case EEvaJobStepKind::JunkCleared:		return TEXT("NS_JunkPeel");
		case EEvaJobStepKind::PlateBlownOff:	return TEXT("NS_LeakOut");
		case EEvaJobStepKind::Fixed:			return FixedBy == EShipZoneFixedBy::Riveted ? TEXT("NS_RivetDone") : nullptr;
		default:								return nullptr;
		}
	}
}

AEvaOuterJobPoint::AEvaOuterJobPoint()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(2.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	UseBox = CreateDefaultSubobject<UBoxComponent>(TEXT("UseBox"));
	UseBox->SetupAttachment(Root);
	UseBox->SetBoxExtent(UseExtent);
	UseBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UseBox->SetCollisionObjectType(ECC_WorldDynamic);
	UseBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseBox->SetGenerateOverlapEvents(false);
	UseBox->SetCanEverAffectNavigation(false);
	UseBox->SetHiddenInGame(true);
}

void AEvaOuterJobPoint::InitJobPoint(EShipDamageZone InZone, AShipDamageZoneActor* InZoneActor, const FVector& InUseExtent)
{
	Zone = InZone;
	ZoneActor = InZoneActor;
	UseExtent = InUseExtent.ComponentMax(FVector(5.0f));
	OnRep_UseExtent();
}

void AEvaOuterJobPoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvaOuterJobPoint, Zone);
	DOREPLIFETIME(AEvaOuterJobPoint, ZoneActor);
	DOREPLIFETIME(AEvaOuterJobPoint, UseExtent);
}

void AEvaOuterJobPoint::BeginPlay()
{
	Super::BeginPlay();
	OnRep_UseExtent();
}

void AEvaOuterJobPoint::OnRep_UseExtent()
{
	if (UseBox)
	{
		// The box sits just out from the surface (+X out of the hull), so a trace along the hull still finds it
		UseBox->SetBoxExtent(UseExtent);
		UseBox->SetRelativeLocation(FVector(UseExtent.X * 0.5f, 0.0f, 0.0f));
	}
}

void AEvaOuterJobPoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Every machine: the Use box is on while the step is a Use on the surface (never while it is a grab)
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	const EEvaJobStep Step = Jobs ? Jobs->GetStep(Zone) : EEvaJobStep::None;
	bool bOn = Step == EEvaJobStep::Hit || Step == EEvaJobStep::Scrape || Step == EEvaJobStep::Pry || Step == EEvaJobStep::Bolt;
	// The antenna's bolts: Use on the dish (its registered prop) reaches this point, and the box would sit over the seated
	// dish and catch the grab that pulls an unbolted dish back out
	if (bOn && Step == EEvaJobStep::Bolt && Jobs->HasJobProp(Zone))
	{
		bOn = false;
	}
	if (bOn != bUseBoxOn && UseBox)
	{
		bUseBoxOn = bOn;
		UseBox->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void AEvaOuterJobPoint::SuppressUseBoxesForGrab(const UObject* WorldContextObject, bool bSuppressed)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TActorIterator<AEvaOuterJobPoint> It(World); It; ++It)
	{
		if (It->UseBox && It->bUseBoxOn)
		{
			It->UseBox->SetCollisionEnabled(bSuppressed ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
		}
	}
}

void AEvaOuterJobPoint::PlayStepEffects(EEvaJobStepKind Kind, EShipZoneFixedBy FixedBy, const FVector& At) const
{
	using namespace TTMEvaJobPointLocal;

	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FVector Where = At.IsZero() ? GetActorLocation() : At;
	const FEvaJobSound Sound = EvaJobSoundFor(Kind, FixedBy);
	if (Sound.Name)
	{
		if (USoundBase* Loaded = TTMEva::LoadEvaSfx(Sound.Name, Sound.Fallback))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Loaded, Where);
		}
	}
	if (const TCHAR* FxName = EvaJobFxFor(Kind, FixedBy))
	{
		if (UNiagaraSystem* System = EvaJobFx(FxName))
		{
			// The effects fly out of the surface: the job point's +X
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(const_cast<AEvaOuterJobPoint*>(this), System, Where,
				GetActorForwardVector().Rotation(), FVector::OneVector, true, true, ENCPoolMethod::None, false);
		}
	}
}

// ---- IUseInteractable: all through the job component ----

FText AEvaOuterJobPoint::GetUsePrompt() const
{
	return LOCTEXT("JobPrompt", "Outside job");
}

FText AEvaOuterJobPoint::GetUsePromptFor(const APlayerController* User) const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs ? Jobs->GetUsePromptFor(Zone, User) : GetUsePrompt();
}

float AEvaOuterJobPoint::GetUseHoldSecondsFor(const APlayerController* User) const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs ? Jobs->GetUseHoldSecondsFor(Zone, User) : 0.0f;
}

bool AEvaOuterJobPoint::IsContinuousHold() const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs && Jobs->IsContinuousHoldFor(Zone);
}

bool AEvaOuterJobPoint::CanUse(const APlayerController* User) const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs && Jobs->CanUseFor(Zone, User);
}

bool AEvaOuterJobPoint::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs && Jobs->GetUseWarningFor(Zone, User, OutWarning);
}

float AEvaOuterJobPoint::GetUseProgressFor(const APlayerController* User) const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs ? Jobs->GetUseProgressFor(Zone, User) : -1.0f;
}

bool AEvaOuterJobPoint::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs && Jobs->CanStartUseFor(Zone, User, OutRefusal);
}

bool AEvaOuterJobPoint::CanContinueUse(const APlayerController* User) const
{
	const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this);
	return Jobs && Jobs->CanContinueUseFor(Zone, User);
}

void AEvaOuterJobPoint::OnUseStarted(APlayerController* User)
{
	if (UEvaJobComponent* Jobs = UEvaJobComponent::Get(this))
	{
		Jobs->OnUseStartedFor(Zone, User);
	}
}

void AEvaOuterJobPoint::OnUseStopped(APlayerController* User, bool bCompleted)
{
	if (UEvaJobComponent* Jobs = UEvaJobComponent::Get(this))
	{
		Jobs->OnUseStoppedFor(Zone, User, bCompleted);
	}
}

void AEvaOuterJobPoint::OnUseCompleted(APlayerController* User)
{
	if (UEvaJobComponent* Jobs = UEvaJobComponent::Get(this))
	{
		Jobs->OnUseCompletedFor(Zone, User);
	}
}

#undef LOCTEXT_NAMESPACE
