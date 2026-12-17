// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/ShipZoneActors.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

#define LOCTEXT_NAMESPACE "ShipZoneActors"

namespace TTMShipZoneActorsLocal
{
	// Socket fallbacks from Art/FirstPlayable/import_report_DamageZones.txt (UE coordinates), used while a mesh is missing
	const FTransform ZoneWallHoleFallback(FRotator(-15.0f, -90.0f, 0.0f), FVector(0.0f, -13.1f, 179.4f));
	const FTransform ZoneWallLabelFallback(FRotator(-15.0f, -90.0f, 0.0f), FVector(72.0f, -5.4f, 150.0f));
	const FTransform ZoneVentFireFallback(FRotator(0.0f, -90.0f, 0.0f), FVector(0.0f, -3.0f, 30.0f));
	const FTransform ZoneVentScorchFallback(FRotator(0.0f, -90.0f, 0.0f), FVector(0.0f, 0.0f, 22.0f));
	const FTransform ZoneVentFloorScorchFallback(FRotator::ZeroRotator, FVector(0.0f, -30.0f, 0.0f));
	const FTransform ZoneBayFireFallback(FRotator(90.0f, 0.0f, 0.0f), FVector(-30.0f, 0.0f, 4.0f));
	const FTransform ZoneBayBoxFallback(FRotator(90.0f, 0.0f, 0.0f), FVector(-5.1f, 0.0f, 130.0f));
	const FTransform ZoneBayScorchFallback(FRotator(0.0f, 180.0f, 0.0f), FVector(-5.1f, 0.0f, 10.0f));
	const FTransform ZoneBayScorchBoxFallback(FRotator(0.0f, 180.0f, 0.0f), FVector(-5.1f, 0.0f, 140.0f));
	const FTransform ZoneBayFloorScorchFallback(FRotator::ZeroRotator, FVector(-30.0f, 0.0f, 0.0f));
	const FTransform ZoneBoxDoorFallback(FRotator(90.0f, -180.0f, 0.0f), FVector(0.0f, -23.0f, 16.0f));
	const FTransform ZoneBoxFuseFallback(FRotator::ZeroRotator, FVector(0.0f, 0.0f, 3.8f));
	const FTransform ZoneBoxSmokeFallback(FRotator::ZeroRotator, FVector(28.0f, 0.0f, 16.0f));
	const FTransform ZoneBoxSparksFallback(FRotator(90.0f, -180.0f, 0.0f), FVector(0.0f, 0.0f, 5.0f));
	const FTransform ZoneGlassHoleFallback(FRotator(0.0f, -180.0f, 0.0f), FVector(-0.3f, 90.0f, 150.0f));

	const FName ZoneSocketHole(TEXT("Hole"));
	const FName ZoneSocketLabel(TEXT("Label"));
	const FName ZoneSocketFire(TEXT("Fire"));
	const FName ZoneSocketScorch(TEXT("Scorch"));
	const FName ZoneSocketScorchFloor(TEXT("ScorchFloor"));
	const FName ZoneSocketScorchBox(TEXT("ScorchBox"));
	const FName ZoneSocketJunctionBox(TEXT("JunctionBox"));
	const FName ZoneSocketDoor(TEXT("Door"));
	const FName ZoneSocketFuse(TEXT("Fuse"));
	const FName ZoneSocketSmoke(TEXT("Smoke"));
	const FName ZoneSocketSparks(TEXT("Sparks"));

	/** NS_Sparks' rate parameter (the brief's user param "Rate"). */
	const FName ZoneSparksRateParam(TEXT("User.Rate"));

	/** The label stencil's ink (Docs/ArtStyle.md Ink) and size (cap 4 cm). */
	const FColor ZoneLabelInk(0x1E, 0x22, 0x2B);
	constexpr float ZoneLabelWorldSize = 5.5f;

	FText ZoneDefaultLabel(EShipDamageZone Zone)
	{
		switch (Zone)
		{
		case EShipDamageZone::CabinPort:		return LOCTEXT("LabelCabinPort", "CABIN PORT");
		case EShipDamageZone::CabinStarboard:	return LOCTEXT("LabelCabinStbd", "CABIN STBD");
		case EShipDamageZone::CargoHold:		return LOCTEXT("LabelHold", "HOLD");
		default:								return FText::GetEmpty();
		}
	}

