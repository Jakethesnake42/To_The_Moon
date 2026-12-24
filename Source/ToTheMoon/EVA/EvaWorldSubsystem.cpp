// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaWorldSubsystem.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaPerf.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaTetherComponent.h"
#include "EVA/OutsideStateComponent.h"
#include "EVA/GrabRail.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/ShipExteriorVolume.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/GameStateBase.h"

namespace TTMEvaWorldLocal
{
	/** No airlock found: look again at most this often (s). */
	constexpr double TTMEvaWorldAirlockRetrySeconds = 1.0;

	/** Server: felt push history kept this long (s); the validation window is at most about 1 s. */
	constexpr double TTMEvaWorldFeltHistorySeconds = 2.0;

	/** Server: try to hook the nav and the director this often until both are found (s). */
	constexpr double TTMEvaWorldBindRetrySeconds = 1.0;

	/** F6c: a hazard threw this person off: the outside state hears of it (an unclipped one becomes adrift, cause Event;
	 *  a clipped one just swings on the tether, no state change). */
	void TTMEvaWorldReportShakenOff(ACharacter* Character, const FVector& Push)
	{
		if (UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Character))
		{
			Outside->NotifyShakenOff(Push);
		}
	}

	/** Debug (server world): the first spacewalker on a rail, else null. */
	ACharacter* TTMEvaWorldFirstOnRail(UWorld* World)
	{
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			const UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(It->GetCharacterMovement());
			if (Move && Move->IsOnRail())
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** ttm.Eva.TestRockHit [metres] [heavy]: a fake asteroid hit on the hull (no damage) that many metres along the rail
	 *  from the first spacewalker on a rail (default 2): runs the shake-off exactly as a real hit does. Host only. */
	FAutoConsoleCommandWithWorldAndArgs GTTMEvaWorldTestRockHitCmd(
		TEXT("ttm.Eva.TestRockHit"),
		TEXT("F6c: fake asteroid hit [metres along the rail from the first spacewalker on a rail, default 2] [heavy] (host; no damage)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || World->GetNetMode() == NM_Client)
			{
				UE_LOG(LogEVA, Warning, TEXT("[EVA] ttm.Eva.TestRockHit runs on the host (server) only."));
				return;
			}
			ACharacter* Walker = TTMEvaWorldFirstOnRail(World);
			const UToTheMoonCharacterMovementComponent* Move = Walker ? Cast<UToTheMoonCharacterMovementComponent>(Walker->GetCharacterMovement()) : nullptr;
			const AGrabRail* Rail = Move ? Move->GetEvaRail() : nullptr;
			UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(World);
			if (!Rail || !Eva)
			{
				UE_LOG(LogEVA, Warning, TEXT("[EVA] ttm.Eva.TestRockHit: nobody is on a rail."));
				return;
			}
			const float Metres = Args.Num() > 0 && Args[0].IsNumeric() ? FCString::Atof(*Args[0]) : 2.0f;
			const bool bHeavy = Args.ContainsByPredicate([](const FString& Arg) { return Arg.Equals(TEXT("heavy"), ESearchCase::IgnoreCase); });
			const FVector HitWorld = Rail->GetPointAt(Move->GetEvaRailDistanceCm() + Metres * 100.0f);
			UE_LOG(LogEVA, Log, TEXT("[EVA] TestRockHit: %s hit %.1f m from %s (no damage)."), bHeavy ? TEXT("heavy") : TEXT("light"),
				FVector::Dist(HitWorld, Walker->GetActorLocation()) / 100.0f, *GetNameSafe(Walker));
			Eva->ServerAsteroidHit(HitWorld, bHeavy, TEXT("TestRockHit"));
		}));

	/** ttm.Eva.TestNearMiss: a fake near miss (sideways shove) for everyone outside. Host only. */
	FAutoConsoleCommandWithWorldAndArgs GTTMEvaWorldTestNearMissCmd(
		TEXT("ttm.Eva.TestNearMiss"),
		TEXT("F6c: fake near-miss shove for every spacewalker on a rail (host)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvaWorldSubsystem* Eva = UEvaWorldSubsystem::Get(World);
			if (!World || World->GetNetMode() == NM_Client || !Eva)
			{
				UE_LOG(LogEVA, Warning, TEXT("[EVA] ttm.Eva.TestNearMiss runs on the host (server) only."));
				return;
			}
			const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(World);
			const FVector Nose = Volume ? Volume->GetNoseDirection() : FVector::ForwardVector;
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Nose).GetSafeNormal();
			Eva->ServerAsteroidNearMiss(Right, TEXT("TestNearMiss"));
		}));

	int16 TTMEvaWorldQuantizeFelt(double Value)
	{
		return static_cast<int16>(FMath::Clamp(FMath::RoundToInt(static_cast<float>(Value) / UEvaWorldSubsystem::FeltStepCmS2), -32767, 32767));
	}
}

