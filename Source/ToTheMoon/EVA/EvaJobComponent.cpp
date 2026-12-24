// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaJobComponent.h"
#include "EVA/EvaOuterJobPoint.h"
#include "EVA/EvaOutsideTools.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaTypes.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/ShipDamageZoneActor.h"
#include "Damage/ShipZoneActors.h"
#include "Repair/RepairTool.h"
#include "Mission/MissionDirectorComponent.h"
#include "Mission/MissionTemplate.h"
#include "Flight/ShipPASubsystem.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonPlayerController.h"
#include "ToTheMoonCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "EvaJobs"

namespace TTMEvaJobLocal
{
	/** Server slack on the 1.5 m reach (lag; the client's own check has none). */
	constexpr float EvaJobReachSlackCm = 40.0f;

	/** A local prediction suppresses the server's same sound this long (s). */
	constexpr double EvaJobPredictWindowSeconds = 1.5;

	/** How often a missing job point is looked for again (s). */
	constexpr double EvaJobPointScanSeconds = 1.0;

	/** The pry's progress is sent in these steps (fewer updates while it creaks). */
	constexpr float EvaJobPryNetStep = 0.02f;

	const FEvaZoneJobNetState EvaJobEmptyState;

	int32 EvaJobIndex(EShipDamageZone Zone)
	{
		return static_cast<int32>(Zone);
	}

	bool EvaJobIsThruster(EShipDamageZone Zone)
	{
		return Zone == EShipDamageZone::ThrusterLeft || Zone == EShipDamageZone::ThrusterRight;
	}

	int32 EvaJobLocalPlayerId(const UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		return PC && PC->IsLocalController() && PC->PlayerState ? PC->PlayerState->GetPlayerId() : INDEX_NONE;
	}

	float EvaJobPitch(const APlayerController* PC)
	{
		return PC ? FRotator::NormalizeAxis(PC->GetControlRotation().Pitch) : 0.0f;
	}

	FText EvaJobZoneName(EShipDamageZone Zone)
	{
		return ShipDamage::GetZoneDisplayName(Zone);
	}

	/** "[Ship] ..." to one player. */
	void EvaJobTell(const APlayerController* PC, const FText& Line)
	{
		if (PC && !Line.IsEmpty())
		{
			const_cast<APlayerController*>(PC)->ClientMessage(Line.ToString());
		}
	}
}

UEvaJobComponent::UEvaJobComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);

	PASpeaker = LOCTEXT("PASpeaker", "GIBBY (PA)");
	PABangedOut = LOCTEXT("PABangedOut", "Dent banged out! Gopher Spacelines reminds you: if it looks flat, it is flat.");
	PARiveted = LOCTEXT("PARiveted", "Hull plate riveted on. Inspected! By somebody. Probably.");
	PABolted = LOCTEXT("PABolted", "Thruster bent back and bolted. Straight enough for Gopher Spacelines!");
	PAReseated = LOCTEXT("PAReseated", "Gibby-Vision is back on the air. Please hold your applause, and the dish.");
	PAWindshieldClear = LOCTEXT("PAWindshieldClear", "Windshield clear! The pilot can now see exactly what is about to hit us.");
}

UEvaJobComponent* UEvaJobComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<UEvaJobComponent>() : nullptr;
}

void UEvaJobComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvaJobComponent, Jobs);
	DOREPLIFETIME(UEvaJobComponent, Tuning);
}

bool UEvaJobComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void UEvaJobComponent::BeginPlay()
{
	Super::BeginPlay();
	if (HasServerAuthority())
	{
		Jobs.SetNum(ShipDamage::ZoneCount);
	}
	// A client whose first OnRep_Jobs came before BeginPlay is already seeded: keep that (no old one-shots replayed)
	if (!bSeenSerials)
	{
		SeenStepSerial.Init(0, ShipDamage::ZoneCount);
	}
	PredictedAt.Init(-100.0, ShipDamage::ZoneCount);
	LocalPredictHitAt.Init(-100.0, ShipDamage::ZoneCount);
	if (HasServerAuthority())
	{
		LoadTuning(EMissionRunType::Cargo);
		TryBindEvents();
		// The server has the state now: nothing owed from before
		bSeenSerials = true;
	}
}

void UEvaJobComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Owner = GetOwner())
	{
		if (UMissionDirectorComponent* Director = Owner->FindComponentByClass<UMissionDirectorComponent>())
		{
			Director->OnMissionStarted.RemoveDynamic(this, &UEvaJobComponent::HandleMissionStarted);
		}
	}
	LockedUses.Empty();
	Super::EndPlay(EndPlayReason);
}

void UEvaJobComponent::TryBindEvents()
{
	AActor* Owner = GetOwner();
	if (bEventsBound || !Owner || !HasServerAuthority())
	{
		return;
	}
	if (UMissionDirectorComponent* Director = Owner->FindComponentByClass<UMissionDirectorComponent>())
	{
		Director->OnMissionStarted.AddUniqueDynamic(this, &UEvaJobComponent::HandleMissionStarted);
		bEventsBound = true;
	}
}

void UEvaJobComponent::LoadTuning(EMissionRunType RunType)
{
	const UWorld* World = GetWorld();
	const AToTheMoonGameMode* GameMode = World ? World->GetAuthGameMode<AToTheMoonGameMode>() : nullptr;
	const UMissionTemplate* Template = UMissionTemplate::OrDefaults(GameMode ? GameMode->FindMissionTemplate(RunType) : nullptr);
	Tuning = Template->EvaJobTuning;
}

void UEvaJobComponent::HandleMissionStarted(EMissionRunType RunType)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// Per-mission reset (Docs/Gotchas.md): every job cleared (the tools come home with the repair kit's reset)
	LoadTuning(RunType);
	for (int32 Index = 0; Index < Jobs.Num(); ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		if (Jobs[Index].bPlateSeated)
		{
			ServerReleasePlate(Zone, false, TEXT("mission start"));
		}
		ServerEndUsesOn(Zone, TEXT("mission start"));
		Jobs[Index].ClearProgress();
		Jobs[Index].ForState = EShipZoneState::Intact;
		Jobs[Index].ForJunk = 0;
	}
	LockedUses.Empty();
	MarkJobsDirty();
	UE_LOG(LogEVA, Log, TEXT("[EVA] Outside jobs reset (mission start)."));
}

void UEvaJobComponent::MarkJobsDirty()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UEvaJobComponent::OnRep_Jobs()
{
	if (!bSeenSerials)
	{
		// First look on this client: seed, so a late joiner plays nothing that happened before
		SeenStepSerial.SetNum(Jobs.Num());
		for (int32 Index = 0; Index < Jobs.Num(); ++Index)
		{
			SeenStepSerial[Index] = Jobs[Index].StepSerial;
		}
		bSeenSerials = true;
	}
}

// ---- Any side ----

const FEvaZoneJobNetState& UEvaJobComponent::GetJob(EShipDamageZone Zone) const
{
	const int32 Index = TTMEvaJobLocal::EvaJobIndex(Zone);
	return Jobs.IsValidIndex(Index) ? Jobs[Index] : TTMEvaJobLocal::EvaJobEmptyState;
}

bool UEvaJobComponent::IsRepairFrozen() const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	return Damage && Damage->IsBillFrozen();
}

EEvaJobStep UEvaJobComponent::ComputeStep(EShipDamageZone Zone, const FEvaZoneJobNetState& Job) const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		return EEvaJobStep::None;
	}
	const FShipZoneNetState State = Damage->GetZoneState(Zone);
	const bool bPart = ShipDamage::IsPartZone(Zone);
	EEvaJobStep Step = EEvaJobStep::None;
	switch (State.State)
	{
	case EShipZoneState::Dented:
		Step = EEvaJobStep::Hit;
		break;
	case EShipZoneState::Patched:
		Step = bPart ? EEvaJobStep::None : !Job.bPlateSeated ? EEvaJobStep::PlacePlate : Job.bPlateClamped ? EEvaJobStep::Rivet : EEvaJobStep::HoldPlate;
		break;
	case EShipZoneState::Holed:
		if (TTMEvaJobLocal::EvaJobIsThruster(Zone))
		{
			Step = Job.PryProgress < 1.0f ? EEvaJobStep::Pry : EEvaJobStep::Bolt;
		}
		else if (Zone == EShipDamageZone::Antenna)
		{
			Step = Job.bDishSeated ? EEvaJobStep::Bolt : EEvaJobStep::CatchDish;
		}
		else
		{
			Step = EEvaJobStep::PatchInsideFirst;
		}
		break;
	default:
		break;
	}
	// The nose's junk is its own job (the scraper): the zone's job first, the junk when there is none
	if (Zone == EShipDamageZone::Nose && (Step == EEvaJobStep::None || Step == EEvaJobStep::PatchInsideFirst) && State.JunkMask != 0)
	{
		Step = EEvaJobStep::Scrape;
	}
	return Step;
}

EEvaJobStep UEvaJobComponent::GetStep(EShipDamageZone Zone) const
{
	return ComputeStep(Zone, GetJob(Zone));
}

