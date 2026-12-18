// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/ShipZoneActors.h"
#include "Damage/ShipDamageComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Repair/RepairSfxSubsystem.h"
#include "EVA/EvaJobComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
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

	/** NS_Zap's target (the smacker's chest, world space). */
	const FName ZoneZapTargetParam(TEXT("User.Target"));

	/** F5.7 placeholder splice plate (a flat cube 44 x 12 x 1 cm on the rail) while SM_Zone_TieDown_Bolted is missing. */
	const FTransform ZoneBoltedPlaceholder(FQuat::Identity, FVector(0.0f, 0.0f, 3.5f), FVector(0.44f, 0.12f, 0.01f));

	/** F5.5 placeholder tape over the windshield hole (a flat cube 40 x 40 cm, 1 cm in front of it). */
	const FTransform ZoneTapeCoverPlaceholder(FQuat::Identity, FVector(1.0f, 0.0f, 0.0f), FVector(0.005f, 0.4f, 0.4f));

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
	TapeFlap = MakeVisualPart(TEXT("TapeFlap"), Panel);
	BoltedTieDown = MakeVisualPart(TEXT("BoltedTieDown"), Root);
	for (UStaticMeshComponent* Part : { Panel.Get(), DadoVent.Get(), WallScorch.Get(), FloorScorch.Get(), PoppedTieDown.Get(), TapeFlap.Get(), BoltedTieDown.Get() })
	{
		ZoneSetMovable(Part);
	}
	TapeFlap->SetCastShadow(false);
	TapeFlap->SetVisibility(false);
	BoltedTieDown->SetVisibility(false);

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
	PanelTapedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_WallPanel_Taped")));
	TapeFlapMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_TapeFlap")));
	BoltedTieDownMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_TieDown_Bolted")));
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

	// F5d: the taped panel, the flap and the bolted rail (BasicShapes cubes while the flap and the splice plate are missing)
	TapedPanel = TTMFlightDeckAssets::LoadMeshIfPresent(PanelTapedMesh);
	UStaticMesh* FlapMesh = TTMFlightDeckAssets::LoadMeshIfPresent(TapeFlapMesh);
	TapeFlap->SetStaticMesh(FlapMesh ? FlapMesh : PlaceholderCube.Get());
	UStaticMesh* BoltedMesh = TTMFlightDeckAssets::LoadMeshIfPresent(BoltedTieDownMesh);
	BoltedTieDown->SetStaticMesh(BoltedMesh ? BoltedMesh : PlaceholderCube.Get());
	BoltedTieDown->SetRelativeTransform(BoltedMesh ? TieDownRelative : ZoneBoltedPlaceholder * TieDownRelative);

	Label->SetText(LabelText.IsEmpty() ? ZoneDefaultLabel(Zone) : LabelText);
}

