// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/ShipDamageComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Repair/ShipRepairComponent.h"
#include "ToTheMoonGameMode.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "ShipDamage"

namespace TTMShipDamageLocal
{
	/** Server tick: fire spread and the Docked check do not need every frame (s). */
	constexpr float DamageServerTickSeconds = 0.1f;

	bool DamageIsValidZone(EShipDamageZone Zone)
	{
		return static_cast<int32>(Zone) >= 0 && static_cast<int32>(Zone) < ShipDamage::ZoneCount;
	}

	/** The phases in which the ship sits at the destination's clamps (the bill can freeze). */
	bool DamageIsDockedPhase(EMissionPhase Phase)
	{
		return Phase == EMissionPhase::Arrival || Phase == EMissionPhase::CargoUnload || Phase == EMissionPhase::ShoreLeave
			|| Phase == EMissionPhase::Refuel || Phase == EMissionPhase::Payout;
	}

	FString DamageZoneSummary(EShipDamageZone Zone, const FShipZoneNetState& State)
	{
		FString Text = FString::Printf(TEXT("%s %s"), ShipDamage::GetZoneId(Zone), ShipDamage::GetStateId(Zone, State.State));
		if (State.bOnFire)
		{
			Text += TEXT(" +FIRE");
		}
		if (State.JunkMask != 0)
		{
			Text += FString::Printf(TEXT(" +junk(%d)"), static_cast<int32>(State.JunkMask));
		}
		return Text;
	}

	/** Debug state words: Intact, Dent(ed), Bent, Patch(ed), Hole(d), Broken, Fix(ed). */
	bool DamageParseState(const FString& Word, EShipZoneState& OutState)
	{
		const FString W = Word.TrimStartAndEnd();
		if (W.Equals(TEXT("Intact"), ESearchCase::IgnoreCase) || W.Equals(TEXT("Ok"), ESearchCase::IgnoreCase)) { OutState = EShipZoneState::Intact; return true; }
		if (W.StartsWith(TEXT("Dent"), ESearchCase::IgnoreCase) || W.Equals(TEXT("Bent"), ESearchCase::IgnoreCase)) { OutState = EShipZoneState::Dented; return true; }
		if (W.StartsWith(TEXT("Patch"), ESearchCase::IgnoreCase)) { OutState = EShipZoneState::Patched; return true; }
		if (W.StartsWith(TEXT("Hole"), ESearchCase::IgnoreCase) || W.Equals(TEXT("Broken"), ESearchCase::IgnoreCase)) { OutState = EShipZoneState::Holed; return true; }
		if (W.StartsWith(TEXT("Fix"), ESearchCase::IgnoreCase) || W.Equals(TEXT("Riveted"), ESearchCase::IgnoreCase)) { OutState = EShipZoneState::Fixed; return true; }
		return false;
	}
}

UShipDamageComponent::UShipDamageComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = TTMShipDamageLocal::DamageServerTickSeconds;
	SetIsReplicatedByDefault(true);

	Zones.SetNum(ShipDamage::ZoneCount);
}

UShipDamageComponent* UShipDamageComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UShipDamageComponent>() : nullptr;
}

void UShipDamageComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UShipDamageComponent, Zones);
	DOREPLIFETIME(UShipDamageComponent, Status);
}

bool UShipDamageComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

float UShipDamageComponent::GetFireSpreadFraction(EShipDamageZone Zone) const
{
	const int32 Index = static_cast<int32>(Zone);
	if (Tuning.FireSpreadSeconds <= 0.0f || !Zones.IsValidIndex(Index) || !Zones[Index].bOnFire
		|| !NextFireSpreadTime.IsValidIndex(Index) || NextFireSpreadTime[Index] < 0.0)
	{
		return -1.0f;
	}
	const double Left = NextFireSpreadTime[Index] - GetServerNow();
	return FMath::Clamp(1.0f - static_cast<float>(Left / Tuning.FireSpreadSeconds), 0.0f, 1.0f);
}

double UShipDamageComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UShipDamageComponent::BeginPlay()
{
	Super::BeginPlay();

	if (Zones.Num() != ShipDamage::ZoneCount)
	{
		Zones.SetNum(ShipDamage::ZoneCount);
	}

	// Seed what the events last reported with what is here now (Docs/Gotchas.md: initial replicated values arrive before
	// BeginPlay and never fire OnRep)
	LastBroadcastZones = Zones;
	LastBroadcastHull = Status.Hull;
	bLastBroadcastTowed = Status.bTowed;

	if (!HasServerAuthority())
	{
		SetComponentTickEnabled(false);
		return;
	}

	Random.Initialize(FMath::Rand());
	NextFireSpreadTime.Init(-1.0, ShipDamage::ZoneCount);
	LoadTuning(EMissionRunType::Cargo);
	ResetZones(true, TEXT("begin play"));

	AActor* Owner = GetOwner();
	if (UMissionDirectorComponent* Director = Owner ? Owner->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.AddDynamic(this, &UShipDamageComponent::HandleMissionStarted);
	}
	else
	{
		UE_LOG(LogShipDamage, Error, TEXT("[Damage] No mission director on %s: the ship is never reset or billed."), *GetNameSafe(Owner));
	}

	// F4c: galley trash from an asteroid field lands on the windshield (the field fires this on the server only)
	if (UAsteroidFieldComponent* Field = Owner ? Owner->FindComponentByClass<UAsteroidFieldComponent>() : nullptr)
	{
		Field->OnJunkContact.AddDynamic(this, &UShipDamageComponent::HandleAsteroidJunk);
	}
}

void UShipDamageComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Owner = GetOwner())
	{
		if (UMissionDirectorComponent* Director = Owner->FindComponentByClass<UMissionDirectorComponent>())
		{
			Director->OnMissionStarted.RemoveDynamic(this, &UShipDamageComponent::HandleMissionStarted);
		}
		if (UAsteroidFieldComponent* Field = Owner->FindComponentByClass<UAsteroidFieldComponent>())
		{
			Field->OnJunkContact.RemoveDynamic(this, &UShipDamageComponent::HandleAsteroidJunk);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UShipDamageComponent::HandleAsteroidJunk(int32 RockIndex, uint8 JunkBit)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// Adds this piece to whatever is already stuck there (no price, no hull loss: F4.7)
	const uint8 Current = Zones.IsValidIndex(static_cast<int32>(EShipDamageZone::Nose)) ? Zones[static_cast<int32>(EShipDamageZone::Nose)].JunkMask : 0;
	SetNoseJunk(Current | (JunkBit & ShipDamage::JunkAll), FName(TEXT("AsteroidJunk")));
}

void UShipDamageComponent::LoadTuning(EMissionRunType RunType)
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	Tuning = Template->DamageTuning;
	Tuning.HullMax = FMath::Max(1, Tuning.HullMax);
}

void UShipDamageComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// Per-mission reset (Docs/Gotchas.md): the ship starts every mission repaired, the bill open, not towed
	LoadTuning(RunType);
	Random.Initialize(FMath::Rand());
	ResetZones(true, TEXT("mission start"));
}

void UShipDamageComponent::ResetZones(bool bClearTow, const TCHAR* Why)
{
	if (!HasServerAuthority())
	{
		return;
	}

	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		// Keep the hit counter: it only ever goes up, so a reset never replays a hit burst (Docs/Gotchas.md)
		const uint8 KeepSerial = Zones.IsValidIndex(Index) ? Zones[Index].HitSerial : 0;
		FShipZoneNetState Fresh;
		Fresh.HitSerial = KeepSerial;
		if (Zones.IsValidIndex(Index))
		{
			Zones[Index] = Fresh;
		}
	}
	NextFireSpreadTime.Init(-1.0, ShipDamage::ZoneCount);

	if (bClearTow)
	{
		Status = FShipDamageStatus();
	}
	else if (!Status.bBillFrozen)
	{
		Status.bTowed = false;
	}

	RecomputeHull(NAME_None);
	MarkDirty();
	BroadcastChanges();
	UE_LOG(LogShipDamage, Log, TEXT("[Damage] Every zone intact (%s): hull %d/%d."), Why, Status.Hull, Status.HullMax);
}

// ---------------------------------------------------------------------------------------------------------------
// Server API

EShipZoneState UShipDamageComponent::ApplyHit(EShipDamageZone Zone, EShipHitSeverity Severity, FName Source)
{
	if (!HasServerAuthority() || !TTMShipDamageLocal::DamageIsValidZone(Zone))
	{
		return EShipZoneState::Intact;
	}

	const int32 Index = static_cast<int32>(Zone);
	const FShipZoneNetState Old = Zones[Index];
	FShipZoneNetState Next = Old;

	if (Severity == EShipHitSeverity::Heavy)
	{
		Next.State = EShipZoneState::Holed;
	}
	else
	{
		switch (Old.State)
		{
		case EShipZoneState::Intact:
		case EShipZoneState::Fixed:		Next.State = EShipZoneState::Dented; break;
		case EShipZoneState::Dented:
		case EShipZoneState::Patched:	Next.State = EShipZoneState::Holed; break;	// a second hit holes a dent; a patch pops
		default:						break;										// already Holed / Broken
		}
	}
	Next.HitSerial = Old.HitSerial == MAX_uint8 ? 1 : Old.HitSerial + 1;

	// Any hit that leaves a cabin or the engine bay Holed and not burning may start a fire, a further hit on an open hole
	// included (Docs/Economy.md, FireChance.*; the same rule as Tools/EconomySim/damage_sim.py hit())
	float FireRoll = -1.0f;
	const float FireChance = Tuning.GetFireChance(Zone);
	if (Next.State == EShipZoneState::Holed && !Next.bOnFire && FireChance > 0.0f)
	{
		FireRoll = Random.FRand();
		Next.bOnFire = FireRoll < FireChance;
	}

	UE_LOG(LogShipDamage, Log, TEXT("[Damage] Hit %s (%s, %s): %s -> %s%s."), ShipDamage::GetZoneId(Zone),
		Severity == EShipHitSeverity::Heavy ? TEXT("heavy") : TEXT("light"), *Source.ToString(),
		ShipDamage::GetStateId(Zone, Old.State), ShipDamage::GetStateId(Zone, Next.State),
		FireRoll < 0.0f ? TEXT("") : *FString::Printf(TEXT(", fire roll %.2f vs %.2f%s"), FireRoll, FireChance, Next.bOnFire ? TEXT(": ON FIRE") : TEXT("")));

	CommitZone(Zone, Next, Source);
	OnZoneHit.Broadcast(Zone, Severity, Source);
	return Zones[Index].State;
}

