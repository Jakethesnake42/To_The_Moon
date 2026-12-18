// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/OutsideStateComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaTypes.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "Physics/GrabberComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "OutsideState"

namespace TTMOutsideStateLocal
{
	/** Server update rate (s). */
	constexpr float OutsideStateTickSeconds = 0.1f;

	/** The pickup spots beside the CrewQuarters point when someone stands on it: 0, +1, -1, +2, -2 steps of this (cm). */
	constexpr float OutsideTugSpotStepCm = 80.0f;
	constexpr int32 OutsideTugSpotTries = 5;

	/** "0:41" */
	FString OutsideClock(float Seconds)
	{
		const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	const TCHAR* OutsideStateName(EOutsideState State)
	{
		switch (State)
		{
		case EOutsideState::Inside:				return TEXT("Inside");
		case EOutsideState::OutsideTethered:	return TEXT("OutsideTethered");
		case EOutsideState::Adrift:				return TEXT("ADRIFT");
		default:								return TEXT("?");
		}
	}

	const TCHAR* OutsideCauseName(EOutsideCause Cause)
	{
		switch (Cause)
		{
		case EOutsideCause::None:	return TEXT("None");
		case EOutsideCause::Self:	return TEXT("Self");
		case EOutsideCause::Event:	return TEXT("Event");
		default:					return TEXT("?");
		}
	}

	void OutsideTellEveryone(const UWorld* World, const FString& Notice)
	{
		if (!World)
		{
			return;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				PC->ClientMessage(Notice);
			}
		}
	}
}

UOutsideStateComponent::UOutsideStateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = TTMOutsideStateLocal::OutsideStateTickSeconds;
	SetIsReplicatedByDefault(true);
}

UOutsideStateComponent* UOutsideStateComponent::Get(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UOutsideStateComponent>() : nullptr;
}

void UOutsideStateComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UOutsideStateComponent, NetState);
}

void UOutsideStateComponent::BeginPlay()
{
	Super::BeginPlay();

	// Soft-loaded (an asset imported later stays None until a restart with ConstructorHelpers). No tug honk asset yet:
	// the delivery buzzer stands in (Art/Audio/README.md would add SFX_TugHonk)
	if (!TugHonkSound)
	{
		TugHonkSound = TTMEva::LoadEvaSfx(TEXT("SFX_TugHonk"), TEXT("SFX_DeliveryBuzzer"));
	}

	// Only the server derives the state; clients read the replicated struct
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		SetComponentTickEnabled(false);
	}
}

void UOutsideStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Nothing outlives the person: no timers (the tick is the clock), the tether is already off while adrift, and a
	// pending tug dies with the pawn (a drop-out is not billed a tow)
	if (UMissionDirectorComponent* Director = bMissionBound ? UMissionDirectorComponent::Get(this) : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UOutsideStateComponent::HandleMissionStarted);
	}
	bMissionBound = false;
	if (GetOwner() && GetOwner()->HasAuthority() && (IsAdrift() || NetState.bTugCalled))
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s left the game while %s%s: nothing left behind."), *GetPersonName(),
			TTMOutsideStateLocal::OutsideStateName(NetState.State), NetState.bTugCalled ? TEXT(" (tug was on its way)") : TEXT(""));
	}
	Super::EndPlay(EndPlayReason);
}

void UOutsideStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	// The director may come after this pawn: keep trying until bound
	if (!bMissionBound)
	{
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddUniqueDynamic(this, &UOutsideStateComponent::HandleMissionStarted);
			bMissionBound = true;
		}
	}
	ServerUpdate();
}

double UOutsideStateComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UOutsideStateComponent::MarkChanged()
{
	++NetState.ChangeCount;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

FString UOutsideStateComponent::GetPersonName() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
	return PlayerState ? PlayerState->GetPlayerName() : GetNameSafe(GetOwner());
}

