// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/RadarScopeComponent.h"
#include "Flight/RadarRangeKnob.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipPASubsystem.h"
#include "Damage/ShipDamageComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectIterator.h"

#define LOCTEXT_NAMESPACE "RadarScope"

namespace TTMRadarScopeLocal
{
	const FName ScopeParamRT(TEXT("ScopeRT"));
	const FName ScopeParamSweepAngle(TEXT("SweepAngle"));
	const FName ScopeParamSweepCentre(TEXT("SweepCentre"));
	const FName ScopeParamStatic(TEXT("Static"));
	const FName ScopeParamPower(TEXT("Power"));
	const FName ScopeParamBrightness(TEXT("Brightness"));

	/** /Game/Audio is in DirectoriesToAlwaysCook. */
	FString ScopeSfxPath(const TCHAR* Name)
	{
		return FString::Printf(TEXT("/Game/Audio/SFX/%s.%s"), Name, Name);
	}

	/** A soft asset that may not be imported yet: null (and no warning) until it is. */
	template <typename T>
	T* ScopeLoadIfPresent(const TSoftObjectPtr<T>& Asset)
	{
		if (Asset.IsNull())
		{
			return nullptr;
		}
		if (T* Loaded = Asset.Get())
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

	/** Opaque by default: the canvas has no max blend, so DrawPicture draws the R marks dimmest first and each one
	 *  overwrites what is under it, which leaves the brightest mark on top (a max per pixel; Review 1, item 8). The
	 *  brackets (G only) are additive so they never erase a blip's R. */
	void ScopeDrawRect(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, ESimpleElementBlendMode Blend = SE_BLEND_Opaque)
	{
		FCanvasTileItem Tile(Pos, Size, Color);
		Tile.BlendMode = Blend;
		Canvas->DrawItem(Tile);
	}

	void ScopeDrawDisc(UCanvas* Canvas, const FVector2D& Centre, float Radius, const FLinearColor& Color)
	{
		FCanvasNGonItem Disc(Centre, FVector2D(Radius, Radius), 14, Color);
		Disc.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Disc);
	}

	FCanvasUVTri ScopeTri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
	{
		FCanvasUVTri Tri;
		Tri.V0_Pos = A;
		Tri.V1_Pos = B;
		Tri.V2_Pos = C;
		Tri.V0_Color = Color;
		Tri.V1_Color = Color;
		Tri.V2_Color = Color;
		return Tri;
	}

	/** A hollow ring (junk): a strip of triangles between two circles. */
	void ScopeDrawRing(UCanvas* Canvas, const FVector2D& Centre, float OuterRadius, float Stroke, const FLinearColor& Color)
	{
		constexpr int32 Sides = 16;
		const float Inner = FMath::Max(OuterRadius - Stroke, 0.0f);
		TArray<FCanvasUVTri> Tris;
		Tris.Reserve(Sides * 2);
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			const float A0 = 2.0f * PI * Side / Sides;
			const float A1 = 2.0f * PI * (Side + 1) / Sides;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0));
			const FVector2D D1(FMath::Cos(A1), FMath::Sin(A1));
			Tris.Add(ScopeTri(Centre + D0 * OuterRadius, Centre + D1 * OuterRadius, Centre + D0 * Inner, Color));
			Tris.Add(ScopeTri(Centre + D1 * OuterRadius, Centre + D1 * Inner, Centre + D0 * Inner, Color));
		}
		Canvas->K2_DrawTriangle(nullptr, Tris);
	}

	/** Four corner brackets around Centre (Size across), arms Arm long, 2 px thick. */
	void ScopeDrawBrackets(UCanvas* Canvas, const FVector2D& Centre, float Size, const FLinearColor& Color)
	{
		const float Half = Size * 0.5f;
		const float Arm = FMath::Max(Size * 0.3f, 3.0f);
		constexpr float Thick = 2.0f;
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const float SX = (Corner & 1) ? 1.0f : -1.0f;
			const float SY = (Corner & 2) ? 1.0f : -1.0f;
			const FVector2D Tip(Centre.X + SX * Half, Centre.Y + SY * Half);
			// Horizontal arm, then the vertical one (without the shared corner pixel twice)
			ScopeDrawRect(Canvas, FVector2D(SX > 0.0f ? Tip.X - Arm : Tip.X, SY > 0.0f ? Tip.Y - Thick : Tip.Y), FVector2D(Arm, Thick), Color, SE_BLEND_Additive);
			ScopeDrawRect(Canvas, FVector2D(SX > 0.0f ? Tip.X - Thick : Tip.X, SY > 0.0f ? Tip.Y - Arm : Tip.Y + Thick),
				FVector2D(Thick, Arm - Thick), Color, SE_BLEND_Additive);
		}
	}

	/** Stable 0..1 roll per rock and sweep turn (Dented skips the same blips on every machine). */
	float ScopeHashRoll(int32 RockIndex, int64 Turn)
	{
		const uint32 Hash = HashCombine(GetTypeHash(RockIndex), GetTypeHash(Turn));
		return static_cast<float>(Hash % 10007u) / 10007.0f;
	}
}

