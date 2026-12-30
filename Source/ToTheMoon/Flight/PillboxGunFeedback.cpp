// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flight/PillboxGunFeedback.h"
#include "Flight/PillboxGun.h"
#include "Flight/PillboxTurret.h"
#include "Flight/FlightDeckAssets.h"
#include "Flight/ShipPASubsystem.h"
#include "Hazards/AsteroidFieldComponent.h"
#include "Vitals/VitalsFx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "PillboxGunFeedback"

namespace TTMPillboxFeedbackLocal
{
	const TCHAR* const PillboxFeedbackSfxFolder = TEXT("/Game/Audio/SFX");
	const TCHAR* const PillboxFeedbackFxFolder = TEXT("/Game/Art/FirstPlayable/FX");
	const FName PillboxFeedbackMuzzleSocket(TEXT("Muzzle"));
	const FName PillboxFeedbackSteamSocket(TEXT("SteamVent"));

	double PillboxFeedbackNow(const UWorld* World)
	{
		return World ? World->GetRealTimeSeconds() : FPlatformTime::Seconds();
	}
}

UPillboxGunFeedbackComponent::UPillboxGunFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(false);
	BarkSpeaker = LOCTEXT("BarkSpeaker", "COCKPIT");
	SaveBark = LOCTEXT("SaveBark", "That one had our name on it!");
	OverheatBark = LOCTEXT("OverheatBark", "She's steaming!");
	FirstBustBark = LOCTEXT("FirstBustBark", "Nice shooting, Rock-Buster!");
}

APillboxTurret* UPillboxGunFeedbackComponent::GetTurret() const
{
	return Cast<APillboxTurret>(GetOwner());
}

void UPillboxGunFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	if (!Owner || Owner->GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}
	// The brief's muzzle flash: the bolt mesh, hidden until a shot
	UStaticMesh* BoltMesh = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Pillbox_Bolt"))));
	auto MakeFlash = [this, Owner, BoltMesh](const TCHAR* Name)
	{
		UStaticMeshComponent* Flash = NewObject<UStaticMeshComponent>(Owner, Name);
		Flash->SetUsingAbsoluteLocation(true);
		Flash->SetUsingAbsoluteRotation(true);
		Flash->SetUsingAbsoluteScale(true);
		Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Flash->SetCastShadow(false);
		Flash->SetHiddenInGame(true);
		Flash->SetupAttachment(Owner->GetRootComponent());
		Flash->RegisterComponent();
		if (BoltMesh)
		{
			Flash->SetStaticMesh(BoltMesh);
		}
		return Flash;
	};
	FlashLeft = MakeFlash(TEXT("PillboxFlashL"));
	FlashRight = MakeFlash(TEXT("PillboxFlashR"));
	BindSources();

	// Which of the gun's own assets resolve here (once per process; a missing one falls back or stays silent)
	static bool bAssetsLogged = false;
	if (!bAssetsLogged)
	{
		bAssetsLogged = true;
		FString Found;
		FString Missing;
		auto Note = [&Found, &Missing](const TCHAR* Name, const TCHAR* Folder)
		{
			FString& Into = TTMVitalsFx::FindAsset(Name, Folder) ? Found : Missing;
			Into += Into.IsEmpty() ? FString(Name) : FString::Printf(TEXT(" %s"), Name);
		};
		for (const TCHAR* Name : { TEXT("SFX_PillboxZap_L"), TEXT("SFX_PillboxZap_R"), TEXT("SFX_PillboxDryClick"), TEXT("SFX_PillboxDing"),
			TEXT("SFX_PillboxHiss"), TEXT("SFX_PillboxChip"), TEXT("SFX_PillboxBust"), TEXT("SFX_PillboxSave") })
		{
			Note(Name, TTMPillboxFeedbackLocal::PillboxFeedbackSfxFolder);
		}
		for (const TCHAR* Name : { TEXT("NS_PillboxMuzzle"), TEXT("NS_PillboxSpark"), TEXT("NS_PillboxSteam") })
		{
			Note(Name, TTMPillboxFeedbackLocal::PillboxFeedbackFxFolder);
		}
		UE_LOG(LogPillbox, Log, TEXT("[Pillbox] Gun feedback assets: found %s; missing %s; muzzle flash mesh %s."), Found.IsEmpty() ? TEXT("none") : *Found,
			Missing.IsEmpty() ? TEXT("none") : *Missing, BoltMesh ? TEXT("SM_Pillbox_Bolt") : TEXT("MISSING"));
	}
}

void UPillboxGunFeedbackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPillboxGunComponent* Gun = BoundGun.Get())
	{
		Gun->OnShotFired.RemoveDynamic(this, &UPillboxGunFeedbackComponent::HandleShotFired);
		Gun->OnPredictedSpark.RemoveDynamic(this, &UPillboxGunFeedbackComponent::HandlePredictedSpark);
		Gun->OnOverheat.RemoveDynamic(this, &UPillboxGunFeedbackComponent::HandleOverheat);
	}
	if (UAsteroidFieldComponent* Field = BoundField.Get())
	{
		Field->OnRockBusted.RemoveDynamic(this, &UPillboxGunFeedbackComponent::HandleRockBusted);
		Field->OnRockChipped.RemoveDynamic(this, &UPillboxGunFeedbackComponent::HandleRockChipped);
	}
	BoundGun.Reset();
	BoundField.Reset();
	Super::EndPlay(EndPlayReason);
}

void UPillboxGunFeedbackComponent::BindSources()
{
	// The gun is the turret's own; the field is on the game state, which can arrive after the turret on a client
	const APillboxTurret* Turret = GetTurret();
	UPillboxGunComponent* Gun = Turret ? Turret->GetGun() : nullptr;
	if (Gun && BoundGun.Get() != Gun)
	{
		Gun->OnShotFired.AddUniqueDynamic(this, &UPillboxGunFeedbackComponent::HandleShotFired);
		Gun->OnPredictedSpark.AddUniqueDynamic(this, &UPillboxGunFeedbackComponent::HandlePredictedSpark);
		Gun->OnOverheat.AddUniqueDynamic(this, &UPillboxGunFeedbackComponent::HandleOverheat);
		BoundGun = Gun;
	}
	UAsteroidFieldComponent* Field = UAsteroidFieldComponent::Get(this);
	if (Field && BoundField.Get() != Field)
	{
		Field->OnRockBusted.AddUniqueDynamic(this, &UPillboxGunFeedbackComponent::HandleRockBusted);
		Field->OnRockChipped.AddUniqueDynamic(this, &UPillboxGunFeedbackComponent::HandleRockChipped);
		BoundField = Field;
	}
}

void UPillboxGunFeedbackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!BoundGun.IsValid() || !BoundField.IsValid())
	{
		BindSources();
	}
	const double Now = TTMPillboxFeedbackLocal::PillboxFeedbackNow(GetWorld());
	UpdateFlash(FlashLeft, false, FlashLeftUntil, Now);
	UpdateFlash(FlashRight, true, FlashRightUntil, Now);
}

void UPillboxGunFeedbackComponent::UpdateFlash(UStaticMeshComponent* Flash, bool bRight, double Until, double Now)
{
	if (!Flash)
	{
		return;
	}
	const bool bShow = Now < Until;
	if (bShow)
	{
		// On the muzzle as the barrel points now (it pitches and the bubble turns)
		const APillboxTurret* Turret = GetTurret();
		const UStaticMeshComponent* Barrel = Turret ? Turret->GetBarrel(bRight) : nullptr;
		if (Barrel)
		{
			const FTransform Muzzle = Barrel->DoesSocketExist(TTMPillboxFeedbackLocal::PillboxFeedbackMuzzleSocket)
				? Barrel->GetSocketTransform(TTMPillboxFeedbackLocal::PillboxFeedbackMuzzleSocket, RTS_World)
				: FTransform(Barrel->GetComponentQuat(), Turret->GetMuzzleWorld(bRight));
			Flash->SetWorldTransform(FTransform(Muzzle.GetRotation(), Muzzle.GetLocation(), FVector(MuzzleFlashScale)));
		}
	}
	Flash->SetHiddenInGame(!bShow);	// a no-op when unchanged
}

