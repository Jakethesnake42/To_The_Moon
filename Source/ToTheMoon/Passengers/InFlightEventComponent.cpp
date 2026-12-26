// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/InFlightEventComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaAirlockControl.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaTypes.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Preflight/HoldDoor.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "ToTheMoonGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

// physics-netcode builds the people pull in parallel (Docs/PassengerExtras_Plan.md section 7). Each call below is checked
// with a requires-expression inside a template (the ShipMotionBridge pattern), so a missing header or a different
// signature compiles to the fallback (logged once) instead of breaking the build.
#if __has_include("Physics/PeoplePullComponent.h") && __has_include("Physics/PeoplePullTypes.h")
	#include "Physics/PeoplePullTypes.h"
	#include "Physics/PeoplePullComponent.h"
	#define TTM_INFLIGHT_HAS_PULL 1
#else
	#define TTM_INFLIGHT_HAS_PULL 0
#endif

#define LOCTEXT_NAMESPACE "InFlightEvents"

namespace TTMInFlightEventLocal
{
	/** After the burst, how often the server looks for the rear door shut again (s). */
	constexpr float InFlightAfterWatchSeconds = 0.25f;

	/** The rush bed in the cabin when the inner door was sealed before the burst (brief section 8). */
	constexpr float InFlightRushSealedVolume = 0.3f;
	constexpr float InFlightRushSealedLowPassHz = 800.0f;

	/** How often every machine checks the draft loop is still playing (s). */
	constexpr float InFlightDraftWindCheckSeconds = 0.5f;

	/** A debug eject outside a burst applies the witness mood this long after (s), once for a quick batch. */
	constexpr float InFlightWitnessDelaySeconds = 0.5f;

	/** The SEAL WARNING lamps blink at this period (s), lit for the first half (ArtStyle's 1 Hz "act now"). */
	constexpr float InFlightSealFlashPeriodSeconds = 1.0f;

	/** Debug ejects: set out this far past the rear door's plane, drifting at this speed, with this yaw spread (plan:
	 *  about 30 cm/s, mostly aft, a 15 degree random spread). The real drift is physics-netcode's. */
	constexpr float InFlightDebugEjectOutCm = 180.0f;
	constexpr float InFlightDebugEjectDriftCmS = 30.0f;
	constexpr float InFlightDebugEjectSpreadDeg = 15.0f;

	void InFlightWarnOnce(const TCHAR* Key, const FString& Message)
	{
		static TSet<FString> Warned;
		if (!Warned.Contains(Key))
		{
			Warned.Add(Key);
			UE_LOG(LogPassengers, Warning, TEXT("[Blowout] %s"), *Message);
		}
	}

	const TCHAR* InFlightPhaseName(EBlowoutPhase Phase)
	{
		switch (Phase)
		{
		case EBlowoutPhase::None:		return TEXT("none");
		case EBlowoutPhase::Warning:	return TEXT("warning");
		case EBlowoutPhase::Burst:		return TEXT("BURST");
		case EBlowoutPhase::After:		return TEXT("after");
		case EBlowoutPhase::Over:		return TEXT("over");
		case EBlowoutPhase::Skipped:	return TEXT("skipped");
		default:						return TEXT("?");
		}
	}

	/** The rear door: the airlock's outer door (ship layout L2), else the first AHoldDoor. */
	AHoldDoor* InFlightFindRearDoor(const UObject* WorldContextObject)
	{
		if (const AEvaAirlock* Airlock = AEvaAirlock::Get(WorldContextObject))
		{
			if (AHoldDoor* Door = Airlock->GetOuterDoor())
			{
				return Door;
			}
		}
		UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<AHoldDoor> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	void InFlightTellEveryone(const UWorld* World, const FString& Notice)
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

	FString InFlightPersonName(const AActor* Person)
	{
		const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Person);
		return Outside ? Outside->GetPersonName() : GetNameSafe(Person);
	}

	/** Stage 9: the run's blowout may still come: nothing has happened yet, or only a lever cycle (a lever or interlock
	 *  burst never uses up the scheduled blowout; its checks wait for the rear door to be shut again). */
	bool InFlightBlowoutSlotFree(const FBlowoutNetState& State)
	{
		return State.Phase == EBlowoutPhase::None || (UInFlightEventComponent::IsJettisonSource(State.Source)
			&& (State.Phase == EBlowoutPhase::After || State.Phase == EBlowoutPhase::Over));
	}

	/** Stage 9: the lever's fwoomp as the sealed cabin hears it (brief section 7). */
	constexpr float InFlightFwoompCabinVolume = 0.5f;
	constexpr float InFlightFwoompCabinLowPassHz = 800.0f;

	bool InFlightParseCause(const FString& Word, EOutsideCause& OutCause)
	{
		static const TPair<const TCHAR*, EOutsideCause> Causes[] = {
			{ TEXT("Event"), EOutsideCause::Event }, { TEXT("Consequence"), EOutsideCause::Consequence },
			{ TEXT("Lever"), EOutsideCause::Lever }, { TEXT("Interlock"), EOutsideCause::Interlock }, { TEXT("Self"), EOutsideCause::Self } };
		for (const TPair<const TCHAR*, EOutsideCause>& Cause : Causes)
		{
			if (Word.Equals(Cause.Key, ESearchCase::IgnoreCase))
			{
				OutCause = Cause.Value;
				return true;
			}
		}
		return false;
	}

#if TTM_INFLIGHT_HAS_PULL
	template <typename TSource>
	EOutsideCause InFlightCauseFromPull(TSource Source)
	{
		if constexpr (requires { TSource::Pop; })
		{
			if (Source == TSource::Pop)
			{
				return EOutsideCause::Consequence;
			}
		}
		if constexpr (requires { TSource::Lever; })
		{
			if (Source == TSource::Lever)
			{
				return EOutsideCause::Lever;
			}
		}
		if constexpr (requires { TSource::Interlock; })
		{
			if (Source == TSource::Interlock)
			{
				return EOutsideCause::Interlock;
			}
		}
		return EOutsideCause::Event;
	}

