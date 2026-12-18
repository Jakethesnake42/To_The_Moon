// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Damage/ShipDamageTypes.h"
#include "Cargo/UseInteractable.h"
#include "ShipDamageZoneActor.generated.h"

class AEvaOuterJobPoint;
class APawn;
class UAudioComponent;
class UBoxComponent;

class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  Base of the actors that show one damage zone in the cabin (Docs/Art/DamageZones_Brief.md section 8, "State map").
 *  Place one per zone in each level (wall zones: AShipWallZoneActor; engine bay: AShipEngineBayZoneActor; nose:
 *  AShipNoseZoneActor). Thrusters and the antenna have no inside art in F3: only their board lamp.
 *
 *  Not replicated, purely cosmetic: every machine reads UShipDamageComponent's replicated zone state each frame and swaps
 *  meshes and effects locally (the server owns the state). Late joiners draw the same thing from the same struct. A hit
 *  (HitSerial change) plays NS_HitBurst at the zone's hole point on every machine.
 *
 *  Art loads through soft defaults that tolerate missing assets (the FlightDeckAssets pattern): meshes under
 *  /Game/Art/FirstPlayable/Meshes, Niagara systems under /Game/Art/FirstPlayable/FX. A missing system is skipped quietly.
 */
/** F5d: the repair state a zone actor shows (every machine, from UShipRepairComponent's replicated zone state). */
struct FTTMZoneRepairShown
{
	bool bTaped = false;
	/** Taped, in its last seconds (the flap flutters, the hiss creeps back). */
	bool bTapeFlutter = false;
	/** Engine bay: the fuse is back in (sparks off), the door still open. */
	bool bFuseIn = false;
	/** Hold: the tie-down rail popped / bolted back. */
	bool bRailPopped = false;
	bool bRailBolted = false;
	/** Hold: the popped tie-down's collision is on (the server's call, replicated). */
	bool bRailSolid = false;
	/** F5 art pass: a plate on the hole (unwelded) and how it sits (EPatchPlateSeat), the weld and pop serials. */
	bool bPlateSeated = false;
	uint8 PlateSeat = 0;
	uint8 WeldDoneSerial = 0;
	uint8 PlatePopSerial = 0;
	/** NS_Hiss "User.Mode": 0 off, 1 the leak, 2 the edge whistle (plugged, a seated plate, the tape's last seconds). */
	uint8 HissMode = 0;

	bool operator==(const FTTMZoneRepairShown& Other) const
	{
		return bTaped == Other.bTaped && bTapeFlutter == Other.bTapeFlutter && bFuseIn == Other.bFuseIn
			&& bRailPopped == Other.bRailPopped && bRailBolted == Other.bRailBolted && bRailSolid == Other.bRailSolid
			&& bPlateSeated == Other.bPlateSeated && PlateSeat == Other.PlateSeat && WeldDoneSerial == Other.WeldDoneSerial
			&& PlatePopSerial == Other.PlatePopSerial && HissMode == Other.HissMode;
	}
	bool operator!=(const FTTMZoneRepairShown& Other) const { return !(*this == Other); }
};

/** F5d: what Use on a zone's Use box does (the hole: tape; the engine bay's junction box: reseat, shut, smack). */
enum class ETTMZoneUseAction : uint8
{
	None,
	Tape,
	BoxReseat,
	BoxShut,
	BoxSmack
};