float UPillboxGunFeedbackComponent::GetSaveCueAlpha() const
{
	const double Age = TTMPillboxFeedbackLocal::PillboxFeedbackNow(GetWorld()) - SaveCueStart;
	if (Age < 0.0 || Age > SaveCueSeconds)
	{
		return 0.0f;
	}
	// Full for the first half, then fading
	return FMath::Clamp(static_cast<float>(2.0 * (1.0 - Age / SaveCueSeconds)), 0.0f, 1.0f);
}

bool UPillboxGunFeedbackComponent::PlaySoundNamed(std::initializer_list<const TCHAR*> Names, const FVector* At, float Volume)
{
	for (const TCHAR* Name : Names)
	{
		if (USoundBase* Sound = Cast<USoundBase>(TTMVitalsFx::FindAsset(Name, TTMPillboxFeedbackLocal::PillboxFeedbackSfxFolder)))
		{
			if (At)
			{
				UGameplayStatics::PlaySoundAtLocation(this, Sound, *At, Volume);
			}
			else
			{
				UGameplayStatics::PlaySound2D(this, Sound, Volume);
			}
			return true;
		}
	}
	return false;
}

bool UPillboxGunFeedbackComponent::SpawnFxAttached(std::initializer_list<const TCHAR*> Names, USceneComponent* Parent, FName Socket, float Scale)
{
	if (!Parent)
	{
		return false;
	}
	const FName UseSocket = (Socket != NAME_None && Parent->DoesSocketExist(Socket)) ? Socket : NAME_None;
	for (const TCHAR* Name : Names)
	{
		if (UNiagaraSystem* System = Cast<UNiagaraSystem>(TTMVitalsFx::FindAsset(Name, TTMPillboxFeedbackLocal::PillboxFeedbackFxFolder)))
		{
			if (UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Parent, UseSocket, FVector::ZeroVector,
				FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true))
			{
				Fx->SetRelativeScale3D(FVector(Scale));
			}
			return true;
		}
	}
	return false;
}

bool UPillboxGunFeedbackComponent::SpawnFxNamed(std::initializer_list<const TCHAR*> Names, const FTransform& Where)
{
	for (const TCHAR* Name : Names)
	{
		if (UNiagaraSystem* System = Cast<UNiagaraSystem>(TTMVitalsFx::FindAsset(Name, TTMPillboxFeedbackLocal::PillboxFeedbackFxFolder)))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Where.GetLocation(), Where.Rotator(), Where.GetScale3D());
			return true;
		}
	}
	return false;
}

void UPillboxGunFeedbackComponent::Bark(const FText& Line)
{
	if (UShipPASubsystem* PA = UShipPASubsystem::Get(this))
	{
		PA->Announce(BarkSpeaker, Line, nullptr, BarkSeconds);
		++Counts.Barks;
	}
}

void UPillboxGunFeedbackComponent::PlayDryClick()
{
	++Counts.DryClicks;
	const APillboxTurret* Turret = GetTurret();
	if (PlaySoundNamed({ TEXT("SFX_PillboxDryClick") }, nullptr))
	{
		return;
	}
	if (Turret)
	{
		Turret->PlayDryClick();
	}
}

