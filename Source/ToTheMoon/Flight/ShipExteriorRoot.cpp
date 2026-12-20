// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Components/SceneComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMShipExteriorGroundLocal
{
	/** ttm.Ground.Debug 1: draw the taxi line, the mains and the nose wheel (every machine, not in Shipping). */
	static int32 GShipGroundDebug = 0;
	static FAutoConsoleVariableRef CVarShipGroundDebug(TEXT("ttm.Ground.Debug"), GShipGroundDebug,
		TEXT("Earth launch: draw the taxi line (blue), the mains (yellow) and the nose wheel (orange) on the moving field."));

	/** The gray box's tarmac slabs are this thick (cm); their tops sit on the apron. */
	constexpr float GroundGrayTarmacThickCm = 30.0f;

	/** E3: the standing edge post's mesh name (the level's posts), and the gray box's knocked colour. */
	const TCHAR* const GroundEdgePostMeshName = TEXT("SM_Field_EdgePost");
	const FLinearColor GroundGrayPostKnocked(0.85f, 0.05f, 0.03f);
	const FLinearColor GroundGrayPostStanding(0.93f, 0.88f, 0.74f);
}

const FName AShipExteriorRoot::FarTag(TEXT("ShipExterior_Far"));
const FName AShipExteriorRoot::NearTag(TEXT("ShipExterior_Near"));
const FName AShipExteriorRoot::DestinationTag(TEXT("ShipExterior_Destination"));
const FName AShipExteriorRoot::GateTag(TEXT("ShipExterior_Gate"));
const FName AShipExteriorRoot::GroundTag(TEXT("ShipExterior_Ground"));
const FName AShipExteriorRoot::EdgePostTag(TEXT("EdgePost"));

AShipExteriorRoot::AShipExteriorRoot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = false;

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetMobility(EComponentMobility::Static);
	RootComponent = Pivot;

	// Earth launch E3: the tarmac of the E2 layout (field m): the apron (90 x 140 by the terminal), taxiway A (23 m wide,
	// from the apron to the runway), runway 27 (1600 x 45)
	TarmacRectsM.Add(FBox2D(FVector2D(-23.12, -50.0), FVector2D(66.88, 90.0)));
	TarmacRectsM.Add(FBox2D(FVector2D(39.5, -300.0), FVector2D(62.5, -50.0)));
	TarmacRectsM.Add(FBox2D(FVector2D(-69.0, -345.0), FVector2D(1531.0, -300.0)));

	// A hard reference, so the cook takes the knocked-over post along (the levels only place standing ones)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PostDown(TEXT("/Game/Art/FirstPlayable/Meshes/SM_Field_EdgePost_Down.SM_Field_EdgePost_Down"));
	if (PostDown.Succeeded())
	{
		EdgePostDownMesh = PostDown.Object;
	}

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

	BuildTaxiRoute();

	UE_LOG(LogShipNav, Log, TEXT("[Exterior] %s: %d far, %d near, %d destination, %d gate, %d ground, %d origin actor(s); %.0f cm per nav metre; docked yaw %.0f; taxi line %s, %.0f m."),
		*GetName(), FarLayer.Num(), NearLayer.Num(), DestinationLayer.Num(), GateLayer.Num(), GroundLayer.Num(), OriginLayer.Num(), NavToWorldScale, DestinationDockedYawDeg,
		*TaxiRoute.Source, TaxiRoute.GetLength());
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
	// The field is walkable at the gate (the exterior switch turns its collision on and off), so no collision warning
	for (AActor* Actor : GroundActors)
	{
		AddToLayer(GroundLayer, Actor, TEXT("ground"), Seen, false);
	}
	for (AActor* Actor : OriginActors)
	{
		AddToLayer(OriginLayer, Actor, TEXT("origin"), Seen);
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
			else if (Actor->ActorHasTag(GroundTag))
			{
				AddToLayer(GroundLayer, Actor, TEXT("ground"), Seen, false);
			}
			else if (Actor->ActorHasTag(OriginTag))
			{
				AddToLayer(OriginLayer, Actor, TEXT("origin"), Seen);
			}
		}
	}
}

