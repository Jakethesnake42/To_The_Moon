// Copyright Epic Games, Inc. All Rights Reserved.


#include "ToTheMoonPlayerController.h"
#include "Vitals/VitalsFx.h"
#include "Vitals/CrewSpectate.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "ToTheMoonCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "ToTheMoon.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "ToTheMoonGameMode.h"
#include "ToTheMoonHUD.h"
#include "Mission/MissionDirectorComponent.h"
#include "Engine/Console.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoManifestComponent.h"
#include "Cargo/LaunchReadyButton.h"
#include "Cargo/UseInteractable.h"
#include "Preflight/LaunchKey.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Arrival/ArrivalSequenceComponent.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Refuel/RefuelComponent.h"
#include "Payout/PayoutComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Passengers/InFlightEventComponent.h"
#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerSeat.h"
#include "Passengers/TicketCheckComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/PilotSeat.h"
#include "Flight/CrewJumpSeat.h"
#include "Flight/PillboxGunnerSeat.h"
#include "Flight/PillboxTurret.h"
#include "Flight/PillboxGun.h"
#include "Flight/PillboxGunFeedback.h"
#include "Components/BoxComponent.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Flight/RadarScopeComponent.h"
#include "Flight/HullCamMonitor.h"
#include "Docking/DockingControlComponent.h"
#include "Damage/ShipDamageComponent.h"
#include "Damage/FlyDamageFeedbackSubsystem.h"
#include "Physics/GrabberComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Repair/RepairTool.h"
#include "Repair/ExtinguisherTool.h"
#include "Repair/ShipRepairComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaDebug.h"
#include "Vitals/CrewVitalsComponent.h"
#include "Vitals/ShipAir.h"
#include "Vitals/AirCanister.h"
#include "Vitals/VitalsHud.h"
#include "Physics/CrewBodyBridge.h"
#include "GameFramework/Character.h"
#include "EVA/EvaJobComponent.h"
#include "EVA/EvaOuterJobPoint.h"
#include "EVA/OutsideStateComponent.h"
#include "Company/CompanyComponent.h"
#include "Company/WishBookWidget.h"
#include "Company/WishBookLectern.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "GameFramework/PawnMovementComponent.h"

namespace TTMPaxTraceHelpers
{
	/** A passenger over the player's shoulder (attached to the pawn) never blocks the player's own traces. */
	void IgnoreAttachedActors(const AActor* PlayerPawn, FCollisionQueryParams& Params)
	{
		if (!PlayerPawn)
		{
			return;
		}
		TArray<AActor*> Attached;
		PlayerPawn->GetAttachedActors(Attached, /*bResetArray*/ true, /*bRecursivelyIncludeAttachedActors*/ true);
		Params.AddIgnoredActors(Attached);
	}

	/** Standing passengers this player can't Use (stage 12: Serve and Calm make some usable) are never in the way of
	 *  Use (a seated one stands for its seat), so the check buttons, the launch key and the seats behind them still work
	 *  with a passenger in the aisle. */
	void IgnoreStandingPassengers(const UWorld* World, FCollisionQueryParams& Params, const AActor* Except, const APlayerController* User)
	{
		if (!World)
		{
			return;
		}
		for (TActorIterator<APassengerCharacter> It(World); It; ++It)
		{
			if (*It != Except && !It->GetNetState().Seat && It->GetUseActionFor(User) == EPassengerUseAction::None)
			{
				Params.AddIgnoredActor(*It);
			}
		}
	}
}

AToTheMoonPlayerController::AToTheMoonPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AToTheMoonCameraManager::StaticClass();
	// Stage 17 V3: a dead player's spectating (watch list, view target, the spectate keys)
	CreateDefaultSubobject<UCrewSpectateComponent>(TEXT("CrewSpectate"));
}

void AToTheMoonPlayerController::BeginPlay()
{
	Super::BeginPlay();

	
	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogToTheMoon, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AToTheMoonPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}

	// Use (hold on the Ready to Launch button and other IUseInteractable actors)
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (UseAction)
		{
			EnhancedInput->BindAction(UseAction, ETriggerEvent::Started, this, &AToTheMoonPlayerController::OnUsePressed);
			EnhancedInput->BindAction(UseAction, ETriggerEvent::Completed, this, &AToTheMoonPlayerController::OnUseReleased);
			EnhancedInput->BindAction(UseAction, ETriggerEvent::Canceled, this, &AToTheMoonPlayerController::OnUseReleased);
		}
		else if (IsLocalPlayerController())
		{
			UE_LOG(LogCargo, Warning, TEXT("%s has no UseAction set: the Use input (Ready to Launch button) will not work."), *GetClass()->GetName());
		}
	}
	
}

bool AToTheMoonPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

// ---------------------------------------------------------------------------------------------------------------
// Use interaction. Local: trace, input, progress. Server: range, line of sight, hold time, the target's rules.

namespace TTMUseInteractionHelpers
{
	// The local hold bar fills over HoldSeconds + this, so a player who waits for 100% has really held long enough
	// on the server too (absorbs RPC jitter and the server's 0.05 s check tick).
	constexpr float UseHudProgressMarginSeconds = 0.1f;

	// The crosshair may slip off the target this long (a network correction nudging the camera, a crewmate walking
	// through the line) before the local hold lets go.
	constexpr float UseLookAwayGraceSeconds = 0.2f;

	// Server: lag allowance = the player's ping + this (seconds), before the caps.
	constexpr float UseLagAllowanceBaseSeconds = 0.15f;

	// Server: a client-reported hold time above this is nonsense and gets clamped (seconds).
	constexpr float UseMaxReportedHoldSeconds = 60.0f;

	// Server, continuous holds: something may pass between the eyes and the target this long (a crate swinging by)
	// before the hold ends for lost sight.
	constexpr float UseContinuousSightGraceSeconds = 0.3f;

	FString DescribeUser(const APlayerController* PC)
	{
		return GetNameSafe(PC ? PC->PlayerState.Get() : nullptr);
	}
}

void AToTheMoonPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (!IsLocalController())
	{
		return;
	}

	// The results screen (Payout / Complete) comes and goes with the replicated phase and summary
	RefreshRunResultsVisibility();

	UseFocusActor = TraceForUsable();
	// Extinguisher recoil lives in the movement component (predicted), not here

	// Looking away lets go, after a short grace so a one-frame slip doesn't cancel the hold
	if (LocalUseTarget.IsValid())
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (UseFocusActor.Get() == LocalUseTarget.Get())
		{
			LocalUseFocusLostTime = -1.0;
		}
		else if (LocalUseFocusLostTime < 0.0)
		{
			LocalUseFocusLostTime = Now;
		}
		else if (Now - LocalUseFocusLostTime >= TTMUseInteractionHelpers::UseLookAwayGraceSeconds)
		{
			StopLocalUse(TEXT("looked away"));
		}
	}
}

void AToTheMoonPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Drop-out mid-hold: release the button so its pressed count stays right
	if (HasAuthority() && ServerUseTarget.IsValid())
	{
		ServerFinishUse(false, true, TEXT("cancelled: controller ended play"));
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ServerUseTimerHandle);
	}

	if (RunResultsWidget)
	{
		RunResultsWidget->RemoveFromParent();
		RunResultsWidget = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void AToTheMoonPlayerController::OnUnPossess()
{
	// No pawn, no hands: end the hold (a dead man's handle stops the pump)
	if (HasAuthority() && ServerUseTarget.IsValid())
	{
		ServerFinishUse(false, true, TEXT("cancelled: unpossessed"));
	}

	Super::OnUnPossess();
}

void AToTheMoonPlayerController::ServerEndAllUsesOn(AActor* Target, const FString& Why)
{
	UWorld* World = Target ? Target->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(It->Get());
		if (PC && PC->ServerUseTarget.Get() == Target)
		{
			PC->ServerFinishUse(false, true, FString::Printf(TEXT("cancelled by the target: %s"), *Why));
		}
	}
}

void AToTheMoonPlayerController::ServerCancelOwnUse(const TCHAR* Why)
{
	if (HasAuthority() && ServerUseTarget.IsValid())
	{
		ServerFinishUse(false, true, FString::Printf(TEXT("cancelled: %s"), Why ? Why : TEXT("")));
	}
}

AActor* AToTheMoonPlayerController::TraceForUsable() const
{
	UWorld* World = GetWorld();
	if (!World || !GetPawn())
	{
		return nullptr;
	}
	// Stage 17 V2: blacked out, waking or dead: nothing is usable
	if (TTMVitalsView::IsLookLocked(this))
	{
		return nullptr;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewLocation, ViewRotation);

	// F5.8: an extinguisher in hand is always the Use target (Spray where you look)
	ARepairTool* HeldTool = ARepairTool::GetHeldTool(GetPawn());
	if (AExtinguisherTool* HeldCan = Cast<AExtinguisherTool>(HeldTool))
	{
		if (HeldCan->CanUse(this))
		{
			return HeldCan;
		}
	}
	// Stage 17 V2.7: a spare air canister aimed at a crewmate (or a passenger, to refuse) is the Use target: it wins over
	// any other Use there
	if (AAirCanisterTool* Canister = AAirCanisterTool::GetUseTargetFor(this))
	{
		return Canister;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMUseTrace), false, GetPawn());
	TTMPaxTraceHelpers::IgnoreAttachedActors(GetPawn(), Params);
	// Seated: your own seat's use zone is round your head, so it is never what you look at (the controls in reach are;
	// Use on nothing still gets up, below, and so does Space)
	APilotSeat* const OwnSeat = APilotSeat::FindSeatOccupiedBy(GetPawn());
	if (OwnSeat)
	{
		// Cabin refit: strapped into a jump seat, nothing is in reach: Use always gets up. Pillbox P1: the same up in the
		// dome (the cord is below you)
		if (Cast<ACrewJumpSeat>(OwnSeat) || Cast<APillboxGunnerSeat>(OwnSeat))
		{
			return OwnSeat;
		}
		Params.AddIgnoredActor(OwnSeat);
	}
	// A tool carried along the view (the welder's torch) is never in the way of what it is pointed at
	if (HeldTool)
	{
		Params.AddIgnoredActor(HeldTool);
	}
	TTMPaxTraceHelpers::IgnoreStandingPassengers(World, Params, nullptr, this);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * UseReach, ECC_Visibility, Params))
	{
		AActor* HitActor = Hit.GetActor();

		// A passenger: Serve or Calm for this player (stage 12), else a seated one stands for their seat (Use buckles)
		if (APassengerCharacter* HitPassenger = Cast<APassengerCharacter>(HitActor))
		{
			if (HitPassenger->GetUseActionFor(this) != EPassengerUseAction::None)
			{
				return HitPassenger;
			}
			return HitPassenger->GetNetState().Seat.Get();
		}

		// Pillbox P1: the turret is usable only at its pull cord; its collar, dome and barrels are hull (no prompt, no Use)
		const APillboxTurret* HitTurret = Cast<APillboxTurret>(HitActor);
		const bool bTurretShell = HitTurret && Hit.GetComponent() != HitTurret->GetCordUseZone();

		// A crewmate is never a Use target (F6c: a crew pawn is usable only as its owner's own D-ring, below)
		if (HitActor && !bTurretShell && HitActor->Implements<UUseInteractable>() && !Cast<APawn>(HitActor))
		{
			return HitActor;
		}

		// A prop that stands for a usable actor (the seated depot nozzle stands for the fuel port: Use on it braces)
		AActor* Redirect = URefuelComponent::GetUseRedirect(HitActor);
		if (Redirect && Redirect->Implements<UUseInteractable>())
		{
			return Redirect;
		}
		// F6b: a seated hull plate or the antenna dish stands for its zone's outside job point
		AActor* JobRedirect = UEvaJobComponent::GetUseRedirect(HitActor);
		if (JobRedirect && JobRedirect->Implements<UUseInteractable>())
		{
			return JobRedirect;
		}
	}

	// Seated pilot: Use on nothing usable gets up (the AUTO button and other controls in reach still win)
	if (OwnSeat)
	{
		return OwnSeat;
	}

	// F6c: outside and clipped, looking down at your chest with nothing usable in view: your own D-ring (hold to unclip)
	if (const UOutsideStateComponent* OwnOutside = UOutsideStateComponent::Get(GetPawn()); OwnOutside && OwnOutside->CanUnclipSelf(this, true))
	{
		return GetPawn();
	}

	// F5.3: a welder with nothing to weld in front of it makes a harmless shower of sparks (it is its own target)
	if (AWelderTool* HeldWelder = Cast<AWelderTool>(HeldTool))
	{
		if (HeldWelder->CanUse(this))
		{
			return HeldWelder;
		}
	}
	return nullptr;
}

float AToTheMoonPlayerController::GetLocalUseProgress() const
{
	const IUseInteractable* Usable = Cast<IUseInteractable>(LocalUseTarget.Get());
	const UWorld* World = GetWorld();
	if (!Usable || !World)
	{
		return -1.0f;
	}

	// A continuous hold has no progress: 0 just means "holding"
	if (Usable->IsContinuousHold())
	{
		return 0.0f;
	}

	const float HoldSeconds = Usable->GetUseHoldSecondsFor(this);
	if (HoldSeconds <= 0.0f)
	{
		return 1.0f;
	}
	const float DisplaySeconds = HoldSeconds + TTMUseInteractionHelpers::UseHudProgressMarginSeconds;
	return FMath::Clamp(static_cast<float>(World->GetTimeSeconds() - LocalUseStartTime) / DisplaySeconds, 0.0f, 1.0f);
}

FText AToTheMoonPlayerController::GetUseKeyLabel() const
{
	// TODO: show the gamepad key when the player last used a gamepad (no input-device tracking yet)
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (UseAction && Subsystem)
	{
		const TArray<FKey> Keys = Subsystem->QueryKeysMappedToAction(UseAction);
		const FKey* Picked = Keys.FindByPredicate([](const FKey& Key) { return !Key.IsGamepadKey() && !Key.IsTouch(); });
		// R2 editor round: after a reconnect the live query can hold only the gamepad key ("Gamepad Face Button Left").
		// Look for the keyboard key in the default contexts before falling back to a gamepad key.
		FKey FromDefaults;
		if (!Picked)
		{
			for (const TArray<UInputMappingContext*>* Contexts : { &DefaultMappingContexts, &MobileExcludedMappingContexts })
			{
				for (const UInputMappingContext* Context : *Contexts)
				{
					if (!Context)
					{
						continue;
					}
					for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
					{
						if (!FromDefaults.IsValid() && Mapping.Action == UseAction && !Mapping.Key.IsGamepadKey() && !Mapping.Key.IsTouch())
						{
							FromDefaults = Mapping.Key;
						}
					}
				}
			}
			Picked = FromDefaults.IsValid() ? &FromDefaults : nullptr;
		}
		if (!Picked && Keys.Num() > 0)
		{
			Picked = &Keys[0];
		}
		if (Picked)
		{
			return Picked->GetDisplayName(false);
		}
	}
	return NSLOCTEXT("ToTheMoon", "UseKeyUnbound", "Use");
}

