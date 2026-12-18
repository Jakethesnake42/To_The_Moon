// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlightDeckConsole.generated.h"

class AAutopilotButton;
class APilotSeat;
class ARadarRangeKnob;
class URadarScopeComponent;
class UBoxComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  The flight deck console and its moving instruments (Docs/ShipFlightDamage_Plan.md section 1, stage F1;
 *  Docs/Art/FlightDeck_Brief.md sections 2-8; sockets in Art/FirstPlayable/README.md "Flight deck").
 *  Place one actor where the console stands (pivot = floor centre of the console, X toward the nose). Every instrument
 *  is a component on the console mesh's socket: yoke column + wheel, throttle quadrant + lever, course ball (housing,
 *  ball, gopher marker, OFF COURSE lamp), speed and fuel dials, the two "ON ORDER" blank plates. Without the mesh (not
 *  imported yet) the parts sit at the brief's numbers. The pilot seat and the AUTO button are their own actors (they are
 *  Use targets): set LinkedPilotSeat / LinkedAutoButton and press "Snap Linked Actors" to put them on their sockets.
 *
 *  Collision: only the static parts collide (the console's UCX, the throttle quadrant's, and YokeBlocker, a fixed box
 *  where the yoke column stands). Every moving part (yoke column and wheel, lever, course ball, needles) is NoCollision,
 *  so the per-frame animation never pushes crates or players.
 *
 *  Not replicated, purely cosmetic: every machine animates the parts each frame from UShipNavComponent's smoothed getters
 *  (the yoke and lever from GetYoke / GetThrottleLever, the ball from the attitude and lane offset, the needles from
 *  speed and fuel). On the seated pilot's own machine, while AUTO is off, the yoke and lever show the local input at once.
 *
 *  Signs are in Unreal terms (the brief's numbers are Blender's; its Y axis is flipped on import): the values below are
 *  the defaults to check once in PIE (see each property).
 */
UCLASS()
class TOTHEMOON_API AFlightDeckConsole : public AActor
{
	GENERATED_BODY()

public:

	AFlightDeckConsole();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Editor: moves LinkedPilotSeat to the PilotSeat socket, LinkedAutoButton to the Auto socket and LinkedRangeKnob to the
	 *  RadarKnob socket (F4c). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Flight Deck")
	void SnapLinkedActors();

	/** World transform of a console socket (or the brief's spot for it when the mesh has none). Any side. */
	UFUNCTION(BlueprintPure, Category = "Flight Deck")
	FTransform GetDeckSocketTransform(FName Socket) const;

	/** World transform of a yoke grip (wheel sockets Grip_L / Grip_R), for hand IK later. Any side. */
	UFUNCTION(BlueprintPure, Category = "Flight Deck")
	FTransform GetYokeGripTransform(bool bLeft) const;

protected:

	virtual void BeginPlay() override;

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck")
	TObjectPtr<UStaticMeshComponent> ConsoleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Yoke")
	TObjectPtr<UStaticMeshComponent> YokeColumn;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Yoke")
	TObjectPtr<UStaticMeshComponent> YokeWheel;

