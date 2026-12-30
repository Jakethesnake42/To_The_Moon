// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxGun.h"
#include "Flight/PillboxTurret.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipDockingTypes.h"
#include "Flight/ShipExteriorRoot.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

namespace TTMPillboxGunLocal
{
	/** The newest shot time the server takes ahead of its own clock (s): the gunner's clock estimate runs a little ahead. */
	constexpr double PillboxGunFutureSlackS = 0.05;

	/** Bolts drawn at once on one machine (5/s for 0.75 s is 4; watchers can bunch). */
	constexpr int32 PillboxGunMaxBolts = 16;

	/** A wrap-safe "a is newer than b" for the uint16 shot sequence. */
	bool PillboxGunSeqNewer(uint16 A, uint16 B)
	{
		return static_cast<int16>(static_cast<uint16>(A - B)) > 0;
	}

	double PillboxGunRealNow(const UWorld* World)
	{
		return World ? World->GetRealTimeSeconds() : FPlatformTime::Seconds();
	}

	/** The trigger's rate rule, on both sides: a bucket refilled at PerSecond, Burst deep. True when it holds a bolt; the
	 *  caller takes it (Tokens -= 1) once the shot goes. */
	bool PillboxGunRateRefill(float& Tokens, double& LastTime, double Now, float PerSecond, float Burst)
	{
		Tokens = FMath::Min(Burst, Tokens + static_cast<float>(FMath::Max(0.0, Now - LastTime)) * PerSecond);
		LastTime = Now;
		return Tokens >= 1.0f;
	}

	const TCHAR* PillboxGunRefusalName(EPillboxShotRefusal Refusal)
	{
		switch (Refusal)
		{
		case EPillboxShotRefusal::None: return TEXT("taken");
		case EPillboxShotRefusal::NotGunner: return TEXT("not the gunner");
		case EPillboxShotRefusal::Safe: return TEXT("SAFE");
		case EPillboxShotRefusal::Overheated: return TEXT("overheated");
		case EPillboxShotRefusal::Rate: return TEXT("too fast");
		case EPillboxShotRefusal::Stale: return TEXT("stale");
		case EPillboxShotRefusal::Duplicate: return TEXT("a replay");
		case EPillboxShotRefusal::Aim: return TEXT("aim off");
		case EPillboxShotRefusal::NoField: return TEXT("no field");
		default: return TEXT("?");
		}
	}
}

UPillboxGunComponent::UPillboxGunComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(true);
	BoltMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Pillbox_Bolt")));
}

void UPillboxGunComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UPillboxGunComponent, HeatQ);
	DOREPLIFETIME(UPillboxGunComponent, bOverheatedRep);
	DOREPLIFETIME(UPillboxGunComponent, ShotCounter);
	DOREPLIFETIME(UPillboxGunComponent, bArmed);
	DOREPLIFETIME(UPillboxGunComponent, OverheatEndServerTime);
}

void UPillboxGunComponent::BeginPlay()
{
	Super::BeginPlay();
	BotStream.Initialize(0x9177);
	RateTokens = RateBurst;
	// A late joiner's first counter is history: only later steps draw bolts
	ShownShotCounter = ShotCounter;
	bShotCounterSeen = true;
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddDynamic(this, &UPillboxGunComponent::HandleMissionStarted);
		}
	}
	if (AActor* Owner = GetOwner(); Owner && Owner->GetNetMode() != NM_DedicatedServer)
	{
		BoltIsm = NewObject<UInstancedStaticMeshComponent>(Owner, TEXT("PillboxBolts"));
		BoltIsm->SetUsingAbsoluteLocation(true);
		BoltIsm->SetUsingAbsoluteRotation(true);
		BoltIsm->SetUsingAbsoluteScale(true);
		BoltIsm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BoltIsm->SetCastShadow(false);
		BoltIsm->SetupAttachment(Owner->GetRootComponent());
		BoltIsm->RegisterComponent();
		BoltIsm->SetWorldTransform(FTransform::Identity);
		if (UStaticMesh* Mesh = BoltMeshAsset.LoadSynchronous())
		{
			BoltIsm->SetStaticMesh(Mesh);
		}
	}
}

UPillboxGunComponent* UPillboxGunComponent::Get(const UObject* WorldContextObject)
{
	const APillboxTurret* Turret = APillboxTurret::Get(WorldContextObject);
	return Turret ? Turret->GetGun() : nullptr;
}

APillboxTurret* UPillboxGunComponent::GetTurret() const
{
	return Cast<APillboxTurret>(GetOwner());
}

double UPillboxGunComponent::ServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

// ---------------------------------------------------------------------------------------------------------------------
// Heat (one model: the server's and the gunner's prediction)

void UPillboxGunComponent::StepHeat(FPillboxHeat& State, double Now, float DeltaSeconds, float CoolDelay, float CoolRate, float AfterLock, bool& bOutLockEnded)
{
	bOutLockEnded = false;
	if (State.bOverheated)
	{
		if (Now >= State.LockEndTime)
		{
			State.bOverheated = false;
			State.Heat = AfterLock;
			State.LastShotTime = Now - CoolDelay;	// it cools from the end of the lock on
			bOutLockEnded = true;
		}
		return;
	}
	if (Now - State.LastShotTime >= CoolDelay)
	{
		State.Heat = FMath::Max(0.0f, State.Heat - CoolRate * DeltaSeconds);
	}
}

