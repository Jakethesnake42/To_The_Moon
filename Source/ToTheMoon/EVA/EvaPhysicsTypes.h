// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "EvaPhysicsTypes.generated.h"

/**
 *  The custom movement modes of the EVA (UToTheMoonCharacterMovementComponent, MOVE_Custom). Values are on the wire
 *  (packed movement mode): add new ones at the end.
 */
UENUM(BlueprintType)
enum class ETTMEvaMoveMode : uint8
{
	None = 0,
	/** Hands on a grab rail (AGrabRail): W/S along it, A/D lean, Brace, Jump pushes off. */
	Rail = 1,
	/** Floating outside: no gravity, felt push as acceleration, suit puffs, the tether's length limit. */
	Float = 2
};

/** Bits of UToTheMoonCharacterMovementComponent::EvaMoveFlags (the EVA inputs and state of one predicted move). */
namespace TTMEvaMoveFlag
{
	/** Grab held (hold a rail). */
	constexpr uint8 Grip = 1 << 0;
	/** IA_Brace held. */
	constexpr uint8 Brace = 1 << 1;
	/** IA_Reel held (self-reel). */
	constexpr uint8 Reel = 1 << 2;
	/** Wearing a suit (walk x0.8, 6 puffs instead of 3). */
	constexpr uint8 Suited = 1 << 3;
	/** The tether is clipped on (the move also carries the line's limit). */
	constexpr uint8 Clipped = 1 << 4;
	/** The arrival reel-in is running (rails ignored, brace ignored). */
	constexpr uint8 Arrival = 1 << 5;
	/** The owner's move puffed (set after the move, FSavedMove_ToTheMoon::PostUpdate). The server puffs a remote
	 *  client's move only with this bit, so it never grants a puff the owner refused. */
	constexpr uint8 Puff = 1 << 6;
	/** All bits that go on the wire. */
	constexpr uint8 WireMask = 0x7F;
	constexpr int32 WireBits = 7;
}

/** F6e Gibby Jets: bits of UToTheMoonCharacterMovementComponent::EvaJetMoveFlags (the jets' inputs of one predicted move).
 *  W/S/A/D need no bits: they are the move's own input acceleration (IA_Move, as on a rail). */
namespace TTMEvaJetFlag
{
	/** IA_EvaUp held (Left Shift): thrust along the ship's up. */
	constexpr uint8 Up = 1 << 0;
	/** IA_EvaDown held (Left Ctrl while floating): thrust along the ship's down. */
	constexpr uint8 Down = 1 << 1;
	/** The station hold is switched on (Space toggles it while the jets are live). */
	constexpr uint8 Hold = 1 << 2;
	constexpr uint8 WireMask = 0x07;
	constexpr int32 WireBits = 3;
}

/** F6e: the six firing directions of UToTheMoonCharacterMovementComponent::GetEvaJetFiringMask, as the push they give in
 *  the body's frame (yaw only): PushForward fires the aft nozzles, and so on. Bits 0-5 go to other players. */
namespace TTMEvaJetNozzle
{
	constexpr uint8 PushForward = 1 << 0;
	constexpr uint8 PushBack = 1 << 1;
	constexpr uint8 PushRight = 1 << 2;
	constexpr uint8 PushLeft = 1 << 3;
	constexpr uint8 PushUp = 1 << 4;
	constexpr uint8 PushDown = 1 << 5;
	constexpr uint8 All = 0x3F;

	/** F6e-3: the replicated mask's bit 7 (bit 6 is STATION HOLD): the jets are sputtering (under JetSputterPercent), so
	 *  other players draw the thin, coughing look. UToTheMoonCharacterMovementComponent::IsEvaJetSputtering reads it. */
	constexpr uint8 SputterBit = 1 << 7;

	/** F6e-3: one nozzle socket on SM_Suit_Backpack (Docs/Art/Brief_F6e_GibbyJets.md, section 1) and the firing bits that
	 *  light it: a socket is active if any of its bits is set. */
	struct FSocket
	{
		const TCHAR* Name;
		uint8 Bits;
	};

	/** The bit-to-socket table, the one place in code (the presentation reads it). */
	inline constexpr FSocket Sockets[] = {
		{ TEXT("Jet_Aft_L"), PushForward | PushRight },
		{ TEXT("Jet_Aft_R"), PushForward | PushLeft },
		{ TEXT("Jet_Fwd_L"), PushBack | PushRight },
		{ TEXT("Jet_Fwd_R"), PushBack | PushLeft },
		{ TEXT("Jet_Up_L"), PushDown },
		{ TEXT("Jet_Up_R"), PushDown },
		{ TEXT("Jet_Down_L"), PushUp },
		{ TEXT("Jet_Down_R"), PushUp },
	};
	inline constexpr int32 SocketCount = static_cast<int32>(sizeof(Sockets) / sizeof(Sockets[0]));

	/** Socket i of Sockets fires for this firing mask (bits 0-5; bits 6 and 7 are ignored). */
	constexpr bool IsSocketFiring(int32 SocketIndex, uint8 FiringMask)
	{
		return SocketIndex >= 0 && SocketIndex < SocketCount && (Sockets[SocketIndex].Bits & FiringMask & All) != 0;
	}
}

/** F6e-3: the jets' cosmetic cues as polled counters, on any machine (owner, server, other players' proxies, from
 *  replicated state; no RPC). A counter that changed since the caller last looked = that cue fired (once per step, so
 *  poll at least every frame or compare by difference). Any side. UToTheMoonCharacterMovementComponent::GetEvaJetCues. */
struct FTTMEvaJetCues
{
	/** The jets cut out because the spacewalker unclipped (a live state to TetheredOnly). Not on an empty tank. */
	uint32 CutOut = 0;
	/** STATION HOLD went on or off (the hold bit's edge; it also goes off with the cut-out, in the same frame). */
	uint32 HoldChanged = 0;
	/** The low-tank beep, every JetLowBeepSeconds while the jets are Low or Sputter (the first on entering Low). */
	uint32 LowBeep = 0;
	/** Owner only (zero elsewhere): a thrust press (W/S/A/D, Shift/Ctrl) with the tank empty, the dry click. */
	uint32 EmptyPress = 0;
	/** STATION HOLD is on now, for HoldChanged's direction. */
	bool bHoldOn = false;
};

