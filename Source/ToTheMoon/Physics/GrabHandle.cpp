// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/GrabHandle.h"
#include "Physics/CargoPhysicsLog.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "GrabHandle"

namespace TTMGrabHandleLocal
{
	const FName GrabHandleSocketUse(TEXT("UsePoint"));
	const FName GrabHandleSocketHand(TEXT("Hand_R"));

	/** The placeholder bar: 8 cm off the wall, 46 cm tall, 4.4 cm thick (the art's loop). */
	const FVector GrabHandleBarCentre(8.0f, 0.0f, 0.0f);
	const FVector GrabHandleBarScale(0.044f, 0.044f, 0.46f);

	/** The Use box round the bar (half extents, cm): a little fatter than the art so it is easy to hit in a panic. */
	const FVector GrabHandleZoneExtent(8.0f, 8.0f, 25.0f);

	UToTheMoonCharacterMovementComponent* GrabHandleMove(const APlayerController* User)
	{
		const ACharacter* Character = User ? Cast<ACharacter>(User->GetPawn()) : nullptr;
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}
}

AGrabHandle::AGrabHandle()
{
	using namespace TTMGrabHandleLocal;
	PrimaryActorTick.bCanEverTick = false;
	// Nothing of its own to replicate (the hold and the anchor go through the player's controller and movement); it
	// replicates only so a spawned handle is a valid Use target and anchor reference too. Dormant from the start.
	bReplicates = true;
	NetDormancy = DORM_Initial;
	SetNetUpdateFrequency(1.0f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	Mesh->SetRelativeLocation(GrabHandleBarCentre);
	Mesh->SetRelativeScale3D(GrabHandleBarScale);

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetRelativeLocation(GrabHandleBarCentre);
	UseZone->SetBoxExtent(GrabHandleZoneExtent);
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetCanEverAffectNavigation(false);
	UseZone->SetGenerateOverlapEvents(false);

	HandleMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_GrabHandle")));
}

void AGrabHandle::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AGrabHandle::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
}

void AGrabHandle::ApplyArt()
{
	using namespace TTMGrabHandleLocal;
	if (!Mesh || !UseZone)
	{
		return;
	}
	UStaticMesh* Art = TTMFlightDeckAssets::LoadMeshIfPresent(HandleMesh);
	bPlaceholder = Art == nullptr;
	if (bPlaceholder)
	{
		return;
	}
	Mesh->SetStaticMesh(Art);
	Mesh->SetRelativeTransform(FTransform::Identity);
	// The art's UCX only needs to block the Use trace; the box does that, so the mesh never collides
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector UsePoint = Mesh->DoesSocketExist(GrabHandleSocketUse)
		? Mesh->GetSocketTransform(GrabHandleSocketUse, RTS_Component).GetLocation()
		: GrabHandleBarCentre;
	UseZone->SetRelativeLocation(UsePoint);
}

FTransform AGrabHandle::GetHandTransform() const
{
	using namespace TTMGrabHandleLocal;
	if (Mesh && !bPlaceholder && Mesh->DoesSocketExist(GrabHandleSocketHand))
	{
		return Mesh->GetSocketTransform(GrabHandleSocketHand, RTS_World);
	}
	return FTransform(GetActorRotation(), GetActorTransform().TransformPosition(GrabHandleBarCentre));
}

FText AGrabHandle::GetUsePrompt() const
{
	return LOCTEXT("Prompt", "Hold on");
}

bool AGrabHandle::CanUse(const APlayerController* User) const
{
	const UToTheMoonCharacterMovementComponent* Move = TTMGrabHandleLocal::GrabHandleMove(User);
	if (!Move || Move->MovementMode == MOVE_None || Move->IsOutside())
	{
		return false;	// seated, or outside (the rails are for that)
	}
	// Already on a handle: only that one
	const AActor* Current = Move->GetAnchorHandle();
	return !Current || Current == this;
}

bool AGrabHandle::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!CanUse(User))
	{
		OutRefusal = LOCTEXT("CantHold", "[Ship] You can't hold on to that from here.");
		return false;
	}
	const bool bAlreadyHolding = Holders.ContainsByPredicate([User](const TWeakObjectPtr<APlayerController>& Entry) { return Entry.Get() == User; });
	int32 Live = 0;
	for (const TWeakObjectPtr<APlayerController>& Entry : Holders)
	{
		Live += Entry.IsValid() ? 1 : 0;
	}
	if (!bAlreadyHolding && Live >= MaxHolders)
	{
		OutRefusal = LOCTEXT("Full", "[Ship] No room on that handle.");
		return false;
	}
	return true;
}

bool AGrabHandle::CanContinueUse(const APlayerController* User) const
{
	const UToTheMoonCharacterMovementComponent* Move = TTMGrabHandleLocal::GrabHandleMove(User);
	return Move && Move->MovementMode != MOVE_None && !Move->IsOutside() && Move->GetAnchorHandle() == this;
}

void AGrabHandle::OnUseStarted(APlayerController* User)
{
	UToTheMoonCharacterMovementComponent* Move = TTMGrabHandleLocal::GrabHandleMove(User);
	if (!HasAuthority() || !Move)
	{
		return;
	}
	Holders.RemoveAll([User](const TWeakObjectPtr<APlayerController>& Entry) { return !Entry.IsValid() || Entry.Get() == User; });
	Holders.Add(User);
	Move->ServerSetAnchorHandle(this);
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s holds on to %s (%d on it)."), *GetNameSafe(User->GetPawn()), *GetName(), Holders.Num());
}

void AGrabHandle::OnUseStopped(APlayerController* User, bool bCompleted)
{
	if (!HasAuthority())
	{
		return;
	}
	const int32 Removed = Holders.RemoveAll([User](const TWeakObjectPtr<APlayerController>& Entry) { return !Entry.IsValid() || Entry.Get() == User; });
	UToTheMoonCharacterMovementComponent* Move = TTMGrabHandleLocal::GrabHandleMove(User);
	if (Move && Move->GetAnchorHandle() == this)
	{
		Move->ServerSetAnchorHandle(nullptr);
	}
	if (Removed > 0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s lets go of %s."), User ? *GetNameSafe(User->GetPawn()) : TEXT("?"), *GetName());
	}
}

void AGrabHandle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		for (const TWeakObjectPtr<APlayerController>& Entry : Holders)
		{
			UToTheMoonCharacterMovementComponent* Move = TTMGrabHandleLocal::GrabHandleMove(Entry.Get());
			if (Move && Move->GetAnchorHandle() == this)
			{
				Move->ServerSetAnchorHandle(nullptr);
			}
		}
	}
	Holders.Reset();
	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