void UPillboxGunComponent::AddShotHeat(FPillboxHeat& State, double Now) const
{
	State.Heat = FMath::Min(1.0f, State.Heat + HeatPerBolt);
	State.LastShotTime = Now;
	if (State.Heat >= 1.0f - KINDA_SMALL_NUMBER)
	{
		State.Heat = 1.0f;
		State.bOverheated = true;
		State.LockEndTime = Now + OverheatLockSeconds;
	}
}

float UPillboxGunComponent::GetHeat01() const
{
	if (bLocalActive)
	{
		return LocalHeat.Heat;
	}
	return static_cast<float>(HeatQ) / 255.0f;
}

bool UPillboxGunComponent::IsOverheated() const
{
	return bLocalActive ? LocalHeat.bOverheated : bOverheatedRep;
}

float UPillboxGunComponent::GetOverheatSecondsLeft() const
{
	if (bLocalActive)
	{
		return LocalHeat.bOverheated ? static_cast<float>(FMath::Max(0.0, LocalHeat.LockEndTime - ServerNow())) : 0.0f;
	}
	return bOverheatedRep ? static_cast<float>(FMath::Max(0.0, static_cast<double>(OverheatEndServerTime) - ServerNow())) : 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// The shot

FVector UPillboxGunComponent::TurretAimToWorld(float YawDeg, float PitchDeg) const
{
	const APillboxTurret* Turret = GetTurret();
	const FVector Local = FRotator(PitchDeg, YawDeg, 0.0f).Vector();
	return Turret ? Turret->GetActorQuat().RotateVector(Local) : Local;
}

bool UPillboxGunComponent::MakeShotQuery(const FVector& AimDirWorld, double ShotServerTime, FAsteroidShotQuery& OutQuery) const
{
	const APillboxTurret* Turret = GetTurret();
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this);
	if (!Turret || !Field || !Exterior)
	{
		return false;
	}
	// The drawn rocks live in the frame of the field's draw actor, which stands at the exterior pivot
	const FTransform Pivot = Exterior->GetShipPivotTransform();
	OutQuery.ShotServerTime = ShotServerTime;
	OutQuery.EyeLocalCm = Pivot.InverseTransformPositionNoScale(Turret->GetGunnerEyeWorld());
	OutQuery.AimDirLocal = Pivot.InverseTransformVectorNoScale(AimDirWorld.GetSafeNormal());
	OutQuery.BoltSpeedMs = BoltSpeedMs;
	OutQuery.RangeM = BoltRangeM;
	OutQuery.AimHelpM = AimHelpM;
	Field->GetDrawCompression(OutQuery.TrueDistanceCm, OutQuery.MaxDrawDistanceCm, OutQuery.NavToWorldScale);
	return true;
}

bool UPillboxGunComponent::ServerComputeArmed() const
{
	const APillboxTurret* Turret = GetTurret();
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Turret || !Turret->IsFittedHere() || !Launch || !Nav || !Launch->IsExteriorSpace())
	{
		return false;
	}
	const FShipNavNetState& State = Nav->GetRenderState();
	switch (State.Mode)
	{
	case EShipNavMode::Ascent:
	case EShipNavMode::Flight:
		return true;
	case EShipNavMode::Docking:
		return State.DockPhase != EShipDockPhase::Latched;
	default:
		return false;
	}
}