/** F6e: what the suit's Gibby Jets can do right now (UToTheMoonCharacterMovementComponent::GetEvaJetState). Any side. */
UENUM(BlueprintType)
enum class ETTMEvaJetState : uint8
{
	/** No suit (or not crew): no jets at all, the unsuited puffs outside. */
	None = 0,
	/** Suited but the jets are off: inside, on a rail, or on the arrival reel-in. The tank still shows. */
	Standby,
	/** Floating, suited, clipped on, gas in the tank: W/S/A/D, Shift/Ctrl and the station hold work; Space = hold. */
	Live,
	/** Live and under JetLowPercent: the gauge goes amber, the backpack beeps. */
	Low,
	/** Live and under JetSputterPercent: thrust comes in pulses. */
	Sputter,
	/** Floating, suited, the tank is empty: the emergency puffs (Space = puff). */
	Empty,
	/** Floating, suited, unclipped: the jets cut out ("JETS: TETHERED USE ONLY"), the emergency puffs. */
	TetheredOnly
};

/** F6e, server -> owner: the tank as the server has it. A refill or a reset bumps Serial, and the owner's simulation jumps
 *  to Level (both simulate the burn from the same moves in between). */
USTRUCT()
struct FTTMEvaJetTankNet
{
	GENERATED_BODY()

	/** 1..255, wrapping (0 = never set: the owner keeps its own start value). */
	UPROPERTY()
	uint8 Serial = 0;

	/** Percent x 100 (0..10000). */
	UPROPERTY()
	uint16 LevelQ = 10000;

	/** Debug EvaJetsInfinite: the tank never goes down. */
	UPROPERTY()
	bool bInfinite = false;

	/** Debug EvaHold on the server: the owner switches its hold input to bHoldRequest when this serial changes. */
	UPROPERTY()
	uint8 HoldRequestSerial = 0;

	UPROPERTY()
	bool bHoldRequest = false;
};

/** F6e, server -> owner: an additive kick (tool recoil) for the owner's next move to apply, so it is predicted. */
USTRUCT()
struct FTTMEvaKickNet
{
	GENERATED_BODY()

	/** 1..255, wrapping (0 = none yet). */
	UPROPERTY()
	uint8 Id = 0;

	/** The velocity added (world, cm/s). */
	UPROPERTY()
	FVector_NetQuantize10 Velocity = FVector::ZeroVector;

	/** Server world time it was sent: a late joiner ignores an old kick. */
	UPROPERTY()
	float SentServerTime = 0.f;
};

/** One station of the nose cone for the tether wrap (hull-frame cm): its outside at HfXCm runs from BottomZCm to TopZCm and
 *  +-HalfWidthCm. Between stations the wrap section is the prism's section scaled to fit, linearly. */
USTRUCT(BlueprintType)
struct FEvaHullStation
{
	GENERATED_BODY()

	FEvaHullStation() = default;
	FEvaHullStation(float InHfXCm, float InTopZCm, float InBottomZCm, float InHalfWidthCm)
		: HfXCm(InHfXCm), TopZCm(InTopZCm), BottomZCm(InBottomZCm), HalfWidthCm(InHalfWidthCm)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (Units = "Centimeters"))
	float HfXCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (Units = "Centimeters"))
	float TopZCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (Units = "Centimeters"))
	float BottomZCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0", Units = "Centimeters"))
	float HalfWidthCm = 0.0f;
};

/**
 *  Every physics number of moving outside (Docs/EVA_Plan.md "Moving outside", "The tether", "Felt motion", "When the ship
 *  arrives"). All PLACEHOLDER starting values for playtest. One struct, one place: the defaults below, which
 *  Config/DefaultGame.ini may override in [/Script/ToTheMoon.EvaPhysicsSettings] Tuning=(GrabRangeCm=80,...) (no section yet). Config, not replicated: client prediction needs the
 *  very same numbers on every machine from the first frame, and every machine runs the same build and config.
 *  Read with UEvaPhysicsSettings::GetTuning().
 */
USTRUCT(BlueprintType)
struct FEvaPhysicsTuning
{
	GENERATED_BODY()

	// ---- Rails ----

