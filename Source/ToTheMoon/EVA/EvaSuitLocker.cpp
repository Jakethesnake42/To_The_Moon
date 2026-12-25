// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaSuitLocker.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitColourBoard.h"
#include "EVA/EvaSuitColours.h"
#include "EVA/EvaSuitComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonPlayerState.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Vitals/CrewVitalsComponent.h"

#define LOCTEXT_NAMESPACE "EvaSuitLocker"

namespace TTMEvaLockerLocal
{
	const TCHAR* const EvaLockerCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const EvaLockerCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** Placeholder suit pegs made in the constructor (SuitsPerLocker above this shows no extra suits). */
	constexpr int32 EvaLockerMaxShownSuits = 4;

	const FColor EvaLockerLabelInk(0x1E, 0x22, 0x2B);

	/** The art: the cabinet's front is its +Y; this actor's front (out of the wall) is +X. It has two bays. */
	const FRotator EvaLockerArtTurn(0.0f, -90.0f, 0.0f);
	constexpr int32 EvaLockerArtBays = 2;

	/** Hold sound modes (MulticastSuitHoldSound). */
	constexpr uint8 EvaLockerHoldStop = 0;
	constexpr uint8 EvaLockerHoldSuitUp = 1;
	constexpr uint8 EvaLockerHoldSuitOff = 2;

	UEvaSuitComponent* EvaLockerSuitOf(const APlayerController* User)
	{
		return User ? UEvaSuitComponent::Get(User->GetPawn()) : nullptr;
	}

	/** F6e-2: under this the tank counts as not full (percent; the owner's figure is whole percent). */
	constexpr float EvaLockerTankFullPercent = 99.5f;

	/** Stage 17 V1: under this the suit air tank counts as not full (percent, on the 0.5 steps both sides share). */
	constexpr float EvaLockerAirFullPercent = 99.0f;

	/** F6e-2 and stage 17 V1, any side (the server, or the user's own machine for the prompt): the suited hold here is a
	 *  refill: the Gibby Jets tank (OutPercent) or the suit air tank (OutAirPercent, UCrewVitalsComponent) is under full.
	 *  One hold (LockerRefillSeconds) fills both. bOutAirLow: the air tank is the one (or one of them) under full. */
	bool EvaLockerRefillWanted(const APlayerController* User, float& OutPercent, float& OutAirPercent, bool& bOutAirLow, bool& bOutJetsKnown)
	{
		const UEvaSuitComponent* Suit = EvaLockerSuitOf(User);
		const ACharacter* Character = User ? Cast<ACharacter>(User->GetPawn()) : nullptr;
		bool bInfinite = false;
		OutPercent = 100.0f;
		OutAirPercent = 100.0f;
		bOutAirLow = false;
		bOutJetsKnown = false;
		if (!Suit || !Suit->IsSuited())
		{
			return false;
		}
		bOutJetsKnown = TTMEvaPhysicsBridge::GetJetTankPercent(Character, OutPercent, bInfinite) && !bInfinite;
		const bool bJetsLow = bOutJetsKnown && OutPercent < EvaLockerTankFullPercent;
		// The air tank in the owner's 0.5 steps on both sides (the server's exact value rounded the way the owner gets it), so
		// the prompt and the server's hold never disagree near full
		const bool bHaveAir = UCrewVitalsComponent::GetSuitTankPercent(Character, OutAirPercent);
		OutAirPercent = FMath::RoundToFloat(OutAirPercent * 2.0f) * 0.5f;
		bOutAirLow = bHaveAir && OutAirPercent < EvaLockerAirFullPercent;
		return bJetsLow || bOutAirLow;
	}

	bool EvaLockerRefillWanted(const APlayerController* User, float& OutPercent)
	{
		float AirPercent = 100.0f;
		bool bAirLow = false;
		bool bJetsKnown = false;
		return EvaLockerRefillWanted(User, OutPercent, AirPercent, bAirLow, bJetsKnown);
	}

	/** The colour board counts as "above the locker" within this far sideways (cm) and at least this high above its
	 *  pivot (cm); any other board in the level is "the SUIT COLOUR board". */
	constexpr float EvaLockerBoardNearCm = 300.0f;
	constexpr float EvaLockerBoardAboveCm = 100.0f;

	/** With no colour board in the level, look again at most this often (s; the prompt asks every frame). */
	constexpr double EvaLockerBoardRetrySeconds = 3.0;
}

