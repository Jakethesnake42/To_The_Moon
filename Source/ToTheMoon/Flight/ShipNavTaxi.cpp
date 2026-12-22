// Copyright Epic Games, Inc. All Rights Reserved.

// Earth launch E1: the taxi (Docs/EarthLaunch_Plan.md, "Taxi", "Server and client"). Part of UShipNavComponent.
//
// Server: a kinematic bicycle on the 2D field (not Chaos; the 15 Dec rule: the ship never moves). The mains are the rear
//         axle (the ground pose GroundX/GroundY/GroundHeadingDeg is theirs), the nose wheel steers (WheelbaseM ahead).
//         Fixed 30 Hz steps like the rest of the nav sim, so the result does not depend on the frame rate.
//         The pilot: throttle = speed (idle creeps), yoke left/right (roll, or yaw if larger) = the nose wheel, throttle at
//         zero + yoke pulled back = brake. AUTO: follows the taxi line with the nose wheel (a Stanley controller), slows for
//         the turns (AutoLateralG) and stops at the line's end. Lined up and stopped there: Ascent (the launch sequence's
//         takeoff follows).
// Every machine: AShipExteriorRoot moves the field from the replicated ground pose; the course ball and the debug draw
//         project the nose wheel on the same taxi line (built from the level on every machine).

#include "Flight/ShipNavComponent.h"
#include "Flight/ShipExteriorRoot.h"
#include "Flight/TaxiRoute.h"
#include "Physics/ShipInteriorVolume.h"
#include "Preflight/GibbyGroundComponent.h"
#include "Preflight/LaunchSequenceComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"

namespace TTMShipNavTaxiLocal
{
	constexpr float TaxiGravityMs2 = 9.81f;

	/** The Stanley term's speed softening (m/s): at a crawl the cross-track correction does not saturate. */
	constexpr float TaxiStanleySoftMs = 1.5f;

	/** AUTO steers for the line this far ahead of the nose wheel (s at the current speed): the nose wheel's slew lag. */
	constexpr float TaxiAutoLeadSeconds = 0.4f;

	/** AUTO stops the nose wheel this short of the line's end (m). */
	constexpr float TaxiAutoStopShortM = 0.3f;

	/** AUTO's speed command: lever target = wanted + this x (wanted - speed). */
	constexpr float TaxiAutoSpeedGain = 1.5f;

	/** AUTO never brakes harder than this share over AutoDecelMs2. */
	constexpr float TaxiAutoBrakeMargin = 1.25f;

	/** A pilot (or AUTO back from a rejoin) may line up anywhere from LineUpToleranceM short of the line's end to this
	 *  far past it, on the runway. */
	constexpr float TaxiLineUpPastEndM = 150.0f;

	/** The windowed projection is trusted this close to the line (m); further off, or behind the progress, the whole line
	 *  ahead of the progress is searched. */
	constexpr float TaxiTrackLocalMaxCrossM = 15.0f;

	/** The track may fall this far behind the ship's furthest progress (m): the nose wheel swinging through a corner. */
	constexpr float TaxiTrackBackSlackM = 10.0f;

	/** AUTO rejoins when facing more than this off the line (deg; a normal corner peaks near 24), and follows the line
	 *  again once within half AutoRejoinCrossM and this. */
	constexpr float TaxiRejoinHeadingDeg = 60.0f;
	constexpr float TaxiRejoinDoneHeadingDeg = 30.0f;

	/** The rejoin aims this far along the line past the nearest point ahead (m). Over twice the mains' tightest turn
	 *  (about 12.5 m), so the aim point is never inside the turning circle and AUTO cannot orbit it. */
	constexpr float TaxiRejoinLeadM = 40.0f;

	/** The yoke takeover: AUTO's nose wheel is held at most this long (s), so a small tap that takes the controls does
	 *  not steer. The hold lets go at once when the yoke comes back to centre (under TaxiTakeoverCentreInput) or is pushed
	 *  past TaxiTakeoverDeliberateInput (the pilot means it). Only a yoke takeover holds; the AUTO button never does. */
	constexpr float TaxiTakeoverGraceSeconds = 0.6f;
	constexpr float TaxiTakeoverCentreInput = 0.1f;
	constexpr float TaxiTakeoverDeliberateInput = 0.5f;

	/** After the backstop (AUTO for good), the taxi ends if AUTO has not lined up by the hard limit: the nav skips the
	 *  rest of the ground (ServerSkipGround) and logs it, so a launch always ends. The limit is the time AUTO needs for the
	 *  rest of the line (distance left, plus twice the distance off it and a rejoin's worth, over AutoSpeedMs, times the
	 *  slack: AUTO averages about 5.1 m/s at 6 with the turns and the stop), plus this margin (s). */
	constexpr double TaxiBackstopEndSeconds = 60.0;
	constexpr float TaxiHardLimitRejoinM = 60.0f;
	constexpr float TaxiHardLimitSlack = 1.5f;

#if !UE_BUILD_SHIPPING
	/** Tests: a shorter backstop (s) than the tuning's; 0 = the tuning's. */
	static TAutoConsoleVariable<float> CVarTaxiBackstopOverride(
		TEXT("ttm.Taxi.BackstopOverride"), 0.0f,
		TEXT("Debug: the taxi backstop (s) instead of FShipTaxiTuning::BackstopSeconds; 0 = the tuning's."));
#endif

	float TaxiBackstopSeconds(const FShipTaxiTuning& T)
	{
#if !UE_BUILD_SHIPPING
		const float Override = CVarTaxiBackstopOverride.GetValueOnGameThread();
		if (Override > 0.0f)
		{
			return Override;
		}
#endif
		return T.BackstopSeconds;
	}

#if !UE_BUILD_SHIPPING
	/** Tests: how long after StoppedAtHoldShort the nav clears itself when nobody listens to OnTaxiEvent (s); < 0 never. */
	static TAutoConsoleVariable<float> CVarTaxiTowerlessClear(
		TEXT("ttm.Taxi.TowerlessClearSeconds"), 3.0f,
		TEXT("Earth launch E3: with no tower (no UGibbyGroundComponent on the game state), the nav clears the takeoff itself this long (s) after stopping at the hold-short bar; < 0 = never (AUTO waits for SetTakeoffClearance)."));
#endif

	/** No tower (no Gibby Ground): the nav clears itself this long after the stop at the bar (s; < 0 never). */
	float TaxiTowerlessClearSeconds()
	{
#if !UE_BUILD_SHIPPING
		return CVarTaxiTowerlessClear.GetValueOnGameThread();
#else
		return 3.0f;
#endif
	}

	/** E3 geometry: the mains sit this far either side of the centreline (m; the gear at +-195 cm). */
	constexpr float TaxiMainsHalfTrackM = 1.95f;

	/** E3: under this (m/s) within HoldShortStopWindowM of the bar counts as stopped there. */
	constexpr float TaxiHoldShortStoppedMs = 0.3f;

	/** E4 fix (AUTO overran the bar after a late takeover): uncleared, AUTO checks every step whether its gentle brake
	 *  (TaxiAutoBrakeMargin x AutoDecelMs2) still stops the nose wheel this far short of the bar (m). Needing more than
	 *  TaxiHardStopShare of it, it brakes as hard as it must, up to the full brake (BrakeDecelMs2), with this margin. */
	constexpr float TaxiHardStopShortM = 0.2f;
	constexpr float TaxiHardStopShare = 1.5f;	// AUTO's own approach touches about 1.2 (its profile lags)
	/** AUTO braking over this share of its gentle limit counts as a hard stop (the cabin feels it, AUTO may kick). */
	constexpr float TaxiHardStopFeltShare = 1.3f;
	constexpr float TaxiHardStopBrakeMargin = 1.2f;
	/** Under this (m/s) the gentle brake always does (AUTO's own approach ends slow). */
	constexpr float TaxiHardStopMinSpeedMs = 1.0f;
	/** Hard braking within this (s) of the last counts as the same hard stop. */
	constexpr double TaxiHardStopEpisodeSeconds = 1.0;
	/** E4 2P fix: between the gentle limit and the hard stop, AUTO brakes firmly for its own stop point (v^2 / 2d, with this
	 *  margin), as early as the gentle profile is not enough, and under the line the cabin feels (TaxiHardStopFeltShare). */
	constexpr float TaxiFirmBrakeMargin = 1.1f;
	constexpr float TaxiFirmBrakeFeltRoom = 0.97f;

