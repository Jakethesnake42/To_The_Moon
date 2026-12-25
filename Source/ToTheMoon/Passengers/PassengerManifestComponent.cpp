// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerMotionBridge.h"
#include "Passengers/PassengerPoints.h"
#include "Passengers/PassengerSeat.h"
#include "Passengers/PaperCup.h"
#include "Passengers/InFlightEventComponent.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Passengers/TicketCheckComponent.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Arrival/ArrivalTypes.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "EVA/OutsideStateComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Physics/GrabberComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/ShipExteriorVolume.h"
#include "Preflight/ShipMotionBridge.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "ToTheMoonGameMode.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Physics/CrewBodyBridge.h"
#include "Vitals/CrewVitalsComponent.h"

#define LOCTEXT_NAMESPACE "PassengerManifest"

namespace TTMPaxManifestLocal
{
	using TTMPassengerMotionBridge::EPaxCarryMode;
	using TTMPassengerMotionBridge::EPaxImpulseKind;

	bool PaxEntriesDiffer(const FPassengerManifestEntry& A, const FPassengerManifestEntry& B)
	{
		return A.Passenger != B.Passenger || A.Status != B.Status || A.SeatId != B.SeatId || A.bBelted != B.bBelted
			|| A.LedByName != B.LedByName || A.CarriedByName != B.CarriedByName || A.Tumbles != B.Tumbles
			|| A.bReleased != B.bReleased || A.bAboard != B.bAboard || A.bLeftBehind != B.bLeftBehind
			|| A.bAboardAtLiftoff != B.bAboardAtLiftoff || A.bThrownFeeCharged != B.bThrownFeeCharged
			|| A.Mood != B.Mood || A.MoodBand != B.MoodBand || A.Want != B.Want
			|| A.ShoreState != B.ShoreState || A.RoundUp != B.RoundUp || A.AttractionType != B.AttractionType || A.bAsleep != B.bAsleep
			|| A.bFetchedByTug != B.bFetchedByTug || A.bTowedFromSpace != B.bTowedFromSpace
			|| A.bVerified != B.bVerified || A.VerifiedByName != B.VerifiedByName
			|| A.FreightId != B.FreightId || A.FreightNote != B.FreightNote;
	}

	bool PaxStowawaysDiffer(const FStowawayManifestEntry& A, const FStowawayManifestEntry& B)
	{
		return A.Passenger != B.Passenger || A.Spot != B.Spot || A.State != B.State || A.bInside != B.bInside || A.bFined != B.bFined
			|| A.DisplayName != B.DisplayName;
	}

	FString PaxCrewName(const APawn* Crew)
	{
		if (!Crew)
		{
			return FString();
		}
		return UCrewVitalsComponent::GetCrewNameFor(Crew);
	}

	FString PaxShortLabel(const FPassengerManifestEntry& Entry)
	{
		return FString::Printf(TEXT("%s %s"), *Entry.PassengerId.ToString(), *Entry.ShortName);
	}

	/** Luggage on the cargo manifest: counts (in the rack = stowed; aboard elsewhere in the ship = loose) and the lost
	 *  labels ("L-04 Trunk"). */
	void PaxCountBags(const UObject* WorldContextObject, int32& OutTotal, int32& OutInRack, int32& OutLoose, TArray<FString>& OutLost)
	{
		OutTotal = 0;
		OutInRack = 0;
		OutLoose = 0;
		const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(WorldContextObject);
		if (!Cargo)
		{
			return;
		}
		for (const FCargoManifestEntry& Entry : Cargo->GetManifest().Entries)
		{
			if (!UCargoManifestComponent::IsLuggageEntry(Entry))
			{
				continue;
			}
			++OutTotal;
			OutInRack += (Entry.bInHold && !Entry.bLost) ? 1 : 0;
			OutLoose += (Entry.bAboard && !Entry.bInHold && !Entry.bLost) ? 1 : 0;
			if (Entry.bForfeited || Entry.bLost)
			{
				const FString TypeName = Entry.CrateType ? Entry.CrateType->GetDisplayNameOrAssetName().ToString() : FString(TEXT("bag"));
				OutLost.Add(FString::Printf(TEXT("%s %s"), *Entry.ManifestId.ToString(), *TypeName));
			}
		}
	}

	/** Server: closest distance from a point to the passenger's capsule surface. */
	float PaxDistanceToCapsule(const APassengerCharacter* Passenger, const FVector& Point)
	{
		const UCapsuleComponent* Capsule = Passenger->GetCapsuleComponent();
		const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 34.0f;
		const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 88.0f;
		const FVector Centre = Passenger->GetActorLocation();
		const FVector Axis(0.0f, 0.0f, FMath::Max(0.0f, HalfHeight - Radius));
		return FMath::Max(0.0f, FMath::PointDistToSegment(Point, Centre - Axis, Centre + Axis) - Radius);
	}
}

UPassengerManifestComponent::UPassengerManifestComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UPassengerManifestComponent* UPassengerManifestComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UPassengerManifestComponent>() : nullptr;
}

void UPassengerManifestComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPassengerManifestComponent, Manifest);
}

bool UPassengerManifestComponent::HasServerAuthority() const
{
	return GetOwner() && GetOwner()->HasAuthority();
}

void UPassengerManifestComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	UMissionDirectorComponent* Director = GetOwner()->FindComponentByClass<UMissionDirectorComponent>();
	if (!Director)
	{
		UE_LOG(LogPassengers, Error, TEXT("Passenger manifest: no mission director on %s; passengers will never board."), *GetNameSafe(GetOwner()));
		return;
	}

	Director->OnMissionStarted.AddDynamic(this, &UPassengerManifestComponent::HandleMissionStarted);
	Director->OnPhaseChanged.AddDynamic(this, &UPassengerManifestComponent::HandlePhaseChanged);

	TryBindShipMotion();
	TryBindAsteroidField();
	FieldBarkStream.Initialize(FMath::Rand());
	UE_LOG(LogPassengers, Log, TEXT("Passenger manifest ready (physics-netcode APIs: carry mode %s, ship motion event %s, passenger launch %s)."),
		TTMPassengerMotionBridge::HasCarryMode() ? TEXT("yes") : TEXT("FALLBACK"),
		TTMPassengerMotionBridge::HasShipMotionImpulse() ? TEXT("yes") : TEXT("FALLBACK"),
		TTMPassengerMotionBridge::HasPassengerLaunch() ? TEXT("yes") : TEXT("FALLBACK"));
}

void UPassengerManifestComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimerHandle);
		World->GetTimerManager().ClearTimer(FallbackTimerHandle);
	}

	if (UMissionDirectorComponent* Director = GetOwner() ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UPassengerManifestComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UPassengerManifestComponent::HandlePhaseChanged);
	}
	if (bAsteroidFieldBound)
	{
		if (UAsteroidFieldComponent* Field = GetOwner() ? GetOwner()->FindComponentByClass<UAsteroidFieldComponent>() : nullptr)
		{
			Field->OnFieldMoodEvent.RemoveDynamic(this, &UPassengerManifestComponent::HandleFieldMoodEvent);
			Field->OnFieldStateChanged.RemoveDynamic(this, &UPassengerManifestComponent::HandleFieldStateChanged);
		}
		bAsteroidFieldBound = false;
	}

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// F4c: asteroid field moods (server)

void UPassengerManifestComponent::TryBindAsteroidField()
{
	if (bAsteroidFieldBound || !HasServerAuthority())
	{
		return;
	}
	// The field lives on the same game state (Docs/ShipFlightDamage_Plan.md "F4a/F4b API"); its mood events are server
	// only. A glancing blow arrives as a NearMiss event (the field counts it), so it is not handled separately here.
	UAsteroidFieldComponent* Field = GetOwner() ? GetOwner()->FindComponentByClass<UAsteroidFieldComponent>() : nullptr;
	if (!Field)
	{
		return;
	}
	Field->OnFieldMoodEvent.AddDynamic(this, &UPassengerManifestComponent::HandleFieldMoodEvent);
	Field->OnFieldStateChanged.AddDynamic(this, &UPassengerManifestComponent::HandleFieldStateChanged);
	bAsteroidFieldBound = true;
}

int32 UPassengerManifestComponent::ApplyFieldMood(float Delta, const TCHAR* Why, const TCHAR* Bark, EPassengerSpeechTone BarkTone)
{
	TArray<APassengerCharacter*> Aboard;
	TArray<APassengerCharacter*> Seated;
	for (const FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		if (Entry.Passenger && Entry.bAboard && !Entry.bLeftBehind && !Entry.Passenger->GetNetState().bRemoved)
		{
			Aboard.Add(Entry.Passenger);
			if (Entry.IsSeated())
			{
				Seated.Add(Entry.Passenger);
			}
		}
	}
	for (APassengerCharacter* Passenger : Aboard)
	{
		Passenger->AddMood(Delta, Why);
	}

	// One voice for the cabin, from a seat (every seat in the cabin is a window seat) or anyone standing
	if (Bark && Aboard.Num() > 0)
	{
		const TArray<APassengerCharacter*>& From = Seated.Num() > 0 ? Seated : Aboard;
		From[FieldBarkStream.RandRange(0, From.Num() - 1)]->Say(Bark, BarkTone);
	}
	return Aboard.Num();
}

int32 UPassengerManifestComponent::ApplyCabinMood(float Delta, const TCHAR* Why, const TCHAR* Bark, EPassengerSpeechTone BarkTone)
{
	return GetOwner() && GetOwner()->HasAuthority() ? ApplyFieldMood(Delta, Why, Bark, BarkTone) : 0;
}

bool UPassengerManifestComponent::IsPassengerAboard(const APassengerCharacter* Passenger) const
{
	if (!Passenger)
	{
		return false;
	}
	// ApplyFieldMood's test
	const FPassengerManifestEntry* Entry = Manifest.Entries.FindByPredicate([Passenger](const FPassengerManifestEntry& E) { return E.Passenger == Passenger; });
	return Entry && Entry->bAboard && !Entry->bLeftBehind && !Passenger->GetNetState().bRemoved;
}

void UPassengerManifestComponent::ApplyFieldNearMissMood(const TCHAR* Why)
{
	const UAsteroidFieldComponent* Field = GetOwner() ? GetOwner()->FindComponentByClass<UAsteroidFieldComponent>() : nullptr;
	const int32 Cap = Field ? Field->GetSpec().MaxMoodNearMissesPerField : 3;
	if (FieldNearMissMoods >= Cap)
	{
		return;
	}
	++FieldNearMissMoods;
	const int32 Count = ApplyFieldMood(Tuning.MoodNearMiss, Why, TEXT("Whoa!"), EPassengerSpeechTone::Neutral);
	if (Count > 0)
	{
		UE_LOG(LogPassengers, Log, TEXT("Asteroid field: %s, mood %+.0f to %d passenger(s) aboard (%d of %d this field)."),
			Why, Tuning.MoodNearMiss, Count, FieldNearMissMoods, Cap);
	}
}

void UPassengerManifestComponent::HandleFieldMoodEvent(EAsteroidFieldMoodEvent Event, int32 CountThisField)
{
	if (!HasServerAuthority())
	{
		return;
	}
	switch (Event)
	{
	case EAsteroidFieldMoodEvent::NearMiss:
		ApplyFieldNearMissMood(TEXT("asteroid near miss"));
		break;
	case EAsteroidFieldMoodEvent::RockHit:
	{
		const int32 Count = ApplyFieldMood(Tuning.MoodRockHit, TEXT("asteroid hit the ship"), nullptr, EPassengerSpeechTone::Neutral);
		if (Count > 0)
		{
			UE_LOG(LogPassengers, Log, TEXT("Asteroid field: hit %d, mood %+.0f to %d passenger(s) aboard."), CountThisField, Tuning.MoodRockHit, Count);
		}
		break;
	}
	case EAsteroidFieldMoodEvent::ThrillRide:
	{
		const int32 Count = ApplyFieldMood(Tuning.MoodThrillRide, TEXT("what a ride! (asteroid field, no hits)"), TEXT("What a ride!"), EPassengerSpeechTone::Happy);
		if (Count > 0)
		{
			UE_LOG(LogPassengers, Log, TEXT("Asteroid field: What a ride! (%d near misses), mood %+.0f to %d passenger(s) aboard."), CountThisField, Tuning.MoodThrillRide, Count);
		}
		break;
	}
	default:
		break;
	}
}

void UPassengerManifestComponent::HandleFieldStateChanged(EAsteroidFieldState NewState)
{
	if (HasServerAuthority() && NewState == EAsteroidFieldState::Active)
	{
		FieldNearMissMoods = 0;
	}
}

void UPassengerManifestComponent::TryBindShipMotion()
{
	if (bShipMotionBound)
	{
		return;
	}

	TWeakObjectPtr<UPassengerManifestComponent> WeakThis(this);
	bShipMotionBound = TTMPassengerMotionBridge::BindShipMotionImpulse(this, this,
		[WeakThis](TTMPassengerMotionBridge::EPaxImpulseKind Kind, const FVector& Direction, float Strength)
		{
			if (UPassengerManifestComponent* Self = WeakThis.Get())
			{
				Self->HandleShipMotion(static_cast<uint8>(Kind), Direction, Strength);
			}
		});
}

const UMissionTemplate* UPassengerManifestComponent::GetTemplate() const
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	return UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(CurrentRunType) : nullptr);
}

// ---------------------------------------------------------------------------------------------------------------
// Mission flow (server)

void UPassengerManifestComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ResetForNewMission(RunType);
}

void UPassengerManifestComponent::ResetForNewMission(EMissionRunType RunType)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(TickTimerHandle);
	// Stage 9: no thinking beat carries over
	for (FTimerHandle& OfferHandle : OfferTimerHandles)
	{
		World->GetTimerManager().ClearTimer(OfferHandle);
	}
	OfferTimerHandles.Reset();
	ForcedOfferRoll = -1;
	DestroyPassengers();
	DestroyLooseCups();

	// Nobody leads or carries anyone any more
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (APawn* Crew = PlayerState ? PlayerState->GetPawn() : nullptr)
			{
				SetCrewMode(Crew, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
			}
		}
	}

	Manifest = FPassengerManifestState();
	CurrentRunType = RunType;
	NextReleaseIndex = 0;
	NextReleaseTime = 0.0;
	LiftoffTime = -1.0;
	bLaunchSeenRunning = false;
	FallbackNextJoltTime = 0.0;
	bFallbackBrakeDone = false;
	bFallbackClunkDone = false;
	LastMoodTickTime = -1.0;
	bRoughRideApplied = false;
	bRoughRotationApplied = false;
	FieldNearMissMoods = 0;
	bRosterWaitsForGate = false;
	RosterStartsThisMission = 0;
	BagDentsSeen.Reset();
	BagLossSeen.Reset();
	LastGroundStumbleTime.Reset();

	if (RunType == EMissionRunType::Cargo)
	{
		UE_LOG(LogPassengers, Log, TEXT("New passenger manifest: none (cargo run)."));
		MarkManifestChanged();
		return;
	}

	Tuning = GetTemplate()->PassengerTuning;
	// R2 [Claude, 25 Dec 2026]: into the Hangar, the passengers arrive when the gate opens (at their queue spots, as the
	// shutter rolls up); a run that skips the Hangar spawns them now, as before
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (Director && Director->IsStartingIntoHangar())
	{
		bRosterWaitsForGate = true;
		UE_LOG(LogPassengers, Log, TEXT("New passenger manifest: %d passenger(s) arrive when the gate opens (the Hangar)."), Tuning.Roster.Num());
		MarkManifestChanged();
		return;
	}
	StartRoster();
}