void AShipExteriorRoot::AddToLayer(TArray<FExteriorLayerActor>& Layer, AActor* Actor, const TCHAR* LayerName, TSet<AActor*>& Seen, bool bWarnCollision)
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

	if (bWarnCollision && Actor->GetActorEnableCollision())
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

	// Earth launch E1: the airfield, by the inverse of the 2D ground pose (at the gate: identity, nothing moves)
	const FTransform Ground = ComputeGroundLayerTransform(State.GroundX, State.GroundY, State.GroundHeadingDeg, State.AltitudeM, GetGroundLayerPitchDeg(State));
	if (!bAppliedOnce || !Ground.Equals(LastGround, 1.e-4))
	{
		ApplyLayer(GroundLayer, Ground);
		LastGround = Ground;
	}
#if !UE_BUILD_SHIPPING
	if (TTMShipExteriorGroundLocal::GShipGroundDebug != 0)
	{
		DrawGroundDebug(Ground);
	}
#endif

	// After the move, so it never shows a frame at the old spot
	for (const FExteriorLayerActor& Entry : DestinationLayer)
	{
		AActor* Actor = Entry.Actor.Get();
		if (Actor && Actor->IsHidden() == bShowDestination)
		{
			Actor->SetActorHiddenInGame(!bShowDestination);
		}
	}

	// Earth launch E5: the white-out, the sky keys and the Origin Earth (Flight/ShipExteriorSky.cpp; cosmetic)
	if (GetNetMode() != NM_DedicatedServer)
	{
		TickSky(*Nav, Inverse);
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

// ---------------------------------------------------------------------------------------------------------------
// Earth launch E1: the ground layer

FTransform AShipExteriorRoot::ComputeGroundLayerTransform(float GroundXM, float GroundYM, float GroundHeadingDeg, float AltitudeM, float PitchDeg) const
{
	if (GroundXM == 0.0f && GroundYM == 0.0f && GroundHeadingDeg == 0.0f && AltitudeM == 0.0f && PitchDeg == 0.0f)
	{
		return FTransform::Identity;
	}
	// A field point p (pivot frame, at rest) is drawn at R^-1 (p - C - T) + C: C the contact point, T the mains' move (and,
	// E4, their height), R the ship's heading and nose-up on the field (yaw H, then pitch P)
	const FVector Contact = GroundContactPointCm;
	const FVector Move(GroundXM * 100.0, GroundYM * 100.0, AltitudeM * 100.0);
	const FTransform ToContact(FQuat::Identity, -(Contact + Move));
	const FTransform Turn(FRotator(PitchDeg, GroundHeadingDeg, 0.0).Quaternion().Inverse());
	const FTransform Back(FQuat::Identity, Contact);
	return ToContact * Turn * Back;
}

float AShipExteriorRoot::GetGroundLayerPitchDeg(const FShipNavNetState& State)
{
	const bool bPitched = State.Mode == EShipNavMode::TakeoffRoll || State.Mode == EShipNavMode::Climb || State.Mode == EShipNavMode::Ascent;
	return bPitched ? static_cast<float>(State.Attitude.Pitch) : 0.0f;
}

FVector AShipExteriorRoot::FieldToRestWorld(const FVector2D& FieldM, float HeightCm) const
{
	const FVector Local = GroundContactPointCm + FVector(FieldM.X * 100.0, FieldM.Y * 100.0, HeightCm);
	return GetShipPivotTransform().TransformPosition(Local);
}

FVector2D AShipExteriorRoot::RestWorldToField(const FVector& World) const
{
	const FVector Local = GetShipPivotTransform().InverseTransformPosition(World) - GroundContactPointCm;
	return FVector2D(Local.X / 100.0, Local.Y / 100.0);
}

const FShipTaxiRoute& AShipExteriorRoot::GetTaxiRoute() const
{
	if (!bTaxiRouteBuilt)
	{
		BuildTaxiRoute();
	}
	return TaxiRoute;
}

void AShipExteriorRoot::BuildTaxiRoute() const
{
	bTaxiRouteBuilt = true;

	const ATaxiRoute* RouteActor = TaxiRouteActor;
	if (!RouteActor && GetWorld())
	{
		for (TActorIterator<ATaxiRoute> It(GetWorld()); It; ++It)
		{
			RouteActor = *It;
			break;
		}
	}
	bHasRouteActor = RouteActor != nullptr;

	const USplineComponent* Spline = RouteActor ? RouteActor->Spline.Get() : nullptr;
	if (Spline && Spline->GetSplineLength() > 100.0f)
	{
		// The spline's world points, read before the layer has moved anything (BeginPlay, ship at the gate)
		FShipTaxiRoute Route;
		const float LengthCm = Spline->GetSplineLength();
		const float StepCm = FMath::Max(RouteActor->SampleStepM, 0.1f) * 100.0f;
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(LengthCm / StepCm));
		for (int32 Index = 0; Index <= Steps; ++Index)
		{
			const float At = FMath::Min(LengthCm, Index * StepCm);
			Route.Points.Add(RestWorldToField(Spline->GetLocationAtDistanceAlongSpline(At, ESplineCoordinateSpace::World)));
		}
		Route.Finish();
		Route.HoldShortAlongM = RouteActor->HoldShortAlongM;
		Route.Source = RouteActor->GetName();
		TaxiRoute = MoveTemp(Route);
	}
	else
	{
		if (RouteActor)
		{
			UE_LOG(LogShipNav, Warning, TEXT("[Exterior] %s has no spline (or under 1 m): using the default taxi line."), *RouteActor->GetName());
		}
		TaxiRoute = FShipTaxiRoute::MakeDefault();
	}
}

