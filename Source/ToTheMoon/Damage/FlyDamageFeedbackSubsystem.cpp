// Copyright Epic Games, Inc. All Rights Reserved.

#include "Damage/FlyDamageFeedbackSubsystem.h"
#include "Damage/ShipDamageTypes.h"
#include "Damage/ShipDamageZoneActor.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipPASubsystem.h"
#include "Repair/RepairSfxSubsystem.h"
#include "Components/LocalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#define LOCTEXT_NAMESPACE "FlyDamageFeedback"

namespace TTMFlyFeedbackLocal
{
	const FName FlyFeedbackExhaustSocket(TEXT("Exhaust"));
	const FName FlyFeedbackCabinLightTag(TEXT("CabinLight"));
	/** The black puff (Tools/Tests/fx/f7a_fx_build.py; /Game/Art/FirstPlayable/FX is cooked), and its stand-in. */
	const TCHAR* const FlyFeedbackPuffPath = TEXT("/Game/Art/FirstPlayable/FX/NS_EngineCough.NS_EngineCough");
	const TCHAR* const FlyFeedbackPuffStandInPath = TEXT("/Game/Art/FirstPlayable/FX/NS_SmokeWisp.NS_SmokeWisp");

	// The cabin light dip (cosmetic feel, not a design number): down to DipFloor in DipInSeconds, a nervous flicker while
	// the engine is out, back up over RecoverSeconds with a fading flicker. A cough with no catch ends after MaxDipSeconds.
	constexpr float FlyFeedbackDipFloor = 0.3f;
	constexpr float FlyFeedbackDipInSeconds = 0.06f;
	constexpr float FlyFeedbackDipFlicker = 0.08f;
	constexpr float FlyFeedbackRecoverSeconds = 0.4f;
	constexpr float FlyFeedbackRecoverFlicker = 0.2f;
	constexpr double FlyFeedbackMaxDipSeconds = 2.5;
	constexpr double FlyFeedbackNozzleSearchSeconds = 5.0;
	constexpr float FlyFeedbackPASeconds = 5.0f;
	/** Without CabinLight tags: the hull's inside in world cm (Docs/Art/ShipLayout_Brief.md: the ship at (0, -400, 35)
	 *  yaw -90, 4.4 m wide, the aft bulkhead at world Y -400 to the windshield near Y -2870 since the cabin refit
	 *  (Docs/ShipLayout_Plan.md 19.7), the crown under Z 400). */
	const FBox FlyFeedbackHullBox(FVector(-220.0f, -2900.0f, 0.0f), FVector(220.0f, -380.0f, 450.0f));

	FText FlyFeedbackSpeakerGibby() { return LOCTEXT("SpeakerGibby", "GIBBY (PA)"); }

	UNiagaraSystem* FlyFeedbackLoadSystem(const TCHAR* Path)
	{
		TSoftObjectPtr<UNiagaraSystem> System{ FSoftObjectPath(Path) };
		if (UNiagaraSystem* Loaded = System.Get())
		{
			return Loaded;
		}
		const FString PackageName = System.ToSoftObjectPath().GetLongPackageName();
		return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName) ? System.LoadSynchronous() : nullptr;
	}
}

UFlyDamageFeedbackSubsystem* UFlyDamageFeedbackSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UFlyDamageFeedbackSubsystem>() : nullptr;
}

bool UFlyDamageFeedbackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFlyDamageFeedbackSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UFlyDamageFeedbackSubsystem, STATGROUP_Tickables);
}

void UFlyDamageFeedbackSubsystem::Deinitialize()
{
	EndLightDip();
	if (UShipNavComponent* Nav = BoundNav.Get())
	{
		Nav->OnEngineCough.RemoveDynamic(this, &UFlyDamageFeedbackSubsystem::HandleEngineCough);
		Nav->OnEngineCatch.RemoveDynamic(this, &UFlyDamageFeedbackSubsystem::HandleEngineCatch);
		Nav->OnThrusterBackOnline.RemoveDynamic(this, &UFlyDamageFeedbackSubsystem::HandleThrusterBackOnline);
	}
	BoundNav.Reset();
	Super::Deinitialize();
}

