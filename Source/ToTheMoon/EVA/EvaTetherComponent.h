// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "UObject/SoftObjectPtr.h"
#include "EvaTetherComponent.generated.h"

class ACharacter;
class AEvaTetherReel;
class UCameraComponent;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UNiagaraSystem;
class UStaticMesh;
class UStaticMeshComponent;
class UWorld;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnEvaArrivalSetDown, ACharacter* /*Character*/);

/** A one-shot sound the EVA move raises (Art/Audio/README.md, the F6a rows). The puffs go through NotifyMovePuff. */
enum class ETTMEvaMoveSound : uint8
{
	RailGrab,
	GripBreak,
	HullBump,
	TetherTwang,
	Count
};

/**
 *  The tether's path (Docs/EVA_Plan.md "The tether"): from the reel's D-ring (in the airlock room) to the pawn, through
 *  the outer hatch's centre while the pawn is in front of the hatch plane, so a line never cuts through the hull at the
 *  hatch. Out of the door it runs straight aft to the aft face's outside (the door's mouth) before it turns. A pawn
 *  outside the ship (an EVA mode, bOutside) forward of the aft face (on the flanks, the crown, under the belly, along the
 *  cone) has the line wrapped round the hull: across the aft face to its edge, then along the outside of the hull's
 *  section (FEvaPhysicsTuning "Hull wrap": a prism that narrows along the nose cone), bending at each edge of the section
 *  it crosses, over the tail fin's rim if it would cut it. A pawn inside the section (the doorway itself) runs straight
 *  to the D-ring.
 *  Not a rope: a maximum length along this path. Any side, deterministic (level data and config only); the movement passes
 *  its own mode, so owner and server agree.
 */
struct FTTMEvaTetherPath
{
	/** How the line runs to a pawn. */
	enum class ERoute : uint8
	{
		/** Straight from the D-ring (inside the ship). */
		Direct,
		/** Out through the hatch centre and the door's mouth (aft of the hatch plane). */
		Door,
		/** Through the door, across the aft face and round the hull. */
		Wrapped
	};

	/** One station of the section's taper along the cone (hatch frame): Fwd cm forward of the hatch plane; the section's X
	 *  scale, its Y scale, and its bottom (Y, cm from the hatch centre). */
	struct FTaper
	{
		float Fwd = 0.0f;
		float Kx = 1.0f;
		float Ky = 1.0f;
		float Bottom = 0.0f;
	};

	FVector DRing = FVector::ZeroVector;
	FVector Hatch = FVector::ZeroVector;
	FVector HatchNormal = FVector::ZeroVector;
	bool bHasHatch = false;
	/** The pawn is outside the ship (EVA rail or float): forward of the aft face, the line wraps round the hull. */
	bool bOutside = false;
	/** D-ring to hatch centre (cm). */
	float InsideLegCm = 0.0f;
	/** FEvaPhysicsTuning::HatchWrapRadiusCm and HatchReelClearCm, taken in Make. */
	float WrapRadiusCm = 100.0f;
	float ReelClearCm = 60.0f;

	/** The hull's outside section in the hatch frame (X along HullRight, Y along HullUp, cm from the hatch centre),
	 *  convex, counter-clockwise, skin standoff included; built in Make. Its perimeter at each corner (Perimeter[0] = 0). */
	TArray<FVector2D, TInlineAllocator<16>> Section;
	TArray<float, TInlineAllocator<17>> Perimeter;
	FVector HullRight = FVector::RightVector;
	FVector HullUp = FVector::UpVector;
	/** How far forward of the hatch plane the section is the real hull (cm; the cone starts there). */
	float PrismLengthCm = 2050.0f;
	/** The door's mouth and the aft-face leg: this far aft of the hatch plane (cm; the aft skin plus the standoff). */
	float AftOffsetCm = 23.0f;
	/** The section's taper along the cone (first entry: the prism's end, unscaled), and the tip (cm forward of the hatch). */
	TArray<FTaper, TInlineAllocator<12>> Taper;
	float TipFwdCm = 0.0f;
	/** The section's bottom and top (Y) and the middle of its corners (the push-out centre). */
	float BaseBottomY = 0.0f;
	float CrownY = 0.0f;
	FVector2D Middle = FVector2D::ZeroVector;
	/** An obstacle on the crown's centre line in the hatch frame's (forward, up) plane, counter-clockwise, as a slab of
	 *  half width SlabCm (standoff included) across: its outline grown by the standoff (the "cuts it" test) and a little
	 *  more (the rim the line goes over, beside it or across its top). */
	struct FObstacle
	{
		TArray<FVector2D, TInlineAllocator<12>> Test;
		TArray<FVector2D, TInlineAllocator<12>> Rim;
		float SlabCm = 0.0f;
	};
	/** The tail fin (FEvaPhysicsTuning::HullFinOutlineHf), then the pillbox's collar and dome while it is fitted
	 *  (HullPillboxOutlineTf). */
	TArray<FObstacle, TInlineAllocator<2>> Obstacles;
	/** The pillbox was fitted when this path was made (its obstacle is in Obstacles). */
	bool bPillboxInWrap = false;

