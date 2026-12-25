// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/TieDownPoint.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/UpgradeFit.h"
#include "EVA/EvaTypes.h"
#include "Mission/MissionDirectorComponent.h"
#include "ToTheMoonPlayerController.h"
#include "Physics/CargoCrate.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Repair/ShipRepairComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "TieDownPoint"

namespace TTMTieDownHelpers
{
	/** Speed of the crate's root body (cm/s); 0 if it isn't simulating. */
	float GetTieDownCrateSpeed(const AActor* Crate)
	{
		const UPrimitiveComponent* Body = Crate ? Cast<UPrimitiveComponent>(Crate->GetRootComponent()) : nullptr;
		return (Body && Body->IsSimulatingPhysics()) ? static_cast<float>(Body->GetPhysicsLinearVelocity().Size()) : 0.0f;
	}

	FString GetTieDownCrateLabel(const AActor* Crate)
	{
		const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		return Item ? Item->ManifestId.ToString() : GetNameSafe(Crate);
	}

	/** A crate that counts for the straps item: aboard on the manifest and not taken away. */
	bool IsTieDownEntryAboard(const FCargoManifestEntry& Entry)
	{
		// Bags go in the LUGGAGE rack, not on the straps (a mixed run racks four bags in the same hold: stage 14a)
		if (UCargoManifestComponent::IsLuggageEntry(Entry))
		{
			return false;
		}
		const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		return Entry.bAboard && !Entry.bForfeited && !Entry.bRemoved && Item && !Item->IsRemovedByGroundCrew();
	}

	/** R3: the ripple of puffs down the hold (art brief R3.4): this far apart, at this scale, at most this many. */
	constexpr float TieDownRippleStepSeconds = 0.08f;
	constexpr float TieDownRipplePuffScale = 0.5f;
	constexpr int32 TieDownRippleMaxPuffs = 24;
	/** The lever dip on a Quick-Ratchet strap: this long, this deep (deg, about the rail axis). */
	constexpr float TieDownDipSeconds = 0.25f;
	constexpr float TieDownDipDeg = 18.0f;
	/** Clients check the popped state this often while fitted (s). */
	constexpr float TieDownRatchetRefreshSeconds = 0.2f;

	/** The latch hint asks for a look down below this share of the crate's SetDownMaxSpeedCmS (the hold's own sway and
	 *  the player's step add a little to the drop's closing speed): 0.9 of 350 cm/s is about a 50 cm fall. */
	constexpr float TieDownHintSpeedShare = 0.9f;
	/** The latch hint's down trace looks this far under the held crate's bottom (cm). */
	constexpr float TieDownHintTraceCm = 400.0f;

	/** Tests: the self-latch checks every tick. */
	bool GTieDownLatchEveryTick = false;
	/** Tests: how many times a self-latch ran ACargoCrate::IsRestingOnCargo (its five traces), this process. */
	int32 GTieDownOnCargoChecks = 0;
}

ATieDownPoint::ATieDownPoint()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// The floor ring: a low, wide trace target you look down at
	UseZone->SetBoxExtent(FVector(15.0f, 15.0f, 15.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 15.0f));

	// R3: the Quick-Ratchet head beside the ring (shown from ownership; no collision: crates slide over the rail)
	RatchetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RatchetMesh"));
	RatchetMesh->SetupAttachment(Root);
	RatchetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RatchetMesh->SetGenerateOverlapEvents(false);
	RatchetMesh->SetCanEverAffectNavigation(false);
	RatchetMesh->SetVisibility(false);

	BandRise = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BandRise"));
	BandTop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BandTop"));
	for (UStaticMeshComponent* Band : { BandRise.Get(), BandTop.Get() })
	{
		Band->SetupAttachment(Root);
		Band->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Band->SetGenerateOverlapEvents(false);
		Band->SetCanEverAffectNavigation(false);
		Band->SetCastShadow(false);
		Band->SetVisibility(false);
	}
}

void ATieDownPoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATieDownPoint, StrappedCrate);
}

void ATieDownPoint::BeginPlay()
{
	Super::BeginPlay();

	if (BandRise && StrapBandMesh)
	{
		BandRise->SetStaticMesh(StrapBandMesh);
	}
	if (BandTop && StrapBandMesh)
	{
		BandTop->SetStaticMesh(StrapBandMesh);
	}
	if (RatchetMesh && !RatchetMesh->GetStaticMesh())
	{
		// Missing (not imported yet) = not shown
		RatchetMesh->SetStaticMesh(TTMEva::LoadEvaArt(TEXT("SM_TieDown_QuickRatchet")));
	}
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		UpgradeFitHandle = Fit->OnFitChanged.AddUObject(this, &ATieDownPoint::HandleUpgradeFit);
		bQuickRatchetFitted = Fit->IsFitted(TTMUpgrades::QuickRatchet());
	}
	RefreshRatchet();
	RefreshBand();
}

void ATieDownPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		Fit->OnFitChanged.Remove(UpgradeFitHandle);
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Use

