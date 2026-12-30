// Copyright Epic Games, Inc. All Rights Reserved.

#include "Hazards/AsteroidFieldComponent.h"
#include "Hazards/AsteroidFieldActor.h"
#include "Company/CompanyComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/ShipDamageZoneActor.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Physics/ShipInteriorVolume.h"
#include "Physics/PassengerPhysicsTypes.h"
#include "EVA/EvaWorldSubsystem.h"
#include "ToTheMoonGameMode.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Misc/PackageName.h"
#include "Misc/App.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace TTMAsteroidFieldLocal
{
	/** Server hit tests only for rocks within this many metres of the ship along the route (plus one step of travel). */
	constexpr float FieldHitWindowM = 80.0f;

	/** Bounced rocks never leave faster than this (m/s, nav frame). */
	constexpr float FieldMaxBounceSpeedMs = 400.0f;

	/** A queued hit or near-miss cosmetic plays when the render clock reaches it, or at the latest this long after it
	 *  arrived (s). */
	constexpr double FieldCosmeticMaxDelaySeconds = 0.35;
	constexpr int32 FieldMaxPendingCosmetics = 32;

	/** Debug rocks are cleared once all of them are this far behind the ship (m). */
	constexpr float FieldDebugRockExpireBehindM = 300.0f;

#if !UE_BUILD_SHIPPING
	/** Tests: debug rocks (and their hits, busts and fragments) stay after they pass, until the next leg or a slot reuse,
	 *  so a late joiner still has them to rebuild (Tools/Tests/flight/pillbox_gun_headless.sh late). Server. */
	TAutoConsoleVariable<int32> CVarFieldKeepDebugRocks(TEXT("ttm.Field.KeepDebugRocks"), 0,
		TEXT("1: NavRock rocks are not cleared once behind the ship (late-join tests). Server."), ECVF_Cheat);
#endif
	// NavRock final approach: steered every server step in the last this-many seconds before contact
	constexpr double FieldNavRockSteerSeconds = 1.5;
	// NavRock: the most one step may change its velocity (m/s; a debug rock, so far above the field's 30 m/s drift cap)
	constexpr double FieldNavRockMaxSteerMs = 400.0;
	// NavRock: aim this far inside the touching distance, so the sweep always finds the contact
	constexpr double FieldNavRockAimInsideM = 0.3;
	// NavRock: stop chasing this long after the ship was due
	constexpr double FieldNavRockGiveUpSeconds = 3.0;

	FSoftObjectPath FieldSfxPath(const TCHAR* Name)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Audio/SFX/%s.%s"), Name, Name));
	}

	const TCHAR* FieldContactKindName(EAsteroidContactKind Kind)
	{
		switch (Kind)
		{
		case EAsteroidContactKind::Hit:			return TEXT("hit");
		case EAsteroidContactKind::Glancing:	return TEXT("glancing blow");
		case EAsteroidContactKind::Junk:		return TEXT("junk");
		default:								return TEXT("?");
		}
	}

	bool FieldParseOnOff(const FString& Text, bool bCurrent)
	{
		if (Text.Equals(TEXT("on"), ESearchCase::IgnoreCase) || Text == TEXT("1"))
		{
			return true;
		}
		if (Text.Equals(TEXT("off"), ESearchCase::IgnoreCase) || Text == TEXT("0"))
		{
			return false;
		}
		return !bCurrent;
	}

	const TCHAR* FieldKindName(EAsteroidFieldKind Kind)
	{
		switch (Kind)
		{
		case EAsteroidFieldKind::Light:	return TEXT("light");
		case EAsteroidFieldKind::Full:	return TEXT("full");
		default:						return TEXT("none");
		}
	}

	const TCHAR* FieldOverrideName(int32 Override)
	{
		switch (Override)
		{
		case 1:		return TEXT("NavField on");
		case 2:		return TEXT("NavField off");
		case 3:		return TEXT("NavField template");
		default:	return FApp::IsUnattended() ? TEXT("template, off: -unattended") : TEXT("template");
		}
	}

	const TCHAR* FieldGentleName(int32 Mode)
	{
		return Mode == 1 ? TEXT("off") : (Mode == 2 ? TEXT("on") : TEXT("auto"));
	}

#if !UE_BUILD_SHIPPING
	/** ttm.Field.Gentle auto|off|on: the record rule (Docs/SwitchOn_Plan.md 4.1). Server worlds only. */
	FAutoConsoleCommandWithWorldAndArgs CmdFieldGentle(
		TEXT("ttm.Field.Gentle"),
		TEXT("ttm.Field.Gentle auto|off|on: the gentler fields on a company's first runs. auto: the record rule on template fields "
			 "(not on NavField on); off: never (the template's field as built); on: always, also on NavField on. Server only."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(World);
			if (!Field || !World || World->GetNetMode() == NM_Client)
			{
				UE_LOG(LogAsteroidField, Warning, TEXT("[Field] ttm.Field.Gentle: no field component on a server here."));
				return;
			}
			if (Args.Num() == 0)
			{
				UE_LOG(LogAsteroidField, Display, TEXT("[Field] ttm.Field.Gentle is %s; this run's field: %s."), FieldGentleName(Field->GetGentleMode()),
					FieldKindName(Field->GetFieldKind()));
				return;
			}
			const FString& Arg = Args[0];
			const int32 Mode = Arg.Equals(TEXT("off"), ESearchCase::IgnoreCase) || Arg == TEXT("0") ? 1
				: (Arg.Equals(TEXT("on"), ESearchCase::IgnoreCase) || Arg == TEXT("1") ? 2 : 0);
			Field->SetGentleMode(Mode, TEXT("ttm.Field.Gentle"));
		}));
#endif
}

UAsteroidFieldComponent::UAsteroidFieldComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(true);

	using namespace TTMAsteroidFieldLocal;
	// The brief's names (Docs/Art/AsteroidField_Brief.md section 6), F4c
	HitLightSound = TSoftObjectPtr<USoundBase>(FieldSfxPath(TEXT("SFX_RockHitLight")));
	HitHeavySound = TSoftObjectPtr<USoundBase>(FieldSfxPath(TEXT("SFX_RockHitHeavy")));
	GlancingSound = TSoftObjectPtr<USoundBase>(FieldSfxPath(TEXT("SFX_RockGlance")));
	ShatterSound = TSoftObjectPtr<USoundBase>(FieldSfxPath(TEXT("SFX_RockShatter")));
	NearMissSound = TSoftObjectPtr<USoundBase>(FieldSfxPath(TEXT("SFX_RockWhoosh")));
	JunkSplatSound = TSoftObjectPtr<USoundBase>(FieldSfxPath(TEXT("SFX_JunkSplat")));
}

UAsteroidFieldComponent* UAsteroidFieldComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UAsteroidFieldComponent>() : nullptr;
}

void UAsteroidFieldComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UAsteroidFieldComponent, NetState);
	DOREPLIFETIME(UAsteroidFieldComponent, ReplicatedSpec);
	DOREPLIFETIME(UAsteroidFieldComponent, ReplicatedSpecSerial);
	DOREPLIFETIME(UAsteroidFieldComponent, FieldKind);
	DOREPLIFETIME(UAsteroidFieldComponent, bMaidenRunClearSkies);
}

void UAsteroidFieldComponent::BeginPlay()
{
	Super::BeginPlay();

	// Late joiners: no state-change event for what already happened (Docs/Gotchas.md, one-shot events)
	ShownState = NetState.State;
	HitLookup.Init(INDEX_NONE, AsteroidField::MaxRockIndex);
	BustLookup.Init(INDEX_NONE, AsteroidField::MaxRockIndex);

	if (HasServerAuthority())
	{
		bBustsSeeded = true;	// the server queues every bust's event as it writes it
		DebugStream.Initialize(FMath::Rand());
		MissionSeed = FMath::Rand();
		LoadSpec(EMissionRunType::Cargo);
		ReadCompanyRecord();
		ResolveFieldKind(TEXT("begin play"), true);

		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddDynamic(this, &UAsteroidFieldComponent::HandleMissionStarted);
		}
	}

	RefreshGenerated();
	PreloadCosmeticSounds();
}

void UAsteroidFieldComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DrawActor)
	{
		DrawActor->Destroy();
		DrawActor = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool UAsteroidFieldComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

double UAsteroidFieldComponent::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UAsteroidFieldComponent::MarkNetDirty()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: mission and leg

void UAsteroidFieldComponent::LoadSpec(EMissionRunType RunType)
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);

	BaseSpec = Template->AsteroidField;
	BaseSpec.Sanitize();
	// ResolveFieldKind makes the spec in use from it and sends it (once per mission)
}

EAsteroidFieldKind UAsteroidFieldComponent::KindForCompanyRecord(int32 RunsCompleted, int32 FieldRunsCompleted)
{
	if (RunsCompleted <= 0)
	{
		return EAsteroidFieldKind::None;
	}
	return FieldRunsCompleted <= 1 ? EAsteroidFieldKind::Light : EAsteroidFieldKind::Full;
}

void UAsteroidFieldComponent::ReadCompanyRecord()
{
	if (DebugRecordRuns >= 0)
	{
		RecordRunsCompleted = DebugRecordRuns;
		RecordFieldRunsCompleted = DebugRecordFieldRuns;
		return;
	}
	// The server's own company (a client's copy is never read: this runs on the server only)
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	RecordRunsCompleted = Company ? Company->GetNetState().Company.Record.RunsCompleted : 0;
	RecordFieldRunsCompleted = Company ? Company->GetNetState().Company.Record.FieldRunsCompleted : 0;
}

bool UAsteroidFieldComponent::IsFieldWantedBeforeRecord() const
{
	switch (DebugFieldOverride)
	{
	case 1:		return true;
	case 2:		return false;
	case 3:		return BaseSpec.bEnabled || bDebugTemplateEnabled;
	// Headless suites keep their timings: in an -unattended process the template's field counts as off
	default:	return (BaseSpec.bEnabled || bDebugTemplateEnabled) && !FApp::IsUnattended();
	}
}

void UAsteroidFieldComponent::ResolveFieldKind(const TCHAR* Why, bool bSpecReloaded)
{
	if (!HasServerAuthority())
	{
		return;
	}
	if (NetState.State == EAsteroidFieldState::Active)
	{
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Field kind kept (%s): a field is awake."), Why);
		return;
	}

	EAsteroidFieldKind Kind = EAsteroidFieldKind::None;
	bool bMaiden = false;
	const bool bWanted = IsFieldWantedBeforeRecord();
	// auto: the record rule on template fields only, so NavField on still gives the field as built
	const bool bRule = GentleMode == 2 || (GentleMode == 0 && DebugFieldOverride != 1);
	if (bWanted)
	{
		Kind = bRule ? KindForCompanyRecord(RecordRunsCompleted, RecordFieldRunsCompleted) : EAsteroidFieldKind::Full;
		bMaiden = bRule && RecordRunsCompleted <= 0;
	}

	const bool bChanged = Kind != FieldKind || bMaiden != bMaidenRunClearSkies;
	if (bChanged || bSpecReloaded)
	{
		FAsteroidFieldSpec Spec = BaseSpec;
		if (Kind == EAsteroidFieldKind::Light)
		{
			Spec.CrosserCount = FMath::Clamp(LightCrosserCount, 0, 32);
			Spec.SoloCrosserCount = FMath::Clamp(LightSoloCrosserCount, 0, 32);
			Spec.LargeCrossers = FMath::Clamp(LightLargeCrossers, 0, 32);
			Spec.MediumCrossers = FMath::Clamp(LightMediumCrossers, 0, 32);
			Spec.Sanitize();
		}
		TemplateSpec = Spec;
		// Clients generate the rocks from the same numbers (they wait for the serial the wake names)
		ReplicatedSpec = TemplateSpec;
		++ReplicatedSpecSerial;
		FieldKind = Kind;
		bMaidenRunClearSkies = bMaiden;
		MarkNetDirty();
	}
	if (bChanged || bSpecReloaded)
	{
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Field this run: %s (%s): %s, gentle %s, record %d run(s), %d field run(s)%s%s; crossers %d (%d solo), %d large, %d medium."),
			TTMAsteroidFieldLocal::FieldKindName(Kind), Why, TTMAsteroidFieldLocal::FieldOverrideName(DebugFieldOverride),
			TTMAsteroidFieldLocal::FieldGentleName(GentleMode), RecordRunsCompleted, RecordFieldRunsCompleted,
			DebugRecordRuns >= 0 ? TEXT(" (debug record)") : TEXT(""), bMaiden ? TEXT(", maiden run: clear skies") : TEXT(""),
			TemplateSpec.CrosserCount, TemplateSpec.SoloCrosserCount, TemplateSpec.LargeCrossers, TemplateSpec.MediumCrossers);
	}
	if (Kind == EAsteroidFieldKind::None && NetState.State == EAsteroidFieldState::Planned)
	{
		SetState(EAsteroidFieldState::None, TEXT("no field this run any more"));
	}
}

void UAsteroidFieldComponent::SetGentleMode(int32 InMode, const TCHAR* Why)
{
	GentleMode = FMath::Clamp(InMode, 0, 2);
	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Debug: gentle fields %s (%s)."), TTMAsteroidFieldLocal::FieldGentleName(GentleMode), Why);
	ResolveFieldKind(Why);
}

void UAsteroidFieldComponent::SetDebugRecordOverride(int32 RunsCompleted, int32 FieldRunsCompleted)
{
	DebugRecordRuns = RunsCompleted;
	DebugRecordFieldRuns = FMath::Max(0, FieldRunsCompleted);
	ReadCompanyRecord();
	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Debug: record %s."), DebugRecordRuns >= 0
		? *FString::Printf(TEXT("override %d run(s), %d field run(s)"), DebugRecordRuns, DebugRecordFieldRuns) : TEXT("from the company again"));
	ResolveFieldKind(TEXT("debug record"));
}

void UAsteroidFieldComponent::PassFieldAtCruiseLimit(const TCHAR* Why)
{
	if (!HasServerAuthority())
	{
		return;
	}
	if (NetState.State == EAsteroidFieldState::Active)
	{
		const int32 Hits = NetState.HitsLight + NetState.HitsHeavy;
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s with the ship in the field: passed now (%d hit(s), L%d H%d, %d glancing, %d near miss(es)); rocks cleared."),
			Why, Hits, NetState.HitsLight, NetState.HitsHeavy, NetState.Glancing, NetState.NearMisses);
		SetState(EAsteroidFieldState::Passed, Why);
	}
	else if (NetState.State == EAsteroidFieldState::Planned)
	{
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s before the field woke: no field this leg."), Why);
		SetState(EAsteroidFieldState::None, Why);
	}
	if (NetState.DebugRocks.Num() > 0)
	{
		ClearDebugRocks(Why);
	}
	bTrackingRecovery = false;
}

void UAsteroidFieldComponent::HandleMissionStarted(EMissionRunType RunType)
{
	LoadSpec(RunType);
	ReadCompanyRecord();
	MissionSeed = FMath::Rand();
	LegIndex = 0;

	const bool bHadField = NetState.State != EAsteroidFieldState::None;
	NetState.Hits.Reset();
	NetState.DebugRocks.Reset();
	// Pillbox P2: the run's busts and counters start again (a restart counts nothing twice)
	NetState.Busts.Reset();
	NetState.RocksBusted = 0;
	NetState.RocksSaved = 0;
	NetState.LastBustSerial = 0;
	ServerBoltHits.Reset();
	FragmentFlags.Reset();
	PendingSplitSaves.Reset();
	SaveOwingFragments.Reset();
	ResetFieldCounters();
	RockFlags.Reset();
	for (FRockServerFlags& Flags : DebugFlags)
	{
		Flags = FRockServerFlags();
	}
	NextDebugSlot = 0;
	LastDamageTime = -100.0;
	LastDamageSeverity = EShipHitSeverity::Light;
	LastNearMissTime = -100.0;
	bTrackingRecovery = false;
	NetState.Aims.Reset();
	SetState(EAsteroidFieldState::None, TEXT("mission start"));
	ResolveFieldKind(TEXT("mission start"), true);
	RefreshGenerated();
	MarkNetDirty();

	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Mission start: field %s for this run (%s, %s)%s."),
		IsFieldWantedThisLeg() ? TEXT("on") : TEXT("off"), TTMAsteroidFieldLocal::FieldOverrideName(DebugFieldOverride),
		TTMAsteroidFieldLocal::FieldKindName(FieldKind), bHadField ? TEXT(", previous field cleared") : TEXT(""));
}

