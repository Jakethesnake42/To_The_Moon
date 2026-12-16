// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "ToTheMoonCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UGrabberComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AToTheMoonCharacter : public ACharacter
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

	/** No jumping while holding something heavier than one player can lift (prediction-safe: read from the move being simulated) */
	virtual bool CanJumpInternal_Implementation() const override;

	/** Server: drop whatever we hold when the controller leaves (disconnect, death) */
	virtual void UnPossessed() override;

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

	UFUNCTION(Server, Reliable)
	void ServerHoseTetherDebug(const FString& Args);

};

