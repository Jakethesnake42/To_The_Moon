// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/FlightDeckAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"

FSoftObjectPath TTMFlightDeckAssets::KitMeshPath(const TCHAR* MeshName)
{
	return FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/Meshes/%s.%s"), MeshName, MeshName));
}

UStaticMesh* TTMFlightDeckAssets::LoadMeshIfPresent(const TSoftObjectPtr<UStaticMesh>& Mesh)
{
	if (Mesh.IsNull())
	{
		return nullptr;
	}
	if (UStaticMesh* Loaded = Mesh.Get())
	{
		return Loaded;
	}

	// Not imported yet: skip it quietly (LoadSynchronous would log a warning every time the actor is built)
	const FString PackageName = Mesh.ToSoftObjectPath().GetLongPackageName();
	if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
	{
		return nullptr;
	}
	return Mesh.LoadSynchronous();
}

UStaticMesh* TTMFlightDeckAssets::ApplyMesh(UStaticMeshComponent* Component, const TSoftObjectPtr<UStaticMesh>& Mesh)
{
	if (!Component)
	{
		return nullptr;
	}
	UStaticMesh* Loaded = LoadMeshIfPresent(Mesh);
	if (Loaded && Component->GetStaticMesh() != Loaded)
	{
		Component->SetStaticMesh(Loaded);
	}
	return Component->GetStaticMesh();
}
