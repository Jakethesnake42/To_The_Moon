// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/WishBookWidget.h"
#include "Company/Catalogue.h"
#include "Company/CompanyComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Payout/PayoutComponent.h"
#include "Vitals/CrewSpectate.h"
#include "Vitals/VitalsFx.h"
#include "ToTheMoonPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/SlateRenderer.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"

namespace TTMWishBookStyle
{
	// Docs/ArtStyle.md swatches
	FLinearColor BookHex(const TCHAR* Hex) { return FLinearColor(FColor::FromHex(Hex)); }
	FLinearColor BookInk()			{ return BookHex(TEXT("1B1B1F")); }
	FLinearColor BookCream()		{ return BookHex(TEXT("F4EAD5")); }
	FLinearColor BookStarlight()	{ return BookHex(TEXT("FFF8E7")); }
	FLinearColor BookOrange()		{ return BookHex(TEXT("FF7A2F")); }
	FLinearColor BookTeal()			{ return BookHex(TEXT("1F7A8C")); }
	FLinearColor BookSlate()		{ return BookHex(TEXT("4A5266")); }
	FLinearColor BookRed()			{ return BookHex(TEXT("E63946")); }
	FLinearColor BookHiVis()		{ return BookHex(TEXT("FFC93C")); }
	FLinearColor BookGreyPanel()	{ return BookHex(TEXT("D9D4C7")); }
	FLinearColor BookSignalBlue()	{ return BookHex(TEXT("3A86FF")); }

	const TCHAR* const BookFolder = TEXT("/Game/UI/WishBook");
	constexpr float BookWidth = 1600.0f;
	constexpr float BookHeight = 1000.0f;
	/** The headline: 56 px, down to 70 % to fit the page (640 px), then wrapped (review 1, W5). */
	constexpr int32 BookHeadlineSize = 56;
	constexpr float BookHeadlineMinScale = 0.7f;
	constexpr float BookHeadlineWidth = 640.0f;
	/** The slip, narrowed so the tabs show (review 1, N1): 640 x 420 art at this scale, its fields scaled with it. */
	constexpr float BookSlipScale = 0.84f;
	const FVector2D BookSlipAt(850.0f, 150.0f);
	/** The COMING SOON page, the whole illustration greyed (R2 art review; the progress diamond keeps its blue):
	 *  1. M_WB_Desaturate (a UI material, texture parameter "Texture"): true grey, drawn at this opacity;
	 *  2. T_WB_Item_<X>_Grey (a grey copy, like T_WB_PriceFlash_Grey);
	 *  3. drawn: the art tinted black at low alpha (a warm-grey silhouette on the paper) under a faint dimmed copy for
	 *     the detail. Slate tints multiply per channel, so this only mutes the hue; 1 or 2 remove it. */
	const TCHAR* const BookDesaturateMaterial = TEXT("M_WB_Desaturate");
	const FName BookDesaturateTextureParam(TEXT("Texture"));
	constexpr float BookGreyMaterialOpacity = 0.75f;
	const FLinearColor BookAdSilhouette(0.0f, 0.0f, 0.0f, 0.3f);
	const FLinearColor BookAdWashTint(0.5f, 0.5f, 0.5f, 0.16f);
	/** One-line fields shrink to this before the ellipsis. */
	constexpr float BookOneLineMinScale = 0.7f;
	/** The flowing columns (R2 editor round): the left-page copy under the ad, and the order form. Each scales down
	 *  (never up) to fit its box. The copy ends above the page number (945); the form above the page turns (880). */
	const FVector2D BookCopyAt(80.0f, 580.0f);
	const FVector2D BookCopySize(660.0f, 350.0f);
	const FVector2D BookFormAt(890.0f, 160.0f);
	const FVector2D BookFormSize(480.0f, 700.0f);
	/** The slip's one-line fields: from their x to the next field or the slip's edge (art px, times the slip scale). */
	constexpr float BookSlipItemWidth = (460.0f - 150.0f) * BookSlipScale;
	constexpr float BookSlipNameWidth = (610.0f - 250.0f) * BookSlipScale;

	UTexture2D* BookTexture(const TCHAR* Name)
	{
		return Cast<UTexture2D>(TTMVitalsFx::FindAsset(Name, BookFolder));
	}

	FVector2D BookSlipField(float X, float Y)
	{
		return BookSlipAt + FVector2D(X, Y) * BookSlipScale;
	}

	/** T_WB_BankTag / T_WB_BankTag_Debt: 64 x 48 9-slice boxes with 16 px margins (pipeline-artist, 90a479c). */
	bool BookSetBankTagBrush(UBorder* Border, bool bDebt)
	{
		UTexture2D* Texture = BookTexture(bDebt ? TEXT("T_WB_BankTag_Debt") : TEXT("T_WB_BankTag"));
		if (!Border || !Texture)
		{
			return false;
		}
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(64.0f, 48.0f);
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = FMargin(16.0f / 64.0f, 16.0f / 48.0f);
		Border->SetBrush(Brush);
		Border->SetBrushColor(FLinearColor::White);
		return true;
	}

	/** The order form's item name (R3 editor round: "Quick-Ratchet Tie-Downs" ended in "Tie-D..."): one line, shrunk
	 *  down to BookOneLineMinScale; past that, two lines split at the space that keeps the longer line shortest, shrunk
	 *  only if that line still doesn't fit. Words are never split at their hyphens. OutSize: the font size to use. */
	FString WishBookFormNameLines(const FString& Text, FName Typeface, int32 Size, float Width, int32& OutSize)
	{
		OutSize = Size;
		if (!FSlateApplication::IsInitialized() || Width <= 0.0f)
		{
			return Text;
		}
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		const float Wide = Measure->Measure(Text, Font).X;
		const int32 MinSize = FMath::FloorToInt(Size * BookOneLineMinScale);
		if (Wide <= Width)
		{
			return Text;
		}
		if (FMath::FloorToInt(Size * Width / Wide) >= MinSize || !Text.Contains(TEXT(" ")))
		{
			OutSize = FMath::Max(MinSize, FMath::FloorToInt(Size * Width / Wide));
			return Text;
		}
		FString Best = Text;
		float BestWide = Wide;
		for (int32 At = 0; At < Text.Len(); ++At)
		{
			if (Text[At] != TEXT(' '))
			{
				continue;
			}
			const float Longer = FMath::Max(Measure->Measure(Text.Left(At).TrimEnd(), Font).X, Measure->Measure(Text.Mid(At + 1).TrimStart(), Font).X);
			if (Longer < BestWide)
			{
				BestWide = Longer;
				Best = Text.Left(At).TrimEnd() + TEXT("\n") + Text.Mid(At + 1).TrimStart();
			}
		}
		if (BestWide > Width)
		{
			OutSize = FMath::Max(MinSize, FMath::FloorToInt(Size * Width / BestWide));
		}
		return Best;
	}
}

