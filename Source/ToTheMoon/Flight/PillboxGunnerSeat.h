// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Flight/PilotSeat.h"
#include "Flight/PillboxSeatedPose.h"
#include "Flight/PillboxGun.h"
#include "Engine/Scene.h"
#include "PillboxGunnerSeat.generated.h"

class APillboxTurret;
class UAnimInstance;
class UPillboxExposureModifier;
class APlayerCameraManager;

/**
 *  The Rock-Buster's gunner seat (Pillbox P1, Docs/RewardLoop_Plan.md "Pillbox build spec"; Docs/Pillbox_Plan.md 3): the
 *  pilot seat's rules (held in place, MOVE_None, the server watchdog, Space gets you down) without the nav controls, like
 *  ACopilotSeat. Spawned and owned by APillboxTurret (never placed by hand), at the turret's origin (the turret frame,
 *  HF (1500, 0, 370), +X the nose).
 *
 *  The body stays in the cabin: while seated the pawn's capsule shrinks (SeatedCapsuleRadius / HalfHeight) and sits in
 *  the hatch well (SeatedCapsuleCentre, HF Z about 260-340), inside the cabin's interior and air volumes and above every
 *  walker's head. Only the camera goes up, to GunnerEye (HF Z 430). The look is free all the way round, pitch -5 to +85.
 *  Getting down (Space, Use, a blackout, Force off, a restart) lands you on the cabin floor under the hatch, or 60 cm
 *  along the aisle either way if someone stands there; a standing passenger there is asked to step aside.
 *
 *  The body sits on the bubble's seat pan (UPillboxSeatedAnimInstance, a placeholder pose: pelvis on the SeatPose socket,
 *  thighs forward, the shins and boots hanging in the hatch, facing the bubble's yaw). Only the bones move: the capsule
 *  and the mesh component stay put. The body's own anim class comes back on every way out, and a crouched body gets
 *  the engine's crouch mesh offset back (a limp body lying down while still seated: equal half heights, so the engine's
 *  own crouch skipped it).
 *
 *  Server:  who is seated (APilotSeat's replicated state), the capsule size, the drop-out spot.
 *  Every machine: the capsule size and the seated pose of the seated pawn (from the replicated occupant).
 *  Owning client: in space, a fixed exposure on the seated player's view (UPillboxExposureModifier on their camera
 *           manager; APillboxTurret::GetSpaceExposureEV100).
 *  Owning client: camera at the eye, the look limits, the aim sent to the turret (APillboxTurret::SendLocalAim, 20 Hz),
 *           the trigger's dry click (SAFE in P1), the HUD panel line.
 *  The Use target is the turret's pull cord (APillboxTurret), not this seat: its own use zone is off.
 */
UCLASS(NotPlaceable)
class TOTHEMOON_API APillboxGunnerSeat : public APilotSeat
{
	GENERATED_BODY()

public:

