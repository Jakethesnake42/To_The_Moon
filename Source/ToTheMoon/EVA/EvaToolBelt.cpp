// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaToolBelt.h"
#include "EVA/EvaJobPhysics.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPerf.h"
#include "Repair/RepairTool.h"
#include "Repair/RepairSfxSubsystem.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Flight/FlightDeckAssets.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

namespace TTMEvaToolBeltLocal
{
	/** A tool outside the ship this long (s) while its wearer is aboard is brought in (a tool following through the hatch
	 *  takes less). */
	constexpr double EvaBeltTrailingBringInSeconds = 0.5;

	/** Server: a clipped tool's copies may differ (the owner's dangles from its predicted belt): grabs get more room. */
	void EvaBeltSetGrabTolerance(ARepairTool* Tool, bool bClipped)
	{
		if (UGrabbableComponent* Grabbable = Tool ? Tool->GetGrabbable() : nullptr)
		{
			Grabbable->SetServerGrabToleranceCm(bClipped ? UEvaPhysicsSettings::GetJobTuning().LanyardServerGrabToleranceCm : 0.0f);
		}
	}

	/** Inside the ship's interior or the airlock room (any flight phase, docked included). */
	bool EvaBeltIsAboard(const UObject* WorldContextObject, const FVector& WorldPoint)
	{
		const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(WorldContextObject);
		return (Interior && Interior->ContainsPoint(WorldPoint)) || TTMEvaAccess::IsInAirlockRoom(WorldContextObject, WorldPoint);
	}

	/** The tool's physics body (its root mesh). */
	UPrimitiveComponent* EvaBeltToolBody(const ARepairTool* Tool)
	{
		return Tool ? Tool->GetCrateMesh() : nullptr;
	}

	/**
	 *  The cord as a maximum-length tether, velocity level (the hose rule's math, with the belt's own speed): past the
	 *  end, the outward speed relative to the belt is taken away (a little bounce) and the tool is pulled back by the
	 *  overshoot; the swing round the belt dies away; the tool turns to hang from its cord. Nothing under the length.
	 */
	void EvaBeltApplyCordPull(UPrimitiveComponent* Body, const FVector& Anchor, const FVector& AnchorVelocity, const FVector& CordEnd,
		float LengthCm, float DeltaTime, const FEvaJobPhysicsTuning& Tuning)
	{
		const FVector FromAnchor = CordEnd - Anchor;
		const float Distance = FromAnchor.Size();
		if (Distance <= LengthCm || Distance < KINDA_SMALL_NUMBER)
		{
			return;
		}
		const FVector Out = FromAnchor / Distance;
		const float Overshoot = Distance - LengthCm;

		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		const FVector Relative = Velocity - AnchorVelocity;
		const float OutSpeed = FVector::DotProduct(Relative, Out);
		float WantedOutSpeed = -FMath::Min(Overshoot * Tuning.LanyardPullGain, Tuning.LanyardMaxPullSpeedCmS);
		if (OutSpeed > 0.0f)
		{
			WantedOutSpeed = FMath::Min(WantedOutSpeed, -Tuning.LanyardCatchBounce * OutSpeed);
		}
		// The take-up never runs faster than the cap, the catch's bounce included
		WantedOutSpeed = FMath::Max(WantedOutSpeed, -Tuning.LanyardMaxPullSpeedCmS);
		FVector NewRelative = Relative;
		if (OutSpeed > WantedOutSpeed)
		{
			NewRelative += Out * (WantedOutSpeed - OutSpeed);
		}
		const FVector Swing = NewRelative - Out * FVector::DotProduct(NewRelative, Out);
		NewRelative -= Swing * (1.0f - FMath::Exp(-Tuning.LanyardSwingDampingPerSecond * DeltaTime));
		Body->WakeAllRigidBodies();
		Body->SetPhysicsLinearVelocity(AnchorVelocity + NewRelative);

		// Hang from the cord: turn the arm from the centre of mass to the cord's end toward the belt
		if (Tuning.LanyardHangTurnPerSecond <= 0.0f)
		{
			return;
		}
		const FVector Arm = CordEnd - Body->GetCenterOfMass();
		const float ArmLength = Arm.Size();
		if (ArmLength < 2.0f)
		{
			return;
		}
		const FVector ArmDir = Arm / ArmLength;
		const FVector Want = -Out;
		const FVector Cross = FVector::CrossProduct(ArmDir, Want);
		const float SinAngle = Cross.Size();
		const float Angle = FMath::Atan2(SinAngle, FVector::DotProduct(ArmDir, Want));
		const FVector TargetSpin = SinAngle > 1.0e-3f ? Cross / SinAngle * (Angle * Tuning.LanyardHangTurnPerSecond) : FVector::ZeroVector;
		const FVector Spin = Body->GetPhysicsAngularVelocityInRadians();
		const float Blend = 1.0f - FMath::Exp(-Tuning.LanyardHangTurnPerSecond * DeltaTime);
		const FVector NewSpin = (Spin + (TargetSpin - Spin) * Blend).GetClampedToMaxSize(FMath::DegreesToRadians(Tuning.LanyardMaxSpinDegS));
		Body->SetPhysicsAngularVelocityInRadians(NewSpin);
	}

