// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/VitalsFx.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/VitalsHud.h"
#include "Physics/CrewBodyBridge.h"
#include "Flight/ShipPASubsystem.h"
#include "Mission/MissionDirectorComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "UObject/GCObject.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "RenderUtils.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundMix.h"

#define LOCTEXT_NAMESPACE "VitalsFx"

static TAutoConsoleVariable<int32> CVarVitalsFxReducedMotion(
	TEXT("ttm.ReducedMotion"), 0,
	TEXT("1: reduced motion (the vitals tunnel and red pulse steady, no woozy camera roll). Stands in for the options menu's "
		 "\"Reduced motion and blur\"."),
	ECVF_Default);

namespace TTMVitalsFxLocal
{
	// ---- Section 1: the edges ----
	/** t = (EdgeStartBelow - value) / EdgeStartBelow. */
	constexpr float VitalsFxEdgeStartBelow = 30.0f;
	/** The red band's top alpha at t = 1, the hit flash's peak and its fade. */
	constexpr float VitalsFxPulseMaxAlpha = 0.6f;
	constexpr float VitalsFxHitFlashAlpha = 0.8f;
	constexpr float VitalsFxHitFlashSeconds = 0.4f;
	/** A one-frame Health drop above this is a hit (a drain is slow). */
	constexpr float VitalsFxHitDropAbove = 2.0f;
	/** The tunnel's breathing: plus or minus this share of its size at this rate. */
	constexpr float VitalsFxBreathShare = 0.03f;
	constexpr float VitalsFxBreathHz = 0.5f;

	// ---- Section 2: blackout, waking, woozy ----
	constexpr float VitalsFxCrtOffSeconds = 0.5f;		// 0.2 squeeze, 0.2 line, 0.1 dot
	constexpr float VitalsFxCrtOnSeconds = 0.4f;		// 0.1 dot, 0.1 line, 0.2 open
	constexpr float VitalsFxOverBrightSeconds = 0.15f;
	constexpr float VitalsFxOverBrightAlpha = 0.15f;
	constexpr float VitalsFxDarkAlpha = 0.9f;
	constexpr float VitalsFxStandByAlpha = 0.4f;
	constexpr float VitalsFxWoozyAlpha = 0.25f;
	constexpr float VitalsFxWoozyRollDeg = 2.0f;
	constexpr float VitalsFxWoozyRollHz = 0.5f;
	constexpr float VitalsFxWoozyInSeconds = 0.2f;
	constexpr float VitalsFxWoozyOutSeconds = 0.5f;

	// ---- Section 4: the halo and the stars ----
	constexpr float VitalsFxHaloAboveHeadCm = 26.0f;
	constexpr float VitalsFxHaloTiltDeg = 12.0f;
	constexpr float VitalsFxHaloBobCm = 2.0f;
	constexpr float VitalsFxHaloBobHz = 0.5f;
	/** [Claude, 25 Dec 2026] V5 editor round: 14, not the brief's 22 (they read about 25 cm above the helmet). */
	constexpr float VitalsFxStarsAboveHeadCm = 14.0f;
	constexpr float VitalsFxStarsRadiusCm = 18.0f;
	constexpr float VitalsFxStarsRevPerSecond = 1.0f;
	constexpr float VitalsFxStarsBobCm = 2.0f;
	constexpr int32 VitalsFxStarCount = 3;

	// ---- Section 6: sounds ----
	constexpr float VitalsFxOwnerVolume = 0.5f;			// -6 dB
	constexpr float VitalsFxSuitLowPassHz = 3000.0f;
	/** Switch-on S2: SFX_SuitBreath x the owner level = 0.25 (Art/Audio/README.md mix). */
	constexpr float VitalsFxSuitBreathVolume = 0.5f;
	constexpr float VitalsFxHeartbeatHearCm = 300.0f;
	constexpr float VitalsFxDeathStingHearCm = 1000.0f;
	constexpr float VitalsFxDeathStingDefaultSeconds = 2.2f;
	constexpr float VitalsFxPASeconds = 5.0f;
	/** A state edge older than this (server time) is a first read in disguise (a late joiner): no one-shots. */
	constexpr double VitalsFxFreshEdgeSeconds = 2.0;
	constexpr float VitalsFxRetrySeconds = 5.0f;

	const FName VitalsFxHeadBone(TEXT("head"));

	/** V5 editor round: the halo sits over the highest of these, so a body face-down still has it clear of the back. */
	const FName VitalsFxHaloBones[] = { FName(TEXT("head")), FName(TEXT("neck_01")), FName(TEXT("spine_05")) };

	FLinearColor VitalsFxHex(uint8 R, uint8 G, uint8 B, float Alpha)
	{
		FLinearColor C(FColor(R, G, B));
		C.A = Alpha;
		return C;
	}

	struct FVitalsFxCached
	{
		TWeakObjectPtr<UObject> Object;
		double NextTry = 0.0;
	};

	TMap<FString, FVitalsFxCached>& VitalsFxCache()
	{
		static TMap<FString, FVitalsFxCached> Cache;
		return Cache;
	}

	/** Strong references to everything VitalsFxFind loaded (the cache above is weak): without them a packaged build can
	 *  collect a HUD texture or sound between uses and sync-load it again mid-draw. Kept for the process (a few small
	 *  textures and sounds); RunResultsWidget's glyphs come through here too. */
	class FVitalsFxAssetRefs : public FGCObject
	{
	public:
		TArray<TObjectPtr<UObject>> Assets;

		virtual void AddReferencedObjects(FReferenceCollector& Collector) override
		{
			Collector.AddReferencedObjects(Assets);
		}

		virtual FString GetReferencerName() const override
		{
			return TEXT("FVitalsFxAssetRefs");
		}
	};

	FVitalsFxAssetRefs& VitalsFxAssetRefs()
	{
		// Never destroyed: a static FGCObject torn down after the GC at exit is a known trap
		static FVitalsFxAssetRefs* Refs = new FVitalsFxAssetRefs();
		return *Refs;
	}

