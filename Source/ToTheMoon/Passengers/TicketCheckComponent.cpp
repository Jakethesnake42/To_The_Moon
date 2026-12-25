// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/TicketCheckComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerSeat.h"
#include "Passengers/TicketPunch.h"
#include "Passengers/ToiletCubicle.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "TicketCheck"

namespace TTMTicketCheckLocal
{
#if !UE_BUILD_SHIPPING
	/** Tests: -1 rolls as usual, 1 always puts the run's stowaway aboard, 0 never does. */
	TAutoConsoleVariable<int32> CVarStowawayForceRoll(TEXT("ttm.Stowaway.ForceRoll"), -1,
		TEXT("Stowaway run roll: -1 normal, 1 always aboard, 0 never (not in Shipping)."), ECVF_Cheat);
	int32 StowawayForcedRoll() { return CVarStowawayForceRoll.GetValueOnGameThread(); }
#else
	int32 StowawayForcedRoll() { return -1; }
#endif

	/** The pass card (Docs/Art/Brief_Stage8_Stowaway.md 4a): px at 1080p, the card's top left is 0,0. */
	constexpr float TicketCardWidth = 480.0f;
	constexpr float TicketCardHeight = 200.0f;
	/** The pass textures are 2x of 504 x 224: the 480 x 200 card sits 4 px in, the margin is its drop shadow. */
	const FVector2D TicketTextureOffset(-4.0f, -4.0f);
	const FVector2D TicketTextureSize(504.0f, 224.0f);
	constexpr float TicketCardBottomFraction = 0.94f;
	constexpr float TicketCardMinScale = 0.75f;
	constexpr float TicketCardTiltDeg = -2.0f;	// stub end (right) up
	constexpr float TicketCardSlidePx = 24.0f;
	constexpr double TicketCardInSeconds = 0.15;
	constexpr double TicketCardOutSeconds = 0.25;
	constexpr double TicketCardPunchAt = 0.35;
	constexpr double TicketCardDipSeconds = 0.08;
	constexpr float TicketCardDipPx = 3.0f;
	constexpr double TicketChadFallSeconds = 0.4;
	constexpr float TicketChadFallPx = 60.0f;
	constexpr float TicketChadSizePx = 24.0f;
	const FVector2D TicketDoodleAt(20.0f, 56.0f);
	constexpr float TicketDoodleSize = 72.0f;
	// 2P test: 4 px lower than first drawn (the name and the destination sat 2-3 px into their PASSENGER / TO labels)
	const FVector2D TicketNameAt(110.0f, 70.0f);
	const FVector2D TicketDestinationAt(110.0f, 116.0f);
	const FVector2D TicketSeatAt(415.0f, 88.0f);
	const FVector2D TicketTargetAt(415.0f, 146.0f);
	constexpr float TicketValueMaxWidth = 230.0f;
	constexpr float TicketNamePx = 19.0f;
	constexpr float TicketNameMinPx = 14.0f;
	constexpr float TicketDestinationPx = 16.0f;
	constexpr float TicketSeatPx = 46.0f;

	/** ArtStyle swatches for the stand-in card (no texture yet). */
	const FLinearColor TicketInk = FLinearColor(FColor(0x1E, 0x22, 0x2B));
	const FLinearColor TicketCream = FLinearColor(FColor(0xF4, 0xEA, 0xD5));
	const FLinearColor TicketTeal = FLinearColor(FColor(0x2E, 0x8C, 0x8A));

	/** The rack stowaway stands up out of the case (the brief's 0.6 s beat); the toilet one is out after the burst. */
	constexpr float TicketRackRunDelay = 0.6f;
	constexpr float TicketToiletRunDelay = 0.3f;

	const TCHAR* const TicketRockDustPath = TEXT("/Game/Art/FirstPlayable/Materials/MI_Pax_RockDust.MI_Pax_RockDust");
	const TCHAR* const TicketRockDustFallbackPath = TEXT("/Game/Art/FirstPlayable/Materials/MI_Pax_PanelSlate.MI_Pax_PanelSlate");
	const TCHAR* const TicketSnapBrimPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Pax_Hat_SnapBrim.SM_Pax_Hat_SnapBrim");
	const TCHAR* const TicketSnapBrimFallbackPath = TEXT("/Game/Art/FirstPlayable/Meshes/SM_Pax_Hat_Fedora.SM_Pax_Hat_Fedora");

	/** A soft path only if its package is on disk (no "failed to load" spam on every machine). */
	FSoftObjectPath TicketPathIfPresent(const TCHAR* Path, const TCHAR* Fallback)
	{
		const FSoftObjectPath First(Path);
		if (FPackageName::DoesPackageExist(First.GetLongPackageName()))
		{
			return First;
		}
		const FSoftObjectPath Second(Fallback);
		return FPackageName::DoesPackageExist(Second.GetLongPackageName()) ? Second : FSoftObjectPath();
	}

	FVector2D TicketRotate(const FVector2D& Point, const FVector2D& Pivot, float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		const float Cos = FMath::Cos(Radians);
		const float Sin = FMath::Sin(Radians);
		const FVector2D Local = Point - Pivot;
		return Pivot + FVector2D(Local.X * Cos - Local.Y * Sin, Local.X * Sin + Local.Y * Cos);
	}

	float TicketEaseOut(float T)
	{
		T = FMath::Clamp(T, 0.0f, 1.0f);
		return 1.0f - (1.0f - T) * (1.0f - T);
	}

