// Copyright Epic Games, Inc. All Rights Reserved.

#include "Vitals/CrewSpectate.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/CrewVitalsRecords.h"
#include "Vitals/ShipAir.h"
#include "Vitals/SpectateViewBridge.h"
#include "Vitals/VitalsHud.h"
#include "Vitals/VitalsFx.h"
#include "Damage/ShipDamageComponent.h"
#include "Docking/DockingControlComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "Flight/HullCamMount.h"
#include "Mission/MissionDirectorComponent.h"
#include "Payout/PayoutComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "ToTheMoonPlayerState.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "CanvasItem.h"

DEFINE_LOG_CATEGORY_STATIC(LogCrewSpectate, Log, All);

namespace TTMCrewSpectateLocal
{
	/** The spectate context sits above the EVA fallback (1) and IMC_Default (0). */
	constexpr int32 CrewSpectateContextPriority = 2;
	/** The server poll for the delays and the watch re-target. */
	constexpr float CrewSpectatePollSeconds = 0.1f;
	/** The SHOULDER and remains camera's sweep radius. */
	constexpr float CrewSpectateCamRadiusCm = 12.0f;

	const FLinearColor CrewSpectateCream(0.96f, 0.92f, 0.80f, 1.0f);

	const TCHAR* CrewSpectateCamName(EHullCamChannel Channel)
	{
		switch (Channel)
		{
		case EHullCamChannel::Door:	return TEXT("DOOR");
		case EHullCamChannel::Tail:	return TEXT("TAIL");
		case EHullCamChannel::Port:	return TEXT("PORT");
		case EHullCamChannel::Stbd:	return TEXT("STBD");
		case EHullCamChannel::Nose:	return TEXT("NOSE");
		default:					return TEXT("CAM");
		}
	}

	const TCHAR* CrewSpectateDeathNotice(ECrewDeathCause Cause)
	{
		switch (Cause)
		{
		case ECrewDeathCause::Air:		return TEXT("ran out of air");
		case ECrewDeathCause::Cold:		return TEXT("froze");
		case ECrewDeathCause::Debug:	return TEXT("was deleted by management");
		default:						return TEXT("had an accident");
		}
	}

	double CrewSpectateServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	void CrewSpectateNotifyAll(const UWorld* World, const FString& Message)
	{
		if (!World)
		{
			return;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				PC->ClientMessage(Message);
			}
		}
	}

	/** Phases the all-dead end may jump from (Boarding to Refuel). */
	bool CrewSpectateIsRunPhase(EMissionPhase Phase)
	{
		return Phase != EMissionPhase::None && Phase != EMissionPhase::Payout && Phase != EMissionPhase::Complete;
	}

	/** An unpossessed crew body named Name (its CrewName), or null. */
	APawn* CrewSpectateFindBodyOf(UWorld* World, const FString& Name)
	{
		if (!World || Name.IsEmpty())
		{
			return nullptr;
		}
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(*It);
			if (IsValid(*It) && Vitals && !It->GetController() && Vitals->GetCrewName() == Name)
			{
				return *It;
			}
		}
		return nullptr;
	}

	FVector CrewSpectateUp(const APawn* Pawn)
	{
		const ACharacter* Character = Cast<ACharacter>(Pawn);
		const UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
		const FVector Gravity = Move ? Move->GetGravityDirection() : FVector(0.0f, 0.0f, -1.0f);
		return Gravity.IsNearlyZero() ? FVector::UpVector : -Gravity.GetSafeNormal();
	}

	/** From Start towards Desired, stopped short of walls (a spring arm). */
	FVector CrewSpectateArm(UWorld* World, const AActor* Ignore, const FVector& Start, const FVector& Desired)
	{
		if (!World)
		{
			return Desired;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CrewSpectateArm), false, Ignore);
		if (Ignore)
		{
			TArray<AActor*> Attached;
			Ignore->GetAttachedActors(Attached, true, true);
			Params.AddIgnoredActors(Attached);
		}
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, Start, Desired, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(CrewSpectateCamRadiusCm), Params))
		{
			return Hit.Location;
		}
		return Desired;
	}

	void CrewSpectateCentredText(UCanvas* Canvas, UFont* Font, float Scale, const FString& Text, float Y, const FLinearColor& Colour)
	{
		if (!Canvas || !Font || Text.IsEmpty())
		{
			return;
		}
		float W = 0.0f;
		float H = 0.0f;
		Canvas->StrLen(Font, Text, W, H);
		FCanvasTextItem Item(FVector2D(Canvas->ClipX * 0.5f - W * Scale * 0.5f, Y), FText::FromString(Text), Font, Colour);
		Item.Scale = FVector2D(Scale, Scale);
		Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
		Canvas->DrawItem(Item);
	}
}

// =====================================================================================================================
// UCrewSpectateComponent

UCrewSpectateComponent::UCrewSpectateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
	SetIsReplicatedByDefault(true);
}

UCrewSpectateComponent* UCrewSpectateComponent::Get(const AController* Controller)
{
	return Controller ? Controller->FindComponentByClass<UCrewSpectateComponent>() : nullptr;
}

FTTMCrewWatchTargetChanged& UCrewSpectateComponent::OnWatchTargetChanged()
{
	static FTTMCrewWatchTargetChanged Delegate;
	return Delegate;
}

void UCrewSpectateComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UCrewSpectateComponent, bSpectating);
	DOREPLIFETIME(UCrewSpectateComponent, WatchTarget);
	DOREPLIFETIME(UCrewSpectateComponent, Remains);
}

void UCrewSpectateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreHiddenMesh();
	Super::EndPlay(EndPlayReason);
}

void UCrewSpectateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (!bSpectating)
	{
		RestoreHiddenMesh();
		return;
	}
	// The owner keeps the server's choice even if the engine's own pawn change reset the view (OnRep_Pawn order)
	if (WatchTarget && PC->PlayerCameraManager && PC->PlayerCameraManager->GetViewTarget() != WatchTarget)
	{
		PC->SetViewTarget(WatchTarget);
	}
}

// ---- Server ----

void UCrewSpectateComponent::ServerBeginSpectating(APawn* InRemains, const TCHAR* Why)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->HasAuthority())
	{
		return;
	}
	bSpectating = true;
	Remains = InRemains;
	LastPingServerTime = -1000.0;
	TArray<AActor*> List;
	BuildWatchList(List);
	// The first view: the first living crewmate, else the TAIL camera, else whatever is first (the remains)
	AActor* First = nullptr;
	for (AActor* Each : List)
	{
		if (Cast<APawn>(Each) && Each != Remains)
		{
			First = Each;
			break;
		}
	}
	if (!First)
	{
		for (AActor* Each : List)
		{
			const AHullCamMount* Mount = Cast<AHullCamMount>(Each);
			if (Mount && Mount->GetChannel() == EHullCamChannel::Tail)
			{
				First = Each;
				break;
			}
		}
	}
	if (!First && List.Num() > 0)
	{
		First = List[0];
	}
	ServerSetWatchTarget(First, Why);
	if (PC->IsLocalController())
	{
		ApplyLocalSpectating();
	}
	GetOwner()->ForceNetUpdate();
}

