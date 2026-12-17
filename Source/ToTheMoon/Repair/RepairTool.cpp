// Copyright Epic Games, Inc. All Rights Reserved.

#include "Repair/RepairTool.h"
#include "Repair/ShipRepairComponent.h"
#include "Repair/RepairSfxSubsystem.h"
#include "Repair/RepairToolHome.h"
#include "EVA/EvaJobTypes.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/AudioComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "RepairTool"

namespace TTMRepairToolLocal
{
	/** The engine's placeholder shapes (100 cm across); the art replaces them through a Blueprint child. */
	const TCHAR* const ToolCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const ToolCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** The welder's Tip socket (the brief), and where the tip is on the placeholder cylinder (mesh units: +Z end). */
	const FName WelderTipSocket(TEXT("Tip"));
	const FVector WelderTipPlaceholder(0.0f, 0.0f, 50.0f);

	/** The placeholder welder: the engine cylinder (100 cm along +Z, pivot centred) scaled to a 45 cm torch, and the
	 *  cable's end on it (its back end, mesh units; the tether applies the scale). Change them together. */
	const FVector WelderPlaceholderScale(0.08f, 0.08f, 0.45f);
	const FVector WelderCablePlaceholder(0.0f, 0.0f, -50.0f);

	/** The real welder's cable sockets (the brief's CablePoint, else the hose tether's fallback Hose). */
	const FName WelderCableSocket(TEXT("CablePoint"));
	const FName WelderCableFallbackSocket(TEXT("Hose"));

	/** The welder's CABLE dial needle: yaw -135 (no slack) to +135 (all slack) about the Needle socket's +Z. */
	const FName WelderNeedleSocket(TEXT("Needle"));
	const float ToolNeedleMinYawDeg = -135.0f;
	const float ToolNeedleSpanDeg = 270.0f;

	/** Arc crackles: a random variant every 0.3-0.8 s over the buzz (Art/Audio/README.md). */
	const float WelderCrackleMinSeconds = 0.3f;
	const float WelderCrackleMaxSeconds = 0.8f;
	const int32 WelderCrackleVariants = 4;

	/** "/Game/Art/FirstPlayable/Meshes/<Name>" as a soft mesh (missing = the placeholder stays). */
	TSoftObjectPtr<UStaticMesh> ToolArtMesh(const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name));
	}
}

ARepairTool::ARepairTool()
{
	// A tool is never a dent-able cargo crate
	HardImpactThresholdOverrideCmS = 0.0f;
	SecuredGrabRefusal = TEXT("On its hook");
	MaxDepenetrationSpeedCmS = 150.0f;
	MaxLinearSpeedCmS = 1500.0f;
	LinearDamping = 0.2f;
	AngularDamping = 0.8f;
}

void ARepairTool::SetPlaceholderMesh(UStaticMesh* Mesh, const FVector& Scale)
{
	if (CrateMesh && Mesh)
	{
		CrateMesh->SetStaticMesh(Mesh);
		CrateMesh->SetRelativeScale3D(Scale);
	}
	bContinuousCollision = true;
}

bool ARepairTool::IsPlaceholderMesh(const UStaticMesh* Mesh)
{
	return Mesh && Mesh->GetPathName().StartsWith(TEXT("/Engine/BasicShapes/"));
}

void ARepairTool::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyToolArt();
}

void ARepairTool::ApplyToolArt()
{
	if (bUsesArtMesh || !CrateMesh)
	{
		return;
	}
	const UStaticMesh* Current = CrateMesh->GetStaticMesh();
	if (!Current || IsPlaceholderMesh(Current))
	{
		UStaticMesh* Art = ArtMesh.IsNull() ? nullptr : TTMFlightDeckAssets::LoadMeshIfPresent(ArtMesh);
		if (!Art)
		{
			return;	// not imported yet: the placeholder, its scale and its offsets stay
		}
		// The art is built at its real size with the pivot at the grip: the placeholder's scale goes
		CrateMesh->SetStaticMesh(Art);
		CrateMesh->SetRelativeScale3D(FVector::OneVector);
	}
	bUsesArtMesh = true;
	if (!HeldAimAxis.IsNearlyZero())
	{
		HeldAimAxis = ArtAimAxis;
		HeldAimUp = ArtAimUp;
	}
	OnToolArtApplied();
}

