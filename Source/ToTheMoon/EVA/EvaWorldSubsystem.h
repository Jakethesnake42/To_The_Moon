// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Mission/MissionTypes.h"
#include "EvaWorldSubsystem.generated.h"

class AEvaAirlock;
class AShipExteriorVolume;
class UPrimitiveComponent;
class AGrabRail;
class UShipNavComponent;
class UMissionDirectorComponent;

/**
 *  physics-netcode's per-world EVA bookkeeping (F6a, Docs/EVA_Plan.md "Moving outside", "Felt motion"):
 *  - Every machine: the grab rails, in a stable order (by actor name, the same on every machine for level-placed rails),
 *    so a rail goes over the wire as one byte; the airlock, cached.
 *  - Server: a short history of the felt push every machine sees (the nav's render value, quantized), so a client's
 *    move can carry its own felt push and the server accepts it if the server's own was that recently (no corrections
 *    from the push arriving a ping late); the grip break (a hard manoeuvre or a lane wall bump throws unbraced
 *    spacewalkers off their rails, never on AUTO); the arrival set-down at the docking brake; the MissionStart unclip.
 */
UCLASS()
class TOTHEMOON_API UEvaWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static UEvaWorldSubsystem* Get(const UObject* WorldContextObject);

	/** The level's airlock (cached; looked up again at most once a second while there is none). Any side. */
	static AEvaAirlock* GetAirlock(const UObject* WorldContextObject);

	/** Ship layout pass (Docs/ShipLayout_Plan.md section 5, the hold is the airlock): the rear cargo door's exterior volume
	 *  (where its pawn wall lives) when the airlock uses the rear door as its outer hatch (AEvaAirlock::GetOuterDoor), else
	 *  null (F6a's side airlock). The hatch plane itself always comes from AEvaAirlock::GetHatchPlane. Cached. Any side. */
	static AShipExteriorVolume* GetRearDoorHatch(const UObject* WorldContextObject);

	/** The rear door's in-space pawn wall (AShipExteriorVolume's PawnBlocker), when the rear door is the hatch. Any side. */
	static UPrimitiveComponent* GetRearDoorPawnWall(const UObject* WorldContextObject);

	// ---- Rails (any side) ----

	void RegisterRail(AGrabRail* Rail);
	void UnregisterRail(AGrabRail* Rail);

	/** The rail with this wire index, or null (255 = none). */
	AGrabRail* GetRail(int32 Index) const;

	/** The wire index of Rail (0..254), or 255. */
	uint8 GetRailIndex(const AGrabRail* Rail) const;

	/** Every rail, in wire order (nulls skipped by callers). */
	const TArray<TWeakObjectPtr<AGrabRail>>& GetRails() const;

	/** F6c: the box round every grab rail (the hull, for the adrift drift cap); invalid with no rails. Cached. */
	const FBox& GetRailBounds() const;

	// ---- F6c hazards outside (server; Docs/EVA_Plan.md "Hazards while outside") ----

	/** Server: an asteroid hit the hull at HitWorld (UAsteroidFieldComponent): unbraced spacewalkers on a rail within
	 *  AsteroidShakeRadiusCm are shaken off, pushed away from the hit; an unclipped one is also reported to the outside
	 *  state (UOutsideStateComponent::NotifyShakenOff, cause Event). Never touches a tether, never hits a person.
	 *  Returns how many were shaken off. */
	int32 ServerAsteroidHit(const FVector& HitWorld, bool bHeavy, const TCHAR* ZoneName);

	/** Server: a near miss or a glancing blow shoved the ship (world direction of the shove, any length): a felt push
	 *  like a hard turn, unbraced spacewalkers on a rail are thrown off along it (NearMissShakeCmS). */
	int32 ServerAsteroidNearMiss(const FVector& ShoveDirectionWorld, const TCHAR* Why);

	// ---- Felt push (the outside felt push, Docs/EVA_Plan.md "Felt motion") ----

	/** Felt push quantization step (cm/s^2): the move carries it as two int16. */
	static constexpr float FeltStepCmS2 = 5.0f;

	/** Any side: this machine's felt push now (the nav's render value), quantized for a move. Zero without a nav. */
	static void GetLocalFeltQ(const UObject* WorldContextObject, int16& OutX, int16& OutY);

	/** Server: clamp a client's felt push into what the server's own was over the last WindowSeconds (plus tolerance). */
	void ServerResolveClientFelt(int16& InOutX, int16& InOutY, float WindowSeconds) const;

	// ---- UTickableWorldSubsystem ----

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:

	UFUNCTION()
	void HandleLaneWallBump(float SidewaysSpeedMs);

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

private:

	/** Server: hooks the nav (lane wall bumps) and the director (MissionStart) once they exist. */
	void ServerBindHooks();

	/** Server: the hard-manoeuvre grip break (the same rule the nav uses for kicks inside, with the EVA tuning). */
	void ServerUpdateGripBreak(double Now);

	/** Server: throws every unbraced spacewalker on a rail off with this push (world, cm/s); bOutward adds the rail's out.
	 *  bHazard: a hazard (F6c), so an unclipped one thrown off is reported to the outside state. Returns how many. */
	int32 ServerThrowOffRails(const FVector& PushCmS, float OutwardCmS, const TCHAR* Why, bool bHazard = false);

	/** Server: the docking brake started: set down whoever the arrival reel-in did not bring back in. */
	void ServerUpdateArrivalSetDown();

	void SortRailsIfNeeded() const;

	mutable TArray<TWeakObjectPtr<AGrabRail>> Rails;
	mutable bool bRailsDirty = false;
	mutable FBox RailBounds = FBox(ForceInit);
	mutable bool bRailBoundsDirty = true;

	TWeakObjectPtr<AEvaAirlock> CachedAirlock;
	double LastAirlockLookupTime = -1000.0;

	TWeakObjectPtr<AShipExteriorVolume> CachedRearDoor;
	TWeakObjectPtr<UPrimitiveComponent> CachedRearDoorPawnWall;
	double LastRearDoorLookupTime = -1000.0;

	/** Server: felt push samples (server world time, quantized X/Y). */
	struct FFeltSample
	{
		double Time = 0.0;
		int16 X = 0;
		int16 Y = 0;
	};
	TArray<FFeltSample> FeltHistory;

	bool bGripBreakArmed = true;
	double LastGripBreakTime = -1000.0;
	bool bLastDockingBraking = false;

	TWeakObjectPtr<UShipNavComponent> BoundNav;
	TWeakObjectPtr<UMissionDirectorComponent> BoundDirector;
	double LastBindAttemptTime = -1000.0;
};
