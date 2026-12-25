// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/SpectatorRelevancy.h"
#include "Physics/CargoPhysicsLog.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace TTMSpectatorRelevancyLocal
{
	/** Where a watcher of Target looks from (world): a pawn's eyes, a camera actor's camera, else the actor itself. */
	void SpectatorViewOf(const AActor* Target, FVector& OutLocation, FRotator& OutRotation)
	{
		if (const APawn* Pawn = Cast<APawn>(Target))
		{
			Pawn->GetActorEyesViewPoint(OutLocation, OutRotation);
			return;
		}
		if (const UCameraComponent* Camera = Target->FindComponentByClass<UCameraComponent>())
		{
			OutLocation = Camera->GetComponentLocation();
			OutRotation = Camera->GetComponentRotation();
			return;
		}
		OutLocation = Target->GetActorLocation();
		OutRotation = Target->GetActorRotation();
	}
}

bool UTTMSpectatorRelevancySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

TStatId UTTMSpectatorRelevancySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTTMSpectatorRelevancySubsystem, STATGROUP_Tickables);
}

void UTTMSpectatorRelevancySubsystem::Tick(float DeltaTime)
{
	using namespace TTMSpectatorRelevancyLocal;
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || World->GetNetMode() == NM_Standalone)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || PC->IsLocalController() || PC->GetPawn() || !PC->PlayerCameraManager)
		{
			if (PC && Followed.Remove(PC) > 0)
			{
				UE_LOG(LogCargoPhysics, Log, TEXT("[Spectate] %s has a pawn again: relevancy from its own camera."), *GetNameSafe(PC));
			}
			continue;
		}
		AActor* Target = PC->GetViewTarget();
		if (!Target || Target == PC || !Target->GetWorld())
		{
			continue;
		}
		FVector Location;
		FRotator Rotation;
		SpectatorViewOf(Target, Location, Rotation);

		FMinimalViewInfo View = PC->PlayerCameraManager->GetCameraCacheView();
		View.Location = Location;
		View.Rotation = Rotation;
		PC->PlayerCameraManager->FillCameraCache(View);
		// The Spectating state reads this instead of the cache (APlayerController::GetPlayerViewPoint on the server)
		PC->LastSpectatorSyncLocation = Location;
		PC->LastSpectatorSyncRotation = Rotation;

		TWeakObjectPtr<AActor>& Was = Followed.FindOrAdd(PC);
		if (Was.Get() != Target)
		{
			Was = Target;
			UE_LOG(LogCargoPhysics, Log, TEXT("[Spectate] %s (no pawn) watches %s: relevancy from %s."), *GetNameSafe(PC), *GetNameSafe(Target),
				*Location.ToCompactString());
		}
	}
}

bool UTTMSpectatorRelevancySubsystem::GetServerViewPoint(const APlayerController* PC, FVector& OutLocation, FRotator& OutRotation)
{
	if (!PC)
	{
		return false;
	}
	PC->GetPlayerViewPoint(OutLocation, OutRotation);
	return true;
}
