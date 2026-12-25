// Copyright Epic Games, Inc. All Rights Reserved.

#include "Company/CompanyDecorSocket.h"
#include "Company/CompanyComponent.h"
#include "EVA/EvaTypes.h"
#include "Vitals/VitalsFx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMDecorSocketLocal
{
	const TCHAR* const DecorCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FName DecorLavaLampId(TEXT("DECOR_LavaLamp"));
	const FName DecorBobbleheadId(TEXT("DECOR_Bobblehead"));
	constexpr int32 DecorBlobCount = 3;
	constexpr float DecorTickSeconds = 1.0f / 30.0f;

	/** The blobs (brief 3a): rise and sink between Z 14 and 34 cm, 6-9 s a cycle, squash 10 % at each end. */
	constexpr float DecorBlobLowCm = 14.0f;
	constexpr float DecorBlobHighCm = 34.0f;
	constexpr float DecorBlobMinPeriod = 6.0f;
	constexpr float DecorBlobMaxPeriod = 9.0f;
	constexpr float DecorBlobSquash = 0.1f;
	/** Kept just inside the glass: the centre at r(z) - 0.5 cm from the bottle's axis (pipeline-artist, 90a479c), with
	 *  r(z) = 4.0 at Z 12, 5.5 at Z 19, 3.5 at Z 34 (cm). */
	constexpr float DecorBlobProudCm = -0.5f;
	/** The blob's scale follows the bottle's width, between 0.8 (the narrow neck) and 1.0 (the widest, r 5.5). */
	constexpr float DecorBlobMinScale = 0.8f;
	constexpr float DecorBlobMaxScale = 1.0f;
	constexpr float DecorBottleWidestCm = 5.5f;

	/** The nod (brief 3b): +-20 deg, settling in 1.5 s, every 8 s at rest. */
	constexpr float DecorNodDeg = 20.0f;
	constexpr float DecorNodSeconds = 1.5f;
	constexpr float DecorNodEverySeconds = 8.0f;
	constexpr float DecorNodHz = 1.6f;

	float DecorBottleRadius(float Z)
	{
		if (Z <= 19.0f)
		{
			return FMath::GetMappedRangeValueClamped(FVector2f(12.0f, 19.0f), FVector2f(4.0f, 5.5f), Z);
		}
		return FMath::GetMappedRangeValueClamped(FVector2f(19.0f, 34.0f), FVector2f(5.5f, 3.5f), Z);
	}

	UStaticMeshComponent* DecorMakePart(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionProfileName(TEXT("NoCollision"));
		Part->SetCanEverAffectNavigation(false);
		Part->SetGenerateOverlapEvents(false);
		return Part;
	}
}

ACompanyDecorSocket::ACompanyDecorSocket()
{
	using namespace TTMDecorSocketLocal;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = DecorTickSeconds;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cube(DecorCubePath);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	BodyMesh = DecorMakePart(this, Root, TEXT("BodyMesh"), Cube.Get());
	HeadMesh = DecorMakePart(this, BodyMesh, TEXT("HeadMesh"), Cube.Get());
	for (int32 Index = 0; Index < DecorBlobCount; ++Index)
	{
		BlobMeshes.Add(DecorMakePart(this, BodyMesh, *FString::Printf(TEXT("Blob_%d"), Index), Cube.Get()));
	}
}

void ACompanyDecorSocket::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	const UWorld* World = GetWorld();
	if (World && !World->IsGameWorld())
	{
		SetShown(bPreviewInEditor);
	}
}