EPillboxShotRefusal UPillboxGunComponent::ServerHandleShot(APlayerController* PC, uint16 Seq, double ShotServerTime, uint16 AimYawQ, uint16 AimPitchQ)
{
	using namespace TTMPillboxGunLocal;

	APillboxTurret* Turret = GetTurret();
	UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Turret)
	{
		return EPillboxShotRefusal::NotGunner;
	}
	auto Refuse = [this, PC](EPillboxShotRefusal Why, const FString& Detail)
	{
		++Stats.Refused[FMath::Clamp(static_cast<int32>(Why), 0, 9)];
		UE_LOG(LogPillbox, Verbose, TEXT("[Pillbox] Shot refused (%s): %s %s"), *GetNameSafe(PC ? PC->PlayerState : nullptr),
			PillboxGunRefusalName(Why), *Detail);
		return Why;
	};

	// The seat (the bot shoots for nobody; the debug "fire" for the seated gunner only)
	const bool bBotShot = PC == nullptr && bBot;
	if (!bBotShot && (!PC || !PC->GetPawn() || !Turret->GetGunnerSeat() || Turret->GetGunnerSeat()->GetSeatedPawn() != PC->GetPawn()))
	{
		return Refuse(EPillboxShotRefusal::NotGunner, FString());
	}
	if (!bArmed)
	{
		return Refuse(EPillboxShotRefusal::Safe, FString());
	}
	if (ServerHeat.bOverheated)
	{
		return Refuse(EPillboxShotRefusal::Overheated, FString());
	}

	// No replays: each shot's sequence must be newer than the last taken from this sender (a debug fire has none)
	const bool bNoSeq = bDebugShotNoSeq;
	bDebugShotNoSeq = false;
	if (!bBotShot && !bNoSeq)
	{
		if (SeqOwner.Get() != PC)
		{
			SeqOwner = PC;
			bSeqValid = false;
		}
		if (bSeqValid && !PillboxGunSeqNewer(Seq, LastSeq))
		{
			return Refuse(EPillboxShotRefusal::Duplicate, FString::Printf(TEXT("seq %u after %u"), Seq, LastSeq));
		}
	}

	// The rate: the gunner's bucket rule, with slack (BoltsPerSecond + RateSlack, RateBurst deep); the bolt is taken
	// from it further down, once the shot passes every check
	const double Now = ServerNow();
	if (!PillboxGunRateRefill(RateTokens, RateLastTime, Now, BoltsPerSecond * (1.0f + RateSlack), FMath::Max(RateBurst, LocalRateBurst)))
	{
		return Refuse(EPillboxShotRefusal::Rate, FString::Printf(TEXT("%.2f tokens"), RateTokens));
	}

	// The shot time: never ahead of now, at most RewindMaxSeconds back (clamped), refused when far older
	const double Age = Now - ShotServerTime;
	if (!FMath::IsFinite(ShotServerTime) || Age > RewindMaxSeconds + StaleSlackSeconds || Age < -PillboxGunFutureSlackS)
	{
		return Refuse(EPillboxShotRefusal::Stale, FString::Printf(TEXT("%.3f s old"), Age));
	}
	double ShotTime = FMath::Clamp(ShotServerTime, Now - RewindMaxSeconds, Now);
	if (ShotTime != ShotServerTime && Age > 0.0)
	{
		++Stats.Clamped;
	}

	// The aim: the seat's look limits and the collar, and near the last aim the gunner sent (a cheat can't fire where it
	// isn't looking)
	FPillboxAimNet AimNet;
	AimNet.YawQ = AimYawQ;
	AimNet.PitchQ = AimPitchQ;
	const float Yaw = AimNet.GetYawDeg();
	float Pitch = AimNet.GetPitchDeg();
	const APillboxGunnerSeat* Seat = Turret->GetGunnerSeat();
	const float PitchMax = Seat ? Seat->GetPitchMaxDeg() : 85.0f;
	Pitch = FMath::Clamp(Pitch, Turret->GetBarrelPitchFloorDeg(Yaw), PitchMax);
	if (!bBotShot)
	{
		float LastYaw = 0.0f;
		float LastPitch = 0.0f;
		Turret->GetLatestAimDeg(LastYaw, LastPitch);
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(
			FRotator(Pitch, Yaw, 0.0f).Vector(), FRotator(LastPitch, LastYaw, 0.0f).Vector()), -1.0, 1.0)));
		if (Off > AimToleranceDeg)
		{
			return Refuse(EPillboxShotRefusal::Aim, FString::Printf(TEXT("%.0f deg from the last aim"), Off));
		}
	}

	// Taken: the bolt leaves (heat, the counter the watchers draw from), whatever it meets
	RateTokens -= 1.0f;
	if (!bBotShot && !bNoSeq)
	{
		LastSeq = Seq;
		bSeqValid = true;
	}
	const bool bWasOverheated = ServerHeat.bOverheated;
	AddShotHeat(ServerHeat, Now);
	if (!bWasOverheated && ServerHeat.bOverheated)
	{
		bOverheatedRep = true;
		OverheatEndServerTime = static_cast<float>(ServerHeat.LockEndTime);
		ShowOverheat(true);
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] OVERHEAT: locked %.1f s."), OverheatLockSeconds);
	}
	HeatQ = static_cast<uint8>(FMath::RoundToInt(ServerHeat.Heat * 255.0f));
	++ShotCounter;
	bServerRightBarrel = !bServerRightBarrel;
	++Stats.Taken;
	Stats.MaxShotAgeS = FMath::Max(Stats.MaxShotAgeS, static_cast<float>(Age));
	Stats.SumShotAgeS += static_cast<float>(Age);
	GetOwner()->ForceNetUpdate();

	// The host's own bolt is drawn by LocalTryFire; the bot's and a remote client gunner's here (the listen host's screen:
	// OnRep_ShotCounter never runs on the server) [gameplay-coder, 30 Dec: the host saw no bolt and heard no zap]
	const FVector AimWorld = TurretAimToWorld(Yaw, Pitch);
	const bool bRemoteGunnerShot = !bBotShot && PC && !PC->IsLocalController();
	if ((bBotShot || bRemoteGunnerShot) && GetOwner()->GetNetMode() != NM_DedicatedServer)
	{
		AddBolt(AimWorld, bServerRightBarrel, BoltRangeM / FMath::Max(BoltSpeedMs, 1.0f));
		BroadcastShotFired(bServerRightBarrel);
	}

	// The shot test, in what the gunner drew: the ship rewound to the shot time, the rocks where they were then
	if (!Field || !Nav)
	{
		return EPillboxShotRefusal::None;
	}
	FAsteroidShipPose Pose;
	double PoseTime = ShotTime;
	if (!Nav->GetRewoundPose(ShotTime, Pose.Position, Pose.Rotation, Pose.Velocity, PoseTime))
	{
		return EPillboxShotRefusal::None;
	}
	FAsteroidShotQuery Query;
	if (!MakeShotQuery(AimWorld, PoseTime, Query))
	{
		return EPillboxShotRefusal::None;
	}
	FAsteroidShotHit Hit;
	if (Field->TraceShot(Query, Pose, Hit))
	{
		++Stats.Hits;
		EAsteroidBustKind Kind = EAsteroidBustKind::Shatter;
		bool bSave = false;
		if (Field->ServerApplyBoltHit(Hit, Pose, PoseTime, MediumHits, Kind, bSave))
		{
			++Stats.Busts;
		}
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Shot %u (%s, %.0f ms old%s): HIT #%d at %.0f m."), Seq,
			bBotShot ? TEXT("bot") : *GetNameSafe(PC ? PC->PlayerState : nullptr), Age * 1000.0, ShotTime != ShotServerTime ? TEXT(", clamped") : TEXT(""),
			Hit.RockIndex, Hit.TrueDistanceM);
	}
	else
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Shot %u (%s, %.0f ms old%s): miss (aim %.1f/%.1f)."), Seq,
			bBotShot ? TEXT("bot") : *GetNameSafe(PC ? PC->PlayerState : nullptr), Age * 1000.0, ShotTime != ShotServerTime ? TEXT(", clamped") : TEXT(""),
			Yaw, Pitch);
	}
	return EPillboxShotRefusal::None;
}