UStaticMeshComponent* ARepairTool::MakeToolPart(const TCHAR* Name)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(CrateMesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetVisibility(false);
	return Part;
}

void ARepairTool::PlaceToolPart(UStaticMeshComponent* Part, const TSoftObjectPtr<UStaticMesh>& Mesh, FName Socket)
{
	if (!Part || !CrateMesh)
	{
		return;
	}
	UStaticMesh* Loaded = Mesh.IsNull() ? nullptr : TTMFlightDeckAssets::LoadMeshIfPresent(Mesh);
	if (!Loaded || !CrateMesh->DoesSocketExist(Socket))
	{
		Part->SetVisibility(false);
		return;
	}
	Part->SetStaticMesh(Loaded);
	Part->AttachToComponent(CrateMesh, FAttachmentTransformRules::KeepRelativeTransform, Socket);
	Part->SetRelativeTransform(FTransform::Identity);
	Part->SetVisibility(true);
}

void ARepairTool::OnRep_Charge()
{
	OnChargeChanged();
}

void ARepairTool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ARepairTool, Charge);
	DOREPLIFETIME(ARepairTool, MaxCharge);
	DOREPLIFETIME(ARepairTool, bUsedUp);
	DOREPLIFETIME(ARepairTool, bLost);
}

void ARepairTool::BeginPlay()
{
	// The art before the physics body starts (imported after the tool was placed, or a client's first look)
	ApplyToolArt();
	Super::BeginPlay();

	if (HasAuthority())
	{
		if (Grabbable)
		{
			Grabbable->OnHoldersChanged.AddDynamic(this, &ARepairTool::HandleToolHoldersChanged);
			if (!HeldAimAxis.IsNearlyZero())
			{
				Grabbable->SetAimAlongView(true, HeldAimAxis, HeldAimUp);
			}
		}
		Refill();
		if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
		{
			Repair->RegisterTool(this);
		}
	}
	ApplyHiddenState();
	OnChargeChanged();
}

