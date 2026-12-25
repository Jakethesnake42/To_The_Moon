// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/AirCanister.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/VitalsHud.h"
#include "Passengers/PassengerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AirCanister"

namespace TTMAirCanisterLocal
{
	const TCHAR* const AirCanisterCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const AirCanisterCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** The canister: 12 cm across, 40 cm tall (the engine cylinder is 100 cm both ways, pivot at its centre). */
	const FVector AirCanisterScale(0.12f, 0.12f, 0.4f);

	/** Used when the aimed crewmate has no vitals tuning to read. */
	constexpr float AirCanisterDefaultHoldSeconds = 2.0f;
	constexpr float AirCanisterDefaultReachCm = 200.0f;

	FString AirCanisterCrewName(const ACharacter* Crew)
	{
		const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Crew);
		return Vitals ? Vitals->GetCrewName() : GetNameSafe(Crew);
	}

	float AirCanisterReach(const APlayerController* User)
	{
		const UCrewVitalsComponent* Own = User ? UCrewVitalsComponent::Get(User->GetPawn()) : nullptr;
		return Own ? Own->Tuning.CanisterReachCm : AirCanisterDefaultReachCm;
	}
}

AAirCanisterTool::AAirCanisterTool()
{
	using namespace TTMAirCanisterLocal;
	ToolKind = ERepairToolKind::AirCanister;
	MassKg = 4.0f;
	MaxCharge = 1.0f;
	Charge = 1.0f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CanisterShape(AirCanisterCylinderPath);
	SetPlaceholderMesh(CanisterShape.Get(), AirCanisterScale);

	// Placeholder cap: a small block on the top, and the EMPTY tag on the front (+X)
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CapShape(AirCanisterCubePath);
	Cap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cap"));
	Cap->SetupAttachment(GetRootComponent());
	Cap->SetStaticMesh(CapShape.Get());
	// The root is the scaled placeholder cylinder: places are in its scaled space, sizes absolute
	Cap->SetUsingAbsoluteScale(true);
	Cap->SetRelativeLocation(FVector(0.0f, 0.0f, 22.0f) / AirCanisterScale);
	Cap->SetRelativeScale3D(FVector(0.06f, 0.06f, 0.04f));
	Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cap->SetGenerateOverlapEvents(false);
	Cap->SetCanEverAffectNavigation(false);

	EmptyTag = CreateDefaultSubobject<UTextRenderComponent>(TEXT("EmptyTag"));
	EmptyTag->SetupAttachment(GetRootComponent());
	EmptyTag->SetUsingAbsoluteScale(true);
	EmptyTag->SetRelativeLocation(FVector(6.5f, 0.0f, 0.0f) / AirCanisterScale);
	EmptyTag->SetHorizontalAlignment(EHTA_Center);
	EmptyTag->SetVerticalAlignment(EVRTA_TextCenter);
	EmptyTag->SetWorldSize(4.0f);
	EmptyTag->SetTextRenderColor(FColor(0xD8, 0x3A, 0x2A));
	EmptyTag->SetText(LOCTEXT("EmptyTag", "EMPTY"));
	EmptyTag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EmptyTag->SetCanEverAffectNavigation(false);
	EmptyTag->SetHiddenInGame(true);
}

TWeakObjectPtr<ACharacter>& AAirCanisterTool::TestAimOverride()
{
	static TWeakObjectPtr<ACharacter> Forced;
	return Forced;
}

AAirCanisterTool* AAirCanisterTool::GetHeldCanister(const APawn* Pawn)
{
	return Cast<AAirCanisterTool>(GetHeldToolOfKind(Pawn, ERepairToolKind::AirCanister));
}

AAirCanisterTool* AAirCanisterTool::GetUseTargetFor(const APlayerController* User)
{
	AAirCanisterTool* Canister = User ? GetHeldCanister(User->GetPawn()) : nullptr;
	ACharacter* Crew = nullptr;
	AActor* Passenger = nullptr;
	return Canister && Canister->CanUse(User) && Canister->FindAimTarget(User, Crew, Passenger) ? Canister : nullptr;
}

