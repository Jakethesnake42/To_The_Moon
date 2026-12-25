// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/CrewBodyBridge.h"
#include "GameFramework/Character.h"

// Stage 17 V2: interface stubs (physics-netcode fills these in on claude/vitals-v2)

namespace TTMCrewBody
{
	bool SetBodyState(ACharacter* Crew, EBodyState State, const TCHAR* Why) { return false; }
	bool SetLimp(ACharacter* Crew, bool bLimp, const TCHAR* Why) { return SetBodyState(Crew, bLimp ? EBodyState::Limp : EBodyState::Normal, Why); }
	EBodyState GetBodyState(const ACharacter* Crew) { return EBodyState::Normal; }
	bool IsLimp(const ACharacter* Crew) { return GetBodyState(Crew) == EBodyState::Limp; }
	bool IsInputLocked(const ACharacter* Crew) { return GetBodyState(Crew) != EBodyState::Normal; }
	bool SetWoozyFactor(ACharacter* Crew, float Factor) { return false; }
	float GetWoozyFactor(const ACharacter* Crew) { return 1.0f; }
	bool CanBeginCrewCarry(const ACharacter* Carrier, const ACharacter* Body, FString* OutWhyNot) { if (OutWhyNot) { *OutWhyNot = TEXT("not built yet"); } return false; }
	bool BeginCrewCarry(ACharacter* Carrier, ACharacter* Body) { return false; }
	bool EndCrewCarry(ACharacter* Body, ECarryEnd How, const FVector& TossDirection) { return false; }
	bool IsBeingCarried(const ACharacter* Body) { return false; }
	ACharacter* GetCrewCarrier(const ACharacter* Body) { return nullptr; }
	ACharacter* GetCarriedCrew(const ACharacter* Carrier) { return nullptr; }

	FOnCrewCarryEnded& OnCrewCarryEnded()
	{
		static FOnCrewCarryEnded Event;
		return Event;
	}

	const TCHAR* BodyStateName(EBodyState State)
	{
		switch (State)
		{
		case EBodyState::Normal: return TEXT("Normal");
		case EBodyState::Limp: return TEXT("Limp");
		case EBodyState::Waking: return TEXT("Waking");
		}
		return TEXT("?");
	}

	const TCHAR* CarryEndName(ECarryEnd How)
	{
		switch (How)
		{
		case ECarryEnd::SetDown: return TEXT("SetDown");
		case ECarryEnd::Toss: return TEXT("Toss");
		case ECarryEnd::DropInPlace: return TEXT("DropInPlace");
		case ECarryEnd::DoorPlane: return TEXT("DoorPlane");
		case ECarryEnd::BecameTow: return TEXT("BecameTow");
		}
		return TEXT("?");
	}
}
