// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "Damage/ShipDamageTypes.h"
#include "EVA/EvaJobTypes.h"
#include "EvaOuterJobPoint.generated.h"

class AShipDamageZoneActor;
class UBoxComponent;
class USceneComponent;

/**
 *  F6b: one zone's outside job point (Docs/EVA_Plan.md "The outside jobs (F6b)"). Not placed: the server spawns one per
 *  zone actor at AShipDamageZoneActor::GetOuterJobWorldTransform() (its OuterJob component) and it replicates, so the
 *  Use RPC can name it. Shows nothing: the damage is the marker.
 *
 *  Use target: a Visibility box (UseExtent, the zone actor's OuterUseExtent) on every machine while the zone's next step
 *  is a Use on the surface (dent, scrape, pry, bolts) and off while it is a grab (placing the plate, catching the dish), so
 *  it never blocks a grab. Every Use call goes to UEvaJobComponent (server rules, any-side prompts).
 *  Every machine: PlayStepEffects plays the one-shot sound and effect of a step here.
 */
UCLASS(NotPlaceable)
class TOTHEMOON_API AEvaOuterJobPoint : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AEvaOuterJobPoint();

	/** Server, before it is spawned (deferred): which zone and its zone actor, and the Use box half size. */
	void InitJobPoint(EShipDamageZone InZone, AShipDamageZoneActor* InZoneActor, const FVector& InUseExtent);

	EShipDamageZone GetZone() const { return Zone; }
	AShipDamageZoneActor* GetZoneActor() const { return ZoneActor; }

	/** Every machine: the one-shot sound and effect of a step (At: where; the job point if zero). */
	void PlayStepEffects(EEvaJobStepKind Kind, EShipZoneFixedBy FixedBy, const FVector& At) const;

	/** Local: every job point's Use box lets traces through while bSuppressed, and is put back as its step wants when
	 *  false. The character's Grab outside wraps its grab trace in it, so a prop inside a job box (a lanyard tool hanging
	 *  by the dent) is still grabbed. Always pair a true with a false in the same frame. */
	static void SuppressUseBoxesForGrab(const UObject* WorldContextObject, bool bSuppressed);

	// IUseInteractable (all through UEvaJobComponent)
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool IsContinuousHold() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual float GetUseProgressFor(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_UseExtent();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "EVA Job")
	TObjectPtr<USceneComponent> Root;

	/** The Use target (Visibility only), on while the step is a Use on the surface. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "EVA Job")
	TObjectPtr<UBoxComponent> UseBox;

	UPROPERTY(Replicated)
	EShipDamageZone Zone = EShipDamageZone::Nose;

	UPROPERTY(Replicated)
	TObjectPtr<AShipDamageZoneActor> ZoneActor;

	UPROPERTY(ReplicatedUsing = OnRep_UseExtent)
	FVector UseExtent = FVector(40.0f, 40.0f, 40.0f);

private:

	bool bUseBoxOn = false;
};