bool UShipDamageComponent::SetZoneState(EShipDamageZone Zone, EShipZoneState NewState, FName Source)
{
	if (!HasServerAuthority() || !TTMShipDamageLocal::DamageIsValidZone(Zone))
	{
		return false;
	}
	if (NewState == EShipZoneState::Patched && ShipDamage::IsPartZone(Zone))
	{
		UE_LOG(LogShipDamage, Warning, TEXT("[Damage] %s cannot be Patched (parts are fixed from outside only); refused (%s)."),
			ShipDamage::GetZoneId(Zone), *Source.ToString());
		return false;
	}

	FShipZoneNetState Next = Zones[static_cast<int32>(Zone)];
	if (Next.State == NewState)
	{
		return true;
	}
	UE_LOG(LogShipDamage, Log, TEXT("[Damage] %s set %s -> %s (%s)."), ShipDamage::GetZoneId(Zone),
		ShipDamage::GetStateId(Zone, Next.State), ShipDamage::GetStateId(Zone, NewState), *Source.ToString());
	Next.State = NewState;
	CommitZone(Zone, Next, Source);
	return true;
}

bool UShipDamageComponent::SetZoneFixed(EShipDamageZone Zone, EShipZoneFixedBy FixedBy, FName Source)
{
	if (!HasServerAuthority() || !TTMShipDamageLocal::DamageIsValidZone(Zone))
	{
		return false;
	}
	FShipZoneNetState Next = Zones[static_cast<int32>(Zone)];
	const EShipZoneFixedBy Look = FixedBy == EShipZoneFixedBy::None ? ShipDamage::GetDefaultFixedBy(Zone) : FixedBy;
	if (Next.State == EShipZoneState::Fixed && Next.FixedBy == Look)
	{
		return true;
	}
	UE_LOG(LogShipDamage, Log, TEXT("[Damage] %s set %s -> Fixed, %s (%s)."), ShipDamage::GetZoneId(Zone),
		ShipDamage::GetStateId(Zone, Next.State), ShipDamage::GetFixedById(Look), *Source.ToString());
	Next.State = EShipZoneState::Fixed;
	Next.FixedBy = Look;
	CommitZone(Zone, Next, Source);
	return true;
}

bool UShipDamageComponent::SetZoneOnFire(EShipDamageZone Zone, bool bOnFire, FName Source)
{
	if (!HasServerAuthority() || !TTMShipDamageLocal::DamageIsValidZone(Zone))
	{
		return false;
	}
	if (bOnFire && !ShipDamage::CanZoneBurn(Zone))
	{
		return false;
	}

	FShipZoneNetState Next = Zones[static_cast<int32>(Zone)];
	if (Next.bOnFire == bOnFire)
	{
		return true;
	}
	UE_LOG(LogShipDamage, Log, TEXT("[Damage] %s fire %s (%s)."), ShipDamage::GetZoneId(Zone), bOnFire ? TEXT("STARTED") : TEXT("out"), *Source.ToString());
	Next.bOnFire = bOnFire;
	CommitZone(Zone, Next, Source);
	return true;
}

void UShipDamageComponent::SetNoseJunk(uint8 JunkMask, FName Source)
{
	if (!HasServerAuthority())
	{
		return;
	}
	FShipZoneNetState Next = Zones[static_cast<int32>(EShipDamageZone::Nose)];
	const uint8 Clamped = JunkMask & ShipDamage::JunkAll;
	if (Next.JunkMask == Clamped)
	{
		return;
	}
	UE_LOG(LogShipDamage, Log, TEXT("[Damage] Windshield junk %d -> %d (%s)."), static_cast<int32>(Next.JunkMask), static_cast<int32>(Clamped), *Source.ToString());
	// F7a: the first piece lands on the pilot's front pane, the second on the pilot's side pane
	Next.JunkSpots = ShipDamage::AssignJunkSpots(Next.JunkMask, Next.JunkSpots, Clamped);
	Next.JunkMask = Clamped;
	CommitZone(EShipDamageZone::Nose, Next, Source);
}

