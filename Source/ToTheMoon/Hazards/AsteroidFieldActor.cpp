// Copyright Epic Games, Inc. All Rights Reserved.

#include "Hazards/AsteroidFieldActor.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "DrawDebugHelpers.h"
#include "Misc/PackageName.h"

namespace TTMAsteroidActorLocal
{
	/** Debug draw: rocks within this range (m) get a sphere and a line to the hull. */
	constexpr float ActorDebugRangeM = 400.0f;

	FSoftObjectPath ActorMaterialPath(const TCHAR* Name)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/Materials/%s.%s"), Name, Name));
	}

	FSoftObjectPath ActorFxPath(const TCHAR* Name)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/FX/%s.%s"), Name, Name));
	}

	/** The asset if its package exists (no load warning for art that is not imported yet). */
	template <typename TAsset>
	TAsset* ActorLoadIfPresent(const TSoftObjectPtr<TAsset>& Asset)
	{
		if (Asset.IsNull())
		{
			return nullptr;
		}
		if (TAsset* Loaded = Asset.Get())
		{
			return Loaded;
		}
		const FString PackageName = Asset.ToSoftObjectPath().GetLongPackageName();
		if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return Asset.LoadSynchronous();
	}

	/** The mesh's radius from its bounds (cm, centred pivot assumed): fallback meshes only. */
	float ActorBoundsRadiusCm(const UStaticMesh* Mesh)
	{
		if (!Mesh)
		{
			return 50.0f;
		}
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		return FMath::Max(static_cast<float>(Bounds.BoxExtent.GetMax()), 1.0f);
	}
}

AAsteroidFieldActor::AAsteroidFieldActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = false;
	SetCanBeDamaged(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	using namespace TTMAsteroidActorLocal;
	static const TCHAR* const Sizes[3] = { TEXT("Small"), TEXT("Medium"), TEXT("Large") };
	TArray<TSoftObjectPtr<UStaticMesh>>* Lists[3] = { &SmallMeshes, &MediumMeshes, &LargeMeshes };
	for (int32 Size = 0; Size < 3; ++Size)
	{
		for (int32 Variant = 1; Variant <= 3; ++Variant)
		{
			const FString Name = FString::Printf(TEXT("SM_Asteroid_%s_%02d"), Sizes[Size], Variant);
			Lists[Size]->Add(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(*Name)));
		}
	}
	JunkMeshes.Add(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Tray"))));
	JunkMeshes.Add(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Tape"))));
	JunkMeshes.Add(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Zone_Junk_Foil"))));
	FallbackRockMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	FallbackJunkMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));

	HazardMaterial = TSoftObjectPtr<UMaterialInterface>(ActorMaterialPath(TEXT("MI_Palette_Rock")));
	DecorMaterial = TSoftObjectPtr<UMaterialInterface>(ActorMaterialPath(TEXT("MI_Palette")));
	FallbackMaterial = TSoftObjectPtr<UMaterialInterface>(ActorMaterialPath(TEXT("MI_Palette")));
	ShatterSystem = TSoftObjectPtr<UNiagaraSystem>(ActorFxPath(TEXT("NS_RockShatter")));
}

void AAsteroidFieldActor::SetField(UAsteroidFieldComponent* InField)
{
	Field = InField;
	bBuilt = false;
}

void AAsteroidFieldActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	bShown = false;
}

void AAsteroidFieldActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UAsteroidFieldComponent* FieldComponent = Field.Get();
	if (!FieldComponent)
	{
		return;
	}

	if (!bTickPrerequisiteSet)
	{
		if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			AddTickPrerequisiteComponent(Nav);
			bTickPrerequisiteSet = true;
		}
	}

	// Stand at the exterior root's pivot: the still ship's frame
	if (const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this))
	{
		NavToWorldScale = Exterior->GetNavToWorldScale();
		const FTransform Pivot = Exterior->GetShipPivotTransform();
		if (!GetActorTransform().Equals(Pivot, 0.01))
		{
			SetActorTransform(Pivot);
		}
	}

	const bool bWantShown = FieldComponent->HasLiveRocks();
	if (bWantShown != bShown)
	{
		bShown = bWantShown;
		SetActorHiddenInGame(!bShown);
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s: rocks %s."), HasAuthority() && GetNetMode() != NM_Client ? TEXT("Server") : TEXT("Client"),
			bShown ? TEXT("shown") : TEXT("hidden"));
	}
	if (!bShown)
	{
		return;
	}

	const uint32 Key = ComputeLayoutKey();
	if (!bBuilt || Key != LayoutKey)
	{
		LayoutKey = Key;
		Rebuild();
	}
	UpdatePlacement();
}

