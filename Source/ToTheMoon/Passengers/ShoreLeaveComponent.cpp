// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/ShoreLeaveComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerPoints.h"
#include "Passengers/PassengerSeat.h"
#include "Passengers/ShoreLeavePost.h"
#include "Arrival/ArrivalTypes.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Docking/DockingControlComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaTypes.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Preflight/HoldDoor.h"
#include "Preflight/ShipMotionBridge.h"
#include "Refuel/RefuelComponent.h"
#include "Refuel/RefuelTypes.h"
#include "Station/DomeHornSpeaker.h"
#include "ToTheMoonGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "ShoreLeave"

namespace TTMShoreLeaveLocal
{
	/** The rear door counts as shut (a wall for passengers) while it is more than this closed (0 open, 1 shut). */
	constexpr float ShoreRearDoorShutAlpha = 0.35f;

	/** A passenger waits this far in front of a shut door, on their side of it (cm). */
	constexpr float ShoreDoorWaitOffsetCm = 90.0f;

	/** PA lines stay on the HUD this long (s). */
	constexpr float ShorePASeconds = 6.0f;

	FText ShoreSpeakerGibby() { return LOCTEXT("SpeakerGibby", "GIBBY (PA)"); }

	/** Any side: the server's world time (the game state's synced clock; the free time end is on it). */
	double ShoreServerNow(const UObject* WorldContextObject)
	{
		const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		if (!World)
		{
			return 0.0;
		}
		const AGameStateBase* GameState = World->GetGameState();
		return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	}

	FString ShoreClock(float Seconds)
	{
		const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	/** Which side of the walk a point is on: 0 cabin, 1 hold (aft of the inner door, still in the ship), 2 outside. -1:
	 *  no ship volume in the level. */
	int32 ShoreRegionOf(const UObject* WorldContextObject, const AEvaAirlock* Airlock, const FVector& Point)
	{
		bool bKnown = false;
		const bool bInside = TTMShipMotionBridge::IsPointInShip(WorldContextObject, Point, bKnown);
		if (!bKnown)
		{
			return -1;
		}
		if (!bInside)
		{
			return 2;
		}
		const FVector Inner = Airlock->GetInnerDoorCentre();
		return FVector::DotProduct(Point - Inner, Airlock->GetActorForwardVector().GetSafeNormal2D()) > 0.0f ? 1 : 0;
	}

	AHoldDoor* ShoreFindRearDoor(const UObject* WorldContextObject, const AEvaAirlock* Airlock)
	{
		if (Airlock && Airlock->GetOuterDoor())
		{
			return Airlock->GetOuterDoor();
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

	bool ShoreNeedsFetching(EPassengerRoundUp Behaviour)
	{
		return Behaviour == EPassengerRoundUp::Engrossed || Behaviour == EPassengerRoundUp::Stubborn
			|| Behaviour == EPassengerRoundUp::Asleep || Behaviour == EPassengerRoundUp::Lost;
	}
}

const FName UShoreLeaveComponent::HornSpeakerTag(TEXT("ShoreLeaveHornSpeaker"));

UShoreLeaveComponent::UShoreLeaveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UShoreLeaveComponent* UShoreLeaveComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UShoreLeaveComponent>() : nullptr;
}

void UShoreLeaveComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UShoreLeaveComponent, ShoreState);
}

bool UShoreLeaveComponent::HasServerAuthority() const
{
	return GetOwner() && GetOwner()->HasAuthority();
}

void UShoreLeaveComponent::BeginPlay()
{
	Super::BeginPlay();

	// /Game/Audio is in DirectoriesToAlwaysCook
	if (!HornSound)
	{
		HornSound = TTMEva::LoadEvaSfx(TEXT("SFX_ShoreHorn"), TEXT("SFX_TugHonk"));
	}
	if (!PAChime)
	{
		PAChime = TTMEva::LoadEvaSfx(TEXT("SFX_PAChime"));
	}

	// What already happened before this machine joined is old news (Docs/Gotchas.md, one-shot sounds)
	ShownHornCount = ShoreState.HornCount;
	ShownPACount = ShoreState.PACount;

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner()->FindComponentByClass<UMissionDirectorComponent>();
	if (!Director)
	{
		UE_LOG(LogPassengers, Error, TEXT("Shore leave: no mission director on %s; there will be no shore leave."), *GetNameSafe(GetOwner()));
		return;
	}
	Director->OnMissionStarted.AddDynamic(this, &UShoreLeaveComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &UShoreLeaveComponent::HandlePhaseChanged);
	Director->OnTimerExpired.AddDynamic(this, &UShoreLeaveComponent::HandleTimerExpired);
}

void UShoreLeaveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimerHandle);
	}
	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UShoreLeaveComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UShoreLeaveComponent::HandlePhaseChanged);
		Director->OnTimerExpired.RemoveDynamic(this, &UShoreLeaveComponent::HandleTimerExpired);
	}
	Super::EndPlay(EndPlayReason);
}

const FPassengerRunTuning& UShoreLeaveComponent::GetTuning() const
{
	return CachedTuning;
}

void UShoreLeaveComponent::MarkChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShoreLeaveComponent::OnRep_ShoreState()
{
	PlayCues();
}

void UShoreLeaveComponent::PlayCues()
{
	UWorld* World = GetWorld();
	const bool bAudible = World && World->GetNetMode() != NM_DedicatedServer;

	// A counter back at 0 is MissionStart's reset: silent (Docs/Gotchas.md)
	if (ShoreState.HornCount != ShownHornCount)
	{
		ShownHornCount = ShoreState.HornCount;
		if (ShoreState.HornCount != 0 && bAudible && HornSound)
		{
			// The post's bell and the lounge's horn speakers at once; 2D when the level has none
			TArray<FVector> Speakers;
			for (TActorIterator<AShoreLeavePost> It(World); It; ++It)
			{
				FVector Speaker;
				if (It->GetHornSpeakerLocation(Speaker))
				{
					Speakers.Add(Speaker);
				}
			}
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->ActorHasTag(HornSpeakerTag))
				{
					// The horn prop's `HornSpeaker` socket or the lounge archway's `HornSpeaker_Out`, on any of the
					// actor's meshes; else the actor itself
					FVector Speaker = It->GetActorLocation();
					TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
					for (const UStaticMeshComponent* Mesh : Meshes)
					{
						const FName Socket = Mesh->DoesSocketExist(TEXT("HornSpeaker")) ? FName(TEXT("HornSpeaker"))
							: Mesh->DoesSocketExist(TEXT("HornSpeaker_Out")) ? FName(TEXT("HornSpeaker_Out")) : NAME_None;
						if (!Socket.IsNone())
						{
							Speaker = Mesh->GetSocketLocation(Socket);
							break;
						}
					}
					Speakers.Add(Speaker);
				}
			}
			if (Speakers.Num() == 0)
			{
				UGameplayStatics::PlaySound2D(this, HornSound);
			}
			for (const FVector& Speaker : Speakers)
			{
				UGameplayStatics::PlaySoundAtLocation(this, HornSound, Speaker);
			}
		}
	}

	if (ShoreState.PACount != ShownPACount)
	{
		ShownPACount = ShoreState.PACount;
		UShipPASubsystem* PA = ShoreState.PACount != 0 ? UShipPASubsystem::Get(this) : nullptr;
		if (PA)
		{
			FText Line;
			switch (ShoreState.LastPA)
			{
			case EShoreLeavePA::Welcome:
				Line = LOCTEXT("PAWelcome", "Welcome to Gibby's Orbital Depot. You have ninety minutes of shore leave.");
				break;
			case EShoreLeavePA::Recall:
				Line = LOCTEXT("PARecall", "All Gopher Spacelines passengers, please return to your shuttle. Now. Please.");
				break;
			case EShoreLeavePA::AllAboard:
				Line = LOCTEXT("PAAllAboard", "All aboard!");
				break;
			case EShoreLeavePA::FreightSigned:
				Line = LOCTEXT("PAFreightSigned", "Freight signed, folks aboard. Refuel and go!");
				break;
			default:
				break;
			}
			if (!Line.IsEmpty())
			{
				// The recall line comes with the horn, not the chime. In the dome its horn speaker plays the chime at the
				// speaker (ADomeHornSpeaker): no 2D one on top of it there (dome T3 review: two chimes)
				const bool bChime = ShoreState.LastPA != EShoreLeavePA::Recall && !ADomeHornSpeaker::CoversLocalListener(this);
				PA->Announce(TTMShoreLeaveLocal::ShoreSpeakerGibby(), Line, bChime ? PAChime.Get() : nullptr, TTMShoreLeaveLocal::ShorePASeconds);
			}
		}
	}
}

