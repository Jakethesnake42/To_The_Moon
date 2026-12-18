// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EvaTypes.generated.h"

class USceneComponent;
class USoundBase;
class UStaticMesh;
class UTexture2D;

/** Log category for the EVA stage (Docs/EVA_Plan.md, F6): airlock, suits, tether, moving outside. Lines start with "[EVA]".
 *  Shared by gameplay-coder and physics-netcode: include this header, don't declare another LogEVA. */
DECLARE_LOG_CATEGORY_EXTERN(LogEVA, Log, All);

/**
 *  The airlock's cycle (Docs/EVA_Plan.md "The airlock room"). Stored by value in replicated state: add new states at the
 *  end. The inner door is a separate flag (FEvaAirlockNetState::bInnerSealed).
 */
UENUM(BlueprintType)
enum class EEvaAirlockCycle : uint8
{
	/** Outer hatch shut, the room has air. The inner door may be unsealed. */
	Pressurised,
	/** CYCLE pressed: the air is pumped out (hiss, lamps step); the hatch swings open at the end. */
	Depressurising,
	/** The outer hatch is open: the room is vacuum. */
	HatchOpen,
	/** CYCLE pressed again: the hatch swings shut and the room fills; the inner door may open at the end. */
	Repressurising
};

/** What a placed airlock control does (AEvaAirlockControl). */
UENUM(BlueprintType)
enum class EEvaAirlockControlRole : uint8
{
	/** The inner door's wheel: hold Use to seal, or to unseal and open. Place one on each side of the inner door. */
	InnerWheel,
	/** The CYCLE panel: one big button and three lamps (SEALED / CYCLING / OPEN). One inside by the hatch, one twin on
	 *  the hold side of the inner door. */
	CyclePanel
};

/**
 *  EVA gameplay numbers (Docs/EVA_Plan.md, F6a; every one a PLACEHOLDER for playtest). On the mission template
 *  (UMissionTemplate::EvaAirlockTuning) so a designer changes them without code; the airlock copies them at MissionStart
 *  and replicates them, so the HUD's timers match the server. The tether, rail, puff and grip numbers are physics-netcode's
 *  (their own tuning), not here.
 */
USTRUCT(BlueprintType)
struct FEvaAirlockTuning
{
	GENERATED_BODY()

	// ---- Suit (Docs/EVA_Plan.md "The suit") ----

