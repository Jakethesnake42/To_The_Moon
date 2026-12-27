// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/OutsideStateComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/RecoveryTugVisual.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/PeoplePullComponent.h"
#include "Physics/PeoplePullTypes.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPtr.h"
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

	/** Stage 11: a crew member the pull ejected gets this long (s), plus their round trip, to float by their own predicted
	 *  move before the server floats them. */
	/** A person outside at MissionStart who is back inside within this long (s) was brought home by the reset (no rescue). */
	constexpr float OutsideMissionResetHomeSeconds = 2.0f;

	constexpr float OutsideEjectFloatGraceSeconds = 0.5f;

	/** The pickup spots round the CrewQuarters point (cm): the point, then rings of these radii (sideways first, then
	 *  forward and back, then the diagonals), each capsule-checked. None free = the airlock. */
	const float OutsideTugSpotRingsCm[] = { 75.0f, 140.0f, 200.0f };
	constexpr int32 OutsideTugSpotsPerRing = 8;

	/** A candidate's floor more than this above or below the point's floor is a seat top or another deck: skipped (cm). */
	constexpr float OutsideTugSpotFloorToleranceCm = 30.0f;

	/** World geometry (static and movable: the ship's floors and walls may be either). */
	FCollisionObjectQueryParams OutsideWorldObjects()
	{
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		return Objects;
	}

	/** The first world surface from Start down to End (a seat top counts: the caller's floor-height check rejects it). */
	bool OutsideFindFloor(const UWorld* World, const FVector& Start, const FVector& End, const FCollisionQueryParams& Params, FVector& OutFloor)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByObjectType(Hit, Start, End, OutsideWorldObjects(), Params))
		{
			return false;
		}
		OutFloor = Hit.ImpactPoint;
		return true;
	}

	/**
	 *  A free standing spot (capsule centre) for Character near Base: the point first, then the rings, sideways steps first.
	 *  Each candidate must have floor at the point's floor height, no static wall between it and the point (at head
	 *  height), and room for the capsule (nothing blocking: seats, crew, props). False if none.
	 */
	bool OutsideFindFreeSpot(const UWorld* World, const ACharacter* Character, const FVector& Base, const FRotator& Facing, FVector& OutSpot)
	{
		const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
		if (!World || !Capsule)
		{
			return false;
		}
		float Radius = 0.0f;
		float HalfHeight = 0.0f;
		Capsule->GetScaledCapsuleSize(Radius, HalfHeight);
		const FVector Up = FVector::UpVector;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMOutsideTugSpot), false, Character);
		FCollisionResponseParams Response;
		Capsule->InitSweepCollisionParams(Params, Response);
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);

		FVector BaseFloor;
		// The point may sit on the floor or at capsule-centre height
		if (!OutsideFindFloor(World, Base + Up * (HalfHeight * 0.5f), Base - Up * (HalfHeight * 3.0f), Params, BaseFloor))
		{
			BaseFloor = Base - Up * HalfHeight;
		}
		const FVector BaseHead = BaseFloor + Up * (HalfHeight * 1.6f);

		// Offsets in the point's frame: X forward, Y sideways
		TArray<FVector, TInlineAllocator<1 + 3 * OutsideTugSpotsPerRing>> Offsets;
		Offsets.Add(FVector::ZeroVector);
		static const float RingAnglesDeg[OutsideTugSpotsPerRing] = { 90.0f, -90.0f, 0.0f, 180.0f, 45.0f, -45.0f, 135.0f, -135.0f };
		for (const float Ring : OutsideTugSpotRingsCm)
		{
			for (const float AngleDeg : RingAnglesDeg)
			{
				const float Rad = FMath::DegreesToRadians(AngleDeg);
				Offsets.Add(FVector(FMath::Cos(Rad) * Ring, FMath::Sin(Rad) * Ring, 0.0f));
			}
		}

		for (const FVector& Offset : Offsets)
		{
			const FVector XY = FVector(Base.X, Base.Y, BaseFloor.Z) + Facing.RotateVector(Offset);
			FVector Floor;
			if (!OutsideFindFloor(World, XY + Up * (HalfHeight * 1.2f), XY - Up * HalfHeight, Params, Floor)
				|| FMath::Abs(Floor.Z - BaseFloor.Z) > OutsideTugSpotFloorToleranceCm)
			{
				continue;
			}
			// Same room: no wall between the point and the candidate at head height
			if (!Offset.IsNearlyZero()
				&& World->LineTraceTestByObjectType(BaseHead, Floor + Up * (HalfHeight * 1.6f), OutsideWorldObjects(), Params))
			{
				continue;
			}
			const FVector Spot = Floor + Up * (HalfHeight + 2.0f);
			if (World->OverlapBlockingTestByChannel(Spot, FQuat::Identity, Capsule->GetCollisionObjectType(), Shape, Params, Response))
			{
				continue;
			}
			OutSpot = Spot;
			return true;
		}
		return false;
	}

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
		case EOutsideCause::None:			return TEXT("None");
		case EOutsideCause::Self:			return TEXT("Self");
		case EOutsideCause::Event:			return TEXT("Event");
		case EOutsideCause::Consequence:	return TEXT("Consequence");
		case EOutsideCause::Lever:			return TEXT("Lever");
		case EOutsideCause::Interlock:		return TEXT("Interlock");
		default:							return TEXT("?");
		}
	}

	// Stage 11 floaters (Docs/Art/Brief_Stage11_Blowout.md section 5): the kit meshes when imported
	// (/Game/Art/FirstPlayable/Meshes, cooked), else placeholders: engine basic shapes (/Engine/BasicShapes, cooked) in kit
	// materials (/Game/Art/FirstPlayable/Materials, cooked).
	const TCHAR* const OutsideBubbleKitMesh = TEXT("SM_Float_Bubble");
	/** Stage 17 V5 (Docs/Art/Brief_Stage17V5_Vitals.md 4c): the crew economy hood, shown instead of the bubble for crew
	 *  with TTMShipAir::HasEconomyHood; passengers keep the bubble. Missing: the crew get the bubble as before. */
	const TCHAR* const OutsideCrewHoodKitMesh = TEXT("SM_Float_Hood_Crew");
	const TCHAR* const OutsideRingStageKitMeshes[] = { TEXT("SM_FloatRing_Full"), TEXT("SM_FloatRing_Half"), TEXT("SM_FloatRing_Low"), TEXT("SM_FloatRing_Flat") };
	const TCHAR* const OutsideWhipKitMesh = TEXT("SM_FloatRing_Whip");
	const TCHAR* const OutsideBeaconOffKitMesh = TEXT("SM_Suit_Beacon_Off");
	const TCHAR* const OutsideBeaconOnKitMesh = TEXT("SM_Suit_Beacon_On");
	const TCHAR* const OutsideSpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* const OutsideCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const OutsideHelmetMaterialPath = TEXT("/Game/Art/FirstPlayable/Materials/M_Windshield_Glass.M_Windshield_Glass");
	const TCHAR* const OutsideRingMaterialPath = TEXT("/Game/Art/FirstPlayable/Materials/MI_Suit_ShuttleOrange.MI_Suit_ShuttleOrange");

	/** Sockets editor-operator adds (brief 5a / 5b): the bubble on the head, the ring at the navel line (passenger and
	 *  crew meshes); the whip on each ring stage, the beacon on the whip's tip. */
	const FName OutsideHelmetSocket(TEXT("HelmetSocket"));
	const FName OutsideFloatRingSocket(TEXT("FloatRingSocket"));
	/** Switch-on S2: the float ring's valve (SFX_FloatSqueal at each stage swap), the plip's pitch as the bubble goes and the
	 *  squeal's volume (Art/Audio/README.md stage 11 rows). */
	const FName OutsideRingValveSocket(TEXT("Valve"));
	constexpr float OutsideBubblePopGoPitch = 0.8f;
	constexpr float OutsideFloatSquealVolume = 0.4f;
	const FName OutsideWhipSocket(TEXT("Whip"));
	const FName OutsideBeaconSocket(TEXT("Beacon"));

	/** The ring's stage by seconds left (brief 5b: Full 45-30, Half 30-15, Low 15-5, Flat 5-0 and the tug wait). */
	constexpr float OutsideRingStageSecondsLeft[] = { 30.0f, 15.0f, 5.0f };

	/** Placeholder sizes (cm; the engine shapes are 100 cm): the bubble's diameter, the ring's diameter and thickness;
	 *  without the sockets, the bubble sits this far below the capsule top and the ring at the capsule centre. */
	constexpr float OutsideHelmetDiameterCm = 44.0f;
	constexpr float OutsideRingDiameterCm = 76.0f;
	constexpr float OutsideRingThicknessCm = 26.0f;
	constexpr float OutsideHelmetBelowTopCm = 20.0f;
	constexpr float OutsideRingAboveCentreCm = 5.0f;

	/** The placeholder ring flattens to this share of its thickness at Flat (one step per stage). */
	constexpr float OutsideRingFlatScale = 0.3f;

	template <typename TAsset>
	TAsset* OutsideLoadIfPresent(const TCHAR* Path)
	{
		const TSoftObjectPtr<TAsset> Asset{ FSoftObjectPath(Path) };
		if (TAsset* Loaded = Asset.Get())
		{
			return Loaded;
		}
		// Not imported yet: skip it quietly (LoadSynchronous would log a warning every time)
		const FString PackageName = Asset.ToSoftObjectPath().GetLongPackageName();
		return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName) ? Asset.LoadSynchronous() : nullptr;
	}

	/** A cosmetic, collision-free mesh on Parent's Socket, else at Fallback in Parent's frame. */
	UStaticMeshComponent* OutsideMakeFloatMesh(AActor* Owner, USceneComponent* Parent, FName Socket, const FTransform& Fallback, UStaticMesh* Mesh)
	{
		if (!Owner || !Parent || !Mesh)
		{
			return nullptr;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetCastShadow(false);
		const bool bSocket = !Socket.IsNone() && Parent->DoesSocketExist(Socket);
		Comp->SetupAttachment(Parent, bSocket ? Socket : NAME_None);
		Comp->SetRelativeTransform(bSocket ? FTransform::Identity : Fallback);
		Comp->RegisterComponent();
		return Comp;
	}

	/** The ring stage for this many seconds left (0 Full .. 3 Flat). */
	int32 OutsideRingStageFor(float SecondsLeft, bool bTug)
	{
		if (bTug)
		{
			return 3;
		}
		int32 Stage = 0;
		for (const float Threshold : OutsideRingStageSecondsLeft)
		{
			Stage += SecondsLeft <= Threshold ? 1 : 0;
		}
		return Stage;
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

	/** Server: outside the ship. Crew: the EVA float or rail. Passengers: the people pull's drift outside (they fly on it,
	 *  not in the EVA float), or the EVA float a debug command may have put them in. */
	bool OutsideIsOutsideServer(const ACharacter* Character)
	{
		if (!Character)
		{
			return false;
		}
		if (Cast<APassengerCharacter>(Character))
		{
			const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(Character);
			if (Pull && Pull->IsPassengerOutside(Character))
			{
				return true;
			}
		}
		return TTMEvaPhysicsBridge::IsOutside(Character);
	}

	/** The people pull's source for an ejection cause (it only seeds the pull's log). */
	ETTMPullSource OutsidePullSourceFor(EOutsideCause Cause)
	{
		switch (Cause)
		{
		case EOutsideCause::Consequence:	return ETTMPullSource::Pop;
		case EOutsideCause::Lever:			return ETTMPullSource::Lever;
		case EOutsideCause::Interlock:		return ETTMPullSource::Interlock;
		default:							return ETTMPullSource::Blowout;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Report records (server, survive a rejoin)

UOutsideStateRecords* UOutsideStateRecords::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOutsideStateRecords>() : nullptr;
}

bool UOutsideStateRecords::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

FString UOutsideStateRecords::MakePersonKey(const AActor* Person)
{
	const APawn* Pawn = Cast<APawn>(Person);
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : Cast<APlayerState>(Person);
	if (!PlayerState)
	{
		return FString::Printf(TEXT("actor:%s"), *GetNameSafe(Person));
	}
	// The online subsystem's id survives a rejoin (OSS Null in PIE: a random id per PIE client process, kept for as long
	// as that client runs, so disconnect + reconnect from the same PIE window keeps it)
	const FUniqueNetIdRepl& Id = PlayerState->GetUniqueId();
	if (Id.IsValid())
	{
		return FString::Printf(TEXT("id:%s"), *Id.ToString());
	}
	return FString::Printf(TEXT("name:%s"), *PlayerState->GetPlayerName());
}

int32 UOutsideStateRecords::ResetForMission()
{
	const int32 Count = ReportFiled.Num();
	ReportFiled.Reset();
	RescueBonusPaid.Reset();
	RunRecords.Reset();
	return Count;
}

FString FOutsideRunRecord::Describe() const
{
	return FString::Printf(TEXT("%s (%s, %s): %s%s"), *Who, bPassenger ? TEXT("passenger") : TEXT("crew"), UOutsideStateComponent::GetCauseName(Cause),
		Outcome == EOutsideRunOutcome::Towed ? TEXT("towed back") : TEXT("rescued"),
		RescueBonus > 0 ? *FString::Printf(TEXT(", bonus %d"), RescueBonus) : TEXT(""));
}

// ---------------------------------------------------------------------------------------------------------------------
// Outside state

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

	// Only the server derives the state; clients read the replicated struct (and tick only to deflate a shown ring)
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		SetComponentTickEnabled(false);
	}
	// Stage 11: a late joiner sees the helmet and ring of someone already floating
	UpdateFloatVisuals();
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
	// The cosmetic tug leaves on its own (and never keeps anyone hidden)
	if (ARecoveryTugVisual* Tug = TugVisual.Get())
	{
		Tug->Abandon();
	}
	TugVisual = nullptr;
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
		// Clients tick only while a float ring shows (UpdateFloatVisuals): it deflates with the timer
		UpdateRingDeflate();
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
	// The listen server's own view of a floater's ring and beacon
	UpdateRingDeflate();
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
	// The listen server's own view
	UpdateFloatVisuals();
}

FString UOutsideStateComponent::GetPersonName() const
{
	if (const APassengerCharacter* Passenger = Cast<APassengerCharacter>(GetOwner()))
	{
		const FString& Display = Passenger->GetNetState().DisplayName;
		return Display.IsEmpty() ? GetNameSafe(Passenger) : Display;
	}
	// Crew: the vitals' name, kept on an unpossessed body (never the pawn's actor name)
	return UCrewVitalsComponent::GetCrewNameFor(GetOwner());
}

const TCHAR* UOutsideStateComponent::GetCauseName(EOutsideCause Cause)
{
	return TTMOutsideStateLocal::OutsideCauseName(Cause);
}

float UOutsideStateComponent::GetFloatRingFill01() const
{
	if (!HasFloatRing() || !IsBeaconRunning() || NetState.AdriftStartServerTime < 0.0)
	{
		return 1.0f;
	}
	const double Total = NetState.TimerEndServerTime - NetState.AdriftStartServerTime;
	return Total > 0.0 ? FMath::Clamp(static_cast<float>((NetState.TimerEndServerTime - GetServerNow()) / Total), 0.0f, 1.0f) : 1.0f;
}

bool UOutsideStateComponent::IsWearingSuit() const
{
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(GetOwner());
	return Suit && Suit->IsSuited();
}

float UOutsideStateComponent::GetAdriftTimerSeconds() const
{
	const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
	return NetState.bFloatRing ? Tuning.FloatRingSeconds : Tuning.BeaconSeconds;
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
	const TCHAR* Word = NetState.bFloatRing ? TEXT("FLOAT") : TEXT("BEACON");
	return IsBeaconRunning() ? FString::Printf(TEXT("%s %s"), Word, *OutsideClock(GetBeaconSecondsLeft())) : FString(Word);
}

FString UOutsideStateComponent::BuildMarkerText() const
{
	using namespace TTMOutsideStateLocal;

	// A passenger by their surname (the last word of "Mrs. Dorothy Ploom"); crew by their player name
	FString Name = GetPersonName();
	if (Cast<APassengerCharacter>(GetOwner()))
	{
		Name.TrimStartAndEndInline();
		int32 Space = INDEX_NONE;
		if (Name.FindLastChar(TEXT(' '), Space))
		{
			Name.RightChopInline(Space + 1);
		}
	}
	Name = Name.ToUpper();
	if (NetState.bTugCalled)
	{
		return FString::Printf(TEXT("%s TUG %s"), *Name, *OutsideClock(GetTugSecondsLeft()));
	}
	return IsBeaconRunning() ? FString::Printf(TEXT("%s %s"), *Name, *OutsideClock(GetBeaconSecondsLeft())) : Name;
}

FVector UOutsideStateComponent::GetMarkerAnchor() const
{
	constexpr float OutsideMarkerAboveBubbleCm = 30.0f;
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}
	float Top = Owner->GetActorLocation().Z + Owner->GetSimpleCollisionHalfHeight();
	FVector Over = Owner->GetActorLocation();
	if (HelmetMesh && HelmetMesh->IsRegistered())
	{
		const FBoxSphereBounds& Bounds = HelmetMesh->Bounds;
		Top = Bounds.Origin.Z + Bounds.BoxExtent.Z;
		Over = Bounds.Origin;
	}
	return FVector(Over.X, Over.Y, Top + OutsideMarkerAboveBubbleCm);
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

void UOutsideStateComponent::ServerNotifyEjected(EOutsideCause Cause, const TCHAR* Why)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	PendingCause = Cause;
	// The people pull already has them outside (passengers on its drift, crew in the EVA float by their own move); a
	// debug eject has not: passengers start the pull's drift from where they are, crew float
	if (!TTMOutsideStateLocal::OutsideIsOutsideServer(Character))
	{
		bool bOut = false;
		if (Cast<APassengerCharacter>(Character))
		{
			if (UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this))
			{
				Pull->StartOutsideDrift(Character, TTMOutsideStateLocal::OutsidePullSourceFor(Cause));
				bOut = Pull->IsPassengerOutside(Character);
			}
		}
		else
		{
			// Crew float out by their own predicted move (the pull's ComputeEjectDrift, the same on both sides): forcing the
			// float here would zero the server's velocity and correct the client. Wait for it; the safety net floats them
			// if it has not happened after the grace plus their round trip (ServerUpdate). A debug CrewEject floats them first.
			const APlayerState* PlayerState = Character->GetPlayerState();
			const double RoundTripSeconds = PlayerState ? PlayerState->GetPingInMilliseconds() * 0.001 : 0.0;
			PendingEjectUntilServerTime = GetServerNow() + TTMOutsideStateLocal::OutsideEjectFloatGraceSeconds + RoundTripSeconds;
			bOut = true;
		}
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s ejected (%s) while not outside yet: %s."), *GetPersonName(), Why,
			bOut ? TEXT("going outside") : TEXT("could not put them outside (no people pull)"));
	}
	if (IsAdrift() && NetState.Cause != Cause)
	{
		NetState.Cause = Cause;
		MarkChanged();
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s ejected out of the rear door (%s): cause %s."), *GetPersonName(), Why, TTMOutsideStateLocal::OutsideCauseName(Cause));
	ServerUpdate();
}

