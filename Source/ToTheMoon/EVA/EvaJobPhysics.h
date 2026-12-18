// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvaJobPhysics.generated.h"

class APawn;
class ARepairTool;
class UEvaToolBeltComponent;
class APawn;
class UPrimitiveComponent;
class UStaticMeshComponent;
enum class EShipDamageZone : uint8;

/**
 *  physics-netcode's F6b bookkeeping per world (Docs/EVA_Plan.md "F6b build split and interface"):
 *  - Every machine: the tool belts (which belt a lanyard tool is clipped to); weightless outside: lanyard-clipped tools,
 *    hull plates and the antenna dish float once their centre is outside the ship in space (the same test on every
 *    machine, so a client's copy never sags between server updates); the junk tumble (a JunkMask bit clearing in space
 *    throws a copy of that piece off the glass, AEvaJunkTumbler, local and cosmetic).
 *  - Server: the hull plate's aim-and-push snap (a held plate inside the job rules' cone for a moment asks
 *    UEvaJobComponent::ServerTrySeatPlate: Seat snaps it flush and keeps it there while someone holds it or the clamps
 *    do; BlowOff throws it off the hull), the seat's let-go rule, the bridge's ClampPlate / KnockPlateOff, and the
 *    drift-away: a loose plate outside drifts for PlateDriftLoseSeconds and is then lost (billed), unless caught.
 */
UCLASS()
class TOTHEMOON_API UEvaJobPhysicsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static UEvaJobPhysicsSubsystem* Get(const UObject* WorldContextObject);

	/** Any side: outside the ship in space (not in the ship's interior volume or the airlock room, and the exterior is
	 *  space). Outside space nothing is outside. */
	static bool IsOutsideShip(const UObject* WorldContextObject, const FVector& WorldPoint);

	// ---- Belts (any side) ----

	void RegisterBelt(UEvaToolBeltComponent* Belt);
	void UnregisterBelt(UEvaToolBeltComponent* Belt);
	UEvaToolBeltComponent* FindBeltOf(const AActor* Tool) const;

	// ---- Hull plates ----

	/** Server: the solo clamps hold a seated plate (true), or stop holding it (false: the job ended, or it is about to be
	 *  knocked off). False if Plate is not seated on Zone (a false on an untracked plate is accepted). */
	bool ClampPlate(ARepairTool* Plate, EShipDamageZone Zone, bool bClamped);

	/** Server: throw a seated (or loose) plate off with PushCmS (world; zero = the job rules' knock-off speed out of the
	 *  hull). It drifts away. False if there was no plate. */
	bool KnockPlateOff(ARepairTool* Plate, const FVector& PushCmS, const TCHAR* Why);

	/** Any side (server state; clients read false): a loose plate outside, drifting away before it is lost. */
	bool IsPlateDriftingAway(const ARepairTool* Plate) const;

	/** Server: the zone a plate is seated on by the snap, or false. */
	bool GetPlateSeat(const ARepairTool* Plate, EShipDamageZone& OutZone) const;

	/** Lines for the debug status. */
	void GetDebugLines(TArray<FString>& OutLines) const;

	// ---- UTickableWorldSubsystem ----

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:

	struct FEvaPlateTrack
	{
		/** Seated by the snap on this zone (Count = not seated). */
		uint8 SeatedZone = 0xFF;
		bool bClamped = false;
		/** ClampPlate(false): the job ended it (riveted, or about to be knocked off): left alone until hidden or knocked. */
		bool bJobReleased = false;
		/** The seat it went to (for the reset check). */
		FTransform Seat;
		/** In the snap cone of this zone since (0xFF = none). */
		uint8 ConeZone = 0xFF;
		double ConeSince = 0.0;
		double NoSnapUntil = 0.0;
		/** Loose outside since (negative = not drifting). */
		double DriftSince = -1.0;
		/** The through-the-hull guard: not again before this (s), and how many times it moved this plate. */
		double NextHullGuardTime = 0.0;
		int32 HullGuardMoves = 0;
		/** Who held it last tick, and whether they were being reeled in for docking then. */
		TWeakObjectPtr<APawn> LastHolder;
		bool bLastHolderArrivalReeling = false;
		/** Let go (slipped) during its holder's docking reel-in: it comes along with them (no drift, no loss) and is put
		 *  beside them once they are aboard. */
		TWeakObjectPtr<APawn> ComeAlongWith;
		double ComeAlongSince = -1.0;
		double ComeAlongOutsideSince = -1.0;
	};

	struct FEvaPlateNote
	{
		TWeakObjectPtr<ARepairTool> Plate;
		uint8 Zone = 0;
		FName Why;
	};

	void RefreshKnownProps(double Now);
	void ServerUpdatePlates(double Now);
	void ServerUpdatePlate(ARepairTool* Plate, FEvaPlateTrack& Track, double Now);
	void ServerSeat(ARepairTool* Plate, FEvaPlateTrack& Track, EShipDamageZone Zone, const FTransform& Seat, double Now);
	void ServerUnseat(ARepairTool* Plate, FEvaPlateTrack& Track, const FVector& Push, const FVector& SpinDegS, FName Why, double Now);
	void FlushPlateNotes();
	void UpdateWeightless();
	void UpdateJunkTumble();

	/** A gentle push away from the ship's long axis (the interior volume's box), at Speed. */
	FVector AwayFromShip(const FVector& WorldPoint, float Speed) const;

	TArray<TWeakObjectPtr<UEvaToolBeltComponent>> Belts;

	/** Hull plates and dishes (found every second). */
	TArray<TWeakObjectPtr<ARepairTool>> KnownPlates;
	TArray<TWeakObjectPtr<AActor>> KnownDishes;
	double NextPropScanTime = 0.0;

	/** Server: the plates' snap, seat and drift state. */
	TMap<TWeakObjectPtr<ARepairTool>, FEvaPlateTrack> PlateTracks;

	/** Server: unseat notes for gameplay, sent at the start of the next tick (never from inside their own call). */
	TArray<FEvaPlateNote> PendingPlateNotes;

	/** Every machine: bodies this subsystem turned gravity off on. */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> WeightlessBodies;
	double NextWeightlessTime = 0.0;

	/** Every machine: the nose's junk last seen (the tumble plays for bits that clear). */
	uint8 LastJunkMask = 0;
	bool bJunkSeen = false;

	/** Each junk piece's rest pose relative to its parent (glass flat, not lifted), captured while its job shows no
	 *  strokes: the throw is aimed from this on every machine, never from the live (maybe half-peeled) pose. */
	TMap<uint8, FTransform> JunkRestRelative;

	/** The world frame a junk piece is thrown from: its rest pose, else the live pose with the shown lift taken out. */
	FTransform GetJunkRestWorld(const UStaticMeshComponent* Piece, uint8 Bit) const;

	int32 PlatesSeated = 0;
	int32 PlatesBlownOff = 0;
	int32 PlatesDriftedAway = 0;
	int32 JunkTumbled = 0;
	int32 PlatesPulledOutOfHull = 0;
	int32 PlatesBroughtAlong = 0;

	/** The ship's lowest point (the interior volume's box), refreshed with the props. */
	double ShipFloorZ = 0.0;
	bool bShipFloorKnown = false;

	/** ttm.Eva.PerfLog: the timers' window. */
	double PerfWindowStart = -1.0;
	int32 PerfWindowFrames = 0;
	void LogPerf(double Now);

	/** Server: a plate let go during its holder's docking reel-in comes along (see FEvaPlateTrack::ComeAlongWith). True
	 *  if it handled the plate this tick. */
	bool ServerUpdateComeAlong(ARepairTool* Plate, FEvaPlateTrack& Track, double Now);
	int32 PlatesFellOff = 0;
};