URadarScopeComponent::URadarScopeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(false);

	using namespace TTMRadarScopeLocal;
	ScopeMaterialAsset = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/Materials/M_RadarScope.M_RadarScope")));
	KlaxonSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(ScopeSfxPath(TEXT("SFX_RockKlaxon"))));
	CautionSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(ScopeSfxPath(TEXT("SFX_RockCaution"))));
	PingSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(ScopeSfxPath(TEXT("SFX_ScopePing"))));
	StaticSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(ScopeSfxPath(TEXT("SFX_ScopeStatic"))));
	PAChimeSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(ScopeSfxPath(TEXT("SFX_PAChime"))));

	FieldPASpeaker = LOCTEXT("FieldPASpeaker", "GIBBY (PA)");
	FieldPALine = LOCTEXT("FieldPALine", "Folks, Gibby here! We're now passing through a scenic asteroid area. Keep those seat belts snug, elbows in, and enjoy the view!");
	MaidenPALine = LOCTEXT("MaidenPALine", "Clear skies on your maiden run, folks!");
}

bool URadarScopeComponent::IsDrawingMachine() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer;
}

void URadarScopeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!IsDrawingMachine())
	{
		SetComponentTickEnabled(false);
		return;
	}
	GhostStream.Initialize(static_cast<int32>(GetTypeHash(GetPathName())));
	PreloadScopeSounds();
	EnsureScreen();
	TryBindField();
}

void URadarScopeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bFieldBound)
	{
		if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
		{
			Field->OnFieldStateChanged.RemoveDynamic(this, &URadarScopeComponent::HandleFieldStateChanged);
		}
		bFieldBound = false;
	}
	if (KlaxonAudio)
	{
		KlaxonAudio->Stop();
	}
	if (StaticAudio)
	{
		StaticAudio->Stop();
	}
	Super::EndPlay(EndPlayReason);
}

void URadarScopeComponent::SetDeckParts(const FRadarDeckParts& Parts)
{
	const bool bScreenChanged = Parts.Screen != Deck.Screen || Parts.bScreenIsScope != Deck.bScreenIsScope;
	Deck = Parts;
	RangeKnob = Parts.RangeKnob;

	DeckRefs.Reset();
	for (UObject* Ref : TArray<UObject*>{ Parts.Screen, Parts.KlaxonAttach, Parts.ThreatBar, Parts.RockLamp, Parts.CollisionLamp,
		Parts.ArrowLeft, Parts.ArrowRight, Parts.ArrowHigh, Parts.ArrowLow, Parts.RockOff, Parts.RockOn, Parts.CollisionOff,
		Parts.CollisionOn, Parts.ArrowOff, Parts.ArrowOn })
	{
		if (Ref)
		{
			DeckRefs.Add(Ref);
		}
	}

	if (bScreenChanged)
	{
		ScreenMID = nullptr;
	}
	if (HasBegunPlay() && IsDrawingMachine())
	{
		EnsureScreen();
		// The lenses show the current state again on the next tick
		bRockOn = false;
		bCollisionOn = false;
		LastThreatText.Reset();
		SetLens(Deck.RockLamp, Deck.RockOff, Deck.RockOn, false);
		SetLens(Deck.CollisionLamp, Deck.CollisionOff, Deck.CollisionOn, false);
		SetLens(Deck.ArrowLeft, Deck.ArrowOff, Deck.ArrowOn, false);
		SetLens(Deck.ArrowRight, Deck.ArrowOff, Deck.ArrowOn, false);
		SetLens(Deck.ArrowHigh, Deck.ArrowOff, Deck.ArrowOn, false);
		SetLens(Deck.ArrowLow, Deck.ArrowOff, Deck.ArrowOn, false);
	}
}

void URadarScopeComponent::EnsureScreen()
{
	using namespace TTMRadarScopeLocal;

	if (ScreenMID || !Deck.Screen || !Deck.bScreenIsScope || ScreenMaterialIndex >= Deck.Screen->GetNumMaterials())
	{
		return;
	}

	// The imported scope mesh carries M_RadarScope on its screen slot; else the material asset, if it exists
	UMaterialInterface* Parent = Deck.Screen->GetMaterial(ScreenMaterialIndex);
	const bool bSlotIsScope = Parent && Parent->GetBaseMaterial() && Parent->GetBaseMaterial()->GetName().Contains(TEXT("RadarScope"));
	if (!bSlotIsScope)
	{
		if (UMaterialInterface* Asset = ScopeLoadIfPresent(ScopeMaterialAsset))
		{
			Parent = Asset;
		}
		else
		{
			UE_LOG(LogAsteroidField, Log, TEXT("[Scope] %s: no M_RadarScope yet, the screen stays blank (lamps and sounds still work)."), *GetNameSafe(GetOwner()));
			return;
		}
	}

	ScreenMID = Deck.Screen->CreateDynamicMaterialInstance(ScreenMaterialIndex, Parent);
	if (!ScreenMID)
	{
		return;
	}
	if (!RenderTarget)
	{
		// RGBA16f: linear, no gamma on canvas writes (an RGBA8 target would brighten every mark; Docs/Gotchas.md)
		RenderTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, ScopeSizePx, ScopeSizePx, RTF_RGBA16f, FLinearColor::Black, false);
	}
	if (RenderTarget)
	{
		ScreenMID->SetTextureParameterValue(ScopeParamRT, RenderTarget);
	}
	ScreenMID->SetVectorParameterValue(ScopeParamSweepCentre, FLinearColor(ShipPixel.X / ScopeSizePx, ShipPixel.Y / ScopeSizePx, 0.0f, 0.0f));
	ScreenMID->SetScalarParameterValue(ScopeParamPower, 1.0f);
	bPictureEmpty = false;
}

