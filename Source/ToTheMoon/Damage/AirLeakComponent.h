// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Damage/ShipDamageTypes.h"
#include "Mission/MissionTypes.h"
#include "AirLeakComponent.generated.h"

class AActor;
class ACharacter;
class APawn;
class UPrimitiveComponent;

/** Log category for the F5c air leak: pull, plugs, losses through a hole, the human cork ("[Leak]"). */
DECLARE_LOG_CATEGORY_EXTERN(LogShipAirLeak, Log, All);

/** What is sitting in a hole (Docs/ShipFlightDamage_Plan.md F5.9). Stored by value: add new kinds at the end. */
UENUM(BlueprintType)
enum class EAirLeakPlugKind : uint8
{
	None,
	/** A loose prop too big to go through (a crate, the cart, a tool): pinned by its secured lock. */
	Prop,
	/** A passenger's bag (its owner loses mood once). Pinned like a prop. */
	Bag,
	/** A patch plate sucked onto the hole (gameplay-coder's repair component may take it over as a stuck plate). */
	Plate,
	/** A crew member: the human cork. Cannot walk; Jump wriggles them free after CorkWriggleSeconds. */
	Crew
};

/** One zone's leak, replicated (one entry per EShipDamageZone; only the nose, cabins and hold ever leak). */
USTRUCT(BlueprintType)
struct FAirLeakZoneNetState
{
	GENERATED_BODY()

	/** Holed, can leak, not sealed by a repair (tape, seated plate), ship not docked: air goes out unless something plugs it. */
	UPROPERTY(BlueprintReadOnly, Category = "Leak")
	bool bHoleOpen = false;

	/** Air is going out now: bHoleOpen and nothing plugs it. Pull on bodies and players, hiss. */
	UPROPERTY(BlueprintReadOnly, Category = "Leak")
	bool bLeaking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Leak")
	EAirLeakPlugKind PlugKind = EAirLeakPlugKind::None;

	/** The plugging prop (an ACargoCrate) or the corked pawn. */
	UPROPERTY(BlueprintReadOnly, Category = "Leak")
	TObjectPtr<AActor> PlugActor = nullptr;

	/** Server time the zone went Holed (the burst runs BurstSeconds from here). < 0 = no burst this hole. */
	UPROPERTY(BlueprintReadOnly, Category = "Leak")
	double BurstStartServerTime = -1.0;

	/** Up by one each time something goes out through this hole (cosmetic whoosh on every machine). */
	UPROPERTY(BlueprintReadOnly, Category = "Leak")
	uint8 LossSerial = 0;

	bool operator==(const FAirLeakZoneNetState& Other) const
	{
		return bHoleOpen == Other.bHoleOpen && bLeaking == Other.bLeaking && PlugKind == Other.PlugKind && PlugActor == Other.PlugActor
			&& BurstStartServerTime == Other.BurstStartServerTime && LossSerial == Other.LossSerial;
	}
	bool operator!=(const FAirLeakZoneNetState& Other) const { return !(*this == Other); }
};

/**
 *  The air leak's knobs (Docs/ShipFlightDamage_Plan.md F5.9; PLACEHOLDERS for playtest). The pull is an acceleration
 *  (mass independent) toward the hole point, like the door draft. What makes it feel:
 *  - SteadyPullG / PullRangeCm: how far across the cabin things start to creep.
 *  - LightMaxMassKg + LightGripRelief + NearLift*: which props come loose and get sucked up to the hole (the hole is
 *    1.8 m up the wall, so without the near lift nothing on the floor would ever reach it).
 *  - PlayerDriftCmS: how hard standing still drags a player; walking (about 600 cm/s) always beats it.
 */
USTRUCT(BlueprintType)
struct FAirLeakTuning
{
	GENERATED_BODY()

	// ---- Pull on loose bodies (server) ----

