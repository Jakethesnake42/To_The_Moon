// Copyright Epic Games, Inc. All Rights Reserved.

#include "Refuel/RefuelBridge.h"
#include "Refuel/RefuelTypes.h"
#include "Cargo/CargoCrateBridge.h"
#include "Preflight/ShipMotionBridge.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"

// physics-netcode builds these in parallel (stage 5b); use them once their headers are in the module
#if __has_include("Physics/HoseTetherComponent.h")
	#include "Physics/HoseTetherComponent.h"
	#define TTM_REFUELBRIDGE_HAS_TETHER 1
#else
	#define TTM_REFUELBRIDGE_HAS_TETHER 0
#endif

#if __has_include("Physics/CargoCrate.h")
	#include "Physics/CargoCrate.h"
	#define TTM_REFUELBRIDGE_HAS_CRATE 1
#else
	#define TTM_REFUELBRIDGE_HAS_CRATE 0
#endif

#if __has_include("Physics/GrabbableComponent.h")
	#include "Physics/GrabbableComponent.h"
	#define TTM_REFUELBRIDGE_HAS_GRABBABLE 1
#else
	#define TTM_REFUELBRIDGE_HAS_GRABBABLE 0
#endif

// Each call goes through a template taking the physics class as a parameter, with a requires-expression inside: a
// function that is not there (or has another signature) compiles to the fallback instead of breaking the build (an
// if constexpr outside a template would still compile the dead branch). Prove the real path once with a temporary
// static_assert on the TTMRefuelBridge*Has* helpers (Docs/Gotchas.md).
namespace TTMRefuelBridgeImpl
{
	void TTMRefuelBridgeWarnOnce(const TCHAR* Key, const FString& Message)
	{
		static TSet<FString> Warned;
		if (!Warned.Contains(Key))
		{
			Warned.Add(Key);
			UE_LOG(LogRefuel, Warning, TEXT("Refuel bridge: %s"), *Message);
		}
	}

	// ---- Tether ----

	template <typename TTether>
	constexpr bool TTMRefuelBridgeTetherHasApi()
	{
		return requires(TTether* T, const TTether* CT, AActor* A)
		{
			T->SetTetheredActor(A);
			static_cast<float>(CT->GetMaxLengthCm());
			static_cast<float>(CT->GetDistanceCm());
			static_cast<bool>(CT->IsTaut());
		};
	}

	template <typename TTether>
	bool TTMRefuelBridgeTetherSet(USceneComponent* Component, AActor* Prop)
	{
		if constexpr (TTMRefuelBridgeTetherHasApi<TTether>())
		{
			if (TTether* Tether = Cast<TTether>(Component))
			{
				Tether->SetTetheredActor(Prop);
				return true;
			}
		}
		return false;
	}

	template <typename TTether>
	bool TTMRefuelBridgeTetherSetLength(USceneComponent* Component, float LengthCm)
	{
		// physics-netcode (2eeeb00): a longer hose always applies; a shorter one only when the nozzle isn't held and its end
		// is inside the new length (false = left alone; the next refuel open tries again)
		if constexpr (requires(TTether* T) { static_cast<bool>(T->SetHoseLengthAtRest(1.0f)); })
		{
			if (TTether* Tether = Cast<TTether>(Component))
			{
				return static_cast<bool>(Tether->SetHoseLengthAtRest(LengthCm));
			}
		}
		return false;
	}

	/** Reads length (0), distance (1) or taut (2) as a float. */
	template <typename TTether>
	bool TTMRefuelBridgeTetherRead(const USceneComponent* Component, int32 What, float& OutValue)
	{
		if constexpr (TTMRefuelBridgeTetherHasApi<TTether>())
		{
			if (const TTether* Tether = Cast<TTether>(Component))
			{
				OutValue = What == 0 ? static_cast<float>(Tether->GetMaxLengthCm())
					: What == 1 ? static_cast<float>(Tether->GetDistanceCm())
					: (static_cast<bool>(Tether->IsTaut()) ? 1.0f : 0.0f);
				return true;
			}
		}
		return false;
	}

	// ---- Crate lock rules ----

	template <typename TCrate>
	constexpr bool TTMRefuelBridgeCrateHasGrabLock()
	{
		return requires(TCrate* C, const FString& S) { C->SetGrabReleasesLock(true); C->SetSecuredGrabRefusal(S); };
	}

	template <typename TCrate>
	constexpr bool TTMRefuelBridgeCrateHasGrabbedDelegate()
	{
		return requires(TCrate* C, UObject* L) { C->OnGrabbedFromSecured.AddWeakLambda(L, [](TCrate*, APawn*) {}); };
	}

	template <typename TCrate>
	constexpr bool TTMRefuelBridgeCrateHasSecureAt()
	{
		return requires(TCrate* C, const FTransform& X) { C->SecureAt(X); };
	}

	template <typename TCrate>
	constexpr bool TTMRefuelBridgeCrateHasTakeOut()
	{
		return requires(TCrate* C) { C->TakeOutOfHands(); };
	}

