// Copyright Epic Games, Inc. All Rights Reserved.

// Earth launch E5: the sky transition and the Origin Earth (Docs/EarthLaunch_Plan.md, "The transition" and E5;
// Art/FirstPlayable/README.md "Earth launch E5"; EarthSky_Keys.csv). AShipExteriorRoot's sky half, on every machine, from
// the replicated state only (the nav's altitude, mode and AscentStartServerTime; the launch sequence's exterior). No RPCs.
//
//  - The white-out: MI_PP_WhiteOut's WhiteAlpha (it whitens only where the punch shell shows: the windows, never the cabin).
//    0 at the Punch altitude, WhitePeakAlpha at the top of the climb, held there in Ascent until this machine's exterior
//    turns Space (the swap: the field hides, the stars show), then eased out over WhiteFadeOutSeconds. The swap is always
//    under the peak: the frame this machine sees it, the white is set to the peak (a skip off the runway flashes white).
//  - The sky keys: the field dome's MID by altitude (Ground, Climb, Swap), the starfield's MID (from the swap) by the time
//    since Ascent (Swap, Booster, Dusk, StarsOn, Space, Cruise). See SkyFieldSecondsForAltitude for the mapping.
//  - The Origin Earth (tag ShipExterior_Origin): shown in space until the docking, below the ship at the swap, shrinking
//    and swinging aft with the route distance, always inside the starfield sphere.