UEvaWorldSubsystem* UEvaWorldSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvaWorldSubsystem>() : nullptr;
}

AEvaAirlock* UEvaWorldSubsystem::GetAirlock(const UObject* WorldContextObject)
{
	UEvaWorldSubsystem* Eva = Get(WorldContextObject);
	if (!Eva)
	{
		return nullptr;
	}
	if (AEvaAirlock* Cached = Eva->CachedAirlock.Get())
	{
		return Cached;
	}
	const UWorld* World = Eva->GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - Eva->LastAirlockLookupTime < TTMEvaWorldLocal::TTMEvaWorldAirlockRetrySeconds && Eva->LastAirlockLookupTime >= 0.0)
	{
		return nullptr;
	}
	Eva->LastAirlockLookupTime = Now;
	Eva->CachedAirlock = AEvaAirlock::Get(WorldContextObject);
	return Eva->CachedAirlock.Get();
}

AShipExteriorVolume* UEvaWorldSubsystem::GetRearDoorHatch(const UObject* WorldContextObject)
{
	UEvaWorldSubsystem* Eva = Get(WorldContextObject);
	if (!Eva)
	{
		return nullptr;
	}
	if (AShipExteriorVolume* Cached = Eva->CachedRearDoor.Get())
	{
		return Cached;
	}
	const UWorld* World = Eva->GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - Eva->LastRearDoorLookupTime < TTMEvaWorldLocal::TTMEvaWorldAirlockRetrySeconds && Eva->LastRearDoorLookupTime >= 0.0)
	{
		return nullptr;
	}
	Eva->LastRearDoorLookupTime = Now;
	// Hold mode is the airlock's call (gameplay-coder): it has the rear cargo door as its outer hatch. The exterior volume
	// is only where the door's pawn wall lives.
	const AEvaAirlock* Airlock = GetAirlock(WorldContextObject);
	AShipExteriorVolume* Volume = AShipExteriorVolume::FindFirst(WorldContextObject);
	if (!Airlock || !Airlock->GetOuterDoor() || !Volume)
	{
		return nullptr;
	}
	Eva->CachedRearDoor = Volume;
	// The pawn wall: the volume's PawnBlocker box (by name; the volume keeps it protected)
	for (UActorComponent* Component : Volume->GetComponents())
	{
		if (Component && Component->GetFName() == TEXT("PawnBlocker"))
		{
			Eva->CachedRearDoorPawnWall = Cast<UPrimitiveComponent>(Component);
			break;
		}
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] The hold is the airlock: the hatch is the rear cargo door (%s), pawn wall %s."), *GetNameSafe(Volume),
		Eva->CachedRearDoorPawnWall.IsValid() ? TEXT("found") : TEXT("missing"));
	return Volume;
}

