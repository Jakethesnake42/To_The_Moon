// Copyright Epic Games, Inc. All Rights Reserved.

// R2: Gibby's Wish Book on the company (Docs/RewardLoop_Plan.md "R2 build spec" 5-8, 11). The server side of the shop:
// orders, the countersign, cancel, returns, the Hangar visit, and the debug commands. Part of UCompanyComponent.

#include "Company/CompanyComponent.h"
#include "Company/Catalogue.h"
#include "Mission/MissionDirectorComponent.h"
#include "Vitals/CrewSpectate.h"
#include "Vitals/VitalsFx.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace TTMCompanyShopLocal
{
	/** The lapse honk is the rejected honk at -6 dB (brief section 6). */
	constexpr float ShopLapseHonkVolume = 0.5f;

	FString ShopMoney(int32 Amount)
	{
		return FText::AsNumber(Amount).ToString();
	}

	/** "Lava lamp" (the row's short name), else the id. */
	FString ShopItemName(FName Id)
	{
		const FCatalogueRow* Row = TTMCatalogue::FindRow(Id);
		return Row ? TTMCatalogue::GetShortName(*Row) : Id.ToString();
	}

	FString ShopRequisition(int32 Number)
	{
		return FString::Printf(TEXT("No. %04d"), Number);
	}

	double ShopServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	APlayerController* ShopFindPlayer(UWorld* World, const FString& PlayerKey)
	{
		if (!World || PlayerKey.IsEmpty())
		{
			return nullptr;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->PlayerState && UCrewLossSubsystem::GetPlayerKey(PC->PlayerState) == PlayerKey)
			{
				return PC;
			}
		}
		return nullptr;
	}
}

int32 UCompanyComponent::GetShopCrewCount() const
{
	if (DebugShopCrewOverride > 0)
	{
		return DebugShopCrewOverride;
	}
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	int32 Count = 0;
	if (GameState)
	{
		for (const APlayerState* PS : GameState->PlayerArray)
		{
			if (PS && !PS->IsInactive())
			{
				++Count;
			}
		}
	}
	return FMath::Max(1, Count);
}

bool UCompanyComponent::IsPendingOrderBy(const FString& PlayerKey) const
{
	return NetState.PendingOrder.bValid && !PlayerKey.IsEmpty() && NetState.PendingOrder.RequesterKey == PlayerKey;
}

FString UCompanyComponent::GetReturnBuyerKey(FName ItemId) const
{
	const int32 Index = NetState.ReturnableIds.IndexOfByKey(ItemId);
	return NetState.ReturnableBuyerKeys.IsValidIndex(Index) ? NetState.ReturnableBuyerKeys[Index] : FString();
}

void UCompanyComponent::ShopSyncReturnables()
{
	NetState.ReturnableIds.Reset();
	NetState.ReturnableBuyerKeys.Reset();
	for (const FShopReturn& Entry : ShopReturns)
	{
		NetState.ReturnableIds.Add(Entry.Id);
		NetState.ReturnableBuyerKeys.Add(Entry.BuyerKey);
	}
}

bool UCompanyComponent::ServerShopActionBy(APlayerController* By, EWishBookAction Action, FName ItemId, int32 ExpectedRequisitionNo)
{
	if (!HasServerAuthority() || !By || !By->PlayerState)
	{
		return false;
	}
	FString Line;
	bool bMoney = false;
	const FString Key = UCrewLossSubsystem::GetPlayerKey(By->PlayerState);
	const bool bDone = ServerShopAction(Action, ItemId, Key, By->PlayerState->GetPlayerName(), By->IsLocalController(), Line, bMoney,
		ExpectedRequisitionNo);
	if (!Line.IsEmpty())
	{
		By->ClientMessage(FString::Printf(TEXT("[Company] %s"), *Line));
	}
	if (bMoney)
	{
		ShopHonk(Key, 1.0f);
	}
	return bDone;
}

