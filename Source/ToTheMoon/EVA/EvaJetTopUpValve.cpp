// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaJetTopUpValve.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "EvaJetTopUpValve"

namespace TTMEvaValveLocal
{
	const TCHAR* const EvaValveCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const EvaValveCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** Under this the tank counts as not full (percent). */
	constexpr float EvaValveFullPercent = 99.5f;

	/** The pawn counts as inside the door plane only this far in from it (cm): standing in the doorway is not inside. */
	constexpr float EvaValveInsideMarginCm = 10.0f;

	/** The hand wheel's socket on SM_JetValve_Base, and where it sits without the socket (the brief's spot). */
	const FName EvaValveKnobSocket(TEXT("Knob"));
	const FVector EvaValveKnobFallback(0.0f, -3.0f, 9.0f);

	/** The dial ticks this many times over a tank's fill time (every 10 %). */
	constexpr int32 EvaValveDialTicksPerTank = 10;

	/** The hiss fades out over this when the hold ends (s). */
	constexpr float EvaValveHissFadeSeconds = 0.15f;

	bool EvaValveDraws(const UWorld* World)
	{
		return World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer;
	}

	ACharacter* EvaValvePawnOf(const APlayerController* User)
	{
		return User ? Cast<ACharacter>(User->GetPawn()) : nullptr;
	}

	FText EvaValveStripTag(const FText& Refusal)
	{
		FString Text = Refusal.ToString();
		Text.RemoveFromStart(TEXT("[Ship] "));
		return FText::FromString(Text);
	}
}

AEvaJetTopUpValve::AEvaJetTopUpValve()
{
	using namespace TTMEvaValveLocal;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Placeholder look (BeginPlay swaps in SM_JetValve_Base / _Knob when imported): a plate and a knob. Controls face
	// +Z, +X is down.
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ValveCube(EvaValveCubePath);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ValveCylinder(EvaValveCylinderPath);
	BaseMesh->SetStaticMesh(ValveCube.Get());
	BaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.0f));
	BaseMesh->SetRelativeScale3D(FVector(0.22f, 0.22f, 0.02f));
	BaseMesh->SetCollisionProfileName(TEXT("NoCollision"));
	MovingMesh->SetStaticMesh(ValveCylinder.Get());
	MovingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));
	MovingMesh->SetRelativeScale3D(FVector(0.09f, 0.09f, 0.05f));
	MovingMesh->SetCollisionProfileName(TEXT("NoCollision"));
	// The knob turns a quarter while someone fills
	MovingActiveRotation = FRotator(0.0f, 90.0f, 0.0f);
	UseZone->SetBoxExtent(FVector(13.0f, 13.0f, 8.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));

	// The label above the plate (-X is up), facing out of the wall
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocationAndRotation(FVector(-16.0f, 0.0f, 2.5f), FRotator(90.0f, 0.0f, 0.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(3.2f);
	Label->SetText(LOCTEXT("Label", "JET TOP-UP"));
	Label->SetTextRenderColor(FColor(0xF2, 0x6B, 0x1D));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCanEverAffectNavigation(false);
}

void AEvaJetTopUpValve::BeginPlay()
{
	// The art first: the base records the knob's rest spot in its BeginPlay
	ApplyValveArt();
	if (!HissSound) { HissSound = TTMEva::LoadEvaSfx(TEXT("SFX_ValveHissLoop")); }
	if (!DialTickSound) { DialTickSound = TTMEva::LoadEvaSfx(TEXT("SFX_ValveDialTick")); }
	if (!FullSound) { FullSound = TTMEva::LoadEvaSfx(TEXT("SFX_FullDing")); }
	Super::BeginPlay();
	// A late joiner: someone was already holding it (the PressedCount OnRep came before the sounds were loaded)
	if (IsPressed())
	{
		bValveSoundPressed = false;
		OnPressedChanged();
	}
}

void AEvaJetTopUpValve::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HissAudio)
	{
		HissAudio->Stop();
		HissAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AEvaJetTopUpValve::ApplyValveArt()
{
	using namespace TTMEvaValveLocal;
	UStaticMesh* Base = TTMEva::LoadEvaArt(TEXT("SM_JetValve_Base"));
	if (Base && BaseMesh)
	{
		BaseMesh->SetStaticMesh(Base);
		BaseMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		BaseMesh->SetRelativeScale3D(FVector::OneVector);
		// The plaque on the mesh says JET TOP-UP
		if (Label)
		{
			Label->SetVisibility(false);
		}
	}
	UStaticMesh* Knob = TTMEva::LoadEvaArt(TEXT("SM_JetValve_Knob"));
	if (Knob && MovingMesh)
	{
		MovingMesh->SetStaticMesh(Knob);
		MovingMesh->SetRelativeScale3D(FVector::OneVector);
		if (Base && BaseMesh)
		{
			// On the base's Knob socket, turning about its +Z (MovingActiveRotation)
			TTMEva::AttachEvaArt(MovingMesh, BaseMesh, EvaValveKnobSocket, FTransform(EvaValveKnobFallback));
		}
		else
		{
			MovingMesh->SetRelativeLocationAndRotation(EvaValveKnobFallback, FRotator::ZeroRotator);
		}
	}
}

void AEvaJetTopUpValve::OnPressedChanged()
{
	Super::OnPressedChanged();
	if (!TTMEvaValveLocal::EvaValveDraws(GetWorld()))
	{
		return;
	}
	const bool bPressed = IsPressed();
	if (bPressed && !bValveSoundPressed)
	{
		// The first holder: a fresh dial clock (a second holder joining or leaving keeps it)
		HeldSoundSeconds = 0.0f;
		DialTicksPlayed = 0;
		if (!HissAudio && HissSound)
		{
			HissAudio = UGameplayStatics::SpawnSoundAttached(HissSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
				EAttachLocation::SnapToTarget, /*bStopWhenAttachedToDestroyed*/ true, 1.0f, 1.0f, 0.0f, nullptr, nullptr,
				/*bAutoDestroy*/ false);
		}
		else if (HissAudio)
		{
			// Always from the top: a re-press inside the last hold's fade-out would otherwise stay silent
			HissAudio->Play();
		}
		// The dial ticks are timed in Tick (clients too)
		SetActorTickEnabled(true);
	}
	else if (!bPressed && bValveSoundPressed && HissAudio)
	{
		HissAudio->FadeOut(TTMEvaValveLocal::EvaValveHissFadeSeconds, 0.0f);
	}
	bValveSoundPressed = bPressed;
}

void AEvaJetTopUpValve::UpdateValveSound(float DeltaSeconds)
{
	const float TickSeconds = FMath::Max(0.5f, AEvaAirlock::GetTuningFor(this).ValveRefillSeconds)
		/ static_cast<float>(TTMEvaValveLocal::EvaValveDialTicksPerTank);
	HeldSoundSeconds += DeltaSeconds;
	const int32 Due = FMath::FloorToInt(HeldSoundSeconds / TickSeconds);
	if (Due > DialTicksPlayed)
	{
		DialTicksPlayed = Due;
		if (DialTickSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DialTickSound, GetActorLocation());
		}
	}
}

