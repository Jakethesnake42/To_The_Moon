// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ToTheMoonHUD.generated.h"

/**
 *  Client-side HUD. Draws the debug mission line (phase, time left, fees) and the manifest line under it from
 *  replicated state (toggle both with the MissionHUD console command), plus the Use prompt and hold progress
 *  from the local player controller.
 */
UCLASS()
class AToTheMoonHUD : public AHUD
{
	GENERATED_BODY()

public:

	virtual void DrawHUD() override;

	/** Shows or hides the debug mission line. */
	void ToggleMissionLine() { bShowMissionLine = !bShowMissionLine; }

	bool IsMissionLineVisible() const { return bShowMissionLine; }

	/** Builds the debug mission line text (also used by the MissionStatus command). */
	static FString BuildMissionLine(const UObject* WorldContextObject);

	/**
	 *  Builds the debug manifest line (also used by the ManifestStatus command), e.g.
	 *  "Manifest 3/4 aboard | Left: C-04 Heavy" or "Manifest (closed) 3/4 aboard | Forfeit: C-04 Heavy".
	 *  Empty when there is no manifest to show.
	 */
	static FString BuildManifestLine(const UObject* WorldContextObject);

protected:

	/** Draws "[E] Ready to Launch (hold)" (or the hold progress) when the local player looks at something usable. */
	void DrawUsePrompt();

	/** Whether the debug mission line is drawn. */
	UPROPERTY(EditAnywhere, Category = "Mission")
	bool bShowMissionLine = true;
};
