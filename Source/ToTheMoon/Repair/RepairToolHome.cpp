// Copyright Epic Games, Inc. All Rights Reserved.

#include "Repair/RepairToolHome.h"
#include "Repair/RepairTool.h"
#include "Repair/PatchPlateTool.h"
#include "Repair/ExtinguisherTool.h"
#include "Repair/ShipRepairComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Physics/HoseTetherComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "RepairToolHome"

namespace TTMRepairHomeLocal
{
	const TCHAR* const RepairHomeCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FColor RepairHomeLabelInk(0x1E, 0x22, 0x2B);

	FRepairToolHook MakeRepairHook(TSubclassOf<ARepairTool> ToolClass, const FRotator& Rotation, const FVector& Location,
		const TCHAR* Socket, const FRotator& ArtRotation)
	{
		FRepairToolHook Hook;
		Hook.ToolClass = ToolClass;
		Hook.Transform = FTransform(Rotation, Location);
		Hook.Socket = FName(Socket);
		Hook.ArtRotation = ArtRotation;
		return Hook;
	}

	TSoftObjectPtr<UStaticMesh> RepairHomeArtMesh(const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name));
	}

	const FName RepairLockerCableSocket(TEXT("CableOutlet"));
	const FName RepairLockerReelSocket(TEXT("Reel"));
}

ARepairToolHome::ARepairToolHome()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> HomeCube(TTMRepairHomeLocal::RepairHomeCubePath);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(HomeCube.Get());
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(6.0f);
	Label->SetTextRenderColor(TTMRepairHomeLocal::RepairHomeLabelInk);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCanEverAffectNavigation(false);
}

void ARepairToolHome::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyHomeArt();
}

void ARepairToolHome::ApplyHomeArt()
{
	if (bBodyArt || !Body || ArtBodyMesh.IsNull())
	{
		return;
	}
	UStaticMesh* Art = TTMFlightDeckAssets::LoadMeshIfPresent(ArtBodyMesh);
	if (!Art)
	{
		return;	// not imported yet: the placeholder box and label stay
	}
	Body->SetStaticMesh(Art);
	Body->SetRelativeTransform(FTransform::Identity);
	if (Label)
	{
		Label->SetVisibility(false);
	}
	bBodyArt = true;
	OnHomeArtApplied();
}

FTransform ARepairToolHome::GetHookWorldTransform(int32 HookIndex, const ARepairTool* Tool) const
{
	if (!Hooks.IsValidIndex(HookIndex))
	{
		return GetActorTransform();
	}
	const FRepairToolHook& Hook = Hooks[HookIndex];
	if (bBodyArt && Body && !Hook.Socket.IsNone() && Body->DoesSocketExist(Hook.Socket))
	{
		const FTransform At = Body->GetSocketTransform(Hook.Socket, RTS_World);
		return FTransform(At.GetRotation(), At.GetLocation());
	}
	FTransform Local = Hook.Transform;
	if (Tool && Tool->UsesArtMesh())
	{
		Local.SetRotation(Hook.ArtRotation.Quaternion());
	}
	const FTransform World = Local * GetActorTransform();
	return FTransform(World.GetRotation(), World.GetLocation());
}

void ARepairToolHome::BeginPlay()
{
	// The art body (and so the hook sockets) before the tools spawn
	ApplyHomeArt();
	Super::BeginPlay();

	if (HasAuthority())
	{
		Tools.SetNum(Hooks.Num());
		ResetTools(TEXT("begin play"));
	}
}

ARepairTool* ARepairToolHome::SpawnToolForHook(int32 HookIndex)
{
	UWorld* World = GetWorld();
	if (!World || !Hooks.IsValidIndex(HookIndex) || !Hooks[HookIndex].ToolClass)
	{
		return nullptr;
	}
	const FTransform HookWorld = GetHookWorldTransform(HookIndex, nullptr);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	ARepairTool* Tool = World->SpawnActor<ARepairTool>(Hooks[HookIndex].ToolClass, FTransform(HookWorld.GetRotation(), HookWorld.GetLocation()), Params);
	if (!Tool)
	{
		UE_LOG(LogShipRepair, Warning, TEXT("[Repair] %s could not spawn %s for hook %d."), *GetName(), *GetNameSafe(Hooks[HookIndex].ToolClass.Get()), HookIndex);
		return nullptr;
	}
	// The hook for this tool as it came out (its art may turn it on a placeholder hook)
	Tool->SetHome(this, GetHookWorldTransform(HookIndex, Tool));
	Tool->ReturnHome(TEXT("spawned"));
	OnToolSpawned(HookIndex, Tool);
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s hook %d: %s."), *GetName(), HookIndex, *Tool->GetName());
	return Tool;
}

