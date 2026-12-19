// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/ToiletCubicle.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/TicketCheckComponent.h"
#include "EVA/EvaTypes.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/ArrowComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ToiletCubicle"

namespace TTMToiletLocal
{
	const TCHAR* const ToiletCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");

	const FName ToiletHingeSocket(TEXT("DoorHinge"));
	const FName ToiletLeaf2Socket(TEXT("Leaf2"));
	const FName ToiletSliderSocket(TEXT("Slider"));
	const FName ToiletUseSocket(TEXT("UsePoint"));
	const FName ToiletHideSocket(TEXT("StowawaySpot"));
	const FName ToiletExitSocket(TEXT("ExitPoint"));

	/** The rattle (the brief): both leaves shake +-2 deg at 11 Hz; it runs until the burst (capped here, s). */
	constexpr float ToiletRattleDeg = 2.0f;
	constexpr float ToiletRattleHz = 11.0f;
	constexpr double ToiletRattleMaxSeconds = 3.0;

	/** The burst: snaps open in 0.2 s, overshoots 8 deg and settles over 0.3 s. */
	constexpr double ToiletBurstSnapSeconds = 0.2;
	constexpr double ToiletBurstSettleSeconds = 0.3;
	constexpr float ToiletBurstOvershootDeg = 8.0f;

	/** The newspaper lies on the loo lid, this far above the StowawaySpot floor point (cm). */
	constexpr float ToiletNewspaperLidZ = 45.0f;

	/** A shed newer than this (s) still plays its tip and sound on a client; older (a late joiner) snaps flat. */
	constexpr double RackShedFreshSeconds = 0.5;

	double ToiletServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	TSoftObjectPtr<UStaticMesh> ToiletKitMesh(const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Name));
	}
}

AToiletCubicle::AToiletCubicle()
{
	using namespace TTMToiletLocal;

	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shell"));
	Shell->SetupAttachment(Root);
	Shell->SetCollisionProfileName(TEXT("BlockAll"));

	Loo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Loo"));
	Loo->SetupAttachment(Shell);
	Loo->SetCollisionProfileName(TEXT("BlockAll"));

	// Placeholder door until the art is applied: a 3 x 62 x 192 cm panel in the inboard wall's opening (it hides when open)
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> DoorCube(ToiletCubePath);
	DoorLeaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorLeaf"));
	DoorLeaf->SetupAttachment(Shell);
	DoorLeaf->SetStaticMesh(DoorCube.Get());
	DoorLeaf->SetRelativeLocation(FVector(45.0f, 0.0f, 96.0f));
	DoorLeaf->SetRelativeScale3D(FVector(0.62f, 0.03f, 1.92f));
	DoorLeaf->SetCollisionProfileName(TEXT("BlockAll"));
	DoorLeaf->SetCanEverAffectNavigation(false);

	DoorLeafFore = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorLeafFore"));
	DoorLeafFore->SetupAttachment(DoorLeaf);
	DoorLeafFore->SetCollisionProfileName(TEXT("BlockAll"));
	DoorLeafFore->SetCanEverAffectNavigation(false);

	Slider = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Slider"));
	Slider->SetupAttachment(DoorLeaf);
	Slider->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Slider->SetCanEverAffectNavigation(false);

	Newspaper = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Newspaper"));
	Newspaper->SetupAttachment(Shell);
	Newspaper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Newspaper->SetCanEverAffectNavigation(false);
	Newspaper->SetVisibility(false);

	SliderText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SliderText"));
	SliderText->SetupAttachment(Shell);
	SliderText->SetRelativeLocation(FVector(45.0f, -3.0f, 145.0f));
	SliderText->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	SliderText->SetHorizontalAlignment(EHTA_Center);
	SliderText->SetVerticalAlignment(EVRTA_TextCenter);
	SliderText->SetWorldSize(5.0f);
	SliderText->SetTextRenderColor(FColor(0x1E, 0x22, 0x2B));
	SliderText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SliderText->SetCanEverAffectNavigation(false);

	ShellMesh = ToiletKitMesh(TEXT("SM_Cabin_WC_Shell"));
	LooMesh = ToiletKitMesh(TEXT("SM_Cabin_WC_Loo"));
	DoorLeafMesh = ToiletKitMesh(TEXT("SM_Cabin_WC_DoorLeaf"));
	DoorLeafForeMesh = ToiletKitMesh(TEXT("SM_Cabin_WC_DoorLeaf_Fore"));
	SliderVacantMesh = ToiletKitMesh(TEXT("SM_Cabin_WC_Slider_Vacant"));
	SliderOccupiedMesh = ToiletKitMesh(TEXT("SM_Cabin_WC_Slider_Occupied"));
	NewspaperMesh = ToiletKitMesh(TEXT("SM_Stowaway_Newspaper"));
}

void AToiletCubicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AToiletCubicle, NetState);
}

void AToiletCubicle::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	ApplyState();
}

void AToiletCubicle::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
	if (!RattleSound)
	{
		RattleSound = TTMEva::LoadEvaSfx(TEXT("SFX_WCDoorRattle"));
	}
	if (!BurstSound)
	{
		BurstSound = TTMEva::LoadEvaSfx(TEXT("SFX_WCDoorBurst"));
	}
	ShownRattleCount = NetState.RattleCount;
	ShownBurstCount = NetState.BurstCount;
	ApplyState();
}

void AToiletCubicle::ApplyArt()
{
	using namespace TTMToiletLocal;

	if (bArtApplied)
	{
		return;
	}
	UStaticMesh* ShellArt = TTMFlightDeckAssets::LoadMeshIfPresent(ShellMesh);
	UStaticMesh* LeafArt = TTMFlightDeckAssets::LoadMeshIfPresent(DoorLeafMesh);
	if (!ShellArt || !LeafArt)
	{
		return;	// the placeholder door stays (the loose WC meshes in the level are the cubicle until the art loads)
	}
	bArtApplied = true;
	Shell->SetStaticMesh(ShellArt);
	Loo->SetStaticMesh(TTMFlightDeckAssets::LoadMeshIfPresent(LooMesh));

	// The aft leaf on the shell's DoorHinge, the fore leaf on its Leaf2, the slider on its Slider (scale 1, the art's frames)
	DoorLeaf->SetStaticMesh(LeafArt);
	DoorLeaf->AttachToComponent(Shell, FAttachmentTransformRules::KeepRelativeTransform,
		Shell->DoesSocketExist(ToiletHingeSocket) ? ToiletHingeSocket : NAME_None);
	DoorLeaf->SetRelativeTransform(FTransform::Identity);
	DoorLeafFore->SetStaticMesh(TTMFlightDeckAssets::LoadMeshIfPresent(DoorLeafForeMesh));
	DoorLeafFore->AttachToComponent(DoorLeaf, FAttachmentTransformRules::KeepRelativeTransform,
		DoorLeaf->DoesSocketExist(ToiletLeaf2Socket) ? ToiletLeaf2Socket : NAME_None);
	DoorLeafFore->SetRelativeTransform(FTransform::Identity);
	Slider->AttachToComponent(DoorLeaf, FAttachmentTransformRules::KeepRelativeTransform,
		DoorLeaf->DoesSocketExist(ToiletSliderSocket) ? ToiletSliderSocket : NAME_None);
	Slider->SetRelativeTransform(FTransform::Identity);

	// The newspaper on the lid (above the StowawaySpot floor point)
	Newspaper->AttachToComponent(Shell, FAttachmentTransformRules::KeepRelativeTransform,
		Shell->DoesSocketExist(ToiletHideSocket) ? ToiletHideSocket : NAME_None);
	Newspaper->SetRelativeLocation(Shell->DoesSocketExist(ToiletHideSocket) ? FVector(0.0f, 0.0f, ToiletNewspaperLidZ)
		: FallbackHideSpot + FVector(0.0f, 0.0f, ToiletNewspaperLidZ));
	bDoorBaseCaptured = false;
}

void AToiletCubicle::OnRep_NetState()
{
	ApplyState();
}