int32 AShipExteriorRoot::SpawnGrayBoxField()
{
	using namespace TTMShipExteriorGroundLocal;

	UWorld* World = GetWorld();
	if (!World || bGrayBoxSpawned)
	{
		return 0;
	}
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Cube)
	{
		UE_LOG(LogShipNav, Warning, TEXT("[Exterior] Gray-box field: /Engine/BasicShapes/Cube is missing (cooked build?): nothing spawned."));
		return 0;
	}
	bGrayBoxSpawned = true;

	const FShipTaxiRoute& Route = GetTaxiRoute();
	const FTransform RestFrame = GetShipPivotTransform();
	int32 Count = 0;
	TSet<AActor*> Seen;
	for (const FExteriorLayerActor& Entry : GroundLayer)
	{
		Seen.Add(Entry.Actor.Get());
	}

	// One box: centre (m, field frame), size (m), yaw (deg, field frame), its top at TopCm above the apron
	auto Box = [&](const TCHAR* /*Name*/, const FVector2D& CentreM, const FVector& SizeM, float YawDeg, float TopCm, const FLinearColor& Color) -> AStaticMeshActor*
	{
		const FVector Location = FieldToRestWorld(CentreM, TopCm - SizeM.Z * 50.0f);
		const FRotator Rotation = (RestFrame.GetRotation() * FRotator(0.0, YawDeg, 0.0).Quaternion()).Rotator();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation, Params);
		if (!Actor)
		{
			return nullptr;
		}
		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Cube);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(SizeM.Z > 1.0);
		if (BaseMaterial)
		{
			if (UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, Actor))
			{
				Material->SetVectorParameterValue(TEXT("Color"), Color);
				Mesh->SetMaterial(0, Material);
			}
		}
		Actor->SetActorScale3D(SizeM);	// the engine cube is 1 m
		Actor->SetActorEnableCollision(false);
		Actor->Tags.Add(GroundTag);
		AddToLayer(GroundLayer, Actor, TEXT("ground"), Seen, false);
		++Count;
		return Actor;
	};

	const FLinearColor Grass(0.20f, 0.42f, 0.12f);
	const FLinearColor Tarmac(0.12f, 0.12f, 0.13f);
	const FLinearColor LineBlue(0.05f, 0.25f, 0.85f);
	const FLinearColor StopRed(0.85f, 0.05f, 0.03f);
	const FLinearColor TreeGreen(0.08f, 0.28f, 0.10f);
	const FLinearColor Concrete(0.60f, 0.58f, 0.55f);

	// Grass 4 x 4 km, 5 cm under the tarmac tops; the apron round the gate, taxiway A, runway 27 (E2 layout, field m)
	Box(TEXT("Grass"), FVector2D(500.0, -300.0), FVector(4000.0, 4000.0, 0.2), 0.0f, -5.0f, Grass);
	Box(TEXT("Apron"), FVector2D(21.88, 20.0), FVector(90.0, 140.0, GroundGrayTarmacThickCm / 100.0f), 0.0f, 0.0f, Tarmac);
	Box(TEXT("TaxiwayA"), FVector2D(51.0, -175.0), FVector(23.0, 250.0, GroundGrayTarmacThickCm / 100.0f), 0.0f, 0.0f, Tarmac);
	Box(TEXT("Runway27"), FVector2D(731.0, -322.5), FVector(1600.0, 45.0, GroundGrayTarmacThickCm / 100.0f), 0.0f, 0.0f, Tarmac);

	// The taxi line: 3 m dashes every 6 m, 3 cm up, and the line-up diamond at its end
	if (Route.IsValid())
	{
		int32 Dash = 0;
		for (float Along = 1.5f; Along < Route.GetLength() - 1.5f; Along += 6.0f, ++Dash)
		{
			float Heading = 0.0f;
			const FVector2D At = Route.GetPointAt(Along, &Heading);
			Box(*FString::Printf(TEXT("Line_%02d"), Dash), At, FVector(3.0, 0.3, 0.04), Heading, 3.0f, LineBlue);
		}
		float EndHeading = 0.0f;
		const FVector2D End = Route.GetPointAt(Route.GetLength(), &EndHeading);
		Box(TEXT("LineUpDiamond"), End, FVector(1.6, 1.6, 0.04), EndHeading + 45.0f, 3.0f, LineBlue);
		if (Route.HoldShortAlongM > 0.0f)
		{
			float BarHeading = 0.0f;
			const FVector2D Bar = Route.GetPointAt(Route.HoldShortAlongM, &BarHeading);
			Box(TEXT("StopBar"), Bar, FVector(0.6, 23.0, 0.3), BarHeading, 30.0f, StopRed);
		}
	}

	// E3: the edge posts along taxiway A (E2: both sides, 1.5 m outside the edge, every 25 m from 65 to 240 m), unless the
	// level has its own (E2_EdgePost_*: two posts in one place would both go down under one wheel)
	bEdgePostsBuilt = false;
	const int32 LevelPosts = GetEdgePostCount();
	for (int32 Y = 65; LevelPosts == 0 && Y < 265; Y += 25)
	{
		for (const double Side : { -1.0, 1.0 })
		{
			if (AStaticMeshActor* Post = Box(TEXT("EdgePost"), FVector2D(51.0 + Side * 13.0, -Y), FVector(0.26, 0.26, 1.2), 0.0f, 120.0f, GroundGrayPostStanding))
			{
				Post->Tags.Add(EdgePostTag);
			}
		}
	}
	bEdgePostsBuilt = false;

	// The tower (E2: 41 m, HF (190, 150) m) and a ring of tree cubes 300 m - 1.5 km out, never on the runway line
	Box(TEXT("Tower"), FVector2D(181.0, 150.0), FVector(6.0, 6.0, 41.0), 0.0f, 4100.0f, Concrete);
	FRandomStream Random(7);
	int32 Trees = 0;
	for (int32 Try = 0; Try < 400 && Trees < 40; ++Try)
	{
		const float Angle = Random.FRandRange(0.0f, 2.0f * PI);
		const float Range = Random.FRandRange(300.0f, 1500.0f);
		const FVector2D At = FVector2D(400.0, -150.0) + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Range;
		if (FMath::Abs(At.Y + 322.5) < 90.0 && At.X > -200.0 && At.X < 1700.0)
		{
			continue;
		}
		const float Height = Random.FRandRange(8.0f, 16.0f);
		Box(*FString::Printf(TEXT("Tree_%02d"), Trees), At, FVector(Height * 0.5f, Height * 0.5f, Height), Random.FRandRange(0.0f, 90.0f), Height * 100.0f, TreeGreen);
		++Trees;
	}

	UE_LOG(LogShipNav, Log, TEXT("[Exterior] Gray-box field: %d actor(s) spawned in the ground layer (%d in it now); apron at the pivot %+.0f cm, taxi line %s %.0f m."),
		Count, GroundLayer.Num(), GroundContactPointCm.Z, *Route.Source, Route.GetLength());
	bAppliedOnce = false;	// re-place everything (the new actors) on the next tick
	return Count;
}

