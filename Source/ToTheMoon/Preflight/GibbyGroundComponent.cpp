// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/GibbyGroundComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/LaunchSequenceTypes.h"
#include "Preflight/PreflightTypes.h"
#include "Flight/PilotSeat.h"
#include "Flight/CrewJumpSeat.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Docking/DockingStation.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/ShipPASubsystem.h"
#include "EVA/EvaTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "ToTheMoonGameMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "GibbyGround"

namespace TTMGibbyGroundLocal
{
	FText GibbyGroundSpeakerTower() { return LOCTEXT("SpeakerTower", "GIBBY GROUND (radio)"); }
	FText GibbyGroundSpeakerPA() { return LOCTEXT("SpeakerGibby", "GIBBY (PA)"); }

	/** The stop bar's meshes (E2 art) and the tags that do the same on any actor. */
	const FName GibbyStopBarRedMesh(TEXT("SM_Field_StopBar"));
	const FName GibbyStopBarGreenMesh(TEXT("SM_Field_StopBar_Clear"));
	const FName GibbyStopBarBlinkMesh(TEXT("SM_Field_StopBar_SignLamps"));
	const FName GibbyStopBarRedTag(TEXT("StopBarRed"));
	const FName GibbyStopBarGreenTag(TEXT("StopBarGreen"));
	const FName GibbyStopBarBlinkTag(TEXT("StopBarBlink"));

	/** Server poll period (the stray hold, a late nav bind). */
	constexpr float GibbyPollSeconds = 0.5f;

	/** Without a stop bar, look again at most this often (a gray-box field spawned later). */
	constexpr double GibbyRegatherSeconds = 5.0;

	/** Queued PA lines on one machine show this far apart (the PA shows one subtitle at a time; its dedup window is 3 s). */
	constexpr float GibbyPAQueueGapSeconds = 3.2f;
}

UGibbyGroundComponent::UGibbyGroundComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UGibbyGroundComponent* UGibbyGroundComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UGibbyGroundComponent>() : nullptr;
}

void UGibbyGroundComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UGibbyGroundComponent, NetState);
}

bool UGibbyGroundComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void UGibbyGroundComponent::BeginPlay()
{
	Super::BeginPlay();

	// What already happened before this machine joined is old news (Docs/Gotchas.md, one-shot sounds). The server takes
	// its baseline now; a client at its first update (OnRep, which bServerLive guarantees), or now if that already came.
	if (HasServerAuthority())
	{
		NetState.bServerLive = true;
	}
	if (HasServerAuthority() || NetState.bServerLive)
	{
		ShownPASeq = NetState.PASeq;
		bPABaselineTaken = true;
	}

	UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer)
	{
		GatherStopBar();
		ApplyStopBar();
		World->GetTimerManager().SetTimer(BlinkTimerHandle, this, &UGibbyGroundComponent::ApplyStopBar,
			FMath::Max(0.05f, SignLampBlinkSeconds * 0.5f), true);
	}

	if (!HasServerAuthority() || !World)
	{
		return;
	}

	if (UMissionDirectorComponent* Director = GetOwner()->FindComponentByClass<UMissionDirectorComponent>())
	{
		Director->OnMissionStarted.AddDynamic(this, &UGibbyGroundComponent::HandleMissionStarted);
	}
	World->GetTimerManager().SetTimer(PollTimerHandle, this, &UGibbyGroundComponent::ServerPoll, TTMGibbyGroundLocal::GibbyPollSeconds, true);
	ServerPoll();
}

void UGibbyGroundComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ClearanceTimerHandle);
		World->GetTimerManager().ClearTimer(PollTimerHandle);
		World->GetTimerManager().ClearTimer(BlinkTimerHandle);
		World->GetTimerManager().ClearTimer(PAQueueTimerHandle);
	}
	if (AActor* Owner = GetOwner())
	{
		if (UMissionDirectorComponent* Director = Owner->FindComponentByClass<UMissionDirectorComponent>())
		{
			Director->OnMissionStarted.RemoveDynamic(this, &UGibbyGroundComponent::HandleMissionStarted);
		}
		if (bTaxiEventBound)
		{
			if (UShipNavComponent* Nav = Owner->FindComponentByClass<UShipNavComponent>())
			{
				Nav->OnTaxiEvent.RemoveDynamic(this, &UGibbyGroundComponent::HandleTaxiEvent);
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Server

void UGibbyGroundComponent::HandleMissionStarted(EMissionRunType RunType)
{
	ServerResetRun();
}

void UGibbyGroundComponent::ServerResetRun()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ClearanceTimerHandle);
	}
	// The PA ring and its sequence carry on (a reset would read as new lines on a client)
	NetState.bCleared = false;
	NetState.bIncursion = false;
	bMowedCharged = false;
	LastStrayPATime = -1000.0;
	LastStallPATime = -1000.0;
	PostsCharged = 0;
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	LastStrayHoldCount = Nav ? Nav->GetTaxiStats().StrayHoldCount : 0;
	MarkChanged();
}

void UGibbyGroundComponent::ServerPoll()
{
	UShipNavComponent* Nav = GetOwner() ? GetOwner()->FindComponentByClass<UShipNavComponent>() : nullptr;
	if (!Nav)
	{
		return;
	}
	if (!bTaxiEventBound)
	{
		Nav->OnTaxiEvent.AddDynamic(this, &UGibbyGroundComponent::HandleTaxiEvent);
		bTaxiEventBound = true;
		LastStrayHoldCount = Nav->GetTaxiStats().StrayHoldCount;
	}

	// The stray hold (the nav stopped her far off the line with nobody steering): Gibby tells the whole crew why
	const int32 StrayCount = Nav->GetTaxiStats().StrayHoldCount;
	if (StrayCount < LastStrayHoldCount)
	{
		LastStrayHoldCount = StrayCount;	// the nav reset its stats (a new taxi)
	}
	else if (StrayCount > LastStrayHoldCount)
	{
		LastStrayHoldCount = StrayCount;
		const UWorld* PollWorld = GetWorld();
		const double PollNow = PollWorld ? PollWorld->GetTimeSeconds() : 0.0;
		if (Nav->IsTaxiing() && PollNow - LastStrayPATime >= StrayHoldPACooldownSeconds)
		{
			LastStrayPATime = PollNow;
			UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: the stray hold stopped her off the taxiway (PA)."));
			PlayPA(EGibbyGroundPA::StrayHold);
		}
	}

	// The nav's own clearance (its backstop forces AUTO and clears her after a long wait): the bar goes green and Gibby
	// Ground catches up on the PA. A new taxi resets the nav's clearance: the bar goes red again.
	if (Nav->IsTaxiing() && Nav->HasTakeoffClearance() != NetState.bCleared)
	{
		NetState.bCleared = Nav->HasTakeoffClearance();
		if (NetState.bCleared)
		{
			if (UWorld* ClearWorld = GetWorld())
			{
				ClearWorld->GetTimerManager().ClearTimer(ClearanceTimerHandle);
			}
			UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: the nav cleared the takeoff itself (backstop): the bar goes green."));
			PlayPA(EGibbyGroundPA::ClearanceBackstop);
		}
		else
		{
			MarkChanged();
		}
	}

	// Back at the gate (a debug jump back): the bar is red again
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	if (NetState.bCleared && Launch && !Launch->HasLiftedOff())
	{
		NetState.bCleared = false;
		MarkChanged();
	}
}