	/** The bends of a line, in order after the D-ring. */
	using FBends = TArray<FVector, TInlineAllocator<32>>;

	/** How the line runs to P (cheap: no wrap search). */
	ERoute GetRoute(const FVector& P) const;

	/** Every bend between the D-ring and P (Door: the hatch centre and the door's mouth; Wrapped: those, the aft face's
	 *  edge, the hull's corners on the way, the fin's rim, the cone). Empty for Direct. */
	ERoute GetBends(const FVector& P, FBends& OutBends) const;

	/** Does the line run out through the hatch to P (in front of the hatch plane, or wrapped round the hull)? */
	bool IsViaHatch(const FVector& P) const;

	/** Wrapped: the bends after the hatch centre (the door's mouth, the aft face's edge, ...). False: no wrap. */
	bool GetWrapBends(const FVector& P, FBends& OutBends) const;

	/** The last bend of the wrap (compatibility). */
	bool GetWrapPoint(const FVector& P, FVector& OutRim) const;

	/** The line out to P (cm). */
	float LengthTo(const FVector& P) const;

	/** The last bend of the line before P (else the D-ring). */
	FVector AnchorFor(const FVector& P) const;

	/** Where self-reel pulls a pawn at P: the hatch centre from in front of it; round the hull, the last bend pushed out
	 *  ReelClearCm off the skin (never into the hull); in the doorway, the D-ring. OutToGoCm (optional): the line still to
	 *  reel to the door (outside) or to the D-ring (inside), for the brake. */
	FVector ReelAimFor(const FVector& P, float* OutToGoCm = nullptr) const;

	/** If P is past the line's end, the nearest allowed spot (OutTarget) and the unit direction the line pulls against
	 *  (outward). False when P is inside the limit. */
	bool Constrain(const FVector& P, float LimitCm, FVector& OutTarget, FVector& OutOutward) const;

	/** Cosmetic: moves a point of the drawn line that is inside the hull (the section, along the cone) or the fin out to
	 *  their outside. True if it moved. */
	bool PushOutOfHull(FVector& InOutPoint) const;

	/** Builds the path for a D-ring (the hatch from the level's airlock, if there is one). bOutside: the pawn is in an
	 *  EVA mode (the movement passes its move's mode; the cable look passes the character's current mode). */
	static FTTMEvaTetherPath Make(const UObject* WorldContextObject, const FVector& DRing, bool bInOutside = false);
};

/**
 *  The spacewalker's tether (F6a, Docs/EVA_Plan.md "The tether"), on every crew character (AToTheMoonCharacter).
 *
 *  Server: clip on and off (a reel's D-ring, AEvaTetherClipPoint, or the debug commands), the line's current limit (the
 *  crank shrinks it at 150 cm/s, LOCK holds it, unlocked it pays out to the full line), the arrival reel-in at 300 cm/s,
 *  the set-down in the airlock at the docking brake, a short history of the limit for validating client moves.
 *  Replicated to everyone: the reel, the limit, the line length, the arrival flag (the cable is drawn on every screen).
 *
 *  The length limit itself is applied INSIDE the predicted movement (UToTheMoonCharacterMovementComponent, EVA modes):
 *  every move carries the limit the client simulated with; the server accepts it if its own limit was that within the
 *  last round trip (+ NetValidationExtraSeconds), so a crank pull never shows up as a server correction a ping later.
 *
 *  Every machine: the cosmetic cable (instanced cylinders from the D-ring, through the hatch, to the suit's back, sagging
 *  with the slack; no collision) and, on the owner's own screen, the camera sway on a rail.
 */
