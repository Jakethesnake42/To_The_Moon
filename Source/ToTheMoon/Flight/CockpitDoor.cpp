// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/CockpitDoor.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/ShipNavTypes.h"
#include "EVA/EvaTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "CockpitDoor"

namespace TTMCockpitDoorLocal
{
	const TCHAR* const CockpitDoorCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** The placeholder leaf: the brief's 104 x 5 x 204 box, on the cabin face (-X; +X is toward the nose). */
	const FVector CockpitDoorPlaceholderAt(-2.5f, 0.0f, 102.0f);
	const FVector CockpitDoorPlaceholderScale(0.05f, 1.04f, 2.04f);

	/** The leaf's Knock socket (the brief), and where it is without the art: the leaf centre at 140, on the cabin face. */
	const FName CockpitDoorKnockSocket(TEXT("Knock"));
	const FVector CockpitDoorKnockFallback(-8.0f, 0.0f, 140.0f);

	constexpr float CockpitDoorKnockCheckPeriod = 1.0f;

	/** A passenger's knock lines (Vision event 5's "pilot can lock doors" joke is later; these are for now). */
	const TCHAR* const CockpitDoorKnockLines[] = {
		TEXT("Knock knock! Is this the bathroom?"),
		TEXT("Hello? Are we nearly there?"),
		TEXT("Captain? I'd like a word about the peanuts."),
	};

	/** Is a character's capsule touching an (unscaled-extent) box component's volume? */
	bool CockpitDoorCapsuleTouchesBox(const UBoxComponent* Box, const ACharacter* Character)
	{
		if (!Box || !Character)
		{
			return false;
		}
		const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 34.0f;
		const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
		const FVector Local = Box->GetComponentTransform().InverseTransformPositionNoScale(Character->GetActorLocation());
		const FVector Extent = Box->GetScaledBoxExtent();
		return FMath::Abs(Local.X) <= Extent.X + Radius && FMath::Abs(Local.Y) <= Extent.Y + Radius && FMath::Abs(Local.Z) <= Extent.Z + HalfHeight;
	}
}

ACockpitDoor::ACockpitDoor()
{
	using namespace TTMCockpitDoorLocal;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> DoorCube(CockpitDoorCubePath);
	LeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeafMesh"));
	LeafMesh->SetupAttachment(Root);
	LeafMesh->SetMobility(EComponentMobility::Movable);
	LeafMesh->SetSimulatePhysics(false);
	LeafMesh->SetCollisionProfileName(TEXT("BlockAll"));
	LeafMesh->SetCanEverAffectNavigation(false);
	LeafMesh->SetStaticMesh(DoorCube.Get());
	LeafMesh->SetRelativeLocation(CockpitDoorPlaceholderAt);
	LeafMesh->SetRelativeScale3D(CockpitDoorPlaceholderScale);

	// The pull on the port jamb, through the 15 cm wall: Use from the cabin and from the cockpit
	JambUseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("JambUseZone"));
	JambUseZone->SetupAttachment(Root);
	JambUseZone->SetBoxExtent(FVector(15.0f, 6.0f, 25.0f));
	JambUseZone->SetRelativeLocation(FVector(5.0f, -58.0f, 100.0f));
	JambUseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	JambUseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	JambUseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	JambUseZone->SetGenerateOverlapEvents(false);
	JambUseZone->SetCanEverAffectNavigation(false);

	DoorwayBox = CreateDefaultSubobject<UBoxComponent>(TEXT("DoorwayBox"));
	DoorwayBox->SetupAttachment(Root);
	DoorwayBox->SetBoxExtent(FVector(20.0f, 50.0f, 100.0f));
	DoorwayBox->SetRelativeLocation(FVector(5.0f, 0.0f, 100.0f));
	DoorwayBox->SetCollisionProfileName(TEXT("NoCollision"));
	DoorwayBox->SetGenerateOverlapEvents(false);
	DoorwayBox->SetCanEverAffectNavigation(false);

	LeafMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_CockpitDoor_Leaf")));
}

void ACockpitDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACockpitDoor, DoorState);
}

void ACockpitDoor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLeafArt();
}

void ACockpitDoor::ApplyLeafArt()
{
	using namespace TTMCockpitDoorLocal;

	if (!LeafMesh || bLeafShutRecorded)
	{
		return;	// once playing, the shut pose is recorded: never move the leaf's base again
	}
	if (UStaticMesh* Art = TTMFlightDeckAssets::LoadMeshIfPresent(LeafMeshAsset))
	{
		// The art's pivot is the leaf's bottom centre on its cabin face: the actor's pivot (bulkhead B's DoorLeaf socket)
		if (LeafMesh->GetStaticMesh() != Art)
		{
			LeafMesh->SetStaticMesh(Art);
		}
		LeafMesh->SetRelativeLocation(FVector::ZeroVector);
		LeafMesh->SetRelativeScale3D(FVector::OneVector);
	}
}

