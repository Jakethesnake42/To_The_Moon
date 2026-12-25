// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvaSuitComponent.generated.h"

class AEvaSuitLocker;
class APawn;
class UCanvas;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;

class UEvaSuitComponent;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnEvaSuitChanged, UEvaSuitComponent* /*Suit*/);

/**
 *  The space suit on a crew character (Docs/EVA_Plan.md "The suit", F6a). On AToTheMoonCharacter (every crew pawn).
 *
 *  Server: who wears a suit (bSuited, and the locker it came from). Put on and taken off at an AEvaSuitLocker (5 s / 3 s
 *  holds) or with EvaSuit. A pawn that leaves (drop, quit, destroyed) returns its suit to its locker (EndPlay); the
 *  tether goes back with physics-netcode's component.
 *  Every machine (from the replicated flag): the chest lamp (a steady Starlight light whenever suited), the backpack's
 *  Hazard Red triangle beacon (off = Ink; blinks 1 Hz, 0.7 s on, only while the wearer is adrift: ArtStyle "EVA (F6)",
 *  only red blinks), a placeholder helmet on the third-person body, and on the wearer's own screen the helmet frame
 *  (drawn by the HUD) and the wrist strip.
 *  Art (F6a, soft paths, the placeholders until imported): SM_Suit_Helmet, _Backpack, _ChestBox and _Belt on the crew
 *  body's HelmetSocket / BackpackSocket / ChestSocket / BeltSocket (skeleton sockets on head / spine_05 / spine_05 /
 *  pelvis, +X forward, +Z up) or, without them, at the art's stand-in heights on the body; the chest lamp lens
 *  (SM_Suit_ChestLamp_On, steady) on the chest box's Lamp, the beacon (SM_Suit_Beacon_Off/_On) on the backpack's Beacon,
 *  the suit's bay number (SM_Suit_Number_N on the backpack, SM_Suit_EarNumber_N on both ear discs). All owner-no-see. The
 *  wearer's own helmet is T_UI_HelmetFrame over the view (the drawn frame until it is imported).
 *  physics-netcode reads IsSuited (crossing the open hatch puts a suited pawn into EVA_Float) and GetWalkSpeedMultiplier
 *  (walk x0.8 while suited; put it in the predicted move, Docs/Gotchas.md). There is no sprint in the game yet: CanSprint
 *  is false while suited for whoever adds one.
 */