void ARepairTool::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
		{
			Repair->UnregisterTool(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

bool ARepairTool::IsOnHook() const
{
	return bHasHome && IsSecured() && GetActorLocation().Equals(HomeTransform.GetLocation(), 2.0);
}

APawn* ARepairTool::GetHolderPawn() const
{
	if (!Grabbable)
	{
		return nullptr;
	}
	for (const UGrabberComponent* Holder : Grabbable->GetHolders())
	{
		if (Holder)
		{
			return Cast<APawn>(Holder->GetOwner());
		}
	}
	return nullptr;
}

ARepairTool* ARepairTool::GetHeldTool(const APawn* Pawn)
{
	const UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	const UGrabbableComponent* Held = Grabber ? Grabber->GetHeldGrabbable() : nullptr;
	return Held ? Cast<ARepairTool>(Held->GetOwner()) : nullptr;
}

ARepairTool* ARepairTool::GetHeldToolOfKind(const APawn* Pawn, ERepairToolKind Kind)
{
	ARepairTool* Tool = GetHeldTool(Pawn);
	return Tool && Tool->GetToolKind() == Kind ? Tool : nullptr;
}

void ARepairTool::SetHome(AActor* InHome, const FTransform& InHomeTransform)
{
	Home = InHome;
	HomeTransform = InHomeTransform;
	HomeTransform.SetScale3D(GetActorScale3D());
	bHasHome = true;
}

void ARepairTool::ReturnHome(const TCHAR* Why)
{
	if (!HasAuthority())
	{
		return;
	}
	bUsedUp = false;
	bLost = false;
	ApplyHiddenState();
	if (bHasHome)
	{
		SecureAt(HomeTransform);
		SetGrabReleasesLock(true);
		SetSecuredGrabRefusal(TEXT("On its hook"));
	}
	else
	{
		TakeOutOfHands();
	}
	// F6b: a lanyard tool hung back on its hook comes off the belt (physics-netcode's lanyard)
	if (TTMEvaJobs::HasLanyard(this))
	{
		TTMEvaPhysicsBridge::UnclipToolLanyard(this, Why);
	}
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s back on its hook (%s)."), *GetName(), Why);
	ForceNetUpdate();
}

void ARepairTool::Refill()
{
	if (HasAuthority())
	{
		Charge = MaxCharge;
		OnChargeChanged();
	}
}

float ARepairTool::SpendCharge(float Amount)
{
	if (HasAuthority())
	{
		Charge = FMath::Max(0.0f, Charge - FMath::Max(0.0f, Amount));
		OnChargeChanged();
	}
	return Charge;
}

void ARepairTool::SetUsedUp(bool bInUsedUp, const TCHAR* Why)
{
	if (!HasAuthority() || bUsedUp == bInUsedUp)
	{
		return;
	}
	bUsedUp = bInUsedUp;
	if (bUsedUp)
	{
		// Parked out of the way on its hook, hidden: MissionStart brings it back
		if (bHasHome)
		{
			SecureAt(HomeTransform);
		}
		SetGrabReleasesLock(false);
		SetSecuredGrabRefusal(TEXT("Used up"));
	}
	ApplyHiddenState();
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s %s (%s)."), *GetName(), bUsedUp ? TEXT("used up") : TEXT("back in use"), Why);
	ForceNetUpdate();
}

void ARepairTool::MarkLost(const TCHAR* Why, ERepairToolLoss Loss)
{
	if (!HasAuthority() || bLost)
	{
		return;
	}
	bLost = true;
	TakeOutOfHands();
	if (bHasHome)
	{
		SecureAt(HomeTransform);
	}
	SetGrabReleasesLock(false);
	SetSecuredGrabRefusal(TEXT("Lost"));
	ApplyHiddenState();
	const int32 Value = GetLostValue();
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s lost (%s): value %d."), *GetName(), Why, Value);
	ForceNetUpdate();

	// The bill: Cargo losses, like a crate lost overboard (only while a mission runs; MissionStart replaces the tool free)
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (Loss != ERepairToolLoss::NoBill && Value > 0 && Director && Director->IsMissionActive())
	{
		const FText ToolName = FText::FromString(ShipRepair::GetToolDisplayName(ToolKind).ToString().ToLower());
		const FText Line = Loss == ERepairToolLoss::LeftOnDock
			? FText::Format(NSLOCTEXT("RepairTool", "FeeToolLeftOnDock", "Left on the dock at launch: {0}"), ToolName)
			: FText::Format(NSLOCTEXT("RepairTool", "FeeToolOverboard", "Lost overboard: {0}"), ToolName);
		Director->RecordFee(Director->GetCurrentPhase(), Line, Value, EMissionFeeCategory::CargoLosses);
	}
}

int32 ARepairTool::GetLostValue() const
{
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	return Repair ? Repair->GetTuning().GetLostValue(ToolKind) : 0;
}

void ARepairTool::OnRep_HiddenState()
{
	ApplyHiddenState();
}

void ARepairTool::ApplyHiddenState()
{
	const bool bHide = bUsedUp || bLost;
	SetActorHiddenInGame(bHide);
	SetActorEnableCollision(!bHide);
}

void ARepairTool::HandleToolHoldersChanged(UGrabbableComponent* InGrabbable)
{
	// Let go near its hook: back on it (F5.2 Should)
	if (!HasAuthority() || !bHasHome || !Grabbable || Grabbable->IsHeld() || IsSecured() || SnapHomeDistanceCm <= 0.0f)
	{
		return;
	}
	if (FVector::DistSquared(GetActorLocation(), HomeTransform.GetLocation()) <= FMath::Square(SnapHomeDistanceCm))
	{
		ReturnHome(TEXT("let go next to its hook"));
	}
}

FString ARepairTool::DescribeForStatus() const
{
	FString Where;
	if (bLost)
	{
		Where = TEXT("LOST");
	}
	else if (bUsedUp)
	{
		Where = TEXT("used up");
	}
	else if (const APawn* Holder = GetHolderPawn())
	{
		Where = FString::Printf(TEXT("held by %s"), *GetNameSafe(Holder->GetPlayerState()));
	}
	else if (IsOnHook())
	{
		Where = TEXT("on its hook");
	}
	else if (IsSecured())
	{
		Where = TEXT("seated");
	}
	else
	{
		Where = FString::Printf(TEXT("loose at %s"), *GetActorLocation().ToCompactString());
	}
	const FString ChargeText = MaxCharge > 0.0f
		? (ToolKind == ERepairToolKind::Extinguisher ? FString::Printf(TEXT(", %.1f s"), Charge) : FString::Printf(TEXT(", %.0f/%.0f"), Charge, MaxCharge))
		: FString();
	return FString::Printf(TEXT("%s: %s%s"), ShipRepair::GetToolId(ToolKind), *Where, *ChargeText);
}

// ---------------------------------------------------------------------------------------------------------------
// Simple tools

AWelderTool::AWelderTool()
{
	ToolKind = ERepairToolKind::Welder;
	MassKg = 3.0f;
	// Placeholder: a 45 cm cylinder, the torch tip (+Z) along the view
	HeldAimAxis = FVector(0.0f, 0.0f, 1.0f);
	HeldAimUp = FVector(1.0f, 0.0f, 0.0f);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> WelderShape(TTMRepairToolLocal::ToolCylinderPath);
	SetPlaceholderMesh(WelderShape.Get(), TTMRepairToolLocal::WelderPlaceholderScale);
	SparksSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/FX/NS_WeldArc.NS_WeldArc")));
	// F5 art: grip pivot, +X along the torch, Tip / CablePoint / Needle sockets
	ArtMesh = TTMRepairToolLocal::ToolArtMesh(TEXT("SM_Tool_Welder"));
	NeedleMesh = TTMRepairToolLocal::ToolArtMesh(TEXT("SM_Tool_Welder_Needle"));
	Needle = MakeToolPart(TEXT("Needle"));
}

void AWelderTool::OnToolArtApplied()
{
	PlaceToolPart(Needle, NeedleMesh, TTMRepairToolLocal::WelderNeedleSocket);
	ShownNeedleYaw = 1000.0f;
}

FVector AWelderTool::GetTipWorldLocation() const
{
	using namespace TTMRepairToolLocal;
	if (!CrateMesh)
	{
		return GetActorLocation();
	}
	return CrateMesh->DoesSocketExist(WelderTipSocket) ? CrateMesh->GetSocketLocation(WelderTipSocket)
		: CrateMesh->GetComponentTransform().TransformPosition(WelderTipPlaceholder);
}

void AWelderTool::SetWelding(bool bInWelding)
{
	if (HasAuthority() && bWelding != bInWelding)
	{
		bWelding = bInWelding;
		ForceNetUpdate();
	}
}

void AWelderTool::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	using namespace TTMRepairToolLocal;
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || !CrateMesh)
	{
		return;
	}
	const bool bShown = !IsHidden();

	// The arc: a steady buzz at the Tip while welding a plate, crackles over it (and alone for the spark shower)
	URepairSfxSubsystem::SetLoop(BuzzLoop, CrateMesh, WelderTipSocket, WelderTipPlaceholder, TEXT("WeldBuzz"), bShown && bWelding);
	const double Now = World->GetTimeSeconds();
	if (bShown && (bWelding || bSparking))
	{
		if (Now >= NextCrackleTime)
		{
			NextCrackleTime = Now + FMath::FRandRange(WelderCrackleMinSeconds, WelderCrackleMaxSeconds);
			URepairSfxSubsystem::PlayVariantAt(this, TEXT("WeldCrackle"), WelderCrackleVariants, GetTipWorldLocation());
		}
	}
	else
	{
		NextCrackleTime = 0.0;
	}

	// The CABLE dial: the slack left on the locker's cable
	if (Needle && Needle->IsVisible())
	{
		float Slack = 1.0f;
		float Distance = 0.0f;
		float MaxLength = 0.0f;
		const ARepairLocker* Locker = ARepairLocker::FindCableFor(this);
		if (Locker && Locker->GetCableLength(Distance, MaxLength) && MaxLength > 0.0f)
		{
			Slack = FMath::Clamp(1.0f - Distance / MaxLength, 0.0f, 1.0f);
		}
		const float Yaw = ToolNeedleMinYawDeg + ToolNeedleSpanDeg * Slack;
		if (FMath::Abs(Yaw - ShownNeedleYaw) > 0.5f)
		{
			ShownNeedleYaw = Yaw;
			Needle->SetRelativeRotation(FRotator(0.0f, Yaw, 0.0f));
		}
	}
}