bool AToTheMoonPlayerController::IsUseKey(const FKey& Key) const
{
	if (!UseAction || !Key.IsValid())
	{
		return false;
	}
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (Subsystem && Subsystem->QueryKeysMappedToAction(UseAction).Contains(Key))
	{
		return true;
	}
	for (const TArray<UInputMappingContext*>* Contexts : { &DefaultMappingContexts, &MobileExcludedMappingContexts })
	{
		for (const UInputMappingContext* Context : *Contexts)
		{
			if (Context && Context->GetMappings().ContainsByPredicate([this, &Key](const FEnhancedActionKeyMapping& Mapping)
				{ return Mapping.Action == UseAction && Mapping.Key == Key; }))
			{
				return true;
			}
		}
	}
	return false;
}

void AToTheMoonPlayerController::OnUsePressed()
{
	// Stage 17 V2: no Use while blacked out, waking or dead
	if (TTMVitalsView::IsLookLocked(this))
	{
		return;
	}
	AActor* Target = UseFocusActor.IsValid() ? UseFocusActor.Get() : TraceForUsable();
	if (!Target)
	{
		return;
	}

	// F6b: an outside job plays its swing's clang (the rivet gun, the scrape) here at once; the server's step follows
	if (const AEvaOuterJobPoint* JobPoint = Cast<AEvaOuterJobPoint>(Target))
	{
		if (UEvaJobComponent* Jobs = UEvaJobComponent::Get(this))
		{
			Jobs->PredictLocalUse(JobPoint->GetZone(), this);
		}
	}

	// Local state first: on a listen server the RPC runs (and may answer) immediately
	++LocalUseHoldId;
	LocalUseTarget = Target;
	LocalUseStartTime = GetWorld()->GetTimeSeconds();
	LocalUseFocusLostTime = -1.0;
	ServerBeginUse(Target, LocalUseHoldId);
}

void AToTheMoonPlayerController::OnUseReleased()
{
	StopLocalUse(TEXT("released"));
}

void AToTheMoonPlayerController::StopLocalUse(const TCHAR* Why)
{
	if (LocalUseTarget.IsValid())
	{
		const float HeldSeconds = static_cast<float>(GetWorld()->GetTimeSeconds() - LocalUseStartTime);
		UE_LOG(LogCargo, Log, TEXT("Use (local) #%d on %s: %s after %.2f s."), LocalUseHoldId, *GetNameSafe(LocalUseTarget.Get()), Why, HeldSeconds);
		LocalUseTarget.Reset();
		LocalUseFocusLostTime = -1.0;
		ServerEndUse(LocalUseHoldId, HeldSeconds);
	}
}

void AToTheMoonPlayerController::ServerBeginUse_Implementation(AActor* Target, uint8 HoldId)
{
	const FString User = TTMUseInteractionHelpers::DescribeUser(this);

	// A new press replaces an old hold (the client already moved on, so no reply for the old one)
	if (ServerUseTarget.IsValid())
	{
		ServerFinishUse(false, false, FString::Printf(TEXT("replaced by press #%d"), HoldId));
	}

	IUseInteractable* Usable = Cast<IUseInteractable>(Target);
	if (!Usable)
	{
		UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s refused: not usable."), HoldId, *GetNameSafe(Target), *User);
		ClientUseEnded(HoldId, false);
		return;
	}

	// Stage 17 V2: a blacked-out, waking or dead crew member uses nothing
	if (const ACharacter* OwnCharacter = GetPawn<ACharacter>(); OwnCharacter
		&& (UCrewVitalsComponent::IsDown(OwnCharacter) || TTMCrewBody::IsInputLocked(OwnCharacter)))
	{
		UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s refused: down."), HoldId, *GetNameSafe(Target), *User);
		ClientUseEnded(HoldId, false);
		return;
	}

	// Cabin refit: a crew member strapped into a jump seat can only get up (no controls from it)
	if (const ACrewJumpSeat* JumpSeat = ACrewJumpSeat::FindJumpSeatOccupiedBy(GetPawn()); JumpSeat && JumpSeat != Target)
	{
		UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s refused: strapped into %s."), HoldId, *GetNameSafe(Target), *User, *JumpSeat->GetName());
		ClientMessage(ACrewJumpSeat::GetNoControlsRefusal().ToString());
		ClientUseEnded(HoldId, false);
		return;
	}

	if (!IsWithinUseReach(Target))
	{
		UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s refused: out of reach."), HoldId, *GetNameSafe(Target), *User);
		ClientUseEnded(HoldId, false);
		return;
	}

	if (!HasUseLineOfSight(Target))
	{
		UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s refused: no line of sight."), HoldId, *GetNameSafe(Target), *User);
		ClientUseEnded(HoldId, false);
		return;
	}

	FText Refusal;
	if (!Usable->CanStartUse(this, Refusal))
	{
		UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s refused: %s"), HoldId, *GetNameSafe(Target), *User, *Refusal.ToString());
		if (!Refusal.IsEmpty())
		{
			ClientMessage(Refusal.ToString());
		}
		ClientUseEnded(HoldId, false);
		return;
	}

	ServerUseTarget = Target;
	ServerUseHoldId = HoldId;
	ServerUseStartTime = GetWorld()->GetTimeSeconds();
	ServerUseSightLostTime = -1.0;
	Usable->OnUseStarted(this);

	// A continuous hold never completes: the tick only checks reach, sight and the target's own rule
	if (Usable->IsContinuousHold())
	{
		UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s: accepted, continuous hold."), HoldId, *GetNameSafe(Target), *User);
		GetWorld()->GetTimerManager().SetTimer(ServerUseTimerHandle, this, &AToTheMoonPlayerController::ServerTickUse, 0.05f, true);
		return;
	}

	const float HoldSeconds = Usable->GetUseHoldSecondsFor(this);
	UE_LOG(LogCargo, Log, TEXT("Use begin #%d on %s by %s: accepted, hold %.2f s."), HoldId, *GetNameSafe(Target), *User, HoldSeconds);

	if (HoldSeconds <= 0.0f)
	{
		ServerFinishUse(true, true, TEXT("instant use"));
		return;
	}

	// Checks range and hold time 20 times a second
	GetWorld()->GetTimerManager().SetTimer(ServerUseTimerHandle, this, &AToTheMoonPlayerController::ServerTickUse, 0.05f, true);
}

void AToTheMoonPlayerController::ServerEndUse_Implementation(uint8 HoldId, float ClientHeldSeconds)
{
	const FString User = TTMUseInteractionHelpers::DescribeUser(this);

	// Never trust the number as sent
	const float ReportedSeconds = FMath::IsFinite(ClientHeldSeconds)
		? FMath::Clamp(ClientHeldSeconds, 0.0f, TTMUseInteractionHelpers::UseMaxReportedHoldSeconds)
		: 0.0f;

	AActor* Target = ServerUseTarget.Get();
	if (!Target || HoldId != ServerUseHoldId)
	{
		// The hold was refused, already completed or cancelled here, or this release belongs to an older press
		UE_LOG(LogCargo, Log, TEXT("Use end #%d by %s (client held %.2f s): ignored, no matching hold on the server (current: %s #%d)."),
			HoldId, *User, ReportedSeconds, *GetNameSafe(Target), ServerUseHoldId);
		return;
	}

	const IUseInteractable* HeldUsable = Cast<IUseInteractable>(Target);
	if (HeldUsable && HeldUsable->IsContinuousHold())
	{
		ServerFinishUse(false, false, FString::Printf(TEXT("released: continuous hold ended after %.2f s (client held %.2f s)"),
			static_cast<float>(GetWorld()->GetTimeSeconds() - ServerUseStartTime), ReportedSeconds));
		return;
	}

	const float HoldSeconds = HeldUsable ? HeldUsable->GetUseHoldSecondsFor(this) : 0.0f;
	const float ServerSeconds = static_cast<float>(GetWorld()->GetTimeSeconds() - ServerUseStartTime);
	const float Allowance = GetUseHoldLagAllowance(HoldSeconds);

	// The begin RPC can reach the server late (lost packet, resent), so the server's own count runs short. Credit the
	// client's measured hold, but never more than the server's count + the lag allowance.
	const float CreditedSeconds = FMath::Max(ServerSeconds, FMath::Min(ReportedSeconds, ServerSeconds + Allowance));
	const FString Detail = FString::Printf(TEXT("released: client held %.2f s, server counted %.2f s, allowance %.2f s, credited %.2f of %.2f s"),
		ReportedSeconds, ServerSeconds, Allowance, CreditedSeconds, HoldSeconds);

	if (!HeldUsable)
	{
		ServerFinishUse(false, false, Detail + TEXT(" -> cancelled (target no longer usable)"));
	}
	else if (!IsWithinUseReach(Target))
	{
		ServerFinishUse(false, false, Detail + TEXT(" -> cancelled (out of reach)"));
	}
	else if (CreditedSeconds >= HoldSeconds)
	{
		// The client already let go, so no reply either way
		ServerFinishUse(true, false, Detail + TEXT(" -> complete"));
	}
	else
	{
		ServerFinishUse(false, false, Detail + TEXT(" -> cancelled (too short)"));
	}
}

void AToTheMoonPlayerController::ClientUseEnded_Implementation(uint8 HoldId, bool bCompleted)
{
	// A late answer for an older press must not cancel the current one
	if (HoldId != LocalUseHoldId)
	{
		UE_LOG(LogCargo, Log, TEXT("Use (local): server ended old press #%d (%s); current press is #%d, ignored."),
			HoldId, bCompleted ? TEXT("completed") : TEXT("not completed"), LocalUseHoldId);
		return;
	}

	if (LocalUseTarget.IsValid())
	{
		UE_LOG(LogCargo, Log, TEXT("Use (local) #%d on %s: server ended it (%s)."),
			HoldId, *GetNameSafe(LocalUseTarget.Get()), bCompleted ? TEXT("completed") : TEXT("refused or cancelled"));
	}
	LocalUseTarget.Reset();
	LocalUseFocusLostTime = -1.0;
}

void AToTheMoonPlayerController::ServerTickUse()
{
	AActor* Target = ServerUseTarget.Get();
	const IUseInteractable* Usable = Cast<IUseInteractable>(Target);
	if (!Usable)
	{
		ServerFinishUse(false, true, TEXT("cancelled: target gone"));
		return;
	}

	if (!IsWithinUseReach(Target))
	{
		ServerFinishUse(false, true, TEXT("cancelled: walked out of reach"));
		return;
	}

	if (Usable->IsContinuousHold())
	{
		// Held for as long as the player stays in reach and sight and the target still allows it
		const double Now = GetWorld()->GetTimeSeconds();
		if (HasUseLineOfSight(Target))
		{
			ServerUseSightLostTime = -1.0;
		}
		else if (ServerUseSightLostTime < 0.0)
		{
			ServerUseSightLostTime = Now;
		}
		else if (Now - ServerUseSightLostTime >= TTMUseInteractionHelpers::UseContinuousSightGraceSeconds)
		{
			ServerFinishUse(false, true, TEXT("cancelled: lost sight of it"));
			return;
		}

		if (!Usable->CanContinueUse(this))
		{
			ServerFinishUse(false, true, TEXT("cancelled: the target ended the hold"));
		}
		return;
	}

	// Timed holds too: the target can end it early (a passenger carried off or thrown mid-Serve / mid-Calm)
	if (!Usable->CanContinueUse(this))
	{
		ServerFinishUse(false, true, TEXT("cancelled: the target ended the hold"));
		return;
	}

	const float ServerSeconds = static_cast<float>(GetWorld()->GetTimeSeconds() - ServerUseStartTime);
	if (ServerSeconds >= Usable->GetUseHoldSecondsFor(this))
	{
		ServerFinishUse(true, true, FString::Printf(TEXT("complete: still held after %.2f s (server timer)"), ServerSeconds));
	}
}

void AToTheMoonPlayerController::ServerFinishUse(bool bCompleted, bool bNotifyClient, const FString& Why)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ServerUseTimerHandle);
	}

	AActor* Target = ServerUseTarget.Get();
	ServerUseTarget.Reset();
	ServerUseSightLostTime = -1.0;

	// A continuous hold never completes, whatever the caller says
	const IUseInteractable* EndedUsable = Cast<IUseInteractable>(Target);
	if (bCompleted && EndedUsable && EndedUsable->IsContinuousHold())
	{
		bCompleted = false;
	}

	UE_LOG(LogCargo, Log, TEXT("Use %s #%d on %s by %s: %s"), bCompleted ? TEXT("complete") : TEXT("stop"),
		ServerUseHoldId, *GetNameSafe(Target), *TTMUseInteractionHelpers::DescribeUser(this), *Why);

	if (IUseInteractable* Usable = Cast<IUseInteractable>(Target))
	{
		Usable->OnUseStopped(this, bCompleted);
		if (bCompleted)
		{
			Usable->OnUseCompleted(this);
		}
	}

	if (bNotifyClient)
	{
		ClientUseEnded(ServerUseHoldId, bCompleted);
	}
}

float AToTheMoonPlayerController::GetUseHoldLagAllowance(float HoldSeconds) const
{
	// Ping is the server's measured round trip for this player (0 for the listen-server host)
	const float PingSeconds = PlayerState ? PlayerState->GetPingInMilliseconds() * 0.001f : 0.0f;
	const float Wanted = FMath::Max(0.0f, PingSeconds) + TTMUseInteractionHelpers::UseLagAllowanceBaseSeconds;
	return FMath::Clamp(Wanted, 0.0f, FMath::Min(UseHoldLagAllowanceMaxSeconds, HoldSeconds * 0.5f));
}

bool AToTheMoonPlayerController::IsWithinUseReach(const AActor* Target) const
{
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || !Target)
	{
		return false;
	}

	// Distance from the eyes to the nearest point of the target's colliding bounds, with 1 m of slack for lag
	const FVector ViewLocation = ControlledPawn->GetPawnViewLocation();
	const FBox Bounds = Target->GetComponentsBoundingBox();
	const double DistanceSquared = Bounds.IsValid
		? Bounds.ComputeSquaredDistanceToPoint(ViewLocation)
		: FVector::DistSquared(ViewLocation, Target->GetActorLocation());
	return DistanceSquared <= FMath::Square(static_cast<double>(UseReach) + 100.0);
}