void UFlyDamageFeedbackSubsystem::Tick(float DeltaTime)
{
	using namespace TTMFlyFeedbackLocal;

	if (!BoundNav.IsValid())
	{
		TryBind();
	}
	if (!bDipping)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (!bCaught && Now - DipStartTime > FlyFeedbackMaxDipSeconds)
	{
		bCaught = true;
		CatchTime = Now;
		CatchLevel = ShownLevel;
	}
	float Level = 1.0f;
	if (!bCaught)
	{
		const float Down = FMath::Clamp(static_cast<float>((Now - DipStartTime) / FlyFeedbackDipInSeconds), 0.0f, 1.0f);
		const float Flicker = FlyFeedbackDipFlicker * FMath::Sin(static_cast<float>(Now) * 37.0f);
		Level = FMath::Lerp(1.0f, FlyFeedbackDipFloor + Flicker, Down);
	}
	else
	{
		const float Up = FMath::Clamp(static_cast<float>((Now - CatchTime) / FlyFeedbackRecoverSeconds), 0.0f, 1.0f);
		if (Up >= 1.0f)
		{
			EndLightDip();
			return;
		}
		const float Flicker = FlyFeedbackRecoverFlicker * (1.0f - Up) * (0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 55.0f));
		Level = FMath::Lerp(CatchLevel, 1.0f, Up * Up) - Flicker;
	}
	ApplyLightLevel(FMath::Clamp(Level, 0.0f, 1.0f));
}

void UFlyDamageFeedbackSubsystem::TryBind()
{
	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return;
	}
	BoundNav = Nav;
	Nav->OnEngineCough.AddUniqueDynamic(this, &UFlyDamageFeedbackSubsystem::HandleEngineCough);
	Nav->OnEngineCatch.AddUniqueDynamic(this, &UFlyDamageFeedbackSubsystem::HandleEngineCatch);
	Nav->OnThrusterBackOnline.AddUniqueDynamic(this, &UFlyDamageFeedbackSubsystem::HandleThrusterBackOnline);
}

void UFlyDamageFeedbackSubsystem::FindNozzles()
{
	using namespace TTMFlyFeedbackLocal;

	UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	Nozzles.RemoveAll([](const TWeakObjectPtr<UStaticMeshComponent>& Mesh) { return !Mesh.IsValid(); });
	if (!World || Nozzles.Num() > 0 || Now < NextNozzleSearchTime)
	{
		return;
	}
	NextNozzleSearchTime = Now + FlyFeedbackNozzleSearchSeconds;
	// The pods' tips (SM_ThrusterPod_Tip's Exhaust: the nozzle mouth, +X aft); not a pawn's or a tug's
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA<APawn>())
		{
			continue;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName().Contains(TEXT("ThrusterPod"))
				&& Mesh->DoesSocketExist(FlyFeedbackExhaustSocket))
			{
				Nozzles.Add(Mesh);
			}
		}
	}
}

UStaticMeshComponent* UFlyDamageFeedbackSubsystem::FindNozzleForSide(bool bLeft)
{
	FindNozzles();
	// The pod's own zone actor (it sits at that pod) picks the nearest nozzle
	const AShipDamageZoneActor* Pod = AShipDamageZoneActor::FindZoneActor(this, bLeft ? EShipDamageZone::ThrusterLeft : EShipDamageZone::ThrusterRight);
	UStaticMeshComponent* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (const TWeakObjectPtr<UStaticMeshComponent>& Weak : Nozzles)
	{
		UStaticMeshComponent* Mesh = Weak.Get();
		if (!Mesh)
		{
			continue;
		}
		const FVector At = Mesh->GetSocketLocation(TTMFlyFeedbackLocal::FlyFeedbackExhaustSocket);
		const double DistSq = Pod ? FVector::DistSquared(At, Pod->GetActorLocation()) : 0.0;
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Mesh;
		}
	}
	return Best;
}