	/** Draws Text with its left edge (or centre) and vertical middle at Pos, shrunk to fit MaxWidth (floor MinPx, then an
	 *  ellipsis). Px: the cap height wanted at 1080p. */
	void TicketDrawText(UCanvas* Canvas, UFont* Font, FString Text, FVector2D Pos, float Px, float MinPx, float MaxWidth, float Scale,
		const FLinearColor& Color, bool bCentre)
	{
		if (!Canvas || !Font || Text.IsEmpty())
		{
			return;
		}
		const float FontPx = FMath::Max(1.0f, static_cast<float>(Font->GetMaxCharHeight()));
		float TextScale = Px / FontPx * Scale;
		float Width = 0.0f;
		float Height = 0.0f;
		Canvas->TextSize(Font, Text, Width, Height, TextScale, TextScale);
		if (MaxWidth > 0.0f && Width > MaxWidth * Scale)
		{
			TextScale = FMath::Max(MinPx / FontPx * Scale, TextScale * (MaxWidth * Scale) / Width);
			Canvas->TextSize(Font, Text, Width, Height, TextScale, TextScale);
			while (Width > MaxWidth * Scale && Text.Len() > 4)
			{
				Text = Text.LeftChop(Text.EndsWith(TEXT("...")) ? 4 : 1) + TEXT("...");
				Canvas->TextSize(Font, Text, Width, Height, TextScale, TextScale);
			}
		}
		FCanvasTextItem Item(FVector2D(Pos.X - (bCentre ? 0.5f * Width : 0.0f), Pos.Y - 0.5f * Height), FText::FromString(Text), Font, Color);
		Item.Scale = FVector2D(TextScale, TextScale);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}

	void TicketDrawTile(UCanvas* Canvas, UTexture2D* Texture, const FVector2D& TopLeft, const FVector2D& Size, const FLinearColor& Color, float TiltDeg)
	{
		if (!Canvas)
		{
			return;
		}
		const FTexture* Resource = Texture ? Texture->GetResource() : GWhiteTexture;
		if (!Resource)
		{
			return;
		}
		FCanvasTileItem Tile(TopLeft, Resource, Size, Color);
		Tile.BlendMode = SE_BLEND_Translucent;
		Tile.Rotation = FRotator(0.0f, TiltDeg, 0.0f);
		Tile.PivotPoint = FVector2D(0.5f, 0.5f);
		Canvas->DrawItem(Tile);
	}

	/** Depot security fines a stowaway that is still hidden or loose (a caught one, led or seated, is not fined). */
	bool TicketIsStowawayLoose(const FPassengerNetState& State)
	{
		// Caught once is caught: seated by the crew earlier this run, it is never loose again (thrown out of its seat it
		// walks back)
		return !State.bRemoved && !State.bStowawayCaught && (State.StowawayState == EStowawayState::Hidden
			|| State.StowawayState == EStowawayState::Bolting || State.StowawayState == EStowawayState::Tired);
	}

	/** A fined stowaway is parked this far below where it was (cm). */
	constexpr float TicketFinedParkDropCm = 20000.0f;
}

UTicketCheckComponent::UTicketCheckComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
	MissedStowawayReason = LOCTEXT("MissedStowaway", "Stowaway found by depot security");
}

UTicketCheckComponent* UTicketCheckComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UTicketCheckComponent>() : nullptr;
}

bool UTicketCheckComponent::HasServerAuthority() const
{
	return GetOwner() && GetOwner()->HasAuthority();
}

void UTicketCheckComponent::BeginPlay()
{
	Super::BeginPlay();

	// Local art (soft: skipped until pipeline-artist imports it; the icon folder and /Game/Audio are cooked)
	if (!PassTexture)
	{
		PassTexture = TTMEva::LoadEvaIcon(TEXT("T_UI_BoardingPass"));
	}
	if (!PassPunchedTexture)
	{
		PassPunchedTexture = TTMEva::LoadEvaIcon(TEXT("T_UI_BoardingPass_Punched"));
	}
	if (!ChadTexture)
	{
		ChadTexture = TTMEva::LoadEvaIcon(TEXT("T_UI_PassChad"));
	}
	if (!PunchSound)
	{
		PunchSound = TTMEva::LoadEvaSfx(TEXT("SFX_TicketPunch"));
	}

	if (!HasServerAuthority())
	{
		return;
	}
	if (UMissionDirectorComponent* Director = GetOwner()->FindComponentByClass<UMissionDirectorComponent>())
	{
		Director->OnMissionStarted.AddDynamic(this, &UTicketCheckComponent::HandleMissionStarted);
		Director->OnPhaseChanged.AddDynamic(this, &UTicketCheckComponent::HandlePhaseChanged);
		bDirectorBound = true;
	}
	else
	{
		UE_LOG(LogPassengers, Error, TEXT("[Tickets] No mission director on %s: no stowaways."), *GetNameSafe(GetOwner()));
	}
	// The stowaway roll waits for the roster (R2 review: on a Hangar run it spawns when the gate opens)
	if (UPassengerManifestComponent* Manifest = GetOwner()->FindComponentByClass<UPassengerManifestComponent>())
	{
		RosterStartedHandle = Manifest->OnRosterStarted.AddUObject(this, &UTicketCheckComponent::HandleRosterStarted);
	}
	else
	{
		UE_LOG(LogPassengers, Error, TEXT("[Tickets] No passenger manifest on %s: no stowaways."), *GetNameSafe(GetOwner()));
	}
}

void UTicketCheckComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpawnTimerHandle);
	}
	if (UMissionDirectorComponent* Director = (bDirectorBound && GetOwner()) ? GetOwner()->FindComponentByClass<UMissionDirectorComponent>() : nullptr)
	{
		Director->OnMissionStarted.RemoveDynamic(this, &UTicketCheckComponent::HandleMissionStarted);
		Director->OnPhaseChanged.RemoveDynamic(this, &UTicketCheckComponent::HandlePhaseChanged);
	}
	bDirectorBound = false;
	if (UPassengerManifestComponent* Manifest = (RosterStartedHandle.IsValid() && GetOwner()) ? GetOwner()->FindComponentByClass<UPassengerManifestComponent>() : nullptr)
	{
		Manifest->OnRosterStarted.Remove(RosterStartedHandle);
	}
	RosterStartedHandle.Reset();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the run's stowaways