	/** The drawn cord's sag (cm) for a cord of Length spanning Distance (a parabola of the same length). */
	float EvaBeltCordSag(float Distance, float Length)
	{
		if (Distance >= Length)
		{
			return 0.0f;
		}
		const float Parabola = FMath::Sqrt(FMath::Max(3.0f * Distance * (Length - Distance) / 8.0f, 0.0f));
		return FMath::Min(FMath::Max(Parabola, (Length - Distance) * 0.3f), Length * 0.5f);
	}
}

UEvaToolBeltComponent::UEvaToolBeltComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Before physics: the cord's velocity change is in this frame's step, and the drawn cord reads the poses after the
	// previous step (a frame behind the tool at most: invisible at dangle speeds)
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(true);
	CordMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tool_LanyardCoil")));
}

void UEvaToolBeltComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvaToolBeltComponent, Clipped);
}

UEvaToolBeltComponent* UEvaToolBeltComponent::Get(const AActor* Pawn)
{
	return Pawn ? Pawn->FindComponentByClass<UEvaToolBeltComponent>() : nullptr;
}

UEvaToolBeltComponent* UEvaToolBeltComponent::FindBeltOf(const AActor* Tool)
{
	const UEvaJobPhysicsSubsystem* Subsystem = Tool ? UEvaJobPhysicsSubsystem::Get(Tool) : nullptr;
	return Subsystem ? Subsystem->FindBeltOf(Tool) : nullptr;
}

bool UEvaToolBeltComponent::IsClipped(const AActor* Tool) const
{
	if (!Tool)
	{
		return false;
	}
	for (const TObjectPtr<ARepairTool>& Entry : Clipped)
	{
		if (Entry.Get() == Tool)
		{
			return true;
		}
	}
	return false;
}

APawn* UEvaToolBeltComponent::GetPawn() const
{
	return Cast<APawn>(GetOwner());
}

bool UEvaToolBeltComponent::IsLocallyOwned() const
{
	const APawn* Pawn = GetPawn();
	return Pawn && Pawn->IsLocallyControlled();
}

float UEvaToolBeltComponent::GetRoundTripSeconds() const
{
	const APawn* Pawn = GetPawn();
	const APlayerState* State = Pawn ? Pawn->GetPlayerState() : nullptr;
	return State ? FMath::Clamp(State->GetPingInMilliseconds() * 0.001f, 0.05f, 0.5f) : 0.1f;
}

