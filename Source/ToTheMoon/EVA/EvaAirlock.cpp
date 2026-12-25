// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaAirlock.h"
#include "EVA/EvaHullPlateRack.h"
#include "EVA/EvaJobTypes.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitColours.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaSuitLocker.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/HoldVolume.h"
#include "Passengers/InFlightEventComponent.h"
#include "Passengers/PaperCup.h"
#include "Passengers/PassengerCharacter.h"
#include "Physics/PeoplePullComponent.h"
#include "Physics/CargoCrate.h"
#include "Physics/HoldCart.h"
#include "Preflight/HoldDoor.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Repair/RepairTool.h"
#include "TimerManager.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "ToTheMoonGameMode.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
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
#include "UObject/ConstructorHelpers.h"
#include "Vitals/CrewVitalsComponent.h"

#define LOCTEXT_NAMESPACE "EvaAirlock"

namespace TTMEvaAirlockLocal
{
	const TCHAR* const EvaAirlockCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const FColor EvaAirlockLabelInk(0x1E, 0x22, 0x2B);

	/** Room half size (cm): 2.5 x 2.1 x 2.5 m, the art's SM_Airlock_Room (AF X -85..125, Y -25..-275, Z 0..250). */
	const FVector EvaAirlockRoomExtent(125.0f, 105.0f, 125.0f);

	/** The art's frames in this actor's frame (Art/FirstPlayable/README.md "EVA"): AF (the inner door's axis on the hold
	 *  wall's inner face) is at (-150, -20, 0) turned +90 (AF +X = actor +Y, AF -Y = actor +X); the hatch frame's pivot
	 *  (AF (20, -275, 125), +X out) is at (125, 0, 125). The inner door's opening is 100 x 200 at AF X 0, Z 5..205, in
	 *  a 25 cm wall; the hatch's is r 100 at Z 125 in a 15 cm wall. */
	const FVector EvaAirlockArtFrameAt(-150.0f, -20.0f, 0.0f);
	const FVector EvaAirlockHatchFrameAt(125.0f, 0.0f, 125.0f);
	const FVector EvaAirlockInnerBlockerAt(-137.5f, -20.0f, 105.0f);
	const FVector EvaAirlockInnerBlockerExtent(12.5f, 52.0f, 102.0f);
	const FVector EvaAirlockHatchBlockerAt(132.5f, 0.0f, 125.0f);
	const FVector EvaAirlockHatchBlockerExtent(7.5f, 100.0f, 100.0f);

	/** The art's sockets (README "Sockets that code uses"). */
	const FName EvaAirlockSocketHinge(TEXT("Hinge"));
	const FName EvaAirlockSocketWheelHold(TEXT("Wheel_Hold"));
	const FName EvaAirlockSocketWheelRoom(TEXT("Wheel_Room"));
	const FName EvaAirlockSocketFrost(TEXT("Frost"));
	const FName EvaAirlockSocketSafeHold(TEXT("Lamp_Safe_Hold"));
	const FName EvaAirlockSocketSafeRoom(TEXT("Lamp_Safe_Room"));
	const FName EvaAirlockSocketVacuumHold(TEXT("Lamp_Vacuum_Hold"));
	const FName EvaAirlockSocketVacuumRoom(TEXT("Lamp_Vacuum_Room"));
	const FName EvaAirlockSocketHomeLamp(TEXT("HomeLamp"));

	/** The porthole frost stage for the cycle: 1 / 2 / 3 at 30 / 60 / 90 % of the cycle out, all three while the hatch
	 *  is open, and back down through the cycle in. */
	int32 EvaAirlockFrostLevel(EEvaAirlockCycle Cycle, float StepProgress01)
	{
		auto Level = [](float P) { return P >= 0.9f ? 3 : (P >= 0.6f ? 2 : (P >= 0.3f ? 1 : 0)); };
		switch (Cycle)
		{
		case EEvaAirlockCycle::Depressurising:	return Level(StepProgress01);
		case EEvaAirlockCycle::HatchOpen:		return 3;
		case EEvaAirlockCycle::Repressurising:	return Level(1.0f - StepProgress01);
		default:								return 0;
		}
	}