	/** Name in the first of Folders that has it; cached, retried every VitalsFxRetrySeconds, never a warning. */
	UObject* VitalsFxFind(const TCHAR* Name, std::initializer_list<const TCHAR*> Folders)
	{
		if (!Name || !*Name)
		{
			return nullptr;
		}
		FVitalsFxCached& Entry = VitalsFxCache().FindOrAdd(Name);
		if (UObject* Found = Entry.Object.Get())
		{
			return Found;
		}
		const double Now = FPlatformTime::Seconds();
		if (Now < Entry.NextTry)
		{
			return nullptr;
		}
		Entry.NextTry = Now + VitalsFxRetrySeconds;
		for (const TCHAR* Folder : Folders)
		{
			const FString Package = FString::Printf(TEXT("%s/%s"), Folder, Name);
			if (FPackageName::DoesPackageExist(Package))
			{
				if (UObject* Loaded = LoadObject<UObject>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name)))
				{
					Entry.Object = Loaded;
					VitalsFxAssetRefs().Assets.AddUnique(Loaded);
					return Loaded;
				}
			}
		}
		return nullptr;
	}

	USoundBase* VitalsFxSound(const TCHAR* Name)
	{
		return Cast<USoundBase>(TTMVitalsFx::LoadAudioAsset(Name));
	}

	double VitalsFxServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	float VitalsFxEdgeT(float Value)
	{
		return FMath::Clamp((VitalsFxEdgeStartBelow - Value) / VitalsFxEdgeStartBelow, 0.0f, 1.0f);
	}

	/** The canvas's 1080p scale. */
	float VitalsFxPx(const UCanvas* Canvas)
	{
		return Canvas ? Canvas->ClipY / 1080.0f : 1.0f;
	}

	FCanvasUVTri VitalsFxTri(const FVector2D& A, const FLinearColor& CA, const FVector2D& B, const FLinearColor& CB, const FVector2D& C, const FLinearColor& CC)
	{
		FCanvasUVTri Tri;
		Tri.V0_Pos = A;
		Tri.V1_Pos = B;
		Tri.V2_Pos = C;
		Tri.V0_Color = CA;
		Tri.V1_Color = CB;
		Tri.V2_Color = CC;
		return Tri;
	}

	void VitalsFxDrawTris(UCanvas* Canvas, const TArray<FCanvasUVTri>& Tris, ESimpleElementBlendMode Blend = SE_BLEND_Translucent)
	{
		if (Tris.Num() == 0)
		{
			return;
		}
		FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
		Item.TriangleList = Tris;
		Item.BlendMode = Blend;
		Canvas->DrawItem(Item);
	}

	/** A full-screen sheet scaled about the centre (Scale > 1 pushes its edges off screen). */
	void VitalsFxDrawSheet(UCanvas* Canvas, UTexture2D* Texture, float Scale, float Alpha)
	{
		const FTexture* Resource = Texture ? Texture->GetResource() : nullptr;
		if (!Resource || Alpha <= 0.001f)
		{
			return;
		}
		const FVector2D Size(Canvas->ClipX * Scale, Canvas->ClipY * Scale);
		const FVector2D Pos((Canvas->ClipX - Size.X) * 0.5f, (Canvas->ClipY - Size.Y) * 0.5f);
		FCanvasTileItem Tile(Pos, Resource, Size, FLinearColor(1.0f, 1.0f, 1.0f, FMath::Clamp(Alpha, 0.0f, 1.0f)));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}

	/** A soft oval vignette: clear inside InnerRy (half height; the width follows the screen's shape), Color at Alpha from
	 *  1.7 x that outward. The tunnel's and the woozy look's fallback. */
	void VitalsFxDrawVignette(UCanvas* Canvas, float InnerRy, float Alpha, const FLinearColor& Color)
	{
		if (Alpha <= 0.001f)
		{
			return;
		}
		constexpr int32 Sides = 40;
		const FVector2D Centre(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
		const float Aspect = Canvas->ClipY > 0.0f ? Canvas->ClipX / Canvas->ClipY : 1.0f;
		const float Far = FMath::Max(Canvas->ClipX, Canvas->ClipY) * 2.0f;
		FLinearColor Clear = Color;
		Clear.A = 0.0f;
		FLinearColor Full = Color;
		Full.A = FMath::Clamp(Alpha, 0.0f, 1.0f);
		TArray<FCanvasUVTri> Tris;
		Tris.Reserve(Sides * 4);
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			const float A0 = 2.0f * PI * Side / Sides;
			const float A1 = 2.0f * PI * (Side + 1) / Sides;
			const FVector2D D0(FMath::Cos(A0) * Aspect, FMath::Sin(A0));
			const FVector2D D1(FMath::Cos(A1) * Aspect, FMath::Sin(A1));
			const FVector2D I0 = Centre + D0 * InnerRy;
			const FVector2D I1 = Centre + D1 * InnerRy;
			const FVector2D M0 = Centre + D0 * InnerRy * 1.7f;
			const FVector2D M1 = Centre + D1 * InnerRy * 1.7f;
			const FVector2D O0 = Centre + D0.GetSafeNormal() * Far;
			const FVector2D O1 = Centre + D1.GetSafeNormal() * Far;
			Tris.Add(VitalsFxTri(I0, Clear, M0, Full, M1, Full));
			Tris.Add(VitalsFxTri(I0, Clear, M1, Full, I1, Clear));
			Tris.Add(VitalsFxTri(M0, Full, O0, Full, O1, Full));
			Tris.Add(VitalsFxTri(M0, Full, O1, Full, M1, Full));
		}
		VitalsFxDrawTris(Canvas, Tris);
	}

	/** The frost fallback: an Earth Sky film thickest in the corners (28 % in from them, 12 % from the mid-edges at t = 1)
	 *  and Starlight flakes inside it. */
	void VitalsFxDrawFrostFallback(UCanvas* Canvas, float T)
	{
		const float W = Canvas->ClipX;
		const float H = Canvas->ClipY;
		const FLinearColor Film = VitalsFxHex(0x8E, 0xCA, 0xE6, 0.35f + 0.3f * T);
		FLinearColor Clear = Film;
		Clear.A = 0.0f;
		const float CornerX = W * 0.28f * T;
		const float CornerY = H * 0.28f * T;
		const float EdgeIn = FMath::Min(W, H) * 0.12f * T;
		TArray<FCanvasUVTri> Tris;
		const FVector2D Corners[4] = { FVector2D(0, 0), FVector2D(W, 0), FVector2D(W, H), FVector2D(0, H) };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2D C = Corners[Index];
			const float SX = C.X > 0.0f ? -1.0f : 1.0f;
			const float SY = C.Y > 0.0f ? -1.0f : 1.0f;
			Tris.Add(VitalsFxTri(C, Film, C + FVector2D(SX * CornerX * 2.0f, 0.0f), Clear, C + FVector2D(0.0f, SY * CornerY * 2.0f), Clear));
			Tris.Add(VitalsFxTri(C + FVector2D(SX * CornerX * 2.0f, 0.0f), Clear, C + FVector2D(SX * CornerX, SY * CornerY), Clear,
				C + FVector2D(0.0f, SY * CornerY * 2.0f), Clear));
		}
		// The mid-edges: a thin band along each side
		const FVector2D EdgeA[4] = { FVector2D(0, 0), FVector2D(W, 0), FVector2D(W, H), FVector2D(0, H) };
		const FVector2D EdgeB[4] = { FVector2D(W, 0), FVector2D(W, H), FVector2D(0, H), FVector2D(0, 0) };
		const FVector2D Inward[4] = { FVector2D(0, 1), FVector2D(-1, 0), FVector2D(0, -1), FVector2D(1, 0) };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2D A = EdgeA[Index];
			const FVector2D B = EdgeB[Index];
			const FVector2D In = Inward[Index] * EdgeIn;
			Tris.Add(VitalsFxTri(A, Film, B, Film, B + In, Clear));
			Tris.Add(VitalsFxTri(A, Film, B + In, Clear, A + In, Clear));
		}
		VitalsFxDrawTris(Canvas, Tris);

		// Flakes: fixed places by corner distance, shown once the frost reaches them
		const float Px = VitalsFxPx(Canvas);
		FRandomStream Stream(1717);
		for (int32 Flake = 0; Flake < 40; ++Flake)
		{
			const int32 Corner = Flake % 4;
			const float Reach = Stream.FRandRange(0.0f, 1.0f);
			const float Angle = Stream.FRandRange(0.05f, 0.45f) * PI;
			const float Size = Stream.FRandRange(4.0f, 20.0f) * Px;
			if (Reach > T)
			{
				continue;
			}
			const FVector2D C = Corners[Corner];
			const float SX = C.X > 0.0f ? -1.0f : 1.0f;
			const float SY = C.Y > 0.0f ? -1.0f : 1.0f;
			const FVector2D At = C + FVector2D(SX * FMath::Cos(Angle) * W * 0.3f * Reach, SY * FMath::Sin(Angle) * H * 0.3f * Reach);
			FCanvasNGonItem Hex(At, FVector2D(Size, Size), 6, TTMVitalsFx::Starlight(0.55f));
			Hex.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Hex);
		}
	}

	/** The red pulse fallback: a Hazard Red band 6 % deep on all four edges, feathered inward, and three triangles at the
	 *  top and bottom centres. */
	void VitalsFxDrawPulseFallback(UCanvas* Canvas, float Alpha)
	{
		if (Alpha <= 0.001f)
		{
			return;
		}
		const float W = Canvas->ClipX;
		const float H = Canvas->ClipY;
		const float Depth = H * 0.06f;
		const FLinearColor Red = TTMVitalsFx::HazardRed(Alpha);
		const FLinearColor Clear = TTMVitalsFx::HazardRed(0.0f);
		TArray<FCanvasUVTri> Tris;
		const FVector2D EdgeA[4] = { FVector2D(0, 0), FVector2D(W, 0), FVector2D(W, H), FVector2D(0, H) };
		const FVector2D EdgeB[4] = { FVector2D(W, 0), FVector2D(W, H), FVector2D(0, H), FVector2D(0, 0) };
		const FVector2D Inward[4] = { FVector2D(0, 1), FVector2D(-1, 0), FVector2D(0, -1), FVector2D(1, 0) };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2D In = Inward[Index] * Depth;
			Tris.Add(VitalsFxTri(EdgeA[Index], Red, EdgeB[Index], Red, EdgeB[Index] + In, Clear));
			Tris.Add(VitalsFxTri(EdgeA[Index], Red, EdgeB[Index] + In, Clear, EdgeA[Index] + In, Clear));
		}
		VitalsFxDrawTris(Canvas, Tris);
		const float Px = VitalsFxPx(Canvas);
		for (int32 Index = -1; Index <= 1; ++Index)
		{
			const float X = W * 0.5f + Index * 34.0f * Px;
			TTMVitalsFx::DrawWarnTriangle(Canvas, FVector2D(X, Depth * 0.45f), 20.0f * Px, TTMVitalsFx::HazardRed(FMath::Min(1.0f, Alpha + 0.2f)));
			TTMVitalsFx::DrawWarnTriangle(Canvas, FVector2D(X, H - Depth * 0.45f), 20.0f * Px, TTMVitalsFx::HazardRed(FMath::Min(1.0f, Alpha + 0.2f)));
		}
	}

	// ---- The blackout screen ----

	/** Opaque Ink above and below a band of half-height HalfBand round the centre line. */
	void VitalsFxDrawBars(UCanvas* Canvas, float HalfBand)
	{
		const float Mid = Canvas->ClipY * 0.5f;
		TTMVitalsFx::DrawFxRect(Canvas, FVector2D(0.0f, 0.0f), FVector2D(Canvas->ClipX, FMath::Max(0.0f, Mid - HalfBand)), TTMVitalsFx::Ink());
		TTMVitalsFx::DrawFxRect(Canvas, FVector2D(0.0f, Mid + HalfBand), FVector2D(Canvas->ClipX, FMath::Max(0.0f, Mid - HalfBand)), TTMVitalsFx::Ink());
	}

	/** The CRT switch-off at S seconds (0-0.5): squeeze to a line, the line to a dot, the dot fades. */
	void VitalsFxDrawCrtOff(UCanvas* Canvas, float S)
	{
		const float Px = VitalsFxPx(Canvas);
		const float LineH = FMath::Max(2.0f, 4.0f * Px);
		const FVector2D Centre(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
		if (S < 0.2f)
		{
			const float K = FMath::InterpEaseIn(0.0f, 1.0f, S / 0.2f, 2.0f);
			const float Half = FMath::Lerp(Canvas->ClipY * 0.5f, LineH * 0.5f, K);
			VitalsFxDrawBars(Canvas, Half);
			// The picture inside the band brightens toward the line
			TTMVitalsFx::DrawFxRect(Canvas, FVector2D(0.0f, Centre.Y - Half), FVector2D(Canvas->ClipX, Half * 2.0f), TTMVitalsFx::Starlight(K * K));
			return;
		}
		TTMVitalsFx::DrawFxRect(Canvas, FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), TTMVitalsFx::Ink());
		if (S < 0.4f)
		{
			const float K = FMath::InterpEaseIn(0.0f, 1.0f, (S - 0.2f) / 0.2f, 2.0f);
			const float Width = FMath::Lerp(Canvas->ClipX, LineH * 1.5f, K);
			TTMVitalsFx::DrawFxRect(Canvas, FVector2D(Centre.X - Width * 0.5f, Centre.Y - LineH * 0.5f), FVector2D(Width, LineH), TTMVitalsFx::Starlight());
			return;
		}
		const float Fade = 1.0f - FMath::Clamp((S - 0.4f) / 0.1f, 0.0f, 1.0f);
		FCanvasNGonItem Dot(Centre, FVector2D(LineH, LineH), 12, TTMVitalsFx::Starlight(Fade));
		Dot.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dot);
	}

	/** The CRT switch-on at S seconds (0-0.4: a dot, a line, the picture opening), then the over-bright frame. */
	void VitalsFxDrawCrtOn(UCanvas* Canvas, float S)
	{
		const float Px = VitalsFxPx(Canvas);
		const float LineH = FMath::Max(2.0f, 4.0f * Px);
		const FVector2D Centre(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
		if (S < 0.2f)
		{
			TTMVitalsFx::DrawFxRect(Canvas, FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), TTMVitalsFx::Ink());
			if (S < 0.1f)
			{
				FCanvasNGonItem Dot(Centre, FVector2D(LineH, LineH), 12, TTMVitalsFx::Starlight(S / 0.1f));
				Dot.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Dot);
				return;
			}
			const float Width = FMath::Lerp(LineH * 1.5f, Canvas->ClipX, FMath::InterpEaseOut(0.0f, 1.0f, (S - 0.1f) / 0.1f, 2.0f));
			TTMVitalsFx::DrawFxRect(Canvas, FVector2D(Centre.X - Width * 0.5f, Centre.Y - LineH * 0.5f), FVector2D(Width, LineH), TTMVitalsFx::Starlight());
			return;
		}
		if (S < VitalsFxCrtOnSeconds)
		{
			const float K = FMath::InterpEaseOut(0.0f, 1.0f, (S - 0.2f) / 0.2f, 2.0f);
			const float Half = FMath::Lerp(LineH * 0.5f, Canvas->ClipY * 0.5f, K);
			VitalsFxDrawBars(Canvas, Half);
			TTMVitalsFx::DrawFxRect(Canvas, FVector2D(0.0f, Centre.Y - Half), FVector2D(Canvas->ClipX, Half * 2.0f), TTMVitalsFx::Starlight((1.0f - K) * 0.8f));
			return;
		}
		const float Over = S - VitalsFxCrtOnSeconds;
		if (Over < VitalsFxOverBrightSeconds)
		{
			// +15 % exposure, then back: an additive white sheet
			FCanvasTileItem Bright(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY),
				FLinearColor(VitalsFxOverBrightAlpha, VitalsFxOverBrightAlpha, VitalsFxOverBrightAlpha, 1.0f) * (1.0f - Over / VitalsFxOverBrightSeconds));
			Bright.BlendMode = SE_BLEND_Additive;
			Canvas->DrawItem(Bright);
		}
	}

	/** The stand-by screen: the Ink sheet at 90 %, the test card, the clock and the small line. */
	void VitalsFxDrawStandBy(UCanvas* Canvas, float TextScale, float Strength, float Seconds, bool bStopped)
	{
		using namespace TTMVitalsFx;
		const float Px = VitalsFxPx(Canvas);
		DrawFxRect(Canvas, FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), Ink(VitalsFxDarkAlpha * Strength));
		const FVector2D CardSize(512.0f * Px, 288.0f * Px);
		const FVector2D CardPos((Canvas->ClipX - CardSize.X) * 0.5f, Canvas->ClipY * 0.40f - CardSize.Y * 0.5f);
		const float CardAlpha = VitalsFxStandByAlpha * Strength;
		UTexture2D* Card = LoadHudTexture(TEXT("T_HUD_StandBy"));
		const FTexture* Resource = Card ? Card->GetResource() : nullptr;
		UFont* Big = GEngine->GetLargeFont();
		UFont* Medium = GEngine->GetMediumFont();
		if (Resource)
		{
			FCanvasTileItem Tile(CardPos, Resource, CardSize, FLinearColor(1.0f, 1.0f, 1.0f, CardAlpha));
			Tile.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Tile);
		}
		else
		{
			// Drawn card: Panel Slate and Hull Cream bars, the G badge, PLEASE STAND BY
			const int32 Bars = 8;
			const float BarW = CardSize.X / Bars;
			for (int32 Bar = 0; Bar < Bars; ++Bar)
			{
				DrawFxRect(Canvas, FVector2D(CardPos.X + Bar * BarW, CardPos.Y), FVector2D(BarW, CardSize.Y * 0.62f),
					(Bar % 2 == 0 ? PanelSlate(CardAlpha) : HullCream(CardAlpha)));
			}
			DrawFxRect(Canvas, FVector2D(CardPos.X, CardPos.Y + CardSize.Y * 0.62f), FVector2D(CardSize.X, CardSize.Y * 0.38f), PanelSlate(CardAlpha));
			DrawGBadge(Canvas, FVector2D(Canvas->ClipX * 0.5f, CardPos.Y + CardSize.Y * 0.31f), CardSize.Y * 0.24f, CardAlpha * 2.0f);
			const FString Stand(TEXT("PLEASE STAND BY"));
			const FVector2D StandSize = MeasureFxText(Canvas, Big, TextScale * 1.2f, Stand);
			DrawFxText(Canvas, Big, TextScale * 1.2f, Stand, (Canvas->ClipX - StandSize.X) * 0.5f, CardPos.Y + CardSize.Y * 0.81f - StandSize.Y * 0.5f,
				HullCream(FMath::Min(1.0f, CardAlpha * 2.0f)));
		}
		// The clock under the card, GoGreen with a check while a rescue stops it
		const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
		const FString Clock = FString::Printf(TEXT("BLACKED OUT  %d:%02d"), Whole / 60, Whole % 60);
		const FLinearColor ClockColour = bStopped ? GoGreen(Strength) : Starlight(Strength);
		const FVector2D ClockSize = MeasureFxText(Canvas, Big, TextScale, Clock);
		const float ClockY = CardPos.Y + CardSize.Y + 18.0f * Px;
		const float CheckW = bStopped ? ClockSize.Y * 0.9f : 0.0f;
		const float ClockX = (Canvas->ClipX - ClockSize.X - CheckW) * 0.5f + CheckW;
		if (bStopped)
		{
			DrawCheck(Canvas, FVector2D(ClockX - CheckW * 0.6f, ClockY + ClockSize.Y * 0.5f), ClockSize.Y * 0.6f, ClockColour);
		}
		DrawFxText(Canvas, Big, TextScale, Clock, ClockX, ClockY, ClockColour, true);
		const FString Small = bStopped ? FString(TEXT("Rescue in progress. Hold still.")) : FString(TEXT("A crewmate is on the way. Probably."));
		const FVector2D SmallSize = MeasureFxText(Canvas, Medium, TextScale * 0.9f, Small);
		DrawFxText(Canvas, Medium, TextScale * 0.9f, Small, (Canvas->ClipX - SmallSize.X) * 0.5f, ClockY + ClockSize.Y + 8.0f * Px,
			Starlight(0.6f * Strength), true);
	}

	FLinearColor VitalsFxWhite(float Alpha)
	{
		return FLinearColor(1.0f, 1.0f, 1.0f, Alpha);
	}
}