EPillboxFireResult UPillboxGunComponent::LocalTryFire(APlayerController* PC, FVector AimDirWorld)
{
	APillboxTurret* Turret = GetTurret();
	if (!Turret || !Turret->IsFittedHere())
	{
		return EPillboxFireResult::NotFitted;
	}
	if (!PC || !PC->IsLocalController() || !PC->GetPawn() || !Turret->GetGunnerSeat() || Turret->GetGunnerSeat()->GetSeatedPawn() != PC->GetPawn())
	{
		return EPillboxFireResult::NotGunner;
	}
	if (!bArmed)
	{
		return EPillboxFireResult::Safe;
	}
	const double Now = ServerNow();
	if (!bLocalActive)
	{
		// Start the prediction from the server's state
		bLocalActive = true;
		LocalHeat.Heat = static_cast<float>(HeatQ) / 255.0f;
		// The server's lock only while it still runs (a lock that ended a moment ago is still true here for a round trip)
		LocalHeat.bOverheated = bOverheatedRep && static_cast<double>(OverheatEndServerTime) > Now;
		LocalHeat.LockEndTime = OverheatEndServerTime;
	}
	if (LocalHeat.bOverheated)
	{
		return EPillboxFireResult::Overheated;
	}
	// The rate: the same bucket rule as the server, stricter (on this machine's own steady clock: the server-time estimate
	// can step when it is corrected)
	const double RealFireNow = TTMPillboxGunLocal::PillboxGunRealNow(GetWorld());
	if (!TTMPillboxGunLocal::PillboxGunRateRefill(LocalRateTokens, LocalRateLastReal, RealFireNow, FMath::Max(BoltsPerSecond, 0.5f), LocalRateBurst))
	{
		return EPillboxFireResult::Cooldown;
	}
	LocalRateTokens -= 1.0f;

	// The aim in the turret frame (what the server checks against the look limits)
	const FVector AimLocal = Turret->GetActorQuat().UnrotateVector(AimDirWorld.GetSafeNormal());
	const FRotator AimRot = AimLocal.Rotation();
	const uint16 YawQ = FPillboxAimNet::QuantizeYaw(FMath::Fmod(AimRot.Yaw + 360.0f, 360.0f));
	const uint16 PitchQ = FPillboxAimNet::QuantizePitch(AimRot.Pitch);
	FPillboxAimNet Quantized;
	Quantized.YawQ = YawQ;
	Quantized.PitchQ = PitchQ;
	const float PitchClamped = FMath::Clamp(Quantized.GetPitchDeg(), Turret->GetBarrelPitchFloorDeg(Quantized.GetYawDeg()),
		Turret->GetGunnerSeat()->GetPitchMaxDeg());
	const FVector AimWorld = TurretAimToWorld(Quantized.GetYawDeg(), PitchClamped);
	// The aim goes first on the same channel: the server checks the shot against it (a flick then the trigger)
	Turret->SendLocalAimNow(PC, Quantized.GetYawDeg(), Quantized.GetPitchDeg());

	const bool bWasOverheated = LocalHeat.bOverheated;
	AddShotHeat(LocalHeat, Now);
	if (!bWasOverheated && LocalHeat.bOverheated)
	{
		ShowOverheat(true);
	}
	bLocalRightBarrel = !bLocalRightBarrel;
	++LocalUnackedShots;
	LocalLastFireReal = RealFireNow;
	AddBolt(AimWorld, bLocalRightBarrel, BoltRangeM / FMath::Max(BoltSpeedMs, 1.0f));
	BroadcastShotFired(bLocalRightBarrel);

	// The predicted spark: the same shot test on what this machine draws now. Skipped when the shot will reach the server
	// too old to count (the drawn moment + half the round trip past the rewind limit and its slack): the bolt still flies,
	// but no spark promises a hit that can't count
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	const double ShotTime = Field ? Field->GetRenderServerTime() : Now;
	const APlayerState* ShooterState = PC->PlayerState;
	const double OneWayS = GetOwner()->HasAuthority() || !ShooterState ? 0.0 : 0.0005 * static_cast<double>(ShooterState->GetPingInMilliseconds());
	const bool bTooOldToCount = (Now - ShotTime) + OneWayS > static_cast<double>(RewindMaxSeconds + StaleSlackSeconds);
	++PredictedShots;
	FAsteroidShipPose Pose;
	FAsteroidShotQuery Query;
	FAsteroidShotHit Hit;
	if (bTooOldToCount)
	{
		++SkippedSparks;
	}
	else if (Field && Field->GetRenderShipPose(Pose) && MakeShotQuery(AimWorld, ShotTime, Query) && Field->TraceShot(Query, Pose, Hit))
	{
		++PredictedHits;
		const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this);
		const FVector SparkWorld = Exterior ? Exterior->GetShipPivotTransform().TransformPositionNoScale(Hit.DrawnLocalCm) : FVector::ZeroVector;
		OnPredictedSpark.Broadcast(Hit.RockIndex, SparkWorld);
	}

	++LocalSeq;
	if (GetOwner()->HasAuthority())
	{
		ServerHandleShot(PC, LocalSeq, ShotTime, YawQ, PitchQ);
	}
	else if (AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(PC))
	{
		TTMPC->ServerPillboxFire(LocalSeq, ShotTime, YawQ, PitchQ);
	}
	return EPillboxFireResult::Fired;
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UPillboxGunComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const double Now = ServerNow();
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (Owner->HasAuthority())
	{
		const bool bArmedNow = ServerComputeArmed();
		if (bArmedNow != bArmed)
		{
			bArmed = bArmedNow;
			UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Gun %s."), bArmed ? TEXT("ARMED") : TEXT("on SAFE"));
			Owner->ForceNetUpdate();
		}
		bool bLockEnded = false;
		StepHeat(ServerHeat, Now, DeltaTime, CoolDelaySeconds, CoolPerSecond, HeatAfterLock, bLockEnded);
		if (ServerHeat.bOverheated)
		{
			Stats.OverheatedSeconds += DeltaTime;
		}
		if (bLockEnded)
		{
			bOverheatedRep = false;
			ShowOverheat(false);
			UE_LOG(LogPillbox, Log, TEXT("[Pillbox] The overheat lock ends (heat %.0f %%)."), ServerHeat.Heat * 100.0f);
			Owner->ForceNetUpdate();
		}
		const uint8 NewHeatQ = static_cast<uint8>(FMath::RoundToInt(ServerHeat.Heat * 255.0f));
		if (NewHeatQ != HeatQ)
		{
			HeatQ = NewHeatQ;
		}
		if (bBot)
		{
			TickBot(DeltaTime);
		}
	}

	// The gunner's prediction: runs while this machine's player is seated, else follows the server
	const APillboxTurret* Turret = GetTurret();
	const bool bLocalGunner = Turret && Turret->GetGunnerSeat() && Turret->GetGunnerSeat()->IsLocalPilot();
	if (bLocalActive && !bLocalGunner)
	{
		bLocalActive = false;
		LocalUnackedShots = 0;
		// Back to the replicated state: a lock only predicted here, or one a restart cut short, must not stay shown (the
		// next real overheat would then bring no steam, hiss or bark)
		ShowOverheat(bOverheatedRep);
	}
	if (bLocalActive)
	{
		bool bLockEnded = false;
		StepHeat(LocalHeat, Now, DeltaTime, CoolDelaySeconds, CoolPerSecond, HeatAfterLock, bLockEnded);
		if (bLockEnded && !Owner->HasAuthority() && bOverheatedRep && static_cast<double>(OverheatEndServerTime) > Now)
		{
			// The predicted lock ran out before the server's (which began a one-way trip later): the same lock, held on
			// quietly to the server's end, so the trigger doesn't come back for shots the server would refuse
			LocalHeat.bOverheated = true;
			LocalHeat.Heat = 1.0f;
			LocalHeat.LockEndTime = OverheatEndServerTime;
		}
		else if (bLockEnded)
		{
			ShowOverheat(false);
		}
		// Pulled back to the server's: its overheat wins; otherwise, a round trip after the last shot, its heat
		const double RealNow = TTMPillboxGunLocal::PillboxGunRealNow(GetWorld());
		if (!Owner->HasAuthority())
		{
			// The server's lock, adopted only while its end is still ahead: once the lock here ran out, the server's true
			// stays for up to a round trip and must not lock again
			if (bOverheatedRep && !LocalHeat.bOverheated && static_cast<double>(OverheatEndServerTime) > Now)
			{
				LocalHeat.bOverheated = true;
				LocalHeat.Heat = 1.0f;
				LocalHeat.LockEndTime = OverheatEndServerTime;
				ShowOverheat(true);
			}
			else if (!bOverheatedRep && LocalHeat.bOverheated && RealNow - LocalLastFireReal > PredictedLockReleaseSeconds)
			{
				// gameplay-coder: the lock was only predicted (the server refused or lost the shots that would have done it):
				// let it go, back to the server's heat, so the trigger works again
				LocalHeat.bOverheated = false;
				LocalHeat.Heat = static_cast<float>(HeatQ) / 255.0f;
				LocalHeat.LastShotTime = Now - CoolDelaySeconds;
				ShowOverheat(false);
				UE_LOG(LogPillbox, Log, TEXT("[Pillbox] A predicted overheat the server never took: let go (heat %.0f %%)."), LocalHeat.Heat * 100.0f);
			}
			else if (!bOverheatedRep && !LocalHeat.bOverheated && RealNow - LocalLastFireReal > 1.0)
			{
				const float ServerHeat01 = static_cast<float>(HeatQ) / 255.0f;
				LocalHeat.Heat = FMath::FInterpTo(LocalHeat.Heat, ServerHeat01, DeltaTime, 4.0f);
			}
			if (RealNow - LocalLastFireReal > 1.5)
			{
				LocalUnackedShots = 0;
			}
		}
	}
	else if (bShownOverheated != bOverheatedRep && !Owner->HasAuthority())
	{
		bShownOverheated = bOverheatedRep;
	}

	DrawBolts();
}

