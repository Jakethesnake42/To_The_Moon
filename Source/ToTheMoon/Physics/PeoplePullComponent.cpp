// Copyright Epic Games, Inc. All Rights Reserved.

#include "Physics/PeoplePullComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/ShipInteriorVolume.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaMovement.h"
#include "Physics/LifeRing.h"
#include "Flight/CockpitDoor.h"
#include "Passengers/PassengerCharacter.h"
#include "Physics/CrewBodyBridge.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerTypes.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "AIController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

#include "Vitals/CrewVitalsComponent.h"
namespace TTMPeoplePullLocal
{
	/** In the hold for the path: in the airlock room box, or this close to the rear door's plane (either side) and within
	 *  PeoplePullHatchwayLateralCm of its centre (the hatchway itself, a step outside before the float starts). */
	constexpr float PeoplePullHatchwayInsideCm = 150.0f;
	constexpr float PeoplePullHatchwayOutsideCm = 400.0f;
	constexpr float PeoplePullHatchwayLateralCm = 300.0f;

	/** A passenger outside is back in once their centre is this far inside the rear door's plane (cm). */
	constexpr float PeoplePullReturnDepthCm = -30.0f;

	/** A passenger outside who moves further than this in one tick was teleported (the tug, a debug command), not
	 *  rescued: let go without OnPersonReturned (cm). */
	constexpr float PeoplePullTeleportCm = 400.0f;

	/** The life ring's hold on an outside passenger: they hang this far from it (cm), pulled in at this gain (1/s) up to
	 *  this catch-up speed (cm/s) on top of the ring's own speed, and never faster than PeoplePullHeldMaxSpeedCmS. */
	constexpr float PeoplePullHeldLeashCm = 90.0f;
	constexpr float PeoplePullHeldGain = 3.0f;
	constexpr float PeoplePullHeldCatchUpCmS = 300.0f;
	constexpr float PeoplePullHeldMaxSpeedCmS = 600.0f;

	/** The up part of the throw out of a seat (cm/s). */
	constexpr float PeoplePullSeatThrowUpCmS = 150.0f;

	/** The knock-down slide after the burst (cm/s along the path). */
	constexpr float PeoplePullKnockSlideCmS = 100.0f;

	/** After the burst: closer than this to the rear door's plane (cm), the tumble gets no slide along the path (that
	 *  would carry them out of the door after the burst; C4 retest). */
	constexpr float PeoplePullTumbleDoorClearCm = 400.0f;

	/** After the burst, people who stayed aboard within this of the rear door's plane (cm) are watched for
	 *  PeoplePullAfterWatchSeconds: one who slides out on what is left of their speed is ejected like the burst's own. */
	constexpr float PeoplePullAfterWatchDepthCm = 800.0f;
	constexpr double PeoplePullAfterWatchSeconds = 3.0;

	/** A tiny hash for the ejection spread (the same on every machine). */
	uint32 PeoplePullHash(uint32 A, uint32 B)
	{
		uint32 H = A * 0x9E3779B1u ^ (B + 0x7F4A7C15u + (A << 6) + (A >> 2));
		H ^= H >> 16;
		H *= 0x85EBCA6Bu;
		H ^= H >> 13;
		H *= 0xC2B2AE35u;
		H ^= H >> 16;
		return H;
	}

	/** -1..1 from a hash's 16 bits. */
	float PeoplePullUnit(uint32 Bits)
	{
		return static_cast<float>(Bits & 0xFFFFu) / 32767.5f - 1.0f;
	}

	FString PeoplePullName(const APawn* Person)
	{
		if (const APassengerCharacter* Passenger = Cast<APassengerCharacter>(Person))
		{
			return Passenger->GetNetState().DisplayName;
		}
		return UCrewVitalsComponent::GetCrewNameFor(Person);
	}

	const TCHAR* PeoplePullSourceName(ETTMPullSource Source)
	{
		switch (Source)
		{
		case ETTMPullSource::Blowout:	return TEXT("Blowout");
		case ETTMPullSource::Pop:		return TEXT("Pop");
		case ETTMPullSource::Lever:		return TEXT("Lever");
		case ETTMPullSource::Interlock:	return TEXT("Interlock");
		default:						return TEXT("None");
		}
	}

	UToTheMoonCharacterMovementComponent* PeoplePullMove(const APawn* Person)
	{
		const ACharacter* Character = Cast<ACharacter>(Person);
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}
}

UPeoplePullComponent::UPeoplePullComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;	// server, only while a burst runs or someone is outside
	SetIsReplicatedByDefault(true);
}

void UPeoplePullComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UPeoplePullComponent, PullState);
}

void UPeoplePullComponent::BeginPlay()
{
	Super::BeginPlay();
	Tuning.BurstSeconds = FMath::Max(Tuning.BurstSeconds, 0.5f);
}

UPeoplePullComponent* UPeoplePullComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UPeoplePullComponent>() : nullptr;
}

void UPeoplePullComponent::OnRep_PullState()
{
}

double UPeoplePullComponent::GetServerTimeNow() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

bool UPeoplePullComponent::IsPullActive() const
{
	return PullState.IsBurstRunningAt(GetServerTimeNow());
}

bool UPeoplePullComponent::IsPullActiveNow(const UObject* WorldContextObject)
{
	const UPeoplePullComponent* Pull = Get(WorldContextObject);
	return Pull && Pull->IsPullActive();
}

bool UPeoplePullComponent::IsSettlingNow(const FVector& Location) const
{
	FVector Direction;
	return PullState.IsSettlingAt(GetServerTimeNow(), Tuning.PullSettleSeconds) && GetPullDirection(Location, Direction);
}

// ---------------------------------------------------------------------------------------------------------------------
// The flow path (any side)

bool UPeoplePullComponent::GetRearDoorFrame(FVector& OutCentre, FVector& OutOutward) const
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this);
	if (!Airlock)
	{
		return false;
	}
	Airlock->GetHatchPlane(OutCentre, OutOutward);
	OutOutward = OutOutward.GetSafeNormal();
	return !OutOutward.IsNearlyZero();
}

bool UPeoplePullComponent::GetRearDoorDepth(const FVector& Location, float& OutDepthCm) const
{
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this);
	if (!Airlock)
	{
		return false;
	}
	FVector Hatch, Out;
	Airlock->GetHatchPlane(Hatch, Out);
	Out = Out.GetSafeNormal();
	if (Out.IsNearlyZero())
	{
		return false;
	}
	OutDepthCm = static_cast<float>(FVector::DotProduct(Location - Hatch, Out));
	return true;
}

const AActor* UPeoplePullComponent::GetCockpitDoor() const
{
	if (!CachedCockpitDoor.IsValid() && !bCockpitDoorSearched)
	{
		bCockpitDoorSearched = true;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ACockpitDoor> It(World); It; ++It)
			{
				CachedCockpitDoor = *It;
				break;
			}
		}
	}
	return CachedCockpitDoor.Get();
}

bool UPeoplePullComponent::GetPullDirection(const FVector& Location, FVector& OutDirection) const
{
	using namespace TTMPeoplePullLocal;
	OutDirection = FVector::ZeroVector;
	const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this);
	if (!Airlock)
	{
		return false;
	}
	FVector Hatch, Out;
	Airlock->GetHatchPlane(Hatch, Out);
	Out = Out.GetSafeNormal();
	if (Out.IsNearlyZero())
	{
		return false;
	}
	const FVector FromHatch = Location - Hatch;
	const float Depth = static_cast<float>(FVector::DotProduct(FromHatch, Out));
	const float Lateral = static_cast<float>((FromHatch - Out * Depth).Size());
	const float Aim = Tuning.AimPastDoorCm;

	FVector Target;
	const bool bInHatchway = Depth > -PeoplePullHatchwayInsideCm && Depth < PeoplePullHatchwayOutsideCm && Lateral < PeoplePullHatchwayLateralCm;
	if (Airlock->ContainsPoint(Location) || bInHatchway)
	{
		// The hold: out through the rear door
		Target = Hatch + Out * Aim;
	}
	else
	{
		const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(this);
		if (!Interior || !Interior->ContainsPoint(Location) || PullState.bInnerDoorSealed)
		{
			return false;	// outside the ship, or the cabin behind a sealed inner door
		}
		const FVector Inner = Airlock->GetInnerDoorCentre();
		Target = Inner + Out * Aim;
		if (const ACockpitDoor* Cockpit = Cast<ACockpitDoor>(GetCockpitDoor()))
		{
			const FVector CockpitCentre = Cockpit->GetActorLocation();
			const float CockpitDepth = static_cast<float>(FVector::DotProduct(CockpitCentre - Hatch, Out));
			if (Depth < CockpitDepth)
			{
				// The cockpit: on the path only while its door is open
				if (Cockpit->IsFullyShut())
				{
					return false;
				}
				Target = CockpitCentre + Out * Aim;
			}
		}
	}
	FVector To = Target - Location;
	To.Z = 0.0;
	OutDirection = To.GetSafeNormal();
	return !OutDirection.IsNearlyZero();
}

