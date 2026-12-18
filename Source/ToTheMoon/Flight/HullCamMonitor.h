// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Flight/HullCamMount.h"
#include "HullCamMonitor.generated.h"

class AHullCamSelector;
class UMaterialInstanceDynamic;
class USceneCaptureComponent2D;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

/**
 *  F6d: the pilot's hull camera monitor (Docs/Art/EVA_Brief.md section 23, Review 1): the Hull-O-Vision set on the
 *  console's cheek block, showing one hull camera (AHullCamMount) in amber.
 *
 *  Not replicated: everything here is worked out on each machine from replicated state (who is outside and their
 *  tether, AHullCamSelector's knob position).
 *  - On while anyone of the crew is outside (the CREW OUT lamp's count), or for KnobOnSeconds after a knob turn; off
 *    otherwise. Warm-up WarmUpSeconds (M_HullCamScreen's PowerOn 0 to 1, SFX_HullCamOn at the Screen socket), collapse
 *    OffSeconds (1 to 0).
 *  - AUTO: the camera that sees an adrift crew member; else the one that sees whoever has the most tether out; else
 *    5 NOSE in Flight while junk blinds the pilot's glass (F7a; the monitor stays on then too); else 1 DOOR. Re-picked AutoPickHz times a second, each pick held at least AutoHoldSeconds. A camera sees someone inside
 *    its view and nearer than SeeRangeCm. A channel change (or a knob turn) rolls the picture (Roll 0 to 1 in RollSeconds).
 *  - The feed: one SceneCaptureComponent2D, moved to the chosen camera's Lens before each capture, into RT_HullCam
 *    (160 x 120, from the screen material's Feed parameter), by hand at CaptureHz, only while the screen is on and the
 *    local player is within CockpitRangeCm of the monitor (so in practice one or two machines capture).
 *  - M_HullCamScreen (material slot 1 of SM_FlightDeck_HullCamMonitor) gets Channel (the knob: 0 AUTO .. 5 NOSE),
 *    PowerOn and Roll through a dynamic instance.
 *  Placing: anywhere on the flight deck: at BeginPlay it moves onto the console's HullCamMonitor socket (bSnapToConsole;
 *  Snap To Console in the editor). A placeholder box until the art is imported (then nothing to see on it).
 */
UCLASS()
class TOTHEMOON_API AHullCamMonitor : public AActor
{
	GENERATED_BODY()

public:

	AHullCamMonitor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Editor: onto the console's HullCamMonitor socket now. */
	UFUNCTION(CallInEditor, Category = "Hull Camera")
	void SnapToConsole();

	/** Local: the camera the screen shows now (the knob's, or AUTO's pick), and whether the screen is on. */
	EHullCamChannel GetShownCamera() const { return ShownCamera; }
	bool IsScreenOn() const { return bPowered; }

	/** Local: "Hull cam AUTO > 3 PORT, on, capturing" for the debug status. */
	FString DescribeState() const;

	/** Any side: the first monitor in the world, or null. */
	static AHullCamMonitor* FindInWorld(const UObject* WorldContextObject);

	/** Any side (F7a.5): junk on the nose glass (it all lands on the pilot's panes), in Flight. The taped windshield does
	 *  not count: it is the copilot's pane. The AUTO channel then shows 5 NOSE while nobody is outside, and the monitor stays on. */
	static bool IsPilotGlassBlindInFlight(const UObject* WorldContextObject);

	/** Local: the feed's exposure (EV, the HullCamExposure debug command), applied from the next capture. */
	void SetFeedExposureBias(float Bias);
	float GetFeedExposureBias() const { return FeedExposureBias; }

protected:

	virtual void BeginPlay() override;

	void ApplyArt();
	bool TrySnapToConsole();

	/** The fixed exposure and highlight settings onto the capture's post process. */
	void ApplyFeedExposure();

	/** Local: Lens can see Character (a Visibility trace to the chest, then the head, through no hull; pawns, their tethers
	 *  and Use boxes ignored). */
	bool HasClearLine(const FTransform& Lens, const ACharacter* Character, const FCollisionQueryParams& BaseParams) const;

	/** Local: AUTO's camera for now (no hold rule; the caller holds). */
	EHullCamChannel PickAutoCamera() const;

	/** Local: the mount for a camera (cached; looked up again if it went away). */
	AHullCamMount* GetMount(EHullCamChannel Camera);

	/** Local: the screen's dynamic material and the feed render target (made once the art is there). */
	void EnsureScreen();

	/** Local: one capture from Camera's lens. */
	void CaptureFrom(EHullCamChannel Camera);

	bool IsLocalPlayerNear() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	TObjectPtr<UStaticMeshComponent> MonitorMesh;

	/** The feed camera (client-side, captures by hand). Its show flags are trimmed in the constructor. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	TObjectPtr<USceneCaptureComponent2D> Capture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	bool bSnapToConsole = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Art")
	TSoftObjectPtr<UStaticMesh> MonitorMeshAsset;

	/** The screen's material slot on the monitor mesh (README F6d: slot 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Art")
	int32 ScreenMaterialSlot = 1;

	/** The brief's numbers (section 23). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "0.05", Units = "Seconds"))
	float WarmUpSeconds = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "0.05", Units = "Seconds"))
	float OffSeconds = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "0.05", Units = "Seconds"))
	float RollSeconds = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "0", Units = "Seconds"))
	float KnobOnSeconds = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "0.1"))
	float AutoPickHz = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "0", Units = "Seconds"))
	float AutoHoldSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "100", Units = "Centimeters"))
	float SeeRangeCm = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "1", ClampMax = "60"))
	float CaptureHz = 10.0f;

	/** The feed's fixed exposure (EV). Measured in PIE: with this manual setup a MORE NEGATIVE value gives a BRIGHTER feed (the levels use -1). No physical camera. The sunlit
	 *  cream hull should keep its shading and a walker read against it; tune with HullCamExposure <ev> in PIE. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Feed")
	float FeedExposureBias = -2.0f;

	/** Local exposure's highlight contrast for the feed (below 1 squeezes the bright end, so the sunlit hull keeps detail). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Feed", meta = (ClampMin = "0", ClampMax = "1"))
	float FeedHighlightContrast = 0.6f;

	/** The local player counts as in the cockpit within this distance of the monitor (there is no cockpit volume). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Tuning", meta = (ClampMin = "100", Units = "Centimeters"))
	float CockpitRangeCm = 450.0f;

	/** Played at the screen as it switches on (every machine). Default SFX_HullCamOn (silent until imported). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Sound")
	TObjectPtr<USoundBase> PowerOnSound;

private:

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenMID;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> FeedTarget;

	TWeakObjectPtr<AHullCamSelector> Selector;
	TWeakObjectPtr<AHullCamMount> Mounts[TTMHullCam::MountCount];

	bool bPowered = false;
	float Power01 = 0.0f;
	double RollStartTime = -1000.0;
	EHullCamChannel ShownCamera = EHullCamChannel::Door;
	EHullCamChannel ShownKnob = EHullCamChannel::Auto;
	EHullCamChannel AutoCamera = EHullCamChannel::Door;
	double AutoSwitchTime = -1000.0;
	double NextAutoPickTime = 0.0;
	double NextStatusTime = 0.0;
	double NextLookupTime = 0.0;
	float CaptureAccum = 0.0f;
	bool bForceCapture = true;
	bool bAnyoneOutside = false;
	bool bCapturing = false;
	/** F7a: IsPilotGlassBlindInFlight, refreshed with bAnyoneOutside. */
	bool bGlassBlind = false;
};
