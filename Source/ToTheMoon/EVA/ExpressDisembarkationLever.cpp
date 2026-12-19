// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/ExpressDisembarkationLever.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaTypes.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ExpressDisembarkationLever"

namespace TTMExpressLeverLocal
{
	const TCHAR* const ExpressLeverCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** The panel art's sockets (Docs/Art/Brief_Stage9_Lever.md section 3e). */
	const FName ExpressLeverSocketGuard(TEXT("GuardHinge"));
	const FName ExpressLeverSocketLever(TEXT("LeverPivot"));
	const FName ExpressLeverSocketNeedle(TEXT("GaugeNeedle"));
	const FName ExpressLeverSocketLamp(TEXT("Lamp_Interlock"));
	const FName ExpressLeverSocketUse(TEXT("UsePoint"));

	/** The same places without the art, in the actor frame (+X out of the wall, +Z up, +Y = the reader's left: the
	 *  brief's u is -Y). */
	const FVector ExpressLeverGuardAt(7.0f, -24.0f, 21.0f);
	const FVector ExpressLeverPivotAt(8.2f, -24.0f, -24.0f);
	const FVector ExpressLeverNeedleAt(4.7f, 26.0f, -15.0f);
	const FVector ExpressLeverLampAt(3.6f, 4.0f, -14.0f);
	/** The art's LeverPivot frame is turned yaw 180 (its +X into the wall), so pitch + fires the arm out toward the player. */
	const FRotator ExpressLeverPivotRot(0.0f, 180.0f, 0.0f);
	/** The face sockets' frame (GaugeNeedle, Lamp_Interlock): P 90 Y 180, so local +X up, +Z out of the face. */
	const FRotator ExpressLeverFaceRot(90.0f, 180.0f, 0.0f);
	/** The mount snaps only to a socket this close (cm), so a far-off copy of the bulkhead is never taken. */
	constexpr float ExpressLeverMountReachCm = 500.0f;
	const FVector ExpressLeverUseAt(22.0f, -24.0f, 9.0f);

	/** Motion (brief 3f): guard up in 0.25 s, down in 0.2 s; the lever's fire 0.1 s, its return 0.3 s (0.6 s from fired). */
	constexpr float ExpressLeverGuardUpSeconds = 0.25f;
	constexpr float ExpressLeverGuardDownSeconds = 0.2f;
	constexpr float ExpressLeverFireSeconds = 0.1f;
	constexpr float ExpressLeverReturnSeconds = 0.3f;
	constexpr float ExpressLeverReturnFromFiredSeconds = 0.6f;
	/** The INTERLOCK lamp's blink while held open: 0.7 s on, 0.3 s off. */
	constexpr float ExpressLeverBlinkOnFraction = 0.7f;
	/** The guard's drop sound is the flip at this pitch. */
	constexpr float ExpressLeverGuardDropPitch = 0.85f;
	constexpr float ExpressLeverTickSeconds = 1.0f / 30.0f;
	/** The needle swings to E in 0.5 s at a cycle (fill per second), then follows the refill. */
	constexpr float ExpressLeverNeedleDropPerSecond = 2.0f;

	FText ExpressLeverStripTag(const FText& Refusal)
	{
		FString Text = Refusal.ToString();
		Text.RemoveFromStart(TEXT("[Ship] "));
		return FText::FromString(Text);
	}

	float ExpressLeverApproach(float Current, float Target, float DegPerSecond, float DeltaSeconds)
	{
		const float Step = FMath::Max(0.0f, DegPerSecond) * DeltaSeconds;
		return FMath::Abs(Target - Current) <= Step ? Target : Current + FMath::Sign(Target - Current) * Step;
	}

	UTextRenderComponent* ExpressLeverMakeText(AActor* Owner, const TCHAR* Name, const FVector& At, float Size)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetRelativeLocation(At);
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Text->SetCanEverAffectNavigation(false);
		return Text;
	}
}

