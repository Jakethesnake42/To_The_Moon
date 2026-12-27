// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Vitals/CrewVitalsTypes.h"
#include "VitalsFx.generated.h"

class ACharacter;
class APlayerController;
class UAudioComponent;
class UCanvas;
class UFont;
class UNiagaraComponent;
class UObject;
class USoundAttenuation;
class USoundBase;
class USoundMix;
class UStaticMeshComponent;
class UTexture2D;

/**
 *  Stage 17 V5 (Docs/Art/Brief_Stage17V5_Vitals.md sections 1-3, 6 and 7): what the vitals look and sound like. All of it
 *  is local and cosmetic, from state that already replicates (the owner-only vitals values, and everyone's EVitalState,
 *  wake phase and clock-stopped flag); nothing here changes game state or replicates.
 *  - Owner screen: the three edges (frost = Warmth, tunnel = Air, red pulse = Health and hits), capped at half in the pilot
 *    seat; the CRT switch-off, the PLEASE STAND BY card and its clock (GoGreen while a rescue stops it), the switch-on and
 *    its over-bright frame; the woozy vignette and the +-2 deg camera roll.
 *  - Cards: the condolence card (dead owner), the INTEROFFICE MEMO (CREW LOST), the heckle diamond. Shared draw helpers.
 *  - Textures are looked up by name in /Game/UI/HUD (in DirectoriesToAlwaysCook); a missing one is drawn with canvas
 *    shapes instead, so the look works before the import.
 *  - Reduced motion: ttm.ReducedMotion 1 makes the tunnel and red pulse steady (at their mean alpha) and turns the woozy
 *    roll off. [Claude, 25 Dec 2026] a console variable stands in for the "Reduced motion and blur" option until the
 *    options menu exists (Docs/UI_Plan.md); the menu should set this cvar.
 */
namespace TTMVitalsFx
{
	/** Debug (VitalsFX, not in Shipping; local): each look forced to a strength 0-1, or off (< 0). */
	struct FDebugOverrides
	{
		float Frost = -1.0f;
		float Tunnel = -1.0f;
		float Pulse = -1.0f;
		float StandBy = -1.0f;
		float Woozy = -1.0f;
	};
	TOTHEMOON_API FDebugOverrides& DebugOverrides();

	/** "frost 0.5", "standby 1", "off" (all off). OutLine says what is on now. False for bad arguments. */
	TOTHEMOON_API bool ApplyDebugCommand(const FString& Args, FString& OutLine);

	/** Local: the reduced-motion option (ttm.ReducedMotion). */
	TOTHEMOON_API bool IsReducedMotion();

	/** A HUD texture by name: /Game/UI/HUD first, then /Game/Art/FirstPlayable/Textures/Icons. Cached; a missing one is
	 *  looked up again every 5 s (an import while the game runs shows up), never with a warning. */
	TOTHEMOON_API UTexture2D* LoadHudTexture(const TCHAR* Name);

	/** A sound by name, /Game/Audio/SFX, else /Game/Audio (the mixes and attenuations). Cached like LoadHudTexture. */
	TOTHEMOON_API UObject* LoadAudioAsset(const TCHAR* Name);

	/** R2: any asset by name in Folder (the folder must be cooked: DirectoriesToAlwaysCook). Cached and held like
	 *  LoadHudTexture; a missing one is looked up again every 5 s, never with a warning. */
	TOTHEMOON_API UObject* FindAsset(const TCHAR* Name, const TCHAR* Folder);

	/** Local, the owner: the three screen edges. Drawn over the helmet frame and under the HUD text. */
	TOTHEMOON_API void DrawEdges(const APlayerController* PC, UCanvas* Canvas, bool bSeatedPilot);

	/** Local, the owner: the blackout (CRT off, the stand-by card and clock), the wake (CRT on, over-bright) and the woozy
	 *  vignette. True while the owner is blacked out (the caller draws nothing else of the overlay). */
	TOTHEMOON_API bool DrawOwnerScreen(const APlayerController* PC, UCanvas* Canvas, float TextScale);

	/** Local: the woozy camera roll (deg) for PC's view now; 0 under reduced motion. */
	TOTHEMOON_API float GetWoozyRollDeg(const APlayerController* PC);

	// ---- Shared draw helpers (canvas, local) ----

	/** A 9-slice panel: the texture's margins (texture pixels: left, top, right, bottom) drawn at PxScale screen pixels
	 *  per texture pixel, the middle stretched. */
	TOTHEMOON_API void DrawNineSlice(UCanvas* Canvas, UTexture2D* Texture, const FVector2D& Pos, const FVector2D& Size, const FVector4f& MarginsTexPx,
		float PxScale, const FLinearColor& Tint = FLinearColor::White);