void UGibbyGroundComponent::HandleTaxiEvent(ETaxiEvent Event, int32 Index)
{
	if (!HasServerAuthority())
	{
		return;
	}
	UWorld* World = GetWorld();
	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	const FPreflightConsequenceFees Fees = [this]()
	{
		const UWorld* FeeWorld = GetWorld();
		const AToTheMoonGameMode* GameMode = FeeWorld ? FeeWorld->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
		const UMissionTemplate* Template = (GameMode && Director) ? GameMode->FindMissionTemplate(Director->GetPhaseState().RunType) : nullptr;
		return Template ? Template->ConsequenceFees : FPreflightConsequenceFees();
	}();

	switch (Event)
	{
	case ETaxiEvent::StoppedAtHoldShort:
	{
		if (NetState.bCleared || (Nav && Nav->HasTakeoffClearance()) || !World || World->GetTimerManager().IsTimerActive(ClearanceTimerHandle))
		{
			break;
		}
		const float Delay = FMath::FRandRange(FMath::Min(ClearanceDelayMinSeconds, ClearanceDelayMaxSeconds),
			FMath::Max(ClearanceDelayMinSeconds, ClearanceDelayMaxSeconds));
		World->GetTimerManager().SetTimer(ClearanceTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			GiveClearance(TEXT("the clearance timer"));
		}), FMath::Max(0.01f, Delay), false);
		UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: holding short; cleared in %.1f s."), Delay);
		break;
	}
	case ETaxiEvent::CrossedHoldShort:
		if (World)
		{
			World->GetTimerManager().ClearTimer(ClearanceTimerHandle);
		}
		if (Index == 0 && !NetState.bIncursion)
		{
			NetState.bIncursion = true;
			UE_LOG(LogPreflight, Warning, TEXT("Gibby Ground: runway incursion (crossed the bar without clearance)."));
			ChargeTaxiFee(LOCTEXT("FeeIncursion", "Runway incursion"), Fees.RunwayIncursionFee);
			PlayPA(EGibbyGroundPA::Incursion);
		}
		else if (Index == 2)
		{
			// AUTO overran the bar (a late takeover that could not stop): no fee, a mild word
			UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: AUTO overran the hold-short bar (no incursion billed)."));
			PlayPA(EGibbyGroundPA::Overrun);
		}
		break;
	case ETaxiEvent::EnteredGrass:
		if (!bMowedCharged)
		{
			bMowedCharged = true;
			UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: a wheel on the grass (Mowed the infield)."));
			ChargeTaxiFee(LOCTEXT("FeeMowed", "Mowed the infield"), Fees.MowedInfieldFee);
			PlayPA(EGibbyGroundPA::Mowed);
		}
		break;
	case ETaxiEvent::RollStarted:
		PlayPA(EGibbyGroundPA::RollStarted);
		break;
	case ETaxiEvent::LiftOff:
		PlayPA(EGibbyGroundPA::LiftOff);
		break;
	case ETaxiEvent::GearUp:
		PlayPA(EGibbyGroundPA::GearUp);
		break;
	case ETaxiEvent::Stall:
		if (Index == 1 && World && World->GetTimeSeconds() - LastStallPATime >= StallPACooldownSeconds)
		{
			LastStallPATime = World->GetTimeSeconds();
			PlayPA(EGibbyGroundPA::Stall);
		}
		break;
	case ETaxiEvent::HitEdgePost:
		UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: edge post %d knocked over (%d charged so far, cap %d)."), Index + 1, PostsCharged, Fees.RunwayFurnitureMaxPosts);
		if (PostsCharged < Fees.RunwayFurnitureMaxPosts)
		{
			++PostsCharged;
			ChargeTaxiFee(FText::Format(LOCTEXT("FeeFurniture", "Runway furniture: edge post {0}"), FText::AsNumber(Index + 1)), Fees.RunwayFurnitureFeePerPost);
		}
		PlayPA(EGibbyGroundPA::Furniture);
		break;
	default:
		break;
	}
}

void UGibbyGroundComponent::GiveClearance(const TCHAR* Why)
{
	UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (NetState.bCleared || !Nav || !Nav->IsTaxiing() || NetState.bIncursion)
	{
		return;
	}
	Nav->SetTakeoffClearance(true);
	NetState.bCleared = true;
	UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: cleared for takeoff (%s)."), Why);
	PlayPA(EGibbyGroundPA::Clearance);
}

bool UGibbyGroundComponent::DebugClearNow(FString& OutMessage)
{
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!HasServerAuthority() || !Nav || !Nav->IsTaxiing())
	{
		OutMessage = TEXT("refused: no taxi on the server");
		return false;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ClearanceTimerHandle);
	}
	GiveClearance(TEXT("debug"));
	OutMessage = NetState.bCleared ? FString(TEXT("cleared for takeoff")) : FString(TEXT("not cleared (an incursion already happened)"));
	return NetState.bCleared;
}

void UGibbyGroundComponent::ChargeTaxiFee(const FText& Reason, int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		// The taxi's fees are the crew's mistakes on the way to the runway: under "Checklist consequences" with the launch's
		// own (Other logs a missing-category warning)
		Director->RecordFee(EMissionPhase::Launch, Reason, Amount, EMissionFeeCategory::Consequences);
	}
}