	template <typename TComp, typename TSource>
	bool InFlightStartPull(TComp* Comp, EBlowoutSource Source, bool bInnerSealed)
	{
		if constexpr (requires(TComp* C) { C->StartPull(TSource::Blowout, true); TSource::Pop; TSource::Lever; TSource::Interlock; })
		{
			// Stage 9: the lever's sealed burst is the pull's hold-only burst (bInnerSealed), source Lever; the interlock's
			// is the whole ship, source Interlock (Docs/PassengerExtras_Plan.md section 7; the pull is physics-netcode's)
			const TSource PullSource = Source == EBlowoutSource::Pop ? TSource::Pop
				: (Source == EBlowoutSource::Lever ? TSource::Lever : (Source == EBlowoutSource::Interlock ? TSource::Interlock : TSource::Blowout));
			Comp->StartPull(PullSource, bInnerSealed);
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TComp, typename TFunc>
	bool InFlightBindEjected(TComp* Comp, UObject* Owner, TFunc Func)
	{
		if constexpr (requires(TComp* C, UObject* O, TFunc F) { C->OnPersonEjected.AddWeakLambda(O, F); })
		{
			Comp->OnPersonEjected.AddWeakLambda(Owner, MoveTemp(Func));
			return true;
		}
		else
		{
			return false;
		}
	}

	template <typename TComp>
	bool InFlightIsPullActive(const TComp* Comp)
	{
		if constexpr (requires(const TComp* C) { C->IsPullActive(); })
		{
			return !!Comp->IsPullActive();
		}
		else
		{
			return false;
		}
	}

	/** Server: the people pull's burst serial (up by one on every StartPull), or -1 without the pull. */
	int32 InFlightPullSerial(const AActor* Owner)
	{
#if TTM_INFLIGHT_HAS_PULL
		if (const UPeoplePullComponent* Pull = Owner ? Owner->FindComponentByClass<UPeoplePullComponent>() : nullptr)
		{
			return static_cast<int32>(Pull->GetState().Serial);
		}
#endif
		return -1;
	}

	// The people pull has landed: a later API change must break the build here, not fall back quietly at run time
	static_assert(requires(UPeoplePullComponent* C) { C->StartPull(ETTMPullSource::Blowout, true); ETTMPullSource::Pop; },
		"UPeoplePullComponent::StartPull(ETTMPullSource, bool) changed: update InFlightStartPull");
	static_assert(requires(const UPeoplePullComponent* C) { C->IsPullActive(); }, "UPeoplePullComponent::IsPullActive changed");
#endif
}

UInFlightEventComponent::UInFlightEventComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UInFlightEventComponent* UInFlightEventComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UInFlightEventComponent>() : nullptr;
}

void UInFlightEventComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UInFlightEventComponent, BlowoutState);
}

bool UInFlightEventComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UInFlightEventComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UInFlightEventComponent::BeginPlay()
{
	Super::BeginPlay();

	// Soft-loaded (Docs/Gotchas.md: /Game/Audio is cooked). No seal hiss asset yet: the leak hiss stands in
	if (!HissSound)
	{
		HissSound = TTMEva::LoadEvaSfx(TEXT("SFX_SealHiss"), TEXT("SFX_LeakHiss"));
	}
	if (!PAChime)
	{
		PAChime = TTMEva::LoadEvaSfx(TEXT("SFX_PAChime"));
	}
	if (!BurstPopSound)
	{
		BurstPopSound = TTMEva::LoadEvaSfx(TEXT("SFX_BlowoutPop"));
	}
	if (!BurstRushSound)
	{
		BurstRushSound = TTMEva::LoadEvaSfx(TEXT("SFX_BlowoutRush"));
	}
	if (!ExpressFwoompSound)
	{
		ExpressFwoompSound = TTMEva::LoadEvaSfx(TEXT("SFX_ExpressFwoomp"), TEXT("SFX_HoldDoorBang"));
	}
	if (!DraftWindSound)
	{
		DraftWindSound = TTMEva::LoadEvaSfx(TEXT("SFX_DraftWind"));
	}
	// A warning or burst that started before this machine joined is old news (Docs/Gotchas.md, one-shot sounds)
	CuedWarningStartServerTime = BlowoutState.WarningStartServerTime;
	CuedBurstStartServerTime = BlowoutState.BurstStartServerTime;
	RefreshDraftWind();

	if (!HasServerAuthority())
	{
		return;
	}
	if (UMissionDirectorComponent* Director = GetOwner()->FindComponentByClass<UMissionDirectorComponent>())
	{
		Director->OnMissionStarted.AddDynamic(this, &UInFlightEventComponent::HandleMissionStarted);
		Director->OnPhaseChanged.AddDynamic(this, &UInFlightEventComponent::HandlePhaseChanged);
		bDirectorBound = true;
	}
	else
	{
		UE_LOG(LogPassengers, Error, TEXT("[Blowout] No mission director on %s: no in-flight events."), *GetNameSafe(GetOwner()));
	}
	ServerBindPull();
	ServerBindNav();
}

void UInFlightEventComponent::ServerBindNav()
{
	UShipNavComponent* Nav = HasServerAuthority() ? UShipNavComponent::Get(this) : nullptr;
	if (!Nav || BoundNav.Get() == Nav)
	{
		return;
	}
	if (UShipNavComponent* Old = BoundNav.Get())
	{
		Old->OnCruiseTimeLimit.RemoveDynamic(this, &UInFlightEventComponent::HandleCruiseTimeLimit);
	}
	Nav->OnCruiseTimeLimit.AddUniqueDynamic(this, &UInFlightEventComponent::HandleCruiseTimeLimit);
	BoundNav = Nav;
}

void UInFlightEventComponent::HandleCruiseTimeLimit()
{
	ServerCloseBlowoutWindow(TEXT("the Cruise time limit"));
}

void UInFlightEventComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ServerClearTimers();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DraftWindTimerHandle);
	}
	if (DraftWindAudio)
	{
		DraftWindAudio->Stop();
		DraftWindAudio = nullptr;
	}
	if (UMissionDirectorComponent* Director = (bDirectorBound && GetOwner()) ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UInFlightEventComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UInFlightEventComponent::HandlePhaseChanged);
	}
	bDirectorBound = false;
	if (UShipNavComponent* Nav = BoundNav.Get())
	{
		Nav->OnCruiseTimeLimit.RemoveDynamic(this, &UInFlightEventComponent::HandleCruiseTimeLimit);
	}
	BoundNav.Reset();
	Super::EndPlay(EndPlayReason);
}

void UInFlightEventComponent::ServerClearTimers()
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(TryTimerHandle);
		Timers.ClearTimer(WarningTimerHandle);
		Timers.ClearTimer(BurstTimerHandle);
		Timers.ClearTimer(AfterTimerHandle);
		Timers.ClearTimer(WitnessTimerHandle);
	}
}

void UInFlightEventComponent::ServerBindPull()
{
#if TTM_INFLIGHT_HAS_PULL
	UPeoplePullComponent* Pull = GetOwner() ? GetOwner()->FindComponentByClass<UPeoplePullComponent>() : nullptr;
	if (!Pull)
	{
		TTMInFlightEventLocal::InFlightWarnOnce(TEXT("NoPullComponent"), TEXT("no UPeoplePullComponent on the game state: nobody is pulled or ejected."));
		return;
	}
	bPullBound = TTMInFlightEventLocal::InFlightBindEjected(Pull, this, [this](APawn* Pawn, auto Source)
	{
		ServerHandleEjected(Pawn, TTMInFlightEventLocal::InFlightCauseFromPull(Source), TEXT("the people pull"), true);
	});
	if (!bPullBound)
	{
		TTMInFlightEventLocal::InFlightWarnOnce(TEXT("BindEjected"), TEXT("UPeoplePullComponent has no native OnPersonEjected(APawn*, ETTMPullSource): ejections are not handed to the outside state."));
	}
	// A passenger back in through the rear door: rescued now (the outside state's exit, the mood, the bonus)
	Pull->OnPersonReturned.AddWeakLambda(this, [](APawn* Pawn)
	{
		if (UOutsideStateComponent* Outside = IsValid(Pawn) ? UOutsideStateComponent::Get(Pawn) : nullptr)
		{
			Outside->ServerNotifyReturned();
		}
	});
#else
	TTMInFlightEventLocal::InFlightWarnOnce(TEXT("NoPullHeader"), TEXT("no Physics/PeoplePullComponent.h yet: the door pops but nobody is pulled (PaxEject / CrewEject still work)."));
#endif
}