	/** A flat rectangle (translucent). */
	TOTHEMOON_API void DrawFxRect(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color);

	/** The round G badge: T_HUD_GBadge once imported, else drawn (a Hull Cream disc, a Panel Slate ring, an Ink "G"). */
	TOTHEMOON_API void DrawGBadge(UCanvas* Canvas, const FVector2D& Centre, float Radius, float Alpha = 1.0f);

	/** A warning triangle: T_Icon_Warn tinted Color once imported, else drawn (point up, an Ink "!" when big enough). */
	TOTHEMOON_API void DrawWarnTriangle(UCanvas* Canvas, const FVector2D& Centre, float Size, const FLinearColor& Color);

	/** A check mark: T_Icon_Check tinted Color once imported, else two strokes. */
	TOTHEMOON_API void DrawCheck(UCanvas* Canvas, const FVector2D& Centre, float Size, const FLinearColor& Color);

	/** Text at X, Y (top left), scaled; optional soft shadow. Returns its width. */
	TOTHEMOON_API float DrawFxText(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text, float X, float Y, const FLinearColor& Color,
		bool bShadow = false);

	/** Text size at Scale. */
	TOTHEMOON_API FVector2D MeasureFxText(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text);

	/** The palette, as the HUD uses it (Docs/ArtStyle.md). */
	TOTHEMOON_API FLinearColor Ink(float Alpha = 1.0f);
	TOTHEMOON_API FLinearColor HullCream(float Alpha = 1.0f);
	TOTHEMOON_API FLinearColor Starlight(float Alpha = 1.0f);
	TOTHEMOON_API FLinearColor HazardRed(float Alpha = 1.0f);
	TOTHEMOON_API FLinearColor GoGreen(float Alpha = 1.0f);
	TOTHEMOON_API FLinearColor SignalBlue(float Alpha = 1.0f);
	TOTHEMOON_API FLinearColor ShuttleOrange(float Alpha = 1.0f);
	TOTHEMOON_API FLinearColor PanelSlate(float Alpha = 1.0f);

	// ---- Cards ----

	/** The dead owner's condolence card, top centre ("With Our Sympathies" / "You are deceased. ..."), its top at TopY
	 *  (< 0: 6 % down). Returns its bottom. */
	TOTHEMOON_API float DrawCondolenceCard(UCanvas* Canvas, float TextScale, float TopY = -1.0f);

	/** The CREW LOST memo: the world dimmed to 70 % and the INTEROFFICE MEMO card with WhereLine. */
	TOTHEMOON_API void DrawCrewLostMemo(UCanvas* Canvas, float TextScale, const FString& WhereLine);

	/** One heckle marker: the Signal Blue diamond with an Ink "!" and Label under it on a dark pill. AgeSeconds and
	 *  LifeSeconds time the pop-in, the bob and the fade. */
	TOTHEMOON_API void DrawHeckleDiamond(UCanvas* Canvas, const FVector2D& Screen, const FString& Label, float AgeSeconds, float LifeSeconds,
		float TextScale);
}

/**
 *  Stage 17 V5: the cue hooks, local on every machine with a local player (none on a dedicated server). It watches every
 *  crew pawn's replicated EVitalState and wake phase, and fires on state edges seen live (never on the first read, so a
 *  late joiner hears no replayed sting, chime or PA):
 *  - BlackoutBegin: SFX_BlackoutDown and SMX_Blackout (the owner); WakeBegin: SFX_WakeUp (owner 2D, others 3D);
 *  - Died: SFX_DeathSting (owner 2D, others within 10 m 3D), the halo and SFX_HaloChime, then Gibby's PA line once the
 *    sting ends; CrewLostBegin: SFX_CrewLostSting (2D).
 *  It also shows, from state, on every machine: the halo (SM_Body_Halo, while Dead, hidden on the carrier's machine) and
 *  the dizzy stars (NS_DizzyStars, else three SM_FX_DizzyStar meshes orbiting in code, while blacked out or waking).
 *  The heartbeat: the owner 2D (80-110 bpm with any vital under 30; 70 to 40 bpm through a blackout), others 3D within
 *  300 cm (90 bpm Low, 50 bpm blacked out). The owner's loops: SFX_BreathLoop (on the tank in bad air, or Air under 30,
 *  x1.4 then) and SFX_ColdChatter (Warmth under 30). Owner sounds are 2D at -6 dB, low-passed at 3 kHz while suited.
 *  Missing assets are skipped quietly (the meshes fall back to engine shapes).
 */