EEvaJobStep UEvaJobComponent::GetStepFor(EShipDamageZone Zone, const APlayerController* User, uint8& OutJunkBit) const
{
	OutJunkBit = 0;
	EEvaJobStep Step = GetStep(Zone);
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	const ARepairTool* Held = ARepairTool::GetHeldTool(Pawn);
	const FEvaZoneJobNetState& Job = GetJob(Zone);

	// The nose: the scraper in hand works the junk even while the pane has its own job
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (Zone == EShipDamageZone::Nose && Damage && Damage->GetZoneState(Zone).JunkMask != 0 && Held && Held->GetToolKind() == ERepairToolKind::Scraper)
	{
		Step = EEvaJobStep::Scrape;
	}
	// A seated plate held on by somebody else: rivet at once (the second pair of hands)
	if (Step == EEvaJobStep::HoldPlate && Job.SeatedPlate)
	{
		const APawn* Holder = Job.SeatedPlate->GetHolderPawn();
		if (Holder && Holder != Pawn)
		{
			Step = EEvaJobStep::Rivet;
		}
	}
	if (Step == EEvaJobStep::Scrape && User)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		User->GetPlayerViewPoint(ViewLocation, ViewRotation);
		OutJunkBit = PickJunkPiece(ViewLocation, ViewRotation.Vector());
	}
	// The server's locked hold wins (the step must not change mid-hold)
	if (const FLockedJobUse* Locked = LockedUses.Find(User))
	{
		if (Locked->Zone == Zone)
		{
			OutJunkBit = Locked->JunkBit;
			return Locked->Step;
		}
	}
	return Step;
}

AEvaOuterJobPoint* UEvaJobComponent::FindJobPoint(EShipDamageZone Zone) const
{
	using namespace TTMEvaJobLocal;

	const int32 Index = EvaJobIndex(Zone);
	if (JobPointCache.Num() != ShipDamage::ZoneCount)
	{
		JobPointCache.SetNum(ShipDamage::ZoneCount);
	}
	if (!JobPointCache.IsValidIndex(Index))
	{
		return nullptr;
	}
	if (AEvaOuterJobPoint* Cached = JobPointCache[Index].Get())
	{
		return Cached;
	}
	UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() < NextJobPointScanTime)
	{
		return nullptr;
	}
	NextJobPointScanTime = World->GetTimeSeconds() + EvaJobPointScanSeconds;
	for (TActorIterator<AEvaOuterJobPoint> It(World); It; ++It)
	{
		const int32 PointIndex = EvaJobIndex(It->GetZone());
		if (JobPointCache.IsValidIndex(PointIndex))
		{
			JobPointCache[PointIndex] = *It;
		}
	}
	return JobPointCache[Index].Get();
}

bool UEvaJobComponent::GetJobPointWorldTransform(EShipDamageZone Zone, FTransform& OutTransform) const
{
	if (const AEvaOuterJobPoint* Point = FindJobPoint(Zone))
	{
		OutTransform = Point->GetActorTransform();
		return true;
	}
	if (const AShipDamageZoneActor* ZoneActor = AShipDamageZoneActor::FindZoneActor(this, Zone))
	{
		OutTransform = ZoneActor->GetOuterJobWorldTransform();
		return true;
	}
	return false;
}

bool UEvaJobComponent::GetPlateSeatWorldTransform(EShipDamageZone Zone, FTransform& OutTransform) const
{
	FTransform Job;
	if (!GetJobPointWorldTransform(Zone, Job))
	{
		return false;
	}
	// Plate +X out of the hull, +Z = world up laid on the face (Docs/Gotchas.md seating rule)
	const FVector Out = Job.GetUnitAxis(EAxis::X);
	FVector Up = FVector::VectorPlaneProject(FVector::UpVector, Out);
	if (!Up.Normalize())
	{
		Up = Job.GetUnitAxis(EAxis::Z);
	}
	OutTransform = FTransform(FRotationMatrix::MakeFromXZ(Out, Up).ToQuat(), Job.GetLocation());
	return true;
}

float UEvaJobComponent::GetPryProgress01(EShipDamageZone Zone) const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (Damage && Damage->GetZoneState(Zone).State != EShipZoneState::Holed)
	{
		return 1.0f;
	}
	return FMath::Clamp(GetJob(Zone).PryProgress, 0.0f, 1.0f);
}

bool UEvaJobComponent::IsPrying(EShipDamageZone Zone) const
{
	return GetJob(Zone).bPrying;
}

bool UEvaJobComponent::IsDishOnMast() const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	return !Damage || Damage->GetZoneState(EShipDamageZone::Antenna).State != EShipZoneState::Holed
		|| GetJob(EShipDamageZone::Antenna).bDishSeated;
}

bool UEvaJobComponent::HasJobProp(EShipDamageZone Zone) const
{
	const TWeakObjectPtr<AActor>* Prop = JobProps.Find(Zone);
	return Prop && Prop->IsValid();
}

bool UEvaJobComponent::IsPlateSeatedOnAJob(const ARepairTool* Plate) const
{
	if (!Plate)
	{
		return false;
	}
	for (const FEvaZoneJobNetState& Job : Jobs)
	{
		if (Job.bPlateSeated && Job.SeatedPlate == Plate)
		{
			return true;
		}
	}
	return false;
}

AActor* UEvaJobComponent::GetUseRedirect(const AActor* HitActor)
{
	const UEvaJobComponent* Self = HitActor ? Get(HitActor) : nullptr;
	if (!Self)
	{
		return nullptr;
	}
	if (const ARepairTool* Tool = Cast<ARepairTool>(HitActor); Tool && Tool->GetToolKind() == ERepairToolKind::HullPlate)
	{
		for (int32 Index = 0; Index < Self->Jobs.Num(); ++Index)
		{
			if (Self->Jobs[Index].bPlateSeated && Self->Jobs[Index].SeatedPlate == Tool)
			{
				return Self->FindJobPoint(ShipDamage::ZoneFromIndex(Index));
			}
		}
		return nullptr;
	}
	for (const TPair<EShipDamageZone, TWeakObjectPtr<AActor>>& Prop : Self->JobProps)
	{
		if (Prop.Value.Get() == HitActor)
		{
			return Self->FindJobPoint(Prop.Key);
		}
	}
	// A part's own mount (the antenna mast, a thruster pod) stands for its job point while the step is a Use on it: the
	// bolts and the pry can be aimed at (and seen through) the part from any side, not only at the point's box
	static const EShipDamageZone PartZones[] = { EShipDamageZone::ThrusterLeft, EShipDamageZone::ThrusterRight, EShipDamageZone::Antenna };
	for (const EShipDamageZone Zone : PartZones)
	{
		const EEvaJobStep Step = Self->GetStep(Zone);
		if (Step != EEvaJobStep::Pry && Step != EEvaJobStep::Bolt)
		{
			continue;
		}
		AEvaOuterJobPoint* Point = Self->FindJobPoint(Zone);
		const AShipDamageZoneActor* ZoneActor = Point ? Point->GetZoneActor() : nullptr;
		if (!ZoneActor || ZoneActor->GetOuterJobMountActor() != HitActor)
		{
			continue;
		}
		// Only a mount of this zone alone (a pod mounted on the shared hull would turn the whole hull into it)
		bool bShared = false;
		for (int32 Other = 0; Other < ShipDamage::ZoneCount && !bShared; ++Other)
		{
			const EShipDamageZone OtherZone = ShipDamage::ZoneFromIndex(Other);
			const AEvaOuterJobPoint* OtherPoint = OtherZone != Zone ? Self->FindJobPoint(OtherZone) : nullptr;
			bShared = OtherPoint && OtherPoint->GetZoneActor() && OtherPoint->GetZoneActor()->GetOuterJobMountActor() == HitActor;
		}
		if (!bShared)
		{
			return Point;
		}
	}
	return nullptr;
}

uint8 UEvaJobComponent::PickJunkPiece(const FVector& ViewLocation, const FVector& ViewDirection) const
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const AShipNoseZoneActor* Nose = Cast<AShipNoseZoneActor>(AShipDamageZoneActor::FindZoneActor(this, EShipDamageZone::Nose));
	if (!Damage || !Nose)
	{
		return 0;
	}
	const uint8 Mask = Damage->GetZoneState(EShipDamageZone::Nose).JunkMask;
	const float MaxReach = Tuning.ReachCm + TTMEvaJobLocal::EvaJobReachSlackCm;
	uint8 Best = 0;
	double BestScore = TNumericLimits<double>::Max();
	int32 BitCount = 0;
	const uint8* Bits = TTMEvaJobs::GetJunkBits(BitCount);
	for (int32 Index = 0; Index < BitCount; ++Index)
	{
		if ((Mask & Bits[Index]) == 0)
		{
			continue;
		}
		const FVector Point = Nose->GetJunkScrapeWorldLocation(Bits[Index]);
		const FVector ToPoint = Point - ViewLocation;
		if (ToPoint.SizeSquared() > FMath::Square(MaxReach))
		{
			continue;
		}
		// Nearest to the view ray (a piece behind you scores by its distance)
		const double Along = FVector::DotProduct(ToPoint, ViewDirection);
		const double Score = Along > 0.0 ? (ToPoint - ViewDirection * Along).Size() : ToPoint.Size() + MaxReach;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Bits[Index];
		}
	}
	return Best;
}