void AShipExteriorRoot::DrawGroundDebug(const FTransform& LayerMove) const
{
#if ENABLE_DRAW_DEBUG
	UWorld* World = GetWorld();
	const FShipTaxiRoute& Route = GetTaxiRoute();
	if (!World || !Route.IsValid())
	{
		return;
	}
	const FTransform RestFrame = GetShipPivotTransform();
	const FTransform Move = LayerMove * RestFrame;
	auto ToWorld = [&](const FVector2D& FieldM)
	{
		return Move.TransformPosition(GroundContactPointCm + FVector(FieldM.X * 100.0, FieldM.Y * 100.0, 10.0));
	};
	FVector Previous = ToWorld(Route.GetPointAt(0.0f));
	for (float Along = 5.0f; Along <= Route.GetLength() + 4.9f; Along += 5.0f)
	{
		const FVector Next = ToWorld(Route.GetPointAt(FMath::Min(Along, Route.GetLength())));
		DrawDebugLine(World, Previous, Next, FColor(30, 90, 255), false, -1.0f, 0, 20.0f);
		Previous = Next;
	}
	if (Route.HoldShortAlongM > 0.0f)
	{
		DrawDebugSphere(World, ToWorld(Route.GetPointAt(Route.HoldShortAlongM)), 150.0f, 8, FColor::Red);
	}
	// The ship's own points never move: the mains and the nose wheel (wheelbase from the nav's taxi tuning)
	const FVector Mains = RestFrame.TransformPosition(GroundContactPointCm + FVector(0.0, 0.0, 10.0));
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const float WheelbaseCm = Nav ? Nav->GetTaxiTuning().WheelbaseM * 100.0f : 1000.0f;
	const FVector Nose = RestFrame.TransformPosition(GroundContactPointCm + FVector(WheelbaseCm, 0.0, 10.0));
	DrawDebugSphere(World, Mains, 60.0f, 8, FColor::Yellow);
	DrawDebugSphere(World, Nose, 60.0f, 8, FColor(255, 140, 20));
	DrawDebugLine(World, Mains, Nose, FColor(255, 140, 20), false, -1.0f, 0, 8.0f);
#endif
}

