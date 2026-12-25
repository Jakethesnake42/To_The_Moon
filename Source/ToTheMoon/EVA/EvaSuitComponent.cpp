// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaSuitComponent.h"
#include "EVA/EvaAirlock.h"
#include "EVA/EvaJobComponent.h"
#include "EVA/EvaPhysicsBridge.h"
#include "EVA/EvaSuitLocker.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/OutsideStateComponent.h"
#include "ToTheMoonPlayerController.h"
#include "ToTheMoonCharacter.h"
#include "Physics/GrabberComponent.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Misc/PackageName.h"
#include "CanvasItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

namespace TTMEvaSuitLocal
{
	const TCHAR* const EvaSuitHelmetMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* const EvaSuitBeaconMeshPath = TEXT("/Engine/BasicShapes/Cone.Cone");

	/** The wrist strip turns Hazard Red in the line's last 12 % (the reel dial's red end, Docs/Art/EVA_Brief.md). */
	constexpr float EvaSuitLineWarnFraction = 0.88f;

	/** F6e: the jets' red blink under the sputter level (s per on-off cycle). */
	constexpr double EvaSuitJetsBlinkSeconds = 0.5;

	/** F6e wrist strip section: "JETS 72%  |  HOLD", "JETS 22% LOW", "JETS: TETHER ONLY  |  PUFFS 4/6",
	 *  "JETS EMPTY  |  PUFFS 4/6". No jets to show: Puffs as before. Under the sputter level the strip blinks red. */
	FString EvaSuitJetsSection(const ACharacter* Character, const FString& Puffs, bool& bInOutDanger)
	{
		TTMEvaPhysicsBridge::FEvaJetReadout Jets;
		if (!TTMEvaPhysicsBridge::GetJets(Character, Jets) || !Jets.bHasJets)
		{
			return Puffs;
		}
		const FString AndPuffs = Puffs.IsEmpty() ? FString() : TEXT("  |  ") + Puffs;
		if (Jets.bCutOut)
		{
			// Short: on the life ring this follows "ADRIFT BEACON ..." and must fit 960 px
			return TEXT("JETS: TETHER ONLY") + AndPuffs;
		}
		if (Jets.bEmpty)
		{
			bInOutDanger = true;
			return TEXT("JETS EMPTY") + AndPuffs;
		}
		// Whole percent; gas left under 0.5 % shows "<1%", never a living 0
		const int32 Whole = FMath::RoundToInt(FMath::Clamp(Jets.Tank01, 0.0f, 1.0f) * 100.0f);
		FString Out = Whole == 0 && Jets.Tank01 > 0.0f ? FString(TEXT("JETS <1%")) : FString::Printf(TEXT("JETS %d%%"), Whole);
		if (Jets.bInfinite)
		{
			Out += TEXT(" INF");
		}
		else if (Jets.bSputter || Jets.bLow)
		{
			Out += TEXT(" LOW");
			if (Jets.bSputter)
			{
				const UWorld* World = Character->GetWorld();
				const double Now = World ? World->GetRealTimeSeconds() : 0.0;
				bInOutDanger |= FMath::Fmod(Now, EvaSuitJetsBlinkSeconds) < EvaSuitJetsBlinkSeconds * 0.5;
			}
		}
		if (Jets.bHold)
		{
			Out += TEXT("  |  HOLD");
		}
		return Out;
	}

	/** "Zib" for a crewmate (the player's name, else the actor's). */
	FString EvaSuitTowName(const ACharacter* Character)
	{
		const APlayerState* PS = Character ? Character->GetPlayerState() : nullptr;
		return PS ? PS->GetPlayerName() : GetNameSafe(Character);
	}

	/** F6c tow (physics-netcode's movement getters, replicated): who Character holds, and who holds Character. */
	void EvaSuitGetTow(const ACharacter* Character, FString& OutHolding, FString& OutTowedBy)
	{
		OutHolding.Reset();
		OutTowedBy.Reset();
		const UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
		if (!Move)
		{
			return;
		}
		if (Move->IsEvaTowing())
		{
			OutHolding = EvaSuitTowName(Move->GetEvaTowTarget());
		}
		if (Move->IsEvaTowed())
		{
			OutTowedBy = EvaSuitTowName(Move->GetEvaTowRescuer());
		}
	}

