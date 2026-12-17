// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/FlightDeckConsole.h"
#include "Flight/AutopilotButton.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/PilotSeat.h"
#include "Flight/RadarRangeKnob.h"
#include "Flight/RadarScopeComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Damage/ShipDamageComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace TTMFlightConsoleLocal
{
	// Socket names (Art/FirstPlayable/README.md "Flight deck")
	const FName ConsoleSocketPilotSeat(TEXT("PilotSeat"));
	const FName ConsoleSocketCopilotSeat(TEXT("CopilotSeat"));
	const FName ConsoleSocketYokePivot(TEXT("YokePivot"));
	const FName ConsoleSocketCourseBall(TEXT("CourseBall"));
	const FName ConsoleSocketDialSpeed(TEXT("Dial_Speed"));
	const FName ConsoleSocketDialFuel(TEXT("Dial_Fuel"));
	const FName ConsoleSocketSlotHull(TEXT("Slot_HullDial"));
	const FName ConsoleSocketSlotRadar(TEXT("Slot_Radar"));
	const FName ConsoleSocketAuto(TEXT("Auto"));
	const FName ConsoleSocketThrottle(TEXT("Throttle"));
	const FName ConsoleSocketWheel(TEXT("Wheel"));
	const FName ConsoleSocketLeverPivot(TEXT("LeverPivot"));
	const FName ConsoleSocketOffCourseLamp(TEXT("OffCourseLamp"));
	const FName ConsoleSocketNeedle(TEXT("Needle"));
	const FName ConsoleSocketGripL(TEXT("Grip_L"));
	const FName ConsoleSocketGripR(TEXT("Grip_R"));
	// F4c (Docs/Art/AsteroidField_Brief.md 4.6 and 5)
	const FName ConsoleSocketThreatBar(TEXT("ThreatBar"));
	const FName ConsoleSocketRadarKnob(TEXT("RadarKnob"));
	const FName ThreatBarSocketArrowLeft(TEXT("Arrow_Left"));
	const FName ThreatBarSocketLampRock(TEXT("Lamp_Rock"));
	const FName ThreatBarSocketLampCollision(TEXT("Lamp_Collision"));
	const FName ThreatBarSocketArrowHigh(TEXT("Arrow_High"));
	const FName ThreatBarSocketArrowLow(TEXT("Arrow_Low"));
	const FName ThreatBarSocketArrowRight(TEXT("Arrow_Right"));

	/** Panel frames without the mesh (+Z out of the panel toward the pilot, +X up it). Hood face leans back 11.3 deg, the
	 *  slope rises 23.6 deg. */
	FRotator ConsolePanelRotation(float TiltFromVerticalDeg)
	{
		const float Rad = FMath::DegreesToRadians(TiltFromVerticalDeg);
		const FVector Up(FMath::Sin(Rad), 0.0f, FMath::Cos(Rad));
		const FVector Out(-FMath::Cos(Rad), 0.0f, FMath::Sin(Rad));
		return FRotationMatrix::MakeFromZX(Out, Up).Rotator();
	}

	constexpr float ConsoleHoodTiltDeg = 11.3f;
	constexpr float ConsoleSlopeTiltDeg = 90.0f - 23.6f;

	/** The yoke column's UCX box (README "Flight deck": 0.20 x 0.20 x 0.82 m from the floor boot), as a half size in cm. */
	const FVector ConsoleYokeBlockerExtent(10.0f, 10.0f, 41.0f);

	/** Speed dial full scale when the nav has no leg info yet (m/s). */
	constexpr float ConsoleDefaultMaxSpeedMs = 200.0f;

	/** The threat bar face leans back 40 deg from the housing's front-bottom edge; face centre at (2.7, 0, 3.2) cm. */
	constexpr float ThreatBarFaceTiltDeg = 40.0f;

	/** A lens on the threat bar face without the housing's sockets: U to the pilot's right, V up the face (cm), its
	 *  arrow turned YawDeg about the face normal (UE sign: + turns +X, up the face, toward the pilot's right). */
	FTransform ThreatBarLensFallback(float U, float V, float YawDeg)
	{
		const float Rad = FMath::DegreesToRadians(ThreatBarFaceTiltDeg);
		const FVector Location(2.7f + FMath::Sin(Rad) * V, U, 3.2f + FMath::Cos(Rad) * V);
		const FQuat Rotation = ConsolePanelRotation(ThreatBarFaceTiltDeg).Quaternion() * FRotator(0.0f, YawDeg, 0.0f).Quaternion();
		return FTransform(Rotation, Location);
	}
}