UWishBookWidget::UWishBookWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UWishBookWidget::RebuildWidget()
{
	if (!IsDesignTime() && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UWishBookWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TTMCatalogue::GetShopIds(AllPageIds);
	ShownCompanySerial = -1;
	ShownPage = -1;
	bHonkedCreditHold = false;
	// Open on the pending order's page, if there is one; else the page open last time; else the SHIP tab's first page
	FName OpenOn = PageIds.IsValidIndex(PageIndex) ? PageIds[PageIndex] : NAME_None;
	if (const UCompanyComponent* Company = UCompanyComponent::Get(this); Company && Company->GetNetState().PendingOrder.bValid)
	{
		OpenOn = Company->GetNetState().PendingOrder.ItemId;
	}
	if (!AllPageIds.Contains(OpenOn))
	{
		const FName* FirstShip = AllPageIds.FindByPredicate([](const FName& Id) { return GetTabForId(Id) == 0; });
		OpenOn = FirstShip ? *FirstShip : (AllPageIds.Num() > 0 ? AllPageIds[0] : NAME_None);
	}
	SetTab(GetTabForId(OpenOn), false);
	PageIndex = FMath::Max(0, PageIds.IndexOfByKey(OpenOn));
	Refresh();
}

int32 UWishBookWidget::GetTabForId(FName Id)
{
	const FCatalogueRow* Row = TTMCatalogue::FindRow(Id);
	return (Row && Row->Kind.Equals(TEXT("ShipUpgrade"), ESearchCase::IgnoreCase)) ? 0 : 1;
}

void UWishBookWidget::SetTab(int32 Tab, bool bSound)
{
	using namespace TTMWishBookStyle;
	const int32 Old = TabIndex;
	TabIndex = FMath::Clamp(Tab, 0, 1);
	PageIds.Reset();
	for (const FName& Id : AllPageIds)
	{
		if (GetTabForId(Id) == TabIndex)
		{
			PageIds.Add(Id);
		}
	}
	PageIndex = 0;
	ShownPage = -1;
	// The open tab sticks out of the page edge; the other live one sits back, a little dimmer
	for (int32 Index = 0; Index < TabImages.Num() && Index < 2; ++Index)
	{
		if (!TabImages[Index])
		{
			continue;
		}
		if (UCanvasPanelSlot* TabSlot = Cast<UCanvasPanelSlot>(TabImages[Index]->Slot))
		{
			TabSlot->SetPosition(FVector2D(Index == TabIndex ? 1386.0f : 1400.0f, Index == 0 ? 160.0f : 245.0f));
		}
		TabImages[Index]->SetColorAndOpacity((Index == 0 ? BookOrange() : BookTeal()) * FLinearColor(1, 1, 1, Index == TabIndex ? 1.0f : 0.75f));
	}
	if (bSound && Old != TabIndex)
	{
		if (USoundBase* Flip = Cast<USoundBase>(TTMVitalsFx::LoadAudioAsset(TEXT("SFX_BookPageFlip"))))
		{
			UGameplayStatics::PlaySound2D(this, Flip);
		}
	}
	Refresh();
}

void UWishBookWidget::HandleShipTabClicked()
{
	SetTab(0, true);
}

void UWishBookWidget::HandleCabinTabClicked()
{
	SetTab(1, true);
}

int32 UWishBookWidget::GetTabForTest() const
{
	return TabIndex;
}

FName UWishBookWidget::GetShownItemForTest() const
{
	return PageIds.IsValidIndex(PageIndex) ? PageIds[PageIndex] : NAME_None;
}

FReply UWishBookWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		HandleCloseClicked();
		return FReply::Handled();
	}
	// R2 editor round: the Use key that opened the book closes it (a fresh press: a held key's repeats are ignored)
	if (const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayer());
		PC && !InKeyEvent.IsRepeat() && PC->IsUseKey(Key))
	{
		HandleCloseClicked();
		return FReply::Handled();
	}
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left)
	{
		HandlePrevClicked();
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right)
	{
		HandleNextClicked();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

// ---------------------------------------------------------------------------------------------------------------
// Builders

void UWishBookWidget::Place(UWidget* Widget, const FVector2D& At, const FVector2D& Size, bool bAutoSize)
{
	UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
	CanvasSlot->SetPosition(At);
	if (bAutoSize || Size.IsZero())
	{
		CanvasSlot->SetAutoSize(true);
	}
	else
	{
		CanvasSlot->SetSize(Size);
	}
}

void UWishBookWidget::SetShown(UWidget* Widget, bool bShow)
{
	if (Widget)
	{
		Widget->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

UTextBlock* UWishBookWidget::AddText(const FString& Text, FName Typeface, int32 Size, const FLinearColor& Color, const FVector2D& At, const FVector2D& Box)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(Typeface, Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	if (!Box.IsZero())
	{
		Block->SetAutoWrapText(true);
	}
	Place(Block, At, Box, Box.IsZero());
	return Block;
}

UImage* UWishBookWidget::AddImage(const TCHAR* TextureName, const FVector2D& At, const FVector2D& Size, const FLinearColor& StandIn)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Texture = TTMWishBookStyle::BookTexture(TextureName))
	{
		Image->SetBrushFromTexture(Texture, false);
	}
	else
	{
		Image->SetColorAndOpacity(StandIn);
	}
	Image->SetDesiredSizeOverride(Size);
	Place(Image, At, Size);
	return Image;
}

UBorder* UWishBookWidget::AddBox(const FLinearColor& Color, const FVector2D& At, const FVector2D& Size)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Box->SetBrushColor(Color);
	Box->SetPadding(FMargin(0.0f));
	Place(Box, At, Size);
	return Box;
}

UButton* UWishBookWidget::AddButton(const FString& Label, const FVector2D& At, const FVector2D& Size, UTextBlock*& OutLabel)
{
	using namespace TTMWishBookStyle;
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(BookHiVis());
	OutLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	OutLabel->SetText(FText::FromString(Label));
	OutLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 30));
	OutLabel->SetColorAndOpacity(FSlateColor(BookInk()));
	Button->SetContent(OutLabel);
	Place(Button, At, Size);
	return Button;
}

