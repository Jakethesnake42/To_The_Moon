// Copyright Epic Games, Inc. All Rights Reserved.

#include "Mission/DispatchConsole.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoItemComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "EVA/EvaTypes.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Payout/PayoutComponent.h"
#include "Vitals/CrewSpectate.h"
#include "ToTheMoonGameMode.h"
#include "CanvasItem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineFontServices.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "DispatchConsole"

namespace TTMDispatchConsoleLocal
{
	const TCHAR* const DispatchCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const DispatchCardBasePath = TEXT("/Game/Art/FirstPlayable/Textures/Dispatch/T_Dispatch_CardBase.T_Dispatch_CardBase");
	const TCHAR* const DispatchCardMaterialPath = TEXT("/Game/Art/FirstPlayable/Materials/M_DispatchCard.M_DispatchCard");
	/** The header face (Art/UI/Dispatch/import_dispatch_font.py): Roboto Bold, offline, 110 px per em, caps 78 px. */
	const TCHAR* const DispatchHeaderFontPath = TEXT("/Game/Art/FirstPlayable/Fonts/Font_Dispatch_Header.Font_Dispatch_Header");
	const FName DispatchParamCard(TEXT("Card"));
	const FName DispatchParamBrightness(TEXT("Brightness"));
	const FName DispatchParamBandBrightness(TEXT("BandBrightness"));
	const FName DispatchParamMask(TEXT("Mask"));

	/** The sockets without the art (UE cm, Art/FirstPlayable/import_report_Dispatch.txt): key Y 38 / 0 / -38. */
	constexpr float DispatchKeyY[ADispatchConsole::KeyCount] = { 38.0f, 0.0f, -38.0f };
	FTransform DispatchKeyFallback(int32 K)		{ return FTransform(FRotator(-15.0f, 0.0f, 0.0f), FVector(-27.0f, DispatchKeyY[K], 99.2f)); }
	FTransform DispatchUseFallback(int32 K)		{ return FTransform(FRotator(-15.0f, 0.0f, 0.0f), FVector(-2.1f, DispatchKeyY[K], 95.7f)); }
	FTransform DispatchCardFallback(int32 K)	{ return FTransform(FRotator(20.0f, 0.0f, 0.0f), FVector(-37.4f, DispatchKeyY[K], 120.1f)); }
	FTransform DispatchLampFallback(int32 K)	{ return FTransform(FRotator(20.0f, 0.0f, 0.0f), FVector(-44.9f, DispatchKeyY[K], 143.0f)); }
	const FTransform DispatchBellFallback(FVector(-20.0f, -75.5f, 92.0f));
	const FTransform DispatchTapeFallback(FVector(25.0f, 0.0f, 3.1f));
	const FTransform DispatchPlungerFallback(FVector(0.0f, 0.0f, 6.5f));

	/** Brief section 4 (Review 2): down 12 deg (about 6 cm at the cap, the wells are 13 deep) in 0.08 s, up in 0.12 s;
	 *  a client's nudge 0.5 cm (about 1 deg). */
	constexpr float DispatchKeyDownPitch = -12.0f;
	constexpr float DispatchKeyNudgePitch = -1.0f;
	constexpr float DispatchKeyDownDegPerSecond = 150.0f;
	constexpr float DispatchKeyUpDegPerSecond = 100.0f;
	constexpr double DispatchNudgeSeconds = 0.15;
	constexpr double DispatchFlipSeconds = 0.35;
	constexpr double DispatchPlungerSeconds = 0.15;
	constexpr float DispatchPlungerDipCm = 0.8f;
	constexpr float DispatchTickSeconds = 1.0f / 30.0f;

	/** Section 6.4: a client's bell once per player per 5 s; a host change settles for 1 s; the buzz at most every 0.3 s. */
	constexpr double DispatchBellRepeatSeconds = 5.0;
	constexpr double DispatchChangeSettleSeconds = 1.0;
	constexpr double DispatchBuzzRepeatSeconds = 0.3;
	/** The gate-open buzz at -6 dB. */
	constexpr float DispatchQuietBuzzVolume = 0.5f;

	/** Brightness (brief section 3), tuned by measuring the rendered greys (Tools/Tests/mission/dispatch_shots.sh):
	 *  selected 225-245, unselected 200-210, locked 160-180. */
	constexpr float DispatchBrightSelected = 2.1f;
	constexpr float DispatchBrightOther = 0.86f;
	constexpr float DispatchBrightLocked = 0.6f;
	/** Review 3 (S3-M1): the header band, the field band and the border keep their swatch in every state; only the paper
	 *  takes the state's brightness (the card mask: 1 paper, 0 bands). The unselected card's value. */
	constexpr float DispatchBrightBand = 0.86f;
	/** COMING SOON TO GATE 3: cap 1.8 cm (the brief's 2.0 does not fit the 30.4 cm box in Roboto even at 80 %). */
	constexpr float DispatchBannerCapCm = 1.8f;
	/** The selected card's Signal Blue border, just inside the card edge (Review 2, call 1). */
	constexpr float DispatchBorderCm = 0.6f;
	/** Roboto's cap height per em (1456 / 2048), for sizing the engine's runtime Roboto by cap height. */
	constexpr float DispatchRobotoCapPerEm = 0.711f;

#if !UE_BUILD_SHIPPING
	/** Tuning aid: "selected other locked" overrides the three brightness values (empty = the constants above). */
	TAutoConsoleVariable<FString> CVarDispatchBrightness(TEXT("ttm.DispatchBrightness"), TEXT(""),
		TEXT("Dispatch Console card brightness override for tuning: \"selected other locked\" (empty = built in)."));
#endif

	float DispatchBrightnessFor(bool bSelected, bool bLocked)
	{
		float Values[3] = { DispatchBrightSelected, DispatchBrightOther, DispatchBrightLocked };
#if !UE_BUILD_SHIPPING
		TArray<FString> Parts;
		CVarDispatchBrightness.GetValueOnGameThread().ParseIntoArrayWS(Parts);
		for (int32 Index = 0; Index < FMath::Min(3, Parts.Num()); ++Index)
		{
			Values[Index] = FCString::Atof(*Parts[Index]);
		}
#endif
		return bSelected ? Values[0] : (bLocked ? Values[2] : Values[1]);
	}

	/** The card: 720 x 800 px, 20 px per cm. */
	constexpr int32 DispatchCardW = 720;
	constexpr int32 DispatchCardH = 800;
	constexpr float DispatchPxPerCm = 20.0f;
	constexpr float DispatchTextLeftCm = 1.6f;
	constexpr float DispatchTextRightCm = 36.0f - 1.6f;
	constexpr float DispatchMinShrink = 0.8f;
	constexpr float DispatchIconCm = 2.4f;
	constexpr int32 DispatchAdviceLineChars = 30;

	FLinearColor DispatchSwatch(const TCHAR* Hex) { return FLinearColor(FColor::FromHex(Hex)); }
	const FLinearColor DispatchInk = DispatchSwatch(TEXT("1B1B1F"));
	const FLinearColor DispatchStarlight = DispatchSwatch(TEXT("FFF6D8"));
	const FLinearColor DispatchCream = DispatchSwatch(TEXT("F4EAD5"));
	const FLinearColor DispatchSlate = DispatchSwatch(TEXT("4A5266"));
	const FLinearColor DispatchTeal = DispatchSwatch(TEXT("1F7A8C"));
	const FLinearColor DispatchOrange = DispatchSwatch(TEXT("FF7A2F"));
	const FLinearColor DispatchRed = DispatchSwatch(TEXT("E63946"));
	const FLinearColor DispatchStationPanel = DispatchSwatch(TEXT("D9D4C7"));
	const FLinearColor DispatchRegolith = DispatchSwatch(TEXT("BFC0C9"));
	const FLinearColor DispatchGreen = DispatchSwatch(TEXT("2EC4B6"));
	const FLinearColor DispatchBlue = DispatchSwatch(TEXT("3A86FF"));

	float DispatchCm(float Cm) { return Cm * DispatchPxPerCm; }

	double DispatchNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	/** The company record counter for an unlock key (the catalogue's names); false for a key with no counter. */
	bool DispatchRecordValue(const FString& Key, const FCompanyRecord& Record, int32& OutValue)
	{
		if (Key == TEXT("RunsCompleted"))			{ OutValue = Record.RunsCompleted; return true; }
		if (Key == TEXT("PassengerRunsCompleted"))	{ OutValue = Record.PassengerRunsCompleted; return true; }
		if (Key == TEXT("FieldRunsCompleted"))		{ OutValue = Record.FieldRunsCompleted; return true; }
		if (Key == TEXT("ExemplaryStamps"))			{ OutValue = Record.ExemplaryStamps; return true; }
		if (Key == TEXT("PlatesWelded"))			{ OutValue = Record.PlatesWelded; return true; }
		if (Key == TEXT("SpacewalksCompleted"))		{ OutValue = Record.SpacewalksCompleted; return true; }
		if (Key == TEXT("RocksBusted"))				{ OutValue = Record.RocksBusted; return true; }
		if (Key == TEXT("RocksSaved"))				{ OutValue = Record.RocksSaved; return true; }
		return false;
	}

