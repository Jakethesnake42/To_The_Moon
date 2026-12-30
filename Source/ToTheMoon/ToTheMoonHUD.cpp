// Copyright Epic Games, Inc. All Rights Reserved.

#include "ToTheMoonHUD.h"
#include "Vitals/CrewSpectate.h"
#include "Mission/MissionDirectorComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Refuel/RefuelComponent.h"
#include "Payout/PayoutComponent.h"
#include "Cargo/UseInteractable.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/GibbyGroundComponent.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PillboxGunFeedback.h"
#include "Flight/PillboxTurret.h"
#include "Flight/ShipNavComponent.h"
#include "Docking/DockingControlComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Flight/PilotSeat.h"
#include "ToTheMoonPlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "Flight/ShipPASubsystem.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/HoldVolume.h"
#include "EngineUtils.h"
#include "Repair/ShipRepairComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaDebug.h"
#include "EVA/EvaJobComponent.h"
#include "EVA/EvaSuitColours.h"
#include "EVA/EvaSuitComponent.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "Vitals/VitalsHud.h"
#include "Vitals/VitalsFx.h"
#include "EVA/OutsideStateComponent.h"
#include "EVA/EvaTypes.h"
#include "GameFramework/Character.h"
#include "Passengers/InFlightEventComponent.h"
#include "Passengers/TicketCheckComponent.h"
#include "Company/HangarGate.h"
#include "Company/UpgradeFit.h"
#include "Preflight/TieDownPoint.h"

namespace TTMMissionHUDHelpers
{
	FString FormatMissionClock(float Seconds)
	{
		const int32 TotalSeconds = FMath::Max(0, FMath::FloorToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), TotalSeconds / 60, TotalSeconds % 60);
	}

	/** Stage 14b: the Turnaround's dock clock ("dock 1:42", "dock SIGNED", "dock OVERTIME +0:12"), any side. */
	FString FormatTurnaroundDock(const UMissionDirectorComponent* Director, const UCargoDeliveryComponent* Delivery)
	{
		const FMissionPhaseState& State = Director->GetPhaseState();
		if ((Delivery && Delivery->GetReceipt().bFrozen) || State.bTimerStopped)
		{
			return TEXT("SIGNED");
		}
		if (State.bTimerExpired)
		{
			return FString::Printf(TEXT("OVERTIME +%s"), *FormatMissionClock(-Director->GetTimeLeftSeconds()));
		}
		return FormatMissionClock(Director->GetTimeLeftSeconds());
	}

	/** Stage 14b: the Turnaround's shore clock ("shore 3:12", "shore DONE", "shore OVER +0:20"), any side. */
	FString FormatTurnaroundShore(const UShoreLeaveComponent* Shore)
	{
		if (!Shore)
		{
			return TEXT("-");
		}
		const FShoreLeaveNetState& ShoreNet = Shore->GetShoreState();
		if (Shore->IsShoreHalfDone())
		{
			return TEXT("DONE");
		}
		if (!ShoreNet.bOwnClock)
		{
			return TEXT("-");
		}
		if (ShoreNet.bClockExpired)
		{
			return FString::Printf(TEXT("OVER +%s"), *FormatMissionClock(-Shore->GetShoreClockSecondsLeft()));
		}
		return FormatMissionClock(Shore->GetShoreClockSecondsLeft());
	}
}

/** The player-facing HUD style (Docs/ArtStyle.md colour bible): dark rounded panels, cream text, Hi-Vis key caps. */
namespace TTMHudDrawLocal
{
	FLinearColor HudInk(float Alpha = 1.0f)		{ FLinearColor C(FColor(0x1B, 0x1B, 0x1F)); C.A = Alpha; return C; }
	FLinearColor HudCream()						{ return FLinearColor(FColor(0xF4, 0xEA, 0xD5)); }
	FLinearColor HudHiVis()						{ return FLinearColor(FColor(0xFF, 0xC9, 0x3C)); }
	FLinearColor HudGoGreen()					{ return FLinearColor(FColor(0x2E, 0xC4, 0xB6)); }
	FLinearColor HudSignalBlue()				{ return FLinearColor(FColor(0x3A, 0x86, 0xFF)); }
	FLinearColor HudShuttleOrange()				{ return FLinearColor(FColor(0xFF, 0x7A, 0x2F)); }
	FLinearColor HudSlate()						{ return FLinearColor(FColor(0x4A, 0x52, 0x66)); }
	FLinearColor HudStarlight()					{ return FLinearColor(FColor(0xFF, 0xF6, 0xD8)); }
	/** Hazard Red: danger (F6a: a spacewalker adrift, the tether's last 12 %). */
	FLinearColor HudHazardRed()					{ return FLinearColor(FColor(0xE6, 0x39, 0x46)); }

	/** A piece of a line: text, a key drawn as a cap ("[E]" in the line), or a player's suit colour chip ("[#5]",
	 *  TTMSuitColours::ChipToken; F6d). */
	struct FHudSegment
	{
		FString Text;
		bool bKey = false;
		int32 Chip = INDEX_NONE;
	};

	/** "#5" (a bracket's inside) to a colour index, else -1. */
	int32 HudChipIndexOf(const FString& Inside)
	{
		return Inside.Len() == 2 && Inside[0] == TEXT('#') && FChar::IsDigit(Inside[1]) && TTMSuitColours::IsValidIndex(Inside[1] - TEXT('0'))
			? Inside[1] - TEXT('0') : INDEX_NONE;
	}

