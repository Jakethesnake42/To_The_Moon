// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "PilotSeat.generated.h"

class APawn;
class APlayerController;
class UBoxComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
struct FInputActionValue;

/** Who sits in the pilot seat, replicated as one struct. */
USTRUCT()
struct FPilotSeatNetState
{
	GENERATED_BODY()

	/** The seated crew member, or null. */
	UPROPERTY()
	TObjectPtr<APawn> Pawn;

	/** Where the last pilot stood up to (the owning client puts its own pawn there, so it isn't corrected). */
	UPROPERTY()
	FVector_NetQuantize10 ExitLocation = FVector::ZeroVector;

	/** Bumped at every sit and stand (the sound plays once per change, never on a late joiner's first copy). */
	UPROPERTY()
	uint8 ChangeCount = 0;
};

/**
 *  The captain's chair (Docs/ShipFlightDamage_Plan.md section 1 and stage F1; Docs/Art/FlightDeck_Brief.md section 1).
 *  Use sits a crew member down; Use again (with the crosshair on nothing usable) or Jump gets them up. While seated the
 *  player's movement keys fly the ship through UShipNavComponent ("F1 API"), the camera sits at the seat's PilotEye with
 *  no head bob, and the mouse looks around (clamped). Leaving without AUTO lets the ship drift.
 *
 *  Server:  who is seated (FPilotSeatNetState), UShipNavComponent::SetPilot / ClearPilot, the pawn's seated pose
 *           (teleport to the seat, movement mode None, body yaw locked), the stand-up spot. A watchdog gets the pilot up
 *           when the pawn is destroyed (disconnect), loses its controller, is moved out of the seat, or someone else takes
 *           the nav controls (NavPilot debug).
 *  Owning client (the pilot's machine): mirrors the pose (no correction), moves the camera to PilotEye, clamps the look,
 *           hides the first-person arms, adds the pilot input context and sends FShipPilotInput every frame.
 *  Every machine: late joiners get the seated pawn from the replicated state; sit / stand sound.
 *
 *  Pilot controls (runtime input context, priority 100, consumes these keys while seated):
 *    W / S pitch (W pushes the nose down), A / D bank (with a little coordinated yaw), Left Shift / Left Ctrl or the mouse
 *    wheel the throttle, Space leaves the seat, mouse buttons do nothing (hands on the yoke). E is never mapped here: it
 *    stays Use (AUTO button, leave the seat). Gamepad: left stick pitch and bank, right / left trigger throttle, face
 *    button bottom leaves.
 *
 *  Copilot (ACopilotSeat, ship layout L3, Docs/ShipLayout_Plan.md section 2): the same seat rules (held in place, the
 *  camera at the seat's eye point, look limits, Space or Use on a non-control to get up, the watchdog), but it never
 *  takes the nav controls: no flying keys, only Use on the controls in reach (AUTO, the radar RANGE knob) and a
 *  read-only panel line (AUTO, speed, fuel, hull, CREW OUTSIDE). One person per seat.
 */
