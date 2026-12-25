// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACharacter;
class AHUD;
class APawn;
class APlayerController;
class UCanvas;
struct FMinimalViewInfo;

/**
 *  Stage 17 V2 (Docs/Vitals_Plan.md V2.3, V2.5, V2.6): what a blackout and a death look like. All local, cosmetic, from
 *  the replicated vitals state and the TTMCrewBody body state (nothing here changes game state):
 *  - the owner's dark screen while blacked out (90 % black over 1 s, "BLACKED OUT  0:12", the stopped-clock note);
 *  - the dead owner's banner and the deceased cam (above and behind the body, soft follow, never through walls);
 *  - mouse look locked while the body is limp or waking;
 *  - others' label on an aimed limp crewmate within 3 m ("Zib is blacked out (0:09)", "RMB: carry").
 *  The aimed-crew finder is shared with the air canister and the RMB carry (a cone round the view ray plus a sight
 *  trace: the crew capsule does not block the Visibility channel, so a plain use trace never hits a crewmate).
 */
namespace TTMVitalsView
{
	/** Any side: the crewmate (a pawn with crew vitals, not Viewer) whose body is closest to the view ray within ReachCm,
	 *  in sight from ViewLocation. bDownOnly: blacked out or dead only. Null when none. */
	ACharacter* FindAimedCrew(const APawn* Viewer, const FVector& ViewLocation, const FVector& ViewDirection, float ReachCm, bool bDownOnly);

	/** Same, from PC's view point. */
	ACharacter* FindAimedCrewFor(const APlayerController* PC, float ReachCm, bool bDownOnly);

	/** Any side: Body is within Carrier's lift reach: the flat gap between the two capsules (along the carrier's floor)
	 *  at most CrewLiftReachCm plus SlackCm. */
	bool IsWithinCrewLiftReach(const ACharacter* Carrier, const ACharacter* Body, float SlackCm = 0.0f);

	/** Any side: the flat gap between A's and B's capsules (along A's floor, centre distance less both radii), cm. */
	float GetCrewFlatGapCm(const ACharacter* A, const ACharacter* B);

	/** The aim reach for picking a body to lift (the lift reach itself is IsWithinCrewLiftReach). */
	constexpr float CrewLiftAimReachCm = 300.0f;

	/** Any side: where to aim at a crew body (the ragdoll's pelvis while limp, else the capsule centre). */
	FVector GetCrewBodyPoint(const ACharacter* Crew);

	/** Local: the view's look input is ignored (the own body limp, waking or dead). */
	bool IsLookLocked(const APlayerController* PC);

	/** Local: the dead owner's camera; true when it replaced the POV. Call after the engine's view update. */
	bool ApplyDeceasedCam(const APlayerController* PC, FMinimalViewInfo& InOutPOV, float DeltaSeconds);

	/** Local: the owner is dead (the HUD draws only the banner). */
	bool IsOwnerDeceased(const APlayerController* PC);

	/** Local: the dead owner's banner, V5's condolence card ("You are deceased. Gibby is sorry for your loss."), its top at
	 *  TopY (< 0: the default place). Returns its bottom. */
	float DrawDeceasedBanner(UCanvas* Canvas, float TextScale, float TopY = -1.0f);

	/** Local: the owner's blackout screen (V5: TTMVitalsFx::DrawOwnerScreen), or the label on an aimed limp crewmate. Draw last. */
	void DrawVitalsOverlay(const APlayerController* PC, UCanvas* Canvas, float TextScale);

	/** Local: the own wrist strip and row are hidden (blacked out or dead). */
	bool IsOwnerDown(const APlayerController* PC);
}