	/** "fly 1 run first", "fly 2 passenger runs first", "earn 1 EXEMPLARY stamp first". */
	FString DispatchGoal(const FString& Key, int32 Count)
	{
		const TCHAR* const S = Count == 1 ? TEXT("") : TEXT("s");
		if (Key == TEXT("RunsCompleted"))			return FString::Printf(TEXT("fly %d run%s first"), Count, S);
		if (Key == TEXT("PassengerRunsCompleted"))	return FString::Printf(TEXT("fly %d passenger run%s first"), Count, S);
		if (Key == TEXT("FieldRunsCompleted"))		return FString::Printf(TEXT("fly %d asteroid-field run%s first"), Count, S);
		if (Key == TEXT("ExemplaryStamps"))			return FString::Printf(TEXT("earn %d EXEMPLARY stamp%s first"), Count, S);
		if (Key == TEXT("PlatesWelded"))			return FString::Printf(TEXT("weld %d hull plate%s first"), Count, S);
		if (Key == TEXT("SpacewalksCompleted"))		return FString::Printf(TEXT("complete %d spacewalk%s first"), Count, S);
		if (Key == TEXT("RocksBusted"))				return FString::Printf(TEXT("bust %d rock%s first"), Count, S);
		if (Key == TEXT("RocksSaved"))				return FString::Printf(TEXT("save the ship from %d rock%s first"), Count, S);
		return TEXT("coming in a later season");
	}

	/** Advice on up to two lines of 30 characters: a line break in the data wins, else split at the last space. */
	TArray<FString> DispatchWrapAdvice(const FString& Advice)
	{
		TArray<FString> Lines;
		Advice.ParseIntoArray(Lines, TEXT("\n"), true);
		if (Lines.Num() == 1 && Lines[0].Len() > DispatchAdviceLineChars)
		{
			const FString All = Lines[0];
			int32 Split = INDEX_NONE;
			for (int32 Index = FMath::Min(DispatchAdviceLineChars, All.Len() - 1); Index > 0; --Index)
			{
				if (All[Index] == TEXT(' '))
				{
					Split = Index;
					break;
				}
			}
			if (Split != INDEX_NONE)
			{
				Lines = { All.Left(Split).TrimEnd(), All.Mid(Split + 1).TrimStart() };
			}
		}
		for (FString& Line : Lines)
		{
			Line.TrimStartAndEndInline();
		}
		if (Lines.Num() > 2)
		{
			Lines.SetNum(2);
		}
		return Lines;
	}

	// ---- Drawing (the card's row rule: left at 1.6 cm, centred in its box, shrink to 80 %, then "...") ----