UPrimitiveComponent* UEvaWorldSubsystem::GetRearDoorPawnWall(const UObject* WorldContextObject)
{
	const UEvaWorldSubsystem* Eva = Get(WorldContextObject);
	return Eva && GetRearDoorHatch(WorldContextObject) ? Eva->CachedRearDoorPawnWall.Get() : nullptr;
}

void UEvaWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LastAirlockLookupTime = -1000.0;
	LastRearDoorLookupTime = -1000.0;
}

void UEvaWorldSubsystem::Deinitialize()
{
	if (UShipNavComponent* Nav = BoundNav.Get())
	{
		Nav->OnLaneWallBump.RemoveDynamic(this, &UEvaWorldSubsystem::HandleLaneWallBump);
	}
	if (UMissionDirectorComponent* Director = BoundDirector.Get())
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UEvaWorldSubsystem::HandleMissionStarted);
	}
	Rails.Reset();
	Super::Deinitialize();
}

bool UEvaWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UEvaWorldSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvaWorldSubsystem, STATGROUP_Tickables);
}

// ---- Rails ----

void UEvaWorldSubsystem::RegisterRail(AGrabRail* Rail)
{
	if (Rail && !Rails.Contains(Rail))
	{
		Rails.Add(Rail);
		bRailsDirty = true;
		bRailBoundsDirty = true;
		if (Rails.Num() > 255)
		{
			UE_LOG(LogEVA, Error, TEXT("[EVA] More than 255 grab rails: the extra ones can't be held (one byte on the wire)."));
		}
	}
}

void UEvaWorldSubsystem::UnregisterRail(AGrabRail* Rail)
{
	// Indices of the others must not move during play (they are on the wire): leave a null in its place
	for (TWeakObjectPtr<AGrabRail>& Entry : Rails)
	{
		if (Entry.Get() == Rail)
		{
			Entry.Reset();
		}
	}
	bRailBoundsDirty = true;
}

const FBox& UEvaWorldSubsystem::GetRailBounds() const
{
	if (bRailBoundsDirty)
	{
		bRailBoundsDirty = false;
		RailBounds = FBox(ForceInit);
		for (const TWeakObjectPtr<AGrabRail>& Entry : Rails)
		{
			if (const AGrabRail* Rail = Entry.Get())
			{
				if (Rail->GetCachedBounds().IsValid)
				{
					RailBounds += Rail->GetCachedBounds();
				}
			}
		}
	}
	return RailBounds;
}

void UEvaWorldSubsystem::SortRailsIfNeeded() const
{
	if (!bRailsDirty)
	{
		return;
	}
	bRailsDirty = false;
	// Level-placed rails have the same actor names on every machine: that order is the wire index
	Rails.Sort([](const TWeakObjectPtr<AGrabRail>& A, const TWeakObjectPtr<AGrabRail>& B)
	{
		const AGrabRail* RailA = A.Get();
		const AGrabRail* RailB = B.Get();
		if (!RailA || !RailB)
		{
			return RailA != nullptr;
		}
		return RailA->GetName() < RailB->GetName();
	});
}

const TArray<TWeakObjectPtr<AGrabRail>>& UEvaWorldSubsystem::GetRails() const
{
	SortRailsIfNeeded();
	return Rails;
}

AGrabRail* UEvaWorldSubsystem::GetRail(int32 Index) const
{
	SortRailsIfNeeded();
	return Index >= 0 && Index < 255 && Rails.IsValidIndex(Index) ? Rails[Index].Get() : nullptr;
}

uint8 UEvaWorldSubsystem::GetRailIndex(const AGrabRail* Rail) const
{
	SortRailsIfNeeded();
	for (int32 Index = 0; Index < Rails.Num() && Index < 255; ++Index)
	{
		if (Rails[Index].Get() == Rail)
		{
			return static_cast<uint8>(Index);
		}
	}
	return 255;
}

// ---- Felt push ----