float UOutsideStateComponent::GetBeaconSecondsLeft() const
{
	return IsBeaconRunning() ? FMath::Max(0.0f, static_cast<float>(NetState.TimerEndServerTime - GetServerNow())) : 0.0f;
}

float UOutsideStateComponent::GetTugSecondsLeft() const
{
	return NetState.bTugCalled ? FMath::Max(0.0f, static_cast<float>(NetState.TugArriveServerTime - GetServerNow())) : 0.0f;
}

FString UOutsideStateComponent::BuildBeaconShortText() const
{
	using namespace TTMOutsideStateLocal;

	if (NetState.bTugCalled)
	{
		return FString::Printf(TEXT("TUG %s"), *OutsideClock(GetTugSecondsLeft()));
	}
	if (!IsAdrift())
	{
		return FString();
	}
	if (NetState.bOnHull)
	{
		return TEXT("ON HULL");
	}
	return IsBeaconRunning() ? FString::Printf(TEXT("BEACON %s"), *OutsideClock(GetBeaconSecondsLeft())) : TEXT("BEACON");
}

bool UOutsideStateComponent::BuildMostUrgentBeaconText(const UObject* WorldContextObject, FString& OutText)
{
	using namespace TTMOutsideStateLocal;

	OutText.Reset();
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	bool bAny = false;
	bool bTug = false;
	float Lowest = TNumericLimits<float>::Max();
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const UOutsideStateComponent* Outside = IsValid(*It) ? Get(*It) : nullptr;
		if (!Outside || (!Outside->IsAdrift() && !Outside->IsTugCalled()))
		{
			continue;
		}
		bAny = true;
		bTug |= Outside->IsTugCalled();
		if (Outside->IsBeaconRunning())
		{
			Lowest = FMath::Min(Lowest, Outside->GetBeaconSecondsLeft());
		}
	}
	if (!bAny)
	{
		return false;
	}
	OutText = bTug ? FString(TEXT("TUG")) : (Lowest < TNumericLimits<float>::Max() ? OutsideClock(Lowest) : FString());
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Server

void UOutsideStateComponent::NotifyShakenOff(const FVector& Push)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	// A clipped spacewalker just swings to the end of the line: still a planned EVA
	if (TTMEvaPhysicsBridge::IsClipped(Character))
	{
		return;
	}
	PendingCause = EOutsideCause::Event;
	if (IsAdrift() && NetState.Cause != EOutsideCause::Event)
	{
		NetState.Cause = EOutsideCause::Event;
		MarkChanged();
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s shaken off while unclipped (push %.0f cm/s): cause Event."), *GetPersonName(), Push.Size());
	ServerUpdate();
}

void UOutsideStateComponent::ServerUnclipSelf()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	PendingCause = EOutsideCause::Self;
	TTMEvaPhysicsBridge::Unclip(Character, TEXT("own D-ring: unclipped outside"));
	ServerUpdate();
}

bool UOutsideStateComponent::CanUnclipSelf(const APlayerController* User, bool bCheckLook) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !User || User->GetPawn() != Character)
	{
		return false;
	}
	// Outside on your line, and not while the arrival reel-in is hauling you home
	if (!TTMEvaPhysicsBridge::IsOutside(Character) || !TTMEvaPhysicsBridge::IsClipped(Character) || TTMEvaPhysicsBridge::IsArrivalReeling(Character))
	{
		return false;
	}
	if (!bCheckLook)
	{
		return true;
	}
	// Looking down at your chest (from the body's up, so it works however the float leaves you)
	FVector ViewLocation;
	FRotator ViewRotation;
	User->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const float LookDownDeg = AEvaAirlock::GetTuningFor(this).UnclipLookDownDeg;
	const double Down = FVector::DotProduct(ViewRotation.Vector(), -Character->GetActorUpVector());
	return Down >= FMath::Sin(FMath::DegreesToRadians(LookDownDeg));
}

float UOutsideStateComponent::GetUnclipHoldSeconds() const
{
	return AEvaAirlock::GetTuningFor(this).UnclipHoldSeconds;
}