void AToiletCubicle::ApplyState()
{
	using namespace TTMToiletLocal;

	if (!bDoorBaseCaptured && DoorLeaf)
	{
		DoorLeafBaseLocation = DoorLeaf->GetRelativeLocation();
		DoorLeafBaseRotation = DoorLeaf->GetRelativeRotation();
		bDoorBaseCaptured = true;
	}

	// The slider: OCCUPIED while someone hides inside, VACANT as the stowaway leaves (the meshes, else the text)
	UStaticMesh* SliderArt = bArtApplied ? TTMFlightDeckAssets::LoadMeshIfPresent(NetState.bOccupied ? SliderOccupiedMesh : SliderVacantMesh) : nullptr;
	if (Slider)
	{
		Slider->SetStaticMesh(SliderArt);
		Slider->SetVisibility(SliderArt != nullptr);
	}
	if (SliderText)
	{
		SliderText->SetText(NetState.bOccupied ? LOCTEXT("SliderOccupied", "OCCUPIED") : LOCTEXT("SliderVacant", "VACANT"));
		SliderText->SetVisibility(SliderArt == nullptr && !(NetState.bOpen && !bArtApplied));
	}

	if (Newspaper)
	{
		UStaticMesh* PaperArt = NetState.bNewspaper ? TTMFlightDeckAssets::LoadMeshIfPresent(NewspaperMesh) : nullptr;
		Newspaper->SetStaticMesh(PaperArt);
		Newspaper->SetVisibility(PaperArt != nullptr);
	}

	// Sounds, once per rattle / burst on this machine (never for a late joiner's old ones)
	const FVector SoundAt = Shell && Shell->DoesSocketExist(ToiletUseSocket) ? Shell->GetSocketLocation(ToiletUseSocket) : GetActorLocation();
	if (NetState.RattleCount != ShownRattleCount)
	{
		ShownRattleCount = NetState.RattleCount;
		if (RattleSound && GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::PlaySoundAtLocation(this, RattleSound, SoundAt);
		}
	}
	if (NetState.BurstCount != ShownBurstCount)
	{
		ShownBurstCount = NetState.BurstCount;
		if (BurstSound && GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::PlaySoundAtLocation(this, BurstSound, SoundAt);
		}
	}

	PoseDoor(ToiletServerNow(GetWorld()));
}

void AToiletCubicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Cosmetic, every machine: the rattle and the burst bounce from the replicated start times
	const double Now = TTMToiletLocal::ToiletServerNow(GetWorld());
	const bool bRattling = NetState.RattleServerTime >= 0.0 && NetState.BurstServerTime < NetState.RattleServerTime
		&& Now - NetState.RattleServerTime < TTMToiletLocal::ToiletRattleMaxSeconds;
	const bool bBouncing = NetState.BurstServerTime >= 0.0
		&& Now - NetState.BurstServerTime < TTMToiletLocal::ToiletBurstSnapSeconds + TTMToiletLocal::ToiletBurstSettleSeconds + 0.05;
	if (bRattling || bBouncing || bWasAnimating)
	{
		PoseDoor(Now);
	}
	bWasAnimating = bRattling || bBouncing;
}

void AToiletCubicle::PoseDoor(double ServerNow)
{
	using namespace TTMToiletLocal;

	if (!DoorLeaf)
	{
		return;
	}
	if (!bArtApplied)
	{
		// The placeholder panel cannot swing about the hinge: it simply goes when the door is open
		DoorLeaf->SetVisibility(!NetState.bOpen);
		DoorLeaf->SetCollisionEnabled(NetState.bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
		return;
	}

	float Open = NetState.bOpen ? 1.0f : 0.0f;
	float ShakeDeg = 0.0f;
	const double SinceBurst = ServerNow - NetState.BurstServerTime;
	if (NetState.bOpen && NetState.BurstServerTime >= 0.0 && SinceBurst >= 0.0 && SinceBurst < ToiletBurstSnapSeconds + ToiletBurstSettleSeconds)
	{
		// Snaps open past the stop, then settles back on it
		if (SinceBurst < ToiletBurstSnapSeconds)
		{
			Open = static_cast<float>(SinceBurst / ToiletBurstSnapSeconds) * (1.0f + ToiletBurstOvershootDeg / FMath::Max(1.0f, FMath::Abs(DoorOpenYawDeg)));
		}
		else
		{
			const float Settle = static_cast<float>((SinceBurst - ToiletBurstSnapSeconds) / ToiletBurstSettleSeconds);
			Open = 1.0f + (1.0f - Settle) * ToiletBurstOvershootDeg / FMath::Max(1.0f, FMath::Abs(DoorOpenYawDeg));
		}
	}
	const double SinceRattle = ServerNow - NetState.RattleServerTime;
	if (!NetState.bOpen && NetState.RattleServerTime >= 0.0 && NetState.BurstServerTime < NetState.RattleServerTime
		&& SinceRattle >= 0.0 && SinceRattle < ToiletRattleMaxSeconds)
	{
		ShakeDeg = ToiletRattleDeg * FMath::Sin(static_cast<float>(SinceRattle) * ToiletRattleHz * UE_TWO_PI);
	}

	// An open door is off the NavMesh but would still block a walking pawn (the stowaway runs straight into the swung
	// fore leaf): open leaves let pawns through, shut ones block them. Same call on every machine, from NetState.
	const ECollisionResponse PawnResponse = NetState.bOpen ? ECR_Ignore : ECR_Block;
	if (DoorLeaf->GetCollisionResponseToChannel(ECC_Pawn) != PawnResponse)
	{
		DoorLeaf->SetCollisionResponseToChannel(ECC_Pawn, PawnResponse);
	}
	if (DoorLeafFore && DoorLeafFore->GetCollisionResponseToChannel(ECC_Pawn) != PawnResponse)
	{
		DoorLeafFore->SetCollisionResponseToChannel(ECC_Pawn, PawnResponse);
	}

	const float AftYaw = DoorOpenYawDeg * Open + ShakeDeg;
	DoorLeaf->SetRelativeLocationAndRotation(DoorLeafBaseLocation, DoorLeafBaseRotation + FRotator(0.0f, AftYaw, 0.0f));
	if (DoorLeafFore)
	{
		DoorLeafFore->SetRelativeRotation(FRotator(0.0f, -2.0f * DoorOpenYawDeg * Open - ShakeDeg, 0.0f));
	}
}

FText AToiletCubicle::GetUsePrompt() const
{
	if (NetState.bOccupied)
	{
		return LOCTEXT("PromptKnock", "Try the door (OCCUPIED)");
	}
	return NetState.bOpen ? LOCTEXT("PromptShut", "Shut the toilet door") : LOCTEXT("PromptOpen", "Open the toilet door");
}

bool AToiletCubicle::CanUse(const APlayerController* User) const
{
	return true;
}

bool AToiletCubicle::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (BurstTimer.IsValid() && GetWorldTimerManager().IsTimerActive(BurstTimer))
	{
		OutRefusal = LOCTEXT("RefuseRattling", "[Cabin] Somebody's in there!");
		return false;
	}
	return true;
}

