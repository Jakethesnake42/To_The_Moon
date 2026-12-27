// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Flight/PilotSeat.h"
#include "PillboxGunnerSeat.generated.h"

class APillboxTurret;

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
 *  Server:  who is seated (APilotSeat's replicated state), the capsule size, the drop-out spot.
 *  Every machine: the capsule size of the seated pawn (from the replicated occupant).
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

protected:

	virtual bool BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const override;
	virtual FVector GetSeatedPawnLocation(const APawn* Pawn) const override;
	virtual bool ServerMoveToExit(APawn* Pawn) override;
	virtual void OnSeatedPoseChanged(APawn* Pawn, bool bSeated) override;

private:

	/** Local gunner: the aim to the turret and the trigger's dry click. */
	void UpdateLocalGunner(float DeltaSeconds);

	bool bTriggerWasDown = false;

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
};