void UOutsideStateComponent::ServerUpdate()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!Character || !World || !Character->HasAuthority())
	{
		return;
	}

	const bool bOutside = TTMEvaPhysicsBridge::IsOutside(Character);
	const bool bClipped = TTMEvaPhysicsBridge::IsClipped(Character);
	const EOutsideState Derived = !bOutside ? EOutsideState::Inside : (bClipped ? EOutsideState::OutsideTethered : EOutsideState::Adrift);
	if (Derived != NetState.State)
	{
		ServerEnterState(Derived, bOutside ? (bClipped ? TEXT("clipped on outside") : TEXT("outside, unclipped")) : TEXT("inside the hatch"));
	}
	if (!IsOutside())
	{
		// A shake-off reported on the way in does not carry over to the next spacewalk
		PendingCause = EOutsideCause::None;
	}

	const double Now = GetServerNow();
	if (NetState.bTugCalled)
	{
		// Committed once it honks: the tug picks them up wherever they are now
		if (Now >= NetState.TugArriveServerTime)
		{
			ServerTugPickup();
		}
		return;
	}
	if (!IsAdrift())
	{
		return;
	}

	const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);

	// The arrival rule (EVA_Plan "When the ship arrives"): nobody floats outside when the depot appears
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	if (static_cast<uint8>(Phase) >= static_cast<uint8>(EMissionPhase::Arrival) && Phase != EMissionPhase::Complete)
	{
		ServerCallTug(TEXT("arrival: collected at once"), true);
		return;
	}

	// Back on the hull = holding a grab rail: the beacon stops; letting go (still unclipped) starts a fresh count
	const bool bOnHull = TTMEvaPhysicsBridge::IsOnRail(Character);
	if (bOnHull != NetState.bOnHull)
	{
		NetState.bOnHull = bOnHull;
		NetState.TimerEndServerTime = bOnHull ? -1.0 : Now + Tuning.BeaconSeconds;
		MarkChanged();
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s adrift: %s."), *GetPersonName(), bOnHull ? TEXT("grabbed a rail, beacon stopped") : TEXT("let go of the rail, beacon restarted"));
	}
	if (bOnHull)
	{
		return;
	}

	if (NetState.TimerEndServerTime > 0.0 && Now >= NetState.TimerEndServerTime)
	{
		ServerCallTug(TEXT("the beacon ran out"), false);
		return;
	}
	const float FromHull = GetDistanceFromHull(Character->GetActorLocation());
	if (FromHull > Tuning.TugCallRangeCm)
	{
		ServerCallTug(*FString::Printf(TEXT("%.0f m from the hull"), FromHull / 100.0f), false);
	}
}

void UOutsideStateComponent::ServerEnterState(EOutsideState NewState, const TCHAR* Why)
{
	using namespace TTMOutsideStateLocal;

	const EOutsideState OldState = NetState.State;
	if (NewState == OldState)
	{
		return;
	}
	const double Now = GetServerNow();
	NetState.State = NewState;

	if (NewState == EOutsideState::Adrift)
	{
		const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
		const ACharacter* Character = Cast<ACharacter>(GetOwner());
		NetState.Cause = PendingCause != EOutsideCause::None ? PendingCause : EOutsideCause::Self;
		PendingCause = EOutsideCause::None;
		NetState.AdriftStartServerTime = Now;
		NetState.bOnHull = TTMEvaPhysicsBridge::IsOnRail(Character);
		NetState.TimerEndServerTime = NetState.bOnHull ? -1.0 : Now + Tuning.BeaconSeconds;
		ServerFileReport();
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				PC->ClientMessage(FString::Printf(TEXT("[Suit] ADRIFT: your beacon gives you %.0f s. Grab a rail, get in the hatch or clip on at its D-ring."),
					Tuning.BeaconSeconds));
			}
		}
	}
	else if (!NetState.bTugCalled)
	{
		// (The tug pickup clears the adrift fields itself first: that one is a tow)
		if (OldState == EOutsideState::Adrift && NetState.AdriftStartServerTime >= 0.0)
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s is safe (%s) after %.0f s adrift: no tow."), *GetPersonName(), Why, Now - NetState.AdriftStartServerTime);
		}
		NetState.Cause = EOutsideCause::None;
		NetState.AdriftStartServerTime = -1.0;
		NetState.TimerEndServerTime = -1.0;
		NetState.bOnHull = false;
	}
	MarkChanged();
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: %s -> %s (%s%s)."), *GetPersonName(), OutsideStateName(OldState), OutsideStateName(NewState), Why,
		NewState == EOutsideState::Adrift ? *FString::Printf(TEXT(", cause %s"), OutsideCauseName(NetState.Cause)) : TEXT(""));
	OnOutsideStateChanged.Broadcast(this, OldState, NewState);
}

