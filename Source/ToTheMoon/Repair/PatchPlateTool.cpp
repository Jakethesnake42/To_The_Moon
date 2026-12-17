// Copyright Epic Games, Inc. All Rights Reserved.

#include "Repair/PatchPlateTool.h"
#include "Repair/ShipRepairComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/RepairPhysicsComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "PatchPlateTool"

namespace TTMPatchPlateLocal
{
	/** Placeholder plate: the engine cube (100 cm) scaled to 60 x 60 x 1.2 cm; its face is local +Z. */
	const FVector PatchPlateScale(0.6f, 0.6f, 0.012f);

	/** Bead lumps sit on the cabin face (-Z in the unscaled cube's space, a hair out) round the edge. */
	const float PatchBeadRadiusUnits = 46.0f;
	const float PatchBeadDepthUnits = -60.0f;
	const float PatchBeadLumpScale = 0.035f;

	/** A crew member holding it square stays within this of the plate (cm, eyes to centre). */
	const float PatchSquareReachCm = 250.0f;

	/** The art bead runs and their sockets ("SM_Tool_PatchPlate_Bead_01", "Bead_01"). */
	FString PatchBeadRunName(int32 Index)
	{
		return FString::Printf(TEXT("SM_Tool_PatchPlate_Bead_%02d"), Index + 1);
	}
	FName PatchBeadSocket(int32 Index)
	{
		return FName(*FString::Printf(TEXT("Bead_%02d"), Index + 1));
	}
}

APatchPlateTool::APatchPlateTool()
{
	ToolKind = ERepairToolKind::PatchPlate;
	MassKg = 4.0f;
	// Carried face out where you look, like a shield: +Z along the view
	HeldAimAxis = FVector(0.0f, 0.0f, 1.0f);
	HeldAimUp = FVector(1.0f, 0.0f, 0.0f);
	SnapHomeDistanceCm = 30.0f;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PlateShape(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> BeadShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	SetPlaceholderMesh(PlateShape.Get(), TTMPatchPlateLocal::PatchPlateScale);

	for (int32 Index = 0; Index < NumBeadLumps; ++Index)
	{
		UStaticMeshComponent* Lump = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("BeadLump%02d"), Index));
		Lump->SetupAttachment(CrateMesh);
		Lump->SetStaticMesh(BeadShape.Get());
		Lump->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lump->SetGenerateOverlapEvents(false);
		Lump->SetCanEverAffectNavigation(false);
		Lump->SetCastShadow(false);
		Lump->SetUsingAbsoluteScale(true);
		Lump->SetWorldScale3D(FVector(TTMPatchPlateLocal::PatchBeadLumpScale));
		// Round the edge of the square: a point on the circle pushed out to the square's border
		const float Angle = 2.0f * PI * static_cast<float>(Index) / static_cast<float>(NumBeadLumps);
		const FVector2D Dir(FMath::Cos(Angle), FMath::Sin(Angle));
		const float ToEdge = TTMPatchPlateLocal::PatchBeadRadiusUnits / FMath::Max(FMath::Abs(Dir.X), FMath::Abs(Dir.Y));
		Lump->SetRelativeLocation(FVector(Dir.X * ToEdge, Dir.Y * ToEdge, TTMPatchPlateLocal::PatchBeadDepthUnits));
		Lump->SetHiddenInGame(true);
		BeadLumps.Add(Lump);
	}

	// F5 art: the plate (pivot at the seat point, +X out of the front: carried face out along the view)
	ArtMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_PatchPlate")));
	WeldArcSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/FX/NS_WeldArc.NS_WeldArc")));
}