	void HudParseSegments(const FString& Line, TArray<FHudSegment>& Out)
	{
		Out.Reset();
		FString Pending;
		int32 Index = 0;
		while (Index < Line.Len())
		{
			const int32 Close = Line[Index] == TEXT('[') ? Line.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Index + 1) : INDEX_NONE;
			if (Close != INDEX_NONE && Close - Index - 1 >= 1 && Close - Index - 1 <= 24)
			{
				if (!Pending.IsEmpty())
				{
					Out.Add({ Pending, false });
					Pending.Reset();
				}
				const FString Inside = Line.Mid(Index + 1, Close - Index - 1);
				const int32 Chip = HudChipIndexOf(Inside);
				Out.Add({ Inside, Chip == INDEX_NONE, Chip });
				Index = Close + 1;
				continue;
			}
			Pending.AppendChar(Line[Index]);
			++Index;
		}
		if (!Pending.IsEmpty())
		{
			Out.Add({ Pending, false });
		}
	}

	/** Height of one line of text at Scale. */
	float HudLineHeight(UCanvas* Canvas, UFont* Font, float Scale)
	{
		float W = 0.0f;
		float H = 0.0f;
		Canvas->TextSize(Font, TEXT("Ag"), W, H, Scale, Scale);
		return H;
	}

	float HudTextWidth(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text)
	{
		float W = 0.0f;
		float H = 0.0f;
		Canvas->TextSize(Font, Text, W, H, Scale, Scale);
		return W;
	}

	/** A key cap's width (and the gap either side of it). */
	float HudKeyCapWidth(UCanvas* Canvas, UFont* Font, float Scale, float LineH, const FString& Key)
	{
		return FMath::Max(HudTextWidth(Canvas, Font, Scale, Key) + LineH * 0.6f, LineH * 1.05f);
	}

	/** A colour chip's side: the brief's 0.018 x screen height, never taller than the line. */
	float HudChipSize(UCanvas* Canvas, float LineH)
	{
		return FMath::Min(Canvas->ClipY * 0.018f, LineH * 0.9f);
	}

	float HudSegmentsWidth(UCanvas* Canvas, UFont* Font, float Scale, float LineH, const TArray<FHudSegment>& Segments)
	{
		float Width = 0.0f;
		for (const FHudSegment& Segment : Segments)
		{
			if (Segment.Chip != INDEX_NONE)
			{
				Width += HudChipSize(Canvas, LineH) + LineH * 0.15f;
				continue;
			}
			Width += Segment.bKey ? HudKeyCapWidth(Canvas, Font, Scale, LineH, Segment.Text) + LineH * 0.3f : HudTextWidth(Canvas, Font, Scale, Segment.Text);
		}
		return Width;
	}

	/** A filled rounded rectangle (one triangle fan, translucent). */
	void HudDrawRoundedRect(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, float Radius, const FLinearColor& Color)
	{
		Radius = FMath::Clamp(Radius, 0.0f, static_cast<float>(FMath::Min(Size.X, Size.Y)) * 0.5f);
		constexpr int32 StepsPerCorner = 5;
		const FVector2D Centres[4] = {
			FVector2D(Pos.X + Radius, Pos.Y + Radius),
			FVector2D(Pos.X + Size.X - Radius, Pos.Y + Radius),
			FVector2D(Pos.X + Size.X - Radius, Pos.Y + Size.Y - Radius),
			FVector2D(Pos.X + Radius, Pos.Y + Size.Y - Radius)
		};
		const float StartDeg[4] = { 180.0f, 270.0f, 0.0f, 90.0f };
		TArray<FVector2D> Outline;
		Outline.Reserve(4 * (StepsPerCorner + 1));
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			for (int32 Step = 0; Step <= StepsPerCorner; ++Step)
			{
				const float Rad = FMath::DegreesToRadians(StartDeg[Corner] + 90.0f * Step / StepsPerCorner);
				Outline.Add(Centres[Corner] + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * Radius);
			}
		}
		const FVector2D Middle = Pos + Size * 0.5f;
		TArray<FCanvasUVTri> Tris;
		Tris.Reserve(Outline.Num());
		for (int32 Index = 0; Index < Outline.Num(); ++Index)
		{
			FCanvasUVTri Tri;
			Tri.V0_Pos = Middle;
			Tri.V1_Pos = Outline[Index];
			Tri.V2_Pos = Outline[(Index + 1) % Outline.Num()];
			Tri.V0_Color = Color;
			Tri.V1_Color = Color;
			Tri.V2_Color = Color;
			Tris.Add(Tri);
		}
		FCanvasTriangleItem Item(Tris, GWhiteTexture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}

	void HudDrawText(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text, float X, float Y, const FLinearColor& Color, bool bShadow = true)
	{
		FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), Font, Color);
		Item.Scale = FVector2D(Scale, Scale);
		if (bShadow)
		{
			Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), FVector2D(1.0f, 1.0f) * FMath::Max(1.0f, Scale * 0.6f));
		}
		Canvas->DrawItem(Item);
	}

	/** One line with key caps, starting at X (top Y). */
	void HudDrawSegments(UCanvas* Canvas, UFont* Font, float Scale, float LineH, const TArray<FHudSegment>& Segments, float X, float Y, const FLinearColor& Color)
	{
		for (const FHudSegment& Segment : Segments)
		{
			if (Segment.Chip != INDEX_NONE)
			{
				// F6d: the player's colour chip, a rounded square in the body colour with a 2 px trim border (so a Jet Black
				// chip shows on the Ink panel). The name after it stays in the line's colour
				const float Size = HudChipSize(Canvas, LineH);
				const FVector2D ChipPos(X, Y + (LineH - Size) * 0.5f);
				const float Border = FMath::Max(1.0f, FMath::RoundToFloat(2.0f * Canvas->ClipY / 1080.0f));
				HudDrawRoundedRect(Canvas, ChipPos, FVector2D(Size, Size), Size * 0.25f, TTMSuitColours::GetTrimColor(Segment.Chip));
				HudDrawRoundedRect(Canvas, ChipPos + FVector2D(Border, Border), FVector2D(Size - Border * 2.0f, Size - Border * 2.0f),
					FMath::Max(0.0f, Size * 0.25f - Border), TTMSuitColours::GetBodyColor(Segment.Chip));
				X += Size + LineH * 0.15f;
				continue;
			}
			if (!Segment.bKey)
			{
				HudDrawText(Canvas, Font, Scale, Segment.Text, X, Y, Color);
				X += HudTextWidth(Canvas, Font, Scale, Segment.Text);
				continue;
			}
			// A Hi-Vis key cap with the key in Ink: "you can press this" (ArtStyle reserved colour)
			const float Gap = LineH * 0.15f;
			const float CapW = HudKeyCapWidth(Canvas, Font, Scale, LineH, Segment.Text);
			const FVector2D CapPos(X + Gap, Y - LineH * 0.06f);
			const FVector2D CapSize(CapW, LineH * 1.12f);
			HudDrawRoundedRect(Canvas, CapPos + FVector2D(0.0f, LineH * 0.08f), CapSize, LineH * 0.2f, HudInk(0.9f));
			HudDrawRoundedRect(Canvas, CapPos, CapSize, LineH * 0.2f, HudHiVis());
			const float KeyW = HudTextWidth(Canvas, Font, Scale, Segment.Text);
			HudDrawText(Canvas, Font, Scale, Segment.Text, CapPos.X + (CapW - KeyW) * 0.5f, Y, HudInk(), false);
			X += CapW + Gap * 2.0f;
		}
	}

	/** Splits Line into lines no wider than MaxWidth (at spaces). */
	void HudWrapLine(UCanvas* Canvas, UFont* Font, float Scale, const FString& Line, float MaxWidth, TArray<FString>& Out)
	{
		TArray<FString> Words;
		Line.ParseIntoArray(Words, TEXT(" "), true);
		FString Current;
		for (const FString& Word : Words)
		{
			const FString Candidate = Current.IsEmpty() ? Word : Current + TEXT(" ") + Word;
			if (!Current.IsEmpty() && HudTextWidth(Canvas, Font, Scale, Candidate) > MaxWidth)
			{
				Out.Add(Current);
				Current = Word;
			}
			else
			{
				Current = Candidate;
			}
		}
		if (!Current.IsEmpty())
		{
			Out.Add(Current);
		}
	}

	/** Width of a line with its key caps. */
	float HudKeyedLineWidth(UCanvas* Canvas, UFont* Font, float Scale, const FString& Line)
	{
		TArray<FHudSegment> Segments;
		HudParseSegments(Line, Segments);
		return HudSegmentsWidth(Canvas, Font, Scale, HudLineHeight(Canvas, Font, Scale), Segments);
	}

	/** The pilot panel's lines split at their field separators ("  |  " on the status line, "   " between key groups)
	 *  and packed into as few lines as fit MaxWidth; a field still too wide is word-wrapped. OutSource: which input line
	 *  each output line came from (for its colour). */
	void HudPackPilotLines(UCanvas* Canvas, UFont* Font, float Scale, const TArray<FString>& Lines, float MaxWidth,
		TArray<FString>& Out, TArray<int32>& OutSource)
	{
		for (int32 Source = 0; Source < Lines.Num(); ++Source)
		{
			const FString& Line = Lines[Source];
			const TCHAR* Sep = Line.Contains(TEXT("  |  ")) ? TEXT("  |  ") : TEXT("   ");
			TArray<FString> Parts;
			Line.ParseIntoArray(Parts, Sep, true);
			FString Current;
			auto Flush = [&]()
			{
				if (!Current.IsEmpty())
				{
					Out.Add(Current);
					OutSource.Add(Source);
					Current.Reset();
				}
			};
			for (FString& Part : Parts)
			{
				Part.TrimStartAndEndInline();
				if (Part.IsEmpty())
				{
					continue;
				}
				const FString Candidate = Current.IsEmpty() ? Part : Current + Sep + Part;
				if (HudKeyedLineWidth(Canvas, Font, Scale, Candidate) <= MaxWidth)
				{
					Current = Candidate;
					continue;
				}
				Flush();
				if (HudKeyedLineWidth(Canvas, Font, Scale, Part) <= MaxWidth)
				{
					Current = Part;
				}
				else
				{
					TArray<FString> Wrapped;
					HudWrapLine(Canvas, Font, Scale, Part, MaxWidth, Wrapped);
					for (const FString& Piece : Wrapped)
					{
						Out.Add(Piece);
						OutSource.Add(Source);
					}
				}
			}
			Flush();
		}
	}

	/** A centred panel of lines. bParseKeys: "[E]" becomes a key cap (the prompt, the Next step line and the pilot panel;
	 *  never notices, whose "[Ship]" tags are words). Progress >= 0 adds a bar under the text. bLeftAlign: X is the
	 *  panel's left edge and the lines are left-aligned (the seated pilot's panel). Returns the bottom. */
	float HudDrawPanel(UCanvas* Canvas, UFont* Font, float Scale, const TArray<FString>& Lines, const TArray<FLinearColor>& Colors,
		float CentreX, float TopY, float Progress = -1.0f, bool bObjectiveDiamond = false, bool bParseKeys = true, bool bLeftAlign = false,
		FBox2D* OutRect = nullptr)
	{
		if (Lines.Num() == 0)
		{
			return TopY;
		}
		const float LineH = HudLineHeight(Canvas, Font, Scale);
		const float Pad = LineH * 0.45f;
		const float LineStep = LineH * 1.3f;
		const float IconSpace = bObjectiveDiamond ? LineH * 0.9f : 0.0f;

		TArray<TArray<FHudSegment>> Parsed;
		TArray<float> Widths;
		float TextW = 0.0f;
		for (const FString& Line : Lines)
		{
			TArray<FHudSegment>& Segments = Parsed.AddDefaulted_GetRef();
			if (bParseKeys)
			{
				HudParseSegments(Line, Segments);
			}
			else
			{
				Segments.Add({ Line, false });
			}
			Widths.Add(HudSegmentsWidth(Canvas, Font, Scale, LineH, Segments));
			TextW = FMath::Max(TextW, Widths.Last());
		}
		const float BarH = Progress >= 0.0f ? LineH * 0.32f : 0.0f;
		const float BarGap = Progress >= 0.0f ? Pad * 0.7f : 0.0f;
		const FVector2D Size(TextW + IconSpace + Pad * 2.0f, LineStep * (Lines.Num() - 1) + LineH + Pad * 1.5f + BarGap + BarH);
		const FVector2D Pos(bLeftAlign ? CentreX : CentreX - Size.X * 0.5f, TopY);
		HudDrawRoundedRect(Canvas, Pos, Size, LineH * 0.4f, HudInk(0.82f));
		if (OutRect)
		{
			*OutRect = FBox2D(Pos, Pos + Size);
		}

		const float TextLeft = Pos.X + Pad + IconSpace;
		float Y = Pos.Y + Pad * 0.75f;
		if (bObjectiveDiamond)
		{
			// The objective marker: a Signal Blue diamond (ArtStyle: information, objectives)
			FCanvasNGonItem Diamond(FVector2D(Pos.X + Pad + IconSpace * 0.4f, Y + LineH * 0.5f), FVector2D(LineH * 0.3f, LineH * 0.3f), 4, HudSignalBlue());
			Canvas->DrawItem(Diamond);
		}
		for (int32 Index = 0; Index < Parsed.Num(); ++Index)
		{
			const FLinearColor Color = Colors.IsValidIndex(Index) ? Colors[Index] : HudCream();
			HudDrawSegments(Canvas, Font, Scale, LineH, Parsed[Index], bLeftAlign ? TextLeft : TextLeft + (TextW - Widths[Index]) * 0.5f, Y, Color);
			Y += LineStep;
		}
		if (Progress >= 0.0f)
		{
			const FVector2D BarPos(Pos.X + Pad, Pos.Y + Size.Y - Pad * 0.75f - BarH);
			const FVector2D BarSize(Size.X - Pad * 2.0f, BarH);
			HudDrawRoundedRect(Canvas, BarPos, BarSize, BarH * 0.5f, HudSlate());
			if (Progress > 0.0f)
			{
				HudDrawRoundedRect(Canvas, BarPos, FVector2D(FMath::Max(BarH, BarSize.X * FMath::Clamp(Progress, 0.0f, 1.0f)), BarH), BarH * 0.5f, HudGoGreen());
			}
		}
		return Pos.Y + Size.Y;
	}

	/** Stage 17 V5 (Docs/Art/Brief_Stage17V5_Vitals.md section 3): the vitals row as HudDrawPanel draws one line, with a
	 *  Hazard Red triangle in front of each alarmed section (never colour alone) and, once imported, its glyph in the text
	 *  colour (T_Icon_Vital_Air / _Cold / _Hurt, 16 px at 1080p). Returns the bottom. */
	float HudDrawVitalsRow(UCanvas* Canvas, UFont* Font, float Scale, const TArray<FCrewVitalsRowSection>& Sections, const FLinearColor& Color,
		float CentreX, float TopY, bool bRightEdge = false, bool bMeasureOnly = false, FVector2D* OutSize = nullptr)
	{
		if (Sections.Num() == 0)
		{
			return TopY;
		}
		const float LineH = HudLineHeight(Canvas, Font, Scale);
		const float Pad = LineH * 0.45f;
		const float Glyph = FMath::Max(LineH * 0.8f, 16.0f * Canvas->ClipY / 1080.0f);
		const float Gap = LineH * 0.25f;
		const FString Separator(TEXT("  |  "));
		const float SeparatorW = HudTextWidth(Canvas, Font, Scale, Separator);
		auto IconFor = [](ECrewVitalsRowIcon Icon) -> UTexture2D*
		{
			switch (Icon)
			{
			case ECrewVitalsRowIcon::Air:	return TTMVitalsFx::LoadHudTexture(TEXT("T_Icon_Vital_Air"));
			case ECrewVitalsRowIcon::Cold:	return TTMVitalsFx::LoadHudTexture(TEXT("T_Icon_Vital_Cold"));
			case ECrewVitalsRowIcon::Hurt:	return TTMVitalsFx::LoadHudTexture(TEXT("T_Icon_Vital_Hurt"));
			default:						return nullptr;
			}
		};
		TArray<float> TextWidths;
		TArray<UTexture2D*> Icons;
		float Width = 0.0f;
		for (int32 Index = 0; Index < Sections.Num(); ++Index)
		{
			const FCrewVitalsRowSection& Section = Sections[Index];
			UTexture2D* Icon = IconFor(Section.Icon);
			Icons.Add(Icon && Icon->GetResource() ? Icon : nullptr);
			TextWidths.Add(HudTextWidth(Canvas, Font, Scale, Section.Text));
			Width += TextWidths.Last() + (Section.bAlarm ? Glyph + Gap : 0.0f) + (Icons.Last() ? Glyph + Gap : 0.0f) + (Index > 0 ? SeparatorW : 0.0f);
			// LIVES pips (Lone Crew Policy): a gap, then one pip per life
			Width += Section.PipsTotal > 0 ? Gap + Section.PipsTotal * Glyph * 0.6f : 0.0f;
		}
		const FVector2D Size(Width + Pad * 2.0f, LineH + Pad * 1.5f);
		if (OutSize)
		{
			*OutSize = Size;
		}
		if (bMeasureOnly)
		{
			return TopY + Size.Y;
		}
		// bRightEdge: CentreX is the row's right edge (the seated gunner's bottom-right corner)
		const FVector2D Pos(bRightEdge ? CentreX - Size.X : CentreX - Size.X * 0.5f, TopY);
		HudDrawRoundedRect(Canvas, Pos, Size, LineH * 0.4f, HudInk(0.82f));
		float X = Pos.X + Pad;
		const float Y = Pos.Y + Pad * 0.75f;
		const float MidY = Y + LineH * 0.5f;
		for (int32 Index = 0; Index < Sections.Num(); ++Index)
		{
			const FCrewVitalsRowSection& Section = Sections[Index];
			if (Index > 0)
			{
				HudDrawText(Canvas, Font, Scale, Separator, X, Y, Color);
				X += SeparatorW;
			}
			if (Section.bAlarm)
			{
				FLinearColor Red = HudHazardRed();
				Red.A = FMath::Max(Color.A, 0.8f);
				TTMVitalsFx::DrawWarnTriangle(Canvas, FVector2D(X + Glyph * 0.5f, MidY), Glyph, Red);
				X += Glyph + Gap;
			}
			if (UTexture2D* Icon = Icons[Index])
			{
				FCanvasTileItem Tile(FVector2D(X, MidY - Glyph * 0.5f), Icon->GetResource(), FVector2D(Glyph, Glyph), Color);
				Tile.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Tile);
				X += Glyph + Gap;
			}
			HudDrawText(Canvas, Font, Scale, Section.Text, X, Y, Color);
			X += TextWidths[Index];
			if (Section.PipsTotal > 0)
			{
				// Filled for the lives left, faint for the ones used
				X += Gap;
				const float Pip = Glyph * 0.45f;
				for (int32 PipIndex = 0; PipIndex < Section.PipsTotal; ++PipIndex)
				{
					FLinearColor PipColor = Color;
					PipColor.A *= PipIndex < Section.PipsFilled ? 1.0f : 0.3f;
					HudDrawRoundedRect(Canvas, FVector2D(X + (Glyph * 0.6f - Pip) * 0.5f, MidY - Pip * 0.5f), FVector2D(Pip, Pip), Pip * 0.5f, PipColor);
					X += Glyph * 0.6f;
				}
			}
		}
		return Pos.Y + Size.Y;
	}

	/** The seated Rock-Buster gunner's vitals (Docs/Art/Pillbox_Brief.md, the band repeater spans the middle of the bottom):
	 *  the row's sections packed into as few rows as fit MaxW, each right-aligned at RightEdge, stacked up from BottomY;
	 *  smaller (not below MinScale) only if one section alone is still too wide. Returns the top. */
	float HudDrawVitalsCorner(UCanvas* Canvas, UFont* Font, float Scale, float MinScale, const TArray<FCrewVitalsRowSection>& Sections,
		const FLinearColor& Color, float RightEdge, float MaxW, float BottomY, FBox2D* OutRect = nullptr)
	{
		if (Sections.Num() == 0)
		{
			return BottomY;
		}
		auto Measure = [&](const TArray<FCrewVitalsRowSection>& Row, float InScale)
		{
			FVector2D Size;
			HudDrawVitalsRow(Canvas, Font, InScale, Row, Color, RightEdge, 0.0f, true, true, &Size);
			return Size;
		};
		float Widest = 0.0f;
		for (const FCrewVitalsRowSection& Section : Sections)
		{
			Widest = FMath::Max(Widest, static_cast<float>(Measure({ Section }, Scale).X));
		}
		if (Widest > MaxW && Widest > 0.0f)
		{
			Scale = FMath::Max(Scale * MaxW / Widest, MinScale);
		}
		TArray<TArray<FCrewVitalsRowSection>> Rows;
		for (const FCrewVitalsRowSection& Section : Sections)
		{
			if (Rows.Num() > 0)
			{
				TArray<FCrewVitalsRowSection> Candidate = Rows.Last();
				Candidate.Add(Section);
				if (Measure(Candidate, Scale).X <= MaxW)
				{
					Rows.Last() = MoveTemp(Candidate);
					continue;
				}
			}
			Rows.Add({ Section });
		}
		const float Gap = HudLineHeight(Canvas, Font, Scale) * 0.25f;
		float Total = 0.0f;
		for (const TArray<FCrewVitalsRowSection>& Row : Rows)
		{
			Total += static_cast<float>(Measure(Row, Scale).Y) + Gap;
		}
		const float Top = BottomY - (Total - Gap);
		float Y = Top;
		float WidestRow = 0.0f;
		for (const TArray<FCrewVitalsRowSection>& Row : Rows)
		{
			WidestRow = FMath::Max(WidestRow, static_cast<float>(Measure(Row, Scale).X));
			Y = HudDrawVitalsRow(Canvas, Font, Scale, Row, Color, RightEdge, Y, true) + Gap;
		}
		if (OutRect)
		{
			*OutRect = FBox2D(FVector2D(RightEdge - WidestRow, Top), FVector2D(RightEdge, BottomY));
		}
		return Top;
	}

	/** Stage 11 (Docs/Art/Brief_Stage11_Blowout.md 5d and Review 3 item 4): the pill over a floater, sized and faded by
	 *  distance (HudOutsidePill*). */
	constexpr float HudOutsidePillNearPx = 22.0f;		// pill height at 1080p up to the near distance
	constexpr float HudOutsidePillFarPx = 16.0f;		// ... shrinking linearly to this at the far distance, never smaller
	constexpr float HudOutsidePillNearCm = 600.0f;
	constexpr float HudOutsidePillFarCm = 1500.0f;
	constexpr float HudOutsidePillTextShare = 0.7f;		// the text's height in the pill
	constexpr float HudOutsidePillFadeCm = 800.0f;		// full opacity up to here, then HudOutsidePillFarAlpha
	constexpr float HudOutsidePillFarAlpha = 0.7f;
	constexpr float HudOutsidePillStackGapPx = 2.0f;	// at 1080p, between stacked pills

	/** The pill's height (px at this canvas) for a floater this far from the camera. */
	float HudOutsidePillHeight(const UCanvas* Canvas, float DistanceCm)
	{
		const float Alpha = FMath::Clamp((DistanceCm - HudOutsidePillNearCm) / (HudOutsidePillFarCm - HudOutsidePillNearCm), 0.0f, 1.0f);
		return FMath::Lerp(HudOutsidePillNearPx, HudOutsidePillFarPx, Alpha) * Canvas->ClipY / 1080.0f;
	}

	/** The pill's width for Text at Height (the layout of HudDrawOutsideMarker). */
	float HudOutsidePillWidth(UCanvas* Canvas, UFont* Font, float Height, const FString& Text, float& OutScale)
	{
		const float LineH = HudLineHeight(Canvas, Font, 1.0f);
		OutScale = LineH > 0.0f ? Height * HudOutsidePillTextShare / LineH : 1.0f;
		const float Pad = Height * 0.3f;
		const float Chip = Height * 0.5f;
		return Pad + Chip + Pad * 0.7f + HudTextWidth(Canvas, Font, OutScale, Text) + Pad;
	}

	/** The marker over a floater: an Ink pill, a chip on its left (a Hazard Red triangle, blinking, while the ring deflates,
	 *  always at full opacity; a Shuttle Orange square while the tug comes) and the text in Starlight ("PLOOM 0:41",
	 *  "PLOOM TUG 0:10"), Height tall with its top left at Pos; Opacity fades the pill, the text and the orange chip. */
	void HudDrawOutsideMarker(UCanvas* Canvas, UFont* Font, const FString& Text, const FVector2D& Pos, float Height, float Opacity, bool bTug, bool bChipOn)
	{
		float Scale = 1.0f;
		const FVector2D Size(HudOutsidePillWidth(Canvas, Font, Height, Text, Scale), Height);
		const float Pad = Height * 0.3f;
		const float Chip = Height * 0.5f;
		HudDrawRoundedRect(Canvas, Pos, Size, Size.Y * 0.5f, HudInk(0.88f * Opacity));
		const FVector2D ChipCentre(Pos.X + Pad + Chip * 0.5f, Pos.Y + Size.Y * 0.5f);
		if (bTug)
		{
			FLinearColor Orange = HudShuttleOrange();
			Orange.A = Opacity;
			HudDrawRoundedRect(Canvas, ChipCentre - FVector2D(Chip, Chip) * 0.5f, FVector2D(Chip, Chip), Chip * 0.12f, Orange);
		}
		else if (bChipOn)
		{
			FCanvasUVTri Tri;
			Tri.V0_Pos = ChipCentre + FVector2D(0.0f, -Chip * 0.5f);
			Tri.V1_Pos = ChipCentre + FVector2D(Chip * 0.55f, Chip * 0.45f);
			Tri.V2_Pos = ChipCentre + FVector2D(-Chip * 0.55f, Chip * 0.45f);
			Tri.V0_Color = HudHazardRed();
			Tri.V1_Color = HudHazardRed();
			Tri.V2_Color = HudHazardRed();
			FCanvasTriangleItem Item(TArray<FCanvasUVTri>{ Tri }, GWhiteTexture);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
		}
		FLinearColor TextColour = HudStarlight();
		TextColour.A = Opacity;
		const float TextH = HudLineHeight(Canvas, Font, Scale);
		HudDrawText(Canvas, Font, Scale, Text, Pos.X + Pad + Chip + Pad * 0.7f, Pos.Y + (Height - TextH) * 0.5f, TextColour, false);
	}

	/** Any side: names of the players whose pawn is outside the ship (the same test as the ground crew's shuttle: the
	 *  ship interior volume, or a hold volume). Empty when nobody is outside or there is no ship volume to ask. */
	TArray<FString> HudPlayersOutsideShip(const APlayerController* PC)
	{
		TArray<FString> Outside;
		UWorld* World = PC ? PC->GetWorld() : nullptr;
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		bool bKnown = false;
		TTMShipMotionBridge::IsPointInShip(PC, FVector::ZeroVector, bKnown);
		if (!GameState || !bKnown)
		{
			return Outside;
		}
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
			if (!Pawn)
			{
				continue;
			}
			const FVector Where = Pawn->GetActorLocation();
			bool bInside = TTMShipMotionBridge::IsPointInShip(PC, Where, bKnown);
			for (TActorIterator<AHoldVolume> It(World); It && !bInside; ++It)
			{
				bInside = It->ContainsPoint(Where);
			}
			if (!bInside)
			{
				// F6d: the colour chip before each name (the name itself stays in the panel's colour)
				Outside.Add(TTMSuitColours::ChipToken(PlayerState) + (Pawn == PC->GetPawn() ? FString(TEXT("you")) : PlayerState->GetPlayerName()));
			}
		}
		return Outside;
	}

	/** "cargo door, gyro and fuel hose". */
	FString HudJoinList(const TArray<FString>& Items)
	{
		if (Items.Num() <= 1)
		{
			return Items.Num() == 1 ? Items[0] : FString();
		}
		return FString::Join(TArrayView<const FString>(Items.GetData(), Items.Num() - 1), TEXT(", ")) + TEXT(" and ") + Items.Last();
	}
}