void UOutsideStateComponent::ServerFileReport()
{
	if (NetState.bReportFiled)
	{
		return;
	}
	NetState.bReportFiled = true;
	MarkChanged();
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Director->GetCurrentPhase() == EMissionPhase::None)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s adrift outside a mission: no spacewalk report billed."), *GetPersonName());
		return;
	}
	const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
	Director->RecordFee(Director->GetCurrentPhase(),
		FText::Format(LOCTEXT("FeeSpacewalkReport", "Gopher Spacelines Safety Office: spacewalk report filed for {0}"), FText::FromString(GetPersonName())),
		Tuning.SpacewalkReportFee, EMissionFeeCategory::AirlockRecovery);
}

bool UOutsideStateComponent::ServerCallTug(const TCHAR* Why, bool bImmediate)
{
	using namespace TTMOutsideStateLocal;

	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return false;
	}
	if (NetState.bTugCalled)
	{
		// Already honked: an immediate call (arrival, debug) only brings the pickup forward
		if (bImmediate)
		{
			ServerTugPickup();
			return true;
		}
		return false;
	}
	if (!IsAdrift())
	{
		return false;
	}

	const float Wait = bImmediate ? 0.0f : AEvaAirlock::GetTuningFor(this).TugWaitSeconds;
	NetState.bTugCalled = true;
	NetState.TugArriveServerTime = GetServerNow() + Wait;
	NetState.TimerEndServerTime = -1.0;
	MarkChanged();
	UE_LOG(LogEVA, Log, TEXT("[EVA] Tug called for %s (%s): pickup in %.0f s."), *GetPersonName(), Why, Wait);

	MulticastHonk(GetPersonName(), Wait);
	OutsideTellEveryone(GetWorld(), bImmediate
		? FString::Printf(TEXT("[Radio] Gopher Recovery Tug #7 collects %s."), *GetPersonName())
		: FString::Printf(TEXT("[Radio] HONK! Gopher Recovery Tug #7 is coming for %s: pickup in %.0f s."), *GetPersonName(), Wait));

	if (bImmediate)
	{
		ServerTugPickup();
	}
	return true;
}