void URadarScopeComponent::PreloadScopeSounds()
{
	using namespace TTMRadarScopeLocal;

	const UWorld* World = GetWorld();
	NextSoundPreloadTime = (World ? World->GetTimeSeconds() : 0.0) + 10.0;
	for (const TSoftObjectPtr<USoundBase>* Slot : { &KlaxonSound, &CautionSound, &PingSound, &StaticSound, &PAChimeSound })
	{
		if (USoundBase* Loaded = ScopeLoadIfPresent(*Slot))
		{
			PreloadedSounds.AddUnique(Loaded);
		}
	}
}

USoundBase* URadarScopeComponent::GetScopeSound(const TSoftObjectPtr<USoundBase>& Sound)
{
	if (Sound.IsNull())
	{
		return nullptr;
	}
	if (USoundBase* Loaded = Sound.Get())
	{
		return Loaded;
	}
	const UWorld* World = GetWorld();
	if (World && World->GetTimeSeconds() >= NextSoundPreloadTime)
	{
		PreloadScopeSounds();
	}
	return Sound.Get();
}

void URadarScopeComponent::EnsureAudio()
{
	using namespace TTMRadarScopeLocal;

	USceneComponent* HornAt = Deck.KlaxonAttach ? Deck.KlaxonAttach : (Deck.ThreatBar ? Deck.ThreatBar : GetOwner()->GetRootComponent());
	if (!KlaxonAudio && HornAt)
	{
		if (USoundBase* Sound = GetScopeSound(KlaxonSound))
		{
			KlaxonAudio = UGameplayStatics::SpawnSoundAttached(Sound, HornAt, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
				false, 1.0f, 1.0f, 0.0f, nullptr, nullptr, false);
			if (KlaxonAudio)
			{
				KlaxonAudio->Stop();
			}
		}
	}
	USceneComponent* ScreenAt = Deck.Screen ? Deck.Screen : GetOwner()->GetRootComponent();
	if (!StaticAudio && ScreenAt)
	{
		if (USoundBase* Sound = GetScopeSound(StaticSound))
		{
			StaticAudio = UGameplayStatics::SpawnSoundAttached(Sound, ScreenAt, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
				false, 1.0f, 1.0f, 0.0f, nullptr, nullptr, false);
			if (StaticAudio)
			{
				StaticAudio->Stop();
			}
		}
	}
}

void URadarScopeComponent::TryBindField()
{
	if (bFieldBound)
	{
		return;
	}
	// On the game state, which a client may not have yet at BeginPlay: tried again from Tick
	if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
	{
		Field->OnFieldStateChanged.AddDynamic(this, &URadarScopeComponent::HandleFieldStateChanged);
		bFieldBound = true;
	}
}

void URadarScopeComponent::HandleFieldStateChanged(EAsteroidFieldState NewState)
{
	using namespace TTMRadarScopeLocal;

	// Every machine sees the field wake (replicated state): each says it locally. Late joiners hear nothing.
	if (NewState == EAsteroidFieldState::Active)
	{
		if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
		{
			PA->Announce(FieldPASpeaker, FieldPALine, GetScopeSound(PAChimeSound), FieldPASeconds);
		}
	}
}

void URadarScopeComponent::UpdateMaidenPA()
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const UWorld* World = GetWorld();
	if (!Director || !Field || !World || Director->GetCurrentPhase() != EMissionPhase::Cruise || !Field->IsMaidenRunClearSkies())
	{
		return;
	}
	const FMissionPhaseState& Phase = Director->GetPhaseState();
	if (Phase.PhaseSerial == MaidenPAPhaseSerial)
	{
		return;
	}
	const AGameStateBase* GameState = World->GetGameState();
	const double In = (GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds()) - Phase.PhaseStartServerTime;
	if (In < MaidenPADelaySeconds)
	{
		return;
	}
	MaidenPAPhaseSerial = Phase.PhaseSerial;
	if (In > MaidenPADelaySeconds + 5.0)
	{
		return;	// joined after the line: old news
	}
	if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
	{
		PA->Announce(FieldPASpeaker, MaidenPALine, GetScopeSound(PAChimeSound), FieldPASeconds);
	}
}