UTextBlock* UWishBookWidget::MakeText(const FString& Text, FName Typeface, int32 Size, const FLinearColor& Color, float WrapAt)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(Typeface, Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	if (WrapAt > 0.0f)
	{
		// A fixed wrap width, not auto-wrap: the column's height is then known before layout, so its scale box can fit it
		Block->SetWrapTextAt(WrapAt);
	}
	return Block;
}

UButton* UWishBookWidget::MakeButton(const FString& Label, UTextBlock*& OutLabel)
{
	using namespace TTMWishBookStyle;
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(BookHiVis());
	OutLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	OutLabel->SetText(FText::FromString(Label));
	OutLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 30));
	OutLabel->SetColorAndOpacity(FSlateColor(BookInk()));
	Button->SetContent(OutLabel);
	return Button;
}

void UWishBookWidget::MakeOneLine(UTextBlock* Block)
{
	Block->SetAutoWrapText(false);
	Block->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	Block->SetClipping(EWidgetClipping::ClipToBounds);
}

void UWishBookWidget::PlaceColumn(UPanelWidget* Column, const FVector2D& At, const FVector2D& Size, const TCHAR* Name)
{
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(Size.X);
	Width->SetContent(Column);
	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), Name);
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetStretchDirection(EStretchDirection::DownOnly);
	if (UScaleBoxSlot* FitSlot = Cast<UScaleBoxSlot>(Fit->SetContent(Width)))
	{
		FitSlot->SetHorizontalAlignment(HAlign_Left);
		FitSlot->SetVerticalAlignment(VAlign_Top);
	}
	Fit->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Place(Fit, At, Size);
}

void UWishBookWidget::SetFittedLine(UTextBlock* Block, const FString& Text, FName Typeface, int32 Size, float Width)
{
	using namespace TTMWishBookStyle;
	int32 Fit = Size;
	if (FSlateApplication::IsInitialized() && Width > 0.0f)
	{
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const float Wide = Measure->Measure(Text, FCoreStyle::GetDefaultFontStyle(Typeface, Size)).X;
		if (Wide > Width)
		{
			Fit = FMath::Max(FMath::FloorToInt(Size * BookOneLineMinScale), FMath::FloorToInt(Size * Width / Wide));
		}
	}
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(Typeface, Fit));
	Block->SetText(FText::FromString(Text));
}

void UWishBookWidget::SetAdGrey(UTexture2D* Ad, const FString& AdName)
{
	using namespace TTMWishBookStyle;
	SetShown(AdWash, false);
	if (UMaterialInterface* Desaturate = Cast<UMaterialInterface>(TTMVitalsFx::FindAsset(BookDesaturateMaterial, BookFolder)))
	{
		if (!AdGreyMaterial || AdGreyMaterial->Parent != Desaturate)
		{
			AdGreyMaterial = UMaterialInstanceDynamic::Create(Desaturate, this);
		}
		AdGreyMaterial->SetTextureParameterValue(BookDesaturateTextureParam, Ad);
		AdImage->SetBrushFromMaterial(AdGreyMaterial);
		AdImage->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, BookGreyMaterialOpacity));
		return;
	}
	if (UTexture2D* GreyCopy = BookTexture(*(AdName + TEXT("_Grey"))))
	{
		AdImage->SetBrushFromTexture(GreyCopy, false);
		AdImage->SetColorAndOpacity(FLinearColor::White);
		return;
	}
	AdImage->SetBrushFromTexture(Ad, false);
	AdImage->SetColorAndOpacity(BookAdSilhouette);
	if (AdWash)
	{
		AdWash->SetBrushFromTexture(Ad, false);
		AdWash->SetColorAndOpacity(BookAdWashTint);
		SetShown(AdWash, true);
	}
}

void UWishBookWidget::ShowItemForTest(FName Id)
{
	if (!PageIds.Contains(Id) && AllPageIds.Contains(Id))
	{
		SetTab(GetTabForId(Id), false);
	}
	const int32 Index = PageIds.IndexOfByKey(Id);
	if (Index != INDEX_NONE)
	{
		ShowPage(Index, false);
	}
}

UButton* UWishBookWidget::GetButtonForTest(const FString& Which) const
{
	UButton* ShipTab = TabButtons.IsValidIndex(0) ? TabButtons[0].Get() : nullptr;
	UButton* CabinTab = TabButtons.IsValidIndex(1) ? TabButtons[1].Get() : nullptr;
	const TPair<const TCHAR*, UButton*> Buttons[] = { { TEXT("ORDER"), OrderButton }, { TEXT("RETURN"), ReturnButton }, { TEXT("CANCEL"), CancelButton },
		{ TEXT("CLOSE"), CloseButton }, { TEXT("PREV"), PrevButton }, { TEXT("NEXT"), NextButton }, { TEXT("SHIP"), ShipTab }, { TEXT("CABIN"), CabinTab } };
	for (const TPair<const TCHAR*, UButton*>& Button : Buttons)
	{
		if (Which.Equals(Button.Key, ESearchCase::IgnoreCase))
		{
			return Button.Value;
		}
	}
	return nullptr;
}