void UPassengerManifestComponent::StartRoster()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	bRosterWaitsForGate = false;
	TryBindShipMotion();
	SpawnRoster();

	World->GetTimerManager().SetTimer(TickTimerHandle, this, &UPassengerManifestComponent::ServerTick,
		FMath::Max(0.05f, Tuning.AboardCheckIntervalSeconds), true);
	RebuildEntries();
	MarkManifestChanged();
	++RosterStartsThisMission;
	OnRosterStarted.Broadcast();
}

void UPassengerManifestComponent::DestroyPassengers()
{
	for (APassengerCharacter* Passenger : Passengers)
	{
		if (!IsValid(Passenger))
		{
			continue;
		}
		if (APassengerSeat* Seat = Passenger->GetNetState().Seat)
		{
			if (Seat->GetOccupant() == Passenger)
			{
				Seat->SetOccupant(nullptr);
			}
		}
		if (AController* AI = Passenger->GetController())
		{
			AI->UnPossess();
			AI->Destroy();
		}
		Passenger->Destroy();
	}
	Passengers.Reset();
	DestroyStowaways();
}

void UPassengerManifestComponent::DestroyStowaways()
{
	for (APassengerCharacter* Stowaway : Stowaways)
	{
		if (!IsValid(Stowaway))
		{
			continue;
		}
		if (APassengerSeat* Seat = Stowaway->GetNetState().Seat)
		{
			if (Seat->GetOccupant() == Stowaway)
			{
				Seat->SetOccupant(nullptr);
			}
		}
		if (APawn* Leader = Stowaway->GetNetState().LedBy)
		{
			SetCrewMode(Leader, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
		}
		if (APawn* Carrier = Stowaway->GetNetState().CarriedBy)
		{
			SetCrewMode(Carrier, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
		}
		if (AController* AI = Stowaway->GetController())
		{
			AI->UnPossess();
			AI->Destroy();
		}
		Stowaway->Destroy();
	}
	Stowaways.Reset();
	Manifest.Stowaways.Reset();
}

TArray<APassengerCharacter*> UPassengerManifestComponent::GetManagedPeople() const
{
	TArray<APassengerCharacter*> People;
	People.Reserve(Passengers.Num() + Stowaways.Num());
	for (APassengerCharacter* Passenger : Passengers)
	{
		People.Add(Passenger);
	}
	for (APassengerCharacter* Stowaway : Stowaways)
	{
		People.Add(Stowaway);
	}
	return People;
}

bool UPassengerManifestComponent::IsManagedPerson(const APassengerCharacter* Person) const
{
	return Person && (Passengers.Contains(Person) || Stowaways.Contains(Person));
}

APassengerCharacter* UPassengerManifestComponent::SpawnStowaway(const FTransform& HideAt, EStowawaySpot Spot, const FPassengerRosterEntry& Look)
{
	UWorld* World = GetWorld();
	if (!World || !HasServerAuthority())
	{
		return nullptr;
	}
	TSubclassOf<APassengerCharacter> Class = Tuning.PassengerClass;
	if (!Class)
	{
		Class = DefaultPassengerClass;
	}
	if (!Class)
	{
		Class = APassengerCharacter::StaticClass();
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Name = MakeUniqueObjectName(World, Class, *FString::Printf(TEXT("Stowaway_%s"), *Look.PassengerId.ToString()));
	APassengerCharacter* Stowaway = World->SpawnActor<APassengerCharacter>(Class, HideAt.GetLocation() + FVector(0.0f, 0.0f, 92.0f),
		FRotator(0.0f, HideAt.Rotator().Yaw, 0.0f), Params);
	if (!Stowaway)
	{
		UE_LOG(LogPassengers, Error, TEXT("[Stowaway] Could not spawn the stowaway %s."), *Look.PassengerId.ToString());
		return nullptr;
	}
	if (!Stowaway->GetController())
	{
		Stowaway->SpawnDefaultController();
	}
	Stowaways.Add(Stowaway);
	FStowawayManifestEntry& Entry = Manifest.Stowaways.AddDefaulted_GetRef();
	Entry.PassengerId = Look.PassengerId;
	Entry.DisplayName = Look.DisplayName;
	Entry.Passenger = Stowaway;
	Entry.Spot = Spot;
	Entry.State = EStowawayState::Hidden;
	Stowaway->InitStowaway(Look, Tuning, Spot, HideAt);
	RebuildEntries();
	MarkManifestChanged();
	return Stowaway;
}

bool UPassengerManifestComponent::SetPassengerVerified(APassengerCharacter* Passenger, APlayerController* By)
{
	if (!HasServerAuthority() || !Passenger || !Passengers.Contains(Passenger))
	{
		return false;
	}
	Passenger->SetVerified(By ? By->PlayerState.Get() : nullptr);
	RebuildEntries();
	MarkManifestChanged();
	return true;
}

void UPassengerManifestComponent::MarkStowawayFined(APassengerCharacter* Stowaway)
{
	for (FStowawayManifestEntry& Entry : Manifest.Stowaways)
	{
		if (Entry.Passenger == Stowaway)
		{
			Entry.bFined = true;
		}
	}
	MarkManifestChanged();
}

bool UPassengerManifestComponent::IsStowawayJettisoned(const APassengerCharacter* Stowaway) const
{
	return Stowaway && Manifest.Stowaways.ContainsByPredicate([Stowaway](const FStowawayManifestEntry& Entry)
	{
		return Entry.Passenger == Stowaway && Entry.bJettisoned;
	});
}

APassengerCharacter* UPassengerManifestComponent::FindPerson(const FString& IdOrName) const
{
	if (APassengerCharacter* Passenger = FindPassenger(IdOrName))
	{
		return Passenger;
	}
	const FString Wanted = IdOrName.TrimStartAndEnd();
	for (APassengerCharacter* Stowaway : Stowaways)
	{
		if (Stowaway && (Stowaway->GetNetState().PassengerId.ToString().Equals(Wanted, ESearchCase::IgnoreCase)
			|| Stowaway->GetNetState().ShortName.Equals(Wanted, ESearchCase::IgnoreCase)
			|| Wanted.Equals(TEXT("Stowaway"), ESearchCase::IgnoreCase)))
		{
			return Stowaway;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Stage 9: the walk-up ticket and the Express Disembarkation's money (Docs/PassengerExtras_Plan.md section 6)

FStowawayManifestEntry* UPassengerManifestComponent::FindStowawayEntry(const APassengerCharacter* Stowaway)
{
	return Stowaway ? Manifest.Stowaways.FindByPredicate([Stowaway](const FStowawayManifestEntry& Entry) { return Entry.Passenger == Stowaway; }) : nullptr;
}

void UPassengerManifestComponent::ServerStartTicketOffer(APassengerCharacter* Stowaway, APlayerController* By)
{
	UWorld* World = GetWorld();
	FStowawayManifestEntry* Entry = FindStowawayEntry(Stowaway);
	if (!World || !HasServerAuthority() || !IsValid(Stowaway) || !Entry || !Stowaway->GetNetState().bStowaway)
	{
		return;
	}
	if (Stowaway->GetNetState().StowawayOffer != EStowawayOffer::None)
	{
		ReplyToUser(By, Stowaway->GetNetState().StowawayOffer == EStowawayOffer::Refused ? FString(TEXT("They already said no."))
			: FString::Printf(TEXT("%s is thinking it over."), *Stowaway->GetNetState().DisplayName));
		return;
	}
	Stowaway->StowawayOfferStarted();
	Entry->Offer = EStowawayOffer::Thinking;
	ReplyToUser(By, FString::Printf(TEXT("You offer %s a walk-up ticket. They pat their pockets..."), *Stowaway->GetNetState().DisplayName));
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s offered a walk-up ticket by %s: thinking for %.1f s."), *Stowaway->GetNetState().DisplayName,
		*GetNameSafe(By ? By->PlayerState.Get() : nullptr), Tuning.TicketOfferThinkSeconds);

	FTimerHandle& Handle = OfferTimerHandles.AddDefaulted_GetRef();
	const TWeakObjectPtr<APassengerCharacter> WeakStowaway(Stowaway);
	const TWeakObjectPtr<APlayerController> WeakBy(By);
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakStowaway, WeakBy]()
	{
		ServerResolveTicketOffer(WeakStowaway, WeakBy);
	}), FMath::Max(0.05f, Tuning.TicketOfferThinkSeconds), false);
	RebuildEntries();
	MarkManifestChanged();
}

void UPassengerManifestComponent::ServerResolveTicketOffer(TWeakObjectPtr<APassengerCharacter> WeakStowaway, TWeakObjectPtr<APlayerController> WeakBy)
{
	APassengerCharacter* Stowaway = WeakStowaway.Get();
	APlayerController* By = WeakBy.Get();
	FStowawayManifestEntry* Entry = FindStowawayEntry(Stowaway);
	if (!HasServerAuthority() || !IsValid(Stowaway) || !Entry || !Stowaway->GetNetState().bStowaway
		|| Stowaway->GetNetState().StowawayOffer != EStowawayOffer::Thinking)
	{
		return;
	}
	const FString Name = Stowaway->GetNetState().DisplayName;
	if (Stowaway->GetNetState().bRemoved || Stowaway->IsOutsideShip())
	{
		// Out of the rear door (or gone) mid-thought: no answer, no offer made
		Entry->Offer = EStowawayOffer::None;
		Stowaway->StowawayOfferLapsed();
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s's offer lapsed: no longer aboard when the thinking was done."), *Name);
		RebuildEntries();
		MarkManifestChanged();
		return;
	}

	const bool bForced = ForcedOfferRoll >= 0;
	const bool bBuy = bForced ? ForcedOfferRoll == 1 : FMath::FRand() < Tuning.WalkUpBuyChance;
	ForcedOfferRoll = -1;
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] OfferRoll %s for %s (%s, buy chance %.0f%%)."), bBuy ? TEXT("Buy") : TEXT("Refuse"), *Name,
		bForced ? TEXT("forced by OfferRoll") : TEXT("rolled"), Tuning.WalkUpBuyChance * 100.0f);

	if (!bBuy)
	{
		Entry->Offer = EStowawayOffer::Refused;
		Stowaway->StowawayOfferRefused();
		ReplyToUser(By, FString::Printf(TEXT("%s: \"I'll take my chances.\""), *Name));
		RebuildEntries();
		MarkManifestChanged();
		return;
	}

	// The buy: off the stowaway list and onto the passenger list, a paying passenger from now on
	Entry->Offer = EStowawayOffer::Bought;
	Stowaways.Remove(Stowaway);
	const FPassengerNetState& Before = Stowaway->GetNetState();
	FPassengerManifestEntry NewEntry;
	NewEntry.PassengerId = Before.PassengerId;
	NewEntry.DisplayName = Before.DisplayName;
	NewEntry.ShortName = Before.ShortName;
	NewEntry.Passenger = Stowaway;
	NewEntry.bReleased = true;
	NewEntry.bAboard = true;
	NewEntry.bAboardAtLiftoff = Manifest.bLiftedOff;
	NewEntry.bWalkUp = true;
	const int32 NewIndex = Manifest.Entries.Add(NewEntry);
	Passengers.SetNum(FMath::Max(Passengers.Num(), NewIndex));
	Passengers.Insert(Stowaway, NewIndex);
	Passengers.SetNum(Manifest.Entries.Num());

	Stowaway->BecomeWalkUpPassenger(Tuning.WalkUpStartMood, By ? By->PlayerState.Get() : nullptr);
	if (Manifest.Entries.IsValidIndex(NewIndex))
	{
		Manifest.Entries[NewIndex].AssignedSeat = Stowaway->GetNetState().AssignedSeat;
	}
	// Seated: buckled now (standing or led: it buckles itself when it sits)
	if (Stowaway->GetNetState().Seat && !Stowaway->IsBelted())
	{
		SetPassengerBelted(Stowaway, true, By);
	}
	ReplyToUser(By, FString::Printf(TEXT("%s bought a walk-up ticket. Fare on the manifest (walk-up fare: stowaway)."), *Name));
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is passenger %d of %d now (walk-up, fare %d x pay multiplier x mood band)."), *Name, NewIndex + 1,
		Manifest.Entries.Num(), Tuning.WalkUpFare);
	RebuildEntries();
	MarkManifestChanged();
}

void UPassengerManifestComponent::ServerNoteJettisoned(APassengerCharacter* Person, EOutsideCause Cause)
{
	if (!HasServerAuthority() || !Person)
	{
		return;
	}
	const TCHAR* CauseWord = Cause == EOutsideCause::Interlock ? TEXT("the interlock") : TEXT("the lever");
	const int32 Index = Passengers.IndexOfByKey(Person);
	if (Manifest.Entries.IsValidIndex(Index))
	{
		// A paying passenger: the fare is refunded on the results, the penalty billed when they are back (one per jettison)
		FPassengerManifestEntry& Entry = Manifest.Entries[Index];
		if (!Entry.bJettisonPenaltyPending)
		{
			Entry.bJettisoned = true;
			Entry.bJettisonPenaltyPending = true;
			UE_LOG(LogPassengers, Log, TEXT("[Lever] %s %s jettisoned by %s: fare refunded; wrongful jettison penalty %d (%d if the crew rescue them) when they are back."),
				*Entry.PassengerId.ToString(), *Entry.DisplayName, CauseWord, Tuning.WrongfulJettisonPenalty, Tuning.WrongfulJettisonPenaltyRescued);
			MarkManifestChanged();
		}
		return;
	}
	if (FStowawayManifestEntry* Stowaway = FindStowawayEntry(Person))
	{
		if (Stowaway->bJettisoned)
		{
			UE_LOG(LogPassengers, Log, TEXT("[Lever] %s jettisoned again by %s: the bounty was paid once already."), *Stowaway->DisplayName, CauseWord);
			return;
		}
		// [Claude, 25 Dec 2026] Fined by depot security first: it was found aboard, so no bounty (one outcome, never both)
		if (Stowaway->bFined)
		{
			UE_LOG(LogPassengers, Log, TEXT("[Lever] stowaway %s jettisoned by %s after depot security fined it: no bounty."), *Stowaway->DisplayName, CauseWord);
			return;
		}
		Stowaway->bJettisoned = true;
		Stowaway->Offer = Person->GetNetState().StowawayOffer;
		Stowaway->Bounty = Stowaway->Offer == EStowawayOffer::Refused ? Tuning.StowawayBountyRefused
			: (Stowaway->Offer == EStowawayOffer::Bought ? 0 : Tuning.StowawayBountyNoOffer);
		UE_LOG(LogPassengers, Log, TEXT("[Lever] stowaway %s jettisoned by %s: bounty %d (%s)."), *Stowaway->DisplayName, CauseWord, Stowaway->Bounty,
			Stowaway->Offer == EStowawayOffer::Refused ? TEXT("it refused a ticket") : TEXT("no ticket was offered"));
		MarkManifestChanged();
	}
}

