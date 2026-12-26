// Copyright Epic Games, Inc. All Rights Reserved.

// Switch-on S2 (Docs/SwitchOn_Plan.md section 5): the lounge attraction sounds and the padded seat's cushion, played on
// every machine from the passenger's replicated state (APassengerCharacter::PlayStateSounds calls UpdateShoreSounds).

#include "Passengers/PassengerCharacter.h"
#include "Passengers/PassengerSeat.h"
#include "Passengers/PassengerTypes.h"
#include "EVA/EvaTypes.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace TTMPaxShoreSoundsLocal
{
	/** The prop's socket is looked for on meshes this close to the passenger (cm). */
	constexpr float PaxShorePropSearchCm = 400.0f;
	/** No prop socket found: the sound plays this high above the passenger's centre (cm, about head height). */
	constexpr float PaxShoreFallbackAboveCm = 60.0f;
	/** The cushion pfff plays this high above the seat's origin (cm, the seat pan). */
	constexpr float PaxCushionAboveSeatCm = 45.0f;

	const FName PaxShoreSocketEyepiece(TEXT("Eyepiece"));
	const FName PaxShoreSocketButton(TEXT("Button"));
	const FName PaxShoreSocketFlash(TEXT("Flash"));

	/** The nearest static mesh near At that has Socket (the lounge prop the passenger is using), or null. */
	UStaticMeshComponent* PaxShoreFindPropSocket(const UWorld* World, const FVector& At, FName Socket)
	{
		if (!World)
		{
			return nullptr;
		}
		const double MaxSq = FMath::Square(static_cast<double>(PaxShorePropSearchCm));
		UStaticMeshComponent* Best = nullptr;
		double BestSq = MaxSq;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const AActor* Actor = *It;
			if (!Actor || Actor->IsA<APawn>() || FVector::DistSquared(Actor->GetActorLocation(), At) > MaxSq * 4.0)
			{
				continue;
			}
			TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
			for (UStaticMeshComponent* Mesh : Meshes)
			{
				if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->DoesSocketExist(Socket))
				{
					continue;
				}
				const double DistSq = FVector::DistSquared(Mesh->GetSocketLocation(Socket), At);
				if (DistSq < BestSq)
				{
					BestSq = DistSq;
					Best = Mesh;
				}
			}
		}
		return Best;
	}
}

void APassengerCharacter::SeedShoreSounds()
{
	// What is already so when this machine first sees the passenger is old news: no pfff, no coin, no flash
	ShownSoundSeat = NetState.Seat;
	ShownSoundAttraction = EPassengerAttractionType::None;
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// A telescope tick already running is a state, not an event: the late joiner hears it (quietly started, no coin)
	bShoreSoundsSeeding = true;
	UpdateShoreSounds();
	bShoreSoundsSeeding = false;
}

void APassengerCharacter::UpdateShoreSounds()
{
	using namespace TTMPaxShoreSoundsLocal;
	UWorld* World = GetWorld();
	if (!World || GetNetMode() == NM_DedicatedServer || (!HasActorBegunPlay() && !bShoreSoundsSeeding))
	{
		return;	// before BeginPlay: SeedShoreSounds records the state then
	}

	// The padded seat's pfff as they sit down (any seat change into a seat; Deluxe Padded Seats drawn on it)
	APassengerSeat* Seat = NetState.Seat;
	if (Seat != ShownSoundSeat.Get())
	{
		ShownSoundSeat = Seat;
		if (Seat && !NetState.bRemoved && Seat->IsCushionShown())
		{
			if (USoundBase* Pfff = TTMEva::LoadEvaSfx(TEXT("SFX_CushionSit")))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Pfff, Seat->GetActorLocation() + FVector(0.0f, 0.0f, PaxCushionAboveSeatCm));
			}
		}
	}

	// The attraction they just reached (the coin, the snack, the flash) and the telescope's clockwork while they look
	const EPassengerAttractionType At = (!NetState.bRemoved && NetState.ShoreState == EPassengerShoreState::AtAttraction)
		? NetState.AttractionType : EPassengerAttractionType::None;
	if (At == ShownSoundAttraction)
	{
		return;
	}
	ShownSoundAttraction = At;
	StopTelescopeTick();

	FName Socket = NAME_None;
	const TCHAR* OneShot = nullptr;
	switch (At)
	{
	case EPassengerAttractionType::Telescope:	Socket = PaxShoreSocketEyepiece; OneShot = TEXT("SFX_TelescopeCoin"); break;
	case EPassengerAttractionType::Vending:		Socket = PaxShoreSocketButton; OneShot = TEXT("SFX_VendingUse"); break;
	case EPassengerAttractionType::PhotoBooth:	Socket = PaxShoreSocketFlash; OneShot = TEXT("SFX_PhotoBooth"); break;
	default:									return;
	}
	UStaticMeshComponent* Prop = PaxShoreFindPropSocket(World, GetActorLocation(), Socket);
	const FVector Where = Prop ? Prop->GetSocketLocation(Socket) : GetActorLocation() + FVector(0.0f, 0.0f, PaxShoreFallbackAboveCm);
	if (!Prop)
	{
		UE_LOG(LogPassengers, Verbose, TEXT("[Shore] %s: no prop with a %s socket within %.0f cm: the sound plays at the passenger."),
			*NetState.DisplayName, *Socket.ToString(), PaxShorePropSearchCm);
	}
	if (!bShoreSoundsSeeding)
	{
		if (USoundBase* Sound = TTMEva::LoadEvaSfx(OneShot))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Where);
		}
	}
	if (At == EPassengerAttractionType::Telescope)
	{
		if (USoundBase* Tick = TTMEva::LoadEvaSfx(TEXT("SFX_TelescopeTick")))
		{
			// Not auto-destroyed: KeepTelescopeTickPlaying restarts a wave imported without Looping; StopTelescopeTick ends it
			USceneComponent* Parent = Prop ? static_cast<USceneComponent*>(Prop) : static_cast<USceneComponent*>(GetCapsuleComponent());
			TelescopeTickAudio = UGameplayStatics::SpawnSoundAttached(Tick, Parent, Prop ? Socket : NAME_None, FVector::ZeroVector,
				EAttachLocation::SnapToTarget, true, 1.0f, 1.0f, 0.0f, nullptr, nullptr, /*bAutoDestroy*/ false);
		}
	}
}

void APassengerCharacter::StopTelescopeTick()
{
	if (IsValid(TelescopeTickAudio))
	{
		TelescopeTickAudio->Stop();
		TelescopeTickAudio->DestroyComponent();
	}
	TelescopeTickAudio = nullptr;
}

void APassengerCharacter::KeepTelescopeTickPlaying()
{
	// The wave may have been imported without Looping: start it again where it was while they still look
	if (ShownSoundAttraction == EPassengerAttractionType::Telescope && IsValid(TelescopeTickAudio) && !TelescopeTickAudio->IsPlaying())
	{
		TelescopeTickAudio->Play();
	}
}
