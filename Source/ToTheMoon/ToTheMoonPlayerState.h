// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "ToTheMoonPlayerState.generated.h"

/**
 *  The crew player's state (set by AToTheMoonGameMode).
 *
 *  F6d suit colour (Docs/Art/EVA_Brief.md section 22, Docs/EVA_Plan.md "F6d build notes"): an index 0-7 into
 *  TTMSuitColours, server-authoritative, unique in the crew, replicated. The server gives a joining player the first free
 *  colour in the join order (Shuttle Orange, Cobalt Blue, Moon White, Jet Black, then the rest); a player changes it at the
 *  suit colour board in the hold (AEvaSuitColourBoard: Use cycles to the next free colour) or with SuitColour <name>.
 *  Every machine shows it through the pawn's UEvaCrewLookComponent and the HUD's colour chips.
 */
UCLASS()
class TOTHEMOON_API AToTheMoonPlayerState : public APlayerState
{
	GENERATED_BODY()

public:

	/** Any side: the colour index 0-7, or -1 before the server has assigned one. */
	int32 GetSuitColour() const { return SuitColour < 8 ? static_cast<int32>(SuitColour) : INDEX_NONE; }

	/** Server: the first free colour in the join order (a joining player; keeps a colour already set and still free). */
	void ServerAssignJoinColour();

	/** Server: the next free colour after the current one (index order, wrapping). False if every other colour is taken. */
	bool ServerCycleColour();

	/** Server: this colour if no other crew member has it. False if taken or not 0-7. */
	bool ServerSetColour(int32 Index, const TCHAR* Why);

	/** Any side: Index is worn by another player in the crew. */
	bool IsColourTakenByOther(int32 Index) const;

	/** Any side: the next free colour after the current one (index order, wrapping), or -1 if none. */
	int32 FindNextFreeColour() const;

	/** Stage 17 V3.1, any side: dead this mission (a spectator with no pawn), the replicated copy of the server's dead
	 *  list. Set and cleared by UCrewLossSubsystem. */
	bool IsCrewDead() const { return bCrewDead; }
	void ServerSetCrewDead(bool bDead);

	virtual void CopyProperties(APlayerState* PlayerState) override;
	virtual void OverrideWith(APlayerState* PlayerState) override;

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_SuitColour();

	/** Every machine: the pawn's look shows the new colour now (it also checks on its own twice a second). */
	void NotifyLookChanged();

	/** 255 = none yet. */
	UPROPERTY(ReplicatedUsing = OnRep_SuitColour)
	uint8 SuitColour = 255;

	UPROPERTY(Replicated)
	bool bCrewDead = false;
};