bool UEvaJobComponent::IsInJobReach(EShipDamageZone Zone, const APawn* Pawn, uint8 JunkBit, float SlackCm) const
{
	if (!Pawn)
	{
		return false;
	}
	FVector Target;
	if (JunkBit != 0)
	{
		const AShipNoseZoneActor* Nose = Cast<AShipNoseZoneActor>(AShipDamageZoneActor::FindZoneActor(this, EShipDamageZone::Nose));
		if (!Nose)
		{
			return false;
		}
		Target = Nose->GetJunkScrapeWorldLocation(JunkBit);
	}
	else
	{
		FTransform Job;
		if (!GetJobPointWorldTransform(Zone, Job))
		{
			return false;
		}
		Target = Job.GetLocation();
	}
	// A big part (the plate, the dish, the pod) is worked from any side: measure from the eyes
	return FVector::DistSquared(Pawn->GetPawnViewLocation(), Target) <= FMath::Square(Tuning.ReachCm + SlackCm);
}

bool UEvaJobComponent::HasHelper(EShipDamageZone Zone, const APawn* Worker) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	FTransform Job;
	if (!GameState || !GetJobPointWorldTransform(Zone, Job))
	{
		return false;
	}
	const float Reach = Tuning.HelperReachCm + TTMEvaJobLocal::EvaJobReachSlackCm;
	for (const APlayerState* Crew : GameState->PlayerArray)
	{
		const ACharacter* Other = Crew ? Cast<ACharacter>(Crew->GetPawn()) : nullptr;
		if (Other && Other != Worker && TTMEvaPhysicsBridge::IsOutside(Other)
			&& FVector::DistSquared(Other->GetPawnViewLocation(), Job.GetLocation()) <= FMath::Square(Reach))
		{
			return true;
		}
	}
	return false;
}

FText UEvaJobComponent::GetRefusal(EShipDamageZone Zone, EEvaJobStep Step, const APlayerController* User, uint8 JunkBit) const
{
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	if (!Pawn)
	{
		return LOCTEXT("RefuseNoPawn", "[Ship] No hands to work with.");
	}
	if (IsRepairFrozen())
	{
		return LOCTEXT("RefuseFrozen", "[Ship] Docked: the yard has it now. Repairs stop once the clamps lock.");
	}
	switch (Step)
	{
	case EEvaJobStep::None:
		return LOCTEXT("RefuseNothing", "[Ship] Nothing to fix out here.");
	case EEvaJobStep::PatchInsideFirst:
		return LOCTEXT("RefuseHoled", "[Ship] It's holed: the plate won't seat against the draft. Patch it from inside first.");
	case EEvaJobStep::PlacePlate:
		return LOCTEXT("RefusePlace", "[Ship] Bring a hull plate from the rack and hold it flat over the patch.");
	case EEvaJobStep::CatchDish:
		return LOCTEXT("RefuseDish", "[Ship] Catch the dangling dish and push it into the mast socket first.");
	default:
		break;
	}
	// Outside jobs are done outside: nobody scrapes the windshield from the cockpit or hammers through a porthole
	if (!TTMEvaPhysicsBridge::IsOutside(Cast<ACharacter>(Pawn)))
	{
		return LOCTEXT("RefuseInside", "[Ship] That's an outside job: suit up and go out through the hold.");
	}
	if (!IsInJobReach(Zone, Pawn, Step == EEvaJobStep::Scrape ? JunkBit : 0, HasServerAuthority() ? TTMEvaJobLocal::EvaJobReachSlackCm : 0.0f))
	{
		return FText::Format(LOCTEXT("RefuseReach", "[Ship] Get within {0} m of it."), FText::AsNumber(FMath::RoundToInt(Tuning.ReachCm) / 100.0f));
	}
	ERepairToolKind Needed = ERepairToolKind::Wrench;
	const ARepairTool* Held = ARepairTool::GetHeldTool(Pawn);
	if (Step == EEvaJobStep::HoldPlate)
	{
		return FText::Format(LOCTEXT("RefuseClamps", "[Ship] Hold the plate on until the clamps bite ({0} s), or get a crewmate to hold it."),
			FText::AsNumber(Tuning.SoloClampSeconds));
	}
	if (TTMEvaJobs::GetToolForStep(Step, Needed) && (!Held || Held->GetToolKind() != Needed))
	{
		return FText::Format(LOCTEXT("RefuseTool", "[Ship] That needs the {0}."), ShipRepair::GetToolDisplayName(Needed).ToLower());
	}
	if (Step == EEvaJobStep::Rivet && Held && Held->GetCharge() < 1.0f)
	{
		return LOCTEXT("RefuseBattery", "[Ship] The rivet gun's battery is flat. (BATTERY NOT INCLUDED.)");
	}
	if (Step == EEvaJobStep::Scrape && JunkBit == 0)
	{
		return LOCTEXT("RefuseJunk", "[Ship] No junk in reach: get closer to the piece.");
	}
	return FText::GetEmpty();
}

// ---- The job point's Use ----

FText UEvaJobComponent::GetUsePromptFor(EShipDamageZone Zone, const APlayerController* User) const
{
	uint8 JunkBit = 0;
	const EEvaJobStep Step = GetStepFor(Zone, User, JunkBit);
	const FEvaZoneJobNetState& Job = GetJob(Zone);
	switch (Step)
	{
	case EEvaJobStep::Hit:
		return FText::Format(LOCTEXT("PromptHit", "Bang the dent out ({0}/{1})"), static_cast<int32>(Job.Hits), Tuning.DentHits);
	case EEvaJobStep::HoldPlate:
		if (const AToTheMoonCharacter* Holder = Job.SeatedPlate ? Cast<AToTheMoonCharacter>(Job.SeatedPlate->GetHolderPawn()) : nullptr;
			Holder && User && Holder == User->GetPawn())
		{
			return FText::Format(LOCTEXT("PromptHoldOwn", "Hold it on until the clamps bite, or [{0}] to let go"), Holder->GetThrowKeyLabel());
		}
		return LOCTEXT("PromptHold", "Hold the plate: the clamps are biting");
	case EEvaJobStep::Rivet:
		return FText::Format(LOCTEXT("PromptRivet", "Rivet ({0}/{1})"), static_cast<int32>(Job.Rivets), Tuning.Rivets);
	case EEvaJobStep::Scrape:
		return FText::Format(LOCTEXT("PromptScrape", "Scrape off the {0}, drag ({1}/{2})"), FText::FromString(TTMEvaJobs::GetJunkId(JunkBit)),
			static_cast<int32>(Job.GetStrokes(JunkBit)), Tuning.StrokesPerPiece);
	case EEvaJobStep::Pry:
		return FText::Format(LOCTEXT("PromptPry", "Pry it straight: hold and pull back ({0}%)"), FMath::RoundToInt(Job.PryProgress * 100.0f));
	case EEvaJobStep::Bolt:
		return FText::Format(LOCTEXT("PromptBolt", "Bolt it ({0}/{1})"), static_cast<int32>(Job.Bolts),
			Zone == EShipDamageZone::Antenna ? Tuning.DishBolts : Tuning.PodBolts);
	case EEvaJobStep::PlacePlate:
		return LOCTEXT("PromptPlace", "Needs a hull plate");
	case EEvaJobStep::CatchDish:
		return LOCTEXT("PromptDish", "Plug the dish back in");
	case EEvaJobStep::PatchInsideFirst:
		return LOCTEXT("PromptInside", "Holed: patch it inside first");
	default:
		return LOCTEXT("PromptNone", "Outside job");
	}
}

float UEvaJobComponent::GetUseHoldSecondsFor(EShipDamageZone Zone, const APlayerController* User) const
{
	uint8 JunkBit = 0;
	switch (GetStepFor(Zone, User, JunkBit))
	{
	case EEvaJobStep::Rivet:	return Tuning.RivetSeconds;
	case EEvaJobStep::Scrape:	return Tuning.StrokeSeconds;
	case EEvaJobStep::Bolt:		return Tuning.BoltSeconds;
	default:					return 0.0f;
	}
}

bool UEvaJobComponent::IsContinuousHoldFor(EShipDamageZone Zone) const
{
	return GetStep(Zone) == EEvaJobStep::Pry;
}

bool UEvaJobComponent::CanUseFor(EShipDamageZone Zone, const APlayerController* User) const
{
	if (!User || !User->GetPawn() || IsRepairFrozen())
	{
		return false;
	}
	uint8 JunkBit = 0;
	const EEvaJobStep Step = GetStepFor(Zone, User, JunkBit);
	return Step == EEvaJobStep::Hit || Step == EEvaJobStep::HoldPlate || Step == EEvaJobStep::Rivet || Step == EEvaJobStep::Scrape
		|| Step == EEvaJobStep::Pry || Step == EEvaJobStep::Bolt;
}