void AShipWallZoneActor::ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant)
{
	using namespace TTMShipZoneActorsLocal;

	// F6b: a dent banged out with the mallet looks intact inside (only a riveted plate shows its rivets)
	const bool bBangedOut = State.State == EShipZoneState::Fixed && State.FixedBy == EShipZoneFixedBy::BangedOut;
	const int32 StateIndex = bBangedOut ? static_cast<int32>(EShipZoneState::Intact) : static_cast<int32>(State.State);
	UStaticMesh* PanelMesh = PanelMeshes.IsValidIndex(StateIndex) ? PanelMeshes[StateIndex] : nullptr;
	if (!PanelMesh && PanelMeshes.Num() > 0)
	{
		PanelMesh = PanelMeshes[0];	// a state mesh not imported yet: keep the intact panel
	}
	// F5.5: a taped hole (still Holed) shows the taped panel and its loose flap
	const bool bTapedHole = State.State == EShipZoneState::Holed && GetRepairShown().bTaped;
	if (bTapedHole && TapedPanel)
	{
		PanelMesh = TapedPanel;
	}
	ShowMesh(Panel, PanelMesh);
	PlaceTapeFlap(TapeFlap, Panel, bTapedHole && TapedPanel != nullptr, false, ZoneWallHoleFallback);

	// The cabins' fire source; the hold has no vent and never burns
	const bool bCabin = ShipDamage::CanZoneBurn(Zone);
	DadoVent->SetVisibility(bCabin && DadoVent->GetStaticMesh() != nullptr);
	WallScorch->SetVisibility(bCabin && State.bScorched && WallScorch->GetStaticMesh() != nullptr);
	FloorScorch->SetVisibility(bCabin && State.bScorched && !State.bOnFire && FloorScorch->GetStaticMesh() != nullptr);

	// F5.7: the popped tie-down (cargo level hold) follows the repair component's rail flags, not the zone state. Its
	// collision follows bRailSolid: the server turns it on once nothing overlaps it (so it never appears inside a crate),
	// and every machine obeys the same flag, so no player is corrected by a wall only one machine has.
	const bool bRail = UsesPoppedTieDown();
	const bool bShowTieDown = bRail && GetRepairShown().bRailPopped && PoppedTieDown->GetStaticMesh() != nullptr;
	PoppedTieDown->SetVisibility(bShowTieDown);
	SetTieDownCollision(bShowTieDown && GetRepairShown().bRailSolid);
	BoltedTieDown->SetVisibility(bRail && GetRepairShown().bRailBolted && BoltedTieDown->GetStaticMesh() != nullptr);

	// F5c: the hiss only while air goes out (not over a plate, tape or a plug); F5.5: it creeps back as the tape lets go
	// F5 art pass: NS_Hiss "User.Mode" 1 = the leak, 2 = only the edge whistle (a plug, a seated plate, the tape's last
	// seconds)
	const int32 HissMode = GetRepairShown().HissMode;
	ApplyHissMode(SetEffect(HissFx, HissSystem, Panel, ZoneSocketHole, ZoneWallHoleFallback, FTransform::Identity,
		State.State == EShipZoneState::Holed && HissMode != 0), HissMode);
	SetEffect(FireFx, FireSystem, DadoVent, ZoneSocketFire, ZoneVentFireFallback, FTransform(FVector(26.0f, 0.0f, 0.0f)), bCabin && State.bOnFire);	// 26 cm out from the vent so the back flames clear the wall (art round 2)
}

FTransform AShipWallZoneActor::GetHoleWorldTransform() const
{
	return GetSocketOr(Panel, TTMShipZoneActorsLocal::ZoneSocketHole, TTMShipZoneActorsLocal::ZoneWallHoleFallback);
}

FTransform AShipWallZoneActor::GetPatchSeatWorldTransform() const
{
	static const FName PatchSeatSocket(TEXT("PatchSeat"));
	return Panel && Panel->DoesSocketExist(PatchSeatSocket) ? Panel->GetSocketTransform(PatchSeatSocket, RTS_World) : GetHoleWorldTransform();
}

void AShipWallZoneActor::SetTieDownCollision(bool bOn)
{
	if (!PoppedTieDown || bTieDownCollisionOn == bOn)
	{
		return;
	}
	bTieDownCollisionOn = bOn;
	if (bOn)
	{
		// A bump crates and boots catch on; the Use trace and the camera go through to the tie-down point's ring
		PoppedTieDown->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		PoppedTieDown->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		PoppedTieDown->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	else
	{
		PoppedTieDown->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	}
}

void AShipWallZoneActor::AnimateVisual(float DeltaSeconds)
{
	AnimateTapeFlap(TapeFlap, DeltaSeconds);
}

bool AShipWallZoneActor::IsPoppedTieDownClear() const
{
	const UWorld* World = GetWorld();
	if (!UsesPoppedTieDown() || !PoppedTieDown || !PoppedTieDown->GetStaticMesh() || !World)
	{
		return false;
	}
	const FBox Bounds = PoppedTieDown->Bounds.GetBox();
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZoneTieDownClear), false, this);
	// Only things that physically collide hold it off (crates, players, passengers). Query-only boxes do not: the
	// tie-down point's own Use box (a WorldDynamic box on the D-ring) would otherwise keep it off forever. (physics-netcode)
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Bounds.GetCenter(), FQuat::Identity, Objects, FCollisionShape::MakeBox(Bounds.GetExtent()), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Other = Overlap.GetComponent();
		if (Other && CollisionEnabledHasPhysics(Other->GetCollisionEnabled()))
		{
			return false;
		}
	}
	return true;
}

void AShipWallZoneActor::OnRepairShownChanged(const FTTMZoneRepairShown& Old, const FShipZoneNetState& State)
{
	Super::OnRepairShownChanged(Old, State);
	if (!UsesPoppedTieDown())
	{
		return;
	}
	const FVector RailAt = GetTieDownWorldTransform().GetLocation();
	if (!Old.bRailPopped && GetRepairShown().bRailPopped)
	{
		PlayKitSound(TEXT("StrapTwang"), RailAt);
	}
	else if (!Old.bRailBolted && GetRepairShown().bRailBolted)
	{
		PlayKitSound(TEXT("BoltClunk"), RailAt);
	}
}