	void EvaAirlockSetArtMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh)
	{
		if (Component && Component->GetStaticMesh() != Mesh)
		{
			Component->SetStaticMesh(Mesh);
		}
	}

	void EvaAirlockPlay(const UObject* WorldContext, USoundBase* Sound, const FVector& At)
	{
		if (Sound)
		{
			UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, At);
		}
	}

	/** Set-down slots across the room (cm along Y from the centre), how many, and how close (cm, flat) another
	 *  character may stand before a spot counts as taken. */
	constexpr float EvaAirlockSetDownSpreadCm = 60.0f;
	/** Hold mode: set-down rows back from the rear door (60 cm apart) before the hold runs out. */
	constexpr int32 EvaAirlockSetDownHoldRows = 12;
	/** F6e-2: the pilot panel's CREW OUTSIDE line shows each spacewalker's tank in steps of this (percent, rounded down). */
	constexpr int32 EvaAirlockJetsStepPercent = 5;

	/** MissionStart: seconds before the set-down and suit return (after every prop has been reset and settled). */
	constexpr float EvaAirlockMissionStartSetDownDelay = 0.3f;
	/** The set-down probe: a standing capsule this wide when the character's own is unknown, lifted this far off the
	 *  floor (so the floor itself never counts as in the way). */
	constexpr float EvaAirlockSetDownProbeRadiusCm = 42.0f;
	constexpr float EvaAirlockSetDownProbeLiftCm = 4.0f;
	constexpr float EvaAirlockSetDownClearCm = 50.0f;

	/** Hatch overboard check period (s), and the fastest a loose item honestly moves (cm/s): more between two checks
	 *  is a teleport (a reset, sent home), not a trip through the hatch. */
	constexpr float EvaAirlockOverboardPeriod = 0.25f;
	constexpr double EvaAirlockOverboardMaxSpeedCmS = 3000.0;

	/** The overboard safety net (cm): a loose item this far below the ship's lowest point, or this far from the ship's
	 *  bounds, is gone, however it got there (nothing falls forever unbilled). */
	constexpr double EvaAirlockOverboardFallBelowCm = 500.0;
	constexpr double EvaAirlockOverboardStrayCm = 6000.0;

	/** The LOOSE CARGO count's period (s), and where a spot "just outside" the rear door is (cm past its plane). */
	constexpr float EvaAirlockLooseCargoPeriod = 0.5f;

	/** Stage 9: a due lever auto cycle in that is refused (a line out past the door, someone in the doorway) tries
	 *  again this often (s). */
	constexpr float EvaAirlockLeverAutoRetrySeconds = 2.0f;

	/** Stage 9: Gibby's jingle and line come this long after the lever's burst. */
	constexpr float EvaAirlockJingleDelaySeconds = 0.6f;

	/** Stage 9: the lever's nav mode refusal (plan section 6). */
	FText EvaAirlockLeverNavRefusal(EShipNavMode Mode)
	{
		const bool bLaunching = Mode == EShipNavMode::Ascent || Mode == EShipNavMode::Taxi || Mode == EShipNavMode::TakeoffRoll
			|| Mode == EShipNavMode::Climb;
		return bLaunching
			? LOCTEXT("LeverRefuseLaunch", "[Ship] Not during launch.")
			: LOCTEXT("LeverRefuseDocked", "[Ship] Docked: please use the door like a normal airline.");
	}
	constexpr float EvaAirlockOutsideDoorCm = 130.0f;
	/** Capsule centre height of a set-down above the hold floor (cm). */
	constexpr float EvaAirlockSetDownHeightCm = 98.0f;

	/** AEvaAirlock::Get's per-world cache (the HUD and the lamps ask every frame): the airlock, and when a world with
	 *  none was last searched (searched again at most once a second). */
	struct FEvaAirlockCacheEntry
	{
		TWeakObjectPtr<AEvaAirlock> Airlock;
		double LastSearchTime = -1000.0;
	};
	TMap<TWeakObjectPtr<const UWorld>, FEvaAirlockCacheEntry> EvaAirlockCache;

	/** A character's name for lines: the player's name, else the actor's. */
	FString EvaAirlockWho(const ACharacter* Character)
	{
		const APlayerState* PS = Character ? Character->GetPlayerState() : nullptr;
		return PS ? PS->GetPlayerName() : GetNameSafe(Character);
	}

	/** Is a character's capsule touching an (unscaled-extent) box component's volume? */
	bool EvaAirlockCapsuleTouchesBox(const UBoxComponent* Box, const ACharacter* Character)
	{
		if (!Box || !Character)
		{
			return false;
		}
		const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 34.0f;
		const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
		const FVector Local = Box->GetComponentTransform().InverseTransformPositionNoScale(Character->GetActorLocation());
		const FVector Extent = Box->GetScaledBoxExtent();
		return FMath::Abs(Local.X) <= Extent.X + Radius && FMath::Abs(Local.Y) <= Extent.Y + Radius && FMath::Abs(Local.Z) <= Extent.Z + HalfHeight;
	}

	void EvaAirlockSetBlocker(UBoxComponent* Box, bool bBlocking)
	{
		if (Box)
		{
			Box->SetCollisionEnabled(bBlocking ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
	}

	/** The nav mode's refusal for opening the hatch outside Flight. */
	FText EvaAirlockNavRefusal(EShipNavMode Mode)
	{
		switch (Mode)
		{
		case EShipNavMode::Docked:
			return LOCTEXT("RefuseDocked", "[Ship] No cycling at the dock: there's air out there. Use the door button like a normal person.");
		case EShipNavMode::Docking:
			return LOCTEXT("RefuseDocking", "[Ship] No cycling while we dock. Everybody in, please.");
		case EShipNavMode::Ascent:
			return LOCTEXT("RefuseAscent", "[Ship] No cycling while we climb. Wait for cruise.");
		case EShipNavMode::Taxi:
			return LOCTEXT("RefuseTaxi", "[Ship] No cycling on the taxiway: there's air out there. Use the door button like a normal person.");
		case EShipNavMode::TakeoffRoll:
			return LOCTEXT("RefuseTakeoffRoll", "[Ship] No cycling on the takeoff roll. Hold on to something!");
		case EShipNavMode::Climb:
			return LOCTEXT("RefuseClimb", "[Ship] No cycling in the climb. Wait for cruise.");
		case EShipNavMode::Parked:
		default:
			return LOCTEXT("RefuseParked", "[Ship] No cycling on the pad: there's air out there. Use the door button like a normal person.");
		}
	}
}

AEvaAirlock::AEvaAirlock()
{
	using namespace TTMEvaAirlockLocal;

	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(10.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// The room: a pure math volume (ContainsPoint), no collision and no overlap events
	RoomBox = CreateDefaultSubobject<UBoxComponent>(TEXT("RoomBox"));
	RoomBox->SetupAttachment(Root);
	RoomBox->SetBoxExtent(EvaAirlockRoomExtent);
	RoomBox->SetRelativeLocation(FVector(0.0f, 0.0f, EvaAirlockRoomExtent.Z));
	RoomBox->SetCollisionProfileName(TEXT("NoCollision"));
	RoomBox->SetGenerateOverlapEvents(false);
	RoomBox->SetCanEverAffectNavigation(false);
	RoomBox->ShapeColor = FColor(0x3A, 0x86, 0xFF);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> AirlockCylinder(EvaAirlockCylinderPath);

	auto MakeLeaf = [this](const TCHAR* Name, USceneComponent* Parent, float DiameterCm, float CentreZ)
	{
		UStaticMeshComponent* Leaf = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Leaf->SetupAttachment(Parent);
		Leaf->SetStaticMesh(AirlockCylinder.Get());
		// The basic cylinder is 100 cm across and 100 tall, axis +Z: turned so its axis runs along X (through the wall)
		Leaf->SetRelativeLocationAndRotation(FVector(0.0f, 55.0f, CentreZ), FRotator(90.0f, 0.0f, 0.0f));
		Leaf->SetRelativeScale3D(FVector(DiameterCm / 100.0f, DiameterCm / 100.0f, 0.08f));
		// Swings every frame while it moves: never collides (the blocker box stands in, Docs/Gotchas.md)
		Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Leaf->SetCanEverAffectNavigation(false);
		return Leaf;
	};

	auto MakeBlocker = [this](const TCHAR* Name, const FVector& At, const FVector& Extent)
	{
		UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(Name);
		Box->SetupAttachment(Root);
		Box->SetBoxExtent(Extent);
		Box->SetRelativeLocation(At);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetGenerateOverlapEvents(false);
		Box->SetCanEverAffectNavigation(false);
		return Box;
	};

	InnerDoorHinge = CreateDefaultSubobject<USceneComponent>(TEXT("InnerDoorHinge"));
	InnerDoorHinge->SetupAttachment(Root);
	// The placeholder leaves sit in the art's openings (the inner door 20 cm toward -Y, the hatch centred at Z 125)
	InnerDoorHinge->SetRelativeLocation(FVector(-EvaAirlockRoomExtent.X, EvaAirlockInnerBlockerAt.Y - 55.0f, 0.0f));
	InnerDoorLeaf = MakeLeaf(TEXT("InnerDoorLeaf"), InnerDoorHinge, 110.0f, EvaAirlockInnerBlockerAt.Z);
	InnerDoorBlocker = MakeBlocker(TEXT("InnerDoorBlocker"), EvaAirlockInnerBlockerAt, EvaAirlockInnerBlockerExtent);

	OuterHatchHinge = CreateDefaultSubobject<USceneComponent>(TEXT("OuterHatchHinge"));
	OuterHatchHinge->SetupAttachment(Root);
	OuterHatchHinge->SetRelativeLocation(FVector(EvaAirlockRoomExtent.X, -55.0f, 0.0f));
	OuterHatchLeaf = MakeLeaf(TEXT("OuterHatchLeaf"), OuterHatchHinge, 190.0f, EvaAirlockHatchBlockerAt.Z);
	OuterHatchBlocker = MakeBlocker(TEXT("OuterHatchBlocker"), EvaAirlockHatchBlockerAt, EvaAirlockHatchBlockerExtent);

	// F6a art (ApplyArt sets the meshes once imported; until then these draw nothing). Only the door frame collides
	// (its jambs, head and sill); the leaves swing every frame and never collide (the blockers stand in).
	auto MakeArt = [this](const TCHAR* Name, USceneComponent* Parent, bool bCollides)
	{
		UStaticMeshComponent* Art = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Art->SetupAttachment(Parent);
		if (bCollides)
		{
			Art->SetCollisionProfileName(TEXT("BlockAll"));
		}
		else
		{
			Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Art->SetGenerateOverlapEvents(false);
		Art->SetCanEverAffectNavigation(false);
		return Art;
	};
	ArtFrame = CreateDefaultSubobject<USceneComponent>(TEXT("ArtFrame"));
	ArtFrame->SetupAttachment(Root);
	ArtFrame->SetRelativeLocationAndRotation(EvaAirlockArtFrameAt, FRotator(0.0f, 90.0f, 0.0f));
	InnerDoorFrameArt = MakeArt(TEXT("InnerDoorFrameArt"), ArtFrame, true);
	InnerDoorLeafArt = MakeArt(TEXT("InnerDoorLeafArt"), InnerDoorFrameArt, false);
	InnerWheelHoldArt = MakeArt(TEXT("InnerWheelHoldArt"), InnerDoorLeafArt, false);
	InnerWheelRoomArt = MakeArt(TEXT("InnerWheelRoomArt"), InnerDoorLeafArt, false);
	FrostArt = MakeArt(TEXT("FrostArt"), InnerDoorLeafArt, false);
	SealLensSafeHold = MakeArt(TEXT("SealLensSafeHold"), InnerDoorFrameArt, false);
	SealLensSafeRoom = MakeArt(TEXT("SealLensSafeRoom"), InnerDoorFrameArt, false);
	SealLensVacuumHold = MakeArt(TEXT("SealLensVacuumHold"), InnerDoorFrameArt, false);
	SealLensVacuumRoom = MakeArt(TEXT("SealLensVacuumRoom"), InnerDoorFrameArt, false);
	OuterHatchFrameArt = MakeArt(TEXT("OuterHatchFrameArt"), Root, false);
	OuterHatchFrameArt->SetRelativeLocation(EvaAirlockHatchFrameAt);
	OuterHatchLeafArt = MakeArt(TEXT("OuterHatchLeafArt"), OuterHatchFrameArt, false);
	HatchHomeLampArt = MakeArt(TEXT("HatchHomeLampArt"), OuterHatchFrameArt, false);

	InsideSpot = CreateDefaultSubobject<USceneComponent>(TEXT("InsideSpot"));
	InsideSpot->SetupAttachment(Root);
	InsideSpot->SetRelativeLocation(FVector(0.0f, 0.0f, 98.0f));

	OutsideSpot = CreateDefaultSubobject<USceneComponent>(TEXT("OutsideSpot"));
	OutsideSpot->SetupAttachment(Root);
	OutsideSpot->SetRelativeLocation(FVector(EvaAirlockRoomExtent.X + 130.0f, 0.0f, 110.0f));

	// "AIRLOCK" above the inner door, read from the hold
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocationAndRotation(FVector(EvaAirlockArtFrameAt.X - 8.0f, EvaAirlockInnerBlockerAt.Y, 215.0f), FRotator(0.0f, 180.0f, 0.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(14.0f);
	Label->SetTextRenderColor(EvaAirlockLabelInk);
	Label->SetText(LOCTEXT("AirlockLabel", "AIRLOCK"));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCanEverAffectNavigation(false);
}

void AEvaAirlock::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// The art shows while placing in the editor too; so does the room fitted over the hold
	FitToOuterDoor();
	ApplyArt();
	RefreshArtPose(0.0f);
}

void AEvaAirlock::ApplyArt()
{
	using namespace TTMEvaAirlockLocal;

	// The inner door: frame and leaf together, or neither (the leaf carries the wheels and the frost)
	UStaticMesh* DoorFrame = TTMEva::LoadEvaArt(TEXT("SM_Airlock_InnerDoor_Frame"));
	UStaticMesh* DoorLeaf = TTMEva::LoadEvaArt(TEXT("SM_Airlock_InnerDoor_Leaf"));
	bDoorArt = DoorFrame && DoorLeaf && InnerDoorFrameArt && InnerDoorLeafArt;
	if (bDoorArt)
	{
		EvaAirlockSetArtMesh(InnerDoorFrameArt, DoorFrame);
		EvaAirlockSetArtMesh(InnerDoorLeafArt, DoorLeaf);
		// README: the leaf's hinge is AF (-58, +8.5, 0)
		TTMEva::AttachEvaArt(InnerDoorLeafArt, InnerDoorFrameArt, EvaAirlockSocketHinge, FTransform(FVector(-58.0f, 8.5f, 0.0f)));
		UStaticMesh* Wheel = TTMEva::LoadEvaArt(TEXT("SM_Airlock_InnerDoor_Wheel"));
		EvaAirlockSetArtMesh(InnerWheelHoldArt, Wheel);
		EvaAirlockSetArtMesh(InnerWheelRoomArt, Wheel);
		TTMEva::AttachEvaArt(InnerWheelHoldArt, InnerDoorLeafArt, EvaAirlockSocketWheelHold);
		TTMEva::AttachEvaArt(InnerWheelRoomArt, InnerDoorLeafArt, EvaAirlockSocketWheelRoom);
		TTMEva::AttachEvaArt(FrostArt, InnerDoorLeafArt, EvaAirlockSocketFrost);
		FrostMeshes.Reset();
		for (const TCHAR* Name : { TEXT("SM_Airlock_Porthole_Frost_1"), TEXT("SM_Airlock_Porthole_Frost_2"), TEXT("SM_Airlock_Porthole_Frost_3") })
		{
			FrostMeshes.Add(TTMEva::LoadEvaArt(Name));
		}
		LensGreenOff = TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Green_Off"));
		LensGreenOn = TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Green_On"));
		LensRedOff = TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Red_Off"));
		LensRedOn = TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Red_On"));
		TTMEva::AttachEvaArt(SealLensSafeHold, InnerDoorFrameArt, EvaAirlockSocketSafeHold);
		TTMEva::AttachEvaArt(SealLensSafeRoom, InnerDoorFrameArt, EvaAirlockSocketSafeRoom);
		TTMEva::AttachEvaArt(SealLensVacuumHold, InnerDoorFrameArt, EvaAirlockSocketVacuumHold);
		TTMEva::AttachEvaArt(SealLensVacuumRoom, InnerDoorFrameArt, EvaAirlockSocketVacuumRoom);
	}

	// The outer hatch: frame and leaf together; the HOME lamp on the frame
	UStaticMesh* HatchFrame = TTMEva::LoadEvaArt(TEXT("SM_Airlock_OuterHatch_Frame"));
	UStaticMesh* HatchLeaf = TTMEva::LoadEvaArt(TEXT("SM_Airlock_OuterHatch_Leaf"));
	// Ship layout L2: with the rear door as the hatch, the airlock's own hatch is never shown
	bHatchArt = !OuterDoor && HatchFrame && HatchLeaf && OuterHatchFrameArt && OuterHatchLeafArt;
	if (bHatchArt)
	{
		EvaAirlockSetArtMesh(OuterHatchFrameArt, HatchFrame);
		EvaAirlockSetArtMesh(OuterHatchLeafArt, HatchLeaf);
		// The hinge knuckles are on the fore side of the r 100 opening (+Y here)
		TTMEva::AttachEvaArt(OuterHatchLeafArt, OuterHatchFrameArt, EvaAirlockSocketHinge, FTransform(FVector(0.0f, 100.0f, 0.0f)));
		HomeLampOff = TTMEva::LoadEvaArt(TEXT("SM_Airlock_HomeLamp_Off"));
		HomeLampOn = TTMEva::LoadEvaArt(TEXT("SM_Airlock_HomeLamp_On"));
		TTMEva::AttachEvaArt(HatchHomeLampArt, OuterHatchFrameArt, EvaAirlockSocketHomeLamp);
	}

	// Ship layout L2: in hold mode the HOME lamp is on the rear door ring (the outer hatch frame is retired)
	bRingHomeLamp = false;
	if (OuterDoor && HatchHomeLampArt)
	{
		HomeLampOff = TTMEva::LoadEvaArt(TEXT("SM_Airlock_HomeLamp_Off"));
		HomeLampOn = TTMEva::LoadEvaArt(TEXT("SM_Airlock_HomeLamp_On"));
		bRingHomeLamp = HomeLampOff && PlaceHomeLampOnRing();
	}

	// Placeholders off where the art stands in (the "AIRLOCK" sign is on the art's door frame)
	if (InnerDoorLeaf) { InnerDoorLeaf->SetVisibility(!bDoorArt); }
	if (Label) { Label->SetVisibility(!bDoorArt); }
	if (OuterHatchLeaf) { OuterHatchLeaf->SetVisibility(!bHatchArt && !OuterDoor); }
	for (UStaticMeshComponent* Art : { InnerDoorFrameArt.Get(), InnerDoorLeafArt.Get(), InnerWheelHoldArt.Get(), InnerWheelRoomArt.Get(),
		FrostArt.Get(), SealLensSafeHold.Get(), SealLensSafeRoom.Get(), SealLensVacuumHold.Get(), SealLensVacuumRoom.Get() })
	{
		if (Art) { Art->SetVisibility(bDoorArt); }
	}
	// Hold mode: no porthole frost (the inner door's porthole looks into the hold, which has its own windows)
	if (FrostArt && OuterDoor) { FrostArt->SetVisibility(false); }
	for (UStaticMeshComponent* Art : { OuterHatchFrameArt.Get(), OuterHatchLeafArt.Get() })
	{
		if (Art) { Art->SetVisibility(bHatchArt); }
	}
	if (HatchHomeLampArt) { HatchHomeLampArt->SetVisibility(bHatchArt || bRingHomeLamp); }
	ShownFrost = -1;
	ShownSealSafe = -1;
	ShownHomeLamp = -1;
}

void AEvaAirlock::RefreshArtPose(float DeltaSeconds)
{
	using namespace TTMEvaAirlockLocal;

	if (bDoorArt)
	{
		const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, InnerDoorOpen01, 2.0f);
		InnerDoorLeafArt->SetRelativeRotation(FRotator(0.0f, InnerDoorArtOpenYawDeg * Eased, 0.0f));

		// The wheels spin while someone holds a wheel control: one way to seal, the other to unseal. They share an axle,
		// so the room-side wheel (socket +X toward the room) rolls the other way in its own frame.
		WheelTurners.RemoveAll([](const TWeakObjectPtr<const UObject>& Turner) { return !Turner.IsValid(); });
		if (WheelTurners.Num() > 0 && DeltaSeconds > 0.0f)
		{
			const float Direction = NetState.bInnerSealed ? -1.0f : 1.0f;
			WheelRollDeg = FMath::Fmod(WheelRollDeg + Direction * WheelSpinDegPerSecond * DeltaSeconds, 360.0f);
		}
		InnerWheelHoldArt->SetRelativeRotation(FRotator(0.0f, 0.0f, WheelRollDeg));
		InnerWheelRoomArt->SetRelativeRotation(FRotator(0.0f, 0.0f, -WheelRollDeg));

		const int32 Frost = EvaAirlockFrostLevel(NetState.Cycle, GetStepProgress01());
		if (Frost != ShownFrost && FrostArt && !OuterDoor)
		{
			ShownFrost = Frost;
			UStaticMesh* Mesh = FrostMeshes.IsValidIndex(Frost - 1) ? FrostMeshes[Frost - 1].Get() : nullptr;
			EvaAirlockSetArtMesh(FrostArt, Mesh);
			FrostArt->SetVisibility(Mesh != nullptr);
		}

		// SAFE (green): the room is at pressure. VACUUM (red): cycling or the hatch open. Steady (only red blinks, and
		// these never do)
		const int32 Safe = NetState.Cycle == EEvaAirlockCycle::Pressurised ? 1 : 0;
		if (Safe != ShownSealSafe)
		{
			ShownSealSafe = Safe;
			UStaticMesh* Green = Safe ? (LensGreenOn ? LensGreenOn.Get() : LensGreenOff.Get()) : LensGreenOff.Get();
			UStaticMesh* Red = !Safe ? (LensRedOn ? LensRedOn.Get() : LensRedOff.Get()) : LensRedOff.Get();
			EvaAirlockSetArtMesh(SealLensSafeHold, Green);
			EvaAirlockSetArtMesh(SealLensSafeRoom, Green);
			EvaAirlockSetArtMesh(SealLensVacuumHold, Red);
			EvaAirlockSetArtMesh(SealLensVacuumRoom, Red);
		}
	}

	if (bRingHomeLamp)
	{
		const int32 Home = IsHatchOpen() ? 1 : 0;
		if (Home != ShownHomeLamp)
		{
			ShownHomeLamp = Home;
			EvaAirlockSetArtMesh(HatchHomeLampArt, Home && HomeLampOn ? HomeLampOn.Get() : HomeLampOff.Get());
		}
	}

	if (bHatchArt)
	{
		const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, OuterHatchOpen01, 2.0f);
		OuterHatchLeafArt->SetRelativeRotation(FRotator(0.0f, OuterHatchArtOpenYawDeg * Eased, 0.0f));
		const int32 Home = IsHatchOpen() ? 1 : 0;
		if (Home != ShownHomeLamp)
		{
			ShownHomeLamp = Home;
			EvaAirlockSetArtMesh(HatchHomeLampArt, Home && HomeLampOn ? HomeLampOn.Get() : HomeLampOff.Get());
		}
	}
}

void AEvaAirlock::SetWheelTurning(const UObject* By, bool bTurning)
{
	using namespace TTMEvaAirlockLocal;

	WheelTurners.RemoveAll([By](const TWeakObjectPtr<const UObject>& Turner) { return !Turner.IsValid() || Turner.Get() == By; });
	if (bTurning && By)
	{
		WheelTurners.Add(By);
	}
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay())
	{
		return;
	}
	// The wheel's ratchet plays from the door while anyone turns, and stops when they let go
	const bool bTurningNow = WheelTurners.Num() > 0;
	const bool bPlaying = IsValid(WheelAudio) && WheelAudio->IsPlaying();
	if (bTurningNow && !bPlaying && DoorWheelSound)
	{
		const FVector At = InnerDoorBlocker ? InnerDoorBlocker->GetComponentLocation() : GetActorLocation();
		WheelAudio = UGameplayStatics::SpawnSoundAtLocation(this, DoorWheelSound, At);
	}
	else if (!bTurningNow && bPlaying)
	{
		WheelAudio->FadeOut(0.15f, 0.0f);
		WheelAudio = nullptr;
	}
}

void AEvaAirlock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvaAirlock, NetState);
	DOREPLIFETIME(AEvaAirlock, Tuning);
	DOREPLIFETIME(AEvaAirlock, HauledInNames);
	DOREPLIFETIME(AEvaAirlock, LooseCargoCount);
	DOREPLIFETIME(AEvaAirlock, LeverState);
}

