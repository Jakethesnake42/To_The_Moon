// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/UpgradeFit.h"
#include "Company/Catalogue.h"
#include "Company/CompanyComponent.h"
#include "Company/CompanyTypes.h"
#include "EVA/EvaTypes.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Vitals/VitalsFx.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

namespace TTMUpgradeFitLocal
{
	/** The HUD's "Fitted: ..." line lasts this long (spec: 4 s). */
	constexpr double UpgradeFitLineSeconds = 4.0;
}

UUpgradeFitSubsystem* UUpgradeFitSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UUpgradeFitSubsystem>() : nullptr;
}

bool UUpgradeFitSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UUpgradeFitSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUpgradeFitSubsystem, STATGROUP_Tickables);
}

const TArray<FName>& UUpgradeFitSubsystem::GetWatchedIds()
{
	// Pillbox P1: the fourth id (APillboxTurret shows from IsFitted; the row stays InShop 0 until P3)
	static const TArray<FName> Ids = { TTMUpgrades::QuickRatchet(), TTMUpgrades::LongHose(), TTMUpgrades::PaddedSeats(), TTMUpgrades::Pillbox() };
	return Ids;
}

bool UUpgradeFitSubsystem::IsFitted(FName ItemId) const
{
	const bool* bFitted = Fitted.Find(ItemId);
	return bFitted && *bFitted;
}

void UUpgradeFitSubsystem::Tick(float DeltaTime)
{
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	UWorld* World = GetWorld();
	if (!Company || !World)
	{
		return;
	}
	// A client reads nothing until its first company update (slot 0 = not loaded yet)
	if (!bSeeded && Company->GetNetState().Slot == 0)
	{
		bool bAnyForced = false;
		for (const FName& Id : GetWatchedIds())
		{
			bool bForced = false;
			bAnyForced |= Company->GetForcedOwnership(Id, bForced);
		}
		if (!bAnyForced)
		{
			return;
		}
	}

	const bool bLive = bSeeded;
	for (const FName& Id : GetWatchedIds())
	{
		const bool bOwned = UCompanyComponent::IsOwned(this, Id);
		const bool* bWas = Fitted.Find(Id);
		if (bWas && *bWas == bOwned)
		{
			continue;
		}
		Fitted.Add(Id, bOwned);
		if (bLive && bOwned)
		{
			const FCatalogueRow* Row = TTMCatalogue::FindRow(Id);
			FitLine = FString::Printf(TEXT("Fitted: %s"), Row ? *Row->Name : *Id.ToString());
			FitLineTime = World->GetTimeSeconds();
		}
		UE_LOG(LogCompany, Log, TEXT("[Upgrade] %s %s (%s)."), *Id.ToString(), bOwned ? TEXT("fitted") : TEXT("removed"),
			bLive ? TEXT("live") : TEXT("first read"));
		OnFitChanged.Broadcast(Id, bOwned, bLive);
	}
	bSeeded = true;

	// Server: the strap count once at lift-off (economy-designer's set-down shares)
	if (World->GetNetMode() != NM_Client)
	{
		const bool bInFlight = ULaunchSequenceComponent::IsShipInFlight(this);
		if (bInFlight && !bLiftOffLogged)
		{
			bLiftOffLogged = true;
			UE_LOG(LogCompany, Log, TEXT("[Upgrade] Lift-off: %s (Quick-Ratchet %s)."), *DescribeStrapCounts(),
				UCompanyComponent::IsOwned(this, TTMUpgrades::QuickRatchet()) ? TEXT("owned") : TEXT("not owned"));
		}
		else if (!bInFlight)
		{
			bLiftOffLogged = false;
		}
	}
}

bool UUpgradeFitSubsystem::GetRecentFitLine(FString& OutLine) const
{
	const UWorld* World = GetWorld();
	if (!World || FitLineTime < 0.0 || World->GetTimeSeconds() - FitLineTime > TTMUpgradeFitLocal::UpgradeFitLineSeconds)
	{
		return false;
	}
	OutLine = FitLine;
	return true;
}

