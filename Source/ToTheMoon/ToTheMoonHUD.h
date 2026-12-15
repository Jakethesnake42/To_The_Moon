// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ToTheMoonHUD.generated.h"

/**
 *  Client-side HUD. For now it only draws the debug mission line (phase, time left, fees) from the
 *  replicated mission director state. Toggle with the MissionHUD console command.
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

protected:

	/** Whether the debug mission line is drawn. */
	UPROPERTY(EditAnywhere, Category = "Mission")
	bool bShowMissionLine = true;
};