void ACockpitDoor::BeginPlay()
{
	ApplyLeafArt();

	if (!SlideSound)
	{
		SlideSound = TTMEva::LoadEvaSfx(TEXT("SFX_CockpitDoorSlide"), TEXT("SFX_HoldDoorSlide"));
	}
	if (!KnockSound)
	{
		KnockSound = TTMEva::LoadEvaSfx(TEXT("SFX_CockpitDoorKnock"));
	}

	Super::BeginPlay();

	if (LeafMesh)
	{
		LeafShutLocation = LeafMesh->GetRelativeLocation();
		bLeafShutRecorded = true;
	}

	if (HasAuthority())
	{
		DoorState.bOpen = bStartsOpen;
		DoorState.StartOpen01 = bStartsOpen ? 1.0f : 0.0f;
		DoorState.MoveSeconds = 0.0f;
		DoorState.MoveStartServerTime = UPreflightChecklistComponent::GetServerWorldSeconds(this);
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddDynamic(this, &ACockpitDoor::HandleMissionStarted);
		}
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(KnockTimerHandle, this, &ACockpitDoor::ServerCheckKnock,
				TTMCockpitDoorLocal::CockpitDoorKnockCheckPeriod, true);
		}
	}

	// Initial replicated values never fire OnRep: nothing plays for the state a late joiner finds
	ShownChangeCount = DoorState.ChangeCount;
	ApplyLeaf();
}

void ACockpitDoor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		Director->OnMissionStarted.RemoveDynamic(this, &ACockpitDoor::HandleMissionStarted);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(KnockTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ACockpitDoor::HandleMissionStarted(EMissionRunType RunType)
{
	// Per-mission reset (Docs/Gotchas.md): open at mission start, at once
	FText Unused;
	ServerSetOpen(bStartsOpen, Unused, true);
}

// ---------------------------------------------------------------------------------------------------------------------
// Any side

float ACockpitDoor::GetOpen01() const
{
	const float Target = DoorState.bOpen ? 1.0f : 0.0f;
	if (DoorState.MoveSeconds <= KINDA_SMALL_NUMBER)
	{
		return Target;
	}
	const double Elapsed = FMath::Max(0.0, UPreflightChecklistComponent::GetServerWorldSeconds(this) - DoorState.MoveStartServerTime);
	const float Travelled = static_cast<float>(Elapsed) / DoorState.MoveSeconds;
	return DoorState.bOpen ? FMath::Min(1.0f, DoorState.StartOpen01 + Travelled) : FMath::Max(0.0f, DoorState.StartOpen01 - Travelled);
}

bool ACockpitDoor::IsDoorwayBlocked() const
{
	UWorld* World = GetWorld();
	if (!World || !DoorwayBox)
	{
		return false;
	}
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (IsValid(*It) && TTMCockpitDoorLocal::CockpitDoorCapsuleTouchesBox(DoorwayBox, *It))
		{
			return true;
		}
	}
	return false;
}

FVector ACockpitDoor::GetKnockLocation() const
{
	if (LeafMesh && LeafMesh->DoesSocketExist(TTMCockpitDoorLocal::CockpitDoorKnockSocket))
	{
		return LeafMesh->GetSocketLocation(TTMCockpitDoorLocal::CockpitDoorKnockSocket);
	}
	return GetActorTransform().TransformPosition(TTMCockpitDoorLocal::CockpitDoorKnockFallback);
}

void ACockpitDoor::ApplyLeaf()
{
	if (!LeafMesh || !bLeafShutRecorded)
	{
		return;
	}
	const float Open01 = GetOpen01();
	const FVector Wanted = FMath::Lerp(LeafShutLocation, LeafShutLocation + OpenOffset, Open01);
	if (!LeafMesh->GetRelativeLocation().Equals(Wanted, 0.01))
	{
		// Kinematic move (not a teleport): on the server the leaf shoves a cup in the doorway
		LeafMesh->SetRelativeLocation(Wanted, false, nullptr, ETeleportType::None);
	}
	SetActorTickEnabled(!FMath::IsNearlyEqual(Open01, DoorState.bOpen ? 1.0f : 0.0f));
}

void ACockpitDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ApplyLeaf();
}

void ACockpitDoor::OnRep_DoorState()
{
	if (ShownChangeCount != DoorState.ChangeCount && !DoorState.bSilent && SlideSound && LeafMesh)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SlideSound, LeafMesh->Bounds.Origin);
	}
	ShownChangeCount = DoorState.ChangeCount;
	ApplyLeaf();
}