	/** Hold Use on the suit locker this long to suit up (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Suit", meta = (ClampMin = "0", Units = "Seconds"))
	float SuitOnSeconds = 5.0f;

	/** Hold Use on the suit locker this long to take the suit off (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Suit", meta = (ClampMin = "0", Units = "Seconds"))
	float SuitOffSeconds = 3.0f;

	/** Suits in each suit locker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Suit", meta = (ClampMin = "0", ClampMax = "8"))
	int32 SuitsPerLocker = 2;

	/** Walk speed while suited, as a share of normal (physics-netcode reads UEvaSuitComponent::GetWalkSpeedMultiplier). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Suit", meta = (ClampMin = "0.1", ClampMax = "1"))
	float SuitWalkSpeedMultiplier = 0.8f;

	/** How dark the helmet frame's edge gets (0 = no frame, 1 = black at the very edge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Suit", meta = (ClampMin = "0", ClampMax = "1"))
	float HelmetVignetteStrength = 0.55f;

	/** The helmet frame covers this share of the screen height at each edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Suit", meta = (ClampMin = "0", ClampMax = "0.3"))
	float HelmetVignetteWidth = 0.09f;

	// ---- Airlock (Docs/EVA_Plan.md "The airlock room") ----

	/** Hold Use on the inner door's wheel this long to seal it (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Airlock", meta = (ClampMin = "0", Units = "Seconds"))
	float InnerSealSeconds = 2.0f;

	/** Hold Use on the inner door's wheel this long to unseal and open it (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Airlock", meta = (ClampMin = "0", Units = "Seconds"))
	float InnerUnsealSeconds = 2.0f;

	/** CYCLE out: pump the air out, then the hatch swings open (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Airlock", meta = (ClampMin = "0.1", Units = "Seconds"))
	float DepressuriseSeconds = 5.0f;

	/** CYCLE in: the hatch swings shut, then the room fills (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Airlock", meta = (ClampMin = "0.1", Units = "Seconds"))
	float RepressuriseSeconds = 5.0f;

	/** The outer hatch and the inner door take this long to swing (cosmetic; the cycle time includes it) (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Airlock", meta = (ClampMin = "0.05", Units = "Seconds"))
	float DoorSwingSeconds = 1.0f;

	/** Hull plates on the airlock's rack (refilled at MissionStart). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Airlock", meta = (ClampMin = "0", ClampMax = "8"))
	int32 HullPlatesOnRack = 4;

	// ---- CREW OUTSIDE lamp and PA ----

	/** Only red blinks (ArtStyle "EVA (F6)"): the adrift suit's backpack beacon and the console's ADRIFT lamp blink this
	 *  often (Hz), in step on each machine, with the ADRIFT buzzer once per blink. The chest lamp and CREW OUT are steady. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Lamp", meta = (ClampMin = "0.1", ClampMax = "5"))
	float AdriftBlinkHz = 1.0f;

	/** Share of each blink the red lamps are lit (Docs/Art/EVA_Brief.md: 0.7 s on, 0.3 s off at 1 Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Lamp", meta = (ClampMin = "0.1", ClampMax = "0.9"))
	float AdriftBlinkOnFraction = 0.7f;

	/** How long a PA line stays on screen (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|PA", meta = (ClampMin = "1", Units = "Seconds"))
	float PASeconds = 7.0f;

	// ---- Adrift and the tug (F6c, UOutsideStateComponent; Docs/EVA_Plan.md "Adrift (F6c)") ----

	/** Hold Use on your own D-ring (look down at your chest, outside, clipped) this long to unclip (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0.2", Units = "Seconds"))
	float UnclipHoldSeconds = 1.5f;

	/** Your own D-ring is the Use target when you look at least this far below level (degrees, from the body's up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0", ClampMax = "89"))
	float UnclipLookDownDeg = 40.0f;

	/** The suit beacon: an adrift spacewalker's countdown before the tug is called (s). PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "1", Units = "Seconds"))
	float BeaconSeconds = 60.0f;

	/** Adrift farther than this from the hull (the nearest grab rail, or the hatch) calls the tug at once (cm). PLACEHOLDER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "500", Units = "Centimeters"))
	float TugCallRangeCm = 6000.0f;

	/** From the honk to the pickup (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0", Units = "Seconds"))
	float TugWaitSeconds = 10.0f;

	/** Economy "Airlock and recovery" (Data/Milestone4_Passengers.csv SpacewalkReportFee): once per person per mission
	 *  for anyone who was ever adrift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0"))
	int32 SpacewalkReportFee = 150;

	/** Economy "Airlock and recovery" (Data/Milestone4_Passengers.csv TowFee.Crew): the tug picks up a crew member. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0"))
	int32 CrewTowFee = 100;

	// ---- Stage 11 (Docs/PassengerExtras_Plan.md section 4; Data/Milestone4_Passengers.csv "Rescue") ----

	/** The orange float ring of an unsuited person outside (a passenger, or crew without a suit) deflates over this long;
	 *  then the tug is called (CSV Rescue.FloatRingSeconds). Suited people keep BeaconSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "1", Units = "Seconds"))
	float FloatRingSeconds = 45.0f;

	/** "Airlock and recovery": the tug brings a passenger back to the hold; their fare is refunded too (CSV TowFee.Passenger). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0"))
	int32 PassengerTowFee = 200;

	/** "Bonuses": rescued without the tug after a cause-Event ejection (the blowout), once per person per mission
	 *  (CSV RescueBonus.Passenger / RescueBonus.Crew). Never for a stowaway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0"))
	int32 RescueBonusPassenger = 125;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Adrift", meta = (ClampMin = "0"))
	int32 RescueBonusCrew = 50;

	/** The inner wheel takes this long to seal against the steady draft (the rear door open in flight after a blowout or a
	 *  pop; plan section 4 "The inner door save"). InnerSealSeconds otherwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Inner door", meta = (ClampMin = "0.1", Units = "Seconds"))
	float InnerSealAgainstDraftSeconds = 4.0f;
};

/** The airlock's replicated state (server-owned). */
USTRUCT(BlueprintType)
struct FEvaAirlockNetState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "EVA")
	EEvaAirlockCycle Cycle = EEvaAirlockCycle::Pressurised;

	/** The inner wheel door is shut and sealed. Always true while the cycle is not Pressurised. */
	UPROPERTY(BlueprintReadOnly, Category = "EVA")
	bool bInnerSealed = false;

	/** Server time the running cycle step started, and its length (s); 0 when no step runs. */
	UPROPERTY(BlueprintReadOnly, Category = "EVA")
	double StepStartServerTime = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "EVA")
	float StepSeconds = 0.0f;

	/** Times the hatch opened this mission (0 = a fresh mission: silent; 1 = the first: Gibby's tether line). */
	UPROPERTY(BlueprintReadOnly, Category = "EVA")
	uint8 HatchOpenCount = 0;

	/** Bumped on every state change (one-shot sounds on every machine; never reset). */
	UPROPERTY(BlueprintReadOnly, Category = "EVA")
	uint8 ChangeCount = 0;
};