	void ZoneSetMovable(USceneComponent* Component)
	{
		if (Component)
		{
			Component->SetMobility(EComponentMobility::Movable);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Wall zone

AShipWallZoneActor::AShipWallZoneActor()
{
	using namespace TTMShipZoneActorsLocal;

	Zone = EShipDamageZone::CabinPort;
	Root->SetMobility(EComponentMobility::Movable);

	Panel = MakeVisualPart(TEXT("Panel"), Root);
	DadoVent = MakeVisualPart(TEXT("DadoVent"), Root);
	WallScorch = MakeVisualPart(TEXT("WallScorch"), DadoVent);
	FloorScorch = MakeVisualPart(TEXT("FloorScorch"), DadoVent);
	PoppedTieDown = MakeVisualPart(TEXT("PoppedTieDown"), Root);
	for (UStaticMeshComponent* Part : { Panel.Get(), DadoVent.Get(), WallScorch.Get(), FloorScorch.Get(), PoppedTieDown.Get() })
	{
		ZoneSetMovable(Part);
	}

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Panel);
	Label->SetMobility(EComponentMobility::Movable);
	Label->SetHorizontalAlignment(EHTA_Left);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(ZoneLabelWorldSize);
	Label->SetTextRenderColor(ZoneLabelInk);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCanEverAffectNavigation(false);

	// Tie-down L1 (-80, -650, 35) seen from the hold pivot (-200, -700, 35) yawed +90
	TieDownRelative = FTransform(FRotator::ZeroRotator, FVector(50.0f, -120.0f, 0.0f));

	PanelIntactMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_WallPanel_Intact")));
	PanelDentedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_WallPanel_Dented")));
	PanelHoledMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_WallPanel_Holed")));
	PanelPatchedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_WallPanel_Patched")));
	PanelFixedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_WallPanel_Riveted")));
	DadoVentMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_DadoVent")));
	WallScorchMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Decal_Scorch_Wall")));
	FloorScorchMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Decal_Scorch_Floor")));
	PoppedTieDownMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_TieDown_Popped")));
	HissSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_Hiss")));
	FireSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_Fire_Small")));
}

void AShipWallZoneActor::LoadArt()
{
	using namespace TTMShipZoneActorsLocal;

	// Index = EShipZoneState
	PanelMeshes.Reset();
	PanelMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(PanelIntactMesh));
	PanelMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(PanelDentedMesh));
	PanelMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(PanelPatchedMesh));
	PanelMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(PanelHoledMesh));
	PanelMeshes.Add(TTMFlightDeckAssets::LoadMeshIfPresent(PanelFixedMesh));
	static_assert(static_cast<int32>(EShipZoneState::Intact) == 0 && static_cast<int32>(EShipZoneState::Dented) == 1
		&& static_cast<int32>(EShipZoneState::Patched) == 2 && static_cast<int32>(EShipZoneState::Holed) == 3
		&& static_cast<int32>(EShipZoneState::Fixed) == 4, "PanelMeshes is indexed by EShipZoneState");

	if (!Panel->GetStaticMesh() && PanelMeshes[0])
	{
		Panel->SetStaticMesh(PanelMeshes[0]);
	}
	TTMFlightDeckAssets::ApplyMesh(DadoVent, DadoVentMesh);
	TTMFlightDeckAssets::ApplyMesh(WallScorch, WallScorchMesh);
	TTMFlightDeckAssets::ApplyMesh(FloorScorch, FloorScorchMesh);
	TTMFlightDeckAssets::ApplyMesh(PoppedTieDown, PoppedTieDownMesh);

	AttachToSocketOr(WallScorch, DadoVent, ZoneSocketScorch, ZoneVentScorchFallback);
	AttachToSocketOr(FloorScorch, DadoVent, ZoneSocketScorchFloor, ZoneVentFloorScorchFallback);
	AttachToSocketOr(Label, Panel, ZoneSocketLabel, ZoneWallLabelFallback);
	PoppedTieDown->SetRelativeTransform(TieDownRelative);

	Label->SetText(LabelText.IsEmpty() ? ZoneDefaultLabel(Zone) : LabelText);
}