void UFlyDamageFeedbackSubsystem::HandleEngineCough(bool bLong)
{
	using namespace TTMFlyFeedbackLocal;

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// The cough-bang: the whole ship coughs (2D, Art/Audio/README.md)
	if (USoundBase* Cough = URepairSfxSubsystem::Get(this) ? URepairSfxSubsystem::Get(this)->Find(TEXT("EngineCough")) : nullptr)
	{
		UGameplayStatics::PlaySound2D(this, Cough);
	}
	// The black puff at each pod's nozzle (seen on the TAIL camera)
	if (!bPuffLooked)
	{
		bPuffLooked = true;
		PuffSystem = FlyFeedbackLoadSystem(FlyFeedbackPuffPath);
		if (!PuffSystem)
		{
			PuffSystem = FlyFeedbackLoadSystem(FlyFeedbackPuffStandInPath);
		}
	}
	FindNozzles();
	if (PuffSystem)
	{
		for (const TWeakObjectPtr<UStaticMeshComponent>& Weak : Nozzles)
		{
			if (UStaticMeshComponent* Mesh = Weak.Get())
			{
				const FTransform At = Mesh->GetSocketTransform(FlyFeedbackExhaustSocket, RTS_World);
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, PuffSystem, At.GetLocation(), At.Rotator(),
					FVector::OneVector, true, true, ENCPoolMethod::None, false);
			}
		}
	}
	StartLightDip();
	UE_LOG(LogShipDamage, Verbose, TEXT("[FlyDamage] Cough%s: sound, %d puffs, %d lights dipped."), bLong ? TEXT(" (long)") : TEXT(""),
		PuffSystem ? Nozzles.Num() : 0, DippedLights.Num());
}

void UFlyDamageFeedbackSubsystem::HandleEngineCatch()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (USoundBase* Catch = URepairSfxSubsystem::Get(this) ? URepairSfxSubsystem::Get(this)->Find(TEXT("EngineCatch")) : nullptr)
	{
		UGameplayStatics::PlaySound2D(this, Catch);
	}
	if (bDipping && !bCaught)
	{
		bCaught = true;
		CatchTime = World->GetTimeSeconds();
		CatchLevel = ShownLevel;
	}
}

void UFlyDamageFeedbackSubsystem::HandleThrusterBackOnline(bool bLeft)
{
	using namespace TTMFlyFeedbackLocal;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// The relight bang from that pod
	if (World->GetNetMode() != NM_DedicatedServer)
	{
		const UStaticMeshComponent* Nozzle = FindNozzleForSide(bLeft);
		const AShipDamageZoneActor* Pod = AShipDamageZoneActor::FindZoneActor(this, bLeft ? EShipDamageZone::ThrusterLeft : EShipDamageZone::ThrusterRight);
		const FVector At = Nozzle ? Nozzle->GetSocketLocation(FlyFeedbackExhaustSocket) : (Pod ? Pod->GetActorLocation() : FVector::ZeroVector);
		URepairSfxSubsystem::PlayAt(this, TEXT("ThrusterRelight"), At);
	}
	// Gibby, so the pilot hears the swing coming (local on every machine, like every PA line)
	if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
	{
		PA->Announce(FlyFeedbackSpeakerGibby(), bLeft ? LOCTEXT("PAPortBack", "Port thruster back online!")
			: LOCTEXT("PAStarboardBack", "Starboard thruster back online!"), nullptr, FlyFeedbackPASeconds);
	}
}