	/** An AUTO overrun: stopped past the bar, it waits this long (s; or the clearance) and then lines up. */
	constexpr double TaxiOverrunWaitSeconds = 3.0;

	/** E3: the hard turn / hard stop kick is at least this (cm/s): over half of the volume's MotionImpulseKickReferenceCmS
	 *  (80), so it is a Kick of strength 0.5+ and throws unbelted passengers (ThrowMinJoltStrength 0.5). Grass bumps
	 *  (vertical, strength 0) and seam ticks (camera only) stay under it: they only rattle. */
	constexpr float TaxiTurnKickMinCmS = 45.0f;

	/** E3: all wheels back on the tarmac this long (s) before LeftGrass (an edge wheel would flicker every step). */
	constexpr double TaxiGrassLeaveSeconds = 0.5;

	/** E3: camera jolts (1 = a full launch jolt): an edge post going under a wheel, a grass bump at GrassMaxSpeedMs. */
	constexpr float TaxiPostHitJolt = 0.35f;
	constexpr float TaxiGrassBumpJolt = 0.2f;

	/** E3: TaxiStats.EventLog stops growing here (characters). */
	constexpr int32 TaxiEventLogMaxChars = 1500;

	/** The rejoin aim stays at least this far from the mains (m): over twice the mains' tightest turn radius. */
	constexpr float TaxiRejoinMinAimDistanceM = 30.0f;

	/** The stray hold's brake (share of BrakeDecelMs2): about 1 m/s^2, a gentle stop. */
	constexpr float TaxiStrayHoldBrake = 0.35f;

	/** A pilot input under this on the yoke's steering and the lever counts as hands off (the stray hold). */
	constexpr float TaxiIdleInput = 0.05f;

	/** Once on, the stray hold lets go only for this much steering, or the lever this much above where it was when the
	 *  hold engaged (hysteresis: a lever left part-open, or a pilot's packets coming and going, flapped it every 0.2-1 s
	 *  in Jake's dome T1 playtest). AUTO taking over always ends it. */
	constexpr float TaxiStrayReleaseInput = 0.1f;

	const TCHAR* TaxiOnOff(bool b) { return b ? TEXT("on") : TEXT("off"); }

	/** The most nose wheel allowed at Speed (deg): the lock (MinTurnRadiusM), and narrower when fast (MaxLateralG). */
	float TaxiMaxWheelDeg(const FShipTaxiTuning& T, float Speed)
	{
		const float LockTan = T.WheelbaseM / T.MinTurnRadiusM;
		const float SpeedSq = Speed * Speed;
		const float LateralTan = SpeedSq > 1.e-3f ? T.WheelbaseM * T.MaxLateralG * TaxiGravityMs2 / SpeedSq : LockTan;
		return FMath::RadiansToDegrees(FMath::Atan(FMath::Min(LockTan, LateralTan)));
	}

	/** Field position of the nose wheel. */
	FVector2D TaxiNoseWheel(const FShipNavNetState& State, float WheelbaseM)
	{
		const float Rad = FMath::DegreesToRadians(State.GroundHeadingDeg);
		return FVector2D(State.GroundX, State.GroundY) + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * WheelbaseM;
	}

	/** The world to run a server command in: the given one if it has authority, else the first server world (PIE). */
	UWorld* TaxiServerWorld(UWorld* Given)
	{
		if (Given && Given->GetNetMode() != NM_Client)
		{
			return Given;
		}
		if (GEngine)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* World = Context.World();
				if (World && World->IsGameWorld() && World->GetNetMode() != NM_Client)
				{
					return World;
				}
			}
		}
		return nullptr;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: start, skip, finish

const FShipTaxiRoute* UShipNavComponent::GetTaxiRoute() const
{
	const AShipExteriorRoot* Root = AShipExteriorRoot::Get(this);
	const FShipTaxiRoute* Route = Root ? &Root->GetTaxiRoute() : nullptr;
	return Route && Route->IsValid() ? Route : nullptr;
}

bool UShipNavComponent::CanGroundLaunch() const
{
	const AShipExteriorRoot* Root = AShipExteriorRoot::Get(this);
	return ActiveTuning.Taxi.bGroundLaunch && Root && Root->HasGroundField() && GetTaxiRoute() != nullptr;
}

void UShipNavComponent::StartTaxi(const TCHAR* Why)
{
	EnterMode(EShipNavMode::Taxi, Why);
	Sim.Speed = 0.0f;
	Sim.Throttle = Sim.ThrottleLever = 0.0f;
	Sim.YawRate = Sim.PitchRate = Sim.RollRate = 0.0f;
	Sim.NoseWheelDeg = 0.0f;
	Sim.TaxiBrake = 0.0f;
	TaxiStats = FShipTaxiStats();
	TaxiStats.StartServerTime = GetServerNow();
	TaxiRouteHint = -1;
	bTaxiAutoLastStep = Sim.bAutopilot;
	bTaxiTakeoverHold = false;
	TaxiTakeoverAt = -1.0;
	TaxiTakeoverWheelDeg = 0.0f;
	bTakeoffCleared = false;
	TaxiOnTarmacSince = -1.0;
	TaxiNextGrassBumpAt = 0.0;
	TaxiNextSeamOdometerM = ActiveTuning.Taxi.SeamSpacingM;
	bTaxiTurnKickArmed = true;
	Sim.bOnGrass = false;

	const FShipTaxiRoute* Route = GetTaxiRoute();
	if (Route)
	{
		UpdateTaxiTrack(*Route);
		TaxiStats.MinAlongSinceAutoM = TaxiStats.LastAlongM;
	}
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi starts (%s): line %s, %.0f m, hold short at %.0f m; nose wheel %.1f m along, %+.1f m off the line; AUTO %s."),
		Why, Route ? *Route->Source : TEXT("none"), Route ? Route->GetLength() : 0.0f, Route ? Route->HoldShortAlongM : -1.0f,
		TaxiStats.LastAlongM, TaxiStats.LastCrossM, TTMShipNavTaxiLocal::TaxiOnOff(Sim.bAutopilot));
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UShipNavComponent::ServerSkipGround(const TCHAR* Why)
{
	if (!HasServerAuthority())
	{
		return;
	}
	if (Sim.Mode == EShipNavMode::Taxi)
	{
		FinishTaxi(Why);
	}
	else if (Sim.Mode == EShipNavMode::TakeoffRoll || Sim.Mode == EShipNavMode::Climb)
	{
		// E4: LaunchNow (or a test) during the roll or the climb: straight on to Ascent
		FinishGroundLaunch(Why);
	}
	else if (Sim.Mode == EShipNavMode::Parked)
	{
		// The Launch phase change has not reached the nav yet: it goes straight to the climb then
		bSkipGroundPending = true;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Ground skipped (%s): the Launch goes straight to Ascent."), Why);
	}
}

bool UShipNavComponent::DebugStartTaxi(const TCHAR* Why)
{
	if (!HasServerAuthority() || Sim.Mode != EShipNavMode::Parked || !GetTaxiRoute())
	{
		return false;
	}
	StartTaxi(Why);
	return true;
}

void UShipNavComponent::FinishTaxi(const TCHAR* Why, bool bToRoll)
{
	TaxiStats.EndServerTime = GetServerNow();
	TaxiStats.EndReason = Why;
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi done (%s) after %.1f s, %.0f m: top speed %.1f m/s, nose wheel off the line at most %.2f m, sideways push at most %.2f g, brake at most %.2f g; field (%.1f, %.1f) m heading %+.1f deg, %.1f m along, %+.2f m across, %+.1f deg off the line%s."),
		Why, TaxiStats.EndServerTime - TaxiStats.StartServerTime, TaxiStats.OdometerM, TaxiStats.MaxSpeedMs, TaxiStats.MaxCrossM,
		TaxiStats.MaxLateralMs2 / TTMShipNavTaxiLocal::TaxiGravityMs2, TaxiStats.MaxBrakeMs2 / TTMShipNavTaxiLocal::TaxiGravityMs2,
		Sim.GroundX, Sim.GroundY, Sim.GroundHeadingDeg, TaxiStats.LastAlongM, TaxiStats.LastCrossM, TaxiStats.LastHeadingErrDeg,
		TaxiStats.bBackstop ? TEXT(" (AUTO took over at the backstop)") : TEXT(""));

	// The field stays where the ship stopped (the ground pose is kept); the roll (or the climb) starts from a standstill
	Sim.bOnGrass = false;
	Sim.Speed = 0.0f;
	Sim.YawRate = 0.0f;
	Sim.TaxiBrake = 0.0f;
	if (bToRoll)
	{
		StartTakeoffRoll(Why);
		return;
	}
	EnterMode(EShipNavMode::Ascent, Why);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the step

