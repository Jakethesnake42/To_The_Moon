// Copyright Epic Games, Inc. All Rights Reserved.

#include "Arrival/ArrivalMotionBridge.h"
#include "Arrival/ArrivalTypes.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

// physics-netcode builds the docking brake, KickAllLoose and the hard impact event in parallel; each call below
// compiles to the real API once it is in the module, else to a logging fallback
#if __has_include("Physics/CargoCrate.h")
	#include "Physics/CargoCrate.h"
	#define TTM_ARRIVALBRIDGE_HAS_CRATE 1
#else
	#define TTM_ARRIVALBRIDGE_HAS_CRATE 0
#endif

#if __has_include("Physics/ShipInteriorVolume.h")
	#include "Physics/ShipInteriorVolume.h"
	#define TTM_ARRIVALBRIDGE_HAS_VOLUME 1
#else
	#define TTM_ARRIVALBRIDGE_HAS_VOLUME 0
#endif

namespace TTMArrivalBridgeImpl
{
	/** Logs a fallback once per call site (Key must be a string literal). */
	void TTMArrivalBridgeWarnOnce(const TCHAR* Key, const FString& Message)
	{
		static TSet<FString> Warned;
		if (!Warned.Contains(Key))
		{
			Warned.Add(Key);
			UE_LOG(LogArrival, Warning, TEXT("Arrival motion bridge: %s"), *Message);
		}
	}

	/** Stand-in callable for the requires-expression that checks the hard impact delegate can take a lambda. */
	struct FTTMArrivalImpactProbe
	{
		template <typename TCrate>
		void operator()(TCrate*, float) const {}
	};

#if TTM_ARRIVALBRIDGE_HAS_VOLUME
	template <typename TVolume>
	TVolume* TTMArrivalBridgeFindVolume(const UObject* WorldContextObject)
	{
		if constexpr (requires(const UObject* Context) { TVolume::Get(Context); })
		{
			return TVolume::Get(WorldContextObject);
		}
		else
		{
			UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
			if (World)
			{
				for (TActorIterator<TVolume> It(World); It; ++It)
				{
					return *It;
				}
			}
			return nullptr;
		}
	}

	template <typename TVolume>
	constexpr bool TTMArrivalBridgeVolumeHasBrake()
	{
		return requires(TVolume* V, const FShipShakeParams& P) { V->StartDockingBrake(P); };
	}