void UOutsideStateComponent::ServerEjectSafetyNet()
{
	PendingEjectUntilServerTime = -1.0;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || TTMOutsideStateLocal::OutsideIsOutsideServer(Character))
	{
		return;
	}
	// Still behind the door plane (the pull ended first, or the move never came): float them with the pull's own drift
	const bool bFloat = TTMEvaPhysicsBridge::EnterFloat(Character);
	if (bFloat)
	{
		const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		if (Pull && Move)
		{
			Move->Velocity = Pull->ComputeEjectDrift(UPeoplePullComponent::GetPersonSeed(Character), Character->GetActorLocation());
		}
	}
	UE_LOG(LogEVA, Warning, TEXT("[EVA] %s was ejected but had not floated by their own move: %s (safety net)."), *GetPersonName(),
		bFloat ? TEXT("floated now with the eject drift") : TEXT("could NOT float (no EVA movement)"));
	ServerUpdate();
}

void UOutsideStateComponent::ServerNotifyReturned()
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s is back in through the rear door (the people pull)."), *GetPersonName());
		ServerUpdate();
	}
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

	const bool bOutside = TTMOutsideStateLocal::OutsideIsOutsideServer(Character);
	const bool bClipped = TTMEvaPhysicsBridge::IsClipped(Character);
	const EOutsideState Derived = !bOutside ? EOutsideState::Inside : (bClipped ? EOutsideState::OutsideTethered : EOutsideState::Adrift);
	if (Derived != NetState.State)
	{
		ServerEnterState(Derived, bOutside ? (bClipped ? TEXT("clipped on outside") : TEXT("outside, unclipped")) : TEXT("inside the hatch"));
	}
	// Stage 11: a crew ejection still waiting for its predicted float keeps its cause; past the wait, the safety net
	if (PendingEjectUntilServerTime > 0.0)
	{
		if (IsOutside())
		{
			PendingEjectUntilServerTime = -1.0;
		}
		else if (GetServerNow() >= PendingEjectUntilServerTime)
		{
			ServerEjectSafetyNet();
		}
	}
	if (!IsOutside() && PendingEjectUntilServerTime <= 0.0)
	{
		// A shake-off reported on the way in does not carry over to the next spacewalk
		PendingCause = EOutsideCause::None;
	}

	const double Now = GetServerNow();
	if (NetState.bTugCalled)
	{
		// Committed once it honks: the tug picks them up wherever they are now, unless they get back inside first (stage 11:
		// ServerEnterState cancels it as a rescue)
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
		NetState.TimerEndServerTime = bOnHull ? -1.0 : Now + GetAdriftTimerSeconds();
		MarkChanged();
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s adrift: %s."), *GetPersonName(), bOnHull ? TEXT("grabbed a rail, beacon stopped") : TEXT("let go of the rail, beacon restarted"));
	}
	if (bOnHull)
	{
		return;
	}

	if (NetState.TimerEndServerTime > 0.0 && Now >= NetState.TimerEndServerTime)
	{
		ServerCallTug(NetState.bFloatRing ? TEXT("the float ring deflated") : TEXT("the beacon ran out"), false);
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

	const bool bResetHome = NewState == EOutsideState::Inside && MissionResetHomeUntilServerTime > 0.0 && Now <= MissionResetHomeUntilServerTime;
	if (NewState == EOutsideState::Inside)
	{
		MissionResetHomeUntilServerTime = -1.0;
	}
	if (bResetHome)
	{
		// A plain reset to Inside for the new mission: no rescue, no bonus, no record, no mood, no tug
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s is home for the new mission (%s): a reset, not a rescue."), *GetPersonName(), Why);
		NetState.bTugCalled = false;
		NetState.TugArriveServerTime = -1.0;
		NetState.Cause = EOutsideCause::None;
		NetState.AdriftStartServerTime = -1.0;
		NetState.TimerEndServerTime = -1.0;
		NetState.bOnHull = false;
		NetState.bFloatRing = false;
		bAdriftFromPlannedUnclip = false;
	}
	else if (NewState == EOutsideState::Adrift)
	{
		const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
		const ACharacter* Character = Cast<ACharacter>(GetOwner());
		NetState.Cause = PendingCause != EOutsideCause::None ? PendingCause : EOutsideCause::Self;
		PendingCause = EOutsideCause::None;
		// Only a suited spacewalker unclipping themselves counts for the spacewalk rewards (Docs/Economy.md item 73)
		bAdriftFromPlannedUnclip = NetState.Cause == EOutsideCause::Self && OldState == EOutsideState::OutsideTethered
			&& IsWearingSuit() && !Cast<APassengerCharacter>(GetOwner());
		NetState.AdriftStartServerTime = Now;
		// Stage 11: unsuited (every passenger, crew who went out without a suit): the float ring, not the suit beacon
		NetState.bFloatRing = !IsWearingSuit();
		NetState.bOnHull = TTMEvaPhysicsBridge::IsOnRail(Character);
		NetState.TimerEndServerTime = NetState.bOnHull ? -1.0 : Now + GetAdriftTimerSeconds();
		ServerFileReport();
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				PC->ClientMessage(NetState.bFloatRing
					? FString::Printf(TEXT("[Ship] OVERBOARD: your float ring lasts %.0f s. Puff (Jump) back to the rear door, or grab the life ring."), Tuning.FloatRingSeconds)
					: FString::Printf(TEXT("[Suit] ADRIFT: your beacon gives you %.0f s. Grab a rail, get in the hatch or clip on at its D-ring."), Tuning.BeaconSeconds));
			}
		}
	}
	else if (NetState.bTugCalled && OldState == EOutsideState::Adrift && NewState == EOutsideState::Inside && !bTugPickupRunning)
	{
		// Stage 11 [Decided by Claude, 18 Dec 2026]: back inside before the tug arrives (the life ring, a spacewalker,
		// puffing in): the tug turns back. No tow, no refund, not Furious; the normal rescue rules apply.
		NetState.bTugCalled = false;
		NetState.TugArriveServerTime = -1.0;
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s is back inside before the tug arrived (%s): tug cancelled, a rescue."), *GetPersonName(), Why);
		{
			TGuardValue<bool> CancelGuard(bRescueCancelledTug, true);
			ServerRescued();
		}
		NetState.Cause = EOutsideCause::None;
		NetState.AdriftStartServerTime = -1.0;
		NetState.TimerEndServerTime = -1.0;
		NetState.bOnHull = false;
		NetState.bFloatRing = false;
	}
	else if (!NetState.bTugCalled)
	{
		// (The tug pickup clears the adrift fields itself first: that one is a tow)
		if (OldState == EOutsideState::Adrift && NetState.AdriftStartServerTime >= 0.0)
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s is safe (%s) after %.0f s adrift: no tow."), *GetPersonName(), Why, Now - NetState.AdriftStartServerTime);
		}
		// Stage 11: back inside without the tug is a rescue (the bonus for cause Event, the passenger's mood)
		if (OldState == EOutsideState::Adrift && NewState == EOutsideState::Inside && !bTugPickupRunning)
		{
			ServerRescued();
		}
		NetState.Cause = EOutsideCause::None;
		NetState.AdriftStartServerTime = -1.0;
		NetState.TimerEndServerTime = -1.0;
		NetState.bOnHull = false;
		NetState.bFloatRing = false;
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
	// Stage 8 (Docs/PassengerExtras_Plan.md section 10): never for a stowaway
	if (bStowaway)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s adrift: a stowaway, no spacewalk report."), *GetPersonName());
		return;
	}
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Director->GetCurrentPhase() == EMissionPhase::None)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s adrift outside a mission: no spacewalk report billed."), *GetPersonName());
		return;
	}
	NetState.bReportFiled = true;
	MarkChanged();
	// Once per person per mission, also across a drop and rejoin (a new PlayerState and pawn): the world keeps the record
	UOutsideStateRecords* Records = UOutsideStateRecords::Get(this);
	const FString Key = UOutsideStateRecords::MakePersonKey(GetOwner());
	if (Records && Records->HasReport(Key))
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s adrift again: spacewalk report already filed this mission (%s)."), *GetPersonName(), *Key);
		return;
	}
	if (Records)
	{
		Records->AddReport(Key);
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
	// Stage 11: a passenger goes back to the hold by the rear door, not the crew quarters
	if (APassengerCharacter* Passenger = Cast<APassengerCharacter>(Character))
	{
		ServerTugPickupPassenger(Passenger);
		return;
	}
	const FString Who = GetPersonName();
	TGuardValue<bool> TugGuard(bTugPickupRunning, true);
	const EOutsideCause TowedCause = NetState.Cause;
	const bool bWasAdrift = IsAdrift();

	// Hands empty (what they held stays outside: the overboard rules take it), off the line (the reel is home and free),
	// walking, and in the crew quarters, still suited
	if (UGrabberComponent* Grabber = Character->FindComponentByClass<UGrabberComponent>(); Grabber && Grabber->IsHolding())
	{
		Grabber->ForceRelease(EGrabReleaseReason::Dropped);
	}
	// A passenger on the shoulder or by the hand is let go where they are (stage 7/12 put-down and let-go), never
	// teleported along
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		APlayerController* CarrierPC = Cast<APlayerController>(Character->GetController());
		if (APassengerCharacter* Carried = Manifest->FindCarriedBy(Character))
		{
			if (CarrierPC)
			{
				Manifest->HandlePassengerAction(CarrierPC, Carried, EPassengerHandAction::PutDown);
			}
			UE_LOG(LogEVA, Log, TEXT("[EVA] Tug pickup for %s: put down the carried passenger %s first."), *Who, *GetNameSafe(Carried));
		}
		if (APassengerCharacter* Led = Manifest->FindLedBy(Character))
		{
			Manifest->ReleaseLead(Led, false);
			UE_LOG(LogEVA, Log, TEXT("[EVA] Tug pickup for %s: let go of the led passenger %s first."), *Who, *GetNameSafe(Led));
		}
	}
	TTMEvaPhysicsBridge::Unclip(Character, TEXT("tug pickup: the reel resets"));
	TTMEvaPhysicsBridge::ExitToWalking(Character);
	if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
	{
		Move->Velocity = FVector::ZeroVector;
	}

	// The crew quarters: the first free capsule spot within about 2 m of the point (seats, crew and props block it)
	bool bMoved = false;
	if (const AActor* Quarters = ULaunchSequenceComponent::FindCrewQuarters(this))
	{
		const FRotator Facing(0.0f, Quarters->GetActorRotation().Yaw, 0.0f);
		FVector Spot;
		if (OutsideFindFreeSpot(World, Character, Quarters->GetActorLocation(), Facing, Spot))
		{
			bMoved = Character->TeleportTo(Spot, Facing, false, true);
			UE_LOG(LogEVA, Log, TEXT("[EVA] Tug pickup for %s: crew quarters spot %.0f cm from the point."), *Who,
				FVector::Dist2D(Spot, Quarters->GetActorLocation()));
		}
		else
		{
			UE_LOG(LogEVA, Warning, TEXT("[EVA] Tug pickup for %s: no free spot within 2 m of the CrewQuarters point, so they are set down in the airlock."), *Who);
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
	}
	// The fallback: the airlock room's set-down spots (each one skips spots someone stands on)
	if (!bMoved)
	{
		if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
		{
			const FVector Spot = Airlock->GetInsideSetDownLocation(0, Character);
			const FRotator Facing(0.0f, (-Airlock->GetActorForwardVector()).Rotation().Yaw, 0.0f);
			bMoved = Character->TeleportTo(Spot, Facing, false, false) || Character->TeleportTo(Spot, Facing, false, true);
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
		NetState.TimerEndServerTime = NetState.bOnHull ? -1.0 : GetServerNow() + GetAdriftTimerSeconds();
	}
	else if (Derived != EOutsideState::Adrift)
	{
		NetState.Cause = EOutsideCause::None;
		NetState.AdriftStartServerTime = -1.0;
		NetState.TimerEndServerTime = -1.0;
		NetState.bOnHull = false;
		NetState.bFloatRing = false;
	}
	MarkChanged();
	ServerEnterState(Derived, TEXT("tug pickup"));
	// Stage 17 V2.4: a blacked-out crew member gets the tug's whiff of air (Air and Warmth to TugWakeFloor)
	if (UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Character))
	{
		Vitals->ServerOnTugPickup();
	}

	// Stage 11: the results' gag line
	if (bWasAdrift && Derived != EOutsideState::Adrift)
	{
		if (UOutsideStateRecords* Records = UOutsideStateRecords::Get(this))
		{
			FOutsideRunRecord Record;
			Record.Who = Who;
			Record.bPassenger = false;
			Record.Cause = TowedCause;
			Record.Outcome = EOutsideRunOutcome::Towed;
			Record.bPlannedUnclip = bAdriftFromPlannedUnclip;
			Records->AddRunRecord(Record);
		}
	}

	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this); Director && Director->GetCurrentPhase() != EMissionPhase::None)
	{
		Director->RecordFee(Director->GetCurrentPhase(),
			FText::Format(LOCTEXT("FeeCrewTow", "Picked up by Gopher Recovery Tug #7: {0}. Invoiced for the tow."), FText::FromString(Who)),
			AEvaAirlock::GetTuningFor(this).CrewTowFee, EMissionFeeCategory::AirlockRecovery);
	}
	OutsideTellEveryone(World, FString::Printf(TEXT("[Ship] Picked up by Gopher Recovery Tug #7: %s, back in the crew quarters. Invoiced for the tow."), *Who));
	UE_LOG(LogEVA, Log, TEXT("[EVA] Tug pickup: %s %s."), *Who, bMoved ? TEXT("is back in the crew quarters") : TEXT("could NOT be moved (left where they are)"));
}

