// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerSeat.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Company/CompanyTypes.h"
#include "Company/UpgradeFit.h"
#include "EVA/EvaTypes.h"
#include "TimerManager.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Net/UnrealNetwork.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "PassengerSeat"

namespace TTMPassengerSeatLocal
{
	/** Default belt meshes from the art kit (/Game/Art/FirstPlayable/Meshes is in DirectoriesToAlwaysCook). */
	const TCHAR* const SeatBeltOpenMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Cabin_Seat_BeltOpen.SM_Cabin_Seat_BeltOpen");
	const TCHAR* const SeatBeltBuckledMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Cabin_Seat_BeltBuckled.SM_Cabin_Seat_BeltBuckled");

	/** Stage 12 (/Game/Audio and /Game/Art/FirstPlayable/Meshes are in DirectoriesToAlwaysCook). The lamp meshes share
	 *  the seat's pivot, like the belt meshes. */
	const TCHAR* const SeatCallLampOffMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Cabin_Seat_CallLampOff.SM_Cabin_Seat_CallLampOff");
	const TCHAR* const SeatCallLampOnMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Cabin_Seat_CallLampOn.SM_Cabin_Seat_CallLampOn");
	const TCHAR* const SeatCallDingSoundPath = TEXT("/Game/Audio/SFX/SFX_FullDing.SFX_FullDing");

	UStaticMeshComponent* MakeSeatBeltMesh(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const TCHAR* MeshPath)
	{
		UStaticMeshComponent* Mesh = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetGenerateOverlapEvents(false);
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Finder(MeshPath);
		if (Finder.Succeeded())
		{
			Mesh->SetStaticMesh(Finder.Get());
		}
		return Mesh;
	}
}

APassengerSeat::APassengerSeat()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SeatMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SeatMesh"));
	SeatMesh->SetupAttachment(Root);

	// Same pivot as the seat model: attached to it with no offset, so they follow wherever the seat mesh is placed
	BeltOpenMesh = TTMPassengerSeatLocal::MakeSeatBeltMesh(this, SeatMesh, TEXT("BeltOpenMesh"), TTMPassengerSeatLocal::SeatBeltOpenMeshPath);
	BeltBuckledMesh = TTMPassengerSeatLocal::MakeSeatBeltMesh(this, SeatMesh, TEXT("BeltBuckledMesh"), TTMPassengerSeatLocal::SeatBeltBuckledMeshPath);
	BeltBuckledMesh->SetVisibility(false);

	// A capsule of 34 x 88 sitting: its centre a little above the cushion
	SitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SitPoint"));
	SitPoint->SetupAttachment(Root);
	SitPoint->SetRelativeLocation(FVector(0.0f, 0.0f, 92.0f));

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(30.0f, 30.0f, 45.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetGenerateOverlapEvents(false);
	UseZone->SetCanEverAffectNavigation(false);

	// Stage 12: the call lamp on its stalk over the seat back (same pivot as the seat model, like the belt meshes)
	CallLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CallLamp"));
	CallLamp->SetupAttachment(SeatMesh);
	CallLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CallLamp->SetCanEverAffectNavigation(false);
	CallLamp->SetGenerateOverlapEvents(false);
	{
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LampOffFinder(TTMPassengerSeatLocal::SeatCallLampOffMeshPath);
		CallLampOffMesh = LampOffFinder.Get();
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LampOnFinder(TTMPassengerSeatLocal::SeatCallLampOnMeshPath);
		CallLampOnMesh = LampOnFinder.Get();
		CallLamp->SetStaticMesh(CallLampOffMesh);
		ConstructorHelpers::FObjectFinderOptional<USoundBase> DingFinder(TTMPassengerSeatLocal::SeatCallDingSoundPath);
		CallDingSound = DingFinder.Get();
	}

	// R3: the Deluxe Padded Seats overlay (same pivot as the seat; no collision; hidden until fitted)
	CushionMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CushionMesh"));
	CushionMesh->SetupAttachment(SeatMesh);
	CushionMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CushionMesh->SetCanEverAffectNavigation(false);
	CushionMesh->SetGenerateOverlapEvents(false);
	CushionMesh->SetVisibility(false);

	SeatLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SeatLabel"));
	SeatLabel->SetupAttachment(Root);
	SeatLabel->SetRelativeLocation(FVector(-20.0f, 0.0f, 125.0f));
	SeatLabel->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
	SeatLabel->SetHorizontalAlignment(EHTA_Center);
	SeatLabel->SetWorldSize(14.0f);
	SeatLabel->SetText(FText::FromString(TEXT("1A")));
	SeatLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APassengerSeat::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (SeatLabel)
	{
		SeatLabel->SetText(FText::FromName(SeatId));
	}
}