void AToiletCubicle::OnUseCompleted(APlayerController* User)
{
	if (!HasAuthority())
	{
		return;
	}
	if (Occupant.IsValid())
	{
		StartRattle();
		return;
	}
	NetState.bOpen = !NetState.bOpen;
	ForceNetUpdate();
	ApplyState();
}

void AToiletCubicle::StartRattle()
{
	if (!HasAuthority() || !Occupant.IsValid() || GetWorldTimerManager().IsTimerActive(BurstTimer))
	{
		return;
	}
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	const float Seconds = Manifest ? Manifest->GetTuning().CubicleRattleSeconds : 1.0f;
	NetState.RattleServerTime = TTMToiletLocal::ToiletServerNow(GetWorld());
	++NetState.RattleCount;
	ForceNetUpdate();
	ApplyState();
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] The toilet door rattles (%.1f s)."), Seconds);
	if (Seconds <= 0.0f)
	{
		Burst();
		return;
	}
	GetWorldTimerManager().SetTimer(BurstTimer, this, &AToiletCubicle::Burst, Seconds, false);
}

void AToiletCubicle::Burst()
{
	GetWorldTimerManager().ClearTimer(BurstTimer);
	APassengerCharacter* Stowaway = Occupant.Get();
	Occupant.Reset();
	NetState.bOccupied = false;
	NetState.bOpen = true;
	NetState.bNewspaper = true;
	NetState.BurstServerTime = TTMToiletLocal::ToiletServerNow(GetWorld());
	++NetState.BurstCount;
	ForceNetUpdate();
	ApplyState();
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] The toilet door bursts open."));
	if (Stowaway)
	{
		if (UTicketCheckComponent* TicketCheck = UTicketCheckComponent::Get(this))
		{
			TicketCheck->RevealStowaway(Stowaway, nullptr, TEXT("burst out of the toilet"));
		}
	}
}

void AToiletCubicle::SetOccupant(APassengerCharacter* InOccupant)
{
	if (!HasAuthority())
	{
		return;
	}
	Occupant = InOccupant;
	NetState.bOccupied = InOccupant != nullptr;
	if (InOccupant)
	{
		NetState.bOpen = false;
	}
	ForceNetUpdate();
	ApplyState();
}

void AToiletCubicle::ResetForMission()
{
	if (!HasAuthority())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(BurstTimer);
	Occupant.Reset();
	NetState.bOccupied = false;
	NetState.bOpen = false;
	NetState.bNewspaper = false;
	ForceNetUpdate();
	ApplyState();
}

FVector AToiletCubicle::GetSocketOrFallback(FName Socket, const FVector& Fallback) const
{
	if (Shell && Shell->DoesSocketExist(Socket))
	{
		return Shell->GetSocketLocation(Socket);
	}
	return Shell ? Shell->GetComponentTransform().TransformPosition(Fallback) : GetActorTransform().TransformPosition(Fallback);
}

FTransform AToiletCubicle::GetHideTransform() const
{
	const FVector Hide = GetSocketOrFallback(TTMToiletLocal::ToiletHideSocket, FallbackHideSpot);
	const FVector Exit = GetSocketOrFallback(TTMToiletLocal::ToiletExitSocket, FallbackExitPoint);
	return FTransform(FRotator(0.0f, (Exit - Hide).Rotation().Yaw, 0.0f), Hide);
}

