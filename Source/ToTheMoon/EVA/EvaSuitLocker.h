// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "Mission/MissionTypes.h"
#include "EvaSuitLocker.generated.h"

class AEvaSuitColourBoard;
class UAudioComponent;
class UBoxComponent;
class UEvaSuitComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  The suit locker (Docs/EVA_Plan.md "The airlock room" and "The suit", F6a): beside the inner door (ship
 *  layout L2: on its cabin side, the pressurised side, since the hold is the airlock; the reels on wall mounts beside
 *  it), two suits (the airlock tuning's SuitsPerLocker). Hold Use 5 s to suit up, 3 s to take the suit off (it goes back in).
 *  F6e-2: suited with a Gibby Jets tank under full, Use is "Refill your Gibby Jets" first (LockerRefillSeconds 4 s, at
 *  any locker); at full it is the suit coming off. Server: the refill sets the tank through the bridge (the owner's
 *  prediction jumps with it). Stage 17 V1: the suit air tank (UCrewVitalsComponent) joins the same hold
 *  (EvaLockerRefillWanted): "Refill your suit (air 40%, jets 72%)" when the air tank is under full, and one hold fills both.
 *
 *  Server: which suits are out (the wearers' UEvaSuitComponents); SuitsAvailable replicates for the prompt and the
 *  placeholder suits on the rack. Two players racing for the last suit: whoever finishes the hold first gets it, the
 *  other is refused at the end of theirs. A wearer who leaves the game returns the suit (UEvaSuitComponent::EndPlay).
 *  Suits are numbered by bay (1, 2, ...): a suit goes out of the first free bay and its number is shown on the wearer's
 *  backpack and helmet (UEvaSuitComponent::GetSuitNumber); the bay shows its suit again when it comes back.
 *  Placeholder look: a grey cabinet with a SUITS label and a capsule per suit on the rack until the art lands.
 *  Art (F6a, soft paths): SM_SuitLocker as the body (turned so the cabinet's front faces the actor's +X) and
 *  SM_SuitLocker_Suit on Home_Suit_1 / _2 while that bay's suit is in. The two reels on Reel_Aft / Reel_Fore are
 *  physics-netcode's AEvaTetherReel actors (GetReelSocketTransform gives their spots).
 *  Placing: pivot on the floor against the wall, +X out of the wall (toward the player). In Lvl_CargoRun: AF (210, 0, 0),
 *  the cabinet's front toward the hold.
 */
UCLASS()
class TOTHEMOON_API AEvaSuitLocker : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	AEvaSuitLocker();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseStopped(APlayerController* User, bool bCompleted) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** Any side: suits in the locker now, and how many it holds. */
	int32 GetSuitsAvailable() const { return SuitsAvailable; }
	int32 GetSuitCount() const { return SuitCount; }

	/** Server: a suit out of the locker for Suit's wearer (false if none is left). Does not dress the wearer. */
	bool ServerTakeSuit(UEvaSuitComponent* Suit);

	/** Server: Suit's suit is back in the locker. */
	void ServerReturnSuit(UEvaSuitComponent* Suit);

	/** The first locker in the world with a free suit (any side, from the replicated count), or null. */
	static AEvaSuitLocker* FindWithFreeSuit(const UObject* WorldContextObject);

	/** Server: Suit's bay number (1-based) while it wears one of this locker's suits, else 0. */
	int32 GetSuitNumberOf(const UEvaSuitComponent* Suit) const;

	/** Any side: a socket on the locker art (Reel_Aft, Reel_Fore, UsePoint_1, ...) in world space; false (and the actor's
	 *  transform) before the art is imported. */
	bool GetArtSocketTransform(FName Socket, FTransform& OutWorld) const;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_SuitsAvailable();

	/** Server: the suit count from this run type's template (SuitsPerLocker); suits being worn stay on. */
	UFUNCTION()
	void HandleMissionStarted(EMissionRunType RunType);

	/** Server: SuitsAvailable from the live wearers. */
	void RecountSuits();

	/** Every machine: the label and the suits in their bays. */
	void RefreshVisuals();

	/** Every machine: the F6a art, if imported (idempotent; OnConstruction and BeginPlay). */
	void ApplyArt();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Suit Locker")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Suit Locker")
	TObjectPtr<UStaticMeshComponent> Body;

	/** The Use trace target (blocks only Visibility). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Suit Locker")
	TObjectPtr<UBoxComponent> UseZone;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Suit Locker")
	TObjectPtr<UTextRenderComponent> Label;

	/** Placeholder suits on the rack, shown while in the locker (the first SuitCount are used). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Suit Locker")
	TArray<TObjectPtr<UStaticMeshComponent>> SuitMeshes;

	/** Suits this locker holds (server: from the airlock tuning's SuitsPerLocker at BeginPlay; replicated). */
	UPROPERTY(Replicated)
	int32 SuitCount = 2;

	UPROPERTY(ReplicatedUsing = OnRep_SuitsAvailable)
	int32 SuitsAvailable = 2;

	/** Which bays' suits are out (bit 0 = bay 1; replicated): the art and placeholders show the rest. */
	UPROPERTY(ReplicatedUsing = OnRep_SuitsAvailable)
	uint8 SuitsOutMask = 0;

	/** Played at the locker when a suit goes on or off (every machine) when there is no SuitUpSound / SuitOffSound.
	 *  Default SFX_SeatClunk (helmet clunk). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suit Locker|Sound")
	TObjectPtr<USoundBase> SuitClunkSound;

	/** Played at the locker through the 5 s suit-up / 3 s suit-off hold, stopped if the hold is let go (every machine).
	 *  Default SFX_SuitUp / SFX_SuitOff (none before they are imported: then the clunk at the end). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suit Locker|Sound")
	TObjectPtr<USoundBase> SuitUpSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suit Locker|Sound")
	TObjectPtr<USoundBase> SuitOffSound;

	/** F6e-3: played at the locker when a refill fills the Gibby Jets (every machine). Default SFX_FullDing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suit Locker|Sound")
	TObjectPtr<USoundBase> JetsFullSound;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSuitClunk();

	/** F6e-3: a refill here filled someone's Gibby Jets (JetsFullSound at the locker). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastJetsFullDing();

	/** Mode 1 = the suit-up hold started, 2 = the suit-off hold started, 0 = a hold was let go (stop the sound). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSuitHoldSound(uint8 Mode);

private:

	/** Server: the wearer of each bay's suit (index = bay - 1; empty = the suit is in). */
	TArray<TWeakObjectPtr<UEvaSuitComponent>> Wearers;

	/** Every machine: the art body is on. */
	bool bBodyArt = false;

	/** Every machine: the hold sound playing at the locker. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HoldAudio;

	/** Every machine: the colour board the prompt points to (found once; looked for again at most every few seconds
	 *  while the level has none). */
	const AEvaSuitColourBoard* FindColourBoard(bool& bOutAbove) const;
	mutable TWeakObjectPtr<const AEvaSuitColourBoard> CachedColourBoard;
	mutable double NextColourBoardLookup = -1.0;

	/** Server: the hold time locked for each player at OnUseStarted (Docs/Gotchas.md, per-player hold times). */
	TMap<TWeakObjectPtr<const APlayerController>, float> LockedHoldSeconds;

	/** Server, F6e-2: the players whose hold (locked at OnUseStarted) is the suited refill, not the suit coming off. */
	TSet<TWeakObjectPtr<const APlayerController>> LockedRefills;
};