ERadarAntennaCondition URadarScopeComponent::ReadAntenna() const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		return ERadarAntennaCondition::Working;
	}
	switch (Damage->GetZoneState(EShipDamageZone::Antenna).State)
	{
	case EShipZoneState::Holed:
		return ERadarAntennaCondition::Broken;
	case EShipZoneState::Dented:
	case EShipZoneState::Patched:
		return ERadarAntennaCondition::Dented;
	case EShipZoneState::Intact:
	case EShipZoneState::Fixed:
	default:
		return ERadarAntennaCondition::Working;
	}
}

bool URadarScopeComponent::IsNearRange()
{
	if (!RangeKnob.IsValid())
	{
		// Placed later, or not linked: look it up now and then
		const UWorld* World = GetWorld();
		const double Now = World ? World->GetTimeSeconds() : 0.0;
		if (Now >= NextKnobSearchTime)
		{
			NextKnobSearchTime = Now + 2.0;
			RangeKnob = ARadarRangeKnob::FindInWorld(this);
		}
	}
	if (RangeKnob.IsValid() && RangeKnob->GetLinkedScope() != this)
	{
		// The knob's prompt reads the live range from this scope
		RangeKnob->SetLinkedScope(this);
	}
	return RangeKnob.IsValid() && RangeKnob->IsNearRange();
}

double URadarScopeComponent::GetSweepClock() const
{
	// The server's clock, so every player's sweep is at the same angle
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	return Now;
}

void URadarScopeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	using namespace TTMRadarScopeLocal;

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	TryBindField();
	EnsureAudio();
	UpdateMaidenPA();

	const ERadarAntennaCondition Antenna = ReadAntenna();
	const bool bNear = IsNearRange();
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const bool bFlight = Nav && Nav->GetNavMode() == EShipNavMode::Flight;
	const double Now = GetSweepClock();
	const double SweepPos = Now / FMath::Max(SweepSeconds, 0.1f);
	const float StaticValue = Antenna == ERadarAntennaCondition::Broken ? StaticBroken : (Antenna == ERadarAntennaCondition::Dented ? StaticDented : 0.0f);

	if (ScreenMID)
	{
		ScreenMID->SetScalarParameterValue(ScopeParamSweepAngle, static_cast<float>(FMath::Frac(SweepPos)));
		ScreenMID->SetScalarParameterValue(ScopeParamStatic, StaticValue);
		ScreenMID->SetScalarParameterValue(ScopeParamBrightness, Brightness);
	}

	UpdateThreatBar(Antenna, Now);

	// The picture at UpdateHz (the sweep itself turns smoothly in the material)
	PaintAccumulator += DeltaTime;
	bool bPaintedThreat = false;
	const double PaintStep = 1.0 / FMath::Max(UpdateHz, 1.0f);
	// One ping a turn: its own turn counter (LastSweepPos only moves at the paint rate)
	const int64 SweepTurn = static_cast<int64>(FMath::FloorToDouble(SweepPos));
	const bool bTurnWrapped = LastPingTurn != TNumericLimits<int64>::Min() && SweepTurn != LastPingTurn;
	LastPingTurn = SweepTurn;
	if (PaintAccumulator >= PaintStep || LastSweepPos < 0.0)
	{
		PaintAccumulator = FMath::Fmod(PaintAccumulator, PaintStep);
		PaintSweep(Antenna, SweepPos, Now, bNear, bPaintedThreat);
		// Only redraw the target while someone can see the screen (every machine runs this)
		if (Deck.Screen && Deck.Screen->WasRecentlyRendered(0.5f))
		{
			DrawPicture(Antenna, Now, bNear);
		}
	}

	// Ping as the sweep passes ahead; a higher pip when it paints a threat. Only flying, only with a working antenna.
	if (bFlight && Antenna != ERadarAntennaCondition::Broken && Deck.Screen)
	{
		if (bTurnWrapped)
		{
			if (USoundBase* Ping = GetScopeSound(PingSound))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Ping, Deck.Screen->GetComponentLocation());
			}
		}
		if (bPaintedThreat)
		{
			if (USoundBase* Ping = GetScopeSound(PingSound))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Ping, Deck.Screen->GetComponentLocation(), 1.0f, ThreatPingPitch);
			}
		}
	}

	// Static hiss while flying, as loud as the picture's static
	if (StaticAudio)
	{
		const bool bWantStatic = bFlight && StaticValue > 0.0f;
		if (bWantStatic)
		{
			if (!StaticAudio->IsPlaying())
			{
				StaticAudio->Play();
			}
			StaticAudio->SetVolumeMultiplier(StaticValue);
		}
		else if (StaticAudio->IsPlaying())
		{
			StaticAudio->Stop();
		}
	}
}

void URadarScopeComponent::SetLens(UStaticMeshComponent* Lens, UStaticMesh* Off, UStaticMesh* On, bool bLit)
{
	if (!Lens || !Off || !On)
	{
		return;
	}
	UStaticMesh* Want = bLit ? On : Off;
	if (Lens->GetStaticMesh() != Want)
	{
		Lens->SetStaticMesh(Want);
	}
}