	void DispatchDrawRect(UCanvas* Canvas, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Color);
		Tile.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Tile);
	}

	void DispatchDrawLine(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, float Thick, const FLinearColor& Color)
	{
		FCanvasLineItem Line(A, B);
		Line.SetColor(Color);
		Line.LineThickness = Thick;
		Canvas->DrawItem(Line);
	}

	void DispatchDrawTri(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
	{
		FCanvasUVTri Tri;
		Tri.V0_Pos = A; Tri.V1_Pos = B; Tri.V2_Pos = C;
		Tri.V0_Color = Color; Tri.V1_Color = Color; Tri.V2_Color = Color;
		Canvas->K2_DrawTriangle(nullptr, { Tri });
	}

	void DispatchDrawDisc(UCanvas* Canvas, const FVector2D& Centre, float Radius, const FLinearColor& Color)
	{
		FCanvasNGonItem Disc(Centre, FVector2D(Radius, Radius), 24, Color);
		Disc.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Disc);
	}

	/** The card's faces: the offline header font (null if it failed to load) and the engine's runtime Roboto. */
	struct FDispatchCardFonts
	{
		UFont* Header = nullptr;
		UFont* Runtime = nullptr;
	};

	/** Header: the offline face (native size when CapCm <= 0); Bold and Body: the runtime Roboto at the asked size. */
	enum class EDispatchFace : uint8 { Header, Bold, Body };

	/** The offline font's cap: the height of its H cell and the offset from the line top to the cap's top (px at 1x). */
	bool DispatchOfflineCap(const UFont* Font, float& OutCapPx, float& OutCapTopPx)
	{
		if (!Font || Font->FontCacheType != EFontCacheType::Offline)
		{
			return false;
		}
		const int32 Ch = static_cast<int32>(Font->RemapChar(TEXT('H')));
		if (!Font->Characters.IsValidIndex(Ch) || Font->Characters[Ch].VSize <= 0)
		{
			return false;
		}
		OutCapPx = static_cast<float>(Font->Characters[Ch].VSize);
		OutCapTopPx = static_cast<float>(Font->Characters[Ch].VerticalOffset);
		return true;
	}

	/** Text with its left edge (or centre) at X and its caps centred on Y, cap height CapCm, fitted to MaxW px: shrink
	 *  to 80 %, then "...". Ink alpha 1, no shadow; the edges blend over the face. */
	void DispatchDrawText(UCanvas* Canvas, const FDispatchCardFonts& Fonts, EDispatchFace Face, FString Text, float X, float Y, float CapCm, float MaxW,
		const FLinearColor& Color, bool bCentre = false)
	{
		if (!Canvas || Text.IsEmpty())
		{
			return;
		}
		const FLinearColor Solid(Color.R, Color.G, Color.B, 1.0f);
		float CapPx = 0.0f;
		float CapTopPx = 0.0f;
		if (Face == EDispatchFace::Header && DispatchOfflineCap(Fonts.Header, CapPx, CapTopPx))
		{
			// The offline face: 1x is its native size (crisp); smaller rows scale it down
			const float Wanted = CapCm > 0.0f ? DispatchCm(CapCm) / CapPx : 1.0f;
			float Scale = Wanted;
			float W = 0.0f;
			float H = 0.0f;
			Canvas->TextSize(Fonts.Header, Text, W, H, Scale, Scale);
			if (W > MaxW)
			{
				Scale = FMath::Max(Wanted * DispatchMinShrink, Scale * MaxW / FMath::Max(W, 1.0f));
				Canvas->TextSize(Fonts.Header, Text, W, H, Scale, Scale);
				while (W > MaxW && Text.Len() > 4)
				{
					Text = Text.LeftChop(Text.EndsWith(TEXT("...")) ? 4 : 1) + TEXT("...");
					Canvas->TextSize(Fonts.Header, Text, W, H, Scale, Scale);
				}
			}
			const FVector2D At(FMath::RoundToFloat(bCentre ? X - 0.5f * W : X), FMath::RoundToFloat(Y - (CapTopPx + 0.5f * CapPx) * Scale));
			FCanvasTextItem Item(At, FText::FromString(Text), Fonts.Header, Solid);
			Item.Scale = FVector2D(Scale, Scale);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
			return;
		}
		UFont* Font = Fonts.Runtime;
		if (!Font)
		{
			return;
		}
		const float CapWanted = DispatchCm(CapCm > 0.0f ? CapCm : 4.2f);
		const TSharedPtr<FSlateFontMeasure> Measure = FEngineFontServices::IsInitialized() ? FEngineFontServices::Get().GetFontMeasure() : nullptr;
		if (Font->FontCacheType == EFontCacheType::Runtime && Measure.IsValid())
		{
			// The runtime face is rasterised at the asked size (crisp at any size); Slate sizes are points at 96 dpi
			const FName Typeface = Face == EDispatchFace::Body ? FName(TEXT("Regular")) : FName(TEXT("Bold"));
			const float SizeWanted = CapWanted / DispatchRobotoCapPerEm * 0.75f;
			FSlateFontInfo Info(Font, SizeWanted, Typeface);
			FVector2D Measured = Measure->Measure(Text, Info);
			if (Measured.X > MaxW)
			{
				Info.Size = FMath::Max(SizeWanted * DispatchMinShrink, Info.Size * MaxW / FMath::Max(static_cast<float>(Measured.X), 1.0f));
				Measured = Measure->Measure(Text, Info);
				while (Measured.X > MaxW && Text.Len() > 4)
				{
					Text = Text.LeftChop(Text.EndsWith(TEXT("...")) ? 4 : 1) + TEXT("...");
					Measured = Measure->Measure(Text, Info);
				}
			}
			FCanvasTextItem Item(FVector2D::ZeroVector, FText::FromString(Text), Info, Solid);
			Item.Position = FVector2D(FMath::RoundToFloat(bCentre ? X - 0.5f * Measured.X : X), FMath::RoundToFloat(Y - 0.5f * Measured.Y));
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
			return;
		}
		// A legacy offline engine font: scaled (the line height is about 1.6 cap heights)
		const float FontPx = FMath::Max(1.0f, static_cast<float>(Font->GetMaxCharHeight()));
		const float Wanted = CapWanted * 1.6f / FontPx;
		float Scale = Wanted;
		float W = 0.0f;
		float H = 0.0f;
		Canvas->TextSize(Font, Text, W, H, Scale, Scale);
		if (W > MaxW)
		{
			Scale = FMath::Max(Wanted * DispatchMinShrink, Scale * MaxW / FMath::Max(W, 1.0f));
			Canvas->TextSize(Font, Text, W, H, Scale, Scale);
			while (W > MaxW && Text.Len() > 4)
			{
				Text = Text.LeftChop(Text.EndsWith(TEXT("...")) ? 4 : 1) + TEXT("...");
				Canvas->TextSize(Font, Text, W, H, Scale, Scale);
			}
		}
		FCanvasTextItem Item(FVector2D(bCentre ? X - 0.5f * W : X, Y - 0.5f * H), FText::FromString(Text), Font, Solid);
		Item.Scale = FVector2D(Scale, Scale);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}

	float DispatchMid(float TopCm, float BottomCm) { return DispatchCm(0.5f * (TopCm + BottomCm)); }

	/** The key's line icon (2.4 cm): a crate (FREIGHT), a seat (PASSENGERS), both (COMBO). */
	void DispatchDrawKindIcon(UCanvas* Canvas, int32 Key, float X, float YMid, const FLinearColor& Col)
	{
		const float S = DispatchCm(DispatchIconCm);
		const float Y = YMid - 0.5f * S;
		const float T = FMath::Max(3.0f, S / 14.0f);
		if (Key == 0 || Key == 2)
		{
			const float CS = Key == 2 ? S * 0.62f : S;
			const float CY = Y + S - CS;
			DispatchDrawLine(Canvas, FVector2D(X, CY), FVector2D(X + CS, CY), T, Col);
			DispatchDrawLine(Canvas, FVector2D(X + CS, CY), FVector2D(X + CS, CY + CS), T, Col);
			DispatchDrawLine(Canvas, FVector2D(X + CS, CY + CS), FVector2D(X, CY + CS), T, Col);
			DispatchDrawLine(Canvas, FVector2D(X, CY + CS), FVector2D(X, CY), T, Col);
			DispatchDrawLine(Canvas, FVector2D(X, CY), FVector2D(X + CS, CY + CS), T, Col);
			DispatchDrawLine(Canvas, FVector2D(X + CS, CY), FVector2D(X, CY + CS), T, Col);
		}
		if (Key == 1 || Key == 2)
		{
			const float SS = Key == 2 ? S * 0.7f : S;
			const float OX = Key == 2 ? X + S - SS : X;
			const float OY = Y + S - SS;
			DispatchDrawLine(Canvas, FVector2D(OX + SS * 0.25f, OY), FVector2D(OX + SS * 0.25f, OY + SS * 0.7f), T, Col);
			DispatchDrawLine(Canvas, FVector2D(OX + SS * 0.25f, OY + SS * 0.7f), FVector2D(OX + SS * 0.9f, OY + SS * 0.7f), T, Col);
			DispatchDrawLine(Canvas, FVector2D(OX + SS * 0.8f, OY + SS * 0.7f), FVector2D(OX + SS * 0.8f, OY + SS), T, Col);
			DispatchDrawLine(Canvas, FVector2D(OX + SS * 0.3f, OY + SS * 0.7f), FVector2D(OX + SS * 0.3f, OY + SS), T, Col);
		}
	}

	/** The crew icon: 1-4 little round heads (two rows of two for 3-4). */
	void DispatchDrawCrewIcon(UCanvas* Canvas, int32 Heads, float X, float YMid, const FLinearColor& Col)
	{
		const float S = DispatchCm(DispatchIconCm);
		const float R = S * (Heads <= 2 ? 0.2f : 0.14f);
		for (int32 Index = 0; Index < Heads; ++Index)
		{
			const int32 Row = Heads <= 2 ? 0 : Index / 2;
			const int32 Col0 = Heads <= 2 ? Index : Index % 2;
			const float CX = X + R * 1.3f + Col0 * (S - 2.6f * R);
			const float CY = YMid - 0.5f * S + (Heads <= 2 ? S * 0.35f : S * (0.2f + 0.5f * Row));
			DispatchDrawDisc(Canvas, FVector2D(CX, CY), R, Col);
			DispatchDrawRect(Canvas, CX - R * 1.2f, CY + R * 1.15f, R * 2.4f, R * 0.9f, Col);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The card view

FString FDispatchCardView::ContentKey() const
{
	return FString::Printf(TEXT("%s|%s|%s|%s|%s|%d|%s|%s|%d|%s"), *Word, *Name, *Aboard, *PayLine, *FString::Join(AdviceLines, TEXT("/")), CrewHeads,
		*FieldLine1, *FieldLine2, bLocked ? 1 : 0, *UnlockLine);
}

// ---------------------------------------------------------------------------------------------------------------
// Key target

ADispatchKeyTarget::ADispatchKeyTarget()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	PrimaryActorTick.bCanEverTick = false;

	// The key cap: 10 cm deep at the front of a 32 cm key, a little above it so the trace stops on it first
	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	SetRootComponent(UseZone);
	UseZone->SetBoxExtent(FVector(7.0f, 15.0f, 5.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetCanEverAffectNavigation(false);
}

void ADispatchKeyTarget::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ADispatchKeyTarget, Console, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ADispatchKeyTarget, KeyIndex, COND_InitialOnly);
}

void ADispatchKeyTarget::InitKey(ADispatchConsole* InConsole, int32 InKeyIndex)
{
	Console = InConsole;
	KeyIndex = InKeyIndex;
}

FText ADispatchKeyTarget::GetUsePrompt() const
{
	return FText::FromString(ADispatchConsole::KeyWord(KeyIndex));
}

FText ADispatchKeyTarget::GetUsePromptFor(const APlayerController* User) const
{
	return Console ? Console->GetKeyPrompt(KeyIndex, User) : GetUsePrompt();
}

bool ADispatchKeyTarget::CanUse(const APlayerController* User) const
{
	return Console != nullptr && UMissionDirectorComponent::Get(this) != nullptr;
}

void ADispatchKeyTarget::OnUseCompleted(APlayerController* User)
{
	if (Console)
	{
		Console->ServerPressKey(KeyIndex, User);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The console: statics

EMissionRunType ADispatchConsole::KeyRunType(int32 Index)
{
	return Index == 1 ? EMissionRunType::Passenger : (Index == 2 ? EMissionRunType::Mixed : EMissionRunType::Cargo);
}

const TCHAR* ADispatchConsole::KeyWord(int32 Index)
{
	return Index == 1 ? TEXT("PASSENGERS") : (Index == 2 ? TEXT("COMBO") : TEXT("FREIGHT"));
}

FString ADispatchConsole::KeyTitle(int32 Index)
{
	return Index == 1 ? TEXT("Passengers") : (Index == 2 ? TEXT("Combo") : TEXT("Freight"));
}

int32 ADispatchConsole::KeyIndexForRunType(EMissionRunType RunType)
{
	return RunType == EMissionRunType::Passenger ? 1 : (RunType == EMissionRunType::Mixed ? 2 : 0);
}

ADispatchConsole* ADispatchConsole::Find(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	TActorIterator<ADispatchConsole> It(World);
	return It ? *It : nullptr;
}

bool ADispatchConsole::PickSessionStartRunType(const UObject* WorldContextObject, EMissionRunType& OutRunType)
{
	ADispatchConsole* Console = Find(WorldContextObject);
	if (!Console)
	{
		return false;
	}
	// The templates straight from the game mode: the console's copy may not be filled yet (its BeginPlay order)
	const UWorld* World = Console->GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UCompanyComponent* Company = UCompanyComponent::Get(Console);
	const FCompanyRecord Record = Company ? Company->GetNetState().Company.Record : FCompanyRecord();
	for (int32 Index = KeyCount - 1; Index >= 0; --Index)
	{
		const EMissionRunType RunType = KeyRunType(Index);
		const UMissionTemplate* Template = GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr;
		FString Key;
		int32 Count = 0;
		UMissionTemplate::GetUnlock(Template, RunType, Key, Count);
		int32 Value = 0;
		const bool bOpen = Key.Equals(TEXT("None"), ESearchCase::IgnoreCase)
			|| (TTMDispatchConsoleLocal::DispatchRecordValue(Key, Record, Value) && Value >= FMath::Max(1, Count));
		if (bOpen || Index == 0)
		{
			OutRunType = RunType;
			UE_LOG(LogMission, Log, TEXT("[Dispatch] The session's first Hangar opens on %s (the newest key open: runs %d, passenger runs %d)."),
				KeyWord(Index), Record.RunsCompleted, Record.PassengerRunsCompleted);
			return true;
		}
	}
	return false;
}

int32 ADispatchConsole::ComputeBestPay(const UObject* WorldContextObject, EMissionRunType RunType, const UMissionTemplate* Template)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return 0;
	}
	const UMissionTemplate* Data = UMissionTemplate::OrDefaults(Template);
	const float Multiplier = UMissionTemplate::GetContractPayMultiplier(Template, RunType);
	int32 Pay = 0;
	int32 BestOversize = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
		if (!Item || !Item->bCountsOnManifest || !Item->CrateType || !Item->IsCarriedOnRun(RunType))
		{
			continue;
		}
		if (Item->CrateType->bIsLuggage)
		{
			continue;	// bags are not cargo: no pay line
		}
		const int32 LinePay = FMath::RoundToInt(Item->CrateType->DeliveryPay * Multiplier);
		if (Item->CrateType->bIsOversize)
		{
			// Stage 14d: a mixed run carries one of the level's oversize items (a roll): "up to" counts the best
			if (RunType == EMissionRunType::Mixed)
			{
				BestOversize = FMath::Max(BestOversize, LinePay);
			}
			continue;
		}
		Pay += LinePay;
	}
	Pay += BestOversize;
	if (RunType != EMissionRunType::Cargo)
	{
		const FPassengerRunTuning& Pax = Data->PassengerTuning;
		const int32 BaseFare = FMath::RoundToInt(Pax.Fare * Multiplier);
		Pay += Pax.Roster.Num() * FMath::RoundToInt(BaseFare * Pax.FareMultiplierFine);
	}
	return Pay;
}