#if !UE_BUILD_SHIPPING
namespace TTMEvaWorldLocal
{
	/** F6e test: a scripted felt push (world +X, cm/s^2) from server time Start for Seconds, on every machine that sets the
	 *  same three values (the headless lag test sets them on the server and the client), so a "hard turn" needs no flight. */
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltCmS2(TEXT("ttm.Eva.TestFeltCmS2"), 0.0f,
		TEXT("F6e test: scripted felt push (world +X, cm/s2) added between ttm.Eva.TestFeltStartS and + ttm.Eva.TestFeltSeconds (server time)."));
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltStartS(TEXT("ttm.Eva.TestFeltStartS"), 0.0f, TEXT("F6e test: scripted felt push start (server world s)."));
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltSeconds(TEXT("ttm.Eva.TestFeltSeconds"), 0.0f, TEXT("F6e test: scripted felt push length (s)."));
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltSpikeCmS2(TEXT("ttm.Eva.TestFeltSpikeCmS2"), 0.0f,
		TEXT("F6e test: a sharp bump (world -X, cm/s2) for 0.25 s, 0.8 s after the scripted push ends (a lane wall bump in the catch)."));
	// The shape of a real hard turn (the 2P trace of 24 Dec 2026): it ramps up, holds, decays, and a manual Cruise leaves a tail
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltRampS(TEXT("ttm.Eva.TestFeltRampS"), 0.0f,
		TEXT("F6e test: the scripted push ramps up from 0 over this long (s, inside TestFeltSeconds)."));
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltDecayS(TEXT("ttm.Eva.TestFeltDecayS"), 0.0f,
		TEXT("F6e test: after TestFeltSeconds the push decays to TestFeltTailCmS2 over this long (s)."));
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltTailCmS2(TEXT("ttm.Eva.TestFeltTailCmS2"), 0.0f,
		TEXT("F6e test: the leftover push after the decay (cm/s2, world +X), like a manual Cruise slowing down."));
	TAutoConsoleVariable<float> CVarTTMEvaWorldTestFeltTailSeconds(TEXT("ttm.Eva.TestFeltTailSeconds"), 0.0f,
		TEXT("F6e test: how long the tail lasts after the decay (s)."));

	float TTMEvaWorldTestFeltShapeX(float Push, double Now, double Start, double End);

	float TTMEvaWorldTestFeltX(const UObject* WorldContextObject)
	{
		const float Push = CVarTTMEvaWorldTestFeltCmS2.GetValueOnGameThread();
		const UWorld* World = Push != 0.0f && WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		if (!GameState)
		{
			return 0.0f;
		}
		const double Now = GameState->GetServerWorldTimeSeconds();
		const double Start = CVarTTMEvaWorldTestFeltStartS.GetValueOnGameThread();
		const double End = Start + CVarTTMEvaWorldTestFeltSeconds.GetValueOnGameThread();
		// The bump rides on top of the push's shape (it used to replace it, so with no bump set it cut the push for 0.25 s)
		const float Bump = Now >= End + 0.8 && Now < End + 1.05 ? -CVarTTMEvaWorldTestFeltSpikeCmS2.GetValueOnGameThread() : 0.0f;
		return Bump + TTMEvaWorldTestFeltShapeX(Push, Now, Start, End);
	}

	float TTMEvaWorldTestFeltShapeX(float Push, double Now, double Start, double End)
	{
		const double Ramp = FMath::Max(0.0f, CVarTTMEvaWorldTestFeltRampS.GetValueOnGameThread());
		const double Decay = FMath::Max(0.0f, CVarTTMEvaWorldTestFeltDecayS.GetValueOnGameThread());
		const float Tail = CVarTTMEvaWorldTestFeltTailCmS2.GetValueOnGameThread();
		const double TailEnd = End + Decay + FMath::Max(0.0f, CVarTTMEvaWorldTestFeltTailSeconds.GetValueOnGameThread());
		if (Now < Start || Now >= TailEnd)
		{
			return 0.0f;
		}
		if (Now < End)
		{
			return Ramp > 0.0 && Now < Start + Ramp ? Push * static_cast<float>((Now - Start) / Ramp) : Push;
		}
		if (Now < End + Decay)
		{
			return FMath::Lerp(Push, Tail, static_cast<float>((Now - End) / Decay));
		}
		return Tail;
	}
}
#endif