void UGibbyGroundComponent::PlayPA(EGibbyGroundPA Line)
{
	NetState.PASeq = static_cast<uint8>(NetState.PASeq == 255 ? 1 : NetState.PASeq + 1);
	NetState.RecentPA[NetState.PASeq % GibbyGroundPARingSize] = Line;
	MarkChanged();
}

void UGibbyGroundComponent::MarkChanged()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	// The host never gets OnRep
	PlayCues();
}

void UGibbyGroundComponent::GetDebugStatusLines(TArray<FString>& OutLines) const
{
	OutLines.Add(FString::Printf(TEXT("Gibby Ground: %s%s | stop bar %s | %d stop bar mesh(es)"),
		NetState.bCleared ? TEXT("CLEARED") : TEXT("not cleared"), NetState.bIncursion ? TEXT(" | INCURSION") : TEXT(""),
		NetState.bCleared ? TEXT("green") : TEXT("red"), StopBarRed.Num() + StopBarGreen.Num() + StopBarBlink.Num()));
	if (HasServerAuthority())
	{
		const UWorld* World = GetWorld();
		const float Left = (World && World->GetTimerManager().IsTimerActive(ClearanceTimerHandle))
			? World->GetTimerManager().GetTimerRemaining(ClearanceTimerHandle) : -1.0f;
		OutLines.Add(FString::Printf(TEXT("  Server: clearance %s | mowed %s | posts charged %d"),
			Left >= 0.0f ? *FString::Printf(TEXT("in %.1f s"), Left) : TEXT("not pending"), bMowedCharged ? TEXT("yes") : TEXT("no"), PostsCharged));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Every machine: PA and the stop bar

void UGibbyGroundComponent::OnRep_NetState()
{
	// A joiner's first update: everything in it is old news
	if (!bPABaselineTaken)
	{
		bPABaselineTaken = true;
		ShownPASeq = NetState.PASeq;
	}
	PlayCues();
}

bool UGibbyGroundComponent::CanHearCockpitRadio() const
{
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (Nav && Nav->GetPilotPawn() == Pawn)
	{
		return true;
	}

	// The flight deck only: the pilot's and copilot's seats. The docking station, the crew jump seats in the hold and the
	// pillbox's gunner seat are APilotSeats too, so they are skipped (by class, so a Blueprint pilot seat still counts)
	bool bAnySeat = false;
	for (TActorIterator<APilotSeat> It(World); It; ++It)
	{
		if (It->IsA<ADockingStation>() || It->IsA<ACrewJumpSeat>() || It->IsA<APillboxGunnerSeat>())
		{
			continue;
		}
		bAnySeat = true;
		if (FVector::Dist(It->GetActorLocation(), Pawn->GetActorLocation()) <= CockpitRadioRadiusCm)
		{
			return true;
		}
	}
	// No flight deck in the level: everyone hears it
	return !bAnySeat;
}

void UGibbyGroundComponent::PlayCues()
{
	ApplyStopBar();

	if (!bPABaselineTaken || NetState.PASeq == ShownPASeq)
	{
		return;
	}

	// Every line since the last one this machine played, oldest first (at most the ring's worth; the sequence skips 0)
	TArray<uint8> Missed;
	uint8 Seq = ShownPASeq;
	while (Seq != NetState.PASeq && Missed.Num() < 255)
	{
		Seq = static_cast<uint8>(Seq == 255 ? 1 : Seq + 1);
		Missed.Add(Seq);
	}
	ShownPASeq = NetState.PASeq;
	const int32 First = FMath::Max(0, Missed.Num() - GibbyGroundPARingSize);

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (int32 Index = First; Index < Missed.Num(); ++Index)
	{
		const EGibbyGroundPA Line = NetState.RecentPA[Missed[Index] % GibbyGroundPARingSize];
		if (Line != EGibbyGroundPA::None)
		{
			QueuedPA.Add(Line);
		}
	}
	if (!World->GetTimerManager().IsTimerActive(PAQueueTimerHandle))
	{
		PlayNextQueuedLine();
	}
}

void UGibbyGroundComponent::PlayNextQueuedLine()
{
	if (QueuedPA.Num() == 0)
	{
		return;
	}
	const EGibbyGroundPA Line = QueuedPA[0];
	QueuedPA.RemoveAt(0);
	PlayOneLine(Line);
	if (QueuedPA.Num() > 0)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(PAQueueTimerHandle, this, &UGibbyGroundComponent::PlayNextQueuedLine,
				TTMGibbyGroundLocal::GibbyPAQueueGapSeconds, false);
		}
	}
}