bool AAirCanisterTool::FindAimTarget(const APlayerController* User, ACharacter*& OutCrew, AActor*& OutPassenger) const
{
	using namespace TTMAirCanisterLocal;
	OutCrew = nullptr;
	OutPassenger = nullptr;
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	UWorld* World = GetWorld();
	if (!Pawn || !World)
	{
		return false;
	}
	const float Reach = AirCanisterReach(User);
#if !UE_BUILD_SHIPPING
	if (ACharacter* Forced = TestAimOverride().Get())
	{
		OutCrew = Forced;
		return true;
	}
#endif
	OutCrew = TTMVitalsView::FindAimedCrewFor(User, Reach, false);
	if (OutCrew)
	{
		return true;
	}
	// A passenger: the plain view trace (passenger capsules block Visibility)
	FVector ViewLocation;
	FRotator ViewRotation;
	User->GetPlayerViewPoint(ViewLocation, ViewRotation);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMAirCanisterAim), false, Pawn);
	Params.AddIgnoredActor(this);
	TArray<AActor*> Attached;
	Pawn->GetAttachedActors(Attached);
	Params.AddIgnoredActors(Attached);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * Reach, ECC_Visibility, Params))
	{
		if (APassengerCharacter* Pax = Cast<APassengerCharacter>(Hit.GetActor()))
		{
			OutPassenger = Pax;
			return true;
		}
	}
	return false;
}

FText AAirCanisterTool::GetRefusalFor(const APlayerController* User, ACharacter* Crew, AActor* Passenger) const
{
	// Empty first: an empty canister does nothing for anyone
	if (IsEmpty())
	{
		return LOCTEXT("RefuseEmpty", "The canister is empty. The rack refills at the next flight.");
	}
	if (Passenger && !Crew)
	{
		return LOCTEXT("RefusePassenger", "Passenger hoods are for passengers. And this is for crew.");
	}
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Crew);
	if (!Vitals)
	{
		return LOCTEXT("RefuseNobody", "Aim at a blacked-out crewmate.");
	}
	const FText Name = FText::FromString(TTMAirCanisterLocal::AirCanisterCrewName(Crew));
	if (Vitals->GetVitalState() == EVitalState::Dead)
	{
		return LOCTEXT("RefuseDead", "Too late for that. Gibby is sorry.");
	}
	if (Vitals->GetVitalState() != EVitalState::BlackedOut)
	{
		return FText::Format(LOCTEXT("RefuseConscious", "{0} is breathing fine. Save it."), Name);
	}
	return FText::GetEmpty();
}

FText AAirCanisterTool::GetUsePrompt() const
{
	return LOCTEXT("PromptGeneric", "Give air");
}

FText AAirCanisterTool::GetUsePromptFor(const APlayerController* User) const
{
	if (IsEmpty())
	{
		return LOCTEXT("PromptEmpty", "Canister empty");
	}
	ACharacter* Crew = nullptr;
	AActor* Passenger = nullptr;
	if (FindAimTarget(User, Crew, Passenger) && Crew)
	{
		return FText::Format(LOCTEXT("PromptGive", "Give {0} air"), FText::FromString(TTMAirCanisterLocal::AirCanisterCrewName(Crew)));
	}
	return GetUsePrompt();
}

float AAirCanisterTool::GetUseHoldSecondsFor(const APlayerController* User) const
{
	// Empty: no hold (a press just gets the refusal)
	if (IsEmpty())
	{
		return 0.0f;
	}
	const UCrewVitalsComponent* Own = User ? UCrewVitalsComponent::Get(User->GetPawn()) : nullptr;
	return Own ? Own->Tuning.CanisterHoldSeconds : TTMAirCanisterLocal::AirCanisterDefaultHoldSeconds;
}

bool AAirCanisterTool::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	if (IsEmpty())
	{
		// The prompt already says it
		return false;
	}
	ACharacter* Crew = nullptr;
	AActor* Passenger = nullptr;
	FindAimTarget(User, Crew, Passenger);
	OutWarning = GetRefusalFor(User, Crew, Passenger);
	return !OutWarning.IsEmpty();
}