#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Components/PrimitiveComponent.h"
#include "HAL/IConsoleManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace TTMShipExteriorSkyLocal
{
	/** One column of EarthSky_Keys.csv (linear colours; seconds from rotate on the art's AUTO timeline). */
	struct FSkyKeyRow
	{
		const TCHAR* Name;
		float Seconds;
		FLinearColor Zenith;
		FLinearColor Band;
		FLinearColor Horizon;
		float BandHeight;
		float ZenithHeight;
		float StarAlpha;
	};

	/** Art/FirstPlayable/EarthSky_Keys.csv (art Reviews 3 and 4), baked so the cook needs no data file. Keys 0-2 drive the
	 *  field dome, keys 2-7 the starfield from the swap. Change both together. */
	const FSkyKeyRow SkyKeyRows[] = {
		{ TEXT("Ground"),  0.0f,  FLinearColor(0.2705f, 0.5906f, 0.7913f), FLinearColor(0.4342f, 0.6867f, 0.8228f), FLinearColor(0.5520f, 0.7682f, 0.8632f), 0.30f, 1.00f, 0.0f },
		{ TEXT("Climb"),   10.0f, FLinearColor(0.1590f, 0.4287f, 0.6724f), FLinearColor(0.3712f, 0.6445f, 0.8070f), FLinearColor(0.5520f, 0.7682f, 0.8632f), 0.25f, 0.90f, 0.0f },
		{ TEXT("Swap"),    12.75f, FLinearColor(0.2705f, 0.5906f, 0.7913f), FLinearColor(0.4342f, 0.6867f, 0.8228f), FLinearColor(0.5520f, 0.7682f, 0.8632f), 0.25f, 0.90f, 0.0f },
		{ TEXT("Booster"), 14.0f, FLinearColor(0.2705f, 0.5906f, 0.7913f), FLinearColor(0.4342f, 0.6867f, 0.8228f), FLinearColor(1.0000f, 0.4564f, 0.3613f), 0.18f, 0.80f, 0.0f },
		{ TEXT("Dusk"),    19.0f, FLinearColor(0.0273f, 0.0423f, 0.1683f), FLinearColor(0.2705f, 0.1590f, 0.4342f), FLinearColor(1.0000f, 0.4564f, 0.3613f), 0.14f, 0.60f, 0.0f },
		{ TEXT("StarsOn"), 20.0f, FLinearColor(0.0203f, 0.0296f, 0.1441f), FLinearColor(0.2307f, 0.1356f, 0.4125f), FLinearColor(1.0000f, 0.4564f, 0.3613f), 0.13f, 0.50f, 0.0f },
		{ TEXT("Space"),   24.0f, FLinearColor(0.0070f, 0.0086f, 0.0273f), FLinearColor(0.1441f, 0.1022f, 0.3325f), FLinearColor(1.0000f, 0.4564f, 0.3613f), 0.05f, 0.42f, 1.0f },
		{ TEXT("Cruise"),  34.0f, FLinearColor(0.0070f, 0.0086f, 0.0273f), FLinearColor(0.0070f, 0.0086f, 0.0273f), FLinearColor(0.0070f, 0.0086f, 0.0273f), 0.08f, 0.42f, 1.0f },
	};
	constexpr int32 SkyKeyCount = UE_ARRAY_COUNT(SkyKeyRows);
	constexpr int32 SkyFieldLastKey = 2;
	constexpr int32 SkySpaceFirstKey = 2;
	constexpr float SkyArtPunchSeconds = 12.0f;		// the art's white-out start (R+12)
	constexpr float SkyArtSwapSeconds = 12.75f;		// the art's peak white and the swap
	constexpr float SkyArtCruiseSeconds = 34.0f;

	/** AUTO's climb (E4 tuning: 35 m/s^2 from 92 m/s, the nose to 25 deg; measured Punch 10.7 s after lift-off): the
	 *  altitude (m) every 0.5 s after lift-off, for a 1,200 m Punch. */
	const float SkyAutoClimbAltM[] = { 0.0f, 7.0f, 18.0f, 34.0f, 55.0f, 81.0f, 115.0f, 155.0f, 202.0f, 253.0f, 308.0f, 366.0f, 428.0f, 494.0f,
		563.0f, 636.0f, 713.0f, 793.0f, 877.0f, 965.0f, 1057.0f, 1151.0f };
	constexpr float SkyAutoClimbStepSeconds = 0.5f;
	constexpr float SkyAutoPunchSeconds = 10.76f;
	constexpr float SkyAutoPunchRefM = 1200.0f;

	/** The sky material's parameters (M_SkyGradient, MI_PP_WhiteOut). */
	const FName SkyParamZenith(TEXT("ZenithColour"));
	const FName SkyParamBand(TEXT("BandColour"));
	const FName SkyParamHorizon(TEXT("HorizonColour"));
	const FName SkyParamBandHeight(TEXT("BandHeight"));
	const FName SkyParamZenithHeight(TEXT("ZenithHeight"));
	const FName SkyParamStarAlpha(TEXT("StarAlpha"));
	const FName SkyParamStarStrength(TEXT("StarStrength"));
	const FName SkyParamSkyStrength(TEXT("SkyStrength"));
	const FName SkyParamWhiteAlpha(TEXT("WhiteAlpha"));

	/** Explicit tags (else found by material and mesh name). */
	const FName SkyStarfieldTag(TEXT("ShipSky_Starfield"));
	const FName SkyPunchShellTag(TEXT("ShipSky_PunchShell"));
	const TCHAR* const SkyGradientMaterialName = TEXT("M_SkyGradient");
	const TCHAR* const SkyStarfieldMaterialName = TEXT("M_Starfield");
	const TCHAR* const SkyWhiteOutMaterialName = TEXT("M_PP_WhiteOut");
	const TCHAR* const SkyPunchShellMeshName = TEXT("SM_Cloud_PunchShell");

	bool SkyIsBasedOn(UMaterialInterface* Material, const TCHAR* BaseName)
	{
		const UMaterial* Base = Material ? Material->GetBaseMaterial() : nullptr;
		return Base && Base->GetName() == BaseName;
	}

	/** The Space key's row (its band colour has a live override outside Shipping). */
	constexpr int32 SkySpaceKey = 6;

#if !UE_BUILD_SHIPPING
	/** Live tuning of the Space key's band colour: "R G B" in linear (e.g. "0.1441 0.1022 0.3325"); empty = the baked row. */
	FString SkySpaceBandOverride;
	FAutoConsoleVariableRef CVarSkySpaceBand(TEXT("ttm.Sky.SpaceBand"), SkySpaceBandOverride,
		TEXT("The space sky's Space key band colour, \"R G B\" linear (empty = the baked EarthSky_Keys value). Applies at once."));
#endif

	/** A key row, with the Space band override applied. */
	FSkyKeyRow SkyKeyAt(int32 Index)
	{
		FSkyKeyRow Row = SkyKeyRows[Index];
#if !UE_BUILD_SHIPPING
		if (Index == SkySpaceKey && !SkySpaceBandOverride.IsEmpty())
		{
			TArray<FString> Parts;
			SkySpaceBandOverride.ParseIntoArrayWS(Parts);
			if (Parts.Num() >= 3)
			{
				Row.Band = FLinearColor(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
			}
		}
#endif
		return Row;
	}

	/** The keys First..Last blended at Seconds (colours in linear, as the art asks). */
	FSkyKeyRow SkyBlendKeys(float Seconds, int32 First, int32 Last)
	{
		if (Seconds <= SkyKeyRows[First].Seconds)
		{
			return SkyKeyAt(First);
		}
		for (int32 Index = First; Index < Last; ++Index)
		{
			const FSkyKeyRow A = SkyKeyAt(Index);
			const FSkyKeyRow B = SkyKeyAt(Index + 1);
			if (Seconds <= B.Seconds)
			{
				const float Alpha = FMath::Clamp((Seconds - A.Seconds) / FMath::Max(B.Seconds - A.Seconds, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
				FSkyKeyRow Out = A;
				Out.Zenith = FMath::Lerp(A.Zenith, B.Zenith, Alpha);
				Out.Band = FMath::Lerp(A.Band, B.Band, Alpha);
				Out.Horizon = FMath::Lerp(A.Horizon, B.Horizon, Alpha);
				Out.BandHeight = FMath::Lerp(A.BandHeight, B.BandHeight, Alpha);
				Out.ZenithHeight = FMath::Lerp(A.ZenithHeight, B.ZenithHeight, Alpha);
				Out.StarAlpha = FMath::Lerp(A.StarAlpha, B.StarAlpha, Alpha);
				Out.Seconds = Seconds;
				return Out;
			}
		}
		return SkyKeyAt(Last);
	}

	/**
	 *  The field sky by altitude, not by a clock, so a slow climb by hand still peaks at the swap. The art's seconds from
	 *  rotate map onto AUTO's measured climb (Docs/EarthLaunch_Plan.md, E5): its lift-off (0 m) is the art's 0 s (Ground),
	 *  its Punch (1,200 m) the art's 12 s (the white-out starts), its top (1,500 m, Ascent) the art's 12.75 s (the swap);
	 *  below the Punch the art's seconds follow AUTO's time since lift-off (x 12 / 10.76), so the Climb key (10 s) lands at
	 *  about 870 m, where AUTO is 8.9 s after lift-off. The taxi and the roll stay on the Ground key.
	 */
	float SkyFieldSecondsForAltitude(float AltitudeM, float PunchM, float TopM)
	{
		if (AltitudeM <= 0.0f)
		{
			return 0.0f;
		}
		if (AltitudeM >= PunchM)
		{
			return SkyArtPunchSeconds + (SkyArtSwapSeconds - SkyArtPunchSeconds) * FMath::Clamp((AltitudeM - PunchM) / FMath::Max(TopM - PunchM, 1.0f), 0.0f, 1.0f);
		}
		const float RefM = AltitudeM * SkyAutoPunchRefM / FMath::Max(PunchM, 1.0f);
		constexpr int32 Count = UE_ARRAY_COUNT(SkyAutoClimbAltM);
		float SinceLiftOff = SkyAutoPunchSeconds;
		if (RefM >= SkyAutoClimbAltM[Count - 1])
		{
			const float LastS = (Count - 1) * SkyAutoClimbStepSeconds;
			SinceLiftOff = LastS + (SkyAutoPunchSeconds - LastS) * FMath::Clamp((RefM - SkyAutoClimbAltM[Count - 1]) / (SkyAutoPunchRefM - SkyAutoClimbAltM[Count - 1]), 0.0f, 1.0f);
		}
		else
		{
			for (int32 Index = 0; Index < Count - 1; ++Index)
			{
				if (RefM <= SkyAutoClimbAltM[Index + 1])
				{
					const float Alpha = (RefM - SkyAutoClimbAltM[Index]) / FMath::Max(SkyAutoClimbAltM[Index + 1] - SkyAutoClimbAltM[Index], 0.1f);
					SinceLiftOff = (Index + Alpha) * SkyAutoClimbStepSeconds;
					break;
				}
			}
		}
		return SkyArtPunchSeconds * SinceLiftOff / SkyAutoPunchSeconds;
	}

	void SkyApplyKey(UMaterialInstanceDynamic* MID, const FSkyKeyRow& Key, const FShipSkyTuning& Tuning)
	{
		if (!MID)
		{
			return;
		}
		MID->SetVectorParameterValue(SkyParamZenith, Key.Zenith);
		MID->SetVectorParameterValue(SkyParamBand, Key.Band);
		MID->SetVectorParameterValue(SkyParamHorizon, Key.Horizon);
		MID->SetScalarParameterValue(SkyParamBandHeight, Key.BandHeight);
		MID->SetScalarParameterValue(SkyParamZenithHeight, Key.ZenithHeight);
		MID->SetScalarParameterValue(SkyParamStarAlpha, Key.StarAlpha);
		MID->SetScalarParameterValue(SkyParamStarStrength, Tuning.StarStrength);
		MID->SetScalarParameterValue(SkyParamSkyStrength, Tuning.SkyStrength);
	}

	/** Fog, the sun, the sky light, the sky atmosphere, volumetric clouds: what lights or tints the whole view. */
	bool SkyHasFogOrLight(const AActor* Actor)
	{
		return Actor && (Actor->FindComponentByClass<UExponentialHeightFogComponent>() || Actor->FindComponentByClass<UDirectionalLightComponent>()
			|| Actor->FindComponentByClass<USkyLightComponent>() || Actor->FindComponentByClass<USkyAtmosphereComponent>()
			|| Actor->FindComponentByClass<UVolumetricCloudComponent>());
	}

	/** The smallest half-extent of a component's bounds (a sphere's radius, however it is turned). */
	float SkyBoundsRadius(const UPrimitiveComponent* Component)
	{
		if (!Component)
		{
			return 0.0f;
		}
		const FVector Extent = Component->Bounds.BoxExtent;
		return static_cast<float>(FMath::Min3(Extent.X, Extent.Y, Extent.Z));
	}
}

const FName AShipExteriorRoot::OriginTag(TEXT("ShipExterior_Origin"));

void AShipExteriorRoot::GatherSky()
{
	using namespace TTMShipExteriorSkyLocal;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The field dome: a ground layer mesh in M_SkyGradient (MI_Sky_Field)
	UMaterialInterface* FieldSkySource = nullptr;
	for (const FExteriorLayerActor& Entry : GroundLayer)
	{
		AActor* Actor = Entry.Actor.Get();
		if (!Actor || FieldSkyMID)
		{
			continue;
		}
		TArray<UPrimitiveComponent*> Primitives;
		Actor->GetComponents(Primitives);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			for (int32 Slot = 0; Slot < Primitive->GetNumMaterials() && !FieldSkyMID; ++Slot)
			{
				UMaterialInterface* Material = Primitive->GetMaterial(Slot);
				if (SkyIsBasedOn(Material, SkyGradientMaterialName))
				{
					FieldSkySource = Material;
					FieldSkyMID = Primitive->CreateAndSetMaterialInstanceDynamic(Slot);
					UE_LOG(LogShipNav, Log, TEXT("[Sky] Field sky: %s slot %d (%s)."), *Actor->GetName(), Slot, *GetNameSafe(Material));
				}
			}
		}
	}

	// The starfield: tagged ShipSky_Starfield, else the mesh in M_Starfield. It wears the space sky from here on: it is
	// hidden on the ground anyway, so the sky is in place before the swap shows it
	UMaterialInterface* SpaceSource = Sky.SpaceSkyMaterial ? Sky.SpaceSkyMaterial.Get() : FieldSkySource;
	for (int32 Pass = 0; Pass < 2 && !StarfieldComponent.IsValid(); ++Pass)
	{
		for (TActorIterator<AActor> It(World); It && !StarfieldComponent.IsValid(); ++It)
		{
			AActor* Actor = *It;
			if (Actor->ActorHasTag(GroundTag) || (Pass == 0 && !Actor->ActorHasTag(SkyStarfieldTag)))
			{
				continue;
			}
			TArray<UPrimitiveComponent*> Primitives;
			Actor->GetComponents(Primitives);
			for (UPrimitiveComponent* Primitive : Primitives)
			{
				bool bStarfield = Pass == 0;
				for (int32 Slot = 0; Slot < Primitive->GetNumMaterials() && !bStarfield; ++Slot)
				{
					bStarfield = SkyIsBasedOn(Primitive->GetMaterial(Slot), SkyStarfieldMaterialName);
				}
				if (!bStarfield)
				{
					continue;
				}
				StarfieldComponent = Primitive;
				SkyStats.StarfieldRadiusCm = SkyBoundsRadius(Primitive);
				if (SpaceSource)
				{
					SpaceSkyMID = UMaterialInstanceDynamic::Create(SpaceSource, this);
					for (int32 Slot = 0; Slot < Primitive->GetNumMaterials(); ++Slot)
					{
						Primitive->SetMaterial(Slot, SpaceSkyMID);
					}
				}
				UE_LOG(LogShipNav, Log, TEXT("[Sky] Starfield: %s (radius %.0f cm)%s."), *Actor->GetName(), SkyStats.StarfieldRadiusCm,
					SpaceSkyMID ? *FString::Printf(TEXT(", wears the space sky (%s)"), *GetNameSafe(SpaceSource)) : TEXT(", keeps its own material (no sky material)"));
				break;
			}
		}
	}

	// The white-out: a post-process volume with M_PP_WhiteOut in its blendables (MI_PP_WhiteOut); swapped for a MID
	for (TActorIterator<APostProcessVolume> It(World); It && !WhiteOutMID; ++It)
	{
		for (FWeightedBlendable& Blendable : It->Settings.WeightedBlendables.Array)
		{
			UMaterialInterface* Material = Cast<UMaterialInterface>(Blendable.Object);
			if (!SkyIsBasedOn(Material, SkyWhiteOutMaterialName))
			{
				continue;
			}
			WhiteOutMID = Cast<UMaterialInstanceDynamic>(Material);
			if (!WhiteOutMID)
			{
				WhiteOutMID = UMaterialInstanceDynamic::Create(Material, this);
				Blendable.Object = WhiteOutMID;
			}
			WhiteOutMID->SetScalarParameterValue(SkyParamWhiteAlpha, 0.0f);
			UE_LOG(LogShipNav, Log, TEXT("[Sky] White-out: %s (%s, weight %.2f, unbound %s)."), *It->GetName(), *GetNameSafe(Material), Blendable.Weight,
				It->bUnbound ? TEXT("yes") : TEXT("NO"));
			break;
		}
	}

	// The punch shell: tagged ShipSky_PunchShell, else showing SM_Cloud_PunchShell. Hidden until the Punch
	for (TActorIterator<AActor> It(World); It && !PunchShellActor.IsValid(); ++It)
	{
		AActor* Actor = *It;
		bool bShell = Actor->ActorHasTag(SkyPunchShellTag);
		if (!bShell)
		{
			TArray<UStaticMeshComponent*> Meshes;
			Actor->GetComponents(Meshes);
			for (const UStaticMeshComponent* Mesh : Meshes)
			{
				bShell |= Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == SkyPunchShellMeshName;
			}
		}
		if (bShell)
		{
			PunchShellActor = Actor;
			Actor->SetActorHiddenInGame(true);
			bShellShown = false;
			UE_LOG(LogShipNav, Log, TEXT("[Sky] Punch shell: %s."), *Actor->GetName());
		}
	}

	// Fog and lights: the field's go with the ground layer (the launch sequence hides the whole actor: no fog or light is
	// added to the scene for a hidden actor); the rest stay on in space (art Review 4 M1: a warm fog lifts space to tan)
	TArray<FString> Untagged;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!SkyHasFogOrLight(Actor))
		{
			continue;
		}
		if (Actor->ActorHasTag(GroundTag))
		{
			FieldFogAndLightActors.Add(Actor);
		}
		else
		{
			Untagged.Add(Actor->GetName());
		}
	}
	SkyStats.FieldFogAndLights = FieldFogAndLightActors.Num();
	SkyStats.UntaggedFogAndLights = Untagged.Num();

	SkyStats.bFieldSky = FieldSkyMID != nullptr;
	SkyStats.bStarfield = StarfieldComponent.IsValid();
	SkyStats.bWhiteOutVolume = WhiteOutMID != nullptr;
	SkyStats.bPunchShell = PunchShellActor.IsValid();
	SkyStats.OriginActors = OriginLayer.Num();
	for (const FExteriorLayerActor& Entry : OriginLayer)
	{
		if (AActor* Actor = Entry.Actor.Get())
		{
			Actor->SetActorHiddenInGame(true);
		}
	}
	bOriginShown = false;

	if (FieldSkyMID)
	{
		SkyApplyKey(FieldSkyMID, SkyKeyRows[0], Sky);
	}
	if (SpaceSkyMID)
	{
		SkyApplyKey(SpaceSkyMID, SkyKeyRows[SkySpaceFirstKey], Sky);
	}

	UE_LOG(LogShipNav, Log, TEXT("[Sky] E5 pieces: field sky %s, starfield %s, white-out %s, punch shell %s, Origin %d actor(s); field fog and lights %d, other fog and lights %d%s%s."),
		SkyStats.bFieldSky ? TEXT("yes") : TEXT("no"), SkyStats.bStarfield ? TEXT("yes") : TEXT("no"), SkyStats.bWhiteOutVolume ? TEXT("yes") : TEXT("no"),
		SkyStats.bPunchShell ? TEXT("yes") : TEXT("no"), SkyStats.OriginActors, SkyStats.FieldFogAndLights, SkyStats.UntaggedFogAndLights,
		Untagged.Num() > 0 ? TEXT(" (they stay on in space: ") : TEXT(""), Untagged.Num() > 0 ? *(FString::Join(Untagged, TEXT(", ")) + TEXT(")")) : TEXT(""));
}