void UShipNavComponent::UpdateTaxiTrack(const FShipTaxiRoute& Route)
{
	using namespace TTMShipNavTaxiLocal;
	const FShipTaxiTuning& T = ActiveTuning.Taxi;
	const FVector2D Nose = TaxiNoseWheel(Sim, T.WheelbaseM);

	// Near the line and not behind the progress: the cheap windowed projection. Anything else (far off, the first step,
	// wandered back): the nearest point of the line ahead of the progress, never the extension before the line's start.
	const float Floor = FMath::Max(TaxiStats.ProgressM - TaxiTrackBackSlackM, 0.0f);
	float Along = 0.0f;
	float Cross = 0.0f;
	int32 Hint = TaxiRouteHint >= 0 ? Route.Project(Nose, TaxiRouteHint, Along, Cross) : -1;
	if (Hint < 0 || Along < Floor || FMath::Abs(Cross) > TaxiTrackLocalMaxCrossM)
	{
		Hint = Route.ProjectAhead(Nose, Floor, Along, Cross);
	}
	TaxiRouteHint = Hint;

	float LineHeading = 0.0f;
	Route.GetPointAt(Along, &LineHeading);
	TaxiStats.LastAlongM = Along;
	TaxiStats.LastCrossM = Cross;
	TaxiStats.LastHeadingErrDeg = FMath::FindDeltaAngleDegrees(LineHeading, Sim.GroundHeadingDeg);
	TaxiStats.MinAlongSinceAutoM = FMath::Min(TaxiStats.MinAlongSinceAutoM, Along);
	// Progress only counts on the line, facing along it
	if (FMath::Abs(Cross) <= T.AutoRejoinCrossM && FMath::Abs(TaxiStats.LastHeadingErrDeg) <= TaxiRejoinHeadingDeg)
	{
		TaxiStats.ProgressM = FMath::Max(TaxiStats.ProgressM, Along);
	}
}

void UShipNavComponent::ComputeTaxiAutoInput(const FShipTaxiRoute& Route, float& OutSteer, float& OutLever, float& OutBrake) const
{
	using namespace TTMShipNavTaxiLocal;
	const FShipTaxiTuning& T = ActiveTuning.Taxi;
	const float Speed = Sim.Speed;
	const float Along = TaxiStats.LastAlongM;
	const float Length = Route.GetLength();

	float WantWheel = 0.0f;
	if (TaxiStats.bRejoining)
	{
		// Rejoin: pure pursuit from the mains to a point on the line ahead (TaxiStats.RejoinAimAlongM); aim behind the
		// ship's side (facing away): full lock toward it, the turn-around
		const FVector2D Aim = Route.GetPointAt(TaxiStats.RejoinAimAlongM);
		const FVector2D ToAim = Aim - FVector2D(Sim.GroundX, Sim.GroundY);
		const float AimDistance = FMath::Max(static_cast<float>(ToAim.Size()), 1.0f);
		const float Alpha = FMath::FindDeltaAngleDegrees(Sim.GroundHeadingDeg, FMath::RadiansToDegrees(FMath::Atan2(ToAim.Y, ToAim.X)));
		WantWheel = FMath::Abs(Alpha) >= 90.0f ? FMath::Sign(Alpha) * 90.0f
			: FMath::RadiansToDegrees(FMath::Atan(2.0f * T.WheelbaseM * FMath::Sin(FMath::DegreesToRadians(Alpha)) / AimDistance));
	}
	else
	{
		// Steering: the nose wheel to the line's heading a little ahead, plus the cross-track pull back (Stanley)
		float LineHeading = 0.0f;
		Route.GetPointAt(Along + Speed * TaxiAutoLeadSeconds, &LineHeading);
		const float HeadingTerm = FMath::FindDeltaAngleDegrees(Sim.GroundHeadingDeg, LineHeading);
		const float CrossTerm = FMath::RadiansToDegrees(FMath::Atan2(-T.AutoLineGain * TaxiStats.LastCrossM, Speed + TaxiStanleySoftMs));
		WantWheel = HeadingTerm + CrossTerm;
	}
	const float MaxWheel = FMath::Max(TaxiMaxWheelDeg(T, Speed), 1.0f);
	OutSteer = FMath::Clamp(WantWheel / MaxWheel, -1.0f, 1.0f);

	// Speed: AutoSpeedMs, slower for the turns ahead (the mains' radius, AutoLateralG), stopping at the line's end
	const float LateralMs2 = T.AutoLateralG * TaxiGravityMs2;
	const float Decel = T.AutoDecelMs2;
	float Want = T.AutoSpeedMs;
	const float LookAhead = T.AutoSpeedMs * T.AutoSpeedMs / (2.0f * Decel) + 10.0f;
	for (float Ahead = 0.0f; Ahead <= LookAhead; Ahead += 2.0f)
	{
		float Curvature = 0.0f;
		Route.GetPointAt(Along + Ahead, nullptr, &Curvature);
		const float AbsCurvature = FMath::Abs(Curvature);
		if (AbsCurvature < 1.e-4f)
		{
			continue;
		}
		// The nose wheel runs on the line's radius R; the mains on sqrt(R^2 - L^2), tighter
		const float LineRadius = 1.0f / AbsCurvature;
		const float MainsRadius = FMath::Sqrt(FMath::Max(LineRadius * LineRadius - T.WheelbaseM * T.WheelbaseM, 4.0f));
		const float TurnSpeed = FMath::Sqrt(LateralMs2 * MainsRadius);
		Want = FMath::Min(Want, FMath::Sqrt(TurnSpeed * TurnSpeed + 2.0f * Decel * Ahead));
	}
	// E3: not cleared, AUTO stops with the nose wheel HoldShortAutoGapM before the hold-short bar and waits there
	const bool bHoldShort = !bTakeoffCleared && !TaxiStats.bCrossedHoldShort && Route.HoldShortAlongM > 0.0f && Along < Route.HoldShortAlongM;
	const float ToBar = Route.HoldShortAlongM - T.HoldShortAutoGapM - Along;
	if (bHoldShort)
	{
		Want = FMath::Min(Want, FMath::Sqrt(2.0f * Decel * FMath::Max(ToBar, 0.0f)));
	}
	const float ToStop = Length - TaxiAutoStopShortM - Along;
	if (!TaxiStats.bRejoining)
	{
		Want = FMath::Min(Want, FMath::Sqrt(2.0f * Decel * FMath::Max(ToStop, 0.0f)));
	}
	else
	{
		// No stop at the line's end while rejoining (the rejoin may come back to the line past it, on the runway)
		// Rejoining: slow, and slower in the turn (the mains' radius for the lock it has or wants, AutoLateralG)
		const float TurnWheelDeg = FMath::Min(FMath::Max(FMath::Abs(Sim.NoseWheelDeg), FMath::Abs(OutSteer) * MaxWheel), 89.0f);
		const float TurnTan = FMath::Tan(FMath::DegreesToRadians(TurnWheelDeg));
		const float TurnSpeed = TurnTan > 1.e-3f ? FMath::Sqrt(LateralMs2 * T.WheelbaseM / TurnTan) : T.AutoRejoinSpeedMs;
		Want = FMath::Min(Want, FMath::Min(T.AutoRejoinSpeedMs, FMath::Max(TurnSpeed, 1.5f)));
	}

	OutLever = 0.0f;
	OutBrake = 0.0f;
	// E4 fix: an AUTO overrun stops as soon as it can past the bar and waits a moment (UpdateTaxiGround lets it go)
	if (TaxiStats.bAutoOverrun && !TaxiStats.bOverrunReleased && !bTakeoffCleared)
	{
		OutBrake = 1.0f;
		return;
	}
	// E4 fix: too fast for the gentle stop (AUTO back on late, the throttle still spooled up): brake as hard as it takes,
	// up to the full brake. Closed loop, every step, so it also catches the engine winding down.
	if (bHoldShort)
	{
		// Can the gentle brake still stop her at AUTO's own stop point (HoldShortAutoGapM before the bar)? If not, brake
		// for the bar itself (TaxiHardStopShortM short of it), as hard as that takes
		const float GentleMs2 = TaxiAutoBrakeMargin * Decel;
		const float NeedGentleMs2 = Speed * Speed / (2.0f * FMath::Max(ToBar, 0.05f));
		if (Speed > TaxiHardStopMinSpeedMs && NeedGentleMs2 > TaxiHardStopShare * GentleMs2)
		{
			const float RoomM = FMath::Max(Route.HoldShortAlongM - TaxiHardStopShortM - Along, 0.05f);
			const float NeedMs2 = Speed * Speed / (2.0f * RoomM);
			OutBrake = FMath::Clamp(NeedMs2 * TaxiHardStopBrakeMargin / T.BrakeDecelMs2, GentleMs2 / T.BrakeDecelMs2, 1.0f);
			return;
		}
		// Faster than the gentle profile allows but not a hard stop yet (AUTO came on early enough): brake for the stop
		// point now, a little firmer than the gentle limit, so she reaches the bar slowly instead of running into the hard stop
		if (Speed > TaxiHardStopMinSpeedMs && NeedGentleMs2 > GentleMs2)
		{
			OutBrake = FMath::Clamp(NeedGentleMs2 * TaxiFirmBrakeMargin, GentleMs2, TaxiFirmBrakeFeltRoom * TaxiHardStopFeltShare * GentleMs2) / T.BrakeDecelMs2;
			return;
		}
	}
	if (bHoldShort && ToBar <= 0.05f)
	{
		// At the bar: hold her there until the clearance
		OutBrake = FMath::Min(1.0f, TaxiAutoBrakeMargin * Decel / T.BrakeDecelMs2);
		return;
	}
	if (ToStop <= 0.05f && !TaxiStats.bRejoining)
	{
		// At (or past) the end: hold it there once lined up (well inside the tolerances, so the stop counts); not lined
		// up yet (back from a rejoin), creep on along the runway at idle and straighten up
		const bool bLinedUp = FMath::Abs(TaxiStats.LastCrossM) <= 0.3f * T.LineUpToleranceM
			&& FMath::Abs(TaxiStats.LastHeadingErrDeg) <= 0.3f * T.LineUpToleranceDeg;
		if (bLinedUp || Speed > T.IdleCreepMs + 0.5f)
		{
			OutBrake = FMath::Min(1.0f, TaxiAutoBrakeMargin * Decel / T.BrakeDecelMs2);
		}
		return;
	}
	if (Want >= Speed - 0.2f)
	{
		// Never pull away harder than it brakes (AutoDecelMs2): the hold stays asleep on AUTO
		const float Command = FMath::Min(Want + TaxiAutoSpeedGain * (Want - Speed), Speed + Decel * T.SpeedResponseSeconds);
		OutLever = FMath::Clamp((Command - T.IdleCreepMs) / FMath::Max(T.MaxSpeedMs - T.IdleCreepMs, 0.1f), 0.0f, 1.0f);
		// Under the idle creep the brake holds it back
		if (Want < T.IdleCreepMs && Speed > Want)
		{
			OutBrake = FMath::Clamp((Speed - Want) * 2.0f / T.BrakeDecelMs2, 0.0f, TaxiAutoBrakeMargin * Decel / T.BrakeDecelMs2);
		}
		return;
	}
	// Too fast: roll at idle, and brake if rolling does not slow her enough
	const float Need = (Speed - Want) * 2.0f;
	const float Coast = Speed > T.IdleCreepMs ? FMath::Min(T.CoastDecelMs2, (Speed - T.IdleCreepMs) / T.SpeedResponseSeconds) : 0.0f;
	if (Need > Coast)
	{
		OutBrake = FMath::Clamp(Need / T.BrakeDecelMs2, 0.0f, TaxiAutoBrakeMargin * Decel / T.BrakeDecelMs2);
	}
}

