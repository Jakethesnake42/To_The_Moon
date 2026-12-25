// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonPlayerState.h"
#include "EVA/EvaCrewLook.h"
#include "EVA/EvaSuitColours.h"
#include "EVA/EvaTypes.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

void AToTheMoonPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AToTheMoonPlayerState, SuitColour);
	DOREPLIFETIME(AToTheMoonPlayerState, bCrewDead);
}

void AToTheMoonPlayerState::ServerSetCrewDead(bool bDead)
{
	if (HasAuthority() && bCrewDead != bDead)
	{
		bCrewDead = bDead;
		ForceNetUpdate();
	}
}

bool AToTheMoonPlayerState::IsColourTakenByOther(int32 Index) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return false;
	}
	for (const APlayerState* Other : GameState->PlayerArray)
	{
		if (Other && Other != this && TTMSuitColours::GetColourOf(Other) == Index)
		{
			return true;
		}
	}
	return false;
}

int32 AToTheMoonPlayerState::FindNextFreeColour() const
{
	const int32 Current = GetSuitColour();
	for (int32 Step = 1; Step <= TTMSuitColours::Count; ++Step)
	{
		const int32 Candidate = ((Current < 0 ? TTMSuitColours::DefaultIndex - 1 : Current) + Step + TTMSuitColours::Count) % TTMSuitColours::Count;
		if (Candidate != Current && !IsColourTakenByOther(Candidate))
		{
			return Candidate;
		}
	}
	return INDEX_NONE;
}

void AToTheMoonPlayerState::ServerAssignJoinColour()
{
	if (!HasAuthority())
	{
		return;
	}
	const int32 Current = GetSuitColour();
	if (Current >= 0 && !IsColourTakenByOther(Current))
	{
		return;
	}
	for (const int32 Candidate : TTMSuitColours::GetJoinOrder())
	{
		if (!IsColourTakenByOther(Candidate))
		{
			ServerSetColour(Candidate, TEXT("join"));
			return;
		}
	}
}

bool AToTheMoonPlayerState::ServerCycleColour()
{
	const int32 Next = FindNextFreeColour();
	return Next >= 0 && ServerSetColour(Next, TEXT("colour board"));
}

bool AToTheMoonPlayerState::ServerSetColour(int32 Index, const TCHAR* Why)
{
	if (!HasAuthority() || !TTMSuitColours::IsValidIndex(Index) || IsColourTakenByOther(Index))
	{
		return false;
	}
	if (GetSuitColour() == Index)
	{
		return true;
	}
	SuitColour = static_cast<uint8>(Index);
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s wears %s (%s)."), *GetPlayerName(), TTMSuitColours::GetId(Index), Why);
	ForceNetUpdate();
	// The host never gets the OnRep
	NotifyLookChanged();
	return true;
}

void AToTheMoonPlayerState::OnRep_SuitColour()
{
	NotifyLookChanged();
}

void AToTheMoonPlayerState::NotifyLookChanged()
{
	if (UEvaCrewLookComponent* Look = UEvaCrewLookComponent::Get(GetPawn()))
	{
		Look->RefreshLook();
	}
}

void AToTheMoonPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	// Seamless travel and reconnects keep the colour (the server checks it is still free on the next join)
	if (AToTheMoonPlayerState* Target = Cast<AToTheMoonPlayerState>(PlayerState))
	{
		Target->SuitColour = SuitColour;
	}
}

void AToTheMoonPlayerState::OverrideWith(APlayerState* PlayerState)
{
	Super::OverrideWith(PlayerState);
	if (const AToTheMoonPlayerState* Source = Cast<AToTheMoonPlayerState>(PlayerState))
	{
		SuitColour = Source->SuitColour;
	}
}