void UCrewSpectateComponent::ServerEndSpectating(const TCHAR* Why)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->HasAuthority() || !bSpectating)
	{
		return;
	}
	bSpectating = false;
	WatchTarget = nullptr;
	Remains = nullptr;
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] %s stops spectating (%s)."), *GetNameSafe(PC->PlayerState), Why ? Why : TEXT(""));
	if (PC->IsLocalController())
	{
		ApplyLocalSpectating();
	}
	GetOwner()->ForceNetUpdate();
}

void UCrewSpectateComponent::ServerSetWatchTarget(AActor* Target, const TCHAR* Why)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->HasAuthority())
	{
		return;
	}
	if (WatchTarget != Target)
	{
		UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] %s watches %s (%s)."), *GetNameSafe(PC->PlayerState), *GetNameSafe(Target), Why ? Why : TEXT(""));
	}
	WatchTarget = Target;
	PC->SetViewTarget(Target ? Target : static_cast<AActor*>(PC));
	OnWatchTargetChanged().Broadcast(PC, Target);
	GetOwner()->ForceNetUpdate();
}

void UCrewSpectateComponent::BuildWatchList(TArray<AActor*>& OutList) const
{
	OutList.Reset();
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// 1. Living crew in the player order, not yourself (blacked out counts as living)
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (const APlayerState* PS : GameState->PlayerArray)
		{
			APawn* Pawn = PS ? PS->GetPawn() : nullptr;
			const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Pawn);
			if (!IsValid(Pawn) || !Vitals || Vitals->GetVitalState() == EVitalState::Dead || (PC && PS == PC->PlayerState))
			{
				continue;
			}
			OutList.Add(Pawn);
		}
	}
	// 2. The hull cameras, DOOR TAIL PORT STBD NOSE (not DOCK)
	const EHullCamChannel Order[] = { EHullCamChannel::Door, EHullCamChannel::Tail, EHullCamChannel::Port, EHullCamChannel::Stbd, EHullCamChannel::Nose };
	for (const EHullCamChannel Channel : Order)
	{
		for (TActorIterator<AHullCamMount> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetChannel() == Channel)
			{
				OutList.Add(*It);
				break;
			}
		}
	}
	// 3. Your remains
	if (IsValid(Remains))
	{
		OutList.Add(Remains);
	}
}

void UCrewSpectateComponent::ServerStepWatch(int32 Direction)
{
	if (!bSpectating || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	TArray<AActor*> List;
	BuildWatchList(List);
	if (List.Num() == 0)
	{
		ServerSetWatchTarget(nullptr, TEXT("nothing to watch"));
		return;
	}
	const int32 Current = List.IndexOfByKey(WatchTarget.Get());
	const int32 Step = Direction >= 0 ? 1 : -1;
	const int32 Next = Current == INDEX_NONE ? 0 : (Current + Step + List.Num()) % List.Num();
	ServerSetWatchTarget(List[Next], Step > 0 ? TEXT("next") : TEXT("back"));
}

void UCrewSpectateComponent::ServerRecheckWatch()
{
	if (!bSpectating || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	TArray<AActor*> List;
	BuildWatchList(List);
	if (WatchTarget && List.Contains(WatchTarget.Get()))
	{
		return;
	}
	if (List.Num() == 0)
	{
		if (WatchTarget)
		{
			ServerSetWatchTarget(nullptr, TEXT("nothing to watch"));
		}
		return;
	}
	// The watched one died, left or went: the first entry (the first living crewmate if any)
	ServerSetWatchTarget(List[0], TEXT("the watched one went"));
}

bool UCrewSpectateComponent::ServerDoHecklePing()
{
	using namespace TTMCrewSpectateLocal;
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	UWorld* World = GetWorld();
	APawn* Watched = Cast<APawn>(WatchTarget.Get());
	if (!PC || !PC->HasAuthority() || !World || !bSpectating || !Watched || Watched == Remains)
	{
		return false;
	}
	const FCrewVitalsTuning& T = UCrewLossSubsystem::FindTuning(this);
	const double Now = CrewSpectateServerNow(World);
	if (Now - LastPingServerTime < T.HeckleCooldownSeconds)
	{
		return false;
	}
	LastPingServerTime = Now;
	const FVector Start = Watched->GetPawnViewLocation();
	const FVector End = Start + Watched->GetBaseAimRotation().Vector() * T.HeckleTraceCm;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CrewHecklePing), false, Watched);
	FHitResult Hit;
	const FVector Point = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? FVector(Hit.ImpactPoint) : End;
	// Deferred: the fields are set before BeginPlay, so the listen host's BeginPlay sees a fresh SpawnServerTime (the boop)
	AHecklePingMarker* Marker = World->SpawnActorDeferred<AHecklePingMarker>(AHecklePingMarker::StaticClass(), FTransform(Point), nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Marker)
	{
		return false;
	}
	const FString Name = PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString(TEXT("Someone"));
	Marker->Label = FString::Printf(TEXT("%s says: look!"), *Name);
	Marker->SpawnServerTime = Now;
	Marker->LifeSeconds = FMath::Max(0.1f, T.HeckleMarkerSeconds);
	Marker->FinishSpawning(FTransform(Point));
	Marker->SetLifeSpan(Marker->LifeSeconds);
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] %s heckles at %s (watching %s)."), *Name, *Point.ToCompactString(), *GetNameSafe(Watched));
	return true;
}

void UCrewSpectateComponent::ServerSpectateStep_Implementation(int8 Direction)
{
	ServerStepWatch(Direction);
}

void UCrewSpectateComponent::ServerHecklePing_Implementation()
{
	ServerDoHecklePing();
}

// ---- Owner client ----

void UCrewSpectateComponent::OnRep_Spectating()
{
	ApplyLocalSpectating();
}

void UCrewSpectateComponent::ApplyLocalSpectating()
{
	using namespace TTMCrewSpectateLocal;
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem)
	{
		return;
	}
	if (bSpectating)
	{
		SetUpLocalInput();
		if (SpectateContext && !bLocalContextAdded)
		{
			Subsystem->AddMappingContext(SpectateContext, CrewSpectateContextPriority);
			bLocalContextAdded = true;
		}
		ViewMode = ECrewSpectateView::Eyes;
		bHaveArm = false;
	}
	else
	{
		if (SpectateContext && bLocalContextAdded)
		{
			Subsystem->RemoveMappingContext(SpectateContext);
		}
		bLocalContextAdded = false;
		RestoreHiddenMesh();
	}
}