void APatchPlateTool::OnToolArtApplied()
{
	using namespace TTMPatchPlateLocal;
	// The bead: run n of the art at the plate's pivot (no offset, real size); a missing run keeps its sphere lump, moved
	// onto the art plate's front face round the edge
	for (int32 Index = 0; Index < BeadLumps.Num(); ++Index)
	{
		UStaticMeshComponent* Lump = BeadLumps[Index];
		if (!Lump)
		{
			continue;
		}
		UStaticMesh* Run = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(*PatchBeadRunName(Index))));
		if (Run)
		{
			Lump->SetStaticMesh(Run);
			Lump->SetUsingAbsoluteScale(false);
			Lump->SetRelativeTransform(FTransform::Identity);
		}
		else
		{
			const float Angle = 2.0f * PI * static_cast<float>(Index) / static_cast<float>(FMath::Max(1, BeadLumps.Num()));
			const FVector2D Dir(FMath::Cos(Angle), FMath::Sin(Angle));
			const float ToEdge = 28.0f / FMath::Max(FMath::Abs(Dir.X), FMath::Abs(Dir.Y));
			Lump->SetRelativeLocation(FVector(1.5f, Dir.X * ToEdge, Dir.Y * ToEdge));
		}
	}
}

void APatchPlateTool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APatchPlateTool, SeatedZone);
	DOREPLIFETIME(APatchPlateTool, bHeldSquare);
}

void APatchPlateTool::BeginPlay()
{
	Super::BeginPlay();
	ShownBeadLumps = -1;
}

void APatchPlateTool::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (WeldArcFx)
	{
		WeldArcFx->Deactivate();
	}
	Super::EndPlay(EndPlayReason);
}

float APatchPlateTool::GetHalfThicknessCm() const
{
	if (UsesArtMesh())
	{
		return 0.0f;	// the art's pivot is on its back face (the pucks' plane)
	}
	return CrateMesh ? 50.0f * CrateMesh->GetComponentScale().Z : 0.6f;
}

FTransform APatchPlateTool::ComputeSeatTransform(const FTransform& HoleTransform, float TiltDeg) const
{
	const FVector Out = HoleTransform.GetUnitAxis(EAxis::X);
	if (UsesArtMesh())
	{
		// The art: its pivot goes exactly on the PatchSeat socket, +X out of the wall (the socket's pose is the square
		// seat); crooked = turned about its own +X
		FQuat Rotation = HoleTransform.GetRotation();
		if (!FMath::IsNearlyZero(TiltDeg))
		{
			Rotation = FQuat(Out, FMath::DegreesToRadians(TiltDeg)) * Rotation;
		}
		return FTransform(Rotation, HoleTransform.GetLocation(), GetActorScale3D());
	}
	// The hole's +X points out of the wall into the cabin; the plate's face (+Z) goes against the wall, a hair off it
	const FVector WallUp = FMath::Abs(HoleTransform.GetUnitAxis(EAxis::Z) | Out) < 0.95f ? HoleTransform.GetUnitAxis(EAxis::Z) : FVector::UpVector;
	FQuat Rotation = FRotationMatrix::MakeFromZX(-Out, WallUp).ToQuat();
	if (!FMath::IsNearlyZero(TiltDeg))
	{
		Rotation = FQuat(-Out, FMath::DegreesToRadians(TiltDeg)) * Rotation;
	}
	const FVector Location = HoleTransform.GetLocation() + Out * (GetHalfThicknessCm() + 0.6f);
	return FTransform(Rotation, Location, GetActorScale3D());
}

bool APatchPlateTool::IsInSeatCone(const FTransform& HoleTransform, float MaxDistanceCm, float MaxAngleDeg) const
{
	const FVector Out = HoleTransform.GetUnitAxis(EAxis::X);
	const FVector ToPlate = GetActorLocation() - HoleTransform.GetLocation();
	if (ToPlate.SizeSquared() > FMath::Square(MaxDistanceCm))
	{
		return false;
	}
	// Either face against the wall will do (a dropped plate may land face down). The art's face is +X, the cube's +Z.
	const float FaceDot = FMath::Abs((UsesArtMesh() ? GetActorForwardVector() : GetActorUpVector()) | Out);
	return FaceDot >= FMath::Cos(FMath::DegreesToRadians(MaxAngleDeg));
}

