// Copyright Epic Games, Inc. All Rights Reserved.

// Headless V2 limp body and crew carry test, physics-netcode (Docs/Vitals_Plan.md V2.6). Not in shipping builds.
//
//   Server (listen host of Lvl_CargoRun):  ttm.CrewBodyTest server [quit]
//   Client (connected to it):              ttm.CrewBodyTest client [quit]
//
// The client holds W for the whole run (so a limp body that took input would walk). The server waits for the client's pawn
// (the body) and runs, with the host's pawn as the carrier, in the hold inside the rear door:
//   blackout  the body walks toward the door at full speed (its owner holds W) and goes limp: it stops within
//             CrewBodyTestBlackoutSlideCm of where it started braking
//   limp      SetLimp: the body lies down (crouch height) and stays put while its owner holds W
//   carry     BeginCrewCarry; the carrier walks toward the rear door at about x0.5; the body stays on the shoulder
//             (its head bone keeps within CrewBodyTestHeadDriftCm of its place on the carried capsule, no big jumps);
//             the carry ends at the door plane (DoorPlane) with the body inside it
//   setdown   carry again, EndCrewCarry(SetDown): off the shoulder, in front, inside, not stuck in anything
//   toss      carry again, EndCrewCarry(Toss): it flies off (speed > 150 cm/s)
//   woozy     Waking (stands up, still no input), then Normal x0.5: walks at about half the speed of Normal x1
//   ceiling   a blackout that starts crouched: the body lies down, a low slab (replicated) is put over it, it wakes and
//             cannot stand (the engine's uncrouch check), walks on crouched, and blacks out again. The ragdoll must still
//             wait for the owner's Limp move (not the crouch) and not be dragged by the capsule's run on the old moves
//   nocontrol the body's controller unpossesses it: limp, it falls, it can be carried and set down
//   repossess V3's MissionStart: the body is reset (limp off, moved to a fresh spot) and its controller possesses it again
//             in the same frame; the owner then walks (holding W) with no burst of corrections (client check)
//   cycle     a fast unpossess and re-possess of the walking body, with the owner's old moves in flight: once in the same
//             frame, once CrewBodyTestCycleGapSeconds apart. The server must run the owner's new moves (its body walks), not
//             take an old move's stamp for the new possession (ServerAckPossessionFromMove). "cycle" on both processes runs
//             only this, with the owner's stamps first pushed CrewBodyTestCycleStampOffsetSeconds on (an old possession)
//   cull      dead and spectating a crewmate far from the body: the body is unpossessed, the owner views the host and the
//             body's net cull distance is cut to 1 cm until the owner's copy of it is gone (its actor channel closed), then put
//             back (a fresh copy, with a fresh movement component) and the body re-possessed (ServerRepossessBody): the
//             server's body must walk (the owner's moves are not dropped as from before the possession)
//   ring      V4: the body floats outside the rear door, catches the life ring, goes limp and is unpossessed (death on the
//             ring, then spectating): the ring keeps holding it, and the reel brings it back inside (LifeRing's crew test
//             was IsPlayerControlled, which let go of every unpossessed body)
// One line: CREWTEST PASS|FAIL <results> [| fails: ...]. The client logs CREWWATCH corrections <n> when it quits.
// Run it through Tools/Tests/vitals/crewbody_headless.sh (the editor closed).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Physics/CrewBodyBridge.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/PeoplePullComponent.h"
#include "Physics/LifeRing.h"
#include "EVA/EvaPhysicsBridge.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Engine/NetConnection.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Math/RandomStream.h"
#include "Misc/OutputDeviceRedirector.h"

namespace CrewBodyTestLocal
{
	enum class ECrewBodyTestStep : uint8
	{
		WaitClient, Place, Limp, CarryStart, CarryWalk, SetDownStart, SetDown, TossStart, Toss, Waking, WoozyHalf, WoozyFull,
		CeilingLie, CeilingWake, CeilingLimp, CeilingDone, NoControl, NoControlCarry, Repossess, CycleWalk, CycleGap, CycleCheck,
		CullStart, CullGone, CullBack, CullCheck, RingStart, RingCatch, RingDead, RingReel, Finish
	};

	/** The fast re-possess (cycle): the owner walks at this woozy factor (slow, so it stays in the hold), is re-possessed
	 *  CrewBodyTestCycleWalkSeconds after it was placed (the second time with a gap of CrewBodyTestCycleGapSeconds between the
	 *  unpossess and the possess), and the server's body must walk more than CrewBodyTestCycleMinCm between
	 *  CrewBodyTestCycleFromSeconds and CrewBodyTestCycleToSeconds after it. The owner's stamps start this far on (cycle). */
	constexpr float CrewBodyTestCycleWoozy = 0.35f;
	constexpr double CrewBodyTestCycleWalkSeconds = 1.0;
	constexpr double CrewBodyTestCycleGapSeconds = 0.1;
	constexpr double CrewBodyTestCycleFromSeconds = 0.8;
	constexpr double CrewBodyTestCycleToSeconds = 1.8;
	constexpr float CrewBodyTestCycleMinCm = 100.0f;
	constexpr float CrewBodyTestCycleStampOffsetSeconds = 60.0f;
	/** The cull: the owner's copy of the body must be gone within this long (s; the engine's RelevantTimeout is 5), and the
	 *  fresh copy in for this long before the re-possess. */
	constexpr double CrewBodyTestCullGoneSeconds = 10.0;
	constexpr double CrewBodyTestCullBackSeconds = 1.0;

	/** The body may drift this far (cm) while limp with its owner holding W (after a half second for the news to arrive). */
	constexpr float CrewBodyTestLimpDriftCm = 25.0f;
	/** The blackout at walking speed: the slide once braking starts (cm), and the walk speed it must start from (cm/s). */
	constexpr float CrewBodyTestBlackoutSlideCm = 40.0f;
	constexpr float CrewBodyTestBlackoutMinSpeed = 500.0f;
	/** Carried: the head bone stays this close (cm) to where it sat on the carried capsule after the lift, and moves at
	 *  most CrewBodyTestHeadStepCm in one 60 Hz frame (the lift is blended, not a pop). */
	constexpr float CrewBodyTestHeadDriftCm = 40.0f;
	constexpr float CrewBodyTestHeadStepCm = 30.0f;
	/** The owner's own screen (client checks, CREWWATCH ok|FAIL): the biggest correction across the blackout, and in the
	 *  2.5 s after a carry ends (the drop, the toss). */
	constexpr float CrewBodyTestBlackoutCorrectionCm = 30.0f;
	constexpr float CrewBodyTestCarryEndCorrectionCm = 60.0f;
	/** V3 re-possess: in the CrewBodyTestRepossessSeconds after the owner gets its body back (walking from rest), at most
	 *  this many corrections, none bigger than CrewBodyTestRepossessCorrectionCm. */
	constexpr int32 CrewBodyTestRepossessCorrections = 1;
	constexpr float CrewBodyTestRepossessCorrectionCm = 30.0f;
	constexpr double CrewBodyTestRepossessSeconds = 2.5;
	/** The toss comes to rest this far from the carrier (cm): the plan's "about 1.5 m". */
	constexpr float CrewBodyTestTossRestMinCm = 110.0f;
	constexpr float CrewBodyTestTossRestMaxCm = 190.0f;
	/** V5 settle (server's cosmetic ragdoll): the body counts as settled once no bone moves faster than this (cm/s); it must
	 *  settle within CrewBodyTestSettleSeconds of going limp, and lie (its front not facing the floor: face up or on its side). */
	//  Measured (R2 settle fix, 6 falls over 0/100/200 ms): 1.08-1.45 s, mean 1.27, sd 0.15, front Z 0.39-1.00. The limit
	//  is about mean + 3 sd; 30 cm/s is the sleep threshold too (a few mm a frame, what a player reads as at rest).
	constexpr float CrewBodyTestSettleBoneCmS = 30.0f;
	constexpr float CrewBodyTestSettleSeconds = 1.75f;
	constexpr float CrewBodyTestFaceDownZ = -0.3f;
	/** V4 ring: the body floats this far (cm) out of the rear door; the ring is launched at it at this speed (cm/s). The reel
	 *  must bring the unpossessed body back inside within CrewBodyTestRingReelSeconds, or at least this much closer (cm). */
	constexpr float CrewBodyTestRingOutCm = 320.0f;
	constexpr float CrewBodyTestRingLaunchCmS = 250.0f;
	constexpr double CrewBodyTestRingReelSeconds = 30.0;
	constexpr float CrewBodyTestRingReelMinCm = 200.0f;
	/** The low ceiling: its underside this far (cm) over the floor (a standing capsule is 192 cm, a lying one 80), and its
	 *  size (cm) along the body's walk and across it, starting CrewBodyTestCeilingBehindCm behind the body. */
	constexpr float CrewBodyTestCeilingUnderCm = 120.0f;
	constexpr float CrewBodyTestCeilingLongCm = 800.0f;
	constexpr float CrewBodyTestCeilingWideCm = 300.0f;
	constexpr float CrewBodyTestCeilingBehindCm = 50.0f;
	const FName CrewBodyTestHeadBone(TEXT("head"));