int32 UPassengerManifestComponent::ServerSettleJettison(APassengerCharacter* Person, bool bRescued)
{
	const int32 Index = Passengers.IndexOfByKey(Person);
	if (!HasServerAuthority() || !Manifest.Entries.IsValidIndex(Index) || !Manifest.Entries[Index].bJettisonPenaltyPending)
	{
		return 0;
	}
	FPassengerManifestEntry& Entry = Manifest.Entries[Index];
	Entry.bJettisonPenaltyPending = false;
	const int32 Penalty = FMath::Max(0, bRescued ? Tuning.WrongfulJettisonPenaltyRescued : Tuning.WrongfulJettisonPenalty);
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this); Director && Director->GetCurrentPhase() != EMissionPhase::None && Penalty > 0)
	{
		Director->RecordFee(Director->GetCurrentPhase(),
			FText::Format(NSLOCTEXT("PassengerManifest", "FeeWrongfulJettison", "Wrongful jettison: {0} {1} ({2}, fare refunded)"),
				FText::FromName(Entry.PassengerId), FText::FromString(Entry.DisplayName),
				bRescued ? NSLOCTEXT("PassengerManifest", "JettisonRescued", "rescued") : NSLOCTEXT("PassengerManifest", "JettisonTowed", "towed")),
			Penalty, EMissionFeeCategory::Passengers);
	}
	UE_LOG(LogPassengers, Log, TEXT("[Lever] wrongful jettison of %s settled: %s, penalty %d."), *Entry.DisplayName, bRescued ? TEXT("rescued") : TEXT("towed"), Penalty);
	MarkManifestChanged();
	return Penalty;
}

void UPassengerManifestComponent::SpawnRoster()
{
	UWorld* World = GetWorld();
	TArray<APassengerSpawnPoint*> Points;
	for (TActorIterator<APassengerSpawnPoint> It(World); It; ++It)
	{
		Points.Add(*It);
	}
	Points.Sort([](const APassengerSpawnPoint& A, const APassengerSpawnPoint& B) { return A.QueueIndex < B.QueueIndex; });

	// Entries first (in roster order), then the bodies: a passenger's first CommitNetState finds its entry
	for (const FPassengerRosterEntry& Roster : Tuning.Roster)
	{
		FPassengerManifestEntry& Entry = Manifest.Entries.AddDefaulted_GetRef();
		Entry.PassengerId = Roster.PassengerId;
		Entry.DisplayName = Roster.DisplayName;
		Entry.ShortName = Roster.ShortName;
		Entry.AssignedSeat = Roster.AssignedSeat;
		Entry.BagId = Roster.BagId;
		Entry.FreightId = Roster.FreightId;
	}
	Passengers.SetNum(Tuning.Roster.Num());

	if (Points.Num() == 0)
	{
		UE_LOG(LogPassengers, Error, TEXT("Passenger run: no APassengerSpawnPoint in the level; %d passenger(s) not spawned (place one per passenger at the gate)."), Tuning.Roster.Num());
		return;
	}

	TArray<FString> Labels;
	for (int32 Index = 0; Index < Tuning.Roster.Num(); ++Index)
	{
		const FPassengerRosterEntry& Roster = Tuning.Roster[Index];
		const APassengerSpawnPoint* Point = Points[FMath::Min(Index, Points.Num() - 1)];
		const int32 Extra = FMath::Max(0, Index - (Points.Num() - 1));
		const FVector Location = Point->GetActorLocation() - Point->GetActorForwardVector() * (Point->QueueSpacingCm * Extra) + FVector(0.0f, 0.0f, 92.0f);
		const FRotator Rotation(0.0f, Point->GetActorRotation().Yaw, 0.0f);

		TSubclassOf<APassengerCharacter> Class = Point->PassengerClass;
		if (!Class)
		{
			Class = Tuning.PassengerClass;
		}
		if (!Class)
		{
			Class = DefaultPassengerClass;
		}
		if (!Class)
		{
			Class = APassengerCharacter::StaticClass();
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Params.Name = MakeUniqueObjectName(World, Class, *FString::Printf(TEXT("Passenger_%s"), *Roster.PassengerId.ToString()));
		APassengerCharacter* Passenger = World->SpawnActor<APassengerCharacter>(Class, Location, Rotation, Params);
		if (!Passenger)
		{
			UE_LOG(LogPassengers, Error, TEXT("Could not spawn passenger %s (%s)."), *Roster.PassengerId.ToString(), *Roster.DisplayName);
			continue;
		}
		if (!Passenger->GetController())
		{
			Passenger->SpawnDefaultController();
		}

		Passengers[Index] = Passenger;
		Manifest.Entries[Index].Passenger = Passenger;
		Passenger->InitPassenger(Roster, Tuning);
		Labels.Add(FString::Printf(TEXT("%s %s (seat %s)"), *Roster.PassengerId.ToString(), *Roster.DisplayName, *Roster.AssignedSeat.ToString()));
	}

	UE_LOG(LogPassengers, Log, TEXT("New passenger manifest: %d passenger(s) at the gate: %s."), Labels.Num(), *FString::Join(Labels, TEXT(", ")));
}

void UPassengerManifestComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	// E6: a debug jump back to before the Launch after the ship left the gate (MissionJump Boarding from Cruise): a fresh
	// manifest as at MissionStart (the roster respawns, the per-flight state clears), like the launch sequence's own
	// reset. Into Boarding, the check below then opens boarding for the new roster.
	const bool bBackBeforeLaunch = NewPhase == EMissionPhase::None || NewPhase == EMissionPhase::Boarding || NewPhase == EMissionPhase::PreflightChecks;
	if (bBackBeforeLaunch && (Manifest.bLiftedOff || LiftoffTime >= 0.0) && HasServerAuthority())
	{
		UE_LOG(LogPassengers, Log, TEXT("Jumped back before the Launch after the gate: the passenger manifest resets as at MissionStart."));
		ResetForNewMission(CurrentRunType);
	}

	// R2: the gate opened (out of the Hangar into the first phase): the roster arrives, then Boarding opens below
	if (bRosterWaitsForGate && NewPhase != EMissionPhase::None && HasServerAuthority())
	{
		UE_LOG(LogPassengers, Log, TEXT("The gate opened: the passengers arrive at the gate."));
		StartRoster();
	}

	if (Manifest.Entries.Num() == 0)
	{
		return;
	}

	if (NewPhase == EMissionPhase::Boarding && !Manifest.bOpen && !Manifest.bClosed)
	{
		OpenBoarding();
	}
	else if (Manifest.bOpen && NewPhase != EMissionPhase::Boarding)
	{
		// Any route out of Boarding (Ready button, timer, MissionJump): our own open flag, never OldPhase
		CloseBoarding(TEXT("left Boarding"));
	}

	// Lift-off is the launch sequence's (first entry into a flight phase, maybe a tick later): check next tick
	if (!Manifest.bLiftedOff && ULaunchSequenceComponent::IsAwayPhase(NewPhase))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick(this, &UPassengerManifestComponent::ServerTick);
		}
	}

	// Past the docking: an unbelted cabin that was never thrown got away with it
	if (static_cast<uint8>(NewPhase) > static_cast<uint8>(EMissionPhase::Arrival))
	{
		SettleSeatBelts(TEXT("docked"));
	}
}

void UPassengerManifestComponent::OpenBoarding()
{
	const double Now = GetWorld()->GetTimeSeconds();
	Manifest.bOpen = true;
	BoardingOpenedTime = Now;
	NextReleaseTime = Now + Tuning.FirstReleaseSeconds;
	UE_LOG(LogPassengers, Log, TEXT("Boarding open: first passenger in %.0f s, then one every %.0f s."), Tuning.FirstReleaseSeconds, Tuning.ReleaseIntervalSeconds);
	RebuildEntries();
	MarkManifestChanged();
}

void UPassengerManifestComponent::CloseBoarding(const TCHAR* Why)
{
	// One last count, then freeze
	RebuildEntries();
	Manifest.bOpen = false;
	Manifest.bClosed = true;
	Manifest.bFinalCall = false;

	for (FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		if (!Entry.bAboard)
		{
			LeaveBehind(Entry, Why);
		}
	}

	UE_LOG(LogPassengers, Log, TEXT("Passenger manifest closed (%s): %d/%d aboard."), Why, Manifest.CountAboard(), Manifest.Entries.Num());
	RebuildEntries();
	MarkManifestChanged();
}