	/** Steady pull toward the hole at FullPullDistanceCm or closer (g). Fades linearly to 0 at PullRangeCm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", UIMax = "2"))
	float SteadyPullG = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", Units = "Centimeters"))
	float FullPullDistanceCm = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "1", Units = "Centimeters"))
	float PullRangeCm = 600.0f;

	/** The pull fades out as a body's speed toward the hole nears this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "1"))
	float MaxPullSpeedCmS = 250.0f;

	/** When a zone goes Holed: BurstMultiplier x the pull (bodies and players) for BurstSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0"))
	float BurstSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "1", UIMax = "5"))
	float BurstMultiplier = 3.0f;

	/** Several holes add up to at most this (g, before the near lift). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", UIMax = "3"))
	float MaxTotalPullG = 0.45f;

	/** Held bodies get this share of the pull (the holder's spring fights it anyway; same as the ship volume's). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", ClampMax = "1"))
	float HeldShare = 0.3f;

	/** Light props (cups, tools, plates, carry-on bags) at or under this mass come loose: grip relief and the near lift.
	 *  Heavier bodies get the bare pull: a crate (friction 0.8) never starts sliding from it; the cart (0.1) does. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", Units = "Kilograms"))
	float LightMaxMassKg = 10.0f;

	/** Light props: this share of their own floor friction is cancelled while in range (applied at floor level, no tipping). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", ClampMax = "1.5"))
	float LightGripRelief = 1.0f;

	/** Light props near the hole are sucked up to it: an upward pull of this many g (1 cancels gravity) within
	 *  NearLiftFullCm of the hole point, fading to 0 at NearLiftRangeCm. 0 = off (then nothing on the floor reaches a
	 *  hole 1.8 m up the wall). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", UIMax = "2"))
	float NearLiftG = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", Units = "Centimeters"))
	float NearLiftFullCm = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "0", Units = "Centimeters"))
	float NearLiftRangeCm = 300.0f;

	/** Stability / perf: at most this many bodies are pulled (nearest to a hole first; logged once). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Pull", meta = (ClampMin = "1"))
	int32 MaxPulledBodies = 48;

	// ---- At the hole (server) ----

	/** A loose, unheld body whose collision comes this close to the hole point is taken by it (lost or plug). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Hole", meta = (ClampMin = "1", Units = "Centimeters"))
	float CaptureDistanceCm = 30.0f;

	/** Bounding sphere radius under this goes out through the hole (cups, tape, wrench); otherwise it plugs it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Hole", meta = (ClampMin = "1", Units = "Centimeters"))
	float SmallMaxRadiusCm = 20.0f;

	/** A plug is snapped so its nearest point sits this far in front of the hole point (cm), then locked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Hole", meta = (ClampMin = "0", Units = "Centimeters"))
	float PlugSurfaceGapCm = 1.0f;

	/** A hit on a plugged zone knocks the plug off into the cabin at this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Hole", meta = (ClampMin = "0"))
	float HitKnockOffSpeedCmS = 60.0f;

	/** Mood change for a passenger whose bag plugs a hole (once per bag per mission). Economy-designer's number. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Hole", meta = (UIMin = "-20", UIMax = "0"))
	float BagPlugMood = -5.0f;

	// ---- Passenger moods (economy-designer's numbers, Docs/Economy.md) ----

	/** Every passenger aboard gets LeakMoodTick once per this many seconds of leaking, per zone. Each zone has its own
	 *  clock: it runs only while the zone leaks (paused while taped, plated, plugged or corked, or docked) and is reset
	 *  only when the zone stops being Holed (a weld), so pulling a plug off and letting it plug again dodges nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Moods", meta = (ClampMin = "1", Units = "Seconds"))
	float LeakMoodEverySeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Moods", meta = (UIMin = "-10", UIMax = "0"))
	float LeakMoodTick = -1.0f;

	// ---- Players (every machine, predicted through the input acceleration) ----

	/** Drift toward a leaking hole at PlayerDriftFullCm or closer (cm/s), fading to 0 at PlayerDriftRangeCm (horizontal). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Players", meta = (ClampMin = "0"))
	float PlayerDriftCmS = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Players", meta = (ClampMin = "0", Units = "Centimeters"))
	float PlayerDriftFullCm = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Players", meta = (ClampMin = "1", Units = "Centimeters"))
	float PlayerDriftRangeCm = 600.0f;

	/** The leak drift plus F2's felt drift are capped together at this (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Players", meta = (ClampMin = "0"))
	float PlayerCombinedMaxCmS = 120.0f;

	/** Crouching multiplies the leak drift by this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Players", meta = (ClampMin = "0", ClampMax = "1"))
	float CrouchDriftScale = 0.5f;

	// ---- The human cork (server decides, every machine reads) ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Cork")
	bool bHumanCork = true;

	/** A walking player whose capsule comes this close to a leaking hole point, not walking away, is corked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Cork", meta = (ClampMin = "0", Units = "Centimeters"))
	float CorkDistanceCm = 40.0f;

	/** "Walking away": moving away from the hole faster than this (cm/s) never corks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Cork", meta = (ClampMin = "0"))
	float CorkMaxAwaySpeedCmS = 30.0f;

	/** A corked capsule further than this from the hole point (lag, a shove) pops free. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Cork", meta = (ClampMin = "0", Units = "Centimeters"))
	float CorkBreakDistanceCm = 90.0f;

	/** Jump while corked: you wriggle for this long, then pop free. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Cork", meta = (ClampMin = "0"))
	float CorkWriggleSeconds = 1.0f;

	/** After popping free, the same player cannot be corked again for this long (time to walk away). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Cork", meta = (ClampMin = "0"))
	float CorkCooldownSeconds = 2.0f;

	// ---- Burst cosmetics and passengers ----

	/** Camera jolt on every screen when a zone goes Holed (1 = a full launch jolt). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Burst", meta = (ClampMin = "0"))
	float BurstCameraJolt = 0.3f;

	/** Standing unbelted passengers stumble toward the new hole once (OnShipMotionImpulse Sway strength; 0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Leak|Burst", meta = (ClampMin = "0"))
	float BurstPassengerSway = 1.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAirLeakZoneChangedSignature, EShipDamageZone, Zone);

/** Server only. Bind with AddUObject / AddWeakLambda. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnAirLeakPlugChanged, EShipDamageZone /*Zone*/, AActor* /*PlugActor*/, EAirLeakPlugKind /*Kind*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAirLeakPropLost, EShipDamageZone /*Zone*/, AActor* /*Prop*/);

