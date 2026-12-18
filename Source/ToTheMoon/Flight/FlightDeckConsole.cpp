// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/FlightDeckConsole.h"
#include "Flight/AutopilotButton.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/PilotSeat.h"
#include "Flight/RadarRangeKnob.h"
#include "Flight/RadarScopeComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipNavTypes.h"
#include "Flight/ShipFlyDamageTypes.h"
#include "Damage/ShipDamageComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaTypes.h"
#include "Passengers/InFlightEventComponent.h"
#include "Preflight/HoldDoor.h"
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
	// Ship layout L3 (Art/FirstPlayable/README.md "Ship layout"): the DOORS & AIR panel and its lens sockets
	const FName ConsoleSocketDoorAirPanel(TEXT("DoorAirPanel"));
	const FName DoorAirSocketLampRear(TEXT("Lamp_Rear"));
	const FName DoorAirSocketLampInner(TEXT("Lamp_Inner"));
	const FName DoorAirSocketLampHold(TEXT("Lamp_Hold"));
	const FName DoorAirSocketLampLoose(TEXT("Lamp_Loose"));
	constexpr int32 ConsoleDoorAirRows = 4;
	// F7a fly-damage lamps (Art/FirstPlayable/build_f7a.py): three tiles on the hood face, the red line on the quadrant.
	// The sockets are optional (the console mesh has none yet: the fallback spots below are build_f7a.py's LAMP_SPOTS)
	const FName ConsoleSocketThrusterLampL(TEXT("Lamp_ThrusterL"));
	const FName ConsoleSocketThrusterLampR(TEXT("Lamp_ThrusterR"));
	const FName ConsoleSocketEngineLimit(TEXT("Lamp_EngineLimit"));
	const FName QuadrantSocketRedLine(TEXT("RedLine"));
	/** The quadrant top's arc centre (quadrant frame, cm): the red line's pivot (build_first_playable.py TQ_ZC). */
	const FVector ConsoleRedLinePivot(0.0f, 0.0f, -21.0f);
	/** FlyDamageLampMeshes slots: left Off / Amber / Red, right Off / Amber / Red, ENGINE LIMIT Off / On, the red line lit,
	 *  the red line unlit */
	constexpr int32 ConsoleFlyLampLeft = 0;
	constexpr int32 ConsoleFlyLampRight = 3;
	constexpr int32 ConsoleFlyLampLimitOff = 6;
	constexpr int32 ConsoleFlyLampLimitOn = 7;
	constexpr int32 ConsoleFlyLampRedLine = 8;
	constexpr int32 ConsoleFlyLampRedLineOff = 9;
	constexpr int32 ConsoleFlyLampCount = 10;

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
	DoorAirPanel = MakePart(TEXT("DoorAirPanel"), ConsoleMesh, ConsoleSocketDoorAirPanel, false);
	DoorLampRear = MakePart(TEXT("DoorLampRear"), DoorAirPanel, DoorAirSocketLampRear, false);
	DoorLampInner = MakePart(TEXT("DoorLampInner"), DoorAirPanel, DoorAirSocketLampInner, false);
	DoorLampHold = MakePart(TEXT("DoorLampHold"), DoorAirPanel, DoorAirSocketLampHold, false);
	DoorLampLoose = MakePart(TEXT("DoorLampLoose"), DoorAirPanel, DoorAirSocketLampLoose, false);
	ThrusterLampL = MakePart(TEXT("ThrusterLampL"), ConsoleMesh, ConsoleSocketThrusterLampL, false);
	ThrusterLampR = MakePart(TEXT("ThrusterLampR"), ConsoleMesh, ConsoleSocketThrusterLampR, false);
	EngineLimitLamp = MakePart(TEXT("EngineLimitLamp"), ConsoleMesh, ConsoleSocketEngineLimit, false);
	ThrottleRedLine = MakePart(TEXT("ThrottleRedLine"), ThrottleQuadrant, QuadrantSocketRedLine, false);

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
	DoorAirPanelMeshAsset = Kit(TEXT("SM_FlightDeck_DoorAirPanel"));
	ThrusterLampLeftOffMeshAsset = Kit(TEXT("SM_FlightDeck_ThrusterLamp_L_Off"));
	ThrusterLampLeftAmberMeshAsset = Kit(TEXT("SM_FlightDeck_ThrusterLamp_L_Amber"));
	ThrusterLampLeftRedMeshAsset = Kit(TEXT("SM_FlightDeck_ThrusterLamp_L_Red"));
	ThrusterLampRightOffMeshAsset = Kit(TEXT("SM_FlightDeck_ThrusterLamp_R_Off"));
	ThrusterLampRightAmberMeshAsset = Kit(TEXT("SM_FlightDeck_ThrusterLamp_R_Amber"));
	ThrusterLampRightRedMeshAsset = Kit(TEXT("SM_FlightDeck_ThrusterLamp_R_Red"));
	EngineLimitLampOffMeshAsset = Kit(TEXT("SM_FlightDeck_EngineLimitLamp_Off"));
	EngineLimitLampOnMeshAsset = Kit(TEXT("SM_FlightDeck_EngineLimitLamp_On"));
	ThrottleRedLineMeshAsset = Kit(TEXT("SM_FlightDeck_ThrottleRedLine"));
	ThrottleRedLineOffMeshAsset = Kit(TEXT("SM_FlightDeck_ThrottleRedLine_Off"));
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

	// The ship layout console (Art/FirstPlayable/README.md "Ship layout", console sockets), in cm with Y flipped (the
	// kit's +Y, port and the pilot's side, is UE -Y). Hood and slope X / Z are the F1 console's (the profile is the same).
	const FRotator Hood = ConsolePanelRotation(ConsoleHoodTiltDeg);
	const FRotator Slope = ConsolePanelRotation(ConsoleSlopeTiltDeg);
	// The centre pedestal's top rises 6 cm over its 60 cm toward the nose
	const FRotator Pedestal(FMath::RadiansToDegrees(FMath::Atan2(6.0f, 60.0f)), 0.0f, 0.0f);
	if (Socket == ConsoleSocketPilotSeat)      { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-108.0f, -58.0f, 0.0f)); return true; }
	if (Socket == ConsoleSocketCopilotSeat)    { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-108.0f, 58.0f, 0.0f)); return true; }
	if (Socket == ConsoleSocketYokePivot)      { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-55.0f, -58.0f, 0.0f)); return true; }
	if (Socket == ConsoleSocketCourseBall)     { OutLocal = FTransform(FRotator::ZeroRotator, FVector(6.0f, -58.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketDialSpeed)      { OutLocal = FTransform(Hood, FVector(-5.0f, -89.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketDialFuel)       { OutLocal = FTransform(Hood, FVector(-5.0f, -117.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketSlotHull)       { OutLocal = FTransform(Hood, FVector(-5.0f, 36.0f, 89.0f)); return true; }
	if (Socket == ConsoleSocketSlotRadar)      { OutLocal = FTransform(Hood, FVector(-5.0f, 0.0f, 89.0f)); return true; }
	// Throttle and AUTO on the centre pedestal between the seats
	if (Socket == ConsoleSocketAuto)           { OutLocal = FTransform(Pedestal, FVector(-88.0f, 0.0f, 67.2f)); return true; }
	if (Socket == ConsoleSocketThrottle)       { OutLocal = FTransform(Pedestal, FVector(-62.0f, -4.0f, 69.8f)); return true; }
	if (Socket == ConsoleSocketRadarKnob)      { OutLocal = FTransform(Slope, FVector(-24.0f, 0.0f, 67.0f)); return true; }
	if (Socket == ConsoleSocketThreatBar)      { OutLocal = FTransform(FRotator::ZeroRotator, FVector(-8.0f, -12.0f, 105.4f)); return true; }
	// Ship layout L3: on the copilot's half of the slope (kit y -72 = UE +72); only used once the panel mesh exists
	if (Socket == ConsoleSocketDoorAirPanel)   { OutLocal = FTransform(Slope, FVector(-24.0f, 72.0f, 67.0f)); return true; }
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

	// Ship layout L3: the DOORS & AIR panel, its four lens rows top to bottom (panel frame: +X up, +Z out)
	Add(DoorAirPanel, ConsoleMesh, ConsoleSocketDoorAirPanel, ConsoleFallback(ConsoleSocketDoorAirPanel), One);
	Add(DoorLampRear, DoorAirPanel, DoorAirSocketLampRear, FTransform(FVector(4.5f, 11.0f, 1.0f)), One);
	Add(DoorLampInner, DoorAirPanel, DoorAirSocketLampInner, FTransform(FVector(1.5f, 11.0f, 1.0f)), One);
	Add(DoorLampHold, DoorAirPanel, DoorAirSocketLampHold, FTransform(FVector(-1.5f, 11.0f, 1.0f)), One);
	Add(DoorLampLoose, DoorAirPanel, DoorAirSocketLampLoose, FTransform(FVector(-4.5f, 11.0f, 1.0f)), One);

	// F7a (build_f7a.py LAMP_SPOTS, deck y / z -> UE -Y / Z, on the hood face's plane): the 1.5x tiles in one column
	// between the course ball and the radar, ENGINE LIMIT on top, THRUSTER LEFT, THRUSTER RIGHT under it; tiles +Z out of
	// the face, +X up it. The red line on the quadrant top's arc centre
	Add(EngineLimitLamp, ConsoleMesh, ConsoleSocketEngineLimit, FTransform(ConsolePanelRotation(ConsoleHoodTiltDeg), FVector(-3.4f, -29.0f, 97.0f)), One);
	Add(ThrusterLampL, ConsoleMesh, ConsoleSocketThrusterLampL, FTransform(ConsolePanelRotation(ConsoleHoodTiltDeg), FVector(-5.0f, -29.0f, 89.0f)), One);
	Add(ThrusterLampR, ConsoleMesh, ConsoleSocketThrusterLampR, FTransform(ConsolePanelRotation(ConsoleHoodTiltDeg), FVector(-6.6f, -29.0f, 81.0f)), One);
	Add(ThrottleRedLine, ThrottleQuadrant, QuadrantSocketRedLine, FTransform(ConsoleRedLinePivot), One);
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

	// Ship layout L3: the DOORS & AIR panel (all of it hidden until the panel is imported)
	bDoorAirPanelMesh = LoadMeshIfPresent(DoorAirPanelMeshAsset) != nullptr;
	ApplyMesh(DoorAirPanel, DoorAirPanelMeshAsset);
	DoorAirLensMeshes.Reset();
	for (const TCHAR* Lens : { TEXT("SM_Airlock_Lens_Red"), TEXT("SM_Airlock_Lens_Green"), TEXT("SM_Airlock_Lens_Orange"), TEXT("SM_Airlock_Lens_Orange") })
	{
		DoorAirLensMeshes.Add(TTMEva::LoadEvaArt(*FString::Printf(TEXT("%s_Off"), Lens)));
		DoorAirLensMeshes.Add(TTMEva::LoadEvaArt(*FString::Printf(TEXT("%s_On"), Lens)));
	}
	for (UStaticMeshComponent* Part : { DoorAirPanel.Get(), DoorLampRear.Get(), DoorLampInner.Get(), DoorLampHold.Get(), DoorLampLoose.Get() })
	{
		if (Part)
		{
			Part->SetVisibility(bDoorAirPanelMesh);
		}
	}
	ShownDoorAirLamps = -1;
	RefreshDoorAirPanel();

	// F7a: the fly-damage lamps; the airlock lens set stands in for any lamp mesh not imported yet
	{
		using namespace TTMFlightConsoleLocal;
		FlyDamageLampMeshes.SetNum(ConsoleFlyLampCount);
		auto LoadOr = [](const TSoftObjectPtr<UStaticMesh>& Asset, const TCHAR* StandIn) -> UStaticMesh*
		{
			UStaticMesh* Mesh = LoadMeshIfPresent(Asset);
			return Mesh ? Mesh : (StandIn ? TTMEva::LoadEvaArt(StandIn) : nullptr);
		};
		FlyDamageLampMeshes[ConsoleFlyLampLeft + 0] = LoadOr(ThrusterLampLeftOffMeshAsset, TEXT("SM_Airlock_Lens_Orange_Off"));
		FlyDamageLampMeshes[ConsoleFlyLampLeft + 1] = LoadOr(ThrusterLampLeftAmberMeshAsset, TEXT("SM_Airlock_Lens_Orange_On"));
		FlyDamageLampMeshes[ConsoleFlyLampLeft + 2] = LoadOr(ThrusterLampLeftRedMeshAsset, TEXT("SM_Airlock_Lens_Red_On"));
		FlyDamageLampMeshes[ConsoleFlyLampRight + 0] = LoadOr(ThrusterLampRightOffMeshAsset, TEXT("SM_Airlock_Lens_Orange_Off"));
		FlyDamageLampMeshes[ConsoleFlyLampRight + 1] = LoadOr(ThrusterLampRightAmberMeshAsset, TEXT("SM_Airlock_Lens_Orange_On"));
		FlyDamageLampMeshes[ConsoleFlyLampRight + 2] = LoadOr(ThrusterLampRightRedMeshAsset, TEXT("SM_Airlock_Lens_Red_On"));
		FlyDamageLampMeshes[ConsoleFlyLampLimitOff] = LoadOr(EngineLimitLampOffMeshAsset, TEXT("SM_Airlock_Lens_Orange_Off"));
		FlyDamageLampMeshes[ConsoleFlyLampLimitOn] = LoadOr(EngineLimitLampOnMeshAsset, TEXT("SM_Airlock_Lens_Orange_On"));
		UStaticMesh* RedLine = LoadMeshIfPresent(ThrottleRedLineMeshAsset);
		bRedLineMesh = RedLine != nullptr;
		FlyDamageLampMeshes[ConsoleFlyLampRedLine] = RedLine ? RedLine : TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Red_On"));
		// Unlit: the real mark's _Off; with the stand-in lens, nothing (hidden)
		FlyDamageLampMeshes[ConsoleFlyLampRedLineOff] = bRedLineMesh ? LoadMeshIfPresent(ThrottleRedLineOffMeshAsset) : nullptr;
		ThrusterLampL->SetStaticMesh(FlyDamageLampMeshes[ConsoleFlyLampLeft]);
		ThrusterLampR->SetStaticMesh(FlyDamageLampMeshes[ConsoleFlyLampRight]);
		EngineLimitLamp->SetStaticMesh(FlyDamageLampMeshes[ConsoleFlyLampLimitOff]);
		ThrottleRedLine->SetStaticMesh(FlyDamageLampMeshes[ConsoleFlyLampRedLineOff]);
		ThrottleRedLine->SetVisibility(FlyDamageLampMeshes[ConsoleFlyLampRedLineOff] != nullptr);
		ShownThrusterLevel[0] = ShownThrusterLevel[1] = -1;
		ShownEngineLimit = -1;
		ShownCapLever01 = -1.0f;
	}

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
	RedLineRest = ThrottleRedLine->GetRelativeRotation();
	RedLineRestLocation = ThrottleRedLine->GetRelativeLocation();

	// Editor and before the first nav frame: idle lever, empty speed, full fuel
	ThrottleLever->SetRelativeRotation((ThrottleLeverRest.Quaternion() * FRotator(ThrottleIdlePitchDeg, 0.0f, 0.0f).Quaternion()).Rotator());
	SpeedNeedle->SetRelativeRotation((SpeedNeedleRest.Quaternion() * FRotator(0.0f, NeedleEmptyYawDeg, 0.0f).Quaternion()).Rotator());
	FuelNeedle->SetRelativeRotation((FuelNeedleRest.Quaternion() * FRotator(0.0f, NeedleFullYawDeg, 0.0f).Quaternion()).Rotator());
	HullNeedle->SetRelativeRotation((HullNeedleRest.Quaternion() * FRotator(0.0f, NeedleFullYawDeg, 0.0f).Quaternion()).Rotator());
	// Lamps dark, the unlit red line at the top of the scale
	ApplyFlyDamageLamps(0, 0, false, 1.0f);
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
	RefreshDoorAirPanel();
	RefreshFlyDamageLamps();
}

void AFlightDeckConsole::RefreshFlyDamageLamps()
{
	// Read-only from the nav's replicated F7a block (every machine): the lamps follow the zone states in every mode
	const UWorld* World = GetWorld();
	const UShipNavComponent* Nav = World && World->IsGameWorld() ? UShipNavComponent::Get(this) : nullptr;
	if (!Nav)
	{
		return;
	}
	const FShipFlyDamageState& Fly = Nav->GetFlyDamageState();
	auto Level = [](EShipPodFlyState Pod) { return Pod == EShipPodFlyState::Broken ? 2 : (Pod == EShipPodFlyState::Dented ? 1 : 0); };
	// The red line where the lever gives the cap (the nav works it out from the mode's speed range and replicates it)
	ApplyFlyDamageLamps(Level(Fly.LeftPod), Level(Fly.RightPod), Fly.bCapOn, Fly.CapLeverFraction);
}

void AFlightDeckConsole::ApplyFlyDamageLamps(int32 LeftLevel, int32 RightLevel, bool bCapOn, float CapLever01)
{
	using namespace TTMFlightConsoleLocal;

	if (FlyDamageLampMeshes.Num() < ConsoleFlyLampCount)
	{
		return;
	}
	UStaticMeshComponent* const Thrusters[2] = { ThrusterLampL.Get(), ThrusterLampR.Get() };
	const int32 Levels[2] = { FMath::Clamp(LeftLevel, 0, 2), FMath::Clamp(RightLevel, 0, 2) };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Levels[Side] == ShownThrusterLevel[Side] || !Thrusters[Side])
		{
			continue;
		}
		ShownThrusterLevel[Side] = Levels[Side];
		const int32 Slot = (Side == 0 ? ConsoleFlyLampLeft : ConsoleFlyLampRight) + Levels[Side];
		if (UStaticMesh* Mesh = FlyDamageLampMeshes[Slot].Get())
		{
			Thrusters[Side]->SetStaticMesh(Mesh);
		}
	}
	const int32 Limit = bCapOn ? 1 : 0;
	if (Limit != ShownEngineLimit && EngineLimitLamp)
	{
		ShownEngineLimit = Limit;
		if (UStaticMesh* Mesh = FlyDamageLampMeshes[bCapOn ? ConsoleFlyLampLimitOn : ConsoleFlyLampLimitOff].Get())
		{
			EngineLimitLamp->SetStaticMesh(Mesh);
		}
	}
	if (!ThrottleRedLine)
	{
		return;
	}
	// Lit at the cap; without one the unlit mark (SM_FlightDeck_ThrottleRedLine_Off) at the top of the scale, where the
	// nav's CapLeverFraction sits then too (hidden if there is no unlit mesh)
	UStaticMesh* LineMesh = FlyDamageLampMeshes[bCapOn ? ConsoleFlyLampRedLine : ConsoleFlyLampRedLineOff].Get();
	if (ThrottleRedLine->GetStaticMesh() != LineMesh && LineMesh)
	{
		ThrottleRedLine->SetStaticMesh(LineMesh);
	}
	ThrottleRedLine->SetVisibility(LineMesh != nullptr);
	const float Lever01 = bCapOn ? FMath::Clamp(CapLever01, 0.0f, 1.0f) : 1.0f;
	if (LineMesh && !FMath::IsNearlyEqual(Lever01, ShownCapLever01, 0.001f))
	{
		ShownCapLever01 = Lever01;
		// Turned like the lever (AnimateFromNav); the stand-in lens rides out along the arc, the real mark has it built in
		const FQuat Turn = RedLineRest.Quaternion() * FRotator(FMath::Lerp(ThrottleIdlePitchDeg, ThrottleFullPitchDeg, Lever01), 0.0f, 0.0f).Quaternion();
		const FVector Location = bRedLineMesh ? RedLineRestLocation : RedLineRestLocation + Turn.RotateVector(FVector(0.0f, 0.0f, RedLineFallbackRadiusCm));
		ThrottleRedLine->SetRelativeLocationAndRotation(Location, Turn);
	}
}

void AFlightDeckConsole::RefreshDoorAirPanel()
{
	using namespace TTMFlightConsoleLocal;

	if (!bDoorAirPanelMesh || DoorAirLensMeshes.Num() < ConsoleDoorAirRows * 2)
	{
		return;
	}
	// Read-only from the airlock's replicated state (dark without an airlock, e.g. in the editor)
	int32 Lit = 0;
	const AEvaAirlock* Airlock = GetWorld() && GetWorld()->IsGameWorld() ? AEvaAirlock::Get(this) : nullptr;
	if (Airlock)
	{
		const AHoldDoor* RearDoor = Airlock->GetOuterDoor();
		if (RearDoor && !RearDoor->IsFullyClosed()) { Lit |= 1 << 0; }
		if (Airlock->IsInnerSealed()) { Lit |= 1 << 1; }
		if (RearDoor && Airlock->GetNetState().Cycle != EEvaAirlockCycle::Pressurised) { Lit |= 1 << 2; }
		if (Airlock->GetLooseCargoCount() > 0) { Lit |= 1 << 3; }
	}
	// Stage 11 (Docs/Art/Brief_Stage11_Blowout.md 2c): through the blowout's warning the REAR DOOR row blinks 1 Hz, its
	// off phase on the Ink lens (SM_Airlock_Lens_Red_OffInk, the plain Off until it is imported)
	bool bSealOn = false;
	const bool bSealBlink = Airlock && UInFlightEventComponent::GetSealWarningBlink(this, bSealOn);
	if (bSealBlink)
	{
		Lit = (Lit & ~1) | (bSealOn ? 1 : 0) | (1 << 4);
	}
	if (Lit == ShownDoorAirLamps)
	{
		return;
	}
	ShownDoorAirLamps = Lit;
	UStaticMeshComponent* const Lamps[ConsoleDoorAirRows] = { DoorLampRear.Get(), DoorLampInner.Get(), DoorLampHold.Get(), DoorLampLoose.Get() };
	for (int32 Row = 0; Row < ConsoleDoorAirRows; ++Row)
	{
		const bool bOn = (Lit & (1 << Row)) != 0;
		UStaticMesh* Wanted = DoorAirLensMeshes[Row * 2 + (bOn ? 1 : 0)].Get();
		if (Row == 0 && bSealBlink && !bOn)
		{
			if (UStaticMesh* OffInk = TTMEva::LoadEvaArt(TEXT("SM_Airlock_Lens_Red_OffInk")))
			{
				Wanted = OffInk;
			}
		}
		if (!Wanted)
		{
			Wanted = DoorAirLensMeshes[Row * 2].Get();
		}
		if (Lamps[Row] && Wanted && Lamps[Row]->GetStaticMesh() != Wanted)
		{
			Lamps[Row]->SetStaticMesh(Wanted);
		}
	}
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
