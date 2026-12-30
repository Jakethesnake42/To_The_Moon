// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "RadarScopeComponent.generated.h"

class ARadarRangeKnob;
class UAudioComponent;
class UCanvas;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

/** The antenna as the radar sees it (from UShipDamageComponent's Antenna zone, replicated). */
UENUM()
enum class ERadarAntennaCondition : uint8
{
	Working,
	Dented,
	Broken
};

/** The deck parts the scope drives (AFlightDeckConsole hands them over after placing them). Any can be null. */
struct FRadarDeckParts
{
	/** The scope mesh (slot ScreenMaterialIndex gets the M_RadarScope MID); null or the blank plate = no picture. */
	UStaticMeshComponent* Screen = nullptr;
	bool bScreenIsScope = false;

	/** Where the klaxon and the caution chime play from (the klaxon horn actor's root, else the threat bar). */
	USceneComponent* KlaxonAttach = nullptr;
	USceneComponent* ThreatBar = nullptr;

	UStaticMeshComponent* RockLamp = nullptr;
	UStaticMeshComponent* CollisionLamp = nullptr;
	UStaticMeshComponent* ArrowLeft = nullptr;
	UStaticMeshComponent* ArrowRight = nullptr;
	UStaticMeshComponent* ArrowHigh = nullptr;
	UStaticMeshComponent* ArrowLow = nullptr;

	/** Sibling lens meshes (_Off / _On); a missing pair leaves that lens as it is. */
	UStaticMesh* RockOff = nullptr;
	UStaticMesh* RockOn = nullptr;
	UStaticMesh* CollisionOff = nullptr;
	UStaticMesh* CollisionOn = nullptr;
	UStaticMesh* ArrowOff = nullptr;
	UStaticMesh* ArrowOn = nullptr;

	ARadarRangeKnob* RangeKnob = nullptr;
};

/** The threat bar's lamps as last shown (local): ROCK, COLLISION (lit this frame, blinking), the four arrows. */
struct FRadarThreatLamps
{
	bool bRock = false;
	bool bCollision = false;
	bool bCollisionLit = false;
	bool bLeft = false;
	bool bRight = false;
	bool bHigh = false;
	bool bLow = false;
};

/**
 *  The flight deck's radar scope and threat bar (Docs/ShipFlightDamage_Plan.md F4.6, stage F4c; the picture contract in
 *  Docs/Art/AsteroidField_Brief.md 4.3-4.5 and 5). A component on AFlightDeckConsole.
 *
 *  Purely local, on every machine (nothing replicates through it): it reads UAsteroidFieldComponent's radar API (the nav
 *  render state's rocks), the Antenna zone of UShipDamageComponent and the RANGE knob's replicated setting.
 *   - Scope: a 256 x 256 render target redrawn at 30 Hz. R = phosphor (blips by size, height ticks, junk rings, dashed lane
 *     walls), G = hot marks (threat brackets: blink 2 Hz inside 8 s, steady and the blip hot inside 3 s). A blip is
 *     painted where the rock is when the 1.5 s sweep passes it and fades to 0.15 by the next pass. Ship mark at (128, 177),
 *     5.08 m per pixel on FAR, a third of that on NEAR. M_RadarScope gets ScopeRT, SweepAngle (turns), SweepCentre, Static,
 *     Power, Brightness on a MID.
 *   - Antenna: Dented halves the range, skips 20 % of blips per sweep, light static; warnings still work. Broken: ghost
 *     blips, full static, no brackets, threat bar dark, klaxon silent.
 *   - Threat bar: ROCK (steady, any threat inside 8 s), COLLISION (inside 3 s, 0.7 / 0.3 s blink in step with the 1 s
 *     klaxon loop), LEFT / RIGHT / HIGH / LOW from where the nearest threat comes from (ship frame).
 *   - Sounds: klaxon loop while COLLISION, caution chime when ROCK lights (not within 4 s), sweep ping once a turn (a
 *     higher pip when the sweep paints a threat), static loop (volume = Static); ping and static only in Flight.
 *   - PA: Gibby's "scenic asteroid area" line when a field wakes (UShipPASubsystem).
 *  Missing meshes, material or sounds are tolerated: that part is skipped.
 */