FString AToTheMoonHUD::BuildMissionLine(const UObject* WorldContextObject)
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Director)
	{
		return TEXT("Mission: no director (game state is not AToTheMoonGameState)");
	}

	const FMissionPhaseState& State = Director->GetPhaseState();
	const FString PhaseName = Director->GetPhaseNameForRun(State.Phase).ToString();
	const FString FeeText = FString::Printf(TEXT("Fees: %d"), Director->GetTotalFees());

	if (State.Phase == EMissionPhase::None)
	{
		return TEXT("Mission: none (MissionStart Cargo)");
	}

	const FString RunName = UMissionDirectorComponent::GetRunTypeDisplayName(State.RunType).ToString();

	if (!Director->IsMissionActive())
	{
		return FString::Printf(TEXT("%s run | %s | %s"), *RunName, *PhaseName, *FeeText);
	}

	FString TimeText;
	if (Director->IsTurnaround())
	{
		// Stage 14b: both halves' clocks ("dock 1:42 | shore 3:12"), from the replicated phase and shore states
		TimeText = FString::Printf(TEXT("dock %s | shore %s"),
			*TTMMissionHUDHelpers::FormatTurnaroundDock(Director, UCargoDeliveryComponent::Get(WorldContextObject)),
			*TTMMissionHUDHelpers::FormatTurnaroundShore(UShoreLeaveComponent::Get(WorldContextObject)));
	}
	else if (!Director->IsCurrentPhaseTimed())
	{
		TimeText = TEXT("untimed");
	}
	else if (State.bTimerExpired)
	{
		// Soft timer: the phase carries on, the fee has already been charged
		TimeText = FString::Printf(TEXT("OVERTIME +%s (late)"), *TTMMissionHUDHelpers::FormatMissionClock(-Director->GetTimeLeftSeconds()));
	}
	else
	{
		// Clamp at 0:00 until the server says the timer ran out (client clock is only approximately in sync)
		TimeText = FString::Printf(TEXT("%s left"), *TTMMissionHUDHelpers::FormatMissionClock(Director->GetTimeLeftSeconds()));
	}

	return FString::Printf(TEXT("%s run | Phase %d/%d: %s | %s | %s"),
		*RunName, State.PhaseIndex + 1, Director->GetActivePhases().Num(), *PhaseName, *TimeText, *FeeText);
}

FString AToTheMoonHUD::BuildManifestLine(const UObject* WorldContextObject)
{
	const UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(WorldContextObject);
	if (!ManifestComponent)
	{
		return FString();
	}

	const FCargoManifestState& Manifest = ManifestComponent->GetManifest();
	if (Manifest.Entries.Num() == 0)
	{
		return FString();
	}

	TArray<FString> NotAboard;
	TArray<FString> Lost;
	TArray<FString> Damaged;
	for (const FCargoManifestEntry& Entry : Manifest.Entries)
	{
		// Condition replicates on each crate's cargo item (stage 4b)
		const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (Item && Item->IsDamaged() && !Entry.bLost && !Entry.bForfeited)
		{
			Damaged.Add(Entry.ManifestId.ToString());
		}

		if (!Entry.bAboard)
		{
			NotAboard.Add(UCargoManifestComponent::GetEntryLabel(Entry));
		}
		else if (Entry.bLost)
		{
			Lost.Add(Entry.ManifestId.ToString());
		}
	}

	FString Line = FString::Printf(TEXT("Manifest %s%d/%d aboard"),
		Manifest.bClosed ? TEXT("(closed) ") : TEXT(""), Manifest.CountAboard(), Manifest.Entries.Num());

	if (NotAboard.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | %s: %s"), Manifest.bClosed ? TEXT("Forfeit") : TEXT("Left"), *FString::Join(NotAboard, TEXT(", ")));
	}
	else if (Lost.Num() == 0)
	{
		Line += TEXT(" | All aboard");
	}

	// Gone in flight (overboard, or left on the dock at lift-off)
	if (Lost.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | Lost: %s"), *FString::Join(Lost, TEXT(", ")));
	}

	// Dented on the way (stage 4b)
	if (Damaged.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | Damaged: %s"), *FString::Join(Damaged, TEXT(", ")));
	}

	return Line;
}

