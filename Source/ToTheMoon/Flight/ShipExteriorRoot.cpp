// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Components/SceneComponent.h"
#include "Components/ArrowComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

const FName AShipExteriorRoot::FarTag(TEXT("ShipExterior_Far"));
const FName AShipExteriorRoot::NearTag(TEXT("ShipExterior_Near"));
const FName AShipExteriorRoot::DestinationTag(TEXT("ShipExterior_Destination"));
const FName AShipExteriorRoot::GateTag(TEXT("ShipExterior_Gate"));

AShipExteriorRoot::AShipExteriorRoot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = false;

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetMobility(EComponentMobility::Static);
	RootComponent = Pivot;

#if WITH_EDITORONLY_DATA
	NoseArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("NoseArrow"));
	if (NoseArrow)
	{
		NoseArrow->SetupAttachment(Pivot);
		NoseArrow->ArrowSize = 4.0f;
		NoseArrow->ArrowColor = FColor(255, 140, 20);
		NoseArrow->bIsScreenSizeScaled = false;
	}
#endif
}

AShipExteriorRoot* AShipExteriorRoot::Get(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AShipExteriorRoot> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

FTransform AShipExteriorRoot::GetShipPivotTransform() const
{
	return HasActorBegunPlay() ? RestPivot : GetActorTransform();
}

void AShipExteriorRoot::BeginPlay()
{
	Super::BeginPlay();

	RestPivot = GetActorTransform();
	RestPivot.SetScale3D(FVector::OneVector);
	GatherLayers();

	UE_LOG(LogShipNav, Log, TEXT("[Exterior] %s: %d far, %d near, %d destination, %d gate actor(s); %.0f cm per nav metre; docked yaw %.0f."),
		*GetName(), FarLayer.Num(), NearLayer.Num(), DestinationLayer.Num(), GateLayer.Num(), NavToWorldScale, DestinationDockedYawDeg);
}

void AShipExteriorRoot::GatherLayers()
{
	TSet<AActor*> Seen;
	Seen.Add(this);

	for (AActor* Actor : FarActors)
	{
		AddToLayer(FarLayer, Actor, TEXT("far"), Seen);
	}
	for (AActor* Actor : NearActors)
	{
		AddToLayer(NearLayer, Actor, TEXT("near"), Seen);
	}
	for (AActor* Actor : DestinationActors)
	{
		AddToLayer(DestinationLayer, Actor, TEXT("destination"), Seen);
	}
	for (AActor* Actor : GateActors)
	{
		AddToLayer(GateLayer, Actor, TEXT("gate"), Seen);
	}

	if (bGatherTaggedActors)
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			AActor* Actor = *It;
			if (Actor->ActorHasTag(FarTag))
			{
				AddToLayer(FarLayer, Actor, TEXT("far"), Seen);
			}
			else if (Actor->ActorHasTag(NearTag))
			{
				AddToLayer(NearLayer, Actor, TEXT("near"), Seen);
			}
			else if (Actor->ActorHasTag(DestinationTag))
			{
				AddToLayer(DestinationLayer, Actor, TEXT("destination"), Seen);
			}
			else if (Actor->ActorHasTag(GateTag))
			{
				AddToLayer(GateLayer, Actor, TEXT("gate"), Seen);
			}
		}
	}
}

void AShipExteriorRoot::AddToLayer(TArray<FExteriorLayerActor>& Layer, AActor* Actor, const TCHAR* LayerName, TSet<AActor*>& Seen)
{
	if (!Actor || Seen.Contains(Actor))
	{
		return;
	}
	Seen.Add(Actor);

	USceneComponent* Root = Actor->GetRootComponent();
	if (!Root)
	{
		UE_LOG(LogShipNav, Warning, TEXT("[Exterior] %s has no root component; not in the %s layer."), *Actor->GetName(), LayerName);
		return;
	}

	if (Root->Mobility != EComponentMobility::Movable)
	{
		if (!bMakeLayerActorsMovable)
		{
			UE_LOG(LogShipNav, Warning, TEXT("[Exterior] %s is not Movable; left out of the %s layer."), *Actor->GetName(), LayerName);
			return;
		}
		UE_LOG(LogShipNav, Warning, TEXT("[Exterior] %s was not Movable; made Movable for the %s layer (set it in the level)."), *Actor->GetName(), LayerName);
		Root->SetMobility(EComponentMobility::Movable);
	}

	if (Actor->GetActorEnableCollision())
	{
		UE_LOG(LogShipNav, Warning, TEXT("[Exterior] %s has collision on; exterior scenery should be NoCollision (it moves through the world)."), *Actor->GetName());
	}

	FExteriorLayerActor& Entry = Layer.AddDefaulted_GetRef();
	Entry.Actor = Actor;
	Entry.RestRelative = Actor->GetActorTransform().GetRelativeTransform(RestPivot);
}