AExpressDisembarkationLever::AExpressDisembarkationLever()
{
	using namespace TTMExpressLeverLocal;

	// Cosmetic motion on every machine (not on a dedicated server: BeginPlay turns it off there)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = ExpressLeverTickSeconds;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LeverCube(ExpressLeverCubePath);

	// Placeholder: the 80 W x 64 H x 3 back plate (the art replaces it)
	BaseMesh->SetStaticMesh(LeverCube.Get());
	BaseMesh->SetRelativeLocation(FVector(1.5f, 0.0f, 0.0f));
	BaseMesh->SetRelativeScale3D(FVector(0.03f, 0.8f, 0.64f));
	BaseMesh->SetCollisionProfileName(TEXT("NoCollision"));
	// The base class's moving part is unused (the guard and the lever are their own parts)
	MovingMesh->SetVisibility(false);
	MovingMesh->SetCollisionProfileName(TEXT("NoCollision"));

	GuardHinge = CreateDefaultSubobject<USceneComponent>(TEXT("GuardHinge"));
	GuardHinge->SetupAttachment(BaseMesh);
	GuardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GuardMesh"));
	GuardMesh->SetupAttachment(GuardHinge);
	GuardMesh->SetStaticMesh(LeverCube.Get());
	// The 22 W x 24 H x 17 deep box hangs from the hinge (its centre 12 below, 1.5 behind the hinge line)
	GuardMesh->SetRelativeLocation(FVector(1.5f, 0.0f, -12.0f));
	GuardMesh->SetRelativeScale3D(FVector(0.17f, 0.22f, 0.24f));
	GuardMesh->SetCollisionProfileName(TEXT("NoCollision"));
	GuardMesh->SetCanEverAffectNavigation(false);

	LeverPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeverPivot"));
	LeverPivot->SetupAttachment(BaseMesh);
	LeverMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeverMesh"));
	LeverMesh->SetupAttachment(LeverPivot);
	LeverMesh->SetStaticMesh(LeverCube.Get());
	// A 2.4 x 2.4 x 28 arm standing up from the pivot (the D-handle comes with the art)
	LeverMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 14.0f));
	LeverMesh->SetRelativeScale3D(FVector(0.024f, 0.024f, 0.28f));
	LeverMesh->SetCollisionProfileName(TEXT("NoCollision"));
	LeverMesh->SetCanEverAffectNavigation(false);

	NeedleFrame = CreateDefaultSubobject<USceneComponent>(TEXT("NeedleFrame"));
	NeedleFrame->SetupAttachment(BaseMesh);
	NeedleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NeedleMesh"));
	NeedleMesh->SetupAttachment(NeedleFrame);
	NeedleMesh->SetStaticMesh(LeverCube.Get());
	// A 7.5 cm blade along the frame's +X (the needle's "up")
	NeedleMesh->SetRelativeLocation(FVector(3.75f, 0.0f, 0.3f));
	NeedleMesh->SetRelativeScale3D(FVector(0.075f, 0.006f, 0.004f));
	NeedleMesh->SetCollisionProfileName(TEXT("NoCollision"));
	NeedleMesh->SetCanEverAffectNavigation(false);

	InterlockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InterlockMesh"));
	InterlockMesh->SetupAttachment(BaseMesh);
	InterlockMesh->SetCollisionProfileName(TEXT("NoCollision"));
	InterlockMesh->SetCanEverAffectNavigation(false);
	InterlockMesh->SetVisibility(false);

	// Placeholder words on the plate's face (+X), reading upright
	SignText = ExpressLeverMakeText(this, TEXT("SignText"), FVector(3.5f, 16.0f, 18.0f), 4.0f);
	SignText->SetupAttachment(Root);
	SignText->SetText(LOCTEXT("SignPlaceholder", "EXPRESS\nDISEMBARKATION"));
	SignText->SetTextRenderColor(FColor(0xF2, 0xE8, 0xCF));
	GaugeText = ExpressLeverMakeText(this, TEXT("GaugeText"), FVector(3.5f, 26.0f, -26.0f), 2.4f);
	GaugeText->SetupAttachment(Root);
	InterlockText = ExpressLeverMakeText(this, TEXT("InterlockText"), FVector(3.5f, 4.0f, -14.0f), 2.4f);
	InterlockText->SetupAttachment(Root);

	// The use box round the gate (u +10 to +38, v -30 to +23, X 0 to 22), grown 8 cm out and 10 cm down so a crew member
	// on the floor below (eye 165, 1.2 m back, looking up about 35 degrees) finds it
	UseZone->SetBoxExtent(FVector(15.0f, 14.0f, 31.5f));
	UseZone->SetRelativeLocation(FVector(15.0f, -24.0f, -8.5f));
}