void UShipNavComponent::StepTaxi(float Dt, double Now)
{
	using namespace TTMShipNavTaxiLocal;
	const FShipTaxiTuning& T = ActiveTuning.Taxi;
	const FShipTaxiRoute* Route = GetTaxiRoute();

	// Nobody in the seat: AUTO drives (as in flight). The backstop: AUTO for good, so a launch always ends.
	if (!PilotPawn && !bAutoWanted)
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: the pilot seat is empty, AUTO takes the taxi."));
		bAutoWanted = true;
	}
	const float BackstopSeconds = TaxiBackstopSeconds(T);
	if (!TaxiStats.bBackstop && TaxiStats.StartServerTime >= 0.0 && Now - TaxiStats.StartServerTime > BackstopSeconds)
	{
		// The hard limit's clock starts now, sized for what AUTO still has to drive
		const float Length = Route ? Route->GetLength() : 0.0f;
		const float LeftM = FMath::Max(Length - TaxiStats.LastAlongM, 0.0f) + 2.0f * FMath::Abs(TaxiStats.LastCrossM) + TaxiHardLimitRejoinM;
		TaxiStats.bBackstop = true;
		TaxiStats.BackstopAt = Now;
		TaxiStats.HardLimitSeconds = static_cast<float>(LeftM / FMath::Max(T.AutoSpeedMs, 0.5f) * TaxiHardLimitSlack + TaxiBackstopEndSeconds);
		bAutoWanted = true;
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] Taxi: %.0f s and not lined up (%.0f m along, %+.1f m off): AUTO takes over for good (backstop); hard limit in %.0f s."),
			BackstopSeconds, TaxiStats.LastAlongM, TaxiStats.LastCrossM, TaxiStats.HardLimitSeconds);
		if (!bTakeoffCleared)
		{
			// So AUTO never sits at the bar until the hard limit: the tower is asleep, she goes
			UE_LOG(LogShipNav, Warning, TEXT("[Nav] Taxi: no takeoff clearance by the backstop: the nav clears itself."));
			SetTakeoffClearance(true);
		}
	}
	if (TaxiStats.bBackstop && Now - TaxiStats.BackstopAt > TaxiStats.HardLimitSeconds)
	{
		// The hard limit: AUTO could not line up either. Skip the rest of the ground; the launch goes on from here.
		UE_LOG(LogShipNav, Warning, TEXT("[Nav] Taxi: AUTO could not line up %.0f s after the backstop (%.0f m along, %+.1f m off, %+.0f deg, %.1f m/s): the taxi ends here."),
			TaxiStats.HardLimitSeconds, TaxiStats.LastAlongM, TaxiStats.LastCrossM, TaxiStats.LastHeadingErrDeg, Sim.Speed);
		ServerSkipGround(TEXT("taxi hard limit: AUTO could not line up"));
		return;
	}
	Sim.bAutopilot = bAutoWanted || IsAutoForcedNow();

	if (Route)
	{
		UpdateTaxiTrack(*Route);
	}

	// AUTO back on: the track's low mark restarts (the takeover hold starts in ReceivePilotInput, on a yoke takeover only)
	if (!bTaxiAutoLastStep && Sim.bAutopilot)
	{
		bTaxiTakeoverHold = false;
		TaxiStats.MinAlongSinceAutoM = TaxiStats.LastAlongM;
	}
	bTaxiAutoLastStep = Sim.bAutopilot;

	// AUTO far off the line (or facing away): drive back to it, to a point ahead of the progress
	if (Route && Sim.bAutopilot)
	{
		const float AbsCross = FMath::Abs(TaxiStats.LastCrossM);
		const float AbsHeading = FMath::Abs(TaxiStats.LastHeadingErrDeg);
		if (!TaxiStats.bRejoining && (AbsCross > T.AutoRejoinCrossM || AbsHeading > TaxiRejoinHeadingDeg))
		{
			TaxiStats.bRejoining = true;
			++TaxiStats.RejoinCount;
			UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: AUTO rejoins the line (%+.1f m off, %+.0f deg; nearest point ahead %.0f m along, progress %.0f m)."),
				TaxiStats.LastCrossM, TaxiStats.LastHeadingErrDeg, TaxiStats.LastAlongM, TaxiStats.ProgressM);
		}
		else if (TaxiStats.bRejoining && AbsCross < 0.5f * T.AutoRejoinCrossM && AbsHeading < TaxiRejoinDoneHeadingDeg)
		{
			TaxiStats.bRejoining = false;
			UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: AUTO back on the line at %.0f m along (%+.1f m, %+.0f deg)."),
				TaxiStats.LastAlongM, TaxiStats.LastCrossM, TaxiStats.LastHeadingErrDeg);
		}
		if (TaxiStats.bRejoining)
		{
			// Never clamped to the line's end (past it, the aim runs on along the runway), and never inside the mains'
			// turning circle, so AUTO cannot circle the aim point
			float AimAlong = TaxiStats.LastAlongM + TaxiRejoinLeadM;
			const FVector2D Mains(Sim.GroundX, Sim.GroundY);
			for (int32 Push = 0; Push < 20 && FVector2D::Distance(Route->GetPointAt(AimAlong), Mains) < TaxiRejoinMinAimDistanceM; ++Push)
			{
				AimAlong += 5.0f;
			}
			TaxiStats.RejoinAimAlongM = AimAlong;
		}
	}
	else
	{
		TaxiStats.bRejoining = false;
	}

	// ---- Controls ----
	float Steer = 0.0f;
	float Lever = Sim.ThrottleLever;
	float Brake = 0.0f;
	if (Sim.bAutopilot && Route)
	{
		ComputeTaxiAutoInput(*Route, Steer, Lever, Brake);
		Sim.YokeRoll = Steer;
		Sim.YokeYaw = 0.0f;
		Sim.YokePitch = Brake > 0.0f ? T.BrakeYokePull + Brake * (1.0f - T.BrakeYokePull) : 0.0f;
	}
	else if (Sim.bAutopilot)
	{
		// No line (should not happen: no taxi without one): stop
		Lever = 0.0f;
		Brake = 1.0f;
	}
	else
	{
		bool bActing = false;
		if (HasFreshPilotInput(Now))
		{
			Steer = FMath::Abs(PilotInput.Roll) >= FMath::Abs(PilotInput.Yaw) ? PilotInput.Roll : PilotInput.Yaw;
			Lever = PilotInput.Throttle;
			if (Lever < 0.05f && PilotInput.Pitch > T.BrakeYokePull)
			{
				Brake = FMath::Clamp((PilotInput.Pitch - T.BrakeYokePull) / FMath::Max(1.0f - T.BrakeYokePull, 0.05f), 0.0f, 1.0f);
			}
			Sim.YokePitch = PilotInput.Pitch;
			Sim.YokeYaw = PilotInput.Yaw;
			Sim.YokeRoll = PilotInput.Roll;
			bActing = FMath::Abs(Steer) >= TaxiIdleInput || Lever >= TaxiIdleInput || Brake > 0.0f;
		}
		else
		{
			// Hands off (stale input): the yoke centres, the lever stays where it was
			Sim.YokePitch = Sim.YokeYaw = Sim.YokeRoll = 0.0f;
		}

		// The takeover tap: AUTO's nose wheel stays put for a moment, until the yoke centres or the pilot steers for real
		if (bTaxiTakeoverHold && Now - TaxiTakeoverAt <= TaxiTakeoverGraceSeconds
			&& FMath::Abs(Steer) >= TaxiTakeoverCentreInput && FMath::Abs(Steer) <= TaxiTakeoverDeliberateInput)
		{
			Steer = TaxiTakeoverWheelDeg / FMath::Max(TaxiMaxWheelDeg(T, Sim.Speed), 1.0f);
		}
		else
		{
			bTaxiTakeoverHold = false;
		}

		// Nobody steering, far off the line: the nose wheel centres and she stops, until someone steers or opens the lever
		// past where it was (hysteresis), or AUTO takes over
		bool bStray = false;
		if (TaxiStats.bStrayHold)
		{
			const bool bFresh = HasFreshPilotInput(Now);
			const bool bLetGo = !Route || T.StrayHoldCrossM <= 0.0f
				|| (bFresh && (FMath::Abs(Steer) >= TaxiStrayReleaseInput || Lever >= TaxiStats.StrayHoldLever + TaxiStrayReleaseInput));
			bStray = !bLetGo;
		}
		else
		{
			bStray = Route && T.StrayHoldCrossM > 0.0f && !bActing && FMath::Abs(TaxiStats.LastCrossM) > T.StrayHoldCrossM;
			if (bStray)
			{
				TaxiStats.StrayHoldLever = Lever;
			}
		}
		if (bStray != TaxiStats.bStrayHold)
		{
			TaxiStats.bStrayHold = bStray;
			TaxiStats.StrayHoldCount += bStray ? 1 : 0;
			UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: %s (%+.1f m off the line, %.0f m along, %.1f m/s)."),
				bStray ? TEXT("nobody steering far off the line, she stops and waits") : TEXT("the stray hold lets go"),
				TaxiStats.LastCrossM, TaxiStats.LastAlongM, Sim.Speed);
		}
		if (bStray)
		{
			Steer = 0.0f;
			Brake = FMath::Max(Brake, TaxiStrayHoldBrake);
		}
	}
	if (Sim.bAutopilot)
	{
		TaxiStats.bStrayHold = false;
	}
	Sim.ThrottleLever = FMath::Clamp(Lever, 0.0f, 1.0f);
	Sim.Throttle = FMath::FInterpConstantTo(Sim.Throttle, Sim.ThrottleLever, Dt, T.ThrottleSlewPerSecond);
	Sim.TaxiBrake = Brake;

	// E4 fix: AUTO braking past its gentle limit (a late takeover at the bar, an overrun): the cabin feels it
	const bool bHardBraking = Sim.bAutopilot && Brake * T.BrakeDecelMs2 > TaxiHardStopFeltShare * TaxiAutoBrakeMargin * T.AutoDecelMs2;
	if (bHardBraking && !TaxiStats.bAutoHardBraking && Now - TaxiStats.LastAutoHardBrakeAt > TaxiHardStopEpisodeSeconds)
	{
		++TaxiStats.AutoHardStops;
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: AUTO brakes hard (%.1f m/s^2) at %.1f m/s, %.1f m before the bar."),
			Brake * T.BrakeDecelMs2, Sim.Speed, Route ? Route->HoldShortAlongM - TaxiStats.LastAlongM : -1.0f);
	}
	TaxiStats.bAutoHardBraking = bHardBraking;
	if (bHardBraking)
	{
		TaxiStats.LastAutoHardBrakeAt = Now;
		TaxiStats.MaxAutoBrakeMs2 = FMath::Max(TaxiStats.MaxAutoBrakeMs2, Brake * T.BrakeDecelMs2);
	}

	// ---- Speed ----
	const float SpeedBefore = Sim.Speed;
	float Speed = SpeedBefore;
	if (Brake > 0.0f)
	{
		// The brake beats the engine (the pilot can only brake at idle; AUTO sets the lever to 0 before it brakes)
		Speed = FMath::Max(0.0f, Speed - Brake * T.BrakeDecelMs2 * Dt);
	}
	else
	{
		const float Target = FMath::Lerp(T.IdleCreepMs, T.MaxSpeedMs, FMath::Clamp(Sim.Throttle, 0.0f, 1.0f));
		const float Accel = FMath::Clamp((Target - Speed) / T.SpeedResponseSeconds, -T.CoastDecelMs2, T.MaxAccelMs2);
		Speed = FMath::Max(0.0f, Speed + Accel * Dt);
	}

	// E3: on the grass she bogs down to GrassMaxSpeedMs (the throttle above it only rumbles)
	if (TaxiStats.bOnGrass && Speed > T.GrassMaxSpeedMs)
	{
		Speed = FMath::Max(T.GrassMaxSpeedMs, FMath::Min(Speed, SpeedBefore - T.GrassDecelMs2 * Dt));
	}

	// ---- Steering: the nose wheel slews toward the yoke's share of the lock allowed at this speed ----
	const float MaxWheel = TaxiMaxWheelDeg(T, Speed);
	const float WheelTarget = FMath::Clamp(Steer, -1.0f, 1.0f) * MaxWheel;
	Sim.NoseWheelDeg = FMath::Clamp(FMath::FInterpConstantTo(Sim.NoseWheelDeg, WheelTarget, Dt, T.NoseWheelRateDegS), -MaxWheel, MaxWheel);

	// ---- The bicycle: the mains roll along the heading, the heading turns at v tan(wheel) / wheelbase ----
	const float YawRateRad = Speed * FMath::Tan(FMath::DegreesToRadians(Sim.NoseWheelDeg)) / T.WheelbaseM;
	const float MidHeadingRad = FMath::DegreesToRadians(Sim.GroundHeadingDeg) + YawRateRad * Dt * 0.5f;
	const float AverageSpeed = 0.5f * (SpeedBefore + Speed);
	Sim.GroundX += FMath::Cos(MidHeadingRad) * AverageSpeed * Dt;
	Sim.GroundY += FMath::Sin(MidHeadingRad) * AverageSpeed * Dt;
	Sim.GroundHeadingDeg = FRotator::NormalizeAxis(Sim.GroundHeadingDeg + FMath::RadiansToDegrees(YawRateRad * Dt));
	Sim.YawRate = FMath::RadiansToDegrees(YawRateRad);
	Sim.Speed = Speed;
	Sim.PitchRate = Sim.RollRate = 0.0f;
	Sim.Attitude = FRotator::ZeroRotator;
	Sim.Lateral = Sim.Vertical = 0.0f;

	// ---- Stats (the logs, the test, E3's felt motion) ----
	TaxiStats.OdometerM += AverageSpeed * Dt;
	TaxiStats.MaxSpeedMs = FMath::Max(TaxiStats.MaxSpeedMs, Speed);
	TaxiStats.LastLateralMs2 = Speed * YawRateRad;
	TaxiStats.LastLongitudinalMs2 = (Speed - SpeedBefore) / FMath::Max(Dt, KINDA_SMALL_NUMBER);
	TaxiStats.MaxLateralMs2 = FMath::Max(TaxiStats.MaxLateralMs2, FMath::Abs(TaxiStats.LastLateralMs2));
	TaxiStats.MaxBrakeMs2 = FMath::Max(TaxiStats.MaxBrakeMs2, -TaxiStats.LastLongitudinalMs2);

	if (!Route)
	{
		UpdateTaxiFelt(Dt, Now);
		return;
	}
	const float AlongBefore = TaxiStats.LastAlongM;
	UpdateTaxiTrack(*Route);
	TaxiStats.MaxCrossM = FMath::Max(TaxiStats.MaxCrossM, FMath::Abs(TaxiStats.LastCrossM));

	// E3: grass, edge posts, the hold-short bar; the felt motion in the cabin
	UpdateTaxiGround(*Route, AlongBefore, Now);
	UpdateTaxiFelt(Dt, Now);

	// Lined up: the nose wheel at (or a little past) the line's end, on it, the heading with the runway, stopped
	const float Length = Route->GetLength();
	// AUTO may line up anywhere further along the runway (its rejoin aim runs on past the end); a pilot within the window
	const bool bAtEnd = TaxiStats.LastAlongM >= Length - T.LineUpToleranceM && (Sim.bAutopilot || TaxiStats.LastAlongM <= Length + TaxiLineUpPastEndM);
	if (bAtEnd && !TaxiStats.bRejoining && FMath::Abs(TaxiStats.LastCrossM) <= T.LineUpToleranceM && FMath::Abs(TaxiStats.LastHeadingErrDeg) <= T.LineUpToleranceDeg
		&& Speed <= T.LineUpMaxSpeedMs)
	{
		BroadcastTaxiEvent(ETaxiEvent::LinedUp, -1, Sim.bAutopilot ? TEXT("AUTO lined up") : TEXT("lined up"));
		FinishTaxi(Sim.bAutopilot ? TEXT("AUTO lined up on the runway") : TEXT("lined up on the runway"), true);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Earth launch E3: the taxi gameplay interface

float UShipNavComponent::GetTaxiAlongM() const
{
	if (HasServerAuthority())
	{
		return Sim.Mode == EShipNavMode::Taxi ? TaxiStats.LastAlongM : 0.0f;
	}
	float Cross = 0.0f;
	float Along = 0.0f;
	return GetTaxiLineOffset(Cross, Along) ? Along : 0.0f;
}

float UShipNavComponent::GetHoldShortAlongM() const
{
	const FShipTaxiRoute* Route = GetTaxiRoute();
	return Route ? Route->HoldShortAlongM : -1.0f;
}

void UShipNavComponent::SetTakeoffClearance(bool bCleared)
{
	if (!HasServerAuthority() || bTakeoffCleared == bCleared)
	{
		return;
	}
	bTakeoffCleared = bCleared;
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: takeoff %s (%.0f m along, hold short at %.0f m)."),
		bCleared ? TEXT("cleared") : TEXT("clearance withdrawn"), TaxiStats.LastAlongM, GetHoldShortAlongM());
}