FVector UPeoplePullComponent::ComputeEjectDrift(uint32 Seed) const
{
	FVector Hatch = FVector::ZeroVector;
	FVector Out;
	if (const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this))
	{
		Airlock->GetHatchPlane(Hatch, Out);
	}
	return ComputeEjectDrift(Seed, Hatch);
}

FVector UPeoplePullComponent::ComputeEjectDrift(uint32 Seed, const FVector& CrossingLocation) const
{
	using namespace TTMPeoplePullLocal;
	FVector Out = FVector::ForwardVector;
	FVector Hatch = CrossingLocation;
	if (const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this))
	{
		Airlock->GetHatchPlane(Hatch, Out);
		Out = Out.GetSafeNormal();
		if (Out.IsNearlyZero())
		{
			Out = FVector::ForwardVector;
		}
	}
	// The doorway's own frame: across it (horizontal) and up it
	FVector Across = FVector::CrossProduct(FVector::UpVector, Out).GetSafeNormal();
	if (Across.IsNearlyZero())
	{
		Across = FVector::RightVector;
	}
	const FVector Up = FVector::CrossProduct(Out, Across).GetSafeNormal();
	const float OffsetCm = static_cast<float>(FVector::DotProduct(CrossingLocation - Hatch, Across));

	const uint32 H = PeoplePullHash(Seed, PullState.Serial);
	const float YawUnit = PeoplePullUnit(H);
	const float PitchUnit = PeoplePullUnit(H >> 16);
	// Off the centre line: toward their own side (a random amount of the spread) plus the fan; on it: the seed's side.
	// Blended across the centre band, so a few cm of difference between the client's and the server's crossing never
	// flips the side (no correction)
	const float SeedYawDeg = YawUnit * Tuning.EjectSpreadDeg;
	const float OwnSideYawDeg = FMath::Sign(OffsetCm) * (FMath::Abs(YawUnit) * Tuning.EjectSpreadDeg + FMath::Abs(OffsetCm) * 0.01f * Tuning.EjectFanDegPerMetre);
	const float SideWeight = Tuning.EjectCentreBandCm > 0.0f ? FMath::Clamp(FMath::Abs(OffsetCm) / Tuning.EjectCentreBandCm, 0.0f, 1.0f) : 1.0f;
	const float YawDeg = FMath::Clamp(FMath::Lerp(SeedYawDeg, OwnSideYawDeg, SideWeight), -60.0f, 60.0f);
	const float PitchDeg = PitchUnit * Tuning.EjectPitchSpreadDeg;
	const float YawRad = FMath::DegreesToRadians(YawDeg);
	const float PitchRad = FMath::DegreesToRadians(PitchDeg);
	const FVector Flat = Out * FMath::Cos(YawRad) + Across * FMath::Sin(YawRad);
	const FVector Dir = Flat * FMath::Cos(PitchRad) + Up * FMath::Sin(PitchRad);
	return Dir.GetSafeNormal() * Tuning.EjectDriftCmS;
}

uint32 UPeoplePullComponent::GetPersonSeed(const APawn* Person)
{
	if (const APlayerState* State = Person ? Person->GetPlayerState() : nullptr)
	{
		return static_cast<uint32>(State->GetPlayerId()) + 1u;
	}
	// Passengers are only ever moved by the server: any stable number will do
	return Person ? GetTypeHash(Person->GetFName()) : 0u;
}

bool UPeoplePullComponent::IsAnchored(const APawn* Person)
{
	const ACharacter* Character = Cast<ACharacter>(Person);
	if (!Character)
	{
		return false;
	}
	if (Cast<APassengerCharacter>(Character))
	{
		return IsPassengerAnchoredServer(Character);
	}
	const UToTheMoonCharacterMovementComponent* Move = TTMPeoplePullLocal::PeoplePullMove(Character);
	if (!Move || UToTheMoonCharacterMovementComponent::IsSeatAnchored(Character) || Move->IsAnchoredToHandle())
	{
		return true;	// strapped into any APilotSeat (pilot, copilot, crew jump seats, docking station), or on a grab handle
	}
	const UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Character);
	return Tether && Tether->IsClipped();
}