bool UAsteroidFieldComponent::IsFieldWantedThisLeg() const
{
	return FieldKind != EAsteroidFieldKind::None;
}

float UAsteroidFieldComponent::GetCruiseSecondsFloor() const
{
	return IsFieldWantedThisLeg() ? TemplateSpec.CruiseSecondsWithField : 0.0f;
}

void UAsteroidFieldComponent::ResetFieldCounters()
{
	NetState.HitsLight = 0;
	NetState.HitsHeavy = 0;
	NetState.Glancing = 0;
	NetState.NearMisses = 0;
	MoodNearMissesThisField = 0;
	for (int32& Count : FieldZoneHits)
	{
		Count = 0;
	}
}

void UAsteroidFieldComponent::OnCruiseLegStarted(const FShipNavLegInfo& Leg, const FShipNavNetState& Sim)
{
	if (!HasServerAuthority())
	{
		return;
	}

	if (NetState.State == EAsteroidFieldState::Active)
	{
		SetState(EAsteroidFieldState::Passed, TEXT("a new Cruise leg started"));
	}
	ResolveFieldKind(TEXT("Cruise start"));
	if (!IsFieldWantedThisLeg())
	{
		if (NetState.State == EAsteroidFieldState::Planned)
		{
			SetState(EAsteroidFieldState::None, TEXT("no field this leg"));
		}
		return;
	}

	++LegIndex;
	const FAsteroidFieldSpec& Spec = TemplateSpec;
	NetState.Seed = DebugFixedSeed >= 0 ? DebugFixedSeed : AsteroidField::MakeFieldSeed(MissionSeed, LegIndex);
	NetState.LegStartX = Leg.LegStartDistance;
	NetState.FieldStartX = Leg.LegStartDistance + Spec.FieldStartM;
	NetState.FieldEndX = NetState.FieldStartX + Spec.FieldLengthM;
	SetState(EAsteroidFieldState::Planned, TEXT("Cruise leg with a field"));
	MarkNetDirty();

	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Planned (%s field): seed %d, field %.0f-%.0f m into a %.0f m leg (wakes %.0f m ahead of it), leg %.0f s on AUTO."),
		TTMAsteroidFieldLocal::FieldKindName(FieldKind), NetState.Seed, Spec.FieldStartM, Spec.FieldStartM + Spec.FieldLengthM, Leg.LegLength, Spec.FieldSpawnLeadM, Leg.LegSeconds);
}

void UAsteroidFieldComponent::SetState(EAsteroidFieldState NewState, const TCHAR* Why)
{
	if (NetState.State == NewState)
	{
		return;
	}
	UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s -> %s (%s)."), AsteroidField::StateName(NetState.State), AsteroidField::StateName(NewState), Why);
	NetState.State = NewState;
	MarkNetDirty();
	RefreshGenerated();

	if (ShownState != NewState)
	{
		ShownState = NewState;
		OnFieldStateChanged.Broadcast(NewState);
	}
}