/** Small shared helpers for the EVA gameplay code. */
namespace TTMEva
{
	/** Any side: /Game/Audio/SFX/<Name> if the package exists (loads it synchronously), else Fallback the same way (the
	 *  F6a sound set renamed some slots: the old sound until the new one is imported), else null without a warning. */
	TOTHEMOON_API USoundBase* LoadEvaSfx(const TCHAR* Name, const TCHAR* Fallback = nullptr);

	/** Any side: the kit mesh /Game/Art/FirstPlayable/Meshes/<Name> if it is imported, else null without a warning (the
	 *  F6a art pattern: soft paths, the placeholder stays until editor-operator imports the mesh). Loaded synchronously. */
	TOTHEMOON_API UStaticMesh* LoadEvaArt(const TCHAR* Name);

	/** Any side: the kit UI texture /Game/Art/FirstPlayable/Textures/Icons/<Name> if imported, else null (no warning). */
	TOTHEMOON_API UTexture2D* LoadEvaIcon(const TCHAR* Name);

	/** Any side: Child on Parent's Socket (identity) when the socket exists, else at Fallback in Parent's frame. Returns
	 *  whether the socket was there. Keeps Child's scale. */
	TOTHEMOON_API bool AttachEvaArt(USceneComponent* Child, USceneComponent* Parent, FName Socket, const FTransform& Fallback = FTransform::Identity);

	/** "Pressurised", "CYCLING OUT", "HATCH OPEN", "CYCLING IN". */
	TOTHEMOON_API const TCHAR* CycleWord(EEvaAirlockCycle Cycle);

	/** The red adrift lamps (suit beacon, console ADRIFT) at this world time: lit or off. Same clock, same phase on one
	 *  machine, so the beacon, the console lamp and the buzzer stay in step. */
	TOTHEMOON_API bool IsAdriftBlinkOn(double WorldTimeSeconds, const FEvaAirlockTuning& Tuning);

	/** The blink number at this world time (the buzzer sounds once per blink: when it changes). */
	TOTHEMOON_API int64 GetAdriftBlinkIndex(double WorldTimeSeconds, const FEvaAirlockTuning& Tuning);
}