void UPillboxGunComponent::HandleMissionStarted(EMissionRunType RunType)
{
	// A restart: a cold gun, no lock, the bot's target forgotten (the field's run counters reset themselves)
	ServerHeat = FPillboxHeat();
	bOverheatedRep = false;
	ShowOverheat(false);	// a lock cut short by the restart ends here too (clients get it from bOverheatedRep)
	HeatQ = 0;
	OverheatEndServerTime = 0.0f;
	BotTarget = INDEX_NONE;
	bSeqValid = false;
	if (GetOwner())
	{
		GetOwner()->ForceNetUpdate();
	}
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] A new mission: the gun is cold."));
}

void UPillboxGunComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.RemoveDynamic(this, &UPillboxGunComponent::HandleMissionStarted);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UPillboxGunComponent::OnRep_ShotCounter()
{
	if (!HasBegunPlay() || !bShotCounterSeen)
	{
		bShotCounterSeen = true;	// a late joiner's first copy: nothing to draw
		ShownShotCounter = ShotCounter;
		return;
	}
	int32 Steps = static_cast<uint8>(ShotCounter - ShownShotCounter);
	ShownShotCounter = ShotCounter;
	// The gunner drew its own already
	const int32 Own = FMath::Min(Steps, LocalUnackedShots);
	LocalUnackedShots -= Own;
	Steps -= Own;
	const APillboxTurret* Turret = GetTurret();
	if (!Turret)
	{
		return;
	}
	float Yaw = 0.0f;
	float Pitch = 0.0f;
	Turret->GetAimDeg(Yaw, Pitch);
	for (int32 Index = 0; Index < FMath::Min(Steps, 4); ++Index)
	{
		bLocalRightBarrel = !bLocalRightBarrel;
		AddBolt(TurretAimToWorld(Yaw, FMath::Max(Pitch, Turret->GetBarrelPitchFloorDeg(Yaw))), bLocalRightBarrel, BoltRangeM / FMath::Max(BoltSpeedMs, 1.0f));
		BroadcastShotFired(bLocalRightBarrel);
	}
}