void UOutsideStateComponent::ServerTugPickup()
{
	using namespace TTMOutsideStateLocal;

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!Character || !World || !Character->HasAuthority())
	{
		return;
	}
	const FString Who = GetPersonName();

	// Hands empty (what they held stays outside: the overboard rules take it), off the line (the reel is home and free),
	// walking, and in the crew quarters, still suited
	if (UGrabberComponent* Grabber = Character->FindComponentByClass<UGrabberComponent>(); Grabber && Grabber->IsHolding())
	{
		Grabber->ForceRelease(EGrabReleaseReason::Dropped);
	}
	TTMEvaPhysicsBridge::Unclip(Character, TEXT("tug pickup: the reel resets"));
	TTMEvaPhysicsBridge::ExitToWalking(Character);
	if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
	{
		Move->Velocity = FVector::ZeroVector;
	}

	bool bMoved = false;
	if (const AActor* Quarters = ULaunchSequenceComponent::FindCrewQuarters(this))
	{
		const FRotator Facing(0.0f, Quarters->GetActorRotation().Yaw, 0.0f);
		for (int32 Slot = 0; Slot < OutsideTugSpotTries && !bMoved; ++Slot)
		{
			const float Step = static_cast<float>((Slot + 1) / 2) * ((Slot % 2) == 1 ? 1.0f : -1.0f);
			const FVector Spot = Quarters->GetActorLocation() + Facing.RotateVector(FVector(0.0f, Step * OutsideTugSpotStepCm, 0.0f));
			bMoved = Character->TeleportTo(Spot, Facing, false, false);
		}
		if (!bMoved)
		{
			bMoved = Character->TeleportTo(Quarters->GetActorLocation(), Facing, false, true);
		}
		if (bMoved)
		{
			if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
			{
				PC->ClientSetRotation(Facing);
			}
		}
	}
	else
	{
		UE_LOG(LogEVA, Warning, TEXT("[EVA] Tug pickup for %s: no actor tagged %s (PF_CrewQuarters), so they are set down in the airlock."),
			*Who, *ULaunchSequenceComponent::CrewQuartersTag.ToString());
		FVector Spot;
		if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
		{
			FVector Out;
			Airlock->GetHatchPlane(Spot, Out);
			bMoved = Character->TeleportTo(Spot - Out * 150.0f, Character->GetActorRotation(), false, true);
		}
	}

	// Re-derive now (walking = Inside), so nobody sees a stale ADRIFT for a tick. Not through ServerUpdate: a pickup that
	// could not move them must not call the tug again from inside itself
	NetState.bTugCalled = false;
	NetState.TugArriveServerTime = -1.0;
	const bool bStillOutside = TTMEvaPhysicsBridge::IsOutside(Character);
	const EOutsideState Derived = !bStillOutside ? EOutsideState::Inside
		: (TTMEvaPhysicsBridge::IsClipped(Character) ? EOutsideState::OutsideTethered : EOutsideState::Adrift);
	if (Derived == EOutsideState::Adrift && NetState.State == EOutsideState::Adrift)
	{
		// Still out there (no room to move them): a fresh beacon, so the next tug comes
		NetState.bOnHull = TTMEvaPhysicsBridge::IsOnRail(Character);
		NetState.TimerEndServerTime = NetState.bOnHull ? -1.0 : GetServerNow() + AEvaAirlock::GetTuningFor(this).BeaconSeconds;
	}
	else if (Derived != EOutsideState::Adrift)
	{
		NetState.Cause = EOutsideCause::None;
		NetState.AdriftStartServerTime = -1.0;
		NetState.TimerEndServerTime = -1.0;
		NetState.bOnHull = false;
	}
	MarkChanged();
	ServerEnterState(Derived, TEXT("tug pickup"));

	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this); Director && Director->GetCurrentPhase() != EMissionPhase::None)
	{
		Director->RecordFee(Director->GetCurrentPhase(),
			FText::Format(LOCTEXT("FeeCrewTow", "Picked up by Gopher Recovery Tug #7: {0}. Invoiced for the tow."), FText::FromString(Who)),
			AEvaAirlock::GetTuningFor(this).CrewTowFee, EMissionFeeCategory::AirlockRecovery);
	}
	OutsideTellEveryone(World, FString::Printf(TEXT("[Ship] Picked up by Gopher Recovery Tug #7: %s, back in the crew quarters. Invoiced for the tow."), *Who));
	UE_LOG(LogEVA, Log, TEXT("[EVA] Tug pickup: %s %s."), *Who, bMoved ? TEXT("is back in the crew quarters") : TEXT("could NOT be moved (left where they are)"));
}

bool UOutsideStateComponent::ServerSetBeaconSecondsLeft(float Seconds)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !IsAdrift() || NetState.bTugCalled || NetState.bOnHull)
	{
		return false;
	}
	NetState.TimerEndServerTime = GetServerNow() + FMath::Max(0.0f, Seconds);
	MarkChanged();
	return true;
}

