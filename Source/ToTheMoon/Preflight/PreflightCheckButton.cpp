// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/PreflightCheckButton.h"
#include "Preflight/PreflightChecklistComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "PreflightCheckButton"

namespace TTMCheckButtonHelpers
{
	// Clients may run BeginPlay before the game state (and its checklist) arrives: retry the bind this often (s)
	constexpr float CheckButtonBindRetrySeconds = 0.25f;
}

APreflightCheckButton::APreflightCheckButton()
{
	// The cap sits on the base (as in the kit layout: 1.2 cm up) and sinks 1.5 cm while pressed
	MovingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.2f));
	MovingActiveOffset = FVector(0.0f, 0.0f, -1.5f);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	// Wall-mounted (+Z out of the wall, +X down): the label sits under the cap, just proud of the plate, facing out.
	// Ink on the cream walls (ArtStyle "Ink"; white was unreadable). Same values as BP_CheckButton.
	Label->SetRelativeLocation(FVector(13.0f, 0.0f, 1.0f));
	Label->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(6.0f);
	Label->SetTextRenderColor(FColor(32, 36, 44, 255));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APreflightCheckButton::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (Label)
	{
		Label->SetText(LabelOverride.IsEmpty() ? UPreflightChecklistComponent::GetItemLabel(Item) : LabelOverride);
	}
	if (MovingMesh && UnsignedCapMesh)
	{
		MovingMesh->SetStaticMesh(UnsignedCapMesh);
	}
}

void APreflightCheckButton::BeginPlay()
{
	Super::BeginPlay();

	if (Label)
	{
		Label->SetText(LabelOverride.IsEmpty() ? UPreflightChecklistComponent::GetItemLabel(Item) : LabelOverride);
	}

	TryBindChecklist();
}

void APreflightCheckButton::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BindRetryHandle);
	}

	if (UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this))
	{
		Checklist->OnChecklistChanged.RemoveDynamic(this, &APreflightCheckButton::HandleChecklistChanged);
	}

	Super::EndPlay(EndPlayReason);
}

void APreflightCheckButton::TryBindChecklist()
{
	if (bBound)
	{
		return;
	}

	UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	if (!Checklist)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(BindRetryHandle, this, &APreflightCheckButton::TryBindChecklist,
				TTMCheckButtonHelpers::CheckButtonBindRetrySeconds, false);
		}
		return;
	}

	Checklist->OnChecklistChanged.AddDynamic(this, &APreflightCheckButton::HandleChecklistChanged);
	bBound = true;
	RefreshSignedVisual();
}

void APreflightCheckButton::HandleChecklistChanged()
{
	RefreshSignedVisual();
}

bool APreflightCheckButton::IsSignedNow() const
{
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	const FPreflightItemState* Entry = Checklist ? Checklist->GetChecklist().Find(Item) : nullptr;
	return Entry && Entry->bSigned;
}

void APreflightCheckButton::RefreshSignedVisual()
{
	const bool bSigned = IsSignedNow();

	if (MovingMesh)
	{
		UStaticMesh* WantedMesh = bSigned ? SignedCapMesh.Get() : UnsignedCapMesh.Get();
		if (WantedMesh && MovingMesh->GetStaticMesh() != WantedMesh)
		{
			MovingMesh->SetStaticMesh(WantedMesh);
		}
	}

	// Clunk only for a change seen live, not for the state a late joiner finds
	if (AppliedSigned == 0 && bSigned && SignSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SignSound, GetActorLocation());
	}
	AppliedSigned = bSigned ? 1 : 0;
}

FText APreflightCheckButton::GetUsePrompt() const
{
	return FText::Format(LOCTEXT("Prompt", "Sign {0}"), LabelOverride.IsEmpty() ? UPreflightChecklistComponent::GetItemLabel(Item) : LabelOverride);
}

bool APreflightCheckButton::CanUse(const APlayerController* User) const
{
	// Prompt only while it can be signed (same rule as the server refusal, from replicated state)
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	return Checklist && Checklist->GetSignRefusal(Item).IsEmpty();
}

bool APreflightCheckButton::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	if (!Checklist)
	{
		OutRefusal = LOCTEXT("NoChecklist", "[Checklist] No checklist (game state is not AToTheMoonGameState).");
		return false;
	}

	OutRefusal = Checklist->GetSignRefusal(Item);
	return OutRefusal.IsEmpty();
}

void APreflightCheckButton::OnUseCompleted(APlayerController* User)
{
	UPreflightChecklistComponent* Checklist = UPreflightChecklistComponent::Get(this);
	if (!Checklist)
	{
		return;
	}

	// Signs (or refuses: a second presser in the same frame finds it signed) and answers the presser either way
	FText Message;
	Checklist->SignItem(Item, User, Message);
	TellUser(User, Message);
}

#undef LOCTEXT_NAMESPACE
