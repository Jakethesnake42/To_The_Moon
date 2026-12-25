// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WishBookWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UImage;
class UMaterialInstanceDynamic;
class UPanelWidget;
class UTextBlock;
class UWidget;
class UTexture2D;

/**
 *  R2: Gibby's Wish Book panel (Docs/RewardLoop_Plan.md "R2 build spec" 4-8; brief section 5 and its review 1). Local UI
 *  on the reader's machine, like the results screen: a 1600 x 1000 two-page spread (scaled down to fit), the item on the
 *  left, the order form or the requisition slip on the right, the bank tag, the tabs, the stamps. Every state is read
 *  from the replicated company and phase (TTMCatalogue::BuildItemView); the buttons send
 *  AToTheMoonPlayerController::ServerWishBookAction and the server decides. Textures from /Game/UI/WishBook by name, each
 *  with a drawn stand-in. Builds its own tree (no asset needed); a Blueprint subclass with its own tree keeps it.
 *  Esc, the Use key or CLOSE closes it; it closes itself when the gate opens.
 *  Layout (R2 editor round): the left-page copy and the order form are flowing vertical boxes (a two-line headline pushes
 *  the rest down), each in a scale box that shrinks the column if it would overrun the page; one-line fields (the order
 *  line, the slip's item and name) shrink to 70 % and then end in an ellipsis.
 */