FVector AWelderTool::GetPlaceholderCableEnd()
{
	return TTMRepairToolLocal::WelderCablePlaceholder;
}

void AWelderTool::BeginPlay()
{
	Super::BeginPlay();

	// The cable's fallback offset only fits the placeholder cylinder: real art needs its CablePoint socket
	using namespace TTMRepairToolLocal;
	const UStaticMesh* Mesh = CrateMesh ? CrateMesh->GetStaticMesh() : nullptr;
	const bool bPlaceholder = !Mesh || Mesh->GetPathName() == ToolCylinderPath;
	if (HasAuthority() && !bPlaceholder && !CrateMesh->DoesSocketExist(WelderCableSocket) && !CrateMesh->DoesSocketExist(WelderCableFallbackSocket))
	{
		UE_LOG(LogShipRepair, Warning, TEXT("[Repair] %s uses %s, which has no %s or %s socket: the locker cable plugs in at the placeholder's offset %s (add a CablePoint socket at the torch's back)."),
			*GetName(), *Mesh->GetName(), *WelderCableSocket.ToString(), *WelderCableFallbackSocket.ToString(), *WelderCablePlaceholder.ToString());
	}
}

void AWelderTool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AWelderTool, bSparking);
	DOREPLIFETIME(AWelderTool, bWelding);
}

