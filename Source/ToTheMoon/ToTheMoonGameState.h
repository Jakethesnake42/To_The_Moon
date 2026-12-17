// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ToTheMoonGameState.generated.h"

class UMissionDirectorComponent;
class UCargoManifestComponent;
class UPreflightChecklistComponent;
class ULaunchSequenceComponent;
class UArrivalSequenceComponent;
class UCargoDeliveryComponent;
class URefuelComponent;
class UPayoutComponent;
class UPassengerManifestComponent;
class UShipNavComponent;
class UShipDamageComponent;
class UAsteroidFieldComponent;
class UShipRepairComponent;

/**
 *  Replicated game state shared by the whole crew.
 *  Owns the mission director (server-owned phase state machine, replicated to every client)
 *  the cargo manifest (server-owned crate count for the mission, replicated to every client)
 *  the pre-flight checklist (server-owned signatures, snapshot and outcomes, replicated to every client)
 *  the launch sequence (server-run lift-off, consequences and exterior switch, replicated to every client)
 *  the arrival sequence (server-run docking timeline, replicated to every client)
 *  the cargo delivery (server-run unload tally and delivery receipt, replicated to every client)
 *  the refuel (server-run pump, tank and fuel bill, replicated to every client)
 *  the payout (server-built run summary and Gibby's stamp, replicated to every client)
 *  and the ship's nav state (server-run flight sim at 30 Hz, interpolated on clients). Replicates at 30 Hz for it.
 */
UCLASS()
class AToTheMoonGameState : public AGameStateBase
{
	GENERATED_BODY()

public:

	AToTheMoonGameState();

	/** The mission director. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Mission")
	UMissionDirectorComponent* GetMissionDirector() const { return MissionDirector; }

	/** The cargo manifest. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Cargo")
	UCargoManifestComponent* GetCargoManifest() const { return CargoManifest; }

	/** The pre-flight checklist. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Preflight")
	UPreflightChecklistComponent* GetPreflightChecklist() const { return PreflightChecklist; }

	/** The launch sequence. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Preflight")
	ULaunchSequenceComponent* GetLaunchSequence() const { return LaunchSequence; }

	/** The arrival (docking) sequence. Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Arrival")
	UArrivalSequenceComponent* GetArrivalSequence() const { return ArrivalSequence; }

	/** The cargo delivery (unload tally and receipt). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Arrival")
	UCargoDeliveryComponent* GetCargoDelivery() const { return CargoDelivery; }

	/** The depot refuel (pump, tank, fuel bill). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Refuel")
	URefuelComponent* GetRefuel() const { return Refuel; }

	/** The payout (run summary, rating). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Payout")
	UPayoutComponent* GetPayout() const { return Payout; }

	/** The passenger manifest (roster, boarding, seats, belts). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Passengers")
	UPassengerManifestComponent* GetPassengerManifest() const { return PassengerManifest; }

	/** The ship's nav state (flight sim, pilot, AUTO; Docs/ShipFlightDamage_Plan.md F1). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	UShipNavComponent* GetShipNav() const { return ShipNav; }

	/** Ship damage zones, the hull, fires and the repair bill (Docs/ShipFlightDamage_Plan.md F3). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Damage")
	UShipDamageComponent* GetShipDamage() const { return ShipDamage; }

	/** The asteroid field on the Cruise leg (Docs/ShipFlightDamage_Plan.md F4). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Hazards")
	UAsteroidFieldComponent* GetAsteroidField() const { return AsteroidField; }

	/** Inside repairs: tools, the plate and weld, foam on fires (Docs/ShipFlightDamage_Plan.md F5). Valid on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Damage")
	UShipRepairComponent* GetShipRepair() const { return ShipRepair; }

private:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMissionDirectorComponent> MissionDirector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCargoManifestComponent> CargoManifest;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preflight", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPreflightChecklistComponent> PreflightChecklist;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preflight", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULaunchSequenceComponent> LaunchSequence;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arrival", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UArrivalSequenceComponent> ArrivalSequence;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arrival", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCargoDeliveryComponent> CargoDelivery;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Refuel", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<URefuelComponent> Refuel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Payout", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPayoutComponent> Payout;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passengers", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPassengerManifestComponent> PassengerManifest;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flight", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UShipNavComponent> ShipNav;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UShipDamageComponent> ShipDamage;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hazards", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAsteroidFieldComponent> AsteroidField;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UShipRepairComponent> ShipRepair;
};