FVector UEvaToolBeltComponent::GetBeltPointWorld() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	UStaticMeshComponent* Part = BeltPart.Get();
	const UWorld* World = GetWorld();
	if (!Part && !Tuning.LanyardBeltSocket.IsNone() && World && World->GetTimeSeconds() >= NextBeltPartScanTime)
	{
		// The suit belt is a static mesh part on the pawn (gameplay's suit art); look again every 2 s while missing
		NextBeltPartScanTime = World->GetTimeSeconds() + 2.0;
		TInlineComponentArray<UStaticMeshComponent*> Parts(Owner);
		for (UStaticMeshComponent* Candidate : Parts)
		{
			if (Candidate && Candidate->DoesSocketExist(Tuning.LanyardBeltSocket))
			{
				BeltPart = Candidate;
				Part = Candidate;
				break;
			}
		}
	}
	if (Part)
	{
		return Part->GetSocketLocation(Tuning.LanyardBeltSocket);
	}
	return Owner->GetActorTransform().TransformPosition(Tuning.LanyardBeltOffset);
}

FVector UEvaToolBeltComponent::GetLanyardPointWorld(const AActor* Tool)
{
	if (!Tool)
	{
		return FVector::ZeroVector;
	}
	const FName Socket = UEvaPhysicsSettings::GetJobTuning().LanyardToolSocket;
	const ACargoCrate* Crate = Cast<ACargoCrate>(Tool);
	const UStaticMeshComponent* Mesh = Crate ? Crate->GetCrateMesh() : nullptr;
	if (Mesh && !Socket.IsNone() && Mesh->DoesSocketExist(Socket))
	{
		return Mesh->GetSocketLocation(Socket);
	}
	return Tool->GetActorLocation();
}

// ---------------------------------------------------------------------------------------------------------------------
// Clip and unclip (server)

bool UEvaToolBeltComponent::ServerClip(ARepairTool* Tool, const TCHAR* Why)
{
	AActor* Owner = GetOwner();
	if (!Tool || !Owner || !Owner->HasAuthority())
	{
		return false;
	}
	if (IsClipped(Tool))
	{
		return true;
	}
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	if (Clipped.Num() >= Tuning.MaxLanyardsPerBelt)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s's belt is full (%d); %s stays unclipped."),
			*GetNameSafe(Owner), Clipped.Num(), *Tool->GetName());
		return false;
	}
	if (UEvaToolBeltComponent* Other = FindBeltOf(Tool); Other && Other != this)
	{
		Other->ServerUnclip(Tool, TEXT("taken by another spacewalker"));
	}
	Clipped.Add(Tool);
	TTMEvaToolBeltLocal::EvaBeltSetGrabTolerance(Tool, true);
	RefreshBindings();
	Owner->ForceNetUpdate();
	UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s clipped to %s's belt (%s)."), *Tool->GetName(), *GetNameSafe(Owner), Why ? Why : TEXT(""));
	return true;
}

bool UEvaToolBeltComponent::ServerUnclip(ARepairTool* Tool, const TCHAR* Why)
{
	AActor* Owner = GetOwner();
	if (!Tool || !Owner || !Owner->HasAuthority())
	{
		return false;
	}
	const int32 Removed = Clipped.RemoveAll([Tool](const TObjectPtr<ARepairTool>& Entry) { return Entry.Get() == Tool; });
	if (Removed == 0)
	{
		return false;
	}
	TTMEvaToolBeltLocal::EvaBeltSetGrabTolerance(Tool, false);
	RefreshBindings();
	Owner->ForceNetUpdate();
	UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s unclipped from %s's belt (%s)."), *Tool->GetName(), *GetNameSafe(Owner), Why ? Why : TEXT(""));
	return true;
}

void UEvaToolBeltComponent::ServerUnclipAll(const TCHAR* Why)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Clipped.Num() == 0)
	{
		return;
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s's belt unclips %d tool%s (%s)."), *GetNameSafe(Owner), Clipped.Num(),
		Clipped.Num() == 1 ? TEXT("") : TEXT("s"), Why ? Why : TEXT(""));
	for (const TObjectPtr<ARepairTool>& Tool : Clipped)
	{
		TTMEvaToolBeltLocal::EvaBeltSetGrabTolerance(Tool.Get(), false);
	}
	Clipped.Reset();
	RefreshBindings();
	Owner->ForceNetUpdate();
}