FTransform AToiletCubicle::GetExitTransform() const
{
	const FVector Hide = GetSocketOrFallback(TTMToiletLocal::ToiletHideSocket, FallbackHideSpot);
	const FVector Exit = GetSocketOrFallback(TTMToiletLocal::ToiletExitSocket, FallbackExitPoint);
	return FTransform(FRotator(0.0f, (Exit - Hide).Rotation().Yaw, 0.0f), Exit);
}

// ---------------------------------------------------------------------------------------------------------------
// The rack hiding spot

AStowawayRackSpot::AStowawayRackSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	OpenCase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OpenCase"));
	OpenCase->SetupAttachment(Root);
	OpenCase->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	// It is shed where the stowaway stands: pawns pass through it (the stowaway was bumped round it on the way out)
	OpenCase->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	OpenCase->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OpenCase->SetCanEverAffectNavigation(false);
	OpenCase->SetVisibility(false);

#if WITH_EDITORONLY_DATA
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (Arrow)
	{
		Arrow->SetupAttachment(Root);
		Arrow->SetArrowColor(FLinearColor(0.75f, 0.5f, 0.2f));
	}
#endif

	OpenCaseMesh = TTMToiletLocal::ToiletKitMesh(TEXT("SM_Stowaway_Case_Open"));
}

void AStowawayRackSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AStowawayRackSpot, bCaseShed);
	DOREPLIFETIME(AStowawayRackSpot, CaseShedServerTime);
}

void AStowawayRackSpot::BeginPlay()
{
	Super::BeginPlay();
	if (!StandUpSound)
	{
		StandUpSound = TTMEva::LoadEvaSfx(TEXT("SFX_CaseStandUp"));
	}
	ApplyCase(false);
}

void AStowawayRackSpot::SetCaseShed(bool bInShed)
{
	if (!HasAuthority() || bCaseShed == bInShed)
	{
		return;
	}
	bCaseShed = bInShed;
	CaseShedServerTime = bInShed ? TTMToiletLocal::ToiletServerNow(GetWorld()) : -1.0;
	ForceNetUpdate();
	ApplyCase(true);
}

void AStowawayRackSpot::OnRep_CaseShed()
{
	// Just shed: the tip and the sound. Shed a while ago (a late joiner): lying flat, silent
	const double Since = TTMToiletLocal::ToiletServerNow(GetWorld()) - CaseShedServerTime;
	ApplyCase(bCaseShed && CaseShedServerTime >= 0.0 && Since <= TTMToiletLocal::RackShedFreshSeconds);
}

void AStowawayRackSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	const float T = (World && TipStartTime >= 0.0) ? static_cast<float>((World->GetTimeSeconds() - TipStartTime) / FMath::Max(0.01f, OpenCaseTipSeconds)) : 1.0f;
	PoseOpenCase(FMath::Clamp(T, 0.0f, 1.0f));
	if (T >= 1.0f)
	{
		SetActorTickEnabled(false);
	}
}

void AStowawayRackSpot::PoseOpenCase(float Tip01)
{
	// About its own pivot (the back bottom edge): pitch -90 standing to 0 flat, eased in like a fall
	const float Eased = Tip01 * Tip01;
	const FTransform Tip(FRotator(-90.0f * (1.0f - Eased), 0.0f, 0.0f));
	OpenCase->SetRelativeTransform(Tip * OpenCaseOffset);
}

void AStowawayRackSpot::ApplyCase(bool bPlaySound)
{
	UStaticMesh* Art = bCaseShed ? TTMFlightDeckAssets::LoadMeshIfPresent(OpenCaseMesh) : nullptr;
	OpenCase->SetStaticMesh(Art);
	OpenCase->SetVisibility(Art != nullptr);
	OpenCase->SetCollisionEnabled(Art ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	// Just shed on this machine: it stands, then tips back flat; a late joiner (no sound) sees it lying flat
	const UWorld* World = GetWorld();
	if (Art && bPlaySound && World && OpenCaseTipSeconds > 0.0f)
	{
		TipStartTime = World->GetTimeSeconds();
		PoseOpenCase(0.0f);
		SetActorTickEnabled(true);
	}
	else
	{
		PoseOpenCase(1.0f);
		SetActorTickEnabled(false);
	}
	if (bPlaySound && bCaseShed && StandUpSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, StandUpSound, GetActorLocation());
	}
}

#undef LOCTEXT_NAMESPACE
