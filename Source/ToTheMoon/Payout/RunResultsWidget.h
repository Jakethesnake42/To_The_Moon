// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Mission/MissionTypes.h"
#include "Payout/PayoutTypes.h"
#include "RunResultsWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UVerticalBox;
class UHorizontalBox;
class USoundBase;
class UWidget;

/**
 *  The results screen (Docs/RefuelPayout_Plan.md, Decision 12): Gopher Spacelines' "Statement of Account". Local UI on
 *  every machine, read from the replicated run summary (UPayoutComponent) and the mission phase. It builds its own
 *  widget tree in code, so it works with no widget asset; AToTheMoonPlayerController shows and hides it (and owns the
 *  input mode) through UPayoutComponent::ShouldShowRunResults.
 *
 *  Layout: header band (contract, destination, run time, crew), delivery receipt table, bonuses, pre-flight and fuel
 *  lines, fees grouped by category with subtotals, net profit or NET LOSS, Gibby's stamp (thunks in last) and his line.
 *  CONTINUE (host only) calls AToTheMoonPlayerController::RequestNextRun; everyone else reads "Waiting for <host> to
 *  start the next run".
 *
 *  A Blueprint subclass may restyle it: with its own widget tree nothing is built here (the subclass reads the summary
 *  itself); the sound and timing knobs below work either way.
 */
UCLASS()
class URunResultsWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	URunResultsWidget(const FObjectInitializer& ObjectInitializer);

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Played once when the stamp lands (optional; no sounds ship yet). */
	UPROPERTY(EditDefaultsOnly, Category = "Results")
	TObjectPtr<USoundBase> StampSound;

	/** The stamp waits this long after the statement appears, then slams down (s). */
	UPROPERTY(EditDefaultsOnly, Category = "Results", meta = (ClampMin = "0", Units = "Seconds"))
	float StampDelaySeconds = 1.2f;

	/** The slam: scale from StampStartScale to 1 over this long (s). */
	UPROPERTY(EditDefaultsOnly, Category = "Results", meta = (ClampMin = "0.01", Units = "Seconds"))
	float StampSlamSeconds = 0.16f;

	UPROPERTY(EditDefaultsOnly, Category = "Results", meta = (ClampMin = "1"))
	float StampStartScale = 2.6f;

	/** The stamp's tilt (degrees). */
	UPROPERTY(EditDefaultsOnly, Category = "Results")
	float StampAngleDegrees = -9.0f;

private:

	/** Builds the fixed frame (paper, header band, scroll body, footer, buttons). */
	void BuildLayout();

	/** Fills the frame from the current summary and phase. */
	void RefreshContent();

	/** The stamp animation (scale slam, then a small thunk). */
	void UpdateStamp(float DeltaTime);

	UFUNCTION()
	void HandleContinueClicked();

	// Small builders
	UTextBlock* MakeText(const FText& Text, FName Typeface, int32 Size, const FLinearColor& Color);
	void AddSectionHeading(const FText& Text);
	void AddRow(const TArray<TPair<UWidget*, float>>& Cells, const FMargin& RowPadding);
	void AddMoneyRow(const FText& Label, int32 Amount, FName Typeface, int32 Size, const FLinearColor& Color, float Indent, bool bPlus = false);
	void AddRule();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CompleteTagText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeaderText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> BodyBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NetLabelText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NetAmountText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BestText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GibbyText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> StampOuter;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StampText;

	/** The TOWED stamp beside Gibby's (F3: the hull reached 0 and the Gopher Recovery Tug brought the ship in). */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> TowedStamp;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ContinueButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ContinueLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WaitingText;

	/** What the content shows now (refresh on a change). */
	int32 ShownBuildSerial = -1;
	EMissionPhase ShownPhase = EMissionPhase::None;
	ECrewRating ShownRating = ECrewRating::None;
	bool bShownAsHost = false;

	/** Stamp animation: time since it was (re)started; landed = the sound played. */
	float StampElapsed = 0.0f;
	bool bStampLanded = false;

	/** CONTINUE was pressed: disabled until this runs out (the server refuses doubles anyway). */
	float ContinueCooldown = 0.0f;
};