void UEvaToolBeltComponent::ServerUpdateClips()
{
	APawn* Pawn = GetPawn();
	if (!Pawn)
	{
		return;
	}
	const bool bSuited = TTMEvaAccess::IsSuited(Pawn);

	bool bChanged = false;
	for (int32 Index = Clipped.Num() - 1; Index >= 0; --Index)
	{
		const ARepairTool* Tool = Clipped[Index];
		const TCHAR* Why = nullptr;
		if (!IsValid(Tool))
		{
			Why = TEXT("gone");
		}
		else if (Tool->IsLost())
		{
			Why = TEXT("lost");
		}
		else if (Tool->IsUsedUp() || Tool->IsHidden())
		{
			Why = TEXT("put away");
		}
		else if (Tool->IsSecured())
		{
			Why = TEXT("on a hook");
		}
		else if (!bSuited)
		{
			Why = TEXT("suit off");
		}
		else if (const APawn* Holder = Tool->GetHolderPawn(); Holder && Holder != Pawn && !TTMEvaAccess::IsSuited(Holder))
		{
			Why = TEXT("taken off the belt by someone unsuited");
		}
		if (Why)
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s unclipped from %s's belt (%s)."), *GetNameSafe(Tool), *GetNameSafe(Pawn), Why);
			Clipped.RemoveAt(Index);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		RefreshBindings();
		Pawn->ForceNetUpdate();
	}

	// A suited pawn taking a lanyard tool in hand clips it on (from the board, the floor or a friend's belt)
	if (bSuited)
	{
		ARepairTool* Held = ARepairTool::GetHeldTool(Pawn);
		if (Held && !IsClipped(Held) && !Held->IsLost() && TTMEvaAccess::HasLanyard(Held))
		{
			ServerClip(Held, TEXT("taken in hand"));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UEvaToolBeltComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UEvaJobPhysicsSubsystem* Subsystem = UEvaJobPhysicsSubsystem::Get(this))
	{
		Subsystem->RegisterBelt(this);
	}
	RefreshBindings();
}

void UEvaToolBeltComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Server: the wearer left (disconnect, pawn destroyed): their clipped tools go back on their hooks instead of being
	// left dangling from nothing outside (lost overboard, on the crew's bill)
	const AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority() && Clipped.Num() > 0
		&& (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld))
	{
		const TArray<TObjectPtr<ARepairTool>> Tools = Clipped;
		for (const TObjectPtr<ARepairTool>& Entry : Tools)
		{
			ARepairTool* Tool = Entry.Get();
			if (IsValid(Tool) && !Tool->IsLost() && !Tool->IsUsedUp())
			{
				UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s left; %s goes back on its hook."), *GetNameSafe(Owner), *Tool->GetName());
				Tool->ReturnHome(TEXT("its spacewalker left"));
			}
		}
		ServerUnclipAll(TEXT("its spacewalker left"));
	}
	RestoreHeldIgnores();
	UnbindAll();
	if (UEvaJobPhysicsSubsystem* Subsystem = UEvaJobPhysicsSubsystem::Get(this))
	{
		Subsystem->UnregisterBelt(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UEvaToolBeltComponent::OnRep_Clipped()
{
	RefreshBindings();
}

void UEvaToolBeltComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TTMEvaPerf::FScope Timer(TTMEvaPerf::ESlot::Belts);

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	if (Owner->HasAuthority())
	{
		ServerUpdateClips();
	}
	UpdateHeldIgnores();
	UpdateDangles(DeltaTime);
	UpdateCords();
}

void UEvaToolBeltComponent::UpdateDangles(float DeltaTime)
{
	using namespace TTMEvaToolBeltLocal;

	APawn* Pawn = GetPawn();
	if (!Pawn || Clipped.Num() == 0 || DeltaTime <= 0.0f)
	{
		return;
	}
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const bool bServer = Pawn->HasAuthority();
	const bool bOwningClient = !bServer && IsLocallyOwned();
	const FVector Anchor = GetBeltPointWorld();
	// The belt's speed, smoothed: bursts of a laggy wearer's moves must not fling the tools for a frame
	const FVector RawAnchorVelocity = Pawn->GetVelocity();
	if (!bHasSmoothedAnchorVelocity || Tuning.LanyardBeltSpeedSmoothingSeconds <= 0.0f)
	{
		SmoothedAnchorVelocity = RawAnchorVelocity;
		bHasSmoothedAnchorVelocity = true;
	}
	else
	{
		const float Blend = 1.0f - FMath::Exp(-DeltaTime / Tuning.LanyardBeltSpeedSmoothingSeconds);
		SmoothedAnchorVelocity += (RawAnchorVelocity - SmoothedAnchorVelocity) * Blend;
	}
	const FVector AnchorVelocity = SmoothedAnchorVelocity;
	const float RoundTrip = bOwningClient ? GetRoundTripSeconds() : 0.0f;

	// Server: did the wearer jump this tick (set down at the brake, a reset), and are they aboard?
	FVector AnchorJump = FVector::ZeroVector;
	bool bWearerAboard = false;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (bServer)
	{
		if (bHasLastAnchor && FVector::Dist(Anchor, LastAnchor) > Tuning.LanyardWearerJumpCm)
		{
			AnchorJump = Anchor - LastAnchor;
		}
		LastAnchor = Anchor;
		bHasLastAnchor = true;
		bWearerAboard = EvaBeltIsAboard(this, Anchor);
	}

	// A client predicting its own grab of a clipped tool (before the server answers): its hold pulls the tool to the hand,
	// so the cord must not pull against it (the fight flung the tool at up to 350 cm/s, and the grab then missed it)
	const APlayerController* LocalController = !bServer && GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const ARepairTool* LocallyHeld = LocalController ? ARepairTool::GetHeldTool(LocalController->GetPawn()) : nullptr;

	// Iterate a copy: bringing a tool along (ResetToTransform) can end a hold, and that can unclip
	const TArray<TObjectPtr<ARepairTool>> Tools = Clipped;
	for (const TObjectPtr<ARepairTool>& Entry : Tools)
	{
		ARepairTool* Tool = Entry.Get();
		UPrimitiveComponent* Body = EvaBeltToolBody(Tool);
		if (!IsValid(Tool) || !Body || Tool->IsHidden() || Tool->IsSecured() || Tool->IsHeld() || Tool == LocallyHeld
			|| !Body->IsSimulatingPhysics())
		{
			continue;
		}
		if (bServer && ServerBringAlong(Tool, Anchor, AnchorJump, bWearerAboard, Now))
		{
			continue;
		}
		const FVector CordEnd = GetLanyardPointWorld(Tool);
		const FVector FromAnchor = CordEnd - Anchor;
		const float Overshoot = FromAnchor.Size() - Tuning.LanyardLengthCm;
		if (Overshoot > Tuning.LanyardTeleportCm)
		{
			// Not a dangle: the pawn was teleported (set down at the brake, a reset). Yanking the tool across the ship
			// would be a launcher: the server puts it back at the belt; clients wait for that.
			if (bServer)
			{
				const FVector Dir = FromAnchor.GetSafeNormal(UE_KINDA_SMALL_NUMBER, -Pawn->GetActorUpVector());
				const FVector NewCordEnd = Anchor + Dir * (Tuning.LanyardLengthCm * 0.5f);
				const FTransform Back(Tool->GetActorQuat(), Tool->GetActorLocation() + (NewCordEnd - CordEnd));
				UE_LOG(LogEVA, Warning, TEXT("[EVA] Lanyard: %s was %.0f cm past the end of its cord (teleport?): put back at %s's belt."),
					*Tool->GetName(), Overshoot, *GetNameSafe(Pawn));
				Tool->ResetToTransform(Back);
			}
			continue;
		}
		EvaBeltApplyCordPull(Body, Anchor, AnchorVelocity, CordEnd, Tuning.LanyardLengthCm, DeltaTime, Tuning);
		if (bOwningClient)
		{
			// The owner's copy follows its own predicted belt; server updates a round trip old are skipped unless they
			// really disagree
			if (UGrabbableComponent* Grabbable = Tool->GetGrabbable())
			{
				Grabbable->NoteLocalShove(0.25f, Tuning.LanyardOwnerPredictErrorCm, RoundTrip);
			}
		}
	}
}

void UEvaToolBeltComponent::UpdateHeldIgnores()
{
	using namespace TTMEvaToolBeltLocal;

	const APawn* Pawn = GetPawn();
	const UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	const UGrabbableComponent* Held = Grabber ? Grabber->GetHeldGrabbable() : nullptr;
	const UPrimitiveComponent* HeldBody = Held ? Held->GetPhysicsBody() : nullptr;
	const ECollisionChannel HeldChannel = HeldBody ? HeldBody->GetCollisionObjectType() : ECC_MAX;

	TArray<UPrimitiveComponent*, TInlineAllocator<8>> Wanted;
	for (const TObjectPtr<ARepairTool>& Entry : Clipped)
	{
		UPrimitiveComponent* Body = EvaBeltToolBody(Entry.Get());
		if (!Body || !HeldBody || Body == HeldBody)
		{
			continue;
		}
		Wanted.Add(Body);
		FEvaBeltHeldIgnore* State = HeldIgnores.Find(Body);
		if (State && State->Channel != HeldChannel)
		{
			Body->SetCollisionResponseToChannel(State->Channel, State->Previous);
			HeldIgnores.Remove(Body);
			State = nullptr;
		}
		if (!State)
		{
			const ECollisionResponse Previous = Body->GetCollisionResponseToChannel(HeldChannel);
			if (Previous != ECR_Ignore)
			{
				Body->SetCollisionResponseToChannel(HeldChannel, ECR_Ignore);
				HeldIgnores.Add(Body, { HeldChannel, Previous });
			}
		}
	}
	for (auto It = HeldIgnores.CreateIterator(); It; ++It)
	{
		UPrimitiveComponent* Body = It->Key.Get();
		if (!Body)
		{
			It.RemoveCurrent();
		}
		else if (!Wanted.Contains(Body))
		{
			Body->SetCollisionResponseToChannel(It->Value.Channel, It->Value.Previous);
			It.RemoveCurrent();
		}
	}
}

void UEvaToolBeltComponent::RestoreHeldIgnores()
{
	for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FEvaBeltHeldIgnore>& Entry : HeldIgnores)
	{
		if (UPrimitiveComponent* Body = Entry.Key.Get())
		{
			Body->SetCollisionResponseToChannel(Entry.Value.Channel, Entry.Value.Previous);
		}
	}
	HeldIgnores.Reset();
}