const AEvaSuitColourBoard* AEvaSuitLocker::FindColourBoard(bool& bOutAbove) const
{
	using namespace TTMEvaLockerLocal;

	bOutAbove = false;
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const AEvaSuitColourBoard* Board = CachedColourBoard.Get();
	if (!Board && World->GetRealTimeSeconds() >= NextColourBoardLookup)
	{
		// The nearest board in the level
		NextColourBoardLookup = World->GetRealTimeSeconds() + EvaLockerBoardRetrySeconds;
		double BestDistSq = TNumericLimits<double>::Max();
		for (TActorIterator<AEvaSuitColourBoard> It(World); It; ++It)
		{
			const double DistSq = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Board = *It;
			}
		}
		CachedColourBoard = Board;
	}
	if (Board)
	{
		const FVector Offset = Board->GetActorLocation() - GetActorLocation();
		bOutAbove = Offset.Size2D() <= EvaLockerBoardNearCm && Offset.Z >= EvaLockerBoardAboveCm;
	}
	return Board;
}

AEvaSuitLocker::AEvaSuitLocker()
{
	using namespace TTMEvaLockerLocal;

	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LockerCube(EvaLockerCubePath);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> LockerCylinder(EvaLockerCylinderPath);

	// Placeholder: the back panel of an open suit rack, 1.4 m wide, 2 m tall, against the wall
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(LockerCube.Get());
	Body->SetRelativeLocation(FVector(10.0f, 0.0f, 100.0f));
	Body->SetRelativeScale3D(FVector(0.2f, 1.4f, 2.0f));
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(30.0f, 70.0f, 90.0f));
	UseZone->SetRelativeLocation(FVector(45.0f, 0.0f, 100.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetGenerateOverlapEvents(false);
	UseZone->SetCanEverAffectNavigation(false);

	for (int32 Index = 0; Index < EvaLockerMaxShownSuits; ++Index)
	{
		UStaticMeshComponent* SuitMesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("SuitMesh%d"), Index));
		SuitMesh->SetupAttachment(Root);
		SuitMesh->SetStaticMesh(LockerCylinder.Get());
		// Suits hang side by side across the rack: 40 cm wide, 1.5 m tall
		const float Y = (Index - (EvaLockerMaxShownSuits - 1) * 0.5f) * 32.0f;
		SuitMesh->SetRelativeLocation(FVector(42.0f, Y, 105.0f));
		SuitMesh->SetRelativeScale3D(FVector(0.3f, 0.3f, 1.5f));
		SuitMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SuitMesh->SetCanEverAffectNavigation(false);
		SuitMeshes.Add(SuitMesh);
	}

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(22.0f, 0.0f, 205.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(12.0f);
	Label->SetTextRenderColor(EvaLockerLabelInk);
	Label->SetText(LOCTEXT("LockerLabel", "SPACE SUITS"));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCanEverAffectNavigation(false);
}

void AEvaSuitLocker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvaSuitLocker, SuitCount);
	DOREPLIFETIME(AEvaSuitLocker, SuitsAvailable);
	DOREPLIFETIME(AEvaSuitLocker, SuitsOutMask);
}

void AEvaSuitLocker::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	RefreshVisuals();
}

void AEvaSuitLocker::ApplyArt()
{
	using namespace TTMEvaLockerLocal;

	UStaticMesh* Cabinet = TTMEva::LoadEvaArt(TEXT("SM_SuitLocker"));
	if (!Cabinet || !Body)
	{
		return;	// not imported yet: the placeholder rack, pegs and label stay
	}
	bBodyArt = true;
	if (Body->GetStaticMesh() != Cabinet)
	{
		Body->SetStaticMesh(Cabinet);
	}
	Body->SetRelativeTransform(FTransform(EvaLockerArtTurn));
	UStaticMesh* HomeSuit = TTMEva::LoadEvaArt(TEXT("SM_SuitLocker_Suit"));
	for (int32 Index = 0; Index < SuitMeshes.Num(); ++Index)
	{
		UStaticMeshComponent* SuitMesh = SuitMeshes[Index];
		if (!SuitMesh || Index >= EvaLockerArtBays)
		{
			continue;	// RefreshVisuals hides the pegs the art has no bay for
		}
		if (HomeSuit)
		{
			SuitMesh->SetStaticMesh(HomeSuit);
			SuitMesh->SetRelativeScale3D(FVector::OneVector);
		}
		TTMEva::AttachEvaArt(SuitMesh, Body, FName(*FString::Printf(TEXT("Home_Suit_%d"), Index + 1)),
			FTransform(FVector((Index == 0 ? -27.5f : 27.5f), 10.0f, 70.0f)));
	}
	// The header (SPACE SUITS) is printed on the cabinet; the Use box covers the 110 x 45 x 135 cabinet
	if (Label)
	{
		Label->SetVisibility(false);
	}
	if (UseZone)
	{
		UseZone->SetBoxExtent(FVector(26.0f, 57.0f, 68.0f));
		UseZone->SetRelativeLocation(FVector(24.0f, 0.0f, 68.0f));
	}
}