UCLASS()
class TOTHEMOON_API UVitalsFxSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static UVitalsFxSubsystem* Get(const UObject* WorldContextObject);

	// UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** Local, the owner: the red hit flash now (0-0.8, fading over 0.4 s). */
	float GetHitFlash() const { return HitFlash; }

	/** Local, the owner: the heartbeat's pulse now (1 on a beat, decaying), for the red edge. */
	float GetHeartPulse() const;

	/** Local, the owner: the woozy look's strength (1 while woozy, out over 0.5 s). */
	float GetWoozyAlpha() const { return WoozyAlpha; }

	/** Debug: "tracked 3 | halos 1 | stars 0 | mix off | beat 80 bpm". */
	FString DescribeState() const;

	/** Local, the owner: which breath loop this machine wants now (kept with -nosound too, for tests). */
	bool IsBreathLoopWanted() const { return bBreathLoopWanted; }
	bool IsSuitBreathWanted() const { return bSuitBreathWanted; }

	/** The owner's breath choice: SFX_BreathLoop (strained: Air under 30, or on the tank in bad air; outside in the suit only
	 *  once the tank is under LowTankBelowPercent) or SFX_SuitBreath (calm: outside in the suit otherwise). Never both. */
	static void PickBreathLoops(const FCrewVitalsView& View, bool bAwake, bool bOutside, float LowTankBelowPercent, bool& bOutBreath,
		bool& bOutSuitBreath);

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	struct FPawnFx
	{
		TWeakObjectPtr<ACharacter> Pawn;
		EVitalState State = EVitalState::Fine;
		ECrewWakePhase Phase = ECrewWakePhase::None;
		TWeakObjectPtr<UStaticMeshComponent> Halo;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Stars;
		TWeakObjectPtr<UNiagaraComponent> StarsFx;
		bool bHaloIsKit = false;
		double NextRemoteBeat = 0.0;
	};

	void RefreshTracked();
	void StepPawn(FPawnFx& Fx, ACharacter* LocalPawn, const FVector& ListenerLocation, double Now, float DeltaTime);
	void StepOwner(ACharacter* LocalPawn, double Now, float DeltaTime);
	void StepCrewLost();
	void OnStateEdge(FPawnFx& Fx, EVitalState OldState, ECrewWakePhase OldPhase, bool bLocal);
	void UpdateHalo(FPawnFx& Fx, bool bShow, bool bHideHere, double Now);
	void UpdateStars(FPawnFx& Fx, bool bShow, bool bLocal, double Now);
	void ClearPawnFx(FPawnFx& Fx);
	void SetBlackoutMix(bool bOn);

	/** Local: Sound as an owner sound (2D, -6 dB, low-passed while suited). */
	void PlayOwnerSound(USoundBase* Sound, bool bSuited, float Volume = 1.0f, float Pitch = 1.0f);

	/** Local: Sound at Where (3D, its own attenuation, else Attenuation). */
	void PlayWorldSound(USoundBase* Sound, const FVector& Where, USoundAttenuation* Attenuation = nullptr);

	/** Local: a loop kept on while bOn (created once). */
	void SetOwnerLoop(TObjectPtr<UAudioComponent>& Slot, const TCHAR* SoundName, bool bOn, bool bSuited, float Volume, float Pitch);

	/** The listener's heartbeat attenuation: ATT_SFX_Heartbeat, else one made here (full at 0, silent at 300 cm). */
	USoundAttenuation* GetHeartbeatAttenuation();

	TArray<FPawnFx> Tracked;
	double NextRefreshTime = 0.0;

	/** The owner's pawn the owner state below is for (reset when it changes). */
	TWeakObjectPtr<ACharacter> OwnerPawn;
	float LastOwnHealth = -1.0f;
	float HitFlash = 0.0f;
	float WoozyAlpha = 0.0f;
	double NextOwnBeat = 0.0;
	double LastOwnBeat = -100.0;
	float OwnBpm = 0.0f;
	bool bMixPushed = false;
	bool bBreathLoopWanted = false;
	bool bSuitBreathWanted = false;

	/** CREW LOST: the last value seen, and whether there has been a first read. */
	bool bCrewLostSeen = false;
	bool bCrewLostKnown = false;

	/** Died: the PA line is due at this time (-1 none). */
	double PADueTime = -1.0;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BreathAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChatterAudio;

	/** Switch-on S2: SFX_SuitBreath, the owner's calm helmet breath while outside in the suit (never with BreathAudio). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SuitBreathAudio;

	UPROPERTY(Transient)
	TObjectPtr<USoundMix> PushedMix;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> MadeHeartbeatAttenuation;
};