bool AToTheMoonPlayerController::HasUseLineOfSight(const AActor* Target) const
{
	const APawn* ControlledPawn = GetPawn();
	const UWorld* World = GetWorld();
	if (!ControlledPawn || !Target || !World)
	{
		return false;
	}

	// Same channel as the client's focus trace. Crew standing in the way are not walls.
	// The tool in your own hands (the extinguisher sprays itself) is always in sight; it is never in the way either
	ARepairTool* HeldTool = ARepairTool::GetHeldTool(ControlledPawn);
	if (HeldTool && HeldTool == Target)
	{
		return true;
	}
	// F6c: your own D-ring is on your chest
	if (Target == ControlledPawn)
	{
		return true;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMUseSightTrace), false, ControlledPawn);
	TTMPaxTraceHelpers::IgnoreAttachedActors(ControlledPawn, Params);
	// Seated: your own seat never blocks the controls in reach (its use zone is round your head), and is always in
	// sight itself (getting up: the gunner's eye is inside the pillbox's collar and dome, which would block the trace)
	if (APilotSeat* OwnSeat = APilotSeat::FindSeatOccupiedBy(ControlledPawn))
	{
		if (OwnSeat == Target)
		{
			return true;
		}
		Params.AddIgnoredActor(OwnSeat);
	}
	if (HeldTool)
	{
		Params.AddIgnoredActor(HeldTool);
	}
	TTMPaxTraceHelpers::IgnoreStandingPassengers(World, Params, Target, this);
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (const APlayerState* CrewState : GameState->PlayerArray)
		{
			if (CrewState && CrewState->GetPawn())
			{
				Params.AddIgnoredActor(CrewState->GetPawn());
			}
		}
	}

	// Clear if either the centre or the nearest point of the target's colliding bounds (its use zone) can be seen
	const FVector EyeLocation = ControlledPawn->GetPawnViewLocation();
	const FBox Bounds = Target->GetComponentsBoundingBox();
	const FVector AimPoints[2] = {
		Bounds.IsValid ? Bounds.GetCenter() : Target->GetActorLocation(),
		Bounds.IsValid ? Bounds.GetClosestPointTo(EyeLocation) : Target->GetActorLocation()
	};
	for (const FVector& AimPoint : AimPoints)
	{
		FHitResult Hit;
		const bool bBlocked = World->LineTraceSingleByChannel(Hit, EyeLocation, AimPoint, ECC_Visibility, Params);
		const APassengerCharacter* HitPassenger = bBlocked ? Cast<APassengerCharacter>(Hit.GetActor()) : nullptr;
		if (!bBlocked || Hit.GetActor() == Target
			|| URefuelComponent::GetUseRedirect(Hit.GetActor()) == Target
			|| UEvaJobComponent::GetUseRedirect(Hit.GetActor()) == Target
			|| (HitPassenger && HitPassenger->GetNetState().Seat == Target))
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------
// Mission debug commands. The exec side runs on the typing player's machine; the Server RPCs run on the server.

namespace TTMMissionCmdHelpers
{
	/** Case-insensitive match of a typed name against an enum's value names (e.g. "cargounload"). */
	template <typename TEnum>
	bool ParseMissionEnumName(const FString& InName, TEnum& OutValue)
	{
		const UEnum* Enum = StaticEnum<TEnum>();
		const FString Trimmed = InName.TrimStartAndEnd();
		if (!Enum || Trimmed.IsEmpty())
		{
			return false;
		}

		// NumEnums() includes the hidden _MAX entry
		for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
		{
			if (Enum->GetNameStringByIndex(Index).Equals(Trimmed, ESearchCase::IgnoreCase))
			{
				OutValue = static_cast<TEnum>(Enum->GetValueByIndex(Index));
				return true;
			}
		}
		return false;
	}

	template <typename TEnum>
	FString ListMissionEnumNames()
	{
		const UEnum* Enum = StaticEnum<TEnum>();
		TArray<FString> Names;
		for (int32 Index = 0; Enum && Index < Enum->NumEnums() - 1; ++Index)
		{
			Names.Add(Enum->GetNameStringByIndex(Index));
		}
		return FString::Join(Names, TEXT(", "));
	}

	/** Server: tells the player who typed a mission command why it was rejected (prints in their console via the ClientMessage RPC). */
	void ReplyMissionRejected(APlayerController* Requester, const FString& Message)
	{
		UE_LOG(LogMission, Warning, TEXT("%s (requested by %s)"), *Message, *GetNameSafe(Requester ? Requester->PlayerState : nullptr));
		if (Requester)
		{
			Requester->ClientMessage(FString::Printf(TEXT("[Mission] %s"), *Message));
		}
	}
}

void AToTheMoonPlayerController::MissionStart(const FString& RunTypeName)
{
#if !UE_BUILD_SHIPPING
	EMissionRunType RunType = EMissionRunType::Cargo;
	// R2: "MissionStart <type> hangar" holds in the Hangar first; plain MissionStart skips it (every test script)
	TArray<FString> Words;
	RunTypeName.ParseIntoArrayWS(Words);
	bool bHangar = false;
	if (Words.Num() > 0 && Words.Last().Equals(TEXT("hangar"), ESearchCase::IgnoreCase))
	{
		bHangar = true;
		Words.Pop();
	}
	const FString TypeWord = Words.Num() > 0 ? Words[0] : FString();
	if (!TypeWord.IsEmpty() && !TTMMissionCmdHelpers::ParseMissionEnumName(TypeWord, RunType))
	{
		PrintMissionDebug(FString::Printf(TEXT("MissionStart: unknown run type '%s'. Use one of: %s (add \"hangar\" to hold in the Hangar)"),
			*TypeWord, *TTMMissionCmdHelpers::ListMissionEnumNames<EMissionRunType>()));
		return;
	}
	ServerMissionStart(RunType, bHangar);
#endif
}

void AToTheMoonPlayerController::MissionNext()
{
#if !UE_BUILD_SHIPPING
	ServerMissionNext();
#endif
}

void AToTheMoonPlayerController::MissionJump(const FString& PhaseName)
{
#if !UE_BUILD_SHIPPING
	EMissionPhase Phase = EMissionPhase::None;
	if (!TTMMissionCmdHelpers::ParseMissionEnumName(PhaseName, Phase) || Phase == EMissionPhase::None)
	{
		PrintMissionDebug(FString::Printf(TEXT("MissionJump: unknown phase '%s'. Use one of: %s"),
			*PhaseName, *TTMMissionCmdHelpers::ListMissionEnumNames<EMissionPhase>()));
		return;
	}
	ServerMissionJump(Phase);
#endif
}

void AToTheMoonPlayerController::MissionExpire()
{
#if !UE_BUILD_SHIPPING
	ServerMissionExpire();
#endif
}

void AToTheMoonPlayerController::MissionStatus()
{
#if !UE_BUILD_SHIPPING
	PrintMissionDebug(AToTheMoonHUD::BuildMissionLine(this));

	if (const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this))
	{
		const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
		TArray<FString> PhaseNames;
		for (const FMissionPhaseEntry& Entry : Phases)
		{
			FString PhaseText = Entry.TimerSeconds > 0.0f
				? FString::Printf(TEXT("%s (%.0fs, fee %d)"), *UMissionDirectorComponent::GetPhaseDisplayName(Entry.Phase).ToString(), Entry.TimerSeconds, Entry.LateFee)
				: UMissionDirectorComponent::GetPhaseDisplayName(Entry.Phase).ToString();
			if (Entry.AutoAdvanceSeconds > 0.0f)
			{
				// Moves on by itself (the flight length)
				PhaseText += FString::Printf(TEXT(" [auto %.0fs]"), Entry.AutoAdvanceSeconds);
			}
			PhaseNames.Add(PhaseText);
		}
		if (PhaseNames.Num() > 0)
		{
			PrintMissionDebug(FString::Printf(TEXT("  Phases: %s"), *FString::Join(PhaseNames, TEXT(" > "))));
		}

		for (const FMissionFeeEntry& Fee : Director->GetFeeLedger())
		{
			PrintMissionDebug(FString::Printf(TEXT("  Fee: %d  [%s]  %s"), Fee.Amount,
				*UMissionDirectorComponent::GetFeeCategoryDisplayName(Fee.Category).ToString(), *Fee.Reason.ToString()));
		}
	}
#endif
}

void AToTheMoonPlayerController::MissionHUD()
{
	if (AToTheMoonHUD* MissionHUDActor = Cast<AToTheMoonHUD>(GetHUD()))
	{
		MissionHUDActor->ToggleMissionLine();
		PrintMissionDebug(MissionHUDActor->IsMissionLineVisible() ? TEXT("Mission HUD line on.") : TEXT("Mission HUD line off."));
	}
	else
	{
		PrintMissionDebug(TEXT("MissionHUD: the HUD is not AToTheMoonHUD (check the game mode Blueprint's HUD Class)."));
	}
}

void AToTheMoonPlayerController::ServerMissionStart_Implementation(EMissionRunType RunType, bool bHangar)
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionStart %s%s requested by %s."),
		*UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString(), bHangar ? TEXT(" (Hangar)") : TEXT(""), *GetNameSafe(PlayerState));

	if (!StaticEnum<EMissionRunType>()->IsValidEnumValue(static_cast<int64>(RunType)))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionStart rejected: unknown run type."));
		return;
	}

	AToTheMoonGameMode* GameMode = GetWorld()->GetAuthGameMode<AToTheMoonGameMode>();
	if (!GameMode)
	{
		UE_LOG(LogMission, Error, TEXT("MissionStart: the game mode is not AToTheMoonGameMode."));
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionStart rejected: the game mode is not AToTheMoonGameMode."));
		return;
	}

	if (!GameMode->StartMission(RunType, bHangar))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionStart rejected: no mission director (see the server log)."));
	}
#endif
}

void AToTheMoonPlayerController::ServerMissionNext_Implementation()
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionNext requested by %s."), *GetNameSafe(PlayerState));

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionNext rejected: no mission director."));
		return;
	}

	// R2: in the Hangar, MissionNext opens the gate (any player, as the debug commands are)
	if (Director->IsInHangar())
	{
		Director->ServerOpenGate(TEXT("MissionNext"));
		return;
	}

	if (!Director->IsMissionActive())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionNext rejected: no mission in progress (try MissionStart Cargo)."));
		return;
	}

	if (!Director->AdvancePhase())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionNext rejected (see the server log)."));
	}
#endif
}

void AToTheMoonPlayerController::ServerMissionJump_Implementation(EMissionPhase Phase)
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionJump %s requested by %s."),
		*UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString(), *GetNameSafe(PlayerState));

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected: no mission director."));
		return;
	}

	if (Phase == EMissionPhase::None || !StaticEnum<EMissionPhase>()->IsValidEnumValue(static_cast<int64>(Phase)))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionJump rejected: unknown phase. Use one of: %s"),
			*TTMMissionCmdHelpers::ListMissionEnumNames<EMissionPhase>()));
		return;
	}

	const TArray<FMissionPhaseEntry>& Phases = Director->GetActivePhases();
	if (Phases.Num() == 0)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected: no mission has been started (try MissionStart Cargo)."));
		return;
	}

	if (Director->GetCurrentPhase() == EMissionPhase::Complete)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected: the mission is complete, use MissionStart for a new one."));
		return;
	}

	if (Phase != EMissionPhase::Complete && !Phases.ContainsByPredicate([Phase](const FMissionPhaseEntry& Entry) { return Entry.Phase == Phase; }))
	{
		TArray<FString> PhaseNames;
		for (const FMissionPhaseEntry& Entry : Phases)
		{
			PhaseNames.Add(StaticEnum<EMissionPhase>()->GetNameStringByValue(static_cast<int64>(Entry.Phase)));
		}
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionJump rejected: %s is not part of this %s run. This run has: %s"),
			*StaticEnum<EMissionPhase>()->GetNameStringByValue(static_cast<int64>(Phase)),
			*UMissionDirectorComponent::GetRunTypeDisplayName(Director->GetPhaseState().RunType).ToString(),
			*FString::Join(PhaseNames, TEXT(", "))));
		return;
	}

	// [Claude, 20 Dec 2026] (Earth launch E6): a jump back to Boarding or Pre-flight after the ship left the gate is a restart
	// of the current run type: the exact MissionStart path (door open for boarding, luggage and bags respawned, fees and
	// checklist cleared, every component's own reset), then on to Pre-flight if that was the target
	const ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	const bool bBackToGate = (Phase == EMissionPhase::Boarding || Phase == EMissionPhase::PreflightChecks) && Launch && Launch->HasLiftedOff();
	if (bBackToGate)
	{
		AToTheMoonGameMode* GameMode = GetWorld()->GetAuthGameMode<AToTheMoonGameMode>();
		const EMissionRunType RunType = Director->GetPhaseState().RunType;
		UE_LOG(LogMission, Log, TEXT("MissionJump %s after the gate: restarting the %s run (MissionStart), then on to %s."),
			*UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString(), *UMissionDirectorComponent::GetRunTypeDisplayName(RunType).ToString(),
			*UMissionDirectorComponent::GetPhaseDisplayName(Phase).ToString());
		if (!GameMode || !GameMode->StartMission(RunType))
		{
			TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected: the restart failed (see the server log)."));
			return;
		}
		if (Director->GetCurrentPhase() == Phase)
		{
			return;
		}
	}

	if (!Director->JumpToPhase(Phase))
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionJump rejected (see the server log)."));
	}
#endif
}

void AToTheMoonPlayerController::ServerMissionExpire_Implementation()
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogMission, Log, TEXT("MissionExpire requested by %s."), *GetNameSafe(PlayerState));

	UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	if (!Director)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionExpire rejected: no mission director."));
		return;
	}

	const FString PhaseName = UMissionDirectorComponent::GetPhaseDisplayName(Director->GetCurrentPhase()).ToString();
	if (!Director->IsMissionActive())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionExpire rejected: no mission in progress (try MissionStart Cargo)."));
		return;
	}

	if (!Director->IsCurrentPhaseTimed())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionExpire rejected: %s is untimed."), *PhaseName));
		return;
	}

	if (Director->GetPhaseState().bTimerExpired)
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, FString::Printf(TEXT("MissionExpire rejected: the %s timer already ran out (no second fee)."), *PhaseName));
		return;
	}

	if (!Director->ForceExpireTimer())
	{
		TTMMissionCmdHelpers::ReplyMissionRejected(this, TEXT("MissionExpire rejected (see the server log)."));
	}
#endif
}

// ---------------------------------------------------------------------------------------------------------------
// Cargo debug commands. ManifestStatus reads this machine's replicated copy; the rest run on the server.

namespace TTMCargoCmdHelpers
{
	/** Server: answers the player who typed a cargo command (their console via ClientMessage) and logs it. */
	void ReplyCargoCommand(APlayerController* Requester, const FString& Message, bool bSucceeded)
	{
		if (bSucceeded)
		{
			UE_LOG(LogCargo, Log, TEXT("%s (requested by %s)"), *Message, *GetNameSafe(Requester ? Requester->PlayerState : nullptr));
		}
		else
		{
			UE_LOG(LogCargo, Warning, TEXT("%s (requested by %s)"), *Message, *GetNameSafe(Requester ? Requester->PlayerState : nullptr));
		}

		if (Requester)
		{
			Requester->ClientMessage(FString::Printf(TEXT("[Cargo] %s"), *Message));
		}
	}
}