void UEvaWorldSubsystem::GetLocalFeltQ(const UObject* WorldContextObject, int16& OutX, int16& OutY)
{
	OutX = 0;
	OutY = 0;
	FVector Felt = FVector::ZeroVector;
	if (const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject))
	{
		Felt = Nav->GetFeltPushWorldCmS2();
	}
#if !UE_BUILD_SHIPPING
	Felt.X += TTMEvaWorldLocal::TTMEvaWorldTestFeltX(WorldContextObject);
#endif
	OutX = TTMEvaWorldLocal::TTMEvaWorldQuantizeFelt(Felt.X);
	OutY = TTMEvaWorldLocal::TTMEvaWorldQuantizeFelt(Felt.Y);
}

void UEvaWorldSubsystem::ServerResolveClientFelt(int16& InOutX, int16& InOutY, float WindowSeconds) const
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	int32 MinX = TNumericLimits<int32>::Max();
	int32 MaxX = TNumericLimits<int32>::Lowest();
	int32 MinY = MinX;
	int32 MaxY = MaxX;
	for (const FFeltSample& Sample : FeltHistory)
	{
		if (Sample.Time >= Now - WindowSeconds)
		{
			MinX = FMath::Min<int32>(MinX, Sample.X);
			MaxX = FMath::Max<int32>(MaxX, Sample.X);
			MinY = FMath::Min<int32>(MinY, Sample.Y);
			MaxY = FMath::Max<int32>(MaxY, Sample.Y);
		}
	}
	if (MinX > MaxX)
	{
		// No nav (no felt push anywhere): none
		InOutX = 0;
		InOutY = 0;
		return;
	}
	if (MinX == 0 && MaxX == 0 && MinY == 0 && MaxY == 0)
	{
		// Flying straight (no push anywhere in the window, which is longer than the client's view lags): no slack, so a
		// modified client gets no free thrust. A client a little behind the server still saw zero over this window.
		InOutX = 0;
		InOutY = 0;
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	auto Widen = [&T](int32 Low, int32 High)
	{
		const float Size = FMath::Max(FMath::Abs(Low), FMath::Abs(High)) * FeltStepCmS2;
		return FMath::CeilToInt((T.FeltToleranceCmS2 + T.FeltToleranceFraction * Size) / FeltStepCmS2);
	};
	const int32 PadX = Widen(MinX, MaxX);
	const int32 PadY = Widen(MinY, MaxY);
	InOutX = static_cast<int16>(FMath::Clamp<int32>(InOutX, MinX - PadX, MaxX + PadX));
	InOutY = static_cast<int16>(FMath::Clamp<int32>(InOutY, MinY - PadY, MaxY + PadY));
}

// ---- Tick ----

void UEvaWorldSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();

	// Felt history (the value every machine's moves carry)
	FFeltSample Sample;
	Sample.Time = Now;
	GetLocalFeltQ(this, Sample.X, Sample.Y);
	if (UShipNavComponent::Get(this))
	{
		FeltHistory.Add(Sample);
	}
	int32 Expired = 0;
	while (Expired < FeltHistory.Num() && FeltHistory[Expired].Time < Now - TTMEvaWorldLocal::TTMEvaWorldFeltHistorySeconds)
	{
		++Expired;
	}
	if (Expired > 0)
	{
		FeltHistory.RemoveAt(0, Expired, EAllowShrinking::No);
	}

	ServerBindHooks();
	ServerUpdateGripBreak(Now);
	ServerUpdateArrivalSetDown();
}