void AToTheMoonHUD::DrawHUD()
{
	Super::DrawHUD();

	DebugLinesTop = 24.0f;
	LastGunnerPanelRect = FBox2D(ForceInit);
	LastGunnerVitalsRect = FBox2D(ForceInit);
	LastCanvasSize = Canvas ? FVector2D(Canvas->ClipX, Canvas->ClipY) : FVector2D::ZeroVector;
	// Stage 17 V2.5: dead, the owner sees the deceased cam and the banner. V3.3: once spectating (no pawn), also the
	// shared HUD (Next step, Gibby's PA, notices), the watching line and the heckle markers; never the private HUD
	const bool bSpectator = TTMCrewSpectate::IsLocalSpectator(GetOwningPlayerController());
	if (Canvas && GEngine && (bSpectator || TTMVitalsView::IsOwnerDeceased(GetOwningPlayerController())))
	{
		if (!bSpectator)
		{
			TTMVitalsView::DrawDeceasedBanner(Canvas, GetTextScale());
		}
		else
		{
			// V5 editor round: the top stack first (Next step, Gibby's PA), the condolence card under it, the notice under that
			const float Gap = 0.012f * Canvas->ClipY;
			const float NextStepBottom = bShowNextStep ? DrawNextStep() : 0.0f;
			const float SubtitleTop = NextStepBottom > 0.0f ? NextStepBottom + Gap : 0.02f * Canvas->ClipY;
			const float SubtitleBottom = DrawPASubtitle(SubtitleTop);
			const float CardBottom = TTMVitalsView::DrawDeceasedBanner(Canvas, GetTextScale(), FMath::Max(SubtitleBottom + Gap, 0.06f * Canvas->ClipY));
			DrawNotice(FMath::Max(CardBottom, 0.2f * Canvas->ClipY) + Gap, 0.7f);
			TTMCrewSpectate::DrawHeckleMarkers(this, Canvas, GetTextScale());
			if (const UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(GetOwningPlayerController()))
			{
				Spectate->DrawSpectatorHud(Canvas, GetTextScale());
			}
		}
		TTMCrewSpectate::DrawCrewLostCard(this, Canvas, GetTextScale());
		return;
	}
	if (Canvas && GEngine)
	{
		// F6a helmet frame while suited: under everything else on the HUD
		UEvaSuitComponent::DrawHelmetFrame(Canvas, GetOwningPawn());
		// Stage 17 V5: the vitals screen edges (frost, tunnel, red pulse) over the frame and under the HUD text
		TTMVitalsFx::DrawEdges(GetOwningPlayerController(), Canvas, IsLocalPlayerSeatedPilot());

		// Player-facing, in every build (ArtStyle "HUD placement for the seated pilot"): the top stack (Next step, Gibby's
		// PA subtitle, and the notice while seated as pilot), the prompt and notice under the crosshair, and the seated
		// pilot's panel at the bottom left, clear of the scope, the course ball and the threat bar
		const float Gap = 0.012f * Canvas->ClipY;
		const float NextStepBottom = bShowNextStep ? DrawNextStep() : 0.0f;
		float StackBottom = NextStepBottom > 0.0f ? NextStepBottom : 0.0f;
		const float SubtitleTop = NextStepBottom > 0.0f ? NextStepBottom + Gap : 0.02f * Canvas->ClipY;
		const float SubtitleBottom = DrawPASubtitle(SubtitleTop);
		if (SubtitleBottom > SubtitleTop)
		{
			StackBottom = SubtitleBottom;
		}
		const bool bSeatedPilot = IsLocalPlayerSeatedPilot();
		const bool bPillboxGunner = bSeatedPilot && APillboxGunnerSeat::FindGunnerSeatOccupiedBy(GetOwningPawn()) != nullptr;
		// Pillbox P2: "SAVE!" just above the gunsight (the view's centre) for the gunner, fading (UPillboxGunFeedbackComponent);
		// everyone hears the sting and reads the cockpit bark in the PA subtitle
		if (bPillboxGunner)
		{
			const APillboxTurret* Turret = APillboxTurret::Get(this);
			const UPillboxGunFeedbackComponent* GunFx = Turret ? Turret->GetFeedback() : nullptr;
			const float SaveAlpha = GunFx ? GunFx->GetSaveCueAlpha() : 0.0f;
			LastSaveCueAlpha = SaveAlpha;
			if (SaveAlpha > 0.0f)
			{
				UFont* BigFont = GEngine->GetLargeFont();
				const float SaveScale = GetTextScale() * SaveCueTextScale;
				float TextW = 0.0f;
				float TextH = 0.0f;
				Canvas->TextSize(BigFont, TEXT("SAVE!"), TextW, TextH, SaveScale, SaveScale);
				FLinearColor SaveColour = TTMHudDrawLocal::HudHiVis();
				SaveColour.A = SaveAlpha;
				TTMHudDrawLocal::HudDrawText(Canvas, BigFont, SaveScale, TEXT("SAVE!"), Canvas->ClipX * 0.5f - TextW * 0.5f,
					Canvas->ClipY * SaveCueHeightShare - TextH, SaveColour);
			}
		}
		else
		{
			LastSaveCueAlpha = 0.0f;
		}
		float PromptBottom = DrawUsePrompt();
		// R3 editor round: carrying a cargo crate with the Quick-Ratchet fitted, how to let go so it straps itself
		// ("Look down and let go" from too high a hold); under the use prompt, in its style (local, from the crate's height)
		FText LatchHint;
		if (!bSeatedPilot && ATieDownPoint::GetLatchHintFor(GetOwningPawn(), LatchHint))
		{
			const float PromptTop = Canvas->ClipY * 0.55f;
			PromptBottom = TTMHudDrawLocal::HudDrawPanel(Canvas, GEngine->GetMediumFont(), GetTextScale(), { LatchHint.ToString() },
				{ TTMHudDrawLocal::HudCream() }, Canvas->ClipX * 0.5f, PromptBottom > PromptTop ? PromptBottom + Gap : PromptTop, -1.0f);
		}
		if (bSeatedPilot)
		{
			const float NoticeTop = (StackBottom > 0.0f ? StackBottom : 0.02f * Canvas->ClipY) + Gap;
			const float NoticeBottom = DrawNotice(NoticeTop, 0.6f);
			if (NoticeBottom > NoticeTop)
			{
				StackBottom = NoticeBottom;
			}
		}
		else
		{
			DrawNotice(PromptBottom + Gap, 0.7f);
		}
		DrawPilotPanel();

		// R3: "Fitted: Quick-Ratchet Tie-Downs" under the top stack for 4 s after a live fit (every machine)
		FString FitLine;
		if (const UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this); Fit && Fit->GetRecentFitLine(FitLine))
		{
			TTMHudDrawLocal::HudDrawPanel(Canvas, GEngine->GetMediumFont(), GetTextScale() * NextStepScaleFactor, { FitLine },
				{ TTMHudDrawLocal::HudGoGreen() }, Canvas->ClipX * 0.5f, (StackBottom > 0.0f ? StackBottom : 0.02f * Canvas->ClipY) + Gap, -1.0f, false, false);
		}

		// F5 held-tool strip, bottom centre: "Extinguisher 9.5 s", "Welder: cable 6/9 m" (amber near the end), "Tape 3/4"
		FString ToolLine;
		bool bToolAmber = false;
		if (!bSeatedPilot && !UTicketCheckComponent::IsPassCardShowing(this) && UShipRepairComponent::BuildHeldToolLine(GetOwningPawn(), ToolLine, bToolAmber))
		{
			TTMHudDrawLocal::HudDrawPanel(Canvas, GEngine->GetMediumFont(), GetTextScale(), { ToolLine },
				{ bToolAmber ? TTMHudDrawLocal::HudShuttleOrange() : TTMHudDrawLocal::HudCream() }, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.86f,
				-1.0f, false, false);
		}

		// Stage 8: the boarding pass close-up after you punch a ticket (2 s, bottom centre, clear of the prompt)
		if (!bSeatedPilot)
		{
			UTicketCheckComponent::DrawPassCard(Canvas, this, GetTextScale() / FMath::Max(0.01f, PromptScaleAt1080));
		}

		// F6a wrist strip while suited, above the tool strip: "TETHER 12/25 m  |  PUFFS 4/6  |  LOCKED" in Starlight, Hazard
		// Red in the line's last 12 % or adrift
		FString WristLine;
		bool bWristDanger = false;
		const bool bWristShown = !bSeatedPilot && !TTMVitalsView::IsOwnerDown(GetOwningPlayerController())
			&& UEvaSuitComponent::BuildWristStrip(GetOwningPawn(), WristLine, bWristDanger);
		// Stage 17 V1: the vitals row just above the wrist strip ("AIR 2:41  |  hold vented  |  COLD 55"), in its place when
		// there is no strip; red (blinking when low, solid at 0), dim while the suit has air and nothing drains
		{
			TArray<FCrewVitalsRowSection> VitalsSections;
			bool bVitalsRed = false;
			bool bVitalsDim = false;
			if (!UTicketCheckComponent::IsPassCardShowing(this)
				&& UCrewVitalsComponent::BuildVitalsRowSections(GetOwningPawn(), bSeatedPilot, VitalsSections, bVitalsRed, bVitalsDim))
			{
				FLinearColor VitalsColour = bVitalsRed ? TTMHudDrawLocal::HudHazardRed() : TTMHudDrawLocal::HudStarlight();
				if (bVitalsDim)
				{
					VitalsColour.A = 0.55f;
				}
				// V5: a Hazard Red triangle in front of each alarmed section, and the glyphs once imported
				if (bPillboxGunner)
				{
					// The seated Rock-Buster gunner: the dome's band repeater fills the middle of the bottom, so the row goes to
					// the bottom-right corner (within GunnerCornerWidthShare), wrapping upward
					TTMHudDrawLocal::HudDrawVitalsCorner(Canvas, GEngine->GetMediumFont(), GetTextScale() * PilotPanelScaleFactor, MinTextScale * 0.6f,
						VitalsSections, VitalsColour, Canvas->ClipX * (1.0f - GunnerCornerMarginShare),
						Canvas->ClipX * (GunnerCornerWidthShare - GunnerCornerMarginShare), Canvas->ClipY * 0.97f, &LastGunnerVitalsRect);
				}
				else
				{
					TTMHudDrawLocal::HudDrawVitalsRow(Canvas, GEngine->GetMediumFont(), GetTextScale(), VitalsSections, VitalsColour,
						Canvas->ClipX * 0.5f, Canvas->ClipY * (bWristShown ? 0.755f : 0.80f));
				}
			}
			// Debug (AirShow): the spaces drawn in the world, and the owner's vitals line above the row. Not for the seated
			// Rock-Buster gunner: both cross the middle of the lookout's view, where rocks come in (Docs/Art/Pillbox_Brief.md
			// "Review 1"); the vitals row and its alarms above still show
			if (!bPillboxGunner)
			{
				TTMShipAir::DrawAirShow(GetWorld());
			}
#if !UE_BUILD_SHIPPING
			const UCrewVitalsComponent* OwnVitals = UCrewVitalsComponent::Get(GetOwningPawn());
			if (TTMShipAir::AirShowEnabled() && OwnVitals && !bPillboxGunner)
			{
				TTMHudDrawLocal::HudDrawPanel(Canvas, GEngine->GetMediumFont(), GetTextScale(), { OwnVitals->DescribeForDebug() },
					{ TTMHudDrawLocal::HudCream() }, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.71f, -1.0f, false, false);
			}
#endif
		}
		if (bWristShown)
		{
			// F6d: your colour chip at the strip's left end
			WristLine = TTMSuitColours::ChipToken(PlayerOwner ? PlayerOwner->PlayerState.Get() : nullptr) + WristLine;
			// Keys parsed: F6b's "[RMB] let go" is a key cap (the strip's own text has no brackets)
			TTMHudDrawLocal::HudDrawPanel(Canvas, GEngine->GetMediumFont(), GetTextScale(), { WristLine },
				{ bWristDanger ? TTMHudDrawLocal::HudHazardRed() : TTMHudDrawLocal::HudStarlight() }, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.80f,
				-1.0f, false, true);
		}

		// F6e debug (ttm.Eva.JetDebug 1): the hold's anchor and the thrust vector
		TTMEvaDebug::DrawJetDebug(GetOwningPawn());

		// F6b: the floating tool marker over the job the held tool fits, within 1.5 m ("MALLET 2/5")
		FVector MarkerWorld;
		FText MarkerLabel;
		if (!bSeatedPilot && UEvaJobComponent::GetLocalToolMarker(PlayerOwner, MarkerWorld, MarkerLabel))
		{
			const FVector MarkerScreen = Project(MarkerWorld, false);
			if (MarkerScreen.Z > 0.0f)
			{
				TTMHudDrawLocal::HudDrawPanel(Canvas, GEngine->GetMediumFont(), GetTextScale(), { MarkerLabel.ToString() },
					{ TTMHudDrawLocal::HudHiVis() }, MarkerScreen.X, MarkerScreen.Y, -1.0f, false, false);
			}
		}

		// Stage 11 (art Review 3 item 4): one pill over every floater, "PLOOM 0:41" / "PLOOM TUG 0:10" (not over yourself:
		// your own ring is on your wrist strip), smaller and fainter with distance, the farther of two overlapping pills
		// moved up clear of the nearer
		if (const UWorld* World = GetWorld())
		{
			using namespace TTMHudDrawLocal;

			struct FHudOutsidePill
			{
				FString Text;
				FVector2D Pos;
				FVector2D Size;
				float Distance = 0.0f;
				bool bTug = false;
			};
			const AGameStateBase* GameState = World->GetGameState();
			const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
			const bool bChipOn = TTMEva::IsAdriftBlinkOn(ServerNow, AEvaAirlock::GetTuningFor(this));
			const APawn* Own = GetOwningPawn();
			const FVector Eye = PlayerOwner && PlayerOwner->PlayerCameraManager ? PlayerOwner->PlayerCameraManager->GetCameraLocation()
				: (Own ? Own->GetActorLocation() : FVector::ZeroVector);
			UFont* PillFont = GEngine->GetMediumFont();
			TArray<FHudOutsidePill> Pills;
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				const UOutsideStateComponent* Outside = (IsValid(*It) && *It != Own) ? UOutsideStateComponent::Get(*It) : nullptr;
				if (!Outside || !Outside->GetNetState().bFloatRing || !(Outside->IsAdrift() || Outside->IsTugCalled()) || Outside->IsHiddenByTug())
				{
					continue;
				}
				const FVector Anchor = Outside->GetMarkerAnchor();
				const FVector Screen = Project(Anchor, false);
				if (Screen.Z <= 0.0f)
				{
					continue;
				}
				FHudOutsidePill& Pill = Pills.AddDefaulted_GetRef();
				Pill.Text = Outside->BuildMarkerText();
				Pill.Distance = FVector::Dist(Eye, Anchor);
				Pill.bTug = Outside->IsTugCalled();
				float Scale = 1.0f;
				const float Height = HudOutsidePillHeight(Canvas, Pill.Distance);
				Pill.Size = FVector2D(HudOutsidePillWidth(Canvas, PillFont, Height, Pill.Text, Scale), Height);
				Pill.Pos = FVector2D(Screen.X - Pill.Size.X * 0.5f, Screen.Y - Pill.Size.Y);
			}
			// Nearest first; each farther pill moves up by its height plus the gap until it overlaps none placed before it
			Pills.Sort([](const FHudOutsidePill& A, const FHudOutsidePill& B) { return A.Distance < B.Distance; });
			const float PillGap = HudOutsidePillStackGapPx * Canvas->ClipY / 1080.0f;
			for (int32 Index = 1; Index < Pills.Num(); ++Index)
			{
				FHudOutsidePill& Pill = Pills[Index];
				for (int32 Guard = 0; Guard < Pills.Num(); ++Guard)
				{
					bool bOverlap = false;
					for (int32 Placed = 0; Placed < Index && !bOverlap; ++Placed)
					{
						const FHudOutsidePill& Other = Pills[Placed];
						bOverlap = Pill.Pos.X < Other.Pos.X + Other.Size.X && Other.Pos.X < Pill.Pos.X + Pill.Size.X
							&& Pill.Pos.Y < Other.Pos.Y + Other.Size.Y && Other.Pos.Y < Pill.Pos.Y + Pill.Size.Y;
					}
					if (!bOverlap)
					{
						break;
					}
					Pill.Pos.Y -= Pill.Size.Y + PillGap;
				}
			}
			for (const FHudOutsidePill& Pill : Pills)
			{
				HudDrawOutsideMarker(Canvas, PillFont, Pill.Text, Pill.Pos, Pill.Size.Y,
					Pill.Distance > HudOutsidePillFadeCm ? HudOutsidePillFarAlpha : 1.0f, Pill.bTug, bChipOn);
			}
		}
		DebugLinesTop = FMath::Max(DebugLinesTop, StackBottom + 8.0f);

		// Stage 17 V3.4: the heckle markers ("Kit says: look!") for everyone
		TTMCrewSpectate::DrawHeckleMarkers(this, Canvas, GetTextScale());

		// Stage 17 V2.3: the owner's dark screen while blacked out, or the label on an aimed limp crewmate (drawn last)
		TTMVitalsView::DrawVitalsOverlay(GetOwningPlayerController(), Canvas, GetTextScale());

		// Stage 17 V3.8: the CREW LOST card (a late joiner sees it too)
		TTMCrewSpectate::DrawCrewLostCard(this, Canvas, GetTextScale());
	}