void AShipWallZoneActor::ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant)
{
	using namespace TTMShipZoneActorsLocal;

	const int32 StateIndex = static_cast<int32>(State.State);
	UStaticMesh* PanelMesh = PanelMeshes.IsValidIndex(StateIndex) ? PanelMeshes[StateIndex] : nullptr;
	if (!PanelMesh && PanelMeshes.Num() > 0)
	{
		PanelMesh = PanelMeshes[0];	// a state mesh not imported yet: keep the intact panel
	}
	ShowMesh(Panel, PanelMesh);

	// The cabins' fire source; the hold has no vent and never burns
	const bool bCabin = ShipDamage::CanZoneBurn(Zone);
	DadoVent->SetVisibility(bCabin && DadoVent->GetStaticMesh() != nullptr);
	WallScorch->SetVisibility(bCabin && State.bScorched && WallScorch->GetStaticMesh() != nullptr);
	FloorScorch->SetVisibility(bCabin && State.bScorched && !State.bOnFire && FloorScorch->GetStaticMesh() != nullptr);

	// The popped tie-down (cargo level hold): shown with collision once the hold is Holed, so crates catch on it
	const bool bShowTieDown = bUsePoppedTieDown && PoppedTieDown->GetStaticMesh() != nullptr
		&& State.State == EShipZoneState::Holed;
	PoppedTieDown->SetVisibility(bShowTieDown);
	PoppedTieDown->SetCollisionProfileName(bShowTieDown ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);

	SetEffect(HissFx, HissSystem, Panel, ZoneSocketHole, ZoneWallHoleFallback, FTransform::Identity, State.State == EShipZoneState::Holed);
	SetEffect(FireFx, FireSystem, DadoVent, ZoneSocketFire, ZoneVentFireFallback, FTransform(FVector(26.0f, 0.0f, 0.0f)), bCabin && State.bOnFire);	// 26 cm out from the vent so the back flames clear the wall (art round 2)
}

FTransform AShipWallZoneActor::GetHoleWorldTransform() const
{
	return GetSocketOr(Panel, TTMShipZoneActorsLocal::ZoneSocketHole, TTMShipZoneActorsLocal::ZoneWallHoleFallback);
}

// ---------------------------------------------------------------------------------------------------------------
// Engine bay

AShipEngineBayZoneActor::AShipEngineBayZoneActor()
{
	using namespace TTMShipZoneActorsLocal;

	Zone = EShipDamageZone::EngineBay;
	Root->SetMobility(EComponentMobility::Movable);

	Panel = MakeVisualPart(TEXT("Panel"), Root);
	JunctionBody = MakeVisualPart(TEXT("JunctionBody"), Panel);
	JunctionDoor = MakeVisualPart(TEXT("JunctionDoor"), JunctionBody);
	Fuse = MakeVisualPart(TEXT("Fuse"), JunctionBody);
	BoxScorch = MakeVisualPart(TEXT("BoxScorch"), Panel);
	VentScorch = MakeVisualPart(TEXT("VentScorch"), Panel);
	FloorScorch = MakeVisualPart(TEXT("FloorScorch"), Panel);
	for (UStaticMeshComponent* Part : { Panel.Get(), JunctionBody.Get(), JunctionDoor.Get(), Fuse.Get(), BoxScorch.Get(), VentScorch.Get(), FloorScorch.Get() })
	{
		ZoneSetMovable(Part);
	}

	PanelMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_EngineBayPanel")));
	JunctionBodyMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_JunctionBox_Body")));
	JunctionDoorMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_JunctionBox_Door")));
	FuseMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_JunctionBox_Fuse")));
	WallScorchMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Decal_Scorch_Wall")));
	FloorScorchMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Decal_Scorch_Floor")));
	SparksSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_Sparks")));
	SmokeSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_SmokeWisp")));
	FireSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_Fire_Small")));
}

