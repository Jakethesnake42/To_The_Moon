// Copyright Epic Games, Inc. All Rights Reserved.

// F6e bridge calls into physics-netcode's half (Docs/EVA_Plan.md "F6e: Suit thrusters, the Gibby Jets", build stage
// F6e-1): thrust, spool, STATION HOLD and the tank inside EVA_Float (UToTheMoonCharacterMovementComponent).
// gameplay-coder wrote the first versions as safe stubs: no jets anywhere, so the wrist strip shows today's PUFFS, Space
// puffs as before, and the debug commands say the jets are not in yet. physics-netcode owns this file: fill each body in
// against the movement component's jet API (keep the signatures in EvaPhysicsBridge.h, or change both together).

#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaTypes.h"
#include "GameFramework/Character.h"

namespace TTMEvaBridgeJetsLocal
{
	void EvaJetsStubLogOnce(const TCHAR* What)
	{
		static bool bLogged = false;
		if (!bLogged)
		{
			bLogged = true;
			UE_LOG(LogEVA, Warning, TEXT("[EVA] %s: the Gibby Jets are not in the movement yet (EvaPhysicsBridgeJets.cpp stubs)."), What);
		}
	}
}

bool TTMEvaPhysicsBridge::GetJets(const ACharacter* Character, FEvaJetReadout& OutJets)
{
	OutJets = FEvaJetReadout();
	return false;
}

void TTMEvaPhysicsBridge::SetJetMoveInput(ACharacter* Character, float Forward, float Right)
{
}

void TTMEvaPhysicsBridge::SetJetVerticalInput(ACharacter* Character, float Up)
{
}

bool TTMEvaPhysicsBridge::ToggleStationHold(ACharacter* Character)
{
	return false;
}

bool TTMEvaPhysicsBridge::SetJetTank(ACharacter* Character, float Tank01)
{
	TTMEvaBridgeJetsLocal::EvaJetsStubLogOnce(TEXT("SetJetTank"));
	return false;
}

bool TTMEvaPhysicsBridge::SetJetsInfinite(ACharacter* Character, bool bInfinite)
{
	TTMEvaBridgeJetsLocal::EvaJetsStubLogOnce(TEXT("SetJetsInfinite"));
	return false;
}

bool TTMEvaPhysicsBridge::SetStationHold(ACharacter* Character, bool bOn)
{
	TTMEvaBridgeJetsLocal::EvaJetsStubLogOnce(TEXT("SetStationHold"));
	return false;
}