AEvaAirlock* AEvaAirlock::Get(const UObject* WorldContextObject)
{
	using namespace TTMEvaAirlockLocal;

	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	// Cached per world (airlocks also register themselves at BeginPlay); a world without one is searched at most once
	// a second, so the per-frame callers (HUD, lamps, tuning) never walk the actors
	FEvaAirlockCacheEntry& Entry = EvaAirlockCache.FindOrAdd(World);
	if (AEvaAirlock* Cached = Entry.Airlock.Get())
	{
		return Cached;
	}
	const double Now = World->GetRealTimeSeconds();
	if (Now - Entry.LastSearchTime < 1.0 && Now >= Entry.LastSearchTime)
	{
		return nullptr;
	}
	Entry.LastSearchTime = Now;
	// Stale worlds (PIE sessions that ended) leave the cache here
	for (auto It = EvaAirlockCache.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (TActorIterator<AEvaAirlock> It(World); It; ++It)
	{
		EvaAirlockCache.FindOrAdd(World).Airlock = *It;
		return *It;
	}
	return nullptr;
}

AEvaAirlock* AEvaAirlock::FindContaining(const UObject* WorldContextObject, const FVector& WorldPoint)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AEvaAirlock> It(World); It; ++It)
	{
		if (It->ContainsPoint(WorldPoint))
		{
			return *It;
		}
	}
	return nullptr;
}

bool AEvaAirlock::ContainsPoint(const FVector& WorldPoint) const
{
	if (!RoomBox)
	{
		return false;
	}
	const FVector Local = RoomBox->GetComponentTransform().InverseTransformPositionNoScale(WorldPoint);
	const FVector Extent = RoomBox->GetScaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FEvaAirlockTuning AEvaAirlock::GetTuningFor(const UObject* WorldContextObject)
{
	if (const AEvaAirlock* Airlock = Get(WorldContextObject))
	{
		return Airlock->Tuning;
	}
	return UMissionTemplate::OrDefaults(nullptr)->EvaAirlockTuning;
}

bool AEvaAirlock::IsCycling() const
{
	return NetState.Cycle == EEvaAirlockCycle::Depressurising || NetState.Cycle == EEvaAirlockCycle::Repressurising;
}

float AEvaAirlock::GetStepProgress01() const
{
	if (!IsCycling() || NetState.StepSeconds <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(static_cast<float>((GetServerNow() - NetState.StepStartServerTime) / NetState.StepSeconds), 0.0f, 1.0f);
}

FVector AEvaAirlock::GetInnerDoorCentre() const
{
	return InnerDoorBlocker ? InnerDoorBlocker->GetComponentLocation() : GetActorLocation();
}

void AEvaAirlock::GetHatchPlane(FVector& OutCentre, FVector& OutOutwardNormal) const
{
	// Hold mode: the rear door's plane (the blocker is the doorway box, centred on the shut leaf)
	OutOutwardNormal = bHatchOutwardSet ? HatchOutward : GetActorForwardVector();
	OutCentre = OuterHatchBlocker ? OuterHatchBlocker->GetComponentLocation() : GetActorLocation();
}

bool AEvaAirlock::IsHoldVented() const
{
	return OuterDoor ? OuterDoor->IsAirlockVented() : false;
}

bool AEvaAirlock::PlaceHomeLampOnRing()
{
	using namespace TTMEvaAirlockLocal;

	static const FName RingMeshName(TEXT("SM_ShipExt_RearDoorRing"));
	auto FindRingMesh = [](const AActor* Actor) -> const UStaticMeshComponent*
	{
		if (!Actor)
		{
			return nullptr;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName() == RingMeshName
				&& Mesh->DoesSocketExist(EvaAirlockSocketHomeLamp))
			{
				return Mesh;
			}
		}
		return nullptr;
	};

	const UStaticMeshComponent* Ring = FindRingMesh(RearDoorRing);
	UWorld* World = GetWorld();
	if (!Ring && !RearDoorRing && World)
	{
		for (TActorIterator<AActor> It(World); It && !Ring; ++It)
		{
			Ring = FindRingMesh(*It);
		}
	}
	if (!Ring || !HatchHomeLampArt)
	{
		return false;
	}
	// Placed once from the ring's socket (no cross-actor attachment): the ring and the airlock are both ship geometry
	HatchHomeLampArt->SetWorldTransform(Ring->GetSocketTransform(EvaAirlockSocketHomeLamp, RTS_World));
	return true;
}

void AEvaAirlock::FitToOuterDoor()
{
	using namespace TTMEvaAirlockLocal;

	if (!OuterDoor || !RoomBox || !OuterHatchBlocker)
	{
		bHatchOutwardSet = false;
		return;
	}
	const FTransform ActorTransform = GetActorTransform();
	const FVector DoorCentre = OuterDoor->GetDoorwayCentre();
	const FVector DoorLocal = ActorTransform.InverseTransformPositionNoScale(DoorCentre);

	// Out of the ship: the door plane's normal, turned away from the inner door
	FVector Out = OuterDoor->GetDoorPlaneNormal();
	const FVector InnerWorld = ActorTransform.TransformPositionNoScale(FVector(EvaAirlockInnerBlockerAt.X, EvaAirlockInnerBlockerAt.Y, 0.0f));
	if (FVector::DotProduct(DoorCentre - InnerWorld, Out) < 0.0)
	{
		Out = -Out;
	}
	HatchOutward = Out;
	bHatchOutwardSet = true;

	// The room: the whole hold, from the inner wall's hold face to just short of the rear door's plane (actor +X is aft)
	const float StartX = EvaAirlockInnerBlockerAt.X + EvaAirlockInnerBlockerExtent.X;
	const float EndX = FMath::Max(StartX + 50.0f, static_cast<float>(DoorLocal.X) - HoldRoomEndsShortOfDoorCm);
	RoomBox->SetBoxExtent(FVector((EndX - StartX) * 0.5f, HoldRoomHalfWidthCm, HoldRoomHeightCm * 0.5f), false);
	RoomBox->SetRelativeLocationAndRotation(FVector((StartX + EndX) * 0.5f, DoorLocal.Y, HoldRoomHeightCm * 0.5f), FRotator::ZeroRotator);

	// The doorway box (never collides: the door leaf does): "someone's in the doorway" and the hatch plane's centre
	OuterHatchBlocker->SetWorldLocationAndRotation(DoorCentre, Out.Rotation());
	OuterHatchBlocker->SetBoxExtent(RearDoorwayExtent, false);
	EvaAirlockSetBlocker(OuterHatchBlocker, false);

	// Set-downs land inside by the door, on the floor; "just outside" is past the door's plane
	const float FloorZ = static_cast<float>(GetActorLocation().Z);
	if (InsideSpot)
	{
		FVector Inside = DoorCentre - Out * SetDownInsideDoorCm;
		Inside.Z = FloorZ + EvaAirlockSetDownHeightCm;
		InsideSpot->SetWorldLocation(Inside);
	}
	if (OutsideSpot)
	{
		OutsideSpot->SetWorldLocation(DoorCentre + Out * EvaAirlockOutsideDoorCm);
	}

	// The airlock's own hatch is not used
	if (OuterHatchLeaf)
	{
		OuterHatchLeaf->SetVisibility(false);
	}
}

FVector AEvaAirlock::GetInsideSetDownLocation(int32 Slot, const AActor* Ignore) const
{
	using namespace TTMEvaAirlockLocal;
	const FVector Base = InsideSpot ? InsideSpot->GetComponentLocation() : GetActorLocation();
	// Spot N: 0 centre, 1 left, 2 right (in the hold also 3 far left, 4 far right), then the next row back toward the
	// inner door (3 rows in the small room; in the hold, rows until the hold ends)
	const int32 Lanes = OuterDoor ? 5 : 3;
	const int32 Rows = OuterDoor ? EvaAirlockSetDownHoldRows : 3;
	const int32 SpotCount = Lanes * Rows;
	auto SpotAt = [this, &Base, Lanes](int32 Index)
	{
		const int32 Lane = Index % Lanes;
		const float Offset = EvaAirlockSetDownSpreadCm * ((Lane + 1) / 2) * (Lane % 2 == 1 ? -1.0f : 1.0f);
		return Base + GetActorRightVector() * Offset - GetActorForwardVector() * (Index / Lanes) * EvaAirlockSetDownSpreadCm;
	};

	// A character's standing capsule (the one being set down, else the template's size)
	float Radius = EvaAirlockSetDownProbeRadiusCm;
	float HalfHeight = EvaAirlockSetDownHeightCm - 2.0f;
	if (const ACharacter* IgnoreCharacter = Cast<ACharacter>(Ignore); IgnoreCharacter && IgnoreCharacter->GetCapsuleComponent())
	{
		Radius = IgnoreCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius();
		HalfHeight = IgnoreCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	FCollisionQueryParams ProbeParams(SCENE_QUERY_STAT(TTMEvaSetDownProbe), false, this);
	if (Ignore)
	{
		ProbeParams.AddIgnoredActor(Ignore);
	}

	const UWorld* World = GetWorld();
	const int32 Start = FMath::Max(Slot, 0);
	int32 FirstFreeOfCrew = INDEX_NONE;
	for (int32 Step = 0; World && Step < SpotCount; ++Step)
	{
		const int32 Index = (Start + Step) % SpotCount;
		const FVector Spot = SpotAt(Index);
		if (!ContainsPoint(Spot))
		{
			continue;
		}
		bool bTaken = false;
		for (TActorIterator<ACharacter> It(const_cast<UWorld*>(World)); It && !bTaken; ++It)
		{
			bTaken = *It != Ignore && FVector::DistSquared2D(It->GetActorLocation(), Spot) < FMath::Square(EvaAirlockSetDownClearCm)
				&& FMath::Abs(It->GetActorLocation().Z - Spot.Z) < 150.0f;
		}
		if (bTaken)
		{
			continue;
		}
		if (FirstFreeOfCrew == INDEX_NONE)
		{
			FirstFreeOfCrew = Index;
		}
		// Clear of props (the hold cart, crates) and walls: a standing capsule a little over the floor touches nothing
		// that blocks pawns, and there is floor under it
		const FVector ProbeCentre(Spot.X, Spot.Y, Spot.Z - EvaAirlockSetDownHeightCm + HalfHeight + EvaAirlockSetDownProbeLiftCm);
		if (World->OverlapBlockingTestByChannel(ProbeCentre, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), ProbeParams))
		{
			continue;
		}
		FHitResult Floor;
		const FVector FloorTop(Spot.X, Spot.Y, Spot.Z - EvaAirlockSetDownHeightCm + EvaAirlockSetDownProbeLiftCm);
		if (!World->LineTraceSingleByChannel(Floor, FloorTop, FloorTop - FVector(0.0f, 0.0f, 60.0f), ECC_Pawn, ProbeParams))
		{
			continue;
		}
		return Spot;
	}
	// Nothing clear: the first spot no one stands on (the teleport's own encroachment check nudges it)
	return SpotAt(FirstFreeOfCrew != INDEX_NONE ? FirstFreeOfCrew : Start % SpotCount);
}

FVector AEvaAirlock::GetOutsideLocation() const
{
	return OutsideSpot ? OutsideSpot->GetComponentLocation() : GetActorLocation() + GetActorForwardVector() * 250.0f;
}

double AEvaAirlock::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void AEvaAirlock::GetCharactersInRoom(TArray<ACharacter*>& OutCharacters) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (IsValid(*It) && ContainsPoint(It->GetActorLocation()))
		{
			OutCharacters.Add(*It);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Rules

bool AEvaAirlock::GetCycleRefusal(FText& OutRefusal) const
{
	using namespace TTMEvaAirlockLocal;

	switch (NetState.Cycle)
	{
	case EEvaAirlockCycle::Depressurising:
	case EEvaAirlockCycle::Repressurising:
		OutRefusal = LOCTEXT("RefuseCycling", "[Ship] Airlock cycling: wait for the lamps.");
		return true;

	case EEvaAirlockCycle::Pressurised:
	{
		// Opening: only in Flight (Cruise and In-flight Events)
		const UShipNavComponent* Nav = UShipNavComponent::Get(this);
		const EShipNavMode Mode = Nav ? Nav->GetNavMode() : EShipNavMode::Parked;
		if (Mode != EShipNavMode::Flight)
		{
			OutRefusal = EvaAirlockNavRefusal(Mode);
			return true;
		}
		// Stage 11: the rear door blown or popped open in flight: CYCLE shuts it (and, with the inner door sealed, fills the
		// hold: the built cycle in), with the cycle in's own refusals; never while the burst still blows
		if (OuterDoor && !OuterDoor->IsFullyClosed())
		{
			if (UInFlightEventComponent::IsBurstRunning(this) || UPeoplePullComponent::IsPullActiveNow(this))
			{
				OutRefusal = LOCTEXT("RefuseBurstDoor", "[Ship] The draft holds the door: wait for the burst to pass.");
				return true;
			}
			if (UWorld* World = GetWorld())
			{
				for (TActorIterator<ACharacter> It(World); It; ++It)
				{
					if (TTMEvaPhysicsBridge::IsLineOutPastHatch(*It))
					{
						OutRefusal = LOCTEXT("RefuseCrewOutsideBlown", "[Ship] CREW OUTSIDE: reel them in before you shut the rear door.");
						return true;
					}
				}
				for (TActorIterator<ACharacter> It(World); It; ++It)
				{
					if (EvaAirlockCapsuleTouchesBox(OuterHatchBlocker, *It))
					{
						OutRefusal = LOCTEXT("RefuseDoorwayBlown", "[Ship] Someone's in the doorway: in or out, please.");
						return true;
					}
				}
			}
			return false;
		}
		if (!NetState.bInnerSealed)
		{
			OutRefusal = LOCTEXT("RefuseInnerOpen", "[Ship] INNER DOOR OPEN: seal the wheel door first.");
			return true;
		}
		// The safe cycle is never a free jettison: nobody unsuited in the room (crew, passenger or stowaway)
		TArray<ACharacter*> InRoom;
		GetCharactersInRoom(InRoom);
		for (const ACharacter* Character : InRoom)
		{
			const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
			if (!Suit || !Suit->IsSuited())
			{
				OutRefusal = OuterDoor
					? LOCTEXT("RefuseUnsuitedHold", "[Ship] UNSUITED PERSON IN THE HOLD: suit up at the EVA station (cabin, by the hold door) or step out.")
					: LOCTEXT("RefuseUnsuited", "[Ship] UNSUITED PERSON IN AIRLOCK: everyone in there needs a suit.");
				return true;
			}
		}
		// The first trip out is always safe: every suited person in the room is clipped on
		for (const ACharacter* Character : InRoom)
		{
			if (!TTMEvaPhysicsBridge::IsClipped(Character))
			{
				OutRefusal = OuterDoor
					? LOCTEXT("RefuseClipOnHold", "[Ship] CLIP ON FIRST: hold Use on a D-ring by the rear door.")
					: LOCTEXT("RefuseClipOn", "[Ship] CLIP ON FIRST: hold Use on the D-ring by the hatch.");
				return true;
			}
		}
		return false;
	}

	case EEvaAirlockCycle::HatchOpen:
	{
		// Stage 9: a lever cycle leaves the hold HatchOpen while its burst still blows: the door waits for it
		if (UInFlightEventComponent::IsBurstRunning(this) || UPeoplePullComponent::IsPullActiveNow(this))
		{
			OutRefusal = LOCTEXT("RefuseBurstHatchOpen", "[Ship] The draft holds the door: wait for the burst to pass.");
			return true;
		}
		// Closing: never on a clipped line that runs out past the hatch (an adrift spacewalker doesn't block it)
		UWorld* World = GetWorld();
		if (World)
		{
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				if (TTMEvaPhysicsBridge::IsLineOutPastHatch(*It))
				{
					OutRefusal = OuterDoor
						? LOCTEXT("RefuseCrewOutsideHold", "[Ship] CREW OUTSIDE: reel them in before you shut the rear door.")
						: LOCTEXT("RefuseCrewOutside", "[Ship] CREW OUTSIDE: reel them in before you shut the hatch.");
					return true;
				}
			}
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				if (EvaAirlockCapsuleTouchesBox(OuterHatchBlocker, *It))
				{
					OutRefusal = OuterDoor
						? LOCTEXT("RefuseDoorway", "[Ship] Someone's in the doorway: in or out, please.")
						: LOCTEXT("RefuseHatchway", "[Ship] Someone's in the hatchway: in or out, please.");
					return true;
				}
			}
		}
		return false;
	}

	default:
		return false;
	}
}