void UPillboxGunComponent::OnRep_Overheated()
{
	if (!bLocalActive)
	{
		ShowOverheat(bOverheatedRep);
	}
}

void UPillboxGunComponent::ShowOverheat(bool bOn)
{
	if (bShownOverheated == bOn)
	{
		return;
	}
	bShownOverheated = bOn;
	++OverheatEvents;
	OnOverheat.Broadcast(bOn);
}

void UPillboxGunComponent::BroadcastShotFired(bool bRightBarrel)
{
	++ShotFiredEvents;
	OnShotFired.Broadcast(bRightBarrel);
}

EPillboxShotRefusal UPillboxGunComponent::ServerDebugFire(APlayerController* PC, double ShotServerTime, uint16 AimYawQ, uint16 AimPitchQ)
{
	bDebugShotNoSeq = true;
	const EPillboxShotRefusal Refusal = ServerHandleShot(PC, 0, ShotServerTime, AimYawQ, AimPitchQ);
	bDebugShotNoSeq = false;
	return Refusal;
}

// ---------------------------------------------------------------------------------------------------------------------
// Bolts (this machine): along the eye line, compressed like the rocks, so a bolt reaches a drawn rock when it hits it

void UPillboxGunComponent::AddBolt(const FVector& AimDirWorld, bool bRightBarrel, float MaxFlightSeconds)
{
	const APillboxTurret* Turret = GetTurret();
	const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this);
	if (!Turret || !Exterior || !BoltIsm)
	{
		return;
	}
	const FTransform Pivot = Exterior->GetShipPivotTransform();
	if (Bolts.Num() >= TTMPillboxGunLocal::PillboxGunMaxBolts)
	{
		Bolts.RemoveAt(0);
	}
	FPillboxBolt& Bolt = Bolts.AddDefaulted_GetRef();
	Bolt.EyeLocalCm = Pivot.InverseTransformPositionNoScale(Turret->GetGunnerEyeWorld());
	Bolt.DirLocal = Pivot.InverseTransformVectorNoScale(AimDirWorld.GetSafeNormal());
	Bolt.MuzzleLocalCm = Pivot.InverseTransformPositionNoScale(Turret->GetMuzzleWorld(bRightBarrel));
	Bolt.StartRealTime = TTMPillboxGunLocal::PillboxGunRealNow(GetWorld());
	Bolt.MaxFlightSeconds = MaxFlightSeconds;
}