bool UInFlightEventComponent::ServerStartPull(EBlowoutSource Source, bool bInnerSealed)
{
#if TTM_INFLIGHT_HAS_PULL
	UPeoplePullComponent* Pull = GetOwner() ? GetOwner()->FindComponentByClass<UPeoplePullComponent>() : nullptr;
	if (Pull && TTMInFlightEventLocal::InFlightStartPull<UPeoplePullComponent, ETTMPullSource>(Pull, Source, bInnerSealed))
	{
		return true;
	}
	TTMInFlightEventLocal::InFlightWarnOnce(TEXT("StartPull"), Pull
		? FString(TEXT("UPeoplePullComponent has no StartPull(ETTMPullSource::Blowout/Pop, bool): nobody is pulled."))
		: FString(TEXT("no UPeoplePullComponent on the game state: nobody is pulled.")));
	return false;
#else
	return false;
#endif
}

void UInFlightEventComponent::CommitState(const TCHAR* Why)
{
	++BlowoutState.ChangeCount;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	UE_LOG(LogPassengers, Verbose, TEXT("[Blowout] State %s (%s)."), TTMInFlightEventLocal::InFlightPhaseName(BlowoutState.Phase), Why);
	PlayCues();
}

void UInFlightEventComponent::OnRep_BlowoutState()
{
	PlayCues();
}

// ---------------------------------------------------------------------------------------------------------------------
// Any side

float UInFlightEventComponent::GetWarningSecondsLeft() const
{
	return IsWarning() ? FMath::Max(0.0f, static_cast<float>(BlowoutState.WarningStartServerTime + BlowoutState.WarningSeconds - GetServerNow())) : 0.0f;
}

float UInFlightEventComponent::GetBurstSecondsLeft() const
{
	return IsBurst() ? FMath::Max(0.0f, static_cast<float>(BlowoutState.BurstStartServerTime + BlowoutState.BurstSeconds - GetServerNow())) : 0.0f;
}

bool UInFlightEventComponent::GetSealWarningBlink(const UObject* WorldContextObject, bool& bOutOn)
{
	bOutOn = false;
	const UInFlightEventComponent* Events = Get(WorldContextObject);
	if (!Events || !Events->IsWarning() || Events->BlowoutState.WarningStartServerTime < 0.0)
	{
		return false;
	}
	// On-phase first, counted from the warning's start on the server clock
	const double Period = TTMInFlightEventLocal::InFlightSealFlashPeriodSeconds;
	const double Since = FMath::Max(0.0, Events->GetServerNow() - Events->BlowoutState.WarningStartServerTime);
	bOutOn = FMath::Fmod(Since, Period) < Period * 0.5;
	return true;
}

bool UInFlightEventComponent::IsSealWarningLit(const UObject* WorldContextObject)
{
	bool bOn = false;
	return GetSealWarningBlink(WorldContextObject, bOn) && bOn;
}

bool UInFlightEventComponent::IsSeatBeltSignForced(const UObject* WorldContextObject)
{
	const UInFlightEventComponent* Events = Get(WorldContextObject);
	return Events && (Events->IsWarning() || Events->IsBurst());
}

bool UInFlightEventComponent::IsBurstRunning(const UObject* WorldContextObject)
{
	const UInFlightEventComponent* Events = Get(WorldContextObject);
	return Events && Events->IsBurst();
}

void UInFlightEventComponent::PlayCues()
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	RefreshDraftWind();

	// The burst (brief section 8): the event's pop at the rear door, and the rush bed ship-wide (quiet and low-passed in
	// the cabin when the inner door was sealed in time)
	if (BlowoutState.Phase == EBlowoutPhase::Burst && BlowoutState.BurstStartServerTime >= 0.0
		&& BlowoutState.BurstStartServerTime != CuedBurstStartServerTime)
	{
		CuedBurstStartServerTime = BlowoutState.BurstStartServerTime;
		if (GetServerNow() - BlowoutState.BurstStartServerTime <= BlowoutState.BurstSeconds)
		{
			const AHoldDoor* Door = TTMInFlightEventLocal::InFlightFindRearDoor(this);
			if (BurstPopSound && Door && BlowoutState.Source == EBlowoutSource::Blowout)
			{
				UGameplayStatics::PlaySoundAtLocation(this, BurstPopSound, Door->GetDoorwayCentre());
			}
			// Stage 9: the lever's fwoomp (and the witnesses' cue in the sealed cabin, 2D and muffled)
			if (ExpressFwoompSound && IsJettisonSource(BlowoutState.Source))
			{
				if (Door)
				{
					UGameplayStatics::PlaySoundAtLocation(this, ExpressFwoompSound, Door->GetDoorwayCentre());
				}
				if (BlowoutState.Source == EBlowoutSource::Lever)
				{
					if (UAudioComponent* CabinFwoomp = UGameplayStatics::SpawnSound2D(this, ExpressFwoompSound, TTMInFlightEventLocal::InFlightFwoompCabinVolume))
					{
						CabinFwoomp->SetLowPassFilterEnabled(true);
						CabinFwoomp->SetLowPassFilterFrequency(TTMInFlightEventLocal::InFlightFwoompCabinLowPassHz);
					}
				}
			}
			if (BurstRushSound)
			{
				const APlayerController* LocalPC = World->GetFirstPlayerController();
				const APawn* LocalPawn = LocalPC ? LocalPC->GetPawn() : nullptr;
				const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
				const bool bInHold = LocalPawn && Airlock && Airlock->ContainsPoint(LocalPawn->GetActorLocation());
				const bool bMuffled = BlowoutState.bInnerSealedAtBurst && !bInHold;
				if (UAudioComponent* Rush = UGameplayStatics::SpawnSound2D(this, BurstRushSound, bMuffled ? TTMInFlightEventLocal::InFlightRushSealedVolume : 1.0f))
				{
					if (bMuffled)
					{
						Rush->SetLowPassFilterEnabled(true);
						Rush->SetLowPassFilterFrequency(TTMInFlightEventLocal::InFlightRushSealedLowPassHz);
					}
				}
			}
		}
	}

	if (BlowoutState.Phase != EBlowoutPhase::Warning || BlowoutState.WarningStartServerTime < 0.0
		|| BlowoutState.WarningStartServerTime == CuedWarningStartServerTime)
	{
		return;
	}
	CuedWarningStartServerTime = BlowoutState.WarningStartServerTime;
	if (GetServerNow() - BlowoutState.WarningStartServerTime > BlowoutState.WarningSeconds)
	{
		return;
	}
	// The hiss at the rear door, then Gibby on the PA (ArtStyle: cheery, nobody is harmed)
	if (HissSound)
	{
		const AHoldDoor* Door = TTMInFlightEventLocal::InFlightFindRearDoor(this);
		if (Door)
		{
			UGameplayStatics::PlaySoundAtLocation(this, HissSound, Door->GetDoorwayCentre());
		}
		else
		{
			UGameplayStatics::PlaySound2D(this, HissSound);
		}
	}
	if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
	{
		PA->Announce(LOCTEXT("PASpeaker", "GIBBY (PA)"),
			LOCTEXT("PABlowoutWarning", "Please remain seated with your seat belt fastened. Which it already is. Right?"),
			PAChime, AEvaAirlock::GetTuningFor(this).PASeconds);
	}
}

