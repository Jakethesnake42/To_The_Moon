// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Flight/PilotSeat.h"
#include "Docking/DockingTypes.h"
#include "DockingStation.generated.h"

class AHullCamMount;
class UMaterialInstanceDynamic;
class USceneCaptureComponent2D;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;
class UDockingControlComponent;

/** The station's eight annunciator tiles (Docs/Art/Docking_Brief.md section 2), in socket order. */
UENUM()
enum class EDockStationTile : uint8
{
	StandBy,
	YouHaveControl,
	AutoHasControl,
	TugHasControl,
	OnCentre,
	TooFast,
	WaveOff,
	BerthClosed,
	Count	UMETA(Hidden)
};

/** What the dials read this frame (from the nav's replicated docking state). Operator frame: X + = the docker's right. */
struct FDockStationReadout
{
	bool bLive = false;
	float RangeM = 0.0f;
	float ClosingMs = 0.0f;
	FVector2D OffsetM = FVector2D::ZeroVector;
	FVector2D Stick = FVector2D::ZeroVector;
	float LeverMs = 0.0f;
};

/**
 *  F7: the docking station (Docs/ShipFlightDamage_Plan.md F7D.3; Docs/Art/Docking_Brief.md section 2). A standing post on
 *  bulkhead A's cabin face (the Stage9 socket): Use to take the docking controls, one operator at a time. It is the pilot
 *  seat's rules standing up (APilotSeat with bDockingStation): held in place at the Operator socket, the camera at
 *  OperatorEye with a little look-around, Space or Use on anything to step away, let go if pushed 60 cm off or dropped.
 *
 *  Controls while manned (the pilot seat's keys): W / S the stick up / down, A / D sideways, Left Shift / Left Ctrl and
 *  the mouse wheel the IN / HOLD / OUT lever (clicks every 0.25 m/s, IN to 3, OUT to 0.5), Space steps away. They only do
 *  something while the station has the back-in (YOU HAVE CONTROL).
 *
 *  Server:  who mans it (APilotSeat's replicated state and watchdog). UDockingControlComponent hands the operator to the
 *           nav (UShipNavComponent::SetDockOperator / ClearDockOperator).
 *  Operator's machine: the stick and lever from the keys, through UShipNavComponent::SendDockInput (the nav's own rate
 *           limit and RPC, on the operator pawn's movement component); the server applies them only while this pawn has
 *           control. Taking control (or a bump) starts the local stick and lever from the nav's replicated ones.
 *  Every machine (local, cosmetic): the DOCK camera monitor (the Hull-O-Vision capture, only within MonitorRangeCm, about
 *           10 fps), the RANGE and CLOSING needles, the eight tiles and three strike lamps, the stick and lever meshes, the
 *           parking beeper, the hand-off chime and the wave-off buzzer, all from replicated state.
 *
 *  Meshes: SM_DockStation_Panel (the seat mesh; sockets Screen, Needle_Range, Needle_Closing, Tile_<Name> x 8,
 *  Strike_1..3, Stick, Lever, Beeper, Operator, OperatorEye; slot 1 M_HullCamScreen gets this station's own DOCK feed),
 *  SM_DockStation_DialNeedle, _Stick, _Lever, _Tile_<Name>_On/_Off, _Strike_On/_Off.
 */
UCLASS()
class TOTHEMOON_API ADockingStation : public APilotSeat
{
	GENERATED_BODY()

public:

	ADockingStation();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IUseInteractable ----
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanUse(const APlayerController* User) const override;

	/** Any side: the station has nothing left to do this mission (BERTH CLOSED, or latched): no prompt to man it. */
	bool IsStationDone() const;

	/** Any side: the station in the world (one per ship), or null. */
	static ADockingStation* FindInWorld(const UObject* WorldContextObject);

	/** Local: the lever's notch (m/s) the operator has set on this machine. */
	float GetLocalLeverMs() const { return LocalLeverMs; }

	/** Local: "Dock station: YOU HAVE CONTROL | monitor on, capturing | ..." for DockStatus. */
	FString DescribeLocal() const;

protected:

	virtual void BeginPlay() override;

	// ---- APilotSeat hooks ----
	virtual void UpdateLocalStationControls(APlayerController* PC, const FVector2D& StickKeys, float LeverRateKeys, float LeverSteps, float DeltaSeconds) override;
	virtual bool BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const override;
	virtual void OnLocalControlsEnded() override;

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking Station")
	TObjectPtr<USceneCaptureComponent2D> Capture;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking Station")
	TObjectPtr<UStaticMeshComponent> NeedleRange;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking Station")
	TObjectPtr<UStaticMeshComponent> NeedleClosing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking Station")
	TObjectPtr<UStaticMeshComponent> StickMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking Station")
	TObjectPtr<UStaticMeshComponent> LeverMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking Station")
	TArray<TObjectPtr<UStaticMeshComponent>> TileMeshes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Docking Station")
	TArray<TObjectPtr<UStaticMeshComponent>> StrikeMeshes;