uint32 AAsteroidFieldActor::ComputeLayoutKey() const
{
	const UAsteroidFieldComponent* FieldComponent = Field.Get();
	if (!FieldComponent)
	{
		return 0;
	}
	const FAsteroidFieldNetState& Net = FieldComponent->GetNetState();
	uint32 Key = GetTypeHash(FieldComponent->GetFieldRocks().Num());
	Key = HashCombine(Key, GetTypeHash(FieldComponent->GetDecorRocks().Num()));
	Key = HashCombine(Key, GetTypeHash(Net.Seed));
	Key = HashCombine(Key, GetTypeHash(Net.WakeSerial));
	for (const FAsteroidRock& Rock : Net.DebugRocks)
	{
		Key = HashCombine(Key, GetTypeHash(static_cast<int32>(Rock.Size) | (static_cast<int32>(Rock.Variant) << 8) | (static_cast<int32>(Rock.JunkBit) << 16)));
	}
	// Pillbox P2: the split fragments (each a small rock of its own variant)
	for (const FAsteroidRock& Rock : FieldComponent->GetFragmentRocks())
	{
		Key = HashCombine(Key, GetTypeHash(static_cast<int32>(Rock.Variant) | 0x10000));
	}
	Key = HashCombine(Key, GetTypeHash(FieldComponent->GetFragmentRocks().Num()));
	return HashCombine(Key, GetTypeHash(Net.DebugRocks.Num()));
}

AAsteroidFieldActor::FRockInstanceRef AAsteroidFieldActor::AddInstanceFor(UStaticMesh* Mesh, UMaterialInterface* Material)
{
	FRockInstanceRef Ref;
	if (!Mesh)
	{
		return Ref;
	}

	const TPair<UStaticMesh*, UMaterialInterface*> MapKey(Mesh, Material);
	int32* Found = IsmByMeshAndMaterial.Find(MapKey);
	if (!Found)
	{
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		Ism->SetMobility(EComponentMobility::Movable);
		Ism->SetupAttachment(Root);
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetGenerateOverlapEvents(false);
		Ism->SetCanEverAffectNavigation(false);
		Ism->SetCastShadow(false);
		Ism->SetStaticMesh(Mesh);
		if (Material)
		{
			Ism->SetMaterial(0, Material);
		}
		Ism->RegisterComponent();
		const int32 Index = Isms.Add(Ism);
		Scratch.SetNum(Isms.Num());
		Found = &IsmByMeshAndMaterial.Add(MapKey, Index);
	}

	Ref.Ism = *Found;
	Ref.Instance = Isms[Ref.Ism]->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), false);
	return Ref;
}

void AAsteroidFieldActor::ResolveAssets(FResolvedAssets& Out) const
{
	using namespace TTMAsteroidActorLocal;

	const TArray<TSoftObjectPtr<UStaticMesh>>* Lists[3] = { &SmallMeshes, &MediumMeshes, &LargeMeshes };
	for (int32 Size = 0; Size < 3; ++Size)
	{
		Out.RockMeshes[Size].Reset();
		for (const TSoftObjectPtr<UStaticMesh>& Mesh : *Lists[Size])
		{
			Out.RockMeshes[Size].Add(TTMFlightDeckAssets::LoadMeshIfPresent(Mesh));
		}
	}
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		Out.JunkMeshes[Slot] = JunkMeshes.IsValidIndex(Slot) ? TTMFlightDeckAssets::LoadMeshIfPresent(JunkMeshes[Slot]) : nullptr;
	}
	Out.FallbackRock = ActorLoadIfPresent(FallbackRockMesh);
	Out.FallbackJunk = ActorLoadIfPresent(FallbackJunkMesh);
	UMaterialInterface* Fallback = ActorLoadIfPresent(FallbackMaterial);
	Out.Hazard = ActorLoadIfPresent(HazardMaterial);
	Out.Decor = ActorLoadIfPresent(DecorMaterial);
	Out.Hazard = Out.Hazard ? Out.Hazard : Fallback;
	Out.Decor = Out.Decor ? Out.Decor : Fallback;
}