void URadarScopeComponent::UpdateThreatBar(ERadarAntennaCondition Antenna, double Now)
{
	using namespace TTMRadarScopeLocal;

	const UWorld* World = GetWorld();
	const double LocalNow = World ? World->GetTimeSeconds() : 0.0;

	// A broken antenna sees nothing: the bar stays dark and the klaxon silent. The field is asked at 15 Hz.
	if (Antenna == ERadarAntennaCondition::Broken)
	{
		bCachedThreat = false;
	}
	else if (LocalNow >= NextThreatQueryTime)
	{
		NextThreatQueryTime = LocalNow + 1.0 / 15.0;
		const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
		bCachedThreat = Field && Field->GetNearestThreat(CachedThreat, RockWarnSeconds);
	}
	const FAsteroidRadarContact& Threat = CachedThreat;
	const bool bHasThreat = bCachedThreat;
	const float ThreatTime = bHasThreat ? (Threat.TimeToContactS >= 0.0f ? Threat.TimeToContactS : Threat.TimeToClosestS) : 0.0f;
	const bool bWantRock = bHasThreat;
	const bool bWantCollision = bHasThreat && ThreatTime <= CollisionWarnSeconds;

	// ROCK lights: the caution chime (not again within CautionRepeatSeconds)
	if (bWantRock && !bRockOn && LocalNow - LastCautionTime >= CautionRepeatSeconds)
	{
		LastCautionTime = LocalNow;
		if (USoundBase* Caution = GetScopeSound(CautionSound))
		{
			const USceneComponent* At = Deck.ThreatBar ? Deck.ThreatBar : GetOwner()->GetRootComponent();
			UGameplayStatics::PlaySoundAtLocation(this, Caution, At ? At->GetComponentLocation() : GetOwner()->GetActorLocation());
		}
	}
	bRockOn = bWantRock;

	// COLLISION: the klaxon loop starts with it; the lamp blinks in step (on for the "OOO", off for the "gah")
	if (bWantCollision && !bCollisionOn)
	{
		CollisionStartTime = LocalNow;
		if (KlaxonAudio)
		{
			KlaxonAudio->Play();
		}
	}
	else if (!bWantCollision && bCollisionOn)
	{
		if (KlaxonAudio)
		{
			KlaxonAudio->FadeOut(0.1f, 0.0f);
		}
	}
	bCollisionOn = bWantCollision;

	bool bCollisionLit = false;
	if (bCollisionOn)
	{
		const double Phase = FMath::Frac((LocalNow - CollisionStartTime) / FMath::Max(KlaxonLoopSeconds, 0.1f)) * KlaxonLoopSeconds;
		bCollisionLit = Phase >= CollisionLampOnOffsetSeconds && Phase < CollisionLampOnOffsetSeconds + CollisionLampOnSeconds;
	}

	// Where it comes from, in the ship's cross-section (Y right wing, Z roof); dead centre lights no arrow
	bool bLeft = false;
	bool bRight = false;
	bool bHigh = false;
	bool bLow = false;
	if (bRockOn)
	{
		const float Side = Threat.ShipFrameM.Y;
		const float Up = Threat.ShipFrameM.Z;
		if (FMath::Sqrt(Side * Side + Up * Up) > 1.0f)
		{
			const float OffLevelDeg = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Up), FMath::Abs(Side)));
			if (OffLevelDeg < 90.0f - HighLowAngleDeg)
			{
				bLeft = Side < 0.0f;
				bRight = Side > 0.0f;
			}
			if (OffLevelDeg > HighLowAngleDeg)
			{
				bHigh = Up > 0.0f;
				bLow = Up < 0.0f;
			}
		}
	}

	SetLens(Deck.RockLamp, Deck.RockOff, Deck.RockOn, bRockOn);
	SetLens(Deck.CollisionLamp, Deck.CollisionOff, Deck.CollisionOn, bCollisionLit);
	SetLens(Deck.ArrowLeft, Deck.ArrowOff, Deck.ArrowOn, bLeft);
	SetLens(Deck.ArrowRight, Deck.ArrowOff, Deck.ArrowOn, bRight);
	SetLens(Deck.ArrowHigh, Deck.ArrowOff, Deck.ArrowOn, bHigh);
	SetLens(Deck.ArrowLow, Deck.ArrowOff, Deck.ArrowOn, bLow);
	ThreatLamps.bRock = bRockOn;
	ThreatLamps.bCollision = bCollisionOn;
	ThreatLamps.bCollisionLit = bCollisionLit;
	ThreatLamps.bLeft = bLeft;
	ThreatLamps.bRight = bRight;
	ThreatLamps.bHigh = bHigh;
	ThreatLamps.bLow = bLow;

	// One log line per change of the bar (not per blink): the test reads this
	FString Text = TEXT("dark");
	if (bRockOn)
	{
		Text = FString::Printf(TEXT("ROCK%s%s%s%s%s (#%d in %.1f s)"), bCollisionOn ? TEXT(" COLLISION") : TEXT(""),
			bLeft ? TEXT(" LEFT") : TEXT(""), bRight ? TEXT(" RIGHT") : TEXT(""), bHigh ? TEXT(" HIGH") : TEXT(""), bLow ? TEXT(" LOW") : TEXT(""),
			Threat.RockIndex, ThreatTime);
	}
	const FString Key = Text.Left(Text.Find(TEXT(" (#")) >= 0 ? Text.Find(TEXT(" (#")) : Text.Len());
	if (Key != LastThreatText)
	{
		LastThreatText = Key;
		UE_LOG(LogAsteroidField, Log, TEXT("[Scope] Threat bar: %s%s"), *Text,
			Antenna == ERadarAntennaCondition::Broken ? TEXT(" (antenna broken)") : TEXT(""));
	}
}

