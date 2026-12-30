// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Mission/MissionTypes.h"
#include "Preflight/PreflightTypes.h"
#include "Flight/ShipNavTypes.h"
#include "Company/CompanyTypes.h"
#include "ToTheMoonPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UUserWidget;
class APassengerCharacter;
class ACharacter;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class TOTHEMOON_API AToTheMoonPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AToTheMoonPlayerController();

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Use: hold on things like the Ready to Launch button (E / gamepad face button left). Set on the controller Blueprint. */
	UPROPERTY(EditAnywhere, Category = "Input|Use")
	TObjectPtr<UInputAction> UseAction;

	/** How far the Use trace reaches from the camera (cm). The server allows a little extra for lag. */
	UPROPERTY(EditAnywhere, Category = "Input|Use", meta = (ClampMin = "50", Units = "Centimeters"))
	float UseReach = 250.0f;

	/**
	 *  Most time the server credits from the client's own measured hold when the press reached it late (packet loss
	 *  delays the reliable begin RPC). The actual allowance is the player's ping + 0.15 s, capped by this and by half
	 *  the target's hold time, so a hold the server saw for less than that is still refused.
	 */
	UPROPERTY(EditAnywhere, Category = "Input|Use", meta = (ClampMin = "0", ClampMax = "2", Units = "Seconds"))
	float UseHoldLagAllowanceMaxSeconds = 0.6f;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	virtual void PlayerTick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: losing the pawn ends any Use hold (continuous holds included). */
	virtual void OnUnPossess() override;

public:

	// ---- Crew body possession (physics-netcode, UToTheMoonCharacterMovementComponent::ServerAckPossessionFromMove) ----

	/** The owner's restart count, sent with each of its pawn's moves: on the controller, not the pawn, because the owner's
	 *  copy of a pawn can be culled by relevancy and come back fresh (dead, spectating far from the body), and a count on
	 *  that copy's movement component would start again at 0. Local: bumped at each ClientRestart of a pawn (4 bits). */
	uint8 CrewOwnerRestartCount = 0;
	/** Server: the newest restart count seen in this player's moves (-1: none yet). */
	int32 CrewServerRestartCountSeen = -1;

	// ---- Use interaction (see IUseInteractable) ----

	/** Local: the usable actor under the crosshair, or null. */
	AActor* GetUseFocusActor() const { return UseFocusActor.Get(); }

	/** Local: 0..1 while the Use input is held on the focused actor (always 0 for a continuous hold), -1 when not holding. */
	float GetLocalUseProgress() const;

	/** Local: the actor this player is holding Use on now (null when not holding) and that hold's number (R3: a target
	 *  fixes its hold time for one hold, on the client as on the server). */
	AActor* GetLocalUseTarget() const { return LocalUseTarget.Get(); }
	uint8 GetLocalUseHoldId() const { return LocalUseHoldId; }

	/** Local, tests only (headless scripts): the Use input's own press and release (the trace, the focus, the RPCs). */
	void TestPressUse() { OnUsePressed(); }
	void TestReleaseUse() { OnUseReleased(); }

	/** Local: display name of the keyboard/mouse key bound to UseAction in the active mapping contexts (e.g. "E"). */
	FText GetUseKeyLabel() const;

	/** Local: true if Key is bound to UseAction (the active contexts, else the default ones). The Wish Book closes on it. */
	bool IsUseKey(const FKey& Key) const;

	/**
	 *  Server: ends every player's Use hold on Target (OnUseStopped(false), the client is told). For a target that
	 *  stops being usable mid-hold, e.g. the refuel closing while someone holds the pump handle.
	 */
	static void ServerEndAllUsesOn(AActor* Target, const FString& Why);

	/** Server (stage 17 V2: blacking out): ends this player's own Use hold, if any (the target's OnUseStopped(false); the
	 *  client is told). */
	void ServerCancelOwnUse(const TCHAR* Why);

	/** Local: the latest player notice ([Ship], [Mission], [Checklist], [Cargo], [Depot] ClientMessage) if it is under NoticeSeconds old. */
	bool GetRecentNotice(FString& OutNotice) const;

	/** Local: keeps player notices for the HUD (they also still print to the console). */
	virtual void ClientMessage_Implementation(const FString& S, FName Type, float MsgLifeTime) override;

protected:

	/** Local: Use pressed / released. */
	void OnUsePressed();
	void OnUseReleased();

	/** Local: stops a local hold and tells the server how long it was held. Why is for the log. */
	void StopLocalUse(const TCHAR* Why);

	/** Local: line trace from the camera for a usable actor. */
	AActor* TraceForUsable() const;

	/** Server: start holding Use on Target (validates range and the target's own rules). HoldId tags this press. */
	UFUNCTION(Server, Reliable)
	void ServerBeginUse(AActor* Target, uint8 HoldId);

	/**
	 *  Server: the player let go of press HoldId after holding it ClientHeldSeconds on their own clock. The server
	 *  credits the client's time up to its own count + a lag allowance (see UseHoldLagAllowanceMaxSeconds).
	 */
	UFUNCTION(Server, Reliable)
	void ServerEndUse(uint8 HoldId, float ClientHeldSeconds);

	/** Owning client: the server ended press HoldId (completed, refused or cancelled); clears the local progress. */
	UFUNCTION(Client, Reliable)
	void ClientUseEnded(uint8 HoldId, bool bCompleted);

	/** Server: checks range and hold time while Use is held. */
	void ServerTickUse();

	/**
	 *  Server: ends the current hold (bCompleted runs the target's OnUseCompleted) and logs Why.
	 *  bNotifyClient = false when the client already let go.
	 */
	void ServerFinishUse(bool bCompleted, bool bNotifyClient, const FString& Why);

	/** Server: seconds of the client's own hold time the server may credit beyond its own count (ping-based, capped). */
	float GetUseHoldLagAllowance(float HoldSeconds) const;

	/** Server: is Target within reach of this player's pawn? */
	bool IsWithinUseReach(const AActor* Target) const;

	/** Server: can this player's eyes see Target (no wall in between)? Crew pawns don't block. */
	bool HasUseLineOfSight(const AActor* Target) const;

	/** Local: what the crosshair is on. */
	TWeakObjectPtr<AActor> UseFocusActor;

	/** Server, continuous holds: when the player lost sight of the target (world time), or -1 while in sight. */
	double ServerUseSightLostTime = -1.0;

	/** Local: the actor Use is being held on, since when (world time), and the id of this press. */
	TWeakObjectPtr<AActor> LocalUseTarget;
	double LocalUseStartTime = 0.0;
	uint8 LocalUseHoldId = 0;

	/** Local: when the crosshair left LocalUseTarget (world time), or -1 while it is on it. */
	double LocalUseFocusLostTime = -1.0;

	/** How long a player notice stays on screen (s). */
	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0.5", Units = "Seconds"))
	float NoticeSeconds = 4.0f;

	/** Local: the latest player notice and when it arrived (world time, -1 = none). */
	FString LastNotice;
	double LastNoticeTime = -1.0;

	/** Server: the actor this player is holding Use on, since when (world time), and the client's id for the press. */
	TWeakObjectPtr<AActor> ServerUseTarget;
	double ServerUseStartTime = 0.0;
	uint8 ServerUseHoldId = 0;
	FTimerHandle ServerUseTimerHandle;