UCLASS(ClassGroup = (EVA), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UEvaTetherComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UEvaTetherComponent();

	/** The tether on Actor, or null. */
	static UEvaTetherComponent* Get(const AActor* Actor);

	/** Any side: is this character outside the ship (in the EVA_Rail or EVA_Float movement mode)? */
	static bool IsOutside(const ACharacter* Character);

	// ---- State (any side, replicated) ----

	bool IsClipped() const { return Reel != nullptr; }
	AEvaTetherReel* GetReel() const { return Reel; }

	/** The line between the D-ring and the suit now (cm; 0 when unclipped). */
	float GetLineOutCm() const;

	/** How far the line lets the spacewalker go now (cm): the full line unlocked, the held length on LOCK, shrinking while
	 *  the crank turns. The full line when unclipped. */
	float GetMaxLengthCm() const { return IsClipped() ? LimitCm : LineLengthCm; }

	/** The full line on the reel (cm, FEvaPhysicsTuning::TetherLengthCm, 3000). */
	float GetLineLengthCm() const { return LineLengthCm; }

	/** The arrival reel-in is pulling this spacewalker home. */
	bool IsArrivalReeling() const { return bArrivalReel; }

	/** Server: set down in the airlock at the docking brake (ServerSetDownInAirlock) within the last Seconds. What they
	 *  carried comes along: the F6b come-along rules still apply for a moment after the reel-in ended. */
	bool WasArrivalSetDownWithin(double Seconds) const;

	/** The crank is turning but a braced spacewalker on a rail holds the line ("LINE JAMMED"). */
	bool IsLineJammed() const { return bJammed; }

	// ---- Server ----

	/** Server: clip on to InReel (its line must be free). False (and a log line) if refused. */
	bool ServerClipOn(AEvaTetherReel* InReel);

	/** Server: unclip (the line reels back into the wall). */
	void ServerUnclip(const TCHAR* Why = TEXT("unclip"));

	/** Server (debug EvaTether): the full line length (cm, clamped 200..6000). */
	void SetMaxLengthCm(float LengthCm);

	/** Server: Docs/EVA_Plan.md "When the ship arrives": reel every clipped spacewalker outside in at 300 cm/s (rails and
	 *  brace ignored). gameplay-coder calls it once when the nav mode turns Docking. Returns how many reel-ins started. */
	static int32 ArrivalReelIn(UWorld* World);

	/** Server: start (or stop) this tether's arrival reel-in. */
	void ServerSetArrivalReel(bool bOn);

	/** Server: put this spacewalker down inside the airlock room (the docking brake fired with them still outside):
	 *  walking mode, teleport, unclip. OnArrivalSetDown is broadcast (the results' "Hauled in by the tether" line). */
	void ServerSetDownInAirlock(int32 Slot);

	/** Server: fired by ServerSetDownInAirlock (server only). */
	static FOnEvaArrivalSetDown OnArrivalSetDown;

	// ---- Movement (UToTheMoonCharacterMovementComponent) ----

	/** The D-ring the line runs from (the clipped reel's, or for SuitGraceSeconds after an unclip the last reel's, so a
	 *  client move made just before the unclip can still be simulated). False without one. */
	bool GetConstraintDRing(FVector& OutDRing) const;

	/** Any side: the limit a new local move uses (whole cm). */
	uint16 GetLimitForMove() const;

	/** Server: the tether values to simulate a remote client's move with: the client's (clipped, limit, arrival) if the
	 *  server had them within the last WindowSeconds, else the server's current ones. */
	void ServerResolveClientTether(bool bClientClipped, uint16 ClientLimitCm, bool bClientArrival, float WindowSeconds,
		bool& bOutClipped, uint16& OutLimitCm, bool& bOutArrival) const;

	// ---- Input (local) ----

	/** Local: IA_Reel held (gameplay-coder's character binding, through the EVA physics bridge). */
	void SetSelfReelInput(bool bHeld);
	bool IsSelfReelInputHeld() const { return bSelfReelInput; }

	/** The moving machine (owner prediction, the server), from the EVA move: a suit puff (bPushOff: the push-off from a rail)
	 *  along ThrustDir. Plays NS_SuitPuff at the backpack's Puff socket here and, from the server, on everyone else.
	 *  Skipped on replayed moves. Cosmetic only. */
	void NotifyMovePuff(const FVector& ThrustDir, bool bPushOff);

	/** The moving machine, from the EVA move: a one-shot (Speed = the impact or launch speed, cm/s, checked against the
	 *  sound's threshold here). Played here (owner prediction / the server) and multicast by the server to everyone else.
	 *  Skipped on replayed moves; each sound has a short repeat guard per machine. Cosmetic only. */
	void NotifyMoveSound(ETTMEvaMoveSound Sound, float Speed);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_Reel(AEvaTetherReel* OldReel);

	/** Server: the limit for this tick (arrival, crank, LOCK, free). */
	void ServerUpdateLimit(float DeltaTime);

	/** Server: one history sample per tick. */
	void ServerRecordHistory();

	/** Every machine: the cable instances. */
	void UpdateCable();

	/** Owner's machine: the camera sway on a rail (cosmetic). */
	void UpdateCameraSway(float DeltaTime);

	/** Server to the other machines: a puff (the owner predicted it; simulated proxies don't run the EVA move). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPuff(FVector_NetQuantizeNormal GasDir, bool bPushOff);

	/** Every machine that draws: NS_SuitPuff at the backpack's Puff socket, gas along GasDir. */
	void PlayPuffLook(const FVector& GasDir, bool bPushOff);

	/** Every machine that draws: SFX_ClipOn at the D-ring (the server on clip-on, clients from OnRep_Reel). */
	void PlayClipOnSound();

	/** Server to the other machines: a one-shot from the move. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastMoveSound(uint8 Sound);

	/** Every machine that draws: the one-shot on the character. */
	void PlayMoveSound(ETTMEvaMoveSound Sound);

	/** Every machine that draws: the rail-hands and self-reel loops, from state every machine has (replicated for others). */
	void UpdateLoopSounds();

	// ---- Sound tuning (cosmetic; Art/Audio/README.md F6a rows) ----

	/** A hull bump sounds at or above this speed into the hull (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Sound", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float HullBumpMinSpeedCmS = 100.0f;

	/** The tether twangs when it stops at least this much outward speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Sound", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float TetherTwangMinSpeedCmS = 60.0f;

	/** The same one-shot never repeats faster than this on one machine (s); the twang waits twice as long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Sound", meta = (ClampMin = "0", Units = "Seconds"))
	float MoveSoundRepeatSeconds = 0.3f;

	/** Rail hands: the loop starts above the first speed along the rail and stops below the second (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Sound", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float RailHandsStartSpeedCmS = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Sound", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float RailHandsStopSpeedCmS = 8.0f;

	/** Kept loop components (stopped, never re-spawned per event: Docs/Gotchas.md "Looping SFX"). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RailHandsAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SelfReelAudio;

	/** The reel this tether is clipped to (replicated, everyone). */
	UPROPERTY(ReplicatedUsing = OnRep_Reel)
	TObjectPtr<AEvaTetherReel> Reel;

	/** The current limit (cm, whole). */
	UPROPERTY(Replicated)
	float LimitCm = 3200.0f;

	/** The full line (cm). */
	UPROPERTY(Replicated)
	float LineLengthCm = 3200.0f;

	UPROPERTY(Replicated)
	bool bArrivalReel = false;

	/** Server: world time of the last docking-brake set-down (negative = never). */
	double LastArrivalSetDownTime = -1.0;

	UPROPERTY(Replicated)
	bool bJammed = false;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> CableMesh;

	/** The last CableOwnerHideCm of the line at the backpack: the same mesh, owner-no-see (A1: it crossed the bottom of
	 *  the spacewalker's own view as a wide band). */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> CableNearMesh;

	/** The two snap hooks while clipped: at the D-ring's Ring socket and at the suit's TetherPoint (cosmetic). */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> HookMesh;

	/** Art (soft defaults, Art/FirstPlayable/README.md "EVA"): a 1 m line piece along +X (pivot at its start), and the hook
	 *  (pivot at its eye, +X along the hook). Missing: a thin cylinder line and no hooks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Art")
	TSoftObjectPtr<UStaticMesh> SegmentMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Art")
	TSoftObjectPtr<UStaticMesh> HookMeshAsset;

	/** The suit puff (one shot; user vector User.Direction = the gas direction, user float User.Burst = 1 for a push-off). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether|Art")
	TSoftObjectPtr<UNiagaraSystem> PuffSystemAsset;

private:

	/** Server: the LOCK length was captured (true while the reel stays locked). */
	bool bLockHeld = false;

	/** The last reel and when it was unclipped (GetConstraintDRing grace). */
	TWeakObjectPtr<AEvaTetherReel> LastReel;
	double LastUnclipTime = -1000.0;

	/** Server: (time, clipped, limit, arrival) samples. */
	struct FTetherSample
	{
		double Time = 0.0;
		uint16 LimitCm = 0;
		bool bClipped = false;
		bool bArrival = false;
	};
	TArray<FTetherSample> History;

	bool bSelfReelInput = false;

	/** Owner: the camera sway applied so far (cm, camera relative), so it can be taken back off. */
	FVector AppliedSway = FVector::ZeroVector;
	FVector SmoothedSway = FVector::ZeroVector;
	TWeakObjectPtr<UCameraComponent> SwayCamera;

	/** Every machine: cable instances in use (CableMesh, CableNearMesh). */
	int32 CableInstances = 0;
	int32 CableNearInstances = 0;

	/** Every machine: when this component began play (the clip-on click stays quiet for a line already out by then). */
	double BeginPlayTime = 0.0;

	/** Every machine: when each move one-shot last played here (the repeat guard). */
	double LastMoveSoundTime[static_cast<int32>(ETTMEvaMoveSound::Count)] = { -1000.0, -1000.0, -1000.0, -1000.0 };

	/** Every machine: the cable uses SM_Tether_Segment (else the cylinder placeholder). */
	bool bSegmentArt = false;

	/** Every machine: the suit part carrying the TetherPoint socket (gameplay-coder's suit backpack), found by socket name. */
	TWeakObjectPtr<UStaticMeshComponent> TetherPointPart;

	/** Every machine: where the suit-side end of the cable is (world), the TetherPoint socket or the old back offset. */
	FTransform GetSuitEndTransform();
};