bool AEvaSuitLocker::GetArtSocketTransform(FName Socket, FTransform& OutWorld) const
{
	if (bBodyArt && Body && Body->DoesSocketExist(Socket))
	{
		OutWorld = Body->GetSocketTransform(Socket, RTS_World);
		return true;
	}
	OutWorld = GetActorTransform();
	return false;
}

int32 AEvaSuitLocker::GetSuitNumberOf(const UEvaSuitComponent* Suit) const
{
	for (int32 Index = 0; Suit && Index < Wearers.Num(); ++Index)
	{
		if (Wearers[Index].Get() == Suit)
		{
			return Index + 1;
		}
	}
	return 0;
}

void AEvaSuitLocker::BeginPlay()
{
	if (!SuitClunkSound)
	{
		SuitClunkSound = TTMEva::LoadEvaSfx(TEXT("SFX_SeatClunk"));
	}
	if (!SuitUpSound)
	{
		SuitUpSound = TTMEva::LoadEvaSfx(TEXT("SFX_SuitUp"));
	}
	if (!SuitOffSound)
	{
		SuitOffSound = TTMEva::LoadEvaSfx(TEXT("SFX_SuitOff"));
	}
	if (!JetsFullSound)
	{
		JetsFullSound = TTMEva::LoadEvaSfx(TEXT("SFX_FullDing"));
	}
	ApplyArt();
	Super::BeginPlay();

	if (HasAuthority())
	{
		SuitCount = FMath::Clamp(AEvaAirlock::GetTuningFor(this).SuitsPerLocker, 0, 8);
		RecountSuits();
		if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
		{
			Director->OnMissionStarted.AddDynamic(this, &AEvaSuitLocker::HandleMissionStarted);
		}
	}
	RefreshVisuals();
}

void AEvaSuitLocker::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		Director->OnMissionStarted.RemoveDynamic(this, &AEvaSuitLocker::HandleMissionStarted);
	}
	if (IsValid(HoldAudio))
	{
		HoldAudio->Stop();
		HoldAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AEvaSuitLocker::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasAuthority())
	{
		return;
	}
	// From the template itself, not the airlock's copy (the two MissionStart handlers run in no set order)
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	const int32 NewCount = FMath::Clamp(Template->EvaAirlockTuning.SuitsPerLocker, 0, 8);
	if (NewCount != SuitCount)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: %d suit(s) this mission (was %d)."), *GetName(), NewCount, SuitCount);
		SuitCount = NewCount;
		ForceNetUpdate();
	}
	LockedHoldSeconds.Reset();
	LockedRefills.Reset();
	RecountSuits();
}

AEvaSuitLocker* AEvaSuitLocker::FindWithFreeSuit(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AEvaSuitLocker> It(World); It; ++It)
	{
		if (It->GetSuitsAvailable() > 0)
		{
			return *It;
		}
	}
	return nullptr;
}

bool AEvaSuitLocker::ServerTakeSuit(UEvaSuitComponent* Suit)
{
	if (!HasAuthority() || !Suit)
	{
		return false;
	}
	if (GetSuitNumberOf(Suit) > 0)
	{
		return true;
	}
	// The first bay whose suit is in (bays past SuitCount are closed this mission)
	for (int32 Index = 0; Index < SuitCount; ++Index)
	{
		if (!Wearers.IsValidIndex(Index) || !Wearers[Index].IsValid())
		{
			if (Wearers.Num() <= Index)
			{
				Wearers.SetNum(Index + 1);
			}
			Wearers[Index] = Suit;
			RecountSuits();
			return true;
		}
	}
	return false;
}

