// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "Vitals/CrewVitalsRecords.h"
#include "Vitals/CrewSpectate.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/OutsideStateComponent.h"
#include "Flight/PilotSeat.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Physics/CrewBodyBridge.h"
#include "Physics/GrabberComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Mission/MissionDirectorComponent.h"
#include "Net/UnrealNetwork.h"

DEFINE_LOG_CATEGORY(LogVitals);

namespace TTMCrewVitalsLocal
{
	/** The server ticks the vitals this often (s): 10 Hz. */
	constexpr float CrewVitalsTickSeconds = 0.1f;

	/** The owner gets a fresh sample at least this often (s), and at once when a rate or the air changes. */
	constexpr double CrewVitalsSampleSeconds = 1.0;

	/** The owner counts a sample forward at most this long (s): a stalled connection doesn't run the row off. */
	constexpr double CrewVitalsMaxExtrapolateSeconds = 5.0;

	/** Under this a vital counts as not full for the row (it is shown). */
	constexpr float CrewVitalsFullBelow = 99.5f;

	/** The row's low sections blink at this rate (Hz). */
	constexpr double CrewVitalsBlinkHz = 2.0;

	/** The pilot line's tank time step (s). */
	constexpr float CrewVitalsOutsideStepSeconds = 10.0f;

	uint8 CrewVitalsQuant2(float Value)
	{
		return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value * 2.0f), 0, 200));
	}

	int16 CrewVitalsRate100(float Rate)
	{
		return static_cast<int16>(FMath::Clamp(FMath::RoundToInt(Rate * 100.0f), -32000, 32000));
	}

	/** A rate that can't move the value any further is 0 (full and filling, empty and draining). */
	float CrewVitalsEffectiveRate(float Value, float Rate)
	{
		return (Rate > 0.0f && Value >= 100.0f) || (Rate < 0.0f && Value <= 0.0f) ? 0.0f : Rate;
	}

	double CrewVitalsServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	/** "4:00", "0:08" (rounded up: the row reads 0:01 until the last moment). */
	FString CrewVitalsClock(float Seconds)
	{
		const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	const TCHAR* CrewVitalsStateName(EVitalState State)
	{
		switch (State)
		{
		case EVitalState::Fine:			return TEXT("Fine");
		case EVitalState::Low:			return TEXT("Low");
		case EVitalState::BlackedOut:	return TEXT("BlackedOut");
		case EVitalState::Dead:			return TEXT("Dead");
		}
		return TEXT("?");
	}

	const TCHAR* CrewVitalsCauseName(ECrewDeathCause Cause)
	{
		switch (Cause)
		{
		case ECrewDeathCause::Air:		return TEXT("Air");
		case ECrewDeathCause::Cold:		return TEXT("Cold");
		case ECrewDeathCause::Health:	return TEXT("Health");
		case ECrewDeathCause::Debug:	return TEXT("Debug");
		default:						return TEXT("None");
		}
	}

	const TCHAR* CrewVitalsPhaseName(ECrewWakePhase Phase)
	{
		switch (Phase)
		{
		case ECrewWakePhase::Waking:	return TEXT("waking");
		case ECrewWakePhase::Woozy:		return TEXT("woozy");
		default:						return TEXT("");
		}
	}

	/** V2: the public struct is resent at least this often while blacked out (s). */
	constexpr double CrewVitalsPublicSampleSeconds = 1.0;

	/** V2: dead or limp people moved to the crew quarters at MissionStart are spread this far apart (cm). */
	constexpr float CrewVitalsQuartersSpreadCm = 60.0f;

	UToTheMoonCharacterMovementComponent* CrewVitalsMoveOf(const AActor* Actor)
	{
		const ACharacter* Character = Cast<ACharacter>(Actor);
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}

#if !UE_BUILD_SHIPPING
	/** Headless tests: drains on without a running flight (ttm.VitalsTest). */
	bool GCrewVitalsTestForceDrains = false;
#endif
}

UCrewVitalsComponent::UCrewVitalsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = TTMCrewVitalsLocal::CrewVitalsTickSeconds;
	SetIsReplicatedByDefault(true);
}

UCrewVitalsComponent* UCrewVitalsComponent::Get(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UCrewVitalsComponent>() : nullptr;
}

void UCrewVitalsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UCrewVitalsComponent, State);
	DOREPLIFETIME_CONDITION(UCrewVitalsComponent, OwnerNet, COND_OwnerOnly);
	DOREPLIFETIME(UCrewVitalsComponent, OutsideTankStep);
	DOREPLIFETIME(UCrewVitalsComponent, PublicNet);
	DOREPLIFETIME(UCrewVitalsComponent, CrewName);
}

void UCrewVitalsComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		// The owner's HUD counts the replicated sample forward; nothing ticks here
		SetComponentTickEnabled(false);
		return;
	}
	bLastSuited = TTMEvaAccessSuited(GetOwner());
	TryBindMission();
	CrewCarryEndedHandle = TTMCrewBody::OnCrewCarryEnded().AddUObject(this, &UCrewVitalsComponent::HandleCrewCarryEnded);
	SendOwnerSample(true);
	SendPublicSample(true);
}

void UCrewVitalsComponent::HandleCrewCarryEnded(ACharacter* Carrier, ACharacter* Body, TTMCrewBody::ECarryEnd How)
{
	// V2.6: the inside carry stops at the rear door plane; outside it is a hand (the F6c tow)
	if (How != TTMCrewBody::ECarryEnd::DoorPlane || !IsValid(Carrier) || Carrier != GetOwner())
	{
		return;
	}
	if (APlayerController* PC = Cast<APlayerController>(Carrier->GetController()))
	{
		PC->ClientMessage(TEXT("[Ship] Grab their hand outside."));
	}
}

bool UCrewVitalsComponent::IsDown(const AActor* Character)
{
	const UCrewVitalsComponent* Vitals = Get(Character);
	return Vitals && Vitals->IsDown();
}

void UCrewVitalsComponent::CacheIdentity()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerState* PS = Pawn ? Pawn->GetPlayerState() : nullptr;
	if (PS)
	{
		CachedName = PS->GetPlayerName();
		if (CrewName != CachedName)
		{
			CrewName = CachedName;
		}
		CachedNetId = PS->GetUniqueId().IsValid() ? PS->GetUniqueId().ToString() : FString();
	}
	else if (CachedName.IsEmpty())
	{
		CachedName = GetNameSafe(GetOwner());
	}
}

bool UCrewVitalsComponent::TTMEvaAccessSuited(const AActor* Actor)
{
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Actor);
	return Suit && Suit->IsSuited();
}

void UCrewVitalsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && Character->HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
	{
		// V2.8: leaving while down goes on the list for V3; a carry either way ends cleanly (the tow, the ring and the
		// crank already end on a leave as built)
		if (IsDown())
		{
			CacheIdentity();
			if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
			{
				Records->AddLeftWhileDown(CachedNetId.IsEmpty() ? CachedName : CachedNetId, State);
				if (DeathRecordIndex != INDEX_NONE)
				{
					Records->SetRecovered(DeathRecordIndex, false);
				}
				else if (State == EVitalState::BlackedOut)
				{
					// V3.6: leaving while blacked out is a death record at once ("left mid-nap"), never recovered; a leave
					// for the all-dead rule (UCrewLossSubsystem::ServerNoteLeave)
					FCrewDeathRecord Record;
					Record.NetId = CachedNetId;
					Record.Name = CachedName;
					Record.Cause = BlackoutCause == ECrewDeathCause::None ? ECrewDeathCause::Air : BlackoutCause;
					Record.Where = BlackoutReading.Space;
					Record.Air = BlackoutReading;
					Record.bRecovered = false;
					Record.bLeftWhileDown = true;
					Record.MissionSeconds = Records->GetMissionSeconds(TTMCrewVitalsLocal::CrewVitalsServerNow(GetWorld()));
					DeathRecordIndex = Records->AddDeath(Record);
				}
			}
			UE_LOG(LogVitals, Log, TEXT("[Vitals] %s left the game while %s."), *CachedName, TTMCrewVitalsLocal::CrewVitalsStateName(State));
		}
		if (TTMCrewBody::IsBeingCarried(Character))
		{
			TTMCrewBody::EndCrewCarry(Character, TTMCrewBody::ECarryEnd::DropInPlace);
		}
		if (ACharacter* Carried = TTMCrewBody::GetCarriedCrew(Character))
		{
			TTMCrewBody::EndCrewCarry(Carried, TTMCrewBody::ECarryEnd::DropInPlace);
		}
	}
	if (CrewCarryEndedHandle.IsValid())
	{
		TTMCrewBody::OnCrewCarryEnded().Remove(CrewCarryEndedHandle);
		CrewCarryEndedHandle.Reset();
	}
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		if (bMissionBound)
		{
			Director->OnMissionStarted.RemoveDynamic(this, &UCrewVitalsComponent::HandleMissionStarted);
		}
		if (bMissionStartingBound)
		{
			Director->OnMissionStarting.Remove(MissionStartingHandle);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UCrewVitalsComponent::TryBindMission()
{
	if (bMissionBound)
	{
		return;
	}
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		Director->OnMissionStarted.AddUniqueDynamic(this, &UCrewVitalsComponent::HandleMissionStarted);
		MissionStartingHandle = Director->OnMissionStarting.AddUObject(this, &UCrewVitalsComponent::HandleMissionStarting);
		bMissionBound = true;
		bMissionStartingBound = true;
	}
}