UCLASS(ClassGroup = (Flight), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API URadarScopeComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	URadarScopeComponent();

	/** The render target's size and the ship mark's pixel (the brief's contract with M_RadarScope's graticule). */
	static constexpr int32 ScopeSizePx = 256;

	/** Local: the parts to drive (the console calls it after placing them; again after a re-place). */
	void SetDeckParts(const FRadarDeckParts& Parts);

	/** Local: NavScopeTest: an arrow at the top centre and a dot at the upper left of the picture (axis check). */
	void SetTestPattern(bool bOn) { bTestPattern = bOn; }
	bool IsTestPattern() const { return bTestPattern; }

	/** Local: the threat bar's lamps as this scope last set them (Pillbox P1: the dome's repeater mirrors them, so it
	 *  reads the same radar API with the same rules and goes dark with a broken antenna, adding no replication). */
	const FRadarThreatLamps& GetThreatLamps() const { return ThreatLamps; }

	/** Local: every scope in World (NavScopeTest). */
	static void ForEachScope(const UObject* WorldContextObject, TFunctionRef<void(URadarScopeComponent&)> Fn);

	/** Local: one status line for NavFieldStatus-style debugging. */
	FString GetStatusLine() const;

	/** Any side: how far ahead the scope sees on that range setting now (m), the antenna included (the knob's prompt). */
	float GetAheadRangeM(bool bNear) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Material (M_RadarScope, Docs/Art/AsteroidField_Brief.md 4.3) ----

	/** Used when the scope mesh's slot has no M_RadarScope yet. Default /Game/Art/FirstPlayable/Materials/M_RadarScope. */
	UPROPERTY(EditAnywhere, Category = "Radar|Material")
	TSoftObjectPtr<UMaterialInterface> ScopeMaterialAsset;

	UPROPERTY(EditAnywhere, Category = "Radar|Material", meta = (ClampMin = "0"))
	int32 ScreenMaterialIndex = 1;

	/** Set on the MID's Brightness every frame (the brief: tuned once in PIE, 0.6-2.0). */
	UPROPERTY(EditAnywhere, Category = "Radar|Material", meta = (ClampMin = "0"))
	float Brightness = 1.0f;

	/** Static parameter per antenna condition (brief 4.5: 0, 0.25, 1). */
	UPROPERTY(EditAnywhere, Category = "Radar|Material", meta = (ClampMin = "0", ClampMax = "1"))
	float StaticDented = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Radar|Material", meta = (ClampMin = "0", ClampMax = "1"))
	float StaticBroken = 1.0f;

	// ---- Picture (RT pixels; PLACEHOLDERS from the brief) ----

	/** Redraws a second. */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture", meta = (ClampMin = "5", ClampMax = "60"))
	float UpdateHz = 30.0f;

	/** One turn of the sweep (s). */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture", meta = (ClampMin = "0.25", Units = "Seconds"))
	float SweepSeconds = 1.5f;

	/** A blip fades from 1 to this over one turn. */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture", meta = (ClampMin = "0", ClampMax = "1"))
	float FadeFloor = 0.15f;

	/** The ship mark (RT pixel) and the FAR scale. */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture")
	FVector2D ShipPixel = FVector2D(128.0, 177.0);

	UPROPERTY(EditAnywhere, Category = "Radar|Picture", meta = (ClampMin = "0.1"))
	float MetresPerPixelFar = 5.08f;

	/** NEAR shows this share of FAR's range. */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture", meta = (ClampMin = "0.05", ClampMax = "1"))
	float NearRangeFactor = 1.0f / 3.0f;

	/** Blip diameters (px): small, medium, large; junk ring diameter and stroke. */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture")
	FVector BlipDiameterPx = FVector(6.0, 9.0, 14.0);

	UPROPERTY(EditAnywhere, Category = "Radar|Picture")
	float JunkRingDiameterPx = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Radar|Picture")
	float JunkRingStrokePx = 3.0f;

	/** A tick above / below a blip for rocks more than this far above or below the ship (m). */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture", meta = (ClampMin = "0"))
	float HeightTickMetres = 15.0f;

	/** Threat bracket box = the blip's diameter + this (RT px): small 18, medium 21, large 26 (AsteroidField_Brief
	 *  Review 1, item 7), so the steady white bracket never merges with the blip. */
	UPROPERTY(EditAnywhere, Category = "Radar|Picture", meta = (ClampMin = "0"))
	float BracketMarginPx = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Radar|Picture")
	float LaneIntensity = 0.5f;

	/** Dented antenna: range share and blips skipped per sweep. */
	UPROPERTY(EditAnywhere, Category = "Radar|Antenna", meta = (ClampMin = "0.05", ClampMax = "1"))
	float DentedRangeFactor = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Radar|Antenna", meta = (ClampMin = "0", ClampMax = "1"))
	float DentedSkipChance = 0.2f;

	/** Broken antenna: ghost blips per sweep (min..max) and their brightness. */
	UPROPERTY(EditAnywhere, Category = "Radar|Antenna")
	FIntPoint BrokenGhostsPerTurn = FIntPoint(6, 10);

	UPROPERTY(EditAnywhere, Category = "Radar|Antenna", meta = (ClampMin = "0", ClampMax = "1"))
	float GhostIntensity = 0.6f;

	// ---- Warnings ----

	/** ROCK lamp and blinking brackets for a threat this soon (s); COLLISION, klaxon and steady brackets inside the second. */
	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0", Units = "Seconds"))
	float RockWarnSeconds = 8.0f;

	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0", Units = "Seconds"))
	float CollisionWarnSeconds = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0.1"))
	float BracketBlinkHz = 2.0f;

	/** COLLISION blink: the klaxon loop length, the lamp's on time and where in the loop it starts (the "OOO"). */
	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0.1", Units = "Seconds"))
	float KlaxonLoopSeconds = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0", Units = "Seconds"))
	float CollisionLampOnSeconds = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0", Units = "Seconds"))
	float CollisionLampOnOffsetSeconds = 0.25f;

	/** A direction lamp HIGH / LOW lights when the threat is more than this far off level in the ship's cross-section. */
	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float HighLowAngleDeg = 30.0f;

	/** The caution chime is not repeated within this long. */
	UPROPERTY(EditAnywhere, Category = "Radar|Warnings", meta = (ClampMin = "0", Units = "Seconds"))
	float CautionRepeatSeconds = 4.0f;

	// ---- Sounds (/Game/Audio/SFX, the brief's names; missing ones stay silent) ----

	/** SFX_RockKlaxon: 1.0 s loop (tick Looping on the wave), played while COLLISION is on. */
	UPROPERTY(EditAnywhere, Category = "Radar|Sound")
	TSoftObjectPtr<USoundBase> KlaxonSound;

	/** SFX_RockCaution: "bing-bong" when ROCK lights. */
	UPROPERTY(EditAnywhere, Category = "Radar|Sound")
	TSoftObjectPtr<USoundBase> CautionSound;

	/** SFX_ScopePing: once a turn as the sweep passes ahead. */
	UPROPERTY(EditAnywhere, Category = "Radar|Sound")
	TSoftObjectPtr<USoundBase> PingSound;

	/** The ping's pitch when the sweep paints a threat (1,600 / 1,100 Hz). */
	UPROPERTY(EditAnywhere, Category = "Radar|Sound", meta = (ClampMin = "0.2", ClampMax = "4"))
	float ThreatPingPitch = 1.45f;

	/** SFX_ScopeStatic: 2 s loop (tick Looping), volume = Static. */
	UPROPERTY(EditAnywhere, Category = "Radar|Sound")
	TSoftObjectPtr<USoundBase> StaticSound;

	/** SFX_PAChime before Gibby's line. */
	UPROPERTY(EditAnywhere, Category = "Radar|PA")
	TSoftObjectPtr<USoundBase> PAChimeSound;

	UPROPERTY(EditAnywhere, Category = "Radar|PA")
	FText FieldPASpeaker;

	UPROPERTY(EditAnywhere, Category = "Radar|PA", meta = (MultiLine = "true"))
	FText FieldPALine;

	UPROPERTY(EditAnywhere, Category = "Radar|PA", meta = (ClampMin = "1", Units = "Seconds"))
	float FieldPASeconds = 8.0f;

	/** Switch-on S1 (Docs/SwitchOn_Plan.md 4.1): the company's maiden run has no field
	 *  (UAsteroidFieldComponent::IsMaidenRunClearSkies), and Gibby says so this long into Cruise, where the field call
	 *  would come. Every machine, from replicated state; a machine that joins later than 5 s after hears nothing. */
	UPROPERTY(EditAnywhere, Category = "Radar|PA", meta = (MultiLine = "true"))
	FText MaidenPALine;

	UPROPERTY(EditAnywhere, Category = "Radar|PA", meta = (ClampMin = "0", Units = "Seconds"))
	float MaidenPADelaySeconds = 12.0f;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** One mark on the scope (painted when the sweep passed it). RockIndex INDEX_NONE = a ghost. */
	struct FScopeMark
	{
		int32 RockIndex = INDEX_NONE;
		FVector2D Pixel = FVector2D::ZeroVector;
		double PaintTime = 0.0;
		float DiameterPx = 6.0f;
		float Peak = 1.0f;
		int8 HeightTick = 0;
		bool bRing = false;
	};

	bool IsDrawingMachine() const;

	/** The sound, if imported. Missing sounds are looked up again at most every 10 s (never every frame). */
	USoundBase* GetScopeSound(const TSoftObjectPtr<USoundBase>& Sound);
	void PreloadScopeSounds();

	void EnsureScreen();
	void EnsureAudio();
	void TryBindField();

	/** Local, every tick: the maiden-run line once per Cruise phase (MaidenPADelaySeconds in). */
	void UpdateMaidenPA();

	ERadarAntennaCondition ReadAntenna() const;
	bool IsNearRange();
	double GetSweepClock() const;

	/** Lamps, klaxon and caution (every frame). */
	void UpdateThreatBar(ERadarAntennaCondition Antenna, double Now);
	void SetLens(UStaticMeshComponent* Lens, UStaticMesh* Off, UStaticMesh* On, bool bLit);

	/** Paints what the sweep passed since the last paint; drops marks older than a turn. */
	void PaintSweep(ERadarAntennaCondition Antenna, double SweepPos, double Now, bool bNear, bool& bOutPaintedThreat);
	void DrawPicture(ERadarAntennaCondition Antenna, double Now, bool bNear);

	UFUNCTION()
	void HandleFieldStateChanged(EAsteroidFieldState NewState);

	FRadarDeckParts Deck;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenMID;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> KlaxonAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StaticAudio;

	/** Keeps the loaded sounds alive (the slots are soft pointers). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> PreloadedSounds;
	double NextSoundPreloadTime = 0.0;

	/** Parts handed over (raw pointers in Deck are this actor's own components; kept alive by the actor). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> DeckRefs;

	TWeakObjectPtr<ARadarRangeKnob> RangeKnob;
	double NextKnobSearchTime = 0.0;

	TArray<FScopeMark> Marks;
	/** Live threat time per rock this paint (for brackets), refreshed at the paint rate. */
	TMap<int32, float> ThreatSeconds;

	double LastSweepPos = -1.0;
	/** The sweep turn that last pinged (one ping a turn at any frame rate). */
	int64 LastPingTurn = TNumericLimits<int64>::Min();
	/** The nearest threat, asked of the field at 15 Hz (the lamps blink every frame from it). */
	FAsteroidRadarContact CachedThreat;
	bool bCachedThreat = false;
	double NextThreatQueryTime = 0.0;
	double PaintAccumulator = 0.0;
	double LastPaintRealTime = 0.0;
	float GhostBudget = 0.0f;
	float GhostsThisTurn = 8.0f;
	int64 GhostTurn = -1;
	FRandomStream GhostStream;
	bool bLastNear = false;
	bool bPictureEmpty = false;
	bool bTestPattern = false;
	bool bFieldBound = false;
	/** The Cruise phase (its serial) the maiden-run line was settled for. */
	int32 MaidenPAPhaseSerial = -1;

	// Threat bar state (local)
	FRadarThreatLamps ThreatLamps;
	bool bRockOn = false;
	bool bCollisionOn = false;
	double CollisionStartTime = 0.0;
	double LastCautionTime = -100.0;
	FString LastThreatText;
};