void UShoreLeaveComponent::PlayPA(EShoreLeavePA Line)
{
	ShoreState.LastPA = Line;
	ShoreState.PACount = static_cast<uint8>(ShoreState.PACount == 255 ? 1 : ShoreState.PACount + 1);
	MarkChanged();
	// The host never gets OnRep
	PlayCues();
}

float UShoreLeaveComponent::GetFreeTimeLeftSeconds() const
{
	if (!IsFreeTimeRunning())
	{
		return 0.0f;
	}
	const double Now = TTMShoreLeaveLocal::ShoreServerNow(this);
	return static_cast<float>(FMath::Max(0.0, ShoreState.FreeTimeEndServerTime - Now));
}

float UShoreLeaveComponent::GetShoreClockSecondsLeft() const
{
	if (!ShoreState.bOwnClock)
	{
		return 0.0f;
	}
	if (ShoreState.bClockStopped)
	{
		return ShoreState.ClockStoppedSecondsLeft;
	}
	return static_cast<float>(ShoreState.ClockEndServerTime - TTMShoreLeaveLocal::ShoreServerNow(this));
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission flow

void UShoreLeaveComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ResetShoreLeave(TEXT("MissionStart"));
}

void UShoreLeaveComponent::ResetShoreLeave(const TCHAR* Why)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimerHandle);
		World->GetTimerManager().ClearTimer(ShoreClockHandle);
	}
	const bool bWasActive = ShoreState.bActive;
	ShoreState = FShoreLeaveNetState();
	ShoreClockLateFee = 0;
	bTurnaroundFinishQueued = false;
	ShownHornCount = 0;
	ShownPACount = 0;
	NextSendTime = 0.0;
	LastTickTime = -1.0;
	bEnded = false;
	bInShoreLeavePhase = false;
	ForcedRolls.Reset();
	MarkChanged();
	if (bWasActive)
	{
		UE_LOG(LogPassengers, Log, TEXT("Shore leave reset (%s)."), Why);
	}
}

void UShoreLeaveComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	if (!HasServerAuthority())
	{
		return;
	}

	// Own flag, never OldPhase (Docs/Gotchas.md): departing from Shore Leave (or the Turnaround, stage 14b, where shore
	// leave runs inside Cargo Unload) is the only route that leaves anyone ashore
	const UMissionDirectorComponent* PhaseDirector = UMissionDirectorComponent::Get(this);
	const bool bWasShoreLeavePhase = bInShoreLeavePhase;
	bInShoreLeavePhase = PhaseDirector && PhaseDirector->IsShoreLeaveWindow();

	if (bInShoreLeavePhase && !ShoreState.bActive && !ShoreState.bSkipped && !bEnded)
	{
		// F7: a refused berth jumps to Payout and never gets here; a debug jump onto a refused berth is refused too
		if (UDockingControlComponent::IsBerthRefused(this))
		{
			UE_LOG(LogPassengers, Log, TEXT("Shore leave: the berth was refused, no shore leave."));
			return;
		}
		StartShoreLeave();
		return;
	}

	// Stage 14b: the shore clock belongs to the Turnaround, as the phase timer belongs to Shore Leave; leaving it by any
	// route (a debug advance included) stops it with no fee
	if (bWasShoreLeavePhase && !bInShoreLeavePhase)
	{
		StopShoreClock(TEXT("left the Turnaround"));
	}

	// Departure: the tug fetches anyone still ashore, but only when the ship departs from Shore Leave itself. After
	// "All aboard!" (Refuel) a passenger who ends up outside (knocked off the ramp) is nobody's tug job.
	if (ShoreState.bActive && (NewPhase == EMissionPhase::Payout || NewPhase == EMissionPhase::Complete))
	{
		if (bWasShoreLeavePhase)
		{
			FetchAshoreByTug();
		}
		else
		{
			UE_LOG(LogPassengers, Log, TEXT("Shore leave: departed from a later phase; no tug fetch."));
		}
		StopShoreClock(TEXT("departure"));
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(TickTimerHandle);
			World->GetTimerManager().ClearTimer(ShoreClockHandle);
		}
		ShoreState.bActive = false;
		bEnded = true;
		MarkChanged();
		UE_LOG(LogPassengers, Log, TEXT("Shore leave over (%s)."), *UMissionDirectorComponent::GetPhaseDisplayName(NewPhase).ToString());
	}
}

void UShoreLeaveComponent::StartShoreLeave()
{
	UWorld* World = GetWorld();
	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);
	const UMissionDirectorComponent* StartDirector = UMissionDirectorComponent::Get(this);
	if (World && ShorePassengers.Num() == 0 && StartDirector && StartDirector->IsTurnaround())
	{
		// Stage 14b: the shore half of the Turnaround is done from the start; the signature alone moves the run on
		ShoreState.bSkipped = true;
		MarkChanged();
		UE_LOG(LogPassengers, Log, TEXT("Shore leave (Turnaround): nobody to send ashore; the freight signature moves the run on."));
		TryFinishTurnaround(false);
		return;
	}
	if (!World || ShorePassengers.Num() == 0)
	{
		// Nobody to send ashore: on to Refuel (next tick, not inside the director's phase broadcast)
		UE_LOG(LogPassengers, Log, TEXT("Shore leave: nobody to send ashore (no passengers, or all left behind or removed); moving on."));
		if (World)
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
				if (Director && Director->GetCurrentPhase() == EMissionPhase::ShoreLeave)
				{
					Director->AdvancePhase();
				}
			}));
		}
		return;
	}

	// The run's tuning (the template on the game mode; clients never need it)
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const AToTheMoonGameMode* GameMode = World->GetAuthGameMode<AToTheMoonGameMode>();
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults((GameMode && Director) ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr);
	CachedTuning = Template ? Template->PassengerTuning : FPassengerRunTuning();

	ShoreState.bActive = true;
	ShoreState.FreeTimeSeconds = GetTuning().FreeTimeSeconds;
	NextSendTime = 0.0;
	LastTickTime = -1.0;

	// Stage 14b (rule 1 and 4): in the Turnaround shore leave owns its soft clock, started with the dock clock; the solo
	// multiplier is read once, here, as the director reads it for the dock clock
	if (Director && Director->IsTurnaround() && Template)
	{
		const float Scale = Director->GetSoloTimerScaleNow();
		ShoreState.bOwnClock = true;
		ShoreState.ClockSeconds = FMath::Max(1.0f, Template->ShoreClockSeconds * Scale);
		ShoreState.ClockEndServerTime = TTMShoreLeaveLocal::ShoreServerNow(this) + ShoreState.ClockSeconds;
		ShoreClockLateFee = FMath::Max(0, Template->ShoreClockLateFee);
		World->GetTimerManager().SetTimer(ShoreClockHandle, this, &UShoreLeaveComponent::HandleShoreClockExpired, ShoreState.ClockSeconds, false);
		UE_LOG(LogPassengers, Log, TEXT("Turnaround: the shore clock runs %.0f s%s (fee %d when it runs out)."), ShoreState.ClockSeconds,
			FMath::IsNearlyEqual(Scale, 1.0f) ? TEXT("") : *FString::Printf(TEXT(", solo x%.2f"), Scale), ShoreClockLateFee);
	}

	ShoreState.PassengerCount = static_cast<uint8>(FMath::Min(ShorePassengers.Num(), 255));

	int32 AttractionCount = 0;
	TArray<APassengerAttractionPoint*> Points;
	APassengerAttractionPoint::GetPoints(this, EPassengerAttractionType::None, Points);
	AttractionCount = Points.Num();
	if (AttractionCount == 0)
	{
		UE_LOG(LogPassengers, Warning, TEXT("Shore leave: the level has no APassengerAttractionPoint; passengers stand about on the berth."));
	}

	PlayPA(EShoreLeavePA::Welcome);
	World->GetTimerManager().SetTimer(TickTimerHandle, this, &UShoreLeaveComponent::ServerTick, FMath::Max(0.05f, TickIntervalSeconds), true);
	UE_LOG(LogPassengers, Log, TEXT("Shore leave starts: %d passenger(s), %d attraction point(s), free time %.0f s once the first one is on the berth."),
		ShorePassengers.Num(), AttractionCount, GetTuning().FreeTimeSeconds);
	ServerTick();
}