// ---------------------------------------------------------------------------------------------------------------
// The console: any side

ADispatchConsole::ADispatchConsole()
{
	using namespace TTMDispatchConsoleLocal;

	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = DispatchTickSeconds;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cube(DispatchCubePath);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Stand-in: the 130 x 60 x 92 cabinet behind the pivot (the art replaces it)
	ConsoleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ConsoleMesh"));
	ConsoleMesh->SetupAttachment(Root);
	ConsoleMesh->SetStaticMesh(Cube.Get());
	ConsoleMesh->SetRelativeLocation(FVector(-30.0f, 0.0f, 46.0f));
	ConsoleMesh->SetRelativeScale3D(FVector(0.6f, 1.3f, 0.92f));
	ConsoleMesh->SetCanEverAffectNavigation(false);

	auto MakeMesh = [this](const FString& Name, USceneComponent* Parent, const FVector& Scale, const FVector& At) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Cube.Get());
		Mesh->SetRelativeLocation(At);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetCollisionProfileName(TEXT("NoCollision"));
		Mesh->SetCanEverAffectNavigation(false);
		return Mesh;
	};

	for (int32 K = 0; K < KeyCount; ++K)
	{
		USceneComponent* KeyPivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("KeyPivot_%d"), K));
		KeyPivot->SetupAttachment(Root);
		KeyPivot->SetRelativeTransform(DispatchKeyFallback(K));
		KeyPivots.Add(KeyPivot);
		KeyMeshes.Add(MakeMesh(FString::Printf(TEXT("Key_%d"), K), KeyPivot, FVector(0.3f, 0.32f, 0.08f), FVector(15.0f, 0.0f, 0.0f)));
		UStaticMeshComponent* Label = MakeMesh(FString::Printf(TEXT("KeyLabel_%d"), K), KeyPivot, FVector::OneVector, FVector::ZeroVector);
		Label->SetStaticMesh(nullptr);
		KeyLabels.Add(Label);
		UStaticMeshComponent* Tape = MakeMesh(FString::Printf(TEXT("Tape_%d"), K), KeyMeshes[K], FVector(0.06f, 1.2f, 0.2f), DispatchTapeFallback.GetLocation());
		Tape->SetVisibility(false);
		Tapes.Add(Tape);

		USceneComponent* CardPivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("CardPivot_%d"), K));
		CardPivot->SetupAttachment(Root);
		CardPivot->SetRelativeTransform(DispatchCardFallback(K));
		CardPivots.Add(CardPivot);
		CardFaces.Add(MakeMesh(FString::Printf(TEXT("CardFace_%d"), K), CardPivot, FVector(0.002f, 0.36f, 0.4f), FVector::ZeroVector));
		UStaticMeshComponent* Back = MakeMesh(FString::Printf(TEXT("CardBack_%d"), K), CardPivot, FVector::OneVector, FVector::ZeroVector);
		Back->SetStaticMesh(nullptr);
		CardBacks.Add(Back);

		Lamps.Add(MakeMesh(FString::Printf(TEXT("Lamp_%d"), K), Root, FVector(0.01f, 0.05f, 0.05f), DispatchLampFallback(K).GetLocation()));
	}

	BellMesh = MakeMesh(TEXT("Bell"), Root, FVector(0.15f, 0.15f, 0.07f), DispatchBellFallback.GetLocation());
	PlungerMesh = MakeMesh(TEXT("BellPlunger"), BellMesh, FVector::OneVector, DispatchPlungerFallback.GetLocation());
	PlungerMesh->SetStaticMesh(nullptr);

	KeyTemplates.SetNum(KeyCount);
}

void ADispatchConsole::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADispatchConsole, KeyTemplates);
}