void UAsteroidFieldComponent::Wake(const FShipNavNetState& Sim, const TCHAR* Why)
{
	const FAsteroidFieldSpec& Spec = TemplateSpec;

	// The snapshot every machine generates the same rocks from
	NetState.WakeServerTime = Sim.ServerTime;
	NetState.WakeShipPos = FVector(Sim.Distance, Sim.Lateral, Sim.Vertical);
	NetState.WakeSpeedMs = Sim.Speed;

	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const int32 Players = GameState ? GameState->PlayerArray.Num() : 1;
	NetState.CrosserCount = static_cast<uint8>(FMath::Clamp(Players <= 1 ? Spec.SoloCrosserCount : Spec.CrosserCount, 0, 32));

	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	NetState.LaneHalfWidthM = Nav ? Nav->GetLegInfo().LaneHalfWidthM : 120.0f;
	NetState.LaneHalfHeightM = Nav ? Nav->GetLegInfo().LaneHalfHeightM : 80.0f;
	NetState.SpecSerial = ReplicatedSpecSerial;
	++NetState.WakeSerial;

	// A new field: its rocks' old hits and busts go (debug rocks and their fragments keep theirs)
	NetState.Hits.RemoveAll([](const FAsteroidFieldHit& Hit) { return !IsDebugFamily(Hit.RockIndex); });
	NetState.Busts.RemoveAll([](const FAsteroidBust& Bust) { return !IsDebugFamily(Bust.RockIndex); });
	for (auto It = ServerBoltHits.CreateIterator(); It; ++It)
	{
		if (!IsDebugFamily(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = FragmentFlags.CreateIterator(); It; ++It)
	{
		if (!IsDebugFamily(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	RemovePendingSaves([](int32 Index) { return !IsDebugFamily(Index); });
	ResetFieldCounters();
	++SessionFields;

	NetState.State = EAsteroidFieldState::Active;
	NetState.Aims.Reset();
	bGenerated = false;
	RefreshGenerated();
	RockFlags.Reset();
	RockFlags.SetNum(Rocks.Num());
	MarkNetDirty();

	int32 Counts[4] = {};
	for (const FAsteroidRock& Rock : Rocks)
	{
		++Counts[static_cast<int32>(Rock.Kind)];
	}
	int32 CrosserSizes[3] = {};
	for (const FAsteroidRock& Rock : Rocks)
	{
		if (Rock.Kind == EAsteroidRockKind::Crosser)
		{
			++CrosserSizes[FMath::Clamp(static_cast<int32>(Rock.Size), 0, 2)];
		}
	}
	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Wake (%s, %s field): seed %d, ship at %.0f m (R %.0f U %.0f) %.0f m/s, %d player(s): %d crossers (S%d M%d L%d), %d drifters, %d junk, %d decor; field %.0f-%.0f m."),
		Why, TTMAsteroidFieldLocal::FieldKindName(FieldKind), NetState.Seed, Sim.Distance, Sim.Lateral, Sim.Vertical, Sim.Speed, Players,
		Counts[static_cast<int32>(EAsteroidRockKind::Crosser)], CrosserSizes[0], CrosserSizes[1], CrosserSizes[2],
		Counts[static_cast<int32>(EAsteroidRockKind::Drifter)],
		Counts[static_cast<int32>(EAsteroidRockKind::Junk)], Decor.Num(), NetState.FieldStartX, NetState.FieldEndX);

	if (ShownState != EAsteroidFieldState::Active)
	{
		ShownState = EAsteroidFieldState::Active;
		OnFieldStateChanged.Broadcast(EAsteroidFieldState::Active);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the step

FAsteroidShipPose UAsteroidFieldComponent::MakeServerPose(const FShipNavNetState& State) const
{
	FAsteroidShipPose Pose;
	Pose.Position = FVector(State.Distance, State.Lateral, State.Vertical);
	Pose.Rotation = State.Attitude.Quaternion();
	if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		float RollDeg = 0.0f;
		if (Nav->GetScriptedRollState().GetAngleDeg(State.ServerTime, RollDeg))
		{
			Pose.Rotation = Pose.Rotation * FRotator(0.0f, 0.0f, RollDeg).Quaternion();
		}
	}
	Pose.Velocity = State.GetRouteVelocity();
	return Pose;
}

void UAsteroidFieldComponent::ServerNavStep(const FShipNavNetState& Before, const FShipNavNetState& After)
{
	using namespace TTMAsteroidFieldLocal;

	if (!HasServerAuthority())
	{
		return;
	}

	const FAsteroidFieldSpec& Spec = ReplicatedSpec;
	const bool bFlight = After.Mode == EShipNavMode::Flight;
	if (!bFlight)
	{
		if (NetState.State == EAsteroidFieldState::Active)
		{
			SetState(EAsteroidFieldState::Passed, TEXT("left Flight"));
		}
		else if (NetState.State == EAsteroidFieldState::Planned)
		{
			SetState(EAsteroidFieldState::None, TEXT("left Flight before the field"));
		}
		if (NetState.DebugRocks.Num() > 0)
		{
			ClearDebugRocks(TEXT("left Flight"));
		}
		return;
	}

	// Wake and pass
	if (NetState.State == EAsteroidFieldState::Planned && After.Distance >= NetState.FieldStartX - TemplateSpec.FieldSpawnLeadM)
	{
		Wake(After, TEXT("reached the spawn point"));
	}
	if (NetState.State == EAsteroidFieldState::Active && After.Distance > NetState.FieldEndX + Spec.FieldPassedAfterM)
	{
		const int32 Hits = NetState.HitsLight + NetState.HitsHeavy;
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Field behind: %d hit(s) (L%d H%d), %d glancing, %d near miss(es); this run %d busted (%d saves)."),
			Hits, NetState.HitsLight, NetState.HitsHeavy, NetState.Glancing, NetState.NearMisses, NetState.RocksBusted, NetState.RocksSaved);
		if (Hits == 0 && Spec.ThrillMinNearMisses > 0 && NetState.NearMisses >= Spec.ThrillMinNearMisses)
		{
			UE_LOG(LogAsteroidField, Log, TEXT("[Field] What a ride! 0 hits, %d near misses (mood hook ThrillRide)."), NetState.NearMisses);
			OnFieldMoodEvent.Broadcast(EAsteroidFieldMoodEvent::ThrillRide, NetState.NearMisses);
		}
		SetState(EAsteroidFieldState::Passed, TEXT("ship past the field end"));
	}
	ExpireDebugRocks(After);
	UpdateRecoveryLog(After);

	// Re-aim snapshots (review finding 2): crossers ahead keep coming at a ship that sidestepped
	if (NetState.State == EAsteroidFieldState::Active && bGenerated)
	{
		const UShipNavComponent* Nav = UShipNavComponent::Get(this);
		float SnapX = 0.0f;
		bool bNewAim = false;
		// F7a: path-change snapshots sit between the regular ones; the regular index counts only the regular ones
		int32 Regular = 0;
		for (const FAsteroidAimSnapshot& Existing : NetState.Aims)
		{
			Regular += Existing.bPathChange ? 0 : 1;
		}
		while (AsteroidField::GetReaimSnapshotX(Spec, NetState, Regular, SnapX) && After.Distance >= SnapX)
		{
			FAsteroidAimSnapshot& Aim = NetState.Aims.AddDefaulted_GetRef();
			Aim.Index = static_cast<uint8>(Regular++);
			Aim.ServerTime = After.ServerTime;
			Aim.ShipPos = FVector(After.Distance, After.Lateral, After.Vertical);
			Aim.ShipVel = After.GetRouteVelocity();
			// F7a: a weaving AUTO is aimed at along its scripted path (Economy D31)
			if (Nav)
			{
				Aim.Weave = Nav->BuildAutoWeaveAim();
				SeenWeavePathSerial = Nav->GetAutoWeavePathSerial();
			}
			bNewAim = true;
		}

		// F7a: AUTO's path changed mid-field (a weave starts, a pod is fixed, a re-anchor): turn the crossers already aimed
		// at the old line toward the new path, so neither the weave nor its end is a dodge (Economy D31)
		constexpr int32 MaxPathChangeAims = 16;
		if (Nav && Nav->GetAutoWeavePathSerial() != SeenWeavePathSerial)
		{
			SeenWeavePathSerial = Nav->GetAutoWeavePathSerial();
			if (Nav->GetAutoWeavePath().bActive && Regular > 0 && NetState.Aims.Num() - Regular < MaxPathChangeAims)
			{
				FAsteroidAimSnapshot& Aim = NetState.Aims.AddDefaulted_GetRef();
				Aim.bPathChange = true;
				Aim.Index = 255;
				Aim.ServerTime = After.ServerTime;
				Aim.ShipPos = FVector(After.Distance, After.Lateral, After.Vertical);
				Aim.ShipVel = After.GetRouteVelocity();
				Aim.Weave = Nav->BuildAutoWeaveAim();
				bNewAim = true;
			}
		}
		if (bNewAim)
		{
			ApplyNewAims();
			MarkNetDirty();
		}
	}

	// The sweep needs a flight step before this one (no sweep across a mode change or a snap)
	if (Before.Mode != EShipNavMode::Flight || Before.SnapCount != After.SnapCount)
	{
		return;
	}

	// The real step times, also after a host hitch (the steps then jump in time): ship poses and rock lines are both
	// linear between the two snapshots clients interpolate, so the contact time matches the drawn rock
	const double T1 = After.ServerTime;
	const double T0 = Before.ServerTime;
	const float Dt = static_cast<float>(T1 - T0);
	if (Dt <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	if (Dt > 0.1f)
	{
		UE_LOG(LogAsteroidField, Verbose, TEXT("[Field] Long nav step %.2f s (host hitch): swept as one step."), Dt);
	}

	const FAsteroidShipPose Pose0 = MakeServerPose(Before);
	const FAsteroidShipPose Pose1 = MakeServerPose(After);
	const float Window = FieldHitWindowM + FMath::Abs(After.Speed) * Dt;

	if (NetState.State == EAsteroidFieldState::Active && bGenerated)
	{
		if (RockFlags.Num() != Rocks.Num())
		{
			RockFlags.SetNum(Rocks.Num());
		}
		for (int32 Index = 0; Index < Rocks.Num(); ++Index)
		{
			if (RockFlags[Index].bSpent || IsServerBusted(Index))
			{
				continue;
			}
			const FAsteroidRock& Rock = Rocks[Index];
			const double AheadX = Rock.GetPositionAt(T1).X - Pose1.Position.X;
			if (FMath::Abs(AheadX) > Window + Rock.RadiusM)
			{
				continue;
			}
			TestRock(Index, Rock, Pose0, Pose1, T0, T1, Dt);
		}
	}

	for (int32 Slot = 0; Slot < NetState.DebugRocks.Num() && Slot < MaxDebugRocks; ++Slot)
	{
		if (DebugFlags[Slot].bSpent || IsServerBusted(DebugRockIndexBase + Slot))
		{
			continue;
		}
		const FAsteroidRock Rock = NetState.DebugRocks[Slot];
		const double AheadX = Rock.GetPositionAt(T1).X - Pose1.Position.X;
		if (FMath::Abs(AheadX) > Window + Rock.RadiusM)
		{
			continue;
		}
		TestRock(DebugRockIndexBase + Slot, Rock, Pose0, Pose1, T0, T1, Dt);
	}

	// Pillbox P2: split fragments are real rocks (hits, glancing blows, near misses), from their bust on
	for (int32 Index = 0; Index < FragmentRocks.Num() && Index < FragmentIds.Num(); ++Index)
	{
		const int32 FragmentIndex = FragmentIds[Index];
		const FAsteroidRock Rock = FragmentRocks[Index];
		if (T0 < Rock.BaseServerTime || FlagsFor(FragmentIndex).bSpent || IsServerBusted(FragmentIndex))
		{
			continue;
		}
		const double AheadX = Rock.GetPositionAt(T1).X - Pose1.Position.X;
		if (FMath::Abs(AheadX) > Window + Rock.RadiusM)
		{
			continue;
		}
		TestRock(FragmentIndex, Rock, Pose0, Pose1, T0, T1, Dt);
	}

	// NavRock final approach, in the ship frame: every server step of the last FieldNavRockSteerSeconds, re-aim the rock at
	// where its touching point on the ship will be at contact (ship position + velocity * time left + the ship's rotation
	// applied to the ship-frame aim point). Turning, drifting, jolts and speed changes are all absorbed: the error left
	// for the last step is one step of the ship's change. Placed once from the command-time pose, a rock missed by
	// 1-2 m or hit a side zone (F4 tests round 1-2). Debug rocks only; field rocks keep their deterministic paths.
	SteerDebugRocks(Pose1, T1);
}

void UAsteroidFieldComponent::SteerDebugRocks(const FAsteroidShipPose& Pose1, double T1)
{
	using namespace TTMAsteroidFieldLocal;

	const FAsteroidFieldSpec& Spec = ReplicatedSpec;
	const FQuat ShipInverse = Pose1.Rotation.Inverse();
	for (int32 Slot = 0; Slot < NetState.DebugRocks.Num() && Slot < MaxDebugRocks; ++Slot)
	{
		FAsteroidRock& Rock = NetState.DebugRocks[Slot];
		FRockServerFlags& Flags = DebugFlags[Slot];
		if (Flags.bSpent || IsServerBusted(DebugRockIndexBase + Slot) || Flags.ArriveServerTime <= 0.0 || T1 > Flags.ArriveServerTime + FieldNavRockGiveUpSeconds)
		{
			continue;
		}

		// The ship-frame aim point: where the rock first touches the hull on its line (a little inside), else abeam (near
		// miss)
		double AimX = Spec.HullCentreOffsetM;
		float FrontX = 0.0f;
		if (AsteroidField::FrontContactX(Spec, Rock.AimMissM.X, Rock.AimMissM.Y, Rock.RadiusM, FrontX))
		{
			AimX = FrontX - FieldNavRockAimInsideM;
		}
		const FVector AimShip(AimX, Rock.AimMissM.X, Rock.AimMissM.Y);

		const FVector Here = Rock.GetPositionAt(T1);
		const FVector RockVel = Rock.GetVelocityAt(T1);
		const FVector RelShip = ShipInverse.RotateVector(Here - Pose1.Position);
		const double Closing = ShipInverse.RotateVector(Pose1.Velocity - RockVel).X;

		// Time to contact from the ship-frame geometry; if a big turn left the rock off the nose (or the ship stopped),
		// fall back to the schedule set by the command, so the rock is steered back in front of the ship
		double TimeLeft;
		bool bFromSchedule = false;
		if (Closing > 1.0 && RelShip.X > AimX)
		{
			TimeLeft = (RelShip.X - AimX) / Closing;
		}
		else
		{
			TimeLeft = FMath::Max(Flags.ArriveServerTime - T1, 1.0);
			bFromSchedule = true;
		}
		if (TimeLeft > FieldNavRockSteerSeconds || TimeLeft < 0.02)
		{
			continue;
		}

		const FVector Target = Pose1.Position + Pose1.Velocity * TimeLeft + Pose1.Rotation.RotateVector(AimShip);
		const FVector Wanted = (Target - Here) / TimeLeft;
		const FVector Change = Wanted - RockVel;
		const bool bClamped = Change.Size() > FieldNavRockMaxSteerMs;
		const FVector NewV = RockVel + Change.GetClampedToMaxSize(FieldNavRockMaxSteerMs);

		// Fold the path so far into a straight leg ending here (BaseServerTime unchanged: spin and hit records stay valid),
		// then turn now. Continuous on every machine; only the history before the previous step is redrawn, which clients
		// at ~0.1 s interpolation delay hardly see.
		Rock.P0 = Here - RockVel * (T1 - Rock.BaseServerTime);
		Rock.V = RockVel;
		Rock.TurnServerTime = T1;
		Rock.V2 = NewV;
		Rock.bTurned = true;
		MarkNetDirty();

		if (!Flags.bSteered)
		{
			Flags.bSteered = true;
			UE_LOG(LogAsteroidField, Log, TEXT("[Field] NavRock #%d re-aimed, now steered every step for its final approach: %.2f s left (%s), ship %.0f m/s, %.1f m off course, aim ship-frame (%.1f, %.1f, %.1f) m."),
				DebugRockIndexBase + Slot, TimeLeft, bFromSchedule ? TEXT("schedule, rock was off the nose") : TEXT("ship frame"),
				Pose1.Velocity.Size(), (Target - (Here + RockVel * TimeLeft)).Size(), AimShip.X, AimShip.Y, AimShip.Z);
		}
		if (bClamped && !Flags.bSteerClamped)
		{
			Flags.bSteerClamped = true;
			UE_LOG(LogAsteroidField, Warning, TEXT("[Field] NavRock #%d steer clamped to %.0f m/s change (wanted %.0f): it may miss its aim point."),
				DebugRockIndexBase + Slot, FieldNavRockMaxSteerMs, Change.Size());
		}
	}
}

void UAsteroidFieldComponent::TestRock(int32 RockIndex, const FAsteroidRock& Rock, const FAsteroidShipPose& Pose0,
	const FAsteroidShipPose& Pose1, double T0, double T1, float Dt)
{
	const FAsteroidFieldSpec& Spec = ReplicatedSpec;
	FRockServerFlags& Flags = FlagsFor(RockIndex);

	// The rock's motion relative to the ship over the step, in the ship frame (a 200 m/s ship moves 6.7 m a step: a plain
	// overlap test would tunnel)
	const FVector R0 = Pose0.Rotation.Inverse().RotateVector(Rock.GetPositionAt(T0) - Pose0.Position);
	const FVector R1 = Pose1.Rotation.Inverse().RotateVector(Rock.GetPositionAt(T1) - Pose1.Position);

	float MinGap = 0.0f;
	float MinAlpha = 0.0f;
	float ContactAlpha = -1.0f;
	AsteroidField::SweepAgainstHull(Spec, R0, R1, Rock.RadiusM, MinGap, MinAlpha, ContactAlpha);

	const FVector RelVel = (R1 - R0) / FMath::Max(Dt, KINDA_SMALL_NUMBER);
	if (ContactAlpha >= 0.0f)
	{
		Flags.bSpent = true;
		FAsteroidShipPose PoseAtContact;
		PoseAtContact.Position = FMath::Lerp(Pose0.Position, Pose1.Position, static_cast<double>(ContactAlpha));
		PoseAtContact.Rotation = FQuat::Slerp(Pose0.Rotation, Pose1.Rotation, ContactAlpha);
		PoseAtContact.Velocity = FMath::Lerp(Pose0.Velocity, Pose1.Velocity, static_cast<double>(ContactAlpha));
		ResolveContact(RockIndex, Rock, FMath::Lerp(R0, R1, static_cast<double>(ContactAlpha)), RelVel, PoseAtContact,
			T0 + static_cast<double>(ContactAlpha) * Dt);
		return;
	}

	// Near miss: at the step where the closest approach happens (inside it, or at its start right after approaching)
	const float GapStart = AsteroidField::DistanceToHull(Spec, R0) - Rock.RadiusM;
	const float GapEnd = AsteroidField::DistanceToHull(Spec, R1) - Rock.RadiusM;
	const bool bApproachingNow = GapEnd < GapStart;
	if (!Flags.bNearMissDone && Rock.Kind != EAsteroidRockKind::Junk)
	{
		const bool bClosestInStep = MinAlpha < 0.999f && (MinAlpha > 0.001f || Flags.bApproaching);
		if (bClosestInStep)
		{
			Flags.bNearMissDone = true;	// straight lines: it never comes closer again
			const float Gap = MinGap;
			const float Closing = static_cast<float>(RelVel.Size());
			if (Gap < Spec.NearMissDistanceM && Closing > Spec.NearMissMinClosingMs)
			{
				ResolveNearMiss(RockIndex, Rock, FMath::Lerp(R0, R1, static_cast<double>(MinAlpha)), Gap, Closing, T0 + static_cast<double>(MinAlpha) * Dt);
			}
		}
	}
	Flags.bApproaching = bApproachingNow;
}

void UAsteroidFieldComponent::ResolveContact(int32 RockIndex, const FAsteroidRock& Rock, const FVector& ContactShip,
	const FVector& RelVelShip, const FAsteroidShipPose& PoseAtContact, double ContactTime)
{
	using namespace TTMAsteroidFieldLocal;

	const FAsteroidFieldSpec& Spec = ReplicatedSpec;

	// The contact normal (ship frame): the hit shape's outward normal at the surface point nearest the rock's centre
	const FAsteroidHullPoint HullPoint = AsteroidField::QueryHull(Spec, ContactShip);
	FVector Normal = HullPoint.Normal;
	if (Normal.IsNearlyZero())
	{
		Normal = (-RelVelShip).GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			Normal = FVector::ForwardVector;
		}
	}

	// The touching point on the hull (ship frame, cm): every machine pins the shatter there, whatever its timing
	const FVector SurfaceShipCm = HullPoint.SurfaceM * 100.0;

	FAsteroidFieldHit Hit;
	Hit.RockIndex = static_cast<uint16>(RockIndex);
	Hit.TimeAfterBase = static_cast<float>(ContactTime - Rock.BaseServerTime);

	// Junk: never damages, no kick; gameplay-coder puts it on the windshield (F4c)
	if (Rock.Kind == EAsteroidRockKind::Junk)
	{
		Hit.Kind = EAsteroidContactKind::Junk;
		Hit.Zone = EShipDamageZone::Nose;
		AddHitRecord(Hit);
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Junk #%d (bit %d) splats on the nose at %.0f m/s."), RockIndex, Rock.JunkBit, RelVelShip.Size());
		OnJunkContact.Broadcast(RockIndex, Rock.JunkBit);
		MulticastRockHit(Hit.RockIndex, Hit.Kind, Hit.Zone, Hit.Severity, Normal, SurfaceShipCm, ContactTime);
		MarkNetDirty();
		return;
	}

	const float Closing = static_cast<float>(RelVelShip.Size());
	Hit.Zone = AsteroidField::ZoneForContact(Spec, ContactShip, RelVelShip, Rock.RadiusM, Rock.SideRoll);
	Hit.Severity = AsteroidField::SeverityForContact(Spec, Rock.Size, Closing);
	// Invulnerable after a hit, per severity: a contact that would be Heavy still damages after a Light hit
	const bool bInWindow = ContactTime - LastDamageTime < Spec.InvulnerabilitySeconds;
	const bool bGlancing = bInWindow && !(Hit.Severity == EShipHitSeverity::Heavy && LastDamageSeverity == EShipHitSeverity::Light);
	Hit.Kind = bGlancing ? EAsteroidContactKind::Glancing : EAsteroidContactKind::Hit;

	// Medium and large rocks bounce off the (infinitely heavy) hull; small ones shatter
	if (Rock.Size != EAsteroidRockSize::Small)
	{
		const FVector NormalNav = PoseAtContact.Rotation.RotateVector(Normal);
		const FVector RelVelNav = PoseAtContact.Rotation.RotateVector(RelVelShip);
		const double Into = FVector::DotProduct(RelVelNav, NormalNav);
		FVector RelOut = RelVelNav;
		if (Into < 0.0)
		{
			RelOut -= (1.0 + Spec.BounceRestitution) * Into * NormalNav;
		}
		RelOut += NormalNav * 2.0;	// always leaves the hull
		Hit.BounceVelocity = (PoseAtContact.Velocity + RelOut).GetClampedToMaxSize(FieldMaxBounceSpeedMs);
	}
	AddHitRecord(Hit);

	// Away from the impact side: minus the contact normal (ship frame, horizontal part) plus a smaller aft push. A nose hit
	// kicks aft, a starboard hit to port and a little aft, a roof or belly hit (no sideways part) aft.
	FVector KickDirection = FVector(-Normal.X, -Normal.Y, 0.0) + FVector::BackwardVector * Spec.KickAftBlend;
	if (KickDirection.SizeSquared() < UE_KINDA_SMALL_NUMBER)
	{
		KickDirection = FVector::BackwardVector;
	}
	KickDirection.Normalize();

	const TCHAR* ZoneId = ::ShipDamage::GetZoneId(Hit.Zone);
	if (bGlancing)
	{
		NetState.Glancing = static_cast<uint8>(FMath::Min(NetState.Glancing + 1, 255));
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Glancing blow: %s %s #%d on %s at %.0f m/s (%.2f s after the last hit): no damage."),
			AsteroidField::SizeName(Rock.Size), AsteroidField::KindName(Rock.Kind), RockIndex, ZoneId, Closing, ContactTime - LastDamageTime);
		KickLooseShipFrame(false, KickDirection, Spec.NearMissKickCmS, 10.0f, Spec.NearMissCameraJolt);
		CountNearMiss(ContactTime);	// F4.4: a glancing blow counts as a near miss (counter and mood)
		// F6c: a felt shove outside too (unbraced spacewalkers on a rail thrown off, the way loose bodies go inside)
		FVector GlanceForward, GlanceRight, GlanceUp;
		UEvaWorldSubsystem* GlanceEva = UEvaWorldSubsystem::Get(this);
		if (GlanceEva && GetShipBasis(GlanceForward, GlanceRight, GlanceUp))
		{
			GlanceEva->ServerAsteroidNearMiss(GlanceForward * KickDirection.X + GlanceRight * KickDirection.Y, TEXT("glancing blow"));
		}
	}
	else
	{
		LastDamageTime = ContactTime;
		LastDamageSeverity = Hit.Severity;
		if (!bTrackingRecovery)
		{
			RecoveryHitTime = ContactTime;
			RecoveryStartOffsetM = static_cast<float>(FVector2D(PoseAtContact.Position.Y, PoseAtContact.Position.Z).Size());
			RecoveryPeakOffsetM = RecoveryStartOffsetM;
			bRecoveryMidLogged = false;
		}
		bTrackingRecovery = true;
		const bool bHeavy = Hit.Severity == EShipHitSeverity::Heavy;
		if (bHeavy)
		{
			NetState.HitsHeavy = static_cast<uint8>(FMath::Min(NetState.HitsHeavy + 1, 255));
			++SessionHeavy;
		}
		else
		{
			NetState.HitsLight = static_cast<uint8>(FMath::Min(NetState.HitsLight + 1, 255));
		}
		++SessionHits;
		++FieldZoneHits[static_cast<int32>(Hit.Zone)];
		++SessionZoneHits[static_cast<int32>(Hit.Zone)];

		EShipZoneState After = EShipZoneState::Intact;
		UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
		if (!bGodMode && Damage)
		{
			After = Damage->ApplyHit(Hit.Zone, Hit.Severity, FName(TEXT("Asteroid")));
		}
		// The touching point: hull frame metres on the compound hull (X from the aft face), else from the capsule's centre
		const FVector Offset = Spec.bCompoundHull ? HullPoint.SurfaceM - Spec.HullShape.HullFrameOriginM
			: HullPoint.SurfaceM - FVector(Spec.HullCentreOffsetM, 0.0f, 0.0f);
		const TCHAR* PartName = HullPoint.Part == EAsteroidHullPart::Pod ? TEXT("pod")
			: (HullPoint.Part == EAsteroidHullPart::Wing ? TEXT("wing") : (HullPoint.Part == EAsteroidHullPart::Cone ? TEXT("cone") : TEXT("body")));
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] HIT: %s %s #%d on %s, %s at %.0f m/s (%s at %s X %+.1f, R %+.1f, U %+.1f m; normal %.2f %.2f %.2f)%s%s."),
			AsteroidField::SizeName(Rock.Size), AsteroidField::KindName(Rock.Kind), RockIndex, ZoneId,
			bHeavy ? TEXT("HEAVY") : TEXT("light"), Closing, PartName, Spec.bCompoundHull ? TEXT("HF") : TEXT("capsule"),
			Offset.X, Offset.Y, Offset.Z, Normal.X, Normal.Y, Normal.Z,
			bGodMode ? TEXT(" [NavFieldGod: no damage]") : TEXT(""),
			(!bGodMode && Damage) ? *FString::Printf(TEXT(" -> %s"), ::ShipDamage::GetStateId(Hit.Zone, After)) : TEXT(""));

		// Felt: loose bodies kicked, camera jolt on every screen (the volume replicates it), the nav jolted away from the
		// impact (AUTO recovers by itself)
		KickLooseShipFrame(true, KickDirection, bHeavy ? Spec.HeavyKickCmS : Spec.LightKickCmS,
			bHeavy ? Spec.HeavyKickSpreadCmS : Spec.LightKickSpreadCmS, bHeavy ? Spec.HeavyCameraJolt : Spec.LightCameraJolt);

		float Side = ContactShip.Y >= 0.0 ? -1.0f : 1.0f;
		if (FMath::Abs(ContactShip.Y) < 0.1)
		{
			Side = Rock.SideRoll < 0.5f ? -1.0f : 1.0f;
		}
		const float Jolt = bHeavy ? Spec.HeavyJoltDegS : Spec.LightJoltDegS;
		if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			Nav->ApplyHazardJolt(Side * Jolt, Side * Jolt, bHeavy ? Spec.HeavySpeedLossMs : 0.0f, TEXT("rock hit"));
		}

		OnFieldMoodEvent.Broadcast(EAsteroidFieldMoodEvent::RockHit, NetState.HitsLight + NetState.HitsHeavy);

		// F6c (Docs/EVA_Plan.md "Hazards while outside"): spacewalkers on a rail near the touching point are shaken off
		// (unless braced). The touching point through the draw actor's still ship frame (as the shatter cosmetic puts
		// it), else the zone's outside job point, else its hole.
		bool bHitWorld = false;
		FVector HitWorld = FVector::ZeroVector;
		if (DrawActor)
		{
			HitWorld = DrawActor->GetActorTransform().TransformPosition(SurfaceShipCm * (DrawActor->GetNavToWorldScale() / 100.0f));
			bHitWorld = true;
		}
		else if (const AShipDamageZoneActor* HitZoneActor = AShipDamageZoneActor::FindZoneActor(this, Hit.Zone))
		{
			HitWorld = HitZoneActor->HasOuterJob() ? HitZoneActor->GetOuterJobWorldTransform().GetLocation()
				: HitZoneActor->GetHoleWorldTransform().GetLocation();
			bHitWorld = true;
		}
		if (UEvaWorldSubsystem* HitEva = bHitWorld ? UEvaWorldSubsystem::Get(this) : nullptr)
		{
			HitEva->ServerAsteroidHit(HitWorld, bHeavy, ZoneId);
		}
	}

	MulticastRockHit(Hit.RockIndex, Hit.Kind, Hit.Zone, Hit.Severity, Normal, SurfaceShipCm, ContactTime);
	MarkNetDirty();
}