void UTicketCheckComponent::HandleMissionStarted(EMissionRunType RunType)
{
	bFinedThisRun = false;
	RunRollsThisMission = 0;
	ResetSpots();
	// The roll is not queued here: it follows the roster (HandleRosterStarted), which on a Hangar run spawns when the gate
	// opens. The spawn timer is left alone: the manifest may already have queued it on this same event.
}

void UTicketCheckComponent::HandleRosterStarted()
{
	// Next tick: the roster's own bookkeeping on this event settles first
	if (UWorld* World = GetWorld(); World && HasServerAuthority())
	{
		World->GetTimerManager().ClearTimer(SpawnTimerHandle);
		SpawnTimerHandle = World->GetTimerManager().SetTimerForNextTick(this, &UTicketCheckComponent::SpawnRunStowaways);
	}
}

void UTicketCheckComponent::ResetSpots()
{
	for (TActorIterator<AToiletCubicle> It(GetWorld()); It; ++It)
	{
		It->ResetForMission();
	}
	for (TActorIterator<AStowawayRackSpot> It(GetWorld()); It; ++It)
	{
		It->SetCaseShed(false);
	}
}

AToiletCubicle* UTicketCheckComponent::FindCubicle() const
{
	TActorIterator<AToiletCubicle> It(GetWorld());
	return It ? *It : nullptr;
}

AStowawayRackSpot* UTicketCheckComponent::FindRackSpot() const
{
	TActorIterator<AStowawayRackSpot> It(GetWorld());
	return It ? *It : nullptr;
}

void UTicketCheckComponent::SpawnRunStowaways()
{
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (!Manifest || !HasServerAuthority())
	{
		return;
	}
	const EMissionRunType RunType = Manifest->GetRunType();
	if (RunType == EMissionRunType::Cargo || Manifest->GetManifest().Entries.Num() == 0)
	{
		return;
	}
	// The template's count; with no template asset the built-in passenger run plays as "Depot Shuttle 002" (one)
	const UMissionTemplate* Template = Manifest->GetRunTemplate();
	const int32 Count = Template ? FMath::Clamp(Template->StowawayCount, 0, 1) : (RunType == EMissionRunType::Passenger ? 1 : 0);
	if (Count <= 0)
	{
		return;
	}
	// One roll for the run: the stowaway is aboard about half the time (the template's chance; the CDO's with no asset)
	const float Chance = FMath::Clamp(Template ? Template->StowawayChance : GetDefault<UMissionTemplate>()->StowawayChance, 0.0f, 1.0f);
	const float ChanceRoll = FMath::FRand();
	++RunRollsThisMission;
	const int32 Forced = TTMTicketCheckLocal::StowawayForcedRoll();
	const bool bAboard = Forced >= 0 ? Forced == 1 : ChanceRoll < Chance;
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] Run roll %.2f against chance %.2f%s: %s."), ChanceRoll, Chance,
		Forced >= 0 ? (Forced == 1 ? TEXT(" (forced aboard)") : TEXT(" (forced off)")) : TEXT(""),
		bAboard ? *FString::Printf(TEXT("%d stowaway(s) aboard"), Count) : TEXT("no stowaway this run"));
	if (!bAboard)
	{
		return;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const EStowawaySpot Roll = FMath::RandBool() ? EStowawaySpot::Toilet : EStowawaySpot::Rack;
		FString Why;
		if (!SpawnStowawayAt(Roll, Why))
		{
			const EStowawaySpot Other = Roll == EStowawaySpot::Toilet ? EStowawaySpot::Rack : EStowawaySpot::Toilet;
			FString OtherWhy;
			if (!SpawnStowawayAt(Other, OtherWhy))
			{
				UE_LOG(LogPassengers, Warning, TEXT("[Stowaway] No stowaway this run: %s; %s."), *Why, *OtherWhy);
			}
		}
	}
}

FPassengerRosterEntry UTicketCheckComponent::ResolveLook(int32 Index) const
{
	using namespace TTMTicketCheckLocal;

	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	FPassengerRosterEntry Look = Manifest ? Manifest->GetTuning().StowawayLook : FPassengerRunTuning().StowawayLook;
	if (Index > 0)
	{
		Look.PassengerId = FName(*FString::Printf(TEXT("S-%02d"), Index + 1));
	}
	// The brief's look (RockDust trench, snap-brim) once imported, else the stand-ins; the coat, collar and shades are
	// added on every machine by APassengerCharacter
	if (Look.BodyMaterial.IsNull())
	{
		Look.BodyMaterial = TSoftObjectPtr<UMaterialInterface>(TicketPathIfPresent(TicketRockDustPath, TicketRockDustFallbackPath));
	}
	if (Look.Hat.IsNull())
	{
		Look.Hat = TSoftObjectPtr<UStaticMesh>(TicketPathIfPresent(TicketSnapBrimPath, TicketSnapBrimFallbackPath));
	}
	return Look;
}