void AToTheMoonPlayerController::ManifestStatus()
{
#if !UE_BUILD_SHIPPING
	const UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(this);
	if (!ManifestComponent)
	{
		PrintMissionDebug(TEXT("Manifest: no cargo manifest (game state is not AToTheMoonGameState)."));
		return;
	}

	const FCargoManifestState& Manifest = ManifestComponent->GetManifest();
	if (Manifest.Entries.Num() == 0)
	{
		PrintMissionDebug(TEXT("Manifest: empty (start a Cargo mission with MissionStart Cargo; crates need a Cargo Item component)."));
		return;
	}

	PrintMissionDebug(FString::Printf(TEXT("%s  [%s]"), *AToTheMoonHUD::BuildManifestLine(this),
		Manifest.bClosed ? TEXT("closed") : (Manifest.bOpen ? TEXT("loading") : TEXT("not open yet"))));

	for (const FCargoManifestEntry& Entry : Manifest.Entries)
	{
		FString Line = FString::Printf(TEXT("  %s: %s"), *UCargoManifestComponent::GetEntryLabel(Entry), Entry.bAboard ? TEXT("aboard") : TEXT("not aboard"));
		if (Entry.bForfeited)
		{
			Line += FString::Printf(TEXT(", forfeited (fee %d)"), Entry.CrateType ? Entry.CrateType->ForfeitFee : 0);
		}
		if (Entry.bRemoved)
		{
			Line += TEXT(", removed by the ground crew");
		}
		if (Entry.bLost)
		{
			Line += TEXT(", LOST (overboard or left on the dock at lift-off)");
		}
		if (Entry.bDelivered)
		{
			Line += TEXT(", delivered (taken by the depot crew)");
		}
		if (const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr)
		{
			Line += FString::Printf(TEXT(", %s"), *UCargoItemComponent::DescribeCondition(Item->GetCondition(), Item->GetDentCount()));
		}
		if (TTMCargoCrateBridge::IsCrateHeld(Entry.Crate))
		{
			Line += TEXT(", held");
		}
		if (!Entry.Crate)
		{
			Line += TEXT(", crate actor missing");
		}
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::CargoToHold(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerCargoToHold(IdOrAll);
#endif
}

void AToTheMoonPlayerController::CargoToDock(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerCargoToDock(IdOrAll);
#endif
}

void AToTheMoonPlayerController::ReadyToLaunch()
{
#if !UE_BUILD_SHIPPING
	ServerReadyToLaunch();
#endif
}

void AToTheMoonPlayerController::ServerCargoToHold_Implementation(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(this);
	if (!ManifestComponent)
	{
		TTMCargoCmdHelpers::ReplyCargoCommand(this, TEXT("CargoToHold rejected: no cargo manifest."), false);
		return;
	}

	FString Message;
	const bool bMoved = ManifestComponent->DebugMoveCrateToHold(IdOrAll.Left(64), Message);
	TTMCargoCmdHelpers::ReplyCargoCommand(this, FString::Printf(TEXT("CargoToHold %s: %s"), bMoved ? TEXT("done") : TEXT("rejected"), *Message), bMoved);
#endif
}

void AToTheMoonPlayerController::ServerCargoToDock_Implementation(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(this);
	if (!ManifestComponent)
	{
		TTMCargoCmdHelpers::ReplyCargoCommand(this, TEXT("CargoToDock rejected: no cargo manifest."), false);
		return;
	}

	FString Message;
	const bool bMoved = ManifestComponent->DebugMoveCrateToDock(IdOrAll.Left(64), Message);
	TTMCargoCmdHelpers::ReplyCargoCommand(this, FString::Printf(TEXT("CargoToDock %s: %s"), bMoved ? TEXT("done") : TEXT("rejected"), *Message), bMoved);
#endif
}

void AToTheMoonPlayerController::ServerReadyToLaunch_Implementation()
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogCargo, Log, TEXT("ReadyToLaunch requested by %s."), *GetNameSafe(PlayerState));

	// Same server path as finishing the hold on the button (refusals arrive as [Mission] messages)
	ALaunchReadyButton::TryEndBoarding(this, this);
#endif
}

// ---------------------------------------------------------------------------------------------------------------
// Pre-flight debug commands. ChecklistStatus reads this machine's replicated copy; the rest run on the server.

namespace TTMPreflightCmdHelpers
{
	/** Server: answers the player who typed a pre-flight command (their console via ClientMessage) and logs it. */
	void ReplyPreflightCommand(APlayerController* Requester, const FString& Message)
	{
		UE_LOG(LogPreflight, Log, TEXT("%s (requested by %s)"), *Message, *GetNameSafe(Requester ? Requester->PlayerState : nullptr));
		if (Requester)
		{
			Requester->ClientMessage(Message.StartsWith(TEXT("[")) ? Message : FString::Printf(TEXT("[Checklist] %s"), *Message));
		}
	}
}

void AToTheMoonPlayerController::ChecklistStatus()
{
#if !UE_BUILD_SHIPPING
	const UPreflightChecklistComponent* ChecklistComponent = UPreflightChecklistComponent::Get(this);
	if (!ChecklistComponent)
	{
		PrintMissionDebug(TEXT("Checklist: no checklist (game state is not AToTheMoonGameState)."));
		return;
	}

	const FPreflightChecklistState& Checklist = ChecklistComponent->GetChecklist();
	if (Checklist.Items.Num() == 0)
	{
		PrintMissionDebug(TEXT("Checklist: empty (start a mission with MissionStart Cargo; the level needs checklist ship parts: hold door, tie-down points, cart bay, gyro, fuel port)."));
		return;
	}

	PrintMissionDebug(FString::Printf(TEXT("%s  [%s]"), *UPreflightChecklistComponent::BuildChecklistLine(this),
		Checklist.bSnapshotTaken ? TEXT("closed, snapshot taken") : (Checklist.bOpen ? TEXT("open for signing") : TEXT("not open yet"))));

	const FString ResultsLine = UPreflightChecklistComponent::BuildResultsLine(this);
	if (!ResultsLine.IsEmpty())
	{
		PrintMissionDebug(FString::Printf(TEXT("  %s"), *ResultsLine));
	}

	for (const FPreflightItemState& Entry : Checklist.Items)
	{
		const FString Label = UPreflightChecklistComponent::GetItemLabel(Entry.Item).ToString();
		// The truth at signing is server-only until the snapshot: clients see "hidden until launch" before then
		bool bTrueWhenSigned = false;
		const bool bKnowsTruthWhenSigned = ChecklistComponent->GetTrueWhenSigned(Entry.Item, bTrueWhenSigned);
		const FString Signed = Entry.bSigned
			? FString::Printf(TEXT("signed by %s (true when signed: %s)"), *Entry.SignerName,
				bKnowsTruthWhenSigned ? (bTrueWhenSigned ? TEXT("yes") : TEXT("no")) : TEXT("hidden until launch"))
			: FString(TEXT("not signed"));
		const FString Snapshot = Checklist.bSnapshotTaken
			? FString::Printf(TEXT(" | at snapshot: %s | %s | consequence: %s%s"), Entry.bTrueAtSnapshot ? TEXT("yes") : TEXT("no"),
				*UPreflightChecklistComponent::GetOutcomeName(Entry.Outcome), *UPreflightChecklistComponent::GetConsequenceName(Entry.Consequence),
				Entry.ConsequenceFees > 0 ? *FString::Printf(TEXT(", fees %d"), Entry.ConsequenceFees) : TEXT(""))
			: FString();

		// "now" is read from this machine's replicated copy of the ship parts (debug only; nothing player-facing shows truth)
		PrintMissionDebug(FString::Printf(TEXT("  %s: %s | now: %s%s"), *Label, *Signed,
			ChecklistComponent->ReadItemTruth(Entry.Item) ? TEXT("yes") : TEXT("no"), *Snapshot));

		// Blame line for a signature that wasn't true
		if (Entry.Outcome == EPreflightOutcome::Faked)
		{
			PrintMissionDebug(FString::Printf(TEXT("    %s: signed by %s. It wasn't done."), *Label, *Entry.SignerName));
		}
		else if (Entry.Outcome == EPreflightOutcome::CameUndone)
		{
			PrintMissionDebug(FString::Printf(TEXT("    %s: signed by %s, then undone before launch."), *Label, *Entry.SignerName));
		}
	}
#endif
}

void AToTheMoonPlayerController::CheckSign(const FString& ItemName)
{
#if !UE_BUILD_SHIPPING
	if (ItemName.TrimStartAndEnd().Equals(TEXT("All"), ESearchCase::IgnoreCase))
	{
		ServerCheckSign(EPreflightItem::Door, true);
		return;
	}

	EPreflightItem Item = EPreflightItem::Door;
	if (!UPreflightChecklistComponent::ParseItemName(ItemName, Item))
	{
		PrintMissionDebug(FString::Printf(TEXT("CheckSign: unknown item '%s'. Use one of: Door, Straps, Cart, Gyro, Hose, All."), *ItemName));
		return;
	}
	ServerCheckSign(Item, false);
#endif
}

void AToTheMoonPlayerController::PreflightAllDone()
{
#if !UE_BUILD_SHIPPING
	ServerPreflightAllDone();
#endif
}

void AToTheMoonPlayerController::LaunchNow()
{
#if !UE_BUILD_SHIPPING
	ServerLaunchNow();
#endif
}

void AToTheMoonPlayerController::ServerCheckSign_Implementation(EPreflightItem Item, bool bAll)
{
#if !UE_BUILD_SHIPPING
	UPreflightChecklistComponent* ChecklistComponent = UPreflightChecklistComponent::Get(this);
	if (!ChecklistComponent)
	{
		TTMPreflightCmdHelpers::ReplyPreflightCommand(this, TEXT("CheckSign rejected: no checklist."));
		return;
	}

	if (!bAll && !StaticEnum<EPreflightItem>()->IsValidEnumValue(static_cast<int64>(Item)))
	{
		TTMPreflightCmdHelpers::ReplyPreflightCommand(this, TEXT("CheckSign rejected: unknown item."));
		return;
	}

	TArray<EPreflightItem> Items;
	if (bAll)
	{
		for (const FPreflightItemState& Entry : ChecklistComponent->GetChecklist().Items)
		{
			if (!Entry.bSigned)
			{
				Items.Add(Entry.Item);
			}
		}
		if (Items.Num() == 0)
		{
			TTMPreflightCmdHelpers::ReplyPreflightCommand(this, TEXT("CheckSign All: nothing left to sign."));
			return;
		}
	}
	else
	{
		Items.Add(Item);
	}

	// Same server path as pressing the check button (same refusals)
	for (const EPreflightItem ToSign : Items)
	{
		FText Message;
		ChecklistComponent->SignItem(ToSign, this, Message);
		TTMPreflightCmdHelpers::ReplyPreflightCommand(this, Message.ToString());
	}
#endif
}

void AToTheMoonPlayerController::ServerPreflightAllDone_Implementation()
{
#if !UE_BUILD_SHIPPING
	UPreflightChecklistComponent* ChecklistComponent = UPreflightChecklistComponent::Get(this);
	if (!ChecklistComponent)
	{
		TTMPreflightCmdHelpers::ReplyPreflightCommand(this, TEXT("PreflightAllDone rejected: no checklist."));
		return;
	}

	TArray<FString> Lines;
	ChecklistComponent->DebugMakeAllTrue(Lines);
	if (Lines.Num() == 0)
	{
		Lines.Add(TEXT("nothing to do."));
	}
	for (const FString& Line : Lines)
	{
		TTMPreflightCmdHelpers::ReplyPreflightCommand(this, FString::Printf(TEXT("PreflightAllDone: %s"), *Line));
	}
#endif
}

void AToTheMoonPlayerController::ServerLaunchNow_Implementation()
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogPreflight, Log, TEXT("LaunchNow requested by %s."), *GetNameSafe(PlayerState));

	// Same server path as finishing the hold on the launch key (refusals arrive as [Mission] messages). Earth launch E1:
	// LaunchNow skips the taxi, so the old launch (and the tests built on it) still starts at once
	ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	if (LaunchSequence)
	{
		LaunchSequence->DebugSkipGroundOnNextOffBlock(true);
	}
	if (!ALaunchKey::TryLaunch(this, this, TEXT("LaunchNow command")) && LaunchSequence)
	{
		LaunchSequence->DebugSkipGroundOnNextOffBlock(false);
	}
#endif
}

void AToTheMoonPlayerController::DoorPop()
{
#if !UE_BUILD_SHIPPING
	ServerDoorPop();
#endif
}

void AToTheMoonPlayerController::LaunchStatus()
{
#if !UE_BUILD_SHIPPING
	const ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	if (!LaunchSequence)
	{
		PrintMissionDebug(TEXT("Launch sequence: none (game state is not AToTheMoonGameState)."));
		return;
	}

	TArray<FString> Lines;
	LaunchSequence->GetDebugStatusLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}

	const FString ResultsLine = UPreflightChecklistComponent::BuildResultsLine(this);
	if (!ResultsLine.IsEmpty())
	{
		PrintMissionDebug(FString::Printf(TEXT("  %s"), *ResultsLine));
	}
#endif
}

void AToTheMoonPlayerController::ServerDoorPop_Implementation()
{
#if !UE_BUILD_SHIPPING
	ULaunchSequenceComponent* LaunchSequence = ULaunchSequenceComponent::Get(this);
	if (!LaunchSequence)
	{
		TTMPreflightCmdHelpers::ReplyPreflightCommand(this, TEXT("[Ship] DoorPop rejected: no launch sequence."));
		return;
	}

	FString Message;
	const bool bDone = LaunchSequence->DebugPopDoor(Message);
	TTMPreflightCmdHelpers::ReplyPreflightCommand(this, FString::Printf(TEXT("[Ship] DoorPop %s: %s"), bDone ? TEXT("done") : TEXT("rejected"), *Message));
#endif
}

// ---------------------------------------------------------------------------------------------------------------
// Arrival and delivery debug commands (stage 4). The status commands read this machine's replicated copy; the rest
// run on the server.

namespace TTMArrivalCmdHelpers
{
	/** Server: answers the player who typed an arrival / delivery command and logs it. Message carries its own prefix. */
	void ReplyArrivalCommand(APlayerController* Requester, const FString& Message)
	{
		UE_LOG(LogArrival, Log, TEXT("%s (requested by %s)"), *Message, *GetNameSafe(Requester ? Requester->PlayerState : nullptr));
		if (Requester)
		{
			Requester->ClientMessage(Message);
		}
	}

	/** The crate actor for a manifest id (case-insensitive), or null. */
	AActor* FindManifestCrate(const UObject* WorldContextObject, const FString& Id)
	{
		const UCargoManifestComponent* Manifest = UCargoManifestComponent::Get(WorldContextObject);
		if (!Manifest)
		{
			return nullptr;
		}
		for (const FCargoManifestEntry& Entry : Manifest->GetManifest().Entries)
		{
			if (Entry.ManifestId.ToString().Equals(Id, ESearchCase::IgnoreCase))
			{
				return Entry.Crate;
			}
		}
		return nullptr;
	}
}