void URadarScopeComponent::PaintSweep(ERadarAntennaCondition Antenna, double SweepPos, double Now, bool bNear, bool& bOutPaintedThreat)
{
	using namespace TTMRadarScopeLocal;

	bOutPaintedThreat = false;
	if (bNear != bLastNear)
	{
		// A new scale: the old marks would be in the wrong places
		Marks.Reset();
		bLastNear = bNear;
	}
	if (LastSweepPos < 0.0 || SweepPos < LastSweepPos)
	{
		LastSweepPos = SweepPos;
		return;
	}

	const float MetresPerPixel = MetresPerPixelFar * (bNear ? NearRangeFactor : 1.0f);
	const bool bFullTurn = SweepPos - LastSweepPos >= 1.0;
	auto WasSwept = [this, SweepPos, bFullTurn](double Bearing)
	{
		return bFullTurn || FMath::FloorToDouble(SweepPos - Bearing) != FMath::FloorToDouble(LastSweepPos - Bearing);
	};

	ThreatSeconds.Reset();
	if (Antenna != ERadarAntennaCondition::Broken)
	{
		const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
		TArray<FAsteroidRadarContact> Contacts;
		if (Field)
		{
			// The picture's edges in metres; a dented antenna sees half as far
			const float Reach = MetresPerPixel * (Antenna == ERadarAntennaCondition::Dented ? DentedRangeFactor : 1.0f);
			Field->GetRadarContacts(Contacts, ShipPixel.Y * Reach, (ScopeSizePx - ShipPixel.Y) * Reach, (ScopeSizePx * 0.5f) * Reach);
		}
		for (const FAsteroidRadarContact& Contact : Contacts)
		{
			const float Seconds = Contact.TimeToContactS >= 0.0f ? Contact.TimeToContactS : Contact.TimeToClosestS;
			const bool bThreat = Contact.bThreat && !Contact.bJunk && Seconds <= RockWarnSeconds;
			if (bThreat)
			{
				ThreatSeconds.Add(Contact.RockIndex, Seconds);
			}

			// Bearing in turns, clockwise from ahead seen from above (Y right)
			double Bearing = FMath::Atan2(Contact.RouteRelativeM.Y, Contact.RouteRelativeM.X) / (2.0 * PI);
			Bearing -= FMath::FloorToDouble(Bearing);
			if (!WasSwept(Bearing))
			{
				continue;
			}
			const int64 Turn = static_cast<int64>(FMath::FloorToDouble(SweepPos - Bearing));
			if (Antenna == ERadarAntennaCondition::Dented && ScopeHashRoll(Contact.RockIndex, Turn) < DentedSkipChance)
			{
				continue;
			}

			Marks.RemoveAll([&Contact](const FScopeMark& Mark) { return Mark.RockIndex == Contact.RockIndex; });
			FScopeMark& Mark = Marks.AddDefaulted_GetRef();
			Mark.RockIndex = Contact.RockIndex;
			Mark.Pixel = FVector2D(ShipPixel.X + Contact.RouteRelativeM.Y / MetresPerPixel, ShipPixel.Y - Contact.RouteRelativeM.X / MetresPerPixel);
			Mark.PaintTime = Now;
			Mark.bRing = Contact.bJunk;
			Mark.DiameterPx = Contact.bJunk ? JunkRingDiameterPx : static_cast<float>(BlipDiameterPx[FMath::Clamp(static_cast<int32>(Contact.Size), 0, 2)]);
			Mark.HeightTick = Contact.RouteRelativeM.Z > HeightTickMetres ? 1 : (Contact.RouteRelativeM.Z < -HeightTickMetres ? -1 : 0);
			Mark.Peak = 1.0f;
			bOutPaintedThreat |= bThreat;
		}
	}
	else
	{
		// Broken: ghosts that are not there, a few per turn, painted just behind the sweep line
		const int64 TurnNow = static_cast<int64>(FMath::FloorToDouble(SweepPos));
		if (TurnNow != GhostTurn)
		{
			GhostTurn = TurnNow;
			GhostsThisTurn = static_cast<float>(GhostStream.RandRange(FMath::Min(BrokenGhostsPerTurn.X, BrokenGhostsPerTurn.Y), FMath::Max(BrokenGhostsPerTurn.X, BrokenGhostsPerTurn.Y)));
		}
		GhostBudget += GhostsThisTurn * static_cast<float>(FMath::Min(SweepPos - LastSweepPos, 1.0));
		const double Angle = FMath::Frac(SweepPos) * 2.0 * PI;
		while (GhostBudget >= 1.0f)
		{
			GhostBudget -= 1.0f;
			const float Radius = GhostStream.FRandRange(20.0f, 170.0f);
			const FVector2D Pixel = ShipPixel + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius;
			if (Pixel.X < 4.0 || Pixel.Y < 4.0 || Pixel.X > ScopeSizePx - 4 || Pixel.Y > ScopeSizePx - 4)
			{
				continue;
			}
			FScopeMark& Mark = Marks.AddDefaulted_GetRef();
			Mark.Pixel = Pixel;
			Mark.PaintTime = Now;
			Mark.DiameterPx = static_cast<float>(BlipDiameterPx[GhostStream.RandRange(0, 2)]);
			Mark.Peak = GhostIntensity;
		}
	}

	// Gone after one turn (they have faded to the floor and the sweep repaints what is still there)
	const double MaxAge = SweepSeconds + 2.0 / FMath::Max(UpdateHz, 1.0f);
	Marks.RemoveAll([Now, MaxAge](const FScopeMark& Mark) { return Now - Mark.PaintTime > MaxAge; });

	LastSweepPos = SweepPos;
}