AAsteroidFieldActor::FRockInstanceRef AAsteroidFieldActor::MakeRockRef(const FResolvedAssets& Assets, EAsteroidRockSize Size, int32 Variant, bool bDecor)
{
	using namespace TTMAsteroidActorLocal;

	const int32 SizeIndex = bDecor ? 2 : FMath::Clamp(static_cast<int32>(Size), 0, 2);
	const TArray<UStaticMesh*>& List = Assets.RockMeshes[SizeIndex];
	const float Authored = SizeIndex == 2 ? LargeAuthoredRadiusCm : (SizeIndex == 1 ? MediumAuthoredRadiusCm : SmallAuthoredRadiusCm);

	// The seeded variant (every machine the same); a missing variant takes the next one
	UStaticMesh* Mesh = nullptr;
	for (int32 Try = 0; Try < List.Num() && !Mesh; ++Try)
	{
		Mesh = List[(Variant + Try) % List.Num()];
	}
	float MeshRadius = Authored;
	if (!Mesh)
	{
		Mesh = Assets.FallbackRock;
		MeshRadius = ActorBoundsRadiusCm(Mesh);
	}

	FRockInstanceRef Ref = AddInstanceFor(Mesh, bDecor ? Assets.Decor : Assets.Hazard);
	Ref.MeshRadiusCm = MeshRadius;
	return Ref;
}

AAsteroidFieldActor::FRockInstanceRef AAsteroidFieldActor::MakeJunkRef(const FResolvedAssets& Assets, uint8 JunkBit)
{
	using namespace TTMAsteroidActorLocal;

	const int32 Slot = JunkBit == ::ShipDamage::JunkTape ? 1 : (JunkBit == ::ShipDamage::JunkFoil ? 2 : 0);
	UStaticMesh* Mesh = Assets.JunkMeshes[Slot];
	UMaterialInterface* Material = Assets.Hazard;

	if (Mesh)
	{
		// True size; the F3 meshes are pivoted on the windshield, so tumble them about their own centre
		FRockInstanceRef Ref = AddInstanceFor(Mesh, Material);
		Ref.bTrueSize = true;
		Ref.PivotOffsetCm = -Mesh->GetBounds().Origin;
		Ref.MeshRadiusCm = FMath::Max(static_cast<float>(Mesh->GetBounds().SphereRadius), 1.0f);
		return Ref;
	}

	// Cube fallback: a flat plate the junk's size
	Mesh = Assets.FallbackJunk;
	FRockInstanceRef Ref = AddInstanceFor(Mesh, Material);
	Ref.MeshRadiusCm = ActorBoundsRadiusCm(Mesh);
	Ref.ShapeScale = Slot == 1 ? FVector(0.6f, 0.6f, 0.25f) : (Slot == 2 ? FVector(0.8f, 0.6f, 0.1f) : FVector(1.0f, 0.7f, 0.12f));
	return Ref;
}