FTransform AShipWallZoneActor::GetFireWorldTransform() const
{
	// Same place as the fire effect (ApplyZoneVisual): the vent's Fire socket, 26 cm out
	return FTransform(FVector(26.0f, 0.0f, 0.0f)) * GetSocketOr(DadoVent, TTMShipZoneActorsLocal::ZoneSocketFire, TTMShipZoneActorsLocal::ZoneVentFireFallback);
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
	ZapSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_Zap")));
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
	// F5.6: the wrench put the fuse back (sparks and smoke stop); the door stays open until "Shut the box"
	const bool bFuseOut = bBroken && !GetRepairShown().bFuseIn;

	// The door slams when the box is reset (Holed -> Patched), not on the first look
	if (!bInstant && bLastBoxStateKnown && LastBoxState == EShipZoneState::Holed && bPatched)
	{
		PlayKitSound(TEXT("BoxDoorSlam"), GetHoleWorldTransform().GetLocation());
	}
	LastBoxState = State.State;
	bLastBoxStateKnown = true;

	// Door: shut, ajar (dented, patched), open (broken)
	DoorTargetYaw = bBroken ? DoorOpenYawDeg : (bDented || bPatched) ? DoorAjarYawDeg : 0.0f;
	if (bInstant)
	{
		DoorYaw = DoorTargetYaw;
		AttachToSocketOr(JunctionDoor, JunctionBody, ZoneSocketDoor, ZoneBoxDoorFallback, FTransform(FRotator(0.0f, DoorYaw, 0.0f)));
	}

	// Fuse: popped out of its seat while broken (until the wrench reseats it)
	const FTransform FuseOffset = bFuseOut ? FTransform(FRotator(FusePopTiltDeg, 0.0f, 0.0f), FVector(0.0f, 0.0f, FusePopOutCm)) : FTransform::Identity;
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

	if (UNiagaraComponent* Sparks = SetEffect(SparksFx, SparksSystem, JunctionBody, ZoneSocketSparks, ZoneBoxSparksFallback, FTransform::Identity, bDented || bFuseOut))
	{
		Sparks->SetVariableFloat(ZoneSparksRateParam, bFuseOut ? SparksRateFast : SparksRateSlow);
	}
	if (IsGameWorldActor())
	{
		URepairSfxSubsystem::SetLoop(BoxSparksLoop, JunctionBody, ZoneSocketSparks, ZoneBoxSparksFallback.GetLocation(), TEXT("BoxSparks"),
			bDented || bFuseOut, bFuseOut ? 1.0f : 0.6f);
	}
	SetEffect(SmokeFx, SmokeSystem, JunctionBody, ZoneSocketSmoke, ZoneBoxSmokeFallback, FTransform::Identity, bFuseOut);
	SetEffect(FireFx, FireSystem, Panel, ZoneSocketFire, ZoneBayFireFallback, FTransform::Identity, State.bOnFire);
}

void AShipEngineBayZoneActor::AnimateVisual(float DeltaSeconds)
{
	using namespace TTMShipZoneActorsLocal;

	// F5.6: every smack shakes the box a few millimetres
	if (ShakeLeft > 0.0f)
	{
		ShakeLeft = FMath::Max(0.0f, ShakeLeft - DeltaSeconds);
		const FVector Jiggle = ShakeLeft > 0.0f ? FMath::VRand() * SmackShakeCm : FVector::ZeroVector;
		AttachToSocketOr(JunctionBody, Panel, ZoneSocketJunctionBox, ZoneBayBoxFallback, FTransform(Jiggle));
	}

	if (FMath::IsNearlyEqual(DoorYaw, DoorTargetYaw, 0.01f))
	{
		return;
	}
	const float Alpha = DoorResponseSeconds > KINDA_SMALL_NUMBER ? 1.0f - FMath::Exp(-DeltaSeconds / DoorResponseSeconds) : 1.0f;
	DoorYaw = FMath::IsNearlyEqual(DoorYaw, DoorTargetYaw, 0.2f) ? DoorTargetYaw : FMath::Lerp(DoorYaw, DoorTargetYaw, Alpha);
	AttachToSocketOr(JunctionDoor, JunctionBody, TTMShipZoneActorsLocal::ZoneSocketDoor, TTMShipZoneActorsLocal::ZoneBoxDoorFallback,
		FTransform(FRotator(0.0f, DoorYaw, 0.0f)));
}