void UCrewVitalsComponent::HandleMissionStarted(EMissionRunType RunType)
{
	// Already done in OnMissionStarting; again here is harmless (nobody is down any more, so nobody moves)
	ServerResetToFull(TEXT("MissionStart"));
}

void UCrewVitalsComponent::HandleMissionStarting()
{
	if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
	{
		Records->NoteMissionStart(TTMCrewVitalsLocal::CrewVitalsServerNow(GetWorld()));
	}
	ServerResetToFull(TEXT("MissionStart"), true);
}

void UCrewVitalsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		ServerStep(DeltaTime);
	}
}

namespace TTMCrewVitalsLocal
{
	/** VitalsGod's world: the switch counts only there, so it never carries into the next PIE session. */
	TWeakObjectPtr<const UWorld>& CrewVitalsGodWorld()
	{
		static TWeakObjectPtr<const UWorld> GodWorld;
		return GodWorld;
	}
}

bool UCrewVitalsComponent::IsGodMode(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World && TTMCrewVitalsLocal::CrewVitalsGodWorld().Get() == World;
}

void UCrewVitalsComponent::SetGodMode(const UObject* WorldContextObject, bool bOn)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	TTMCrewVitalsLocal::CrewVitalsGodWorld() = bOn ? World : nullptr;
}

bool UCrewVitalsComponent::AreDrainsOn(const UObject* WorldContextObject)
{
	if (IsGodMode(WorldContextObject))
	{
		return false;
	}
#if !UE_BUILD_SHIPPING
	if (TTMCrewVitalsLocal::GCrewVitalsTestForceDrains)
	{
		return true;
	}
#endif
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	if (Phase == EMissionPhase::None || Phase == EMissionPhase::Payout || Phase == EMissionPhase::Complete)
	{
		return false;
	}
	const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
	const EShipNavMode Mode = Nav ? Nav->GetNavMode() : EShipNavMode::Parked;
	return Mode == EShipNavMode::Flight || Mode == EShipNavMode::Docking;
}

void UCrewVitalsComponent::ComputeRates(const FTTMAirReading& Reading, bool bSuited, bool bDrainsOn, float& OutAir, float& OutWarmth,
	float& OutTank) const
{
	const FCrewVitalsTuning& T = Tuning;
	OutAir = 0.0f;
	OutWarmth = 0.0f;
	OutTank = 0.0f;
	if (!Reading.IsBad())
	{
		// Good air: breathe ship air (the helmet vents; the tank is not used)
		OutAir = T.GoodAirRefillPerSecond;
		OutWarmth = T.GoodWarmthRefillPerSecond;
		return;
	}
	if (bSuited)
	{
		// The suit heats: Warmth never drains. The tank feeds you while it has air
		if (SuitTank > 0.0f)
		{
			OutTank = -T.GetSuitTankDrainPerSecond();
			OutAir = T.GoodAirRefillPerSecond;
		}
		else
		{
			OutAir = -T.SuitEmptyAirDrainPerSecond;
		}
	}
	else
	{
		switch (Reading.Condition)
		{
		case ETTMAirCondition::Space:
			OutAir = -(Reading.bFloatRing ? T.RingAirDrainPerSecond : T.OutsideAirDrainPerSecond);
			OutWarmth = -(Reading.bFloatRing ? T.RingWarmthDrainPerSecond : T.OutsideWarmthDrainPerSecond);
			break;
		case ETTMAirCondition::Vented:
		case ETTMAirCondition::Drafted:
			OutAir = -T.DraftAirDrainPerSecond;
			OutWarmth = -T.DraftWarmthDrainPerSecond;
			break;
		case ETTMAirCondition::Holed:
			// Holes add up
			OutAir = -T.HoleAirDrainPerSecond * static_cast<float>(FMath::Max(1, Reading.Holes));
			break;
		default:
			break;
		}
	}
	if (!bDrainsOn)
	{
		// No drain outside a running flight (Earth and the depot have air); refills still run
		OutAir = FMath::Max(OutAir, 0.0f);
		OutWarmth = FMath::Max(OutWarmth, 0.0f);
		OutTank = FMath::Max(OutTank, 0.0f);
	}
}

EVitalState UCrewVitalsComponent::ComputeV1State(const FTTMAirReading& Reading, bool bSuited, bool bDrainsOn) const
{
	const float Low = Tuning.LowVitalBelow;
	// The tank counts while it is your air: in bad air with drains on, under 25 % or empty (no flicker to Fine when it
	// runs dry and Air is still above 30)
	const bool bTankLow = bSuited && Reading.IsBad() && bDrainsOn && SuitTank < Tuning.LowTankBelowPercent;
	return Air < Low || Warmth < Low || Health < Low || bTankLow ? EVitalState::Low : EVitalState::Fine;
}