void AToTheMoonPlayerController::DockNow()
{
#if !UE_BUILD_SHIPPING
	ServerDockNow();
#endif
}

void AToTheMoonPlayerController::ArrivalStatus()
{
#if !UE_BUILD_SHIPPING
	const UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
	if (!Arrival)
	{
		PrintMissionDebug(TEXT("Arrival: none (game state is not AToTheMoonGameState)."));
		return;
	}

	const FString ArrivalLine = UArrivalSequenceComponent::BuildArrivalLine(this);
	if (!ArrivalLine.IsEmpty())
	{
		PrintMissionDebug(ArrivalLine);
	}

	TArray<FString> Lines;
	Arrival->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::DockStatus(const FString& Where)
{
#if !UE_BUILD_SHIPPING
	if (Where.Equals(TEXT("server"), ESearchCase::IgnoreCase) && !HasAuthority())
	{
		ServerDockCommand(TEXT("Status"), FString());
		return;
	}
	const UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	if (!Docking)
	{
		PrintMissionDebug(TEXT("Docking: none (game state is not AToTheMoonGameState)."));
		return;
	}
	TArray<FString> Lines;
	Docking->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::DockAuto(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerDockCommand(TEXT("Auto"), Args);
#endif
}

void AToTheMoonPlayerController::DockRefuse()
{
#if !UE_BUILD_SHIPPING
	ServerDockCommand(TEXT("Refuse"), FString());
#endif
}

void AToTheMoonPlayerController::DockBump(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerDockCommand(TEXT("Bump"), Args);
#endif
}

void AToTheMoonPlayerController::DockOffset(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerDockCommand(TEXT("Offset"), Args);
#endif
}

void AToTheMoonPlayerController::DockGate()
{
#if !UE_BUILD_SHIPPING
	ServerDockCommand(TEXT("Gate"), FString());
#endif
}

void AToTheMoonPlayerController::ServerDockCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	UDockingControlComponent* Docking = UDockingControlComponent::Get(this);
	if (!Docking)
	{
		TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Ship] Dock%s rejected: no docking control."), *Command));
		return;
	}
	TArray<FString> Lines;
	Docking->RunDebugCommand(Command, Args, Lines);
	for (const FString& Line : Lines)
	{
		TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Ship] Dock%s: %s"), *Command, *Line));
	}
#endif
}

void AToTheMoonPlayerController::DeliveryStatus()
{
#if !UE_BUILD_SHIPPING
	const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	if (!Delivery)
	{
		PrintMissionDebug(TEXT("Delivery: none (game state is not AToTheMoonGameState)."));
		return;
	}

	bool bComplete = false;
	const FString DeliveryLine = UCargoDeliveryComponent::BuildDeliveryLine(this, bComplete);
	if (!DeliveryLine.IsEmpty())
	{
		PrintMissionDebug(FString::Printf(TEXT("%s%s"), *DeliveryLine, bComplete ? TEXT("  [all on the pad: 1 s sign]") : TEXT("")));
	}

	TArray<FString> Lines;
	Delivery->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::DeliveryReceipt()
{
#if !UE_BUILD_SHIPPING
	const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	if (!Delivery)
	{
		PrintMissionDebug(TEXT("Delivery: none (game state is not AToTheMoonGameState)."));
		return;
	}

	TArray<FString> Lines;
	Delivery->GetReceiptTableLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::CargoToZone(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerCargoToZone(IdOrAll.IsEmpty() ? FString(TEXT("All")) : IdOrAll);
#endif
}

void AToTheMoonPlayerController::SignDelivery()
{
#if !UE_BUILD_SHIPPING
	ServerSignDelivery();
#endif
}

void AToTheMoonPlayerController::CrateDamage(const FString& Id)
{
#if !UE_BUILD_SHIPPING
	ServerCrateDamage(Id);
#endif
}

void AToTheMoonPlayerController::Oversize(const FString& Which)
{
#if !UE_BUILD_SHIPPING
	ServerOversize(Which.Left(32));
#endif
}

void AToTheMoonPlayerController::CrateStatus()
{
#if !UE_BUILD_SHIPPING
	const UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(this);
	if (!ManifestComponent || ManifestComponent->GetManifest().Entries.Num() == 0)
	{
		PrintMissionDebug(TEXT("Crates: no manifest (MissionStart Cargo)."));
		return;
	}

	for (const FCargoManifestEntry& Entry : ManifestComponent->GetManifest().Entries)
	{
		const UCargoItemComponent* Item = Entry.Crate ? Entry.Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item)
		{
			PrintMissionDebug(FString::Printf(TEXT("  %s: no cargo item component"), *UCargoManifestComponent::GetEntryLabel(Entry)));
			continue;
		}
		const FCargoConditionState& Condition = Item->GetConditionState();
		PrintMissionDebug(FString::Printf(TEXT("  %s: %s | dent threshold %.0f cm/s%s"), *UCargoManifestComponent::GetEntryLabel(Entry),
			*UCargoItemComponent::DescribeCondition(Condition.Condition, Condition.DentCount), Item->GetDamageThresholdCmS(),
			Condition.DentCount > 0 ? *FString::Printf(TEXT(" | last dent %.0f cm/s"), Condition.LastDentSpeedCmS) : TEXT("")));
	}
#endif
}

void AToTheMoonPlayerController::ServerDockNow_Implementation()
{
#if !UE_BUILD_SHIPPING
	UArrivalSequenceComponent* Arrival = UArrivalSequenceComponent::Get(this);
	if (!Arrival)
	{
		TTMArrivalCmdHelpers::ReplyArrivalCommand(this, TEXT("[Ship] DockNow rejected: no arrival sequence."));
		return;
	}

	FString Message;
	const bool bDone = Arrival->DebugDockNow(Message);
	TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Ship] %s"), *Message));
	(void)bDone;
#endif
}

void AToTheMoonPlayerController::ServerCargoToZone_Implementation(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	if (!Delivery)
	{
		TTMArrivalCmdHelpers::ReplyArrivalCommand(this, TEXT("[Cargo] CargoToZone rejected: no cargo delivery."));
		return;
	}

	FString Message;
	Delivery->DebugMoveCrateToZone(IdOrAll.Left(64), Message);
	TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Cargo] %s"), *Message));
#endif
}

void AToTheMoonPlayerController::ServerSignDelivery_Implementation()
{
#if !UE_BUILD_SHIPPING
	// Same server path as finishing the hold on the sign button (no reach, no hold time)
	FString Message;
	UCargoDeliveryComponent::TrySignDelivery(this, this, TEXT("SignDelivery command"), Message);
	TTMArrivalCmdHelpers::ReplyArrivalCommand(this, Message);
#endif
}

void AToTheMoonPlayerController::ServerCrateDamage_Implementation(const FString& Id)
{
#if !UE_BUILD_SHIPPING
	const FString SafeId = Id.Left(64);
	AActor* Crate = TTMArrivalCmdHelpers::FindManifestCrate(this, SafeId);
	UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
	if (!Item)
	{
		TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Cargo] CrateDamage rejected: no crate %s on the manifest."), *SafeId));
		return;
	}

	if (!Item->AddDent(Item->GetDamageThresholdCmS(), TEXT("CrateDamage command")))
	{
		TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Cargo] CrateDamage rejected: %s cannot be dented now (removed?)."), *Item->ManifestId.ToString()));
		return;
	}

	TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Cargo] CrateDamage: %s is now %s."), *Item->ManifestId.ToString(),
		*UCargoItemComponent::DescribeCondition(Item->GetCondition(), Item->GetDentCount())));
#endif
}

void AToTheMoonPlayerController::ServerOversize_Implementation(const FString& Which)
{
#if !UE_BUILD_SHIPPING
	UCargoManifestComponent* ManifestComponent = UCargoManifestComponent::Get(this);
	if (!ManifestComponent)
	{
		TTMArrivalCmdHelpers::ReplyArrivalCommand(this, TEXT("[Cargo] Oversize rejected: no cargo manifest."));
		return;
	}
	FString Message;
	ManifestComponent->DebugForceOversize(Which.Left(32), Message);
	TTMArrivalCmdHelpers::ReplyArrivalCommand(this, FString::Printf(TEXT("[Cargo] %s"), *Message));
#endif
}

// ---------------------------------------------------------------------------------------------------------------
// Refuel and payout debug commands (stages 5 and 6). Thin forwarders: the work is in URefuelComponent and
// UPayoutComponent. Status commands print this machine's replicated view; the rest run on the server.

namespace TTMRefuelPayoutCmdHelpers
{
	/** Server: answers the player who typed a refuel / payout command and logs it. Message carries its own prefix. */
	void ReplyDepotCommand(APlayerController* Requester, const FString& Message)
	{
		UE_LOG(LogMission, Log, TEXT("%s (requested by %s)"), *Message, *GetNameSafe(Requester ? Requester->PlayerState : nullptr));
		if (Requester)
		{
			Requester->ClientMessage(Message);
		}
	}
}

void AToTheMoonPlayerController::RefuelStatus()
{
#if !UE_BUILD_SHIPPING
	const URefuelComponent* Refuel = URefuelComponent::Get(this);
	if (!Refuel)
	{
		PrintMissionDebug(TEXT("Refuel: none (game state is not AToTheMoonGameState)."));
		return;
	}

	FLinearColor LineColor;
	const FString RefuelLine = URefuelComponent::BuildRefuelLine(this, LineColor);
	if (!RefuelLine.IsEmpty())
	{
		PrintMissionDebug(RefuelLine);
	}

	TArray<FString> Lines;
	Refuel->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::NozzleToPort()
{
#if !UE_BUILD_SHIPPING
	ServerNozzleToPort();
#endif
}

void AToTheMoonPlayerController::RefuelFill(float Percent)
{
#if !UE_BUILD_SHIPPING
	ServerRefuelFill(Percent);
#endif
}

void AToTheMoonPlayerController::FuelSurge()
{
#if !UE_BUILD_SHIPPING
	ServerFuelSurge();
#endif
}

void AToTheMoonPlayerController::Depart()
{
#if !UE_BUILD_SHIPPING
	ServerDepart();
#endif
}

void AToTheMoonPlayerController::PayoutStatus()
{
#if !UE_BUILD_SHIPPING
	const UPayoutComponent* Payout = UPayoutComponent::Get(this);
	if (!Payout)
	{
		PrintMissionDebug(TEXT("Payout: none (game state is not AToTheMoonGameState)."));
		return;
	}

	FLinearColor LineColor;
	const FString PayoutLine = UPayoutComponent::BuildPayoutLine(this, LineColor);
	if (!PayoutLine.IsEmpty())
	{
		PrintMissionDebug(PayoutLine);
	}

	TArray<FString> Lines;
	Payout->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::NextRun()
{
#if !UE_BUILD_SHIPPING
	ServerRequestNextRun(true);
#endif
}

void AToTheMoonPlayerController::RequestNextRun()
{
	ServerRequestNextRun(false);
}

void AToTheMoonPlayerController::CompanyList()
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("List"), FString());
#endif
}

void AToTheMoonPlayerController::CompanyNew(const FString& SlotAndName)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("New"), SlotAndName.Left(64));
#endif
}

void AToTheMoonPlayerController::CompanyLoad(const FString& Slot)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("Load"), Slot.Left(8));
#endif
}

void AToTheMoonPlayerController::CompanyRename(const FString& Name)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("Rename"), Name.Left(64));
#endif
}

void AToTheMoonPlayerController::CompanyDelete(const FString& Slot)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("Delete"), Slot.Left(8));
#endif
}

void AToTheMoonPlayerController::CompanyBank(const FString& Credits)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("Bank"), Credits.Left(16));
#endif
}

void AToTheMoonPlayerController::CompanyTestFee(const FString& Credits)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("TestFee"), Credits.Left(16));
#endif
}

void AToTheMoonPlayerController::WishBookList()
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("WishBookList"), FString());
#endif
}

void AToTheMoonPlayerController::WishBookOrder(const FString& Id)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("WishBookOrder"), Id.Left(48));
#endif
}

void AToTheMoonPlayerController::WishBookSign()
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("WishBookSign"), FString());
#endif
}

void AToTheMoonPlayerController::WishBookCancel()
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("WishBookCancel"), FString());
#endif
}

void AToTheMoonPlayerController::WishBookReturn(const FString& Id)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("WishBookReturn"), Id.Left(48));
#endif
}

void AToTheMoonPlayerController::WishBookOpen()
{
#if !UE_BUILD_SHIPPING
	// The debug look: stays open outside the Hangar too (its buttons still go to the server, which refuses there)
	ShowWishBook(true);
	if (UWishBookWidget* Book = Cast<UWishBookWidget>(WishBookWidget))
	{
		Book->bDebugKeepOpen = true;
	}
#endif
}

void AToTheMoonPlayerController::HangarOpen()
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("HangarOpen"), FString());
#endif
}

void AToTheMoonPlayerController::CompanyGive(const FString& Id)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("Give"), Id.Left(48));
#endif
}

void AToTheMoonPlayerController::CompanyTake(const FString& Id)
{
#if !UE_BUILD_SHIPPING
	ServerCompanyCommand(TEXT("Take"), Id.Left(48));
#endif
}

void AToTheMoonPlayerController::ServerCompanyCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (UCompanyComponent* Company = UCompanyComponent::Get(this))
	{
		Company->RunDebugCommand(Command.Left(16), Args.Left(64), this, Lines);
	}
	else
	{
		Lines.Add(TEXT("no company (game state is not AToTheMoonGameState)."));
	}
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogCompany, Log, TEXT("Company%s: %s (requested by %s)"), *Command, *Lines[Index], *GetNameSafe(PlayerState));
		// Only the first line goes on screen; the rest are console lines
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Company] %s: %s"), *Command, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::ServerNozzleToPort_Implementation()
{
#if !UE_BUILD_SHIPPING
	FString Message;
	URefuelComponent::DebugNozzleToPort(this, Message);
	TTMRefuelPayoutCmdHelpers::ReplyDepotCommand(this, Message);
#endif
}

void AToTheMoonPlayerController::ServerRefuelFill_Implementation(float Percent)
{
#if !UE_BUILD_SHIPPING
	// Never trust the number as sent
	const float SafePercent = FMath::IsFinite(Percent) ? FMath::Clamp(Percent, 0.0f, 100.0f) : 0.0f;
	FString Message;
	URefuelComponent::DebugSetTankPercent(this, SafePercent, Message);
	TTMRefuelPayoutCmdHelpers::ReplyDepotCommand(this, Message);
#endif
}

void AToTheMoonPlayerController::ServerFuelSurge_Implementation()
{
#if !UE_BUILD_SHIPPING
	FString Message;
	URefuelComponent::DebugForceSurge(this, Message);
	TTMRefuelPayoutCmdHelpers::ReplyDepotCommand(this, Message);
#endif
}

