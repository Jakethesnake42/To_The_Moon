// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaCrewOutsideLamp.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Flight/FlightDeckConsole.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "EvaCrewOutsideLamp"

namespace TTMEvaLampLocal
{
	const TCHAR* const EvaLampCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const EvaLampConePath = TEXT("/Engine/BasicShapes/Cone.Cone");

	/** Refresh period (s): fast enough for the 1 Hz blink's 0.3 s dark part (the recount walks a handful of pawns). */
	constexpr float EvaLampRefreshPeriod = 0.05f;

	/** Lens centres across the bar's face (cm, +Y), legends under them (Docs/Art/EVA_Brief.md section 11). */
	constexpr float EvaLampCrewY = -3.5f;
	constexpr float EvaLampAdriftY = 4.5f;
	constexpr float EvaLampLegendZ = -2.8f;

	/** The console art's socket for the bar, and how many refreshes (20 Hz) BeginPlay keeps trying it (the console may
	 *  put its art on after this lamp's BeginPlay). */
	const FName EvaLampConsoleSocket(TEXT("CrewBar"));
	constexpr int32 EvaLampSnapTries = 40;

	TSoftObjectPtr<UStaticMesh> EvaLampKitMesh(const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/Art/FirstPlayable/Meshes/%s.%s"), Name, Name)));
	}

	UStaticMesh* EvaLampLoadIfPresent(const TSoftObjectPtr<UStaticMesh>& Asset)
	{
		const FSoftObjectPath& Path = Asset.ToSoftObjectPath();
		if (Path.IsNull() || !FPackageName::DoesPackageExist(Path.GetLongPackageName()))
		{
			return nullptr;
		}
		return Asset.LoadSynchronous();
	}

	/** Puts the art on a lens at its socket spot (scale 1, no turn). */
	void EvaLampApplyArt(UStaticMeshComponent* Mesh, UStaticMesh* Art, float Y)
	{
		if (Mesh && Art)
		{
			Mesh->SetStaticMesh(Art);
			Mesh->SetRelativeLocationAndRotation(FVector(0.0f, Y, 0.0f), FRotator::ZeroRotator);
			Mesh->SetRelativeScale3D(FVector::OneVector);
		}
	}
}