void UCrewVitalsComponent::ServerStep(float DeltaSeconds)
{
	using namespace TTMCrewVitalsLocal;
	TryBindMission();
	AActor* Owner = GetOwner();
	// The name stays on the body (the label after BodyUnpossess); a changed player name follows
	if (const APawn* NamePawn = Cast<APawn>(Owner); NamePawn && NamePawn->GetPlayerState() && NamePawn->GetPlayerState()->GetPlayerName() != CrewName)
	{
		CacheIdentity();
	}
	const bool bSuited = TTMEvaAccessSuited(Owner);
	if (bSuited && !bLastSuited)
	{
		SuitTank = 100.0f;
	}
	else if (!bSuited && bLastSuited)
	{
		// The suit (and its tank) went back in the locker
		SuitTank = 0.0f;
	}
	const FTTMAirReading Reading = bTestAirOverride ? TestAirOverride : TTMShipAir::Read(Owner);
	const bool bDrainsOn = AreDrainsOn(this);

	if (State == EVitalState::Dead)
	{
		// V2: nothing steps; the values freeze. The record follows the body (recovered while it lies in the ship)
		if (DeathRecordIndex != INDEX_NONE)
		{
			if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
			{
				Records->SetRecovered(DeathRecordIndex, Reading.Space == ETTMAirSpace::Hold || Reading.Space == ETTMAirSpace::Fore);
			}
		}
		AirRate = WarmthRate = HealthRate = TankRate = 0.0f;
		OutsideTankStep = 255;
		const bool bChangedDead = Reading.Pack() != LastReading.Pack();
		LastReading = Reading;
		SendOwnerSample(bChangedDead);
		SendPublicSample(false);
		return;
	}

	// V2.4: the drain gate turning off wakes anyone blacked out (nobody dies at the depot or during the payout)
	if (State == EVitalState::BlackedOut && !bDrainsOn)
	{
		Air = FMath::Max(Air, Tuning.GateWakeFloor);
		Warmth = FMath::Max(Warmth, Tuning.GateWakeFloor);
	}

	float NewAirRate = 0.0f;
	float NewWarmthRate = 0.0f;
	float NewTankRate = 0.0f;
	ComputeRates(Reading, bSuited, bDrainsOn, NewAirRate, NewWarmthRate, NewTankRate);
	SecondsSinceHit += DeltaSeconds;
	const float NewHealthRate = SecondsSinceHit >= Tuning.HealthRegenDelaySeconds ? Tuning.HealthRegenPerSecond : 0.0f;

	// V2.1: waking and woozy, Air and Warmth stay at WakeFloor or more (no second blackout at once); Health can still drop
	const float Floor = Phase != ECrewWakePhase::None ? Tuning.WakeFloor : 0.0f;
	Air = FMath::Clamp(Air + NewAirRate * DeltaSeconds, FMath::Min(Floor, Air), 100.0f);
	Warmth = FMath::Clamp(Warmth + NewWarmthRate * DeltaSeconds, FMath::Min(Floor, Warmth), 100.0f);
	if (Floor > 0.0f)
	{
		Air = FMath::Max(Air, Floor);
		Warmth = FMath::Max(Warmth, Floor);
	}
	Health = FMath::Clamp(Health + NewHealthRate * DeltaSeconds, 0.0f, 100.0f);
	if (bSuited)
	{
		SuitTank = FMath::Clamp(SuitTank + NewTankRate * DeltaSeconds, 0.0f, 100.0f);
	}
	// The rates as they move the values now (full and filling, or empty and draining: 0)
	AirRate = CrewVitalsEffectiveRate(Air, NewAirRate);
	WarmthRate = CrewVitalsEffectiveRate(Warmth, NewWarmthRate);
	HealthRate = CrewVitalsEffectiveRate(Health, NewHealthRate);
	TankRate = bSuited ? CrewVitalsEffectiveRate(SuitTank, NewTankRate) : 0.0f;
	if (Floor > 0.0f)
	{
		AirRate = Air <= Floor && AirRate < 0.0f ? 0.0f : AirRate;
		WarmthRate = Warmth <= Floor && WarmthRate < 0.0f ? 0.0f : WarmthRate;
	}

	const float Values[4] = { Air, Warmth, Health, bSuited ? SuitTank : 100.0f };
	static const TCHAR* const Names[4] = { TEXT("Air"), TEXT("Warmth"), TEXT("Health"), TEXT("suit tank") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const uint8 Bit = static_cast<uint8>(1 << Index);
		if (Values[Index] <= 0.0f && (ZeroLogged & Bit) == 0)
		{
			ZeroLogged |= Bit;
			UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: %s at 0 (%s)."), *GetNameSafe(Owner), Names[Index], *TTMShipAir::Describe(Reading));
		}
		else if (Values[Index] > 0.0f)
		{
			ZeroLogged &= static_cast<uint8>(~Bit);
		}
	}

	// V2.5: Health at 0 kills from any state (no blackout for Health)
	if (Health <= 0.0f)
	{
		ServerDie(LastHitCause == FName(TEXT("Debug")) ? ECrewDeathCause::Debug : ECrewDeathCause::Health, TEXT("Health 0"));
	}
	else if (State == EVitalState::BlackedOut)
	{
		ServerStepDown(DeltaSeconds, Reading);
	}
	else
	{
		ServerStepWakePhase(DeltaSeconds);
		if (Phase == ECrewWakePhase::None && bDrainsOn && (Air <= 0.0f || Warmth <= 0.0f))
		{
			ServerBlackOut(Air <= 0.0f ? ECrewDeathCause::Air : ECrewDeathCause::Cold, TEXT("vitals at 0"));
		}
		else
		{
			const EVitalState NewState = ComputeV1State(Reading, bSuited, bDrainsOn);
			if (NewState != State)
			{
				UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: %s -> %s (%s)."), *GetNameSafe(Owner), CrewVitalsStateName(State),
					CrewVitalsStateName(NewState), *DescribeForDebug());
				State = NewState;
			}
		}
	}

	// Should: the pilot's CREW OUTSIDE line reads an outside spacewalker's tank time in 10 s steps
	uint8 NewStep = 255;
	if (bSuited && Reading.Space == ETTMAirSpace::Outside && !IsDown())
	{
		const float Seconds = SuitTank / FMath::Max(Tuning.GetSuitTankDrainPerSecond(), 0.001f);
		NewStep = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Seconds / CrewVitalsOutsideStepSeconds), 0, 254));
	}
	OutsideTankStep = NewStep;

	// [Jake, 25 Dec 2026] solo under Gibby's Lone Crew Policy: the owner's lives left (the row's LIVES section)
	uint8 NewLives = 0;
	uint8 NewLivesMax = 0;
	const APawn* OwnerPawn = Cast<APawn>(Owner);
	if (OwnerPawn && OwnerPawn->IsPlayerControlled())
	{
		if (const UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(this))
		{
			int32 Max = 0;
			const int32 Left = Loss->GetLoneCrewLivesLeft(&Max);
			if (Left > 0)
			{
				NewLives = static_cast<uint8>(FMath::Clamp(Left, 0, 255));
				NewLivesMax = static_cast<uint8>(FMath::Clamp(Max, 0, 255));
			}
		}
	}
	const bool bLivesChanged = NewLives != LastLoneCrewLives || NewLivesMax != LastLoneCrewLivesMax;
	LastLoneCrewLives = NewLives;
	LastLoneCrewLivesMax = NewLivesMax;

	const bool bChanged = bLivesChanged || Reading.Pack() != LastReading.Pack() || bSuited != bLastSuited || !bDrainsOn != bLastGated
		|| CrewVitalsRate100(AirRate) != OwnerNet.AirRate100 || CrewVitalsRate100(WarmthRate) != OwnerNet.WarmthRate100
		|| CrewVitalsRate100(HealthRate) != OwnerNet.HealthRate100 || CrewVitalsRate100(TankRate) != OwnerNet.TankRate100;
	LastReading = Reading;
	bLastSuited = bSuited;
	bLastGated = !bDrainsOn;
	SendOwnerSample(bChanged);
	SendPublicSample(false);
}

// ---------------------------------------------------------------------------------------------------------------------
// V2: blackout, wake, death (server)

bool UCrewVitalsComponent::IsRescueInProgress(FString* OutWhat) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return false;
	}
	auto Say = [OutWhat](const TCHAR* What)
	{
		if (OutWhat)
		{
			*OutWhat = What;
		}
		return true;
	};
	if (TTMCrewBody::IsBeingCarried(Character))
	{
		return Say(TEXT("carried"));
	}
	if (const UToTheMoonCharacterMovementComponent* Move = TTMCrewVitalsLocal::CrewVitalsMoveOf(Character))
	{
		if (Move->IsEvaTowed())
		{
			return Say(TEXT("towed"));
		}
		if (Move->GetLifeRingHold())
		{
			return Say(TEXT("on the life ring"));
		}
	}
	if (TTMEvaPhysicsBridge::IsArrivalReeling(Character))
	{
		return Say(TEXT("arrival reel-in"));
	}
	// The crank: only while the line moves (someone cranks and no brace jams it)
	const AEvaTetherReel* Reel = TTMEvaPhysicsBridge::GetClippedReel(Character);
	if (Reel && Reel->IsCranking() && !TTMEvaPhysicsBridge::IsLineJammed(Character))
	{
		return Say(TEXT("cranked in"));
	}
	return false;
}

void UCrewVitalsComponent::ServerKnockoutEffects(const TCHAR* Why)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	// V2.2, in order, each through the built system's own server path
	// 1. Any Use hold they have running (the crank's count drops with it)
	if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(Character->GetController()))
	{
		PC->ServerCancelOwnUse(Why);
	}
	// 2. Whatever is in the hands just falls (zero throw)
	if (UGrabberComponent* Grabber = Character->FindComponentByClass<UGrabberComponent>())
	{
		Grabber->ForceRelease(EGrabReleaseReason::Dropped);
	}
	// 3. People: a led or carried passenger, a carried crewmate, a crewmate towed outside
	if (UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this))
	{
		Passengers->ServerCrewLetGo(Character, Why);
	}
	if (ACharacter* Carried = TTMCrewBody::GetCarriedCrew(Character))
	{
		TTMCrewBody::EndCrewCarry(Carried, TTMCrewBody::ECarryEnd::SetDown);
	}
	UToTheMoonCharacterMovementComponent* Move = TTMCrewVitalsLocal::CrewVitalsMoveOf(Character);
	if (Move)
	{
		if (ACharacter* Towed = Move->GetEvaTowTarget())
		{
			if (UToTheMoonCharacterMovementComponent* TowedMove = TTMCrewVitalsLocal::CrewVitalsMoveOf(Towed))
			{
				TowedMove->ServerEndEvaTow(false, FVector::ZeroVector, TEXT("rescuer blacked out"));
			}
		}
		// 4. The ship: a grab handle, a rail (into the float, still clipped); STATION HOLD drops by itself
		if (Move->IsAnchoredToHandle())
		{
			Move->ServerSetAnchorHandle(nullptr);
		}
	}
	if (TTMEvaPhysicsBridge::IsOnRail(Character))
	{
		TTMEvaPhysicsBridge::EnterFloat(Character);
	}
	// 5. A seat (the pilot's goes to AUTO or nobody, as if they stood up)
	if (APilotSeat* Seat = APilotSeat::FindSeatOccupiedBy(Character))
	{
		Seat->ServerLeave(Why, true);
	}
}

bool UCrewVitalsComponent::ServerBlackOut(ECrewDeathCause Cause, const TCHAR* Why)
{
	using namespace TTMCrewVitalsLocal;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority() || IsDown())
	{
		return false;
	}
	CacheIdentity();
	ServerKnockoutEffects(TEXT("blacked out"));
	// 6. Limp
	TTMCrewBody::SetWoozyFactor(Character, 1.0f);
	TTMCrewBody::SetLimp(Character, true, TEXT("blacked out"));
	State = EVitalState::BlackedOut;
	BlackoutReading = ReadAirNow();
	BlackoutCause = Cause == ECrewDeathCause::None ? ECrewDeathCause::Air : Cause;
	BlackoutLeft = Tuning.BlackoutSeconds;
	BlackoutPaused = 0.0f;
	bClockStopped = false;
	Phase = ECrewWakePhase::None;
	PhaseLeft = 0.0f;
	StateStartServerTime = CrewVitalsServerNow(GetWorld());
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s BLACKED OUT (%s) %.1f s (%s)."), *CachedName, CrewVitalsCauseName(BlackoutCause), BlackoutLeft,
		Why ? Why : TEXT(""));
	SendOwnerSample(true);
	SendPublicSample(true);
	return true;
}