void AExpressDisembarkationLever::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AExpressDisembarkationLever::ApplyArt()
{
	using namespace TTMExpressLeverLocal;

	UStaticMesh* Panel = TTMEva::LoadEvaArt(TEXT("SM_Cabin_ExpressPanel"));
	bPanelArt = Panel != nullptr;
	if (Panel && BaseMesh)
	{
		if (BaseMesh->GetStaticMesh() != Panel)
		{
			BaseMesh->SetStaticMesh(Panel);
		}
		BaseMesh->SetRelativeTransform(FTransform::Identity);
	}
	// The frames on the art's sockets (else the brief's spots; with the placeholder plate scaled, they hang off the root)
	USceneComponent* FrameParent = bPanelArt ? static_cast<USceneComponent*>(BaseMesh.Get()) : static_cast<USceneComponent*>(Root.Get());
	TTMEva::AttachEvaArt(GuardHinge, FrameParent, ExpressLeverSocketGuard, FTransform(ExpressLeverGuardAt));
	TTMEva::AttachEvaArt(LeverPivot, FrameParent, ExpressLeverSocketLever, FTransform(ExpressLeverPivotRot, ExpressLeverPivotAt));
	// The needle frame: +Z out of the face (actor +X), +X up (actor +Z), as the art's sockets
	TTMEva::AttachEvaArt(NeedleFrame, FrameParent, ExpressLeverSocketNeedle, FTransform(ExpressLeverFaceRot, ExpressLeverNeedleAt));
	TTMEva::AttachEvaArt(InterlockMesh, FrameParent, ExpressLeverSocketLamp, FTransform(ExpressLeverFaceRot, ExpressLeverLampAt));

	if (UStaticMesh* Guard = TTMEva::LoadEvaArt(TEXT("SM_Cabin_ExpressGuard")))
	{
		GuardMesh->SetStaticMesh(Guard);
		GuardMesh->SetRelativeTransform(FTransform::Identity);
	}
	if (UStaticMesh* LeverArt = TTMEva::LoadEvaArt(TEXT("SM_Cabin_ExpressLever")))
	{
		LeverMesh->SetStaticMesh(LeverArt);
		LeverMesh->SetRelativeTransform(FTransform::Identity);
	}
	if (UStaticMesh* Needle = TTMEva::LoadEvaArt(TEXT("SM_DockStation_DialNeedle")))
	{
		NeedleMesh->SetStaticMesh(Needle);
		NeedleMesh->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(1.5f)));
	}
	InterlockSealedMesh = TTMEva::LoadEvaArt(TEXT("SM_Express_Interlock_Sealed"));
	InterlockOpenMesh = TTMEva::LoadEvaArt(TEXT("SM_Express_Interlock_Open"));
	InterlockOffMesh = TTMEva::LoadEvaArt(TEXT("SM_Express_Interlock_Off"));
	InterlockMesh->SetVisibility(InterlockSealedMesh != nullptr);
	// The words are printed on the panel and the tile
	SignText->SetVisibility(!bPanelArt);
	GaugeText->SetVisibility(!bPanelArt);
	InterlockText->SetVisibility(!InterlockSealedMesh);
}

AEvaAirlock* AExpressDisembarkationLever::GetAirlock() const
{
	return Airlock ? Airlock.Get() : AEvaAirlock::Get(this);
}

void AExpressDisembarkationLever::AttachToMountSocket()
{
	using namespace TTMExpressLeverLocal;

	UWorld* World = GetWorld();
	if (MountSocket.IsNone() || !World || GetAttachParentActor())
	{
		return;
	}
	// The nearest plain static mesh (not instanced) that carries the socket: SM_Ship_BulkheadA's ExpressLever
	UStaticMeshComponent* Best = nullptr;
	float BestDistSq = FMath::Square(ExpressLeverMountReachCm);
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (*It == this)
		{
			continue;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (!Mesh || Mesh->IsA<UInstancedStaticMeshComponent>() || !Mesh->DoesSocketExist(MountSocket))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Mesh->GetSocketLocation(MountSocket), GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Mesh;
			}
		}
	}
	if (!Best)
	{
		return;	// no bulkhead with the socket nearby: the panel stays where it was placed
	}
	const FVector Was = GetActorLocation();
	AttachToComponent(Best, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget,
		EAttachmentRule::KeepWorld, false), MountSocket);
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s on %s.%s (moved %.1f cm)."), *GetName(), *GetNameSafe(Best->GetOwner()),
		*MountSocket.ToString(), FVector::Dist(Was, GetActorLocation()));
}