void UOutsideStateComponent::ServerTugPickupPassenger(APassengerCharacter* Passenger)
{
	using namespace TTMOutsideStateLocal;

	UWorld* World = GetWorld();
	if (!Passenger || !World || !Passenger->HasAuthority())
	{
		return;
	}
	TGuardValue<bool> TugGuard(bTugPickupRunning, true);
	const FString Who = GetPersonName();
	const EOutsideCause TowedCause = NetState.Cause;
	const bool bWasAdrift = IsAdrift();

	// Off the people pull's drift (before the teleport) or out of the float, then set down in the hold by the rear door
	// (the airlock's set-down lanes skip occupied spots), facing the cabin
	if (UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this))
	{
		Pull->ReleaseOutsidePassenger(Passenger, TEXT("Gopher Recovery Tug #7"));
	}
	TTMEvaPhysicsBridge::ExitToWalking(Passenger);
	if (UCharacterMovementComponent* Move = Passenger->GetCharacterMovement())
	{
		Move->Velocity = FVector::ZeroVector;
	}
	bool bMoved = false;
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
	{
		const FVector Spot = Airlock->GetInsideSetDownLocation(0, Passenger);
		const float Yaw = (-Airlock->GetActorForwardVector()).Rotation().Yaw;
		Passenger->OutsideTowedBack(Spot, Yaw);
		bMoved = true;
	}
	else
	{
		UE_LOG(LogEVA, Warning, TEXT("[EVA] Tug pickup for %s: no AEvaAirlock (the hold's set-down spots), so they are left where they are."), *Who);
	}

	// Fare refunded on the results (the manifest flag), Furious (OutsideTowedBack). Stage 9: a passenger put out by the
	// lever or the interlock also pays the full wrongful jettison penalty now.
	int32 JettisonPenalty = 0;
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		Manifest->MarkTowedFromSpace(Passenger);
		JettisonPenalty = Manifest->ServerSettleJettison(Passenger, false);
	}

	NetState.bTugCalled = false;
	NetState.TugArriveServerTime = -1.0;
	const EOutsideState Derived = TTMOutsideStateLocal::OutsideIsOutsideServer(Passenger) ? EOutsideState::Adrift : EOutsideState::Inside;
	if (Derived == EOutsideState::Inside)
	{
		NetState.Cause = EOutsideCause::None;
		NetState.AdriftStartServerTime = -1.0;
		NetState.TimerEndServerTime = -1.0;
		NetState.bOnHull = false;
		NetState.bFloatRing = false;
	}
	else
	{
		// Still floating (no EVA movement to leave): a fresh ring, so the next tug comes
		NetState.TimerEndServerTime = GetServerNow() + GetAdriftTimerSeconds();
	}
	MarkChanged();
	ServerEnterState(Derived, TEXT("tug pickup (passenger)"));

	const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
	// Stage 8: never for a stowaway (no ticket, no fare to refund), like the report and the rescue bonus
	if (bStowaway)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s towed back: a stowaway, no tow fee."), *Who);
	}
	else if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this); Director && Director->GetCurrentPhase() != EMissionPhase::None)
	{
		Director->RecordFee(Director->GetCurrentPhase(),
			FText::Format(LOCTEXT("FeePassengerTow", "Gopher Recovery Tug #7: towed {0} back to the ship (fare refunded)"), FText::FromString(Who)),
			Tuning.PassengerTowFee, EMissionFeeCategory::AirlockRecovery);
	}
	if (bWasAdrift)
	{
		if (UOutsideStateRecords* Records = UOutsideStateRecords::Get(this))
		{
			FOutsideRunRecord Record;
			Record.Who = Who;
			Record.bPassenger = true;
			Record.Cause = TowedCause;
			Record.Outcome = EOutsideRunOutcome::Towed;
			Record.bStowaway = bStowaway;
			Record.JettisonPenalty = JettisonPenalty;
			Records->AddRunRecord(Record);
		}
	}
	OutsideTellEveryone(World, bStowaway
		? FString::Printf(TEXT("[Ship] Gopher Recovery Tug #7 returned %s to the hold. Furious. No ticket, no tow fee."), *Who)
		: FString::Printf(TEXT("[Ship] Gopher Recovery Tug #7 returned %s to the hold. Furious. Fare refunded, tow invoiced%s."), *Who,
			JettisonPenalty > 0 ? *FString::Printf(TEXT(", wrongful jettison penalty %d"), JettisonPenalty) : TEXT("")));
	UE_LOG(LogEVA, Log, TEXT("[EVA] Tug pickup: passenger %s %s."), *Who, bMoved ? TEXT("is back in the hold by the rear door") : TEXT("could NOT be moved"));
}