bool UPeoplePullComponent::IsPassengerAnchoredServer(const APawn* Person)
{
	const APassengerCharacter* Passenger = Cast<APassengerCharacter>(Person);
	if (!Passenger)
	{
		return false;
	}
	const FPassengerNetState& State = Passenger->GetNetState();
	if (State.bRemoved || Passenger->IsBelted() || Passenger->IsStowawayHidden())
	{
		return true;	// a hidden stowaway (stage 8) counts as anchored: it is never pulled or ejected
	}
	// Led or carried by someone anchored (the spec's "Should": a handle holder keeps hold of the passenger they lead)
	const APawn* Holder = State.CarriedBy ? State.CarriedBy.Get() : State.LedBy.Get();
	if (Holder && !Cast<APassengerCharacter>(Holder) && IsAnchored(Holder))
	{
		return true;
	}
	return false;
}

uint8 UPeoplePullComponent::GetNpcMoveFlags(const ACharacter* Character) const
{
	if (!Character || IsPassengerOutside(Character) || IsPassengerAnchoredServer(Character))
	{
		return 0;
	}
	if (IsPullActive())
	{
		return TTMPeopleMoveFlag::Pull;
	}
	return IsSettlingNow(Character->GetActorLocation()) ? TTMPeopleMoveFlag::Settle : 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: the burst

void UPeoplePullComponent::StartPull(ETTMPullSource Source, bool bInnerDoorSealed)
{
	using namespace TTMPeoplePullLocal;
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Source == ETTMPullSource::None)
	{
		return;
	}
	if (bServerBurstOpen)
	{
		FinishBurst();	// a burst on top of a burst: the first one ends here
	}
	PullState.Source = Source;
	PullState.ServerStartTime = GetServerTimeNow();
	PullState.bInnerDoorSealed = bInnerDoorSealed;
	PullState.bActive = true;
	PullState.BurstSeconds = FMath::Max(Tuning.BurstSeconds, 0.5f);
	++PullState.Serial;
	Owner->ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] Burst %d (%s) for %.1f s, inner door %s."), PullState.Serial, PeoplePullSourceName(Source),
		PullState.BurstSeconds, bInnerDoorSealed ? TEXT("SEALED: the hold only") : TEXT("open: hold and cabin"));
	BeginBurst();
	SetComponentTickEnabled(true);
}

void UPeoplePullComponent::BeginBurst()
{
	using namespace TTMPeoplePullLocal;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	bServerBurstOpen = true;
	Tracks.Reset();
	AfterTracks.Reset();	// a new burst tracks everyone again
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);

	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* Character = *It;
		if (!IsValid(Character) || Character->IsHidden())
		{
			continue;
		}
		APassengerCharacter* Passenger = Cast<APassengerCharacter>(Character);
		// Crew, possessed or not (a dead crew member's body is pulled and tracked like any crew member)
		const bool bCrew = !Passenger && TTMCrewBody::IsCrewPawn(Character);
		if (!Passenger && !bCrew)
		{
			continue;
		}
		// Stage 8: a hidden stowaway (in the cubicle, or wedged in the rack among the bags: only its mesh is hidden) is
		// never pulled until it is found
		if (Passenger && (Passenger->GetNetState().bRemoved || IsPassengerOutside(Passenger) || Passenger->IsStowawayHidden()))
		{
			continue;
		}
		FPullTrack& Track = Tracks.AddDefaulted_GetRef();
		Track.Person = Character;
		Track.bPassenger = Passenger != nullptr;
		Track.Start = Track.Last = Character->GetActorLocation();
		GetRearDoorDepth(Track.Start, Track.StartDepthCm);
		Track.LastDepthCm = Track.StartDepthCm;

		FVector Direction;
		const bool bOnPath = GetPullDirection(Track.Start, Direction);
		if (bCrew)
		{
			// A crew member who is pulled lets go of their passenger (led: slips out of the hand; carried: dropped)
			if (bOnPath && Manifest && !IsAnchored(Character))
			{
				for (TActorIterator<APassengerCharacter> PaxIt(World); PaxIt; ++PaxIt)
				{
					APassengerCharacter* Held = *PaxIt;
					if (!IsValid(Held))
					{
						continue;
					}
					const FPassengerNetState& HeldState = Held->GetNetState();
					if (HeldState.LedBy == Character)
					{
						UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s slips out of %s's hand."), *PeoplePullName(Held), *PeoplePullName(Character));
						Manifest->ReleaseLead(Held, true);
					}
					else if (HeldState.CarriedBy == Character)
					{
						if (APlayerController* CarrierPC = Cast<APlayerController>(Character->GetController()))
						{
							UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s drops %s."), *PeoplePullName(Character), *PeoplePullName(Held));
							Manifest->HandlePassengerAction(CarrierPC, Held, EPassengerHandAction::PutDown);
						}
					}
				}
			}
			continue;
		}

		// Passengers: through the rear door's pawn wall for the burst
		SetPawnWallIgnored(Character, true);
		const FPassengerNetState& State = Passenger->GetNetState();
		if (bOnPath && State.Seat && !Passenger->IsBelted() && !State.CarriedBy)
		{
			// Seated, unbelted: out of the seat
			const FVector Throw = Direction * Tuning.SeatThrowSpeedCmS + FVector(0.0f, 0.0f, PeoplePullSeatThrowUpCmS);
			UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s is thrown out of the seat."), *PeoplePullName(Passenger));
			Passenger->React(EPassengerReaction::Thrown, Throw);
		}
	}
}

