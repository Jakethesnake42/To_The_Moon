// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PeoplePullTypes.generated.h"

/**
 *  The people pull (Docs/PassengerExtras_Plan.md section 7, "The people pull"): what started it. Stored by value in
 *  replicated state: add new sources at the end.
 */
UENUM(BlueprintType)
enum class ETTMPullSource : uint8
{
	None,
	/** Stage 11: the scripted rear door blowout (cause tag Event). */
	Blowout,
	/** Stage 11: the pre-flight door pop (a door left unlatched at launch pops in Cruise; cause tag Consequence). */
	Pop,
	/** Stage 9: the lever (hold-only burst). */
	Lever,
	/** Stage 9: the interlock. */
	Interlock
};

/**
 *  The people pull's replicated state (UPeoplePullComponent on the game state). Every machine works the pull out from
 *  this, the ship's level actors and the person's own position, so the owner's predicted pull and the server's match.
 */
USTRUCT(BlueprintType)
struct FPeoplePullState
{
	GENERATED_BODY()

	/** What started the latest burst (None = never). */
	UPROPERTY(BlueprintReadOnly, Category = "People Pull")
	ETTMPullSource Source = ETTMPullSource::None;

	/** Server world time the burst started (AGameStateBase::GetServerWorldTimeSeconds on every machine). */
	UPROPERTY(BlueprintReadOnly, Category = "People Pull")
	double ServerStartTime = 0.0;

	/** The inner door was sealed when the burst started: the path is the hold only. */
	UPROPERTY(BlueprintReadOnly, Category = "People Pull")
	bool bInnerDoorSealed = false;

	/** A burst has been started this mission (the time window says whether it still runs; see IsBurstRunningAt). */
	UPROPERTY(BlueprintReadOnly, Category = "People Pull")
	bool bActive = false;

	/** Up by one on every StartPull (wraps): seeds the ejection drift's spread, so every machine picks the same one. */
	UPROPERTY(BlueprintReadOnly, Category = "People Pull")
	uint8 Serial = 0;

	/** The burst's length (s), copied from the tuning when it starts. */
	UPROPERTY(BlueprintReadOnly, Category = "People Pull")
	float BurstSeconds = 3.0f;

	/** Is the burst running at this server time? */
	bool IsBurstRunningAt(double ServerTime) const
	{
		return bActive && ServerTime >= ServerStartTime && ServerTime < ServerStartTime + BurstSeconds;
	}

	/** The burst's end (server time). */
	double GetEndTime() const
	{
		return ServerStartTime + BurstSeconds;
	}

	/** Is this server time in the settle after the burst (SettleSeconds long)? */
	bool IsSettlingAt(double ServerTime, float SettleSeconds) const
	{
		return bActive && ServerTime >= GetEndTime() && ServerTime < GetEndTime() + SettleSeconds;
	}
};

/**
 *  The people pull's feel (physics-netcode tuning; Docs/PassengerExtras_Plan.md section 7 "Tuning targets"). Defaults
 *  reach those targets on the ship layout. The pull is shaped by distance from the rear door: full speed up to
 *  PullFullSpeedDepthCm, fading to PullFarMaxSpeedCmS at PullFarDepthCm. So the hold and rows 1-2 (HF X up to 1,600)
 *  are out by about 2.0-2.3 s, row 3 (HF X 1,750) ends 3.5-6 m inside, and the service bay and the cockpit doorway
 *  (HF X 1,900-2,000) are only dragged 2-3 m. The line between "out" and "aboard" sits at about HF X 1,650-1,700. The
 *  last DoorFunnelDepthCm before the door steer everyone onto the opening's centre line.
 */
USTRUCT(BlueprintType)
struct FPeoplePullTuning
{
	GENERATED_BODY()

