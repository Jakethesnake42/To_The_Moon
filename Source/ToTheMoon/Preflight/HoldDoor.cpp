// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/HoldDoor.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "HoldDoor"

AHoldDoor::AHoldDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	LeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeafMesh"));
	LeafMesh->SetupAttachment(Root);
	LeafMesh->SetMobility(EComponentMobility::Movable);
	LeafMesh->SetSimulatePhysics(false);
	LeafMesh->SetCanEverAffectNavigation(false);
}

void AHoldDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHoldDoor, DoorState);
}

void AHoldDoor::BeginPlay()
{
	Super::BeginPlay();

	// Sounds play for changes after this (initial values never fire OnRep)
	ShownSoundChange = DoorState.ChangeCount;

	if (LeafMesh)
	{
		LeafShutLocation = LeafMesh->GetRelativeLocation();
		bLeafShutRecorded = true;
	}

	if (HasAuthority())
	{
		DoorState.bWantClosed = !bStartsOpen;
		DoorState.bLatched = false;
		DoorState.StartAlpha = bStartsOpen ? 0.0f : 1.0f;
		DoorState.MoveSeconds = 0.0f;
		DoorState.MoveStartServerTime = UPreflightChecklistComponent::GetServerWorldSeconds(this);
		++DoorState.ChangeCount;
	}

	ApplyLeaf();
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

float AHoldDoor::GetClosedAlpha() const
{
	const float Target = DoorState.bWantClosed ? 1.0f : 0.0f;
	if (DoorState.MoveSeconds <= KINDA_SMALL_NUMBER)
	{
		return Target;
	}

	const double Elapsed = FMath::Max(0.0, UPreflightChecklistComponent::GetServerWorldSeconds(this) - DoorState.MoveStartServerTime);
	const float Travelled = static_cast<float>(Elapsed) / DoorState.MoveSeconds;
	return DoorState.bWantClosed
		? FMath::Min(1.0f, DoorState.StartAlpha + Travelled)
		: FMath::Max(0.0f, DoorState.StartAlpha - Travelled);
}

FVector AHoldDoor::GetDoorwayCentre() const
{
	const USceneComponent* Parent = LeafMesh ? LeafMesh->GetAttachParent() : nullptr;
	if (!Parent || !bLeafShutRecorded)
	{
		// Before BeginPlay (placing in the editor) the leaf still stands where it was placed: shut, in the opening
		return LeafMesh && LeafMesh->GetStaticMesh() ? LeafMesh->Bounds.Origin : GetActorLocation();
	}

	// The leaf's shut spot in world space, then the centre of its bounds there
	const FVector ShutWorld = Parent->GetComponentTransform().TransformPosition(LeafShutLocation);
	const FVector BoundsOffset = LeafMesh->Bounds.Origin - LeafMesh->GetComponentLocation();
	return ShutWorld + BoundsOffset;
}

void AHoldDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ApplyLeaf();
}

void AHoldDoor::ApplyLeaf()
{
	if (!LeafMesh || !bLeafShutRecorded)
	{
		return;
	}

	const float Alpha = GetClosedAlpha();
	const FVector Wanted = FMath::Lerp(LeafShutLocation + OpenOffset, LeafShutLocation, Alpha);
	if (!LeafMesh->GetRelativeLocation().Equals(Wanted, 0.01))
	{
		// Kinematic move (not a teleport), so on the server the leaf shoves what is in the doorway
		LeafMesh->SetRelativeLocation(Wanted, false, nullptr, ETeleportType::None);
	}

	// Tick only while moving
	const float Target = DoorState.bWantClosed ? 1.0f : 0.0f;
	SetActorTickEnabled(!FMath::IsNearlyEqual(Alpha, Target));

	// Server: the airlock's CYCLE in latches the leaf as soon as it is fully shut
	if (bLatchWhenShut && HasAuthority() && IsFullyClosed())
	{
		bLatchWhenShut = false;
		if (!DoorState.bLatched)
		{
			DoorState.bLatched = true;
			CommitState(3);
			UE_LOG(LogPreflight, Log, TEXT("Cargo door shut and latched by the airlock cycle."));
		}
	}
}

void AHoldDoor::OnRep_DoorState()
{
	// One sound per change (ShownSoundChange is seeded in BeginPlay, so a late joiner's first copy is silent; the count
	// only ever goes up, so a new mission never replays an old cue)
	if (ShownSoundChange != DoorState.ChangeCount)
	{
		PlayDoorSound(DoorState.SoundCue);
	}
	ShownSoundChange = DoorState.ChangeCount;

	ApplyLeaf();
	OnDoorStateChanged.Broadcast(this);
}

void AHoldDoor::PlayDoorSound(uint8 SoundCue) const
{
	USoundBase* Sound = nullptr;
	switch (SoundCue)
	{
	case 1:	Sound = SlideSound; break;
	case 2:	Sound = BangSound; break;
	case 3:	Sound = LatchSound; break;
	default: break;
	}
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, LeafMesh ? LeafMesh->GetComponentLocation() : GetActorLocation());
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server

void AHoldDoor::StartMove(bool bClose, float FullTravelSeconds)
{
	const float CurrentAlpha = GetClosedAlpha();
	DoorState.bWantClosed = bClose;
	DoorState.StartAlpha = CurrentAlpha;
	DoorState.MoveSeconds = FMath::Max(0.0f, FullTravelSeconds);
	DoorState.MoveStartServerTime = UPreflightChecklistComponent::GetServerWorldSeconds(this);
}