bool UCompanyComponent::ServerShopAction(EWishBookAction Action, FName ItemId, const FString& PlayerKey, const FString& PlayerName, bool bHost,
	FString& OutLine, bool& bOutMoneyRefusal, int32 ExpectedRequisitionNo)
{
	using namespace TTMCompanyShopLocal;

	OutLine.Reset();
	bOutMoneyRefusal = false;
	UWorld* World = GetWorld();
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!HasServerAuthority() || !World || !Director)
	{
		return false;
	}
	if (NetState.Slot == 0)
	{
		OutLine = TEXT("No company is open: nothing can be bought this session.");
		return false;
	}
	FCompanyPendingOrder& Pending = NetState.PendingOrder;

	// A lectern hold signs (or cancels) the order it started on, never one that replaced it mid-hold
	if ((Action == EWishBookAction::Countersign || Action == EWishBookAction::Cancel) && ExpectedRequisitionNo != 0 && Pending.bValid
		&& Pending.RequisitionNo != ExpectedRequisitionNo)
	{
		OutLine = FString::Printf(TEXT("That order changed while you held the pen (%s is %s's %s now). Nothing was signed."),
			*ShopRequisition(Pending.RequisitionNo), *Pending.RequesterName, *ShopItemName(Pending.ItemId));
		UE_LOG(LogCompany, Log, TEXT("[WishBook] %s's hold on %s refused: the pending order is %s now."), *PlayerName,
			*ShopRequisition(ExpectedRequisitionNo), *ShopRequisition(Pending.RequisitionNo));
		return false;
	}

	switch (Action)
	{
	case EWishBookAction::Order:
	{
		FString Refusal;
		if (!TTMCatalogue::CheckOrder(this, ItemId, false, Refusal, bOutMoneyRefusal))
		{
			OutLine = Refusal;
			UE_LOG(LogCompany, Log, TEXT("[WishBook] %s's order for %s refused: %s"), *PlayerName, *ItemId.ToString(), *Refusal);
			return false;
		}
		const FCatalogueRow* Row = TTMCatalogue::FindRow(ItemId);
		const int32 Price = Row ? Row->Price : 0;
		if (GetShopCrewCount() <= 1)
		{
			// Solo: no countersign, paid and fitted at once
			ShopPay(ItemId, Price, PlayerKey, PlayerName, FString());
			OutLine = FString::Printf(TEXT("Paid: the %s (%s). Gibby's Fit-Out Crew is on it."), *ShopItemName(ItemId), *ShopMoney(Price));
			return true;
		}
		Pending = FCompanyPendingOrder();
		Pending.bValid = true;
		Pending.ItemId = ItemId;
		Pending.Price = Price;
		Pending.RequesterKey = PlayerKey;
		Pending.RequesterName = PlayerName;
		Pending.EndServerTime = ShopServerNow(World) + Tuning.CountersignWindowSeconds;
		Pending.RequisitionNo = NextRequisitionNo++;
		++NetState.TubeSerial;
		const int32 Number = Pending.RequisitionNo;
		World->GetTimerManager().SetTimer(ShopLapseHandle, FTimerDelegate::CreateWeakLambda(this, [this, Number]()
		{
			ShopLapse(Number);
		}), FMath::Max(0.1f, Tuning.CountersignWindowSeconds), false);
		CommitNetState();
		UE_LOG(LogCompany, Log, TEXT("[WishBook] Requisition %s: %s wants %s (%d); %.0f s to countersign."), *ShopRequisition(Number), *PlayerName,
			*ItemId.ToString(), Price, Tuning.CountersignWindowSeconds);
		ShopTellAll(FString::Printf(TEXT("%s wants the %s (%s). Countersign at the Wish Book within %.0f s."), *PlayerName, *ShopItemName(ItemId),
			*ShopMoney(Price), Tuning.CountersignWindowSeconds));
		OutLine = FString::Printf(TEXT("Requisition %s is up the tube. Another crew member countersigns at the Wish Book."), *ShopRequisition(Number));
		return true;
	}

	case EWishBookAction::Countersign:
	{
		if (!Pending.bValid)
		{
			OutLine = TEXT("No order is waiting for a countersign.");
			return false;
		}
		if (Pending.RequesterKey == PlayerKey)
		{
			OutLine = TEXT("You can't countersign your own order. Another crew member has to.");
			return false;
		}
		// Everything again, now (the bank, CREDIT HOLD, owned, the Hangar), but not the pending check (it is this order)
		FString Refusal;
		bool bMoney = false;
		if (!TTMCatalogue::CheckOrder(this, Pending.ItemId, true, Refusal, bMoney))
		{
			const FCompanyPendingOrder Dropped = Pending;
			Pending = FCompanyPendingOrder();
			World->GetTimerManager().ClearTimer(ShopLapseHandle);
			CommitNetState();
			OutLine = FString::Printf(TEXT("Refused at the countersign: %s"), *Refusal);
			bOutMoneyRefusal = bMoney;
			if (bMoney)
			{
				ShopHonk(Dropped.RequesterKey, 1.0f);
			}
			ShopTellAll(FString::Printf(TEXT("Order %s (%s) refused at the countersign: %s Nothing was spent."), *ShopRequisition(Dropped.RequisitionNo),
				*ShopItemName(Dropped.ItemId), *Refusal));
			return false;
		}
		const FCatalogueRow* Row = TTMCatalogue::FindRow(Pending.ItemId);
		const FCompanyPendingOrder Signed = Pending;
		ShopPay(Signed.ItemId, Row ? Row->Price : Signed.Price, Signed.RequesterKey, Signed.RequesterName, PlayerName);
		OutLine = FString::Printf(TEXT("Countersigned: %s's %s is paid."), *Signed.RequesterName, *ShopItemName(Signed.ItemId));
		return true;
	}

	case EWishBookAction::Cancel:
	{
		if (!Pending.bValid)
		{
			OutLine = TEXT("No order is pending.");
			return false;
		}
		if (Pending.RequesterKey != PlayerKey && !bHost)
		{
			OutLine = FString::Printf(TEXT("Only %s or the host can cancel this order."), *Pending.RequesterName);
			return false;
		}
		const FCompanyPendingOrder Dropped = Pending;
		Pending = FCompanyPendingOrder();
		World->GetTimerManager().ClearTimer(ShopLapseHandle);
		CommitNetState();
		ShopTellAll(FString::Printf(TEXT("Order %s (%s) cancelled by %s. Nothing was spent."), *ShopRequisition(Dropped.RequisitionNo),
			*ShopItemName(Dropped.ItemId), *PlayerName));
		OutLine = TEXT("Order cancelled.");
		return true;
	}

	case EWishBookAction::Return:
	{
		const int32 Index = ShopReturns.IndexOfByPredicate([ItemId](const FShopReturn& Entry) { return Entry.Id == ItemId; });
		if (!Tuning.bFullRefundUntilGateOpens || Index == INDEX_NONE || !Director->IsInHangar())
		{
			OutLine = TEXT("Only what was bought in this Hangar visit can go back (the guarantee ends when the gate opens).");
			return false;
		}
		const FShopReturn Entry = ShopReturns[Index];
		if (Entry.BuyerKey != PlayerKey && !bHost)
		{
			OutLine = TEXT("Only the buyer or the host can return it.");
			return false;
		}
		ShopReturns.RemoveAt(Index);
		ShopSyncReturnables();
		if (!NetState.Company.OwnedIds.Contains(ItemId))
		{
			CommitNetState();
			OutLine = TEXT("That isn't fitted any more.");
			return false;
		}
		// Exactly what was charged goes back (never the current price)
		NetState.Company.OwnedIds.Remove(ItemId);
		NetState.Company.Bank += Entry.Price;
		++NetState.TubeSerial;
		CommitNetState();
		WriteSave(*FString::Printf(TEXT("Wish Book: returned %s"), *ItemId.ToString()));
		UE_LOG(LogCompany, Log, TEXT("[WishBook] %s returned %s: +%d, bank %d."), *PlayerName, *ItemId.ToString(), Entry.Price, NetState.Company.Bank);
		ShopTellAll(FString::Printf(TEXT("%s returned the %s: %s back in the bank. Gibby's 100%% Satisfaction Guarantee*."), *PlayerName,
			*ShopItemName(ItemId), *ShopMoney(Entry.Price)));
		OutLine = FString::Printf(TEXT("Returned: %s back in the bank."), *ShopMoney(Entry.Price));
		return true;
	}
	}
	return false;
}