public:

	// ---- Mission debug console commands (any player; forwarded to the server; disabled in Shipping) ----

	/** MissionStart [Cargo|Passenger|Mixed] [hangar]: starts (or restarts) a mission. Default Cargo. Straight to Boarding,
	 *  unless "hangar" is added (R2: the Hangar holds until the host pulls OPEN THE GATE or types HangarOpen). */
	UFUNCTION(Exec)
	void MissionStart(const FString& RunTypeName);

	/** MissionNext: advances to the next phase (Refuel goes to Payout, Payout completes). */
	UFUNCTION(Exec)
	void MissionNext();

	/** MissionJump <Phase>: jumps to a phase of the current run, e.g. MissionJump CargoUnload. */
	UFUNCTION(Exec)
	void MissionJump(const FString& PhaseName);

	/** MissionExpire: runs out the current phase's soft timer now (charges its late fee once). */
	UFUNCTION(Exec)
	void MissionExpire();

	/** MissionStatus: prints this client's view of the mission (phase, time, fee ledger) to the console and log. */
	UFUNCTION(Exec)
	void MissionStatus();

	/** MissionHUD: shows or hides the debug mission line on this client's screen. */
	UFUNCTION(Exec)
	void MissionHUD();

	// ---- Cargo debug console commands (any player; forwarded to the server; disabled in Shipping) ----

	/** ManifestStatus: prints this client's view of the cargo manifest (id, type, aboard, forfeited, removed). */
	UFUNCTION(Exec)
	void ManifestStatus();

	/** CargoToHold <Id|All>: teleports a crate into the hold (tests the manifest without grabbing). */
	UFUNCTION(Exec)
	void CargoToHold(const FString& IdOrAll);

	/** CargoToDock <Id|All>: teleports a crate back to its placed spot on the dock. */
	UFUNCTION(Exec)
	void CargoToDock(const FString& IdOrAll);

	/** ReadyToLaunch: same as finishing the hold on the Ready to Launch button (no range or hold time). */
	UFUNCTION(Exec)
	void ReadyToLaunch();

	// ---- Pre-flight debug console commands (any player; forwarded to the server; disabled in Shipping) ----

	/** ChecklistStatus: prints this machine's view of the checklist (signer, truth when signed and now, outcome, consequence). */
	UFUNCTION(Exec)
	void ChecklistStatus();

	/** CheckSign <Item|All>: signs an item as this player, like pressing its check button (no reach). Items: Door, Straps, Cart, Gyro, Hose. */
	UFUNCTION(Exec)
	void CheckSign(const FString& ItemName);

	/** PreflightAllDone: the server makes every item true (unplug, strap aboard crates, clamp, shut and latch, gyro on). Signs nothing. */
	UFUNCTION(Exec)
	void PreflightAllDone();

	/** LaunchNow: same as finishing the hold on the launch key (no range or hold time): ends Pre-flight Checks and takes the snapshot. */
	UFUNCTION(Exec)
	void LaunchNow();

	/** DoorPop: fires the armed unlatched-door consequence now (bang, burst draft, fee); otherwise bangs the cargo door open with no fee. */
	UFUNCTION(Exec)
	void DoorPop();

	/** LaunchStatus: prints the launch sequence (lifted off, exterior, launch T+, and on the host the pending events) and the results line. */
	UFUNCTION(Exec)
	void LaunchStatus();

	// ---- Arrival and delivery debug console commands (stage 4; any player; forwarded to the server; disabled in Shipping) ----

	/** DockNow: after lift-off and before the unload, docks at once (no brake, no clunk) and jumps to the phase after Arrival. */
	UFUNCTION(Exec)
	void DockNow();

	/** ArrivalStatus: prints the docking state (destination, exterior, T+, and on the host the timeline and physics APIs). */
	UFUNCTION(Exec)
	void ArrivalStatus();

	// ---- F7 docking station debug console commands (any player; forwarded to the server; disabled in Shipping) ----

	/** DockStatus: this machine's docking state (control, phase, dials, AUTO odds, the station); "DockStatus server" asks the host. */
	UFUNCTION(Exec)
	void DockStatus(const FString& Where = TEXT(""));

	/** DockAuto [clean|bump|miss|seed N]: AUTO takes the back-in now (forced outcome), or fixes the per-mission seed. */
	UFUNCTION(Exec)
	void DockAuto(const FString& Args = TEXT(""));

	/** DockRefuse: the third strike now (BERTH CLOSED, Payout in 6 s). During Arrival; not when TOWED. */
	UFUNCTION(Exec)
	void DockRefuse();

	/** DockBump [heavy] [left|right]: a bump now (left = the port pod, right = starboard, neither = the engine bay). */
	UFUNCTION(Exec)
	void DockBump(const FString& Args = TEXT(""));

	/** DockOffset <right m> <up m>: sets the back-in offset (the DOCK camera's frame). */
	UFUNCTION(Exec)
	void DockOffset(const FString& Args = TEXT(""));

	/** DockGate: 150 m short of the approach gate at 12 m/s. */
	UFUNCTION(Exec)
	void DockGate();

	/** DeliveryStatus: prints the live unload tally (each crate on the pad or not, condition) and the zones. */
	UFUNCTION(Exec)
	void DeliveryStatus();

	/** DeliveryReceipt: prints the frozen receipt table (outcome, condition, on time or late, fee, who signed, time left). */
	UFUNCTION(Exec)
	void DeliveryReceipt();

	/** CargoToZone <Id|All>: teleports a crate (or every crate aboard) onto the delivery pad. Only while docked. */
	UFUNCTION(Exec)
	void CargoToZone(const FString& IdOrAll);

	/** SignDelivery: same as finishing the hold on the sign button (no range or hold time). */
	UFUNCTION(Exec)
	void SignDelivery();

	/** CrateDamage <Id>: gives a crate one dent (damaged from the first) during a mission. */
	UFUNCTION(Exec)
	void CrateDamage(const FString& Id);

	/** CrateStatus: prints every manifest crate's condition, dents and dent threshold. */
	UFUNCTION(Exec)
	void CrateStatus();

	/** Stage 14d. Oversize <Tuba|Clock|Canoe|Random>: the mixed run's oversize item from the next MissionStart Mixed, and
	 *  now if this mixed run is still in Boarding (no argument: what the level has). */
	UFUNCTION(Exec)
	void Oversize(const FString& Which);

	// ---- Refuel and payout debug console commands (stages 5 and 6; forwarded to the server; disabled in Shipping) ----

	/** RefuelStatus: prints this machine's view of the refuel (tank, pump, nozzle, surges, bracers, spill). */
	UFUNCTION(Exec)
	void RefuelStatus();

	/** NozzleToPort: seats the depot nozzle in the ship's fuel port (from the holster or anyone's hands). */
	UFUNCTION(Exec)
	void NozzleToPort();

	/** RefuelFill <pct>: sets the tank level (0-100), billed as pumped. */
	UFUNCTION(Exec)
	void RefuelFill(float Percent);

	/** FuelSurge: starts a pump surge warning now (needs fuel flowing). */
	UFUNCTION(Exec)
	void FuelSurge();

	/** Depart: same as finishing the hold on the launch key during Refuel (no range or hold time). */
	UFUNCTION(Exec)
	void Depart();

	/** PayoutStatus: prints this machine's view of the run summary (crates, fee groups, net, stamp). */
	UFUNCTION(Exec)
	void PayoutStatus();

	/** NextRun: same as the host pressing CONTINUE on the results screen, from any player. */
	UFUNCTION(Exec)
	void NextRun();

	// ---- The company and its bank (Docs/RewardLoop_Plan.md stage R1). The debug company menu until there is a main
	// menu: all run on the server (the host's save); replies come back as [Company]. Any player, not in Shipping. ----

	/** CompanyList: the active company (bank, record, this run's ledger) and the three slots. */
	UFUNCTION(Exec)
	void CompanyList();

	/** CompanyNew <slot 1-3> [name]: a new company (bank 1,000) in an empty slot; you fly for it from now on. */
	UFUNCTION(Exec)
	void CompanyNew(const FString& SlotAndName);

	/** CompanyLoad <slot 1-3>: fly for that company from now on (also the next session's company). */
	UFUNCTION(Exec)
	void CompanyLoad(const FString& Slot);

	/** CompanyRename <name>: renames the active company. */
	UFUNCTION(Exec)
	void CompanyRename(const FString& Name);

	/** CompanyDelete <slot 1-3>: deletes a company that is not the active one. */
	UFUNCTION(Exec)
	void CompanyDelete(const FString& Slot);

	/** CompanyBank <credits> (also TTM.CompanyBank): sets the active company's bank and saves it, for tests. */
	UFUNCTION(Exec)
	void CompanyBank(const FString& Credits);

	/** CompanyTestFee <credits>: a fee line on this run's statement ("Test fee"), to force a loss for the debt tests. */
	UFUNCTION(Exec)
	void CompanyTestFee(const FString& Credits);

	// ---- R2: Gibby's Wish Book debug (server; replies come back as [Company]). Any player unless marked. ----

	/** WishBookList: the book's items and their state (ORDER, SOLD, COMING SOON), the pending order, the returns. */
	UFUNCTION(Exec)
	void WishBookList();

	/** WishBookOrder <id>: ORDER as you ("LavaLamp" works). Solo pays at once; two or more makes a pending order. */
	UFUNCTION(Exec)
	void WishBookOrder(const FString& Id);

	/** WishBookSign: countersign the pending order as you (not your own). */
	UFUNCTION(Exec)
	void WishBookSign();

	/** WishBookCancel: cancel the pending order (yours, or any as the host). */
	UFUNCTION(Exec)
	void WishBookCancel();

	/** WishBookReturn <id>: return something bought in this Hangar visit (yours, or any as the host). */
	UFUNCTION(Exec)
	void WishBookReturn(const FString& Id);

	/** WishBookOpen: opens the panel here without the lectern (local, for looking at it). */
	UFUNCTION(Exec)
	void WishBookOpen();

	/** HangarOpen: as the OPEN THE GATE lever (host only). */
	UFUNCTION(Exec)
	void HangarOpen();

	/** CompanyGive <id> / CompanyTake <id>: adds or removes an owned item for free (host only, saved; for tests). */
	UFUNCTION(Exec)
	void CompanyGive(const FString& Id);

	UFUNCTION(Exec)
	void CompanyTake(const FString& Id);

	// ---- Passengers (Docs/PassengerRuns_Plan.md, stage 7). All run on the server; replies come back as [Cabin]. ----

	/** PaxStatus: the passenger line and every passenger's status, seat, belt, goal and tumbles. */
	UFUNCTION(Exec)
	void PaxStatus();

	/** PaxRelease <Id|All>: lets passengers leave the gate queue now (with the dawdle and wrong-seat rolls). */
	UFUNCTION(Exec)
	void PaxRelease(const FString& IdOrAll);

	/** PaxAboard <Id|All>: teleports passengers into the cabin by their seat (they walk the last steps). */
	UFUNCTION(Exec)
	void PaxAboard(const FString& IdOrAll);

	/** PaxSeat <Id> [SeatId]: sits a passenger in a seat (default: their ticket's). */
	UFUNCTION(Exec)
	void PaxSeat(const FString& IdAndSeat);

	/** PaxBelt <Id|All> / PaxUnbelt <Id|All>: buckles or unbuckles seated passengers. */
	UFUNCTION(Exec)
	void PaxBelt(const FString& IdOrAll);

	UFUNCTION(Exec)
	void PaxUnbelt(const FString& IdOrAll);

	/** PaxStand <Id|All>: seated passengers stand up. */
	UFUNCTION(Exec)
	void PaxStand(const FString& IdOrAll);

	/** PaxToGate <Id|All>: teleports passengers back to the gate, standing still (tests "left at the gate"). */
	UFUNCTION(Exec)
	void PaxToGate(const FString& IdOrAll);

	/** PaxTumble <Id|All>: knocks a passenger down (thrown, if seated). No fee. */
	UFUNCTION(Exec)
	void PaxTumble(const FString& IdOrAll);

	/** PaxDawdle <Id>: sends a passenger off to a dawdle point. */
	UFUNCTION(Exec)
	void PaxDawdle(const FString& IdOrAll);

	/** PaxMood <Id|All> <0-100>: sets a passenger's mood (stage 12). */
	UFUNCTION(Exec)
	void PaxMood(const FString& IdAndValue);

	/** PaxWant <Id|All> <Drink|Calm|Stretch|None>: opens a want bubble now. */
	UFUNCTION(Exec)
	void PaxWant(const FString& IdAndWant);

	/** PaxFurious <Id|All>: makes a passenger Furious (an unbelted one marches to the cockpit in flight). */
	UFUNCTION(Exec)
	void PaxFurious(const FString& IdOrAll);

	/** Stage 14c. PaxFret <Id>: the CheckCrate want now (in flight; no cooldown). */
	UFUNCTION(Exec)
	void PaxFret(const FString& IdOrAll);

	/** Stage 14c. PaxOwnCrate <Id> <CrateId|None>: the passenger's freight link for this run (label and manifest follow). */
	UFUNCTION(Exec)
	void PaxOwnCrate(const FString& IdAndCrate);

	/** Stage 13. ShoreFree: free time starts now (shore leave must be running). */
	UFUNCTION(Exec)
	void ShoreFree();

	/** Stage 13. ShoreHorn: sounds the recall horn now (the round-up rolls). */
	UFUNCTION(Exec)
	void ShoreHorn();

	/** Stage 13. ShoreStatus: the shore leave line and every passenger's shore state, roll and goal (console). */
	UFUNCTION(Exec)
	void ShoreStatus();

	/** Stage 14b. TurnaroundStatus: both clocks, signed or not, aboard count, the pump and the done flags (any player). */
	UFUNCTION(Exec)
	void TurnaroundStatus();

	/** Stage 14b. ShoreClockExpire: runs out the Turnaround's shore clock now (fee once, Late back). Host only. */
	UFUNCTION(Exec)
	void ShoreClockExpire();

	/** Stage 13. PaxBehaviour <Id|All> <Back|Engrossed|Stubborn|Asleep|Lost>: forces the roll at the horn (after the
	 *  horn: applied now to anyone ashore). */
	UFUNCTION(Exec)
	void PaxBehaviour(const FString& IdAndBehaviour);

	/** Stage 13. PaxAshore <Id|All>: teleports a passenger to an attraction in the lounge. */
	UFUNCTION(Exec)
	void PaxAshore(const FString& IdOrAll);

	/** Stage 13. PaxToShip <Id|All>: teleports a passenger into their own seat (unbelted). */
	UFUNCTION(Exec)
	void PaxToShip(const FString& IdOrAll);

	/** Stage 8. StowawaySpawn [Toilet|Rack]: hides a stowaway there now (no argument: the 50/50 roll). */
	UFUNCTION(Exec)
	void StowawaySpawn(const FString& Spot);

	/** Stage 8. StowawayReveal: every hidden stowaway is found (the toilet door rattles and bursts; the case stands up). */
	UFUNCTION(Exec)
	void StowawayReveal();

	/** Stage 8. StowawayTire: a running stowaway tires now (Grab takes its hand). */
	UFUNCTION(Exec)
	void StowawayTire();

	/** Stage 8. PaxVerify <Id|All>: punches tickets as you (your machine shows the pass card). */
	UFUNCTION(Exec)
	void PaxVerify(const FString& IdOrAll);

	/** Stage 8. TicketStatus: tickets punched, souls aboard, each stowaway. */
	UFUNCTION(Exec)
	void TicketStatus();

	/** Stage 9. OfferRoll <Buy|Refuse>: the next walk-up ticket offer's hidden roll comes out this way (once). */
	UFUNCTION(Exec)
	void OfferRoll(const FString& BuyOrRefuse);

	/** Stage 9. AirlockLever: pulls the Express Disembarkation lever now (skips the 2 s hold and the air gauge; the other
	 *  refusals stand: Flight only, the hold not already open). AirlockRefill: the air tank full now. AirlockStatus: the
	 *  gauge, this mission's cycles and the next fee, the interlock. Server. */
	UFUNCTION(Exec)
	void AirlockLever();

	UFUNCTION(Exec)
	void AirlockRefill();

	UFUNCTION(Exec)
	void AirlockStatus();

	/** SeatBeltSign <on|off>: flips the cockpit seat belt sign switch (no argument: shows it). */
	UFUNCTION(Exec)
	void SeatBeltSign(const FString& OnOff);

	/** Stage 11. EventBlowout: the rear door blowout's warning now, skipping the roll and the checks (3 s, then the burst). */
	UFUNCTION(Exec)
	void EventBlowout();

	/** Stage 11. EventBlowoutRoll <on|off|roll>: forces this run's blowout roll (and the next runs'); "roll" goes back to the dice. */
	UFUNCTION(Exec)
	void EventBlowoutRoll(const FString& OnOff);

	/** Stage 11. PaxEject <Id> [cause]: puts a passenger outside the rear door, adrift (cause Event by default). */
	UFUNCTION(Exec)
	void PaxEject(const FString& IdAndCause);

	/** Stage 11. CrewEject [player|me] [cause]: puts a crew member outside the rear door, adrift. */
	UFUNCTION(Exec)
	void CrewEject(const FString& WhoAndCause);

	/** Stage 11. RingTimer <seconds>: sets every running float ring and beacon to this many seconds. */
	UFUNCTION(Exec)
	void RingTimer(const FString& Seconds);

	/** Stage 11. OutsideStatus: the blowout, everyone outside and this run's outside records (console). */
	UFUNCTION(Exec)
	void OutsideStatus();

	/**
	 *  Local (the owning client): Grab or Throw pressed. If the player leads or carries a passenger, or looks at one with
	 *  empty hands, sends the passenger action to the server and returns true (the grabber does nothing this press).
	 *  Grab: take a hand / let go / put down. Throw: pick up / put down.
	 */
	bool HandlePassengerGrabInput(bool bThrowButton);

	/**
	 *  Local, stage 17 V2.6: Throw (RMB) pressed or released for a crew body. Pressed: carrying a crewmate, starts the
	 *  tap-or-hold; empty hands looking at a blacked-out or dead crewmate inside within grab reach, asks the server to
	 *  lift them. Released: carrying, a tap sets them down, a hold tosses them along the view. True = this press or
	 *  release was about a crew body (the passenger and grabber code sit out).
	 */
	bool HandleCrewBodyThrowInput(bool bPressed);

	// ---- R2: Gibby's Wish Book panel (ships in Shipping) ----

	/** Owning client: the lectern's Use opened the book (AWishBookLectern::OnUseCompleted). */
	UFUNCTION(Client, Reliable)
	void ClientOpenWishBook();

	/** Server: a button on the book (ORDER, CANCEL, RETURN). UCompanyComponent::ServerShopActionBy checks everything. */
	UFUNCTION(Server, Reliable)
	void ServerWishBookAction(EWishBookAction Action, FName ItemId);

	/** Local: shows the book (UI-only input with the mouse; the pawn stands still) or closes it (game input back). */
	void ShowWishBook(bool bShow);

	bool IsWishBookShown() const { return WishBookWidget != nullptr; }

	/** The open book's widget (null when closed): the headless UI check drives it. */
	UUserWidget* GetWishBookWidget() const { return WishBookWidget; }

	/** The book's widget. Empty = the code-built UWishBookWidget; set a Blueprint subclass (WBP_WishBook) to restyle it. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	TSubclassOf<UUserWidget> WishBookWidgetClass;

	// ---- Run results screen (stage 6b; ships in Shipping) ----

	/** Local: the results screen's CONTINUE. Only the host's counts (the server checks). */
	UFUNCTION(BlueprintCallable, Category = "Payout")
	void RequestNextRun();

	/** Local: the results screen is up on this machine. */
	bool IsRunResultsShown() const { return bRunResultsShown; }

	// ---- Ship flight (physics-netcode, Docs/ShipFlightDamage_Plan.md "F1 API"; ships in Shipping) ----

	/**
	 *  Local (the seated pilot's machine): the cockpit controls' current yoke and throttle. Call every frame while seated.
	 *  Sent unreliable at about 30 Hz (sooner when it jumps) to UShipNavComponent::ReceivePilotInput; the host applies it
	 *  directly. UShipNavComponent::SendPilotInput forwards here.
	 */
	void SendShipPilotInput(const FShipPilotInput& Input);

	/** Local (the seated pilot's machine): get up from the pilot seat (Jump while seated; APilotSeat calls it). */
	void RequestLeavePilotSeat();

	/** NavStatus: the nav state as this machine sees it (and the server's view with "server"). */
	UFUNCTION(Exec)
	void NavStatus(const FString& Where);

	/** NavAuto <on|off>: the AUTO button (no argument toggles). */
	UFUNCTION(Exec)
	void NavAuto(const FString& OnOff);

	/** NavPilot <on|off>: take or leave the pilot role without a seat (no argument toggles). */
	UFUNCTION(Exec)
	void NavPilot(const FString& OnOff);

	/** NavInput <pitch> <yaw> <roll> [throttle] | off: hold the yoke (and lever) there on the server until "off"; makes
	 *  you the pilot. A yoke past 0.35 switches AUTO off. */
	UFUNCTION(Exec)
	void NavInput(const FString& Values);

	/** NavRoll [seconds] [left|right] | stop: debug prototype of the scripted full roll (F2). In Flight only: the ship
	 *  rolls 360 degrees and players and loose bodies in the cabin fall round it (character custom gravity). */
	UFUNCTION(Exec)
	void NavRoll(const FString& Args);

	/** NavFuel <percent>: set the ship's fuel on the server (NavFuel 0 tests the OUT OF FUEL coast). */
	UFUNCTION(Exec)
	void NavFuel(const FString& Percent);

	/** NavFlyDamage [server]: F7a, what damage does to the flying right now (pull, turn scales, cap, next cough, AUTO's
	 *  weave), from the server. Set states with ShipDamage <Zone> <State>. */
	UFUNCTION(Exec)
	void NavFlyDamage(const FString& Args);

	/** NavSputter [long]: F7a, the engine coughs now (kicks and all), capped or not. Flight or the docking approach. */
	UFUNCTION(Exec)
	void NavSputter(const FString& Args);

	/** NavFlyDamageOff on|off: F7a, turn the flying effects off (today's flying) for A/B tests. No argument toggles. */
	UFUNCTION(Exec)
	void NavFlyDamageOff(const FString& OnOff);

	/** NavField on|off|template [seed <n>|seed random]: asteroid field on the next Cruise leg regardless of the contract
	 *  (sticky until changed; F4). No argument: show the setting. */
	UFUNCTION(Exec)
	void NavField(const FString& Args);

	/** NavFieldStatus [server]: the asteroid field as this machine sees it (seed, rocks, hits, nearest threat); "server"
	 *  adds the server's god mode, invulnerability and per-zone hit counts. */
	UFUNCTION(Exec)
	void NavFieldStatus(const FString& Where);

	/** NavFieldShow [on|off]: local debug draw of the hull capsule, rock spheres and closest-approach lines. */
	UFUNCTION(Exec)
	void NavFieldShow(const FString& OnOff);

	/** NavRock <small|medium|large> [right up] [seconds]: a still rock on the ship's path, its centre right / up (m) of the
	 *  nose axis, arriving in N s (default 0 0 5). Hits within hull radius + rock radius (3.2 + 1.5 / 4 / 10 m). */
	UFUNCTION(Exec)
	void NavRock(const FString& Args);

	/** NavFieldGod [on|off]: asteroid hits are logged and kick but do no damage. */
	UFUNCTION(Exec)
	void NavFieldGod(const FString& OnOff);

	/** NavFieldNow: wake an asteroid field 1000 m ahead now (Flight only); again = a new field. */
	UFUNCTION(Exec)
	void NavFieldNow();

	/** NavJunk [tray|tape|foil]: the server acts as if that galley junk hit the nose (OnJunkContact: the windshield gets
	 *  it, no damage). F4c; the flying debug piece is physics-netcode's. */
	UFUNCTION(Exec)
	void NavJunk(const FString& Which);

	/** NavScopeTest [on|off]: local: the radar scope's axis test pattern (arrow at the top = ahead, dot upper left), and
	 *  the scope's status line. */
	UFUNCTION(Exec)
	void NavScopeTest(const FString& OnOff);

	/** NextStep [on|off]: local: shows or hides the "Next step" objective line at the top of the screen. */
	UFUNCTION(Exec)
	void NextStep(const FString& OnOff);

	/** ShipDamage <Zone> <Intact|Dented|Patched|Holed|Broken|Fixed|Fire|NoFire|Junk [tray|tape|foil]|NoJunk>: set a damage
	 *  zone on the server (F3). Zones: Nose, CabinPort, CabinStarboard, CargoHold (Hold), EngineBay, ThrusterLeft,
	 *  ThrusterRight, Antenna. */
	UFUNCTION(Exec)
	void ShipDamage(const FString& ZoneAndState);

	/** ShipHit <Zone> [heavy]: one hit on a zone on the server, as a hazard would (may start a fire). */
	UFUNCTION(Exec)
	void ShipHit(const FString& ZoneAndSeverity);

	/** ShipRepairAll: every zone intact, fires out, no junk (the bill, once frozen, does not change). */
	UFUNCTION(Exec)
	void ShipRepairAll();

	/** ShipDamageStatus [server]: every zone, the hull, the bill and TOWED as this machine (or the server) sees them. */
	UFUNCTION(Exec)
	void ShipDamageStatus(const FString& Where);

	/** RepairStatus [server]: every zone's repair job (plate, weld, foam) and, from the server, every tool (F5). */
	UFUNCTION(Exec)
	void RepairStatus(const FString& Where);

	/** RepairGive <Plate|Welder|Tape|Wrench|Extinguisher>: a free tool of that kind into your hands (server). */
	UFUNCTION(Exec)
	void RepairGive(const FString& Tool);

	/** RepairJob <Zone> [weld|tape|box|fire|rail]: finish that zone's job now (weld: Holed nose, cabin or hold to Patched;
	 *  tape: tape the hole; box: EngineBay reseat + shut, Patched; fire: out; rail: bolt the hold's popped tie-down). */
	UFUNCTION(Exec)
	void RepairJob(const FString& ZoneAndJob);

	/** RepairReset: every repair tool home and full (lost ones replaced), every job cleared. */
	UFUNCTION(Exec)
	void RepairReset();

	/** Pillbox P1 debug (Flight/PillboxTurret.h), server: Pillbox man (seat yourself from the cord, no reach), drop,
	 *  status. */
	UFUNCTION(Exec)
	void Pillbox(const FString& Args);

	/** Pillbox P2 debug, server: PillboxHeat <0-100> sets the gun's heat (100 overheats: the lock, the steam, the ding). */
	UFUNCTION(Exec)
	void PillboxHeat(const FString& Percent);

	/** Pillbox P2 debug: the gun, this run's busts and saves, the tuning (server, as Pillbox status), then this machine's
	 *  own view (heat shown, lamps, needle, what it played) in the log as [Pillbox] PillboxStatus here: ... */
	UFUNCTION(Exec)
	void PillboxStatus();

	/** Pillbox P1, this machine: PillboxMeasure on|off logs the M1-M5 numbers ([Pillbox] M1 ... lines) in a field. */
	UFUNCTION(Exec)
	void PillboxMeasure(const FString& OnOff);

	/** Pillbox P1: the seated gunner's aim (the turret frame, two uint16) and its send time on the gunner's clock (ms,
	 *  wrapping), 20 Hz while it moves and 4 Hz at rest, unreliable (APillboxTurret::SetLocalAim). Ships in Shipping. */
	UFUNCTION(Server, Unreliable)
	void ServerPillboxAim(uint16 YawQ, uint16 PitchQ, uint16 StampMs);

	/** Pillbox P2: one Rock-Buster bolt from the seated gunner (UPillboxGunComponent::LocalTryFire): its sequence, the nav
	 *  render time it drew (the server rewinds to it, clamped) and the aim (turret frame, FPillboxAimNet quantization).
	 *  Unreliable: a lost bolt is a missed bolt. The server checks everything (UPillboxGunComponent::ServerHandleShot) and
	 *  drops what fails; no kick. Ships in Shipping. */
	UFUNCTION(Server, Unreliable)
	void ServerPillboxFire(uint16 Seq, double ShotServerTime, uint16 YawQ, uint16 PitchQ);

	/** EVA debug (F6a, EVA/EvaDebug.h): EvaSuit [on|off], EvaCycle [open|close] [force], EvaOut, EvaIn, EvaTether <m>,
	 *  EvaLock [on|off], EvaShake [cm/s], EvaUnclip, EvaStatus [server]. Run on the server except EvaStatus. */
	UFUNCTION(Exec)
	void EvaSuit(const FString& OnOff);

	UFUNCTION(Exec)
	void EvaCycle(const FString& OpenCloseForce);

	UFUNCTION(Exec)
	void EvaOut();

	UFUNCTION(Exec)
	void EvaIn();

	UFUNCTION(Exec)
	void EvaTether(const FString& Metres);

	UFUNCTION(Exec)
	void EvaLock(const FString& OnOff);

	UFUNCTION(Exec)
	void EvaShake(const FString& PushCmS);

	UFUNCTION(Exec)
	void EvaUnclip();

	/** F6e (the Gibby Jets), server: EvaJets <0-100> (your tank, percent), EvaJetsInfinite [on|off] (your tank never drops;
	 *  no argument flips it), EvaHold [on|off] (STATION HOLD; no argument flips it). EvaStatus shows the jets. */
	UFUNCTION(Exec)
	void EvaJets(const FString& Percent);

	UFUNCTION(Exec)
	void EvaJetsInfinite(const FString& OnOff);

	UFUNCTION(Exec)
	void EvaHold(const FString& OnOff);

	/** F6c (EVA/OutsideStateComponent.h), server: EvaAdriftStatus (everyone's outside state, beacon, report, distance from
	 *  the hull), EvaBeacon [s] (your beacon has s left, default 5; adrift only), EvaTugNow [now] (call the tug for everyone
	 *  adrift: honk and the wait, or "now" = picked up at once). */
	UFUNCTION(Exec)
	void EvaAdriftStatus();

	UFUNCTION(Exec)
	void EvaBeacon(const FString& Seconds);

	UFUNCTION(Exec)
	void EvaTugNow(const FString& Now);

	UFUNCTION(Exec)
	void EvaStatus(const FString& Where);

	/** F6d: EvaColour [<name or 0-7>|next]: your suit colour (orange, blue, white, black, red, purple, green, yellow).
	 *  Server; refused if another player wears it. */
	UFUNCTION(Exec)
	void EvaColour(const FString& Colour);

	/** F6d: HullCamExposure [ev]: this machine's hull camera feed exposure (EV, e.g. -2); no argument prints it. Local. */
	UFUNCTION(Exec)
	void HullCamExposure(const FString& Ev);

	/** F6b: EvaJob <Zone|Junk> [seat]: finish that zone's outside job now (Junk: scrape the windshield clean; "seat": put
	 *  the nearest hull plate on a Patched zone's seat). Server. */
	UFUNCTION(Exec)
	void EvaJob(const FString& ZoneAndWhat);

	// ---- Stage 17 V1 vitals debug (Docs/Vitals_Plan.md "Debug"; run on the server, nothing in Shipping) ----

	/** Vitals [player]: Air, Warmth, Health, the suit tank, the air and its rates; the hold's and fore's air. Server. */
	UFUNCTION(Exec)
	void Vitals(const FString& PlayerName);

	/** VitalsSet <Air|Warmth|Health> <0-100> [player]. Server. */
	UFUNCTION(Exec)
	void VitalsSet(const FString& Args);

	/** SuitAir <0-100> [player]: the suit air tank. Server. */
	UFUNCTION(Exec)
	void SuitAir(const FString& Args);

	/** VitalsGod [on|off]: no drains for anyone (no argument flips it). Server. */
	UFUNCTION(Exec)
	void VitalsGod(const FString& OnOff);

	/** AirShow: this machine draws the hold and fore air spaces with their condition, and your own vitals debug line
	 *  above the vitals row (flips; local). */
	UFUNCTION(Exec)
	void AirShow();

	/** Stage 17 V5: VitalsFX <frost|tunnel|pulse|standby|woozy> <0-1> forces one vitals look on this machine ("off"
	 *  clears all; standby scrubs the switch-off, the card, the rescue clock and the switch-on). Local, not in Shipping. */
	UFUNCTION(Exec)
	void VitalsFX(const FString& Args);

	// ---- Stage 17 V2 (Docs/Vitals_Plan.md V2.10; server, nothing in Shipping) ----

	/** Blackout [player]: Air 0 and blacked out now (drains or not). */
	UFUNCTION(Exec)
	void Blackout(const FString& PlayerName);

	/** Kill [player]: Health to 0 (cause Debug). */
	UFUNCTION(Exec)
	void Kill(const FString& PlayerName);

	/** Revive [player]: Air and Warmth 100, Health at least 25, up at once with no woozy. */
	UFUNCTION(Exec)
	void Revive(const FString& PlayerName);

	/** Hurt <amount> [player]: a Health hit. */
	UFUNCTION(Exec)
	void Hurt(const FString& Args);

	/** BodyUnpossess [player]: that player's controller lets go of its pawn (the body stays; V3's dead-player test), or
	 *  takes it back. */
	UFUNCTION(Exec)
	void BodyUnpossess(const FString& PlayerName);

	// ---- Stage 17 V3 (Docs/Vitals_Plan.md V3; server, nothing in Shipping) ----

	/** DeadList: the death records, the dead list, the CREW row and lines, who is alive, spectators and what they watch. */
	UFUNCTION(Exec)
	void DeadList();

	/** CrewLostNow: the all-dead end now (no delay, no check): CREW LOST, the tow in flight, Payout. */
	UFUNCTION(Exec)
	void CrewLostNow();

	/** Spectate [next|back|ping|list]: a spectator steps the watch list or pings (the same as LMB / RMB / E). */
	UFUNCTION(Exec)
	void Spectate(const FString& What);

