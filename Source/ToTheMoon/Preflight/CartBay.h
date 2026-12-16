// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Preflight/PreflightControlBase.h"
#include "CartBay.generated.h"

class UBoxComponent;

/**
 *  The hold cart's painted bay with its clamp lever (checklist item CART CLAMP, Docs/PreflightChecks_Plan.md
 *  Decision 1). Hold Use on the lever (ClampHoldSeconds, 1 s) to toggle the clamp, in any phase.
 *   - Clamp on with the cart's centre inside BayBox: the cart is let go by anyone holding it and locked
 *     (TTMShipMotionBridge::SetPropSecured).
 *   - Clamp on with no cart in the bay: the clamp is on but locks nothing (the player is told).
 *   - Clamp off: lets the cart go where it is.
 *  Truth: clamp on AND the cart locked AND its centre still in the bay. MissionStart turns the clamp off (the cart
 *  itself goes back to its placed spot through the cargo manifest's reset, as a "not on manifest" cargo item).
 *
 *  Server: clamp state and the secure switch. Clients: the lever handle follows the replicated clamp state.
 *  Set Cart on the placed instance, or leave it empty to use the actor whose Cargo Item id is CartItemId (CART).
 *  Size BayBox over the painted bay (it has no collision). Meshes: SM_Ctrl_Lever_Base + SM_Ctrl_Lever_Handle.
 */
UCLASS()
class ACartBay : public APreflightControlBase
{
	GENERATED_BODY()

public:

	ACartBay();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSeconds() const override { return ClampHoldSeconds; }
	virtual void OnUseCompleted(APlayerController* User) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;
	virtual bool GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const override;
	virtual void DebugMakeTrue(TArray<FString>& OutLines) override;

	/** Any side: the cart actor (the Cart property, or the actor with the CART cargo item id). */
	AActor* GetCart() const;

	/** Any side: the cart's centre is inside the bay box. */
	bool IsCartInBay() const;

	bool IsClampOn() const { return bClampOn; }
	bool IsCartLocked() const { return bCartLocked; }

	/** Server: turns the clamp on or off (locks the cart if it is in the bay). OutMessage is for the player. */
	void SetClamp(bool bOn, FText& OutMessage);

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsMovingPartActive() const override { return bClampOn; }

	/** The bay the cart must be parked in (no collision; size it over the painted floor area). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cart Bay")
	TObjectPtr<UBoxComponent> BayBox;

	/** The hold cart. Empty = find the actor whose Cargo Item component has the id CartItemId. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Cart Bay")
	TObjectPtr<AActor> Cart;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cart Bay")
	FName CartItemId = TEXT("CART");

	/** Seconds Use is held on the lever. Tuning (spec: 1 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cart Bay", meta = (ClampMin = "0", Units = "Seconds"))
	float ClampHoldSeconds = 1.0f;

private:

	UFUNCTION()
	void OnRep_Clamp();

	UPROPERTY(ReplicatedUsing = OnRep_Clamp)
	bool bClampOn = false;

	/** The clamp caught the cart when it went on. */
	UPROPERTY(ReplicatedUsing = OnRep_Clamp)
	bool bCartLocked = false;

	mutable TWeakObjectPtr<AActor> CachedCart;
};
