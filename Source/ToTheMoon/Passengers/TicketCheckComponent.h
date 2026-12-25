// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/MissionTypes.h"
#include "Passengers/PassengerTypes.h"
#include "TicketCheckComponent.generated.h"

class APassengerCharacter;
class APlayerController;
class AToiletCubicle;
class AStowawayRackSpot;
class UCanvas;
class USoundBase;
class UTexture2D;

/**
 *  Stage 8: the ticket check and one stowaway (Docs/PassengerExtras_Plan.md section 5; art: Docs/Art/
 *  Brief_Stage8_Stowaway.md). On the game state (found with Get).
 *
 *  Server:
 *  - MissionStart: the toilet cubicle and the rack spot are reset, then (next tick, after the manifest's own reset) the
 *    run's stowaways are spawned hidden: the template's StowawayCount, or with no template asset 1 on a passenger run
 *    ("Depot Shuttle 002") and 0 on a mixed run. The spot is a 50/50 roll between the cubicle and the rack.
 *  - The reveal (the cubicle's burst, a Grab on the suitcase with legs), the punched tickets (the punch's Use on a
 *    passenger), and depot security's fine at the docking clamp for a stowaway still hidden or loose (400, Passengers).
 *  - The debug commands StowawaySpawn, StowawayReveal, PaxVerify, TicketStatus.
 *  Local (every machine): the puncher's boarding pass card on the HUD (2 s, from the server's confirm) and the HUD
 *  debug line.
 */
UCLASS(ClassGroup = (Passengers), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UTicketCheckComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UTicketCheckComponent();

	static UTicketCheckComponent* Get(const UObject* WorldContextObject);

	// ---- Server ----

	/** A hidden stowaway is found: out of the cubicle (at its exit) or up out of the case (where it stands), and it runs.
	 *  By may be null (the cubicle's burst, debug). */
	void RevealStowaway(APassengerCharacter* Stowaway, APlayerController* By, const TCHAR* How);

	/** The punch's Use completed on Passenger: verified (By's machine shows the pass card). */
	void PunchTicket(APassengerCharacter* Passenger, APlayerController* By);

	/** StowawaySpawn [Toilet|Rack], StowawayReveal, PaxVerify <Id|All>, TicketStatus. Returns the reply lines. */
	void RunDebugCommand(const FString& Command, const FString& Args, APlayerController* By, TArray<FString>& OutLines);

	// ---- Local ----

	/** This machine's player punched Passenger's ticket (from the replicated verify): the pass card for 2 s. */
	void ShowPassCard(const APassengerCharacter* Passenger, const APlayerController* LocalPC);

	/** Draws this machine's pass card (AToTheMoonHUD::DrawHUD, player-facing, every build). PromptScale: the HUD's
	 *  GetTextScale() / PromptScaleAt1080 (1 at 1080p). */
	static void DrawPassCard(UCanvas* Canvas, const UObject* WorldContextObject, float PromptScale);

	/** Local: the pass card is up (the held-tool strip under it waits). */
	static bool IsPassCardShowing(const UObject* WorldContextObject);

	/** "Tickets 3/4 verified | souls 5 | stowaway: Rack (hidden)" on passenger runs; empty otherwise (any side). */
	static FString BuildDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor);

	static FString GetStowawayStateName(EStowawayState State);

	/** Stage 9: "no offer", "thinking", "bought", "refused". */
	static FString GetStowawayOfferName(EStowawayOffer Offer);
	static FString GetStowawaySpotName(EStowawaySpot Spot);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The fine's ledger line. */
	UPROPERTY(EditAnywhere, Category = "Ticket Check")
	FText MissedStowawayReason;

	UPROPERTY(EditAnywhere, Category = "Ticket Check|Pass Card")
	TObjectPtr<UTexture2D> PassTexture;

	UPROPERTY(EditAnywhere, Category = "Ticket Check|Pass Card")
	TObjectPtr<UTexture2D> PassPunchedTexture;

	UPROPERTY(EditAnywhere, Category = "Ticket Check|Pass Card")
	TObjectPtr<UTexture2D> ChadTexture;

	/** The punch click on the puncher's machine, 0.35 s into the card (others hear it at the punch). */
	UPROPERTY(EditAnywhere, Category = "Ticket Check|Pass Card")
	TObjectPtr<USoundBase> PunchSound;

public:

	/** Local: someone else punched Passenger's ticket: the click at their punch (or at the passenger). */
	void PlayRemotePunchSound(const APassengerCharacter* Passenger, const APawn* Puncher) const;

	/** Server, tests: stowaway rolls since the last MissionStart (one per run with a stowaway count; never two). */
	int32 GetRunRollsThisMission() const { return RunRollsThisMission; }

private:

	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	UFUNCTION()
	void HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	/** Server: the roster spawned (UPassengerManifestComponent::OnRosterStarted): the stowaway roll, next tick. */
	void HandleRosterStarted();

	bool HasServerAuthority() const;
	void ResetSpots();
	void SpawnRunStowaways();
	APassengerCharacter* SpawnStowawayAt(EStowawaySpot Spot, FString& OutWhy);
	void FineMissedStowaways();
	FPassengerRosterEntry ResolveLook(int32 Index) const;
	AToiletCubicle* FindCubicle() const;
	AStowawayRackSpot* FindRackSpot() const;

	// ---- Server ----
	bool bFinedThisRun = false;
	bool bDirectorBound = false;
	FTimerHandle SpawnTimerHandle;
	FDelegateHandle RosterStartedHandle;
	int32 RunRollsThisMission = 0;

	// ---- Local: the pass card ----
	struct FPassCardView
	{
		FString Name;
		FString Destination;
		FString Seat;
		double StartTime = -1.0;
		bool bPunchSoundPlayed = false;
	};
	FPassCardView PassCard;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> PassDoodle;
};