FText AWelderTool::GetUsePrompt() const
{
	return LOCTEXT("PromptWelderSparks", "Sparks (no plate here)");
}

bool AWelderTool::CanUse(const APlayerController* User) const
{
	return User && GetHolderPawn() == User->GetPawn() && !IsUsedUp() && !IsLost();
}

bool AWelderTool::CanContinueUse(const APlayerController* User) const
{
	return CanUse(User);
}

void AWelderTool::OnUseStarted(APlayerController* User)
{
	SparkerPC = User;
	bSparking = true;
	ShowSparks(true);
	ForceNetUpdate();
}

void AWelderTool::OnUseStopped(APlayerController* User, bool bCompleted)
{
	if (SparkerPC.Get() == User)
	{
		SparkerPC.Reset();
		bSparking = false;
		ShowSparks(false);
		ForceNetUpdate();
	}
}

void AWelderTool::OnRep_Sparking()
{
	ShowSparks(bSparking);
}

void AWelderTool::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShowSparks(false);
	if (BuzzLoop)
	{
		BuzzLoop->Stop();
	}
	Super::EndPlay(EndPlayReason);
}

void AWelderTool::ShowSparks(bool bOn)
{
	using namespace TTMRepairToolLocal;

	const UWorld* World = GetWorld();
	if (!bOn)
	{
		if (SparksFx)
		{
			SparksFx->Deactivate();
		}
		return;
	}
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || !CrateMesh)
	{
		return;
	}
	if (!SparksFx)
	{
		UNiagaraSystem* System = SparksSystem.Get();
		const FString PackageName = SparksSystem.ToSoftObjectPath().GetLongPackageName();
		if (!System && !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
		{
			System = SparksSystem.LoadSynchronous();
		}
		if (!System)
		{
			return;	// not made yet: no sparks, nothing else changes
		}
		// At the real torch's Tip socket (+X along the torch), else the placeholder cylinder's +Z end
		const bool bHasTip = CrateMesh->DoesSocketExist(WelderTipSocket);
		SparksFx = UNiagaraFunctionLibrary::SpawnSystemAttached(System, CrateMesh, bHasTip ? WelderTipSocket : NAME_None,
			bHasTip ? FVector::ZeroVector : WelderTipPlaceholder, bHasTip ? FRotator::ZeroRotator : FRotator(90.0f, 0.0f, 0.0f),
			FVector::OneVector, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false, ENCPoolMethod::None, /*bAutoActivate*/ true, /*bPreCullCheck*/ false);
		if (SparksFx)
		{
			SparksFx->SetUsingAbsoluteScale(true);
			SparksFx->SetWorldScale3D(FVector::OneVector);
		}
		return;
	}
	SparksFx->Activate(true);
}