void AEvaJetTopUpValve::MulticastFullDing_Implementation()
{
	if (FullSound && TTMEvaValveLocal::EvaValveDraws(GetWorld()))
	{
		UGameplayStatics::PlaySoundAtLocation(this, FullSound, GetActorLocation());
	}
}

AEvaAirlock* AEvaJetTopUpValve::GetAirlock() const
{
	return Airlock ? Airlock.Get() : AEvaAirlock::Get(this);
}

bool AEvaJetTopUpValve::IsInsideDoorPlane(const FVector& WorldPoint) const
{
	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		return true;
	}
	FVector Centre;
	FVector Outward;
	Lock->GetHatchPlane(Centre, Outward);
	return FVector::DotProduct(WorldPoint - Centre, Outward.GetSafeNormal()) < -TTMEvaValveLocal::EvaValveInsideMarginCm;
}

FText AEvaJetTopUpValve::GetRefusal(const APlayerController* User) const
{
	using namespace TTMEvaValveLocal;

	const ACharacter* Character = EvaValvePawnOf(User);
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
	if (!Suit)
	{
		return LOCTEXT("RefuseCrew", "[Ship] Crew only: it fills a Gibby Jets backpack.");
	}
	float Percent = 0.0f;
	bool bInfinite = false;
	if (!Suit->IsSuited() || !TTMEvaPhysicsBridge::GetJetTankPercent(Character, Percent, bInfinite))
	{
		return LOCTEXT("RefuseSuit", "[Ship] Suit up first: it fills a Gibby Jets backpack.");
	}
	if (!IsInsideDoorPlane(Character->GetActorLocation()))
	{
		return LOCTEXT("RefuseOutside", "[Ship] Pull yourself inside the rear door to top up.");
	}
	if (bInfinite || Percent >= EvaValveFullPercent)
	{
		return LOCTEXT("RefuseFull", "[Ship] Your Gibby Jets are full.");
	}
	return FText::GetEmpty();
}