bool UEvaJobComponent::GetUseWarningFor(EShipDamageZone Zone, const APlayerController* User, FText& OutWarning) const
{
	uint8 JunkBit = 0;
	const EEvaJobStep Step = GetStepFor(Zone, User, JunkBit);
	FText Refusal = GetRefusal(Zone, Step, User, JunkBit);
	// The pry's leverage is a live condition, shown as a hint while it is missing
	if (Refusal.IsEmpty() && Step == EEvaJobStep::Pry)
	{
		const ACharacter* Character = User ? Cast<ACharacter>(User->GetPawn()) : nullptr;
		if (!TTMEvaPhysicsBridge::HasToolLeverage(Character))
		{
			Refusal = LOCTEXT("WarnBrace", "[Ship] Hold a rail (Ctrl braces on it) or STATION HOLD (Space) for leverage.");
		}
	}
	if (Refusal.IsEmpty())
	{
		return false;
	}
	FString Text = Refusal.ToString();
	Text.RemoveFromStart(TEXT("[Ship] "));
	OutWarning = FText::FromString(Text);
	return true;
}

float UEvaJobComponent::GetUseProgressFor(EShipDamageZone Zone, const APlayerController* User) const
{
	uint8 JunkBit = 0;
	return GetStepFor(Zone, User, JunkBit) == EEvaJobStep::Pry ? FMath::Clamp(GetJob(Zone).PryProgress, 0.0f, 1.0f) : -1.0f;
}

bool UEvaJobComponent::CanStartUseFor(EShipDamageZone Zone, APlayerController* User, FText& OutRefusal) const
{
	uint8 JunkBit = 0;
	const EEvaJobStep Step = GetStepFor(Zone, User, JunkBit);
	OutRefusal = GetRefusal(Zone, Step, User, JunkBit);
	if (!OutRefusal.IsEmpty())
	{
		return false;
	}
	// The mallet's cooldown: a faster swing clangs (locally) and does nothing
	if (Step == EEvaJobStep::Hit)
	{
		const UWorld* World = GetWorld();
		const double LastHit = GetJob(Zone).LastHitTime;
		if (World && LastHit >= 0.0 && World->GetTimeSeconds() - LastHit < Tuning.MalletCooldownSeconds)
		{
			return false;
		}
	}
	return true;
}

bool UEvaJobComponent::CanContinueUseFor(EShipDamageZone Zone, const APlayerController* User) const
{
	const FLockedJobUse* Locked = LockedUses.Find(User);
	if (!Locked || Locked->Zone != Zone || !User || !User->GetPawn() || IsRepairFrozen())
	{
		return false;
	}
	// The step changed under the hold (a new hit, the pry finished, the piece came off): stop
	if (ComputeStep(Zone, GetJob(Zone)) != Locked->Step && !(Locked->Step == EEvaJobStep::Rivet && GetJob(Zone).bPlateSeated)
		&& Locked->Step != EEvaJobStep::Scrape)
	{
		return false;
	}
	if (Locked->Step == EEvaJobStep::Scrape)
	{
		const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
		if (!Damage || (Damage->GetZoneState(EShipDamageZone::Nose).JunkMask & Locked->JunkBit) == 0)
		{
			return false;
		}
	}
	ERepairToolKind Needed = ERepairToolKind::Wrench;
	const ARepairTool* Held = ARepairTool::GetHeldTool(User->GetPawn());
	if (TTMEvaJobs::GetToolForStep(Locked->Step, Needed) && (!Held || Held->GetToolKind() != Needed))
	{
		return false;
	}
	return IsInJobReach(Zone, User->GetPawn(), Locked->Step == EEvaJobStep::Scrape ? Locked->JunkBit : 0, TTMEvaJobLocal::EvaJobReachSlackCm * 2.0f);
}

void UEvaJobComponent::OnUseStartedFor(EShipDamageZone Zone, APlayerController* User)
{
	if (!HasServerAuthority() || !User)
	{
		return;
	}
	FLockedJobUse Lock;
	Lock.Zone = Zone;
	Lock.Step = GetStepFor(Zone, User, Lock.JunkBit);
	Lock.StartPitch = TTMEvaJobLocal::EvaJobPitch(User);
	Lock.LastRotation = User->GetControlRotation();
	Lock.SweepDeg = 0.0f;
	LockedUses.Add(User, Lock);
}

void UEvaJobComponent::OnUseStoppedFor(EShipDamageZone Zone, APlayerController* User, bool bCompleted)
{
	if (!HasServerAuthority())
	{
		return;
	}
	// A completed hold keeps its lock for OnUseCompletedFor (it follows at once)
	if (!bCompleted)
	{
		LockedUses.Remove(User);
	}
}

void UEvaJobComponent::OnUseCompletedFor(EShipDamageZone Zone, APlayerController* User)
{
	using namespace TTMEvaJobLocal;

	if (!HasServerAuthority() || !User)
	{
		return;
	}
	FLockedJobUse Lock;
	if (!LockedUses.RemoveAndCopyValue(User, Lock) || Lock.Zone != Zone)
	{
		return;
	}
	// Checked again at the end of the hold (the tool, the reach, the state)
	const FText Refusal = GetRefusal(Zone, Lock.Step, User, Lock.JunkBit);
	if (!Refusal.IsEmpty())
	{
		EvaJobTell(User, Refusal);
		return;
	}
	UWorld* World = GetWorld();
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const int32 Index = EvaJobIndex(Zone);
	if (!World || !Damage || !Jobs.IsValidIndex(Index))
	{
		return;
	}
	FEvaZoneJobNetState& Job = Jobs[Index];
	ARepairTool* Held = ARepairTool::GetHeldTool(User->GetPawn());
	const FString Who = User->PlayerState ? User->PlayerState->GetPlayerName() : GetNameSafe(User);

	switch (Lock.Step)
	{
	case EEvaJobStep::Hit:
		if (ComputeStep(Zone, Job) != EEvaJobStep::Hit)
		{
			return;
		}
		Job.Hits = static_cast<uint8>(FMath::Min(Job.Hits + 1, 255));
		Job.LastHitTime = World->GetTimeSeconds();
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: mallet hit %d/%d by %s."), ShipDamage::GetZoneId(Zone), Job.Hits, Tuning.DentHits, *Who);
		ServerStep(Zone, EEvaJobStepKind::Hit, User);
		ServerToolRecoil(Zone, User, TEXT("mallet hit"));
		if (Job.Hits >= Tuning.DentHits)
		{
			ServerFinishJob(Zone, EShipZoneFixedBy::BangedOut, User);
		}
		break;

	case EEvaJobStep::Rivet:
	{
		if (!Job.bPlateSeated || !Held)
		{
			return;
		}
		Held->SpendCharge(1.0f);
		Job.Rivets = static_cast<uint8>(FMath::Min(Job.Rivets + 1, 255));
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: rivet %d/%d by %s (battery %.0f)."), ShipDamage::GetZoneId(Zone), Job.Rivets, Tuning.Rivets, *Who, Held->GetCharge());
		ServerStep(Zone, EEvaJobStepKind::Rivet, User);
		if (Job.Rivets >= Tuning.Rivets)
		{
			// Riveted on for good: the plate prop is used up (the zone shows the riveted plate)
			ARepairTool* Plate = Job.SeatedPlate;
			ServerReleasePlate(Zone, false, TEXT("riveted"));
			if (Plate)
			{
				Plate->SetUsedUp(true, TEXT("riveted onto the hull"));
			}
			ServerFinishJob(Zone, EShipZoneFixedBy::Riveted, User);
		}
		break;
	}

	case EEvaJobStep::Scrape:
	{
		if (Lock.SweepDeg < Tuning.StrokeMinDragDeg)
		{
			EvaJobTell(User, LOCTEXT("RefuseDrag", "[Ship] Drag it! Sweep the scraper across the piece while you hold Use."));
			return;
		}
		const uint8 Strokes = static_cast<uint8>(FMath::Min(Job.GetStrokes(Lock.JunkBit) + 1, 255));
		if (Strokes >= Tuning.StrokesPerPiece)
		{
			Job.SetStrokes(Lock.JunkBit, 0);
			Damage->ClearNoseJunkPiece(Lock.JunkBit, TEXT("EVA"));
			const uint8 Left = Damage->GetZoneState(EShipDamageZone::Nose).JunkMask;
			Job.LastJunkLeft = static_cast<uint8>(FMath::CountBits(Left));
			Job.ForJunk = Left;
			UE_LOG(LogEVA, Log, TEXT("[EVA] Nose: the %s peeled off by %s (%d left)."), TTMEvaJobs::GetJunkId(Lock.JunkBit), *Who, Job.LastJunkLeft);
			ServerStep(Zone, EEvaJobStepKind::JunkCleared, User);
		}
		else
		{
			Job.SetStrokes(Lock.JunkBit, Strokes);
			ServerStep(Zone, EEvaJobStepKind::Stroke, User);
		}
		break;
	}

	case EEvaJobStep::Bolt:
	{
		const int32 Needed = Zone == EShipDamageZone::Antenna ? Tuning.DishBolts : Tuning.PodBolts;
		Job.Bolts = static_cast<uint8>(FMath::Min(Job.Bolts + 1, 255));
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: bolt %d/%d by %s."), ShipDamage::GetZoneId(Zone), Job.Bolts, Needed, *Who);
		ServerStep(Zone, EEvaJobStepKind::Bolt, User);
		if (Job.Bolts >= Needed)
		{
			ServerFinishJob(Zone, Zone == EShipDamageZone::Antenna ? EShipZoneFixedBy::Reseated : EShipZoneFixedBy::Bolted, User);
		}
		break;
	}

	default:
		break;
	}
	MarkJobsDirty();
}

