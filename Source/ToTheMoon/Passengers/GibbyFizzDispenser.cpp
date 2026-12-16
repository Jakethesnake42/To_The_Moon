// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/GibbyFizzDispenser.h"
#include "Passengers/PaperCup.h"
#include "Passengers/PassengerTypes.h"
#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "GibbyFizzDispenser"

namespace TTMFizzDispenserLocal
{
	/** /Game/Audio is in DirectoriesToAlwaysCook. */
	const TCHAR* const FizzPourSoundPath = TEXT("/Game/Audio/SFX/SFX_FizzPour.SFX_FizzPour");

	/** The art kit's dispenser (/Game/Art/FirstPlayable/Meshes is always cooked). Its front faces +Y in Unreal, so the
	 *  mesh turns -90 to face the actor's +X; the cup appears at its CupSpawn socket (the drip tray). */
	const TCHAR* const FizzDispenserMeshPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Galley_FizzDispenser.SM_Galley_FizzDispenser");
	const FName FizzCupSocket(TEXT("CupSpawn"));

	/** physics-netcode's server "put this into that player's hands" call (UGrabberComponent::ServerGiveToHands, now in).
	 *  If its signature ever changes this compiles to false and the cup waits on the tray; the static_assert below
	 *  catches that (Docs/Gotchas.md). */
	template <typename TGrabber>
	constexpr bool TTMFizzGrabberHasGive()
	{
		return requires(TGrabber* G, UGrabbableComponent* T) { static_cast<bool>(G->ServerGiveToHands(T)); };
	}

	template <typename TGrabber>
	bool TTMFizzGiveToHands(TGrabber* Grabber, UGrabbableComponent* Target)
	{
		if constexpr (TTMFizzGrabberHasGive<TGrabber>())
		{
			return Grabber && Target && static_cast<bool>(Grabber->ServerGiveToHands(Target));
		}
		else
		{
			return false;
		}
	}

	static_assert(TTMFizzGrabberHasGive<UGrabberComponent>(), "UGrabberComponent::ServerGiveToHands is missing or changed: the cup would never reach the pourer's hands");
}

AGibbyFizzDispenser::AGibbyFizzDispenser()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Root);
	BodyMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	ConstructorHelpers::FObjectFinderOptional<UStaticMesh> BodyFinder(TTMFizzDispenserLocal::FizzDispenserMeshPath);
	BodyMesh->SetStaticMesh(BodyFinder.Get());

	CupSpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("CupSpawnPoint"));
	CupSpawnPoint->SetupAttachment(Root);
	// Fallback spot (the kit mesh's CupSpawn socket wins): on the drip tray, in front of the fountain body
	CupSpawnPoint->SetRelativeLocation(FVector(15.0f, -10.0f, 97.0f));

	// The fountain body above the tray (the mesh's own collision is a Use target too). Kept above the tray so the Grab
	// trace down to a cup on it is not blocked.
	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(15.0f, 22.0f, 12.0f));
	UseZone->SetRelativeLocation(FVector(-9.0f, 0.0f, 124.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetGenerateOverlapEvents(false);
	UseZone->SetCanEverAffectNavigation(false);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(26.0f, 0.0f, 160.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(10.0f);
	Label->SetTextRenderColor(FColor(255, 122, 47));
	Label->SetText(LOCTEXT("Label", "GIBBY FIZZ"));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The kit mesh has its own GIBBY FIZZ plate
	Label->SetVisibility(BodyMesh->GetStaticMesh() == nullptr);

	ConstructorHelpers::FObjectFinderOptional<USoundBase> PourFinder(TTMFizzDispenserLocal::FizzPourSoundPath);
	PourSound = PourFinder.Get();
}

void AGibbyFizzDispenser::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AGibbyFizzDispenser, PourCount);
}

void AGibbyFizzDispenser::BeginPlay()
{
	Super::BeginPlay();
	ShownPourCount = PourCount;

	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(LostCupTimerHandle, this, &AGibbyFizzDispenser::SweepLostCups, 1.0f, true);
	}
}

FText AGibbyFizzDispenser::GetUsePrompt() const
{
	return LOCTEXT("Prompt", "Pour a Gibby Fizz");
}

int32 AGibbyFizzDispenser::CountCupsInPlay() const
{
	// Only cups aboard count: one thrown out of the door or lost overboard frees its slot at once
	const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(this);
	int32 Count = 0;
	for (TActorIterator<APaperCup> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && (!Ship || Ship->ContainsPoint(It->GetActorLocation())))
		{
			++Count;
		}
	}
	return Count;
}