APassengerCharacter* UTicketCheckComponent::SpawnStowawayAt(EStowawaySpot Spot, FString& OutWhy)
{
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (!Manifest)
	{
		OutWhy = TEXT("no passenger manifest");
		return nullptr;
	}
	// Every stowaway this run keeps its manifest line (a buyer leaves the pawn list, not the line): S-01, S-02, ...
	const int32 Index = Manifest->GetManifest().Stowaways.Num();
	if (Spot == EStowawaySpot::Toilet)
	{
		AToiletCubicle* Cubicle = FindCubicle();
		if (!Cubicle)
		{
			OutWhy = TEXT("no AToiletCubicle in the level");
			return nullptr;
		}
		if (Cubicle->GetOccupant())
		{
			OutWhy = TEXT("the toilet is already occupied");
			return nullptr;
		}
		APassengerCharacter* Stowaway = Manifest->SpawnStowaway(Cubicle->GetHideTransform(), Spot, ResolveLook(Index));
		if (!Stowaway)
		{
			OutWhy = TEXT("the spawn failed");
			return nullptr;
		}
		Cubicle->SetOccupant(Stowaway);
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is hiding in the toilet (OCCUPIED)."), *Stowaway->GetNetState().DisplayName);
		return Stowaway;
	}

	AStowawayRackSpot* Rack = FindRackSpot();
	if (!Rack)
	{
		OutWhy = TEXT("no AStowawayRackSpot in the level");
		return nullptr;
	}
	for (const APassengerCharacter* Other : Manifest->GetStowawayPawns())
	{
		if (Other && Other->IsStowawayHidden() && !Other->GetNetState().bRemoved && Other->GetNetState().StowawaySpot == EStowawaySpot::Rack)
		{
			OutWhy = TEXT("the rack already has a suitcase with legs");
			return nullptr;
		}
	}
	Rack->SetCaseShed(false);
	APassengerCharacter* Stowaway = Manifest->SpawnStowaway(Rack->GetActorTransform(), Spot, ResolveLook(Index));
	if (!Stowaway)
	{
		OutWhy = TEXT("the spawn failed");
		return nullptr;
	}
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is hiding in the luggage rack (a suitcase with legs)."), *Stowaway->GetNetState().DisplayName);
	return Stowaway;
}

void UTicketCheckComponent::RevealStowaway(APassengerCharacter* Stowaway, APlayerController* By, const TCHAR* How)
{
	using namespace TTMTicketCheckLocal;

	if (!HasServerAuthority() || !IsValid(Stowaway) || !Stowaway->IsStowawayHidden() || Stowaway->GetNetState().bRemoved)
	{
		return;
	}
	const FPassengerNetState& State = Stowaway->GetNetState();
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s found (%s%s)."), *State.DisplayName, How ? How : TEXT("found"),
		(By && By->PlayerState) ? *FString::Printf(TEXT(" by %s"), *By->PlayerState->GetPlayerName()) : TEXT(""));

	if (State.StowawaySpot == EStowawaySpot::Toilet)
	{
		AToiletCubicle* Cubicle = FindCubicle();
		if (Cubicle && Cubicle->GetOccupant() == Stowaway)
		{
			// Still inside: the door rattles first, and the burst calls back here
			Cubicle->StartRattle();
			return;
		}
		const FTransform At = Cubicle ? Cubicle->GetExitTransform()
			: FTransform(Stowaway->GetActorRotation(), Stowaway->GetActorLocation() - FVector(0.0f, 0.0f, Stowaway->GetSimpleCollisionHalfHeight()));
		Stowaway->StowawayReveal(At, TicketToiletRunDelay, TEXT("Can't a fella get some privacy?!"));
		return;
	}

	// The rack: it stands up where the case stood, sheds the case (left lying open) and runs: first straight out along
	// the spot's +X arrow (toward the aisle), facing that way, then the normal flee pathing
	FRotator Facing = Stowaway->GetActorRotation();
	FVector StepOut = FVector::ZeroVector;
	if (AStowawayRackSpot* Rack = FindRackSpot())
	{
		Rack->SetCaseShed(true);
		Facing = FRotator(0.0f, Rack->GetActorRotation().Yaw, 0.0f);
		StepOut = Rack->GetActorForwardVector();
	}
	const FVector Floor = Stowaway->GetActorLocation() - FVector(0.0f, 0.0f, Stowaway->GetSimpleCollisionHalfHeight());
	Stowaway->StowawayReveal(FTransform(Facing, Floor), TicketRackRunDelay, TEXT("Hey! That's MINE!"), StepOut);
}

void UTicketCheckComponent::PunchTicket(APassengerCharacter* Passenger, APlayerController* By)
{
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (!HasServerAuthority() || !Manifest || !IsValid(Passenger) || Passenger->GetNetState().bVerified || Passenger->GetNetState().bStowaway)
	{
		return;
	}
	if (Manifest->SetPassengerVerified(Passenger, By))
	{
		UE_LOG(LogPassengers, Log, TEXT("[Tickets] %s's ticket punched by %s (%d/%d)."), *Passenger->GetNetState().DisplayName,
			(By && By->PlayerState) ? *By->PlayerState->GetPlayerName() : TEXT("debug"), Manifest->GetManifest().CountVerified(),
			Manifest->GetManifest().Entries.Num());
	}
}

void UTicketCheckComponent::HandlePhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	// The docking clamp ends Arrival: depot security walks the ship
	const uint8 Arrival = static_cast<uint8>(EMissionPhase::Arrival);
	if (!bFinedThisRun && OldPhase != EMissionPhase::None && static_cast<uint8>(OldPhase) <= Arrival && static_cast<uint8>(NewPhase) > Arrival)
	{
		FineMissedStowaways();
	}
}