void AAsteroidFieldActor::Rebuild()
{
	const UAsteroidFieldComponent* FieldComponent = Field.Get();
	if (!FieldComponent)
	{
		return;
	}

	for (UInstancedStaticMeshComponent* Ism : Isms)
	{
		if (Ism)
		{
			Ism->ClearInstances();
		}
	}
	RockRefs.Reset();
	DecorRefs.Reset();
	DebugRefs.Reset();
	FragmentRefs.Reset();

	FResolvedAssets Assets;
	ResolveAssets(Assets);

	const FAsteroidFieldSpec& Spec = FieldComponent->GetSpec();
	for (const FAsteroidRock& Rock : FieldComponent->GetFieldRocks())
	{
		RockRefs.Add(Rock.Kind == EAsteroidRockKind::Junk ? MakeJunkRef(Assets, Rock.JunkBit) : MakeRockRef(Assets, Rock.Size, Rock.Variant, false));
	}
	for (const FAsteroidDecorRock& Decor : FieldComponent->GetDecorRocks())
	{
		DecorRefs.Add(MakeRockRef(Assets, EAsteroidRockSize::Large, Decor.Variant, true));
	}
	for (const FAsteroidRock& Rock : FieldComponent->GetNetState().DebugRocks)
	{
		DebugRefs.Add(MakeRockRef(Assets, Rock.Size, Rock.Variant, false));
	}
	for (const FAsteroidRock& Rock : FieldComponent->GetFragmentRocks())
	{
		FragmentRefs.Add(MakeRockRef(Assets, Rock.Size, Rock.Variant, false));
	}

	for (int32 Index = 0; Index < Isms.Num(); ++Index)
	{
		Scratch[Index].SetNum(Isms[Index] ? Isms[Index]->GetInstanceCount() : 0);
	}
	bBuilt = true;

	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Drawing %d rocks, %d decor, %d debug in %d instanced mesh(es) (hit shape: %s)."),
		RockRefs.Num(), DecorRefs.Num(), DebugRefs.Num(), Isms.Num(), Spec.bCompoundHull ? TEXT("compound 26 m hull") : TEXT("capsule"));
}

bool AAsteroidFieldActor::ComputeDrawPlacement(const FAsteroidShipPose& Pose, const FQuat& DrawInverse, const FVector& NavPosition,
	float RadiusM, FVector& OutLocalCm, float& OutScale) const
{
	OutLocalCm = DrawInverse.RotateVector(NavPosition - Pose.Position) * NavToWorldScale;
	OutScale = 1.0f;

	// Pull far rocks in along the line of sight and shrink them by the same ratio: same apparent size, same depth order,
	// inside the starfield sphere. The far side maps monotonically onto TrueDistance..MaxDrawDistance (one function for
	// the drawing and the Pillbox shot test, AsteroidField::DrawCompressionScale).
	OutScale = AsteroidField::DrawCompressionScale(OutLocalCm, RadiusM * NavToWorldScale, TrueDistanceCm, MaxDrawDistanceCm);
	OutLocalCm *= OutScale;
	return true;
}

FTransform AAsteroidFieldActor::MakeInstanceTransform(const FAsteroidShipPose& Pose, const FQuat& DrawInverse, const FVector& NavPosition,
	const FQuat& NavRotation, float RadiusM, const FRockInstanceRef& Ref, float Fade, bool bVisible) const
{
	const FVector RouteRelative = NavPosition - Pose.Position;
	if (!bVisible || Fade <= 0.0f || RouteRelative.X > DrawAheadM || RouteRelative.X < -DrawBehindM)
	{
		return FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	}

	FVector LocalCm;
	float DrawScale = 1.0f;
	ComputeDrawPlacement(Pose, DrawInverse, NavPosition, RadiusM, LocalCm, DrawScale);

	const float MeshScale = Ref.bTrueSize ? 1.0f : (RadiusM * NavToWorldScale) / FMath::Max(Ref.MeshRadiusCm, 1.0f);
	const float Uniform = MeshScale * DrawScale * FMath::Clamp(Fade, 0.0f, 1.0f);
	const FQuat Rotation = DrawInverse * NavRotation;
	const FVector Scale3D = Ref.ShapeScale * Uniform;
	// Position x spin x pivot offset (junk tumbles about its own centre)
	const FVector Location = LocalCm + Rotation.RotateVector(Ref.PivotOffsetCm * Scale3D);
	return FTransform(Rotation, Location, Scale3D);
}

bool AAsteroidFieldActor::NavToWorld(const FAsteroidShipPose& Pose, const FVector& NavPosition, float RadiusM, FVector& OutWorld, float& OutScale) const
{
	FVector LocalCm;
	ComputeDrawPlacement(Pose, Pose.Rotation.Inverse(), NavPosition, RadiusM, LocalCm, OutScale);
	OutWorld = GetActorTransform().TransformPosition(LocalCm);
	return true;
}