UCLASS(Abstract)
class TOTHEMOON_API AShipDamageZoneActor : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AShipDamageZoneActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Damage Zone")
	EShipDamageZone GetZone() const { return Zone; }

	/** World transform of the zone's hole / hit point, +X out of the surface into the cabin. Any side. For F4 hits, the F5
	 *  air-leak draft and the patch plate. */
	UFUNCTION(BlueprintPure, Category = "Damage Zone")
	virtual FTransform GetHoleWorldTransform() const;

	/** World transform of the base of the zone's fire (where the flames sit; F5's extinguisher aims at it). Any side.
	 *  The hole transform for zones that cannot burn. */
	virtual FTransform GetFireWorldTransform() const { return GetHoleWorldTransform(); }

	/** F5.4: where a patch plate seats (the panel's "PatchSeat" socket: the baked patch's own pose, +X out into the
	 *  cabin), or the hole transform while the mesh has none. Any side. */
	virtual FTransform GetPatchSeatWorldTransform() const { return GetHoleWorldTransform(); }

	/** The placed zone actor for Zone in this world, or null. Any side. */
	static AShipDamageZoneActor* FindZoneActor(const UObject* WorldContextObject, EShipDamageZone InZone);

	/** F6b: the outside job point (the OuterJob component), +X out of the hull, +Z up along the surface. The twin of
	 *  GetHoleWorldTransform for the spacewalker. Any side. */
	UFUNCTION(BlueprintPure, Category = "Damage Zone|Outer Job")
	FTransform GetOuterJobWorldTransform() const;

	/** F6b: this zone has an outside job point (false: no job point is spawned). */
	bool HasOuterJob() const { return bHasOuterJob; }

	/** The job point's Use box half size: OuterUseExtent, or the zone's default when that is zero. */
	FVector GetOuterUseExtent() const;

	/** The actor OuterJob is mounted on (the hull, the nose cone, a thruster pod, the antenna mast), or null. */
	AActor* GetOuterJobMountActor() const { return OuterJobMountActor; }

	/** F6b: the job point the server spawned here (clients: once replicated, through UEvaJobComponent::FindJobPoint). */
	AEvaOuterJobPoint* GetOuterJobPoint() const { return OuterJobPoint.Get(); }

	/** Editor (and BeginPlay): moves OuterJob onto OuterJobMountActor's OuterJobMountSocket on the exterior mesh. */
	UFUNCTION(CallInEditor, Category = "Damage Zone|Outer Job")
	void SnapOuterJobToMount();

	// IUseInteractable (F5.3): the open hole of a nose, cabin or hold zone says what it needs. The plate seats itself and
	// the weld targets the seated plate, so Use on the bare hole explains ("Hold a patch plate over the hole first"),
	// except with the tape: hold Use 3 s to tape it (F5.5). The engine bay's box is the junction box (F5.6): the wrench
	// reseats the fuse (3 s), then Shut the box; anything else smacks it. The action is locked for the hold (server).
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** Any side: what Use on this zone's Use box does for User now (not the locked one). */
	ETTMZoneUseAction GetUseActionFor(const APlayerController* User) const;

	/** Editor: moves this actor onto MountActor's MountSocket (the nose overlays sit on the bulkhead's Glass socket). */
	UFUNCTION(CallInEditor, Category = "Damage Zone|Mount")
	void SnapToMount();