// ---- Server steps ----

void UEvaJobComponent::ServerStep(EShipDamageZone Zone, EEvaJobStepKind Kind, const APlayerController* User)
{
	const int32 Index = TTMEvaJobLocal::EvaJobIndex(Zone);
	if (!Jobs.IsValidIndex(Index))
	{
		return;
	}
	FEvaZoneJobNetState& Job = Jobs[Index];
	Job.StepSerial = static_cast<uint8>(Job.StepSerial + 1);
	Job.LastStep = Kind;
	Job.LastStepPlayerId = User && User->PlayerState ? User->PlayerState->GetPlayerId() : INDEX_NONE;
	MarkJobsDirty();
}

void UEvaJobComponent::ServerFinishJob(EShipDamageZone Zone, EShipZoneFixedBy FixedBy, const APlayerController* User)
{
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const int32 Index = TTMEvaJobLocal::EvaJobIndex(Zone);
	if (!Damage || !Jobs.IsValidIndex(Index))
	{
		return;
	}
	Jobs[Index].DoneFixedBy = FixedBy;
	ServerStep(Zone, EEvaJobStepKind::Fixed, User);
	ServerEndUsesOn(Zone, TEXT("job done"));
	Damage->SetZoneFixed(Zone, FixedBy, TEXT("EVA"));
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s FIXED from outside (%s) by %s."), ShipDamage::GetZoneId(Zone), ShipDamage::GetFixedById(FixedBy),
		User && User->PlayerState ? *User->PlayerState->GetPlayerName() : TEXT("debug"));
}

void UEvaJobComponent::ServerReleasePlate(EShipDamageZone Zone, bool bKnock, const TCHAR* Why)
{
	const int32 Index = TTMEvaJobLocal::EvaJobIndex(Zone);
	if (!Jobs.IsValidIndex(Index))
	{
		return;
	}
	FEvaZoneJobNetState& Job = Jobs[Index];
	ARepairTool* Plate = Job.SeatedPlate;
	Job.bPlateSeated = false;
	Job.bPlateClamped = false;
	Job.SeatedPlate = nullptr;
	Job.PlateSeatedTime = -1.0;
	Job.Rivets = 0;
	MarkJobsDirty();
	if (!Plate)
	{
		return;
	}
	TTMEvaPhysicsBridge::ClampPlate(Plate, Zone, false);
	if (bKnock)
	{
		FTransform JobPoint;
		const FVector Out = GetJobPointWorldTransform(Zone, JobPoint) ? JobPoint.GetUnitAxis(EAxis::X) : FVector::UpVector;
		TTMEvaPhysicsBridge::KnockPlateOff(Plate, Out * Tuning.KnockOffSpeedCmS, Why);
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: plate %s off the seat (%s)."), ShipDamage::GetZoneId(Zone), *GetNameSafe(Plate), Why);
}

void UEvaJobComponent::ServerEndUsesOn(EShipDamageZone Zone, const TCHAR* Why)
{
	if (AEvaOuterJobPoint* Point = FindJobPoint(Zone))
	{
		AToTheMoonPlayerController::ServerEndAllUsesOn(Point, Why);
	}
	for (auto It = LockedUses.CreateIterator(); It; ++It)
	{
		if (It->Value.Zone == Zone)
		{
			It.RemoveCurrent();
		}
	}
}

// ---- Server API for physics-netcode ----

EEvaPlateSeatAnswer UEvaJobComponent::ServerTrySeatPlate(EShipDamageZone Zone, ARepairTool* Plate, APawn* By)
{
	using namespace TTMEvaJobLocal;

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const int32 Index = EvaJobIndex(Zone);
	if (!HasServerAuthority() || !Damage || !Plate || Plate->GetToolKind() != ERepairToolKind::HullPlate || !Jobs.IsValidIndex(Index)
		|| ShipDamage::IsPartZone(Zone) || IsRepairFrozen() || IsPlateSeatedOnAJob(Plate))
	{
		return EEvaPlateSeatAnswer::NoJob;
	}
	const APlayerController* ByPC = By ? Cast<APlayerController>(By->GetController()) : nullptr;
	const EShipZoneState State = Damage->GetZoneState(Zone).State;
	if (State == EShipZoneState::Holed)
	{
		// The air rushing out blows it off (Docs/EVA_Plan.md rule 1): physics pushes it away, it drifts
		EvaJobTell(ByPC, LOCTEXT("PlateBlownOff", "[Ship] The plate won't seat against the draft! Patch the hole from inside first."));
		ServerStep(Zone, EEvaJobStepKind::PlateBlownOff, ByPC);
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s: plate %s blown off (Holed)."), ShipDamage::GetZoneId(Zone), *GetNameSafe(Plate));
		return EEvaPlateSeatAnswer::BlowOff;
	}
	FEvaZoneJobNetState& Job = Jobs[Index];
	if (State != EShipZoneState::Patched || Job.bPlateSeated)
	{
		return EEvaPlateSeatAnswer::NoJob;
	}
	Job.bPlateSeated = true;
	Job.bPlateClamped = false;
	Job.SeatedPlate = Plate;
	Job.Rivets = 0;
	Job.PlateSeatedTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ServerStep(Zone, EEvaJobStepKind::PlateSeated, ByPC);
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: plate %s seated (clamps in %.1f s)."), ShipDamage::GetZoneId(Zone), *GetNameSafe(Plate), Tuning.SoloClampSeconds);
	return EEvaPlateSeatAnswer::Seat;
}

void UEvaJobComponent::ServerPlateUnseated(EShipDamageZone Zone, ARepairTool* Plate, FName Why)
{
	const int32 Index = TTMEvaJobLocal::EvaJobIndex(Zone);
	if (!HasServerAuthority() || !Jobs.IsValidIndex(Index) || !Jobs[Index].bPlateSeated || Jobs[Index].SeatedPlate != Plate)
	{
		return;
	}
	ServerEndUsesOn(Zone, TEXT("plate off the seat"));
	ServerReleasePlate(Zone, false, *Why.ToString());
}

void UEvaJobComponent::ServerDishSeated(bool bSeated, APawn* By)
{
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	const int32 Index = TTMEvaJobLocal::EvaJobIndex(EShipDamageZone::Antenna);
	if (!HasServerAuthority() || !Damage || !Jobs.IsValidIndex(Index))
	{
		return;
	}
	FEvaZoneJobNetState& Job = Jobs[Index];
	if (Damage->GetZoneState(EShipDamageZone::Antenna).State != EShipZoneState::Holed || Job.bDishSeated == bSeated)
	{
		return;
	}
	Job.bDishSeated = bSeated;
	const APlayerController* ByPC = By ? Cast<APlayerController>(By->GetController()) : nullptr;
	if (!bSeated)
	{
		const int32 BoltsDone = Job.Bolts;
		Job.Bolts = 0;
		ServerEndUsesOn(EShipDamageZone::Antenna, TEXT("dish pulled out"));
		TTMEvaJobLocal::EvaJobTell(ByPC, FText::Format(LOCTEXT("DishNotBolted",
			"[Ship] Not bolted! The dish came out of the mast ({0}/{1} bolts). Plug it back in and bolt it."),
			BoltsDone, Tuning.DishBolts));
	}
	if (bSeated)
	{
		ServerStep(EShipDamageZone::Antenna, EEvaJobStepKind::DishSeated, ByPC);
	}
	MarkJobsDirty();
	UE_LOG(LogEVA, Log, TEXT("[EVA] Antenna: dish %s."), bSeated ? TEXT("seated in the mast") : TEXT("out of the mast"));
}

void UEvaJobComponent::RegisterJobProp(EShipDamageZone Zone, AActor* Prop)
{
	if (Prop)
	{
		JobProps.Add(Zone, Prop);
	}
	else
	{
		JobProps.Remove(Zone);
	}
}

// ---- Tick ----

void UEvaJobComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (HasServerAuthority())
	{
		TryBindEvents();
		ServerTick(DeltaTime);
	}
	TickLocalEffects();
}