bool UEvaToolBeltComponent::ServerBringAlong(ARepairTool* Tool, const FVector& Anchor, const FVector& AnchorJump, bool bWearerAboard, double Now)
{
	using namespace TTMEvaToolBeltLocal;

	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	APawn* Pawn = GetPawn();
	UPrimitiveComponent* Body = EvaBeltToolBody(Tool);
	if (!Pawn || !Body)
	{
		return false;
	}

	// The wearer jumped: the tool keeps its place relative to them
	if (!AnchorJump.IsZero())
	{
		TrailingSince.Remove(Tool);
		UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s moved %.0f cm: %s comes along on the belt."), *GetNameSafe(Pawn), AnchorJump.Size(), *Tool->GetName());
		Tool->ResetToTransform(FTransform(Tool->GetActorQuat(), Tool->GetActorLocation() + AnchorJump));
		return true;
	}

	// Aboard while the tool trails outside (hauled in by the reel, through the hatch before the tool): after a moment it
	// is brought in, hanging under the belt, instead of being dragged along the hull (or rescued by the loose body guard)
	if (!bWearerAboard || EvaBeltIsAboard(this, Body->GetCenterOfMass()))
	{
		TrailingSince.Remove(Tool);
		return false;
	}
	double& Since = TrailingSince.FindOrAdd(Tool, Now);
	if (Now - Since < EvaBeltTrailingBringInSeconds)
	{
		return false;
	}
	TrailingSince.Remove(Tool);
	const FVector CordEnd = GetLanyardPointWorld(Tool);
	const FVector NewCordEnd = Anchor - Pawn->GetActorUpVector() * (Tuning.LanyardLengthCm * 0.5f);
	UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: %s is aboard but %s trailed outside: brought in on the belt."), *GetNameSafe(Pawn), *Tool->GetName());
	Tool->ResetToTransform(FTransform(Tool->GetActorQuat(), Tool->GetActorLocation() + (NewCordEnd - CordEnd)));
	return true;
}

