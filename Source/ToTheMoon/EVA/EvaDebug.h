// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class APawn;
class APlayerController;

/**
 *  The EVA debug commands (Docs/EVA_Plan.md "Debug", F6a). Typed on any machine (AToTheMoonPlayerController Exec
 *  functions), run on the server through ServerEvaCommand; the reply comes back as console lines ("[Ship] ..." first,
 *  so the HUD shows it). Not in Shipping builds.
 *   EvaSuit [on|off]           suit on or off instantly (a locker suit if one is free, else a debug suit)
 *   EvaCycle [open|close] [force]  cycle the airlock with no timer ("force" skips the rules too)
 *   EvaOut                     suit, clip on, hatch open, put you outside on the hull (on a rail if one is near)
 *   EvaIn                      put you back in the airlock room, walking
 *   EvaTether <metres>         your tether's line length limit
 *   EvaLock [on|off]           LOCK on your reel (the first reel if you are not clipped)
 *   EvaShake [cm/s]            throw everyone outside off their rails (default 400 cm/s sideways)
 *   EvaUnclip                  unclip your tether
 *   EvaJets <0-100>            F6e: your Gibby Jets tank, percent
 *   EvaJetsInfinite [on|off]   F6e: your tank never drops (no argument flips it)
 *   EvaHold [on|off]           F6e: your STATION HOLD (no argument flips it)
 *   ttm.Eva.JetDebug 1         F6e, local: draw the hold's anchor and the thrust vector
 *   EvaStatus [server]         the airlock, suits, reels and crew outside; "server" asks the server's view
 *   EvaJob <Zone|Junk> [seat]  F6b: finish that zone's outside job now (Junk: scrape the windshield clean; "seat": the
 *                              nearest hull plate onto a Patched zone's seat)
 */
namespace TTMEvaDebug
{
	/** Server: runs one command for PC. Returns false if Command is not an EVA command. */
	TOTHEMOON_API bool RunServerCommand(APlayerController* PC, const FString& Command, const FString& Args, TArray<FString>& OutLines);

	/** Local, every frame (the HUD): with ttm.Eva.JetDebug 1, draws Pawn's STATION HOLD anchor and its thrust vector.
	 *  Nothing in Shipping. */
	TOTHEMOON_API void DrawJetDebug(const APawn* Pawn);
}