// =====================================================================================================================
// TTMVitalsFx

TTMVitalsFx::FDebugOverrides& TTMVitalsFx::DebugOverrides()
{
	static FDebugOverrides Overrides;
	return Overrides;
}

bool TTMVitalsFx::ApplyDebugCommand(const FString& Args, FString& OutLine)
{
	FDebugOverrides& D = DebugOverrides();
	TArray<FString> Words;
	Args.ParseIntoArrayWS(Words);
	auto Describe = [&D]()
	{
		auto One = [](const TCHAR* Name, float Value) { return Value >= 0.0f ? FString::Printf(TEXT("%s %.2f "), Name, Value) : FString(); };
		const FString On = One(TEXT("frost"), D.Frost) + One(TEXT("tunnel"), D.Tunnel) + One(TEXT("pulse"), D.Pulse) + One(TEXT("standby"), D.StandBy)
			+ One(TEXT("woozy"), D.Woozy);
		return On.IsEmpty() ? FString(TEXT("VitalsFX: all off (the real vitals drive the looks)")) : TEXT("VitalsFX: ") + On.TrimEnd();
	};
	if (Words.Num() == 0 || Words[0].Equals(TEXT("off"), ESearchCase::IgnoreCase))
	{
		D = FDebugOverrides();
		OutLine = Describe();
		return Words.Num() <= 1;
	}
	float* Slot = Words[0].Equals(TEXT("frost"), ESearchCase::IgnoreCase) ? &D.Frost
		: Words[0].Equals(TEXT("tunnel"), ESearchCase::IgnoreCase) ? &D.Tunnel
		: Words[0].Equals(TEXT("pulse"), ESearchCase::IgnoreCase) ? &D.Pulse
		: Words[0].Equals(TEXT("standby"), ESearchCase::IgnoreCase) ? &D.StandBy
		: Words[0].Equals(TEXT("woozy"), ESearchCase::IgnoreCase) ? &D.Woozy : nullptr;
	if (!Slot)
	{
		OutLine = TEXT("VitalsFX <frost|tunnel|pulse|standby|woozy> <0-1> (a negative value or \"off\" clears it; standby scrubs: "
			"0-0.25 the switch-off, 0.25-0.5 the card, 0.5-0.75 the rescue clock, 0.75-1 the switch-on)");
		return false;
	}
	*Slot = Words.Num() > 1 ? (Words[1].Equals(TEXT("off"), ESearchCase::IgnoreCase) ? -1.0f : FMath::Min(1.0f, FCString::Atof(*Words[1]))) : 1.0f;
	OutLine = Describe();
	return true;
}

bool TTMVitalsFx::IsReducedMotion()
{
	return CVarVitalsFxReducedMotion.GetValueOnGameThread() != 0;
}

UTexture2D* TTMVitalsFx::LoadHudTexture(const TCHAR* Name)
{
	// /Game/UI/HUD and /Game/Art/FirstPlayable/Textures/Icons are in DirectoriesToAlwaysCook
	return Cast<UTexture2D>(TTMVitalsFxLocal::VitalsFxFind(Name, { TEXT("/Game/UI/HUD"), TEXT("/Game/Art/FirstPlayable/Textures/Icons") }));
}

UObject* TTMVitalsFx::LoadAudioAsset(const TCHAR* Name)
{
	// /Game/Audio is in DirectoriesToAlwaysCook
	return TTMVitalsFxLocal::VitalsFxFind(Name, { TEXT("/Game/Audio/SFX"), TEXT("/Game/Audio") });
}

UObject* TTMVitalsFx::FindAsset(const TCHAR* Name, const TCHAR* Folder)
{
	// The cache is keyed by name alone: callers keep names unique across folders (the kit's prefixes do)
	return Folder ? TTMVitalsFxLocal::VitalsFxFind(Name, { Folder }) : nullptr;
}

FLinearColor TTMVitalsFx::Ink(float Alpha)				{ return TTMVitalsFxLocal::VitalsFxHex(0x1B, 0x1B, 0x1F, Alpha); }
FLinearColor TTMVitalsFx::HullCream(float Alpha)		{ return TTMVitalsFxLocal::VitalsFxHex(0xF4, 0xEA, 0xD5, Alpha); }
FLinearColor TTMVitalsFx::Starlight(float Alpha)		{ return TTMVitalsFxLocal::VitalsFxHex(0xFF, 0xF6, 0xD8, Alpha); }
FLinearColor TTMVitalsFx::HazardRed(float Alpha)		{ return TTMVitalsFxLocal::VitalsFxHex(0xE6, 0x39, 0x46, Alpha); }
FLinearColor TTMVitalsFx::GoGreen(float Alpha)			{ return TTMVitalsFxLocal::VitalsFxHex(0x2E, 0xC4, 0xB6, Alpha); }
FLinearColor TTMVitalsFx::SignalBlue(float Alpha)		{ return TTMVitalsFxLocal::VitalsFxHex(0x3A, 0x86, 0xFF, Alpha); }
FLinearColor TTMVitalsFx::ShuttleOrange(float Alpha)	{ return TTMVitalsFxLocal::VitalsFxHex(0xFF, 0x7A, 0x2F, Alpha); }
FLinearColor TTMVitalsFx::PanelSlate(float Alpha)		{ return TTMVitalsFxLocal::VitalsFxHex(0x4A, 0x52, 0x66, Alpha); }