void AAsteroidFieldActor::UpdatePlacement()
{
	const UAsteroidFieldComponent* FieldComponent = Field.Get();
	FAsteroidShipPose Pose;
	if (!FieldComponent || !FieldComponent->GetRenderShipPose(Pose))
	{
		return;
	}

	const double Now = FieldComponent->GetRenderServerTime();
	const FQuat DrawInverse = Pose.Rotation.Inverse();
	const FAsteroidFieldNetState& Net = FieldComponent->GetNetState();

	for (TArray<FTransform>& List : Scratch)
	{
		for (FTransform& Transform : List)
		{
			Transform = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
		}
	}
	auto Put = [this](const FRockInstanceRef& Ref, const FTransform& Transform)
	{
		if (Scratch.IsValidIndex(Ref.Ism) && Scratch[Ref.Ism].IsValidIndex(Ref.Instance))
		{
			Scratch[Ref.Ism][Ref.Instance] = Transform;
		}
	};

	const TArray<FAsteroidRock>& Rocks = FieldComponent->GetFieldRocks();
	for (int32 Index = 0; Index < Rocks.Num() && Index < RockRefs.Num(); ++Index)
	{
		FVector Position;
		FQuat Rotation;
		bool bVisible = false;
		if (!FieldComponent->EvaluateRock(Index, Now, Position, Rotation, bVisible))
		{
			continue;
		}
		const float Fade = FadeInSeconds > 0.0f ? static_cast<float>((Now - Rocks[Index].BaseServerTime) / FadeInSeconds) : 1.0f;
		Put(RockRefs[Index], MakeInstanceTransform(Pose, DrawInverse, Position, Rotation, Rocks[Index].RadiusM, RockRefs[Index], Fade, bVisible));
	}

	const TArray<FAsteroidDecorRock>& Decor = FieldComponent->GetDecorRocks();
	const float DecorFade = FadeInSeconds > 0.0f ? static_cast<float>((Now - Net.WakeServerTime) / FadeInSeconds) : 1.0f;
	for (int32 Index = 0; Index < Decor.Num() && Index < DecorRefs.Num(); ++Index)
	{
		const FAsteroidDecorRock& Rock = Decor[Index];
		const FQuat Rotation = FQuat(Rock.SpinAxis, FMath::DegreesToRadians(Rock.SpinDegS * static_cast<float>(Now - Net.WakeServerTime))) * Rock.Rotation0;
		Put(DecorRefs[Index], MakeInstanceTransform(Pose, DrawInverse, Rock.P, Rotation, Rock.RadiusM, DecorRefs[Index], DecorFade, true));
	}

	for (int32 Slot = 0; Slot < Net.DebugRocks.Num() && Slot < DebugRefs.Num(); ++Slot)
	{
		FVector Position;
		FQuat Rotation;
		bool bVisible = false;
		if (!FieldComponent->EvaluateRock(UAsteroidFieldComponent::DebugRockIndexBase + Slot, Now, Position, Rotation, bVisible))
		{
			continue;
		}
		const FAsteroidRock& Rock = Net.DebugRocks[Slot];
		const float Fade = FadeInSeconds > 0.0f ? static_cast<float>((Now - Rock.BaseServerTime) / FadeInSeconds) : 1.0f;
		Put(DebugRefs[Slot], MakeInstanceTransform(Pose, DrawInverse, Position, Rotation, Rock.RadiusM, DebugRefs[Slot], Fade, bVisible));
	}

	// Pillbox P2: split fragments appear at their bust (no fade: they fly out of the parent)
	const TArray<FAsteroidRock>& Fragments = FieldComponent->GetFragmentRocks();
	const TArray<int32>& FragmentIds = FieldComponent->GetFragmentIndices();
	for (int32 Index = 0; Index < Fragments.Num() && Index < FragmentRefs.Num() && Index < FragmentIds.Num(); ++Index)
	{
		FVector Position;
		FQuat Rotation;
		bool bVisible = false;
		if (!FieldComponent->EvaluateRock(FragmentIds[Index], Now, Position, Rotation, bVisible))
		{
			continue;
		}
		Put(FragmentRefs[Index], MakeInstanceTransform(Pose, DrawInverse, Position, Rotation, Fragments[Index].RadiusM, FragmentRefs[Index], 1.0f,
			bVisible && Now >= Fragments[Index].BaseServerTime));
	}

	for (int32 Index = 0; Index < Isms.Num(); ++Index)
	{
		if (Isms[Index] && Scratch[Index].Num() > 0)
		{
			Isms[Index]->BatchUpdateInstancesTransforms(0, Scratch[Index], false, true, true);
		}
	}

	if (FieldComponent->IsDebugShow())
	{
		DrawDebug(Pose);
	}
}