void ARepairToolHome::ResetTools(const TCHAR* Why)
{
	if (!HasAuthority())
	{
		return;
	}
	Tools.SetNum(Hooks.Num());
	for (int32 Index = 0; Index < Hooks.Num(); ++Index)
	{
		ARepairTool* Tool = Tools[Index];
		if (!IsValid(Tool))
		{
			// Gone (destroyed, or never spawned): a new one on the hook (F5.2: MissionStart replaces lost tools)
			Tools[Index] = SpawnToolForHook(Index);
			continue;
		}
		Tool->ReturnHome(Why);
		Tool->Refill();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The repair locker

ARepairLocker::ARepairLocker()
{
	using namespace TTMRepairHomeLocal;

	DebugTag = TEXT("LOCKER");
	// Placeholder: a 30 x 120 x 200 cm grey box against the wall (+X is the cabin side); tools hang in front of it
	Body->SetRelativeLocation(FVector(-15.0f, 0.0f, 100.0f));
	Body->SetRelativeScale3D(FVector(0.3f, 1.2f, 2.0f));
	Label->SetRelativeLocation(FVector(1.0f, 0.0f, 202.0f));
	Label->SetText(LOCTEXT("LockerLabel", "REPAIR LOCKER"));

	// 3 plates on the rack (face out along +X), the welder, the tape, the wrench. On the art locker each hangs on its
	// Home_* socket; the last rotator is the art tool's pose on this placeholder box (+X its working end)
	const FRotator PlateFacingOut(-90.0f, 0.0f, 0.0f);
	const FRotator ArtUp(90.0f, 0.0f, 0.0f);
	Hooks.Add(MakeRepairHook(APatchPlateTool::StaticClass(), PlateFacingOut, FVector(8.0f, -30.0f, 80.0f), TEXT("Home_Plate_1"), FRotator::ZeroRotator));
	Hooks.Add(MakeRepairHook(APatchPlateTool::StaticClass(), PlateFacingOut, FVector(12.0f, -30.0f, 80.0f), TEXT("Home_Plate_2"), FRotator::ZeroRotator));
	Hooks.Add(MakeRepairHook(APatchPlateTool::StaticClass(), PlateFacingOut, FVector(16.0f, -30.0f, 80.0f), TEXT("Home_Plate_3"), FRotator::ZeroRotator));
	Hooks.Add(MakeRepairHook(AWelderTool::StaticClass(), FRotator::ZeroRotator, FVector(14.0f, 28.0f, 110.0f), TEXT("Home_Welder"), ArtUp));
	Hooks.Add(MakeRepairHook(ADuctTapeTool::StaticClass(), FRotator(0.0f, 0.0f, 90.0f), FVector(12.0f, 46.0f, 60.0f), TEXT("Home_Tape"), FRotator::ZeroRotator));
	Hooks.Add(MakeRepairHook(AWrenchTool::StaticClass(), FRotator::ZeroRotator, FVector(10.0f, 40.0f, 150.0f), TEXT("Home_Wrench"), ArtUp));
	ArtBodyMesh = RepairHomeArtMesh(TEXT("SM_RepairLocker"));
	ReelMesh = RepairHomeArtMesh(TEXT("SM_RepairLocker_Reel"));
	Reel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Reel"));
	Reel->SetupAttachment(Body);
	Reel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Reel->SetCanEverAffectNavigation(false);
	Reel->SetVisibility(false);

	// The SHIP POWER outlet the welder's cable runs from
	WelderCable = CreateDefaultSubobject<UHoseTetherComponent>(TEXT("WelderCable"));
	WelderCable->SetupAttachment(Root);
	WelderCable->SetRelativeLocation(FVector(4.0f, 28.0f, 70.0f));
	// physics-netcode's cord feel; it plugs into the welder's "CablePoint" socket (else "Hose", else the placeholder's back
	// end: the offset comes from the welder, where the placeholder's scale is set)
	FHoseTetherFeel CableFeel = FHoseTetherFeel::WelderCable();
	CableFeel.LocalOffset = AWelderTool::GetPlaceholderCableEnd();
	WelderCable->ApplyFeel(CableFeel);
}

void ARepairLocker::OnHomeArtApplied()
{
	using namespace TTMRepairHomeLocal;
	// The art's outlet and reel (the cable leaves the board at CableOutlet)
	if (WelderCable && Body->DoesSocketExist(RepairLockerCableSocket))
	{
		WelderCable->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, RepairLockerCableSocket);
		WelderCable->SetRelativeTransform(FTransform::Identity);
	}
	UStaticMesh* ReelArt = TTMFlightDeckAssets::LoadMeshIfPresent(ReelMesh);
	if (Reel && ReelArt && Body->DoesSocketExist(RepairLockerReelSocket))
	{
		Reel->SetStaticMesh(ReelArt);
		Reel->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, RepairLockerReelSocket);
		Reel->SetRelativeTransform(FTransform::Identity);
		Reel->SetVisibility(true);
	}
}

