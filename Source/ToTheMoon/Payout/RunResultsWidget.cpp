// Copyright Epic Games, Inc. All Rights Reserved.

#include "Payout/RunResultsWidget.h"
#include "Payout/PayoutComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/Catalogue.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/WidgetSwitcher.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Texture2D.h"
#include "Vitals/VitalsFx.h"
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
	FLinearColor ResultsTile()		{ return ResultsHex(TEXT("EADDC0")); }	// a shade under the cream, for tally tiles

	constexpr float ResultsPaperWidth = 1080.0f;
	constexpr float ResultsPaperHeight = 640.0f;	// fits the summary page; the full statement scrolls
	constexpr float ResultsMeterWidth = 460.0f;
	constexpr float ResultsThunkSeconds = 0.12f;
	constexpr float ResultsContinueCooldownSeconds = 2.0f;
	/** R1: the card grows by this much while the company ledger strip has its own row above the footer. */
	constexpr float ResultsLedgerStripHeight = 78.0f;
	/** Pillbox P3: each NEW IN THE CATALOGUE line adds this to the strip (and the card). */
	constexpr float ResultsLedgerUnlockLineHeight = 22.0f;

	/** Pillbox P3: the ledger's NEW IN THE CATALOGUE lines (TTMCatalogue::GetUnlockLine), in order. */
	TArray<FString> ResultsUnlockLines(const FCompanyRunLedger& Ledger)
	{
		TArray<FString> Lines;
		for (const FName& Id : Ledger.NewInCatalogue)
		{
			if (const FCatalogueRow* Row = TTMCatalogue::FindRow(Id))
			{
				Lines.Add(TTMCatalogue::GetUnlockLine(*Row));
			}
		}
		return Lines;
	}
	/** Stage 17 V3: the front card's CREW row: death lines shown before "+N more", and the height each line adds. */
	constexpr int32 ResultsCrewFrontLines = 2;
	constexpr float ResultsCrewLineHeight = 22.0f;

	/** "+2,500" / "-4,000". */
	FText ResultsSignedMoney(int32 Amount)
	{
		return Amount >= 0 ? FText::Format(NSLOCTEXT("RunResults", "LedgerPlus", "+{0}"), UPayoutComponent::FormatMoney(Amount))
			: UPayoutComponent::FormatMoney(Amount);
	}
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
	SetDetailsShown(false);	// every showing opens on the summary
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
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	const int32 CompanySerial = Company ? Company->GetNetState().ChangeSerial : -1;
	if (Serial != ShownBuildSerial || Phase != ShownPhase || bHost != bShownAsHost || CompanySerial != ShownCompanySerial)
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

UWidget* URunResultsWidget::MakeGlyph(const TCHAR* IconName, const TCHAR* Fallback, const FLinearColor& Color, float SizePx)
{
	// V5: a white HUD glyph (/Game/UI/HUD) tinted, else a character in the default font (its fallback has the shapes)
	if (UTexture2D* Icon = TTMVitalsFx::LoadHudTexture(IconName))
	{
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrushFromTexture(Icon);
		Image->SetDesiredSizeOverride(FVector2D(SizePx, SizePx));
		Image->SetColorAndOpacity(Color);
		return Image;
	}
	return MakeText(FText::FromString(Fallback), TEXT("Bold"), FMath::RoundToInt(SizePx * 0.85f), Color);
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

UWidget* URunResultsWidget::MakePip(const FLinearColor& Color, bool bHollow)
{
	USizeBox* PipSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	// Big enough, with thick enough edges, to survive the card scaling down to a 650 px client window (a 2 px edge broke up there)
	PipSize->SetWidthOverride(20.0f);
	PipSize->SetHeightOverride(20.0f);
	UBorder* Edge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Edge->SetBrushColor(bHollow ? Color : TTMResultsStyle::ResultsInk());
	Edge->SetPadding(FMargin(bHollow ? 5.0f : 3.0f));
	PipSize->SetContent(Edge);
	UBorder* Face = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Face->SetBrushColor(bHollow ? TTMResultsStyle::ResultsCream() : Color);
	Edge->SetContent(Face);
	return PipSize;
}

void URunResultsWidget::AddTallyTile(const FText& Heading, const FText& Value, const FLinearColor& ValueColor, UWrapBox* Pips, const FText& Note)
{
	using namespace TTMResultsStyle;

	if (!TallyBox)
	{
		return;
	}

	// An ink-edged tile on a slightly darker cream, like a ticket stub
	UBorder* Edge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Edge->SetBrushColor(ResultsInk());
	Edge->SetPadding(FMargin(2.0f));
	UHorizontalBoxSlot* TileSlot = TallyBox->AddChildToHorizontalBox(Edge);
	TileSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TileSlot->SetVerticalAlignment(VAlign_Fill);
	TileSlot->SetPadding(FMargin(6.0f, 0.0f));

	UBorder* Face = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Face->SetBrushColor(ResultsTile());
	Face->SetPadding(FMargin(14.0f, 10.0f));
	Edge->SetContent(Face);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Face->SetContent(Box);
	Box->AddChildToVerticalBox(MakeText(Heading, TEXT("Bold"), 13, ResultsSlate()));
	UVerticalBoxSlot* ValueSlot = Box->AddChildToVerticalBox(MakeText(Value, TEXT("Black"), 34, ValueColor));
	ValueSlot->SetPadding(FMargin(0.0f, -2.0f, 0.0f, 2.0f));
	if (Pips)
	{
		UVerticalBoxSlot* PipSlot = Box->AddChildToVerticalBox(Pips);
		PipSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 6.0f));
	}
	UTextBlock* NoteText = MakeText(Note, TEXT("Regular"), 14, ResultsInk());
	NoteText->SetAutoWrapText(true);
	Box->AddChildToVerticalBox(NoteText);
}