void UOutsideStateComponent::ServerRescued()
{
	using namespace TTMOutsideStateLocal;

	const FString Who = GetPersonName();
	const EOutsideCause Cause = NetState.Cause;
	APassengerCharacter* Passenger = Cast<APassengerCharacter>(GetOwner());
	const bool bPassenger = Passenger != nullptr;
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const bool bInMission = Director && Director->GetCurrentPhase() != EMissionPhase::None;

	// The rescue bonus (Bonuses on the results, not the ledger): cause Event only, once per person per mission, never a stowaway
	int32 Bonus = 0;
	UOutsideStateRecords* Records = UOutsideStateRecords::Get(this);
	// Stage 17 V4 (Data/Milestone5_Vitals.csv RescueBonusForABody): never for a dead crew member (a blacked-out one still counts)
	const UCrewVitalsComponent* RescuedVitals = bPassenger ? nullptr : UCrewVitalsComponent::Get(GetOwner());
	const bool bBody = RescuedVitals && RescuedVitals->GetVitalState() == EVitalState::Dead;
	if (Cause == EOutsideCause::Event && bInMission && !bStowaway && !bBody && !NetState.bRescueBonusPaid)
	{
		const FString Key = UOutsideStateRecords::MakePersonKey(GetOwner());
		if (!Records || !Records->HasRescueBonus(Key))
		{
			const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
			Bonus = bPassenger ? Tuning.RescueBonusPassenger : Tuning.RescueBonusCrew;
			if (Records)
			{
				Records->AddRescueBonus(Key);
			}
		}
		NetState.bRescueBonusPaid = true;
	}
	// Stage 9: a passenger put out by the lever or the interlock and rescued: the lower wrongful jettison penalty (the
	// refund stands; no rescue bonus, cause Lever or Interlock never earns one)
	int32 JettisonPenalty = 0;
	if (Passenger && bInMission)
	{
		if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
		{
			JettisonPenalty = Manifest->ServerSettleJettison(Passenger, true);
		}
	}
	if (Records && bInMission)
	{
		FOutsideRunRecord Record;
		Record.Who = Who;
		Record.bPassenger = bPassenger;
		Record.Cause = Cause;
		Record.Outcome = EOutsideRunOutcome::Rescued;
		Record.RescueBonus = Bonus;
		Record.bStowaway = bStowaway;
		Record.JettisonPenalty = JettisonPenalty;
		Record.bPlannedUnclip = bAdriftFromPlannedUnclip;
		Record.bTugTurnedBack = bRescueCancelledTug;
		Records->AddRunRecord(Record);
	}
	if (Passenger)
	{
		Passenger->OutsideRescued();
	}
	if (bRescueCancelledTug)
	{
		OutsideTellEveryone(GetWorld(), TEXT("[Ship] Gopher Recovery Tug #7 turns around, disappointed. No tow today."));
	}
	// Only a person who was really in trouble gets the notice (a spacewalker climbing back in by themselves is routine)
	if (bPassenger || Cause != EOutsideCause::Self)
	{
		OutsideTellEveryone(GetWorld(), Bonus > 0
			? FString::Printf(TEXT("[Ship] Rescued: %s is back aboard! Gopher Spacelines rescue bonus %d."), *Who, Bonus)
			: FString::Printf(TEXT("[Ship] Rescued: %s is back aboard."), *Who));
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s rescued (cause %s)%s."), *Who, OutsideCauseName(Cause),
		Bonus > 0 ? *FString::Printf(TEXT(": rescue bonus %d"), Bonus) : TEXT(": no bonus"));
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
	NetState.bRescueBonusPaid = false;
	if (UOutsideStateRecords* Records = UOutsideStateRecords::Get(this))
	{
		// Every component hears MissionStart; the first one clears the world's records (the rest find them empty)
		Records->ResetForMission();
	}
	NetState.bTugCalled = false;
	NetState.TugArriveServerTime = -1.0;
	PendingEjectUntilServerTime = -1.0;
	PendingCause = EOutsideCause::None;
	// Out there at MissionStart: the airlock (crew) and the pull's reset (passengers) bring them home in the next moments.
	// That is a reset, never a rescue in the new mission (it would pay the bonus and use up their one per mission)
	MissionResetHomeUntilServerTime = IsOutside() ? GetServerNow() + TTMOutsideStateLocal::OutsideMissionResetHomeSeconds : -1.0;
	if (IsAdrift())
	{
		// Still out there at MissionStart (the airlock sets everyone outside down): a fresh beacon, a fresh report
		NetState.TimerEndServerTime = NetState.bOnHull ? -1.0 : GetServerNow() + GetAdriftTimerSeconds();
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
	UpdateFloatVisuals();
	if (OldState.State != NetState.State)
	{
		OnOutsideStateChanged.Broadcast(this, OldState.State, NetState.State);
	}
}

void UOutsideStateComponent::UpdateFloatVisuals()
{
	using namespace TTMOutsideStateLocal;

	const UWorld* World = GetWorld();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!World || !Character || World->GetNetMode() == NM_DedicatedServer || !HasBegunPlay())
	{
		return;
	}
	// On while adrift unsuited, the 10 s tug wait included; off when rescued or collected
	const bool bShow = NetState.bFloatRing && (IsAdrift() || NetState.bTugCalled);
	if (bShow && !HelmetMesh && !RingMesh)
	{
		UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		USkeletalMeshComponent* Body = Character->GetMesh();
		const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 88.0f;
		const bool bHelmetSocket = Body && Body->DoesSocketExist(OutsideHelmetSocket);
		const bool bRingSocket = Body && Body->DoesSocketExist(OutsideFloatRingSocket);

		// The bubble (owner-no-see: the wearer's own view stays clear; they do see their ring when they look down)
		const bool bCrewHood = TTMCrewBody::IsCrewPawn(Character) && TTMShipAir::HasEconomyHood(NetState.bFloatRing, GetCause());
		UStaticMesh* HoodKit = bCrewHood ? TTMEva::LoadEvaArt(OutsideCrewHoodKitMesh) : nullptr;
		UStaticMesh* BubbleKit = HoodKit ? HoodKit : TTMEva::LoadEvaArt(OutsideBubbleKitMesh);
		UStaticMesh* Bubble = BubbleKit ? BubbleKit : OutsideLoadIfPresent<UStaticMesh>(OutsideSpherePath);
		const FTransform BubbleFallback(FRotator::ZeroRotator, FVector(0.0f, 0.0f, HalfHeight - OutsideHelmetBelowTopCm),
			BubbleKit ? FVector::OneVector : FVector(OutsideHelmetDiameterCm / 100.0f));
		HelmetMesh = bHelmetSocket ? OutsideMakeFloatMesh(Character, Body, OutsideHelmetSocket, FTransform::Identity, Bubble)
			: OutsideMakeFloatMesh(Character, Capsule, NAME_None, BubbleFallback, Bubble);
		if (HelmetMesh)
		{
			HelmetMesh->SetOwnerNoSee(true);
			if (!BubbleKit)
			{
				if (UMaterialInterface* Glass = OutsideLoadIfPresent<UMaterialInterface>(OutsideHelmetMaterialPath))
				{
					HelmetMesh->SetMaterial(0, Glass);
				}
			}
		}

		// The ring: four kit stages, or a flattened orange cylinder that squashes a step per stage
		RingStageMeshes.Reset();
		bool bRingKit = true;
		for (const TCHAR* Name : OutsideRingStageKitMeshes)
		{
			UStaticMesh* Stage = TTMEva::LoadEvaArt(Name);
			RingStageMeshes.Add(Stage);
			bRingKit &= Stage != nullptr;
		}
		UStaticMesh* RingFirst = bRingKit ? RingStageMeshes[0].Get() : OutsideLoadIfPresent<UStaticMesh>(OutsideCylinderPath);
		RingFullScale = bRingKit ? FVector::OneVector
			: FVector(OutsideRingDiameterCm / 100.0f, OutsideRingDiameterCm / 100.0f, OutsideRingThicknessCm / 100.0f);
		bRingIsKit = bRingKit;
		const FTransform RingFallback(FRotator::ZeroRotator, FVector(0.0f, 0.0f, OutsideRingAboveCentreCm), RingFullScale);
		RingMesh = bRingSocket ? OutsideMakeFloatMesh(Character, Body, OutsideFloatRingSocket, FTransform(FRotator::ZeroRotator, FVector::ZeroVector, RingFullScale), RingFirst)
			: OutsideMakeFloatMesh(Character, Capsule, NAME_None, RingFallback, RingFirst);
		if (RingMesh && !bRingKit)
		{
			if (UMaterialInterface* Orange = OutsideLoadIfPresent<UMaterialInterface>(OutsideRingMaterialPath))
			{
				RingMesh->SetMaterial(0, Orange);
			}
		}
		ShownRingStage = 0;

		// The whip on the ring's Whip socket and the built suit beacon on its tip (kit only: no placeholder)
		if (RingMesh && bRingKit)
		{
			WhipMesh = OutsideMakeFloatMesh(Character, RingMesh, OutsideWhipSocket, FTransform::Identity, TTMEva::LoadEvaArt(OutsideWhipKitMesh));
			BeaconOffMesh = TTMEva::LoadEvaArt(OutsideBeaconOffKitMesh);
			BeaconOnMesh = TTMEva::LoadEvaArt(OutsideBeaconOnKitMesh);
			if (WhipMesh)
			{
				BeaconMesh = OutsideMakeFloatMesh(Character, WhipMesh, OutsideBeaconSocket, FTransform::Identity, BeaconOffMesh ? BeaconOffMesh.Get() : BeaconOnMesh.Get());
			}
		}
	}
	// The bubble stays on with the ring from ejection to the rescue or pickup: the ring stages never touch it
	ApplyFloatPartVisibility(bShow);
	// Switch-on S2: the bubblegum plip as the bubble and ring appear (and at 0.8 pitch as they go), at the person
	if (FloatSoundShown >= 0 && (FloatSoundShown == 1) != bShow)
	{
		if (USoundBase* Plip = TTMEva::LoadEvaSfx(TEXT("SFX_BubblePop")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Plip, Character->GetActorLocation(), 1.0f, bShow ? 1.0f : OutsideBubblePopGoPitch);
		}
	}
	FloatSoundShown = bShow ? 1 : 0;
	if (!bShow)
	{
		SqueakedRingStage = -1;
	}
	// Clients tick only to step the ring down and blink the beacon while it shows (the server ticks anyway)
	if (!Character->HasAuthority())
	{
		SetComponentTickEnabled(bShow);
	}
	UpdateRingDeflate();
	UpdateTugVisual();
}