void UEvaToolBeltComponent::UpdateCords()
{
	using namespace TTMEvaToolBeltLocal;

	const UWorld* World = GetWorld();
	APawn* Pawn = GetPawn();
	if (!World || !Pawn || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!CordInstances)
	{
		if (Clipped.Num() == 0 || bCordMeshTried)
		{
			return;
		}
		bCordMeshTried = true;
		UStaticMesh* Mesh = TTMFlightDeckAssets::LoadMeshIfPresent(CordMesh);
		if (!Mesh)
		{
			UE_LOG(LogEVA, Log, TEXT("[EVA] Lanyard: SM_Tool_LanyardCoil is not imported; the cords are not drawn."));
			return;
		}
		CordInstances = NewObject<UInstancedStaticMeshComponent>(Pawn, TEXT("LanyardCords"));
		CordInstances->SetStaticMesh(Mesh);
		CordInstances->SetMobility(EComponentMobility::Movable);
		CordInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CordInstances->SetCanEverAffectNavigation(false);
		CordInstances->SetCastShadow(false);
		CordInstances->SetUsingAbsoluteLocation(true);
		CordInstances->SetUsingAbsoluteRotation(true);
		CordInstances->SetUsingAbsoluteScale(true);
		CordInstances->SetupAttachment(Pawn->GetRootComponent());
		CordInstances->RegisterComponent();
		CordInstances->SetWorldTransform(FTransform::Identity);
	}

	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const int32 Segments = FMath::Max(Tuning.LanyardCordSegments, 2);
	const float MeshLength = FMath::Max(Tuning.LanyardCoilMeshLengthCm, 1.0f);
	const FVector Anchor = GetBeltPointWorld();
	const FVector Down = -Pawn->GetActorUpVector();

	CordTransforms.Reset();
	for (const TObjectPtr<ARepairTool>& Entry : Clipped)
	{
		const ARepairTool* Tool = Entry.Get();
		if (!IsValid(Tool) || Tool->IsHidden())
		{
			continue;
		}
		const FVector End = GetLanyardPointWorld(Tool);
		const float Sag = EvaBeltCordSag(FVector::Dist(Anchor, End), Tuning.LanyardLengthCm);
		FVector Previous = Anchor;
		for (int32 Index = 1; Index <= Segments; ++Index)
		{
			const float T = static_cast<float>(Index) / Segments;
			const FVector Point = FMath::Lerp(Anchor, End, T) + Down * (Sag * 4.0f * T * (1.0f - T));
			const FVector Span = Point - Previous;
			const float Length = Span.Size();
			const FRotator Facing = Length > KINDA_SMALL_NUMBER ? Span.Rotation() : FRotator::ZeroRotator;
			CordTransforms.Add(FTransform(Facing, Previous, FVector(FMath::Max(Length / MeshLength, 0.01f), 1.0f, 1.0f)));
			Previous = Point;
		}
	}

	if (CordInstances->GetInstanceCount() != CordTransforms.Num())
	{
		CordInstances->ClearInstances();
		if (CordTransforms.Num() > 0)
		{
			CordInstances->AddInstances(CordTransforms, false, false, false);
		}
	}
	else if (CordTransforms.Num() > 0)
	{
		CordInstances->BatchUpdateInstancesTransforms(0, CordTransforms, false, true, true);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Bonks (every machine)

void UEvaToolBeltComponent::RefreshBindings()
{
	// Unbind bodies no longer on the belt
	for (int32 Index = BoundBodies.Num() - 1; Index >= 0; --Index)
	{
		UPrimitiveComponent* Body = BoundBodies[Index].Get();
		const bool bStillClipped = Body && IsClipped(Body->GetOwner());
		if (!bStillClipped)
		{
			if (Body)
			{
				Body->OnComponentHit.RemoveDynamic(this, &UEvaToolBeltComponent::OnToolHit);
			}
			BoundBodies.RemoveAt(Index);
		}
	}
	// Bind the new ones (hit events on: the crate never turns them off again)
	for (const TObjectPtr<ARepairTool>& Entry : Clipped)
	{
		UPrimitiveComponent* Body = TTMEvaToolBeltLocal::EvaBeltToolBody(Entry.Get());
		if (!Body || BoundBodies.Contains(Body))
		{
			continue;
		}
		if (!Body->BodyInstance.bNotifyRigidBodyCollision)
		{
			Body->SetNotifyRigidBodyCollision(true);
		}
		Body->OnComponentHit.AddUniqueDynamic(this, &UEvaToolBeltComponent::OnToolHit);
		BoundBodies.Add(Body);
	}
}

void UEvaToolBeltComponent::UnbindAll()
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Entry : BoundBodies)
	{
		if (UPrimitiveComponent* Body = Entry.Get())
		{
			Body->OnComponentHit.RemoveDynamic(this, &UEvaToolBeltComponent::OnToolHit);
		}
	}
	BoundBodies.Reset();
}