void APatchPlateTool::SeatOnHole(EShipDamageZone Zone, const FTransform& HoleTransform, float TiltDeg)
{
	if (!HasAuthority())
	{
		return;
	}
	SeatedZone = Zone;
	SeatHole = HoleTransform;
	SeatTiltDeg = TiltDeg;
	// F5.4 "someone keeps their grab on the seated plate": a carried plate seats with its carrier's grab kept, and they
	// now brace it square (physics-netcode: URepairPhysicsComponent watches the brace and its reach from here on)
	const UGrabbableComponent* PlateGrab = GetGrabbable();
	bGrabHoldsSquare = bGrabHoldsSquare || (PlateGrab && PlateGrab->IsHeld());
	bHeldSquare = SquareHolders.Num() > 0 || bGrabHoldsSquare;
	// The lock is the gameplay contract and is set now; the plate glides onto it on every machine: the magnets pull it
	// square onto the hole (accelerating), then, unless someone holds it square, it slips crooked
	const FRepairPhysicsTuning& Physics = URepairPhysicsComponent::GetTuningFor(this);
	const FTransform Square = ComputeSeatTransform(HoleTransform, 0.0f);
	const FTransform Lock = bHeldSquare ? Square : ComputeSeatTransform(HoleTransform, TiltDeg);
	SetGrabReleasesLock(false);
	SetGrabKeepsLock(true);	// a grab braces it on the hole (held square), it never pulls it off
	SetLockMoveGlideSeconds(Physics.SquareGlideSeconds);
	SecureWithGlide(Lock, Square, Physics.SeatPullSeconds, bHeldSquare ? 0.0f : Physics.SeatSettleSeconds);
	SetSecuredGrabRefusal(TEXT("On the hole: hold Use to keep it square"));
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s seated on %s (%s, tilt %.1f deg)."), *GetName(), ShipDamage::GetZoneId(Zone),
		bHeldSquare ? TEXT("held square") : TEXT("stuck"), TiltDeg);
	if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
	{
		Repair->NotePlateSeated(Zone, this, bHeldSquare);
	}
	ForceNetUpdate();
}

void APatchPlateTool::KnockOff(const FVector& DeltaVelocityCmS, const TCHAR* Why)
{
	if (!HasAuthority() || !IsSeated())
	{
		return;
	}
	const EShipDamageZone Zone = SeatedZone;
	const FVector Out = SeatHole.GetUnitAxis(EAxis::X);
	SeatedZone = EShipDamageZone::Count;
	bHeldSquare = false;
	bGrabHoldsSquare = false;
	SquareHolders.Reset();
	Welders.Reset();
	NoSeatUntil = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + ReseatDelaySeconds;
	// Out of the hands of anyone bracing it first (else their hold spring would catch it), then off the lock
	TakeOutOfHands();
	SetGrabKeepsLock(false);
	SetSecured(false);
	SetSecuredGrabRefusal(TEXT("On its hook"));
	// Flying off the wall: out into the cabin, up in an arc, a little sideways, tumbling (URepairPhysicsComponent numbers)
	FVector Fling;
	FVector SpinDegS;
	URepairPhysicsComponent::MakePlateKnockOff(this, Out, DeltaVelocityCmS, Fling, SpinDegS);
	Kick(Fling);
	if (UStaticMeshComponent* Mesh = GetCrateMesh(); Mesh && Mesh->IsSimulatingPhysics())
	{
		Mesh->SetPhysicsAngularVelocityInDegrees(SpinDegS, true);
	}
	UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s knocked off %s (%s): flies off at %.0f cm/s, spinning %.0f deg/s."), *GetName(),
		ShipDamage::GetZoneId(Zone), Why, Fling.Size(), SpinDegS.Size());
	if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
	{
		Repair->NotePlateRemoved(Zone, this);
	}
	ForceNetUpdate();
}

