// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/ShoreLeavePost.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Arrival/ArrivalTypes.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "EVA/EvaTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "ShoreLeavePost"

namespace TTMShorePostLocal
{
	/** Seats per post face: Aboard_1-5, Clock_1-3, ClockWord, Lamp. */
	constexpr int32 PostSeatsPerFace = 10;

	/** Stage 14b: the CARGO line's colours (Docs/ArtStyle.md): Signal Blue #3A86FF while open, Go Green #2EC4B6 signed. */
	const FColor PostCargoOpenColour(58, 134, 255);
	const FColor PostCargoSignedColour(46, 196, 182);
	constexpr int32 PostClockWordSeat = 8;
	constexpr int32 PostLampSeat = 9;

	/** The post's Aboard cards are built 1.4x the clock cards (Art/FirstPlayable/README.md, Lounge); an art fit, not tuning. */
	constexpr float PostAboardCardScale = 1.4f;

	/** The repeater's seats: Word, Card_1-5. */
	constexpr int32 RepeaterSeatCount = 6;

	/** The longest free time the one minute card can show (9:59). */
	constexpr int32 PostClockMaxSeconds = 9 * 60 + 59;

	FName PostDigitCard(int32 Digit)
	{
		return FName(*FString::Printf(TEXT("SM_Flip_Card_%d"), FMath::Clamp(Digit, 0, 9)));
	}

	const FName PostBlankCard(TEXT("SM_Flip_Card_Blank"));
	const FName PostSlashCard(TEXT("SM_Flip_Card_Slash"));
	const FName PostWordAboard(TEXT("SM_Flip_Word_Aboard"));
	const FName PostWordRecall(TEXT("SM_Flip_Word_Recall"));
	const FName PostWordBlank(TEXT("SM_Flip_Word_Blank"));
	const FName PostWordSoulsAboard(TEXT("SM_Flip_Word_SoulsAboard"));
	const FName PostLampOn(TEXT("SM_ShoreLeavePost_Lamp_On"));
	const FName PostLampOff(TEXT("SM_ShoreLeavePost_Lamp_Off"));

	/** ` 3/ 4`: tens (blank under 10), ones, slash, tens, ones. */
	void PostCounterCards(int32 Aboard, int32 Total, FName OutCards[5])
	{
		Aboard = FMath::Clamp(Aboard, 0, 99);
		Total = FMath::Clamp(Total, 0, 99);
		OutCards[0] = Aboard >= 10 ? PostDigitCard(Aboard / 10) : PostBlankCard;
		OutCards[1] = PostDigitCard(Aboard % 10);
		OutCards[2] = PostSlashCard;
		OutCards[3] = Total >= 10 ? PostDigitCard(Total / 10) : PostBlankCard;
		OutCards[4] = PostDigitCard(Total % 10);
	}
}

AShoreLeavePost::AShoreLeavePost()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;

	// The cap presses 2 cm down along -Z (the brief's HornCap pivot is its seat)
	MovingActiveOffset = FVector(0.0f, 0.0f, -2.0f);

	CounterText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CounterText"));
	CounterText->SetupAttachment(Root);
	CounterText->SetRelativeLocation(FVector(14.0f, 0.0f, 180.0f));
	CounterText->SetHorizontalAlignment(EHTA_Center);
	CounterText->SetVerticalAlignment(EVRTA_TextCenter);
	CounterText->SetWorldSize(14.0f);
	CounterText->SetTextRenderColor(FColor(27, 27, 27));
	CounterText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CounterText->SetCanEverAffectNavigation(false);

	ClockText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ClockText"));
	ClockText->SetupAttachment(Root);
	ClockText->SetRelativeLocation(FVector(14.0f, 0.0f, 158.0f));
	ClockText->SetHorizontalAlignment(EHTA_Center);
	ClockText->SetVerticalAlignment(EVRTA_TextCenter);
	ClockText->SetWorldSize(10.0f);
	ClockText->SetTextRenderColor(FColor(27, 27, 27));
	ClockText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ClockText->SetCanEverAffectNavigation(false);

	// Stage 14b fix: out from the face and under the clock cards' lower rim (at 14 cm out and 140 cm up the rim clipped
	// its top head-on), in the palette's Signal Blue (deliveries) until signed, then Go Green (done)
	CargoText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CargoText"));
	CargoText->SetupAttachment(Root);
	// Stage 14c: on the head's crown, face A (it sat under the head, where the HUD's use prompt covers it when you aim at
	// the horn from 150 cm: Saved/Shots/Mixed14b/m14br_r6_post_cargo_150_zoom.png)
	CargoText->SetRelativeLocation(FVector(14.0f, 0.0f, 211.0f));
	CargoText->SetHorizontalAlignment(EHTA_Center);
	CargoText->SetVerticalAlignment(EVRTA_TextCenter);
	CargoText->SetWorldSize(11.0f);
	CargoText->SetTextRenderColor(TTMShorePostLocal::PostCargoOpenColour);
	CargoText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CargoText->SetCanEverAffectNavigation(false);
	CargoText->SetVisibility(false);
}