void APassengerSeat::BeginPlay()
{
	Super::BeginPlay();
	ShownBeltChange = BeltState.ChangeCount;
	ShownCallPress = CallState.PressCount;
	RefreshBeltMeshes();
	RefreshCallLamp();

	// R3: the tufted cushions ship; the flat pads only if the tufted mesh is missing; neither = not shown
	if (CushionMesh && !CushionMesh->GetStaticMesh())
	{
		UStaticMesh* Cushion = TTMEva::LoadEvaArt(TEXT("SM_Cabin_Seat_Tufted"));
		CushionMesh->SetStaticMesh(Cushion ? Cushion : TTMEva::LoadEvaArt(TEXT("SM_Cabin_Seat_Padded")));
	}
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		UpgradeFitHandle = Fit->OnFitChanged.AddUObject(this, &APassengerSeat::HandleUpgradeFit);
		if (CushionMesh)
		{
			CushionMesh->SetVisibility(Fit->IsFitted(TTMUpgrades::PaddedSeats()));
		}
	}
}

void APassengerSeat::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		Fit->OnFitChanged.Remove(UpgradeFitHandle);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FitPuffHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool APassengerSeat::IsCushionShown() const
{
	return CushionMesh && CushionMesh->IsVisible() && CushionMesh->GetStaticMesh() != nullptr;
}

void APassengerSeat::HandleUpgradeFit(FName ItemId, bool bOwned, bool bLive)
{
	if (ItemId != TTMUpgrades::PaddedSeats() || !CushionMesh)
	{
		return;
	}
	CushionMesh->SetVisibility(bOwned);
	// The Fit-Out Crew: a ripple seat by seat, 0.1 s apart, one clatter (art brief R3.4)
	UWorld* World = GetWorld();
	if (!bLive || !bOwned || !World || GetNetMode() == NM_DedicatedServer || !CushionMesh->GetStaticMesh())
	{
		return;
	}
	int32 Count = 0;
	const int32 Index = UUpgradeFitSubsystem::GetRippleIndex(this, Count);
	const bool bClatter = Index == Count / 2;
	World->GetTimerManager().SetTimer(FitPuffHandle, FTimerDelegate::CreateWeakLambda(this, [this, bClatter]()
	{
		const FVector At = CushionMesh ? CushionMesh->Bounds.Origin : GetActorLocation();
		UUpgradeFitSubsystem::PlayFitOutPuff(this, At, 1.0f);
		if (bClatter)
		{
			UUpgradeFitSubsystem::PlayFitOutClatter(this, At);
		}
	}), FMath::Max(0.01f, 0.1f * Index), false);
}

void APassengerSeat::RefreshCallLamp()
{
	if (!CallLamp)
	{
		return;
	}
	UStaticMesh* Wanted = CallState.bLampOn ? CallLampOnMesh.Get() : CallLampOffMesh.Get();
	if (CallLamp->GetStaticMesh() != Wanted)
	{
		CallLamp->SetStaticMesh(Wanted);
	}
	CallLamp->SetVisibility(Wanted != nullptr);
}