void AGibbyFizzDispenser::SweepLostCups()
{
	UWorld* World = GetWorld();
	const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(this);
	if (!HasAuthority() || !World || !Ship)
	{
		CupOutsideSince.Reset();
		return;
	}

	const double Now = World->GetTimeSeconds();
	TArray<APaperCup*> ToClear;
	for (TActorIterator<APaperCup> It(World); It; ++It)
	{
		APaperCup* Cup = *It;
		if (!IsValid(Cup))
		{
			continue;
		}
		// Inside, or in someone's hands (carried out the door on purpose): not lost
		if (Ship->ContainsPoint(Cup->GetActorLocation()) || Cup->IsHeld())
		{
			CupOutsideSince.Remove(Cup);
			continue;
		}
		const double Since = CupOutsideSince.FindOrAdd(Cup, Now);
		if (Now - Since >= LostCupClearSeconds)
		{
			ToClear.Add(Cup);
		}
	}

	for (APaperCup* Cup : ToClear)
	{
		CupOutsideSince.Remove(Cup);
		UE_LOG(LogPassengers, Log, TEXT("Gibby Fizz cup %s lost outside the ship for %.0f s: cleared."), *Cup->GetName(), LostCupClearSeconds);
		Cup->Destroy();
	}

	// Forget cups that are gone (served, cleared at MissionStart)
	for (auto It = CupOutsideSince.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

bool AGibbyFizzDispenser::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	const UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	if (Grabber && Grabber->IsHolding())
	{
		OutRefusal = LOCTEXT("RefuseHands", "[Cabin] Your hands are full.");
		return false;
	}
	const UWorld* World = GetWorld();
	if (World && World->GetTimeSeconds() - LastPourTime < PourCooldownSeconds)
	{
		OutRefusal = LOCTEXT("RefuseBusy", "[Cabin] Still pouring...");
		return false;
	}
	if (CountCupsInPlay() >= MaxCupsInPlay)
	{
		OutRefusal = LOCTEXT("RefuseCups", "[Cabin] Out of cups: pick up the ones lying about (they're cleared after the run).");
		return false;
	}
	return true;
}

void AGibbyFizzDispenser::OnUseCompleted(APlayerController* User)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World)
	{
		return;
	}

	TSubclassOf<APaperCup> Class = CupClass ? CupClass : TSubclassOf<APaperCup>(APaperCup::StaticClass());
	FVector SpawnLocation = CupSpawnPoint ? CupSpawnPoint->GetComponentLocation() : GetActorLocation();
	if (BodyMesh && BodyMesh->DoesSocketExist(TTMFizzDispenserLocal::FizzCupSocket))
	{
		SpawnLocation = BodyMesh->GetSocketLocation(TTMFizzDispenserLocal::FizzCupSocket);
	}
	// A hair above the tray (the cup's pivot is its bottom)
	const FTransform SpawnTransform(GetActorRotation(), SpawnLocation + FVector(0.0f, 0.0f, 1.0f));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; // the cup starts touching the tray: Adjust logged a FindTeleportSpot warning on every pour
	APaperCup* Cup = World->SpawnActor<APaperCup>(Class, SpawnTransform, Params);
	if (!Cup)
	{
		UE_LOG(LogPassengers, Warning, TEXT("Gibby Fizz dispenser %s could not spawn a cup."), *GetName());
		return;
	}

	LastPourTime = World->GetTimeSeconds();
	++PourCount;
	ShownPourCount = PourCount;
	if (PourSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PourSound, SpawnTransform.GetLocation());
	}
	ForceNetUpdate();

	// Into the pourer's hands if physics-netcode's API exists, else on the tray
	APawn* Pawn = User ? User->GetPawn() : nullptr;
	UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	UGrabbableComponent* Grabbable = Cup->FindComponentByClass<UGrabbableComponent>();
	const bool bInHands = TTMFizzDispenserLocal::TTMFizzGiveToHands<UGrabberComponent>(Grabber, Grabbable);
	if (!bInHands && User)
	{
		User->ClientMessage(TEXT("[Cabin] Your Gibby Fizz is on the tray: grab it, then hold Use on a passenger to serve it."));
	}
	UE_LOG(LogPassengers, Log, TEXT("%s poured a Gibby Fizz (%s)."), *GetNameSafe(User ? User->PlayerState : nullptr),
		bInHands ? TEXT("in hand") : TEXT("on the tray"));
}

void AGibbyFizzDispenser::OnRep_PourCount()
{
	if (PourCount != ShownPourCount && PourSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PourSound, CupSpawnPoint ? CupSpawnPoint->GetComponentLocation() : GetActorLocation());
	}
	ShownPourCount = PourCount;
}

#undef LOCTEXT_NAMESPACE
