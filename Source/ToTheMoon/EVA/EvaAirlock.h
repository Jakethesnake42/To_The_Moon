// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EVA/EvaTypes.h"
#include "Flight/ShipNavTypes.h"
#include "Mission/MissionTypes.h"
#include "EvaAirlock.generated.h"

class ACharacter;
class AHoldDoor;
class APlayerController;
class UAudioComponent;
class UBoxComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  The EVA airlock room (Docs/EVA_Plan.md "The airlock room", F6a): the inner wheel door, the outer hatch, the room's
 *  interior volume, the replicated cycle and every refusal rule. The controls are separate Use targets linked to it
 *  (AEvaAirlockControl: the inner wheel on each side, the CYCLE panel inside and its twin on the hold side). The walls
 *  are level geometry; this actor brings the doors, their collision and the room volume.
 *
 *  Placing: pivot = the room's floor centre, actor +X points OUT of the ship through the outer hatch (the hatch is on the
 *  +X face, the inner door on the -X face). The room is 2.5 x 2.1 x 2.5 m (the art's SM_Airlock_Room). With the art
 *  (Art/FirstPlayable/README.md "EVA") the pivot is AF (20, -150, 0) and +X is AF -Y: in Lvl_CargoRun world
 *  (-350, -510, 35), yaw 180. One airlock per level (Get finds the first).
 *
 *  Art (F6a, soft paths, each piece skipped until imported; the placeholders stay until then): the inner door frame
 *  (ArtFrame = the art's AF frame) with its leaf on Hinge (yaw 0 shut / InnerDoorArtOpenYawDeg open), the two wheels on
 *  the leaf (they spin while someone holds a wheel control), the porthole frost (1 / 2 / 3 at 30 / 60 / 90 % of the cycle
 *  out), the four seal lenses (SAFE green / VACUUM red, both faces); the outer hatch frame with its leaf on Hinge and the
 *  HOME lamp (lit while the hatch is open). The room shell, the hold segment and the exterior are level geometry.
 *
 *  Server: the inner door seal, the cycle and the hatch (Pressurised -> Depressurising 5 s -> HatchOpen ->
 *  Repressurising 5 s), the rules (hatch only in Flight; inner door open; an unsuited person in the room; a suited
 *  person not clipped on; a clipped spacewalker outside), MissionStart reset, the arrival hook (nav Docking:
 *  ArrivalReelIn through the physics bridge; nav Docked: anyone still outside is set down in the room and the hatch
 *  shuts). Every machine: the door leaves swing and the blockers switch from the replicated state; the PA lines; sounds.
 *  The safe cycle is free (Economy decision 3).
 *
 *  Ship layout L2 (Docs/ShipLayout_Plan.md section 5, "the hold is the airlock"): set OuterDoor to the level's AHoldDoor
 *  (the rear cargo door). Then the room box is fitted over the whole hold (from the inner door to the rear door's plane,
 *  HoldRoomHalfWidthCm x HoldRoomHeightCm), the airlock's own hatch leaf, blocker and art are off, and the CYCLE drives the
 *  rear door: the cycle out ends with the door unlatched and sliding open (the hold vented, AHoldDoor::IsAirlockVented),
 *  the cycle in shuts it, latches it and repressurises. The hatch plane is the rear door's; set-downs land in the hold
 *  by the rear door. Art in hold mode: only the inner door (frame, leaf, wheels, seal lenses) on bulkhead A; the old room,
 *  outer hatch frame and leaf and the porthole frost are never shown (SM_Airlock_Room / _OuterHatch_* are retired), and
 *  the HOME lamp sits on SM_ShipExt_RearDoorRing's HomeLamp socket (RearDoorRing, or found by its mesh).
 *  Place the actor so its inner door sits on bulkhead A's InnerDoor socket with +X pointing aft, out
 *  of the rear door. The LOOSE CARGO count (anything loose in the hold) lights the CYCLE panels' fourth lamp and warns
 *  everyone when a cycle out starts with loose things in there (it never refuses).
 */
UCLASS()
class TOTHEMOON_API AEvaAirlock : public AActor
{
	GENERATED_BODY()

public:

	AEvaAirlock();

	virtual void Tick(float DeltaSeconds) override;

	/** The first airlock in the world, or null. Any side. */
	static AEvaAirlock* Get(const UObject* WorldContextObject);

	/** The airlock whose room contains WorldPoint, or null. Any side. */
	static AEvaAirlock* FindContaining(const UObject* WorldContextObject, const FVector& WorldPoint);

	/** Any side: is the point inside the room volume? */
	bool ContainsPoint(const FVector& WorldPoint) const;

	/** The airlock tuning (the airlock's replicated copy, or the mission template defaults without an airlock). Any side. */
	static FEvaAirlockTuning GetTuningFor(const UObject* WorldContextObject);

	const FEvaAirlockNetState& GetNetState() const { return NetState; }
	const FEvaAirlockTuning& GetTuning() const { return Tuning; }

	/** Any side: the outer hatch is open (the room is vacuum). */
	bool IsHatchOpen() const { return NetState.Cycle == EEvaAirlockCycle::HatchOpen; }

	/** Any side: the inner door is shut and sealed. */
	bool IsInnerSealed() const { return NetState.bInnerSealed; }

	/** Any side: a cycle step (out or in) is running. */
	bool IsCycling() const;

	/** Any side: 0..1 through the running cycle step (0 when none runs). */
	float GetStepProgress01() const;

	/** Any side, cosmetic: a wheel control (By) is being held, or was let go. The door art's wheels spin while any is. */
	void SetWheelTurning(const UObject* By, bool bTurning);

	/** Any side: the inner door art (frame and leaf, which carry the wheels and the seal lamps) is on. */
	bool HasDoorArt() const { return bDoorArt; }

	/** Any side: the rear cargo door this airlock uses as its outer hatch (ship layout L2), or null (F6a's own hatch). */
	AHoldDoor* GetOuterDoor() const { return OuterDoor; }

	/** Any side: the inner wheel door's doorway centre (its blocker box; the actor's +X points aft, away from the cabin).
	 *  Stage 13: passengers on shore leave wait in front of it while it is sealed. */
	FVector GetInnerDoorCentre() const;

	/** Any side: the hold has no air (the rear door is the hatch and the cycle has it vented). */
	bool IsHoldVented() const;

	/** Any side (replicated, 2 Hz): loose things in the room (unstrapped manifest crates, bags, the cart, tools off their
	 *  hooks; not cups, not anything in a player's hands). The LOOSE CARGO lamp is lit while it is above 0. */
	int32 GetLooseCargoCount() const { return LooseCargoCount; }

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Any side: the outer hatch's centre and the unit vector out of the ship through it (for physics-netcode's
	 *  "crossing the open hatch" test). */
	void GetHatchPlane(FVector& OutCentre, FVector& OutOutwardNormal) const;

	/** Any side: where a pawn is set down inside the room (the arrival set-down, MissionStart, EvaIn): the first spot,
	 *  searching from Slot, that no other character stands on (so set-downs made one after another never stack; 9 spots
	 *  in the room, then the plain slot). Ignore is the pawn being moved. And the spot just outside the hatch (EvaOut when
	 *  there are no rails). Capsule centre heights. */
	FVector GetInsideSetDownLocation(int32 Slot = 0, const AActor* Ignore = nullptr) const;
	FVector GetOutsideLocation() const;

	// ---- Rules (any side: replicated state and local overlaps, so the HUD warning matches the server) ----

	/** Would CYCLE be refused now? Refusals start "[Ship]". */
	bool GetCycleRefusal(FText& OutRefusal) const;

	/** Would the wheel be refused now (seal when unsealed, unseal when sealed)? */
	bool GetWheelRefusal(FText& OutRefusal) const;

	/** Characters (crew and passengers) whose capsule centre is in the room. */
	void GetCharactersInRoom(TArray<ACharacter*>& OutCharacters) const;

	// ---- Server ----

	/** Server: CYCLE pressed (opens or closes). bSkipTimer = the step finishes at once (EvaCycle); bForce = no rules. */
	bool ServerPressCycle(APlayerController* By, FText& OutRefusal, bool bSkipTimer = false, bool bForce = false);

	/** Server: the wheel finished its hold: seal when unsealed, unseal (and open) when sealed. */
	bool ServerToggleInnerSeal(APlayerController* By, FText& OutRefusal, bool bForce = false);

	/** Server: set the state outright (debug, the arrival hatch close, MissionStart). */
	void ServerForceState(EEvaAirlockCycle Cycle, bool bInnerSealed, const TCHAR* Why);

	/** Server: the refusal buzz at a control, on every machine. */
	void ServerBuzz(const FVector& At);

	// ---- Crew (any side) ----

	/** Every crew character with a suit component: who is outside, clipped or adrift (clipped = a planned EVA). */
	static void CountCrewOutside(const UObject* WorldContextObject, int32& OutClipped, int32& OutAdrift);

	/** Stage 11: everyone outside the ship (crew and passengers; from the replicated outside state, so any side): the
	 *  total, how many are passengers, and how many are adrift (not clipped on). */
	static void CountPeopleOutside(const UObject* WorldContextObject, int32& OutTotal, int32& OutPassengers, int32& OutAdrift);

	/** "CREW OUTSIDE: 2" (the HUD draws it Hazard Red when anyone is adrift) for the seated pilot's panel; with passengers
	 *  out (stage 11) "2 outside (1 passenger): ..."; false when nobody is outside. */
	static bool BuildPilotPanelLine(const UObject* WorldContextObject, FString& OutLine);

	/** Stage 11: the rear door is open (popped or blown) while the ship flies (nav mode Flight). Any side. */
	bool IsRearDoorOpenInFlight() const;

	/** Stage 11: the wheel's seal hold now: InnerSealAgainstDraftSeconds against the draft of an open rear door in flight,
	 *  else InnerSealSeconds. Any side. */
	float GetInnerSealSecondsNow() const;

	/** Any side (replicated): who the arrival reel-in hauled in by the tether this mission, in order (the results'
	 *  "Hauled in by the tether: <name>" funny stat; cleared at MissionStart). */
	const TArray<FString>& GetHauledInNames() const { return HauledInNames; }

	// ---- Stage 9: the Express Disembarkation lever (AExpressDisembarkationLever; Docs/PassengerExtras_Plan.md section 6) ----

	/** Any side (replicated): the lever's gauge, cycle count and auto cycle in. */
	const FEvaLeverNetState& GetLeverState() const { return LeverState; }

	/** Any side: the air gauge, 0 (just emptied) .. 1 (full), and the seconds until it is full again (0 when full). */
	float GetLeverGauge01() const;
	float GetLeverRefillSecondsLeft() const;

	/** Any side: would the lever be refused now? Not in Flight ("Docked: please use the door like a normal airline." /
	 *  "Not during launch."), the hold already open to space (rear door open, cycling, vented, a burst running), the
	 *  blowout's warning sounding, or (unless bSkipGauge) the gauge still refilling. Refusals start "[Ship]". */
	bool GetLeverRefusal(FText& OutRefusal, bool bSkipGauge = false) const;

	/** Server: the lever was pulled (its 2 s hold finished; By may be null for debug). Inner door sealed: the hold-only
	 *  burst (cause Lever), then the hold is left exactly as after a CYCLE out (HatchOpen, vented) with the auto cycle in
	 *  armed. Inner door open: the stage 11 burst with the cabin open (cause Interlock), then it behaves as a blowout
	 *  (the airlock stays Pressurised with the rear door open; CYCLE or the door button shuts it). Either way the gauge
	 *  empties and the recharge fee for this cycle is billed. bSkipGauge: AirlockLever (the other refusals stand). */
	bool ServerLeverCycle(APlayerController* By, FText& OutRefusal, bool bSkipGauge = false);

	/** Server: the gauge full now (AirlockRefill). */
	void ServerLeverRefill(const TCHAR* Why);

	/** "Lever: gauge 41/60 s | cycles 1 (next 250) | interlock OPEN" on passenger and mixed runs while in flight or after
	 *  a lever cycle; empty otherwise (debug HUD). */
	static FString BuildLeverDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	/** AirlockStatus: the gauge, cycles this mission, the next fee, the interlock, the auto cycle in. */
	void GetLeverDebugLines(TArray<FString>& OutLines) const;

	// ---- Debug (not in Shipping) ----

	/** "EVA suits 1/2 | inner SEALED | hatch OPEN | Zib: float, tether 12/25 m LOCK off | puffs 4/6 | Kit: adrift" when anything
	 *  EVA is going on; empty otherwise. */
	static FString BuildDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	/** EvaStatus: the airlock, the lockers, every crew member's suit and tether, the physics bridge. */
	static void GetDebugLines(const UObject* WorldContextObject, TArray<FString>& OutLines);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_NetState();

	/** Every machine: a new lever cycle (Gibby's "thank you" and the jingle; seeded at BeginPlay, silent at MissionStart). */
	UFUNCTION()
	void OnRep_LeverState();

	/** Server: the sealed lever cycle's auto cycle in is due (Tick): CYCLE in now unless the cycle in's own refusals
	 *  hold (a line out past the door, someone in the doorway): then it waits and tries again. */
	void ServerTryLeverAutoCycleIn();

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBuzz(FVector_NetQuantize At);

	/** Server: copies the tuning from the mission template. */
	void LoadTuning(EMissionRunType RunType);

	/** Server: NetState changed: bump ChangeCount, replicate, apply here. */
	void CommitState(const TCHAR* Why);

	/** Every machine: the F6a art on its sockets, if imported (idempotent; OnConstruction and BeginPlay). */
	void ApplyArt();

	/** Every machine, per frame: the art's leaves, wheels, frost and lamps from the state. */
	void RefreshArtPose(float DeltaSeconds);

	/** Every machine: blockers, sounds and PA from the current state (server in CommitState, clients in OnRep). */
	void ApplyState();

	/** Server: the running step is over: next state. */
	void ServerFinishStep();

	/** Server and every machine: watch the nav mode (the arrival hooks, the PA). */
	void WatchNavMode();

	/** Server: put everyone still outside in the room (Docked: the physics reel-in missed them; MissionStart: nobody is
	 *  left in space). bQuiet (MissionStart): unclip and move them ourselves, no "Hauled in" line. */
	void ServerSetDownEveryoneOutside(bool bQuiet);

	/** Server, 4 Hz in space: anything loose that goes out through the outer hatch is lost overboard (Docs/EVA_Plan.md:
	 *  cargo through the launch sequence's LoseOverboard, tools billed as in F5, cups destroyed, other props parked
	 *  hidden). An item in a player's hands is never lost; let go past the hatch, it is (the F5 B4 rule). The crossing
	 *  is remembered until the item is seen back inside. Safety net: a loose item that falls well below the ship or
	 *  strays 60 m from it is lost too, however it got there. */
	void ServerCheckHatchOverboard();

	/** Any side: the server clock. */
	double GetServerNow() const;

	/** Every machine (OnConstruction, BeginPlay): with OuterDoor set, fits the room box over the hold, moves the hatch
	 *  blocker (the doorway box), the set-down spots and the hatch plane to the rear door, and turns the own hatch off. */
	void FitToOuterDoor();

	/** Every machine (ApplyArt, hold mode): the HOME lamp on the rear door ring's HomeLamp socket; false = no ring. */
	bool PlaceHomeLampOnRing();

	/** Server, 2 Hz: LooseCargoCount from what is loose in the room. */
	void ServerUpdateLooseCargo();

	/** Server: a "[Ship] ..." line on every player's screen. */
	void ServerTellEveryone(const FString& Line) const;

	/** Server: physics-netcode set a spacewalker down in the room at the docking brake (UEvaTetherComponent). */
	void HandleArrivalSetDown(ACharacter* Character);

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock")
	TObjectPtr<USceneComponent> Root;

	/** The room's interior volume (query only, no collision response: a pawn's capsule centre inside = in the room). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock")
	TObjectPtr<UBoxComponent> RoomBox;

	/** The inner door's hinge (on the -X wall) and leaf (a round door, NoCollision: it swings). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Inner Door")
	TObjectPtr<USceneComponent> InnerDoorHinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Inner Door")
	TObjectPtr<UStaticMeshComponent> InnerDoorLeaf;

	/** Static stand-in for the shut inner door's collision: blocks everything while sealed, nothing while open. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Inner Door")
	TObjectPtr<UBoxComponent> InnerDoorBlocker;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Outer Hatch")
	TObjectPtr<USceneComponent> OuterHatchHinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Outer Hatch")
	TObjectPtr<UStaticMeshComponent> OuterHatchLeaf;

	/** Static stand-in for the shut hatch's collision: blocks everything unless the hatch is open. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Outer Hatch")
	TObjectPtr<UBoxComponent> OuterHatchBlocker;

	/** Set-down spot in the room (capsule centre) and the spot just outside the hatch. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock")
	TObjectPtr<USceneComponent> InsideSpot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock")
	TObjectPtr<USceneComponent> OutsideSpot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock")
	TObjectPtr<UTextRenderComponent> Label;

	// ---- Art (F6a; every piece hidden until its mesh is imported) ----

	/** The art's airlock frame (AF): the inner door's axis on the hold wall's inner face, floor level, +X toward the nose. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<USceneComponent> ArtFrame;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> InnerDoorFrameArt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> InnerDoorLeafArt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> InnerWheelHoldArt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> InnerWheelRoomArt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> FrostArt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> SealLensSafeHold;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> SealLensSafeRoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> SealLensVacuumHold;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> SealLensVacuumRoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> OuterHatchFrameArt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> OuterHatchLeafArt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Airlock|Art")
	TObjectPtr<UStaticMeshComponent> HatchHomeLampArt;

	// ---- Ship layout L2: the hold is the airlock ----

	/** The rear cargo door (the placed AHoldDoor): set = it is this airlock's outer hatch and the room is the hold. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Airlock|Hold")
	TObjectPtr<AHoldDoor> OuterDoor;

	/** The placed rear door ring (the actor showing SM_ShipExt_RearDoorRing): the HOME lamp goes on its HomeLamp socket.
	 *  Empty = found by its mesh. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Airlock|Hold")
	TObjectPtr<AActor> RearDoorRing;

	/** The hold's half width and full height for the room box (cm; the 4 m tube is 340 tall at the crown). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Hold", meta = (ClampMin = "50", Units = "Centimeters"))
	float HoldRoomHalfWidthCm = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Hold", meta = (ClampMin = "100", Units = "Centimeters"))
	float HoldRoomHeightCm = 340.0f;

	/** The room box ends this far inside the rear door's plane (cm): the doorway band where a pawn neither floats nor
	 *  walks (physics-netcode's hatch exit depth is measured from the plane). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Hold", meta = (ClampMin = "0", Units = "Centimeters"))
	float HoldRoomEndsShortOfDoorCm = 10.0f;

	/** The rear doorway's half size (cm: through the wall, across, up): "someone's in the doorway" for the CYCLE in. The
	 *  opening is 180 x 230. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Hold")
	FVector RearDoorwayExtent = FVector(20.0f, 90.0f, 115.0f);

	/** Set-downs (arrival, MissionStart, EvaIn) land this far inside the rear door (cm), spread across the hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Hold", meta = (ClampMin = "60", Units = "Centimeters"))
	float SetDownInsideDoorCm = 150.0f;

	// ---- Look ----

	/** Placeholder: hinge yaw when the inner door is open (degrees; the leaf swings into the hold). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Look")
	float InnerDoorOpenYawDeg = -100.0f;

	/** Placeholder: hinge yaw when the outer hatch is open (degrees; it swings out into space). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Look")
	float OuterHatchOpenYawDeg = 100.0f;

	/** Art: the inner door leaf's yaw on the frame's Hinge socket when open (README: +100, into the hold). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Look")
	float InnerDoorArtOpenYawDeg = 100.0f;

	/** Art: the hatch leaf's yaw on the hatch frame's Hinge socket when open (README: +110, outward). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Look")
	float OuterHatchArtOpenYawDeg = 110.0f;

	/** Art: how fast the door wheels spin while someone holds a wheel control (README: 3 turns over the 2 s hold). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Look", meta = (ClampMin = "0"))
	float WheelSpinDegPerSecond = 540.0f;

	// ---- Sounds (every machine; each default is soft-loaded at BeginPlay, the F6a name first, then the old one) ----

	/** The 5 s cycle out, at the room's centre. Default SFX_CycleOut, else SFX_SteamHiss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> CycleOutSound;

	/** The 5 s cycle in, at the room's centre. Default SFX_CycleIn, else SFX_SteamHiss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> CycleInSound;

	/** At the hatch when it opens / shuts. Default SFX_HatchOpen / SFX_HatchClose, else SFX_HoldDoorLatch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> HatchOpenSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> HatchCloseSound;

	/** At the inner door when its leaf starts to swing. Default SFX_DoorSwing (none before it is imported). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> DoorSwingSound;

	/** At the inner door when it is shut and sealed. Default SFX_DoorSeal, else SFX_HoldDoorLatch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> DoorSealSound;

	/** At the inner door while someone turns a wheel (stopped when they let go). Default SFX_DoorWheel (none before). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> DoorWheelSound;

	/** The refusal buzz ("INNER DOOR OPEN"). Default SFX_AirlockBuzz, else SFX_LaunchKeyBuzzer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> BuzzSound;

	/** Stage 9: the Express Disembarkation jingle at the rear door after a lever cycle (with Gibby's PA line). Default
	 *  SFX_ExpressJingle (none until imported). The burst's bang is the rear door's own pop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Airlock|Sound")
	TObjectPtr<USoundBase> ExpressJingleSound;

	// ---- Replicated state ----

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FEvaAirlockNetState NetState;

	UPROPERTY(Replicated)
	FEvaAirlockTuning Tuning;

	UPROPERTY(Replicated)
	TArray<FString> HauledInNames;

	/** Server-counted, replicated: loose things in the room (the LOOSE CARGO lamp). */
	UPROPERTY(Replicated)
	uint8 LooseCargoCount = 0;

	/** Stage 9: the Express Disembarkation lever's gauge, cycles and auto cycle in. */
	UPROPERTY(ReplicatedUsing = OnRep_LeverState)
	FEvaLeverNetState LeverState;

private:

	/** Every machine: what the sounds and PA last showed (seeded in BeginPlay, Docs/Gotchas.md one-shot rule). */
	uint8 ShownChangeCount = 0;
	uint8 ShownHatchOpenCount = 0;
	EEvaAirlockCycle ShownCycle = EEvaAirlockCycle::Pressurised;
	bool bShownInnerSealed = false;
	bool bShownSeeded = false;

	/** Every machine: the unit vector out of the ship through the hatch (the rear door's outward normal in hold mode). */
	FVector HatchOutward = FVector::ForwardVector;
	bool bHatchOutwardSet = false;

	/** Server: the LOOSE CARGO count's timer. */
	FTimerHandle LooseCargoTimerHandle;

	/** Server: the UEvaTetherComponent::OnArrivalSetDown binding. */
	FDelegateHandle ArrivalSetDownHandle;

	/** Server: the hatch overboard check's timer and, per loose item, its last centre and whether it went out through
	 *  the hatch (sticky until it is seen back inside: lost once it is loose and clear of the ship). */
	FTimerHandle HatchOverboardTimerHandle;
	struct FHatchOverboardTrack
	{
		FVector LastCentre = FVector::ZeroVector;
		bool bOutThroughHatch = false;
		/** Seen inside the ship or the room on this trip to space (only those meet the safety net: crates waiting at a
		 *  dock elsewhere in the level never do). */
		bool bWasAboard = false;
	};
	TMap<TWeakObjectPtr<AActor>, FHatchOverboardTrack> HatchOverboardTracks;
	double LastHatchOverboardCheckTime = -1.0;

	/** Every machine: the last nav mode seen (arrival hooks, PA). */
	EShipNavMode LastNavMode = EShipNavMode::Parked;
	bool bNavSeen = false;

	/** Every machine: the door leaves' swing (0 shut .. 1 open). */
	float InnerDoorOpen01 = 1.0f;
	float OuterHatchOpen01 = 0.0f;

	/** Every machine: which art is on, and the swappable art meshes (frost 1-3, lens and lamp off / on). */
	bool bDoorArt = false;
	bool bHatchArt = false;
	/** Hold mode: the HOME lamp stands on the rear door ring's HomeLamp socket. */
	bool bRingHomeLamp = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> FrostMeshes;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LensGreenOff;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LensGreenOn;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LensRedOff;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LensRedOn;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> HomeLampOff;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> HomeLampOn;

	/** Every machine: what the art shows now (-1 = not yet). */
	int32 ShownFrost = -1;
	int32 ShownSealSafe = -1;
	int32 ShownHomeLamp = -1;

	/** Every machine: the wheel controls being held, the wheels' roll and its sound. */
	TArray<TWeakObjectPtr<const UObject>> WheelTurners;
	float WheelRollDeg = 0.0f;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WheelAudio;

	/** Every machine: the seal sound waits for the leaf to finish shutting. */
	bool bSealSoundPending = false;

	/** Every machine: the lever cycles the cues last played for (seeded at BeginPlay). */
	uint8 ShownLeverCycles = 0;
	bool bShownLeverSeeded = false;
};