void AAsteroidFieldActor::PlayShatter(const FVector& WorldLocation, float Scale, bool bBounce, const FVector& HitNormalWorld,
	const FVector& RockVelocityWorldCmS, int32 ChunksOverride) const
{
	UNiagaraSystem* System = TTMAsteroidActorLocal::ActorLoadIfPresent(ShatterSystem);
	if (!System)
	{
		return;	// not made yet: no chunks
	}
	// Same path as NS_HitBurst (ShipDamageZoneActor): auto-activate, auto-destroy, no pre-cull. A component spawned
	// inactive (or pre-culled) never ran and was never destroyed (F4 editor test). The user parameters are set right
	// after the spawn, before the system's first tick, so the spawn burst reads them.
	UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, WorldLocation,
		HitNormalWorld.IsNearlyZero() ? GetActorRotation() : HitNormalWorld.Rotation(), FVector(FMath::Clamp(Scale, 0.05f, 1.0f)),
		/*bAutoDestroy*/ true, /*bAutoActivate*/ true, ENCPoolMethod::None, /*bPreCullCheck*/ false);
	if (Effect)
	{
		Effect->SetVariableInt(FName(TEXT("User.Chunks")), ChunksOverride >= 0 ? ChunksOverride : (bBounce ? BounceChunks : ShatterChunks));
		Effect->SetVariableVec3(FName(TEXT("User.HitNormal")), HitNormalWorld.GetSafeNormal());
		Effect->SetVariableVec3(FName(TEXT("User.RockVelocity")), RockVelocityWorldCmS);
	}
}