void UCrewVitalsComponent::ServerStepDown(float DeltaSeconds, const FTTMAirReading& Reading)
{
	// The wake rule covers every revive path: they only have to get the person's Air and Warmth there
	if (Air >= Tuning.WakeThreshold && Warmth >= Tuning.WakeThreshold)
	{
		ServerStartWake(false, TEXT("Air and Warmth back"));
		return;
	}
	FString What;
	const bool bRescue = IsRescueInProgress(&What);
	const bool bStop = bRescue && BlackoutPaused < Tuning.BlackoutPauseCapSeconds;
	if (bStop != bClockStopped)
	{
		UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: blackout clock %s at %.1f s (%s, %.1f s stopped so far)."), *CachedName,
			bStop ? TEXT("stopped") : TEXT("running"), BlackoutLeft, bStop ? *What : (bRescue ? TEXT("pause cap reached") : TEXT("no rescue")),
			BlackoutPaused);
		bClockStopped = bStop;
		SendPublicSample(true);
	}
	if (bStop)
	{
		BlackoutPaused += DeltaSeconds;
		return;
	}
	BlackoutLeft -= DeltaSeconds;
	if (BlackoutLeft <= 0.0f)
	{
		BlackoutLeft = 0.0f;
		ServerDie(BlackoutCause, TEXT("the blackout clock ran out"));
	}
}

void UCrewVitalsComponent::ServerStartWake(bool bInstant, const TCHAR* Why)
{
	using namespace TTMCrewVitalsLocal;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	const bool bWasCarried = TTMCrewBody::IsBeingCarried(Character);
	if (bInstant)
	{
		if (bWasCarried)
		{
			TTMCrewBody::EndCrewCarry(Character, TTMCrewBody::ECarryEnd::SetDown);
		}
		TTMCrewBody::SetBodyState(Character, TTMCrewBody::EBodyState::Normal, Why);
		TTMCrewBody::SetWoozyFactor(Character, 1.0f);
		Phase = ECrewWakePhase::None;
		PhaseLeft = 0.0f;
	}
	else
	{
		// Waking 2 s (no input, the body gets up; a carried person is set down at once), then woozy
		TTMCrewBody::SetBodyState(Character, TTMCrewBody::EBodyState::Waking, Why);
		if (bWasCarried)
		{
			TTMCrewBody::EndCrewCarry(Character, TTMCrewBody::ECarryEnd::SetDown);
		}
		Phase = ECrewWakePhase::Waking;
		PhaseLeft = Tuning.WakeStandSeconds;
	}
	bClockStopped = false;
	BlackoutLeft = 0.0f;
	State = ComputeV1State(LastReading, bLastSuited, !bLastGated);
	StateStartServerTime = CrewVitalsServerNow(GetWorld());
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s woke up (%s)%s."), *CachedName, Why ? Why : TEXT(""), bInstant ? TEXT(", at once") : TEXT(""));
	SendOwnerSample(true);
	SendPublicSample(true);
}

void UCrewVitalsComponent::ServerStepWakePhase(float DeltaSeconds)
{
	using namespace TTMCrewVitalsLocal;
	if (Phase == ECrewWakePhase::None)
	{
		return;
	}
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	PhaseLeft -= DeltaSeconds;
	if (PhaseLeft > 0.0f)
	{
		return;
	}
	if (Phase == ECrewWakePhase::Waking)
	{
		TTMCrewBody::SetBodyState(Character, TTMCrewBody::EBodyState::Normal, TEXT("woke: woozy"));
		TTMCrewBody::SetWoozyFactor(Character, Tuning.WoozySpeedMultiplier);
		Phase = ECrewWakePhase::Woozy;
		PhaseLeft = Tuning.WoozySeconds;
	}
	else
	{
		TTMCrewBody::SetWoozyFactor(Character, 1.0f);
		Phase = ECrewWakePhase::None;
		PhaseLeft = 0.0f;
	}
	StateStartServerTime = CrewVitalsServerNow(GetWorld());
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: %s."), *CachedName, Phase == ECrewWakePhase::Woozy ? TEXT("woozy") : TEXT("back to normal"));
	SendPublicSample(true);
}

bool UCrewVitalsComponent::ServerDie(ECrewDeathCause Cause, const TCHAR* Why)
{
	using namespace TTMCrewVitalsLocal;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority() || State == EVitalState::Dead)
	{
		return false;
	}
	CacheIdentity();
	const FTTMAirReading DeathAir = State == EVitalState::BlackedOut ? BlackoutReading : ReadAirNow();
	const FTTMAirReading AirNow = ReadAirNow();
	// Everything in V2.2 that has not happened yet (a Health death from Fine runs it now)
	if (State != EVitalState::BlackedOut)
	{
		ServerKnockoutEffects(TEXT("died"));
	}
	if (TTMCrewBody::GetBodyState(Character) != TTMCrewBody::EBodyState::Limp)
	{
		TTMCrewBody::SetLimp(Character, true, TEXT("died"));
	}
	TTMCrewBody::SetWoozyFactor(Character, 1.0f);
	State = EVitalState::Dead;
	DeathCause = Cause == ECrewDeathCause::None ? ECrewDeathCause::Health : Cause;
	Phase = ECrewWakePhase::None;
	PhaseLeft = 0.0f;
	bClockStopped = false;
	BlackoutLeft = 0.0f;
	AirRate = WarmthRate = HealthRate = TankRate = 0.0f;
	const double Now = CrewVitalsServerNow(GetWorld());
	StateStartServerTime = Now;

	FCrewDeathRecord Record;
	Record.NetId = CachedNetId;
	Record.Name = CachedName;
	Record.Cause = DeathCause;
	Record.Where = DeathAir.Space;
	Record.Air = DeathAir;
	Record.bRecovered = AirNow.Space == ETTMAirSpace::Hold || AirNow.Space == ETTMAirSpace::Fore;
	UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this);
	Record.MissionSeconds = Records ? Records->GetMissionSeconds(Now) : 0.0;
	DeathRecordIndex = Records ? Records->AddDeath(Record) : INDEX_NONE;
	const int32 Whole = FMath::FloorToInt(Record.MissionSeconds);
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s DIED (%s) %d:%02d into the flight (%s)."), *CachedName, CrewVitalsCauseName(DeathCause),
		Whole / 60, Whole % 60, Why ? Why : TEXT(""));
	SendOwnerSample(true);
	SendPublicSample(true);
	// V3: the spectate step, the Lone Crew Policy, the all-dead check
	if (UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(this))
	{
		Loss->ServerNoteDeath(this);
	}
	return true;
}

bool UCrewVitalsComponent::ServerRevive(const TCHAR* Why)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !IsDown())
	{
		return false;
	}
	Air = 100.0f;
	Warmth = 100.0f;
	Health = FMath::Max(Health, Tuning.WakeThreshold);
	ZeroLogged = 0;
	DeathCause = ECrewDeathCause::None;
	if (DeathRecordIndex != INDEX_NONE)
	{
		// A debug revive leaves the record (it happened) but takes them off the dead list (V3); the body is alive again
		if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
		{
			Records->SetRevived(DeathRecordIndex);
		}
		DeathRecordIndex = INDEX_NONE;
	}
	State = EVitalState::Fine;
	ServerStartWake(true, Why);
	return true;
}

void UCrewVitalsComponent::ServerOnTugPickup()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || State != EVitalState::BlackedOut)
	{
		return;
	}
	Air = FMath::Max(Air, Tuning.TugWakeFloor);
	Warmth = FMath::Max(Warmth, Tuning.TugWakeFloor);
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: the tug's whiff of air (Air and Warmth to %.0f)."), *CachedName, Tuning.TugWakeFloor);
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr)
	{
		PC->ClientMessage(TEXT("[Ship] Gopher Recovery Tug #7 gave you a whiff of the good stuff."));
	}
}

bool UCrewVitalsComponent::ServerGiveCanister(const APawn* By)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || State != EVitalState::BlackedOut)
	{
		return false;
	}
	Air = FMath::Max(Air, Tuning.CanisterFloor);
	Warmth = FMath::Max(Warmth, Tuning.CanisterFloor);
	if (bLastSuited)
	{
		SuitTank = FMath::Min(100.0f, SuitTank + Tuning.CanisterSuitTankAdd);
	}
	const APlayerState* ByState = By ? By->GetPlayerState() : nullptr;
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s got a spare air canister from %s (Air and Warmth to %.0f%s)."), *CachedName,
		ByState ? *ByState->GetPlayerName() : *GetNameSafe(By), Tuning.CanisterFloor, bLastSuited ? TEXT(", suit tank +50") : TEXT(""));
	SendOwnerSample(true);
	return true;
}

void UCrewVitalsComponent::SendPublicSample(bool bForce)
{
	using namespace TTMCrewVitalsLocal;
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	FCrewVitalsPublicNet Sample;
	Sample.BlackoutLeft10 = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(BlackoutLeft * 10.0f), 0, 65000));
	Sample.bClockStopped = bClockStopped;
	Sample.Phase = Phase;
	Sample.DeathCause = State == EVitalState::Dead ? DeathCause : ECrewDeathCause::None;
	Sample.StateStartServerTime = StateStartServerTime;
	const bool bKindChanged = Sample.bClockStopped != PublicNet.bClockStopped || Sample.Phase != PublicNet.Phase
		|| Sample.DeathCause != PublicNet.DeathCause || Sample.StateStartServerTime != PublicNet.StateStartServerTime;
	const bool bTimed = State == EVitalState::BlackedOut && Now - LastPublicSentAt >= CrewVitalsPublicSampleSeconds;
	if (!bForce && !bKindChanged && !bTimed)
	{
		return;
	}
	LastPublicSentAt = Now;
	Sample.ServerTime = CrewVitalsServerNow(World);
	PublicNet = Sample;
}

