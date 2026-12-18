// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaCrewLook.h"
#include "EVA/EvaSuitColours.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "ToTheMoonCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInterface.h"

namespace TTMCrewLookLocal
{
	/** The parts, in SuitParts / UniformParts order. */
	enum ECrewLookSuitPart : int32
	{
		CrewGloveL, CrewGloveR, CrewFirstGloveL, CrewFirstGloveR, CrewBootL, CrewBootR, CrewKneeL, CrewKneeR, CrewSuitPartCount
	};
	enum ECrewLookUniformPart : int32
	{
		CrewCollar, CrewCuffL, CrewCuffR, CrewUniformPartCount
	};

	/** How often the look checks whether anything it depends on changed (s). */
	constexpr float CrewLookCheckSeconds = 0.5f;
}

UEvaCrewLookComponent::UEvaCrewLookComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = TTMCrewLookLocal::CrewLookCheckSeconds;
	SetIsReplicatedByDefault(false);
}

UEvaCrewLookComponent* UEvaCrewLookComponent::Get(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UEvaCrewLookComponent>() : nullptr;
}

bool UEvaCrewLookComponent::IsVisualMachine() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer;
}

int32 UEvaCrewLookComponent::GetShownColour() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const int32 Colour = TTMSuitColours::GetColourOf(Pawn ? Pawn->GetPlayerState() : nullptr);
	return TTMSuitColours::IsValidIndex(Colour) ? Colour : TTMSuitColours::DefaultIndex;
}

void UEvaCrewLookComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!IsVisualMachine())
	{
		SetComponentTickEnabled(false);
		return;
	}
	SuitParts.SetNum(TTMCrewLookLocal::CrewSuitPartCount);
	UniformParts.SetNum(TTMCrewLookLocal::CrewUniformPartCount);
	// The bodies' own materials, before any swap (a late joiner sees a suited pawn: still the uniform's at this point)
	if (const AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(GetOwner()))
	{
		if (const USkeletalMeshComponent* Body = Character->GetMesh())
		{
			SavedBodyMaterials = Body->GetMaterials();
		}
		if (const USkeletalMeshComponent* Arms = Character->GetFirstPersonMesh())
		{
			SavedArmsMaterials = Arms->GetMaterials();
		}
	}
	if (UEvaSuitComponent* Suit = UEvaSuitComponent::Get(GetOwner()))
	{
		Suit->OnSuitChanged.AddUObject(this, &UEvaCrewLookComponent::HandleSuitChanged);
		bSuitBound = true;
	}
	RefreshLook();
}

void UEvaCrewLookComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bSuitBound)
	{
		if (UEvaSuitComponent* Suit = UEvaSuitComponent::Get(GetOwner()))
		{
			Suit->OnSuitChanged.RemoveAll(this);
		}
		bSuitBound = false;
	}
	for (TArray<TObjectPtr<UStaticMeshComponent>>* Parts : { &SuitParts, &UniformParts })
	{
		for (TObjectPtr<UStaticMeshComponent>& Part : *Parts)
		{
			if (Part)
			{
				Part->DestroyComponent();
				Part = nullptr;
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UEvaCrewLookComponent::HandleSuitChanged(UEvaSuitComponent* Suit)
{
	RefreshLook();
}

void UEvaCrewLookComponent::RefreshLook()
{
	if (!IsVisualMachine() || !HasBegunPlay())
	{
		return;
	}
	ApplyLook();
	AppliedSignature = ComputeSignature();
}

void UEvaCrewLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (ComputeSignature() != AppliedSignature)
	{
		RefreshLook();
	}
}

uint32 UEvaCrewLookComponent::ComputeSignature() const
{
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(GetOwner());
	uint32 Hash = HashCombine(GetTypeHash(GetShownColour()), GetTypeHash(Suit && Suit->IsSuited()));
	// The meshes on the character (a suit part or the cable made later, a placeholder swapped for the art)
	if (const AActor* Owner = GetOwner())
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			Hash = HashCombine(Hash, GetTypeHash(Mesh->GetStaticMesh()));
		}
	}
	// A material imported mid-session
	Hash = HashCombine(Hash, GetTypeHash(TTMSuitColours::LoadMaterial(GetShownColour(), TTMSuitColours::ESlotRole::Body)));
	return Hash;
}