AFlightDeckConsole::AFlightDeckConsole()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakePart = [this](const TCHAR* Name, USceneComponent* Parent, const FName Socket, bool bCollides)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent, Socket);
		Part->SetCanEverAffectNavigation(false);
		if (!bCollides)
		{
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return Part;
	};

	using namespace TTMFlightConsoleLocal;
	// Only static parts collide: the console and the throttle quadrant keep their UCX (props stop against them), and
	// YokeBlocker stands in for the yoke column. Everything that animates is NoCollision: a part turned every frame without
	// a teleport would sweep into resting crates and shove them.
	ConsoleMesh = MakePart(TEXT("ConsoleMesh"), Root, NAME_None, true);
	ConsoleMesh->SetCanEverAffectNavigation(true);
	YokeColumn = MakePart(TEXT("YokeColumn"), ConsoleMesh, ConsoleSocketYokePivot, false);
	YokeWheel = MakePart(TEXT("YokeWheel"), YokeColumn, ConsoleSocketWheel, false);

	YokeBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("YokeBlocker"));
	YokeBlocker->SetupAttachment(ConsoleMesh, ConsoleSocketYokePivot);
	YokeBlocker->SetBoxExtent(ConsoleYokeBlockerExtent);
	YokeBlocker->SetRelativeLocation(FVector(0.0f, 0.0f, ConsoleYokeBlockerExtent.Z));
	YokeBlocker->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	YokeBlocker->SetGenerateOverlapEvents(false);
	YokeBlocker->SetCanEverAffectNavigation(false);
	ThrottleQuadrant = MakePart(TEXT("ThrottleQuadrant"), ConsoleMesh, ConsoleSocketThrottle, true);
	ThrottleLever = MakePart(TEXT("ThrottleLever"), ThrottleQuadrant, ConsoleSocketLeverPivot, false);
	CourseBallHousing = MakePart(TEXT("CourseBallHousing"), ConsoleMesh, ConsoleSocketCourseBall, false);
	CourseBall = MakePart(TEXT("CourseBall"), ConsoleMesh, ConsoleSocketCourseBall, false);
	CourseBallMarker = MakePart(TEXT("CourseBallMarker"), ConsoleMesh, ConsoleSocketCourseBall, false);
	OffCourseLamp = MakePart(TEXT("OffCourseLamp"), CourseBallHousing, ConsoleSocketOffCourseLamp, false);
	SpeedDialFace = MakePart(TEXT("SpeedDialFace"), ConsoleMesh, ConsoleSocketDialSpeed, false);
	SpeedNeedle = MakePart(TEXT("SpeedNeedle"), SpeedDialFace, ConsoleSocketNeedle, false);
	FuelDialFace = MakePart(TEXT("FuelDialFace"), ConsoleMesh, ConsoleSocketDialFuel, false);
	FuelNeedle = MakePart(TEXT("FuelNeedle"), FuelDialFace, ConsoleSocketNeedle, false);
	HullSlotPlate = MakePart(TEXT("HullSlotPlate"), ConsoleMesh, ConsoleSocketSlotHull, false);
	HullNeedle = MakePart(TEXT("HullNeedle"), HullSlotPlate, ConsoleSocketNeedle, false);
	RadarSlotPlate = MakePart(TEXT("RadarSlotPlate"), ConsoleMesh, ConsoleSocketSlotRadar, false);
	ThreatBarHousing = MakePart(TEXT("ThreatBarHousing"), ConsoleMesh, ConsoleSocketThreatBar, false);
	RockLamp = MakePart(TEXT("RockLamp"), ThreatBarHousing, ThreatBarSocketLampRock, false);
	CollisionLamp = MakePart(TEXT("CollisionLamp"), ThreatBarHousing, ThreatBarSocketLampCollision, false);
	ArrowLeft = MakePart(TEXT("ArrowLeft"), ThreatBarHousing, ThreatBarSocketArrowLeft, false);
	ArrowRight = MakePart(TEXT("ArrowRight"), ThreatBarHousing, ThreatBarSocketArrowRight, false);
	ArrowHigh = MakePart(TEXT("ArrowHigh"), ThreatBarHousing, ThreatBarSocketArrowHigh, false);
	ArrowLow = MakePart(TEXT("ArrowLow"), ThreatBarHousing, ThreatBarSocketArrowLow, false);

	RadarScope = CreateDefaultSubobject<URadarScopeComponent>(TEXT("RadarScope"));

	auto Kit = [](const TCHAR* Name) { return TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name)); };
	ConsoleMeshAsset = Kit(TEXT("SM_FlightDeck_Console"));
	YokeColumnMeshAsset = Kit(TEXT("SM_FlightDeck_YokeColumn"));
	YokeWheelMeshAsset = Kit(TEXT("SM_FlightDeck_YokeWheel"));
	ThrottleQuadrantMeshAsset = Kit(TEXT("SM_FlightDeck_ThrottleQuadrant"));
	ThrottleLeverMeshAsset = Kit(TEXT("SM_FlightDeck_ThrottleLever"));
	CourseBallHousingMeshAsset = Kit(TEXT("SM_FlightDeck_CourseBallHousing"));
	CourseBallMeshAsset = Kit(TEXT("SM_FlightDeck_CourseBall"));
	CourseBallMarkerMeshAsset = Kit(TEXT("SM_FlightDeck_CourseBallMarker"));
	OffCourseLampOffMeshAsset = Kit(TEXT("SM_FlightDeck_OffCourseLamp_Off"));
	OffCourseLampOnMeshAsset = Kit(TEXT("SM_FlightDeck_OffCourseLamp_On"));
	SpeedDialFaceMeshAsset = Kit(TEXT("SM_FlightDeck_DialFace_Speed"));
	FuelDialFaceMeshAsset = Kit(TEXT("SM_FlightDeck_DialFace_Fuel"));
	NeedleMeshAsset = Kit(TEXT("SM_FlightDeck_DialNeedle"));
	BlankPlateMeshAsset = Kit(TEXT("SM_FlightDeck_BlankPlate"));
	HullDialFaceMeshAsset = Kit(TEXT("SM_FlightDeck_DialFace_Hull"));
	RadarScopeMeshAsset = Kit(TEXT("SM_FlightDeck_RadarScope"));
	ThreatBarMeshAsset = Kit(TEXT("SM_FlightDeck_ThreatBar"));
	RockLampOffMeshAsset = Kit(TEXT("SM_FlightDeck_RockLamp_Off"));
	RockLampOnMeshAsset = Kit(TEXT("SM_FlightDeck_RockLamp_On"));
	CollisionLampOffMeshAsset = Kit(TEXT("SM_FlightDeck_CollisionLamp_Off"));
	CollisionLampOnMeshAsset = Kit(TEXT("SM_FlightDeck_CollisionLamp_On"));
	ThreatArrowOffMeshAsset = Kit(TEXT("SM_FlightDeck_ThreatArrow_Off"));
	ThreatArrowOnMeshAsset = Kit(TEXT("SM_FlightDeck_ThreatArrow_On"));
}