void UCrewSpectateComponent::SetUpLocalInput()
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC)
	{
		return;
	}
	auto MakeAction = [this](const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(this, FName(Name), RF_Transient);
		Action->ValueType = EInputActionValueType::Boolean;
		return Action;
	};
	if (!SpectateContext)
	{
		// Runtime actions (like the EVA fallback keys): no assets needed
		SpectateContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Spectate_Runtime"), RF_Transient);
		NextAction = MakeAction(TEXT("IA_SpectateNext_Runtime"));
		BackAction = MakeAction(TEXT("IA_SpectateBack_Runtime"));
		ViewAction = MakeAction(TEXT("IA_SpectateView_Runtime"));
		PingAction = MakeAction(TEXT("IA_SpectatePing_Runtime"));
		SpectateContext->MapKey(NextAction, EKeys::LeftMouseButton);
		SpectateContext->MapKey(BackAction, EKeys::RightMouseButton);
		SpectateContext->MapKey(ViewAction, EKeys::SpaceBar);
		SpectateContext->MapKey(PingAction, EKeys::E);
	}
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PC->InputComponent);
	if (!bLocalBound && Input)
	{
		Input->BindAction(NextAction, ETriggerEvent::Started, this, &UCrewSpectateComponent::OnNextPressed);
		Input->BindAction(BackAction, ETriggerEvent::Started, this, &UCrewSpectateComponent::OnBackPressed);
		Input->BindAction(ViewAction, ETriggerEvent::Started, this, &UCrewSpectateComponent::OnViewPressed);
		Input->BindAction(PingAction, ETriggerEvent::Started, this, &UCrewSpectateComponent::OnPingPressed);
		bLocalBound = true;
	}
}

void UCrewSpectateComponent::OnNextPressed()
{
	if (bSpectating)
	{
		ServerSpectateStep(1);
	}
}

void UCrewSpectateComponent::OnBackPressed()
{
	if (bSpectating)
	{
		ServerSpectateStep(-1);
	}
}

void UCrewSpectateComponent::OnViewPressed()
{
	if (bSpectating)
	{
		LocalToggleView();
	}
}

void UCrewSpectateComponent::OnPingPressed()
{
	if (bSpectating)
	{
		ServerHecklePing();
	}
}

void UCrewSpectateComponent::LocalToggleView()
{
	ViewMode = ViewMode == ECrewSpectateView::Eyes ? ECrewSpectateView::Shoulder : ECrewSpectateView::Eyes;
	bHaveArm = false;
}

void UCrewSpectateComponent::RestoreHiddenMesh()
{
	RestoreWatchedMesh();
	SetHiddenCarriedMesh(nullptr);
}

void UCrewSpectateComponent::RestoreWatchedMesh()
{
	if (USkeletalMeshComponent* Mesh = HiddenMesh.Get())
	{
		Mesh->SetVisibility(true);
	}
	HiddenMesh.Reset();
}

void UCrewSpectateComponent::SetHiddenCarriedMesh(USkeletalMeshComponent* Mesh)
{
	if (HiddenCarriedMesh.Get() == Mesh)
	{
		return;
	}
	if (USkeletalMeshComponent* Old = HiddenCarriedMesh.Get())
	{
		Old->SetVisibility(true);
	}
	HiddenCarriedMesh = Mesh;
	if (Mesh)
	{
		Mesh->SetVisibility(false);
	}
}

bool UCrewSpectateComponent::ApplyCamera(FTViewTarget& InOutViewTarget, float DeltaSeconds)
{
	using namespace TTMCrewSpectateLocal;
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	UWorld* World = GetWorld();
	if (!bSpectating || !PC || !PC->IsLocalController() || !World || PC->GetPawn())
	{
		RestoreHiddenMesh();
		return false;
	}
	AActor* Target = InOutViewTarget.Target;
	const FCrewVitalsTuning& T = UCrewLossSubsystem::FindTuning(this);
	if (const AHullCamMount* Mount = Cast<AHullCamMount>(Target))
	{
		RestoreHiddenMesh();
		const FTransform Lens = Mount->GetLensTransform();
		InOutViewTarget.POV.Location = Lens.GetLocation();
		InOutViewTarget.POV.Rotation = Lens.Rotator();
		InOutViewTarget.POV.FOV = Mount->GetFieldOfView();
		bHaveArm = false;
		return true;
	}
	APawn* Pawn = Cast<APawn>(Target);
	if (!Pawn)
	{
		RestoreHiddenMesh();
		return false;
	}
	const FVector Up = CrewSpectateUp(Pawn);
	auto Smooth = [this, DeltaSeconds](const FVector& Want)
	{
		if (!bHaveArm)
		{
			LastArmLocation = Want;
			bHaveArm = true;
		}
		const float Alpha = 1.0f - FMath::Exp(-FMath::Max(DeltaSeconds, 0.0f) / 0.12f);
		LastArmLocation += (Want - LastArmLocation) * Alpha;
		return LastArmLocation;
	};
	if (Pawn == Remains)
	{
		// YOUR REMAINS: above and behind the body, looking at it (the V2 deceased cam's numbers)
		RestoreHiddenMesh();
		const FVector Focus = TTMVitalsView::GetCrewBodyPoint(Cast<ACharacter>(Pawn));
		const FVector Back = FVector::VectorPlaneProject(Pawn->GetActorForwardVector(), Up).GetSafeNormal();
		const FVector Desired = Focus + Up * T.DeceasedCamUpCm - Back * T.DeceasedCamBackCm;
		const FVector Location = Smooth(CrewSpectateArm(World, Pawn, Focus, Desired));
		InOutViewTarget.POV.Location = Location;
		InOutViewTarget.POV.Rotation = (Focus - Location).GetSafeNormal().Rotation();
		return true;
	}
	FVector Eye = Pawn->GetActorLocation();
	FRotator Aim = Pawn->GetActorRotation();
	TTMSpectateView::GetRemoteEyeView(Pawn, DeltaSeconds, Eye, Aim);
	ACharacter* Character = Cast<ACharacter>(Pawn);
	// V5 editor round: a body over their shoulder is hidden here in EYES and SHOULDER (it filled the view looking down)
	ACharacter* Carried = Character ? TTMCrewBody::GetCarriedCrew(Character) : nullptr;
	SetHiddenCarriedMesh(Carried ? Carried->GetMesh() : nullptr);
	if (ViewMode == ECrewSpectateView::Eyes)
	{
		// Their body mesh hidden on this machine only (their held item stays)
		USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
		if (Mesh && HiddenMesh.Get() != Mesh)
		{
			RestoreWatchedMesh();
			Mesh->SetVisibility(false);
			HiddenMesh = Mesh;
		}
		InOutViewTarget.POV.Location = Eye;
		InOutViewTarget.POV.Rotation = Aim;
		bHaveArm = false;
		return true;
	}
	RestoreWatchedMesh();
	const FVector Desired = Eye - Aim.Vector() * T.ShoulderBackCm + Up * T.ShoulderUpCm;
	InOutViewTarget.POV.Location = Smooth(CrewSpectateArm(World, Pawn, Eye, Desired));
	InOutViewTarget.POV.Rotation = Aim;
	return true;
}