void ACompanyDecorSocket::ApplyArt()
{
	using namespace TTMDecorSocketLocal;

	const bool bLamp = ItemId == DecorLavaLampId;
	const bool bBobble = ItemId == DecorBobbleheadId;
	UStaticMesh* Body = bLamp ? TTMEva::LoadEvaArt(TEXT("SM_Decor_LavaLamp")) : bBobble ? TTMEva::LoadEvaArt(TEXT("SM_Decor_Bobblehead_Body")) : nullptr;
	if (Body)
	{
		BodyMesh->SetStaticMesh(Body);
		BodyMesh->SetRelativeTransform(FTransform::Identity);
	}
	else
	{
		// Stand-in block, the item's size (lamp 22 x 14 x 40 on the wall, bobblehead 8 x 8 x 10)
		BodyMesh->SetRelativeLocation(FVector(bLamp ? 7.0f : 0.0f, 0.0f, bLamp ? 20.0f : 5.0f));
		BodyMesh->SetRelativeScale3D(bLamp ? FVector(0.14f, 0.22f, 0.4f) : FVector(0.08f, 0.08f, 0.1f));
	}
	const bool bBodyArt = Body != nullptr;

	// The bobblehead's head on Head
	HeadMesh->SetVisibility(bBobble, false);
	if (bBobble)
	{
		if (UStaticMesh* Head = TTMEva::LoadEvaArt(TEXT("SM_Decor_Bobblehead_Head")))
		{
			HeadMesh->SetStaticMesh(Head);
			HeadMesh->SetRelativeScale3D(FVector::OneVector);
		}
		else
		{
			HeadMesh->SetRelativeScale3D(bBodyArt ? FVector(0.064f) : FVector(0.8f));
		}
		TTMEva::AttachEvaArt(HeadMesh, BodyMesh, TEXT("Head"), FTransform(FVector(0.0f, 0.0f, bBodyArt ? 7.2f : 60.0f)));
	}

	// The lava lamp's blobs on Blob_0..2
	UStaticMesh* BlobArt = bLamp ? TTMEva::LoadEvaArt(TEXT("SM_Decor_LavaBlob")) : nullptr;
	// Blobs only on the real lamp (the stand-in block has no bottle)
	bBlobsOnBody = bLamp && bBodyArt;
	BlobRest.SetNum(BlobMeshes.Num());
	BlobPeriod.SetNum(BlobMeshes.Num());
	BlobPhase.SetNum(BlobMeshes.Num());
	for (int32 Index = 0; Index < BlobMeshes.Num(); ++Index)
	{
		UStaticMeshComponent* Blob = BlobMeshes[Index];
		Blob->SetVisibility(bLamp && bBodyArt, false);
		if (!bLamp || !bBodyArt)
		{
			continue;
		}
		if (BlobArt)
		{
			Blob->SetStaticMesh(BlobArt);
		}
		const FName Socket(*FString::Printf(TEXT("Blob_%d"), Index));
		BlobRest[Index] = BodyMesh->DoesSocketExist(Socket) ? BodyMesh->GetSocketTransform(Socket, RTS_Component)
			: FTransform(FVector(7.2f, 0.0f, DecorBlobLowCm + 8.0f * Index));
		Blob->SetRelativeTransform(BlobRest[Index]);
		if (!BlobArt)
		{
			Blob->SetRelativeScale3D(FVector(0.03f));
		}
		// Each blob its own cycle (the same on every machine: from the index)
		BlobPeriod[Index] = FMath::Lerp(DecorBlobMinPeriod, DecorBlobMaxPeriod, Index / static_cast<float>(FMath::Max(1, DecorBlobCount - 1)));
		BlobPhase[Index] = Index * 2.1f;
	}
}

void ACompanyDecorSocket::BeginPlay()
{
	ApplyArt();
	if (!ClatterSound) { ClatterSound = TTMEva::LoadEvaSfx(TEXT("SFX_FitOutClatter")); }
	Super::BeginPlay();
	// Hidden until the company is read (the first read never puffs)
	SetShown(false);
}

void ACompanyDecorSocket::SetShown(bool bShow)
{
	bShown = bShow;
	BodyMesh->SetVisibility(bShow, false);
	const bool bBobble = ItemId == TTMDecorSocketLocal::DecorBobbleheadId;
	const bool bLamp = ItemId == TTMDecorSocketLocal::DecorLavaLampId;
	HeadMesh->SetVisibility(bShow && bBobble, false);
	for (UStaticMeshComponent* Blob : BlobMeshes)
	{
		Blob->SetVisibility(bShow && bLamp && bBlobsOnBody, false);
	}
}