	APillboxGunnerSeat();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- IUseInteractable (reached through the turret's cord) ----

	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	/** Use on the seat itself only ever gets its own gunner down: anyone else mans it through the turret's cord. */
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;

	/** Any side: may User man the gun now? The pilot seat's rules and wording, plus: taken ("Rock-Buster occupied"),
	 *  out cold, and outside or clipped to a tether (it is manned from the cabin). */
	bool CanMan(APlayerController* User, FText& OutRefusal) const;

	/** Server, the turret's cord (after the ladder drop): seats User through ServerSit with CanMan's rules. */
	bool ServerSitFromCord(APlayerController* User, FText& OutRefusal);

	/** Any side: the gunner seat Pawn sits in, or null. */
	static APillboxGunnerSeat* FindGunnerSeatOccupiedBy(const APawn* Pawn);

	/** Any side: the turret this seat belongs to (its owner). */
	APillboxTurret* GetTurret() const;

	/** Any side, set by the turret: the eye point in the turret frame (the bubble's GunnerEye at yaw 0). */
	void SetEyeLocal(const FVector& EyeLocal);

	/** The seated look limits (deg), for the turret's aim clamp and the tests. */
	float GetPitchMinDeg() const { return SeatedLookPitchMinDeg; }
	float GetPitchMaxDeg() const { return SeatedLookPitchMaxDeg; }

	/** Seated capsule size (cm): above every walker's head in the hatch well. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "10"))
	float SeatedCapsuleRadius = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "10"))
	float SeatedCapsuleHalfHeight = 40.0f;

	/** The seated capsule's centre in the turret frame (cm): HF Z 300, the middle of the hatch well. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner")
	FVector SeatedCapsuleCentre = FVector(0.0f, 0.0f, -70.0f);

	/** The drop-out spot on the cabin floor, turret frame (cm): straight under the hatch (HF Z 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner")
	FVector DropOutFloorPoint = FVector(0.0f, 0.0f, -370.0f);

	/** When someone stands under the hatch: this far along the aisle (turret X), forward first, then aft (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0"))
	float DropOutAisleStepCm = 60.0f;

	/** A standing passenger this close (cm, flat) to the drop-out spot is asked to step aside (stage 12's nudge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0"))
	float DropOutNudgeRadiusCm = 60.0f;

	/** The seated pose (placeholder until an AnimBP sit): on/off, the thighs' pitch forward from hanging (deg) and the
	 *  shins' (0 = hanging straight down), the bones it bends. At 60 / 0 the mannequin's soles sit about 72 cm under the
	 *  pelvis: HF Z 280 under the seat pan's 352. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|Pose")
	bool bSeatedPose = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|Pose", meta = (ClampMin = "0", ClampMax = "120"))
	float SeatedThighPitchDeg = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|Pose", meta = (ClampMin = "-45", ClampMax = "90"))
	float SeatedShinPitchDeg = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Gunner|Pose")
	FPillboxSeatedPoseBones SeatedPoseBones;

	/** Tests: the anim class Character's body goes back to when this seat lets it go (null when it is not posed here). */
	TSubclassOf<UAnimInstance> GetSavedAnimClass(const ACharacter* Character) const;

	/** Tests: the trigger is held here now, and the gun's last answer to it. */
	bool IsTriggerHeld() const { return bTriggerWasDown; }
	EPillboxFireResult GetLastFireResult() const { return LastFireResult; }

	/** Tests: the local gunner's exposure override weight (0..1) and its camera modifier (null when off). */
	float GetExposureWeight() const { return ExposureWeight; }
	const UPillboxExposureModifier* GetExposureModifier() const { return ExposureModifier.Get(); }

protected:

	virtual bool BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const override;
	virtual FVector GetSeatedPawnLocation(const APawn* Pawn) const override;
	virtual bool ServerMoveToExit(APawn* Pawn) override;
	virtual void OnSeatedPoseChanged(APawn* Pawn, bool bSeated) override;

private:

	/** Local gunner: the aim to the turret and the trigger's dry click. */
	void UpdateLocalGunner(float DeltaSeconds);

	bool bTriggerWasDown = false;
	/** This pull of the trigger already gave its dry click (SAFE or locked). */
	bool bDryClickedThisPull = false;
	/** The last LocalTryFire answer while the trigger was held (tests). */
	EPillboxFireResult LastFireResult = EPillboxFireResult::NotGunner;

	/** Server: true only inside ServerSitFromCord (ServerSit's own CanStartUse check takes the man rules then). */
	bool bSittingFromCord = false;

	/** Every machine: the pawns whose capsule this seat shrank. Each tick (and at every sit and stand) the size follows
	 *  the pawn's state as it is here now: shrunk while it is this seat's occupant and not down, otherwise the class's
	 *  own size (crouched when it is crouched: a limp body lies down). EndPlay gives every one back. */
	TArray<TWeakObjectPtr<ACharacter>> ShrunkPawns;

	/** Every machine: the size for Character now (see ShrunkPawns). */
	void ApplyCapsuleFor(ACharacter* Character, bool bShrunk);
	void ReconcileCapsules();
	bool WantsShrunk(const APawn* Pawn) const;

	/** Every machine: the seated pose on Character's body (its anim class saved) or off (the saved class back). */
	void ApplyPoseFor(ACharacter* Character, bool bPosed);
	/** Every machine, each tick: the posed body follows the seat pan and the bubble's yaw. */
	void UpdatePoseTarget(ACharacter* Character) const;
	/** Every machine: a crouched body this seat let go gets the engine's crouch mesh offset back (see the class note). */
	void FixCrouchMeshOffset(ACharacter* Character) const;

	struct FPillboxPosedBody
	{
		TSubclassOf<UAnimInstance> AnimClass;
		uint8 AnimationMode = 0;	// EAnimationMode::Type
	};
	TMap<TWeakObjectPtr<ACharacter>, FPillboxPosedBody> PosedPawns;

	/** Bodies let go while crouched, checked each tick until they stand (a ragdoll may still hold the mesh at the release). */
	TArray<TWeakObjectPtr<ACharacter>> CrouchWatch;

	/** Owning client: the fixed space exposure on the seated player's camera (blends in and out, restored on every way out). */
	void UpdateExposure(float DeltaSeconds);
	void RestoreExposure();
	TWeakObjectPtr<UPillboxExposureModifier> ExposureModifier;
	TWeakObjectPtr<APlayerCameraManager> ExposureCameraManager;
	float ExposureWeight = 0.0f;
};
