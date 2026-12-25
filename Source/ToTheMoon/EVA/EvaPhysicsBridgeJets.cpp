// Copyright Epic Games, Inc. All Rights Reserved.

// F6e bridge calls into physics-netcode's half (Docs/EVA_Plan.md "F6e: Suit thrusters, the Gibby Jets", build stage
// F6e-1): thrust, spool, STATION HOLD and the tank inside EVA_Float (UToTheMoonCharacterMovementComponent).
// physics-netcode owns this file (gameplay-coder wrote the first stubs): thin calls into the movement component's jet API
// (EVA/EvaJets.cpp). Keep the signatures in EvaPhysicsBridge.h, or change both together.

#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "GameFramework/Character.h"

namespace TTMEvaBridgeJetsLocal
{
	UToTheMoonCharacterMovementComponent* EvaJetsMove(const ACharacter* Character)
	{
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}
}

bool TTMEvaPhysicsBridge::GetJets(const ACharacter* Character, FEvaJetReadout& OutJets)
{
	OutJets = FEvaJetReadout();
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	if (!Move || !Move->IsOutside())
	{
		return false;
	}
	const ETTMEvaJetState State = Move->GetEvaJetState();
	if (State == ETTMEvaJetState::None)
	{
		return false;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const float Tank = Move->GetEvaJetTankPercent();
	OutJets.bHasJets = true;
	OutJets.bLive = Move->AreEvaJetsLive();
	OutJets.bCutOut = State == ETTMEvaJetState::TetheredOnly;
	OutJets.bInfinite = Move->IsEvaJetsInfinite();
	OutJets.bEmpty = !OutJets.bInfinite && Tank <= 0.0f;
	OutJets.bLow = !OutJets.bInfinite && Tank < T.JetLowPercent;
	OutJets.bSputter = !OutJets.bInfinite && Tank > 0.0f && Tank < T.JetSputterPercent;
	OutJets.bHold = Move->IsEvaStationHoldOn();
	OutJets.Tank01 = FMath::Clamp(Tank / 100.0f, 0.0f, 1.0f);
	OutJets.bHasAnchor = OutJets.bHold && Move->IsEvaHoldAnchored();
	if (OutJets.bHasAnchor)
	{
		OutJets.AnchorWorld = Move->GetEvaHoldAnchor();
		OutJets.AnchorOffsetCm = static_cast<float>(FVector::Dist(OutJets.AnchorWorld, Character->GetActorLocation()));
	}
	OutJets.ThrustWorldCmS2 = OutJets.bLive ? Move->GetEvaJetPushNow() : FVector::ZeroVector;
	OutJets.Spool01 = OutJets.bLive ? Move->GetEvaJetSpool() : 0.0f;
	OutJets.FiringMask = Move->GetEvaJetFiringMask();
	OutJets.bSputtering = OutJets.bLive && Move->IsEvaJetSputtering();
	OutJets.Cues = Move->GetEvaJetCues();
	return true;
}

bool TTMEvaPhysicsBridge::GetJetCues(const ACharacter* Character, FTTMEvaJetCues& OutCues)
{
	OutCues = FTTMEvaJetCues();
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	if (!Move)
	{
		return false;
	}
	OutCues = Move->GetEvaJetCues();
	return true;
}

void TTMEvaPhysicsBridge::SetJetMoveInput(ACharacter* Character, float Forward, float Right)
{
	// Nothing to store: the float move reads W/S/A/D from its own input acceleration (IA_Move's AddMovementInput), which
	// every saved move already carries and the server already gets, exactly as the rail move does.
}

void TTMEvaPhysicsBridge::SetJetVerticalInput(ACharacter* Character, float Up)
{
	if (UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character))
	{
		Move->SetEvaJetVerticalInput(Up);
	}
}

bool TTMEvaPhysicsBridge::ToggleStationHold(ACharacter* Character)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	return Move && Move->TryToggleEvaStationHold();
}

bool TTMEvaPhysicsBridge::SetJetTank(ACharacter* Character, float Tank01, const TCHAR* Why)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	if (!Move || !Character->HasAuthority())
	{
		return false;
	}
	Move->ServerSetEvaJetTank(FMath::Clamp(Tank01, 0.0f, 1.0f) * 100.0f, Why);
	return true;
}

bool TTMEvaPhysicsBridge::SetJetsInfinite(ACharacter* Character, bool bInfinite)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	if (!Move || !Character->HasAuthority())
	{
		return false;
	}
	Move->ServerSetEvaJetsInfinite(bInfinite);
	return true;
}

bool TTMEvaPhysicsBridge::SetStationHold(ACharacter* Character, bool bOn)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	return Move && Move->ServerSetEvaStationHold(bOn);
}

bool TTMEvaPhysicsBridge::HasToolLeverage(const ACharacter* Character)
{
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	return Move && Move->HasEvaToolLeverage();
}

bool TTMEvaPhysicsBridge::ApplyToolRecoil(ACharacter* Character, const FVector& AwayDirection, const TCHAR* Why)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeJetsLocal::EvaJetsMove(Character);
	return Move && Move->ServerApplyEvaToolRecoil(AwayDirection, Why);
}