void AShipEngineBayZoneActor::PlayBoxSmack(bool bWorked, bool bDented, const APawn* Smacker)
{
	using namespace TTMShipZoneActorsLocal;

	const FTransform SparksAt = GetHoleWorldTransform();
	ShakeLeft = SmackShakeSeconds;
	PlayKitSound(TEXT("SmackThud"), SparksAt.GetLocation());
	if (bWorked || bDented)
	{
		return;	// it worked: the state change snaps the fuse and door home; dented: "It's fine. Probably."
	}
	// ZAP: one flash and bolts toward the smacker (Starlight, never blue: Docs/Art/InsideRepairs_Brief.md call 4)
	PlayKitSound(TEXT("Zap"), SparksAt.GetLocation());
	if (UNiagaraComponent* Zap = SpawnKitFxOnce(ZapSystem, SparksAt))
	{
		const FVector Chest = Smacker ? Smacker->GetActorLocation() + FVector(0.0f, 0.0f, 30.0f) : SparksAt.GetLocation() + SparksAt.GetUnitAxis(EAxis::X) * 100.0f;
		Zap->SetVariableVec3(ZoneZapTargetParam, Chest);
	}
}

void AShipEngineBayZoneActor::OnRepairShownChanged(const FTTMZoneRepairShown& Old, const FShipZoneNetState& State)
{
	Super::OnRepairShownChanged(Old, State);
	if (!Old.bFuseIn && GetRepairShown().bFuseIn)
	{
		PlayKitSound(TEXT("FuseClick"), GetHoleWorldTransform().GetLocation());
	}
}

FTransform AShipEngineBayZoneActor::GetUseBoxWorldTransform(FVector& OutExtent) const
{
	// The whole junction box (its bounds, 5 cm bigger), so "Smack it" works wherever you hit it
	if (JunctionBody && JunctionBody->GetStaticMesh())
	{
		const FBox Box = JunctionBody->Bounds.GetBox();
		OutExtent = Box.GetExtent() + FVector(5.0f);
		return FTransform(Box.GetCenter());
	}
	OutExtent = FVector(15.0f, 20.0f, 25.0f);
	return FTransform(GetHoleWorldTransform().GetLocation());
}

FTransform AShipEngineBayZoneActor::GetHoleWorldTransform() const
{
	return GetSocketOr(JunctionBody, TTMShipZoneActorsLocal::ZoneSocketSparks, TTMShipZoneActorsLocal::ZoneBoxSparksFallback);
}

FTransform AShipEngineBayZoneActor::GetFireWorldTransform() const
{
	return GetSocketOr(Panel, TTMShipZoneActorsLocal::ZoneSocketFire, TTMShipZoneActorsLocal::ZoneBayFireFallback);
}

// ---------------------------------------------------------------------------------------------------------------
// Nose

namespace TTMNoseJunkSpotsLocal
{
	// The ship layout windshield (Art/FirstPlayable/build_ship.py, "L1 6-7. the windshield frames") in the Glass socket's
	// frame (deck axes, cm, UE: +X toward the nose, +Y starboard). The front plane rises 40 deg above horizontal from the
	// sill (the socket); each side pane is the front plane turned 45 deg about the hinge line at Y -+101, 50 outboard x 60
	// up the slope, its centre 50 up the slope.
	constexpr float NoseJunkSlopeDeg = 40.0f;
	constexpr float NoseJunkSideTurnDeg = 45.0f;
	constexpr float NoseJunkHingeCm = 101.0f;
	constexpr float NoseJunkSidePaneWidthCm = 50.0f;
	constexpr float NoseJunkSidePaneUpCm = 50.0f;

	/** Where each piece was built (front-plane u to starboard, v up the slope, cm): tray on the pilot's pane over the reticle
	 *  point, tape across the centre post, foil on the copilot's pane's lower half (build_ship.py "junk: ... re-posed"). */
	const FVector2D NoseJunkBuiltAt[3] = { FVector2D(-58.0f, 43.5f), FVector2D(0.0f, 55.0f), FVector2D(50.0f, 28.0f) };