void UTicketCheckComponent::FineMissedStowaways()
{
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!HasServerAuthority() || !Manifest || !Director)
	{
		return;
	}
	bFinedThisRun = true;
	const int32 Fine = Manifest->GetTuning().MissedStowawayFine;
	const TArray<TObjectPtr<APassengerCharacter>> Stowaways = Manifest->GetStowawayPawns();
	for (APassengerCharacter* Stowaway : Stowaways)
	{
		if (!IsValid(Stowaway) || !TTMTicketCheckLocal::TicketIsStowawayLoose(Stowaway->GetNetState()))
		{
			continue;
		}
		// [Claude, 25 Dec 2026] Jettisoned (it left the ship: the bounty) or outside the ship now: security cannot find it
		// aboard, so no fine (one outcome, never both)
		const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Stowaway);
		if (Manifest->IsStowawayJettisoned(Stowaway) || (Outside && Outside->IsOutside()))
		{
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] Depot security skips %s: %s."), *Stowaway->GetNetState().DisplayName,
				Manifest->IsStowawayJettisoned(Stowaway) ? TEXT("jettisoned (the bounty stands)") : TEXT("outside the ship"));
			continue;
		}
		const FPassengerNetState& State = Stowaway->GetNetState();
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] Depot security found %s (%s, %s): fine %d."), *State.DisplayName,
			*GetStowawayStateName(State.StowawayState), *GetStowawaySpotName(State.StowawaySpot), Fine);
		// Marked first (the ledger line can refresh the results at once)
		Manifest->MarkStowawayFined(Stowaway);
		if (Fine > 0)
		{
			Director->RecordFee(EMissionPhase::Arrival, MissedStowawayReason, Fine, EMissionFeeCategory::Passengers);
		}
		if (State.StowawaySpot == EStowawaySpot::Toilet && State.StowawayState == EStowawayState::Hidden)
		{
			AToiletCubicle* Cubicle = FindCubicle();
			if (Cubicle && Cubicle->GetOccupant() == Stowaway)
			{
				Cubicle->SetOccupant(nullptr);
			}
		}
		// Depot security walks it off the ship: parked well below it (hidden, no collision), so nothing aboard counts it
		// any more (the hold's room check saw an unsuited person in the hold)
		Stowaway->RemoveFromPlay();
		Stowaway->SetActorLocation(Stowaway->GetActorLocation() - FVector(0.0f, 0.0f, TTMTicketCheckLocal::TicketFinedParkDropCm), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Debug (server)

void UTicketCheckComponent::RunDebugCommand(const FString& Command, const FString& Args, APlayerController* By, TArray<FString>& OutLines)
{
	UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	if (!HasServerAuthority() || !Manifest)
	{
		OutLines.Add(TEXT("[Tickets] No passenger manifest (server only)."));
		return;
	}
	const FPassengerManifestState& State = Manifest->GetManifest();

	if (Command.Equals(TEXT("StowawaySpawn"), ESearchCase::IgnoreCase))
	{
		if (State.Entries.Num() == 0)
		{
			OutLines.Add(TEXT("[Stowaway] Start a passenger or mixed run first."));
			return;
		}
		const FString Arg = Args.TrimStartAndEnd();
		EStowawaySpot Spot = FMath::RandBool() ? EStowawaySpot::Toilet : EStowawaySpot::Rack;
		if (Arg.Equals(TEXT("Toilet"), ESearchCase::IgnoreCase))
		{
			Spot = EStowawaySpot::Toilet;
		}
		else if (Arg.Equals(TEXT("Rack"), ESearchCase::IgnoreCase))
		{
			Spot = EStowawaySpot::Rack;
		}
		else if (!Arg.IsEmpty())
		{
			OutLines.Add(TEXT("[Stowaway] StowawaySpawn [Toilet|Rack]"));
			return;
		}
		FString Why;
		if (APassengerCharacter* Stowaway = SpawnStowawayAt(Spot, Why))
		{
			OutLines.Add(FString::Printf(TEXT("[Stowaway] %s hidden in the %s."), *Stowaway->GetNetState().DisplayName,
				Spot == EStowawaySpot::Toilet ? TEXT("toilet") : TEXT("luggage rack")));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("[Stowaway] Not spawned: %s."), *Why));
		}
		return;
	}

	if (Command.Equals(TEXT("StowawayReveal"), ESearchCase::IgnoreCase))
	{
		int32 Revealed = 0;
		const TArray<TObjectPtr<APassengerCharacter>> Stowaways = Manifest->GetStowawayPawns();
		for (APassengerCharacter* Stowaway : Stowaways)
		{
			if (IsValid(Stowaway) && Stowaway->IsStowawayHidden() && !Stowaway->GetNetState().bRemoved)
			{
				RevealStowaway(Stowaway, By, TEXT("debug"));
				++Revealed;
			}
		}
		OutLines.Add(Revealed > 0 ? FString::Printf(TEXT("[Stowaway] Revealed %d."), Revealed) : FString(TEXT("[Stowaway] Nobody is hiding.")));
		return;
	}

	if (Command.Equals(TEXT("StowawayTire"), ESearchCase::IgnoreCase))
	{
		for (APassengerCharacter* Stowaway : Manifest->GetStowawayPawns())
		{
			if (IsValid(Stowaway) && Stowaway->GetNetState().StowawayState == EStowawayState::Bolting)
			{
				Stowaway->StowawayDebugTire();
				OutLines.Add(FString::Printf(TEXT("[Stowaway] %s is tired (Grab to take its hand)."), *Stowaway->GetNetState().DisplayName));
			}
		}
		if (OutLines.Num() == 0)
		{
			OutLines.Add(TEXT("[Stowaway] Nobody is running."));
		}
		return;
	}

	if (Command.Equals(TEXT("PaxVerify"), ESearchCase::IgnoreCase))
	{
		const FString Arg = Args.TrimStartAndEnd();
		if (Arg.IsEmpty())
		{
			OutLines.Add(TEXT("[Tickets] PaxVerify <Id|All>"));
			return;
		}
		TArray<APassengerCharacter*> ToPunch;
		for (const FPassengerManifestEntry& Entry : State.Entries)
		{
			APassengerCharacter* Passenger = Entry.Passenger;
			if (!Passenger || Passenger->GetNetState().bVerified || Passenger->GetNetState().bRemoved)
			{
				continue;
			}
			if (Arg.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Entry.PassengerId.ToString().Equals(Arg, ESearchCase::IgnoreCase)
				|| Entry.ShortName.Equals(Arg, ESearchCase::IgnoreCase))
			{
				ToPunch.Add(Passenger);
			}
		}
		// Punched after the scan: each punch rebuilds the manifest entries
		for (APassengerCharacter* Passenger : ToPunch)
		{
			PunchTicket(Passenger, By);
		}
		OutLines.Add(FString::Printf(TEXT("[Tickets] Punched %d; %d/%d verified."), ToPunch.Num(), Manifest->GetManifest().CountVerified(),
			Manifest->GetManifest().Entries.Num()));
		return;
	}

	// Stage 9: OfferRoll <Buy|Refuse>: the next walk-up ticket offer's hidden roll
	if (Command.Equals(TEXT("OfferRoll"), ESearchCase::IgnoreCase))
	{
		const FString Arg = Args.TrimStartAndEnd();
		if (!Arg.Equals(TEXT("Buy"), ESearchCase::IgnoreCase) && !Arg.Equals(TEXT("Refuse"), ESearchCase::IgnoreCase))
		{
			OutLines.Add(TEXT("[Stowaway] OfferRoll <Buy|Refuse>"));
			return;
		}
		const bool bBuy = Arg.Equals(TEXT("Buy"), ESearchCase::IgnoreCase);
		Manifest->ServerForceNextOfferRoll(bBuy);
		OutLines.Add(FString::Printf(TEXT("[Stowaway] The next walk-up ticket offer will %s."), bBuy ? TEXT("be bought") : TEXT("be refused")));
		return;
	}

	if (Command.Equals(TEXT("TicketStatus"), ESearchCase::IgnoreCase))
	{
		FLinearColor Color;
		const FString Line = BuildDebugLine(this, Color);
		OutLines.Add(Line.IsEmpty() ? FString(TEXT("[Tickets] No passengers this run.")) : Line);
		for (const FPassengerManifestEntry& Entry : State.Entries)
		{
			OutLines.Add(FString::Printf(TEXT("  %s %s seat %s: %s"), *Entry.PassengerId.ToString(), *Entry.ShortName, *Entry.SeatId.ToString(),
				Entry.bVerified ? *FString::Printf(TEXT("punched by %s"), *Entry.VerifiedByName) : TEXT("not punched")));
		}
		for (const FStowawayManifestEntry& Entry : State.Stowaways)
		{
			// Hidden: where it hides. Found: where it is now (its seat once caught and seated), and where it was found
			const APassengerSeat* Seat = Entry.Passenger ? Entry.Passenger->GetNetState().Seat.Get() : nullptr;
			FString Where;
			if (Entry.State == EStowawayState::Hidden)
			{
				Where = FString::Printf(TEXT("hidden in the %s"), *GetStowawaySpotName(Entry.Spot));
			}
			else if (Seat)
			{
				Where = FString::Printf(TEXT("%s in %s (found in the %s)"), *GetStowawayStateName(Entry.State), *Seat->GetSeatId().ToString(),
					*GetStowawaySpotName(Entry.Spot));
			}
			else
			{
				Where = FString::Printf(TEXT("%s (found in the %s)"), *GetStowawayStateName(Entry.State), *GetStowawaySpotName(Entry.Spot));
			}
			OutLines.Add(FString::Printf(TEXT("  %s %s: %s, %s%s | offer %s%s"), *Entry.PassengerId.ToString(), *Entry.DisplayName,
				Entry.Offer == EStowawayOffer::Bought ? TEXT("bought a walk-up ticket (on the passenger list)") : *Where,
				Entry.bInside ? TEXT("inside") : TEXT("not inside"), Entry.bFined ? TEXT(", fined") : TEXT(""), *GetStowawayOfferName(Entry.Offer),
				Entry.bJettisoned ? *FString::Printf(TEXT(" | jettisoned, bounty %d"), Entry.Bounty) : TEXT("")));
		}
		return;
	}

	OutLines.Add(FString::Printf(TEXT("[Tickets] Unknown command %s."), *Command));
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: names and the debug line