void AFlightDeckConsole::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	PlaceParts();
}

void AFlightDeckConsole::BeginPlay()
{
	Super::BeginPlay();
	// Meshes may have been imported after the console was placed
	PlaceParts();
	HandPartsToRadar();
}

void AFlightDeckConsole::HandPartsToRadar()
{
	if (!RadarScope)
	{
		return;
	}
	using namespace TTMFlightDeckAssets;

	FRadarDeckParts Parts;
	Parts.Screen = RadarSlotPlate;
	Parts.bScreenIsScope = bRadarScopeMesh;
	Parts.ThreatBar = ThreatBarHousing;
	Parts.KlaxonAttach = LinkedKlaxonHorn ? LinkedKlaxonHorn->GetRootComponent() : nullptr;
	Parts.RockLamp = RockLamp;
	Parts.CollisionLamp = CollisionLamp;
	Parts.ArrowLeft = ArrowLeft;
	Parts.ArrowRight = ArrowRight;
	Parts.ArrowHigh = ArrowHigh;
	Parts.ArrowLow = ArrowLow;
	Parts.RockOff = LoadMeshIfPresent(RockLampOffMeshAsset);
	Parts.RockOn = LoadMeshIfPresent(RockLampOnMeshAsset);
	Parts.CollisionOff = LoadMeshIfPresent(CollisionLampOffMeshAsset);
	Parts.CollisionOn = LoadMeshIfPresent(CollisionLampOnMeshAsset);
	Parts.ArrowOff = LoadMeshIfPresent(ThreatArrowOffMeshAsset);
	Parts.ArrowOn = LoadMeshIfPresent(ThreatArrowOnMeshAsset);
	Parts.RangeKnob = LinkedRangeKnob;
	RadarScope->SetDeckParts(Parts);
}