void UShipNavComponent::BroadcastTaxiEvent(ETaxiEvent Event, int32 Index, const TCHAR* Why)
{
	using namespace TTMShipNavTaxiLocal;
	FString Name = UEnum::GetValueAsString(Event);
	int32 Colons = INDEX_NONE;
	if (Name.FindLastChar(TEXT(':'), Colons))
	{
		Name.RightChopInline(Colons + 1);
	}
	UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi event %s (%d): %s (%.0f m along, %+.1f m off, %.1f m/s, AUTO %s)."),
		*Name, Index, Why, TaxiStats.LastAlongM, TaxiStats.LastCrossM, Sim.Speed, TaxiOnOff(Sim.bAutopilot));
	if (TaxiStats.EventLog.Len() < TaxiEventLogMaxChars)
	{
		TaxiStats.EventLog += Index >= 0 ? FString::Printf(TEXT("%s %d, "), *Name, Index) : Name + TEXT(", ");
	}
	OnTaxiEvent.Broadcast(Event, Index);
}

void UShipNavComponent::OnRep_KnockedEdgePosts()
{
	ApplyKnockedEdgePosts();
}

void UShipNavComponent::ApplyKnockedEdgePosts()
{
	AShipExteriorRoot* Root = AShipExteriorRoot::Get(this);
	const int32 Count = Root ? Root->GetEdgePostCount() : 0;
	if (Count == 0 && KnockedEdgePosts.Num() > 0)
	{
		return;	// the field is not gathered yet (a client's first replication): TickComponent tries again
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Root->SetEdgePostKnocked(Index, KnockedEdgePosts.Contains(static_cast<uint16>(Index)));
	}
	AppliedKnockedEdgePosts = KnockedEdgePosts.Num();
}