bool AShipExteriorRoot::GetFieldExposureOverride(float& OutWeight) const
{
	const UWorld* World = GetWorld();
	if (!bSkyFading || SkySwapAt < 0.0 || !World)
	{
		return false;
	}
	const float Progress = static_cast<float>((World->GetTimeSeconds() - SkySwapAt) / FMath::Max(Sky.WhiteFadeOutSeconds, 0.2f));
	OutWeight = 1.0f - FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(Progress, 0.0f, 1.0f));
	return true;
}

void AShipExteriorRoot::TickSky(const UShipNavComponent& Nav, const FQuat& InverseAttitude)
{
	using namespace TTMShipExteriorSkyLocal;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!bSkyGathered)
	{
		bSkyGathered = true;
		GatherSky();
	}

	const FShipNavNetState& State = Nav.GetRenderState();
	const FShipTakeoffTuning& K = Nav.GetTakeoffTuning();
	const FShipNavLegInfo& Leg = Nav.GetLegInfo();
	const ULaunchSequenceComponent* Sequence = ULaunchSequenceComponent::Get(this);
	const EShipExterior Exterior = Sequence ? Sequence->GetExterior() : EShipExterior::HomeDock;
	const bool bSpace = Exterior == EShipExterior::Space;
	const double Now = World->GetTimeSeconds();
	const AGameStateBase* GameState = World->GetGameState();
	const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : Now;
	const double SinceAscent = Leg.AscentStartServerTime > 0.0 ? FMath::Max(ServerNow - Leg.AscentStartServerTime, 0.0) : -1.0;
	const float Peak = FMath::Clamp(Sky.WhitePeakAlpha, 0.0f, 0.95f);
	const float FadeSeconds = FMath::Max(Sky.WhiteFadeOutSeconds, 0.2f);

	// The swap, as this machine sees it (the launch sequence switched the exterior this frame or just before)
	bool bSwapNow = false;
	if (bSpace && SkySwapAt < 0.0)
	{
		const bool bFromField = SkyLastExterior == static_cast<uint8>(EShipExterior::Ground) || SkyLastExterior == static_cast<uint8>(EShipExterior::HomeDock);
		if (bFromField && GroundLayer.Num() > 0)
		{
			SkySwapAt = Now;
			bSwapNow = true;
		}
		else
		{
			// A late joiner (or a level without a field): pick up the fade where the server's clock has it, if at all
			SkySwapAt = SinceAscent >= 0.0 ? Now - SinceAscent : Now - 1000.0;
		}
	}
	else if (!bSpace)
	{
		SkySwapAt = -1.0;
	}
	SkyLastExterior = static_cast<uint8>(Exterior);

	// The white-out: up with the altitude from the Punch, held in Ascent, eased out after the swap
	const float PreviousWhite = SkyWhiteAlpha;
	float White = 0.0f;
	bool bFading = false;
	bool bRamping = false;
	if (bSwapNow)
	{
		White = Peak;
	}
	else if (bSpace)
	{
		const float Progress = static_cast<float>((Now - SkySwapAt) / FadeSeconds);
		if (Progress < 1.0f)
		{
			White = Peak * (1.0f - FMath::SmoothStep(0.0f, 1.0f, FMath::Max(Progress, 0.0f)));
			bFading = true;
		}
		SkyClimbWhite = 0.0f;
	}
	else if (State.Mode == EShipNavMode::Climb)
	{
		const float Ramp = Peak * FMath::Clamp((State.AltitudeM - K.ClimbPunchAltitudeM) / FMath::Max(K.ClimbTopAltitudeM - K.ClimbPunchAltitudeM, 1.0f), 0.0f, 1.0f);
		SkyClimbWhite = FMath::Max(SkyClimbWhite, Ramp);	// never back down in the climb (a smoothing wobble)
		White = SkyClimbWhite;
		bRamping = true;
	}
	else if (State.Mode == EShipNavMode::Ascent && (State.AltitudeM > 0.0f || Leg.bAscentFromClimb))
	{
		White = Peak;	// at the top, waiting for this machine's swap
		bRamping = true;
	}
	else
	{
		SkyClimbWhite = 0.0f;
	}

	if (bRamping)
	{
		++SkyStats.ClimbSamples;
		SkyStats.MaxClimbDrop = FMath::Max(SkyStats.MaxClimbDrop, PreviousWhite - White);
	}
	if (bSwapNow)
	{
		++SkyStats.Swaps;
		SkyStats.SwapMinAlpha = FMath::Min(SkyStats.SwapMinAlpha, White);
		UE_LOG(LogShipNav, Log, TEXT("[Sky] The swap under the white-out (%.2f; it was %.2f): %s, %.1f s after Ascent; fading out over %.2f s."),
			White, PreviousWhite, HasAuthority() ? TEXT("server") : TEXT("client"), SinceAscent, FadeSeconds);
	}
	SkyStats.PeakAlpha = FMath::Max(SkyStats.PeakAlpha, White);
	SkyWhiteAlpha = White;
	bSkyFading = bFading;

	if (WhiteOutMID && !FMath::IsNearlyEqual(White, SkyAppliedWhite, 1.e-4f))
	{
		WhiteOutMID->SetScalarParameterValue(SkyParamWhiteAlpha, White);
		SkyAppliedWhite = White;
	}
	const bool bShowShell = White > 0.001f;
	if (AActor* Shell = PunchShellActor.Get())
	{
		if (bShowShell != bShellShown)
		{
			Shell->SetActorHiddenInGame(!bShowShell);
			bShellShown = bShowShell;
		}
	}

	// The sky keys: the field dome by altitude, the starfield by the time since Ascent (the Swap key until then)
	const bool bClimbing = State.Mode == EShipNavMode::Climb || (State.Mode == EShipNavMode::Ascent && State.AltitudeM > 0.0f);
	const float FieldSeconds = bClimbing ? SkyFieldSecondsForAltitude(State.AltitudeM, K.ClimbPunchAltitudeM, K.ClimbTopAltitudeM) : 0.0f;
	if (FieldSkyMID && FMath::Abs(FieldSeconds - SkyFieldSeconds) > 0.005f)
	{
		SkyApplyKey(FieldSkyMID, SkyBlendKeys(FieldSeconds, 0, SkyFieldLastKey), Sky);
		SkyFieldSeconds = FieldSeconds;
	}
	// No Ascent time yet: on a client the exterior can arrive before the leg info; in Ascent (or still climbing here) hold
	// the Swap key, else (a debug jump past Ascent) the Cruise key
	const bool bAscentPending = SinceAscent < 0.0 && (State.Mode == EShipNavMode::Ascent || State.IsGroundLaunchMode());
	const float SpaceSeconds = !bSpace || bAscentPending ? SkyArtSwapSeconds
		: (SinceAscent >= 0.0 ? FMath::Min(SkyArtSwapSeconds + static_cast<float>(SinceAscent), SkyArtCruiseSeconds) : SkyArtCruiseSeconds);