protected:

	virtual void BeginPlay() override;

	/** Loads the meshes onto the components and puts children on their sockets (OnConstruction and BeginPlay). */
	virtual void LoadArt() {}

	/** Shows State: meshes, overlays, effects. Every machine, local only. bInstant = no easing (first show, editor). */
	virtual void ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant) {}

	/** Per-frame cosmetic easing (doors). */
	virtual void AnimateVisual(float DeltaSeconds) {}

	/** F5c: air is going out of this zone's hole now (UAirLeakComponent::IsZoneLeaking: Holed, not sealed, not plugged,
	 *  not docked). The hiss reads it; ApplyZoneVisual runs again when it changes. Every machine. */
	bool IsHoleLeakShown() const { return bLeakShown; }

	/** Where NS_HitBurst plays on a hit. */
	virtual FTransform GetHitBurstWorldTransform() const { return GetHoleWorldTransform(); }

	/** F5d: the repair state shown now (ApplyZoneVisual reads it; it runs again when it changes). */
	const FTTMZoneRepairShown& GetRepairShown() const { return RepairShown; }

	/** F5d: the repair state changed after the first look (one-shot sounds and effects; the base plays the tape peel,
	 *  the plate's clunk, clack and pop, and the weld's KA-CLANK). */
	virtual void OnRepairShownChanged(const FTTMZoneRepairShown& Old, const FShipZoneNetState& State);

	// ---- F5 art pass: sounds and effect parameters (every machine, local, from replicated state) ----

	/** Sets NS_Hiss "User.Mode" (GetRepairShown().HissMode). Subclasses show the hiss while the mode is not 0. */
	static void ApplyHissMode(UNiagaraComponent* Hiss, int32 Mode);

	/** NS_Fire_Small "User.Size" now: the spread clock's third (0.75 / 1.0 / 1.3) shrunk by the foam (x (1 - 0.7 foam),
	 *  never under 0.3). */
	float GetFireSizeShown() const { return FireSizeShown; }

	/** The zone's fire effect (the base drives its User.Size every tick), or null. */
	virtual UNiagaraComponent* GetFireEffect() const { return nullptr; }

	/** Where the wrench job's ratchet plays (the hold: the popped tie-down; the engine bay: the junction box). */
	virtual FTransform GetWrenchJobWorldTransform() const { return GetHoleWorldTransform(); }

	/** Every machine, every tick: the loops (leak hiss, plug and cork whistles, tape flutter, ratchet, fire crackle), the
	 *  one-shots (the leak burst, lost overboard, cork thwump and pop, tape rips, fire whoomph, steam) and the fire size. */
	void UpdateZoneSounds(const FShipZoneNetState& State);

	/** Where the Use box sits and its half size (the hole: 3 cm in front of it, 70 x 70 cm). */
	virtual FTransform GetUseBoxWorldTransform(FVector& OutExtent) const;

	/** F5.5: places Flap on Parent's "Flap" socket (hidden when Parent has none and no placeholder tape is shown) and
	 *  remembers its rest pose; AnimateTapeFlap lifts it 20 degrees, fluttering 15-55 in the tape's last seconds. */
	void PlaceTapeFlap(UStaticMeshComponent* Flap, UStaticMeshComponent* Parent, bool bShow, bool bPlaceholder, const FTransform& Fallback);
	void AnimateTapeFlap(UStaticMeshComponent* Flap, float DeltaSeconds);

	// ---- Helpers ----

	/** A Niagara system if its package exists, else null without a warning. */
	static UNiagaraSystem* LoadSystemIfPresent(const TSoftObjectPtr<UNiagaraSystem>& System);

	/** "/Game/Art/FirstPlayable/FX/<Name>.<Name>". */
	static FSoftObjectPath KitFxPath(const TCHAR* Name);

	/**
	 *  Starts or stops a looping effect kept in Slot, attached to Parent at Socket (or at Fallback relative to Parent when
	 *  the socket is missing), offset by Offset in the socket frame. Game worlds only; a missing system does nothing.
	 */
	UNiagaraComponent* SetEffect(TObjectPtr<UNiagaraComponent>& Slot, const TSoftObjectPtr<UNiagaraSystem>& System,
		UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset, bool bActive);

	/** Attaches Child to Parent's Socket with Offset, or to Parent at Offset * Fallback when the socket is missing. */
	static void AttachToSocketOr(USceneComponent* Child, UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset = FTransform::Identity);

	/** World transform of Parent's Socket, or Fallback relative to Parent. */
	static FTransform GetSocketOr(const UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback);

	/** Shows Mesh on Component (hidden when Mesh is null or bShow is false). */
	static void ShowMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh, bool bShow = true);

	/** A static mesh part with no collision that never affects navigation. */
	UStaticMeshComponent* MakeVisualPart(const TCHAR* Name, USceneComponent* Parent);

	/** True in PIE and game, false in the editor's level viewport (no effects spawned there). */
	bool IsGameWorldActor() const;

	/** One-shot: SFX_<Name> from /Game/Audio/SFX at At, if it exists (game worlds, not a dedicated server). */
	void PlayKitSound(const TCHAR* Name, const FVector& At) const;

	/** One-shot: System at At, if it exists (game worlds). */
	UNiagaraComponent* SpawnKitFxOnce(const TSoftObjectPtr<UNiagaraSystem>& System, const FTransform& At) const;

	/** "/Game/Art/FirstPlayable/Meshes/<Name>" if it is imported, else null (the BasicShapes fallbacks take over). */
	static UStaticMesh* LoadKitMeshIfPresent(const TCHAR* Name);

	/** /Engine/BasicShapes/Cube: the placeholder for tape, flaps and the bolted rail while their meshes are missing. */
	UPROPERTY()
	TObjectPtr<UStaticMesh> PlaceholderCube;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage Zone")
	TObjectPtr<USceneComponent> Root;

	/** F5.3: a thin Use target over the hole (Visibility only), on while the zone is Holed with no plate seated on it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage Zone")
	TObjectPtr<UBoxComponent> HoleUseBox;

	/** Which zone this actor shows. Set it on every placed actor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Zone")
	EShipDamageZone Zone = EShipDamageZone::CabinPort;

	/** Editor placement helper: the actor whose mesh carries MountSocket (e.g. FD_NoseBulkhead). */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Mount")
	TObjectPtr<AActor> MountActor;

	UPROPERTY(EditAnywhere, Category = "Damage Zone|Mount")
	FName MountSocket;

	// ---- F6b: the outside job (Docs/EVA_Plan.md "The outside jobs (F6b)") ----

	/** Where the outside job is: on the zone's exterior socket (Zone_<Id>_Out on the hull, the pod's JobPoint, the nose
	 *  cone's JobPoint, the mast's DishSeat). +X out of the hull. Move it in the editor, or set the mount and snap. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage Zone|Outer Job")
	TObjectPtr<USceneComponent> OuterJob;

	/** The exterior mesh actor carrying the job socket (ShipExt, a pod, the nose cone, the mast). Empty: OuterJob stays
	 *  where it was placed. */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Outer Job")
	TObjectPtr<AActor> OuterJobMountActor;

	UPROPERTY(EditAnywhere, Category = "Damage Zone|Outer Job")
	FName OuterJobMountSocket;

	/** The kit's job sockets have +Z out of the surface: OuterJob's +X is put on the socket's +Z. Off: the socket's +X. */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Outer Job")
	bool bOuterJobSocketZOut = true;

	/** Half size of the job point's Use box (cm, in OuterJob's frame; +X out of the hull). Zero: the zone's default
	 *  (GetOuterUseExtent: hull 30x60x60, nose 30x125x60 for the junk tray, thrusters 60x110x110 so the pry starts
	 *  from the edge-drop rail, antenna 40x60x60). The 1.5 m job reach is checked on top of this box. */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Outer Job")
	FVector OuterUseExtent = FVector::ZeroVector;

	/** False: no outside job point here (a zone actor that is only an inside look). */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Outer Job")
	bool bHasOuterJob = true;

	/** F6b outside look at Fixed: SM_ZoneOut_RivetedPlate (riveted) or SM_ZoneOut_BangedOut (banged out) at OuterJob. */
	UPROPERTY(VisibleAnywhere, Category = "Damage Zone|Outer Job")
	TObjectPtr<UStaticMeshComponent> OuterFixMark;

	UPROPERTY(EditAnywhere, Category = "Damage Zone|Outer Job")
	TSoftObjectPtr<UStaticMesh> OuterRivetedMesh;

	UPROPERTY(EditAnywhere, Category = "Damage Zone|Outer Job")
	TSoftObjectPtr<UStaticMesh> OuterBangedOutMesh;

	/** Every machine: the outside fix mark from the zone state (base Tick, after ApplyZoneVisual). */
	void ApplyOuterVisual(const FShipZoneNetState& State);

	/** One-shot burst on every hit (Should in the brief; skipped while it does not exist). */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> HitBurstSystem;

	/** F5.5: the tape strips sucked out of the hole when it peels. */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> TapePeelSystem;

	/** F5 art pass: the weld done ring (at the hole), the steam of a fire put out (at the fire, world up). */
	UPROPERTY(EditAnywhere, Category = "Damage Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> WeldDoneSystem;

	UPROPERTY(EditAnywhere, Category = "Damage Zone|Effects")
	TSoftObjectPtr<UNiagaraSystem> SteamSystem;

private:

	/** What is shown now. */
	FShipZoneNetState Applied;
	bool bApplied = false;
	bool bSeenHitSerial = false;
	uint8 SeenHitSerial = 0;

	/** Server: the spawned outside job point. */
	TWeakObjectPtr<AEvaOuterJobPoint> OuterJobPoint;

	/** Server (BeginPlay): spawns the outside job point at OuterJob. */
	void SpawnOuterJobPoint();

	/** Every machine: the hole's Use box follows the zone and repair state. */
	void UpdateHoleUseBox();
	bool bHoleUseBoxOn = false;

	/** Every machine: the repair state shown (F5d). */
	FTTMZoneRepairShown RepairShown;

	/** Server: the action each player's Use hold started with (the hold time and the job must not change mid-hold). */
	TMap<TWeakObjectPtr<const APlayerController>, ETTMZoneUseAction> LockedUseAction;

	/** Every machine: the tape flap's rest pose and flutter clock. */
	FTransform FlapRestRelative = FTransform::Identity;
	float FlapClock = 0.0f;

	/** Every machine: the leak as last shown (IsHoleLeakShown). Starts true so a Holed zone hisses before the leak
	 *  component has replicated. */
	bool bLeakShown = true;

	/** Every machine (F5 art pass): the loops, and what the one-shots last saw (seeded on the first look). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LeakLoop;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WhistleLoop;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> CorkLoop;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> FlutterLoop;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RatchetLoop;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> FireLoop;

	bool bSoundsSeeded = false;
	double SoundSeenBurstTime = -1.0;
	bool bSoundSeenFire = false;
	uint8 SoundSeenFireStep = 0;
	uint8 SoundSeenLossSerial = 0;
	bool bSoundSeenCork = false;
	double NextTapeRipTime = 0.0;
	float FireSizeShown = 1.0f;
	float FireSizeApplied = -1.0f;
};