bool UCrewVitalsComponent::GetBlackoutSecondsLeft(float& OutSeconds, bool& bOutStopped) const
{
	if (State != EVitalState::BlackedOut)
	{
		return false;
	}
	bOutStopped = PublicNet.bClockStopped;
	const double Elapsed = bOutStopped ? 0.0 : FMath::Max(0.0, TTMCrewVitalsLocal::CrewVitalsServerNow(GetWorld()) - PublicNet.ServerTime);
	OutSeconds = FMath::Max(0.0f, PublicNet.BlackoutLeft10 * 0.1f - static_cast<float>(Elapsed));
	return true;
}

FTTMAirReading UCrewVitalsComponent::ReadAirNow() const
{
	return bTestAirOverride ? TestAirOverride : TTMShipAir::Read(GetOwner());
}

FString UCrewVitalsComponent::GetCrewName() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerState* PS = Pawn ? Pawn->GetPlayerState() : nullptr;
	return PS ? PS->GetPlayerName() : (!CrewName.IsEmpty() ? CrewName : (CachedName.IsEmpty() ? GetNameSafe(GetOwner()) : CachedName));
}

FString UCrewVitalsComponent::GetCrewNameFor(const AActor* CrewActor)
{
	if (const UCrewVitalsComponent* Vitals = CrewActor ? CrewActor->FindComponentByClass<UCrewVitalsComponent>() : nullptr)
	{
		return Vitals->GetCrewName();
	}
	const APawn* Pawn = Cast<APawn>(CrewActor);
	const APlayerState* PS = Pawn ? Pawn->GetPlayerState() : nullptr;
	return PS ? PS->GetPlayerName() : GetNameSafe(CrewActor);
}

FString UCrewVitalsComponent::BuildDownLabel() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerState* PS = Pawn ? Pawn->GetPlayerState() : nullptr;
	const FString Name = PS ? PS->GetPlayerName() : (!CrewName.IsEmpty() ? CrewName : (CachedName.IsEmpty() ? FString(TEXT("Crew")) : CachedName));
	if (State == EVitalState::Dead)
	{
		return FString::Printf(TEXT("%s (deceased)"), *Name);
	}
	float Seconds = 0.0f;
	bool bStopped = false;
	if (GetBlackoutSecondsLeft(Seconds, bStopped))
	{
		return FString::Printf(TEXT("%s is blacked out (%s)"), *Name, *TTMCrewVitalsLocal::CrewVitalsClock(Seconds));
	}
	return FString();
}

FString UCrewVitalsComponent::BuildPilotTag() const
{
	if (State == EVitalState::Dead)
	{
		return TEXT(", DECEASED");
	}
	float Seconds = 0.0f;
	bool bStopped = false;
	if (GetBlackoutSecondsLeft(Seconds, bStopped))
	{
		return FString::Printf(TEXT(", BLACKED OUT %s"), *TTMCrewVitalsLocal::CrewVitalsClock(Seconds));
	}
	return FString();
}

void UCrewVitalsComponent::SendOwnerSample(bool bForce)
{
	using namespace TTMCrewVitalsLocal;
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (!bForce && Now - LastSampleSentAt < CrewVitalsSampleSeconds)
	{
		return;
	}
	LastSampleSentAt = Now;
	FCrewVitalsOwnerNet Sample;
	Sample.Air2 = CrewVitalsQuant2(Air);
	Sample.Warmth2 = CrewVitalsQuant2(Warmth);
	Sample.Health2 = CrewVitalsQuant2(Health);
	Sample.Tank2 = CrewVitalsQuant2(SuitTank);
	Sample.AirRate100 = CrewVitalsRate100(AirRate);
	Sample.WarmthRate100 = CrewVitalsRate100(WarmthRate);
	Sample.HealthRate100 = CrewVitalsRate100(HealthRate);
	Sample.TankRate100 = CrewVitalsRate100(TankRate);
	Sample.AirPacked = LastReading.Pack();
	Sample.Flags = (bLastGated ? 1 : 0) | (bLastSuited ? 2 : 0);
	Sample.LoneCrewLives = LastLoneCrewLives;
	Sample.LoneCrewLivesMax = LastLoneCrewLivesMax;
	Sample.ServerTime = CrewVitalsServerNow(World);
	OwnerNet = Sample;
}

bool UCrewVitalsComponent::GetView(FCrewVitalsView& OutView) const
{
	using namespace TTMCrewVitalsLocal;
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}
	if (Owner->HasAuthority())
	{
		OutView.Air = Air;
		OutView.Warmth = Warmth;
		OutView.Health = Health;
		OutView.SuitTank = SuitTank;
		OutView.AirRate = AirRate;
		OutView.WarmthRate = WarmthRate;
		OutView.HealthRate = HealthRate;
		OutView.TankRate = TankRate;
		OutView.Reading = LastReading;
		OutView.bSuited = bLastSuited;
		OutView.bGated = bLastGated;
		OutView.LoneCrewLives = LastLoneCrewLives;
		OutView.LoneCrewLivesMax = LastLoneCrewLivesMax;
		return true;
	}
	const APawn* Pawn = Cast<APawn>(Owner);
	if (!Pawn || !Pawn->IsLocallyControlled())
	{
		return false;
	}
	// The owner: the sample counted forward to now on the server's clock
	const double Elapsed = FMath::Clamp(CrewVitalsServerNow(GetWorld()) - OwnerNet.ServerTime, 0.0, CrewVitalsMaxExtrapolateSeconds);
	auto Forward = [Elapsed](uint8 Value2, int16 Rate100)
	{
		return FMath::Clamp(Value2 * 0.5f + Rate100 * 0.01f * static_cast<float>(Elapsed), 0.0f, 100.0f);
	};
	OutView.Air = Forward(OwnerNet.Air2, OwnerNet.AirRate100);
	OutView.Warmth = Forward(OwnerNet.Warmth2, OwnerNet.WarmthRate100);
	OutView.Health = Forward(OwnerNet.Health2, OwnerNet.HealthRate100);
	OutView.SuitTank = Forward(OwnerNet.Tank2, OwnerNet.TankRate100);
	OutView.AirRate = OwnerNet.AirRate100 * 0.01f;
	OutView.WarmthRate = OwnerNet.WarmthRate100 * 0.01f;
	OutView.HealthRate = OwnerNet.HealthRate100 * 0.01f;
	OutView.TankRate = OwnerNet.TankRate100 * 0.01f;
	OutView.Reading = FTTMAirReading::Unpack(OwnerNet.AirPacked);
	OutView.bGated = (OwnerNet.Flags & 1) != 0;
	OutView.bSuited = (OwnerNet.Flags & 2) != 0;
	OutView.LoneCrewLives = OwnerNet.LoneCrewLives;
	OutView.LoneCrewLivesMax = OwnerNet.LoneCrewLivesMax;
	return true;
}

bool UCrewVitalsComponent::GetOutsideTankSeconds(float& OutSeconds) const
{
	if (OutsideTankStep == 255)
	{
		return false;
	}
	OutSeconds = static_cast<float>(OutsideTankStep) * TTMCrewVitalsLocal::CrewVitalsOutsideStepSeconds;
	return true;
}

bool UCrewVitalsComponent::GetSuitTankPercent(const AActor* Character, float& OutPercent)
{
	const UCrewVitalsComponent* Vitals = Get(Character);
	FCrewVitalsView View;
	if (!Vitals || !Vitals->GetView(View) || !View.bSuited)
	{
		return false;
	}
	OutPercent = View.SuitTank;
	return true;
}

bool UCrewVitalsComponent::BuildVitalsRow(const APawn* Pawn, bool bSeatedPilot, FString& OutLine, bool& bOutRed, bool& bOutDim)
{
	TArray<FCrewVitalsRowSection> Sections;
	if (!BuildVitalsRowSections(Pawn, bSeatedPilot, Sections, bOutRed, bOutDim))
	{
		return false;
	}
	TArray<FString> Texts;
	for (const FCrewVitalsRowSection& Section : Sections)
	{
		Texts.Add(Section.Text);
	}
	OutLine = FString::Join(Texts, TEXT("  |  "));
	return true;
}

