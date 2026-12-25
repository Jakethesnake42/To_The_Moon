// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/GrabRail.h"
#include "EVA/EvaWorldSubsystem.h"
#include "ToTheMoonCharacter.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"

namespace TTMEvaBridgeLocal
{
	UToTheMoonCharacterMovementComponent* EvaBridgeMove(const ACharacter* Character)
	{
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}

	UEvaTetherComponent* EvaBridgeTether(const ACharacter* Character)
	{
		return UEvaTetherComponent::Get(Character);
	}
}

FString TTMEvaPhysicsBridge::DescribeJets(const ACharacter* Character)
{
	FEvaJetReadout Jets;
	if (!GetJets(Character, Jets) || !Jets.bHasJets)
	{
		return FString();
	}
	const int32 Whole = FMath::RoundToInt(FMath::Clamp(Jets.Tank01, 0.0f, 1.0f) * 100.0f);
	FString Out = FString::Printf(TEXT("jets %s%%%s"), *(Whole == 0 && Jets.Tank01 > 0.0f ? FString(TEXT("<1")) : FString::FromInt(Whole)),
		Jets.bInfinite ? TEXT(" (infinite)") : Jets.bCutOut ? TEXT(" CUT OUT (unclipped)") : Jets.bEmpty ? TEXT(" EMPTY")
		: Jets.bSputter ? TEXT(" sputter") : Jets.bLow ? TEXT(" low") : !Jets.bLive ? TEXT(" off") : TEXT(""));
	Out += Jets.bHold ? (Jets.bHasAnchor ? FString::Printf(TEXT(" | hold on (anchor %.0f cm)"), Jets.AnchorOffsetCm) : FString(TEXT(" | hold on (braking)")))
		: FString(TEXT(" | hold off"));

	// The held thrust keys (the owner's; elsewhere the thrust vector's size)
	FString Keys;
	if (const AToTheMoonCharacter* TTMCharacter = Cast<AToTheMoonCharacter>(Character); TTMCharacter && TTMCharacter->IsLocallyControlled())
	{
		const FVector2D Move = TTMCharacter->GetJetMoveInput();
		const float Up = TTMCharacter->GetJetVerticalInput();
		auto Add = [&Keys](const TCHAR* Key) { Keys += Keys.IsEmpty() ? FString(Key) : FString(TEXT("+")) + Key; };
		if (Move.X > 0.1f) { Add(TEXT("F")); }
		if (Move.X < -0.1f) { Add(TEXT("B")); }
		if (Move.Y > 0.1f) { Add(TEXT("R")); }
		if (Move.Y < -0.1f) { Add(TEXT("L")); }
		if (Up > 0.1f) { Add(TEXT("U")); }
		if (Up < -0.1f) { Add(TEXT("D")); }
	}
	Out += FString::Printf(TEXT(" | thrust %s (%.0f cm/s2) | spool %.1f"), Keys.IsEmpty() ? TEXT("-") : *Keys, Jets.ThrustWorldCmS2.Size(), Jets.Spool01);
	return Out;
}

bool TTMEvaPhysicsBridge::IsOutside(const ACharacter* Character)
{
	return Character && UEvaTetherComponent::IsOutside(Character);
}

bool TTMEvaPhysicsBridge::IsOnRail(const ACharacter* Character)
{
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	return Move && Move->IsOnRail();
}

bool TTMEvaPhysicsBridge::IsClipped(const ACharacter* Character)
{
	const UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	return Tether && Tether->IsClipped();
}

bool TTMEvaPhysicsBridge::IsLineOutPastHatch(const ACharacter* Character)
{
	const UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	const AEvaTetherReel* Reel = Tether ? Tether->GetReel() : nullptr;
	if (!Reel)
	{
		return false;
	}
	if (IsOutside(Character))
	{
		return true;
	}
	// Still walking but already past the hatch plane (stepping out): the line runs through the hatch
	const FTTMEvaTetherPath Path = FTTMEvaTetherPath::Make(Character, Reel->GetDRingLocation());
	return Path.bHasHatch && Path.IsViaHatch(Character->GetActorLocation());
}

bool TTMEvaPhysicsBridge::GetTether(const ACharacter* Character, float& OutLineOutCm, float& OutMaxLengthCm)
{
	const UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	if (!Tether || !Tether->IsClipped())
	{
		return false;
	}
	OutLineOutCm = Tether->GetLineOutCm();
	OutMaxLengthCm = Tether->GetMaxLengthCm();
	return true;
}

bool TTMEvaPhysicsBridge::IsArrivalReeling(const ACharacter* Character)
{
	const UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	return Tether && Tether->IsArrivalReeling();
}

bool TTMEvaPhysicsBridge::IsLineJammed(const ACharacter* Character)
{
	const UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	return Tether && Tether->IsLineJammed();
}

AEvaTetherReel* TTMEvaPhysicsBridge::GetClippedReel(const ACharacter* Character)
{
	const UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	return Tether ? Tether->GetReel() : nullptr;
}

void TTMEvaPhysicsBridge::GetAllReels(const UObject* WorldContextObject, TArray<AEvaTetherReel*>& OutReels)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TActorIterator<AEvaTetherReel> It(World); It; ++It)
	{
		OutReels.Add(*It);
	}
}

bool TTMEvaPhysicsBridge::GetReelLocked(const AEvaTetherReel* Reel, bool& bOutLocked)
{
	if (!Reel)
	{
		return false;
	}
	bOutLocked = Reel->IsLocked();
	return true;
}

bool TTMEvaPhysicsBridge::GetPuffs(const ACharacter* Character, int32& OutLeft, int32& OutMax)
{
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	if (!Move || !Move->IsOutside())
	{
		return false;
	}
	OutLeft = Move->GetPuffsLeft();
	OutMax = Move->GetMaxPuffs();
	return true;
}