FText ATieDownPoint::GetUsePrompt() const
{
	if (StrappedCrate)
	{
		return FText::Format(LOCTEXT("PromptUnstrap", "Unstrap {0}"), FText::FromString(TTMTieDownHelpers::GetTieDownCrateLabel(StrappedCrate)));
	}
	// R3: the hand prompt with the upgrade ("Hold Use: Quick-Ratchet: strap")
	if (UCompanyComponent::IsOwned(this, TTMUpgrades::QuickRatchet()))
	{
		return LOCTEXT("PromptStrapQuick", "Quick-Ratchet: strap");
	}
	return LOCTEXT("PromptStrap", "Strap crate");
}

FText ATieDownPoint::GetUsePromptFor(const APlayerController* User) const
{
	// F5.7: the popped rail takes the wrench, not a strap
	if (UShipRepairComponent::IsTieDownPopped(this))
	{
		const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		const float Seconds = Repair ? Repair->GetTuning().RailBoltSeconds : 3.0f;
		return FText::Format(LOCTEXT("PromptBoltRail", "Bolt the rail ({0} s)"), FText::AsNumber(FMath::RoundToInt(Seconds)));
	}
	return GetUsePrompt();
}

float ATieDownPoint::GetUseHoldSeconds() const
{
	if (UShipRepairComponent::IsTieDownPopped(this))
	{
		const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		return Repair ? Repair->GetTuning().RailBoltSeconds : 3.0f;
	}
	return StrappedCrate ? GetUnstrapHoldSecondsNow() : GetStrapHoldSecondsNow();
}

float ATieDownPoint::GetUseHoldSecondsFor(const APlayerController* User) const
{
	// R3: a hold keeps the time it started with (a debug ownership change mid-hold never cuts it short)
	if (const float* Locked = LockedHoldSeconds.Find(User))
	{
		return *Locked;
	}
	// The client's own hold: fixed at its first read (the HUD bar reads it from the frame the hold starts)
	const AToTheMoonPlayerController* TTMPC = Cast<AToTheMoonPlayerController>(User);
	if (TTMPC && !HasAuthority() && TTMPC->IsLocalController() && TTMPC->GetLocalUseTarget() == this)
	{
		if (ClientLockedUser.Get() != TTMPC || ClientLockedHoldId != TTMPC->GetLocalUseHoldId() || ClientLockedSeconds < 0.0f)
		{
			ClientLockedUser = TTMPC;
			ClientLockedHoldId = TTMPC->GetLocalUseHoldId();
			ClientLockedSeconds = GetUseHoldSeconds();
		}
		return ClientLockedSeconds;
	}
	return GetUseHoldSeconds();
}

float ATieDownPoint::GetStrapHoldSecondsNow() const
{
	const bool bQuick = UCompanyComponent::IsOwned(this, TTMUpgrades::QuickRatchet());
	return StrapHoldSeconds * (bQuick ? UCompanyComponent::GetUpgradeTuningFor(this).QuickRatchetHoldMultiplier : 1.0f);
}

float ATieDownPoint::GetUnstrapHoldSecondsNow() const
{
	const bool bQuick = UCompanyComponent::IsOwned(this, TTMUpgrades::QuickRatchet());
	return UnstrapHoldSeconds * (bQuick ? UCompanyComponent::GetUpgradeTuningFor(this).QuickRatchetHoldMultiplier : 1.0f);
}

bool ATieDownPoint::GetUseWarningFor(const APlayerController* User, FText& OutWarning) const
{
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (!Repair || !UShipRepairComponent::IsTieDownPopped(this))
	{
		return false;
	}
	// "Needs the wrench", "Move the crate off the rail" (amber, without the notice tag)
	FString Text = Repair->GetRailBoltRefusal(this, User ? User->GetPawn() : nullptr).ToString();
	if (Text.IsEmpty())
	{
		return false;
	}
	Text.RemoveFromStart(TEXT("[Ship] "));
	OutWarning = FText::FromString(Text);
	return true;
}

bool ATieDownPoint::CanContinueUse(const APlayerController* User) const
{
	// The bolt job ends if the wrench is dropped or a crate slides onto the rail
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (Repair && UShipRepairComponent::IsTieDownPopped(this))
	{
		return Repair->GetRailBoltRefusal(this, User ? User->GetPawn() : nullptr).IsEmpty();
	}
	return true;
}

bool ATieDownPoint::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	// One player at a time (the hold time depends on the point's state)
	if (IsPressed())
	{
		OutRefusal = LOCTEXT("RefuseInUse", "[Ship] This point is in use.");
		return false;
	}

	// F5.7: a popped tie-down cannot be strapped; the wrench bolts it back
	if (UShipRepairComponent::IsTieDownPopped(this))
	{
		const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		OutRefusal = Repair ? Repair->GetRailBoltRefusal(this, User ? User->GetPawn() : nullptr) : FText::GetEmpty();
		return Repair && OutRefusal.IsEmpty();
	}

	if (StrappedCrate)
	{
		return true;
	}

	return FindStrapCandidate(OutRefusal) != nullptr;
}

