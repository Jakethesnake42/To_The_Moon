// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Repair/RepairTool.h"
#include "EvaOutsideTools.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  F6b outside tools (Docs/EVA_Plan.md "The outside jobs (F6b)", Docs/Art/EVA_Brief.md section 14). Ordinary repair tools
 *  (grab, carry, a home hook on the outside tool board, refilled and replaced at MissionStart). The lanyard (clip to the
 *  belt, the 60 cm dangle outside) is physics-netcode's; TTMEvaJobs::HasLanyard names the kinds, and going back on a hook
 *  unclips it (ARepairTool::ReturnHome). What each does is UEvaJobComponent's: Use on a job point with the tool in hand.
 *  Art: SM_Tool_<Name> by soft path (the placeholder shape stays until it is imported); pivot at the grip.
 */

/** "The Persuader", the hull mallet (2 kg): bang a dent out, 5 hits. */
UCLASS()
class TOTHEMOON_API AEvaMalletTool : public ARepairTool
{
	GENERATED_BODY()

public:

	AEvaMalletTool();
};

/** "Pop-Pop Riveteer", the rivet gun (3 kg): 1.5 s per rivet, one battery charge each (refilled at MissionStart). */
UCLASS()
class TOTHEMOON_API AEvaRivetGunTool : public ARepairTool
{
	GENERATED_BODY()

public:

	AEvaRivetGunTool();

	virtual void Refill() override;

protected:

	virtual void BeginPlay() override;
};

/** "JUNK-B-GONE", the long-handled scraper (1 kg): 3 dragged strokes per piece of junk on the windshield. */
UCLASS()
class TOTHEMOON_API AEvaScraperTool : public ARepairTool
{
	GENERATED_BODY()

public:

	AEvaScraperTool();
};

/** The pry bar (3 kg): bend a broken thruster pod back (hold Use, braced or on a rail, pull back). */
UCLASS()
class TOTHEMOON_API AEvaPryBarTool : public ARepairTool
{
	GENERATED_BODY()

public:

	AEvaPryBarTool();
};

/**
 *  The hull plate (6 kg, 1 m, no lanyard), four on the airlock's rack (AEvaHullPlateRack). Held over a Patched zone's job
 *  point it snaps flush (physics-netcode's aim-and-push snap asks UEvaJobComponent::ServerTrySeatPlate); a Holed zone
 *  blows it off. Seated, Use on it (rivet gun in hand) is Use on its zone's job point (the Use trace redirect). Every
 *  machine shows one SM_ZoneOut_Rivet at Rivet_1..4 per rivet done; riveted (Fixed), it is used up and hidden (the zone
 *  shows SM_ZoneOut_RivetedPlate). Let go outside before the clamps, it drifts off and is lost (billed).
 */
UCLASS()
class TOTHEMOON_API AEvaHullPlateTool : public ARepairTool
{
	GENERATED_BODY()

public:

	AEvaHullPlateTool();

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void OnToolArtApplied() override;

	/** Every machine: the rivet heads shown (one per rivet done while seated). */
	void ShowRivets(int32 Count);

	UPROPERTY(VisibleAnywhere, Category = "Hull Plate")
	TObjectPtr<UStaticMeshComponent> RivetHead1;

	UPROPERTY(VisibleAnywhere, Category = "Hull Plate")
	TObjectPtr<UStaticMeshComponent> RivetHead2;

	UPROPERTY(VisibleAnywhere, Category = "Hull Plate")
	TObjectPtr<UStaticMeshComponent> RivetHead3;

	UPROPERTY(VisibleAnywhere, Category = "Hull Plate")
	TObjectPtr<UStaticMeshComponent> RivetHead4;

	UPROPERTY(EditDefaultsOnly, Category = "Hull Plate|Art")
	TSoftObjectPtr<UStaticMesh> RivetMesh;

private:

	int32 RivetsShown = -1;
};
