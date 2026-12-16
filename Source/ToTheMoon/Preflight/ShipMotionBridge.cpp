// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/ShipMotionBridge.h"
#include "Preflight/PreflightTypes.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

// physics-netcode builds these in parallel; use them once their headers are in the module
#if __has_include("Physics/CargoCrate.h")
	#include "Physics/CargoCrate.h"
	#define TTM_SHIPBRIDGE_HAS_CRATE 1
#else
	#define TTM_SHIPBRIDGE_HAS_CRATE 0
#endif

#if __has_include("Physics/ShipInteriorVolume.h")
	#include "Physics/ShipInteriorVolume.h"
	#define TTM_SHIPBRIDGE_HAS_VOLUME 1
#else
	#define TTM_SHIPBRIDGE_HAS_VOLUME 0
#endif

// Each call is checked with a requires-expression inside a template, so a function that is not there yet (or has a
// different signature) compiles to the fallback instead of breaking the build. The fallback logs once.
namespace TTMShipBridgeImpl
{
	/** Logs a fallback once per call site (Key must be a string literal). */
	void TTMShipBridgeWarnOnce(const TCHAR* Key, const FString& Message)
	{
		static TSet<FString> Warned;
		if (!Warned.Contains(Key))
		{
			Warned.Add(Key);
			UE_LOG(LogPreflight, Warning, TEXT("Ship motion bridge: %s"), *Message);
		}
	}

	// ---- Secure switch: compile-time on ACargoCrate ----