void UShipDamageComponent::ClearNoseJunkPiece(uint8 PieceBit, FName Source)
{
	if (!HasServerAuthority())
	{
		return;
	}
	const uint8 Current = Zones[static_cast<int32>(EShipDamageZone::Nose)].JunkMask;
	SetNoseJunk(Current & ~PieceBit, Source);
}

void UShipDamageComponent::RepairAll(FName Source)
{
	if (!HasServerAuthority())
	{
		return;
	}
	ResetZones(false, *FString::Printf(TEXT("repair all, %s"), *Source.ToString()));
}

void UShipDamageComponent::CommitZone(EShipDamageZone Zone, const FShipZoneNetState& NewState, FName Source)
{
	const int32 Index = static_cast<int32>(Zone);
	if (!Zones.IsValidIndex(Index))
	{
		return;
	}

	const FShipZoneNetState Old = Zones[Index];
	FShipZoneNetState Next = NewState;
	if (!ShipDamage::CanZoneBurn(Zone))
	{
		Next.bOnFire = false;
	}
	if (Zone != EShipDamageZone::Nose)
	{
		Next.JunkMask = 0;
		Next.JunkSpots = 0;
	}
	// F6b: FixedBy is only kept while Fixed (a plain SetZoneState(Fixed) gets the zone's default look)
	if (Next.State != EShipZoneState::Fixed)
	{
		Next.FixedBy = EShipZoneFixedBy::None;
	}
	else if (Next.FixedBy == EShipZoneFixedBy::None)
	{
		Next.FixedBy = ShipDamage::GetDefaultFixedBy(Zone);
	}

	// The marks that stay for the mission: the worst state reached, and "has burned"
	if (ShipDamage::GetStateSeverity(Next.State) > ShipDamage::GetStateSeverity(Next.WorstState))
	{
		Next.WorstState = Next.State;
	}
	Next.bScorched |= Next.bOnFire;

	// Fire spread clock: starts when the fire starts, stops when it goes out
	if (NextFireSpreadTime.Num() != ShipDamage::ZoneCount)
	{
		NextFireSpreadTime.Init(-1.0, ShipDamage::ZoneCount);
	}
	if (Next.bOnFire && !Old.bOnFire)
	{
		NextFireSpreadTime[Index] = Tuning.FireSpreadSeconds > 0.0f ? GetServerNow() + Tuning.FireSpreadSeconds : -1.0;
	}
	else if (!Next.bOnFire)
	{
		NextFireSpreadTime[Index] = -1.0;
	}

	Zones[Index] = Next;
	RecomputeHull(Source);
	MarkDirty();
	BroadcastChanges();
}

void UShipDamageComponent::RecomputeHull(FName Source)
{
	int32 Loss = 0;
	for (int32 Index = 0; Index < Zones.Num() && Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		Loss += Tuning.GetHullLoss(Zone, Zones[Index].State, Zones[Index].bOnFire);
	}
	Status.HullMax = FMath::Max(1, Tuning.HullMax);
	Status.Hull = FMath::Clamp(Status.HullMax - Loss, 0, Status.HullMax);

	if (Status.Hull > 0 || Status.bTowed || Status.bBillFrozen || !HasServerAuthority())
	{
		return;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsMissionActive())
	{
		return;
	}

	// Hull at zero before the clamps: the Gopher Recovery Tug tows the ship in. The run carries on to Payout (it never
	// fails); the bill becomes one tow line and the results get the TOWED stamp (Docs/Economy.md, "Tow").
	Status.bTowed = true;
	UE_LOG(LogShipDamage, Warning, TEXT("[Damage] Hull at 0 (%s): the Gopher Recovery Tug is called. The run is TOWED (tow fee %d replaces the repair bill)."),
		*Source.ToString(), Tuning.TowFee);
	NotifyAllPlayers(FString::Printf(TEXT("[Ship] Hull at zero! Gibby has called the Gopher Recovery Tug. Tow and yard repairs: %s."),
		*FText::AsNumber(Tuning.TowFee).ToString()));
}

bool UShipDamageComponent::ServerTowForCrewLoss()
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!HasServerAuthority() || Status.bTowed || Status.bBillFrozen || !Director || !Director->IsMissionActive())
	{
		return false;
	}
	// Stage 17 V3.8: the same tow as hull 0 (TOWED stamp, one tow line at the freeze), its own notice
	Status.bTowed = true;
	UE_LOG(LogShipDamage, Warning, TEXT("[Damage] Crew lost: the Gopher Recovery Tug is called. The run is TOWED (tow fee %d replaces the repair bill)."),
		Tuning.TowFee);
	NotifyAllPlayers(TEXT("[Ship] Gibby has called the Gopher Recovery Tug. Nobody answered the radio."));
	MarkDirty();
	BroadcastChanges();
	return true;
}