void AShoreLeavePost::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AShoreLeavePost, PressCount);
}

void AShoreLeavePost::BeginPlay()
{
	// The kit meshes when the Blueprint sets none (soft: the text stand-ins stay until they are imported). Before
	// Super::BeginPlay, which records the cap's rest pose.
	if (BaseMesh && !BaseMesh->GetStaticMesh())
	{
		if (UStaticMesh* Body = TTMEva::LoadEvaArt(bIsRepeater ? TEXT("SM_Cabin_AboardRepeater") : TEXT("SM_ShoreLeavePost")))
		{
			BaseMesh->SetStaticMesh(Body);
		}
	}
	if (bIsRepeater)
	{
		if (MovingMesh)
		{
			MovingMesh->SetVisibility(false);
			MovingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (UseZone)
		{
			UseZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (ClockText)
		{
			ClockText->SetVisibility(false);
		}
		if (CounterText)
		{
			CounterText->SetRelativeLocation(FVector(4.0f, 0.0f, 0.0f));
		}
	}
	else
	{
		if (MovingMesh && !MovingMesh->GetStaticMesh())
		{
			if (UStaticMesh* Cap = TTMEva::LoadEvaArt(TEXT("SM_ShoreLeavePost_HornCap")))
			{
				MovingMesh->SetStaticMesh(Cap);
			}
		}
		if (MovingMesh && BaseMesh && BaseMesh->DoesSocketExist(TEXT("HornCap")))
		{
			TTMEva::AttachEvaArt(MovingMesh, BaseMesh, TEXT("HornCap"));
		}
		if (UseZone && BaseMesh)
		{
			TTMEva::AttachEvaArt(UseZone, BaseMesh, TEXT("UsePoint"), FTransform(FVector(0.0f, 0.0f, 108.0f)));
		}
	}

	if (!ButtonSound)
	{
		ButtonSound = TTMEva::LoadEvaSfx(TEXT("SFX_HornButton"), TEXT("SFX_ButtonPress"));
	}
	if (!FlipClackSound)
	{
		FlipClackSound = TTMEva::LoadEvaSfx(TEXT("SFX_FlipClack"));
	}

	Super::BeginPlay();

	// A press before this machine joined is old news (Docs/Gotchas.md, one-shot counters)
	ShownPressCount = PressCount;
	BuildCards();
	Refresh(true);
}

void AShoreLeavePost::ResetForNewMission()
{
	CapDownUntil = -1.0;
	RefreshMovingPart();
	Refresh(true);
}

UStaticMesh* AShoreLeavePost::FindKitMesh(FName MeshName)
{
	if (MeshName.IsNone() || MissingKitMeshes.Contains(MeshName))
	{
		return nullptr;
	}
	if (const TObjectPtr<UStaticMesh>* Found = KitMeshes.Find(MeshName))
	{
		return *Found;
	}
	UStaticMesh* Mesh = TTMEva::LoadEvaArt(*MeshName.ToString());
	if (Mesh)
	{
		KitMeshes.Add(MeshName, Mesh);
	}
	else
	{
		MissingKitMeshes.Add(MeshName);
	}
	return Mesh;
}

void AShoreLeavePost::BuildCards()
{
	if (bCardsBuilt || !BaseMesh || !BaseMesh->GetStaticMesh())
	{
		return;
	}
	bCardsBuilt = true;

	TArray<FName> Sockets;
	if (bIsRepeater)
	{
		Sockets.Add(TEXT("Word"));
		for (int32 Card = 1; Card <= 5; ++Card)
		{
			Sockets.Add(FName(*FString::Printf(TEXT("Card_%d"), Card)));
		}
	}
	else
	{
		for (const TCHAR* Face : { TEXT("A"), TEXT("B") })
		{
			for (int32 Card = 1; Card <= 5; ++Card)
			{
				Sockets.Add(FName(*FString::Printf(TEXT("%s_Aboard_%d"), Face, Card)));
			}
			for (int32 Card = 1; Card <= 3; ++Card)
			{
				Sockets.Add(FName(*FString::Printf(TEXT("%s_Clock_%d"), Face, Card)));
			}
			Sockets.Add(FName(*FString::Printf(TEXT("%s_ClockWord"), Face)));
			Sockets.Add(FName(*FString::Printf(TEXT("%s_Lamp"), Face)));
		}
	}

	for (int32 Index = 0; Index < Sockets.Num(); ++Index)
	{
		const FName Socket = Sockets[Index];
		UStaticMeshComponent* Seat = nullptr;
		if (BaseMesh->DoesSocketExist(Socket))
		{
			Seat = NewObject<UStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Card_%s"), *Socket.ToString())));
			Seat->SetupAttachment(BaseMesh, Socket);
			// Post seats 0-4 of each face are the Aboard counter (big cards); the clock, word, lamp and repeater are 1.0
			if (!bIsRepeater && (Index % TTMShorePostLocal::PostSeatsPerFace) < 5)
			{
				Seat->SetRelativeScale3D(FVector(TTMShorePostLocal::PostAboardCardScale));
			}
			Seat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Seat->SetCanEverAffectNavigation(false);
			Seat->SetCastShadow(false);
			Seat->RegisterComponent();
		}
		CardSeats.Add(Seat);
		CardShown.Add(NAME_None);
	}
}

void AShoreLeavePost::SetCard(int32 Index, FName MeshName, bool bSilent)
{
	if (!CardSeats.IsValidIndex(Index) || !CardSeats[Index] || CardShown[Index] == MeshName)
	{
		return;
	}
	const bool bWasShowing = !CardShown[Index].IsNone();
	CardShown[Index] = MeshName;
	UStaticMeshComponent* Seat = CardSeats[Index];
	UStaticMesh* Mesh = FindKitMesh(MeshName);
	Seat->SetStaticMesh(Mesh);
	Seat->SetVisibility(Mesh != nullptr);

	// The clack, per changed card (not the lamp; not the first draw)
	const bool bLamp = !bIsRepeater && (Index % TTMShorePostLocal::PostSeatsPerFace) == TTMShorePostLocal::PostLampSeat;
	const UWorld* World = GetWorld();
	if (!bSilent && !bLamp && bWasShowing && FlipClackSound && !IsHidden() && World && World->GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FlipClackSound, Seat->GetComponentLocation(), 1.0f, FMath::FRandRange(0.9f, 1.1f));
	}
}

namespace TTMShorePostLocal
{
	/** The current run has a shore leave: a Shore Leave phase, or the Turnaround (stage 14b; replicated phase list: any
	 *  side). */
	bool PostRunHasShoreLeave(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		return Director && Director->RunHasShoreLeave();
	}

	/** Stage 8: a run with passengers (passenger or mixed: the replicated manifest has entries; any side). */
	bool PostRunHasPassengers(const UObject* WorldContextObject)
	{
		const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(WorldContextObject);
		return Manifest && Manifest->GetManifest().Entries.Num() > 0;
	}

	/** Stage 8: in flight, Launch until the docking clamp ends Arrival (any side). */
	bool PostIsInFlight(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		const uint8 Phase = Director ? static_cast<uint8>(Director->GetCurrentPhase()) : 0;
		return Director && Director->IsMissionActive() && Phase >= static_cast<uint8>(EMissionPhase::Launch)
			&& Phase <= static_cast<uint8>(EMissionPhase::Arrival);
	}
}

bool AShoreLeavePost::IsLoungeOpen(const UObject* WorldContextObject)
{
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(WorldContextObject);
	return Launch && Launch->IsExteriorDepot() && TTMShorePostLocal::PostRunHasShoreLeave(WorldContextObject);
}

void AShoreLeavePost::Refresh(bool bSilent)
{
	using namespace TTMShorePostLocal;

	// The post is part of the open lounge (hidden, no collision, otherwise). The cabin repeater shows on any run with a
	// Shore Leave phase, in flight too, and hides on the others (visibility only: it has no collision)
	{
		// Stage 8: the repeater shows on every passenger and mixed run (SOULS ABOARD in flight), cargo runs hide it
		const bool bShow = bIsRepeater ? (PostRunHasShoreLeave(this) || PostRunHasPassengers(this)) : IsLoungeOpen(this);
		if (!bVisibilityApplied || bShow != bShownLast)
		{
			bVisibilityApplied = true;
			bShownLast = bShow;
			SetActorHiddenInGame(!bShow);
			if (!bIsRepeater)
			{
				SetActorEnableCollision(bShow);
			}
			bSilent = true;
		}
	}

	BuildCards();

	const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	const FShoreLeaveNetState* State = (Shore && Shore->IsActive()) ? &Shore->GetShoreState() : nullptr;
	const int32 Aboard = State ? State->AboardCount : 0;
	const int32 Total = State ? State->PassengerCount : 0;

	// Stage 8 (Docs/Art/Brief_Stage8_Stowaway.md section 7): in flight the repeater reads SOULS ABOARD n, every passenger
	// and stowaway inside the ship (the manifest's replicated count); the clipboard says 4, the plate says 5
	const UPassengerManifestComponent* PaxManifest = bIsRepeater ? UPassengerManifestComponent::Get(this) : nullptr;
	const bool bSouls = bIsRepeater && !State && PaxManifest && PaxManifest->GetManifest().Entries.Num() > 0 && PostIsInFlight(this);
	const int32 Souls = bSouls ? FMath::Clamp(PaxManifest->GetManifest().SoulsAboard, 0, 99) : 0;

	FName Counter[5];
	if (State)
	{
		PostCounterCards(Aboard, Total, Counter);
	}
	else if (bSouls)
	{
		Counter[0] = Souls >= 10 ? PostDigitCard(Souls / 10) : PostBlankCard;
		Counter[1] = PostDigitCard(Souls % 10);
		Counter[2] = Counter[3] = Counter[4] = PostBlankCard;
	}
	else
	{
		for (FName& Card : Counter)
		{
			Card = PostBlankCard;
		}
	}

	// The clock: the full free time (still) before it starts, counting down, then RECALL in place of the digits
	// (the word card overlaps the digit seats, so they hide while it shows)
	FName Clock[3] = { PostBlankCard, PostBlankCard, PostBlankCard };
	FName ClockWord = NAME_None;
	FString ClockLine;
	if (State)
	{
		if (State->bHornSounded)
		{
			Clock[0] = Clock[1] = Clock[2] = NAME_None;
			ClockWord = PostWordRecall;
			ClockLine = TEXT("RECALL");
		}
		else
		{
			const float Seconds = State->bFreeTimeStarted ? Shore->GetFreeTimeLeftSeconds() : State->FreeTimeSeconds;
			const int32 Whole = FMath::Clamp(FMath::CeilToInt(Seconds), 0, PostClockMaxSeconds);
			Clock[0] = PostDigitCard(Whole / 60);
			Clock[1] = PostDigitCard((Whole % 60) / 10);
			Clock[2] = PostDigitCard(Whole % 10);
			ClockLine = FString::Printf(TEXT("FREE TIME %d:%02d"), Whole / 60, Whole % 60);
		}
	}
	const bool bLampOn = State && State->bHornSounded && Total > 0 && Aboard >= Total;

	// The cards (when the kit has them), else the text stand-ins
	bool bAnySeat = false;
	for (const TObjectPtr<UStaticMeshComponent>& Seat : CardSeats)
	{
		bAnySeat |= Seat != nullptr;
	}
	const bool bCards = bAnySeat && FindKitMesh(PostDigitCard(0)) != nullptr;
	if (bCards)
	{
		if (bIsRepeater)
		{
			SetCard(0, State ? PostWordAboard : (bSouls ? PostWordSoulsAboard : PostWordBlank), bSilent);
			for (int32 Card = 0; Card < 5; ++Card)
			{
				SetCard(1 + Card, Counter[Card], bSilent);
			}
		}
		else
		{
			for (int32 Face = 0; Face < 2; ++Face)
			{
				const int32 Base = Face * PostSeatsPerFace;
				for (int32 Card = 0; Card < 5; ++Card)
				{
					SetCard(Base + Card, Counter[Card], bSilent);
				}
				for (int32 Card = 0; Card < 3; ++Card)
				{
					SetCard(Base + 5 + Card, Clock[Card], bSilent);
				}
				SetCard(Base + PostClockWordSeat, ClockWord, bSilent);
				SetCard(Base + PostLampSeat, bLampOn ? PostLampOn : PostLampOff, bSilent);
			}
		}
	}

	if (CounterText)
	{
		const FString Line = (!bCards && State) ? FString::Printf(TEXT("ABOARD %d/%d%s"), Aboard, Total, bLampOn ? TEXT(" *") : TEXT(""))
			: ((!bCards && bSouls) ? FString::Printf(TEXT("SOULS ABOARD %d"), Souls) : FString());
		CounterText->SetText(FText::FromString(Line));
		CounterText->SetVisibility(!Line.IsEmpty());
	}
	if (ClockText && !bIsRepeater)
	{
		const FString Line = !bCards ? ClockLine : FString();
		ClockText->SetText(FText::FromString(Line));
		ClockText->SetTextRenderColor(State && State->bHornSounded ? FColor(190, 40, 30) : FColor(27, 27, 27));
		ClockText->SetVisibility(!Line.IsEmpty());
	}
	if (CargoText && !bIsRepeater)
	{
		// Stage 14b (Should): the dock half of the Turnaround, text until a card row exists
		FString Line;
		bool bCargoSigned = false;
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
		if (Director && Director->IsTurnaroundRun() && Delivery)
		{
			const FDeliveryReceiptState& Receipt = Delivery->GetReceipt();
			if (Receipt.bFrozen)
			{
				Line = TEXT("SIGNED");
				bCargoSigned = true;
			}
			else if (Receipt.bOpen)
			{
				Line = FString::Printf(TEXT("CARGO %d/%d"), Receipt.CountOnPad(), Receipt.CountToDeliver());
			}
		}
		CargoText->SetText(FText::FromString(Line));
		CargoText->SetTextRenderColor(bCargoSigned ? PostCargoSignedColour : PostCargoOpenColour);
		CargoText->SetVisibility(!Line.IsEmpty());
	}
}

void AShoreLeavePost::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The cap springs back up
	const bool bCapDown = IsMovingPartActive();
	if (bCapDown != bCapWasDown)
	{
		bCapWasDown = bCapDown;
		RefreshMovingPart();
	}

	RefreshAccumulator += DeltaSeconds;
	if (RefreshAccumulator >= RefreshSeconds)
	{
		RefreshAccumulator = 0.0f;
		Refresh(false);
	}
}