/**
 *  The F5c air leak (Docs/ShipFlightDamage_Plan.md F5.9; physics-netcode). Lives on AToTheMoonGameState, so it exists on
 *  every machine. The server decides everything and replicates one small struct per zone; clients only read it.
 *
 *  Server:
 *   - Each frame, per leak-capable zone (nose, cabins, hold): the hole is open while it is Holed and not sealed
 *     (UShipDamageComponent::IsZoneLeakingAir, which gameplay-coder's repair rule extends with tape and seated plates) and
 *     the ship is not docked (nav Docked or the bill frozen). It leaks while open and nothing plugs it. A zone going Holed
 *     starts a burst (BurstSeconds at BurstMultiplier), a small camera jolt and one passenger stumble toward it.
 *   - The pull: an acceleration toward each leaking hole point on every loose body in the ship (the ship volume's list:
 *     strapped and secured bodies are skipped, held ones get HeldShare), plus grip relief and the near lift for light
 *     props. No randomness.
 *   - At the hole (an unheld body's collision within CaptureDistanceCm of the hole point): small bodies go out through it
 *     (removed; a cargo item through the launch sequence's lost-overboard path when that is public, else removed here
 *     and OnPropLostThroughHole fires for the bill); bigger ones plug it, pinned by ACargoCrate's replicated secured lock
 *     with "grab releases lock" on: grab it to pull it off, and it is pulled again when let go. A bag plug costs its owner
 *     BagPlugMood once.
 *   - The human cork: a walking player against a leaking hole is corked (the leak stops). Jump wriggles them free; a hit
 *     on the zone, docking, the hole closing or walking off (lag) pops them too.
 *   - A hit on a plugged zone knocks the plug off; MissionStart clears everything.
 *  Every machine:
 *   - Players drift toward leaking holes through their predicted input acceleration
 *     (UToTheMoonCharacterMovementComponent reads ComputePlayerLeakDrift and IsPawnCorked), so there is no rubber-band.
 *   - OnLeakChanged for sounds and the board; console Leak.Show / Leak.Status for debugging.
 */