void ATieDownPoint::OnUseStarted(APlayerController* User)
{
	// R3: this hold's time, fixed now (the PC reads GetUseHoldSecondsFor right after this)
	LockedHoldSeconds.Add(User, GetUseHoldSeconds());
	Super::OnUseStarted(User);
	// F5 art pass: the wrench ratchet on every machine while the popped rail is being bolted
	if (UShipRepairComponent::IsTieDownPopped(this))
	{
		RailBolters.Add(User);
		if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
		{
			Repair->SetJobSoundCue(EShipDamageZone::CargoHold, /*bWrench*/ true, true);
		}
	}
}

void ATieDownPoint::OnUseStopped(APlayerController* User, bool bCompleted)
{
	Super::OnUseStopped(User, bCompleted);
	LockedHoldSeconds.Remove(User);
	for (auto It = LockedHoldSeconds.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (RailBolters.Remove(User) > 0)
	{
		for (auto It = RailBolters.CreateIterator(); It; ++It)
		{
			if (!It->IsValid())
			{
				It.RemoveCurrent();
			}
		}
		UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		if (Repair && RailBolters.Num() == 0)
		{
			Repair->SetJobSoundCue(EShipDamageZone::CargoHold, /*bWrench*/ true, false);
		}
	}
}

void ATieDownPoint::OnUseCompleted(APlayerController* User)
{
	const FString UserName = GetNameSafe(User ? User->PlayerState.Get() : nullptr);

	// F5.7: bolting the popped rail back (checked again at the end of the hold)
	if (UShipRepairComponent::IsTieDownPopped(this))
	{
		UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
		const FText Refusal = Repair ? Repair->GetRailBoltRefusal(this, User ? User->GetPawn() : nullptr) : FText::GetEmpty();
		if (!Repair || !Refusal.IsEmpty())
		{
			TellUser(User, Refusal);
			return;
		}
		Repair->BoltRail(*FString::Printf(TEXT("wrench, %s"), *UserName));
		return;
	}

	if (StrappedCrate)
	{
		ReleaseStrap(*FString::Printf(TEXT("unstrapped by %s"), *UserName));
		if (UCompanyComponent::IsOwned(this, TTMUpgrades::QuickRatchet()))
		{
			MulticastQuickRatchetCue(false);
		}
		return;
	}

	// Checked again at the end of the hold: the crate may have been grabbed or knocked meanwhile
	FText Refusal;
	AActor* Crate = FindStrapCandidate(Refusal);
	if (!Crate)
	{
		TellUser(User, Refusal);
		return;
	}

	StrapCrate(Crate, *FString::Printf(TEXT("strapped by %s"), *UserName));
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		Fit->NoteStrap(ULaunchSequenceComponent::IsShipInFlight(this) ? ETTMStrapKind::HandInFlight : ETTMStrapKind::HandBeforeLiftOff);
	}
	if (UCompanyComponent::IsOwned(this, TTMUpgrades::QuickRatchet()))
	{
		MulticastQuickRatchetCue(true);
	}
}

float ATieDownPoint::GetCurrentStrapRangeCm() const
{
	return ULaunchSequenceComponent::IsShipInFlight(this) ? InFlightStrapRangeCm : StrapRangeCm;
}

float ATieDownPoint::GetCurrentMaxStrapSpeedCmS() const
{
	return ULaunchSequenceComponent::IsShipInFlight(this) ? InFlightMaxStrapSpeedCmS : MaxStrapSpeedCmS;
}

AActor* ATieDownPoint::FindStrapCandidate(FText& OutRefusal) const
{
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (!Manifest || Manifest->GetManifest().Entries.Num() == 0)
	{
		OutRefusal = LOCTEXT("RefuseNoManifest", "[Ship] No cargo on the manifest to strap.");
		return nullptr;
	}

	// Manifest crates in reach, nearest first
	struct FTieDownInRange
	{
		const FCargoManifestEntry* Entry;
		double DistanceSquared;
	};
	TArray<FTieDownInRange> InRange;
	const FVector Anchor = GetActorLocation();
	const float RangeCm = GetCurrentStrapRangeCm();
	const float SettleSpeedCmS = GetCurrentMaxStrapSpeedCmS();
	for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
	{
		// Bags are never strapped (they go in the LUGGAGE rack): a racked bag near a tie-down is not a candidate
		const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item || Item->IsRemovedByGroundCrew() || Entry.bRemoved || UCargoManifestComponent::IsLuggageEntry(Entry))
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquared(Item->GetCargoCentre(), Anchor);
		if (DistanceSquared <= FMath::Square(static_cast<double>(RangeCm)))
		{
			InRange.Add({ &Entry, DistanceSquared });
		}
	}

	if (InRange.Num() == 0)
	{
		OutRefusal = LOCTEXT("RefuseNoCrate", "[Ship] No crate close enough: push one next to the tie-down point.");
		return nullptr;
	}

	InRange.Sort([](const FTieDownInRange& A, const FTieDownInRange& B) { return A.DistanceSquared < B.DistanceSquared; });

	// The nearest crate that can be strapped; otherwise say why the nearest one can't
	const AShipInteriorVolume* StrapShip = AShipInteriorVolume::Get(this);
	const FVector HoldAxis = StrapShip ? StrapShip->GetAftDirection() : FVector::ZeroVector;
	for (const FTieDownInRange& Candidate : InRange)
	{
		AActor* Crate = Candidate.Entry->Crate;
		const ACargoCrate* PoseCrate = Cast<ACargoCrate>(Crate);
		FText Reason;
		if (FindPointStrapping(Crate))
		{
			Reason = FText::Format(LOCTEXT("RefuseStrapped", "[Ship] {0} is already strapped down."), FText::FromName(Candidate.Entry->ManifestId));
		}
		else if (Candidate.Entry->bForfeited)
		{
			Reason = FText::Format(LOCTEXT("RefuseForfeited", "[Ship] {0} was forfeited; the ground crew is taking it back."), FText::FromName(Candidate.Entry->ManifestId));
		}
		else if (TTMCargoCrateBridge::IsCrateHeld(Crate))
		{
			Reason = LOCTEXT("RefuseHeld", "[Ship] Someone is holding it.");
		}
		else if (TTMTieDownHelpers::GetTieDownCrateSpeed(Crate) > SettleSpeedCmS)
		{
			Reason = LOCTEXT("RefuseMoving", "[Ship] Let it settle.");
		}
		else if (PoseCrate && !PoseCrate->CanStrapInPose(HoldAxis, Reason))
		{
			// Stage 14d (physics-netcode): the canoe straps lying along the hold (Reason set)
		}
		else
		{
			return Crate;
		}

		if (OutRefusal.IsEmpty())
		{
			OutRefusal = Reason;
		}
	}

	return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Server: strap state