/**
 *  F6b: a scraped-off junk piece tumbling away into space (Docs/EVA_Plan.md "Scrape the windshield"). Local and
 *  cosmetic: every machine spawns its own from the replicated JunkMask (UEvaJobPhysicsSubsystem), with the same seed, so
 *  everyone sees the same throw. No collision, no physics body: it flies off the glass, spins, shrinks away and is gone.
 */
UCLASS(NotPlaceable, Transient)
class TOTHEMOON_API AEvaJunkTumbler : public AActor
{
	GENERATED_BODY()

public:

	AEvaJunkTumbler();

	/** Copy Piece's mesh, materials and world pose, then throw it (cm/s, world) with a spin (axis, degrees/s). */
	void Launch(const UStaticMeshComponent* Piece, const FVector& VelocityCmS, const FVector& SpinAxis, float SpinDegS,
		float LifeSeconds, float ShrinkSeconds);

	virtual void Tick(float DeltaSeconds) override;

protected:

	UPROPERTY(VisibleAnywhere, Category = "Junk")
	TObjectPtr<UStaticMeshComponent> Mesh;

private:

	FVector Velocity = FVector::ZeroVector;
	FVector Axis = FVector::UpVector;
	float SpinRadS = 0.0f;
	float Life = 4.0f;
	float Shrink = 0.5f;
	float Age = 0.0f;
	FVector StartScale = FVector::OneVector;
};
