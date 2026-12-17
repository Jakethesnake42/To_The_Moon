// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerMotionBridge.h"
#include "Passengers/PassengerTypes.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// physics-netcode builds the passenger carry mode, the ship motion event and the passenger launch in parallel (stage
// 7c); each call below compiles to the real API once it is in the module, else to a logging fallback
#if __has_include("Physics/PassengerPhysicsTypes.h")
	#include "Physics/PassengerPhysicsTypes.h"
	#define TTM_PAXBRIDGE_HAS_TYPES 1
#else
	#define TTM_PAXBRIDGE_HAS_TYPES 0
#endif

#if __has_include("Physics/PassengerPhysics.h")
	#include "Physics/PassengerPhysics.h"
	#define TTM_PAXBRIDGE_HAS_LAUNCH 1
#else
	#define TTM_PAXBRIDGE_HAS_LAUNCH 0
#endif

namespace TTMPaxBridgeImpl
{
	using TTMPassengerMotionBridge::EPaxCarryMode;
	using TTMPassengerMotionBridge::EPaxImpulseKind;

	/** Logs a fallback once per call site (Key must be a string literal). */
	void TTMPaxBridgeWarnOnce(const TCHAR* Key, const FString& Message)
	{
		static TSet<FString> Warned;
		if (!Warned.Contains(Key))
		{
			Warned.Add(Key);
			UE_LOG(LogPassengers, Warning, TEXT("Passenger motion bridge: %s"), *Message);
		}
	}

	/** Stand-in callable for the requires-expression that checks the motion event takes a lambda. */
	struct FTTMPaxImpulseProbe
	{
		template <typename TKind, typename TDirection, typename TStrength>
		void operator()(TKind, TDirection, TStrength) const {}
	};

#if TTM_PAXBRIDGE_HAS_TYPES
	template <typename TMove>
	constexpr bool TTMPaxBridgeMoveHasCarryMode()
	{
		return requires(TMove* M) { M->SetPassengerCarryMode(ETTMPassengerCarryMode::None); };
	}

	template <typename TMove>
	bool TTMPaxBridgeSetCarryMode(TMove* Move, EPaxCarryMode Mode)
	{
		if constexpr (requires(TMove* M) { M->SetPassengerCarryMode(ETTMPassengerCarryMode::None); })
		{
			Move->SetPassengerCarryMode(static_cast<ETTMPassengerCarryMode>(static_cast<uint8>(Mode)));
			return true;
		}
		else
		{
			return false;
		}
	}
#else
	template <typename TMove>
	constexpr bool TTMPaxBridgeMoveHasCarryMode()
	{
		return false;
	}

	template <typename TMove>
	bool TTMPaxBridgeSetCarryMode(TMove*, EPaxCarryMode)
	{
		return false;
	}
#endif

	template <typename TVolume>
	constexpr bool TTMPaxBridgeVolumeHasImpulse()
	{
		return requires(TVolume* V, UObject* L) { V->OnShipMotionImpulse.AddWeakLambda(L, FTTMPaxImpulseProbe{}); };
	}

	template <typename TVolume>
	bool TTMPaxBridgeBindImpulse(TVolume* Volume, UObject* Listener, TFunction<void(EPaxImpulseKind, const FVector&, float)> Callback)
	{
		if constexpr (requires(TVolume* V, UObject* L) { V->OnShipMotionImpulse.AddWeakLambda(L, FTTMPaxImpulseProbe{}); })
		{
			Volume->OnShipMotionImpulse.AddWeakLambda(Listener, [Callback](auto Kind, auto Direction, auto Strength)
			{
				Callback(static_cast<EPaxImpulseKind>(static_cast<uint8>(Kind)), FVector(Direction), static_cast<float>(Strength));
			});
			return true;
		}
		else
		{
			return false;
		}
	}

#if TTM_PAXBRIDGE_HAS_LAUNCH
	template <typename TPhysics>
	constexpr bool TTMPaxBridgeHasLaunch()
	{
		return requires(ACharacter* C, FVector V, bool K) { TPhysics::LaunchCharacter(C, V, K); };
	}