void UOutsideStateComponent::ApplyFloatPartVisibility(bool bShow)
{
	// Stage 9 (brief section 6): a passenger's hat rides on top of the bubble (its HatTop socket) while it is on
	if (APassengerCharacter* HattedPassenger = Cast<APassengerCharacter>(GetOwner()))
	{
		HattedPassenger->SetHatOnBubble(bShow && !bHiddenByTug ? HelmetMesh.Get() : nullptr);
	}
	for (UStaticMeshComponent* Part : { HelmetMesh.Get(), RingMesh.Get(), WhipMesh.Get(), BeaconMesh.Get() })
	{
		if (Part)
		{
			Part->SetVisibility(bShow && !bHiddenByTug);
		}
	}
}

void UOutsideStateComponent::UpdateTugVisual()
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !HasBegunPlay())
	{
		return;
	}
	if (NetState.bTugCalled)
	{
		// One tug per call (a late joiner's is part way in; one long past its arrival is not spawned at all)
		if (!TugVisual.IsValid() && TugVisualArriveServerTime != NetState.TugArriveServerTime
			&& GetServerNow() < NetState.TugArriveServerTime)
		{
			TugVisualArriveServerTime = NetState.TugArriveServerTime;
			TugVisual = ARecoveryTugVisual::SpawnFor(this, NetState.TugArriveServerTime, AEvaAirlock::GetTuningFor(this).TugWaitSeconds);
		}
		return;
	}
	// The call ended: picked up (it leaves with its catch) or rescued first (it turns back, disappointed)
	if (ARecoveryTugVisual* Tug = TugVisual.Get())
	{
		Tug->EndTug();
	}
	TugVisual = nullptr;
	SetHiddenByTug(false);
}