void APassengerSeat::SetCallLamp(bool bOn)
{
	if (!HasAuthority() || CallState.bLampOn == bOn)
	{
		return;
	}
	CallState.bLampOn = bOn;
	if (bOn)
	{
		++CallState.PressCount;
		ShownCallPress = CallState.PressCount;
		if (CallDingSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, CallDingSound, CallLamp ? CallLamp->GetComponentLocation() : GetActorLocation());
		}
	}
	RefreshCallLamp();
	ForceNetUpdate();
}

void APassengerSeat::OnRep_CallState()
{
	if (ShownCallPress != CallState.PressCount && CallState.bLampOn && CallDingSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, CallDingSound, CallLamp ? CallLamp->GetComponentLocation() : GetActorLocation());
	}
	ShownCallPress = CallState.PressCount;
	RefreshCallLamp();
}

void APassengerSeat::RefreshBeltMeshes()
{
	const bool bBuckled = IsBelted();
	if (BeltOpenMesh)
	{
		BeltOpenMesh->SetVisibility(!bBuckled);
	}
	if (BeltBuckledMesh)
	{
		BeltBuckledMesh->SetVisibility(bBuckled);
	}
}

void APassengerSeat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APassengerSeat, Occupant);
	DOREPLIFETIME(APassengerSeat, BeltState);
	DOREPLIFETIME(APassengerSeat, CallState);
}

// ---------------------------------------------------------------------------------------------------------------
// Use: buckle / unbuckle

FText APassengerSeat::GetUsePrompt() const
{
	if (!Occupant)
	{
		return LOCTEXT("PromptEmpty", "Empty seat");
	}
	if (BeltState.bBelted)
	{
		// Stage 12: a Stretch want is answered by unbuckling them
		if (Occupant->GetNetState().Want == EPassengerWant::Stretch)
		{
			return FText::Format(LOCTEXT("PromptUnbuckleStretch", "Unbuckle {0} to stretch"), FText::FromString(Occupant->GetNetState().ShortName));
		}
		return LOCTEXT("PromptUnbuckle", "Unbuckle");
	}
	return FText::Format(LOCTEXT("PromptBuckle", "Buckle {0}"), FText::FromString(Occupant->GetNetState().DisplayName));
}

bool APassengerSeat::CanUse(const APlayerController* User) const
{
	// Replicated state only: works the same on the client (prompt) and the server (press)
	return Occupant && !Occupant->GetNetState().bRemoved && Occupant->GetNetState().Seat == this;
}

bool APassengerSeat::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!CanUse(User))
	{
		OutRefusal = LOCTEXT("RefuseEmpty", "[Cabin] Nobody is sitting there.");
		return false;
	}
	return true;
}

void APassengerSeat::OnUseCompleted(APlayerController* User)
{
	if (!HasAuthority() || !Occupant)
	{
		return;
	}

	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		Manifest->SetPassengerBelted(Occupant, !BeltState.bBelted, User);
	}
	else
	{
		SetBelted(!BeltState.bBelted);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Checklist part

void APassengerSeat::ResetForNewMission()
{
	// Server, MissionStart: the passenger manifest destroys last mission's passengers and spawns new ones at the gate
	// No ChangeCount bump: a reset is silent on every machine
	Occupant = nullptr;
	BeltState.bBelted = false;
	CallState.bLampOn = false;
	RefreshBeltMeshes();
	RefreshCallLamp();
	ForceNetUpdate();
}

bool APassengerSeat::GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const
{
	// SEAT BELTS is on the checklist on runs that carry passengers only (the run type is set before MissionStart's
	// listeners run, so the checklist's reset sees it)
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Director->GetPhaseState().RunType == EMissionRunType::Cargo)
	{
		return false;
	}

	OutItem = EPreflightItem::SeatBelts;
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	bOutTrue = Manifest ? Manifest->AreAllAboardBelted() : true;
	return true;
}