void ACompanyDecorSocket::Tick(float DeltaSeconds)
{
	using namespace TTMDecorSocketLocal;

	Super::Tick(DeltaSeconds);
	const UCompanyComponent* Company = UCompanyComponent::Get(this);
	UWorld* World = GetWorld();
	if (!Company || !World || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bOwned = Company->GetNetState().Company.OwnedIds.Contains(ItemId);
	const double Now = World->GetTimeSeconds();
	if (!bSeeded || bOwned != bShown)
	{
		const bool bLive = bSeeded;
		bSeeded = true;
		SetShown(bOwned);
		if (bLive)
		{
			// The Fit-Out Crew: a puff and a clatter, on appearing and on going (a return)
			const FVector At = BodyMesh->Bounds.Origin;
			if (UNiagaraSystem* Puff = Cast<UNiagaraSystem>(TTMVitalsFx::FindAsset(TEXT("NS_FitOutPuff"), TEXT("/Game/Art/FirstPlayable/FX"))))
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Puff, At, GetActorRotation());
			}
			if (ClatterSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, ClatterSound, At);
			}
			if (bOwned)
			{
				NodStart = Now;
			}
		}
		NextNodTime = Now + DecorNodEverySeconds;
	}
	if (!bShown || TTMVitalsFx::IsReducedMotion())
	{
		return;
	}
	if (ItemId == DecorLavaLampId)
	{
		const float T = static_cast<float>(Now);
		for (int32 Index = 0; Index < BlobMeshes.Num() && Index < BlobRest.Num(); ++Index)
		{
			if (!BlobMeshes[Index]->IsVisible())
			{
				continue;
			}
			const float S = FMath::Sin(UE_TWO_PI * T / BlobPeriod[Index] + BlobPhase[Index]);
			const float Z = FMath::Lerp(DecorBlobLowCm, DecorBlobHighCm, 0.5f + 0.5f * S);
			// Out from the bottle's axis along the socket's own direction, on the surface at this height
			const FTransform& Rest = BlobRest[Index];
			FVector Out = Rest.GetUnitAxis(EAxis::X);
			Out.Z = 0.0f;
			Out = Out.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			const FVector Axis = Rest.GetLocation() - Out * (DecorBottleRadius(Rest.GetLocation().Z) + DecorBlobProudCm);
			FVector At = Axis + Out * (DecorBottleRadius(Z) + DecorBlobProudCm);
			At.Z = Z;
			const float Squash = DecorBlobSquash * FMath::Pow(FMath::Abs(S), 6.0f);
			BlobMeshes[Index]->SetRelativeLocation(At);
			const float Size = FMath::Clamp(DecorBottleRadius(Z) / DecorBottleWidestCm, DecorBlobMinScale, DecorBlobMaxScale);
			// The squash stays inside 0.8-1.0 too
			const float Wide = FMath::Clamp(Size * (1.0f + Squash * 0.5f), DecorBlobMinScale, DecorBlobMaxScale);
			const float Tall = FMath::Clamp(Size * (1.0f - Squash), DecorBlobMinScale, DecorBlobMaxScale);
			BlobMeshes[Index]->SetRelativeScale3D(Rest.GetScale3D() * FVector(Wide, Wide, Tall));
		}
	}
	else if (ItemId == DecorBobbleheadId)
	{
		if (Now >= NextNodTime)
		{
			NodStart = Now;
			NextNodTime = Now + DecorNodEverySeconds;
		}
		float Pitch = 0.0f;
		if (NodStart >= 0.0)
		{
			const float Age = static_cast<float>(Now - NodStart);
			if (Age < DecorNodSeconds)
			{
				Pitch = DecorNodDeg * FMath::Exp(-3.0f * Age / DecorNodSeconds) * FMath::Sin(UE_TWO_PI * DecorNodHz * Age);
			}
			else
			{
				NodStart = -1.0;
			}
		}
		HeadMesh->SetRelativeRotation(FRotator(Pitch, 0.0f, 0.0f));
	}
}