bool AEvaAirlock::GetWheelRefusal(FText& OutRefusal) const
{
	using namespace TTMEvaAirlockLocal;

	if (IsCycling())
	{
		OutRefusal = LOCTEXT("RefuseWheelCycling", "[Ship] The wheel is locked while the airlock cycles.");
		return true;
	}
	// Stage 11: the burst slams the inner door against its frame: nobody turns the wheel either way until it passes
	if (UInFlightEventComponent::IsBurstRunning(this) || UPeoplePullComponent::IsPullActiveNow(this))
	{
		OutRefusal = LOCTEXT("RefuseWheelBurst", "[Ship] The draft holds the door: wait for the burst to pass.");
		return true;
	}
	if (NetState.bInnerSealed)
	{
		// Unseal: only with air on both sides
		if (NetState.Cycle != EEvaAirlockCycle::Pressurised)
		{
			OutRefusal = OuterDoor
				? LOCTEXT("RefuseNoAirHold", "[Ship] No air in the hold: CYCLE to shut the rear door and fill it first.")
				: LOCTEXT("RefuseNoAir", "[Ship] No air in the airlock: CYCLE to shut the hatch and fill it first.");
			return true;
		}
		// Stage 11: nor onto a hold whose rear door is open to space
		if (IsRearDoorOpenInFlight())
		{
			OutRefusal = LOCTEXT("RefuseRearDoorOpen", "[Ship] The rear door is open to space: CYCLE to shut it and fill the hold first.");
			return true;
		}
		return false;
	}
	// Seal: nobody in the doorway
	UWorld* World = GetWorld();
	if (World)
	{
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			if (EvaAirlockCapsuleTouchesBox(InnerDoorBlocker, *It))
			{
				OutRefusal = LOCTEXT("RefuseInnerDoorway", "[Ship] Mind the door: someone is standing in the doorway.");
				return true;
			}
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Server

bool AEvaAirlock::ServerPressCycle(APlayerController* By, FText& OutRefusal, bool bSkipTimer, bool bForce)
{
	if (!HasAuthority())
	{
		return false;
	}
	const FString Who = GetNameSafe(By ? By->PlayerState.Get() : nullptr);
	if (!bForce && GetCycleRefusal(OutRefusal))
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] CYCLE by %s refused: %s"), *Who, *OutRefusal.ToString());
		return false;
	}

	// Stage 11: the rear door blown or popped open in flight: CYCLE shuts it. Inner door sealed: the built cycle in
	// (the door slides shut and latches, the hold fills). Inner door open: the door shuts and latches; there is no step
	// (the cabin's air never left the hold for good).
	if (NetState.Cycle == EEvaAirlockCycle::Pressurised && OuterDoor && !OuterDoor->IsFullyClosed())
	{
		if (NetState.bInnerSealed)
		{
			NetState.Cycle = EEvaAirlockCycle::Repressurising;
			NetState.StepStartServerTime = GetServerNow();
			NetState.StepSeconds = FMath::Max(Tuning.RepressuriseSeconds, 0.1f);
			UE_LOG(LogEVA, Log, TEXT("[EVA] CYCLE by %s on the open rear door: shutting it, repressurising the hold %.1f s%s."), *Who,
				NetState.StepSeconds, bSkipTimer ? TEXT(" (skipped)") : TEXT(""));
		}
		else
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] CYCLE by %s on the open rear door: shutting and latching it (inner door open: no step)."), *Who);
		}
		OuterDoor->AirlockShut(bSkipTimer);
		CommitState(TEXT("cycle: shut the open rear door"));
		if (bSkipTimer && IsCycling())
		{
			ServerFinishStep();
		}
		return true;
	}

	switch (NetState.Cycle)
	{
	case EEvaAirlockCycle::Pressurised:
		NetState.Cycle = EEvaAirlockCycle::Depressurising;
		NetState.bInnerSealed = true;
		NetState.StepStartServerTime = GetServerNow();
		NetState.StepSeconds = FMath::Max(Tuning.DepressuriseSeconds, 0.1f);
		UE_LOG(LogEVA, Log, TEXT("[EVA] CYCLE out by %s: depressurising %.1f s%s."), *Who, NetState.StepSeconds, bSkipTimer ? TEXT(" (skipped)") : TEXT(""));
		// Loose things in the hold: warned, never refused (Docs/ShipLayout_Plan.md section 5): the air goes out first, so
		// nothing is blown out, but a bank or a rock hit can slide them out of the open door
		ServerUpdateLooseCargo();
		if (LooseCargoCount > 0)
		{
			const FString What = OuterDoor ? FString(TEXT("hold")) : FString(TEXT("airlock"));
			ServerTellEveryone(LooseCargoCount == 1
				? FString::Printf(TEXT("[Ship] 1 loose crate in the %s. Strap it or wave goodbye."), *What)
				: FString::Printf(TEXT("[Ship] %d loose crates in the %s. Strap them or wave goodbye."), static_cast<int32>(LooseCargoCount), *What));
			UE_LOG(LogEVA, Log, TEXT("[EVA] CYCLE out with %d loose item(s) in the room: warned."), static_cast<int32>(LooseCargoCount));
		}
		break;
	case EEvaAirlockCycle::HatchOpen:
		NetState.Cycle = EEvaAirlockCycle::Repressurising;
		NetState.StepStartServerTime = GetServerNow();
		NetState.StepSeconds = FMath::Max(Tuning.RepressuriseSeconds, 0.1f);
		UE_LOG(LogEVA, Log, TEXT("[EVA] CYCLE in by %s: hatch shut, repressurising %.1f s%s."), *Who, NetState.StepSeconds, bSkipTimer ? TEXT(" (skipped)") : TEXT(""));
		if (OuterDoor)
		{
			// The rear door slides shut and latches itself once it is shut (a cycle in fixes a skipped latch check)
			OuterDoor->AirlockShut(false);
		}
		break;
	default:
		// Cycling (only reached with bForce): skip to the end of the step
		break;
	}
	CommitState(TEXT("cycle"));
	if (bSkipTimer || (bForce && IsCycling()))
	{
		ServerFinishStep();
	}
	return true;
}

bool AEvaAirlock::ServerToggleInnerSeal(APlayerController* By, FText& OutRefusal, bool bForce)
{
	if (!HasAuthority())
	{
		return false;
	}
	const FString Who = GetNameSafe(By ? By->PlayerState.Get() : nullptr);
	if (!bForce && GetWheelRefusal(OutRefusal))
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] Inner wheel by %s refused: %s"), *Who, *OutRefusal.ToString());
		return false;
	}
	if (bForce && NetState.bInnerSealed && NetState.Cycle != EEvaAirlockCycle::Pressurised)
	{
		OutRefusal = LOCTEXT("RefuseForceUnseal", "[Ship] Not even debug opens the inner door onto vacuum: EvaCycle close first.");
		return false;
	}
	NetState.bInnerSealed = !NetState.bInnerSealed;
	UE_LOG(LogEVA, Log, TEXT("[EVA] Inner door %s by %s."), NetState.bInnerSealed ? TEXT("sealed") : TEXT("unsealed and open"), *Who);
	CommitState(TEXT("wheel"));
	return true;
}

void AEvaAirlock::ServerForceState(EEvaAirlockCycle Cycle, bool bInnerSealed, const TCHAR* Why)
{
	if (!HasAuthority())
	{
		return;
	}
	const bool bWasOpen = NetState.Cycle == EEvaAirlockCycle::HatchOpen;
	NetState.Cycle = Cycle;
	NetState.bInnerSealed = Cycle != EEvaAirlockCycle::Pressurised ? true : bInnerSealed;
	if (IsCycling())
	{
		NetState.StepStartServerTime = GetServerNow();
		NetState.StepSeconds = FMath::Max(Cycle == EEvaAirlockCycle::Depressurising ? Tuning.DepressuriseSeconds : Tuning.RepressuriseSeconds, 0.1f);
	}
	else
	{
		NetState.StepStartServerTime = 0.0;
		NetState.StepSeconds = 0.0f;
	}
	if (Cycle == EEvaAirlockCycle::HatchOpen && !bWasOpen)
	{
		NetState.HatchOpenCount = static_cast<uint8>(FMath::Min<int32>(NetState.HatchOpenCount + 1, 255));
	}
	if (OuterDoor)
	{
		// The rear door follows: open for HatchOpen, shut and latched with air, sliding shut while repressurising
		if (Cycle == EEvaAirlockCycle::HatchOpen)
		{
			if (OuterDoor->IsClosingOrClosed() || !OuterDoor->IsAirlockVented())
			{
				OuterDoor->AirlockOpen();
			}
		}
		else if (Cycle == EEvaAirlockCycle::Repressurising)
		{
			OuterDoor->AirlockShut(false);
		}
		else if (Cycle == EEvaAirlockCycle::Pressurised && OuterDoor->IsAirlockVented())
		{
			OuterDoor->AirlockShut(false);
			OuterDoor->SetAirlockVented(false);
		}
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Airlock set to %s, inner door %s (%s)."), TTMEva::CycleWord(NetState.Cycle),
		NetState.bInnerSealed ? TEXT("sealed") : TEXT("open"), Why);
	CommitState(Why);
}

