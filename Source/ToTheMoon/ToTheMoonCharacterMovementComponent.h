// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "ToTheMoonCharacterMovementComponent.generated.h"

class UGrabberComponent;

/** Saved move with the carry state the client simulated it with. */
class FSavedMove_ToTheMoon : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 CarrySpeedQ = 255;
	bool bCarryNoJump = false;
	uint8 CarryRequestId = 0;

	virtual void Clear() override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual bool IsImportantMove(const FSavedMovePtr& LastAckedMove) const override;
};

class FNetworkPredictionData_Client_ToTheMoon : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	explicit FNetworkPredictionData_Client_ToTheMoon(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}

	virtual FSavedMovePtr AllocateNewMove() override;
};

/** Client-to-server move data plus the carry state (17 bits per move). */
struct FToTheMoonCharacterNetworkMoveData : public FCharacterNetworkMoveData
{
	typedef FCharacterNetworkMoveData Super;

	uint8 CarrySpeedQ = 255;
	bool bCarryNoJump = false;
	uint8 CarryRequestId = 0;

	virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType) override;
};

struct FToTheMoonCharacterNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
	FToTheMoonCharacterNetworkMoveDataContainer();

	FToTheMoonCharacterNetworkMoveData CarryMoveData[3];
};

/**
 *  Character movement with prediction-safe carry effects (walk speed multiplier, no jump while hauling something heavy).
 *
 *  The carry state is part of every saved move and of the move data the client sends, so the server simulates each
 *  client move with the same speed and jump rule the client used. The server checks the client's values against what
 *  it allows (UGrabberComponent::ServerResolveClientCarry): slower / no-jump is always accepted, faster or jumping only
 *  within a short grace window after a server-side change or while a client request is still in flight. Anything else
 *  is clamped to the server's value and the normal correction follows.
 *
 *  Who sets the values:
 *  - Locally controlled (client or listen host): pulled from the grabber's effective (predicted) state before each new move.
 *  - Client replays: restored from the saved move (PrepMoveFor).
 *  - Server, remote client's moves: from the move data, after validation (MoveAutonomous).
 *
 *  Gameplay code: do not write MaxWalkSpeed for carry effects; use the grabber (or add another multiplier here the same way).
 */
UCLASS()
class TOTHEMOON_API UToTheMoonCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UToTheMoonCharacterMovementComponent(const FObjectInitializer& ObjectInitializer);

	/** Carry speed multiplier quantized to 1/255 (255 = full speed). Quantized so client and server use the identical value. */
	static uint8 QuantizeCarrySpeed(float Multiplier);
	static float DequantizeCarrySpeed(uint8 Quantized) { return static_cast<float>(FMath::Max<uint8>(Quantized, 1)) / 255.f; }

	/** Carry multiplier in use for the move being simulated. */
	float GetCarrySpeedMultiplier() const { return DequantizeCarrySpeed(CarrySpeedQ); }

	/** True when the move being simulated may not jump (CanJumpInternal reads this). */
	bool IsCarryJumpBlocked() const { return bCarryNoJump; }

	virtual float GetMaxSpeed() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	// Read and written by the saved move and the network move data
	uint8 CarrySpeedQ = 255;
	bool bCarryNoJump = false;
	/** Client's latest grab request id (lets the server tell "request still in flight" from "cheating"). */
	uint8 CarryRequestId = 0;

protected:
	virtual void ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds) override;
	virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;

private:
	UGrabberComponent* GetGrabber() const;

	/** Locally controlled: copy the grabber's effective carry state into the move values. */
	void PullLocalCarryState();

	mutable TWeakObjectPtr<UGrabberComponent> CachedGrabber;

	FToTheMoonCharacterNetworkMoveDataContainer CarryMoveDataContainer;
};