void AShipEngineBayZoneActor::LoadArt()
{
	using namespace TTMShipZoneActorsLocal;

	TTMFlightDeckAssets::ApplyMesh(Panel, PanelMesh);
	TTMFlightDeckAssets::ApplyMesh(JunctionBody, JunctionBodyMesh);
	TTMFlightDeckAssets::ApplyMesh(JunctionDoor, JunctionDoorMesh);
	TTMFlightDeckAssets::ApplyMesh(Fuse, FuseMesh);
	TTMFlightDeckAssets::ApplyMesh(BoxScorch, WallScorchMesh);
	TTMFlightDeckAssets::ApplyMesh(VentScorch, WallScorchMesh);
	TTMFlightDeckAssets::ApplyMesh(FloorScorch, FloorScorchMesh);

	AttachToSocketOr(JunctionBody, Panel, ZoneSocketJunctionBox, ZoneBayBoxFallback);
	AttachToSocketOr(JunctionDoor, JunctionBody, ZoneSocketDoor, ZoneBoxDoorFallback);
	AttachToSocketOr(Fuse, JunctionBody, ZoneSocketFuse, ZoneBoxFuseFallback);
	AttachToSocketOr(BoxScorch, Panel, ZoneSocketScorchBox, ZoneBayScorchBoxFallback);
	AttachToSocketOr(VentScorch, Panel, ZoneSocketScorch, ZoneBayScorchFallback);
	AttachToSocketOr(FloorScorch, Panel, ZoneSocketScorchFloor, ZoneBayFloorScorchFallback);
}

void AShipEngineBayZoneActor::ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant)
{
	using namespace TTMShipZoneActorsLocal;

	const bool bDented = State.State == EShipZoneState::Dented;
	const bool bBroken = State.State == EShipZoneState::Holed;
	const bool bPatched = State.State == EShipZoneState::Patched;

	// Door: shut, ajar (dented, patched), open (broken)
	DoorTargetYaw = bBroken ? DoorOpenYawDeg : (bDented || bPatched) ? DoorAjarYawDeg : 0.0f;
	if (bInstant)
	{
		DoorYaw = DoorTargetYaw;
		AttachToSocketOr(JunctionDoor, JunctionBody, ZoneSocketDoor, ZoneBoxDoorFallback, FTransform(FRotator(0.0f, DoorYaw, 0.0f)));
	}

	// Fuse: popped out of its seat while broken
	const FTransform FuseOffset = bBroken ? FTransform(FRotator(FusePopTiltDeg, 0.0f, 0.0f), FVector(0.0f, 0.0f, FusePopOutCm)) : FTransform::Identity;
	AttachToSocketOr(Fuse, JunctionBody, ZoneSocketFuse, ZoneBoxFuseFallback, FuseOffset);

	// Scorch above the box: small once it has sparked, full once it has broken; stays for the mission (WorstState)
	const int32 WorstSeverity = ShipDamage::GetStateSeverity(State.WorstState);
	const int32 HoledSeverity = ShipDamage::GetStateSeverity(EShipZoneState::Holed);
	const int32 DentedSeverity = ShipDamage::GetStateSeverity(EShipZoneState::Dented);
	const bool bShowBoxScorch = WorstSeverity >= DentedSeverity && BoxScorch->GetStaticMesh() != nullptr;
	BoxScorch->SetVisibility(bShowBoxScorch);
	BoxScorch->SetRelativeScale3D(FVector(WorstSeverity >= HoledSeverity ? 1.0f : BoxScorchSmallScale));

	VentScorch->SetVisibility(State.bScorched && VentScorch->GetStaticMesh() != nullptr);
	FloorScorch->SetVisibility(State.bScorched && !State.bOnFire && FloorScorch->GetStaticMesh() != nullptr);

	if (UNiagaraComponent* Sparks = SetEffect(SparksFx, SparksSystem, JunctionBody, ZoneSocketSparks, ZoneBoxSparksFallback, FTransform::Identity, bDented || bBroken))
	{
		Sparks->SetVariableFloat(ZoneSparksRateParam, bBroken ? SparksRateFast : SparksRateSlow);
	}
	SetEffect(SmokeFx, SmokeSystem, JunctionBody, ZoneSocketSmoke, ZoneBoxSmokeFallback, FTransform::Identity, bBroken);
	SetEffect(FireFx, FireSystem, Panel, ZoneSocketFire, ZoneBayFireFallback, FTransform::Identity, State.bOnFire);
}

