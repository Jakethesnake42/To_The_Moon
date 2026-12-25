// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Cargo/UseInteractable.h"
#include "ToTheMoonCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UGrabberComponent;
class UEvaSuitComponent;
class UInputMappingContext;
class ULocalPlayer;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AToTheMoonCharacter : public ACharacter, public IUseInteractable
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

	/** Grab / drop toggle (IA_Grab, Digital). Grabs what the camera looks at, or drops what is held. */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* GrabAction;

	/** Throw the held object (IA_Throw, Digital). Too-heavy objects are just dropped. */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* ThrowAction;

	/** Grab, carry, drop and throw physics objects (crates). Tuning lives here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UGrabberComponent> Grabber;

	/** EVA (F6a): Brace while on a rail outside (IA_Brace, Digital, Left Ctrl). Empty = a runtime action on Left Ctrl. */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* BraceAction;

	/** EVA (F6a): reel yourself in while floating (IA_Reel, Digital, R). Empty = a runtime action on R. */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* ReelAction;

	/** EVA (F6e, Gibby Jets): thrust up along the ship's up while floating (IA_EvaUp, Digital, Left Shift). Empty = a
	 *  runtime action on Left Shift. */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* EvaUpAction;

	/** EVA (F6e): thrust down (IA_EvaDown, Digital, Left Ctrl: also Brace, which only works on a rail, where the jets are
	 *  off). Empty = a runtime action on Left Ctrl. */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* EvaDownAction;

	/** EVA (F6e): STATION HOLD on / off while the jets are live (IA_EvaHold, Digital, Space: Jump's key; Jump does not
	 *  puff while the jets are live). Empty = a runtime action on Space bar. */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* EvaHoldAction;

	/** The space suit (F6a, EVA/EvaSuitComponent.h): put on at the suit locker. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UEvaSuitComponent> EvaSuit;

public:
	AToTheMoonCharacter(const FObjectInitializer& ObjectInitializer);

protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	/** Handles grab / drop inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoGrab();

	/** Handles throw inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoThrow();

	/** The Throw key's release: ends an outside charged throw (UGrabberComponent::EndThrowCharge). */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoThrowEnd();

	/** No jumping while holding something heavier than one player can lift (prediction-safe: read from the move being simulated) */
	virtual bool CanJumpInternal_Implementation() const override;

	/** Server: drop whatever we hold when the controller leaves (disconnect, death) */
	virtual void UnPossessed() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:

	/** Stage 17 V2.5, local: dead, the owner's view is the deceased cam (Vitals/VitalsHud.h) over the body. */
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