void UUpgradeFitSubsystem::PlayFitOutPuff(const UObject* WorldContextObject, const FVector& At, float Scale)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (UNiagaraSystem* Puff = Cast<UNiagaraSystem>(TTMVitalsFx::FindAsset(TEXT("NS_FitOutPuff"), TEXT("/Game/Art/FirstPlayable/FX"))))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(const_cast<UObject*>(WorldContextObject), Puff, At, FRotator::ZeroRotator, FVector(Scale));
	}
}

void UUpgradeFitSubsystem::PlayFitOutClatter(const UObject* WorldContextObject, const FVector& At)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (USoundBase* Clatter = TTMEva::LoadEvaSfx(TEXT("SFX_FitOutClatter")))
	{
		UGameplayStatics::PlaySoundAtLocation(const_cast<UObject*>(WorldContextObject), Clatter, At);
	}
}

int32 UUpgradeFitSubsystem::GetRippleIndex(const AActor* Actor, int32& OutCount)
{
	OutCount = 0;
	UWorld* World = Actor ? Actor->GetWorld() : nullptr;
	if (!World)
	{
		return 0;
	}
	TArray<const AActor*> Same;
	for (TActorIterator<AActor> It(World, Actor->GetClass()); It; ++It)
	{
		Same.Add(*It);
	}
	Same.Sort([](const AActor& A, const AActor& B)
	{
		const FVector LA = A.GetActorLocation();
		const FVector LB = B.GetActorLocation();
		if (!FMath::IsNearlyEqual(LA.X, LB.X, 1.0))
		{
			return LA.X < LB.X;
		}
		if (!FMath::IsNearlyEqual(LA.Y, LB.Y, 1.0))
		{
			return LA.Y < LB.Y;
		}
		return A.GetName() < B.GetName();
	});
	OutCount = Same.Num();
	return FMath::Max(0, Same.IndexOfByKey(Actor));
}

void UUpgradeFitSubsystem::NoteStrap(ETTMStrapKind Kind)
{
	++StrapCounts[static_cast<int32>(Kind)];
}

void UUpgradeFitSubsystem::ResetStrapCounts()
{
	StrapCounts[0] = StrapCounts[1] = StrapCounts[2] = 0;
}

FString UUpgradeFitSubsystem::DescribeStrapCounts() const
{
	return FString::Printf(TEXT("straps this run: %d self-latched, %d by hand before lift-off, %d by hand in flight"),
		StrapCounts[0], StrapCounts[1], StrapCounts[2]);
}

void UUpgradeFitSubsystem::GetDebugLines(TArray<FString>& OutLines) const
{
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	const FUpgradeTuning& Tuning = UCompanyComponent::GetUpgradeTuningFor(this);
	for (const FName& Id : GetWatchedIds())
	{
		bool bForced = false;
		const bool bHasForce = Company && Company->GetForcedOwnership(Id, bForced);
		const bool bInCompany = Company && Company->GetNetState().Company.OwnedIds.Contains(Id);
		OutLines.Add(FString::Printf(TEXT("  %s: %s (company %s%s), part %s"), *Id.ToString(),
			UCompanyComponent::IsOwned(this, Id) ? TEXT("OWNED") : TEXT("not owned"), bInCompany ? TEXT("owns it") : TEXT("doesn't"),
			bHasForce ? (bForced ? TEXT(", forced on") : TEXT(", forced off")) : TEXT(""), IsFitted(Id) ? TEXT("shown") : TEXT("hidden")));
	}
	OutLines.Add(FString::Printf(TEXT("  tuning: self-latch %s, hold x%.2f, hose %.0f cm, clamp every %d, seats x%.2f"),
		Tuning.bQuickRatchetSelfLatch ? TEXT("on") : TEXT("off"), Tuning.QuickRatchetHoldMultiplier, Tuning.LongHoseLengthCm,
		Tuning.LongHoseClampEvery, Tuning.PaddedSeatMoodLossMultiplier));
	OutLines.Add(FString::Printf(TEXT("  %s"), *DescribeStrapCounts()));
}

