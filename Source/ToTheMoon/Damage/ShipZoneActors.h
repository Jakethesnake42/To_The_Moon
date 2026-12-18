// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Damage/ShipDamageZoneActor.h"
#include "ShipZoneActors.generated.h"

class UAudioComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  A wall damage zone: CabinPort, CabinStarboard or CargoHold (Docs/Art/DamageZones_Brief.md section 3). One actor per
 *  zone per level, at the bay's pivot on the wall's inner face line at floor level: the port wall yawed +90 (faces +X
 *  world), the starboard wall -90. Cosmetic, every machine (see AShipDamageZoneActor).
 *
 *  Panel: Intact / Dented / Holed (+ NS_Hiss at Hole) / Patched / Fixed (riveted). Cabins add the dado vent with
 *  NS_Fire_Small while burning, a wall scorch once it has burned and a floor scorch after the fire goes out. The hold on
 *  the cargo level can show a popped tie-down (bUsePoppedTieDown).
 *  F5d: taped (Holed): SM_Zone_WallPanel_Taped and the loose flap (SM_Zone_TapeFlap at its Flap socket) that flutters in
 *  the tape's last seconds while the hiss creeps back. The tie-down (bUsePoppedTieDown, hold only) follows the repair
 *  component's rail flags: popped shows SM_Zone_TieDown_Popped, whose collision turns on with the replicated bRailSolid
 *  (the server's call, once nothing overlaps it; blocks bodies and players, never the Use trace); bolted back shows SM_Zone_TieDown_Bolted (a flat cube placeholder).
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AShipWallZoneActor : public AShipDamageZoneActor
{
	GENERATED_BODY()

public:

	AShipWallZoneActor();

	virtual FTransform GetHoleWorldTransform() const override;

	/** The vent's flames (the Fire socket, 26 cm out). */
	virtual FTransform GetFireWorldTransform() const override;

	/** The panel's PatchSeat socket, else the hole. */
	virtual FTransform GetPatchSeatWorldTransform() const override;

	/** F5.7: this is the hold with a tie-down that can pop (the cargo level). Any side. */
	bool UsesPoppedTieDown() const { return bUsePoppedTieDown && Zone == EShipDamageZone::CargoHold; }

	/** F5.7: where the popped tie-down sits (the D-ring), world. The repair component pops the tie-down point nearest it. */
	FTransform GetTieDownWorldTransform() const { return TieDownRelative * GetActorTransform(); }

	/** F5.7, server (UShipRepairComponent's rail check): the popped tie-down has a mesh and nothing that physically
	 *  collides (crates, players, passengers) overlaps it, so its collision may turn on. Query-only boxes do not count. */
	bool IsPoppedTieDownClear() const;

protected:

	virtual void LoadArt() override;
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) override;
	virtual void AnimateVisual(float DeltaSeconds) override;
	virtual void OnRepairShownChanged(const FTTMZoneRepairShown& Old, const FShipZoneNetState& State) override;
	virtual UNiagaraComponent* GetFireEffect() const override;
	virtual FTransform GetWrenchJobWorldTransform() const override;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> Panel;

	/** F5.5: the tape's loose end. */
	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> TapeFlap;

	/** F5.7: the splice plate over a tie-down bolted back. */
	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> BoltedTieDown;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> DadoVent;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> WallScorch;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> FloorScorch;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(VisibleAnywhere, Category = "Wall Zone")
	TObjectPtr<UStaticMeshComponent> PoppedTieDown;

	/** Stencil on the panel's label corner. Empty = the zone's default (CABIN PORT, CABIN STBD, HOLD). */
	UPROPERTY(EditAnywhere, Category = "Wall Zone")
	FText LabelText;

	/** Cargo level, hold zone: show the popped tie-down while Dented or Holed. */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Tie-down")
	bool bUsePoppedTieDown = false;

	/** Where the popped tie-down sits, relative to this actor: on the floor D-ring, +X along the rail. Default: tie-down L1
	 *  (-80, -650, 35) from the hold pivot (-200, -700, 35) yawed +90. */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Tie-down")
	FTransform TieDownRelative;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelIntactMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelDentedMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelHoledMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelPatchedMesh;

	/** Fixed (the EVA crew riveted a plate on outside). */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelFixedMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> DadoVentMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> WallScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> FloorScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PoppedTieDownMesh;

	/** F5.5: Holed and taped. */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> PanelTapedMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> TapeFlapMesh;

	/** F5.7: bolted back (a flat cube while it is missing). */
	UPROPERTY(EditAnywhere, Category = "Wall Zone|Art")
	TSoftObjectPtr<UStaticMesh> BoltedTieDownMesh;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> HissSystem;

	UPROPERTY(EditAnywhere, Category = "Wall Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> FireSystem;

private:

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> PanelMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> HissFx;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FireFx;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> TapedPanel;

	/** Every machine: the popped tie-down's collision is on (it follows the replicated bRailSolid, decided by the server). */
	bool bTieDownCollisionOn = false;

	/** Every machine: the popped tie-down's collision on or off (on: blocks bodies and players, ignores the Use trace). */
	void SetTieDownCollision(bool bOn);
};

/**
 *  The engine bay zone (Docs/Art/DamageZones_Brief.md section 4): a service panel on the aft bulkhead's inner face at
 *  (+150, -415, 35), facing the nose, with a junction box. Cosmetic, every machine.
 *  Intact: door shut. Dented: door ajar 30, sparks slow, small scorch above the box. Holed (Broken): door open 70, fuse
 *  popped, sparks fast, smoke wisp, full scorch. Patched (F3 call): door ajar, fuse seated, no sparks. Fixed: shut, the
 *  scorches stay for the mission. On fire: NS_Fire_Small at the panel's Fire socket, vent scorch, floor scorch after.
 *  F5d: the Use box covers the junction box (F5.6); the fuse reseated (wrench) shows seated with the sparks and smoke off,
 *  the door still open until "Shut the box". PlayBoxSmack: the thud and shake, the zap (NS_Zap toward the smacker).
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AShipEngineBayZoneActor : public AShipDamageZoneActor
{
	GENERATED_BODY()

public:

	AShipEngineBayZoneActor();

	/** The junction box's Sparks socket (where F5's wrench job and the hit burst happen). */
	virtual FTransform GetHoleWorldTransform() const override;

	/** The panel's Fire socket. */
	virtual FTransform GetFireWorldTransform() const override;

	/** Every machine (UShipRepairComponent's multicast): a smack on the box. bWorked: the fuse jumps home (the state
	 *  change shows it); bDented: just the bonk; else a ZAP toward Smacker. */
	void PlayBoxSmack(bool bWorked, bool bDented, const APawn* Smacker);

protected:

	virtual UNiagaraComponent* GetFireEffect() const override;
	virtual void LoadArt() override;
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) override;
	virtual void AnimateVisual(float DeltaSeconds) override;
	virtual void OnRepairShownChanged(const FTTMZoneRepairShown& Old, const FShipZoneNetState& State) override;

	/** The Use box: the junction box's bounds (a few cm bigger), not a thin slab over a hole. */
	virtual FTransform GetUseBoxWorldTransform(FVector& OutExtent) const override;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> JunctionBody;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> JunctionDoor;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> Fuse;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> BoxScorch;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> VentScorch;

	UPROPERTY(VisibleAnywhere, Category = "Engine Bay")
	TObjectPtr<UStaticMeshComponent> FloorScorch;

	/** Door angles (UE yaw about the Door socket's +Z; + opens). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float DoorAjarYawDeg = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float DoorOpenYawDeg = 70.0f;

	/** The door swings to its new angle with this time constant (s). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning", meta = (ClampMin = "0.0"))
	float DoorResponseSeconds = 0.08f;

	/** Popped fuse: out along the seat's +Z, then tilted. */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float FusePopOutCm = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float FusePopTiltDeg = 20.0f;

	/** Box scorch scale while only sparking (dented) and once broken. */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float BoxScorchSmallScale = 0.5f;

	/** NS_Sparks' "User.Rate" for slow (dented) and fast (broken). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float SparksRateSlow = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float SparksRateFast = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> PanelMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> JunctionBodyMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> JunctionDoorMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> FuseMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> WallScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Art")
	TSoftObjectPtr<UStaticMesh> FloorScorchMesh;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Effects")
	TSoftObjectPtr<UNiagaraSystem> SparksSystem;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Effects")
	TSoftObjectPtr<UNiagaraSystem> SmokeSystem;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Effects")
	TSoftObjectPtr<UNiagaraSystem> FireSystem;

	/** F5.6: the zap (one shot at the Sparks socket; "User.Target" = the smacker's chest). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Effects")
	TSoftObjectPtr<UNiagaraSystem> ZapSystem;

	/** Every smack shakes the box this much (cm) for this long (s). */
	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float SmackShakeCm = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Engine Bay|Tuning")
	float SmackShakeSeconds = 0.2f;