void UEvaWorldSubsystem::ServerBindHooks()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if ((BoundNav.IsValid() && BoundDirector.IsValid()) || Now - LastBindAttemptTime < TTMEvaWorldLocal::TTMEvaWorldBindRetrySeconds)
	{
		return;
	}
	LastBindAttemptTime = Now;
	if (!BoundNav.IsValid())
	{
		if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			Nav->OnLaneWallBump.AddUniqueDynamic(this, &UEvaWorldSubsystem::HandleLaneWallBump);
			BoundNav = Nav;
		}
	}
	if (!BoundDirector.IsValid())
	{
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddUniqueDynamic(this, &UEvaWorldSubsystem::HandleMissionStarted);
			BoundDirector = Director;
		}
	}
}

void UEvaWorldSubsystem::ServerUpdateGripBreak(double Now)
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	// The nav's own hard-manoeuvre rule (side and fore/aft levels, re-armed under 70 %, never on AUTO) with the EVA numbers
	const FVector Ship = Nav->GetFeltPushShipCmS2();
	const float SideLevel = T.GripBreakCmS2 > KINDA_SMALL_NUMBER ? FMath::Abs(static_cast<float>(Ship.Y)) / T.GripBreakCmS2 : 0.0f;
	const float ForeAftLevel = T.GripBreakForeAftCmS2 > KINDA_SMALL_NUMBER ? FMath::Abs(static_cast<float>(Ship.X)) / T.GripBreakForeAftCmS2 : 0.0f;
	const float Level = FMath::Max(SideLevel, ForeAftLevel);
	if (Level < T.GripBreakRearmFraction)
	{
		bGripBreakArmed = true;
	}
	if (!bGripBreakArmed || Level <= 1.0f || Nav->IsAutopilotOn() || Now - LastGripBreakTime < T.ShakeCooldownSeconds)
	{
		return;
	}
	bGripBreakArmed = false;
	LastGripBreakTime = Now;
	const FVector World = Nav->GetFeltPushWorldCmS2();
	const float Speed = FMath::Clamp(static_cast<float>(World.Size()) * T.GripBreakThrowSeconds, T.GripBreakMinThrowCmS, T.FloatMaxSpeedCmS);
	ServerThrowOffRails(World.GetSafeNormal() * Speed, 0.0f,
		SideLevel >= ForeAftLevel ? TEXT("hard manoeuvre (bank)") : TEXT("hard manoeuvre (throttle slam)"));
}

void UEvaWorldSubsystem::HandleLaneWallBump(float SidewaysSpeedMs)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || SidewaysSpeedMs <= 0.0f)
	{
		return;
	}
	// Straight off the hull (TryGripBreak adds the rail's out on top of the push; here the push is all "out")
	ServerThrowOffRails(FVector::ZeroVector, UEvaPhysicsSettings::GetTuning().LaneBumpThrowCmS, TEXT("lane wall bump"), true);
}

int32 UEvaWorldSubsystem::ServerThrowOffRails(const FVector& PushCmS, float OutwardCmS, const TCHAR* Why, bool bHazard)
{
	int32 Thrown = 0;
	int32 Held = 0;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(It->GetCharacterMovement());
		if (!Move || !Move->IsOnRail())
		{
			continue;
		}
		FVector Push = PushCmS;
		if (OutwardCmS > 0.0f)
		{
			if (const AGrabRail* Rail = Move->GetEvaRail())
			{
				Push += Rail->GetOutAt(Move->GetEvaRailDistanceCm()) * OutwardCmS;
			}
		}
		if (Move->TryGripBreak(Push, Why))
		{
			++Thrown;
			if (bHazard)
			{
				TTMEvaWorldLocal::TTMEvaWorldReportShakenOff(*It, Push);
			}
		}
		else
		{
			++Held;
		}
	}
	if (Thrown + Held > 0)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: %d spacewalker(s) thrown off, %d held on (braced)."), Why, Thrown, Held);
	}
	return Thrown;
}