bool AShoreLeavePost::IsMovingPartActive() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < CapDownUntil;
}

void AShoreLeavePost::OnRep_PressCount()
{
	if (PressCount == ShownPressCount)
	{
		return;
	}
	ShownPressCount = PressCount;
	if (PressCount == 0)
	{
		return;
	}
	const UWorld* World = GetWorld();
	CapDownUntil = (World ? World->GetTimeSeconds() : 0.0) + CapPressSeconds;
	bCapWasDown = true;
	RefreshMovingPart();
	if (ButtonSound && World && World->GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ButtonSound, MovingMesh ? MovingMesh->GetComponentLocation() : GetActorLocation());
	}
}

bool AShoreLeavePost::GetHornSpeakerLocation(FVector& OutLocation) const
{
	if (bIsRepeater || IsHidden())
	{
		return false;
	}
	OutLocation = (BaseMesh && BaseMesh->DoesSocketExist(TEXT("HornSpeaker"))) ? BaseMesh->GetSocketLocation(TEXT("HornSpeaker"))
		: GetActorLocation() + GetActorUpVector() * 210.0f;
	return true;
}

FText AShoreLeavePost::GetUsePrompt() const
{
	if (bIsRepeater)
	{
		return FText::GetEmpty();
	}
	const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	return (Shore && Shore->IsFreeTimeRunning()) ? LOCTEXT("PromptHornEarly", "Sound the recall horn (early)") : LOCTEXT("PromptHorn", "Sound the recall horn");
}