void UPassengerManifestComponent::LeaveBehind(FPassengerManifestEntry& Entry, const TCHAR* Why)
{
	if (Entry.bLeftBehind)
	{
		return;
	}

	// At most once per passenger per mission: bLeftBehind is only cleared by MissionStart
	Entry.bLeftBehind = true;
	Entry.bAboard = false;
	Entry.Status = EPassengerStatus::LeftBehind;

	if (APassengerCharacter* Passenger = Entry.Passenger)
	{
		const FPassengerNetState& State = Passenger->GetNetState();
		if (APawn* Leader = State.LedBy)
		{
			SetCrewMode(Leader, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
			Passenger->StopFollow();
		}
		if (APawn* Carrier = State.CarriedBy)
		{
			PlaceDown(Passenger, Carrier);
		}
		Passenger->SetLeftBehind();
	}

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase FeePhase = Manifest.bLiftedOff || LiftoffTime >= 0.0 ? EMissionPhase::Launch : EMissionPhase::Boarding;
	if (Director)
	{
		Director->RecordFee(FeePhase,
			FText::Format(LOCTEXT("LeftAtGate", "Left at the gate: {0} {1} (rebooked)"), FText::FromName(Entry.PassengerId), FText::FromString(Entry.DisplayName)),
			Tuning.LeftAtGateFee, EMissionFeeCategory::Passengers);
	}
	UE_LOG(LogPassengers, Log, TEXT("Left behind (%s): %s %s, fee %d."), Why, *Entry.PassengerId.ToString(), *Entry.DisplayName, Tuning.LeftAtGateFee);
}

void UPassengerManifestComponent::DoLiftoff()
{
	if (Manifest.bLiftedOff)
	{
		return;
	}

	UWorld* World = GetWorld();
	LiftoffTime = World->GetTimeSeconds();

	TArray<const AShipExteriorVolume*> Exteriors;
	for (TActorIterator<AShipExteriorVolume> It(World); It; ++It)
	{
		Exteriors.Add(*It);
	}

	for (FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		APassengerCharacter* Passenger = Entry.Passenger;
		if (!Passenger || Entry.bLeftBehind)
		{
			continue;
		}

		// In the doorway with the centre inside: one step in, so the pawn wall never pushes them into space
		const FPassengerNetState& State = Passenger->GetNetState();
		if (!State.Seat && !State.CarriedBy)
		{
			float Radius = 0.0f;
			float HalfHeight = 0.0f;
			Passenger->GetSimpleCollisionCylinder(Radius, HalfHeight);
			for (const AShipExteriorVolume* Exterior : Exteriors)
			{
				FVector Safe = FVector::ZeroVector;
				if (Exterior->GetPawnClearance(Passenger->GetActorLocation(), Radius, HalfHeight, Safe) == AShipExteriorVolume::EPawnDoorwayClearance::InDoorway)
				{
					Passenger->SetActorLocation(Safe, false, nullptr, ETeleportType::TeleportPhysics);
					UE_LOG(LogPassengers, Log, TEXT("%s was in the doorway at lift-off: stepped inward."), *Entry.DisplayName);
					break;
				}
			}
		}

		bool bKnown = false;
		const bool bInside = IsPassengerInsideShip(Passenger, bKnown);
		if (bKnown && !bInside)
		{
			LeaveBehind(Entry, TEXT("outside the ship at lift-off"));
		}
	}

	Manifest.bLiftedOff = true;
	TArray<FString> Removed;
	int32 Fares = 0;
	for (FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		Entry.bAboardAtLiftoff = !Entry.bLeftBehind && Entry.Passenger != nullptr;
		Fares += Entry.bAboardAtLiftoff ? 1 : 0;
		if (Entry.bLeftBehind && Entry.Passenger)
		{
			Entry.Passenger->RemoveFromPlay();
			Removed.Add(TTMPaxManifestLocal::PaxShortLabel(Entry));
		}
	}

	UE_LOG(LogPassengers, Log, TEXT("Lift-off: %d passenger(s) aboard (fares)%s%s."), Fares,
		Removed.Num() > 0 ? TEXT(", walked off by the ground crew: ") : TEXT(""), *FString::Join(Removed, TEXT(", ")));
	RebuildEntries();
	MarkManifestChanged();
}

void UPassengerManifestComponent::ServerApplyRoughRotation()
{
	if (!HasServerAuthority() || bRoughRotationApplied)
	{
		return;
	}
	bRoughRotationApplied = true;
	int32 Count = 0;
	for (const FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		if (Entry.bAboardAtLiftoff && Entry.Passenger && !Entry.Passenger->GetNetState().bRemoved)
		{
			Entry.Passenger->AddMood(Tuning.MoodRoughRotation, TEXT("rough rotation (late rotate)"));
			++Count;
		}
	}
	UE_LOG(LogPassengers, Log, TEXT("Rough rotation: %d passenger(s) aboard lose %.0f mood."), Count, -Tuning.MoodRoughRotation);
}

void UPassengerManifestComponent::SettleSeatBelts(const TCHAR* Why)
{
	UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const FPreflightItemState* Item = Checklist ? Checklist->GetChecklist().Find(EPreflightItem::SeatBelts) : nullptr;
	if (Item && Item->Consequence == EPreflightConsequenceState::Armed)
	{
		UE_LOG(LogPassengers, Log, TEXT("SEAT BELTS: nobody thrown from a seat (%s)."), Why);
		Checklist->SetConsequenceState(EPreflightItem::SeatBelts, EPreflightConsequenceState::GotAwayWithIt);
	}
}

void UPassengerManifestComponent::ServerTick()
{
	UWorld* World = GetWorld();
	if (!World || Manifest.Entries.Num() == 0)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();

	CheckHandlers();

	if (Manifest.bOpen)
	{
		// Release one at a time
		if (Now >= NextReleaseTime)
		{
			ReleaseNext();
			NextReleaseTime = Now + FMath::Max(0.1f, Tuning.ReleaseIntervalSeconds);
		}

		// FINAL CALL for the last stretch of the Boarding timer
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		if (!Manifest.bFinalCall && Director && Director->GetCurrentPhase() == EMissionPhase::Boarding && Director->IsCurrentPhaseTimed()
			&& Director->GetTimeLeftSeconds() <= Tuning.FinalCallSeconds)
		{
			StartFinalCall();
		}
	}

	// Lift-off is the launch sequence's call
	if (!Manifest.bLiftedOff)
	{
		const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		// Any flight phase counts too: a jump past Launch (MissionJump) never runs the launch sequence's lift-off
		const bool bAway = Director && ULaunchSequenceComponent::IsAwayPhase(Director->GetCurrentPhase());
		if ((Launch && Launch->HasLiftedOff()) || bAway)
		{
			DoLiftoff();
		}
	}

	if (!bShipMotionBound)
	{
		FallbackMotionTick();
	}

	TickMoods();
	RebuildEntries();
}

void UPassengerManifestComponent::DestroyLooseCups()
{
	// Gibby Fizz cups (stage 12) are not on any manifest: whatever is left on the floor, in hands or out in space goes
	TArray<APaperCup*> Cups;
	for (TActorIterator<APaperCup> It(GetWorld()); It; ++It)
	{
		Cups.Add(*It);
	}
	for (APaperCup* Cup : Cups)
	{
		Cup->TakeOutOfHands();
		Cup->Destroy();
	}
	if (Cups.Num() > 0)
	{
		UE_LOG(LogPassengers, Log, TEXT("MissionStart: %d Gibby Fizz cup(s) cleared away."), Cups.Num());
	}
}

void UPassengerManifestComponent::TickMoods()
{
	const UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const float DeltaSeconds = LastMoodTickTime < 0.0 ? 0.0f : static_cast<float>(Now - LastMoodTickTime);
	LastMoodTickTime = Now;

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	const bool bSignLit = IsSeatBeltSignLit(this);
	const bool bInFlight = Manifest.bLiftedOff && static_cast<uint8>(Phase) >= static_cast<uint8>(EMissionPhase::Launch)
		&& static_cast<uint8>(Phase) <= static_cast<uint8>(EMissionPhase::Arrival);
	const bool bCruise = Phase == EMissionPhase::Cruise;

	// Rough ride: the launch ran with the gyro off, everyone aboard once
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	if (!bRoughRideApplied && Manifest.bLiftedOff && Launch && Launch->GetNetState().bRoughRide)
	{
		bRoughRideApplied = true;
		for (const FPassengerManifestEntry& Entry : Manifest.Entries)
		{
			if (Entry.bAboardAtLiftoff && Entry.Passenger && !Entry.Passenger->GetNetState().bRemoved)
			{
				Entry.Passenger->AddMood(Tuning.MoodRoughRide, TEXT("rough ride (gyro off)"));
			}
		}
	}

	CheckOwnBags();
	CheckOwnFreight();

	for (const FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		// Aboard (live during Boarding, frozen after), never the ones left at the gate
		if (Entry.Passenger && Entry.bAboard && !Entry.bLeftBehind)
		{
			Entry.Passenger->TickMood(Now, DeltaSeconds, bSignLit, bInFlight, bCruise);
		}
	}
}

void UPassengerManifestComponent::CheckOwnBags()
{
	const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(this);
	if (!Cargo)
	{
		return;
	}
	for (const FCargoManifestEntry& Bag : Cargo->GetManifest().Entries)
	{
		if (!UCargoManifestComponent::IsLuggageEntry(Bag))
		{
			continue;
		}
		// The owner: the roster passenger whose ticket names this bag (BagId), if they are still with us
		const FPassengerManifestEntry* Owner = Manifest.Entries.FindByPredicate([&Bag](const FPassengerManifestEntry& E) { return E.BagId == Bag.ManifestId; });
		APassengerCharacter* Passenger = Owner ? Owner->Passenger.Get() : nullptr;
		if (!Passenger || Owner->bLeftBehind || Passenger->GetNetState().bRemoved)
		{
			continue;
		}

		if (Bag.bForfeited || Bag.bLost)
		{
			// Counted once; a bag already counted lost never adds dent penalties on top (it is gone)
			if (!BagLossSeen.Contains(Bag.ManifestId))
			{
				BagLossSeen.Add(Bag.ManifestId);
				Passenger->AddMood(Tuning.MoodOwnBagLost, Bag.bLost ? TEXT("own bag lost overboard") : TEXT("own bag left at the gate"));
				Passenger->Say(TEXT("My luggage! Where is my luggage?!"), EPassengerSpeechTone::Grumble);
			}
			continue;
		}

		const UCargoItemComponent* Item = Bag.Crate ? Bag.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		const int32 Dents = Item ? Item->GetDentCount() : 0;
		int32& Seen = BagDentsSeen.FindOrAdd(Bag.ManifestId);
		if (Dents > Seen)
		{
			Passenger->AddMood(Tuning.MoodOwnBagDented * static_cast<float>(Dents - Seen), TEXT("own bag dented"));
			Passenger->Say(TEXT("Careful with that, it's mine!"), EPassengerSpeechTone::Grumble);
			Seen = Dents;
		}
	}
}

void UPassengerManifestComponent::CheckOwnFreight()
{
	const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(this);
	if (!Cargo)
	{
		return;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const uint8 Phase = static_cast<uint8>(Director ? Director->GetCurrentPhase() : EMissionPhase::None);
	const bool bInFlight = Manifest.bLiftedOff && Phase >= static_cast<uint8>(EMissionPhase::Launch) && Phase <= static_cast<uint8>(EMissionPhase::Arrival);
	for (const FPassengerManifestEntry& Owner : Manifest.Entries)
	{
		APassengerCharacter* Passenger = Owner.Passenger.Get();
		if (Owner.FreightId.IsNone() || !Passenger || Owner.bLeftBehind || Passenger->GetNetState().bRemoved)
		{
			// Left at the gate: his crate is an ordinary crate
			continue;
		}
		const FCargoManifestEntry* Crate = Cargo->FindEntry(Owner.FreightId);
		if (!Crate || UCargoManifestComponent::IsLuggageEntry(*Crate))
		{
			continue;
		}

		// Forfeited at the gate or lost overboard: the own-bag loss, once; no dents on top
		if (Crate->bForfeited || Crate->bLost)
		{
			if (!BagLossSeen.Contains(Crate->ManifestId))
			{
				BagLossSeen.Add(Crate->ManifestId);
				Passenger->AddMood(Tuning.MoodOwnBagLost, Crate->bLost ? TEXT("own crate lost overboard") : TEXT("own crate left at the gate"));
				// Stage 14d: an oversize owner names the item ("My tuba case! Where is my tuba case?!")
				const FString Noun = UCargoManifestComponent::GetOwnedItemNoun(Crate);
				Passenger->Say(Crate->bLost ? FString::Printf(TEXT("My %s! Where is my %s?!"), *Noun, *Noun)
					: FString::Printf(TEXT("My %s! It's still on the dock!"), *Noun), EPassengerSpeechTone::Grumble);
			}
			continue;
		}

		const UCargoItemComponent* Item = Crate->Crate ? Crate->Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		const int32 Dents = Item ? Item->GetDentCount() : 0;
		int32& Seen = BagDentsSeen.FindOrAdd(Crate->ManifestId);
		if (Dents > Seen)
		{
			Passenger->AddMood(Tuning.MoodOwnBagDented * static_cast<float>(Dents - Seen), TEXT("own crate dented"));
			Passenger->Say(TEXT("Careful with that, it's mine!"), EPassengerSpeechTone::Grumble);
			Seen = Dents;
			// Trigger 1 of the CheckCrate want (Docs/MixedRuns_Plan.md): a dent in flight
			if (bInFlight)
			{
				Passenger->OpenCheckCrateWant(TEXT("his crate was dented"), false);
			}
		}
	}
}

void UPassengerManifestComponent::SettleFreightAtReceipt(const FDeliveryReceiptState& Receipt)
{
	if (!HasServerAuthority())
	{
		return;
	}
	bool bChanged = false;
	for (FPassengerManifestEntry& Owner : Manifest.Entries)
	{
		APassengerCharacter* Passenger = Owner.Passenger.Get();
		if (Owner.FreightId.IsNone() || Owner.FreightNote != EPassengerFreightNote::None || !Passenger || Owner.bLeftBehind
			|| Passenger->GetNetState().bRemoved)
		{
			continue;
		}
		const FDeliveryReceiptEntry* Line = Receipt.Entries.FindByPredicate([&Owner](const FDeliveryReceiptEntry& E) { return E.ManifestId == Owner.FreightId; });
		if (!Line)
		{
			// Not on this run's receipt (a passenger run, or no such crate): nothing to settle
			continue;
		}
		// Stage 14d, economy item 6's fallback: an oversize item's owner on the bag rules only has no receipt verdict
		if (!Tuning.bOversizeOwnerFrets && Line->CrateType && Line->CrateType->bIsOversize)
		{
			continue;
		}
		// Late still counts as intact (CSV Freight.IntactDelta); Damaged, Undelivered, Lost and Forfeited do not
		const bool bIntact = Line->Outcome == EDeliveryOutcome::Delivered && Line->Condition == ECargoCondition::Intact;
		Owner.FreightNote = bIntact ? EPassengerFreightNote::Intact : EPassengerFreightNote::Ruined;
		UE_LOG(LogPassengers, Log, TEXT("%s's crate %s on the receipt: %s%s."), *Owner.DisplayName, *Owner.FreightId.ToString(),
			*UCargoDeliveryComponent::GetOutcomeName(Line->Outcome), Line->Condition == ECargoCondition::Intact ? TEXT("") : TEXT(", damaged"));
		Passenger->SettleFreightAtReceipt(bIntact);
		bChanged = true;
	}
	if (bChanged)
	{
		RebuildEntries();
		MarkManifestChanged();
	}
}

void UPassengerManifestComponent::SetSignSwitch(bool bOn, APlayerController* By)
{
	if (!HasServerAuthority() || Manifest.bSignSwitchOn == bOn)
	{
		return;
	}
	Manifest.bSignSwitchOn = bOn;
	UE_LOG(LogPassengers, Log, TEXT("Seat belt sign switch %s (%s)."), bOn ? TEXT("ON") : TEXT("OFF"), *GetNameSafe(By ? By->PlayerState : nullptr));
	MarkManifestChanged();
}

bool UPassengerManifestComponent::IsSeatBeltSignLit(const UObject* WorldContextObject)
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Director || Director->GetPhaseState().RunType == EMissionRunType::Cargo)
	{
		return false;
	}
	// Stage 11: the blowout's warning and burst force it on, whatever the switch says
	if (UInFlightEventComponent::IsSeatBeltSignForced(WorldContextObject))
	{
		return true;
	}
	// Docs/PassengerRuns_Plan.md, Decision 4 and stage 12: always lit from Boarding to the end of Launch and in Arrival;
	// between them (Ticket Check, Cruise, In-flight Events) it follows the cockpit switch
	const EMissionPhase Phase = Director->GetCurrentPhase();
	const uint8 Value = static_cast<uint8>(Phase);
	if (Value >= static_cast<uint8>(EMissionPhase::Boarding) && Value <= static_cast<uint8>(EMissionPhase::Launch))
	{
		return true;
	}
	if (Phase == EMissionPhase::Arrival)
	{
		return true;
	}
	if (Phase == EMissionPhase::TicketCheck || Phase == EMissionPhase::Cruise || Phase == EMissionPhase::InFlightEvents)
	{
		const UPassengerManifestComponent* Component = Get(WorldContextObject);
		return !Component || Component->Manifest.bSignSwitchOn;
	}
	return false;
}

void UPassengerManifestComponent::ReleaseNext()
{
	for (APassengerCharacter* Passenger : Passengers)
	{
		if (Passenger && !Passenger->IsReleased())
		{
			ReleasePassenger(Passenger);
			return;
		}
	}
}

void UPassengerManifestComponent::ReleasePassenger(APassengerCharacter* Passenger, bool bForceNoRolls)
{
	if (!Passenger || Passenger->IsReleased())
	{
		return;
	}

	const int32 Index = Passengers.IndexOfByKey(Passenger);
	const FPassengerRosterEntry* Roster = Tuning.Roster.IsValidIndex(Index) ? &Tuning.Roster[Index] : nullptr;
	const bool bDawdle = !bForceNoRolls && !Manifest.bFinalCall && Roster && FMath::FRand() < Roster->DawdleChance;
	const bool bWrongSeat = !bForceNoRolls && Roster && FMath::FRand() < Roster->WrongSeatChance;

	Passenger->Release(bDawdle, bWrongSeat);
	if (Manifest.bFinalCall)
	{
		bool bKnown = false;
		Passenger->FinalCall(!IsPassengerInsideShip(Passenger, bKnown));
	}
	UE_LOG(LogPassengers, Log, TEXT("Released %s%s%s."), *Passenger->GetNetState().DisplayName,
		bDawdle ? TEXT(" (will dawdle)") : TEXT(""), bWrongSeat ? TEXT(" (will take a wrong seat)") : TEXT(""));
}

void UPassengerManifestComponent::StartFinalCall()
{
	Manifest.bFinalCall = true;
	UE_LOG(LogPassengers, Log, TEXT("FINAL CALL: passengers outside hurry, dawdlers come back."));

	for (APassengerCharacter* Passenger : Passengers)
	{
		if (!Passenger)
		{
			continue;
		}
		if (!Passenger->IsReleased())
		{
			ReleasePassenger(Passenger, /*bForceNoRolls*/ true);
		}
		bool bKnown = false;
		Passenger->FinalCall(!IsPassengerInsideShip(Passenger, bKnown));
	}
	MarkManifestChanged();
}

bool UPassengerManifestComponent::IsPassengerInsideShip(const APassengerCharacter* Passenger, bool& bOutKnown) const
{
	bOutKnown = false;
	if (!Passenger)
	{
		return false;
	}
	return TTMShipMotionBridge::IsPointInShip(this, Passenger->GetActorLocation(), bOutKnown);
}

void UPassengerManifestComponent::RebuildEntries()
{
	if (!HasServerAuthority())
	{
		return;
	}

	bool bChanged = false;
	int32 Souls = 0;
	for (int32 Index = 0; Index < Manifest.Entries.Num(); ++Index)
	{
		FPassengerManifestEntry& Entry = Manifest.Entries[Index];
		APassengerCharacter* Passenger = Passengers.IsValidIndex(Index) ? Passengers[Index].Get() : nullptr;
		if (!Passenger)
		{
			continue;
		}

		const FPassengerManifestEntry Old = Entry;
		const FPassengerNetState& State = Passenger->GetNetState();

		bool bKnown = false;
		const bool bInsideNow = IsPassengerInsideShip(Passenger, bKnown) && bKnown;

		// Aboard is live until Boarding closes, then frozen (lift-off can only take people off)
		if (!Manifest.bClosed)
		{
			Entry.bAboard = bInsideNow;
		}

		const bool bSeated = State.Seat != nullptr;
		EPassengerStatus Status = EPassengerStatus::AtGate;
		if (Entry.bLeftBehind)
		{
			Status = EPassengerStatus::LeftBehind;
		}
		else if (!Passenger->IsReleased() && !bInsideNow && !bSeated)
		{
			Status = EPassengerStatus::AtGate;
		}
		else if (bSeated)
		{
			Status = Passenger->IsBelted() ? EPassengerStatus::Belted : EPassengerStatus::Seated;
		}
		else if (Manifest.bLiftedOff && !bInsideNow)
		{
			// Stage 13: off the ship after the flight (shore leave at the depot)
			Status = EPassengerStatus::Ashore;
		}
		else
		{
			Status = bInsideNow ? EPassengerStatus::AboardStanding : EPassengerStatus::Walking;
		}

		Entry.Status = Status;
		Entry.ShoreState = State.ShoreState;
		Entry.RoundUp = State.RoundUpBehaviour;
		Entry.AttractionType = State.AttractionType;
		Entry.bAsleep = State.bAsleep;
		Entry.bReleased = Passenger->IsReleased();
		Entry.SeatId = bSeated ? State.Seat->GetSeatId() : NAME_None;
		Entry.bBelted = Passenger->IsBelted();
		Entry.LedByName = TTMPaxManifestLocal::PaxCrewName(State.LedBy);
		Entry.CarriedByName = TTMPaxManifestLocal::PaxCrewName(State.CarriedBy);
		Entry.Tumbles = State.Tumbles;
		Entry.Mood = State.Mood;
		Entry.MoodBand = State.MoodBand;
		Entry.Want = State.Want;
		Entry.bVerified = State.bVerified;
		Entry.VerifiedByName = State.VerifiedBy ? State.VerifiedBy->GetPlayerName() : FString();
		Entry.FreightId = State.FreightId;
		Passenger->SetStatus(Status);

		bChanged |= TTMPaxManifestLocal::PaxEntriesDiffer(Old, Entry);

		// Stage 8: SOULS ABOARD counts every passenger inside the ship (not left behind, removed or out of the rear door)
		if (bInsideNow && !Entry.bLeftBehind && !State.bRemoved && !Passenger->IsOutsideShip())
		{
			++Souls;
		}
	}

	// Stage 8: the stowaways (never on the passenger list) and the souls count
	for (int32 Index = 0; Index < Manifest.Stowaways.Num(); ++Index)
	{
		FStowawayManifestEntry& Entry = Manifest.Stowaways[Index];
		APassengerCharacter* Stowaway = Entry.Passenger;
		// Stage 9: a walk-up buyer is on the passenger list now (counted there)
		if (!IsValid(Stowaway) || Entry.Offer == EStowawayOffer::Bought)
		{
			continue;
		}
		const FStowawayManifestEntry Old = Entry;
		const FPassengerNetState& State = Stowaway->GetNetState();
		bool bKnown = false;
		Entry.bInside = !State.bRemoved && IsPassengerInsideShip(Stowaway, bKnown) && bKnown && !Stowaway->IsOutsideShip();
		Entry.State = State.StowawayState;
		Entry.DisplayName = State.DisplayName;
		Entry.Offer = State.StowawayOffer;
		Souls += Entry.bInside ? 1 : 0;
		bChanged |= TTMPaxManifestLocal::PaxStowawaysDiffer(Old, Entry);
	}
	if (Manifest.SoulsAboard != Souls)
	{
		Manifest.SoulsAboard = Souls;
		bChanged = true;
	}

	if (bChanged)
	{
		MarkManifestChanged();
	}
}