void UPeoplePullComponent::TickBurst()
{
	using namespace TTMPeoplePullLocal;
	for (FPullTrack& Track : Tracks)
	{
		APawn* Person = Track.Person.Get();
		if (!Person || Track.bEjected)
		{
			continue;
		}
		const FVector Now = Person->GetActorLocation();
		Track.TravelledCm += static_cast<float>(FVector::Dist(Now, Track.Last));
		Track.Last = Now;
		float Depth = 0.0f;
		if (!GetRearDoorDepth(Now, Depth))
		{
			continue;
		}
		FVector Direction;
		if (!Track.bPulled && GetPullDirection(Now, Direction) && !IsAnchored(Person))
		{
			Track.bPulled = true;
		}
		const bool bCrossed = Track.LastDepthCm <= 0.0f && Depth > 0.0f;
		Track.LastDepthCm = Depth;
		if (bCrossed)
		{
			EjectTrack(Track, TEXT(""));
		}
	}
}

void UPeoplePullComponent::EjectTrack(FPullTrack& Track, const TCHAR* When)
{
	using namespace TTMPeoplePullLocal;
	APawn* Person = Track.Person.Get();
	if (!Person || Track.bEjected)
	{
		return;
	}
	Track.bEjected = true;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s is out of the rear door (%s)%s, %.0f cm travelled in %.1f s."), *PeoplePullName(Person),
		PeoplePullSourceName(PullState.Source), When, Track.TravelledCm, static_cast<float>(GetServerTimeNow() - PullState.ServerStartTime));
	if (Track.bPassenger)
	{
		StartOutsideDrift(Person, PullState.Source);
	}
	OnPersonEjected.Broadcast(Person, PullState.Source);
}

void UPeoplePullComponent::TickAfterBurst()
{
	using namespace TTMPeoplePullLocal;
	const bool bExpired = GetServerTimeNow() > AfterWatchUntil;
	for (int32 Index = AfterTracks.Num() - 1; Index >= 0; --Index)
	{
		FPullTrack& Track = AfterTracks[Index];
		APawn* Person = Track.Person.Get();
		float Depth = 0.0f;
		if (!Person || !GetRearDoorDepth(Person->GetActorLocation(), Depth))
		{
			AfterTracks.RemoveAtSwap(Index);
			continue;
		}
		const FVector Now = Person->GetActorLocation();
		Track.TravelledCm += static_cast<float>(FVector::Dist(Now, Track.Last));
		Track.Last = Now;
		const bool bCrossed = Track.LastDepthCm <= 0.0f && Depth > 0.0f;
		Track.LastDepthCm = Depth;
		if (bCrossed && !IsAnchored(Person) && !(Track.bPassenger && IsPassengerOutside(Person)))
		{
			// A lagged owner's last Pull moves arrive after this clock's end: still the burst (their 3 s, their clock)
			const UToTheMoonCharacterMovementComponent* Move = PeoplePullMove(Person);
			const bool bStillPulled = Move && (Move->PeopleMoveFlags & TTMPeopleMoveFlag::Pull) != 0;
			EjectTrack(Track, bStillPulled ? TEXT(" at the end of their burst (late moves)") : TEXT(" sliding on after the burst"));
			AfterTracks.RemoveAtSwap(Index);
		}
		else if (bExpired)
		{
			AfterTracks.RemoveAtSwap(Index);
		}
	}
}