void AAsteroidFieldActor::DrawDebug(const FAsteroidShipPose& Pose) const
{
#if ENABLE_DRAW_DEBUG
	using namespace TTMAsteroidActorLocal;

	const UAsteroidFieldComponent* FieldComponent = Field.Get();
	UWorld* World = GetWorld();
	if (!FieldComponent || !World)
	{
		return;
	}
	const FAsteroidFieldSpec& Spec = FieldComponent->GetSpec();
	const FTransform Pivot = GetActorTransform();

	const FQuat CapsuleRotation = FRotationMatrix::MakeFromZ(Pivot.GetUnitAxis(EAxis::X)).ToQuat();
	if (Spec.bCompoundHull)
	{
		// The compound hit shape (true size): it must sit on the hull mesh, or HullShape.HullFrameOriginM is wrong
		const FAsteroidHullShape& S = Spec.HullShape;
		const float Scale = NavToWorldScale;
		auto ToWorld = [&Pivot, &S, Scale](const FVector& Hf)
		{
			return Pivot.TransformPosition((Hf + S.HullFrameOriginM) * Scale);
		};
		const FVector AftCentre(S.FuselageAftXM, 0.0f, S.FuselageCentreZM);
		const FVector ForeCentre(S.FuselageForeXM, 0.0f, S.FuselageCentreZM);
		DrawDebugCylinder(World, ToWorld(AftCentre), ToWorld(ForeCentre), S.FuselageRadiusM * Scale, 24, FColor::Cyan, false, -1.0f, SDPG_Foreground, 2.0f);
		DrawDebugSphere(World, ToWorld(S.NoseMidM), S.NoseMidRadiusM * Scale, 16, FColor::Cyan, false, -1.0f, SDPG_Foreground, 1.0f);
		DrawDebugSphere(World, ToWorld(S.NoseTipM), S.NoseTipRadiusM * Scale, 8, FColor::Cyan, false, -1.0f, SDPG_Foreground, 1.0f);
		for (const float Angle : {0.0f, 90.0f, 180.0f, 270.0f})
		{
			const FVector Out(0.0f, FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle)));
			DrawDebugLine(World, ToWorld(ForeCentre + Out * S.FuselageRadiusM), ToWorld(S.NoseMidM + Out * S.NoseMidRadiusM), FColor::Cyan, false, -1.0f, SDPG_Foreground, 1.0f);
			DrawDebugLine(World, ToWorld(S.NoseMidM + Out * S.NoseMidRadiusM), ToWorld(S.NoseTipM + Out * S.NoseTipRadiusM), FColor::Cyan, false, -1.0f, SDPG_Foreground, 1.0f);
		}
		for (const float Side : {1.0f, -1.0f})
		{
			const FVector PodCentre(0.5f * (S.PodAftXM + S.PodForeXM), Side * S.PodYM, S.PodZM);
			DrawDebugCapsule(World, ToWorld(PodCentre), 0.5f * (S.PodForeXM - S.PodAftXM) * Scale, S.PodRadiusM * Scale, CapsuleRotation,
				FColor::Orange, false, -1.0f, SDPG_Foreground, 1.0f);
			const FVector Wing[4] = {
				FVector(S.WingRootAftXM, Side * S.WingRootYM, S.WingZM),
				FVector(S.WingRootForeXM, Side * S.WingRootYM, S.WingZM),
				FVector(S.WingTipForeXM, Side * S.WingTipYM, S.WingZM),
				FVector(S.WingRootAftXM, Side * S.WingTipYM, S.WingZM)
			};
			for (int32 Index = 0; Index < 4; ++Index)
			{
				DrawDebugLine(World, ToWorld(Wing[Index]), ToWorld(Wing[(Index + 1) % 4]), FColor::Orange, false, -1.0f, SDPG_Foreground, 2.0f);
			}
		}
	}
	else
	{
		// The hull capsule (true size)
		const FVector Centre = Pivot.TransformPosition(FVector(Spec.HullCentreOffsetM * NavToWorldScale, 0.0f, 0.0f));
		DrawDebugCapsule(World, Centre, Spec.HullLengthM * 0.5f * NavToWorldScale, Spec.HullRadiusM * NavToWorldScale, CapsuleRotation,
			FColor::Cyan, false, -1.0f, SDPG_Foreground, 2.0f);
	}

	// Rocks in range: drawn spot and size, and a line to the hull (red = on a collision course)
	TArray<FAsteroidRadarContact> Contacts;
	FieldComponent->GetRadarContacts(Contacts, ActorDebugRangeM, ActorDebugRangeM, ActorDebugRangeM);
	for (const FAsteroidRadarContact& Contact : Contacts)
	{
		FVector World0;
		float DrawScale = 1.0f;
		NavToWorld(Pose, Contact.NavPositionM, Contact.RadiusM, World0, DrawScale);
		const FColor Color = Contact.bThreat ? FColor::Red : (Contact.bJunk ? FColor::Yellow : FColor::Green);
		DrawDebugSphere(World, World0, Contact.RadiusM * NavToWorldScale * DrawScale, 10, Color, false, -1.0f, SDPG_Foreground, 1.0f);
		const FVector HullPoint = Pivot.TransformPosition(AsteroidField::QueryHull(Spec, Contact.ShipFrameM).SurfaceM * NavToWorldScale);
		DrawDebugLine(World, HullPoint, World0, Color, false, -1.0f, SDPG_Foreground, 1.0f);
		if (Contact.bThreat)
		{
			DrawDebugString(World, World0, FString::Printf(TEXT("%s %.1fs gap %.1fm"), AsteroidField::SizeName(Contact.Size),
				Contact.TimeToContactS >= 0.0f ? Contact.TimeToContactS : Contact.TimeToClosestS, Contact.ClosestGapM), nullptr, Color, 0.0f, true);
		}
	}
#endif
}