void UAsteroidFieldComponent::ResolveNearMiss(int32 RockIndex, const FAsteroidRock& Rock, const FVector& ClosestShip, float GapM,
	float ClosingMs, double Now)
{
	const FAsteroidFieldSpec& Spec = ReplicatedSpec;
	if (Now - LastNearMissTime < Spec.NearMissCooldownSeconds)
	{
		UE_LOG(LogAsteroidField, Verbose, TEXT("[Field] Near miss #%d at %.1f m skipped (cooldown)."), RockIndex, GapM);
		return;
	}
	CountNearMiss(Now);

	// Sideways away from the rock (one that passed over or under: a seeded side)
	float Side = ClosestShip.Y >= 0.0 ? -1.0f : 1.0f;
	if (FMath::Abs(ClosestShip.Y) < 0.5)
	{
		Side = Rock.SideRoll < 0.5f ? -1.0f : 1.0f;
	}
	KickLooseShipFrame(false, FVector(0.0f, Side, 0.0f), Spec.NearMissKickCmS, 10.0f, Spec.NearMissCameraJolt);

	// F6c: the same shove outside, like a hard turn (unbraced spacewalkers on a rail thrown off sideways)
	FVector MissForward, MissRight, MissUp;
	UEvaWorldSubsystem* MissEva = UEvaWorldSubsystem::Get(this);
	if (MissEva && GetShipBasis(MissForward, MissRight, MissUp))
	{
		MissEva->ServerAsteroidNearMiss(MissRight * Side, TEXT("near miss"));
	}

	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Near miss: %s %s #%d passed %.1f m off the hull at %.0f m/s (%s side)."),
		AsteroidField::SizeName(Rock.Size), AsteroidField::KindName(Rock.Kind), RockIndex, GapM, ClosingMs,
		ClosestShip.Y >= 0.0 ? TEXT("right") : TEXT("left"));

	FVector Direction = AsteroidField::QueryHull(Spec, ClosestShip).Normal;
	MulticastNearMiss(static_cast<uint16>(RockIndex), Direction.IsNearlyZero() ? FVector::RightVector : Direction, Now);
	MarkNetDirty();
}

void UAsteroidFieldComponent::CountNearMiss(double Now)
{
	LastNearMissTime = Now;
	NetState.NearMisses = static_cast<uint8>(FMath::Min(NetState.NearMisses + 1, 255));
	++SessionNearMisses;
	++MoodNearMissesThisField;
	if (MoodNearMissesThisField <= ReplicatedSpec.MaxMoodNearMissesPerField)
	{
		OnFieldMoodEvent.Broadcast(EAsteroidFieldMoodEvent::NearMiss, MoodNearMissesThisField);
	}
}

void UAsteroidFieldComponent::UpdateRecoveryLog(const FShipNavNetState& Sim)
{
	if (!bTrackingRecovery)
	{
		return;
	}
	const float Offset = FVector2D(Sim.Lateral, Sim.Vertical).Size();
	RecoveryPeakOffsetM = FMath::Max(RecoveryPeakOffsetM, Offset);
	const double Since = Sim.ServerTime - RecoveryHitTime;
	if (!bRecoveryMidLogged && Since >= 2.0)
	{
		bRecoveryMidLogged = true;
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] 2 s after the hit: lane offset R %+.1f U %+.1f m, heading %+.1f deg, %.0f m/s (%s)."),
			Sim.Lateral, Sim.Vertical, Sim.Attitude.Yaw, Sim.Speed, Sim.bAutopilot ? TEXT("AUTO") : TEXT("manual"));
	}
	const bool bSettled = Offset < 0.5f && FMath::Abs(Sim.YawRate) < 0.2f && FMath::Abs(Sim.Attitude.Yaw) < 0.5;
	if ((Since > 0.5 && bSettled) || Since > 30.0 || Sim.Mode != EShipNavMode::Flight)
	{
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] AUTO recovery after the hit: lane offset %.1f m at the hit, peak %.1f m, %s %.1f s after it (now R %+.1f U %+.1f m, %s)."),
			RecoveryStartOffsetM, RecoveryPeakOffsetM, bSettled ? TEXT("back on the axis") : TEXT("not settled"), Since,
			Sim.Lateral, Sim.Vertical, Sim.bAutopilot ? TEXT("AUTO") : TEXT("manual"));
		bTrackingRecovery = false;
	}
}

bool UAsteroidFieldComponent::GetShipBasis(FVector& OutForward, FVector& OutRight, FVector& OutUp) const
{
	if (const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this))
	{
		const FTransform Pivot = Exterior->GetShipPivotTransform();
		OutForward = Pivot.GetUnitAxis(EAxis::X);
		OutRight = Pivot.GetUnitAxis(EAxis::Y);
		OutUp = Pivot.GetUnitAxis(EAxis::Z);
		return true;
	}
	if (const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
	{
		OutForward = Volume->GetNoseDirection();
		OutUp = FVector::UpVector;
		OutRight = FVector::CrossProduct(OutUp, OutForward).GetSafeNormal();
		return !OutForward.IsNearlyZero();
	}
	return false;
}

void UAsteroidFieldComponent::KickLooseShipFrame(bool bRockHit, const FVector& ShipFrameDirection, float SpeedCmS, float SpreadCmS, float CameraJolt)
{
	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	FVector Forward, Right, Up;
	if (!Volume || !GetShipBasis(Forward, Right, Up))
	{
		return;
	}
	const FVector World = (Forward * ShipFrameDirection.X + Right * ShipFrameDirection.Y).GetSafeNormal() * SpeedCmS;
	Volume->KickAllLooseAs(bRockHit ? EShipMotionImpulseKind::RockHit : EShipMotionImpulseKind::NearMiss, World, SpreadCmS, CameraJolt);
}

void UAsteroidFieldComponent::AddHitRecord(const FAsteroidFieldHit& Hit)
{
	NetState.Hits.RemoveAll([&Hit](const FAsteroidFieldHit& Old) { return Old.RockIndex == Hit.RockIndex; });
	if (NetState.Hits.Num() >= MaxReplicatedHits)
	{
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Hit list full (%d): rock #%d still counts, but clients may still draw it."), MaxReplicatedHits, Hit.RockIndex);
		return;
	}
	NetState.Hits.Add(Hit);
	RebuildHitLookup();
}

void UAsteroidFieldComponent::ExpireDebugRocks(const FShipNavNetState& Sim)
{
	if (NetState.DebugRocks.Num() == 0)
	{
		return;
	}
	for (const FAsteroidRock& Rock : NetState.DebugRocks)
	{
		if (Rock.GetPositionAt(Sim.ServerTime).X > Sim.Distance - TTMAsteroidFieldLocal::FieldDebugRockExpireBehindM)
		{
			return;
		}
	}
#if !UE_BUILD_SHIPPING
	if (TTMAsteroidFieldLocal::CVarFieldKeepDebugRocks.GetValueOnGameThread() != 0)
	{
		return;
	}
#endif
	ClearDebugRocks(TEXT("all behind the ship"));
}

void UAsteroidFieldComponent::ClearDebugRocks(const TCHAR* Why)
{
	if (NetState.DebugRocks.Num() == 0)
	{
		return;
	}
	NetState.DebugRocks.Reset();
	NetState.Hits.RemoveAll([](const FAsteroidFieldHit& Hit) { return IsDebugFamily(Hit.RockIndex); });
	NetState.Busts.RemoveAll([](const FAsteroidBust& Bust) { return IsDebugFamily(Bust.RockIndex); });
	for (auto It = ServerBoltHits.CreateIterator(); It; ++It)
	{
		if (IsDebugFamily(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = FragmentFlags.CreateIterator(); It; ++It)
	{
		if (IsDebugFamily(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	RemovePendingSaves([](int32 Index) { return IsDebugFamily(Index); });
	for (FRockServerFlags& Flags : DebugFlags)
	{
		Flags = FRockServerFlags();
	}
	NextDebugSlot = 0;
	RebuildHitLookup();
	RefreshBusts();
	MarkNetDirty();
	UE_LOG(LogAsteroidField, Log, TEXT("[Field] Debug rocks cleared (%s)."), Why);
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: generation, lookup, queries

void UAsteroidFieldComponent::OnRep_NetState()
{
	RefreshGenerated();
	if (NetState.State == ShownState)
	{
		bHaveNetState = true;
		return;
	}

	// A late joiner (values before BeginPlay, or an Active field woken seconds ago) takes the state silently: the F4c
	// field-entry PA line must not replay mid-field
	const bool bBeforeBeginPlay = !HasBegunPlay();
	const bool bStaleWake = NetState.State == EAsteroidFieldState::Active && GetServerNow() - NetState.WakeServerTime > 3.0;
	const bool bSilent = bBeforeBeginPlay || (!bHaveNetState && bStaleWake) || (bStaleWake && ShownState != EAsteroidFieldState::Active);
	bHaveNetState = true;
	ShownState = NetState.State;
	if (bSilent)
	{
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Client joined with the field %s (woken %.1f s ago): no state event."),
			AsteroidField::StateName(ShownState), GetServerNow() - NetState.WakeServerTime);
		return;
	}
	OnFieldStateChanged.Broadcast(ShownState);
}

void UAsteroidFieldComponent::ApplyNewAims()
{
	if (!bGenerated || NetState.State != EAsteroidFieldState::Active)
	{
		return;
	}
	while (AppliedAimCount < NetState.Aims.Num())
	{
		const FAsteroidAimSnapshot& Aim = NetState.Aims[AppliedAimCount++];
		const int32 Turned = AsteroidField::ApplyReaim(ReplicatedSpec, NetState, Aim, Rocks);
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s re-aim %s at %.2f s: ship %.0f m (R %+.1f U %+.1f), %d crosser(s) turned toward it%s."),
			HasServerAuthority() ? TEXT("Server") : TEXT("Client"),
			Aim.bPathChange ? TEXT("(AUTO path change)") : *FString::Printf(TEXT("#%d"), Aim.Index), Aim.ServerTime,
			Aim.ShipPos.X, Aim.ShipPos.Y, Aim.ShipPos.Z, Turned,
			Aim.Weave.IsActive() ? *FString::Printf(TEXT(" (AUTO path: weave %+.1f m every %.0f m, %.0f -> %.0f m/s%s)"), Aim.Weave.Path.AmplitudeM,
				Aim.Weave.Path.WavelengthM, Aim.Weave.SpeedMs, Aim.Weave.TargetSpeedMs, Aim.Weave.bOnRail ? TEXT(", rail") : TEXT("")) : TEXT(""));
	}
}

void UAsteroidFieldComponent::OnRep_Spec()
{
	RefreshGenerated();
}

void UAsteroidFieldComponent::RefreshGenerated()
{
	if (NetState.State != EAsteroidFieldState::Active)
	{
		if (bGenerated)
		{
			Rocks.Reset();
			Decor.Reset();
			bGenerated = false;
		}
		RebuildHitLookup();
		RefreshBusts();
		return;
	}

	// Clients wait for the spec the field was woken with
	if (!HasServerAuthority() && ReplicatedSpecSerial != NetState.SpecSerial)
	{
		RebuildHitLookup();
		RefreshBusts();
		return;
	}

	if (bGenerated && GeneratedSeed == NetState.Seed && GeneratedWakeSerial == NetState.WakeSerial && GeneratedSpecSerial == NetState.SpecSerial)
	{
		ApplyNewAims();
		RebuildHitLookup();
		RefreshBusts();
		return;
	}

	const int32 Dropped = AsteroidField::GenerateAsteroidField(ReplicatedSpec, NetState, Rocks, Decor);
	GeneratedSeed = NetState.Seed;
	GeneratedWakeSerial = NetState.WakeSerial;
	GeneratedSpecSerial = NetState.SpecSerial;
	bGenerated = true;
	AppliedAimCount = 0;
	ApplyNewAims();	// a late joiner re-aims from every snapshot so far
	RebuildHitLookup();
	FragmentsBuiltFrom = -1;	// the parents changed: build the fragments again
	RefreshBusts();

	UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s generated seed %d: %d rocks, %d decor%s."),
		HasServerAuthority() ? TEXT("Server") : TEXT("Client"), NetState.Seed, Rocks.Num(), Decor.Num(),
		Dropped > 0 ? *FString::Printf(TEXT(", %d drifter(s) dropped (no clear spot)"), Dropped) : TEXT(""));
}

void UAsteroidFieldComponent::RebuildHitLookup()
{
	if (HitLookup.Num() != AsteroidField::MaxRockIndex)
	{
		HitLookup.Init(INDEX_NONE, AsteroidField::MaxRockIndex);
	}
	else
	{
		for (int16& Entry : HitLookup)
		{
			Entry = INDEX_NONE;
		}
	}
	for (int32 Index = 0; Index < NetState.Hits.Num(); ++Index)
	{
		if (HitLookup.IsValidIndex(NetState.Hits[Index].RockIndex))
		{
			HitLookup[NetState.Hits[Index].RockIndex] = static_cast<int16>(Index);
		}
	}
}

const FAsteroidRock* UAsteroidFieldComponent::FindRock(int32 RockIndex) const
{
	if (AsteroidField::IsFragmentIndex(RockIndex))
	{
		const int32 At = FragmentIds.Find(RockIndex);
		return FragmentRocks.IsValidIndex(At) ? &FragmentRocks[At] : nullptr;
	}
	if (RockIndex >= DebugRockIndexBase)
	{
		const int32 Slot = RockIndex - DebugRockIndexBase;
		return NetState.DebugRocks.IsValidIndex(Slot) ? &NetState.DebugRocks[Slot] : nullptr;
	}
	if (!bGenerated || NetState.State != EAsteroidFieldState::Active)
	{
		return nullptr;
	}
	return Rocks.IsValidIndex(RockIndex) ? &Rocks[RockIndex] : nullptr;
}

bool UAsteroidFieldComponent::EvaluateRock(int32 RockIndex, double ServerTime, FVector& OutPosition, FQuat& OutRotation, bool& bOutVisible) const
{
	const FAsteroidRock* Rock = FindRock(RockIndex);
	if (!Rock)
	{
		return false;
	}

	OutPosition = Rock->GetPositionAt(ServerTime);
	OutRotation = Rock->GetRotationAt(ServerTime);
	bOutVisible = true;

	const int32 HitIndex = HitLookup.IsValidIndex(RockIndex) ? HitLookup[RockIndex] : INDEX_NONE;
	if (HitIndex != INDEX_NONE && NetState.Hits.IsValidIndex(HitIndex))
	{
		const FAsteroidFieldHit& Hit = NetState.Hits[HitIndex];
		const double HitTime = Rock->BaseServerTime + Hit.TimeAfterBase;
		if (ServerTime >= HitTime)
		{
			const FVector AtHit = Rock->GetPositionAt(HitTime);
			if (Rock->Size == EAsteroidRockSize::Small || Hit.Kind == EAsteroidContactKind::Junk)
			{
				OutPosition = AtHit;
				bOutVisible = false;	// shattered, or stuck on the windshield
			}
			else
			{
				OutPosition = AtHit + FVector(Hit.BounceVelocity) * (ServerTime - HitTime);
			}
		}
	}
	// Pillbox P2: busted (shattered, or split into its fragments) from the bust on
	const FAsteroidBust* Bust = FindBust(RockIndex);
	if (Bust && ServerTime >= Bust->ServerTime)
	{
		OutPosition = Bust->GetPositionM();
		bOutVisible = false;
	}
	if (ServerTime < Rock->BaseServerTime && AsteroidField::IsFragmentIndex(RockIndex))
	{
		bOutVisible = false;	// a fragment before its split
	}
	return true;
}

bool UAsteroidFieldComponent::HasLiveRocks() const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav || Nav->GetRenderState().Mode != EShipNavMode::Flight)
	{
		return false;
	}
	return (NetState.State == EAsteroidFieldState::Active && bGenerated) || NetState.DebugRocks.Num() > 0 || FragmentRocks.Num() > 0;
}

double UAsteroidFieldComponent::GetRenderServerTime() const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	return Nav ? Nav->GetRenderState().ServerTime : GetServerNow();
}