void AEvaSuitLocker::ServerReturnSuit(UEvaSuitComponent* Suit)
{
	if (!HasAuthority())
	{
		return;
	}
	for (TWeakObjectPtr<UEvaSuitComponent>& Wearer : Wearers)
	{
		if (Wearer.Get() == Suit)
		{
			Wearer.Reset();
		}
	}
	RecountSuits();
}

void AEvaSuitLocker::RecountSuits()
{
	if (!HasAuthority())
	{
		return;
	}
	// A wearer destroyed without EndPlay reaching us (level change) frees its bay (an invalid pointer counts as in)
	int32 Worn = 0;
	uint8 OutMask = 0;
	for (int32 Index = 0; Index < Wearers.Num(); ++Index)
	{
		if (Wearers[Index].IsValid())
		{
			++Worn;
			OutMask |= Index < 8 ? static_cast<uint8>(1u << Index) : 0;
		}
	}
	const int32 NewAvailable = FMath::Max(SuitCount - Worn, 0);
	if (NewAvailable != SuitsAvailable || OutMask != SuitsOutMask)
	{
		SuitsAvailable = NewAvailable;
		SuitsOutMask = OutMask;
		ForceNetUpdate();
	}
	RefreshVisuals();
}

void AEvaSuitLocker::OnRep_SuitsAvailable()
{
	RefreshVisuals();
}

void AEvaSuitLocker::RefreshVisuals()
{
	// Each bay shows its own suit while it is in (bay N's suit is the wearer's number N)
	for (int32 Index = 0; Index < SuitMeshes.Num(); ++Index)
	{
		if (SuitMeshes[Index])
		{
			const bool bOut = Index < 8 && (SuitsOutMask & (1u << Index)) != 0;
			const bool bHasBay = !bBodyArt || Index < TTMEvaLockerLocal::EvaLockerArtBays;
			SuitMeshes[Index]->SetVisibility(bHasBay && Index < SuitCount && !bOut);
		}
	}
	if (Label)
	{
		Label->SetText(FText::Format(LOCTEXT("LockerLabelCount", "SPACE SUITS  {0}/{1}"), SuitsAvailable, SuitCount));
	}
}

void AEvaSuitLocker::MulticastSuitHoldSound_Implementation(uint8 Mode)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (IsValid(HoldAudio))
	{
		HoldAudio->FadeOut(0.2f, 0.0f);
		HoldAudio = nullptr;
	}
	USoundBase* Sound = Mode == TTMEvaLockerLocal::EvaLockerHoldSuitUp ? SuitUpSound.Get()
		: (Mode == TTMEvaLockerLocal::EvaLockerHoldSuitOff ? SuitOffSound.Get() : nullptr);
	if (Sound)
	{
		HoldAudio = UGameplayStatics::SpawnSoundAtLocation(this, Sound, GetActorLocation() + GetActorUpVector() * 120.0f);
	}
}

void AEvaSuitLocker::MulticastJetsFullDing_Implementation()
{
	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer && JetsFullSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, JetsFullSound, GetActorLocation() + GetActorUpVector() * 150.0f);
	}
}