void AEvaAirlock::ServerFinishStep()
{
	if (!HasAuthority() || !IsCycling())
	{
		return;
	}
	if (NetState.Cycle == EEvaAirlockCycle::Depressurising)
	{
		NetState.Cycle = EEvaAirlockCycle::HatchOpen;
		NetState.HatchOpenCount = static_cast<uint8>(FMath::Min<int32>(NetState.HatchOpenCount + 1, 255));
		UE_LOG(LogEVA, Log, TEXT("[EVA] Outer hatch OPEN (opening %d this mission)."), NetState.HatchOpenCount);
		if (OuterDoor)
		{
			// The hold is pumped down: the rear door unlatches and slides open by itself
			OuterDoor->AirlockOpen();
		}
	}
	else
	{
		NetState.Cycle = EEvaAirlockCycle::Pressurised;
		UE_LOG(LogEVA, Log, TEXT("[EVA] Airlock repressurised: the inner door may open."));
		if (OuterDoor)
		{
			// The door shut and latched during the 5 s (at once if the step was skipped); the hold has air again
			OuterDoor->AirlockShut(!OuterDoor->IsFullyClosed());
			OuterDoor->SetAirlockVented(false);
		}
	}
	NetState.StepStartServerTime = 0.0;
	NetState.StepSeconds = 0.0f;
	CommitState(TEXT("step done"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Stage 9: the Express Disembarkation lever (Docs/PassengerExtras_Plan.md section 6)

float AEvaAirlock::GetLeverGauge01() const
{
	const double Start = LeverState.RefillStartServerTime;
	const double End = LeverState.RefillEndServerTime;
	if (End < 0.0 || End <= Start)
	{
		return 1.0f;
	}
	return FMath::Clamp(static_cast<float>((GetServerNow() - Start) / (End - Start)), 0.0f, 1.0f);
}

float AEvaAirlock::GetLeverRefillSecondsLeft() const
{
	return LeverState.RefillEndServerTime < 0.0 ? 0.0f : FMath::Max(0.0f, static_cast<float>(LeverState.RefillEndServerTime - GetServerNow()));
}

bool AEvaAirlock::GetLeverRefusal(FText& OutRefusal, bool bSkipGauge) const
{
	using namespace TTMEvaAirlockLocal;

	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const EShipNavMode Mode = Nav ? Nav->GetNavMode() : EShipNavMode::Parked;
	if (Mode != EShipNavMode::Flight)
	{
		OutRefusal = EvaAirlockLeverNavRefusal(Mode);
		return true;
	}
	// The hold is already open to space: the rear door open (blown, popped or cycled), a cycle running, vented, a burst
	if ((OuterDoor && !OuterDoor->IsFullyClosed()) || IsCycling() || IsHatchOpen() || IsHoldVented()
		|| UInFlightEventComponent::IsBurstRunning(this) || UPeoplePullComponent::IsPullActiveNow(this))
	{
		OutRefusal = LOCTEXT("LeverRefuseOpen", "[Ship] The hold is already open to space.");
		return true;
	}
	// The blowout's 3 s warning is sounding: its burst is coming anyway [Claude, 19 Dec 2026]
	if (const UInFlightEventComponent* Events = UInFlightEventComponent::Get(this); Events && Events->IsWarning())
	{
		OutRefusal = LOCTEXT("LeverRefuseWarning", "[Ship] The rear door alarm is already sounding. Hang on to something.");
		return true;
	}
	if (!bSkipGauge && GetLeverGauge01() < 1.0f)
	{
		OutRefusal = LOCTEXT("LeverRefuseGauge", "[Ship] The air tank is still refilling.");
		return true;
	}
	return false;
}

bool AEvaAirlock::ServerLeverCycle(APlayerController* By, FText& OutRefusal, bool bSkipGauge)
{
	if (!HasAuthority())
	{
		return false;
	}
	const FString Who = By ? GetNameSafe(By->PlayerState.Get()) : FString(TEXT("debug"));
	if (GetLeverRefusal(OutRefusal, bSkipGauge))
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] Express Disembarkation lever by %s refused: %s"), *Who, *OutRefusal.ToString());
		return false;
	}
	UInFlightEventComponent* Events = UInFlightEventComponent::Get(this);
	const bool bSealed = NetState.bInnerSealed;
	if (!Events || !Events->ServerStartLeverBurst(bSealed, bSealed ? TEXT("the Express Disembarkation lever") : TEXT("the lever, interlock open")))
	{
		OutRefusal = LOCTEXT("LeverRefuseJammed", "[Ship] The lever is jammed: something is already happening back there.");
		UE_LOG(LogEVA, Warning, TEXT("[EVA] Express Disembarkation lever by %s: the burst could not start (%s)."), *Who,
			Events ? TEXT("a burst or warning is running") : TEXT("no UInFlightEventComponent on the game state"));
		return false;
	}

	// The gauge empties and refills; this cycle's recharge fee (the ladder: 100, 250, 500, 1,000, then 1,000)
	const double Now = GetServerNow();
	LeverState.Cycles = static_cast<uint8>(FMath::Min<int32>(LeverState.Cycles + 1, 255));
	LeverState.RefillStartServerTime = Now;
	LeverState.RefillEndServerTime = Now + FMath::Max(0.0f, Tuning.LeverRefillSeconds);
	LeverState.LastFee = Tuning.GetLeverRechargeFee(LeverState.Cycles);
	LeverState.bLastInterlock = !bSealed;
	LeverState.bLeverDown = true;
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this); Director && Director->GetCurrentPhase() != EMissionPhase::None
		&& LeverState.LastFee > 0)
	{
		Director->RecordFee(Director->GetCurrentPhase(),
			FText::Format(LOCTEXT("FeeLeverRecharge", "Airlock recharge: Express Disembarkation cycle {0}{1}"), FText::AsNumber(LeverState.Cycles),
				bSealed ? FText::GetEmpty() : LOCTEXT("FeeLeverInterlock", " (faulty interlock)")),
			LeverState.LastFee, EMissionFeeCategory::AirlockRecovery);
	}

	if (bSealed)
	{
		// Exactly as after a CYCLE out: hatch open, the hold vented (the door already banged open with the burst; it is
		// not slid open again), and the auto cycle in armed. HatchOpenCount is not bumped: Gibby's tether line is for the
		// first spacewalk, and his "thank you" plays now (OnRep_LeverState)
		NetState.Cycle = EEvaAirlockCycle::HatchOpen;
		NetState.bInnerSealed = true;
		NetState.StepStartServerTime = 0.0;
		NetState.StepSeconds = 0.0f;
		if (OuterDoor)
		{
			OuterDoor->SetAirlockVented(true);
		}
		LeverState.AutoCycleInServerTime = Now + FMath::Max(1.0f, Tuning.LeverAutoCycleInSeconds);
		CommitState(TEXT("lever: hold vented"));
	}
	else
	{
		// The faulty interlock: a blowout with the cabin open; the airlock stays Pressurised with the rear door open (the
		// stage 11 CYCLE on a blown door, or the door button, shuts it). No auto cycle in: the inner door is open.
		LeverState.AutoCycleInServerTime = -1.0;
	}
	ForceNetUpdate();
	OnRep_LeverState();
	ServerTellEveryone(bSealed
		? FString::Printf(TEXT("[Ship] EXPRESS DISEMBARKATION! The hold is open to space (recharge fee %d). It cycles itself in after %.0f s."),
			LeverState.LastFee, Tuning.LeverAutoCycleInSeconds)
		: FString::Printf(TEXT("[Ship] EXPRESS DISEMBARKATION with the INTERLOCK OPEN! The whole ship is venting (recharge fee %d)."), LeverState.LastFee));
	UE_LOG(LogEVA, Log, TEXT("[EVA] Express Disembarkation lever by %s: cycle %d, %s, fee %d, gauge refills over %.0f s%s."), *Who,
		LeverState.Cycles, bSealed ? TEXT("inner door SEALED (the hold only)") : TEXT("INTERLOCK OPEN (the cabin too)"), LeverState.LastFee,
		Tuning.LeverRefillSeconds, bSkipGauge ? TEXT(" (AirlockLever: gauge skipped)") : TEXT(""));
	return true;
}

void AEvaAirlock::ServerLeverRefill(const TCHAR* Why)
{
	if (!HasAuthority())
	{
		return;
	}
	LeverState.RefillStartServerTime = -1.0;
	LeverState.RefillEndServerTime = -1.0;
	ForceNetUpdate();
	UE_LOG(LogEVA, Log, TEXT("[EVA] Express Disembarkation gauge full (%s)."), Why);
}

void AEvaAirlock::ServerTryLeverAutoCycleIn()
{
	if (!HasAuthority() || LeverState.AutoCycleInServerTime < 0.0)
	{
		return;
	}
	if (NetState.Cycle != EEvaAirlockCycle::HatchOpen)
	{
		// Somebody cycled in already
		LeverState.AutoCycleInServerTime = -1.0;
		ForceNetUpdate();
		return;
	}
	FText Refusal;
	if (GetCycleRefusal(Refusal))
	{
		// Somebody clipped out past the door or in the doorway: wait for them
		LeverState.AutoCycleInServerTime = GetServerNow() + TTMEvaAirlockLocal::EvaAirlockLeverAutoRetrySeconds;
		ForceNetUpdate();
		UE_LOG(LogEVA, Verbose, TEXT("[EVA] Lever auto cycle in waits: %s"), *Refusal.ToString());
		return;
	}
	LeverState.AutoCycleInServerTime = -1.0;
	ForceNetUpdate();
	if (ServerPressCycle(nullptr, Refusal))
	{
		ServerTellEveryone(TEXT("[Ship] The hold cycles itself in: the rear door is shutting."));
		UE_LOG(LogEVA, Log, TEXT("[EVA] Lever auto cycle in: the hold repressurises."));
	}
}

void AEvaAirlock::OnRep_LeverState()
{
	if (!bShownLeverSeeded)
	{
		return;
	}
	const bool bNewCycle = LeverState.Cycles > ShownLeverCycles;
	ShownLeverCycles = LeverState.Cycles;
	UWorld* World = GetWorld();
	if (!bNewCycle || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Gibby thanks you for flying with us (ArtStyle: cheery; nobody is harmed): the product jingle carries the line on
	// the PA, 0.6 s after the fwoomp (Docs/Art/Brief_Stage9_Lever.md section 7)
	FTimerHandle JingleHandle;
	World->GetTimerManager().SetTimer(JingleHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
		{
			PA->Announce(LOCTEXT("PASpeakerLever", "GIBBY (PA)"), LOCTEXT("PALever", "Gopher Spacelines thanks you for flying with us!"),
				ExpressJingleSound ? ExpressJingleSound.Get() : TTMEva::LoadEvaSfx(TEXT("SFX_PAChime")), Tuning.PASeconds);
		}
	}), TTMEvaAirlockLocal::EvaAirlockJingleDelaySeconds, false);
}

FString AEvaAirlock::BuildLeverDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	OutColor = FLinearColor(0.55f, 0.75f, 1.0f);
	const AEvaAirlock* Airlock = Get(WorldContextObject);
	const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
	if (!Airlock)
	{
		return FString();
	}
	const FEvaLeverNetState& Lever = Airlock->LeverState;
	const bool bInFlight = Nav && Nav->GetNavMode() == EShipNavMode::Flight;
	if (!bInFlight && Lever.Cycles == 0)
	{
		return FString();
	}
	const float Refill = FMath::Max(0.0f, Airlock->Tuning.LeverRefillSeconds);
	FString Line = FString::Printf(TEXT("Lever: gauge %.0f/%.0f s | cycles %d (next %d) | interlock %s"), Airlock->GetLeverGauge01() * Refill, Refill,
		Lever.Cycles, Airlock->Tuning.GetLeverRechargeFee(Lever.Cycles + 1), Airlock->IsInnerSealed() ? TEXT("sealed") : TEXT("OPEN"));
	if (Lever.AutoCycleInServerTime >= 0.0)
	{
		Line += FString::Printf(TEXT(" | auto cycle in %.0f s"), FMath::Max(0.0, Lever.AutoCycleInServerTime - Airlock->GetServerNow()));
	}
	if (Airlock->GetLeverGauge01() < 1.0f)
	{
		OutColor = FLinearColor(1.0f, 0.55f, 0.1f);
	}
	return Line;
}

void AEvaAirlock::GetLeverDebugLines(TArray<FString>& OutLines) const
{
	const float Refill = FMath::Max(0.0f, Tuning.LeverRefillSeconds);
	OutLines.Add(FString::Printf(TEXT("[Lever] gauge %.0f/%.0f s (%s) | cycles this mission %d (last fee %d%s) | next fee %d"),
		GetLeverGauge01() * Refill, Refill, GetLeverGauge01() >= 1.0f ? TEXT("full") : TEXT("refilling"), LeverState.Cycles, LeverState.LastFee,
		LeverState.bLastInterlock ? TEXT(", interlock") : TEXT(""), Tuning.GetLeverRechargeFee(LeverState.Cycles + 1)));
	FText Refusal;
	const bool bRefused = GetLeverRefusal(Refusal);
	OutLines.Add(FString::Printf(TEXT("[Lever] INTERLOCK lamp %s (inner door %s) | airlock %s | %s"), NetState.bInnerSealed ? TEXT("green") : TEXT("RED"),
		NetState.bInnerSealed ? TEXT("sealed") : TEXT("open"), TTMEva::CycleWord(NetState.Cycle),
		bRefused ? *FString::Printf(TEXT("refused now: %s"), *Refusal.ToString()) : TEXT("ready to pull")));
	if (LeverState.AutoCycleInServerTime >= 0.0)
	{
		OutLines.Add(FString::Printf(TEXT("[Lever] auto cycle in due in %.0f s"), FMath::Max(0.0, LeverState.AutoCycleInServerTime - GetServerNow())));
	}
}

void AEvaAirlock::ServerBuzz(const FVector& At)
{
	if (HasAuthority())
	{
		MulticastBuzz(At);
	}
}

void AEvaAirlock::MulticastBuzz_Implementation(FVector_NetQuantize At)
{
	UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer && BuzzSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BuzzSound, At);
	}
}

void AEvaAirlock::CommitState(const TCHAR* Why)
{
	// Stage 9: out of HatchOpen by any route (CYCLE in, debug, the arrival): the lever's auto cycle in is off
	if (HasAuthority() && NetState.Cycle != EEvaAirlockCycle::HatchOpen && LeverState.AutoCycleInServerTime >= 0.0)
	{
		LeverState.AutoCycleInServerTime = -1.0;
	}
	NetState.ChangeCount = static_cast<uint8>(NetState.ChangeCount + 1);
	ForceNetUpdate();
	ApplyState();
}

void AEvaAirlock::OnRep_NetState()
{
	ApplyState();
}

void AEvaAirlock::ApplyState()
{
	using namespace TTMEvaAirlockLocal;

	// Collision from the replicated, server-decided state on every machine (Docs/Gotchas.md)
	EvaAirlockSetBlocker(InnerDoorBlocker, NetState.bInnerSealed);
	// Hold mode: the rear door's own leaf collides; the box is only the doorway test
	EvaAirlockSetBlocker(OuterHatchBlocker, !OuterDoor && NetState.Cycle != EEvaAirlockCycle::HatchOpen);

	if (!bShownSeeded)
	{
		// Before BeginPlay: BeginPlay seeds what was "shown" from the state, so nothing plays for the past
		return;
	}

	UWorld* World = GetWorld();
	const bool bAudible = World && World->GetNetMode() != NM_DedicatedServer;
	if (NetState.ChangeCount != ShownChangeCount && bAudible)
	{
		const FVector HatchAt = OuterHatchBlocker ? OuterHatchBlocker->GetComponentLocation() : GetActorLocation();
		const FVector InnerAt = InnerDoorBlocker ? InnerDoorBlocker->GetComponentLocation() : GetActorLocation();
		const FVector RoomAt = RoomBox ? RoomBox->GetComponentLocation() : GetActorLocation();
		if (NetState.Cycle != ShownCycle)
		{
			// The hatch's dogs and hinge when it opens or shuts (a forced jump too); the air going out or coming in
			const bool bWasOpen = ShownCycle == EEvaAirlockCycle::HatchOpen;
			const bool bOpen = NetState.Cycle == EEvaAirlockCycle::HatchOpen;
			// (Hold mode: the rear door plays its own slide and latch)
			if (bOpen && !bWasOpen && !OuterDoor)
			{
				EvaAirlockPlay(this, HatchOpenSound, HatchAt);
			}
			else if (!bOpen && bWasOpen && !OuterDoor)
			{
				EvaAirlockPlay(this, HatchCloseSound, HatchAt);
			}
			if (NetState.Cycle == EEvaAirlockCycle::Depressurising)
			{
				EvaAirlockPlay(this, CycleOutSound, RoomAt);
			}
			else if (NetState.Cycle == EEvaAirlockCycle::Repressurising)
			{
				EvaAirlockPlay(this, CycleInSound, RoomAt);
			}
		}
		if (NetState.bInnerSealed != bShownInnerSealed)
		{
			// The leaf swings now; sealing ends with the seal's clunk once it is shut (Tick)
			EvaAirlockPlay(this, DoorSwingSound, InnerAt);
			bSealSoundPending = NetState.bInnerSealed;
		}
	}
	ShownChangeCount = NetState.ChangeCount;
	ShownCycle = NetState.Cycle;
	bShownInnerSealed = NetState.bInnerSealed;

	// Gibby's tether line the first time the hatch opens in a mission (0 = a new mission: silent reset, Docs/Gotchas.md)
	if (NetState.HatchOpenCount != ShownHatchOpenCount)
	{
		const bool bFirstOpen = NetState.HatchOpenCount == 1;
		ShownHatchOpenCount = NetState.HatchOpenCount;
		UShipPASubsystem* PA = bFirstOpen ? UShipPASubsystem::Get(this) : nullptr;
		if (PA)
		{
			PA->Announce(LOCTEXT("PASpeaker", "GIBBY (PA)"),
				LOCTEXT("PATether", "Gopher Spacelines reminds you: the tether is not optional. It is, however, not included."),
				TTMEva::LoadEvaSfx(TEXT("SFX_PAChime")), Tuning.PASeconds);
		}
	}
}