void TTMVitalsFx::DrawFxRect(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
{
	if (!Canvas || Size.X <= 0.0f || Size.Y <= 0.0f || Color.A <= 0.001f)
	{
		return;
	}
	FCanvasTileItem Tile(Pos, Size, Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void TTMVitalsFx::DrawNineSlice(UCanvas* Canvas, UTexture2D* Texture, const FVector2D& Pos, const FVector2D& Size, const FVector4f& MarginsTexPx,
	float PxScale, const FLinearColor& Tint)
{
	const FTexture* Resource = Texture ? Texture->GetResource() : nullptr;
	const float TexW = Texture ? FMath::Max(1.0f, Texture->GetSurfaceWidth()) : 1.0f;
	const float TexH = Texture ? FMath::Max(1.0f, Texture->GetSurfaceHeight()) : 1.0f;
	if (!Canvas || !Resource)
	{
		return;
	}
	const float L = FMath::Min(MarginsTexPx.X * PxScale, Size.X * 0.5f);
	const float T = FMath::Min(MarginsTexPx.Y * PxScale, Size.Y * 0.5f);
	const float R = FMath::Min(MarginsTexPx.Z * PxScale, Size.X * 0.5f);
	const float B = FMath::Min(MarginsTexPx.W * PxScale, Size.Y * 0.5f);
	const float Xs[4] = { Pos.X, Pos.X + L, Pos.X + Size.X - R, Pos.X + Size.X };
	const float Ys[4] = { Pos.Y, Pos.Y + T, Pos.Y + Size.Y - B, Pos.Y + Size.Y };
	const float Us[4] = { 0.0f, MarginsTexPx.X / TexW, 1.0f - MarginsTexPx.Z / TexW, 1.0f };
	const float Vs[4] = { 0.0f, MarginsTexPx.Y / TexH, 1.0f - MarginsTexPx.W / TexH, 1.0f };
	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Col = 0; Col < 3; ++Col)
		{
			const FVector2D P(Xs[Col], Ys[Row]);
			const FVector2D S(Xs[Col + 1] - Xs[Col], Ys[Row + 1] - Ys[Row]);
			if (S.X <= 0.0f || S.Y <= 0.0f)
			{
				continue;
			}
			FCanvasTileItem Tile(P, Resource, S, FVector2D(Us[Col], Vs[Row]), FVector2D(Us[Col + 1], Vs[Row + 1]), Tint);
			Tile.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Tile);
		}
	}
}

void TTMVitalsFx::DrawGBadge(UCanvas* Canvas, const FVector2D& Centre, float Radius, float Alpha)
{
	if (!Canvas || !GEngine || Radius <= 0.0f)
	{
		return;
	}
	Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);
	if (UTexture2D* Badge = LoadHudTexture(TEXT("T_HUD_GBadge")); Badge && Badge->GetResource())
	{
		FCanvasTileItem Tile(Centre - FVector2D(Radius, Radius), Badge->GetResource(), FVector2D(Radius, Radius) * 2.0f, FLinearColor(1.0f, 1.0f, 1.0f, Alpha));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
		return;
	}
	FCanvasNGonItem Ring(Centre, FVector2D(Radius, Radius), 24, PanelSlate(Alpha));
	Ring.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Ring);
	FCanvasNGonItem Disc(Centre, FVector2D(Radius * 0.8f, Radius * 0.8f), 24, HullCream(Alpha));
	Disc.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Disc);
	UFont* Font = GEngine->GetLargeFont();
	const FVector2D One = MeasureFxText(Canvas, Font, 1.0f, TEXT("G"));
	const float Scale = One.Y > 0.0f ? Radius * 1.25f / One.Y : 1.0f;
	const FVector2D Size = One * Scale;
	DrawFxText(Canvas, Font, Scale, TEXT("G"), Centre.X - Size.X * 0.5f, Centre.Y - Size.Y * 0.5f, Ink(Alpha));
}

void TTMVitalsFx::DrawWarnTriangle(UCanvas* Canvas, const FVector2D& Centre, float Size, const FLinearColor& Color)
{
	if (!Canvas || Size <= 0.0f)
	{
		return;
	}
	if (UTexture2D* Icon = LoadHudTexture(TEXT("T_Icon_Warn")); Icon && Icon->GetResource())
	{
		FCanvasTileItem Tile(Centre - FVector2D(Size, Size) * 0.5f, Icon->GetResource(), FVector2D(Size, Size), Color);
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
		return;
	}
	const float H = Size * 0.866f;
	TArray<FCanvasUVTri> Tris;
	Tris.Add(TTMVitalsFxLocal::VitalsFxTri(FVector2D(Centre.X, Centre.Y - H * 0.55f), Color, FVector2D(Centre.X + Size * 0.5f, Centre.Y + H * 0.45f), Color,
		FVector2D(Centre.X - Size * 0.5f, Centre.Y + H * 0.45f), Color));
	TTMVitalsFxLocal::VitalsFxDrawTris(Canvas, Tris);
	if (Size >= 12.0f)
	{
		// The "!" as two Ink strokes (never colour alone)
		const float W = FMath::Max(1.5f, Size * 0.1f);
		const FLinearColor Mark = Ink(Color.A);
		DrawFxRect(Canvas, FVector2D(Centre.X - W * 0.5f, Centre.Y - H * 0.25f), FVector2D(W, H * 0.38f), Mark);
		DrawFxRect(Canvas, FVector2D(Centre.X - W * 0.5f, Centre.Y + H * 0.2f), FVector2D(W, W), Mark);
	}
}

void TTMVitalsFx::DrawCheck(UCanvas* Canvas, const FVector2D& Centre, float Size, const FLinearColor& Color)
{
	if (!Canvas || Size <= 0.0f)
	{
		return;
	}
	if (UTexture2D* Icon = LoadHudTexture(TEXT("T_Icon_Check")); Icon && Icon->GetResource())
	{
		FCanvasTileItem Tile(Centre - FVector2D(Size, Size) * 0.5f, Icon->GetResource(), FVector2D(Size, Size), Color);
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
		return;
	}
	const FVector2D A(Centre.X - Size * 0.45f, Centre.Y);
	const FVector2D B(Centre.X - Size * 0.1f, Centre.Y + Size * 0.35f);
	const FVector2D C(Centre.X + Size * 0.5f, Centre.Y - Size * 0.4f);
	const float Thick = FMath::Max(2.0f, Size * 0.18f);
	for (const TPair<FVector2D, FVector2D>& Stroke : { TPair<FVector2D, FVector2D>(A, B), TPair<FVector2D, FVector2D>(B, C) })
	{
		FCanvasLineItem Line(Stroke.Key, Stroke.Value);
		Line.SetColor(Color);
		Line.LineThickness = Thick;
		Line.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Line);
	}
}

FVector2D TTMVitalsFx::MeasureFxText(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text)
{
	float W = 0.0f;
	float H = 0.0f;
	if (Canvas && Font)
	{
		Canvas->TextSize(Font, Text, W, H, Scale, Scale);
	}
	return FVector2D(W, H);
}

float TTMVitalsFx::DrawFxText(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text, float X, float Y, const FLinearColor& Color, bool bShadow)
{
	if (!Canvas || !Font || Text.IsEmpty())
	{
		return 0.0f;
	}
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), Font, Color);
	Item.Scale = FVector2D(Scale, Scale);
	if (bShadow)
	{
		Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f * Color.A), FVector2D(1.0f, 1.0f) * FMath::Max(1.0f, Scale * 0.6f));
	}
	Canvas->DrawItem(Item);
	return MeasureFxText(Canvas, Font, Scale, Text).X;
}

void TTMVitalsFx::DrawEdges(const APlayerController* PC, UCanvas* Canvas, bool bSeatedPilot)
{
	using namespace TTMVitalsFxLocal;
	const APawn* Own = PC ? PC->GetPawn() : nullptr;
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Own);
	UWorld* World = Own ? Own->GetWorld() : nullptr;
	if (!Canvas || !World)
	{
		return;
	}
	float Frost = 0.0f;
	float Tunnel = 0.0f;
	float Pulse = 0.0f;
	FCrewVitalsView View;
	if (Vitals && !Vitals->IsDown() && Vitals->GetView(View))
	{
		Frost = VitalsFxEdgeT(View.Warmth);
		Tunnel = VitalsFxEdgeT(View.Air);
		Pulse = VitalsFxEdgeT(View.Health);
	}
#if !UE_BUILD_SHIPPING
	const FDebugOverrides& Debug = DebugOverrides();
	Frost = Debug.Frost >= 0.0f ? Debug.Frost : Frost;
	Tunnel = Debug.Tunnel >= 0.0f ? Debug.Tunnel : Tunnel;
	Pulse = Debug.Pulse >= 0.0f ? Debug.Pulse : Pulse;
#endif
	const UVitalsFxSubsystem* Fx = UVitalsFxSubsystem::Get(World);
	const float HitFlash = Fx ? Fx->GetHitFlash() : 0.0f;
	if (Frost <= 0.0f && Tunnel <= 0.0f && Pulse <= 0.0f && HitFlash <= 0.0f)
	{
		return;
	}
	// Never over the pilot instruments: half strength in the seat
	const float Cap = bSeatedPilot ? 0.5f : 1.0f;
	Frost *= Cap;
	Tunnel *= Cap;
	Pulse *= Cap;
	const bool bSteady = IsReducedMotion();
	const double Time = World->GetRealTimeSeconds();

	// The tunnel under the frost
	if (Tunnel > 0.0f)
	{
		const float Breath = bSteady ? 0.0f : VitalsFxBreathShare * FMath::Sin(2.0f * PI * VitalsFxBreathHz * Time);
		if (UTexture2D* Sheet = LoadHudTexture(TEXT("T_HUD_Edge_Tunnel")))
		{
			VitalsFxDrawSheet(Canvas, Sheet, FMath::Lerp(1.8f, 1.0f, Tunnel) * (1.0f + Breath), Tunnel);
		}
		else
		{
			// The clear oval shrinks to 45 % of the screen height at t = 1
			VitalsFxDrawVignette(Canvas, Canvas->ClipY * FMath::Lerp(0.75f, 0.225f, Tunnel) * (1.0f + Breath), Tunnel, Ink());
		}
	}
	if (Frost > 0.0f)
	{
		if (UTexture2D* Sheet = LoadHudTexture(TEXT("T_HUD_Edge_Frost")))
		{
			VitalsFxDrawSheet(Canvas, Sheet, FMath::Lerp(1.6f, 1.0f, Frost), Frost);
		}
		else
		{
			VitalsFxDrawFrostFallback(Canvas, Frost);
		}
	}
	// The red pulse always last: the heartbeat's beat (steady at the mean under reduced motion), and the hit flash
	float PulseShape = 0.6f;
	if (!bSteady)
	{
		float Beat = Fx ? Fx->GetHeartPulse() : 0.0f;
		if (Beat <= 0.0f)
		{
			// No beats yet (a debug pulse at full vitals): a beat at 80 bpm from the clock
			Beat = FMath::Exp(-FMath::Fmod(static_cast<float>(Time), 0.75f) / 0.18f);
		}
		PulseShape = 0.35f + 0.65f * Beat;
	}
	const float PulseAlpha = FMath::Max(VitalsFxPulseMaxAlpha * Pulse * PulseShape, HitFlash);
	if (PulseAlpha > 0.0f)
	{
		if (UTexture2D* Sheet = LoadHudTexture(TEXT("T_HUD_Edge_Pulse")))
		{
			VitalsFxDrawSheet(Canvas, Sheet, 1.0f, PulseAlpha);
		}
		else
		{
			VitalsFxDrawPulseFallback(Canvas, PulseAlpha);
		}
	}
}