FText AEvaJetTopUpValve::GetUsePrompt() const
{
	return LOCTEXT("Prompt", "Refill your Gibby Jets");
}

FText AEvaJetTopUpValve::GetUsePromptFor(const APlayerController* User) const
{
	// The HUD adds the tank's percent (GetUseProgressFor) while there is gas in it
	return GetUsePrompt();
}

bool AEvaJetTopUpValve::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const FText Refusal = GetRefusal(User);
	if (Refusal.IsEmpty())
	{
		return false;
	}
	OutWarning = TTMEvaValveLocal::EvaValveStripTag(Refusal);
	return true;
}

float AEvaJetTopUpValve::GetUseProgressFor(const APlayerController* User) const
{
	float Percent = 0.0f;
	bool bInfinite = false;
	if (!TTMEvaPhysicsBridge::GetJetTankPercent(TTMEvaValveLocal::EvaValvePawnOf(User), Percent, bInfinite))
	{
		return -1.0f;
	}
	return bInfinite ? 1.0f : Percent / 100.0f;
}

bool AEvaJetTopUpValve::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	OutRefusal = GetRefusal(User);
	return OutRefusal.IsEmpty();
}

bool AEvaJetTopUpValve::CanContinueUse(const APlayerController* User) const
{
	// Full, out past the door plane, suit off: the hold ends (any fraction counts)
	return GetRefusal(User).IsEmpty();
}

void AEvaJetTopUpValve::OnUseStarted(APlayerController* User)
{
	Super::OnUseStarted(User);
	if (!HasAuthority() || !User)
	{
		return;
	}
	FValveFill& Fill = Filling.FindOrAdd(User);
	Fill.PendingPercent = 0.0f;
	Fill.UntilFlush = FlushSeconds;
	SetActorTickEnabled(true);
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: %s is topping up their Gibby Jets."), *GetName(), *GetNameSafe(User->PlayerState.Get()));
}

void AEvaJetTopUpValve::OnUseStopped(APlayerController* User, bool bCompleted)
{
	Super::OnUseStopped(User, bCompleted);
	if (!HasAuthority())
	{
		return;
	}
	FValveFill Fill;
	if (Filling.RemoveAndCopyValue(User, Fill) && User && Fill.PendingPercent > 0.0f)
	{
		// The last bit since the previous flush counts too
		bool bFilledUp = false;
		FlushFill(User, Fill.PendingPercent, bFilledUp);
		if (bFilledUp)
		{
			MulticastFullDing();
		}
	}
	if (User)
	{
		float Percent = 0.0f;
		bool bInfinite = false;
		TTMEvaPhysicsBridge::GetJetTankPercent(TTMEvaValveLocal::EvaValvePawnOf(User), Percent, bInfinite);
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: %s stopped topping up at %.0f%%."), *GetName(), *GetNameSafe(User->PlayerState.Get()), Percent);
	}
}

bool AEvaJetTopUpValve::FlushFill(APlayerController* User, float& InOutPendingPercent, bool& bOutFilledUp) const
{
	bOutFilledUp = false;
	ACharacter* Character = TTMEvaValveLocal::EvaValvePawnOf(User);
	float Percent = 0.0f;
	bool bInfinite = false;
	if (!TTMEvaPhysicsBridge::GetJetTankPercent(Character, Percent, bInfinite) || bInfinite)
	{
		InOutPendingPercent = 0.0f;
		return false;
	}
	const float NewPercent = FMath::Min(100.0f, Percent + InOutPendingPercent);
	InOutPendingPercent = 0.0f;
	if (NewPercent > Percent)
	{
		// Quiet: every 0.25 s flush would log a line; OnUseStarted / OnUseStopped log the fill's start and stop
		TTMEvaPhysicsBridge::SetJetTank(Character, NewPercent / 100.0f, nullptr);
		bOutFilledUp = Percent < TTMEvaValveLocal::EvaValveFullPercent && NewPercent >= TTMEvaValveLocal::EvaValveFullPercent;
	}
	return NewPercent < TTMEvaValveLocal::EvaValveFullPercent;
}