void UFlyDamageFeedbackSubsystem::CacheCabinLights()
{
	using namespace TTMFlyFeedbackLocal;

	// Once per level (the subsystem lives with the world); again only if a cached light went away
	const bool bAllValid = !CabinLights.ContainsByPredicate([](const TWeakObjectPtr<ULocalLightComponent>& Light) { return !Light.IsValid(); });
	UWorld* World = GetWorld();
	if (!World || (bLightsCached && bAllValid))
	{
		return;
	}
	bLightsCached = true;
	// The lights tagged CabinLight (actor or component tag); with none tagged, every non-static local light inside the
	// hull's box (not on a pawn: the suit lamps), so the depot's lights never dip
	TArray<TWeakObjectPtr<ULocalLightComponent>> Tagged;
	TArray<TWeakObjectPtr<ULocalLightComponent>> InHull;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA<APawn>())
		{
			continue;
		}
		TInlineComponentArray<ULocalLightComponent*> Lights(*It);
		for (ULocalLightComponent* Light : Lights)
		{
			if (!Light || Light->Mobility == EComponentMobility::Static)
			{
				continue;
			}
			if (It->ActorHasTag(FlyFeedbackCabinLightTag) || Light->ComponentHasTag(FlyFeedbackCabinLightTag))
			{
				Tagged.Add(Light);
			}
			else if (FlyFeedbackHullBox.IsInsideOrOn(Light->GetComponentLocation()))
			{
				InHull.Add(Light);
			}
		}
	}
	TaggedLightCount = Tagged.Num();
	CabinLights = Tagged.Num() > 0 ? MoveTemp(Tagged) : MoveTemp(InHull);
}

void UFlyDamageFeedbackSubsystem::StartLightDip()
{
	using namespace TTMFlyFeedbackLocal;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	DipStartTime = World->GetTimeSeconds();
	bCaught = false;
	if (bDipping)
	{
		// A new cough while the lights are still coming back: dip again from where they are
		return;
	}
	CacheCabinLights();
	DippedLights.Reset();
	for (const TWeakObjectPtr<ULocalLightComponent>& Weak : CabinLights)
	{
		ULocalLightComponent* Light = Weak.Get();
		if (Light && Light->IsVisible())
		{
			DippedLights.Add(Light, Light->Intensity);
		}
	}
	bDipping = DippedLights.Num() > 0;
	ShownLevel = 1.0f;
}

void UFlyDamageFeedbackSubsystem::ApplyLightLevel(float Level)
{
	ShownLevel = Level;
	for (const TPair<TWeakObjectPtr<ULocalLightComponent>, float>& Pair : DippedLights)
	{
		if (ULocalLightComponent* Light = Pair.Key.Get())
		{
			Light->SetIntensity(Pair.Value * Level);
		}
	}
}

void UFlyDamageFeedbackSubsystem::EndLightDip()
{
	// Exactly the lights' own intensity back
	for (const TPair<TWeakObjectPtr<ULocalLightComponent>, float>& Pair : DippedLights)
	{
		if (ULocalLightComponent* Light = Pair.Key.Get())
		{
			Light->SetIntensity(Pair.Value);
		}
	}
	DippedLights.Reset();
	bDipping = false;
	bCaught = false;
	ShownLevel = 1.0f;
}

FString UFlyDamageFeedbackSubsystem::DescribeState() const
{
	int32 LiveNozzles = 0;
	for (const TWeakObjectPtr<UStaticMeshComponent>& Weak : Nozzles)
	{
		LiveNozzles += Weak.IsValid() ? 1 : 0;
	}
	return FString::Printf(TEXT("Fly feedback: %s | cabin lights %d (%d tagged CabinLight), %d dipped at %.2f | puff %s at %d nozzles"),
		BoundNav.IsValid() ? TEXT("bound") : TEXT("no nav"), CabinLights.Num(), TaggedLightCount, DippedLights.Num(), ShownLevel,
		PuffSystem ? *PuffSystem->GetName() : (bPuffLooked ? TEXT("missing") : TEXT("not loaded yet")), LiveNozzles);
}

#undef LOCTEXT_NAMESPACE