bool TTMVitalsFx::DrawOwnerScreen(const APlayerController* PC, UCanvas* Canvas, float TextScale)
{
	using namespace TTMVitalsFxLocal;
	const APawn* Own = PC ? PC->GetPawn() : nullptr;
	UWorld* World = Own ? Own->GetWorld() : (PC ? PC->GetWorld() : nullptr);
	if (!Canvas || !GEngine || !World)
	{
		return false;
	}
#if !UE_BUILD_SHIPPING
	const FDebugOverrides& Debug = DebugOverrides();
	if (Debug.StandBy >= 0.0f)
	{
		// The scrub: the switch-off, the card, the rescue clock, the switch-on (with its over-bright frame)
		const float V = Debug.StandBy;
		if (V < 0.25f)
		{
			VitalsFxDrawCrtOff(Canvas, V / 0.25f * VitalsFxCrtOffSeconds);
		}
		else if (V < 0.75f)
		{
			VitalsFxDrawStandBy(Canvas, TextScale, 1.0f, 12.0f, V >= 0.5f);
		}
		else
		{
			VitalsFxDrawCrtOn(Canvas, (V - 0.75f) / 0.25f * (VitalsFxCrtOnSeconds + VitalsFxOverBrightSeconds));
		}
		return true;
	}
#endif
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Own);
	float WoozyAlpha = 0.0f;
	if (Vitals)
	{
		const double Now = VitalsFxServerNow(World);
		const float Since = static_cast<float>(FMath::Max(0.0, Now - Vitals->GetPublicNet().StateStartServerTime));
		if (Vitals->GetVitalState() == EVitalState::BlackedOut)
		{
			if (Since < VitalsFxCrtOffSeconds)
			{
				VitalsFxDrawCrtOff(Canvas, Since);
			}
			else
			{
				float Seconds = 0.0f;
				bool bStopped = false;
				Vitals->GetBlackoutSecondsLeft(Seconds, bStopped);
				VitalsFxDrawStandBy(Canvas, TextScale, 1.0f, Seconds, bStopped);
			}
			return true;
		}
		if (Vitals->GetWakePhase() == ECrewWakePhase::Waking && Since < VitalsFxCrtOnSeconds + VitalsFxOverBrightSeconds)
		{
			VitalsFxDrawCrtOn(Canvas, Since);
		}
		if (const UVitalsFxSubsystem* Fx = UVitalsFxSubsystem::Get(World))
		{
			WoozyAlpha = Fx->GetWoozyAlpha();
		}
	}
#if !UE_BUILD_SHIPPING
	WoozyAlpha = Debug.Woozy >= 0.0f ? Debug.Woozy : WoozyAlpha;
#endif
	if (WoozyAlpha > 0.0f)
	{
		VitalsFxDrawVignette(Canvas, Canvas->ClipY * 0.36f, VitalsFxWoozyAlpha * WoozyAlpha, Ink());
	}
	return false;
}

float TTMVitalsFx::GetWoozyRollDeg(const APlayerController* PC)
{
	using namespace TTMVitalsFxLocal;
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World || IsReducedMotion())
	{
		return 0.0f;
	}
	const UVitalsFxSubsystem* Fx = UVitalsFxSubsystem::Get(World);
	float Alpha = Fx && PC->GetPawn() && Fx->GetWoozyAlpha() > 0.0f && UCrewVitalsComponent::Get(PC->GetPawn()) ? Fx->GetWoozyAlpha() : 0.0f;
#if !UE_BUILD_SHIPPING
	Alpha = DebugOverrides().Woozy >= 0.0f ? DebugOverrides().Woozy : Alpha;
#endif
	return Alpha > 0.0f ? VitalsFxWoozyRollDeg * Alpha * FMath::Sin(2.0f * PI * VitalsFxWoozyRollHz * World->GetRealTimeSeconds()) : 0.0f;
}

float TTMVitalsFx::DrawCondolenceCard(UCanvas* Canvas, float TextScale, float TopY)
{
	using namespace TTMVitalsFxLocal;
	if (!Canvas || !GEngine)
	{
		return TopY;
	}
	const float Px = VitalsFxPx(Canvas);
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	const FString Header(TEXT("With Our Sympathies"));
	const FString Line(TEXT("You are deceased. Gibby is sorry for your loss."));
	const FVector2D HeaderSize = MeasureFxText(Canvas, Small, TextScale * 1.1f, Header);
	const FVector2D LineSize = MeasureFxText(Canvas, Medium, TextScale, Line);
	const float Pad = 14.0f * Px;
	const float Badge = (HeaderSize.Y + LineSize.Y) * 0.55f;
	const FVector2D Size(Pad * 3.0f + Badge * 2.0f + FMath::Max(HeaderSize.X, LineSize.X), Pad * 2.0f + HeaderSize.Y + LineSize.Y + 4.0f * Px);
	const FVector2D Pos((Canvas->ClipX - Size.X) * 0.5f, TopY >= 0.0f ? TopY : Canvas->ClipY * 0.06f);
	if (UTexture2D* Card = LoadHudTexture(TEXT("T_HUD_CondolenceCard")))
	{
		DrawNineSlice(Canvas, Card, Pos, Size, FVector4f(16.0f, 16.0f, 16.0f, 16.0f), Px);
	}
	else
	{
		const float Border = FMath::Max(1.0f, 2.0f * Px);
		DrawFxRect(Canvas, Pos, Size, Ink());
		DrawFxRect(Canvas, Pos + FVector2D(Border, Border), Size - FVector2D(Border, Border) * 2.0f, HullCream());
	}
	DrawGBadge(Canvas, FVector2D(Pos.X + Pad + Badge, Pos.Y + Size.Y * 0.5f), Badge);
	const float TextX = Pos.X + Pad * 2.0f + Badge * 2.0f;
	DrawFxText(Canvas, Small, TextScale * 1.1f, Header, TextX, Pos.Y + Pad, Ink());
	DrawFxText(Canvas, Medium, TextScale, Line, TextX, Pos.Y + Pad + HeaderSize.Y + 4.0f * Px, Ink());
	return Pos.Y + Size.Y;
}

void TTMVitalsFx::DrawCrewLostMemo(UCanvas* Canvas, float TextScale, const FString& WhereLine)
{
	using namespace TTMVitalsFxLocal;
	if (!Canvas || !GEngine)
	{
		return;
	}
	const float Px = VitalsFxPx(Canvas);
	// The world dims to 70 % behind an Ink sheet
	DrawFxRect(Canvas, FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), Ink(0.3f));
	UFont* Big = GEngine->GetLargeFont();
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	const FString Band(TEXT("INTEROFFICE MEMO"));
	const FString Title(TEXT("CREW LOST"));
	const FString Footer(TEXT("Please do not reply to this memo."));
	const float TitleScale = TextScale * 2.4f;
	const FVector2D BandSize = MeasureFxText(Canvas, Medium, TextScale * 1.1f, Band);
	const FVector2D TitleSize = MeasureFxText(Canvas, Big, TitleScale, Title);
	const FVector2D WhereSize = MeasureFxText(Canvas, Medium, TextScale, WhereLine);
	const FVector2D FooterSize = MeasureFxText(Canvas, Small, TextScale, Footer);
	const float Pad = 22.0f * Px;
	UTexture2D* MemoCard = LoadHudTexture(TEXT("T_HUD_MemoCard"));
	// The card's 48 px top margin is its Shuttle Orange band; without the texture the band is drawn
	const float BandH = MemoCard ? 48.0f * Px : BandSize.Y + Pad * 0.9f;
	const float TriSize = TitleSize.Y * 0.7f;
	const float Width = FMath::Max3(TitleSize.X + TriSize * 1.4f, WhereSize.X, BandSize.X + BandH * 1.4f) + Pad * 2.0f;
	const float Height = BandH + Pad + TitleSize.Y + Pad * 0.6f + WhereSize.Y + Pad * 0.9f + FooterSize.Y + Pad * 0.8f;
	const FVector2D Pos((Canvas->ClipX - Width) * 0.5f, (Canvas->ClipY - Height) * 0.45f);
	if (MemoCard)
	{
		DrawNineSlice(Canvas, MemoCard, Pos, FVector2D(Width, Height), FVector4f(16.0f, 48.0f, 16.0f, 16.0f), Px);
	}
	else
	{
		DrawFxRect(Canvas, Pos, FVector2D(Width, Height), HullCream());
		DrawFxRect(Canvas, Pos, FVector2D(Width, BandH), ShuttleOrange());
	}
	// The top band's G badge and INTEROFFICE MEMO
	const float BadgeR = BandH * 0.36f;
	DrawGBadge(Canvas, FVector2D(Pos.X + Pad * 0.6f + BadgeR, Pos.Y + BandH * 0.5f), BadgeR);
	DrawFxText(Canvas, Medium, TextScale * 1.1f, Band, Pos.X + Pad * 0.6f + BadgeR * 2.0f + Pad * 0.5f, Pos.Y + (BandH - BandSize.Y) * 0.5f, HullCream());
	float Y = Pos.Y + BandH + Pad;
	const float TitleX = (Canvas->ClipX - TitleSize.X - TriSize * 1.4f) * 0.5f;
	DrawWarnTriangle(Canvas, FVector2D(TitleX + TriSize * 0.5f, Y + TitleSize.Y * 0.5f), TriSize, HazardRed());
	DrawFxText(Canvas, Big, TitleScale, Title, TitleX + TriSize * 1.4f, Y, Ink());
	Y += TitleSize.Y + Pad * 0.6f;
	DrawFxText(Canvas, Medium, TextScale, WhereLine, (Canvas->ClipX - WhereSize.X) * 0.5f, Y, Ink());
	Y += WhereSize.Y + Pad * 0.9f;
	DrawFxText(Canvas, Small, TextScale, Footer, (Canvas->ClipX - FooterSize.X) * 0.5f, Y, PanelSlate());
}