#if !UE_BUILD_SHIPPING
	// Debug mission line: compiled out of Shipping builds. Not for the seated Rock-Buster gunner: the whole stack (Mission,
	// Manifest, Checks, Arriving, Nav, Field, Hull, Repair, Lever...) crosses the dome view where rocks come in
	// (Docs/Art/Pillbox_Brief.md "Review 2"); the objective panel, the ROCK-BUSTER panel and the vitals row still show
	if (!bShowMissionLine || !Canvas || !GEngine || APillboxGunnerSeat::FindGunnerSeatOccupiedBy(GetOwningPawn()) != nullptr)
	{
		return;
	}

	const FString Line = BuildMissionLine(this);

	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const bool bLate = Director && Director->IsMissionActive() && Director->GetPhaseState().bTimerExpired;

	UFont* Font = GEngine->GetMediumFont();
	const float X = 24.0f;
	const float Y = DebugLinesTop;

	// Drop shadow, then the line (amber when the phase is running late)
	DrawText(Line, FLinearColor::Black, X + 1.0f, Y + 1.0f, Font);
	DrawText(Line, bLate ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, Y, Font);

	// Manifest line under it (amber while crates are forfeited)
	const FString ManifestLine = BuildManifestLine(this);
	if (!ManifestLine.IsEmpty())
	{
		const UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(this);
		const bool bClosedShort = ManifestComponent && ManifestComponent->GetManifest().bClosed
			&& ManifestComponent->GetManifest().CountAboard() < ManifestComponent->GetManifest().Entries.Num();

		const float ManifestY = Y + 24.0f;
		DrawText(ManifestLine, FLinearColor::Black, X + 1.0f, ManifestY + 1.0f, Font);
		DrawText(ManifestLine, bClosedShort ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, ManifestY, Font);
	}

	// Checklist line during Pre-flight Checks and Launch (signatures only, never truth); results line after Launch
	float NextY = Y + (ManifestLine.IsEmpty() ? 24.0f : 48.0f);

	// Passenger line (stage 7): boarding, closed (amber when someone was left behind or luggage lost), then the cabin
	bool bPassengersAmber = false;
	const FString PassengerLine = UPassengerManifestComponent::BuildPassengerLine(this, bPassengersAmber);
	if (!PassengerLine.IsEmpty())
	{
		DrawText(PassengerLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(PassengerLine, bPassengersAmber ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;

		// Moods (stage 12): "Moods: Ploom Happy 84 | Vandersnoot Upset 31 (wants: Drink)"
		const FString MoodLine = UPassengerManifestComponent::BuildMoodLine(this);
		if (!MoodLine.IsEmpty())
		{
			DrawText(MoodLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(MoodLine, FLinearColor::White, X, NextY, Font);
			NextY += 24.0f;
		}

		// Stage 13: shore leave (free time, who is ashore where, aboard count)
		const FString ShoreLine = UShoreLeaveComponent::BuildShoreLine(this);
		if (!ShoreLine.IsEmpty())
		{
			DrawText(ShoreLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(ShoreLine, FLinearColor::White, X, NextY, Font);
			NextY += 24.0f;
		}
	}
	const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	if (Phase == EMissionPhase::PreflightChecks || Phase == EMissionPhase::Launch)
	{
		const FString ChecklistLine = UPreflightChecklistComponent::BuildChecklistLine(this);
		if (!ChecklistLine.IsEmpty())
		{
			const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
			const bool bAllSigned = Checklist && Checklist->AreAllSigned();
			DrawText(ChecklistLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(ChecklistLine, bAllSigned ? FLinearColor(0.3f, 1.0f, 0.4f) : FLinearColor::White, X, NextY, Font);
			NextY += 24.0f;
		}

		// "Launch T+4 s of 12 s" while the shake runs
		const FString LaunchLine = ULaunchSequenceComponent::BuildLaunchLine(this);
		if (!LaunchLine.IsEmpty())
		{
			DrawText(LaunchLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(LaunchLine, FLinearColor(1.0f, 0.55f, 0.1f), X, NextY, Font);
			NextY += 24.0f;
		}
	}
	else if (static_cast<uint8>(Phase) > static_cast<uint8>(EMissionPhase::Launch))
	{
		const FString ResultsLine = UPreflightChecklistComponent::BuildResultsLine(this);
		if (!ResultsLine.IsEmpty())
		{
			DrawText(ResultsLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
			DrawText(ResultsLine, FLinearColor::White, X, NextY, Font);
			NextY += 24.0f;
		}
	}

	// "Arriving at Gibby's Orbital Depot in 0:31" / "Docking T+3 s of 12 s" (amber) / "Docked at ..." (stage 4a)
	const FString ArrivalLine = UArrivalSequenceComponent::BuildArrivalLine(this);
	if (!ArrivalLine.IsEmpty())
	{
		const UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
		const bool bDocking = Arrival && Arrival->GetNetState().bDocking;
		DrawText(ArrivalLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(ArrivalLine, bDocking ? FLinearColor(1.0f, 0.55f, 0.1f) : FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Nav Flight AUTO on schedule | pilot: none | 120 m/s ..." in flight (F1; amber when drifting or in the lane wall)
	FLinearColor NavColor = FLinearColor::White;
	const FString NavLine = UShipNavComponent::BuildNavLine(this, NavColor);
	if (!NavLine.IsEmpty())
	{
		DrawText(NavLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(NavLine, NavColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Field core | rocks 88 (12 in range) | hits 2 (L1 H1) | near 3 | threat 4.2 s (medium left)" while a field is on
	// (F4; amber with a threat inside 8 s, red inside 3 s)
	FLinearColor FieldColor = FLinearColor::White;
	const FString FieldLine = UAsteroidFieldComponent::BuildFieldLine(this, FieldColor);
	if (!FieldLine.IsEmpty())
	{
		DrawText(FieldLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(FieldLine, FieldColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Hull 87% | Nose dent | CabinPort open hole +FIRE | bill frozen: 725 | TOWED" while anything is damaged (F3; red
	// with a fire or TOWED, amber with a hole)
	FLinearColor DamageColor = FLinearColor::White;
	const FString DamageLine = UShipDamageComponent::BuildDamageLine(this, DamageColor);
	if (!DamageLine.IsEmpty())
	{
		DrawText(DamageLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(DamageLine, DamageColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Repair | CabinPort plate stuck weld 40% WELDING | EngineBay foam 55% | welds 1" while a job is under way (F5)
	const FString RepairLine = UShipRepairComponent::BuildRepairLine(this);
	if (!RepairLine.IsEmpty())
	{
		DrawText(RepairLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(RepairLine, FLinearColor(0.55f, 0.85f, 1.0f), X, NextY, Font);
		NextY += 24.0f;
	}

	// "Delivery 2/3 on the pad | Aboard: C-02 | Damaged: C-03" during Cargo Unload (green when all on the pad), then
	// "Receipt: delivered 3/3 (...)" until MissionStart (stage 4c)
	bool bDeliveryComplete = false;
	const FString DeliveryLine = UCargoDeliveryComponent::BuildDeliveryLine(this, bDeliveryComplete);
	if (!DeliveryLine.IsEmpty())
	{
		DrawText(DeliveryLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(DeliveryLine, bDeliveryComplete ? FLinearColor(0.3f, 1.0f, 0.4f) : FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;
	}
	const FString ReceiptLine = UCargoDeliveryComponent::BuildReceiptLine(this);
	if (!ReceiptLine.IsEmpty())
	{
		DrawText(ReceiptLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(ReceiptLine, FLinearColor::White, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Refuel | Tank 62% (+40 L/s) | Pump HELD | ..." while the refuel is open (stage 5); the component picks the colour
	FLinearColor RefuelColor = FLinearColor::White;
	const FString RefuelLine = URefuelComponent::BuildRefuelLine(this, RefuelColor);
	if (!RefuelLine.IsEmpty())
	{
		DrawText(RefuelLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(RefuelLine, RefuelColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "Payout: pay 3,100 | fees 750 | NET 2,350 | EXEMPLARY" during Payout and Complete (stage 6; the results screen's fallback)
	FLinearColor PayoutColor = FLinearColor::White;
	const FString PayoutLine = UPayoutComponent::BuildPayoutLine(this, PayoutColor);
	if (!PayoutLine.IsEmpty())
	{
		DrawText(PayoutLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(PayoutLine, PayoutColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// "EVA suits 1/2 | inner SEALED | HATCH OPEN | Bob: Rail, tether 12/25 m LOCK off | puffs 4/6" while anyone is suited
	// or the airlock is not idle (F6a)
	FLinearColor EvaColor = FLinearColor::White;
	const FString EvaLine = AEvaAirlock::BuildDebugLine(this, EvaColor);
	if (!EvaLine.IsEmpty())
	{
		// F6d: drawn as segments, so each name's colour chip ("[#5]") shows (the line has no key caps)
		TArray<TTMHudDrawLocal::FHudSegment> EvaSegments;
		TTMHudDrawLocal::HudParseSegments(EvaLine, EvaSegments);
		TTMHudDrawLocal::HudDrawSegments(Canvas, Font, 1.0f, TTMHudDrawLocal::HudLineHeight(Canvas, Font, 1.0f), EvaSegments, X, NextY, EvaColor);
		NextY += 24.0f;
	}

	// Stage 8: "Tickets 3/4 verified | souls 5 | stowaway: Rack (hidden)" on passenger runs
	FLinearColor TicketColor = FLinearColor::White;
	const FString TicketLine = UTicketCheckComponent::BuildDebugLine(this, TicketColor);
	if (!TicketLine.IsEmpty())
	{
		DrawText(TicketLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(TicketLine, TicketColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// Stage 11: "Blowout: warning 1.8 s | inner door OPEN | outside: Vandersnoot (Event, ring 31 s)"
	FLinearColor BlowoutColor = FLinearColor::White;
	const FString BlowoutLine = UInFlightEventComponent::BuildDebugLine(this, BlowoutColor);
	if (!BlowoutLine.IsEmpty())
	{
		DrawText(BlowoutLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(BlowoutLine, BlowoutColor, X, NextY, Font);
		NextY += 24.0f;
	}

	// Stage 9: "Lever: gauge 41/60 s | cycles 1 (next 250) | interlock OPEN" (in flight, or once it has been pulled)
	FLinearColor LeverColor = FLinearColor::White;
	const FString LeverLine = AEvaAirlock::BuildLeverDebugLine(this, LeverColor);
	if (!LeverLine.IsEmpty())
	{
		DrawText(LeverLine, FLinearColor::Black, X + 1.0f, NextY + 1.0f, Font);
		DrawText(LeverLine, LeverColor, X, NextY, Font);
		NextY += 24.0f;
	}
#endif
}

float AToTheMoonHUD::GetTextScale() const
{
	// About 2x the old prompt at 1080p, growing with the window; never below MinTextScale in a small PIE window
	const float Height = Canvas ? Canvas->ClipY : 1080.0f;
	return FMath::Max(MinTextScale, PromptScaleAt1080 * Height / 1080.0f);
}

float AToTheMoonHUD::DrawUsePrompt()
{
	using namespace TTMHudDrawLocal;

	const float TopY = Canvas->ClipY * 0.5f + Canvas->ClipY * 0.05f;
	const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayerController());
	const AActor* Target = PC ? PC->GetUseFocusActor() : nullptr;
	const IUseInteractable* Usable = Cast<IUseInteractable>(Target);
	if (!Usable || !Usable->CanUse(PC))
	{
		// Nothing to use, or not usable right now (e.g. the Ready button outside Boarding): no prompt
		return TopY;
	}
	if (Target && Target == APilotSeat::FindSeatOccupiedBy(PC->GetPawn()))
	{
		// Seated: the "Leave the pilot seat" fallback would cover the ROCK lamp; the pilot panel lists how to leave
		return TopY;
	}

	const FString Label = Usable->GetUsePromptFor(PC).ToString();
	const FString Key = PC->GetUseKeyLabel().ToString();
	const float Progress = PC->GetLocalUseProgress();
	const float JobProgress = Usable->GetUseProgressFor(PC);
	const bool bHoldUse = Usable->IsContinuousHold() || Usable->GetUseHoldSecondsFor(PC) > 0.0f;
	FText WarningText;
	const bool bWarning = Usable->GetUseWarningFor(PC, WarningText);

	FString Line;
	float Bar = -1.0f;
	FLinearColor Color = HudCream();
	if (Progress >= 0.0f && Usable->IsContinuousHold() && JobProgress >= 0.0f)
	{
		// Continuous hold on a job with progress (the weld): the job's bar
		Line = FString::Printf(TEXT("[%s] %s  %d%%"), *Key, *Label, FMath::FloorToInt(FMath::Clamp(JobProgress, 0.0f, 1.0f) * 100.0f));
		Bar = FMath::Clamp(JobProgress, 0.0f, 1.0f);
		Color = HudGoGreen();
	}
	else if (Progress >= 0.0f && Usable->IsContinuousHold())
	{
		// Continuous hold (pump handle, bracing): no bar, it lasts as long as the button is down
		Line = FString::Printf(TEXT("[%s] %s  (holding)"), *Key, *Label);
		Color = HudGoGreen();
	}
	else if (Progress >= 0.0f)
	{
		Line = FString::Printf(TEXT("[%s] %s  %d%%"), *Key, *Label, FMath::FloorToInt(FMath::Clamp(Progress, 0.0f, 1.0f) * 100.0f));
		Bar = FMath::Clamp(Progress, 0.0f, 1.0f);
		Color = HudGoGreen();
	}
	else
	{
		Line = FString::Printf(TEXT("[%s] %s%s"), *Key, *Label, bHoldUse ? TEXT("  (hold)") : TEXT(""));
		if (JobProgress > 0.0f)
		{
			Line += FString::Printf(TEXT("  %d%%"), FMath::FloorToInt(FMath::Clamp(JobProgress, 0.0f, 1.0f) * 100.0f));
		}
	}
	if (bWarning)
	{
		// e.g. "[E] Ready for pre-flight  (hold) - 0/4 crates aboard, the rest stay behind!", amber while held too;
		// empty text: the prompt is the warning ("Launch with 5 unsigned (3 s)")
		if (!WarningText.IsEmpty())
		{
			Line += FString::Printf(TEXT(" - %s"), *WarningText.ToString());
		}
		Color = HudShuttleOrange();
	}

	UFont* Font = GEngine->GetMediumFont();
	return HudDrawPanel(Canvas, Font, GetTextScale(), { Line }, { Color }, Canvas->ClipX * 0.5f, TopY, Bar);
}

float AToTheMoonHUD::DrawNotice(float TopY, float WrapFraction)
{
	using namespace TTMHudDrawLocal;

	// The latest notice for this player ([Ship] refusals, shuttled aboard, ...), for 4 s
	const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayerController());
	FString Notice;
	if (!PC || !PC->GetRecentNotice(Notice) || Notice.IsEmpty())
	{
		return TopY;
	}
	UFont* Font = GEngine->GetMediumFont();
	const float Scale = GetTextScale() * NextStepScaleFactor;
	TArray<FString> Lines;
	HudWrapLine(Canvas, Font, Scale, Notice, Canvas->ClipX * WrapFraction, Lines);
	TArray<FLinearColor> Colors;
	Colors.Init(HudShuttleOrange(), Lines.Num());
	return HudDrawPanel(Canvas, Font, Scale, Lines, Colors, Canvas->ClipX * 0.5f, TopY, -1.0f, false, false);
}

bool AToTheMoonHUD::IsLocalPlayerSeatedPilot() const
{
	const APlayerController* PC = GetOwningPlayerController();
	return PC && PC->GetPawn() && APilotSeat::FindSeatOccupiedBy(PC->GetPawn()) != nullptr;
}

float AToTheMoonHUD::DrawPilotPanel()
{
	using namespace TTMHudDrawLocal;

	// Seated pilot: status, keys (for a while) and a hint, bottom left over the speed and hull dials, so it stays clear
	// of the course ball, the scope and the threat bar (ArtStyle "HUD placement for the seated pilot")
	const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(GetOwningPlayerController());
	const AActor* Seat = PC ? APilotSeat::FindSeatOccupiedBy(PC->GetPawn()) : nullptr;
	if (!Seat)
	{
		KeysSeat.Reset();
		return Canvas->ClipY;
	}

	// The key lines: PilotKeysAfterSitSeconds after sitting down, PilotKeysAfterAutoSeconds after each AUTO toggle
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	const UShipNavComponent* Nav = UShipNavComponent::Get(PC);
	const bool bAuto = Nav && Nav->IsAutopilotOn();
	if (KeysSeat.Get() != Seat)
	{
		KeysSeat = Seat;
		KeysShowUntil = Now + PilotKeysAfterSitSeconds;
		bKeysLastAuto = bAuto;
	}
	else if (bAuto != bKeysLastAuto)
	{
		bKeysLastAuto = bAuto;
		KeysShowUntil = FMath::Max(KeysShowUntil, Now + PilotKeysAfterAutoSeconds);
	}

	TArray<FString> PilotLines;
	bool bPilotHintAmber = false;
	if (!APilotSeat::BuildPilotPanelLines(PC, PilotLines, bPilotHintAmber, Now < KeysShowUntil) || PilotLines.Num() == 0)
	{
		return Canvas->ClipY;
	}

	UFont* Font = GEngine->GetMediumFont();
	float Scale = GetTextScale() * PilotPanelScaleFactor;
	// The Rock-Buster gunner's panel stays within the left GunnerCornerWidthShare (the dome's band repeater spans the middle)
	const bool bGunnerSeat = Cast<APillboxGunnerSeat>(Seat) != nullptr;
	const float LeftX = Canvas->ClipX * (bGunnerSeat ? GunnerCornerMarginShare : 0.015f);
	const float MaxPanelW = Canvas->ClipX * (bGunnerSeat ? GunnerCornerWidthShare - GunnerCornerMarginShare : 0.36f);

	// Wrap at the field separators to fit the panel; shrink only if a single field is still too wide (floor kept)
	auto TextWidthFor = [&](float InScale) { return MaxPanelW - HudLineHeight(Canvas, Font, InScale) * 0.9f; };
	float WidestField = 0.0f;
	for (const FString& Line : PilotLines)
	{
		TArray<FString> Parts;
		Line.ParseIntoArray(Parts, Line.Contains(TEXT("  |  ")) ? TEXT("  |  ") : TEXT("   "), true);
		for (const FString& Part : Parts)
		{
			WidestField = FMath::Max(WidestField, HudKeyedLineWidth(Canvas, Font, Scale, Part.TrimStartAndEnd()));
		}
	}
	const float FitW = TextWidthFor(Scale);
	// (Not for the gunner's narrow corner: its fields word-wrap instead, growing the panel upward)
	if (!bGunnerSeat && WidestField > FitW && WidestField > 0.0f)
	{
		Scale = FMath::Max(Scale * FitW / WidestField, MinTextScale * 0.6f);
	}

	TArray<FString> Packed;
	TArray<int32> Source;
	HudPackPilotLines(Canvas, Font, Scale, PilotLines, TextWidthFor(Scale), Packed, Source);

	// Status in Hull Cream (Go Green means safe or done, and the line also carries hull damage); the hint amber when it warns
	// F6c: an ADRIFT line flashes Hazard Red / Hull Cream in step with the console's ADRIFT lamp
	const bool bAdriftBlinkOn = TTMEva::IsAdriftBlinkOn(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0, AEvaAirlock::GetTuningFor(this));
	TArray<FLinearColor> Colors;
	for (const int32 Index : Source)
	{
		const bool bHint = bPilotHintAmber && Index == PilotLines.Num() - 1;
		// F6a: the CREW OUTSIDE line in the CREW OUT lamp's Signal Blue, Hazard Red while anyone is adrift (the ADRIFT lamp)
		// (stage 11: "2 outside (1 passenger): ..." with passengers out)
		const bool bCrewOutside = PilotLines.IsValidIndex(Index)
			&& (PilotLines[Index].StartsWith(TEXT("CREW OUTSIDE")) || PilotLines[Index].Contains(TEXT(" outside (")));
		Colors.Add(bHint ? HudShuttleOrange()
			: (bCrewOutside ? (PilotLines[Index].Contains(TEXT("ADRIFT")) ? (bAdriftBlinkOn ? HudHazardRed() : HudCream()) : HudSignalBlue()) : HudCream()));
	}

	// Measure first: the panel's height from the same layout as HudDrawPanel, bottom at 0.97 x ClipY
	const float ScaledLineH = HudLineHeight(Canvas, Font, Scale);
	const float Pad = ScaledLineH * 0.45f;
	const float Height = ScaledLineH * 1.3f * (Packed.Num() - 1) + ScaledLineH + Pad * 1.5f;
	const float TopY = Canvas->ClipY * 0.97f - Height;
	FBox2D Rect(ForceInit);
	HudDrawPanel(Canvas, Font, Scale, Packed, Colors, LeftX, TopY, -1.0f, false, true, true, &Rect);
	if (bGunnerSeat)
	{
		LastGunnerPanelRect = Rect;
	}
	return TopY;
}

float AToTheMoonHUD::DrawPASubtitle(float TopY)
{
	using namespace TTMHudDrawLocal;

	const UShipPASubsystem* PA = UShipPASubsystem::Get(this);
	FString Text;
	float Alpha = 1.0f;
	if (!PA || !PA->GetCurrentLine(Text, Alpha))
	{
		return TopY;
	}
	UFont* Font = GEngine->GetMediumFont();
	const float Scale = GetTextScale() * NextStepScaleFactor;
	TArray<FString> Lines;
	HudWrapLine(Canvas, Font, Scale, Text, Canvas->ClipX * 0.6f, Lines);
	FLinearColor Color = HudStarlight();
	Color.A = Alpha;
	TArray<FLinearColor> Colors;
	Colors.Init(Color, Lines.Num());
	return HudDrawPanel(Canvas, Font, Scale, Lines, Colors, Canvas->ClipX * 0.5f, TopY, -1.0f, false, false);
}

float AToTheMoonHUD::DrawNextStep()
{
	using namespace TTMHudDrawLocal;

	TArray<FString> Lines;
	BuildNextStepLines(GetOwningPlayerController(), Lines);
	FString BankLine;
	bool bBankRed = false;
	const bool bBank = TTMHangar::GetBankReadout(GetOwningPlayerController(), BankLine, bBankRed);
	if (Lines.Num() == 0 && !bBank)
	{
		return 0.0f;
	}
	UFont* Font = GEngine->GetMediumFont();
	const float Scale = GetTextScale() * NextStepScaleFactor;
	TArray<FString> Wrapped;
	for (const FString& Line : Lines)
	{
		HudWrapLine(Canvas, Font, Scale, Line, Canvas->ClipX * 0.8f, Wrapped);
	}
	TArray<FLinearColor> Colors;
	Colors.Init(HudCream(), Wrapped.Num());
	// R2: in the Hangar the bank is the panel's last line (red in debt), so it never overlaps the step lines at any width
	if (bBank)
	{
		const int32 Before = Wrapped.Num();
		HudWrapLine(Canvas, Font, Scale, BankLine, Canvas->ClipX * 0.8f, Wrapped);
		for (int32 Index = Before; Index < Wrapped.Num(); ++Index)
		{
			Colors.Add(bBankRed ? HudHazardRed() : HudCream());
		}
	}
	return HudDrawPanel(Canvas, Font, Scale, Wrapped, Colors, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.02f, -1.0f, true);
}

void AToTheMoonHUD::BuildNextStepLines(const APlayerController* PC, TArray<FString>& OutLines)
{
	using namespace TTMHudDrawLocal;

	OutLines.Reset();
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(PC);
	if (!PC)
	{
		return;
	}
	// R2: the Hangar (phase None, before the gate): the shop and the gate
	if (TTMHangar::BuildHudLines(PC, OutLines))
	{
		return;
	}
	if (!Director || !Director->IsMissionActive())
	{
		// Never blank: say there is no run (a level without a Ready button, or a run that finished)
		const bool bDone = Director && Director->GetPhaseState().Phase == EMissionPhase::Complete;
#if UE_BUILD_SHIPPING
		// MissionStart is compiled out of Shipping: never point a player at it
		OutLines.Add(bDone ? TEXT("Run complete: waiting for the next run") : TEXT("Waiting for the next run"));
#else
		OutLines.Add(bDone ? TEXT("Run complete: type MissionStart for the next run") : TEXT("No mission running: type MissionStart"));
#endif
		return;
	}
	const AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC);
	const FString Key = FString::Printf(TEXT("[%s]"), TTMPC ? *TTMPC->GetUseKeyLabel().ToString() : TEXT("E"));
	const FString ReadyButton = TEXT("the green READY button (back of the hold, starboard wall)");

	// Passengers aboard, belted, and what they want (passenger and mixed runs)
	int32 PaxTotal = 0;
	int32 PaxAboard = 0;
	int32 PaxBelted = 0;
	TArray<FString> Wants;
	bool bPaxClosed = false;
	if (const UPassengerManifestComponent* Pax = UPassengerManifestComponent::Get(PC))
	{
		bPaxClosed = Pax->GetManifest().bClosed;
		for (const FPassengerManifestEntry& Entry : Pax->GetManifest().Entries)
		{
			if (Entry.bLeftBehind)
			{
				continue;
			}
			++PaxTotal;
			PaxAboard += Entry.bAboard ? 1 : 0;
			PaxBelted += (Entry.bAboard && Entry.Status == EPassengerStatus::Belted) ? 1 : 0;
			if (Entry.bAboard && Entry.Want != EPassengerWant::None)
			{
				// Stage 14d: an oversize owner's want names the item ("Kowalski a word about the tuba case")
				const UCargoManifestComponent* WantCargo = Entry.Want == EPassengerWant::CheckCrate ? UCargoManifestComponent::Get(PC) : nullptr;
				const FCargoManifestEntry* WantFreight = WantCargo ? WantCargo->FindEntry(Entry.FreightId) : nullptr;
				const FString What = Entry.Want == EPassengerWant::Drink ? FString(TEXT("a drink")) : Entry.Want == EPassengerWant::Calm ? FString(TEXT("calming down"))
					: Entry.Want == EPassengerWant::CheckCrate
						? ((WantFreight && UCargoManifestComponent::IsOversizeEntry(*WantFreight))
							? FString::Printf(TEXT("a word about the %s"), *UCargoManifestComponent::GetOwnedItemNoun(WantFreight)) : FString(TEXT("a word about his crate")))
					: FString(TEXT("a stretch"));
				Wants.Add(FString::Printf(TEXT("%s %s"), Entry.ShortName.IsEmpty() ? *Entry.DisplayName : *Entry.ShortName, *What));
			}
		}
	}

	switch (Director->GetCurrentPhase())
	{
	case EMissionPhase::Boarding:
	{
		int32 Crates = 0;
		int32 CratesAboard = 0;
		int32 Bags = 0;
		int32 BagsInRack = 0;
		if (const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(PC))
		{
			for (const FCargoManifestEntry& Entry : Cargo->GetManifest().Entries)
			{
				// Something gone (lost, forfeited, destroyed) can no longer be loaded: not in the count
				if (Entry.bLost || Entry.bForfeited || Entry.bRemoved)
				{
					continue;
				}
				if (UCargoManifestComponent::IsLuggageEntry(Entry))
				{
					++Bags;
					BagsInRack += Entry.bInHold ? 1 : 0;
				}
				else
				{
					++Crates;
					CratesAboard += Entry.bAboard ? 1 : 0;
				}
			}
		}
		const bool bCratesLeft = Crates > 0 && CratesAboard < Crates;
		const bool bPaxLeft = PaxTotal > 0 && PaxAboard < PaxTotal && !bPaxClosed;
		if (bCratesLeft)
		{
			OutLines.Add(FString::Printf(TEXT("Load all crates into the hold (%d/%d), then hold %s on %s"), CratesAboard, Crates, *Key, *ReadyButton));
		}
		else if (bPaxLeft)
		{
			OutLines.Add(FString::Printf(TEXT("Passengers boarding (%d/%d aboard): seat them, then hold %s on %s"), PaxAboard, PaxTotal, *Key, *ReadyButton));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("All aboard: hold %s on %s to start pre-flight"), *Key, *ReadyButton));
		}
		if (Bags > 0 && BagsInRack < Bags)
		{
			OutLines.Add(FString::Printf(TEXT("Bags %d/%d in the LUGGAGE rack: carry them aboard and put them in the rack"), BagsInRack, Bags));
		}
		if (PaxAboard > PaxBelted)
		{
			OutLines.Add(FString::Printf(TEXT("Buckle in the passengers (%d/%d belted): hold %s on a seated passenger"), PaxBelted, PaxAboard, *Key));
		}
		break;
	}
	case EMissionPhase::PreflightChecks:
	{
		const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(PC);
		const TArray<FPreflightItemState>* Items = Checklist ? &Checklist->GetChecklist().Items : nullptr;
		if (!Items || Items->Num() == 0)
		{
			OutLines.Add(FString::Printf(TEXT("Pre-flight: hold %s on the LAUNCH KEY in the cockpit to start the engines"), *Key));
			break;
		}
		TArray<FString> Unsigned;
		for (const FPreflightItemState& Item : *Items)
		{
			if (!Item.bSigned)
			{
				Unsigned.Add(UPreflightChecklistComponent::GetItemLabel(Item.Item).ToString().ToLower());
			}
		}
		const int32 Signed = Items->Num() - Unsigned.Num();
		if (Unsigned.Num() > 0)
		{
			OutLines.Add(FString::Printf(TEXT("Pre-flight %d/%d: check the %s, then hold %s on each check button"), Signed, Items->Num(), *HudJoinList(Unsigned), *Key));
			OutLines.Add(FString::Printf(TEXT("Then hold %s on the LAUNCH KEY in the cockpit to start the engines"), *Key));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("Pre-flight %d/%d signed: hold %s on the LAUNCH KEY in the cockpit to start the engines"), Signed, Items->Num(), *Key));
		}
		// Earth launch E1: the gate closes when the engines start; anyone outside rides the baggage tug aboard, for a fee
		const TArray<FString> Outside = HudPlayersOutsideShip(PC);
		if (Outside.Num() > 0)
		{
			OutLines.Add(FString::Printf(TEXT("All crew aboard before the engines start: %s still outside (the gate closes; the baggage tug charges a fee)"), *HudJoinList(Outside)));
		}
		break;
	}
	case EMissionPhase::Launch:
	{
		// Earth launch E1: off-block until the takeoff the ship taxis (the pilot or AUTO); then the old launch
		const ULaunchSequenceComponent* LaunchSeq = ULaunchSequenceComponent::Get(PC);
		if (!LaunchSeq || !LaunchSeq->HasLiftedOff() || LaunchSeq->HasTakenOff())
		{
			OutLines.Add(TEXT("Hold on! Lift-off."));
			break;
		}
		const UShipNavComponent* TaxiNav = UShipNavComponent::Get(PC);
		const APawn* TaxiPilot = TaxiNav ? TaxiNav->GetPilotPawn() : nullptr;
		const bool bTaxiAuto = TaxiNav && TaxiNav->IsAutopilotOn();
		const ELaunchStep TaxiStep = LaunchSeq->GetLaunchStep();
		const bool bMeFlying = TaxiPilot && TaxiPilot == PC->GetPawn();
		if (TaxiStep == ELaunchStep::HoldShort)
		{
			// E3: the co-op beat. The clearance is on the cockpit radio; the bar turns green. Solo, the HUD says it too.
			const UGibbyGroundComponent* Ground = UGibbyGroundComponent::Get(PC);
			const UWorld* HudWorld = PC->GetWorld();
			const AGameStateBase* HudGameState = HudWorld ? HudWorld->GetGameState() : nullptr;
			const bool bSolo = HudGameState && HudGameState->PlayerArray.Num() <= 1;
			if (bSolo && Ground && Ground->IsCleared())
			{
				OutLines.Add(bTaxiAuto ? FString(TEXT("Gibby Ground: CLEARED for takeoff. AUTO lines her up"))
					: FString(TEXT("Gibby Ground: CLEARED for takeoff. Cross the bar and line up on the runway")));
			}
			else if (bMeFlying)
			{
				OutLines.Add(TEXT("Hold short at the red bar until Gibby Ground clears you (on the cockpit radio; the bar turns green)"));
			}
			else
			{
				OutLines.Add(TEXT("Holding short for Gibby Ground's clearance: listen to the cockpit radio and call it out"));
			}
		}
		else if (TaxiStep == ELaunchStep::TakeoffRoll)
		{
			// E4: the throttle up, the roll, the rotate (the lamps are the nav's, replicated)
			if (bMeFlying && !bTaxiAuto)
			{
				OutLines.Add(TaxiNav && TaxiNav->IsRotateLampOn() ? FString(TEXT("ROTATE: pull back on the yoke now!"))
					: TaxiNav && TaxiNav->IsThrottleUpLampOn() ? FString(TEXT("THROTTLE UP: full throttle down the runway"))
					: FString(TEXT("Takeoff roll: full throttle, then pull back when the ROTATE lamp lights")));
			}
			else
			{
				OutLines.Add(TEXT("Takeoff roll! Everything loose slides aft: hold on"));
			}
		}
		else if (TaxiStep == ELaunchStep::Climb)
		{
			if (bMeFlying && !bTaxiAuto)
			{
				const int32 Band = TaxiNav ? TaxiNav->GetClimbBandState() : 0;
				OutLines.Add(Band == 2 ? FString(TEXT("STALL! Nose down into the green band"))
					: Band == 1 ? FString(TEXT("Too steep: ease the nose down into the green climb band"))
					: Band == -1 ? FString(TEXT("Too shallow: pull the nose up into the green climb band"))
					: FString(TEXT("Climb: keep the nose in the green climb band")));
			}
			else
			{
				OutLines.Add(TEXT("Climbing out: the floor tilts, so hold on to anything loose"));
			}
		}
		else if (TaxiStep == ELaunchStep::Punch)
		{
			OutLines.Add(TEXT("Into the clouds! Hold on!"));
		}
		else if (TaxiStep == ELaunchStep::LineUp)
		{
			OutLines.Add(bMeFlying && !bTaxiAuto ? FString(TEXT("Line up on the runway centreline and stop: the takeoff comes next"))
				: FString(TEXT("Lining up on runway 27. Hold on to anything loose!")));
		}
		else if (bMeFlying)
		{
			OutLines.Add(bTaxiAuto ? FString(TEXT("AUTO is taxiing. Move the yoke to drive her yourself"))
				: FString(TEXT("Taxi: throttle up and steer with the yoke. Follow the blue line to the red stop bar")));
		}
		else if (TaxiPilot)
		{
			const FString TaxiName = TaxiPilot->GetPlayerState() ? TaxiPilot->GetPlayerState()->GetPlayerName() : FString(TEXT("Someone"));
			OutLines.Add(FString::Printf(TEXT("%s is taxiing to the runway%s. Hold on to anything loose"), *TaxiName, bTaxiAuto ? TEXT(" (AUTO is on)") : TEXT("")));
		}
		else if (bTaxiAuto)
		{
			OutLines.Add(FString::Printf(TEXT("AUTO is taxiing to the runway. To drive her yourself, sit in the pilot seat (%s on the seat)"), *Key));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("Nobody is driving: get in the pilot seat (%s on the seat)"), *Key));
		}
		if (PaxAboard > PaxBelted)
		{
			OutLines.Add(FString::Printf(TEXT("Seat belt sign is on: buckle in the passengers before the takeoff (%d/%d belted)"), PaxBelted, PaxAboard));
		}
		break;
	}
	case EMissionPhase::TicketCheck:
	case EMissionPhase::Cruise:
	case EMissionPhase::InFlightEvents:
	{
		const UShipNavComponent* Nav = UShipNavComponent::Get(PC);
		const APawn* Pilot = Nav ? Nav->GetPilotPawn() : nullptr;
		const bool bAuto = Nav && Nav->IsAutopilotOn();
		const bool bCanToggle = Nav && Nav->CanToggleAutopilot();
		if (Pilot && Pilot == PC->GetPawn())
		{
			if (bAuto)
			{
				// The same words as the pilot panel (the yoke is what the code switches AUTO off with)
				OutLines.Add(bCanToggle ? APilotSeat::GetTakeOverText() : FString(TEXT("You're in the pilot seat: AUTO has the controls for now")));
			}
			else
			{
				OutLines.Add(FString::Printf(TEXT("You're flying: %s. Stay in the lane"), *APilotSeat::GetFlightKeysText()));
			}
		}
		else if (Pilot)
		{
			const FString Name = Pilot->GetPlayerState() ? Pilot->GetPlayerState()->GetPlayerName() : FString(TEXT("Someone"));
			OutLines.Add(FString::Printf(TEXT("%s is flying%s"), *Name, bAuto ? TEXT(" (AUTO is on)") : TEXT("")));
		}
		else if (bAuto)
		{
			OutLines.Add(FString::Printf(TEXT("AUTO is flying. To fly her yourself, sit in the pilot seat (%s on the seat)"), *Key));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("Nobody is flying: get in the pilot seat (%s on the seat)"), *Key));
		}

		// F5: a fire, else a hull breach: where the extinguishers or the plate and welder are
		const FString RepairHint = UShipRepairComponent::BuildNextStepHint(PC);
		if (!RepairHint.IsEmpty())
		{
			OutLines.Add(RepairHint);
		}

		// F6b: the outside jobs still open (a dent to bang out, a plate to rivet, junk on the windshield...)
		const FString OutsideHint = UEvaJobComponent::BuildNextStepHint(PC);
		if (!OutsideHint.IsEmpty())
		{
			OutLines.Add(OutsideHint);
		}

		// Ship layout L2: the hold is the airlock; while it is cycled out, the people inside should know why it is cold
		const AEvaAirlock* HoldAirlock = AEvaAirlock::Get(PC);
		if (HoldAirlock && HoldAirlock->GetOuterDoor() && HoldAirlock->GetNetState().Cycle != EEvaAirlockCycle::Pressurised)
		{
			OutLines.Add(TEXT("The hold is vented for a spacewalk: suits only back there. CYCLE (by the hold door) brings the air back"));
		}

		const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(PC);
		const EAsteroidFieldState FieldState = Field ? Field->GetFieldState() : EAsteroidFieldState::None;
		if (FieldState == EAsteroidFieldState::Active)
		{
			OutLines.Add(TEXT("Asteroid field! Watch the radar scope and call out the rocks"));
		}
		else if (Wants.Num() > 0)
		{
			OutLines.Add(FString::Printf(TEXT("Passengers want: %s"), *HudJoinList(Wants)));
		}
		else if (PaxAboard > PaxBelted && UPassengerManifestComponent::IsSeatBeltSignLit(PC))
		{
			OutLines.Add(FString::Printf(TEXT("Seat belt sign is on: buckle in the passengers (%d/%d belted)"), PaxBelted, PaxAboard));
		}
		break;
	}
	case EMissionPhase::Arrival:
	{
		// Docking is AUTO today (manual docking is stage F7): say who has her from the nav state, not by assumption
		const UShipNavComponent* Nav = UShipNavComponent::Get(PC);
		const APawn* Pilot = Nav ? Nav->GetPilotPawn() : nullptr;
		if (UDockingControlComponent::BuildNextStepLines(PC, OutLines))
		{
			// F7: the docking station's lines (who docks her, the hand-off countdown, wave-offs, the refusal)
		}
		else if (!Nav || Nav->IsAutopilotOn())
		{
			OutLines.Add(TEXT("Docking: AUTO brings her in. Hold on!"));
		}
		else if (Pilot && Pilot == PC->GetPawn())
		{
			OutLines.Add(FString::Printf(TEXT("Docking: bring her in to the clamps. %s"), *APilotSeat::GetFlightKeysText()));
		}
		else
		{
			OutLines.Add(TEXT("Docking: hold on!"));
		}
		if (PaxAboard > PaxBelted)
		{
			OutLines.Add(FString::Printf(TEXT("Buckle in the passengers before the clamps (%d/%d belted)"), PaxBelted, PaxAboard));
		}
		break;
	}
	case EMissionPhase::CargoUnload:
	{
		const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(PC);
		const int32 Still = Delivery ? Delivery->CountStillToDeliver() : 0;
		if (Director && Director->IsTurnaround())
		{
			// Stage 14b: both halves for every player (Docs/MixedRuns_Plan.md, "Showing both halves")
			const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(PC);
			const FString DockClock = TTMMissionHUDHelpers::FormatTurnaroundDock(Director, Delivery);
			const bool bSigned = Delivery && Delivery->GetReceipt().bFrozen;
			const bool bShoreDone = Shore && Shore->IsShoreHalfDone();
			if (bSigned)
			{
				OutLines.Add(bShoreDone ? FString(TEXT("Turnaround: freight signed and everyone aboard. On to Refuel"))
					: FString(TEXT("Turnaround: freight signed. Help with the round-up")));
			}
			else if (Still > 0)
			{
				OutLines.Add(FString::Printf(TEXT("Turnaround: %d crate%s to the DELIVERIES pad, then hold %s on SIGN FOR DELIVERY at the depot desk (%s)"),
					Still, Still == 1 ? TEXT("") : TEXT("s"), *Key, *DockClock));
			}
			else
			{
				OutLines.Add(FString::Printf(TEXT("Turnaround: all crates on the pad. Hold %s on SIGN FOR DELIVERY at the depot desk (%s)"), *Key, *DockClock));
			}

			const FShoreLeaveNetState* ShoreNet = Shore ? &Shore->GetShoreState() : nullptr;
			const FString ShoreClockText = TTMMissionHUDHelpers::FormatTurnaroundShore(Shore);
			if (ShoreNet && ShoreNet->bSkipped)
			{
				// Nobody to send ashore: the signature alone moves the run on
			}
			else if (!ShoreNet || !ShoreNet->bActive)
			{
				OutLines.Add(TEXT("Shore leave: starting"));
			}
			else if (bShoreDone)
			{
				OutLines.Add(FString::Printf(TEXT("Shore leave: all aboard (%d/%d)"), ShoreNet->AboardCount, ShoreNet->PassengerCount));
			}
			else if (!ShoreNet->bHornSounded)
			{
				TArray<FString> Parts;
				if (PaxBelted > 0)
				{
					Parts.Add(FString::Printf(TEXT("unbuckle %d passenger%s (hold %s on their seat)"), PaxBelted, PaxBelted == 1 ? TEXT("") : TEXT("s"), *Key));
				}
				Parts.Add(ShoreNet->bFreeTimeStarted
					? FString::Printf(TEXT("free time %s"), *TTMMissionHUDHelpers::FormatMissionClock(Shore->GetFreeTimeLeftSeconds()))
					: FString(TEXT("open the doors")));
				Parts.Add(FString::Printf(TEXT("%d ashore"), FMath::Max(0, ShoreNet->PassengerCount - ShoreNet->AboardCount)));
				OutLines.Add(FString::Printf(TEXT("Shore leave: %s (%s)"), *FString::Join(Parts, TEXT(" | ")), *ShoreClockText));
			}
			else
			{
				OutLines.Add(FString::Printf(TEXT("Round-up: get everyone back aboard (%d/%d, %s). Engrossed: hold %s on them. Stubborn or lost: lead them. Asleep: carry them"),
					ShoreNet->AboardCount, ShoreNet->PassengerCount, *ShoreClockText, *Key));
			}

			if (const URefuelComponent* Refuel = URefuelComponent::Get(PC))
			{
				const FRefuelState& Pump = Refuel->GetRefuelState();
				if (Pump.bOpen && !Pump.IsTankFull())
				{
					OutLines.Add(FString::Printf(TEXT("The pump is open (tank %d%%): nozzle into the fuel port, hold %s on the pump handle"),
						FMath::RoundToInt(Pump.GetTankPercent()), *Key));
				}
				else if (Pump.bOpen && !Pump.bNozzleHolstered)
				{
					OutLines.Add(TEXT("Tank full: hang the nozzle back in the pump's holster"));
				}
			}
			break;
		}
		if (Still > 0)
		{
			OutLines.Add(FString::Printf(TEXT("Unload: carry the crates onto the delivery pad (%d to go), then hold %s on SIGN FOR DELIVERY at the depot desk"), Still, *Key));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("All crates on the pad: hold %s on SIGN FOR DELIVERY at the depot desk"), *Key));
		}
		break;
	}
	case EMissionPhase::ShoreLeave:
	{
		// Stage 13: from the replicated shore leave state
		const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(PC);
		const FShoreLeaveNetState* ShoreState = (Shore && Shore->IsActive()) ? &Shore->GetShoreState() : nullptr;
		if (!ShoreState)
		{
			OutLines.Add(TEXT("Shore leave: the passengers are sightseeing. Get them all back aboard"));
		}
		else if (!ShoreState->bHornSounded)
		{
			OutLines.Add(ShoreState->bFreeTimeStarted
				? FString::Printf(TEXT("Shore leave: free time %d:%02d. Refuel now; the recall horn sounds by itself (or press it on the post)"),
					FMath::CeilToInt(Shore->GetFreeTimeLeftSeconds()) / 60, FMath::CeilToInt(Shore->GetFreeTimeLeftSeconds()) % 60)
				: FString::Printf(TEXT("Shore leave: unbuckle the passengers (hold %s on their seat) and open the doors"), *Key));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("Round-up: get everyone back aboard (%d/%d). Engrossed: hold %s on them. Stubborn or lost: lead them. Asleep: carry them"),
				ShoreState->AboardCount, ShoreState->PassengerCount, *Key));
		}
		break;
	}
	case EMissionPhase::Refuel:
	{
		const URefuelComponent* Refuel = URefuelComponent::Get(PC);
		if (!Refuel || !Refuel->GetRefuelState().bOpen)
		{
			OutLines.Add(TEXT("Refuel: the depot pump opens after delivery"));
			break;
		}
		const FRefuelState& State = Refuel->GetRefuelState();
		const int32 Tank = FMath::RoundToInt(State.GetTankPercent());
		if (!State.IsTankFull())
		{
			OutLines.Add(State.SeatedNozzle
				? FString::Printf(TEXT("Refuel: hold %s on the pump handle (tank %d%%)"), *Key, Tank)
				: FString::Printf(TEXT("Refuel: take the nozzle from the depot pump and push it into the ship's fuel port (tank %d%%)"), Tank));
		}
		else if (!State.bNozzleHolstered)
		{
			OutLines.Add(TEXT("Tank full: hang the nozzle back in the pump's holster"));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("Ready to go: everyone aboard, then hold %s on the LAUNCH KEY to depart"), *Key));
		}
		const TArray<FString> Outside = HudPlayersOutsideShip(PC);
		if (Outside.Num() > 0)
		{
			OutLines.Add(FString::Printf(TEXT("All crew aboard before departing: %s still outside (the depot crew charges a fee)"), *HudJoinList(Outside)));
		}
		break;
	}
	case EMissionPhase::Payout:
	case EMissionPhase::Complete:
		OutLines.Add(TEXT("Payout: here's how the run went. The host presses CONTINUE for the next run"));
		break;
	default:
		break;
	}
}
