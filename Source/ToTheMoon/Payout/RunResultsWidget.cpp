// Copyright Epic Games, Inc. All Rights Reserved.

#include "Payout/RunResultsWidget.h"
#include "Payout/PayoutComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "RunResults"

namespace TTMResultsStyle
{
	// Docs/ArtStyle.md, company brand and signal colours
	FLinearColor ResultsHex(const TCHAR* Hex) { return FLinearColor(FColor::FromHex(Hex)); }

	FLinearColor ResultsInk()		{ return ResultsHex(TEXT("1B1B1F")); }
	FLinearColor ResultsCream()		{ return ResultsHex(TEXT("F4EAD5")); }
	FLinearColor ResultsOrange()	{ return ResultsHex(TEXT("FF7A2F")); }
	FLinearColor ResultsTeal()		{ return ResultsHex(TEXT("1F7A8C")); }
	FLinearColor ResultsSlate()		{ return ResultsHex(TEXT("4A5266")); }
	FLinearColor ResultsRed()		{ return ResultsHex(TEXT("E63946")); }

	constexpr float ResultsPaperWidth = 1080.0f;
	constexpr float ResultsPaperHeight = 940.0f;
	constexpr float ResultsThunkSeconds = 0.12f;
	constexpr float ResultsContinueCooldownSeconds = 2.0f;
}

URunResultsWidget::URunResultsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// The controller focuses this widget in UI-only input mode
	SetIsFocusable(true);
}