UCLASS(ClassGroup = (EVA), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UEvaSuitComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UEvaSuitComponent();

	/** The suit component on Actor (a crew character), or null. */
	static UEvaSuitComponent* Get(const AActor* Actor);

	/** Any side: wearing a suit (replicated). */
	UFUNCTION(BlueprintPure, Category = "EVA")
	bool IsSuited() const { return bSuited; }

	/** Any side: the walk speed factor (1, or the tuning's 0.8 while suited). For physics-netcode's predicted move. */
	UFUNCTION(BlueprintPure, Category = "EVA")
	float GetWalkSpeedMultiplier() const { return bSuited ? SuitedWalkMultiplier : 1.0f; }

	/** Any side: no sprint in a suit. */
	UFUNCTION(BlueprintPure, Category = "EVA")
	bool CanSprint() const { return !bSuited; }

	/** Any side: the locker this suit came from (null for a debug suit or no suit). */
	AEvaSuitLocker* GetSuitLocker() const { return SuitLocker; }

	/** Any side: the suit's number (its locker bay, 1-based; 0 = no suit or a debug suit). Replicated. */
	int32 GetSuitNumber() const { return SuitNumber; }

	/** Every machine that draws: the backpack art (sockets TetherPoint, Puff, Grab, Beacon), or null before it is imported
	 *  or while unsuited. For physics-netcode's tether hook and puff effects. */
	UStaticMeshComponent* GetBackpackMesh() const { return bSuited ? BackpackMesh.Get() : nullptr; }

	/** Server: put the suit on (from Locker, null = a debug suit) or take it off (it goes back to its locker). */
	void ServerSetSuited(bool bOn, AEvaSuitLocker* Locker, const TCHAR* Why);

	/** Any side: the suit went on or off (server when it happens, clients on replication). */
	FOnEvaSuitChanged OnSuitChanged;

	// ---- HUD (local, the viewing player's own pawn) ----

	/** The wrist strip: "TETHER 12/25 m  |  PUFFS 4/6  |  LOCKED", "UNCLIPPING... 60%", "ADRIFT: grab a rail ...",
	 *  "SUIT ON  |  clip on at the D-ring". False when Pawn is not suited. bOutDanger (Hazard Red) in the line's last 12 %
	 *  or adrift. */
	static bool BuildWristStrip(const APawn* Pawn, FString& OutLine, bool& bOutDanger);

	/** F6b: "  |  [RMB] let go" (the real Throw key, drawn as a key cap) while Pawn holds something. */
	static void AppendLetGoHint(const APawn* Pawn, FString& InOutLine);

	/** The helmet frame over the view while Pawn is suited (edge darkness, a band of rivets). No-op otherwise. */
	static void DrawHelmetFrame(UCanvas* Canvas, const APawn* Pawn);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_Suited();

	UFUNCTION()
	void OnRep_SuitNumber();

	/** Every machine: the bay number meshes from SuitNumber. */
	void ApplySuitNumber();

	/** Every machine: Part on the body's Socket (turned by SocketRotation there), else at FromFeet (actor frame, cm above
	 *  the feet) on the body. */
	void AttachSuitPart(UStaticMeshComponent* Part, FName Socket, const FVector& FromFeet,
		const FRotator& SocketRotation = FRotator::ZeroRotator) const;

	/** Every machine: the lamp, the helmet, the tick, the cached walk factor from bSuited. */
	void ApplySuited();

	/** Every machine: makes the chest lamp and the placeholder helmet (once). */
	void EnsureVisuals();

	UPROPERTY(ReplicatedUsing = OnRep_Suited)
	bool bSuited = false;

	UPROPERTY(Replicated)
	TObjectPtr<AEvaSuitLocker> SuitLocker;

	UPROPERTY(ReplicatedUsing = OnRep_SuitNumber)
	uint8 SuitNumber = 0;

	/** The crew body's skeleton sockets the suit parts go on (any missing one: the part sits at its fallback spot on the
	 *  body). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FName HelmetSocketName = TEXT("HelmetSocket");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FName BackpackSocketName = TEXT("BackpackSocket");

	/** F6e-3: the backpack's turn on BackpackSocket (deg, about its own up). ABP_Unarmed holds the Manny torso (pelvis to
	 *  spine_05) about 23 deg left of the actor's facing (21.5 walking, 23 idle and floating), and the jets push in the
	 *  actor's frame, so the pack is turned back to face the way the crew member does. ttm.EvaSuitYawTest measures it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	float BackpackSocketYawDeg = -23.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FName ChestSocketName = TEXT("ChestSocket");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FName BeltSocketName = TEXT("BeltSocket");

	/** Without the sockets: each part's pivot from the feet (cm, actor frame: +X forward), the art's stand-in body
	 *  (README "EVA": helmet Z 162, backpack 16 behind at Z 130, chest box 15 in front at Z 128, belt Z 98). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FVector HelmetFallback = FVector(0.0f, 0.0f, 162.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FVector BackpackFallback = FVector(-16.0f, 0.0f, 130.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FVector ChestFallback = FVector(15.0f, 0.0f, 128.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FVector BeltFallback = FVector(0.0f, 0.0f, 98.0f);

	/** Chest lamp colour (Starlight, steady). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FLinearColor ChestLampColor = FLinearColor(FColor(0xFF, 0xF6, 0xD8));

	/** The backpack beacon's light (Hazard Red) and where it sits (cm, actor frame: behind and above the shoulders). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FLinearColor BeaconColor = FLinearColor(FColor(0xE6, 0x39, 0x46));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look", meta = (ClampMin = "0"))
	float BeaconIntensity = 2500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FVector BeaconOffset = FVector(-32.0f, 0.0f, 62.0f);

	/** The beacon art (Docs/Art/EVA_Brief.md section 8), skipped until imported: the off (Ink) and lit (red) lens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	TSoftObjectPtr<UStaticMesh> BeaconOffMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	TSoftObjectPtr<UStaticMesh> BeaconOnMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look", meta = (ClampMin = "0"))
	float ChestLampIntensity = 1500.0f;

	/** Chest lamp offset from the capsule centre (cm, actor frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EVA|Look")
	FVector ChestLampOffset = FVector(30.0f, 0.0f, 45.0f);

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> ChestLamp;

	/** Placeholder helmet bubble on the body others see (owner no see). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HelmetMesh;

	/** The backpack beacon: the lens (a placeholder cone, or the art) and its red light (owner no see). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BeaconMesh;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> BeaconLight;

	/** The suit art on the body others see (owner no see; null until imported). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BackpackMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ChestBoxMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BeltMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ChestLampMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BackNumberMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> EarNumberLMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> EarNumberRMesh;

private:

	/** Cached on every suit change (from the airlock tuning). */
	float SuitedWalkMultiplier = 0.8f;

	/** Every machine: the beacon as last shown (lit). */
	bool bBeaconShownOn = false;

	/** Every machine: the beacon art meshes, if imported. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BeaconOffArt;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BeaconOnArt;
};