private:

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SparksFx;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SmokeFx;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FireFx;

	/** The box's sparking buzz while it sparks (SFX_BoxSparks). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BoxSparksLoop;

	float DoorTargetYaw = 0.0f;
	float DoorYaw = 0.0f;

	/** The box shake left (s); the state last shown (the door slam on Holed -> Patched). */
	float ShakeLeft = 0.0f;
	EShipZoneState LastBoxState = EShipZoneState::Intact;
	bool bLastBoxStateKnown = false;
};

/**
 *  The nose zone (Docs/Art/DamageZones_Brief.md section 5): overlays on the windshield. Place it on FD_NoseBulkhead's
 *  Glass socket (MountActor + MountSocket "Glass", then Snap To Mount). Cosmetic, every machine.
 *  Dented: cracked. Holed: shattered + a small NS_Hiss. Patched: patched. Fixed: clean glass. Junk (any state): the tray,
 *  the tape and the foil, one by one from the replicated junk mask.
 *  F5.5 taped: SM_Zone_Windshield_Taped in place of the shattered overlay (while it is missing: the shattered overlay
 *  and a flat cube of tape over the hole) and the loose flap at its Flap socket.
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AShipNoseZoneActor : public AShipDamageZoneActor
{
	GENERATED_BODY()

public:

	AShipNoseZoneActor();

	virtual FTransform GetHoleWorldTransform() const override;

	/** The shattered overlay's PatchSeat socket, else the hole. */
	virtual FTransform GetPatchSeatWorldTransform() const override;

	/** F6b: the junk piece's mesh for a JunkMask bit (1 tray, 2 tape, 4 foil), or null. Any side. physics-netcode's
	 *  tumble starts from it; the scraper aims at its ScrapePoint. */
	UStaticMeshComponent* GetJunkComponent(uint8 JunkBit) const;

	/** F6b: where the scraper works on a piece (its ScrapePoint socket, else the mesh's bounds centre). */
	FVector GetJunkScrapeWorldLocation(uint8 JunkBit) const;

