// Copyright Epic Games, Inc. All Rights Reserved.

#include "Preflight/CartBay.h"
#include "Preflight/PreflightTypes.h"
#include "Preflight/ShipMotionBridge.h"
#include "Cargo/CargoCrateBridge.h"
#include "Cargo/CargoItemComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "CartBay"

namespace TTMCartBayHelpers
{
	/** The point the bay test uses: the cargo item's centre, else the root body's bounds centre. */
	FVector GetCartBayTestPoint(const AActor* Cart)
	{
		if (const UCargoItemComponent* Item = Cart ? Cart->FindComponentByClass<UCargoItemComponent>() : nullptr)
		{
			return Item->GetCargoCentre();
		}
		const UPrimitiveComponent* Body = Cart ? Cast<UPrimitiveComponent>(Cart->GetRootComponent()) : nullptr;
		return Body ? Body->Bounds.Origin : (Cart ? Cart->GetActorLocation() : FVector::ZeroVector);
	}
}

ACartBay::ACartBay()
{
	// Lever throw (placeholder angle; tune on the Blueprint to match SM_Ctrl_Lever_Handle)
	MovingActiveRotation = FRotator(-60.0f, 0.0f, 0.0f);

	BayBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BayBox"));
	BayBox->SetupAttachment(Root);
	BayBox->SetBoxExtent(FVector(70.0f, 50.0f, 60.0f));
	BayBox->SetRelativeLocation(FVector(100.0f, 0.0f, 60.0f));
	BayBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BayBox->SetGenerateOverlapEvents(false);
	BayBox->SetCanEverAffectNavigation(false);
	BayBox->SetHiddenInGame(true);
	BayBox->ShapeColor = FColor(255, 200, 40);
}

void ACartBay::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ACartBay, bClampOn);
	DOREPLIFETIME(ACartBay, bCartLocked);
}

AActor* ACartBay::GetCart() const
{
	if (Cart)
	{
		return Cart;
	}

	if (!CachedCart.IsValid() && !CartItemId.IsNone())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				const UCargoItemComponent* Item = It->FindComponentByClass<UCargoItemComponent>();
				if (Item && Item->ManifestId == CartItemId)
				{
					CachedCart = *It;
					break;
				}
			}
		}
	}
	return CachedCart.Get();
}

bool ACartBay::IsCartInBay() const
{
	const AActor* CartActor = GetCart();
	if (!CartActor || !BayBox)
	{
		return false;
	}

	const FVector Local = BayBox->GetComponentTransform().InverseTransformPosition(TTMCartBayHelpers::GetCartBayTestPoint(CartActor));
	const FVector Extent = BayBox->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FText ACartBay::GetUsePrompt() const
{
	return bClampOn ? LOCTEXT("PromptRelease", "Release cart clamp") : LOCTEXT("PromptClamp", "Clamp cart");
}

void ACartBay::OnUseCompleted(APlayerController* User)
{
	FText Message;
	SetClamp(!bClampOn, Message);
	UE_LOG(LogPreflight, Log, TEXT("Cart clamp %s by %s."), bClampOn ? TEXT("on") : TEXT("off"), *GetNameSafe(User ? User->PlayerState.Get() : nullptr));
	TellUser(User, Message);
}

void ACartBay::SetClamp(bool bOn, FText& OutMessage)
{
	if (!IsServer())
	{
		return;
	}

	AActor* CartActor = GetCart();

	if (!bOn)
	{
		if (bCartLocked && CartActor)
		{
			TTMShipMotionBridge::SetPropSecured(CartActor, false);
		}
		OutMessage = bCartLocked
			? LOCTEXT("ClampReleased", "[Ship] Cart clamp released: the cart is free to roll.")
			: LOCTEXT("ClampOpened", "[Ship] Cart clamp open.");
		bClampOn = false;
		bCartLocked = false;
	}
	else
	{
		bClampOn = true;
		bCartLocked = CartActor && IsCartInBay();
		if (bCartLocked)
		{
			// Out of anyone's hands where it stands, then locked
			TTMCargoCrateBridge::ResetCrate(CartActor, CartActor->GetActorTransform());
			TTMShipMotionBridge::SetPropSecured(CartActor, true);
			OutMessage = LOCTEXT("ClampLocked", "[Ship] Cart clamped in its bay.");
		}
		else
		{
			OutMessage = CartActor
				? LOCTEXT("ClampEmpty", "[Ship] The clamp closed on nothing: the cart isn't in its bay.")
				: LOCTEXT("ClampNoCart", "[Ship] The clamp closed on nothing: this ship has no cart.");
		}
	}

	RefreshMovingPart();
	ForceNetUpdate();
}

void ACartBay::OnRep_Clamp()
{
	RefreshMovingPart();
}

void ACartBay::ResetForNewMission()
{
	FText Ignored;
	SetClamp(false, Ignored);
	CachedCart.Reset();
}

bool ACartBay::GetPreflightTruth(EPreflightItem& OutItem, bool& bOutTrue) const
{
	OutItem = EPreflightItem::CartClamp;
	bOutTrue = bClampOn && bCartLocked && IsCartInBay();
	return true;
}

void ACartBay::DebugMakeTrue(TArray<FString>& OutLines)
{
	EPreflightItem Item;
	bool bTrue = false;
	if (GetPreflightTruth(Item, bTrue) && bTrue)
	{
		return;
	}

	AActor* CartActor = GetCart();
	if (!CartActor)
	{
		OutLines.Add(FString::Printf(TEXT("%s has no cart (set Cart, or give the cart's Cargo Item the id %s)."), *GetName(), *CartItemId.ToString()));
		return;
	}

	FText Ignored;
	SetClamp(false, Ignored);

	if (!IsCartInBay() && BayBox)
	{
		// Onto the bay floor, lined up with the bay (cart pivots are at the bottom centre like the crates)
		const FTransform& BayTransform = BayBox->GetComponentTransform();
		const FVector Floor = BayTransform.TransformPosition(FVector(0.0f, 0.0f, -BayBox->GetUnscaledBoxExtent().Z));
		const FRotator Yaw(0.0f, BayTransform.Rotator().Yaw, 0.0f);
		TTMCargoCrateBridge::ResetCrate(CartActor, FTransform(Yaw, Floor + FVector(0.0f, 0.0f, 2.0f)));
		OutLines.Add(TEXT("moved the cart into its bay."));
	}

	SetClamp(true, Ignored);
	OutLines.Add(bCartLocked ? TEXT("cart clamped.") : TEXT("cart clamp on, but the cart is still not in the bay (check the bay box)."));
}

#undef LOCTEXT_NAMESPACE