void UPeoplePullComponent::FinishBurst()
{
	using namespace TTMPeoplePullLocal;
	bServerBurstOpen = false;
	int32 Out = 0;
	int32 Tumbled = 0;
	for (FPullTrack& Track : Tracks)
	{
		APawn* Person = Track.Person.Get();
		if (!Person)
		{
			continue;
		}
		const FVector Now = Person->GetActorLocation();
		Track.TravelledCm += static_cast<float>(FVector::Dist(Now, Track.Last));
		if (Track.bEjected)
		{
			++Out;
			continue;
		}
		ACharacter* Character = Cast<ACharacter>(Person);
		if (Track.bPassenger && Character && !IsPassengerOutside(Person))
		{
			SetPawnWallIgnored(Character, false);
		}
		UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s stays aboard: %.0f cm travelled (from %.0f cm to %.0f cm inside the rear door)%s."),
			*PeoplePullName(Person), Track.TravelledCm, -Track.StartDepthCm, -Track.LastDepthCm, Track.bPulled ? TEXT("") : TEXT(", anchored or off the path"));
		if (!Track.bPulled || IsAnchored(Person))
		{
			continue;
		}
		// Near the door: watched for a while (what is left of their speed may still carry them out: then they are ejected
		// like the burst's own, never silently)
		float Depth = Track.LastDepthCm;
		GetRearDoorDepth(Now, Depth);
		Track.LastDepthCm = Depth;
		if (Depth > -PeoplePullAfterWatchDepthCm)
		{
			FPullTrack& Watch = AfterTracks.Add_GetRef(Track);
			Watch.Last = Now;
		}
		// Still aboard after a pull: the tumble where they are. Not along the path by the door: that slide carried people
		// out of it after the burst (C4 retest)
		FVector Direction;
		if (Depth > -PeoplePullTumbleDoorClearCm || !GetPullDirection(Now, Direction))
		{
			Direction = FVector::ZeroVector;
		}
		if (APassengerCharacter* Passenger = Cast<APassengerCharacter>(Person))
		{
			if (!Passenger->GetNetState().Seat && !Passenger->GetNetState().CarriedBy)
			{
				Passenger->React(EPassengerReaction::KnockedDown, Direction * PeoplePullKnockSlideCmS);
				++Tumbled;
			}
		}
		else if (UToTheMoonCharacterMovementComponent* Move = PeoplePullMove(Person))
		{
			// By the door the crew get no stumble shove at all: their own move brakes them (a late shove from the server
			// could land after they slid out)
			if (!Move->IsOutside() && Move->MovementMode != MOVE_None && !Direction.IsNearlyZero())
			{
				Move->ShoveCharacter(Direction * Tuning.CrewStumbleSpeedCmS, TEXT("people pull tumble"));
				++Tumbled;
			}
		}
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] Burst %d over: %d out, %d tumbled, %d tracked, %d watched by the door."), PullState.Serial, Out,
		Tumbled, Tracks.Num(), AfterTracks.Num());
	Tracks.Reset();
	AfterWatchUntil = GetServerTimeNow() + PeoplePullAfterWatchSeconds;
}

void UPeoplePullComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		SetComponentTickEnabled(false);
		return;
	}
	if (bServerBurstOpen)
	{
		TickBurst();
		if (!IsPullActive())
		{
			FinishBurst();
		}
	}
	else if (AfterTracks.Num() > 0)
	{
		TickAfterBurst();
	}
	TickOutside(DeltaTime);
	if (!bServerBurstOpen && Outside.Num() == 0 && AfterTracks.Num() == 0)
	{
		SetComponentTickEnabled(false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Server: passengers outside

UPeoplePullComponent::FOutsideTrack* UPeoplePullComponent::FindOutside(const APawn* Passenger)
{
	return Outside.FindByPredicate([Passenger](const FOutsideTrack& Track) { return Track.Person.Get() == Passenger; });
}

const UPeoplePullComponent::FOutsideTrack* UPeoplePullComponent::FindOutside(const APawn* Passenger) const
{
	return Outside.FindByPredicate([Passenger](const FOutsideTrack& Track) { return Track.Person.Get() == Passenger; });
}

bool UPeoplePullComponent::IsPassengerOutside(const APawn* Passenger) const
{
	return Passenger && FindOutside(Passenger) != nullptr;
}

AActor* UPeoplePullComponent::GetPassengerHolder(const APawn* Passenger) const
{
	const FOutsideTrack* Track = FindOutside(Passenger);
	return Track ? Track->Holder.Get() : nullptr;
}

void UPeoplePullComponent::GetOutsidePassengers(TArray<APawn*>& OutPassengers) const
{
	OutPassengers.Reset();
	for (const FOutsideTrack& Track : Outside)
	{
		if (APawn* Person = Track.Person.Get())
		{
			OutPassengers.Add(Person);
		}
	}
}

void UPeoplePullComponent::StartOutsideDrift(APawn* Passenger, ETTMPullSource Source)
{
	using namespace TTMPeoplePullLocal;
	AActor* Owner = GetOwner();
	ACharacter* Character = Cast<ACharacter>(Passenger);
	UToTheMoonCharacterMovementComponent* Move = PeoplePullMove(Passenger);
	if (!Owner || !Owner->HasAuthority() || !Character || !Move || TTMCrewBody::IsCrewPawn(Character) || IsPassengerOutside(Passenger))
	{
		return;
	}
	FOutsideTrack& Track = Outside.AddDefaulted_GetRef();
	Track.Person = Passenger;
	Track.DriftVelocity = ComputeEjectDrift(GetPersonSeed(Passenger), Passenger->GetActorLocation());
	const uint32 SpinBits = PeoplePullHash(GetPersonSeed(Passenger), 0x51u);
	Track.SpinDegS = Tuning.EjectSpinDegS * ((SpinBits & 1u) ? 1.0f : -1.0f);
	Track.LastLocation = Passenger->GetActorLocation();
	Track.Since = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// Out of anyone's hands, their own walking stopped, flying (no gravity) on the drift
	if (AController* Controller = Passenger->GetController())
	{
		Controller->StopMovement();
	}
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	Move->SetNpcOutsideDrift(true, Track.DriftVelocity, Track.SpinDegS);
	SetPawnWallIgnored(Character, true);
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s drifts outside (%s) at %.0f cm/s, spin %.0f deg/s."), *PeoplePullName(Passenger),
		PeoplePullSourceName(Source), Track.DriftVelocity.Size(), Track.SpinDegS);
	SetComponentTickEnabled(true);
}

void UPeoplePullComponent::EndOutsideMotion(APawn* Passenger)
{
	ACharacter* Character = Cast<ACharacter>(Passenger);
	if (UToTheMoonCharacterMovementComponent* Move = TTMPeoplePullLocal::PeoplePullMove(Passenger))
	{
		Move->SetNpcOutsideDrift(false);
		if (Move->MovementMode == MOVE_Flying)
		{
			Move->SetMovementMode(MOVE_Falling);
		}
	}
	if (Character && !bServerBurstOpen)
	{
		SetPawnWallIgnored(Character, false);
	}
}

void UPeoplePullComponent::ReleaseOutsidePassenger(APawn* Passenger, const TCHAR* Why)
{
	const int32 Index = Outside.IndexOfByPredicate([Passenger](const FOutsideTrack& Track) { return Track.Person.Get() == Passenger; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	Outside.RemoveAtSwap(Index);
	EndOutsideMotion(Passenger);
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s is no longer moved outside (%s)."), *TTMPeoplePullLocal::PeoplePullName(Passenger), Why ? Why : TEXT("released"));
}

void UPeoplePullComponent::SetPassengerHeldBy(APawn* Passenger, AActor* Holder)
{
	FOutsideTrack* Track = FindOutside(Passenger);
	if (!Track || Track->Holder.Get() == Holder)
	{
		return;
	}
	Track->Holder = Holder;
	UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s %s."), *TTMPeoplePullLocal::PeoplePullName(Passenger),
		Holder ? *FString::Printf(TEXT("grabs %s"), *GetNameSafe(Holder)) : TEXT("lets go and drifts"));
}

void UPeoplePullComponent::TickOutside(float DeltaSeconds)
{
	using namespace TTMPeoplePullLocal;
	for (int32 Index = Outside.Num() - 1; Index >= 0; --Index)
	{
		FOutsideTrack& Track = Outside[Index];
		APawn* Person = Track.Person.Get();
		UToTheMoonCharacterMovementComponent* Move = PeoplePullMove(Person);
		const APassengerCharacter* Passenger = Cast<APassengerCharacter>(Person);
		if (!Person || !Move || (Passenger && Passenger->GetNetState().bRemoved) || Person->IsHidden())
		{
			if (Person)
			{
				EndOutsideMotion(Person);
			}
			Outside.RemoveAtSwap(Index);
			continue;
		}
		const FVector Location = Person->GetActorLocation();
		const float Moved = static_cast<float>(FVector::Dist(Location, Track.LastLocation));
		Track.LastLocation = Location;
		if (Moved > PeoplePullTeleportCm)
		{
			// The tug or a debug command moved them: not a rescue
			UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s jumped %.0f cm (a teleport): no longer moved outside."), *PeoplePullName(Person), Moved);
			Outside.RemoveAtSwap(Index);
			EndOutsideMotion(Person);
			continue;
		}
		float Depth = 0.0f;
		const bool bHasDepth = GetRearDoorDepth(Location, Depth);
		if (bHasDepth && Depth > 0.0f)
		{
			Track.bLeftDoor = true;
		}
		const AEvaAirlock* Airlock = UEvaWorldSubsystem::GetAirlock(this);
		if (bHasDepth && Track.bLeftDoor && Depth < PeoplePullReturnDepthCm && Airlock && Airlock->ContainsPoint(Location))
		{
			// Back in through the rear door: rescued (gameplay sets them down and dazes them)
			UE_LOG(LogCargoPhysics, Log, TEXT("[Pull] %s is back inside the rear door after %.1f s."), *PeoplePullName(Person),
				static_cast<float>((GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) - Track.Since));
			Outside.RemoveAtSwap(Index);
			EndOutsideMotion(Person);
			OnPersonReturned.Broadcast(Person);
			continue;
		}

		// The motion: the drift, or hanging on the life ring
		FVector Velocity = Track.DriftVelocity;
		if (const AActor* Holder = Track.Holder.Get())
		{
			const FVector HolderVelocity = Holder->GetVelocity();
			const FVector ToHolder = Holder->GetActorLocation() - Location;
			const float Distance = static_cast<float>(ToHolder.Size());
			Velocity = HolderVelocity;
			if (Distance > PeoplePullHeldLeashCm)
			{
				Velocity += ToHolder / Distance * FMath::Min((Distance - PeoplePullHeldLeashCm) * PeoplePullHeldGain, PeoplePullHeldCatchUpCmS);
			}
			Velocity = Velocity.GetClampedToMaxSize(PeoplePullHeldMaxSpeedCmS);
		}
		// Coming back in at the door: centred onto its axis so the capsule clears the sill and the frame
		FEvaMovementSim::ApplyDoorFunnel(this, Location, Velocity, DeltaSeconds, true);
		if (Move->MovementMode != MOVE_Flying)
		{
			Move->SetMovementMode(MOVE_Flying);
		}
		Move->SetNpcOutsideDrift(true, Velocity, Track.Holder.IsValid() ? 0.0f : Track.SpinDegS);
	}
}

void UPeoplePullComponent::ServerResetForMission()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	// Burst closed first, so ending the outside motion below also puts the pawn wall back
	bServerBurstOpen = false;
	TArray<FOutsideTrack> Old = MoveTemp(Outside);
	Outside.Reset();
	for (const FOutsideTrack& Track : Old)
	{
		if (APawn* Person = Track.Person.Get())
		{
			EndOutsideMotion(Person);
		}
	}
	// A burst cut off by the reset: the passengers it let through the rear door's pawn wall are blocked again (FinishBurst
	// would have done it). Their move flags follow the pull state (off below), and the outside drift ended above.
	for (const FPullTrack& Track : Tracks)
	{
		ACharacter* Character = Cast<ACharacter>(Track.Person.Get());
		if (Track.bPassenger && Character)
		{
			SetPawnWallIgnored(Character, false);
		}
	}
	Tracks.Reset();
	AfterTracks.Reset();
	// The life ring back on its hook (a ring left out on its rope would start the next mission outside)
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALifeRingReel> It(World); It; ++It)
		{
			It->ServerResetForMission();
		}
	}
	PullState.bActive = false;
	PullState.Source = ETTMPullSource::None;
	GetOwner()->ForceNetUpdate();
}