void ATieDownPoint::StrapCrate(AActor* Crate, const TCHAR* Why)
{
	if (!IsServer() || !Crate)
	{
		return;
	}

	StrappedCrate = Crate;
	ResetSelfLatch();
	TTMShipMotionBridge::SetPropSecured(Crate, true);
	UE_LOG(LogPreflight, Log, TEXT("%s strapped at %s (%s)."), *TTMTieDownHelpers::GetTieDownCrateLabel(Crate), *GetName(), Why);

	RefreshBand();
	ForceNetUpdate();
}

void ATieDownPoint::ReleaseStrap(const TCHAR* Why)
{
	if (!IsServer() || !StrappedCrate)
	{
		return;
	}

	AActor* Crate = StrappedCrate;
	StrappedCrate = nullptr;
	TTMShipMotionBridge::SetPropSecured(Crate, false);
	UE_LOG(LogPreflight, Log, TEXT("%s unstrapped at %s (%s)."), *TTMTieDownHelpers::GetTieDownCrateLabel(Crate), *GetName(), Why);

	RefreshBand();
	ForceNetUpdate();
}

void ATieDownPoint::ResetForNewMission()
{
	ReleaseStrap(TEXT("mission restart"));
	ResetSelfLatch();
	LatchRestedOnCargo.Reset();
	// R3: the strap count is per run (every point resets it; the first does the work)
	if (UUpgradeFitSubsystem* Fit = IsServer() ? UUpgradeFitSubsystem::Get(this) : nullptr)
	{
		Fit->ResetStrapCounts();
	}
}

void ATieDownPoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Server: a crate teleported away (debug commands) or taken by the ground crew is no longer strapped here
	if (IsServer() && StrappedCrate)
	{
		const UCargoItemComponent* Item = StrappedCrate->FindComponentByClass<UCargoItemComponent>();
		const FVector Centre = Item ? Item->GetCargoCentre() : StrappedCrate->GetActorLocation();
		if ((Item && Item->IsRemovedByGroundCrew()) || FVector::DistSquared(Centre, GetActorLocation()) > FMath::Square(static_cast<double>(StrapBreakDistanceCm)))
		{
			ReleaseStrap(TEXT("crate moved away or removed"));
			return;
		}
	}

	// R3: the Quick-Ratchet's self-latch (server) and the ratchet head (every machine)
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (IsServer() && bQuickRatchetFitted && (TTMTieDownHelpers::GTieDownLatchEveryTick || Now >= NextLatchCheckTime))
	{
		NextLatchCheckTime = Now + SelfLatchCheckSeconds;
		UpdateSelfLatch();
	}
	if (GetNetMode() != NM_DedicatedServer && (bQuickRatchetFitted || bRatchetFlipped || RatchetMesh->IsVisible()) && Now >= NextRatchetRefreshTime)
	{
		NextRatchetRefreshTime = Now + TTMTieDownHelpers::TieDownRatchetRefreshSeconds;
		RefreshRatchet();
	}
	if (RatchetDipStart >= 0.0 && RatchetMesh)
	{
		const float Age = static_cast<float>(Now - RatchetDipStart);
		const float Dip = Age < TTMTieDownHelpers::TieDownDipSeconds
			? TTMTieDownHelpers::TieDownDipDeg * FMath::Sin(UE_PI * Age / TTMTieDownHelpers::TieDownDipSeconds) : 0.0f;
		const float Yaw = RatchetYawRel + (bRatchetFlipped ? 180.0f : 0.0f);
		RatchetMesh->SetRelativeRotation(FRotator(-Dip, Yaw, 0.0f));
		if (Age >= TTMTieDownHelpers::TieDownDipSeconds)
		{
			RatchetDipStart = -1.0;
		}
	}
	if (FitPuffAt >= 0.0 && Now >= FitPuffAt)
	{
		FitPuffAt = -1.0;
		const FVector At = RatchetMesh ? RatchetMesh->GetComponentLocation() : GetActorLocation();
		UUpgradeFitSubsystem::PlayFitOutPuff(this, At, TTMTieDownHelpers::TieDownRipplePuffScale);
		if (bFitPuffClatter)
		{
			UUpgradeFitSubsystem::PlayFitOutClatter(this, At);
		}
	}

	// The band is cosmetic: a dedicated server has nobody to show it to (it keeps ticking only to watch the crate)
	if (GetNetMode() != NM_DedicatedServer)
	{
		RefreshBand();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// R3: the Quick-Ratchet

void ATieDownPoint::UpdateTickEnabled()
{
	SetActorTickEnabled(StrappedCrate != nullptr || bQuickRatchetFitted || RatchetDipStart >= 0.0 || FitPuffAt >= 0.0
		|| (RatchetMesh && RatchetMesh->IsVisible()));
}

void ATieDownPoint::SetSelfLatchEveryTickForTest(bool bEveryTick)
{
	TTMTieDownHelpers::GTieDownLatchEveryTick = bEveryTick;
}

int32 ATieDownPoint::GetOnCargoChecksForTest()
{
	return TTMTieDownHelpers::GTieDownOnCargoChecks;
}

AActor* ATieDownPoint::GetSelfLatchCandidate(float& OutRestSeconds) const
{
	const UWorld* World = GetWorld();
	AActor* Crate = LatchCandidate.Get();
	OutRestSeconds = (Crate && World && LatchRestStart >= 0.0) ? static_cast<float>(World->GetTimeSeconds() - LatchRestStart) : -1.0f;
	return Crate;
}

void ATieDownPoint::ResetSelfLatch()
{
	LatchCandidate.Reset();
	LatchRestStart = -1.0;
}

void ATieDownPoint::UpdateSelfLatch()
{
	UWorld* World = GetWorld();
	// Every rule on the server: owned, the switch on, before lift-off (off-block), a free point nobody is using
	if (!IsServer() || !World || StrappedCrate || IsPressed() || UShipRepairComponent::IsTieDownPopped(this)
		|| !UCompanyComponent::IsOwned(this, TTMUpgrades::QuickRatchet()) || !UCompanyComponent::GetUpgradeTuningFor(this).bQuickRatchetSelfLatch
		|| ULaunchSequenceComponent::IsShipInFlight(this))
	{
		ResetSelfLatch();
		return;
	}

	// The same candidate a hand strap would take (nearest strappable crate in reach; bags never), then the crate's own
	// set-down mark and the cheap rest test on every check
	FText Refusal;
	AActor* Candidate = FindStrapCandidate(Refusal);
	ACargoCrate* Crate = Cast<ACargoCrate>(Candidate);
	const bool bResting = Crate && Crate->WasSetDownByHand() && Crate->IsRestingUntouched(GetCurrentMaxStrapSpeedCmS());
	if (!bResting)
	{
		// Disturbed (or another crate is nearer): a crate found on a stack gets its traces again once it rests anew
		if (!Crate || LatchRestedOnCargo.Get() == Crate)
		{
			LatchRestedOnCargo.Reset();
		}
		ResetSelfLatch();
		return;
	}
	if (LatchRestedOnCargo.Get() == Crate)
	{
		// Rests on other cargo and hasn't moved since: the hand prompt, no new traces
		ResetSelfLatch();
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (LatchCandidate.Get() != Crate)
	{
		LatchCandidate = Crate;
		LatchRestStart = Now;
		return;
	}
	if (Now - LatchRestStart + KINDA_SMALL_NUMBER < GetStrapHoldSecondsNow())
	{
		return;
	}

	// Two free points that both want it: the nearer one straps it (its own timer completes this check or the next)
	if (ATieDownPoint* Nearest = FindNearestPointLatching(Crate); Nearest && Nearest != this)
	{
		return;
	}
	// Stacked crates never self-latch (physics-netcode, five traces: once per rest)
	++TTMTieDownHelpers::GTieDownOnCargoChecks;
	if (Crate->IsRestingOnCargo())
	{
		LatchRestedOnCargo = Crate;
		ResetSelfLatch();
		UE_LOG(LogPreflight, Log, TEXT("%s rests on other cargo by %s: no self-latch (strap it by hand)."),
			*TTMTieDownHelpers::GetTieDownCrateLabel(Crate), *GetName());
		return;
	}

	const float Rested = static_cast<float>(Now - LatchRestStart);
	StrapCrate(Crate, *FString::Printf(TEXT("SelfLatch, Quick-Ratchet, at rest %.2f s"), Rested));
	if (UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(this))
	{
		Fit->NoteStrap(ETTMStrapKind::SelfLatch);
	}
	MulticastQuickRatchetCue(true);
}

bool ATieDownPoint::GetLatchHintFor(const APawn* Pawn, FText& OutHint)
{
	using namespace TTMTieDownHelpers;
	const UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	const UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	const UGrabbableComponent* Held = Grabber ? Grabber->GetHeldGrabbable() : nullptr;
	const ACargoCrate* Crate = Held ? Cast<ACargoCrate>(Held->GetOwner()) : nullptr;
	const UStaticMeshComponent* Body = Crate ? Crate->GetCrateMesh() : nullptr;
	if (!World || !Body || !UCompanyComponent::IsOwned(Pawn, TTMUpgrades::QuickRatchet())
		|| !UCompanyComponent::GetUpgradeTuningFor(Pawn).bQuickRatchetSelfLatch || ULaunchSequenceComponent::IsShipInFlight(Pawn))
	{
		return false;
	}
	// A cargo crate on the manifest, never a bag (bags go in the LUGGAGE rack)
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(Pawn);
	const UCargoItemComponent* Item = Crate->FindComponentByClass<UCargoItemComponent>();
	const FCargoManifestEntry* Entry = Manifest ? Manifest->FindEntryForCrate(Crate) : nullptr;
	if (!Entry || !Item || Entry->bRemoved || Item->IsRemovedByGroundCrew() || UCargoManifestComponent::IsLuggageEntry(*Entry))
	{
		return false;
	}

	// Where it would land: straight down from the middle of its bottom
	const FBoxSphereBounds Bounds = Body->Bounds;
	const double Bottom = Bounds.Origin.Z - Bounds.BoxExtent.Z;
	const FVector Start(Bounds.Origin.X, Bounds.Origin.Y, Bottom + 1.0);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TieDownLatchHint), false, Crate);
	Params.AddIgnoredActor(Pawn);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.0, 0.0, TieDownHintTraceCm), ECC_WorldStatic, Params))
	{
		return false;
	}
	// Onto other cargo: the self-latch skips stacked crates (they are strapped by hand)
	if (const AActor* Under = Hit.GetActor(); Under && (Under->IsA<ACargoCrate>() || Under->FindComponentByClass<UGrabbableComponent>()))
	{
		return false;
	}
	const double Drop = FMath::Max(0.0, Bottom - Hit.ImpactPoint.Z);
	const FVector Landed = Item->GetCargoCentre() - FVector(0.0, 0.0, Drop);
	bool bPointInReach = false;
	for (TActorIterator<ATieDownPoint> It(World); It && !bPointInReach; ++It)
	{
		const ATieDownPoint* Point = *It;
		bPointInReach = !Point->StrappedCrate && !UShipRepairComponent::IsTieDownPopped(Point)
			&& FVector::DistSquared(Point->GetActorLocation(), Landed) <= FMath::Square(static_cast<double>(Point->StrapRangeCm));
	}
	if (!bPointInReach)
	{
		return false;
	}
	const double LandingSpeed = FMath::Sqrt(2.0 * FMath::Abs(World->GetGravityZ()) * Drop);
	OutHint = LandingSpeed > Crate->SetDownMaxSpeedCmS * TieDownHintSpeedShare
		? LOCTEXT("LatchHintLookDown", "Look down and let go: it straps itself")
		: LOCTEXT("LatchHintLetGo", "Let go: it straps itself");
	return true;
}