void UShipDamageComponent::NotifyAllPlayers(const FString& Message) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->ClientMessage(Message);
		}
	}
}

void UShipDamageComponent::MarkDirty()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: tick (fire spread, the Docked freeze)

void UShipDamageComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (HasServerAuthority())
	{
		ServerTick(GetServerNow());
	}
}

void UShipDamageComponent::ServerTick(double Now)
{
	// Fire spread: every FireSpreadSeconds a fire burns, it hits one neighbouring zone once (a light hit)
	if (Tuning.FireSpreadSeconds > 0.0f && NextFireSpreadTime.Num() == ShipDamage::ZoneCount)
	{
		for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
		{
			if (!Zones[Index].bOnFire || NextFireSpreadTime[Index] < 0.0 || Now < NextFireSpreadTime[Index])
			{
				continue;
			}
			NextFireSpreadTime[Index] = Now + Tuning.FireSpreadSeconds;

			const EShipDamageZone Burning = ShipDamage::ZoneFromIndex(Index);
			TArray<EShipDamageZone> Neighbours;
			ShipDamage::GetFireNeighbours(Burning, Neighbours);
			if (Neighbours.Num() > 0)
			{
				const EShipDamageZone Target = Neighbours[Random.RandRange(0, Neighbours.Num() - 1)];
				UE_LOG(LogShipDamage, Log, TEXT("[Damage] The %s fire spreads to %s."), ShipDamage::GetZoneId(Burning), ShipDamage::GetZoneId(Target));
				ApplyHit(Target, EShipHitSeverity::Light, FName(*FString::Printf(TEXT("FireSpread from %s"), ShipDamage::GetZoneId(Burning))));
			}
		}
	}

	// The bill reads the zones when the docking clamps lock (Docs/Economy.md, decision 1)
	if (!Status.bBillFrozen && IsDockedForBill())
	{
		FreezeBillIfOpen(TEXT("docking clamps locked"));
	}
}

bool UShipDamageComponent::IsDockedForBill() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	// The phase check keeps a freshly started mission (the nav still shows the last Docked frame) from freezing at once
	return Director && Nav && Director->IsMissionActive() && TTMShipDamageLocal::DamageIsDockedPhase(Director->GetCurrentPhase())
		&& Nav->GetNavMode() == EShipNavMode::Docked;
}

void UShipDamageComponent::FreezeBillIfOpen(const TCHAR* Why)
{
	if (!HasServerAuthority() || Status.bBillFrozen)
	{
		return;
	}
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsMissionActive())
	{
		return;
	}

	const EMissionPhase Phase = Director->GetCurrentPhase();
	int32 Total = 0;
	int32 LineCount = 0;

	// Freeze first: RecordFee fires the ledger event, and nothing it triggers may bill twice
	Status.bBillFrozen = true;
	Status.HullAtFreeze = Status.Hull;

	TArray<FDamageBillLine> Lines;
	BuildBillLines(Status.bTowed, Lines);
	for (const FDamageBillLine& Line : Lines)
	{
		Director->RecordFee(Phase, Line.Reason, Line.Amount, EMissionFeeCategory::ShipRepairs);
		Total += Line.Amount;
		++LineCount;
	}
	Status.FrozenBill = Total;

	UE_LOG(LogShipDamage, Log, TEXT("[Damage] Repair bill frozen (%s, %s): %d line(s), %d credits, hull %d/%d%s."), Why,
		*UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString(), LineCount, Total, Status.Hull, Status.HullMax,
		Status.bTowed ? TEXT(", TOWED") : TEXT(""));

	// Design call (F3): the depot fire crew (or the tug's yard) puts out whatever still burns once it has been billed
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		if (Zones[Index].bOnFire)
		{
			FShipZoneNetState Next = Zones[Index];
			Next.bOnFire = false;
			CommitZone(ShipDamage::ZoneFromIndex(Index), Next, TEXT("DepotFireCrew"));
		}
	}

	MarkDirty();
	BroadcastChanges();
}