bool UCrewVitalsComponent::BuildVitalsRowSections(const APawn* Pawn, bool bSeatedPilot, TArray<FCrewVitalsRowSection>& OutSections, bool& bOutRed,
	bool& bOutDim)
{
	using namespace TTMCrewVitalsLocal;
	OutSections.Reset();
	const UCrewVitalsComponent* Vitals = Get(Pawn);
	FCrewVitalsView View;
	// V2: blacked out or dead, the dark screen or the banner instead
	if (!Vitals || Vitals->IsDown() || !Vitals->GetView(View))
	{
		return false;
	}
	const FCrewVitalsTuning& T = Vitals->Tuning;
	const UWorld* World = Pawn->GetWorld();
	const bool bBlinkOn = FMath::Frac((World ? World->GetRealTimeSeconds() : 0.0) * CrewVitalsBlinkHz) < 0.5;
	bool bLowRed = false;
	bool bSolidRed = false;
	bool bDim = false;
	TArray<FCrewVitalsRowSection>& Sections = OutSections;
	auto AddSection = [&Sections](const FString& Text, ECrewVitalsRowIcon Icon, bool bAlarm)
	{
		FCrewVitalsRowSection& Section = Sections.AddDefaulted_GetRef();
		Section.Text = Text;
		Section.Icon = Icon;
		Section.bAlarm = bAlarm;
	};

	const FString Cause = TTMShipAir::CauseText(View.Reading, View.bSuited);
	const bool bBad = View.Reading.IsBad();
	const bool bAirDraining = View.AirRate < 0.0f;
	if (View.Air <= 0.0f && bBad)
	{
		AddSection(Cause.IsEmpty() ? FString(TEXT("AIR 0")) : FString::Printf(TEXT("AIR 0  |  %s"), *Cause), ECrewVitalsRowIcon::Air, true);
		bSolidRed = true;
	}
	else if (bAirDraining)
	{
		// Tank empty, or unsuited in bad air: the seconds until Air is 0 at the current rate, red
		const float Seconds = View.Air / FMath::Max(-View.AirRate, 0.001f);
		AddSection(FString::Printf(TEXT("AIR %s  |  %s"), *CrewVitalsClock(Seconds), *Cause), ECrewVitalsRowIcon::Air, true);
		bSolidRed = View.Air < T.LowVitalBelow ? false : true;
		bLowRed = View.Air < T.LowVitalBelow;
	}
	else if (View.bSuited && View.SuitTank <= 0.0f)
	{
		// The tank is empty but you breathe ship air: Air getting back to full, then nothing (the locker prompt says refill)
		if (View.Air < CrewVitalsFullBelow)
		{
			bLowRed = View.Air < T.LowVitalBelow;
			AddSection(FString::Printf(TEXT("AIR %d"), FMath::FloorToInt(View.Air)), ECrewVitalsRowIcon::Air, bLowRed);
		}
	}
	else if (View.bSuited)
	{
		// The tank's time left at the nominal rate; counting down with the cause while it feeds you
		const float Seconds = View.SuitTank / FMath::Max(T.GetSuitTankDrainPerSecond(), 0.001f);
		const bool bFeeding = View.TankRate < 0.0f;
		bLowRed = bFeeding && View.SuitTank < T.LowTankBelowPercent;
		AddSection(bFeeding && !Cause.IsEmpty() ? FString::Printf(TEXT("AIR %s  |  %s"), *CrewVitalsClock(Seconds), *Cause)
			: FString::Printf(TEXT("AIR %s"), *CrewVitalsClock(Seconds)), ECrewVitalsRowIcon::Air, bLowRed);
		bDim = !bFeeding;
	}
	else if (View.Air < CrewVitalsFullBelow)
	{
		// Unsuited, getting your breath back (or holding it where nothing drains now)
		bLowRed = View.Air < T.LowVitalBelow;
		AddSection(FString::Printf(TEXT("AIR %d"), FMath::FloorToInt(View.Air)), ECrewVitalsRowIcon::Air, bLowRed);
	}
	if (View.Warmth < CrewVitalsFullBelow)
	{
		const bool bColdAlarm = View.Warmth < T.LowVitalBelow;
		AddSection(FString::Printf(TEXT("COLD %d"), FMath::FloorToInt(View.Warmth)), ECrewVitalsRowIcon::Cold, bColdAlarm);
		bLowRed = bLowRed || bColdAlarm;
		bSolidRed = bSolidRed || View.Warmth <= 0.0f;
		bDim = false;
	}
	if (View.Health < CrewVitalsFullBelow)
	{
		const bool bHurtAlarm = View.Health < T.LowVitalBelow;
		AddSection(FString::Printf(TEXT("HURT %d"), FMath::FloorToInt(View.Health)), ECrewVitalsRowIcon::Hurt, bHurtAlarm);
		bLowRed = bLowRed || bHurtAlarm;
		bSolidRed = bSolidRed || View.Health <= 0.0f;
		bDim = false;
	}
	// V2.3: WOOZY in front while waking and woozy
	if (Vitals->GetWakePhase() != ECrewWakePhase::None)
	{
		FCrewVitalsRowSection Woozy;
		Woozy.Text = TEXT("WOOZY");
		Sections.Insert(Woozy, 0);
		bDim = false;
	}
	// [Jake, 25 Dec 2026] solo under Gibby's Lone Crew Policy: LIVES 2 and its pips, last. Alone in the row it is drawn dim
	// (and off the seated pilot's view, as a full tank's AIR is)
	if (View.LoneCrewLives > 0)
	{
		const bool bOnlyLives = Sections.Num() == 0;
		FCrewVitalsRowSection& Lives = Sections.AddDefaulted_GetRef();
		Lives.Text = FString::Printf(TEXT("LIVES %d"), View.LoneCrewLives);
		Lives.PipsFilled = View.LoneCrewLives;
		Lives.PipsTotal = FMath::Max(View.LoneCrewLivesMax, View.LoneCrewLives);
		bDim = bOnlyLives ? true : bDim;
	}
	if (Sections.Num() == 0)
	{
		return false;
	}
	// The seated pilot: only while something drains or isn't full (a full tank's "AIR 4:00" stays off the pilot's view)
	if (bSeatedPilot && bDim)
	{
		OutSections.Reset();
		return false;
	}
	bOutRed = bSolidRed || (bLowRed && bBlinkOn);
	bOutDim = bDim && !bOutRed;
	return true;
}

FString UCrewVitalsComponent::DescribeForDebug() const
{
	using namespace TTMCrewVitalsLocal;
	FCrewVitalsView View;
	if (!GetView(View))
	{
		return TEXT("Vitals: (another player's: owner only)");
	}
	FString Extra;
	float Seconds = 0.0f;
	bool bStopped = false;
	if (GetBlackoutSecondsLeft(Seconds, bStopped))
	{
		FString What;
		const bool bRescue = GetOwner() && GetOwner()->HasAuthority() && IsRescueInProgress(&What);
		Extra = FString::Printf(TEXT(" %.1f s%s%s"), Seconds, bStopped ? TEXT(" STOPPED") : TEXT(""),
			bRescue ? *FString::Printf(TEXT(" (%s, %.1f s stopped)"), *What, BlackoutPaused) : TEXT(""));
	}
	else if (State == EVitalState::Dead)
	{
		Extra = FString::Printf(TEXT(" (%s)"), CrewVitalsCauseName(PublicNet.DeathCause));
	}
	if (PublicNet.Phase != ECrewWakePhase::None)
	{
		Extra += FString::Printf(TEXT(" %s"), CrewVitalsPhaseName(PublicNet.Phase));
	}
	return FString::Printf(TEXT("Vitals: Air %.0f (%+.1f/s, %s) | Warmth %.0f (%+.1f/s) | Health %.0f | tank %s | %s%s%s"),
		View.Air, View.AirRate, *TTMShipAir::Describe(View.Reading), View.Warmth, View.WarmthRate, View.Health,
		View.bSuited ? *FString::Printf(TEXT("%.1f%% (%+.2f%%/s)"), View.SuitTank, View.TankRate) : TEXT("no suit"),
		CrewVitalsStateName(State), *Extra, View.bGated ? TEXT(" | drains off") : TEXT(""));
}

void UCrewVitalsComponent::ServerApplyHit(float Amount, FName Cause)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Amount <= 0.0f)
	{
		return;
	}
	if (State == EVitalState::Dead)
	{
		return;
	}
	Health = FMath::Clamp(Health - Amount, 0.0f, 100.0f);
	SecondsSinceHit = 0.0;
	LastHitCause = Cause;
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: hit %.0f (%s), Health %.0f."), *GetNameSafe(GetOwner()), Amount, *Cause.ToString(), Health);
	if (Health <= 0.0f)
	{
		// V2.5: dead at once, no blackout for Health
		ServerDie(Cause == FName(TEXT("Debug")) ? ECrewDeathCause::Debug : ECrewDeathCause::Health, TEXT("Health 0"));
	}
	SendOwnerSample(true);
}

bool UCrewVitalsComponent::ServerSetVital(FName Vital, float Value)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	const float Clamped = FMath::Clamp(Value, 0.0f, 100.0f);
	const FString Name = Vital.ToString();
	if (Name.Equals(TEXT("Air"), ESearchCase::IgnoreCase)) { Air = Clamped; }
	else if (Name.Equals(TEXT("Warmth"), ESearchCase::IgnoreCase)) { Warmth = Clamped; }
	else if (Name.Equals(TEXT("Health"), ESearchCase::IgnoreCase)) { Health = Clamped; SecondsSinceHit = 0.0; }
	else if (Name.Equals(TEXT("Tank"), ESearchCase::IgnoreCase) || Name.Equals(TEXT("SuitAir"), ESearchCase::IgnoreCase)) { SuitTank = Clamped; }
	else { return false; }
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: %s set to %.0f (debug)."), *GetNameSafe(GetOwner()), *Name, Clamped);
	SendOwnerSample(true);
	return true;
}