bool TTMEvaPhysicsBridge::GetJetTankPercent(const ACharacter* Character, float& OutPercent, bool& bOutInfinite)
{
	OutPercent = 0.0f;
	bOutInfinite = false;
	// Suited from the suit itself (the move's Suited bit lags a move behind on the server)
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
	if (!Move || !Suit || !Suit->IsSuited())
	{
		return false;
	}
	OutPercent = FMath::Clamp(Move->GetEvaJetTankPercent(), 0.0f, 100.0f);
	bOutInfinite = Move->IsEvaJetsInfinite();
	return true;
}

bool TTMEvaPhysicsBridge::IsBraced(const ACharacter* Character)
{
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	return Move && Move->IsBraced();
}

FString TTMEvaPhysicsBridge::DescribeMovement(const ACharacter* Character)
{
	const UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	if (!Move)
	{
		return TEXT("?");
	}
	const FString Eva = Move->GetEvaDebugString();
	return Eva.IsEmpty() ? FString(TEXT("walking")) : Eva;
}

bool TTMEvaPhysicsBridge::ClipOn(ACharacter* Character, AEvaTetherReel* Reel)
{
	UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	if (!Tether)
	{
		return false;
	}
	if (!Reel)
	{
		// The first reel with a free line
		TArray<AEvaTetherReel*> Reels;
		GetAllReels(Character, Reels);
		for (AEvaTetherReel* Candidate : Reels)
		{
			if (Candidate && !Candidate->GetClippedCharacter())
			{
				Reel = Candidate;
				break;
			}
		}
	}
	return Reel && Tether->ServerClipOn(Reel);
}

bool TTMEvaPhysicsBridge::Unclip(ACharacter* Character, const TCHAR* Why)
{
	UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	if (!Tether || !Tether->IsClipped())
	{
		return false;
	}
	Tether->ServerUnclip(Why);
	return true;
}

bool TTMEvaPhysicsBridge::SetTetherMaxLength(ACharacter* Character, float LengthCm)
{
	UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character);
	if (!Tether)
	{
		return false;
	}
	Tether->SetMaxLengthCm(LengthCm);
	return true;
}

bool TTMEvaPhysicsBridge::SetReelLocked(AEvaTetherReel* Reel, bool bLocked)
{
	if (!Reel)
	{
		return false;
	}
	Reel->SetLocked(bLocked);
	return true;
}

bool TTMEvaPhysicsBridge::ShakeOff(ACharacter* Character, const FVector& PushCmS)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	if (!Move || !Move->IsOutside())
	{
		return false;
	}
	Move->ShakeOff(PushCmS);
	return true;
}

int32 TTMEvaPhysicsBridge::ArrivalReelIn(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? UEvaTetherComponent::ArrivalReelIn(World) : 0;
}

bool TTMEvaPhysicsBridge::EnterFloat(ACharacter* Character)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	if (!Move)
	{
		return false;
	}
	Move->EnterEvaFloat();
	return true;
}

bool TTMEvaPhysicsBridge::ExitToWalking(ACharacter* Character)
{
	UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character);
	if (!Move)
	{
		return false;
	}
	Move->ExitEva();
	return true;
}

bool TTMEvaPhysicsBridge::FindRailPointNear(const UObject* WorldContextObject, const FVector& Near, FVector& OutPoint)
{
	const UEvaWorldSubsystem* Subsystem = UEvaWorldSubsystem::Get(WorldContextObject);
	if (!Subsystem)
	{
		return false;
	}
	bool bFound = false;
	double BestDistSq = TNumericLimits<double>::Max();
	for (const TWeakObjectPtr<AGrabRail>& Weak : Subsystem->GetRails())
	{
		const AGrabRail* Rail = Weak.Get();
		if (!Rail)
		{
			continue;
		}
		const FVector Point = Rail->GetPointAt(Rail->FindDistanceClosestTo(Near));
		const double DistSq = FVector::DistSquared(Point, Near);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			OutPoint = Point;
			bFound = true;
		}
	}
	return bFound;
}

void TTMEvaPhysicsBridge::SetBraceInput(ACharacter* Character, bool bHeld)
{
	if (UToTheMoonCharacterMovementComponent* Move = TTMEvaBridgeLocal::EvaBridgeMove(Character))
	{
		Move->SetBraceInput(bHeld);
	}
}

void TTMEvaPhysicsBridge::SetReelInput(ACharacter* Character, bool bHeld)
{
	if (UEvaTetherComponent* Tether = TTMEvaBridgeLocal::EvaBridgeTether(Character))
	{
		Tether->SetSelfReelInput(bHeld);
	}
}

FString TTMEvaPhysicsBridge::DescribeBindings(const UObject* WorldContextObject)
{
	const UEvaWorldSubsystem* Subsystem = UEvaWorldSubsystem::Get(WorldContextObject);
	int32 Rails = 0;
	if (Subsystem)
	{
		for (const TWeakObjectPtr<AGrabRail>& Weak : Subsystem->GetRails())
		{
			Rails += Weak.IsValid() ? 1 : 0;
		}
	}
	TArray<AEvaTetherReel*> Reels;
	GetAllReels(WorldContextObject, Reels);
	int32 WithRing = 0;
	for (const AEvaTetherReel* Reel : Reels)
	{
		WithRing += Reel && Reel->GetClipPoint() ? 1 : 0;
	}
	return FString::Printf(TEXT("EVA: %d rail(s), %d reel(s) (%d with a D-ring)"), Rails, Reels.Num(), WithRing);
}