void AEvaAirlock::LoadTuning(EMissionRunType RunType)
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	Tuning = Template->EvaAirlockTuning;
}

void AEvaAirlock::BeginPlay()
{
	// Sounds: soft-loaded here, not with ConstructorHelpers (an asset imported later stays None until a restart)
	// (Art/Audio/README.md F6a rows; the older stand-ins until the new ones are imported)
	if (!CycleOutSound) { CycleOutSound = TTMEva::LoadEvaSfx(TEXT("SFX_CycleOut"), TEXT("SFX_SteamHiss")); }
	if (!CycleInSound) { CycleInSound = TTMEva::LoadEvaSfx(TEXT("SFX_CycleIn"), TEXT("SFX_SteamHiss")); }
	if (!HatchOpenSound) { HatchOpenSound = TTMEva::LoadEvaSfx(TEXT("SFX_HatchOpen"), TEXT("SFX_HoldDoorLatch")); }
	if (!HatchCloseSound) { HatchCloseSound = TTMEva::LoadEvaSfx(TEXT("SFX_HatchClose"), TEXT("SFX_HoldDoorLatch")); }
	if (!DoorSwingSound) { DoorSwingSound = TTMEva::LoadEvaSfx(TEXT("SFX_DoorSwing")); }
	if (!DoorSealSound) { DoorSealSound = TTMEva::LoadEvaSfx(TEXT("SFX_DoorSeal"), TEXT("SFX_HoldDoorLatch")); }
	if (!DoorWheelSound) { DoorWheelSound = TTMEva::LoadEvaSfx(TEXT("SFX_DoorWheel")); }
	if (!BuzzSound) { BuzzSound = TTMEva::LoadEvaSfx(TEXT("SFX_AirlockBuzz"), TEXT("SFX_LaunchKeyBuzzer")); }
	if (!ExpressJingleSound) { ExpressJingleSound = TTMEva::LoadEvaSfx(TEXT("SFX_ExpressJingle"), TEXT("SFX_PAChime")); }

	FitToOuterDoor();
	ApplyArt();

	Super::BeginPlay();

	// The per-world cache (AEvaAirlock::Get) knows this one from now on
	if (const UWorld* World = GetWorld())
	{
		TTMEvaAirlockLocal::FEvaAirlockCacheEntry& Entry = TTMEvaAirlockLocal::EvaAirlockCache.FindOrAdd(World);
		if (!Entry.Airlock.IsValid())
		{
			Entry.Airlock = this;
		}
	}

	if (HasAuthority())
	{
		LoadTuning(EMissionRunType::Cargo);
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(HatchOverboardTimerHandle, this, &AEvaAirlock::ServerCheckHatchOverboard,
				TTMEvaAirlockLocal::EvaAirlockOverboardPeriod, true);
			World->GetTimerManager().SetTimer(LooseCargoTimerHandle, this, &AEvaAirlock::ServerUpdateLooseCargo,
				TTMEvaAirlockLocal::EvaAirlockLooseCargoPeriod, true);
		}
		// The crew's spawn point is never in the hold (it can be vacuum): Docs/ShipLayout_Plan.md section 6
		if (const AActor* Quarters = ULaunchSequenceComponent::FindCrewQuarters(this); Quarters && ContainsPoint(Quarters->GetActorLocation()))
		{
			UE_LOG(LogEVA, Warning, TEXT("[EVA] The CrewQuarters point %s is inside the airlock room (the hold): move it to the cabin by the cockpit door."),
				*Quarters->GetName());
		}
		if (OuterDoor)
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] Airlock %s uses the rear door %s as its outer hatch; the room is the hold (%s cm)."), *GetName(),
				*OuterDoor->GetName(), RoomBox ? *(RoomBox->GetScaledBoxExtent() * 2.0f).ToCompactString() : TEXT("?"));
		}
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddDynamic(this, &AEvaAirlock::HandleMissionStarted);
		}
		UE_LOG(LogEVA, Log, TEXT("[EVA] Airlock %s ready. %s"), *GetName(), *TTMEvaPhysicsBridge::DescribeBindings(this));
		ArrivalSetDownHandle = UEvaTetherComponent::OnArrivalSetDown.AddUObject(this, &AEvaAirlock::HandleArrivalSetDown);
	}

	// What is "shown" starts as the state now: late joiners and the first OnRep play nothing for the past
	ShownChangeCount = NetState.ChangeCount;
	ShownHatchOpenCount = NetState.HatchOpenCount;
	ShownCycle = NetState.Cycle;
	bShownInnerSealed = NetState.bInnerSealed;
	bShownSeeded = true;
	ShownLeverCycles = LeverState.Cycles;
	bShownLeverSeeded = true;
	InnerDoorOpen01 = NetState.bInnerSealed ? 0.0f : 1.0f;
	OuterHatchOpen01 = IsHatchOpen() ? 1.0f : 0.0f;
	ApplyState();
	RefreshArtPose(0.0f);
}

void AEvaAirlock::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		Director->OnMissionStarted.RemoveDynamic(this, &AEvaAirlock::HandleMissionStarted);
	}
	if (ArrivalSetDownHandle.IsValid())
	{
		UEvaTetherComponent::OnArrivalSetDown.Remove(ArrivalSetDownHandle);
		ArrivalSetDownHandle.Reset();
	}
	if (IsValid(WheelAudio))
	{
		WheelAudio->Stop();
		WheelAudio = nullptr;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HatchOverboardTimerHandle);
		World->GetTimerManager().ClearTimer(LooseCargoTimerHandle);
		if (TTMEvaAirlockLocal::FEvaAirlockCacheEntry* Entry = TTMEvaAirlockLocal::EvaAirlockCache.Find(World); Entry && Entry->Airlock == this)
		{
			Entry->Airlock.Reset();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AEvaAirlock::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasAuthority())
	{
		return;
	}
	// Nobody is left in space for the new mission: everyone outside is set down in the room, then every suit goes back
	// in its locker (a fresh mission starts in uniform; the lockers are full again). Deferred a moment: the other
	// MissionStart handlers put the cart and the crates back on their placed spots (in no set order, and the manifest
	// settles them again the next tick), and the set-down's free-spot probe must see them where they end up.
	if (UWorld* World = GetWorld())
	{
		FTimerHandle Unused;
		World->GetTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			ServerSetDownEveryoneOutside(true);
			if (UWorld* LaterWorld = GetWorld())
			{
				for (TActorIterator<ACharacter> It(LaterWorld); It; ++It)
				{
					UEvaSuitComponent* Suit = UEvaSuitComponent::Get(*It);
					if (Suit && Suit->IsSuited())
					{
						Suit->ServerSetSuited(false, nullptr, TEXT("MissionStart: back in the locker"));
					}
				}
			}
		}), TTMEvaAirlockLocal::EvaAirlockMissionStartSetDownDelay, false);
	}

	// Per-mission reset (Docs/Gotchas.md): hatch shut with air, inner door open, Gibby's line owed again.
	LoadTuning(RunType);
	NetState.Cycle = EEvaAirlockCycle::Pressurised;
	NetState.bInnerSealed = false;
	NetState.StepStartServerTime = 0.0;
	NetState.StepSeconds = 0.0f;
	NetState.HatchOpenCount = 0;
	HauledInNames.Reset();
	HatchOverboardTracks.Reset();
	// Stage 9: the gauge full, the recharge ladder from the first rung, no auto cycle in (silent: Cycles goes down)
	LeverState = FEvaLeverNetState();
	ShownLeverCycles = 0;
	if (OuterDoor)
	{
		// The door resets itself to open for loading (AHoldDoor::ResetForNewMission); the hold has air
		OuterDoor->SetAirlockVented(false);
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Mission start: airlock reset (hatch shut, inner door open)."));
	CommitState(TEXT("mission start"));
}

void AEvaAirlock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority() && IsCycling() && GetServerNow() >= NetState.StepStartServerTime + NetState.StepSeconds)
	{
		ServerFinishStep();
	}
	// Stage 9: the sealed lever cycle's auto cycle in
	if (HasAuthority() && LeverState.AutoCycleInServerTime >= 0.0 && GetServerNow() >= LeverState.AutoCycleInServerTime)
	{
		ServerTryLeverAutoCycleIn();
	}
	// Stage 9: the lever goes back up when the hold is back at pressure with the rear door shut
	if (HasAuthority() && LeverState.bLeverDown && NetState.Cycle == EEvaAirlockCycle::Pressurised && OuterDoor && OuterDoor->IsFullyClosed()
		&& !UInFlightEventComponent::IsBurstRunning(this))
	{
		LeverState.bLeverDown = false;
		ForceNetUpdate();
		UE_LOG(LogEVA, Log, TEXT("[EVA] Express Disembarkation lever back up: the hold is at pressure, the rear door shut."));
	}

	WatchNavMode();

	// The door leaves swing toward the replicated state (cosmetic)
	const float SwingRate = 1.0f / FMath::Max(Tuning.DoorSwingSeconds, 0.05f);
	InnerDoorOpen01 = FMath::FInterpConstantTo(InnerDoorOpen01, NetState.bInnerSealed ? 0.0f : 1.0f, DeltaSeconds, SwingRate);
	OuterHatchOpen01 = FMath::FInterpConstantTo(OuterHatchOpen01, IsHatchOpen() ? 1.0f : 0.0f, DeltaSeconds, SwingRate);
	if (InnerDoorHinge)
	{
		const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, InnerDoorOpen01, 2.0f);
		InnerDoorHinge->SetRelativeRotation(FRotator(0.0f, InnerDoorOpenYawDeg * Eased, 0.0f));
	}
	if (OuterHatchHinge)
	{
		const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, OuterHatchOpen01, 2.0f);
		OuterHatchHinge->SetRelativeRotation(FRotator(0.0f, OuterHatchOpenYawDeg * Eased, 0.0f));
	}
	RefreshArtPose(DeltaSeconds);

	// The seal's clunk when the leaf has finished shutting
	if (bSealSoundPending && InnerDoorOpen01 <= 0.0f)
	{
		bSealSoundPending = false;
		const UWorld* World = GetWorld();
		if (World && World->GetNetMode() != NM_DedicatedServer && NetState.bInnerSealed)
		{
			TTMEvaAirlockLocal::EvaAirlockPlay(this, DoorSealSound, InnerDoorBlocker ? InnerDoorBlocker->GetComponentLocation() : GetActorLocation());
		}
	}
}

void AEvaAirlock::WatchNavMode()
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return;
	}
	const EShipNavMode Mode = Nav->GetNavMode();
	if (!bNavSeen)
	{
		bNavSeen = true;
		LastNavMode = Mode;
		return;
	}
	if (Mode == LastNavMode)
	{
		return;
	}
	LastNavMode = Mode;

	// The nav render state can still read Docked from the last mission right after a MissionStart (Docs/Gotchas.md):
	// the arrival hooks only count during or after Arrival
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	const bool bArrivalOrLater = static_cast<uint8>(Phase) >= static_cast<uint8>(EMissionPhase::Arrival);
	if (!bArrivalOrLater)
	{
		return;
	}

	if (Mode == EShipNavMode::Docking)
	{
		int32 Clipped = 0;
		int32 Adrift = 0;
		CountCrewOutside(this, Clipped, Adrift);
		if (Clipped + Adrift > 0)
		{
			if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
			{
				PA->Announce(LOCTEXT("PASpeaker", "GIBBY (PA)"), LOCTEXT("PAReturn", "All spacewalkers, return to the ship."),
					TTMEva::LoadEvaSfx(TEXT("SFX_PAChime")), Tuning.PASeconds);
			}
		}
		if (HasAuthority())
		{
			const int32 Count = TTMEvaPhysicsBridge::ArrivalReelIn(this);
			UE_LOG(LogEVA, Log, TEXT("[EVA] Docking: %d clipped / %d adrift outside; ArrivalReelIn started %d reel-in(s)."), Clipped, Adrift, Count);
		}
	}
	else if (Mode == EShipNavMode::Docked && HasAuthority())
	{
		ServerSetDownEveryoneOutside(false);
		if (NetState.Cycle != EEvaAirlockCycle::Pressurised)
		{
			ServerForceState(EEvaAirlockCycle::Pressurised, true, TEXT("docked: the hatch shuts"));
		}
	}
}

void AEvaAirlock::ServerSetDownEveryoneOutside(bool bQuiet)
{
	using namespace TTMEvaAirlockLocal;

	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return;
	}
	TArray<ACharacter*> Outside;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (IsValid(*It) && TTMEvaPhysicsBridge::IsOutside(*It))
		{
			Outside.Add(*It);
		}
	}
	int32 Slot = 0;
	for (ACharacter* Character : Outside)
	{
		// Docked: physics-netcode's reel-in sets spacewalkers down at the docking brake; this only catches anyone it
		// missed. A clipped one goes through their set-down (unclip, and the "Hauled in" line)
		UEvaTetherComponent* Tether = UEvaTetherComponent::Get(Character);
		if (!bQuiet && Tether && Tether->IsClipped())
		{
			Tether->ServerSetDownInAirlock(Slot++);
			continue;
		}
		// Each set-down takes the next free spot (GetInsideSetDownLocation skips spots someone stands on), and the
		// teleport checks for encroachment too
		const FVector Spot = GetInsideSetDownLocation(Slot++, Character);
		const FRotator Facing = (-GetActorForwardVector()).Rotation();
		TTMEvaPhysicsBridge::Unclip(Character, bQuiet ? TEXT("MissionStart: set down in the airlock") : TEXT("docked: set down in the airlock"));
		TTMEvaPhysicsBridge::ExitToWalking(Character);
		if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
		{
			Move->Velocity = FVector::ZeroVector;
		}
		if (!Character->TeleportTo(Spot, FRotator(0.0f, Facing.Yaw, 0.0f), false, false))
		{
			Character->TeleportTo(Spot, FRotator(0.0f, Facing.Yaw, 0.0f), false, true);
		}
		UE_LOG(LogEVA, Warning, TEXT("[EVA] %s with %s still outside: set down in the airlock room at %s."),
			bQuiet ? TEXT("MissionStart") : TEXT("Docked"), *EvaAirlockWho(Character), *Spot.ToCompactString());
	}
}