	/** F7a spots on the front plane: the pilot's pane over the reticle point, and higher on the same pane (a third piece). */
	const FVector2D NoseJunkFrontSpot(-58.0f, 43.5f);
	const FVector2D NoseJunkFrontHighSpot(-50.0f, 80.0f);

	/** The offset (Glass frame to Glass frame) that moves piece PieceIndex from where it was built to Spot. */
	FTransform NoseJunkSpotOffset(int32 PieceIndex, int32 Spot)
	{
		const float SlopeRad = FMath::DegreesToRadians(NoseJunkSlopeDeg);
		const FVector U(0.0f, 1.0f, 0.0f);
		const FVector V(-FMath::Cos(SlopeRad), 0.0f, FMath::Sin(SlopeRad));
		const FVector2D Built = NoseJunkBuiltAt[FMath::Clamp(PieceIndex, 0, 2)];
		const FVector BuiltPoint = U * Built.X + V * Built.Y;
		if (Spot != ShipDamage::JunkSpotPilotSide)
		{
			const FVector2D To = Spot == ShipDamage::JunkSpotPilotFrontHigh ? NoseJunkFrontHighSpot : NoseJunkFrontSpot;
			return FTransform(FQuat::Identity, U * To.X + V * To.Y - BuiltPoint);
		}
		// The pilot's side pane: the same piece turned from the front plane onto that pane's plane, centred on the pane.
		// Both frames are (across to starboard, up the slope, across x up = out of the glass)
		const FVector N = (U ^ V);
		const float TurnRad = FMath::DegreesToRadians(NoseJunkSideTurnDeg);
		const FVector Hinge = U * -NoseJunkHingeCm;
		const FVector Outboard = (-U * FMath::Cos(TurnRad) - N * FMath::Sin(TurnRad)).GetSafeNormal();
		const FVector SideCentre = Hinge + Outboard * (NoseJunkSidePaneWidthCm * 0.5f) + V * NoseJunkSidePaneUpCm;
		const FVector SideX = -Outboard;
		const FQuat Front(FMatrix(U, V, U ^ V, FVector::ZeroVector));
		const FQuat Side(FMatrix(SideX, V, SideX ^ V, FVector::ZeroVector));
		const FQuat Turn = Side * Front.Inverse();
		return FTransform(Turn, SideCentre - Turn.RotateVector(BuiltPoint));
	}
}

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
	Taped = MakeVisualPart(TEXT("Taped"), Root);
	TapeCover = MakeVisualPart(TEXT("TapeCover"), Root);
	TapeFlap = MakeVisualPart(TEXT("TapeFlap"), Root);
	for (UStaticMeshComponent* Part : { Cracked.Get(), Shattered.Get(), Patched.Get(), JunkTray.Get(), JunkTape.Get(), JunkFoil.Get(), Taped.Get(), TapeCover.Get(), TapeFlap.Get() })
	{
		TTMShipZoneActorsLocal::ZoneSetMovable(Part);
	}
	for (UStaticMeshComponent* Part : { Taped.Get(), TapeCover.Get(), TapeFlap.Get() })
	{
		Part->SetVisibility(false);
		Part->SetCastShadow(false);
	}

	CrackedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Windshield_Cracked")));
	ShatteredMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Windshield_Shattered")));
	PatchedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Windshield_Patched")));
	JunkTrayMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Tray")));
	JunkTapeMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Tape")));
	JunkFoilMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Foil")));
	TapedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Windshield_Taped")));
	TapeFlapMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_TapeFlap")));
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
	TTMFlightDeckAssets::ApplyMesh(Taped, TapedMesh);
	UStaticMesh* FlapMesh = TTMFlightDeckAssets::LoadMeshIfPresent(TapeFlapMesh);
	TapeFlap->SetStaticMesh(FlapMesh ? FlapMesh : PlaceholderCube.Get());
	TapeCover->SetStaticMesh(PlaceholderCube);
}