void AToTheMoonPlayerController::ServerDepart_Implementation()
{
#if !UE_BUILD_SHIPPING
	// Same server path as finishing the hold on the launch key during Refuel (no reach, no hold time)
	FString Message;
	URefuelComponent::TryDepart(this, this, TEXT("Depart command"), Message);
	TTMRefuelPayoutCmdHelpers::ReplyDepotCommand(this, Message);
#endif
}

void AToTheMoonPlayerController::ServerRequestNextRun_Implementation(bool bDebugAnyPlayer)
{
	// CONTINUE ships; the any-player debug path does not
#if UE_BUILD_SHIPPING
	bDebugAnyPlayer = false;
#endif
	FString Message;
	UPayoutComponent::TryRequestNextRun(this, this, !bDebugAnyPlayer, bDebugAnyPlayer ? TEXT("NextRun command") : TEXT("CONTINUE"), Message);
	TTMRefuelPayoutCmdHelpers::ReplyDepotCommand(this, Message);
}

// ---------------------------------------------------------------------------------------------------------------
// Passengers (stage 7). Pax* commands run on the server; Grab / Throw on a passenger is decided here on the owning
// client and validated by the passenger manifest on the server.

void AToTheMoonPlayerController::PaxStatus()
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Status"), FString());
#endif
}

void AToTheMoonPlayerController::PaxRelease(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Release"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxAboard(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Aboard"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxSeat(const FString& IdAndSeat)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Seat"), IdAndSeat.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxBelt(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Belt"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxUnbelt(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Unbelt"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxStand(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Stand"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxToGate(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("ToGate"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxTumble(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Tumble"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxDawdle(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Dawdle"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxMood(const FString& IdAndValue)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Mood"), IdAndValue.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxWant(const FString& IdAndWant)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Want"), IdAndWant.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxFurious(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Furious"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxFret(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Fret"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxOwnCrate(const FString& IdAndCrate)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("OwnCrate"), IdAndCrate.Left(64));
#endif
}

void AToTheMoonPlayerController::ShoreFree()
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("ShoreFree"), FString());
#endif
}

void AToTheMoonPlayerController::ShoreHorn()
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("ShoreHorn"), FString());
#endif
}

void AToTheMoonPlayerController::ShoreStatus()
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("ShoreStatus"), FString());
#endif
}

void AToTheMoonPlayerController::TurnaroundStatus()
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("TurnaroundStatus"), FString());
#endif
}

void AToTheMoonPlayerController::ShoreClockExpire()
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("ShoreClockExpire"), FString());
#endif
}

void AToTheMoonPlayerController::PaxBehaviour(const FString& IdAndBehaviour)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Behaviour"), IdAndBehaviour.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxAshore(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Ashore"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::PaxToShip(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("ToShip"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::StowawaySpawn(const FString& Spot)
{
#if !UE_BUILD_SHIPPING
	ServerTicketCommand(TEXT("StowawaySpawn"), Spot.Left(16));
#endif
}

void AToTheMoonPlayerController::StowawayReveal()
{
#if !UE_BUILD_SHIPPING
	ServerTicketCommand(TEXT("StowawayReveal"), FString());
#endif
}

void AToTheMoonPlayerController::StowawayTire()
{
#if !UE_BUILD_SHIPPING
	ServerTicketCommand(TEXT("StowawayTire"), FString());
#endif
}

void AToTheMoonPlayerController::PaxVerify(const FString& IdOrAll)
{
#if !UE_BUILD_SHIPPING
	ServerTicketCommand(TEXT("PaxVerify"), IdOrAll.Left(64));
#endif
}

void AToTheMoonPlayerController::TicketStatus()
{
#if !UE_BUILD_SHIPPING
	ServerTicketCommand(TEXT("TicketStatus"), FString());
#endif
}

void AToTheMoonPlayerController::OfferRoll(const FString& BuyOrRefuse)
{
#if !UE_BUILD_SHIPPING
	ServerTicketCommand(TEXT("OfferRoll"), BuyOrRefuse.Left(64));
#endif
}

void AToTheMoonPlayerController::AirlockLever()
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Lever"), FString());
#endif
}

void AToTheMoonPlayerController::AirlockRefill()
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Refill"), FString());
#endif
}

void AToTheMoonPlayerController::AirlockStatus()
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("LeverStatus"), FString());
#endif
}

void AToTheMoonPlayerController::SeatBeltSign(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerPaxCommand(TEXT("Sign"), OnOff.Left(64));
#endif
}

void AToTheMoonPlayerController::EventBlowout()
{
#if !UE_BUILD_SHIPPING
	ServerInFlightEventCommand(TEXT("Blowout"), FString());
#endif
}

void AToTheMoonPlayerController::EventBlowoutRoll(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerInFlightEventCommand(TEXT("Roll"), OnOff.Left(16));
#endif
}

void AToTheMoonPlayerController::PaxEject(const FString& IdAndCause)
{
#if !UE_BUILD_SHIPPING
	ServerInFlightEventCommand(TEXT("PaxEject"), IdAndCause.Left(64));
#endif
}

void AToTheMoonPlayerController::CrewEject(const FString& WhoAndCause)
{
#if !UE_BUILD_SHIPPING
	ServerInFlightEventCommand(TEXT("CrewEject"), WhoAndCause.Left(64));
#endif
}

void AToTheMoonPlayerController::RingTimer(const FString& Seconds)
{
#if !UE_BUILD_SHIPPING
	ServerInFlightEventCommand(TEXT("RingTimer"), Seconds.Left(16));
#endif
}

void AToTheMoonPlayerController::OutsideStatus()
{
#if !UE_BUILD_SHIPPING
	ServerInFlightEventCommand(TEXT("OutsideStatus"), FString());
#endif
}

void AToTheMoonPlayerController::ServerInFlightEventCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (UInFlightEventComponent* Events = UInFlightEventComponent::Get(this))
	{
		Events->RunDebugCommand(this, Command.Left(16), Args.Left(64), Lines);
	}
	else
	{
		Lines.Add(TEXT("no in-flight events component (game state is not AToTheMoonGameState)."));
	}
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogPassengers, Log, TEXT("[Blowout] %s: %s (requested by %s)"), *Command, *Lines[Index], *GetNameSafe(PlayerState));
		// Only the first line goes on screen; the rest are console lines
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Ship] %s: %s"), *Command, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::ServerPaxCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (Command.Equals(TEXT("ShoreClockExpire"), ESearchCase::IgnoreCase) && !IsLocalController())
	{
		// Stage 14b: charges a fee, so the host only (a listen server's own controller is the local one)
		Lines.Add(TEXT("host only."));
	}
	else if (UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this))
	{
		Passengers->RunDebugCommand(Command.Left(16), Args.Left(64), Lines);
	}
	else
	{
		Lines.Add(TEXT("no passenger manifest (game state is not AToTheMoonGameState)."));
	}

	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogPassengers, Log, TEXT("Pax%s: %s (requested by %s)"), *Command, *Lines[Index], *GetNameSafe(PlayerState));
		// Only the first line goes on screen; the rest are console lines
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Cabin] Pax%s: %s"), *Command, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::ServerTicketCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (UTicketCheckComponent* TicketCheck = UTicketCheckComponent::Get(this))
	{
		TicketCheck->RunDebugCommand(Command.Left(16), Args.Left(64), this, Lines);
	}
	else
	{
		Lines.Add(TEXT("no ticket check (game state is not AToTheMoonGameState)."));
	}
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogPassengers, Log, TEXT("%s: %s (requested by %s)"), *Command, *Lines[Index], *GetNameSafe(PlayerState));
		// Only the first line goes on screen; the rest are console lines
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Cabin] %s: %s"), *Command, *Lines[Index]) : Lines[Index]);
	}
#endif
}

bool AToTheMoonPlayerController::HandleCrewBodyThrowInput(bool bPressed)
{
	ACharacter* Own = GetPawn<ACharacter>();
	UWorld* World = GetWorld();
	if (!Own || !World)
	{
		return false;
	}
	// Carrying a crewmate: the press starts the tap-or-hold, the release decides
	if (ACharacter* Carried = TTMCrewBody::GetCarriedCrew(Own))
	{
		if (bPressed)
		{
			LocalCrewBodyThrowStart = World->GetTimeSeconds();
			return true;
		}
		if (LocalCrewBodyThrowStart < 0.0)
		{
			// The release of the press that lifted them
			LocalCrewBodyThrowStart = -1.0;
			return true;
		}
		const UGrabberComponent* Grabber = Own->FindComponentByClass<UGrabberComponent>();
		const float TapSeconds = Grabber && Grabber->OutsideThrowTapSeconds > 0.0f ? Grabber->OutsideThrowTapSeconds : 0.25f;
		const bool bToss = World->GetTimeSeconds() - LocalCrewBodyThrowStart > TapSeconds;
		LocalCrewBodyThrowStart = -1.0;
		FVector ViewLocation;
		FRotator ViewRotation;
		GetPlayerViewPoint(ViewLocation, ViewRotation);
		ServerCrewBodyAction(Carried, bToss ? 2 : 1, ViewRotation.Vector());
		return true;
	}
	if (!bPressed)
	{
		// The release of a press that lifted someone (or of nothing about a body)
		const bool bWasOurs = LocalCrewBodyThrowStart != -1.0;
		LocalCrewBodyThrowStart = -1.0;
		return bWasOurs;
	}
	// Empty hands, looking at a limp crewmate inside within grab reach: lift them
	const UGrabberComponent* Grabber = Own->FindComponentByClass<UGrabberComponent>();
	if ((Grabber && Grabber->IsHolding()) || TTMEvaPhysicsBridge::IsOutside(Own))
	{
		return false;
	}
	const UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this);
	if (Passengers && (Passengers->FindLedBy(Own) || Passengers->FindCarriedBy(Own)))
	{
		return false;
	}
	ACharacter* Body = TTMVitalsView::FindAimedCrewFor(this, TTMVitalsView::CrewLiftAimReachCm, true);
	if (!Body || !TTMVitalsView::IsWithinCrewLiftReach(Own, Body) || TTMEvaPhysicsBridge::IsOutside(Body) || TTMCrewBody::IsBeingCarried(Body))
	{
		return false;
	}
	// The release of this press does nothing (a lift is not a tap)
	LocalCrewBodyThrowStart = -2.0;
	ServerCrewBodyAction(Body, 0, FVector::ZeroVector);
	return true;
}

void AToTheMoonPlayerController::ServerCrewBodyAction_Implementation(ACharacter* Body, uint8 Action, FVector_NetQuantizeNormal TossDir)
{
	ACharacter* Own = GetPawn<ACharacter>();
	if (!Own || !Body || Body == Own || UCrewVitalsComponent::IsDown(Own) || TTMCrewBody::IsInputLocked(Own))
	{
		return;
	}
	if (Action == 0)
	{
		// Reach and empty hands are ours; the body's and the carrier's own rules are physics-netcode's
		const UGrabberComponent* Grabber = Own->FindComponentByClass<UGrabberComponent>();
		const UCrewVitalsComponent* OwnVitals = UCrewVitalsComponent::Get(Own);
		const float Slack = OwnVitals ? OwnVitals->Tuning.CrewLiftServerSlackCm : 50.0f;
		FString WhyNot;
		if (Grabber && Grabber->IsHolding())
		{
			WhyNot = TEXT("hands full");
		}
		else if (!TTMVitalsView::IsWithinCrewLiftReach(Own, Body, Slack))
		{
			WhyNot = TEXT("out of reach");
		}
		else if (!UCrewVitalsComponent::IsDown(Body))
		{
			WhyNot = TEXT("not down");
		}
		if (WhyNot.IsEmpty() && TTMCrewBody::CanBeginCrewCarry(Own, Body, &WhyNot) && TTMCrewBody::BeginCrewCarry(Own, Body))
		{
			const UCrewVitalsComponent* BodyVitals = UCrewVitalsComponent::Get(Body);
			UE_LOG(LogVitals, Log, TEXT("[Vitals] %s lifts %s over the shoulder."), *GetNameSafe(PlayerState),
				BodyVitals ? *BodyVitals->GetCrewName() : *GetNameSafe(Body));
			return;
		}
		const UCrewVitalsComponent* BodyVitals = UCrewVitalsComponent::Get(Body);
		UE_LOG(LogVitals, Log, TEXT("[Vitals] %s can't lift %s: %s."), *GetNameSafe(PlayerState),
			BodyVitals ? *BodyVitals->GetCrewName() : *GetNameSafe(Body), *WhyNot);
		return;
	}
	if (TTMCrewBody::GetCarriedCrew(Own) != Body)
	{
		return;
	}
	TTMCrewBody::EndCrewCarry(Body, Action == 2 ? TTMCrewBody::ECarryEnd::Toss : TTMCrewBody::ECarryEnd::SetDown, FVector(TossDir));
}

bool AToTheMoonPlayerController::HandlePassengerGrabInput(bool bThrowButton)
{
	APawn* ControlledPawn = GetPawn();
	const UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this);
	if (!ControlledPawn || !Passengers || Passengers->GetManifest().Entries.Num() == 0)
	{
		return false;
	}

	// Already leading or carrying: this press is about that passenger
	if (APassengerCharacter* Led = Passengers->FindLedBy(ControlledPawn))
	{
		ServerPassengerAction(Led, static_cast<uint8>(bThrowButton ? EPassengerHandAction::PickUp : EPassengerHandAction::LetGo));
		return true;
	}
	if (APassengerCharacter* Carried = Passengers->FindCarriedBy(ControlledPawn))
	{
		ServerPassengerAction(Carried, static_cast<uint8>(EPassengerHandAction::PutDown));
		return true;
	}

	// Holding a crate: the grabber's press
	const UGrabberComponent* Grabber = ControlledPawn->FindComponentByClass<UGrabberComponent>();
	if (Grabber && Grabber->IsHolding())
	{
		return false;
	}

	// Looking at a passenger within grab reach
	UWorld* World = GetWorld();
	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewLocation, ViewRotation);
	const float Reach = Grabber ? Grabber->ReachCm : 200.0f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxGrabTrace), false, ControlledPawn);
	TTMPaxTraceHelpers::IgnoreAttachedActors(ControlledPawn, Params);
	FHitResult Hit;
	if (World && World->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * Reach, ECC_Visibility, Params))
	{
		if (APassengerCharacter* Passenger = Cast<APassengerCharacter>(Hit.GetActor()))
		{
			ServerPassengerAction(Passenger, static_cast<uint8>(bThrowButton ? EPassengerHandAction::PickUp : EPassengerHandAction::TakeHand));
			return true;
		}
	}
	return false;
}