void AEvaAirlock::ServerCheckHatchOverboard()
{
	using namespace TTMEvaAirlockLocal;

	UWorld* World = GetWorld();
	const ULaunchSequenceComponent* Sequence = ULaunchSequenceComponent::Get(this);
	if (!World || !HasAuthority() || !Sequence || !Sequence->IsExteriorSpace() || !OuterHatchBlocker)
	{
		// Only in space; start every track fresh next time
		HatchOverboardTracks.Reset();
		LastHatchOverboardCheckTime = -1.0;
		return;
	}
	const double Now = World->GetTimeSeconds();
	const double SinceLast = LastHatchOverboardCheckTime >= 0.0 ? FMath::Max(0.0, Now - LastHatchOverboardCheckTime) : 0.0;
	LastHatchOverboardCheckTime = Now;
	const double MaxHonestMoveCm = EvaAirlockOverboardMaxSpeedCmS * FMath::Max(SinceLast, static_cast<double>(EvaAirlockOverboardPeriod));

	FVector Hatch;
	FVector Out;
	GetHatchPlane(Hatch, Out);
	// The opening: physics-netcode's hatch crossing radius, so a pawn and a crate go out through the same hole
	const double Radius = UEvaPhysicsSettings::GetTuning().HatchCrossRadiusCm;
	const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(this);

	// Outside the ship: past the hatch plane, and in neither the room nor the ship's interior volume
	auto IsOutsideShip = [this, &Hatch, &Out, Interior](const FVector& P)
	{
		return FVector::DotProduct(P - Hatch, Out) > 0.0 && !ContainsPoint(P) && !(Interior && Interior->ContainsPoint(P));
	};
	// Back inside: in the room on the room's side of the hatch, or anywhere in the ship's interior volume outside the
	// room (a spot past the plane but still in the room box is the hatchway: neither)
	auto IsBackInside = [this, &Hatch, &Out, Interior](const FVector& P)
	{
		if (ContainsPoint(P))
		{
			return FVector::DotProduct(P - Hatch, Out) <= 0.0;
		}
		return Interior && Interior->ContainsPoint(P);
	};
	// The safety net's ship bounds: the interior volume and the airlock room
	FBox ShipBounds(ForceInit);
	if (Interior)
	{
		ShipBounds += Interior->GetComponentsBoundingBox(true);
	}
	if (RoomBox)
	{
		ShipBounds += RoomBox->Bounds.GetBox();
	}

	TArray<AActor*> ToLose;
	for (TActorIterator<ACargoCrate> It(World); It; ++It)
	{
		ACargoCrate* Crate = *It;
		if (!IsValid(Crate) || Crate->IsHidden() || Crate->IsSecured())
		{
			HatchOverboardTracks.Remove(Crate);
			continue;
		}
		const ARepairTool* Tool = Cast<ARepairTool>(Crate);
		const UCargoItemComponent* Item = Crate->FindComponentByClass<UCargoItemComponent>();
		if ((Tool && Tool->IsLost()) || (Item && Item->IsRemovedByGroundCrew()))
		{
			HatchOverboardTracks.Remove(Crate);
			continue;
		}
		const FVector Centre = Item ? Item->GetCargoCentre() : Crate->GetActorLocation();
		FHatchOverboardTrack* Track = HatchOverboardTracks.Find(Crate);
		if (!Track)
		{
			// First sight: start following it (something already outside, like level dressing, is never "lost")
			FHatchOverboardTrack& New = HatchOverboardTracks.Add(Crate);
			New.LastCentre = Centre;
			New.bWasAboard = IsBackInside(Centre);
			continue;
		}
		const FVector Last = Track->LastCentre;
		Track->LastCentre = Centre;

		// Did the path go out through the opening (inside face to outside face, within the radius of the hatch centre)?
		// A jump too far for one check is a teleport (a reset, sent home), not a trip through the hatch.
		if (FVector::Dist(Last, Centre) <= MaxHonestMoveCm)
		{
			const double D0 = FVector::DotProduct(Last - Hatch, Out);
			const double D1 = FVector::DotProduct(Centre - Hatch, Out);
			if (D0 <= 0.0 && D1 > 0.0)
			{
				const FVector Cross = Last + (Centre - Last) * (D0 / (D0 - D1));
				Track->bOutThroughHatch = Track->bOutThroughHatch || FVector::Dist(Cross, Hatch) <= Radius;
			}
		}
		// The crossing sticks (the first sample past the plane can still be in the hatchway) until it is seen inside
		if (IsBackInside(Centre))
		{
			Track->bOutThroughHatch = false;
			Track->bWasAboard = true;
		}

		// F5 B4: an item in a player's hands is never lost, carried out or not; it is checked again once let go
		if (Crate->IsHeld())
		{
			continue;
		}
		// F6b: an outside tool on its lanyard, or a hull plate seated on a job, belongs outside (Docs/EVA_Plan.md F6b); a
		// let-go plate drifting away is left to drift (~3 s, physics-netcode loses it at the end) instead of vanishing here
		if (Tool && (TTMEvaJobs::IsKeptOutside(Tool) || TTMEvaPhysicsBridge::IsToolDriftingAway(Tool)))
		{
			continue;
		}
		if (Track->bOutThroughHatch && IsOutsideShip(Centre))
		{
			ToLose.Add(Crate);
			continue;
		}
		// Safety net: loose and far below the ship's lowest point, or far from it, is overboard whatever the path
		if (Track->bWasAboard && ShipBounds.IsValid && !IsBackInside(Centre)
			&& (Centre.Z < ShipBounds.Min.Z - EvaAirlockOverboardFallBelowCm
				|| ShipBounds.ComputeSquaredDistanceToPoint(Centre) > FMath::Square(EvaAirlockOverboardStrayCm)))
		{
			UE_LOG(LogEVA, Warning, TEXT("[EVA] Overboard safety net: %s is loose at %s, clear of the ship."), *GetNameSafe(Crate), *Centre.ToCompactString());
			ToLose.Add(Crate);
		}
	}

	for (AActor* Actor : ToLose)
	{
		HatchOverboardTracks.Remove(Actor);
		const FString LostName = GetNameSafe(Actor);
		const TCHAR* How = TEXT("removed");
		if (ARepairTool* Tool = Cast<ARepairTool>(Actor))
		{
			// A tool: gone for this run and billed by the tool (F5); its home replaces it at MissionStart
			Tool->MarkLost(TEXT("lost out of the airlock hatch"), ERepairToolLoss::Overboard);
			How = TEXT("tool lost for this run, billed");
		}
		else if (UCargoItemComponent* Item = Actor->FindComponentByClass<UCargoItemComponent>())
		{
			// Cargo and bags: the cargo door's own path (manifest lost, billed "Lost overboard" / "Lost luggage")
			if (ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this))
			{
				Launch->LoseOverboard(Actor, Item);
				How = TEXT("lost overboard, billed");
			}
		}
		else if (Cast<APaperCup>(Actor))
		{
			Actor->Destroy();
			How = TEXT("cup destroyed");
		}
		else if (ACargoCrate* Crate = Cast<ACargoCrate>(Actor))
		{
			// A loose prop: parked where it is, hidden and locked (a later reset puts it back), as the air leak does
			Crate->SecureAt(Crate->GetActorTransform());
			Crate->SetActorHiddenInGame(true);
			Crate->SetActorEnableCollision(false);
			How = TEXT("parked outside, hidden");
		}
		UE_LOG(LogEVA, Warning, TEXT("[EVA] Lost out of the airlock hatch: %s (%s)."), *LostName, How);
	}
}

void AEvaAirlock::ServerUpdateLooseCargo()
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return;
	}
	int32 Count = 0;
	for (TActorIterator<ACargoCrate> It(World); It; ++It)
	{
		const ACargoCrate* Crate = *It;
		// Strapped, clamped, on a hook, in someone's hands, gone, or a cup: not loose cargo
		if (!IsValid(Crate) || Crate->IsHidden() || Crate->IsSecured() || Crate->IsHeld() || Cast<APaperCup>(Crate))
		{
			continue;
		}
		const ARepairTool* Tool = Cast<ARepairTool>(Crate);
		const UCargoItemComponent* Item = Crate->FindComponentByClass<UCargoItemComponent>();
		if ((Tool && Tool->IsLost()) || (Item && Item->IsRemovedByGroundCrew()))
		{
			continue;
		}
		// Manifest crates and bags (a cargo item), the cart and the tools count; other loose props do not
		if (!Item && !Tool && !Cast<AHoldCart>(Crate))
		{
			continue;
		}
		const FVector Centre = Item ? Item->GetCargoCentre() : Crate->GetActorLocation();
		if (!ContainsPoint(Centre))
		{
			continue;
		}
		// Ship layout section 18: a bag on the LUGGAGE rack in the hold is secured (a bag on the hold floor is loose)
		if (Item && AHoldVolume::IsRackedBag(Crate))
		{
			continue;
		}
		++Count;
	}
	const uint8 NewCount = static_cast<uint8>(FMath::Clamp(Count, 0, 255));
	if (NewCount != LooseCargoCount)
	{
		LooseCargoCount = NewCount;
		ForceNetUpdate();
	}
}

void AEvaAirlock::ServerTellEveryone(const FString& Line) const
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->ClientMessage(Line);
		}
	}
}

void AEvaAirlock::HandleArrivalSetDown(ACharacter* Character)
{
	using namespace TTMEvaAirlockLocal;

	// The delegate is static: PIE runs several worlds in one process
	if (!HasAuthority() || !Character || Character->GetWorld() != GetWorld())
	{
		return;
	}
	const FString Who = EvaAirlockWho(Character);
	HauledInNames.Add(Who);
	ForceNetUpdate();
	// The crew hear about it at once; the results screen can list GetHauledInNames()
	const FString Notice = FString::Printf(TEXT("[Ship] Hauled in by the tether: %s"), *Who);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->ClientMessage(Notice);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Crew

bool AEvaAirlock::IsRearDoorOpenInFlight() const
{
	if (!OuterDoor || OuterDoor->IsFullyClosed())
	{
		return false;
	}
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	return Nav && Nav->GetNavMode() == EShipNavMode::Flight;
}

float AEvaAirlock::GetInnerSealSecondsNow() const
{
	return IsRearDoorOpenInFlight() ? FMath::Max(Tuning.InnerSealSeconds, Tuning.InnerSealAgainstDraftSeconds) : Tuning.InnerSealSeconds;
}

void AEvaAirlock::CountPeopleOutside(const UObject* WorldContextObject, int32& OutTotal, int32& OutPassengers, int32& OutAdrift)
{
	OutTotal = 0;
	OutPassengers = 0;
	OutAdrift = 0;
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(*It);
		const bool bCrew = UEvaSuitComponent::Get(*It) != nullptr;
		const bool bOut = (Outside && Outside->IsOutside()) || (bCrew && TTMEvaPhysicsBridge::IsOutside(*It));
		if (!bOut)
		{
			continue;
		}
		++OutTotal;
		OutPassengers += Cast<APassengerCharacter>(*It) ? 1 : 0;
		const bool bAdrift = Outside ? Outside->IsAdrift() : !TTMEvaPhysicsBridge::IsClipped(*It);
		OutAdrift += bAdrift ? 1 : 0;
	}
}

void AEvaAirlock::CountCrewOutside(const UObject* WorldContextObject, int32& OutClipped, int32& OutAdrift)
{
	OutClipped = 0;
	OutAdrift = 0;
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		// Crew only (they carry a suit component); passengers outside are stage 11's
		if (!IsValid(*It) || !UEvaSuitComponent::Get(*It) || !TTMEvaPhysicsBridge::IsOutside(*It))
		{
			continue;
		}
		if (TTMEvaPhysicsBridge::IsClipped(*It))
		{
			++OutClipped;
		}
		else
		{
			++OutAdrift;
		}
	}
}

