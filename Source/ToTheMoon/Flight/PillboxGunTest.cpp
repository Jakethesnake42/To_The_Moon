// Copyright Epic Games, Inc. All Rights Reserved.

// Headless Pillbox P2 gun test (not in Shipping), physics-netcode: ttm.PillboxGunTest <role> [seed <n>] [bot] [quit]
// (Tools/Tests/flight/pillbox_gun_headless.sh). Every process forces UPG_Pillbox on; the server runs in the company test
// sandbox (nothing is saved). NavFieldGod is on (hits are counted, not damaged).
//   gun        solo, the host on the gun: SAFE on the ground (LocalTryFire and a direct shot refused); launch; ARMED in
//              space; one bolt busts a small NavRock (a SAVE, counted once); a medium chips twice and splits on the
//              third (two fragments, GUNFRAG lines); 10 aimed shots at 10 still small NavRocks (at least 9 bust); 5 more
//              while the ship swerves (NavInput); held fire to the overheat (15 bolts, the lock, back at 40 %); the server
//              refusals (overheated, a replay, a stale shot, an aim far off, a burst); Force off mid-fire (down, refused);
//              a restart mid-fire (down, cold, the run's counters 0); launch again and DockNow (SAFE docked).
//   gunhost / gunclient  the same with the CLIENT on the gun over the network (run with lag): the host launches when
//              the client is seated, swerves when the client's aimed shots are done, checks the refusals the client's
//              forged sends earn, turns the part off mid-fire, then restarts mid-fire. Both print GUNFRAG lines (the
//              script compares them).
//   gunlatehost / gunlateclient  the host busts a small and splits a medium, says "GUNLATE ready", and a client joins:
//              the late joiner sees the busts (hidden), the same fragments (GUNFRAG lines), no bust event and no bolt
//              for the history; then one more bust after it joined (one event, bolts drawn).
//   gunbot [seed <n>] [bot]  one full field on AUTO (NavField on seed <n>), PillboxBot on with "bot": GUNBOT line with
//              the hits, busts, saves, rocks, time overheated.
// One "GUNTEST PASS|FAIL" line at the end of each process; GUNTEST ok / BAD lines per check.

#if !UE_BUILD_SHIPPING

#include "Flight/PillboxGun.h"
#include "Flight/PillboxTurret.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"

namespace TTMPillboxGunTestLocal
{
	constexpr double GunTestTimeoutSeconds = 900.0;
	/** Shots are taken at this true distance from the eye or nearer (m). */
	constexpr float GunTestShootAtM = 330.0f;
	/** The aim is held on the lead this long before the trigger (the server's last aim must be near the shot's). */
	constexpr double GunTestSettleSeconds = 0.45;
	constexpr int32 GunTestAimedShots = 10;
	/** The gunner's sign to the 2P host that the aimed shots are done (turret-frame aim, deg). */
	constexpr float GunTestSwerveSignYawDeg = 180.0f;
	constexpr float GunTestSwerveSignPitchDeg = 60.0f;
	/** The medium's split speed in these tests (m/s, every machine alike): slow, so both fragments stay on the parent's
	 *  collision course and the split is a threat still due (the SAVE waits for the fragments). */
	constexpr float GunTestSplitSpeedMs = 1.0f;
	/** The fragments: a shorter settle (two of them, close in). */
	constexpr double GunTestFragmentSettleSeconds = 0.2;
	/** The rate check: the trigger every frame for this long, then a tap every GunTestTapGapSeconds for as long. */
	constexpr double GunTestHammerSeconds = 1.0;
	constexpr double GunTestTapGapSeconds = 0.12;
	constexpr int32 GunTestSwerveShots = 5;

	enum class EGunPhase : uint8
	{
		Setup, Man, Ground, Launch, WaitArmed,
		SmallSpawn, SmallApproach, SmallResult,
		MediumSpawn, MediumApproach, MediumResult,
		AimedSpawn, AimedApproach, AimedResult,
		SwerveWait, SwerveSpawn, SwerveApproach, SwerveResult,
		FragShoot, FragResult, RateHammer, RateTap, RateWait,
		UnitSplitSpawn, UnitSplit, UnitCapSpawn, UnitCapFind, UnitCapWait, UnitSparkSpawn, UnitSparkSkip, UnitSparkAgain, UnitSparkResult,
		Overheat, OverheatLock, OverheatEvents, Cheats, CheatsWait,
		ForceOffFire, ForceOffWait, ForceOnMan,
		RestartFire, RestartWait,
		DockMan, DockLaunch, DockArmed, DockWait,
		LateReady, LateAfterJoin, LateExtraSpawn, LateExtraApproach, LateExtraResult, LateHold,
		Done
	};

	struct FGunTestRun
	{
		TWeakObjectPtr<UWorld> World;
		FString Role;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		EGunPhase Phase = EGunPhase::Setup;
		double PhaseStart = 0.0;
		double WaitUntil = 0.0;
		double StartReal = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bForced = false;
		bool bForceWanted = true;
		double NextForceAt = 0.0;
		int32 Seed = -1;
		bool bBotArg = false;
		bool bSandboxed = false;

		// The gunner's state
		int32 Target = INDEX_NONE;
		double AimSince = -1.0;
		int32 ShotsAtTarget = 0;
		double LastShotAt = 0.0;
		/** The host's view of the taken shots, for its swerve start. */
		/** Host ticks in a row the gunner's swerve sign was seen. */
		int32 SignSeenFor = 0;
		/** The replicated server shot counter at the last bolt, and shots the server never took (lost on the way: 2 %
		 *  loss on an unreliable RPC, a miss by design). The small and medium phases send again for those, at most 3. */
		uint8 CounterAtShot = 0;
		int32 LostShots = 0;

		/** True when the server took every shot so far (its counter moved past the last bolt's). */
		static bool ShotArrived(const UPillboxGunComponent& Gun, uint8 CounterBeforeShot)
		{
			return Gun.GetServerShotCounter() != CounterBeforeShot;
		}
		int32 BustedBefore = 0;
		int32 SavedBefore = 0;
		int32 AimedFired = 0;
		int32 AimedBusts = 0;
		int32 SwerveFired = 0;
		int32 SwerveBusts = 0;
		int32 HeldFired = 0;
		/** The overheat's OnOverheat count at the start of the held trigger (one true and one false wanted). */
		int32 OverheatEventsMark = -1;
		/** The medium's split (the parent index), the fragment being shot, and the rate check's marks. */
		int32 SplitParent = INDEX_NONE;
		int32 FragK = 0;
		double SettleS = 0.45;
		int32 RateFired = 0;
		int32 TapFired = 0;
		int32 RateRefusedMark = 0;
		double NextTapAt = 0.0;
		/** The split speed this test puts on every machine's field each tick (the deterministic split check sets 0). */
		float TestSplitSpeedMs = GunTestSplitSpeedMs;
		float SavedFragmentOffsetM = 2.0f;
		/** The solo server checks: the rock, and marks taken before each step. */
		int32 UnitRock = INDEX_NONE;
		int32 UnitHitsMark = 0;
		int32 UnitBoltHitsMark = 0;
		int32 UnitSkippedMark = 0;
		int32 UnitPredictedMark = 0;
		int32 UnitShotFiredMark = 0;
		int32 UnitStaleMark = 0;
		float SavedRewindMaxSeconds = 0.65f;
		float SavedStaleSlackSeconds = 0.3f;
		/** The rate window's start here (-1: not begun; the phase's own wait comes first). */
		double RatePhaseAt = -1.0;
		int32 ChipChecked = 0;
		bool bArmedSeen = false;
		int32 BotRocks = 0;
		int32 BotCrossers = 0;
		double LastTargetBase = -1.0e9;
		float BaseYawDeg = 0.0f;
		int32 TakenMark = 0;
		bool bSwerving = false;
		double SwerveFlipAt = 0.0;
		float SwerveSign = 1.0f;
		int32 MaxBolts = 0;
		TSet<uint16> FragsLogged;
		TMap<uint16, double> FragsFirstSeen;

		static TUniquePtr<FGunTestRun>& Active() { static TUniquePtr<FGunTestRun> Run; return Run; }