	/** The burst's length (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0.5", ClampMax = "10"))
	float BurstSeconds = 3.0f;

	/** The rough start: speed along the path builds at this rate (cm/s^2) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "50", ClampMax = "3000"))
	float PullAccelCmS2 = 1000.0f;

	/** ... up to this speed (cm/s) near the door (closer than PullFullSpeedDepthCm). How hard the aft end is emptied. The
	 *  C4 test showed about 0.8 of the speed becomes straight-line progress (the aisle, doorways, tumbling). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "100", ClampMax = "2000"))
	float PullMaxSpeedCmS = 1200.0f;

	/** The speed cap (cm/s) far from the door (from PullFarDepthCm on). Forward people only stumble a couple of metres aft.
	 *  Raising it past about 200 lets row 3 (HF X 1,750) slide out again: the cap rises as they move aft. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "2000"))
	float PullFarMaxSpeedCmS = 100.0f;

	/** Distance from the rear door plane (cm, about HF X) out to which the pull runs at full speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "5000"))
	float PullFullSpeedDepthCm = 1300.0f;

	/** Distance from the rear door plane (cm) where the cap has faded to PullFarMaxSpeedCmS. THE knob for where the line
	 *  between "out" and "aboard" falls: it sits a little aft of this (1,600, row 2 itself: they still go out, the cap rises
	 *  as they move aft; HF X 1,680 is about on the line and row 3 keeps 3 m or more). Moving it moves the line about as
	 *  far. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "1", ClampMax = "5000"))
	float PullFarDepthCm = 1600.0f;

	/** The settle: for this long (s) after the burst's end (the same server time on every machine), anyone on the path
	 *  who is not anchored brakes hard and cannot walk, so the pull's leftover speed dies within about a metre ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "3"))
	float PullSettleSeconds = 0.6f;

	/** ... at this deceleration (cm/s^2 of flat speed: 1,200 cm/s stops in 0.24 s and 1.4 m, 800 in 0.6 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "20000"))
	float PullSettleDecelCmS2 = 5000.0f;

	/** The door funnel: within this distance of the rear door's plane (cm), the pull steers people onto the opening's
	 *  centre line, so they come through the door instead of pinning on a jamb (C4 retest: people 100 cm to port stuck on
	 *  the port jamb, the open leaf and the door button). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "0", ClampMax = "2000"))
	float DoorFunnelDepthCm = 500.0f;

	/** How fast the sideways offset from the centre line closes (1/s): the wanted sideways speed is this times the offset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "0", ClampMax = "20"))
	float DoorFunnelSteerPerSecond = 4.0f;

	/** The centring speed's top (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "0", ClampMax = "2000"))
	float DoorFunnelMaxLateralCmS = 400.0f;

	/** How fast the sideways speed turns to the centring one (cm/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "0", ClampMax = "20000"))
	float DoorFunnelLateralAccelCmS2 = 4000.0f;

	/** Half the opening's width (cm; the rear door is 170 wide between the jambs). Centred = within this minus the
	 *  capsule's radius minus DoorFunnelMarginCm of the centre line (crew, radius 55: 22 cm; passengers, 34: 43 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "10", ClampMax = "500"))
	float DoorOpeningHalfWidthCm = 85.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "0", ClampMax = "100"))
	float DoorFunnelMarginCm = 8.0f;

	/** Not centred yet near the plane: the speed toward the door is held to DoorFunnelSlowSpeedCmS plus this times the
	 *  distance to the plane (1/s), so nobody hits a jamb at full speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "0", ClampMax = "50"))
	float DoorFunnelBrakePerSecond = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Door funnel", meta = (ClampMin = "0", ClampMax = "2000"))
	float DoorFunnelSlowSpeedCmS = 150.0f;

	/** The speed cap (cm/s) at a distance from the rear door plane (cm, positive inside): PullMaxSpeedCmS near the door,
	 *  fading linearly to PullFarMaxSpeedCmS. */
	float GetPullCapAtDistance(float InsideCm) const
	{
		const float Span = FMath::Max(PullFarDepthCm - PullFullSpeedDepthCm, 1.f);
		const float Alpha = FMath::Clamp((InsideCm - PullFullSpeedDepthCm) / Span, 0.f, 1.f);
		return FMath::Lerp(PullMaxSpeedCmS, PullFarMaxSpeedCmS, Alpha);
	}