UStaticMeshComponent* UEvaCrewLookComponent::MakePart(const TCHAR* Name, const TCHAR* MeshName, USkeletalMeshComponent* Body, FName Bone,
	const FTransform& Offset, bool bFirstPerson)
{
	UStaticMesh* Mesh = TTMEva::LoadEvaArt(MeshName);
	AActor* Owner = GetOwner();
	if (!Mesh || !Body || !Owner)
	{
		return nullptr;
	}
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner, Name);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(!bFirstPerson);
	if (bFirstPerson)
	{
		// In your own hands: only you see it, drawn with the arms' first-person projection
		Part->SetOnlyOwnerSee(true);
		Part->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	}
	else
	{
		Part->SetOwnerNoSee(true);
	}
	const bool bBone = !Bone.IsNone() && Body->DoesSocketExist(Bone);
	Part->SetupAttachment(Body, bBone ? Bone : NAME_None);
	Part->SetRelativeTransform(Offset);
	Part->RegisterComponent();
	if (!bBone)
	{
		UE_LOG(LogEVA, Warning, TEXT("[EVA] %s: no bone %s on %s for %s."), *GetNameSafe(Owner), *Bone.ToString(), *GetNameSafe(Body), MeshName);
	}
	return Part;
}

void UEvaCrewLookComponent::ApplyBodyMaterials(USkeletalMeshComponent* Body, TArray<TObjectPtr<UMaterialInterface>>& Saved, bool bSuited, int32 Colour)
{
	if (!Body)
	{
		return;
	}
	UMaterialInterface* SuitMaterial = bSuited ? TTMSuitColours::LoadMaterial(Colour, TTMSuitColours::ESlotRole::Body) : nullptr;
	const int32 Slots = Body->GetNumMaterials();
	for (int32 Slot = 0; Slot < Slots; ++Slot)
	{
		// Suited: the whole body is the suit. Unsuited (or the suit material not imported): the body's own material
		UMaterialInterface* Wanted = SuitMaterial ? SuitMaterial : (Saved.IsValidIndex(Slot) ? Saved[Slot].Get() : nullptr);
		if (Wanted && Body->GetMaterial(Slot) != Wanted)
		{
			Body->SetMaterial(Slot, Wanted);
		}
	}
}