void AToTheMoonPlayerController::ServerPassengerAction_Implementation(APassengerCharacter* Passenger, uint8 Action)
{
	if (Action > static_cast<uint8>(EPassengerHandAction::PutDown))
	{
		return;
	}
	// Stage 17 V2: nobody takes a hand while blacked out, waking or dead
	if (const ACharacter* OwnCharacter = GetPawn<ACharacter>(); OwnCharacter
		&& (UCrewVitalsComponent::IsDown(OwnCharacter) || TTMCrewBody::IsInputLocked(OwnCharacter)))
	{
		return;
	}
	if (UPassengerManifestComponent* Passengers = UPassengerManifestComponent::Get(this))
	{
		Passengers->HandlePassengerAction(this, Passenger, static_cast<EPassengerHandAction>(Action));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Run results screen hook (local). Stage 6b supplies the widget (UPayoutComponent::GetDefaultRunResultsWidgetClass).

void AToTheMoonPlayerController::RefreshRunResultsVisibility()
{
	const bool bWanted = UPayoutComponent::ShouldShowRunResults(this);
	if (bWanted != bRunResultsShown)
	{
		ShowRunResults(bWanted);
	}
}

void AToTheMoonPlayerController::ShowRunResults(bool bShow)
{
	if (!IsLocalController())
	{
		return;
	}

	bRunResultsShown = bShow;

	if (bShow)
	{
		if (!RunResultsWidget)
		{
			const TSubclassOf<UUserWidget> WidgetClass = RunResultsWidgetClass ? RunResultsWidgetClass : UPayoutComponent::GetDefaultRunResultsWidgetClass();
			if (!WidgetClass)
			{
				if (!bWarnedNoRunResultsWidget)
				{
					bWarnedNoRunResultsWidget = true;
					UE_LOG(LogMission, Log, TEXT("Results screen: no widget class yet; the HUD payout line stands in."));
				}
				return;
			}
			RunResultsWidget = CreateWidget<UUserWidget>(this, WidgetClass);
		}

		if (!RunResultsWidget)
		{
			return;
		}

		if (!RunResultsWidget->IsInViewport())
		{
			RunResultsWidget->AddToPlayerScreen(10);
		}

		// The pawn stands still behind the screen: UI input only, mouse on. Esc does not close it.
		StopLocalUse(TEXT("results screen"));
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(RunResultsWidget->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		SetShowMouseCursor(true);
		bRunResultsOwnsInput = true;
		UE_LOG(LogMission, Log, TEXT("Results screen shown."));
		return;
	}

	if (RunResultsWidget)
	{
		RunResultsWidget->RemoveFromParent();
		RunResultsWidget = nullptr;
	}

	if (bRunResultsOwnsInput)
	{
		bRunResultsOwnsInput = false;
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
		UE_LOG(LogMission, Log, TEXT("Results screen closed."));
	}
}

void AToTheMoonPlayerController::ClientOpenWishBook_Implementation()
{
	ShowWishBook(true);
}

void AToTheMoonPlayerController::ServerWishBookAction_Implementation(EWishBookAction Action, FName ItemId)
{
	UCompanyComponent* Company = UCompanyComponent::Get(this);
	if (!Company)
	{
		return;
	}
	// R2 review [Claude, 25 Dec 2026]: only the lectern hold countersigns (a crewmate has to walk over and hold the pen)
	if (Action == EWishBookAction::Countersign)
	{
		ClientMessage(TEXT("[Company] Countersign at the Wish Book lectern: hold Use for 1 s."));
		return;
	}
	// The book's buttons work at the lectern only: the Use reach (with its lag slack) from any lectern
	bool bNear = false;
	for (TActorIterator<AWishBookLectern> It(GetWorld()); It && !bNear; ++It)
	{
		bNear = IsWithinUseReach(*It);
	}
	if (!bNear)
	{
		UE_LOG(LogCompany, Log, TEXT("[WishBook] %s's %s refused: not at a Wish Book lectern."), *GetNameSafe(PlayerState),
			*UEnum::GetValueAsString(Action));
		ClientMessage(TEXT("[Company] The Wish Book's order forms are at the lectern: walk back to it."));
		return;
	}
	// Everything else is checked on the company (the Hangar, listed, unlocked, owned, pending, CREDIT HOLD, the bank, who)
	Company->ServerShopActionBy(this, Action, ItemId);
}

void AToTheMoonPlayerController::ShowWishBook(bool bShow)
{
	if (!IsLocalController())
	{
		return;
	}
	if (!bShow)
	{
		if (WishBookWidget)
		{
			WishBookWidget->RemoveFromParent();
			WishBookWidget = nullptr;
			// Give the input back unless the results screen holds it
			if (!bRunResultsOwnsInput)
			{
				SetInputMode(FInputModeGameOnly());
				SetShowMouseCursor(false);
			}
			UE_LOG(LogCompany, Log, TEXT("[WishBook] Closed."));
		}
		return;
	}
	if (WishBookWidget || bRunResultsShown)
	{
		return;
	}
	const TSubclassOf<UUserWidget> WidgetClass = WishBookWidgetClass ? WishBookWidgetClass : TSubclassOf<UUserWidget>(UWishBookWidget::StaticClass());
	WishBookWidget = CreateWidget<UUserWidget>(this, WidgetClass);
	if (!WishBookWidget)
	{
		return;
	}
	WishBookWidget->AddToPlayerScreen(9);
	// The reader stands still: UI input only, the mouse on (Esc closes it)
	StopLocalUse(TEXT("Wish Book"));
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(WishBookWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	SetShowMouseCursor(true);
	if (USoundBase* Flip = Cast<USoundBase>(TTMVitalsFx::LoadAudioAsset(TEXT("SFX_BookPageFlip"))))
	{
		UGameplayStatics::PlaySound2D(this, Flip);
	}
	UE_LOG(LogCompany, Log, TEXT("[WishBook] Opened."));
}

void AToTheMoonPlayerController::ClientMessage_Implementation(const FString& S, FName Type, float MsgLifeTime)
{
	Super::ClientMessage_Implementation(S, Type, MsgLifeTime);

	// Player notices (refusals, "you were shuttled aboard", command replies) also show on screen for a few seconds
	static const TCHAR* const NoticePrefixes[] = { TEXT("[Ship]"), TEXT("[Mission]"), TEXT("[Checklist]"), TEXT("[Cargo]"), TEXT("[Depot]"), TEXT("[Cabin]"), TEXT("[Company]"),
		TEXT("[Gibby]") };
	for (const TCHAR* Prefix : NoticePrefixes)
	{
		if (S.StartsWith(Prefix))
		{
			LastNotice = S;
			LastNoticeTime = GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;
			return;
		}
	}
}

bool AToTheMoonPlayerController::GetRecentNotice(FString& OutNotice) const
{
	const UWorld* World = GetWorld();
	if (LastNoticeTime < 0.0 || !World || World->GetTimeSeconds() - LastNoticeTime > NoticeSeconds)
	{
		return false;
	}
	OutNotice = LastNotice;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Ship flight (physics-netcode, Docs/ShipFlightDamage_Plan.md "F1 API")

void AToTheMoonPlayerController::SendShipPilotInput(const FShipPilotInput& Input)
{
	if (!IsLocalController())
	{
		return;
	}

	FShipPilotInput Clean = Input;
	Clean.Sanitize();

	if (HasAuthority())
	{
		// Listen-server host: no RPC
		if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			Nav->ReceivePilotInput(this, Clean);
		}
		return;
	}

	// About 30 packets a second; a big jump of the yoke or lever goes out at once
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	const float Jump = FMath::Max(FMath::Max(FMath::Abs(Clean.Pitch - LastShipPilotInputSent.Pitch), FMath::Abs(Clean.Yaw - LastShipPilotInputSent.Yaw)),
		FMath::Max(FMath::Abs(Clean.Roll - LastShipPilotInputSent.Roll), FMath::Abs(Clean.Throttle - LastShipPilotInputSent.Throttle)));
	if (LastShipPilotInputSendTime >= 0.0 && Now - LastShipPilotInputSendTime < 1.0 / 30.0 && Jump < 0.25f)
	{
		return;
	}

	LastShipPilotInputSendTime = Now;
	LastShipPilotInputSent = Clean;
	ServerShipPilotInput(Clean);
}

void AToTheMoonPlayerController::ServerShipPilotInput_Implementation(FShipPilotInput Input)
{
	if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		Nav->ReceivePilotInput(this, Input);
	}
}

void AToTheMoonPlayerController::RequestLeavePilotSeat()
{
	if (IsLocalController())
	{
		ServerLeavePilotSeat();
	}
}

void AToTheMoonPlayerController::ServerLeavePilotSeat_Implementation()
{
	if (APilotSeat* PilotSeat = APilotSeat::FindSeatOccupiedBy(GetPawn()))
	{
		PilotSeat->ServerLeave(TEXT("jumped up"));
	}
}

void AToTheMoonPlayerController::NavStatus(const FString& Where)
{
#if !UE_BUILD_SHIPPING
	if (Where.TrimStartAndEnd().Equals(TEXT("server"), ESearchCase::IgnoreCase))
	{
		ServerShipNavCommand(TEXT("Status"), FString());
		return;
	}

	const UShipNavComponent* Nav = UShipNavComponent::Get(this);
	if (!Nav)
	{
		PrintMissionDebug(TEXT("Nav: no nav state (game state is not AToTheMoonGameState)."));
		return;
	}
	TArray<FString> Lines;
	Nav->GetDebugLines(Lines);
	// F7a: this machine's cough feedback (the light dip and the puffs are local)
	if (const UFlyDamageFeedbackSubsystem* Feedback = UFlyDamageFeedbackSubsystem::Get(this))
	{
		Lines.Add(Feedback->DescribeState());
	}
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::NavAuto(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Auto"), OnOff.Left(16));
#endif
}

void AToTheMoonPlayerController::NavPilot(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Pilot"), OnOff.Left(16));
#endif
}

void AToTheMoonPlayerController::NavInput(const FString& Values)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Input"), Values.Left(64));
#endif
}

void AToTheMoonPlayerController::NavRoll(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Roll"), Args.Left(64));
#endif
}

void AToTheMoonPlayerController::NavFuel(const FString& Percent)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Fuel"), Percent.TrimStartAndEnd().Left(16));
#endif
}

void AToTheMoonPlayerController::NavFlyDamage(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("FlyDamage"), Args.TrimStartAndEnd().Left(16));
#endif
}

void AToTheMoonPlayerController::NavSputter(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Sputter"), Args.TrimStartAndEnd().Left(16));
#endif
}

void AToTheMoonPlayerController::NavFlyDamageOff(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("FlyDamageOff"), OnOff.TrimStartAndEnd().Left(16));
#endif
}

void AToTheMoonPlayerController::NavField(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Field"), Args.Left(64));
#endif
}

void AToTheMoonPlayerController::NavFieldStatus(const FString& Where)
{
#if !UE_BUILD_SHIPPING
	if (Where.TrimStartAndEnd().Equals(TEXT("server"), ESearchCase::IgnoreCase))
	{
		ServerShipNavCommand(TEXT("FieldStatus"), FString());
		return;
	}

	const UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	if (!Field)
	{
		PrintMissionDebug(TEXT("Field: no asteroid field component (game state is not AToTheMoonGameState)."));
		return;
	}
	TArray<FString> Lines;
	Field->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::NavFieldShow(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	if (!Field)
	{
		PrintMissionDebug(TEXT("Field: no asteroid field component."));
		return;
	}
	const FString Arg = OnOff.TrimStartAndEnd();
	bool bShow = !Field->IsDebugShow();
	if (Arg.Equals(TEXT("on"), ESearchCase::IgnoreCase) || Arg == TEXT("1"))
	{
		bShow = true;
	}
	else if (Arg.Equals(TEXT("off"), ESearchCase::IgnoreCase) || Arg == TEXT("0"))
	{
		bShow = false;
	}
	Field->SetDebugShow(bShow);
	PrintMissionDebug(FString::Printf(TEXT("Field debug draw %s (this machine only)."), bShow ? TEXT("on") : TEXT("off")));
#endif
}

void AToTheMoonPlayerController::NavRock(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Rock"), Args.Left(64));
#endif
}

void AToTheMoonPlayerController::NavFieldGod(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("FieldGod"), OnOff.Left(16));
#endif
}

void AToTheMoonPlayerController::NavFieldNow()
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("FieldNow"), FString());
#endif
}

void AToTheMoonPlayerController::NavJunk(const FString& Which)
{
#if !UE_BUILD_SHIPPING
	ServerShipNavCommand(TEXT("Junk"), Which.Left(16));
#endif
}

void AToTheMoonPlayerController::NavScopeTest(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	int32 Count = 0;
	URadarScopeComponent::ForEachScope(this, [this, &OnOff, &Count](URadarScopeComponent& Scope)
	{
		const bool bOn = OnOff.IsEmpty() ? !Scope.IsTestPattern() : (OnOff.Equals(TEXT("on"), ESearchCase::IgnoreCase) || OnOff == TEXT("1"));
		Scope.SetTestPattern(bOn);
		PrintMissionDebug(FString::Printf(TEXT("[Scope] test pattern %s | %s"), bOn ? TEXT("ON") : TEXT("off"), *Scope.GetStatusLine()));
		++Count;
	});
	if (Count == 0)
	{
		PrintMissionDebug(TEXT("[Scope] no radar scope in this world (place an AFlightDeckConsole)."));
	}
#endif
}

void AToTheMoonPlayerController::NextStep(const FString& OnOff)
{
	if (AToTheMoonHUD* TTMHUD = Cast<AToTheMoonHUD>(GetHUD()))
	{
		const bool bShow = OnOff.IsEmpty() ? !TTMHUD->IsNextStepShown() : (OnOff.Equals(TEXT("on"), ESearchCase::IgnoreCase) || OnOff == TEXT("1"));
		TTMHUD->SetNextStepShown(bShow);
		ClientMessage(FString::Printf(TEXT("Next step line %s."), bShow ? TEXT("shown") : TEXT("hidden")));
	}
}

void AToTheMoonPlayerController::ServerShipNavCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (Command.Equals(TEXT("Junk"), ESearchCase::IgnoreCase))
	{
		// F4c: the same event the field fires when junk touches the nose (UShipDamageComponent adds it to the windshield)
		uint8 Bit = ::ShipDamage::JunkTray;
		if (Args.Equals(TEXT("tape"), ESearchCase::IgnoreCase)) { Bit = ::ShipDamage::JunkTape; }
		else if (Args.Equals(TEXT("foil"), ESearchCase::IgnoreCase)) { Bit = ::ShipDamage::JunkFoil; }
		if (UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this))
		{
			Field->OnJunkContact.Broadcast(INDEX_NONE, Bit);
			Lines.Add(FString::Printf(TEXT("junk %s on the windshield (OnJunkContact bit %d)."), Bit == ::ShipDamage::JunkTape ? TEXT("tape")
				: (Bit == ::ShipDamage::JunkFoil ? TEXT("foil") : TEXT("tray")), Bit));
		}
		else
		{
			Lines.Add(TEXT("no asteroid field component on the game state."));
		}
	}
	else if (UShipNavComponent* Nav = UShipNavComponent::Get(this))
	{
		Nav->RunDebugCommand(this, Command.Left(16), Args.Left(64), Lines);
	}
	else
	{
		Lines.Add(TEXT("no nav state (game state is not AToTheMoonGameState)."));
	}

	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogShipNav, Log, TEXT("Nav%s: %s (requested by %s)"), *Command, *Lines[Index], *GetNameSafe(PlayerState));
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Ship] Nav%s: %s"), *Command, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::ShipDamage(const FString& ZoneAndState)
{
#if !UE_BUILD_SHIPPING
	ServerShipDamageCommand(TEXT("Damage"), ZoneAndState.Left(64));
#endif
}