bool AEvaAirlock::BuildPilotPanelLine(const UObject* WorldContextObject, FString& OutLine)
{
	int32 Clipped = 0;
	int32 Adrift = 0;
	CountCrewOutside(WorldContextObject, Clipped, Adrift);

	// Stage 11: passengers outside too: "2 outside (1 passenger): Zib, Vandersnoot FLOAT 0:31  |  2 ADRIFT! Fly gently"
	int32 Total = 0;
	int32 Passengers = 0;
	int32 PeopleAdrift = 0;
	CountPeopleOutside(WorldContextObject, Total, Passengers, PeopleAdrift);
	if (Passengers > 0)
	{
		TArray<FString> Names;
		if (const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr)
		{
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				const UOutsideStateComponent* Outside = IsValid(*It) ? UOutsideStateComponent::Get(*It) : nullptr;
				const bool bCrew = UEvaSuitComponent::Get(*It) != nullptr;
				if (!Outside || !(Outside->IsOutside() || (bCrew && TTMEvaPhysicsBridge::IsOutside(*It))))
				{
					continue;
				}
				const FString Beacon = Outside->BuildBeaconShortText();
				Names.Add((bCrew ? TTMSuitColours::ChipToken(It->GetPlayerState()) : FString()) + Outside->GetPersonName()
					+ (Beacon.IsEmpty() ? FString() : TEXT(" ") + Beacon));
			}
		}
		const FString Who = Names.Num() > 0 ? FString::Printf(TEXT(": %s"), *FString::Join(Names, TEXT(", "))) : FString();
		OutLine = FString::Printf(TEXT("%d outside (%d passenger%s)%s  |  %s"), Total, Passengers, Passengers == 1 ? TEXT("") : TEXT("s"), *Who,
			PeopleAdrift > 0 ? *FString::Printf(TEXT("%d ADRIFT! Fly gently"), PeopleAdrift) : TEXT("fly gently"));
		return true;
	}

	if (Clipped + Adrift <= 0)
	{
		return false;
	}
	// F6d: who, each with their colour chip (the HUD draws "[#5]" as a chip; the names stay in the line's colour)
	TArray<FString> Names;
	if (const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr)
	{
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			if (IsValid(*It) && UEvaSuitComponent::Get(*It) && TTMEvaPhysicsBridge::IsOutside(*It))
			{
				// F6c: an adrift one carries their beacon ("Kit BEACON 0:41", "Kit ON HULL", "Kit TUG 0:08")
				const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(*It);
				const FString Beacon = Outside ? Outside->BuildBeaconShortText() : FString();
				// F6e-2: each spacewalker's tank in 5 % steps ("Zib, jets 40%"), so the reel minder can call the pit stop
				TTMEvaPhysicsBridge::FEvaJetReadout Jets;
				// (rounded down; a living tank under the first step shows "<5%", never 0)
				const bool bHaveJets = TTMEvaPhysicsBridge::GetJets(*It, Jets) && Jets.bHasJets;
				const int32 JetsStep = bHaveJets ? FMath::FloorToInt(Jets.Tank01 * 100.0f / TTMEvaAirlockLocal::EvaAirlockJetsStepPercent) * TTMEvaAirlockLocal::EvaAirlockJetsStepPercent : 0;
				const FString JetsText = !bHaveJets ? FString()
					: Jets.bInfinite ? FString(TEXT(", jets INF"))
					: JetsStep == 0 && Jets.Tank01 > 0.0f ? FString::Printf(TEXT(", jets <%d%%"), TTMEvaAirlockLocal::EvaAirlockJetsStepPercent)
					: FString::Printf(TEXT(", jets %d%%"), JetsStep);
				// Stage 17 V1 (Should): the suit air tank's time in 10 s steps ("Zib, air 2:10, jets 40%")
				float AirSeconds = 0.0f;
				const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(*It);
				const int32 AirWhole = Vitals && Vitals->GetOutsideTankSeconds(AirSeconds) ? FMath::FloorToInt(AirSeconds) : -1;
				// Stage 17 V2 (Should): down instead ("Zib, BLACKED OUT 0:09", "Zib, DECEASED")
				const FString DownTag = Vitals ? Vitals->BuildPilotTag() : FString();
				const FString AirText = !DownTag.IsEmpty() ? DownTag
					: AirWhole < 0 ? FString() : FString::Printf(TEXT(", air %d:%02d"), AirWhole / 60, AirWhole % 60);
				Names.Add(TTMSuitColours::ChipToken(It->GetPlayerState()) + TTMEvaAirlockLocal::EvaAirlockWho(*It) + AirText + JetsText
					+ (Beacon.IsEmpty() ? FString() : TEXT(" ") + Beacon));
			}
		}
	}
	const FString Who = Names.Num() > 0 ? FString::Printf(TEXT(" (%s)"), *FString::Join(Names, TEXT(", "))) : FString();
	OutLine = Adrift > 0
		? FString::Printf(TEXT("CREW OUTSIDE: %d%s  |  %d ADRIFT! Fly gently"), Clipped + Adrift, *Who, Adrift)
		: FString::Printf(TEXT("CREW OUTSIDE: %d%s  |  fly gently, call \"Brace!\" for rocks"), Clipped, *Who);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug

FString AEvaAirlock::BuildDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	using namespace TTMEvaAirlockLocal;

	OutColor = FLinearColor(0.55f, 0.75f, 1.0f);
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AEvaAirlock* Airlock = Get(WorldContextObject);
	if (!World)
	{
		return FString();
	}

	int32 SuitsFree = 0;
	int32 SuitsTotal = 0;
	for (TActorIterator<AEvaSuitLocker> It(World); It; ++It)
	{
		SuitsFree += It->GetSuitsAvailable();
		SuitsTotal += It->GetSuitCount();
	}

	TArray<FString> People;
	bool bAnySuited = false;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(*It);
		if (!Suit)
		{
			continue;
		}
		const bool bOutside = TTMEvaPhysicsBridge::IsOutside(*It);
		if (!Suit->IsSuited() && !bOutside)
		{
			continue;
		}
		bAnySuited = true;
		// F6d: the colour chip before the name (the HUD draws "[#5]" as a chip)
		FString Entry = FString::Printf(TEXT("%s%s: %s"), *TTMSuitColours::ChipToken(It->GetPlayerState()), *EvaAirlockWho(*It),
			*TTMEvaPhysicsBridge::DescribeMovement(*It));
		const bool bClipped = TTMEvaPhysicsBridge::IsClipped(*It);
		float Line = 0.0f;
		float Max = 0.0f;
		if (bClipped && TTMEvaPhysicsBridge::GetTether(*It, Line, Max))
		{
			bool bLocked = false;
			const bool bKnowLock = TTMEvaPhysicsBridge::GetReelLocked(TTMEvaPhysicsBridge::GetClippedReel(*It), bLocked);
			Entry += FString::Printf(TEXT(", tether %.0f/%.0f m%s"), Line / 100.0f, Max / 100.0f, bKnowLock ? (bLocked ? TEXT(" LOCK on") : TEXT(" LOCK off")) : TEXT(""));
		}
		else if (bOutside)
		{
			Entry += TEXT(", ADRIFT");
			// F6c: the beacon or the tug
			if (const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(*It))
			{
				const FString Beacon = Outside->BuildBeaconShortText();
				Entry += Beacon.IsEmpty() ? FString() : TEXT(" ") + Beacon;
			}
			OutColor = FLinearColor(1.0f, 0.55f, 0.1f);
		}
		else if (!bClipped)
		{
			Entry += TEXT(", unclipped");
		}
		int32 PuffsLeft = 0;
		int32 PuffsMax = 0;
		if (bOutside && TTMEvaPhysicsBridge::GetPuffs(*It, PuffsLeft, PuffsMax))
		{
			Entry += FString::Printf(TEXT(" | puffs %d/%d"), PuffsLeft, PuffsMax);
		}
		// F6e: "| jets 72% | hold on (anchor 4 cm) | thrust F+U (120 cm/s2) | spool 0.6"
		const FString Jets = bOutside ? TTMEvaPhysicsBridge::DescribeJets(*It) : FString();
		if (!Jets.IsEmpty())
		{
			Entry += TEXT(" | ") + Jets;
		}
		if (TTMEvaPhysicsBridge::IsBraced(*It))
		{
			Entry += TEXT(" BRACED");
		}
		People.Add(Entry);
	}

	const bool bAirlockBusy = Airlock && (Airlock->NetState.Cycle != EEvaAirlockCycle::Pressurised || Airlock->NetState.bInnerSealed);
	if (!bAnySuited && !bAirlockBusy)
	{
		return FString();
	}

	FString Line = FString::Printf(TEXT("EVA suits %d/%d"), SuitsFree, SuitsTotal);
	if (Airlock)
	{
		Line += FString::Printf(TEXT(" | inner %s | %s"), Airlock->NetState.bInnerSealed ? TEXT("SEALED") : TEXT("open"), TTMEva::CycleWord(Airlock->NetState.Cycle));
		if (Airlock->IsCycling())
		{
			Line += FString::Printf(TEXT(" %d%%"), FMath::RoundToInt(Airlock->GetStepProgress01() * 100.0f));
		}
	}
	else
	{
		Line += TEXT(" | no airlock");
	}
	for (const FString& Entry : People)
	{
		Line += TEXT(" | ") + Entry;
	}
	return Line;
}

void AEvaAirlock::GetDebugLines(const UObject* WorldContextObject, TArray<FString>& OutLines)
{
	using namespace TTMEvaAirlockLocal;

	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	const TCHAR* Side = World->GetNetMode() == NM_Client ? TEXT("client") : TEXT("server");
	int32 Count = 0;
	for (TActorIterator<AEvaAirlock> It(World); It; ++It)
	{
		const AEvaAirlock* Airlock = *It;
		const FEvaAirlockNetState& State = Airlock->NetState;
		FString Line = FString::Printf(TEXT("[%s] Airlock %s: %s"), Side, *Airlock->GetName(), TTMEva::CycleWord(State.Cycle));
		if (Airlock->IsCycling())
		{
			Line += FString::Printf(TEXT(" %.0f%% of %.1f s"), Airlock->GetStepProgress01() * 100.0f, State.StepSeconds);
		}
		Line += FString::Printf(TEXT(" | inner door %s | hatch opened %d time(s) this mission | changes %d"),
			State.bInnerSealed ? TEXT("SEALED") : TEXT("open"), State.HatchOpenCount, State.ChangeCount);
		OutLines.Add(Line);
		FText Refusal;
		OutLines.Add(Airlock->GetCycleRefusal(Refusal) ? FString::Printf(TEXT("  CYCLE now: refused: %s"), *Refusal.ToString())
			: FString(TEXT("  CYCLE now: allowed")));
		OutLines.Add(Airlock->GetWheelRefusal(Refusal) ? FString::Printf(TEXT("  Wheel now: refused: %s"), *Refusal.ToString())
			: FString::Printf(TEXT("  Wheel now: allowed (%s)"), State.bInnerSealed ? TEXT("unseal") : TEXT("seal")));
		TArray<ACharacter*> InRoom;
		Airlock->GetCharactersInRoom(InRoom);
		FString RoomLine = FString::Printf(TEXT("  In the room: %d"), InRoom.Num());
		for (const ACharacter* Character : InRoom)
		{
			const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
			RoomLine += FString::Printf(TEXT(" | %s %s%s"), *EvaAirlockWho(Character), Suit && Suit->IsSuited() ? TEXT("suited") : TEXT("UNSUITED"),
				TTMEvaPhysicsBridge::IsClipped(Character) ? TEXT(" clipped") : TEXT(""));
		}
		OutLines.Add(RoomLine);
		const FEvaAirlockTuning& T = Airlock->Tuning;
		OutLines.Add(FString::Printf(TEXT("  Tuning: suit on %.1f s, off %.1f s, %d per locker, walk x%.2f | seal %.1f s, unseal %.1f s | cycle out %.1f s, in %.1f s | rack %d"),
			T.SuitOnSeconds, T.SuitOffSeconds, T.SuitsPerLocker, T.SuitWalkSpeedMultiplier, T.InnerSealSeconds, T.InnerUnsealSeconds,
			T.DepressuriseSeconds, T.RepressuriseSeconds, T.HullPlatesOnRack));
		++Count;
	}
	if (Count == 0)
	{
		OutLines.Add(FString::Printf(TEXT("[%s] No AEvaAirlock in this level."), Side));
	}

	for (TActorIterator<AEvaSuitLocker> It(World); It; ++It)
	{
		OutLines.Add(FString::Printf(TEXT("  Suit locker %s: %d/%d suits in"), *It->GetName(), It->GetSuitsAvailable(), It->GetSuitCount()));
	}
	for (TActorIterator<AEvaHullPlateRack> It(World); It; ++It)
	{
		OutLines.Add(FString::Printf(TEXT("  Hull plate rack %s: %d/%d plates on the rack%s"), *It->GetName(), It->GetPlatesOnRack(), It->GetRackSize(),
			It->GetPlatesOnRack() == 0 ? TEXT(" (no plate class until F6b)") : TEXT("")));
	}
	TArray<AEvaTetherReel*> Reels;
	TTMEvaPhysicsBridge::GetAllReels(WorldContextObject, Reels);
	for (const AEvaTetherReel* Reel : Reels)
	{
		bool bLocked = false;
		const bool bKnown = TTMEvaPhysicsBridge::GetReelLocked(Reel, bLocked);
		OutLines.Add(FString::Printf(TEXT("  Reel %s: LOCK %s"), *GetNameSafe(Reel), bKnown ? (bLocked ? TEXT("on") : TEXT("off")) : TEXT("?")));
	}

	int32 Clipped = 0;
	int32 Adrift = 0;
	CountCrewOutside(WorldContextObject, Clipped, Adrift);
	OutLines.Add(FString::Printf(TEXT("  Crew outside: %d clipped, %d adrift"), Clipped, Adrift));
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(*It);
		if (!Suit)
		{
			continue;
		}
		FString Line = FString::Printf(TEXT("  %s: suit %s%s | outside %s | clipped %s"), *EvaAirlockWho(*It),
			Suit->IsSuited() ? TEXT("ON") : TEXT("off"), Suit->GetSuitLocker() ? *FString::Printf(TEXT(" (%s)"), *Suit->GetSuitLocker()->GetName()) : TEXT(""),
			TTMEvaPhysicsBridge::IsOutside(*It) ? TEXT("YES") : TEXT("no"), TTMEvaPhysicsBridge::IsClipped(*It) ? TEXT("yes") : TEXT("no"));
		float LineOut = 0.0f;
		float Max = 0.0f;
		if (TTMEvaPhysicsBridge::GetTether(*It, LineOut, Max))
		{
			Line += FString::Printf(TEXT(" | tether %.1f/%.1f m"), LineOut / 100.0f, Max / 100.0f);
		}
		int32 PuffsLeft = 0;
		int32 PuffsMax = 0;
		if (TTMEvaPhysicsBridge::GetPuffs(*It, PuffsLeft, PuffsMax))
		{
			Line += FString::Printf(TEXT(" | puffs %d/%d"), PuffsLeft, PuffsMax);
		}
		const FString Jets = TTMEvaPhysicsBridge::DescribeJets(*It);
		if (!Jets.IsEmpty())
		{
			Line += TEXT(" | ") + Jets;
		}
		Line += FString::Printf(TEXT(" | braced %s | move %s | walk x%.2f"), TTMEvaPhysicsBridge::IsBraced(*It) ? TEXT("yes") : TEXT("no"),
			*TTMEvaPhysicsBridge::DescribeMovement(*It), Suit->GetWalkSpeedMultiplier());
		OutLines.Add(Line);
	}
	if (const AEvaAirlock* First = Get(WorldContextObject); First && First->HauledInNames.Num() > 0)
	{
		OutLines.Add(FString::Printf(TEXT("  Hauled in by the tether this mission: %s"), *FString::Join(First->HauledInNames, TEXT(", "))));
	}
	OutLines.Add(FString::Printf(TEXT("  %s"), *TTMEvaPhysicsBridge::DescribeBindings(WorldContextObject)));
}

#undef LOCTEXT_NAMESPACE