	/** Grab reaches a rail this close to your body (cm from the capsule's surface). Plan: 80 cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "10", Units = "Centimeters"))
	float GrabRangeCm = 80.0f;

	/** Hand over hand along the rail at full W/S (cm/s). Plan: 150. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "10", Units = "CentimetersPerSecond"))
	float RailSpeedCmS = 150.0f;

	/** W/S speed = RailSpeed x clamp(gain x cos(angle between where you look and the rail), -1, 1). 1.5 = full speed up to
	 *  about 48 degrees off the rail; looking straight across it, W does nothing (A/D lean). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "1", ClampMax = "5"))
	float RailAlongInputGain = 1.5f;

	/** A/D lean to the side of the rail up to this far (cm), at this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", Units = "Centimeters"))
	float RailMaxLeanCm = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float RailLeanSpeedCmS = 120.0f;

	/** You hang with your capsule this far off the rail, on the rail's "out" side (the spline's up vector) (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", Units = "Centimeters"))
	float RailHangClearanceCm = 12.0f;

	/** Catching a rail pulls you to the hang spot at most this fast (cm/s): the "clunk and lurch". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "50", Units = "CentimetersPerSecond"))
	float RailSnapSpeedCmS = 500.0f;

	/** On a rail the felt push sways your view (cosmetic, your own camera only; the capsule stays on the rail so nothing
	 *  has to be predicted): cm of sway per cm/s^2 of push, capped. 0.05 = 15 cm at a 300 cm/s^2 hard turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", ClampMax = "1"))
	float RailSwayCmPerCmS2 = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", Units = "Centimeters"))
	float RailMaxSwayCm = 25.0f;

	/** Jump on a rail: push off toward where you look at this speed (cm/s). Plan: 250. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float PushOffSpeedCmS = 250.0f;

	/** Let go of a rail: you keep this share of your hand-over-hand speed ("almost none"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", ClampMax = "1"))
	float RailReleaseSpeedScale = 0.3f;

	/** After leaving a rail (push off, thrown off, pulled off) you can't catch a rail again for this long (s), even with
	 *  Grab still held. Without it a shaken-off spacewalker would re-grab the same rail at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", ClampMax = "3", Units = "Seconds"))
	float RegrabCooldownSeconds = 0.6f;

	/** At a junction (another rail within this distance of your hands, cm) you switch to the branch closest to where you
	 *  look, if it beats the way you are going by this margin (cosine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "5", Units = "Centimeters"))
	float RailJunctionRadiusCm = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", ClampMax = "1"))
	float RailJunctionSwitchMargin = 0.2f;

	/** Climbing round a bend: while you are already moving along the rail and hold W/S, you keep going the same way at
	 *  least this share of the rail speed, even where the rail turns across your view (a 90 degree corner would stop
	 *  you dead otherwise). Look back along the rail to turn round. 0 = the old behaviour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "0", ClampMax = "1"))
	float RailBendCarry = 0.5f;

	/** Which way a rail leads is judged over the next this-many cm of it, not by its direction at the hands: the flank
	 *  rails start with a short hook round the aft corner (pointing aft), and judged at the hands they would never win a
	 *  junction for a walker looking at the nose, or would steer him back. Used for the W/S steer and junction choices. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail", meta = (ClampMin = "1", Units = "Centimeters"))
	float RailHeadingLookAheadCm = 100.0f;

	// ---- Floating ----

	/** Floating never goes faster than this relative to the ship (cm/s). Plan: 300. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "50", Units = "CentimetersPerSecond"))
	float FloatMaxSpeedCmS = 300.0f;

	/** The nav's felt push moves a floating crew member: acceleration = felt push x this. 1 = like a loose crate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "0", ClampMax = "3"))
	float FloatFeltScale = 1.0f;

	/** Floating speed lost per second (0 = space, nothing slows you). A "forgiving" knob: 0.2 lets a drift die out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "0", ClampMax = "2"))
	float FloatDampingPerSecond = 0.0f;

	/** Bumping the hull: the speed into it bounces back by this share (soft bounce, no damage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "0", ClampMax = "1"))
	float HullBounce = 0.3f;

	/** One suit puff (Jump while floating) adds this toward where you look (cm/s). Plan: 80. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float PuffSpeedCmS = 80.0f;

	/** Puffs per PuffWindowSeconds with a suit (plan: 6 per 10 s) and without one (stage 11: 3). The budget refills
	 *  steadily (one puff every window / count seconds), up to the count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "0", ClampMax = "20"))
	int32 SuitPuffs = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "0", ClampMax = "20"))
	int32 UnsuitedPuffs = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Float", meta = (ClampMin = "1", Units = "Seconds"))
	float PuffWindowSeconds = 10.0f;

	// ---- F6e: the Gibby Jets (Docs/EVA_Plan.md "F6e: Suit thrusters"). Suited, floating and clipped on only. ----

	/** Full thrust (cm/s^2) of one held direction; combined inputs are normalised (a diagonal is no faster). Plan: 120. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0"))
	float JetThrustCmS2 = 120.0f;

	/** The jets come to full this long after you press (s): the "wobble". Plan: 0.2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "2", Units = "Seconds"))
	float JetSpoolUpSeconds = 0.2f;

	/** ... and die away over this long after you let go (s): you always glide a little past. Plan: 0.4. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "3", Units = "Seconds"))
	float JetSpoolDownSeconds = 0.4f;

	/** Thrust x this while carrying something that slows you inside (a hull plate, the dish: carry speed under 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.1", ClampMax = "1"))
	float JetCarryThrustScale = 0.8f;

	/** Thrust x this while towing an adrift crewmate (F6c). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.1", ClampMax = "1"))
	float JetTowThrustScale = 0.6f;

	/** Full thrust burns this much of the tank a second (%/s); a part-spooled jet burns in step. Plan: 2.5 (40 s a tank). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "100"))
	float JetBurnPercentPerSecond = 2.5f;

	/** Low tank (%): the gauge goes amber and the backpack beeps (gameplay's wrist strip). Plan: 25. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "100"))
	float JetLowPercent = 25.0f;

	/** F6e-3: the low-tank beep's period (s) while Low or Sputter (FTTMEvaJetCues::LowBeep). Plan: every 2 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.2", Units = "Seconds"))
	float JetLowBeepSeconds = 2.0f;

	/** Under this (%) the jets sputter: thrust in JetSputterOnSeconds / JetSputterOffSeconds pulses from the press. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "100"))
	float JetSputterPercent = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.05", Units = "Seconds"))
	float JetSputterOnSeconds = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", Units = "Seconds"))
	float JetSputterOffSeconds = 0.2f;

	/** A nozzle counts as firing (the replicated mask, the VFX) above this share of full thrust along its axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.01", ClampMax = "1"))
	float JetFiringMaskShare = 0.15f;

	/** Station hold: the jets brake you relative to the hull at up to this (cm/s^2), fighting the felt push too. Plan: 180. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0"))
	float HoldBrakeCmS2 = 180.0f;

	/** Station hold: under this speed (cm/s) you are pinned to the spot (the anchor). Plan: 3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.1", Units = "CentimetersPerSecond"))
	float HoldSettleSpeedCmS = 3.0f;

	/** Anchored: the soft spring back to the anchor asks for (distance x this) cm/s, at most HoldSpringMaxSpeedCmS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "10"))
	float HoldSpringPerSecond = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float HoldSpringMaxSpeedCmS = 30.0f;

	/** Anchored and pushed further than this from the anchor (a felt push the brake loses to): the anchor slides along
	 *  with you, so the hold re-anchors where you end up instead of hauling you back (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "1", Units = "Centimeters"))
	float HoldReanchorCm = 30.0f;

	/** Station hold against a felt push stronger than HoldBrakeCmS2 (a hard turn it cannot win): after this long (s) it
	 *  gives up gracefully. It still fights at HoldGiveUpBrakeCmS2, and its anchor follows you, so a hard turn costs a few
	 *  percent instead of the whole tank. Short enough that the full-brake fight before it stays small, long enough that a
	 *  0.25 s lane-wall bump does not trip it. Coordinator's calls, 22 and 24 Dec 2026 (was 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", Units = "Seconds"))
	float HoldGiveUpSeconds = 0.3f;

	/** The given-up hold's brake (cm/s^2); it bills at its push: 15 = about 0.3 %/s (24 Dec 2026, was 25). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0"))
	float HoldGiveUpBrakeCmS2 = 15.0f;

	/** The given-up hold catches again (full brake, then a new anchor) once the felt push is under HoldBrakeCmS2 x this,
	 *  so the catch has a real margin to brake with (at 0.9 it netted only about 20 cm/s^2). Coordinator's call, 24 Dec
	 *  2026 (was 0.9). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.1", ClampMax = "1"))
	float HoldCatchShare = 0.5f;

	/** ...for this long (s): one move of a felt dropout or bump does not end the give-up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", Units = "Seconds"))
	float HoldCatchSeconds = 0.2f;

	/** Holding still on the anchor costs this much tank a second (%/s), plus the burn of any braking. Plan: 0.3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "100"))
	float HoldIdlePercentPerSecond = 0.3f;

	/** Holding on the anchor against a steady felt push (a manual Cruise's 20-45 cm/s^2) is billed as the idle rate plus
	 *  the push share, at most this (%/s): it does no useful braking. Coordinator's call, 24 Dec 2026. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", ClampMax = "100"))
	float HoldAnchoredMaxPercentPerSecond = 0.8f;

	/** Each mallet hit and each pry pull kicks a floating spacewalker back this much (cm/s); the hold soaks it. Plan: 20. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float ToolRecoilCmS = 20.0f;

	/** Server: a kick (tool recoil) not taken by the owner's move within this long (s) is applied by the server. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jets", meta = (ClampMin = "0.2", Units = "Seconds"))
	float KickAckTimeoutSeconds = 1.0f;

	// ---- Felt motion and grip break (server decides) ----

	/** An unbraced spacewalker on a rail is thrown off when the sideways felt push passes this (cm/s^2). Plan: 300, the
	 *  same as the inside HardManoeuvreThresholdCmS2, so a turn that kicks crates inside shakes you off outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0"))
	float GripBreakCmS2 = 300.0f;

	/** The same for the fore/aft push (throttle slam); matches the inside HardManoeuvreForeAftThresholdCmS2. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0"))
	float GripBreakForeAftCmS2 = 450.0f;

	/** Re-armed once the push is back under this share of the threshold (one throw per hard turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0.1", ClampMax = "1"))
	float GripBreakRearmFraction = 0.7f;

	/** Thrown off: speed = the felt push x this (s), at least GripBreakMinThrowCmS, at most FloatMaxSpeedCmS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0", Units = "Seconds"))
	float GripBreakThrowSeconds = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float GripBreakMinThrowCmS = 150.0f;

	/** A thrown-off spacewalker also gets this share of the throw speed straight out from the hull (the rail's "out"),
	 *  so a throw along the hull never pins them against it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0", ClampMax = "1"))
	float GripBreakOutwardShare = 0.25f;

	/** A lane wall bump throws unbraced spacewalkers off the hull at this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float LaneBumpThrowCmS = 200.0f;

	/** No second throw within this long of the last (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0", Units = "Seconds"))
	float ShakeCooldownSeconds = 1.0f;

	// ---- F6c hazards outside (Docs/EVA_Plan.md "Hazards while outside"; server decides) ----

	/** An asteroid hit (not glancing, not junk) within this distance (cm) of a spacewalker on a rail shakes them off,
	 *  unless braced. Measured from the touching point on the hull (else the zone's hole). PLACEHOLDER (plan: 4 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hazards", meta = (ClampMin = "0", Units = "Centimeters"))
	float AsteroidShakeRadiusCm = 400.0f;

	/** The push away from the hit (cm/s; TryGripBreak adds the rail's out share and caps it at FloatMaxSpeedCmS). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hazards", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float AsteroidShakeLightCmS = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hazards", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float AsteroidShakeHeavyCmS = 280.0f;

	/** A near miss (and a glancing blow) is a felt shove like a hard turn: every unbraced spacewalker on a rail is thrown
	 *  off sideways (away from the rock) at this speed (cm/s). 0 = near misses never shake anyone off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hazards", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float NearMissShakeCmS = 150.0f;

	// ---- F6c adrift drift cap (every machine, in the predicted move; unclipped floaters only) ----

	/** Farther than this from the hull (the box round every grab rail, which is never farther than the nearest rail the
	 *  tug's 60 m rule measures from), the speed away from the ship dies out at AdriftOutwardBrakePerSecond (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Adrift", meta = (ClampMin = "0", Units = "Centimeters"))
	float AdriftDriftSoftCm = 6500.0f;

	/** No speed away from the ship at all past this (cm): nobody leaves the level while the tug comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Adrift", meta = (ClampMin = "0", Units = "Centimeters"))
	float AdriftDriftHardCm = 9000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Adrift", meta = (ClampMin = "0"))
	float AdriftOutwardBrakePerSecond = 1.5f;

	// ---- F6c tow: a spacewalker grabs an adrift crewmate (EVA/EvaTow.cpp) ----

	/** The hand-hold: the towed person trails at most this far from the rescuer (capsule centres, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "60", Units = "Centimeters"))
	float TowLeashCm = 130.0f;

	/** ...and never closes in nearer than this (the two capsules ignore each other while towing) (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0", Units = "Centimeters"))
	float TowMinDistanceCm = 75.0f;

	/** How firmly the rescuer's hand holds: the towed velocity turns toward the rescuer's at this rate (1/s). Lower =
	 *  floppier tow that swings past when the rescuer stops; higher = carried rigidly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0"))
	float TowDragPerSecond = 3.0f;

	/** A stretched hand-hold (the grab itself, a snag on the hull) is taken in at most this much faster than the rescuer
	 *  moves (cm/s), so the grab never yanks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "10", Units = "CentimetersPerSecond"))
	float TowCatchUpSpeedCmS = 250.0f;

	/** Speed cap of a towed person (cm/s; above FloatMaxSpeedCmS so the arrival reel-in at 300 can still tow). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "50", Units = "CentimetersPerSecond"))
	float TowMaxSpeedCmS = 450.0f;

	/** The towed person's own puffs still work at this share of their push (and still cost a puff). 0 = blocked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0", ClampMax = "1"))
	float TowedPuffScale = 0.35f;

	/** Grab finds a crewmate within the grabber's reach and this cone round the view (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "1", ClampMax = "60"))
	float TowGrabConeDeg = 25.0f;

	/** Server: a tow request is accepted up to this much beyond the grabber's reach (the two copies differ) (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0", Units = "Centimeters"))
	float TowGrabExtraReachCm = 80.0f;

	/** Server: the hold breaks when the towed person stays farther than this (snagged on the hull) for TowBreakSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "100", Units = "Centimeters"))
	float TowBreakDistanceCm = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0", Units = "Seconds"))
	float TowBreakSeconds = 1.0f;

	/** A charged throw of a person goes at the grabber's outside throw speed (OutsideThrowMin/MaxSpeedCmS) x this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0", ClampMax = "2"))
	float TowThrowScale = 0.75f;

	/** Server: a towed remote player's own position is taken (no correction) within this of the server's (cm): each
	 *  machine tows against its own copy of the rescuer, a ping apart. Also for TowReleaseTrustSeconds after the release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0", Units = "Centimeters"))
	float TowClientTrustCm = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tow", meta = (ClampMin = "0", Units = "Seconds"))
	float TowReleaseTrustSeconds = 1.0f;

	// ---- Tether ----

	/** The line on each reel (cm). Ship layout pass (Docs/ShipLayout_Plan.md "Grab rails and reach"): 30 m, so every outside
	 *  job point was within 27 m of rail path from its D-ring on the 26 m ship. Cabin refit (section 19.7): 32 m, the reach
	 *  rule 29 m, for the 28 m ship (the windshield job point is about 28.8 m of rail out). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "200", ClampMax = "6000", Units = "Centimeters"))
	float TetherLengthCm = 3200.0f;

	/** Reeling in (crank, arrival) stops this close to the D-ring (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "30", Units = "Centimeters"))
	float TetherMinLengthCm = 120.0f;

	/** At the end of the line you bounce back with this share of your outward speed (the yo-yo). Plan: 30%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", ClampMax = "1"))
	float TetherBounce = 0.3f;

	/** A friend on the crank reels in at this speed (cm/s). Plan: 150. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float CrankSpeedCmS = 150.0f;

	/** Hold Reel (R) while floating to reel yourself in at this speed (cm/s). Plan: 60. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float SelfReelSpeedCmS = 60.0f;

	/** While R is held the reel owns your drift: your velocity turns toward the reel's (along the line, at the reel speed)
	 *  at this rate (1/s). Higher = less swing round the hull's edges and no overshoot past the door; 0 = the old "at least
	 *  the reel speed inward" with no steering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", ClampMax = "20"))
	float SelfReelSteerPerSecond = 4.0f;

	/** Self-reel slows down over the last this much of the line to the door (and, inside, to the D-ring) (cm)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", Units = "Centimeters"))
	float SelfReelBrakeCm = 200.0f;

	/** ... down to this share of SelfReelSpeedCmS at the door itself (it never stops short). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0.05", ClampMax = "1"))
	float SelfReelArriveFraction = 0.35f;

	/** The arrival auto reel-in (nav Docking): rails ignored, at this speed (cm/s). Plan: 300. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float ArrivalReelSpeedCmS = 300.0f;

	/** On a rail, the crank pulls an unbraced spacewalker off once the line is this much shorter than their distance (cm).
	 *  A braced one holds on and the crank stalls ("LINE JAMMED"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", Units = "Centimeters"))
	float RailPullOffSlackCm = 10.0f;

	/** Hold Use on the D-ring this long (s) to clip on or unclip. Plan: 1 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "0", Units = "Seconds"))
	float ClipHoldSeconds = 1.0f;

	/** Further past the line's end than this (cm) is a teleport or a bug, not the line: logged as a warning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tether", meta = (ClampMin = "50", Units = "Centimeters"))
	float TetherMaxOvershootCm = 500.0f;

	// ---- Cosmetic cable ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cable", meta = (ClampMin = "0.5", Units = "Centimeters"))
	float CableThicknessCm = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cable", meta = (ClampMin = "2", ClampMax = "48"))
	int32 CableSegments = 16;

	/** The cable sags by its slack (line limit minus distance), at most this much (cm). A wrapped line's sag rests on the hull
	 *  (it never dips into the skin or the fin). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cable", meta = (ClampMin = "0", Units = "Centimeters"))
	float CableMaxSagCm = 80.0f;

	/** The spacewalker never sees the last this much of their own line (cm from the backpack): it would cross the bottom
	 *  of their view as a wide band. Everyone else sees the whole line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cable", meta = (ClampMin = "0", ClampMax = "500", Units = "Centimeters"))
	float CableOwnerHideCm = 150.0f;

	// ---- Hatch and suit ----

	/** Crossing the open outer hatch: the capsule centre this far past the hatch plane (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch", meta = (ClampMin = "0", Units = "Centimeters"))
	float HatchExitDepthCm = 10.0f;

	/** ... and within this distance of the hatch centre across the plane (cm) puts you into EVA_Float; also the airlock's
	 *  crate-overboard crossing test. Ship layout pass: the hatch is the rear cargo door, a 180 x 230 opening, so this
	 *  covers its corners (half diagonal 146) plus a little; the door frame itself keeps pawns inside the opening. (F6a's
	 *  side hatch was r 100 with 120.) The exit depth and the room box ending short of the plane leave a band that stops a
	 *  pawn in the doorway from flipping between floating and walking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch", meta = (ClampMin = "30", Units = "Centimeters"))
	float HatchCrossRadiusCm = 150.0f;

	// ---- Stage 11: the door funnel. Floating back in toward the open rear door, a person's sideways (and up-down) drift
	//      is steered onto the door's axis so they arrive centred, and slowed while still off-centre close to the frame,
	//      instead of snagging on the sill or the frame. Crew (predicted, in the float move) and passengers (server). ----

	/** Active this far outside the door plane (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "0", Units = "Centimeters"))
	float DoorFunnelDepthCm = 250.0f;

	/** ... and within this distance of the door's axis (cm; 0 = off). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "0", Units = "Centimeters"))
	float DoorFunnelRadiusCm = 260.0f;

	/** Only for someone coming in at least this fast (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "0"))
	float DoorFunnelMinInwardCmS = 10.0f;

	/** How fast the sideways drift turns to the one that centres them by the plane (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "0"))
	float DoorFunnelSteerPerSecond = 5.0f;

	/** The centring drift's top speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "0"))
	float DoorFunnelMaxLateralCmS = 150.0f;

	/** Centred = within this of the axis (cm): the capsule clears the 180 x 230 opening (230/2 - 88 = 27 up and down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "5", Units = "Centimeters"))
	float DoorFunnelPassRadiusCm = 25.0f;

	/** Not yet centred within this of the plane (cm): the inward speed is held to DoorFunnelSlowInwardCmS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "0", Units = "Centimeters"))
	float DoorFunnelSlowDepthCm = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door funnel", meta = (ClampMin = "0"))
	float DoorFunnelSlowInwardCmS = 40.0f;

	/** Self-reel from just aft of the door: the pull aims ReelClearCm out in front of the door, fading in from this far
	 *  off the door's centre (cm). (The wrap round the hull itself is the Hull wrap section below.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch", meta = (ClampMin = "20", Units = "Centimeters"))
	float HatchWrapRadiusCm = 100.0f;

	/** The hull's outside section for the tether wrap (ship layout, Docs/Art/ShipLayout_Brief.md "The tube profile"), in
	 *  hull-frame cm: walls at +-HullHalfWidthCm from HullFlankBottomZCm up to the arc centre, an arc round
	 *  (0, HullArcCentreZCm) to the crown, a chine HullChineInsetCm in to the flat belly at HullBellyZCm. HatchCentreZCm is
	 *  the hatch centre's height in the same frame (the rear door leaf's middle). The line from the hatch to a spacewalker
	 *  forward of the aft face goes across the aft face to its edge and then along this prism's outside, never through it.
	 *  HullSkinStandoffCm keeps the drawn line just off the skin. The prism runs to HullPrismLengthCm, then narrows along
	 *  HullConeStations; the fin (HullFinOutlineHf) is an obstacle on top. The wings, pods, mast and engine bell are not in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (ClampMin = "10", Units = "Centimeters"))
	float HullHalfWidthCm = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HullArcCentreZCm = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HullFlankBottomZCm = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HullBellyZCm = -20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (ClampMin = "0", Units = "Centimeters"))
	float HullChineInsetCm = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HatchCentreZCm = 115.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (ClampMin = "0", Units = "Centimeters"))
	float HullSkinStandoffCm = 10.0f;

	/** The section is the real hull up to this HF X (cm; the cone starts at HF X 2050 since the cabin refit, 1850 before).
	 *  A spacewalker inside the section
	 *  short of it is in the doorway or the ship (straight to the D-ring); further forward, along the cone (HullConeStations),
	 *  the line still wraps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (ClampMin = "0", Units = "Centimeters"))
	float HullPrismLengthCm = 2050.0f;

	/** The hatch plane's HF X (cm; the rear door leaf's middle, world Y -403 with the ship at the origin). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HatchHfXCm = 3.0f;

	/** The aft skin's outer face, HF X (cm; world Y -390). The line leaves the door straight aft and runs across the aft
	 *  face HullSkinStandoffCm behind this, never in the hatch plane (which is inside the skin). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HullAftSkinHfXCm = -10.0f;

	/** The nose cone's outside, aft to fore, from the prism's end (HullPrismLengthCm) to the tip (the last station). The
	 *  wrap section shrinks to fit between them, so a line along the cone (the nose JobPoint) stays outside it. Empty: the
	 *  prism runs on unchanged. Defaults from Docs/Art/ShipLayout_Brief.md (cone stations; tip sphere r 25 at HF X 2520),
	 *  moved +200 cm with the nose for the cabin refit (Docs/ShipLayout_Plan.md 19.1: cone joint 2050, tip about 2750).
	 *  C4 fix: the wrap section is the hull's (round crown) scaled, but the cone's stations are superellipses (exponent 2.5,
	 *  widest at 45 % of the height) whose upper shoulders stood up to 10 cm OUTSIDE the brief's numbers at HF X 2100-2400
	 *  (the line cut the cone at HF X 2127-2150, Z 240). These are fitted to SM_ShipExt_NoseCone's own profile
	 *  (Art/FirstPlayable/build_ship.py cone_free, placed NOSE_DX 200 forward) so the section clears the skin by at least
	 *  10 cm everywhere from HF X 2060 to the tip, standoff included: wider and taller than the mesh's numbers, on purpose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap")
	TArray<FEvaHullStation> HullConeStations = {
		FEvaHullStation(2100.0f, 389.0f, -26.0f, 243.0f),
		FEvaHullStation(2150.0f, 381.0f, -26.0f, 239.0f),
		FEvaHullStation(2200.0f, 350.0f, -24.0f, 238.0f),
		FEvaHullStation(2250.0f, 319.0f, -26.0f, 237.0f),
		FEvaHullStation(2300.0f, 277.0f, -26.0f, 234.0f),
		FEvaHullStation(2350.0f, 226.0f, -24.0f, 225.0f),
		FEvaHullStation(2400.0f, 176.0f, -27.0f, 216.0f),
		FEvaHullStation(2475.0f, 114.0f, -20.0f, 204.0f),
		FEvaHullStation(2550.0f, 92.0f, -10.0f, 172.0f),
		FEvaHullStation(2600.0f, 80.0f, -5.0f, 134.0f),
		FEvaHullStation(2650.0f, 72.0f, 4.0f, 94.0f),
		FEvaHullStation(2700.0f, 62.0f, 8.0f, 51.0f),
		FEvaHullStation(2725.0f, 65.0f, -5.0f, 35.0f),
		FEvaHullStation(2745.0f, 40.0f, 21.0f, 10.0f) };

	/** The tail fin on the crown's centre line, its outline in HF (X, Z) cm (SM_ShipExt_Fin: root X 0-400, tip chord X 20-140
	 *  at Z 590), and its half thickness. A wrapped line that would cut through it goes over its rim instead. Fewer than 3
	 *  points: no fin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap")
	TArray<FVector2D> HullFinOutlineHf = { FVector2D(0.0, 365.0), FVector2D(400.0, 365.0), FVector2D(140.0, 590.0), FVector2D(20.0, 590.0) };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (ClampMin = "0", Units = "Centimeters"))
	float HullFinHalfThicknessCm = 7.0f;

	/** The Rock-Buster pillbox (when UPG_Pillbox is fitted; the low roof cap before it was never in the wrap): its collar
	 *  and dome as a second obstacle on the crown, a profile in the turret frame's (X, Z) cm (Docs/Art/Pillbox_Brief.md:
	 *  the collar skirt r 94 from -22 to +12, the band r 80 to +28, the glass dome r 66 to the top at +94) at the turret
	 *  origin HF (HullPillboxHfXCm, HullPillboxHfZCm), HullPillboxHalfWidthCm across. A line that would cut it goes over
	 *  its top or round its side. The barrels are not in it (they turn with the aim and never block a pawn either). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap")
	TArray<FVector2D> HullPillboxOutlineTf = { FVector2D(-94.0, -22.0), FVector2D(94.0, -22.0), FVector2D(94.0, 12.0), FVector2D(80.0, 28.0),
		FVector2D(47.0, 75.0), FVector2D(0.0, 94.0), FVector2D(-47.0, 75.0), FVector2D(-80.0, 28.0), FVector2D(-94.0, 12.0) };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HullPillboxHfXCm = 1500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (Units = "Centimeters"))
	float HullPillboxHfZCm = 370.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (ClampMin = "0", Units = "Centimeters"))
	float HullPillboxHalfWidthCm = 94.0f;

	/** The rim the line goes over sits this far outside the pillbox's test outline (cm, on top of the standoff). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch|Hull wrap", meta = (ClampMin = "0", Units = "Centimeters"))
	float HullPillboxRimClearCm = 3.0f;

	/** Self-reel (R) from behind the hatch plane or well off to the side of the door: first out to this far behind the
	 *  aft face (cm), then in to the door, so the reel never pins you against the hull or the aft face's edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch", meta = (ClampMin = "0", Units = "Centimeters"))
	float HatchReelClearCm = 100.0f;

	/** Walk speed while suited when the suit component does not say (gameplay's UEvaSuitComponent wins). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hatch", meta = (ClampMin = "0.1", ClampMax = "1"))
	float FallbackSuitWalkMultiplier = 0.8f;

	// ---- Network (server validation of the predicted move) ----

	/** Server: a client's felt push (sent with each move) is accepted within the range the server's own had over the
	 *  last round trip + NetValidationExtraSeconds, widened by this much (cm/s^2) plus this share of its size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network", meta = (ClampMin = "0"))
	float FeltToleranceCmS2 = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network", meta = (ClampMin = "0", ClampMax = "1"))
	float FeltToleranceFraction = 0.15f;

	/** Server: a client's tether limit is accepted within this (cm) of the server's over the same window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network", meta = (ClampMin = "0", Units = "Centimeters"))
	float TetherLimitToleranceCm = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network", meta = (ClampMin = "0", Units = "Seconds"))
	float NetValidationExtraSeconds = 0.35f;

	/** Server: a client may puff with this little budget left (a puff) when the two clocks drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network", meta = (ClampMin = "0", ClampMax = "1"))
	float PuffServerSlack = 0.35f;

	/** Server: after the suit goes on or off, the client's moves may still use the old walk speed this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network", meta = (ClampMin = "0.1", Units = "Seconds"))
	float SuitGraceSeconds = 1.0f;
};

/**
 *  The F6b outside jobs' physics feel (Docs/EVA_Plan.md "The outside jobs (F6b)", "F6b build split and interface"):
 *  tool lanyards, the hull plate's snap and drift, the antenna dish on its cable, the pod creak and the junk tumble.
 *  The job rules and the snap distance and angle are gameplay's (FEvaJobTuning on the mission template); these are how
 *  it moves. All PLACEHOLDER starting values for playtest. Read with UEvaPhysicsSettings::GetJobTuning().
 */
USTRUCT(BlueprintType)
struct FEvaJobPhysicsTuning
{
	GENERATED_BODY()