TSharedRef<SWidget> URunResultsWidget::RebuildWidget()
{
	// No widget asset: build the tree in code. A Blueprint subclass with its own tree keeps it.
	if (!IsDesignTime() && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void URunResultsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	ShownBuildSerial = -1;
	ShownRating = ECrewRating::None;
	RefreshContent();
}

void URunResultsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// The summary can be rebuilt during Payout (a late fee) and the phase can move on to Complete: refresh on a change
	const UPayoutComponent* Payout = UPayoutComponent::Get(this);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const int32 Serial = Payout ? Payout->GetRunSummary().BuildSerial : -1;
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	const bool bHost = UPayoutComponent::IsLocalPlayerTheHost(GetOwningPlayer());
	if (Serial != ShownBuildSerial || Phase != ShownPhase || bHost != bShownAsHost)
	{
		RefreshContent();
	}

	UpdateStamp(InDeltaTime);

	if (ContinueCooldown > 0.0f)
	{
		ContinueCooldown -= InDeltaTime;
		if (ContinueCooldown <= 0.0f && ContinueButton && ContinueLabel)
		{
			ContinueButton->SetIsEnabled(true);
			ContinueLabel->SetText(LOCTEXT("Continue", "CONTINUE"));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Builders

UTextBlock* URunResultsWidget::MakeText(const FText& Text, FName Typeface, int32 Size, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(Typeface, Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	return Block;
}

void URunResultsWidget::AddSectionHeading(const FText& Text)
{
	if (!BodyBox)
	{
		return;
	}
	UTextBlock* Heading = MakeText(Text, TEXT("Black"), 17, TTMResultsStyle::ResultsTeal());
	UVerticalBoxSlot* HeadingSlot = BodyBox->AddChildToVerticalBox(Heading);
	HeadingSlot->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 4.0f));
}

void URunResultsWidget::AddRule()
{
	if (!BodyBox)
	{
		return;
	}
	UBorder* Rule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Rule->SetBrushColor(TTMResultsStyle::ResultsSlate());
	Rule->SetPadding(FMargin(0.0f, 1.0f));
	UVerticalBoxSlot* RuleSlot = BodyBox->AddChildToVerticalBox(Rule);
	RuleSlot->SetPadding(FMargin(0.0f, 4.0f));
	RuleSlot->SetHorizontalAlignment(HAlign_Fill);
}

void URunResultsWidget::AddRow(const TArray<TPair<UWidget*, float>>& Cells, const FMargin& RowPadding)
{
	if (!BodyBox)
	{
		return;
	}
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		UWidget* Cell = Cells[Index].Key;
		if (!Cell)
		{
			continue;
		}
		UHorizontalBoxSlot* CellSlot = Row->AddChildToHorizontalBox(Cell);
		CellSlot->SetVerticalAlignment(VAlign_Center);
		// Weight > 0: a fill column with that share of the row; otherwise as wide as its content
		const float Weight = Cells[Index].Value;
		FSlateChildSize Size(Weight > 0.0f ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic);
		Size.Value = Weight > 0.0f ? Weight : 1.0f;
		CellSlot->SetSize(Size);
		// The last cell is the money column: right-aligned
		if (Index == Cells.Num() - 1 && Cells.Num() > 1)
		{
			CellSlot->SetHorizontalAlignment(HAlign_Right);
		}
	}
	UVerticalBoxSlot* RowSlot = BodyBox->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(RowPadding);
}

void URunResultsWidget::AddMoneyRow(const FText& Label, int32 Amount, FName Typeface, int32 Size, const FLinearColor& Color, float Indent, bool bPlus)
{
	UTextBlock* LabelText = MakeText(Label, Typeface, Size, Color);
	LabelText->SetAutoWrapText(true);
	const FText AmountValue = bPlus
		? FText::Format(LOCTEXT("PlusAmount", "+{0}"), UPayoutComponent::FormatMoney(Amount))
		: UPayoutComponent::FormatMoney(Amount);
	UTextBlock* AmountText = MakeText(AmountValue, Typeface, Size, Color);
	AmountText->SetJustification(ETextJustify::Right);
	AddRow({ { LabelText, 1.0f }, { AmountText, 0.0f } }, FMargin(Indent, 1.0f, 0.0f, 1.0f));
}

void URunResultsWidget::BuildLayout()
{
	using namespace TTMResultsStyle;

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ResultsRoot"));
	WidgetTree->RootWidget = Root;

	// Dim the game behind the statement
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.008f, 0.009f, 0.025f, 0.82f));
	UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim);
	DimSlot->SetHorizontalAlignment(HAlign_Fill);
	DimSlot->SetVerticalAlignment(VAlign_Fill);

	// A fixed-size sheet of paper, scaled down to fit small windows (never up)
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("PaperScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	UOverlaySlot* ScaleSlot = Root->AddChildToOverlay(Scale);
	ScaleSlot->SetHorizontalAlignment(HAlign_Fill);
	ScaleSlot->SetVerticalAlignment(VAlign_Fill);
	ScaleSlot->SetPadding(FMargin(24.0f));

	USizeBox* PaperSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PaperSize"));
	PaperSize->SetWidthOverride(ResultsPaperWidth);
	PaperSize->SetHeightOverride(ResultsPaperHeight);
	Scale->SetContent(PaperSize);

	UBorder* Paper = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Paper"));
	Paper->SetBrushColor(ResultsCream());
	Paper->SetPadding(FMargin(0.0f));
	PaperSize->SetContent(Paper);

	UVerticalBox* PaperBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PaperBox"));
	Paper->SetContent(PaperBox);

	// ---- Header band ----
	UBorder* Band = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderBand"));
	Band->SetBrushColor(ResultsOrange());
	Band->SetPadding(FMargin(28.0f, 14.0f));
	UVerticalBoxSlot* BandSlot = PaperBox->AddChildToVerticalBox(Band);
	BandSlot->SetHorizontalAlignment(HAlign_Fill);

	UVerticalBox* BandBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Band->SetContent(BandBox);

	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	BandBox->AddChildToVerticalBox(TitleRow);
	TitleText = MakeText(LOCTEXT("Title", "GOPHER SPACELINES  -  STATEMENT OF ACCOUNT"), TEXT("Black"), 26, ResultsCream());
	UHorizontalBoxSlot* TitleSlot = TitleRow->AddChildToHorizontalBox(TitleText);
	TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	CompleteTagText = MakeText(LOCTEXT("RunComplete", "RUN COMPLETE"), TEXT("Bold"), 16, ResultsInk());
	UHorizontalBoxSlot* TagSlot = TitleRow->AddChildToHorizontalBox(CompleteTagText);
	TagSlot->SetVerticalAlignment(VAlign_Center);

	HeaderText = MakeText(FText::GetEmpty(), TEXT("Bold"), 14, ResultsInk());
	HeaderText->SetAutoWrapText(true);
	UVerticalBoxSlot* HeaderSlot = BandBox->AddChildToVerticalBox(HeaderText);
	HeaderSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

	// ---- Body (scrolls when the bill is long) ----
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("BodyScroll"));
	UVerticalBoxSlot* ScrollSlot = PaperBox->AddChildToVerticalBox(Scroll);
	ScrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ScrollSlot->SetPadding(FMargin(28.0f, 6.0f, 28.0f, 6.0f));
	BodyBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Body"));
	Scroll->AddChild(BodyBox);

	// ---- Footer: net, Gibby's line, the stamp ----
	UBorder* FooterRule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FooterRule->SetBrushColor(ResultsInk());
	FooterRule->SetPadding(FMargin(0.0f, 1.5f));
	UVerticalBoxSlot* FooterRuleSlot = PaperBox->AddChildToVerticalBox(FooterRule);
	FooterRuleSlot->SetPadding(FMargin(28.0f, 0.0f));

	UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Footer"));
	UVerticalBoxSlot* FooterSlot = PaperBox->AddChildToVerticalBox(Footer);
	FooterSlot->SetPadding(FMargin(28.0f, 10.0f, 28.0f, 4.0f));

	UVerticalBox* NetBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBoxSlot* NetBoxSlot = Footer->AddChildToHorizontalBox(NetBox);
	NetBoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	NetBoxSlot->SetVerticalAlignment(VAlign_Center);

	UHorizontalBox* NetRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	NetBox->AddChildToVerticalBox(NetRow);
	NetLabelText = MakeText(LOCTEXT("NetProfit", "NET PROFIT"), TEXT("Black"), 32, ResultsInk());
	UHorizontalBoxSlot* NetLabelSlot = NetRow->AddChildToHorizontalBox(NetLabelText);
	NetLabelSlot->SetPadding(FMargin(0.0f, 0.0f, 28.0f, 0.0f));
	NetAmountText = MakeText(FText::GetEmpty(), TEXT("Black"), 32, ResultsTeal());
	NetRow->AddChildToHorizontalBox(NetAmountText);

	BestText = MakeText(FText::GetEmpty(), TEXT("Regular"), 13, ResultsSlate());
	BestText->SetAutoWrapText(true);	// stays inside its column, never under the stamp
	NetBox->AddChildToVerticalBox(BestText);

	GibbyText = MakeText(FText::GetEmpty(), TEXT("Italic"), 18, ResultsInk());
	GibbyText->SetAutoWrapText(true);
	UVerticalBoxSlot* GibbySlot = NetBox->AddChildToVerticalBox(GibbyText);
	GibbySlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));

	// TOWED (F3): a red stamp tilted the other way, shown only when the Gopher Recovery Tug brought the ship in
	TowedStamp = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TowedStamp"));
	TowedStamp->SetPadding(FMargin(4.0f));
	TowedStamp->SetBrushColor(ResultsRed());
	TowedStamp->SetRenderTransformAngle(6.0f);
	TowedStamp->SetVisibility(ESlateVisibility::Collapsed);
	UHorizontalBoxSlot* TowedSlot = Footer->AddChildToHorizontalBox(TowedStamp);
	TowedSlot->SetVerticalAlignment(VAlign_Center);
	TowedSlot->SetPadding(FMargin(24.0f, 0.0f, 0.0f, 0.0f));
	UBorder* TowedInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TowedInner->SetBrushColor(ResultsCream());
	TowedInner->SetPadding(FMargin(16.0f, 6.0f));
	TowedStamp->SetContent(TowedInner);
	TowedInner->SetContent(MakeText(LOCTEXT("TowedStamp", "TOWED"), TEXT("Black"), 30, ResultsRed()));

	// The stamp: a coloured frame round a cream box, tilted, slammed down last
	StampOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Stamp"));
	StampOuter->SetPadding(FMargin(5.0f));
	StampOuter->SetRenderTransformAngle(StampAngleDegrees);
	StampOuter->SetRenderOpacity(0.0f);
	UHorizontalBoxSlot* StampSlot = Footer->AddChildToHorizontalBox(StampOuter);
	StampSlot->SetVerticalAlignment(VAlign_Center);
	// Room for the tilt: a rotated stamp draws outside its layout box (about 12 px each side at -9 degrees)
	StampSlot->SetPadding(FMargin(44.0f, 0.0f, 16.0f, 0.0f));

	UBorder* StampInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	StampInner->SetBrushColor(ResultsCream());
	StampInner->SetPadding(FMargin(22.0f, 8.0f));
	StampOuter->SetContent(StampInner);
	StampText = MakeText(FText::GetEmpty(), TEXT("Black"), 38, ResultsRed());
	StampInner->SetContent(StampText);

	// ---- Bottom bar: CONTINUE (host) or the waiting note ----
	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BottomBar"));
	UVerticalBoxSlot* BottomSlot = PaperBox->AddChildToVerticalBox(Bottom);
	BottomSlot->SetPadding(FMargin(28.0f, 6.0f, 28.0f, 18.0f));

	WaitingText = MakeText(FText::GetEmpty(), TEXT("Regular"), 16, ResultsSlate());
	WaitingText->SetAutoWrapText(true);
	UHorizontalBoxSlot* WaitingSlot = Bottom->AddChildToHorizontalBox(WaitingText);
	WaitingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	WaitingSlot->SetVerticalAlignment(VAlign_Center);

	ContinueButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ContinueButton"));
	ContinueButton->SetBackgroundColor(ResultsOrange());
	ContinueButton->OnClicked.AddDynamic(this, &URunResultsWidget::HandleContinueClicked);
	UHorizontalBoxSlot* ContinueSlot = Bottom->AddChildToHorizontalBox(ContinueButton);
	ContinueSlot->SetVerticalAlignment(VAlign_Center);
	ContinueLabel = MakeText(LOCTEXT("Continue", "CONTINUE"), TEXT("Black"), 22, ResultsInk());
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(ContinueButton->SetContent(ContinueLabel)))
	{
		LabelSlot->SetPadding(FMargin(28.0f, 6.0f));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Content

void URunResultsWidget::RefreshContent()
{
	using namespace TTMResultsStyle;

	const UPayoutComponent* Payout = UPayoutComponent::Get(this);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	ShownBuildSerial = Payout ? Payout->GetRunSummary().BuildSerial : -1;
	ShownPhase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	bShownAsHost = UPayoutComponent::IsLocalPlayerTheHost(GetOwningPlayer());

	// A Blueprint restyle with its own tree: nothing of ours to fill
	if (!Payout || !BodyBox)
	{
		return;
	}

	const FRunSummary& Summary = Payout->GetRunSummary();

	// ---- Header ----
	if (CompleteTagText)
	{
		CompleteTagText->SetVisibility(ShownPhase == EMissionPhase::Complete ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (HeaderText)
	{
		const FText Crew = Summary.CrewNames.Num() > 0 ? FText::FromString(FString::Join(Summary.CrewNames, TEXT(", "))) : LOCTEXT("NoCrew", "-");
		HeaderText->SetText(FText::Format(LOCTEXT("HeaderLine", "{0}  |  {1} run to {2}  |  Run time {3}  |  Crew: {4}"),
			Summary.ContractName, UMissionDirectorComponent::GetRunTypeDisplayName(Summary.RunType), Summary.DestinationName,
			FText::FromString(UPayoutComponent::FormatRunTime(Summary.RunTimeSeconds)), Crew));
	}

	// ---- Body ----
	BodyBox->ClearChildren();

	// Delivery receipt
	// A passenger run has no cargo receipt: its passenger section stands alone
	if (Summary.Crates.Num() > 0 || Summary.Passengers.Num() == 0)
	{
		AddSectionHeading(LOCTEXT("ReceiptHeading", "DELIVERY RECEIPT"));
	}
	if (Summary.Crates.Num() == 0 && Summary.Passengers.Num() == 0)
	{
		AddRow({ { MakeText(LOCTEXT("NoCargo", "No cargo on this run."), TEXT("Regular"), 15, ResultsSlate()), 1.0f } }, FMargin(0.0f, 1.0f));
	}
	for (const FRunCrateLine& Line : Summary.Crates)
	{
		const bool bDelivered = Line.Outcome == EDeliveryOutcome::Delivered;
		const bool bShowCondition = bDelivered || Line.Outcome == EDeliveryOutcome::Undelivered;
		const FLinearColor RowColor = bDelivered ? ResultsInk() : ResultsRed();

		FText Condition;
		if (bShowCondition)
		{
			switch (Line.Condition)
			{
			case ECargoCondition::Damaged:	Condition = FText::Format(LOCTEXT("ConditionDamaged", "Damaged ({0})"), FText::AsNumber(Line.DentCount)); break;
			case ECargoCondition::Smashed:	Condition = LOCTEXT("ConditionSmashed", "Smashed"); break;
			default:						Condition = LOCTEXT("ConditionIntact", "Intact"); break;
			}
		}
		const FText Timing = bDelivered ? (Line.bLate ? LOCTEXT("TimingLate", "Late") : LOCTEXT("TimingOnTime", "On time")) : FText::GetEmpty();
		const FText Multiplier = (bDelivered && Line.PayMultiplier < 0.999f)
			? FText::FromString(FString::Printf(TEXT("x%s"), *FString::SanitizeFloat(FMath::RoundToFloat(Line.PayMultiplier * 100.0f) / 100.0f)))
			: FText::GetEmpty();

		UTextBlock* PayText = MakeText(UPayoutComponent::FormatMoney(Line.Pay), TEXT("Bold"), 15, RowColor);
		PayText->SetJustification(ETextJustify::Right);
		AddRow({
			{ MakeText(FText::FromString(Line.Label), TEXT("Bold"), 15, ResultsInk()), 0.20f },
			{ MakeText(UPayoutComponent::GetCrateOutcomeText(Line.Outcome), TEXT("Regular"), 15, RowColor), 0.32f },
			{ MakeText(Condition, TEXT("Regular"), 15, Line.Condition == ECargoCondition::Intact ? ResultsInk() : ResultsRed()), 0.16f },
			{ MakeText(Timing, TEXT("Regular"), 15, Line.bLate ? ResultsRed() : ResultsInk()), 0.12f },
			{ MakeText(Multiplier, TEXT("Regular"), 15, ResultsSlate()), 0.08f },
			{ PayText, 0.12f }
		}, FMargin(0.0f, 1.0f));
	}
	// Passengers (stage 7): one row each, the fare paid for everyone aboard at lift-off
	if (Summary.Passengers.Num() > 0)
	{
		AddSectionHeading(LOCTEXT("PassengersHeading", "PASSENGER MANIFEST"));
		for (const FRunPassengerLine& Line : Summary.Passengers)
		{
			const FLinearColor RowColor = Line.bFlew ? ResultsInk() : ResultsRed();
			const FText Outcome = Line.bFlew ? LOCTEXT("PaxFlew", "Flew")
				: (Line.bLeftBehind ? LOCTEXT("PaxLeftBehind", "Left at the gate (rebooked)") : LOCTEXT("PaxNoShow", "Did not fly"));
			const FText Tumbles = Line.Tumbles > 0
				? FText::Format(LOCTEXT("PaxTumbles", "Tumbles: {0}"), FText::AsNumber(Line.Tumbles)) : FText::GetEmpty();

			// Stage 12: the band (ArtStyle mood colour where it reads on the cream card; Fine and Uneasy in ink) and its
			// fare multiplier. No face icon yet (UMG face textures are a later pass).
			FText MoodText = FText::GetEmpty();
			FLinearColor MoodColor = ResultsInk();
			if (Line.bFlew)
			{
				MoodText = FText::FromString(FString::Printf(TEXT("%s %d  x%.2f"), *UPassengerManifestComponent::GetMoodBandName(Line.MoodBand),
					Line.Mood, Line.MoodMultiplier));
				if (Line.MoodBand == EPassengerMoodBand::Happy || Line.MoodBand == EPassengerMoodBand::Upset || Line.MoodBand == EPassengerMoodBand::Furious)
				{
					MoodColor = UPassengerManifestComponent::GetMoodBandColor(Line.MoodBand);
				}
			}

			UTextBlock* FareText = MakeText(UPayoutComponent::FormatMoney(Line.Fare), TEXT("Bold"), 15, RowColor);
			FareText->SetJustification(ETextJustify::Right);
			AddRow({
				{ MakeText(FText::FromString(Line.Label), TEXT("Bold"), 15, ResultsInk()), 0.30f },
				{ MakeText(Outcome, TEXT("Regular"), 15, RowColor), 0.22f },
				{ MakeText(Tumbles, TEXT("Regular"), 15, Line.Tumbles > 0 ? ResultsRed() : ResultsInk()), 0.14f },
				{ MakeText(MoodText, TEXT("Bold"), 15, MoodColor), 0.22f },
				{ FareText, 0.12f }
			}, FMargin(0.0f, 1.0f));
		}
		if (Summary.LuggageLost > 0)
		{
			AddRow({ { MakeText(FText::Format(LOCTEXT("PaxLuggageLost", "Lost luggage: {0} bag(s) (see fees)"), FText::AsNumber(Summary.LuggageLost)),
				TEXT("Italic"), 15, ResultsRed()), 1.0f } }, FMargin(0.0f, 1.0f));
		}
	}

	if (Summary.HazardPay > 0)
	{
		AddMoneyRow(LOCTEXT("HazardPay", "Asteroid zone hazard pay"), Summary.HazardPay, TEXT("Regular"), 15, ResultsInk(), 0.0f);
	}
	AddMoneyRow(LOCTEXT("ContractPay", "Contract pay"), Summary.GrossPay, TEXT("Bold"), 16, ResultsInk(), 520.0f);

	// Bonuses
	if (Summary.Bonuses.Num() > 0)
	{
		AddSectionHeading(LOCTEXT("BonusHeading", "BONUSES"));
		for (const FRunMoneyLine& Bonus : Summary.Bonuses)
		{
			AddMoneyRow(Bonus.Reason, Bonus.Amount, TEXT("Regular"), 15, ResultsTeal(), 0.0f, true);
		}
	}

	// Pre-flight and fuel
	AddSectionHeading(LOCTEXT("RecordHeading", "SHIP'S RECORD"));
	const FText PreflightValue = Summary.ChecklistLine.IsEmpty() ? LOCTEXT("NoChecklist", "No pre-flight record.") : FText::FromString(Summary.ChecklistLine);
	AddRow({
		{ MakeText(LOCTEXT("PreflightLabel", "PRE-FLIGHT"), TEXT("Bold"), 15, ResultsInk()), 0.16f },
		{ MakeText(PreflightValue, TEXT("Regular"), 15, ResultsInk()), 0.84f }
	}, FMargin(0.0f, 1.0f));

	FText FuelValue;
	if (Summary.bRefuelClosed)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Arrived"), FText::AsNumber(FMath::RoundToInt(Summary.ArrivalFuelPercent)));
		Args.Add(TEXT("Left"), FText::AsNumber(FMath::RoundToInt(Summary.DepartureFuelPercent)));
		Args.Add(TEXT("Pumped"), FText::AsNumber(FMath::RoundToInt(Summary.LitresPumped)));
		Args.Add(TEXT("Spilled"), FText::AsNumber(FMath::RoundToInt(Summary.LitresSpilled)));
		Args.Add(TEXT("Braced"), FText::AsNumber(Summary.SurgesBraced));
		Args.Add(TEXT("Surges"), FText::AsNumber(Summary.Surges));
		FuelValue = FText::Format(LOCTEXT("FuelLine", "Arrived {Arrived}%  |  left {Left}%  |  {Pumped} L pumped  |  {Spilled} L spilled  |  surges braced {Braced} of {Surges}"), Args);
	}
	else
	{
		FuelValue = FText::Format(LOCTEXT("FuelLineNone", "Arrived {0}%  |  no refuel figures for this run"),
			FText::AsNumber(FMath::RoundToInt(Summary.ArrivalFuelPercent)));
	}
	UTextBlock* FuelText = MakeText(FuelValue, TEXT("Regular"), 15, ResultsInk());
	FuelText->SetAutoWrapText(true);
	AddRow({
		{ MakeText(LOCTEXT("FuelLabel", "FUEL"), TEXT("Bold"), 15, ResultsInk()), 0.16f },
		{ FuelText, 0.84f }
	}, FMargin(0.0f, 1.0f));

	// Hull (F3): the hull dial at the docking clamps; TOWED when the Gopher Recovery Tug brought the ship in
	const FText HullValue = Summary.bTowed
		? LOCTEXT("HullTowed", "Hull 0%  |  TOWED in by the Gopher Recovery Tug (one tow line replaces the repair bill)")
		: FText::Format(LOCTEXT("HullLine", "Hull {0}% at docking  |  ship repairs {1}"), FText::AsNumber(Summary.HullPercentAtDocking),
			UPayoutComponent::FormatMoney(Summary.ShipRepairTotal));
	UTextBlock* HullText = MakeText(HullValue, Summary.bTowed ? TEXT("Bold") : TEXT("Regular"), 15, Summary.bTowed ? ResultsRed() : ResultsInk());
	HullText->SetAutoWrapText(true);
	AddRow({
		{ MakeText(LOCTEXT("HullLabel", "HULL"), TEXT("Bold"), 15, ResultsInk()), 0.16f },
		{ HullText, 0.84f }
	}, FMargin(0.0f, 1.0f));

	// Fees, grouped
	AddSectionHeading(LOCTEXT("FeesHeading", "FEES"));
	if (Summary.Fees.Num() == 0)
	{
		AddRow({ { MakeText(LOCTEXT("NoFees", "No fees. Gibby is suspicious."), TEXT("Italic"), 15, ResultsSlate()), 1.0f } }, FMargin(0.0f, 1.0f));
	}
	for (const FRunCategoryTotal& Total : Summary.CategoryTotals)
	{
		AddMoneyRow(UMissionDirectorComponent::GetFeeCategoryDisplayName(Total.Category), Total.Total, TEXT("Bold"), 16, ResultsInk(), 0.0f);
		for (const FRunMoneyLine& Fee : Summary.Fees)
		{
			if (Fee.Category == Total.Category)
			{
				AddMoneyRow(Fee.Reason, Fee.Amount, TEXT("Regular"), 14, ResultsSlate(), 28.0f);
			}
		}
	}
	AddRule();
	AddMoneyRow(LOCTEXT("TotalFees", "Total fees"), Summary.FeeTotal, TEXT("Bold"), 16, ResultsInk(), 520.0f);

	// ---- Footer ----
	const bool bLoss = Summary.NetProfit < 0;
	if (NetLabelText)
	{
		NetLabelText->SetText(bLoss ? LOCTEXT("NetLoss", "NET LOSS") : LOCTEXT("NetProfit", "NET PROFIT"));
		NetLabelText->SetColorAndOpacity(FSlateColor(bLoss ? ResultsRed() : ResultsInk()));
	}
	if (NetAmountText)
	{
		NetAmountText->SetText(UPayoutComponent::FormatMoney(Summary.NetProfit));
		NetAmountText->SetColorAndOpacity(FSlateColor(bLoss ? ResultsRed() : ResultsTeal()));
	}
	if (BestText)
	{
		// Two short lines (one long line ran under the stamp at PIE window sizes)
		BestText->SetText(FText::Format(LOCTEXT("BestLine", "Pay {0} + bonuses {1} - fees {2}\nBest possible for this contract {3}  |  this run {4}%"),
			UPayoutComponent::FormatMoney(Summary.GrossPay), UPayoutComponent::FormatMoney(Summary.BonusTotal), UPayoutComponent::FormatMoney(Summary.FeeTotal),
			UPayoutComponent::FormatMoney(Summary.BestPossibleNet), FText::AsNumber(FMath::RoundToInt(Summary.RatingRatio * 100.0f))));
	}
	if (GibbyText)
	{
		GibbyText->SetText(Summary.GibbyLine.IsEmpty() ? FText::GetEmpty()
			: FText::Format(LOCTEXT("GibbySays", "Gibby says: \"{0}\""), Summary.GibbyLine));
	}

	if (TowedStamp)
	{
		TowedStamp->SetVisibility(Summary.bTowed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// The stamp slams down again only when it changes (a rebuild with the same rating keeps it in place)
	if (Summary.Rating != ShownRating)
	{
		ShownRating = Summary.Rating;
		StampElapsed = 0.0f;
		bStampLanded = false;
		const FLinearColor StampColor = UPayoutComponent::GetRatingColor(Summary.Rating);
		if (StampOuter)
		{
			StampOuter->SetBrushColor(StampColor);
			StampOuter->SetRenderOpacity(0.0f);
		}
		if (StampText)
		{
			StampText->SetText(UPayoutComponent::GetRatingText(Summary.Rating));
			StampText->SetColorAndOpacity(FSlateColor(StampColor));
		}
	}

	// ---- Bottom bar ----
	if (ContinueButton)
	{
		ContinueButton->SetVisibility(bShownAsHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (WaitingText)
	{
		if (bShownAsHost)
		{
			WaitingText->SetText(LOCTEXT("HostNote", "Press CONTINUE when the crew has finished arguing. A new run starts at the boarding gate."));
		}
		else
		{
			const FText Host = Summary.HostName.IsEmpty() ? LOCTEXT("TheHost", "the host") : FText::FromString(Summary.HostName);
			WaitingText->SetText(FText::Format(LOCTEXT("WaitingNote", "Waiting for {0} to start the next run."), Host));
		}
	}
}

void URunResultsWidget::UpdateStamp(float DeltaTime)
{
	if (!StampOuter)
	{
		return;
	}
	if (ShownRating == ECrewRating::None)
	{
		StampOuter->SetRenderOpacity(0.0f);
		return;
	}

	const float Before = StampElapsed - StampDelaySeconds - StampSlamSeconds;
	if (bStampLanded && Before > TTMResultsStyle::ResultsThunkSeconds)
	{
		// Settled: nothing to animate
		return;
	}

	StampElapsed += DeltaTime;
	const float T = StampElapsed - StampDelaySeconds;
	if (T < 0.0f)
	{
		StampOuter->SetRenderOpacity(0.0f);
		return;
	}

	float Scale = 1.0f;
	if (T < StampSlamSeconds)
	{
		// Accelerate into the paper
		const float Alpha = FMath::Clamp(T / StampSlamSeconds, 0.0f, 1.0f);
		Scale = FMath::Lerp(StampStartScale, 1.0f, Alpha * Alpha);
	}
	else
	{
		if (!bStampLanded)
		{
			bStampLanded = true;
			if (StampSound)
			{
				UGameplayStatics::PlaySound2D(this, StampSound);
			}
		}
		// The thunk: a small squash and back
		const float After = T - StampSlamSeconds;
		Scale = After < TTMResultsStyle::ResultsThunkSeconds
			? 1.0f - 0.07f * FMath::Sin(After / TTMResultsStyle::ResultsThunkSeconds * PI)
			: 1.0f;
	}

	StampOuter->SetRenderOpacity(1.0f);
	StampOuter->SetRenderScale(FVector2D(Scale, Scale));
}

void URunResultsWidget::HandleContinueClicked()
{
	if (ContinueCooldown > 0.0f)
	{
		return;
	}

	if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayer()))
	{
		PC->RequestNextRun();
	}

	ContinueCooldown = TTMResultsStyle::ResultsContinueCooldownSeconds;
	if (ContinueButton)
	{
		ContinueButton->SetIsEnabled(false);
	}
	if (ContinueLabel)
	{
		ContinueLabel->SetText(LOCTEXT("Starting", "STARTING..."));
	}
}

#undef LOCTEXT_NAMESPACE