	/** The beacon art, if imported (looked up by name: never a hard reference). */
	UStaticMesh* EvaSuitLoadArt(const TSoftObjectPtr<UStaticMesh>& Asset)
	{
		const FSoftObjectPath& Path = Asset.ToSoftObjectPath();
		if (Path.IsNull() || !FPackageName::DoesPackageExist(Path.GetLongPackageName()))
		{
			return nullptr;
		}
		return Asset.LoadSynchronous();
	}

	/** The suit art's sockets (Art/FirstPlayable/README.md "EVA"). */
	const FName EvaSuitSocketBeacon(TEXT("Beacon"));
	const FName EvaSuitSocketLamp(TEXT("Lamp"));
	const FName EvaSuitSocketNumber(TEXT("Number"));
	const FName EvaSuitSocketNumberL(TEXT("Number_L"));
	const FName EvaSuitSocketNumberR(TEXT("Number_R"));

	/** T_UI_HelmetFrame, looked up at most every few seconds while it is missing (the HUD asks every frame). */
	TWeakObjectPtr<UTexture2D> EvaSuitHelmetFrameTexture;
	double EvaSuitHelmetFrameLastTry = -1000.0;

	UTexture2D* EvaSuitGetHelmetFrame(double RealNow)
	{
		if (UTexture2D* Texture = EvaSuitHelmetFrameTexture.Get())
		{
			return Texture;
		}
		if (RealNow - EvaSuitHelmetFrameLastTry < 5.0 && RealNow >= EvaSuitHelmetFrameLastTry)
		{
			return nullptr;
		}
		EvaSuitHelmetFrameLastTry = RealNow;
		EvaSuitHelmetFrameTexture = TTMEva::LoadEvaIcon(TEXT("T_UI_HelmetFrame"));
		return EvaSuitHelmetFrameTexture.Get();
	}
}

UEvaSuitComponent::UEvaSuitComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickInterval = 0.05f;
	SetIsReplicatedByDefault(true);

	BeaconOffMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/Meshes/SM_Suit_Beacon_Off.SM_Suit_Beacon_Off")));
	BeaconOnMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/Meshes/SM_Suit_Beacon_On.SM_Suit_Beacon_On")));
}

UEvaSuitComponent* UEvaSuitComponent::Get(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UEvaSuitComponent>() : nullptr;
}

void UEvaSuitComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvaSuitComponent, bSuited);
	DOREPLIFETIME(UEvaSuitComponent, SuitLocker);
	DOREPLIFETIME(UEvaSuitComponent, SuitNumber);
}

void UEvaSuitComponent::BeginPlay()
{
	Super::BeginPlay();
	// A late joiner sees suits already on (the replicated flag arrives with the pawn; no sound for the past)
	ApplySuited();
}

void UEvaSuitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A wearer who leaves (drop, quit, respawn) returns the suit to its locker (Docs/EVA_Plan.md "The suit")
	const AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority() && bSuited && SuitLocker)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s left wearing a suit: it goes back to %s."), *GetNameSafe(Owner), *SuitLocker->GetName());
		SuitLocker->ServerReturnSuit(this);
	}
	if (ChestLamp)
	{
		ChestLamp->DestroyComponent();
		ChestLamp = nullptr;
	}
	if (HelmetMesh)
	{
		HelmetMesh->DestroyComponent();
		HelmetMesh = nullptr;
	}
	if (BeaconMesh)
	{
		BeaconMesh->DestroyComponent();
		BeaconMesh = nullptr;
	}
	if (BeaconLight)
	{
		BeaconLight->DestroyComponent();
		BeaconLight = nullptr;
	}
	for (TObjectPtr<UStaticMeshComponent>* Part : { &BackpackMesh, &ChestBoxMesh, &BeltMesh, &ChestLampMesh, &BackNumberMesh, &EarNumberLMesh, &EarNumberRMesh })
	{
		if (*Part)
		{
			(*Part)->DestroyComponent();
			*Part = nullptr;
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UEvaSuitComponent::ServerSetSuited(bool bOn, AEvaSuitLocker* Locker, const TCHAR* Why)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || bOn == bSuited)
	{
		return;
	}
	if (bOn)
	{
		SuitLocker = Locker;
		bSuited = true;
		// The locker bay it came from is its number (a debug suit has none)
		SuitNumber = static_cast<uint8>(FMath::Clamp(Locker ? Locker->GetSuitNumberOf(this) : 0, 0, 255));
	}
	else
	{
		// A suit off inside never leaves its wearer clipped to a reel
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			if (TTMEvaPhysicsBridge::IsClipped(Character))
			{
				TTMEvaPhysicsBridge::Unclip(Character, TEXT("suit off"));
			}
		}
		if (SuitLocker)
		{
			SuitLocker->ServerReturnSuit(this);
		}
		SuitLocker = nullptr;
		bSuited = false;
		SuitNumber = 0;
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s suit %s (%s)."), *GetNameSafe(Owner), bSuited ? TEXT("ON") : TEXT("off"), Why);
	Owner->ForceNetUpdate();
	ApplySuited();
}