ADuctTapeTool::ADuctTapeTool()
{
	ToolKind = ERepairToolKind::DuctTape;
	MassKg = 0.5f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> TapeShape(TTMRepairToolLocal::ToolCylinderPath);
	SetPlaceholderMesh(TapeShape.Get(), FVector(0.14f, 0.14f, 0.05f));
	// F5 art: the full roll (its collision), and the _Low / _Empty siblings shown over it by tapings left
	ArtMesh = TTMRepairToolLocal::ToolArtMesh(TEXT("SM_Tool_TapeRoll"));
	LowRollMesh = TTMRepairToolLocal::ToolArtMesh(TEXT("SM_Tool_TapeRoll_Low"));
	EmptyRollMesh = TTMRepairToolLocal::ToolArtMesh(TEXT("SM_Tool_TapeRoll_Empty"));
	RollLook = MakeToolPart(TEXT("RollLook"));
}

void ADuctTapeTool::Refill()
{
	if (HasAuthority())
	{
		MaxCharge = static_cast<float>(FMath::Max(1, TapingsPerRoll));
		Charge = MaxCharge;
		OnChargeChanged();
	}
}

void ADuctTapeTool::OnToolArtApplied()
{
	OnChargeChanged();
}

void ADuctTapeTool::OnChargeChanged()
{
	if (!bUsesArtMesh || !RollLook || !CrateMesh)
	{
		return;
	}
	// The roll's look by tapings left (the full roll's collision stays, so nothing in the physics changes)
	const int32 Left = FMath::RoundToInt(Charge);
	const TSoftObjectPtr<UStaticMesh>* Sibling = MaxCharge <= 0.0f ? nullptr : Left <= 0 ? &EmptyRollMesh : Left <= 1 ? &LowRollMesh : nullptr;
	UStaticMesh* Look = Sibling && !Sibling->IsNull() ? TTMFlightDeckAssets::LoadMeshIfPresent(*Sibling) : nullptr;
	if (Look)
	{
		RollLook->SetStaticMesh(Look);
		RollLook->SetRelativeTransform(FTransform::Identity);
	}
	RollLook->SetVisibility(Look != nullptr);
	CrateMesh->SetVisibility(Look == nullptr, false);
}

AWrenchTool::AWrenchTool()
{
	ToolKind = ERepairToolKind::Wrench;
	MassKg = 1.0f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> WrenchShape(TTMRepairToolLocal::ToolCubePath);
	SetPlaceholderMesh(WrenchShape.Get(), FVector(0.35f, 0.06f, 0.03f));
	// F5 art: grip pivot, +X to the open jaw, lying flat (Jaw / Lanyard sockets)
	ArtMesh = TTMRepairToolLocal::ToolArtMesh(TEXT("SM_Tool_Wrench"));
}

#undef LOCTEXT_NAMESPACE