FString UTicketCheckComponent::GetStowawayStateName(EStowawayState State)
{
	switch (State)
	{
	case EStowawayState::Hidden:	return TEXT("hidden");
	case EStowawayState::Bolting:	return TEXT("bolting");
	case EStowawayState::Tired:		return TEXT("tired");
	case EStowawayState::Caught:	return TEXT("caught");
	case EStowawayState::Seated:	return TEXT("seated");
	default:						return TEXT("none");
	}
}

FString UTicketCheckComponent::GetStowawayOfferName(EStowawayOffer Offer)
{
	switch (Offer)
	{
	case EStowawayOffer::Thinking:	return TEXT("thinking");
	case EStowawayOffer::Bought:	return TEXT("bought");
	case EStowawayOffer::Refused:	return TEXT("refused");
	default:						return TEXT("no offer");
	}
}

FString UTicketCheckComponent::GetStowawaySpotName(EStowawaySpot Spot)
{
	switch (Spot)
	{
	case EStowawaySpot::Toilet:	return TEXT("Toilet");
	case EStowawaySpot::Rack:	return TEXT("Rack");
	default:					return TEXT("-");
	}
}

FString UTicketCheckComponent::BuildDebugLine(const UObject* WorldContextObject, FLinearColor& OutColor)
{
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(WorldContextObject);
	if (!Manifest || Manifest->GetManifest().Entries.Num() == 0)
	{
		return FString();
	}
	const FPassengerManifestState& State = Manifest->GetManifest();
	const int32 Verified = State.CountVerified();
	FString Line = FString::Printf(TEXT("Tickets %d/%d verified | souls %d | stowaway: "), Verified, State.Entries.Num(), State.SoulsAboard);
	if (State.Stowaways.Num() == 0)
	{
		Line += TEXT("none");
	}
	for (int32 Index = 0; Index < State.Stowaways.Num(); ++Index)
	{
		const FStowawayManifestEntry& Entry = State.Stowaways[Index];
		Line += FString::Printf(TEXT("%s%s (%s%s%s)"), Index > 0 ? TEXT(", ") : TEXT(""), *GetStowawaySpotName(Entry.Spot),
			Entry.Offer == EStowawayOffer::Bought ? TEXT("bought a ticket") : *GetStowawayStateName(Entry.State), Entry.bFined ? TEXT(", fined") : TEXT(""),
			(Entry.Offer == EStowawayOffer::Thinking || Entry.Offer == EStowawayOffer::Refused)
				? *FString::Printf(TEXT(", %s"), *GetStowawayOfferName(Entry.Offer)) : TEXT(""));
	}
	// The boarding line's "unknown bag" stays on in flight (the suitcase with legs is not on the bag manifest)
	int32 UnknownBags = 0;
	for (const FStowawayManifestEntry& Entry : State.Stowaways)
	{
		UnknownBags += (Entry.Spot == EStowawaySpot::Rack && Entry.State == EStowawayState::Hidden) ? 1 : 0;
	}
	if (UnknownBags > 0)
	{
		Line += FString::Printf(TEXT(" | %d unknown bag%s"), UnknownBags, UnknownBags == 1 ? TEXT("") : TEXT("s"));
	}
	const bool bLoose = State.Stowaways.ContainsByPredicate([](const FStowawayManifestEntry& Entry)
	{
		return !Entry.bFined && (Entry.State == EStowawayState::Bolting || Entry.State == EStowawayState::Tired);
	});
	OutColor = bLoose ? FLinearColor(1.0f, 0.55f, 0.2f) : (Verified >= State.Entries.Num() ? FLinearColor(0.4f, 0.9f, 0.5f) : FLinearColor::White);
	return Line;
}

