// Copyright Epic Games, Inc. All Rights Reserved.

// Rendered check (not in Shipping): ttm.BoardShots [quit] on the listen host, in a -game -RenderOffscreen process with a
// real RHI (Tools/Tests/passengers/board_shots.sh). R3 editor round: the departure board's front text must read in the
// gate deck's shade. Starts a Passenger run into the Hangar, stands the host's pawn in front of the board's terminal side
// at 2.4 m and 6 m (eye height, looking at the middle card row), hides the HUD and takes a screenshot each; then opens
// the gate and does the same while boarding. Shots: Saved/Shots/RewardR3/board_<hangar|boarding>_<240|600>.png. Logs
// BOARDSHOTS lines (the text material on each line, the viewer's place); the greys are sampled from the PNGs afterwards.

#if !UE_BUILD_SHIPPING

#include "Passengers/CabinSigns.h"
#include "Passengers/PassengerTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTypes.h"
#include "ToTheMoonGameMode.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace TTMBoardShotTestLocal
{
	/** The viewer's distances from the board's front (cm), how far it steps to its left at each (a sign on the deck
	 *  hides the board's middle from straight out at 6 m), and its eye height over the floor. */
	constexpr float BoardShotDistancesCm[] = { 240.0f, 600.0f };
	constexpr float BoardShotSideStepsCm[] = { 0.0f, 150.0f };
	constexpr float BoardShotEyeHeightCm = 165.0f;
	/** Time for the view, exposure and streaming to settle before each shot (s). */
	constexpr double BoardShotSettleSeconds = 2.5;

	struct FBoardShotRun
	{
		TWeakObjectPtr<UWorld> World;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		int32 Step = 0;
		double WaitUntil = 0.0;
		int32 Shots = 0;
		int32 Failures = 0;

		static TUniquePtr<FBoardShotRun>& Active()
		{
			static TUniquePtr<FBoardShotRun> Run;
			return Run;
		}

		FBoardShotRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FBoardShotRun::Tick));
		}

		~FBoardShotRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		void Note(const FString& What, bool bBad = false)
		{
			Failures += bBad ? 1 : 0;
			UE_LOG(LogPassengers, Display, TEXT("BOARDSHOTS %s%s"), bBad ? TEXT("BAD ") : TEXT(""), *What);
		}

		bool Finish()
		{
			const bool bPass = Failures == 0 && Shots > 0;
			UE_LOG(LogPassengers, Display, TEXT("BOARDSHOTS %s %d shots, %d bad"), bPass ? TEXT("DONE") : TEXT("FAIL"), Shots, Failures);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		/** Stands the pawn DistanceCm in front of the board's front (its header line's +X), eyes on the middle row. */
		bool PlaceViewer(UWorld* W, float DistanceCm, float SideStepCm)
		{
			ADepartureBoard* Board = TActorIterator<ADepartureBoard>(W) ? *TActorIterator<ADepartureBoard>(W) : nullptr;
			APlayerController* PC = W->GetFirstPlayerController();
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			auto LineOf = [Board](const TCHAR* Name) { return Board ? Cast<UTextRenderComponent>(Board->GetDefaultSubobjectByName(Name)) : nullptr; };
			UTextRenderComponent* Header = LineOf(TEXT("HeaderText"));
			UTextRenderComponent* Rows = LineOf(TEXT("RowsText"));
			if (!Header || !Rows || !Me)
			{
				Note(FString::Printf(TEXT("no board, front text or pawn (%s, %s)"), *GetNameSafe(Board), *GetNameSafe(Me)), true);
				return false;
			}
			const FVector Normal = Header->GetForwardVector().GetSafeNormal2D();
			const FVector Target = Rows->GetComponentLocation();
			// The viewer faces -Normal; its right is Cross(Up, -Normal), so its left is Cross(Up, Normal)
			const FVector ViewerLeft = FVector::CrossProduct(FVector::UpVector, Normal).GetSafeNormal();
			const FVector Above = Target + Normal * DistanceCm + ViewerLeft * SideStepCm;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(BoardShotFloor), false, Me);
			Params.AddIgnoredActor(Board);
			const bool bFloor = W->LineTraceSingleByChannel(Hit, Above, Above - FVector(0.0, 0.0, 1000.0), ECC_Visibility, Params);
			const double FloorZ = bFloor ? Hit.ImpactPoint.Z : Above.Z - 250.0;
			const float HalfHeight = Me->GetCapsuleComponent() ? Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.0f;
			Me->TeleportTo(FVector(Above.X, Above.Y, FloorZ + HalfHeight + 2.0), FRotator::ZeroRotator, false, true);
			const FVector Eye(Above.X, Above.Y, FloorZ + BoardShotEyeHeightCm);
			PC->SetControlRotation((Target - Eye).Rotation());
			if (PC->GetHUD())
			{
				PC->GetHUD()->bShowHUD = false;
			}
			Note(FString::Printf(TEXT("viewer %.0f cm out on the front, %.0f cm to its left (normal %s), floor %s at z %.0f, middle row at z %.0f (%.0f cm over the floor)"),
				DistanceCm, SideStepCm, *Normal.ToCompactString(), bFloor ? *GetNameSafe(Hit.GetActor()) : TEXT("(none)"), FloorZ, Target.Z, Target.Z - FloorZ));
			for (UTextRenderComponent* Line : { Header, Rows, LineOf(TEXT("FrontRow3Text")), LineOf(TEXT("BackHeaderText")) })
			{
				if (Line)
				{
					Note(FString::Printf(TEXT("  %s \"%s\" colour %s material %s"), *Line->GetName(), *Line->Text.ToString(), *Line->TextRenderColor.ToString(),
						*GetNameSafe(Line->TextMaterial.Get())));
				}
			}
			return true;
		}

		void Shoot(const TCHAR* Phase, float DistanceCm)
		{
			const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Shots/RewardR3") /
				FString::Printf(TEXT("board_%s_%.0f.png"), Phase, DistanceCm));
			FScreenshotRequest::RequestScreenshot(File, false, false);
			++Shots;
			Note(FString::Printf(TEXT("shot %s"), *File));
		}

		bool Tick(float DeltaSeconds)
		{
			UWorld* W = World.Get();
			if (!W)
			{
				return false;
			}
			AToTheMoonGameMode* GameMode = W->GetAuthGameMode<AToTheMoonGameMode>();
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			if (W->GetTimeSeconds() < 5.0 || !GameMode || !Director || W->GetTimeSeconds() < WaitUntil)
			{
				if (W->GetTimeSeconds() > 90.0)
				{
					Note(TEXT("timed out"), true);
					return Finish();
				}
				return true;
			}
			// 0 start (Hangar); 1-4 the Hangar at each distance (place, shoot); 5 open the gate; 6-9 boarding; 10 done
			WaitUntil = W->GetTimeSeconds() + BoardShotSettleSeconds;
			switch (Step++)
			{
			case 0:
				if (!GameMode->StartMission(EMissionRunType::Passenger, true) || !Director->IsInHangar())
				{
					Note(TEXT("a Passenger run into the Hangar"), true);
					return Finish();
				}
				Note(TEXT("Passenger run, in the Hangar"));
				return true;
			case 1: case 3: case 6: case 8:
			{
				const int32 Index = (Step - 1 == 1 || Step - 1 == 6) ? 0 : 1;
				return PlaceViewer(W, BoardShotDistancesCm[Index], BoardShotSideStepsCm[Index]) ? true : Finish();
			}
			case 2: case 4: case 7: case 9:
			{
				const int32 Index = (Step - 1 == 2 || Step - 1 == 7) ? 0 : 1;
				Shoot(Step - 1 < 5 ? TEXT("hangar") : TEXT("boarding"), BoardShotDistancesCm[Index]);
				WaitUntil = W->GetTimeSeconds() + 1.0;
				return true;
			}
			case 5:
				if (!Director->ServerOpenGate(TEXT("BoardShots")))
				{
					Note(TEXT("the gate opens"), true);
					return Finish();
				}
				Note(TEXT("gate open, boarding"));
				WaitUntil = W->GetTimeSeconds() + 4.0;
				return true;
			default:
				return Finish();
			}
		}
	};

	FAutoConsoleCommandWithWorldAndArgs BoardShotsCommand(
		TEXT("ttm.BoardShots"),
		TEXT("Rendered check on the listen host (needs a real RHI): screenshots of the departure board's terminal side at 2.4 m and 6 m, "
			"in the Hangar and while boarding, into Saved/Shots/RewardR3. \"quit\" exits afterwards."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FBoardShotRun::Active() = MakeUnique<FBoardShotRun>(World, Args.Contains(TEXT("quit")));
		}));
}

#endif // !UE_BUILD_SHIPPING