void UCompanyComponent::ShopPay(FName Id, int32 Price, const FString& BuyerKey, const FString& BuyerName, const FString& SignerName)
{
	using namespace TTMCompanyShopLocal;

	const int32 Requisition = NetState.PendingOrder.bValid ? NetState.PendingOrder.RequisitionNo : 0;
	NetState.PendingOrder = FCompanyPendingOrder();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShopLapseHandle);
	}
	NetState.Company.Bank -= Price;
	NetState.Company.OwnedIds.AddUnique(Id);
	FShopReturn Entry;
	Entry.Id = Id;
	Entry.Price = Price;
	Entry.BuyerKey = BuyerKey;
	ShopReturns.RemoveAll([Id](const FShopReturn& Old) { return Old.Id == Id; });
	ShopReturns.Add(Entry);
	ShopSyncReturnables();
	++NetState.PaidSerial;
	++NetState.TubeSerial;
	CommitNetState();
	WriteSave(*FString::Printf(TEXT("Wish Book: bought %s"), *Id.ToString()));
	UE_LOG(LogCompany, Log, TEXT("[WishBook] %s bought %s for %d%s: bank %d."), *BuyerName, *Id.ToString(), Price,
		SignerName.IsEmpty() ? TEXT(" (solo)") : *FString::Printf(TEXT(", countersigned by %s"), *SignerName), NetState.Company.Bank);
	ShopTellAll(SignerName.IsEmpty()
		? FString::Printf(TEXT("%s bought the %s (%s). Fitted (mostly)."), *BuyerName, *ShopItemName(Id), *ShopMoney(Price))
		: FString::Printf(TEXT("%s countersigned %s: the %s (%s) is paid. Fitted (mostly)."), *SignerName, *ShopRequisition(Requisition),
			*ShopItemName(Id), *ShopMoney(Price)));
}