void UShipDamageComponent::BuildBillLines(bool bTowed, TArray<FDamageBillLine>& OutLines) const
{
	OutLines.Reset();
	if (bTowed)
	{
		// One flat line replaces every zone and fire line
		if (Tuning.TowFee > 0)
		{
			OutLines.Add({ LOCTEXT("FeeTow", "Recovery tug: tow and yard repairs"), Tuning.TowFee });
		}
		return;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	for (int32 Index = 0; Index < ShipDamage::ZoneCount && Index < Zones.Num(); ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const int32 Price = Tuning.GetRepairPrice(Zone, Zones[Index].State);
		if (Price > 0)
		{
			// F5.10: a taped hole bills as a hole, worded "hole (taped over)" (the yard does not count tape as a repair)
			const bool bTaped = Repair && Zones[Index].State == EShipZoneState::Holed && Repair->IsZoneTaped(Zone);
			const FText StateText = bTaped
				? FText::Format(LOCTEXT("FeeZoneTaped", "{0} (taped over)"), ShipDamage::GetStateDisplayName(Zone, Zones[Index].State))
				: ShipDamage::GetStateDisplayName(Zone, Zones[Index].State);
			OutLines.Add({ FText::Format(LOCTEXT("FeeZoneRepair", "{0}: {1}"), ShipDamage::GetZoneDisplayName(Zone), StateText), Price });
		}
	}
	for (int32 Index = 0; Index < ShipDamage::ZoneCount && Index < Zones.Num(); ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const int32 Fee = Tuning.GetZone(Zone).FireCrewFee;
		if (Zones[Index].bOnFire && Fee > 0)
		{
			OutLines.Add({ FText::Format(LOCTEXT("FeeFireCrew", "Depot fire crew: {0}"), ShipDamage::GetZoneDisplayName(Zone)), Fee });
		}
	}
}

int32 UShipDamageComponent::EstimateOpenBill(bool bAsTowed) const
{
	if (Status.bBillFrozen)
	{
		return 0;
	}
	TArray<FDamageBillLine> Lines;
	BuildBillLines(Status.bTowed || bAsTowed, Lines);
	int32 Total = 0;
	for (const FDamageBillLine& Line : Lines)
	{
		Total += Line.Amount;
	}
	return Total;
}

// ---------------------------------------------------------------------------------------------------------------
// Any side

FShipZoneNetState UShipDamageComponent::GetZoneState(EShipDamageZone Zone) const
{
	const int32 Index = static_cast<int32>(Zone);
	return Zones.IsValidIndex(Index) ? Zones[Index] : FShipZoneNetState();
}

float UShipDamageComponent::GetHullIntegrity01() const
{
	return Status.HullMax > 0 ? FMath::Clamp(static_cast<float>(Status.Hull) / static_cast<float>(Status.HullMax), 0.0f, 1.0f) : 1.0f;
}

bool UShipDamageComponent::IsZoneLeakingAir(EShipDamageZone Zone) const
{
	if (!ShipDamage::CanZoneLeakAir(Zone) || GetZoneState(Zone).State != EShipZoneState::Holed)
	{
		return false;
	}
	// Docked (or the bill already sent): the yard has the ship, no leak
	if (Status.bBillFrozen || IsDockedForBill())
	{
		return false;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	return !(Repair && Repair->IsLeakSuppressed(Zone));
}

bool UShipDamageComponent::GetLeakingZones(TArray<EShipDamageZone>& OutZones) const
{
	OutZones.Reset();
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (IsZoneLeakingAir(Zone))
		{
			OutZones.Add(Zone);
		}
	}
	return OutZones.Num() > 0;
}

bool UShipDamageComponent::IsAnyZoneOnFire() const
{
	return Zones.ContainsByPredicate([](const FShipZoneNetState& State) { return State.bOnFire; });
}

void UShipDamageComponent::OnRep_Zones()
{
	BroadcastChanges();
}

void UShipDamageComponent::OnRep_Status()
{
	BroadcastChanges();
}

void UShipDamageComponent::BroadcastChanges()
{
	if (LastBroadcastZones.Num() != Zones.Num())
	{
		LastBroadcastZones.SetNum(Zones.Num());
	}
	for (int32 Index = 0; Index < Zones.Num(); ++Index)
	{
		if (Zones[Index] != LastBroadcastZones[Index])
		{
			LastBroadcastZones[Index] = Zones[Index];
			OnZoneChanged.Broadcast(ShipDamage::ZoneFromIndex(Index));
		}
	}
	if (Status.Hull != LastBroadcastHull)
	{
		LastBroadcastHull = Status.Hull;
		OnHullChanged.Broadcast(Status.Hull);
	}
	if (Status.bTowed != bLastBroadcastTowed)
	{
		bLastBroadcastTowed = Status.bTowed;
		if (Status.bTowed)
		{
			OnShipTowed.Broadcast();
		}
	}
}

FString UShipDamageComponent::BuildDamageLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	OutColor = FLinearColor::White;
	const UShipDamageComponent* Damage = Get(WorldContextObject);
	if (!Damage)
	{
		return FString();
	}

	TArray<FString> Parts;
	bool bAnyHole = false;
	bool bAnyFire = false;
	for (int32 Index = 0; Index < Damage->Zones.Num() && Index < ShipDamage::ZoneCount; ++Index)
	{
		const FShipZoneNetState& State = Damage->Zones[Index];
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const bool bDamaged = State.State != EShipZoneState::Intact && State.State != EShipZoneState::Fixed;
		if (!bDamaged && !State.bOnFire && State.JunkMask == 0)
		{
			continue;
		}
		Parts.Add(TTMShipDamageLocal::DamageZoneSummary(Zone, State));
		bAnyHole |= State.State == EShipZoneState::Holed;
		bAnyFire |= State.bOnFire;
	}

	const FShipDamageStatus& S = Damage->Status;
	if (Parts.Num() == 0 && !S.bBillFrozen && !S.bTowed)
	{
		return FString();
	}

	FString Line = FString::Printf(TEXT("Hull %d%%"), FMath::RoundToInt(Damage->GetHullIntegrity01() * 100.0f));
	if (Parts.Num() > 0)
	{
		Line += TEXT(" | ") + FString::Join(Parts, TEXT(" | "));
	}
	if (S.bBillFrozen)
	{
		Line += FString::Printf(TEXT(" | bill frozen: %d"), S.FrozenBill);
	}
	if (S.bTowed)
	{
		Line += TEXT(" | TOWED");
	}

	if (S.bTowed || bAnyFire)
	{
		OutColor = FLinearColor(1.0f, 0.25f, 0.25f);
	}
	else if (bAnyHole)
	{
		OutColor = FLinearColor(1.0f, 0.55f, 0.1f);
	}
	return Line;
}

void UShipDamageComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	OutLines.Add(FString::Printf(TEXT("Hull %d/%d | bill %s%s | towed %s"), Status.Hull, Status.HullMax,
		Status.bBillFrozen ? TEXT("frozen ") : TEXT("open"),
		Status.bBillFrozen ? *FString::Printf(TEXT("(%d credits, hull %d at the freeze)"), Status.FrozenBill, Status.HullAtFreeze) : TEXT(""),
		Status.bTowed ? TEXT("YES") : TEXT("no")));
	for (int32 Index = 0; Index < Zones.Num() && Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const FShipZoneNetState& State = Zones[Index];
		FString Line = FString::Printf(TEXT("  %-15s %-8s%s%s | worst %s | hits %d"), ShipDamage::GetZoneId(Zone),
			ShipDamage::GetStateId(Zone, State.State), State.bOnFire ? TEXT(" FIRE") : TEXT(""), State.bScorched ? TEXT(" scorched") : TEXT(""),
			ShipDamage::GetStateId(Zone, State.WorstState), static_cast<int32>(State.HitSerial));
		if (Zone == EShipDamageZone::Nose)
		{
			Line += FString::Printf(TEXT(" | junk %d"), static_cast<int32>(State.JunkMask));
		}
		if (HasServerAuthority())
		{
			Line += FString::Printf(TEXT(" | price %d, loss %d"), Tuning.GetRepairPrice(Zone, State.State), Tuning.GetHullLoss(Zone, State.State, State.bOnFire));
			if (State.bOnFire && NextFireSpreadTime.IsValidIndex(Index) && NextFireSpreadTime[Index] >= 0.0)
			{
				Line += FString::Printf(TEXT(", spreads in %.0f s"), FMath::Max(0.0, NextFireSpreadTime[Index] - GetServerNow()));
			}
		}
		OutLines.Add(Line);
	}
}

