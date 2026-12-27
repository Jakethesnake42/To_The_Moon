// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/HangarGate.h"
#include "Company/CompanyComponent.h"
#include "Company/Catalogue.h"
#include "Vitals/CrewSpectate.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/DispatchConsole.h"
#include "Cargo/CargoItemComponent.h"
#include "EVA/EvaTypes.h"
#include "Payout/PayoutComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "HangarGate"

namespace TTMHangarGateLocal
{
	const TCHAR* const HangarCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const HangarSpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");

	/** The handle (brief 2 / the mesh notes): rest leans +35 deg away from the puller, pulled -35. */
	constexpr float GateLeverRestPitch = 35.0f;
	constexpr float GateLeverPulledPitch = -35.0f;
	/** The handle springs back (released early) or settles at this rate (deg/s). */
	constexpr float GateLeverReturnDegPerSecond = 240.0f;
	/** The ratchet loop stops this long after a full hold should have ended (a lost stop). */
	constexpr double GateLeverRatchetStaleSeconds = 1.0;
	/** Without the art: the post's Pivot and Lamp sockets (UE cm, the mesh notes). */
	const FVector GateLeverPivotAt(0.0f, 0.0f, 134.0f);
	const FVector GateLeverLampAt(15.7f, 0.0f, 128.0f);
	constexpr float GateLeverTickSeconds = 1.0f / 30.0f;

	/** The shutter (brief 2): 20 slats of 12.5 cm; a slat is hidden once its centre passes this height (the box). */
	constexpr int32 ShutterSlatCount = 20;
	constexpr float ShutterSlatPitchCm = 12.5f;
	constexpr float ShutterHideAboveCm = 250.0f;
	constexpr int32 ShutterPatchSlat = 7;
	constexpr int32 ShutterSignSlat = 10;
	/** The blocker stays on until the curtain is this far up. */
	constexpr float ShutterBlockBelowOpen = 0.6f;

	double HangarServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	bool HangarIsHeld(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		return Director && Director->IsInHangar();
	}

	float HangarLeverHoldSeconds(const UObject* WorldContextObject)
	{
		const UCompanyComponent* Company = UCompanyComponent::Get(WorldContextObject);
		return Company ? Company->GetTuning().GateLeverHoldSeconds : 1.0f;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Rules

bool TTMHangar::IsFreightLocked(const AActor* Actor, FString* OutReason)
{
	if (!Actor || !Actor->FindComponentByClass<UCargoItemComponent>() || !TTMHangarGateLocal::HangarIsHeld(Actor))
	{
		return false;
	}
	if (OutReason)
	{
		*OutReason = TEXT("[Cargo] Freight is still being counted. Open the gate first.");
	}
	return true;
}

FString TTMHangar::GetHostName(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (World && World->GetNetMode() != NM_Client)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && PC->PlayerState)
			{
				return PC->PlayerState->GetPlayerName();
			}
		}
	}
	const UCompanyComponent* Company = UCompanyComponent::Get(WorldContextObject);
	return (Company && !Company->GetNetState().HostName.IsEmpty()) ? Company->GetNetState().HostName : FString(TEXT("the host"));
}

bool TTMHangar::BuildHudLines(const APlayerController* PC, TArray<FString>& OutLines)
{
	if (!PC || !TTMHangarGateLocal::HangarIsHeld(PC))
	{
		return false;
	}
	const UCompanyComponent* Company = UCompanyComponent::Get(PC);
	const bool bSolo = !Company || Company->GetShopCrewCount() <= 1;
	if (bSolo)
	{
		OutLines.Add(TEXT("Hangar: shop at the Wish Book, then pull OPEN THE GATE to start boarding."));
	}
	else if (UPayoutComponent::IsLocalPlayerTheHost(PC))
	{
		OutLines.Add(TEXT("Hangar: shop at the Wish Book. Host: pull OPEN THE GATE to start boarding."));
	}
	else
	{
		OutLines.Add(FString::Printf(TEXT("Hangar: shop at the Wish Book. %s opens the gate."), *GetHostName(PC)));
	}
	const FCompanyPendingOrder* Pending = Company ? &Company->GetNetState().PendingOrder : nullptr;
	if (Pending && Pending->bValid)
	{
		const int32 Left = FMath::Max(0, FMath::CeilToInt(Pending->EndServerTime - TTMHangarGateLocal::HangarServerNow(PC->GetWorld())));
		const FCatalogueRow* Row = TTMCatalogue::FindRow(Pending->ItemId);
		const FString Item = Row ? TTMCatalogue::GetShortName(*Row) : Pending->ItemId.ToString();
		const FString MyKey = PC->PlayerState ? UCrewLossSubsystem::GetPlayerKey(PC->PlayerState) : FString();
		OutLines.Add(Company->IsPendingOrderBy(MyKey)
			? FString::Printf(TEXT("Your order: the %s (%s). A crewmate countersigns at the Wish Book. %d:%02d"), *Item,
				*FText::AsNumber(Pending->Price).ToString(), Left / 60, Left % 60)
			: FString::Printf(TEXT("%s wants the %s (%s). Countersign at the Wish Book. %d:%02d"), *Pending->RequesterName, *Item,
				*FText::AsNumber(Pending->Price).ToString(), Left / 60, Left % 60));
	}
	// Switch-on S3: the run the Dispatch Console has chosen (last, so the lines above keep their places)
	if (const ADispatchConsole* Console = ADispatchConsole::Find(PC))
	{
		const int32 Key = Console->GetSelectedKey();
		FDispatchCardView View;
		if (Key >= 0 && Console->BuildCardView(Key, View))
		{
			OutLines.Add(FString::Printf(TEXT("Next run: %s (%s). %s"), *ADispatchConsole::KeyTitle(Key), *View.Name,
				(UPayoutComponent::IsLocalPlayerTheHost(PC) || bSolo) ? TEXT("Change it at the Dispatch Console.") : TEXT("Suggest a run at the Dispatch Console.")));
		}
	}
	return true;
}