UCLASS()
class TOTHEMOON_API APilotSeat : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	APilotSeat();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IUseInteractable ----

	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// ---- Any side ----

	/** The pilot seat Pawn sits in, or null. */
	static APilotSeat* FindSeatOccupiedBy(const APawn* Pawn);

	APawn* GetSeatedPawn() const { return SeatState.Pawn; }

	/** The copilot's seat (ACopilotSeat): never flies. */
	bool IsCopilotSeat() const { return bCopilotSeat; }

	/** F7: the docking station (ADockingStation), a standing post: no nav controls, its own keys and panel line. */
	bool IsDockingStation() const { return bDockingStation; }
	bool IsOccupied() const { return SeatState.Pawn != nullptr; }

	/** Local: this machine's player is seated here and flying (camera and input set up). */
	bool IsLocalPilot() const { return bLocalPilotActive; }

	/** Local: the yoke (X pitch + pulled back, Y yaw + right, Z roll + right) and throttle lever this machine's seated pilot
	 *  is giving right now. False if no local pilot. The console shows these on the pilot's own screen while AUTO is off. */
	static bool GetLocalPilotControls(const UObject* WorldContextObject, FVector& OutYoke, float& OutThrottleLever);

	/** Local: the seated pilot's HUD panel (status, keys, a hint). False if PC's pawn is not seated. OutHintAmber: the last
	 *  line is a warning. bShowKeys false: the flying and AUTO key lines become one "[Space] leave the seat" line (the HUD
	 *  shows the keys only for a while after sitting down or an AUTO toggle). The first line's fields are separated by
	 *  "  |  " (the HUD wraps there). Ships in Shipping. */
	static bool BuildPilotPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys = true);

	/** The flying keys as the pilot panel and the HUD's Next step line spell them (one place to change on a rebind). */
	static FString GetFlightKeysText();

	/** How the seated pilot takes over from AUTO in Flight (UShipNavComponent::ReceivePilotInput: moving the yoke past
	 *  AutoDisengageYoke switches AUTO off). Shared by the pilot panel and the HUD's Next step line. */
	static FString GetTakeOverText();

	// ---- Server ----

	/** Seats User's pawn (refuses with a message if the seat is taken or their hands are full). */
	bool ServerSit(APlayerController* User, FText& OutRefusal);

	/** Gets the seated pilot up. bMoveToExit: put them at the stand point (false when the pawn is gone or was moved). */
	void ServerLeave(const TCHAR* Why, bool bMoveToExit = true);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<USceneComponent> Root;

	/** SM_FlightDeck_PilotSeat (pivot floor centre, faces +X). Its sockets place the three points below. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> SeatMesh;

	/** Pelvis point (socket SitPoint, 5,0,47). Reference only: the capsule is placed from PilotEye. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<USceneComponent> SitPoint;

	/** The seated camera (socket PilotEye, 18,0,122 = deck -90,0,122, the brief's design eye point). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<USceneComponent> PilotEye;

	/** Where the pilot stands up to (socket ExitPoint, the pilot's left, clear of the console wing). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<USceneComponent> ExitPoint;

	/** Blocks the Use trace (Visibility only) over the seat. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UBoxComponent> UseZone;

	// ---- Settings ----

	/** The seat model. Default /Game/Art/FirstPlayable/Meshes/SM_FlightDeck_PilotSeat (skipped until it is imported). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Art")
	TSoftObjectPtr<UStaticMesh> SeatMeshAsset;

	/** Put SitPoint, PilotEye and ExitPoint on the seat mesh's sockets of the same names when it has them (OnConstruction).
	 *  Off: they stay where they are placed on the Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	bool bSnapPointsToMeshSockets = true;

	/** Seated look: the camera starts this far below level (deg; the brief's -8 shows the instrument row). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Camera", meta = (ClampMin = "-45", ClampMax = "20"))
	float DefaultSeatedPitchDeg = -8.0f;

	/** Seated look limits: up to this far left or right of the seat's forward (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Camera", meta = (ClampMin = "10", ClampMax = "179"))
	float SeatedLookYawLimitDeg = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Camera", meta = (ClampMin = "-89", ClampMax = "0"))
	float SeatedLookPitchMinDeg = -60.0f;

	/** Ship layout L3: at least +50 for both seats, so the roof-hung Hull Status Board can be read seated. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Camera", meta = (ClampMin = "0", ClampMax = "89"))
	float SeatedLookPitchMaxDeg = 50.0f;

	/** Hide the pilot's own first-person arms while seated (no seated arm pose or hand IK to the yoke grips yet). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Camera")
	bool bHideFirstPersonArmsWhileSeated = true;

	/** How fast the yoke follows a key (full deflection per second) and springs back to centre when let go. The nav sim
	 *  adds its own 0.9 s heaviness on top; this only keeps the yoke from snapping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Pilot Input", meta = (ClampMin = "0.5"))
	float YokeRampPerSecond = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Pilot Input", meta = (ClampMin = "0.5"))
	float YokeReturnPerSecond = 3.0f;

	/** Banking (A / D) also yaws by this share of the bank input, so a turn starts at once (bank alone turns slowly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Pilot Input", meta = (ClampMin = "0", ClampMax = "1"))
	float BankToYawMix = 0.5f;

	/** Throttle lever travel per second while Shift / Ctrl (or a trigger) is held (0..1 lever). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Pilot Input", meta = (ClampMin = "0.05"))
	float ThrottleLeverPerSecond = 0.5f;

	/** Throttle lever step per mouse wheel notch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Pilot Input", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float ThrottleWheelStep = 0.05f;

	/** Sit and stand thunk (every machine). Optional; empty = silent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Sound")
	TObjectPtr<USoundBase> SitSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Sound")
	TObjectPtr<USoundBase> StandSound;

	// ---- Set by subclasses (ACopilotSeat) ----

	/** The copilot's seat: no nav controls, the read-only panel line. */
	bool bCopilotSeat = false;

	/** F7 (ADockingStation, which also sets bCopilotSeat: no nav controls): the flying keys stay mapped (W/A/S/D the stick,
	 *  the throttle keys the lever) and go to UpdateLocalStationControls instead of the nav. */
	bool bDockingStation = false;

	/** Added to the actor's yaw for the seated facing (the docking station's operator faces the wall: 180). */
	float SeatFacingYawOffsetDeg = 0.0f;

	/** F7, local (the docking station's operator machine), every frame while manned: the keys as a stick (x right, y up,
	 *  -1..1), the lever rate (-1..1) and the wheel steps since last frame. */
	virtual void UpdateLocalStationControls(APlayerController* PC, const FVector2D& StickKeys, float LeverRateKeys, float LeverSteps, float DeltaSeconds) {}

	/** F7: a subclass's own HUD panel lines (BuildPilotPanelLines calls this first). False: the seat's own lines. */
	virtual bool BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const { return false; }

	/** F7: the local operator's controls stopped (stepped away, the pawn gone): put the stick and lever back. */
	virtual void OnLocalControlsEnded() {}

	/** The eye socket on the seat mesh (PilotEye; the copilot seat's is CopilotEye) and the stand-up spot without a socket. */
	FName EyeSocketName = FName(TEXT("PilotEye"));
	FVector ExitPointFallback = FVector(0.0f, -80.0f, 0.0f);

	/** Shown while SeatMeshAsset is not imported (the copilot seat borrows the pilot seat); its sockets are not used. */
	TSoftObjectPtr<UStaticMesh> FallbackSeatMeshAsset;

	/** Pillbox P1 (APillboxGunnerSeat only): the seated look turns all the way round (no yaw limit; pitch still clamped). */
	bool bSeatedFreeYaw = false;

	/** Any side: where a seated pawn's capsule centre goes (default: its eyes at PilotEye). The watchdog uses it too. */
	virtual FVector GetSeatedPawnLocation(const APawn* Pawn) const;

	/** Server: a free stand-up spot (default: ExitPoint, the other side, where they sat down from). */
	virtual bool ServerMoveToExit(APawn* Pawn);

	/** Every machine (the server and the owning client before their own teleports): Pawn is being seated (true) or let
	 *  go (false). Called more than once for one change: keep it idempotent. Default: nothing (the gunner seat shrinks
	 *  and restores the capsule here). */
	virtual void OnSeatedPoseChanged(APawn* Pawn, bool bSeated) {}

