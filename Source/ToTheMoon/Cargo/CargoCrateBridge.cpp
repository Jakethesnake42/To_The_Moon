// Copyright Epic Games, Inc. All Rights Reserved.

#include "Cargo/CargoCrateBridge.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"

// physics-netcode builds ACargoCrate and UGrabbableComponent in parallel; use them once their headers are in the module
#if __has_include("Physics/CargoCrate.h")
	#include "Physics/CargoCrate.h"
	#define TTM_CARGO_HAS_CRATE_CLASS 1
#else
	#define TTM_CARGO_HAS_CRATE_CLASS 0
#endif

#if __has_include("Physics/GrabbableComponent.h")
	#include "Physics/GrabbableComponent.h"
	#define TTM_CARGO_HAS_GRABBABLE 1
#else
	#define TTM_CARGO_HAS_GRABBABLE 0
#endif

namespace TTMCargoCrateBridge
{
	void ResetCrate(AActor* Crate, const FTransform& Transform)
	{
		if (!Crate || !Crate->HasAuthority())
		{
			return;
		}

#if TTM_CARGO_HAS_CRATE_CLASS
		if (ACargoCrate* CargoCrate = Cast<ACargoCrate>(Crate))
		{
			CargoCrate->ResetToTransform(Transform);
			return;
		}
#endif

		// Generic fallback: let go of it, stop the body and teleport it
#if TTM_CARGO_HAS_GRABBABLE
		if (UGrabbableComponent* Grabbable = Crate->FindComponentByClass<UGrabbableComponent>())
		{
			Grabbable->ReleaseAllHolders();
		}
#endif

		if (UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Crate->GetRootComponent()))
		{
			if (RootPrimitive->IsSimulatingPhysics())
			{
				RootPrimitive->SetPhysicsLinearVelocity(FVector::ZeroVector);
				RootPrimitive->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
		}
		Crate->SetActorTransform(Transform, false, nullptr, ETeleportType::ResetPhysics);
	}

	bool IsCrateHeld(const AActor* Crate)
	{
		if (!Crate)
		{
			return false;
		}

#if TTM_CARGO_HAS_CRATE_CLASS
		// Non-const cast: works whether or not IsHeld() is declared const
		if (ACargoCrate* CargoCrate = Cast<ACargoCrate>(const_cast<AActor*>(Crate)))
		{
			return CargoCrate->IsHeld();
		}
#endif

#if TTM_CARGO_HAS_GRABBABLE
		if (const UGrabbableComponent* Grabbable = Crate->FindComponentByClass<UGrabbableComponent>())
		{
			return Grabbable->IsHeld();
		}
#endif

		return false;
	}

	bool UsesCargoCrateClass()
	{
		return TTM_CARGO_HAS_CRATE_CLASS != 0;
	}
}

#undef TTM_CARGO_HAS_CRATE_CLASS
#undef TTM_CARGO_HAS_GRABBABLE