void UEvaCrewLookComponent::ApplyLook()
{
	using namespace TTMCrewLookLocal;
	using namespace TTMSuitColours;

	AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
	const bool bSuited = Suit && Suit->IsSuited();
	const int32 Colour = GetShownColour();
	USkeletalMeshComponent* Body = Character->GetMesh();
	USkeletalMeshComponent* Arms = Character->GetFirstPersonMesh();

	// The parts, each once its mesh is imported
	struct FPartSpec
	{
		TObjectPtr<UStaticMeshComponent>* Slot;
		const TCHAR* Name;
		const TCHAR* Mesh;
		USkeletalMeshComponent* Body;
		FName Bone;
		FTransform Offset;
		bool bFirstPerson;
	};
	// The first-person gloves a bit bigger, so they cover the arms' hands
	FTransform FirstGloveL = FirstPersonGloveOffsetL;
	FTransform FirstGloveR = FirstPersonGloveOffsetR;
	FirstGloveL.SetScale3D(FirstGloveL.GetScale3D() * FirstPersonGloveScale);
	FirstGloveR.SetScale3D(FirstGloveR.GetScale3D() * FirstPersonGloveScale);
	const FPartSpec Specs[] = {
		{ &SuitParts[CrewGloveL],      TEXT("CrewGloveL"),      TEXT("SM_Suit_Glove_L"),  Body, HandBoneL,  GloveOffsetL,            false },
		{ &SuitParts[CrewGloveR],      TEXT("CrewGloveR"),      TEXT("SM_Suit_Glove_R"),  Body, HandBoneR,  GloveOffsetR,            false },
		{ &SuitParts[CrewFirstGloveL], TEXT("CrewFirstGloveL"), TEXT("SM_Suit_Glove_L"),  Arms, HandBoneL,  FirstGloveL,             true },
		{ &SuitParts[CrewFirstGloveR], TEXT("CrewFirstGloveR"), TEXT("SM_Suit_Glove_R"),  Arms, HandBoneR,  FirstGloveR,             true },
		{ &SuitParts[CrewBootL],       TEXT("CrewBootL"),       TEXT("SM_Suit_Boot_L"),   Body, FootBoneL,  BootOffsetL,             false },
		{ &SuitParts[CrewBootR],       TEXT("CrewBootR"),       TEXT("SM_Suit_Boot_R"),   Body, FootBoneR,  BootOffsetR,             false },
		{ &SuitParts[CrewKneeL],       TEXT("CrewKneeL"),       TEXT("SM_Suit_KneePad"),  Body, KneeBoneL,  KneeOffsetL,             false },
		{ &SuitParts[CrewKneeR],       TEXT("CrewKneeR"),       TEXT("SM_Suit_KneePad"),  Body, KneeBoneR,  KneeOffsetR,             false },
		{ &UniformParts[CrewCollar],   TEXT("CrewCollar"),      TEXT("SM_Uniform_Collar"), Body, CollarBone, CollarOffset,           false },
		{ &UniformParts[CrewCuffL],    TEXT("CrewCuffL"),       TEXT("SM_Uniform_Cuff"),  Body, CuffBoneL,  CuffOffsetL,             false },
		{ &UniformParts[CrewCuffR],    TEXT("CrewCuffR"),       TEXT("SM_Uniform_Cuff"),  Body, CuffBoneR,  CuffOffsetR,             false },
	};
	for (const FPartSpec& Spec : Specs)
	{
		if (!*Spec.Slot && Spec.Body)
		{
			*Spec.Slot = MakePart(Spec.Name, Spec.Mesh, Spec.Body, Spec.Bone, Spec.Offset, Spec.bFirstPerson);
		}
	}
	// Suit parts while suited; the uniform's collar and cuffs while not
	for (UStaticMeshComponent* Part : SuitParts)
	{
		if (Part)
		{
			Part->SetVisibility(bSuited);
		}
	}
	for (UStaticMeshComponent* Part : UniformParts)
	{
		if (Part)
		{
			Part->SetVisibility(!bSuited);
		}
	}

	ApplyBodyMaterials(Body, SavedBodyMaterials, bSuited, Colour);
	ApplyBodyMaterials(Arms, SavedArmsMaterials, bSuited, Colour);

	// The first-person arms' fingers hidden while the gloves are on (only once the glove art is there to cover the hand)
	const bool bHideFingers = bSuited && SuitParts[CrewFirstGloveL] && SuitParts[CrewFirstGloveR];
	if (Arms && bHideFingers != bFirstPersonFingersHidden)
	{
		bFirstPersonFingersHidden = bHideFingers;
		for (const FName& Bone : FirstPersonBonesHiddenWhileSuited)
		{
			if (Arms->GetBoneIndex(Bone) == INDEX_NONE)
			{
				continue;
			}
			if (bHideFingers)
			{
				Arms->HideBoneByName(Bone, EPhysBodyOp::PBO_None);
			}
			else
			{
				Arms->UnHideBoneByName(Bone);
			}
		}
	}

	// Every named F6d slot on the character: suit parts (crest, pack and box stripes, gloves, boots, knees), the cable
	// (physics-netcode's instances) and the uniform bands
	struct FSlotRole
	{
		FName Slot;
		ESlotRole Role;
	};
	const FSlotRole Roles[] = {
		{ SlotPlayerColour(), ESlotRole::Body },
		{ SlotPlayerTrim(), ESlotRole::Trim },
		{ SlotTetherPair(), ESlotRole::Pair },
		{ SlotUniformBand(), ESlotRole::Band },
		{ SlotUniformPiping(), ESlotRole::Piping },
	};
	UMaterialInterface* Materials[UE_ARRAY_COUNT(Roles)];
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Roles); ++Index)
	{
		Materials[Index] = LoadMaterial(Colour, Roles[Index].Role);
	}
	TInlineComponentArray<UStaticMeshComponent*> Meshes(Character);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (!Mesh->GetStaticMesh())
		{
			continue;
		}
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Roles); ++Index)
		{
			const int32 Slot = Materials[Index] ? Mesh->GetMaterialIndex(Roles[Index].Slot) : INDEX_NONE;
			if (Slot != INDEX_NONE && Mesh->GetMaterial(Slot) != Materials[Index])
			{
				Mesh->SetMaterial(Slot, Materials[Index]);
			}
		}
	}
}