	// ---- Tool lanyards (UEvaToolBeltComponent) ----

	/** The lanyard cord: from the belt clip to the tool's Lanyard socket (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "10", Units = "Centimeters"))
	float LanyardLengthCm = 60.0f;

	/** Past the end of the cord, the tool is pulled back at this many cm/s per cm over (1/s). Higher = a stiffer cord. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "0", UIMax = "40"))
	float LanyardPullGain = 12.0f;

	/** Cap on that pull (cm/s, relative to the belt): a dropped tool is taken up calmly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float LanyardMaxPullSpeedCmS = 100.0f;

	/** The belt's speed the cord follows is smoothed over this (s): a remote wearer's moves arriving in a burst (lag)
	 *  would otherwise jerk the tool for a frame or two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Network", meta = (ClampMin = "0", Units = "Seconds"))
	float LanyardBeltSpeedSmoothingSeconds = 0.15f;

	/** Caught at the end of the cord, the tool bounces back with this share of its outward speed (0 dead, 1 full).
	 *  Higher = a livelier, bonkier dangle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "0", ClampMax = "1"))
	float LanyardCatchBounce = 0.3f;

	/** While the cord is taut, the tool's swing round the belt dies away at this rate (1/s). Lower = it swings longer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "0", UIMax = "10"))
	float LanyardSwingDampingPerSecond = 0.6f;

	/** While taut, the tool turns to hang from its cord (its Lanyard end toward the belt) at this rate (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "0", UIMax = "20"))
	float LanyardHangTurnPerSecond = 3.0f;

	/** Spin cap for that turn (degrees/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "30"))
	float LanyardMaxSpinDegS = 360.0f;

	/** Further past the end than this (cm) is a teleport, not a dangle: the server puts the tool back at the belt (logged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "50", Units = "Centimeters"))
	float LanyardTeleportCm = 300.0f;

	/** The belt clip: this socket on any of the pawn's static mesh parts (the suit belt), else BeltOffset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard")
	FName LanyardBeltSocket = TEXT("Clip_R");

	/** The belt clip in the pawn's own space when no part has the socket (cm from the capsule centre: belt height, right
	 *  hip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard")
	FVector LanyardBeltOffset = FVector(8.0f, 16.0f, 0.0f);

	/** Where the cord meets the tool (a socket on the tool's mesh; the tool's pivot without it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard")
	FName LanyardToolSocket = TEXT("Lanyard");

	/** Most tools on one belt (the four outside tools and the wrench). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxLanyardsPerBelt = 5;

	/** Drawn cord: segments of SM_Tool_LanyardCoil (10 cm unscaled, stretched to the span). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Look", meta = (ClampMin = "2", ClampMax = "16"))
	int32 LanyardCordSegments = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Look", meta = (ClampMin = "1", Units = "Centimeters"))
	float LanyardCoilMeshLengthCm = 10.0f;

	/** A bonk on the hull plays when the dangling tool hits something at this speed or more (cm/s, the contact's speed
	 *  change), at most every BonkCooldownSeconds per tool. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Look", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float LanyardBonkMinSpeedCmS = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Look", meta = (ClampMin = "0", Units = "Seconds"))
	float LanyardBonkCooldownSeconds = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Look", meta = (ClampMin = "0", ClampMax = "2"))
	float LanyardBonkVolume = 0.6f;

	/** Owning client: its own dangling tool follows its predicted belt, and server updates within this (cm, plus speed x
	 *  round trip) are skipped, so the dangle does not tug back a ping later. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Network", meta = (ClampMin = "0", Units = "Centimeters"))
	float LanyardOwnerPredictErrorCm = 30.0f;

	/** Server: the wearer moved further than this in one tick (set down at the brake, a reset): the clipped tools come
	 *  along by the same move instead of trailing behind on their cords. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Network", meta = (ClampMin = "10", Units = "Centimeters"))
	float LanyardWearerJumpCm = 100.0f;

	/** Server: extra room (cm) when checking a client's grab hit on a clipped tool. The owner's copy dangles from its
	 *  predicted belt and may sit up to LanyardOwnerPredictErrorCm (plus speed x round trip) from the server's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lanyard|Network", meta = (ClampMin = "0", Units = "Centimeters"))
	float LanyardServerGrabToleranceCm = 45.0f;

	/** Hull plate hold: a held plate stops this far (cm) short of the hull or wall the holder looks at, instead of being
	 *  pressed into it from closer than the hold distance (UGrabbableComponent::SetHoldClearanceCm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "0", Units = "Centimeters"))
	float PlateHoldClearanceCm = 10.0f;

	/** Aimed snap: when the holder's view meets the seat's face within this (cm) of the seat, the snap is more forgiving
	 *  (PlateAimSnapDistanceCm, PlateAimSnapAngleDeg instead of FEvaJobTuning's 40 cm / 30 degrees). Seats from the side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "0", Units = "Centimeters"))
	float PlateAimSnapRadiusCm = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "0", Units = "Centimeters"))
	float PlateAimSnapDistanceCm = 75.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "0", ClampMax = "89", Units = "Degrees"))
	float PlateAimSnapAngleDeg = 60.0f;

	/** A loose plate this far (cm) below the ship's lowest point fell off it: lost in space, back on its rack otherwise
	 *  (docked, on the pad). Once per plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plate", meta = (ClampMin = "100", Units = "Centimeters"))
	float PlateFallLostBelowCm = 3000.0f;

	// ---- Hull plate (the snap distance and angle are FEvaJobTuning's PlateSnapDistanceCm / PlateSnapAngleDeg) ----

	/** Held inside the snap cone this long before it snaps (the nozzle's 0.15 s: a pass-by does not catch). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "Seconds"))
	float PlateSnapHoldSeconds = 0.12f;

	/** The snap: pulled in from this far out along the seat's normal (cm), accelerating over PullSeconds, then settling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "Centimeters"))
	float PlateSnapViaOutCm = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "Seconds"))
	float PlateSnapPullSeconds = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "Seconds"))
	float PlateSnapSettleSeconds = 0.08f;

	/** After a refused or blown-off try, the same plate is not tried again for this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "Seconds"))
	float PlateRetrySeconds = 0.75f;

	/** Blown off a Holed zone: out of the hull at this speed (cm/s), plus a sideways share and a tumble. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float PlateBlowOffSpeedCmS = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", ClampMax = "1"))
	float PlateBlowOffSideFraction = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0"))
	float PlateBlowOffSpinDegS = 120.0f;

	/** Let go outside (or off the seat before the clamps): if it is slower than this, it is nudged away from the ship
	 *  at this speed (cm/s), so a plate never just hangs there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float PlateDriftSpeedCmS = 35.0f;

	/** A loose plate outside drifts this long before it is lost (billed). Grab it back in time and it is not. 0 = lost at
	 *  once (the overboard rules). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull Plate", meta = (ClampMin = "0", Units = "Seconds"))
	float PlateDriftLoseSeconds = 3.0f;

	// ---- Antenna dish (AEvaAntennaMount, AEvaAntennaDish) ----

	/** The cable from the mast to the dish (cm; the hose rule). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "50", Units = "Centimeters"))
	float DishCableLengthCm = 300.0f;

	/** Torn off: it leaves the mast at this speed (cm/s) and spin (degrees/s), and floats out to the end of its cable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float DishTearOffSpeedCmS = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "0"))
	float DishTearOffSpinDegS = 20.0f;

	/** The mast snap: the dish's pivot within this of DishSeat (cm), its up within this of the seat's (degrees), held
	 *  there this long (s). Forgiving on purpose: line it up roughly and push. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "1", Units = "Centimeters"))
	float DishSnapDistanceCm = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "1", ClampMax = "90", Units = "Degrees"))
	float DishSnapAngleDeg = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "0", Units = "Seconds"))
	float DishSnapHoldSeconds = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "0", Units = "Seconds"))
	float DishSnapPullSeconds = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "0", Units = "Seconds"))
	float DishSnapSettleSeconds = 0.12f;

	/** Loose and weightless: a steady pull straight off the mast (cm/s^2, along DishSeat +Z). It drifts the torn-off dish
	 *  out to the end of its cable and makes it hang and swing there like a slow pendulum (period about 2 pi
	 *  sqrt(cable / pull): 20 s at 300 cm and 30). 0 = it just drifts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "0", UIMax = "200"))
	float DishHangAccelCmS2 = 30.0f;

	/** Loose and weightless: the dish's linear damping (the crate's 0.4 stops it within about a metre). Low keeps the
	 *  swing going; its angular damping stays high (heavy to turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dish", meta = (ClampMin = "0", ClampMax = "2"))
	float DishLooseLinearDamping = 0.02f;

	// ---- Thruster pod creak (AEvaThrusterPod) ----

	/** A Broken pod's tip is bent this far at its Kink (degrees), straight at 0 pry, back to 0 as the pry finishes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pod", meta = (ClampMin = "0", ClampMax = "60", Units = "Degrees"))
	float PodBentDeg = 25.0f;

	/** How fast the tip follows the pry back into line (degrees/s) and how fast a hit bends it (degrees/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pod", meta = (ClampMin = "1"))
	float PodStraightenDegS = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pod", meta = (ClampMin = "1"))
	float PodBendDegS = 150.0f;

	/** The wobble while someone pries (degrees, Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pod", meta = (ClampMin = "0", ClampMax = "10", Units = "Degrees"))
	float PodPryWobbleDeg = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pod", meta = (ClampMin = "0", ClampMax = "20"))
	float PodPryWobbleHz = 5.0f;

	/** The bent tip also turns outward by this fraction of the bend (about AEvaThrusterPod::BendOutAxis). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pod", meta = (ClampMin = "0", ClampMax = "2"))
	float PodBendOutFraction = 0.35f;

	// ---- Junk tumble (every machine, cosmetic) ----

	/** A scraped-off junk piece leaves the glass at a speed in this range (cm/s), with this share sideways along its peel
	 *  edge, spinning at this range (degrees/s), for this long, shrinking away over the last ShrinkSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float JunkTumbleMinSpeedCmS = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float JunkTumbleMaxSpeedCmS = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0", ClampMax = "1"))
	float JunkTumbleSideFraction = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0"))
	float JunkTumbleMinSpinDegS = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0"))
	float JunkTumbleMaxSpinDegS = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0.2", Units = "Seconds"))
	float JunkTumbleLifeSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Junk", meta = (ClampMin = "0", Units = "Seconds"))
	float JunkTumbleShrinkSeconds = 0.5f;
};

/** The one FEvaPhysicsTuning: its defaults, overridable from Config/DefaultGame.ini (a plain config object: no extra module). */
UCLASS(Config = Game, DefaultConfig)
class TOTHEMOON_API UEvaPhysicsSettings : public UObject
{
	GENERATED_BODY()

public:

	/** The tuning in use (the class default object's, from config). Any side. */
	static const FEvaPhysicsTuning& GetTuning();

	/** F6b: the outside jobs' physics feel (same config object). Any side. */
	static const FEvaJobPhysicsTuning& GetJobTuning();

	UPROPERTY(Config, EditAnywhere, Category = "EVA")
	FEvaPhysicsTuning Tuning;

	UPROPERTY(Config, EditAnywhere, Category = "EVA")
	FEvaJobPhysicsTuning JobTuning;
};