	class FCrewBodyTestRun
	{
	public:
		FCrewBodyTestRun(UWorld* InWorld, bool bInServer, bool bInQuit, bool bInCycleOnly)
			: World(InWorld), bServer(bInServer), bQuit(bInQuit), bCycleOnly(bInCycleOnly)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FCrewBodyTestRun::Tick));
			if (!bServer)
			{
				// The owner's view is sampled after the world's actors have ticked (the physics blend done), as it is drawn:
				// between frames a net update can have moved the capsule while the bones still hold last frame's blend
				PostTickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FCrewBodyTestRun::ClientPostActorTick);
			}
			UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST started (%s)"), bServer ? TEXT("server") : TEXT("client"));
		}

		~FCrewBodyTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
			FWorldDelegates::OnWorldPostActorTick.Remove(PostTickHandle);
		}

		static TUniquePtr<FCrewBodyTestRun>& Active()
		{
			static TUniquePtr<FCrewBodyTestRun> Run;
			return Run;
		}

	private:
		TWeakObjectPtr<UWorld> World;
		bool bServer = true;
		bool bQuit = false;
		bool bCycleOnly = false;
		FTSTicker::FDelegateHandle Handle;
		FDelegateHandle PostTickHandle;

		void ClientPostActorTick(UWorld* InWorld, ELevelTick, float)
		{
			if (!bFinished && InWorld && InWorld == World.Get() && StartAt >= 0.0)
			{
				if (ACharacter* Me = Local())
				{
					ClientWatchOwnView(*Me, InWorld->GetTimeSeconds());
				}
			}
		}
		ECrewBodyTestStep Step = ECrewBodyTestStep::WaitClient;
		double StepAt = 0.0;
		double StartAt = -1.0;
		bool bFinished = false;
		TArray<FString> Fails;
		TArray<FString> Results;
		uint32 Done = 0;
		double LastWatchLog = -10.0;

		TWeakObjectPtr<ACharacter> Host;
		TWeakObjectPtr<ACharacter> Body;
		TWeakObjectPtr<APlayerController> BodyPC;
		FVector DoorCentre = FVector::ZeroVector;
		FVector DoorOut = FVector::YAxisVector;
		FVector BodySpot = FVector::ZeroVector;
		FVector HostSpot = FVector::ZeroVector;
		FVector Mark = FVector::ZeroVector;
		double MarkAt = 0.0;
		float MaxCarrySpeed = 0.0f;
		float MaxShoulderGap = 0.0f;
		float HalfSpeed = 0.0f;
		float FullSpeed = 0.0f;
		float StandHalfHeight = 96.0f;
		int32 CarryEnds = 0;
		TTMCrewBody::ECarryEnd LastEnd = TTMCrewBody::ECarryEnd::DropInPlace;
		FDelegateHandle EndHandle;
		float SlidePeak = 0.0f;
		bool bSlideStarted = false;
		bool bSlideEnded = false;
		FVector SlideMark = FVector::ZeroVector;
		float SlideCm = -1.0f;
		// The capsule's travel after the limp (the owner's moves from before it knew), and after this machine's ragdoll came on
		FVector LimpMark = FVector::ZeroVector;
		FVector RagdollMark = FVector::ZeroVector;
		double RagdollOnAt = -1.0;
		bool bHeadMarked = false;
		FVector HeadRelMark = FVector::ZeroVector;
		float MaxHeadDrift = 0.0f;
		float MaxHeadStep = 0.0f;
		bool bHeadLast = false;
		FVector HeadLast = FVector::ZeroVector;
		bool bHeadBone = false;
		bool bSawCarryPose = false;
		float ClientMaxHeadGap = 0.0f;
		// The owner's own view (client): the blackout window, each carry, and the second after each carry ends
		bool bClientWasLimp = false;
		bool bClientWasCarried = false;
		double ClientBlackoutAt = -1.0;
		double ClientCarryEndAt = -1.0;
		float ClientFloorZ = 0.0f;
		int32 ClientBlackoutCorrections0 = 0;
		float ClientLowestBottom = 1.0e6f;
		float ClientLowestCamera = 1.0e6f;
		float ClientHeadStep = 0.0f;
		float ClientCameraStep = 0.0f;
		bool bClientHeadLast = false;
		FVector ClientHeadLast = FVector::ZeroVector;
		bool bClientCameraLast = false;
		FVector ClientCameraLast = FVector::ZeroVector;
		int32 ClientCarryCount = 0;
		double ClientCarryStartAt = 0.0;
		float ClientHeadStepAt = 0.0f;
		int32 ClientFails = 0;
		// V3 re-possess (client): the pawn went away (unpossessed) and came back
		bool bClientHadPawn = false;
		bool bClientLostPawn = false;
		double ClientRepossessAt = -1.0;
		int32 ClientRepossessCorrections0 = 0;
		// V5 settle (server): the last time a bone moved faster than CrewBodyTestSettleBoneCmS since the fall began
		double SettleFastAt = 0.0;
		float SettleFastest = 0.0f;
		// V4 ring (server)
		TWeakObjectPtr<ALifeRing> TestRing;
		TWeakObjectPtr<ALifeRingReel> TestReel;
		bool bRingDropped = false;
		float RingStartGap = 0.0f;
		float RingMinGap = 0.0f;
		// The low ceiling (server)
		TWeakObjectPtr<AStaticMeshActor> Ceiling;
		bool bCeilingCrouched = false;
		// The fast re-possess: which one (0 same frame, 1 with a gap), and where the body was at its window's start
		int32 CycleIndex = 0;
		FVector CycleMark = FVector::ZeroVector;
		bool bClientStampOffsetDone = false;
		double ClientFirstPawnAt = -1.0;
		// The cull: the body's own net cull distance (put back), and when its owner's copy came back
		float CullSavedDistSq = 0.0f;
		double CullBackAt = -1.0;

		bool Once(uint32 Bit)
		{
			const bool bFirst = (Done & Bit) == 0;
			Done |= Bit;
			return bFirst;
		}

		void Next(ECrewBodyTestStep InStep, double Now)
		{
			Step = InStep;
			StepAt = Now;
			Done = 0;
		}

		void Check(bool bOk, const FString& What)
		{
			UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST %s %s"), bOk ? TEXT("ok") : TEXT("FAIL"), *What);
			if (!bOk)
			{
				Fails.Add(What);
			}
		}

		void Finish(const TCHAR* Why)
		{
			if (bFinished)
			{
				return;
			}
			bFinished = true;
			if (EndHandle.IsValid())
			{
				TTMCrewBody::OnCrewCarryEnded().Remove(EndHandle);
			}
			if (!bServer)
			{
				const ACharacter* Me = Local();
				const UToTheMoonCharacterMovementComponent* Move = Me ? Cast<UToTheMoonCharacterMovementComponent>(Me->GetCharacterMovement()) : nullptr;
				UE_LOG(LogCargoPhysics, Display, TEXT("CREWWATCH corrections %d (%s); %d owner-view fails"), Move ? Move->GetClientCorrectionCount() : -1, Why, ClientFails);
			}
			else
			{
				const bool bPass = Fails.Num() == 0;
				UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST %s %s%s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *FString::Join(Results, TEXT(" | ")),
					bPass ? TEXT("") : *FString::Printf(TEXT(" | fails: %s"), *FString::Join(Fails, TEXT("; "))));
			}
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, Fails.Num() == 0 ? 0 : 1);
			}
		}

		ACharacter* Local() const
		{
			UWorld* W = World.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			return PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		}

		static UToTheMoonCharacterMovementComponent* MoveOf(ACharacter* C)
		{
			return C ? Cast<UToTheMoonCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr;
		}

		static float HalfHeightOf(const ACharacter* C)
		{
			return C && C->GetCapsuleComponent() ? C->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 0.0f;
		}

		static float FlatSpeed(const ACharacter* C)
		{
			return C ? static_cast<float>(C->GetVelocity().Size2D()) : 0.0f;
		}

		void ClientCheck(bool bOk, const FString& What)
		{
			UE_LOG(LogCargoPhysics, Display, TEXT("CREWWATCH %s %s"), bOk ? TEXT("ok") : TEXT("FAIL"), *What);
			ClientFails += bOk ? 0 : 1;
		}

		/** The body's owner, every frame: what its own screen shows across the blackout, the carry and the drop. */
		void ClientWatchOwnView(ACharacter& Me, double Now)
		{
			UToTheMoonCharacterMovementComponent* Move = MoveOf(&Me);
			const UCapsuleComponent* Capsule = Me.GetCapsuleComponent();
			const UCameraComponent* Camera = Me.FindComponentByClass<UCameraComponent>();
			if (!Move || !Capsule || !Camera)
			{
				return;
			}
			const float Bottom = static_cast<float>(Me.GetActorLocation().Z) - Capsule->GetScaledCapsuleHalfHeight();
			const bool bLimp = TTMCrewBody::IsLimp(&Me);
			// Carried on this screen: on the shoulder (attached). The end RPC takes the owner off the shoulder before the
			// replicated carrier link clears, and that frame's jump to the set-down spot is the end, not a pop.
			const AActor* AttachedTo = Me.GetAttachParentActor();
			const bool bCarried = TTMCrewBody::IsBeingCarried(&Me) && AttachedTo && AttachedTo->IsA<ACharacter>();
			if (!bLimp && !bCarried && Move->IsMovingOnGround())
			{
				ClientFloorZ = Bottom;
			}

			// The blackout: no correction of note, the capsule and the camera never under the floor
			if (bLimp && !bClientWasLimp && !bCarried)
			{
				ClientBlackoutAt = Now;
				ClientBlackoutCorrections0 = Move->GetClientCorrectionCount();
				Move->ResetClientCorrectionMax();
				ClientLowestBottom = 1.0e6f;
				ClientLowestCamera = 1.0e6f;
			}
			if (ClientBlackoutAt >= 0.0)
			{
				ClientLowestBottom = FMath::Min(ClientLowestBottom, Bottom - ClientFloorZ);
				ClientLowestCamera = FMath::Min(ClientLowestCamera, static_cast<float>(Camera->GetComponentLocation().Z) - ClientFloorZ);
				if (Now - ClientBlackoutAt > 1.5)
				{
					const int32 Corrections = Move->GetClientCorrectionCount() - ClientBlackoutCorrections0;
					ClientCheck(Move->GetClientCorrectionMaxCm() < CrewBodyTestBlackoutCorrectionCm && ClientLowestBottom > -10.0f && ClientLowestCamera > 10.0f,
						FString::Printf(TEXT("blackout on the owner: %d corrections, biggest %.0f cm (want < %.0f); capsule bottom lowest %.0f cm and camera lowest %.0f cm from the floor"),
							Corrections, Move->GetClientCorrectionMaxCm(), CrewBodyTestBlackoutCorrectionCm, ClientLowestBottom, ClientLowestCamera));
					ClientBlackoutAt = -1.0;
				}
			}

			// Carried: the head and the camera move smoothly (the lift is blended on the owner too)
			FVector Head;
			const bool bHead = HeadOf(&Me, Head);
			if (bCarried)
			{
				if (!bClientWasCarried)
				{
					ClientHeadStep = 0.0f;
					ClientCameraStep = 0.0f;
					ClientMaxHeadGap = 0.0f;
					ClientHeadStepAt = 0.0f;
					ClientCarryStartAt = Now;
				}
				if (bHead)
				{
					ClientMaxHeadGap = FMath::Max(ClientMaxHeadGap, static_cast<float>(FVector::Dist(Head, Me.GetActorLocation())));
					if (bClientHeadLast)
					{
						const float HeadMoved = static_cast<float>(FVector::Dist(Head, ClientHeadLast));
						if (HeadMoved > ClientHeadStep)
						{
							ClientHeadStep = HeadMoved;
							ClientHeadStepAt = static_cast<float>(Now - ClientCarryStartAt);
						}
					}
				}
				if (bClientCameraLast)
				{
					ClientCameraStep = FMath::Max(ClientCameraStep, static_cast<float>(FVector::Dist(Camera->GetComponentLocation(), ClientCameraLast)));
				}
			}
			else if (bClientWasCarried)
			{
				++ClientCarryCount;
				// Only the camera is checked here. The owner never draws its own third-person mesh (OwnerNoSee): on its machine
				// the lift's first attached frame shows that hidden mesh already in the shoulder pose (a 250-340 cm head step
				// at 0.00 s, every lag), while the camera, the only thing the owner sees, rises over the blend. The pose other
				// players see is checked on the server (carry: head drift and step). The head step is logged for reference.
				ClientCheck(ClientCameraStep < CrewBodyTestHeadStepCm,
					FString::Printf(TEXT("carry %d on the owner: camera step max %.0f cm (want < %.0f); hidden head step max %.0f cm (%.2f s in), head gap max %.0f cm"),
						ClientCarryCount, ClientCameraStep, CrewBodyTestHeadStepCm, ClientHeadStep, ClientHeadStepAt, ClientMaxHeadGap));
				ClientCarryEndAt = Now;
				Move->ResetClientCorrectionMax();
			}
			// After the carry: the drop or the toss without a big snap, until the server's corrections are back on (its settle
			// window ends at 1.5 s plus the round trip) and before the test's next step (a new lift, or waking with a teleport)
			if (ClientCarryEndAt >= 0.0 && (Now - ClientCarryEndAt > 1.9 || bCarried || !bLimp))
			{
				ClientCheck(Move->GetClientCorrectionMaxCm() < CrewBodyTestCarryEndCorrectionCm,
					FString::Printf(TEXT("carry %d end on the owner: biggest correction %.0f cm (want < %.0f)"), ClientCarryCount,
						Move->GetClientCorrectionMaxCm(), CrewBodyTestCarryEndCorrectionCm));
				ClientCarryEndAt = -1.0;
			}
			bClientHeadLast = bHead;
			ClientHeadLast = Head;
			bClientCameraLast = true;
			ClientCameraLast = Camera->GetComponentLocation();
			bClientWasLimp = bLimp;
			bClientWasCarried = bCarried;
		}

		/** The head bone, world (false when the mesh has no such bone). */
		/** The fastest simulating bone of the body's mesh (cm/s), 0 when no ragdoll. */
		static float FastestBone(const ACharacter* C, FName* OutBone = nullptr)
		{
			const USkeletalMeshComponent* Mesh = C ? C->GetMesh() : nullptr;
			float Fastest = 0.0f;
			for (const FBodyInstance* Body : Mesh ? Mesh->Bodies : TArray<FBodyInstance*>())
			{
				if (Body && Body->IsValidBodyInstance() && Body->IsInstanceSimulatingPhysics())
				{
					const float Speed = static_cast<float>(Body->GetUnrealWorldVelocity().Size());
					if (Speed > Fastest && OutBone)
					{
						*OutBone = Body->BodySetup.IsValid() ? Body->BodySetup->BoneName : NAME_None;
					}
					Fastest = FMath::Max(Fastest, Speed);
				}
			}
			return Fastest;
		}

		double SettleTraceAt = -1.0;

		/** The settle's contacts (CREWTEST settle touch): every other component each simulating bone's bounds (plus 3 cm)
		 *  overlap, by bone, so a body that rests on or against something says what it is. */
		static void SettleContacts(const ACharacter* C, double Since)
		{
			const USkeletalMeshComponent* Mesh = C ? C->GetMesh() : nullptr;
			UWorld* World = C ? C->GetWorld() : nullptr;
			if (!Mesh || !World)
			{
				return;
			}
			FCollisionQueryParams Params(TEXT("CrewBodyTestTouch"), false, C);
			TMap<FString, FString> ByThing;
			for (const FBodyInstance* Body : Mesh->Bodies)
			{
				if (!Body || !Body->IsValidBodyInstance() || !Body->IsInstanceSimulatingPhysics())
				{
					continue;
				}
				const FBox Box = Body->GetBodyBounds().ExpandBy(3.0);
				TArray<FOverlapResult> Hits;
				World->OverlapMultiByObjectType(Hits, Box.GetCenter(), FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
					FCollisionShape::MakeBox(Box.GetExtent()), Params);
				const FString BoneName = Body->BodySetup.IsValid() ? Body->BodySetup->BoneName.ToString() : TEXT("?");
				for (const FOverlapResult& Hit : Hits)
				{
					const UPrimitiveComponent* Prim = Hit.GetComponent();
					if (!Prim || Prim->GetOwner() == C)
					{
						continue;
					}
					const FString Thing = FString::Printf(TEXT("%s.%s(%s, %s)"), *GetNameSafe(Prim->GetOwner()), *Prim->GetName(),
						*Prim->GetCollisionProfileName().ToString(), Prim->IsSimulatingPhysics() ? TEXT("sim") : TEXT("static"));
					FString& Bones = ByThing.FindOrAdd(Thing);
					Bones += Bones.IsEmpty() ? BoneName : (TEXT(" ") + BoneName);
				}
			}
			for (const TPair<FString, FString>& Pair : ByThing)
			{
				UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST settle touch %.2f %s: %s"), Since, *Pair.Key, *Pair.Value);
			}
		}

		void SettleSample(const ACharacter* C, double Now)
		{
			FName Bone;
			const float Fastest = FastestBone(C, &Bone);
			if (Now - SettleTraceAt >= 0.1 && C && C->GetMesh())
			{
				// The settle's trace (CREWTEST settle trace): the fastest bone, the pelvis height and its gap to the capsule
				SettleTraceAt = Now;
				const FVector Pelvis = C->GetMesh()->GetSocketLocation(TEXT("pelvis"));
				// What the fastest bone is doing: its height over the floor, its vertical speed (sinking or sliding), its angular
				// damping (the settle stage: 6 base, 15 full) and the body's own bones its bounds touch (resting on itself)
				const FBodyInstance* FastBody = Bone.IsNone() ? nullptr : C->GetMesh()->GetBodyInstance(Bone);
				const UCapsuleComponent* TraceCapsule = C->GetCapsuleComponent();
				float FastUp = -1.0f, FastVZ = 0.0f, FastDamp = -1.0f;
				FString OnSelf;
				if (FastBody && TraceCapsule)
				{
					FastUp = static_cast<float>(FastBody->GetUnrealWorldTransform().GetLocation().Z
						- (TraceCapsule->GetComponentLocation().Z - TraceCapsule->GetScaledCapsuleHalfHeight()));
					FastVZ = static_cast<float>(FastBody->GetUnrealWorldVelocity().Z);
					FastDamp = FastBody->AngularDamping;
					const FBox FastBox = FastBody->GetBodyBounds().ExpandBy(2.0);
					for (const FBodyInstance* Other : C->GetMesh()->Bodies)
					{
						if (Other && Other != FastBody && Other->IsValidBodyInstance() && Other->BodySetup.IsValid() && FastBox.Intersect(Other->GetBodyBounds()))
						{
							OnSelf += OnSelf.IsEmpty() ? Other->BodySetup->BoneName.ToString() : (TEXT(" ") + Other->BodySetup->BoneName.ToString());
						}
					}
				}
				UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST settle trace %.2f fastest %s %.0f cm/s pelvis z %.0f gap2d %.0f | %s %.0f cm up, vz %.0f, ang damping %.1f, touches own %s"),
					Now - StepAt, *Bone.ToString(), Fastest, Pelvis.Z, FVector::Dist2D(Pelvis, C->GetActorLocation()), *Bone.ToString(), FastUp, FastVZ,
					FastDamp, OnSelf.IsEmpty() ? TEXT("-") : *OnSelf);
				SettleContacts(C, Now - StepAt);
			}
			SettleFastest = FMath::Max(SettleFastest, Fastest);
			if (Fastest > CrewBodyTestSettleBoneCmS)
			{
				SettleFastAt = Now;
			}
		}

		/** The settle check: how long after FellAt the bones came to rest, and how the body lies (pelvis height over the
		 *  capsule bottom; its front, from the hips and the head: the face's world Z, -1 face down). */
		void SettleReport(const ACharacter* C, double FellAt, const TCHAR* What)
		{
			const USkeletalMeshComponent* Mesh = C ? C->GetMesh() : nullptr;
			const UCapsuleComponent* Capsule = C ? C->GetCapsuleComponent() : nullptr;
			if (!Mesh || !Capsule || Mesh->GetBoneIndex(TEXT("pelvis")) == INDEX_NONE || Mesh->GetBoneIndex(TEXT("thigh_l")) == INDEX_NONE)
			{
				Check(false, FString::Printf(TEXT("settle %s: no Manny bones"), What));
				return;
			}
			const FVector Pelvis = Mesh->GetSocketLocation(TEXT("pelvis"));
			const FVector Head = Mesh->GetSocketLocation(CrewBodyTestHeadBone);
			const FVector Right = Mesh->GetSocketLocation(TEXT("thigh_r")) - Mesh->GetSocketLocation(TEXT("thigh_l"));
			const float FrontZ = static_cast<float>(FVector::CrossProduct(Right, Head - Pelvis).GetSafeNormal().Z);
			const float PelvisUp = static_cast<float>(Pelvis.Z - (Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight()));
			const float Settle = static_cast<float>(FMath::Max(SettleFastAt - FellAt, 0.0));
			Check(Settle <= CrewBodyTestSettleSeconds && FrontZ > CrewBodyTestFaceDownZ,
				FString::Printf(TEXT("settle %s: bones at rest %.2f s after the fall (want <= %.1f, fastest %.0f cm/s); lies front Z %.2f (want > %.1f: not face down), pelvis %.0f cm up"),
					What, Settle, CrewBodyTestSettleSeconds, SettleFastest, FrontZ, CrewBodyTestFaceDownZ, PelvisUp));
			Results.Add(FString::Printf(TEXT("settle %s %.2fs front %.2f pelvis %.0fcm"), What, Settle, FrontZ, PelvisUp));
		}

		static bool HeadOf(const ACharacter* C, FVector& Out)
		{
			const USkeletalMeshComponent* Mesh = C ? C->GetMesh() : nullptr;
			if (!Mesh || Mesh->GetBoneIndex(CrewBodyTestHeadBone) == INDEX_NONE)
			{
				return false;
			}
			Out = Mesh->GetSocketLocation(CrewBodyTestHeadBone);
			return true;
		}

		float Depth(const FVector& P) const
		{
			return static_cast<float>(FVector::DotProduct(P - DoorCentre, DoorOut));
		}

		void Place(ACharacter& C, const FVector& Spot, const FVector& Facing)
		{
			C.TeleportTo(Spot, Facing.Rotation(), false, false);
			if (UToTheMoonCharacterMovementComponent* Move = MoveOf(&C))
			{
				Move->Velocity = FVector::ZeroVector;
			}
			if (APlayerController* PC = Cast<APlayerController>(C.GetController()))
			{
				PC->SetControlRotation(Facing.Rotation());
				PC->ClientSetRotation(Facing.Rotation(), true);
			}
		}

		bool Tick(float DeltaTime)
		{
			if (!bServer && GEngine)
			{
				// The client's ExecCmds may run before it joins: follow whichever game world it is in now
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (Context.WorldType == EWorldType::Game && Context.World())
					{
						World = Context.World();
					}
				}
			}
			UWorld* W = World.Get();
			if (!W || bFinished)
			{
				return !bFinished;
			}
			const double Now = W->GetTimeSeconds();
			if (StartAt < 0.0)
			{
				StartAt = Now;
				StepAt = Now;
			}

			if (!bServer)
			{
				// The body's owner: hold W the whole time (a limp move must ignore it), quit after the run
				ACharacter* Mine = Local();
				bClientLostPawn |= bClientHadPawn && !Mine;
				if (Mine && bClientLostPawn)
				{
					// Got the body back (V3 MissionStart): count the corrections from here
					bClientLostPawn = false;
					ClientRepossessAt = Now;
					UToTheMoonCharacterMovementComponent* Move = MoveOf(Mine);
					ClientRepossessCorrections0 = Move ? Move->GetClientCorrectionCount() : 0;
					if (Move)
					{
						Move->ResetClientCorrectionMax();
					}
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWWATCH repossessed at %s"), *Mine->GetActorLocation().ToCompactString());
				}
				bClientHadPawn |= Mine != nullptr;
				ClientFirstPawnAt = (Mine && ClientFirstPawnAt < 0.0) ? Now : ClientFirstPawnAt;
				if (bCycleOnly && !bClientStampOffsetDone && Mine && Now - ClientFirstPawnAt > 1.0)
				{
					// cycle: the owner's stamps as if it had owned its body for a minute already (after its first possession's
					// ClientRestart, which starts them at 0)
					UToTheMoonCharacterMovementComponent* Move = MoveOf(Mine);
					if (FNetworkPredictionData_Client_Character* StampData = Move ? Move->GetPredictionData_Client_Character() : nullptr)
					{
						StampData->CurrentTimeStamp += CrewBodyTestCycleStampOffsetSeconds;
						bClientStampOffsetDone = true;
						UE_LOG(LogCargoPhysics, Display, TEXT("CREWWATCH test: the owner's move stamps pushed %.0f s on (now %.3f)"),
							CrewBodyTestCycleStampOffsetSeconds, StampData->CurrentTimeStamp);
					}
				}
				if (Mine && ClientRepossessAt >= 0.0 && Now - ClientRepossessAt > CrewBodyTestRepossessSeconds)
				{
					UToTheMoonCharacterMovementComponent* Move = MoveOf(Mine);
					const UCameraComponent* Camera = Mine->FindComponentByClass<UCameraComponent>();
					const int32 Corrections = Move ? Move->GetClientCorrectionCount() - ClientRepossessCorrections0 : 99;
					const float Biggest = Move ? Move->GetClientCorrectionMaxCm() : 999.0f;
					const bool bStanding = Move && !Mine->bIsCrouched && !TTMCrewBody::IsLimp(Mine);
					const bool bCameraHome = Camera && Camera->GetAttachParent() != Mine->GetCapsuleComponent();
					ClientCheck(Corrections <= CrewBodyTestRepossessCorrections && Biggest < CrewBodyTestRepossessCorrectionCm && bStanding && bCameraHome,
						FString::Printf(TEXT("repossess on the owner: %d corrections in %.1f s (want <= %d), biggest %.0f cm (want < %.0f); %s, camera %s; walked to %.0f cm/s"),
							Corrections, CrewBodyTestRepossessSeconds, CrewBodyTestRepossessCorrections, Biggest, CrewBodyTestRepossessCorrectionCm,
							bStanding ? TEXT("standing") : TEXT("NOT standing"), bCameraHome ? TEXT("on its socket") : TEXT("STILL ON THE CAPSULE"), FlatSpeed(Mine)));
					ClientRepossessAt = -1.0;
				}
				// Outside (the V4 ring step) the owner lets go of W: floating, it would only push against the catch
				const UToTheMoonCharacterMovementComponent* MineMove = MoveOf(Mine);
				if (ACharacter* Me = (MineMove && MineMove->IsOutside()) ? nullptr : Mine)
				{
					Me->AddMovementInput(FRotator(0.0f, Me->GetControlRotation().Yaw, 0.0f).Vector(), 1.0f);
					if (Now - LastWatchLog >= 1.0)
					{
						LastWatchLog = Now;
						const UToTheMoonCharacterMovementComponent* Move = MoveOf(Me);
						UE_LOG(LogCargoPhysics, Display, TEXT("CREWWATCH t %.1f speed %.0f mode %d locked %d woozy %.2f accel %.0f corrections %d max %.0f carry %.2f at %s"),
							Now - StartAt, FlatSpeed(Me), Move ? static_cast<int32>(Move->MovementMode) : -1, Move && Move->IsCrewInputLocked() ? 1 : 0,
							Move ? Move->GetCrewWoozyFactor() : -1.0f, Move ? Move->GetCurrentAcceleration().Size() : -1.0, Move ? Move->GetClientCorrectionCount() : -1,
							Move ? Move->GetMaxSpeed() : -1.0f, Move ? Move->GetCarrySpeedMultiplier() : -1.0f, *Me->GetActorLocation().ToCompactString());
					}
				}
				if (Now - StartAt > 75.0)
				{
					Finish(TEXT("time"));
				}
				return true;
			}

			if (Now - StartAt > 150.0)
			{
				Check(false, TEXT("timed out"));
				Finish(TEXT("timeout"));
				return false;
			}
			const double In = Now - StepAt;
			ACharacter* H = Host.Get();
			ACharacter* B = Body.Get();
			UToTheMoonCharacterMovementComponent* HM = MoveOf(H);
			UToTheMoonCharacterMovementComponent* BM = MoveOf(B);
			if (Step != ECrewBodyTestStep::WaitClient && (!H || !B || !HM || !BM))
			{
				Check(false, TEXT("a pawn went away"));
				Finish(TEXT("lost"));
				return false;
			}
			const FVector In2D = -FVector(DoorOut.X, DoorOut.Y, 0.0f).GetSafeNormal();

			switch (Step)
			{
			case ECrewBodyTestStep::WaitClient:
			{
				H = Local();
				for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PC = It->Get();
					if (PC && !PC->IsLocalController() && Cast<ACharacter>(PC->GetPawn()))
					{
						BodyPC = PC;
						Body = Cast<ACharacter>(PC->GetPawn());
					}
				}
				const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(W);
				if (H && Body.IsValid() && Pull && Pull->GetRearDoorFrame(DoorCentre, DoorOut) && In > 3.0)
				{
					Host = H;
					DoorOut = DoorOut.GetSafeNormal2D();
					BodySpot = FVector(DoorCentre.X, DoorCentre.Y, DoorCentre.Z) - DoorOut * 200.0f;
					HostSpot = FVector(DoorCentre.X, DoorCentre.Y, DoorCentre.Z) - DoorOut * 380.0f;
					EndHandle = TTMCrewBody::OnCrewCarryEnded().AddLambda([this](ACharacter*, ACharacter*, TTMCrewBody::ECarryEnd How)
					{
						++CarryEnds;
						LastEnd = How;
					});
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST setup: door %s out %s; body %s, host %s"), *DoorCentre.ToCompactString(),
						*DoorOut.ToCompactString(), *GetNameSafe(Body.Get()), *GetNameSafe(H));
					StandHalfHeight = HalfHeightOf(Body.Get());
					Next(bCycleOnly ? ECrewBodyTestStep::CycleWalk : ECrewBodyTestStep::Place, Now);
				}
				else if (In > 90.0)
				{
					Check(false, TEXT("no client pawn or no rear door"));
					Finish(TEXT("setup"));
				}
				break;
			}

			case ECrewBodyTestStep::Place:
				if (Once(1))
				{
					// The blackout: the body walks toward the door (its owner holds W) from deep in the hold; the host waits
					// just inside the door, out of its way
					StandHalfHeight = HalfHeightOf(B);
					Place(*B, DoorCentre - DoorOut * 700.0f, DoorOut);
					Place(*H, DoorCentre - DoorOut * 60.0f + FVector::CrossProduct(DoorOut, FVector::UpVector) * 80.0f, -DoorOut);
					SlidePeak = 0.0f;
				}
				SlidePeak = FMath::Max(SlidePeak, FlatSpeed(B));
				if ((In > 0.6 && SlidePeak > CrewBodyTestBlackoutMinSpeed && FlatSpeed(B) > 0.95f * SlidePeak) || In > 3.0)
				{
					TTMCrewBody::SetLimp(B, true, TEXT("CrewBodyTest"));
					LimpMark = B->GetActorLocation();
					RagdollOnAt = -1.0;
					SettleFastAt = Now;
					SettleFastest = 0.0f;
					bSlideStarted = false;
					bSlideEnded = false;
					SlideCm = -1.0f;
					Next(ECrewBodyTestStep::Limp, Now);
				}
				break;

			case ECrewBodyTestStep::Limp:
			{
				// The slide: from the first tick the server's body brakes (the owner's limp moves arrive) to a stop
				const float Speed = FlatSpeed(B);
				SlidePeak = FMath::Max(SlidePeak, Speed);
				if (!bSlideStarted && Speed < 0.9f * SlidePeak)
				{
					bSlideStarted = true;
					SlideMark = B->GetActorLocation();
				}
				else if (bSlideStarted && !bSlideEnded && Speed < 5.0f)
				{
					bSlideEnded = true;
					SlideCm = static_cast<float>(FVector::Dist2D(SlideMark, B->GetActorLocation()));
				}
				if (In > 0.75 && Once(1))
				{
					Mark = B->GetActorLocation();
				}
				if (RagdollOnAt < 0.0 && B->GetMesh() && B->GetMesh()->IsSimulatingPhysics())
				{
					RagdollOnAt = In;
					RagdollMark = B->GetActorLocation();
				}
				SettleSample(B, Now);
				if (In > 3.0)
				{
					SettleReport(B, StepAt, TEXT("blackout"));
					Check(SlidePeak > CrewBodyTestBlackoutMinSpeed, FString::Printf(TEXT("blackout: walking at %.0f cm/s when it hit (want > %.0f)"), SlidePeak, CrewBodyTestBlackoutMinSpeed));
					Check(bSlideEnded && SlideCm < CrewBodyTestBlackoutSlideCm,
						FString::Printf(TEXT("blackout: slid %.1f cm once braking (want < %.0f)%s"), SlideCm, CrewBodyTestBlackoutSlideCm, bSlideEnded ? TEXT("") : TEXT(", never stopped")));
					Results.Add(FString::Printf(TEXT("blackout at %.0fcm/s slid %.1fcm"), SlidePeak, SlideCm));
					// The slide above starts at the braking: the run on the owner's old moves before it is not in it
					const float AfterLimp = static_cast<float>(FVector::Dist2D(LimpMark, B->GetActorLocation()));
					const float AfterRagdoll = RagdollOnAt >= 0.0 ? static_cast<float>(FVector::Dist2D(RagdollMark, B->GetActorLocation())) : -1.0f;
					Check(RagdollOnAt >= 0.0 && AfterRagdoll < CrewBodyTestBlackoutSlideCm,
						FString::Printf(TEXT("blackout: the capsule ran %.0f cm after the limp; the ragdoll came on %.2f s in, and the capsule moved %.0f cm after that (want < %.0f: not dragged)"),
							AfterLimp, RagdollOnAt, AfterRagdoll, CrewBodyTestBlackoutSlideCm));
					Results.Add(FString::Printf(TEXT("ran %.0fcm after the limp, %.0fcm after the ragdoll"), AfterLimp, AfterRagdoll));
					const float Drift = static_cast<float>(FVector::Dist2D(Mark, B->GetActorLocation()));
					const float HalfHeight = HalfHeightOf(B);
					Check(Drift <= CrewBodyTestLimpDriftCm, FString::Printf(TEXT("limp: drifted %.1f cm in 2.25 s with W held (want <= %.0f)"), Drift, CrewBodyTestLimpDriftCm));
					Check(HalfHeight < StandHalfHeight - 20.0f, FString::Printf(TEXT("limp: capsule half height %.0f (standing %.0f)"), HalfHeight, StandHalfHeight));
					Check(TTMCrewBody::IsLimp(B) && TTMCrewBody::IsInputLocked(B), TEXT("limp: IsLimp and IsInputLocked"));
					Results.Add(FString::Printf(TEXT("limp drift %.1fcm, half height %.0f"), Drift, HalfHeight));
					Next(ECrewBodyTestStep::CarryStart, Now);
				}
				break;
			}

			case ECrewBodyTestStep::CarryStart:
				if (Once(1))
				{
					// The host stands beside the body, facing the door
					Place(*H, B->GetActorLocation() - DoorOut * 90.0f + FVector(0.0f, 0.0f, StandHalfHeight - HalfHeightOf(B)), DoorOut);
				}
				if (In > 0.5 && Once(2))
				{
					FString Why;
					const bool bCan = TTMCrewBody::CanBeginCrewCarry(H, B, &Why);
					const bool bBegun = bCan && TTMCrewBody::BeginCrewCarry(H, B);
					Check(bBegun, FString::Printf(TEXT("carry: begins (%s)"), bCan ? TEXT("allowed") : *Why));
					Check(TTMCrewBody::IsBeingCarried(B) && TTMCrewBody::GetCrewCarrier(B) == H && TTMCrewBody::GetCarriedCrew(H) == B,
						TEXT("carry: IsBeingCarried and the carrier links"));
					Check(HM->GetPassengerCarryMode() == ETTMPassengerCarryMode::Carrying, TEXT("carry: the carrier is in Carrying mode"));
					FString WhyTwice;
					Check(!TTMCrewBody::CanBeginCrewCarry(H, B, &WhyTwice), FString::Printf(TEXT("carry: a second lift is refused (%s)"), *WhyTwice));
					MaxCarrySpeed = 0.0f;
					MaxShoulderGap = 0.0f;
					CarryEnds = 0;
					bHeadMarked = false;
					bHeadLast = false;
					MaxHeadDrift = 0.0f;
					MaxHeadStep = 0.0f;
					bHeadBone = false;
					bSawCarryPose = false;
					Next(ECrewBodyTestStep::CarryWalk, Now);
				}
				break;

			case ECrewBodyTestStep::CarryWalk:
				// Walk toward the rear door with the body on the shoulder
				H->AddMovementInput(DoorOut, 1.0f);
				if (TTMCrewBody::IsBeingCarried(B))
				{
					if (In > 0.6)
					{
						MaxCarrySpeed = FMath::Max(MaxCarrySpeed, FlatSpeed(H));
					}
					MaxShoulderGap = FMath::Max(MaxShoulderGap, static_cast<float>(FVector::Dist(B->GetActorLocation(), H->GetActorLocation())));
					// The head on the shoulder: its place on the carried capsule after the lift blend, and no frame-to-frame pop
					bSawCarryPose |= BM->IsCrewCarryPoseOn();
					FVector Head;
					if (HeadOf(B, Head))
					{
						bHeadBone = true;
						const FVector Rel = B->GetActorTransform().InverseTransformPosition(Head);
						if (In > 0.6 && !bHeadMarked)
						{
							bHeadMarked = true;
							HeadRelMark = Rel;
						}
						else if (bHeadMarked)
						{
							MaxHeadDrift = FMath::Max(MaxHeadDrift, static_cast<float>(FVector::Dist(Rel, HeadRelMark)));
						}
						if (bHeadLast)
						{
							MaxHeadStep = FMath::Max(MaxHeadStep, static_cast<float>(FVector::Dist(Head, HeadLast)));
						}
						bHeadLast = true;
						HeadLast = Head;
					}
				}
				if (!TTMCrewBody::IsBeingCarried(B) || In > 6.0)
				{
					const float WalkMax = HM->MaxWalkSpeed;
					Check(MaxCarrySpeed > 0.3f * WalkMax && MaxCarrySpeed < 0.6f * WalkMax,
						FString::Printf(TEXT("carry: walking %.0f cm/s (walk max %.0f, want about x0.5)"), MaxCarrySpeed, WalkMax));
					Check(MaxShoulderGap < 120.0f, FString::Printf(TEXT("carry: on the shoulder (max %.0f cm from the carrier)"), MaxShoulderGap));
					if (bHeadBone)
					{
						Check(MaxHeadDrift < CrewBodyTestHeadDriftCm, FString::Printf(TEXT("carry: the head stays on the shoulder (drifted %.0f cm, want < %.0f)"), MaxHeadDrift, CrewBodyTestHeadDriftCm));
						Check(MaxHeadStep < CrewBodyTestHeadStepCm, FString::Printf(TEXT("carry: no pop (head moved at most %.0f cm in a frame, want < %.0f)"), MaxHeadStep, CrewBodyTestHeadStepCm));
						Check(bSawCarryPose, TEXT("carry: the carried pose came on"));
						Results.Add(FString::Printf(TEXT("carried head drift %.0fcm, step max %.0fcm"), MaxHeadDrift, MaxHeadStep));
					}
					else
					{
						Results.Add(TEXT("carried head not checked (no head bone)"));
					}
					Check(CarryEnds == 1 && LastEnd == TTMCrewBody::ECarryEnd::DoorPlane,
						FString::Printf(TEXT("carry: ended at the door plane (%d ends, last %s)"), CarryEnds, TTMCrewBody::CarryEndName(LastEnd)));
					Check(Depth(B->GetActorLocation()) < 0.0f, FString::Printf(TEXT("carry: the body was set down inside (depth %.0f cm)"), Depth(B->GetActorLocation())));
					Check(HM->GetPassengerCarryMode() == ETTMPassengerCarryMode::None, TEXT("carry: the carrier is back to None"));
					Results.Add(FString::Printf(TEXT("carry %.0fcm/s of %.0f, gap %.0fcm, end %s at depth %.0f"), MaxCarrySpeed, WalkMax,
						MaxShoulderGap, TTMCrewBody::CarryEndName(LastEnd), Depth(B->GetActorLocation())));
					Next(ECrewBodyTestStep::SetDownStart, Now);
				}
				break;

			case ECrewBodyTestStep::SetDownStart:
				if (Once(1))
				{
					Place(*B, BodySpot, In2D);
				}
				if (In > 1.0 && Once(2))
				{
					Place(*H, B->GetActorLocation() - DoorOut * 90.0f + FVector(0.0f, 0.0f, StandHalfHeight - HalfHeightOf(B)), In2D);
				}
				if (In > 1.5 && Once(4))
				{
					Check(TTMCrewBody::BeginCrewCarry(H, B), TEXT("setdown: lifted again"));
					CarryEnds = 0;
				}
				if (In > 2.5)
				{
					Check(TTMCrewBody::EndCrewCarry(B, TTMCrewBody::ECarryEnd::SetDown), TEXT("setdown: EndCrewCarry"));
					Next(ECrewBodyTestStep::SetDown, Now);
				}
				break;

			case ECrewBodyTestStep::SetDown:
				if (In > 1.5)
				{
					const FVector Rel = B->GetActorLocation() - H->GetActorLocation();
					const float Ahead = static_cast<float>(FVector::DotProduct(Rel, H->GetActorForwardVector()));
					Check(!TTMCrewBody::IsBeingCarried(B) && B->GetAttachParentActor() == nullptr, TEXT("setdown: off the shoulder, detached"));
					Check(Ahead > 30.0f, FString::Printf(TEXT("setdown: in front of the carrier (%.0f cm ahead)"), Ahead));
					Check(BM->IsMovingOnGround(), TEXT("setdown: on the floor"));
					Check(CarryEnds == 1 && LastEnd == TTMCrewBody::ECarryEnd::SetDown, TEXT("setdown: OnCrewCarryEnded SetDown once"));
					Results.Add(FString::Printf(TEXT("setdown %.0fcm ahead"), Ahead));
					Next(ECrewBodyTestStep::TossStart, Now);
				}
				break;

			case ECrewBodyTestStep::TossStart:
				if (Once(1))
				{
					Place(*H, B->GetActorLocation() - In2D * 90.0f + FVector(0.0f, 0.0f, StandHalfHeight - HalfHeightOf(B)), In2D);
				}
				if (In > 0.5 && Once(2))
				{
					Check(TTMCrewBody::BeginCrewCarry(H, B), TEXT("toss: lifted again"));
				}
				if (In > 1.5)
				{
					Check(TTMCrewBody::EndCrewCarry(B, TTMCrewBody::ECarryEnd::Toss, In2D), TEXT("toss: EndCrewCarry"));
					Mark = B->GetActorLocation();
					MaxCarrySpeed = 0.0f;
					Next(ECrewBodyTestStep::Toss, Now);
				}
				break;

			case ECrewBodyTestStep::Toss:
				MaxCarrySpeed = FMath::Max(MaxCarrySpeed, FlatSpeed(B));
				if (In > 2.0)
				{
					// It flies off, and comes to rest about 1.5 m from the carrier (the plan), not sliding on
					const float Flew = static_cast<float>(FVector::Dist2D(Mark, B->GetActorLocation()));
					const float FromCarrier = static_cast<float>(FVector::Dist2D(H->GetActorLocation(), B->GetActorLocation()));
					Check(MaxCarrySpeed > 150.0f && Flew > 30.0f && FromCarrier > CrewBodyTestTossRestMinCm && FromCarrier < CrewBodyTestTossRestMaxCm,
						FString::Printf(TEXT("toss: %.0f cm/s, flew %.0f cm, at rest %.0f cm from the carrier (want %.0f..%.0f)"), MaxCarrySpeed, Flew,
							FromCarrier, CrewBodyTestTossRestMinCm, CrewBodyTestTossRestMaxCm));
					Results.Add(FString::Printf(TEXT("toss %.0fcm/s flew %.0fcm, rest %.0fcm from the carrier"), MaxCarrySpeed, Flew, FromCarrier));
					TTMCrewBody::SetBodyState(B, TTMCrewBody::EBodyState::Waking, TEXT("CrewBodyTest"));
					Next(ECrewBodyTestStep::Waking, Now);
				}
				break;

			case ECrewBodyTestStep::Waking:
				if (Once(1))
				{
					// The host out of the body's way (it walks inward for the woozy check), toward the door
					Place(*H, BodySpot + DoorOut * 120.0f, In2D);
					Place(*B, BodySpot, In2D);
				}
				if (In > 1.5)
				{
					Check(HalfHeightOf(B) > StandHalfHeight - 5.0f, FString::Printf(TEXT("waking: stood up (half height %.0f)"), HalfHeightOf(B)));
					Check(FlatSpeed(B) < 20.0f, FString::Printf(TEXT("waking: still no input (%.0f cm/s)"), FlatSpeed(B)));
					TTMCrewBody::SetBodyState(B, TTMCrewBody::EBodyState::Normal, TEXT("CrewBodyTest"));
					TTMCrewBody::SetWoozyFactor(B, 0.5f);
					Place(*B, BodySpot, In2D);
					HalfSpeed = 0.0f;
					Next(ECrewBodyTestStep::WoozyHalf, Now);
				}
				break;

			case ECrewBodyTestStep::WoozyHalf:
				if (In > 0.8 && In < 2.0)
				{
					HalfSpeed = FMath::Max(HalfSpeed, FlatSpeed(B));
				}
				if (In > 2.2)
				{
					TTMCrewBody::SetWoozyFactor(B, 1.0f);
					Place(*B, BodySpot, In2D);
					FullSpeed = 0.0f;
					Next(ECrewBodyTestStep::WoozyFull, Now);
				}
				break;

			case ECrewBodyTestStep::WoozyFull:
				if (In > 0.8 && In < 2.0)
				{
					FullSpeed = FMath::Max(FullSpeed, FlatSpeed(B));
				}
				if (In > 2.2)
				{
					const float Ratio = FullSpeed > 1.0f ? HalfSpeed / FullSpeed : 0.0f;
					Check(FullSpeed > 100.0f && Ratio > 0.4f && Ratio < 0.6f,
						FString::Printf(TEXT("woozy: %.0f cm/s vs %.0f cm/s normal (x%.2f, want about x0.5)"), HalfSpeed, FullSpeed, Ratio));
					Results.Add(FString::Printf(TEXT("woozy %.0f/%.0f cm/s"), HalfSpeed, FullSpeed));
					// The low ceiling: the body lies down first (the slab goes in over a lying capsule), once the owner has taken
					// this teleport (its correction is not the blackout's)
					Place(*B, BodySpot, In2D);
					bCeilingCrouched = false;
					Next(ECrewBodyTestStep::CeilingLie, Now);
				}
				break;

			case ECrewBodyTestStep::CeilingLie:
				if (In > 0.6 && Once(1))
				{
					TTMCrewBody::SetLimp(B, true, TEXT("CrewBodyTest ceiling"));
				}
				if (In > 1.8 && Once(2))
				{
					UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
					const float Floor = static_cast<float>(B->GetActorLocation().Z - HalfHeightOf(B));
					const FVector Centre = FVector(B->GetActorLocation().X, B->GetActorLocation().Y, Floor + CrewBodyTestCeilingUnderCm + 10.0f)
						+ In2D * (0.5f * CrewBodyTestCeilingLongCm - CrewBodyTestCeilingBehindCm);
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					AStaticMeshActor* Slab = Cube ? W->SpawnActor<AStaticMeshActor>(Centre, In2D.Rotation(), Params) : nullptr;
					if (Slab && Slab->GetStaticMeshComponent())
					{
						Slab->SetMobility(EComponentMobility::Movable);
						Slab->SetReplicates(true);
						Slab->SetReplicateMovement(true);
						Slab->GetStaticMeshComponent()->SetIsReplicated(true);
						Slab->GetStaticMeshComponent()->SetStaticMesh(Cube);
						Slab->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
						Slab->SetActorScale3D(FVector(CrewBodyTestCeilingLongCm, CrewBodyTestCeilingWideCm, 20.0f) / 100.0f);
						Ceiling = Slab;
					}
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST ceiling slab %s at %s (underside %.0f cm over the floor), body half height %.0f"),
						*GetNameSafe(Slab), *Centre.ToCompactString(), CrewBodyTestCeilingUnderCm, HalfHeightOf(B));
				}
				if (In > 2.6)
				{
					// Awake under the slab: it cannot stand, and its owner (holding W) walks on crouched
					TTMCrewBody::SetLimp(B, false, TEXT("CrewBodyTest ceiling"));
					Next(ECrewBodyTestStep::CeilingWake, Now);
				}
				break;

			case ECrewBodyTestStep::CeilingWake:
				bCeilingCrouched |= B->bIsCrouched && !TTMCrewBody::IsLimp(B);
				// The blackout once the last ragdoll has blended out and the body walks crouched (or the setup failed)
				if ((In > 0.6 && B->bIsCrouched && FlatSpeed(B) > 100.0f && B->GetMesh() && !B->GetMesh()->IsSimulatingPhysics()) || In > 3.0)
				{
					Check(Ceiling.IsValid() && B->bIsCrouched && TTMCrewBody::GetBodyState(B) == TTMCrewBody::EBodyState::Normal,
						FString::Printf(TEXT("ceiling: awake and crouched under the slab (crouched %d, walking %.0f cm/s, ragdoll %d)"), B->bIsCrouched ? 1 : 0,
							FlatSpeed(B), B->GetMesh() && B->GetMesh()->IsSimulatingPhysics() ? 1 : 0));
					TTMCrewBody::SetLimp(B, true, TEXT("CrewBodyTest ceiling blackout"));
					LimpMark = B->GetActorLocation();
					RagdollOnAt = -1.0;
					Next(ECrewBodyTestStep::CeilingLimp, Now);
				}
				break;

			case ECrewBodyTestStep::CeilingLimp:
				if (RagdollOnAt < 0.0 && B->GetMesh() && B->GetMesh()->IsSimulatingPhysics())
				{
					RagdollOnAt = In;
					RagdollMark = B->GetActorLocation();
				}
				if (In > 2.0)
				{
					const float AfterLimp = static_cast<float>(FVector::Dist2D(LimpMark, B->GetActorLocation()));
					const float AfterRagdoll = RagdollOnAt >= 0.0 ? static_cast<float>(FVector::Dist2D(RagdollMark, B->GetActorLocation())) : -1.0f;
					Check(RagdollOnAt >= 0.0 && AfterRagdoll < CrewBodyTestBlackoutSlideCm,
						FString::Printf(TEXT("ceiling blackout (crouched at the start): the capsule ran %.0f cm after the limp; the ragdoll came on %.2f s in, and the capsule moved %.0f cm after that (want < %.0f: not dragged)"),
							AfterLimp, RagdollOnAt, AfterRagdoll, CrewBodyTestBlackoutSlideCm));
					Results.Add(FString::Printf(TEXT("ceiling ran %.0fcm after the limp, %.0fcm after the ragdoll"), AfterLimp, AfterRagdoll));
					if (AStaticMeshActor* Slab = Ceiling.Get())
					{
						Slab->Destroy();
					}
					TTMCrewBody::SetLimp(B, false, TEXT("CrewBodyTest ceiling"));
					Next(ECrewBodyTestStep::CeilingDone, Now);
				}
				break;

			case ECrewBodyTestStep::CeilingDone:
				// The ragdoll blended out first, so the no-controller fall below starts as it always did
				if ((In > 1.0 && B->GetMesh() && !B->GetMesh()->IsSimulatingPhysics()) || In > 3.0)
				{
					// No controller: V3 unpossesses the dead
					if (APlayerController* PC = BodyPC.Get())
					{
						PC->UnPossess();
					}
					TTMCrewBody::SetLimp(B, true, TEXT("CrewBodyTest no controller"));
					Place(*B, BodySpot + FVector(0.0f, 0.0f, 80.0f), In2D);
					Mark = B->GetActorLocation();
					SettleFastAt = Now;
					SettleFastest = 0.0f;
					Next(ECrewBodyTestStep::NoControl, Now);
				}
				break;

			case ECrewBodyTestStep::NoControl:
				SettleSample(B, Now);
				if (In > 2.0)
				{
					SettleReport(B, StepAt, TEXT("standing"));
					const float Fell = static_cast<float>(Mark.Z - B->GetActorLocation().Z);
					Check(B->GetController() == nullptr, TEXT("nocontrol: no controller"));
					Check(Fell > 60.0f && BM->IsMovingOnGround(), FString::Printf(TEXT("nocontrol: fell %.0f cm to the floor"), Fell));
					Place(*H, B->GetActorLocation() - In2D * 90.0f + FVector(0.0f, 0.0f, StandHalfHeight - HalfHeightOf(B)), In2D);
					Results.Add(FString::Printf(TEXT("nocontrol fell %.0fcm"), Fell));
					Next(ECrewBodyTestStep::NoControlCarry, Now);
				}
				break;

			case ECrewBodyTestStep::NoControlCarry:
				if (In > 0.5 && Once(1))
				{
					Check(TTMCrewBody::BeginCrewCarry(H, B), TEXT("nocontrol: lifted"));
				}
				if (In > 1.5 && Once(2))
				{
					Check(TTMCrewBody::EndCrewCarry(B, TTMCrewBody::ECarryEnd::SetDown), TEXT("nocontrol: set down"));
				}
				if (In > 3.0)
				{
					Check(BM->IsMovingOnGround() && !TTMCrewBody::IsBeingCarried(B), TEXT("nocontrol: on the floor after the set-down"));
					// V3 MissionStart, as UCrewLossSubsystem::ServerRepossessBody does it: reset the body (limp off, a fresh
					// spot), then possess, in one frame. The host steps aside so the owner can walk in
					TTMCrewBody::SetLimp(B, false, TEXT("CrewBodyTest repossess"));
					Place(*H, HostSpot + FVector::CrossProduct(FVector::UpVector, In2D) * 150.0f + FVector(0.0f, 0.0f, StandHalfHeight - HalfHeightOf(H)), In2D);
					Place(*B, BodySpot + FVector(0.0f, 0.0f, 20.0f), In2D);
					if (APlayerController* PC = BodyPC.Get())
					{
						PC->Possess(B);
						PC->SetControlRotation(In2D.Rotation());
						PC->ClientSetRotation(In2D.Rotation(), true);
					}
					Next(ECrewBodyTestStep::Repossess, Now);
				}
				break;

			case ECrewBodyTestStep::Repossess:
				if (In > 1.0 && Once(1))
				{
					Check(B->GetController() == BodyPC.Get() && BodyPC.IsValid(), TEXT("repossess: the controller has its body back"));
					Check(!BM->bRunPhysicsWithNoController && !B->bIsCrouched && !TTMCrewBody::IsLimp(B),
						FString::Printf(TEXT("repossess: standing, normal, no-controller physics off (%d, crouched %d)"), BM->bRunPhysicsWithNoController ? 1 : 0, B->bIsCrouched ? 1 : 0));
				}
				if (In > CrewBodyTestRepossessSeconds + 1.0)
				{
					Results.Add(FString::Printf(TEXT("repossess walked to %.0fcm/s"), FlatSpeed(B)));
					CycleIndex = 0;
					Next(ECrewBodyTestStep::CycleWalk, Now);
				}
				break;

			case ECrewBodyTestStep::CycleWalk:
				if (Once(1))
				{
					// The owner walks (holding W) toward the door from deep in the hold, slowed so it stays inside
					TTMCrewBody::SetWoozyFactor(B, CrewBodyTestCycleWoozy);
					Place(*H, HostSpot + FVector::CrossProduct(FVector::UpVector, In2D) * 150.0f + FVector(0.0f, 0.0f, StandHalfHeight - HalfHeightOf(H)), In2D);
					Place(*B, DoorCentre - DoorOut * 700.0f, DoorOut);
				}
				if (In > CrewBodyTestCycleWalkSeconds)
				{
					// ServerBeginSpectatingNow then a revive (ServerRepossessBody), or BodyUnpossess twice: the owner's moves
					// from before the unpossess are still on their way
					APlayerController* PC = BodyPC.Get();
					const FNetworkPredictionData_Server_Character* StampData = BM->HasPredictionData_Server() ? BM->GetPredictionData_Server_Character() : nullptr;
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST fast re-possess %d: unpossess%s (server stamp %.3f)"), CycleIndex,
						CycleIndex == 0 ? TEXT(" and possess in one frame") : TEXT(", the possess follows"), StampData ? StampData->CurrentClientTimeStamp : -1.0f);
					if (PC)
					{
						PC->UnPossess();
						if (CycleIndex == 0)
						{
							PC->Possess(B);
						}
					}
					Next(CycleIndex == 0 ? ECrewBodyTestStep::CycleCheck : ECrewBodyTestStep::CycleGap, Now);
				}
				break;

			case ECrewBodyTestStep::CycleGap:
				if (In > CrewBodyTestCycleGapSeconds)
				{
					if (APlayerController* PC = BodyPC.Get())
					{
						PC->Possess(B);
					}
					Next(ECrewBodyTestStep::CycleCheck, Now);
				}
				break;

			case ECrewBodyTestStep::CycleCheck:
				if (In > CrewBodyTestCycleFromSeconds && Once(1))
				{
					CycleMark = B->GetActorLocation();
				}
				if (In > CrewBodyTestCycleToSeconds)
				{
					const float Moved = static_cast<float>(FVector::Dist2D(CycleMark, B->GetActorLocation()));
					const FNetworkPredictionData_Server_Character* StampData = BM->HasPredictionData_Server() ? BM->GetPredictionData_Server_Character() : nullptr;
					Check(B->GetController() == BodyPC.Get() && BodyPC.IsValid() && Moved > CrewBodyTestCycleMinCm,
						FString::Printf(TEXT("fast re-possess %d (%s): the server's body walked %.0f cm from +%.1f to +%.1f s after it (want > %.0f: the owner's new moves run); server stamp %.3f"),
							CycleIndex, CycleIndex == 0 ? TEXT("one frame") : TEXT("0.1 s apart"), Moved, CrewBodyTestCycleFromSeconds, CrewBodyTestCycleToSeconds,
							CrewBodyTestCycleMinCm, StampData ? StampData->CurrentClientTimeStamp : -1.0f));
					Results.Add(FString::Printf(TEXT("cycle%d walked %.0fcm"), CycleIndex, Moved));
					++CycleIndex;
					if (CycleIndex < 2)
					{
						Next(ECrewBodyTestStep::CycleWalk, Now);
					}
					else
					{
						Next(ECrewBodyTestStep::CullStart, Now);
					}
				}
				break;

			case ECrewBodyTestStep::CullStart:
				{
					// Dead, spectating a crewmate more than the cull distance from the body: unpossessed, viewing the host, and
					// the body out of the owner's relevancy (its cull distance cut to 1 cm) until its copy there is destroyed
					APlayerController* PC = BodyPC.Get();
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWTEST cull: unpossess, the owner views the host, the body's cull distance 1 cm"));
					if (PC)
					{
						PC->UnPossess();
						PC->SetViewTarget(H);
					}
					CullSavedDistSq = B->GetNetCullDistanceSquared();
					B->SetNetCullDistanceSquared(1.0f);
					B->ForceNetUpdate();
					Next(ECrewBodyTestStep::CullGone, Now);
				}
				break;

			case ECrewBodyTestStep::CullGone:
				{
					APlayerController* PC = BodyPC.Get();
					UNetConnection* Conn = PC ? PC->GetNetConnection() : nullptr;
					const bool bGone = Conn && !Conn->FindActorChannelRef(TWeakObjectPtr<AActor>(B));
					if (bGone || In > CrewBodyTestCullGoneSeconds)
					{
						Check(bGone, FString::Printf(TEXT("cull: the owner's copy of the body is gone (its channel closed, +%.1f s)"), In));
						// ServerRepossessBody's reset (a fresh spot deep in the hold) while the owner has no copy: its fresh copy
						// comes in there
						Place(*B, DoorCentre - DoorOut * 700.0f, DoorOut);
						B->SetNetCullDistanceSquared(CullSavedDistSq);
						B->ForceNetUpdate();
						CullBackAt = -1.0;
						Next(ECrewBodyTestStep::CullBack, Now);
					}
				}
				break;

			case ECrewBodyTestStep::CullBack:
				{
					APlayerController* PC = BodyPC.Get();
					UNetConnection* Conn = PC ? PC->GetNetConnection() : nullptr;
					if (CullBackAt < 0.0 && Conn && Conn->FindActorChannelRef(TWeakObjectPtr<AActor>(B)))
					{
						CullBackAt = Now;
					}
					if ((CullBackAt >= 0.0 && Now - CullBackAt > CrewBodyTestCullBackSeconds) || In > CrewBodyTestCullGoneSeconds)
					{
						Check(CullBackAt >= 0.0, FString::Printf(TEXT("cull: the owner has a fresh copy of the body (+%.1f s)"), CullBackAt >= 0.0 ? CullBackAt - StepAt : -1.0));
						// ServerRepossessBody: possess (the body was reset while culled)
						if (PC)
						{
							PC->Possess(B);
							PC->SetControlRotation(DoorOut.Rotation());
							PC->ClientSetRotation(DoorOut.Rotation(), true);
						}
						Next(ECrewBodyTestStep::CullCheck, Now);
					}
				}
				break;

			case ECrewBodyTestStep::CullCheck:
				if (In > CrewBodyTestCycleFromSeconds && Once(1))
				{
					CycleMark = B->GetActorLocation();
				}
				if (In > CrewBodyTestCycleToSeconds)
				{
					const float Moved = static_cast<float>(FVector::Dist2D(CycleMark, B->GetActorLocation()));
					const FNetworkPredictionData_Server_Character* StampData = BM->HasPredictionData_Server() ? BM->GetPredictionData_Server_Character() : nullptr;
					Check(B->GetController() == BodyPC.Get() && BodyPC.IsValid() && Moved > CrewBodyTestCycleMinCm,
						FString::Printf(TEXT("cull re-possess: the server's body walked %.0f cm from +%.1f to +%.1f s after it (want > %.0f: the fresh copy's moves run); server stamp %.3f"),
							Moved, CrewBodyTestCycleFromSeconds, CrewBodyTestCycleToSeconds, CrewBodyTestCycleMinCm, StampData ? StampData->CurrentClientTimeStamp : -1.0f));
					Results.Add(FString::Printf(TEXT("cull walked %.0fcm"), Moved));
					TTMCrewBody::SetWoozyFactor(B, 1.0f);
					Next(bCycleOnly ? ECrewBodyTestStep::Finish : ECrewBodyTestStep::RingStart, Now);
				}
				break;

			case ECrewBodyTestStep::RingStart:
				{
					// V4 ring: the body floats outside the rear door (as the CrewEject debug command puts it there), the host
					// waits inside, and the ring is launched at the body
					for (TActorIterator<ALifeRingReel> It(W); It; ++It)
					{
						TestReel = *It;
						TestRing = It->GetRing();
						break;
					}
					ALifeRing* Ring = TestRing.Get();
					if (!Ring)
					{
						Check(false, TEXT("ring: no life ring reel in the level"));
						Next(ECrewBodyTestStep::Finish, Now);
						break;
					}
					Place(*H, HostSpot + FVector(0.0f, 0.0f, StandHalfHeight - HalfHeightOf(H)), -In2D);
					B->TeleportTo(DoorCentre + DoorOut * CrewBodyTestRingOutCm, (-DoorOut).Rotation(), false, true);
					TTMEvaPhysicsBridge::EnterFloat(B);
					BM->Velocity = FVector::ZeroVector;
					const FVector From = DoorCentre + DoorOut * 60.0f;
					Ring->ServerDebugLaunch(From, (B->GetActorLocation() - From).GetSafeNormal() * CrewBodyTestRingLaunchCmS);
					Next(ECrewBodyTestStep::RingCatch, Now);
				}
				break;

			case ECrewBodyTestStep::RingCatch:
			{
				ALifeRing* Ring = TestRing.Get();
				if (Ring && Ring->GetHeldPerson() == B && BM->GetLifeRingHold() == Ring)
				{
					Check(true, FString::Printf(TEXT("ring: the body caught the ring after %.1f s"), In));
					// Death on the ring: limp, then V3 unpossesses the dead (spectating)
					TTMCrewBody::SetLimp(B, true, TEXT("CrewBodyTest ring"));
					if (APlayerController* PC = BodyPC.Get())
					{
						PC->UnPossess();
					}
					Next(ECrewBodyTestStep::RingDead, Now);
				}
				else if (In > 8.0)
				{
					Check(false, FString::Printf(TEXT("ring: no catch in 8 s (ring %s holds %s, body floating %d at %s)"), *GetNameSafe(Ring),
						*GetNameSafe(Ring ? Ring->GetHeldPerson() : nullptr), BM->IsFloating() ? 1 : 0, *B->GetActorLocation().ToCompactString()));
					Next(ECrewBodyTestStep::Finish, Now);
				}
				break;
			}

			case ECrewBodyTestStep::RingDead:
			{
				ALifeRing* Ring = TestRing.Get();
				ALifeRingReel* Reel = TestReel.Get();
				if (In > 2.5)
				{
					const bool bHeld = Ring && Ring->GetHeldPerson() == B && BM->GetLifeRingHold() == Ring;
					Check(!B->GetController() && bHeld && BM->IsOutside(),
						FString::Printf(TEXT("ring: unpossessed (controller %s) and limp, still on the ring (holds %s, outside %d)"),
							*GetNameSafe(B->GetController()), *GetNameSafe(Ring ? Ring->GetHeldPerson() : nullptr), BM->IsOutside() ? 1 : 0));
					if (!bHeld || !Reel)
					{
						Next(ECrewBodyTestStep::Finish, Now);
						break;
					}
					bRingDropped = false;
					RingStartGap = static_cast<float>(FVector::Dist(B->GetActorLocation(), Reel->GetRopeAnchor()));
					RingMinGap = RingStartGap;
					Reel->SetDebugReel(true);
					Next(ECrewBodyTestStep::RingReel, Now);
				}
				break;
			}

			case ECrewBodyTestStep::RingReel:
			{
				ALifeRing* Ring = TestRing.Get();
				ALifeRingReel* Reel = TestReel.Get();
				const bool bOutside = BM->IsOutside();
				// Let go of while still outside: the bug (the reel brings in an empty ring)
				bRingDropped |= bOutside && (!Ring || Ring->GetHeldPerson() != B);
				if (Reel)
				{
					RingMinGap = FMath::Min(RingMinGap, static_cast<float>(FVector::Dist(B->GetActorLocation(), Reel->GetRopeAnchor())));
				}
				const float Closer = RingStartGap - RingMinGap;
				if (!bOutside || bRingDropped || In > CrewBodyTestRingReelSeconds)
				{
					Check(!bRingDropped && (!bOutside || Closer >= CrewBodyTestRingReelMinCm),
						FString::Printf(TEXT("ring: reeled in %.0f cm in %.1f s, %s%s"), Closer, In, bOutside ? TEXT("still outside") : TEXT("back inside"),
							bRingDropped ? TEXT(", LET GO OF while outside") : TEXT("")));
					Results.Add(FString::Printf(TEXT("ring reeled %.0fcm %s"), Closer, bOutside ? TEXT("outside") : TEXT("inside")));
					if (Reel)
					{
						Reel->SetDebugReel(false);
					}
					Next(ECrewBodyTestStep::Finish, Now);
				}
				break;
			}

			case ECrewBodyTestStep::Finish:
				if (In > 1.0)
				{
					Finish(TEXT("done"));
				}
				break;
			}
			return !bFinished;
		}
	};

	void CrewBodyTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		bool bQuit = false;
		bool bServer = true;
		bool bCycleOnly = false;
		for (const FString& Arg : Args)
		{
			bQuit |= Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase);
			bServer &= !Arg.Equals(TEXT("client"), ESearchCase::IgnoreCase);
			bCycleOnly |= Arg.Equals(TEXT("cycle"), ESearchCase::IgnoreCase);
		}
		if (World)
		{
			FCrewBodyTestRun::Active() = MakeUnique<FCrewBodyTestRun>(World, bServer, bQuit, bCycleOnly);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GCrewBodyTestCommand(
		TEXT("ttm.CrewBodyTest"),
		TEXT("V2 headless limp body and carry test: ttm.CrewBodyTest server|client [cycle] [quit] (cycle: only the fast re-possess). Logs CREWTEST / CREWWATCH lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CrewBodyTestCommand));

	// =================================================================================================================
	// ttm.CrewFallLoop [falls, default 30] [server|client] [nofix] [quit]: many falls in one session. With no role the
	// host's own body runs; with server the client's body does (a second process runs ttm.CrewFallLoop client, which holds
	// W and logs its own copy of each end pose). server watch: a third process (ttm.CrewFallLoop watch) watches the body as
	// a simulated proxy; the first fall stays down until it has joined (a late joiner: its copy starts from the animated
	// pose, and is kicked like any fall), and it logs its copy of every fall (the ragdoll's start, the capsule's travel after
	// it, the end pose). server watch rejoin<N>: every N falls the watcher is sent away and back (ClientTravel) as the body
	// goes down, and that fall stays down until 6 s after it is in again: a late join each time. The body sprints across the hold in a different direction each time, goes
	// limp at a random point of the run, and its ragdoll's end pose is checked once at rest: hips under
	// CrewFallLoopPelvisMaxCm off the floor, the head not below the hips by more than CrewFallLoopHeadBelowMaxCm, not face
	// down, and at rest within CrewFallLoopRestSeconds. nofix sets RagdollKneelPushAccel 0 (the kneel fix off) for a
	// baseline; kneel holds each body in the knee-chest slump for a moment (CrewFallLoopHoldKneel) before letting go. One line: CREWFALL PASS|FAIL <n> falls, <k> kneeling, <f> face down, <s> slow; settle min/mean/max.

	constexpr float CrewFallLoopPelvisMaxCm = 25.0f;
	constexpr float CrewFallLoopHeadBelowMaxCm = 12.0f;
	constexpr float CrewFallLoopFaceDownZ = -0.3f;
	constexpr double CrewFallLoopRestSeconds = 4.0;
	constexpr float CrewFallLoopRestBoneCmS = 30.0f;
	/** The verdict: at most this share of falls bad (kneeling, face down or slow; each fall counted once). R2 measured
	 *  2 in 150 (1.3%): at 60 falls that passes about 99 times in 100, and the 8% seen after the fall-side seed broke
	 *  fails about 70 times in 100. Fewer than 20 falls: none allowed. */
	constexpr float CrewFallLoopBadShareMax = 0.05f;

	/** kneel: for this long (s) after going limp the hips are held up and the chest pushed down (the knee-chest slump the
	 *  fix has to get out of), then let go. */
	constexpr double CrewFallLoopKneelHoldSeconds = 1.3;
	constexpr float CrewFallLoopKneelHipsCm = 50.0f;

	void CrewFallLoopHoldKneel(ACharacter& C)
	{
		USkeletalMeshComponent* Mesh = C.GetMesh();
		const UCapsuleComponent* Capsule = C.GetCapsuleComponent();
		if (!Mesh || !Capsule)
		{
			return;
		}
		const float Floor = static_cast<float>(Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight());
		for (FBodyInstance* Body : Mesh->Bodies)
		{
			const FName Bone = Body && Body->BodySetup.IsValid() ? Body->BodySetup->BoneName : NAME_None;
			if (Bone == NAME_None || !Body->IsInstanceSimulatingPhysics())
			{
				continue;
			}
			const FVector At = Body->GetUnrealWorldTransform().GetLocation();
			const FVector Vel = Body->GetUnrealWorldVelocity();
			if (Bone == TEXT("pelvis"))
			{
				// A stiff spring to the hips' kneel height, flat speed damped (the hips stay over the knees)
				const float Up = (Floor + CrewFallLoopKneelHipsCm - static_cast<float>(At.Z)) * 400.0f - static_cast<float>(Vel.Z) * 40.0f;
				Body->AddForce(FVector(-Vel.X * 8.0f, -Vel.Y * 8.0f, Up + 980.0f), true, true);
			}
			else if (Bone == TEXT("head") || Bone == TEXT("spine_03") || Bone == TEXT("neck_01"))
			{
				Body->AddForce(FVector(0.0f, 0.0f, -1500.0f), true, true);
			}
		}
	}

	struct FCrewFallLoopPose
	{
		FVector Pelvis = FVector::ZeroVector;
		float PelvisUp = 0.0f;
		float HeadBelow = 0.0f;
		float FrontZ = 0.0f;
		float FromCapsule = 0.0f;
	};

	float CrewFallLoopFastestBone(const ACharacter* C)
	{
		const USkeletalMeshComponent* Mesh = C ? C->GetMesh() : nullptr;
		float Fastest = 0.0f;
		for (const FBodyInstance* Body : Mesh ? Mesh->Bodies : TArray<FBodyInstance*>())
		{
			if (Body && Body->IsValidBodyInstance() && Body->IsInstanceSimulatingPhysics())
			{
				Fastest = FMath::Max(Fastest, static_cast<float>(Body->GetUnrealWorldVelocity().Size()));
			}
		}
		return Fastest;
	}

	FCrewFallLoopPose CrewFallLoopMeasure(const ACharacter& C)
	{
		FCrewFallLoopPose Pose;
		const USkeletalMeshComponent* Mesh = C.GetMesh();
		const UCapsuleComponent* Capsule = C.GetCapsuleComponent();
		if (!Mesh || !Capsule)
		{
			return Pose;
		}
		Pose.Pelvis = Mesh->GetSocketLocation(TEXT("pelvis"));
		const FVector Head = Mesh->GetSocketLocation(TEXT("head"));
		const FVector Right = Mesh->GetSocketLocation(TEXT("thigh_r")) - Mesh->GetSocketLocation(TEXT("thigh_l"));
		Pose.FrontZ = static_cast<float>(FVector::CrossProduct(Right, Head - Pose.Pelvis).GetSafeNormal().Z);
		Pose.PelvisUp = static_cast<float>(Pose.Pelvis.Z - (Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight()));
		Pose.HeadBelow = static_cast<float>(Pose.Pelvis.Z - Head.Z);
		Pose.FromCapsule = static_cast<float>(FVector::Dist2D(Pose.Pelvis, C.GetActorLocation()));
		return Pose;
	}

	class FCrewFallLoopRun
	{
	public:
		enum class ERole : uint8 { Host, Server, Client, Watch };

		FCrewFallLoopRun(UWorld* InWorld, int32 InFalls, ERole InRole, bool bInNoFix, bool bInForceKneel, bool bInQuit, bool bInWatched, int32 InRejoinEvery)
			: World(InWorld), Falls(InFalls), Role(InRole), bNoFix(bInNoFix), bForceKneel(bInForceKneel), bQuit(bInQuit), bWatched(bInWatched),
			RejoinEvery(InRejoinEvery)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FCrewFallLoopRun::Tick));
			UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL started: %d falls, %s%s%s%s"), Falls,
				Role == ERole::Host ? TEXT("the host's body") : Role == ERole::Server ? TEXT("the client's body (server)")
					: Role == ERole::Watch ? TEXT("watcher") : TEXT("client"),
				bNoFix ? TEXT(", kneel fix OFF") : TEXT(""), bForceKneel ? TEXT(", forced kneel") : TEXT(""), bWatched ? TEXT(", with a watcher") : TEXT(""));
		}
		~FCrewFallLoopRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }
		static TUniquePtr<FCrewFallLoopRun>& Active() { static TUniquePtr<FCrewFallLoopRun> Run; return Run; }

	private:
		TWeakObjectPtr<UWorld> World;
		int32 Falls = 30;
		ERole Role = ERole::Host;
		bool bNoFix = false;
		bool bForceKneel = false;
		bool bQuit = false;
		bool bWatched = false;
		// Server with a watcher: every this many falls the watcher is sent away and back (ClientTravel) while the body lies,
		// so it is a late joiner again (0: it joins once, at the first fall)
		int32 RejoinEvery = 0;
		TWeakObjectPtr<APlayerController> WatcherPC;
		TWeakObjectPtr<APlayerController> OldWatcherPC;
		bool bRejoinFall = false;
		// The watcher: the world it watches in (a rejoin is a new one), and whether the fall it was watching when it left
		// was not logged yet (the late copy in the new world is the same fall, so it keeps its number)
		TWeakObjectPtr<UWorld> WatchWorld;
		bool bWatchReuseNumber = false;
		FTSTicker::FDelegateHandle Handle;
		enum class EPhase : uint8 { Wait, Run, Fall, Wake } Phase = EPhase::Wait;
		// Server with a watcher: when the watcher's client had its pawn (-1 not yet)
		double WatcherAt = -1.0;
		// The watcher: its copy of each limp body (a simulated proxy)
		struct FWatchedBody
		{
			bool bLimp = false;
			bool bLogged = false;
			bool bLate = false;
			int32 Num = 0;
			double LimpAt = 0.0;
			double FastAt = 0.0;
			double RagdollAt = -1.0;
			FVector RagdollMark = FVector::ZeroVector;
			float MovedAfter = 0.0f;
		};
		TMap<TWeakObjectPtr<ACharacter>, FWatchedBody> Watched;
		double PhaseAt = -1.0;
		double FastAt = 0.0;
		float RunSeconds = 1.0f;
		int32 Done = 0;
		int32 Kneel = 0;
		int32 FaceDown = 0;
		int32 Slow = 0;
		int32 Bad = 0;
		TArray<float> Settles;
		FVector DoorCentre = FVector::ZeroVector;
		FVector DoorOut = FVector::YAxisVector;
		FRandomStream Rand{ 1717 };
		bool bFinished = false;
		bool bMeasured = false;
		double MeasuredAt = 0.0;
		TWeakObjectPtr<ACharacter> Body;
		// The client's copy: limp now, since when its bones were last fast, logged this fall yet
		bool bClientLimp = false;
		bool bClientLogged = false;
		double ClientFastAt = 0.0;
		// This fall's frames (the ragdoll's end pose depends on the frame time): the longest and the mean (s)
		float FallDtMax = 0.0f;
		float FallDtSum = 0.0f;
		int32 FallFrames = 0;

		void Next(EPhase InPhase, double Now) { Phase = InPhase; PhaseAt = Now; }

		void Finish(const TCHAR* Why)
		{
			bFinished = true;
			float Min = 99.0f, Max = 0.0f, Sum = 0.0f;
			for (const float S : Settles) { Min = FMath::Min(Min, S); Max = FMath::Max(Max, S); Sum += S; }
			const int32 BadAllowed = Done >= 20 ? FMath::FloorToInt(CrewFallLoopBadShareMax * Done) : 0;
			const bool bPass = Done > 0 && Bad <= BadAllowed;
			UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL %s %d falls (%s), %d kneeling, %d face down, %d slow (%d bad, allowed %d); at rest after %.2f / %.2f / %.2f s (min / mean / max)"),
				bPass ? TEXT("PASS") : TEXT("FAIL"), Done, Why, Kneel, FaceDown, Slow, Bad, BadAllowed, Settles.Num() ? Min : 0.0f, Settles.Num() ? Sum / Settles.Num() : 0.0f, Max);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
		}

		bool TickClient(UWorld* W, double Now)
		{
			// Hold W along the view; once each limp body of its own is at rest, log this machine's copy of the end pose
			APlayerController* PC = W->GetFirstPlayerController();
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			if (!Me)
			{
				return true;
			}
			Me->AddMovementInput(FRotator(0.0f, PC->GetControlRotation().Yaw, 0.0f).Vector(), 1.0f);
			const bool bLimp = TTMCrewBody::IsLimp(Me);
			if (bLimp && !bClientLimp)
			{
				++Done;
				bClientLogged = false;
				PhaseAt = Now;
				ClientFastAt = Now;
			}
			bClientLimp = bLimp;
			if (bLimp && !bClientLogged)
			{
				ClientFastAt = CrewFallLoopFastestBone(Me) > CrewFallLoopRestBoneCmS ? Now : ClientFastAt;
				if ((Now - PhaseAt > 0.6 && Now - ClientFastAt > 0.5) || Now - PhaseAt > CrewFallLoopRestSeconds + 0.4)
				{
					bClientLogged = true;
					const FCrewFallLoopPose Pose = CrewFallLoopMeasure(*Me);
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL client fall %d: at rest %.2f s; pelvis %.0f cm up, head %.0f cm below it, front Z %.2f, pelvis %.0f cm from the capsule; pelvis at %s capsule at %s"),
						Done, ClientFastAt - PhaseAt, Pose.PelvisUp, Pose.HeadBelow, Pose.FrontZ, Pose.FromCapsule, *Pose.Pelvis.ToCompactString(), *Me->GetActorLocation().ToCompactString());
				}
			}
			return true;
		}

		bool TickWatch(UWorld* W, double Now)
		{
			if (W != WatchWorld.Get())
			{
				// A rejoin (or the first world): the copies here are new, and every body found lying is a late joiner's view
				for (const TPair<TWeakObjectPtr<ACharacter>, FWatchedBody>& Pair : Watched)
				{
					bWatchReuseNumber |= Pair.Value.bLimp && !Pair.Value.bLogged;
				}
				if (WatchWorld.IsValid() || Watched.Num() > 0)
				{
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL watch rejoined (a new world); the fall it left %s"),
						bWatchReuseNumber ? TEXT("was not logged yet: its late copy keeps the number") : TEXT("was logged"));
				}
				Watched.Reset();
				WatchWorld = W;
			}
			// Every other player's body here is a simulated proxy: follow each one that goes limp, log its fall once at rest
			for (TActorIterator<ACharacter> It(W); It; ++It)
			{
				ACharacter* C = *It;
				if (!C || C->GetLocalRole() != ROLE_SimulatedProxy || !C->GetMesh())
				{
					continue;
				}
				const bool bNew = !Watched.Contains(C);
				FWatchedBody& Seen = Watched.FindOrAdd(C);
				const bool bLimp = TTMCrewBody::IsLimp(C);
				if (!bLimp && Seen.bLimp && !Seen.bLogged)
				{
					// Up again before this copy came to rest: logged as never at rest (a bad fall)
					Seen.bLogged = true;
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL watch fall %d%s: ragdoll on %.2f s after the limp here, the capsule moved %.0f cm after it; at rest -1.00 s (up again first)"),
						Seen.Num, Seen.bLate ? TEXT(" (late)") : TEXT(""), Seen.RagdollAt >= 0.0 ? Seen.RagdollAt - Seen.LimpAt : -1.0, Seen.MovedAfter);
				}
				if (bLimp && !Seen.bLimp)
				{
					Seen = FWatchedBody();
					Seen.bLimp = true;
					Seen.bLate = bNew;
					Seen.Num = (bNew && bWatchReuseNumber && Done > 0) ? Done : ++Done;
					bWatchReuseNumber = false;
					Seen.LimpAt = Now;
					Seen.FastAt = Now;
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL watch limp %d: %s%s"), Seen.Num, *GetNameSafe(C),
						Seen.bLate ? TEXT(", already lying when this machine first saw it") : TEXT(""));
				}
				Seen.bLimp = bLimp;
				if (!bLimp || Seen.bLogged)
				{
					continue;
				}
				if (Seen.RagdollAt < 0.0 && C->GetMesh()->IsSimulatingPhysics())
				{
					Seen.RagdollAt = Now;
					Seen.RagdollMark = C->GetActorLocation();
				}
				if (Seen.RagdollAt >= 0.0)
				{
					Seen.MovedAfter = FMath::Max(Seen.MovedAfter, static_cast<float>(FVector::Dist2D(Seen.RagdollMark, C->GetActorLocation())));
				}
				Seen.FastAt = CrewFallLoopFastestBone(C) > CrewFallLoopRestBoneCmS ? Now : Seen.FastAt;
				if ((Seen.RagdollAt >= 0.0 && Now - Seen.LimpAt > 0.6 && Now - Seen.FastAt > 0.5) || Now - Seen.LimpAt > CrewFallLoopRestSeconds + 0.4)
				{
					Seen.bLogged = true;
					const FCrewFallLoopPose Pose = CrewFallLoopMeasure(*C);
					// What still moves at the end (a fall that never came to rest says which bone, and whether the capsule does)
					FName WatchFastBone = NAME_None;
					float WatchFastSpeed = 0.0f;
					for (const FBodyInstance* WatchBody : C->GetMesh()->Bodies)
					{
						if (WatchBody && WatchBody->IsValidBodyInstance() && WatchBody->IsInstanceSimulatingPhysics() && WatchBody->BodySetup.IsValid())
						{
							const float WatchSpeed = static_cast<float>(WatchBody->GetUnrealWorldVelocity().Size());
							WatchFastBone = WatchSpeed > WatchFastSpeed ? WatchBody->BodySetup->BoneName : WatchFastBone;
							WatchFastSpeed = FMath::Max(WatchFastSpeed, WatchSpeed);
						}
					}
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL watch fall %d%s: ragdoll on %.2f s after the limp here, the capsule moved %.0f cm after it; at rest %.2f s; pelvis %.0f cm up, head %.0f cm below it, front Z %.2f, pelvis %.0f cm from the capsule; pelvis at %s capsule at %s; fastest now %s %.0f cm/s, capsule %.0f cm/s"),
						Seen.Num, Seen.bLate ? TEXT(" (late)") : TEXT(""), Seen.RagdollAt >= 0.0 ? Seen.RagdollAt - Seen.LimpAt : -1.0, Seen.MovedAfter,
						Seen.FastAt - Seen.LimpAt, Pose.PelvisUp, Pose.HeadBelow, Pose.FrontZ, Pose.FromCapsule, *Pose.Pelvis.ToCompactString(),
						*C->GetActorLocation().ToCompactString(), *WatchFastBone.ToString(), WatchFastSpeed, C->GetVelocity().Size());
				}
			}
			return true;
		}

		/** Server with a watcher: notes when the watcher's client has its pawn (any other remote player than the body's). */
		void ServerSpotWatcher(UWorld* W, double Now)
		{
			if (!bWatched || WatcherAt >= 0.0 || !Body.IsValid())
			{
				return;
			}
			for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
			{
				APlayerController* PC = It->Get();
				if (PC && PC != OldWatcherPC.Get() && !PC->IsLocalController() && PC->GetPawn() && PC->GetPawn() != Body.Get()
					&& PC->AcknowledgedPawn == PC->GetPawn())
				{
					WatcherAt = Now;
					WatcherPC = PC;
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL watcher joined at fall %d (body %s, %s); its pawn %s at %s, %.0f cm from the body"),
						Done, *GetNameSafe(Body.Get()), TTMCrewBody::IsLimp(Body.Get()) ? TEXT("lying") : TEXT("up"), *GetNameSafe(PC->GetPawn()),
						*PC->GetPawn()->GetActorLocation().ToCompactString(), FVector::Dist(PC->GetPawn()->GetActorLocation(), Body->GetActorLocation()));
				}
			}
		}

		bool Tick(float)
		{
			if ((Role == ERole::Client || Role == ERole::Watch) && GEngine)
			{
				// The client's ExecCmds may run before it joins: follow whichever game world it is in now
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (Context.WorldType == EWorldType::Game && Context.World())
					{
						World = Context.World();
					}
				}
			}
			UWorld* W = World.Get();
			if (!W || bFinished)
			{
				return !bFinished;
			}
			const double Now = W->GetTimeSeconds();
			if (Role == ERole::Client)
			{
				return TickClient(W, Now);
			}
			if (Role == ERole::Watch)
			{
				return TickWatch(W, Now);
			}
			ServerSpotWatcher(W, Now);
			ACharacter* Me = Body.Get();
			UToTheMoonCharacterMovementComponent* Move = Me ? Cast<UToTheMoonCharacterMovementComponent>(Me->GetCharacterMovement()) : nullptr;
			if (PhaseAt < 0.0)
			{
				PhaseAt = Now;
			}
			const double In = Now - PhaseAt;
			if (Now > 900.0 || (Phase != EPhase::Wait && !Move))
			{
				Finish(Move ? TEXT("timeout") : TEXT("lost the body"));
				return false;
			}
			switch (Phase)
			{
			case EPhase::Wait:
			{
				for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PC = It->Get();
					// A client's body only once that client has the pawn (its map load can take minutes on a cold cache)
					if (!Body.IsValid() && PC && PC->IsLocalController() == (Role == ERole::Host) && Cast<ACharacter>(PC->GetPawn())
						&& (Role == ERole::Host || PC->AcknowledgedPawn == PC->GetPawn()))
					{
						Body = Cast<ACharacter>(PC->GetPawn());
					}
				}
				Me = Body.Get();
				Move = Me ? Cast<UToTheMoonCharacterMovementComponent>(Me->GetCharacterMovement()) : nullptr;
				const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(W);
				if (Move && Pull && Pull->GetRearDoorFrame(DoorCentre, DoorOut) && In > 3.0)
				{
					DoorOut = DoorOut.GetSafeNormal2D();
					if (bNoFix)
					{
						Move->RagdollKneelPushAccel = 0.0f;
					}
					Next(EPhase::Wake, Now - 10.0);
				}
				else if (In > 400.0)
				{
					Finish(TEXT("no body or no rear door"));
					return false;
				}
				break;
			}
			case EPhase::Run:
				if (Role == ERole::Host)
				{
					Me->AddMovementInput(Me->GetActorForwardVector(), 1.0f);
				}
				if (In > RunSeconds)
				{
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL limp at %.0f cm/s"), Move->Velocity.Size2D());
					TTMCrewBody::SetLimp(Me, true, TEXT("CrewFallLoop"));
					if (bWatched && RejoinEvery > 0 && Done > 0 && Done % RejoinEvery == 0 && WatcherPC.IsValid())
					{
						// This fall (Done + 1) lies while the watcher leaves and joins again: a late joiner's view of it
						UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL watcher sent to rejoin at fall %d"), Done + 1);
						WatcherPC->ClientTravel(TEXT("127.0.0.1"), TRAVEL_Absolute);
						OldWatcherPC = WatcherPC;
						WatcherPC = nullptr;
						WatcherAt = -1.0;
						bRejoinFall = true;
					}
					FastAt = Now;
					FallDtMax = 0.0f;
					FallDtSum = 0.0f;
					FallFrames = 0;
					Next(EPhase::Fall, Now);
				}
				break;
			case EPhase::Fall:
				if (bForceKneel && In < CrewFallLoopKneelHoldSeconds)
				{
					CrewFallLoopHoldKneel(*Me);
					FastAt = Now;
				}
				FastAt = CrewFallLoopFastestBone(Me) > CrewFallLoopRestBoneCmS ? Now : FastAt;
				if (!bMeasured)
				{
					FallDtMax = FMath::Max(FallDtMax, W->GetDeltaSeconds());
					FallDtSum += W->GetDeltaSeconds();
					++FallFrames;
				}
				// At rest for half a second (or out of time): the end pose
				if (!bMeasured && ((In > 0.6 && Now - FastAt > 0.5) || In > CrewFallLoopRestSeconds + 0.5))
				{
					bMeasured = true;
					MeasuredAt = Now;
					const FCrewFallLoopPose Pose = CrewFallLoopMeasure(*Me);
					const float Settle = static_cast<float>(FastAt - PhaseAt);
					const bool bKneel = Pose.PelvisUp > CrewFallLoopPelvisMaxCm || Pose.HeadBelow > CrewFallLoopHeadBelowMaxCm;
					const bool bDown = Pose.FrontZ < CrewFallLoopFaceDownZ;
					const bool bSlow = Settle > CrewFallLoopRestSeconds;
					Kneel += bKneel ? 1 : 0;
					FaceDown += bDown ? 1 : 0;
					Slow += bSlow ? 1 : 0;
					Bad += (bKneel || bDown || bSlow) ? 1 : 0;
					Settles.Add(Settle);
					++Done;
					UE_LOG(LogCargoPhysics, Display, TEXT("CREWFALL %s fall %d: ran %.2f s, at rest %.2f s; pelvis %.0f cm up, head %.0f cm below it, front Z %.2f, pelvis %.0f cm from the capsule; pelvis at %s capsule at %s; frames mean %.1f max %.1f ms%s%s%s"),
						(bKneel || bDown || bSlow) ? TEXT("FAIL") : TEXT("ok"), Done, RunSeconds, Settle, Pose.PelvisUp, Pose.HeadBelow, Pose.FrontZ, Pose.FromCapsule,
						*Pose.Pelvis.ToCompactString(), *Me->GetActorLocation().ToCompactString(),
						FallFrames > 0 ? 1000.0f * FallDtSum / FallFrames : 0.0f, 1000.0f * FallDtMax,
						bKneel ? TEXT(" KNEELING") : TEXT(""), bDown ? TEXT(" FACE DOWN") : TEXT(""), bSlow ? TEXT(" SLOW") : TEXT(""));
				}
				// The client logs its copy at its own rest: give it time before the body stands up. With a watcher, the first
				// fall stays down until it has joined (it sees a body already lying) and has had time to log it
				if (bWatched && (Done == 1 || bRejoinFall) && WatcherAt < 0.0 && In > 300.0)
				{
					Finish(TEXT("no watcher"));
					return false;
				}
				if (bMeasured && (Role == ERole::Host || Now - MeasuredAt > 2.5)
					&& (!bWatched || (Done > 1 && !bRejoinFall) || (WatcherAt >= 0.0 && Now - WatcherAt > 6.0)))
				{
					bMeasured = false;
					bRejoinFall = false;
					TTMCrewBody::SetLimp(Me, false, TEXT("CrewFallLoop"));
					Next(EPhase::Wake, Now);
				}
				break;
			case EPhase::Wake:
				if (In > 1.5)
				{
					if (Done >= Falls)
					{
						Finish(TEXT("done"));
						return false;
					}
					// A fresh run: from deep in the hold, across it in a new direction, limp somewhere in 0.6-1.4 s
					const FVector Side = FVector::CrossProduct(FVector::UpVector, DoorOut);
					const FVector Start = DoorCentre - DoorOut * Rand.FRandRange(650.0f, 750.0f) + Side * Rand.FRandRange(-60.0f, 60.0f);
					const FRotator Facing = DoorOut.RotateAngleAxis(Rand.FRandRange(-35.0f, 35.0f), FVector::UpVector).Rotation();
					Me->TeleportTo(Start + FVector(0.0f, 0.0f, 10.0f), Facing, false, Role == ERole::Host);
					Move->Velocity = FVector::ZeroVector;
					if (APlayerController* PC = Cast<APlayerController>(Me->GetController()))
					{
						PC->SetControlRotation(Facing);
						PC->ClientSetRotation(Facing, true);
					}
					RunSeconds = Rand.FRandRange(0.6f, 1.4f) + (Role == ERole::Server ? 0.2f : 0.0f);
					Next(EPhase::Run, Now);
				}
				break;
			}
			return !bFinished;
		}
	};

	void CrewFallLoopCommand(const TArray<FString>& Args, UWorld* World)
	{
		int32 Falls = 30;
		bool bQuit = false;
		bool bNoFix = false;
		bool bForceKneel = false;
		bool bWatch = false;
		int32 RejoinEvery = 0;
		FCrewFallLoopRun::ERole Role = FCrewFallLoopRun::ERole::Host;
		for (const FString& Arg : Args)
		{
			if (Arg.StartsWith(TEXT("rejoin"), ESearchCase::IgnoreCase))
			{
				RejoinEvery = FMath::Clamp(FCString::Atoi(*Arg.RightChop(6)), 0, 100);
			}
			bWatch |= Arg.Equals(TEXT("watch"), ESearchCase::IgnoreCase);
			bQuit |= Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase);
			bNoFix |= Arg.Equals(TEXT("nofix"), ESearchCase::IgnoreCase);
			bForceKneel |= Arg.Equals(TEXT("kneel"), ESearchCase::IgnoreCase);
			Role = Arg.Equals(TEXT("server"), ESearchCase::IgnoreCase) ? FCrewFallLoopRun::ERole::Server
				: Arg.Equals(TEXT("client"), ESearchCase::IgnoreCase) ? FCrewFallLoopRun::ERole::Client : Role;
			Falls = Arg.IsNumeric() ? FMath::Clamp(FCString::Atoi(*Arg), 1, 200) : Falls;
		}
		// watch alone: this process is the watcher; with server: the server waits for one
		const bool bWatched = bWatch && Role == FCrewFallLoopRun::ERole::Server;
		Role = bWatch && Role == FCrewFallLoopRun::ERole::Host ? FCrewFallLoopRun::ERole::Watch : Role;
		if (World)
		{
			FCrewFallLoopRun::Active() = MakeUnique<FCrewFallLoopRun>(World, Falls, Role, bNoFix, bForceKneel, bQuit, bWatched, RejoinEvery);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GCrewFallLoopCommand(
		TEXT("ttm.CrewFallLoop"),
		TEXT("V5 ragdoll end pose: ttm.CrewFallLoop [falls] [server [watch [rejoin<N>]]|client|watch] [nofix] [kneel] [quit]. Logs CREWFALL lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CrewFallLoopCommand));
}

#endif // !UE_BUILD_SHIPPING