void AExpressDisembarkationLever::BeginPlay()
{
	// Every machine, the same result: the panel on the bulkhead's ExpressLever socket (if the art has it)
	AttachToMountSocket();
	ApplyArt();
	if (!AlarmSound) { AlarmSound = TTMEva::LoadEvaSfx(TEXT("SFX_ExpressAlarm"), TEXT("SFX_AirlockBuzz")); }
	if (!InterlockAlarmSound) { InterlockAlarmSound = TTMEva::LoadEvaSfx(TEXT("SFX_InterlockAlarm"), TEXT("SFX_AirlockBuzz")); }
	if (!GuardFlipSound) { GuardFlipSound = TTMEva::LoadEvaSfx(TEXT("SFX_GuardFlip"), TEXT("SFX_ButtonPress")); }
	if (!FireSound) { FireSound = TTMEva::LoadEvaSfx(TEXT("SFX_ClampClunk")); }
	if (!RefillDoneSound) { RefillDoneSound = TTMEva::LoadEvaSfx(TEXT("SFX_FullDing")); }

	Super::BeginPlay();

	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
	}
	if (const AEvaAirlock* Lock = GetAirlock())
	{
		ShownCycles = Lock->GetLeverState().Cycles;
		bShownCyclesSeeded = true;
		bShownGaugeFull = Lock->GetLeverGauge01() >= 1.0f;
		ShownLeverDeg = Lock->GetLeverState().bLeverDown ? LeverFiredDeg : 0.0f;
		ShownGuardDeg = Lock->GetLeverState().bLeverDown ? GuardOpenDeg : 0.0f;
	}
	else
	{
		UE_LOG(LogEVA, Warning, TEXT("[EVA] %s: no AEvaAirlock in the level (set Airlock on the instance)."), *GetName());
	}
	RefreshLook(0.0f);
}

void AExpressDisembarkationLever::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopAlarm();
	Super::EndPlay(EndPlayReason);
}

FVector AExpressDisembarkationLever::GetSoundPoint() const
{
	using namespace TTMExpressLeverLocal;
	if (bPanelArt && BaseMesh && BaseMesh->DoesSocketExist(ExpressLeverSocketUse))
	{
		return BaseMesh->GetSocketLocation(ExpressLeverSocketUse);
	}
	return GetActorTransform().TransformPosition(ExpressLeverUseAt);
}

void AExpressDisembarkationLever::StopAlarm()
{
	if (AlarmComponent)
	{
		AlarmComponent->Stop();
		AlarmComponent = nullptr;
	}
}

void AExpressDisembarkationLever::OnPressedChanged()
{
	using namespace TTMExpressLeverLocal;

	Super::OnPressedChanged();
	UWorld* World = GetWorld();
	const bool bPressedNow = IsPressed();
	if (!World || bPressedNow == bShownPressed)
	{
		return;
	}
	bShownPressed = bPressedNow;
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const AEvaAirlock* Lock = GetAirlock();
	if (bPressedNow)
	{
		// The hold starts: the guard flips up and the alarm sounds (the urgent one with the inner door open)
		PressStartTime = World->GetTimeSeconds();
		if (GuardFlipSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, GuardFlipSound, GetSoundPoint());
		}
		USoundBase* Alarm = (Lock && !Lock->IsInnerSealed()) ? InterlockAlarmSound.Get() : AlarmSound.Get();
		StopAlarm();
		if (Alarm)
		{
			AlarmComponent = UGameplayStatics::SpawnSoundAtLocation(this, Alarm, GetSoundPoint());
		}
	}
	else
	{
		// Released (or fired): the alarm stops; the guard drops if the lever did not fire
		PressStartTime = -1.0;
		StopAlarm();
		if (GuardFlipSound && !(Lock && Lock->GetLeverState().bLeverDown))
		{
			UGameplayStatics::PlaySoundAtLocation(this, GuardFlipSound, GetSoundPoint(), 1.0f, ExpressLeverGuardDropPitch);
		}
	}
}

void AExpressDisembarkationLever::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RefreshLook(DeltaSeconds);
}