void AShipExteriorRoot::ApplyLayer(const TArray<FExteriorLayerActor>& Layer, const FTransform& LayerTransform) const
{
	const FTransform LayerWorld = LayerTransform * RestPivot;
	for (const FExteriorLayerActor& Entry : Layer)
	{
		if (AActor* Actor = Entry.Actor.Get())
		{
			Actor->SetActorTransform(Entry.RestRelative * LayerWorld, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

void AShipExteriorRoot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		// Clients: the game state has not arrived yet. The exterior stays at rest.
		return;
	}

	// Run after the nav's own tick (its smoothed state for this frame); takes effect from the next frame
	if (!bTickPrerequisiteSet)
	{
		AddTickPrerequisiteComponent(Nav);
		bTickPrerequisiteSet = true;
	}

	const FShipNavNetState& State = Nav->GetRenderState();
	const FQuat Attitude = Nav->GetDrawAttitude();	// the nav attitude, plus the F2 scripted roll while one runs
	const FQuat Inverse = Attitude.Inverse();

	// Far: rotation only. Turning right turns the universe left.
	const FTransform Far(Inverse);

	// Near: the inverse of the ship's pose in the route frame (metres -> cm)
	const FVector ShipRouteCm = FVector(State.Distance, State.Lateral, State.Vertical) * NavToWorldScale;
	const FTransform Near = FTransform(Attitude, ShipRouteCm).Inverse();

	// Destination: at the dock stop ahead, in the ship's frame; pulled in and shrunk past the draw distance.
	// Only once there is a dock stop: it is planned when Cruise starts (DockDistance is 0 on the pad, in the climb and in
	// the Boarding-pass Check), so before that it would be drawn behind the ship. Hidden until then.
	// F7: its actors are placed for the docked pose, tail-first (DestinationDockedYawDeg 180), so the layer turns with the
	// docked attitude; in the back-in (and after) it is always full size, right behind the DOCK camera.
	const FShipNavLegInfo& Leg = Nav->GetLegInfo();
	const bool bShowDestination = (State.Mode == EShipNavMode::Flight && Leg.DockDistance > 0.0f)
		|| ((State.Mode == EShipNavMode::Docking || State.Mode == EShipNavMode::Docked) && Leg.DockDistance + 1.0f >= State.Distance);
	const FQuat DockedFrameRotation = Inverse * FRotator(0.0f, DestinationDockedYawDeg, 0.0f).Quaternion();
	const FVector ToDockedPivot = Inverse.RotateVector(FVector(Leg.DockDistance - State.Distance, -State.Lateral, -State.Vertical) * NavToWorldScale);
	FVector ToDestination = ToDockedPivot;
	double DestinationScale = 1.0;
	const double DestinationRange = ToDestination.Size();
	const EShipDockPhase DockPhase = Nav->GetDockPhase();
	const bool bFullSize = State.Mode == EShipNavMode::Docked || DockPhase == EShipDockPhase::BackIn || DockPhase == EShipDockPhase::Bounce
		|| DockPhase == EShipDockPhase::GoAround || DockPhase == EShipDockPhase::Latched;
	if (DestinationRange > DestinationMaxDrawDistanceCm && !bFullSize)
	{
		DestinationScale = DestinationMaxDrawDistanceCm / DestinationRange;
		ToDestination *= DestinationScale;
	}
	const FTransform Destination(DockedFrameRotation, ToDestination, FVector(DestinationScale));

	const bool bFarChanged = !bAppliedOnce || !Far.Equals(LastFar, 1.e-6);
	const bool bNearChanged = !bAppliedOnce || !Near.Equals(LastNear, 1.e-4);
	const bool bDestinationChanged = !bAppliedOnce || !Destination.Equals(LastDestination, 1.e-4);

	if (bFarChanged)
	{
		ApplyLayer(FarLayer, Far);
		LastFar = Far;
	}
	if (bNearChanged)
	{
		ApplyLayer(NearLayer, Near);
		LastNear = Near;
	}
	if (bDestinationChanged && bShowDestination)
	{
		ApplyLayer(DestinationLayer, Destination);
		LastDestination = Destination;
	}
	// F7: the approach gate (each beacon on its own line of sight), shown with the destination
	ApplyGateLayer(FTransform(DockedFrameRotation, ToDockedPivot), bShowDestination);

	// After the move, so it never shows a frame at the old spot
	for (const FExteriorLayerActor& Entry : DestinationLayer)
	{
		AActor* Actor = Entry.Actor.Get();
		if (Actor && Actor->IsHidden() == bShowDestination)
		{
			Actor->SetActorHiddenInGame(!bShowDestination);
		}
	}
	bAppliedOnce = true;
}

void AShipExteriorRoot::ApplyGateLayer(const FTransform& DockedFrame, bool bShow)
{
	if (GateLayer.Num() == 0)
	{
		return;
	}

	if (bShow)
	{
		for (const FExteriorLayerActor& Entry : GateLayer)
		{
			AActor* Actor = Entry.Actor.Get();
			if (!Actor)
			{
				continue;
			}
			// Where the beacon is relative to the ship's pivot; past the draw distance it is pulled in along its own line of
			// sight and shrunk by the same ratio (the same apparent size from the pivot), so it stays inside the starfield
			// sphere far out and is life size as the ship flies through it
			FTransform Relative = Entry.RestRelative * DockedFrame;
			const FVector Location = Relative.GetLocation();
			const double Range = Location.Size();
			if (Range > DestinationMaxDrawDistanceCm)
			{
				const double Scale = DestinationMaxDrawDistanceCm / Range;
				Relative.SetLocation(Location * Scale);
				Relative.SetScale3D(Relative.GetScale3D() * Scale);
			}
			Actor->SetActorTransform(Relative * RestPivot, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	if (bGateShown != bShow)
	{
		bGateShown = bShow;
		for (const FExteriorLayerActor& Entry : GateLayer)
		{
			if (AActor* Actor = Entry.Actor.Get())
			{
				Actor->SetActorHiddenInGame(!bShow);
			}
		}
	}
}