ATieDownPoint* ATieDownPoint::FindNearestPointLatching(AActor* Crate) const
{
	UWorld* World = GetWorld();
	const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
	if (!World || !Item)
	{
		return nullptr;
	}
	const FVector Centre = Item->GetCargoCentre();
	ATieDownPoint* Best = nullptr;
	double BestDistanceSquared = TNumericLimits<double>::Max();
	for (TActorIterator<ATieDownPoint> It(World); It; ++It)
	{
		ATieDownPoint* Point = *It;
		if (Point->StrappedCrate || Point->IsPressed() || UShipRepairComponent::IsTieDownPopped(Point))
		{
			continue;
		}
		const double DistanceSquared = FVector::DistSquared(Point->GetActorLocation(), Centre);
		if (DistanceSquared >= BestDistanceSquared || DistanceSquared > FMath::Square(static_cast<double>(Point->GetCurrentStrapRangeCm())))
		{
			continue;
		}
		FText Ignored;
		if (Point->FindStrapCandidate(Ignored) == Crate)
		{
			Best = Point;
			BestDistanceSquared = DistanceSquared;
		}
	}
	return Best;
}

bool ATieDownPoint::IsRatchetShown() const
{
	return RatchetMesh && RatchetMesh->IsVisible() && RatchetMesh->GetStaticMesh() != nullptr;
}