void UEvaSuitComponent::OnRep_Suited()
{
	ApplySuited();
}

void UEvaSuitComponent::OnRep_SuitNumber()
{
	ApplySuitNumber();
}

void UEvaSuitComponent::ApplySuitNumber()
{
	// Numbers 1 and 2 have art (the locker's two bays); any other shows none
	const int32 Number = bSuited ? SuitNumber : 0;
	UStaticMesh* Back = Number > 0 ? TTMEva::LoadEvaArt(*FString::Printf(TEXT("SM_Suit_Number_%d"), Number)) : nullptr;
	UStaticMesh* Ear = Number > 0 ? TTMEva::LoadEvaArt(*FString::Printf(TEXT("SM_Suit_EarNumber_%d"), Number)) : nullptr;
	auto Show = [](UStaticMeshComponent* Part, UStaticMesh* Mesh)
	{
		if (Part)
		{
			if (Part->GetStaticMesh() != Mesh)
			{
				Part->SetStaticMesh(Mesh);
			}
			Part->SetVisibility(Mesh != nullptr);
		}
	};
	Show(BackNumberMesh, Back);
	Show(EarNumberLMesh, Ear);
	Show(EarNumberRMesh, Ear);
}

void UEvaSuitComponent::AttachSuitPart(UStaticMeshComponent* Part, FName Socket, const FVector& FromFeet, const FRotator& SocketRotation) const
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Part || !Character)
	{
		return;
	}
	USkeletalMeshComponent* Body = Character->GetMesh();
	if (Body && !Socket.IsNone() && Body->DoesSocketExist(Socket))
	{
		Part->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, Socket);
		Part->SetRelativeTransform(FTransform(SocketRotation));
		return;
	}
	// No skeleton socket: the art's stand-in spot (from the feet, actor frame), on the body so it follows a crouch
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetUnscaledCapsuleHalfHeight() : 96.0f;
	const FTransform InCapsule(FRotator::ZeroRotator, FVector(FromFeet.X, FromFeet.Y, FromFeet.Z - HalfHeight));
	if (Body)
	{
		Part->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform);
		Part->SetRelativeTransform(InCapsule.GetRelativeTransform(Body->GetRelativeTransform()));
	}
	else
	{
		Part->AttachToComponent(Character->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Part->SetRelativeTransform(InCapsule);
	}
}

void UEvaSuitComponent::ApplySuited()
{
	const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(this);
	SuitedWalkMultiplier = FMath::Clamp(Tuning.SuitWalkSpeedMultiplier, 0.1f, 1.0f);

	const UWorld* World = GetWorld();
	const bool bVisible = World && World->GetNetMode() != NM_DedicatedServer;
	if (bVisible && bSuited)
	{
		EnsureVisuals();
	}
	if (ChestLamp)
	{
		ChestLamp->SetVisibility(bSuited);
		ChestLamp->SetLightColor(ChestLampColor);
	}
	if (HelmetMesh)
	{
		HelmetMesh->SetVisibility(bSuited);
	}
	if (BeaconMesh)
	{
		BeaconMesh->SetVisibility(bSuited);
	}
	// The beacon starts dark (Ink); the tick lights it while adrift
	if (BeaconLight)
	{
		BeaconLight->SetVisibility(false);
	}
	for (UStaticMeshComponent* Part : { BackpackMesh.Get(), ChestBoxMesh.Get(), BeltMesh.Get(), ChestLampMesh.Get() })
	{
		if (Part)
		{
			Part->SetVisibility(bSuited);
		}
	}
	ApplySuitNumber();
	if (BeaconMesh && BeaconOffArt)
	{
		BeaconMesh->SetStaticMesh(BeaconOffArt);
	}
	bBeaconShownOn = false;
	SetComponentTickEnabled(bSuited && bVisible);
	OnSuitChanged.Broadcast(this);
}