bool UAsteroidFieldComponent::GetRenderShipPose(FAsteroidShipPose& OutPose) const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return false;
	}
	const FShipNavNetState& State = Nav->GetRenderState();
	OutPose.Position = FVector(State.Distance, State.Lateral, State.Vertical);
	OutPose.Rotation = Nav->GetDrawAttitude();	// what the exterior root draws the sky with (scripted roll included)
	OutPose.Velocity = State.GetRouteVelocity();
	return true;
}

FString UAsteroidFieldComponent::GetFieldSectionName() const
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		return FString();
	}
	switch (NetState.State)
	{
	case EAsteroidFieldState::Planned:
		return TEXT("planned");
	case EAsteroidFieldState::Passed:
		return TEXT("passed");
	case EAsteroidFieldState::Active:
		break;
	default:
		return FString();
	}

	const float X = Nav->GetRenderState().Distance;
	const float Length = FMath::Max(NetState.FieldEndX - NetState.FieldStartX, 1.0f);
	const float Ramp = ReplicatedSpec.RampShare * Length;
	if (X < NetState.FieldStartX)
	{
		return TEXT("approach");
	}
	if (X < NetState.FieldStartX + Ramp)
	{
		return TEXT("entry");
	}
	if (X < NetState.FieldEndX - Ramp)
	{
		return TEXT("core");
	}
	if (X < NetState.FieldEndX)
	{
		return TEXT("exit");
	}
	return TEXT("behind");
}

int32 UAsteroidFieldComponent::GetRadarContacts(TArray<FAsteroidRadarContact>& OutContacts, float AheadM, float BehindM, float SideM) const
{
	OutContacts.Reset();
	FAsteroidShipPose Ship;
	if (!HasLiveRocks() || !GetRenderShipPose(Ship))
	{
		return 0;
	}

	const double Now = GetRenderServerTime();
	const FQuat Inverse = Ship.Rotation.Inverse();
	const FAsteroidFieldSpec& Spec = ReplicatedSpec;

	auto Consider = [&](int32 RockIndex, const FAsteroidRock& Rock)
	{
		// Spent rocks (hit, glancing, junk on the glass) are not on the radar from their contact on
		const int32 HitIndex = HitLookup.IsValidIndex(RockIndex) ? HitLookup[RockIndex] : INDEX_NONE;
		if (HitIndex != INDEX_NONE && NetState.Hits.IsValidIndex(HitIndex)
			&& Now >= Rock.BaseServerTime + NetState.Hits[HitIndex].TimeAfterBase)
		{
			return;
		}
		// Pillbox P2: busted rocks leave the radar at their bust, fragments join it at theirs
		if (IsRockBustedAt(RockIndex, Now) || (AsteroidField::IsFragmentIndex(RockIndex) && Now < Rock.BaseServerTime))
		{
			return;
		}
		const FVector Position = Rock.GetPositionAt(Now);
		const FVector Relative = Position - Ship.Position;
		if (Relative.X > AheadM || Relative.X < -BehindM || FMath::Abs(Relative.Y) > SideM || FMath::Abs(Relative.Z) > SideM)
		{
			return;
		}

		FAsteroidRadarContact& Contact = OutContacts.AddDefaulted_GetRef();
		Contact.RockIndex = RockIndex;
		Contact.Size = Rock.Size;
		Contact.Kind = Rock.Kind;
		Contact.bJunk = Rock.Kind == EAsteroidRockKind::Junk;
		Contact.RadiusM = Rock.RadiusM;
		Contact.NavPositionM = Position;
		Contact.RouteRelativeM = Relative;
		Contact.ShipFrameM = Inverse.RotateVector(Relative);
		const FVector RockVelocity = Rock.GetVelocityAt(Now);
		Contact.VelocityMs = RockVelocity;
		Contact.RelativeVelocityMs = RockVelocity - Ship.Velocity;
		AsteroidField::PredictCollision(Spec, Ship, Rock, Position, RockVelocity, Contact);
	};

	if (NetState.State == EAsteroidFieldState::Active && bGenerated)
	{
		for (int32 Index = 0; Index < Rocks.Num(); ++Index)
		{
			Consider(Index, Rocks[Index]);
		}
	}
	for (int32 Slot = 0; Slot < NetState.DebugRocks.Num(); ++Slot)
	{
		Consider(DebugRockIndexBase + Slot, NetState.DebugRocks[Slot]);
	}
	for (int32 Index = 0; Index < FragmentRocks.Num() && Index < FragmentIds.Num(); ++Index)
	{
		Consider(FragmentIds[Index], FragmentRocks[Index]);
	}
	return OutContacts.Num();
}

bool UAsteroidFieldComponent::GetNearestThreat(FAsteroidRadarContact& OutThreat, float MaxSeconds) const
{
	TArray<FAsteroidRadarContact> Contacts;
	GetRadarContacts(Contacts, 2000.0f, 400.0f, 2000.0f);

	bool bFound = false;
	float Best = TNumericLimits<float>::Max();
	for (const FAsteroidRadarContact& Contact : Contacts)
	{
		if (!Contact.bThreat || Contact.bJunk)
		{
			continue;
		}
		const float When = Contact.TimeToContactS >= 0.0f ? Contact.TimeToContactS : Contact.TimeToClosestS;
		if (When <= MaxSeconds && When < Best)
		{
			Best = When;
			OutThreat = Contact;
			bFound = true;
		}
	}
	return bFound;
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: tick, drawing, cosmetics

void UAsteroidFieldComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Cheap: only regenerates when the seed, wake or spec changed (covers values that arrived before BeginPlay)
	if (!HasServerAuthority())
	{
		const bool bWant = NetState.State == EAsteroidFieldState::Active;
		const bool bStale = bGenerated != bWant || (bWant && (GeneratedSeed != NetState.Seed || GeneratedWakeSerial != NetState.WakeSerial
			|| GeneratedSpecSerial != NetState.SpecSerial || AppliedAimCount < NetState.Aims.Num()));
		if (bStale)
		{
			RefreshGenerated();
		}
		else
		{
			RefreshBusts();	// cheap unless the bust list changed
		}
	}

	UpdateDrawActor();
	FlushPendingCosmetics();
}

void UAsteroidFieldComponent::UpdateDrawActor()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!DrawActor && HasLiveRocks())
	{
		FActorSpawnParameters Params;
		Params.Name = MakeUniqueObjectName(World, AAsteroidFieldActor::StaticClass(), TEXT("AsteroidField"));
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		DrawActor = World->SpawnActor<AAsteroidFieldActor>(AAsteroidFieldActor::StaticClass(), FTransform::Identity, Params);
		if (DrawActor)
		{
			DrawActor->SetField(this);
			UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s: drawing actor spawned."), HasServerAuthority() ? TEXT("Server") : TEXT("Client"));
		}
	}
}

void UAsteroidFieldComponent::MulticastRockHit_Implementation(uint16 RockIndex, EAsteroidContactKind Kind, EShipDamageZone Zone,
	EShipHitSeverity Severity, FVector_NetQuantizeNormal ImpactDirectionShip, FVector_NetQuantize ContactShipCm, double ContactServerTime)
{
	using namespace TTMAsteroidFieldLocal;

	if (PendingCosmetics.Num() >= FieldMaxPendingCosmetics)
	{
		PendingCosmetics.RemoveAt(0);
	}
	FPendingCosmetic& Pending = PendingCosmetics.AddDefaulted_GetRef();
	Pending.ServerTime = ContactServerTime;
	Pending.QueuedRealTime = FPlatformTime::Seconds();
	Pending.bNearMiss = false;
	Pending.Contact.RockIndex = RockIndex;
	Pending.Contact.Kind = Kind;
	Pending.Contact.Zone = Zone;
	Pending.Contact.Severity = Severity;
	Pending.Contact.ImpactDirectionShip = ImpactDirectionShip;
	Pending.ContactShipCm = ContactShipCm;
	if (const FAsteroidRock* Rock = FindRock(RockIndex))
	{
		Pending.Contact.Size = Rock->Size;
		Pending.Contact.JunkBit = Rock->JunkBit;
	}
}

void UAsteroidFieldComponent::MulticastNearMiss_Implementation(uint16 RockIndex, FVector_NetQuantizeNormal RockDirectionShip, double ServerTime)
{
	using namespace TTMAsteroidFieldLocal;

	if (PendingCosmetics.Num() >= FieldMaxPendingCosmetics)
	{
		PendingCosmetics.RemoveAt(0);
	}
	FPendingCosmetic& Pending = PendingCosmetics.AddDefaulted_GetRef();
	Pending.ServerTime = ServerTime;
	Pending.QueuedRealTime = FPlatformTime::Seconds();
	Pending.bNearMiss = true;
	Pending.Contact.RockIndex = RockIndex;
	Pending.NearMissDirection = RockDirectionShip;
}

void UAsteroidFieldComponent::MulticastRockChip_Implementation(uint16 RockIndex, uint8 Hits, double ContactServerTime)
{
	using namespace TTMAsteroidFieldLocal;

	if (PendingCosmetics.Num() >= FieldMaxPendingCosmetics)
	{
		PendingCosmetics.RemoveAt(0);
	}
	FPendingCosmetic& Pending = PendingCosmetics.AddDefaulted_GetRef();
	Pending.ServerTime = ContactServerTime;
	Pending.QueuedRealTime = FPlatformTime::Seconds();
	Pending.bChip = true;
	Pending.ChipHits = Hits;
	Pending.Contact.RockIndex = RockIndex;
}

void UAsteroidFieldComponent::FlushPendingCosmetics()
{
	using namespace TTMAsteroidFieldLocal;

	if (PendingCosmetics.Num() == 0)
	{
		return;
	}

	const double RenderTime = GetRenderServerTime();
	const double RealNow = FPlatformTime::Seconds();
	FAsteroidShipPose Ship;
	const bool bPose = GetRenderShipPose(Ship);

	for (int32 Index = 0; Index < PendingCosmetics.Num();)
	{
		const FPendingCosmetic Pending = PendingCosmetics[Index];
		if (RenderTime < Pending.ServerTime && RealNow - Pending.QueuedRealTime < FieldCosmeticMaxDelaySeconds)
		{
			++Index;
			continue;
		}
		PendingCosmetics.RemoveAt(Index);

		// Where the rock is drawn on this machine at the contact
		FVector RockWorld = FVector::ZeroVector;
		float DrawScale = 1.0f;
		bool bRockWorld = false;
		FVector RockNav;
		FQuat RockRot;
		bool bVisible = false;
		const FAsteroidRock* Rock = FindRock(Pending.Contact.RockIndex);
		if (Rock && bPose && DrawActor && EvaluateRock(Pending.Contact.RockIndex, Pending.ServerTime, RockNav, RockRot, bVisible))
		{
			bRockWorld = DrawActor->NavToWorld(Ship, RockNav, Rock->RadiusM, RockWorld, DrawScale);
		}

		// Pillbox P2: a chip, or a bust (its record by serial: shatter chunks, the gravel, the event)
		if (Pending.bChip || Pending.bBust)
		{
			const FAsteroidBust* Bust = nullptr;
			if (Pending.bBust)
			{
				for (const FAsteroidBust& Each : NetState.Busts)
				{
					if (Each.Serial == Pending.BustSerial)
					{
						Bust = &Each;
						break;
					}
				}
				if (!Bust)
				{
					continue;	// cleared since (a new field, a restart)
				}
			}
			if (bRockWorld && DrawActor)
			{
				const FVector Outward = (RockWorld - DrawActor->GetActorLocation()).GetSafeNormal();
				// The gun's chunks: 12 for a bust, 6 for a medium split, 4 for a chip
				const int32 Chunks = Pending.bChip ? DrawActor->BounceChunks
					: (Bust && Bust->Kind == EAsteroidBustKind::Split ? DrawActor->SplitChunks : DrawActor->ShatterChunks);
				DrawActor->PlayShatter(RockWorld, DrawScale, Pending.bChip, Outward, FVector::ZeroVector, Chunks);
			}
			if (bRockWorld)
			{
				PlayCosmeticSound(ShatterSound, RockWorld, Pending.bChip ? 0.5f : 1.0f);
			}
			if (Pending.bChip)
			{
				FAsteroidChipEvent Chip;
				Chip.RockIndex = Pending.Contact.RockIndex;
				Chip.Size = Rock ? Rock->Size : EAsteroidRockSize::Medium;
				Chip.Hits = Pending.ChipHits;
				Chip.WorldLocation = RockWorld;
				OnRockChipped.Broadcast(Chip);
				continue;
			}
			FAsteroidBustEvent Event;
			Event.RockIndex = Bust->RockIndex;
			Event.Kind = Bust->Kind;
			Event.bSave = Bust->bSave;
			Event.FragmentsDue = Bust->FragmentsDue;
			Event.Size = Rock ? Rock->Size : EAsteroidRockSize::Small;
			if (Bust->Kind == EAsteroidBustKind::Split)
			{
				Event.FragmentA = AsteroidField::FragmentIndex(Bust->RockIndex, 0);
				Event.FragmentB = AsteroidField::FragmentIndex(Bust->RockIndex, 1);
			}
			Event.WorldLocation = RockWorld;
			Event.DrawScale = DrawScale;
			// This bust's own totals (not the state's now: two busts shown in one update would both read the later)
			Event.RocksBusted = Bust->RunBusted;
			Event.RocksSaved = Bust->RunSaved;
			UE_LOG(LogAsteroidField, Log, TEXT("[Field] %s: bust serial %d #%d (%s%s) shown at %.2f s (render %.2f)."),
				HasServerAuthority() ? TEXT("Server") : TEXT("Client"), Bust->Serial, Event.RockIndex,
				Bust->Kind == EAsteroidBustKind::Split ? TEXT("split") : TEXT("shatter"), Bust->bSave ? TEXT(", SAVE") : TEXT(""),
				Pending.ServerTime, RenderTime);
			OnRockBusted.Broadcast(Event);
			continue;
		}

		if (Pending.bNearMiss)
		{
			if (bRockWorld)
			{
				const int32 SizeIndex = Rock ? FMath::Clamp(static_cast<int32>(Rock->Size), 0, 2) : 1;
				PlayCosmeticSound(NearMissSound, RockWorld, static_cast<float>(NearMissVolumeBySize[SizeIndex]));
			}
			OnNearMiss.Broadcast(Pending.Contact.RockIndex, Pending.NearMissDirection);
			continue;
		}

		FAsteroidContactEvent Contact = Pending.Contact;
		const AShipDamageZoneActor* ZoneActor = AShipDamageZoneActor::FindZoneActor(this, Contact.Zone);
		// The contact pinned to the hull: the server's ship-frame touching point through this machine's still ship frame, pushed
		// out along the normal (the render pose and the contact time differ by up to a frame: ~2 m at 120 m/s)
		FVector TouchPoint = bRockWorld ? RockWorld : FVector::ZeroVector;
		FVector NormalWorld = FVector::ZeroVector;
		if (DrawActor)
		{
			const FTransform Pivot = DrawActor->GetActorTransform();
			NormalWorld = Pivot.TransformVectorNoScale(Contact.ImpactDirectionShip).GetSafeNormal();
			const FVector LocalCm = Pending.ContactShipCm * (DrawActor->GetNavToWorldScale() / 100.0f);
			TouchPoint = Pivot.TransformPosition(LocalCm) + NormalWorld * DrawActor->ShatterOutsideMarginCm;
		}
		const FVector HolePoint = ZoneActor ? ZoneActor->GetHoleWorldTransform().GetLocation() : TouchPoint;
		Contact.WorldLocation = DrawActor ? TouchPoint : HolePoint;

		switch (Contact.Kind)
		{
		case EAsteroidContactKind::Junk:
			PlayCosmeticSound(JunkSplatSound, HolePoint);
			break;
		case EAsteroidContactKind::Glancing:
			PlayCosmeticSound(GlancingSound, HolePoint);
			break;
		case EAsteroidContactKind::Hit:
		default:
			PlayCosmeticSound(Contact.Severity == EShipHitSeverity::Heavy ? HitHeavySound : HitLightSound, HolePoint);
			break;
		}
		// A small rock breaks on the hull: gravel layered on the clang or scrape (F4c, brief section 6)
		if (Contact.Kind != EAsteroidContactKind::Junk && Contact.Size == EAsteroidRockSize::Small)
		{
			PlayCosmeticSound(ShatterSound, HolePoint);
		}
		// Chunks outside the ship at the rock's touching side: a small rock shatters, a medium or large one chips as it bounces
		if (Contact.Kind != EAsteroidContactKind::Junk && Rock && DrawActor)
		{
			// The rock's incoming velocity relative to the ship: route frame -> ship frame -> world (cm/s)
			const FVector RelRoute = Rock->GetVelocityAt(Pending.ServerTime - 0.01) - Ship.Velocity;
			const FVector RelWorldCmS = DrawActor->GetActorTransform().TransformVectorNoScale(Ship.Rotation.Inverse().RotateVector(RelRoute)) * 100.0f;
			DrawActor->PlayShatter(TouchPoint, bRockWorld ? DrawScale : 1.0f, Contact.Size != EAsteroidRockSize::Small, NormalWorld, RelWorldCmS);
		}
		OnRockContact.Broadcast(Contact);
	}
}

