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
class UWidgetSwitcher;
class UWrapBox;

/**
 *  The results screen (Docs/RefuelPayout_Plan.md, Decision 12): Gopher Spacelines' "Statement of Account". Local UI on
 *  every machine, read from the replicated run summary (UPayoutComponent) and the mission phase. It builds its own
 *  widget tree in code, so it works with no widget asset; AToTheMoonPlayerController shows and hides it (and owns the
 *  input mode) through UPayoutComponent::ShouldShowRunResults.
 *
 *  Layout (Decision 12, "report card at a glance", Dec 2026): two pages behind a DETAILS toggle.
 *   - Summary (opens first): one header line (contract, run, time); NET PROFIT or NET LOSS in big type with Gibby's
 *     stamp beside it; a meter of this run against the best possible; Gibby's line; a row of tally tiles (cargo and
 *     passenger pips, hull, fuel, pre-flight), each a big value and one short line; the pay + bonus - fees sum and the
 *     three biggest fee categories.
 *   - Details: the full statement (crew, receipt, passenger manifest, bonuses, ship's record, every fee line, net).
 *  DETAILS / SUMMARY is local to each player. CONTINUE (host only) calls AToTheMoonPlayerController::RequestNextRun;
 *  everyone else reads "Waiting for <host> to start the next run".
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

	/** The summary page: hero numbers, meter, tally tiles, money line. */
	void RefreshSummaryPage(const FRunSummary& Summary);

	/** The details page: the full statement, every line. */
	void RefreshDetailsPage(const FRunSummary& Summary);

	/** R1: the company ledger strip on the summary page, from the replicated company (hidden until the run is banked). */
	void RefreshLedgerStrip();

	/** R1: the company ledger section at the end of the details page. */
	void AddLedgerSection();

	/** Shows the summary (false) or the details page (true); local only. */
	void SetDetailsShown(bool bShow);

	/** The stamp animation (scale slam, then a small thunk). */
	void UpdateStamp(float DeltaTime);

	UFUNCTION()
	void HandleContinueClicked();

	UFUNCTION()
	void HandleDetailsClicked();

	// Small builders
	UTextBlock* MakeText(const FText& Text, FName Typeface, int32 Size, const FLinearColor& Color);

	/** V5: a HUD glyph (T_Icon_*) tinted Color at SizePx, else Fallback as text. */
	UWidget* MakeGlyph(const TCHAR* IconName, const TCHAR* Fallback, const FLinearColor& Color, float SizePx);
	void AddSectionHeading(const FText& Text);
	void AddRow(const TArray<TPair<UWidget*, float>>& Cells, const FMargin& RowPadding);
	void AddMoneyRow(const FText& Label, int32 Amount, FName Typeface, int32 Size, const FLinearColor& Color, float Indent, bool bPlus = false);
	void AddRule();

	/** One tally pip: a small square in Color with an ink edge (hollow = cream inside, for "didn't happen"). */
	UWidget* MakePip(const FLinearColor& Color, bool bHollow = false);

	/** One tally tile on the summary page: a small heading, a big value, optional pips, one short line. */
	void AddTallyTile(const FText& Heading, const FText& Value, const FLinearColor& ValueColor, UWrapBox* Pips, const FText& Note);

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

	/** Summary (0) and details (1). */
	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> PageSwitcher;

	/** The run-against-best meter: rebuilt with the fill share on each refresh. */
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> MeterBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> TallyBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyPayText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyBonusText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyFeesText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BiggestFeesText;

	/** Stage 17 V3: the CREW row on the front card ("Crew: 2 of 3 reported for duty", the first death lines). */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CrewSummaryText;

	/** Lines in CrewSummaryText (0 when hidden): the card grows by them. */
	int32 ShownCrewFrontLines = 0;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DetailsButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailsLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GibbyText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> StampOuter;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StampText;

	/** The TOWED stamp beside Gibby's (F3: the hull reached 0 and the Gopher Recovery Tug brought the ship in). */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> TowedStamp;

	/** The stamp's words: TOWED, or BERTH REFUSED (F7D.5b; TOWED wins). */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TowedStampText;

	/** Stage 17 V3.8: the red TOTAL LOSS stamp (the all-dead end), beside TOWED when both apply. Placeholder look (V5). */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> TotalLossStamp;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ContinueButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ContinueLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WaitingText;

	/** R1 (Docs/RewardLoop_Plan.md section 10): the ledger strip under the money line, its closing balance, CREDIT HOLD. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> LedgerStrip;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LedgerText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LedgerClosingText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CreditHoldStamp;

	/** The company's ChangeSerial the content shows (the ledger can land after the statement). */
	int32 ShownCompanySerial = -1;

	/** What the content shows now (refresh on a change). */
	int32 ShownBuildSerial = -1;
	EMissionPhase ShownPhase = EMissionPhase::None;
	ECrewRating ShownRating = ECrewRating::None;
	bool bShownAsHost = false;

	/** This player opened the details page. */
	bool bDetailsShown = false;

	/** Stamp animation: time since it was (re)started; landed = the sound played. */
	float StampElapsed = 0.0f;
	bool bStampLanded = false;

	/** CONTINUE was pressed: disabled until this runs out (the server refuses doubles anyway). */
	float ContinueCooldown = 0.0f;
};