void UInFlightEventComponent::RefreshDraftWind()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !DraftWindSound)
	{
		return;
	}
	// Brief section 8: SFX_DraftWind loops at the rear door while the steady draft blows after the burst
	const bool bWant = BlowoutState.Phase == EBlowoutPhase::After && BlowoutState.Source != EBlowoutSource::Lever;
	const bool bPlaying = DraftWindAudio && DraftWindAudio->IsPlaying();
	if (bWant && !bPlaying)
	{
		if (const AHoldDoor* Door = TTMInFlightEventLocal::InFlightFindRearDoor(this))
		{
			DraftWindAudio = UGameplayStatics::SpawnSoundAtLocation(this, DraftWindSound, Door->GetDoorwayCentre());
		}
		if (!World->GetTimerManager().IsTimerActive(DraftWindTimerHandle))
		{
			World->GetTimerManager().SetTimer(DraftWindTimerHandle, this, &UInFlightEventComponent::RefreshDraftWind,
				TTMInFlightEventLocal::InFlightDraftWindCheckSeconds, true);
		}
	}
	else if (!bWant)
	{
		if (bPlaying)
		{
			DraftWindAudio->FadeOut(0.5f, 0.0f);
		}
		DraftWindAudio = nullptr;
		World->GetTimerManager().ClearTimer(DraftWindTimerHandle);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: the schedule

void UInFlightEventComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ServerBindNav();
	ServerClearTimers();
	EjectedThisBurst.Reset();
	bBurstWitnessesDone = false;
	WitnessedPullSerial = -1;
	CurrentRunType = RunType;
	InFlightEventsStartServerTime = -1.0;
	bInFlightEventsOpen = false;
#if TTM_INFLIGHT_HAS_PULL
	// No burst and nobody on the drift carries over into the new mission
	if (UPeoplePullComponent* Pull = GetOwner() ? GetOwner()->FindComponentByClass<UPeoplePullComponent>() : nullptr)
	{
		Pull->ServerResetForMission();
	}
#endif

	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	CachedTuning = Template->PassengerTuning;

	// Docs/PassengerExtras_Plan.md section 4 "The roll": once at MissionStart, Passenger and Mixed runs only
	const float Chance = FMath::Clamp(Template->BlowoutChance, 0.0f, 1.0f);
	const bool bCanRoll = RunType != EMissionRunType::Cargo;
	bBlowoutDue = bCanRoll && (RollOverride >= 0 ? RollOverride == 1 : FMath::FRand() < Chance);
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] Roll at MissionStart (%s run, chance %.2f%s): %s."),
		*UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString(), Chance,
		RollOverride >= 0 ? (RollOverride == 1 ? TEXT(", forced on") : TEXT(", forced off")) : TEXT(""),
		!bCanRoll ? TEXT("none on cargo runs") : (bBlowoutDue ? TEXT("a blowout is due in In-flight Events") : TEXT("no blowout this run")));

	const uint8 Count = BlowoutState.ChangeCount;
	BlowoutState = FBlowoutNetState();
	BlowoutState.ChangeCount = Count;
	BlowoutState.WarningSeconds = CachedTuning.BlowoutWarningSeconds;
	BlowoutState.BurstSeconds = CachedTuning.BlowoutBurstSeconds;
	CommitState(TEXT("mission start"));
}

bool UInFlightEventComponent::ServerCloseBlowoutWindowFor(const UObject* WorldContextObject, const TCHAR* Why)
{
	UInFlightEventComponent* Events = Get(WorldContextObject);
	return Events && Events->ServerCloseBlowoutWindow(Why);
}

bool UInFlightEventComponent::ServerCloseBlowoutWindow(const TCHAR* Why)
{
	if (!HasServerAuthority() || !bBlowoutDue)
	{
		return false;
	}
	if (BlowoutState.Phase == EBlowoutPhase::Warning || BlowoutState.Phase == EBlowoutPhase::Burst)
	{
		return false;	// already running: it plays out
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TryTimerHandle);
	}
	bBlowoutDue = false;
	// After a lever cycle the state stays the lever's (its after-burst watch may still run); only an untouched one shows Skipped
	if (BlowoutState.Phase == EBlowoutPhase::None)
	{
		BlowoutState.Phase = EBlowoutPhase::Skipped;
		CommitState(TEXT("blowout window closed"));
	}
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] skipped: %s (the blowout window closed)."), Why ? Why : TEXT("closed"));
	return true;
}

void UInFlightEventComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (NewPhase == EMissionPhase::InFlightEvents)
	{
		bInFlightEventsOpen = true;
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		InFlightEventsStartServerTime = Director ? Director->GetPhaseState().PhaseStartServerTime : GetServerNow();
		if (bBlowoutDue && TTMInFlightEventLocal::InFlightBlowoutSlotFree(BlowoutState))
		{
			const float Delay = FMath::Max(0.05f, CachedTuning.BlowoutWarningStartSeconds - static_cast<float>(GetServerNow() - InFlightEventsStartServerTime));
			World->GetTimerManager().SetTimer(TryTimerHandle, this, &UInFlightEventComponent::ServerTryStartWarning, Delay, false);
			UE_LOG(LogPassengers, Log, TEXT("[Blowout] In-flight Events: the blowout check runs at T+%.0f s."), CachedTuning.BlowoutWarningStartSeconds);
		}
	}
	else if (bInFlightEventsOpen)
	{
		// Our own flag, not OldPhase (Docs/Gotchas.md): a MissionStart mid-phase already cleared it, so the change that
		// follows cannot skip the next run's fresh roll
		bInFlightEventsOpen = false;
		World->GetTimerManager().ClearTimer(TryTimerHandle);
		if (bBlowoutDue && BlowoutState.Phase != EBlowoutPhase::None && TTMInFlightEventLocal::InFlightBlowoutSlotFree(BlowoutState))
		{
			// Stage 9: after a lever cycle the state stays the lever's (its after-burst watch may still run)
			bBlowoutDue = false;
			UE_LOG(LogPassengers, Log, TEXT("[Blowout] skipped: In-flight Events ended before the checks passed (after a lever cycle)."));
		}
		else if (bBlowoutDue && BlowoutState.Phase == EBlowoutPhase::None)
		{
			bBlowoutDue = false;
			BlowoutState.Phase = EBlowoutPhase::Skipped;
			CommitState(TEXT("phase ended"));
			UE_LOG(LogPassengers, Log, TEXT("[Blowout] skipped: In-flight Events ended before the checks passed."));
		}
	}
}

bool UInFlightEventComponent::ServerCheckConditions(FString& OutWhy) const
{
	using namespace TTMInFlightEventLocal;

	// Never outside Flight (not while docking)
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav || Nav->GetNavMode() != EShipNavMode::Flight)
	{
		OutWhy = TEXT("nav mode is not Flight");
		return false;
	}
	// Nobody outside, tethered or adrift (an EVA in progress never gets a blowout on top of it). Checked before the door:
	// an EVA has the rear door open too, and the log should name the EVA
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			const UOutsideStateComponent* Outside = IsValid(*It) ? UOutsideStateComponent::Get(*It) : nullptr;
			if (TTMEvaPhysicsBridge::IsOutside(*It) || (Outside && Outside->IsOutside()))
			{
				OutWhy = FString::Printf(TEXT("someone is outside (%s)"), *InFlightPersonName(*It));
				return false;
			}
		}
	}
	// An EVA with nobody out yet (cycled out, or cycling) opens the rear door too: name the EVA, not the door
	const AEvaAirlock* EvaAirlock = AEvaAirlock::Get(this);
	if (EvaAirlock && (EvaAirlock->IsCycling() || EvaAirlock->GetNetState().Cycle != EEvaAirlockCycle::Pressurised))
	{
		OutWhy = TEXT("an EVA is under way (the airlock is cycling or cycled out)");
		return false;
	}
	const AHoldDoor* Door = InFlightFindRearDoor(this);
	if (!Door)
	{
		OutWhy = TEXT("no rear door in the level");
		return false;
	}
	if (!Door->IsFullyClosed())
	{
		OutWhy = TEXT("rear door open");
		return false;
	}
	if (!Door->IsLatched())
	{
		OutWhy = TEXT("rear door not latched");
		return false;
	}
	// The hold has air: not cycling, not vented
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
	{
		if (Airlock->IsCycling() || Airlock->GetNetState().Cycle != EEvaAirlockCycle::Pressurised || Door->IsAirlockVented())
		{
			OutWhy = TEXT("hold not pressurised (airlock cycling or vented)");
			return false;
		}
	}