void UWishBookWidget::BuildLayout()
{
	using namespace TTMWishBookStyle;

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("WishBookRoot"));
	WidgetTree->RootWidget = Root;

	// The world dimmed to 60 % behind the book
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f));
	UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim);
	DimSlot->SetHorizontalAlignment(HAlign_Fill);
	DimSlot->SetVerticalAlignment(VAlign_Fill);

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("BookScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	UOverlaySlot* ScaleSlot = Root->AddChildToOverlay(Scale);
	ScaleSlot->SetHorizontalAlignment(HAlign_Center);
	ScaleSlot->SetVerticalAlignment(VAlign_Center);
	ScaleSlot->SetPadding(FMargin(24.0f));
	USizeBox* BookSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BookSize"));
	BookSize->SetWidthOverride(BookWidth);
	BookSize->SetHeightOverride(BookHeight);
	Scale->SetContent(BookSize);
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("BookCanvas"));
	BookSize->SetContent(Canvas);

	// The spread (cream paper with the gutter; drawn: two cream pages and a gutter line)
	if (!BookTexture(TEXT("T_WB_Spread")))
	{
		AddBox(BookCream(), FVector2D(0.0f), FVector2D(BookWidth, BookHeight));
		AddBox(BookSlate() * FLinearColor(1, 1, 1, 0.4f), FVector2D(797.0f, 0.0f), FVector2D(6.0f, BookHeight));
		AddText(TEXT("GIBBY'S WISH BOOK  \u00B7  FALL CATALOGUE"), TEXT("Bold"), 16, BookInk(), FVector2D(250.0f, 950.0f));
		AddText(TEXT("GIBBY'S WISH BOOK  \u00B7  FALL CATALOGUE"), TEXT("Bold"), 16, BookInk(), FVector2D(1050.0f, 950.0f));
	}
	else
	{
		AddImage(TEXT("T_WB_Spread"), FVector2D(0.0f), FVector2D(BookWidth, BookHeight), BookCream());
	}
	LeftPageNo = AddText(TEXT("1"), TEXT("Regular"), 18, BookInk(), FVector2D(70.0f, 945.0f));
	RightPageNo = AddText(TEXT("2"), TEXT("Regular"), 18, BookInk(), FVector2D(1520.0f, 945.0f));

	// ---- Left page: the bank tag, the ad, the price flash, the copy ----
	BankTag = AddBox(BookTeal(), FVector2D(60.0f, 36.0f), FVector2D(360.0f, 46.0f));
	BankTag->SetPadding(FMargin(2.0f));
	BankTagInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	BankTagInner->SetBrushColor(BookTeal());
	BankTagInner->SetPadding(FMargin(16.0f, 6.0f));
	BankTag->SetContent(BankTagInner);
	{
		UOverlay* TagRow = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		BankTagInner->SetContent(TagRow);
		BankLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		BankLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 17));
		BankLabel->SetText(FText::FromString(TEXT("COMPANY ACCOUNT")));
		UOverlaySlot* LabelSlot = TagRow->AddChildToOverlay(BankLabel);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		UHorizontalBox* AmountRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UTexture2D* Warn = TTMVitalsFx::LoadHudTexture(TEXT("T_Icon_Warn")))
		{
			BankWarnIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			BankWarnIcon->SetBrushFromTexture(Warn);
			BankWarnIcon->SetDesiredSizeOverride(FVector2D(20.0f, 20.0f));
			BankWarnIcon->SetColorAndOpacity(BookRed());
			BankWarnIcon->SetVisibility(ESlateVisibility::Collapsed);
			UHorizontalBoxSlot* WarnSlot = AmountRow->AddChildToHorizontalBox(BankWarnIcon);
			WarnSlot->SetVerticalAlignment(VAlign_Center);
			WarnSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
		}
		BankAmount = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		BankAmount->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 20));
		UHorizontalBoxSlot* NumberSlot = AmountRow->AddChildToHorizontalBox(BankAmount);
		NumberSlot->SetVerticalAlignment(VAlign_Center);
		UOverlaySlot* AmountSlot = TagRow->AddChildToOverlay(AmountRow);
		AmountSlot->SetHorizontalAlignment(HAlign_Right);
		AmountSlot->SetVerticalAlignment(VAlign_Center);
	}

	AdImage = AddImage(TEXT("T_WB_Item_LavaLamp"), FVector2D(120.0f, 100.0f), FVector2D(480.0f, 480.0f), BookGreyPanel());
	AdWash = AddImage(TEXT("T_WB_Item_LavaLamp"), FVector2D(120.0f, 100.0f), FVector2D(480.0f, 480.0f), FLinearColor::Transparent);
	AdWash->SetVisibility(ESlateVisibility::Collapsed);
	PriceFlash = AddImage(TEXT("T_WB_PriceFlash"), FVector2D(560.0f, 120.0f), FVector2D(170.0f, 170.0f), BookOrange());
	PriceText = AddText(TEXT("400"), TEXT("Black"), 40, BookStarlight(), FVector2D(560.0f, 172.0f), FVector2D(170.0f, 70.0f));
	PriceText->SetJustification(ETextJustify::Center);
	PriceText->SetRenderTransformAngle(8.0f);
	SoldStamp = AddImage(TEXT("T_WB_Stamp_Sold"), FVector2D(420.0f, 300.0f), FVector2D(256.0f, 256.0f), BookInk() * FLinearColor(1, 1, 1, 0.8f));
	SoldStamp->SetRenderTransformAngle(BookTexture(TEXT("T_WB_Stamp_Sold")) ? 0.0f : -12.0f);
	SoonBanner = AddImage(TEXT("T_WB_Banner_Soon"), FVector2D(-10.0f, 300.0f), FVector2D(820.0f, 220.0f), BookCream());
	SoonBannerText = AddText(TEXT("COMING SOON TO YOUR DEPOT"), TEXT("Black"), 40, BookInk(), FVector2D(90.0f, 380.0f));
	SoonBannerText->SetRenderTransformAngle(-6.0f);

	// The copy flows (R2 editor round): a two-line headline pushes the swoosh, the pitch and the rest down
	{
		UVerticalBox* Copy = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CopyColumn"));
		const float CopyWidth = BookCopySize.X;
		HeadlineText = MakeText(TEXT(""), TEXT("Black"), BookHeadlineSize, BookInk(), BookHeadlineWidth);
		Copy->AddChildToVerticalBox(HeadlineText);
		USizeBox* SwooshSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SwooshSize->SetWidthOverride(220.0f);
		SwooshSize->SetHeightOverride(5.0f);
		HeadlineSwoosh = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		HeadlineSwoosh->SetBrushColor(BookOrange());
		HeadlineSwoosh->SetPadding(FMargin(0.0f));
		SwooshSize->SetContent(HeadlineSwoosh);
		UVerticalBoxSlot* SwooshSlot = Copy->AddChildToVerticalBox(SwooshSize);
		SwooshSlot->SetHorizontalAlignment(HAlign_Left);
		SwooshSlot->SetPadding(FMargin(4.0f, 2.0f, 0.0f, 16.0f));
		PitchText = MakeText(TEXT(""), TEXT("Italic"), 22, BookInk(), CopyWidth);
		Copy->AddChildToVerticalBox(PitchText)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
		WhatText = MakeText(TEXT(""), TEXT("Bold"), 20, BookInk(), CopyWidth);
		Copy->AddChildToVerticalBox(WhatText)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
		FineText = MakeText(TEXT(""), TEXT("Regular"), 13, BookInk(), CopyWidth);
		Copy->AddChildToVerticalBox(FineText)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
		ProgressText = MakeText(TEXT(""), TEXT("Bold"), 22, BookInk(), CopyWidth);
		Copy->AddChildToVerticalBox(ProgressText);
		PlaceColumn(Copy, BookCopyAt, BookCopySize, TEXT("CopyFit"));
	}

	// ---- Right page: the tabs (R3, art brief R3.0 7 and R3.5: SHIP in Shuttle Orange first, CABIN in Cabin Teal, YOU
	// faded with COMING SOON until R4). A clear button over each live tab turns to its first page. ----
	struct FTabDef { const TCHAR* Label; FLinearColor Colour; bool bLive; float Y; };
	const FTabDef Tabs[] = { { TEXT("SHIP"), BookOrange(), true, 160.0f }, { TEXT("CABIN"), BookTeal(), true, 245.0f },
		{ TEXT("YOU"), BookSlate(), false, 330.0f } };
	TabImages.Reset();
	TabButtons.Reset();
	for (const FTabDef& Tab : Tabs)
	{
		UImage* TabImage = AddImage(TEXT("T_WB_Tab"), FVector2D(1400.0f, Tab.Y), FVector2D(190.0f, 64.0f), FLinearColor::White);
		TabImage->SetColorAndOpacity(Tab.Colour * FLinearColor(1, 1, 1, Tab.bLive ? 1.0f : 0.45f));
		TabImages.Add(TabImage);
		UTextBlock* TabText = AddText(Tab.Label, TEXT("Black"), 15, BookStarlight(), FVector2D(1410.0f, Tab.Y + 12.0f), FVector2D(170.0f, 24.0f));
		TabText->SetJustification(ETextJustify::Center);
		if (!Tab.bLive)
		{
			UTextBlock* Soon = AddText(TEXT("COMING SOON"), TEXT("Bold"), 9, BookStarlight(), FVector2D(1410.0f, Tab.Y + 36.0f), FVector2D(170.0f, 14.0f));
			Soon->SetJustification(ETextJustify::Center);
			continue;
		}
		UButton* TabButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		TabButton->SetBackgroundColor(FLinearColor::Transparent);
		Place(TabButton, FVector2D(1400.0f, Tab.Y), FVector2D(190.0f, 64.0f));
		TabButtons.Add(TabButton);
	}
	if (TabButtons.Num() >= 2)
	{
		TabButtons[0]->OnClicked.AddDynamic(this, &UWishBookWidget::HandleShipTabClicked);
		TabButtons[1]->OnClicked.AddDynamic(this, &UWishBookWidget::HandleCabinTabClicked);
	}

	// ---- Right page: the order form ----
	// The order form flows (R2 editor round): title, the order line, the fit-out line, ORDER, the note, what happens next
	{
		UVerticalBox* Form = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("FormColumn"));
		const float FormWidth = BookFormSize.X;
		FormTitle = MakeText(TEXT("ORDER FORM"), TEXT("Black"), 38, BookInk());
		Form->AddChildToVerticalBox(FormTitle);
		// "Lava lamp . . . 400": the name shrinks, then takes two lines (the price beside the second), then ends in an
		// ellipsis; the price always shows
		UHorizontalBox* LineRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		FormLine = MakeText(TEXT(""), TEXT("Mono"), 24, BookInk());
		MakeOneLine(FormLine);
		UHorizontalBoxSlot* NameSlot = LineRow->AddChildToHorizontalBox(FormLine);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Bottom);
		FormPrice = MakeText(TEXT(""), TEXT("Mono"), 24, BookInk());
		LineRow->AddChildToHorizontalBox(FormPrice)->SetVerticalAlignment(VAlign_Bottom);
		Form->AddChildToVerticalBox(LineRow)->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 0.0f));
		FormFitted = MakeText(TEXT("Fitted at the gate by Gibby's Fit-Out Crew*\n*Mostly."), TEXT("Regular"), 17, BookInk(), FormWidth);
		Form->AddChildToVerticalBox(FormFitted)->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
		UTextBlock* OrderLabelRaw = nullptr;
		OrderButton = MakeButton(TEXT("ORDER"), OrderLabelRaw);
		OrderLabel = OrderLabelRaw;
		OrderButton->OnClicked.AddDynamic(this, &UWishBookWidget::HandleOrderClicked);
		USizeBox* OrderSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		OrderSize->SetWidthOverride(260.0f);
		OrderSize->SetHeightOverride(84.0f);
		OrderSize->SetContent(OrderButton);
		UVerticalBoxSlot* OrderSlot = Form->AddChildToVerticalBox(OrderSize);
		OrderSlot->SetHorizontalAlignment(HAlign_Center);
		OrderSlot->SetPadding(FMargin(0.0f, 40.0f, 0.0f, 0.0f));
		OrderNote = MakeText(TEXT(""), TEXT("Bold"), 17, BookInk(), FormWidth);
		OrderNote->SetJustification(ETextJustify::Center);
		Form->AddChildToVerticalBox(OrderNote)->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 0.0f));
		// Review 1, N5: what happens next, on the live order page; the box grows with its text ("*Mostly." stays inside)
		NextBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		NextBox->SetBrushColor(BookInk());
		NextBox->SetPadding(FMargin(2.0f));
		UBorder* NextInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		NextInner->SetBrushColor(BookStarlight());
		NextInner->SetPadding(FMargin(16.0f, 10.0f, 16.0f, 12.0f));
		NextBox->SetContent(NextInner);
		UTextBlock* NextText = MakeText(TEXT("WHAT HAPPENS NEXT\n1. Order.\n2. A crewmate countersigns.\n3. Gibby's Fit-Out Crew does the rest.*\n*Mostly."),
			TEXT("Regular"), 17, BookInk(), 420.0f - 36.0f);
		NextInner->SetContent(NextText);
		UVerticalBoxSlot* NextSlot = Form->AddChildToVerticalBox(NextBox);
		NextSlot->SetHorizontalAlignment(HAlign_Center);
		NextSlot->SetPadding(FMargin(0.0f, 18.0f, 0.0f, 0.0f));
		PlaceColumn(Form, BookFormAt, BookFormSize, TEXT("FormFit"));
	}
	CouponImage = AddImage(TEXT("T_WB_Coupon"), FVector2D(940.0f, 390.0f), FVector2D(480.0f, 220.0f), BookStarlight());
	CouponText = AddText(TEXT("Gibby's 100% Satisfaction Guarantee*\n*Until the gate opens."), TEXT("Bold"), 15, BookInk(), FVector2D(960.0f, 540.0f),
		FVector2D(440.0f, 50.0f));
	CouponText->SetJustification(ETextJustify::Center);
	UTextBlock* ReturnLabelRaw = nullptr;
	ReturnButton = AddButton(TEXT("RETURN"), FVector2D(1060.0f, 420.0f), FVector2D(240.0f, 80.0f), ReturnLabelRaw);
	ReturnLabel = ReturnLabelRaw;
	ReturnButton->OnClicked.AddDynamic(this, &UWishBookWidget::HandleReturnClicked);

	// ---- Right page: the requisition slip (pending order) ----
	SlipImage = AddImage(TEXT("T_WB_Slip"), BookSlipAt, FVector2D(640.0f, 420.0f) * BookSlipScale, BookStarlight());
	SlipNo = AddText(TEXT(""), TEXT("Mono"), 19, BookInk(), BookSlipField(470.0f, 44.0f));
	SlipItem = AddText(TEXT(""), TEXT("Mono"), 19, BookInk(), BookSlipField(150.0f, 130.0f), FVector2D(BookSlipItemWidth, 30.0f));
	MakeOneLine(SlipItem);
	SlipAmount = AddText(TEXT(""), TEXT("Mono"), 19, BookInk(), BookSlipField(150.0f, 180.0f));
	// Long player names ("ThePower-3D799D61456") shrink, then end in an ellipsis inside the slip
	SlipRequested = AddText(TEXT(""), TEXT("Italic"), 22, BookSlate(), BookSlipField(250.0f, 262.0f), FVector2D(BookSlipNameWidth, 36.0f));
	MakeOneLine(SlipRequested);
	SlipCountdown = AddText(TEXT(""), TEXT("Black"), 26, BookInk(), BookSlipField(470.0f, 176.0f), FVector2D(90.0f, 36.0f) * BookSlipScale);
	SlipCountdown->SetJustification(ETextJustify::Right);
	SlipHint = AddText(TEXT(""), TEXT("Bold"), 18, BookInk(), FVector2D(870.0f, 530.0f), FVector2D(500.0f, 80.0f));
	CancelButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	CancelButton->SetBackgroundColor(FLinearColor(1, 1, 1, 0.0f));
	CancelLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	CancelLabel->SetText(FText::FromString(TEXT("CANCEL")));
	CancelLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 18));
	CancelLabel->SetColorAndOpacity(FSlateColor(BookInk()));
	CancelButton->SetContent(CancelLabel);
	Place(CancelButton, FVector2D(870.0f, 620.0f), FVector2D(140.0f, 44.0f));
	CancelButton->OnClicked.AddDynamic(this, &UWishBookWidget::HandleCancelClicked);

	// ---- Page turns and close ----
	UTextBlock* PrevLabel = nullptr;
	PrevButton = AddButton(TEXT("<"), FVector2D(1240.0f, 880.0f), FVector2D(70.0f, 56.0f), PrevLabel);
	PrevButton->OnClicked.AddDynamic(this, &UWishBookWidget::HandlePrevClicked);
	UTextBlock* NextLabel = nullptr;
	NextButton = AddButton(TEXT(">"), FVector2D(1330.0f, 880.0f), FVector2D(70.0f, 56.0f), NextLabel);
	NextButton->OnClicked.AddDynamic(this, &UWishBookWidget::HandleNextClicked);
	UTextBlock* CloseLabel = nullptr;
	CloseButton = AddButton(TEXT("CLOSE  [Esc]"), FVector2D(1340.0f, 30.0f), FVector2D(220.0f, 56.0f), CloseLabel);
	CloseLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), 18));
	CloseButton->SetBackgroundColor(BookCream());
	CloseButton->OnClicked.AddDynamic(this, &UWishBookWidget::HandleCloseClicked);

	// ---- Across the spread: CREDIT HOLD (the texture is turned -10 deg already) ----
	const bool bHoldArt = BookTexture(TEXT("T_WB_Stamp_CreditHold")) != nullptr;
	// Above the copy column (R2 editor round: it covered the headline): ends at y 530, the column starts at 580
	CreditHoldStamp = AddImage(TEXT("T_WB_Stamp_CreditHold"), FVector2D(380.0f, 180.0f), FVector2D(840.0f, 350.0f), BookRed() * FLinearColor(1, 1, 1, 0.25f));
	CreditHoldStamp->SetVisibility(ESlateVisibility::HitTestInvisible);
	CreditHoldText = AddText(TEXT("CREDIT HOLD\nThe team side is closed until the bank is back above 0."), TEXT("Black"), 40, BookRed(), FVector2D(440.0f, 270.0f),
		FVector2D(720.0f, 160.0f));
	CreditHoldText->SetJustification(ETextJustify::Center);
	CreditHoldText->SetRenderTransformAngle(-10.0f);
	if (bHoldArt)
	{
		CreditHoldText->SetText(FText::GetEmpty());
	}
}