void UPassengerManifestComponent::NotifyPassengerChanged()
{
	RebuildEntries();
}

void UPassengerManifestComponent::MarkManifestChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnManifestChanged.Broadcast();
}

void UPassengerManifestComponent::OnRep_Manifest()
{
	OnManifestChanged.Broadcast();
}

bool UPassengerManifestComponent::AreAllAboardBelted() const
{
	for (const FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		if (Entry.bAboard && !Entry.bLeftBehind && !Entry.bBelted)
		{
			return false;
		}
	}
	return true;
}

APassengerCharacter* UPassengerManifestComponent::FindLedBy(const APawn* Crew) const
{
	for (const FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		if (Crew && Entry.Passenger && Entry.Passenger->GetNetState().LedBy == Crew && !Entry.Passenger->GetNetState().bRemoved)
		{
			return Entry.Passenger;
		}
	}
	for (const FStowawayManifestEntry& Entry : Manifest.Stowaways)
	{
		if (Crew && Entry.Passenger && Entry.Passenger->GetNetState().LedBy == Crew && !Entry.Passenger->GetNetState().bRemoved)
		{
			return Entry.Passenger;
		}
	}
	return nullptr;
}

APassengerCharacter* UPassengerManifestComponent::FindCarriedBy(const APawn* Crew) const
{
	for (const FPassengerManifestEntry& Entry : Manifest.Entries)
	{
		if (Crew && Entry.Passenger && Entry.Passenger->GetNetState().CarriedBy == Crew && !Entry.Passenger->GetNetState().bRemoved)
		{
			return Entry.Passenger;
		}
	}
	for (const FStowawayManifestEntry& Entry : Manifest.Stowaways)
	{
		if (Crew && Entry.Passenger && Entry.Passenger->GetNetState().CarriedBy == Crew && !Entry.Passenger->GetNetState().bRemoved)
		{
			return Entry.Passenger;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Hands (server)

void UPassengerManifestComponent::SetCrewMode(APawn* Crew, uint8 Mode)
{
	if (!IsValid(Crew) || Crew->IsActorBeingDestroyed())
	{
		return;
	}
	if (ACharacter* CrewCharacter = Cast<ACharacter>(Crew))
	{
		TTMPassengerMotionBridge::SetCrewCarryMode(CrewCharacter, static_cast<TTMPaxManifestLocal::EPaxCarryMode>(Mode));
	}

	// Leading or carrying: if this crew member leaves the game (their pawn is destroyed), put down / let go right then
	if (Mode != static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None))
	{
		Crew->OnDestroyed.AddUniqueDynamic(this, &UPassengerManifestComponent::HandleCrewDestroyed);
	}
}

void UPassengerManifestComponent::HandleCrewDestroyed(AActor* DestroyedActor)
{
	APawn* Crew = Cast<APawn>(DestroyedActor);
	if (!Crew || !HasServerAuthority())
	{
		return;
	}

	for (APassengerCharacter* Passenger : GetManagedPeople())
	{
		if (!IsValid(Passenger) || Passenger->GetNetState().bRemoved)
		{
			continue;
		}
		const FPassengerNetState& State = Passenger->GetNetState();
		if (State.CarriedBy == Crew)
		{
			UE_LOG(LogPassengers, Log, TEXT("%s's carrier %s left: put down."), *State.DisplayName, *TTMPaxManifestLocal::PaxCrewName(Crew));
			DropFromLostCarrier(Passenger, Crew);
		}
		else if (State.LedBy == Crew)
		{
			UE_LOG(LogPassengers, Log, TEXT("%s's leader %s left: let go."), *State.DisplayName, *TTMPaxManifestLocal::PaxCrewName(Crew));
			Passenger->StopFollow();
			Passenger->ResumeOwnGoal(false);
		}
	}
	RebuildEntries();
}

void UPassengerManifestComponent::ReplyToUser(APlayerController* User, const FString& Message) const
{
	UE_LOG(LogPassengers, Log, TEXT("%s (to %s)"), *Message, *GetNameSafe(User ? User->PlayerState : nullptr));
	if (User)
	{
		User->ClientMessage(Message.StartsWith(TEXT("[")) ? Message : FString::Printf(TEXT("[Cabin] %s"), *Message));
	}
}

void UPassengerManifestComponent::HandlePassengerAction(APlayerController* User, APassengerCharacter* Passenger, EPassengerHandAction Action)
{
	using namespace TTMPaxManifestLocal;

	APawn* Crew = User ? User->GetPawn() : nullptr;
	if (!Crew || !IsValid(Passenger) || Passenger->GetNetState().bRemoved || !IsManagedPerson(Passenger))
	{
		return;
	}

	const FPassengerNetState& State = Passenger->GetNetState();
	const FString Name = State.DisplayName;

	// Stage 8: the stowaway. Hidden in the rack, a Grab on the suitcase with legs finds it (it stands up and runs);
	// running, nobody gets hold of it; tired, caught or seated, it is handled like a passenger
	if (State.bStowaway && (Action == EPassengerHandAction::TakeHand || Action == EPassengerHandAction::PickUp))
	{
		if (State.StowawayState == EStowawayState::Hidden)
		{
			const UGrabberComponent* FinderGrabber = Crew->FindComponentByClass<UGrabberComponent>();
			const float FindReach = (FinderGrabber ? FinderGrabber->ReachCm + FinderGrabber->ServerReachToleranceCm : 260.0f) + 60.0f;
			if (State.StowawaySpot == EStowawaySpot::Rack && FVector::Dist(Crew->GetPawnViewLocation(), Passenger->GetActorLocation()) <= FindReach)
			{
				if (UTicketCheckComponent* TicketCheck = UTicketCheckComponent::Get(this))
				{
					TicketCheck->RevealStowaway(Passenger, User, TEXT("grabbed in the luggage rack"));
				}
			}
			return;
		}
		if (State.StowawayState == EStowawayState::Bolting && State.LedBy != Crew)
		{
			ReplyToUser(User, FString::Printf(TEXT("%s slips out of your hands! Wait till it tires, or corner it."), *State.ShortName));
			return;
		}
	}

	// Stage 11: both hands on a grab handle (physics-netcode's anchor): no taking a hand, no lifting anyone
	if (Action == EPassengerHandAction::TakeHand || Action == EPassengerHandAction::PickUp)
	{
		const ACharacter* CrewCharacter = Cast<ACharacter>(Crew);
		const UToTheMoonCharacterMovementComponent* CrewMove = CrewCharacter
			? Cast<UToTheMoonCharacterMovementComponent>(CrewCharacter->GetCharacterMovement()) : nullptr;
		if (CrewMove && CrewMove->IsAnchoredToHandle())
		{
			ReplyToUser(User, TEXT("You're holding on to a grab handle: let go first."));
			return;
		}
	}

	switch (Action)
	{
	case EPassengerHandAction::LetGo:
		if (State.LedBy == Crew)
		{
			ReleaseLead(Passenger, false);
		}
		return;

	case EPassengerHandAction::PutDown:
		if (State.CarriedBy == Crew)
		{
			PutDown(Passenger, Crew);
		}
		return;

	case EPassengerHandAction::PickUp:
		if (State.LedBy == Crew)
		{
			// From the hand onto the shoulder
			Passenger->StartCarry(Crew);
			SetCrewMode(Crew, static_cast<uint8>(EPaxCarryMode::Carrying));
			return;
		}
		break;

	default:
		break;
	}

	// TakeHand or PickUp on a passenger nobody has: the checks
	if (State.Status == EPassengerStatus::LeftBehind)
	{
		ReplyToUser(User, FString::Printf(TEXT("%s has been rebooked onto a later flight."), *Name));
		return;
	}
	if (State.LedBy || State.CarriedBy)
	{
		ReplyToUser(User, FString::Printf(TEXT("Someone else has %s."), *Name));
		return;
	}
	if (FindLedBy(Crew) || FindCarriedBy(Crew))
	{
		ReplyToUser(User, TEXT("You already have a passenger in hand."));
		return;
	}
	const UGrabberComponent* Grabber = Crew->FindComponentByClass<UGrabberComponent>();
	// Stage 17 V2.6: a crewmate over the shoulder fills the hands too (taking a hand would swap the carry's x0.5 for Leading)
	if ((Grabber && Grabber->IsHolding()) || TTMCrewBody::GetCarriedCrew(Cast<ACharacter>(Crew)))
	{
		ReplyToUser(User, TEXT("Your hands are full."));
		return;
	}
	if (Passenger->IsBelted())
	{
		ReplyToUser(User, FString::Printf(TEXT("Unbuckle first: %s is belted in."), *Name));
		return;
	}
	if (Action == EPassengerHandAction::TakeHand && State.bAsleep)
	{
		// Stage 13: a sleeper can only be carried
		ReplyToUser(User, FString::Printf(TEXT("%s is fast asleep (Throw to carry them)."), *Name));
		return;
	}
	if (State.Reaction == EPassengerReaction::Thrown || (Action == EPassengerHandAction::TakeHand && Passenger->IsOnTheFloor()))
	{
		ReplyToUser(User, FString::Printf(TEXT("%s is still on the floor (Throw to pick them up)."), *Name));
		return;
	}

	// Reach and sight, like the grabber's own checks
	const FVector Eye = Crew->GetPawnViewLocation();
	const float Reach = (Grabber ? Grabber->ReachCm + Grabber->ServerReachToleranceCm : 260.0f);
	if (PaxDistanceToCapsule(Passenger, Eye) > Reach)
	{
		ReplyToUser(User, FString::Printf(TEXT("%s is out of reach."), *Name));
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxHandSight), false, Crew);
	TArray<AActor*> CrewAttached;
	Crew->GetAttachedActors(CrewAttached, true, true);
	Params.AddIgnoredActors(CrewAttached);
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (const APlayerState* CrewState : GameState->PlayerArray)
		{
			if (CrewState && CrewState->GetPawn())
			{
				Params.AddIgnoredActor(CrewState->GetPawn());
			}
		}
	}
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Passenger->GetActorLocation(), ECC_Visibility, Params)
		&& Hit.GetActor() != Passenger && Hit.GetActor() != State.Seat)
	{
		ReplyToUser(User, FString::Printf(TEXT("Can't reach %s from here."), *Name));
		return;
	}

	if (Action == EPassengerHandAction::TakeHand)
	{
		Passenger->StartFollow(Crew);
		SetCrewMode(Crew, static_cast<uint8>(EPaxCarryMode::Leading));
		UE_LOG(LogPassengers, Log, TEXT("%s takes %s's hand."), *PaxCrewName(Crew), *Name);
	}
	else
	{
		Passenger->StartCarry(Crew);
		SetCrewMode(Crew, static_cast<uint8>(EPaxCarryMode::Carrying));
		UE_LOG(LogPassengers, Log, TEXT("%s picks %s up."), *PaxCrewName(Crew), *Name);
	}
}