void URadarScopeComponent::DrawPicture(ERadarAntennaCondition Antenna, double Now, bool bNear)
{
	using namespace TTMRadarScopeLocal;

	if (!RenderTarget)
	{
		return;
	}
	const bool bLane = Antenna != ERadarAntennaCondition::Broken;
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const bool bFlight = Nav && Nav->GetNavMode() == EShipNavMode::Flight;
	if (Marks.Num() == 0 && !bTestPattern && !(bLane && bFlight))
	{
		// Nothing to show: clear once, then leave the target alone
		if (!bPictureEmpty)
		{
			UKismetRenderingLibrary::ClearRenderTarget2D(this, RenderTarget, FLinearColor::Black);
			bPictureEmpty = true;
		}
		return;
	}
	bPictureEmpty = false;

	UKismetRenderingLibrary::ClearRenderTarget2D(this, RenderTarget, FLinearColor::Black);
	UCanvas* Canvas = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, RenderTarget, Canvas, Size, Context);
	if (!Canvas)
	{
		UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
		return;
	}

	const float MetresPerPixel = MetresPerPixelFar * (bNear ? NearRangeFactor : 1.0f);
	const float Px = static_cast<float>(ScopeSizePx);

	// Lane walls: dashed, steady (6 px dashes, 4 px gaps), scrolling down as the ship flies on
	auto DrawLane = [&]()
	{
		if (!(bLane && bFlight && Nav->GetLegInfo().bLegActive))
		{
			return;
		}
		const FShipNavNetState& Render = Nav->GetRenderState();
		const float HalfWidth = Nav->GetLegInfo().LaneHalfWidthM;
		const float Phase = FMath::Fmod(Render.Distance / MetresPerPixel, 10.0f);
		const FLinearColor LaneColor(LaneIntensity, 0.0f, 0.0f, 1.0f);
		for (const float WallM : { -HalfWidth - Render.Lateral, HalfWidth - Render.Lateral })
		{
			const float X = ShipPixel.X + WallM / MetresPerPixel;
			if (X < -2.0f || X > Px + 2.0f)
			{
				continue;
			}
			for (float Y = Phase - 10.0f; Y < Px; Y += 10.0f)
			{
				ScopeDrawRect(Canvas, FVector2D(X - 1.0f, Y), FVector2D(2.0f, 6.0f), LaneColor);
			}
		}
	};

	// Marks: brightest when painted, fading to the floor by the next pass; threats inside 3 s are hot (G) as well.
	// Drawn opaque from dimmest to brightest, the lane dashes at their own brightness in between: a max blend.
	struct FScopeDrawOrder
	{
		int32 Index;
		float Fade;
		float R;
	};
	TArray<FScopeDrawOrder, TInlineAllocator<64>> Order;
	Order.Reserve(Marks.Num());
	for (int32 Index = 0; Index < Marks.Num(); ++Index)
	{
		const float Age = static_cast<float>(Now - Marks[Index].PaintTime);
		const float Fade = FMath::Lerp(1.0f, FadeFloor, FMath::Clamp(Age / FMath::Max(SweepSeconds, 0.1f), 0.0f, 1.0f));
		Order.Add({ Index, Fade, Marks[Index].Peak * Fade });
	}
	Order.Sort([](const FScopeDrawOrder& A, const FScopeDrawOrder& B) { return A.R < B.R; });
	bool bLaneDrawn = false;
	// Brackets go on last (additive G), so no later opaque blip erases one
	TArray<TPair<FVector2D, float>, TInlineAllocator<16>> Brackets;
	for (const FScopeDrawOrder& Entry : Order)
	{
		if (!bLaneDrawn && Entry.R >= LaneIntensity)
		{
			DrawLane();
			bLaneDrawn = true;
		}
		const FScopeMark& Mark = Marks[Entry.Index];
		const float Fade = Entry.Fade;
		const float* Seconds = Mark.RockIndex != INDEX_NONE ? ThreatSeconds.Find(Mark.RockIndex) : nullptr;
		const bool bHot = Seconds && *Seconds <= CollisionWarnSeconds;
		const FLinearColor Color(Entry.R, bHot ? Fade : 0.0f, 0.0f, 1.0f);
		const float Radius = Mark.DiameterPx * 0.5f;
		if (Mark.bRing)
		{
			ScopeDrawRing(Canvas, Mark.Pixel, Radius, JunkRingStrokePx, Color);
		}
		else
		{
			ScopeDrawDisc(Canvas, Mark.Pixel, Radius, Color);
		}
		if (Mark.HeightTick > 0)
		{
			ScopeDrawRect(Canvas, FVector2D(Mark.Pixel.X - 1.0f, Mark.Pixel.Y - Radius - 5.0f), FVector2D(2.0f, 5.0f), Color);
		}
		else if (Mark.HeightTick < 0)
		{
			ScopeDrawRect(Canvas, FVector2D(Mark.Pixel.X - 1.0f, Mark.Pixel.Y + Radius), FVector2D(2.0f, 5.0f), Color);
		}

		// Threat brackets at the painted position (G): blinking inside 8 s, steady inside 3 s, gone when it clears
		if (Seconds)
		{
			const bool bLit = bHot || FMath::Frac(Now * BracketBlinkHz) < 0.5;
			if (bLit)
			{
				Brackets.Emplace(Mark.Pixel, Mark.DiameterPx + BracketMarginPx);
			}
		}
	}
	if (!bLaneDrawn)
	{
		DrawLane();
	}
	for (const TPair<FVector2D, float>& Bracket : Brackets)
	{
		ScopeDrawBrackets(Canvas, Bracket.Key, Bracket.Value, FLinearColor(0.0f, 1.0f, 0.0f, 1.0f));
	}

	// NavScopeTest: an arrow at the top centre pointing up (= ahead) and a dot at the upper left (= ahead and left)
	if (bTestPattern)
	{
		const FLinearColor TestColor(1.0f, 1.0f, 0.0f, 1.0f);
		ScopeDrawRect(Canvas, FVector2D(Px * 0.5f - 1.5f, 14.0f), FVector2D(3.0f, 26.0f), TestColor);
		TArray<FCanvasUVTri> Head;
		Head.Add(ScopeTri(FVector2D(Px * 0.5f, 4.0f), FVector2D(Px * 0.5f - 8.0f, 16.0f), FVector2D(Px * 0.5f + 8.0f, 16.0f), TestColor));
		Canvas->K2_DrawTriangle(nullptr, Head);
		ScopeDrawDisc(Canvas, FVector2D(48.0f, 48.0f), 6.0f, TestColor);
	}

	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
}