FString UCrewSpectateComponent::DescribeWatchTarget() const
{
	using namespace TTMCrewSpectateLocal;
	const AActor* Target = WatchTarget.Get();
	if (!Target)
	{
		return TEXT("nothing");
	}
	if (const AHullCamMount* Mount = Cast<AHullCamMount>(Target))
	{
		return FString::Printf(TEXT("SHIP CAM: %s"), CrewSpectateCamName(Mount->GetChannel()));
	}
	if (Target == Remains)
	{
		return TEXT("YOUR REMAINS");
	}
	const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Target);
	if (!Vitals)
	{
		return GetNameSafe(Target);
	}
	// The state tag from the public struct only, never the values
	FString Tag;
	if (Vitals->GetVitalState() == EVitalState::Low)
	{
		Tag = TEXT("  (LOW)");
	}
	else
	{
		const FString Pilot = Vitals->BuildPilotTag();	// ", BLACKED OUT 0:09"
		if (Pilot.Len() > 2)
		{
			Tag = FString::Printf(TEXT("  (%s)"), *Pilot.Mid(2));
		}
	}
	return Vitals->GetCrewName() + Tag;
}

void UCrewSpectateComponent::DrawSpectatorHud(UCanvas* Canvas, float TextScale) const
{
	using namespace TTMCrewSpectateLocal;
	if (!Canvas || !GEngine || !bSpectating)
	{
		return;
	}
	const bool bCrewmate = Cast<APawn>(WatchTarget.Get()) && WatchTarget != Remains;
	const FString Mode = bCrewmate ? (ViewMode == ECrewSpectateView::Eyes ? TEXT("  |  EYES") : TEXT("  |  SHOULDER")) : TEXT("");
	const FString Keys = bCrewmate ? TEXT("   [LMB] next  [RMB] back  [SPACE] view  [E] look!") : TEXT("   [LMB] next  [RMB] back");
	CrewSpectateCentredText(Canvas, GEngine->GetMediumFont(), TextScale, FString::Printf(TEXT("WATCHING: %s%s%s"), *DescribeWatchTarget(), *Mode, *Keys),
		Canvas->ClipY * 0.86f, CrewSpectateCream);
}

// =====================================================================================================================
// AHecklePingMarker

AHecklePingMarker::AHecklePingMarker()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AHecklePingMarker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHecklePingMarker, Label);
	DOREPLIFETIME(AHecklePingMarker, SpawnServerTime);
	DOREPLIFETIME(AHecklePingMarker, LifeSeconds);
}

void AHecklePingMarker::BeginPlay()
{
	Super::BeginPlay();
	// V5: the boop as a quiet 2D UI cue on every machine that sees it new (not a late joiner's first read of an old one);
	// editor round: 3D at the marker, a ping 20 m out the rear door was silent everywhere
	UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer
		&& TTMCrewSpectateLocal::CrewSpectateServerNow(World) - SpawnServerTime < 0.5)
	{
		if (USoundBase* Boop = Cast<USoundBase>(TTMVitalsFx::LoadAudioAsset(TEXT("SFX_HeckleBoop"))))
		{
			UGameplayStatics::PlaySound2D(this, Boop, 0.5f);
		}
	}
}

// =====================================================================================================================
// UCrewLossSubsystem

UCrewLossSubsystem* UCrewLossSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UCrewLossSubsystem>() : nullptr;
}

bool UCrewLossSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UCrewLossSubsystem::IsServer() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

double UCrewLossSubsystem::GetServerNow() const
{
	return TTMCrewSpectateLocal::CrewSpectateServerNow(GetWorld());
}

void UCrewLossSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServer())
	{
		return;
	}
	InWorld.GetTimerManager().SetTimer(PollHandle, FTimerDelegate::CreateUObject(this, &UCrewLossSubsystem::Poll),
		TTMCrewSpectateLocal::CrewSpectatePollSeconds, true);
	TryBindMission();
}

void UCrewLossSubsystem::Deinitialize()
{
	if (UMissionDirectorComponent* Director = BoundDirector.Get())
	{
		Director->OnMissionStarting.Remove(MissionStartingHandle);
	}
	BoundDirector.Reset();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PollHandle);
	}
	Super::Deinitialize();
}

void UCrewLossSubsystem::TryBindMission()
{
	if (BoundDirector.IsValid())
	{
		return;
	}
	if (UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		MissionStartingHandle = Director->OnMissionStarting.AddUObject(this, &UCrewLossSubsystem::HandleMissionStarting);
		BoundDirector = Director;
	}
}

const FCrewVitalsTuning& UCrewLossSubsystem::FindTuning(const UObject* WorldContextObject)
{
	static const FCrewVitalsTuning Defaults;
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			if (const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(*It))
			{
				return Vitals->Tuning;
			}
		}
	}
	return Defaults;
}

FString UCrewLossSubsystem::GetPlayerKey(const APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return FString();
	}
	return PlayerState->GetUniqueId().IsValid() ? PlayerState->GetUniqueId().ToString() : PlayerState->GetPlayerName();
}

int32 UCrewLossSubsystem::CountAliveCrew(int32* OutDeadConnected, int32* OutConnected) const
{
	int32 Alive = 0;
	int32 Dead = 0;
	int32 Connected = 0;
	if (const UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (!PC || !PC->PlayerState || PC->IsPendingKillPending())
			{
				continue;
			}
			++Connected;
			const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(PC->GetPawn());
			if (Vitals && Vitals->GetVitalState() != EVitalState::Dead)
			{
				++Alive;
			}
			else
			{
				++Dead;
			}
		}
	}
	if (OutDeadConnected)
	{
		*OutDeadConnected = Dead;
	}
	if (OutConnected)
	{
		*OutConnected = Connected;
	}
	return Alive;
}

void UCrewLossSubsystem::ServerNoteDeath(UCrewVitalsComponent* Vitals)
{
	ACharacter* Body = Vitals ? Cast<ACharacter>(Vitals->GetOwner()) : nullptr;
	UWorld* World = GetWorld();
	if (!IsServer() || !Body || !World)
	{
		return;
	}
	TryBindMission();
	const FCrewVitalsTuning& T = Vitals->Tuning;
	UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this);
	APlayerController* PC = Cast<APlayerController>(Body->GetController());
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const bool bRunning = Director && Director->IsMissionActive() && TTMCrewSpectateLocal::CrewSpectateIsRunPhase(Director->GetCurrentPhase())
		&& !Director->IsCrewLost();
	if (Records && PC)
	{
		Records->NoteCrewMember(GetPlayerKey(PC->PlayerState));
	}
	int32 Connected = 0;
	CountAliveCrew(nullptr, &Connected);

	FPendingDeath Entry;
	Entry.PC = PC;
	Entry.Body = Body;
	Entry.DueTime = GetServerNow() + T.SpectateDelaySeconds;
	Entry.Cause = Vitals->GetPublicNet().DeathCause;
	// V3.8: Gibby's Lone Crew Policy: solo (one connected crew member), in a running mission. [Jake, 25 Dec 2026] LoneCrewLives
	// lives a mission: every death but the last is a use. [Claude, 25 Dec 2026] the record is flagged now, not after the
	// delay: off the dead list at once, so the abandoned-flight bill reads the same before, during and after the delay
	Entry.bLoneCrewPolicy = PC && T.bLoneCrewPolicy && Connected == 1 && bRunning && Records
		&& Records->GetLoneCrewPolicyUses() < T.LoneCrewLives - 1;
	if (Entry.bLoneCrewPolicy)
	{
		Records->NoteLoneCrewPolicyUse();
		Entry.RecordIndex = Vitals->GetDeathRecordIndex();
		Records->SetLoneCrewPolicy(Entry.RecordIndex);
	}
	if (PC)
	{
		Pending.Add(Entry);
	}
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] %s died: %s in %.1f s (policy uses %d of %d)."), *Vitals->GetCrewName(),
		Entry.bLoneCrewPolicy ? TEXT("Gibby's Lone Crew Policy") : (PC ? TEXT("spectating") : TEXT("no controller, nothing")), T.SpectateDelaySeconds,
		Records ? Records->GetLoneCrewPolicyUses() : 0, FMath::Max(T.LoneCrewLives - 1, 0));
	if (!Entry.bLoneCrewPolicy)
	{
		CheckAllDeadAfterDeath(T);
	}
}