void UEvaJobComponent::ServerTick(float DeltaTime)
{
	using namespace TTMEvaJobLocal;

	UWorld* World = GetWorld();
	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!World || !Damage || Jobs.Num() != ShipDamage::ZoneCount)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();

	for (int32 Index = 0; Index < Jobs.Num(); ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const FShipZoneNetState State = Damage->GetZoneState(Zone);

		// Progress belongs to the state it was made on: a new hit (or a debug set) clears it and knocks a plate off
		if (Jobs[Index].ForState != State.State)
		{
			if (Jobs[Index].bPlateSeated)
			{
				ServerReleasePlate(Zone, State.State != EShipZoneState::Fixed, TEXT("the zone was hit"));
			}
			ServerEndUsesOn(Zone, TEXT("zone state changed"));
			Jobs[Index].ClearProgress();
			Jobs[Index].ForState = State.State;
			MarkJobsDirty();
		}
		// Junk: strokes on a piece that is gone are dropped
		if (Zone == EShipDamageZone::Nose && Jobs[Index].ForJunk != State.JunkMask)
		{
			int32 BitCount = 0;
			const uint8* Bits = TTMEvaJobs::GetJunkBits(BitCount);
			for (int32 Bit = 0; Bit < BitCount; ++Bit)
			{
				if ((State.JunkMask & Bits[Bit]) == 0)
				{
					Jobs[Index].SetStrokes(Bits[Bit], 0);
				}
			}
			Jobs[Index].ForJunk = State.JunkMask;
			MarkJobsDirty();
		}

		// The seated plate: still there? The solo clamps bite after SoloClampSeconds
		FEvaZoneJobNetState& Job = Jobs[Index];
		if (Job.bPlateSeated)
		{
			ARepairTool* Plate = Job.SeatedPlate;
			if (!IsValid(Plate) || Plate->IsLost() || Plate->IsUsedUp())
			{
				ServerReleasePlate(Zone, false, TEXT("the plate is gone"));
			}
			else if (!Job.bPlateClamped && Job.PlateSeatedTime >= 0.0 && Now - Job.PlateSeatedTime >= Tuning.SoloClampSeconds)
			{
				Job.bPlateClamped = true;
				TTMEvaPhysicsBridge::ClampPlate(Plate, Zone, true);
				ServerStep(Zone, EEvaJobStepKind::PlateClamped, nullptr);
				UE_LOG(LogEVA, Log, TEXT("[EVA] %s: the plate's clamps bite."), ShipDamage::GetZoneId(Zone));
			}
		}
	}

	// The holds: the scrape's drag and the pry's leverage
	TArray<bool> Prying;
	Prying.Init(false, Jobs.Num());
	TArray<float> PryRate;
	PryRate.Init(0.0f, Jobs.Num());
	for (auto It = LockedUses.CreateIterator(); It; ++It)
	{
		const APlayerController* PC = It->Key.Get();
		if (!PC)
		{
			It.RemoveCurrent();
			continue;
		}
		FLockedJobUse& Lock = It->Value;
		const FRotator Rotation = PC->GetControlRotation();
		if (Lock.Step == EEvaJobStep::Scrape)
		{
			Lock.SweepDeg += FMath::RadiansToDegrees(Lock.LastRotation.Quaternion().AngularDistance(Rotation.Quaternion()));
		}
		Lock.LastRotation = Rotation;
		if (Lock.Step != EEvaJobStep::Pry)
		{
			continue;
		}
		const ACharacter* Character = Cast<ACharacter>(PC->GetPawn());
		const bool bLeverage = TTMEvaPhysicsBridge::HasToolLeverage(Character);
		const bool bPulling = EvaJobPitch(PC) <= Lock.StartPitch - Tuning.PryPullDownDeg;
		const int32 Index = EvaJobIndex(Lock.Zone);
		// F6e: each pull that bites kicks a floating prier back (STATION HOLD soaks it)
		const bool bBiting = bLeverage && bPulling;
		if (bBiting && !Lock.bWasPulling)
		{
			ServerToolRecoil(Lock.Zone, PC, TEXT("pry pull"));
		}
		Lock.bWasPulling = bBiting;
		if (bLeverage && bPulling && Jobs.IsValidIndex(Index))
		{
			Prying[Index] = true;
			const float Rate = (HasHelper(Lock.Zone, Character) ? Tuning.TwoPersonSpeedUp : 1.0f) / FMath::Max(0.1f, Tuning.PrySeconds);
			PryRate[Index] = FMath::Max(PryRate[Index], Rate);
		}
	}
	for (int32 Index = 0; Index < Jobs.Num(); ++Index)
	{
		FEvaZoneJobNetState& Job = Jobs[Index];
		if (Job.bPrying != Prying[Index])
		{
			Job.bPrying = Prying[Index];
			MarkJobsDirty();
		}
		if (!Prying[Index] || Job.PryProgress >= 1.0f)
		{
			continue;
		}
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const float Before = Job.PryProgress;
		Job.PryProgress = FMath::Min(1.0f, Job.PryProgress + DeltaTime * PryRate[Index]);
		if (Job.PryProgress >= 1.0f)
		{
			Job.bPrying = false;
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s: pried straight; now the bolts."), ShipDamage::GetZoneId(Zone));
			ServerStep(Zone, EEvaJobStepKind::PryDone, nullptr);
			ServerEndUsesOn(Zone, TEXT("pried straight"));
		}
		else if (FMath::FloorToInt(Before / EvaJobPryNetStep) != FMath::FloorToInt(Job.PryProgress / EvaJobPryNetStep))
		{
			MarkJobsDirty();
		}
	}
}

void UEvaJobComponent::ServerToolRecoil(EShipDamageZone Zone, const APlayerController* User, const TCHAR* Why) const
{
	ACharacter* Character = User ? Cast<ACharacter>(User->GetPawn()) : nullptr;
	if (!Character || !HasServerAuthority())
	{
		return;
	}
	// Away from the work: from the job point to the spacewalker (the view's back as a fallback)
	const AEvaOuterJobPoint* Point = FindJobPoint(Zone);
	FVector Away = Point ? Character->GetActorLocation() - Point->GetActorLocation() : FVector::ZeroVector;
	if (Away.IsNearlyZero())
	{
		Away = -User->GetControlRotation().Vector();
	}
	TTMEvaPhysicsBridge::ApplyToolRecoil(Character, Away, Why);
}

// ---- Every machine: one-shots, PA, prediction ----

void UEvaJobComponent::TickLocalEffects()
{
	using namespace TTMEvaJobLocal;

	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !bSeenSerials)
	{
		return;
	}
	if (SeenStepSerial.Num() != Jobs.Num())
	{
		SeenStepSerial.SetNum(Jobs.Num());
		for (int32 Index = 0; Index < Jobs.Num(); ++Index)
		{
			SeenStepSerial[Index] = Jobs[Index].StepSerial;
		}
	}
	const double Now = World->GetTimeSeconds();
	const int32 LocalId = EvaJobLocalPlayerId(World);
	for (int32 Index = 0; Index < Jobs.Num(); ++Index)
	{
		const FEvaZoneJobNetState& Job = Jobs[Index];
		if (Job.StepSerial == SeenStepSerial[Index])
		{
			continue;
		}
		SeenStepSerial[Index] = Job.StepSerial;
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const EEvaJobStepKind Kind = Job.LastStep;

		// This machine already played the swing's clang, the rivet gun or the scrape when Use was pressed
		const bool bPredictable = Kind == EEvaJobStepKind::Hit || Kind == EEvaJobStepKind::Rivet || Kind == EEvaJobStepKind::Stroke;
		const bool bPredicted = bPredictable && LocalId != INDEX_NONE && Job.LastStepPlayerId == LocalId
			&& PredictedAt.IsValidIndex(Index) && Now - PredictedAt[Index] <= EvaJobPredictWindowSeconds;
		const AEvaOuterJobPoint* Point = FindJobPoint(Zone);
		if (Point && !bPredicted)
		{
			FVector At = FVector::ZeroVector;
			if (Job.SeatedPlate && (Kind == EEvaJobStepKind::Rivet || Kind == EEvaJobStepKind::PlateSeated || Kind == EEvaJobStepKind::PlateClamped))
			{
				At = Job.SeatedPlate->GetActorLocation();
			}
			Point->PlayStepEffects(Kind, Job.DoneFixedBy, At);
		}

		// Gibby's lines (every machine, local)
		UShipPASubsystem* PA = UShipPASubsystem::Get(this);
		if (!PA)
		{
			continue;
		}
		const FText* Line = nullptr;
		if (Kind == EEvaJobStepKind::Fixed)
		{
			switch (Job.DoneFixedBy)
			{
			case EShipZoneFixedBy::BangedOut:	Line = &PABangedOut; break;
			case EShipZoneFixedBy::Riveted:		Line = &PARiveted; break;
			case EShipZoneFixedBy::Bolted:		Line = &PABolted; break;
			case EShipZoneFixedBy::Reseated:	Line = &PAReseated; break;
			default:							break;
			}
		}
		else if (Kind == EEvaJobStepKind::JunkCleared && Job.LastJunkLeft == 0)
		{
			Line = &PAWindshieldClear;
		}
		if (Line && !Line->IsEmpty())
		{
			PA->Announce(PASpeaker, *Line, TTMEva::LoadEvaSfx(TEXT("SFX_PAChime")), Tuning.PASeconds);
		}
	}
}