void UShoreLeaveComponent::GetShorePassengers(TArray<APassengerCharacter*>& OutPassengers) const
{
	OutPassengers.Reset();
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (!Manifest)
	{
		return;
	}
	for (const FPassengerManifestEntry& Entry : Manifest->GetManifest().Entries)
	{
		APassengerCharacter* Passenger = Entry.Passenger;
		if (IsValid(Passenger) && !Entry.bLeftBehind && !Entry.bFetchedByTug && !Passenger->GetNetState().bRemoved)
		{
			OutPassengers.Add(Passenger);
		}
	}
}

void UShoreLeaveComponent::ServerTick()
{
	UWorld* World = GetWorld();
	if (!World || !ShoreState.bActive)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const float DeltaSeconds = LastTickTime < 0.0 ? 0.0f : static_cast<float>(Now - LastTickTime);
	LastTickTime = Now;

	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);

	// Who is aboard (capsule centre in the ship, the hold counts)
	int32 Aboard = 0;
	bool bAnyOutside = false;
	for (const APassengerCharacter* Passenger : ShorePassengers)
	{
		bool bKnown = false;
		const bool bInside = TTMShipMotionBridge::IsPointInShip(this, Passenger->GetActorLocation(), bKnown) && bKnown;
		Aboard += bInside ? 1 : 0;
		bAnyOutside |= !bInside;
	}
	const uint8 NewCount = static_cast<uint8>(FMath::Min(ShorePassengers.Num(), 255));
	const uint8 NewAboard = static_cast<uint8>(FMath::Min(Aboard, 255));
	if (NewCount != ShoreState.PassengerCount || NewAboard != ShoreState.AboardCount)
	{
		ShoreState.PassengerCount = NewCount;
		ShoreState.AboardCount = NewAboard;
		MarkChanged();
	}

	// Free time starts when the first passenger steps onto the berth
	if (!ShoreState.bFreeTimeStarted && bAnyOutside)
	{
		StartFreeTime(TEXT("first passenger on the berth"));
	}

	// Before the horn: unbelted passengers set off for the lounge, one at a time
	if (!ShoreState.bHornSounded)
	{
		SendOutNext(Now);
	}

	// Each passenger's own shore tick: attraction mood, waiting at doors, snoring, the hat
	const bool bFreeTime = IsFreeTimeRunning();
	for (APassengerCharacter* Passenger : ShorePassengers)
	{
		Passenger->TickShoreLeave(Now, DeltaSeconds, bFreeTime);
	}

	// The horn sounds by itself when free time ends
	if (bFreeTime)
	{
		if (TTMShoreLeaveLocal::ShoreServerNow(this) >= ShoreState.FreeTimeEndServerTime)
		{
			FString Message;
			SoundHorn(nullptr, TEXT("free time over"), Message);
		}
	}

	CheckAllAboard();
}

void UShoreLeaveComponent::StartFreeTime(const TCHAR* Why)
{
	ShoreState.bFreeTimeStarted = true;
	ShoreState.FreeTimeEndServerTime = TTMShoreLeaveLocal::ShoreServerNow(this) + GetTuning().FreeTimeSeconds;
	MarkChanged();
	UE_LOG(LogPassengers, Log, TEXT("Shore leave: free time starts (%s), %.0f s."), Why, GetTuning().FreeTimeSeconds);
}

void UShoreLeaveComponent::SendOutNext(double Now)
{
	if (Now < NextSendTime)
	{
		return;
	}
	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);
	for (APassengerCharacter* Passenger : ShorePassengers)
	{
		if (!Passenger->CanStartShoreOuting())
		{
			continue;
		}
		// Stage 14c (Should): in the Turnaround a passenger travelling with a crate waits by the DELIVERIES pad until it
		// is signed for, then goes on to the lounge by himself
		if (Passenger->IsWaitingForFreightSignature())
		{
			Passenger->ShoreWaitForFreight();
			NextSendTime = Now + GetTuning().ShoreSendIntervalSeconds;
			return;
		}
		APassengerAttractionPoint* Point = PickAttraction(Passenger, nullptr);
		Passenger->ShoreGoTo(Point, TEXT("Finally!"));
		NextSendTime = Now + GetTuning().ShoreSendIntervalSeconds;
		UE_LOG(LogPassengers, Log, TEXT("Shore leave: %s sets off for %s."), *Passenger->GetNetState().DisplayName,
			Point ? *FString::Printf(TEXT("the %s (%s)"), *APassengerAttractionPoint::GetTypeName(Point->Type), *Point->GetName()) : TEXT("the berth (no attraction points)"));
		return;
	}
}

int32 UShoreLeaveComponent::CountUsing(const APassengerAttractionPoint* Point, const APassengerCharacter* Except) const
{
	if (!Point)
	{
		return 0;
	}
	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);
	int32 Count = 0;
	for (const APassengerCharacter* Passenger : ShorePassengers)
	{
		Count += (Passenger != Except && Passenger->GetAttractionPoint() == Point) ? 1 : 0;
	}
	return Count;
}

APassengerAttractionPoint* UShoreLeaveComponent::PickAttraction(const APassengerCharacter* For, const APassengerAttractionPoint* Exclude) const
{
	const FPassengerRunTuning& Tuning = GetTuning();
	struct FShorePickType
	{
		EPassengerAttractionType Type;
		float Weight;
	};
	const FShorePickType Types[] = {
		{ EPassengerAttractionType::Telescope, Tuning.AttractionWeightTelescope },
		{ EPassengerAttractionType::Vending, Tuning.AttractionWeightVending },
		{ EPassengerAttractionType::PhotoBooth, Tuning.AttractionWeightPhotoBooth },
		{ EPassengerAttractionType::Bench, Tuning.AttractionWeightBench },
	};

	// Two passes: points with room first; then any (a crowd at the telescopes beats nobody going ashore)
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		TArray<APassengerAttractionPoint*> PerType[UE_ARRAY_COUNT(Types)];
		float Total = 0.0f;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Types); ++Index)
		{
			TArray<APassengerAttractionPoint*> Points;
			APassengerAttractionPoint::GetPoints(this, Types[Index].Type, Points);
			for (APassengerAttractionPoint* Point : Points)
			{
				if (Point != Exclude && (Pass == 1 || CountUsing(Point, For) < Point->Capacity))
				{
					PerType[Index].Add(Point);
				}
			}
			Total += PerType[Index].Num() > 0 ? FMath::Max(0.0f, Types[Index].Weight) : 0.0f;
		}
		if (Total <= 0.0f)
		{
			continue;
		}
		float Roll = FMath::FRand() * Total;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Types); ++Index)
		{
			if (PerType[Index].Num() == 0 || Types[Index].Weight <= 0.0f)
			{
				continue;
			}
			Roll -= Types[Index].Weight;
			if (Roll <= 0.0f || Index == UE_ARRAY_COUNT(Types) - 1)
			{
				return PerType[Index][FMath::RandRange(0, PerType[Index].Num() - 1)];
			}
		}
		// Rounding at the end: the last type with points
		for (int32 Index = UE_ARRAY_COUNT(Types) - 1; Index >= 0; --Index)
		{
			if (PerType[Index].Num() > 0)
			{
				return PerType[Index][FMath::RandRange(0, PerType[Index].Num() - 1)];
			}
		}
	}
	return nullptr;
}