void AShipNoseZoneActor::ApplyZoneVisual(const FShipZoneNetState& State, bool bInstant)
{
	using namespace TTMShipZoneActorsLocal;

	const bool bHoled = State.State == EShipZoneState::Holed;
	// F5.5: taped, the taped windshield replaces the shattered one; while it is missing, a flat cube of tape on the hole
	const bool bTapedHole = bHoled && GetRepairShown().bTaped;
	const bool bTapedMesh = bTapedHole && Taped->GetStaticMesh() != nullptr;
	Cracked->SetVisibility(State.State == EShipZoneState::Dented && Cracked->GetStaticMesh() != nullptr);
	Shattered->SetVisibility(bHoled && !bTapedMesh && Shattered->GetStaticMesh() != nullptr);
	Patched->SetVisibility(State.State == EShipZoneState::Patched && Patched->GetStaticMesh() != nullptr);
	Taped->SetVisibility(bTapedMesh);
	const bool bTapeCover = bTapedHole && !bTapedMesh && TapeCover->GetStaticMesh() != nullptr;
	TapeCover->SetVisibility(bTapeCover);
	if (bTapeCover)
	{
		AttachToSocketOr(TapeCover, Shattered, ZoneSocketHole, ZoneGlassHoleFallback, ZoneTapeCoverPlaceholder);
	}
	PlaceTapeFlap(TapeFlap, bTapedMesh ? Taped.Get() : Shattered.Get(), bTapedHole, bTapeCover, ZoneGlassHoleFallback);

	PlaceJunkSpots(State);
	JunkTray->SetVisibility((State.JunkMask & ShipDamage::JunkTray) != 0 && JunkTray->GetStaticMesh() != nullptr);
	JunkTape->SetVisibility((State.JunkMask & ShipDamage::JunkTape) != 0 && JunkTape->GetStaticMesh() != nullptr);
	JunkFoil->SetVisibility((State.JunkMask & ShipDamage::JunkFoil) != 0 && JunkFoil->GetStaticMesh() != nullptr);

	const int32 HissMode = GetRepairShown().HissMode;
	ApplyHissMode(SetEffect(HissFx, HissSystem, Shattered, ZoneSocketHole, ZoneGlassHoleFallback, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(HissScale)),
		bHoled && HissMode != 0), HissMode);
}

UNiagaraComponent* AShipWallZoneActor::GetFireEffect() const
{
	return FireFx;
}

FTransform AShipWallZoneActor::GetWrenchJobWorldTransform() const
{
	return UsesPoppedTieDown() ? GetTieDownWorldTransform() : Super::GetWrenchJobWorldTransform();
}

UNiagaraComponent* AShipEngineBayZoneActor::GetFireEffect() const
{
	return FireFx;
}

void AShipNoseZoneActor::AnimateVisual(float DeltaSeconds)
{
	AnimateTapeFlap(TapeFlap, DeltaSeconds);
	AnimateJunkPeel();
}

void AShipNoseZoneActor::BeginPlay()
{
	Super::BeginPlay();
	// F6b: the junk's rest poses (the strokes tip them from here); F7a: on their spots
	CaptureJunkHome();
	bJunkRestCaptured = true;
}

void AShipNoseZoneActor::CaptureJunkHome()
{
	if (bJunkHomeCaptured)
	{
		return;
	}
	bJunkHomeCaptured = true;
	int32 BitCount = 0;
	const uint8* Bits = TTMEvaJobs::GetJunkBits(BitCount);
	for (int32 Index = 0; Index < BitCount && Index < 3; ++Index)
	{
		const UStaticMeshComponent* Piece = GetJunkComponent(Bits[Index]);
		JunkHome[Index] = Piece ? Piece->GetRelativeTransform() : FTransform::Identity;
		JunkRest[Index] = JunkHome[Index];
		JunkLiftShown[Index] = 0.0f;
		JunkSpotShown[Index] = INDEX_NONE;
	}
}

void AShipNoseZoneActor::PlaceJunkSpots(const FShipZoneNetState& State)
{
	// Game worlds only: a pose set in the editor would be saved with the level and then offset twice
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	CaptureJunkHome();
	int32 BitCount = 0;
	const uint8* Bits = TTMEvaJobs::GetJunkBits(BitCount);
	for (int32 Index = 0; Index < BitCount && Index < 3; ++Index)
	{
		UStaticMeshComponent* Piece = GetJunkComponent(Bits[Index]);
		if (!Piece || (State.JunkMask & Bits[Index]) == 0)
		{
			continue;
		}
		const int32 Spot = ShipDamage::GetJunkSpot(State.JunkSpots, Bits[Index]);
		if (Spot == JunkSpotShown[Index])
		{
			continue;
		}
		JunkSpotShown[Index] = Spot;
		// The piece's own pose (built in the Glass frame), then the move onto the spot (Glass frame to Glass frame)
		const int32 PieceIndex = Bits[Index] == ShipDamage::JunkTray ? 0 : (Bits[Index] == ShipDamage::JunkTape ? 1 : 2);
		JunkRest[Index] = JunkHome[Index] * TTMNoseJunkSpotsLocal::NoseJunkSpotOffset(PieceIndex, Spot);
		Piece->SetRelativeTransform(JunkRest[Index]);
		JunkLiftShown[Index] = 0.0f;
	}
}