protected:

	/** Server: one packet of the seated pilot's controls (unreliable; a lost one is replaced by the next ~33 ms later). */
	UFUNCTION(Server, Unreliable)
	void ServerShipPilotInput(FShipPilotInput Input);

	/** Server: this player's pawn gets up from the pilot seat it sits in (ignored if it isn't seated). */
	UFUNCTION(Server, Reliable)
	void ServerLeavePilotSeat();

	/** Server: the Nav* debug commands (empty in Shipping). */
	UFUNCTION(Server, Reliable)
	void ServerShipNavCommand(const FString& Command, const FString& Args);

	/** Server: the ShipDamage / ShipHit / ShipRepairAll debug commands (empty in Shipping). */
	UFUNCTION(Server, Reliable)
	void ServerShipDamageCommand(const FString& Command, const FString& Args);

	/** Server: the Repair* debug commands (empty in Shipping). */
	UFUNCTION(Server, Reliable)
	void ServerRepairCommand(const FString& Command, const FString& Args);

	/** Server: the Eva* debug commands (empty in Shipping). */
	UFUNCTION(Server, Reliable)
	void ServerEvaCommand(const FString& Command, const FString& Args);

	/** Server: the Pillbox debug commands (empty in Shipping). */
	UFUNCTION(Server, Reliable)
	void ServerPillboxCommand(const FString& Args);

	/** Server: the stage 17 vitals debug commands (empty in Shipping). */
	UFUNCTION(Server, Reliable)
	void ServerVitalsCommand(const FString& Command, const FString& Args);

	/** Local: when the last pilot packet went out and what it said (rate limit). */
	double LastShipPilotInputSendTime = -1.0;
	FShipPilotInput LastShipPilotInputSent;

