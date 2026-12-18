// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HullCamMount.generated.h"

class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** The hull camera selector's positions (Docs/Art/EVA_Brief.md section 23). The values are M_HullCamScreen's Channel. */
UENUM(BlueprintType)
enum class EHullCamChannel : uint8
{
	Auto = 0	UMETA(DisplayName = "AUTO"),
	Door = 1	UMETA(DisplayName = "1 DOOR"),
	Tail = 2	UMETA(DisplayName = "2 TAIL"),
	Port = 3	UMETA(DisplayName = "3 PORT"),
	Stbd = 4	UMETA(DisplayName = "4 STBD"),
};

namespace TTMHullCam
{
	constexpr int32 ChannelCount = 5;

	/** "AUTO", "1 DOOR", ... */
	TOTHEMOON_API const TCHAR* ChannelLabel(EHullCamChannel Channel);
}

/**
 *  F6d: one fixed hull camera (Docs/Art/EVA_Brief.md section 23; the pilot's monitor, AHullCamMonitor, shows its view).
 *  Not replicated, scenery: every machine has the level's copy. Place four, one per channel, anywhere near their spot and
 *  set Channel; at BeginPlay (and with Snap To Hull in the editor) each moves itself onto its hull socket:
 *    1 DOOR: the boom (SM_ShipExt_HullCamBoom) on the fin's HullCamBoom socket, the camera on the boom's CamMount.
 *    2 TAIL: the fin's HullCam_Tail.  3 PORT / 4 STBD: the wings' HullCam_Port / HullCam_Stbd.
 *  It looks for the socket on every static mesh in the level and takes the one nearest to where it was placed. Without the
 *  socket (art not imported) it stays where it was placed (aim it by hand: +X is the view).
 *  The view starts at the camera mesh's Lens socket (+X along the view), else at the actor, with AimOffset on top
 *  (editor-operator tunes the aim per channel from a test shot).
 */
UCLASS()
class TOTHEMOON_API AHullCamMount : public AActor
{
	GENERATED_BODY()

public:

	AHullCamMount();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Editor: move onto the hull socket for this channel now. */
	UFUNCTION(CallInEditor, Category = "Hull Camera")
	void SnapToHull();

	EHullCamChannel GetChannel() const { return Channel; }

	/** Any side: where the picture is taken from (Lens socket, else the actor), +X along the view. */
	FTransform GetLensTransform() const;

	/** Horizontal field of view (degrees). */
	float GetFieldOfView() const;

	/** Any side: is Point in this camera's view and nearer than MaxRangeCm? (The brief's "the camera sees them".) */
	bool Sees(const FVector& Point, float MaxRangeCm) const;

	/** Any side: the mount for Channel in the world (1-4), or null. */
	static AHullCamMount* FindForChannel(const UObject* WorldContextObject, EHullCamChannel Channel);

protected:

	virtual void BeginPlay() override;

	/** The hull socket for this channel (HullCamBoom for DOOR, else HullCam_Tail / _Port / _Stbd). */
	FName GetHullSocket() const;

	/** Every machine: onto the nearest hull mesh's socket (true if found). */
	bool TrySnapToHull();

	void ApplyArt();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	TObjectPtr<USceneComponent> Root;

	/** The boom (1 DOOR only). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	TObjectPtr<UStaticMeshComponent> BoomMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	TObjectPtr<UStaticMeshComponent> CameraMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	EHullCamChannel Channel = EHullCamChannel::Door;

	/** Move onto the hull socket at BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	bool bSnapToHull = true;

	/** Turns the camera on its socket (degrees; pitch down is negative). The brief's review: 1 DOOR further down, 4 STBD
	 *  about 5 degrees less inboard. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera")
	FRotator AimOffset = FRotator::ZeroRotator;

	/** Horizontal field of view; 0 = the brief's (1 DOOR 80, the others 70). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera", meta = (ClampMin = "0", ClampMax = "170"))
	float FieldOfViewDeg = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Art")
	TSoftObjectPtr<UStaticMesh> CameraMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Camera|Art")
	TSoftObjectPtr<UStaticMesh> BoomMeshAsset;
};