	template <typename TCrate>
	bool TTMRefuelBridgeCrateSetGrabLock(AActor* Prop, bool bGrabReleasesLock, const FString& Refusal)
	{
		if constexpr (TTMRefuelBridgeCrateHasGrabLock<TCrate>())
		{
			if (TCrate* Crate = Cast<TCrate>(Prop))
			{
				Crate->SetSecuredGrabRefusal(Refusal);
				Crate->SetGrabReleasesLock(bGrabReleasesLock);
				return true;
			}
		}
		return false;
	}

	template <typename TCrate>
	bool TTMRefuelBridgeCrateBindGrabbed(AActor* Prop, UObject* Listener, TFunction<void(APawn*)> Callback)
	{
		if constexpr (TTMRefuelBridgeCrateHasGrabbedDelegate<TCrate>())
		{
			if (TCrate* Crate = Cast<TCrate>(Prop))
			{
				Crate->OnGrabbedFromSecured.AddWeakLambda(Listener, [Callback](TCrate*, APawn* Grabber)
				{
					Callback(Grabber);
				});
				return true;
			}
		}
		return false;
	}

	template <typename TCrate>
	bool TTMRefuelBridgeCrateSecureAt(AActor* Prop, const FTransform& Transform)
	{
		if constexpr (TTMRefuelBridgeCrateHasSecureAt<TCrate>())
		{
			if (TCrate* Crate = Cast<TCrate>(Prop))
			{
				Crate->SecureAt(Transform);
				return true;
			}
		}
		return false;
	}

	template <typename TCrate>
	bool TTMRefuelBridgeCrateTakeOut(AActor* Prop)
	{
		if constexpr (TTMRefuelBridgeCrateHasTakeOut<TCrate>())
		{
			if (TCrate* Crate = Cast<TCrate>(Prop))
			{
				Crate->TakeOutOfHands();
				return true;
			}
		}
		return false;
	}

	// ---- Held aim ----

	template <typename TGrabbable>
	constexpr bool TTMRefuelBridgeGrabbableHasAim()
	{
		return requires(TGrabbable* G, const FVector& V) { G->SetAimAlongView(true, V, V); };
	}

	template <typename TGrabbable>
	bool TTMRefuelBridgeGrabbableSetAim(AActor* Prop, bool bEnable, const FVector& Axis, const FVector& Up)
	{
		if constexpr (TTMRefuelBridgeGrabbableHasAim<TGrabbable>())
		{
			if (TGrabbable* Grabbable = Prop ? Prop->FindComponentByClass<TGrabbable>() : nullptr)
			{
				Grabbable->SetAimAlongView(bEnable, Axis, Up);
				return true;
			}
		}
		return false;
	}
}

USceneComponent* TTMRefuelBridge::CreateHoseTether(AActor* Owner, USceneComponent* Parent)
{
#if TTM_REFUELBRIDGE_HAS_TETHER
	if (!Owner)
	{
		return nullptr;
	}
	UHoseTetherComponent* Tether = Owner->CreateDefaultSubobject<UHoseTetherComponent>(TEXT("HoseTether"));
	if (Tether && Parent)
	{
		Tether->SetupAttachment(Parent);
	}
	return Tether;
#else
	return nullptr;
#endif
}

void TTMRefuelBridge::SetHoseTetheredActor(USceneComponent* Tether, AActor* Prop)
{
#if TTM_REFUELBRIDGE_HAS_TETHER
	if (TTMRefuelBridgeImpl::TTMRefuelBridgeTetherSet<UHoseTetherComponent>(Tether, Prop))
	{
		return;
	}
#endif
	TTMRefuelBridgeImpl::TTMRefuelBridgeWarnOnce(TEXT("Tether"), TEXT("no hose tether (fallback: the nozzle is not held to the pump, no hose is drawn)."));
}

bool TTMRefuelBridge::SetHoseLengthCm(USceneComponent* Tether, float LengthCm)
{
#if TTM_REFUELBRIDGE_HAS_TETHER
	if (TTMRefuelBridgeImpl::TTMRefuelBridgeTetherSetLength<UHoseTetherComponent>(Tether, LengthCm))
	{
		return true;
	}
#endif
	TTMRefuelBridgeImpl::TTMRefuelBridgeWarnOnce(TEXT("TetherLength"), TEXT("no hose tether length setter (the Long-Reach hose keeps the as-built length)."));
	return false;
}

namespace TTMRefuelBridgeImpl
{
	float TTMRefuelBridgeReadTether(const USceneComponent* Tether, int32 What)
	{
		float Value = 0.0f;
#if TTM_REFUELBRIDGE_HAS_TETHER
		TTMRefuelBridgeTetherRead<UHoseTetherComponent>(Tether, What, Value);
#endif
		return Value;
	}
}

float TTMRefuelBridge::GetHoseLengthCm(const USceneComponent* Tether)
{
	return TTMRefuelBridgeImpl::TTMRefuelBridgeReadTether(Tether, 0);
}

float TTMRefuelBridge::GetHoseDistanceCm(const USceneComponent* Tether)
{
	return TTMRefuelBridgeImpl::TTMRefuelBridgeReadTether(Tether, 1);
}

