// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DomeHornSpeaker.generated.h"

class UStaticMeshComponent;
class USoundAttenuation;
class USoundBase;

/**
 *  Dome terminal T3 (Docs/DomeTerminal_Plan.md, "What it changes in play"): a station PA horn in the dome. It carries the
 *  station's PA (shore leave's Welcome, Recall, All aboard and Freight signed lines: their chime) and the recall horn,
 *  played at the speaker with a falloff so they are heard near and in the dome only (the lounge's speakers and the
 *  post keep their own). The subtitle stays the ship PA's (every machine's HUD, as before).
 *
 *  Every machine, cosmetic, not replicated: it watches UShoreLeaveComponent's replicated counters (HornCount, PACount),
 *  takes them as its baseline at BeginPlay (a late joiner hears nothing old), and plays each new one once.
 *  Not tagged ShoreLeaveHornSpeaker on purpose: shore leave would also play the horn here at the sound's own falloff.
 *
 *  Placing: under the pylon's board (or anywhere in the dome); tag it ShipExterior_Depot with the dome set. The sound
 *  comes from the mesh's HornSpeaker socket if it has one, else the actor. Empty mesh: the lounge's
 *  SM_Lounge_HornSpeaker from the kit (bShowMesh off: no mesh, e.g. when the pylon's own horns are the speakers).
 */
UCLASS(Blueprintable)
class ADomeHornSpeaker : public AActor
{
	GENERATED_BODY()

public:

	ADomeHornSpeaker();

	/** Any side: the point the sound comes from. */
	FVector GetSpeakerLocation() const;

	/** Local, cosmetic: a shown dome speaker carries the station PA's chime to this machine's listener (the audio
	 *  listener within InnerRadiusCm + half the falloff of one, and not aboard the ship). Shore leave then plays its PA
	 *  line without the ship PA's 2D chime, so the dome hears one chime, not two. */
	static bool CoversLocalListener(const UObject* WorldContextObject);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dome Horn")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dome Horn")
	TObjectPtr<UStaticMeshComponent> SpeakerMesh;

	/** Show a horn mesh (the kit's SM_Lounge_HornSpeaker when SpeakerMesh has none). Off: an invisible speaker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn")
	bool bShowMesh = true;

	/** Full volume within this (cm), falling to silence over FalloffCm more: about the dome (r 15 m) and its doorway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn", meta = (ClampMin = "0", Units = "Centimeters"))
	float InnerRadiusCm = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn", meta = (ClampMin = "1", Units = "Centimeters"))
	float FalloffCm = 1500.0f;

	/** Empty: /Game/Audio/SFX/SFX_ShoreHorn, else SFX_TugHonk (the same horn as shore leave's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn|Sound")
	TObjectPtr<USoundBase> HornSound;

	/** Empty: /Game/Audio/SFX/SFX_PAChime. Not before the Recall line (the horn is its chime). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn|Sound")
	TObjectPtr<USoundBase> ChimeSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn|Sound", meta = (ClampMin = "0"))
	float HornVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn|Sound", meta = (ClampMin = "0"))
	float ChimeVolume = 1.0f;

	/** How often the shore leave counters are read (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dome Horn", meta = (ClampMin = "0.05", Units = "Seconds"))
	float PollSeconds = 0.1f;

private:

	void Poll();
	void PlayHere(USoundBase* Sound, float Volume) const;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Falloff;

	FTimerHandle PollTimerHandle;
	uint8 ShownHornCount = 0;
	uint8 ShownPACount = 0;
	bool bBaselineTaken = false;
};