int32 UEvaWorldSubsystem::ServerAsteroidHit(const FVector& HitWorld, bool bHeavy, const TCHAR* ZoneName)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 0;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	if (T.AsteroidShakeRadiusCm <= 0.0f)
	{
		return 0;
	}
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Hazards);
	const float Speed = bHeavy ? T.AsteroidShakeHeavyCmS : T.AsteroidShakeLightCmS;
	int32 Thrown = 0;
	int32 Held = 0;
	int32 Far = 0;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(It->GetCharacterMovement());
		if (!Move || !Move->IsOnRail())
		{
			continue;
		}
		const FVector Centre = It->GetActorLocation();
		const float Distance = static_cast<float>(FVector::Dist(Centre, HitWorld));
		if (Distance > T.AsteroidShakeRadiusCm)
		{
			++Far;
			continue;
		}
		// Away from the hit (straight out of the rail when the hit is right under the hands)
		FVector Away = (Centre - HitWorld).GetSafeNormal();
		if (Away.IsNearlyZero())
		{
			const AGrabRail* Rail = Move->GetEvaRail();
			Away = Rail ? Rail->GetOutAt(Move->GetEvaRailDistanceCm()) : FVector::UpVector;
		}
		const FVector Push = Away * Speed;
		const FString Why = FString::Printf(TEXT("asteroid hit on %s %.1f m away"), ZoneName ? ZoneName : TEXT("the hull"), Distance / 100.0f);
		if (Move->TryGripBreak(Push, *Why))
		{
			++Thrown;
			TTMEvaWorldLocal::TTMEvaWorldReportShakenOff(*It, Push);
		}
		else
		{
			++Held;
		}
	}
	if (Thrown + Held > 0)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] Asteroid %s hit on %s: %d spacewalker(s) shaken off, %d held on (braced or cooling down), %d out of the %.1f m radius."),
			bHeavy ? TEXT("HEAVY") : TEXT("light"), ZoneName ? ZoneName : TEXT("the hull"), Thrown, Held, Far, T.AsteroidShakeRadiusCm / 100.0f);
	}
	return Thrown;
}

int32 UEvaWorldSubsystem::ServerAsteroidNearMiss(const FVector& ShoveDirectionWorld, const TCHAR* Why)
{
	const UWorld* World = GetWorld();
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	if (!World || World->GetNetMode() == NM_Client || T.NearMissShakeCmS <= 0.0f)
	{
		return 0;
	}
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Hazards);
	const FVector Direction = ShoveDirectionWorld.GetSafeNormal();
	// The ship lurches one way: the spacewalker's body goes the other (like the felt push of a hard turn)
	return ServerThrowOffRails(Direction * T.NearMissShakeCmS, 0.0f, Why, true);
}

void UEvaWorldSubsystem::ServerUpdateArrivalSetDown()
{
	const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	const bool bBraking = Volume && Volume->IsDockingBraking();
	const bool bStarted = bBraking && !bLastDockingBraking;
	bLastDockingBraking = bBraking;
	if (!bStarted)
	{
		return;
	}
	int32 Slot = 0;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		UEvaTetherComponent* Tether = UEvaTetherComponent::Get(*It);
		if (Tether && Tether->IsArrivalReeling() && UEvaTetherComponent::IsOutside(*It))
		{
			Tether->ServerSetDownInAirlock(Slot++);
		}
	}
}

void UEvaWorldSubsystem::HandleMissionStarted(EMissionRunType RunType)
{
	// A new run: every line back on its reel (the airlock resets the room and the hatch itself)
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (UEvaTetherComponent* Tether = UEvaTetherComponent::Get(*It))
		{
			Tether->ServerUnclip(TEXT("MissionStart"));
		}
	}
	bGripBreakArmed = true;
	FeltHistory.Reset();
}