void UCompanyComponent::ShopLapse(int32 RequisitionNo)
{
	using namespace TTMCompanyShopLocal;

	FCompanyPendingOrder& Pending = NetState.PendingOrder;
	if (!HasServerAuthority() || !Pending.bValid || Pending.RequisitionNo != RequisitionNo)
	{
		return;
	}
	const FCompanyPendingOrder Dropped = Pending;
	Pending = FCompanyPendingOrder();
	CommitNetState();
	UE_LOG(LogCompany, Log, TEXT("[WishBook] Requisition %s lapsed."), *ShopRequisition(RequisitionNo));
	ShopHonk(Dropped.RequesterKey, ShopLapseHonkVolume);
	ShopTellAll(FString::Printf(TEXT("Order %s (%s) lapsed. Nothing was spent."), *ShopRequisition(RequisitionNo), *ShopItemName(Dropped.ItemId)));
}

void UCompanyComponent::ShopTellAll(const FString& Line) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// Every notice in the log too (the editor round: an order cleared with no log line saying why)
	UE_LOG(LogCompany, Log, TEXT("[WishBook] Notice to all: %s"), *Line);
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->ClientMessage(FString::Printf(TEXT("[Company] %s"), *Line));
		}
	}
}

void UCompanyComponent::ShopHonk(const FString& PlayerKey, float Volume) const
{
	APlayerController* PC = TTMCompanyShopLocal::ShopFindPlayer(GetWorld(), PlayerKey);
	USoundBase* Honk = Cast<USoundBase>(TTMVitalsFx::LoadAudioAsset(TEXT("SFX_RejectedHonk")));
	if (PC && Honk)
	{
		PC->ClientPlaySound(Honk, Volume, 1.0f);
	}
}

void UCompanyComponent::ShopHandleHangarChange()
{
	using namespace TTMCompanyShopLocal;

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const bool bInHangar = Director && Director->IsInHangar();
	if (bInHangar && !bShopVisitOpen)
	{
		ShopResetVisit(TEXT("Hangar entered"), true);
		bShopVisitOpen = true;
		UE_LOG(LogCompany, Log, TEXT("[WishBook] Hangar visit open: orders and returns until the gate opens."));
		return;
	}
	if (!bInHangar && bShopVisitOpen)
	{
		// The gate opened (or a debug jump): any pending order goes, and the guarantee ends
		const FCompanyPendingOrder Dropped = NetState.PendingOrder;
		ShopResetVisit(TEXT("the gate opened"), true);
		if (Dropped.bValid)
		{
			ShopTellAll(FString::Printf(TEXT("The gate opened: order %s (%s) cancelled. Nothing was spent."), *ShopRequisition(Dropped.RequisitionNo),
				*ShopItemName(Dropped.ItemId)));
		}
	}
}

