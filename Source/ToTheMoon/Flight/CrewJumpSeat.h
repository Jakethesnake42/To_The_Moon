// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Flight/PilotSeat.h"
#include "CrewJumpSeat.generated.h"

class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A cockpit crew jump seat (cabin refit, Docs/ShipLayout_Plan.md 19.5; Docs/Art/Brief_CabinRefit.md section 1): a
 *  fold-down seat on bulkhead B's cockpit face, facing the nose, for crew to strap in through evasive flying.
 *
 *  The pilot seat's seat rules (APilotSeat): Use sits you down (held in place, MOVE_None, the camera at the seat's
 *  EyePoint, look +-110 yaw and -45 to +50 pitch), Space or Use gets you up, the server gets you up if you are pushed 60 cm
 *  out of it, drop or are destroyed. One person per seat. You are belted at once: the belt lamp lights and the buckle
 *  clicks. Like the copilot seat it never takes the nav controls, and unlike it there is nothing to press from it: Use
 *  while seated always gets you up (AToTheMoonPlayerController), and the server refuses any other Use target.
 *  Crew only: a passenger is never seated here, and a crew member leading or carrying one is refused with a line.
 *
 *  Anchored: a seated crew member is in an APilotSeat (APilotSeat::FindSeatOccupiedBy, movement mode None), the same as
 *  the pilot and the copilot, so felt motion, rock throws, bank slides and the stage 11 pull leave them be.
 *
 *  Server:  occupancy (APilotSeat's replicated FPilotSeatNetState and watchdog).
 *  Every machine (cosmetic, from the replicated occupant): the pan flips down (0.3 s) while someone sits and folds up when
 *           they stand, the belt lamp (on while occupied), the buckle click, and (Should) the FASTEN lamp following the
 *           cabin seat belt sign (UPassengerManifestComponent::IsSeatBeltSignLit).
 *  Meshes (soft, kit): SM_Cockpit_JumpSeat (the back; sockets SitPoint, EyePoint, UsePoint, Lamp, Fasten, PanHinge,
 *  ExitPoint), SM_Cockpit_JumpSeat_Pan, SM_Cockpit_JumpSeat_Lamp_Off / _On, SM_Cockpit_JumpSeat_Fasten_Off / _On.
 */
UCLASS()
class TOTHEMOON_API ACrewJumpSeat : public APilotSeat
{
	GENERATED_BODY()

public:

	ACrewJumpSeat();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IUseInteractable ----

	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;

	/** Any side: the jump seat Pawn is strapped into, or null (a seated jump-seat crew member reaches nothing). */
	static ACrewJumpSeat* FindJumpSeatOccupiedBy(const APawn* Pawn);

	/** The server's line when a jump-seated crew member tries to Use anything but the seat. */
	static FText GetNoControlsRefusal();

protected:

	virtual void BeginPlay() override;
	virtual bool BuildOwnPanelLines(const APlayerController* PC, TArray<FString>& OutLines, bool& bOutHintAmber, bool bShowKeys) const override;

	/** The fold-down pan on the back's PanHinge socket (no collision: the use zone covers it). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> PanMesh;

	/** The belt lamp (Lamp socket): green while someone is strapped in. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> BeltLampMesh;

	/** The mini FASTEN SEAT BELTS sign (Fasten socket), following the cabin sign. Hidden until its meshes are imported. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<UStaticMeshComponent> FastenMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Art")
	TSoftObjectPtr<UStaticMesh> PanMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Art")
	TSoftObjectPtr<UStaticMesh> BeltLampOffAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Art")
	TSoftObjectPtr<UStaticMesh> BeltLampOnAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Art")
	TSoftObjectPtr<UStaticMesh> FastenOffAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Art")
	TSoftObjectPtr<UStaticMesh> FastenOnAsset;

	/** The pan's pitch about its hinge when folded up (deg; 0 = down, as modelled). Flip the sign if it folds the wrong way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Pan")
	float PanFoldedPitchDeg = 90.0f;

	/** How long the pan takes to flip down or up (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Pan", meta = (ClampMin = "0.01", Units = "Seconds"))
	float PanFlipSeconds = 0.3f;

	/** The buckle click as someone sits (every machine). Default /Game/Audio/SFX/SFX_FuseClick (placeholder: no belt WAV). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat|Sound")
	TObjectPtr<USoundBase> BuckleSound;

private:

	/** Any side: the pan, lamp and sign on their sockets (or the brief's numbers without the back mesh). */
	void PlaceJumpSeatParts();

	/** Any side: the pan toward its target, the lamps, the buckle click once per sit. bSnap: no animation, no sound. */
	void UpdateJumpSeatLook(float DeltaSeconds, bool bSnap);

	/** Any side: 1 = folded up, 0 = down. */
	float PanFold01 = 1.0f;
	bool bShownOccupied = false;
	bool bShownFastenLit = false;
	bool bLookInitialised = false;
};
