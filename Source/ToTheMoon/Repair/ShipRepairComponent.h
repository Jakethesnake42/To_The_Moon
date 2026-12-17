// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Repair/RepairTypes.h"
#include "Mission/MissionTypes.h"
#include "Hazards/AsteroidFieldTypes.h"
#include "Engine/NetSerialization.h"
#include "ShipRepairComponent.generated.h"

class APawn;
class APlayerController;
class ARepairTool;
class APatchPlateTool;
class AExtinguisherTool;
class ATieDownPoint;

/** F5.6: what Use on the engine bay's junction box does for a crew member now. */
enum class EJunctionBoxAction : uint8
{
	None,
	/** Holed, fuse out, the wrench in hand: hold 3 s. */
	Reseat,
	/** Holed, fuse reseated: instant, any hands. Patched. */
	Shut,
	/** Holed with the fuse out and no wrench in hand (50 %), or Dented (nothing happens): instant. */
	Smack
};

/**
 *  Inside repairs (Docs/ShipFlightDamage_Plan.md F5, stages F5a and F5b). Lives on AToTheMoonGameState next to
 *  UShipDamageComponent, so it exists on every machine without placing anything.
 *
 *  Server (owns everything):
 *   - The plate job: seats loose or carried plates that come close to a Holed hull zone's hole (SeatOnHole), runs the
 *     weld (WeldSecondsHeld 10 s held square, WeldSecondsStuck 20 s stuck; progress stays on the zone), finishes it
 *     (plate used up, SetZoneState(Patched, "Weld")), knocks plates off on a new hit on their zone, and stuck plates
 *     under TackedFraction on any felt kick (NotifyFeltKick: rock hits, glancing blows, ship motion kicks).
 *   - The fire job: each spraying extinguisher's jet counts foam seconds on a burning zone whose fire base it reaches
 *     with a clear line; the count falls back when nobody sprays; at the target SetZoneOnFire(false, "Extinguisher").
 *   - Fire moods: every passenger aboard loses MoodFireTick every MoodFireCabinEverySeconds per burning cabin and every
 *     MoodFireEngineBayEverySeconds while the engine bay burns; a passenger in the foam jet loses MoodFoamed.
 *   - Refusals: every job refuses a burning zone ("Too hot!") and anything after the bill froze ("The yard has it now").
 *   - MissionStart: every tool home and refilled (ARepairToolHome::ResetTools replaces lost ones), every zone's job reset.
 *  Every machine: one replicated FShipZoneRepairNetState per zone and the tuning; Gibby's PA lines (first fire, first
 *  weld of the run) are played locally from replicated changes.
 *  F5c (physics-netcode): IsLeakSuppressed feeds UShipDamageComponent::IsZoneLeakingAir; ServerSeatPlate takes over a
 *  plate the leak sucked onto a hole.
 *  F5d (server decides, every machine reads the replicated zone state):
 *   - Tape (F5.5): ServerTapeHole from the hole's Use box (3 s hold with the roll). Taped = no leak until
 *     TapeEndServerTime (60 s); the last 10 s it flutters; any hit on the ship or felt kick peels every tape at once; a
 *     weld over it clears it. The zone stays Holed (bills "hole (taped over)").
 *   - Junction box (F5.6): wrench Reseat (3 s, sparks stop) then Shut (Patched); or Smack (50 %, rolled here: Patched, or
 *     a ZAP: shoved, drops what it holds, 3 s lockout for that player). Should: an engine bay fire put out with the fuse
 *     still out relights after FireRelightSeconds.
 *   - Rail (F5.7): the first hit that leaves the hold Dented or Holed pops the tie-down nearest the hold zone actor's
 *     popped tie-down (bUsePoppedTieDown, cargo level) and lets go of the crate strapped there (a small hop). The point
 *     takes the wrench bolt job (3 s) instead of a strap; refused with a crate on it.
 */