bool AShoreLeavePost::CanUse(const APlayerController* User) const
{
	const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	return !bIsRepeater && !IsHidden() && Shore && Shore->IsActive() && !Shore->HasHornSounded();
}

bool AShoreLeavePost::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	if (bIsRepeater)
	{
		return false;
	}
	const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	if (!Shore || !Shore->IsActive())
	{
		OutRefusal = LOCTEXT("RefuseNoShoreLeave", "[Depot] The recall horn only sounds during shore leave.");
		return false;
	}
	if (Shore->HasHornSounded())
	{
		OutRefusal = LOCTEXT("RefuseHornDone", "[Depot] The recall horn has already sounded.");
		return false;
	}
	return true;
}

void AShoreLeavePost::OnUseStarted(APlayerController* User)
{
	Super::OnUseStarted(User);

	// Every machine sinks the cap (the host here; clients through the counter)
	PressCount = static_cast<uint8>(PressCount == 255 ? 1 : PressCount + 1);
	ForceNetUpdate();
	OnRep_PressCount();
}

void AShoreLeavePost::OnUseCompleted(APlayerController* User)
{
	UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	if (!HasAuthority() || !Shore)
	{
		return;
	}
	FString Message;
	Shore->SoundHorn(User, TEXT("the post's button"), Message);
	TellUser(User, FText::FromString(Message));
}

// ---------------------------------------------------------------------------------------------------------------

ALoungeShutter::ALoungeShutter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	bReplicates = false;

	ShutterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShutterMesh"));
	SetRootComponent(ShutterMesh);
	ShutterMesh->SetCanEverAffectNavigation(false);
}

void ALoungeShutter::BeginPlay()
{
	if (ShutterMesh && !ShutterMesh->GetStaticMesh())
	{
		if (UStaticMesh* Mesh = TTMEva::LoadEvaArt(TEXT("SM_Lounge_ArchShutter")))
		{
			ShutterMesh->SetStaticMesh(Mesh);
		}
	}
	Super::BeginPlay();
	Apply();
}

void ALoungeShutter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Apply();
}

void ALoungeShutter::Apply()
{
	// Down only at the depot on a run with no shore leave; up everywhere else (the lounge set itself stays scenery)
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const bool bDown = Launch && Launch->IsExteriorDepot() && !AShoreLeavePost::IsLoungeOpen(this);
	if (bApplied && bDown == bDownLast)
	{
		return;
	}
	bApplied = true;
	bDownLast = bDown;
	SetActorHiddenInGame(!bDown);
	SetActorEnableCollision(bDown);
}

#undef LOCTEXT_NAMESPACE