void UCrewVitalsComponent::ServerFillSuitTank(const TCHAR* Why)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	SuitTank = 100.0f;
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: suit air tank full (%s)."), *GetNameSafe(GetOwner()), Why ? Why : TEXT(""));
	SendOwnerSample(true);
}

void UCrewVitalsComponent::ServerResetToFull(const TCHAR* Why, bool bMoveIfDown)
{
	using namespace TTMCrewVitalsLocal;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	// V2.8: back from a blackout or death first: carry ended, limp and woozy off, then the crew quarters
	const bool bWasDown = IsDown() || TTMCrewBody::IsInputLocked(Character);
	if (TTMCrewBody::IsBeingCarried(Character))
	{
		TTMCrewBody::EndCrewCarry(Character, TTMCrewBody::ECarryEnd::DropInPlace);
	}
	if (ACharacter* Carried = TTMCrewBody::GetCarriedCrew(Character))
	{
		TTMCrewBody::EndCrewCarry(Carried, TTMCrewBody::ECarryEnd::DropInPlace);
	}
	if (UToTheMoonCharacterMovementComponent* Move = CrewVitalsMoveOf(Character))
	{
		if (Move->IsEvaTowed())
		{
			Move->ServerEndEvaTow(false, FVector::ZeroVector, Why);
		}
		if (Move->GetLifeRingHold() && bWasDown)
		{
			Move->ServerSetLifeRingHold(nullptr);
		}
	}
	if (TTMCrewBody::GetBodyState(Character) != TTMCrewBody::EBodyState::Normal)
	{
		TTMCrewBody::SetBodyState(Character, TTMCrewBody::EBodyState::Normal, Why);
	}
	if (TTMCrewBody::GetWoozyFactor(Character) < 1.0f)
	{
		TTMCrewBody::SetWoozyFactor(Character, 1.0f);
	}
	if (bWasDown && bMoveIfDown)
	{
		ServerMoveToCrewQuarters(Character);
	}
	Phase = ECrewWakePhase::None;
	PhaseLeft = 0.0f;
	BlackoutLeft = 0.0f;
	BlackoutPaused = 0.0f;
	bClockStopped = false;
	DeathCause = ECrewDeathCause::None;
	DeathRecordIndex = INDEX_NONE;
	LastHitCause = NAME_None;
	StateStartServerTime = CrewVitalsServerNow(GetWorld());
	Air = 100.0f;
	Warmth = 100.0f;
	Health = 100.0f;
	SuitTank = 100.0f;
	SecondsSinceHit = 1000.0;
	ZeroLogged = 0;
	State = EVitalState::Fine;
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: all full (%s)%s."), *GetNameSafe(GetOwner()), Why ? Why : TEXT(""),
		bWasDown ? TEXT(", back from a blackout or death") : TEXT(""));
	SendOwnerSample(true);
	SendPublicSample(true);
}

void UCrewVitalsComponent::ServerApplyLoneCrewPolicy(const TCHAR* Why)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
	{
		Records->SetLoneCrewPolicy(DeathRecordIndex);
	}
	// [Claude, 25 Dec 2026] (review V3): died adrift: the tug brings them in first, with its normal tow fee (no free tow,
	// and never a rescue or its bonus: back inside through the tug pickup, not by walking in)
	if (UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Character); Outside && Outside->IsAdrift())
	{
		Outside->ServerCallTug(TEXT("Gibby's Lone Crew Policy"), true);
	}
	// No suit (the policy's uniform respawn): it goes back to its locker
	if (UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character); Suit && Suit->IsSuited())
	{
		Suit->ServerSetSuited(false, nullptr, Why);
	}
	ServerResetToFull(Why, true);
	Air = FMath::Clamp(Tuning.LoneCrewAir, 1.0f, 100.0f);
	Warmth = FMath::Clamp(Tuning.LoneCrewWarmth, 1.0f, 100.0f);
	Health = FMath::Clamp(Tuning.LoneCrewHealth, 1.0f, 100.0f);
	if (Tuning.LoneCrewWoozySeconds > 0.0f)
	{
		TTMCrewBody::SetWoozyFactor(Character, Tuning.WoozySpeedMultiplier);
		Phase = ECrewWakePhase::Woozy;
		PhaseLeft = Tuning.LoneCrewWoozySeconds;
	}
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: Gibby's Lone Crew Policy (Air %.0f, Warmth %.0f, Health %.0f, woozy %.0f s)."), *CachedName,
		Air, Warmth, Health, Tuning.LoneCrewWoozySeconds);
	SendOwnerSample(true);
	SendPublicSample(true);
}

bool UCrewVitalsComponent::ServerMoveToCrewQuarters(ACharacter* Character)
{
	const AActor* Quarters = Character ? ULaunchSequenceComponent::FindCrewQuarters(Character) : nullptr;
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!Quarters || !World || !Character->HasAuthority())
	{
		return false;
	}
	// Each crew body its own spot: its index among the crew pawns (possessed or not), 0, +1, -1, +2 ... across
	int32 Slot = 0;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (*It == Character)
		{
			break;
		}
		if (Get(*It))
		{
			++Slot;
		}
	}
	const float Side = (Slot % 2 == 1) ? 1.0f : -1.0f;
	const float Offset = Side * static_cast<float>((Slot + 1) / 2) * TTMCrewVitalsLocal::CrewVitalsQuartersSpreadCm;
	const FVector Spot = Quarters->GetActorLocation() + Quarters->GetActorRightVector() * Offset;
	return Character->TeleportTo(Spot, Quarters->GetActorRotation(), false, true);
}

bool& UCrewVitalsComponent::TestForceDrains()
{
#if !UE_BUILD_SHIPPING
	return TTMCrewVitalsLocal::GCrewVitalsTestForceDrains;
#else
	static bool bNever = false;
	bNever = false;
	return bNever;
#endif
}

void UCrewVitalsComponent::TestSetAirOverride(const FTTMAirReading* Reading)
{
#if !UE_BUILD_SHIPPING
	bTestAirOverride = Reading != nullptr;
	TestAirOverride = Reading ? *Reading : FTTMAirReading();
#endif
}