void AExpressDisembarkationLever::RefreshLook(float DeltaSeconds)
{
	using namespace TTMExpressLeverLocal;

	const UWorld* World = GetWorld();
	const AEvaAirlock* Lock = GetAirlock();
	if (!World || !Lock)
	{
		return;
	}
	const FEvaLeverNetState& Lever = Lock->GetLeverState();
	const bool bInnerSealed = Lock->IsInnerSealed();
	const double Now = World->GetTimeSeconds();

	// The fire: a clunk where the lever lands
	if (bShownCyclesSeeded && Lever.Cycles > ShownCycles && FireSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FireSound, GetSoundPoint());
	}
	ShownCycles = Lever.Cycles;
	bShownCyclesSeeded = true;

	// Guard: open while held or while the lever is down; the lever: the visible count while held, fired while down
	const float HoldSeconds = FMath::Max(0.3f, Lock->GetTuning().LeverHoldSeconds);
	float LeverTarget = 0.0f;
	float LeverRate = LeverFiredDeg / ExpressLeverReturnSeconds;
	const bool bHeld = IsPressed() && PressStartTime >= 0.0;
	if (Lever.bLeverDown)
	{
		LeverTarget = LeverFiredDeg;
		LeverRate = (LeverFiredDeg - LeverHoldDeg) / ExpressLeverFireSeconds;
	}
	else if (bHeld)
	{
		const float Travel = FMath::Clamp(static_cast<float>(Now - PressStartTime - ExpressLeverGuardUpSeconds) / FMath::Max(0.1f, HoldSeconds - ExpressLeverGuardUpSeconds), 0.0f, 1.0f);
		LeverTarget = LeverHoldDeg * Travel;
		LeverRate = 1000.0f;
	}
	else if (ShownLeverDeg > LeverHoldDeg + 1.0f)
	{
		LeverRate = LeverFiredDeg / ExpressLeverReturnFromFiredSeconds;
	}
	ShownLeverDeg = DeltaSeconds > 0.0f ? ExpressLeverApproach(ShownLeverDeg, LeverTarget, LeverRate, DeltaSeconds) : LeverTarget;
	const bool bGuardOpen = bHeld || Lever.bLeverDown || ShownLeverDeg > 1.0f;
	const float GuardTarget = bGuardOpen ? GuardOpenDeg : 0.0f;
	const float GuardRate = GuardOpenDeg / (bGuardOpen ? ExpressLeverGuardUpSeconds : ExpressLeverGuardDownSeconds);
	ShownGuardDeg = DeltaSeconds > 0.0f ? ExpressLeverApproach(ShownGuardDeg, GuardTarget, GuardRate, DeltaSeconds) : GuardTarget;
	if (GuardHinge)
	{
		GuardHinge->SetRelativeRotation(FRotator(GuardPitchSign * ShownGuardDeg, 0.0f, 0.0f));
	}
	if (LeverPivot)
	{
		LeverPivot->SetRelativeRotation(FRotator(LeverPitchSign * ShownLeverDeg, 0.0f, 0.0f));
	}

	// Gauge: E at a cycle, climbing to FULL over the refill (the replicated end time); the ding at FULL
	const float TrueFill = Lock->GetLeverGauge01();
	ShownNeedleFill = (DeltaSeconds > 0.0f && TrueFill < ShownNeedleFill)
		? FMath::Max(TrueFill, ShownNeedleFill - ExpressLeverNeedleDropPerSecond * DeltaSeconds) : TrueFill;
	const float Fill = ShownNeedleFill;
	if (NeedleMesh)
	{
		NeedleMesh->SetRelativeRotation(FRotator(0.0f, FMath::Lerp(NeedleEmptyDeg, NeedleFullDeg, Fill), 0.0f));
		// The placeholder blade turns about the frame (its pivot is the blade's base)
		if (!bPanelArt && NeedleMesh->GetStaticMesh() && NeedleMesh->GetStaticMesh()->GetName() == TEXT("Cube"))
		{
			const float Rad = FMath::DegreesToRadians(FMath::Lerp(NeedleEmptyDeg, NeedleFullDeg, Fill));
			NeedleMesh->SetRelativeLocation(FVector(3.75f * FMath::Cos(Rad), 3.75f * FMath::Sin(Rad), 0.3f));
		}
	}
	const bool bFull = TrueFill >= 1.0f;
	if (bFull && !bShownGaugeFull && RefillDoneSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, RefillDoneSound, GetSoundPoint(), 0.6f);
	}
	bShownGaugeFull = bFull;
	if (GaugeText && GaugeText->IsVisible())
	{
		const float Refill = FMath::Max(0.0f, Lock->GetTuning().LeverRefillSeconds);
		GaugeText->SetText(FText::FromString(bFull ? FString(TEXT("AIR TANK FULL")) : FString::Printf(TEXT("AIR %.0f/%.0f s"), Fill * Refill, Refill)));
		GaugeText->SetTextRenderColor(bFull ? LampGreenColor : FColor(0xF2, 0xE8, 0xCF));
	}

	// INTERLOCK: green SEALED, red OPEN; blinking 1 Hz (off to Ink) while someone holds the lever with the door open
	const bool bBlinkOff = !bInnerSealed && bHeld && FMath::Fmod(Now - PressStartTime, 1.0) >= ExpressLeverBlinkOnFraction;
	if (InterlockMesh && InterlockSealedMesh)
	{
		UStaticMesh* Want = bInnerSealed ? InterlockSealedMesh.Get() : (bBlinkOff && InterlockOffMesh ? InterlockOffMesh.Get() : InterlockOpenMesh.Get());
		if (Want && InterlockMesh->GetStaticMesh() != Want)
		{
			InterlockMesh->SetStaticMesh(Want);
		}
	}
	if (InterlockText && InterlockText->IsVisible())
	{
		InterlockText->SetText(bInnerSealed ? LOCTEXT("LampSealed", "INTERLOCK\nSEALED") : LOCTEXT("LampOpen", "INTERLOCK\nOPEN"));
		InterlockText->SetTextRenderColor(bInnerSealed ? LampGreenColor : (bBlinkOff ? LampOffColor : LampRedColor));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// IUseInteractable

FText AExpressDisembarkationLever::GetUsePrompt() const
{
	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		return LOCTEXT("PromptNoAirlock", "Express Disembarkation (not connected)");
	}
	return Lock->IsInnerSealed() ? LOCTEXT("Prompt", "Express Disembarkation")
		: LOCTEXT("PromptInterlock", "Express Disembarkation (INTERLOCK OPEN)");
}