bool TTMHangar::GetBankReadout(const UObject* WorldContextObject, FString& OutText, bool& bOutRed)
{
	const UCompanyComponent* Company = UCompanyComponent::Get(WorldContextObject);
	if (!Company || !TTMHangarGateLocal::HangarIsHeld(WorldContextObject))
	{
		return false;
	}
	const FCompanyNetState& Net = Company->GetNetState();
	bOutRed = Net.Company.Bank < 0 || Net.bCreditHold;
	OutText = FString::Printf(TEXT("Bank %s%s"), *FText::AsNumber(Net.Company.Bank).ToString(), Net.bCreditHold ? TEXT(" (CREDIT HOLD)") : TEXT(""));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// The lever

AHangarGateLever::AHangarGateLever()
{
	using namespace TTMHangarGateLocal;

	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = GateLeverTickSeconds;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cube(HangarCubePath);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Sphere(HangarSpherePath);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Stand-in: the 14 x 14 x 120 post with the box on top (the art replaces it)
	PostMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PostMesh"));
	PostMesh->SetupAttachment(Root);
	PostMesh->SetStaticMesh(Cube.Get());
	PostMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 72.0f));
	PostMesh->SetRelativeScale3D(FVector(0.2f, 0.2f, 1.44f));
	PostMesh->SetCanEverAffectNavigation(false);

	HandlePivot = CreateDefaultSubobject<USceneComponent>(TEXT("HandlePivot"));
	HandlePivot->SetupAttachment(Root);
	HandlePivot->SetRelativeLocation(GateLeverPivotAt);
	HandleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandleMesh"));
	HandleMesh->SetupAttachment(HandlePivot);
	HandleMesh->SetStaticMesh(Cube.Get());
	HandleMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 24.0f));
	HandleMesh->SetRelativeScale3D(FVector(0.04f, 0.04f, 0.48f));
	HandleMesh->SetCollisionProfileName(TEXT("NoCollision"));
	HandleMesh->SetCanEverAffectNavigation(false);

	LampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampMesh"));
	LampMesh->SetupAttachment(Root);
	LampMesh->SetStaticMesh(Sphere.Get());
	LampMesh->SetRelativeLocation(GateLeverLampAt);
	LampMesh->SetRelativeScale3D(FVector(0.06f));
	LampMesh->SetCollisionProfileName(TEXT("NoCollision"));
	LampMesh->SetCanEverAffectNavigation(false);
	LampMesh->SetVisibility(false);

	UseZone = CreateDefaultSubobject<UBoxComponent>(TEXT("UseZone"));
	UseZone->SetupAttachment(Root);
	UseZone->SetBoxExtent(FVector(25.0f, 20.0f, 40.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 135.0f));
	UseZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UseZone->SetCanEverAffectNavigation(false);
}

void AHangarGateLever::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHangarGateLever, HoldStartServerTime);
}