void UCrewLossSubsystem::CheckAllDeadAfterDeath(const FCrewVitalsTuning& Tuning)
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director || !Director->IsMissionActive() || !TTMCrewSpectateLocal::CrewSpectateIsRunPhase(Director->GetCurrentPhase())
		|| Director->IsCrewLost() || CrewLostDueTime >= 0.0)
	{
		return;
	}
	int32 Connected = 0;
	if (CountAliveCrew(nullptr, &Connected) > 0 || Connected == 0)
	{
		return;
	}
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] Nobody is left alive."));
	StartCrewLostWait(Tuning);
}

void UCrewLossSubsystem::StartCrewLostWait(const FCrewVitalsTuning& Tuning)
{
	if (CrewLostDueTime >= 0.0)
	{
		return;
	}
	CrewLostDueTime = GetServerNow() + Tuning.CrewLostDelaySeconds;
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] The all-dead end in %.1f s."), Tuning.CrewLostDelaySeconds);
	// physics-netcode: a pilotless ship calms at once, so the wait never flings bodies off a lane wall
	if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
	{
		Volume->BeginShipCalm(0.0f, FName(TEXT("crew lost")));
	}
}

void UCrewLossSubsystem::ServerNoteLeave(const FString& LeaverKey, const FString& LeaverName)
{
	using namespace TTMCrewSpectateLocal;
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!IsServer() || !Director || !Director->IsMissionActive() || !CrewSpectateIsRunPhase(Director->GetCurrentPhase())
		|| Director->IsCrewLost() || CrewLostDueTime >= 0.0)
	{
		return;
	}
	int32 Dead = 0;
	const int32 Alive = CountAliveCrew(&Dead);
	if (Alive > 0 || Dead == 0)
	{
		return;
	}
	// [Claude, 25 Dec 2026] (review V3): the last living crew member left with dead crew still here: the all-dead end, as a
	// death would (quitting and rejoining never dodges TOTAL LOSS). The leaver's line: "the last one out ..."
	if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
	{
		Records->NoteLastLeaver(LeaverKey, LeaverName);
	}
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] The last living crew member (%s) left with %d dead aboard: the all-dead end."), *LeaverName, Dead);
	StartCrewLostWait(FindTuning(this));
}

bool UCrewLossSubsystem::IsBarredFromRestart(const APlayerController* PC) const
{
	if (!PC || !PC->PlayerState)
	{
		return false;
	}
	if (const UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC); Spectate && Spectate->IsSpectating())
	{
		return true;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this);
	if (!Director || !Director->IsMissionActive() || !Records)
	{
		return false;
	}
	const FUniqueNetIdRepl& Id = PC->PlayerState->GetUniqueId();
	return Records->IsDeadThisMission(Id.IsValid() ? Id.ToString() : FString(), PC->PlayerState->GetPlayerName());
}

bool UCrewLossSubsystem::ServerHandleJoin(APlayerController* PC)
{
	UWorld* World = GetWorld();
	if (!IsServer() || !PC || !PC->PlayerState || !World)
	{
		return false;
	}
	TryBindMission();
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this);
	if (!Director || !Director->IsMissionActive() || !Records)
	{
		return false;
	}
	const FUniqueNetIdRepl& Id = PC->PlayerState->GetUniqueId();
	const FString NetId = Id.IsValid() ? Id.ToString() : FString();
	const FString Name = PC->PlayerState->GetPlayerName();
	// [Claude, 25 Dec 2026] (review V3): a join during the all-dead end (its wait, or its Payout) spectates until MissionStart
	const bool bDuringEnd = CrewLostDueTime >= 0.0 || Director->IsCrewLost();
	if (!bDuringEnd && !Records->IsDeadThisMission(NetId, Name))
	{
		// V3.7: a new player joins alive and is crew from now on
		Records->NoteCrewMember(GetPlayerKey(PC->PlayerState));
		return false;
	}
	// V3.6: dead this mission: no pawn, spectating at once (no delay), the old body as remains if it is still there
	APawn* Body = TTMCrewSpectateLocal::CrewSpectateFindBodyOf(World, Name);
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] %s joins %s: spectating%s."), *Name, bDuringEnd ? TEXT("during the all-dead end") : TEXT("dead"),
		Body ? TEXT(" (their body is still here)") : TEXT(""));
	ServerBeginSpectatingNow(PC, Body, false, ECrewDeathCause::None);
	return true;
}

void UCrewLossSubsystem::ServerBeginSpectatingNow(APlayerController* PC, APawn* Body, bool bAnnounce, ECrewDeathCause Cause)
{
	using namespace TTMCrewSpectateLocal;
	UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC);
	if (!PC || !Spectate)
	{
		return;
	}
	if (Body && PC->GetPawn() == Body)
	{
		PC->UnPossess();
		OnCrewUnpossessed.Broadcast(PC, Body);
	}
	if (AToTheMoonPlayerState* PS = PC->GetPlayerState<AToTheMoonPlayerState>())
	{
		PS->ServerSetCrewDead(true);
	}
	// No ServerRestartPlayer back into a free body (AToTheMoonGameMode::PlayerCanRestart refuses spectators too)
	PC->bPlayerIsWaiting = false;
	Spectate->ServerBeginSpectating(Body, bAnnounce ? TEXT("died") : TEXT("rejoined dead"));
	if (bAnnounce)
	{
		const FString Name = PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString(TEXT("A crew member"));
		CrewSpectateNotifyAll(GetWorld(), FString::Printf(TEXT("[Ship] %s has died (%s). Gibby is sorry for your loss."), *Name,
			CrewSpectateDeathNotice(Cause)));
	}
}