	/** A person's own walking during the burst: at most this fast (cm/s) across the flow, or against / with it. About 1 m
	 *  in the 3 s burst toward a handle, not 5. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "300"))
	float OwnMaxSpeedCmS = 40.0f;

	/** Sideways speed (not along the path, not their own) dies out at this rate (cm/s^2): the flow funnels people through
	 *  the doorways instead of pinning them on a wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "5000"))
	float SideBrakeCmS2 = 400.0f;

	/** The pull aims this far (cm) past each doorway (rear door, inner door, cockpit door), so it carries people through
	 *  instead of stopping them in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "1000"))
	float AimPastDoorCm = 250.0f;

	/** Ejected: the drift away from the rear door (cm/s), mostly aft ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Outside", meta = (ClampMin = "0", ClampMax = "300"))
	float EjectDriftCmS = 30.0f;

	/** ... turned sideways by up to this (degrees of yaw off straight aft; random from the seed, the same on every machine).
	 *  Someone who crossed the door plane off its centre line turns toward their own side, so people leaving side by side
	 *  fan apart instead of lining up behind each other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Outside", meta = (ClampMin = "0", ClampMax = "60"))
	float EjectSpreadDeg = 20.0f;

	/** ... and up or down by up to this (degrees of pitch, random from the seed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Outside", meta = (ClampMin = "0", ClampMax = "45"))
	float EjectPitchSpreadDeg = 10.0f;

	/** ... plus this much yaw (degrees) per metre of sideways offset across the doorway at the crossing, outward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Outside", meta = (ClampMin = "0", ClampMax = "30"))
	float EjectFanDegPerMetre = 5.0f;

	/** Closer than this (cm) to the door's centre line at the crossing, the side is the seed's (not the offset's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Outside", meta = (ClampMin = "0", ClampMax = "90"))
	float EjectCentreBandCm = 15.0f;

	/** An ejected passenger's slow spin (deg/s of yaw; the sign is picked per person): one turn per 8 s (art brief 5e).
	 *  Crew do not spin (it is their view). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Outside", meta = (ClampMin = "0", ClampMax = "180"))
	float EjectSpinDegS = 45.0f;

	/** After the burst, anyone it pulled who is still aboard tumbles: crew get a stumble shove at this speed (cm/s) along the
	 *  path (about 1 s of skid); passengers are knocked down (their own -10 mood and 3 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "600"))
	float CrewStumbleSpeedCmS = 150.0f;

	/** Seated, unbelted passengers on the path are thrown out of the seat at the burst's start at this speed along the path
	 *  (cm/s), plus a little up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull", meta = (ClampMin = "0", ClampMax = "1000"))
	float SeatThrowSpeedCmS = 300.0f;

	/** Server: a client's move may disagree with the server about whether the burst runs (or the person is anchored) this
	 *  long (s) plus its round trip around each edge, without a correction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Network", meta = (ClampMin = "0", ClampMax = "2"))
	float GraceSeconds = 0.3f;

	/** Server: on top of the grace, how far (s) an owner's clock (its estimate of the server's) may be off before its Pull
	 *  or Settle flag is refused. Refusing on the server's own clock corrected lagged clients whose estimate ran behind
	 *  (round 3: up to 185 cm). What keeps an owner honest instead is the length: at most BurstSeconds +
	 *  PullClaimToleranceSeconds of Pull moves per burst. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Network", meta = (ClampMin = "0", ClampMax = "5"))
	float ClockSlackSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "People Pull|Network", meta = (ClampMin = "0", ClampMax = "2"))
	float PullClaimToleranceSeconds = 0.25f;
};

/** Bits of UToTheMoonCharacterMovementComponent::PeopleMoveFlags (3 bits in every move). */
namespace TTMPeopleMoveFlag
{
	/** The burst runs for this move (the owner's clock; the server checks it within the grace). */
	constexpr uint8 Pull = 1 << 0;
	/** Anchored: holding a grab handle (AGrabHandle) or clipped on in a suit. No walking, no pull. */
	constexpr uint8 Anchored = 1 << 1;
	/** The settle after the burst (the owner's clock): hard braking, no walking. Never with Pull. */
	constexpr uint8 Settle = 1 << 2;
	constexpr uint8 All = Pull | Anchored | Settle;
	constexpr int32 NumBits = 3;
}