void TTMVitalsFx::DrawHeckleDiamond(UCanvas* Canvas, const FVector2D& Screen, const FString& Label, float AgeSeconds, float LifeSeconds, float TextScale)
{
	using namespace TTMVitalsFxLocal;
	if (!Canvas || !GEngine)
	{
		return;
	}
	const float Px = VitalsFxPx(Canvas);
	// Pops in at 130 %, settles in 0.15 s; bobs 4 px at 2 Hz; fades in the last 0.3 s
	const float Pop = AgeSeconds < 0.15f ? FMath::Lerp(1.3f, 1.0f, FMath::Clamp(AgeSeconds / 0.15f, 0.0f, 1.0f)) : 1.0f;
	const float Bob = IsReducedMotion() ? 0.0f : 4.0f * Px * FMath::Sin(2.0f * PI * 2.0f * AgeSeconds);
	const float Left = LifeSeconds - AgeSeconds;
	const float Alpha = LifeSeconds > 0.0f && Left < 0.3f ? FMath::Clamp(Left / 0.3f, 0.0f, 1.0f) : 1.0f;
	const float Size = 40.0f * Px * Pop;
	const FVector2D Centre(Screen.X, Screen.Y - Size * 0.8f + Bob);
	if (UTexture2D* Diamond = LoadHudTexture(TEXT("T_HUD_HeckleDiamond")); Diamond && Diamond->GetResource())
	{
		FCanvasTileItem Tile(Centre - FVector2D(Size, Size) * 0.5f, Diamond->GetResource(), FVector2D(Size, Size), VitalsFxWhite(Alpha));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}
	else
	{
		FCanvasNGonItem Gon(Centre, FVector2D(Size * 0.5f, Size * 0.5f), 4, SignalBlue(Alpha));
		Gon.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Gon);
		const float W = FMath::Max(2.0f, Size * 0.1f);
		DrawFxRect(Canvas, FVector2D(Centre.X - W * 0.5f, Centre.Y - Size * 0.24f), FVector2D(W, Size * 0.3f), Ink(Alpha));
		DrawFxRect(Canvas, FVector2D(Centre.X - W * 0.5f, Centre.Y + Size * 0.12f), FVector2D(W, W), Ink(Alpha));
	}
	if (!Label.IsEmpty())
	{
		UFont* Font = GEngine->GetMediumFont();
		const FVector2D LabelSize = MeasureFxText(Canvas, Font, TextScale, Label);
		const float PadX = 8.0f * Px;
		const FVector2D PillPos(Screen.X - LabelSize.X * 0.5f - PadX, Centre.Y + Size * 0.6f);
		DrawFxRect(Canvas, PillPos, FVector2D(LabelSize.X + PadX * 2.0f, LabelSize.Y + 4.0f * Px), Ink(0.75f * Alpha));
		DrawFxText(Canvas, Font, TextScale, Label, PillPos.X + PadX, PillPos.Y + 2.0f * Px, VitalsFxWhite(Alpha));
	}
}

// =====================================================================================================================
// UVitalsFxSubsystem

UVitalsFxSubsystem* UVitalsFxSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UVitalsFxSubsystem>() : nullptr;
}

bool UVitalsFxSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UVitalsFxSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVitalsFxSubsystem, STATGROUP_Tickables);
}

void UVitalsFxSubsystem::Deinitialize()
{
	for (FPawnFx& Fx : Tracked)
	{
		ClearPawnFx(Fx);
	}
	Tracked.Reset();
	SetBlackoutMix(false);
	for (UAudioComponent* Audio : { BreathAudio.Get(), ChatterAudio.Get(), SuitBreathAudio.Get() })
	{
		if (Audio)
		{
			Audio->Stop();
		}
	}
	BreathAudio = nullptr;
	ChatterAudio = nullptr;
	SuitBreathAudio = nullptr;
	Super::Deinitialize();
}

float UVitalsFxSubsystem::GetHeartPulse() const
{
	const UWorld* World = GetWorld();
	if (!World || OwnBpm <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Exp(-static_cast<float>(World->GetTimeSeconds() - LastOwnBeat) / 0.18f);
}

void UVitalsFxSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !World->HasBegunPlay())
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now >= NextRefreshTime)
	{
		NextRefreshTime = Now + 0.5;
		RefreshTracked();
	}
	APlayerController* LocalPC = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
	ACharacter* LocalPawn = LocalPC ? Cast<ACharacter>(LocalPC->GetPawn()) : nullptr;
	FVector Listener = FVector(TNumericLimits<float>::Max());
	if (LocalPC)
	{
		FRotator ViewRotation;
		LocalPC->GetPlayerViewPoint(Listener, ViewRotation);
	}
	for (int32 Index = Tracked.Num() - 1; Index >= 0; --Index)
	{
		if (!Tracked[Index].Pawn.IsValid())
		{
			ClearPawnFx(Tracked[Index]);
			Tracked.RemoveAtSwap(Index);
			continue;
		}
		StepPawn(Tracked[Index], LocalPawn, Listener, Now, DeltaTime);
	}
	StepOwner(LocalPawn, Now, DeltaTime);
	StepCrewLost();
	if (PADueTime >= 0.0 && Now >= PADueTime)
	{
		PADueTime = -1.0;
		if (UShipPASubsystem* PA = UShipPASubsystem::Get(World))
		{
			PA->Announce(LOCTEXT("SpeakerGibby", "GIBBY (PA)"), LOCTEXT("PADeath", "Gopher Spacelines regrets to announce a sudden vacancy in the crew."),
				TTMVitalsFxLocal::VitalsFxSound(TEXT("SFX_PAChime")), TTMVitalsFxLocal::VitalsFxPASeconds);
		}
	}
}

void UVitalsFxSubsystem::RefreshTracked()
{
	UWorld* World = GetWorld();
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* Character = *It;
		const UCrewVitalsComponent* Vitals = IsValid(Character) ? UCrewVitalsComponent::Get(Character) : nullptr;
		if (!Vitals || Tracked.ContainsByPredicate([Character](const FPawnFx& Fx) { return Fx.Pawn.Get() == Character; }))
		{
			continue;
		}
		// The first read: the state as it is, no one-shots for it
		FPawnFx& Fx = Tracked.AddDefaulted_GetRef();
		Fx.Pawn = Character;
		Fx.State = Vitals->GetVitalState();
		Fx.Phase = Vitals->GetWakePhase();
	}
}

void UVitalsFxSubsystem::StepPawn(FPawnFx& Fx, ACharacter* LocalPawn, const FVector& ListenerLocation, double Now, float DeltaTime)
{
	using namespace TTMVitalsFxLocal;
	ACharacter* Pawn = Fx.Pawn.Get();
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Pawn);
	if (!Vitals)
	{
		return;
	}
	const bool bLocal = Pawn == LocalPawn;
	const EVitalState OldState = Fx.State;
	const ECrewWakePhase OldPhase = Fx.Phase;
	Fx.State = Vitals->GetVitalState();
	Fx.Phase = Vitals->GetWakePhase();
	if (Fx.State != OldState || Fx.Phase != OldPhase)
	{
		OnStateEdge(Fx, OldState, OldPhase, bLocal);
	}
	const bool bCarriedHere = LocalPawn && TTMCrewBody::GetCrewCarrier(Pawn) == LocalPawn;
	UpdateHalo(Fx, Fx.State == EVitalState::Dead, bCarriedHere, Now);
	UpdateStars(Fx, Fx.State != EVitalState::Dead && !bCarriedHere && (Fx.State == EVitalState::BlackedOut || Fx.Phase != ECrewWakePhase::None), bLocal, Now);

	// Others' heartbeat: near (300 cm) only, at a fixed rate by state (the values are owner-only)
	const bool bBeating = !bLocal && (Fx.State == EVitalState::Low || Fx.State == EVitalState::BlackedOut);
	const FVector Body = TTMVitalsView::GetCrewBodyPoint(Pawn);
	if (bBeating && FVector::DistSquared(Body, ListenerLocation) <= FMath::Square(VitalsFxHeartbeatHearCm))
	{
		if (Now >= Fx.NextRemoteBeat)
		{
			PlayWorldSound(VitalsFxSound(TEXT("SFX_HeartbeatLubDub")), Body, GetHeartbeatAttenuation());
			Fx.NextRemoteBeat = Now + 60.0 / (Fx.State == EVitalState::Low ? 90.0 : 50.0);
		}
	}
}

void UVitalsFxSubsystem::OnStateEdge(FPawnFx& Fx, EVitalState OldState, ECrewWakePhase OldPhase, bool bLocal)
{
	using namespace TTMVitalsFxLocal;
	ACharacter* Pawn = Fx.Pawn.Get();
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Pawn);
	UWorld* World = GetWorld();
	if (!Vitals || !World)
	{
		return;
	}
	// A late joiner's first replicated values can arrive after the first read: an old edge plays nothing
	const bool bFresh = VitalsFxServerNow(World) - Vitals->GetPublicNet().StateStartServerTime < VitalsFxFreshEdgeSeconds;
	const FVector Body = TTMVitalsView::GetCrewBodyPoint(Pawn);
	FCrewVitalsView View;
	const bool bSuited = bLocal && Vitals->GetView(View) && View.bSuited;
	if (Fx.State == EVitalState::BlackedOut && OldState != EVitalState::BlackedOut)
	{
		// BlackoutBegin: the TV goes off (the owner); the muffle on
		if (bLocal && bFresh)
		{
			PlayOwnerSound(VitalsFxSound(TEXT("SFX_BlackoutDown")), bSuited);
		}
		if (bLocal)
		{
			SetBlackoutMix(true);
		}
		UE_LOG(LogVitals, Verbose, TEXT("[VitalsFx] %s: blackout begins."), *UCrewVitalsComponent::GetCrewNameFor(Pawn));
	}
	else if (OldState == EVitalState::BlackedOut && Fx.State != EVitalState::Dead && Fx.Phase == ECrewWakePhase::Waking && bFresh)
	{
		// WakeBegin: the TV comes on (owner 2D, others 3D)
		if (bLocal)
		{
			PlayOwnerSound(VitalsFxSound(TEXT("SFX_WakeUp")), bSuited);
		}
		else
		{
			PlayWorldSound(VitalsFxSound(TEXT("SFX_WakeUp")), Body);
		}
	}
	if (Fx.State == EVitalState::Dead && OldState != EVitalState::Dead && bFresh)
	{
		// Died: the sting (owner 2D, others within 10 m), the halo's chime, Gibby's PA once the sting ends
		USoundBase* Sting = VitalsFxSound(TEXT("SFX_DeathSting"));
		APlayerController* LocalPC = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
		FVector Listener = Body;
		if (LocalPC)
		{
			FRotator ViewRotation;
			LocalPC->GetPlayerViewPoint(Listener, ViewRotation);
		}
		if (bLocal)
		{
			PlayOwnerSound(Sting, bSuited);
		}
		else if (FVector::DistSquared(Listener, Body) <= FMath::Square(VitalsFxDeathStingHearCm))
		{
			PlayWorldSound(Sting, Body);
		}
		PlayWorldSound(VitalsFxSound(TEXT("SFX_HaloChime")), Body + FVector::UpVector * VitalsFxHaloAboveHeadCm);
		const float StingSeconds = Sting && Sting->GetDuration() > 0.1f && Sting->GetDuration() < 10.0f ? Sting->GetDuration() : VitalsFxDeathStingDefaultSeconds;
		PADueTime = World->GetTimeSeconds() + StingSeconds;
	}
	if (bLocal && Fx.State != EVitalState::BlackedOut)
	{
		SetBlackoutMix(false);
	}
}