void UCrewLossSubsystem::ServerApplyLoneCrewPolicy(APlayerController* PC, APawn* Body)
{
	UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Body);
	if (!Vitals || Vitals->GetVitalState() != EVitalState::Dead)
	{
		return;
	}
	Vitals->ServerApplyLoneCrewPolicy(TEXT("Gibby's Lone Crew Policy"));
	if (PC)
	{
		// [Claude, 25 Dec 2026] the lives left with it (this one included); the last spare is used on the last life
		const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this);
		const int32 Left = FMath::Max(FindTuning(this).LoneCrewLives - (Records ? Records->GetLoneCrewPolicyUses() : 0), 1);
		PC->ClientMessage(Left <= 1 ? FString(TEXT("[Gibby] Gibby's Lone Crew Policy has been applied. That was your last spare. Please try much harder."))
			: FString::Printf(TEXT("[Gibby] Gibby's Lone Crew Policy has been applied. %d lives left. Please try harder."), Left));
	}
}

int32 UCrewLossSubsystem::GetLoneCrewLivesLeft(int32* OutMax) const
{
	const FCrewVitalsTuning& T = FindTuning(this);
	if (OutMax)
	{
		*OutMax = T.LoneCrewLives;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this);
	if (!T.bLoneCrewPolicy || T.LoneCrewLives <= 1 || !Records || !Director || !Director->IsMissionActive()
		|| !TTMCrewSpectateLocal::CrewSpectateIsRunPhase(Director->GetCurrentPhase()) || Director->IsCrewLost())
	{
		return -1;
	}
	int32 Connected = 0;
	CountAliveCrew(nullptr, &Connected);
	if (Connected != 1)
	{
		return -1;
	}
	return FMath::Max(T.LoneCrewLives - Records->GetLoneCrewPolicyUses(), 1);
}

void UCrewLossSubsystem::ServerRepossessBody(APlayerController* PC, APawn* Body, const TCHAR* Why)
{
	if (!PC || !Body || !IsServer())
	{
		return;
	}
	if (UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Body))
	{
		Vitals->ServerResetToFull(Why, true);
	}
	if (AController* Other = Body->GetController(); Other && Other != PC)
	{
		Other->UnPossess();
	}
	if (UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC))
	{
		Spectate->ServerEndSpectating(Why);
	}
	if (PC->GetPawn() && PC->GetPawn() != Body)
	{
		PC->UnPossess();
	}
	if (PC->GetPawn() != Body)
	{
		PC->Possess(Body);
	}
	if (AToTheMoonPlayerState* PS = PC->GetPlayerState<AToTheMoonPlayerState>())
	{
		PS->ServerSetCrewDead(false);
	}
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] %s back in %s (%s)."), *GetNameSafe(PC->PlayerState), *GetNameSafe(Body), Why ? Why : TEXT(""));
	OnCrewRepossessed.Broadcast(PC, Body);
}

bool UCrewLossSubsystem::ServerReviveSpectator(APlayerController* PC, const TCHAR* Why)
{
	UWorld* World = GetWorld();
	if (!PC || !PC->PlayerState || !World || !IsServer())
	{
		return false;
	}
	UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC);
	// Still in the body (the spectate delay, a pending Lone Crew Policy): that body, and its pending step is moot
	APawn* Body = PC->GetPawn();
	Pending.RemoveAll([PC](const FPendingDeath& Entry) { return Entry.PC.Get() == PC; });
	if (!IsValid(Body))
	{
		Body = Spectate ? Spectate->GetRemains() : nullptr;
	}
	if (!IsValid(Body) || (Body->GetController() && Body->GetController() != PC))
	{
		Body = TTMCrewSpectateLocal::CrewSpectateFindBodyOf(World, PC->PlayerState->GetPlayerName());
	}
	if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
	{
		const FUniqueNetIdRepl& Id = PC->PlayerState->GetUniqueId();
		Records->SetRevived(Records->FindStillDead(Id.IsValid() ? Id.ToString() : FString(), PC->PlayerState->GetPlayerName()));
	}
	if (Body)
	{
		ServerRepossessBody(PC, Body, Why);
		return true;
	}
	if (Spectate)
	{
		Spectate->ServerEndSpectating(Why);
	}
	if (AToTheMoonPlayerState* PS = PC->GetPlayerState<AToTheMoonPlayerState>())
	{
		PS->ServerSetCrewDead(false);
	}
	AGameModeBase* GameMode = World->GetAuthGameMode();
	if (GameMode && !PC->GetPawn())
	{
		GameMode->RestartPlayer(PC);
		if (ACharacter* NewBody = Cast<ACharacter>(PC->GetPawn()))
		{
			UCrewVitalsComponent::ServerMoveToCrewQuarters(NewBody);
		}
	}
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] %s restarted in a new pawn (%s)."), *PC->PlayerState->GetPlayerName(), Why ? Why : TEXT(""));
	if (PC->GetPawn())
	{
		OnCrewRepossessed.Broadcast(PC, PC->GetPawn());
	}
	return PC->GetPawn() != nullptr;
}

bool UCrewLossSubsystem::ServerBeginCrewLost(const TCHAR* Why, bool bFromWait)
{
	using namespace TTMCrewSpectateLocal;
	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	CrewLostDueTime = -1.0;
	if (!IsServer() || !Director || !Director->IsMissionActive() || Director->IsCrewLost())
	{
		return false;
	}
	const EMissionPhase Phase = Director->GetCurrentPhase();
	if (bFromWait)
	{
		// The wait is over: a debug Revive (or anyone back up) meanwhile cancels it. Joiners during the wait spectate, so
		// they never count here
		if (CountAliveCrew() > 0)
		{
			UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] The all-dead end is cancelled: someone is alive again."));
			return false;
		}
		// Something else reached Payout during the wait (the F7D.5b refusal): still a TOTAL LOSS, no second jump or bill
		if (Phase == EMissionPhase::Payout)
		{
			Director->ServerSetCrewLost(static_cast<uint8>(UDockingControlComponent::IsBerthRefused(this)
				? ECrewLostWhere::RefusedAtBerth : ECrewLostWhere::Docked));
			if (UPayoutComponent* Payout = UPayoutComponent::Get(this))
			{
				Payout->ServerRebuildSummary(TEXT("crew lost"), true);
			}
			UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] CREW LOST (%s) after the run reached Payout: TOTAL LOSS on the results."), Why ? Why : TEXT(""));
			return true;
		}
	}
	if (!CrewSpectateIsRunPhase(Phase))
	{
		return false;
	}
	const bool bDockedPhase = Phase == EMissionPhase::CargoUnload || Phase == EMissionPhase::ShoreLeave || Phase == EMissionPhase::Refuel;
	UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	// Review V3: during BERTH CLOSED the ship never latched: refused at the berth, not docked
	const bool bRefusedNow = !bDockedPhase && UDockingControlComponent::IsBerthRefused(this);
	ECrewLostWhere Where = !ULaunchSequenceComponent::IsShipInFlight(this) ? ECrewLostWhere::Pad
		: (bRefusedNow ? ECrewLostWhere::RefusedAtBerth
			: ((bDockedPhase || (Damage && Damage->IsBillFrozen())) ? ECrewLostWhere::Docked : ECrewLostWhere::Towed));
	UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] CREW LOST (%s) in %s: %s."), Why ? Why : TEXT(""),
		*UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString(),
		Where == ECrewLostWhere::Pad ? TEXT("on the pad") : Where == ECrewLostWhere::Docked ? TEXT("docked")
			: Where == ECrewLostWhere::RefusedAtBerth ? TEXT("refused at the berth, not docked") : TEXT("towed home"));
	OnCrewLostBegin.Broadcast(Where);
	if (Where == ECrewLostWhere::Towed && !(Damage && (Damage->IsTowed() || Damage->ServerTowForCrewLoss())))
	{
		Where = ECrewLostWhere::Docked;
	}
	Director->ServerSetCrewLost(static_cast<uint8>(Where));
	// Money until V4 (V3.8 point 7): the F7D.5b berth-refusal rules (no contract pay, fares refunded: UPayoutComponent
	// reads bCrewLost) and everything not delivered returned to sender, wherever the ship is (stage 17 V4: the pad and
	// docked too; once a mission: a refusal that billed first is not billed again); plus the tow in flight
	if (UDockingControlComponent* Docking = UDockingControlComponent::Get(this))
	{
		Docking->ServerBillReturnedToSender(NSLOCTEXT("CrewSpectate", "CrewLostWhy", "crew lost"));
	}
	// A Lone Crew Policy still pending (the debug CrewLostNow) spectates instead: nobody is left dead in their body
	for (FPendingDeath& Entry : Pending)
	{
		if (Entry.bLoneCrewPolicy)
		{
			if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
			{
				Records->SetLoneCrewPolicy(Entry.RecordIndex, false);
			}
		}
		Entry.bLoneCrewPolicy = false;
	}
	// Forward only, from any phase between Boarding and Refuel: systems that act on leaving their phase see an ordinary
	// jump, as with the F7D.5b berth refusal (the nav docks at once on Payout and calms the ship)
	if (!Director->JumpToPhase(EMissionPhase::Payout))
	{
		UE_LOG(LogCrewSpectate, Warning, TEXT("[Spectate] The all-dead jump to Payout failed (phase %s)."),
			*UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString());
	}
	return true;
}