// ---------------------------------------------------------------------------------------------------------------
// State

void UWishBookWidget::FitHeadline(const FString& Name)
{
	using namespace TTMWishBookStyle;
	int32 Size = BookHeadlineSize;
	if (FSlateApplication::IsInitialized())
	{
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const float Width = Measure->Measure(Name, FCoreStyle::GetDefaultFontStyle(TEXT("Black"), BookHeadlineSize)).X;
		if (Width > BookHeadlineWidth)
		{
			// Shrink to fit down to 70 %, else wrap at 70 %
			Size = FMath::Max(FMath::FloorToInt(BookHeadlineSize * BookHeadlineMinScale), FMath::FloorToInt(BookHeadlineSize * BookHeadlineWidth / Width));
		}
	}
	HeadlineText->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Black"), Size));
	HeadlineText->SetText(FText::FromString(Name));
}

void UWishBookWidget::ShowPage(int32 Index, bool bSound)
{
	if (PageIds.Num() == 0)
	{
		return;
	}
	const int32 Clamped = (Index % PageIds.Num() + PageIds.Num()) % PageIds.Num();
	if (Clamped != PageIndex && bSound)
	{
		if (USoundBase* Flip = Cast<USoundBase>(TTMVitalsFx::LoadAudioAsset(TEXT("SFX_BookPageFlip"))))
		{
			UGameplayStatics::PlaySound2D(this, Flip);
		}
	}
	PageIndex = Clamped;
	Refresh();
}

void UWishBookWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace TTMWishBookStyle;

	Super::NativeTick(MyGeometry, InDeltaTime);
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if ((!Director || !Director->IsInHangar()) && !bDebugKeepOpen)
	{
		// The gate opened: the book closes (not the debug look)
		HandleCloseClicked();
		return;
	}
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	const int32 Serial = Company ? Company->GetNetState().ChangeSerial : -1;
	if (Serial != ShownCompanySerial || PageIndex != ShownPage)
	{
		Refresh();
	}
	// The countdown runs between changes
	if (Company && Company->GetNetState().PendingOrder.bValid && SlipCountdown)
	{
		const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
		const int32 Left = FMath::Max(0, FMath::CeilToInt(Company->GetNetState().PendingOrder.EndServerTime - Now));
		SlipCountdown->SetText(FText::FromString(FString::Printf(TEXT("%d:%02d"), Left / 60, Left % 60)));
	}
}

void UWishBookWidget::Refresh()
{
	using namespace TTMWishBookStyle;

	if (!Canvas)
	{
		return;
	}
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	if (!Company || PageIds.Num() == 0)
	{
		return;
	}
	const FCompanyNetState& Net = Company->GetNetState();
	ShownCompanySerial = Net.ChangeSerial;
	ShownPage = PageIndex;
	const FName Id = PageIds[PageIndex];
	FWishBookItemView View;
	if (!TTMCatalogue::BuildItemView(this, Id, View))
	{
		return;
	}
	const APlayerController* PC = GetOwningPlayer();
	const FString MyKey = (PC && PC->PlayerState) ? UCrewLossSubsystem::GetPlayerKey(PC->PlayerState) : FString();
	const bool bHost = UPayoutComponent::IsLocalPlayerTheHost(PC);
	const bool bSolo = Company->GetShopCrewCount() <= 1;
	const FCompanyPendingOrder& Pending = Net.PendingOrder;
	const bool bPendingHere = Pending.bValid && Pending.ItemId == Id;

	// Page numbers: each item is a spread (pages 2n+1, 2n+2), counted through the whole book (SHIP, then CABIN)
	const int32 BookIndex = FMath::Max(0, AllPageIds.IndexOfByKey(Id));
	LeftPageNo->SetText(FText::AsNumber(BookIndex * 2 + 1));
	RightPageNo->SetText(FText::AsNumber(BookIndex * 2 + 2));
	PrevButton->SetVisibility(PageIds.Num() > 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	NextButton->SetVisibility(PageIds.Num() > 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// The bank tag (review 1, W4: in debt, cream with a red border, the number red after a triangle)
	const bool bDebt = Net.Company.Bank < 0 || Net.bCreditHold;
	if (BookSetBankTagBrush(BankTag, bDebt))
	{
		BankTagInner->SetBrushColor(FLinearColor::Transparent);
	}
	else
	{
		BankTag->SetBrushColor(bDebt ? BookRed() : BookTeal());
		BankTagInner->SetBrushColor(bDebt ? BookCream() : BookTeal());
	}
	SetShown(BankWarnIcon, bDebt);
	BankLabel->SetColorAndOpacity(FSlateColor(bDebt ? BookInk() : BookStarlight()));
	BankAmount->SetColorAndOpacity(FSlateColor(bDebt ? BookRed() : BookStarlight()));
	BankAmount->SetText(FText::FromString(FString::Printf(TEXT("%s%s"), (bDebt && !BankWarnIcon) ? TEXT("\u25B2 ") : TEXT(""),
		*FText::AsNumber(Net.Company.Bank).ToString())));

	// The ad, greyed when COMING SOON
	const bool bGrey = View.bLocked;
	// T_WB_Item_<the id after its kind prefix>: DECOR_LavaLamp -> T_WB_Item_LavaLamp, UPG_QuickRatchet -> T_WB_Item_QuickRatchet
	FString AdStem = Id.ToString();
	int32 Underscore = INDEX_NONE;
	if (AdStem.FindChar(TEXT('_'), Underscore) && Underscore + 1 < AdStem.Len())
	{
		AdStem = AdStem.Mid(Underscore + 1);
	}
	const FString AdName = FString::Printf(TEXT("T_WB_Item_%s"), *AdStem);
	if (UTexture2D* Ad = BookTexture(*AdName))
	{
		if (bGrey)
		{
			SetAdGrey(Ad, AdName);
		}
		else
		{
			AdImage->SetBrushFromTexture(Ad, false);
			AdImage->SetColorAndOpacity(FLinearColor::White);
			SetShown(AdWash, false);
		}
	}
	else
	{
		AdImage->SetColorAndOpacity(BookGreyPanel());
		SetShown(AdWash, false);
	}
	// The price flash: FREE! for 0; grey with Ink text when COMING SOON (review 1, W5)
	// T_WB_PriceFlash_Grey for COMING SOON (pipeline-artist, 90a479c), else the orange one greyed, else a drawn panel
	UTexture2D* FlashArt = BookTexture(TEXT("T_WB_PriceFlash"));
	UTexture2D* GreyFlashArt = BookTexture(TEXT("T_WB_PriceFlash_Grey"));
	if (bGrey && GreyFlashArt)
	{
		PriceFlash->SetBrushFromTexture(GreyFlashArt, false);
		PriceFlash->SetColorAndOpacity(FLinearColor::White);
	}
	else if (FlashArt)
	{
		PriceFlash->SetBrushFromTexture(FlashArt, false);
		PriceFlash->SetColorAndOpacity(bGrey ? FLinearColor(0.85f, 0.83f, 0.78f, 1.0f) : FLinearColor::White);
	}
	else
	{
		PriceFlash->SetColorAndOpacity(bGrey ? BookGreyPanel() : BookOrange());
	}
	PriceText->SetText(View.Row.Price == 0 ? FText::FromString(TEXT("FREE!")) : FText::AsNumber(View.Row.Price));
	PriceText->SetColorAndOpacity(FSlateColor(bGrey ? BookInk() : BookStarlight()));

	// "Lava lamp" (the bracket is for lists), "Dashboard Gibby bobblehead"
	FitHeadline(TTMCatalogue::GetShortName(View.Row));
	HeadlineText->SetColorAndOpacity(FSlateColor(bGrey ? BookSlate() : BookInk()));
	PitchText->SetText(FText::FromString(TTMCatalogue::GetPitch(View.Row)));
	const FString What = TTMCatalogue::GetWhatItDoes(View.Row);
	WhatText->SetText(FText::FromString(What.IsEmpty() ? FString() : FString::Printf(TEXT("What it does: %s"), *What)));
	FineText->SetText(FText::FromString(TTMCatalogue::GetFinePrint(View.Row)));
	SetShown(ProgressText, View.bLocked);
	ProgressText->SetText(FText::FromString(FString::Printf(TEXT("\u25C6 %s"), *View.Progress)));
	ProgressText->SetColorAndOpacity(FSlateColor(BookSignalBlue()));
	SetShown(SoldStamp, View.bOwned);
	SetShown(SoonBanner, View.bLocked);
	SetShown(SoonBannerText, View.bLocked && !BookTexture(TEXT("T_WB_Banner_Soon")));

	// The right page: the slip while this item's order is pending, else the order form
	SetShown(SlipImage, bPendingHere);
	SetShown(SlipNo, bPendingHere);
	SetShown(SlipItem, bPendingHere);
	SetShown(SlipAmount, bPendingHere);
	SetShown(SlipRequested, bPendingHere);
	SetShown(SlipCountdown, bPendingHere);
	SetShown(SlipHint, bPendingHere);
	const bool bMine = bPendingHere && Pending.RequesterKey == MyKey;
	const bool bMayReturn = bHost || (!MyKey.IsEmpty() && Company->GetReturnBuyerKey(Id) == MyKey);
	CancelButton->SetVisibility((bPendingHere && (bMine || bHost)) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bPendingHere)
	{
		// T_WB_Slip prints "REQUISITION No." itself: only the number on the art; the drawn stand-in needs the "No."
		const FString SlipNumber = FString::Printf(TEXT("%04d"), Pending.RequisitionNo);
		SlipNo->SetText(FText::FromString(BookTexture(TEXT("T_WB_Slip")) ? SlipNumber : TEXT("No. ") + SlipNumber));
		SetFittedLine(SlipItem, TTMCatalogue::GetShortName(View.Row), TEXT("Mono"), 19, BookSlipItemWidth);
		SlipAmount->SetText(FText::AsNumber(Pending.Price));
		SetFittedLine(SlipRequested, Pending.RequesterName, TEXT("Italic"), 22, BookSlipNameWidth);
		SlipHint->SetText(FText::FromString(bMine
			? TEXT("Waiting for a crewmate to countersign at the lectern (hold Use 1 s).")
			: FString::Printf(TEXT("Countersign %s's order: close the book and hold Use on the lectern for 1 s."), *Pending.RequesterName)));
	}

	const bool bForm = !bPendingHere;
	SetShown(FormTitle, bForm);
	SetShown(FormLine, bForm);
	SetShown(FormFitted, bForm && !View.bLocked);
	FormTitle->SetColorAndOpacity(FSlateColor(bGrey ? BookSlate() * FLinearColor(1, 1, 1, 0.5f) : BookInk()));
	// The short name (R2 editor round: "Lava lamp (cockpit shelf)" wrapped over the fit-out line), shrunk to fit beside the price
	SetShown(FormPrice, bForm);
	const FString PriceTail = FString::Printf(TEXT(" . . . %s"), *FText::AsNumber(View.Row.Price).ToString());
	FormPrice->SetText(FText::FromString(PriceTail));
	float PriceWidth = 160.0f;
	if (FSlateApplication::IsInitialized())
	{
		PriceWidth = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(PriceTail, FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), 24)).X;
	}
	{
		int32 NameSize = 24;
		const FString NameLines = WishBookFormNameLines(TTMCatalogue::GetShortName(View.Row), TEXT("Mono"), 24, BookFormSize.X - PriceWidth, NameSize);
		FormLine->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), NameSize));
		FormLine->SetText(FText::FromString(NameLines));
	}
	const bool bShowOrder = bForm && !View.bOwned;
	OrderButton->SetVisibility(bShowOrder ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	OrderButton->SetIsEnabled(View.bCanOrder);
	OrderButton->SetBackgroundColor(View.bCanOrder ? BookHiVis() : BookGreyPanel());
	OrderLabel->SetText(FText::FromString(TEXT("ORDER")));
	SetShown(OrderNote, bForm && !View.bLocked);
	if (View.bOwned)
	{
		// RETURN is for the buyer and the host (the server checks it too); the others see who may
		OrderNote->SetText(FText::FromString(!View.bReturnable ? TEXT("Fitted. Thank you for your custom!")
			: bMayReturn ? TEXT("") : TEXT("Fitted. The buyer or the host can return it until the gate opens.")));
		OrderNote->SetColorAndOpacity(FSlateColor(BookInk()));
	}
	else if (!View.bCanOrder)
	{
		OrderNote->SetText(FText::FromString(View.OrderRefusal));
		OrderNote->SetColorAndOpacity(FSlateColor(View.bMoneyRefusal ? BookRed() : BookSlate()));
	}
	else
	{
		OrderNote->SetText(FText::FromString(bSolo ? TEXT("Solo: paid and fitted at once.")
			: FString::Printf(TEXT("A crewmate countersigns at the lectern within %.0f s."), Company->GetTuning().CountersignWindowSeconds)));
		OrderNote->SetColorAndOpacity(FSlateColor(BookInk()));
	}
	SetShown(NextBox, bShowOrder && View.bCanOrder && !bSolo);
	const bool bReturn = bForm && View.bReturnable && bMayReturn;
	SetShown(CouponImage, bReturn);
	SetShown(CouponText, bReturn && !BookTexture(TEXT("T_WB_Coupon")));
	ReturnButton->SetVisibility(bReturn ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// CREDIT HOLD across the spread; it slams in with the honk when the book opens on hold
	SetShown(CreditHoldStamp, Net.bCreditHold);
	SetShown(CreditHoldText, Net.bCreditHold);
	if (Net.bCreditHold && !bHonkedCreditHold)
	{
		bHonkedCreditHold = true;
		if (USoundBase* Honk = Cast<USoundBase>(TTMVitalsFx::LoadAudioAsset(TEXT("SFX_RejectedHonk"))))
		{
			UGameplayStatics::PlaySound2D(this, Honk, 0.7f);
		}
	}
	else if (!Net.bCreditHold)
	{
		bHonkedCreditHold = false;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Buttons: requests only (the server decides)

void UWishBookWidget::HandleOrderClicked()
{
	if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayer()); PC && PageIds.IsValidIndex(PageIndex))
	{
		PC->ServerWishBookAction(EWishBookAction::Order, PageIds[PageIndex]);
	}
}

void UWishBookWidget::HandleReturnClicked()
{
	if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayer()); PC && PageIds.IsValidIndex(PageIndex))
	{
		PC->ServerWishBookAction(EWishBookAction::Return, PageIds[PageIndex]);
	}
}

void UWishBookWidget::HandleCancelClicked()
{
	if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayer()))
	{
		PC->ServerWishBookAction(EWishBookAction::Cancel, NAME_None);
	}
}

void UWishBookWidget::HandlePrevClicked()
{
	ShowPage(PageIndex - 1, true);
}

void UWishBookWidget::HandleNextClicked()
{
	ShowPage(PageIndex + 1, true);
}

void UWishBookWidget::HandleCloseClicked()
{
	if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayer()))
	{
		PC->ShowWishBook(false);
	}
}