void AHangarGateLever::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AHangarGateLever::ApplyArt()
{
	using namespace TTMHangarGateLocal;

	if (UStaticMesh* Post = TTMEva::LoadEvaArt(TEXT("SM_GateLever_Post")))
	{
		PostMesh->SetStaticMesh(Post);
		PostMesh->SetRelativeTransform(FTransform::Identity);
	}
	const bool bPostArt = PostMesh->GetStaticMesh() && PostMesh->DoesSocketExist(TEXT("Pivot"));
	TTMEva::AttachEvaArt(HandlePivot, bPostArt ? static_cast<USceneComponent*>(PostMesh.Get()) : static_cast<USceneComponent*>(Root.Get()),
		bPostArt ? FName(TEXT("Pivot")) : NAME_None, FTransform(GateLeverPivotAt));
	if (UStaticMesh* Handle = TTMEva::LoadEvaArt(TEXT("SM_GateLever_Handle")))
	{
		HandleMesh->SetStaticMesh(Handle);
		HandleMesh->SetRelativeTransform(FTransform::Identity);
	}
	if (UStaticMesh* Lamp = TTMEva::LoadEvaArt(TEXT("SM_GateLever_Lamp_On")))
	{
		LampMesh->SetStaticMesh(Lamp);
		LampMesh->SetRelativeScale3D(FVector::OneVector);
		TTMEva::AttachEvaArt(LampMesh, bPostArt ? static_cast<USceneComponent*>(PostMesh.Get()) : static_cast<USceneComponent*>(Root.Get()),
			bPostArt ? FName(TEXT("Lamp")) : NAME_None, FTransform(GateLeverLampAt));
	}
	HandlePivot->SetRelativeRotation(FRotator(ShownPitch, 0.0f, 0.0f));
}

void AHangarGateLever::BeginPlay()
{
	ApplyArt();
	if (!ClunkSound) { ClunkSound = TTMEva::LoadEvaSfx(TEXT("SFX_GateLeverClunk"), TEXT("SFX_ClampClunk")); }
	if (!RatchetSound) { RatchetSound = TTMEva::LoadEvaSfx(TEXT("SFX_GateLeverRatchet")); }
	Super::BeginPlay();
}

FText AHangarGateLever::GetUsePrompt() const
{
	return LOCTEXT("OpenGate", "Open the gate");
}

FText AHangarGateLever::GetUsePromptFor(const APlayerController* User) const
{
	return UPayoutComponent::IsLocalPlayerTheHost(User)
		? LOCTEXT("OpenGate", "Open the gate")
		: FText::Format(LOCTEXT("OpenGateHostOnly", "Open the gate (host only: {0})"), FText::FromString(TTMHangar::GetHostName(this)));
}

float AHangarGateLever::GetUseHoldSeconds() const
{
	return TTMHangarGateLocal::HangarLeverHoldSeconds(this);
}

bool AHangarGateLever::CanUse(const APlayerController* User) const
{
	return TTMHangarGateLocal::HangarIsHeld(this);
}

bool AHangarGateLever::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (!TTMHangarGateLocal::HangarIsHeld(this))
	{
		OutRefusal = LOCTEXT("GateOpen", "[Mission] The gate is already open.");
		return false;
	}
	// The host's call (the listen-server host's controller is the local one on the server). Solo: you.
	if (!User || !User->IsLocalController())
	{
		OutRefusal = FText::Format(LOCTEXT("HostOnly", "[Mission] Only the host can open the gate ({0})."), FText::FromString(TTMHangar::GetHostName(this)));
		return false;
	}
	return true;
}

void AHangarGateLever::SetRatchetPlaying(bool bPlay)
{
	if (bPlay && !RatchetAudio && RatchetSound && HandlePivot)
	{
		RatchetAudio = UGameplayStatics::SpawnSoundAttached(RatchetSound, HandlePivot, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
			true, 1.0f, 1.0f, 0.0f, nullptr, nullptr, false);
		// Made playing; kept (not auto-destroyed) for every later hold
	}
	if (!RatchetAudio)
	{
		return;
	}
	if (bPlay && !RatchetAudio->IsPlaying())
	{
		RatchetAudio->Play();
	}
	else if (!bPlay && RatchetAudio->IsPlaying())
	{
		RatchetAudio->Stop();
	}
}

void AHangarGateLever::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetRatchetPlaying(false);
	Super::EndPlay(EndPlayReason);
}

void AHangarGateLever::OnUseStarted(APlayerController* User)
{
	HoldStartServerTime = static_cast<float>(TTMHangarGateLocal::HangarServerNow(GetWorld()));
	ForceNetUpdate();
}

void AHangarGateLever::OnUseStopped(APlayerController* User, bool bCompleted)
{
	HoldStartServerTime = -1.0f;
	ForceNetUpdate();
}