void UCompanyComponent::ShopResetVisit(const TCHAR* Why, bool bCommit)
{
	const bool bChanged = NetState.PendingOrder.bValid || NetState.ReturnableIds.Num() > 0;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShopLapseHandle);
	}
	NetState.PendingOrder = FCompanyPendingOrder();
	ShopReturns.Reset();
	ShopSyncReturnables();
	bShopVisitOpen = false;
	if (bChanged)
	{
		UE_LOG(LogCompany, Log, TEXT("[WishBook] Visit closed (%s): no pending order, no returns."), Why ? Why : TEXT(""));
		if (bCommit)
		{
			CommitNetState();
		}
	}
}

void UCompanyComponent::ShopHandleLeave(AController* Exiting)
{
	using namespace TTMCompanyShopLocal;

	const APlayerState* PS = Exiting ? Exiting->PlayerState.Get() : nullptr;
	if (!PS || !NetState.PendingOrder.bValid)
	{
		return;
	}
	if (!IsPendingOrderBy(UCrewLossSubsystem::GetPlayerKey(PS)))
	{
		// Someone else left: the order stays for the rest (it lapses if nobody is left to countersign)
		UE_LOG(LogCompany, Log, TEXT("[WishBook] %s left with %s pending (%s's): the order stays; %d crew left to countersign."),
			*PS->GetPlayerName(), *ShopRequisition(NetState.PendingOrder.RequisitionNo), *NetState.PendingOrder.RequesterName,
			FMath::Max(0, GetShopCrewCount() - 2));
		return;
	}
	const FCompanyPendingOrder Dropped = NetState.PendingOrder;
	UE_LOG(LogCompany, Log, TEXT("[WishBook] Order %s (%s, %d) cleared: the requester %s left the session. Nothing was spent."),
		*ShopRequisition(Dropped.RequisitionNo), *Dropped.ItemId.ToString(), Dropped.Price, *Dropped.RequesterName);
	NetState.PendingOrder = FCompanyPendingOrder();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShopLapseHandle);
	}
	CommitNetState();
	ShopTellAll(FString::Printf(TEXT("%s left: order %s (%s) cancelled. Nothing was spent."), *Dropped.RequesterName,
		*ShopRequisition(Dropped.RequisitionNo), *ShopItemName(Dropped.ItemId)));
}