void UEvaJobComponent::PredictLocalUse(EShipDamageZone Zone, APlayerController* User)
{
	using namespace TTMEvaJobLocal;

	const UWorld* World = GetWorld();
	const int32 Index = EvaJobIndex(Zone);
	if (!World || !User || !User->IsLocalController() || !PredictedAt.IsValidIndex(Index))
	{
		return;
	}
	uint8 JunkBit = 0;
	const EEvaJobStep Step = GetStepFor(Zone, User, JunkBit);
	if (!GetRefusal(Zone, Step, User, JunkBit).IsEmpty())
	{
		return;
	}
	const AEvaOuterJobPoint* Point = FindJobPoint(Zone);
	if (!Point)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	EEvaJobStepKind Kind = EEvaJobStepKind::None;
	FVector At = FVector::ZeroVector;
	switch (Step)
	{
	case EEvaJobStep::Hit:
		// A swing faster than the cooldown still clangs here; the server counts only the paced ones
		Kind = EEvaJobStepKind::Hit;
		LocalPredictHitAt[Index] = Now;
		break;
	case EEvaJobStep::Rivet:
		Kind = EEvaJobStepKind::Rivet;
		At = GetJob(Zone).SeatedPlate ? GetJob(Zone).SeatedPlate->GetActorLocation() : FVector::ZeroVector;
		break;
	case EEvaJobStep::Scrape:
		Kind = EEvaJobStepKind::Stroke;
		if (const AShipNoseZoneActor* Nose = Cast<AShipNoseZoneActor>(AShipDamageZoneActor::FindZoneActor(this, EShipDamageZone::Nose)))
		{
			At = Nose->GetJunkScrapeWorldLocation(JunkBit);
		}
		break;
	default:
		return;
	}
	PredictedAt[Index] = Now;
	Point->PlayStepEffects(Kind, EShipZoneFixedBy::None, At);
}

// ---- HUD ----

FString UEvaJobComponent::BuildNextStepHint(const APlayerController* PC)
{
	const UEvaJobComponent* Self = Get(PC);
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Self || !Pawn || Self->IsRepairFrozen())
	{
		return FString();
	}
	const FEvaJobTuning& T = Self->Tuning;
	TArray<FString> Parts;
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const FEvaZoneJobNetState& Job = Self->GetJob(Zone);
		const EEvaJobStep Step = Self->GetStep(Zone);
		const FString Name = ShipDamage::GetZoneId(Zone);
		switch (Step)
		{
		case EEvaJobStep::Hit:			Parts.Add(FString::Printf(TEXT("%s dent %d/%d (mallet)"), *Name, Job.Hits, T.DentHits)); break;
		case EEvaJobStep::PlacePlate:	Parts.Add(FString::Printf(TEXT("%s: bring a hull plate"), *Name)); break;
		case EEvaJobStep::HoldPlate:	Parts.Add(FString::Printf(TEXT("%s: hold the plate on (clamps)"), *Name)); break;
		case EEvaJobStep::Rivet:		Parts.Add(FString::Printf(TEXT("%s rivets %d/%d (rivet gun)"), *Name, Job.Rivets, T.Rivets)); break;
		case EEvaJobStep::Pry:			Parts.Add(FString::Printf(TEXT("%s bent: pry %d%% (pry bar)"), *Name, FMath::RoundToInt(Job.PryProgress * 100.0f))); break;
		case EEvaJobStep::Bolt:			Parts.Add(FString::Printf(TEXT("%s bolts %d/%d (wrench)"), *Name, Job.Bolts, Zone == EShipDamageZone::Antenna ? T.DishBolts : T.PodBolts)); break;
		case EEvaJobStep::CatchDish:	Parts.Add(TEXT("Antenna: plug the dish back in")); break;
		default:						break;
		}
		// The nose's junk is listed beside its own job
		if (Zone == EShipDamageZone::Nose)
		{
			const UShipDamageComponent* Damage = UShipDamageComponent::Get(PC);
			const int32 Junk = Damage ? FMath::CountBits(Damage->GetZoneState(Zone).JunkMask) : 0;
			if (Junk > 0)
			{
				Parts.Add(FString::Printf(TEXT("Nose junk %d left (scraper)"), Junk));
			}
		}
	}
	if (Parts.Num() == 0)
	{
		return FString();
	}
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Pawn);
	const bool bOutside = TTMEvaPhysicsBridge::IsOutside(Cast<ACharacter>(Pawn));
	if (!bOutside && !(Suit && Suit->IsSuited()))
	{
		return FString::Printf(TEXT("Outside jobs: %d (suit up in the hold)"), Parts.Num());
	}
	return TEXT("Outside: ") + FString::Join(Parts, TEXT("  |  "));
}

bool UEvaJobComponent::GetLocalToolMarker(const APlayerController* PC, FVector& OutWorldLocation, FText& OutLabel)
{
	const UEvaJobComponent* Self = Get(PC);
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const ARepairTool* Held = ARepairTool::GetHeldTool(Pawn);
	if (!Self || !Pawn || !Held || Self->IsRepairFrozen())
	{
		return false;
	}
	const FVector Eyes = Pawn->GetPawnViewLocation();
	double BestDistSq = FMath::Square(static_cast<double>(Self->Tuning.ReachCm));
	bool bFound = false;
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		uint8 JunkBit = 0;
		EEvaJobStep Step = Self->GetStepFor(Zone, PC, JunkBit);
		// The plate in hand marks where it goes; the rivet gun marks a plate still waiting for its clamps too
		if (Step == EEvaJobStep::HoldPlate && Held->GetToolKind() == ERepairToolKind::RivetGun)
		{
			Step = EEvaJobStep::Rivet;
		}
		ERepairToolKind Needed = ERepairToolKind::Wrench;
		if (!TTMEvaJobs::GetToolForStep(Step, Needed) || Needed != Held->GetToolKind())
		{
			continue;
		}
		FVector At;
		if (Step == EEvaJobStep::Scrape)
		{
			const AShipNoseZoneActor* Nose = Cast<AShipNoseZoneActor>(AShipDamageZoneActor::FindZoneActor(PC, EShipDamageZone::Nose));
			if (!Nose || JunkBit == 0)
			{
				continue;
			}
			At = Nose->GetJunkScrapeWorldLocation(JunkBit);
		}
		else
		{
			FTransform Job;
			if (!Self->GetJobPointWorldTransform(Zone, Job))
			{
				continue;
			}
			At = Job.GetLocation();
		}
		const double DistSq = FVector::DistSquared(Eyes, At);
		if (DistSq > BestDistSq)
		{
			continue;
		}
		BestDistSq = DistSq;
		bFound = true;
		OutWorldLocation = At;
		const FEvaZoneJobNetState& Job = Self->GetJob(Zone);
		const FText Tool = TTMEvaJobs::GetToolMarkerText(Needed);
		switch (Step)
		{
		case EEvaJobStep::Hit:		OutLabel = FText::Format(LOCTEXT("MarkHit", "{0} {1}/{2}"), Tool, static_cast<int32>(Job.Hits), Self->Tuning.DentHits); break;
		case EEvaJobStep::Rivet:	OutLabel = FText::Format(LOCTEXT("MarkRivet", "{0} {1}/{2}"), Tool, static_cast<int32>(Job.Rivets), Self->Tuning.Rivets); break;
		case EEvaJobStep::Scrape:	OutLabel = FText::Format(LOCTEXT("MarkScrape", "{0} {1}/{2}"), Tool, static_cast<int32>(Job.GetStrokes(JunkBit)), Self->Tuning.StrokesPerPiece); break;
		case EEvaJobStep::Pry:		OutLabel = FText::Format(LOCTEXT("MarkPry", "{0} {1}%"), Tool, FMath::RoundToInt(Job.PryProgress * 100.0f)); break;
		case EEvaJobStep::Bolt:		OutLabel = FText::Format(LOCTEXT("MarkBolt", "{0} {1}/{2}"), Tool, static_cast<int32>(Job.Bolts),
										Zone == EShipDamageZone::Antenna ? Self->Tuning.DishBolts : Self->Tuning.PodBolts); break;
		default:					OutLabel = Tool; break;
		}
	}
	return bFound;
}