void UPassengerManifestComponent::FetchByTug(APassengerCharacter* Passenger)
{
	if (!HasServerAuthority() || !Passenger)
	{
		return;
	}
	const int32 Index = Passengers.IndexOfByKey(Passenger);
	if (!Manifest.Entries.IsValidIndex(Index))
	{
		return;
	}

	// Whoever had them lets go (the crew's hands are free again)
	const FPassengerNetState& State = Passenger->GetNetState();
	if (APawn* Leader = State.LedBy)
	{
		Passenger->StopFollow();
		SetCrewMode(Leader, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
	}
	if (APawn* Carrier = State.CarriedBy)
	{
		SetCrewMode(Carrier, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
	}

	Passenger->ShoreFetchedByTug();
	Manifest.Entries[Index].bFetchedByTug = true;
	RebuildEntries();
	Passenger->RemoveFromPlay();
	MarkManifestChanged();
}

void UPassengerManifestComponent::MarkTowedFromSpace(APassengerCharacter* Passenger)
{
	if (!HasServerAuthority() || !Passenger)
	{
		return;
	}
	const int32 Index = Passengers.IndexOfByKey(Passenger);
	if (!Manifest.Entries.IsValidIndex(Index) || Manifest.Entries[Index].bTowedFromSpace)
	{
		return;
	}
	Manifest.Entries[Index].bTowedFromSpace = true;
	RebuildEntries();
	MarkManifestChanged();
}

void UPassengerManifestComponent::ReleaseLead(APassengerCharacter* Passenger, bool bLostGrip)
{
	if (!Passenger)
	{
		return;
	}

	APawn* Leader = Passenger->GetNetState().LedBy;
	Passenger->StopFollow();
	SetCrewMode(Leader, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));

	if (bLostGrip)
	{
		if (APlayerController* LeaderPC = Leader ? Cast<APlayerController>(Leader->GetController()) : nullptr)
		{
			ReplyToUser(LeaderPC, FString::Printf(TEXT("%s: \"Oh! Where did you go?\""), *Passenger->GetNetState().DisplayName));
		}
		Passenger->Say(TEXT("Oh! Where did you go?"));
		Passenger->ResumeOwnGoal(false);
		return;
	}
	SitNearbyOrResume(Passenger);
}

int32 UPassengerManifestComponent::ServerCrewLetGo(APawn* Crew, const TCHAR* Why)
{
	if (!HasServerAuthority() || !Crew)
	{
		return 0;
	}
	int32 Count = 0;
	if (APassengerCharacter* Led = FindLedBy(Crew))
	{
		ReleaseLead(Led, true);
		++Count;
	}
	if (APassengerCharacter* Carried = FindCarriedBy(Crew))
	{
		PutDown(Carried, Crew);
		++Count;
	}
	if (Count > 0)
	{
		UE_LOG(LogPassengers, Log, TEXT("%s let go of %d passenger(s) (%s)."), *GetNameSafe(Crew), Count, Why ? Why : TEXT(""));
	}
	return Count;
}

void UPassengerManifestComponent::PutDown(APassengerCharacter* Passenger, APawn* Carrier)
{
	if (!Passenger)
	{
		return;
	}
	PlaceDown(Passenger, Carrier);
	SitNearbyOrResume(Passenger);
}

void UPassengerManifestComponent::PlaceDown(APassengerCharacter* Passenger, APawn* Carrier)
{
	if (!Passenger)
	{
		return;
	}

	APawn* ValidCarrier = IsValid(Carrier) ? Carrier : nullptr;
	const FVector Origin = ValidCarrier ? ValidCarrier->GetActorLocation() : Passenger->GetActorLocation();
	const FVector Forward = ValidCarrier ? ValidCarrier->GetActorForwardVector() : Passenger->GetActorForwardVector();
	const FVector Spot = FindPutDownSpot(Passenger, Origin, Forward, ValidCarrier);

	// Facing the carrier (they were set down in front of them)
	const FVector ToCarrier = (Origin - Spot).GetSafeNormal2D();
	TOptional<float> FacingYaw;
	if (ValidCarrier && !ToCarrier.IsNearlyZero())
	{
		FacingYaw = ToCarrier.Rotation().Yaw;
	}

	Passenger->PutDownAt(Spot, FacingYaw);
	SetCrewMode(ValidCarrier, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
}

FVector UPassengerManifestComponent::FindPutDownSpot(const APassengerCharacter* Passenger, const FVector& Origin, const FVector& Forward, const APawn* Carrier) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = Passenger ? Passenger->GetCapsuleComponent() : nullptr;
	if (!World || !Capsule)
	{
		return Origin;
	}

	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	float CarrierRadius = 0.0f;
	float CarrierHalfHeight = 0.0f;
	if (Carrier)
	{
		Carrier->GetSimpleCollisionCylinder(CarrierRadius, CarrierHalfHeight);
	}
	// Never inside the carrier's capsule: the movement code would push one out of the other
	const float MinSeparation = Carrier ? Radius + CarrierRadius + 4.0f : 0.0f;
	const float Distance = FMath::Max(PutDownDistanceCm, MinSeparation + 1.0f);

	FVector Ahead = Forward.GetSafeNormal2D();
	if (Ahead.IsNearlyZero())
	{
		Ahead = FVector::ForwardVector;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxPutDown), false, Passenger);
	if (Carrier)
	{
		Params.AddIgnoredActor(Carrier);
		TArray<AActor*> CarrierAttached;
		Carrier->GetAttachedActors(CarrierAttached, true, true);
		Params.AddIgnoredActors(CarrierAttached);
	}
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);

	// Swept from the carrier's centre (never through a wall or the doorway pawn wall): in front, the front corners, the
	// sides, the back corners, behind; again from 40 cm higher if the start itself is blocked (a low ceiling, a crate)
	static const float PaxPutDownAngles[] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f };
	static const float PaxPutDownLifts[] = { 0.0f, 40.0f };
	for (const float Lift : PaxPutDownLifts)
	{
		const FVector Start = Origin + FVector(0.0f, 0.0f, Lift);
		for (const float Angle : PaxPutDownAngles)
		{
			const FVector Dir = Ahead.RotateAngleAxis(Angle, FVector::UpVector);
			const FVector End = Start + Dir * Distance;
			FHitResult Hit;
			FVector Spot = End;
			if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn, Shape, Params))
			{
				if (Hit.bStartPenetrating)
				{
					// Every direction starts in the same place: try the lifted start
					break;
				}
				Spot = Hit.Location;
			}
			if (FVector::Dist2D(Spot, Origin) < MinSeparation)
			{
				continue;
			}
			if (Passenger->IsCapsuleClearAt(Spot, Carrier))
			{
				return Spot;
			}
		}
	}

	// Last resort: just clear of the carrier's capsule, in the first direction no wall cuts off (they may overlap a crate
	// or another passenger, which the movement code sorts out, but never end up through a wall)
	const float LastResortDistance = FMath::Max(MinSeparation, Radius + 10.0f);
	for (const float Angle : PaxPutDownAngles)
	{
		const FVector Dir = Ahead.RotateAngleAxis(Angle, FVector::UpVector);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Origin, Origin + Dir * (LastResortDistance + Radius), ECC_WorldStatic, Params))
		{
			UE_LOG(LogPassengers, Warning, TEXT("%s: no clear spot to put down; last resort %.0f cm from the carrier."),
				*Passenger->GetNetState().DisplayName, LastResortDistance);
			return Origin + Dir * LastResortDistance;
		}
	}
	UE_LOG(LogPassengers, Warning, TEXT("%s: boxed in on every side; put down just in front."), *Passenger->GetNetState().DisplayName);
	return Origin + Ahead * LastResortDistance;
}

void UPassengerManifestComponent::DropFromLostCarrier(APassengerCharacter* Passenger, APawn* Carrier)
{
	// The same put-down as a normal drop (clear spot, collision and movement back on, falling, a free seat nearby), from
	// the carrier's last spot while it is still there, else from where the passenger hangs now
	PutDown(Passenger, IsValid(Carrier) ? Carrier : nullptr);
}

void UPassengerManifestComponent::SitNearbyOrResume(APassengerCharacter* Passenger)
{
	if (Passenger->GetNetState().Status != EPassengerStatus::LeftBehind)
	{
		if (APassengerSeat* Seat = APassengerSeat::FindFreeSeatNear(this, Passenger->GetActorLocation(), Tuning.FreeSeatSitRadiusCm))
		{
			Passenger->SitIn(Seat);
			return;
		}
	}
	Passenger->ResumeOwnGoal(false);
}

void UPassengerManifestComponent::CheckHandlers()
{
	for (APassengerCharacter* Passenger : GetManagedPeople())
	{
		if (!Passenger || Passenger->GetNetState().bRemoved)
		{
			continue;
		}

		// A leader or carrier who left, died or was unpossessed lets go. The pointer may already be null (garbage
		// collection clears a destroyed pawn's reference), so the passenger's own goal counts too
		const FPassengerNetState& State = Passenger->GetNetState();
		APawn* Leader = State.LedBy;
		const bool bLedGoal = Passenger->GetGoal() == EPassengerGoal::Follow;
		if ((State.LedBy || bLedGoal) && (!IsValid(Leader) || Leader->IsActorBeingDestroyed() || !Leader->GetController()))
		{
			SetCrewMode(Leader, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
			Passenger->StopFollow();
			Passenger->ResumeOwnGoal(false);
		}
		APawn* Carrier = State.CarriedBy;
		const bool bCarriedGoal = Passenger->GetGoal() == EPassengerGoal::Carried;
		if ((State.CarriedBy || bCarriedGoal) && (!IsValid(Carrier) || Carrier->IsActorBeingDestroyed() || !Carrier->GetController()))
		{
			UE_LOG(LogPassengers, Log, TEXT("%s's carrier %s is gone: put down."), *State.DisplayName, *GetNameSafe(Carrier));
			DropFromLostCarrier(Passenger, Carrier);
		}
	}
}

void UPassengerManifestComponent::SetPassengerBelted(APassengerCharacter* Passenger, bool bBelted, APlayerController* By)
{
	APassengerSeat* Seat = Passenger ? Passenger->GetNetState().Seat.Get() : nullptr;
	if (!Seat)
	{
		return;
	}

	Seat->SetBelted(bBelted);
	UE_LOG(LogPassengers, Log, TEXT("%s %s %s (seat %s)."), *GetNameSafe(By ? By->PlayerState : nullptr), bBelted ? TEXT("buckled") : TEXT("unbuckled"),
		*Passenger->GetNetState().DisplayName, *Seat->GetSeatId().ToString());
	if (!bBelted)
	{
		// Stage 12: unbuckled for a Stretch want: they get up and stretch
		Passenger->OnUnbuckled();
	}
	RebuildEntries();
}

// ---------------------------------------------------------------------------------------------------------------
// Ship motion (server)

void UPassengerManifestComponent::HandleShipMotion(uint8 KindValue, const FVector& Direction, float Strength)
{
	using namespace TTMPaxManifestLocal;

	if (!HasServerAuthority() || Passengers.Num() == 0)
	{
		return;
	}

	const EPaxImpulseKind Kind = static_cast<EPaxImpulseKind>(KindValue);
	const double Now = GetWorld()->GetTimeSeconds();
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const float LaunchElapsed = (Launch && Launch->IsLaunchRunning()) ? Launch->GetLaunchElapsedSeconds() : 1000.0f;
	const FVector Push = Direction.GetSafeNormal2D();

	// Earth launch E3, on the ground (off-block to the takeoff): grass bumps and tarmac seams are a rattle; only a hard
	// kick (a fast turn, a hard brake: Strength over the launch-jolt threshold) throws the unbelted and knocks people over,
	// and it counts as a launch throw for SEAT BELTS (Docs/EarthLaunch_Plan.md, the consequences re-timed)
	const bool bOnGround = Launch && Launch->HasLiftedOff() && !Launch->HasTakenOff();
	if (bOnGround && Kind == EPaxImpulseKind::Kick && Strength < Tuning.ThrowMinJoltStrength)
	{
		return;
	}

	// E4: the takeoff roll and the climb shake (LaunchJolt, from the throttle up to the top of the climb) is a rattle with
	// the gyro on: nobody is thrown from a seat, standing people stumble. The gyro-off rough ride (double shake) throws as
	// the old launch did; the booster's shake after the takeoff is unchanged.
	const bool bGentleGroundJolt = bOnGround && Kind == EPaxImpulseKind::LaunchJolt && !Launch->GetNetState().bRoughRide;

	// E4 2P round: the roll's and the climb's steady push (the nav's felt-motion Sway, about every 3 s) is not a hard
	// brake or turn: with the gyro on it makes nobody stumble; the gyro-off rough ride keeps it
	const ELaunchStep GroundStep = bOnGround ? Launch->GetLaunchStep() : ELaunchStep::None;
	const bool bRollOrClimb = GroundStep == ELaunchStep::TakeoffRoll || GroundStep == ELaunchStep::Climb || GroundStep == ELaunchStep::Punch;
	const bool bGentleGroundSway = bRollOrClimb && Kind == EPaxImpulseKind::Sway && !Launch->GetNetState().bRoughRide;

	for (APassengerCharacter* Passenger : GetManagedPeople())
	{
		if (!Passenger)
		{
			continue;
		}
		const FPassengerNetState& State = Passenger->GetNetState();
		if (State.bRemoved || State.CarriedBy || State.Status == EPassengerStatus::LeftBehind
			|| (State.bStowaway && State.StowawayState == EStowawayState::Hidden))
		{
			continue;
		}

		// Belted: a rattle, nothing more
		if (Passenger->IsBelted())
		{
			continue;
		}

		if (State.Seat)
		{
			bool bThrow = false;
			if (Kind == EPaxImpulseKind::LaunchJolt)
			{
				bThrow = !bGentleGroundJolt && LaunchElapsed >= Tuning.ThrowFromSeatAfterLaunchSeconds && Strength >= Tuning.ThrowMinJoltStrength;
			}
			else if (Kind == EPaxImpulseKind::DockingClunk || Kind == EPaxImpulseKind::Kick || Kind == EPaxImpulseKind::RockHit)
			{
				bThrow = true;
			}
			// DockingBrake, Sway (F2 felt motion), NearMiss (F4): stays seated

			if (bThrow)
			{
				const FVector Fallback = Push * Tuning.ThrownSpeedCmS + FVector(0.0f, 0.0f, Tuning.ThrownUpSpeedCmS);
				Passenger->React(EPassengerReaction::Thrown, TTMPassengerMotionBridge::SuggestReactionVelocity(Kind, Push, Strength, true, Fallback));
				if (Kind == EPaxImpulseKind::LaunchJolt || (bOnGround && Kind == EPaxImpulseKind::Kick))
				{
					ChargeThrownFee(Passenger);
				}
			}
			continue;
		}

		// Standing (walking, led, complaining)
		if (Passenger->IsOnTheFloor() || State.Reaction == EPassengerReaction::Stumble)
		{
			continue;
		}

		// Earth launch, on the ground ([Claude, 20 Dec 2026], E3 editor round): grass bumps (NearMiss) and the roll and
		// climb rattle (LaunchJolt with the gyro on) never make anyone stumble; only a hard brake or turn (a Sway at the
		// hard-stop level, a Kick of 0.5 or more) does, at most once per GroundStumbleCooldownSeconds per passenger
		if (bOnGround && (Kind == EPaxImpulseKind::NearMiss || bGentleGroundJolt || bGentleGroundSway
			|| (Kind == EPaxImpulseKind::Sway && Strength < Tuning.GroundStumbleMinSwayStrength)))
		{
			continue;
		}

		bool bKnockDown = false;
		bool bStumble = false;
		switch (Kind)
		{
		case EPaxImpulseKind::DockingBrake:
		case EPaxImpulseKind::Sway:	// F2: a hard bank or throttle push leans them downhill, never a fall
		case EPaxImpulseKind::NearMiss:	// F4: a rock whooshing past, a shove, never a fall
			bStumble = true;
			break;
		case EPaxImpulseKind::DockingClunk:
			bKnockDown = true;
			break;
		default:
			bKnockDown = Now - Passenger->GetLastFallTime() >= Tuning.StandingFallCooldownSeconds && FMath::FRand() < Tuning.StandingFallChance;
			// On the ground a hard kick that does not knock them down still rocks them
			bStumble = !bKnockDown && bOnGround && Kind == EPaxImpulseKind::Kick;
			break;
		}

		if (bStumble && bOnGround)
		{
			const double* Last = LastGroundStumbleTime.Find(Passenger);
			if (Last && Now - *Last < Tuning.GroundStumbleCooldownSeconds)
			{
				bStumble = false;
			}
			else
			{
				LastGroundStumbleTime.Add(Passenger, Now);
			}
		}

		if (bKnockDown)
		{
			if (APawn* Leader = State.LedBy)
			{
				// They slip out of the leader's hand
				SetCrewMode(Leader, static_cast<uint8>(EPaxCarryMode::None));
				Passenger->StopFollow();
			}
			const FVector Fallback = Push * Tuning.KnockdownSlideSpeedCmS + FVector(0.0f, 0.0f, 100.0f);
			Passenger->React(EPassengerReaction::KnockedDown, TTMPassengerMotionBridge::SuggestReactionVelocity(Kind, Push, Strength, false, Fallback));
		}
		else if (bStumble)
		{
			const FVector Fallback = Push * Tuning.StumbleSpeedCmS;
			Passenger->React(EPassengerReaction::Stumble, TTMPassengerMotionBridge::SuggestReactionVelocity(Kind, Push, Strength, false, Fallback));
		}
	}

	RebuildEntries();
}

void UPassengerManifestComponent::ChargeThrownFee(APassengerCharacter* Passenger)
{
	FPassengerManifestEntry* Entry = Manifest.Entries.FindByPredicate([Passenger](const FPassengerManifestEntry& E) { return E.Passenger == Passenger; });
	if (!Entry || Entry->bThrownFeeCharged)
	{
		return;
	}

	// Only when SEAT BELTS was false at the snapshot (its consequence is armed, or already fired for someone else)
	UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const FPreflightItemState* Item = Checklist ? Checklist->GetChecklist().Find(EPreflightItem::SeatBelts) : nullptr;
	if (!Item || Item->Outcome == EPreflightOutcome::Pending || Item->bTrueAtSnapshot
		|| (Item->Consequence != EPreflightConsequenceState::Armed && Item->Consequence != EPreflightConsequenceState::Fired))
	{
		return;
	}

	Entry->bThrownFeeCharged = true;
	const int32 Fee = GetTemplate()->ConsequenceFees.PassengerThrownFee;
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		Director->RecordFee(EMissionPhase::Launch,
			FText::Format(LOCTEXT("ThrownFromSeat", "Passenger thrown from seat: {0}"), FText::FromString(Entry->DisplayName)),
			Fee, EMissionFeeCategory::Consequences);
	}
	Checklist->SetConsequenceState(EPreflightItem::SeatBelts, EPreflightConsequenceState::Fired, Fee);
}