AEvaCrewOutsideLamp::AEvaCrewOutsideLamp()
{
	using namespace TTMEvaLampLocal;

	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LampCube(EvaLampCubePath);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LampCone(EvaLampConePath);
	UStaticMesh* const LampCubeMesh = LampCube.Get();
	UStaticMesh* const LampConeMesh = LampCone.Get();

	auto MakeLens = [this](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale)
	{
		UStaticMeshComponent* Lens = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Lens->SetupAttachment(Root);
		Lens->SetStaticMesh(Mesh);
		Lens->SetRelativeLocationAndRotation(Location, Rotation);
		Lens->SetRelativeScale3D(Scale);
		Lens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lens->SetCanEverAffectNavigation(false);
		Lens->SetCastShadow(false);
		return Lens;
	};
	// CREW OUT: a 5 cm square on its point (a cube turned 45 degrees about +X), the lit one 0.7 cm proud
	const FRotator Diamond(0.0f, 0.0f, 45.0f);
	LensMesh = MakeLens(TEXT("LensMesh"), LampCubeMesh, FVector(0.5f, EvaLampCrewY, 0.0f), Diamond, FVector(0.012f, 0.05f, 0.05f));
	LitMesh = MakeLens(TEXT("LitMesh"), LampCubeMesh, FVector(1.2f, EvaLampCrewY, 0.0f), Diamond, FVector(0.01f, 0.047f, 0.047f));
	LitMesh->SetVisibility(false);
	// ADRIFT: a 6 cm triangle pointing up (a flattened cone seen from the front)
	AdriftLensMesh = MakeLens(TEXT("AdriftLensMesh"), LampConeMesh, FVector(0.5f, EvaLampAdriftY, -0.5f), FRotator::ZeroRotator, FVector(0.012f, 0.06f, 0.055f));
	AdriftLitMesh = MakeLens(TEXT("AdriftLitMesh"), LampConeMesh, FVector(1.2f, EvaLampAdriftY, -0.5f), FRotator::ZeroRotator, FVector(0.01f, 0.057f, 0.052f));
	AdriftLitMesh->SetVisibility(false);

	BarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarMesh"));
	BarMesh->SetupAttachment(Root);
	BarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BarMesh->SetCanEverAffectNavigation(false);
	BarMesh->SetVisibility(false);

	auto MakeLegend = [this](const TCHAR* Name, float Y, const FText& Text)
	{
		UTextRenderComponent* Legend = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Legend->SetupAttachment(Root);
		Legend->SetRelativeLocation(FVector(0.6f, Y, EvaLampLegendZ - 1.0f));
		Legend->SetHorizontalAlignment(EHTA_Center);
		Legend->SetVerticalAlignment(EVRTA_TextTop);
		Legend->SetWorldSize(1.4f);
		Legend->SetText(Text);
		Legend->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Legend->SetCanEverAffectNavigation(false);
		return Legend;
	};
	Label = MakeLegend(TEXT("Label"), EvaLampCrewY, LOCTEXT("LampLabel", "CREW OUT"));
	AdriftLabel = MakeLegend(TEXT("AdriftLabel"), EvaLampAdriftY, LOCTEXT("AdriftLabel", "ADRIFT"));

	LampOffMeshAsset = EvaLampKitMesh(TEXT("SM_FlightDeck_CrewLamp_Off"));
	LampOnMeshAsset = EvaLampKitMesh(TEXT("SM_FlightDeck_CrewLamp_On"));
	AdriftOffMeshAsset = EvaLampKitMesh(TEXT("SM_FlightDeck_AdriftLamp_Off"));
	AdriftOnMeshAsset = EvaLampKitMesh(TEXT("SM_FlightDeck_AdriftLamp_On"));
	BarMeshAsset = EvaLampKitMesh(TEXT("SM_FlightDeck_CrewBar"));
}

void AEvaCrewOutsideLamp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLook();
}