#if TTM_INFLIGHT_HAS_PULL
	if (const UPeoplePullComponent* Pull = GetOwner() ? GetOwner()->FindComponentByClass<UPeoplePullComponent>() : nullptr)
	{
		if (InFlightIsPullActive(Pull))
		{
			OutWhy = TEXT("a people pull is already running");
			return false;
		}
	}
#endif
	return true;
}

void UInFlightEventComponent::ServerTryStartWarning()
{
	// Stage 9: a lever or interlock burst still running holds the slot for a few seconds; it waits like a failed check
	// (retried below) instead of dropping the run's blowout
	const bool bLeverBusy = BlowoutState.Phase != EBlowoutPhase::None && IsJettisonSource(BlowoutState.Source)
		&& !TTMInFlightEventLocal::InFlightBlowoutSlotFree(BlowoutState);
	if (!HasServerAuthority() || !bBlowoutDue || (!bLeverBusy && !TTMInFlightEventLocal::InFlightBlowoutSlotFree(BlowoutState)))
	{
		return;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Director->GetCurrentPhase() != EMissionPhase::InFlightEvents)
	{
		return;
	}
	const float Elapsed = static_cast<float>(GetServerNow() - InFlightEventsStartServerTime);
	FString Why;
	if (bLeverBusy)
	{
		Why = TEXT("a lever cycle's burst is still running");
	}
	if (!bLeverBusy && ServerCheckConditions(Why))
	{
		ServerStartWarning(*FString::Printf(TEXT("In-flight Events T+%.0f s"), Elapsed));
		return;
	}
	if (Elapsed + 0.05f >= CachedTuning.BlowoutLastTrySeconds)
	{
		bBlowoutDue = false;
		// Stage 9: a lever cycle (its burst, or its After) keeps its own state (its watch shuts it when the rear door is shut)
		if (!bLeverBusy && BlowoutState.Phase != EBlowoutPhase::After)
		{
			BlowoutState.Phase = EBlowoutPhase::Skipped;
			CommitState(TEXT("checks failed"));
		}
		UE_LOG(LogPassengers, Log, TEXT("[Blowout] skipped: %s (still failing at T+%.0f s)."), *Why, Elapsed);
		return;
	}
	const float Next = FMath::Max(0.05f, FMath::Min(CachedTuning.BlowoutRetrySeconds, CachedTuning.BlowoutLastTrySeconds - Elapsed));
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] T+%.0f s: not yet (%s); trying again in %.1f s."), Elapsed, *Why, Next);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(TryTimerHandle, this, &UInFlightEventComponent::ServerTryStartWarning, Next, false);
	}
}

void UInFlightEventComponent::ServerStartWarning(const TCHAR* Why)
{
	UWorld* World = GetWorld();
	if (!World || !HasServerAuthority())
	{
		return;
	}
	bBlowoutDue = false;
	World->GetTimerManager().ClearTimer(TryTimerHandle);

	BlowoutState.Phase = EBlowoutPhase::Warning;
	BlowoutState.Source = EBlowoutSource::Blowout;
	BlowoutState.WarningStartServerTime = GetServerNow();
	BlowoutState.BurstStartServerTime = -1.0;
	BlowoutState.WarningSeconds = FMath::Max(0.5f, CachedTuning.BlowoutWarningSeconds);
	BlowoutState.BurstSeconds = FMath::Max(0.5f, CachedTuning.BlowoutBurstSeconds);
	BlowoutState.bInnerSealedAtBurst = false;
	BlowoutState.EjectedCount = 0;
	CommitState(TEXT("warning"));

	World->GetTimerManager().SetTimer(WarningTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		ServerStartBurst(EBlowoutSource::Blowout, TEXT("the warning ran out"));
	}), BlowoutState.WarningSeconds, false);

	TTMInFlightEventLocal::InFlightTellEveryone(World,
		TEXT("[Ship] SEAL WARNING: the rear door seal is going! Grab a handle, or seal the inner door NOW."));
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] Warning (%s): the rear door seal hisses; the burst in %.1f s."), Why, BlowoutState.WarningSeconds);
}

void UInFlightEventComponent::ServerStartBurst(EBlowoutSource Source, const TCHAR* Why)
{
	UWorld* World = GetWorld();
	if (!World || !HasServerAuthority() || BlowoutState.Phase == EBlowoutPhase::Burst)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(WarningTimerHandle);
	World->GetTimerManager().ClearTimer(AfterTimerHandle);

	// The inner door save (plan section 4): sealed now = the cabin is safe; a wheel still turning is torn out of the hands
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	const bool bSealed = Airlock && Airlock->IsInnerSealed();
	ServerTearWheels();

	// The blowout and the lever open the door themselves (the built pop: the bang, the jolt, the burst draft). The
	// pre-flight pop already did.
	if (Source != EBlowoutSource::Pop)
	{
		if (ULaunchSequenceComponent* Launch = GetOwner()->FindComponentByClass<ULaunchSequenceComponent>())
		{
			Launch->ServerPopDoorForEvent(Source == EBlowoutSource::Blowout ? TEXT("the blowout") : TEXT("the Express Disembarkation lever"));
		}
	}

	BlowoutState.Phase = EBlowoutPhase::Burst;
	BlowoutState.Source = Source;
	BlowoutState.BurstStartServerTime = GetServerNow();
	BlowoutState.BurstSeconds = FMath::Max(0.5f, CachedTuning.BlowoutBurstSeconds);
	BlowoutState.bInnerSealedAtBurst = bSealed;
	BlowoutState.EjectedCount = 0;
	EjectedThisBurst.Reset();
	bBurstWitnessesDone = false;
	WitnessedPullSerial = -1;
	CommitState(TEXT("burst"));

	const bool bPulled = ServerStartPull(Source, bSealed);
	World->GetTimerManager().SetTimer(BurstTimerHandle, this, &UInFlightEventComponent::ServerEndBurst, BlowoutState.BurstSeconds, false);
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] BURST (%s, %s): inner door %s; people pull %s; %.1f s."),
		Source == EBlowoutSource::Pop ? TEXT("pre-flight door pop, cause Consequence")
			: (Source == EBlowoutSource::Lever ? TEXT("Express Disembarkation lever, cause Lever")
			: (Source == EBlowoutSource::Interlock ? TEXT("lever with the interlock open, cause Interlock") : TEXT("blowout, cause Event"))), Why,
		bSealed ? TEXT("SEALED (only the hold is pulled)") : TEXT("OPEN (the cabin is pulled too)"),
		bPulled ? TEXT("started") : TEXT("NOT available"), BlowoutState.BurstSeconds);
}

