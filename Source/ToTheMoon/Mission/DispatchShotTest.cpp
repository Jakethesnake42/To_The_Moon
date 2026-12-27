// Copyright Epic Games, Inc. All Rights Reserved.

// Rendered check (not in Shipping): ttm.DispatchShots [quit] on the listen host, in a -game -RenderOffscreen process with a
// real RHI (Tools/Tests/mission/dispatch_shots.sh). Switch-on S3: the Dispatch Console's cards, keys and the departure
// board as a player sees them. In the test sandbox (nothing saved), a freight run into the Hangar:
//   record 1/0 (PASSENGERS open, COMBO taped): the console from 2.2 m, each card from 0.9 m, the keys from the side;
//   record 3/1 and the host presses COMBO with time slowed to 0.05: a card mid-flip (about 135 deg, the back showing);
//   then COMBO chosen: the console, each card, the keys from the side, and the departure board from 2.4 m.
// Shots: Saved/Shots/S3/dispatch_<name>.png. Logs DISPATCHSHOTS lines.

#if !UE_BUILD_SHIPPING

#include "Mission/DispatchConsole.h"
#include "Mission/MissionDirectorComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "Passengers/CabinSigns.h"
#include "ToTheMoonGameMode.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace TTMDispatchShotLocal
{
	/** The cards' and keys' spots in the console's space (Art/FirstPlayable/import_report_Dispatch.txt). */
	constexpr float DispatchShotKeyY[ADispatchConsole::KeyCount] = { 38.0f, 0.0f, -38.0f };
	const FVector DispatchShotCardAt(-37.4f, 0.0f, 120.1f);
	const FVector DispatchShotKeyAt(-27.0f, 0.0f, 99.2f);
	constexpr float DispatchShotEyeCm = 165.0f;
	constexpr double DispatchShotSettleSeconds = 2.5;
	constexpr float DispatchShotSlowDilation = 0.05f;
	/** Real seconds after the press for the mid-flip shot: 0.13 s of game time, about 135 deg into the 0.35 s turn. */
	constexpr double DispatchShotFlipRealSeconds = 0.13 / DispatchShotSlowDilation;

	struct FDispatchShotRun
	{
		TWeakObjectPtr<UWorld> World;
		bool bQuit = false;
		FTSTicker::FDelegateHandle Handle;
		int32 Step = 0;
		double WaitUntil = 0.0;
		int32 Shots = 0;
		int32 Failures = 0;
		bool bSandbox = false;

		static TUniquePtr<FDispatchShotRun>& Active() { static TUniquePtr<FDispatchShotRun> Run; return Run; }

		FDispatchShotRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDispatchShotRun::Tick));
		}
		~FDispatchShotRun() { FTSTicker::GetCoreTicker().RemoveTicker(Handle); }

		void Note(const FString& What, bool bBad = false)
		{
			Failures += bBad ? 1 : 0;
			UE_LOG(LogMission, Display, TEXT("DISPATCHSHOTS %s%s"), bBad ? TEXT("BAD ") : TEXT(""), *What);
		}

		bool Finish()
		{
			if (UWorld* W = World.Get())
			{
				if (AWorldSettings* Settings = W->GetWorldSettings())
				{
					Settings->SetTimeDilation(1.0f);
				}
				if (UCompanyComponent* Company = UCompanyComponent::Get(W); Company && bSandbox)
				{
					Company->EndTestSandbox();
				}
			}
			const bool bPass = Failures == 0 && Shots > 0;
			UE_LOG(LogMission, Display, TEXT("DISPATCHSHOTS %s %d shots, %d bad"), bPass ? TEXT("DONE") : TEXT("FAIL"), Shots, Failures);
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		/** Stands the pawn with its eyes at EyeLocal (console space; z over the console's floor) looking at LookLocal. */
		bool PlaceViewer(UWorld* W, const ADispatchConsole& Console, const FVector& EyeLocal, const FVector& LookLocal, const TCHAR* What)
		{
			APlayerController* PC = W->GetFirstPlayerController();
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			if (!Me)
			{
				Note(TEXT("no pawn"), true);
				return false;
			}
			const FTransform At = Console.GetActorTransform();
			const FVector Eye = At.TransformPosition(EyeLocal);
			const FVector Look = At.TransformPosition(LookLocal);
			const float HalfHeight = Me->GetCapsuleComponent() ? Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.0f;
			const float Floor = At.GetLocation().Z;
			// The eye is about 64 cm above the capsule's centre for a 165 cm eye; put the centre so the eye lands where asked
			const float Centre = Floor + HalfHeight + 2.0f + (EyeLocal.Z - DispatchShotEyeCm);
			Me->TeleportTo(FVector(Eye.X, Eye.Y, Centre), FRotator::ZeroRotator, false, true);
			PC->SetControlRotation((Look - Eye).Rotation());
			if (PC->GetHUD())
			{
				PC->GetHUD()->bShowHUD = false;
			}
			Note(FString::Printf(TEXT("viewer for %s: eye %s looking at %s"), What, *Eye.ToCompactString(), *Look.ToCompactString()));
			return true;
		}

		void Shoot(const FString& Name)
		{
			const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Shots/S3") / FString::Printf(TEXT("dispatch_%s.png"), *Name));
			FScreenshotRequest::RequestScreenshot(File, false, false);
			++Shots;
			Note(FString::Printf(TEXT("shot %s"), *File));
		}

		void LogConsole(const ADispatchConsole& Console, const TCHAR* When)
		{
			for (int32 K = 0; K < ADispatchConsole::KeyCount; ++K)
			{
				FDispatchCardView View;
				Console.BuildCardView(K, View);
				Note(FString::Printf(TEXT("%s: %s pitch %.1f, lamp %s, tape %s, card texture %s, flips %d, drawn \"%s\""), When, ADispatchConsole::KeyWord(K),
					Console.GetShownKeyPitch(K), Console.IsLampLit(K) ? TEXT("lit") : TEXT("off"), Console.IsTapeShown(K) ? TEXT("on") : TEXT("off"),
					Console.HasCardTexture(K) ? TEXT("yes") : TEXT("NO"), Console.GetCardFlipCount(K), *Console.GetDrawnCardKey(K)));
				if (!Console.HasCardTexture(K))
				{
					Note(FString::Printf(TEXT("%s has no card render target"), ADispatchConsole::KeyWord(K)), true);
				}
			}
		}

		void SetRecord(UCompanyComponent& Company, int32 Runs, int32 Pax, int32 Field)
		{
			FCompanyRecord Record = Company.GetNetState().Company.Record;
			Record.RunsCompleted = Runs;
			Record.PassengerRunsCompleted = Pax;
			Record.FieldRunsCompleted = Field;
			if (!Company.DebugSetRecordForTest(Record))
			{
				Note(TEXT("the record could not be set (no sandbox?)"), true);
			}
		}

		/** The card shots for one state: the console, each card, the keys from the side. Steps Base..Base+9. */
		bool CardSeries(UWorld* W, const ADispatchConsole& Console, int32 Sub, const TCHAR* Tag)
		{
			const int32 Card = Sub / 2 - 1;
			if (Sub == 0)
			{
				return PlaceViewer(W, Console, FVector(220.0f, 0.0f, DispatchShotEyeCm), FVector(-35.0f, 0.0f, 115.0f), TEXT("the console"));
			}
			if (Sub == 1)
			{
				LogConsole(Console, Tag);
				Shoot(FString::Printf(TEXT("%s_console"), Tag));
				return true;
			}
			if (Sub >= 2 && Sub <= 7)
			{
				const FVector CardAt = DispatchShotCardAt + FVector(0.0f, DispatchShotKeyY[Card], 0.0f);
				if (Sub % 2 == 0)
				{
					// 0.9 m out along the card's face (tilted back 20 deg), a little above it
					return PlaceViewer(W, Console, CardAt + FVector(85.0f, 0.0f, 31.0f + DispatchShotEyeCm - 151.1f), CardAt, ADispatchConsole::KeyWord(Card));
				}
				Shoot(FString::Printf(TEXT("%s_card_%s"), Tag, *FString(ADispatchConsole::KeyWord(Card)).ToLower()));
				return true;
			}
			if (Sub == 8)
			{
				// From the player's left front, low over the keys (in front of the lever's post, which stands about 1 m to the
				// console's left): the chosen key's front tipped down
				return PlaceViewer(W, Console, FVector(60.0f, 80.0f, 118.0f), DispatchShotKeyAt, TEXT("the keys from the side"));
			}
			Shoot(FString::Printf(TEXT("%s_keys_side"), Tag));
			return true;
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			if (!W)
			{
				return false;
			}
			const double Now = FPlatformTime::Seconds();
			AToTheMoonGameMode* GameMode = W->GetAuthGameMode<AToTheMoonGameMode>();
			UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(W);
			UCompanyComponent* Company = UCompanyComponent::Get(W);
			ADispatchConsole* Console = ADispatchConsole::Find(W);
			if (W->GetTimeSeconds() < 5.0 || !GameMode || !Director || !Company || Now < WaitUntil)
			{
				if (W->GetRealTimeSeconds() > 180.0)
				{
					Note(TEXT("timed out"), true);
					return Finish();
				}
				return true;
			}
			if (!Console)
			{
				Note(TEXT("no Dispatch Console in the level (Tools/Tests/mission/s3_place_console.py)"), true);
				return Finish();
			}
			WaitUntil = Now + DispatchShotSettleSeconds;
			const int32 S = Step++;
			if (S == 0)
			{
				Company->BeginTestSandbox(TEXT("ttm.DispatchShots"));
				bSandbox = Company->IsTestSandbox();
				SetRecord(*Company, 1, 0, 0);
				if (!GameMode->StartMission(EMissionRunType::Cargo, true) || !Director->IsInHangar())
				{
					Note(TEXT("a freight run into the Hangar"), true);
					return Finish();
				}
				Note(TEXT("freight run in the Hangar, record 1/0"));
				WaitUntil = Now + 4.0;
				return true;
			}
			if (S >= 1 && S <= 10)
			{
				return CardSeries(W, *Console, S - 1, TEXT("freight")) ? true : Finish();
			}
			if (S == 11)
			{
				// Face the cards
				return PlaceViewer(W, *Console, FVector(160.0f, 0.0f, DispatchShotEyeCm), FVector(-35.0f, 0.0f, 120.0f), TEXT("the flip")) ? true : Finish();
			}
			if (S == 12)
			{
				// In slow motion: record 3/1 opens COMBO and brings the full field, so every card's contents change and it
				// flips (a key press alone only changes the brightness and the lamp); then the host picks COMBO
				if (AWorldSettings* Settings = W->GetWorldSettings())
				{
					Settings->SetTimeDilation(DispatchShotSlowDilation);
				}
				SetRecord(*Company, 3, 1, 2);
				Console->ServerPressKey(2, W->GetFirstPlayerController());
				Note(FString::Printf(TEXT("record 3/1 and COMBO pressed at time x%.2f"), DispatchShotSlowDilation));
				WaitUntil = Now + DispatchShotFlipRealSeconds;
				return true;
			}
			if (S == 13)
			{
				LogConsole(*Console, TEXT("mid-flip"));
				Shoot(TEXT("midflip"));
				WaitUntil = Now + 1.0;
				return true;
			}
			if (S == 14)
			{
				return true;	// the screenshot is written at the end of a frame: keep the slow time a step longer
			}
			if (S == 15)
			{
				if (AWorldSettings* Settings = W->GetWorldSettings())
				{
					Settings->SetTimeDilation(1.0f);
				}
				return true;
			}
			if (S >= 16 && S <= 25)
			{
				return CardSeries(W, *Console, S - 16, TEXT("combo")) ? true : Finish();
			}
			if (S == 26)
			{
				ADepartureBoard* Board = TActorIterator<ADepartureBoard>(W) ? *TActorIterator<ADepartureBoard>(W) : nullptr;
				UTextRenderComponent* Rows = Board ? Cast<UTextRenderComponent>(Board->GetDefaultSubobjectByName(TEXT("RowsText"))) : nullptr;
				UTextRenderComponent* Header = Board ? Cast<UTextRenderComponent>(Board->GetDefaultSubobjectByName(TEXT("HeaderText"))) : nullptr;
				APlayerController* PC = W->GetFirstPlayerController();
				ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
				if (!Rows || !Header || !Me)
				{
					Note(TEXT("no departure board front"), true);
					return Finish();
				}
				const FVector Normal = Header->GetForwardVector().GetSafeNormal2D();
				const FVector Target = Rows->GetComponentLocation();
				const FVector Eye = Target + Normal * 240.0f;
				Me->TeleportTo(FVector(Eye.X, Eye.Y, Eye.Z), FRotator::ZeroRotator, false, true);
				PC->SetControlRotation((Target - Eye).Rotation());
				Note(FString::Printf(TEXT("the board reads \"%s\" / \"%s\" / \"%s\""), *Board->GetFrontLineText(0), *Board->GetFrontLineText(1), *Board->GetFrontLineText(2)));
				return true;
			}
			if (S == 27)
			{
				Shoot(TEXT("board"));
				WaitUntil = Now + 1.0;
				return true;
			}
			return Finish();
		}
	};

	FAutoConsoleCommandWithWorldAndArgs DispatchShotsCommand(
		TEXT("ttm.DispatchShots"),
		TEXT("Rendered check on the listen host (needs a real RHI): the Dispatch Console's cards, keys and a mid-flip, and the departure board, "
			"into Saved/Shots/S3. \"quit\" exits afterwards."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FDispatchShotRun::Active() = MakeUnique<FDispatchShotRun>(World, Args.Contains(TEXT("quit")));
		}));
}

#endif // !UE_BUILD_SHIPPING