void UPillboxGunComponent::DrawBolts()
{
	if (!BoltIsm)
	{
		return;
	}
	if (Bolts.Num() == 0)
	{
		if (BoltIsm->GetInstanceCount() > 0)
		{
			BoltIsm->ClearInstances();
		}
		return;
	}
	const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this);
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	if (!Exterior)
	{
		return;
	}
	float TrueCm = 2500.0f;
	float MaxCm = 4500.0f;
	float Scale = 100.0f;
	if (Field)
	{
		Field->GetDrawCompression(TrueCm, MaxCm, Scale);
	}
	const FTransform Pivot = Exterior->GetShipPivotTransform();
	const double RealNow = TTMPillboxGunLocal::PillboxGunRealNow(GetWorld());
	Bolts.RemoveAll([RealNow](const FPillboxBolt& Bolt) { return RealNow - Bolt.StartRealTime > Bolt.MaxFlightSeconds; });

	TArray<FTransform> Transforms;
	Transforms.Reserve(Bolts.Num());
	for (const FPillboxBolt& Bolt : Bolts)
	{
		const float Flight = static_cast<float>(RealNow - Bolt.StartRealTime);
		const FVector TruePoint = Bolt.EyeLocalCm + Bolt.DirLocal * (BoltSpeedMs * Scale * Flight);
		const float DrawScale = AsteroidField::DrawCompressionScale(TruePoint, 0.0f, TrueCm, MaxCm);
		const float DrawnAlong = static_cast<float>((TruePoint * DrawScale - Bolt.EyeLocalCm).Size());
		FVector Local = Bolt.EyeLocalCm + Bolt.DirLocal * DrawnAlong;
		const float Merge = BoltMergeSeconds > 0.0f ? FMath::Clamp(Flight / BoltMergeSeconds, 0.0f, 1.0f) : 1.0f;
		const FVector FromMuzzle = Bolt.MuzzleLocalCm + Bolt.DirLocal * DrawnAlong;
		Local = FMath::Lerp(FromMuzzle, Local, Merge);
		const float Fade = BoltFadeSeconds > 0.0f ? FMath::Clamp((Bolt.MaxFlightSeconds - Flight) / BoltFadeSeconds, 0.0f, 1.0f) : 1.0f;
		const float Size = BoltDrawScale * DrawScale * Fade;
		const FQuat Rotation = Pivot.GetRotation() * Bolt.DirLocal.ToOrientationQuat();
		Transforms.Add(FTransform(Rotation, Pivot.TransformPositionNoScale(Local), FVector(FMath::Max(Size, 0.001f))));
	}
	if (BoltIsm->GetInstanceCount() != Transforms.Num())
	{
		BoltIsm->ClearInstances();
		BoltIsm->AddInstances(Transforms, false, true);
	}
	else
	{
		BoltIsm->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// PillboxBot (server debug): the nearest threat it can bust, a reaction, a seeded aim error, the turret's turn rate

void UPillboxGunComponent::SetBot(bool bOn)
{
	bBot = bOn;
	BotTarget = INDEX_NONE;
	if (const APillboxTurret* Turret = GetTurret())
	{
		Turret->GetLatestAimDeg(BotYawDeg, BotPitchDeg);
	}
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] PillboxBot %s."), bOn ? TEXT("ON") : TEXT("off"));
}