UCLASS()
class TOTHEMOON_API UWishBookWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	UWishBookWidget(const FObjectInitializer& ObjectInitializer);

	/** Debug (WishBookOpen): stays open outside the Hangar instead of closing itself when the gate opens. */
	bool bDebugKeepOpen = false;

	/** Test hook (ttm.WishBookTest): turns to this item's page. */
	void ShowItemForTest(FName Id);

	/** Test hook: ORDER, RETURN, CANCEL, CLOSE, PREV, NEXT, or the tabs SHIP and CABIN (null if unknown). */
	UButton* GetButtonForTest(const FString& Which) const;

	/** Test hooks (R3): the open tab (0 SHIP, 1 CABIN) and the item on the open page. */
	int32 GetTabForTest() const;
	FName GetShownItemForTest() const;

	/** R3: the tab an item is listed under (0 SHIP for Kind ShipUpgrade, 1 CABIN for the rest). */
	static int32 GetTabForId(FName Id);

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:

	void BuildLayout();
	void Refresh();
	void ShowPage(int32 Index, bool bSound);

	UFUNCTION()
	void HandleOrderClicked();

	UFUNCTION()
	void HandleReturnClicked();

	UFUNCTION()
	void HandleCancelClicked();

	UFUNCTION()
	void HandlePrevClicked();

	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UFUNCTION()
	void HandleShipTabClicked();

	UFUNCTION()
	void HandleCabinTabClicked();

	/** R3: opens a tab (0 SHIP, 1 CABIN) on its first page; PageIds become that tab's items. */
	void SetTab(int32 Tab, bool bSound);

	// Builders: everything sits on the 1600 x 1000 canvas at the art's pixel positions
	UTextBlock* AddText(const FString& Text, FName Typeface, int32 Size, const FLinearColor& Color, const FVector2D& At, const FVector2D& Box = FVector2D::ZeroVector);
	UImage* AddImage(const TCHAR* TextureName, const FVector2D& At, const FVector2D& Size, const FLinearColor& StandIn);
	UBorder* AddBox(const FLinearColor& Color, const FVector2D& At, const FVector2D& Size);
	UButton* AddButton(const FString& Label, const FVector2D& At, const FVector2D& Size, UTextBlock*& OutLabel);
	void Place(UWidget* Widget, const FVector2D& At, const FVector2D& Size, bool bAutoSize = false);
	void SetShown(UWidget* Widget, bool bShow);

	// Flowing builders: not placed on the canvas
	UTextBlock* MakeText(const FString& Text, FName Typeface, int32 Size, const FLinearColor& Color, float WrapAt = 0.0f);
	UButton* MakeButton(const FString& Label, UTextBlock*& OutLabel);
	/** A one-line field: no wrap, clipped, an ellipsis when it still overruns its box. */
	void MakeOneLine(UTextBlock* Block);
	/** Puts a column on the canvas at At, Size.X wide, in a scale box that shrinks it to fit Size.Y. */
	void PlaceColumn(UPanelWidget* Column, const FVector2D& At, const FVector2D& Size, const TCHAR* Name);

	/** A one-line field at the largest size (Size down to 70 %) that fits Width; past that the ellipsis. */
	void SetFittedLine(UTextBlock* Block, const FString& Text, FName Typeface, int32 Size, float Width);

	/** The COMING SOON art: the whole illustration greyed (M_WB_Desaturate, else a _Grey copy, else a drawn wash). */
	void SetAdGrey(UTexture2D* Ad, const FString& AdName);

	/** The headline at the largest size (56 down to 70 %) that fits the page; then wrapped at 70 %. */
	void FitHeadline(const FString& Name);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Canvas;

	// The left page
	UPROPERTY(Transient) TObjectPtr<UBorder> BankTag;
	UPROPERTY(Transient) TObjectPtr<UBorder> BankTagInner;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BankLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BankAmount;
	/** T_Icon_Warn before the number in debt (null without the texture: a U+25B2 in the text instead). */
	UPROPERTY(Transient) TObjectPtr<UImage> BankWarnIcon;
	UPROPERTY(Transient) TObjectPtr<UImage> AdImage;
	/** Over the ad on COMING SOON without the desaturation material: a faint dimmed copy for the detail. */
	UPROPERTY(Transient) TObjectPtr<UImage> AdWash;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> AdGreyMaterial;
	UPROPERTY(Transient) TObjectPtr<UImage> PriceFlash;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PriceText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeadlineText;
	UPROPERTY(Transient) TObjectPtr<UBorder> HeadlineSwoosh;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PitchText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WhatText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FineText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ProgressText;
	UPROPERTY(Transient) TObjectPtr<UImage> SoldStamp;
	UPROPERTY(Transient) TObjectPtr<UImage> SoonBanner;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SoonBannerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LeftPageNo;

	// The right page: the order form
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FormTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FormLine;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FormPrice;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FormFitted;
	UPROPERTY(Transient) TObjectPtr<UButton> OrderButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrderLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrderNote;
	UPROPERTY(Transient) TObjectPtr<UBorder> NextBox;
	UPROPERTY(Transient) TObjectPtr<UImage> CouponImage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CouponText;
	UPROPERTY(Transient) TObjectPtr<UButton> ReturnButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ReturnLabel;

	// The right page: the requisition slip
	UPROPERTY(Transient) TObjectPtr<UImage> SlipImage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipNo;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipItem;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipAmount;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipRequested;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipCountdown;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipHint;
	UPROPERTY(Transient) TObjectPtr<UButton> CancelButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CancelLabel;

	// Across the spread
	UPROPERTY(Transient) TObjectPtr<UImage> CreditHoldStamp;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CreditHoldText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RightPageNo;
	UPROPERTY(Transient) TObjectPtr<UButton> PrevButton;
	UPROPERTY(Transient) TObjectPtr<UButton> NextButton;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;

	/** R3: the tab images (SHIP, CABIN, YOU) and the clear buttons over the live ones (SHIP, CABIN). */
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> TabImages;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> TabButtons;

	/** The whole book (InShop ids, table order), the open tab's pages and the one open. Page turns stay in the tab. */
	TArray<FName> AllPageIds;
	TArray<FName> PageIds;
	int32 PageIndex = 0;
	int32 TabIndex = 0;

	/** What the page was last built from (a change rebuilds it). */
	int32 ShownCompanySerial = -1;
	int32 ShownPage = -1;
	bool bShownInHangar = false;
	bool bShownPending = false;
	bool bHonkedCreditHold = false;
	int32 ShownPendingNo = 0;
};