void ATieDownPoint::RefreshRatchet()
{
	if (!RatchetMesh)
	{
		return;
	}
	// Lay the head along the rail and turn the tag toward the aisle, once (the points don't move in the hull): the rails
	// and the hold's centre line run fore-aft, along the ship interior volume's aft axis, so the yaw comes from the ship
	// and not from how the point was placed (R3 editor round: the levels' points sit at yaw 0 with the rails along Y)
	if (!bRatchetYawSet)
	{
		bRatchetFlipped = false;
		RatchetYawRel = RatchetExtraYawDeg;
		if (const AShipInteriorVolume* Ship = AShipInteriorVolume::Get(this))
		{
			bRatchetYawSet = true; // without the ship yet: as placed for now, and try again at the next refresh
			const FVector Aft = Ship->GetAftDirection();
			const FVector AftHere = GetActorQuat().UnrotateVector(Aft);
			if (FMath::Square(AftHere.X) + FMath::Square(AftHere.Y) > 0.01)
			{
				RatchetYawRel += FMath::RadiansToDegrees(FMath::Atan2(AftHere.Y, AftHere.X));
			}
			if (bRatchetFacesAisle)
			{
				const FVector Origin = Ship->GetActorLocation();
				const FVector Here = GetActorLocation();
				FVector ToAisle = (Origin + Aft * FVector::DotProduct(Here - Origin, Aft)) - Here;
				ToAisle.Z = 0.0;
				const FVector TagFace = GetActorQuat().RotateVector(FRotator(0.0f, RatchetYawRel, 0.0f).RotateVector(FVector::RightVector));
				bRatchetFlipped = ToAisle.SizeSquared() > FMath::Square(10.0) && FVector::DotProduct(TagFace, ToAisle) < 0.0;
			}
		}
		RatchetMesh->SetRelativeRotation(FRotator(0.0f, RatchetYawRel + (bRatchetFlipped ? 180.0f : 0.0f), 0.0f));
	}
	const bool bShow = bQuickRatchetFitted && RatchetMesh->GetStaticMesh() && !UShipRepairComponent::IsTieDownPopped(this);
	if (RatchetMesh->IsVisible() != bShow)
	{
		RatchetMesh->SetVisibility(bShow);
	}
	UpdateTickEnabled();
}

void ATieDownPoint::HandleUpgradeFit(FName ItemId, bool bOwned, bool bLive)
{
	if (ItemId != TTMUpgrades::QuickRatchet())
	{
		return;
	}
	bQuickRatchetFitted = bOwned;
	ResetSelfLatch();
	RefreshRatchet();
	// The Fit-Out Crew: a ripple of half-size puffs down the hold, one clatter at the middle (art brief R3.4)
	const UWorld* World = GetWorld();
	if (bLive && bOwned && World && GetNetMode() != NM_DedicatedServer)
	{
		int32 Count = 0;
		const int32 Index = UUpgradeFitSubsystem::GetRippleIndex(this, Count);
		if (Index < TTMTieDownHelpers::TieDownRippleMaxPuffs)
		{
			FitPuffAt = World->GetTimeSeconds() + Index * TTMTieDownHelpers::TieDownRippleStepSeconds;
			bFitPuffClatter = Index == FMath::Min(Count, TTMTieDownHelpers::TieDownRippleMaxPuffs) / 2;
		}
	}
	UpdateTickEnabled();
}

void ATieDownPoint::MulticastQuickRatchetCue_Implementation(bool bStrap)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	USoundBase* Sound = bStrap ? TTMEva::LoadEvaSfx(TEXT("SFX_QuickRatchetStrap"))
		: TTMEva::LoadEvaSfx(TEXT("SFX_QuickRatchetRelease"), TEXT("SFX_QuickRatchetStrap"));
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
	if (bStrap && IsRatchetShown() && GetWorld())
	{
		RatchetDipStart = GetWorld()->GetTimeSeconds();
		UpdateTickEnabled();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Truth

ATieDownPoint* ATieDownPoint::FindPointStrapping(const AActor* Crate)
{
	UWorld* World = Crate ? Crate->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ATieDownPoint> It(World); It; ++It)
	{
		if (It->StrappedCrate == Crate)
		{
			return *It;
		}
	}
	return nullptr;
}

bool ATieDownPoint::AreAllAboardCratesStrapped(const UObject* WorldContextObject)
{
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(WorldContextObject);
	if (!Manifest)
	{
		return true;
	}

	for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
	{
		if (TTMTieDownHelpers::IsTieDownEntryAboard(Entry) && !FindPointStrapping(Entry.Crate))
		{
			return false;
		}
	}
	return true;
}

bool ATieDownPoint::GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const
{
	// Stage 14a: CARGO STRAPS is on the checklist on runs that carry cargo only, as SEAT BELTS is on runs that carry
	// passengers (APassengerSeat). The run type is set before MissionStart's listeners run, and it replicates, so the
	// checklist's reset and every client's status read agree.
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || Director->GetPhaseState().RunType == EMissionRunType::Passenger)
	{
		return false;
	}

	OutItem = EPreflightItem::Straps;
	bOutTrue = AreAllAboardCratesStrapped(this);
	return true;
}