void UPillboxGunFeedbackComponent::HandleShotFired(bool bRightBarrel)
{
	const APillboxTurret* Turret = GetTurret();
	if (!Turret)
	{
		return;
	}
	++Counts.Shots;
	const FVector Muzzle = Turret->GetMuzzleWorld(bRightBarrel);
	if (bRightBarrel)
	{
		PlaySoundNamed({ TEXT("SFX_PillboxZap_R"), TEXT("SFX_Zap") }, &Muzzle);
	}
	else
	{
		PlaySoundNamed({ TEXT("SFX_PillboxZap_L"), TEXT("SFX_Zap") }, &Muzzle);
	}
	UStaticMeshComponent* Barrel = const_cast<UStaticMeshComponent*>(Turret->GetBarrel(bRightBarrel));
	if (!SpawnFxAttached({ TEXT("NS_PillboxMuzzle") }, Barrel, TTMPillboxFeedbackLocal::PillboxFeedbackMuzzleSocket))
	{
		const double Until = TTMPillboxFeedbackLocal::PillboxFeedbackNow(GetWorld()) + MuzzleFlashSeconds;
		(bRightBarrel ? FlashRightUntil : FlashLeftUntil) = Until;
	}
	++Counts.Flashes;
}

void UPillboxGunFeedbackComponent::HandlePredictedSpark(int32 RockIndex, FVector WorldLocation)
{
	++Counts.Sparks;
	const APillboxTurret* Turret = GetTurret();
	const float DistanceM = Turret ? FVector::Dist(Turret->GetMuzzleWorld(false), WorldLocation) / 100.0f : 0.0f;
	const float Scale = FMath::Clamp(DistanceM / FMath::Max(SparkScalePerM, 1.0f), SparkScaleMin, FMath::Max(SparkScaleMin, SparkScaleMax));
	SpawnFxNamed({ TEXT("NS_PillboxSpark"), TEXT("NS_Sparks") }, FTransform(FQuat::Identity, WorldLocation, FVector(Scale)));
}

void UPillboxGunFeedbackComponent::HandleOverheat(bool bOverheated)
{
	if (bOverheated == bHot)
	{
		return;	// already shown this way here
	}
	bHot = bOverheated;
	if (!bOverheated)
	{
		return;
	}
	const APillboxTurret* Turret = GetTurret();
	if (!Turret)
	{
		return;
	}
	++Counts.Steams;
	const FVector VentLocation = Turret->GetSteamVentWorld().GetLocation();
	SpawnFxAttached({ TEXT("NS_PillboxSteam"), TEXT("NS_Steam") }, Turret->GetCollarMesh(), TTMPillboxFeedbackLocal::PillboxFeedbackSteamSocket);
	PlaySoundNamed({ TEXT("SFX_PillboxHiss"), TEXT("SFX_SteamHiss") }, &VentLocation);
	const FVector Dial = Turret->GetNeedleWorld();
	PlaySoundNamed({ TEXT("SFX_PillboxDing"), TEXT("SFX_FullDing") }, &Dial);
	Bark(OverheatBark);
}

void UPillboxGunFeedbackComponent::HandleRockBusted(const FAsteroidBustEvent& Bust)
{
	++Counts.Busts;
	PlaySoundNamed({ TEXT("SFX_PillboxBust") }, nullptr);
	if (Bust.bSave)
	{
		++Counts.Saves;
		SaveCueStart = TTMPillboxFeedbackLocal::PillboxFeedbackNow(GetWorld());
		PlaySoundNamed({ TEXT("SFX_PillboxSave") }, nullptr);
		Bark(SaveBark);
	}
	else if (Bust.RocksBusted == 1)
	{
		// The run's first bust (the event's totals: never for history a late joiner missed)
		Bark(FirstBustBark);
	}
}

void UPillboxGunFeedbackComponent::HandleRockChipped(const FAsteroidChipEvent& Chip)
{
	++Counts.Chips;
	PlaySoundNamed({ TEXT("SFX_PillboxChip") }, nullptr);
}

#undef LOCTEXT_NAMESPACE
