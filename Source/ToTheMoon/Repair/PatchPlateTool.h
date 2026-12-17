// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairTool.h"
#include "Cargo/UseInteractable.h"
#include "PatchPlateTool.generated.h"

class APlayerController;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMeshComponent;

/**
 *  A patch plate (Docs/ShipFlightDamage_Plan.md F5.4): 4 kg, 60 x 60 x 1.2 cm, carried face out where you look.
 *
 *  Seat (server, UShipRepairComponent's tick): a plate that is not secured, held or loose, whose centre comes within
 *  SeatDistanceCm (40) of a Holed hull zone's hole point, facing the wall within SeatAngleDeg (30), clunks onto the hole:
 *  SeatOnHole. It is then locked there (out of the carrier's hands) and stops the leak. Refused while the zone burns
 *  ("Too hot!"), after the bill froze, or when the hole already has a plate.
 *  Held square or stuck: anyone (not holding the welder) holds Use on the seated plate, "Hold it square": while at least
 *  one does, the plate is Held (square, the 10 s weld); otherwise Stuck (crooked on its magnets, the 20 s weld).
 *  physics-netcode may later make a kept grab hold it square instead (SetGrabHoldsSquare is the hook; see the plan's
 *  F5a API notes).
 *  Weld: the crew member holding the welder holds Use on the seated plate (continuous, within WeldReachCm): the zone's
 *  weld progress rises (UShipRepairComponent). At 100 % the plate is used up and the zone goes Patched.
 *  KnockOff (server): unlocked and kicked off the wall (a new hit on the zone, or a felt kick on a stuck plate under 50 %).
 *  Every machine: the bead (12 lumps, one every 8 %) from the zone's replicated weld progress. F5 art: SM_Tool_PatchPlate
 *  (pivot = the seat point, the back centre on the pucks' plane, +X out of the front) seats with its pivot exactly on the
 *  zone's PatchSeat socket; the bead is the 12 runs SM_Tool_PatchPlate_Bead_01..12 at the plate's pivot, NS_WeldArc at
 *  the next run's Bead_n socket while welding. Without the art: the placeholder cube, its sphere lumps and offsets.
 */
UCLASS()
class TOTHEMOON_API APatchPlateTool : public ARepairTool, public IUseInteractable
{
	GENERATED_BODY()

public:

	APatchPlateTool();

	// IUseInteractable (the seated plate: hold it square, or weld it)
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool IsContinuousHold() const override { return true; }
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override {}
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual float GetUseProgressFor(const APlayerController* User) const override;

	/** Any side: seated on a hole (replicated). */
	UFUNCTION(BlueprintPure, Category = "Patch Plate")
	bool IsSeated() const { return SeatedZone != EShipDamageZone::Count; }

	/** Any side: the zone it is seated on (Count = none). */
	EShipDamageZone GetSeatedZone() const { return SeatedZone; }

	/** Any side: someone holds it square right now (replicated). */
	UFUNCTION(BlueprintPure, Category = "Patch Plate")
	bool IsHeldSquare() const { return bHeldSquare; }

	// ---- Server (UShipRepairComponent and physics-netcode) ----

	/** Server: clunk onto Zone's hole at HoleTransform (+X out of the wall), crooked by TiltDeg unless held square. */
	void SeatOnHole(EShipDamageZone Zone, const FTransform& HoleTransform, float TiltDeg);

	/** Server: off the wall: unlocked and pushed off with DeltaVelocityCmS (zero = a default push away from the wall). */
	void KnockOff(const FVector& DeltaVelocityCmS, const TCHAR* Why);

	/** Server: the plate was welded on (used up, hidden; MissionStart brings it back). */
	void ConsumeByWeld();

	/** Server (F5.4 Should): the welded patch popped (a hit took the zone from Patched back to Holed): the plate is back,
	 *  clanging off the wall at HoleTransform, and can be used again. */
	void PopOffWeldedPatch(const FTransform& HoleTransform);

	/** Server (physics-netcode hook): a grab kept on the seated plate holds it square, like a Use hold does. */
	void SetGrabHoldsSquare(bool bHolding);

	/** Server: the world transform the plate sits at on the hole (square or crooked). */
	FTransform ComputeSeatTransform(const FTransform& HoleTransform, float TiltDeg) const;

	/** Server: seat test for this plate against HoleTransform (distance and facing, from the tuning). */
	bool IsInSeatCone(const FTransform& HoleTransform, float MaxDistanceCm, float MaxAngleDeg) const;

	/** Server: seconds before a knocked-off plate may seat again (so a kick is a pop, not a rattle). */
	bool CanSeatNow(double Now) const { return Now >= NoSeatUntil; }

	/** Players welding this plate right now (server). */
	int32 GetNumWelders() const { return Welders.Num(); }
	const TSet<TWeakObjectPtr<APlayerController>>& GetWelders() const { return Welders; }

	/** Half the plate's thickness (cm): how far its centre sits off the wall. */
	float GetHalfThicknessCm() const;

	virtual void ReturnHome(const TCHAR* Why) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnToolArtApplied() override;

	/** Every machine: NS_WeldArc at the next bead run while the zone is being welded. */
	void UpdateWeldArc(bool bWelding, int32 RunsShown);

	/** The arc at the bead (NS_WeldArc). */
	UPROPERTY(EditAnywhere, Category = "Patch Plate")
	TSoftObjectPtr<UNiagaraSystem> WeldArcSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> WeldArcFx;

	int32 WeldArcRun = -1;

	/** Server: re-lock at the square or crooked transform after the hold-square count changed. */
	void RefreshSquare();

	/** Any side: the user's pawn holds the welder. */
	static bool UserHoldsWelder(const APlayerController* User);

	/** Any side: eyes of User's pawn to the plate (cm), or a big number. */
	float GetUserDistanceCm(const APlayerController* User) const;

	UFUNCTION()
	void OnRep_Seat();

	/** The weld bead: 12 lumps round the edge, shown from the zone's weld progress (every machine). */
	UPROPERTY(VisibleAnywhere, Category = "Patch Plate")
	TArray<TObjectPtr<UStaticMeshComponent>> BeadLumps;

	UPROPERTY(EditDefaultsOnly, Category = "Patch Plate", meta = (ClampMin = "1", ClampMax = "32"))
	int32 NumBeadLumps = 12;

	/** After a knock-off the plate cannot seat again for this long (s). */
	UPROPERTY(EditAnywhere, Category = "Patch Plate", meta = (ClampMin = "0", Units = "Seconds"))
	float ReseatDelaySeconds = 1.0f;

	/** The zone it sits on (Count = none). */
	UPROPERTY(ReplicatedUsing = OnRep_Seat)
	EShipDamageZone SeatedZone = EShipDamageZone::Count;

	UPROPERTY(ReplicatedUsing = OnRep_Seat)
	bool bHeldSquare = false;

	/** Server: the hole and the crooked angle it was seated at. */
	FTransform SeatHole = FTransform::Identity;
	float SeatTiltDeg = 0.0f;
	double NoSeatUntil = 0.0;

	/** Server: who holds it square by Use, who welds it. */
	TSet<TWeakObjectPtr<APlayerController>> SquareHolders;
	TSet<TWeakObjectPtr<APlayerController>> Welders;
	bool bGrabHoldsSquare = false;

	/** Every machine: lumps shown. */
	int32 ShownBeadLumps = -1;
};