void UEvaSuitComponent::EnsureVisuals()
{
	using namespace TTMEvaSuitLocal;

	AActor* Owner = GetOwner();
	USceneComponent* AttachTo = Owner ? Owner->GetRootComponent() : nullptr;
	if (!AttachTo)
	{
		return;
	}
	if (!ChestLamp)
	{
		ChestLamp = NewObject<UPointLightComponent>(Owner, TEXT("EvaChestLamp"));
		ChestLamp->SetupAttachment(AttachTo);
		ChestLamp->SetRelativeLocation(ChestLampOffset);
		ChestLamp->SetIntensity(ChestLampIntensity);
		ChestLamp->SetAttenuationRadius(500.0f);
		ChestLamp->SetCastShadows(false);
		ChestLamp->SetLightColor(ChestLampColor);
		ChestLamp->RegisterComponent();
	}
	// A suit part on the body others see: no collision, no shadow, never in the wearer's own view
	auto MakePart = [Owner, AttachTo](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner, Name);
		Part->SetupAttachment(AttachTo);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetOwnerNoSee(true);
		Part->RegisterComponent();
		return Part;
	};
	// The F6a suit art, each part as soon as it is imported
	if (!HelmetMesh)
	{
		if (UStaticMesh* Helmet = TTMEva::LoadEvaArt(TEXT("SM_Suit_Helmet")))
		{
			HelmetMesh = MakePart(TEXT("EvaHelmet"), Helmet);
			AttachSuitPart(HelmetMesh, HelmetSocketName, HelmetFallback);
		}
	}
	if (!BackpackMesh)
	{
		if (UStaticMesh* Pack = TTMEva::LoadEvaArt(TEXT("SM_Suit_Backpack")))
		{
			BackpackMesh = MakePart(TEXT("EvaBackpack"), Pack);
			AttachSuitPart(BackpackMesh, BackpackSocketName, BackpackFallback, FRotator(0.0f, BackpackSocketYawDeg, 0.0f));
		}
	}
	if (!ChestBoxMesh)
	{
		if (UStaticMesh* Box = TTMEva::LoadEvaArt(TEXT("SM_Suit_ChestBox")))
		{
			ChestBoxMesh = MakePart(TEXT("EvaChestBox"), Box);
			AttachSuitPart(ChestBoxMesh, ChestSocketName, ChestFallback);
		}
	}
	if (!BeltMesh)
	{
		if (UStaticMesh* Belt = TTMEva::LoadEvaArt(TEXT("SM_Suit_Belt")))
		{
			BeltMesh = MakePart(TEXT("EvaBelt"), Belt);
			AttachSuitPart(BeltMesh, BeltSocketName, BeltFallback);
		}
	}
	// The chest lamp is steady whenever suited: the lit lens only
	if (!ChestLampMesh && ChestBoxMesh)
	{
		if (UStaticMesh* Lamp = TTMEva::LoadEvaArt(TEXT("SM_Suit_ChestLamp_On")))
		{
			ChestLampMesh = MakePart(TEXT("EvaChestLampLens"), Lamp);
			TTMEva::AttachEvaArt(ChestLampMesh, ChestBoxMesh, EvaSuitSocketLamp);
		}
	}
	// The bay numbers (meshes set by ApplySuitNumber)
	if (!BackNumberMesh && BackpackMesh && BackpackMesh->DoesSocketExist(EvaSuitSocketNumber))
	{
		BackNumberMesh = MakePart(TEXT("EvaBackNumber"), nullptr);
		TTMEva::AttachEvaArt(BackNumberMesh, BackpackMesh, EvaSuitSocketNumber);
	}
	if (!EarNumberLMesh && HelmetMesh && HelmetMesh->DoesSocketExist(EvaSuitSocketNumberL))
	{
		EarNumberLMesh = MakePart(TEXT("EvaEarNumberL"), nullptr);
		TTMEva::AttachEvaArt(EarNumberLMesh, HelmetMesh, EvaSuitSocketNumberL);
	}
	if (!EarNumberRMesh && HelmetMesh && HelmetMesh->DoesSocketExist(EvaSuitSocketNumberR))
	{
		EarNumberRMesh = MakePart(TEXT("EvaEarNumberR"), nullptr);
		TTMEva::AttachEvaArt(EarNumberRMesh, HelmetMesh, EvaSuitSocketNumberR);
	}

	if (!HelmetMesh)
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, EvaSuitHelmetMeshPath);
		if (Sphere)
		{
			HelmetMesh = NewObject<UStaticMeshComponent>(Owner, TEXT("EvaHelmetPlaceholder"));
			HelmetMesh->SetupAttachment(AttachTo);
			HelmetMesh->SetStaticMesh(Sphere);
			// The basic sphere is 100 cm across: a 40 cm bubble around the head
			HelmetMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 70.0f));
			HelmetMesh->SetRelativeScale3D(FVector(0.4f));
			HelmetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			HelmetMesh->SetCanEverAffectNavigation(false);
			HelmetMesh->SetCastShadow(false);
			// The wearer sees the frame on the HUD, never the inside of the bubble
			HelmetMesh->SetOwnerNoSee(true);
			HelmetMesh->RegisterComponent();
		}
	}
	if (!BeaconMesh)
	{
		// The backpack beacon: the art's Off/On lenses if imported, else a small cone (the triangle, pointing up)
		BeaconOffArt = EvaSuitLoadArt(BeaconOffMeshAsset);
		BeaconOnArt = EvaSuitLoadArt(BeaconOnMeshAsset);
		UStaticMesh* Mesh = BeaconOffArt ? BeaconOffArt.Get() : LoadObject<UStaticMesh>(nullptr, EvaSuitBeaconMeshPath);
		if (Mesh)
		{
			BeaconMesh = NewObject<UStaticMeshComponent>(Owner, TEXT("EvaBeacon"));
			BeaconMesh->SetupAttachment(AttachTo);
			BeaconMesh->SetStaticMesh(Mesh);
			BeaconMesh->SetRelativeLocation(BeaconOffset);
			// The basic cone is 100 cm: a 7 cm triangle
			BeaconMesh->SetRelativeScale3D(BeaconOffArt ? FVector::OneVector : FVector(0.07f));
			BeaconMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			BeaconMesh->SetCanEverAffectNavigation(false);
			BeaconMesh->SetCastShadow(false);
			BeaconMesh->SetOwnerNoSee(true);
			BeaconMesh->RegisterComponent();
			// On the backpack's saddle once both are imported
			if (BeaconOffArt && BackpackMesh)
			{
				TTMEva::AttachEvaArt(BeaconMesh, BackpackMesh, EvaSuitSocketBeacon, FTransform(FVector(-17.0f, 0.0f, 25.0f)));
			}
		}
	}
	if (!BeaconLight)
	{
		BeaconLight = NewObject<UPointLightComponent>(Owner, TEXT("EvaBeaconLight"));
		BeaconLight->SetupAttachment(AttachTo);
		BeaconLight->SetRelativeLocation(BeaconOffset + FVector(0.0f, 0.0f, 6.0f));
		BeaconLight->SetIntensity(BeaconIntensity);
		BeaconLight->SetAttenuationRadius(300.0f);
		BeaconLight->SetCastShadows(false);
		BeaconLight->SetLightColor(BeaconColor);
		BeaconLight->SetVisibility(false);
		BeaconLight->RegisterComponent();
		if (BackpackMesh)
		{
			TTMEva::AttachEvaArt(BeaconLight, BackpackMesh, EvaSuitSocketBeacon, FTransform(FVector(-17.0f, 0.0f, 25.0f)));
			BeaconLight->SetRelativeLocation(BeaconLight->GetRelativeLocation() + FVector(0.0f, 0.0f, 6.0f));
		}
	}
	// The chest light shines from the lens once the chest box is on
	if (ChestLamp && ChestBoxMesh && ChestLamp->GetAttachParent() != ChestBoxMesh)
	{
		TTMEva::AttachEvaArt(ChestLamp, ChestBoxMesh, EvaSuitSocketLamp);
		ChestLamp->SetRelativeLocation(FVector(6.0f, 0.0f, 0.0f));
	}
}

void UEvaSuitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bSuited)
	{
		return;
	}
	// The chest lamp stays steady. The red beacon blinks only while adrift (outside, not clipped), in step with the
	// console's ADRIFT lamp (same clock, same tuning)
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const bool bAdrift = Character && TTMEvaPhysicsBridge::IsOutside(Character) && !TTMEvaPhysicsBridge::IsClipped(Character);
	const UWorld* World = GetWorld();
	const bool bBeaconOn = bAdrift && World && TTMEva::IsAdriftBlinkOn(World->GetTimeSeconds(), AEvaAirlock::GetTuningFor(this));
	if (bBeaconOn != bBeaconShownOn)
	{
		bBeaconShownOn = bBeaconOn;
		if (BeaconLight)
		{
			BeaconLight->SetVisibility(bBeaconOn);
		}
		if (BeaconMesh && BeaconOffArt && BeaconOnArt)
		{
			BeaconMesh->SetStaticMesh(bBeaconOn ? BeaconOnArt.Get() : BeaconOffArt.Get());
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// HUD

void UEvaSuitComponent::AppendLetGoHint(const APawn* Pawn, FString& InOutLine)
{
	const AToTheMoonCharacter* Character = Cast<AToTheMoonCharacter>(Pawn);
	const UGrabberComponent* Grabber = Character ? Character->GetGrabber() : nullptr;
	if (!Grabber || !Grabber->IsHolding())
	{
		return;
	}
	// Charging (the Throw key held): a 5-cell meter, "THROW ###--"; empty while it is still a tap (a gentle let-go)
	const float Charge = Character->GetThrowCharge01();
	if (Charge >= 0.0f)
	{
		constexpr int32 EvaSuitThrowCells = 5;
		const int32 Filled = FMath::Clamp(FMath::CeilToInt(Charge * EvaSuitThrowCells), 0, EvaSuitThrowCells);
		InOutLine += TEXT("  |  THROW ") + FString::ChrN(Filled, TEXT('#')) + FString::ChrN(EvaSuitThrowCells - Filled, TEXT('-'));
		return;
	}
	InOutLine += FString::Printf(TEXT("  |  [%s] let go / hold to throw"), *Character->GetThrowKeyLabel().ToString());
}

bool UEvaSuitComponent::BuildWristStrip(const APawn* Pawn, FString& OutLine, bool& bOutDanger)
{
	using namespace TTMEvaSuitLocal;

	bOutDanger = false;
	const UEvaSuitComponent* Suit = Get(Pawn);
	const ACharacter* Character = Cast<ACharacter>(Pawn);
	if (!Suit || !Character)
	{
		return false;
	}
	const bool bOutside = TTMEvaPhysicsBridge::IsOutside(Character);
	if (!Suit->IsSuited() && !bOutside)
	{
		return false;
	}
	const bool bClipped = TTMEvaPhysicsBridge::IsClipped(Character);

	// Holding Use on a D-ring: "UNCLIPPING... 60%" (or CLIPPING) replaces the TETHER section (Docs/Art/EVA_Brief.md).
	// F6c: your own D-ring (Use on yourself, outside) too
	const AToTheMoonPlayerController* PC = Cast<AToTheMoonPlayerController>(Pawn->GetController());
	const float UseProgress = PC ? PC->GetLocalUseProgress() : -1.0f;
	if (UseProgress >= 0.0f && (Cast<AEvaTetherClipPoint>(PC->GetUseFocusActor()) || PC->GetUseFocusActor() == Pawn))
	{
		OutLine = FString::Printf(TEXT("%s %d%%"), bClipped ? TEXT("UNCLIPPING...") : TEXT("CLIPPING..."),
			FMath::RoundToInt(FMath::Clamp(UseProgress, 0.0f, 1.0f) * 100.0f));
		bOutDanger = bClipped;
		return true;
	}

	int32 PuffsLeft = 0;
	int32 PuffsMax = 0;
	const bool bHavePuffs = TTMEvaPhysicsBridge::GetPuffs(Character, PuffsLeft, PuffsMax);
	const FString Puffs = bHavePuffs ? FString::Printf(TEXT("PUFFS %d/%d"), PuffsLeft, PuffsMax) : FString();

	// F6c tow: "HOLDING Kit" on the rescuer, "TOWED BY Zib: hang on" on the one being towed
	FString TowHolding;
	FString TowedBy;
	EvaSuitGetTow(Character, TowHolding, TowedBy);

	if (bClipped)
	{
		float LineOut = 0.0f;
		float Max = 0.0f;
		if (TTMEvaPhysicsBridge::GetTether(Character, LineOut, Max) && Max > 0.0f)
		{
			OutLine = FString::Printf(TEXT("TETHER %.0f/%.0f m"), LineOut / 100.0f, Max / 100.0f);
			bOutDanger = LineOut >= Max * EvaSuitLineWarnFraction;
		}
		else
		{
			OutLine = TEXT("TETHER clipped");
		}
		// F6e: the jets' tank and HOLD replace PUFFS while the jets work
		const FString JetsOrPuffs = bOutside ? EvaSuitJetsSection(Character, Puffs, bOutDanger) : FString();
		if (!JetsOrPuffs.IsEmpty())
		{
			OutLine += TEXT("  |  ") + JetsOrPuffs;
		}
		bool bLocked = false;
		if (TTMEvaPhysicsBridge::GetReelLocked(TTMEvaPhysicsBridge::GetClippedReel(Character), bLocked) && bLocked)
		{
			OutLine += TEXT("  |  LOCKED");
		}
		if (TTMEvaPhysicsBridge::IsBraced(Character))
		{
			OutLine += TEXT("  |  BRACED");
		}
		if (!TowHolding.IsEmpty())
		{
			OutLine += TEXT("  |  HOLDING ") + TowHolding;
		}
		if (!TowedBy.IsEmpty())
		{
			OutLine += FString::Printf(TEXT("  |  TOWED BY %s: hang on"), *TowedBy);
		}
		if (TTMEvaPhysicsBridge::IsArrivalReeling(Character))
		{
			OutLine += TEXT("  |  REELING YOU IN");
		}
		else if (TTMEvaPhysicsBridge::IsLineJammed(Character))
		{
			OutLine += TEXT("  |  LINE JAMMED");
		}
		// F6b: the job in reach ("DENT 2/5", "RIVET 1/4", "PRY 40%")
		const FString JobText = bOutside ? UEvaJobComponent::BuildWristJobText(Pawn) : FString();
		if (!JobText.IsEmpty())
		{
			OutLine += TEXT("  |  ") + JobText;
		}
		// Something in your hands outside: Grab grips a rail and keeps it, so say which key lets go (once per line; the
		// THROW meter while the key is held)
		const AToTheMoonCharacter* TTMCharacter = Cast<AToTheMoonCharacter>(Pawn);
		if (bOutside && (!JobText.Contains(TEXT("[")) || (TTMCharacter && TTMCharacter->GetThrowCharge01() >= 0.0f)))
		{
			AppendLetGoHint(Pawn, OutLine);
		}
		return true;
	}
	if (bOutside)
	{
		// F6c: the suit beacon ("ADRIFT  BEACON 0:41"), stopped on a rail, then the tug
		const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(Pawn);
		const FString Beacon = Outside ? Outside->BuildBeaconShortText() : FString();
		// Towed by a crewmate: "TOWED BY Zib: hang on" replaces the advice; the beacon stays unless it is stopped (on a rail)
		const FString TowedText = TowedBy.IsEmpty() ? FString() : FString::Printf(TEXT("TOWED BY %s: hang on"), *TowedBy);
		if (Outside && Outside->IsTugCalled())
		{
			OutLine = TowedText.IsEmpty() ? FString::Printf(TEXT("ADRIFT  %s: the Recovery Tug is coming, hold still"), *Beacon)
				: FString::Printf(TEXT("ADRIFT  %s  %s"), *Beacon, *TowedText);
		}
		else if (Outside && Outside->GetNetState().bOnHull)
		{
			OutLine = TowedText.IsEmpty() ? FString(TEXT("ADRIFT  ON HULL: beacon stopped, get to the hatch D-ring"))
				: TEXT("ADRIFT  ") + TowedText;
		}
		else if (!TowedText.IsEmpty())
		{
			OutLine = Beacon.IsEmpty() ? TEXT("ADRIFT  ") + TowedText : FString::Printf(TEXT("ADRIFT  %s  %s"), *Beacon, *TowedText);
		}
		else
		{
			// Short (11 fewer than "grab a rail or call for a crank"): with the jets and puffs after it, it must fit 960 px
			OutLine = Beacon.IsEmpty() ? FString(TEXT("ADRIFT: rail or call a crank"))
				: FString::Printf(TEXT("ADRIFT  %s: rail or call a crank"), *Beacon);
		}
		if (!TowHolding.IsEmpty())
		{
			OutLine += TEXT("  |  HOLDING ") + TowHolding;
		}
		// F6e: unclipped, the jets cut out ("JETS: TETHER ONLY  |  PUFFS 4/6")
		bool bJetsDanger = false;
		const FString JetsOrPuffs = EvaSuitJetsSection(Character, Puffs, bJetsDanger);
		if (!JetsOrPuffs.IsEmpty())
		{
			OutLine += TEXT("  |  ") + JetsOrPuffs;
		}
		AppendLetGoHint(Pawn, OutLine);
		bOutDanger = true;
		return true;
	}
	// Ship layout L2: the D-rings are on the rear door's jambs
	const AEvaAirlock* Airlock = AEvaAirlock::Get(Pawn);
	OutLine = Airlock && Airlock->GetOuterDoor() ? TEXT("SUIT ON  |  clip on at a D-ring by the rear door") : TEXT("SUIT ON  |  clip on at the D-ring by the hatch");
	if (!TowHolding.IsEmpty())
	{
		OutLine += TEXT("  |  HOLDING ") + TowHolding;
	}
	return true;
}

void UEvaSuitComponent::DrawHelmetFrame(UCanvas* Canvas, const APawn* Pawn)
{
	using namespace TTMEvaSuitLocal;

	const UEvaSuitComponent* Suit = Get(Pawn);
	if (!Canvas || !Canvas->Canvas || !Suit || !Suit->IsSuited())
	{
		return;
	}

	// The art: T_UI_HelmetFrame stretched over the whole view (its middle is empty: the glass edge, the neck ring and two
	// glints; Docs/Art/EVA_Brief.md "Helmet view v3")
	const UWorld* World = Pawn->GetWorld();
	if (UTexture2D* Frame = EvaSuitGetHelmetFrame(World ? World->GetRealTimeSeconds() : 0.0))
	{
		if (Frame->GetResource())
		{
			FCanvasTileItem Item(FVector2D::ZeroVector, Frame->GetResource(), FVector2D(Canvas->ClipX, Canvas->ClipY), FLinearColor::White);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
			return;
		}
	}

	// Until it is imported: the drawn frame (edge darkness only)
	const FEvaAirlockTuning Tuning = AEvaAirlock::GetTuningFor(Pawn);
	const float Strength = FMath::Clamp(Tuning.HelmetVignetteStrength, 0.0f, 1.0f);
	const float Width = FMath::Clamp(Tuning.HelmetVignetteWidth, 0.0f, 0.4f);
	if (Strength <= 0.0f || Width <= 0.0f)
	{
		return;
	}
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Band = FMath::Min(W, H) * Width;

	// Edge darkness: a few nested bands, darker toward the rim (a cheap gradient, Canvas tiles only)
	constexpr int32 Steps = 4;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const float Inset = Band * Step / Steps;
		const float Thick = Band / Steps;
		const float Alpha = Strength * (1.0f - static_cast<float>(Step) / Steps);
		const FLinearColor Shade(0.02f, 0.02f, 0.03f, Alpha);
		auto Tile = [Canvas, &Shade](float X, float Y, float TW, float TH)
		{
			FCanvasTileItem Item(FVector2D(X, Y), FVector2D(TW, TH), Shade);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
		};
		Tile(Inset, Inset, W - 2.0f * Inset, Thick);					// top
		Tile(Inset, H - Inset - Thick, W - 2.0f * Inset, Thick);		// bottom
		Tile(Inset, Inset + Thick, Thick, H - 2.0f * (Inset + Thick));	// left
		Tile(W - Inset - Thick, Inset + Thick, Thick, H - 2.0f * (Inset + Thick));	// right
	}
}