float AExpressDisembarkationLever::GetUseHoldSeconds() const
{
	const AEvaAirlock* Lock = GetAirlock();
	return Lock ? FMath::Max(0.0f, Lock->GetTuning().LeverHoldSeconds) : 0.0f;
}

bool AExpressDisembarkationLever::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		return false;
	}
	FText Refusal;
	if (Lock->GetLeverRefusal(Refusal))
	{
		OutWarning = TTMExpressLeverLocal::ExpressLeverStripTag(Refusal);
		return true;
	}
	// The prompt must never be the only place that names the danger (the lamp and the alarm do too)
	if (!Lock->IsInnerSealed())
	{
		OutWarning = LOCTEXT("WarnInterlock", "INTERLOCK OPEN: the cabin vents too. Seal the inner door first");
		return true;
	}
	return false;
}

bool AExpressDisembarkationLever::CanUse(const APlayerController* User) const
{
	return GetAirlock() != nullptr;
}

bool AExpressDisembarkationLever::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	AEvaAirlock* Lock = GetAirlock();
	if (!Lock)
	{
		OutRefusal = LOCTEXT("RefuseNoAirlock", "[Ship] This lever is not connected to an airlock.");
		return false;
	}
	// Checked up front so nobody holds 2 s for nothing (and again at the fire)
	if (Lock->GetLeverRefusal(OutRefusal))
	{
		if (HasAuthority())
		{
			Lock->ServerBuzz(GetSoundPoint());
		}
		return false;
	}
	return true;
}

bool AExpressDisembarkationLever::CanContinueUse(const APlayerController* User) const
{
	// A burst or a cycle that starts mid-hold ends it (the refusal comes at the fire otherwise)
	const AEvaAirlock* Lock = GetAirlock();
	FText Refusal;
	return Lock && !Lock->GetLeverRefusal(Refusal, true);
}

void AExpressDisembarkationLever::OnUseCompleted(APlayerController* User)
{
	AEvaAirlock* Lock = GetAirlock();
	if (!Lock || !HasAuthority())
	{
		return;
	}
	FText Refusal;
	if (!Lock->ServerLeverCycle(User, Refusal))
	{
		TellUser(User, Refusal);
		Lock->ServerBuzz(GetSoundPoint());
	}
}

#undef LOCTEXT_NAMESPACE