// ---------------------------------------------------------------------------------------------------------------
// Local: the pass card

void UTicketCheckComponent::ShowPassCard(const APassengerCharacter* Passenger, const APlayerController* LocalPC)
{
	if (!Passenger || !GetWorld())
	{
		return;
	}
	const FPassengerNetState& State = Passenger->GetNetState();
	PassCard.Name = State.DisplayName.ToUpper();
	const UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
	PassCard.Destination = Arrival ? Arrival->GetDestinationName().ToUpper() : FString();
	PassCard.Seat = State.AssignedSeat.IsNone() ? FString(TEXT("--")) : State.AssignedSeat.ToString();
	PassCard.StartTime = GetWorld()->GetTimeSeconds();
	PassCard.bPunchSoundPlayed = false;

	// The doodle by the passenger's hat
	const FString HatName = State.Hat.IsNull() ? FString() : State.Hat.ToSoftObjectPath().GetAssetName();
	const TCHAR* Doodle = TEXT("T_Pass_Doodle_Fedora");
	if (HatName.Contains(TEXT("Pillbox")))
	{
		Doodle = TEXT("T_Pass_Doodle_Pillbox");
	}
	else if (HatName.Contains(TEXT("SunHat")))
	{
		Doodle = TEXT("T_Pass_Doodle_SunHat");
	}
	else if (HatName.Contains(TEXT("Bowler")))
	{
		Doodle = TEXT("T_Pass_Doodle_Bowler");
	}
	PassDoodle = TTMEva::LoadEvaIcon(Doodle);
}