bool AAirCanisterTool::CanUse(const APlayerController* User) const
{
	return User && GetHolderPawn() == User->GetPawn() && !IsUsedUp() && !IsLost() && !UCrewVitalsComponent::IsDown(User->GetPawn());
}

bool AAirCanisterTool::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!CanUse(User))
	{
		return false;
	}
	ACharacter* Crew = nullptr;
	AActor* Passenger = nullptr;
	FindAimTarget(User, Crew, Passenger);
	OutRefusal = GetRefusalFor(User, Crew, Passenger);
	return OutRefusal.IsEmpty();
}

bool AAirCanisterTool::CanContinueUse(const APlayerController* User) const
{
	ACharacter* Target = ServerGiveTarget.Get();
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Target);
	if (!CanUse(User) || IsEmpty() || !Vitals || Vitals->GetVitalState() != EVitalState::BlackedOut)
	{
		return false;
	}
	// Still aimed at them, within reach and in sight (the 20 Hz use tick)
	ACharacter* Crew = nullptr;
	AActor* Passenger = nullptr;
	return FindAimTarget(User, Crew, Passenger) && Crew == Target;
}

void AAirCanisterTool::OnUseStarted(APlayerController* User)
{
	ACharacter* Crew = nullptr;
	AActor* Passenger = nullptr;
	FindAimTarget(User, Crew, Passenger);
	ServerGiveTarget = Crew;
	UE_LOG(LogVitals, Log, TEXT("[Vitals] %s starts giving %s spare air."), *GetNameSafe(User ? User->PlayerState.Get() : nullptr),
		*TTMAirCanisterLocal::AirCanisterCrewName(Crew));
}

void AAirCanisterTool::OnUseStopped(APlayerController* User, bool bCompleted)
{
	// The controller calls OnUseStopped(true) before OnUseCompleted: a completed hold keeps its target for the gift
	if (!bCompleted)
	{
		ServerGiveTarget.Reset();
	}
}

void AAirCanisterTool::OnUseCompleted(APlayerController* User)
{
	ACharacter* Target = ServerGiveTarget.Get();
	ServerGiveTarget.Reset();
	UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Target);
	if (!HasAuthority() || !Vitals || IsEmpty())
	{
		UE_LOG(LogVitals, Log, TEXT("[Vitals] Spare air canister: the hold completed with nobody to give it to."));
		return;
	}
	if (Vitals->ServerGiveCanister(User ? User->GetPawn() : nullptr))
	{
		SpendCharge(1.0f);
		ForceNetUpdate();
		if (User)
		{
			User->ClientMessage(FString::Printf(TEXT("[Ship] You gave %s a canister of Gopher Spacelines Spare Air."),
				*TTMAirCanisterLocal::AirCanisterCrewName(Target)));
		}
	}
}

void AAirCanisterTool::OnChargeChanged()
{
	Super::OnChargeChanged();
	if (EmptyTag)
	{
		EmptyTag->SetHiddenInGame(!IsEmpty());
	}
}

ASpareAirRack::ASpareAirRack()
{
	DebugTag = TEXT("AIR");
	// Placeholder: a 50 W x 60 H x 6 cm board on the wall (+X out), two canisters standing in it side by side
	Body->SetRelativeLocation(FVector(3.0f, 0.0f, 30.0f));
	Body->SetRelativeScale3D(FVector(0.06f, 0.5f, 0.6f));
	Label->SetRelativeLocation(FVector(6.5f, 0.0f, 62.0f));
	Label->SetText(LOCTEXT("RackLabel", "SPARE AIR"));

	for (const float Side : { -13.0f, 13.0f })
	{
		FRepairToolHook Hook;
		Hook.ToolClass = AAirCanisterTool::StaticClass();
		Hook.Transform = FTransform(FRotator::ZeroRotator, FVector(14.0f, Side, 28.0f));
		Hook.ArtRotation = FRotator::ZeroRotator;
		Hook.Socket = Side < 0.0f ? FName(TEXT("Home_CanisterL")) : FName(TEXT("Home_CanisterR"));
		Hooks.Add(Hook);
	}
}

#undef LOCTEXT_NAMESPACE
