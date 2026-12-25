// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "EVA/EvaSuitComponent.h"
#include "Engine/World.h"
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
	SendOwnerSample(true);
}

bool UCrewVitalsComponent::TTMEvaAccessSuited(const AActor* Actor)
{
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Actor);
	return Suit && Suit->IsSuited();
}

void UCrewVitalsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMissionDirectorComponent* Director = bMissionBound ? UMissionDirectorComponent::Get(this) : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UCrewVitalsComponent::HandleMissionStarted);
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
		bMissionBound = true;
	}
}

void UCrewVitalsComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ServerResetToFull(TEXT("MissionStart"));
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

void UCrewVitalsComponent::ServerStep(float DeltaSeconds)
{
	using namespace TTMCrewVitalsLocal;
	TryBindMission();
	AActor* Owner = GetOwner();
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

	float NewAirRate = 0.0f;
	float NewWarmthRate = 0.0f;
	float NewTankRate = 0.0f;
	ComputeRates(Reading, bSuited, bDrainsOn, NewAirRate, NewWarmthRate, NewTankRate);
	SecondsSinceHit += DeltaSeconds;
	const float NewHealthRate = SecondsSinceHit >= Tuning.HealthRegenDelaySeconds ? Tuning.HealthRegenPerSecond : 0.0f;

	Air = FMath::Clamp(Air + NewAirRate * DeltaSeconds, 0.0f, 100.0f);
	Warmth = FMath::Clamp(Warmth + NewWarmthRate * DeltaSeconds, 0.0f, 100.0f);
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

	// V1: at 0 nothing happens yet but a log line
	const float Values[4] = { Air, Warmth, Health, bSuited ? SuitTank : 100.0f };
	static const TCHAR* const Names[4] = { TEXT("Air"), TEXT("Warmth"), TEXT("Health"), TEXT("suit tank") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const uint8 Bit = static_cast<uint8>(1 << Index);
		if (Values[Index] <= 0.0f && (ZeroLogged & Bit) == 0)
		{
			ZeroLogged |= Bit;
			UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: %s at 0 (%s). V1: no blackout yet."), *GetNameSafe(Owner), Names[Index],
				*TTMShipAir::Describe(Reading));
		}
		else if (Values[Index] > 0.0f)
		{
			ZeroLogged &= static_cast<uint8>(~Bit);
		}
	}

	const float Low = Tuning.LowVitalBelow;
	// The tank counts while it is your air: in bad air with drains on, under 25 % or empty (no flicker to Fine when it
	// runs dry and Air is still above 30)
	const bool bTankLow = bSuited && Reading.IsBad() && bDrainsOn && SuitTank < Tuning.LowTankBelowPercent;
	const bool bLow = Air < Low || Warmth < Low || Health < Low || bTankLow;
	const EVitalState NewState = bLow ? EVitalState::Low : EVitalState::Fine;
	if (NewState != State)
	{
		UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: %s -> %s (%s)."), *GetNameSafe(Owner), CrewVitalsStateName(State), CrewVitalsStateName(NewState),
			*DescribeForDebug());
		State = NewState;
	}

	// Should: the pilot's CREW OUTSIDE line reads an outside spacewalker's tank time in 10 s steps
	uint8 NewStep = 255;
	if (bSuited && Reading.Space == ETTMAirSpace::Outside)
	{
		const float Seconds = SuitTank / FMath::Max(Tuning.GetSuitTankDrainPerSecond(), 0.001f);
		NewStep = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Seconds / CrewVitalsOutsideStepSeconds), 0, 254));
	}
	OutsideTankStep = NewStep;

	const bool bChanged = Reading.Pack() != LastReading.Pack() || bSuited != bLastSuited || !bDrainsOn != bLastGated
		|| CrewVitalsRate100(AirRate) != OwnerNet.AirRate100 || CrewVitalsRate100(WarmthRate) != OwnerNet.WarmthRate100
		|| CrewVitalsRate100(HealthRate) != OwnerNet.HealthRate100 || CrewVitalsRate100(TankRate) != OwnerNet.TankRate100;
	LastReading = Reading;
	bLastSuited = bSuited;
	bLastGated = !bDrainsOn;
	SendOwnerSample(bChanged);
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
	using namespace TTMCrewVitalsLocal;
	const UCrewVitalsComponent* Vitals = Get(Pawn);
	FCrewVitalsView View;
	if (!Vitals || !Vitals->GetView(View))
	{
		return false;
	}
	const FCrewVitalsTuning& T = Vitals->Tuning;
	const UWorld* World = Pawn->GetWorld();
	const bool bBlinkOn = FMath::Frac((World ? World->GetRealTimeSeconds() : 0.0) * CrewVitalsBlinkHz) < 0.5;
	bool bLowRed = false;
	bool bSolidRed = false;
	bool bDim = false;
	TArray<FString> Sections;

	const FString Cause = TTMShipAir::CauseText(View.Reading, View.bSuited);
	const bool bBad = View.Reading.IsBad();
	const bool bAirDraining = View.AirRate < 0.0f;
	if (View.Air <= 0.0f && bBad)
	{
		Sections.Add(Cause.IsEmpty() ? FString(TEXT("AIR 0")) : FString::Printf(TEXT("AIR 0  |  %s"), *Cause));
		bSolidRed = true;
	}
	else if (bAirDraining)
	{
		// Tank empty, or unsuited in bad air: the seconds until Air is 0 at the current rate, red
		const float Seconds = View.Air / FMath::Max(-View.AirRate, 0.001f);
		Sections.Add(FString::Printf(TEXT("AIR %s  |  %s"), *CrewVitalsClock(Seconds), *Cause));
		bSolidRed = View.Air < T.LowVitalBelow ? false : true;
		bLowRed = View.Air < T.LowVitalBelow;
	}
	else if (View.bSuited && View.SuitTank <= 0.0f)
	{
		// The tank is empty but you breathe ship air: Air getting back to full, then nothing (the locker prompt says refill)
		if (View.Air < CrewVitalsFullBelow)
		{
			Sections.Add(FString::Printf(TEXT("AIR %d"), FMath::FloorToInt(View.Air)));
			bLowRed = View.Air < T.LowVitalBelow;
		}
	}
	else if (View.bSuited)
	{
		// The tank's time left at the nominal rate; counting down with the cause while it feeds you
		const float Seconds = View.SuitTank / FMath::Max(T.GetSuitTankDrainPerSecond(), 0.001f);
		const bool bFeeding = View.TankRate < 0.0f;
		Sections.Add(bFeeding && !Cause.IsEmpty() ? FString::Printf(TEXT("AIR %s  |  %s"), *CrewVitalsClock(Seconds), *Cause)
			: FString::Printf(TEXT("AIR %s"), *CrewVitalsClock(Seconds)));
		bLowRed = bFeeding && View.SuitTank < T.LowTankBelowPercent;
		bDim = !bFeeding;
	}
	else if (View.Air < CrewVitalsFullBelow)
	{
		// Unsuited, getting your breath back (or holding it where nothing drains now)
		Sections.Add(FString::Printf(TEXT("AIR %d"), FMath::FloorToInt(View.Air)));
		bLowRed = View.Air < T.LowVitalBelow;
	}
	if (View.Warmth < CrewVitalsFullBelow)
	{
		Sections.Add(FString::Printf(TEXT("COLD %d"), FMath::FloorToInt(View.Warmth)));
		bLowRed = bLowRed || View.Warmth < T.LowVitalBelow;
		bSolidRed = bSolidRed || View.Warmth <= 0.0f;
		bDim = false;
	}
	if (View.Health < CrewVitalsFullBelow)
	{
		Sections.Add(FString::Printf(TEXT("HURT %d"), FMath::FloorToInt(View.Health)));
		bLowRed = bLowRed || View.Health < T.LowVitalBelow;
		bSolidRed = bSolidRed || View.Health <= 0.0f;
		bDim = false;
	}
	if (Sections.Num() == 0)
	{
		return false;
	}
	// The seated pilot: only while something drains or isn't full (a full tank's "AIR 4:00" stays off the pilot's view)
	if (bSeatedPilot && bDim)
	{
		return false;
	}
	OutLine = FString::Join(Sections, TEXT("  |  "));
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
	return FString::Printf(TEXT("Vitals: Air %.0f (%+.1f/s, %s) | Warmth %.0f (%+.1f/s) | Health %.0f | tank %s | %s%s"),
		View.Air, View.AirRate, *TTMShipAir::Describe(View.Reading), View.Warmth, View.WarmthRate, View.Health,
		View.bSuited ? *FString::Printf(TEXT("%.1f%% (%+.2f%%/s)"), View.SuitTank, View.TankRate) : TEXT("no suit"),
		CrewVitalsStateName(State), View.bGated ? TEXT(" | drains off") : TEXT(""));
}

void UCrewVitalsComponent::ServerApplyHit(float Amount, FName Cause)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Amount <= 0.0f)
	{
		return;
	}
	Health = FMath::Clamp(Health - Amount, 0.0f, 100.0f);
	SecondsSinceHit = 0.0;
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: hit %.0f (%s), Health %.0f."), *GetNameSafe(GetOwner()), Amount, *Cause.ToString(), Health);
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

void UCrewVitalsComponent::ServerResetToFull(const TCHAR* Why)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Air = 100.0f;
	Warmth = 100.0f;
	Health = 100.0f;
	SuitTank = 100.0f;
	SecondsSinceHit = 1000.0;
	ZeroLogged = 0;
	State = EVitalState::Fine;
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s: all full (%s)."), *GetNameSafe(GetOwner()), Why ? Why : TEXT(""));
	SendOwnerSample(true);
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
	OutLines.Add(TEXT("unknown vitals command."));
#endif
}
