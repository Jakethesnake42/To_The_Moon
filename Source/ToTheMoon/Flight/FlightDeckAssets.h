// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  Flight deck art (Docs/Art/FlightDeck_Brief.md) is loaded through soft defaults that tolerate missing assets: the
 *  meshes are built by pipeline-artist and imported by editor-operator after the code lands, so a class default may name
 *  a mesh that does not exist yet. Pattern set here (F1): a TSoftObjectPtr<UStaticMesh> property with a kit path default,
 *  applied in OnConstruction (so the editor shows it while placing) and again in BeginPlay. A missing package is skipped
 *  quietly (no load warning, the component keeps whatever it has). /Game/Art/FirstPlayable/Meshes is always cooked.
 */
namespace TTMFlightDeckAssets
{
	/** "/Game/Art/FirstPlayable/Meshes/<MeshName>.<MeshName>". */
	TOTHEMOON_API FSoftObjectPath KitMeshPath(const TCHAR* MeshName);

	/** Any side: the mesh if its package exists (loads it synchronously), else null without a warning. */
	TOTHEMOON_API UStaticMesh* LoadMeshIfPresent(const TSoftObjectPtr<UStaticMesh>& Mesh);

	/** Any side: puts Mesh on Component if it loads. A null or missing Mesh leaves the component as it is. Returns the
	 *  component's mesh afterwards. */
	TOTHEMOON_API UStaticMesh* ApplyMesh(UStaticMeshComponent* Component, const TSoftObjectPtr<UStaticMesh>& Mesh);
}