void URunResultsWidget::BuildLayout()
{
	using namespace TTMResultsStyle;

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ResultsRoot"));
	WidgetTree->RootWidget = Root;

	// Dim the game behind the card
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.008f, 0.009f, 0.025f, 0.82f));
	UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim);
	DimSlot->SetHorizontalAlignment(HAlign_Fill);
	DimSlot->SetVerticalAlignment(VAlign_Fill);

	// A fixed-size card, scaled down to fit small windows (never up)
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

	// ---- Header band: one line of title, one line of run ----
	UBorder* Band = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderBand"));
	Band->SetBrushColor(ResultsOrange());
	Band->SetPadding(FMargin(28.0f, 12.0f));
	UVerticalBoxSlot* BandSlot = PaperBox->AddChildToVerticalBox(Band);
	BandSlot->SetHorizontalAlignment(HAlign_Fill);

	UVerticalBox* BandBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Band->SetContent(BandBox);

	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	BandBox->AddChildToVerticalBox(TitleRow);
	TitleText = MakeText(LOCTEXT("Title", "GOPHER SPACELINES  -  RUN REPORT"), TEXT("Black"), 24, ResultsCream());
	UHorizontalBoxSlot* TitleSlot = TitleRow->AddChildToHorizontalBox(TitleText);
	TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	CompleteTagText = MakeText(LOCTEXT("RunComplete", "RUN COMPLETE"), TEXT("Bold"), 16, ResultsInk());
	UHorizontalBoxSlot* TagSlot = TitleRow->AddChildToHorizontalBox(CompleteTagText);
	TagSlot->SetVerticalAlignment(VAlign_Center);

	HeaderText = MakeText(FText::GetEmpty(), TEXT("Bold"), 15, ResultsInk());
	HeaderText->SetAutoWrapText(true);
	UVerticalBoxSlot* HeaderSlot = BandBox->AddChildToVerticalBox(HeaderText);
	HeaderSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));

	// ---- Pages: summary (0), details (1) ----
	PageSwitcher = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Pages"));
	UVerticalBoxSlot* PagesSlot = PaperBox->AddChildToVerticalBox(PageSwitcher);
	PagesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PagesSlot->SetPadding(FMargin(28.0f, 10.0f, 28.0f, 6.0f));

	// ---- Summary page ----
	UVerticalBox* SummaryBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SummaryPage"));
	PageSwitcher->AddChild(SummaryBox);

	// Hero row: the net in big type, the meter under it; the stamps on the right
	UHorizontalBox* Hero = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Hero"));
	SummaryBox->AddChildToVerticalBox(Hero);

	UVerticalBox* NetBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBoxSlot* NetBoxSlot = Hero->AddChildToHorizontalBox(NetBox);
	NetBoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	NetBoxSlot->SetVerticalAlignment(VAlign_Center);

	NetLabelText = MakeText(LOCTEXT("NetProfit", "NET PROFIT"), TEXT("Black"), 20, ResultsSlate());
	NetBox->AddChildToVerticalBox(NetLabelText);
	NetAmountText = MakeText(FText::GetEmpty(), TEXT("Black"), 64, ResultsTeal());
	UVerticalBoxSlot* NetAmountSlot = NetBox->AddChildToVerticalBox(NetAmountText);
	NetAmountSlot->SetPadding(FMargin(0.0f, -6.0f, 0.0f, 2.0f));

	// The meter: ink frame, cream track, fill share = this run's net against the best possible
	USizeBox* MeterSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MeterSize"));
	MeterSize->SetWidthOverride(ResultsMeterWidth);
	MeterSize->SetHeightOverride(18.0f);
	UVerticalBoxSlot* MeterSlot = NetBox->AddChildToVerticalBox(MeterSize);
	MeterSlot->SetHorizontalAlignment(HAlign_Left);
	UBorder* MeterFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	MeterFrame->SetBrushColor(ResultsInk());
	MeterFrame->SetPadding(FMargin(2.0f));
	MeterSize->SetContent(MeterFrame);
	UBorder* MeterTrack = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	MeterTrack->SetBrushColor(ResultsCream());
	MeterTrack->SetPadding(FMargin(0.0f));
	MeterFrame->SetContent(MeterTrack);
	MeterBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Meter"));
	MeterTrack->SetContent(MeterBox);

	BestText = MakeText(FText::GetEmpty(), TEXT("Bold"), 14, ResultsSlate());
	UVerticalBoxSlot* BestSlot = NetBox->AddChildToVerticalBox(BestText);
	BestSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

	// The side stamps (TOWED or BERTH REFUSED, then TOTAL LOSS) stack in one column between the net and Gibby's stamp,
	// so any mix of them is never wider than the widest one and the net keeps its room (V3 editor round: side by side,
	// BERTH REFUSED + TOTAL LOSS + SEE ME squeezed the net box and the stamps drew over "-3,200")
	UVerticalBox* SideStamps = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SideStamps"));
	UHorizontalBoxSlot* SideStampsSlot = Hero->AddChildToHorizontalBox(SideStamps);
	SideStampsSlot->SetVerticalAlignment(VAlign_Center);
	SideStampsSlot->SetPadding(FMargin(16.0f, 0.0f, 0.0f, 0.0f));

	// TOWED (F3): a red stamp tilted the other way, shown only when the Gopher Recovery Tug brought the ship in
	TowedStamp = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TowedStamp"));
	TowedStamp->SetPadding(FMargin(4.0f));
	TowedStamp->SetBrushColor(ResultsRed());
	TowedStamp->SetRenderTransformAngle(6.0f);
	TowedStamp->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* TowedSlot = SideStamps->AddChildToVerticalBox(TowedStamp);
	TowedSlot->SetHorizontalAlignment(HAlign_Center);
	TowedSlot->SetPadding(FMargin(0.0f, 2.0f));
	UBorder* TowedInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TowedInner->SetBrushColor(ResultsCream());
	TowedInner->SetPadding(FMargin(12.0f, 4.0f));
	TowedStamp->SetContent(TowedInner);
	TowedStampText = MakeText(LOCTEXT("TowedStamp", "TOWED"), TEXT("Black"), 24, ResultsRed());
	TowedInner->SetContent(TowedStampText);

	// TOTAL LOSS (stage 17 V3.8), V5 (Docs/Art/Brief_Stage17V5_Vitals.md section 3): a rubber stamp turned -8 deg, a
	// Hazard Red double border, a small triangle before the words (T_Icon_Warn once imported). Shown only after the all-dead end; it slams down with Gibby's stamp (UpdateStamp, SFX_StampSlam)
	TotalLossStamp = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TotalLossStamp"));
	TotalLossStamp->SetPadding(FMargin(3.0f));
	TotalLossStamp->SetBrushColor(ResultsRed());
	TotalLossStamp->SetRenderTransformAngle(-8.0f);
	TotalLossStamp->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* TotalLossSlot = SideStamps->AddChildToVerticalBox(TotalLossStamp);
	TotalLossSlot->SetHorizontalAlignment(HAlign_Center);
	TotalLossSlot->SetPadding(FMargin(0.0f, 6.0f));
	UBorder* TotalLossGap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TotalLossGap->SetBrushColor(ResultsCream());
	TotalLossGap->SetPadding(FMargin(2.0f));
	TotalLossStamp->SetContent(TotalLossGap);
	UBorder* TotalLossRule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TotalLossRule->SetBrushColor(ResultsRed());
	TotalLossRule->SetPadding(FMargin(2.0f));
	TotalLossGap->SetContent(TotalLossRule);
	UBorder* TotalLossInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TotalLossInner->SetBrushColor(ResultsCream());
	TotalLossInner->SetPadding(FMargin(10.0f, 3.0f));
	TotalLossRule->SetContent(TotalLossInner);
	UOverlay* TotalLossFace = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	TotalLossInner->SetContent(TotalLossFace);
	UHorizontalBox* TotalLossWords = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TotalLossFace->AddChildToOverlay(TotalLossWords);
	// The triangle: T_Icon_Warn tinted Hazard Red, else U+25B2 (the default font's fallback has it)
	UHorizontalBoxSlot* TotalLossTriSlot = TotalLossWords->AddChildToHorizontalBox(MakeGlyph(TEXT("T_Icon_Warn"), TEXT("\u25B2"), ResultsRed(), 18.0f));
	TotalLossTriSlot->SetVerticalAlignment(VAlign_Center);
	TotalLossTriSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
	UHorizontalBoxSlot* TotalLossTextSlot = TotalLossWords->AddChildToHorizontalBox(MakeText(LOCTEXT("TotalLossStamp", "TOTAL LOSS"), TEXT("Black"), 24, ResultsRed()));
	TotalLossTextSlot->SetVerticalAlignment(VAlign_Center);
	// T_UI_StampGrunge (white = ink kept) needs a UI material that cuts the voids; until one exists the stamp is clean

	// Gibby's stamp: a coloured frame round a cream box, tilted, slammed down last
	StampOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Stamp"));
	StampOuter->SetPadding(FMargin(5.0f));
	StampOuter->SetRenderTransformAngle(StampAngleDegrees);
	StampOuter->SetRenderOpacity(0.0f);
	UHorizontalBoxSlot* StampSlot = Hero->AddChildToHorizontalBox(StampOuter);
	StampSlot->SetVerticalAlignment(VAlign_Center);
	// Room for the tilt: a rotated stamp draws outside its layout box (about 12 px each side at -9 degrees)
	StampSlot->SetPadding(FMargin(32.0f, 0.0f, 16.0f, 0.0f));

	UBorder* StampInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	StampInner->SetBrushColor(ResultsCream());
	StampInner->SetPadding(FMargin(22.0f, 8.0f));
	StampOuter->SetContent(StampInner);
	StampText = MakeText(FText::GetEmpty(), TEXT("Black"), 42, ResultsRed());
	StampInner->SetContent(StampText);

	// Gibby's one line
	GibbyText = MakeText(FText::GetEmpty(), TEXT("Italic"), 19, ResultsInk());
	GibbyText->SetAutoWrapText(true);
	UVerticalBoxSlot* GibbySlot = SummaryBox->AddChildToVerticalBox(GibbyText);
	GibbySlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));

	// Stage 17 V3: the CREW row (collapsed when the run has none)
	CrewSummaryText = MakeText(FText::GetEmpty(), TEXT("Regular"), 15, ResultsInk());
	CrewSummaryText->SetAutoWrapText(true);
	CrewSummaryText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* CrewSummarySlot = SummaryBox->AddChildToVerticalBox(CrewSummaryText);
	CrewSummarySlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));

	// Tally tiles (rebuilt on each refresh: which tiles show depends on the run)
	TallyBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Tallies"));
	UVerticalBoxSlot* TallySlot = SummaryBox->AddChildToVerticalBox(TallyBox);
	TallySlot->SetPadding(FMargin(-6.0f, 18.0f, -6.0f, 0.0f));

	// The money line: pay + bonus - fees, then the three biggest fee categories
	UHorizontalBox* MoneyRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MoneyLine"));
	UVerticalBoxSlot* MoneySlot = SummaryBox->AddChildToVerticalBox(MoneyRow);
	MoneySlot->SetPadding(FMargin(0.0f, 20.0f, 0.0f, 0.0f));
	MoneyPayText = MakeText(FText::GetEmpty(), TEXT("Black"), 22, ResultsInk());
	MoneyRow->AddChildToHorizontalBox(MoneyPayText)->SetPadding(FMargin(0.0f, 0.0f, 28.0f, 0.0f));
	MoneyBonusText = MakeText(FText::GetEmpty(), TEXT("Black"), 22, ResultsTeal());
	MoneyRow->AddChildToHorizontalBox(MoneyBonusText)->SetPadding(FMargin(0.0f, 0.0f, 28.0f, 0.0f));
	MoneyFeesText = MakeText(FText::GetEmpty(), TEXT("Black"), 22, ResultsRed());
	MoneyRow->AddChildToHorizontalBox(MoneyFeesText);

	BiggestFeesText = MakeText(FText::GetEmpty(), TEXT("Regular"), 15, ResultsSlate());
	BiggestFeesText->SetAutoWrapText(true);
	UVerticalBoxSlot* BiggestSlot = SummaryBox->AddChildToVerticalBox(BiggestFeesText);
	BiggestSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

	// R1: the company ledger strip (opening, this run, Easy Credit, written off; the closing balance; CREDIT HOLD). Its own
	// row on the card between the pages and the footer (the card grows by ResultsLedgerStripHeight while it shows), so it
	// never lies over the buttons; shown with the summary page only (the full statement has its own ledger section)
	LedgerStrip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LedgerStrip"));
	LedgerStrip->SetBrushColor(ResultsTile());
	LedgerStrip->SetPadding(FMargin(14.0f, 6.0f));
	LedgerStrip->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* LedgerSlot = PaperBox->AddChildToVerticalBox(LedgerStrip);
	LedgerSlot->SetPadding(FMargin(28.0f, 0.0f, 28.0f, 10.0f));
	LedgerSlot->SetHorizontalAlignment(HAlign_Fill);
	UHorizontalBox* LedgerRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("LedgerRow"));
	LedgerStrip->SetContent(LedgerRow);
	// Two fixed lines, never wrapped: the company, then the sum
	LedgerText = MakeText(FText::GetEmpty(), TEXT("Bold"), 15, ResultsInk());
	UHorizontalBoxSlot* LedgerTextSlot = LedgerRow->AddChildToHorizontalBox(LedgerText);
	LedgerTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LedgerTextSlot->SetVerticalAlignment(VAlign_Center);
	// BANK <closing>, with a red NOT SAVED tag under it when the company save failed
	UVerticalBox* ClosingBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LedgerClosingBox"));
	UHorizontalBoxSlot* ClosingSlot = LedgerRow->AddChildToHorizontalBox(ClosingBox);
	ClosingSlot->SetVerticalAlignment(VAlign_Center);
	ClosingSlot->SetPadding(FMargin(16.0f, 0.0f, 0.0f, 0.0f));
	LedgerClosingText = MakeText(FText::GetEmpty(), TEXT("Black"), 22, ResultsInk());
	ClosingBox->AddChildToVerticalBox(LedgerClosingText)->SetHorizontalAlignment(HAlign_Right);
	UTextBlock* NotSavedTag = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LedgerNotSaved"));
	NotSavedTag->SetText(LOCTEXT("LedgerNotSaved", "NOT SAVED"));
	NotSavedTag->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 14));
	NotSavedTag->SetColorAndOpacity(FSlateColor(ResultsRed()));
	NotSavedTag->SetVisibility(ESlateVisibility::Collapsed);
	ClosingBox->AddChildToVerticalBox(NotSavedTag)->SetHorizontalAlignment(HAlign_Right);
	CreditHoldStamp = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CreditHoldStamp"));
	CreditHoldStamp->SetBrushColor(ResultsRed());
	CreditHoldStamp->SetPadding(FMargin(3.0f));
	CreditHoldStamp->SetRenderTransformAngle(-6.0f);
	CreditHoldStamp->SetVisibility(ESlateVisibility::Collapsed);
	// Between the sum and the closing balance, inside the strip's own row
	UHorizontalBoxSlot* HoldSlot = LedgerRow->InsertChildAt(1, CreditHoldStamp) ? Cast<UHorizontalBoxSlot>(CreditHoldStamp->Slot) : nullptr;
	if (HoldSlot)
	{
		HoldSlot->SetVerticalAlignment(VAlign_Center);
		HoldSlot->SetPadding(FMargin(12.0f, 0.0f, 4.0f, 0.0f));
	}
	UBorder* HoldInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	HoldInner->SetBrushColor(ResultsCream());
	HoldInner->SetPadding(FMargin(10.0f, 2.0f));
	CreditHoldStamp->SetContent(HoldInner);
	HoldInner->SetContent(MakeText(LOCTEXT("CreditHoldStamp", "CREDIT HOLD"), TEXT("Black"), 18, ResultsRed()));

	// ---- Details page: the full statement, scrolls when the bill is long ----
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("BodyScroll"));
	PageSwitcher->AddChild(Scroll);
	BodyBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Body"));
	Scroll->AddChild(BodyBox);

	// ---- Bottom bar: DETAILS (everyone), the note, CONTINUE (host) ----
	UBorder* BottomRule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	BottomRule->SetBrushColor(ResultsInk());
	BottomRule->SetPadding(FMargin(0.0f, 1.5f));
	UVerticalBoxSlot* BottomRuleSlot = PaperBox->AddChildToVerticalBox(BottomRule);
	BottomRuleSlot->SetPadding(FMargin(28.0f, 0.0f));

	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BottomBar"));
	UVerticalBoxSlot* BottomSlot = PaperBox->AddChildToVerticalBox(Bottom);
	BottomSlot->SetPadding(FMargin(28.0f, 10.0f, 28.0f, 18.0f));

	DetailsButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("DetailsButton"));
	DetailsButton->SetBackgroundColor(ResultsSlate());
	DetailsButton->OnClicked.AddDynamic(this, &URunResultsWidget::HandleDetailsClicked);
	UHorizontalBoxSlot* DetailsSlot = Bottom->AddChildToHorizontalBox(DetailsButton);
	DetailsSlot->SetVerticalAlignment(VAlign_Center);
	DetailsSlot->SetPadding(FMargin(0.0f, 0.0f, 20.0f, 0.0f));
	DetailsLabel = MakeText(LOCTEXT("ShowDetails", "FULL STATEMENT"), TEXT("Black"), 16, ResultsCream());
	if (UButtonSlot* DetailsLabelSlot = Cast<UButtonSlot>(DetailsButton->SetContent(DetailsLabel)))
	{
		DetailsLabelSlot->SetPadding(FMargin(18.0f, 6.0f));
	}

	WaitingText = MakeText(FText::GetEmpty(), TEXT("Regular"), 15, ResultsSlate());
	WaitingText->SetAutoWrapText(true);
	UHorizontalBoxSlot* WaitingSlot = Bottom->AddChildToHorizontalBox(WaitingText);
	WaitingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	WaitingSlot->SetVerticalAlignment(VAlign_Center);

	ContinueButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ContinueButton"));
	ContinueButton->SetBackgroundColor(ResultsOrange());
	ContinueButton->OnClicked.AddDynamic(this, &URunResultsWidget::HandleContinueClicked);
	UHorizontalBoxSlot* ContinueSlot = Bottom->AddChildToHorizontalBox(ContinueButton);
	ContinueSlot->SetVerticalAlignment(VAlign_Center);
	ContinueSlot->SetPadding(FMargin(20.0f, 0.0f, 0.0f, 0.0f));
	ContinueLabel = MakeText(LOCTEXT("Continue", "CONTINUE"), TEXT("Black"), 22, ResultsInk());
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(ContinueButton->SetContent(ContinueLabel)))
	{
		LabelSlot->SetPadding(FMargin(28.0f, 6.0f));
	}

	SetDetailsShown(false);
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
	const UCompanyComponent* ShownCompany = UCompanyComponent::Get(this);
	ShownCompanySerial = ShownCompany ? ShownCompany->GetNetState().ChangeSerial : -1;

	// A Blueprint restyle with its own tree: nothing of ours to fill
	if (!Payout || !BodyBox)
	{
		return;
	}

	const FRunSummary& Summary = Payout->GetRunSummary();

	// ---- Header: one line ----
	if (CompleteTagText)
	{
		CompleteTagText->SetVisibility(ShownPhase == EMissionPhase::Complete ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (HeaderText)
	{
		const FText HeaderLine = FText::Format(LOCTEXT("HeaderLine", "{0}  |  {1} run to {2}  |  Run time {3}"),
			Summary.ContractName, UMissionDirectorComponent::GetRunTypeDisplayName(Summary.RunType), Summary.DestinationName,
			FText::FromString(UPayoutComponent::FormatRunTime(Summary.RunTimeSeconds)));
		if (Summary.RunType == EMissionRunType::Mixed)
		{
			// Stage 14b (Docs/MixedRuns_Plan.md, Payout): "MIXED · GIBBY'S COMBO SAVER x0.85" leads the line
			HeaderText->SetText(FText::Format(LOCTEXT("HeaderLineMixed", "MIXED {0} GIBBY'S COMBO SAVER x{1}  |  {2}"),
				FText::FromString(FString(TEXT("\u00B7"))), FText::FromString(FString::Printf(TEXT("%.2f"), Summary.ContractPayMultiplier)), HeaderLine));
		}
		else
		{
			HeaderText->SetText(HeaderLine);
		}
	}

	RefreshSummaryPage(Summary);
	RefreshDetailsPage(Summary);
	RefreshLedgerStrip();

	if (TowedStamp)
	{
		TowedStamp->SetVisibility(Summary.bTowed || Summary.bBerthRefused ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (TowedStampText)
		{
			TowedStampText->SetText(Summary.bTowed ? LOCTEXT("TowedStamp", "TOWED") : LOCTEXT("BerthRefusedStamp", "BERTH REFUSED"));
		}
	}
	if (TotalLossStamp)
	{
		TotalLossStamp->SetVisibility(Summary.bCrewLost ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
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
			WaitingText->SetText(LOCTEXT("HostNote", "CONTINUE when the crew has finished arguing."));
		}
		else
		{
			const FText Host = Summary.HostName.IsEmpty() ? LOCTEXT("TheHost", "the host") : FText::FromString(Summary.HostName);
			WaitingText->SetText(FText::Format(LOCTEXT("WaitingNote", "Waiting for {0} to start the next run."), Host));
		}
	}
}

void URunResultsWidget::RefreshSummaryPage(const FRunSummary& Summary)
{
	using namespace TTMResultsStyle;

	// ---- Hero: the net ----
	const bool bLoss = Summary.NetProfit < 0;
	if (NetLabelText)
	{
		NetLabelText->SetText(bLoss ? LOCTEXT("NetLoss", "NET LOSS") : LOCTEXT("NetProfit", "NET PROFIT"));
		NetLabelText->SetColorAndOpacity(FSlateColor(bLoss ? ResultsRed() : ResultsSlate()));
	}
	if (NetAmountText)
	{
		NetAmountText->SetText(UPayoutComponent::FormatMoney(Summary.NetProfit));
		NetAmountText->SetColorAndOpacity(FSlateColor(bLoss ? ResultsRed() : ResultsTeal()));
	}

	// The meter: the share of the best possible net, in the stamp's colour
	const float Share = FMath::Clamp(Summary.RatingRatio, 0.0f, 1.0f);
	if (MeterBox)
	{
		MeterBox->ClearChildren();
		if (Share > 0.0f)
		{
			UBorder* Fill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Fill->SetBrushColor(UPayoutComponent::GetRatingColor(Summary.Rating));
			UHorizontalBoxSlot* FillSlot = MeterBox->AddChildToHorizontalBox(Fill);
			FSlateChildSize FillSize(ESlateSizeRule::Fill);
			FillSize.Value = Share;
			FillSlot->SetSize(FillSize);
			FillSlot->SetVerticalAlignment(VAlign_Fill);
		}
		if (Share < 1.0f)
		{
			USpacer* Rest = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
			UHorizontalBoxSlot* RestSlot = MeterBox->AddChildToHorizontalBox(Rest);
			FSlateChildSize RestSize(ESlateSizeRule::Fill);
			RestSize.Value = 1.0f - Share;
			RestSlot->SetSize(RestSize);
		}
	}
	if (BestText)
	{
		BestText->SetText(FText::Format(LOCTEXT("BestShort", "{0}% of the best possible ({1})"),
			FText::AsNumber(FMath::RoundToInt(Summary.RatingRatio * 100.0f)), UPayoutComponent::FormatMoney(Summary.BestPossibleNet)));
	}
	if (GibbyText)
	{
		GibbyText->SetText(Summary.GibbyLine.IsEmpty() ? FText::GetEmpty()
			: FText::Format(LOCTEXT("GibbySays", "\"{0}\"  - Gibby"), Summary.GibbyLine));
		GibbyText->SetVisibility(Summary.GibbyLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	// ---- The CREW row: the line, then up to two death lines and "+N more" (all of them on the full statement) ----
	if (CrewSummaryText)
	{
		// Only when someone died (or TOTAL LOSS): a clean run keeps the card as it was
		const bool bShowCrew = Summary.bCrewLost || Summary.CrewDeathLines.Num() > 0;
		FString CrewText = bShowCrew ? UPayoutComponent::BuildCrewSummaryText(Summary, ResultsCrewFrontLines) : FString();
		// V5: a halo ring before each death line, a check (recovered) or a triangle (not recovered) after it; one text
		// colour here (the full statement's rows colour them)
		if (!CrewText.IsEmpty())
		{
			TArray<FString> CrewLines;
			CrewText.ParseIntoArray(CrewLines, TEXT("\n"), false);
			for (int32 Index = 1; Index < CrewLines.Num(); ++Index)
			{
				if (CrewLines[Index].StartsWith(TEXT("+")))
				{
					continue;
				}
				const TCHAR* After = CrewLines[Index].EndsWith(TEXT("Body not recovered.")) ? TEXT(" \u25B2")
					: CrewLines[Index].EndsWith(TEXT("Body recovered.")) ? TEXT(" \u2713") : TEXT("");
				CrewLines[Index] = TEXT("\u25CB ") + CrewLines[Index] + After;
			}
			CrewText = FString::Join(CrewLines, TEXT("\n"));
		}
		CrewSummaryText->SetText(FText::FromString(CrewText));
		CrewSummaryText->SetColorAndOpacity(FSlateColor(Summary.bCrewLost ? ResultsRed() : ResultsInk()));
		CrewSummaryText->SetFont(FCoreStyle::GetDefaultFontStyle(Summary.bCrewLost ? TEXT("Bold") : TEXT("Regular"), 15));
		CrewSummaryText->SetVisibility(CrewText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		// The card grows by a line height per CREW line, so the money line never drops off the bottom
		int32 Newlines = 0;
		for (const TCHAR Char : CrewText)
		{
			Newlines += Char == TEXT('\n') ? 1 : 0;
		}
		ShownCrewFrontLines = CrewText.IsEmpty() ? 0 : Newlines + 1;
	}

	// ---- Tally tiles: only the ones this run has ----
	if (TallyBox)
	{
		TallyBox->ClearChildren();

		// Cargo: delivered of total, one pip per crate (teal clean, orange damaged or late, red lost or smashed)
		if (Summary.Crates.Num() > 0)
		{
			UWrapBox* Pips = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
			Pips->SetInnerSlotPadding(FVector2D(4.0f, 4.0f));
			int32 Delivered = 0, Damaged = 0, Late = 0, Lost = 0;
			for (const FRunCrateLine& Line : Summary.Crates)
			{
				const bool bArrived = Line.Outcome == EDeliveryOutcome::Delivered && Line.Condition != ECargoCondition::Smashed;
				FLinearColor PipColor = ResultsRed();
				if (bArrived)
				{
					++Delivered;
					const bool bDamaged = Line.Condition == ECargoCondition::Damaged;
					Damaged += bDamaged ? 1 : 0;
					Late += Line.bLate ? 1 : 0;
					PipColor = (bDamaged || Line.bLate) ? ResultsOrange() : ResultsTeal();
				}
				else
				{
					++Lost;
				}
				Pips->AddChildToWrapBox(MakePip(PipColor));
			}
			TArray<FText> Parts;
			if (Damaged > 0) { Parts.Add(FText::Format(LOCTEXT("CargoDamaged", "{0} damaged"), FText::AsNumber(Damaged))); }
			if (Late > 0) { Parts.Add(FText::Format(LOCTEXT("CargoLate", "{0} late"), FText::AsNumber(Late))); }
			if (Lost > 0) { Parts.Add(FText::Format(LOCTEXT("CargoLost", "{0} lost"), FText::AsNumber(Lost))); }
			const FText Note = Parts.Num() > 0 ? FText::Join(FText::FromString(TEXT(", ")), Parts) : LOCTEXT("CargoClean", "All intact, on time");
			const FLinearColor ValueColor = Delivered == 0 ? ResultsRed() : (Parts.Num() == 0 ? ResultsTeal() : ResultsInk());
			AddTallyTile(LOCTEXT("TileCargo", "CARGO"),
				FText::Format(LOCTEXT("OfTotal", "{0}/{1}"), FText::AsNumber(Delivered), FText::AsNumber(Summary.Crates.Num())),
				ValueColor, Pips, Note);
		}

		// Passengers: flown of booked, one pip per passenger in their mood colour (hollow = didn't fly)
		if (Summary.Passengers.Num() > 0)
		{
			UWrapBox* Pips = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
			Pips->SetInnerSlotPadding(FVector2D(4.0f, 4.0f));
			int32 Flew = 0, Tumbles = 0, Grumpy = 0;
			for (const FRunPassengerLine& Line : Summary.Passengers)
			{
				Flew += Line.bFlew ? 1 : 0;
				Tumbles += Line.Tumbles;
				Grumpy += (Line.bFlew && (Line.MoodBand == EPassengerMoodBand::Upset || Line.MoodBand == EPassengerMoodBand::Furious)) ? 1 : 0;
				// Fine's mood colour is the card's own cream, so a Fine pip would read as empty: it fills with slate here.
				// Hollow (red outline) is kept for "didn't fly" only.
				const FLinearColor MoodColor = Line.MoodBand == EPassengerMoodBand::Fine ? ResultsSlate() : UPassengerManifestComponent::GetMoodBandColor(Line.MoodBand);
				Pips->AddChildToWrapBox(Line.bFlew ? MakePip(MoodColor) : MakePip(ResultsRed(), true));
			}
			TArray<FText> Parts;
			const int32 Missed = Summary.Passengers.Num() - Flew;
			if (Missed > 0) { Parts.Add(FText::Format(LOCTEXT("PaxMissed", "{0} missed"), FText::AsNumber(Missed))); }
			if (Grumpy > 0) { Parts.Add(FText::Format(LOCTEXT("PaxGrumpy", "{0} upset"), FText::AsNumber(Grumpy))); }
			if (Tumbles > 0) { Parts.Add(FText::Format(LOCTEXT("PaxTumblesShort", "{0} tumbles"), FText::AsNumber(Tumbles))); }
			if (Summary.LuggageLost > 0) { Parts.Add(FText::Format(LOCTEXT("PaxBags", "{0} bags lost"), FText::AsNumber(Summary.LuggageLost))); }
			const FText Note = Parts.Num() > 0 ? FText::Join(FText::FromString(TEXT(", ")), Parts) : LOCTEXT("PaxClean", "All aboard, all calm");
			const FLinearColor ValueColor = Flew == 0 ? ResultsRed() : (Parts.Num() == 0 ? ResultsTeal() : ResultsInk());
			AddTallyTile(LOCTEXT("TilePassengers", "PASSENGERS"),
				FText::Format(LOCTEXT("OfTotal", "{0}/{1}"), FText::AsNumber(Flew), FText::AsNumber(Summary.Passengers.Num())),
				ValueColor, Pips, Note);
		}

		// Hull at docking (or TOWED)
		{
			const int32 Hull = Summary.bTowed ? 0 : Summary.HullPercentAtDocking;
			const FLinearColor HullColor = Summary.bTowed || Hull < 40 ? ResultsRed() : (Hull < 75 ? ResultsOrange() : ResultsTeal());
			const FText Value = Summary.bTowed ? LOCTEXT("HullValueTowed", "TOWED")
				: FText::Format(LOCTEXT("Percent", "{0}%"), FText::AsNumber(Hull));
			const FText Note = Summary.bTowed ? LOCTEXT("HullNoteTowed", "Tug fee on the bill")
				: (Summary.ShipRepairTotal > 0 ? FText::Format(LOCTEXT("HullNoteRepairs", "Repairs {0}"), UPayoutComponent::FormatMoney(Summary.ShipRepairTotal))
					: LOCTEXT("HullNoteClean", "Not a scratch"));
			AddTallyTile(LOCTEXT("TileHull", "HULL"), Value, HullColor, nullptr, Note);
		}

		// Fuel: litres spilled at the depot (or the arrival level when there are no refuel figures)
		if (Summary.bRefuelClosed)
		{
			const int32 Spilled = FMath::RoundToInt(Summary.LitresSpilled);
			const FText Note = Summary.Surges > 0
				? FText::Format(LOCTEXT("FuelNoteSurges", "Surges braced {0}/{1}"), FText::AsNumber(Summary.SurgesBraced), FText::AsNumber(Summary.Surges))
				: FText::Format(LOCTEXT("FuelNotePumped", "{0} L pumped"), FText::AsNumber(FMath::RoundToInt(Summary.LitresPumped)));
			AddTallyTile(LOCTEXT("TileFuelSpilled", "FUEL SPILLED"),
				FText::Format(LOCTEXT("Litres", "{0} L"), FText::AsNumber(Spilled)), Spilled > 0 ? ResultsRed() : ResultsTeal(), nullptr, Note);
		}
		else
		{
			AddTallyTile(LOCTEXT("TileFuel", "FUEL"),
				FText::Format(LOCTEXT("Percent", "{0}%"), FText::AsNumber(FMath::RoundToInt(Summary.ArrivalFuelPercent))),
				ResultsInk(), nullptr, LOCTEXT("FuelNoteArrived", "Left on arrival"));
		}

		// Pre-flight: checks skipped (only when there is a checklist record)
		if (!Summary.ChecklistLine.IsEmpty() || Summary.ChecksSkipped > 0)
		{
			TArray<FText> Parts;
			if (Summary.ChecksFaked > 0) { Parts.Add(FText::Format(LOCTEXT("ChecksFaked", "{0} faked"), FText::AsNumber(Summary.ChecksFaked))); }
			if (Summary.ConsequencesFired > 0) { Parts.Add(FText::Format(LOCTEXT("ChecksBackfired", "{0} backfired"), FText::AsNumber(Summary.ConsequencesFired))); }
			const FText Note = Parts.Num() > 0 ? FText::Join(FText::FromString(TEXT(", ")), Parts)
				: (Summary.ChecksSkipped > 0 ? LOCTEXT("ChecksLucky", "Got away with it") : LOCTEXT("ChecksClean", "By the book"));
			AddTallyTile(LOCTEXT("TileChecks", "CHECKS SKIPPED"), FText::AsNumber(Summary.ChecksSkipped),
				Summary.ChecksSkipped > 0 ? ResultsRed() : ResultsTeal(), nullptr, Note);
		}
	}

	// ---- The money line ----
	if (MoneyPayText)
	{
		MoneyPayText->SetText(FText::Format(LOCTEXT("PayShort", "PAY {0}"), UPayoutComponent::FormatMoney(Summary.GrossPay)));
	}
	if (MoneyBonusText)
	{
		MoneyBonusText->SetText(FText::Format(LOCTEXT("BonusShort", "+ BONUS {0}"), UPayoutComponent::FormatMoney(Summary.BonusTotal)));
		MoneyBonusText->SetVisibility(Summary.BonusTotal != 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (MoneyFeesText)
	{
		MoneyFeesText->SetText(Summary.FeeTotal != 0
			? FText::Format(LOCTEXT("FeesShort", "- FEES {0}"), UPayoutComponent::FormatMoney(Summary.FeeTotal))
			: LOCTEXT("NoFeesShort", "NO FEES"));
		MoneyFeesText->SetColorAndOpacity(FSlateColor(Summary.FeeTotal != 0 ? ResultsRed() : ResultsTeal()));
	}
	if (BiggestFeesText)
	{
		// The three biggest fee categories, largest first; the rest is one tap away on the full statement
		TArray<FRunCategoryTotal> Sorted = Summary.CategoryTotals;
		Sorted.Sort([](const FRunCategoryTotal& A, const FRunCategoryTotal& B) { return A.Total > B.Total; });
		TArray<FText> Parts;
		for (int32 Index = 0; Index < Sorted.Num() && Parts.Num() < 3; ++Index)
		{
			if (Sorted[Index].Total != 0)
			{
				Parts.Add(FText::Format(LOCTEXT("FeeHit", "{0} {1}"), UMissionDirectorComponent::GetFeeCategoryDisplayName(Sorted[Index].Category),
					UPayoutComponent::FormatMoney(Sorted[Index].Total)));
			}
		}
		const int32 More = FMath::Max(0, Sorted.Num() - Parts.Num());
		FText Line = Parts.Num() > 0
			? FText::Format(LOCTEXT("BiggestFees", "Biggest bites: {0}"), FText::Join(FText::FromString(TEXT("  |  ")), Parts))
			: LOCTEXT("NoFees", "No fees. Gibby is suspicious.");
		if (More > 0)
		{
			Line = FText::Format(LOCTEXT("BiggestFeesMore", "{0}  (+{1} more)"), Line, FText::AsNumber(More));
		}
		BiggestFeesText->SetText(Line);
	}
}

void URunResultsWidget::RefreshDetailsPage(const FRunSummary& Summary)
{
	using namespace TTMResultsStyle;

	BodyBox->ClearChildren();

	// Crew (the summary header leaves it out)
	const FText Crew = Summary.CrewNames.Num() > 0 ? FText::FromString(FString::Join(Summary.CrewNames, TEXT(", "))) : LOCTEXT("NoCrew", "-");
	AddRow({ { MakeText(FText::Format(LOCTEXT("CrewLine", "Crew: {0}"), Crew), TEXT("Bold"), 15, ResultsSlate()), 1.0f } }, FMargin(0.0f, 0.0f, 0.0f, 2.0f));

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
		// Stage 14d: the label column is wider and both text columns wrap in their own share, so a long pay line
		// ("O-01 Oversize luggage: grandfather clock") goes to two lines instead of running into the outcome
		UTextBlock* LabelText = MakeText(FText::FromString(Line.Label), TEXT("Bold"), 15, ResultsInk());
		LabelText->SetAutoWrapText(true);
		UTextBlock* OutcomeText = MakeText(UPayoutComponent::GetCrateOutcomeText(Line.Outcome), TEXT("Regular"), 15, RowColor);
		OutcomeText->SetAutoWrapText(true);
		AddRow({
			{ LabelText, 0.28f },
			{ OutcomeText, 0.24f },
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
			// Stage 14d: an oversize owner's note names the item ("Tuba case arrived intact.", "Saw the tuba case. Furious.")
			const FText FreightItem = FText::FromString(Line.FreightItemName);
			const FText FreightItemCapital = FText::FromString(Line.FreightItemName.Left(1).ToUpper() + Line.FreightItemName.Mid(1));
			const FText FreightIntactNote = Line.FreightItemName.IsEmpty() ? LOCTEXT("PaxFreightIntact", "Crate arrived intact.")
				: FText::Format(LOCTEXT("PaxOversizeIntact", "{0} arrived intact."), FreightItemCapital);
			const FText FreightRuinedNote = Line.FreightItemName.IsEmpty() ? LOCTEXT("PaxFreightRuined", "Saw his crate. Furious.")
				: FText::Format(LOCTEXT("PaxOversizeRuined", "Saw the {0}. Furious."), FreightItem);
			const FLinearColor RowColor = (Line.bFlew && !Line.bFetchedByTug && !Line.bTowedFromSpace && !Line.bJettisoned) ? ResultsInk() : ResultsRed();
			const FText Outcome = Line.bJettisoned
				? (Line.bTowedFromSpace ? LOCTEXT("PaxJettisonedTowed", "Collected by the tug, unharmed. Disembarked early. Very early.")
					: LOCTEXT("PaxJettisonedRescued", "Reeled back in, unharmed. Disembarked early. Very early."))
				: Line.bFetchedByTug ? LOCTEXT("PaxFetchedByTug", "Arrived home by tug. Furious.")
				: Line.bTowedFromSpace ? LOCTEXT("PaxTowedFromSpace", "Towed back by the tug. Furious.")
				: (Line.bFlew && Line.FreightNote == EPassengerFreightNote::Intact) ? FreightIntactNote
				: (Line.bFlew && Line.FreightNote == EPassengerFreightNote::Ruined) ? FreightRuinedNote
				: (Line.bFlew ? LOCTEXT("PaxFlew", "Flew")
				: (Line.bLeftBehind ? LOCTEXT("PaxLeftBehind", "Left at the gate (rebooked)") : LOCTEXT("PaxNoShow", "Did not fly")));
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

	// Stage 8: stowaways, listed apart from the passengers (no fare; a missed one's fine is on the fee ledger)
	if (Summary.Stowaways.Num() > 0)
	{
		AddSectionHeading(LOCTEXT("StowawaysHeading", "STOWAWAYS"));
		for (const FRunStowawayLine& Line : Summary.Stowaways)
		{
			const bool bCaught = Line.State == EStowawayState::Seated || Line.State == EStowawayState::Caught;
			const FText Where = Line.Spot == EStowawaySpot::Rack ? LOCTEXT("StowawayRack", "Hid in the luggage rack")
				: LOCTEXT("StowawayToilet", "Hid in the toilet");
			const FText Outcome = Line.bJettisoned
				? (Line.Offer == EStowawayOffer::Refused ? LOCTEXT("StowawayJettisonedRefused", "Declined our fare. Collected outside, unharmed.")
					: LOCTEXT("StowawayJettisoned", "Collected outside, unharmed. Disembarked early. Very early."))
				: Line.bFined ? LOCTEXT("StowawayFined", "Found by depot security")
				: (Line.Offer == EStowawayOffer::Refused ? LOCTEXT("StowawayRefused", "Caught. Refused a ticket.")
				: (bCaught ? LOCTEXT("StowawayCaught", "Caught and seated") : LOCTEXT("StowawayLoose", "Not found")));
			// V4 review: a TOTAL LOSS pays no bounty (no bonus lines at all): the row says so
			UTextBlock* FineText = (Line.Bounty > 0 && Summary.bCrewLost)
				? MakeText(LOCTEXT("StowawayBountyNotPaid", "bounty not paid"), TEXT("Italic"), 15, ResultsSlate())
				: Line.Bounty > 0
				? MakeText(FText::Format(LOCTEXT("StowawayBountyInBonuses", "+{0} (bonus)"), UPayoutComponent::FormatMoney(Line.Bounty)), TEXT("Bold"), 15, ResultsInk())
				: MakeText(Line.bFined ? FText::Format(LOCTEXT("StowawayFineInFees", "{0} (fees)"), UPayoutComponent::FormatMoney(Line.Fine))
				: FText::GetEmpty(), TEXT("Bold"), 15, ResultsRed());
			FineText->SetJustification(ETextJustify::Right);
			// Every text column wraps in its own share (as the crate rows), and the outcome column is the widest, so a long
			// outcome ("Collected outside, unharmed. Disembarked early. Very early.") goes to two lines instead of running
			// into the money column ("bounty not paid")
			UTextBlock* LabelText = MakeText(FText::FromString(Line.Label), TEXT("Bold"), 15, ResultsInk());
			LabelText->SetAutoWrapText(true);
			UTextBlock* WhereText = MakeText(Where, TEXT("Regular"), 15, ResultsInk());
			WhereText->SetAutoWrapText(true);
			UTextBlock* OutcomeText = MakeText(Outcome, TEXT("Regular"), 15, Line.bFined ? ResultsRed() : ResultsInk());
			OutcomeText->SetAutoWrapText(true);
			FineText->SetAutoWrapText(true);
			AddRow({
				{ LabelText, 0.22f },
				{ WhereText, 0.20f },
				{ OutcomeText, 0.40f },
				{ FineText, 0.18f }
			}, FMargin(0.0f, 1.0f));
		}
	}

	if (Summary.HazardPay > 0)
	{
		AddMoneyRow(LOCTEXT("HazardPay", "Asteroid zone hazard pay"), Summary.HazardPay, TEXT("Regular"), 15, ResultsInk(), 0.0f);
	}
	// Pillbox P2: the Rock-Buster's count (no money yet: P3 is economy-designer's)
	if (Summary.RocksBusted > 0)
	{
		const FText Saves = Summary.RocksSaved == 1 ? LOCTEXT("RocksOneSave", " (1 save)")
			: Summary.RocksSaved > 1 ? FText::Format(LOCTEXT("RocksSaves", " ({0} saves)"), FText::AsNumber(Summary.RocksSaved)) : FText::GetEmpty();
		AddRow({ { MakeText(FText::Format(LOCTEXT("RocksBusted", "Rocks busted: {0}{1}"), FText::AsNumber(Summary.RocksBusted), Saves),
			TEXT("Regular"), 15, ResultsInk()), 1.0f } }, FMargin(0.0f, 1.0f));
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

	// Docking (F7): who docked her and how, or the refusal
	if (!Summary.DockingLine.IsEmpty())
	{
		UTextBlock* DockText = MakeText(FText::FromString(Summary.DockingLine), Summary.bBerthRefused ? TEXT("Bold") : TEXT("Regular"), 15,
			Summary.bBerthRefused ? ResultsRed() : ResultsInk());
		DockText->SetAutoWrapText(true);
		AddRow({
			{ MakeText(LOCTEXT("DockingLabel", "DOCKING"), TEXT("Bold"), 15, ResultsInk()), 0.16f },
			{ DockText, 0.84f }
		}, FMargin(0.0f, 1.0f));
	}

	// Stage 11: who went outside and how it ended (the rescue bonus is in the bonuses, the tow in the fees)
	for (const FString& OutsideLine : Summary.OutsideLines)
	{
		UTextBlock* OutsideText = MakeText(FText::FromString(OutsideLine), TEXT("Italic"), 15,
			OutsideLine.Contains(TEXT("Furious")) || OutsideLine.Contains(TEXT("Invoiced")) ? ResultsRed() : ResultsInk());
		OutsideText->SetAutoWrapText(true);
		AddRow({
			{ MakeText(LOCTEXT("OutsideLabel", "OUTSIDE"), TEXT("Bold"), 15, ResultsInk()), 0.16f },
			{ OutsideText, 0.84f }
		}, FMargin(0.0f, 1.0f));
	}

	// Stage 17 V3.5: the crew ("Crew: 2 of 3 reported for duty") and one line per death
	if (!Summary.CrewLine.IsEmpty())
	{
		UTextBlock* CrewText = MakeText(FText::FromString(Summary.CrewLine), Summary.bCrewLost ? TEXT("Bold") : TEXT("Regular"), 15,
			Summary.bCrewLost ? ResultsRed() : ResultsInk());
		CrewText->SetAutoWrapText(true);
		AddRow({
			{ MakeText(LOCTEXT("CrewLabel", "CREW"), TEXT("Bold"), 15, ResultsInk()), 0.16f },
			{ CrewText, 0.84f }
		}, FMargin(0.0f, 1.0f));
		for (const FString& DeathLine : Summary.CrewDeathLines)
		{
			UTextBlock* DeathText = MakeText(FText::FromString(DeathLine), TEXT("Italic"), 15, ResultsInk());
			DeathText->SetAutoWrapText(true);
			// V5: the glyphs in the label column: a halo ring (dead), then a GoGreen check (body recovered) or a Hazard
			// Red triangle (not recovered). The halo is Slate here, not Starlight: Starlight does not read on the cream page
			UHorizontalBox* Glyphs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Glyphs->AddChildToHorizontalBox(MakeGlyph(TEXT("T_Icon_Halo"), TEXT("\u25CB"), ResultsSlate(), 16.0f))->SetPadding(FMargin(0.0f, 0.0f, 4.0f, 0.0f));
			if (DeathLine.EndsWith(TEXT("Body not recovered.")))
			{
				Glyphs->AddChildToHorizontalBox(MakeGlyph(TEXT("T_Icon_Warn"), TEXT("\u25B2"), ResultsRed(), 16.0f));
			}
			else if (DeathLine.EndsWith(TEXT("Body recovered.")))
			{
				Glyphs->AddChildToHorizontalBox(MakeGlyph(TEXT("T_Icon_Check"), TEXT("\u2713"), ResultsHex(TEXT("2EC4B6")), 16.0f));
			}
			AddRow({
				{ Glyphs, 0.16f },
				{ DeathText, 0.84f }
			}, FMargin(0.0f, 1.0f));
		}
	}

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


	// The bottom line, so the details page stands alone
	AddRule();
	AddMoneyRow(FText::Format(LOCTEXT("NetSum", "Net: pay {0} + bonuses {1} - fees {2}"), UPayoutComponent::FormatMoney(Summary.GrossPay),
		UPayoutComponent::FormatMoney(Summary.BonusTotal), UPayoutComponent::FormatMoney(Summary.FeeTotal)),
		Summary.NetProfit, TEXT("Black"), 18, Summary.NetProfit < 0 ? ResultsRed() : ResultsInk(), 0.0f);

	AddLedgerSection();
}

void URunResultsWidget::RefreshLedgerStrip()
{
	using namespace TTMResultsStyle;

	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	ShownCompanySerial = Company ? Company->GetNetState().ChangeSerial : -1;
	const FCompanyRunLedger* Ledger = (Company && Company->GetNetState().Ledger.bValid) ? &Company->GetNetState().Ledger : nullptr;
	if (!LedgerStrip)
	{
		return;
	}
	const TArray<FString> UnlockLines = Ledger ? ResultsUnlockLines(*Ledger) : TArray<FString>();
	// The card keeps one height while the run is banked, whichever page shows
	if (USizeBox* PaperSizeBox = WidgetTree ? Cast<USizeBox>(WidgetTree->FindWidget(TEXT("PaperSize"))) : nullptr)
	{
		PaperSizeBox->SetHeightOverride(ResultsPaperHeight + (Ledger ? ResultsLedgerStripHeight + UnlockLines.Num() * ResultsLedgerUnlockLineHeight : 0.0f)
			+ (ShownCrewFrontLines > 0 ? 8.0f + ShownCrewFrontLines * ResultsCrewLineHeight : 0.0f));
	}
	LedgerStrip->SetVisibility((Ledger && !bDetailsShown) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Ledger)
	{
		return;
	}
	// Short labels so the worst case (in debt and written off) stays on one line
	TArray<FText> Parts;
	Parts.Add(FText::Format(LOCTEXT("LedgerOpening", "Opening {0}"), UPayoutComponent::FormatMoney(Ledger->Opening)));
	Parts.Add(FText::Format(LOCTEXT("LedgerRun", "Run {0}"), ResultsSignedMoney(Ledger->Net)));
	if (Ledger->EasyCredit > 0)
	{
		Parts.Add(FText::Format(LOCTEXT("LedgerEasyCredit", "Easy Credit {0}"), ResultsSignedMoney(-Ledger->EasyCredit)));
	}
	if (Ledger->WrittenOff > 0)
	{
		Parts.Add(FText::Format(LOCTEXT("LedgerWrittenOff", "Forgiven {0}"), ResultsSignedMoney(Ledger->WrittenOff)));
	}
	if (LedgerText)
	{
		FText StripText = FText::Format(LOCTEXT("LedgerStripLine", "LEDGER: {0}\n{1}"),
			FText::FromString(Company->GetNetState().Company.CompanyName.ToUpper()), FText::Join(FText::FromString(TEXT("   ")), Parts));
		// Pillbox P3: "NEW IN THE CATALOGUE: the Rock-Buster Pillbox! (Gibby noticed the dents.)", one line each
		for (const FString& Unlock : UnlockLines)
		{
			StripText = FText::Format(LOCTEXT("LedgerStripUnlock", "{0}\n{1}"), StripText, FText::FromString(Unlock));
		}
		LedgerText->SetText(StripText);
	}
	if (LedgerClosingText)
	{
		LedgerClosingText->SetText(FText::Format(LOCTEXT("LedgerClosing", "BANK {0}"), UPayoutComponent::FormatMoney(Ledger->Closing)));
		LedgerClosingText->SetColorAndOpacity(FSlateColor(Ledger->Closing < 0 ? ResultsRed() : ResultsInk()));
	}
	if (UWidget* NotSavedTag = WidgetTree ? WidgetTree->FindWidget(TEXT("LedgerNotSaved")) : nullptr)
	{
		NotSavedTag->SetVisibility(Company->GetNetState().bSaveFailed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (CreditHoldStamp)
	{
		CreditHoldStamp->SetVisibility(Ledger->bCreditHold ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void URunResultsWidget::AddLedgerSection()
{
	using namespace TTMResultsStyle;

	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	if (!Company || !Company->GetNetState().Ledger.bValid)
	{
		return;
	}
	const FCompanyRunLedger& Ledger = Company->GetNetState().Ledger;
	const FCompanyTuning& Tuning = Company->GetTuning();
	AddSectionHeading(FText::Format(LOCTEXT("LedgerHeading", "COMPANY LEDGER: {0}"), FText::FromString(Company->GetNetState().Company.CompanyName.ToUpper())));
	AddMoneyRow(LOCTEXT("LedgerOpeningRow", "Opening balance"), Ledger.Opening, TEXT("Regular"), 15, ResultsInk(), 0.0f);
	AddMoneyRow(LOCTEXT("LedgerNetRow", "This run's net"), Ledger.Net, TEXT("Regular"), 15, Ledger.Net < 0 ? ResultsRed() : ResultsInk(), 0.0f, Ledger.Net >= 0);
	if (Ledger.EasyCredit > 0)
	{
		AddMoneyRow(FText::Format(LOCTEXT("LedgerEasyCreditRow", "Gibby's Easy Credit interest ({0}% of the debt, at least {1})"),
			FText::AsNumber(Tuning.EasyCreditRatePercent), UPayoutComponent::FormatMoney(Tuning.EasyCreditMinimum)),
			-Ledger.EasyCredit, TEXT("Regular"), 15, ResultsRed(), 0.0f);
	}
	if (Ledger.WrittenOff > 0)
	{
		AddMoneyRow(FText::Format(LOCTEXT("LedgerWrittenOffRow", "Written off at the {0} floor. \"Gibby forgives. Gibby never forgets.\""),
			UPayoutComponent::FormatMoney(Ledger.Floor)), Ledger.WrittenOff, TEXT("Italic"), 15, ResultsTeal(), 0.0f, true);
	}
	AddRule();
	AddMoneyRow(LOCTEXT("LedgerClosingRow", "Closing balance"), Ledger.Closing, TEXT("Black"), 18, Ledger.Closing < 0 ? ResultsRed() : ResultsInk(), 0.0f);
	if (Company->GetNetState().bSaveFailed)
	{
		UTextBlock* NotSaved = MakeText(LOCTEXT("LedgerSaveFailed", "The company save failed: this bank is not on disk."), TEXT("Bold"), 15, ResultsRed());
		NotSaved->SetAutoWrapText(true);
		AddRow({ { NotSaved, 1.0f } }, FMargin(0.0f, 2.0f));
	}
	for (const FString& Unlock : ResultsUnlockLines(Ledger))
	{
		UTextBlock* NewIn = MakeText(FText::FromString(Unlock), TEXT("Bold"), 15, ResultsTeal());
		NewIn->SetAutoWrapText(true);
		AddRow({ { NewIn, 1.0f } }, FMargin(0.0f, 2.0f));
	}
	if (Ledger.bCreditHold)
	{
		UTextBlock* Hold = MakeText(LOCTEXT("LedgerCreditHold", "CREDIT HOLD: the team side of Gibby's Wish Book is closed until the bank is out of debt."),
			TEXT("Bold"), 15, ResultsRed());
		Hold->SetAutoWrapText(true);
		AddRow({ { Hold, 1.0f } }, FMargin(0.0f, 2.0f));
	}
}

void URunResultsWidget::SetDetailsShown(bool bShow)
{
	bDetailsShown = bShow;
	// The ledger strip goes with the summary page (the full statement has its own ledger section)
	RefreshLedgerStrip();
	if (PageSwitcher)
	{
		PageSwitcher->SetActiveWidgetIndex(bShow ? 1 : 0);
	}
	if (DetailsLabel)
	{
		DetailsLabel->SetText(bShow ? LOCTEXT("ShowSummary", "BACK TO SUMMARY") : LOCTEXT("ShowDetails", "FULL STATEMENT"));
	}
}

void URunResultsWidget::HandleDetailsClicked()
{
	SetDetailsShown(!bDetailsShown);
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
	// V5: the TOTAL LOSS stamp slams down with Gibby's (one SFX_StampSlam for both)
	UBorder* SideSlam = TotalLossStamp && TotalLossStamp->GetVisibility() != ESlateVisibility::Collapsed ? TotalLossStamp.Get() : nullptr;
	if (T < 0.0f)
	{
		StampOuter->SetRenderOpacity(0.0f);
		if (SideSlam)
		{
			SideSlam->SetRenderOpacity(0.0f);
		}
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
	if (SideSlam)
	{
		SideSlam->SetRenderOpacity(1.0f);
		SideSlam->SetRenderScale(FVector2D(Scale, Scale));
	}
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