#if !UE_BUILD_SHIPPING
	// ttm.Sky.SpaceBand changed: apply it now, wherever the timeline is
	static FString SkyLastBandOverride;
	if (SkyLastBandOverride != SkySpaceBandOverride)
	{
		SkyLastBandOverride = SkySpaceBandOverride;
		SkySpaceSeconds = -1.0f;
	}
#endif
	if (SpaceSkyMID && FMath::Abs(SpaceSeconds - SkySpaceSeconds) > 0.005f)
	{
		SkyApplyKey(SpaceSkyMID, SkyBlendKeys(SpaceSeconds, SkySpaceFirstKey, SkyKeyCount - 1), Sky);
		SkySpaceSeconds = SpaceSeconds;
	}

	// The Origin Earth: in space until the docking
	const bool bShowOrigin = bSpace && State.Mode != EShipNavMode::Docking && State.Mode != EShipNavMode::Docked;
	ApplyOrigin(State, InverseAttitude, bShowOrigin);

	// The field's fog and lights must be gone in space (the test counts the frames one is not)
	if (bSpace)
	{
		for (const TWeakObjectPtr<AActor>& Weak : FieldFogAndLightActors)
		{
			const AActor* Actor = Weak.Get();
			if (Actor && !Actor->IsHidden())
			{
				++SkyStats.FieldFogAndLightsShownInSpace;
				break;
			}
		}
	}
}