protected:

	/** EVA input (F6a), local: the held flags, passed on to physics-netcode through EVA/EvaPhysicsBridge.h. */
	void DoBraceStart();
	void DoBraceEnd();
	void DoReelStart();
	void DoReelEnd();

	/** EVA input (F6e), local: up / down held, the hold toggle, the move axes released (passed on through the bridge). */
	void DoEvaUpStart();
	void DoEvaUpEnd();
	void DoEvaDownStart();
	void DoEvaDownEnd();
	void DoEvaHold();
	void MoveInputEnd(const FInputActionValue& Value);
	void SendJetVerticalInput();
	/** Local, every frame Up / Down is held (ETriggerEvent::Triggered): a key held while the jets are not live (on a
	 *  rail, where Ctrl braces; inside; on Standby) goes stale and thrusts only after it is released and pressed again. */
	void DoEvaVerticalHeld();

	/** Local: makes the runtime Brace / Reel actions and their mapping (Left Ctrl, R) when the input assets are not set. */
	void SetupEvaFallbackInput();
	void RemoveEvaFallbackInput();

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> EvaFallbackInputContext;

	TWeakObjectPtr<ULocalPlayer> EvaFallbackInputPlayer;
	bool bBraceInputHeld = false;
	bool bReelInputHeld = false;
	bool bEvaUpInputHeld = false;
	bool bEvaDownInputHeld = false;
	/** F6e-2: the held Up / Down key was down while the jets were not live, so it does not thrust (see DoEvaVerticalHeld). */
	bool bEvaUpInputStale = false;
	bool bEvaDownInputStale = false;
	FVector2D JetMoveInput = FVector2D::ZeroVector;

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns the grabber (grab, carry, throw) **/
	UGrabberComponent* GetGrabber() const { return Grabber; }

	/** Local: the key bound to Throw (IA_Throw) as a short label ("RMB"), for hints like "[RMB] let go". "Throw" when
	 *  this machine has no binding for it (a remote player's pawn on the server). */
	FText GetThrowKeyLabel() const;

	/** Local (owning client): how far an outside charged throw has built up, 0 (still a tap: a gentle let-go) to 1 (the
	 *  full 400 cm/s); -1 when the Throw key is not charging. For the wrist strip's THROW meter. */
	float GetThrowCharge01() const;

	/** Returns the space suit (F6a) **/
	UEvaSuitComponent* GetEvaSuit() const { return EvaSuit; }

	// ---- IUseInteractable: your own D-ring (F6c). Only ever your own pawn is the target (TraceForUsable offers it when
	// you are outside, clipped and looking down at your chest; other crew are never Use targets). Forwarded to
	// UOutsideStateComponent: hold 1.5 s to unclip and go adrift. ----
	virtual FText GetUsePrompt() const override;
	virtual float GetUseHoldSecondsFor(const APlayerController* User) const override;
	virtual bool GetUseWarningFor(const APlayerController* User, FText& OutWarning) const override;
	virtual bool CanUse(const APlayerController* User) const override;
	virtual bool CanContinueUse(const APlayerController* User) const override;
	virtual bool CanStartUse(APlayerController* User, FText& OutRefusal) const override;
	virtual void OnUseCompleted(APlayerController* User) override;

	/** Local (the owning client): Brace (Left Ctrl) / Reel (R) held now. For physics-netcode's predicted move. */
	bool IsBraceInputHeld() const { return bBraceInputHeld; }
	bool IsReelInputHeld() const { return bReelInputHeld; }

	/** Local (the owning client), F6e: the jets' inputs now. Move: X forward (W/S), Y right (A/D), -1..1. Vertical: +1
	 *  Left Shift, -1 Left Ctrl, 0 neither or both. A key still held from a rail (Ctrl braces there) or from inside counts
	 *  as 0 until it is pressed again. For physics-netcode's predicted move. */
	FVector2D GetJetMoveInput() const { return JetMoveInput; }
	float GetJetVerticalInput() const
	{
		return (bEvaUpInputHeld && !bEvaUpInputStale ? 1.0f : 0.0f) - (bEvaDownInputHeld && !bEvaDownInputStale ? 1.0f : 0.0f);
	}

	// ---- Debug: ship motion (stage 3c). Exec on the pawn, forwarded to the server. No effect in Shipping. ----

	/** ShipShake [Intensity]: start the launch shake tuned on the level's AShipInteriorVolume (Intensity 2 = gyro off). */
	UFUNCTION(Exec)
	void ShipShake(const FString& Intensity);

	/** ShipDraft [steady]: draft out of the volume's aft face, burst then steady (or steady only). */
	UFUNCTION(Exec)
	void ShipDraft(const FString& Mode);

	/** ShipStop: stop shake and draft. */
	UFUNCTION(Exec)
	void ShipStop();

	/** ShipKick [SpeedCmS]: kick every loose body in the ship aft (default 300 cm/s). Secured ones must not move. */
	UFUNCTION(Exec)
	void ShipKick(const FString& SpeedCmS);

	/** PropSecure [1|0]: secure / release the crate or prop you look at (no argument = toggle). Stand-in for straps. */
	UFUNCTION(Exec)
	void PropSecure(const FString& OnOff);

	// ---- Debug: docking motion (stage 4a). Same rules as above. ----

	/** ShipBrake [Intensity]: start the docking brake tuned on the AShipInteriorVolume (loose things slide to the nose). */
	UFUNCTION(Exec)
	void ShipBrake(const FString& Intensity);

	/** ShipClunk [SidewaysCmS]: the clamp clunk: KickAllLoose sideways + 30 cm/s hop, 20 cm/s random spread, camera jolt
	 *  on every screen. Secured bodies must not move. Signed: 80 = 80 cm/s toward the volume's GetSideDirection(), -80 =
	 *  the other way; no argument (or 0) = 80 cm/s toward a random side. */
	UFUNCTION(Exec)
	void ShipClunk(const FString& SidewaysCmS);

	/** ShipDock: the physics of a docking without the mission: brake, then the clunk 1 s after it ends. */
	UFUNCTION(Exec)
	void ShipDock();

	// ---- Debug: hose tether and nozzle grab rules (stage 5b). Same rules as above. ----

	/** HoseTether [status|attach [LengthCm]|detach|length <Cm>|aim [1|0]|lockgrab [1|0]]:
	 *  status (default) lists every hose; attach tethers the prop you look at to a hose reel at your feet (default 400 cm);
	 *  detach removes the reels attach made; length sets every hose's length; aim turns held aim (spout +X along the view)
	 *  on or off for the prop you look at; lockgrab sets "a grab releases the lock" on it (use with PropSecure). */
	UFUNCTION(Exec)
	void HoseTether(const FString& Args);

protected:
	UFUNCTION(Server, Reliable)
	void ServerShipMotionDebug(uint8 Command, float Value);

	/** Owning client: world time the current outside throw charge started (-1: none). */
	double LocalThrowChargeStart = -1.0;

	UFUNCTION(Server, Reliable)
	void ServerHoseTetherDebug(const FString& Args);

};