APassengerAttractionPoint* UShoreLeaveComponent::FindNearestPoint(const TArray<EPassengerAttractionType>& Types, const FVector& Location, const APassengerCharacter* For) const
{
	APassengerAttractionPoint* BestFree = nullptr;
	APassengerAttractionPoint* BestAny = nullptr;
	float BestFreeDist = TNumericLimits<float>::Max();
	float BestAnyDist = TNumericLimits<float>::Max();
	for (const EPassengerAttractionType Type : Types)
	{
		TArray<APassengerAttractionPoint*> Points;
		APassengerAttractionPoint::GetPoints(this, Type, Points);
		for (APassengerAttractionPoint* Point : Points)
		{
			const float Dist = FVector::DistSquared(Point->GetActorLocation(), Location);
			if (Dist < BestAnyDist)
			{
				BestAnyDist = Dist;
				BestAny = Point;
			}
			if (Dist < BestFreeDist && CountUsing(Point, For) < Point->Capacity)
			{
				BestFreeDist = Dist;
				BestFree = Point;
			}
		}
	}
	return BestFree ? BestFree : BestAny;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the horn and the round-up

bool UShoreLeaveComponent::SoundHorn(APlayerController* By, const TCHAR* Why, FString& OutMessage)
{
	if (!HasServerAuthority())
	{
		OutMessage = TEXT("[Depot] Server only.");
		return false;
	}
	if (!ShoreState.bActive)
	{
		OutMessage = TEXT("[Depot] The recall horn only sounds during shore leave.");
		return false;
	}
	if (ShoreState.bHornSounded)
	{
		OutMessage = TEXT("[Depot] The recall horn has already sounded.");
		return false;
	}

	ShoreState.bHornSounded = true;
	ShoreState.bEarlyRecall = !ShoreState.bFreeTimeStarted || GetFreeTimeLeftSeconds() > 0.5f;
	ShoreState.HornCount = static_cast<uint8>(ShoreState.HornCount == 255 ? 1 : ShoreState.HornCount + 1);
	const FString Who = By && By->PlayerState ? By->PlayerState->GetPlayerName() : FString(TEXT("nobody"));
	UE_LOG(LogPassengers, Log, TEXT("Shore leave: RECALL HORN (%s, by %s)%s."), Why, *Who, ShoreState.bEarlyRecall ? TEXT(", early") : TEXT(""));
	PlayPA(EShoreLeavePA::Recall);

	// Stage 14d: anyone still belted in their seat never got off (the horn-at-once shortcut costs mood, once a run: the
	// horn sounds once per shore leave)
	const float DeniedDelta = GetTuning().MoodDeniedShoreLeave;
	if (DeniedDelta != 0.0f)
	{
		TArray<APassengerCharacter*> SeatedPassengers;
		GetShorePassengers(SeatedPassengers);
		for (APassengerCharacter* Passenger : SeatedPassengers)
		{
			if (Passenger->IsBelted())
			{
				Passenger->AddMood(DeniedDelta, TEXT("denied shore leave (belted in at the horn)"));
				Passenger->Say(TEXT("But I wanted to see the sights!"), EPassengerSpeechTone::Grumble);
			}
		}
	}

	RollRoundUps();
	OutMessage = FString::Printf(TEXT("[Depot] Recall horn sounded%s."), ShoreState.bEarlyRecall ? TEXT(" early") : TEXT(""));
	return true;
}

EPassengerRoundUp UShoreLeaveComponent::RollOne(bool bAllowAsleep, bool bFetchOnly) const
{
	const FPassengerRunTuning& Tuning = GetTuning();
	struct FShoreRollRow
	{
		EPassengerRoundUp Behaviour;
		float Weight;
	};
	const FShoreRollRow Rows[] = {
		{ EPassengerRoundUp::ComesBack, bFetchOnly ? 0.0f : Tuning.RoundUpChanceComesBack },
		{ EPassengerRoundUp::Engrossed, Tuning.RoundUpChanceEngrossed },
		{ EPassengerRoundUp::Stubborn, Tuning.RoundUpChanceStubborn },
		{ EPassengerRoundUp::Asleep, bAllowAsleep ? Tuning.RoundUpChanceAsleep : 0.0f },
		{ EPassengerRoundUp::Lost, Tuning.RoundUpChanceLost },
	};
	float Total = 0.0f;
	for (const FShoreRollRow& Row : Rows)
	{
		Total += FMath::Max(0.0f, Row.Weight);
	}
	if (Total <= 0.0f)
	{
		return bFetchOnly ? EPassengerRoundUp::Stubborn : EPassengerRoundUp::ComesBack;
	}
	float Roll = FMath::FRand() * Total;
	for (const FShoreRollRow& Row : Rows)
	{
		if (Row.Weight <= 0.0f)
		{
			continue;
		}
		Roll -= Row.Weight;
		if (Roll <= 0.0f)
		{
			return Row.Behaviour;
		}
	}
	return bFetchOnly ? EPassengerRoundUp::Stubborn : EPassengerRoundUp::ComesBack;
}

void UShoreLeaveComponent::RollRoundUps()
{
	using namespace TTMShoreLeaveLocal;

	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);

	// Who rolls: everyone outside the ship. Anyone still inside (on the way out) turns round and comes back.
	TArray<APassengerCharacter*> Rollers;
	TArray<EPassengerRoundUp> Rolls;
	TArray<bool> Forced;
	for (APassengerCharacter* Passenger : ShorePassengers)
	{
		bool bKnown = false;
		const bool bInside = TTMShipMotionBridge::IsPointInShip(this, Passenger->GetActorLocation(), bKnown) && bKnown;
		if (bInside)
		{
			Passenger->ShoreRecalledInside();
			continue;
		}
		Rollers.Add(Passenger);
		const EPassengerRoundUp* ForcedRoll = ForcedRolls.Find(Passenger->GetPassengerId());
		Forced.Add(ForcedRoll != nullptr);
		Rolls.Add(ForcedRoll ? *ForcedRoll : RollOne(true, false));
	}
	ForcedRolls.Reset();

	// The guarantee (4-passenger runs): at most one asleep, at least one who needs fetching. Forced rolls are kept.
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	const int32 RosterCount = Manifest ? Manifest->GetManifest().Entries.Num() : 0;
	if (RosterCount >= GetTuning().RoundUpGuaranteeMinPassengers && Rollers.Num() > 0)
	{
		bool bAsleepSeen = false;
		for (int32 Index = 0; Index < Rolls.Num(); ++Index)
		{
			if (Rolls[Index] == EPassengerRoundUp::Asleep && Forced[Index])
			{
				bAsleepSeen = true;
			}
		}
		for (int32 Index = 0; Index < Rolls.Num(); ++Index)
		{
			if (Rolls[Index] != EPassengerRoundUp::Asleep || Forced[Index])
			{
				continue;
			}
			if (bAsleepSeen)
			{
				Rolls[Index] = RollOne(false, false);
			}
			bAsleepSeen = true;
		}

		bool bAnyFetch = false;
		for (const EPassengerRoundUp Roll : Rolls)
		{
			bAnyFetch |= ShoreNeedsFetching(Roll);
		}
		if (!bAnyFetch)
		{
			TArray<int32> Free;
			for (int32 Index = 0; Index < Rolls.Num(); ++Index)
			{
				if (!Forced[Index])
				{
					Free.Add(Index);
				}
			}
			if (Free.Num() > 0)
			{
				const int32 Pick = Free[FMath::RandRange(0, Free.Num() - 1)];
				Rolls[Pick] = RollOne(!bAsleepSeen, true);
				UE_LOG(LogPassengers, Log, TEXT("Shore leave: nobody needed fetching; %s is %s (the 4-passenger guarantee)."),
					*Rollers[Pick]->GetNetState().DisplayName, *GetRoundUpName(Rolls[Pick]));
			}
		}
	}

	TArray<FString> Labels;
	for (int32 Index = 0; Index < Rollers.Num(); ++Index)
	{
		ApplyRoundUp(Rollers[Index], Rolls[Index]);
		Labels.Add(FString::Printf(TEXT("%s %s%s"), *Rollers[Index]->GetNetState().ShortName, *GetRoundUpName(Rollers[Index]->GetNetState().RoundUpBehaviour),
			Forced[Index] ? TEXT(" (forced)") : TEXT("")));
	}
	UE_LOG(LogPassengers, Log, TEXT("Shore leave round-up: %s."), Labels.Num() > 0 ? *FString::Join(Labels, TEXT(", ")) : TEXT("nobody ashore"));
}