void UTicketCheckComponent::PlayRemotePunchSound(const APassengerCharacter* Passenger, const APawn* Puncher) const
{
	if (!PunchSound || !Passenger || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const ATicketPunch* Punch = ATicketPunch::GetHeldPunch(Puncher);
	UGameplayStatics::PlaySoundAtLocation(this, PunchSound, Punch ? Punch->GetDieLocation() : Passenger->GetActorLocation());
}

bool UTicketCheckComponent::IsPassCardShowing(const UObject* WorldContextObject)
{
	const UTicketCheckComponent* Self = Get(WorldContextObject);
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(WorldContextObject);
	const double Duration = Manifest ? Manifest->GetTuning().PassCloseUpSeconds : 2.0;
	return Self && World && Self->PassCard.StartTime >= 0.0 && World->GetTimeSeconds() - Self->PassCard.StartTime < Duration;
}

void UTicketCheckComponent::DrawPassCard(UCanvas* Canvas, const UObject* WorldContextObject, float PromptScale)
{
	using namespace TTMTicketCheckLocal;

	UTicketCheckComponent* Self = Get(WorldContextObject);
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!Self || !Canvas || !World || !GEngine || Self->PassCard.StartTime < 0.0)
	{
		return;
	}
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(WorldContextObject);
	const double Duration = FMath::Max(0.5, static_cast<double>(Manifest ? Manifest->GetTuning().PassCloseUpSeconds : 2.0f));
	const double Elapsed = World->GetTimeSeconds() - Self->PassCard.StartTime;
	if (Elapsed < 0.0 || Elapsed >= Duration)
	{
		if (Elapsed >= Duration)
		{
			Self->PassCard.StartTime = -1.0;
		}
		return;
	}

	// The punch click on this machine, 0.35 s in
	const bool bPunched = Elapsed >= TicketCardPunchAt;
	if (bPunched && !Self->PassCard.bPunchSoundPlayed)
	{
		Self->PassCard.bPunchSoundPlayed = true;
		if (Self->PunchSound)
		{
			UGameplayStatics::PlaySound2D(Self, Self->PunchSound);
		}
	}

	// Slide and fade in, the dip at the punch, slide and fade out
	float Slide = 0.0f;
	float Alpha = 1.0f;
	if (Elapsed < TicketCardInSeconds)
	{
		const float T = TicketEaseOut(static_cast<float>(Elapsed / TicketCardInSeconds));
		Slide = TicketCardSlidePx * (1.0f - T);
		Alpha = T;
	}
	else if (Elapsed > Duration - TicketCardOutSeconds)
	{
		const float T = static_cast<float>((Elapsed - (Duration - TicketCardOutSeconds)) / TicketCardOutSeconds);
		Slide = TicketCardSlidePx * T;
		Alpha = 1.0f - T;
	}
	if (Elapsed >= TicketCardPunchAt && Elapsed < TicketCardPunchAt + TicketCardDipSeconds)
	{
		Slide += TicketCardDipPx * FMath::Sin(static_cast<float>((Elapsed - TicketCardPunchAt) / TicketCardDipSeconds) * UE_PI);
	}

	const float Scale = FMath::Max(TicketCardMinScale, PromptScale);
	const FVector2D Size(TicketCardWidth * Scale, TicketCardHeight * Scale);
	const FVector2D TopLeft(Canvas->ClipX * 0.5f - Size.X * 0.5f, Canvas->ClipY * TicketCardBottomFraction - Size.Y + Slide * Scale);
	const FVector2D Centre = TopLeft + Size * 0.5f;
	const auto CardPoint = [&](const FVector2D& CardPx) { return TicketRotate(TopLeft + CardPx * Scale, Centre, TicketCardTiltDeg); };
	const auto CardTile = [&](UTexture2D* Texture, const FVector2D& CardPx, const FVector2D& CardSize, const FLinearColor& Color)
	{
		// The tile's centre goes round the card's centre; the tile then turns about itself by the same angle
		const FVector2D TileCentre = CardPoint(CardPx + CardSize * 0.5f);
		TicketDrawTile(Canvas, Texture, TileCentre - CardSize * Scale * 0.5f, CardSize * Scale, Color, TicketCardTiltDeg);
	};

	UTexture2D* CardTexture = (bPunched && Self->PassPunchedTexture) ? Self->PassPunchedTexture.Get() : Self->PassTexture.Get();
	if (CardTexture)
	{
		CardTile(CardTexture, TicketTextureOffset, TicketTextureSize, FLinearColor(1.0f, 1.0f, 1.0f, Alpha));
	}
	else
	{
		// Stand-in until T_UI_BoardingPass is imported: an Ink-edged cream card with the teal header band
		CardTile(nullptr, FVector2D::ZeroVector, FVector2D(TicketCardWidth, TicketCardHeight), TicketInk.CopyWithNewOpacity(Alpha));
		CardTile(nullptr, FVector2D(2.0f, 2.0f), FVector2D(TicketCardWidth - 4.0f, TicketCardHeight - 4.0f), TicketCream.CopyWithNewOpacity(Alpha));
		CardTile(nullptr, FVector2D(2.0f, 2.0f), FVector2D(TicketCardWidth - 4.0f, 38.0f), TicketTeal.CopyWithNewOpacity(Alpha));
		if (bPunched)
		{
			CardTile(nullptr, TicketTargetAt - FVector2D(11.0f, 11.0f), FVector2D(22.0f, 22.0f), TicketInk.CopyWithNewOpacity(Alpha * 0.8f));
		}
		UFont* Small = GEngine->GetSmallFont();
		TicketDrawText(Canvas, Small, TEXT("GOPHER SPACELINES  -  BOARDING PASS"), CardPoint(FVector2D(16.0f, 21.0f)), 14.0f, 10.0f, 330.0f, Scale,
			TicketCream.CopyWithNewOpacity(Alpha), false);
		TicketDrawText(Canvas, Small, TEXT("PASSENGER"), CardPoint(FVector2D(110.0f, 52.0f)), 11.0f, 10.0f, 0.0f, Scale, TicketTeal.CopyWithNewOpacity(Alpha), false);
		TicketDrawText(Canvas, Small, TEXT("TO"), CardPoint(FVector2D(110.0f, 98.0f)), 11.0f, 10.0f, 0.0f, Scale, TicketTeal.CopyWithNewOpacity(Alpha), false);
		TicketDrawText(Canvas, Small, TEXT("SEAT"), CardPoint(FVector2D(415.0f, 50.0f)), 11.0f, 10.0f, 0.0f, Scale, TicketTeal.CopyWithNewOpacity(Alpha), true);
	}
	if (Self->PassDoodle)
	{
		CardTile(Self->PassDoodle, TicketDoodleAt, FVector2D(TicketDoodleSize, TicketDoodleSize), FLinearColor(1.0f, 1.0f, 1.0f, Alpha));
	}

	// The live values
	UFont* Font = GEngine->GetMediumFont();
	UFont* Large = GEngine->GetLargeFont();
	const FLinearColor Ink = TicketInk.CopyWithNewOpacity(Alpha);
	TicketDrawText(Canvas, Font, Self->PassCard.Name, CardPoint(TicketNameAt), TicketNamePx, TicketNameMinPx, TicketValueMaxWidth, Scale, Ink, false);
	TicketDrawText(Canvas, Font, Self->PassCard.Destination, CardPoint(TicketDestinationAt), TicketDestinationPx, TicketNameMinPx,
		TicketValueMaxWidth, Scale, Ink, false);
	TicketDrawText(Canvas, Large ? Large : Font, Self->PassCard.Seat, CardPoint(TicketSeatAt), TicketSeatPx, TicketSeatPx, 0.0f, Scale, Ink, true);

	// The chad falls out of the punched hole, turning, and fades
	if (bPunched && Self->ChadTexture)
	{
		const float T = static_cast<float>((Elapsed - TicketCardPunchAt) / TicketChadFallSeconds);
		if (T < 1.0f)
		{
			const FVector2D Hole = CardPoint(TicketTargetAt) + FVector2D(0.0f, TicketChadFallPx * T * T * Scale);
			const FVector2D ChadSize(TicketChadSizePx * Scale, TicketChadSizePx * Scale);
			TicketDrawTile(Canvas, Self->ChadTexture, Hole - ChadSize * 0.5f, ChadSize, FLinearColor(1.0f, 1.0f, 1.0f, Alpha * (1.0f - T)), 270.0f * T);
		}
	}
}

#undef LOCTEXT_NAMESPACE
