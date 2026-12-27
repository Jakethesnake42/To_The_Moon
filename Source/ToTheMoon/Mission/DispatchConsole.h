// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cargo/UseInteractable.h"
#include "Mission/MissionTypes.h"
#include "DispatchConsole.generated.h"

class ADispatchConsole;
class UBoxComponent;
class UFont;
class UMaterialInstanceDynamic;
class UMissionTemplate;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class UTextureRenderTarget2D;

/** Switch-on S3: what one key's card shows, worked out on any side from replicated state (the director's phase state,
 *  the company record, the console's templates) and the level's placed manifest items. */
struct FDispatchCardView
{
	EMissionRunType RunType = EMissionRunType::Cargo;
	const UMissionTemplate* Template = nullptr;
	/** FREIGHT / PASSENGERS / COMBO. */
	FString Word;
	/** The contract's name (ContractName). */
	FString Name;
	FString Aboard;
	/** The best possible gross (the statement's best-pay rule: every crate and every fare at Fine, x the pay multiplier,
	 *  before fuel) and its line, "Pays up to 3,100". */
	int32 BestPay = 0;
	FString PayLine;
	/** Up to two lines. */
	TArray<FString> AdviceLines;
	int32 CrewHeads = 1;
	/** 0 clear skies, 1 light field, 2 full field (EAsteroidFieldKind by the company record, KindForCompanyRecord). */
	uint8 FieldKind = 0;
	int32 HazardPay = 0;
	/** "ASTEROID AREA" / "LIGHT ASTEROID AREA" over "HAZARD PAY +100", or "CLEAR SKIES" (line 2 empty). */
	FString FieldLine1;
	FString FieldLine2;
	bool bLocked = false;
	/** Locked: "Fly 1 run first: 0/1" on the card, "fly 1 run first" in the prompt. */
	FString UnlockLine;
	FString UnlockPrompt;
	bool bSelected = false;

	/** Everything the card's texture draws (not the selection: that is the brightness and the lamp). A change flips it. */
	FString ContentKey() const;
};

/**
 *  Switch-on S3: one key's Use target on the Dispatch Console (a box over the key cap at the console's Use_n socket).
 *  Spawned by the console on the server at BeginPlay (replicated, so a client's Use press names it); it only forwards
 *  to its console. Never placed by hand.
 */
UCLASS(NotPlaceable)
class TOTHEMOON_API ADispatchKeyTarget : public AActor, public IUseInteractable
{
	GENERATED_BODY()

public:

	ADispatchKeyTarget();

	// IUseInteractable (instant)
	virtual FText GetUsePrompt() const override;
	virtual FText GetUsePromptFor(const APlayerController* User) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	ADispatchConsole* GetConsole() const { return Console; }
	int32 GetKeyIndex() const { return KeyIndex; }

	/** Server, at spawn. */
	void InitKey(ADispatchConsole* InConsole, int32 InKeyIndex);

protected:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TObjectPtr<UBoxComponent> UseZone;

	UPROPERTY(Replicated)
	TObjectPtr<ADispatchConsole> Console;

	UPROPERTY(Replicated)
	int32 KeyIndex = 0;
};

/**
 *  Switch-on S3 (Docs/SwitchOn_Plan.md section 6; Docs/Art/Brief_DispatchConsole.md): the Gibby Dispatch Console on the
 *  Gate 3 deck beside OPEN THE GATE. Three piano keys pick the next run's mission template: 0 FREIGHT (the game mode's
 *  Cargo template), 1 PASSENGERS (Passenger), 2 COMBO (Mixed). Place one in the run level (Lvl_PassengerRun).
 *
 *  Server:
 *   - fills KeyTemplates from the game mode (replicated, so every machine draws the same cards);
 *   - a key press (ADispatchKeyTarget): the host (solo: you) changes the run in the Hangar with
 *     UMissionDirectorComponent::ServerChangeRunTypeInHangar (the visit, the pending order, the returns and the bank
 *     stay; nobody spawns until the gate opens) and every HUD gets "Next run: ...". A client rings the bell instead
 *     ("Zib would like: PASSENGERS", once per player per 5 s). Refused: a locked key (buzz, the unlock line), the gate
 *     open (a quiet buzz), within 1 s of the last change;
 *   - "NEW AT GATE 3: passenger runs!" to everyone when a banked run opens a key.
 *  Every machine (cosmetic, from replicated state; a late joiner gets the end state with no sound or flip):
 *   - the chosen key down 8 deg with SFX_DispatchKeyClunk, the others up; its Signal Blue lamp; the Gibby tape on locked
 *     keys; each card a 720 x 800 canvas render target on M_DispatchCard (Brightness 1.0 chosen, 0.7 the others, 0.6
 *     locked), redrawn and flipped (0.35 s, SFX_FlipClack) when its contents change;
 *   - the bell's plunger dip and SFX_DispatchBell, the buzz (multicasts, rate-limited by the server).
 *  Meshes and sockets by name (/Game/Art/FirstPlayable/Meshes/SM_Dispatch_*), engine-cube stand-ins while missing.
 */