protected:

	virtual void BeginPlay() override;
	virtual void LoadArt() override;
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) override;
	virtual void AnimateVisual(float DeltaSeconds) override;

	/** F6b: each piece tips off the glass about its PeelEdge socket by the replicated scraper strokes (every machine). */
	void AnimateJunkPeel();

	/** F7a: each piece on its replicated spot (FShipZoneNetState::JunkSpots): the pilot's front pane, then the pilot's side
	 *  pane; the copilot's pane stays clear. Every machine, game worlds only. */
	void PlaceJunkSpots(const FShipZoneNetState& State);

	/** The pieces' built poses (relative), once. */
	void CaptureJunkHome();

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> Cracked;

	/** F5.5: the shattered pane taped over. */
	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> Taped;

	/** F5.5: the placeholder tape (a flat cube over the hole) while SM_Zone_Windshield_Taped is missing. */
	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> TapeCover;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> TapeFlap;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> Shattered;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> Patched;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> JunkTray;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> JunkTape;

	UPROPERTY(VisibleAnywhere, Category = "Nose Zone")
	TObjectPtr<UStaticMeshComponent> JunkFoil;

	/** NS_Hiss is the wall's size; the windshield's is smaller. */
	UPROPERTY(EditAnywhere, Category = "Nose Zone|Effects")
	float HissScale = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> CrackedMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> ShatteredMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> PatchedMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> TapedMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> TapeFlapMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> JunkTrayMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> JunkTapeMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Art")
	TSoftObjectPtr<UStaticMesh> JunkFoilMesh;

	UPROPERTY(EditAnywhere, Category = "Nose Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> HissSystem;

private:

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> HissFx;

	/** F6b: each junk piece's rest pose (relative) and the lift shown (degrees). */
	FTransform JunkRest[3];
	float JunkLiftShown[3] = { 0.0f, 0.0f, 0.0f };
	bool bJunkRestCaptured = false;

	/** F7a: each piece's built pose (relative) and the spot it is shown on (INDEX_NONE: not placed yet). */
	FTransform JunkHome[3];
	int32 JunkSpotShown[3] = { INDEX_NONE, INDEX_NONE, INDEX_NONE };
	bool bJunkHomeCaptured = false;
};

/**
 *  F6b: the zone actor for a part with no inside art: ThrusterLeft, ThrusterRight, Antenna (the hull status board lamp is
 *  their only inside look). It exists for its outside job point: place it anywhere and set OuterJobMountActor /
 *  OuterJobMountSocket (the pod's JobPoint, the mast's DishSeat), or move OuterJob onto the spot by hand.
 */
UCLASS(Blueprintable)
class TOTHEMOON_API AShipPartZoneActor : public AShipDamageZoneActor
{
	GENERATED_BODY()

public:

	AShipPartZoneActor();

	/** No inside hole: the job point stands in for every hit and leak transform. */
	virtual FTransform GetHoleWorldTransform() const override { return GetOuterJobWorldTransform(); }
};