void AHoldDoor::CommitState(uint8 SoundCue)
{
	++DoorState.ChangeCount;
	DoorState.SoundCue = SoundCue;
	ShownSoundChange = DoorState.ChangeCount;
	PlayDoorSound(SoundCue);
	ApplyLeaf();
	ForceNetUpdate();
	OnDoorStateChanged.Broadcast(this);
}

bool AHoldDoor::ToggleDoor(FText& OutRefusal)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (DoorState.bLatched)
	{
		OutRefusal = LOCTEXT("RefuseLatched", "[Ship] Cargo door is latched: unlatch first.");
		return false;
	}

	const bool bClose = !DoorState.bWantClosed;
	const float CloseTime = bAgainstDraft ? DraftCloseSeconds : CloseSeconds;
	StartMove(bClose, bClose ? CloseTime : OpenSeconds);
	CommitState(1);
	UE_LOG(LogPreflight, Log, TEXT("Cargo door %s%s."), bClose ? TEXT("shutting") : TEXT("opening"), (bClose && bAgainstDraft) ? TEXT(" against the draft") : TEXT(""));
	return true;
}

bool AHoldDoor::StartClosing(float CloseSecondsOverride, FText& OutRefusal)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (DoorState.bLatched)
	{
		OutRefusal = LOCTEXT("RefuseLatchedClose", "[Ship] Cargo door is latched: unlatch first.");
		return false;
	}

	StartMove(true, CloseSecondsOverride >= 0.0f ? CloseSecondsOverride : CloseSeconds);
	CommitState(1);
	return true;
}

bool AHoldDoor::SetLatched(bool bNewLatched, FText& OutRefusal)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (DoorState.bLatched == bNewLatched)
	{
		return true;
	}

	if (bNewLatched && !IsFullyClosed())
	{
		OutRefusal = LOCTEXT("RefuseNotShut", "[Ship] The latch only goes on a shut door: shut the cargo door first.");
		return false;
	}

	DoorState.bLatched = bNewLatched;
	CommitState(3);
	UE_LOG(LogPreflight, Log, TEXT("Cargo door %s."), bNewLatched ? TEXT("latched") : TEXT("unlatched"));
	return true;
}

FVector AHoldDoor::GetDoorPlaneNormal() const
{
	// The leaf slides in the door's plane: the plane's normal is level and across the slide
	const FVector SlideWorld = GetActorTransform().TransformVectorNoScale(OpenOffset).GetSafeNormal();
	const FVector Normal = FVector::CrossProduct(SlideWorld, FVector::UpVector).GetSafeNormal();
	return Normal.IsNearlyZero() ? GetActorForwardVector() : Normal;
}

void AHoldDoor::AirlockOpen()
{
	if (!HasAuthority())
	{
		return;
	}
	bLatchWhenShut = false;
	DoorState.bLatched = false;
	DoorState.bAirlockVented = true;
	StartMove(false, OpenSeconds);
	CommitState(1);
	UE_LOG(LogPreflight, Log, TEXT("Cargo door unlatched and opening for the airlock cycle (the hold is vented)."));
}

void AHoldDoor::AirlockShut(bool bInstant)
{
	if (!HasAuthority())
	{
		return;
	}
	if (IsFullyClosed() && DoorState.bLatched)
	{
		bLatchWhenShut = false;
		return;
	}
	if (!DoorState.bWantClosed || bInstant)
	{
		StartMove(true, bInstant ? 0.0f : CloseSeconds);
	}
	// The latch goes on in ApplyLeaf once the leaf is fully shut (at once for an instant shut)
	bLatchWhenShut = true;
	CommitState(1);
	UE_LOG(LogPreflight, Log, TEXT("Cargo door shutting for the airlock cycle%s; it latches when shut."), bInstant ? TEXT(" (at once)") : TEXT(""));
}

void AHoldDoor::SetAirlockVented(bool bVented)
{
	if (!HasAuthority() || DoorState.bAirlockVented == bVented)
	{
		return;
	}
	DoorState.bAirlockVented = bVented;
	CommitState();
}

void AHoldDoor::PopOpen(float Seconds)
{
	if (!HasAuthority())
	{
		return;
	}

	bLatchWhenShut = false;
	DoorState.bLatched = false;
	StartMove(false, Seconds > 0.0f ? Seconds : PopOpenSeconds);
	CommitState(2);
	UE_LOG(LogPreflight, Warning, TEXT("Cargo door popped open!"));
}

void AHoldDoor::ResetForNewMission()
{
	if (!HasAuthority())
	{
		return;
	}

	bAgainstDraft = false;
	bLatchWhenShut = false;
	DoorState.bAirlockVented = false;
	DoorState.bLatched = false;
	DoorState.bWantClosed = !bStartsOpen;
	DoorState.StartAlpha = bStartsOpen ? 0.0f : 1.0f;
	DoorState.MoveSeconds = 0.0f;
	DoorState.MoveStartServerTime = UPreflightChecklistComponent::GetServerWorldSeconds(this);
	CommitState();
}

bool AHoldDoor::GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const
{
	OutItem = EPreflightItem::Door;
	bOutTrue = IsFullyClosed() && IsLatched();
	return true;
}

void AHoldDoor::DebugMakeTrue(TArray<FString>& OutLines)
{
	if (IsFullyClosed() && IsLatched())
	{
		return;
	}

	// Shut at once (no travel), then latch
	DoorState.bLatched = false;
	StartMove(true, 0.0f);
	DoorState.bLatched = true;
	CommitState();
	OutLines.Add(TEXT("cargo door shut and latched."));
}

#undef LOCTEXT_NAMESPACE