void UOutsideStateComponent::ServerResetForMission()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	NetState.bReportFiled = false;
	NetState.bTugCalled = false;
	NetState.TugArriveServerTime = -1.0;
	if (IsAdrift())
	{
		// Still out there at MissionStart (the airlock sets everyone outside down): a fresh beacon, a fresh report
		NetState.TimerEndServerTime = NetState.bOnHull ? -1.0 : GetServerNow() + AEvaAirlock::GetTuningFor(this).BeaconSeconds;
	}
	MarkChanged();
}

void UOutsideStateComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ServerResetForMission();
}

int32 UOutsideStateComponent::ServerTugEveryoneAdrift(const UObject* WorldContextObject, const TCHAR* Why)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 0;
	}
	TArray<UOutsideStateComponent*> Targets;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		UOutsideStateComponent* Outside = IsValid(*It) ? Get(*It) : nullptr;
		if (Outside && (Outside->IsAdrift() || Outside->IsTugCalled()))
		{
			Targets.Add(Outside);
		}
	}
	for (UOutsideStateComponent* Outside : Targets)
	{
		Outside->ServerCallTug(Why, true);
	}
	return Targets.Num();
}

float UOutsideStateComponent::GetDistanceFromHull(const FVector& Where) const
{
	FVector Point;
	if (TTMEvaPhysicsBridge::FindRailPointNear(this, Where, Point))
	{
		return static_cast<float>(FVector::Dist(Point, Where));
	}
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
	{
		FVector Out;
		Airlock->GetHatchPlane(Point, Out);
		return static_cast<float>(FVector::Dist(Point, Where));
	}
	return -1.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Every machine

void UOutsideStateComponent::OnRep_NetState(const FOutsideNetState& OldState)
{
	if (OldState.State != NetState.State)
	{
		OnOutsideStateChanged.Broadcast(this, OldState.State, NetState.State);
	}
}

void UOutsideStateComponent::MulticastHonk_Implementation(const FString& Who, float WaitSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (TugHonkSound)
	{
		UGameplayStatics::PlaySound2D(this, TugHonkSound);
	}
	if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
	{
		const FText Line = WaitSeconds > 0.0f
			? FText::Format(LOCTEXT("TugRadio", "HONK HONK! Tug #7 inbound for {0}. Hold still, pickup in {1} seconds."),
				FText::FromString(Who), FText::AsNumber(FMath::RoundToInt(WaitSeconds)))
			: FText::Format(LOCTEXT("TugRadioNow", "HONK HONK! Tug #7 has {0}. Back to the crew quarters with you."), FText::FromString(Who));
		PA->Announce(LOCTEXT("TugSpeaker", "GOPHER RECOVERY TUG #7 (radio)"), Line, nullptr, AEvaAirlock::GetTuningFor(this).PASeconds);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug

FString UOutsideStateComponent::DescribeForDebug() const
{
	using namespace TTMOutsideStateLocal;

	FString Line = FString::Printf(TEXT("%s: %s"), *GetPersonName(), OutsideStateName(NetState.State));
	if (IsAdrift())
	{
		Line += FString::Printf(TEXT(" (%s)"), OutsideCauseName(NetState.Cause));
	}
	const FString Beacon = BuildBeaconShortText();
	if (!Beacon.IsEmpty())
	{
		Line += TEXT(" ") + Beacon;
	}
	if (NetState.AdriftStartServerTime >= 0.0)
	{
		Line += FString::Printf(TEXT(" | adrift %.0f s"), GetServerNow() - NetState.AdriftStartServerTime);
	}
	Line += NetState.bReportFiled ? TEXT(" | report filed") : TEXT(" | no report");
	if (IsOutside())
	{
		const float FromHull = GetDistanceFromHull(GetOwner()->GetActorLocation());
		if (FromHull >= 0.0f)
		{
			Line += FString::Printf(TEXT(" | %.0f m from the hull"), FromHull / 100.0f);
		}
	}
	return Line;
}

#undef LOCTEXT_NAMESPACE
