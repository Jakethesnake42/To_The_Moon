// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/ShipDamageZoneActor.h"
#include "Damage/ShipDamageComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

AShipDamageZoneActor::AShipDamageZoneActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	HitBurstSystem = TSoftObjectPtr<UNiagaraSystem>(KitFxPath(TEXT("NS_HitBurst")));
}

FSoftObjectPath AShipDamageZoneActor::KitFxPath(const TCHAR* Name)
{
	return FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/FX/%s.%s"), Name, Name));
}

UNiagaraSystem* AShipDamageZoneActor::LoadSystemIfPresent(const TSoftObjectPtr<UNiagaraSystem>& System)
{
	if (System.IsNull())
	{
		return nullptr;
	}
	if (UNiagaraSystem* Loaded = System.Get())
	{
		return Loaded;
	}
	// Not built yet (editor-operator authors the systems): skip quietly, LoadSynchronous would warn every time
	const FString PackageName = System.ToSoftObjectPath().GetLongPackageName();
	if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
	{
		return nullptr;
	}
	return System.LoadSynchronous();
}

bool AShipDamageZoneActor::IsGameWorldActor() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld();
}

UStaticMeshComponent* AShipDamageZoneActor::MakeVisualPart(const TCHAR* Name, USceneComponent* Parent)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetGenerateOverlapEvents(false);
	return Part;
}

void AShipDamageZoneActor::ShowMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh, bool bShow)
{
	if (!Component)
	{
		return;
	}
	if (Mesh && Component->GetStaticMesh() != Mesh)
	{
		Component->SetStaticMesh(Mesh);
	}
	Component->SetVisibility(bShow && Mesh != nullptr);
}

void AShipDamageZoneActor::AttachToSocketOr(USceneComponent* Child, UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset)
{
	if (!Child || !Parent)
	{
		return;
	}
	if (Parent->DoesSocketExist(Socket))
	{
		Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, Socket);
		Child->SetRelativeTransform(Offset);
	}
	else
	{
		Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
		Child->SetRelativeTransform(Offset * Fallback);
	}
}

FTransform AShipDamageZoneActor::GetSocketOr(const UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback)
{
	if (!Parent)
	{
		return Fallback;
	}
	if (Parent->DoesSocketExist(Socket))
	{
		return Parent->GetSocketTransform(Socket, RTS_World);
	}
	return Fallback * Parent->GetComponentTransform();
}

UNiagaraComponent* AShipDamageZoneActor::SetEffect(TObjectPtr<UNiagaraComponent>& Slot, const TSoftObjectPtr<UNiagaraSystem>& System,
	UStaticMeshComponent* Parent, FName Socket, const FTransform& Fallback, const FTransform& Offset, bool bActive)
{
	if (!bActive)
	{
		if (Slot && Slot->IsActive())
		{
			// Let the live particles finish (smoke drifts off, the last sparks fall)
			Slot->Deactivate();
		}
		return Slot;
	}

	if (!IsGameWorldActor() || !Parent)
	{
		return Slot;
	}

	if (!Slot)
	{
		UNiagaraSystem* Loaded = LoadSystemIfPresent(System);
		if (!Loaded)
		{
			return nullptr;
		}
		const bool bHasSocket = Parent->DoesSocketExist(Socket);
		const FTransform Relative = bHasSocket ? Offset : Offset * Fallback;
		Slot = UNiagaraFunctionLibrary::SpawnSystemAttached(Loaded, Parent, bHasSocket ? Socket : NAME_None,
			Relative.GetLocation(), Relative.Rotator(), Relative.GetScale3D(), EAttachLocation::KeepRelativeOffset,
			/*bAutoDestroy*/ false, ENCPoolMethod::None, /*bAutoActivate*/ true, /*bPreCullCheck*/ false);
		return Slot;
	}

	if (!Slot->IsActive())
	{
		Slot->Activate(true);
	}
	return Slot;
}

void AShipDamageZoneActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadArt();
	// The editor shows the intact zone while placing
	ApplyZoneVisual(FShipZoneNetState(), true);
}

void AShipDamageZoneActor::BeginPlay()
{
	Super::BeginPlay();
	// Meshes may have been imported after the actor was placed
	LoadArt();
	bApplied = false;
	bSeenHitSerial = false;
}

void AShipDamageZoneActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const FShipZoneNetState State = Damage ? Damage->GetZoneState(Zone) : FShipZoneNetState();
	if (!bApplied || State != Applied)
	{
		ApplyZoneVisual(State, !bApplied);
		Applied = State;
		bApplied = true;
	}

	// A hit: the burst on every machine. Seeded with the first value seen, so a late joiner or a reset plays nothing.
	if (Damage)
	{
		if (!bSeenHitSerial)
		{
			bSeenHitSerial = true;
			SeenHitSerial = State.HitSerial;
		}
		else if (State.HitSerial != SeenHitSerial)
		{
			SeenHitSerial = State.HitSerial;
			if (UNiagaraSystem* Burst = LoadSystemIfPresent(HitBurstSystem))
			{
				const FTransform At = GetHitBurstWorldTransform();
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Burst, At.GetLocation(), At.Rotator(), FVector::OneVector, true, true, ENCPoolMethod::None, false);
			}
		}
	}

	AnimateVisual(DeltaSeconds);
}

FTransform AShipDamageZoneActor::GetHoleWorldTransform() const
{
	return GetActorTransform();
}

AShipDamageZoneActor* AShipDamageZoneActor::FindZoneActor(const UObject* WorldContextObject, EShipDamageZone InZone)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AShipDamageZoneActor> It(World); It; ++It)
	{
		if (It->Zone == InZone)
		{
			return *It;
		}
	}
	return nullptr;
}

void AShipDamageZoneActor::SnapToMount()
{
	if (!MountActor || MountSocket.IsNone())
	{
		return;
	}
	TInlineComponentArray<UStaticMeshComponent*> Meshes(MountActor);
	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh && Mesh->DoesSocketExist(MountSocket))
		{
			const FTransform Target = Mesh->GetSocketTransform(MountSocket, RTS_World);
#if WITH_EDITOR
			Modify();
#endif
			SetActorLocationAndRotation(Target.GetLocation(), Target.GetRotation());
			return;
		}
	}
	UE_LOG(LogShipDamage, Warning, TEXT("[Damage] %s: %s has no socket %s to snap to."), *GetName(), *GetNameSafe(MountActor), *MountSocket.ToString());
}
