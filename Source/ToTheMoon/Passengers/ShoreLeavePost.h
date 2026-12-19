// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Preflight/PreflightControlBase.h"
#include "ShoreLeavePost.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class USoundBase;

/**
 *  Stage 13: the shore leave post on the depot berth (Docs/PassengerExtras_Plan.md section 3; the look is
 *  Docs/Art/Brief_Stage13_Lounge.md sections 10 to 12). A 60s parking-meter pillar with two identical faces: the flip-card
 *  ABOARD counter (` 3/ 4`), the FREE TIME clock (`1:12`, a red RECALL card over it after the horn) and the Go Green
 *  ALL ABOARD lamp (lit only after the horn with everyone aboard). The red mushroom on top is the recall horn: Use,
 *  instant, any crew member, once per shore leave.
 *  With bIsRepeater it is the small plate over the inner door on the cabin side of bulkhead A instead: no button, the
 *  word card (ABOARD during shore leave; stage 8: SOULS ABOARD n in flight, from the manifest's SoulsAboard; blank
 *  otherwise) and the same five counter cards. It shows on every passenger and mixed run and hides on cargo runs.
 *
 *  Every machine: draws itself from UShoreLeaveComponent's replicated state four times a second (cards swap meshes on
 *  the brief's sockets, a clack per changed card). Before the art is imported, two text lines stand in for the cards.
 *  The post is shown (with collision) only while the depot exterior is showing on a run with a Shore Leave phase; do not
 *  tag it ShipExterior_Depot (the exterior switch would fight this rule).
 *  Server: Use sounds the horn (UShoreLeaveComponent::SoundHorn); the cap press replicates as a counter.
 *  Meshes: empty components fall back to the kit (/Game/Art/FirstPlayable/Meshes): SM_ShoreLeavePost,
 *  SM_ShoreLeavePost_HornCap, SM_ShoreLeavePost_Lamp_Off/_On, SM_Flip_Card_*, SM_Flip_Word_*, SM_Cabin_AboardRepeater.
 */
UCLASS()
class AShoreLeavePost : public APreflightControlBase
{
	GENERATED_BODY()

public:

	AShoreLeavePost();

	// IUseInteractable
	virtual FText GetUsePrompt() const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseStarted(APlayerController* User) override;
	virtual void OnUseCompleted(APlayerController* User) override;

	// IPreflightShipPart
	virtual void ResetForNewMission() override;

	virtual void Tick(float DeltaSeconds) override;

	/** Any side: where the horn bell is (the HornSpeaker socket, else over the post). False for the repeater or while the
	 *  post is hidden. */
	bool GetHornSpeakerLocation(FVector& OutLocation) const;

	/** Any side: the lounge is open: the depot exterior is showing and the run has a Shore Leave phase (passenger and
	 *  mixed runs). The post shows and the archway shutter is up. */
	static bool IsLoungeOpen(const UObject* WorldContextObject);

protected:

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsMovingPartActive() const override;

	/** The cabin plate over the inner door instead of the berth post: no button, the word card and five cards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave Post")
	bool bIsRepeater = false;

	/** How long the horn cap stays pressed after a Use (s; it sinks MovingActiveOffset, 2 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave Post", meta = (ClampMin = "0.05", Units = "Seconds"))
	float CapPressSeconds = 0.15f;

	/** The cards and texts are redrawn this often (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave Post", meta = (ClampMin = "0.05", Units = "Seconds"))
	float RefreshSeconds = 0.25f;

	/** The horn button's clunk (every machine). Empty: /Game/Audio/SFX/SFX_HornButton, else SFX_ButtonPress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave Post")
	TObjectPtr<USoundBase> ButtonSound;

	/** A card flipping (every machine, per changed card, slight random pitch). Empty: /Game/Audio/SFX/SFX_FlipClack if
	 *  it exists, else silent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore Leave Post")
	TObjectPtr<USoundBase> FlipClackSound;

	/** Stand-in for the ABOARD cards until the card meshes are imported ("ABOARD 3/4"). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shore Leave Post")
	TObjectPtr<UTextRenderComponent> CounterText;

	/** Stand-in for the clock cards ("FREE TIME 1:12", "RECALL"). Unused on the repeater. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shore Leave Post")
	TObjectPtr<UTextRenderComponent> ClockText;

	/** Stage 14b (Should, text first): the Turnaround's dock half on mixed runs ("CARGO 2/3", then "SIGNED"), drawn on
	 *  every machine from the replicated delivery receipt. Unused on the repeater and on runs that are not turnaround runs. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shore Leave Post")
	TObjectPtr<UTextRenderComponent> CargoText;

private:

	UFUNCTION()
	void OnRep_PressCount();

	/** Any side: what each seat shows now, and the text stand-ins. */
	void Refresh(bool bSilent);

	/** Any side: the card seats on the body mesh's sockets (once the body mesh is there). */
	void BuildCards();

	/** Any side: seat Index shows MeshName (None hides it); a clack if it changed. */
	void SetCard(int32 Index, FName MeshName, bool bSilent);

	UStaticMesh* FindKitMesh(FName MeshName);

	/** Bumped (server) on every press of the horn cap, so every machine sinks it. */
	UPROPERTY(ReplicatedUsing = OnRep_PressCount)
	uint8 PressCount = 0;

	/** The card seats: post faces A and B (Aboard 1-5, Clock 1-3, ClockWord, Lamp each); repeater Word, Card 1-5. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> CardSeats;

	TArray<FName> CardShown;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UStaticMesh>> KitMeshes;

	TSet<FName> MissingKitMeshes;

	uint8 ShownPressCount = 0;
	double CapDownUntil = -1.0;
	float RefreshAccumulator = 0.0f;
	bool bCardsBuilt = false;
	bool bShownLast = true;
	bool bVisibilityApplied = false;
	bool bCapWasDown = false;
};

/**
 *  Stage 13: the LOUNGE CLOSED roll-down shutter in the lounge archway (SM_Lounge_ArchShutter, its collision fills the
 *  opening). Down (shown, collision on) while the depot exterior shows on a run with no Shore Leave phase (cargo runs);
 *  up (hidden, no collision) on passenger and mixed runs and whenever the depot is not showing. Every machine decides from
 *  replicated state. Place it with the lounge set at the ship exterior transform; do not tag it ShipExterior_Depot.
 */
UCLASS()
class ALoungeShutter : public AActor
{
	GENERATED_BODY()

public:

	ALoungeShutter();

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	/** Empty: /Game/Art/FirstPlayable/Meshes/SM_Lounge_ArchShutter. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lounge Shutter")
	TObjectPtr<UStaticMeshComponent> ShutterMesh;

private:

	void Apply();

	bool bApplied = false;
	bool bDownLast = false;
};