void UGibbyGroundComponent::PlayOneLine(EGibbyGroundPA LineId)
{
	UShipPASubsystem* PA = UShipPASubsystem::Get(this);
	if (!PA)
	{
		return;
	}

	using namespace TTMGibbyGroundLocal;
	FText Speaker = GibbyGroundSpeakerTower();
	FText Line;
	switch (LineId)
	{
	case EGibbyGroundPA::Clearance:
		// The cockpit radio: the people up front hear it (the copilot's "Cleared! Go go go")
		if (!CanHearCockpitRadio())
		{
			return;
		}
		Line = LOCTEXT("PAClearance", "Gopher shuttle, Gibby Ground. Runway two-seven, cleared for takeoff. Don't dawdle!");
		break;
	case EGibbyGroundPA::Incursion:
		Line = LOCTEXT("PAIncursion", "Gopher shuttle! Red bar means STOP! That's a runway incursion, and the bill is in the mail.");
		break;
	case EGibbyGroundPA::Mowed:
		Line = LOCTEXT("PAMowed", "Gopher shuttle, Gibby Ground. That's the infield, folks. Thanks for the mowing; we'll send you the bill.");
		break;
	case EGibbyGroundPA::Furniture:
		Line = LOCTEXT("PAFurniture", "Gibby Ground here. You just flattened an edge post. Those come out of your pay, pal.");
		break;
	case EGibbyGroundPA::StrayHold:
		Speaker = GibbyGroundSpeakerPA();
		Line = LOCTEXT("PAStrayHold", "Folks, we've wandered off the taxiway, so we're stopping right here until somebody steers us back. Thank you for your patience!");
		break;
	case EGibbyGroundPA::RollStarted:
		Line = LOCTEXT("PARollStarted", "Gopher shuttle, Gibby Ground. Rolling! Have a lovely flight, and do write.");
		break;
	case EGibbyGroundPA::LiftOff:
		Speaker = GibbyGroundSpeakerPA();
		Line = LOCTEXT("PALiftOff", "And we're airborne! Gopher Spacelines thanks you for not screaming. Yet.");
		break;
	case EGibbyGroundPA::GearUp:
		Speaker = GibbyGroundSpeakerPA();
		Line = LOCTEXT("PAGearUp", "That clunk was the landing gear going up. Perfectly normal. Probably.");
		break;
	case EGibbyGroundPA::Stall:
		// The stall horn on the flight deck: the people up front hear it
		if (!CanHearCockpitRadio())
		{
			return;
		}
		Speaker = LOCTEXT("SpeakerStall", "STALL WARNING");
		Line = LOCTEXT("PAStall", "STALL! STALL! Nose down into the green band!");
		break;
	case EGibbyGroundPA::Overrun:
		Line = LOCTEXT("PAOverrun", "Gopher shuttle, Gibby Ground. Bit of a skid past the bar there. We'll let that one slide.");
		break;
	case EGibbyGroundPA::ClearanceBackstop:
		// The whole crew: they have waited long enough
		Line = LOCTEXT("PAClearanceBackstop", "Gopher shuttle, Gibby Ground. Oh, go on then: cleared for takeoff. Off you pop!");
		break;
	default:
		return;
	}
	PA->Announce(Speaker, Line, TTMEva::LoadEvaSfx(TEXT("SFX_PAChime")), PASeconds);
}