void AShipExteriorRoot::ApplyOrigin(const FShipNavNetState& State, const FQuat& InverseAttitude, bool bShow)
{
	using namespace TTMShipExteriorSkyLocal;
	if (OriginLayer.Num() == 0)
	{
		return;
	}
	if (!bShow)
	{
		if (bOriginShown)
		{
			for (const FExteriorLayerActor& Entry : OriginLayer)
			{
				if (AActor* Actor = Entry.Actor.Get())
				{
					Actor->SetActorHiddenInGame(true);
				}
			}
			bOriginShown = false;
		}
		return;
	}

	// How big it looks: the sine of its angular radius (radius / centre distance), shrinking with the route distance
	const float StartShare = FMath::Clamp(Sky.OriginStartRadiusShare, 0.01f, 0.99f);
	const float MinShare = FMath::Clamp(Sky.OriginMinRadiusShare, 0.001f, StartShare);
	const float Km = FMath::Max(State.Distance, 0.0f) / 1000.0f;
	const float Share = FMath::Max(MinShare, StartShare / (1.0f + Km * FMath::Max(Sky.OriginShrinkPerKm, 0.0f)));
	const float Progress = FMath::Clamp((StartShare - Share) / FMath::Max(StartShare - MinShare, KINDA_SMALL_NUMBER), 0.0f, 1.0f);

	// Where: straight below in the route frame at the swap, swinging toward the tail as it falls away; turned with the
	// universe like the stars (the inverse attitude). Fitted inside the starfield sphere
	const float AftRad = FMath::DegreesToRadians(Sky.OriginCruiseAftDeg * Progress);
	const FVector Direction(-FMath::Sin(AftRad), 0.0f, -FMath::Cos(AftRad));
	const float SphereCm = SkyStats.StarfieldRadiusCm > 0.0f ? SkyStats.StarfieldRadiusCm : Sky.StarfieldRadiusCm;
	const float DistanceCm = FMath::Min(Sky.OriginStartDistanceCm, (SphereCm - Sky.OriginFitMarginCm) / (1.0f + Share));
	const float RadiusCm = Share * DistanceCm;
	const FQuat Facing = FRotationMatrix::MakeFromZ(-Direction).ToQuat();	// the launch continent (+Z) toward the ship
	const FTransform RouteFrame(Facing, Direction * DistanceCm, FVector(RadiusCm / FMath::Max(Sky.OriginMeshRadiusCm, 1.0f)));
	const FTransform WorldTransform = RouteFrame * FTransform(InverseAttitude) * RestPivot;

	for (const FExteriorLayerActor& Entry : OriginLayer)
	{
		if (AActor* Actor = Entry.Actor.Get())
		{
			Actor->SetActorTransform(WorldTransform, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
			if (!bOriginShown)
			{
				Actor->SetActorHiddenInGame(false);
			}
		}
	}
	if (!bOriginShown)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Sky] Origin Earth shown: radius %.0f cm at %.0f cm (%.0f of the starfield's %.0f cm)."),
			RadiusCm, DistanceCm, DistanceCm + RadiusCm, SphereCm);
	}
	bOriginShown = true;

	// For the test: how far out it reaches from the starfield's own centre
	const FVector StarCentre = StarfieldComponent.IsValid() ? StarfieldComponent->Bounds.Origin : RestPivot.GetLocation();
	SkyStats.MaxOriginExtentCm = FMath::Max(SkyStats.MaxOriginExtentCm, static_cast<float>((WorldTransform.GetLocation() - StarCentre).Size()) + RadiusCm);
}