	/** Static stand-in for the yoke column's collision (the column's own UCX box, 20 x 20 x 82 cm, at its rest pose). The
	 *  animated column and wheel are NoCollision, so they never shove props; this box never moves. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Yoke")
	TObjectPtr<UBoxComponent> YokeBlocker;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Throttle")
	TObjectPtr<UStaticMeshComponent> ThrottleQuadrant;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Throttle")
	TObjectPtr<UStaticMeshComponent> ThrottleLever;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Course Ball")
	TObjectPtr<UStaticMeshComponent> CourseBallHousing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Course Ball")
	TObjectPtr<UStaticMeshComponent> CourseBall;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Course Ball")
	TObjectPtr<UStaticMeshComponent> CourseBallMarker;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Course Ball")
	TObjectPtr<UStaticMeshComponent> OffCourseLamp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Dials")
	TObjectPtr<UStaticMeshComponent> SpeedDialFace;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Dials")
	TObjectPtr<UStaticMeshComponent> SpeedNeedle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Dials")
	TObjectPtr<UStaticMeshComponent> FuelDialFace;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Dials")
	TObjectPtr<UStaticMeshComponent> FuelNeedle;

	/** The hull dial's face in the Slot_HullDial slot (F3: SM_FlightDeck_DialFace_Hull; the blank "INSTRUMENT ON ORDER"
	 *  plate while that mesh is missing). The F4 radar slot keeps its plate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Dials")
	TObjectPtr<UStaticMeshComponent> HullSlotPlate;

	/** F3: hull integrity (UShipDamageComponent), 1 = intact at 4:30, 0 = TOW at 7:30. Hidden on the blank plate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Dials")
	TObjectPtr<UStaticMeshComponent> HullNeedle;

	/** Slot_Radar: the radar scope (F4c: SM_FlightDeck_RadarScope, screen slot 1 = M_RadarScope driven by RadarScope); the
	 *  blank plate while the scope mesh is missing. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Dials")
	TObjectPtr<UStaticMeshComponent> RadarSlotPlate;

	/** F4c: the scope's picture, the threat bar lamps, the klaxon and Gibby's field PA line (local, every machine). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<URadarScopeComponent> RadarScope;

	/** F4c: the threat bar housing on the console's ThreatBar socket (Docs/Art/AsteroidField_Brief.md section 5) and its
	 *  six lenses on the housing's sockets. All NoCollision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<UStaticMeshComponent> ThreatBarHousing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<UStaticMeshComponent> RockLamp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<UStaticMeshComponent> CollisionLamp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<UStaticMeshComponent> ArrowLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<UStaticMeshComponent> ArrowRight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<UStaticMeshComponent> ArrowHigh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Radar")
	TObjectPtr<UStaticMeshComponent> ArrowLow;

	/** Ship layout L3 (Should): the DOORS & AIR panel on the console's DoorAirPanel socket, on the copilot's side, and its
	 *  four lenses: REAR DOOR (red: the rear door is not shut), INNER DOOR (green: the inner door is sealed), HOLD (orange:
	 *  the hold is cycling or vented), LOOSE CARGO (orange: something loose in the hold). Read-only, every machine, from
	 *  the airlock's replicated state. Shown only once SM_FlightDeck_DoorAirPanel is imported. All NoCollision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Doors and Air")
	TObjectPtr<UStaticMeshComponent> DoorAirPanel;

	/** F7a: the THRUSTER LEFT / RIGHT tiles on the hood face between the course ball and the radar (amber steady Dented,
	 *  red steady Broken), at console sockets Lamp_ThrusterL / _R, else build_f7a.py's spots. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Fly Damage")
	TObjectPtr<UStaticMeshComponent> ThrusterLampL;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Fly Damage")
	TObjectPtr<UStaticMeshComponent> ThrusterLampR;

	/** F7a: the ENGINE LIMIT tile above the thruster tiles (console socket Lamp_EngineLimit, else build_f7a.py's spot),
	 *  lit Shuttle Orange while the cap is on. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Fly Damage")
	TObjectPtr<UStaticMeshComponent> EngineLimitLamp;

	/** F7a: the lit red line across the throttle quadrant's top at the cap: on the quadrant's arc centre (quadrant frame
	 *  (0, 0, -21)), turned like the lever to the cap's lever position. Hidden while there is no cap. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Fly Damage")
	TObjectPtr<UStaticMeshComponent> ThrottleRedLine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Doors and Air")
	TObjectPtr<UStaticMeshComponent> DoorLampRear;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Doors and Air")
	TObjectPtr<UStaticMeshComponent> DoorLampInner;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Doors and Air")
	TObjectPtr<UStaticMeshComponent> DoorLampHold;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight Deck|Doors and Air")
	TObjectPtr<UStaticMeshComponent> DoorLampLoose;

	// ---- Linked actors (editor placement helper) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight Deck|Linked")
	TObjectPtr<APilotSeat> LinkedPilotSeat;

	/** Ship layout L3: the copilot seat (an ACopilotSeat), snapped to the widened console's CopilotSeat socket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight Deck|Linked")
	TObjectPtr<APilotSeat> LinkedCopilotSeat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight Deck|Linked")
	TObjectPtr<AAutopilotButton> LinkedAutoButton;

	/** F4c: the radar RANGE knob (snapped to the RadarKnob socket). Without it the scope finds the first one in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight Deck|Linked")
	TObjectPtr<ARadarRangeKnob> LinkedRangeKnob;

	/** F4c, optional: the klaxon horn prop (SM_FlightDeck_Klaxon, placed by hand); the klaxon sounds from it, else from the
	 *  threat bar. Not snapped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight Deck|Linked")
	TObjectPtr<AActor> LinkedKlaxonHorn;

	// ---- Art (soft defaults under /Game/Art/FirstPlayable/Meshes, skipped until imported) ----

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ConsoleMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> YokeColumnMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> YokeWheelMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrottleQuadrantMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrottleLeverMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> CourseBallHousingMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> CourseBallMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> CourseBallMarkerMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> OffCourseLampOffMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> OffCourseLampOnMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> SpeedDialFaceMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> FuelDialFaceMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> NeedleMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> BlankPlateMeshAsset;

	/** F3: the hull dial face on Slot_HullDial (replaces the blank plate there once imported). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> HullDialFaceMeshAsset;

	/** F4c: the radar scope on Slot_Radar (replaces the blank plate there once imported, at scale 1). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> RadarScopeMeshAsset;

	/** F4c: the threat bar housing and the lens pairs (Docs/Art/AsteroidField_Brief.md section 5). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThreatBarMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> RockLampOffMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> RockLampOnMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> CollisionLampOffMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> CollisionLampOnMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThreatArrowOffMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThreatArrowOnMeshAsset;

	/** Ship layout L3: the DOORS & AIR panel (its lenses are the airlock set, SM_Airlock_Lens_Red / _Green / _Orange). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> DoorAirPanelMeshAsset;

	/** F7a lamp tiles (each skipped for the airlock lens set until imported: orange off / orange lit / red lit). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrusterLampLeftOffMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrusterLampLeftAmberMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrusterLampLeftRedMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrusterLampRightOffMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrusterLampRightAmberMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrusterLampRightRedMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> EngineLimitLampOffMeshAsset;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> EngineLimitLampOnMeshAsset;

	/** F7a: the red line (pivot = the quadrant top's arc centre, drawn at lever 0.5 on top). Until it is imported: the red
	 *  airlock lens at RedLineFallbackRadiusCm out along the arc. */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrottleRedLineMeshAsset;

	/** F7a: the red line unlit, shown at the top of the scale while there is no cap (same pivot as the lit one). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	TSoftObjectPtr<UStaticMesh> ThrottleRedLineOffMeshAsset;

	/** F7a: without SM_FlightDeck_ThrottleRedLine, the stand-in lens sits this far from the arc centre (the top's radius). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Fly Damage", meta = (ClampMin = "0", Units = "Centimeters"))
	float RedLineFallbackRadiusCm = 30.5f;

	/** The radar slot is a little bigger: the blank plate is scaled this much there (README: 1.1, 1.1, 1.0). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Art")
	FVector RadarPlateScale = FVector(1.1, 1.1, 1.0);

	// ---- Animation (Unreal rotation signs; check once in PIE) ----

	/** Column pitch (UE FRotator pitch about local Y) at full pull back and full push. UE pitch + tilts the top toward -X,
	 *  the pilot: pulled back = +12. Pushed = -6 (README: +10 in Blender clears the knee panel by only 0.6 cm). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Yoke")
	float YokePulledPitchDeg = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Yoke")
	float YokePushedPitchDeg = -6.0f;

	/** Wheel roll (UE roll about local X) at full right bank. UE roll + = right horn down = clockwise as the pilot sees it. */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Yoke")
	float WheelRollAtFullRightDeg = 40.0f;

	/** Lever pitch (UE pitch about local Y, panel frame) at idle and full. UE pitch + leans the lever toward -X (the pilot):
	 *  idle = +30 (Blender's -30), full = -30. */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Throttle")
	float ThrottleIdlePitchDeg = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Throttle")
	float ThrottleFullPitchDeg = -30.0f;

	/** Needle yaw (UE yaw about the face's +Z) at empty and full. UE yaw + turns +X (12 o'clock) toward +Y (the pilot's
	 *  right on the face), so 7:30 empty = -135 and 4:30 full = +135 (the brief's 135 - 270 x value is Blender's sign). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Dials")
	float NeedleEmptyYawDeg = -135.0f;

	UPROPERTY(EditAnywhere, Category = "Flight Deck|Dials")
	float NeedleFullYawDeg = 135.0f;

	/** Needles ease toward their value with this time constant (s): a mechanical feel. 0 = no easing. */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Dials", meta = (ClampMin = "0"))
	float NeedleResponseSeconds = 0.2f;