UCLASS(ClassGroup = (Damage), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UShipRepairComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UShipRepairComponent();

	/** The repair component on the world's game state. Any side. */
	static UShipRepairComponent* Get(const UObject* WorldContextObject);

	// ---- Any side ----

	/** This mission's numbers (replicated: the prompts and the held-tool strip read them on clients). */
	const FShipRepairTuning& GetTuning() const { return Tuning; }

	/** One zone's job (defaults before the first replication). */
	const FShipZoneRepairNetState& GetZoneRepair(EShipDamageZone Zone) const;

	/** The hole is sealed by a repair: a seated plate or live tape (UShipDamageComponent::IsZoneLeakingAir asks this).
	 *  Plugs are not a seal: F5c's UAirLeakComponent handles them. */
	bool IsLeakSuppressed(EShipDamageZone Zone) const;

	/** Zone's hole is taped over right now (F5d sets it; the bill says "hole (taped over)"). */
	bool IsZoneTaped(EShipDamageZone Zone) const;

	/** Seconds until Zone's tape peels (-1 when it is not taped). Any side (game state server time). */
	float GetTapeSecondsLeft(EShipDamageZone Zone) const;

	/** Zone's tape is in its last TapeFlutterSeconds: the flap flutters, the hiss creeps back, it can be re-taped. */
	bool IsTapeFluttering(EShipDamageZone Zone) const;

	/** Why Roll cannot tape Zone's hole now (empty = it can): GetHoleCoverRefusal, a plate on it, taped and holding, an
	 *  empty roll. Any side. */
	FText GetTapeRefusal(EShipDamageZone Zone, const ARepairTool* Roll) const;

	/** What Use on the junction box does for Pawn now (any side, replicated state). */
	EJunctionBoxAction GetBoxActionFor(const APawn* Pawn) const;

	/** Why Action on the box is refused for User now (empty = it isn't): burning, the bill froze; on the server also the
	 *  smack lockout after a zap. */
	FText GetBoxRefusal(EJunctionBoxAction Action, const APlayerController* User) const;

	/** Point (an ATieDownPoint) is the popped rail point now. Any side. */
	static bool IsTieDownPopped(const AActor* Point);

	/** Why Pawn cannot bolt the popped rail at Point now (empty = it can): no wrench, a crate on it, the bill froze. */
	FText GetRailBoltRefusal(const AActor* Point, const APawn* Pawn) const;

	/** A crate (not a tool) sits on the tie-down at Point. Any side (replicated crate bodies). */
	static bool IsCrateOnRail(const AActor* Point);

	/** Server time now (AGameStateBase::GetServerWorldTimeSeconds): the tape's clock. Any side. */
	double GetServerNow() const;

	/** Why a plate (or tape) cannot go on Zone's hole now: GetJobRefusal(Zone, true), or something plugs the hole
	 *  ("Something's in the way": UAirLeakComponent::IsZonePlugged). Empty = it can. */
	FText GetHoleCoverRefusal(EShipDamageZone Zone) const;

	/** Why a job on Zone is refused now (empty = it isn't): the bill froze; with bFireBlocks, the zone burns. */
	FText GetJobRefusal(EShipDamageZone Zone, bool bFireBlocks) const;

	/** Welds completed this run (the PA's first-weld line, the results' funny stats later). */
	int32 GetWeldsThisRun() const { return WeldsThisRun; }

	/** "Repair | CabinPort Holed: plate held, weld 40% | Ext AFT 9.5 s FWD 12 s | plates 2/3" ("" with nothing to say). */
	static FString BuildRepairLine(const UObject* WorldContextObject);

	/** The held-tool strip for Pawn (any side): "Extinguisher 9.5 s", "Welder: cable 6/9 m", "Tape 3/4", "Patch plate".
	 *  bOutAmber: the cable is nearly out, or the can is empty. False with no repair tool in hand. */
	static bool BuildHeldToolLine(const APawn* Pawn, FString& OutLine, bool& bOutAmber);

	/** The Next step hint for a crew member in flight: a fire first, then a hull breach ("" when there is none). */
	static FString BuildNextStepHint(const UObject* WorldContextObject);

	// ---- Server ----

	/** Server: tools register themselves (BeginPlay / EndPlay). */
	void RegisterTool(ARepairTool* Tool);
	void UnregisterTool(ARepairTool* Tool);

	/** Server: something the crew feels hit the ship (a rock hit or glancing blow, a hard manoeuvre kick, a lane wall
	 *  bump; not a near miss). Stuck plates under TackedFraction pop off. physics-netcode calls this for kicks the
	 *  bridges below do not see. */
	void NotifyFeltKick(FName Source);

	/** Server (F5c, physics-netcode): seat Plate on Zone's hole now (a plate the leak sucked onto the hole: release the
	 *  plug with ServerReleasePlug(Zone, true), then call this). Stuck (crooked) unless bHeldSquare. False = refused
	 *  (no plate job, not Holed, burning, the bill froze, the hole has a plate): the plate is left as it is. */
	bool ServerSeatPlate(APatchPlateTool* Plate, EShipDamageZone Zone, bool bHeldSquare = false);

	/** Server: a plate seated on Zone (SeatOnHole calls it). */
	void NotePlateSeated(EShipDamageZone Zone, APatchPlateTool* Plate, bool bHeldSquare);

	/** Server: Zone's plate is off (knocked off, sent home, used up). Progress stays on the zone. */
	void NotePlateRemoved(EShipDamageZone Zone, APatchPlateTool* Plate);

	/** Server: the plate on Zone is held square or not (the weld speed). */
	void NotePlateSquare(EShipDamageZone Zone, bool bHeldSquare);

	/** Server: the weld on Zone is done: the plate used up, the zone Patched. Also the RepairJob path. */
	bool FinishWeld(EShipDamageZone Zone, const TCHAR* Source);

	/** Server: Zone's fire is out (the extinguisher, or the RepairJob path). */
	bool PutOutFire(EShipDamageZone Zone, const TCHAR* Source);

	/** Server: every tool home and refilled, lost tools replaced (MissionStart, RepairReset). */
	void ResetAllTools(const TCHAR* Why);

	/** Server (F5.5): tape Zone's hole now. By's held roll loses one taping (By null: the debug path, no roll). False =
	 *  refused (GetTapeRefusal, not Holed, no plate job). */
	bool ServerTapeHole(EShipDamageZone Zone, APlayerController* By, const TCHAR* Source);

	/** Server: Zone's tape peels off (60 s, a hit, a kick). The zone actor plays the peel from the replicated change. */
	void PeelTape(EShipDamageZone Zone, const TCHAR* Why);

	/** Server (F5.6): By does Action on the junction box (checked again here). */
	bool ServerBoxAction(EJunctionBoxAction Action, APlayerController* By);

	/** Server (F5 art pass): a Use hold on Zone's tape job (bWrench false) or wrench job (true) started or stopped: the
	 *  replicated bTaping / bWrenching every machine's zone actor plays the rips or the ratchet from. Cosmetic only. */
	void SetJobSoundCue(EShipDamageZone Zone, bool bWrench, bool bOn);

	/** Server: a one-shot F5 sound (SFX_<Name>) at At on every machine (an unreliable multicast: cosmetic only, a lost
	 *  one is a missed sound). For server-only events: the empty "pfft", the cable yank, foam on a passenger. */
	void ServerPlaySfx(FName Name, const FVector& At);

	/** Server: the box's steps (also the RepairJob path). */
	bool ReseatFuse(const TCHAR* Source);
	bool ShutBox(const TCHAR* Source);

	/** Server (F5.7): pop the hold's tie-down rail (the first hold hit; bForce: the debug path, again after a bolt). */
	bool PopRail(const TCHAR* Why, bool bForce = false);

	/** Server: bolt the popped rail back (the wrench job at the tie-down point, or RepairJob). */
	bool BoltRail(const TCHAR* Source);

	/** Server (F3's ShipDamage debug command): Taped / NoTape on Zone, Rail / NoRail on the hold. */
	void DebugSetTape(EShipDamageZone Zone, bool bTaped, TArray<FString>& OutLines);
	void DebugSetRail(bool bPopped, TArray<FString>& OutLines);

	/** Server (debug, not in Shipping): Status, Give <tool>, Job <Zone> [weld|tape|box|fire|rail], Reset. */
	void RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines);

	/** Any side: RepairStatus lines as this machine sees them. */
	void GetDebugLines(TArray<FString>& OutLines) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Gibby's F5 PA lines (local, every machine). */
	UPROPERTY(EditAnywhere, Category = "Repair|PA")
	FText PASpeaker;

	UPROPERTY(EditAnywhere, Category = "Repair|PA")
	FText FirstFirePALine;

	UPROPERTY(EditAnywhere, Category = "Repair|PA")
	FText FirstWeldPALine;

	/** The first hole leaking air this run, and a bag plugging a hole (from UAirLeakComponent's replicated zones). */
	UPROPERTY(EditAnywhere, Category = "Repair|PA")
	FText FirstLeakPALine;

	UPROPERTY(EditAnywhere, Category = "Repair|PA")
	FText BagPlugPALine;

	/** Seconds each line stays up; at most one F5 line every PAMinGapSeconds; none in the first PALateJoinQuietSeconds. */
	UPROPERTY(EditAnywhere, Category = "Repair|PA", meta = (ClampMin = "1", Units = "Seconds"))
	float PASeconds = 8.0f;

	UPROPERTY(EditAnywhere, Category = "Repair|PA", meta = (ClampMin = "0", Units = "Seconds"))
	float PAMinGapSeconds = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Repair|PA", meta = (ClampMin = "0", Units = "Seconds"))
	float PALateJoinQuietSeconds = 3.0f;