void UInFlightEventComponent::ServerEndBurst()
{
	UWorld* World = GetWorld();
	if (!World || BlowoutState.Phase != EBlowoutPhase::Burst)
	{
		return;
	}
	BlowoutState.Phase = EBlowoutPhase::After;
	CommitState(TEXT("burst over"));
	World->GetTimerManager().ClearTimer(WitnessTimerHandle);
	// The round clears the list: keep who went out, so a second ejection report of the same person in this burst is not
	// counted (or moaned about) twice
	const TArray<TWeakObjectPtr<APawn>> OutThisBurst = EjectedThisBurst;
	ServerApplyWitnesses();
	EjectedThisBurst = OutThisBurst;
	// Late ejections from this burst (the pull's after-burst watch, late moves) count toward it, without a second round
	bBurstWitnessesDone = true;
	WitnessedPullSerial = TTMInFlightEventLocal::InFlightPullSerial(GetOwner());
	World->GetTimerManager().SetTimer(AfterTimerHandle, this, &UInFlightEventComponent::ServerWatchAfter,
		TTMInFlightEventLocal::InFlightAfterWatchSeconds, true);
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] Burst over (%d ejected): the steady draft blows until the rear door is shut."), BlowoutState.EjectedCount);
}

void UInFlightEventComponent::ServerWatchAfter()
{
	const AHoldDoor* Door = TTMInFlightEventLocal::InFlightFindRearDoor(this);
	if (BlowoutState.Phase != EBlowoutPhase::After)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(AfterTimerHandle);
		}
		return;
	}
	if (Door && !Door->IsFullyClosed())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AfterTimerHandle);
	}
	BlowoutState.Phase = EBlowoutPhase::Over;
	CommitState(TEXT("rear door shut"));
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] The rear door is shut again %.0f s after the burst."),
		BlowoutState.BurstStartServerTime >= 0.0 ? GetServerNow() - BlowoutState.BurstStartServerTime : 0.0);
}

void UInFlightEventComponent::ServerTearWheels()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AEvaAirlockControl> It(World); It; ++It)
	{
		if (It->GetControlRole() == EEvaAirlockControlRole::InnerWheel)
		{
			It->ServerTearFromHands(LOCTEXT("WheelTornOut", "[Ship] The wheel spins out of your hands!"));
		}
	}
}

bool UInFlightEventComponent::ServerStartPopPull(const TCHAR* Why)
{
	if (!HasServerAuthority() || BlowoutState.Phase == EBlowoutPhase::Warning || BlowoutState.Phase == EBlowoutPhase::Burst)
	{
		return false;
	}
	ServerStartBurst(EBlowoutSource::Pop, Why);
	return true;
}

bool UInFlightEventComponent::ServerStartLeverBurst(bool bInnerSealed, const TCHAR* Why)
{
	if (!HasServerAuthority() || BlowoutState.Phase == EBlowoutPhase::Warning || BlowoutState.Phase == EBlowoutPhase::Burst)
	{
		return false;
	}
	ServerStartBurst(bInnerSealed ? EBlowoutSource::Lever : EBlowoutSource::Interlock, Why);
	return BlowoutState.Phase == EBlowoutPhase::Burst;
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: ejections and moods

void UInFlightEventComponent::ServerHandleEjected(APawn* Pawn, EOutsideCause Cause, const TCHAR* Why, bool bFromPull)
{
	UWorld* World = GetWorld();
	if (!World || !HasServerAuthority() || !IsValid(Pawn))
	{
		return;
	}
	UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Pawn);
	if (!Outside)
	{
		UE_LOG(LogPassengers, Warning, TEXT("[Blowout] %s was ejected (%s) but has no UOutsideStateComponent: ignored."), *GetNameSafe(Pawn), Why);
		return;
	}
	const bool bAlreadyCounted = EjectedThisBurst.ContainsByPredicate([Pawn](const TWeakObjectPtr<APawn>& Out) { return Out.Get() == Pawn; });

	// A passenger first lets go of seat, hand and shoulder; the -30 once per ejection
	if (APassengerCharacter* Passenger = Cast<APassengerCharacter>(Pawn))
	{
		if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
		{
			if (Passenger->GetNetState().LedBy)
			{
				Manifest->ReleaseLead(Passenger, true);
			}
		}
		if (!bAlreadyCounted)
		{
			Passenger->OutsideEjected();
		}
		// Stage 9: the lever or the interlock: a stowaway's bounty (once per id), a paying passenger's refund and pending
		// wrongful jettison penalty (Docs/PassengerExtras_Plan.md section 6, "The no-farming rules")
		if (Cause == EOutsideCause::Lever || Cause == EOutsideCause::Interlock)
		{
			if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
			{
				Manifest->ServerNoteJettisoned(Passenger, Cause);
			}
		}
	}
	Outside->ServerNotifyEjected(Cause, Why);

	// A late pull ejection from the burst whose witness round already ran (keyed on the pull's burst serial; without the
	// pull, while the after-burst watch runs)
	const int32 PullSerial = bFromPull ? TTMInFlightEventLocal::InFlightPullSerial(GetOwner()) : -1;
	const bool bLateFromBurst = bFromPull && bBurstWitnessesDone && BlowoutState.Phase != EBlowoutPhase::Burst
		&& (PullSerial >= 0 ? PullSerial == WitnessedPullSerial : BlowoutState.Phase == EBlowoutPhase::After);

	if (!bAlreadyCounted)
	{
		EjectedThisBurst.Add(Pawn);
		if (BlowoutState.Phase == EBlowoutPhase::Burst || bLateFromBurst)
		{
			BlowoutState.EjectedCount = static_cast<uint8>(FMath::Min<int32>(BlowoutState.EjectedCount + 1, 255));
			CommitState(bLateFromBurst ? TEXT("ejected late") : TEXT("ejected"));
			if (bLateFromBurst)
			{
				UE_LOG(LogPassengers, Log, TEXT("[Blowout] %s went out late in the same burst (pull serial %d): counted (%d), no second witness round."),
					*Outside->GetPersonName(), PullSerial, BlowoutState.EjectedCount);
			}
		}
		else if (!World->GetTimerManager().IsTimerActive(WitnessTimerHandle))
		{
			// Outside a burst (a debug eject): the witnesses hear about it once for a quick batch
			World->GetTimerManager().SetTimer(WitnessTimerHandle, this, &UInFlightEventComponent::ServerApplyWitnesses,
				TTMInFlightEventLocal::InFlightWitnessDelaySeconds, false);
		}
		TTMInFlightEventLocal::InFlightTellEveryone(World, FString::Printf(TEXT("[Ship] %s went out of the rear door!"), *Outside->GetPersonName()));
	}
}