void ATieDownPoint::DebugMakeTrue(TArray<FString>& OutLines)
{
	UWorld* World = GetWorld();
	const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(this);
	if (!IsServer() || !World || !Manifest)
	{
		return;
	}

	// Every tie-down point gets this call; the first one straps everything, the rest find nothing left to do
	for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
	{
		AActor* Crate = Entry.Crate;
		if (!TTMTieDownHelpers::IsTieDownEntryAboard(Entry) || FindPointStrapping(Crate))
		{
			continue;
		}

		const UCargoItemComponent* Item = Crate->FindComponentByClass<UCargoItemComponent>();
		const FVector Centre = Item ? Item->GetCargoCentre() : Crate->GetActorLocation();

		// The nearest free point
		ATieDownPoint* Best = nullptr;
		double BestDistanceSquared = TNumericLimits<double>::Max();
		for (TActorIterator<ATieDownPoint> It(World); It; ++It)
		{
			if (It->StrappedCrate || It->IsPressed())
			{
				continue;
			}
			const double DistanceSquared = FVector::DistSquared(It->GetActorLocation(), Centre);
			if (DistanceSquared < BestDistanceSquared)
			{
				Best = *It;
				BestDistanceSquared = DistanceSquared;
			}
		}

		if (!Best)
		{
			OutLines.Add(FString::Printf(TEXT("no free tie-down point for %s."), *Entry.ManifestId.ToString()));
			continue;
		}

		// Out of reach: stand the crate on the point first (crate pivots are at the bottom centre), keeping its yaw
		if (BestDistanceSquared > FMath::Square(static_cast<double>(Best->GetCurrentStrapRangeCm())))
		{
			const FRotator Yaw(0.0f, Crate->GetActorRotation().Yaw, 0.0f);
			TTMCargoCrateBridge::ResetCrate(Crate, FTransform(Yaw, Best->GetActorLocation() + FVector(0.0f, 0.0f, 2.0f)));
			OutLines.Add(FString::Printf(TEXT("moved %s onto %s."), *Entry.ManifestId.ToString(), *Best->GetName()));
		}
		else
		{
			// Let go of it where it is (releases any holder)
			TTMCargoCrateBridge::ResetCrate(Crate, Crate->GetActorTransform());
		}

		Best->StrapCrate(Crate, TEXT("PreflightAllDone"));
		OutLines.Add(FString::Printf(TEXT("strapped %s at %s."), *Entry.ManifestId.ToString(), *Best->GetName()));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Band (cosmetic, every machine)

void ATieDownPoint::OnRep_StrappedCrate()
{
	RefreshBand();
}

void ATieDownPoint::RefreshBand()
{
	const UPrimitiveComponent* Body = StrappedCrate ? Cast<UPrimitiveComponent>(StrappedCrate->GetRootComponent()) : nullptr;
	const bool bShow = Body && StrapBandMesh && BandRise && BandTop;

	// The server keeps ticking while strapped to watch the crate; clients only for the band (R3: and the ratchet)
	UpdateTickEnabled();

	if (!bShow)
	{
		if (BandRise)
		{
			BandRise->SetVisibility(false);
		}
		if (BandTop)
		{
			BandTop->SetVisibility(false);
		}
		return;
	}

	// The crate's own box (local, unscaled), so the band follows a rotated crate
	const FTransform& BodyTransform = Body->GetComponentTransform();
	const FBox LocalBox = Body->CalcBounds(FTransform::Identity).GetBox();
	const FVector Centre = LocalBox.GetCenter();
	const FVector Extent = LocalBox.GetExtent();

	// Which side faces the anchor: the band rises on that side and crosses the top to the far side
	const FVector Anchor = GetActorLocation();
	const FVector AnchorLocal = BodyTransform.InverseTransformPosition(Anchor) - Centre;
	const bool bAlongX = FMath::Abs(AnchorLocal.X) / FMath::Max(Extent.X, 1.0) >= FMath::Abs(AnchorLocal.Y) / FMath::Max(Extent.Y, 1.0);
	const double Side = (bAlongX ? AnchorLocal.X : AnchorLocal.Y) >= 0.0 ? 1.0 : -1.0;

	FVector NearEdge = Centre;
	FVector FarEdge = Centre;
	NearEdge.Z = FarEdge.Z = LocalBox.Max.Z + 0.5;
	if (bAlongX)
	{
		NearEdge.X = Centre.X + Side * Extent.X;
		FarEdge.X = Centre.X - Side * Extent.X;
	}
	else
	{
		NearEdge.Y = Centre.Y + Side * Extent.Y;
		FarEdge.Y = Centre.Y - Side * Extent.Y;
	}

	PlaceBandSegment(BandRise, Anchor, BodyTransform.TransformPosition(NearEdge));
	PlaceBandSegment(BandTop, BodyTransform.TransformPosition(NearEdge), BodyTransform.TransformPosition(FarEdge));
}

void ATieDownPoint::PlaceBandSegment(UStaticMeshComponent* Segment, const FVector& From, const FVector& To) const
{
	const FVector Span = To - From;
	const double Length = Span.Size();
	if (!Segment || Length < 1.0)
	{
		if (Segment)
		{
			Segment->SetVisibility(false);
		}
		return;
	}

	const FVector MeshSize(FMath::Max(StrapBandMeshSizeCm.X, 0.1), FMath::Max(StrapBandMeshSizeCm.Y, 0.1), FMath::Max(StrapBandMeshSizeCm.Z, 0.1));
	// Flat side up where possible (MakeFromXZ is undefined for a vertical span)
	const FVector Direction = Span / Length;
	const FRotator Rotation = FMath::Abs(Direction.Z) > 0.99
		? FRotationMatrix::MakeFromX(Direction).Rotator()
		: FRotationMatrix::MakeFromXZ(Direction, FVector::UpVector).Rotator();
	const FVector Scale(Length / MeshSize.X, StrapBandWidthCm / MeshSize.Y, StrapBandThicknessCm / MeshSize.Z);

	Segment->SetWorldTransform(FTransform(Rotation, From + Span * 0.5, Scale));
	Segment->SetVisibility(true);
}

#undef LOCTEXT_NAMESPACE
