// Copyright Epic Games, Inc. All Rights Reserved.

// Headless check (not in Shipping): ttm.EvaSuitYawTest [quit] on the listen host's pawn. Suits the pawn (pose ticking
// even without a renderer), stands 3 s, then walks forward 4 s. Logs each suit part's world rotation against the actor's,
// the skeleton socket it hangs on and that bone's facing, and the pack's sockets in the actor's frame (information: the
// pack sits flush on the animated torso, which is twisted 0 to 33 deg). Asserts the jet plumes instead: every nozzle's FX
// component (UEvaJetsFXComponent) aims within 3 deg of its design direction in the actor's frame, standing and walking.
// Logs SUITYAW lines. Tools/Tests/eva/suit_yaw_headless.sh.

#include "EVA/EvaJetsFXComponent.h"
#include "EVA/EvaSuitComponent.h"
#include "NiagaraComponent.h"
#include "EVA/EvaTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING

namespace TTMEvaSuitYawTestLocal
{
	/** Each nozzle plume must aim this close to its design direction in the actor's frame (deg). */
	constexpr float SuitYawTestToleranceDeg = 3.0f;

	/** Standing, then walking forward (s from the first sample). */
	constexpr double SuitYawTestStandSeconds = 3.0;
	constexpr double SuitYawTestWalkSeconds = 4.0;

	struct FSuitYawTestRun
	{
		TWeakObjectPtr<UWorld> World;
		FTSTicker::FDelegateHandle Handle;
		bool bQuit = false;
		int32 Stage = 0;
		double StageAt = 0.0;
		int32 Samples = 0;
		float NextLogAt = 0.0f;
		bool bNozzlesMade = false;
		int32 NozzleCount = 0;
		/** [0] standing, [1] walking: the pack's yaw range against the actor, the worst plume aim error. */
		float PackYawMin[2] = { 999.0f, 999.0f };
		float PackYawMax[2] = { -999.0f, -999.0f };
		float WorstAim[2] = { 0.0f, 0.0f };
		FString WorstAimWhat[2];
		FVector WalkFrom = FVector::ZeroVector;
		bool bWalking = false;

		static TUniquePtr<FSuitYawTestRun>& Active()
		{
			static TUniquePtr<FSuitYawTestRun> Run;
			return Run;
		}

		FSuitYawTestRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FSuitYawTestRun::Tick));
		}

		~FSuitYawTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		bool Finish(bool bPass, const FString& Why)
		{
			UE_LOG(LogEVA, Display, TEXT("SUITYAW %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Why);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		static FString DescribePart(const ACharacter* Character, const UStaticMeshComponent* Part, float& OutYawOff)
		{
			const FRotator Actor = Character->GetActorRotation();
			const FRotator World = Part->GetComponentRotation();
			OutYawOff = FRotator::NormalizeAxis(World.Yaw - Actor.Yaw);
			FString Out = FString::Printf(TEXT("%s yaw %+.1f pitch %+.1f roll %+.1f"), *Part->GetName(), OutYawOff, World.Pitch, World.Roll);
			const USkeletalMeshComponent* Body = Cast<USkeletalMeshComponent>(Part->GetAttachParent());
			const FName Socket = Part->GetAttachSocketName();
			if (Body && !Socket.IsNone())
			{
				if (const USkeletalMeshSocket* Info = Body->GetSocketByName(Socket))
				{
					const FRotator Bone = Body->GetBoneQuaternion(Info->BoneName).Rotator();
					Out += FString::Printf(TEXT(" | %s on %s (socket rot %s, loc %s) bone yaw %+.1f pitch %+.1f roll %+.1f"),
						*Socket.ToString(), *Info->BoneName.ToString(), *Info->RelativeRotation.ToCompactString(),
						*Info->RelativeLocation.ToCompactString(), FRotator::NormalizeAxis(Bone.Yaw - Actor.Yaw), Bone.Pitch, Bone.Roll);
				}
			}
			else
			{
				Out += TEXT(" | no socket (fallback spot)");
			}
			return Out;
		}

		bool Tick(float DeltaSeconds)
		{
			UWorld* W = World.Get();
			if (!W)
			{
				return false;
			}
			APlayerController* PC = W->GetFirstPlayerController();
			ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			const double Now = W->GetTimeSeconds();
			switch (Stage)
			{
			case 0:
				if (Now > 60.0)
				{
					return Finish(false, TEXT("no pawn after 60 s"));
				}
				// After the level's MissionStart, which takes the suits off about 1.6 s in
				if (Character && W->GetAuthGameMode() && Now >= 5.0)
				{
					UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
					if (!Suit)
					{
						return Finish(false, TEXT("the pawn has no suit component"));
					}
					// The real pose without a renderer
					if (USkeletalMeshComponent* Body = Character->GetMesh())
					{
						Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
					}
					Suit->ServerSetSuited(true, nullptr, TEXT("ttm.EvaSuitYawTest"));
					Stage = 1;
					StageAt = Now;
				}
				return true;

			case 1:
			{
				if (!Character)
				{
					return Finish(false, TEXT("lost the pawn"));
				}
				if (Now - StageAt < 1.0)
				{
					return true;
				}
				const double Elapsed = Now - StageAt - 1.0;
				const int32 Phase = Elapsed < SuitYawTestStandSeconds ? 0 : 1;
				if (Phase == 1)
				{
					if (!bWalking)
					{
						bWalking = true;
						WalkFrom = Character->GetActorLocation();
						UE_LOG(LogEVA, Display, TEXT("SUITYAW walking forward from %s"), *WalkFrom.ToCompactString());
					}
					Character->AddMovementInput(Character->GetActorForwardVector(), 1.0f);
				}
				// The plumes: made once (inactive), aimed by the component's own tick
				UEvaJetsFXComponent* FX = UEvaJetsFXComponent::Get(Character);
				if (!bNozzlesMade)
				{
					bNozzlesMade = true;
					NozzleCount = FX ? FX->EnsureAllNozzles() : 0;
					UE_LOG(LogEVA, Display, TEXT("SUITYAW %d of %d nozzle FX components made"), NozzleCount, TTMEvaJetNozzle::SocketCount);
					if (NozzleCount < TTMEvaJetNozzle::SocketCount)
					{
						return Finish(false, FString::Printf(TEXT("only %d of %d nozzle FX components (NS_GibbyJet or the Jet_* sockets missing?)"),
							NozzleCount, TTMEvaJetNozzle::SocketCount));
					}
					return true;
				}
				const FTransform ActorNow = Character->GetActorTransform();
				for (int32 i = 0; i < TTMEvaJetNozzle::SocketCount; ++i)
				{
					const UNiagaraComponent* Nozzle = FX ? FX->GetNozzleComponent(i) : nullptr;
					FRotator Design;
					if (!Nozzle || !UEvaJetsFXComponent::GetNozzleDesignRotation(i, Design))
					{
						continue;
					}
					const FVector Want = Design.Vector();
					const FVector Got = ActorNow.InverseTransformVectorNoScale(Nozzle->GetComponentQuat().GetAxisX());
					const float Error = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Want, Got.GetSafeNormal()), -1.0, 1.0)));
					if (Error > WorstAim[Phase])
					{
						WorstAim[Phase] = Error;
						WorstAimWhat[Phase] = FString::Printf(TEXT("%s aims %s, wants %s"), TTMEvaJetNozzle::Sockets[i].Name,
							*Got.Rotation().ToCompactString(), *Design.ToCompactString());
					}
				}
				const UStaticMeshComponent* Pack = nullptr;
				TArray<FString> Lines;
				TInlineComponentArray<UStaticMeshComponent*> Parts(Character);
				for (const UStaticMeshComponent* Part : Parts)
				{
					if (!Part || !Part->GetName().StartsWith(TEXT("Eva")) || !Part->IsVisible())
					{
						continue;
					}
					float YawOff = 0.0f;
					Lines.Add(DescribePart(Character, Part, YawOff));
					if (Part->GetName() == TEXT("EvaBackpack"))
					{
						Pack = Part;
						PackYawMin[Phase] = FMath::Min(PackYawMin[Phase], YawOff);
						PackYawMax[Phase] = FMath::Max(PackYawMax[Phase], YawOff);
					}
				}
				++Samples;
				if (Now >= NextLogAt)
				{
					NextLogAt = static_cast<float>(Now) + 1.0f;
					// The body itself: the mesh component, and the root and pelvis bones' facing (their +Y, the Manny forward)
					if (const USkeletalMeshComponent* Body = Character->GetMesh())
					{
						const float ActorYaw = Character->GetActorRotation().Yaw;
						auto FacingYaw = [Body, ActorYaw](FName Bone, EAxis::Type Axis)
						{
							const FVector Dir = Body->GetBoneQuaternion(Bone).GetAxisX() * (Axis == EAxis::X ? 1.0 : 0.0)
								+ Body->GetBoneQuaternion(Bone).GetAxisY() * (Axis == EAxis::Y ? 1.0 : 0.0);
							return FRotator::NormalizeAxis(static_cast<float>(Dir.Rotation().Yaw) - ActorYaw);
						};
						UE_LOG(LogEVA, Display, TEXT("SUITYAW t %.1f body: mesh component yaw %+.1f (relative %s) | root +Y %+.1f | pelvis +X %+.1f +Y %+.1f | spine_05 +X %+.1f +Y %+.1f | anim %s"),
							Now, FRotator::NormalizeAxis(Body->GetComponentRotation().Yaw - ActorYaw), *Body->GetRelativeRotation().ToCompactString(),
							FacingYaw(TEXT("root"), EAxis::Y), FacingYaw(TEXT("pelvis"), EAxis::X), FacingYaw(TEXT("pelvis"), EAxis::Y),
							FacingYaw(TEXT("spine_05"), EAxis::X), FacingYaw(TEXT("spine_05"), EAxis::Y), *GetNameSafe(Body->GetAnimInstance()));
					}
					for (const FString& Line : Lines)
					{
						UE_LOG(LogEVA, Display, TEXT("SUITYAW t %.1f %s"), Now, *Line);
					}
				}
				if (!Pack)
				{
					return Finish(false, TEXT("no EvaBackpack part (SM_Suit_Backpack not imported?)"));
				}
				if (Elapsed < SuitYawTestStandSeconds + SuitYawTestWalkSeconds)
				{
					return true;
				}
				// The pack's own sockets in the actor's frame (cm: +X forward, +Y right) and where their +X points (yaw
				// off the actor's facing): the tether starts at TetherPoint, the nozzles should mirror left and right
				const FTransform ActorFrame = Character->GetActorTransform();
				float FwdL = 0.0f;
				float FwdR = 0.0f;
				float AftL = 0.0f;
				float AftR = 0.0f;
				for (const TCHAR* SocketName : { TEXT("TetherPoint"), TEXT("Beacon"), TEXT("Puff"), TEXT("Grab"), TEXT("Number"),
					TEXT("Jet_Aft_L"), TEXT("Jet_Aft_R"), TEXT("Jet_Fwd_L"), TEXT("Jet_Fwd_R"), TEXT("Jet_Up_L"), TEXT("Jet_Up_R"),
					TEXT("Jet_Down_L"), TEXT("Jet_Down_R") })
				{
					const FName Socket(SocketName);
					if (!Pack->DoesSocketExist(Socket))
					{
						UE_LOG(LogEVA, Display, TEXT("SUITYAW socket %s missing"), SocketName);
						continue;
					}
					const FTransform At = Pack->GetSocketTransform(Socket);
					const FVector Local = ActorFrame.InverseTransformPosition(At.GetLocation());
					const FVector Dir = ActorFrame.InverseTransformVectorNoScale(At.GetRotation().GetAxisX());
					const float DirYaw = static_cast<float>(Dir.Rotation().Yaw);
					UE_LOG(LogEVA, Display, TEXT("SUITYAW socket %-11s at X %+6.1f Y %+6.1f Z %+6.1f, +X yaw %+6.1f pitch %+5.1f"), SocketName,
						Local.X, Local.Y, Local.Z, DirYaw, Dir.Rotation().Pitch);
					const FString Name(SocketName);
					if (Name == TEXT("Jet_Fwd_L")) { FwdL = DirYaw; }
					if (Name == TEXT("Jet_Fwd_R")) { FwdR = DirYaw; }
					if (Name == TEXT("Jet_Aft_L")) { AftL = DirYaw; }
					if (Name == TEXT("Jet_Aft_R")) { AftR = DirYaw; }
				}
				// The sockets (the pack's own twist, information): mirrored pairs would sum to 0 / 360
				UE_LOG(LogEVA, Display, TEXT("SUITYAW pack sockets (torso twist, info): Fwd L %+.1f R %+.1f | Aft L %+.1f R %+.1f"),
					FwdL, FwdR, AftL, AftR);
				const float Walked = static_cast<float>(FVector::Dist2D(WalkFrom, Character->GetActorLocation()));
				UE_LOG(LogEVA, Display, TEXT("SUITYAW pack yaw vs actor (info): standing %+.1f to %+.1f, walking %+.1f to %+.1f (walked %.0f cm)"),
					PackYawMin[0], PackYawMax[0], PackYawMin[1], PackYawMax[1], Walked);
				UE_LOG(LogEVA, Display, TEXT("SUITYAW plume aim worst: standing %.2f deg (%s) | walking %.2f deg (%s)"),
					WorstAim[0], *WorstAimWhat[0], WorstAim[1], *WorstAimWhat[1]);
				const bool bPass = WorstAim[0] <= SuitYawTestToleranceDeg && WorstAim[1] <= SuitYawTestToleranceDeg && Walked > 100.0f;
				return Finish(bPass, FString::Printf(TEXT("%d nozzle plumes aim within %.2f deg standing, %.2f deg walking (%.0f cm) of their design directions over %d frames (want <= %.0f, walked > 100 cm)"),
					NozzleCount, WorstAim[0], WorstAim[1], Walked, Samples, SuitYawTestToleranceDeg));
			}
			default:
				return false;
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs SuitYawTestCommand(
		TEXT("ttm.EvaSuitYawTest"),
		TEXT("Headless: suit the host's pawn and check each suit part's yaw against the actor's (SUITYAW lines). [quit] exits with the result."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bQuit = Args.Contains(TEXT("quit"));
			FSuitYawTestRun::Active() = MakeUnique<FSuitYawTestRun>(World, bQuit);
		}));
}

#endif