void APatchPlateTool::ConsumeByWeld()
{
	if (!HasAuthority())
	{
		return;
	}
	SeatedZone = EShipDamageZone::Count;
	bHeldSquare = false;
	bGrabHoldsSquare = false;
	SquareHolders.Reset();
	Welders.Reset();
	SetGrabKeepsLock(false);	// the seated plate's brace rule ends with the weld (it parks on its hook, used up)
	SetUsedUp(true, TEXT("welded on"));
	ForceNetUpdate();
}

void APatchPlateTool::PopOffWeldedPatch(const FTransform& HoleTransform)
{
	if (!HasAuthority() || !IsUsedUp())
	{
		return;
	}
	SetUsedUp(false, TEXT("welded patch popped"));
	SetSecuredGrabRefusal(TEXT("On its hook"));
	ResetToTransform(ComputeSeatTransform(HoleTransform, 0.0f));
	SetSecured(false);
	NoSeatUntil = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + ReseatDelaySeconds;
	// "WARRANTY VOID IF HIT": off the wall and onto the floor (physics-netcode may tune the clang)
	Kick(HoleTransform.GetUnitAxis(EAxis::X) * 250.0f + FVector(0.0f, 0.0f, -50.0f));
	ForceNetUpdate();
}

void APatchPlateTool::ReturnHome(const TCHAR* Why)
{
	if (HasAuthority() && IsSeated())
	{
		const EShipDamageZone Zone = SeatedZone;
		SeatedZone = EShipDamageZone::Count;
		bHeldSquare = false;
		if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
		{
			Repair->NotePlateRemoved(Zone, this);
		}
	}
	SquareHolders.Reset();
	Welders.Reset();
	bGrabHoldsSquare = false;
	Super::ReturnHome(Why);
}

void APatchPlateTool::SetGrabHoldsSquare(bool bHolding)
{
	if (HasAuthority() && bGrabHoldsSquare != bHolding)
	{
		bGrabHoldsSquare = bHolding;
		RefreshSquare();
	}
}

void APatchPlateTool::RefreshSquare()
{
	if (!HasAuthority() || !IsSeated())
	{
		return;
	}
	const bool bNowSquare = SquareHolders.Num() > 0 || bGrabHoldsSquare;
	if (bNowSquare == bHeldSquare)
	{
		return;
	}
	bHeldSquare = bNowSquare;
	// Held square: straightened; let go: it slips crooked on its magnets
	SecureAt(ComputeSeatTransform(SeatHole, bHeldSquare ? 0.0f : SeatTiltDeg));
	if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
	{
		Repair->NotePlateSquare(SeatedZone, bHeldSquare);
	}
	ForceNetUpdate();
}

// ---------------------------------------------------------------------------------------------------------------
// Use: hold it square, or weld it

bool APatchPlateTool::UserHoldsWelder(const APlayerController* User)
{
	return User && ARepairTool::GetHeldToolOfKind(User->GetPawn(), ERepairToolKind::Welder) != nullptr;
}

float APatchPlateTool::GetUserDistanceCm(const APlayerController* User) const
{
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return BIG_NUMBER;
	}
	FVector EyeLocation;
	FRotator EyeRotation;
	Pawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	return FVector::Dist(EyeLocation, GetActorLocation());
}

FText APatchPlateTool::GetUsePrompt() const
{
	return LOCTEXT("PromptSquare", "Hold it square");
}

FText APatchPlateTool::GetUsePromptFor(const APlayerController* User) const
{
	return UserHoldsWelder(User) ? LOCTEXT("PromptWeld", "Weld") : GetUsePrompt();
}

bool APatchPlateTool::CanUse(const APlayerController* User) const
{
	// Only a plate on a hole is a Use target; a loose or carried plate is grabbed
	return IsSeated() && !IsUsedUp() && !IsLost();
}

