// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/TieDownPoint.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightTypes.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoManifestComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Physics/CargoCrate.h"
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
}

ATieDownPoint::ATieDownPoint()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// The floor ring: a low, wide trace target you look down at
	UseZone->SetBoxExtent(FVector(15.0f, 15.0f, 15.0f));
	UseZone->SetRelativeLocation(FVector(0.0f, 0.0f, 15.0f));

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
	RefreshBand();
}

// ---------------------------------------------------------------------------------------------------------------
// Use

FText ATieDownPoint::GetUsePrompt() const
{
	if (StrappedCrate)
	{
		return FText::Format(LOCTEXT("PromptUnstrap", "Unstrap {0}"), FText::FromString(TTMTieDownHelpers::GetTieDownCrateLabel(StrappedCrate)));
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
	return StrappedCrate ? UnstrapHoldSeconds : StrapHoldSeconds;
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

	// The band is cosmetic: a dedicated server has nobody to show it to (it keeps ticking only to watch the crate)
	if (GetNetMode() != NM_DedicatedServer)
	{
		RefreshBand();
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

	// The server keeps ticking while strapped to watch the crate; clients only for the band
	SetActorTickEnabled(StrappedCrate != nullptr);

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