void AToTheMoonPlayerController::ShipHit(const FString& ZoneAndSeverity)
{
#if !UE_BUILD_SHIPPING
	ServerShipDamageCommand(TEXT("Hit"), ZoneAndSeverity.Left(64));
#endif
}

void AToTheMoonPlayerController::ShipRepairAll()
{
#if !UE_BUILD_SHIPPING
	ServerShipDamageCommand(TEXT("RepairAll"), FString());
#endif
}

void AToTheMoonPlayerController::ShipDamageStatus(const FString& Where)
{
#if !UE_BUILD_SHIPPING
	if (Where.TrimStartAndEnd().Equals(TEXT("server"), ESearchCase::IgnoreCase))
	{
		ServerShipDamageCommand(TEXT("Status"), FString());
		return;
	}

	const UShipDamageComponent* Damage = UShipDamageComponent::Get(this);
	if (!Damage)
	{
		PrintMissionDebug(TEXT("Damage: no damage state (game state is not AToTheMoonGameState)."));
		return;
	}
	TArray<FString> Lines;
	Damage->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::RepairStatus(const FString& Where)
{
#if !UE_BUILD_SHIPPING
	if (Where.TrimStartAndEnd().Equals(TEXT("server"), ESearchCase::IgnoreCase))
	{
		ServerRepairCommand(TEXT("Status"), FString());
		return;
	}
	const UShipRepairComponent* Repair = UShipRepairComponent::Get(this);
	if (!Repair)
	{
		PrintMissionDebug(TEXT("Repair: no repair state (game state is not AToTheMoonGameState)."));
		return;
	}
	TArray<FString> Lines;
	Repair->GetDebugLines(Lines);
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::RepairGive(const FString& Tool)
{
#if !UE_BUILD_SHIPPING
	ServerRepairCommand(TEXT("Give"), Tool);
#endif
}

void AToTheMoonPlayerController::RepairJob(const FString& ZoneAndJob)
{
#if !UE_BUILD_SHIPPING
	ServerRepairCommand(TEXT("Job"), ZoneAndJob);
#endif
}

void AToTheMoonPlayerController::RepairReset()
{
#if !UE_BUILD_SHIPPING
	ServerRepairCommand(TEXT("Reset"), FString());
#endif
}

void AToTheMoonPlayerController::ServerRepairCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (UShipRepairComponent* Repair = UShipRepairComponent::Get(this))
	{
		Repair->RunDebugCommand(this, Command.Left(16), Args.Left(64), Lines);
	}
	else
	{
		Lines.Add(TEXT("no repair state (game state is not AToTheMoonGameState)."));
	}
	const FString Name = FString(TEXT("Repair")) + Command;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogShipRepair, Log, TEXT("%s: %s (requested by %s)"), *Name, *Lines[Index], *GetNameSafe(PlayerState));
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Ship] %s: %s"), *Name, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::EvaSuit(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Suit"), OnOff);
#endif
}

void AToTheMoonPlayerController::EvaCycle(const FString& OpenCloseForce)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Cycle"), OpenCloseForce);
#endif
}

void AToTheMoonPlayerController::EvaOut()
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Out"), FString());
#endif
}

void AToTheMoonPlayerController::EvaIn()
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("In"), FString());
#endif
}

void AToTheMoonPlayerController::EvaTether(const FString& Metres)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Tether"), Metres);
#endif
}

void AToTheMoonPlayerController::EvaLock(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Lock"), OnOff);
#endif
}

void AToTheMoonPlayerController::EvaShake(const FString& PushCmS)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Shake"), PushCmS);
#endif
}

void AToTheMoonPlayerController::EvaColour(const FString& Colour)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Colour"), Colour);
#endif
}

void AToTheMoonPlayerController::HullCamExposure(const FString& Ev)
{
#if !UE_BUILD_SHIPPING
	AHullCamMonitor* Monitor = AHullCamMonitor::FindInWorld(this);
	if (!Monitor)
	{
		PrintMissionDebug(TEXT("HullCamExposure: no hull camera monitor in this level."));
		return;
	}
	const FString Value = Ev.TrimStartAndEnd();
	if (!Value.IsEmpty() && Value.IsNumeric())
	{
		Monitor->SetFeedExposureBias(FCString::Atof(*Value));
	}
	PrintMissionDebug(FString::Printf(TEXT("HullCamExposure: %.2f EV (%s)"), Monitor->GetFeedExposureBias(), *Monitor->DescribeState()));
#endif
}

void AToTheMoonPlayerController::EvaUnclip()
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Unclip"), FString());
#endif
}

void AToTheMoonPlayerController::EvaJets(const FString& Percent)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Jets"), Percent);
#endif
}

void AToTheMoonPlayerController::EvaJetsInfinite(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("JetsInfinite"), OnOff);
#endif
}

void AToTheMoonPlayerController::EvaHold(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Hold"), OnOff);
#endif
}

void AToTheMoonPlayerController::EvaAdriftStatus()
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("AdriftStatus"), FString());
#endif
}

void AToTheMoonPlayerController::EvaBeacon(const FString& Seconds)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Beacon"), Seconds);
#endif
}

void AToTheMoonPlayerController::EvaTugNow(const FString& Now)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("TugNow"), Now);
#endif
}

void AToTheMoonPlayerController::EvaStatus(const FString& Where)
{
#if !UE_BUILD_SHIPPING
	if (Where.TrimStartAndEnd().Equals(TEXT("server"), ESearchCase::IgnoreCase))
	{
		ServerEvaCommand(TEXT("Status"), FString());
		return;
	}
	TArray<FString> Lines;
	AEvaAirlock::GetDebugLines(this, Lines);
	if (const UEvaJobComponent* Jobs = UEvaJobComponent::Get(this))
	{
		Jobs->GetDebugLines(Lines);
	}
	// F6d: this machine's hull camera monitor (AUTO's pick and the capture are local)
	if (const AHullCamMonitor* Monitor = AHullCamMonitor::FindInWorld(this))
	{
		Lines.Add(Monitor->DescribeState());
	}
	for (const FString& Line : Lines)
	{
		PrintMissionDebug(Line);
	}
#endif
}

void AToTheMoonPlayerController::EvaJob(const FString& ZoneAndWhat)
{
#if !UE_BUILD_SHIPPING
	ServerEvaCommand(TEXT("Job"), ZoneAndWhat);
#endif
}

void AToTheMoonPlayerController::Pillbox(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerPillboxCommand(Args.Left(64));
#endif
}

void AToTheMoonPlayerController::PillboxHeat(const FString& Percent)
{
#if !UE_BUILD_SHIPPING
	ServerPillboxCommand(FString::Printf(TEXT("heat %s"), *Percent.TrimStartAndEnd().Left(8)));
#endif
}

void AToTheMoonPlayerController::PillboxStatus()
{
#if !UE_BUILD_SHIPPING
	ServerPillboxCommand(TEXT("status"));
	// This machine's own view (a client's prediction and lamps can differ from the server's for a moment)
	if (const APillboxTurret* Turret = APillboxTurret::Get(this))
	{
		const UPillboxGunComponent* Gun = Turret->GetGun();
		const UPillboxGunFeedbackComponent* Fx = Turret->GetFeedback();
		const FString Here = FString::Printf(TEXT("here: heat %.0f %%%s, armed %s, SAFE lamp %s, HOT lamp %s, needle %.0f deg, tuning %s%s"),
			Gun ? Gun->GetHeat01() * 100.0f : 0.0f, (Gun && Gun->IsOverheated()) ? TEXT(" LOCKED") : TEXT(""),
			(Gun && Gun->IsArmed()) ? TEXT("yes") : TEXT("no"), Turret->IsSafeLampLit() ? TEXT("on") : TEXT("off"),
			Turret->IsHotLampLit() ? TEXT("on") : TEXT("off"), Turret->GetShownNeedleDeg(),
			Turret->GetServerTuning().bValid && Turret->GetLocalTuning().Matches(Turret->GetServerTuning()) ? TEXT("= server") : TEXT("server's (own differs or none yet)"),
			Fx ? *FString::Printf(TEXT(" | played: shots %d sparks %d steams %d busts %d chips %d saves %d barks %d dry clicks %d"),
				Fx->GetCounts().Shots, Fx->GetCounts().Sparks, Fx->GetCounts().Steams, Fx->GetCounts().Busts, Fx->GetCounts().Chips,
				Fx->GetCounts().Saves, Fx->GetCounts().Barks, Fx->GetCounts().DryClicks) : TEXT(""));
		UE_LOG(LogPillbox, Display, TEXT("[Pillbox] PillboxStatus %s"), *Here);
		ClientMessage(FString::Printf(TEXT("[Pillbox] %s"), *Here));
	}
#endif
}

void AToTheMoonPlayerController::PillboxMeasure(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	const FString Word = OnOff.TrimStartAndEnd();
	const bool bOn = Word.IsEmpty() ? !APillboxTurret::IsMeasureOn() : (Word.Equals(TEXT("on"), ESearchCase::IgnoreCase) || Word == TEXT("1"));
	APillboxTurret::SetMeasure(this, bOn);
	ClientMessage(FString::Printf(TEXT("[Ship] PillboxMeasure %s."), bOn ? TEXT("on") : TEXT("off")));
#endif
}

void AToTheMoonPlayerController::ServerPillboxAim_Implementation(uint16 YawQ, uint16 PitchQ, uint16 StampMs)
{
	if (APillboxTurret* Turret = APillboxTurret::Get(this))
	{
		Turret->ServerReceiveAim(this, YawQ, PitchQ, StampMs);
	}
}

void AToTheMoonPlayerController::ServerPillboxFire_Implementation(uint16 Seq, double ShotServerTime, uint16 YawQ, uint16 PitchQ)
{
	if (UPillboxGunComponent* Gun = UPillboxGunComponent::Get(this))
	{
		Gun->ServerHandleShot(this, Seq, ShotServerTime, YawQ, PitchQ);
	}
}

void AToTheMoonPlayerController::ServerPillboxCommand_Implementation(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	APillboxTurret::RunServerCommand(this, Args.Left(64), Lines);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] %s (requested by %s)"), *Lines[Index], *GetNameSafe(PlayerState));
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Ship] Pillbox: %s"), *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::ServerEvaCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (!TTMEvaDebug::RunServerCommand(this, Command.Left(16), Args.Left(64), Lines))
	{
		Lines.Add(TEXT("unknown EVA command."));
	}
	const FString Name = FString(TEXT("Eva")) + Command.Left(16);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogEVA, Log, TEXT("%s: %s (requested by %s)"), *Name, *Lines[Index], *GetNameSafe(PlayerState));
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Ship] %s: %s"), *Name, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::Vitals(const FString& PlayerName)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("Vitals"), PlayerName);
#endif
}

void AToTheMoonPlayerController::VitalsSet(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("VitalsSet"), Args);
#endif
}

void AToTheMoonPlayerController::SuitAir(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("SuitAir"), Args);
#endif
}

void AToTheMoonPlayerController::VitalsGod(const FString& OnOff)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("VitalsGod"), OnOff);
#endif
}

void AToTheMoonPlayerController::AirShow()
{
#if !UE_BUILD_SHIPPING
	bool& bShow = TTMShipAir::AirShowEnabled();
	bShow = !bShow;
	PrintMissionDebug(FString::Printf(TEXT("AirShow %s (this machine)"), bShow ? TEXT("on") : TEXT("off")));
#endif
}

void AToTheMoonPlayerController::VitalsFX(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	FString Line;
	TTMVitalsFx::ApplyDebugCommand(Args, Line);
	if (const UVitalsFxSubsystem* Fx = UVitalsFxSubsystem::Get(this))
	{
		Line += TEXT("\n") + Fx->DescribeState();
	}
	PrintMissionDebug(Line);
#endif
}

void AToTheMoonPlayerController::Blackout(const FString& PlayerName)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("Blackout"), PlayerName);
#endif
}

void AToTheMoonPlayerController::Kill(const FString& PlayerName)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("Kill"), PlayerName);
#endif
}

void AToTheMoonPlayerController::Revive(const FString& PlayerName)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("Revive"), PlayerName);
#endif
}

void AToTheMoonPlayerController::Hurt(const FString& Args)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("Hurt"), Args);
#endif
}

void AToTheMoonPlayerController::BodyUnpossess(const FString& PlayerName)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("BodyUnpossess"), PlayerName);
#endif
}

void AToTheMoonPlayerController::DeadList()
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("DeadList"), FString());
#endif
}

void AToTheMoonPlayerController::CrewLostNow()
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("CrewLostNow"), FString());
#endif
}

void AToTheMoonPlayerController::Spectate(const FString& What)
{
#if !UE_BUILD_SHIPPING
	ServerVitalsCommand(TEXT("Spectate"), What);
#endif
}

void AToTheMoonPlayerController::ServerVitalsCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	UCrewVitalsComponent::RunDebugCommand(this, Command.Left(16), Args.Left(64), Lines);
	const FString Name = Command.Left(16);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogVitals, Log, TEXT("%s: %s (requested by %s)"), *Name, *Lines[Index], *GetNameSafe(PlayerState));
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Ship] %s: %s"), *Name, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::ServerShipDamageCommand_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (UShipDamageComponent* Damage = UShipDamageComponent::Get(this))
	{
		Damage->RunDebugCommand(this, Command.Left(16), Args.Left(64), Lines);
	}
	else
	{
		Lines.Add(TEXT("no damage state (game state is not AToTheMoonGameState)."));
	}

	const FString Name = Command.Equals(TEXT("Damage"), ESearchCase::IgnoreCase) ? FString(TEXT("ShipDamage"))
		: Command.Equals(TEXT("Status"), ESearchCase::IgnoreCase) ? FString(TEXT("ShipDamageStatus")) : FString(TEXT("Ship")) + Command;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		UE_LOG(LogShipDamage, Log, TEXT("%s: %s (requested by %s)"), *Name, *Lines[Index], *GetNameSafe(PlayerState));
		ClientMessage(Index == 0 ? FString::Printf(TEXT("[Ship] %s: %s"), *Name, *Lines[Index]) : Lines[Index]);
	}
#endif
}

void AToTheMoonPlayerController::PrintMissionDebug(const FString& Line)
{
	const TCHAR* Side = GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server");
	UE_LOG(LogMission, Display, TEXT("[%s %s] %s"), Side, *GetNameSafe(PlayerState), *Line);

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (LocalPlayer && LocalPlayer->ViewportClient && LocalPlayer->ViewportClient->ViewportConsole)
	{
		LocalPlayer->ViewportClient->ViewportConsole->OutputText(Line);
	}
}