void UEvaToolBeltComponent::OnToolHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const UWorld* World = GetWorld();
	const ARepairTool* Tool = HitComponent ? Cast<ARepairTool>(HitComponent->GetOwner()) : nullptr;
	if (!World || !Tool || World->GetNetMode() == NM_DedicatedServer || Tool->IsHeld() || !IsClipped(Tool))
	{
		return;
	}
	if (OtherActor == GetOwner() || Cast<APawn>(OtherActor))
	{
		return;	// bumping a suit is soft: no bonk
	}
	const FEvaJobPhysicsTuning& Tuning = UEvaPhysicsSettings::GetJobTuning();
	const float Mass = FMath::Max(HitComponent->GetMass(), 0.1f);
	const float SpeedChange = NormalImpulse.Size() / Mass;
	if (SpeedChange < Tuning.LanyardBonkMinSpeedCmS)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	double& Last = LastBonkTime.FindOrAdd(Tool, -1.0e9);
	if (Now - Last < Tuning.LanyardBonkCooldownSeconds)
	{
		return;
	}
	Last = Now;
	const FVector At = Hit.ImpactPoint.IsNearlyZero() ? Tool->GetActorLocation() : FVector(Hit.ImpactPoint);
	URepairSfxSubsystem::PlayVariantAt(this, TEXT("LanyardBonk"), 2, At, Tuning.LanyardBonkVolume);
}

FString UEvaToolBeltComponent::DescribeState() const
{
	if (Clipped.Num() == 0)
	{
		return TEXT("belt: empty");
	}
	const FVector Anchor = GetBeltPointWorld();
	FString Line = TEXT("belt:");
	for (const TObjectPtr<ARepairTool>& Entry : Clipped)
	{
		const ARepairTool* Tool = Entry.Get();
		if (!Tool)
		{
			continue;
		}
		Line += Tool->IsHeld()
			? FString::Printf(TEXT(" %s (in hand)"), *Tool->GetName())
			: FString::Printf(TEXT(" %s %.0f cm"), *Tool->GetName(), FVector::Dist(Anchor, GetLanyardPointWorld(Tool)));
	}
	return Line;
}