void UShoreLeaveComponent::ApplyRoundUp(APassengerCharacter* Passenger, EPassengerRoundUp Behaviour)
{
	if (!Passenger)
	{
		return;
	}
	APassengerAttractionPoint* Current = Passenger->GetAttractionPoint();
	APassengerAttractionPoint* Target = Current;
	const FVector Location = Passenger->GetActorLocation();

	switch (Behaviour)
	{
	case EPassengerRoundUp::Engrossed:
		// Glued to a telescope or the photo booth: the nearest one if they are not at one
		if (!Current || (Current->Type != EPassengerAttractionType::Telescope && Current->Type != EPassengerAttractionType::PhotoBooth))
		{
			Target = FindNearestPoint({ EPassengerAttractionType::Telescope, EPassengerAttractionType::PhotoBooth }, Location, Passenger);
			if (!Target)
			{
				UE_LOG(LogPassengers, Warning, TEXT("Shore leave: no telescope or photo booth point; %s is Stubborn instead of Engrossed."), *Passenger->GetNetState().DisplayName);
				Behaviour = EPassengerRoundUp::Stubborn;
				Target = Current;
			}
		}
		break;

	case EPassengerRoundUp::Asleep:
		// Asleep on a bench: the nearest one (none: where they stand)
		if (!Current || Current->Type != EPassengerAttractionType::Bench)
		{
			Target = FindNearestPoint({ EPassengerAttractionType::Bench }, Location, Passenger);
		}
		break;

	case EPassengerRoundUp::Lost:
		Target = FindNearestPoint({ EPassengerAttractionType::StaffOnly }, Location, Passenger);
		if (!Target)
		{
			UE_LOG(LogPassengers, Warning, TEXT("Shore leave: no STAFF ONLY point; %s is Stubborn instead of Lost."), *Passenger->GetNetState().DisplayName);
			Behaviour = EPassengerRoundUp::Stubborn;
			Target = Current;
		}
		break;

	default:
		break;
	}

	Passenger->ShoreApplyRoundUp(Behaviour, Target);
}

void UShoreLeaveComponent::CheckAllAboard()
{
	if (!ShoreState.bHornSounded || ShoreState.bAllAboard || ShoreState.PassengerCount == 0 || ShoreState.AboardCount < ShoreState.PassengerCount)
	{
		return;
	}

	// Nobody on the way back out (the hat): they are aboard by the volume but leaving again
	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);
	for (const APassengerCharacter* Passenger : ShorePassengers)
	{
		if (Passenger->GetNetState().ShoreState == EPassengerShoreState::WalkingOut || Passenger->HasShoreErrandPending())
		{
			return;
		}
	}

	ShoreState.bAllAboard = true;
	MarkChanged();
	PlayPA(EShoreLeavePA::AllAboard);
	UE_LOG(LogPassengers, Log, TEXT("Shore leave: all aboard (%d/%d)."), ShoreState.AboardCount, ShoreState.PassengerCount);
	StopShoreClock(TEXT("all aboard"));

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (Director && Director->GetCurrentPhase() == EMissionPhase::ShoreLeave)
	{
		Director->AdvancePhase();
	}
	else if (Director && Director->IsTurnaround())
	{
		// Stage 14b: the shore half is done; the run moves on once the freight is signed too
		TryFinishTurnaround(false);
	}
}

void UShoreLeaveComponent::TryFinishTurnaround(bool bBySignature)
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	UWorld* World = GetWorld();
	if (!HasServerAuthority() || !World || !Director || !Director->IsTurnaround())
	{
		return;
	}

	const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	const bool bSigned = Delivery && Delivery->GetReceipt().bFrozen;
	const bool bShoreDone = IsShoreHalfDone();
	if (!bSigned || !bShoreDone)
	{
		UE_LOG(LogPassengers, Log, TEXT("Turnaround: %s; waiting for %s."), bSigned ? TEXT("freight signed") : TEXT("shore leave done"),
			bSigned ? TEXT("shore leave (all aboard after the horn)") : TEXT("the freight signature"));
		return;
	}
	if (bTurnaroundFinishQueued)
	{
		return;
	}
	bTurnaroundFinishQueued = true;

	// Rule 5: the signature came second, so Gibby says so instead of a second "All aboard!"
	if (bBySignature)
	{
		PlayPA(EShoreLeavePA::FreightSigned);
	}
	const double Elapsed = TTMShoreLeaveLocal::ShoreServerNow(this) - Director->GetPhaseState().PhaseStartServerTime;
	UE_LOG(LogPassengers, Log, TEXT("Turnaround done after %.0f s (freight signed and everyone aboard; %s came last): on to Refuel."),
		Elapsed, bBySignature ? TEXT("the signature") : TEXT("the round-up"));

	// Next tick: never inside a sign or phase broadcast; a stale call never moves a later phase on
	const int32 Serial = Director->GetPhaseState().PhaseSerial;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Serial]()
	{
		bTurnaroundFinishQueued = false;
		UMissionDirectorComponent* QueuedDirector = UMissionDirectorComponent::Get(this);
		if (QueuedDirector && QueuedDirector->GetPhaseState().PhaseSerial == Serial && QueuedDirector->IsTurnaround())
		{
			QueuedDirector->AdvancePhase();
		}
	}));
}

void UShoreLeaveComponent::HandleShoreClockExpired()
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!HasServerAuthority() || !ShoreState.bActive || !ShoreState.bOwnClock || ShoreState.bClockExpired || ShoreState.bClockStopped)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShoreClockHandle);
	}
	ShoreState.bClockExpired = true;
	MarkChanged();

	// Rule 4: one fee, once a mission (the ledger is the record, as for the director's late fees)
	const FText Reason = LOCTEXT("FeeShoreRanOver", "Shore leave ran over");
	const bool bAlreadyFined = Director && Director->GetFeeLedger().ContainsByPredicate([&Reason](const FMissionFeeEntry& Fee)
	{
		return Fee.Category == EMissionFeeCategory::LateFees && Fee.Reason.EqualTo(Reason);
	});
	if (Director && ShoreClockLateFee > 0 && !bAlreadyFined)
	{
		Director->RecordFee(EMissionPhase::ShoreLeave, Reason, ShoreClockLateFee, EMissionFeeCategory::LateFees);
	}
	UE_LOG(LogPassengers, Log, TEXT("Turnaround: the shore clock ran out (fee %d%s)."), ShoreClockLateFee, bAlreadyFined ? TEXT(", already charged") : TEXT(""));
	ApplyLateBack(TEXT("shore clock"));
}

