// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CabinSigns.generated.h"

class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  The gate's departure board (Docs/PassengerRuns_Plan.md, stage 7): BOARDING / FINAL CALL / GATE CLOSED / DEPARTED and
 *  one row per passenger. Every machine reads the replicated passenger manifest (polled, so late joiners are right
 *  too) and plays the PA chime when boarding starts and the final call sound at FINAL CALL. Not replicated itself.
 */
UCLASS()
class ADepartureBoard : public AActor
{
	GENERATED_BODY()

public:

	ADepartureBoard();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Flight name on the header ("DEPOT SHUTTLE 001"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board")
	FString FlightName = TEXT("DEPOT SHUTTLE 001");

	/** Played (2D) when the first passenger leaves the gate queue. Suggested: /Game/Audio/SFX/SFX_PAChime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Sound")
	TObjectPtr<USoundBase> BoardingChimeSound;

	/** Played (2D) at FINAL CALL. Empty = BoardingChimeSound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Sound")
	TObjectPtr<USoundBase> FinalCallSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UStaticMeshComponent> BoardMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UTextRenderComponent> HeaderText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UTextRenderComponent> RowsText;

	/** R2 art review [Claude, 25 Dec 2026]: the same text on the board's back face (crew come from the hold door and saw
	 *  the mesh's black Ink back). Each mirrors its front text's side and height (turned 180 deg) with its size and font;
	 *  the depth of both comes from the mesh (TextStandOffCm) and the colours by face (bColourByFace). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board")
	bool bTextOnBothFaces = true;

	/** R2 recheck [Claude, 25 Dec 2026]: each face's text sits this far off the board's outermost surface in front of it
	 *  (found by tracing the mesh across the text's area, so the flip cards count), whatever depth the Blueprint gave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (ClampMin = "0.1"))
	float TextStandOffCm = 0.5f;

	/** Without a trace hit (no collision on the mesh): the face's distance from the board's centre plane (measured 13 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board")
	float FallbackFaceDistanceCm = 13.0f;

	/** The colours by face (overriding the text components' own): dark ink on the pale flip cards of the front (the
	 *  terminal side), amber on the dark back (the hold side). Off = the components keep their Blueprint colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board")
	bool bColourByFace = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (EditCondition = "bColourByFace"))
	FColor FrontTextColor = FColor(27, 27, 31);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (EditCondition = "bColourByFace"))
	FColor BackTextColor = FColor(224, 86, 16);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UTextRenderComponent> BackHeaderText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UTextRenderComponent> BackRowsText;

	virtual void OnConstruction(const FTransform& Transform) override;

private:

	void Refresh();

	/** Places and styles the back texts from the front ones (OnConstruction and BeginPlay). */
	void MirrorBackFaces(bool bLog = false);

	/** The outermost board surface in front of Text's area, as a distance along Normal (actor space) from the centre
	 *  plane; < 0 without a hit. */
	float FindFaceDistance(const FVector& TextAt, const FVector& Normal) const;

	/** Both faces get the same lines. */
	void SetBoardText(const FString& Header, const FString& Rows);

	FTimerHandle RefreshTimerHandle;
	bool bSeenState = false;
	bool bShownBoardingStarted = false;
	bool bShownFinalCall = false;
};

/**
 *  The cabin's FASTEN SEAT BELTS sign (Decision 4): lit from Boarding to the end of Launch and during Arrival, on runs
 *  that carry passengers; in Ticket Check, Cruise and In-flight Events it follows the cockpit switch (stage 12,
 *  ASeatBeltSignSwitch; UPassengerManifestComponent::IsSeatBeltSignLit).
 *  Every machine reads the replicated phase and switch (polled); optional ding when it lights. Not replicated itself.
 */
UCLASS()
class ASeatBeltSign : public AActor
{
	GENERATED_BODY()

public:

	ASeatBeltSign();

	bool IsLit() const { return bLit; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Played at the sign when it lights (every machine). Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sign|Sound")
	TObjectPtr<USoundBase> LightOnSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sign")
	FColor LitColor = FColor(255, 122, 47);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sign")
	FColor UnlitColor = FColor(74, 82, 102);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<USceneComponent> Root;

	/** The sign's housing (always shown). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<UStaticMeshComponent> HousingMesh;

	/** A glowing lamp mesh shown only while lit (give it an emissive material). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<UStaticMeshComponent> LampMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<UTextRenderComponent> SignText;

private:

	void Refresh();
	void ApplyLit();

	FTimerHandle RefreshTimerHandle;
	bool bLit = false;
	bool bSeenState = false;
};
