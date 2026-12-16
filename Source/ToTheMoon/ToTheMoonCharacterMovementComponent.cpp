// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonCharacterMovementComponent.h"
#include "Physics/GrabberComponent.h"
#include "GameFramework/Character.h"

// ---------------------------------------------------------------------------------------------------------------------
// Movement component

UToTheMoonCharacterMovementComponent::UToTheMoonCharacterMovementComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetNetworkMoveDataContainer(CarryMoveDataContainer);
}

uint8 UToTheMoonCharacterMovementComponent::QuantizeCarrySpeed(float Multiplier)
{
	return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Multiplier * 255.f), 1, 255));
}

UGrabberComponent* UToTheMoonCharacterMovementComponent::GetGrabber() const
{
	if (!CachedGrabber.IsValid() && CharacterOwner)
	{
		CachedGrabber = CharacterOwner->FindComponentByClass<UGrabberComponent>();
	}
	return CachedGrabber.Get();
}

float UToTheMoonCharacterMovementComponent::GetMaxSpeed() const
{
	const float Base = Super::GetMaxSpeed();
	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
	case MOVE_Falling:
		return Base * GetCarrySpeedMultiplier();
	default:
		return Base;
	}
}

void UToTheMoonCharacterMovementComponent::PullLocalCarryState()
{
	if (const UGrabberComponent* Grabber = GetGrabber())
	{
		float Multiplier = 1.f;
		bool bNoJump = false;
		uint8 RequestId = 0;
		Grabber->GetLocalCarryState(Multiplier, bNoJump, RequestId);
		CarrySpeedQ = QuantizeCarrySpeed(Multiplier);
		bCarryNoJump = bNoJump;
		CarryRequestId = RequestId;
	}
	else
	{
		CarrySpeedQ = 255;
		bCarryNoJump = false;
	}
}

void UToTheMoonCharacterMovementComponent::ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds)
{
	// New local move (client or listen host): use the current, possibly predicted, carry state. The saved move
	// captures it in SetMoveFor and replays restore it in PrepMoveFor.
	if (CharacterOwner && CharacterOwner->IsLocallyControlled())
	{
		PullLocalCarryState();
	}
	Super::ControlledCharacterMove(InputVector, DeltaSeconds);
}

void UToTheMoonCharacterMovementComponent::MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel)
{
	// Server processing a remote client's move: simulate it with the carry state the client used, if allowed.
	// (Client replays also come through here; PrepMoveFor has already set the values for those.)
	if (CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_Authority)
	{
		if (UGrabberComponent* Grabber = GetGrabber())
		{
			const FCharacterNetworkMoveData* MoveData = GetCurrentNetworkMoveData();
			// Only our container is ever installed, so the cast is safe; null = legacy (unpacked) move RPCs
			const FToTheMoonCharacterNetworkMoveData* CarryData = static_cast<const FToTheMoonCharacterNetworkMoveData*>(MoveData);
			if (CarryData)
			{
				Grabber->ServerResolveClientCarry(CarryData->CarrySpeedQ, CarryData->bCarryNoJump, CarryData->CarryRequestId, CarrySpeedQ, bCarryNoJump);
			}
			else
			{
				float Multiplier = 1.f;
				uint8 RequestId = 0;
				Grabber->GetLocalCarryState(Multiplier, bCarryNoJump, RequestId);
				CarrySpeedQ = QuantizeCarrySpeed(Multiplier);
			}
		}
	}
	Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
}

FNetworkPredictionData_Client* UToTheMoonCharacterMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UToTheMoonCharacterMovementComponent* MutableThis = const_cast<UToTheMoonCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_ToTheMoon(*this);
	}
	return ClientPredictionData;
}

// ---------------------------------------------------------------------------------------------------------------------
// Saved move

void FSavedMove_ToTheMoon::Clear()
{
	Super::Clear();
	CarrySpeedQ = 255;
	bCarryNoJump = false;
	CarryRequestId = 0;
}

void FSavedMove_ToTheMoon::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UToTheMoonCharacterMovementComponent* Movement = C ? Cast<UToTheMoonCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		CarrySpeedQ = Movement->CarrySpeedQ;
		bCarryNoJump = Movement->bCarryNoJump;
		CarryRequestId = Movement->CarryRequestId;
	}
}

void FSavedMove_ToTheMoon::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UToTheMoonCharacterMovementComponent* Movement = C ? Cast<UToTheMoonCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		Movement->CarrySpeedQ = CarrySpeedQ;
		Movement->bCarryNoJump = bCarryNoJump;
		Movement->CarryRequestId = CarryRequestId;
	}
}

bool FSavedMove_ToTheMoon::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_ToTheMoon* Other = static_cast<const FSavedMove_ToTheMoon*>(NewMove.Get());
	if (CarrySpeedQ != Other->CarrySpeedQ || bCarryNoJump != Other->bCarryNoJump || CarryRequestId != Other->CarryRequestId)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

bool FSavedMove_ToTheMoon::IsImportantMove(const FSavedMovePtr& LastAckedMove) const
{
	// Resend the first move after a carry change until acked, so the server sees the change even with packet loss
	if (const FSavedMove_ToTheMoon* Acked = static_cast<const FSavedMove_ToTheMoon*>(LastAckedMove.Get()))
	{
		if (CarrySpeedQ != Acked->CarrySpeedQ || bCarryNoJump != Acked->bCarryNoJump)
		{
			return true;
		}
	}
	return Super::IsImportantMove(LastAckedMove);
}

FSavedMovePtr FNetworkPredictionData_Client_ToTheMoon::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_ToTheMoon());
}

// ---------------------------------------------------------------------------------------------------------------------
// Network move data

void FToTheMoonCharacterNetworkMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType)
{
	Super::ClientFillNetworkMoveData(ClientMove, MoveType);
	const FSavedMove_ToTheMoon& Move = static_cast<const FSavedMove_ToTheMoon&>(ClientMove);
	CarrySpeedQ = Move.CarrySpeedQ;
	bCarryNoJump = Move.bCarryNoJump;
	CarryRequestId = Move.CarryRequestId;
}

bool FToTheMoonCharacterNetworkMoveData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
	const bool bSuperOk = Super::Serialize(CharacterMovement, Ar, PackageMap, MoveType);

	Ar << CarrySpeedQ;
	uint8 NoJumpBit = bCarryNoJump ? 1 : 0;
	Ar.SerializeBits(&NoJumpBit, 1);
	bCarryNoJump = (NoJumpBit & 1) != 0;
	Ar << CarryRequestId;

	return bSuperOk && !Ar.IsError();
}

FToTheMoonCharacterNetworkMoveDataContainer::FToTheMoonCharacterNetworkMoveDataContainer()
{
	NewMoveData = &CarryMoveData[0];
	PendingMoveData = &CarryMoveData[1];
	OldMoveData = &CarryMoveData[2];
}