void AEvaCrewOutsideLamp::ApplyLook()
{
	using namespace TTMEvaLampLocal;

	// The art, if it is imported (looked up by name, never a hard reference: a missing asset keeps the placeholder)
	if (!bArtApplied)
	{
		bArtApplied = true;
		UStaticMesh* CrewOff = EvaLampLoadIfPresent(LampOffMeshAsset);
		UStaticMesh* CrewOn = EvaLampLoadIfPresent(LampOnMeshAsset);
		UStaticMesh* AdriftOff = EvaLampLoadIfPresent(AdriftOffMeshAsset);
		UStaticMesh* AdriftOn = EvaLampLoadIfPresent(AdriftOnMeshAsset);
		EvaLampApplyArt(LensMesh, CrewOff, EvaLampCrewY);
		EvaLampApplyArt(LitMesh, CrewOn, EvaLampCrewY);
		EvaLampApplyArt(AdriftLensMesh, AdriftOff, EvaLampAdriftY);
		EvaLampApplyArt(AdriftLitMesh, AdriftOn, EvaLampAdriftY);
		// The art's lit and unlit lenses sit on the same spot: one shows at a time
		bCrewLensArt = CrewOff && CrewOn;
		bAdriftLensArt = AdriftOff && AdriftOn;
		if (UStaticMesh* Bar = EvaLampLoadIfPresent(BarMeshAsset))
		{
			// The housing's pivot is the face's bottom front edge; the lenses then sit on its sockets
			BarMesh->SetStaticMesh(Bar);
			BarMesh->SetVisibility(true);
			if (Bar->FindSocket(TEXT("Lamp_CrewOutside")))
			{
				LensMesh->AttachToComponent(BarMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Lamp_CrewOutside"));
				LitMesh->AttachToComponent(BarMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Lamp_CrewOutside"));
			}
			if (Bar->FindSocket(TEXT("Lamp_Adrift")))
			{
				AdriftLensMesh->AttachToComponent(BarMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Lamp_Adrift"));
				AdriftLitMesh->AttachToComponent(BarMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Lamp_Adrift"));
			}
			// CREW OUT and ADRIFT are printed on the bar's face (the counts are on the pilot's panel line)
			if (Label) { Label->SetVisibility(false); }
			if (AdriftLabel) { AdriftLabel->SetVisibility(false); }
		}
	}
	if (bCrewLensArt && LensMesh)
	{
		LensMesh->SetVisibility(!bCrewLit);
	}
	if (bAdriftLensArt && AdriftLensMesh)
	{
		AdriftLensMesh->SetVisibility(!bAdriftLit);
	}
	if (LitMaterial && LitMesh)
	{
		LitMesh->SetMaterial(0, LitMaterial);
	}
	if (AdriftLitMaterial && AdriftLitMesh)
	{
		AdriftLitMesh->SetMaterial(0, AdriftLitMaterial);
	}
	if (Label)
	{
		Label->SetTextRenderColor(bCrewLit ? LitLabelColor : UnlitLabelColor);
	}
	if (AdriftLabel)
	{
		AdriftLabel->SetTextRenderColor(bAdriftLit ? AdriftLitLabelColor : UnlitLabelColor);
	}
}

bool AEvaCrewOutsideLamp::TrySnapToConsole(bool bAttach)
{
	using namespace TTMEvaLampLocal;

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	for (TActorIterator<AFlightDeckConsole> It(World); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh->DoesSocketExist(EvaLampConsoleSocket))
			{
				if (bAttach)
				{
					Root->SetMobility(EComponentMobility::Movable);
					AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, EvaLampConsoleSocket);
				}
				else
				{
					const FTransform At = Mesh->GetSocketTransform(EvaLampConsoleSocket, RTS_World);
					SetActorLocationAndRotation(At.GetLocation(), At.GetRotation());
				}
				return true;
			}
		}
	}
	return false;
}

void AEvaCrewOutsideLamp::SnapToConsole()
{
#if WITH_EDITOR
	Modify();
#endif
	if (!TrySnapToConsole(false))
	{
		UE_LOG(LogEVA, Warning, TEXT("[EVA] %s: no AFlightDeckConsole with a CrewBar socket in this level (import SM_FlightDeck_Console with --set EVA)."), *GetName());
	}
}

void AEvaCrewOutsideLamp::BeginPlay()
{
	if (!AdriftBuzzSound)
	{
		AdriftBuzzSound = TTMEva::LoadEvaSfx(TEXT("SFX_AdriftBuzzer"), TEXT("SFX_LaunchKeyBuzzer"));
	}
	if (!CrewOutBlipSound)
	{
		CrewOutBlipSound = TTMEva::LoadEvaSfx(TEXT("SFX_CrewOutBlip"));
	}
	Super::BeginPlay();
	ApplyLook();
	if (bSnapToConsole)
	{
		bSnapped = TrySnapToConsole(true);
	}

	// Cosmetic, on every machine that draws (the lamps follow the replicated crew state)
	UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer)
	{
		World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &AEvaCrewOutsideLamp::Refresh, TTMEvaLampLocal::EvaLampRefreshPeriod, true);
	}
}