void APassengerSeat::DebugMakeTrue(TArray<FString>& OutLines)
{
	// Every seat reports the same item: the manifest seats and belts everyone once per call
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		Manifest->DebugMakeBeltsTrue(OutLines);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Lookups

APassengerSeat* APassengerSeat::FindById(const UObject* WorldContextObject, FName InSeatId)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || InSeatId.IsNone())
	{
		return nullptr;
	}

	for (TActorIterator<APassengerSeat> It(World); It; ++It)
	{
		if (It->SeatId == InSeatId)
		{
			return *It;
		}
	}
	return nullptr;
}

void APassengerSeat::GetAllSeats(const UObject* WorldContextObject, TArray<APassengerSeat*>& OutSeats)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	for (TActorIterator<APassengerSeat> It(World); It; ++It)
	{
		OutSeats.Add(*It);
	}
	OutSeats.Sort([](const APassengerSeat& A, const APassengerSeat& B) { return A.SeatId.LexicalLess(B.SeatId); });
}

APassengerSeat* APassengerSeat::FindFreeSeatNear(const UObject* WorldContextObject, const FVector& Location, float RadiusCm, const APassengerSeat* Exclude)
{
	TArray<APassengerSeat*> Seats;
	GetAllSeats(WorldContextObject, Seats);

	APassengerSeat* Best = nullptr;
	double BestDistSq = FMath::Square(static_cast<double>(RadiusCm));
	for (APassengerSeat* Seat : Seats)
	{
		if (!Seat || Seat == Exclude || !Seat->IsFree())
		{
			continue;
		}
		const double DistSq = FVector::DistSquared2D(Seat->GetSitTransform().GetLocation(), Location);
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Seat;
		}
	}
	return Best;
}

FTransform APassengerSeat::GetSitTransform() const
{
	return SitPoint ? SitPoint->GetComponentTransform() : GetActorTransform();
}

FVector APassengerSeat::GetStandLocation() const
{
	return GetSitTransform().TransformPosition(StandOffset);
}

// ---------------------------------------------------------------------------------------------------------------
// Server

void APassengerSeat::SetOccupant(APassengerCharacter* NewOccupant)
{
	if (!HasAuthority())
	{
		return;
	}

	Occupant = NewOccupant;
	if (BeltState.bBelted)
	{
		// Getting up (or thrown out) undoes the belt, quietly (no ChangeCount bump: no click)
		BeltState.bBelted = false;
	}
	RefreshBeltMeshes();
	ForceNetUpdate();
}

void APassengerSeat::SetBelted(bool bNewBelted)
{
	if (!HasAuthority())
	{
		return;
	}

	bNewBelted = bNewBelted && Occupant != nullptr;
	if (BeltState.bBelted == bNewBelted)
	{
		return;
	}

	BeltState.bBelted = bNewBelted;
	++BeltState.ChangeCount;
	ShownBeltChange = BeltState.ChangeCount;
	PlayBeltSound(bNewBelted);
	RefreshBeltMeshes();
	ForceNetUpdate();

	if (Occupant)
	{
		Occupant->RefreshBody();
	}
}

void APassengerSeat::OnRep_Occupant()
{
	RefreshBeltMeshes();
	if (Occupant)
	{
		Occupant->RefreshBody();
	}
}

void APassengerSeat::OnRep_BeltState()
{
	if (ShownBeltChange != BeltState.ChangeCount)
	{
		PlayBeltSound(BeltState.bBelted);
	}
	ShownBeltChange = BeltState.ChangeCount;
	RefreshBeltMeshes();

	if (Occupant)
	{
		Occupant->RefreshBody();
	}
}

void APassengerSeat::PlayBeltSound(bool bBelted) const
{
	USoundBase* Sound = (!bBelted && UnbuckleSound) ? UnbuckleSound.Get() : BuckleSound.Get();
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetSitTransform().GetLocation());
	}
}

#undef LOCTEXT_NAMESPACE