void AEvaSuitLocker::MulticastSuitClunk_Implementation()
{
	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer && SuitClunkSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SuitClunkSound, GetActorLocation() + GetActorUpVector() * 150.0f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// IUseInteractable

FText AEvaSuitLocker::GetUsePrompt() const
{
	return LOCTEXT("PromptGeneric", "Space suit locker");
}

FText AEvaSuitLocker::GetUsePromptFor(const APlayerController* User) const
{
	const UEvaSuitComponent* Suit = TTMEvaLockerLocal::EvaLockerSuitOf(User);
	if (!Suit)
	{
		return GetUsePrompt();
	}
	float Tank = 100.0f;
	float AirTank = 100.0f;
	bool bAirLow = false;
	bool bJetsKnown = false;
	if (TTMEvaLockerLocal::EvaLockerRefillWanted(User, Tank, AirTank, bAirLow, bJetsKnown))
	{
		// Stage 17 V1: with the air tank low the prompt names both ("Refill your suit (air 40%, jets 72%)")
		if (bAirLow)
		{
			return bJetsKnown
				? FText::Format(LOCTEXT("PromptRefillSuit", "Refill your suit (air {0}%, jets {1}%)"), FMath::FloorToInt(AirTank), FMath::FloorToInt(Tank))
				: FText::Format(LOCTEXT("PromptRefillSuitAir", "Refill your suit (air {0}%)"), FMath::FloorToInt(AirTank));
		}
		return FText::Format(LOCTEXT("PromptRefill", "Refill your Gibby Jets ({0}%)"), FMath::FloorToInt(Tank));
	}
	if (Suit->IsSuited())
	{
		return LOCTEXT("PromptOff", "Take off the space suit");
	}
	// The suit comes out in your colour: say which, and where to change it (Jake, 18 Dec 2026)
	const AToTheMoonPlayerState* State = User->GetPlayerState<AToTheMoonPlayerState>();
	const int32 Colour = State ? State->GetSuitColour() : INDEX_NONE;
	if (Colour == INDEX_NONE)
	{
		return FText::Format(LOCTEXT("PromptOn", "Put on a space suit ({0} left)"), SuitsAvailable);
	}
	bool bAbove = false;
	const AEvaSuitColourBoard* Board = FindColourBoard(bAbove);
	const FText ColourName = TTMSuitColours::GetDisplayName(Colour);
	if (!Board)
	{
		return FText::Format(LOCTEXT("PromptOnColour", "Put on a space suit ({0} left), your colour: {1}"), SuitsAvailable, ColourName);
	}
	return bAbove
		? FText::Format(LOCTEXT("PromptOnColourAbove", "Put on a space suit ({0} left), your colour: {1} (change it on the board above)"), SuitsAvailable, ColourName)
		: FText::Format(LOCTEXT("PromptOnColourBoard", "Put on a space suit ({0} left), your colour: {1} (change it on the SUIT COLOUR board)"), SuitsAvailable, ColourName);
}

float AEvaSuitLocker::GetUseHoldSecondsFor(const APlayerController* User) const
{
	if (const float* Locked = LockedHoldSeconds.Find(User))
	{
		return *Locked;
	}
	const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
	const UEvaSuitComponent* Suit = TTMEvaLockerLocal::EvaLockerSuitOf(User);
	float Tank = 100.0f;
	if (TTMEvaLockerLocal::EvaLockerRefillWanted(User, Tank))
	{
		return Tuning.LockerRefillSeconds;
	}
	return Suit && Suit->IsSuited() ? Tuning.SuitOffSeconds : Tuning.SuitOnSeconds;
}

bool AEvaSuitLocker::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const UEvaSuitComponent* Suit = TTMEvaLockerLocal::EvaLockerSuitOf(User);
	if (!Suit)
	{
		OutWarning = LOCTEXT("WarnNoSuitSlot", "Crew only");
		return true;
	}
	if (!Suit->IsSuited() && SuitsAvailable <= 0)
	{
		OutWarning = LOCTEXT("WarnEmpty", "No suits left: someone's wearing them");
		return true;
	}
	float Tank = 100.0f;
	if (TTMEvaLockerLocal::EvaLockerRefillWanted(User, Tank))
	{
		return false;	// any locker refills
	}
	if (Suit->IsSuited() && Suit->GetSuitLocker() && Suit->GetSuitLocker() != this)
	{
		OutWarning = LOCTEXT("WarnOtherLocker", "Your suit hangs in the other locker");
		return true;
	}
	return false;
}

bool AEvaSuitLocker::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const UEvaSuitComponent* Suit = TTMEvaLockerLocal::EvaLockerSuitOf(User);
	if (!Suit)
	{
		OutRefusal = LOCTEXT("RefuseNoSuitSlot", "[Ship] The suits are for the crew.");
		return false;
	}
	if (!Suit->IsSuited() && SuitsAvailable <= 0)
	{
		OutRefusal = LOCTEXT("RefuseEmpty", "[Ship] No suits left: someone's wearing them.");
		return false;
	}
	float Tank = 100.0f;
	if (TTMEvaLockerLocal::EvaLockerRefillWanted(User, Tank))
	{
		return true;
	}
	if (Suit->IsSuited() && Suit->GetSuitLocker() && Suit->GetSuitLocker() != this)
	{
		OutRefusal = LOCTEXT("RefuseOtherLocker", "[Ship] Your suit hangs in the other locker.");
		return false;
	}
	return true;
}