void UShipNavComponent::GetTaxiWheelPoints(const FShipNavNetState& State, TArray<FVector2D, TInlineAllocator<4>>& OutPoints) const
{
	using namespace TTMShipNavTaxiLocal;
	OutPoints.Reset();
	const float Rad = FMath::DegreesToRadians(State.GroundHeadingDeg);
	const FVector2D Forward(FMath::Cos(Rad), FMath::Sin(Rad));
	const FVector2D Right(-Forward.Y, Forward.X);	// field +Y is right of +X
	const FVector2D Mains(State.GroundX, State.GroundY);
	OutPoints.Add(Mains + Forward * GetTuningAnySide().Taxi.WheelbaseM);
	OutPoints.Add(Mains - Right * TaxiMainsHalfTrackM);
	OutPoints.Add(Mains + Right * TaxiMainsHalfTrackM);
}

void UShipNavComponent::UpdateTaxiGround(const FShipTaxiRoute& Route, float AlongBefore, double Now)
{
	using namespace TTMShipNavTaxiLocal;
	const FShipTaxiTuning& T = ActiveTuning.Taxi;
	AShipExteriorRoot* Root = AShipExteriorRoot::Get(this);
	ULaunchSequenceComponent* Launch = ULaunchSequenceComponent::Get(this);
	TArray<FVector2D, TInlineAllocator<4>> Wheels;
	GetTaxiWheelPoints(Sim, Wheels);

	// ---- Grass: any wheel off the tarmac (LeftGrass once all are back on it for a moment) ----
	bool bOffTarmac = false;
	if (Root)
	{
		for (const FVector2D& Wheel : Wheels)
		{
			bOffTarmac |= !Root->IsOnTarmac(Wheel);
		}
	}
	if (bOffTarmac)
	{
		TaxiOnTarmacSince = -1.0;
		if (!TaxiStats.bOnGrass)
		{
			TaxiStats.bOnGrass = true;
			++TaxiStats.GrassCount;
			TaxiNextGrassBumpAt = Now + 0.2;
			BroadcastTaxiEvent(ETaxiEvent::EnteredGrass, -1, TEXT("a wheel left the tarmac"));
		}
	}
	else if (TaxiStats.bOnGrass)
	{
		if (TaxiOnTarmacSince < 0.0)
		{
			TaxiOnTarmacSince = Now;
		}
		else if (Now - TaxiOnTarmacSince >= TaxiGrassLeaveSeconds)
		{
			TaxiStats.bOnGrass = false;
			BroadcastTaxiEvent(ETaxiEvent::LeftGrass, -1, TEXT("all wheels back on the tarmac"));
		}
	}
	Sim.bOnGrass = TaxiStats.bOnGrass;

	// ---- Edge posts: a wheel within EdgePostHitRadiusM knocks one over, once per mission ----
	const int32 PostCount = Root ? FMath::Min(Root->GetEdgePostCount(), static_cast<int32>(MAX_uint16)) : 0;
	if (PostCount > 0)
	{
		const double RadiusSq = FMath::Square(static_cast<double>(T.EdgePostHitRadiusM));
		const double NearSq = FMath::Square(static_cast<double>(T.WheelbaseM + T.EdgePostHitRadiusM + 5.0f));
		for (int32 Index = 0; Index < PostCount; ++Index)
		{
			const FVector2D Post = Root->GetEdgePostFieldM(Index);
			if (FVector2D::DistSquared(Post, Wheels[1]) > NearSq || KnockedEdgePosts.Contains(static_cast<uint16>(Index)))
			{
				continue;
			}
			for (const FVector2D& Wheel : Wheels)
			{
				if (FVector2D::DistSquared(Wheel, Post) <= RadiusSq)
				{
					KnockedEdgePosts.Add(static_cast<uint16>(Index));
					++TaxiStats.PostHits;
					Root->SetEdgePostKnocked(Index, true);	// the host's screen; clients through OnRep_KnockedEdgePosts
					AppliedKnockedEdgePosts = KnockedEdgePosts.Num();
					if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
					{
						Volume->PlayCameraJolt(TaxiPostHitJolt);
					}
					if (AActor* Owner = GetOwner())
					{
						Owner->ForceNetUpdate();
					}
					BroadcastTaxiEvent(ETaxiEvent::HitEdgePost, Index, *FString::Printf(TEXT("a wheel ran over the edge post at field (%.1f, %.1f)"), Post.X, Post.Y));
					break;
				}
			}
		}
	}

	// ---- The hold-short bar ----
	const float Bar = Route.HoldShortAlongM;
	const float Along = TaxiStats.LastAlongM;
	if (Bar > 0.0f && !TaxiStats.bCrossedHoldShort)
	{
		if (Along >= Bar)
		{
			TaxiStats.bCrossedHoldShort = true;
			// E4 fix: uncleared under AUTO = AUTO could not stop (it always stops when it can): an overrun, not an incursion
			TaxiStats.bAutoOverrun = !bTakeoffCleared && Sim.bAutopilot;
			TaxiStats.bCrossedUncleared = !bTakeoffCleared && !Sim.bAutopilot;
			const int32 CrossIndex = bTakeoffCleared ? 1 : (Sim.bAutopilot ? 2 : 0);
			BroadcastTaxiEvent(ETaxiEvent::CrossedHoldShort, CrossIndex, *FString::Printf(TEXT("the nose wheel passed the bar (from %.1f m) at %.1f m/s, %s"),
				AlongBefore, Sim.Speed, CrossIndex == 1 ? TEXT("cleared") : CrossIndex == 2 ? TEXT("NOT cleared: AUTO overran it (took over too late to stop)")
				: TEXT("NOT cleared: a runway incursion")));
			if (Launch)
			{
				Launch->SetLaunchStep(ELaunchStep::LineUp, TEXT("the nose wheel passed the hold-short bar"));
			}
		}
		else if (!TaxiStats.bHeldShort && !bTakeoffCleared && Sim.Speed <= TaxiHoldShortStoppedMs && Bar - Along <= T.HoldShortStopWindowM)
		{
			TaxiStats.bHeldShort = true;
			TaxiStats.HeldShortAt = Now;
			BroadcastTaxiEvent(ETaxiEvent::StoppedAtHoldShort, -1, *FString::Printf(TEXT("stopped %.1f m before the bar, waiting for the clearance"), Bar - Along));
			if (Launch)
			{
				Launch->SetLaunchStep(ELaunchStep::HoldShort, TEXT("stopped at the hold-short bar"));
			}
		}
	}

	// E4 fix: an AUTO overrun stops past the bar, waits a moment, then lines up (the pilot taking the yoke lets it go too)
	if (TaxiStats.bAutoOverrun && !TaxiStats.bOverrunReleased)
	{
		if (!Sim.bAutopilot || bTakeoffCleared)
		{
			TaxiStats.bOverrunReleased = true;
		}
		else if (Sim.Speed <= TaxiHoldShortStoppedMs && TaxiStats.OverrunStoppedAt < 0.0)
		{
			TaxiStats.OverrunStoppedAt = Now;
			TaxiStats.OverrunStopAlongM = Along;
			UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: AUTO overran the bar and stopped %.1f m past it; lining up in %.0f s."), Along - Bar, TaxiOverrunWaitSeconds);
		}
		else if (TaxiStats.OverrunStoppedAt >= 0.0 && Now - TaxiStats.OverrunStoppedAt >= TaxiOverrunWaitSeconds)
		{
			TaxiStats.bOverrunReleased = true;
		}
	}

	// No tower (no Gibby Ground on the game state): the nav clears itself after a moment. Not "nobody bound to OnTaxiEvent":
	// the launch sequence binds it too (E4), so that test was always false.
	const float Towerless = TaxiTowerlessClearSeconds();
	if (TaxiStats.bHeldShort && !TaxiStats.bCrossedHoldShort && !bTakeoffCleared && Towerless >= 0.0f
		&& Now - TaxiStats.HeldShortAt >= Towerless && !UGibbyGroundComponent::Get(this))
	{
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi: no tower (no Gibby Ground): the nav clears the takeoff itself, %.1f s after the stop at the bar."),
			Now - TaxiStats.HeldShortAt);
		SetTakeoffClearance(true);
	}
}