void ARepairLocker::BeginPlay()
{
	// The cable length before the welder is spawned and tethered (Super spawns the tools)
	if (HasAuthority() && WelderCable)
	{
		const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		WelderCable->SetMaxLengthCm(Repair ? Repair->GetTuning().WelderCableCm : 900.0f);
		TautReleaseHandle = WelderCable->OnTautRelease.AddUObject(this, &ARepairLocker::HandleCableTautRelease);
	}
	Super::BeginPlay();
}

void ARepairLocker::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (WelderCable)
	{
		WelderCable->OnTautRelease.Remove(TautReleaseHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ARepairLocker::HandleCableTautRelease(UHoseTetherComponent* Tether)
{
	const AActor* Welder = Tether ? Tether->GetTetheredActor() : nullptr;
	UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (Welder && Repair)
	{
		Repair->ServerPlaySfx(TEXT("CableYank"), Welder->GetActorLocation());
	}
}

void ARepairLocker::OnToolSpawned(int32 HookIndex, ARepairTool* Tool)
{
	if (WelderCable && Tool && Tool->GetToolKind() == ERepairToolKind::Welder)
	{
		const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		WelderCable->SetMaxLengthCm(Repair ? Repair->GetTuning().WelderCableCm : 900.0f);
		WelderCable->SetTetheredActor(Tool);
	}
}

ARepairLocker* ARepairLocker::FindCableFor(const AActor* Tool)
{
	UWorld* World = Tool ? Tool->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ARepairLocker> It(World); It; ++It)
	{
		if (It->WelderCable && It->WelderCable->GetTetheredActor() == Tool)
		{
			return *It;
		}
	}
	return nullptr;
}

bool ARepairLocker::GetCableLength(float& OutDistanceCm, float& OutMaxCm) const
{
	if (!WelderCable || !WelderCable->GetTetheredActor())
	{
		return false;
	}
	OutDistanceCm = WelderCable->GetDistanceCm();
	OutMaxCm = WelderCable->GetMaxLengthCm();
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Extinguisher bracket

AExtinguisherBracket::AExtinguisherBracket()
{
	using namespace TTMRepairHomeLocal;

	DebugTag = TEXT("EXT");
	// Placeholder: a small clamp on the wall, the can standing in it
	Body->SetRelativeLocation(FVector(4.0f, 0.0f, 30.0f));
	Body->SetRelativeScale3D(FVector(0.08f, 0.22f, 0.06f));
	Label->SetRelativeLocation(FVector(1.0f, 0.0f, 72.0f));
	Label->SetText(LOCTEXT("BracketLabel", "FIRE"));

	Hooks.Add(MakeRepairHook(AExtinguisherTool::StaticClass(), FRotator::ZeroRotator, FVector(18.0f, 0.0f, 40.0f), TEXT("Home_Extinguisher"), FRotator::ZeroRotator));
	ArtBodyMesh = RepairHomeArtMesh(TEXT("SM_Tool_ExtinguisherBracket"));
}

#undef LOCTEXT_NAMESPACE
