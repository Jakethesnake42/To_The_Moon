// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Physics/CargoCrate.h"
#include "HoldCart.generated.h"

class UPhysicalMaterial;

/**
 *  The hold cart (BP_HoldCart): a heavy physics prop that rolls and never tips. Everything else (grab = drag, secured
 *  lock for the clamp, reset, kicks, replication) is ACargoCrate.
 *
 *  Feel, all in code so a Blueprint only picks the mesh:
 *  - Rolls: a low-friction physical material made at runtime (RollingFriction, friction combine Min, so the floor's
 *    0.7 does not average it up), unless the Blueprint sets Crate|Physics > PhysicalMaterial itself. A walking shove
 *    (25/70 of your speed, ~210 cm/s) keeps it going about 2.3 m.
 *  - Never tips: centre of mass lowered (CentreOfMassDropCm) plus a roll/pitch upright drive (yaw free), on every
 *    machine, so a client's copy stays upright too.
 *  - Heavy: 70 kg by default, over one player's 60 kg lift, so it is always pushed or dragged.
 *
 *  Server simulates; clients see it through default physics replication, like the crates.
 */
UCLASS()
class TOTHEMOON_API AHoldCart : public ACargoCrate
{
	GENERATED_BODY()

public:
	AHoldCart();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void ApplyPhysicsSettings() override;

	/** Friction of the cart against the floor (0 = ice). Lower = rolls further after a shove. Ignored when the Blueprint
	 *  sets its own PhysicalMaterial. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart", meta=(ClampMin="0", ClampMax="1"))
	float RollingFriction = 0.1f;

	/** Centre of mass moved down by this much (cm) from the mesh's own. Lower = harder to tip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart", meta=(ClampMin="0"))
	float CentreOfMassDropCm = 20.f;

	/** How hard the cart is kept upright (angular acceleration per radian of tilt, mass independent). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart", meta=(ClampMin="0"))
	float UprightStiffness = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart", meta=(ClampMin="0.05", ClampMax="3"))
	float UprightDampingRatio = 0.9f;

private:
	/** Runtime rolling material (see RollingFriction). */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> RollingMaterial;

	void ApplyUprightDrive();
};