UCLASS(ClassGroup = (Damage), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UAirLeakComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAirLeakComponent();

	/** The air leak on the world's game state. Any side. */
	UFUNCTION(BlueprintPure, Category = "Leak", meta = (WorldContext = "WorldContextObject"))
	static UAirLeakComponent* Get(const UObject* WorldContextObject);

	// ---- Any side (replicated) ----

	/** Air is going out of Zone now (open hole, nothing in it). */
	UFUNCTION(BlueprintPure, Category = "Leak")
	bool IsZoneLeaking(EShipDamageZone Zone) const;

	/** Zone's hole is open (would leak if nothing plugged it). */
	UFUNCTION(BlueprintPure, Category = "Leak")
	bool IsHoleOpen(EShipDamageZone Zone) const;

	/** Something (a prop, a bag, a plate or a crew member) sits in Zone's hole. For the leak rule and the plate's
	 *  "Something's in the way". */
	UFUNCTION(BlueprintPure, Category = "Leak")
	bool IsZonePlugged(EShipDamageZone Zone) const;

	UFUNCTION(BlueprintPure, Category = "Leak")
	EAirLeakPlugKind GetPlugKind(EShipDamageZone Zone) const;

	UFUNCTION(BlueprintPure, Category = "Leak")
	AActor* GetPlugActor(EShipDamageZone Zone) const;

	/** Any zone leaking; OutZones lists them. */
	UFUNCTION(BlueprintPure, Category = "Leak")
	bool GetLeakingZoneList(TArray<EShipDamageZone>& OutZones) const;

	FAirLeakZoneNetState GetZoneLeakState(EShipDamageZone Zone) const;

	/** True while Pawn is a human cork in some hole (any side, from replicated state). */
	static bool IsPawnCorked(const APawn* Pawn);

	/**
	 *  Every machine: the drift (cm/s, world, horizontal) the leaking holes ask of a player standing at PawnLocation:
	 *  PlayerDriftCmS fading with distance, the burst, crouching; zero when corked or nothing leaks. Quantized (5 cm/s,
	 *  3 degrees of yaw) so steady moves stay identical. Read by UToTheMoonCharacterMovementComponent.
	 */
	static FVector ComputePlayerLeakDrift(const UObject* WorldContextObject, const APawn* Pawn, const FVector& PawnLocation, bool bCrouched);

	/** The cap on F2 drift + leak drift together (cm/s). */
	static float GetPlayerCombinedMaxCmS(const UObject* WorldContextObject);

	/** Fires on every machine when a zone's leak, plug or burst changes (server at once, clients from replication). */
	UPROPERTY(BlueprintAssignable, Category = "Leak")
	FAirLeakZoneChangedSignature OnLeakChanged;

	const FAirLeakTuning& GetTuning() const { return Tuning; }

	// ---- Server ----

	/** Server: something plugged Zone (Prop, Bag, Plate, Crew). A plate: the repair component may call
	 *  ServerReleasePlug(Zone, true) and treat it as a seated, stuck plate. */
	FOnAirLeakPlugChanged OnHolePlugged;

	/** Server: Zone's plug came out (grabbed off, knocked off by a hit, released, popped free, the hole closed). */
	FOnAirLeakPlugChanged OnHoleUnplugged;

	/** Server: Prop went out through Zone's hole (already removed). For the bill and the run's funny stats. */
	FOnAirLeakPropLost OnPropLostThroughHole;

	/** Server: give up Zone's plug. bLeaveLocked: a prop stays secured where it is (the caller takes it over); otherwise
	 *  it is unlocked there, at rest. A cork pops free. Why is for the log. */
	void ServerReleasePlug(EShipDamageZone Zone, bool bLeaveLocked, const TCHAR* Why);

	/** Server: Pawn pressed Jump while corked (the movement component, on the move that carries the press). */
	void ServerNotifyCorkJump(APawn* Pawn);

	/** Server: everything released and forgotten (MissionStart). */
	void ServerResetAll(const TCHAR* Why);

	/** "Leak | CabinPort leaking (burst) | Hold plugged: bag L-02 | Nose corked: Jake" (empty when nothing leaks or plugs). */
	void GetDebugLines(TArray<FString>& OutLines) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leak")
	FAirLeakTuning Tuning;

private:

	bool HasServerAuthority() const;
	double GetServerNow() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void OnRep_Zones();

	/** Every machine: the hole point and its into-cabin normal per zone (from the placed zone actors, refreshed at 1 Hz). */
	void RefreshHoles(double Now);
	bool GetHole(EShipDamageZone Zone, FVector& OutPoint, FVector& OutNormal) const;

	/** Server: hole open / leak / burst / docking / hits per zone. */
	void ServerUpdateZones(double Now);

	/** Server: the ship sits at the destination's clamps (leaks stop). */
	bool IsShipDocked() const;

	/** Server: pull every loose body; take the ones that reach a hole. */
	void ServerPullBodies(float DeltaSeconds, double Now);

	/** Server: Body reached Zone's hole: lose it or plug the hole with it. */
	void ServerTakeBody(EShipDamageZone Zone, UPrimitiveComponent* Body, const FVector& ClosestPoint);
	void ServerLoseThroughHole(EShipDamageZone Zone, AActor* Prop);
	void ServerPlugWithProp(EShipDamageZone Zone, AActor* Prop, const FVector& ClosestPoint);

	/** Server: plugs whose prop was grabbed off or unlocked by someone else end here. */
	void ServerCheckPlugs();

	/** Server: cork walking players against leaking holes; wriggle and break checks. */
	void ServerUpdateCorks(double Now);

	/** Server: the per-zone leak mood clocks (ApplyCabinMood to everyone aboard). */
	void ServerTickLeakMoods(float DeltaSeconds);

	/** Server: a passenger's bag plugged a hole: its owner's mood, once per bag per mission. */
	void ServerChargeBagPlug(AActor* Bag);

	/** Server: write a zone, broadcast, replicate. */
	void ServerSetZone(EShipDamageZone Zone, const FAirLeakZoneNetState& NewState);

	/** Any side: OnLeakChanged for every zone that differs from what was last reported. */
	void BroadcastChanges();

	/** Local debug draw (console ttm.Leak.Show 1). */
	void DrawDebug() const;

	UPROPERTY(ReplicatedUsing = OnRep_Zones)
	TArray<FAirLeakZoneNetState> Zones;

	/** Any side: what OnLeakChanged last reported. */
	TArray<FAirLeakZoneNetState> LastBroadcastZones;

	/** Every machine: cached hole points. */
	TArray<FVector> HolePoints;
	TArray<FVector> HoleNormals;
	TArray<bool> bHasHole;
	double NextHoleRefreshTime = 0.0;

	/** Server: per zone, last seen damage state and hit serial (burst on going Holed, plugs off on a hit). */
	TArray<EShipZoneState> LastDamageState;
	TArray<uint8> LastHitSerial;
	bool bServerSeeded = false;

	/** Server: per zone, what the plugging prop's "grab releases lock" was before we plugged it (restored on release). */
	TArray<bool> PlugPrevGrabReleasesLock;

	/** Server: per zone, where the plugging prop was locked (MissionStart unlocks it only if nothing moved it since). */
	TArray<FVector> PlugPinnedLocation;

	/** Server: a corked pawn's wriggle (Jump) started at this time (< 0 = not wriggling), per zone. */
	TArray<double> CorkWriggleStart;

	/** Server: when each popped-free pawn may be corked again. */
	TMap<TWeakObjectPtr<APawn>, double> CorkCooldownUntil;

	/** Server: seconds of leaking per zone toward the next mood tick (paused while not leaking, reset when not Holed). */
	TArray<float> LeakMoodClock;

	/** Server: bags (by manifest id) that already cost their owner mood this mission. */
	TSet<FName> BagPlugCharged;

	/** Server: the pulled-body list (refreshed at 10 Hz while anything leaks). */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> CachedBodies;

	/** Server: per cached body, the zones (bit = zone index) whose hole it can see. */
	TArray<uint8> CachedBodyHoleMask;
	double NextBodyRefreshTime = 0.0;
	bool bLoggedBodyCap = false;
	int32 PeakPulledBodies = 0;
	bool bWasLeaking = false;

	/** Server: the pull census was logged for this leak (reset when no hole leaks). */
	bool bLoggedPullCensus = false;

	/** Server: counts for the log and the debug line. */
	int32 LostCount = 0;
	int32 PlugCount = 0;
	int32 CorkCount = 0;
};