bool UCompanyComponent::RunShopDebugCommand(const FString& Command, const FString& Args, APlayerController* By, TArray<FString>& OutLines)
{
	using namespace TTMCompanyShopLocal;

#if UE_BUILD_SHIPPING
	return false;
#else
	auto Is = [&Command](const TCHAR* Name) { return Command.Equals(Name, ESearchCase::IgnoreCase); };
	const bool bHost = By && By->IsLocalController();
	const FString Key = (By && By->PlayerState) ? UCrewLossSubsystem::GetPlayerKey(By->PlayerState) : FString(TEXT("debug"));
	const FString Name = (By && By->PlayerState) ? By->PlayerState->GetPlayerName() : FString(TEXT("Debug"));
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);

	if (Is(TEXT("WishBookList")))
	{
		TArray<FName> Ids;
		TTMCatalogue::GetShopIds(Ids);
		OutLines.Add(FString::Printf(TEXT("%d in the book (%s) | %s | bank %s%s | crew %d%s"), Ids.Num(), *TTMCatalogue::GetSourceName(),
			(Director && Director->IsInHangar()) ? TEXT("in the Hangar") : TEXT("not in the Hangar (orders closed)"), *ShopMoney(NetState.Company.Bank),
			NetState.bCreditHold ? TEXT(" CREDIT HOLD") : TEXT(""), GetShopCrewCount(), GetShopCrewCount() <= 1 ? TEXT(" (solo: no countersign)") : TEXT("")));
		for (const FName& Id : Ids)
		{
			FWishBookItemView View;
			if (!TTMCatalogue::BuildItemView(this, Id, View))
			{
				continue;
			}
			const FString State = View.bOwned ? (View.bReturnable ? FString(TEXT("SOLD, RETURN open")) : FString(TEXT("SOLD")))
				: View.bLocked ? FString::Printf(TEXT("COMING SOON (%s)"), *View.Progress)
				: View.bCanOrder ? FString(TEXT("ORDER")) : FString::Printf(TEXT("refused: %s"), *View.OrderRefusal);
			OutLines.Add(FString::Printf(TEXT("  %s \"%s\" %s: %s"), *Id.ToString(), *View.Row.Name, *ShopMoney(View.Row.Price), *State));
		}
		const FCompanyPendingOrder& Pending = NetState.PendingOrder;
		if (Pending.bValid)
		{
			OutLines.Add(FString::Printf(TEXT("  Pending %s: %s wants %s (%s), %.0f s left"), *ShopRequisition(Pending.RequisitionNo), *Pending.RequesterName,
				*Pending.ItemId.ToString(), *ShopMoney(Pending.Price), FMath::Max(0.0, Pending.EndServerTime - ShopServerNow(GetWorld()))));
		}
		for (const FShopReturn& Entry : ShopReturns)
		{
			OutLines.Add(FString::Printf(TEXT("  Returnable: %s (paid %s)"), *Entry.Id.ToString(), *ShopMoney(Entry.Price)));
		}
		TArray<FString> Owned;
		for (const FName& Id : NetState.Company.OwnedIds)
		{
			Owned.Add(Id.ToString());
		}
		OutLines.Add(FString::Printf(TEXT("  Owned: %s"), Owned.Num() ? *FString::Join(Owned, TEXT(", ")) : TEXT("nothing yet")));
		return true;
	}

	auto RunAction = [&](EWishBookAction Action, FName Id)
	{
		FString Line;
		bool bMoney = false;
		ServerShopAction(Action, Id, Key, Name, bHost, Line, bMoney);
		if (bMoney)
		{
			ShopHonk(Key, 1.0f);
		}
		OutLines.Add(Line.IsEmpty() ? FString(TEXT("Nothing happened.")) : Line);
	};
	if (Is(TEXT("WishBookOrder")) || Is(TEXT("WishBookReturn")))
	{
		const FName Id = TTMCatalogue::ResolveId(Args);
		if (Id.IsNone())
		{
			OutLines.Add(FString::Printf(TEXT("%s <id> (WishBookList shows the ids; \"LavaLamp\" works)"), *Command));
			return true;
		}
		RunAction(Is(TEXT("WishBookOrder")) ? EWishBookAction::Order : EWishBookAction::Return, Id);
		return true;
	}
	if (Is(TEXT("WishBookSign")))
	{
		RunAction(EWishBookAction::Countersign, NAME_None);
		return true;
	}
	if (Is(TEXT("WishBookCancel")))
	{
		RunAction(EWishBookAction::Cancel, NAME_None);
		return true;
	}
	if (Is(TEXT("HangarOpen")))
	{
		// As the lever: the host's call
		if (!bHost)
		{
			OutLines.Add(TEXT("Only the host can open the gate."));
		}
		else if (!Director || !Director->ServerOpenGate(TEXT("HangarOpen")))
		{
			OutLines.Add(TEXT("Not in the Hangar (MissionStart <type> hangar enters it)."));
		}
		else
		{
			OutLines.Add(TEXT("The gate is open: Boarding."));
		}
		return true;
	}
	if (Is(TEXT("Give")) || Is(TEXT("Take")))
	{
		if (!bHost)
		{
			OutLines.Add(TEXT("Only the host can change the company."));
			return true;
		}
		const FName Id = TTMCatalogue::ResolveId(Args);
		if (Id.IsNone() || NetState.Slot == 0)
		{
			OutLines.Add(FString::Printf(TEXT("Company%s <id> (any catalogue id, free; for tests)"), *Command));
			return true;
		}
		const bool bGive = Is(TEXT("Give"));
		const bool bHad = NetState.Company.OwnedIds.Contains(Id);
		if (bGive)
		{
			NetState.Company.OwnedIds.AddUnique(Id);
		}
		else
		{
			NetState.Company.OwnedIds.Remove(Id);
		}
		ShopReturns.RemoveAll([Id](const FShopReturn& Entry) { return Entry.Id == Id; });
		ShopSyncReturnables();
		CommitNetState();
		WriteSave(*FString::Printf(TEXT("Company%s %s"), *Command, *Id.ToString()));
		OutLines.Add(FString::Printf(TEXT("%s %s%s."), bGive ? TEXT("Fitted") : TEXT("Removed"), *Id.ToString(), (bGive != bHad) ? TEXT("") : TEXT(" (no change)")));
		return true;
	}
	return false;
#endif
}