// ---------------------------------------------------------------------------------------------------------------
// Earth launch E3: edge posts and the tarmac

void AShipExteriorRoot::BuildEdgePosts() const
{
	using namespace TTMShipExteriorGroundLocal;
	if (bEdgePostsBuilt || !HasActorBegunPlay())
	{
		// Not before BeginPlay gathered the ground layer (a client's first replication can come earlier)
		return;
	}
	bEdgePostsBuilt = true;
	EdgePosts.Reset();
	const FTransform RestFrame = GetShipPivotTransform();
	for (const FExteriorLayerActor& Entry : GroundLayer)
	{
		AActor* Actor = Entry.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		UStaticMeshComponent* Mesh = Actor->FindComponentByClass<UStaticMeshComponent>();
		UStaticMesh* Shown = Mesh ? Mesh->GetStaticMesh() : nullptr;
		const bool bLevelPost = Shown && Shown->GetFName() == FName(GroundEdgePostMeshName);
		if (!bLevelPost && !Actor->ActorHasTag(EdgePostTag))
		{
			continue;
		}
		FEdgePost& Post = EdgePosts.AddDefaulted_GetRef();
		Post.Actor = Actor;
		Post.FieldM = RestWorldToField((Entry.RestRelative * RestFrame).GetLocation());
		Post.StandingMesh = Shown;
	}
	// The same order on every machine: by field position (rounded to the centimetre)
	EdgePosts.Sort([](const FEdgePost& A, const FEdgePost& B)
	{
		const int64 AX = FMath::RoundToInt64(A.FieldM.X * 100.0), BX = FMath::RoundToInt64(B.FieldM.X * 100.0);
		return AX != BX ? AX < BX : FMath::RoundToInt64(A.FieldM.Y * 100.0) < FMath::RoundToInt64(B.FieldM.Y * 100.0);
	});
	if (EdgePosts.Num() > 0)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Exterior] %d edge post(s) in the ground layer."), EdgePosts.Num());
	}
}