void AEvaSuitLocker::OnUseStarted(APlayerController* User)
{
	// A controller that left mid-hold leaves a stale key behind: drop those
	for (auto It = LockedHoldSeconds.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	// The hold is locked to what it was when it started (Docs/Gotchas.md per-player hold times)
	LockedHoldSeconds.Add(User, GetUseHoldSecondsFor(User));
	for (auto It = LockedRefills.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
	float Tank = 100.0f;
	if (TTMEvaLockerLocal::EvaLockerRefillWanted(User, Tank))
	{
		// F6e-2: the refill (no suit wiggle; the hiss comes with F6e-3)
		LockedRefills.Add(User);
		return;
	}
	LockedRefills.Remove(User);

	// The wiggle into (or out of) the suit plays through the hold for everyone nearby
	const UEvaSuitComponent* Suit = TTMEvaLockerLocal::EvaLockerSuitOf(User);
	if (HasAuthority() && Suit)
	{
		MulticastSuitHoldSound(Suit->IsSuited() ? TTMEvaLockerLocal::EvaLockerHoldSuitOff : TTMEvaLockerLocal::EvaLockerHoldSuitUp);
	}
}

void AEvaSuitLocker::OnUseStopped(APlayerController* User, bool bCompleted)
{
	// OnUseStopped(true) comes before OnUseCompleted: the lock goes there
	if (!bCompleted)
	{
		LockedHoldSeconds.Remove(User);
		if (LockedRefills.Remove(User) > 0)
		{
			return;
		}
		if (HasAuthority())
		{
			MulticastSuitHoldSound(TTMEvaLockerLocal::EvaLockerHoldStop);
		}
	}
}

void AEvaSuitLocker::OnUseCompleted(APlayerController* User)
{
	LockedHoldSeconds.Remove(User);
	const bool bRefill = LockedRefills.Remove(User) > 0;
	UEvaSuitComponent* Suit = TTMEvaLockerLocal::EvaLockerSuitOf(User);
	if (!HasAuthority() || !Suit)
	{
		return;
	}
	if (bRefill)
	{
		// F6e-2: the server's tank, full; the owner's prediction jumps with the serial. Stage 17 V1: the suit air tank too
		ACharacter* Character = Cast<ACharacter>(User->GetPawn());
		if (!Suit->IsSuited())
		{
			return;
		}
		float AirTank = 100.0f;
		const bool bAirWasLow = UCrewVitalsComponent::GetSuitTankPercent(Character, AirTank) && AirTank < TTMEvaLockerLocal::EvaLockerAirFullPercent;
		if (UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Character))
		{
			Vitals->ServerFillSuitTank(TEXT("suit locker refill"));
		}
		const bool bJets = TTMEvaPhysicsBridge::SetJetTank(Character, 1.0f, TEXT("suit locker refill"));
		if (bJets || bAirWasLow)
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s refilled their suit (air%s) at %s."), *GetNameSafe(User->PlayerState.Get()),
				bJets ? TEXT(" and Gibby Jets") : TEXT(""), *GetName());
			User->ClientMessage(bAirWasLow
				? LOCTEXT("RefilledSuit", "[Ship] Suit air and Gibby Jets full. Go Further, Faster, Free-er!").ToString()
				: LOCTEXT("Refilled", "[Ship] Gibby Jets full. Go Further, Faster, Free-er!").ToString());
			MulticastJetsFullDing();
		}
		return;
	}
	if (Suit->IsSuited())
	{
		Suit->ServerSetSuited(false, this, TEXT("locker"));
		if (!SuitOffSound)
		{
			MulticastSuitClunk();
		}
		return;
	}
	// Two players racing for the last suit: the first to finish the hold gets it
	if (!ServerTakeSuit(Suit))
	{
		const FText Refusal = LOCTEXT("RefuseBeaten", "[Ship] Too slow: someone grabbed the last suit.");
		UE_LOG(LogEVA, Log, TEXT("%s (to %s)"), *Refusal.ToString(), *GetNameSafe(User->PlayerState.Get()));
		User->ClientMessage(Refusal.ToString());
		MulticastSuitHoldSound(TTMEvaLockerLocal::EvaLockerHoldStop);
		return;
	}
	Suit->ServerSetSuited(true, this, TEXT("locker"));
	// SFX_SuitUp ends with the helmet's clunk and the seal; the old clunk only stands in until it is imported
	if (!SuitUpSound)
	{
		MulticastSuitClunk();
	}
}

#undef LOCTEXT_NAMESPACE
