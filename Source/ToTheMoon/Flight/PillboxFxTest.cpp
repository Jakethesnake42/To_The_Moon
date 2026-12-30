// Copyright Epic Games, Inc. All Rights Reserved.

// Headless Pillbox P2 trigger, feedback and records test (not in Shipping), gameplay-coder:
//   ttm.PillboxFxTest <fx|fxhost|fxclient|fxlatehost|fxlateclient> [quit]   (Tools/Tests/flight/pillbox_fx_headless.sh)
// Every process forces UPG_Pillbox on; the server runs in the company test sandbox (nothing is saved); NavFieldGod on.
//   fx        solo, the host on the gun:
//             - the trigger (ttm.Pillbox.HoldTrigger) on the ground: SAFE, one dry click per pull (two pulls: two), no
//               shot, SAFE lamp lit, the panel says SAFE;
//             - in space: ARMED, SAFE lamp off; held fire: bolts, the predicted heat on the needle (within 12 deg of
//               the heat), the panel's HEAT %; to the overheat: HOT lamp, one steam, the "She's steaming!" bark, one dry
//               click for the rest of the pull, HOT lit for the whole lock and out once;
//             - a second overheat that the server lets go early (PillboxHeat 0): the gunner's lock ends within 2.5 s and
//               the trigger fires again (a lock the server does not have never sticks);
//             - one bolt at a small rock on the nose (a SAVE): the predicted spark, the bust, the save, the SAVE cue and
//               bark on this machine;
//             - the run to Payout: the summary's RocksBusted / RocksSaved equal the field's, the record goes up by them
//               once (and not again 4 s later); FXREC line.
//   fxhost / fxclient  the same with the CLIENT on the gun (run with lag); the host also checks what it played for the
//             client's gun (bolts, steam, the bust and save, the bark), the client that its tuning is the server's, and
//             both print FXREC lines (the script compares them).
//   fxlatehost / fxlateclient  the host plays fx through the SAVE, says "FXLATE ready", waits for a joiner; the late
//             joiner plays nothing for the history (no bust, save, steam or bark), has the server's tuning and run
//             totals, then both see the same results and record at Payout (FXREC).
//   travel (with fx, or fxhost and fxclient) no sandbox: the run is banked in the -unattended test company save, then a
//             servertravel; the record must come through it on every machine (run alone: the test save is shared).
// One "FXTEST PASS|FAIL" line at the end of each process; FXTEST ok / BAD lines per check.

#if !UE_BUILD_SHIPPING

#include "Flight/PillboxGun.h"
#include "Flight/PillboxGunFeedback.h"
#include "Flight/PillboxTurret.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PilotSeat.h"
#include "Flight/ShipExteriorRoot.h"
#include "Flight/ShipNavComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Payout/PayoutComponent.h"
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

namespace TTMPillboxFxTestLocal
{
	constexpr double FxTestTimeoutSeconds = 900.0;
	constexpr float FxTestShootAtM = 330.0f;
	constexpr double FxTestSettleSeconds = 0.45;

	enum class EFxPhase : uint8
	{
		Setup, Man, Seated, GroundPull1, GroundGap, GroundPull2, GroundDone, Launch, WaitArmed, ArmedSettle,
		HeatHold, OverheatHold, LockWait,
		Stuck, StuckWait,
		SaveSpawn, SaveApproach, SaveResult,
		HostWatch, LateReady, LateJoined,
		ToPayout, PayoutCheck, PayoutRecheck, ClientPayoutWait, Linger, TravelGo, TravelWait,
		Done
	};

	struct FFxTestRun
	{
		TWeakObjectPtr<UWorld> World;
		FString Role;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		EFxPhase Phase = EFxPhase::Setup;
		double PhaseStart = 0.0;
		double WaitUntil = 0.0;
		double StartReal = 0.0;
		int32 Checks = 0;
		int32 Bad = 0;
		bool bForced = false;
		double NextForceAt = 0.0;
		bool bSandboxed = false;

		UPillboxGunFeedbackComponent::FPillboxFeedbackCounts Mark;
		int32 OpeningBusted = -1;
		int32 OpeningSaved = -1;
		bool bArmedSeen = false;
		bool bHotAllLock = true;
		bool bWasHot = false;
		int32 HotOffEdges = 0;
		double LockStart = 0.0;
		int32 Target = INDEX_NONE;
		double AimSince = -1.0;
		double LastShotAt = 0.0;
		double LastTargetBase = -1.0e9;
		uint8 CounterAtShot = 0;
		int32 LostShots = 0;
		int32 ServerOverheats = 0;
		bool bServerWasHot = false;
		bool bHeatChecked = false;
		int32 PostPhaseSerial = -1;
		double PostPhaseAt = 0.0;
		int32 PostActions = 0;
		int32 RecBusted = -1;
		int32 RecSaved = -1;
		double JoinedAt = -1.0;
		double BustSeen = -1.0;
		/** "travel": no sandbox (an -unattended run uses the test company saves), and after Payout a servertravel; the
		 *  record and the results must come through it on every machine. */
		bool bTravel = false;
		TWeakObjectPtr<UWorld> PayoutWorld;
		int32 SummaryBusted = -1;