private:

	UFUNCTION()
	void OnRep_SeatState();

	UFUNCTION()
	void HandleSeatedPawnDestroyed(AActor* DestroyedActor);

	/** Any side: matches this machine's pose, camera and input to the replicated state. */
	void ApplySeatState();

	/** Any side: Pawn just sat / stood here (body yaw; the owning client's own pose; the local pilot's camera and input). */
	void SeatPawnLocally(APawn* Pawn);
	void ReleasePawnLocally(APawn* Pawn);

	/** Local pilot: camera, look limits, arms, input context. */
	void BeginLocalPilot(APawn* Pawn);
	void EndLocalPilot();
	void UpdateLocalPilot(float DeltaSeconds);

	/** Local pilot: the runtime input actions and context (built once per seat). */
	void BuildPilotInput();

	void OnPilotPitch(const FInputActionValue& Value);
	void OnPilotPitchReleased(const FInputActionValue& Value);
	void OnPilotRoll(const FInputActionValue& Value);
	void OnPilotRollReleased(const FInputActionValue& Value);
	void OnPilotThrottleRate(const FInputActionValue& Value);
	void OnPilotThrottleRateReleased(const FInputActionValue& Value);
	void OnPilotThrottleStep(const FInputActionValue& Value);
	void OnPilotLeave(const FInputActionValue& Value);

	/** Server: the watchdog (pawn gone, unpossessed, moved off the seat, controls taken by someone else). */
	void ServerCheckSeated();

	/** Any side: the seat's facing. */
	FRotator GetSeatFacing() const;

	void PlaySeatSound(bool bSat) const;

	/** Any side: SitPoint / PilotEye / ExitPoint on the mesh sockets (or the brief's numbers without a mesh). */
	void SnapPointsToSockets();

	/** Any side: SeatMeshAsset on SeatMesh, else FallbackSeatMeshAsset (then bUsingFallbackMesh). */
	void ApplySeatMesh();

	/** The seat shows FallbackSeatMeshAsset: its sockets belong to another seat, so the points use the fallbacks. */
	bool bUsingFallbackMesh = false;

	UPROPERTY(ReplicatedUsing = OnRep_SeatState)
	FPilotSeatNetState SeatState;

	/** Any side: the pawn this machine has posed as seated. */
	TWeakObjectPtr<APawn> AppliedPawn;
	int32 ShownChangeCount = -1;

	/** Server: where the pilot was standing when they sat (last-resort stand-up spot), and the pawn bound for OnDestroyed. */
	FVector ServerSitFromLocation = FVector::ZeroVector;
	TWeakObjectPtr<APawn> BoundPawn;
	double NextWatchdogTime = 0.0;

	// ---- Local pilot ----

	bool bLocalPilotActive = false;
	TWeakObjectPtr<APlayerController> LocalPilotPC;
	TWeakObjectPtr<APawn> LocalPilotPawn;
	TWeakObjectPtr<UCameraComponent> MovedCamera;
	TWeakObjectPtr<USceneComponent> SavedCameraParent;
	FName SavedCameraSocket;
	FTransform SavedCameraRelative = FTransform::Identity;
	bool bSavedArmsVisible = true;
	bool bArmsHidden = false;
	float SavedViewPitchMin = -89.9f;
	float SavedViewPitchMax = 89.9f;
	float SavedViewYawMin = 0.0f;
	float SavedViewYawMax = 359.999f;
	bool bCameraLimitsSaved = false;
	bool bInputPushed = false;

	/** The pilot's keys right now (-1..1, throttle rate -1..1) and the smoothed yoke and lever sent to the nav. */
	float PitchKeys = 0.0f;
	float RollKeys = 0.0f;
	float ThrottleRateKeys = 0.0f;
	float PendingThrottleSteps = 0.0f;
	FVector LocalYoke = FVector::ZeroVector;
	float LocalThrottleLever = 0.0f;
	bool bLeaveRequested = false;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> PilotMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PitchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RollAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ThrottleRateAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ThrottleStepAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LeaveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HandsBusyAction;
};