void UShipDamageComponent::RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
#if !UE_BUILD_SHIPPING
	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("server only."));
		return;
	}

	const FName Source(*FString::Printf(TEXT("Debug %s"), *GetNameSafe(From ? From->PlayerState.Get() : nullptr)));
	TArray<FString> Words;
	Args.ParseIntoArrayWS(Words);

	if (Command.Equals(TEXT("Status"), ESearchCase::IgnoreCase))
	{
		GetDebugLines(OutLines);
		return;
	}

	if (Command.Equals(TEXT("RepairAll"), ESearchCase::IgnoreCase))
	{
		RepairAll(Source);
		OutLines.Add(FString::Printf(TEXT("every zone intact, hull %d/%d%s."), Status.Hull, Status.HullMax,
			Status.bBillFrozen ? TEXT(" (the bill is already frozen: it does not change)") : TEXT("")));
		return;
	}

	EShipDamageZone Zone = EShipDamageZone::Nose;
	if (Words.Num() < 1 || !ShipDamage::ParseZone(Words[0], Zone))
	{
		OutLines.Add(TEXT("usage: ShipDamage <Zone> <Intact|Dented|Patched|Holed|Broken|Fixed|Fire|NoFire|Junk [tray|tape|foil]|NoJunk|Taped|NoTape|Rail|NoRail>, ShipHit <Zone> [heavy]. Zones: Nose, CabinPort, CabinStarboard, CargoHold (Hold), EngineBay, ThrusterLeft, ThrusterRight, Antenna."));
		return;
	}

	if (Command.Equals(TEXT("Hit"), ESearchCase::IgnoreCase))
	{
		const bool bHeavy = Words.Num() > 1 && Words[1].Equals(TEXT("heavy"), ESearchCase::IgnoreCase);
		ApplyHit(Zone, bHeavy ? EShipHitSeverity::Heavy : EShipHitSeverity::Light, Source);
		OutLines.Add(FString::Printf(TEXT("%s | hull %d/%d%s"), *TTMShipDamageLocal::DamageZoneSummary(Zone, GetZoneState(Zone)),
			Status.Hull, Status.HullMax, Status.bTowed ? TEXT(" | TOWED") : TEXT("")));
		return;
	}

	if (!Command.Equals(TEXT("Damage"), ESearchCase::IgnoreCase))
	{
		OutLines.Add(FString::Printf(TEXT("unknown command %s."), *Command));
		return;
	}

	const FString What = Words.Num() > 1 ? Words[1] : FString();
	bool bOk = true;
	EShipZoneState NewState = EShipZoneState::Intact;
	if (What.Equals(TEXT("Fire"), ESearchCase::IgnoreCase) || What.Equals(TEXT("OnFire"), ESearchCase::IgnoreCase))
	{
		bOk = SetZoneOnFire(Zone, true, Source);
		if (!bOk)
		{
			OutLines.Add(FString::Printf(TEXT("%s cannot burn (only the cabins and the engine bay)."), ShipDamage::GetZoneId(Zone)));
			return;
		}
	}
	else if (What.Equals(TEXT("NoFire"), ESearchCase::IgnoreCase) || What.Equals(TEXT("Out"), ESearchCase::IgnoreCase))
	{
		SetZoneOnFire(Zone, false, Source);
	}
	else if (What.Equals(TEXT("Junk"), ESearchCase::IgnoreCase) || What.Equals(TEXT("NoJunk"), ESearchCase::IgnoreCase))
	{
		if (Zone != EShipDamageZone::Nose)
		{
			OutLines.Add(TEXT("junk only sticks to the Nose."));
			return;
		}
		uint8 Mask = What.Equals(TEXT("NoJunk"), ESearchCase::IgnoreCase) ? 0 : ShipDamage::JunkAll;
		if (Mask != 0 && Words.Num() > 2)
		{
			const FString Piece = Words[2];
			Mask = Piece.Equals(TEXT("tray"), ESearchCase::IgnoreCase) ? ShipDamage::JunkTray
				: Piece.Equals(TEXT("tape"), ESearchCase::IgnoreCase) ? ShipDamage::JunkTape
				: Piece.Equals(TEXT("foil"), ESearchCase::IgnoreCase) ? ShipDamage::JunkFoil : ShipDamage::JunkAll;
			Mask |= GetZoneState(Zone).JunkMask;
		}
		SetNoseJunk(Mask, Source);
	}
	else if (What.Equals(TEXT("Taped"), ESearchCase::IgnoreCase) || What.Equals(TEXT("NoTape"), ESearchCase::IgnoreCase)
		|| What.Equals(TEXT("Rail"), ESearchCase::IgnoreCase) || What.Equals(TEXT("NoRail"), ESearchCase::IgnoreCase))
	{
		// F5d (Docs/ShipFlightDamage_Plan.md F5.16): the repair component's tape on Zone, or the hold's rail
		UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		if (!Repair)
		{
			OutLines.Add(TEXT("no repair component (game state is not AToTheMoonGameState)."));
			return;
		}
		if (What.Equals(TEXT("Taped"), ESearchCase::IgnoreCase) || What.Equals(TEXT("NoTape"), ESearchCase::IgnoreCase))
		{
			Repair->DebugSetTape(Zone, What.Equals(TEXT("Taped"), ESearchCase::IgnoreCase), OutLines);
		}
		else
		{
			Repair->DebugSetRail(What.Equals(TEXT("Rail"), ESearchCase::IgnoreCase), OutLines);
		}
		return;
	}
	else if (TTMShipDamageLocal::DamageParseState(What, NewState))
	{
		bOk = SetZoneState(Zone, NewState, Source);
		if (!bOk)
		{
			OutLines.Add(FString::Printf(TEXT("%s cannot be %s (parts have no Patched state)."), ShipDamage::GetZoneId(Zone), *What));
			return;
		}
	}
	else
	{
		OutLines.Add(FString::Printf(TEXT("unknown state \"%s\": Intact, Dented, Patched, Holed (Broken), Fixed, Fire, NoFire, Junk [tray|tape|foil], NoJunk, Taped, NoTape, Rail, NoRail."), *What));
		return;
	}

	OutLines.Add(FString::Printf(TEXT("%s | hull %d/%d%s%s"), *TTMShipDamageLocal::DamageZoneSummary(Zone, GetZoneState(Zone)),
		Status.Hull, Status.HullMax, Status.bTowed ? TEXT(" | TOWED") : TEXT(""),
		Status.bBillFrozen ? TEXT(" | bill already frozen: no change to it") : TEXT("")));
#endif
}

#undef LOCTEXT_NAMESPACE