	// ---- Settings ----

	/** The operator's stick follows the keys this fast (per second) and springs back this fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Controls", meta = (ClampMin = "0.5"))
	float StickRampPerSecond = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Controls", meta = (ClampMin = "0.5"))
	float StickReturnPerSecond = 5.0f;

	/** Held Shift / Ctrl moves the lever this fast (m/s per second); it snaps to the tuning's 0.25 m/s clicks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Controls", meta = (ClampMin = "0.1"))
	float LeverRatePerSecond = 1.5f;

	/** The stick's tilt at full deflection (deg) and the lever's turn per m/s (deg; IN negative). The brief's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Art")
	float StickTiltDeg = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Art")
	float LeverDegPerMs = 14.0f;

	/** The feed's exposure (as AHullCamMonitor's; the berth's cream target in full sun). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Monitor")
	float FeedExposureBias = -2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Monitor", meta = (ClampMin = "0", ClampMax = "1"))
	float FeedHighlightContrast = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Monitor", meta = (ClampMin = "1", ClampMax = "60"))
	float CaptureHz = 10.0f;

	/** Sounds (optional; defaults load /Game/Audio/SFX/SFX_DockBeep, SFX_DockChime, SFX_DockWaveOff, SFX_DockBonk when they exist). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Sound")
	TSoftObjectPtr<USoundBase> BeepSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Sound")
	TSoftObjectPtr<USoundBase> HandOffChime;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Sound")
	TSoftObjectPtr<USoundBase> WaveOffBuzzer;

	/** The BONK of a bump on the collar (every machine, heard ship-wide; /Game/Audio/SFX/SFX_DockBonk when it exists). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Sound")
	TSoftObjectPtr<USoundBase> BumpSound;

	// ---- Art (soft: skipped until imported) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Art")
	TSoftObjectPtr<UStaticMesh> NeedleAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Art")
	TSoftObjectPtr<UStaticMesh> StickAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Art")
	TSoftObjectPtr<UStaticMesh> LeverAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Art")
	TSoftObjectPtr<UStaticMesh> StrikeOnAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Docking Station|Art")
	TSoftObjectPtr<UStaticMesh> StrikeOffAsset;

private:

	void ApplyStationArt();
	void UpdateVisuals(float DeltaSeconds);
	void UpdateMonitor(float DeltaSeconds, bool bNear);
	void UpdateSounds(float DeltaSeconds, bool bNear, const FDockStationReadout& Readout);

	/** Any side: the dials' numbers from the nav (bLive false outside the back-in, or with no nav). */
	FDockStationReadout ReadDials() const;

	/** Local: this machine's pawn mans the station and has the back-in. */
	bool IsLocalOperatorInControl() const;
	void SetLit(UStaticMeshComponent* Mesh, UStaticMesh* On, UStaticMesh* Off, bool bLit);
	bool IsLocalPlayerNear(float RangeCm) const;
	void PlayAtStation(const TSoftObjectPtr<USoundBase>& Sound, FName Socket) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> TileOn;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> TileOff;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> StrikeOn;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> StrikeOff;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenMID;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> FeedTarget;

	TWeakObjectPtr<AHullCamMount> DockMount;
	double NextMountLookup = 0.0;
	float CaptureAccum = 0.0f;
	bool bForceCapture = true;
	bool bCapturing = false;

	// Local operator
	FVector2D LocalStick = FVector2D::ZeroVector;
	float LocalLeverMs = 0.0f;
	float LeverAccumMs = 0.0f;
	bool bLocalOperator = false;
	/** Had control last frame (taking control seeds the local stick and lever from the nav's). */
	bool bLocalHadControl = false;
	/** The nav's contact serial this machine has seen (a bump puts the lever back to HOLD). */
	uint8 SeenContactSerial = 0;
	/** The contact serial whose BONK this machine played. */
	uint8 LastBonkSerial = 0;

	// Shown (sounds once per change)
	bool bShownSeeded = false;
	uint8 ShownHandOffCount = 0;
	uint8 ShownWaveOffCount = 0;
	float BeepAccum = 0.0f;
	float NeedleRangeV = 0.0f;
	float NeedleClosingV = 0.0f;
};