void UAsteroidFieldComponent::PreloadCosmeticSounds()
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	NextSoundPreloadTime = World->GetTimeSeconds() + 10.0;
	for (const TSoftObjectPtr<USoundBase>* Slot : { &HitLightSound, &HitHeavySound, &GlancingSound, &ShatterSound, &NearMissSound, &JunkSplatSound })
	{
		if (Slot->IsNull() || Slot->Get())
		{
			continue;
		}
		const FString PackageName = Slot->ToSoftObjectPath().GetLongPackageName();
		if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
		{
			continue;	// not imported yet: silent, retried in 10 s at the earliest
		}
		if (USoundBase* Loaded = Slot->LoadSynchronous())
		{
			PreloadedSounds.AddUnique(Loaded);
		}
	}
}

void UAsteroidFieldComponent::PlayCosmeticSound(const TSoftObjectPtr<USoundBase>& Sound, const FVector& Location, float VolumeMultiplier)
{
	if (Sound.IsNull())
	{
		return;
	}
	USoundBase* Loaded = Sound.Get();
	if (!Loaded)
	{
		// Missing (not imported): look again now and then, never on every contact
		const UWorld* World = GetWorld();
		if (World && World->GetTimeSeconds() >= NextSoundPreloadTime)
		{
			PreloadCosmeticSounds();
			Loaded = Sound.Get();
		}
	}
	if (Loaded)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Loaded, Location, FMath::Max(VolumeMultiplier, 0.0f));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Pillbox P2: busts, splits, the shot test

bool UAsteroidFieldComponent::IsDebugFamily(int32 RockIndex)
{
	const int32 Rock = AsteroidField::IsFragmentIndex(RockIndex) ? AsteroidField::FragmentParent(RockIndex) : RockIndex;
	return Rock >= DebugRockIndexBase && Rock < DebugRockIndexBase + MaxDebugRocks;
}

bool UAsteroidFieldComponent::IsServerBusted(int32 RockIndex) const
{
	return FindBust(RockIndex) != nullptr;
}

bool UAsteroidFieldComponent::IsServerSpent(int32 RockIndex) const
{
	if (!HasServerAuthority())
	{
		return false;
	}
	if (AsteroidField::IsFragmentIndex(RockIndex))
	{
		const FRockServerFlags* Flags = FragmentFlags.Find(RockIndex);
		return Flags && Flags->bSpent;
	}
	if (RockIndex >= DebugRockIndexBase)
	{
		return RockIndex < DebugRockIndexBase + MaxDebugRocks && DebugFlags[RockIndex - DebugRockIndexBase].bSpent;
	}
	return RockFlags.IsValidIndex(RockIndex) && RockFlags[RockIndex].bSpent;
}

UAsteroidFieldComponent::FRockServerFlags& UAsteroidFieldComponent::FlagsFor(int32 RockIndex)
{
	if (AsteroidField::IsFragmentIndex(RockIndex))
	{
		return FragmentFlags.FindOrAdd(RockIndex);
	}
	if (RockIndex >= DebugRockIndexBase)
	{
		return DebugFlags[FMath::Clamp(RockIndex - DebugRockIndexBase, 0, MaxDebugRocks - 1)];
	}
	if (!RockFlags.IsValidIndex(RockIndex))
	{
		RockFlags.SetNum(FMath::Max(RockIndex + 1, Rocks.Num()));
	}
	return RockFlags[RockIndex];
}

const FAsteroidBust* UAsteroidFieldComponent::FindBust(int32 RockIndex) const
{
	const int32 At = BustLookup.IsValidIndex(RockIndex) ? BustLookup[RockIndex] : INDEX_NONE;
	return NetState.Busts.IsValidIndex(At) && NetState.Busts[At].RockIndex == RockIndex ? &NetState.Busts[At] : nullptr;
}

bool UAsteroidFieldComponent::IsRockBustedAt(int32 RockIndex, double ServerTime) const
{
	const FAsteroidBust* Bust = FindBust(RockIndex);
	return Bust && ServerTime >= Bust->ServerTime;
}

int32 UAsteroidFieldComponent::GetServerBoltHits(int32 RockIndex) const
{
	const uint8* Count = ServerBoltHits.Find(RockIndex);
	return Count ? *Count : 0;
}

void UAsteroidFieldComponent::GetDrawCompression(float& OutTrueDistanceCm, float& OutMaxDrawDistanceCm, float& OutNavToWorldScale) const
{
	const AAsteroidFieldActor* Drawer = DrawActor ? DrawActor.Get() : GetDefault<AAsteroidFieldActor>();
	OutTrueDistanceCm = Drawer->TrueDistanceCm;
	OutMaxDrawDistanceCm = Drawer->MaxDrawDistanceCm;
	const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(this);
	OutNavToWorldScale = DrawActor ? DrawActor->GetNavToWorldScale() : (Exterior ? Exterior->GetNavToWorldScale() : 100.0f);
}

void UAsteroidFieldComponent::RefreshBusts()
{
	using namespace TTMAsteroidFieldLocal;

	const TArray<FAsteroidBust>& Busts = NetState.Busts;
	const uint16 LastSerial = Busts.Num() > 0 ? Busts.Last().Serial : 0;
	if (FragmentsBuiltFrom != Busts.Num() || FragmentsBuiltSerial != LastSerial || FragmentsBuiltSpeedMs != PillboxSplitSpeedMs
		|| FragmentsBuiltOffsetM != PillboxFragmentOffsetM)
	{
		if (BustLookup.Num() != AsteroidField::MaxRockIndex)
		{
			BustLookup.Init(INDEX_NONE, AsteroidField::MaxRockIndex);
		}
		else
		{
			for (int16& Entry : BustLookup)
			{
				Entry = INDEX_NONE;
			}
		}
		for (int32 Index = 0; Index < Busts.Num(); ++Index)
		{
			if (BustLookup.IsValidIndex(Busts[Index].RockIndex))
			{
				BustLookup[Busts[Index].RockIndex] = static_cast<int16>(Index);
			}
		}

		// The fragments: from the records alone (quantized), seeded from the field and the parent
		FragmentRocks.Reset();
		FragmentIds.Reset();
		bool bMissingParent = false;
		for (const FAsteroidBust& Bust : Busts)
		{
			if (Bust.Kind != EAsteroidBustKind::Split)
			{
				continue;
			}
			const FAsteroidRock* Parent = FindRock(Bust.RockIndex);
			if (!Parent)
			{
				bMissingParent = true;	// a client still generating the field: try again next tick
				continue;
			}
			for (int32 K = 0; K < 2; ++K)
			{
				FragmentRocks.Add(AsteroidField::MakeFragment(ReplicatedSpec, NetState.Seed, Bust.RockIndex, *Parent, Bust, K,
					PillboxSplitSpeedMs, PillboxFragmentOffsetM));
				FragmentIds.Add(AsteroidField::FragmentIndex(Bust.RockIndex, K));
			}
		}
		FragmentsBuiltFrom = bMissingParent ? -1 : Busts.Num();
		FragmentsBuiltSerial = LastSerial;
		FragmentsBuiltSpeedMs = PillboxSplitSpeedMs;
		FragmentsBuiltOffsetM = PillboxFragmentOffsetM;
	}

	// The events: once per serial per machine; a client's first copy of the list (a late joiner) is taken silently
	if (NetState.LastBustSerial < BustSerialSeen)
	{
		BustSerialSeen = 0;	// a new run (MissionStart reset the serials)
	}
	const bool bQueue = HasServerAuthority() || bBustsSeeded;
	for (const FAsteroidBust& Bust : Busts)
	{
		if (Bust.Serial <= BustSerialSeen)
		{
			continue;
		}
		BustSerialSeen = Bust.Serial;
		if (!bQueue)
		{
			continue;
		}
		if (PendingCosmetics.Num() >= FieldMaxPendingCosmetics)
		{
			PendingCosmetics.RemoveAt(0);
		}
		FPendingCosmetic& Pending = PendingCosmetics.AddDefaulted_GetRef();
		Pending.ServerTime = Bust.ServerTime;
		Pending.QueuedRealTime = FPlatformTime::Seconds();
		Pending.bBust = true;
		Pending.BustSerial = Bust.Serial;
		Pending.Contact.RockIndex = Bust.RockIndex;
	}
	BustSerialSeen = FMath::Max(BustSerialSeen, NetState.LastBustSerial);
	// A client is seeded by its first copy of the net state (a late joiner's busts so far are history)
	bBustsSeeded = bBustsSeeded || HasServerAuthority() || bHaveNetState;
}

bool UAsteroidFieldComponent::TraceShot(const FAsteroidShotQuery& Query, const FAsteroidShipPose& Pose, FAsteroidShotHit& OutHit) const
{
	OutHit = FAsteroidShotHit();
	const FVector Dir = Query.AimDirLocal.GetSafeNormal();
	if (Dir.IsNearlyZero() || Query.BoltSpeedMs <= 1.0f || Query.RangeM <= 0.0f)
	{
		return false;
	}
	const double T = Query.ShotServerTime;
	const double Scale = Query.NavToWorldScale;
	const double BoltCmS = Query.BoltSpeedMs * Scale;
	const float MaxFlight = Query.RangeM / Query.BoltSpeedMs;
	const FQuat Inverse = Pose.Rotation.Inverse();
	const FVector Eye = Query.EyeLocalCm;

	auto Consider = [&](int32 RockIndex, const FAsteroidRock& Rock)
	{
		if (Rock.Kind == EAsteroidRockKind::Junk || FindBust(RockIndex) || IsServerSpent(RockIndex))
		{
			return;	// junk, busted, or (the server's own word) it touched the hull already
		}
		const int32 HitIndex = HitLookup.IsValidIndex(RockIndex) ? HitLookup[RockIndex] : INDEX_NONE;
		if (HitIndex != INDEX_NONE && NetState.Hits.IsValidIndex(HitIndex))
		{
			return;	// it touched the hull already (the server resolved it)
		}
		auto LocalAt = [&](double Flight)
		{
			const FVector ShipAt = Pose.Position + Pose.Velocity * Flight;
			return FVector(Inverse.RotateVector(Rock.GetPositionAt(T + Flight) - ShipAt) * Scale);
		};
		// When the bolt's true travel reaches the rock's true distance from the eye (rocks close far slower than 600 m/s)
		double Flight = (LocalAt(0.0) - Eye).Size() / BoltCmS;
		for (int32 Iteration = 0; Iteration < 4 && Flight <= MaxFlight + 0.2; ++Iteration)
		{
			Flight = (LocalAt(Flight) - Eye).Size() / BoltCmS;
		}
		const double RadiusCm = Rock.RadiusM * Scale;
		if (Flight > MaxFlight + Rock.RadiusM / Query.BoltSpeedMs || (OutHit.bHit && Flight >= OutHit.FlightSeconds))
		{
			return;
		}
		if (T + Flight < Rock.BaseServerTime && AsteroidField::IsFragmentIndex(RockIndex))
		{
			return;	// a fragment not split off yet
		}
		const FVector Local = LocalAt(Flight);
		const float DrawScale = AsteroidField::DrawCompressionScale(Local, static_cast<float>(RadiusCm), Query.TrueDistanceCm, Query.MaxDrawDistanceCm);
		const FVector Drawn = Local * DrawScale;
		const FVector ToRock = Drawn - Eye;
		const double Along = FVector::DotProduct(ToRock, Dir);
		if (Along <= 0.0)
		{
			return;
		}
		const double Off = (ToRock - Dir * Along).Size();
		if (Off > DrawScale * (Rock.RadiusM + Query.AimHelpM) * Scale)
		{
			return;
		}
		OutHit.bHit = true;
		OutHit.RockIndex = RockIndex;
		OutHit.FlightSeconds = static_cast<float>(Flight);
		OutHit.ContactServerTime = T + Flight;
		OutHit.TrueDistanceM = static_cast<float>((Local - Eye).Size() / Scale);
		OutHit.DrawnLocalCm = Drawn;
	};

	if (NetState.State == EAsteroidFieldState::Active && bGenerated)
	{
		for (int32 Index = 0; Index < Rocks.Num(); ++Index)
		{
			Consider(Index, Rocks[Index]);
		}
	}
	for (int32 Slot = 0; Slot < NetState.DebugRocks.Num() && Slot < MaxDebugRocks; ++Slot)
	{
		Consider(DebugRockIndexBase + Slot, NetState.DebugRocks[Slot]);
	}
	for (int32 Index = 0; Index < FragmentRocks.Num() && Index < FragmentIds.Num(); ++Index)
	{
		Consider(FragmentIds[Index], FragmentRocks[Index]);
	}
	OutHit.BoltDirNav = Pose.Rotation.RotateVector(Dir);
	return OutHit.bHit;
}

