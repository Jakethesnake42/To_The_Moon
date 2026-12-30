// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ToTheMoonHUD.generated.h"

/**
 *  Client-side HUD (every machine draws its own from replicated state).
 *   - Player-facing (ships in Shipping): the "Next step" objective line at the top centre (NextStep on|off), the Use
 *     prompt with a key cap and the hold bar, the latest notice, the seated pilot's panel, and the PA subtitle. All in
 *     the readable style: dark rounded panels, text scaled with the viewport height (about 2x the old size at 1080p),
 *     keys drawn as Hi-Vis key caps ("[E]" in a line becomes a cap).
 *   - Debug lines (not in Shipping): mission, manifest, passengers, checklist, nav, field, damage, delivery, refuel and
 *     payout lines at the top left, under the Next step panel (toggle with MissionHUD).
 */
UCLASS()
class AToTheMoonHUD : public AHUD
{
	GENERATED_BODY()

public:

	virtual void DrawHUD() override;

	/** Shows or hides the debug mission line. */
	void ToggleMissionLine() { bShowMissionLine = !bShowMissionLine; }

	bool IsMissionLineVisible() const { return bShowMissionLine; }

	/** Builds the debug mission line text (also used by the MissionStatus command). */
	static FString BuildMissionLine(const UObject* WorldContextObject);

	/**
	 *  Builds the debug manifest line (also used by the ManifestStatus command), e.g.
	 *  "Manifest 3/4 aboard | Left: C-04 Heavy" or "Manifest (closed) 3/4 aboard | Forfeit: C-04 Heavy".
	 *  Empty when there is no manifest to show.
	 */
	static FString BuildManifestLine(const UObject* WorldContextObject);

	/**
	 *  The "Next step" objective for this player (any side, from the replicated phase, manifests, checklist, delivery,
	 *  refuel and nav state): one or two lines, "[E]" marks a key. Empty with no mission. For example
	 *  "Load the crates into the hold (3/4), then hold [E] on the green READY button (back of the hold, starboard wall)".
	 */
	static void BuildNextStepLines(const APlayerController* PC, TArray<FString>& OutLines);

	/** The NextStep console command. */
	void SetNextStepShown(bool bShow) { bShowNextStep = bShow; }
	bool IsNextStepShown() const { return bShowNextStep; }

	/** Tests (the pillbox HUD shots): last frame's seated-gunner panel and vitals rects (invalid when not drawn) and canvas size. */
	const FBox2D& GetLastGunnerPanelRect() const { return LastGunnerPanelRect; }
	const FBox2D& GetLastGunnerVitalsRect() const { return LastGunnerVitalsRect; }
	FVector2D GetLastCanvasSize() const { return LastCanvasSize; }
	float GetGunnerCornerWidthShare() const { return GunnerCornerWidthShare; }
	/** Tests: last frame's "SAVE!" cue strength over the gunsight (0 when not shown). */
	float GetLastSaveCueAlpha() const { return LastSaveCueAlpha; }

protected:

	/** Draws "[E] Ready to Launch (hold)" (or the hold bar) under the crosshair when the local player looks at something
	 *  usable. Returns the panel's bottom (or its top spot when there is no prompt). */
	float DrawUsePrompt();

	/** The Next step panel at the top centre; returns its bottom (the debug lines start under it). */
	float DrawNextStep();

	/** The latest notice for this player at TopY (under the prompt; in the top stack while seated as pilot), wrapped to
	 *  WrapFraction x ClipX. Returns its bottom (TopY when there is none). */
	float DrawNotice(float TopY, float WrapFraction);

	/** The seated pilot's panel at the bottom left, over the speed and hull dials (ArtStyle "HUD placement for the seated
	 *  pilot"); returns its top (ClipY when there is none). */
	float DrawPilotPanel();

	/** Gibby's PA subtitle in the top stack under the Next step panel (UShipPASubsystem). Returns its bottom (TopY when
	 *  there is none). */
	float DrawPASubtitle(float TopY);

	/** Local: the local player's pawn sits in a pilot seat. */
	bool IsLocalPlayerSeatedPilot() const;

	/** Whether the debug mission line is drawn. */
	UPROPERTY(EditAnywhere, Category = "Mission")
	bool bShowMissionLine = true;

	/** Whether the Next step line is drawn (NextStep on|off). */
	UPROPERTY(EditAnywhere, Category = "HUD")
	bool bShowNextStep = true;

	/** Prompt text scale at 1080 px tall (the old prompt was 1.0); it scales with the viewport height. */
	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0.5"))
	float PromptScaleAt1080 = 2.0f;

	/** Never smaller than this (small PIE windows stay readable). */
	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0.5"))
	float MinTextScale = 1.25f;

	/** The Next step line, the notice and the PA subtitle, relative to the prompt; the pilot panel's several lines. */
	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0.2"))
	float NextStepScaleFactor = 0.8f;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0.2"))
	float PilotPanelScaleFactor = 0.7f;

	/** The seated Rock-Buster gunner: the panel (bottom left) and the vitals row (bottom right) each stay within this share
	 *  of the screen width from their edge, GunnerCornerMarginShare in from it; the dome's band repeater spans the middle
	 *  (about 28 % to 72 %, Docs/Art/Pillbox_Brief.md). */
	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0.1", ClampMax = "0.5"))
	float GunnerCornerWidthShare = 0.26f;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0", ClampMax = "0.1"))
	float GunnerCornerMarginShare = 0.015f;

	/** The pilot panel lists the flying keys for this long after sitting down, and for PilotKeysAfterAutoSeconds after
	 *  each AUTO toggle; otherwise only the status, "[Space] leave the seat" and the hint (AsteroidField_Brief Review 1). */
	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0", Units = "Seconds"))
	float PilotKeysAfterSitSeconds = 12.0f;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = "0", Units = "Seconds"))
	float PilotKeysAfterAutoSeconds = 6.0f;

private:

	/** The prompt's text scale this frame. */
	float GetTextScale() const;

	/** Where the debug lines start this frame (under the whole top stack). */
	float DebugLinesTop = 24.0f;

	/** Local: when the pilot panel's key lines show (the seat the player sat in, since when, and the last AUTO state). */
	TWeakObjectPtr<const AActor> KeysSeat;
	double KeysShowUntil = 0.0;
	bool bKeysLastAuto = false;

	FBox2D LastGunnerPanelRect = FBox2D(ForceInit);
	FBox2D LastGunnerVitalsRect = FBox2D(ForceInit);
	float LastSaveCueAlpha = 0.0f;

	/** Pillbox P2: the "SAVE!" cue's bottom edge (share of the screen height, above the gunsight at 0.5) and size. */
	UPROPERTY(EditAnywhere, Category = "HUD|Pillbox", meta = (ClampMin = "0.1", ClampMax = "0.5"))
	float SaveCueHeightShare = 0.44f;

	UPROPERTY(EditAnywhere, Category = "HUD|Pillbox", meta = (ClampMin = "0.5"))
	float SaveCueTextScale = 2.0f;
	FVector2D LastCanvasSize = FVector2D::ZeroVector;
};
