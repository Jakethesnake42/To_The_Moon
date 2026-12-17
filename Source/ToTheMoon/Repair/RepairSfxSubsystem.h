// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RepairSfxSubsystem.generated.h"

class UAudioComponent;
class USceneComponent;
class USoundBase;

/**
 *  F5 sounds (Art/Audio/README.md): every F5 sound is looked up by name, "/Game/Audio/SFX/SFX_<Name>" (/Game/Audio is in
 *  DirectoriesToAlwaysCook), like the F4 slots: preloaded when the world begins play, and a sound that is not imported yet
 *  is skipped quietly and looked for again at most every 10 s (no load warning, no hitch on every play).
 *  Local and cosmetic: whatever decides a sound (a replicated change seen on every machine, or a server event sent by
 *  UShipRepairComponent's unreliable multicast) calls it on each machine. Nothing here replicates. Dedicated servers
 *  play nothing.
 */
UCLASS()
class TOTHEMOON_API URepairSfxSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** The world's repair sounds (game and PIE worlds only), or null. */
	static URepairSfxSubsystem* Get(const UObject* WorldContextObject);

	/** SFX_<Name> if imported (loaded once and kept), else null. Null on a dedicated server. */
	USoundBase* Find(FName Name);

	/** One-shot SFX_<Name> at At (VolumeMultiplier scales the wave's own volume). */
	static void PlayAt(const UObject* WorldContextObject, FName Name, const FVector& At, float VolumeMultiplier = 1.0f);

	/** One-shot of a random variant SFX_<Stem>_01 .. SFX_<Stem>_<Variants> at At (missing variants are skipped). */
	static void PlayVariantAt(const UObject* WorldContextObject, const TCHAR* Stem, int32 Variants, const FVector& At, float VolumeMultiplier = 1.0f);

	/**
	 *  Starts or stops a looping SFX_<Name> kept in Slot (the wave must have Looping ticked): created on first use,
	 *  attached to Parent at Socket (or at RelativeLocation from Parent when the socket is missing). bOn false stops it
	 *  (a 0.15 s fade). A missing sound does nothing. VolumeMultiplier is applied every call (fire size, pressure).
	 */
	static UAudioComponent* SetLoop(TObjectPtr<UAudioComponent>& Slot, USceneComponent* Parent, FName Socket, const FVector& RelativeLocation,
		FName Name, bool bOn, float VolumeMultiplier = 1.0f);

	/** As SetLoop, at a world location (moved there every call; attached to Parent so it rides with the ship). */
	static UAudioComponent* SetLoopAt(TObjectPtr<UAudioComponent>& Slot, USceneComponent* Parent, const FVector& WorldLocation,
		FName Name, bool bOn, float VolumeMultiplier = 1.0f);

	/** Every F5 sound name the code plays (preloaded; the asset list in the F5 report). */
	static const TArray<FName>& GetAllNames();

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:

	/** Loads every name that exists now (OnWorldBeginPlay, and again for missing ones when they are asked for). */
	void Preload();

	bool IsSilent() const;

	/** Loaded sounds (kept from GC). */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<USoundBase>> Loaded;

	/** Names not imported yet: when to look again (world seconds). */
	TMap<FName, double> MissingUntil;
};