bool APatchPlateTool::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	if (!UserHoldsWelder(User))
	{
		return false;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (Repair && GetUserDistanceCm(User) > Repair->GetTuning().WeldReachCm)
	{
		OutWarning = LOCTEXT("WarnWeldReach", "get closer");
		return true;
	}
	if (Repair && !bHeldSquare)
	{
		OutWarning = LOCTEXT("WarnCrooked", "crooked: 20 s alone, 10 s with someone holding it");
		return true;
	}
	return false;
}

float APatchPlateTool::GetUseProgressFor(const APlayerController* User) const
{
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (!Repair || !IsSeated() || !UserHoldsWelder(User))
	{
		return -1.0f;
	}
	return Repair->GetZoneRepair(SeatedZone).WeldProgress;
}

bool APatchPlateTool::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!IsSeated())
	{
		return false;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (!Repair)
	{
		return false;
	}
	const FText Refusal = Repair->GetJobRefusal(SeatedZone, true);
	if (!Refusal.IsEmpty())
	{
		OutRefusal = Refusal;
		return false;
	}
	if (UserHoldsWelder(User))
	{
		if (GetUserDistanceCm(User) > Repair->GetTuning().WeldReachCm)
		{
			OutRefusal = LOCTEXT("RefuseWeldReach", "[Ship] Get closer with the welder (within 1.5 m of the plate).");
			return false;
		}
		return true;
	}
	if (const ARepairTool* Held = ARepairTool::GetHeldTool(User ? User->GetPawn() : nullptr))
	{
		// Wrong tool in hand: say what this job wants
		if (Held->GetToolKind() != ERepairToolKind::Welder)
		{
			OutRefusal = LOCTEXT("RefuseHands", "[Ship] Put that down to hold the plate square (the welder welds it).");
			return false;
		}
	}
	return true;
}