UStaticMeshComponent* AShipNoseZoneActor::GetJunkComponent(uint8 JunkBit) const
{
	switch (JunkBit)
	{
	case ShipDamage::JunkTray:	return JunkTray;
	case ShipDamage::JunkTape:	return JunkTape;
	case ShipDamage::JunkFoil:	return JunkFoil;
	default:					return nullptr;
	}
}

FVector AShipNoseZoneActor::GetJunkScrapeWorldLocation(uint8 JunkBit) const
{
	static const FName ScrapePointSocket(TEXT("ScrapePoint"));
	const UStaticMeshComponent* Piece = GetJunkComponent(JunkBit);
	if (!Piece)
	{
		return GetHoleWorldTransform().GetLocation();
	}
	if (Piece->GetStaticMesh() && Piece->DoesSocketExist(ScrapePointSocket))
	{
		return Piece->GetSocketLocation(ScrapePointSocket);
	}
	return Piece->GetStaticMesh() ? Piece->Bounds.Origin : Piece->GetComponentLocation();
}

void AShipNoseZoneActor::AnimateJunkPeel()
{
	static const FName PeelEdgeSocket(TEXT("PeelEdge"));
	const UEvaJobComponent* Jobs = bJunkRestCaptured ? UEvaJobComponent::Get(this) : nullptr;
	if (!Jobs)
	{
		return;
	}
	const FEvaZoneJobNetState& Job = Jobs->GetJob(EShipDamageZone::Nose);
	const float PerStroke = Jobs->GetTuning().PeelLiftPerStrokeDeg;
	int32 BitCount = 0;
	const uint8* Bits = TTMEvaJobs::GetJunkBits(BitCount);
	for (int32 Index = 0; Index < BitCount && Index < 3; ++Index)
	{
		UStaticMeshComponent* Piece = GetJunkComponent(Bits[Index]);
		const float Lift = PerStroke * static_cast<float>(Job.GetStrokes(Bits[Index]));
		if (!Piece || FMath::IsNearlyEqual(Lift, JunkLiftShown[Index]))
		{
			continue;
		}
		JunkLiftShown[Index] = Lift;
		// NewRelative = PeelEdge^-1, the lift about the edge's +Y (+X tips toward +Z, off the glass), PeelEdge, then rest
		const FTransform Edge = Piece->GetStaticMesh() && Piece->DoesSocketExist(PeelEdgeSocket)
			? Piece->GetSocketTransform(PeelEdgeSocket, RTS_Component) : FTransform::Identity;
		const FTransform EdgeNoScale(Edge.GetRotation(), Edge.GetLocation());
		const FTransform LiftRot(FRotator(Lift, 0.0f, 0.0f));
		Piece->SetRelativeTransform(EdgeNoScale.Inverse() * LiftRot * EdgeNoScale * JunkRest[Index]);
	}
}

// Part zones (F6b)

AShipPartZoneActor::AShipPartZoneActor()
{
	Zone = EShipDamageZone::ThrusterLeft;
	Root->SetMobility(EComponentMobility::Movable);
	// OuterUseExtent stays zero: the zone's default (thrusters 60x110x110, antenna 40x60x60; GetOuterUseExtent)
}

FTransform AShipNoseZoneActor::GetHoleWorldTransform() const
{
	return GetSocketOr(Shattered, TTMShipZoneActorsLocal::ZoneSocketHole, TTMShipZoneActorsLocal::ZoneGlassHoleFallback);
}

FTransform AShipNoseZoneActor::GetPatchSeatWorldTransform() const
{
	static const FName PatchSeatSocket(TEXT("PatchSeat"));
	return Shattered && Shattered->DoesSocketExist(PatchSeatSocket) ? Shattered->GetSocketTransform(PatchSeatSocket, RTS_World) : GetHoleWorldTransform();
}

#undef LOCTEXT_NAMESPACE