	/** Speed dial full scale (m/s). 0 = the nav's MaxSpeedMs (200). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Dials", meta = (ClampMin = "0"))
	float SpeedDialFullScaleMs = 0.0f;

	/** Course ball: the orange line leads the gopher back to the lane centre. At the lane wall (offset 1) the line sits
	 *  this far (deg of heading) toward the centre. 0 = the line shows the route heading only. */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Course Ball", meta = (ClampMin = "0", ClampMax = "60"))
	float CourseBallLaneLeadDeg = 30.0f;

	/** Course ball sign check: multiply the ball's pitch, yaw and roll by these (+1 or -1) if a PIE check shows an axis
	 *  turning the wrong way. */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Course Ball")
	FVector CourseBallAxisSigns = FVector(1.0, 1.0, 1.0);

	/** OFF COURSE lamp: lit (flashing) in flight in the lane wall, or past this share of the lane half size. */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Course Ball", meta = (ClampMin = "0.1", ClampMax = "1.5"))
	float OffCourseLaneFraction = 0.9f;

	/** Flashes per second (0 = steady). */
	UPROPERTY(EditAnywhere, Category = "Flight Deck|Course Ball", meta = (ClampMin = "0"))
	float OffCourseFlashHz = 2.0f;

private:

	struct FDeckPart
	{
		UStaticMeshComponent* Component = nullptr;
		USceneComponent* Parent = nullptr;
		FName Socket;
		FTransform Fallback;
		FVector Scale = FVector::OneVector;
	};

	/** Any side: loads the meshes and puts each part on its socket (or the fallback spot). Records the rest poses. */
	void PlaceParts();
	void GatherParts(TArray<FDeckPart>& OutParts) const;

	/** The brief's spot for a console socket, in the console's frame (UE axes). */
	static bool GetFallbackSocketTransform(FName Socket, FTransform& OutLocal);

	void AnimateFromNav(float DeltaSeconds);
	void SetLamp(bool bLit);

	/** F4c: hands the scope screen, threat bar lenses, lens meshes, knob and horn to RadarScope. */
	void HandPartsToRadar();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedLampOff;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedLampOn;

	/** Ship layout L3: the DOORS & AIR lenses from the airlock (every machine, cosmetic). */
	void RefreshDoorAirPanel();

	/** F7a: the THRUSTER lamps (0 off, 1 amber, 2 red each), ENGINE LIMIT and the red line at CapLever01 (the lever position
	 *  of the cap, 0 idle .. 1 full) from the replicated fly-damage state. Every machine, cosmetic. */
	void RefreshFlyDamageLamps();
	void ApplyFlyDamageLamps(int32 LeftLevel, int32 RightLevel, bool bCapOn, float CapLever01);

	/** F7a lamp meshes: left Off / Amber / Red, right Off / Amber / Red, ENGINE LIMIT Off / On, the red line. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> FlyDamageLampMeshes;

	int32 ShownThrusterLevel[2] = { -1, -1 };
	int32 ShownEngineLimit = -1;
	float ShownCapLever01 = -1.0f;
	FRotator RedLineRest = FRotator::ZeroRotator;
	FVector RedLineRestLocation = FVector::ZeroVector;
	bool bRedLineMesh = false;

	/** Lens meshes, Off / On per row (REAR red, INNER green, HOLD orange, LOOSE orange). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> DoorAirLensMeshes;

	/** SM_FlightDeck_DoorAirPanel is imported (the panel and its lenses show). */
	bool bDoorAirPanelMesh = false;

	/** Lit rows as bits (-1 = not shown yet). */
	int32 ShownDoorAirLamps = -1;

	FRotator YokeColumnRest = FRotator::ZeroRotator;
	FRotator YokeWheelRest = FRotator::ZeroRotator;
	FRotator ThrottleLeverRest = FRotator::ZeroRotator;
	FRotator SpeedNeedleRest = FRotator::ZeroRotator;
	FRotator FuelNeedleRest = FRotator::ZeroRotator;
	FRotator HullNeedleRest = FRotator::ZeroRotator;
	FRotator CourseBallRest = FRotator::ZeroRotator;
	float ShownSpeedValue = 0.0f;
	float ShownFuelValue = 1.0f;
	float ShownHullValue = 1.0f;
	bool bLampLit = false;
	bool bLampMeshSet = false;

	/** F4c: SM_FlightDeck_RadarScope is imported (Slot_Radar shows the scope, scale 1, instead of the blank plate). */
	bool bRadarScopeMesh = false;
};