UCLASS()
class TOTHEMOON_API ADispatchConsole : public AActor
{
	GENERATED_BODY()

public:

	ADispatchConsole();

	static constexpr int32 KeyCount = 3;

	/** The key's run type and word (0 FREIGHT Cargo, 1 PASSENGERS Passenger, 2 COMBO Mixed). */
	static EMissionRunType KeyRunType(int32 Index);
	static const TCHAR* KeyWord(int32 Index);
	/** "Freight", "Passengers", "Combo" (HUD lines). */
	static FString KeyTitle(int32 Index);
	static int32 KeyIndexForRunType(EMissionRunType RunType);

	/** The level's console, or null (any side). */
	static ADispatchConsole* Find(const UObject* WorldContextObject);

	/** Server (the game mode's auto-start): with a console in the level, the newest unlocked key's run type (a fresh
	 *  company: Cargo). False with no console (the level rule stands). */
	static bool PickSessionStartRunType(const UObject* WorldContextObject, EMissionRunType& OutRunType);

	/**
	 *  Any side: the contract's best possible gross before fuel, by the statement's rule (UPayoutComponent::BuildSummary's
	 *  best pay): each manifest crate this run carries in the level (UCargoItemComponent::IsCarriedOnRun; a mixed run's
	 *  oversize item: the best of the level's) at round(DeliveryPay x the pay multiplier), plus each roster passenger's
	 *  fare round(round(Fare x multiplier) x the Fine band). Bags pay nothing.
	 */
	static int32 ComputeBestPay(const UObject* WorldContextObject, EMissionRunType RunType, const UMissionTemplate* Template);

	/** Any side: the key's template (null = the built-in fallback for its run type). */
	const UMissionTemplate* GetKeyTemplate(int32 Index) const;

	/** Any side: the card view for a key. False for a bad index. */
	bool BuildCardView(int32 Index, FDispatchCardView& OutView) const;

	/** Any side: the chosen key from the director's run (SelectedTemplate, else the run type); -1 with no mission yet. */
	int32 GetSelectedKey() const;

	/** Any side: the HUD prompt for this player on a key (anchored at the key's Use_n, never over the card). */
	FText GetKeyPrompt(int32 Index, const APlayerController* User) const;

	/** Server: a key press by User (every rule here). */
	void ServerPressKey(int32 Index, APlayerController* User);

	/** Server: the key targets (tests press them). */
	ADispatchKeyTarget* GetKeyTarget(int32 Index) const { return KeyTargets.IsValidIndex(Index) ? KeyTargets[Index].Get() : nullptr; }