void UGibbyGroundComponent::GatherStopBar()
{
	using namespace TTMGibbyGroundLocal;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	StopBarRed.Reset();
	StopBarGreen.Reset();
	StopBarBlink.Reset();

	TArray<UStaticMeshComponent*> Meshes;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		const bool bTagRed = Actor->ActorHasTag(GibbyStopBarRedTag);
		const bool bTagGreen = Actor->ActorHasTag(GibbyStopBarGreenTag);
		const bool bTagBlink = Actor->ActorHasTag(GibbyStopBarBlinkTag);
		Meshes.Reset();
		Actor->GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			const FName MeshName = (Mesh && Mesh->GetStaticMesh()) ? Mesh->GetStaticMesh()->GetFName() : NAME_None;
			if (bTagRed || MeshName == GibbyStopBarRedMesh)
			{
				StopBarRed.Add(Mesh);
			}
			else if (bTagGreen || MeshName == GibbyStopBarGreenMesh)
			{
				StopBarGreen.Add(Mesh);
			}
			else if (bTagBlink || MeshName == GibbyStopBarBlinkMesh)
			{
				StopBarBlink.Add(Mesh);
			}
		}
	}
	bStopBarGathered = true;
	UE_LOG(LogPreflight, Log, TEXT("Gibby Ground: stop bar %d red, %d green, %d blinking mesh(es)."), StopBarRed.Num(), StopBarGreen.Num(), StopBarBlink.Num());
}

void UGibbyGroundComponent::ApplyStopBar()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// A gray-box field can be spawned after BeginPlay: look again now and then while there is none
	const double Now = World->GetTimeSeconds();
	if (!bStopBarGathered || (StopBarRed.Num() + StopBarGreen.Num() + StopBarBlink.Num() == 0 && Now - LastStopBarGatherTime >= TTMGibbyGroundLocal::GibbyRegatherSeconds))
	{
		LastStopBarGatherTime = Now;
		GatherStopBar();
	}

	const bool bGreen = NetState.bCleared;
	const float Period = FMath::Max(0.1f, SignLampBlinkSeconds);
	const bool bBlinkOn = !bGreen && FMath::Fmod(Now, static_cast<double>(Period)) < Period * 0.5;
	for (const TWeakObjectPtr<UStaticMeshComponent>& Mesh : StopBarRed)
	{
		if (Mesh.IsValid() && Mesh->IsVisible() == bGreen)
		{
			Mesh->SetVisibility(!bGreen);
		}
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Mesh : StopBarGreen)
	{
		if (Mesh.IsValid() && Mesh->IsVisible() != bGreen)
		{
			Mesh->SetVisibility(bGreen);
		}
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Mesh : StopBarBlink)
	{
		if (Mesh.IsValid() && Mesh->IsVisible() != bBlinkOn)
		{
			Mesh->SetVisibility(bBlinkOn);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Debug: ttm.GibbyGround (not in Shipping). Runs on the server world from any PIE window.

#if !UE_BUILD_SHIPPING
namespace TTMGibbyGroundLocal
{
	UWorld* GibbyServerWorld(UWorld* Given)
	{
		if (Given && Given->GetNetMode() != NM_Client)
		{
			return Given;
		}
		if (GEngine)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* World = Context.World();
				if (World && World->IsGameWorld() && World->GetNetMode() != NM_Client)
				{
					return World;
				}
			}
		}
		return nullptr;
	}

	void GibbyGroundConsoleCommand(const TArray<FString>& Args, UWorld* GivenWorld)
	{
		UWorld* World = GibbyServerWorld(GivenWorld);
		UGibbyGroundComponent* Ground = World ? UGibbyGroundComponent::Get(World) : nullptr;
		const FString Verb = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("status"));
		TArray<FString> Lines;
		if (!Ground)
		{
			Lines.Add(TEXT("no Gibby Ground on the server game state"));
		}
		else if (Verb == TEXT("clear"))
		{
			FString Message;
			Ground->DebugClearNow(Message);
			Lines.Add(Message);
		}
		else
		{
			Ground->GetDebugStatusLines(Lines);
		}
		for (const FString& Line : Lines)
		{
			UE_LOG(LogPreflight, Display, TEXT("ttm.GibbyGround %s: %s"), *Verb, *Line);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GGibbyGroundCommand(
		TEXT("ttm.GibbyGround"),
		TEXT("Earth launch E3 (server): ttm.GibbyGround [status|clear]. clear = Gibby Ground clears the takeoff now (TaxiClear)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GibbyGroundConsoleCommand));
}
#endif

#undef LOCTEXT_NAMESPACE