void UCrewLossSubsystem::Poll()
{
	TryBindMission();
	RunPending(false);
	const double Now = GetServerNow();
	if (Now >= NextWatchRecheck)
	{
		NextWatchRecheck = Now + FindTuning(this).WatchRecheckSeconds;
		if (UWorld* World = GetWorld())
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(It->Get()))
				{
					Spectate->ServerRecheckWatch();
				}
			}
		}
	}
}

void UCrewLossSubsystem::RunPending(bool bFlushAll)
{
	const double Now = GetServerNow();
	TArray<FPendingDeath> Due;
	for (int32 Index = 0; Index < Pending.Num(); )
	{
		if (bFlushAll || Now >= Pending[Index].DueTime)
		{
			Due.Add(Pending[Index]);
			Pending.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}
	for (const FPendingDeath& Entry : Due)
	{
		APlayerController* PC = Entry.PC.Get();
		APawn* Body = Entry.Body.Get();
		const UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Body);
		// Revived meanwhile, left, or someone else's pawn now: nothing to do
		if (!PC || !Body || !Vitals || Vitals->GetVitalState() != EVitalState::Dead || PC->GetPawn() != Body)
		{
			// A policy use that never ran on a body still dead (someone else's pawn now): back on the dead list
			if (Entry.bLoneCrewPolicy && Vitals && Vitals->GetVitalState() == EVitalState::Dead)
			{
				if (UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this))
				{
					Records->SetLoneCrewPolicy(Entry.RecordIndex, false);
				}
			}
			continue;
		}
		if (Entry.bLoneCrewPolicy)
		{
			ServerApplyLoneCrewPolicy(PC, Body);
		}
		else
		{
			ServerBeginSpectatingNow(PC, Body, true, Entry.Cause);
		}
	}
	if (CrewLostDueTime >= 0.0 && (bFlushAll || Now >= CrewLostDueTime))
	{
		ServerBeginCrewLost(TEXT("nobody is left alive"), true);
	}
}

void UCrewLossSubsystem::TestFlushPending()
{
	RunPending(true);
	NextWatchRecheck = 0.0;
	Poll();
}

void UCrewLossSubsystem::HandleMissionStarting()
{
	UWorld* World = GetWorld();
	if (!IsServer() || !World)
	{
		return;
	}
	Pending.Reset();
	CrewLostDueTime = -1.0;
	UCrewVitalsRecords* Records = UCrewVitalsRecords::Get(this);
	if (Records)
	{
		Records->NoteMissionStart(GetServerNow());
	}
	// V3.9: every controller with no pawn (dead, rejoined dead, a debug BodyUnpossess) back in its own body, or a new pawn
	TArray<APlayerController*> Controllers;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->PlayerState)
		{
			Controllers.Add(PC);
		}
	}
	TSet<APawn*> Claimed;
	for (APlayerController* PC : Controllers)
	{
		if (PC->GetPawn())
		{
			Claimed.Add(PC->GetPawn());
		}
	}
	int32 Restored = 0;
	for (APlayerController* PC : Controllers)
	{
		if (APawn* Own = PC->GetPawn())
		{
			// Died inside the spectate delay (its pending entry is dropped above): still in that body, so reset it here
			const UCrewVitalsComponent* OwnVitals = UCrewVitalsComponent::Get(Own);
			if (OwnVitals && OwnVitals->GetVitalState() == EVitalState::Dead)
			{
				ServerRepossessBody(PC, Own, TEXT("MissionStart"));
				++Restored;
			}
			continue;
		}
		++Restored;
		UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC);
		APawn* Body = Spectate ? Spectate->GetRemains() : nullptr;
		if (!IsValid(Body) || Body->GetController())
		{
			Body = TTMCrewSpectateLocal::CrewSpectateFindBodyOf(World, PC->PlayerState->GetPlayerName());
		}
		if (Body && !Claimed.Contains(Body))
		{
			Claimed.Add(Body);
			ServerRepossessBody(PC, Body, TEXT("MissionStart"));
			continue;
		}
		if (Spectate)
		{
			Spectate->ServerEndSpectating(TEXT("MissionStart"));
		}
		if (AGameModeBase* GameMode = World->GetAuthGameMode())
		{
			GameMode->RestartPlayer(PC);
		}
		// The ship is home now, so the start spot is the boarding PlayerStart on the depot floor: the dead come back in
		// the crew quarters instead, on their own spot, like a crew body reset there
		if (ACharacter* NewBody = Cast<ACharacter>(PC->GetPawn()))
		{
			UCrewVitalsComponent::ServerMoveToCrewQuarters(NewBody);
		}
		UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] MissionStart: %s has no body: RestartPlayer (%s)."), *PC->PlayerState->GetPlayerName(),
			PC->GetPawn() ? *PC->GetPawn()->GetName() : TEXT("no pawn"));
		if (PC->GetPawn())
		{
			Claimed.Add(PC->GetPawn());
			OnCrewRepossessed.Broadcast(PC, PC->GetPawn());
		}
	}
	for (APlayerController* PC : Controllers)
	{
		if (AToTheMoonPlayerState* PS = PC->GetPlayerState<AToTheMoonPlayerState>())
		{
			PS->ServerSetCrewDead(false);
		}
		if (Records)
		{
			Records->NoteCrewMember(GetPlayerKey(PC->PlayerState));
		}
	}
	// [Claude, 25 Dec 2026] (review V3): the only place the dead come back without a debug Revive
	if (Restored > 0)
	{
		TTMCrewSpectateLocal::CrewSpectateNotifyAll(World, TEXT("[Ship] HR found your paperwork. Back to work."));
	}
	// The bodies of players who are gone: reset first (no left-while-down record for the new mission), then destroyed
	TArray<ACharacter*> Orphans;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (IsValid(*It) && !It->GetController() && UCrewVitalsComponent::Get(*It) && !Claimed.Contains(*It))
		{
			Orphans.Add(*It);
		}
	}
	for (ACharacter* Orphan : Orphans)
	{
		UCrewVitalsComponent* Vitals = UCrewVitalsComponent::Get(Orphan);
		UE_LOG(LogCrewSpectate, Log, TEXT("[Spectate] MissionStart: %s's body (%s) is destroyed (the player is gone)."),
			*Vitals->GetCrewName(), *Orphan->GetName());
		Vitals->ServerResetToFull(TEXT("MissionStart orphan"), false);
		Orphan->Destroy();
	}
}

