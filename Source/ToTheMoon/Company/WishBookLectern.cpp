// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/WishBookLectern.h"
#include "Company/Catalogue.h"
#include "Company/CompanyComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "EVA/EvaTypes.h"
#include "Vitals/CrewSpectate.h"
#include "ToTheMoonPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "WishBookLectern"

namespace TTMWishBookLecternLocal
{
	const TCHAR* const LecternCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	/** UI sounds are 2D at -3 dB (brief section 6). */
	constexpr float LecternTillVolume = 0.7f;
	/** Without the art: the book's spot on the top (UE cm, +X toward the reader). */
	const FVector LecternBookAt(4.0f, 0.0f, 106.0f);
	constexpr float LecternTickSeconds = 1.0f / 30.0f;

	bool LecternInHangar(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		return Director && Director->IsInHangar();
	}

	FString LecternKey(const APlayerController* User)
	{
		return (User && User->PlayerState) ? UCrewLossSubsystem::GetPlayerKey(User->PlayerState) : FString();
	}
}

AWishBookLectern::AWishBookLectern()
{
	using namespace TTMWishBookLecternLocal;

	// Replicated only so the Use RPCs can name it; its state is the company's
	bReplicates = true;
	SetNetUpdateFrequency(1.0f);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = LecternTickSeconds;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cube(LecternCubePath);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Stand-in: a 60 x 45 x 105 block (the art replaces it)
	LecternMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LecternMesh"));
	LecternMesh->SetupAttachment(Root);
	LecternMesh->SetStaticMesh(Cube.Get());
	LecternMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 52.5f));
	LecternMesh->SetRelativeScale3D(FVector(0.45f, 0.6f, 1.05f));
	LecternMesh->SetCanEverAffectNavigation(false);

	BookMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BookMesh"));
	BookMesh->SetupAttachment(Root);
	BookMesh->SetStaticMesh(Cube.Get());
	BookMesh->SetRelativeLocation(LecternBookAt);
	BookMesh->SetRelativeScale3D(FVector(0.32f, 0.46f, 0.07f));
	BookMesh->SetCollisionProfileName(TEXT("NoCollision"));
	BookMesh->SetCanEverAffectNavigation(false);

	TubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubeMesh"));
	TubeMesh->SetupAttachment(Root);
	TubeMesh->SetCollisionProfileName(TEXT("NoCollision"));
	TubeMesh->SetCanEverAffectNavigation(false);

	CapsuleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CapsuleMesh"));
	CapsuleMesh->SetupAttachment(Root);
	CapsuleMesh->SetStaticMesh(Cube.Get());
	CapsuleMesh->SetRelativeScale3D(FVector(0.18f, 0.1f, 0.1f));
	CapsuleMesh->SetCollisionProfileName(TEXT("NoCollision"));
	CapsuleMesh->SetCanEverAffectNavigation(false);
	CapsuleMesh->SetVisibility(false);

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(30.0f, 35.0f, 15.0f));
	UseZone->SetRelativeLocation(FVector(4.0f, 0.0f, 112.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetCanEverAffectNavigation(false);
}

void AWishBookLectern::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AWishBookLectern::ApplyArt()
{
	using namespace TTMWishBookLecternLocal;

	if (UStaticMesh* Lectern = TTMEva::LoadEvaArt(TEXT("SM_WishBook_Lectern")))
	{
		LecternMesh->SetStaticMesh(Lectern);
		LecternMesh->SetRelativeTransform(FTransform::Identity);
	}
	const bool bLecternArt = LecternMesh->DoesSocketExist(TEXT("Book"));
	if (UStaticMesh* Book = TTMEva::LoadEvaArt(TEXT("SM_WishBook_Book")))
	{
		BookMesh->SetStaticMesh(Book);
		BookMesh->SetRelativeScale3D(FVector::OneVector);
	}
	TTMEva::AttachEvaArt(BookMesh, bLecternArt ? static_cast<USceneComponent*>(LecternMesh.Get()) : static_cast<USceneComponent*>(Root.Get()),
		bLecternArt ? FName(TEXT("Book")) : NAME_None, FTransform(LecternBookAt));
	if (bLecternArt && LecternMesh->DoesSocketExist(TEXT("Use")))
	{
		UseZone->SetWorldLocation(LecternMesh->GetSocketLocation(TEXT("Use")));
	}
	if (UStaticMesh* Tube = TTMEva::LoadEvaArt(TEXT("SM_WishBook_Tube")))
	{
		TubeMesh->SetStaticMesh(Tube);
	}
	if (UStaticMesh* Capsule = TTMEva::LoadEvaArt(TEXT("SM_WishBook_Capsule")))
	{
		CapsuleMesh->SetStaticMesh(Capsule);
		CapsuleMesh->SetRelativeScale3D(FVector::OneVector);
	}
	// The path in travel order: CapsulePath_<n> sorted by n (the socket list is alphabetical: 0, 1, 10, 11, ... 2)
	CapsulePath.Reset();
	TArray<TPair<int32, FName>> Numbered;
	for (const FName& Socket : TubeMesh->GetAllSocketNames())
	{
		FString Name = Socket.ToString();
		if (Name.RemoveFromStart(TEXT("CapsulePath_")) && Name.IsNumeric())
		{
			Numbered.Emplace(FCString::Atoi(*Name), Socket);
		}
	}
	Numbered.Sort([](const TPair<int32, FName>& A, const TPair<int32, FName>& B) { return A.Key < B.Key; });
	for (const TPair<int32, FName>& Pair : Numbered)
	{
		CapsulePath.Add(Pair.Value);
	}
}

void AWishBookLectern::BeginPlay()
{
	ApplyArt();
	if (!ThunkSound) { ThunkSound = TTMEva::LoadEvaSfx(TEXT("SFX_TubeThunk")); }
	if (!TillSound) { TillSound = TTMEva::LoadEvaSfx(TEXT("SFX_TillKaChing")); }
	Super::BeginPlay();
}

AWishBookLectern::EUseMode AWishBookLectern::GetUseModeFor(const APlayerController* User) const
{
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	if (!Company || !Company->GetNetState().PendingOrder.bValid)
	{
		return EUseMode::Read;
	}
	return Company->IsPendingOrderBy(TTMWishBookLecternLocal::LecternKey(User)) ? EUseMode::CancelOwn : EUseMode::Countersign;
}

FText AWishBookLectern::GetUsePrompt() const
{
	return LOCTEXT("Read", "Read Gibby's Wish Book");
}

FText AWishBookLectern::GetUsePromptFor(const APlayerController* User) const
{
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	switch (GetUseModeFor(User))
	{
	case EUseMode::Countersign:
	{
		const FCompanyPendingOrder& Pending = Company->GetNetState().PendingOrder;
		const FCatalogueRow* Row = TTMCatalogue::FindRow(Pending.ItemId);
		return FText::Format(LOCTEXT("Countersign", "Tap: read \u00B7 Hold: countersign {0}'s {1} ({2})"), FText::FromString(Pending.RequesterName),
			FText::FromString(Row ? TTMCatalogue::GetShortName(*Row) : Pending.ItemId.ToString()), FText::AsNumber(Pending.Price));
	}
	case EUseMode::CancelOwn:
		return LOCTEXT("CancelOwn", "Tap: read \u00B7 Hold: cancel your order");
	default:
		return GetUsePrompt();
	}
}

float AWishBookLectern::GetUseHoldSecondsFor(const APlayerController* User) const
{
	// Locked for a hold in progress (server); else from the mode now
	EUseMode Mode = GetUseModeFor(User);
	if (const FLecternHold* Held = HeldModes.Find(User))
	{
		Mode = Held->Mode;
	}
	if (Mode == EUseMode::Read)
	{
		return 0.0f;
	}
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	return Company ? Company->GetTuning().CountersignHoldSeconds : 1.0f;
}

bool AWishBookLectern::CanUse(const APlayerController* User) const
{
	return TTMWishBookLecternLocal::LecternInHangar(this);
}

bool AWishBookLectern::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!TTMWishBookLecternLocal::LecternInHangar(this))
	{
		OutRefusal = LOCTEXT("Closed", "[Company] The Wish Book is closed once the gate opens.");
		return false;
	}
	return true;
}