void UPeoplePullComponent::SetPawnWallIgnored(ACharacter* Character, bool bIgnore) const
{
	UPrimitiveComponent* Wall = UEvaWorldSubsystem::GetRearDoorPawnWall(Character);
	UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!Wall || !Capsule)
	{
		return;
	}
	if (Capsule->GetMoveIgnoreComponents().Contains(Wall) != bIgnore)
	{
		Capsule->IgnoreComponentWhenMoving(Wall, bIgnore);
	}
}

FString UPeoplePullComponent::DescribeForDebug() const
{
	using namespace TTMPeoplePullLocal;
	const double Now = GetServerTimeNow();
	FString Line = PullState.IsBurstRunningAt(Now)
		? FString::Printf(TEXT("Pull: %s burst %.1f s left, inner door %s"), PeoplePullSourceName(PullState.Source),
			static_cast<float>(PullState.ServerStartTime + PullState.BurstSeconds - Now), PullState.bInnerDoorSealed ? TEXT("sealed") : TEXT("open"))
		: FString(TEXT("Pull: none"));
	for (const FOutsideTrack& Track : Outside)
	{
		Line += FString::Printf(TEXT(" | outside: %s%s"), *PeoplePullName(Track.Person.Get()), Track.Holder.IsValid() ? TEXT(" (on the ring)") : TEXT(""));
	}
	return Line;
}