int32 AShipExteriorRoot::GetEdgePostCount() const
{
	BuildEdgePosts();
	return EdgePosts.Num();
}

FVector2D AShipExteriorRoot::GetEdgePostFieldM(int32 Index) const
{
	BuildEdgePosts();
	return EdgePosts.IsValidIndex(Index) ? EdgePosts[Index].FieldM : FVector2D::ZeroVector;
}

void AShipExteriorRoot::SetEdgePostKnocked(int32 Index, bool bKnocked)
{
	using namespace TTMShipExteriorGroundLocal;
	BuildEdgePosts();
	if (!EdgePosts.IsValidIndex(Index) || EdgePosts[Index].bKnocked == bKnocked)
	{
		return;
	}
	FEdgePost& Post = EdgePosts[Index];
	Post.bKnocked = bKnocked;
	AActor* Actor = Post.Actor.Get();
	UStaticMeshComponent* Mesh = Actor ? Actor->FindComponentByClass<UStaticMeshComponent>() : nullptr;
	if (!Mesh)
	{
		return;
	}
	UStaticMesh* Standing = Post.StandingMesh.Get();
	if (Standing && Standing->GetFName() == FName(GroundEdgePostMeshName) && EdgePostDownMesh)
	{
		// The level's post: the knocked-over sibling (same pivot, lying along +X); the layer keeps moving the actor
		Mesh->SetStaticMesh(bKnocked ? EdgePostDownMesh.Get() : Standing);
	}
	else if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
	{
		// The gray box's post: red when knocked (its transform belongs to the ground layer)
		Material->SetVectorParameterValue(TEXT("Color"), bKnocked ? GroundGrayPostKnocked : GroundGrayPostStanding);
	}
}

bool AShipExteriorRoot::IsOnTarmac(const FVector2D& FieldM) const
{
	if (TarmacRectsM.Num() == 0)
	{
		return true;	// no tarmac given: no grass anywhere
	}
	for (const FBox2D& Rect : TarmacRectsM)
	{
		if (Rect.bIsValid && Rect.IsInsideOrOn(FieldM))
		{
			return true;
		}
	}
	return false;
}