// ---------------------------------------------------------------------------------------------------------------------
// IUseInteractable

FText ACockpitDoor::GetUsePrompt() const
{
	return DoorState.bOpen ? LOCTEXT("PromptShut", "Shut the cockpit door") : LOCTEXT("PromptOpen", "Open the cockpit door");
}

bool ACockpitDoor::CanUse(const APlayerController* User) const
{
	return User && User->GetPawn();
}

bool ACockpitDoor::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (DoorState.bOpen && IsDoorwayBlocked())
	{
		OutRefusal = LOCTEXT("RefuseDoorway", "[Ship] Someone's in the cockpit doorway.");
		return false;
	}
	return true;
}

void ACockpitDoor::OnUseCompleted(APlayerController* User)
{
	if (!HasAuthority())
	{
		return;
	}
	FText Refusal;
	if (!ServerSetOpen(!DoorState.bOpen, Refusal))
	{
		if (User && !Refusal.IsEmpty())
		{
			User->ClientMessage(Refusal.ToString());
		}
		return;
	}
	UE_LOG(LogShipNav, Log, TEXT("[Deck] Cockpit door %s by %s."), DoorState.bOpen ? TEXT("opened") : TEXT("shut"),
		*GetNameSafe(User ? User->PlayerState.Get() : nullptr));
}

// ---------------------------------------------------------------------------------------------------------------------
// Server

bool ACockpitDoor::ServerSetOpen(bool bOpen, FText& OutRefusal, bool bInstant)
{
	if (!HasAuthority())
	{
		return false;
	}
	if (!bOpen && !bInstant && IsDoorwayBlocked())
	{
		OutRefusal = LOCTEXT("RefuseDoorway", "[Ship] Someone's in the cockpit doorway.");
		return false;
	}
	if (DoorState.bOpen == bOpen && (bInstant ? FMath::IsNearlyEqual(GetOpen01(), bOpen ? 1.0f : 0.0f) : true))
	{
		return true;
	}
	DoorState.StartOpen01 = GetOpen01();
	DoorState.bOpen = bOpen;
	DoorState.MoveSeconds = bInstant ? 0.0f : FMath::Max(SlideSeconds, 0.0f);
	DoorState.MoveStartServerTime = UPreflightChecklistComponent::GetServerWorldSeconds(this);
	CommitState(!bInstant);
	return true;
}

void ACockpitDoor::CommitState(bool bSound)
{
	DoorState.ChangeCount = static_cast<uint8>(DoorState.ChangeCount + 1);
	// A silent reset is a change clients see too: the flag tells them to skip its sound (one-shot rule: Docs/Gotchas.md)
	DoorState.bSilent = !bSound;
	if (bSound && SlideSound && LeafMesh && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SlideSound, LeafMesh->Bounds.Origin);
	}
	ShownChangeCount = DoorState.ChangeCount;
	ForceNetUpdate();
	ApplyLeaf();
}

void ACockpitDoor::ServerCheckKnock()
{
	using namespace TTMCockpitDoorLocal;

	UWorld* World = GetWorld();
	if (!World || !HasAuthority() || !IsFullyShut() || World->GetTimeSeconds() < NextKnockTime)
	{
		return;
	}
	const FVector Knock = GetKnockLocation();
	const FTransform DoorTransform = GetActorTransform();
	for (TActorIterator<APassengerCharacter> It(World); It; ++It)
	{
		APassengerCharacter* Passenger = *It;
		if (!IsValid(Passenger) || Passenger->IsHidden())
		{
			continue;
		}
		// On the cabin side (-X) and close to the leaf
		const FVector Local = DoorTransform.InverseTransformPosition(Passenger->GetActorLocation());
		if (Local.X > 0.0f || FVector::DistSquared2D(Passenger->GetActorLocation(), Knock) > FMath::Square(KnockRadiusCm))
		{
			continue;
		}
		NextKnockTime = World->GetTimeSeconds() + KnockCooldownSeconds;
		MulticastKnock();
		Passenger->Say(CockpitDoorKnockLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(CockpitDoorKnockLines)) - 1)]);
		UE_LOG(LogShipNav, Log, TEXT("[Deck] %s knocks on the shut cockpit door."), *GetNameSafe(Passenger));
		return;
	}
}

void ACockpitDoor::MulticastKnock_Implementation()
{
	if (GetNetMode() != NM_DedicatedServer && KnockSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, KnockSound, GetKnockLocation());
	}
}

#undef LOCTEXT_NAMESPACE