FString UCrewLossSubsystem::Describe() const
{
	TArray<FString> Specs;
	if (const UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(It->Get());
			if (Spectate && Spectate->IsSpectating())
			{
				Specs.Add(FString::Printf(TEXT("%s watching %s"), *GetNameSafe(It->Get()->PlayerState), *Spectate->DescribeWatchTarget()));
			}
		}
	}
	int32 Dead = 0;
	int32 Connected = 0;
	const int32 Alive = CountAliveCrew(&Dead, &Connected);
	const double Now = GetServerNow();
	const FString Lost = CrewLostDueTime >= 0.0 ? FString::Printf(TEXT("in %.1f s"), FMath::Max(0.0, CrewLostDueTime - Now)) : FString(TEXT("not pending"));
	return FString::Printf(TEXT("alive %d / dead %d / connected %d | pending %d | crew lost %s | spectators: %s"), Alive, Dead, Connected,
		Pending.Num(), *Lost, Specs.Num() > 0 ? *FString::Join(Specs, TEXT(", ")) : TEXT("none"));
}

// =====================================================================================================================
// TTMCrewSpectate (local HUD)

bool TTMCrewSpectate::IsLocalSpectator(const APlayerController* PC)
{
	if (!PC || PC->GetPawn())
	{
		return false;
	}
	const UCrewSpectateComponent* Spectate = UCrewSpectateComponent::Get(PC);
	const AToTheMoonPlayerState* PS = PC->GetPlayerState<AToTheMoonPlayerState>();
	return (Spectate && Spectate->IsSpectating()) || (PS && PS->IsCrewDead());
}

void TTMCrewSpectate::DrawHeckleMarkers(AHUD* HUD, UCanvas* Canvas, float TextScale)
{
	using namespace TTMCrewSpectateLocal;
	UWorld* World = HUD ? HUD->GetWorld() : nullptr;
	if (!World || !Canvas || !GEngine)
	{
		return;
	}
	const double Now = CrewSpectateServerNow(World);
	for (TActorIterator<AHecklePingMarker> It(World); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		const FVector Screen = Canvas->Project(It->GetActorLocation(), false);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}
		// V5: the Signal Blue diamond with an Ink "!", 40 px at any distance, and the label on a dark pill
		const float Age = It->SpawnServerTime > 0.0 ? static_cast<float>(FMath::Max(0.0, Now - It->SpawnServerTime)) : 1.0f;
		TTMVitalsFx::DrawHeckleDiamond(Canvas, FVector2D(Screen.X, Screen.Y), It->Label, Age, It->LifeSeconds, TextScale);
	}
}

bool TTMCrewSpectate::IsCrewLostCardShowing(const UObject* WorldContextObject)
{
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	if (!Director || !Director->IsCrewLost())
	{
		return false;
	}
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const double Since = TTMCrewSpectateLocal::CrewSpectateServerNow(World) - Director->GetPhaseState().CrewLostServerTime;
	return Since >= 0.0 && Since < UCrewLossSubsystem::FindTuning(WorldContextObject).CrewLostCardSeconds;
}

void TTMCrewSpectate::DrawCrewLostCard(const UObject* WorldContextObject, UCanvas* Canvas, float TextScale)
{
	using namespace TTMCrewSpectateLocal;
	if (!Canvas || !GEngine || !IsCrewLostCardShowing(WorldContextObject))
	{
		return;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
	const ECrewLostWhere Where = static_cast<ECrewLostWhere>(Director->GetPhaseState().CrewLostWhere);
	const TCHAR* Line = Where == ECrewLostWhere::Towed ? TEXT("Gopher Recovery Tug #7 is towing the ship home.")
		: Where == ECrewLostWhere::Pad ? TEXT("The ship never left the pad.")
		: Where == ECrewLostWhere::RefusedAtBerth ? TEXT("Refused at the berth. The depot tug will see to the ship.")
		: TEXT("The ground crew will see to the ship.");
	// V5: the INTEROFFICE MEMO card over the dimmed world (its sting is UVitalsFxSubsystem's, on the live edge only)
	TTMVitalsFx::DrawCrewLostMemo(Canvas, TextScale, Line);
}

bool TTMCrewSpectate::BuildCrewDownLine(const UObject* WorldContextObject, FString& OutLine)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	TArray<FString> Parts;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const UCrewVitalsComponent* Vitals = IsValid(*It) ? UCrewVitalsComponent::Get(*It) : nullptr;
		if (!Vitals || !Vitals->IsDown() || TTMEvaPhysicsBridge::IsOutside(*It))
		{
			continue;
		}
		// Down crew outside keep their CREW OUTSIDE tags; here the hold or any fore space ("cabin")
		const ETTMAirSpace Space = TTMShipAir::Read(*It).Space;
		const TCHAR* Place = Space == ETTMAirSpace::Hold ? TEXT("hold") : (Space == ETTMAirSpace::Fore ? TEXT("cabin") : TEXT("outside"));
		const FString Tag = Vitals->BuildPilotTag();	// ", DECEASED" / ", BLACKED OUT 0:09"
		Parts.Add(FString::Printf(TEXT("%s %s (%s)"), *Vitals->GetCrewName(), Tag.Len() > 2 ? *Tag.Mid(2) : TEXT("DOWN"), Place));
	}
	if (Parts.Num() == 0)
	{
		return false;
	}
	Parts.Sort();
	OutLine = TEXT("CREW DOWN: ") + FString::Join(Parts, TEXT(" | "));
	return true;
}