bool UAsteroidFieldComponent::SolveLeadAim(int32 RockIndex, const FAsteroidShotQuery& Query, const FAsteroidShipPose& Pose, FVector& OutAimDirLocal,
	float& OutFlightSeconds) const
{
	const FAsteroidRock* Rock = FindRock(RockIndex);
	if (!Rock || Query.BoltSpeedMs <= 1.0f || IsRockBustedAt(RockIndex, Query.ShotServerTime))
	{
		return false;
	}
	const double Scale = Query.NavToWorldScale;
	const double BoltCmS = Query.BoltSpeedMs * Scale;
	const FQuat Inverse = Pose.Rotation.Inverse();
	auto TrueLocalAt = [&](double Flight)
	{
		return FVector(Inverse.RotateVector(Rock->GetPositionAt(Query.ShotServerTime + Flight) - (Pose.Position + Pose.Velocity * Flight)) * Scale);
	};
	double Flight = (TrueLocalAt(0.0) - Query.EyeLocalCm).Size() / BoltCmS;
	for (int32 Iteration = 0; Iteration < 5; ++Iteration)
	{
		Flight = (TrueLocalAt(Flight) - Query.EyeLocalCm).Size() / BoltCmS;
	}
	if (Flight * Query.BoltSpeedMs > Query.RangeM)
	{
		return false;
	}
	const FVector Local = TrueLocalAt(Flight);
	const float DrawScale = AsteroidField::DrawCompressionScale(Local, Rock->RadiusM * static_cast<float>(Scale), Query.TrueDistanceCm, Query.MaxDrawDistanceCm);
	OutAimDirLocal = (Local * DrawScale - Query.EyeLocalCm).GetSafeNormal();
	OutFlightSeconds = static_cast<float>(Flight);
	return !OutAimDirLocal.IsNearlyZero();
}

bool UAsteroidFieldComponent::WouldRockHitShip(const FAsteroidRock& Rock, double FromTime, const FAsteroidShipPose& Pose, float HorizonSeconds) const
{
	constexpr double SaveStepSeconds = 0.05;
	const FAsteroidFieldSpec& Spec = ReplicatedSpec;
	const FQuat Inverse = Pose.Rotation.Inverse();
	FVector Prev = Inverse.RotateVector(Rock.GetPositionAt(FromTime) - Pose.Position);
	for (double Flight = SaveStepSeconds; Flight <= HorizonSeconds; Flight += SaveStepSeconds)
	{
		const FVector Cur = Inverse.RotateVector(Rock.GetPositionAt(FromTime + Flight) - (Pose.Position + Pose.Velocity * Flight));
		float MinGap = 0.0f;
		float MinAlpha = 0.0f;
		float ContactAlpha = -1.0f;
		AsteroidField::SweepAgainstHull(Spec, Prev, Cur, Rock.RadiusM, MinGap, MinAlpha, ContactAlpha);
		if (ContactAlpha >= 0.0f)
		{
			return true;
		}
		if (Cur.X < -100.0 && Cur.X < Prev.X)
		{
			return false;	// gone past the tail
		}
		Prev = Cur;
	}
	return false;
}

bool UAsteroidFieldComponent::ServerApplyBoltHit(const FAsteroidShotHit& Hit, const FAsteroidShipPose& ShotPose, double ShotServerTime, int32 MediumHits,
	EAsteroidBustKind& OutKind, bool& bOutSave)
{
	OutKind = EAsteroidBustKind::Shatter;
	bOutSave = false;
	const FAsteroidRock* Rock = HasServerAuthority() && Hit.bHit ? FindRock(Hit.RockIndex) : nullptr;
	if (!Rock || IsServerBusted(Hit.RockIndex) || IsServerSpent(Hit.RockIndex))
	{
		return false;	// gone, or it hit the hull already: nothing to count
	}
	uint8& Count = ServerBoltHits.FindOrAdd(Hit.RockIndex);
	Count = static_cast<uint8>(FMath::Min(Count + 1, 255));
	const double BustTime = Hit.ContactServerTime;

	bool bBust = false;
	if (Rock->Size == EAsteroidRockSize::Small)
	{
		bBust = true;
		OutKind = EAsteroidBustKind::Shatter;
	}
	else if (Rock->Size == EAsteroidRockSize::Medium && Count >= FMath::Max(MediumHits, 1))
	{
		bBust = true;
		OutKind = EAsteroidBustKind::Split;
	}
	const int32 BustCap = DebugBustCapForTest >= 0 ? DebugBustCapForTest : MaxReplicatedBusts;
	if (bBust && NetState.Busts.Num() >= BustCap)
	{
		// The list is full: no bust, so the rock stays whole and solid on every machine (drawn, on radar and hitting
		// alike); the bolt only chips it
		bBust = false;
		OutKind = EAsteroidBustKind::Shatter;
		UE_LOG(LogAsteroidField, Warning, TEXT("[Field] Bust list full (%d): #%d stays whole (chipped only)."), BustCap, Hit.RockIndex);
	}
	if (!bBust)
	{
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Bolt chips %s %s #%d (hit %d) at %.0f m, %.2f s after the shot."),
			AsteroidField::SizeName(Rock->Size), AsteroidField::KindName(Rock->Kind), Hit.RockIndex, Count, Hit.TrueDistanceM, Hit.FlightSeconds);
		MulticastRockChip(static_cast<uint16>(Hit.RockIndex), Count, BustTime);
		return false;
	}

	// The threat: the rock's own path (re-aims included) against the ship flying straight on from the shot
	FAsteroidShipPose PoseAtBust = ShotPose;
	PoseAtBust.Position = ShotPose.Position + ShotPose.Velocity * (BustTime - ShotServerTime);
	const bool bThreat = WouldRockHitShip(*Rock, BustTime, PoseAtBust);

	FAsteroidBust Bust;
	Bust.RockIndex = static_cast<uint16>(Hit.RockIndex);
	Bust.Serial = ++NetState.LastBustSerial;
	if (Bust.Serial == 0)
	{
		Bust.Serial = ++NetState.LastBustSerial;	// 0 means none
	}
	Bust.Kind = OutKind;
	Bust.ServerTime = BustTime;
	Bust.SetPositionAndVelocity(Rock->GetPositionAt(BustTime), Rock->GetVelocityAt(BustTime));
	if (OutKind == EAsteroidBustKind::Split)
	{
		// At right angles to the bolt, turned round it by an angle seeded from the field and the rock
		const FVector BoltDir = Hit.BoltDirNav.GetSafeNormal();
		FVector Base = FVector::CrossProduct(BoltDir, FVector::UpVector);
		if (Base.SizeSquared() < 0.01)
		{
			Base = FVector::CrossProduct(BoltDir, FVector::RightVector);
		}
		FRandomStream SplitStream(static_cast<int32>(HashCombine(GetTypeHash(NetState.Seed), GetTypeHash(Hit.RockIndex + 0x5A17))));
		const float Angle = SplitStream.FRandRange(0.0f, 2.0f * PI);
		Bust.SetAxis(FQuat(BoltDir.IsNearlyZero() ? FVector::ForwardVector : BoltDir, Angle).RotateVector(Base.GetSafeNormal()));
	}

	// The SAVE, once per threat [Claude, 30 Dec 2026]:
	// - a shatter: the rock would have hit;
	// - a split: the parent would have hit and neither fragment will (both paths checked as every machine builds them,
	//   from the quantized record); if one still will, the SAVE waits for the last of those to be busted;
	// - a fragment: never a save of its own; busting the last fragment due to hit completes its parent's
	const int32 ParentIndex = AsteroidField::IsFragmentIndex(Hit.RockIndex) ? AsteroidField::FragmentParent(Hit.RockIndex) : INDEX_NONE;
	int32 FragmentsDue = 0;
	if (ParentIndex != INDEX_NONE)
	{
		if (SaveOwingFragments.Remove(Hit.RockIndex) > 0)
		{
			if (uint8* Left = PendingSplitSaves.Find(ParentIndex))
			{
				*Left = static_cast<uint8>(FMath::Max(*Left - 1, 0));
				if (*Left == 0)
				{
					PendingSplitSaves.Remove(ParentIndex);
					bOutSave = true;
				}
			}
		}
	}
	else if (OutKind == EAsteroidBustKind::Split)
	{
		if (bThreat)
		{
			for (int32 K = 0; K < 2; ++K)
			{
				const FAsteroidRock Fragment = AsteroidField::MakeFragment(ReplicatedSpec, NetState.Seed, Hit.RockIndex, *Rock, Bust, K,
					PillboxSplitSpeedMs, PillboxFragmentOffsetM);
				if (WouldRockHitShip(Fragment, BustTime, PoseAtBust))
				{
					++FragmentsDue;
					SaveOwingFragments.Add(AsteroidField::FragmentIndex(Hit.RockIndex, K));
				}
			}
			if (FragmentsDue > 0)
			{
				PendingSplitSaves.Add(Hit.RockIndex, static_cast<uint8>(FragmentsDue));
			}
			bOutSave = FragmentsDue == 0;
		}
	}
	else
	{
		bOutSave = bThreat;
	}
	Bust.bSave = bOutSave;
	Bust.FragmentsDue = static_cast<uint8>(FragmentsDue);

	NetState.RocksBusted = static_cast<uint8>(FMath::Min(NetState.RocksBusted + 1, 255));
	if (bOutSave)
	{
		NetState.RocksSaved = static_cast<uint8>(FMath::Min(NetState.RocksSaved + 1, 255));
	}
	Bust.RunBusted = NetState.RocksBusted;
	Bust.RunSaved = NetState.RocksSaved;
	NetState.Busts.Add(Bust);
	RefreshBusts();
	MarkNetDirty();

	UE_LOG(LogAsteroidField, Log, TEXT("[Field] BUST: %s %s #%d %s at %.0f m, %.2f s after the shot (hit %d)%s; run %d busted, %d saved.%s"),
		AsteroidField::SizeName(Rock->Size), AsteroidField::KindName(Rock->Kind), Hit.RockIndex,
		OutKind == EAsteroidBustKind::Split ? TEXT("SPLITS") : TEXT("shatters"), Hit.TrueDistanceM, Hit.FlightSeconds, Count,
		bOutSave ? TEXT(", a SAVE") : (FragmentsDue > 0 ? *FString::Printf(TEXT(", a threat: %d fragment(s) still due to hit, the SAVE waits for them"), FragmentsDue) : TEXT("")),
		NetState.RocksBusted, NetState.RocksSaved,
		OutKind == EAsteroidBustKind::Split ? *FString::Printf(TEXT(" Fragments #%d #%d."), AsteroidField::FragmentIndex(Hit.RockIndex, 0),
			AsteroidField::FragmentIndex(Hit.RockIndex, 1)) : TEXT(""));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// HUD and debug

FString UAsteroidFieldComponent::BuildFieldLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	OutColor = FLinearColor::White;
	const UAsteroidFieldComponent* Field = Get(WorldContextObject);
	const UShipNavComponent* Nav = UShipNavComponent::Get(WorldContextObject);
	if (!Field || !Nav || Nav->GetRenderState().Mode != EShipNavMode::Flight)
	{
		return FString();
	}
	const FAsteroidFieldNetState& S = Field->NetState;
	if (S.State == EAsteroidFieldState::None && S.DebugRocks.Num() == 0)
	{
		return FString();
	}

	TArray<FAsteroidRadarContact> Contacts;
	const int32 InRange = Field->GetRadarContacts(Contacts);
	const int32 Total = Field->Rocks.Num() + S.DebugRocks.Num();

	const FString Section = Field->GetFieldSectionName();
	FString Line = FString::Printf(TEXT("Field %s | rocks %d (%d in range) | hits %d (L%d H%d) | near %d"),
		Section.IsEmpty() ? TEXT("debug") : *Section, Total, InRange, S.HitsLight + S.HitsHeavy, S.HitsLight, S.HitsHeavy, S.NearMisses);
	if (S.RocksBusted > 0)
	{
		Line += FString::Printf(TEXT(" | busted %d (%d saves)"), S.RocksBusted, S.RocksSaved);
	}
	if (S.Glancing > 0)
	{
		Line += FString::Printf(TEXT(" | glancing %d"), S.Glancing);
	}
	if (S.DebugRocks.Num() > 0)
	{
		Line += FString::Printf(TEXT(" | debug rocks %d"), S.DebugRocks.Num());
	}

	FAsteroidRadarContact Threat;
	if (Field->GetNearestThreat(Threat, 8.0f))
	{
		const float When = Threat.TimeToContactS >= 0.0f ? Threat.TimeToContactS : Threat.TimeToClosestS;
		Line += FString::Printf(TEXT(" | threat %.1f s (%s %s)"), When, AsteroidField::SizeName(Threat.Size),
			Threat.ShipFrameM.Y >= 0.0 ? TEXT("right") : TEXT("left"));
		OutColor = When <= 3.0f ? FLinearColor(1.0f, 0.2f, 0.15f) : FLinearColor(1.0f, 0.55f, 0.1f);
	}
	return Line;
}

void UAsteroidFieldComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	const FAsteroidFieldNetState& S = NetState;
	const FAsteroidFieldSpec& Spec = ReplicatedSpec;
	FLinearColor Unused;
	const FString Line = BuildFieldLine(this, Unused);
	OutLines.Add(Line.IsEmpty() ? FString::Printf(TEXT("Field %s (no field line outside Flight)"), AsteroidField::StateName(S.State)) : Line);

	OutLines.Add(FString::Printf(TEXT("  State %s, seed %d, wake #%d at %.2f s: ship %.0f m (R %.0f U %.0f) %.0f m/s, %d crossers; field %.0f-%.0f m (leg start %.0f m); spec #%d (mine #%d)%s"),
		AsteroidField::StateName(S.State), S.Seed, S.WakeSerial, S.WakeServerTime, S.WakeShipPos.X, S.WakeShipPos.Y, S.WakeShipPos.Z,
		S.WakeSpeedMs, S.CrosserCount, S.FieldStartX, S.FieldEndX, S.LegStartX, S.SpecSerial, ReplicatedSpecSerial,
		bGenerated ? TEXT("") : TEXT(", not generated here")));

	int32 Counts[4] = {};
	for (const FAsteroidRock& Rock : Rocks)
	{
		++Counts[static_cast<int32>(Rock.Kind)];
	}
	OutLines.Add(FString::Printf(TEXT("  Generated: %d crossers, %d drifters, %d junk, %d decor, %d debug | hit shape %s (aim capsule r %.1f m, %.1f m long) | counts L%d H%d glancing %d near %d | hit list %d/%d"),
		Counts[0], Counts[1], Counts[2], Decor.Num(), S.DebugRocks.Num(), Spec.bCompoundHull ? TEXT("compound 26 m hull") : TEXT("capsule"),
		Spec.HullRadiusM, Spec.HullLengthM,
		S.HitsLight, S.HitsHeavy, S.Glancing, S.NearMisses, S.Hits.Num(), MaxReplicatedHits));

	for (const FAsteroidFieldHit& Hit : S.Hits)
	{
		const FAsteroidRock* Rock = FindRock(Hit.RockIndex);
		OutLines.Add(FString::Printf(TEXT("    #%d %s %s: %s on %s at +%.2f s"), Hit.RockIndex,
			Rock ? AsteroidField::SizeName(Rock->Size) : TEXT("?"), Rock ? AsteroidField::KindName(Rock->Kind) : TEXT("?"),
			TTMAsteroidFieldLocal::FieldContactKindName(Hit.Kind),
			::ShipDamage::GetZoneId(Hit.Zone), Hit.TimeAfterBase));
	}

	FAsteroidRadarContact Threat;
	if (GetNearestThreat(Threat, 30.0f))
	{
		OutLines.Add(FString::Printf(TEXT("  Nearest threat: #%d %s %s, closest in %.1f s at a %.1f m gap, contact %s, ship frame X %.0f Y %.0f Z %.0f m"),
			Threat.RockIndex, AsteroidField::SizeName(Threat.Size), AsteroidField::KindName(Threat.Kind), Threat.TimeToClosestS,
			Threat.ClosestGapM, Threat.TimeToContactS >= 0.0f ? *FString::Printf(TEXT("in %.1f s"), Threat.TimeToContactS) : TEXT("none"),
			Threat.ShipFrameM.X, Threat.ShipFrameM.Y, Threat.ShipFrameM.Z));
	}
	else
	{
		OutLines.Add(TEXT("  Nearest threat: none within 30 s"));
	}

	if (HasServerAuthority())
	{
		const double Now = GetServerNow();
		const float Invulnerable = FMath::Max(0.0f, static_cast<float>(LastDamageTime + Spec.InvulnerabilitySeconds - Now));
		OutLines.Add(FString::Printf(TEXT("  Server: this run %s%s, gentle %s, record %d run(s) %d field run(s)%s, template %s%s"),
			TTMAsteroidFieldLocal::FieldKindName(FieldKind), bMaidenRunClearSkies ? TEXT(" (maiden run)") : TEXT(""),
			TTMAsteroidFieldLocal::FieldGentleName(GentleMode), RecordRunsCompleted, RecordFieldRunsCompleted,
			DebugRecordRuns >= 0 ? TEXT(" (debug)") : TEXT(""), BaseSpec.bEnabled ? TEXT("has a field") : TEXT("has none"),
			bDebugTemplateEnabled ? TEXT(" (NavField template enabled)") : TEXT("")));
		OutLines.Add(FString::Printf(TEXT("  Server: override %s, fixed seed %s, god %s, invulnerable %.1f s, mood near misses %d, mission seed %d, leg %d"),
			TTMAsteroidFieldLocal::FieldOverrideName(DebugFieldOverride),
			DebugFixedSeed >= 0 ? *FString::FromInt(DebugFixedSeed) : TEXT("none"), bGodMode ? TEXT("ON") : TEXT("off"),
			Invulnerable, MoodNearMissesThisField, MissionSeed, LegIndex));

		FString FieldZones;
		FString SessionZones;
		for (int32 Zone = 0; Zone < ::ShipDamage::ZoneCount; ++Zone)
		{
			const TCHAR* Id = ::ShipDamage::GetZoneId(::ShipDamage::ZoneFromIndex(Zone));
			FieldZones += FString::Printf(TEXT(" %s %d"), Id, FieldZoneHits[Zone]);
			SessionZones += FString::Printf(TEXT(" %s %d"), Id, SessionZoneHits[Zone]);
		}
		OutLines.Add(FString::Printf(TEXT("  This field by zone:%s"), *FieldZones));
		OutLines.Add(FString::Printf(TEXT("  Session: %d field(s), %d hit(s) (%d heavy), %d near miss(es); per field %.2f hits, %.2f heavy; by zone:%s"),
			SessionFields, SessionHits, SessionHeavy, SessionNearMisses,
			SessionFields > 0 ? static_cast<float>(SessionHits) / SessionFields : 0.0f,
			SessionFields > 0 ? static_cast<float>(SessionHeavy) / SessionFields : 0.0f, *SessionZones));
	}
}

void UAsteroidFieldComponent::RunDebugCommand(APlayerController* From, const FString& Command, const FString& Args, TArray<FString>& OutLines)
{
#if !UE_BUILD_SHIPPING
	using namespace TTMAsteroidFieldLocal;

	if (!HasServerAuthority())
	{
		OutLines.Add(TEXT("not the server."));
		return;
	}

	TArray<FString> Parts;
	Args.TrimStartAndEnd().ParseIntoArrayWS(Parts);
	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const FString Who = GetNameSafe(From ? From->PlayerState : nullptr);

	if (Command.Equals(TEXT("Field"), ESearchCase::IgnoreCase))
	{
		// NavField on|off|template [seed <n>|seed random]
		bool bChanged = false;
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			const FString& Part = Parts[Index];
			if (Part.Equals(TEXT("on"), ESearchCase::IgnoreCase))
			{
				DebugFieldOverride = 1;
				bChanged = true;
			}
			else if (Part.Equals(TEXT("off"), ESearchCase::IgnoreCase))
			{
				DebugFieldOverride = 2;
				bChanged = true;
			}
			else if (Part.Equals(TEXT("template"), ESearchCase::IgnoreCase))
			{
				// The template's own setting, also in an -unattended process (the default 0 counts as off there)
				DebugFieldOverride = 3;
				bDebugTemplateEnabled = false;
				bChanged = true;
			}
			else if (Part.Equals(TEXT("enabled"), ESearchCase::IgnoreCase) && DebugFieldOverride == 3)
			{
				// NavField template enabled: as if the template turned its field on (tests, until DA_Mission_* do)
				bDebugTemplateEnabled = true;
			}
			else if (Part.Equals(TEXT("asset"), ESearchCase::IgnoreCase) && DebugFieldOverride == 3)
			{
				bDebugTemplateEnabled = false;
			}
			else if (Part.Equals(TEXT("default"), ESearchCase::IgnoreCase))
			{
				// As a real run decides (the template, off in an -unattended process); keeps "enabled"
				DebugFieldOverride = 0;
				bChanged = true;
			}
			else if (Part.Equals(TEXT("seed"), ESearchCase::IgnoreCase) && Parts.IsValidIndex(Index + 1))
			{
				const FString& Value = Parts[++Index];
				DebugFixedSeed = Value.IsNumeric() ? FMath::Max(0, FCString::Atoi(*Value)) : -1;
				bChanged = true;
			}
		}
		if (bChanged)
		{
			UE_LOG(LogAsteroidField, Log, TEXT("[Field] Debug: NavField %s by %s."), *Args, *Who);
			ResolveFieldKind(TEXT("NavField"));
		}
		OutLines.Add(FString::Printf(TEXT("field %s (%s) from the next Cruise start (%s%s), seed %s; Cruise with a field: at least %.0f s. Now: %s."),
			IsFieldWantedThisLeg() ? TEXT("ON") : TEXT("off"), TTMAsteroidFieldLocal::FieldKindName(FieldKind),
			TTMAsteroidFieldLocal::FieldOverrideName(DebugFieldOverride), bDebugTemplateEnabled ? TEXT(", enabled") : TEXT(""),
			DebugFixedSeed >= 0 ? *FString::FromInt(DebugFixedSeed) : TEXT("random per mission"),
			TemplateSpec.CruiseSecondsWithField, AsteroidField::StateName(NetState.State)));
		if (!bChanged)
		{
			OutLines.Add(TEXT("usage: NavField on|off|template [enabled|asset]|default [seed <n>|seed random]"));
		}
	}
	else if (Command.Equals(TEXT("FieldStatus"), ESearchCase::IgnoreCase))
	{
		GetDebugLines(OutLines);
	}
	else if (Command.Equals(TEXT("FieldGod"), ESearchCase::IgnoreCase))
	{
		bGodMode = FieldParseOnOff(Parts.Num() > 0 ? Parts[0] : FString(), bGodMode);
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Debug: NavFieldGod %s by %s."), bGodMode ? TEXT("on") : TEXT("off"), *Who);
		OutLines.Add(bGodMode ? TEXT("god mode ON: hits are logged and kick, but do no damage.") : TEXT("god mode off: hits damage again."));
	}
	else if (Command.Equals(TEXT("FieldNow"), ESearchCase::IgnoreCase))
	{
		if (!Nav || Nav->GetServerSimState().Mode != EShipNavMode::Flight)
		{
			OutLines.Add(TEXT("only in Flight."));
			return;
		}
		const FShipNavNetState& Sim = Nav->GetServerSimState();
		++LegIndex;
		NetState.Seed = DebugFixedSeed >= 0 ? DebugFixedSeed : AsteroidField::MakeFieldSeed(MissionSeed, 1000 + LegIndex);
		NetState.LegStartX = Sim.Distance;
		NetState.FieldStartX = Sim.Distance + TemplateSpec.FieldSpawnLeadM;
		NetState.FieldEndX = NetState.FieldStartX + TemplateSpec.FieldLengthM;
		Wake(Sim, TEXT("NavFieldNow"));
		const float Speed = FMath::Max(Sim.Speed, 1.0f);
		OutLines.Add(FString::Printf(TEXT("field woken now (seed %d): starts %.0f m ahead (%.0f s at %.0f m/s), %.0f m long, %d rocks."),
			NetState.Seed, TemplateSpec.FieldSpawnLeadM, TemplateSpec.FieldSpawnLeadM / Speed, Sim.Speed, TemplateSpec.FieldLengthM, Rocks.Num()));
		const float LegLeft = Nav->GetLegInfo().bLegActive ? Nav->GetLegInfo().LegStartDistance + Nav->GetLegInfo().LegLength - Sim.Distance : -1.0f;
		if (LegLeft >= 0.0f && LegLeft < TemplateSpec.FieldSpawnLeadM + TemplateSpec.FieldLengthM)
		{
			OutLines.Add(FString::Printf(TEXT("note: Cruise ends in %.0f m, before the field does (it passes when the ship leaves Flight)."), LegLeft));
		}
	}
	else if (Command.Equals(TEXT("Rock"), ESearchCase::IgnoreCase))
	{
		// NavRock <small|medium|large> [right up] [seconds]: one rock sitting still on the ship's path, arriving in N s
		EAsteroidRockSize Size = EAsteroidRockSize::Medium;
		if (Parts.Num() == 0 || !AsteroidField::ParseSize(Parts[0], Size))
		{
			OutLines.Add(TEXT("usage: NavRock <small|medium|large> [right up] [seconds]: offsets (m) of the rock's centre from the nose axis; default 0 0 5."));
			return;
		}
		if (!Nav || Nav->GetServerSimState().Mode != EShipNavMode::Flight)
		{
			OutLines.Add(TEXT("only in Flight."));
			return;
		}
		float Right = 0.0f;
		float Up = 0.0f;
		float Seconds = 5.0f;
		if (Parts.Num() == 2)
		{
			Seconds = FCString::Atof(*Parts[1]);
		}
		else if (Parts.Num() >= 3)
		{
			Right = FCString::Atof(*Parts[1]);
			Up = FCString::Atof(*Parts[2]);
			if (Parts.Num() >= 4)
			{
				Seconds = FCString::Atof(*Parts[3]);
			}
		}
		Seconds = FMath::Clamp(Seconds, 0.5f, 30.0f);

		const FShipNavNetState& Sim = Nav->GetServerSimState();
		const FAsteroidShipPose Pose = MakeServerPose(Sim);
		const FAsteroidFieldSpec& Spec = ReplicatedSpec;

		FAsteroidRock Rock;
		Rock.Kind = EAsteroidRockKind::Debug;
		Rock.Size = Size;
		Rock.RadiusM = Spec.GetRockRadiusM(Size);
		Rock.BaseServerTime = Sim.ServerTime;
		Rock.P0 = Pose.Position + Pose.Velocity * Seconds + Pose.Rotation.RotateVector(FVector(0.0f, Right, Up));
		Rock.V = FVector::ZeroVector;
		Rock.Rotation0 = FQuat(DebugStream.VRand().GetSafeNormal(), DebugStream.FRandRange(0.0f, 2.0f * PI));
		Rock.SpinAxis = DebugStream.VRand().GetSafeNormal();
		if (Rock.SpinAxis.IsNearlyZero())
		{
			Rock.SpinAxis = FVector::UpVector;
		}
		Rock.SpinDegS = DebugStream.FRandRange(Spec.MinSpinDegS, Spec.MaxSpinDegS);
		Rock.SideRoll = DebugStream.FRand();
		Rock.Variant = static_cast<uint8>(DebugStream.RandRange(0, 2));
		Rock.AimMissM = FVector2D(Right, Up);	// kept for the late re-aim (ServerNavStep)

		// A ring of MaxDebugRocks slots
		int32 Slot = NetState.DebugRocks.Num();
		if (Slot >= MaxDebugRocks)
		{
			Slot = NextDebugSlot % MaxDebugRocks;
			NetState.DebugRocks[Slot] = Rock;
		}
		else
		{
			NetState.DebugRocks.Add(Rock);
		}
		NextDebugSlot = (Slot + 1) % MaxDebugRocks;
		DebugFlags[Slot] = FRockServerFlags();
		DebugFlags[Slot].ArriveServerTime = Sim.ServerTime + Seconds;
		const int32 RockIndex = DebugRockIndexBase + Slot;
		NetState.Hits.RemoveAll([RockIndex](const FAsteroidFieldHit& Hit) { return Hit.RockIndex == RockIndex; });
		// Pillbox P2: a reused slot drops the old rock's bust, its fragments and their hits (the run's counters keep it)
		auto OfSlot = [RockIndex](int32 Index)
		{
			return Index == RockIndex || (AsteroidField::IsFragmentIndex(Index) && AsteroidField::FragmentParent(Index) == RockIndex);
		};
		NetState.Hits.RemoveAll([&OfSlot](const FAsteroidFieldHit& Hit) { return OfSlot(Hit.RockIndex); });
		NetState.Busts.RemoveAll([&OfSlot](const FAsteroidBust& Bust) { return OfSlot(Bust.RockIndex); });
		ServerBoltHits.Remove(RockIndex);
		RemovePendingSaves(OfSlot);
		for (int32 K = 0; K < 2; ++K)
		{
			FragmentFlags.Remove(AsteroidField::FragmentIndex(RockIndex, K));
			ServerBoltHits.Remove(AsteroidField::FragmentIndex(RockIndex, K));
		}
		RebuildHitLookup();
		RefreshBusts();
		MarkNetDirty();

		// What should happen (straight flight)
		FAsteroidRadarContact Prediction;
		AsteroidField::PredictCollision(Spec, Pose, Rock, Rock.P0, Rock.V, Prediction);
		const float Offset = FVector2D(Right, Up).Size();
		FString Expect;
		if (Prediction.TimeToContactS >= 0.0f)
		{
			// The rock's centre where it first touches (straight aft along its line), as the server will see it
			float FrontX = 0.0f;
			AsteroidField::FrontContactX(Spec, Right, Up, Rock.RadiusM, FrontX);
			const FVector Contact(FrontX, Right, Up);
			const EShipDamageZone Zone = AsteroidField::ZoneForContact(Spec, Contact, -FVector::ForwardVector * Sim.Speed, Rock.RadiusM, Rock.SideRoll);
			const EShipHitSeverity Severity = AsteroidField::SeverityForContact(Spec, Size, Sim.Speed);
			Expect = FString::Printf(TEXT("expect a %s hit on %s"), Severity == EShipHitSeverity::Heavy ? TEXT("HEAVY") : TEXT("light"), ::ShipDamage::GetZoneId(Zone));
		}
		else if (Prediction.ClosestGapM < Spec.NearMissDistanceM && Sim.Speed > Spec.NearMissMinClosingMs)
		{
			Expect = FString::Printf(TEXT("expect a near miss (%.1f m gap)"), Prediction.ClosestGapM);
		}
		else
		{
			Expect = FString::Printf(TEXT("expect a clean miss (%.1f m gap)"), Prediction.ClosestGapM);
		}
		UE_LOG(LogAsteroidField, Log, TEXT("[Field] Debug: NavRock %s by %s: #%d %s, %.1f s ahead, %.1f m right %.1f m up of the nose axis (rock r %.1f m): %s."),
			*Args, *Who, RockIndex, AsteroidField::SizeName(Size), Seconds, Right, Up, Rock.RadiusM, *Expect);
		OutLines.Add(FString::Printf(TEXT("%s rock #%d %.1f s ahead, centre %.1f m right %.1f m up of the nose axis (%.1f m off; rock r %.1f m), closing %.0f m/s: %s."),
			AsteroidField::SizeName(Size), RockIndex, Seconds, Right, Up, Offset, Rock.RadiusM, Sim.Speed, *Expect));
	}
	else
	{
		OutLines.Add(FString::Printf(TEXT("unknown field command %s."), *Command));
	}
#endif
}
