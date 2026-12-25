// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Damage/ShipDamageTypes.h"
#include "Mission/MissionTypes.h"
#include "ShipDamageComponent.generated.h"

class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipZoneChangedSignature, EShipDamageZone, Zone);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipHullChangedSignature, int32, Hull);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShipTowedSignature);

/** Server only (F5): a hit landed on a zone (after its state changed). Bind with AddUObject / AddWeakLambda. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnShipZoneHit, EShipDamageZone /*Zone*/, EShipHitSeverity /*Severity*/, FName /*Source*/);

/**
 *  Ship damage zones and the hull (Docs/ShipFlightDamage_Plan.md section 3, stage F3; numbers in Docs/Economy.md "Ship
 *  damage"). Lives on AToTheMoonGameState, so it exists on every machine without placing anything.
 *
 *  Server (owns everything):
 *   - ApplyHit (F4 hazards, docking bumps, fire spread), SetZoneState (F5 / F6 repairs), SetZoneOnFire (F5 extinguisher),
 *     SetNoseJunk / ClearNoseJunkPiece (F4 junk, F6 scrape), RepairAll (debug).
 *   - A hit that leaves the engine bay or a cabin Holed starts a fire by chance; every FireSpreadSeconds a fire hits one
 *     neighbouring zone once.
 *   - Hull = HullMax - the sum of every zone's loss. Reaching 0 before the bill freezes calls the Gopher Recovery Tug:
 *     the run is TOWED (one tow line replaces every repair line; never EXEMPLARY; deliveries and fares still paid).
 *   - The repair bill freezes when the nav mode goes Docked (or at Payout if it never docked): one "Ship repairs" ledger
 *     line per damaged zone, one "Depot fire crew" line per zone still burning (the depot crew then puts it out), or the
 *     tow line. Repairs after that change nothing on the bill.
 *   - MissionStart resets every zone: the ship starts each mission repaired.
 *  Clients: one small replicated struct per zone plus the status; the zone actors (AShipDamageZoneActor), the Hull Status
 *  Board, the console's hull dial and the HUD read them and swap meshes and effects locally.
 */