void UInFlightEventComponent::ServerApplyWitnesses()
{
	EjectedThisBurst.RemoveAll([](const TWeakObjectPtr<APawn>& Pawn) { return !Pawn.IsValid(); });
	if (EjectedThisBurst.Num() == 0)
	{
		return;
	}
	int32 Witnesses = 0;
	// Stage 9: a lever or interlock cycle that put someone out: -15 (in place of -5) for every passenger aboard and not
	// in the hold, once per cycle, stacking over cycles (Docs/PassengerExtras_Plan.md section 6, rule 5)
	const bool bJettisonRound = IsJettisonSource(BlowoutState.Source)
		&& (BlowoutState.Phase == EBlowoutPhase::Burst || BlowoutState.Phase == EBlowoutPhase::After);
	const AEvaAirlock* HoldAirlock = bJettisonRound ? AEvaAirlock::Get(this) : nullptr;
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		for (const FPassengerManifestEntry& Entry : Manifest->GetManifest().Entries)
		{
			APassengerCharacter* Passenger = Entry.Passenger;
			if (!Passenger || !Manifest->IsPassengerAboard(Passenger)
				|| EjectedThisBurst.ContainsByPredicate([Passenger](const TWeakObjectPtr<APawn>& Out) { return Out.Get() == Passenger; }))
			{
				continue;
			}
			const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Passenger);
			if (Outside && Outside->IsOutside())
			{
				continue;
			}
			if (bJettisonRound)
			{
				if (HoldAirlock && HoldAirlock->ContainsPoint(Passenger->GetActorLocation()))
				{
					continue;
				}
				Passenger->OutsideWitnessedEjection(CachedTuning.MoodWitnessJettison, TEXT("saw someone take the Express Disembarkation"));
			}
			else
			{
				Passenger->OutsideWitnessedEjection(CachedTuning.MoodWitnessEjection, TEXT("saw someone go out of the rear door"));
			}
			++Witnesses;
		}
	}
	UE_LOG(LogPassengers, Log, TEXT("[Blowout] %d witness(es) saw %d go out: witness mood %.0f applied."), Witnesses, EjectedThisBurst.Num(),
		bJettisonRound ? CachedTuning.MoodWitnessJettison : CachedTuning.MoodWitnessEjection);
	EjectedThisBurst.Reset();
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug

FString UInFlightEventComponent::BuildDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	using namespace TTMInFlightEventLocal;

	OutColor = FLinearColor::White;
	const UInFlightEventComponent* Events = Get(WorldContextObject);
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!Events || !World)
	{
		return FString();
	}
	const FBlowoutNetState& State = Events->BlowoutState;

	// Who is outside (adrift: ejected or unclipped), with cause and timer
	TArray<FString> Outside;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const UOutsideStateComponent* Person = IsValid(*It) ? UOutsideStateComponent::Get(*It) : nullptr;
		if (!Person || (!Person->IsAdrift() && !Person->IsTugCalled()))
		{
			continue;
		}
		FString Timer;
		if (Person->IsTugCalled())
		{
			Timer = FString::Printf(TEXT("tug %.0f s"), Person->GetTugSecondsLeft());
		}
		else if (Person->IsBeaconRunning())
		{
			Timer = FString::Printf(TEXT("%s %.0f s"), Person->HasFloatRing() ? TEXT("ring") : TEXT("beacon"), Person->GetBeaconSecondsLeft());
		}
		else
		{
			Timer = Person->GetNetState().bOnHull ? TEXT("on hull") : TEXT("no timer");
		}
		Outside.Add(FString::Printf(TEXT("%s (%s, %s)"), *Person->GetPersonName(), UOutsideStateComponent::GetCauseName(Person->GetCause()), *Timer));
	}

	const bool bServerDue = Events->HasServerAuthority() && Events->bBlowoutDue && State.Phase == EBlowoutPhase::None;
	const bool bShowPhase = State.Phase == EBlowoutPhase::Warning || State.Phase == EBlowoutPhase::Burst || State.Phase == EBlowoutPhase::After;
	if (!bShowPhase && !bServerDue && Outside.Num() == 0)
	{
		return FString();
	}

	FString Line = TEXT("Blowout: ");
	switch (State.Phase)
	{
	case EBlowoutPhase::Warning:
		Line += FString::Printf(TEXT("warning %.1f s"), Events->GetWarningSecondsLeft());
		OutColor = FLinearColor(1.0f, 0.55f, 0.1f);
		break;
	case EBlowoutPhase::Burst:
		Line += FString::Printf(TEXT("BURST %.1f s (%s, %d out)"), Events->GetBurstSecondsLeft(),
			State.Source == EBlowoutSource::Pop ? TEXT("pop") : (State.Source == EBlowoutSource::Lever ? TEXT("lever")
				: (State.Source == EBlowoutSource::Interlock ? TEXT("interlock") : TEXT("event"))), State.EjectedCount);
		OutColor = FLinearColor(1.0f, 0.25f, 0.2f);
		break;
	case EBlowoutPhase::After:
		Line += TEXT("after (rear door open, steady draft)");
		OutColor = FLinearColor(1.0f, 0.55f, 0.1f);
		break;
	default:
		Line += bServerDue ? FString(TEXT("due (server)")) : FString(InFlightPhaseName(State.Phase));
		break;
	}
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(WorldContextObject))
	{
		Line += Airlock->IsInnerSealed() ? TEXT(" | inner door SEALED") : TEXT(" | inner door OPEN");
	}
	if (Outside.Num() > 0)
	{
		Line += TEXT(" | outside: ") + FString::Join(Outside, TEXT(", "));
		if (OutColor.Equals(FLinearColor::White))
		{
			OutColor = FLinearColor(1.0f, 0.55f, 0.1f);
		}
	}
	return Line;
}