void UPassengerManifestComponent::FallbackMotionTick()
{
	// Without physics-netcode's motion event: jolts, brake and clunk from the launch and docking timelines
	const UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	FVector Aft = TTMShipMotionBridge::GetShipAftDirection(this).GetSafeNormal2D();
	if (Aft.IsNearlyZero())
	{
		Aft = FVector(-1.0f, 0.0f, 0.0f);
	}

	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	if (Launch && Launch->IsLaunchRunning())
	{
		if (!bLaunchSeenRunning)
		{
			bLaunchSeenRunning = true;
			FallbackNextJoltTime = Now + Tuning.FallbackJoltIntervalSeconds;
		}
		else if (Now >= FallbackNextJoltTime)
		{
			FallbackNextJoltTime = Now + Tuning.FallbackJoltIntervalSeconds;
			HandleShipMotion(static_cast<uint8>(TTMPaxManifestLocal::EPaxImpulseKind::LaunchJolt), Aft, 1.0f);
		}
	}

	const UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
	if (Arrival && Arrival->GetNetState().bDocking)
	{
		const FDockingTuning& Docking = GetTemplate()->DockingTuning;
		const float Elapsed = Arrival->GetDockingElapsedSeconds();
		if (!bFallbackBrakeDone && Elapsed >= Docking.BrakeStartSeconds)
		{
			bFallbackBrakeDone = true;
			HandleShipMotion(static_cast<uint8>(TTMPaxManifestLocal::EPaxImpulseKind::DockingBrake), -Aft, 0.86f);
		}
		if (!bFallbackClunkDone && Elapsed >= Docking.ClampSeconds)
		{
			bFallbackClunkDone = true;
			HandleShipMotion(static_cast<uint8>(TTMPaxManifestLocal::EPaxImpulseKind::DockingClunk), FVector(-Aft.Y, Aft.X, 0.0f), 1.0f);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Names and lines (any side)

FString UPassengerManifestComponent::GetStatusName(EPassengerStatus Status)
{
	switch (Status)
	{
	case EPassengerStatus::AtGate:			return TEXT("at the gate");
	case EPassengerStatus::Walking:			return TEXT("walking");
	case EPassengerStatus::AboardStanding:	return TEXT("aboard, standing");
	case EPassengerStatus::Seated:			return TEXT("seated");
	case EPassengerStatus::Belted:			return TEXT("belted");
	case EPassengerStatus::LeftBehind:		return TEXT("left behind");
	case EPassengerStatus::Ashore:			return TEXT("ashore");
	case EPassengerStatus::Outside:			return TEXT("outside");
	default:								return TEXT("?");
	}
}

FString UPassengerManifestComponent::GetReactionName(EPassengerReaction Reaction)
{
	switch (Reaction)
	{
	case EPassengerReaction::None:			return TEXT("none");
	case EPassengerReaction::Stumble:		return TEXT("stumbling");
	case EPassengerReaction::KnockedDown:	return TEXT("knocked down");
	case EPassengerReaction::Thrown:		return TEXT("thrown");
	case EPassengerReaction::GettingUp:		return TEXT("getting up");
	default:								return TEXT("?");
	}
}

FString UPassengerManifestComponent::GetMoodBandName(EPassengerMoodBand Band)
{
	switch (Band)
	{
	case EPassengerMoodBand::Happy:		return TEXT("Happy");
	case EPassengerMoodBand::Fine:		return TEXT("Fine");
	case EPassengerMoodBand::Uneasy:	return TEXT("Uneasy");
	case EPassengerMoodBand::Upset:		return TEXT("Upset");
	case EPassengerMoodBand::Furious:	return TEXT("Furious");
	default:							return TEXT("?");
	}
}

FLinearColor UPassengerManifestComponent::GetMoodBandColor(EPassengerMoodBand Band)
{
	// Docs/ArtStyle.md, "Passenger mood colors"
	switch (Band)
	{
	case EPassengerMoodBand::Happy:		return FLinearColor(FColor::FromHex(TEXT("2EC4B6")));
	case EPassengerMoodBand::Fine:		return FLinearColor(FColor::FromHex(TEXT("F4EAD5")));
	case EPassengerMoodBand::Uneasy:	return FLinearColor(FColor::FromHex(TEXT("FFC93C")));
	case EPassengerMoodBand::Upset:		return FLinearColor(FColor::FromHex(TEXT("FF7A2F")));
	default:							return FLinearColor(FColor::FromHex(TEXT("E63946")));
	}
}

FString UPassengerManifestComponent::GetWantName(EPassengerWant Want)
{
	switch (Want)
	{
	case EPassengerWant::Drink:		return TEXT("Drink");
	case EPassengerWant::Calm:		return TEXT("Calm");
	case EPassengerWant::Stretch:	return TEXT("Stretch");
	case EPassengerWant::CheckCrate:	return TEXT("CheckCrate");
	default:						return FString();
	}
}

FString UPassengerManifestComponent::BuildMoodLine(const UObject* WorldContextObject)
{
	const UPassengerManifestComponent* Component = Get(WorldContextObject);
	if (!Component || Component->Manifest.Entries.Num() == 0)
	{
		return FString();
	}

	// "Moods: Ploom Happy 84 | Vandersnoot Upset 31 (wants: Drink)"; nobody left at the gate
	TArray<FString> Parts;
	for (const FPassengerManifestEntry& Entry : Component->Manifest.Entries)
	{
		if (Entry.bLeftBehind)
		{
			continue;
		}
		FString Part = FString::Printf(TEXT("%s %s %d"), *Entry.ShortName, *GetMoodBandName(Entry.MoodBand), Entry.Mood);
		if (Entry.Want != EPassengerWant::None)
		{
			Part += FString::Printf(TEXT(" (wants: %s)"), *GetWantName(Entry.Want));
		}
		Parts.Add(Part);
	}
	if (Parts.Num() == 0)
	{
		return FString();
	}
	const bool bShowSign = Component->Manifest.bLiftedOff;
	return FString::Printf(TEXT("Moods: %s%s"), *FString::Join(Parts, TEXT(" | ")),
		bShowSign ? (IsSeatBeltSignLit(WorldContextObject) ? TEXT("  [SEAT BELT SIGN ON]") : TEXT("  [sign off]")) : TEXT(""));
}

FString UPassengerManifestComponent::FindRosterShortName(const UObject* WorldContextObject, EMissionRunType RunType, FName PassengerId)
{
	if (PassengerId.IsNone())
	{
		return FString();
	}
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	for (const FPassengerRosterEntry& Roster : Template->PassengerTuning.Roster)
	{
		if (Roster.PassengerId == PassengerId)
		{
			return Roster.ShortName;
		}
	}
	return FString();
}

FString UPassengerManifestComponent::FindFreightOwnerShortName(const UObject* WorldContextObject, EMissionRunType RunType, FName CrateId)
{
	if (CrateId.IsNone())
	{
		return FString();
	}
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	for (const FPassengerRosterEntry& Roster : Template->PassengerTuning.Roster)
	{
		if (Roster.FreightId == CrateId)
		{
			return Roster.ShortName;
		}
	}
	return FString();
}

FString UPassengerManifestComponent::BuildPassengerLine(const UObject* WorldContextObject, bool& bOutAmber)
{
	using namespace TTMPaxManifestLocal;

	bOutAmber = false;
	const UPassengerManifestComponent* Component = Get(WorldContextObject);
	if (!Component || Component->Manifest.Entries.Num() == 0)
	{
		return FString();
	}
	const FPassengerManifestState& State = Component->Manifest;

	int32 BagTotal = 0;
	int32 BagsInRack = 0;
	int32 BagsLoose = 0;
	TArray<FString> LostBags;
	PaxCountBags(WorldContextObject, BagTotal, BagsInRack, BagsLoose, LostBags);

	TArray<FString> LeftBehind;
	for (const FPassengerManifestEntry& Entry : State.Entries)
	{
		if (Entry.bLeftBehind)
		{
			LeftBehind.Add(PaxShortLabel(Entry));
		}
	}
	bOutAmber = (State.bClosed || State.bLiftedOff) && (LeftBehind.Num() > 0 || LostBags.Num() > 0);

	FString Line;
	if (State.bLiftedOff)
	{
		// "Cabin: seated 3/3 | belted 2 | standing: P-02 Vandersnoot | tumbles 1"
		int32 Aboard = 0;
		int32 Seated = 0;
		int32 Belted = 0;
		int32 Tumbles = 0;
		TArray<FString> Standing;
		for (const FPassengerManifestEntry& Entry : State.Entries)
		{
			if (!Entry.bAboardAtLiftoff)
			{
				continue;
			}
			++Aboard;
			Tumbles += Entry.Tumbles;
			if (Entry.SeatId.IsNone())
			{
				Standing.Add(PaxShortLabel(Entry));
			}
			else
			{
				++Seated;
				Belted += Entry.bBelted ? 1 : 0;
			}
		}
		Line = FString::Printf(TEXT("Cabin: seated %d/%d | belted %d"), Seated, Aboard, Belted);
		if (Standing.Num() > 0)
		{
			Line += FString::Printf(TEXT(" | standing: %s"), *FString::Join(Standing, TEXT(", ")));
		}
		Line += FString::Printf(TEXT(" | tumbles %d"), Tumbles);
	}
	else if (State.bClosed)
	{
		// "Passengers (closed) 3/4 aboard | Left behind: P-04 Fitch | Lost luggage: L-04 Trunk"
		Line = FString::Printf(TEXT("Passengers (closed) %d/%d aboard"), State.CountAboard(), State.Entries.Num());
		if (LeftBehind.Num() > 0)
		{
			Line += FString::Printf(TEXT(" | Left behind: %s"), *FString::Join(LeftBehind, TEXT(", ")));
		}
	}
	else
	{
		// "Passengers 2/4 aboard | seated 2 (own seat 1) | belted 1 | At gate: P-04 Fitch | Bags 3/4 in rack"
		int32 Seated = 0;
		int32 OwnSeat = 0;
		int32 Belted = 0;
		TArray<FString> NotAboard;
		for (const FPassengerManifestEntry& Entry : State.Entries)
		{
			Seated += Entry.SeatId.IsNone() ? 0 : 1;
			OwnSeat += (!Entry.SeatId.IsNone() && Entry.SeatId == Entry.AssignedSeat) ? 1 : 0;
			Belted += Entry.bBelted ? 1 : 0;
			if (!Entry.bAboard)
			{
				NotAboard.Add(PaxShortLabel(Entry));
			}
		}
		Line = FString::Printf(TEXT("Passengers %s%d/%d aboard | seated %d (own seat %d) | belted %d"),
			State.bFinalCall ? TEXT("FINAL CALL ") : TEXT(""), State.CountAboard(), State.Entries.Num(), Seated, OwnSeat, Belted);
		if (NotAboard.Num() > 0)
		{
			Line += FString::Printf(TEXT(" | At gate: %s"), *FString::Join(NotAboard, TEXT(", ")));
		}
		if (BagTotal > 0)
		{
			Line += FString::Printf(TEXT(" | Bags %d/%d in rack"), BagsInRack, BagTotal);
			if (BagsLoose > 0)
			{
				Line += FString::Printf(TEXT(" (%d loose aboard)"), BagsLoose);
			}
		}
		// Stage 8: the suitcase with legs is not on the bag manifest
		int32 UnknownBags = 0;
		for (const FStowawayManifestEntry& Stowaway : State.Stowaways)
		{
			UnknownBags += (Stowaway.Spot == EStowawaySpot::Rack && Stowaway.State == EStowawayState::Hidden) ? 1 : 0;
		}
		if (UnknownBags > 0)
		{
			Line += FString::Printf(TEXT(" | %d unknown bag%s"), UnknownBags, UnknownBags == 1 ? TEXT("") : TEXT("s"));
		}
		return Line;
	}

	if (LostBags.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | Lost luggage: %s"), *FString::Join(LostBags, TEXT(", ")));
	}
	return Line;
}

// ---------------------------------------------------------------------------------------------------------------
// Debug (server)

void UPassengerManifestComponent::DebugMakeBeltsTrue(TArray<FString>& OutLines)
{
	if (!HasServerAuthority() || LastDebugBeltFrame == GFrameCounter)
	{
		return;
	}
	LastDebugBeltFrame = GFrameCounter;

	for (int32 Index = 0; Index < Manifest.Entries.Num(); ++Index)
	{
		const FPassengerManifestEntry& Entry = Manifest.Entries[Index];
		APassengerCharacter* Passenger = Passengers.IsValidIndex(Index) ? Passengers[Index].Get() : nullptr;
		if (!Passenger || !Entry.bAboard || Entry.bLeftBehind)
		{
			continue;
		}

		if (!Passenger->GetNetState().Seat)
		{
			if (Passenger->GetNetState().CarriedBy || Passenger->GetNetState().LedBy)
			{
				continue;
			}
			APassengerSeat* Seat = APassengerSeat::FindById(this, Entry.AssignedSeat);
			if (!Seat || !Seat->IsFree())
			{
				Seat = APassengerSeat::FindFreeSeatNear(this, Passenger->GetActorLocation(), 100000.0f);
			}
			if (!Seat || !Passenger->SitIn(Seat))
			{
				OutLines.Add(FString::Printf(TEXT("%s: no free seat."), *Entry.DisplayName));
				continue;
			}
		}
		SetPassengerBelted(Passenger, true, nullptr);
		OutLines.Add(FString::Printf(TEXT("%s belted in %s."), *Entry.DisplayName, *Passenger->GetNetState().Seat->GetSeatId().ToString()));
	}
}

APassengerCharacter* UPassengerManifestComponent::FindPassenger(const FString& IdOrName) const
{
	const FString Wanted = IdOrName.TrimStartAndEnd();
	for (int32 Index = 0; Index < Manifest.Entries.Num(); ++Index)
	{
		const FPassengerManifestEntry& Entry = Manifest.Entries[Index];
		if (Entry.PassengerId.ToString().Equals(Wanted, ESearchCase::IgnoreCase) || Entry.ShortName.Equals(Wanted, ESearchCase::IgnoreCase))
		{
			return Passengers.IsValidIndex(Index) ? Passengers[Index].Get() : nullptr;
		}
	}
	return nullptr;
}

void UPassengerManifestComponent::RunDebugCommand(const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("server only."));
		return;
	}

	// Stage 13: the shore leave commands live on UShoreLeaveComponent
	if (Command.Equals(TEXT("ShoreFree"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("ShoreHorn"), ESearchCase::IgnoreCase)
		|| Command.Equals(TEXT("ShoreStatus"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("Behaviour"), ESearchCase::IgnoreCase)
		|| Command.Equals(TEXT("Ashore"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("ToShip"), ESearchCase::IgnoreCase)
		|| Command.Equals(TEXT("TurnaroundStatus"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("ShoreClockExpire"), ESearchCase::IgnoreCase))
	{
		if (UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this))
		{
			Shore->RunDebugCommand(Command, Args, OutLines);
		}
		else
		{
			OutLines.Add(TEXT("No shore leave component on the game state."));
		}
		return;
	}

	if (Command.Equals(TEXT("Status"), ESearchCase::IgnoreCase))
	{
		bool bAmber = false;
		const FString Line = BuildPassengerLine(this, bAmber);
		OutLines.Add(Line.IsEmpty() ? FString(TEXT("No passengers (start one with MissionStart Passenger).")) : Line);
		for (int32 Index = 0; Index < Manifest.Entries.Num(); ++Index)
		{
			const FPassengerManifestEntry& Entry = Manifest.Entries[Index];
			const APassengerCharacter* Passenger = Passengers.IsValidIndex(Index) ? Passengers[Index].Get() : nullptr;
			OutLines.Add(FString::Printf(TEXT("  %s %s | ticket %s | %s%s%s | %s | %s | tumbles %d | mood %d %s%s%s%s"),
				*Entry.PassengerId.ToString(), *Entry.DisplayName, *Entry.AssignedSeat.ToString(), *GetStatusName(Entry.Status),
				Entry.SeatId.IsNone() ? TEXT("") : *FString::Printf(TEXT(" in %s"), *Entry.SeatId.ToString()),
				Entry.bBelted ? TEXT(" (belt)") : TEXT(""),
				Passenger ? *Passenger->DescribeGoal() : TEXT("no body"),
				Passenger ? *GetReactionName(Passenger->GetNetState().Reaction) : TEXT("-"),
				Entry.Tumbles, Entry.Mood, *GetMoodBandName(Entry.MoodBand),
				Entry.Want != EPassengerWant::None ? *FString::Printf(TEXT(" (wants %s)"), *GetWantName(Entry.Want)) : TEXT(""),
				Entry.bLeftBehind ? TEXT(" | LEFT BEHIND") : TEXT(""),
				Entry.bAboardAtLiftoff ? TEXT(" | fare") : TEXT("")));
		}
		OutLines.Add(FString::Printf(TEXT("Seat belt sign: %s (switch %s)."), IsSeatBeltSignLit(this) ? TEXT("lit") : TEXT("off"),
			Manifest.bSignSwitchOn ? TEXT("on") : TEXT("off")));
		return;
	}

	// SeatBeltSign <on|off> (the cockpit switch)
	if (Command.Equals(TEXT("Sign"), ESearchCase::IgnoreCase))
	{
		const FString Value = Args.TrimStartAndEnd();
		if (Value.Equals(TEXT("on"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("off"), ESearchCase::IgnoreCase))
		{
			SetSignSwitch(Value.Equals(TEXT("on"), ESearchCase::IgnoreCase), nullptr);
		}
		else if (!Value.IsEmpty())
		{
			OutLines.Add(TEXT("SeatBeltSign <on|off>"));
			return;
		}
		OutLines.Add(FString::Printf(TEXT("Seat belt sign switch %s; the sign is %s (it follows the switch in Ticket Check, Cruise and In-flight Events)."),
			Manifest.bSignSwitchOn ? TEXT("ON") : TEXT("OFF"), IsSeatBeltSignLit(this) ? TEXT("lit") : TEXT("off")));
		return;
	}

	// Commands that take "<Id|All>" (or "<Id> <SeatId>")
	FString IdArg = Args;
	FString SecondArg;
	Args.TrimStartAndEnd().Split(TEXT(" "), &IdArg, &SecondArg);
	if (SecondArg.IsEmpty())
	{
		IdArg = Args.TrimStartAndEnd();
	}

	TArray<APassengerCharacter*> Targets;
	if (IdArg.Equals(TEXT("All"), ESearchCase::IgnoreCase) || IdArg.IsEmpty())
	{
		for (APassengerCharacter* Passenger : Passengers)
		{
			if (Passenger && !Passenger->GetNetState().bRemoved)
			{
				Targets.Add(Passenger);
			}
		}
	}
	else if (APassengerCharacter* Passenger = FindPassenger(IdArg))
	{
		Targets.Add(Passenger);
	}
	if (Targets.Num() == 0)
	{
		OutLines.Add(FString::Printf(TEXT("no passenger '%s' (use P-01.. or All; PaxStatus lists them)."), *IdArg));
		return;
	}

	for (APassengerCharacter* Passenger : Targets)
	{
		const FPassengerNetState& State = Passenger->GetNetState();
		const FString Name = FString::Printf(TEXT("%s %s"), *State.PassengerId.ToString(), *State.ShortName);

		// Hands off first, so every command starts clean
		auto FreeFromHands = [this, Passenger]()
		{
			const FPassengerNetState& Now = Passenger->GetNetState();
			if (APawn* Leader = Now.LedBy)
			{
				SetCrewMode(Leader, static_cast<uint8>(TTMPaxManifestLocal::EPaxCarryMode::None));
				Passenger->StopFollow();
			}
			if (APawn* Carrier = Now.CarriedBy)
			{
				PlaceDown(Passenger, Carrier);
			}
		};

		if (Command.Equals(TEXT("Release"), ESearchCase::IgnoreCase))
		{
			const bool bWas = Passenger->IsReleased();
			ReleasePassenger(Passenger);
			OutLines.Add(FString::Printf(TEXT("%s %s."), *Name, bWas ? TEXT("was already released") : *FString::Printf(TEXT("released: %s"), *Passenger->DescribeGoal())));
		}
		else if (Command.Equals(TEXT("Aboard"), ESearchCase::IgnoreCase))
		{
			FreeFromHands();
			APassengerSeat* Own = APassengerSeat::FindById(this, State.AssignedSeat);
			const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
			if (!Own && !Volume)
			{
				OutLines.Add(FString::Printf(TEXT("%s: no seat %s and no ship interior volume to put them in."), *Name, *State.AssignedSeat.ToString()));
				continue;
			}
			if (!Passenger->IsReleased())
			{
				Passenger->Release(false, false);
			}
			Passenger->DebugPlaceAt(Own ? Own->GetStandLocation() + FVector(0.0f, 0.0f, 0.0f) : Volume->GetActorLocation());
			Passenger->ResumeOwnGoal(false);
			OutLines.Add(FString::Printf(TEXT("%s put aboard (%s)."), *Name, *Passenger->DescribeGoal()));
		}
		else if (Command.Equals(TEXT("Seat"), ESearchCase::IgnoreCase))
		{
			APassengerSeat* Seat = APassengerSeat::FindById(this, SecondArg.IsEmpty() ? State.AssignedSeat : FName(*SecondArg.TrimStartAndEnd()));
			if (!Seat)
			{
				OutLines.Add(FString::Printf(TEXT("%s: no seat '%s' in the level."), *Name, *SecondArg));
				continue;
			}
			if (!Seat->IsFree() && Seat->GetOccupant() != Passenger)
			{
				OutLines.Add(FString::Printf(TEXT("%s: seat %s is taken."), *Name, *Seat->GetSeatId().ToString()));
				continue;
			}
			FreeFromHands();
			if (!Passenger->IsReleased())
			{
				Passenger->Release(false, false);
			}
			Passenger->SitIn(Seat);
			OutLines.Add(FString::Printf(TEXT("%s seated in %s."), *Name, *Seat->GetSeatId().ToString()));
		}
		else if (Command.Equals(TEXT("Belt"), ESearchCase::IgnoreCase) || Command.Equals(TEXT("Unbelt"), ESearchCase::IgnoreCase))
		{
			const bool bBelt = Command.Equals(TEXT("Belt"), ESearchCase::IgnoreCase);
			if (!State.Seat)
			{
				OutLines.Add(FString::Printf(TEXT("%s is not seated."), *Name));
				continue;
			}
			SetPassengerBelted(Passenger, bBelt, nullptr);
			OutLines.Add(FString::Printf(TEXT("%s %s."), *Name, bBelt ? TEXT("belted") : TEXT("unbelted")));
		}
		else if (Command.Equals(TEXT("Stand"), ESearchCase::IgnoreCase))
		{
			FreeFromHands();
			if (Passenger->GetNetState().Seat)
			{
				Passenger->StandUp(false);
			}
			else
			{
				// Not seated: a recovery reset where they are (movement and collision back on, falling, standing still)
				Passenger->DebugPlaceAt(Passenger->GetActorLocation());
			}
			OutLines.Add(FString::Printf(TEXT("%s is standing (%s)."), *Name, *Passenger->DescribeGoal()));
		}
		else if (Command.Equals(TEXT("ToGate"), ESearchCase::IgnoreCase))
		{
			FreeFromHands();
			APassengerSpawnPoint* Point = nullptr;
			for (TActorIterator<APassengerSpawnPoint> It(GetWorld()); It; ++It)
			{
				if (!Point || It->QueueIndex < Point->QueueIndex)
				{
					Point = *It;
				}
			}
			if (!Point)
			{
				OutLines.Add(TEXT("no passenger spawn point in the level."));
				return;
			}
			Passenger->DebugPlaceAt(Point->GetActorLocation() + FVector(0.0f, 0.0f, 92.0f));
			OutLines.Add(FString::Printf(TEXT("%s is back at the gate (standing still)."), *Name));
		}
		else if (Command.Equals(TEXT("Tumble"), ESearchCase::IgnoreCase))
		{
			FreeFromHands();
			const FVector Side = Passenger->GetActorRightVector();
			if (Passenger->GetNetState().Seat)
			{
				Passenger->React(EPassengerReaction::Thrown, Side * Tuning.ThrownSpeedCmS + FVector(0.0f, 0.0f, Tuning.ThrownUpSpeedCmS));
			}
			else
			{
				Passenger->React(EPassengerReaction::KnockedDown, Side * Tuning.KnockdownSlideSpeedCmS + FVector(0.0f, 0.0f, 100.0f));
			}
			OutLines.Add(FString::Printf(TEXT("%s tumbles (no fee)."), *Name));
		}
		else if (Command.Equals(TEXT("Dawdle"), ESearchCase::IgnoreCase))
		{
			Passenger->ForceDawdle();
			OutLines.Add(FString::Printf(TEXT("%s: %s."), *Name, *Passenger->DescribeGoal()));
		}
		else if (Command.Equals(TEXT("Mood"), ESearchCase::IgnoreCase))
		{
			if (SecondArg.IsEmpty() || !SecondArg.TrimStartAndEnd().IsNumeric())
			{
				OutLines.Add(TEXT("PaxMood <Id|All> <0-100>"));
				return;
			}
			Passenger->SetMood(FCString::Atof(*SecondArg.TrimStartAndEnd()));
			OutLines.Add(FString::Printf(TEXT("%s: mood %d %s."), *Name, Passenger->GetNetState().Mood, *GetMoodBandName(Passenger->GetNetState().MoodBand)));
		}
		else if (Command.Equals(TEXT("Want"), ESearchCase::IgnoreCase))
		{
			const FString Kind = SecondArg.TrimStartAndEnd();
			EPassengerWant Want = EPassengerWant::None;
			if (Kind.Equals(TEXT("Drink"), ESearchCase::IgnoreCase)) { Want = EPassengerWant::Drink; }
			else if (Kind.Equals(TEXT("Calm"), ESearchCase::IgnoreCase)) { Want = EPassengerWant::Calm; }
			else if (Kind.Equals(TEXT("Stretch"), ESearchCase::IgnoreCase)) { Want = EPassengerWant::Stretch; }
			else if (!Kind.Equals(TEXT("None"), ESearchCase::IgnoreCase))
			{
				OutLines.Add(TEXT("PaxWant <Id|All> <Drink|Calm|Stretch|None> (CheckCrate: PaxFret)"));
				return;
			}
			if (Want == EPassengerWant::Stretch && !Passenger->IsBelted())
			{
				OutLines.Add(FString::Printf(TEXT("%s: Stretch needs them belted in a seat (PaxSeat, PaxBelt first)."), *Name));
				continue;
			}
			Passenger->SetWant(EPassengerWant::None, TEXT("debug"));
			Passenger->SetWant(Want, TEXT("debug"));
			OutLines.Add(FString::Printf(TEXT("%s wants: %s (ignored after %.0f s)."), *Name, Want == EPassengerWant::None ? TEXT("nothing") : *GetWantName(Want),
				Tuning.WantIgnoredSeconds));
		}
		else if (Command.Equals(TEXT("Fret"), ESearchCase::IgnoreCase))
		{
			// Stage 14c: PaxFret <Id>: the CheckCrate want now (no cooldown); the usual rules still refuse (see the log)
			if (State.FreightId.IsNone())
			{
				OutLines.Add(FString::Printf(TEXT("%s has no freight (PaxOwnCrate %s C-03 first)."), *Name, *State.PassengerId.ToString()));
				continue;
			}
			const UCargoManifestComponent* FretCargo = UCargoManifestComponent::Get(this);
			const FString FretNoun = UCargoManifestComponent::GetOwnedItemNoun(FretCargo ? FretCargo->FindEntry(State.FreightId) : nullptr);
			const bool bOpened = Passenger->OpenCheckCrateWant(TEXT("debug"), true, *FString::Printf(TEXT("Is my %s all right back there?"), *FretNoun));
			OutLines.Add(bOpened
				? FString::Printf(TEXT("%s wants to know %s is all right (walks to it after %.0f s ignored with the sign off)."), *Name,
					*State.FreightId.ToString(), Tuning.FreightIgnoreSeconds)
				: FString::Printf(TEXT("%s: refused (needs flight after lift-off, %s aboard, no open CheckCrate or Calm want, not Furious, not led, carried or outside; see the log)."),
					*Name, *State.FreightId.ToString()));
		}
		else if (Command.Equals(TEXT("OwnCrate"), ESearchCase::IgnoreCase))
		{
			// Stage 14c: PaxOwnCrate <Id> <CrateId|None>: the freight link for this run (the label and manifest name follow)
			const FString CrateArg = SecondArg.TrimStartAndEnd();
			if (CrateArg.IsEmpty())
			{
				OutLines.Add(TEXT("PaxOwnCrate <Id> <CrateId|None>"));
				return;
			}
			const FName NewId = CrateArg.Equals(TEXT("None"), ESearchCase::IgnoreCase) ? NAME_None : FName(*CrateArg.ToUpper());
			UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(this);
			const FCargoManifestEntry* CrateEntry = (Cargo && !NewId.IsNone()) ? Cargo->FindEntry(NewId) : nullptr;
			if (!NewId.IsNone() && (!CrateEntry || UCargoManifestComponent::IsLuggageEntry(*CrateEntry)))
			{
				OutLines.Add(FString::Printf(TEXT("%s: %s is not a crate on this run's cargo manifest."), *Name, *NewId.ToString()));
				continue;
			}
			const FName OldId = State.FreightId;
			if (Cargo && !OldId.IsNone())
			{
				Cargo->SetFreightOwnerName(OldId, FString());
			}
			Passenger->SetFreightId(NewId);
			if (Cargo && !NewId.IsNone())
			{
				Cargo->SetFreightOwnerName(NewId, State.ShortName);
			}
			OutLines.Add(FString::Printf(TEXT("%s now travels with %s."), *Name, NewId.IsNone() ? TEXT("no freight") : *NewId.ToString()));
		}
		else if (Command.Equals(TEXT("Furious"), ESearchCase::IgnoreCase))
		{
			Passenger->DebugMakeFurious();
			OutLines.Add(FString::Printf(TEXT("%s is Furious (mood %d)%s."), *Name, Passenger->GetNetState().Mood,
				Passenger->IsBelted() ? TEXT("; belted, so they stay put (PaxUnbelt to let them march)") : TEXT("")));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("unknown command Pax%s."), *Command));
			return;
		}
	}
	RebuildEntries();
}

#undef LOCTEXT_NAMESPACE