void UPillboxGunComponent::TickBot(float DeltaSeconds)
{
	APillboxTurret* Turret = GetTurret();
	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	if (!Turret || !Field || !bArmed)
	{
		return;
	}
	const double Now = ServerNow();
	const double RenderTime = Field->GetRenderServerTime();
	FAsteroidShipPose Pose;
	if (!Field->GetRenderShipPose(Pose))
	{
		return;
	}

	// Pick: the threat (on course to touch the hull) it can bust, soonest contact first, in reach (true distance from the
	// eye within the range, plus what it closes in the bolt's flight)
	TArray<FAsteroidRadarContact> Contacts;
	Field->GetRadarContacts(Contacts, BoltRangeM + 200.0f, 50.0f, BoltRangeM + 200.0f);
	int32 Best = INDEX_NONE;
	float BestTime = TNumericLimits<float>::Max();
	for (const FAsteroidRadarContact& Contact : Contacts)
	{
		if (!Contact.bThreat || Contact.bJunk || Contact.Size == EAsteroidRockSize::Large || Contact.TimeToContactS < 0.0f)
		{
			continue;
		}
		if (Contact.ShipFrameM.Size() > BoltRangeM + Contact.RelativeVelocityMs.Size() * (BoltRangeM / BoltSpeedMs))
		{
			continue;
		}
		if (Contact.TimeToContactS < BestTime)
		{
			BestTime = Contact.TimeToContactS;
			Best = Contact.RockIndex;
		}
	}
	if (Best != BotTarget)
	{
		BotTarget = Best;
		BotTargetSince = Now;
	}
	if (BotTarget == INDEX_NONE || Now - BotTargetSince < BotReactionSeconds)
	{
		return;
	}

	// Lead it (the same drawn-space solve the shot test meets), add the error, turn toward it at the turret's rate
	FAsteroidShotQuery Query;
	if (!MakeShotQuery(TurretAimToWorld(BotYawDeg, BotPitchDeg), RenderTime, Query))
	{
		return;
	}
	FVector LeadLocal;
	float Flight = 0.0f;
	if (!Field->SolveLeadAim(BotTarget, Query, Pose, LeadLocal, Flight))
	{
		return;
	}
	const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this);
	const FVector LeadWorld = Exterior ? Exterior->GetShipPivotTransform().TransformVectorNoScale(LeadLocal) : LeadLocal;
	const FRotator Want = Turret->GetActorQuat().UnrotateVector(LeadWorld).Rotation();
	// A fresh error per target-second (seeded), so it misses like a person, not like a wobble
	BotStream.Initialize(static_cast<int32>(HashCombine(GetTypeHash(BotTarget), GetTypeHash(static_cast<int32>(Now * 2.0)))));
	const float WantYaw = FMath::Fmod(Want.Yaw + BotStream.FRandRange(-BotAimErrorDeg, BotAimErrorDeg) + 360.0f, 360.0f);
	const float WantPitch = Want.Pitch + BotStream.FRandRange(-BotAimErrorDeg, BotAimErrorDeg);
	const float Step = BotTurnRateDegS * DeltaSeconds;
	const float YawDelta = FMath::FindDeltaAngleDegrees(BotYawDeg, WantYaw);
	BotYawDeg = FMath::Fmod(BotYawDeg + FMath::Clamp(YawDelta, -Step, Step) + 360.0f, 360.0f);
	BotPitchDeg += FMath::Clamp(WantPitch - BotPitchDeg, -Step, Step);
	BotPitchDeg = FMath::Clamp(BotPitchDeg, Turret->GetBarrelPitchFloorDeg(BotYawDeg), 85.0f);
	Turret->DebugTakeAim(BotYawDeg, BotPitchDeg);

	// Fire when on (within 1.5 deg) and the gun is ready; it stops short of an overheat like a careful gunner would not
	const bool bOnTarget = FMath::Abs(FMath::FindDeltaAngleDegrees(BotYawDeg, WantYaw)) < 1.5f && FMath::Abs(WantPitch - BotPitchDeg) < 1.5f;
	if (bOnTarget && Now >= BotNextShotTime && !ServerHeat.bOverheated)
	{
		BotNextShotTime = Now + 1.0 / FMath::Max(BoltsPerSecond, 0.5f);
		ServerHandleShot(nullptr, ++BotSeq, RenderTime, FPillboxAimNet::QuantizeYaw(BotYawDeg), FPillboxAimNet::QuantizePitch(BotPitchDeg));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug

void UPillboxGunComponent::ServerDebugSetHeat(float Heat01)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	const double Now = ServerNow();
	const float Clamped = FMath::Clamp(Heat01, 0.0f, 1.0f);
	if (Clamped >= 1.0f - KINDA_SMALL_NUMBER)
	{
		// As a bolt would: the lock, the replicated end time, the event
		if (!ServerHeat.bOverheated)
		{
			ServerHeat.Heat = 1.0f;
			ServerHeat.LastShotTime = Now;
			ServerHeat.bOverheated = true;
			ServerHeat.LockEndTime = Now + OverheatLockSeconds;
			bOverheatedRep = true;
			OverheatEndServerTime = static_cast<float>(ServerHeat.LockEndTime);
			ShowOverheat(true);	// physics-netcode: once per machine per change (it was a plain broadcast)
		}
	}
	else
	{
		const bool bWasLocked = ServerHeat.bOverheated;
		ServerHeat.bOverheated = false;
		ServerHeat.Heat = Clamped;
		ServerHeat.LastShotTime = Now;
		if (bWasLocked)
		{
			bOverheatedRep = false;
			ShowOverheat(false);
		}
	}
	HeatQ = static_cast<uint8>(FMath::RoundToInt(ServerHeat.Heat * 255.0f));
	// The host's own prediction starts again from this
	LocalHeat = ServerHeat;
	GetOwner()->ForceNetUpdate();
	UE_LOG(LogPillbox, Log, TEXT("[Pillbox] PillboxHeat: heat %.0f %%%s (debug)."), ServerHeat.Heat * 100.0f, ServerHeat.bOverheated ? TEXT(", LOCKED") : TEXT(""));
}

FString UPillboxGunComponent::DescribeState() const
{
	const float AvgAge = Stats.Taken > 0 ? Stats.SumShotAgeS / Stats.Taken : 0.0f;
	return FString::Printf(TEXT("gun %s | heat %.0f %%%s | shots %d (hits %d, busts %d) | refused safe %d heat %d rate %d stale %d dup %d aim %d seat %d | age avg %.0f max %.0f ms, clamped %d | overheated %.1f s | bot %s"),
		bArmed ? TEXT("ARMED") : TEXT("SAFE"), ServerHeat.Heat * 100.0f, ServerHeat.bOverheated ? TEXT(" LOCKED") : TEXT(""), Stats.Taken, Stats.Hits, Stats.Busts,
		Stats.Refused[static_cast<int32>(EPillboxShotRefusal::Safe)], Stats.Refused[static_cast<int32>(EPillboxShotRefusal::Overheated)],
		Stats.Refused[static_cast<int32>(EPillboxShotRefusal::Rate)], Stats.Refused[static_cast<int32>(EPillboxShotRefusal::Stale)],
		Stats.Refused[static_cast<int32>(EPillboxShotRefusal::Duplicate)], Stats.Refused[static_cast<int32>(EPillboxShotRefusal::Aim)],
		Stats.Refused[static_cast<int32>(EPillboxShotRefusal::NotGunner)], AvgAge * 1000.0f, Stats.MaxShotAgeS * 1000.0f, Stats.Clamped,
		Stats.OverheatedSeconds, bBot ? TEXT("ON") : TEXT("off"));
}

void UPillboxGunComponent::ResetStats()
{
	Stats = FPillboxGunStats();
}