void UShipNavComponent::UpdateTaxiFelt(float Dt, double Now)
{
	using namespace TTMShipNavTaxiLocal;
	const FShipNavTuning& NT = ActiveTuning;
	const FShipTaxiTuning& T = NT.Taxi;
	const FShipFeltMotionTuning& F = NT.FeltMotion;
	constexpr float TaxiFeltGravityCmS2 = 980.0f;

	// The cabin feels the opposite of the ground's acceleration: braking throws things forward, a right turn to the left.
	// The same path as flight (the volume lets everything sleep under CalmG: AUTO's gentle taxi moves nothing).
	FeltPushShip = FVector(-TaxiStats.LastLongitudinalMs2, -TaxiStats.LastLateralMs2, 0.0f) * (100.0f * T.GroundFeltScale);
	if (Sim.bAutopilot && !TaxiStats.bAutoHardBraking)
	{
		// AUTO is gentle by design (AutoLateralG, AutoDecelMs2 under CalmG): its push never wakes the hold, even where a
		// turn and its braking add up or the brake margin peeks over
		const float AutoMaxCmS2 = 0.9f * F.CalmG * TaxiFeltGravityCmS2;
		FeltPushShip = FeltPushShip.GetClampedToMaxSize(AutoMaxCmS2);
	}
	AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
	FVector Forward, Right, Up;
	const bool bBasis = GetShipBasis(Forward, Right, Up);
	const FVector World = bBasis ? Forward * FeltPushShip.X + Right * FeltPushShip.Y : FVector::ZeroVector;
	if (Volume)
	{
		Volume->SetNavFeltMotion(World, F);
	}
	const float Horizontal = static_cast<float>(FVector2D(FeltPushShip.X, FeltPushShip.Y).Size());
	const float HorizontalG = Horizontal / TaxiFeltGravityCmS2;
	TaxiStats.MaxFeltG = FMath::Max(TaxiStats.MaxFeltG, HorizontalG);

	// A hard turn or a hard stop: one kick along the push (re-armed under 70 %). AUTO kicks only when it must brake hard
	// at the bar (a late takeover).
	if (HorizontalG < 0.7f * T.TurnKickG)
	{
		bTaxiTurnKickArmed = true;
	}
	if (bTaxiTurnKickArmed && HorizontalG > T.TurnKickG && (!Sim.bAutopilot || TaxiStats.bAutoHardBraking) && Now - LastKickTime >= NT.KickCooldownSeconds && Volume && bBasis)
	{
		bTaxiTurnKickArmed = false;
		LastKickTime = Now;
		++TaxiStats.TurnKicks;
		const FVector Kick = World.GetSafeNormal() * FMath::Max(FMath::Min(Horizontal * NT.FeltKickSeconds, NT.FeltKickMaxCmS), TaxiTurnKickMinCmS);
		UE_LOG(LogShipNav, Log, TEXT("[Nav] Taxi felt motion: %s at %.2f g, kick %.0f cm/s."),
			FMath::Abs(FeltPushShip.Y) >= FMath::Abs(FeltPushShip.X) ? TEXT("hard turn") : TEXT("hard stop"), HorizontalG, Kick.Size());
		Volume->KickAllLoose(Kick, 10.0f);
	}

	// Standing passengers stumble on a hard push (seated and belted ones hold on)
	if (Volume && bBasis && F.PassengerSwayG > 0.0f && HorizontalG >= F.PassengerSwayG
		&& Now - LastSwayTime >= F.PassengerSwayCooldownSeconds && Now - LastKickTime >= 0.5)
	{
		LastSwayTime = Now;
		Volume->NotifyPassengerSway(World, HorizontalG / F.PassengerSwayG);
	}

	// Tarmac seams: a small tick every SeamSpacingM (none on the grass: it rumbles instead)
	if (TaxiStats.OdometerM >= TaxiNextSeamOdometerM)
	{
		TaxiNextSeamOdometerM = (FMath::FloorToFloat(TaxiStats.OdometerM / T.SeamSpacingM) + 1.0f) * T.SeamSpacingM;
		if (!TaxiStats.bOnGrass && T.SeamJolt > 0.0f)
		{
			++TaxiStats.SeamTicks;
			if (Volume)
			{
				Volume->PlayCameraJolt(T.SeamJolt * FMath::Clamp(Sim.Speed / FMath::Max(T.AutoSpeedMs, 0.5f), 0.3f, 1.5f));
			}
		}
	}

	// Grass bumps: a small hop of every loose body now and then (vertical, a little random sideways)
	if (TaxiStats.bOnGrass && Sim.Speed > 0.5f && T.GrassBumpKickCmS > 0.0f && Now >= TaxiNextGrassBumpAt)
	{
		TaxiNextGrassBumpAt = Now + T.GrassBumpSeconds * Random.FRandRange(0.7f, 1.3f);
		++TaxiStats.GrassBumps;
		if (Volume && bBasis)
		{
			const float Scale = FMath::Clamp(Sim.Speed / T.GrassMaxSpeedMs, 0.3f, 1.0f);
			Volume->KickAllLooseAs(EShipMotionImpulseKind::NearMiss, Up * (T.GrassBumpKickCmS * Scale), 0.5f * T.GrassBumpKickCmS * Scale, TaxiGrassBumpJolt * Scale);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Any side: readouts

bool UShipNavComponent::GetTaxiLineOffset(float& OutCrossM, float& OutAlongM) const
{
	OutCrossM = 0.0f;
	OutAlongM = 0.0f;
	const FShipTaxiRoute* Route = RenderState.Mode == EShipNavMode::Taxi ? GetTaxiRoute() : nullptr;
	if (!Route)
	{
		return false;
	}
	const FVector2D Nose = TTMShipNavTaxiLocal::TaxiNoseWheel(RenderState, GetTuningAnySide().Taxi.WheelbaseM);
	RenderTaxiRouteHint = Route->Project(Nose, RenderTaxiRouteHint, OutAlongM, OutCrossM);
	if (FMath::Abs(OutCrossM) > TTMShipNavTaxiLocal::TaxiTrackLocalMaxCrossM)
	{
		// Far off: the nearest point of the whole line (no extension before its start), as the server tracks it
		RenderTaxiRouteHint = Route->ProjectAhead(Nose, 0.0f, OutAlongM, OutCrossM);
	}
	return true;
}

void UShipNavComponent::GetTaxiDebugLines(TArray<FString>& OutLines) const
{
	const FShipNavNetState& S = RenderState;
	const FShipTaxiRoute* Route = GetTaxiRoute();
	OutLines.Add(FString::Printf(TEXT("  Taxi: field (%.1f, %.1f) m heading %+.1f deg | %.1f m/s | nose wheel %+.1f deg | brake %.2f | line %s (%.0f m, hold short %.0f m)"),
		S.GroundX, S.GroundY, S.GroundHeadingDeg, S.Speed, S.NoseWheelDeg, S.TaxiBrake,
		Route ? *Route->Source : TEXT("none"), Route ? Route->GetLength() : 0.0f, Route ? Route->HoldShortAlongM : -1.0f));
	if (HasServerAuthority())
	{
		const FShipTaxiStats& St = TaxiStats;
		OutLines.Add(FString::Printf(TEXT("  Taxi server: %.1f m along, %+.2f m across, %+.1f deg | %.0f m driven | max %.1f m/s, %.2f m off, %.2f g sideways, %.2f g braking%s%s"),
			St.LastAlongM, St.LastCrossM, St.LastHeadingErrDeg, St.OdometerM, St.MaxSpeedMs, St.MaxCrossM,
			St.MaxLateralMs2 / TTMShipNavTaxiLocal::TaxiGravityMs2, St.MaxBrakeMs2 / TTMShipNavTaxiLocal::TaxiGravityMs2,
			St.bBackstop ? TEXT(" | BACKSTOP") : TEXT(""), St.EndReason.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" | done: %s"), *St.EndReason)));
		OutLines.Add(FString::Printf(TEXT("  Taxi server: progress %.0f m | rejoin %s (%d, aim %.0f m) | stray hold %s (%d) | takeover hold %s"),
			St.ProgressM, TTMShipNavTaxiLocal::TaxiOnOff(St.bRejoining), St.RejoinCount, St.RejoinAimAlongM,
			TTMShipNavTaxiLocal::TaxiOnOff(St.bStrayHold), St.StrayHoldCount, TTMShipNavTaxiLocal::TaxiOnOff(bTaxiTakeoverHold)));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Debug: ttm.Taxi (not in Shipping). Runs on the server world from any PIE window.

#if !UE_BUILD_SHIPPING
namespace TTMShipNavTaxiLocal
{
	void TaxiConsoleCommand(const TArray<FString>& Args, UWorld* GivenWorld)
	{
		UWorld* World = TaxiServerWorld(GivenWorld);
		UShipNavComponent* Nav = World ? UShipNavComponent::Get(World) : nullptr;
		AShipExteriorRoot* Root = World ? AShipExteriorRoot::Get(World) : nullptr;
		const FString Verb = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("status"));
		TArray<FString> Lines;
		if (!Nav)
		{
			Lines.Add(TEXT("no server nav state"));
		}
		else if (Verb == TEXT("graybox"))
		{
			const int32 Count = Root ? Root->SpawnGrayBoxField() : 0;
			Lines.Add(Root ? FString::Printf(TEXT("gray-box field: %d actor(s) spawned, %d in the ground layer"), Count, Root->GetGroundLayerCount())
				: FString(TEXT("no AShipExteriorRoot in the level")));
		}
		else if (Verb == TEXT("start"))
		{
			Lines.Add(Nav->DebugStartTaxi(TEXT("ttm.Taxi start")) ? FString(TEXT("taxi started from the pad (no Launch phase)"))
				: FString(TEXT("refused: the nav must be Parked and the level needs a taxi line (AShipExteriorRoot)")));
		}
		else if (Verb == TEXT("skip"))
		{
			Nav->ServerSkipGround(TEXT("ttm.Taxi skip"));
			Lines.Add(TEXT("ground skipped"));
		}
		else if (Verb == TEXT("auto"))
		{
			const bool bOn = Args.Num() < 2 || Args[1] == TEXT("1") || Args[1].Equals(TEXT("on"), ESearchCase::IgnoreCase);
			Lines.Add(Nav->SetAutopilot(bOn, nullptr) ? FString::Printf(TEXT("AUTO %s"), TaxiOnOff(bOn)) : FString(TEXT("AUTO refused")));
		}
		else
		{
			Nav->GetTaxiStatusLines(Lines);
		}
		for (const FString& Line : Lines)
		{
			UE_LOG(LogShipNav, Display, TEXT("ttm.Taxi %s: %s"), *Verb, *Line);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs GShipTaxiCommand(
		TEXT("ttm.Taxi"),
		TEXT("Earth launch taxi (server): ttm.Taxi [status|start|skip|auto on|off|graybox]. start = taxi from the pad without the Launch phase; graybox = spawn the gray-box field."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TaxiConsoleCommand));
}
#endif