void URadarScopeComponent::ForEachScope(const UObject* WorldContextObject, TFunctionRef<void(URadarScopeComponent&)> Fn)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TObjectIterator<URadarScopeComponent> It; It; ++It)
	{
		if (It->GetWorld() == World && !It->IsTemplate())
		{
			Fn(**It);
		}
	}
}

float URadarScopeComponent::GetAheadRangeM(bool bNear) const
{
	const float MetresPerPixel = MetresPerPixelFar * (bNear ? NearRangeFactor : 1.0f);
	const float Antenna = ReadAntenna() == ERadarAntennaCondition::Dented ? DentedRangeFactor : 1.0f;
	return ShipPixel.Y * MetresPerPixel * Antenna;
}

FString URadarScopeComponent::GetStatusLine() const
{
	const TCHAR* AntennaName = TEXT("working");
	switch (ReadAntenna())
	{
	case ERadarAntennaCondition::Dented: AntennaName = TEXT("dented (half range, light static)"); break;
	case ERadarAntennaCondition::Broken: AntennaName = TEXT("BROKEN (static, no warnings)"); break;
	default: break;
	}
	return FString::Printf(TEXT("scope %s: picture %s, range %s, antenna %s, %d marks, bar %s%s"),
		*GetNameSafe(GetOwner()), ScreenMID ? TEXT("on") : TEXT("off (no scope mesh or M_RadarScope)"),
		bLastNear ? TEXT("NEAR") : TEXT("FAR"), AntennaName, Marks.Num(),
		LastThreatText.IsEmpty() ? TEXT("dark") : *LastThreatText, bTestPattern ? TEXT(", TEST PATTERN") : TEXT(""));
}

#undef LOCTEXT_NAMESPACE