USoundAttenuation* UVitalsFxSubsystem::GetHeartbeatAttenuation()
{
	if (USoundAttenuation* Asset = Cast<USoundAttenuation>(TTMVitalsFx::LoadAudioAsset(TEXT("ATT_SFX_Heartbeat"))))
	{
		return Asset;
	}
	if (!MadeHeartbeatAttenuation)
	{
		MadeHeartbeatAttenuation = NewObject<USoundAttenuation>(this, TEXT("VitalsFxHeartbeatFalloff"));
		FSoundAttenuationSettings& Settings = MadeHeartbeatAttenuation->Attenuation;
		Settings.bAttenuate = true;
		Settings.bSpatialize = true;
		Settings.AttenuationShape = EAttenuationShape::Sphere;
		Settings.AttenuationShapeExtents = FVector::ZeroVector;
		Settings.FalloffDistance = TTMVitalsFxLocal::VitalsFxHeartbeatHearCm;
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
	}
	return MadeHeartbeatAttenuation;
}

void UVitalsFxSubsystem::StepOwner(ACharacter* LocalPawn, double Now, float DeltaTime)
{
	using namespace TTMVitalsFxLocal;
	if (OwnerPawn.Get() != LocalPawn)
	{
		OwnerPawn = LocalPawn;
		LastOwnHealth = -1.0f;
		HitFlash = 0.0f;
		NextOwnBeat = 0.0;
		SetBlackoutMix(false);
	}
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(LocalPawn);
	FCrewVitalsView View;
	const bool bView = Vitals && Vitals->GetView(View);
	const EVitalState State = Vitals ? Vitals->GetVitalState() : EVitalState::Fine;
	const bool bAwake = bView && State != EVitalState::BlackedOut && State != EVitalState::Dead;

	// The hit flash: a sudden Health drop (a drain is slow)
	if (bView)
	{
		if (LastOwnHealth >= 0.0f && View.Health < LastOwnHealth - VitalsFxHitDropAbove && State != EVitalState::Dead)
		{
			HitFlash = VitalsFxHitFlashAlpha;
		}
		LastOwnHealth = View.Health;
	}
	HitFlash = FMath::Max(0.0f, HitFlash - DeltaTime * VitalsFxHitFlashAlpha / VitalsFxHitFlashSeconds);

	// Woozy: in fast, out over 0.5 s
	const bool bWoozy = Vitals && !Vitals->IsDown() && Vitals->GetWakePhase() == ECrewWakePhase::Woozy;
	WoozyAlpha = bWoozy ? FMath::Min(1.0f, WoozyAlpha + DeltaTime / VitalsFxWoozyInSeconds)
		: FMath::Max(0.0f, WoozyAlpha - DeltaTime / VitalsFxWoozyOutSeconds);

	// The loops: the breath (PickBreathLoops), chatter (Warmth under 30, louder with t)
	const UOutsideStateComponent* OwnOutside = UOutsideStateComponent::Get(LocalPawn);
	bool bBreath = false;
	bool bSuitBreath = false;
	PickBreathLoops(View, bAwake, OwnOutside && OwnOutside->IsOutside(), Vitals ? Vitals->Tuning.LowTankBelowPercent : 25.0f, bBreath, bSuitBreath);
	bBreathLoopWanted = bBreath;
	bSuitBreathWanted = bSuitBreath;
	SetOwnerLoop(BreathAudio, TEXT("SFX_BreathLoop"), bBreath, View.bSuited, 1.0f, bAwake && View.Air < VitalsFxEdgeStartBelow ? 1.4f : 1.0f);
	SetOwnerLoop(SuitBreathAudio, TEXT("SFX_SuitBreath"), bSuitBreath, false, VitalsFxSuitBreathVolume, 1.0f);
	const float ColdT = bAwake ? VitalsFxEdgeT(View.Warmth) : 0.0f;
	SetOwnerLoop(ChatterAudio, TEXT("SFX_ColdChatter"), ColdT > 0.0f, View.bSuited, FMath::Lerp(0.3f, 1.0f, ColdT), 1.0f);

	// The heartbeat: 80 bpm under 30, 110 at 10; through a blackout 70 falling to 40 as the clock runs out; none dead
	float Bpm = 0.0f;
	if (Vitals && State == EVitalState::BlackedOut)
	{
		float Seconds = 0.0f;
		bool bStopped = false;
		Vitals->GetBlackoutSecondsLeft(Seconds, bStopped);
		Bpm = FMath::Lerp(40.0f, 70.0f, FMath::Clamp(Seconds / FMath::Max(Vitals->Tuning.BlackoutSeconds, 1.0f), 0.0f, 1.0f));
	}
	else if (bAwake)
	{
		const float Lowest = FMath::Min3(View.Air, View.Warmth, View.Health);
		if (Lowest < VitalsFxEdgeStartBelow)
		{
			Bpm = FMath::Lerp(80.0f, 110.0f, FMath::Clamp((VitalsFxEdgeStartBelow - Lowest) / 20.0f, 0.0f, 1.0f));
		}
	}
	OwnBpm = Bpm;
	if (Bpm > 0.0f)
	{
		if (Now >= NextOwnBeat)
		{
			PlayOwnerSound(VitalsFxSound(TEXT("SFX_HeartbeatLubDub")), bView && View.bSuited);
			LastOwnBeat = Now;
			NextOwnBeat = Now + 60.0 / Bpm;
		}
	}
	else
	{
		NextOwnBeat = 0.0;
	}
	if (State != EVitalState::BlackedOut)
	{
		SetBlackoutMix(false);
	}
}

void UVitalsFxSubsystem::StepCrewLost()
{
	using namespace TTMVitalsFxLocal;
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		return;
	}
	const bool bLost = Director->IsCrewLost();
	if (!bCrewLostKnown)
	{
		bCrewLostKnown = true;
		bCrewLostSeen = bLost;
		return;
	}
	if (bLost && !bCrewLostSeen && VitalsFxServerNow(GetWorld()) - Director->GetPhaseState().CrewLostServerTime < VitalsFxFreshEdgeSeconds)
	{
		// CrewLostBegin: the airline jingle that goes flat (2D, everyone)
		if (USoundBase* Sting = VitalsFxSound(TEXT("SFX_CrewLostSting")))
		{
			UGameplayStatics::PlaySound2D(this, Sting);
		}
	}
	bCrewLostSeen = bLost;
}

void UVitalsFxSubsystem::UpdateHalo(FPawnFx& Fx, bool bShow, bool bHideHere, double Now)
{
	using namespace TTMVitalsFxLocal;
	ACharacter* Pawn = Fx.Pawn.Get();
	UStaticMeshComponent* Halo = Fx.Halo.Get();
	if (!bShow || !Pawn)
	{
		if (Halo && Halo->IsVisible())
		{
			Halo->SetVisibility(false);
		}
		return;
	}
	if (!Halo)
	{
		UStaticMesh* Kit = TTMEva::LoadEvaArt(TEXT("SM_Body_Halo"));
		UStaticMesh* Mesh = Kit ? Kit : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (!Mesh)
		{
			return;
		}
		Halo = NewObject<UStaticMeshComponent>(Pawn, MakeUniqueObjectName(Pawn, UStaticMeshComponent::StaticClass(), TEXT("VitalsHalo")));
		Halo->SetStaticMesh(Mesh);
		Halo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Halo->SetGenerateOverlapEvents(false);
		Halo->SetCanEverAffectNavigation(false);
		Halo->SetCastShadow(false);
		Halo->SetUsingAbsoluteLocation(true);
		Halo->SetUsingAbsoluteRotation(true);
		Halo->SetUsingAbsoluteScale(true);
		// The placeholder: a thin disc 28 cm across (the engine cylinder is 100 x 100 cm)
		Halo->SetWorldScale3D(Kit ? FVector::OneVector : FVector(0.28f, 0.28f, 0.015f));
		Halo->SetupAttachment(Pawn->GetRootComponent());
		Halo->RegisterComponent();
		Fx.Halo = Halo;
		Fx.bHaloIsKit = Kit != nullptr;
	}
	// In world space above the head bone (a flopping head doesn't swing it), tilted, bobbing
	const USkeletalMeshComponent* Body = Pawn->GetMesh();
	const UCharacterMovementComponent* Move = Pawn->GetCharacterMovement();
	const FVector Gravity = Move ? Move->GetGravityDirection() : FVector::DownVector;
	const FVector Up = Gravity.IsNearlyZero() ? FVector::UpVector : -Gravity.GetSafeNormal();
	FVector Head = Body && Body->GetBoneIndex(VitalsFxHeadBone) != INDEX_NONE ? Body->GetBoneLocation(VitalsFxHeadBone)
		: Pawn->GetActorLocation() + Up * (Pawn->GetCapsuleComponent() ? Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f);
	// Over the head, at the height (along up) of the highest of the head, the neck and the upper spine: a slumped body
	// face-down has its back above its head
	if (Body)
	{
		float Highest = Head | Up;
		for (const FName& Bone : VitalsFxHaloBones)
		{
			if (Body->GetBoneIndex(Bone) != INDEX_NONE)
			{
				Highest = FMath::Max(Highest, static_cast<float>(Body->GetBoneLocation(Bone) | Up));
			}
		}
		Head += Up * (Highest - static_cast<float>(Head | Up));
	}
	const float Bob = VitalsFxHaloBobCm * FMath::Sin(2.0f * PI * VitalsFxHaloBobHz * static_cast<float>(Now));
	const FQuat Base = FRotationMatrix::MakeFromZX(Up, Pawn->GetActorForwardVector()).ToQuat();
	const FQuat Tilt(FVector::RightVector, FMath::DegreesToRadians(VitalsFxHaloTiltDeg));
	Halo->SetWorldLocationAndRotation(Head + Up * (VitalsFxHaloAboveHeadCm + Bob), Base * Tilt);
	Halo->SetVisibility(!bHideHere);
}