void AEvaJetTopUpValve::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Every machine but a dedicated server: the dial ticks while anyone holds it
	const bool bSounding = IsPressed() && TTMEvaValveLocal::EvaValveDraws(GetWorld());
	if (bSounding)
	{
		UpdateValveSound(DeltaSeconds);
	}
	if (!HasAuthority())
	{
		if (!bSounding)
		{
			SetActorTickEnabled(false);
		}
		return;
	}
	const float RatePerSecond = 100.0f / FMath::Max(0.5f, AEvaAirlock::GetTuningFor(this).ValveRefillSeconds);
	for (auto It = Filling.CreateIterator(); It; ++It)
	{
		APlayerController* User = It->Key.Get();
		if (!User)
		{
			It.RemoveCurrent();
			continue;
		}
		FValveFill& Fill = It->Value;
		Fill.PendingPercent += RatePerSecond * DeltaSeconds;
		Fill.UntilFlush -= DeltaSeconds;
		if (Fill.UntilFlush <= 0.0f)
		{
			Fill.UntilFlush += FMath::Max(0.05f, FlushSeconds);
			// Full: the hold ends on the controller's next CanContinueUse poll
			bool bFilledUp = false;
			FlushFill(User, Fill.PendingPercent, bFilledUp);
			if (bFilledUp)
			{
				MulticastFullDing();
			}
		}
	}
	if (Filling.Num() == 0 && !bSounding)
	{
		SetActorTickEnabled(false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Headless check (not in Shipping): ttm.EvaValveTest [quit] on the listen host's pawn. Suits the pawn, empties the tank,
// spawns a valve and holds it through the valve's own Use calls: about half full at 3 s, full by 6.3 s and the hold
// ended by CanContinueUse, refused 3 m outside the rear door plane. Logs VALVETEST lines.

#if !UE_BUILD_SHIPPING

namespace TTMEvaValveTestLocal
{
	struct FEvaValveTestRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AEvaJetTopUpValve> Valve;
		FTSTicker::FDelegateHandle Handle;
		bool bQuit = false;
		int32 Stage = 0;
		double StageAt = 0.0;
		double StartedAt = -1.0;
		bool bHalfChecked = false;
		TArray<FString> Fails;
		FString Results;

		static TUniquePtr<FEvaValveTestRun>& Active()
		{
			static TUniquePtr<FEvaValveTestRun> Run;
			return Run;
		}

		FEvaValveTestRun(UWorld* InWorld, bool bInQuit) : World(InWorld), bQuit(bInQuit)
		{
			Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FEvaValveTestRun::Tick));
		}

		~FEvaValveTestRun()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
		}

		void Check(bool bOk, const FString& What)
		{
			UE_LOG(LogEVA, Display, TEXT("VALVETEST %s %s"), bOk ? TEXT("ok") : TEXT("FAIL"), *What);
			Results += (Results.IsEmpty() ? TEXT("") : TEXT(" | ")) + What;
			if (!bOk)
			{
				Fails.Add(What);
			}
		}

		bool Finish()
		{
			const bool bPass = Fails.Num() == 0;
			UE_LOG(LogEVA, Display, TEXT("VALVETEST %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Results);
			if (AEvaJetTopUpValve* Spawned = Valve.Get())
			{
				Spawned->Destroy();
			}
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			}
			return false;
		}

		bool Tick(float)
		{
			UWorld* W = World.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			const double Now = W ? W->GetTimeSeconds() : 0.0;
			if (!W)
			{
				return false;
			}
			float Percent = 0.0f;
			bool bInfinite = false;
			switch (Stage)
			{
			case 0:	// the pawn, then the suit
				if (Now > 60.0)
				{
					Check(false, TEXT("no pawn after 60 s"));
					return Finish();
				}
				// After the level's own MissionStart (it puts every suit back in its locker 0.3 s in)
				if (Character && W->GetAuthGameMode() && Now >= 5.0)
				{
					UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Character);
					if (!Suit)
					{
						Check(false, TEXT("the pawn has no suit component"));
						return Finish();
					}
					Suit->ServerSetSuited(true, nullptr, TEXT("ttm.EvaValveTest"));
					Stage = 1;
					StageAt = Now;
				}
				return true;

			case 1:	// empty the tank, spawn the valve beside the pawn
				if (Now - StageAt < 0.5)
				{
					return true;
				}
				if (!TTMEvaPhysicsBridge::SetJetTank(Character, 0.0f))
				{
					Check(false, TEXT("SetJetTank refused"));
					return Finish();
				}
				// Into the hold, 2.5 m in from the rear door (the level's player start may be out on the apron)
				if (const AEvaAirlock* Lock = AEvaAirlock::Get(W))
				{
					FVector Centre;
					FVector Outward;
					Lock->GetHatchPlane(Centre, Outward);
					const FVector Inside = Centre - Outward.GetSafeNormal2D() * 250.0f;
					Character->TeleportTo(FVector(Inside.X, Inside.Y, Centre.Z), Character->GetActorRotation(), false, true);
					UE_LOG(LogEVA, Display, TEXT("VALVETEST setup: rear door plane at %s out %s; pawn to %s"), *Centre.ToCompactString(),
						*Outward.ToCompactString(), *Character->GetActorLocation().ToCompactString());
				}
				{
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					Valve = W->SpawnActor<AEvaJetTopUpValve>(Character->GetActorLocation() + Character->GetActorForwardVector() * 60.0f,
						FRotator::ZeroRotator, Params);
				}
				Stage = 2;
				StageAt = Now;
				return true;

			case 2:	// start the hold
			{
				if (Now - StageAt < 0.2)
				{
					return true;
				}
				AEvaJetTopUpValve* V = Valve.Get();
				FText Refusal;
				if (!V || !V->CanStartUse(PC, Refusal))
				{
					Check(false, FString::Printf(TEXT("refused at the start: %s (inside the door plane: %s)"), *Refusal.ToString(),
						V && V->IsInsideDoorPlane(Character->GetActorLocation()) ? TEXT("yes") : TEXT("no")));
					return Finish();
				}
				TTMEvaPhysicsBridge::GetJetTankPercent(Character, Percent, bInfinite);
				Check(Percent <= 0.5f, FString::Printf(TEXT("tank %.1f%% at the start"), Percent));
				V->OnUseStarted(PC);
				StartedAt = Now;
				Stage = 3;
				return true;
			}

			case 3:	// hold like the controller: CanContinueUse polled, stop when it says so
			{
				AEvaJetTopUpValve* V = Valve.Get();
				if (!V)
				{
					Check(false, TEXT("the valve went away"));
					return Finish();
				}
				const double Held = Now - StartedAt;
				TTMEvaPhysicsBridge::GetJetTankPercent(Character, Percent, bInfinite);
				if (!bHalfChecked && Held >= 3.0)
				{
					bHalfChecked = true;
					Check(Percent >= 42.0f && Percent <= 54.0f, FString::Printf(TEXT("tank %.1f%% after %.2f s held (want about 50)"), Percent, Held));
				}
				if (!V->CanContinueUse(PC))
				{
					UE_LOG(LogEVA, Display, TEXT("VALVETEST stop: \"%s\" (pawn at %s, filling %d)"), *V->GetRefusal(PC).ToString(),
						*Character->GetActorLocation().ToCompactString(), V->GetFillingCount());
					V->OnUseStopped(PC, false);
					TTMEvaPhysicsBridge::GetJetTankPercent(Character, Percent, bInfinite);
					Check(Percent >= 99.5f && Held >= 5.5 && Held <= 6.6, FString::Printf(TEXT("full (%.1f%%), hold ended after %.2f s (want 6)"), Percent, Held));
					Check(V->GetFillingCount() == 0, TEXT("nobody filling after the stop"));
					// Outside the rear door plane: refused (only with an airlock in the level)
					if (const AEvaAirlock* Lock = AEvaAirlock::Get(W))
					{
						FVector Centre;
						FVector Outward;
						Lock->GetHatchPlane(Centre, Outward);
						Check(!V->IsInsideDoorPlane(Centre + Outward.GetSafeNormal() * 300.0f) && V->IsInsideDoorPlane(Centre - Outward.GetSafeNormal() * 300.0f),
							TEXT("3 m outside the rear door refused, 3 m inside allowed"));
					}
					return Finish();
				}
				if (Held > 9.0)
				{
					V->OnUseStopped(PC, false);
					Check(false, FString::Printf(TEXT("still filling after 9 s (%.1f%%)"), Percent));
					return Finish();
				}
				return true;
			}

			default:
				return false;
			}
		}
	};

	void EvaValveTestCommand(const TArray<FString>& Args, UWorld* World)
	{
		bool bQuit = false;
		for (const FString& Arg : Args)
		{
			bQuit |= Arg.Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		}
		if (World)
		{
			FEvaValveTestRun::Active() = MakeUnique<FEvaValveTestRun>(World, bQuit);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GEvaValveTestCommand(
		TEXT("ttm.EvaValveTest"),
		TEXT("F6e-2 headless JET TOP-UP valve test on the listen host's pawn: ttm.EvaValveTest [quit]. Logs VALVETEST lines."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EvaValveTestCommand));
}

#endif // !UE_BUILD_SHIPPING

#undef LOCTEXT_NAMESPACE