		/** After the travel: the record as banked (saved and loaded again on the server, replicated to a client). */
		bool TickTravelWait(UWorld& W, double Now)
		{
			if (&W == PayoutWorld.Get() || W.GetTimeSeconds() < 6.0)
			{
				if (Now - PhaseStart > 150.0)
				{
					Check(false, TEXT("travel: never arrived in the new world"));
					return Finish();
				}
				return true;
			}
			const UCompanyComponent* Company = UCompanyComponent::Get(&W);
			const UPayoutComponent* Payout = UPayoutComponent::Get(&W);
			const FCompanyRecord* Record = Company ? &Company->GetNetState().Company.Record : nullptr;
			Check(Record && Record->RocksBusted == RecBusted && Record->RocksSaved == RecSaved,
				FString::Printf(TEXT("travel: the record %d/%d after the travel (banked %d/%d)"), Record ? Record->RocksBusted : -1, Record ? Record->RocksSaved : -1, RecBusted, RecSaved));
			UE_LOG(LogPillbox, Display, TEXT("FXTEST %s: after the travel the run summary is %s (busted %d; it was %d at Payout)"), *Role,
				(Payout && Payout->GetRunSummary().bBuilt) ? TEXT("still built") : TEXT("cleared"), Payout ? Payout->GetRunSummary().RocksBusted : -1, SummaryBusted);
			UE_LOG(LogPillbox, Display, TEXT("FXREC travel record=%d/%d"), Record ? Record->RocksBusted : -1, Record ? Record->RocksSaved : -1);
			if (IsServer(W) && Role == TEXT("fxhost"))
			{
				Go(EFxPhase::Linger, Now, 12.0);
				return true;
			}
			return Finish();
		}

		void StartTravel(UWorld& W, double Now)
		{
			PayoutWorld = &W;
			if (IsServer(W))
			{
				Exec(W, *FString::Printf(TEXT("servertravel %s"), *UWorld::RemovePIEPrefix(W.GetOutermost()->GetName())));
			}
			Go(EFxPhase::TravelWait, Now);
		}

		/** The first time this is asked after a bust record appeared (SaveResult). */
		double BustSeenAt(double Now)
		{
			if (BustSeen < 0.0)
			{
				BustSeen = Now;
			}
			return BustSeen;
		}

		static TUniquePtr<FFxTestRun>& Active() { static TUniquePtr<FFxTestRun> Run; return Run; }

