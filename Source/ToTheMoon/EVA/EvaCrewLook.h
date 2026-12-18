// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvaCrewLook.generated.h"

class UMaterialInterface;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UEvaSuitComponent;

/**
 *  F6d: a crew member's player colour on their body (Docs/Art/EVA_Brief.md section 22, Art/FirstPlayable/README.md
 *  "F6d"). On AToTheMoonCharacter. Cosmetic: every machine but a dedicated server, nothing replicated here (the colour is
 *  AToTheMoonPlayerState's, the suit flag UEvaSuitComponent's).
 *
 *  - Suited: the body (third person) and the first-person arms take the colour's body material on every slot; the moon
 *    boots, knee pads and gloves (third person, and a first-person pair on the arms' hands) are shown.
 *  - Unsuited: the body's own materials come back; the uniform's collar and cuffs are shown instead.
 *  - Every mesh on the character with a named F6d slot gets the colour's material for that slot: PlayerColour (body),
 *    PlayerTrim (trim), TetherPair (the tether's second colour), UniformBand and UniformPiping (the collar and cuffs). That
 *    covers the helmet crest, the backpack and chest box stripes and the tether segments (physics-netcode's cable
 *    instances) without either owner doing anything.
 *  Applied when the colour or the suit changes, and checked twice a second (a part or the cable made later, a late
 *  import). Missing meshes and materials are skipped quietly (F6d not imported yet: the imported default is Shuttle
 *  Orange anyway).
 *  The bone offsets are defaults for editor-operator to tune on BP_FirstPersonCharacter (this component's details).
 */
UCLASS(ClassGroup = (EVA), meta = (BlueprintSpawnableComponent))
class TOTHEMOON_API UEvaCrewLookComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UEvaCrewLookComponent();

	static UEvaCrewLookComponent* Get(const AActor* Actor);

	/** Every machine: show the current colour and suit state now. */
	void RefreshLook();

	/** Any side: the colour this pawn shows (its player's, or Shuttle Orange before one is assigned). */
	int32 GetShownColour() const;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Bones and offsets (tune in the editor; the parts' pivots are in README "F6d") ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName HandBoneL = TEXT("hand_l");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName HandBoneR = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName FootBoneL = TEXT("foot_l");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName FootBoneR = TEXT("foot_r");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName KneeBoneL = TEXT("calf_l");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName KneeBoneR = TEXT("calf_r");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName CollarBone = TEXT("neck_01");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName CuffBoneL = TEXT("lowerarm_l");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	FName CuffBoneR = TEXT("lowerarm_r");

	/** Each part's pose in its bone's frame. The mannequin's right-side bones are mirrored (their +X points back up the
	 *  limb), hence the 180 degree turns on the right; editor-operator tunes these by eye. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform GloveOffsetL = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform GloveOffsetR = FTransform(FRotator(0.0f, 180.0f, 0.0f));

	/** The first-person arms' gloves (FirstPersonMesh hand_l / hand_r). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform FirstPersonGloveOffsetL = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform FirstPersonGloveOffsetR = FTransform(FRotator(0.0f, 180.0f, 0.0f));

	/** The first-person gloves are scaled by this on top of their offsets, so the glove covers the arms' hand (the
	 *  first-person arms are a little bigger than the glove's hand). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets", meta = (ClampMin = "0.5", ClampMax = "3"))
	float FirstPersonGloveScale = 1.3f;

	/** Hidden on the first-person arms while suited, so the bare fingers don't poke out of the glove (each bone hides its
	 *  children; names the mesh doesn't have are skipped). The hand bones themselves stay: the gloves hang on them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Bones")
	TArray<FName> FirstPersonBonesHiddenWhileSuited = {
		TEXT("thumb_01_l"), TEXT("index_metacarpal_l"), TEXT("middle_metacarpal_l"), TEXT("ring_metacarpal_l"), TEXT("pinky_metacarpal_l"),
		TEXT("index_01_l"), TEXT("middle_01_l"), TEXT("ring_01_l"), TEXT("pinky_01_l"),
		TEXT("thumb_01_r"), TEXT("index_metacarpal_r"), TEXT("middle_metacarpal_r"), TEXT("ring_metacarpal_r"), TEXT("pinky_metacarpal_r"),
		TEXT("index_01_r"), TEXT("middle_01_r"), TEXT("ring_01_r"), TEXT("pinky_01_r") };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform BootOffsetL = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform BootOffsetR = FTransform(FRotator(0.0f, 180.0f, 0.0f));

	/** The calf bone starts at the knee: the pad a little down it, +X out of the knee. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform KneeOffsetL = FTransform(FVector(4.0f, 0.0f, 0.0f));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform KneeOffsetR = FTransform(FRotator(0.0f, 180.0f, 0.0f), FVector(-4.0f, 0.0f, 0.0f));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform CollarOffset = FTransform::Identity;

	/** The lower arm bone starts at the elbow: the cuff about 20 cm down it, just above the wrist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform CuffOffsetL = FTransform(FVector(20.0f, 0.0f, 0.0f));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew Look|Offsets")
	FTransform CuffOffsetR = FTransform(FRotator(0.0f, 180.0f, 0.0f), FVector(-20.0f, 0.0f, 0.0f));

private:

	UFUNCTION()
	void HandleSuitChanged(UEvaSuitComponent* Suit);

	/** Every machine: the parts (once each, when their mesh is imported), the body materials, the slot pass. */
	void ApplyLook();

	/** Every machine: a value that changes when anything ApplyLook depends on changes. */
	uint32 ComputeSignature() const;

	UStaticMeshComponent* MakePart(const TCHAR* Name, const TCHAR* MeshName, USkeletalMeshComponent* Body, FName Bone,
		const FTransform& Offset, bool bFirstPerson);

	void ApplyBodyMaterials(USkeletalMeshComponent* Body, TArray<TObjectPtr<UMaterialInterface>>& Saved, bool bSuited, int32 Colour);

	bool IsVisualMachine() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SuitParts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> UniformParts;

	/** The bodies' own (uniform) materials, saved before the first swap. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> SavedBodyMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> SavedArmsMaterials;

	uint32 AppliedSignature = 0;
	bool bSuitBound = false;

	/** The first-person fingers are hidden now (FirstPersonBonesHiddenWhileSuited). */
	bool bFirstPersonFingersHidden = false;
};