	// ---- Tests (any side): what this machine shows ----
	float GetShownKeyPitch(int32 Index) const { return ShownKeyPitch.IsValidIndex(Index) ? ShownKeyPitch[Index] : 0.0f; }
	bool IsLampLit(int32 Index) const { return LampLit.IsValidIndex(Index) && LampLit[Index]; }
	bool IsTapeShown(int32 Index) const;
	FString GetDrawnCardKey(int32 Index) const { return DrawnCardKey.IsValidIndex(Index) ? DrawnCardKey[Index] : FString(); }
	int32 GetCardFlipCount(int32 Index) const { return CardFlips.IsValidIndex(Index) ? CardFlips[Index] : 0; }
	/** True when the card's texture was last drawn as the chosen run (the Signal Blue border). */
	bool IsCardDrawnSelected(int32 Index) const { return DrawnSelected.IsValidIndex(Index) && DrawnSelected[Index]; }
	int32 GetClunkCount() const { return ClunkCount; }
	int32 GetBellCount() const { return BellCount; }
	int32 GetBuzzCount() const { return BuzzCount; }
	bool HasCardTexture(int32 Index) const { return CardTargets.IsValidIndex(Index) && CardTargets[Index] != nullptr; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	enum class EKeyFx : uint8 { Buzz = 0, BuzzQuiet = 1, Bell = 2 };

	/** Every machine: a one-shot at a key (the buzz, or the client's nudge with the bell). Reliable; the server
	 *  rate-limits it. A late joiner never gets an old one. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastKeyFx(uint8 Index, uint8 Fx);

	/** Server: the company changed (a banked run): a key that just opened gets its NEW AT GATE 3 line. */
	UFUNCTION()
	void HandleCompanyChanged();

	/** Swaps in the kit meshes and puts the keys, cards, lamps, tape and bell on the console's sockets. */
	void ApplyArt();

	/** Local: makes the card render targets and material instances (once the face mesh is there). */
	void EnsureCards();

	/** Local: draws a card's texture from its view. */
	void DrawCard(int32 Index, const FDispatchCardView& View);

	/** Server: tells every player Line (a [Mission] or [Company] notice). */
	void TellAll(const FString& Line) const;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TObjectPtr<UStaticMeshComponent> ConsoleMesh;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<USceneComponent>> KeyPivots;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<UStaticMeshComponent>> KeyMeshes;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<UStaticMeshComponent>> KeyLabels;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<UStaticMeshComponent>> Tapes;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<USceneComponent>> CardPivots;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<UStaticMeshComponent>> CardFaces;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<UStaticMeshComponent>> CardBacks;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TArray<TObjectPtr<UStaticMeshComponent>> Lamps;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TObjectPtr<UStaticMeshComponent> BellMesh;

	UPROPERTY(VisibleAnywhere, Category = "Dispatch")
	TObjectPtr<UStaticMeshComponent> PlungerMesh;

	/** Server-filled from the game mode (Cargo, Passenger, Mixed); null = that run type's built-in fallback. */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<UMissionTemplate>> KeyTemplates;

	/** Server: the spawned key targets. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ADispatchKeyTarget>> KeyTargets;

	// ---- Local (cosmetic) ----
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextureRenderTarget2D>> CardTargets;

	/** Each card's paper mask (R8): 1 on the paper, 0 on the header band, the field band and the border (S3-M1). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextureRenderTarget2D>> CardMasks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> CardMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CardBaseTexture;

	/** The cards' offline header face (Roboto Bold, Font_Dispatch_Header); null = the engine font. */
	UPROPERTY(Transient)
	TObjectPtr<UFont> HeaderFont;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LampOnMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LampOffMesh;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ClunkSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> BellSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> BuzzSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> FlipSound;

	TArray<float> ShownKeyPitch;
	TArray<double> NudgeUntil;
	TArray<bool> LampLit;
	/** The content each card's texture shows, the content waiting for the flip's half-turn, the flip's start (-1 none). */
	TArray<FString> DrawnCardKey;
	TArray<FString> PendingCardKey;
	/** Whether each card's texture was drawn as the chosen run: a selection change redraws it without a flip. */
	TArray<bool> DrawnSelected;
	TArray<double> FlipStartTime;
	TArray<int32> CardFlips;
	TArray<float> ShownBrightness;
	bool bSeeded = false;
	int32 SeenSelectedKey = -1;
	bool bSeenInHangar = false;
	double PlungerDipUntil = -1.0;
	/** The plunger's rest spot on the bell (the socket, or the stand-in offset). */
	FVector PlungerRest = FVector::ZeroVector;
	/** Each key's best pay, worked out once per template (the level's crates never change). */
	mutable TArray<int32> CachedBestPay;
	mutable TArray<TWeakObjectPtr<const UMissionTemplate>> CachedPayTemplate;
	mutable TArray<bool> bCachedPayValid;
	int32 ClunkCount = 0;
	int32 BellCount = 0;
	int32 BuzzCount = 0;
	bool bWarnedText = false;

	// ---- Server ----
	/** Last bell per player key (5 s each), the last run-type change (1 s), the last buzz (0.3 s). */
	TMap<FString, double> LastBellTime;
	double LastChangeTime = -100.0;
	double LastBuzzTime = -100.0;
	/** The unlocks last seen (the NEW AT GATE 3 line) and the company they belong to. */
	TArray<bool> SeenUnlocked;
	int32 SeenCompanySlot = -1;
	FString SeenCompanyName;
	bool bCompanyBound = false;
};