		FFxTestRun(UWorld* InWorld, const FString& InRole, bool bInQuit) : World(InWorld), Role(InRole), bQuit(bInQuit)
		{
			StartReal = FPlatformTime::Seconds();
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FFxTestRun::Tick));
		}
		~FFxTestRun()
		{
			SetTrigger(false);
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		void Check(bool bOk, const FString& What)
		{
			++Checks;
			Bad += bOk ? 0 : 1;
			UE_LOG(LogPillbox, Display, TEXT("FXTEST %s %s %s"), bOk ? TEXT("ok  ") : TEXT("BAD "), *Role, *What);
		}

		bool Finish()
		{
			SetTrigger(false);
			const bool bPass = Bad == 0 && Checks > 0;
			UE_LOG(LogPillbox, Display, TEXT("FXTEST %s %s %d checks, %d bad"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Role, Checks, Bad);
			Phase = EFxPhase::Done;
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		void Exec(UWorld& W, const TCHAR* Command)
		{
			UE_LOG(LogPillbox, Display, TEXT("FXTEST exec %s: %s"), *Role, Command);
			if (APlayerController* PC = W.GetFirstPlayerController())
			{
				PC->ConsoleCommand(Command, true);
			}
		}

		static void SetTrigger(bool bHeld)
		{
			if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.Pillbox.HoldTrigger")))
			{
				Var->Set(bHeld ? 1 : 0, ECVF_SetByCode);
			}
		}

		void Go(EFxPhase NewPhase, double Now, double Wait = 0.0)
		{
			Phase = NewPhase;
			PhaseStart = Now;
			WaitUntil = Now + Wait;
		}

		bool IsServer(const UWorld& W) const { return W.GetNetMode() != NM_Client; }
		bool IsGunnerRole() const { return Role == TEXT("fx") || Role == TEXT("fxclient") || Role == TEXT("fxlatehost"); }
		bool IsSolo() const { return Role == TEXT("fx") || Role == TEXT("fxlatehost"); }

		static FString PanelText(const APlayerController& PC)
		{
			TArray<FString> Lines;
			bool bAmber = false;
			APilotSeat::BuildPilotPanelLines(&PC, Lines, bAmber, true);
			return Lines.Num() > 0 ? Lines[0] : FString();
		}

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

		static const UPillboxGunFeedbackComponent::FPillboxFeedbackCounts& CountsOf(const APillboxTurret& Turret)
		{
			static const UPillboxGunFeedbackComponent::FPillboxFeedbackCounts None;
			return Turret.GetFeedback() ? Turret.GetFeedback()->GetCounts() : None;
		}

		/** Server, after the Cruise leg: each phase moved on as a crew would; true once in Payout. */
		bool StepPostPhases(UWorld& W, const UMissionDirectorComponent& Director, double Now)
		{
			const FMissionPhaseState& State = Director.GetPhaseState();
			if (State.Phase == EMissionPhase::Payout)
			{
				return true;
			}
			if (State.PhaseSerial != PostPhaseSerial)
			{
				PostPhaseSerial = State.PhaseSerial;
				PostPhaseAt = Now;
				PostActions = 0;
			}
			const double In = Now - PostPhaseAt;
			if (PostActions == 0 && In > 1.0)
			{
				PostActions = 1;
				switch (State.Phase)
				{
				case EMissionPhase::Arrival:		Exec(W, TEXT("DockNow")); break;
				case EMissionPhase::CargoUnload:	Exec(W, TEXT("CargoToZone all")); Exec(W, TEXT("SignDelivery")); break;
				case EMissionPhase::Refuel:			Exec(W, TEXT("RefuelFill 100")); Exec(W, TEXT("Depart")); break;
				default:							Exec(W, TEXT("MissionNext")); break;
				}
			}
			else if (In > 6.0 + 6.0 * (PostActions - 1) && PostActions < 4)
			{
				++PostActions;
				Exec(W, TEXT("MissionNext"));
			}
			return false;
		}

		void ReadOpeningRecord(const UWorld& W)
		{
			if (OpeningBusted >= 0)
			{
				return;
			}
			if (const UCompanyComponent* Company = UCompanyComponent::Get(&W))
			{
				OpeningBusted = Company->GetNetState().Company.Record.RocksBusted;
				OpeningSaved = Company->GetNetState().Company.Record.RocksSaved;
				UE_LOG(LogPillbox, Display, TEXT("FXTEST %s: opening record busted %d saved %d"), *Role, OpeningBusted, OpeningSaved);
			}
		}

		void CheckTuning(const APillboxTurret& Turret, const UPillboxGunComponent& Gun)
		{
			const FPillboxGunTuningNet& Server = Turret.GetServerTuning();
			Check(Server.bValid && Turret.GetLocalTuning().bValid && Turret.GetLocalTuning().Matches(Server)
				&& FMath::IsNearlyEqual(Gun.BoltsPerSecond, Server.BoltsPerSecond) && Gun.MediumHits == Server.MediumHits
				&& FMath::IsNearlyEqual(Gun.HeatPerBolt, Server.HeatPerBolt),
				FString::Printf(TEXT("tuning: the server's replicated and in use here (%s)"), *Server.Describe()));
		}

		bool Tick(float)
		{
			if (Phase == EFxPhase::Done)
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
			if (Now - StartReal > FxTestTimeoutSeconds)
			{
				Check(false, FString::Printf(TEXT("timed out in phase %d"), static_cast<int32>(Phase)));
				return Finish();
			}
			if (!bForced && W->GetTimeSeconds() > 1.0)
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
			if (!bSandboxed && !bTravel && IsServer(*W))
			{
				if (UCompanyComponent* Company = UCompanyComponent::Get(W))
				{
					Company->BeginTestSandbox(TEXT("ttm.PillboxFxTest"));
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
			TrackLock(*Turret, *Gun, Now);
			TrackServerOverheats(*W, *Gun);
			if (Now < WaitUntil)
			{
				return true;
			}
			if (Phase == EFxPhase::TravelWait)
			{
				return TickTravelWait(*W, Now);
			}
			if (Role == TEXT("fxhost"))
			{
				return TickHost(*W, *PC, Me, *Turret, *Gun, *Field, Now);
			}
			if (Role == TEXT("fxlateclient"))
			{
				return TickLateClient(*W, *PC, *Turret, *Gun, *Field, Now);
			}
			return TickGunner(*W, *PC, Me, *Turret, *Gun, *Field, Now);
		}

		/** Every frame: HOT lit through every lock this machine shows, and out once per lock. */
		void TrackLock(const APillboxTurret& Turret, const UPillboxGunComponent& Gun, double Now)
		{
			const bool bHot = Gun.IsOverheated();
			if (bHot && !bWasHot)
			{
				LockStart = Now;
			}
			if (!bHot && bWasHot)
			{
				++HotOffEdges;
			}
			// The lamp follows the gun in the turret's tick: one frame late is allowed
			if (bHot && bWasHot && !Turret.IsHotLampLit())
			{
				bHotAllLock = false;
			}
			bWasHot = bHot;
		}

		/** Server: rising edges of the server's own lock (the replicated one). */
		void TrackServerOverheats(const UWorld& W, const UPillboxGunComponent& Gun)
		{
			if (!IsServer(W))
			{
				return;
			}
			// The server's own lock (a remote gunner's is the server's on the host; solo, the host's own)
			const bool bHot = Gun.IsOverheated();
			if (bHot && !bServerWasHot)
			{
				++ServerOverheats;
				// The second lock: the server lets go at once (the gunner's own prediction must not stick)
				if (ServerOverheats == 2)
				{
					UWorld& MutableW = const_cast<UWorld&>(W);
					Exec(MutableW, TEXT("PillboxHeat 0"));
				}
			}
			bServerWasHot = bHot;
		}

		void ServerSetup(UWorld& W)
		{
			Exec(W, TEXT("EventBlowoutRoll off"));
			Exec(W, TEXT("ttm.Field.Gentle off"));
			Exec(W, TEXT("NavFieldGod on"));
			Exec(W, TEXT("VitalsGod on"));
			Exec(W, TEXT("NavField on"));
			Exec(W, TEXT("MissionStart Cargo"));
		}

		bool ApproachAndFire(UWorld& W, APlayerController& PC, UPillboxGunComponent& Gun, const UAsteroidFieldComponent& Field, double Now)
		{
			if (Target == INDEX_NONE)
			{
				const int32 Newest = NewestDebugRock(Field);
				const FAsteroidRock* Rock = Newest != INDEX_NONE ? Field.FindRock(Newest) : nullptr;
				if (Rock && Field.FindBust(Newest) == nullptr && Rock->BaseServerTime > LastTargetBase + 0.01
					&& Field.GetRenderServerTime() - Rock->BaseServerTime < 6.0)
				{
					Target = Newest;
					LastTargetBase = Rock->BaseServerTime;
				}
				return false;
			}
			FVector Aim;
			float DistM = 0.0f;
			if (!RockAim(W, Gun, Target, Aim, DistM))
			{
				return false;
			}
			if (DistM > FxTestShootAtM && AimSince < 0.0)
			{
				return false;
			}
			PC.SetControlRotation(Aim.Rotation());
			if (AimSince < 0.0)
			{
				AimSince = Now;
			}
			if (Now - AimSince < FxTestSettleSeconds || Now - LastShotAt < 0.25)
			{
				return false;
			}
			const uint8 CounterBefore = Gun.GetServerShotCounter();
			if (Gun.LocalTryFire(&PC, Aim) != EPillboxFireResult::Fired)
			{
				return false;
			}
			LastShotAt = Now;
			CounterAtShot = CounterBefore;
			UE_LOG(LogPillbox, Display, TEXT("FXTEST %s: bolt at #%d (%.0f m)"), *Role, Target, DistM);
			return true;
		}

		void LogRecord(const UWorld& W, const TCHAR* Tag)
		{
			const UPayoutComponent* Payout = UPayoutComponent::Get(&W);
			const UCompanyComponent* Company = UCompanyComponent::Get(&W);
			if (!Payout || !Company)
			{
				return;
			}
			const FRunSummary& Summary = Payout->GetRunSummary();
			const FCompanyRecord& Record = Company->GetNetState().Company.Record;
			UE_LOG(LogPillbox, Display, TEXT("FXREC %s summary=%d/%d record=%d/%d"), Tag, Summary.RocksBusted, Summary.RocksSaved, Record.RocksBusted, Record.RocksSaved);
		}

		/** Any machine in Payout: the summary is the field's run totals, the record went up by exactly them. */
		void CheckPayout(const UWorld& W, const UAsteroidFieldComponent& Field, bool bRecheck)
		{
			const UPayoutComponent* Payout = UPayoutComponent::Get(&W);
			const UCompanyComponent* Company = UCompanyComponent::Get(&W);
			if (!Payout || !Company)
			{
				Check(false, TEXT("payout: no payout or company component"));
				return;
			}
			const FRunSummary& Summary = Payout->GetRunSummary();
			const FCompanyRecord& Record = Company->GetNetState().Company.Record;
			const FAsteroidFieldNetState& Net = Field.GetNetState();
			if (!bRecheck)
			{
				Check(Summary.bBuilt && Summary.RocksBusted == Net.RocksBusted && Summary.RocksSaved == Net.RocksSaved && Summary.RocksBusted >= 1 && Summary.RocksSaved >= 1,
					FString::Printf(TEXT("payout: results 'Rocks busted: %d (%d saves)' (the field: %d / %d)"), Summary.RocksBusted, Summary.RocksSaved, Net.RocksBusted, Net.RocksSaved));
				Check(OpeningBusted >= 0 && Record.RocksBusted == OpeningBusted + Summary.RocksBusted && Record.RocksSaved == OpeningSaved + Summary.RocksSaved,
					FString::Printf(TEXT("payout: the record %d/%d -> %d/%d (counted once)"), OpeningBusted, OpeningSaved, Record.RocksBusted, Record.RocksSaved));
				RecBusted = Record.RocksBusted;
				RecSaved = Record.RocksSaved;
				SummaryBusted = Summary.RocksBusted;
			}
			else
			{
				Check(Record.RocksBusted == RecBusted && Record.RocksSaved == RecSaved,
					FString::Printf(TEXT("payout: the record still %d/%d 4 s later (now %d/%d)"), RecBusted, RecSaved, Record.RocksBusted, Record.RocksSaved));
				LogRecord(W, *Role);
			}
		}

		// ---- The gunner (fx solo, fxclient, fxlatehost) ----

		bool TickGunner(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, UPillboxGunComponent& Gun, UAsteroidFieldComponent& Field, double Now)
		{
			const bool bServer = IsServer(W);
			const FAsteroidFieldNetState& Net = Field.GetNetState();
			const UShipNavComponent* Nav = UShipNavComponent::Get(&W);
			const UPillboxGunFeedbackComponent::FPillboxFeedbackCounts& C = CountsOf(Turret);
			const APillboxGunnerSeat* Seat = Turret.GetGunnerSeat();
			switch (Phase)
			{
			case EFxPhase::Setup:
				if (bServer)
				{
					ServerSetup(W);
					if (Role == TEXT("fxlatehost"))
					{
						Exec(W, TEXT("ttm.Field.KeepDebugRocks 1"));
					}
				}
				Go(EFxPhase::Man, Now, bServer ? 2.0 : 1.0);
				return true;
			case EFxPhase::Man:
				Exec(W, TEXT("Pillbox man"));
				Go(EFxPhase::Seated, Now, 1.5);
				return true;
			case EFxPhase::Seated:
				if (Turret.GetGunner() != Me)
				{
					if (Now - PhaseStart > 20.0)
					{
						Check(false, TEXT("never seated on the gun"));
						return Finish();
					}
					return true;
				}
				ReadOpeningRecord(W);
				if (!bServer)
				{
					CheckTuning(Turret, Gun);
				}
				Mark = C;
				SetTrigger(true);
				Go(EFxPhase::GroundPull1, Now, 1.0);
				return true;
			case EFxPhase::GroundPull1:
				Check(Seat && Seat->IsTriggerHeld() && Seat->GetLastFireResult() == EPillboxFireResult::Safe && C.DryClicks == Mark.DryClicks + 1 && C.Shots == Mark.Shots,
					FString::Printf(TEXT("ground: a held trigger gives SAFE (%d) and one dry click in 1 s (%d), no shot (%d)"),
						Seat ? static_cast<int32>(Seat->GetLastFireResult()) : -1, C.DryClicks - Mark.DryClicks, C.Shots - Mark.Shots));
				Check(Turret.IsSafeLampLit() && !Turret.IsHotLampLit() && PanelText(PC).Contains(TEXT("SAFE")),
					FString::Printf(TEXT("ground: SAFE lamp %s, HOT %s, panel '%s'"), Turret.IsSafeLampLit() ? TEXT("lit") : TEXT("OFF"),
						Turret.IsHotLampLit() ? TEXT("LIT") : TEXT("off"), *PanelText(PC)));
				SetTrigger(false);
				Go(EFxPhase::GroundGap, Now, 0.3);
				return true;
			case EFxPhase::GroundGap:
				SetTrigger(true);
				Go(EFxPhase::GroundPull2, Now, 0.4);
				return true;
			case EFxPhase::GroundPull2:
				Check(C.DryClicks == Mark.DryClicks + 2, FString::Printf(TEXT("ground: a second pull, a second click (%d in all)"), C.DryClicks - Mark.DryClicks));
				SetTrigger(false);
				Go(EFxPhase::GroundDone, Now, 0.2);
				return true;
			case EFxPhase::GroundDone:
				if (bServer)
				{
					Exec(W, TEXT("PreflightAllDone"));
					Exec(W, TEXT("ReadyToLaunch"));
					Go(EFxPhase::Launch, Now, 1.5);
				}
				else
				{
					Go(EFxPhase::WaitArmed, Now, 1.0);
				}
				return true;
			case EFxPhase::Launch:
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
				Go(EFxPhase::WaitArmed, Now, 1.0);
				return true;
			case EFxPhase::WaitArmed:
				if (Gun.IsArmed() && !bArmedSeen)
				{
					bArmedSeen = true;
				}
				if (bArmedSeen && Nav && Nav->GetRenderState().Mode == EShipNavMode::Flight)
				{
					if (bServer)
					{
						Exec(W, TEXT("NavField off"));
					}
					Go(EFxPhase::ArmedSettle, Now, 3.0);
				}
				else if (Now - PhaseStart > 200.0)
				{
					Check(false, TEXT("never ARMED after the launch"));
					return Finish();
				}
				return true;
			case EFxPhase::ArmedSettle:
				Check(Gun.IsArmed() && !Turret.IsSafeLampLit() && PanelText(PC).Contains(TEXT("ARMED")),
					FString::Printf(TEXT("space: ARMED, SAFE lamp %s, panel '%s'"), Turret.IsSafeLampLit() ? TEXT("LIT") : TEXT("off"), *PanelText(PC)));
				// Look up and ahead (nothing there: the field is off) and hold the trigger
				PC.SetControlRotation((Turret.GetActorRotation().Quaternion() * FRotator(20.0f, 0.0f, 0.0f).Quaternion()).Rotator());
				Mark = C;
				bHeatChecked = false;
				SetTrigger(true);
				Go(EFxPhase::HeatHold, Now, 1.2);
				return true;
			case EFxPhase::HeatHold:
			{
				const float Heat = Gun.GetHeat01();
				const float Want = FMath::Lerp(Turret.NeedleColdDeg, Turret.NeedleHotDeg, Heat);
				Check(C.Shots - Mark.Shots >= 4 && C.Flashes - Mark.Flashes >= 4 && Heat > 0.2f && !Gun.IsOverheated(),
					FString::Printf(TEXT("held fire 1.2 s: %d bolts (%d flashes), predicted heat %.0f %%"), C.Shots - Mark.Shots, C.Flashes - Mark.Flashes, Heat * 100.0f));
				Check(FMath::Abs(FMath::FindDeltaAngleDegrees(Turret.GetShownNeedleDeg(), Want)) < 12.0f,
					FString::Printf(TEXT("the needle at %.0f deg for heat %.0f %% (want %.0f)"), Turret.GetShownNeedleDeg(), Heat * 100.0f, Want));
				Check(PanelText(PC).Contains(TEXT("HEAT")), FString::Printf(TEXT("panel '%s'"), *PanelText(PC)));
				Check(C.DryClicks == Mark.DryClicks, TEXT("no dry click while firing"));
				Go(EFxPhase::OverheatHold, Now);
				return true;
			}
			case EFxPhase::OverheatHold:
				if (Gun.IsOverheated())
				{
					// Keep the trigger held 1 s into the lock: one click for the rest of the pull
					Go(EFxPhase::LockWait, Now, 1.0);
				}
				else if (Now - PhaseStart > 6.0)
				{
					Check(false, FString::Printf(TEXT("held fire 6 s more and no overheat (heat %.0f %%)"), Gun.GetHeat01() * 100.0f));
					return Finish();
				}
				return true;
			case EFxPhase::LockWait:
				if (!bHeatChecked)
				{
					bHeatChecked = true;
					Check(Turret.IsHotLampLit() && C.Steams == Mark.Steams + 1 && C.Barks >= Mark.Barks + 1 && PanelText(PC).Contains(TEXT("OVERHEATED")),
						FString::Printf(TEXT("overheat: HOT lamp %s, steams %d (want 1), barks %d, panel '%s'"), Turret.IsHotLampLit() ? TEXT("lit") : TEXT("OFF"),
							C.Steams - Mark.Steams, C.Barks - Mark.Barks, *PanelText(PC)));
					Check(C.DryClicks == Mark.DryClicks + 1, FString::Printf(TEXT("overheat: one dry click for the rest of the pull (%d)"), C.DryClicks - Mark.DryClicks));
					SetTrigger(false);
					HotOffEdges = 0;
					bHotAllLock = true;
				}
				if (!Gun.IsOverheated())
				{
					const double Lock = Now - LockStart;
					Check(Lock > Gun.OverheatLockSeconds - 1.0 && Lock < Gun.OverheatLockSeconds + 1.5 && bHotAllLock && !Turret.IsHotLampLit(),
						FString::Printf(TEXT("the lock: %.1f s (want about %.1f), HOT lit through it %s, out now %s"), Lock, Gun.OverheatLockSeconds,
							bHotAllLock ? TEXT("yes") : TEXT("NO"), Turret.IsHotLampLit() ? TEXT("NO") : TEXT("yes")));
					Mark = C;
					Go(EFxPhase::Stuck, Now, 1.5);
				}
				else if (Now - PhaseStart > 10.0)
				{
					Check(false, TEXT("the lock never ended"));
					return Finish();
				}
				return true;
			case EFxPhase::Stuck:
				// After 1.5 s the stuttered end must have stayed out (one edge), steam played once
				Check(HotOffEdges == 1 && C.Steams == Mark.Steams, FString::Printf(TEXT("after the lock: HOT went out %d time(s) (want 1), no new steam (%d)"),
					HotOffEdges, C.Steams - Mark.Steams));
				// The second overheat: the server lets go of it at once (TrackServerOverheats on the host; PillboxHeat 0)
				SetTrigger(true);
				Go(EFxPhase::StuckWait, Now);
				return true;
			case EFxPhase::StuckWait:
				if (Gun.IsOverheated() && bWasHot && Now - LockStart > 0.05)
				{
					SetTrigger(false);
				}
				if (!Gun.IsOverheated() && HotOffEdges >= 2)
				{
					const double Lock = Now - LockStart;
					Check(Lock < 2.5, FString::Printf(TEXT("a lock the server let go of ends here after %.1f s (not %.1f)"), Lock, Gun.OverheatLockSeconds));
					Go(EFxPhase::SaveSpawn, Now, 1.0);
				}
				else if (Now - PhaseStart > 12.0)
				{
					Check(false, FString::Printf(TEXT("the second overheat never ended early (overheated %s, edges %d)"), Gun.IsOverheated() ? TEXT("yes") : TEXT("no"), HotOffEdges));
					return Finish();
				}
				return true;

			// ---- One bolt at a small rock on the nose: a SAVE ----
			case EFxPhase::SaveSpawn:
				SetTrigger(false);
				Mark = C;
				if (Gun.IsOverheated())
				{
					return true;
				}
				Exec(W, TEXT("NavRock small 0 0 3.5"));
				BustSeen = -1.0;
				Target = INDEX_NONE;
				AimSince = -1.0;
				Go(EFxPhase::SaveApproach, Now, 1.0);
				return true;
			case EFxPhase::SaveApproach:
				if (ApproachAndFire(W, PC, Gun, Field, Now))
				{
					Go(EFxPhase::SaveResult, Now);
				}
				else if (Now - PhaseStart > 30.0)
				{
					Check(false, FString::Printf(TEXT("save: no shot in 30 s (target #%d)"), Target));
					return Finish();
				}
				return true;
			case EFxPhase::SaveResult:
			{
				const FAsteroidBust* Bust = Field.FindBust(Target);
				if (!Bust && Now - PhaseStart < 3.0)
				{
					return true;
				}
				if (!Bust && Gun.GetServerShotCounter() == CounterAtShot && LostShots < 3)
				{
					++LostShots;
					Go(EFxPhase::SaveSpawn, Now, 1.0);
					return true;
				}
				// The record comes first; the event plays when this machine draws the rock there (its render time)
				if (Bust && C.Busts == Mark.Busts && Now - BustSeenAt(Now) < 2.5)
				{
					return true;
				}
				const float Cue = Turret.GetFeedback() ? Turret.GetFeedback()->GetSaveCueAlpha() : 0.0f;
				Check(Bust && Bust->bSave, FString::Printf(TEXT("save: #%d busted and a SAVE (%s)"), Target, Bust ? (Bust->bSave ? TEXT("save") : TEXT("NOT a save")) : TEXT("NO BUST")));
				Check(C.Sparks > Mark.Sparks && C.Busts == Mark.Busts + 1 && C.Saves == Mark.Saves + 1 && C.Barks >= Mark.Barks + 1,
					FString::Printf(TEXT("save: played here: sparks %d, busts %d (want 1), saves %d (want 1), barks %d"), C.Sparks - Mark.Sparks,
						C.Busts - Mark.Busts, C.Saves - Mark.Saves, C.Barks - Mark.Barks));
				Check(Cue > 0.0f, FString::Printf(TEXT("save: the SAVE! cue %.2f"), Cue));
				if (Role == TEXT("fxlatehost"))
				{
					UE_LOG(LogPillbox, Display, TEXT("FXLATE ready busted=%d saved=%d"), Net.RocksBusted, Net.RocksSaved);
					Go(EFxPhase::LateReady, Now);
				}
				else if (bServer)
				{
					Go(EFxPhase::ToPayout, Now, 1.0);
				}
				else
				{
					Go(EFxPhase::ClientPayoutWait, Now);
				}
				return true;
			}
			case EFxPhase::LateReady:
				if (W.GetGameState() && W.GetGameState()->PlayerArray.Num() >= 2)
				{
					if (JoinedAt < 0.0)
					{
						JoinedAt = Now;
					}
					if (Now - JoinedAt > 15.0)
					{
						Go(EFxPhase::ToPayout, Now);
					}
				}
				else if (Now - PhaseStart > 240.0)
				{
					Check(false, TEXT("late: nobody joined in 240 s"));
					return Finish();
				}
				return true;
			case EFxPhase::ToPayout:
				if (const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(&W))
				{
					if (StepPostPhases(W, *Director, Now))
					{
						Go(EFxPhase::PayoutCheck, Now, 3.0);
					}
				}
				if (Now - PhaseStart > 240.0)
				{
					Check(false, TEXT("no Payout in 240 s"));
					return Finish();
				}
				return true;
			case EFxPhase::ClientPayoutWait:
			{
				const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(&W);
				if (Director && Director->GetPhaseState().Phase == EMissionPhase::Payout)
				{
					Go(EFxPhase::PayoutCheck, Now, 4.0);
				}
				else if (Now - PhaseStart > 300.0)
				{
					Check(false, TEXT("client: no Payout in 300 s"));
					return Finish();
				}
				return true;
			}
			case EFxPhase::PayoutCheck:
				CheckPayout(W, Field, false);
				Go(EFxPhase::PayoutRecheck, Now, 4.0);
				return true;
			case EFxPhase::PayoutRecheck:
				CheckPayout(W, Field, true);
				if (bTravel && Role != TEXT("fxlatehost"))
				{
					// The solo host travels at once; a client waits for its host's travel
					StartTravel(W, Now);
					return true;
				}
				if (Role == TEXT("fxlatehost"))
				{
					Go(EFxPhase::Linger, Now, 12.0);	// up for the late joiner's own payout checks
					return true;
				}
				return Finish();
			default:
				return Finish();
			}
		}

		// ---- The host whose client is on the gun ----

		bool TickHost(UWorld& W, APlayerController& PC, APawn* Me, APillboxTurret& Turret, UPillboxGunComponent& Gun, UAsteroidFieldComponent& Field, double Now)
		{
			const UShipNavComponent* Nav = UShipNavComponent::Get(&W);
			const UPillboxGunFeedbackComponent::FPillboxFeedbackCounts& C = CountsOf(Turret);
			switch (Phase)
			{
			case EFxPhase::Setup:
				ServerSetup(W);
				ReadOpeningRecord(W);
				Go(EFxPhase::Seated, Now, 2.0);
				return true;
			case EFxPhase::Seated:
				if (Turret.GetGunner() && Turret.GetGunner() != Me)
				{
					Mark = C;
					// The client's ground pulls first (about 2 s), then the launch
					Go(EFxPhase::GroundDone, Now, 4.0);
				}
				else if (Now - PhaseStart > 120.0)
				{
					Check(false, TEXT("host: the client never sat on the gun"));
					return Finish();
				}
				return true;
			case EFxPhase::GroundDone:
				Check(C.Shots == Mark.Shots, FString::Printf(TEXT("host: no bolt for the client's SAFE pulls (%d)"), C.Shots - Mark.Shots));
				Exec(W, TEXT("PreflightAllDone"));
				Exec(W, TEXT("ReadyToLaunch"));
				Go(EFxPhase::Launch, Now, 1.5);
				return true;
			case EFxPhase::Launch:
				Exec(W, TEXT("LaunchNow"));
				Exec(W, TEXT("NavAuto on"));
				Go(EFxPhase::WaitArmed, Now, 1.0);
				return true;
			case EFxPhase::WaitArmed:
				if (Gun.IsArmed() && Nav && Nav->GetRenderState().Mode == EShipNavMode::Flight)
				{
					Exec(W, TEXT("NavField off"));
					Mark = C;
					Go(EFxPhase::HostWatch, Now, 1.0);
				}
				else if (Now - PhaseStart > 200.0)
				{
					Check(false, TEXT("host: never ARMED after the launch"));
					return Finish();
				}
				return true;
			case EFxPhase::HostWatch:
				// The client fires, overheats twice and busts a small rock on the nose (a SAVE)
				if (Field.GetNetState().RocksSaved >= 1)
				{
					Go(EFxPhase::SaveResult, Now, 3.0);
				}
				else if (Now - PhaseStart > 240.0)
				{
					Check(false, TEXT("host: no SAVE from the client in 240 s"));
					return Finish();
				}
				return true;
			case EFxPhase::SaveResult:
				Check(C.Shots - Mark.Shots >= 15 && C.Flashes - Mark.Flashes >= 15,
					FString::Printf(TEXT("host: the client's bolts played here: %d shots, %d flashes"), C.Shots - Mark.Shots, C.Flashes - Mark.Flashes));
				// One steam per lock the server took: the second burst's lock is the server's only if every bolt of it arrived
				// (with loss it can stop short, and the client lets its own predicted lock go)
				Check(ServerOverheats >= 1 && C.Steams - Mark.Steams == ServerOverheats && C.Busts - Mark.Busts >= 1 && C.Saves - Mark.Saves == 1
					&& C.Barks - Mark.Barks >= ServerOverheats + 1,
					FString::Printf(TEXT("host: steams %d (want one per server lock: %d), busts %d, saves %d (want 1), barks %d (want %d+), sparks %d (the gunner's only: want 0)"),
						C.Steams - Mark.Steams, ServerOverheats, C.Busts - Mark.Busts, C.Saves - Mark.Saves, C.Barks - Mark.Barks, ServerOverheats + 1, C.Sparks - Mark.Sparks));
				Check(C.Sparks == Mark.Sparks, TEXT("host: no predicted spark for another machine's gun"));
				Go(EFxPhase::ToPayout, Now);
				return true;
			case EFxPhase::ToPayout:
				if (const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(&W))
				{
					if (StepPostPhases(W, *Director, Now))
					{
						Go(EFxPhase::PayoutCheck, Now, 3.0);
					}
				}
				if (Now - PhaseStart > 240.0)
				{
					Check(false, TEXT("host: no Payout in 240 s"));
					return Finish();
				}
				return true;
			case EFxPhase::PayoutCheck:
				CheckPayout(W, Field, false);
				Go(EFxPhase::PayoutRecheck, Now, 4.0);
				return true;
			case EFxPhase::PayoutRecheck:
				CheckPayout(W, Field, true);
				// Up for the client's own payout checks (then the travel, with "travel")
				Go(bTravel ? EFxPhase::TravelGo : EFxPhase::Linger, Now, bTravel ? 8.0 : 12.0);
				return true;
			case EFxPhase::TravelGo:
				StartTravel(W, Now);
				return true;
			default:
				return Finish();
			}
		}

		// ---- The late joiner ----

		bool TickLateClient(UWorld& W, APlayerController& PC, APillboxTurret& Turret, UPillboxGunComponent& Gun, UAsteroidFieldComponent& Field, double Now)
		{
			const UPillboxGunFeedbackComponent::FPillboxFeedbackCounts& C = CountsOf(Turret);
			switch (Phase)
			{
			case EFxPhase::Setup:
				Go(EFxPhase::LateJoined, Now, 5.0);
				return true;
			case EFxPhase::LateJoined:
				Check(Field.GetNetState().RocksBusted >= 1 && Field.GetNetState().RocksSaved >= 1,
					FString::Printf(TEXT("late: joined with the run's totals %d / %d"), Field.GetNetState().RocksBusted, Field.GetNetState().RocksSaved));
				Check(C.Busts == 0 && C.Saves == 0 && C.Steams == 0 && C.Barks == 0 && C.Chips == 0,
					FString::Printf(TEXT("late: nothing replayed for the history: busts %d saves %d steams %d barks %d chips %d"), C.Busts, C.Saves, C.Steams, C.Barks, C.Chips));
				Check(!Gun.IsOverheated() && !Turret.IsHotLampLit(), TEXT("late: the gun cold, HOT dark"));
				CheckTuning(Turret, Gun);
				// The record before the run is banked (the host waits 15 s after the join before it moves on)
				ReadOpeningRecord(W);
				Go(EFxPhase::ClientPayoutWait, Now);
				return true;
			case EFxPhase::ClientPayoutWait:
			{
				const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(&W);
				if (Director && Director->GetPhaseState().Phase == EMissionPhase::Payout)
				{
					Go(EFxPhase::PayoutCheck, Now, 4.0);
				}
				else if (Now - PhaseStart > 300.0)
				{
					Check(false, TEXT("late: no Payout in 300 s"));
					return Finish();
				}
				return true;
			}
			case EFxPhase::PayoutCheck:
				CheckPayout(W, Field, false);
				Go(EFxPhase::PayoutRecheck, Now, 4.0);
				return true;
			case EFxPhase::PayoutRecheck:
				CheckPayout(W, Field, true);
				return Finish();
			default:
				return Finish();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs PillboxFxTestCommand(
		TEXT("ttm.PillboxFxTest"),
		TEXT("Headless Pillbox P2 trigger, feedback and records test: ttm.PillboxFxTest <fx|fxhost|fxclient|fxlatehost|fxlateclient> [travel] [quit]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Role = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("fx"));
			FFxTestRun::Active() = MakeUnique<FFxTestRun>(World, Role, Args.Contains(TEXT("quit")));
			FFxTestRun::Active()->bTravel = Args.Contains(TEXT("travel"));
		}));
}

#endif // !UE_BUILD_SHIPPING