FString UEvaJobComponent::BuildWristJobText(const APawn* Pawn)
{
	const UEvaJobComponent* Self = Get(Pawn);
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Self || !PC || Self->IsRepairFrozen())
	{
		return FString();
	}
	const FVector Eyes = Pawn->GetPawnViewLocation();
	double BestDistSq = FMath::Square(static_cast<double>(Self->Tuning.ReachCm + TTMEvaJobLocal::EvaJobReachSlackCm));
	FString Best;
	for (int32 Index = 0; Index < ShipDamage::ZoneCount; ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		FTransform JobPoint;
		if (!Self->GetJobPointWorldTransform(Zone, JobPoint))
		{
			continue;
		}
		const double DistSq = FVector::DistSquared(Eyes, JobPoint.GetLocation());
		uint8 JunkBit = 0;
		const EEvaJobStep Step = Self->GetStepFor(Zone, PC, JunkBit);
		if (DistSq > BestDistSq || Step == EEvaJobStep::None)
		{
			continue;
		}
		const FEvaZoneJobNetState& Job = Self->GetJob(Zone);
		const FEvaJobTuning& T = Self->Tuning;
		FString Text;
		switch (Step)
		{
		case EEvaJobStep::Hit:			Text = FString::Printf(TEXT("DENT %d/%d"), Job.Hits, T.DentHits); break;
		case EEvaJobStep::PlacePlate:	Text = TEXT("NEEDS A PLATE"); break;
		case EEvaJobStep::HoldPlate:
		{
			// The plate in your own hands: say how to let go (Grab here would grip a rail and keep it)
			const AToTheMoonCharacter* Own = Cast<AToTheMoonCharacter>(Pawn);
			const bool bHolding = Own && Job.SeatedPlate && Job.SeatedPlate->GetHolderPawn() == Own;
			Text = bHolding ? FString::Printf(TEXT("HOLD IT ON TILL THE CLAMPS BITE, OR [%s] LET GO"), *Own->GetThrowKeyLabel().ToString())
				: FString(TEXT("CLAMPS..."));
			break;
		}
		case EEvaJobStep::Rivet:		Text = FString::Printf(TEXT("RIVET %d/%d"), Job.Rivets, T.Rivets); break;
		case EEvaJobStep::Scrape:		Text = JunkBit ? FString::Printf(TEXT("JUNK %s %d/%d"), TTMEvaJobs::GetJunkId(JunkBit), Job.GetStrokes(JunkBit), T.StrokesPerPiece) : TEXT("JUNK"); break;
		case EEvaJobStep::Pry:			Text = FString::Printf(TEXT("PRY %d%%"), FMath::RoundToInt(Job.PryProgress * 100.0f)); break;
		case EEvaJobStep::Bolt:			Text = FString::Printf(TEXT("BOLTS %d/%d"), Job.Bolts, Zone == EShipDamageZone::Antenna ? T.DishBolts : T.PodBolts); break;
		case EEvaJobStep::CatchDish:	Text = TEXT("PLUG THE DISH IN"); break;
		case EEvaJobStep::PatchInsideFirst: Text = TEXT("HOLED: PATCH INSIDE"); break;
		default:						break;
		}
		if (!Text.IsEmpty())
		{
			BestDistSq = DistSq;
			Best = Text;
		}
	}
	return Best;
}

// ---- Debug ----

void UEvaJobComponent::RunDebugCommand(APlayerController* From, const FString& Args, TArray<FString>& OutLines)
{
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!HasServerAuthority() || !Damage)
	{
		OutLines.Add(TEXT("no damage state."));
		return;
	}
	TArray<FString> Words;
	Args.TrimStartAndEnd().ParseIntoArrayWS(Words);
	if (Words.Num() == 0)
	{
		OutLines.Add(TEXT("usage: EvaJob <Zone|Junk> [seat]. Zones: Nose, CabinPort, CabinStarboard, CargoHold, EngineBay, ThrusterLeft, ThrusterRight, Antenna."));
		GetDebugLines(OutLines);
		return;
	}
	if (Words[0].Equals(TEXT("Junk"), ESearchCase::IgnoreCase))
	{
		const uint8 Mask = Damage->GetZoneState(EShipDamageZone::Nose).JunkMask;
		int32 BitCount = 0;
		const uint8* Bits = TTMEvaJobs::GetJunkBits(BitCount);
		for (int32 Index = 0; Index < BitCount; ++Index)
		{
			if (Mask & Bits[Index])
			{
				Damage->ClearNoseJunkPiece(Bits[Index], TEXT("EvaJob"));
			}
		}
		const int32 Index = TTMEvaJobLocal::EvaJobIndex(EShipDamageZone::Nose);
		if (Jobs.IsValidIndex(Index) && Mask != 0)
		{
			Jobs[Index].LastJunkLeft = 0;
			ServerStep(EShipDamageZone::Nose, EEvaJobStepKind::JunkCleared, From);
		}
		OutLines.Add(FString::Printf(TEXT("scraped %d junk piece(s) off the windshield."), FMath::CountBits(Mask)));
		return;
	}
	EShipDamageZone Zone;
	if (!ShipDamage::ParseZone(Words[0], Zone))
	{
		OutLines.Add(FString::Printf(TEXT("unknown zone \"%s\"."), *Words[0]));
		return;
	}
	const EShipZoneState State = Damage->GetZoneState(Zone).State;
	const int32 Index = TTMEvaJobLocal::EvaJobIndex(Zone);

	// "seat": the nearest free hull plate onto the seat (held there by the lock, as the clamps would)
	if (Words.Num() > 1 && Words[1].Equals(TEXT("seat"), ESearchCase::IgnoreCase))
	{
		FTransform Seat;
		if (State != EShipZoneState::Patched || !GetPlateSeatWorldTransform(Zone, Seat))
		{
			OutLines.Add(FString::Printf(TEXT("%s is %s: a plate only seats on a Patched hull zone with a job point."), ShipDamage::GetZoneId(Zone), ShipDamage::GetStateId(Zone, State)));
			return;
		}
		AEvaHullPlateTool* Best = nullptr;
		double BestDistSq = TNumericLimits<double>::Max();
		for (TActorIterator<AEvaHullPlateTool> It(GetWorld()); It; ++It)
		{
			if (!It->IsLost() && !It->IsUsedUp() && !IsPlateSeatedOnAJob(*It))
			{
				const double DistSq = FVector::DistSquared(It->GetActorLocation(), Seat.GetLocation());
				if (DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					Best = *It;
				}
			}
		}
		if (!Best)
		{
			OutLines.Add(TEXT("no free hull plate in the level (is the rack placed, with AEvaHullPlateTool as its PlateClass?)."));
			return;
		}
		Best->SecureAt(Seat);
		const EEvaPlateSeatAnswer Answer = ServerTrySeatPlate(Zone, Best, From ? From->GetPawn() : nullptr);
		OutLines.Add(FString::Printf(TEXT("%s seated on %s: %s."), *Best->GetName(), ShipDamage::GetZoneId(Zone),
			Answer == EEvaPlateSeatAnswer::Seat ? TEXT("seated, clamps next") : TEXT("refused")));
		return;
	}

	EShipZoneFixedBy FixedBy = EShipZoneFixedBy::None;
	switch (State)
	{
	case EShipZoneState::Dented:	FixedBy = EShipZoneFixedBy::BangedOut; break;
	case EShipZoneState::Patched:	FixedBy = EShipZoneFixedBy::Riveted; break;
	case EShipZoneState::Holed:
		if (!ShipDamage::IsPartZone(Zone))
		{
			OutLines.Add(FString::Printf(TEXT("%s is holed: no outside job yet (patch it inside first; RepairJob or ShipDamage %s Patched)."),
				ShipDamage::GetZoneId(Zone), ShipDamage::GetZoneId(Zone)));
			return;
		}
		FixedBy = Zone == EShipDamageZone::Antenna ? EShipZoneFixedBy::Reseated : EShipZoneFixedBy::Bolted;
		break;
	default:
		OutLines.Add(FString::Printf(TEXT("%s is %s: nothing to do outside%s."), ShipDamage::GetZoneId(Zone), ShipDamage::GetStateId(Zone, State),
			Zone == EShipDamageZone::Nose ? TEXT(" (EvaJob Junk for the windshield junk)") : TEXT("")));
		return;
	}
	if (Jobs.IsValidIndex(Index) && Jobs[Index].bPlateSeated)
	{
		ARepairTool* Plate = Jobs[Index].SeatedPlate;
		ServerReleasePlate(Zone, false, TEXT("EvaJob"));
		if (Plate && FixedBy == EShipZoneFixedBy::Riveted)
		{
			Plate->SetUsedUp(true, TEXT("riveted (EvaJob)"));
		}
	}
	ServerFinishJob(Zone, FixedBy, From);
	OutLines.Add(FString::Printf(TEXT("%s fixed from outside (%s)."), ShipDamage::GetZoneId(Zone), ShipDamage::GetFixedById(FixedBy)));
}

void UEvaJobComponent::GetDebugLines(TArray<FString>& OutLines) const
{
	bool bAny = false;
	for (int32 Index = 0; Index < Jobs.Num(); ++Index)
	{
		const EShipDamageZone Zone = ShipDamage::ZoneFromIndex(Index);
		const FEvaZoneJobNetState& Job = Jobs[Index];
		const EEvaJobStep Step = GetStep(Zone);
		if (Step == EEvaJobStep::None && Job.Hits == 0 && Job.Rivets == 0 && Job.Bolts == 0 && Job.PryProgress <= 0.0f)
		{
			continue;
		}
		bAny = true;
		OutLines.Add(FString::Printf(TEXT("Job %s: step %d hits %d rivets %d%s%s bolts %d pry %.0f%%%s%s strokes %d/%d/%d serial %d"),
			ShipDamage::GetZoneId(Zone), static_cast<int32>(Step), Job.Hits, Job.Rivets,
			Job.bPlateSeated ? TEXT(" plate") : TEXT(""), Job.bPlateClamped ? TEXT(" clamped") : TEXT(""),
			Job.Bolts, Job.PryProgress * 100.0f, Job.bPrying ? TEXT(" PRYING") : TEXT(""), Job.bDishSeated ? TEXT(" dish in") : TEXT(""),
			Job.StrokesTray, Job.StrokesTape, Job.StrokesFoil, Job.StepSerial));
	}
	if (!bAny)
	{
		OutLines.Add(TEXT("Outside jobs: none."));
	}
}

#undef LOCTEXT_NAMESPACE