void UCrewVitalsComponent::RunDebugCommand(APlayerController* PC, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
#if !UE_BUILD_SHIPPING
	UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	TArray<FString> Words;
	Args.TrimStartAndEnd().ParseIntoArrayWS(Words);

	// The target: a player named in the last word, else the caller's own pawn
	auto FindPlayer = [World](const FString& Name) -> APawn*
	{
		if (Name.IsEmpty())
		{
			return nullptr;
		}
		const AGameStateBase* GameState = World->GetGameState();
		if (!GameState)
		{
			return nullptr;
		}
		for (APlayerState* PS : GameState->PlayerArray)
		{
			if (PS && PS->GetPawn() && PS->GetPlayerName().Contains(Name, ESearchCase::IgnoreCase))
			{
				return PS->GetPawn();
			}
		}
		return nullptr;
	};
	auto Describe = [](const APawn* Pawn)
	{
		const UCrewVitalsComponent* Vitals = Get(Pawn);
		const APlayerState* PS = Pawn ? Pawn->GetPlayerState() : nullptr;
		return FString::Printf(TEXT("%s: %s"), PS ? *PS->GetPlayerName() : *GetNameSafe(Pawn),
			Vitals ? *Vitals->DescribeForDebug() : TEXT("no vitals component"));
	};

	if (Command.Equals(TEXT("Vitals"), ESearchCase::IgnoreCase))
	{
		APawn* Target = Words.Num() > 0 ? FindPlayer(Words[0]) : PC->GetPawn<APawn>();
		if (!Target)
		{
			OutLines.Add(FString::Printf(TEXT("no player \"%s\"."), Words.Num() > 0 ? *Words[0] : TEXT("")));
			return;
		}
		OutLines.Add(Describe(Target));
		OutLines.Add(FString::Printf(TEXT("drains %s (VitalsGod %s)"), AreDrainsOn(World) ? TEXT("on") : TEXT("off"),
			IsGodMode(World) ? TEXT("on") : TEXT("off")));
		OutLines.Add(FString::Printf(TEXT("hold: %s | fore: %s"), *TTMShipAir::Describe(TTMShipAir::ReadSpace(World, ETTMAirSpace::Hold)),
			*TTMShipAir::Describe(TTMShipAir::ReadSpace(World, ETTMAirSpace::Fore))));
		if (const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(World))
		{
			OutLines.Add(Records->Describe());
		}
		return;
	}
	// V2: Blackout [player], Kill [player], Revive [player], Hurt <amount> [player], BodyUnpossess [player]
	if (Command.Equals(TEXT("Blackout"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("Kill"), ESearchCase::IgnoreCase)
		|| Command.Equals(TEXT("Revive"), ESearchCase::IgnoreCase))
	{
		APawn* Target = Words.Num() > 0 ? FindPlayer(Words[0]) : PC->GetPawn<APawn>();
		UCrewVitalsComponent* Vitals = Get(Target);
		if (!Vitals && Command.Equals(TEXT("Revive"), ESearchCase::IgnoreCase))
		{
			// V3: a spectator (no pawn) is revived back into their own body, or a new pawn
			APlayerController* Spectator = Words.Num() > 0 ? nullptr : PC;
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It && !Spectator; ++It)
			{
				APlayerController* Each = It->Get();
				if (Each && Each->PlayerState && !Each->GetPawn() && Each->PlayerState->GetPlayerName().Contains(Words[0], ESearchCase::IgnoreCase))
				{
					Spectator = Each;
				}
			}
			UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(World);
			if (Spectator && !Spectator->GetPawn() && Loss && Loss->ServerReviveSpectator(Spectator, TEXT("debug Revive")))
			{
				OutLines.Add(FString::Printf(TEXT("%s is back in a body."), *Spectator->PlayerState->GetPlayerName()));
				return;
			}
		}
		if (!Vitals)
		{
			OutLines.Add(FString::Printf(TEXT("no player \"%s\" with vitals."), Words.Num() > 0 ? *Words[0] : TEXT("")));
			return;
		}
		bool bDone = false;
		if (Command.Equals(TEXT("Blackout"), ESearchCase::IgnoreCase))
		{
			Vitals->Air = 0.0f;
			bDone = Vitals->ServerBlackOut(ECrewDeathCause::Air, TEXT("debug Blackout"));
		}
		else if (Command.Equals(TEXT("Kill"), ESearchCase::IgnoreCase))
		{
			bDone = Vitals->State != EVitalState::Dead;
			Vitals->ServerApplyHit(FMath::Max(Vitals->Health, 1.0f), FName(TEXT("Debug")));
		}
		else
		{
			bDone = Vitals->ServerRevive(TEXT("debug Revive"));
		}
		OutLines.Add(bDone ? Describe(Target) : FString::Printf(TEXT("nothing to do: %s"), *Describe(Target)));
		return;
	}
	if (Command.Equals(TEXT("Hurt"), ESearchCase::IgnoreCase))
	{
		if (Words.Num() < 1 || !Words[0].IsNumeric())
		{
			OutLines.Add(TEXT("usage: Hurt <amount> [player]"));
			return;
		}
		APawn* Target = Words.Num() > 1 ? FindPlayer(Words[1]) : PC->GetPawn<APawn>();
		UCrewVitalsComponent* Vitals = Get(Target);
		if (!Vitals)
		{
			OutLines.Add(TEXT("no such player."));
			return;
		}
		Vitals->ServerApplyHit(FCString::Atof(*Words[0]), FName(TEXT("Hurt")));
		OutLines.Add(Describe(Target));
		return;
	}
	if (Command.Equals(TEXT("BodyUnpossess"), ESearchCase::IgnoreCase))
	{
		// Flips: the named player's controller lets go of its pawn (the body stays), or takes it back
		static TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<APawn>> UnpossessedBodies;
		APlayerController* TargetPC = PC;
		if (Words.Num() > 0)
		{
			TargetPC = nullptr;
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				APlayerController* Each = It->Get();
				if (Each && Each->PlayerState && Each->PlayerState->GetPlayerName().Contains(Words[0], ESearchCase::IgnoreCase))
				{
					TargetPC = Each;
					break;
				}
			}
		}
		if (!TargetPC)
		{
			OutLines.Add(TEXT("no such player."));
			return;
		}
		if (APawn* Pawn = TargetPC->GetPawn())
		{
			UnpossessedBodies.Add(TargetPC, Pawn);
			TargetPC->UnPossess();
			OutLines.Add(FString::Printf(TEXT("%s's controller let go of %s (BodyUnpossess again to take it back)."),
				*TargetPC->PlayerState->GetPlayerName(), *Pawn->GetName()));
		}
		else if (const TWeakObjectPtr<APawn>* Body = UnpossessedBodies.Find(TargetPC); Body && Body->IsValid())
		{
			TargetPC->Possess(Body->Get());
			UnpossessedBodies.Remove(TargetPC);
			OutLines.Add(TEXT("body taken back."));
		}
		else
		{
			OutLines.Add(TEXT("no pawn and no body to take back."));
		}
		return;
	}
	if (Command.Equals(TEXT("VitalsSet"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("SuitAir"), ESearchCase::IgnoreCase))
	{
		const bool bSuitAir = Command.Equals(TEXT("SuitAir"), ESearchCase::IgnoreCase);
		const int32 ValueIndex = bSuitAir ? 0 : 1;
		if (Words.Num() <= ValueIndex || !Words[ValueIndex].IsNumeric())
		{
			OutLines.Add(bSuitAir ? TEXT("usage: SuitAir <0-100> [player]") : TEXT("usage: VitalsSet <Air|Warmth|Health> <0-100> [player]"));
			return;
		}
		APawn* Target = Words.Num() > ValueIndex + 1 ? FindPlayer(Words[ValueIndex + 1]) : PC->GetPawn<APawn>();
		UCrewVitalsComponent* Vitals = Get(Target);
		const FName Vital = bSuitAir ? FName(TEXT("Tank")) : FName(*Words[0]);
		if (!Vitals || !Vitals->ServerSetVital(Vital, FCString::Atof(*Words[ValueIndex])))
		{
			OutLines.Add(TEXT("no such player or vital."));
			return;
		}
		OutLines.Add(Describe(Target));
		return;
	}
	if (Command.Equals(TEXT("VitalsGod"), ESearchCase::IgnoreCase))
	{
		const FString Word = Words.Num() > 0 ? Words[0] : FString();
		const bool bOn = Word.Equals(TEXT("on"), ESearchCase::IgnoreCase) ? true
			: Word.Equals(TEXT("off"), ESearchCase::IgnoreCase) ? false : !IsGodMode(World);
		SetGodMode(World, bOn);
		UE_LOG(LogVitals, Log, TEXT("[Vitals] VitalsGod %s."), bOn ? TEXT("on") : TEXT("off"));
		OutLines.Add(FString::Printf(TEXT("VitalsGod %s: %s"), bOn ? TEXT("on") : TEXT("off"),
			bOn ? TEXT("no drains for anyone (this session)") : TEXT("drains back to the rules")));
		return;
	}
	// V3: DeadList, CrewLostNow, Spectate <next|back|view|ping>
	if (Command.Equals(TEXT("DeadList"), ESearchCase::IgnoreCase))
	{
		if (const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(World))
		{
			OutLines.Add(Records->Describe());
			FString CrewLine;
			TArray<FString> DeathLines;
			Records->BuildResultsLines(CrewLine, DeathLines);
			OutLines.Add(CrewLine);
			OutLines.Append(DeathLines);
		}
		if (const UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(World))
		{
			OutLines.Add(Loss->Describe());
		}
		return;
	}
	if (Command.Equals(TEXT("CrewLostNow"), ESearchCase::IgnoreCase))
	{
		UCrewLossSubsystem* Loss = UCrewLossSubsystem::Get(World);
		OutLines.Add(Loss && Loss->ServerBeginCrewLost(TEXT("debug CrewLostNow")) ? TEXT("CREW LOST: the all-dead end now.")
			: TEXT("not now (no mission before Payout, or already lost)."));
		return;
	}
	if (Command.Equals(TEXT("Spectate"), ESearchCase::IgnoreCase))
	{
		UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC);
		if (!Spectate || !Spectate->IsSpectating())
		{
			OutLines.Add(TEXT("not spectating (Kill yourself first)."));
			return;
		}
		const FString Word = Words.Num() > 0 ? Words[0] : FString(TEXT("next"));
		if (Word.Equals(TEXT("back"), ESearchCase::IgnoreCase))
		{
			Spectate->ServerStepWatch(-1);
		}
		else if (Word.Equals(TEXT("ping"), ESearchCase::IgnoreCase))
		{
			OutLines.Add(Spectate->ServerDoHecklePing() ? TEXT("ping.") : TEXT("no ping (not watching a crewmate, or within 3 s)."));
		}
		else if (!Word.Equals(TEXT("list"), ESearchCase::IgnoreCase))
		{
			Spectate->ServerStepWatch(+1);
		}
		TArray<AActor*> List;
		Spectate->BuildWatchList(List);
		TArray<FString> Names;
		for (const AActor* Each : List)
		{
			Names.Add(Each == Spectate->GetWatchTarget() ? FString::Printf(TEXT("[%s]"), *GetNameSafe(Each)) : GetNameSafe(Each));
		}
		OutLines.Add(FString::Printf(TEXT("WATCHING: %s | list: %s"), *Spectate->DescribeWatchTarget(), *FString::Join(Names, TEXT(", "))));
		return;
	}
	OutLines.Add(TEXT("unknown vitals command."));
#endif
}