void AShipEngineBayZoneActor::AnimateVisual(float DeltaSeconds)
{
	if (FMath::IsNearlyEqual(DoorYaw, DoorTargetYaw, 0.01f))
	{
		return;
	}
	const float Alpha = DoorResponseSeconds > KINDA_SMALL_NUMBER ? 1.0f - FMath::Exp(-DeltaSeconds / DoorResponseSeconds) : 1.0f;
	DoorYaw = FMath::IsNearlyEqual(DoorYaw, DoorTargetYaw, 0.2f) ? DoorTargetYaw : FMath::Lerp(DoorYaw, DoorTargetYaw, Alpha);
	AttachToSocketOr(JunctionDoor, JunctionBody, TTMShipZoneActorsLocal::ZoneSocketDoor, TTMShipZoneActorsLocal::ZoneBoxDoorFallback,
		FTransform(FRotator(0.0f, DoorYaw, 0.0f)));
}

FTransform AShipEngineBayZoneActor::GetHoleWorldTransform() const
{
	return GetSocketOr(JunctionBody, TTMShipZoneActorsLocal::ZoneSocketSparks, TTMShipZoneActorsLocal::ZoneBoxSparksFallback);
}

// ---------------------------------------------------------------------------------------------------------------
// Nose

AShipNoseZoneActor::AShipNoseZoneActor()
{
	Zone = EShipDamageZone::Nose;
	MountSocket = TEXT("Glass");
	Root->SetMobility(EComponentMobility::Movable);

	Cracked = MakeVisualPart(TEXT("Cracked"), Root);
	Shattered = MakeVisualPart(TEXT("Shattered"), Root);
	Patched = MakeVisualPart(TEXT("Patched"), Root);
	JunkTray = MakeVisualPart(TEXT("JunkTray"), Root);
	JunkTape = MakeVisualPart(TEXT("JunkTape"), Root);
	JunkFoil = MakeVisualPart(TEXT("JunkFoil"), Root);
	for (UStaticMeshComponent* Part : { Cracked.Get(), Shattered.Get(), Patched.Get(), JunkTray.Get(), JunkTape.Get(), JunkFoil.Get() })
	{
		TTMShipZoneActorsLocal::ZoneSetMovable(Part);
	}

	CrackedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Windshield_Cracked")));
	ShatteredMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Windshield_Shattered")));
	PatchedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Windshield_Patched")));
	JunkTrayMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Tray")));
	JunkTapeMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Tape")));
	JunkFoilMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Foil")));
	HissSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_Hiss")));
}

void AShipNoseZoneActor::LoadArt()
{
	TTMFlightDeckAssets::ApplyMesh(Cracked, CrackedMesh);
	TTMFlightDeckAssets::ApplyMesh(Shattered, ShatteredMesh);
	TTMFlightDeckAssets::ApplyMesh(Patched, PatchedMesh);
	TTMFlightDeckAssets::ApplyMesh(JunkTray, JunkTrayMesh);
	TTMFlightDeckAssets::ApplyMesh(JunkTape, JunkTapeMesh);
	TTMFlightDeckAssets::ApplyMesh(JunkFoil, JunkFoilMesh);
}

void AShipNoseZoneActor::ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant)
{
	using namespace TTMShipZoneActorsLocal;

	const bool bHoled = State.State == EShipZoneState::Holed;
	Cracked->SetVisibility(State.State == EShipZoneState::Dented && Cracked->GetStaticMesh() != nullptr);
	Shattered->SetVisibility(bHoled && Shattered->GetStaticMesh() != nullptr);
	Patched->SetVisibility(State.State == EShipZoneState::Patched && Patched->GetStaticMesh() != nullptr);

	JunkTray->SetVisibility((State.JunkMask & ShipDamage::JunkTray) != 0 && JunkTray->GetStaticMesh() != nullptr);
	JunkTape->SetVisibility((State.JunkMask & ShipDamage::JunkTape) != 0 && JunkTape->GetStaticMesh() != nullptr);
	JunkFoil->SetVisibility((State.JunkMask & ShipDamage::JunkFoil) != 0 && JunkFoil->GetStaticMesh() != nullptr);

	SetEffect(HissFx, HissSystem, Shattered, ZoneSocketHole, ZoneGlassHoleFallback, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(HissScale)), bHoled);
}

FTransform AShipNoseZoneActor::GetHoleWorldTransform() const
{
	return GetSocketOr(Shattered, TTMShipZoneActorsLocal::ZoneSocketHole, TTMShipZoneActorsLocal::ZoneGlassHoleFallback);
}

#undef LOCTEXT_NAMESPACE
