// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlipBoard.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class USoundBase;

/**
 *  Dome terminal T3 (Docs/DomeTerminal_Plan.md, "Under the dome"): the info pylon's four-faced split-flap board. It
 *  reads the crew's own flight on a mission ("GOPHER 7  FROM GIBBY FIELD" / "GATE 1  PASSENGERS" / "ARRIVED", then the
 *  shore leave countdown, RECALL, ALL ABOARD...), and a quiet welcome when there is no flight.
 *
 *  Every machine, cosmetic, not replicated: the text is rebuilt four times a second from replicated state only (the
 *  mission director's phase and run type, the arrival's destination name, the shore leave clock), so a late joiner
 *  reads the same board at once (the first read snaps, later changes flip). A changed character flips through the flap
 *  alphabet one flap per FlipStepSeconds, with a clack now and then.
 *
 *  Placing: put it where the pylon stands (it can be the pylon: BoardMesh falls back to SM_Dome_InfoPylon when that is
 *  imported). Its faces sit on the mesh's Board_N/E/S/W sockets, else on a ring of FallbackFaceRadiusCm at
 *  FallbackBoardHeightCm. Tag it ShipExterior_Depot with the rest of the dome so it shows only while docked.
 */
UCLASS(Blueprintable)
class AFlipBoard : public AActor
{
	GENERATED_BODY()

public:

	AFlipBoard();

	virtual void Tick(float DeltaSeconds) override;

	/** Any side: what the board is heading for, one string per row (for tests and the debug command). */
	const TArray<FString>& GetTargetRows() const { return TargetRows; }

	/** Any side: what the board shows now (mid-flip included). */
	FString GetShownRow(int32 Row) const;

	/** Any side: still flipping. */
	bool IsFlipping() const { return bFlipping; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flip Board")
	TObjectPtr<USceneComponent> Root;

	/** The pylon (or a board). Empty: SM_Dome_InfoPylon from the kit when it is imported, else nothing (text only). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Flip Board")
	TObjectPtr<UStaticMeshComponent> BoardMesh;

	/** Use the kit's SM_Dome_InfoPylon when BoardMesh has no mesh (off: a board placed on a pylon actor of its own). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board")
	bool bUseKitPylonMesh = true;

	/** The board's faces: one per socket found on BoardMesh (the brief's four). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board")
	TArray<FName> FaceSockets;

	/** With no sockets: this many faces on a ring around the actor, the first facing +X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "1", ClampMax = "8"))
	int32 FallbackFaceCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "0", Units = "Centimeters"))
	float FallbackFaceRadiusCm = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (Units = "Centimeters"))
	float FallbackBoardHeightCm = 240.0f;

	/** The text sits this far out from a socket (cm; along the socket's +X, which faces out of the board). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (Units = "Centimeters"))
	float FaceOutCm = 0.6f;

	/** Rows per face and their spacing; characters per row (padded or cut). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "1", ClampMax = "6"))
	int32 RowCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "1", Units = "Centimeters"))
	float RowSpacingCm = 11.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "1", Units = "Centimeters"))
	float TextSizeCm = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "4", ClampMax = "40"))
	int32 RowChars = 26;

	/** The figures' colour (Docs/ArtStyle.md: Starlight figures on Ink cards, never lit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board")
	FColor FigureColour = FColor(255, 246, 216);

	/** The flight's labels (level dressing: each station's board can read its own). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board|Labels")
	FString FlightCode = TEXT("GOPHER 7");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board|Labels")
	FString OriginName = TEXT("GIBBY FIELD");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board|Labels")
	FString GateName = TEXT("GATE 1");

	/** One flap per character per this (s): a full turn of the alphabet takes about 2 s at 0.045. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "0.01", Units = "Seconds"))
	float FlipStepSeconds = 0.045f;

	/** ARRIVED stays up this long after the docking latch (s, from the latch; the ARRIVING to ARRIVED flip takes about
	 *  2 s of it) before shore leave's clock takes the status row. 0: shore leave's row at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "0", Units = "Seconds"))
	float ArrivedHoldSeconds = 6.0f;

	/** How often the text is rebuilt from the replicated state (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board", meta = (ClampMin = "0.05", Units = "Seconds"))
	float RefreshSeconds = 0.25f;

	/** The flaps' rattle while flipping (at the board, at most every ClackIntervalSeconds). Empty: /Game/Audio/SFX/SFX_FlipClack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board|Sound")
	TObjectPtr<USoundBase> ClackSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board|Sound", meta = (ClampMin = "0.02", Units = "Seconds"))
	float ClackIntervalSeconds = 0.09f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flip Board|Sound", meta = (ClampMin = "0"))
	float ClackVolume = 0.35f;

private:

	void BuildFaces();
	void Refresh();
	void BuildTargetRows(TArray<FString>& OutRows) const;
	FString FitRow(const FString& Text) const;
	void ApplyShownText();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> RowTexts;	// face-major: Face * RowCount + Row

	TArray<FString> TargetRows;
	/** Per row, per character: the flap index shown now and the one it is heading for. */
	TArray<TArray<uint8>> ShownFlaps;
	TArray<TArray<uint8>> TargetFlaps;

	FTimerHandle RefreshTimerHandle;
	double FlipAccumulator = 0.0;
	double LastClackTime = -100.0;
	bool bFlipping = false;
	bool bHasSnapped = false;
};