void UOutsideStateComponent::SetHiddenByTug(bool bHidden)
{
	AActor* Owner = GetOwner();
	if (bHiddenByTug == bHidden || !Owner)
	{
		return;
	}
	bHiddenByTug = bHidden;
	if (bHidden)
	{
		// Every part of the person that shows now, bar the float parts (those follow ApplyFloatPartVisibility)
		PartsHiddenByTug.Reset();
		TArray<UPrimitiveComponent*> Parts;
		Owner->GetComponents(Parts);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part && Part->IsVisible() && Part != HelmetMesh && Part != RingMesh && Part != WhipMesh && Part != BeaconMesh)
			{
				Part->SetVisibility(false);
				PartsHiddenByTug.Add(Part);
			}
		}
	}
	else
	{
		for (const TWeakObjectPtr<UPrimitiveComponent>& Part : PartsHiddenByTug)
		{
			if (UPrimitiveComponent* Shown = Part.Get())
			{
				Shown->SetVisibility(true);
			}
		}
		PartsHiddenByTug.Reset();
	}
	ApplyFloatPartVisibility(NetState.bFloatRing && (IsAdrift() || NetState.bTugCalled));
}

void UOutsideStateComponent::UpdateRingDeflate()
{
	using namespace TTMOutsideStateLocal;

	if (!RingMesh || !RingMesh->IsVisible())
	{
		return;
	}
	// Art Review 3 item 2: the bubble is on whenever the ring is (a stage swap only changes the ring and moves the whip)
	if (HelmetMesh && !HelmetMesh->IsVisible())
	{
		HelmetMesh->SetVisibility(true);
	}
	// Brief 5b: four steps over the float timer (Full, Half, Low, Flat; Flat through the tug wait)
	const float SecondsLeft = IsBeaconRunning() ? GetBeaconSecondsLeft() : (NetState.bTugCalled ? 0.0f : TNumericLimits<float>::Max());
	const int32 Stage = OutsideRingStageFor(SecondsLeft, NetState.bTugCalled);
	// Switch-on S2: the balloon-neck squeal at the ring's Valve on each step down (not for the stage first seen)
	if (Stage != SqueakedRingStage)
	{
		if (SqueakedRingStage >= 0 && Stage > SqueakedRingStage)
		{
			if (USoundBase* Squeal = TTMEva::LoadEvaSfx(TEXT("SFX_FloatSqueal")))
			{
				const FVector At = RingMesh->DoesSocketExist(OutsideRingValveSocket) ? RingMesh->GetSocketLocation(OutsideRingValveSocket)
					: RingMesh->GetComponentLocation();
				UGameplayStatics::PlaySoundAtLocation(this, Squeal, At, OutsideFloatSquealVolume);
			}
		}
		SqueakedRingStage = Stage;
	}
	if (Stage != ShownRingStage)
	{
		ShownRingStage = Stage;
		if (bRingIsKit && RingStageMeshes.IsValidIndex(Stage) && RingStageMeshes[Stage])
		{
			// The whip rides the stage's own Whip socket (it droops further each step)
			RingMesh->SetStaticMesh(RingStageMeshes[Stage]);
			if (WhipMesh && RingMesh->DoesSocketExist(OutsideWhipSocket))
			{
				WhipMesh->AttachToComponent(RingMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, OutsideWhipSocket);
			}
		}
		else if (!bRingIsKit)
		{
			const float Squash = FMath::Lerp(1.0f, OutsideRingFlatScale, Stage / 3.0f);
			RingMesh->SetRelativeScale3D(FVector(RingFullScale.X, RingFullScale.Y, RingFullScale.Z * Squash));
		}
	}
	// The beacon blinks 1 Hz with the suit beacon's clock (the HUD marker's chip blinks in step)
	if (BeaconMesh && BeaconOffMesh && BeaconOnMesh)
	{
		const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		const double Clock = GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
		UStaticMesh* Wanted = TTMEva::IsAdriftBlinkOn(Clock, AEvaAirlock::GetTuningFor(this)) ? BeaconOnMesh.Get() : BeaconOffMesh.Get();
		if (BeaconMesh->GetStaticMesh() != Wanted)
		{
			BeaconMesh->SetStaticMesh(Wanted);
		}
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
			: FText::Format(LOCTEXT("TugRadioNow", "HONK HONK! Tug #7 has {0}. Back aboard with you."), FText::FromString(Who));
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
		Line += FString::Printf(TEXT(" (%s%s)"), OutsideCauseName(NetState.Cause), NetState.bFloatRing ? TEXT(", float ring") : TEXT(""));
	}
	if (NetState.bRescueBonusPaid)
	{
		Line += TEXT(" | rescue bonus paid");
	}
	if (bStowaway)
	{
		Line += TEXT(" | stowaway");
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
	// Server: the world's record too (a rejoined player's new pawn starts with the flag clear)
	const UOutsideStateRecords* Records = UOutsideStateRecords::Get(this);
	const FString Key = UOutsideStateRecords::MakePersonKey(GetOwner());
	const bool bFiled = NetState.bReportFiled || (Records && Records->HasReport(Key));
	Line += bFiled ? TEXT(" | report filed") : TEXT(" | no report");
	Line += FString::Printf(TEXT(" [%s]"), *Key);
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