#if !UE_BUILD_SHIPPING
namespace TTMUpgradeFitLocal
{
	/** ttm.Upgrade.Force <Id> <on|off|auto>: in every game world of this process (PIE: the host's and the clients' alike, so
	 *  both draw the same part and hold bar; a standalone client only changes its own copy). */
	FAutoConsoleCommandWithWorldAndArgs GTTMUpgradeForceCmd(
		TEXT("ttm.Upgrade.Force"),
		TEXT("ttm.Upgrade.Force <Id> <on|off|auto>: overrides an upgrade's ownership in every game world of this process (not saved, not replicated). "
			"Ids: UPG_QuickRatchet, UPG_LongHose, UPG_PaddedSeats, UPG_Pillbox (or ratchet, hose, seats, pillbox)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* /*World*/)
		{
			if (Args.Num() < 2 || !GEngine)
			{
				UE_LOG(LogCompany, Display, TEXT("[Upgrade] Usage: ttm.Upgrade.Force <Id> <on|off|auto>"));
				return;
			}
			const FString Text = Args[0].ToLower();
			FName Id = TTMCatalogue::ResolveId(Args[0]);
			if (Text == TEXT("ratchet") || Text == TEXT("quickratchet")) { Id = TTMUpgrades::QuickRatchet(); }
			else if (Text == TEXT("hose") || Text == TEXT("longhose")) { Id = TTMUpgrades::LongHose(); }
			else if (Text == TEXT("seats") || Text == TEXT("paddedseats")) { Id = TTMUpgrades::PaddedSeats(); }
			else if (Text == TEXT("pillbox") || Text == TEXT("rockbuster")) { Id = TTMUpgrades::Pillbox(); }
			const FString Mode = Args[1].ToLower();
			const int32 State = (Mode == TEXT("on") || Mode == TEXT("1")) ? 1 : (Mode == TEXT("off") || Mode == TEXT("0")) ? 0 : -1;
			if (Id.IsNone() || (State < 0 && Mode != TEXT("auto")))
			{
				UE_LOG(LogCompany, Display, TEXT("[Upgrade] ttm.Upgrade.Force: unknown id \"%s\" or mode \"%s\" (on, off, auto)."), *Args[0], *Args[1]);
				return;
			}
			int32 Worlds = 0;
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* Each = Context.World();
				if (UCompanyComponent* Company = (Each && Each->IsGameWorld()) ? UCompanyComponent::Get(Each) : nullptr)
				{
					Company->SetForcedOwnership(Id, State);
					++Worlds;
				}
			}
			UE_LOG(LogCompany, Display, TEXT("[Upgrade] %s forced %s in %d world(s)."), *Id.ToString(), State < 0 ? TEXT("auto (the company decides)") : State ? TEXT("ON") : TEXT("OFF"), Worlds);
		}));

	FAutoConsoleCommandWithWorldAndArgs GTTMUpgradeStatusCmd(
		TEXT("ttm.Upgrade.Status"),
		TEXT("ttm.Upgrade.Status: the R3 upgrades as this world sees them (owned, forced, part shown), their tuning and this run's strap count."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& /*Args*/, UWorld* World)
		{
			const UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(World);
			if (!Fit)
			{
				UE_LOG(LogCompany, Display, TEXT("[Upgrade] No upgrade subsystem in this world."));
				return;
			}
			TArray<FString> Lines;
			Fit->GetDebugLines(Lines);
			UE_LOG(LogCompany, Display, TEXT("[Upgrade] Status (%s):"), World->GetNetMode() == NM_Client ? TEXT("client") : TEXT("server"));
			for (const FString& Line : Lines)
			{
				UE_LOG(LogCompany, Display, TEXT("%s"), *Line);
			}
		}));
}
#endif