void ADispatchConsole::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void ADispatchConsole::ApplyArt()
{
	using namespace TTMDispatchConsoleLocal;

	const bool bConsoleArt = [this]()
	{
		if (UStaticMesh* Art = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_Console")))
		{
			ConsoleMesh->SetStaticMesh(Art);
			ConsoleMesh->SetRelativeTransform(FTransform::Identity);
			return true;
		}
		return false;
	}();
	USceneComponent* SocketParent = bConsoleArt ? static_cast<USceneComponent*>(ConsoleMesh.Get()) : static_cast<USceneComponent*>(Root.Get());
	auto SocketName = [bConsoleArt](const TCHAR* Base, int32 K) { return bConsoleArt ? FName(*FString::Printf(TEXT("%s_%d"), Base, K)) : NAME_None; };

	static const TCHAR* const KeySuffix[KeyCount] = { TEXT("Freight"), TEXT("Passengers"), TEXT("Combo") };
	UStaticMesh* TapeArt = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_LockTape"));
	UStaticMesh* FaceArt = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_CardFace"));
	UStaticMesh* BackArt = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_CardBack"));
	LampOffMesh = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_Lamp_Off"));
	LampOnMesh = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_Lamp_On"));
	for (int32 K = 0; K < KeyCount; ++K)
	{
		TTMEva::AttachEvaArt(KeyPivots[K], SocketParent, SocketName(TEXT("Key"), K), DispatchKeyFallback(K));
		if (UStaticMesh* Key = TTMEva::LoadEvaArt(*FString::Printf(TEXT("SM_Dispatch_Key_%s"), KeySuffix[K])))
		{
			KeyMeshes[K]->SetStaticMesh(Key);
			KeyMeshes[K]->SetRelativeTransform(FTransform::Identity);
		}
		if (UStaticMesh* Label = TTMEva::LoadEvaArt(*FString::Printf(TEXT("SM_Dispatch_KeyLabel_%s"), KeySuffix[K])))
		{
			KeyLabels[K]->SetStaticMesh(Label);
			KeyLabels[K]->SetRelativeTransform(FTransform::Identity);
		}
		if (TapeArt)
		{
			Tapes[K]->SetStaticMesh(TapeArt);
			Tapes[K]->SetRelativeScale3D(FVector::OneVector);
			TTMEva::AttachEvaArt(Tapes[K], KeyMeshes[K], TEXT("Tape"), DispatchTapeFallback);
		}
		TTMEva::AttachEvaArt(CardPivots[K], SocketParent, SocketName(TEXT("Card"), K), DispatchCardFallback(K));
		if (FaceArt)
		{
			CardFaces[K]->SetStaticMesh(FaceArt);
			CardFaces[K]->SetRelativeTransform(FTransform::Identity);
		}
		if (BackArt)
		{
			CardBacks[K]->SetStaticMesh(BackArt);
			CardBacks[K]->SetRelativeTransform(FTransform::Identity);
		}
		if (LampOffMesh)
		{
			Lamps[K]->SetStaticMesh(LampOffMesh);
			Lamps[K]->SetRelativeScale3D(FVector::OneVector);
		}
		TTMEva::AttachEvaArt(Lamps[K], SocketParent, SocketName(TEXT("Lamp"), K), DispatchLampFallback(K));
	}
	if (UStaticMesh* Bell = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_Bell")))
	{
		BellMesh->SetStaticMesh(Bell);
		BellMesh->SetRelativeScale3D(FVector::OneVector);
	}
	TTMEva::AttachEvaArt(BellMesh, SocketParent, bConsoleArt ? FName(TEXT("Bell")) : NAME_None, DispatchBellFallback);
	if (UStaticMesh* Plunger = TTMEva::LoadEvaArt(TEXT("SM_Dispatch_BellPlunger")))
	{
		PlungerMesh->SetStaticMesh(Plunger);
		TTMEva::AttachEvaArt(PlungerMesh, BellMesh, TEXT("Plunger"), DispatchPlungerFallback);
	}
	PlungerRest = PlungerMesh->GetRelativeLocation();
}

void ADispatchConsole::BeginPlay()
{
	using namespace TTMDispatchConsoleLocal;

	ApplyArt();
	const int32 N = KeyCount;
	ShownKeyPitch.Init(0.0f, N);
	NudgeUntil.Init(-1.0, N);
	LampLit.Init(false, N);
	DrawnCardKey.Init(FString(), N);
	PendingCardKey.Init(FString(), N);
	DrawnSelected.Init(false, N);
	FlipStartTime.Init(-1.0, N);
	CardFlips.Init(0, N);
	ShownBrightness.Init(-1.0f, N);
	if (!ClunkSound) { ClunkSound = TTMEva::LoadEvaSfx(TEXT("SFX_DispatchKeyClunk")); }
	if (!BellSound) { BellSound = TTMEva::LoadEvaSfx(TEXT("SFX_DispatchBell")); }
	if (!BuzzSound) { BuzzSound = TTMEva::LoadEvaSfx(TEXT("SFX_DispatchBuzz")); }
	if (!FlipSound) { FlipSound = TTMEva::LoadEvaSfx(TEXT("SFX_FlipClack")); }

	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}
	// The keys' templates from the game mode's list (one per run type, as the director finds them)
	UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	KeyTemplates.SetNum(KeyCount);
	for (int32 K = 0; K < KeyCount; ++K)
	{
		KeyTemplates[K] = GameMode ? const_cast<UMissionTemplate*>(GameMode->FindMissionTemplate(KeyRunType(K))) : nullptr;
	}
	// The keys' Use targets, over each cap (Use_n)
	for (int32 K = 0; K < KeyCount; ++K)
	{
		const FName Socket(*FString::Printf(TEXT("Use_%d"), K));
		const FTransform At = ConsoleMesh->DoesSocketExist(Socket) ? ConsoleMesh->GetSocketTransform(Socket)
			: DispatchUseFallback(K) * GetActorTransform();
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADispatchKeyTarget* Target = World ? World->SpawnActor<ADispatchKeyTarget>(ADispatchKeyTarget::StaticClass(),
			FTransform(At.GetRotation(), At.GetLocation() + At.GetRotation().GetUpVector() * 2.0f), Params) : nullptr;
		if (Target)
		{
			Target->InitKey(this, K);
			KeyTargets.Add(Target);
		}
	}
	TArray<FString> Problems;
	for (int32 K = 0; K < KeyCount; ++K)
	{
		UMissionTemplate::CheckDispatchText(KeyTemplates[K], KeyRunType(K), Problems);
	}
	for (const FString& Problem : Problems)
	{
		UE_LOG(LogMission, Warning, TEXT("[Dispatch] Card text over its data rule: %s."), *Problem);
	}
	if (UCompanyComponent* Company = UCompanyComponent::Get(this))
	{
		Company->OnCompanyChanged.AddDynamic(this, &ADispatchConsole::HandleCompanyChanged);
		bCompanyBound = true;
		HandleCompanyChanged();
	}
	UE_LOG(LogMission, Log, TEXT("[Dispatch] Console %s ready: FREIGHT %s, PASSENGERS %s, COMBO %s."), *GetName(),
		*GetNameSafe(KeyTemplates[0]), *GetNameSafe(KeyTemplates[1]), *GetNameSafe(KeyTemplates[2]));
}

void ADispatchConsole::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bCompanyBound)
	{
		if (UCompanyComponent* Company = UCompanyComponent::Get(this))
		{
			Company->OnCompanyChanged.RemoveDynamic(this, &ADispatchConsole::HandleCompanyChanged);
		}
		bCompanyBound = false;
	}
	for (ADispatchKeyTarget* Target : KeyTargets)
	{
		if (IsValid(Target))
		{
			Target->Destroy();
		}
	}
	KeyTargets.Reset();
	Super::EndPlay(EndPlayReason);
}

const UMissionTemplate* ADispatchConsole::GetKeyTemplate(int32 Index) const
{
	return KeyTemplates.IsValidIndex(Index) ? KeyTemplates[Index].Get() : nullptr;
}

int32 ADispatchConsole::GetSelectedKey() const
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Director->GetPhaseState().PhaseSerial == 0)
	{
		return -1;
	}
	if (const UMissionTemplate* Selected = Director->GetSelectedTemplate())
	{
		for (int32 K = 0; K < KeyCount; ++K)
		{
			if (GetKeyTemplate(K) == Selected)
			{
				return K;
			}
		}
	}
	return KeyIndexForRunType(Director->GetPhaseState().RunType);
}

bool ADispatchConsole::IsTapeShown(int32 Index) const
{
	return Tapes.IsValidIndex(Index) && Tapes[Index] && Tapes[Index]->IsVisible();
}

bool ADispatchConsole::BuildCardView(int32 Index, FDispatchCardView& OutView) const
{
	using namespace TTMDispatchConsoleLocal;

	if (Index < 0 || Index >= KeyCount)
	{
		return false;
	}
	FDispatchCardView View;
	View.RunType = KeyRunType(Index);
	View.Template = GetKeyTemplate(Index);
	View.Word = KeyWord(Index);
	View.Name = UMissionTemplate::GetContractName(View.Template, View.RunType).ToString();
	View.Aboard = UMissionTemplate::GetAboardText(View.Template, View.RunType).ToString();
	if (CachedBestPay.Num() != KeyCount)
	{
		CachedBestPay.Init(0, KeyCount);
		CachedPayTemplate.Init(nullptr, KeyCount);
		bCachedPayValid.Init(false, KeyCount);
	}
	if (!bCachedPayValid[Index] || CachedPayTemplate[Index].Get() != View.Template)
	{
		CachedBestPay[Index] = ComputeBestPay(this, View.RunType, View.Template);
		CachedPayTemplate[Index] = View.Template;
		bCachedPayValid[Index] = true;
	}
	View.BestPay = CachedBestPay[Index];
	View.PayLine = FString::Printf(TEXT("Pays up to %s"), *FText::AsNumber(View.BestPay).ToString());
	View.AdviceLines = DispatchWrapAdvice(UMissionTemplate::GetCrewAdvice(View.Template, View.RunType).ToString());
	View.CrewHeads = UMissionTemplate::GetBestCrewSize(View.Template, View.RunType);

	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	const FCompanyRecord Record = Company ? Company->GetNetState().Company.Record : FCompanyRecord();

	// The field this run would have now (S1's rule on the company record, physics-netcode's KindForCompanyRecord)
	const UMissionTemplate* Data = UMissionTemplate::OrDefaults(View.Template);
	const EAsteroidFieldKind Kind = Data->AsteroidField.bEnabled
		? UAsteroidFieldComponent::KindForCompanyRecord(Record.RunsCompleted, Record.FieldRunsCompleted) : EAsteroidFieldKind::None;
	if (Kind == EAsteroidFieldKind::Full)
	{
		View.FieldKind = 2;
		View.HazardPay = Data->PayoutTuning.AsteroidHazardPay;
		View.FieldLine1 = TEXT("ASTEROID AREA");
	}
	else if (Kind == EAsteroidFieldKind::Light)
	{
		View.FieldKind = 1;
		View.HazardPay = Data->PayoutTuning.AsteroidHazardPayLight;
		View.FieldLine1 = TEXT("LIGHT ASTEROID AREA");
	}
	if (View.FieldKind > 0)
	{
		View.FieldLine2 = FString::Printf(TEXT("HAZARD PAY +%s"), *FText::AsNumber(View.HazardPay).ToString());
	}
	else
	{
		View.FieldLine1 = TEXT("CLEAR SKIES");
	}

	// The unlock (the catalogue's pattern; "None" is open)
	FString Key;
	int32 Count = 0;
	UMissionTemplate::GetUnlock(View.Template, View.RunType, Key, Count);
	if (!Key.Equals(TEXT("None"), ESearchCase::IgnoreCase))
	{
		const int32 Need = FMath::Max(1, Count);
		int32 Value = 0;
		const bool bKnown = DispatchRecordValue(Key, Record, Value);
		View.bLocked = !bKnown || Value < Need;
		if (View.bLocked)
		{
			const FString Goal = DispatchGoal(Key, Need);
			View.UnlockPrompt = Goal;
			View.UnlockLine = bKnown ? FString::Printf(TEXT("%s%s: %d/%d"), *Goal.Left(1).ToUpper(), *Goal.Mid(1), FMath::Min(Value, Need), Need)
				: FString::Printf(TEXT("%s%s"), *Goal.Left(1).ToUpper(), *Goal.Mid(1));
		}
	}
	View.bSelected = GetSelectedKey() == Index;
	OutView = MoveTemp(View);
	return true;
}

