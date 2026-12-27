// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/TimerHandle.h"
#include "ShipPASubsystem.generated.h"

class USoundBase;

/**
 *  The ship's PA (F4c: Gibby's "scenic asteroid area" line is the first scripted announcement). Pattern set here: an
 *  announcement is local and cosmetic. Whatever decides it (a replicated state change seen on every machine) calls
 *  Announce on each machine; this machine plays the chime (2D) and AToTheMoonHUD shows the line as a subtitle until
 *  Gibby has a voice. Nothing replicates through it; late joiners hear nothing for what already happened.
 *  Switch-on S2: a local player outside in a suit hears the line "over the radio": a SFX_RadioCrackle_01-03 squelch (2D,
 *  random variant) as it starts and another as it ends (no voice chat exists, so the PA stands in for it).
 */
UCLASS()
class TOTHEMOON_API UShipPASubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** The PA of WorldContextObject's world (game and PIE worlds only), or null. */
	static UShipPASubsystem* Get(const UObject* WorldContextObject);

	/**
	 *  Local: the chime (if any, 2D) and Speaker: Line on this machine's HUD for Seconds. The same line again within
	 *  DedupSeconds is ignored (two consoles in a level, or a state that flickers).
	 */
	void Announce(const FText& Speaker, const FText& Line, USoundBase* Chime, float Seconds);

	/** Local: the subtitle to show now ("GIBBY (PA): ..."), false if none. OutAlpha fades the last half second. */
	bool GetCurrentLine(FString& OutText, float& OutAlpha) const;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	double GetNow() const;

	/** Local: is this machine's player outside in a suit now (the PA comes over the suit radio)? */
	bool IsLocalPlayerOnRadio() const;

	/** Local: one radio squelch (a random SFX_RadioCrackle_01-03, 2D). */
	void PlayRadioCrackle();

	/** The end-of-line squelch for the line shown now (replaced by the next line). */
	FTimerHandle RadioEndTimer;

	FString CurrentText;
	double ShownAt = -100.0;
	double ShownUntil = -100.0;

	static constexpr double DedupSeconds = 3.0;
};
