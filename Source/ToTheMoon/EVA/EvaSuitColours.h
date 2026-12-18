// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class APlayerState;
class UMaterialInterface;

/**
 *  F6d player suit colours (Docs/Art/EVA_Brief.md section 22, ArtStyle "Player suit colours", Jake's eight). The table is
 *  the art contract in Art/FirstPlayable/Textures/Palette_Player.csv: index 0-7 in T_Palette_Player cell order, each
 *  with the body, trim and tether-pair material instances for the suit and the band and piping instances for the indoor
 *  uniform's collar and cuffs. The index lives on AToTheMoonPlayerState (server picks, replicated); UEvaCrewLookComponent
 *  puts the materials on every machine.
 *  Materials load by soft path from /Game/Art/FirstPlayable/Materials (always cooked) and are skipped quietly until F6d is
 *  imported (the meshes keep their imported default, the Shuttle Orange set).
 */
namespace TTMSuitColours
{
	constexpr int32 Count = 8;

	/** Shuttle Orange: the company suit, the default, the colour shown for a player with none assigned yet. */
	constexpr int32 DefaultIndex = 5;

	/** Join order before anyone picks (Shuttle Orange, Cobalt Blue, Moon White, Jet Black), then the rest by index. */
	TOTHEMOON_API const TArray<int32>& GetJoinOrder();

	TOTHEMOON_API bool IsValidIndex(int32 Index);

	/** "ShuttleOrange" (the CSV's Name: the MI suffix). */
	TOTHEMOON_API const TCHAR* GetId(int32 Index);

	/** "Shuttle Orange". */
	TOTHEMOON_API FText GetDisplayName(int32 Index);

	/** The body swatch and the trim swatch (for the HUD chip: body fill, trim border). */
	TOTHEMOON_API FLinearColor GetBodyColor(int32 Index);
	TOTHEMOON_API FLinearColor GetTrimColor(int32 Index);

	/** The CSV's material columns. */
	enum class ESlotRole : uint8 { Body, Trim, Pair, Band, Piping };
	TOTHEMOON_API const TCHAR* GetMaterialName(int32 Index, ESlotRole Role);

	/** Any side: the material instance for Index and Role if imported, else null (no warning; cached per name). */
	TOTHEMOON_API UMaterialInterface* LoadMaterial(int32 Index, ESlotRole Role);

	/** The material slot names on the F6d meshes (the Blender material names). */
	TOTHEMOON_API FName SlotPlayerColour();
	TOTHEMOON_API FName SlotPlayerTrim();
	TOTHEMOON_API FName SlotTetherPair();
	TOTHEMOON_API FName SlotUniformBand();
	TOTHEMOON_API FName SlotUniformPiping();

	/** Any side: the player's colour index (0-7), or -1 when none is assigned yet (or not an AToTheMoonPlayerState). */
	TOTHEMOON_API int32 GetColourOf(const APlayerState* PlayerState);

	/** "[#5] " for a HUD line: the HUD draws it as a chip (body fill, trim border) before the name; empty without a colour. */
	TOTHEMOON_API FString ChipToken(const APlayerState* PlayerState);

	/** "orange", "Shuttle Orange", "ShuttleOrange" or "5" to an index; -1 if none. */
	TOTHEMOON_API int32 Parse(const FString& Text);
}