FText ADispatchConsole::GetKeyPrompt(int32 Index, const APlayerController* User) const
{
	FDispatchCardView View;
	if (!BuildCardView(Index, View))
	{
		return FText::GetEmpty();
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsInHangar())
	{
		return LOCTEXT("GateOpen", "The gate is open: next Hangar");
	}
	if (View.bLocked)
	{
		return FText::FromString(FString::Printf(TEXT("%s: %s"), *View.Word, *View.UnlockPrompt));
	}
	if (!UPayoutComponent::IsLocalPlayerTheHost(User))
	{
		return FText::FromString(FString::Printf(TEXT("Suggest %s to the host"), *View.Word));
	}
	return FText::FromString(View.bSelected ? FString::Printf(TEXT("%s: the next run"), *View.Word)
		: FString::Printf(TEXT("%s: pick this run"), *View.Word));
}

// ---------------------------------------------------------------------------------------------------------------
// The console: server

void ADispatchConsole::TellAll(const FString& Line) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UE_LOG(LogMission, Log, TEXT("[Dispatch] Notice to all: %s"), *Line);
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->ClientMessage(Line);
		}
	}
}

void ADispatchConsole::ServerPressKey(int32 Index, APlayerController* User)
{
	using namespace TTMDispatchConsoleLocal;

	FDispatchCardView View;
	if (!HasAuthority() || !BuildCardView(Index, View))
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = DispatchNow(World);
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const APlayerState* UserState = User ? User->PlayerState.Get() : nullptr;
	const FString UserName = UserState ? UserState->GetPlayerName() : FString(TEXT("?"));
	const FString UserKey = UserState ? UCrewLossSubsystem::GetPlayerKey(UserState) : UserName;
	auto Reply = [User](const FString& Line)
	{
		if (User)
		{
			User->ClientMessage(Line);
		}
	};
	auto Buzz = [this, Index, Now](EKeyFx Fx)
	{
		if (Now - LastBuzzTime >= DispatchBuzzRepeatSeconds)
		{
			LastBuzzTime = Now;
			MulticastKeyFx(static_cast<uint8>(Index), static_cast<uint8>(Fx));
		}
	};

	// The gate is open: the console is locked until the next Hangar
	if (!Director || !Director->IsInHangar())
	{
		Buzz(EKeyFx::BuzzQuiet);
		Reply(TEXT("[Mission] The gate is open: the Dispatch Console waits for the next Hangar."));
		UE_LOG(LogMission, Log, TEXT("[Dispatch] %s pressed %s: refused, the gate is open."), *UserName, *View.Word);
		return;
	}
	// A locked key: the buzz and what opens it
	if (View.bLocked)
	{
		Buzz(EKeyFx::Buzz);
		Reply(FString::Printf(TEXT("[Mission] %s is not open yet: %s."), *View.Word, *View.UnlockLine));
		UE_LOG(LogMission, Log, TEXT("[Dispatch] %s pressed %s: refused, locked (%s)."), *UserName, *View.Word, *View.UnlockLine);
		return;
	}
	// Not the host (the listen host's controller is the server's local one; solo, you): the "would like" bell
	if (!User || !User->IsLocalController())
	{
		if (const double* Last = LastBellTime.Find(UserKey); Last && Now - *Last < DispatchBellRepeatSeconds)
		{
			Reply(TEXT("[Mission] The host heard you: it's their call."));
			return;
		}
		LastBellTime.Add(UserKey, Now);
		MulticastKeyFx(static_cast<uint8>(Index), static_cast<uint8>(EKeyFx::Bell));
		TellAll(FString::Printf(TEXT("[Mission] %s would like: %s"), *UserName, *View.Word));
		return;
	}
	if (View.bSelected)
	{
		Reply(FString::Printf(TEXT("[Mission] %s is already the next run. Hold OPEN THE GATE to board."), *View.Word));
		return;
	}
	if (Now - LastChangeTime < DispatchChangeSettleSeconds)
	{
		Reply(TEXT("[Mission] One moment: the ground crew are still swapping the dock."));
		UE_LOG(LogMission, Log, TEXT("[Dispatch] %s pressed %s: refused, %.2f s after the last change (1 s to settle)."), *UserName, *View.Word,
			Now - LastChangeTime);
		return;
	}
	if (Director->ServerChangeRunTypeInHangar(View.RunType, View.Template, *FString::Printf(TEXT("the Dispatch Console, %s"), *UserName)))
	{
		LastChangeTime = Now;
		const UCompanyComponent* Company = UCompanyComponent::Get(this);
		const bool bSolo = !Company || Company->GetShopCrewCount() <= 1;
		TellAll(FString::Printf(TEXT("[Mission] Next run: %s (%s). %s"), *KeyTitle(Index), *View.Name,
			bSolo ? TEXT("Hold OPEN THE GATE to board.") : TEXT("Host: hold OPEN THE GATE.")));
		ForceNetUpdate();
	}
}

void ADispatchConsole::HandleCompanyChanged()
{
	if (!HasAuthority())
	{
		return;
	}
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	if (!Company)
	{
		return;
	}
	const FCompanyNetState& Net = Company->GetNetState();
	TArray<bool> Unlocked;
	for (int32 K = 0; K < KeyCount; ++K)
	{
		FDispatchCardView View;
		BuildCardView(K, View);
		Unlocked.Add(!View.bLocked);
	}
	const bool bSameCompany = SeenUnlocked.Num() == KeyCount && Net.Slot == SeenCompanySlot && Net.Company.CompanyName == SeenCompanyName;
	if (bSameCompany)
	{
		for (int32 K = 0; K < KeyCount; ++K)
		{
			if (Unlocked[K] && !SeenUnlocked[K])
			{
				// The Wish Book's NEW IN THE CATALOGUE, at the gate
				TellAll(FString::Printf(TEXT("[Company] NEW AT GATE 3: %s runs!"), K == 1 ? TEXT("passenger") : (K == 2 ? TEXT("combo") : TEXT("freight"))));
			}
		}
	}
	SeenUnlocked = MoveTemp(Unlocked);
	SeenCompanySlot = Net.Slot;
	SeenCompanyName = Net.Company.CompanyName;
}

void ADispatchConsole::MulticastKeyFx_Implementation(uint8 Index, uint8 Fx)
{
	using namespace TTMDispatchConsoleLocal;

	if (GetNetMode() == NM_DedicatedServer || Index >= KeyCount)
	{
		return;
	}
	const double Now = DispatchNow(GetWorld());
	const FVector At = KeyPivots.IsValidIndex(Index) ? KeyPivots[Index]->GetComponentLocation() : GetActorLocation();
	if (Fx == static_cast<uint8>(EKeyFx::Bell))
	{
		++BellCount;
		if (NudgeUntil.IsValidIndex(Index))
		{
			NudgeUntil[Index] = Now + DispatchNudgeSeconds;
		}
		PlungerDipUntil = Now + DispatchPlungerSeconds;
		if (BellSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, BellSound, BellMesh->GetComponentLocation());
		}
		return;
	}
	++BuzzCount;
	if (BuzzSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BuzzSound, At, Fx == static_cast<uint8>(EKeyFx::BuzzQuiet) ? DispatchQuietBuzzVolume : 1.0f);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The console: every machine (cosmetic)