void AEvaCrewOutsideLamp::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}
	if (IsValid(BuzzAudio))
	{
		BuzzAudio->Stop();
		BuzzAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AEvaCrewOutsideLamp::Refresh()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// The console may get its art after this lamp's BeginPlay: keep trying its CrewBar socket for a couple of seconds
	if (bSnapToConsole && !bSnapped && SnapTries < TTMEvaLampLocal::EvaLampSnapTries)
	{
		++SnapTries;
		bSnapped = TrySnapToConsole(true);
	}
	int32 Clipped = 0;
	int32 Adrift = 0;
	AEvaAirlock::CountCrewOutside(this, Clipped, Adrift);
	if (Clipped != ShownClipped || Adrift != ShownAdrift)
	{
		ShownClipped = Clipped;
		ShownAdrift = Adrift;
		const int32 Total = Clipped + Adrift;
		if (Label)
		{
			Label->SetText(Total <= 0 ? LOCTEXT("LampLabelIdle", "CREW OUT") : FText::Format(LOCTEXT("LampLabelCount", "CREW OUT {0}"), Total));
		}
	}
	// F6c: the most urgent adrift crew member's beacon under the lamp ("ADRIFT 0:41", "ADRIFT TUG"); the count when two
	// are out with no clock running
	if (AdriftLabel)
	{
		FString Beacon;
		const bool bBeacon = Adrift > 0 && UOutsideStateComponent::BuildMostUrgentBeaconText(this, Beacon) && !Beacon.IsEmpty();
		const FText NewText = Adrift <= 0 ? LOCTEXT("AdriftLabelIdle", "ADRIFT")
			: (bBeacon ? FText::Format(LOCTEXT("AdriftLabelBeacon", "ADRIFT {0}"), FText::FromString(Beacon))
				: FText::Format(LOCTEXT("AdriftLabelCount", "ADRIFT {0}"), Adrift));
		if (NewText.ToString() != ShownAdriftText)
		{
			ShownAdriftText = NewText.ToString();
			AdriftLabel->SetText(NewText);
		}
	}

	// CREW OUT steady while anyone is past the hatch; ADRIFT blinks red with the buzzer once per blink (only red blinks)
	const bool bNewCrewLit = Clipped + Adrift > 0;
	bool bNewAdriftLit = false;
	if (Adrift > 0)
	{
		const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
		const double Now = World->GetTimeSeconds();
		bNewAdriftLit = TTMEva::IsAdriftBlinkOn(Now, Tuning);
		const int64 Blink = TTMEva::GetAdriftBlinkIndex(Now, Tuning);
		if (AdriftBuzzSound && AdriftBuzzSound->IsLooping())
		{
			// SFX_AdriftBuzzer is a 1 s loop: it runs from the bar for as long as anyone is adrift, started on a blink
			if (!IsValid(BuzzAudio) || !BuzzAudio->IsPlaying())
			{
				BuzzAudio = UGameplayStatics::SpawnSoundAttached(AdriftBuzzSound, Root);
			}
		}
		else if (AdriftBuzzSound && Blink != LastBuzzBlink)
		{
			LastBuzzBlink = Blink;
			UGameplayStatics::PlaySoundAtLocation(this, AdriftBuzzSound, GetActorLocation());
		}
	}
	else
	{
		LastBuzzBlink = -1;
		if (IsValid(BuzzAudio))
		{
			BuzzAudio->Stop();
			BuzzAudio = nullptr;
		}
	}
	if (bNewCrewLit != bCrewLit)
	{
		bCrewLit = bNewCrewLit;
		if (LitMesh)
		{
			LitMesh->SetVisibility(bCrewLit);
		}
		if (bCrewLensArt && LensMesh)
		{
			LensMesh->SetVisibility(!bCrewLit);
		}
		if (bCrewLit && CrewOutBlipSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, CrewOutBlipSound, GetActorLocation());
		}
		if (Label)
		{
			Label->SetTextRenderColor(bCrewLit ? LitLabelColor : UnlitLabelColor);
		}
	}
	if (bNewAdriftLit != bAdriftLit)
	{
		bAdriftLit = bNewAdriftLit;
		if (AdriftLitMesh)
		{
			AdriftLitMesh->SetVisibility(bAdriftLit);
		}
		if (bAdriftLensArt && AdriftLensMesh)
		{
			AdriftLensMesh->SetVisibility(!bAdriftLit);
		}
		if (AdriftLabel)
		{
			AdriftLabel->SetTextRenderColor(bAdriftLit ? AdriftLitLabelColor : UnlitLabelColor);
		}
	}
}

#undef LOCTEXT_NAMESPACE