void UInFlightEventComponent::RunDebugCommand(APlayerController* By, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
	using namespace TTMInFlightEventLocal;

	UWorld* World = GetWorld();
	if (!World || !HasServerAuthority())
	{
		OutLines.Add(TEXT("server only."));
		return;
	}
	TArray<FString> Words;
	Args.ParseIntoArrayWS(Words);

	if (Command == TEXT("Blowout"))
	{
		if (BlowoutState.Phase == EBlowoutPhase::Warning || BlowoutState.Phase == EBlowoutPhase::Burst)
		{
			OutLines.Add(FString::Printf(TEXT("a blowout is already running (%s)."), InFlightPhaseName(BlowoutState.Phase)));
			return;
		}
		ServerStartWarning(TEXT("EventBlowout (checks skipped)"));
		OutLines.Add(FString::Printf(TEXT("warning now (checks skipped): the burst in %.1f s."), BlowoutState.WarningSeconds));
		return;
	}

	if (Command == TEXT("Roll"))
	{
		const FString Word = Words.Num() > 0 ? Words[0] : FString();
		if (Word.Equals(TEXT("on"), ESearchCase::IgnoreCase))
		{
			RollOverride = 1;
		}
		else if (Word.Equals(TEXT("off"), ESearchCase::IgnoreCase))
		{
			RollOverride = 0;
		}
		else if (Word.Equals(TEXT("roll"), ESearchCase::IgnoreCase))
		{
			RollOverride = -1;
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("EventBlowoutRoll <on|off|roll>: now %s; this run %s."),
				RollOverride < 0 ? TEXT("rolls") : (RollOverride == 1 ? TEXT("forced on") : TEXT("forced off")),
				bBlowoutDue ? TEXT("has a blowout due") : TEXT("has none due")));
			return;
		}
		// This run too, if the blowout has not happened yet (a cargo run never gets one)
		if (RollOverride >= 0 && (BlowoutState.Phase == EBlowoutPhase::None || BlowoutState.Phase == EBlowoutPhase::Skipped)
			&& CurrentRunType != EMissionRunType::Cargo)
		{
			bBlowoutDue = RollOverride == 1;
			if (bBlowoutDue && BlowoutState.Phase == EBlowoutPhase::Skipped)
			{
				BlowoutState.Phase = EBlowoutPhase::None;
				CommitState(TEXT("roll forced"));
			}
		}
		OutLines.Add(FString::Printf(TEXT("blowout roll %s (kept for later missions); this run %s."),
			RollOverride < 0 ? TEXT("back to the template's chance") : (RollOverride == 1 ? TEXT("forced ON") : TEXT("forced OFF")),
			bBlowoutDue ? TEXT("has a blowout due at In-flight Events T+10 s") : TEXT("has none due")));
		return;
	}

	if (Command == TEXT("PaxEject") || Command == TEXT("CrewEject"))
	{
		const bool bPax = Command == TEXT("PaxEject");
		EOutsideCause Cause = EOutsideCause::Event;
		FString Who = Words.Num() > 0 ? Words[0] : FString();
		if (Words.Num() > 1 && !InFlightParseCause(Words.Last(), Cause))
		{
			OutLines.Add(FString::Printf(TEXT("unknown cause \"%s\": Event, Consequence, Lever, Interlock or Self."), *Words.Last()));
			return;
		}
		if (Words.Num() == 1 && !bPax && InFlightParseCause(Words[0], Cause))
		{
			Who.Reset();
		}

		ACharacter* Target = nullptr;
		if (bPax)
		{
			const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
			for (const FPassengerManifestEntry& Entry : Manifest ? Manifest->GetManifest().Entries : TArray<FPassengerManifestEntry>())
			{
				if (Entry.Passenger && (Entry.PassengerId.ToString().Equals(Who, ESearchCase::IgnoreCase) || Entry.DisplayName.Contains(Who)
					|| Entry.ShortName.Equals(Who, ESearchCase::IgnoreCase)))
				{
					Target = Entry.Passenger;
					break;
				}
			}
			if (Who.IsEmpty() || !Target)
			{
				OutLines.Add(FString::Printf(TEXT("PaxEject <Id> [cause]: no passenger \"%s\" on this run."), *Who));
				return;
			}
		}
		else
		{
			if (Who.IsEmpty() || Who.Equals(TEXT("me"), ESearchCase::IgnoreCase))
			{
				Target = By ? Cast<ACharacter>(By->GetPawn()) : nullptr;
			}
			else
			{
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					const APlayerController* PC = It->Get();
					if (PC && PC->PlayerState && PC->PlayerState->GetPlayerName().Contains(Who))
					{
						Target = Cast<ACharacter>(PC->GetPawn());
						break;
					}
				}
			}
			if (!Target)
			{
				OutLines.Add(FString::Printf(TEXT("CrewEject [player|me] [cause]: no player \"%s\" with a pawn."), *Who));
				return;
			}
		}

		// Out past the rear door, floating away aft (physics-netcode's drift takes over once their pull ejects people)
		const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
		if (!Airlock)
		{
			OutLines.Add(TEXT("no AEvaAirlock in this level (the rear door plane)."));
			return;
		}
		const bool bPassenger = Cast<APassengerCharacter>(Target) != nullptr;
		if (APassengerCharacter* Passenger = Cast<APassengerCharacter>(Target))
		{
			Passenger->OutsidePrepareEject();
		}
		FVector Hatch;
		FVector Outward;
		Airlock->GetHatchPlane(Hatch, Outward);
		const FVector Spot = Hatch + Outward * InFlightDebugEjectOutCm;
		const FRotator Facing(0.0f, (-Outward).Rotation().Yaw, 0.0f);
		Target->TeleportTo(Spot, Facing, false, true);
		// Passengers: the outside state starts the people pull's drift from here (ServerNotifyEjected). Crew: the EVA float
		bool bFloat = true;
		if (!bPassenger)
		{
			bFloat = TTMEvaPhysicsBridge::EnterFloat(Target);
			if (UCharacterMovementComponent* Move = Target->GetCharacterMovement())
			{
				const FVector Drift = FRotator(0.0f, FMath::FRandRange(-InFlightDebugEjectSpreadDeg, InFlightDebugEjectSpreadDeg), 0.0f).RotateVector(Outward);
				Move->Velocity = Drift * InFlightDebugEjectDriftCmS;
			}
		}
		ServerHandleEjected(Target, Cause, *FString::Printf(TEXT("%s debug"), *Command));
		const UOutsideStateComponent* TargetOutside = UOutsideStateComponent::Get(Target);
		bFloat &= TargetOutside && TargetOutside->IsOutside();
		OutLines.Add(FString::Printf(TEXT("%s is outside the rear door (cause %s)%s."), *InFlightPersonName(Target),
			UOutsideStateComponent::GetCauseName(Cause), bFloat ? TEXT(", adrift") : TEXT(" but NOT adrift (no people pull or EVA movement?)")));
		return;
	}

	if (Command == TEXT("RingTimer"))
	{
		const float Seconds = Words.Num() > 0 ? FMath::Max(0.0f, FCString::Atof(*Words[0])) : 5.0f;
		int32 Count = 0;
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			UOutsideStateComponent* Outside = IsValid(*It) ? UOutsideStateComponent::Get(*It) : nullptr;
			if (Outside && Outside->ServerSetBeaconSecondsLeft(Seconds))
			{
				OutLines.Add(FString::Printf(TEXT("%s: %s has %.0f s left."), *Outside->GetPersonName(), Outside->HasFloatRing() ? TEXT("ring") : TEXT("beacon"), Seconds));
				++Count;
			}
		}
		OutLines.Insert(Count > 0 ? FString::Printf(TEXT("%d timer(s) set to %.0f s."), Count, Seconds)
			: FString(TEXT("nobody is adrift with a running timer.")), 0);
		return;
	}

	if (Command == TEXT("OutsideStatus"))
	{
		FLinearColor Color;
		const FString Line = BuildDebugLine(this, Color);
		OutLines.Add(Line.IsEmpty() ? FString::Printf(TEXT("Blowout: %s%s | nobody outside."), InFlightPhaseName(BlowoutState.Phase),
			bBlowoutDue ? TEXT(" (due)") : TEXT("")) : Line);
		OutLines.Add(FString::Printf(TEXT("Roll: %s; template run type %s; In-flight Events started %s."),
			RollOverride < 0 ? TEXT("template chance") : (RollOverride == 1 ? TEXT("forced on") : TEXT("forced off")),
			*UMissionDirectorComponent::GetRunTypeDisplayName(CurrentRunType).ToString(),
			InFlightEventsStartServerTime >= 0.0 ? *FString::Printf(TEXT("%.0f s ago"), GetServerNow() - InFlightEventsStartServerTime) : TEXT("not yet")));
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			if (const UOutsideStateComponent* Outside = IsValid(*It) ? UOutsideStateComponent::Get(*It) : nullptr)
			{
				OutLines.Add(Outside->DescribeForDebug());
			}
		}
		if (const UOutsideStateRecords* Records = UOutsideStateRecords::Get(this))
		{
			for (const FOutsideRunRecord& Record : Records->GetRunRecords())
			{
				OutLines.Add(FString::Printf(TEXT("Record: %s"), *Record.Describe()));
			}
		}
		return;
	}

	OutLines.Add(FString::Printf(TEXT("unknown command %s."), *Command));
}

#undef LOCTEXT_NAMESPACE