bool TTMRefuelBridge::IsHoseTaut(const USceneComponent* Tether)
{
	return TTMRefuelBridgeImpl::TTMRefuelBridgeReadTether(Tether, 2) > 0.5f;
}

bool TTMRefuelBridge::HasGrabReleasesLock()
{
#if TTM_REFUELBRIDGE_HAS_CRATE
	return TTMRefuelBridgeImpl::TTMRefuelBridgeCrateHasGrabLock<ACargoCrate>();
#else
	return false;
#endif
}

void TTMRefuelBridge::SetGrabReleasesLock(AActor* Prop, bool bGrabReleasesLock, const FString& Refusal)
{
#if TTM_REFUELBRIDGE_HAS_CRATE
	if (TTMRefuelBridgeImpl::TTMRefuelBridgeCrateSetGrabLock<ACargoCrate>(Prop, bGrabReleasesLock, Refusal))
	{
		return;
	}
#endif
	TTMRefuelBridgeImpl::TTMRefuelBridgeWarnOnce(TEXT("GrabLock"), TEXT("no grab-releases-lock (fallback: the nozzle is unlocked while the refuel is open)."));
}

void TTMRefuelBridge::BindGrabbedFromSecured(AActor* Prop, UObject* Listener, TFunction<void(APawn* Grabber)> Callback)
{
#if TTM_REFUELBRIDGE_HAS_CRATE
	if (TTMRefuelBridgeImpl::TTMRefuelBridgeCrateBindGrabbed<ACargoCrate>(Prop, Listener, Callback))
	{
		return;
	}
#endif
	TTMRefuelBridgeImpl::TTMRefuelBridgeWarnOnce(TEXT("GrabbedDelegate"), TEXT("no OnGrabbedFromSecured (fallback: the refuel notices the nozzle leaving its lock by polling)."));
}

void TTMRefuelBridge::SecureAt(AActor* Prop, const FTransform& Transform)
{
	if (!Prop)
	{
		return;
	}
#if TTM_REFUELBRIDGE_HAS_CRATE
	if (TTMRefuelBridgeImpl::TTMRefuelBridgeCrateSecureAt<ACargoCrate>(Prop, Transform))
	{
		return;
	}
#endif
	// Fallback: out of anyone's hands and teleported, then locked
	TTMCargoCrateBridge::ResetCrate(Prop, Transform);
	TTMShipMotionBridge::SetPropSecured(Prop, true);
}

void TTMRefuelBridge::TakeOutOfHands(AActor* Prop)
{
	if (!Prop)
	{
		return;
	}
#if TTM_REFUELBRIDGE_HAS_CRATE
	if (TTMRefuelBridgeImpl::TTMRefuelBridgeCrateTakeOut<ACargoCrate>(Prop))
	{
		return;
	}
#endif
	if (TTMCargoCrateBridge::IsCrateHeld(Prop))
	{
		TTMCargoCrateBridge::ResetCrate(Prop, Prop->GetActorTransform());
	}
}

void TTMRefuelBridge::SetAimAlongView(AActor* Prop, bool bEnable, const FVector& LocalAxis, const FVector& LocalUp)
{
#if TTM_REFUELBRIDGE_HAS_GRABBABLE
	if (TTMRefuelBridgeImpl::TTMRefuelBridgeGrabbableSetAim<UGrabbableComponent>(Prop, bEnable, LocalAxis, LocalUp))
	{
		return;
	}
#endif
	TTMRefuelBridgeImpl::TTMRefuelBridgeWarnOnce(TEXT("Aim"), TEXT("no held aim (fallback: the nozzle keeps the normal hold; aim by turning it)."));
}

FString TTMRefuelBridge::DescribeApis()
{
	bool bTether = false;
	bool bGrabLock = false;
	bool bSecureAt = false;
	bool bAim = false;
#if TTM_REFUELBRIDGE_HAS_TETHER
	bTether = TTMRefuelBridgeImpl::TTMRefuelBridgeTetherHasApi<UHoseTetherComponent>();
#endif
#if TTM_REFUELBRIDGE_HAS_CRATE
	bGrabLock = TTMRefuelBridgeImpl::TTMRefuelBridgeCrateHasGrabLock<ACargoCrate>() && TTMRefuelBridgeImpl::TTMRefuelBridgeCrateHasGrabbedDelegate<ACargoCrate>();
	bSecureAt = TTMRefuelBridgeImpl::TTMRefuelBridgeCrateHasSecureAt<ACargoCrate>() && TTMRefuelBridgeImpl::TTMRefuelBridgeCrateHasTakeOut<ACargoCrate>();
#endif
#if TTM_REFUELBRIDGE_HAS_GRABBABLE
	bAim = TTMRefuelBridgeImpl::TTMRefuelBridgeGrabbableHasAim<UGrabbableComponent>();
#endif
	const auto Name = [](bool bReal) { return bReal ? TEXT("physics-netcode API") : TEXT("fallback"); };
	return FString::Printf(TEXT("tether: %s | grab lock: %s | secure at: %s | aim: %s"), Name(bTether), Name(bGrabLock), Name(bSecureAt), Name(bAim));
}