		FGunTestRun(UWorld* InWorld, const FString& InRole, bool bInQuit) : World(InWorld), Role(InRole), bQuit(bInQuit)
		{
			StartReal = FPlatformTime::Seconds();
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FGunTestRun::Tick));
		}
		~FGunTestRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *Role, *What);
		}

		bool Finish()
		{
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Role, Checks, Bad);
			Phase = EGunPhase::Done;
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		void Exec(UWorld& W, const TCHAR* Command)
		{
			UE_LOG(LogPillbox, Display, TEXT("GUNTEST exec %s: %s"), *Role, Command);
			if (APlayerController* PC = W.GetFirstPlayerController())
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		void Go(EGunPhase NewPhase, double Now, double Wait = 0.0)
		{
			Phase = NewPhase;
			PhaseStart = Now;
			WaitUntil = Now + Wait;
		}

		bool IsServer(const UWorld& W) const { return W.GetNetMode() != NM_Client; }
		bool IsGunnerRole() const { return Role == TEXT("gun") || Role == TEXT("gunclient") || Role == TEXT("gunlatehost"); }

		static APillboxTurret* SpawnOnCap(UWorld& W)
		{
			for (TActorIterator<AStaticMeshActor> It(&W); It; ++It)
			{
				const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
				if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == TEXT("SM_ShipExt_PillboxCap"))
				{
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					return W.SpawnActor<APillboxTurret>(APillboxTurret::StaticClass(), It->GetActorTransform(), Params);
				}
			}
			return nullptr;
		}

		/** The newest NavRock rock (the one just spawned): its index, or INDEX_NONE. */
		static int32 NewestDebugRock(const UAsteroidFieldComponent& Field)
		{
			const TArray<FAsteroidRock>& Debug = Field.GetNetState().DebugRocks;
			int32 Best = INDEX_NONE;
			double BestTime = -1.0e9;
			for (int32 Slot = 0; Slot < Debug.Num(); ++Slot)
			{
				if (Debug[Slot].BaseServerTime > BestTime)
				{
					BestTime = Debug[Slot].BaseServerTime;
					Best = UAsteroidFieldComponent::DebugRockIndexBase + Slot;
				}
			}
			return Best;
		}

		/** The lead aim (world) at a rock as this machine draws it, and its true distance from the eye (m). */
		static bool RockAim(UWorld& W, const UPillboxGunComponent& Gun, int32 Index, FVector& OutAimWorld, float& OutDistM)
		{
			const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(&W);
			const AShipExteriorRoot* Exterior = AShipExteriorRoot::Get(&W);
			FAsteroidShipPose Pose;
			if (!Field || !Exterior || !Field->GetRenderShipPose(Pose))
			{
				return false;
			}
			const FAsteroidRock* Rock = Field->FindRock(Index);
			FAsteroidShotQuery Query;
			const double RenderTime = Field->GetRenderServerTime();
			if (!Rock || !Gun.MakeShotQuery(FVector::ForwardVector, RenderTime, Query))
			{
				return false;
			}
			const FVector Local = Pose.Rotation.Inverse().RotateVector(Rock->GetPositionAt(RenderTime) - Pose.Position) * Query.NavToWorldScale;
			OutDistM = static_cast<float>((Local - Query.EyeLocalCm).Size() / Query.NavToWorldScale);
			FVector LeadLocal;
			float Flight = 0.0f;
			if (!Field->SolveLeadAim(Index, Query, Pose, LeadLocal, Flight))
			{
				OutAimWorld = Exterior->GetShipPivotTransform().TransformVectorNoScale((Local - Query.EyeLocalCm).GetSafeNormal());
				return true;
			}
			OutAimWorld = Exterior->GetShipPivotTransform().TransformVectorNoScale(LeadLocal);
			return true;
		}

		/** GUNFRAG lines for every split this machine knows (once per serial): the fragments at bust + 0.5 / 1 / 2 s. */
		void LogFragments(const UAsteroidFieldComponent& Field, double Now)
		{
			for (const FAsteroidBust& Bust : Field.GetNetState().Busts)
			{
				if (Bust.Kind != EAsteroidBustKind::Split || FragsLogged.Contains(Bust.Serial))
				{
					continue;
				}
				// Half a second after this machine first has the record: the field's own tick has rebuilt the fragments
				// with the split numbers in use by then (a late joiner's first copy comes before this test sets them)
				const double& FirstSeen = FragsFirstSeen.FindOrAdd(Bust.Serial, Now);
				if (Now - FirstSeen < 0.5)
				{
					continue;
				}
				bool bAll = true;
				for (int32 K = 0; K < 2; ++K)
				{
					bAll &= Field.FindRock(AsteroidField::FragmentIndex(Bust.RockIndex, K)) != nullptr;
				}
				if (!bAll)
				{
					continue;
				}
				FragsLogged.Add(Bust.Serial);
				for (int32 K = 0; K < 2; ++K)
				{
					const int32 Id = AsteroidField::FragmentIndex(Bust.RockIndex, K);
					const FAsteroidRock* Rock = Field.FindRock(Id);
					for (const double Dt : { 0.5, 1.0, 2.0 })
					{
						const FVector P = Rock->GetPositionAt(Bust.ServerTime + Dt);
						UE_LOG(LogPillbox, Display, TEXT("GUNFRAG id=%d parent=%d t=+%.1f p=%.4f,%.4f,%.4f v=%.4f,%.4f,%.4f r=%.3f variant=%d"),
							Id, Bust.RockIndex, Dt, P.X, P.Y, P.Z, Rock->V.X, Rock->V.Y, Rock->V.Z, Rock->RadiusM, Rock->Variant);
					}
				}
			}
		}

		/** The server's stats (host side; zero on a client). */
		static const UPillboxGunComponent::FPillboxGunStats* ServerStats(const UWorld& W, const UPillboxGunComponent* Gun)
		{
			return Gun && W.GetNetMode() != NM_Client ? &Gun->GetStats() : nullptr;
		}

		/** A forged shot straight to the server (the client's RPC, or the server's own entry on the host). */
		EPillboxShotRefusal Forge(APlayerController& PC, UPillboxGunComponent& Gun, uint16 Seq, double ShotTime, float Yaw, float Pitch)
		{
			const uint16 YawQ = FPillboxAimNet::QuantizeYaw(FMath::Fmod(Yaw + 720.0f, 360.0f));
			const uint16 PitchQ = FPillboxAimNet::QuantizePitch(Pitch);
			if (PC.HasAuthority())
			{
				return Gun.ServerHandleShot(&PC, Seq, ShotTime, YawQ, PitchQ);
			}
			if (AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(&PC))
			{
				TTMPC->ServerPillboxFire(Seq, ShotTime, YawQ, PitchQ);
			}
			return EPillboxShotRefusal::None;
		}

		bool Tick(float)
		{
			if (Phase == EGunPhase::Done)
			{
				return false;
			}
			if (!World.IsValid() || World->bIsTearingDown)
			{
				World.Reset();
				if (GEngine)
				{
					for (const FWorldContext& Context : GEngine->GetWorldContexts())
					{
						UWorld* Candidate = Context.World();
						if (Candidate && Candidate->IsGameWorld() && !Candidate->bIsTearingDown)
						{
							World = Candidate;
							break;
						}
					}
				}
				bForced = false;
			}
			UWorld* W = World.Get();
			const double Now = FPlatformTime::Seconds();
			if (!W)
			{
				return true;
			}
			if (Now - StartReal > GunTestTimeoutSeconds)
			{
				Check(false, FString::Printf(TEXT("timed out in phase %d"), static_cast<int32>(Phase)));
				return Finish();
			}
			if (!bForced && bForceWanted && W->GetTimeSeconds() > 1.0)
			{
				const UCompanyComponent* ForceCompany = UCompanyComponent::Get(W);
				bool bForcedOn = false;
				if (ForceCompany && ForceCompany->GetForcedOwnership(TTMUpgrades::Pillbox(), bForcedOn) && bForcedOn)
				{
					bForced = true;
				}
				else if (Now >= NextForceAt)
				{
					NextForceAt = Now + 1.0;
					Exec(*W, TEXT("ttm.Upgrade.Force pillbox on"));
				}
			}
			if (!bSandboxed && IsServer(*W))
			{
				if (UCompanyComponent* Company = UCompanyComponent::Get(W))
				{
					Company->BeginTestSandbox(TEXT("ttm.PillboxGunTest"));
					bSandboxed = true;
				}
			}
			APlayerController* PC = W->GetFirstPlayerController();
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			APillboxTurret* Turret = APillboxTurret::Get(W);
			if (W->GetTimeSeconds() < 4.0 || !Me || !PC)
			{
				return true;
			}
			if (!Turret && IsServer(*W))
			{
				Turret = SpawnOnCap(*W);
				Check(Turret != nullptr, TEXT("no APillboxTurret in the level: spawned one on the cap"));
				if (!Turret)
				{
					return Finish();
				}
				WaitUntil = Now + 1.0;
				return true;
			}
			UPillboxGunComponent* Gun = Turret ? Turret->GetGun() : nullptr;
			UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(W);
			if (!Turret || !Gun || !Field)
			{
				return true;
			}
			if (Role != TEXT("gunbot"))
			{
				// Every machine alike (the fragments are built on each from this); set each tick, over any tuning load
				Field->PillboxSplitSpeedMs = TestSplitSpeedMs;
			}
			LogFragments(*Field, Now);
			MaxBolts = FMath::Max(MaxBolts, Gun->GetDrawnBoltCount());
			if (Now < WaitUntil)
			{
				return true;
			}
			if (Role == TEXT("gunbot"))
			{
				return TickBot(*W, *PC, *Turret, *Gun, *Field, Now);
			}
			if (Role == TEXT("gunhost"))
			{
				return TickHost(*W, *PC, Me, *Turret, *Gun, *Field, Now);
			}
			if (Role == TEXT("gunlateclient"))
			{
				return TickLateClient(*W, *PC, *Turret, *Gun, *Field, Now);
			}
			return TickGunner(*W, *PC, Me, *Turret, *Gun, *Field, Now);
		}

		// ---- The gunner (gun solo, gunclient, gunlatehost) ----

		/** The server's start: no blowout roll, a full field planned (seeded for gunbot; the gun roles drop it once in
		 *  Flight, keeping its 90 s Cruise), no damage from rocks, no vitals drain, a new Cargo mission. */
		void ServerSetup(UWorld& W)
		{
			Exec(W, TEXT("EventBlowoutRoll off"));
			Exec(W, TEXT("ttm.Field.Gentle off"));
			Exec(W, TEXT("NavFieldGod on"));
			Exec(W, TEXT("VitalsGod on"));
			Exec(W, Seed >= 0 ? *FString::Printf(TEXT("NavField on seed %d"), Seed) : TEXT("NavField on"));
			Exec(W, TEXT("MissionStart Cargo"));
		}

		/** The solo server checks: the newest NavRock once this machine has it (true), else false (and gives up after 10 s). */
		bool PickUnitRock(const UAsteroidFieldComponent& Field, double Now)
		{
			if (UnitRock != INDEX_NONE)
			{
				return true;
			}
			const int32 Newest = NewestDebugRock(Field);
			const FAsteroidRock* Rock = Newest != INDEX_NONE ? Field.FindRock(Newest) : nullptr;
			if (Rock && !Field.FindBust(Newest) && Rock->BaseServerTime > LastTargetBase + 0.01)
			{
				UnitRock = Newest;
				LastTargetBase = Rock->BaseServerTime;
				return true;
			}
			if (Now - PhaseStart > 10.0)
			{
				Check(false, TEXT("server checks: the NavRock never came"));
				Go(EGunPhase::AimedSpawn, Now);
			}
			return false;
		}

		/** The server's ship pose now (the rewind ring's newest). */
		static bool ServerPose(const UShipNavComponent* Nav, double ServerTime, FAsteroidShipPose& OutPose)
		{
			double PoseTime = 0.0;
			return Nav && Nav->GetRewoundPose(ServerTime, OutPose.Position, OutPose.Rotation, OutPose.Velocity, PoseTime);
		}

		/** A bolt hit applied on the server directly (no aim, no flight): the rock where it is now. */
		static bool DirectHit(UAsteroidFieldComponent& Field, const UPillboxGunComponent& Gun, int32 RockIndex, const FAsteroidShipPose& Pose, double ServerTime,
			EAsteroidBustKind& OutKind, bool& bOutSave)
		{
			bOutSave = false;
			const FAsteroidRock* Rock = Field.FindRock(RockIndex);
			if (!Rock)
			{
				return false;
			}
			const FVector At = Rock->GetPositionAt(ServerTime);
			FAsteroidShotHit Hit;
			Hit.bHit = true;
			Hit.RockIndex = RockIndex;
			Hit.ContactServerTime = ServerTime;
			Hit.TrueDistanceM = static_cast<float>((At - Pose.Position).Size());
			Hit.BoltDirNav = (At - Pose.Position).GetSafeNormal();
			return Field.ServerApplyBoltHit(Hit, Pose, ServerTime, Gun.MediumHits, OutKind, bOutSave);
		}

		/** Spawns a NavRock of Size and goes to Approach. */
		void SpawnRock(UWorld& W, const TCHAR* Size, EGunPhase Approach, double Now, bool bOffAxis = false)
		{
			// On the nose axis (a SAVE), or off it (6 m right, 3 m up: the angle changes as it closes, so a clamped rewind
			// would show)
			Exec(W, *FString::Printf(TEXT("NavRock %s %s 3.5"), Size, bOffAxis ? TEXT("6 3") : TEXT("0 0")));
			Target = INDEX_NONE;
			AimSince = -1.0;
			ShotsAtTarget = 0;
			Go(Approach, Now, 1.0);
		}

		/** Approach: waits for the newest NavRock within GunTestShootAtM, holds the lead for the settle, fires one bolt.
		 *  Returns true when a bolt left (Result phase next). */
		bool ApproachAndFire(UWorld& W, APlayerController& PC, UPillboxGunComponent& Gun, const UAsteroidFieldComponent& Field, double Now)
		{
			if (Target == INDEX_NONE)
			{
				const int32 Newest = NewestDebugRock(Field);
				const FAsteroidRock* Rock = Newest != INDEX_NONE ? Field.FindRock(Newest) : nullptr;
				// The rock this machine has just been sent (the spawn reached it)
				if (Rock && Field.FindBust(Newest) == nullptr && Rock->BaseServerTime > LastTargetBase + 0.01
					&& Field.GetRenderServerTime() - Rock->BaseServerTime < 6.0)
				{
					Target = Newest;
					LastTargetBase = Rock->BaseServerTime;
					ChipChecked = 0;
				}
				return false;
			}
			FVector Aim;
			float DistM = 0.0f;
			if (!RockAim(W, Gun, Target, Aim, DistM))
			{
				return false;
			}
			if (DistM > GunTestShootAtM && AimSince < 0.0)
			{
				return false;
			}
			PC.SetControlRotation(Aim.Rotation());
			if (AimSince < 0.0)
			{
				AimSince = Now;
			}
			if (Now - AimSince < SettleS || Now - LastShotAt < 0.25)
			{
				return false;
			}
			const uint8 CounterBefore = Gun.GetServerShotCounter();
			const EPillboxFireResult Result = Gun.LocalTryFire(&PC, Aim);
			if (Result != EPillboxFireResult::Fired)
			{
				UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: the trigger at #%d gave %d"), *Role, Target, static_cast<int32>(Result));
				return false;
			}
			LastShotAt = Now;
			CounterAtShot = CounterBefore;
			++ShotsAtTarget;
			UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: bolt %d at #%d (%.0f m)"), *Role, ShotsAtTarget, Target, DistM);
			return true;
		}

		bool TickGunner(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, UPillboxGunComponent& Gun, UAsteroidFieldComponent& Field, double Now)
		{
			const bool bServer = IsServer(W);
			const bool bSolo = Role == TEXT("gun");
			const bool bLate = Role == TEXT("gunlatehost");
			const FAsteroidFieldNetState& Net = Field.GetNetState();
			const UShipNavComponent* Nav = UShipNavComponent::Get(&W);
			const double ServerTime = W.GetGameState() ? W.GetGameState()->GetServerWorldTimeSeconds() : 0.0;
			switch (Phase)
			{
			case EGunPhase::Setup:
				if (bServer)
				{
					ServerSetup(W);
					if (Role == TEXT("gunlatehost"))
					{
						// The busted rocks and their fragments must still be there when the joiner arrives (about 10 s later)
						Exec(W, TEXT("ttm.Field.KeepDebugRocks 1"));
					}
				}
				Go(EGunPhase::Man, Now, bServer ? 2.0 : 1.0);
				return true;
			case EGunPhase::Man:
				Exec(W, TEXT("Pillbox man"));
				Go(EGunPhase::Ground, Now, 1.5);
				return true;
			case EGunPhase::Ground:
			{
				if (Turret.GetGunner() != Me)
				{
					if (Now - PhaseStart > 20.0)
					{
						Check(false, TEXT("never seated on the gun"));
						return Finish();
					}
					return true;
				}
				const EPillboxFireResult Result = Gun.LocalTryFire(&PC, PC.GetControlRotation().Vector());
				Check(!Gun.IsArmed() && Result == EPillboxFireResult::Safe,
					FString::Printf(TEXT("SAFE on the ground: armed %s, the trigger gives %d (Safe = %d)"), Gun.IsArmed() ? TEXT("YES") : TEXT("no"),
						static_cast<int32>(Result), static_cast<int32>(EPillboxFireResult::Safe)));
				// Three copies (2 % loss must not lose the only one)
				EPillboxShotRefusal Refusal = EPillboxShotRefusal::None;
				for (int32 Copy = 0; Copy < 3; ++Copy)
				{
					Refusal = Forge(PC, Gun, Gun.TakeLocalSeqForTest(), ServerTime - 0.05, 0.0f, 10.0f);
				}
				if (bServer)
				{
					Check(Refusal == EPillboxShotRefusal::Safe, FString::Printf(TEXT("SAFE on the ground: a direct shot refused (%d)"), static_cast<int32>(Refusal)));
				}
				if (bServer)
				{
					Exec(W, TEXT("PreflightAllDone"));
					Exec(W, TEXT("ReadyToLaunch"));
					Go(EGunPhase::Launch, Now, 1.5);
				}
				else
				{
					Go(EGunPhase::WaitArmed, Now, 1.0);	// the host launches when it sees this gunner seated
				}
				return true;
			}
			case EGunPhase::Launch:
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
				Go(EGunPhase::WaitArmed, Now, 1.0);
				return true;
			case EGunPhase::WaitArmed:
				if (Gun.IsArmed() && !bArmedSeen)
				{
					bArmedSeen = true;
					Check(true, FString::Printf(TEXT("ARMED in space after %.0f s (mode %d)"), Now - PhaseStart, Nav ? static_cast<int32>(Nav->GetRenderState().Mode) : -1));
				}
				// NavRock flies in Flight only. The Cruise leg was planned with a field (90 s, not 45); the field is dropped now
				if (bArmedSeen && Nav && Nav->GetRenderState().Mode == EShipNavMode::Flight)
				{
					if (bServer)
					{
						Exec(W, TEXT("NavField off"));
					}
					BustedBefore = Net.RocksBusted;
					SavedBefore = Net.RocksSaved;
					Go(EGunPhase::SmallSpawn, Now, 4.0);
				}
				else if (Now - PhaseStart > 200.0)
				{
					Check(false, TEXT("never ARMED after the launch"));
					return Finish();
				}
				return true;

			// ---- One bolt on a small rock: a shatter and a SAVE ----
			case EGunPhase::SmallSpawn:
				SpawnRock(W, TEXT("small"), EGunPhase::SmallApproach, Now);
				return true;
			case EGunPhase::SmallApproach:
				if (ApproachAndFire(W, PC, Gun, Field, Now))
				{
					Go(EGunPhase::SmallResult, Now);
				}
				else if (Now - PhaseStart > 30.0)
				{
					Check(false, FString::Printf(TEXT("small: no shot in 30 s (target #%d)"), Target));
					return Finish();
				}
				return true;
			case EGunPhase::SmallResult:
			{
				const FAsteroidBust* Bust = Field.FindBust(Target);
				if (!Bust && Now - PhaseStart < 3.0)
				{
					return true;
				}
				if (!Bust && !ShotArrived(Gun, CounterAtShot) && LostShots < 3)
				{
					++LostShots;
					UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: small: the bolt never reached the server (lost %d): again"), *Role, LostShots);
					Go(EGunPhase::SmallSpawn, Now, 1.0);
					return true;
				}
				FVector Pos;
				FQuat Rot;
				bool bVisible = true;
				Field.EvaluateRock(Target, Bust ? Bust->ServerTime + 0.02 : Field.GetRenderServerTime(), Pos, Rot, bVisible);
				Check(Bust && Bust->Kind == EAsteroidBustKind::Shatter && ShotsAtTarget == 1,
					FString::Printf(TEXT("small: one bolt busts #%d (%s, %d bolt(s), %d lost on the way before)"), Target, Bust ? TEXT("shatter") : TEXT("NO BUST"),
						ShotsAtTarget, LostShots));
				Check(Bust && Bust->bSave && Net.RocksBusted == BustedBefore + 1 && Net.RocksSaved == SavedBefore + 1,
					FString::Printf(TEXT("small: a SAVE, counted once (busted %d -> %d, saved %d -> %d)"), BustedBefore, Net.RocksBusted, SavedBefore, Net.RocksSaved));
				Check(!bVisible, TEXT("small: the busted rock is hidden"));
				BustedBefore = Net.RocksBusted;
				SavedBefore = Net.RocksSaved;
				Go(EGunPhase::MediumSpawn, Now, 1.0);
				return true;
			}

			// ---- A medium: two chips, the split on the third ----
			case EGunPhase::MediumSpawn:
				SpawnRock(W, TEXT("medium"), EGunPhase::MediumApproach, Now);
				return true;
			case EGunPhase::MediumApproach:
				if (ShotsAtTarget > 0 && Now - LastShotAt < 0.7)
				{
					return true;
				}
				if (ShotsAtTarget > 0 && ShotsAtTarget > ChipChecked && !ShotArrived(Gun, CounterAtShot) && LostShots < 3)
				{
					// Lost on the way (a miss): that bolt doesn't count, the next one goes again
					++LostShots;
					--ShotsAtTarget;
					CounterAtShot = Gun.GetServerShotCounter();
					UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: medium: a bolt never reached the server (lost %d): again"), *Role, LostShots);
				}
				if (ShotsAtTarget > 0 && ShotsAtTarget < 3)
				{
					// Seen here a round trip after the bolt: still whole
					const FAsteroidBust* Early = Field.FindBust(Target);
					if (ChipChecked != ShotsAtTarget)
					{
						ChipChecked = ShotsAtTarget;
						Check(Early == nullptr && (!bServer || Field.GetServerBoltHits(Target) == ShotsAtTarget),
							FString::Printf(TEXT("medium: whole after bolt %d (%s, server hits %d)"), ShotsAtTarget, Early ? TEXT("BUSTED") : TEXT("chipped"),
								bServer ? Field.GetServerBoltHits(Target) : -1));
					}
				}
				if (ShotsAtTarget >= 3)
				{
					Go(EGunPhase::MediumResult, Now);
					return true;
				}
				ApproachAndFire(W, PC, Gun, Field, Now);
				if (Now - PhaseStart > 40.0)
				{
					Check(false, FString::Printf(TEXT("medium: only %d bolt(s) in 40 s"), ShotsAtTarget));
					return Finish();
				}
				return true;
			case EGunPhase::MediumResult:
			{
				const FAsteroidBust* Bust = Field.FindBust(Target);
				const bool bFrags = Field.FindRock(AsteroidField::FragmentIndex(Target, 0)) && Field.FindRock(AsteroidField::FragmentIndex(Target, 1));
				if ((!Bust || !bFrags) && Now - PhaseStart < 3.0)
				{
					return true;
				}
				Check(Bust && Bust->Kind == EAsteroidBustKind::Split && bFrags,
					FString::Printf(TEXT("medium: split on bolt 3 into #%d and #%d (%s, fragments %s)"), AsteroidField::FragmentIndex(Target, 0),
						AsteroidField::FragmentIndex(Target, 1), Bust ? (Bust->Kind == EAsteroidBustKind::Split ? TEXT("split") : TEXT("SHATTER")) : TEXT("NO BUST"),
						bFrags ? TEXT("here") : TEXT("MISSING")));
				Check(Net.RocksBusted == BustedBefore + 1, FString::Printf(TEXT("medium: counted once (busted %d -> %d)"), BustedBefore, Net.RocksBusted));
				// A split threat is a SAVE only with neither fragment due to hit [Claude, 30 Dec 2026] (on the old rule
				// every split of a threat was one)
				if (Bust)
				{
					Check(Bust->bSave == (Bust->FragmentsDue == 0) && Net.RocksSaved == SavedBefore + (Bust->bSave ? 1 : 0),
						FString::Printf(TEXT("medium: %d fragment(s) still due to hit, the split %s a SAVE (saved %d -> %d; want a SAVE only with none due)"),
							Bust->FragmentsDue, Bust->bSave ? TEXT("is") : TEXT("is not"), SavedBefore, Net.RocksSaved));
					Check(bLate || Bust->FragmentsDue > 0, FString::Printf(TEXT("medium: the slow split (%.0f m/s) leaves fragments due (%d), so the pending SAVE is tested"),
						GunTestSplitSpeedMs, Bust->FragmentsDue));
				}
				BustedBefore = Net.RocksBusted;
				if (bLate)
				{
					UE_LOG(LogPillbox, Display, TEXT("GUNLATE ready busted=%d saved=%d busts=%d"), Net.RocksBusted, Net.RocksSaved, Net.Busts.Num());
					Go(EGunPhase::LateReady, Now);
					return true;
				}
				// The fragments: shoot both if there is time (the SAVE comes with the last one due)
				SplitParent = Target;
				FragK = 0;
				Target = AsteroidField::FragmentIndex(SplitParent, 0);
				AimSince = -1.0;
				ShotsAtTarget = 0;
				SettleS = GunTestFragmentSettleSeconds;
				Go(EGunPhase::FragShoot, Now);
				return true;
			}
			case EGunPhase::FragShoot:
			{
				const bool bFired = ApproachAndFire(W, PC, Gun, Field, Now);
				FVector Aim;
				float DistM = 0.0f;
				const bool bGone = !RockAim(W, Gun, Target, Aim, DistM) || Field.FindBust(Target) != nullptr || DistM < 15.0f;
				if (bFired || (bGone && Field.FindRock(Target)) || Now - PhaseStart > 3.0)
				{
					UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: fragment #%d: %s"), *Role, Target, bFired ? TEXT("bolt away") : TEXT("no shot (gone or too close)"));
					if (++FragK < 2 && Now - PhaseStart <= 3.0)
					{
						Target = AsteroidField::FragmentIndex(SplitParent, FragK);
						AimSince = -1.0;
						ShotsAtTarget = 0;
						return true;
					}
					Go(EGunPhase::FragResult, Now, 1.5);
				}
				return true;
			}
			case EGunPhase::FragResult:
			{
				const FAsteroidBust* Split = Field.FindBust(SplitParent);
				const FAsteroidBust* F0 = Field.FindBust(AsteroidField::FragmentIndex(SplitParent, 0));
				const FAsteroidBust* F1 = Field.FindBust(AsteroidField::FragmentIndex(SplitParent, 1));
				const int32 ThreatSaves = (Split && Split->bSave ? 1 : 0) + (F0 && F0->bSave ? 1 : 0) + (F1 && F1->bSave ? 1 : 0);
				const int32 Due = Split ? Split->FragmentsDue : 0;
				int32 Want = Due == 0 ? 1 : 0;
				if (Due == 2 && F0 && F1)
				{
					Want = 1;	// both due, both busted: the last one is the SAVE
				}
				const bool bLastIsSave = !(Due == 2 && F0 && F1) || ((F0->Serial > F1->Serial ? F0 : F1)->bSave);
				Check(Split && ThreatSaves == Want && bLastIsSave && Net.RocksSaved == SavedBefore + ThreatSaves,
					FString::Printf(TEXT("medium threat: %d save(s) (want %d: %d due, fragments busted %s%s), saved %d -> %d"), ThreatSaves, Want, Due,
						F0 ? TEXT("A") : TEXT("-"), F1 ? TEXT("B") : TEXT("-"), SavedBefore, Net.RocksSaved));
				UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: fragments busted %d of 2 (%s the pending-SAVE completion)"), *Role,
					(F0 ? 1 : 0) + (F1 ? 1 : 0), (Due > 0 && F0 && F1) ? TEXT("covers") : TEXT("does NOT cover"));
				BustedBefore = Net.RocksBusted;
				SavedBefore = Net.RocksSaved;
				SettleS = GunTestSettleSeconds;
				AimedFired = 0;
				AimedBusts = 0;
				// Solo (the server's own gunner): the deterministic server checks first
				Go(bSolo ? EGunPhase::UnitSplitSpawn : EGunPhase::AimedSpawn, Now, 1.0);
				return true;
			}

			// ---- Solo server checks, deterministic (bolt hits applied directly on the server) ----
			case EGunPhase::UnitSplitSpawn:
				// A split with both fragments on the parent's course (no split speed, no offset): both due to hit
				TestSplitSpeedMs = 0.0f;
				SavedFragmentOffsetM = Field.PillboxFragmentOffsetM;
				Field.PillboxFragmentOffsetM = 0.0f;
				Field.PillboxSplitSpeedMs = 0.0f;
				Exec(W, TEXT("NavRock medium 0 0 4"));
				UnitRock = INDEX_NONE;
				Go(EGunPhase::UnitSplit, Now, 1.0);
				return true;
			case EGunPhase::UnitSplit:
			{
				if (!PickUnitRock(Field, Now))
				{
					return true;
				}
				FAsteroidShipPose Pose;
				if (!ServerPose(Nav, ServerTime, Pose))
				{
					return true;
				}
				// Once the NavRock is on its final collision course (re-aimed about 1.5 s out): under 150 m
				const FAsteroidRock* Medium = Field.FindRock(UnitRock);
				if (Medium && (Medium->GetPositionAt(ServerTime) - Pose.Position).Size() > 150.0 && Now - PhaseStart < 10.0)
				{
					return true;
				}
				const int32 SavedMark = Net.RocksSaved;
				EAsteroidBustKind Kind = EAsteroidBustKind::Shatter;
				bool bSave = false;
				bool bSplit = false;
				for (int32 Bolt = 0; Bolt < FMath::Max(Gun.MediumHits, 1) && !bSplit; ++Bolt)
				{
					bSplit = DirectHit(Field, Gun, UnitRock, Pose, ServerTime, Kind, bSave);
				}
				const FAsteroidBust* Split = Field.FindBust(UnitRock);
				const int32 FragA = AsteroidField::FragmentIndex(UnitRock, 0);
				const int32 FragB = AsteroidField::FragmentIndex(UnitRock, 1);
				Check(bSplit && Split && Split->Kind == EAsteroidBustKind::Split && Split->FragmentsDue == 2 && !Split->bSave,
					FString::Printf(TEXT("save rule: a split threat with both fragments on course: %d due, %s (want 2 due, not a SAVE)"),
						Split ? Split->FragmentsDue : -1, Split && Split->bSave ? TEXT("a SAVE") : TEXT("no SAVE")));
				bool bSaveA = false;
				bool bSaveB = false;
				const bool bBustA = DirectHit(Field, Gun, FragA, Pose, ServerTime, Kind, bSaveA);
				const int32 SavedAfterA = Net.RocksSaved;
				const bool bBustB = DirectHit(Field, Gun, FragB, Pose, ServerTime, Kind, bSaveB);
				Check(bBustA && !bSaveA && SavedAfterA == SavedMark, FString::Printf(TEXT("save rule: the first due fragment #%d busted, no SAVE yet (%s, saved %d -> %d)"),
					FragA, bBustA ? (bSaveA ? TEXT("a SAVE") : TEXT("no SAVE")) : TEXT("NOT BUSTED"), SavedMark, SavedAfterA));
				Check(bBustB && bSaveB && Net.RocksSaved == SavedMark + 1,
					FString::Printf(TEXT("save rule: the last due fragment #%d completes the one SAVE (%s, saved %d -> %d)"), FragB,
						bBustB ? (bSaveB ? TEXT("a SAVE") : TEXT("NO SAVE")) : TEXT("NOT BUSTED"), SavedMark, Net.RocksSaved));
				TestSplitSpeedMs = GunTestSplitSpeedMs;
				Field.PillboxFragmentOffsetM = SavedFragmentOffsetM;
				Go(EGunPhase::UnitCapSpawn, Now, 1.0);
				return true;
			}
			case EGunPhase::UnitCapSpawn:
				// The bust cap reached (the test cap: the list as it is): a rock on course stays whole and solid
				Field.DebugBustCapForTest = Net.Busts.Num();
				Exec(W, TEXT("NavRock small 0 0 3"));
				UnitRock = INDEX_NONE;
				Go(EGunPhase::UnitCapFind, Now, 1.0);
				return true;
			case EGunPhase::UnitCapFind:
			{
				if (!PickUnitRock(Field, Now))
				{
					return true;
				}
				FAsteroidShipPose Pose;
				if (!ServerPose(Nav, ServerTime, Pose))
				{
					return true;
				}
				EAsteroidBustKind Kind = EAsteroidBustKind::Shatter;
				bool bSave = false;
				const int32 BustsBefore = Net.Busts.Num();
				const bool bBust = DirectHit(Field, Gun, UnitRock, Pose, ServerTime, Kind, bSave);
				FVector Pos;
				FQuat Rot;
				bool bVisible = false;
				Field.EvaluateRock(UnitRock, ServerTime + 0.5, Pos, Rot, bVisible);
				TArray<FAsteroidRadarContact> Contacts;
				Field.GetRadarContacts(Contacts);
				const int32 CapRock = UnitRock;
				const bool bOnRadar = Contacts.ContainsByPredicate([CapRock](const FAsteroidRadarContact& C) { return C.RockIndex == CapRock; });
				Check(!bBust && !Field.FindBust(UnitRock) && Net.Busts.Num() == BustsBefore && bVisible && bOnRadar,
					FString::Printf(TEXT("bust cap: at the cap (%d) the bolt doesn't bust #%d (%s), it stays drawn (%s) and on radar (%s)"), BustsBefore, UnitRock,
						bBust ? TEXT("BUSTED") : TEXT("whole"), bVisible ? TEXT("yes") : TEXT("NO"), bOnRadar ? TEXT("yes") : TEXT("NO")));
				UnitHitsMark = Net.HitsLight + Net.HitsHeavy + Net.Glancing;
				UnitBoltHitsMark = Field.GetServerBoltHits(UnitRock);
				Go(EGunPhase::UnitCapWait, Now);
				return true;
			}
			case EGunPhase::UnitCapWait:
			{
				const int32 Hits = Net.HitsLight + Net.HitsHeavy + Net.Glancing;
				if (Hits == UnitHitsMark && Now - PhaseStart < 8.0)
				{
					return true;
				}
				Check(Hits > UnitHitsMark, FString::Printf(TEXT("bust cap: the whole rock #%d still hits the hull (hits %d -> %d)"), UnitRock, UnitHitsMark, Hits));
				Field.DebugBustCapForTest = -1;
				// It touched the hull: a bolt on it now counts nothing (the cap is off again)
				FAsteroidShipPose Pose;
				EAsteroidBustKind Kind = EAsteroidBustKind::Shatter;
				bool bSave = false;
				const bool bPose = ServerPose(Nav, ServerTime, Pose);
				const bool bBust = bPose && DirectHit(Field, Gun, UnitRock, Pose, ServerTime, Kind, bSave);
				Check(bPose && !bBust && !Field.FindBust(UnitRock) && Field.GetServerBoltHits(UnitRock) == UnitBoltHitsMark,
					FString::Printf(TEXT("spent rock: a bolt on #%d after it hit the hull counts nothing (%s, bolt hits %d -> %d)"), UnitRock,
						bBust ? TEXT("BUSTED") : TEXT("not busted"), UnitBoltHitsMark, Field.GetServerBoltHits(UnitRock)));
				Go(EGunPhase::UnitSparkSpawn, Now, 1.0);
				return true;
			}
			case EGunPhase::UnitSparkSpawn:
				SpawnRock(W, TEXT("small"), EGunPhase::UnitSparkSkip, Now, true);
				SavedRewindMaxSeconds = Gun.RewindMaxSeconds;
				SavedStaleSlackSeconds = Gun.StaleSlackSeconds;
				UnitSkippedMark = Gun.GetSkippedSparkCount();
				UnitPredictedMark = Gun.GetPredictedHits();
				UnitShotFiredMark = Gun.GetShotFiredEventCount();
				UnitStaleMark = Gun.GetStats().Refused[static_cast<int32>(EPillboxShotRefusal::Stale)];
				return true;
			case EGunPhase::UnitSparkSkip:
			{
				// A shot too old to count (the window shrunk below this machine's render delay): a bolt, no spark, refused
				Gun.RewindMaxSeconds = 0.0f;
				Gun.StaleSlackSeconds = -1.0f;
				const bool bFired = ApproachAndFire(W, PC, Gun, Field, Now);
				Gun.RewindMaxSeconds = SavedRewindMaxSeconds;
				Gun.StaleSlackSeconds = SavedStaleSlackSeconds;
				if (bFired)
				{
					const int32 Stale = Gun.GetStats().Refused[static_cast<int32>(EPillboxShotRefusal::Stale)];
					Check(Gun.GetSkippedSparkCount() == UnitSkippedMark + 1 && Gun.GetPredictedHits() == UnitPredictedMark
						&& Gun.GetShotFiredEventCount() == UnitShotFiredMark + 1 && Stale == UnitStaleMark + 1 && !Field.FindBust(Target),
						FString::Printf(TEXT("old shot: a shot too old to count flies (bolt events +%d), no spark (skipped +%d, predicted hits +%d), refused stale (+%d)"),
							Gun.GetShotFiredEventCount() - UnitShotFiredMark, Gun.GetSkippedSparkCount() - UnitSkippedMark,
							Gun.GetPredictedHits() - UnitPredictedMark, Stale - UnitStaleMark));
					UnitPredictedMark = Gun.GetPredictedHits();
					Go(EGunPhase::UnitSparkAgain, Now);
				}
				else if (Now - PhaseStart > 30.0)
				{
					Check(false, TEXT("old shot: no shot in 30 s"));
					Go(EGunPhase::AimedSpawn, Now);
				}
				return true;
			}
			case EGunPhase::UnitSparkAgain:
				// The same rock with the window back: the spark and the bust
				if (ApproachAndFire(W, PC, Gun, Field, Now))
				{
					Go(EGunPhase::UnitSparkResult, Now);
				}
				else if (Now - PhaseStart > 5.0)
				{
					Check(false, TEXT("old shot: no second shot in 5 s"));
					Go(EGunPhase::AimedSpawn, Now);
				}
				return true;
			case EGunPhase::UnitSparkResult:
				if (!Field.FindBust(Target) && Now - PhaseStart < 2.0)
				{
					return true;
				}
				Check(Gun.GetPredictedHits() == UnitPredictedMark + 1 && Field.FindBust(Target) != nullptr,
					FString::Printf(TEXT("old shot: with the window back the next shot sparks (predicted hits +%d) and busts #%d (%s)"),
						Gun.GetPredictedHits() - UnitPredictedMark, Target, Field.FindBust(Target) ? TEXT("busted") : TEXT("NOT busted")));
				BustedBefore = Net.RocksBusted;
				SavedBefore = Net.RocksSaved;
				Go(EGunPhase::AimedSpawn, Now, 1.0);
				return true;

			// ---- 10 aimed shots at still small NavRocks ----
			case EGunPhase::AimedSpawn:
			case EGunPhase::SwerveSpawn:
				SpawnRock(W, TEXT("small"), Phase == EGunPhase::AimedSpawn ? EGunPhase::AimedApproach : EGunPhase::SwerveApproach, Now, true);
				return true;
			case EGunPhase::AimedApproach:
			case EGunPhase::SwerveApproach:
				if (ApproachAndFire(W, PC, Gun, Field, Now))
				{
					Go(Phase == EGunPhase::AimedApproach ? EGunPhase::AimedResult : EGunPhase::SwerveResult, Now);
				}
				else if (Now - PhaseStart > 30.0)
				{
					Check(false, FString::Printf(TEXT("aimed: no shot in 30 s (target #%d)"), Target));
					Go(Phase == EGunPhase::AimedApproach ? EGunPhase::AimedResult : EGunPhase::SwerveResult, Now);
				}
				return true;
			case EGunPhase::AimedResult:
			case EGunPhase::SwerveResult:
			{
				const bool bAimed = Phase == EGunPhase::AimedResult;
				const FAsteroidBust* Bust = Field.FindBust(Target);
				if (!Bust && Now - PhaseStart < 2.0)
				{
					return true;
				}
				int32& Fired = bAimed ? AimedFired : SwerveFired;
				int32& Busts = bAimed ? AimedBusts : SwerveBusts;
				++Fired;
				Busts += Bust ? 1 : 0;
				UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: %s shot %d at #%d: %s (attitude yaw %.1f)"), *Role, bAimed ? TEXT("aimed") : TEXT("swerve"), Fired, Target,
					Bust ? TEXT("BUST") : TEXT("miss"), Nav ? Nav->GetRenderState().Attitude.Yaw : 0.0f);
				const int32 Want = bAimed ? GunTestAimedShots : GunTestSwerveShots;
				if (Fired < Want)
				{
					Go(bAimed ? EGunPhase::AimedSpawn : EGunPhase::SwerveSpawn, Now, 0.5);
					return true;
				}
				if (bAimed)
				{
					Check(AimedBusts >= 9, FString::Printf(TEXT("aimed: %d of %d aimed shots at still NavRocks bust (want 9+)"), AimedBusts, AimedFired));
					BaseYawDeg = Nav ? Nav->GetRenderState().Attitude.Yaw : 0.0f;
					if (bSolo)
					{
						Exec(W, TEXT("NavInput 0 0.5 0"));
						bSwerving = true;
						SwerveSign = 1.0f;
						SwerveFlipAt = Now + 3.0;
					}
					Go(EGunPhase::SwerveWait, Now);
				}
				else
				{
					Check(SwerveBusts >= GunTestSwerveShots - 1, FString::Printf(TEXT("swerve: %d of %d shots bust while the pilot swerves"), SwerveBusts, SwerveFired));
					if (bSolo)
					{
						Exec(W, TEXT("NavInput off"));
						Exec(W, TEXT("NavAuto on"));
						bSwerving = false;
					}
					Go(EGunPhase::RateHammer, Now, 1.5);
				}
				return true;
			}
			case EGunPhase::SwerveWait:
			{
				// The sign to the host's pilot that the aimed shots are done: the gun looks back and up (the host reads the
				// replicated aim), held until the ship turns
				const FVector Sign = Gun.TurretAimToWorld(GunTestSwerveSignYawDeg, GunTestSwerveSignPitchDeg);
				PC.SetControlRotation(Sign.Rotation());
				// The swerve is seen in the drawn attitude
				const float Yaw = Nav ? Nav->GetRenderState().Attitude.Yaw : 0.0f;
				if (FMath::Abs(FMath::FindDeltaAngleDegrees(BaseYawDeg, Yaw)) > 2.0f)
				{
					Check(true, FString::Printf(TEXT("swerve: the ship turns (%.1f deg in %.1f s)"), FMath::FindDeltaAngleDegrees(BaseYawDeg, Yaw), Now - PhaseStart));
					SwerveFired = 0;
					SwerveBusts = 0;
					Go(EGunPhase::SwerveSpawn, Now);
				}
				else if (Now - PhaseStart > 30.0)
				{
					Check(false, TEXT("swerve: the ship never turned"));
					Go(EGunPhase::RateHammer, Now);
				}
				return true;
			}

			// ---- Held fire to the overheat ----
			// ---- The trigger's rate: the gunner's machine never fires faster than the server takes ----
			case EGunPhase::RateHammer:
			case EGunPhase::RateTap:
			{
				if (RatePhaseAt < 0.0)
				{
					RatePhaseAt = Now;
					NextTapAt = Now;
					if (Phase == EGunPhase::RateHammer)
					{
						RateFired = 0;
						TapFired = 0;
						RateRefusedMark = bServer ? Gun.GetStats().Refused[static_cast<int32>(EPillboxShotRefusal::Rate)] : 0;
					}
				}
				const FVector Sky = Gun.TurretAimToWorld(90.0f, 60.0f);
				PC.SetControlRotation(Sky.Rotation());
				const bool bTry = Phase == EGunPhase::RateHammer || Now >= NextTapAt;
				if (bTry)
				{
					NextTapAt = Now + GunTestTapGapSeconds;
					if (Gun.LocalTryFire(&PC, Sky) == EPillboxFireResult::Fired)
					{
						(Phase == EGunPhase::RateHammer ? RateFired : TapFired) += 1;
					}
				}
				const double Window = GunTestHammerSeconds;
				if (Now - RatePhaseAt >= Window)
				{
					RatePhaseAt = -1.0;
					const int32 Fired = Phase == EGunPhase::RateHammer ? RateFired : TapFired;
					// The bucket: at most 1.5 deep, 5 a second after the first
					const int32 Most = FMath::FloorToInt(UPillboxGunComponent::LocalRateBurst + Gun.BoltsPerSecond * static_cast<float>(Window));
					Check(Fired >= FMath::FloorToInt(Gun.BoltsPerSecond * static_cast<float>(Window) * (Phase == EGunPhase::RateHammer ? 0.8f : 0.6f)) && Fired <= Most,
						FString::Printf(TEXT("rate: %s %.1f s fires %d (want at most %d, the server's rule)"),
							Phase == EGunPhase::RateHammer ? TEXT("the trigger every frame for") : TEXT("a tap every 0.12 s for"), Window, Fired, Most));
					Go(Phase == EGunPhase::RateHammer ? EGunPhase::RateTap : EGunPhase::RateWait, Now, Phase == EGunPhase::RateHammer ? 0.0 : 1.0);
				}
				return true;
			}
			case EGunPhase::RateWait:
				if (bServer)
				{
					const int32 Refused = Gun.GetStats().Refused[static_cast<int32>(EPillboxShotRefusal::Rate)] - RateRefusedMark;
					Check(Refused == 0, FString::Printf(TEXT("rate: the server refused %d of the %d (want 0)"), Refused, RateFired + TapFired));
				}
				// Cool down for the overheat's 15 held bolts
				HeldFired = 0;
				Go(EGunPhase::Overheat, Now, 3.5);
				return true;

			case EGunPhase::Overheat:
			{
				if (HeldFired == 0 && OverheatEventsMark < 0)
				{
					OverheatEventsMark = Gun.GetOverheatEventCount();
				}
				const FVector Sky = Gun.TurretAimToWorld(90.0f, 60.0f);
				PC.SetControlRotation(Sky.Rotation());
				const EPillboxFireResult Result = Gun.LocalTryFire(&PC, Sky);
				HeldFired += Result == EPillboxFireResult::Fired ? 1 : 0;
				if (Result == EPillboxFireResult::Overheated)
				{
					Check(HeldFired == 15 && Gun.IsOverheated() && Gun.GetHeat01() > 0.99f,
						FString::Printf(TEXT("overheat: locked after %d held bolts (want 15), heat %.2f"), HeldFired, Gun.GetHeat01()));
					// A forged shot while locked (three copies): the server refuses it
					EPillboxShotRefusal Refusal = EPillboxShotRefusal::None;
					for (int32 Copy = 0; Copy < 3; ++Copy)
					{
						Refusal = Forge(PC, Gun, Gun.TakeLocalSeqForTest(), ServerTime - 0.1, 90.0f, 60.0f);
					}
					if (bServer)
					{
						Check(Refusal == EPillboxShotRefusal::Overheated, FString::Printf(TEXT("overheat: a direct shot while locked refused (%d)"), static_cast<int32>(Refusal)));
					}
					Go(EGunPhase::OverheatLock, Now, 3.5);
				}
				else if (Now - PhaseStart > 8.0)
				{
					Check(false, FString::Printf(TEXT("overheat: never locked (%d bolts, heat %.2f)"), HeldFired, Gun.GetHeat01()));
					Go(EGunPhase::OverheatLock, Now);
				}
				return true;
			}
			case EGunPhase::OverheatLock:
				if (Gun.IsOverheated() && Now - PhaseStart < 7.0)
				{
					return true;
				}
				Check(!Gun.IsOverheated() && Gun.GetHeat01() > 0.33f && Gun.GetHeat01() <= 0.41f,
					FString::Printf(TEXT("overheat: the lock ends %.1f s after it began (want 4), back at %.0f %% (want 40)"), Now - PhaseStart, Gun.GetHeat01() * 100.0f));
				// The server's own lock end reaches this machine up to a round trip later: watch through it
				Go(EGunPhase::OverheatEvents, Now, 1.5);
				return true;
			case EGunPhase::OverheatEvents:
			{
				const int32 Events = Gun.GetOverheatEventCount() - OverheatEventsMark;
				Check(Events == 2 && !Gun.IsOverheated(), FString::Printf(TEXT("overheat: OnOverheat fired %d time(s) for one lock (want 2: on, off; %s)"), Events,
					Gun.IsOverheated() ? TEXT("LOCKED again") : TEXT("unlocked")));
				Go(EGunPhase::Cheats, Now);
				return true;
			}

			// ---- The server against a cheating or stale client ----
			case EGunPhase::Cheats:
			{
				float Yaw = 0.0f;
				float Pitch = 0.0f;
				Turret.GetLatestAimDeg(Yaw, Pitch);
				// A replay of the last real shot's sequence, a shot 2 s old, an aim 90 deg from the last sent, a burst of 8
				// Each forged send goes three times (2 % loss must not lose the only one)
				EPillboxShotRefusal Stale = EPillboxShotRefusal::None;
				EPillboxShotRefusal AimOff = EPillboxShotRefusal::None;
				for (int32 Copy = 0; Copy < 3; ++Copy)
				{
					Stale = Forge(PC, Gun, Gun.TakeLocalSeqForTest(), ServerTime - 2.0, Yaw, Pitch);
					AimOff = Forge(PC, Gun, Gun.TakeLocalSeqForTest(), ServerTime - 0.1, Yaw + 90.0f, 30.0f);
				}
				int32 RateRefused = 0;
				uint16 FirstBurst = 0;
				for (int32 Index = 0; Index < 8; ++Index)
				{
					const uint16 Seq = Gun.TakeLocalSeqForTest();
					FirstBurst = Index == 0 ? Seq : FirstBurst;
					RateRefused += Forge(PC, Gun, Seq, ServerTime - 0.1, Yaw, Pitch) == EPillboxShotRefusal::Rate ? 1 : 0;
				}
				// The burst's first (taken) sent again
				EPillboxShotRefusal Replay = EPillboxShotRefusal::None;
				for (int32 Copy = 0; Copy < 3; ++Copy)
				{
					Replay = Forge(PC, Gun, FirstBurst, ServerTime - 0.1, Yaw, Pitch);
				}
				if (bServer)
				{
					Check(Stale == EPillboxShotRefusal::Stale, FString::Printf(TEXT("cheat: a shot 2 s old refused as stale (%d)"), static_cast<int32>(Stale)));
					Check(AimOff == EPillboxShotRefusal::Aim, FString::Printf(TEXT("cheat: an aim 90 deg from the last sent refused (%d)"), static_cast<int32>(AimOff)));
					Check(Replay == EPillboxShotRefusal::Duplicate, FString::Printf(TEXT("cheat: a replayed sequence refused (%d)"), static_cast<int32>(Replay)));
					Check(RateRefused >= 4, FString::Printf(TEXT("cheat: a burst of 8 in one frame: %d refused as too fast (want 4+)"), RateRefused));
				}
				Go(EGunPhase::CheatsWait, Now, 3.0);
				return true;
			}
			case EGunPhase::CheatsWait:
				TakenMark = bServer ? Gun.GetStats().Taken : 0;
				Go(EGunPhase::ForceOffFire, Now);
				return true;

			// ---- Force off mid-fire ----
			case EGunPhase::ForceOffFire:
			{
				const FVector Sky = Gun.TurretAimToWorld(45.0f, 50.0f);
				PC.SetControlRotation(Sky.Rotation());
				const EPillboxFireResult Result = Gun.LocalTryFire(&PC, Sky);
				if (bSolo && Now - PhaseStart > 1.0 && bForceWanted)
				{
					bForceWanted = false;
					Exec(W, TEXT("ttm.Upgrade.Force pillbox off"));
					TakenMark = Gun.GetStats().Taken;
				}
				const bool bDown = Turret.GetGunner() != Me;
				if (bDown)
				{
					Check(Result == EPillboxFireResult::NotGunner || Result == EPillboxFireResult::NotFitted,
						FString::Printf(TEXT("force off mid-fire: off the gun after %.1f s, the trigger gives %d"), Now - PhaseStart, static_cast<int32>(Result)));
					Go(EGunPhase::ForceOffWait, Now, 1.0);
				}
				else if (Now - PhaseStart > 180.0)
				{
					Check(false, TEXT("force off mid-fire: still on the gun after 180 s"));
					Go(EGunPhase::ForceOnMan, Now);
				}
				return true;
			}
			case EGunPhase::ForceOffWait:
				if (bServer)
				{
					Check(Gun.GetStats().Taken <= TakenMark + 1 && !Gun.IsArmed(), FString::Printf(TEXT("force off: no shot taken after (%d -> %d), gun %s"),
						TakenMark, Gun.GetStats().Taken, Gun.IsArmed() ? TEXT("ARMED") : TEXT("SAFE")));
				}
				if (bSolo)
				{
					bForceWanted = true;
					bForced = false;
				}
				Go(EGunPhase::ForceOnMan, Now, 3.0);
				return true;
			case EGunPhase::ForceOnMan:
				if (Turret.IsFittedHere() && Turret.GetGunner() != Me)
				{
					Exec(W, TEXT("Pillbox man"));
					WaitUntil = Now + 2.0;
					return true;
				}
				if (Turret.GetGunner() == Me && Gun.IsArmed())
				{
					Check(true, FString::Printf(TEXT("force on: back on the gun, ARMED (%.0f s)"), Now - PhaseStart));
					TakenMark = bServer ? Gun.GetStats().Taken : 0;
					Go(EGunPhase::RestartFire, Now);
				}
				else if (Now - PhaseStart > 60.0)
				{
					Check(false, TEXT("force on: not back on an armed gun in 60 s"));
					return Finish();
				}
				return true;

			// ---- A restart mid-fire ----
			case EGunPhase::RestartFire:
			{
				const FVector Sky = Gun.TurretAimToWorld(30.0f, 40.0f);
				PC.SetControlRotation(Sky.Rotation());
				Gun.LocalTryFire(&PC, Sky);
				// The restart comes mid-lock (the held trigger overheats): the steam must end with it
				if (bSolo && Now - PhaseStart > 1.0 && Net.RocksBusted > 0 && Gun.IsOverheated())
				{
					Exec(W, TEXT("MissionStart Cargo"));
				}
				if (Turret.GetGunner() != Me)
				{
					Go(EGunPhase::RestartWait, Now, 1.5);
				}
				else if (Now - PhaseStart > 60.0)
				{
					Check(false, TEXT("restart mid-fire: still on the gun after 60 s"));
					Go(EGunPhase::RestartWait, Now);
				}
				return true;
			}
			case EGunPhase::RestartWait:
				Check(!Gun.IsOverheatShown() && !Gun.IsOverheated() && Gun.GetOverheatEventCount() % 2 == 0,
					FString::Printf(TEXT("restart mid-lock: the overheat shown here ends with it (%s, %d OnOverheat in all)"),
						Gun.IsOverheatShown() ? TEXT("STILL SHOWN") : TEXT("not shown"), Gun.GetOverheatEventCount()));
				Check(Turret.GetGunner() != Me && Net.RocksBusted == 0 && Net.RocksSaved == 0 && Net.Busts.Num() == 0 && Gun.GetHeat01() < 0.01f && !Gun.IsArmed(),
					FString::Printf(TEXT("restart mid-fire: off the gun, run counters %d / %d, busts %d, heat %.2f, %s"), Net.RocksBusted, Net.RocksSaved,
						Net.Busts.Num(), Gun.GetHeat01(), Gun.IsArmed() ? TEXT("ARMED") : TEXT("SAFE")));
				if (!bSolo)
				{
					return Finish();
				}
				Go(EGunPhase::DockMan, Now, 1.0);
				return true;

			// ---- SAFE docked (solo) ----
			case EGunPhase::DockMan:
				Exec(W, TEXT("Pillbox man"));
				Exec(W, TEXT("PreflightAllDone"));
				Exec(W, TEXT("ReadyToLaunch"));
				Go(EGunPhase::DockLaunch, Now, 1.5);
				return true;
			case EGunPhase::DockLaunch:
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
				Go(EGunPhase::DockArmed, Now, 1.0);
				return true;
			case EGunPhase::DockArmed:
				if (Gun.IsArmed())
				{
					Exec(W, TEXT("DockNow"));
					Go(EGunPhase::DockWait, Now, 3.0);
				}
				else if (Now - PhaseStart > 200.0)
				{
					Check(false, TEXT("dock: never armed after the second launch"));
					return Finish();
				}
				return true;
			case EGunPhase::DockWait:
			{
				const EPillboxFireResult Result = Gun.LocalTryFire(&PC, PC.GetControlRotation().Vector());
				Check(!Gun.IsArmed() && (Result == EPillboxFireResult::Safe || Result == EPillboxFireResult::NotGunner),
					FString::Printf(TEXT("SAFE docked: %s (mode %d, phase %d), the trigger gives %d"), Gun.IsArmed() ? TEXT("ARMED") : TEXT("SAFE"),
						Nav ? static_cast<int32>(Nav->GetRenderState().Mode) : -1, Nav ? static_cast<int32>(Nav->GetDockPhase()) : -1, static_cast<int32>(Result)));
				UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: %s"), *Role, *Gun.DescribeState());
				return Finish();
			}

			// ---- The late joiner (the host side) ----
			case EGunPhase::LateReady:
				if (W.GetGameState() && W.GetGameState()->PlayerArray.Num() >= 2)
				{
					Check(true, TEXT("late: a client joined"));
					Go(EGunPhase::LateAfterJoin, Now, 10.0);
				}
				else if (Now - PhaseStart > 120.0)
				{
					Check(false, TEXT("late: nobody joined in 120 s"));
					return Finish();
				}
				return true;
			case EGunPhase::LateAfterJoin:
				BustedBefore = Net.RocksBusted;
				SpawnRock(W, TEXT("small"), EGunPhase::LateExtraApproach, Now);
				return true;
			case EGunPhase::LateExtraApproach:
				if (ApproachAndFire(W, PC, Gun, Field, Now))
				{
					Go(EGunPhase::LateExtraResult, Now, 1.0);
				}
				else if (Now - PhaseStart > 30.0)
				{
					Check(false, TEXT("late: no extra shot in 30 s"));
					Go(EGunPhase::LateHold, Now);
				}
				return true;
			case EGunPhase::LateExtraResult:
				if (!Field.FindBust(Target) && Now - PhaseStart < 3.0)
				{
					return true;
				}
				Check(Field.FindBust(Target) != nullptr, FString::Printf(TEXT("late: the extra bolt busts #%d after the join"), Target));
				UE_LOG(LogPillbox, Display, TEXT("GUNLATE extra busted=%d"), Net.RocksBusted);
				Go(EGunPhase::LateHold, Now, 20.0);
				return true;
			case EGunPhase::LateHold:
				return Finish();
			default:
				return Finish();
			}
		}

		// ---- gunhost: the server for the client gunner ----

		bool TickHost(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, UPillboxGunComponent& Gun, UAsteroidFieldComponent& Field, double Now)
		{
			const UPillboxGunComponent::FPillboxGunStats& S = Gun.GetStats();
			const FAsteroidFieldNetState& Net = Field.GetNetState();
			APawn* Gunner = Turret.GetGunner();
			switch (Phase)
			{
			case EGunPhase::Setup:
				ServerSetup(W);
				Go(EGunPhase::Man, Now, 1.0);
				return true;
			case EGunPhase::Man:
				// The client takes the gun; then the host launches
				if (Gunner && Gunner != Me)
				{
					Check(true, FString::Printf(TEXT("host: the client is on the gun (%.0f s)"), Now - PhaseStart));
					Exec(W, TEXT("PreflightAllDone"));
					Exec(W, TEXT("ReadyToLaunch"));
					Go(EGunPhase::Launch, Now, 4.0);
				}
				else if (Now - PhaseStart > 150.0)
				{
					Check(false, TEXT("host: the client never took the gun"));
					return Finish();
				}
				return true;
			case EGunPhase::Launch:
				Check(S.Refused[static_cast<int32>(EPillboxShotRefusal::Safe)] >= 1,
					FString::Printf(TEXT("host: the client's shot on the ground refused SAFE (%d)"), S.Refused[static_cast<int32>(EPillboxShotRefusal::Safe)]));
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
				Go(EGunPhase::WaitArmed, Now, 1.0);
				return true;
			case EGunPhase::WaitArmed:
			{
				const UShipNavComponent* HostNav = UShipNavComponent::Get(&W);
				if (HostNav && HostNav->GetRenderState().Mode == EShipNavMode::Flight)
				{
					Exec(W, TEXT("NavField off"));
					Go(EGunPhase::SwerveWait, Now);
				}
				else if (Now - PhaseStart > 200.0)
				{
					Check(false, TEXT("host: never in Flight"));
					return Finish();
				}
				return true;
			}
			case EGunPhase::SwerveWait:
				// The gunner looks back and up when its aimed shots are done (its sign; nothing fires there): then swerve
				if (!bSwerving)
				{
					float SignYaw = 0.0f;
					float SignPitch = 0.0f;
					Turret.GetLatestAimDeg(SignYaw, SignPitch);
					if (FMath::Abs(FMath::FindDeltaAngleDegrees(SignYaw, GunTestSwerveSignYawDeg)) < 5.0f && FMath::Abs(SignPitch - GunTestSwerveSignPitchDeg) < 5.0f)
					{
						SignSeenFor += 1;
					}
					else
					{
						SignSeenFor = 0;
					}
				}
				if (!bSwerving && SignSeenFor >= 10)
				{
					UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: the aimed shots are in (%d taken, %d busts): swerving"), *Role, S.Taken, S.Busts);
					Exec(W, TEXT("NavInput 0 0.5 0"));
					bSwerving = true;
					SwerveSign = 1.0f;
					SwerveFlipAt = Now + 3.0;
					PhaseStart = Now;
				}
				if (bSwerving && Now >= SwerveFlipAt)
				{
					SwerveSign = -SwerveSign;
					SwerveFlipAt = Now + 3.0;
					Exec(W, *FString::Printf(TEXT("NavInput 0 %.1f 0"), 0.5f * SwerveSign));
				}
				if (bSwerving && (Now - PhaseStart > 45.0 || S.Taken >= 18))
				{
					Exec(W, TEXT("NavInput off"));
					Exec(W, TEXT("NavAuto on"));
					bSwerving = false;
					Go(EGunPhase::CheatsWait, Now);
				}
				if (!bSwerving && Now - PhaseStart > 300.0)
				{
					Check(false, FString::Printf(TEXT("host: the aimed shots never came in (%d taken)"), S.Taken));
					return Finish();
				}
				return true;
			case EGunPhase::CheatsWait:
			{
				auto R = [&S](EPillboxShotRefusal Why) { return S.Refused[static_cast<int32>(Why)]; };
				const bool bAll = R(EPillboxShotRefusal::Overheated) >= 1 && R(EPillboxShotRefusal::Stale) >= 1 && R(EPillboxShotRefusal::Aim) >= 1
					&& R(EPillboxShotRefusal::Duplicate) >= 1 && R(EPillboxShotRefusal::Rate) >= 4;
				if (bAll || Now - PhaseStart > 120.0)
				{
					Check(bAll, FString::Printf(TEXT("host: the client's forged shots refused: overheated %d, stale %d, aim %d, replay %d, too fast %d"),
						R(EPillboxShotRefusal::Overheated), R(EPillboxShotRefusal::Stale), R(EPillboxShotRefusal::Aim), R(EPillboxShotRefusal::Duplicate),
						R(EPillboxShotRefusal::Rate)));
					// The host sees the client's bolts (each taken shot drawn and announced here: OnRep_ShotCounter never runs
					// on the server) and its one overheat once
					Check(Gun.GetShotFiredEventCount() == S.Taken && MaxBolts > 0,
						FString::Printf(TEXT("host: the client gunner's bolts seen here: OnShotFired %d for %d taken, %d drawn at most"),
							Gun.GetShotFiredEventCount(), S.Taken, MaxBolts));
					Check(Gun.GetOverheatEventCount() == 2, FString::Printf(TEXT("host: the client's overheat seen here: OnOverheat %d time(s) (want 2: on, off)"),
						Gun.GetOverheatEventCount()));
					UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: %s"), *Role, *Gun.DescribeState());
					Go(EGunPhase::ForceOffFire, Now, 3.0);
				}
				return true;
			}
			case EGunPhase::ForceOffFire:
				// The client holds the trigger now: the part goes away under it
				TakenMark = S.Taken;
				bForceWanted = false;
				Exec(W, TEXT("ttm.Upgrade.Force pillbox off"));
				Go(EGunPhase::ForceOffWait, Now, 2.0);
				return true;
			case EGunPhase::ForceOffWait:
				Check(Turret.GetGunner() == nullptr && !Gun.IsArmed() && S.Taken <= TakenMark + 1,
					FString::Printf(TEXT("host: force off mid-fire: the gunner is down, SAFE, shots taken %d -> %d"), TakenMark, S.Taken));
				bForceWanted = true;
				bForced = false;
				Go(EGunPhase::ForceOnMan, Now, 3.0);
				return true;
			case EGunPhase::ForceOnMan:
				// The client mans again and holds the trigger: restart under it
				// Mid-lock (the client's held trigger overheats the server's gun)
				if (Gunner && Gunner != Me && S.Taken > TakenMark + 2 && Gun.IsOverheated())
				{
					Exec(W, TEXT("MissionStart Cargo"));
					Go(EGunPhase::RestartWait, Now, 2.0);
				}
				else if (Now - PhaseStart > 90.0)
				{
					Check(false, TEXT("host: the client never fired again after the force on"));
					return Finish();
				}
				return true;
			case EGunPhase::RestartWait:
				Check(Turret.GetGunner() == nullptr && Net.RocksBusted == 0 && Net.Busts.Num() == 0 && Gun.GetHeat01() < 0.01f,
					FString::Printf(TEXT("host: restart mid-fire: the gunner is down, run counters %d / %d, busts %d, heat %.2f"), Net.RocksBusted, Net.RocksSaved,
						Net.Busts.Num(), Gun.GetHeat01()));
				UE_LOG(LogPillbox, Display, TEXT("GUNTEST %s: %s"), *Role, *Gun.DescribeState());
				Go(EGunPhase::LateHold, Now, 15.0);	// the client checks its side and quits
				return true;
			default:
				return Finish();
			}
		}

		// ---- gunlateclient ----

		int32 LateBusts = 0;
		bool bLateFirst = false;

		bool TickLateClient(UWorld& W, APlayerController& PC, APillboxTurret& Turret, UPillboxGunComponent& Gun, UAsteroidFieldComponent& Field, double Now)
		{
			const FAsteroidFieldNetState& Net = Field.GetNetState();
			switch (Phase)
			{
			case EGunPhase::Setup:
				Go(EGunPhase::LateReady, Now, 4.0);
				return true;
			case EGunPhase::LateReady:
			{
				int32 Hidden = 0;
				for (const FAsteroidBust& Bust : Net.Busts)
				{
					FVector Pos;
					FQuat Rot;
					bool bVisible = true;
					Field.EvaluateRock(Bust.RockIndex, Field.GetRenderServerTime(), Pos, Rot, bVisible);
					Hidden += bVisible ? 0 : 1;
				}
				Check(Net.RocksBusted == 2 && Net.Busts.Num() == 2 && Field.GetFragmentRocks().Num() == 2 && Hidden == 2,
					FString::Printf(TEXT("late: joined with busted %d (want 2), %d bust records, %d fragments, %d busted rocks hidden"), Net.RocksBusted,
						Net.Busts.Num(), Field.GetFragmentRocks().Num(), Hidden));
				Check(MaxBolts == 0, FString::Printf(TEXT("late: no bolt drawn for the history (%d)"), MaxBolts));
				Go(EGunPhase::LateExtraResult, Now);
				return true;
			}
			case EGunPhase::LateExtraResult:
				if (Net.RocksBusted >= 3)
				{
					Go(EGunPhase::LateHold, Now, 2.0);
				}
				else if (Now - PhaseStart > 90.0)
				{
					Check(false, FString::Printf(TEXT("late: the extra bust never arrived (busted %d)"), Net.RocksBusted));
					return Finish();
				}
				return true;
			case EGunPhase::LateHold:
				Check(Net.RocksBusted == 3 && MaxBolts > 0, FString::Printf(TEXT("late: the bust after the join arrived (busted %d), bolts drawn here %d"), Net.RocksBusted, MaxBolts));
				return Finish();
			default:
				return Finish();
			}
		}

		// ---- gunbot: one full field on AUTO, with or without PillboxBot ----

		bool TickBot(UWorld& W, APlayerController& PC, APillboxTurret& Turret, UPillboxGunComponent& Gun, UAsteroidFieldComponent& Field, double Now)
		{
			const EAsteroidFieldState State = Field.GetFieldState();
			const FAsteroidFieldNetState& Net = Field.GetNetState();
			switch (Phase)
			{
			case EGunPhase::Setup:
				ServerSetup(W);
				Go(EGunPhase::Man, Now, 2.0);
				return true;
			case EGunPhase::Man:
				Exec(W, TEXT("PreflightAllDone"));
				Exec(W, TEXT("ReadyToLaunch"));
				Go(EGunPhase::Launch, Now, 1.5);
				return true;
			case EGunPhase::Launch:
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
				Go(EGunPhase::WaitArmed, Now, 1.0);
				return true;
			case EGunPhase::WaitArmed:
				if (State == EAsteroidFieldState::Planned)
				{
					Exec(W, TEXT("NavFieldNow"));
					Go(EGunPhase::SmallSpawn, Now, 1.0);
				}
				else if (Now - PhaseStart > 150.0)
				{
					Check(false, TEXT("bot: no field planned"));
					return Finish();
				}
				return true;
			case EGunPhase::SmallSpawn:
				if (State == EAsteroidFieldState::Active)
				{
					if (bBotArg)
					{
						Exec(W, TEXT("Pillbox bot on"));
					}
					Gun.ResetStats();
					for (const FAsteroidRock& Rock : Field.GetFieldRocks())
					{
						BotRocks += Rock.Kind != EAsteroidRockKind::Junk ? 1 : 0;
						BotCrossers += Rock.Kind == EAsteroidRockKind::Crosser ? 1 : 0;
					}
					Check(true, FString::Printf(TEXT("bot: the field is active (seed %d, bot %s, armed %s)"), Seed, bBotArg ? TEXT("on") : TEXT("off"),
						Gun.IsArmed() ? TEXT("yes") : TEXT("NO")));
					Go(EGunPhase::SmallApproach, Now);
				}
				else if (Now - PhaseStart > 30.0)
				{
					Check(false, TEXT("bot: the field never went active"));
					return Finish();
				}
				return true;
			case EGunPhase::SmallApproach:
				if (State != EAsteroidFieldState::Active || Now - PhaseStart > 200.0)
				{
					const int32 Rocks = BotRocks;
					const int32 Crossers = BotCrossers;
					const UPillboxGunComponent::FPillboxGunStats& S = Gun.GetStats();
					UE_LOG(LogPillbox, Display, TEXT("GUNBOT seed=%d bot=%d hits=%d light=%d heavy=%d glancing=%d near=%d busted=%d saved=%d rocks=%d crossers=%d shots=%d boltHits=%d overheatS=%.1f fieldS=%.0f state=%d"),
						Seed, bBotArg ? 1 : 0, Net.HitsLight + Net.HitsHeavy, Net.HitsLight, Net.HitsHeavy, Net.Glancing, Net.NearMisses, Net.RocksBusted,
						Net.RocksSaved, Rocks, Crossers, S.Taken, S.Hits, S.OverheatedSeconds, Now - PhaseStart, static_cast<int32>(State));
					Check(State != EAsteroidFieldState::Active, FString::Printf(TEXT("bot: the field passed after %.0f s"), Now - PhaseStart));
					return Finish();
				}
				return true;
			default:
				return Finish();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs PillboxGunTestCommand(
		TEXT("ttm.PillboxGunTest"),
		TEXT("Headless Pillbox P2 gun test: ttm.PillboxGunTest <gun|gunhost|gunclient|gunlatehost|gunlateclient|gunbot [seed <n>] [bot]> [quit]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Role = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("gun"));
			FGunTestRun::Active() = MakeUnique<FGunTestRun>(World, Role, Args.Contains(TEXT("quit")));
			const int32 SeedAt = Args.IndexOfByKey(TEXT("seed"));
			if (SeedAt != INDEX_NONE && Args.IsValidIndex(SeedAt + 1))
			{
				FGunTestRun::Active()->Seed = FCString::Atoi(*Args[SeedAt + 1]);
			}
			FGunTestRun::Active()->bBotArg = Args.Contains(TEXT("bot"));
		}));
}

#endif // !UE_BUILD_SHIPPING