void AWishBookLectern::OnUseStarted(APlayerController* User)
{
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	const UWorld* World = GetWorld();
	FLecternHold Hold;
	Hold.Mode = GetUseModeFor(User);
	Hold.RequisitionNo = (Company && Company->GetNetState().PendingOrder.bValid) ? Company->GetNetState().PendingOrder.RequisitionNo : 0;
	Hold.StartTime = World ? World->GetTimeSeconds() : 0.0;
	HeldModes.Add(User, Hold);
}

void AWishBookLectern::OnUseStopped(APlayerController* User, bool bCompleted)
{
	// OnUseCompleted reads it after a completed hold, then drops it
	if (bCompleted)
	{
		return;
	}
	FLecternHold Hold;
	if (!HeldModes.RemoveAndCopyValue(User, Hold) || Hold.Mode == EUseMode::Read)
	{
		return;
	}
	// Let go early: a tap reads the book (a longer, broken-off hold does nothing)
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	const UWorld* World = GetWorld();
	const float TapSeconds = Company ? Company->GetTuning().LecternTapSeconds : 0.4f;
	if (World && World->GetTimeSeconds() - Hold.StartTime <= TapSeconds && TTMWishBookLecternLocal::LecternInHangar(this))
	{
		if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(User))
		{
			PC->ClientOpenWishBook();
		}
	}
}