bool APatchPlateTool::CanContinueUse(const APlayerController* User) const
{
	if (!IsSeated())
	{
		return false;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (!Repair || !Repair->GetJobRefusal(SeatedZone, true).IsEmpty())
	{
		return false;
	}
	if (Welders.Contains(const_cast<APlayerController*>(User)))
	{
		return UserHoldsWelder(User) && GetUserDistanceCm(User) <= Repair->GetTuning().WeldReachCm;
	}
	return GetUserDistanceCm(User) <= TTMPatchPlateLocal::PatchSquareReachCm;
}

void APatchPlateTool::OnUseStarted(APlayerController* User)
{
	if (!User || !IsSeated())
	{
		return;
	}
	if (UserHoldsWelder(User))
	{
		Welders.Add(User);
		UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s welds the plate on %s."), *GetNameSafe(User->GetPlayerState<APlayerState>()), ShipDamage::GetZoneId(SeatedZone));
	}
	else
	{
		SquareHolders.Add(User);
		UE_LOG(LogShipRepair, Log, TEXT("[Repair] %s holds the plate on %s square."), *GetNameSafe(User->GetPlayerState<APlayerState>()), ShipDamage::GetZoneId(SeatedZone));
		RefreshSquare();
	}
}

void APatchPlateTool::OnUseStopped(APlayerController* User, bool bCompleted)
{
	Welders.Remove(User);
	if (SquareHolders.Remove(User) > 0)
	{
		RefreshSquare();
	}
}

// ---------------------------------------------------------------------------------------------------------------

void APatchPlateTool::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Every machine: the bead (one lump every 1/NumBeadLumps of the weld) from the zone's replicated progress
	int32 Lumps = 0;
	if (IsSeated())
	{
		if (const UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
		{
			Lumps = FMath::Clamp(FMath::FloorToInt(Repair->GetZoneRepair(SeatedZone).WeldProgress * BeadLumps.Num()), 0, BeadLumps.Num());
		}
	}
	if (Lumps != ShownBeadLumps)
	{
		ShownBeadLumps = Lumps;
		for (int32 Index = 0; Index < BeadLumps.Num(); ++Index)
		{
			if (BeadLumps[Index])
			{
				BeadLumps[Index]->SetHiddenInGame(Index >= Lumps);
			}
		}
	}
	const UShipRepairComponent* ArcRepair = IsSeated() ? UShipRepairComponent::Get(this) : nullptr;
	UpdateWeldArc(ArcRepair && ArcRepair->GetZoneRepair(SeatedZone).bWelding && !IsHidden(), Lumps);

	// Server: drop holders who left (disconnected, died) so the plate goes crooked again
	if (HasAuthority() && (SquareHolders.Num() > 0 || Welders.Num() > 0))
	{
		const int32 Before = SquareHolders.Num();
		for (auto It = SquareHolders.CreateIterator(); It; ++It)
		{
			if (!It->IsValid() || !It->Get()->GetPawn())
			{
				It.RemoveCurrent();
			}
		}
		for (auto It = Welders.CreateIterator(); It; ++It)
		{
			if (!It->IsValid() || !It->Get()->GetPawn())
			{
				It.RemoveCurrent();
			}
		}
		if (SquareHolders.Num() != Before)
		{
			RefreshSquare();
		}
	}
}

void APatchPlateTool::OnRep_Seat()
{
	ShownBeadLumps = -1;
}

void APatchPlateTool::UpdateWeldArc(bool bWelding, int32 RunsShown)
{
	using namespace TTMPatchPlateLocal;
	const UWorld* World = GetWorld();
	if (!bWelding)
	{
		if (WeldArcFx && WeldArcFx->IsActive())
		{
			WeldArcFx->Deactivate();
		}
		WeldArcRun = -1;
		return;
	}
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || !CrateMesh)
	{
		return;
	}
	// At the run being laid now (Bead_n+1, +X out of the plate); the placeholder plate: its centre on the cabin face
	const int32 Run = FMath::Clamp(RunsShown, 0, FMath::Max(0, BeadLumps.Num() - 1));
	const FName Socket = PatchBeadSocket(Run);
	const bool bHasSocket = CrateMesh->DoesSocketExist(Socket);
	if (!WeldArcFx)
	{
		UNiagaraSystem* System = WeldArcSystem.Get();
		const FString PackageName = WeldArcSystem.ToSoftObjectPath().GetLongPackageName();
		if (!System && !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
		{
			System = WeldArcSystem.LoadSynchronous();
		}
		if (!System)
		{
			return;
		}
		WeldArcFx = UNiagaraFunctionLibrary::SpawnSystemAttached(System, CrateMesh, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			FVector::OneVector, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false, ENCPoolMethod::None, /*bAutoActivate*/ false, /*bPreCullCheck*/ false);
		if (!WeldArcFx)
		{
			return;
		}
		WeldArcFx->SetUsingAbsoluteScale(true);
		WeldArcFx->SetWorldScale3D(FVector::OneVector);
	}
	if (Run != WeldArcRun)
	{
		WeldArcRun = Run;
		if (bHasSocket)
		{
			WeldArcFx->AttachToComponent(CrateMesh, FAttachmentTransformRules::KeepRelativeTransform, Socket);
			WeldArcFx->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		}
		else
		{
			// The cube's cabin face is -Z (mesh units): the arc points out of it
			WeldArcFx->AttachToComponent(CrateMesh, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			WeldArcFx->SetRelativeLocationAndRotation(UsesArtMesh() ? FVector(1.5f, 0.0f, 0.0f) : FVector(0.0f, 0.0f, PatchBeadDepthUnits),
				UsesArtMesh() ? FRotator::ZeroRotator : FRotator(-90.0f, 0.0f, 0.0f));
		}
	}
	if (!WeldArcFx->IsActive())
	{
		WeldArcFx->Activate(true);
	}
}

#undef LOCTEXT_NAMESPACE