UCLASS(ClassGroup = (Damage), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UShipDamageComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UShipDamageComponent();

	/** The damage component on the world's game state. Any side. */
	UFUNCTION(BlueprintPure, Category = "Damage", meta = (WorldContext = "WorldContextObject"))
	static UShipDamageComponent* Get(const UObject* WorldContextObject);

	// ---- Server API ----

	/**
	 *  Server: a hit on Zone. Light: Intact/Fixed -> Dented, Dented -> Holed, Patched -> Holed (the patch pops), Holed stays.
	 *  Heavy: straight to Holed. A hit that leaves a cabin or the engine bay Holed may start a fire. Source names the cause
	 *  for the log ("Asteroid", "DockingBump", "FireSpread", "Debug"). Returns the zone's state afterwards.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Damage")
	EShipZoneState ApplyHit(EShipDamageZone Zone, EShipHitSeverity Severity, FName Source);

	/** Server: set a zone's state directly (repairs: Patched in F5, Fixed in F6). False if refused (Patched on a part, or
	 *  not the server). Does not touch the fire flag. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Damage")
	bool SetZoneState(EShipDamageZone Zone, EShipZoneState NewState, FName Source);

	/** Server (F6b): Fixed, and how (the look). False if refused (not the server). SetZoneState(Fixed) uses the zone's
	 *  default (ShipDamage::GetDefaultFixedBy). */
	bool SetZoneFixed(EShipDamageZone Zone, EShipZoneFixedBy FixedBy, FName Source);

	/** Server: start or put out a fire. False on zones that cannot burn (only the cabins and the engine bay can). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Damage")
	bool SetZoneOnFire(EShipDamageZone Zone, bool bOnFire, FName Source);

	/** Server: space junk on the windshield (ShipDamage::JunkTray | JunkTape | JunkFoil; 0 = clean). A flag on the nose zone,
	 *  not a state: no price, no hull loss (F7 makes it blind the pilot). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Damage")
	void SetNoseJunk(uint8 JunkMask, FName Source);

	/** Server: scrape one junk piece off (F6). PieceBit is one of the JunkMask bits. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Damage")
	void ClearNoseJunkPiece(uint8 PieceBit, FName Source);

	/** Server (debug): every zone Intact, no fires, no junk, no scorch; clears TOWED while the bill is still open. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Damage")
	void RepairAll(FName Source);

	/** Server: reads the zones into the fee ledger now if that hasn't happened this mission (the nav going Docked does it;
	 *  Payout calls it in case the ship never docked). Safe to call repeatedly. */
	void FreezeBillIfOpen(const TCHAR* Why);

	/** Server, stage 17 V4: what FreezeBillIfOpen would bill now (0 once frozen): the tow fee when towed (bAsTowed: as if
	 *  the tug were called first, as the all-dead end in flight does), else the zone repair and fire crew lines. */
	int32 EstimateOpenBill(bool bAsTowed) const;

	/** Server, stage 17 V3.8: the all-dead end in flight. TOWED exactly as the hull-0 tow (the stamp, the tow line on the
	 *  bill), with its own notice. False if already towed, the bill is frozen (docked) or no mission is running. */
	bool ServerTowForCrewLoss();

	/** Server: the tuning in use this mission (the template's DamageTuning, else the CSV defaults). */
	const FShipDamageTuning& GetTuning() const { return Tuning; }

	/** Server (F5 fire size): how far Zone's fire is through its spread clock, 0..1 (0 just lit or just spread), or -1
	 *  when it is not burning or never spreads. */
	float GetFireSpreadFraction(EShipDamageZone Zone) const;

	// ---- Any side ----

	/** One zone's replicated state (Intact with everything off before the first replication). */
	UFUNCTION(BlueprintPure, Category = "Damage")
	FShipZoneNetState GetZoneState(EShipDamageZone Zone) const;

	/** Hull points now (0..HullMax). */
	UFUNCTION(BlueprintPure, Category = "Damage")
	int32 GetHullIntegrity() const { return Status.Hull; }

	/** Hull as 0..1 (the hull dial's value; 1 = intact). */
	UFUNCTION(BlueprintPure, Category = "Damage")
	float GetHullIntegrity01() const;

	UFUNCTION(BlueprintPure, Category = "Damage")
	bool IsTowed() const { return Status.bTowed; }

	UFUNCTION(BlueprintPure, Category = "Damage")
	bool IsBillFrozen() const { return Status.bBillFrozen; }

	const FShipDamageStatus& GetStatus() const { return Status; }

	/** F5.9: the zone's hole is open to space: nose, cabins or hold Holed, not sealed by a repair (a seated patch plate,
	 *  live tape: UShipRepairComponent::IsLeakSuppressed) and the ship not docked (nav Docked or the bill frozen).
	 *  Plugs (bags, crates, the human cork) are F5c's UAirLeakComponent, on top of this. Any side. */
	UFUNCTION(BlueprintPure, Category = "Damage")
	bool IsZoneLeakingAir(EShipDamageZone Zone) const;

	/** Any zone's hole is open (IsZoneLeakingAir); OutZones lists them. */
	UFUNCTION(BlueprintPure, Category = "Damage")
	bool GetLeakingZones(TArray<EShipDamageZone>& OutZones) const;

	/** Any zone burning. */
	UFUNCTION(BlueprintPure, Category = "Damage")
	bool IsAnyZoneOnFire() const;

	/** Fires on every machine when a zone's state changes (server at once, clients from replication). */
	UPROPERTY(BlueprintAssignable, Category = "Damage")
	FShipZoneChangedSignature OnZoneChanged;

	/** Fires on every machine when the hull number changes. */
	UPROPERTY(BlueprintAssignable, Category = "Damage")
	FShipHullChangedSignature OnHullChanged;

	/** Fires on every machine when the run becomes TOWED. */
	UPROPERTY(BlueprintAssignable, Category = "Damage")
	FShipTowedSignature OnShipTowed;

	/** Server only (F5): every ApplyHit, after the zone changed. A new hit resets the zone's repair job (weld, plate). */
	FOnShipZoneHit OnZoneHit;

	// ---- HUD and debug ----

	/** "Hull 87% | Nose dent | Cabin, port open hole FIRE | bill frozen 725 | TOWED", or "" with nothing to say. */
	static FString BuildDamageLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	void GetDebugLines(TArray<FString>& OutLines) const;

	/** Server (debug, not in Shipping): Damage <Zone> <State|Fire|NoFire|Junk|NoJunk>, Hit <Zone> [heavy], RepairAll,
	 *  Status. */
	void RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:

	/** One line of the repair bill (FreezeBillIfOpen and EstimateOpenBill). */
	struct FDamageBillLine
	{
		FText Reason;
		int32 Amount = 0;
	};

	/** The bill's lines for the zones now: one tow line when bTowed, else the repair and fire crew lines. */
	void BuildBillLines(bool bTowed, TArray<FDamageBillLine>& OutLines) const;

	bool HasServerAuthority() const;
	double GetServerNow() const;

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Server (F4c): UAsteroidFieldComponent::OnJunkContact: adds the piece to the windshield (SetNoseJunk). */
	UFUNCTION()
	void HandleAsteroidJunk(int32 RockIndex, uint8 JunkBit);

	/** Server: the template's tuning for RunType (or the CSV defaults). */
	void LoadTuning(EMissionRunType RunType);

	/** Server: every zone back to new (mission start, RepairAll). */
	void ResetZones(bool bClearTow, const TCHAR* Why);

	/** Server: writes a zone, keeps WorstState / bScorched, schedules fire spread, recomputes the hull, replicates. */
	void CommitZone(EShipDamageZone Zone, const FShipZoneNetState& NewState, FName Source);

	/** Server: hull from the zones; calls the tug at 0 before the bill freezes. */
	void RecomputeHull(FName Source);

	/** Server: fire spread and the Docked freeze. */
	void ServerTick(double Now);

	/** Server: the nav mode is Docked in a docked phase this mission. */
	bool IsDockedForBill() const;

	/** Server: a [Ship] line to every player (shown as the HUD notice). */
	void NotifyAllPlayers(const FString& Message) const;

	void MarkDirty();

	/** Any side: fires OnZoneChanged / OnHullChanged / OnShipTowed for what changed since the last call. */
	void BroadcastChanges();

	UFUNCTION()
	void OnRep_Zones();

	UFUNCTION()
	void OnRep_Status();

	/** One per zone, in EShipDamageZone order (ShipDamage::ZoneCount). */
	UPROPERTY(ReplicatedUsing = OnRep_Zones)
	TArray<FShipZoneNetState> Zones;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	FShipDamageStatus Status;

	/** Server: this mission's numbers. */
	FShipDamageTuning Tuning;

	/** Server: when each burning zone next spreads (server time; < 0 = not burning). */
	TArray<double> NextFireSpreadTime;

	/** Server: fire and spread rolls. */
	FRandomStream Random;

	/** Any side: what the events last reported. */
	TArray<FShipZoneNetState> LastBroadcastZones;
	int32 LastBroadcastHull = -1;
	bool bLastBroadcastTowed = false;
};