void AWishBookLectern::OnUseCompleted(APlayerController* User)
{
	FLecternHold Hold;
	HeldModes.RemoveAndCopyValue(User, Hold);
	UCompanyComponent* Company = UCompanyComponent::Get(this);
	if (Company && Hold.Mode != EUseMode::Read)
	{
		// The order the hold started on, only: the server refuses one that lapsed, was paid or was replaced meanwhile
		Company->ServerShopActionBy(User, Hold.Mode == EUseMode::Countersign ? EWishBookAction::Countersign : EWishBookAction::Cancel, NAME_None,
			FMath::Max(1, Hold.RequisitionNo));
		return;
	}
	if (AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(User))
	{
		PC->ClientOpenWishBook();
	}
}

void AWishBookLectern::Tick(float DeltaSeconds)
{
	using namespace TTMWishBookLecternLocal;

	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	UWorld* World = GetWorld();
	if (!Company || !World)
	{
		return;
	}
	const FCompanyNetState& Net = Company->GetNetState();
	if (!bSerialsSeeded)
	{
		bSerialsSeeded = true;
		SeenTubeSerial = Net.TubeSerial;
		SeenPaidSerial = Net.PaidSerial;
	}
	if (Net.PaidSerial != SeenPaidSerial)
	{
		SeenPaidSerial = Net.PaidSerial;
		if (TillSound)
		{
			UGameplayStatics::PlaySound2D(this, TillSound, LecternTillVolume);
		}
	}
	if (Net.TubeSerial != SeenTubeSerial)
	{
		SeenTubeSerial = Net.TubeSerial;
		CapsuleRideStart = World->GetTimeSeconds();
		if (CapsulePath.Num() < 2)
		{
			// No tube art: just the thunk at the lectern
			CapsuleRideStart = -1.0;
			if (ThunkSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, ThunkSound, BookMesh->GetComponentLocation());
			}
		}
	}
	if (CapsuleRideStart < 0.0)
	{
		return;
	}
	// The ride: even speed along the sockets' polyline, the capsule's +X along the travel
	const float Alpha = FMath::Clamp(static_cast<float>(World->GetTimeSeconds() - CapsuleRideStart) / FMath::Max(0.1f, CapsuleRideSeconds), 0.0f, 1.0f);
	TArray<FVector> Points;
	Points.Reserve(CapsulePath.Num());
	float Total = 0.0f;
	for (const FName& Socket : CapsulePath)
	{
		const FVector P = TubeMesh->GetSocketLocation(Socket);
		if (Points.Num() > 0)
		{
			Total += FVector::Dist(Points.Last(), P);
		}
		Points.Add(P);
	}
	float Along = Alpha * Total;
	FVector At = Points.Last();
	FVector Dir = (Points.Last() - Points[Points.Num() - 2]).GetSafeNormal();
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		const float Segment = FVector::Dist(Points[Index - 1], Points[Index]);
		if (Along <= Segment || Index == Points.Num() - 1)
		{
			const float T = Segment > KINDA_SMALL_NUMBER ? FMath::Clamp(Along / Segment, 0.0f, 1.0f) : 1.0f;
			At = FMath::Lerp(Points[Index - 1], Points[Index], T);
			Dir = (Points[Index] - Points[Index - 1]).GetSafeNormal();
			break;
		}
		Along -= Segment;
	}
	CapsuleMesh->SetWorldLocationAndRotation(At, Dir.IsNearlyZero() ? GetActorRotation() : Dir.Rotation());
	CapsuleMesh->SetVisibility(Alpha < 1.0f);
	if (Alpha >= 1.0f)
	{
		CapsuleRideStart = -1.0;
		if (ThunkSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ThunkSound, Points.Last());
		}
	}
}

#undef LOCTEXT_NAMESPACE