void UShoreLeaveComponent::StopShoreClock(const TCHAR* Why)
{
	if (!ShoreState.bOwnClock || ShoreState.bClockStopped)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShoreClockHandle);
	}
	ShoreState.ClockStoppedSecondsLeft = GetShoreClockSecondsLeft();
	ShoreState.bClockStopped = true;
	MarkChanged();
	const float Left = ShoreState.ClockStoppedSecondsLeft;
	UE_LOG(LogPassengers, Log, TEXT("Turnaround: the shore clock stopped (%s) %s."), Why,
		Left >= 0.0f ? *FString::Printf(TEXT("with %.0f s left"), Left) : *FString::Printf(TEXT("after running over by %.0f s"), -Left));
}

void UShoreLeaveComponent::HandleTimerExpired(EMissionPhase Phase)
{
	if (!HasServerAuthority() || Phase != EMissionPhase::ShoreLeave || !ShoreState.bActive)
	{
		return;
	}

	// The director charges the one-off late fee; everyone still ashore takes the Late back hit
	ApplyLateBack(TEXT("Shore Leave timer"));
}

void UShoreLeaveComponent::ApplyLateBack(const TCHAR* Why)
{
	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);
	TArray<FString> Names;
	for (APassengerCharacter* Passenger : ShorePassengers)
	{
		bool bKnown = false;
		if (!(TTMShipMotionBridge::IsPointInShip(this, Passenger->GetActorLocation(), bKnown) && bKnown))
		{
			Passenger->AddMood(GetTuning().MoodLateBack, TEXT("late back from shore leave"));
			Names.Add(Passenger->GetNetState().ShortName);
		}
	}
	UE_LOG(LogPassengers, Log, TEXT("%s ran out: late back %s."), Why, Names.Num() > 0 ? *FString::Join(Names, TEXT(", ")) : TEXT("nobody"));
}