private:

	bool HasServerAuthority() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Server: at lift-off, tools left outside the ship are lost and billed ("Left on the dock at launch"). */
	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	/** Server: UShipDamageComponent::OnZoneHit (a new hit resets that zone's job, and is a felt kick). */
	void HandleZoneHit(EShipDamageZone Zone, EShipHitSeverity Severity, FName Source);

	/** Server: UAsteroidFieldComponent::OnRockContact (glancing blows are felt kicks; hits come through HandleZoneHit). */
	UFUNCTION()
	void HandleRockContact(const FAsteroidContactEvent& Contact);

	/** Server: binds the damage, field and ship-motion events (once each, retried until they exist). */
	void TryBindEvents();

	/** Server: the tuning for RunType from the mission template (or the code defaults). */
	void LoadTuning(EMissionRunType RunType);

	/** Server: every zone's job cleared (mission start). */
	void ResetZones();

	/** Server, every tick: seat plates, weld, foam, fire moods. */
	void ServerTick(float DeltaTime);
	void TickPlateSeats(double Now);
	void TickWelds(float DeltaTime);
	void TickFoam(float DeltaTime);
	void TickFireMoods(float DeltaTime);

	/** Server: the jet of one spraying extinguisher this tick: zones it reaches (fire base inside the cone, clear line). */
	void ApplyJet(AExtinguisherTool* Extinguisher, float DeltaTime, TArray<bool>& InOutSprayed);

	/** Server: Zone's job back to nothing (a new hit): plate off, weld 0, tape off, the fuse out again. */
	void ResetZoneJob(EShipDamageZone Zone, const TCHAR* Why);

	/** Server: every taped hole peels (any hit on the ship, any felt kick). */
	void PeelAllTape(const TCHAR* Why);

	/** Server, every tick: the tape clock, stale box and tape flags, the engine bay relight. */
	void TickTapeAndBox();

	/** Server (F5.7), every 0.1 s while the hold's tie-down is popped and not solid: bRailSolid once nothing that
	 *  physically collides overlaps the popped tie-down (the hold zone actor's IsPoppedTieDownClear). */
	void TickRailSolid(double Now);

	/** Server: the hook grab rule on every tool on its hook (a grab takes it off; a plate's grab no longer keeps its
	 *  lock). Run at the end of ResetAllTools and again on the next tick, so it wins whatever order the MissionStarted
	 *  handlers run in (the air leak's unplug restores the plug's earlier grab rule). */
	void ReapplyHookGrabRules();

	/** Server: the smack roll (F5.6). */
	void Smack(APlayerController* By);

	/** Every machine: the smack's thud, the box shake and the zap (cosmetic only: the shove is the movement component's
	 *  predicted ShoveCharacter), so a lost one costs a sound. Unreliable: a Dented box can be bonked often. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBoxSmack(bool bWorked, bool bDented, APawn* Smacker, FVector_NetQuantize10 Shove);

	/** Every machine: the PA lines from replicated changes. */
	void TickPA();

	/** Every machine: SFX_<Name> at At (ServerPlaySfx). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastRepairSfx(FName Name, FVector_NetQuantize At);

	/** Server, every tick (F5 art pass): each burning zone's size step from the spread clock. */
	void TickFireSizes();

	/** Server, every tick: each welder's replicated arc flag from who welds which plate (the buzz at its Tip). */
	void TickWelderArcs();

	void MarkDirty();

	/** Server (debug): the RepairGive command. */
	FString GiveTool(APlayerController* To, ERepairToolKind Kind);

	/** One per zone, in EShipDamageZone order. */
	UPROPERTY(Replicated)
	TArray<FShipZoneRepairNetState> Zones;

	UPROPERTY(Replicated)
	FShipRepairTuning Tuning;

	/** Server bumps it at every MissionStart (clients reset their per-run PA flags). */
	UPROPERTY(Replicated)
	uint8 RunSerial = 0;

	UPROPERTY(Replicated)
	int32 WeldsThisRun = 0;

	/** Server: the registered tools. */
	TArray<TWeakObjectPtr<ARepairTool>> Tools;

	/** Server: foam seconds per zone, fire mood timers per zone, foam mood cooldowns per passenger. */
	TArray<float> FoamSeconds;
	TArray<float> FireMoodClock;
	TMap<TWeakObjectPtr<AActor>, double> FoamMoodNextTime;
	TMap<TWeakObjectPtr<AActor>, double> PlateRefusalNoticeTime;

	/** Server: when each zone's fire relights (engine bay, F5.6 Should; 0 = not pending), and each player's smack
	 *  lockout after a zap. */
	TArray<double> RelightAt;
	TMap<TWeakObjectPtr<APlayerController>, double> SmackLockoutUntil;

	/** Server: the plate welded onto each zone (used up), so a popped patch can give it back (F5.4 Should). */
	TMap<EShipDamageZone, TWeakObjectPtr<APatchPlateTool>> WeldedPlates;
	FRandomStream TiltStream;

	/** Server: the director's and the damage component's events are bound (TryBindEvents retries until both are). */
	bool bDamageBound = false;
	bool bFieldBound = false;
	/** Server: ReapplyHookGrabRules on the next tick (after a MissionStart reset), and the next rail check time. */
	bool bReapplyGrabRulesNextTick = false;
	double NextRailCheckTime = 0.0;
	bool bMotionBound = false;
	FDelegateHandle ZoneHitHandle;

	/** Every machine: PA state. */
	double BeginPlayTime = 0.0;
	double LastPATime = -1000.0;
	uint8 SeenRunSerial = 0;
	bool bSeenRunSerial = false;
	bool bFirePAThisRun = false;
	bool bWeldPAThisRun = false;
	bool bFirePAOwed = false;
	bool bWeldPAOwed = false;
	int32 SeenWelds = 0;
	TArray<bool> SeenFire;
	bool bSeenFireInit = false;
	bool bLeakPAThisRun = false;
	bool bLeakPAOwed = false;
	bool bBagPAOwed = false;
	TArray<bool> SeenLeak;
	TArray<bool> SeenBagPlug;
};