void AHangarGateLever::OnUseCompleted(APlayerController* User)
{
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const FString Who = (User && User->PlayerState) ? User->PlayerState->GetPlayerName() : FString(TEXT("?"));
	if (Director && Director->ServerOpenGate(*FString::Printf(TEXT("the lever, %s"), *Who)))
	{
		UE_LOG(LogCompany, Log, TEXT("[Hangar] %s pulled OPEN THE GATE: Boarding."), *Who);
	}
}

void AHangarGateLever::Tick(float DeltaSeconds)
{
	using namespace TTMHangarGateLocal;

	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bInHangar = HangarIsHeld(this);
	// The handle: pulled while the gate is open; in the Hangar it follows the hold, else springs back to rest
	float Target = bInHangar ? GateLeverRestPitch : GateLeverPulledPitch;
	const bool bHeld = bInHangar && HoldStartServerTime >= 0.0f;
	if (bHeld)
	{
		const float Hold = FMath::Max(0.1f, HangarLeverHoldSeconds(this));
		const float Alpha = FMath::Clamp(static_cast<float>(HangarServerNow(GetWorld()) - HoldStartServerTime) / Hold, 0.0f, 1.0f);
		ShownPitch = FMath::Lerp(GateLeverRestPitch, GateLeverPulledPitch, Alpha);
	}
	else
	{
		ShownPitch = FMath::FInterpConstantTo(ShownPitch, Target, DeltaSeconds, GateLeverReturnDegPerSecond);
	}
	// The ratchet runs while held; a hold the server never ended (a stale replicated start) stops after the hold time
	// and its slack, as do a cancel (the start goes back to -1), the gate opening and EndPlay
	const bool bRatchet = bHeld && HangarServerNow(GetWorld()) - HoldStartServerTime < HangarLeverHoldSeconds(this) + GateLeverRatchetStaleSeconds;
	SetRatchetPlaying(bRatchet);
	if (!bSeenSeeded)
	{
		// A late joiner sees the end state, no clunk
		bSeenSeeded = true;
		bSeenInHangar = bInHangar;
		ShownPitch = Target;
	}
	else if (bSeenInHangar && !bInHangar)
	{
		ShownPitch = GateLeverPulledPitch;
		if (ClunkSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ClunkSound, HandlePivot->GetComponentLocation());
		}
	}
	bSeenInHangar = bInHangar;
	HandlePivot->SetRelativeRotation(FRotator(ShownPitch, 0.0f, 0.0f));
	// The green lamp: the gate is open (done)
	LampMesh->SetVisibility(!bInHangar);
}

// ---------------------------------------------------------------------------------------------------------------
// The shutter

AHangarGateShutter::AHangarGateShutter()
{
	using namespace TTMHangarGateLocal;

	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cube(HangarCubePath);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Stand-in: the roller box across the top (the art's frame replaces it)
	FrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameMesh"));
	FrameMesh->SetupAttachment(Root);
	FrameMesh->SetStaticMesh(Cube.Get());
	FrameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 265.0f));
	FrameMesh->SetRelativeScale3D(FVector(0.3f, 3.1f, 0.3f));
	FrameMesh->SetCanEverAffectNavigation(false);

	Slats.Reserve(ShutterSlatCount);
	for (int32 Index = 0; Index < ShutterSlatCount; ++Index)
	{
		UStaticMeshComponent* Slat = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Slat_%02d"), Index));
		Slat->SetupAttachment(Root);
		Slat->SetStaticMesh(Cube.Get());
		Slat->SetRelativeLocation(FVector(0.0f, 0.0f, ShutterSlatPitchCm * 0.5f + ShutterSlatPitchCm * Index));
		Slat->SetRelativeScale3D(FVector(0.03f, 3.0f, ShutterSlatPitchCm / 100.0f * 0.96f));
		Slat->SetCollisionProfileName(TEXT("NoCollision"));
		Slat->SetCanEverAffectNavigation(false);
		Slats.Add(Slat);
	}

	SignMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SignMesh"));
	SignMesh->SetupAttachment(Slats[ShutterSignSlat]);
	SignMesh->SetCollisionProfileName(TEXT("NoCollision"));
	SignMesh->SetCanEverAffectNavigation(false);
	SignMesh->SetVisibility(false);

	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(Root);
	Blocker->SetBoxExtent(FVector(8.0f, 150.0f, 125.0f));
	Blocker->SetRelativeLocation(FVector(0.0f, 0.0f, 125.0f));
	Blocker->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Blocker->SetCanEverAffectNavigation(false);
}

void AHangarGateShutter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	ApplyRoll(0.0f);
}