protected:

	/** R2: bHangar holds in the Hangar ("MissionStart <type> hangar"). */
	UFUNCTION(Server, Reliable)
	void ServerMissionStart(EMissionRunType RunType, bool bHangar);

	UFUNCTION(Server, Reliable)
	void ServerMissionNext();

	UFUNCTION(Server, Reliable)
	void ServerMissionJump(EMissionPhase Phase);

	UFUNCTION(Server, Reliable)
	void ServerMissionExpire();

	UFUNCTION(Server, Reliable)
	void ServerCargoToHold(const FString& IdOrAll);

	UFUNCTION(Server, Reliable)
	void ServerCargoToDock(const FString& IdOrAll);

	UFUNCTION(Server, Reliable)
	void ServerReadyToLaunch();

	/** Server: CheckSign. bAll signs every unsigned item (Item is ignored then). */
	UFUNCTION(Server, Reliable)
	void ServerCheckSign(EPreflightItem Item, bool bAll);

	UFUNCTION(Server, Reliable)
	void ServerPreflightAllDone();

	UFUNCTION(Server, Reliable)
	void ServerLaunchNow();

	UFUNCTION(Server, Reliable)
	void ServerDoorPop();

	UFUNCTION(Server, Reliable)
	void ServerDockNow();

	/** Server: the Dock* debug commands (F7; empty in Shipping). */
	UFUNCTION(Server, Reliable)
	void ServerDockCommand(const FString& Command, const FString& Args);

	UFUNCTION(Server, Reliable)
	void ServerCargoToZone(const FString& IdOrAll);

	UFUNCTION(Server, Reliable)
	void ServerSignDelivery();

	UFUNCTION(Server, Reliable)
	void ServerCrateDamage(const FString& Id);

	UFUNCTION(Server, Reliable)
	void ServerOversize(const FString& Which);

	UFUNCTION(Server, Reliable)
	void ServerNozzleToPort();

	UFUNCTION(Server, Reliable)
	void ServerRefuelFill(float Percent);

	/** Server: a Pax* debug command ("Status", "Release", ...). */
	UFUNCTION(Server, Reliable)
	void ServerPaxCommand(const FString& Command, const FString& Args);

	/** Server: a stage 8 ticket check / stowaway debug command (UTicketCheckComponent::RunDebugCommand). */
	UFUNCTION(Server, Reliable)
	void ServerTicketCommand(const FString& Command, const FString& Args);

	/** Server: a company debug command (UCompanyComponent::RunDebugCommand). */
	UFUNCTION(Server, Reliable)
	void ServerCompanyCommand(const FString& Command, const FString& Args);

	/** Server: a stage 11 in-flight event debug command ("Blowout", "Roll", "PaxEject", "CrewEject", "RingTimer",
	 *  "OutsideStatus"). */
	UFUNCTION(Server, Reliable)
	void ServerInFlightEventCommand(const FString& Command, const FString& Args);

	/** Server: Grab / Throw on a passenger (EPassengerHandAction as uint8). Validated by the passenger manifest. */
	UFUNCTION(Server, Reliable)
	void ServerPassengerAction(APassengerCharacter* Passenger, uint8 Action);

	/** Server, stage 17 V2.6: a crew body carry: Action 0 = lift Body, 1 = set down, 2 = toss along TossDir. */
	UFUNCTION(Server, Reliable)
	void ServerCrewBodyAction(ACharacter* Body, uint8 Action, FVector_NetQuantizeNormal TossDir);

	/** Local: when the Throw press that may become a crew-body toss started (-1 = none). */
	double LocalCrewBodyThrowStart = -1.0;

	UFUNCTION(Server, Reliable)
	void ServerFuelSurge();

	UFUNCTION(Server, Reliable)
	void ServerDepart();

	/** Server: next run. bDebugAnyPlayer = the NextRun command (ignored in Shipping: only the host's CONTINUE counts there). */
	UFUNCTION(Server, Reliable)
	void ServerRequestNextRun(bool bDebugAnyPlayer);

	/**
	 *  Local: the results screen hook. Polled every frame (UPayoutComponent::ShouldShowRunResults) so late joiners get it
	 *  too; calls ShowRunResults on a change.
	 */
	void RefreshRunResultsVisibility();

	/**
	 *  Local: shows the results screen (creates RunResultsWidgetClass, or the payout's default class, adds it to the
	 *  screen, UI-only input with the mouse cursor) or hides it (removes it, game input, no cursor). Without a widget
	 *  class nothing is shown and the input mode is left alone (the HUD payout line still shows).
	 */
	void ShowRunResults(bool bShow);

	/** Results screen widget. Empty = the payout's code-built default (stage 6b); set a Blueprint subclass to restyle it. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	TSubclassOf<UUserWidget> RunResultsWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> RunResultsWidget;

	/** Local: the results screen should be up (also true when there is no widget class to show). */
	bool bRunResultsShown = false;

	/** Local: ShowRunResults took over the input mode (and must give it back). */
	bool bRunResultsOwnsInput = false;

	/** Local, R2: the Wish Book panel while open. */
	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> WishBookWidget;

	bool bWarnedNoRunResultsWidget = false;

	/** Prints a line to this player's console and to the log. */
	void PrintMissionDebug(const FString& Line);
};