void ADispatchConsole::EnsureCards()
{
	using namespace TTMDispatchConsoleLocal;

	if (CardTargets.Num() == KeyCount || !FApp::CanEverRender())
	{
		return;
	}
	if (!CardBaseTexture)
	{
		CardBaseTexture = Cast<UTexture2D>(StaticLoadObject(UTexture2D::StaticClass(), nullptr, DispatchCardBasePath, nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	if (!HeaderFont)
	{
		HeaderFont = Cast<UFont>(StaticLoadObject(UFont::StaticClass(), nullptr, DispatchHeaderFontPath, nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	UMaterialInterface* CardMaterial = Cast<UMaterialInterface>(StaticLoadObject(UMaterialInterface::StaticClass(), nullptr, DispatchCardMaterialPath,
		nullptr, LOAD_NoWarn | LOAD_Quiet));
	CardTargets.Reset();
	CardMasks.Reset();
	CardMaterials.Reset();
	for (int32 K = 0; K < KeyCount; ++K)
	{
		// RGBA16f: linear, no gamma on canvas writes (Docs/Gotchas.md, the radar scope)
		UTextureRenderTarget2D* Target = UKismetRenderingLibrary::CreateRenderTarget2D(this, DispatchCardW, DispatchCardH, RTF_RGBA16f,
			DispatchStarlight, false);
		UMaterialInterface* Slot = CardFaces[K]->GetMaterial(0);
		const bool bSlotIsCard = Slot && Slot->GetBaseMaterial() && Slot->GetBaseMaterial()->GetName().Contains(TEXT("DispatchCard"));
		UMaterialInstanceDynamic* MID = (bSlotIsCard || CardMaterial) ? CardFaces[K]->CreateDynamicMaterialInstance(0, bSlotIsCard ? Slot : CardMaterial) : nullptr;
		// The paper mask (R8, the card's size): 1 on the paper, 0 on the bands and the border, drawn with opaque rects in
		// the same pass as the card. Not the card target's alpha: text blended over a band writes its coverage there
		UTextureRenderTarget2D* Mask = UKismetRenderingLibrary::CreateRenderTarget2D(this, DispatchCardW, DispatchCardH, RTF_R8,
			FLinearColor::White, false);
		if (MID && Target)
		{
			MID->SetTextureParameterValue(DispatchParamCard, Target);
			if (Mask)
			{
				MID->SetTextureParameterValue(DispatchParamMask, Mask);
			}
			MID->SetScalarParameterValue(DispatchParamBandBrightness, DispatchBrightBand);
		}
		CardTargets.Add(Target);
		CardMasks.Add(Mask);
		CardMaterials.Add(MID);
	}
}

void ADispatchConsole::DrawCard(int32 Index, const FDispatchCardView& View)
{
	using namespace TTMDispatchConsoleLocal;

	EnsureCards();
	UTextureRenderTarget2D* Target = CardTargets.IsValidIndex(Index) ? CardTargets[Index].Get() : nullptr;
	if (!Target || !GEngine)
	{
		return;
	}
	UCanvas* Canvas = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Target, Canvas, Size, Context);
	if (!Canvas)
	{
		UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
		return;
	}
	// The run type in the offline header face at its native size; the rows in the engine's runtime Roboto, each drawn at
	// its own size: Bold for the contract name, the pay and the field band; Regular for the body, the COMING SOON banner
	// and the unlock line (the bold ones do not fit their boxes at 80 %)
	FDispatchCardFonts Fonts;
	Fonts.Header = HeaderFont;
	Fonts.Runtime = GEngine->GetMediumFont();
	const float W = static_cast<float>(DispatchCardW);
	const float Left = DispatchCm(DispatchTextLeftCm);
	const float TextW = DispatchCm(DispatchTextRightCm - DispatchTextLeftCm);

	// The base (the face, rules, the field band's frame, the footer); a locked card in Station Panel
	const FLinearColor Tint = View.bLocked
		? FLinearColor(DispatchStationPanel.R / DispatchStarlight.R, DispatchStationPanel.G / DispatchStarlight.G, DispatchStationPanel.B / DispatchStarlight.B, 1.0f)
		: FLinearColor::White;
	if (CardBaseTexture)
	{
		FCanvasTileItem Base(FVector2D::ZeroVector, CardBaseTexture->GetResource(), FVector2D(W, DispatchCardH), Tint);
		Base.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Base);
	}
	else
	{
		DispatchDrawRect(Canvas, 0.0f, 0.0f, W, DispatchCardH, DispatchStarlight * Tint);
	}
	const FLinearColor Face = DispatchStarlight * Tint;

	// Header band: the key's colour (cream on slate and teal, Ink on orange); locked Regolith with Ink
	const int32 K = Index;
	const FLinearColor Band = View.bLocked ? DispatchRegolith : (K == 0 ? DispatchSlate : (K == 1 ? DispatchTeal : DispatchOrange));
	const FLinearColor BandText = (View.bLocked || K == 2) ? DispatchInk : DispatchCream;
	DispatchDrawRect(Canvas, 0.0f, 0.0f, W, DispatchCm(7.0f) - 3.0f, Band);
	TArray<FBox2D> BandRects;		// the mask's band areas (px), the same rects as drawn
	BandRects.Add(FBox2D(FVector2D(0.0f, 0.0f), FVector2D(W, DispatchCm(7.0f) - 3.0f)));
	DispatchDrawText(Canvas, Fonts, EDispatchFace::Header, View.Word, Left, DispatchMid(0.0f, 7.0f), 0.0f, TextW, BandText);

	// Rows 1-3: the contract, what's aboard (with the key's icon), the pay
	DispatchDrawText(Canvas, Fonts, EDispatchFace::Bold, View.Name, Left, DispatchMid(7.5f, 12.0f), 2.2f, TextW, DispatchInk);
	DispatchDrawKindIcon(Canvas, K, Left, DispatchMid(12.5f, 16.5f), DispatchInk);
	const float AfterIcon = Left + DispatchCm(DispatchIconCm + 0.6f);
	DispatchDrawText(Canvas, Fonts, EDispatchFace::Body, View.Aboard, AfterIcon, DispatchMid(12.5f, 16.5f), 1.8f, DispatchCm(DispatchTextRightCm) - AfterIcon, DispatchInk);
	DispatchDrawText(Canvas, Fonts, EDispatchFace::Bold, View.PayLine, Left, DispatchMid(16.5f, 21.0f), 2.4f, TextW, DispatchInk);

	if (View.bLocked)
	{
		// The field band is hidden; COMING SOON TO GATE 3 on a cream banner, then the unlock line by a Signal Blue diamond
		DispatchDrawRect(Canvas, DispatchCm(0.6f) - 1.0f, DispatchCm(30.0f) - 1.0f, DispatchCm(34.8f) + 2.0f, DispatchCm(6.0f) + 2.0f, Face);
		const float BannerW = DispatchCm(32.0f);
		const float BannerH = DispatchCm(3.4f);
		const float BannerX = 0.5f * (W - BannerW);
		const float BannerY = DispatchCm(23.9f) - 0.5f * BannerH;
		DispatchDrawRect(Canvas, BannerX, BannerY, BannerW, BannerH, DispatchInk);
		DispatchDrawRect(Canvas, BannerX + 3.0f, BannerY + 3.0f, BannerW - 6.0f, BannerH - 6.0f, DispatchCream);
		DispatchDrawText(Canvas, Fonts, EDispatchFace::Body, TEXT("COMING SOON TO GATE 3"), 0.5f * W, DispatchCm(23.9f), DispatchBannerCapCm, BannerW - DispatchCm(1.6f), DispatchInk, true);
		const float DX = Left;
		const float DY = DispatchCm(27.7f);
		const float DS = DispatchCm(1.6f);
		DispatchDrawTri(Canvas, FVector2D(DX + DS * 0.5f, DY - DS * 0.5f), FVector2D(DX + DS, DY), FVector2D(DX, DY), DispatchBlue);
		DispatchDrawTri(Canvas, FVector2D(DX, DY), FVector2D(DX + DS, DY), FVector2D(DX + DS * 0.5f, DY + DS * 0.5f), DispatchBlue);
		const float AfterDiamond = Left + DispatchCm(2.2f);
		DispatchDrawText(Canvas, Fonts, EDispatchFace::Body, View.UnlockLine, AfterDiamond, DY, 1.8f, DispatchCm(DispatchTextRightCm) - AfterDiamond, DispatchInk);
	}
	else
	{
		// Rows 4-5: the crew advice with the crew icon
		const bool bTwo = View.AdviceLines.Num() >= 2;
		DispatchDrawCrewIcon(Canvas, View.CrewHeads, Left, bTwo ? DispatchCm(25.0f) : DispatchMid(21.0f, 25.0f), DispatchInk);
		for (int32 Line = 0; Line < View.AdviceLines.Num(); ++Line)
		{
			DispatchDrawText(Canvas, Fonts, EDispatchFace::Body, View.AdviceLines[Line], AfterIcon, Line == 0 ? DispatchMid(21.0f, 25.0f) : DispatchMid(25.0f, 29.0f), 1.8f,
				DispatchCm(DispatchTextRightCm) - AfterIcon, DispatchInk);
		}
		// The field band: Hazard Red with a cream triangle, or Station Panel with a Go Green check
		const float BX = DispatchCm(0.9f);
		const float BY = DispatchCm(30.3f);
		const float BW = DispatchCm(34.2f);
		const float BH = DispatchCm(5.4f);
		const float FieldMid = DispatchMid(30.0f, 36.0f);
		const float IconX = Left;
		const float IconS = DispatchCm(3.2f);
		const float AfterBandIcon = Left + DispatchCm(4.0f);
		const float BandTextW = DispatchCm(DispatchTextRightCm) - AfterBandIcon;
		if (View.FieldKind > 0)
		{
			DispatchDrawRect(Canvas, BX, BY, BW, BH, DispatchRed);
			BandRects.Add(FBox2D(FVector2D(BX, BY), FVector2D(BX + BW, BY + BH)));
			const FVector2D Top(IconX + IconS * 0.5f, FieldMid - IconS * 0.45f);
			const FVector2D Right(IconX + IconS, FieldMid + IconS * 0.42f);
			const FVector2D LeftPt(IconX, FieldMid + IconS * 0.42f);
			DispatchDrawLine(Canvas, Top, Right, 5.0f, DispatchCream);
			DispatchDrawLine(Canvas, Right, LeftPt, 5.0f, DispatchCream);
			DispatchDrawLine(Canvas, LeftPt, Top, 5.0f, DispatchCream);
			DispatchDrawLine(Canvas, FVector2D(Top.X, FieldMid - IconS * 0.15f), FVector2D(Top.X, FieldMid + IconS * 0.12f), 5.0f, DispatchCream);
			DispatchDrawDisc(Canvas, FVector2D(Top.X, FieldMid + IconS * 0.27f), 3.5f, DispatchCream);
			// Review 1, call 1: the area over HAZARD PAY on two lines, both bold, inside the band
			DispatchDrawText(Canvas, Fonts, EDispatchFace::Bold, View.FieldLine1, AfterBandIcon, DispatchCm(30.0f + 1.75f), 1.8f, BandTextW, DispatchCream);
			DispatchDrawText(Canvas, Fonts, EDispatchFace::Bold, View.FieldLine2, AfterBandIcon, DispatchCm(36.0f - 1.65f), 1.5f, BandTextW, DispatchCream);
		}
		else
		{
			DispatchDrawRect(Canvas, BX, BY, BW, BH, DispatchStationPanel);
			BandRects.Add(FBox2D(FVector2D(BX, BY), FVector2D(BX + BW, BY + BH)));
			DispatchDrawDisc(Canvas, FVector2D(IconX + IconS * 0.5f, FieldMid), IconS * 0.5f, DispatchGreen);
			DispatchDrawLine(Canvas, FVector2D(IconX + IconS * 0.25f, FieldMid + IconS * 0.02f), FVector2D(IconX + IconS * 0.44f, FieldMid + IconS * 0.22f),
				5.0f, DispatchInk);
			DispatchDrawLine(Canvas, FVector2D(IconX + IconS * 0.44f, FieldMid + IconS * 0.22f), FVector2D(IconX + IconS * 0.76f, FieldMid - IconS * 0.2f),
				5.0f, DispatchInk);
			DispatchDrawText(Canvas, Fonts, EDispatchFace::Bold, View.FieldLine1, AfterBandIcon, FieldMid, 1.8f, BandTextW, DispatchInk);
		}
	}

	// The chosen run's Signal Blue border, 0.6 cm just inside the card edge, over everything (Review 2, call 1)
	if (View.bSelected)
	{
		const float B = DispatchCm(DispatchBorderCm);
		const float H = static_cast<float>(DispatchCardH);
		DispatchDrawRect(Canvas, 0.0f, 0.0f, W, B, DispatchBlue);
		DispatchDrawRect(Canvas, 0.0f, H - B, W, B, DispatchBlue);
		DispatchDrawRect(Canvas, 0.0f, B, B, H - 2.0f * B, DispatchBlue);
		DispatchDrawRect(Canvas, W - B, B, B, H - 2.0f * B, DispatchBlue);
		BandRects.Add(FBox2D(FVector2D(0.0f, 0.0f), FVector2D(W, B)));
		BandRects.Add(FBox2D(FVector2D(0.0f, H - B), FVector2D(W, H)));
		BandRects.Add(FBox2D(FVector2D(0.0f, B), FVector2D(B, H - B)));
		BandRects.Add(FBox2D(FVector2D(W - B, B), FVector2D(W, H - B)));
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);

	// The paper mask: white paper, black bands and border (opaque rects only, so no edge carries a text's coverage)
	UTextureRenderTarget2D* Mask = CardMasks.IsValidIndex(Index) ? CardMasks[Index].Get() : nullptr;
	UCanvas* MaskCanvas = nullptr;
	FDrawToRenderTargetContext MaskContext;
	if (Mask)
	{
		UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Mask, MaskCanvas, Size, MaskContext);
		if (MaskCanvas)
		{
			DispatchDrawRect(MaskCanvas, 0.0f, 0.0f, W, static_cast<float>(DispatchCardH), FLinearColor::White);
			for (const FBox2D& R : BandRects)
			{
				DispatchDrawRect(MaskCanvas, R.Min.X, R.Min.Y, R.Max.X - R.Min.X, R.Max.Y - R.Min.Y, FLinearColor::Black);
			}
		}
		UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, MaskContext);
	}
}

void ADispatchConsole::Tick(float DeltaSeconds)
{
	using namespace TTMDispatchConsoleLocal;

	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || ShownKeyPitch.Num() != KeyCount)
	{
		return;	// a client before the game state arrives
	}
	const double Now = DispatchNow(GetWorld());
	const bool bInHangar = Director->IsInHangar();
	const int32 Selected = GetSelectedKey();

	// The chosen key's clunk, on a live change only (a late joiner's first look is silent)
	if (bSeeded && Selected >= 0 && SeenSelectedKey >= 0 && Selected != SeenSelectedKey)
	{
		++ClunkCount;
		if (ClunkSound && KeyPivots.IsValidIndex(Selected))
		{
			UGameplayStatics::PlaySoundAtLocation(this, ClunkSound, KeyPivots[Selected]->GetComponentLocation());
		}
	}
	SeenSelectedKey = Selected;
	bSeenInHangar = bInHangar;

	for (int32 Key = 0; Key < KeyCount; ++Key)
	{
		FDispatchCardView View;
		BuildCardView(Key, View);

		// The key: down when chosen, up otherwise; a client's press nudges it 0.5 cm
		const bool bNudge = Now < NudgeUntil[Key];
		const float Target = View.bSelected ? DispatchKeyDownPitch : (bNudge ? DispatchKeyNudgePitch : 0.0f);
		if (!bSeeded)
		{
			ShownKeyPitch[Key] = Target;
		}
		else
		{
			const float Rate = Target < ShownKeyPitch[Key] ? DispatchKeyDownDegPerSecond : DispatchKeyUpDegPerSecond;
			ShownKeyPitch[Key] = FMath::FInterpConstantTo(ShownKeyPitch[Key], Target, DeltaSeconds, Rate);
		}
		KeyPivots[Key]->SetRelativeRotation(FRotator(ShownKeyPitch[Key], 0.0f, 0.0f));

		// The lamp (Signal Blue on the chosen run) and the Gibby tape on a locked key
		if (LampLit[Key] != View.bSelected || !bSeeded)
		{
			LampLit[Key] = View.bSelected;
			if (UStaticMesh* LampArt = View.bSelected ? LampOnMesh.Get() : LampOffMesh.Get())
			{
				Lamps[Key]->SetStaticMesh(LampArt);
			}
		}
		Tapes[Key]->SetVisibility(View.bLocked);

		// The card: redrawn when its contents change, with one flip (a late joiner's first read is the end state); a
		// selection change only (the border) redraws it in place, with no flip
		const FString Content = View.ContentKey();
		if (!bSeeded)
		{
			DrawCard(Key, View);
			DrawnCardKey[Key] = Content;
			DrawnSelected[Key] = View.bSelected;
		}
		else if (FlipStartTime[Key] < 0.0 && Content != DrawnCardKey[Key])
		{
			FlipStartTime[Key] = Now;
			++CardFlips[Key];
			if (FlipSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, FlipSound, CardPivots[Key]->GetComponentLocation(), 0.8f, 0.94f + 0.06f * Key);
			}
		}
		if (FlipStartTime[Key] >= 0.0)
		{
			const float T = static_cast<float>((Now - FlipStartTime[Key]) / DispatchFlipSeconds);
			if (T >= 0.25f && Content != DrawnCardKey[Key])
			{
				// The new face goes in at 90 deg (edge on); the back shows on the way round
				DrawCard(Key, View);
				DrawnCardKey[Key] = Content;
				DrawnSelected[Key] = View.bSelected;
			}
			if (T >= 1.0f)
			{
				FlipStartTime[Key] = -1.0;
				CardPivots[Key]->SetRelativeRotation(FRotator::ZeroRotator);
			}
			else
			{
				CardPivots[Key]->SetRelativeRotation(FRotator(360.0f * T, 0.0f, 0.0f));
			}
		}
		else if (DrawnSelected[Key] != View.bSelected && Content == DrawnCardKey[Key])
		{
			DrawCard(Key, View);
			DrawnSelected[Key] = View.bSelected;
		}

		const float Brightness = DispatchBrightnessFor(View.bSelected, View.bLocked);
		if (CardMaterials.IsValidIndex(Key) && CardMaterials[Key] && !FMath::IsNearlyEqual(ShownBrightness[Key], Brightness))
		{
			CardMaterials[Key]->SetScalarParameterValue(DispatchParamBrightness, Brightness);
			ShownBrightness[Key] = Brightness;
		}
	}

	// The bell's plunger dips while it rings
	PlungerMesh->SetRelativeLocation(PlungerRest - FVector(0.0f, 0.0f, Now < PlungerDipUntil ? DispatchPlungerDipCm : 0.0f));
	bSeeded = true;
}

#undef LOCTEXT_NAMESPACE