void AHangarGateShutter::ApplyArt()
{
	using namespace TTMHangarGateLocal;

	const bool bFrameArt = [this]()
	{
		if (UStaticMesh* Frame = TTMEva::LoadEvaArt(TEXT("SM_GateShutter")))
		{
			FrameMesh->SetStaticMesh(Frame);
			FrameMesh->SetRelativeTransform(FTransform::Identity);
			return true;
		}
		return false;
	}();
	UStaticMesh* SlatArt = TTMEva::LoadEvaArt(TEXT("SM_GateShutter_Slat"));
	UStaticMesh* PatchArt = TTMEva::LoadEvaArt(TEXT("SM_GateShutter_SlatPatch"));
	SlatClosedZ.SetNum(Slats.Num());
	for (int32 Index = 0; Index < Slats.Num(); ++Index)
	{
		const FName Socket(*FString::Printf(TEXT("Slat_%02d"), Index));
		FVector At(0.0f, 0.0f, ShutterSlatPitchCm * 0.5f + ShutterSlatPitchCm * Index);
		if (bFrameArt && FrameMesh->DoesSocketExist(Socket))
		{
			At = FrameMesh->GetSocketTransform(Socket, RTS_Component).GetLocation();
		}
		SlatClosedZ[Index] = At.Z;
		UStaticMesh* Art = (Index == ShutterPatchSlat && PatchArt) ? PatchArt : SlatArt;
		if (Art)
		{
			Slats[Index]->SetStaticMesh(Art);
			Slats[Index]->SetRelativeScale3D(FVector::OneVector);
		}
		Slats[Index]->SetRelativeLocation(At);
	}
	if (UStaticMesh* Sign = TTMEva::LoadEvaArt(TEXT("SM_GateShutter_Sign")))
	{
		SignMesh->SetStaticMesh(Sign);
		// The frame's Sign socket, relative to slat 10's closed spot
		FVector SignAt(1.2f, 0.0f, 0.0f);
		if (bFrameArt && FrameMesh->DoesSocketExist(TEXT("Sign")))
		{
			SignAt = FrameMesh->GetSocketTransform(TEXT("Sign"), RTS_Component).GetLocation() - FVector(0.0f, 0.0f, SlatClosedZ[ShutterSignSlat]);
		}
		SignMesh->SetRelativeLocation(SignAt);
		SignMesh->SetVisibility(true);
	}
}

void AHangarGateShutter::ApplyRoll(float Open01)
{
	using namespace TTMHangarGateLocal;

	const float Offset = FMath::Clamp(Open01, 0.0f, 1.0f) * ShutterHideAboveCm;
	for (int32 Index = 0; Index < Slats.Num(); ++Index)
	{
		const float Z = (SlatClosedZ.IsValidIndex(Index) ? SlatClosedZ[Index] : ShutterSlatPitchCm * (Index + 0.5f)) + Offset;
		FVector At = Slats[Index]->GetRelativeLocation();
		At.Z = Z;
		Slats[Index]->SetRelativeLocation(At);
		// Slat 10 carries the sign: it hides with it
		Slats[Index]->SetVisibility(Z < ShutterHideAboveCm, Index == ShutterSignSlat);
	}
	if (SignMesh->GetStaticMesh() == nullptr)
	{
		SignMesh->SetVisibility(false);
	}
	const bool bBlock = Open01 < ShutterBlockBelowOpen;
	Blocker->SetCollisionEnabled(bBlock ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

void AHangarGateShutter::BeginPlay()
{
	ApplyArt();
	if (!RattleSound) { RattleSound = TTMEva::LoadEvaSfx(TEXT("SFX_ShutterRattle")); }
	Super::BeginPlay();
}

void AHangarGateShutter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!UMissionDirectorComponent::Get(this))
	{
		return;	// a client before the game state arrives
	}
	// Down while the Hangar holds, up otherwise (the blocker runs on the server too: it stops pawns)
	const float Target = TTMHangarGateLocal::HangarIsHeld(this) ? 0.0f : 1.0f;
	if (!bSeeded)
	{
		bSeeded = true;
		ShownOpen01 = Target;
		ApplyRoll(ShownOpen01);
		return;
	}
	if (FMath::IsNearlyEqual(ShownOpen01, Target))
	{
		bWasMoving = false;
		return;
	}
	if (!bWasMoving)
	{
		bWasMoving = true;
		if (RattleSound && GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::PlaySoundAtLocation(this, RattleSound, GetActorLocation() + GetActorUpVector() * 150.0f);
		}
	}
	ShownOpen01 = FMath::FInterpConstantTo(ShownOpen01, Target, DeltaSeconds, 1.0f / FMath::Max(0.1f, RollSeconds));
	ApplyRoll(ShownOpen01);
}

#undef LOCTEXT_NAMESPACE