	template <typename TCrate>
	bool TTMShipBridgeCrateSetSecured(TCrate* Crate, bool bSecured)
	{
		if constexpr (requires(TCrate* C) { C->SetSecured(true); })
		{
			Crate->SetSecured(bSecured);
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TCrate>
	bool TTMShipBridgeCrateIsSecured(TCrate* Crate, bool& bOutSecured)
	{
		if constexpr (requires(TCrate* C) { static_cast<bool>(C->IsSecured()); })
		{
			bOutSecured = static_cast<bool>(Crate->IsSecured());
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TCrate>
	bool TTMShipBridgeCrateKick(TCrate* Crate, const FVector& DeltaV)
	{
		if constexpr (requires(TCrate* C, const FVector& D) { C->Kick(D); })
		{
			Crate->Kick(DeltaV);
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TCrate>
	constexpr bool TTMShipBridgeCrateHasSwitch()
	{
		return requires(TCrate* C) { C->SetSecured(true); static_cast<bool>(C->IsSecured()); };
	}

	// ---- Secure switch: reflection, for prop classes other than ACargoCrate ----

	bool TTMShipBridgeReflectSetSecured(AActor* Prop, bool bSecured)
	{
		UFunction* Function = Prop ? Prop->FindFunction(TEXT("SetSecured")) : nullptr;
		if (!Function || Function->NumParms != 1)
		{
			return false;
		}

		FBoolProperty* Param = CastField<FBoolProperty>(Function->PropertyLink);
		if (!Param || Param->HasAnyPropertyFlags(CPF_ReturnParm | CPF_OutParm))
		{
			return false;
		}

		TArray<uint8, TInlineAllocator<16>> Buffer;
		Buffer.SetNumZeroed(FMath::Max<int32>(Function->ParmsSize, 1));
		Param->SetPropertyValue_InContainer(Buffer.GetData(), bSecured);
		Prop->ProcessEvent(Function, Buffer.GetData());
		return true;
	}

	bool TTMShipBridgeReflectIsSecured(const AActor* Prop, bool& bOutSecured)
	{
		AActor* MutableProp = const_cast<AActor*>(Prop);
		UFunction* Function = MutableProp ? MutableProp->FindFunction(TEXT("IsSecured")) : nullptr;
		if (!Function || Function->NumParms != 1)
		{
			return false;
		}

		FBoolProperty* ReturnParam = CastField<FBoolProperty>(Function->PropertyLink);
		if (!ReturnParam || !ReturnParam->HasAnyPropertyFlags(CPF_ReturnParm))
		{
			return false;
		}

		TArray<uint8, TInlineAllocator<16>> Buffer;
		Buffer.SetNumZeroed(FMath::Max<int32>(Function->ParmsSize, 1));
		MutableProp->ProcessEvent(Function, Buffer.GetData());
		bOutSecured = ReturnParam->GetPropertyValue_InContainer(Buffer.GetData());
		return true;
	}

#if TTM_SHIPBRIDGE_HAS_VOLUME
	// ---- Ship interior volume ----

	template <typename TVolume>
	TVolume* TTMShipBridgeFindVolume(const UObject* WorldContextObject)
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
	bool TTMShipBridgeVolumeReset(TVolume* Volume)
	{
		if constexpr (requires(TVolume* V) { V->ResetMotion(); }) { Volume->ResetMotion(); return true; }
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeStartShake(TVolume* Volume, float Intensity, float DurationSeconds)
	{
		if constexpr (requires(TVolume* V, const FShipShakeParams& P) { V->StartLaunchShake(P); })
		{
			// Start from the shake tuned on the placed volume; only the roughness and length change here
			FShipShakeParams Params;
			if constexpr (requires(TVolume* V) { FShipShakeParams(V->GetLaunchShakeTuning()); })
			{
				Params = Volume->GetLaunchShakeTuning();
			}
			Params.Intensity *= Intensity;
			if (DurationSeconds > 0.0f)
			{
				Params.DurationSeconds = DurationSeconds;
			}
			Volume->StartLaunchShake(Params);
			return true;
		}
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeShakeSeconds(const TVolume* Volume, float& OutSeconds)
	{
		if constexpr (requires(const TVolume* V) { static_cast<float>(V->GetLaunchShakeTuning().DurationSeconds); })
		{
			OutSeconds = static_cast<float>(Volume->GetLaunchShakeTuning().DurationSeconds);
			return true;
		}
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeCameraJolt(TVolume* Volume, float Strength)
	{
		if constexpr (requires(TVolume* V) { V->PlayCameraJolt(1.0f); }) { Volume->PlayCameraJolt(Strength); return true; }
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeStopShake(TVolume* Volume)
	{
		if constexpr (requires(TVolume* V) { V->StopShake(); }) { Volume->StopShake(); return true; }
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeStartDraft(TVolume* Volume, const FVector& Centre, const FVector& Outward, bool bBurst)
	{
		if constexpr (requires(TVolume* V, const FVector& A) { V->StartDraft(A, A, true); }) { Volume->StartDraft(Centre, Outward, bBurst); return true; }
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeStopDraft(TVolume* Volume)
	{
		if constexpr (requires(TVolume* V) { V->StopDraft(); }) { Volume->StopDraft(); return true; }
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeKick(TVolume* Volume, AActor* Prop, const FVector& DeltaV)
	{
		if constexpr (requires(TVolume* V, AActor* A, const FVector& D) { V->KickActor(A, D); }) { Volume->KickActor(Prop, DeltaV); return true; }
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeContains(const TVolume* Volume, const FVector& Point, bool& bOutInside)
	{
		if constexpr (requires(const TVolume* V, const FVector& P) { static_cast<bool>(V->ContainsPoint(P)); }) { bOutInside = Volume->ContainsPoint(Point); return true; }
		else { return false; }
	}

	template <typename TVolume>
	bool TTMShipBridgeVolumeAft(const TVolume* Volume, FVector& OutAft)
	{
		if constexpr (requires(const TVolume* V) { FVector(V->GetAftDirection()); }) { OutAft = Volume->GetAftDirection(); return true; }
		else { return false; }
	}
#endif
}

namespace TTMShipMotionBridge
{
	using namespace TTMShipBridgeImpl;

	// ---------------------------------------------------------------------------------------------------------------
	// Secure switch

	void SetPropSecured(AActor* Prop, bool bSecured)
	{
		if (!Prop || !Prop->HasAuthority())
		{
			return;
		}

#if TTM_SHIPBRIDGE_HAS_CRATE
		if (ACargoCrate* Crate = Cast<ACargoCrate>(Prop))
		{
			if (TTMShipBridgeCrateSetSecured(Crate, bSecured))
			{
				return;
			}
		}
#endif

		if (TTMShipBridgeReflectSetSecured(Prop, bSecured))
		{
			return;
		}

		TTMShipBridgeWarnOnce(TEXT("SetSecured"), FString::Printf(
			TEXT("%s has no SetSecured(bool) yet (physics-netcode): straps, clamp and plug are bookkeeping only, nothing is physically locked."),
			*Prop->GetClass()->GetName()));
		UE_LOG(LogPreflight, Verbose, TEXT("SetPropSecured(%s, %s): fallback, not locked."), *Prop->GetName(), bSecured ? TEXT("true") : TEXT("false"));
	}

	bool IsPropSecured(const AActor* Prop)
	{
		if (!Prop)
		{
			return false;
		}

		bool bSecured = false;
#if TTM_SHIPBRIDGE_HAS_CRATE
		if (ACargoCrate* Crate = Cast<ACargoCrate>(const_cast<AActor*>(Prop)))
		{
			if (TTMShipBridgeCrateIsSecured(Crate, bSecured))
			{
				return bSecured;
			}
		}
#endif

		if (TTMShipBridgeReflectIsSecured(Prop, bSecured))
		{
			return bSecured;
		}
		return false;
	}

	void PopProp(AActor* Prop, const FVector& DeltaVelocityCmS)
	{
		UWorld* World = Prop ? Prop->GetWorld() : nullptr;
		if (!World || !Prop->HasAuthority())
		{
			return;
		}

		// Next tick: the secure switch may only turn simulation back on during this frame
		const TWeakObjectPtr<AActor> WeakProp(Prop);
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakProp, DeltaVelocityCmS]()
		{
			AActor* PoppedProp = WeakProp.Get();
#if TTM_SHIPBRIDGE_HAS_CRATE
			// The crate's own kick (clamped and logged by physics-netcode)
			if (ACargoCrate* Crate = Cast<ACargoCrate>(PoppedProp))
			{
				if (TTMShipBridgeImpl::TTMShipBridgeCrateKick(Crate, DeltaVelocityCmS))
				{
					UE_LOG(LogPreflight, Log, TEXT("%s popped out (%.0f cm/s)."), *Crate->GetName(), DeltaVelocityCmS.Size());
					return;
				}
			}
#endif
			UPrimitiveComponent* Body = PoppedProp ? Cast<UPrimitiveComponent>(PoppedProp->GetRootComponent()) : nullptr;
			if (Body && Body->IsSimulatingPhysics())
			{
				Body->AddImpulse(DeltaVelocityCmS, NAME_None, true);
				UE_LOG(LogPreflight, Log, TEXT("%s popped out (%.0f cm/s)."), *PoppedProp->GetName(), DeltaVelocityCmS.Size());
			}
			else if (PoppedProp)
			{
				UE_LOG(LogPreflight, Log, TEXT("%s did not pop out: its root body is not simulating physics."), *PoppedProp->GetName());
			}
		}));
	}

	// ---------------------------------------------------------------------------------------------------------------
	// Ship motion

	void ResetShipMotion(const UObject* WorldContextObject)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		if (AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject))
		{
			if (!TTMShipBridgeVolumeReset(Volume))
			{
				TTMShipBridgeWarnOnce(TEXT("ResetMotion"), TEXT("AShipInteriorVolume has no ResetMotion(); shake and draft are not reset on MissionStart."));
			}
		}
#else
		UE_LOG(LogPreflight, Verbose, TEXT("ResetShipMotion: no AShipInteriorVolume class yet (fallback)."));
#endif
	}

	void StartLaunchShake(const UObject* WorldContextObject, float Intensity, float DurationSeconds)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMShipBridgeVolumeStartShake(Volume, Intensity, DurationSeconds))
		{
			return;
		}
		TTMShipBridgeWarnOnce(TEXT("StartLaunchShake"), Volume ? TEXT("AShipInteriorVolume has no StartLaunchShake(FShipShakeParams).") : TEXT("no AShipInteriorVolume in the level: no launch shake."));
#else
		TTMShipBridgeWarnOnce(TEXT("StartLaunchShake"), TEXT("no AShipInteriorVolume class yet: no launch shake (fallback)."));
#endif
		UE_LOG(LogPreflight, Log, TEXT("Launch shake (fallback, not applied): intensity %.1f, %.1f s."), Intensity, DurationSeconds);
	}

	float GetLaunchShakeSeconds(const UObject* WorldContextObject, float FallbackSeconds)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		float Seconds = 0.0f;
		const AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMShipBridgeVolumeShakeSeconds(Volume, Seconds) && Seconds > 0.0f)
		{
			return Seconds;
		}
#endif
		return FallbackSeconds;
	}

	void PlayCameraJolt(const UObject* WorldContextObject, float Strength)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMShipBridgeVolumeCameraJolt(Volume, Strength))
		{
			return;
		}
#endif
		UE_LOG(LogPreflight, Log, TEXT("Camera jolt (fallback, not played): %.1f."), Strength);
	}

	void StopShake(const UObject* WorldContextObject)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		if (AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject))
		{
			TTMShipBridgeVolumeStopShake(Volume);
		}
#endif
	}

	void StartDraft(const UObject* WorldContextObject, const FVector& DoorwayCentre, const FVector& OutwardDir, bool bBurst)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMShipBridgeVolumeStartDraft(Volume, DoorwayCentre, OutwardDir, bBurst))
		{
			return;
		}
		TTMShipBridgeWarnOnce(TEXT("StartDraft"), Volume ? TEXT("AShipInteriorVolume has no StartDraft(FVector, FVector, bool).") : TEXT("no AShipInteriorVolume in the level: no draft."));
#else
		TTMShipBridgeWarnOnce(TEXT("StartDraft"), TEXT("no AShipInteriorVolume class yet: no draft (fallback)."));
#endif
		UE_LOG(LogPreflight, Log, TEXT("Draft (fallback, not applied): %s."), bBurst ? TEXT("burst") : TEXT("steady"));
	}

	void StopDraft(const UObject* WorldContextObject)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		if (AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject))
		{
			TTMShipBridgeVolumeStopDraft(Volume);
		}