void UShoreLeaveComponent::FetchAshoreByTug()
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (!Director || !Manifest)
	{
		return;
	}

	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);
	for (APassengerCharacter* Passenger : ShorePassengers)
	{
		bool bKnown = false;
		if (TTMShipMotionBridge::IsPointInShip(this, Passenger->GetActorLocation(), bKnown) && bKnown)
		{
			continue;
		}
		const FString Name = Passenger->GetNetState().DisplayName;
		Director->RecordFee(EMissionPhase::ShoreLeave,
			FText::Format(LOCTEXT("FeeTugFetch", "Gopher Recovery Tug: fetched {0} from the lounge"), FText::FromString(Name)),
			GetTuning().TugFetchFee, EMissionFeeCategory::AirlockRecovery);
		Manifest->FetchByTug(Passenger);
		UE_LOG(LogPassengers, Log, TEXT("Shore leave: %s left at the depot; the Gopher Recovery Tug fetches them (fee %d, fare refunded, Furious)."),
			*Name, GetTuning().TugFetchFee);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: doors, HUD

bool UShoreLeaveComponent::GetDoorwayCentres(const UObject* WorldContextObject, FVector& OutInner, FVector& OutRear)
{
	const AEvaAirlock* Airlock = AEvaAirlock::Get(WorldContextObject);
	if (!Airlock)
	{
		return false;
	}
	OutInner = Airlock->GetInnerDoorCentre();
	FVector Outward;
	Airlock->GetHatchPlane(OutRear, Outward);
	return true;
}

bool UShoreLeaveComponent::FindShutDoorOnRoute(const UObject* WorldContextObject, const FVector& From, const FVector& To, FVector& OutWaitSpot, bool& bOutGoingOut)
{
	using namespace TTMShoreLeaveLocal;

	bOutGoingOut = false;
	const AEvaAirlock* Airlock = AEvaAirlock::Get(WorldContextObject);
	if (!Airlock)
	{
		return false;
	}
	const int32 FromRegion = ShoreRegionOf(WorldContextObject, Airlock, From);
	const int32 ToRegion = ShoreRegionOf(WorldContextObject, Airlock, To);
	if (FromRegion < 0 || ToRegion < 0 || FromRegion == ToRegion)
	{
		return false;
	}
	bOutGoingOut = ToRegion > FromRegion;

	const FVector Aft = Airlock->GetActorForwardVector().GetSafeNormal2D();
	const FVector InnerCentre = Airlock->GetInnerDoorCentre();
	FVector RearCentre;
	FVector RearOutward;
	Airlock->GetHatchPlane(RearCentre, RearOutward);
	RearOutward = RearOutward.GetSafeNormal2D();
	const AHoldDoor* RearDoor = ShoreFindRearDoor(WorldContextObject, Airlock);
	const bool bInnerShut = Airlock->IsInnerSealed();
	const bool bRearShut = RearDoor && RearDoor->GetClosedAlpha() > ShoreRearDoorShutAlpha;

	// The doors in walking order, from From's region toward To's
	const int32 Step = bOutGoingOut ? 1 : -1;
	for (int32 Region = FromRegion; Region != ToRegion; Region += Step)
	{
		const int32 Next = Region + Step;
		const bool bInnerDoor = (Region == 0 && Next == 1) || (Region == 1 && Next == 0);
		if (bInnerDoor && bInnerShut)
		{
			OutWaitSpot = InnerCentre + Aft * (bOutGoingOut ? -ShoreDoorWaitOffsetCm : ShoreDoorWaitOffsetCm);
			OutWaitSpot.Z = From.Z;
			return true;
		}
		if (!bInnerDoor && bRearShut)
		{
			OutWaitSpot = RearCentre + RearOutward * (bOutGoingOut ? -ShoreDoorWaitOffsetCm : ShoreDoorWaitOffsetCm);
			OutWaitSpot.Z = From.Z;
			return true;
		}
	}
	return false;
}

FString UShoreLeaveComponent::GetFirstPassengerAshoreName(const UObject* WorldContextObject)
{
	const UShoreLeaveComponent* Shore = Get(WorldContextObject);
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(WorldContextObject);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	// Only while departing would leave them for the tug (the Shore Leave phase, or the Turnaround: stage 14b)
	if (!Shore || !Shore->IsActive() || !Manifest || !Director || !Director->IsShoreLeaveWindow())
	{
		return FString();
	}
	for (const FPassengerManifestEntry& Entry : Manifest->GetManifest().Entries)
	{
		if (!Entry.bLeftBehind && !Entry.bFetchedByTug && Entry.Status == EPassengerStatus::Ashore)
		{
			return Entry.DisplayName;
		}
	}
	return FString();
}

FString UShoreLeaveComponent::BuildShoreLine(const UObject* WorldContextObject)
{
	using namespace TTMShoreLeaveLocal;

	const UShoreLeaveComponent* Shore = Get(WorldContextObject);
	if (!Shore || !Shore->IsActive())
	{
		return FString();
	}
	const FShoreLeaveNetState& State = Shore->ShoreState;

	FString Free;
	if (State.bHornSounded)
	{
		Free = State.bEarlyRecall ? TEXT("RECALL (early)") : TEXT("RECALL");
	}
	else if (!State.bFreeTimeStarted)
	{
		Free = TEXT("free time not started");
	}
	else
	{
		Free = FString::Printf(TEXT("free %s"), *ShoreClock(Shore->GetFreeTimeLeftSeconds()));
	}

	TArray<FString> Ashore;
	if (const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(WorldContextObject))
	{
		for (const FPassengerManifestEntry& Entry : Manifest->GetManifest().Entries)
		{
			if (Entry.bLeftBehind || Entry.bFetchedByTug || Entry.Status != EPassengerStatus::Ashore)
			{
				continue;
			}
			FString Label = Entry.ShortName;
			if (Entry.AttractionType != EPassengerAttractionType::None)
			{
				Label += TEXT(" ") + APassengerAttractionPoint::GetTypeName(Entry.AttractionType);
			}
			if (Entry.bAsleep)
			{
				Label += TEXT(" asleep");
			}
			else if (Entry.RoundUp == EPassengerRoundUp::Engrossed || Entry.RoundUp == EPassengerRoundUp::Stubborn || Entry.RoundUp == EPassengerRoundUp::Lost)
			{
				Label += TEXT(" ") + GetRoundUpName(Entry.RoundUp).ToLower();
			}
			if (!Entry.LedByName.IsEmpty())
			{
				Label += FString::Printf(TEXT(" led by %s"), *Entry.LedByName);
			}
			else if (!Entry.CarriedByName.IsEmpty())
			{
				Label += FString::Printf(TEXT(" carried by %s"), *Entry.CarriedByName);
			}
			Ashore.Add(Label);
		}
	}

	// Stage 14b: the Turnaround's own shore clock
	FString Clock;
	if (State.bOwnClock)
	{
		const float Left = Shore->GetShoreClockSecondsLeft();
		Clock = State.bClockExpired ? FString(TEXT(" | clock RAN OVER")) : FString::Printf(TEXT(" | clock %s%s"), *ShoreClock(Left), State.bClockStopped ? TEXT(" (stopped)") : TEXT(""));
	}

	return FString::Printf(TEXT("Shore: %s | ashore %d%s | aboard %d/%d%s%s"), *Free, Ashore.Num(),
		Ashore.Num() > 0 ? *FString::Printf(TEXT(" (%s)"), *FString::Join(Ashore, TEXT(", "))) : TEXT(""),
		State.AboardCount, State.PassengerCount, State.bAllAboard ? TEXT(" ALL ABOARD") : TEXT(""), *Clock);
}

FString UShoreLeaveComponent::GetRoundUpName(EPassengerRoundUp Behaviour)
{
	switch (Behaviour)
	{
	case EPassengerRoundUp::ComesBack:	return TEXT("Comes back");
	case EPassengerRoundUp::Engrossed:	return TEXT("Engrossed");
	case EPassengerRoundUp::Stubborn:	return TEXT("Stubborn");
	case EPassengerRoundUp::Asleep:		return TEXT("Asleep");
	case EPassengerRoundUp::Lost:		return TEXT("Lost");
	default:							return TEXT("-");
	}
}

FString UShoreLeaveComponent::GetShoreStateName(EPassengerShoreState State)
{
	switch (State)
	{
	case EPassengerShoreState::WalkingOut:		return TEXT("walking out");
	case EPassengerShoreState::Ashore:			return TEXT("ashore");
	case EPassengerShoreState::AtAttraction:	return TEXT("at an attraction");
	case EPassengerShoreState::WalkingBack:		return TEXT("walking back");
	default:									return TEXT("aboard");
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: debug

void UShoreLeaveComponent::RunDebugCommand(const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("server only."));
		return;
	}

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const FString PhaseName = Director ? Director->GetPhaseNameForRun(Director->GetCurrentPhase()).ToString() : FString(TEXT("none"));

	if (Command.Equals(TEXT("ShoreStatus"), ESearchCase::IgnoreCase))
	{
		const FString Line = BuildShoreLine(this);
		OutLines.Add(Line.IsEmpty() ? FString::Printf(TEXT("No shore leave running (phase %s%s)."), *PhaseName, bEnded ? TEXT(", it is over") : TEXT("")) : Line);
		TArray<APassengerCharacter*> ShorePassengers;
		GetShorePassengers(ShorePassengers);
		for (const APassengerCharacter* Passenger : ShorePassengers)
		{
			const FPassengerNetState& State = Passenger->GetNetState();
			const EPassengerRoundUp* ForcedRoll = ForcedRolls.Find(State.PassengerId);
			OutLines.Add(FString::Printf(TEXT("  %s %s | %s | round-up %s%s | %s"), *State.PassengerId.ToString(), *State.ShortName,
				*GetShoreStateName(State.ShoreState), *GetRoundUpName(State.RoundUpBehaviour),
				ForcedRoll ? *FString::Printf(TEXT(" (next roll forced: %s)"), *GetRoundUpName(*ForcedRoll)) : TEXT(""), *Passenger->DescribeGoal()));
		}
		return;
	}

	if (Command.Equals(TEXT("TurnaroundStatus"), ESearchCase::IgnoreCase))
	{
		// Stage 14b: both halves, the pump and the done flags, on one line
		if (!Director || !Director->IsTurnaroundRun())
		{
			OutLines.Add(FString::Printf(TEXT("Not a turnaround run (phase %s): the run needs Cargo Unload, no Shore Leave phase, and passengers."), *PhaseName));
			return;
		}
		const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
		const FDeliveryReceiptState* Receipt = Delivery ? &Delivery->GetReceipt() : nullptr;
		FString Dock = TEXT("dock -");
		if (Receipt && Receipt->bFrozen)
		{
			Dock = FString::Printf(TEXT("dock SIGNED%s"), Receipt->SignedBy.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" by %s"), *Receipt->SignedBy));
		}
		else if (Receipt && Receipt->bOpen)
		{
			const FMissionPhaseState& PhaseNow = Director->GetPhaseState();
			Dock = FString::Printf(TEXT("dock %d/%d %s%s"), Receipt->CountOnPad(), Receipt->CountToDeliver(),
				*TTMShoreLeaveLocal::ShoreClock(Director->GetTimeLeftSeconds()), PhaseNow.bTimerExpired ? TEXT(" (ran out)") : TEXT(""));
		}
		FString ShorePart = TEXT("shore -");
		if (ShoreState.bSkipped)
		{
			ShorePart = TEXT("shore: nobody to send");
		}
		else if (ShoreState.bActive)
		{
			ShorePart = FString::Printf(TEXT("aboard %d/%d %s | shore %s%s%s"), ShoreState.AboardCount, ShoreState.PassengerCount,
				ShoreState.bHornSounded ? TEXT("RECALL") : (ShoreState.bFreeTimeStarted ? *FString::Printf(TEXT("free %s"), *TTMShoreLeaveLocal::ShoreClock(GetFreeTimeLeftSeconds())) : TEXT("free not started")),
				*TTMShoreLeaveLocal::ShoreClock(GetShoreClockSecondsLeft()), ShoreState.bClockExpired ? TEXT(" RAN OVER") : TEXT(""),
				ShoreState.bClockStopped ? TEXT(" (stopped)") : TEXT(""));
		}
		const URefuelComponent* Refuel = URefuelComponent::Get(this);
		const FString Pump = (Refuel && Refuel->GetRefuelState().bOpen)
			? FString::Printf(TEXT("pump open %d%%"), FMath::RoundToInt(Refuel->GetRefuelState().GetTankPercent()))
			: FString(Refuel && Refuel->GetRefuelState().bClosed ? TEXT("pump closed") : TEXT("pump not open"));
		OutLines.Add(FString::Printf(TEXT("%s | %s | %s | %s | done: freight %s, shore %s"),
			*Director->GetPhaseNameForRun(Director->GetCurrentPhase()).ToString(), *Dock, *ShorePart, *Pump,
			(Receipt && Receipt->bFrozen) ? TEXT("yes") : TEXT("no"), IsShoreHalfDone() ? TEXT("yes") : TEXT("no")));
		return;
	}

	if (!ShoreState.bActive)
	{
		OutLines.Add(FString::Printf(TEXT("No shore leave running (phase %s). Dock at the depot on a passenger run, or MissionJump ShoreLeave."), *PhaseName));
		return;
	}

	if (Command.Equals(TEXT("ShoreClockExpire"), ESearchCase::IgnoreCase))
	{
		if (!ShoreState.bOwnClock)
		{
			OutLines.Add(TEXT("No shore clock of its own: only the Turnaround has one (on a passenger run use MissionExpire in Shore Leave)."));
			return;
		}
		if (ShoreState.bClockExpired || ShoreState.bClockStopped)
		{
			OutLines.Add(ShoreState.bClockExpired ? TEXT("The shore clock already ran out (no second fee).") : TEXT("The shore clock is stopped (all aboard)."));
			return;
		}
		// Overtime counts from now
		ShoreState.ClockEndServerTime = TTMShoreLeaveLocal::ShoreServerNow(this);
		HandleShoreClockExpired();
		OutLines.Add(FString::Printf(TEXT("The shore clock ran out now (fee %d, Late back for anyone ashore)."), ShoreClockLateFee));
		return;
	}

	if (Command.Equals(TEXT("ShoreFree"), ESearchCase::IgnoreCase))
	{
		if (ShoreState.bHornSounded)
		{
			OutLines.Add(TEXT("The horn has sounded: free time is over."));
			return;
		}
		StartFreeTime(TEXT("debug"));
		OutLines.Add(FString::Printf(TEXT("Free time starts now (%.0f s)."), GetTuning().FreeTimeSeconds));
		return;
	}

	if (Command.Equals(TEXT("ShoreHorn"), ESearchCase::IgnoreCase))
	{
		FString Message;
		SoundHorn(nullptr, TEXT("debug"), Message);
		OutLines.Add(Message);
		return;
	}

	// The commands that name passengers
	FString IdArg = Args.TrimStartAndEnd();
	FString SecondArg;
	if (IdArg.Split(TEXT(" "), &IdArg, &SecondArg))
	{
		SecondArg = SecondArg.TrimStartAndEnd();
	}
	TArray<APassengerCharacter*> Targets;
	TArray<APassengerCharacter*> ShorePassengers;
	GetShorePassengers(ShorePassengers);
	for (APassengerCharacter* Passenger : ShorePassengers)
	{
		const FPassengerNetState& State = Passenger->GetNetState();
		if (IdArg.IsEmpty() || IdArg.Equals(TEXT("All"), ESearchCase::IgnoreCase) || State.PassengerId.ToString().Equals(IdArg, ESearchCase::IgnoreCase)
			|| State.ShortName.Equals(IdArg, ESearchCase::IgnoreCase))
		{
			Targets.Add(Passenger);
		}
	}
	if (Targets.Num() == 0)
	{
		OutLines.Add(FString::Printf(TEXT("No passenger \"%s\" on this shore leave."), *IdArg));
		return;
	}

	if (Command.Equals(TEXT("Behaviour"), ESearchCase::IgnoreCase))
	{
		EPassengerRoundUp Behaviour = EPassengerRoundUp::None;
		if (SecondArg.Equals(TEXT("Back"), ESearchCase::IgnoreCase) || SecondArg.Equals(TEXT("ComesBack"), ESearchCase::IgnoreCase))
		{
			Behaviour = EPassengerRoundUp::ComesBack;
		}
		else if (SecondArg.Equals(TEXT("Engrossed"), ESearchCase::IgnoreCase))
		{
			Behaviour = EPassengerRoundUp::Engrossed;
		}
		else if (SecondArg.Equals(TEXT("Stubborn"), ESearchCase::IgnoreCase))
		{
			Behaviour = EPassengerRoundUp::Stubborn;
		}
		else if (SecondArg.Equals(TEXT("Asleep"), ESearchCase::IgnoreCase))
		{
			Behaviour = EPassengerRoundUp::Asleep;
		}
		else if (SecondArg.Equals(TEXT("Lost"), ESearchCase::IgnoreCase))
		{
			Behaviour = EPassengerRoundUp::Lost;
		}
		if (Behaviour == EPassengerRoundUp::None)
		{
			OutLines.Add(TEXT("PaxBehaviour <Id|All> <Back|Engrossed|Stubborn|Asleep|Lost>"));
			return;
		}
		for (APassengerCharacter* Passenger : Targets)
		{
			bool bKnown = false;
			const bool bInside = TTMShipMotionBridge::IsPointInShip(this, Passenger->GetActorLocation(), bKnown) && bKnown;
			if (ShoreState.bHornSounded && !bInside)
			{
				// After the horn: applied now
				ApplyRoundUp(Passenger, Behaviour);
				OutLines.Add(FString::Printf(TEXT("%s is %s now."), *Passenger->GetNetState().ShortName, *GetRoundUpName(Passenger->GetNetState().RoundUpBehaviour)));
			}
			else
			{
				ForcedRolls.Add(Passenger->GetPassengerId(), Behaviour);
				OutLines.Add(FString::Printf(TEXT("%s's roll at the horn: %s%s."), *Passenger->GetNetState().ShortName, *GetRoundUpName(Behaviour),
					ShoreState.bHornSounded ? TEXT(" (but they are aboard; PaxAshore them first)") : TEXT("")));
			}
		}
		return;
	}

	if (Command.Equals(TEXT("Ashore"), ESearchCase::IgnoreCase))
	{
		for (APassengerCharacter* Passenger : Targets)
		{
			if (Passenger->GetNetState().LedBy || Passenger->GetNetState().CarriedBy)
			{
				OutLines.Add(FString::Printf(TEXT("%s: someone has them; let go first."), *Passenger->GetNetState().ShortName));
				continue;
			}
			APassengerAttractionPoint* Point = PickAttraction(Passenger, nullptr);
			if (!Point)
			{
				OutLines.Add(TEXT("The level has no APassengerAttractionPoint."));
				return;
			}
			Passenger->ShoreDebugPlaceAt(Point);
			OutLines.Add(FString::Printf(TEXT("%s is at the %s (%s)."), *Passenger->GetNetState().ShortName, *APassengerAttractionPoint::GetTypeName(Point->Type), *Point->GetName()));
		}
		return;
	}

	if (Command.Equals(TEXT("ToShip"), ESearchCase::IgnoreCase))
	{
		for (APassengerCharacter* Passenger : Targets)
		{
			APassengerSeat* Seat = APassengerSeat::FindById(this, Passenger->GetNetState().AssignedSeat);
			if (!Seat)
			{
				OutLines.Add(FString::Printf(TEXT("%s: no seat %s in the level."), *Passenger->GetNetState().ShortName, *Passenger->GetNetState().AssignedSeat.ToString()));
				continue;
			}
			if (Passenger->GetNetState().LedBy || Passenger->GetNetState().CarriedBy)
			{
				OutLines.Add(FString::Printf(TEXT("%s: someone has them; let go first."), *Passenger->GetNetState().ShortName));
				continue;
			}
			Passenger->DebugPlaceAt(Seat->GetStandLocation());
			const bool bSat = Passenger->SitIn(Seat);
			OutLines.Add(FString::Printf(TEXT("%s %s."), *Passenger->GetNetState().ShortName,
				bSat ? *FString::Printf(TEXT("sits in %s (no belt)"), *Seat->GetSeatId().ToString()) : TEXT("is by their seat (it is taken)")));
		}
		return;
	}

	OutLines.Add(FString::Printf(TEXT("Unknown shore command %s."), *Command));
}

#undef LOCTEXT_NAMESPACE