	template <typename TPhysics>
	bool TTMPaxBridgeSuggest(EPaxImpulseKind Kind, const FVector& Direction, float Strength, bool bFromSeat, FVector& OutVelocity)
	{
		if constexpr (requires(FVector D, float S, bool B, FVector& Out) { Out = TPhysics::GetSuggestedReactionVelocity(EShipMotionImpulseKind::Kick, D, S, B); })
		{
			OutVelocity = TPhysics::GetSuggestedReactionVelocity(static_cast<EShipMotionImpulseKind>(static_cast<uint8>(Kind)), Direction, Strength, bFromSeat);
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TPhysics>
	bool TTMPaxBridgeLaunch(ACharacter* Passenger, const FVector& Velocity, bool bKnockDown)
	{
		if constexpr (requires(ACharacter* C, FVector V, bool K) { TPhysics::LaunchCharacter(C, V, K); })
		{
			TPhysics::LaunchCharacter(Passenger, Velocity, bKnockDown);
			return true;
		}
		else
		{
			return false;
		}
	}
#endif
}

namespace TTMPassengerMotionBridge
{
	bool SetCrewCarryMode(ACharacter* Crew, EPaxCarryMode Mode)
	{
		UToTheMoonCharacterMovementComponent* Move = Crew ? Cast<UToTheMoonCharacterMovementComponent>(Crew->GetCharacterMovement()) : nullptr;
		if (!Move)
		{
			return false;
		}

		if (TTMPaxBridgeImpl::TTMPaxBridgeSetCarryMode<UToTheMoonCharacterMovementComponent>(Move, Mode))
		{
			return true;
		}

		TTMPaxBridgeImpl::TTMPaxBridgeWarnOnce(TEXT("CarryMode"),
			TEXT("UToTheMoonCharacterMovementComponent::SetPassengerCarryMode not found: leading and carrying passengers do not slow the crew (fallback)."));
		return false;
	}

	bool BindShipMotionImpulse(const UObject* WorldContextObject, UObject* Listener, TFunction<void(EPaxImpulseKind, const FVector&, float)> Callback)
	{
		AShipInteriorVolume* Volume = AShipInteriorVolume::Get(WorldContextObject);
		if (!Volume || !Listener)
		{
			return false;
		}

		if (TTMPaxBridgeImpl::TTMPaxBridgeBindImpulse<AShipInteriorVolume>(Volume, Listener, MoveTemp(Callback)))
		{
			return true;
		}

		TTMPaxBridgeImpl::TTMPaxBridgeWarnOnce(TEXT("Impulse"),
			TEXT("AShipInteriorVolume::OnShipMotionImpulse (native multicast) not found: passenger reactions use jolts synthesized from the launch and docking timelines (fallback)."));
		return false;
	}

	bool LaunchPassenger(ACharacter* Passenger, const FVector& Velocity, bool bKnockDown)
	{
		if (!Passenger)
		{
			return false;
		}

#if TTM_PAXBRIDGE_HAS_LAUNCH
		if (TTMPaxBridgeImpl::TTMPaxBridgeLaunch<UPassengerPhysics>(Passenger, Velocity, bKnockDown))
		{
			return true;
		}
#endif

		TTMPaxBridgeImpl::TTMPaxBridgeWarnOnce(TEXT("Launch"),
			TEXT("UPassengerPhysics::LaunchCharacter not found: passengers are thrown with ACharacter::LaunchCharacter (fallback, no capsule sweep tuning)."));
		Passenger->LaunchCharacter(Velocity, true, true);
		return false;
	}

	FVector SuggestReactionVelocity(EPaxImpulseKind Kind, const FVector& Direction, float Strength, bool bFromSeat, const FVector& FallbackVelocity)
	{
#if TTM_PAXBRIDGE_HAS_LAUNCH
		FVector Suggested = FVector::ZeroVector;
		if (TTMPaxBridgeImpl::TTMPaxBridgeSuggest<UPassengerPhysics>(Kind, Direction, Strength, bFromSeat, Suggested))
		{
			return Suggested;
		}
#endif
		return FallbackVelocity;
	}

	bool HasCarryMode()
	{
		return TTMPaxBridgeImpl::TTMPaxBridgeMoveHasCarryMode<UToTheMoonCharacterMovementComponent>();
	}

	bool HasShipMotionImpulse()
	{
		return TTMPaxBridgeImpl::TTMPaxBridgeVolumeHasImpulse<AShipInteriorVolume>();
	}

	bool HasPassengerLaunch()
	{
#if TTM_PAXBRIDGE_HAS_LAUNCH
		return TTMPaxBridgeImpl::TTMPaxBridgeHasLaunch<UPassengerPhysics>();
#else
		return false;
#endif
	}

	const TCHAR* ImpulseKindName(EPaxImpulseKind Kind)
	{
		switch (Kind)
		{
		case EPaxImpulseKind::LaunchJolt:	return TEXT("launch jolt");
		case EPaxImpulseKind::DockingBrake:	return TEXT("docking brake");
		case EPaxImpulseKind::DockingClunk:	return TEXT("docking clunk");
		case EPaxImpulseKind::Kick:			return TEXT("kick");
		case EPaxImpulseKind::Sway:			return TEXT("sway");
		case EPaxImpulseKind::RockHit:		return TEXT("rock hit");
		case EPaxImpulseKind::NearMiss:		return TEXT("near miss");
		default:							return TEXT("?");
		}
	}
}