#endif
	}

	void KickProp(const UObject* WorldContextObject, AActor* Prop, const FVector& DeltaVelocityCmS)
	{
		if (!Prop)
		{
			return;
		}

#if TTM_SHIPBRIDGE_HAS_VOLUME
		AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMShipBridgeVolumeKick(Volume, Prop, DeltaVelocityCmS))
		{
			return;
		}
#endif
		// Fallback: a plain velocity change on the root body (does not respect secured)
		PopProp(Prop, DeltaVelocityCmS);
	}

	bool IsPointInShip(const UObject* WorldContextObject, const FVector& WorldPoint, bool& bOutKnown)
	{
		bOutKnown = false;
#if TTM_SHIPBRIDGE_HAS_VOLUME
		bool bInside = false;
		const AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMShipBridgeVolumeContains(Volume, WorldPoint, bInside))
		{
			bOutKnown = true;
			return bInside;
		}
#endif
		return false;
	}

	FVector GetShipAftDirection(const UObject* WorldContextObject)
	{
#if TTM_SHIPBRIDGE_HAS_VOLUME
		FVector Aft = FVector::ZeroVector;
		const AShipInteriorVolume* Volume = TTMShipBridgeFindVolume<AShipInteriorVolume>(WorldContextObject);
		if (Volume && TTMShipBridgeVolumeAft(Volume, Aft))
		{
			return Aft.GetSafeNormal();
		}
#endif
		return FVector::ZeroVector;
	}

	// ---------------------------------------------------------------------------------------------------------------
	// For logs

	bool HasShipInteriorVolumeClass()
	{
		return TTM_SHIPBRIDGE_HAS_VOLUME != 0;
	}

	bool HasCrateSecureSwitch()
	{
#if TTM_SHIPBRIDGE_HAS_CRATE
		return TTMShipBridgeCrateHasSwitch<ACargoCrate>();
#else
		return false;
#endif
	}
}

#undef TTM_SHIPBRIDGE_HAS_CRATE
#undef TTM_SHIPBRIDGE_HAS_VOLUME