void UVitalsFxSubsystem::UpdateStars(FPawnFx& Fx, bool bShow, bool bLocal, double Now)
{
	using namespace TTMVitalsFxLocal;
	ACharacter* Pawn = Fx.Pawn.Get();
	if (!bShow || !Pawn)
	{
		if (UNiagaraComponent* System = Fx.StarsFx.Get(); System && System->IsActive())
		{
			System->DeactivateImmediate();
		}
		for (const TWeakObjectPtr<UStaticMeshComponent>& Star : Fx.Stars)
		{
			if (Star.IsValid() && Star->IsVisible())
			{
				Star->SetVisibility(false);
			}
		}
		return;
	}
	const USkeletalMeshComponent* Body = Pawn->GetMesh();
	const UCharacterMovementComponent* Move = Pawn->GetCharacterMovement();
	const FVector Gravity = Move ? Move->GetGravityDirection() : FVector::DownVector;
	const FVector Up = Gravity.IsNearlyZero() ? FVector::UpVector : -Gravity.GetSafeNormal();
	const FVector Head = Body && Body->GetBoneIndex(VitalsFxHeadBone) != INDEX_NONE ? Body->GetBoneLocation(VitalsFxHeadBone)
		: Pawn->GetActorLocation() + Up * (Pawn->GetCapsuleComponent() ? Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f);
	const FVector Above = Head + Up * VitalsFxStarsAboveHeadCm;

	// NS_DizzyStars when imported (it orbits by itself), else three meshes orbited here
	if (!Fx.StarsFx.IsValid() && Fx.Stars.Num() == 0)
	{
		UNiagaraSystem* System = Cast<UNiagaraSystem>(VitalsFxFind(TEXT("NS_DizzyStars"), { TEXT("/Game/Art/FirstPlayable/FX") }));
		if (System)
		{
			UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Pawn->GetRootComponent(), NAME_None, FVector::ZeroVector,
				FRotator::ZeroRotator, FVector::OneVector, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false, ENCPoolMethod::None, /*bAutoActivate*/ false,
				/*bPreCullCheck*/ false);
			if (Comp)
			{
				Comp->SetUsingAbsoluteLocation(true);
				Comp->SetUsingAbsoluteRotation(true);
				Comp->SetOwnerNoSee(bLocal);
				Fx.StarsFx = Comp;
			}
		}
		if (!Fx.StarsFx.IsValid())
		{
			UStaticMesh* Kit = TTMEva::LoadEvaArt(TEXT("SM_FX_DizzyStar"));
			UStaticMesh* Mesh = Kit ? Kit : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
			for (int32 Index = 0; Mesh && Index < VitalsFxStarCount; ++Index)
			{
				UStaticMeshComponent* Star = NewObject<UStaticMeshComponent>(Pawn, MakeUniqueObjectName(Pawn, UStaticMeshComponent::StaticClass(), TEXT("VitalsStar")));
				Star->SetStaticMesh(Mesh);
				Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Star->SetGenerateOverlapEvents(false);
				Star->SetCanEverAffectNavigation(false);
				Star->SetCastShadow(false);
				Star->SetUsingAbsoluteLocation(true);
				Star->SetUsingAbsoluteRotation(true);
				Star->SetUsingAbsoluteScale(true);
				Star->SetWorldScale3D(Kit ? FVector::OneVector : FVector(0.07f));
				Star->SetOwnerNoSee(bLocal);
				Star->SetupAttachment(Pawn->GetRootComponent());
				Star->RegisterComponent();
				Fx.Stars.Add(Star);
			}
		}
	}
	if (UNiagaraComponent* System = Fx.StarsFx.Get())
	{
		System->SetWorldLocationAndRotation(Above, FRotationMatrix::MakeFromZ(Up).ToQuat());
		if (!System->IsActive())
		{
			System->Activate(true);
		}
		return;
	}
	const FVector Forward = FVector::VectorPlaneProject(Pawn->GetActorForwardVector(), Up).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(Up, Forward);
	for (int32 Index = 0; Index < Fx.Stars.Num(); ++Index)
	{
		UStaticMeshComponent* Star = Fx.Stars[Index].Get();
		if (!Star)
		{
			continue;
		}
		const float Phase = static_cast<float>(Index) / FMath::Max(1, Fx.Stars.Num());
		const float Angle = 2.0f * PI * (VitalsFxStarsRevPerSecond * static_cast<float>(FMath::Fmod(Now, 1000.0)) + Phase);
		const float Bob = VitalsFxStarsBobCm * FMath::Sin(2.0f * PI * (static_cast<float>(FMath::Fmod(Now, 1000.0)) + Phase));
		const FVector Where = Above + (Forward * FMath::Cos(Angle) + Right * FMath::Sin(Angle)) * VitalsFxStarsRadiusCm + Up * Bob;
		Star->SetWorldLocationAndRotation(Where, FRotationMatrix::MakeFromZX(Up, Forward).ToQuat() * FQuat(FVector::UpVector, Angle * 2.0f));
		if (!Star->IsVisible())
		{
			Star->SetVisibility(true);
		}
	}
}

void UVitalsFxSubsystem::ClearPawnFx(FPawnFx& Fx)
{
	if (UStaticMeshComponent* Halo = Fx.Halo.Get())
	{
		Halo->DestroyComponent();
	}
	if (UNiagaraComponent* System = Fx.StarsFx.Get())
	{
		System->DestroyComponent();
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Star : Fx.Stars)
	{
		if (Star.IsValid())
		{
			Star->DestroyComponent();
		}
	}
	Fx.Halo.Reset();
	Fx.StarsFx.Reset();
	Fx.Stars.Reset();
}

void UVitalsFxSubsystem::SetBlackoutMix(bool bOn)
{
	UWorld* World = GetWorld();
	if (bOn == bMixPushed || !World)
	{
		return;
	}
	if (bOn)
	{
		// Should (brief section 6): every other sound muffled to 800 Hz at -8 dB for the owner
		if (USoundMix* Mix = Cast<USoundMix>(TTMVitalsFx::LoadAudioAsset(TEXT("SMX_Blackout"))))
		{
			UGameplayStatics::PushSoundMixModifier(World, Mix);
			PushedMix = Mix;
			bMixPushed = true;
		}
		return;
	}
	if (PushedMix)
	{
		UGameplayStatics::PopSoundMixModifier(World, PushedMix);
	}
	PushedMix = nullptr;
	bMixPushed = false;
}

void UVitalsFxSubsystem::PlayOwnerSound(USoundBase* Sound, bool bSuited, float Volume, float Pitch)
{
	if (!Sound)
	{
		return;
	}
	UAudioComponent* Audio = UGameplayStatics::CreateSound2D(this, Sound, TTMVitalsFxLocal::VitalsFxOwnerVolume * Volume, Pitch, 0.0f, nullptr, false,
		/*bAutoDestroy*/ true);
	if (!Audio)
	{
		return;
	}
	if (bSuited)
	{
		// Through the helmet: the component's own fields, set before Play (the setters only reach a playing sound)
		Audio->bEnableLowPassFilter = true;
		Audio->LowPassFilterFrequency = TTMVitalsFxLocal::VitalsFxSuitLowPassHz;
	}
	Audio->Play();
}

void UVitalsFxSubsystem::PlayWorldSound(USoundBase* Sound, const FVector& Where, USoundAttenuation* Attenuation)
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, FRotator::ZeroRotator, 1.0f, 1.0f, 0.0f, Attenuation);
	}
}

void UVitalsFxSubsystem::SetOwnerLoop(TObjectPtr<UAudioComponent>& Slot, const TCHAR* SoundName, bool bOn, bool bSuited, float Volume, float Pitch)
{
	if (!bOn)
	{
		if (Slot && Slot->IsPlaying())
		{
			Slot->Stop();
		}
		return;
	}
	if (!Slot)
	{
		USoundBase* Sound = TTMVitalsFxLocal::VitalsFxSound(SoundName);
		if (!Sound)
		{
			return;
		}
		Slot = UGameplayStatics::CreateSound2D(this, Sound, TTMVitalsFxLocal::VitalsFxOwnerVolume * Volume, Pitch, 0.0f, nullptr, false,
			/*bAutoDestroy*/ false);
		if (!Slot)
		{
			return;
		}
	}
	Slot->bEnableLowPassFilter = bSuited;
	Slot->LowPassFilterFrequency = TTMVitalsFxLocal::VitalsFxSuitLowPassHz;
	if (!Slot->IsPlaying())
	{
		// A wave not set to loop ends: start it again (so either import works)
		Slot->SetVolumeMultiplier(TTMVitalsFxLocal::VitalsFxOwnerVolume * Volume);
		Slot->SetPitchMultiplier(Pitch);
		Slot->Play();
		return;
	}
	Slot->SetVolumeMultiplier(TTMVitalsFxLocal::VitalsFxOwnerVolume * Volume);
	Slot->SetPitchMultiplier(Pitch);
	Slot->SetLowPassFilterEnabled(bSuited);
	Slot->SetLowPassFilterFrequency(TTMVitalsFxLocal::VitalsFxSuitLowPassHz);
}

void UVitalsFxSubsystem::PickBreathLoops(const FCrewVitalsView& View, bool bAwake, bool bOutside, float LowTankBelowPercent, bool& bOutBreath,
	bool& bOutSuitBreath)
{
	// The strained breath (V5): Air under 30, or breathing off the tank in bad air. Outside in the suit, the tank always
	// feeds in vacuum, so there it waits until the tank runs low (under LowTankBelowPercent, the HUD's low-tank line),
	// whatever the tank rate (an empty tank reads rate 0, not draining); until then the calm suit breath plays
	// (switch-on S2). Never both. Inside, the V5 rule stands.
	const bool bOutsideSuited = bOutside && View.bSuited;
	const bool bOnTank = View.bSuited && View.Reading.IsBad() && View.TankRate < 0.0f;
	const bool bShortOfAir = View.Air < TTMVitalsFxLocal::VitalsFxEdgeStartBelow;
	const bool bOutsideTankLow = bOutsideSuited && View.SuitTank < LowTankBelowPercent;
	bOutBreath = bAwake && (bShortOfAir || bOutsideTankLow || (bOnTank && !bOutsideSuited));
	bOutSuitBreath = bAwake && !bOutBreath && bOutsideSuited;
}

FString UVitalsFxSubsystem::DescribeState() const
{
	int32 Halos = 0;
	int32 Stars = 0;
	for (const FPawnFx& Fx : Tracked)
	{
		Halos += Fx.Halo.IsValid() && Fx.Halo->IsVisible() ? 1 : 0;
		Stars += (Fx.StarsFx.IsValid() && Fx.StarsFx->IsActive()) || (Fx.Stars.Num() > 0 && Fx.Stars[0].IsValid() && Fx.Stars[0]->IsVisible()) ? 1 : 0;
	}
	return FString::Printf(TEXT("VitalsFx: tracked %d | halos %d | stars %d | mix %s | beat %.0f bpm | woozy %.2f | hit %.2f | reduced motion %s")
		TEXT(" | breath %s | suit breath %s"),
		Tracked.Num(), Halos, Stars, bMixPushed ? TEXT("on") : TEXT("off"), OwnBpm, WoozyAlpha, HitFlash,
		TTMVitalsFx::IsReducedMotion() ? TEXT("on") : TEXT("off"), bBreathLoopWanted ? TEXT("on") : TEXT("off"), bSuitBreathWanted ? TEXT("on") : TEXT("off"));
}

#undef LOCTEXT_NAMESPACE