bool AFlightDeckConsole::GetFallbackSocketTransform(FName Socket, FTransform& OutLocal)
{
	using namespace TTMFlightConsoleLocal;

	// The brief's deck positions in cm with Y flipped (the kit's +Y, the pilot's left, is UE -Y)
	const FRotator Hood = ConsolePanelRotation(ConsoleHoodTiltDeg);
	const FRotator Slope = ConsolePanelRotation(ConsoleSlopeTiltDeg);
	if (Socket == ConsoleSocketPilotSeat)      { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-108.0f, 0.0f, 0.0f)); return true; }
	// Ship layout L3 (Docs/Art/ShipLayout_Brief.md section 8: kit (-108, -58, 0), starboard = UE +58)
	if (Socket == ConsoleSocketCopilotSeat)    { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-108.0f, 58.0f, 0.0f)); return true; }
	if (Socket == ConsoleSocketYokePivot)      { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-55.0f, 0.0f, 0.0f)); return true; }
	if (Socket == ConsoleSocketCourseBall)     { OutLocal = FTransform(FRotator::ZeroRotator, FVector(6.0f, 0.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketDialSpeed)      { OutLocal = FTransform(Hood, FVector(-5.0f, -42.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketDialFuel)       { OutLocal = FTransform(Hood, FVector(-5.0f, 82.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketSlotHull)       { OutLocal = FTransform(Hood, FVector(-5.0f, -82.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketSlotRadar)      { OutLocal = FTransform(Hood, FVector(-5.0f, 44.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketAuto)           { OutLocal = FTransform(Slope, FVector(-24.0f, -34.0f, 67.0f)); return true; }
	if (Socket == ConsoleSocketThrottle)       { OutLocal = FTransform(Slope, FVector(-24.0f, 36.0f, 67.0f)); return true; }
	// F4c (Docs/Art/AsteroidField_Brief.md 4.6 and 5; kit y -22 and -27 = UE +22 and +27)
	if (Socket == ConsoleSocketRadarKnob)      { OutLocal = FTransform(Hood, FVector(-4.6f, 22.0f, 91.0f)); return true; }
	if (Socket == ConsoleSocketThreatBar)      { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-8.0f, 27.0f, 106.0f)); return true; }
	return false;
}

void AFlightDeckConsole::GatherParts(TArray<FDeckPart>& OutParts) const
{
	using namespace TTMFlightConsoleLocal;

	auto Add = [&OutParts](UStaticMeshComponent* Component, USceneComponent* Parent, FName Socket, const FTransform& Fallback, const FVector& Scale)
	{
		FDeckPart Part;
		Part.Component = Component;
		Part.Parent = Parent;
		Part.Socket = Socket;
		Part.Fallback = Fallback;
		Part.Scale = Scale;
		OutParts.Add(Part);
	};
	auto ConsoleFallback = [](FName Socket)
	{
		FTransform Local = FTransform::Identity;
		GetFallbackSocketTransform(Socket, Local);
		return Local;
	};

	const FVector One = FVector::OneVector;
	// Parents before children (a child's socket needs its parent's mesh)
	Add(YokeColumn, ConsoleMesh, ConsoleSocketYokePivot, ConsoleFallback(ConsoleSocketYokePivot), One);
	Add(YokeWheel, YokeColumn, ConsoleSocketWheel, FTransform(FVector(0.0f, 0.0f, 88.0f)), One);
	Add(ThrottleQuadrant, ConsoleMesh, ConsoleSocketThrottle, ConsoleFallback(ConsoleSocketThrottle), One);
	Add(ThrottleLever, ThrottleQuadrant, ConsoleSocketLeverPivot, FTransform(FVector(0.0f, 0.0f, 5.0f)), One);
	Add(CourseBallHousing, ConsoleMesh, ConsoleSocketCourseBall, ConsoleFallback(ConsoleSocketCourseBall), One);
	Add(CourseBall, ConsoleMesh, ConsoleSocketCourseBall, ConsoleFallback(ConsoleSocketCourseBall), One);
	Add(CourseBallMarker, ConsoleMesh, ConsoleSocketCourseBall, ConsoleFallback(ConsoleSocketCourseBall), One);
	// The lamp tab at the bezel's 10 o'clock (the pilot's upper left), facing the pilot
	Add(OffCourseLamp, CourseBallHousing, ConsoleSocketOffCourseLamp,
		FTransform(ConsolePanelRotation(ConsoleHoodTiltDeg), FVector(-3.0f, -10.0f, 10.0f)), One);
	Add(SpeedDialFace, ConsoleMesh, ConsoleSocketDialSpeed, ConsoleFallback(ConsoleSocketDialSpeed), One);
	Add(SpeedNeedle, SpeedDialFace, ConsoleSocketNeedle, FTransform(FVector(0.0f, 0.0f, 5.0f)), One);
	Add(FuelDialFace, ConsoleMesh, ConsoleSocketDialFuel, ConsoleFallback(ConsoleSocketDialFuel), One);
	Add(FuelNeedle, FuelDialFace, ConsoleSocketNeedle, FTransform(FVector(0.0f, 0.0f, 5.0f)), One);
	Add(HullSlotPlate, ConsoleMesh, ConsoleSocketSlotHull, ConsoleFallback(ConsoleSocketSlotHull), One);
	Add(HullNeedle, HullSlotPlate, ConsoleSocketNeedle, FTransform(FVector(0.0f, 0.0f, 5.0f)), One);
	Add(RadarSlotPlate, ConsoleMesh, ConsoleSocketSlotRadar, ConsoleFallback(ConsoleSocketSlotRadar), bRadarScopeMesh ? One : RadarPlateScale);

	// F4c: the threat bar and its lenses (brief section 5). Arrows point the way the brief draws them: LEFT +90, RIGHT -90,
	// HIGH 180 (down the face), LOW 0 (up it), UE yaw about the face normal.
	Add(ThreatBarHousing, ConsoleMesh, ConsoleSocketThreatBar, ConsoleFallback(ConsoleSocketThreatBar), One);
	Add(ArrowLeft, ThreatBarHousing, ThreatBarSocketArrowLeft, ThreatBarLensFallback(-14.5f, 0.0f, 90.0f), One);
	Add(RockLamp, ThreatBarHousing, ThreatBarSocketLampRock, ThreatBarLensFallback(-7.5f, 0.0f, 0.0f), One);
	Add(CollisionLamp, ThreatBarHousing, ThreatBarSocketLampCollision, ThreatBarLensFallback(1.5f, 0.0f, 0.0f), One);
	Add(ArrowHigh, ThreatBarHousing, ThreatBarSocketArrowHigh, ThreatBarLensFallback(9.5f, 1.9f, 180.0f), One);
	Add(ArrowLow, ThreatBarHousing, ThreatBarSocketArrowLow, ThreatBarLensFallback(9.5f, -1.9f, 0.0f), One);
	Add(ArrowRight, ThreatBarHousing, ThreatBarSocketArrowRight, ThreatBarLensFallback(14.5f, 0.0f, -90.0f), One);
}

void AFlightDeckConsole::PlaceParts()
{
	using namespace TTMFlightDeckAssets;

	ApplyMesh(ConsoleMesh, ConsoleMeshAsset);
	ApplyMesh(YokeColumn, YokeColumnMeshAsset);
	ApplyMesh(YokeWheel, YokeWheelMeshAsset);
	ApplyMesh(ThrottleQuadrant, ThrottleQuadrantMeshAsset);
	ApplyMesh(ThrottleLever, ThrottleLeverMeshAsset);
	ApplyMesh(CourseBallHousing, CourseBallHousingMeshAsset);
	ApplyMesh(CourseBall, CourseBallMeshAsset);
	ApplyMesh(CourseBallMarker, CourseBallMarkerMeshAsset);
	ApplyMesh(SpeedDialFace, SpeedDialFaceMeshAsset);
	ApplyMesh(SpeedNeedle, NeedleMeshAsset);
	ApplyMesh(FuelDialFace, FuelDialFaceMeshAsset);
	ApplyMesh(FuelNeedle, NeedleMeshAsset);
	// F3: the hull dial replaces the blank plate in its slot; until the face is imported the plate stays, needle hidden
	const bool bHullDial = LoadMeshIfPresent(HullDialFaceMeshAsset) != nullptr;
	ApplyMesh(HullSlotPlate, bHullDial ? HullDialFaceMeshAsset : BlankPlateMeshAsset);
	ApplyMesh(HullNeedle, NeedleMeshAsset);
	HullNeedle->SetVisibility(bHullDial);
	// F4c: the radar scope replaces the blank plate in its slot once imported
	bRadarScopeMesh = LoadMeshIfPresent(RadarScopeMeshAsset) != nullptr;
	ApplyMesh(RadarSlotPlate, bRadarScopeMesh ? RadarScopeMeshAsset : BlankPlateMeshAsset);
	ApplyMesh(ThreatBarHousing, ThreatBarMeshAsset);
	// Lenses start dark (the Off meshes); the radar lights them in play
	ApplyMesh(RockLamp, RockLampOffMeshAsset);
	ApplyMesh(CollisionLamp, CollisionLampOffMeshAsset);
	ApplyMesh(ArrowLeft, ThreatArrowOffMeshAsset);
	ApplyMesh(ArrowRight, ThreatArrowOffMeshAsset);
	ApplyMesh(ArrowHigh, ThreatArrowOffMeshAsset);
	ApplyMesh(ArrowLow, ThreatArrowOffMeshAsset);

	LoadedLampOff = LoadMeshIfPresent(OffCourseLampOffMeshAsset);
	LoadedLampOn = LoadMeshIfPresent(OffCourseLampOnMeshAsset);
	bLampMeshSet = false;
	SetLamp(bLampLit);

	TArray<FDeckPart> Parts;
	GatherParts(Parts);
	for (const FDeckPart& Part : Parts)
	{
		if (!Part.Component || !Part.Parent)
		{
			continue;
		}
		const UStaticMeshComponent* ParentMesh = Cast<UStaticMeshComponent>(Part.Parent);
		if (ParentMesh && ParentMesh->DoesSocketExist(Part.Socket))
		{
			Part.Component->AttachToComponent(Part.Parent, FAttachmentTransformRules::KeepRelativeTransform, Part.Socket);
			Part.Component->SetRelativeTransform(FTransform(FQuat::Identity, FVector::ZeroVector, Part.Scale));
		}
		else
		{
			Part.Component->AttachToComponent(Part.Parent, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			Part.Component->SetRelativeTransform(FTransform(Part.Fallback.GetRotation(), Part.Fallback.GetLocation(), Part.Scale));
		}
	}

	// The yoke column's static collision stand-in: on the column's socket (or its fallback spot), never animated
	if (YokeBlocker && ConsoleMesh)
	{
		using namespace TTMFlightConsoleLocal;
		const FTransform BlockerLocal(FVector(0.0f, 0.0f, ConsoleYokeBlockerExtent.Z));
		if (ConsoleMesh->DoesSocketExist(ConsoleSocketYokePivot))
		{
			YokeBlocker->AttachToComponent(ConsoleMesh, FAttachmentTransformRules::KeepRelativeTransform, ConsoleSocketYokePivot);
			YokeBlocker->SetRelativeTransform(BlockerLocal);
		}
		else
		{
			FTransform Pivot = FTransform::Identity;
			GetFallbackSocketTransform(ConsoleSocketYokePivot, Pivot);
			YokeBlocker->AttachToComponent(ConsoleMesh, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			YokeBlocker->SetRelativeTransform(BlockerLocal * Pivot);
		}
	}

	// Rest poses: the animation turns each moving part from here
	YokeColumnRest = YokeColumn->GetRelativeRotation();
	YokeWheelRest = YokeWheel->GetRelativeRotation();
	ThrottleLeverRest = ThrottleLever->GetRelativeRotation();
	SpeedNeedleRest = SpeedNeedle->GetRelativeRotation();
	FuelNeedleRest = FuelNeedle->GetRelativeRotation();
	HullNeedleRest = HullNeedle->GetRelativeRotation();
	CourseBallRest = CourseBall->GetRelativeRotation();

	// Editor and before the first nav frame: idle lever, empty speed, full fuel
	ThrottleLever->SetRelativeRotation((ThrottleLeverRest.Quaternion() * FRotator(ThrottleIdlePitchDeg, 0.0f, 0.0f).Quaternion()).Rotator());
	SpeedNeedle->SetRelativeRotation((SpeedNeedleRest.Quaternion() * FRotator(0.0f, NeedleEmptyYawDeg, 0.0f).Quaternion()).Rotator());
	FuelNeedle->SetRelativeRotation((FuelNeedleRest.Quaternion() * FRotator(0.0f, NeedleFullYawDeg, 0.0f).Quaternion()).Rotator());
	HullNeedle->SetRelativeRotation((HullNeedleRest.Quaternion() * FRotator(0.0f, NeedleFullYawDeg, 0.0f).Quaternion()).Rotator());
}

void AFlightDeckConsole::SetLamp(bool bLit)
{
	if (!OffCourseLamp)
	{
		return;
	}
	if (bLit == bLampLit && bLampMeshSet)
	{
		return;
	}
	bLampLit = bLit;
	UStaticMesh* Wanted = bLit ? LoadedLampOn.Get() : LoadedLampOff.Get();
	if (Wanted)
	{
		OffCourseLamp->SetStaticMesh(Wanted);
		bLampMeshSet = true;
	}
}

void AFlightDeckConsole::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AnimateFromNav(DeltaSeconds);
}

void AFlightDeckConsole::AnimateFromNav(float DeltaSeconds)
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return;
	}

	// Yoke and lever: the nav's (pilot or AUTO, every machine); the pilot's own input on their machine while AUTO is off
	FVector Yoke = Nav->GetYoke();
	float Lever = Nav->GetThrottleLever();
	FVector LocalYoke = FVector::ZeroVector;
	float LocalLever = 0.0f;
	if (!Nav->IsAutopilotOn() && APilotSeat::GetLocalPilotControls(this, LocalYoke, LocalLever))
	{
		Yoke = LocalYoke;
		Lever = LocalLever;
	}

	const float Pull = FMath::Clamp(static_cast<float>(Yoke.X), -1.0f, 1.0f);
	const float ColumnPitch = Pull >= 0.0f ? Pull * YokePulledPitchDeg : -Pull * YokePushedPitchDeg;
	YokeColumn->SetRelativeRotation((YokeColumnRest.Quaternion() * FRotator(ColumnPitch, 0.0f, 0.0f).Quaternion()).Rotator());

	const float WheelRoll = FMath::Clamp(static_cast<float>(Yoke.Z), -1.0f, 1.0f) * WheelRollAtFullRightDeg;
	YokeWheel->SetRelativeRotation((YokeWheelRest.Quaternion() * FRotator(0.0f, 0.0f, WheelRoll).Quaternion()).Rotator());

	const float LeverPitch = FMath::Lerp(ThrottleIdlePitchDeg, ThrottleFullPitchDeg, FMath::Clamp(Lever, 0.0f, 1.0f));
	ThrottleLever->SetRelativeRotation((ThrottleLeverRest.Quaternion() * FRotator(LeverPitch, 0.0f, 0.0f).Quaternion()).Rotator());

	// Course ball. The pilot sees the ball's -X side, so its texture is the world mirrored front to back: the rotation that
	// keeps the nose direction at the centre of view is the inverse attitude conjugated by that mirror (roll inverted,
	// pitch and yaw kept): Roll(-r) * Pitch(p) * Yaw(y). The yaw is measured from the lane-centre heading (the line leads
	// the gopher back to the middle of the lane).
	const FRotator Attitude = Nav->GetAttitude();
	const FVector2D Lane = Nav->GetLaneOffsetNormalized();
	const float BallPitch = Attitude.Pitch * CourseBallAxisSigns.X;
	const float BallYaw = (Attitude.Yaw + CourseBallLaneLeadDeg * FMath::Clamp(static_cast<float>(Lane.X), -1.5f, 1.5f)) * CourseBallAxisSigns.Y;
	const float BallRoll = Attitude.Roll * CourseBallAxisSigns.Z;
	const FQuat Ball = FRotator(0.0f, 0.0f, -BallRoll).Quaternion() * FRotator(BallPitch, 0.0f, 0.0f).Quaternion() * FRotator(0.0f, BallYaw, 0.0f).Quaternion();
	CourseBall->SetRelativeRotation((CourseBallRest.Quaternion() * Ball).Rotator());

	// Needles ease toward the value (mechanical feel)
	const float FullScale = SpeedDialFullScaleMs > 0.0f ? SpeedDialFullScaleMs
		: (Nav->GetLegInfo().MaxSpeedMs > 0.0f ? Nav->GetLegInfo().MaxSpeedMs : TTMFlightConsoleLocal::ConsoleDefaultMaxSpeedMs);
	const float SpeedValue = FMath::Clamp(Nav->GetSpeedMs() / FullScale, 0.0f, 1.0f);
	const float FuelValue = FMath::Clamp(Nav->GetFuelPercent() / 100.0f, 0.0f, 1.0f);
	const float Ease = NeedleResponseSeconds > 0.0f ? 1.0f - FMath::Exp(-FMath::Max(DeltaSeconds, 0.0f) / NeedleResponseSeconds) : 1.0f;
	ShownSpeedValue = FMath::Lerp(ShownSpeedValue, SpeedValue, Ease);
	ShownFuelValue = FMath::Lerp(ShownFuelValue, FuelValue, Ease);
	SpeedNeedle->SetRelativeRotation((SpeedNeedleRest.Quaternion() * FRotator(0.0f, FMath::Lerp(NeedleEmptyYawDeg, NeedleFullYawDeg, ShownSpeedValue), 0.0f).Quaternion()).Rotator());
	FuelNeedle->SetRelativeRotation((FuelNeedleRest.Quaternion() * FRotator(0.0f, FMath::Lerp(NeedleEmptyYawDeg, NeedleFullYawDeg, ShownFuelValue), 0.0f).Quaternion()).Rotator());

	// Hull dial (F3): the replicated hull integrity, same sweep as fuel (1 = full at 4:30, 0 = TOW at 7:30)
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const float HullValue = Damage ? Damage->GetHullIntegrity01() : 1.0f;
	ShownHullValue = FMath::Lerp(ShownHullValue, HullValue, Ease);
	HullNeedle->SetRelativeRotation((HullNeedleRest.Quaternion() * FRotator(0.0f, FMath::Lerp(NeedleEmptyYawDeg, NeedleFullYawDeg, ShownHullValue), 0.0f).Quaternion()).Rotator());

	// OFF COURSE: flashes in flight while in the lane wall or near it ("the course ball scolds you")
	const bool bOffCourse = Nav->GetNavMode() == EShipNavMode::Flight
		&& (Nav->IsInLaneWall() || FMath::Max(FMath::Abs(Lane.X), FMath::Abs(Lane.Y)) >= OffCourseLaneFraction);
	bool bLit = bOffCourse;
	if (bOffCourse && OffCourseFlashHz > 0.0f)
	{
		const double Phase = FMath::Fmod(GetWorld()->GetTimeSeconds() * static_cast<double>(OffCourseFlashHz), 1.0);
		bLit = Phase < 0.5;
	}
	SetLamp(bLit);
}

FTransform AFlightDeckConsole::GetDeckSocketTransform(FName Socket) const
{
	if (ConsoleMesh && ConsoleMesh->DoesSocketExist(Socket))
	{
		return ConsoleMesh->GetSocketTransform(Socket, RTS_World);
	}
	FTransform Local = FTransform::Identity;
	GetFallbackSocketTransform(Socket, Local);
	const FTransform Base = ConsoleMesh ? ConsoleMesh->GetComponentTransform() : GetActorTransform();
	return Local * Base;
}

FTransform AFlightDeckConsole::GetYokeGripTransform(bool bLeft) const
{
	const FName Socket = bLeft ? TTMFlightConsoleLocal::ConsoleSocketGripL : TTMFlightConsoleLocal::ConsoleSocketGripR;
	if (YokeWheel && YokeWheel->DoesSocketExist(Socket))
	{
		return YokeWheel->GetSocketTransform(Socket, RTS_World);
	}
	// The kit's Grip_L is at +17 (the pilot's left), UE -17
	const FTransform Local(FVector(0.0f, bLeft ? -17.0f : 17.0f, 6.0f));
	return YokeWheel ? Local * YokeWheel->GetComponentTransform() : Local * GetActorTransform();
}

void AFlightDeckConsole::SnapLinkedActors()
{
	auto Snap = [this](AActor* Actor, FName Socket)
	{
		if (!Actor)
		{
			return;
		}
		const FTransform Target = GetDeckSocketTransform(Socket);
#if WITH_EDITOR
		Actor->Modify();
#endif
		Actor->SetActorLocationAndRotation(Target.GetLocation(), Target.GetRotation());
	};
	Snap(LinkedPilotSeat, TTMFlightConsoleLocal::ConsoleSocketPilotSeat);
	Snap(LinkedCopilotSeat, TTMFlightConsoleLocal::ConsoleSocketCopilotSeat);
	Snap(LinkedAutoButton, TTMFlightConsoleLocal::ConsoleSocketAuto);
	Snap(LinkedRangeKnob, TTMFlightConsoleLocal::ConsoleSocketRadarKnob);
}