	template <typename TVolume>
	bool TTMArrivalBridgeVolumeStartBrake(TVolume* Volume, float DurationSeconds, float FallbackAccelG)
	{
		if constexpr (requires(TVolume* V, const FShipShakeParams& P) { V->StartDockingBrake(P); })
		{
			// The brake tuned on the placed volume if it has one; else the launch tuning with the push set from our tuning
			FShipShakeParams Params;
			if constexpr (requires(const TVolume* V) { FShipShakeParams(V->GetDockingBrakeTuning()); })
			{
				Params = Volume->GetDockingBrakeTuning();
			}
			else if constexpr (requires(const TVolume* V) { FShipShakeParams(V->GetLaunchShakeTuning()); })
			{
				Params = Volume->GetLaunchShakeTuning();
				Params.AftAccelG = FallbackAccelG;
			}
			if (DurationSeconds > 0.0f)
			{
				Params.DurationSeconds = DurationSeconds;
			}
			Volume->StartDockingBrake(Params);
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TVolume>
	bool TTMArrivalBridgeVolumeStopBrake(TVolume* Volume)
	{
		if constexpr (requires(TVolume* V) { V->StopDockingBrake(); })
		{
			Volume->StopDockingBrake();
			return true;
		}
		else if constexpr (requires(TVolume* V) { V->StopShake(); })
		{
			Volume->StopShake();
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TVolume>
	constexpr bool TTMArrivalBridgeVolumeHasKickAll()
	{
		return requires(TVolume* V, const FVector& D) { V->KickAllLoose(D, 1.0f); };
	}

	template <typename TVolume>
	bool TTMArrivalBridgeVolumeKickAll(TVolume* Volume, const FVector& DeltaV, float Spread)
	{
		if constexpr (requires(TVolume* V, const FVector& D) { V->KickAllLoose(D, 1.0f); })
		{
			Volume->KickAllLoose(DeltaV, Spread);
			return true;
		}
		else
		{
			return false;
		}
	}

	/** Fallback clunk: the volume's loose bodies, one KickActor each (no held scale). Returns the count, -1 if impossible. */
	template <typename TVolume>
	int32 TTMArrivalBridgeVolumeKickEach(TVolume* Volume, const FVector& DeltaV, float Spread)
	{
		if constexpr (requires(const TVolume* V, TArray<UPrimitiveComponent*>& Out, AActor* A, const FVector& D) { V->GatherLooseBodies(Out); const_cast<TVolume*>(V)->KickActor(A, D); })
		{
			TArray<UPrimitiveComponent*> Bodies;
			Volume->GatherLooseBodies(Bodies);
			int32 Count = 0;
			for (UPrimitiveComponent* Body : Bodies)
			{
				AActor* Owner = Body ? Body->GetOwner() : nullptr;
				if (!Owner)
				{
					continue;
				}
				const FVector Jitter = Spread > 0.0f ? FMath::VRand() * FMath::FRandRange(0.0f, Spread) * FVector(1.0f, 1.0f, 0.25f) : FVector::ZeroVector;
				Volume->KickActor(Owner, DeltaV + Jitter);
				++Count;
			}
			return Count;
		}
		else
		{
			return -1;
		}
	}
#endif

#if TTM_ARRIVALBRIDGE_HAS_CRATE
	template <typename TCrate>
	constexpr bool TTMArrivalBridgeCrateHasImpact()
	{
		return requires(TCrate* C, UObject* L) { C->OnHardImpact.Broadcast(C, 1.0f); C->OnHardImpact.AddWeakLambda(L, FTTMArrivalImpactProbe()); };
	}

	template <typename TCrate>
	bool TTMArrivalBridgeCrateBindImpact(TCrate* Crate, UObject* Listener, TFunction<void(float)> Callback)
	{
		// The signature is checked through Broadcast (crate pointer, speed); a native delegate is needed for the lambda
		if constexpr (requires(TCrate* C, UObject* L) { C->OnHardImpact.Broadcast(C, 1.0f); C->OnHardImpact.AddWeakLambda(L, FTTMArrivalImpactProbe()); })
		{
			Crate->OnHardImpact.AddWeakLambda(Listener, [Callback = MoveTemp(Callback)](TCrate* /*ImpactCrate*/, float ImpactSpeedCmS)
			{
				if (Callback)
				{
					Callback(ImpactSpeedCmS);
				}
			});
			return true;
		}
		else
		{
			return false;
		}
	}
#endif
}

namespace TTMArrivalMotionBridge
{
	using namespace TTMArrivalBridgeImpl;

	bool StartDockingBrake(const UObject* WorldContextObject, float DurationSeconds, float FallbackAccelG)
	{
#if TTM_ARRIVALBRIDGE_HAS_VOLUME
		AShipInteriorVolume* Volume = TTMArrivalBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMArrivalBridgeVolumeStartBrake(Volume, DurationSeconds, FallbackAccelG))
		{
			return true;
		}
		TTMArrivalBridgeWarnOnce(TEXT("StartDockingBrake"), Volume
			? TEXT("AShipInteriorVolume has no StartDockingBrake(FShipShakeParams) yet (physics-netcode): no docking brake, nothing slides to the nose.")
			: TEXT("no AShipInteriorVolume in the level: no docking brake."));
#else
		TTMArrivalBridgeWarnOnce(TEXT("StartDockingBrake"), TEXT("no AShipInteriorVolume class: no docking brake (fallback)."));
#endif
		UE_LOG(LogArrival, Log, TEXT("Docking brake (fallback, not applied): %.1f s toward the nose."), DurationSeconds);
		return false;
	}

	void StopDockingBrake(const UObject* WorldContextObject)
	{
#if TTM_ARRIVALBRIDGE_HAS_VOLUME
		if (AShipInteriorVolume* Volume = TTMArrivalBridgeFindVolume<AShipInteriorVolume>(WorldContextObject))
		{
			TTMArrivalBridgeVolumeStopBrake(Volume);
		}
#endif
	}

	int32 KickAllLoose(const UObject* WorldContextObject, const FVector& DeltaVelocityCmS, float RandomSpreadCmS)
	{
#if TTM_ARRIVALBRIDGE_HAS_VOLUME
		AShipInteriorVolume* Volume = TTMArrivalBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (!Volume)
		{
			TTMArrivalBridgeWarnOnce(TEXT("KickAllLoose"), TEXT("no AShipInteriorVolume in the level: no clamp clunk kick."));
			return 0;
		}
		if (TTMArrivalBridgeVolumeKickAll(Volume, DeltaVelocityCmS, RandomSpreadCmS))
		{
			return -1;
		}

		TTMArrivalBridgeWarnOnce(TEXT("KickAllLoose"), TEXT("AShipInteriorVolume has no KickAllLoose(FVector, float) yet (physics-netcode): the clunk kicks each loose body with KickActor (held crates get the full kick)."));
		const int32 Kicked = TTMArrivalBridgeVolumeKickEach(Volume, DeltaVelocityCmS, RandomSpreadCmS);
		return FMath::Max(0, Kicked);
#else
		TTMArrivalBridgeWarnOnce(TEXT("KickAllLoose"), TEXT("no AShipInteriorVolume class: no clamp clunk kick (fallback)."));
		return 0;
#endif
	}

	bool BindCrateHardImpact(AActor* Crate, UObject* Listener, TFunction<void(float)> Callback)
	{
		if (!Crate || !Listener)
		{
			return false;
		}

#if TTM_ARRIVALBRIDGE_HAS_CRATE
		if (ACargoCrate* CargoCrate = Cast<ACargoCrate>(Crate))
		{
			if (TTMArrivalBridgeCrateBindImpact(CargoCrate, Listener, MoveTemp(Callback)))
			{
				return true;
			}
			TTMArrivalBridgeWarnOnce(TEXT("OnHardImpact"), TEXT("ACargoCrate has no OnHardImpact(ACargoCrate*, float) event yet (physics-netcode): crates are never dented by physics; CrateDamage still works."));
			return false;
		}
#endif
		UE_LOG(LogArrival, Verbose, TEXT("%s is not an ACargoCrate: no hard impact event."), *Crate->GetName());
		return false;
	}

	bool HasDockingBrake()
	{
#if TTM_ARRIVALBRIDGE_HAS_VOLUME
		return TTMArrivalBridgeVolumeHasBrake<AShipInteriorVolume>();
#else
		return false;
#endif
	}

	bool HasKickAllLoose()
	{
#if TTM_ARRIVALBRIDGE_HAS_VOLUME
		return TTMArrivalBridgeVolumeHasKickAll<AShipInteriorVolume>();
#else
		return false;
#endif
	}

	bool HasCrateHardImpactEvent()
	{
#if TTM_ARRIVALBRIDGE_HAS_CRATE
		return TTMArrivalBridgeCrateHasImpact<ACargoCrate>();
#else
		return false;
#endif
	}
}

#undef TTM_ARRIVALBRIDGE_HAS_CRATE
#undef TTM_ARRIVALBRIDGE_HAS_VOLUME
