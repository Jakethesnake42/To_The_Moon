// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CabinSigns.generated.h"

class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInterface;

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

	/** Tests: the front's lines against the flip-card rows, one line each ("row 2 \"P-01 ...\": z ... in card row ...:
	 *  ok"); false if any line leaves its card row (crosses a gap) or overhangs the cards. */
	bool DescribeFrontLayout(TArray<FString>& OutLines) const;

	/** Tests: what the front's card row Row (0 = the top) shows now. */
	FString GetFrontLineText(int32 Row) const;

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

	/** R2 recheck 2 [Claude, 25 Dec 2026]: the pale front is a split-flap board with three flip-card rows (the mesh
	 *  script's), one line per row: HeaderText in the top row, RowsText and this one a passenger each in the two below.
	 *  More passengers than rows page every BoardPageSeconds (the header shows "1/2"). The back (BackHeaderText,
	 *  BackRowsText) keeps the Blueprint's design: the header and every passenger in one block. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UTextRenderComponent> FrontRow3Text;

	/** Seconds per page of passengers on the front when they outnumber its card rows (paged on server time: every
	 *  machine shows the same page). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (ClampMin = "1.0"))
	float BoardPageSeconds = 4.0f;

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

	/** The colours by face (overriding the text components' own): Hull Cream on the flip cards of the front (the terminal
	 *  side; R3 editor round: the cards read about RGB 32,47,37 in the deck's shade, where ink was unreadable), amber on
	 *  the dark back (the hold side). Off = the components keep their Blueprint colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board")
	bool bColourByFace = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (EditCondition = "bColourByFace"))
	FColor FrontTextColor = FColor(244, 234, 213);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (EditCondition = "bColourByFace"))
	FColor BackTextColor = FColor(224, 86, 16);

	/** R3 editor round [Claude, 25 Dec 2026]: both faces' text material, M_SignText_Unlit by default (unlit, the text
	 *  colour x EyeAdaptationInverse: it reads the same in the deck's shade as in sun; on the lit default the cream came
	 *  out about 5 grey above the cards). Built by Tools/Tests/passengers/make_sign_text_material.py. Unset or missing:
	 *  the Blueprint's text material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board")
	TSoftObjectPtr<UMaterialInterface> FaceTextMaterial;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UTextRenderComponent> BackHeaderText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UTextRenderComponent> BackRowsText;

	virtual void OnConstruction(const FTransform& Transform) override;

private:

	void Refresh();

	/** Places and styles both faces (OnConstruction and BeginPlay): the front's lines on the card rows, the back from
	 *  the Blueprint's design (its archetype's text components, never the moved front ones). */
	void MirrorBackFaces(bool bLog = false);

	/** The front's line for card row Row (0-2), or null. */
	UTextRenderComponent* GetFrontLine(int32 Row) const;

	/** A front line's type: the card row's height share, shrunk to fit the cards' span. */
	void FitFrontLine(UTextRenderComponent* Line) const;

	/** The outermost board surface in front of Text's area, as a distance along Normal (actor space) from the centre
	 *  plane; < 0 without a hit. */
	float FindFaceDistance(const FVector& TextAt, const FVector& Normal) const;

	/** The front pages Rows onto its card rows under the header; the back shows them all. */
	void SetBoardText(const FString& Header, const TArray<FString>& Rows, const TArray<FString>* FrontRows = nullptr);

	FTimerHandle RefreshTimerHandle;
	bool bSeenState = false;
	bool bShownBoardingStarted = false;
	bool bShownFinalCall = false;

	/** Switch-on S3, local: the contract the Hangar rows last showed (a change clacks the rows over). */
	FString ShownHangarFlight;

	/** Switch-on S3: SFX_FlipClack, loaded the first time the rows clack. */
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> FlipClackSound;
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
