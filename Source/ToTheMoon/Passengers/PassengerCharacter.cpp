// Copyright Epic Games, Inc. All Rights Reserved.

#include "Passengers/PassengerCharacter.h"
#include "Company/CompanyComponent.h"
#include "Passengers/PassengerAIController.h"
#include "Passengers/PassengerManifestComponent.h"
#include "Passengers/PassengerMotionBridge.h"
#include "Passengers/PassengerPoints.h"
#include "Passengers/PassengerSeat.h"
#include "Passengers/PaperCup.h"
#include "Passengers/ShoreLeaveComponent.h"
#include "Passengers/TicketCheckComponent.h"
#include "Passengers/TicketPunch.h"
#include "Passengers/WalkUpTicketBook.h"
#include "Passengers/ToiletCubicle.h"
#include "EVA/EvaAirlock.h"
#include "Flight/CockpitDoor.h"
#include "Flight/FlightDeckAssets.h"
#include "EVA/EvaTypes.h"
#include "EVA/OutsideStateComponent.h"
#include "Cargo/CargoItemComponent.h"
#include "Cargo/CargoCrateType.h"
#include "Cargo/CargoManifestComponent.h"
#include "Cargo/HoldVolume.h"
#include "Arrival/CargoDeliveryComponent.h"
#include "Arrival/DeliveryZone.h"
#include "Components/BoxComponent.h"
#include "Mission/MissionDirectorComponent.h"
#include "Physics/ShipInteriorVolume.h"
#include "Physics/CargoCrate.h"
#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Physics/PassengerPhysics.h"
#include "Physics/PeoplePullComponent.h"
#include "Preflight/ShipMotionBridge.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace TTMPassengerCharLocal
{
	/** Placeholder body until BP_PassengerCharacter sets its own (cooked: /Game/Characters/Mannequins is in
	 *  DirectoriesToAlwaysCook). */
	const TCHAR* const PaxDefaultMeshPath = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");

	/** Within this of a dawdle spot counts as there (cm). */
	constexpr float PaxDawdleArriveCm = 60.0f;

	/** Thrown passengers are knocked down after this long even if they never land (s). */
	constexpr double PaxThrownTimeoutSeconds = 2.5;

	/** A walk request that ended short is retried after this long (s). */
	constexpr double PaxRepathSeconds = 1.0;

	/** A step aside counts as there within this (cm). */
	constexpr float PaxStepArriveCm = 20.0f;

	/** Another passenger in front of a stuck walker counts as in the way within this gap between capsules (cm). */
	constexpr float PaxStuckBlockerGapCm = 40.0f;

	/** Within this (2D) of their seat's stand point they sit. A straight step (StepTo stops on overlap, so it ends at
	 *  its acceptance plus the capsule radius, ~44 cm) always gets this close when nothing is in the way (cm). */
	constexpr float PaxSeatStandArriveCm = 60.0f;

	/** A walk to the seat that ended short (NavMesh acceptance + capsule radius ends ~94 cm short of the stand point,
	 *  which is ~114 cm from the sit point) finishes with a straight step when the stand point is this close and a
	 *  capsule sweep to it is clear (cm). */
	constexpr float PaxSeatStraightApproachCm = 350.0f;

	/** Stuck this many times on the way to the seat: the next stuck check steps straight at the stand point instead of
	 *  re-pathing again (inside the ship and within PaxSeatStuckStraightMaxCm only; a straight step that also sticks is
	 *  followed by a real re-path, never another straight step). */
	constexpr int32 PaxSeatStraightAfterRepaths = 2;

	/** The stuck rule's straight step at the seat (no sweep) only from this close to the stand point (2D, cm). */
	constexpr float PaxSeatStuckStraightMaxCm = 250.0f;

	/** Re-paths while stuck back off (StuckRepathSeconds, then double each time) up to this (s). */
	constexpr double PaxStuckRepathMaxSeconds = 8.0;

	/** A stuck walker looks this far ahead for a bag or crate in the way (cm). */
	constexpr float PaxLuggageProbeCm = 80.0f;

	/** Over-head rows, capsule space (cm; the capsule is 88 half-height, the hat tops out ~105). Seated: lowered by the
	 *  seated mesh drop. Mood face centre (art brief: 45 cm over the head top), speech line bottom, debug label bottom. */
	constexpr float PaxMoodRowZ = 145.0f;
	constexpr float PaxSpeechRowZ = 172.0f;
	constexpr float PaxDebugRowZ = 196.0f;

	/** Stage 13: within this (2D) of the attraction spot counts as there (cm); a walk that ended within the second
	 *  distance counts too (a crowd at the spot). Pushed further than the third, they walk back to it. */
	constexpr float PaxAttractionArriveCm = 50.0f;
	constexpr float PaxAttractionEndedCm = 160.0f;
	constexpr float PaxAttractionDriftCm = 140.0f;

	/** A one-seat bench (the dome's egg chairs): the spot is the point itself (no spread) and counts as there only this
	 *  close (2D, cm), so the straight last step brings them onto the chair (dome T3 review). */
	constexpr float PaxAttractionSeatArriveCm = 15.0f;

	bool PaxAttractionIsSeat(const APassengerAttractionPoint* Point)
	{
		return Point && Point->Type == EPassengerAttractionType::Bench && Point->Capacity <= 1;
	}

	/** The straight last bit to an attraction spot: the capsule's sweep is this much thinner and lifted this far off the
	 *  floor, so the floor and a sill don't count as blocking (cm). */
	constexpr float PaxAttractionSweepSkinCm = 2.0f;
	constexpr float PaxAttractionSweepLiftCm = 6.0f;

	/** Server: nothing the capsule collides with (a prop's collision, another passenger) lies between it and Spot. */
	bool PaxAttractionStepClear(const ACharacter* Pax, const FVector& Spot)
	{
		const UCapsuleComponent* Capsule = Pax ? Pax->GetCapsuleComponent() : nullptr;
		UWorld* World = Pax ? Pax->GetWorld() : nullptr;
		if (!Capsule || !World)
		{
			return false;
		}
		const float Radius = FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - PaxAttractionSweepSkinCm);
		const float HalfHeight = FMath::Max(Radius, Capsule->GetScaledCapsuleHalfHeight() - PaxAttractionSweepLiftCm);
		const FVector Start = Pax->GetActorLocation() + FVector(0.0f, 0.0f, PaxAttractionSweepLiftCm);
		const FVector End(Spot.X, Spot.Y, Start.Z);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PaxAttractionStep), false, Pax);
		FHitResult Hit;
		return !World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, Capsule->GetCollisionObjectType(),
			FCollisionShape::MakeCapsule(Radius, HalfHeight), Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
	}

	/** Stage 14c slide check (physics-netcode): a jump this far in one sample is a teleport, not a slide (cm); the check
	 *  stays quiet this long after the ship's shake or draft ends (s). */
	constexpr float PaxFreightTeleportCm = 300.0f;
	constexpr double PaxFreightQuietAfterShakeSeconds = 1.0;

	/** Stage 14c (Should): he waits this far outside the DELIVERIES pad's side edge (cm). */
	constexpr float PaxFreightPadClearCm = 80.0f;

	/** Stage 14c (Should): signed for, he stays by the pad this long (his verdict line shows), then the lounge (s). */
	constexpr double PaxFreightVerdictSeconds = 3.0;

	/** Stage 14c: a once-per-flight roll that hit while the want could not open retries this often (s). */
	constexpr double PaxFreightRollRetrySeconds = 2.0;

	/** Stage 13: a shut door is looked for this often on a shore walk (s). */
	constexpr double PaxDoorCheckSeconds = 0.3;

	/** Stage 13, single file: a passenger this close to a doorway centre (2D) is in the doorway; one approaching within
	 *  the second distance waits PaxDoorYieldSeconds for them (cm, s). */
	constexpr float PaxDoorwayBusyCm = 60.0f;
	constexpr float PaxDoorwayApproachCm = 220.0f;
	constexpr double PaxDoorYieldSeconds = 0.5;

	/** Stage 13: a cargo knock-down at most this often per passenger (s). */
	constexpr double PaxCargoKnockCooldownSeconds = 2.0;

	/** Within this (2D) of the cockpit point counts as standing in the doorway (cm). */
	constexpr float PaxCockpitArriveCm = 60.0f;

	/** A Furious march that makes no progress for this long (path blocked) is given up: they stand and shout, and the
	 *  march cooldown (FuriousCooldownSeconds) restarts (s). */
	constexpr double PaxCockpitMarchGiveUpSeconds = 8.0;

	/** Stage 8: the stowaway hidden in the rack is the size of its suitcase (the brief: 55 x 32 x 80 on legs), so it
	 *  blocks the CYCLE room check and takes a Grab; the stand-in case is the bags' suitcase (cm). */
	constexpr float PaxCaseHalfHeight = 52.0f;
	constexpr float PaxStandHalfHeight = 88.0f;
	const TCHAR* const PaxCaseMeshName = TEXT("SM_Stowaway_Case");
	const TCHAR* const PaxCaseStandInName = TEXT("SM_Bag_Suitcase");

	/** Stage 8: the boarding pass's hand socket (editor-operator adds it on the mannequin), else the bone. */
	const FName PaxPassHandSocket(TEXT("PassHand"));
	const FName PaxPassHandBone(TEXT("hand_r"));

	/** Stage 8: the bolt's flee search: NavMesh samples tried per plan, and the penalty for a run past a crew member. */
	constexpr int32 PaxFleeSamples = 14;
	constexpr float PaxFleePastCrewPenalty = 2000.0f;

	/** Stage 8: the way ahead counts as blocked by a crew member this far round from straight away (cos). */
	constexpr float PaxCornerAheadDot = 0.2f;

	/** Stage 8 (2P test fixes): the committed flee target counts as reached this close (2D); a crew member counts as
	 *  "ahead" within this cone of the run (cos); a blocked run re-plans no sooner than this after the last plan (s). */
	constexpr float PaxFleeReachedCm = 80.0f;
	constexpr float PaxFleeAheadDot = 0.5f;
	constexpr double PaxFleeBlockedReplanGapSeconds = 0.3;
	/** Pinched: the two crew members are on opposite sides of it at least this far round (cos, about 107 degrees). */
	constexpr float PaxPinchDot = -0.3f;
	/** Rack reveal: the straight step out of the rack along the spot's +X, and how long it may take at most. */
	constexpr float PaxRackStepOutCm = 110.0f;
	constexpr double PaxRackStepOutMaxSeconds = 1.5;
	/** Retest 2: a step out shorter than this (something on the line) is skipped; one with no headway for this long is
	 *  cut short; a straight step stops this far short of the first pawn on its line (cm, s). */
	constexpr float PaxRackStepOutMinCm = 30.0f;
	constexpr double PaxRackStepOutStallSeconds = 0.4;
	constexpr float PaxBoltStepClearanceCm = 10.0f;

	/** Retest 2: the bolt's own stall guard: under this much headway (2D) in this long while it means to move, it steps
	 *  this far straight away from the nearest crew member and plans again after the pause (cm, s). */
	constexpr float PaxBoltStallCm = 30.0f;
	constexpr double PaxBoltStallSeconds = 1.0;
	constexpr float PaxBoltUnstickStepCm = 120.0f;
	constexpr double PaxBoltUnstickSeconds = 0.6;
	/** Flee plans come no closer together than this (s); a new run this far round from the last one is a reversal (cos). */
	constexpr double PaxFleeMinPlanGapSeconds = 0.3;
	constexpr float PaxReverseDot = -0.3f;
	/** Duck spots: NavMesh samples tried, the weight of the distance off the aisle against the distance from the crew,
	 *  and how close counts as arrived (cm). */
	constexpr int32 PaxDuckSamples = 20;
	constexpr float PaxDuckOffAisleWeight = 2.0f;
	constexpr float PaxDuckArrivedCm = 60.0f;
	/** A caught stowaway whose seat is taken looks for any free seat within this (the whole ship) (cm). */
	constexpr float PaxStowawayReseatRadiusCm = 5000.0f;
	/** Retest 3: duck spots: at least this far off the aisle where it stops (the walk ends within PaxDuckStopCm), at
	 *  least this far from a door (inner, cockpit, toilet), and the best this many get a NavMesh path check (cm). */
	constexpr float PaxDuckMinOffAisleCm = 80.0f;
	constexpr float PaxDuckStopCm = 10.0f;
	constexpr float PaxDuckDoorClearCm = 175.0f;
	constexpr int32 PaxDuckPathChecks = 6;
	/** Window-side seat gaps (never a flee or duck target): in the cabin, within this of a seat, more than this off the
	 *  aisle (seats sit at x +-110, the aisle is 86 cm) (cm). */
	constexpr float PaxSeatRowRadiusCm = 130.0f;
	constexpr float PaxWindowGapOffAisleCm = 100.0f;
	/** Retest 4: flee targets keep out of the seat rows altogether past this off the aisle (the aisle is 43 cm each side)
	 *  (cm); the aisle line is sampled every this for flee candidates (cm). */
	constexpr float PaxFleeSeatRowOffAisleCm = 70.0f;
	constexpr float PaxFleeAisleStepCm = 150.0f;
	/** Retest 4: in a seat gap (past this off the aisle, by a seat) with a crew member in the aisle (within the aisle
	 *  half-width + a capsule) this close to the gap's mouth: trapped, as if cornered (cm). */
	constexpr float PaxSeatGapOffAisleCm = 70.0f;
	constexpr float PaxAisleCrewOffAisleCm = 80.0f;
	constexpr float PaxSeatGapCrewCm = 150.0f;
	/** Unstick: steps shorter than this are skipped for the next way out; a goal within this of one already tried
	 *  from the same stuck spot is not tried again; the aisle is also tried this far fore and aft (cm). */
	constexpr float PaxUnstickMinStepCm = 10.0f;
	constexpr float PaxUnstickSameGoalCm = 30.0f;
	constexpr float PaxUnstickAisleShiftCm = 100.0f;
	/** Round 5: with a crew member within StowawayFleeBlockedAheadCm, the best this many flee targets get a NavMesh path
	 *  check: the first this much of the path must keep this far from them (2 capsule radii + a little) (cm). */
	constexpr int32 PaxFleePathChecks = 6;
	constexpr float PaxFleePathCheckCm = 400.0f;
	constexpr float PaxFleePathCrewClearCm = 90.0f;
	/** Round 5: the unstick ladder ran out with a crew member this close: cornered (cm). A waiting stowaway tries again
	 *  once a crew member has moved this far from where they were (cm). */
	constexpr float PaxLadderCornerCrewCm = 150.0f;
	constexpr float PaxLadderCrewMovedCm = 100.0f;
	// Round 7, the reveal's slip past: the bark comes on the first crew member within PaxSlipBarkCm, no sooner than
	// PaxSlipBarkAfterRevealSeconds after the reveal (its reveal line is read first); capsules within PaxSlipOverlapSlackCm
	// of touching still count as overlapping when the slip ends
	constexpr float PaxSlipBarkCm = 100.0f;
	constexpr float PaxSlipBarkAfterRevealSeconds = 1.0f;
	constexpr float PaxSlipOverlapSlackCm = 5.0f;

	// Round 8: is Actor in Component's move-ignore list (someone else may have taken it out)
	bool PaxSlipIgnores(const UPrimitiveComponent* Component, const AActor* Actor)
	{
		return Component && Component->GetMoveIgnoreActors().ContainsByPredicate([Actor](const TObjectPtr<AActor>& Ignored) { return Ignored.Get() == Actor; });
	}
	/** Round 6: stalls within this of one another in the last this-many seconds are one stuck spot (cm, s). */
	constexpr float PaxStallClusterCm = 100.0f;
	constexpr double PaxStallWindowSeconds = 4.0;
	/** Round 6: this many reversals within the window: boxed in (it ducks or cowers) (s). */
	constexpr int32 PaxReversalsBoxedIn = 2;
	constexpr double PaxReversalWindowSeconds = 4.0;
	// Round 8: a reversal counts toward boxed in only with a crew member within this distance (at the cabin end with
	// the crew still in the hold it ducks or just runs on)
	constexpr float PaxReversalCrewNearCm = 500.0f;

	/** Does the route (2D), over its first MaxLengthCm, pass within PaxFleePathCrewClearCm of any of the crew spots? */
	bool PaxRoutePassesCrew(const TArray<FVector>& Route, const TArray<FVector>& CrewSpots, float MaxLengthCm)
	{
		float Walked = 0.0f;
		for (int32 Leg = 1; Leg < Route.Num() && Walked < MaxLengthCm; ++Leg)
		{
			const FVector From(Route[Leg - 1].X, Route[Leg - 1].Y, 0.0f);
			const FVector To(Route[Leg].X, Route[Leg].Y, 0.0f);
			for (const FVector& At : CrewSpots)
			{
				if (FMath::PointDistToSegment(FVector(At.X, At.Y, 0.0f), From, To) < PaxFleePathCrewClearCm)
				{
					return true;
				}
			}
			Walked += FVector::Dist(From, To);
		}
		return false;
	}
	/** Stalled off the aisle: it heads for the aisle when at least this far from it; the path there runs this long before
	 *  the next plan (cm, s). The aisle point is looked for on the NavMesh within this box. */
	constexpr float PaxBoltAisleNearCm = 25.0f;
	constexpr double PaxBoltAislePathSeconds = 1.5;
	const FVector PaxAisleProjectExtent(40.0f, 40.0f, 200.0f);
	/** Loose bags within this of the bolting stowaway are ignored by its capsule's moves (cm). */
	constexpr float PaxBoltBagIgnoreRadiusCm = 200.0f;
	/** The NavMesh point under the stowaway is looked for within this box (cm). */
	const FVector PaxBoltNavProjectExtent(120.0f, 120.0f, 200.0f);

	/** Led through the inner door: the line-up point this far from the door's centre on each side, its accept radius,
	 *  and how far off the door's axis still counts as lined up (cm). */
	constexpr float PaxLeadDoorApproachCm = 80.0f;
	constexpr float PaxLeadDoorAcceptCm = 20.0f;
	constexpr float PaxLeadDoorLineUpCm = 30.0f;
	/** A led follower counts as stuck only past the follow distance plus this (2D, cm), and only while walking. */
	constexpr float PaxLeadStuckSlackCm = 90.0f;

	/** The tired stowaway's pant (every machine, procedural): the body bobs this much at this rate, leaning forward. */
	constexpr float PaxPantBobCm = 2.0f;
	constexpr float PaxPantHz = 2.4f;
	constexpr float PaxPantLeanDeg = 8.0f;
	constexpr float PaxPantRockDeg = 2.0f;

	/** Stage 9 offer beats (Docs/Art/Brief_Stage9_Lever.md section 5): the rummage's four pats (s), each a 1.5 cm dip and a
	 *  4 degree roll; the refusal's 35 degree turn away and 5 degree lean back over 0.3 s; the sulk's 1 degree sway at
	 *  0.5 Hz; the buy's hat lift (10 cm, tipped back 15 degrees: 0.2 s up, 0.4 held, 0.2 down), then the cash wad until
	 *  2.0 s, then the punched pass to 3.5 s. */
	const float PaxOfferPatTimes[] = { 0.4f, 1.0f, 1.6f, 2.2f };
	constexpr float PaxOfferPatDipCm = 1.5f;
	constexpr float PaxOfferPatRollDeg = 4.0f;
	constexpr float PaxOfferPatDownSeconds = 0.1f;
	constexpr float PaxOfferPatUpSeconds = 0.15f;
	constexpr float PaxOfferThinkBeatSeconds = 3.0f;
	constexpr float PaxOfferTurnAwayDeg = 35.0f;
	constexpr float PaxOfferLeanBackDeg = 5.0f;
	constexpr float PaxOfferTurnSeconds = 0.3f;
	constexpr float PaxOfferRefuseHoldSeconds = 3.0f;
	constexpr float PaxSulkSwayDeg = 1.0f;
	constexpr float PaxSulkSwayHz = 0.5f;
	constexpr float PaxBuyHatLiftCm = 10.0f;
	constexpr float PaxBuyHatTipDeg = 15.0f;
	constexpr float PaxBuyHatUpSeconds = 0.2f;
	constexpr float PaxBuyHatHoldSeconds = 0.4f;
	constexpr float PaxBuyWadUntilSeconds = 2.0f;
	constexpr float PaxBuyPassUntilSeconds = 3.5f;
	/** A stowaway's snap-brim rides the bubble at a jaunty roll. */
	constexpr float PaxBubbleHatRollDeg = 8.0f;
	const FName PaxBubbleHatSocket(TEXT("HatTop"));

	/** Stage 9: during the buy the wad, then the punched pass, are held up in front of the chest (the hand at the seat
	 *  hides them behind the armrest): forward of the chest bone, a little toward the aisle side, faces turned between the
	 *  front and the aisle so both read. No arm pose yet (no AnimBP): the prop is placed, the hand stays. */
	const FName PaxHoldChestBones[] = { FName(TEXT("spine_05")), FName(TEXT("spine_03")) };
	constexpr float PaxHoldChestFallbackZ = 35.0f;
	constexpr float PaxHoldForwardCm = 30.0f;
	constexpr float PaxHoldAisleCm = 10.0f;
	constexpr float PaxHoldAisleTurnDeg = 35.0f;
	constexpr float PaxHoldAisleMinCm = 5.0f;
	/** The pass's pivot is its grip end (+X to the stub): back by half its 20 cm so the card is centred. */
	constexpr float PaxHoldPassCentreCm = 10.0f;

	/** Every machine: Prop held up in front of Pax's chest, or back in the hand (its socket at identity). */
	void PaxPlaceOfferProp(const APassengerCharacter& Pax, UStaticMeshComponent* Prop, bool bHeldUp, float CentreBackCm)
	{
		if (!Prop)
		{
			return;
		}
		if (!bHeldUp)
		{
			Prop->SetRelativeTransform(FTransform::Identity);
			return;
		}
		FVector Chest = Pax.GetActorLocation() + FVector(0.0f, 0.0f, PaxHoldChestFallbackZ);
		if (const USkeletalMeshComponent* Body = Pax.GetMesh())
		{
			for (const FName& Bone : PaxHoldChestBones)
			{
				if (Body->GetBoneIndex(Bone) != INDEX_NONE)
				{
					Chest = Body->GetBoneLocation(Bone);
					break;
				}
			}
		}
		const FVector Forward = Pax.GetActorForwardVector();
		const FVector Right = Pax.GetActorRightVector();
		// The aisle side: where the seat's stand spot lies across the body (none: straight ahead)
		float AisleSign = 0.0f;
		if (const APassengerSeat* Seat = Pax.GetNetState().Seat)
		{
			const float Lateral = FVector::DotProduct(Seat->GetStandLocation() - Pax.GetActorLocation(), Right);
			AisleSign = FMath::Abs(Lateral) > PaxHoldAisleMinCm ? FMath::Sign(Lateral) : 0.0f;
		}
		// The props lie along +X with their faces on +-Y: yaw 90 shows a face to the front, more turns it to the aisle
		const FQuat Facing = Pax.GetActorQuat() * FRotator(0.0f, 90.0f + AisleSign * PaxHoldAisleTurnDeg, 0.0f).Quaternion();
		const FVector At = Chest + Forward * PaxHoldForwardCm + Right * (AisleSign * PaxHoldAisleCm) - Facing.GetAxisX() * CentreBackCm;
		Prop->SetWorldLocationAndRotation(At, Facing);
	}

	/** Player-facing band names and the ArtStyle mood colours. */
	const TCHAR* PaxMoodBandLabel(EPassengerMoodBand Band)
	{
		switch (Band)
		{
		case EPassengerMoodBand::Happy:		return TEXT("Happy");
		case EPassengerMoodBand::Fine:		return TEXT("Fine");
		case EPassengerMoodBand::Uneasy:	return TEXT("Uneasy");
		case EPassengerMoodBand::Upset:		return TEXT("Upset");
		default:							return TEXT("Furious");
		}
	}

	bool PaxIsInFlightPhase(EMissionPhase Phase)
	{
		const uint8 Value = static_cast<uint8>(Phase);
		return Value >= static_cast<uint8>(EMissionPhase::Launch) && Value <= static_cast<uint8>(EMissionPhase::Arrival);
	}

	EMissionPhase PaxCurrentPhase(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		return Director ? Director->GetCurrentPhase() : EMissionPhase::None;
	}

	bool PaxIsPhaseAtOrAfterLaunch(const UObject* WorldContextObject)
	{
		const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(WorldContextObject);
		const EMissionPhase Phase = Director ? Director->GetCurrentPhase() : EMissionPhase::None;
		return Phase != EMissionPhase::None && static_cast<uint8>(Phase) >= static_cast<uint8>(EMissionPhase::Launch);
	}
}

APassengerCharacter::APassengerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UToTheMoonCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);

	// Server-only brain: an AI controller exists on the server only
	AIControllerClass = APassengerAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	// Stage 11: the outside state (adrift after a blowout, the float ring, the tug); replicated
	CreateDefaultSubobject<UOutsideStateComponent>(TEXT("OutsideState"));

	GetCapsuleComponent()->InitCapsuleSize(34.0f, 88.0f);
	// Never something a crew member steps up on or stands on (round 8: a client rode up on the stowaway's capsule)
	GetCapsuleComponent()->CanCharacterStepUpOn = ECB_No;
	// Grab and Use traces (Visibility) find passengers: Grab takes their hand, Use on a seated one buckles their seat
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = true;
		Move->RotationRate = FRotator(0.0f, 360.0f, 0.0f);
		Move->MaxWalkSpeed = 220.0f;
		Move->bUseControllerDesiredRotation = false;
	}

	if (USkeletalMeshComponent* BodyMesh = GetMesh())
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> PaxDefaultMesh(TTMPassengerCharLocal::PaxDefaultMeshPath);
		if (PaxDefaultMesh.Succeeded())
		{
			BodyMesh->SetSkeletalMeshAsset(PaxDefaultMesh.Object);
		}
		BodyMesh->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -88.0f), FRotator(0.0f, -90.0f, 0.0f));
	}

#if !UE_BUILD_SHIPPING
	// Debug only: never built in Shipping (every use null-checks it)
	DebugLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DebugLabel"));
	DebugLabel->SetupAttachment(GetCapsuleComponent());
	DebugLabel->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxDebugRowZ));
	DebugLabel->SetHorizontalAlignment(EHTA_Center);
	DebugLabel->SetVerticalAlignment(EVRTA_TextBottom);
	DebugLabel->SetWorldSize(11.0f);
	DebugLabel->SetTextRenderColor(FColor(244, 234, 213));
	DebugLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
#endif

	HatMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HatMesh"));
	HatMesh->SetupAttachment(GetMesh(), TEXT("head"));
	HatMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HatMesh->SetCanEverAffectNavigation(false);

	// Stage 12: gameplay over-head display (every machine, Shipping too). Icons are sprites (always face the camera); the
	// text rows turn to this machine's camera in Tick.
	MoodIcon = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("MoodIcon"));
	MoodIcon->SetupAttachment(GetCapsuleComponent());
	MoodIcon->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxMoodRowZ));
	MoodIcon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MoodIcon->SetVisibility(false);

	WantIcon = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("WantIcon"));
	WantIcon->SetupAttachment(GetCapsuleComponent());
	WantIcon->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxMoodRowZ));
	WantIcon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WantIcon->SetVisibility(false);

	MoodText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MoodText"));
	MoodText->SetupAttachment(GetCapsuleComponent());
	MoodText->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxMoodRowZ - 8.0f));
	MoodText->SetHorizontalAlignment(EHTA_Center);
	MoodText->SetVerticalAlignment(EVRTA_TextBottom);
	MoodText->SetWorldSize(14.0f);
	MoodText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MoodText->SetCanEverAffectNavigation(false);

	SpeechText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SpeechText"));
	SpeechText->SetupAttachment(GetCapsuleComponent());
	SpeechText->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxSpeechRowZ));
	SpeechText->SetHorizontalAlignment(EHTA_Center);
	SpeechText->SetVerticalAlignment(EVRTA_TextBottom);
	SpeechText->SetWorldSize(12.0f);
	SpeechText->SetTextRenderColor(FColor(244, 234, 213));
	SpeechText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpeechText->SetCanEverAffectNavigation(false);
	SpeechText->SetVisibility(false);

	// Stage 8: the verified tick by the face (placed in Tick, beside the face on the reader's left) and the suitcase with
	// legs (shown only while a stowaway hides in the rack)
	VerifiedIcon = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("VerifiedIcon"));
	VerifiedIcon->SetupAttachment(GetCapsuleComponent());
	VerifiedIcon->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxMoodRowZ));
	VerifiedIcon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VerifiedIcon->SetVisibility(false);

	StowawayCase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StowawayCase"));
	StowawayCase->SetupAttachment(GetCapsuleComponent());
	StowawayCase->SetRelativeLocation(FVector(0.0f, 0.0f, -TTMPassengerCharLocal::PaxCaseHalfHeight));
	StowawayCase->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StowawayCase->SetCanEverAffectNavigation(false);
	StowawayCase->SetVisibility(false);

	PassProp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PassProp"));
	PassProp->SetupAttachment(GetMesh());
	PassProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PassProp->SetCanEverAffectNavigation(false);
	PassProp->SetVisibility(false);
	PassMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Pax_BoardingPass")));
	PassPunchedMesh = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Pax_BoardingPass_Punched")));
}

void APassengerCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// The mesh's placed offset (Blueprint values included), before any OnRep can pose it
	if (GetMesh() && !bMeshBaseCaptured)
	{
		MeshBaseLocation = GetMesh()->GetRelativeLocation();
		MeshBaseRotation = GetMesh()->GetRelativeRotation();
		bMeshBaseCaptured = true;
	}
}

void APassengerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APassengerCharacter, NetState);
}

void APassengerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (GetMesh() && !bMeshBaseCaptured)
	{
		MeshBaseLocation = GetMesh()->GetRelativeLocation();
		MeshBaseRotation = GetMesh()->GetRelativeRotation();
		bMeshBaseCaptured = true;
	}
	ShownReactionTime = NetState.ReactionServerTime;
	ShownReaction = NetState.Reaction;
	bShownComplaining = NetState.bComplaining;
	// A late joiner's first copy of the speech line is old news: not shown, no sound
	ShownSpeechCount = NetState.Speech.Count;

	// Stage 14c: the CheckCrate want's icon, when the Blueprint's map has none (soft, like the stage 13 defaults below)
	if (!WantIconTextures.FindRef(EPassengerWant::CheckCrate))
	{
		if (UTexture2D* CrateIcon = TTMEva::LoadEvaIcon(TEXT("T_Want_CheckCrate")))
		{
			WantIconTextures.Add(EPassengerWant::CheckCrate, CrateIcon);
		}
	}

	// Stage 13 defaults (soft: skipped until the assets exist; /Game/Audio and the icon folder are cooked)
	if (!KnockSound)
	{
		KnockSound = TTMEva::LoadEvaSfx(TEXT("SFX_CockpitDoorKnock"));
	}
	if (!SnoreSound)
	{
		SnoreSound = TTMEva::LoadEvaSfx(TEXT("SFX_PaxSnore"));
	}
	if (!AsleepIconTexture)
	{
		AsleepIconTexture = TTMEva::LoadEvaIcon(TEXT("T_Pax_Asleep_Zzz"));
	}
	// Stage 8 (soft, like the above)
	if (!VerifiedIconTexture)
	{
		VerifiedIconTexture = TTMEva::LoadEvaIcon(TEXT("T_Pax_Verified"));
	}
	if (!PantSound)
	{
		PantSound = TTMEva::LoadEvaSfx(TEXT("SFX_StowawayPant"));
	}
	if (!ScamperSound)
	{
		ScamperSound = TTMEva::LoadEvaSfx(TEXT("SFX_StowawayScamper"));
	}
	// A late joiner sees no old pass card and hears no old punch
	bShownVerified = NetState.bVerified;
	// Switch-on S2: nor an old sit-down or attraction arrival (a telescope tick already running is heard)
	SeedShoreSounds();
	RefreshBody();
}

void APassengerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The leader's capsule stops ignoring us
	if (APawn* Leader = IgnoredLeader.Get())
	{
		if (UPrimitiveComponent* LeaderRoot = Cast<UPrimitiveComponent>(Leader->GetRootComponent()))
		{
			LeaderRoot->IgnoreActorWhenMoving(this, false);
		}
	}
	IgnoredLeader.Reset();
	// And the crew it slipped past stop ignoring us
	for (const TWeakObjectPtr<APawn>& Member : SlipIgnoredCrew)
	{
		UPrimitiveComponent* MemberRoot = Member.IsValid() ? Cast<UPrimitiveComponent>(Member->GetRootComponent()) : nullptr;
		if (MemberRoot)
		{
			MemberRoot->IgnoreActorWhenMoving(this, false);
		}
	}
	SlipIgnoredCrew.Reset();
	GetWorldTimerManager().ClearTimer(PassAwayTimer);
	if (StowawayLoopAudio)
	{
		StowawayLoopAudio->Stop();
		StowawayLoopAudio = nullptr;
	}
	StopTelescopeTick();
	Super::EndPlay(EndPlayReason);
}

void APassengerCharacter::PlayStateSounds()
{
	const auto IsFall = [](EPassengerReaction R) { return R == EPassengerReaction::Thrown || R == EPassengerReaction::KnockedDown; };

	if (NetState.ReactionServerTime != ShownReactionTime)
	{
		USoundBase* Sound = nullptr;
		if (IsFall(NetState.Reaction) && !IsFall(ShownReaction))
		{
			Sound = FallSound;
		}
		else if (NetState.Reaction == EPassengerReaction::KnockedDown && ShownReaction == EPassengerReaction::Thrown)
		{
			Sound = LandSound;
		}
		if (Sound && !NetState.bRemoved)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
		}
		ShownReactionTime = NetState.ReactionServerTime;
		ShownReaction = NetState.Reaction;
	}

	if (NetState.bComplaining && !bShownComplaining && ComplainSound && !NetState.bRemoved)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ComplainSound, GetActorLocation());
	}
	bShownComplaining = NetState.bComplaining;

	// A new speech line: over the head for SpeechSeconds on this machine, with its tone's sound
	if (NetState.Speech.Count != ShownSpeechCount)
	{
		ShownSpeechCount = NetState.Speech.Count;
		if (!NetState.bRemoved && SpeechText && !NetState.Speech.Text.IsEmpty())
		{
			SpeechShownUntil = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + SpeechSeconds;
			SpeechText->SetText(FText::FromString(NetState.Speech.Text));
			SpeechText->SetTextRenderColor(NetState.Speech.Tone == EPassengerSpeechTone::Grumble ? FColor(255, 122, 47)
				: ((NetState.Speech.Tone == EPassengerSpeechTone::Happy || NetState.Speech.Tone == EPassengerSpeechTone::Served) ? FColor(46, 196, 182) : FColor(244, 234, 213)));
			SpeechText->SetVisibility(true);
			PlaySpeechSound(NetState.Speech.Tone);
		}
	}

	// Stage 8: a ticket just punched: the puncher's machine shows the pass card (it plays the click 0.35 s in); everyone
	// else hears the click at the punch
	if (NetState.bVerified != bShownVerified)
	{
		bShownVerified = NetState.bVerified;
		if (NetState.bVerified && NetState.VerifiedBy)
		{
			if (ATicketPunch* Punch = ATicketPunch::GetHeldPunch(NetState.VerifiedBy->GetPawn()))
			{
				Punch->PlaySqueeze();
			}
		}
		UTicketCheckComponent* TicketCheck = NetState.bVerified ? UTicketCheckComponent::Get(this) : nullptr;
		if (TicketCheck && GetNetMode() != NM_DedicatedServer)
		{
			const APlayerController* LocalPC = nullptr;
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (It->Get() && It->Get()->IsLocalController())
				{
					LocalPC = It->Get();
					break;
				}
			}
			if (LocalPC && NetState.VerifiedBy && LocalPC->PlayerState == NetState.VerifiedBy)
			{
				TicketCheck->ShowPassCard(this, LocalPC);
			}
			else
			{
				TicketCheck->PlayRemotePunchSound(this, NetState.VerifiedBy ? NetState.VerifiedBy->GetPawn() : nullptr);
			}
		}
	}
	UpdateStowawayLoops();
	UpdateShoreSounds();
}

void APassengerCharacter::PlaySpeechSound(EPassengerSpeechTone Tone)
{
	USoundBase* Sound = nullptr;
	if (Tone == EPassengerSpeechTone::Grumble)
	{
		Sound = GrumbleSound ? GrumbleSound.Get() : ComplainSound.Get();
	}
	else if (Tone == EPassengerSpeechTone::Happy)
	{
		Sound = AhhSound;
	}
	else if (Tone == EPassengerSpeechTone::Served)
	{
		if (ServeSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ServeSound, GetActorLocation());
		}
		Sound = AhhSound;
	}
	else if (Tone == EPassengerSpeechTone::Knock)
	{
		Sound = KnockSound;
	}
	else if (Tone == EPassengerSpeechTone::Snore)
	{
		Sound = SnoreSound;
	}
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}

bool APassengerCharacter::IsBelted() const
{
	return NetState.Seat && NetState.Seat->GetOccupant() == this && NetState.Seat->IsBelted();
}

bool APassengerCharacter::IsOnTheFloor() const
{
	return NetState.Reaction == EPassengerReaction::KnockedDown || NetState.Reaction == EPassengerReaction::Thrown
		|| NetState.Reaction == EPassengerReaction::GettingUp;
}

// ---------------------------------------------------------------------------------------------------------------
// Every machine: body from the replicated state

void APassengerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Stage 11: outside (or the tug coming) the HUD's float pill is the one label: hide the rest, show them again inside
	const UOutsideStateComponent* OutsideState = UOutsideStateComponent::Get(this);
	const bool bOutsideNow = OutsideState && (OutsideState->IsOutside() || OutsideState->IsTugCalled());
	if (bOutsideNow != bLabelsHiddenOutside)
	{
		bLabelsHiddenOutside = bOutsideNow;
		UpdateMoodDisplay();
	}

	// The labels turn to this machine's camera (cosmetic, local)
	const APlayerController* LocalPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const bool bHaveCamera = LocalPC && LocalPC->PlayerCameraManager;
	const FVector CameraLocation = bHaveCamera ? LocalPC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	auto FaceCamera = [bHaveCamera, &CameraLocation](USceneComponent* Component)
	{
		if (bHaveCamera && Component && Component->IsVisible())
		{
			const FVector ToCamera = CameraLocation - Component->GetComponentLocation();
			Component->SetWorldRotation(FRotator(0.0f, ToCamera.Rotation().Yaw, 0.0f));
		}
	};

	if (bShowDebugLabel && DebugLabel && !NetState.bRemoved)
	{
		FaceCamera(DebugLabel);
		UpdateLabel();
	}
	FaceCamera(MoodText);
	FaceCamera(SpeechText);

	// Switch-on S2 (every machine, cosmetic): the telescope's clockwork kept going while they look
	if (TelescopeTickAudio)
	{
		KeepTelescopeTickPlaying();
	}

	// Stage 8 (every machine, cosmetic): the tired stowaway's pant bob, and its pant / scamper loop kept going
	if (NetState.bStowaway)
	{
		if (IsStowawayPanting())
		{
			ApplyMeshPose();
		}
		KeepStowawayLoopPlaying();
		// Round 7: a crew pawn that turns up mid slip-past (late replication, a respawn) is ignored too
		if (NetState.bSlipPastCrew || SlipIgnoredCrew.Num() > 0)
		{
			UpdateSlipPastCollision();
		}
	}

	// Stage 9 (every machine, cosmetic): the offer beats (the rummage, the turn away, the sulk's huff, the buy's hat and
	// wad) and the thinking bubble's dots
	if (ShownOffer != EStowawayOffer::None || NetState.bSulking)
	{
		if (IsOfferBeatAnimating())
		{
			ApplyMeshPose();
			TickOfferProps();
		}
		if (ShownOffer == EStowawayOffer::Thinking && IconBaseMaterial)
		{
			const int32 Dots = FMath::Clamp(1 + FMath::FloorToInt(static_cast<float>(GetOfferBeatElapsed())), 1, 3);
			if (Dots != ShownThinkingDots)
			{
				UpdateMoodDisplay();
			}
		}
	}

	// The want bubble sits beside the face, on the reader's right
	if (bHaveCamera && WantIcon && WantIcon->IsVisible() && MoodIcon)
	{
		const FVector ToCamera = (CameraLocation - MoodIcon->GetComponentLocation()).GetSafeNormal2D();
		const FVector ReaderRight(ToCamera.Y, -ToCamera.X, 0.0f);
		const float Side = (MoodIcon->IsVisible() ? 0.5f * (MoodIconSizeCm + WantIconSizeCm) + 2.0f : 0.0f);
		WantIcon->SetWorldLocation(MoodIcon->GetComponentLocation() + ReaderRight * Side);
	}
	// Stage 8: the verified tick on the face's lower left (the reader's left, a little down)
	if (bHaveCamera && VerifiedIcon && VerifiedIcon->IsVisible() && MoodIcon)
	{
		const FVector ToCamera = (CameraLocation - MoodIcon->GetComponentLocation()).GetSafeNormal2D();
		const FVector ReaderRight(ToCamera.Y, -ToCamera.X, 0.0f);
		VerifiedIcon->SetWorldLocation(MoodIcon->GetComponentLocation() - ReaderRight * VerifiedIconOffsetCm.X - FVector(0.0f, 0.0f, VerifiedIconOffsetCm.Y));
	}

	if (SpeechText && SpeechShownUntil >= 0.0 && GetWorld() && GetWorld()->GetTimeSeconds() >= SpeechShownUntil)
	{
		SpeechShownUntil = -1.0;
		SpeechText->SetVisibility(false);
	}

	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}

	ThinkAccumulator += DeltaSeconds;
	if (ThinkAccumulator >= ThinkIntervalSeconds)
	{
		ThinkAccumulator = 0.0f;
		Think();
	}
}

void APassengerCharacter::OnRep_NetState()
{
	PlayStateSounds();
	RefreshBody();
}

bool APassengerCharacter::IsStowawayPanting() const
{
	return NetState.bStowaway && !NetState.bRemoved && NetState.StowawayState == EStowawayState::Tired
		&& NetState.Reaction == EPassengerReaction::None && !NetState.CarriedBy && !NetState.Seat;
}

void APassengerCharacter::ApplyMeshPose()
{
	if (!bPoseMeshForReactions || !GetMesh() || !bMeshBaseCaptured)
	{
		return;
	}
	FQuat Pose = MeshBaseRotation.Quaternion();
	FVector Offset = MeshBaseLocation;
	switch (NetState.Reaction)
	{
	case EPassengerReaction::KnockedDown:
	case EPassengerReaction::Thrown:
		Pose = FQuat(FVector::ForwardVector, UE_HALF_PI) * Pose;
		break;
	case EPassengerReaction::GettingUp:
		Pose = FQuat(FVector::ForwardVector, UE_HALF_PI * 0.5f) * Pose;
		break;
	case EPassengerReaction::Stumble:
		Pose = FQuat(FVector::RightVector, FMath::DegreesToRadians(15.0f)) * Pose;
		break;
	default:
		if (NetState.bAsleep && !NetState.CarriedBy)
		{
			// Stage 13: lying down asleep (placeholder pose until an AnimBP plays the bench lie)
			Pose = FQuat(FVector::ForwardVector, UE_HALF_PI) * Pose;
		}
		else if (NetState.Seat)
		{
			Offset.Z -= SeatedMeshDropCm;
		}
		else if (IsStowawayPanting())
		{
			// Stage 8 (2P test): the tired stowaway pants: bent forward from the feet, the body bobbing with each breath
			// (procedural, local clock: cosmetic only; Tick re-poses it every frame while it pants)
			using namespace TTMPassengerCharLocal;
			const double LocalNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			const float Breath = FMath::Sin(static_cast<float>(FMath::Fmod(LocalNow * PaxPantHz, 1.0)) * UE_TWO_PI);
			Offset.Z -= PaxPantBobCm * (0.5f + 0.5f * Breath);
			Pose = FQuat(FVector::RightVector, FMath::DegreesToRadians(PaxPantLeanDeg + PaxPantRockDeg * Breath)) * Pose;
		}
		break;
	}
	// Stage 9: the offer beats on top (standing or seated; not while knocked down, thrown or carried)
	if (NetState.Reaction == EPassengerReaction::None && !NetState.CarriedBy && (ShownOffer != EStowawayOffer::None || NetState.bSulking))
	{
		using namespace TTMPassengerCharLocal;
		const float Elapsed = static_cast<float>(GetOfferBeatElapsed());
		if (ShownOffer == EStowawayOffer::Thinking)
		{
			// The rummage: four pats, alternating left and right
			for (int32 Pat = 0; Pat < UE_ARRAY_COUNT(PaxOfferPatTimes); ++Pat)
			{
				const float Since = Elapsed - PaxOfferPatTimes[Pat];
				if (Since >= 0.0f && Since < PaxOfferPatDownSeconds + PaxOfferPatUpSeconds)
				{
					const float Depth = Since < PaxOfferPatDownSeconds ? Since / PaxOfferPatDownSeconds
						: 1.0f - (Since - PaxOfferPatDownSeconds) / PaxOfferPatUpSeconds;
					Offset.Z -= PaxOfferPatDipCm * Depth;
					Pose = FQuat(FVector::ForwardVector, FMath::DegreesToRadians((Pat % 2 == 0 ? 1.0f : -1.0f) * PaxOfferPatRollDeg * Depth)) * Pose;
				}
			}
		}
		else if ((ShownOffer == EStowawayOffer::Refused && Elapsed < PaxOfferRefuseHoldSeconds) || NetState.bSulking)
		{
			// Turned away, chin up; the sulk huffs (a 1 degree sway at 0.5 Hz)
			const float Turn = NetState.bSulking ? 1.0f : FMath::Clamp(Elapsed / PaxOfferTurnSeconds, 0.0f, 1.0f);
			const double LocalNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			const float Sway = NetState.bSulking ? PaxSulkSwayDeg * FMath::Sin(static_cast<float>(FMath::Fmod(LocalNow * PaxSulkSwayHz, 1.0)) * UE_TWO_PI) : 0.0f;
			Pose = FQuat(FVector::UpVector, FMath::DegreesToRadians(PaxOfferTurnAwayDeg * Turn))
				* FQuat(FVector::RightVector, FMath::DegreesToRadians(-PaxOfferLeanBackDeg * Turn))
				* FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Sway)) * Pose;
		}
	}

	// Simulated proxies (every client) re-place the mesh each frame from the cached base offset (network smoothing):
	// cache the pose there too, or clients see a seated passenger standing on the seat (Docs/Gotchas.md)
	CacheInitialMeshOffset(Offset, Pose.Rotator());
	GetMesh()->SetRelativeLocationAndRotation(Offset, Pose.Rotator());
}

void APassengerCharacter::RefreshBody()
{
	if (!bLookApplied && !NetState.PassengerId.IsNone())
	{
		ApplyLook();
	}

	// Stage 8: the stowaway hidden in the rack is a suitcase with legs (the body hidden, the capsule the case's size);
	// collision and capsule size are not replicated, so every machine sets them from the state
	const bool bCaseShape = NetState.bStowaway && !NetState.bRemoved && NetState.StowawayState == EStowawayState::Hidden
		&& NetState.StowawaySpot == EStowawaySpot::Rack;
	if (bCaseShape != bStowawayCaseShape)
	{
		bStowawayCaseShape = bCaseShape;
		if (UCapsuleComponent* Capsule = GetCapsuleComponent())
		{
			Capsule->SetCapsuleHalfHeight(bCaseShape ? TTMPassengerCharLocal::PaxCaseHalfHeight : TTMPassengerCharLocal::PaxStandHalfHeight);
		}
		if (GetMesh())
		{
			GetMesh()->SetVisibility(!bCaseShape, true);
		}
		if (StowawayCase)
		{
			if (bCaseShape && !StowawayCase->GetStaticMesh())
			{
				UStaticMesh* Case = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TTMPassengerCharLocal::PaxCaseMeshName)));
				if (!Case)
				{
					Case = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TTMPassengerCharLocal::PaxCaseStandInName)));
				}
				StowawayCase->SetStaticMesh(Case);
			}
			StowawayCase->SetVisibility(bCaseShape);
		}
	}

	// Stage 8: the stowaway hidden in the toilet is out of the world like a removed passenger
	const bool bHiddenInToilet = NetState.bStowaway && NetState.StowawayState == EStowawayState::Hidden && !bCaseShape;
	if (NetState.bRemoved || bHiddenInToilet)
	{
		// Walked off by the ground crew: gone for everyone until MissionStart destroys it
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		if (DebugLabel)
		{
			DebugLabel->SetVisibility(false);
		}
		UpdateMoodDisplay();
		UpdateLeaderCollisionIgnore();
		UpdateSlipPastCollision();
		return;
	}

	SetActorHiddenInGame(false);
	UpdateLeaderCollisionIgnore();
	UpdateSlipPastCollision();
	SetActorEnableCollision(true);

	// Collision is not replicated: every machine sets it from the state. Carried = no collision (on the shoulder);
	// seated = traces only (the seat and the people in the aisle are not pushed)
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		const ECollisionEnabled::Type Wanted = NetState.CarriedBy ? ECollisionEnabled::NoCollision
			: (NetState.Seat ? ECollisionEnabled::QueryOnly : ECollisionEnabled::QueryAndPhysics);
		if (Capsule->GetCollisionEnabled() != Wanted)
		{
			Capsule->SetCollisionEnabled(Wanted);
		}
	}

	ApplyMeshPose();

	// The over-head rows drop with the seated pose
	const float RowDrop = (NetState.Seat && NetState.Reaction == EPassengerReaction::None) ? SeatedMeshDropCm : 0.0f;
	if (MoodIcon)
	{
		MoodIcon->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxMoodRowZ - RowDrop));
	}
	if (MoodText)
	{
		MoodText->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxMoodRowZ - 8.0f - RowDrop));
	}
	if (SpeechText)
	{
		SpeechText->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxSpeechRowZ - RowDrop));
	}
	if (DebugLabel)
	{
		DebugLabel->SetRelativeLocation(FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxDebugRowZ - RowDrop));
	}

	UpdateOfferBeats();
	UpdateMoodDisplay();
	UpdateLabel();
	UpdatePassProp();
}

double APassengerCharacter::GetOfferBeatElapsed() const
{
	const UWorld* World = GetWorld();
	return (World && OfferBeatStartTime >= 0.0) ? World->GetTimeSeconds() - OfferBeatStartTime : 1000.0;
}

void APassengerCharacter::UpdateOfferBeats()
{
	// Every machine, from the replicated offer state: a new beat starts its clock and its sound
	if (NetState.StowawayOffer == ShownOffer)
	{
		return;
	}
	const EStowawayOffer Previous = ShownOffer;
	ShownOffer = NetState.StowawayOffer;
	const UWorld* World = GetWorld();
	OfferBeatStartTime = World ? World->GetTimeSeconds() : 0.0;
	ShownThinkingDots = 0;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (ShownOffer == EStowawayOffer::Thinking)
	{
		if (!PocketPatSound) { PocketPatSound = TTMEva::LoadEvaSfx(TEXT("SFX_PocketPat")); }
		if (PocketPatSound) { UGameplayStatics::PlaySoundAtLocation(this, PocketPatSound, GetActorLocation()); }
	}
	else if (ShownOffer == EStowawayOffer::Bought)
	{
		if (!WalkUpFareSound) { WalkUpFareSound = TTMEva::LoadEvaSfx(TEXT("SFX_WalkUpFare"), TEXT("SFX_FullDing")); }
		if (WalkUpFareSound) { UGameplayStatics::PlaySoundAtLocation(this, WalkUpFareSound, GetActorLocation()); }
	}
	if (ShownOffer == EStowawayOffer::None || Previous == EStowawayOffer::Thinking)
	{
		// The rummage is over: the body back to its plain pose
		ApplyMeshPose();
	}
}

bool APassengerCharacter::IsOfferBeatAnimating() const
{
	const double Elapsed = GetOfferBeatElapsed();
	switch (ShownOffer)
	{
	case EStowawayOffer::Thinking:	return Elapsed < TTMPassengerCharLocal::PaxOfferThinkBeatSeconds + 0.5;
	case EStowawayOffer::Refused:	return NetState.bSulking || Elapsed < TTMPassengerCharLocal::PaxOfferRefuseHoldSeconds + 0.1;
	case EStowawayOffer::Bought:	return Elapsed < TTMPassengerCharLocal::PaxBuyPassUntilSeconds + 0.1;
	default:						return NetState.bSulking;
	}
}

void APassengerCharacter::TickOfferProps()
{
	using namespace TTMPassengerCharLocal;

	if (ShownOffer != EStowawayOffer::Bought)
	{
		return;
	}
	const float Elapsed = static_cast<float>(GetOfferBeatElapsed());

	// The money was under the hat: it rises 10 cm and tips back, then comes down
	if (HatMesh && !bHatOnBubble && HatMesh->GetStaticMesh())
	{
		if (!bHatRestCaptured)
		{
			HatRestTransform = HatMesh->GetRelativeTransform();
			bHatRestCaptured = true;
		}
		const float Down = PaxBuyHatUpSeconds + PaxBuyHatHoldSeconds;
		const float Lift = Elapsed < PaxBuyHatUpSeconds ? Elapsed / PaxBuyHatUpSeconds
			: (Elapsed < Down ? 1.0f : FMath::Clamp(1.0f - (Elapsed - Down) / PaxBuyHatUpSeconds, 0.0f, 1.0f));
		HatMesh->SetRelativeTransform(HatRestTransform);
		if (Lift > 0.0f)
		{
			HatMesh->AddWorldOffset(FVector(0.0f, 0.0f, PaxBuyHatLiftCm * Lift));
			HatMesh->AddWorldRotation(FQuat(GetActorRightVector(), FMath::DegreesToRadians(-PaxBuyHatTipDeg * Lift)));
		}
	}

	// The cash wad in hand as the hat comes down, until the punched pass takes its place
	const bool bWad = Elapsed >= PaxBuyHatUpSeconds * 2.0f + PaxBuyHatHoldSeconds && Elapsed < PaxBuyWadUntilSeconds;
	if (bWad && !CashWadProp)
	{
		if (UStaticMesh* Wad = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Stowaway_CashWad")))))
		{
			USkeletalMeshComponent* BodyMesh = GetMesh();
			CashWadProp = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			CashWadProp->SetStaticMesh(Wad);
			CashWadProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			CashWadProp->SetCanEverAffectNavigation(false);
			CashWadProp->SetupAttachment(BodyMesh, (BodyMesh && BodyMesh->DoesSocketExist(PaxPassHandSocket)) ? PaxPassHandSocket : PaxPassHandBone);
			CashWadProp->RegisterComponent();
		}
	}
	if (CashWadProp)
	{
		CashWadProp->SetVisibility(bWad);
		PaxPlaceOfferProp(*this, CashWadProp, bWad, 0.0f);
	}
	// The pass shows from the wad's end (UpdatePassProp holds it back until then)
	UpdatePassProp();
}

void APassengerCharacter::SetHatOnBubble(UStaticMeshComponent* Bubble)
{
	using namespace TTMPassengerCharLocal;

	if (!HatMesh)
	{
		return;
	}
	const bool bWant = Bubble && Bubble->DoesSocketExist(PaxBubbleHatSocket);
	if (bWant == bHatOnBubble)
	{
		return;
	}
	if (bWant)
	{
		if (!bHatRestCaptured)
		{
			HatRestTransform = HatMesh->GetRelativeTransform();
			bHatRestCaptured = true;
		}
		HatMesh->AttachToComponent(Bubble, FAttachmentTransformRules::KeepRelativeTransform, PaxBubbleHatSocket);
		// The snap-brim's roll by the hat itself, so a stowaway who bought a fare keeps it
		const UStaticMesh* HatShape = HatMesh->GetStaticMesh();
		const bool bSnapBrim = NetState.bStowaway || (HatShape && HatShape->GetName().Contains(TEXT("SnapBrim")));
		HatMesh->SetRelativeTransform(FTransform(FRotator(0.0f, 0.0f, bSnapBrim ? PaxBubbleHatRollDeg : 0.0f)));
	}
	else
	{
		HatMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
		HatMesh->SetRelativeTransform(HatRestTransform);
	}
	bHatOnBubble = bWant;
}

UMaterialInterface* APassengerCharacter::ResolveIconMaterial(bool bWant, uint8 Key)
{
	// A ready material for this band / want wins; else the base sprite material with this band's / want's texture
	if (bWant)
	{
		if (const TObjectPtr<UMaterialInterface>* Ready = WantIconMaterials.Find(static_cast<EPassengerWant>(Key)); Ready && *Ready)
		{
			return *Ready;
		}
	}
	else if (const TObjectPtr<UMaterialInterface>* Ready = MoodIconMaterials.Find(static_cast<EPassengerMoodBand>(Key)); Ready && *Ready)
	{
		return *Ready;
	}

	const TObjectPtr<UTexture2D>* Texture = bWant ? WantIconTextures.Find(static_cast<EPassengerWant>(Key))
		: MoodIconTextures.Find(static_cast<EPassengerMoodBand>(Key));
	if (!IconBaseMaterial || !Texture || !*Texture)
	{
		return nullptr;
	}
	TObjectPtr<UMaterialInstanceDynamic>& Instance = bWant ? WantIconInstance : MoodIconInstance;
	if (!Instance)
	{
		Instance = UMaterialInstanceDynamic::Create(IconBaseMaterial, this);
	}
	Instance->SetTextureParameterValue(IconTextureParameter, *Texture);
	return Instance;
}

void APassengerCharacter::UpdateMoodDisplay()
{
	// Every machine, from the replicated state: the face (band), the want bubble, or their text fallback
	// Stage 8: a stowaway shows no face until it is caught (then it sulks like a passenger)
	const bool bShow = !NetState.bRemoved && !NetState.PassengerId.IsNone() && NetState.Status != EPassengerStatus::LeftBehind
		&& (!NetState.bStowaway || NetState.StowawayState == EStowawayState::Caught || NetState.StowawayState == EStowawayState::Seated);
	const EPassengerMoodBand Band = NetState.MoodBand;
	const EPassengerWant Want = NetState.Want;
	// Stage 13: asleep shows the Zzz sticker where the want bubble sits (wants are forgotten once docked)
	const bool bAsleepIcon = NetState.bAsleep;

	UMaterialInterface* FaceMaterial = nullptr;
	UMaterialInterface* WantMaterial = nullptr;
	if (bShow)
	{
		FaceMaterial = ResolveIconMaterial(false, static_cast<uint8>(Band));
		// Stage 9: thinking it over: one, two, three dots in the bubble where the want sits (one more each second)
		if (ShownOffer == EStowawayOffer::Thinking && IconBaseMaterial)
		{
			if (ThinkingIconTextures.Num() == 0)
			{
				for (const TCHAR* IconName : { TEXT("T_Pax_Thinking_1"), TEXT("T_Pax_Thinking_2"), TEXT("T_Pax_Thinking_3") })
				{
					ThinkingIconTextures.Add(TTMEva::LoadEvaIcon(IconName));
				}
			}
			ShownThinkingDots = FMath::Clamp(1 + FMath::FloorToInt(static_cast<float>(GetOfferBeatElapsed())), 1, 3);
			if (UTexture2D* Dots = ThinkingIconTextures[ShownThinkingDots - 1])
			{
				if (!WantIconInstance)
				{
					WantIconInstance = UMaterialInstanceDynamic::Create(IconBaseMaterial, this);
				}
				WantIconInstance->SetTextureParameterValue(IconTextureParameter, Dots);
				WantMaterial = WantIconInstance;
			}
		}
		else if (bAsleepIcon)
		{
			if (IconBaseMaterial && AsleepIconTexture)
			{
				if (!WantIconInstance)
				{
					WantIconInstance = UMaterialInstanceDynamic::Create(IconBaseMaterial, this);
				}
				WantIconInstance->SetTextureParameterValue(IconTextureParameter, AsleepIconTexture);
				WantMaterial = WantIconInstance;
			}
		}
		else
		{
			WantMaterial = Want != EPassengerWant::None ? ResolveIconMaterial(true, static_cast<uint8>(Want)) : nullptr;
		}
	}

	// Also rebuild when the billboards hold a different material than the one resolved now: the first call can come
	// before PassengerId replicates or is set (bShow false, no elements), and band/want stay the same once it is shown
	const auto PaxBillboardMaterial = [](const UMaterialBillboardComponent* Billboard) -> const UMaterialInterface*
	{
		return (Billboard && Billboard->Elements.Num() > 0) ? Billboard->Elements[0].Material.Get() : nullptr;
	};
	const bool bMaterialsStale = (MoodIcon && PaxBillboardMaterial(MoodIcon) != FaceMaterial)
		|| (WantIcon && PaxBillboardMaterial(WantIcon) != WantMaterial);

	if (!bIconsApplied || bMaterialsStale || Band != ShownIconBand || Want != ShownIconWant || bAsleepIcon != bShownIconAsleep)
	{
		bIconsApplied = true;
		ShownIconBand = Band;
		ShownIconWant = Want;
		bShownIconAsleep = bAsleepIcon;
		if (MoodIcon)
		{
			TArray<FMaterialSpriteElement> Elements;
			if (FaceMaterial)
			{
				FMaterialSpriteElement& Element = Elements.AddDefaulted_GetRef();
				Element.Material = FaceMaterial;
				Element.bSizeIsInScreenSpace = false;
				// The billboard quad spans +-BaseSize, so half the size gives an icon MoodIconSizeCm across
				Element.BaseSizeX = 0.5f * MoodIconSizeCm;
				Element.BaseSizeY = 0.5f * MoodIconSizeCm;
			}
			MoodIcon->SetElements(Elements);
		}
		if (WantIcon)
		{
			TArray<FMaterialSpriteElement> Elements;
			if (WantMaterial)
			{
				FMaterialSpriteElement& Element = Elements.AddDefaulted_GetRef();
				Element.Material = WantMaterial;
				Element.bSizeIsInScreenSpace = false;
				Element.BaseSizeX = 0.5f * WantIconSizeCm;
				Element.BaseSizeY = 0.5f * WantIconSizeCm;
			}
			WantIcon->SetElements(Elements);
		}
	}
	if (MoodIcon)
	{
		MoodIcon->SetVisibility(bShow && !bLabelsHiddenOutside && FaceMaterial != nullptr);
	}
	if (WantIcon)
	{
		WantIcon->SetVisibility(bShow && !bLabelsHiddenOutside && WantMaterial != nullptr);
	}

	if (MoodText)
	{
		FString Text;
		if (bShow && !FaceMaterial)
		{
			Text = FString(TTMPassengerCharLocal::PaxMoodBandLabel(Band)).ToUpper();
		}
		if (bShow && bAsleepIcon && !WantMaterial)
		{
			Text = Text.IsEmpty() ? FString(TEXT("ZZZ")) : FString::Printf(TEXT("ZZZ<br>%s"), *Text);
		}
		else if (bShow && Want != EPassengerWant::None && !WantMaterial)
		{
			const TCHAR* WantLabel = Want == EPassengerWant::Drink ? TEXT("WANTS A DRINK")
				: Want == EPassengerWant::Calm ? TEXT("NEEDS CALMING")
				: Want == EPassengerWant::CheckCrate ? TEXT("WORRIED ABOUT HIS CRATE") : TEXT("WANTS TO STRETCH");
			Text = Text.IsEmpty() ? FString(WantLabel) : FString::Printf(TEXT("%s<br>%s"), WantLabel, *Text);
		}
		// Stage 8: the tick's stand-in until T_Pax_Verified is imported
		if (bShow && NetState.bVerified && !NetState.bStowaway && !(IconBaseMaterial && VerifiedIconTexture))
		{
			Text = Text.IsEmpty() ? FString(TEXT("PUNCHED")) : FString::Printf(TEXT("%s<br>PUNCHED"), *Text);
		}
		if (Text != ShownMoodText)
		{
			ShownMoodText = Text;
			MoodText->SetText(FText::FromString(Text));
		}
		// Recoloured on its own: the band can change while the text stays the same (a want label over a face icon)
		const FColor TextColor = UPassengerManifestComponent::GetMoodBandColor(Band).ToFColor(true);
		if (MoodText->TextRenderColor != TextColor)
		{
			MoodText->SetTextRenderColor(TextColor);
		}
		MoodText->SetVisibility(bShow && !bLabelsHiddenOutside && !Text.IsEmpty());
	}

	if (SpeechText && !bShow)
	{
		SpeechText->SetVisibility(false);
		SpeechShownUntil = -1.0;
	}

	// Stage 8: the verified tick, beside the face whenever the face shows (never on a stowaway)
	if (VerifiedIcon)
	{
		const bool bTick = bShow && !bLabelsHiddenOutside && NetState.bVerified && !NetState.bStowaway && MoodIcon && MoodIcon->IsVisible();
		UMaterialInterface* TickMaterial = nullptr;
		if (bTick && IconBaseMaterial && VerifiedIconTexture)
		{
			if (!VerifiedIconInstance)
			{
				VerifiedIconInstance = UMaterialInstanceDynamic::Create(IconBaseMaterial, this);
				VerifiedIconInstance->SetTextureParameterValue(IconTextureParameter, VerifiedIconTexture);
			}
			TickMaterial = VerifiedIconInstance;
		}
		const UMaterialInterface* Shown = VerifiedIcon->Elements.Num() > 0 ? VerifiedIcon->Elements[0].Material.Get() : nullptr;
		if (Shown != TickMaterial && TickMaterial)
		{
			TArray<FMaterialSpriteElement> Elements;
			FMaterialSpriteElement& Element = Elements.AddDefaulted_GetRef();
			Element.Material = TickMaterial;
			Element.bSizeIsInScreenSpace = false;
			Element.BaseSizeX = 0.5f * VerifiedIconSizeCm;
			Element.BaseSizeY = 0.5f * VerifiedIconSizeCm;
			VerifiedIcon->SetElements(Elements);
		}
		VerifiedIcon->SetVisibility(bTick && TickMaterial != nullptr);
	}
}

void APassengerCharacter::ApplyLook()
{
	bLookApplied = true;

	// The roster look (MI_Pax_* on every slot); the tint is only a fallback for a passenger without one. Tiny assets in
	// an always-cooked folder: a synchronous load once per passenger is fine.
	UMaterialInterface* Body = NetState.BodyMaterial.IsNull() ? nullptr : NetState.BodyMaterial.LoadSynchronous();
	if (USkeletalMeshComponent* BodyMesh = GetMesh())
	{
		if (Body)
		{
			for (int32 Slot = 0; Slot < BodyMesh->GetNumMaterials(); ++Slot)
			{
				BodyMesh->SetMaterial(Slot, Body);
			}
		}
		else
		{
			if (!NetState.BodyMaterial.IsNull())
			{
				UE_LOG(LogPassengers, Warning, TEXT("%s: body material %s did not load; using the tint."), *NetState.DisplayName, *NetState.BodyMaterial.ToString());
			}
			if (NetState.Tint.A > 0.0f)
			{
				BodyMesh->SetVectorParameterValueOnMaterials(TintParameterName, FVector(NetState.Tint.R, NetState.Tint.G, NetState.Tint.B));
			}
		}
	}

	if (HatMesh)
	{
		UStaticMesh* Hat = NetState.Hat.IsNull() ? nullptr : NetState.Hat.LoadSynchronous();
		if (!Hat && HatMeshes.IsValidIndex(NetState.HatIndex))
		{
			Hat = HatMeshes[NetState.HatIndex];
		}
		HatMesh->SetStaticMesh(Hat);
	}

	if (NetState.bStowaway)
	{
		ApplyStowawayProps();
	}
}

void APassengerCharacter::ApplyStowawayProps()
{
	// Every machine, once: the brief's stowaway variant (Docs/Art/Brief_Stage8_Stowaway.md section 5): the trench skirt,
	// the raised collar and the wayfarers on the body's sockets (the bone if the socket is not there yet). Skipped quietly
	// until pipeline-artist imports them.
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (bStowawayPropsApplied || !BodyMesh)
	{
		return;
	}
	bStowawayPropsApplied = true;

	// The hat pulled low: its own pose on the head bone
	if (HatMesh)
	{
		HatMesh->SetRelativeTransform(StowawayHatTransform);
	}
	struct FPaxStowawayProp
	{
		const TCHAR* Mesh;
		const TCHAR* Socket;
		const TCHAR* Bone;
	};
	static const FPaxStowawayProp PaxStowawayProps[] = {
		{ TEXT("SM_Stowaway_CoatSkirt"), TEXT("CoatSocket"), TEXT("pelvis") },
		{ TEXT("SM_Stowaway_CoatTop"), TEXT("CoatTopSocket"), TEXT("spine_03") },
		{ TEXT("SM_Stowaway_Collar"), TEXT("CollarSocket"), TEXT("neck_01") },
		{ TEXT("SM_Stowaway_Shades"), TEXT("ShadesSocket"), TEXT("head") },
	};
	for (const FPaxStowawayProp& Prop : PaxStowawayProps)
	{
		UStaticMesh* PropMesh = TTMFlightDeckAssets::LoadMeshIfPresent(TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(Prop.Mesh)));
		if (!PropMesh)
		{
			continue;
		}
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->SetStaticMesh(PropMesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		const FName Socket = BodyMesh->DoesSocketExist(FName(Prop.Socket)) ? FName(Prop.Socket) : FName(Prop.Bone);
		Part->SetupAttachment(BodyMesh, Socket);
		Part->RegisterComponent();
	}
}

void APassengerCharacter::UpdateLeaderCollisionIgnore()
{
	// Every machine, from the replicated LedBy: the leader (a predicted player) and the led passenger never block each
	// other, so a led passenger cannot stand in its own leader's way
	APawn* Wanted = (NetState.LedBy && !NetState.bRemoved) ? NetState.LedBy.Get() : nullptr;
	APawn* Old = IgnoredLeader.Get();
	if (Old == Wanted)
	{
		return;
	}

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (Old)
	{
		if (Capsule)
		{
			Capsule->IgnoreActorWhenMoving(Old, false);
		}
		// Leave the leader's side alone while we hang on its shoulder (its movement component owns that ignore)
		UPrimitiveComponent* OldRoot = Cast<UPrimitiveComponent>(Old->GetRootComponent());
		if (OldRoot && GetAttachParentActor() != Old)
		{
			OldRoot->IgnoreActorWhenMoving(this, false);
		}
	}
	if (Wanted)
	{
		if (Capsule)
		{
			Capsule->IgnoreActorWhenMoving(Wanted, true);
		}
		if (UPrimitiveComponent* WantedRoot = Cast<UPrimitiveComponent>(Wanted->GetRootComponent()))
		{
			WantedRoot->IgnoreActorWhenMoving(this, true);
		}
	}
	IgnoredLeader = Wanted;
}

bool APassengerCharacter::WantsSlipPastCollision() const
{
	return NetState.bSlipPastCrew && NetState.bStowaway && !NetState.bRemoved && NetState.StowawayState != EStowawayState::Hidden
		&& !NetState.LedBy && !NetState.CarriedBy;
}

void APassengerCharacter::UpdateSlipPastCollision()
{
	// Every machine, from the replicated bSlipPastCrew: the revealed stowaway and every crew pawn ignore each other both
	// ways, so it runs straight past (and through) a crew member and no client's predicted walk snags on it (round 7)
	TArray<APawn*, TInlineAllocator<4>> Wanted;
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (GameState && WantsSlipPastCollision())
	{
		for (const APlayerState* CrewState : GameState->PlayerArray)
		{
			APawn* Member = CrewState ? CrewState->GetPawn() : nullptr;
			if (Member && Member != this)
			{
				Wanted.Add(Member);
			}
		}
	}
	if (Wanted.Num() == 0 && SlipIgnoredCrew.Num() == 0)
	{
		return;
	}

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const APawn* Leader = IgnoredLeader.Get();
	for (int32 Index = SlipIgnoredCrew.Num() - 1; Index >= 0; --Index)
	{
		APawn* Old = SlipIgnoredCrew[Index].Get();
		if (Old && Wanted.Contains(Old))
		{
			continue;
		}
		SlipIgnoredCrew.RemoveAt(Index);
		// The leader keeps its own ignore (UpdateLeaderCollisionIgnore); the carrier's side belongs to its movement
		if (!Old || Old == Leader)
		{
			continue;
		}
		if (Capsule)
		{
			Capsule->IgnoreActorWhenMoving(Old, false);
		}
		UPrimitiveComponent* OldRoot = Cast<UPrimitiveComponent>(Old->GetRootComponent());
		if (OldRoot && GetAttachParentActor() != Old)
		{
			OldRoot->IgnoreActorWhenMoving(this, false);
		}
	}
	for (APawn* Member : Wanted)
	{
		UPrimitiveComponent* MemberRoot = Cast<UPrimitiveComponent>(Member->GetRootComponent());
		const bool bTracked = SlipIgnoredCrew.Contains(Member);
		const bool bMine = !Capsule || TTMPassengerCharLocal::PaxSlipIgnores(Capsule, Member);
		const bool bTheirs = !MemberRoot || TTMPassengerCharLocal::PaxSlipIgnores(MemberRoot, this);
		if (bTracked && bMine && bTheirs)
		{
			continue;
		}
		// Both sides, checked every call: other code (a put-down, a grab release) can take an actor out of a move-ignore
		// list it shares with us (round 8)
		if (Capsule && !bMine)
		{
			Capsule->IgnoreActorWhenMoving(Member, true);
		}
		if (MemberRoot && !bTheirs)
		{
			MemberRoot->IgnoreActorWhenMoving(this, true);
		}
		if (bTracked)
		{
			UE_LOG(LogPassengers, Warning, TEXT("[Stowaway] %s slip-past: the ignore with %s was gone (%s%s); applied again (%s)."), *NetState.DisplayName,
				*GetNameSafe(Member), bMine ? TEXT("") : TEXT("ours "), bTheirs ? TEXT("") : TEXT("theirs"), HasAuthority() ? TEXT("server") : TEXT("client"));
		}
		else
		{
			SlipIgnoredCrew.Add(Member);
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s slip-past: ignoring %s both ways (%s)."), *NetState.DisplayName, *GetNameSafe(Member),
				HasAuthority() ? TEXT("server") : TEXT("client"));
		}
	}
}

bool APassengerCharacter::IsSlipPastRunning() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return NetState.bSlipPastCrew && Now < SlipPastUntil;
}

bool APassengerCharacter::OverlapsCrewCapsule() const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!Capsule || !GameState)
	{
		return false;
	}
	const FVector Here = Capsule->GetComponentLocation();
	for (const APlayerState* CrewState : GameState->PlayerArray)
	{
		const APawn* Member = CrewState ? CrewState->GetPawn() : nullptr;
		const UCapsuleComponent* MemberCapsule = Member ? Cast<UCapsuleComponent>(Member->GetRootComponent()) : nullptr;
		if (!MemberCapsule)
		{
			continue;
		}
		const FVector There = MemberCapsule->GetComponentLocation();
		if (FMath::Abs(There.Z - Here.Z) < Capsule->GetScaledCapsuleHalfHeight() + MemberCapsule->GetScaledCapsuleHalfHeight()
			&& FVector::Dist2D(Here, There) < Capsule->GetScaledCapsuleRadius() + MemberCapsule->GetScaledCapsuleRadius() + TTMPassengerCharLocal::PaxSlipOverlapSlackCm)
		{
			return true;
		}
	}
	return false;
}

void APassengerCharacter::ThinkSlipPast(double Now)
{
	// Server. Led, carried or removed: over at once (the leader has its own ignore). Else once the reveal's second wind is
	// over (or it stopped running), as soon as it overlaps no crew member, so crew collision never comes back inside one
	if (!HasAuthority() || !NetState.bSlipPastCrew)
	{
		return;
	}
	const bool bLoose = !NetState.bRemoved && !NetState.LedBy && !NetState.CarriedBy;
	const bool bRunOver = Now >= SlipPastUntil || NetState.StowawayState != EStowawayState::Bolting;
	if (bLoose && (!bRunOver || OverlapsCrewCapsule()))
	{
		return;
	}
	NetState.bSlipPastCrew = false;
	SlipPastUntil = 0.0;
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stops slipping past the crew (crew collision back on)."), *NetState.DisplayName);
	CommitNetState();
}

void APassengerCharacter::UpdateLabel()
{
	if (!DebugLabel)
	{
		return;
	}

	// Stage 11 (art Review 3 item 4): one label per person outside: the HUD's float pill, not the seat and belt tag
	const bool bOutside = bLabelsHiddenOutside;
	DebugLabel->SetVisibility(bShowDebugLabel && !NetState.bRemoved && !bOutside);
	if (!bShowDebugLabel || NetState.PassengerId.IsNone() || bOutside)
	{
		return;
	}

	FString Where;
	if (NetState.bStowaway && !NetState.Seat)
	{
		Where = FString::Printf(TEXT("STOWAWAY  %s"), *UTicketCheckComponent::GetStowawayStateName(NetState.StowawayState).ToUpper());
	}
	else if (NetState.Seat)
	{
		Where = FString::Printf(TEXT("%s  %s"), *NetState.Seat->GetSeatId().ToString(), IsBelted() ? TEXT("BELT") : TEXT("NO BELT"));
	}
	else
	{
		Where = FString::Printf(TEXT("(%s)  NO BELT"), *NetState.AssignedSeat.ToString());
	}

	FString Extra;
	if (NetState.Reaction != EPassengerReaction::None)
	{
		Extra = FString::Printf(TEXT("<br>%s"), *UPassengerManifestComponent::GetReactionName(NetState.Reaction).ToUpper());
	}
	else if (NetState.bComplaining)
	{
		Extra = NetState.Seat ? FString() : FString(TEXT("<br>HMPH!"));
	}
	// Stage 13: where they are on shore leave and the horn's roll
	if (NetState.ShoreState != EPassengerShoreState::Aboard || NetState.RoundUpBehaviour != EPassengerRoundUp::None || NetState.bAsleep)
	{
		Extra += FString::Printf(TEXT("<br>%s%s%s"), *UShoreLeaveComponent::GetShoreStateName(NetState.ShoreState).ToUpper(),
			NetState.RoundUpBehaviour != EPassengerRoundUp::None ? *FString::Printf(TEXT(" / %s"), *UShoreLeaveComponent::GetRoundUpName(NetState.RoundUpBehaviour).ToUpper()) : TEXT(""),
			NetState.bAsleep ? TEXT(" ZZZ") : TEXT(""));
	}

	const FString Label = FString::Printf(TEXT("%s<br>%s%s"), *NetState.DisplayName, *Where, *Extra);
	if (Label != ShownLabel)
	{
		ShownLabel = Label;
		DebugLabel->SetText(FText::FromString(Label));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server: setup and orders from the manifest

void APassengerCharacter::InitPassenger(const FPassengerRosterEntry& InRoster, const FPassengerRunTuning& InTuning)
{
	Tuning = InTuning;
	NetState.PassengerId = InRoster.PassengerId;
	NetState.DisplayName = InRoster.DisplayName;
	NetState.ShortName = InRoster.ShortName;
	NetState.AssignedSeat = InRoster.AssignedSeat;
	NetState.Tint = InRoster.Tint;
	NetState.HatIndex = InRoster.HatIndex;
	// Stage 14c: the crate they travel with (a fresh flight: no roll yet, no cooldown)
	NetState.FreightId = InRoster.FreightId;
	NetState.bFretting = false;
	bFreightRolled = false;
	bFreightRollHitPending = false;
	FreightRollTime = -1.0;
	bFreightSampleValid = false;
	bCheckCrateServedPaid = false;
	bFreightGiveUpPaid = false;
	bWaitingAtFreightPad = false;
	CheckCrateClosedTime = -1000.0;

	// The look: the roster's own, else the brief's fixed look for this id (P-01..P-06)
	TSoftObjectPtr<UMaterialInterface> DefaultMaterial;
	TSoftObjectPtr<UStaticMesh> DefaultHat;
	FPassengerRosterEntry::GetDefaultLook(InRoster.PassengerId, DefaultMaterial, DefaultHat);
	NetState.BodyMaterial = InRoster.BodyMaterial.IsNull() ? DefaultMaterial : InRoster.BodyMaterial;
	NetState.Hat = InRoster.Hat.IsNull() ? DefaultHat : InRoster.Hat;
	NetState.Status = EPassengerStatus::AtGate;
	Goal = EPassengerGoal::Wait;
	SetWalkSpeed(Tuning.WalkSpeedCmS);

	// Stage 12: everyone starts the run at MoodStart
	Mood = FMath::Clamp(Tuning.MoodStart, 0.0f, 100.0f);
	NetState.Mood = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Mood), 0, 100));
	NetState.MoodBand = Tuning.GetMoodBand(Mood);
	CommitNetState();
}

void APassengerCharacter::CommitNetState()
{
	ForceNetUpdate();
	PlayStateSounds();
	RefreshBody();
	if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
	{
		Manifest->NotifyPassengerChanged();
	}
}

void APassengerCharacter::SetStatus(EPassengerStatus NewStatus)
{
	if (NetState.Status != NewStatus)
	{
		NetState.Status = NewStatus;
		ForceNetUpdate();
	}
}

void APassengerCharacter::Release(bool bInDawdle, bool bInWrongSeat)
{
	if (bReleased)
	{
		return;
	}

	// Mid step-aside in the queue: back to waiting first, so the release below sees it
	if (Goal == EPassengerGoal::StepAside)
	{
		if (APassengerAIController* AI = GetPassengerController())
		{
			AI->StopWalking();
		}
		Goal = GoalBeforeStep == EPassengerGoal::StepAside ? EPassengerGoal::Wait : GoalBeforeStep;
	}

	bReleased = true;
	bWillDawdle = bInDawdle;
	bWantsWrongSeat = bInWrongSeat;
	NextRepathTime = 0.0;

	// A dawdler picks one dawdle point on the way (none in the level: straight to the seat)
	if (bWillDawdle)
	{
		TArray<APassengerDawdlePoint*> Points;
		for (TActorIterator<APassengerDawdlePoint> It(GetWorld()); It; ++It)
		{
			Points.Add(*It);
		}
		if (Points.Num() > 0)
		{
			APassengerDawdlePoint* Point = Points[FMath::RandRange(0, Points.Num() - 1)];
			DawdlePoint = Point;
			const FVector2D Spread = FMath::RandPointInCircle(Point->RadiusCm);
			DawdleSpot = Point->GetActorLocation() + FVector(Spread.X, Spread.Y, 0.0f);
			Goal = EPassengerGoal::ToDawdle;
		}
		else
		{
			bWillDawdle = false;
		}
	}

	if (!bWillDawdle && Goal == EPassengerGoal::Wait)
	{
		Goal = EPassengerGoal::ToSeat;
	}
	CommitNetState();
}

void APassengerCharacter::ForceDawdle()
{
	if (!bReleased)
	{
		Release(true, false);
		return;
	}
	if (NetState.Seat || NetState.LedBy || NetState.CarriedBy)
	{
		return;
	}
	bWillDawdle = false;
	Goal = EPassengerGoal::Wait;
	bReleased = false;
	Release(true, bWantsWrongSeat);
}

void APassengerCharacter::FinalCall(bool bOutsideShip)
{
	if (!bOutsideShip)
	{
		return;
	}

	bHurry = true;
	if (Goal == EPassengerGoal::StepAside && (GoalBeforeStep == EPassengerGoal::ToDawdle || GoalBeforeStep == EPassengerGoal::Dawdling))
	{
		GoalBeforeStep = EPassengerGoal::ToSeat;
	}
	if (Goal == EPassengerGoal::ToDawdle || Goal == EPassengerGoal::Dawdling)
	{
		Goal = EPassengerGoal::ToSeat;
		NextRepathTime = 0.0;
		if (APassengerAIController* AI = GetPassengerController())
		{
			AI->StopWalking();
		}
	}
	if (Goal != EPassengerGoal::Follow)
	{
		SetWalkSpeed(Tuning.HurrySpeedCmS);
	}
}

void APassengerCharacter::SetLeftBehind()
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	Goal = EPassengerGoal::StandStill;
	NetState.Status = EPassengerStatus::LeftBehind;
	NetState.bComplaining = true;
	CommitNetState();
}

void APassengerCharacter::RemoveFromPlay()
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	DetachFromSeatOrCarrier();
	ClearBoltBagIgnores();
	NetState.LedBy = nullptr;
	NetState.CarriedBy = nullptr;
	NetState.bRemoved = true;
	Goal = EPassengerGoal::StandStill;
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
	CommitNetState();
}

void APassengerCharacter::DetachFromSeatOrCarrier()
{
	if (APassengerSeat* Seat = NetState.Seat)
	{
		if (Seat->GetOccupant() == this)
		{
			Seat->SetOccupant(nullptr);
		}
		NetState.Seat = nullptr;
	}
	if (GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
	}
}

bool APassengerCharacter::SitIn(APassengerSeat* Seat)
{
	if (!Seat || (!Seat->IsFree() && Seat->GetOccupant() != this) || NetState.bRemoved)
	{
		return false;
	}

	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	if (NetState.Seat != Seat)
	{
		DetachFromSeatOrCarrier();
	}
	// Stage 14c: back in a seat (his own, any free one, or put there): the trip to the crate is over
	if (NetState.bFretting)
	{
		EndFretTrip(TEXT("sat down"));
		NetState.bFretting = false;
	}

	Seat->SetOccupant(this);
	NetState.Seat = Seat;
	NetState.CarriedBy = nullptr;
	NetState.LedBy = nullptr;
	NetState.bComplaining = false;
	Goal = EPassengerGoal::Seated;
	bWantsWrongSeat = false;

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}

	// Collision to traces-only before the move, so nothing is pushed on the way in
	RefreshBody();
	const FTransform SitTransform = Seat->GetSitTransform();
	SetActorLocationAndRotation(SitTransform.GetLocation(), FRotator(0.0f, SitTransform.Rotator().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	AttachToComponent(Seat->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);

	UE_LOG(LogPassengers, Log, TEXT("%s sat in %s%s."), *NetState.DisplayName, *Seat->GetSeatId().ToString(),
		Seat->GetSeatId() == NetState.AssignedSeat ? TEXT(" (own seat)") : TEXT(" (NOT their seat)"));

	// Stage 8: a caught stowaway sits sulking (its mood shows but pays nothing: it is not on the manifest)
	if (NetState.bStowaway)
	{
		// Caught once is caught (review call): this seat is its seat now; thrown out of it, it walks back
		NetState.StowawayState = EStowawayState::Seated;
		NetState.bStowawayCaught = true;
		NetState.AssignedSeat = Seat->GetSeatId();
		ClearBoltBagIgnores();
		if (!bStowawayMoodSet)
		{
			bStowawayMoodSet = true;
			Mood = FMath::Clamp(Tuning.StowawayCaughtMood, 0.0f, 100.0f);
			NetState.Mood = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Mood), 0, 100));
			NetState.MoodBand = Tuning.GetMoodBand(Mood);
			Say(TEXT("Fine. I'll sit. But I'm not paying."), EPassengerSpeechTone::Grumble);
		}
	}

	// Stage 9: a walk-up buyer buckles itself the first time it sits (next tick: the seat is settled by then)
	NetState.bSulking = false;
	if (bBuckleOnSit && !NetState.bStowaway)
	{
		bBuckleOnSit = false;
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UPassengerManifestComponent* BuckleManifest = UPassengerManifestComponent::Get(this);
			if (BuckleManifest && NetState.Seat && !IsBelted())
			{
				BuckleManifest->SetPassengerBelted(this, true, nullptr);
				UE_LOG(LogPassengers, Log, TEXT("%s (walk-up) buckled up in %s."), *NetState.DisplayName, *NetState.Seat->GetSeatId().ToString());
			}
		}));
	}

	// Stage 13: back from shore leave (a sleeper put in a seat wakes up)
	if (NetState.bAsleep)
	{
		WakeUp(TEXT("Put me down!"));
	}
	if (IsShoreLeaveRunning())
	{
		AttractionPoint = nullptr;
		NetState.AttractionType = EPassengerAttractionType::None;
		bHatTrip = false;
		// "I forgot my hat" (Should): once per run, only for someone who came back to their own seat by themselves
		const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
		if (!bHatRolled && Shore && Shore->HasHornSounded() && !Shore->GetShoreState().bAllAboard && !bShoreHandled && AttractionsVisited > 0
			&& LastAttractionPoint.IsValid() && Seat->GetSeatId() == NetState.AssignedSeat)
		{
			bHatRolled = true;
			if (FMath::FRand() < Tuning.HatChance)
			{
				bHatPending = true;
				HatLeaveTime = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + 1.5;
				UE_LOG(LogPassengers, Log, TEXT("%s will go back for their hat."), *NetState.DisplayName);
			}
		}
	}
	CommitNetState();
	return true;
}

void APassengerCharacter::StandUp(bool bInPlace)
{
	APassengerSeat* Seat = NetState.Seat;
	if (!Seat)
	{
		return;
	}

	const FVector StandLocation = Seat->GetStandLocation();
	DetachFromSeatOrCarrier();
	NetState.Seat = nullptr;
	RefreshBody();

	if (!bInPlace && !TeleportTo(StandLocation, GetActorRotation(), false, false))
	{
		UE_LOG(LogPassengers, Warning, TEXT("%s: no room in front of seat %s; stood up in place."), *NetState.DisplayName, *Seat->GetSeatId().ToString());
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
		// physics-netcode: off the cushion (or a bag) onto real floor if they stood up onto something that is not floor
		UPassengerPhysics::EnsureOnPassengerFloor(this);
	}
	Goal = EPassengerGoal::StandStill;
	NetState.bStretching = false;
	CommitNetState();
}

void APassengerCharacter::StartFollow(APawn* Leader)
{
	NoteShoreHandled();
	if (NetState.Seat)
	{
		// Led out of a seat that is not theirs (stage 12)
		if (NetState.Seat->GetSeatId() != NetState.AssignedSeat)
		{
			AddMoodUncushioned(Tuning.MoodLedOutOfWrongSeat, TEXT("led out of a wrong seat"));
		}
		StandUp(false);
	}
	LeaveCockpit();
	// Stage 14c: led away from his crate (or on the way to it): the trip and the want are over
	if (NetState.bFretting)
	{
		EndFretTrip(TEXT("led by the crew"));
		NetState.bFretting = false;
	}

	NetState.LedBy = Leader;
	NetState.bComplaining = false;
	// Stage 9: taken by the hand again: the next let-go in the hold sulks again
	NetState.bSulking = false;
	bSulkSpent = false;
	if (NetState.bStowaway)
	{
		// Stage 8: caught (a Grab takes its hand only while it is tired)
		NetState.StowawayState = EStowawayState::Caught;
		ClearBoltBagIgnores();
	}
	EnsureCanMove();
	Goal = EPassengerGoal::Follow;
	LostGripSince = -1.0;
	NextRepathTime = 0.0;
	bWantsWrongSeat = false;
	SetWalkSpeed(Tuning.LedMaxSpeedCmS);
	CommitNetState();
}

void APassengerCharacter::StopFollow()
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	NetState.LedBy = nullptr;
	LostGripSince = -1.0;
	EnsureCanMove();
	if (Goal == EPassengerGoal::Follow)
	{
		Goal = EPassengerGoal::StandStill;
	}
	SetWalkSpeed(bHurry ? Tuning.HurrySpeedCmS : Tuning.WalkSpeedCmS);
	CommitNetState();
}

void APassengerCharacter::StartCarry(APawn* Carrier)
{
	if (!Carrier)
	{
		return;
	}

	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	NoteShoreHandled();
	// Stage 12: nobody likes being slung over a shoulder (once per pick-up); out of a wrong seat counts too
	if (NetState.Seat && NetState.Seat->GetSeatId() != NetState.AssignedSeat)
	{
		AddMoodUncushioned(Tuning.MoodLedOutOfWrongSeat, TEXT("carried out of a wrong seat"));
	}
	AddMoodUncushioned(Tuning.MoodCarried, TEXT("picked up and carried"));
	LeaveCockpit();
	// Stage 14c: carried away from his crate: the trip and the want are over
	if (NetState.bFretting)
	{
		EndFretTrip(TEXT("carried by the crew"));
		NetState.bFretting = false;
	}
	DetachFromSeatOrCarrier();

	NetState.LedBy = nullptr;
	NetState.CarriedBy = Carrier;
	NetState.Reaction = EPassengerReaction::None;
	NetState.bSulking = false;
	bSulkSpent = false;
	if (NetState.bStowaway)
	{
		NetState.StowawayState = EStowawayState::Caught;
		ClearBoltBagIgnores();
	}
	NetState.bComplaining = false;
	Goal = EPassengerGoal::Carried;
	bWantsWrongSeat = false;

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}

	// Collision off first (RefreshBody), then onto the shoulder: the carrier's capsule never touches ours
	RefreshBody();
	AttachToComponent(Carrier->GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeLocation(CarryOffset);
	SetActorRelativeRotation(CarryRotation);
	CommitNetState();
}

void APassengerCharacter::PutDownAt(const FVector& Location, TOptional<float> FacingYaw)
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	const float Yaw = FacingYaw.IsSet() ? FacingYaw.GetValue() : GetActorRotation().Yaw;
	if (GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	NetState.CarriedBy = nullptr;

	// Collision back on (RefreshBody reads CarriedBy), then onto the spot the caller found clear
	RefreshBody();
	SetActorLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);

	// Falling, so they land on whatever is below (a put-down from a shoulder or a mid-air drop alike)
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Falling);
		UPassengerPhysics::EnsureOnPassengerFloor(this);
	}
	Goal = EPassengerGoal::StandStill;
	ProgressAnchorTime = -1.0;
	CommitNetState();
}

bool APassengerCharacter::IsCapsuleClearAt(const FVector& Location, const AActor* AlsoIgnore) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return false;
	}

	// A hair smaller than the capsule, so a spot touching a wall (a sweep's end) still counts as clear
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxCapsuleClear), false, this);
	if (AlsoIgnore)
	{
		Params.AddIgnoredActor(AlsoIgnore);
	}
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 1.0f),
		FMath::Max(1.0f, Capsule->GetScaledCapsuleHalfHeight() - 1.0f));
	return !World->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Pawn, Shape, Params);
}

void APassengerCharacter::EnsureCanMove()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move && Move->MovementMode == MOVE_None && !NetState.Seat && !NetState.CarriedBy && !NetState.bRemoved && !IsStowawayHidden())
	{
		Move->SetMovementMode(MOVE_Falling);
		UPassengerPhysics::EnsureOnPassengerFloor(this);
	}
}

void APassengerCharacter::DebugPlaceAt(const FVector& Location)
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	DetachFromSeatOrCarrier();
	NetState.CarriedBy = nullptr;
	RefreshBody();
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Falling);
		UPassengerPhysics::EnsureOnPassengerFloor(this);
	}
	Goal = EPassengerGoal::StandStill;
	NetState.bStretching = false;
	LeaveCockpit();
	ProgressAnchorTime = -1.0;
	CommitNetState();
}

void APassengerCharacter::React(EPassengerReaction Reaction, const FVector& Velocity)
{
	if (NetState.bRemoved || NetState.CarriedBy || Reaction == EPassengerReaction::None || IsStowawayHidden())
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}

	const bool bFall = Reaction == EPassengerReaction::Thrown || Reaction == EPassengerReaction::KnockedDown;
	if (Reaction == EPassengerReaction::Thrown && NetState.Seat)
	{
		// Out of the seat (the belt was open): the seat is free again
		DetachFromSeatOrCarrier();
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->SetMovementMode(MOVE_Walking);
		}
	}

	if (bFall)
	{
		++NetState.Tumbles;
		LastFallTime = Now;
		bComplainAfterReaction = true;
		Goal = EPassengerGoal::StandStill;
		NetState.bStretching = false;
		LeaveCockpit();
	}

	// Stage 12: how much it hurt their mood; a fall in flight leaves them wanting comfort (a Calm want)
	switch (Reaction)
	{
	// R3: never cushioned (the cushion doesn't help when you leave it; the others aren't seated)
	case EPassengerReaction::Thrown:		AddMoodUncushioned(Tuning.MoodThrownFromSeat, TEXT("thrown from the seat")); break;
	case EPassengerReaction::KnockedDown:	AddMoodUncushioned(Tuning.MoodKnockedDown, TEXT("knocked down")); break;
	case EPassengerReaction::Stumble:		AddMoodUncushioned(Tuning.MoodStumble, TEXT("stumbled")); break;
	default: break;
	}
	if (bFall && TTMPassengerCharLocal::PaxIsInFlightPhase(TTMPassengerCharLocal::PaxCurrentPhase(this)))
	{
		SetWant(EPassengerWant::Calm, TEXT("a tumble"));
	}

	SetReaction(Reaction);
	TTMPassengerMotionBridge::LaunchPassenger(this, Velocity, Reaction != EPassengerReaction::Stumble);

	UE_LOG(LogPassengers, Log, TEXT("%s: %s (tumbles %d)."), *NetState.DisplayName, *UPassengerManifestComponent::GetReactionName(Reaction), NetState.Tumbles);
}

void APassengerCharacter::SetReaction(EPassengerReaction NewReaction)
{
	NetState.Reaction = NewReaction;
	NetState.ReactionServerTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	CommitNetState();
}

void APassengerCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	// physics-netcode's launch: the caller knocks the passenger down when it lands
	if (HasAuthority() && NetState.Reaction == EPassengerReaction::Thrown)
	{
		SetReaction(EPassengerReaction::KnockedDown);
	}
}

void APassengerCharacter::ResumeOwnGoal(bool bComplain)
{
	if (NetState.bRemoved)
	{
		return;
	}
	if (NetState.bStowaway)
	{
		ResumeStowawayGoal();
		return;
	}

	EnsureCanMove();
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	if (NetState.Status == EPassengerStatus::LeftBehind)
	{
		Goal = EPassengerGoal::StandStill;
	}
	else if (NetState.Seat)
	{
		Goal = EPassengerGoal::Seated;
	}
	else if (ResumeShoreGoal(bComplain))
	{
		// Stage 13: shore leave has its own rules (inside after the horn: walk to the seat; outside: the attraction)
	}
	else if (TTMPassengerCharLocal::PaxIsPhaseAtOrAfterLaunch(this))
	{
		// In flight nobody finds their own way back: the crew has to lead them ("That was rough!")
		Goal = EPassengerGoal::StandStill;
		NetState.bComplaining = bComplain;
	}
	else if (!bReleased)
	{
		Goal = EPassengerGoal::Wait;
	}
	else
	{
		Goal = EPassengerGoal::ToSeat;
		NetState.bComplaining = false;
		NextRepathTime = 0.0;
	}

	SetWalkSpeed(bHurry ? Tuning.HurrySpeedCmS : Tuning.WalkSpeedCmS);
	CommitNetState();
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the brain

APassengerAIController* APassengerCharacter::GetPassengerController() const
{
	return Cast<APassengerAIController>(GetController());
}

void APassengerCharacter::SetWalkSpeed(float SpeedCmS)
{
	// A server-driven NPC: no client prediction to break, so its own walk speed is written directly (the "never write
	// MaxWalkSpeed" rule is for player characters)
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = SpeedCmS;
	}
}

bool APassengerCharacter::IsInsideShip() const
{
	bool bKnown = false;
	const bool bInside = TTMShipMotionBridge::IsPointInShip(this, GetActorLocation(), bKnown);
	return bKnown && bInside;
}

void APassengerCharacter::Think()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// Stage 8 (round 7): the reveal's slip past ends when its second wind is over and it overlaps no crew member
	ThinkSlipPast(Now);

	// Stage 11: outside the ship the people pull's drift and the outside state run them; no walking, no goals
	const UToTheMoonCharacterMovementComponent* OwnMove = Cast<UToTheMoonCharacterMovementComponent>(GetCharacterMovement());
	if (IsOutsideShip() || (OwnMove && OwnMove->IsNpcOutsideDrift()))
	{
		return;
	}
	bOutsideEjectedThisTrip = false;

	// Stage 8: a hidden stowaway waits to be found
	if (IsStowawayHidden())
	{
		return;
	}

	// Stage 13: the replicated shore state follows where they are (a stowaway never goes ashore)
	if (!NetState.bStowaway)
	{
		RefreshShoreState();
	}

	if (NetState.Reaction != EPassengerReaction::None)
	{
		ThinkReaction(Now);
		return;
	}

	if (!NetState.bStowaway)
	{
		ThinkNudge(Now);
	}

	APassengerAIController* AI = GetPassengerController();
	switch (Goal)
	{
	case EPassengerGoal::StepAside:
		ThinkStepAside(Now);
		break;

	case EPassengerGoal::ToDawdle:
		if (FVector::Dist2D(GetActorLocation(), DawdleSpot) <= TTMPassengerCharLocal::PaxDawdleArriveCm
			|| (AI && !AI->IsWalking() && Now >= NextRepathTime && NextRepathTime > 0.0 && FVector::Dist2D(GetActorLocation(), DawdleSpot) <= 200.0f))
		{
			if (AI)
			{
				AI->StopWalking();
			}
			Goal = EPassengerGoal::Dawdling;
			GoalUntil = Now + FMath::FRandRange(Tuning.DawdleMinSeconds, FMath::Max(Tuning.DawdleMinSeconds, Tuning.DawdleMaxSeconds));
			UE_LOG(LogPassengers, Log, TEXT("%s is dawdling at %s for %.0f s."), *NetState.DisplayName,
				DawdlePoint.IsValid() ? *DawdlePoint->Label : TEXT("a dawdle point"), GoalUntil - Now);
			CommitNetState();
		}
		else if (AI && !AI->IsWalking() && Now >= NextRepathTime)
		{
			AI->WalkTo(DawdleSpot, TTMPassengerCharLocal::PaxDawdleArriveCm * 0.5f);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
		}
		break;

	case EPassengerGoal::Dawdling:
		if (Now >= GoalUntil)
		{
			Goal = EPassengerGoal::ToSeat;
			NextRepathTime = 0.0;
		}
		break;

	case EPassengerGoal::ToSeat:
		// Stage 13: on the way back from shore leave a shut door or a busy doorway stops them first (stage 14c: and on the
		// way back from the crate)
		if (!(IsShoreLeaveRunning() || NetState.bFretting) || !ThinkShoreDoors(Now))
		{
			ThinkToSeat(Now);
		}
		break;

	case EPassengerGoal::Follow:
		ThinkFollow(Now);
		break;

	case EPassengerGoal::ToAttraction:
		ThinkToAttraction(Now);
		break;

	case EPassengerGoal::AtAttraction:
		ThinkAtAttraction(Now);
		break;

	case EPassengerGoal::WaitAtDoor:
		ThinkWaitAtDoor(Now);
		break;

	case EPassengerGoal::Asleep:
		ThinkAsleep(Now);
		break;

	case EPassengerGoal::Seated:
		if (bHatPending && Now >= HatLeaveTime)
		{
			StartHatTrip();
		}
		break;

	case EPassengerGoal::ToCockpit:
	case EPassengerGoal::BlockCockpit:
		ThinkCockpit(Now);
		break;

	case EPassengerGoal::Bolt:
		ThinkBolt(Now);
		break;

	case EPassengerGoal::Tired:
		ThinkTired(Now);
		break;

	case EPassengerGoal::Sulk:
		// Stage 9: arms folded in the hold until GoalUntil, then back to the cabin
		if (Now >= GoalUntil)
		{
			bSulkSpent = true;
			NetState.bSulking = false;
			ResumeOwnGoal(false);
		}
		break;

	case EPassengerGoal::ToCrate:
		ThinkToCrate(Now);
		break;

	case EPassengerGoal::AtCrate:
		ThinkAtCrate(Now);
		break;

	case EPassengerGoal::Stretching:
		if (Now >= GoalUntil)
		{
			// Stretched enough: back to their seat (the crew buckles them again)
			NetState.bStretching = false;
			Goal = EPassengerGoal::ToSeat;
			NextRepathTime = 0.0;
			CommitNetState();
		}
		break;

	default:
		break;
	}

	ThinkStuck(Now);
}

// ---------------------------------------------------------------------------------------------------------------
// Server: the nudge (Decision 3), stepping off bags, stuck walkers

bool APassengerCharacter::IsIdleStanding() const
{
	if (NetState.bRemoved || NetState.Seat || NetState.LedBy || NetState.CarriedBy || NetState.Reaction != EPassengerReaction::None
		|| GetAttachParentActor())
	{
		return false;
	}
	switch (Goal)
	{
	case EPassengerGoal::Wait:
	case EPassengerGoal::Dawdling:
	case EPassengerGoal::StandStill:
	case EPassengerGoal::Stretching:
	case EPassengerGoal::AtAttraction:
	case EPassengerGoal::WaitAtDoor:
	case EPassengerGoal::Sulk:
	case EPassengerGoal::AtCrate:
		return true;
	case EPassengerGoal::ToSeat:
		// Waiting by their taken seat ("That's my seat!")
		return NetState.bComplaining;
	default:
		return false;
	}
}

bool APassengerCharacter::IsStandingOnCargo() const
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround())
	{
		return false;
	}
	const UPrimitiveComponent* Floor = Move->CurrentFloor.HitResult.GetComponent();
	const AActor* FloorActor = Move->CurrentFloor.HitResult.GetActor();
	return (Floor && Floor->IsSimulatingPhysics()) || (FloorActor && FloorActor->FindComponentByClass<UCargoItemComponent>());
}

void APassengerCharacter::ThinkNudge(double Now)
{
	if (!IsIdleStanding() || Now < NextNudgeTime)
	{
		return;
	}

	const FVector Location = GetActorLocation();

	// On top of a bag or crate (pushed up by one): walk off it onto the floor
	if (IsStandingOnCargo())
	{
		RequestStepAside(Location - GetActorForwardVector() * 10.0f, GetActorForwardVector(), TEXT("off a bag"));
		return;
	}

	// A crew member walking into them (input or velocity toward them, capsules touching)
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	const float MyRadius = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
	const float MyHalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
	for (const APlayerState* CrewState : GameState->PlayerArray)
	{
		const ACharacter* Crew = CrewState ? Cast<ACharacter>(CrewState->GetPawn()) : nullptr;
		if (!Crew || Crew == NetState.LedBy || !Crew->GetCapsuleComponent())
		{
			continue;
		}

		const FVector CrewLocation = Crew->GetActorLocation();
		FVector Delta = Location - CrewLocation;
		if (FMath::Abs(Delta.Z) > MyHalfHeight + Crew->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())
		{
			continue;
		}
		Delta.Z = 0.0f;
		const float Gap = Delta.Size() - MyRadius - Crew->GetCapsuleComponent()->GetScaledCapsuleRadius();
		if (Gap > Tuning.NudgeContactCm)
		{
			continue;
		}

		// A blocked player's velocity slides along us; their input (the server has it from the moves) still points at us
		const FVector Velocity = Crew->GetVelocity().GetSafeNormal2D() * Crew->GetVelocity().Size2D();
		const FVector Accel = Crew->GetCharacterMovement() ? Crew->GetCharacterMovement()->GetCurrentAcceleration() : FVector::ZeroVector;
		const bool bPushing = !Accel.IsNearlyZero() || Velocity.Size() >= Tuning.NudgeMinCrewSpeedCmS;
		const FVector PushDir = (!Accel.IsNearlyZero() ? Accel : Velocity).GetSafeNormal2D();
		if (bPushing && FVector::DotProduct(PushDir, Delta.GetSafeNormal()) >= 0.3f)
		{
			RequestStepAside(CrewLocation, PushDir, TEXT("crew walked into them"));
			return;
		}
	}
}

bool APassengerCharacter::RequestStepAside(const FVector& BlockerLocation, const FVector& BlockerDirection, const TCHAR* Why)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!HasAuthority() || !IsIdleStanding() || Now < NextNudgeTime)
	{
		return false;
	}

	FVector Spot;
	if (!FindStepSpot(BlockerLocation, BlockerDirection, Spot))
	{
		// Nowhere to go: try again a little later
		NextNudgeTime = Now + Tuning.NudgeCooldownSeconds;
		UE_LOG(LogPassengers, Verbose, TEXT("%s: nudged (%s) but has nowhere to step."), *NetState.DisplayName, Why);
		return false;
	}

	GoalBeforeStep = Goal;
	GoalUntilBeforeStep = GoalUntil;
	StartStepTo(Spot, Why);
	return true;
}

void APassengerCharacter::StartStepTo(const FVector& Spot, const TCHAR* Why)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Goal = EPassengerGoal::StepAside;
	StepSpot = Spot;
	StepUntil = Now + Tuning.NudgeStepSeconds;
	NextNudgeTime = StepUntil + Tuning.NudgeCooldownSeconds;
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StepTo(Spot, TTMPassengerCharLocal::PaxStepArriveCm * 0.5f);
	}
	UE_LOG(LogPassengers, Log, TEXT("%s steps aside (%s) to %s."), *NetState.DisplayName, Why, *Spot.ToCompactString());
}

void APassengerCharacter::ThinkStepAside(double Now)
{
	APassengerAIController* AI = GetPassengerController();
	const bool bThere = FVector::Dist2D(GetActorLocation(), StepSpot) <= TTMPassengerCharLocal::PaxStepArriveCm;
	const bool bStopped = AI && !AI->IsWalking() && Now >= StepUntil - Tuning.NudgeStepSeconds + 0.3;
	if (!bThere && !bStopped && Now < StepUntil)
	{
		return;
	}

	if (AI)
	{
		AI->StopWalking();
	}
	// Back to what they were doing (a dawdle keeps its end time; a walk re-paths from here)
	Goal = GoalBeforeStep == EPassengerGoal::StepAside ? EPassengerGoal::StandStill : GoalBeforeStep;
	GoalUntil = GoalUntilBeforeStep;
	NextRepathTime = 0.0;
	ProgressAnchorTime = -1.0;
}

bool APassengerCharacter::FindStepSpot(const FVector& BlockerLocation, const FVector& BlockerDirection, FVector& OutSpot) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return false;
	}

	const FVector Location = GetActorLocation();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	FVector Dir = BlockerDirection.GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = (Location - BlockerLocation).GetSafeNormal2D();
	}
	if (Dir.IsNearlyZero())
	{
		Dir = GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Side(-Dir.Y, Dir.X, 0.0f);
	// The side we already lean toward first, out of the blocker's line
	const float Sign = FVector::DotProduct(Location - BlockerLocation, Side) >= 0.0f ? 1.0f : -1.0f;
	const float Step = Tuning.NudgeStepCm;

	// Sideways (into a seat row gap or against the wall), twice as far, diagonally ahead, then ahead up the aisle
	const FVector Candidates[] = {
		Location + Side * Sign * Step,
		Location - Side * Sign * Step,
		Location + Side * Sign * Step * 2.0f,
		Location - Side * Sign * Step * 2.0f,
		Location + (Dir + Side * Sign).GetSafeNormal() * Step * 1.4f,
		Location + (Dir - Side * Sign).GetSafeNormal() * Step * 1.4f,
		Location + Dir * Step * 2.5f,
	};

	bool bKnown = false;
	const bool bInside = TTMShipMotionBridge::IsPointInShip(this, Location, bKnown) && bKnown;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxStepAside), false, this);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Radius - 2.0f), FMath::Max(1.0f, HalfHeight - 2.0f));

	for (const FVector& Candidate : Candidates)
	{
		// Never out of the ship (through the doorway) from inside it
		bool bCandidateKnown = false;
		if (bInside && !(TTMShipMotionBridge::IsPointInShip(this, Candidate, bCandidateKnown) && bCandidateKnown))
		{
			continue;
		}

		// Room to stand there, and a clear straight walk to it (walls, seats, crew, other passengers, bags)
		if (!IsCapsuleClearAt(Candidate))
		{
			continue;
		}
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, Location, Candidate, FQuat::Identity, ECC_Pawn, Shape, Params))
		{
			continue;
		}

		// Real floor under it (not a bag or crate, not a deep drop); from on top of a trunk the floor is up to ~60 cm lower
		FHitResult Floor;
		const FVector FeetEnd = Candidate - FVector(0.0f, 0.0f, HalfHeight + 120.0f);
		if (!World->LineTraceSingleByChannel(Floor, Candidate, FeetEnd, ECC_WorldStatic, Params)
			|| (Floor.GetComponent() && Floor.GetComponent()->IsSimulatingPhysics())
			|| (Floor.GetActor() && Floor.GetActor()->FindComponentByClass<UCargoItemComponent>()))
		{
			continue;
		}

		OutSpot = Candidate;
		return true;
	}
	return false;
}

void APassengerCharacter::ThinkStuck(double Now)
{
	// Only walkers that want to move: to a seat (not waiting by a taken one), to a dawdle point, after a leader. A led
	// follower counts only while it is walking and the leader is well past the follow distance: one standing because it
	// arrived (the follow stops on overlap, a capsule radius or two short) is not stuck (stage 8 retest 2).
	const APassengerAIController* StuckAI = GetPassengerController();
	const bool bFollowWalking = Goal == EPassengerGoal::Follow && NetState.LedBy && StuckAI && StuckAI->IsWalking()
		&& FVector::Dist2D(GetActorLocation(), NetState.LedBy->GetActorLocation()) > Tuning.LeadFollowDistanceCm + TTMPassengerCharLocal::PaxLeadStuckSlackCm;
	const bool bWantsToMove = NetState.Reaction == EPassengerReaction::None && !NetState.Seat && !NetState.CarriedBy
		&& Now >= DoorYieldUntil
		&& (Goal == EPassengerGoal::ToDawdle || Goal == EPassengerGoal::ToCockpit || (Goal == EPassengerGoal::ToSeat && !NetState.bComplaining)
			|| Goal == EPassengerGoal::ToAttraction || Goal == EPassengerGoal::ToCrate || (Goal == EPassengerGoal::WaitAtDoor && !bAtDoorWaitSpot)
			|| bFollowWalking);
	if (!bWantsToMove)
	{
		ProgressAnchorTime = -1.0;
		StuckRepaths = 0;
		MarchStuckSince = -1.0;
		return;
	}

	const FVector Location = GetActorLocation();
	if (ProgressAnchorTime < 0.0 || FVector::Dist2D(Location, ProgressAnchor) >= Tuning.StuckDistanceCm)
	{
		ProgressAnchor = Location;
		ProgressAnchorTime = Now;
		MarchStuckSince = -1.0;
		return;
	}

	const double StuckFor = Now - ProgressAnchorTime;
	APassengerAIController* AI = GetPassengerController();

	// Furious march with the way blocked (re-paths reset the anchor, so this counts the whole stuck spell): give up,
	// stand and shout; the march cooldown restarts (LeaveCockpit)
	if (Goal == EPassengerGoal::ToCockpit)
	{
		if (MarchStuckSince < 0.0)
		{
			MarchStuckSince = ProgressAnchorTime;
		}
		if (Now - MarchStuckSince >= TTMPassengerCharLocal::PaxCockpitMarchGiveUpSeconds)
		{
			MarchStuckSince = -1.0;
			ProgressAnchorTime = -1.0;
			StuckRepaths = 0;
			LeaveCockpit();
			NextFuriousMarchTime = Now + Tuning.FuriousCooldownSeconds;
			if (AI)
			{
				AI->StopWalking();
			}
			Goal = EPassengerGoal::StandStill;
			UE_LOG(LogPassengers, Log, TEXT("%s gives up marching to the cockpit (way blocked %.0f s); next march in %.0f s."),
				*NetState.DisplayName, TTMPassengerCharLocal::PaxCockpitMarchGiveUpSeconds, Tuning.FuriousCooldownSeconds);
			Say(TEXT("Fine! I'll write to Gopher Spacelines about this!"), EPassengerSpeechTone::Grumble);
			CommitNetState();
			return;
		}
	}
	else
	{
		MarchStuckSince = -1.0;
	}

	FVector WantDir = FVector::ZeroVector;
	if (Goal == EPassengerGoal::Follow && NetState.LedBy)
	{
		WantDir = NetState.LedBy->GetActorLocation() - Location;
	}
	else if (AI)
	{
		WantDir = AI->GetImmediateMoveDestination() - Location;
	}
	WantDir = WantDir.GetSafeNormal2D();

	// Ask a standing passenger in front to step aside
	if (StuckFor >= Tuning.StuckAskSeconds && Now - LastStuckAskTime >= Tuning.StuckAskSeconds)
	{
		LastStuckAskTime = Now;
		const float MyRadius = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
		for (TActorIterator<APassengerCharacter> It(GetWorld()); It; ++It)
		{
			APassengerCharacter* Other = *It;
			if (Other == this || !Other->IsIdleStanding())
			{
				continue;
			}
			const FVector ToOther = Other->GetActorLocation() - Location;
			const float OtherRadius = Other->GetCapsuleComponent() ? Other->GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
			if (FMath::Abs(ToOther.Z) > 100.0f || ToOther.Size2D() - MyRadius - OtherRadius > TTMPassengerCharLocal::PaxStuckBlockerGapCm)
			{
				continue;
			}
			if (WantDir.IsNearlyZero() || FVector::DotProduct(ToOther.GetSafeNormal2D(), WantDir) >= 0.3f)
			{
				Other->RequestStepAside(Location, WantDir, TEXT("a passenger needs to pass"));
			}
		}
	}

	// Still stuck: re-path (from on top of a bag: walk off it first); twice on the way to a dawdle point: give it up;
	// twice on the way to the seat: step straight at it. Re-paths back off (2, 4, 8, 8... s): a passenger jammed behind
	// a bag in the aisle waits for the crew to clear it without spamming the log.
	const double MaxRepathAfter = FMath::Max(static_cast<double>(Tuning.StuckRepathSeconds), TTMPassengerCharLocal::PaxStuckRepathMaxSeconds);
	const double RepathAfter = FMath::Min(static_cast<double>(Tuning.StuckRepathSeconds) * static_cast<double>(1 << FMath::Clamp(StuckRepaths, 0, 6)),
		MaxRepathAfter);
	if (StuckFor >= RepathAfter)
	{
		const double NextRepathAfter = FMath::Min(RepathAfter * 2.0, MaxRepathAfter);
		++StuckRepaths;
		ProgressAnchor = Location;
		ProgressAnchorTime = Now;

		if (!bComplainedAboutLuggage && IsLuggageAhead(WantDir))
		{
			bComplainedAboutLuggage = true;
			UE_LOG(LogPassengers, Log, TEXT("%s: Someone's luggage is in the aisle!"), *NetState.DisplayName);
			Say(TEXT("Someone's luggage is in the aisle!"), EPassengerSpeechTone::Grumble);
		}

		APassengerSeat* OwnSeat = Goal == EPassengerGoal::ToSeat ? APassengerSeat::FindById(this, NetState.AssignedSeat) : nullptr;
		if (Goal == EPassengerGoal::ToDawdle && StuckRepaths >= 2)
		{
			UE_LOG(LogPassengers, Log, TEXT("%s gives up on dawdling (stuck); heading to the seat."), *NetState.DisplayName);
			Goal = EPassengerGoal::ToSeat;
			StuckRepaths = 0;
		}
		else if (OwnSeat && StuckRepaths >= TTMPassengerCharLocal::PaxSeatStraightAfterRepaths && !IsStandingOnCargo()
			&& SeatStraightSteps == 0 && IsInsideShip()
			&& FVector::Dist2D(Location, OwnSeat->GetStandLocation()) <= TTMPassengerCharLocal::PaxSeatStuckStraightMaxCm)
		{
			// Re-pathing has not got them there: straight at the stand point; ThinkToSeat sits them once it ends close
			UE_LOG(LogPassengers, Log, TEXT("%s is stuck (%s); stepping straight to the seat (next try in %.0f s)."), *NetState.DisplayName,
				*DescribeGoal(), NextRepathAfter);
			StepToSeatStand(OwnSeat);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
			return;
		}
		else
		{
			UE_LOG(LogPassengers, Log, TEXT("%s is stuck (%s); re-pathing (next try in %.0f s)."), *NetState.DisplayName, *DescribeGoal(),
				NextRepathAfter);
		}

		if (AI)
		{
			AI->StopWalking();
		}
		NextRepathTime = 0.0;

		// A straight step at the seat that also stuck (or far from the seat / outside): a real NavMesh re-path now, held
		// for PaxRepathSeconds so ThinkToSeat does not swap it straight back to a straight step (stage 13 playtest: a
		// passenger behind the hold luggage rack stepped straight at the seat forever)
		if (OwnSeat && AI && SeatStraightSteps > 0 && !IsStandingOnCargo())
		{
			SeatStraightSteps = 0;
			AI->WalkTo(OwnSeat->GetStandLocation(), Tuning.OwnSeatSitRadiusCm * 0.5f);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
			return;
		}

		FVector Spot;
		if (Goal != EPassengerGoal::Follow && IsStandingOnCargo() && FindStepSpot(Location - GetActorForwardVector() * 10.0f, GetActorForwardVector(), Spot))
		{
			GoalBeforeStep = Goal;
			GoalUntilBeforeStep = GoalUntil;
			StartStepTo(Spot, TEXT("off a bag"));
		}
	}
}

void APassengerCharacter::ThinkToSeat(double Now)
{
	APassengerAIController* AI = GetPassengerController();
	const FVector Location = GetActorLocation();
	APassengerSeat* OwnSeat = APassengerSeat::FindById(this, NetState.AssignedSeat);

	// Wrong seat: the first free seat that comes close once inside
	if (bWantsWrongSeat && IsInsideShip())
	{
		if (APassengerSeat* Wrong = APassengerSeat::FindFreeSeatNear(this, Location, Tuning.WrongSeatNoticeRadiusCm, OwnSeat))
		{
			SitIn(Wrong);
			return;
		}
	}

	if (!OwnSeat)
	{
		// No seat with their ticket's id: walk into the cabin and wait
		const AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this);
		if (Volume && AI && !AI->IsWalking() && Now >= NextRepathTime && !IsInsideShip())
		{
			AI->WalkTo(Volume->GetActorLocation(), 100.0f);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
		}
		return;
	}

	// At the seat: near its sit point, at its stand point, or a walk there ended within the sit radius of the stand point
	// after a straight step (a bag, a passenger or a seat corner in the way: as close as it gets). Never needs the exact
	// stand point: a NavMesh walk stops its acceptance radius + capsule radius short of it (Docs/Gotchas.md).
	const FVector StandLocation = OwnSeat->GetStandLocation();
	const float DistSit = FVector::Dist2D(Location, OwnSeat->GetSitTransform().GetLocation());
	const float DistStand = FVector::Dist2D(Location, StandLocation);
	const bool bWalkEnded = AI && !AI->IsWalking() && Now >= NextRepathTime;
	const bool bAtSeat = DistSit <= Tuning.OwnSeatSitRadiusCm || DistStand <= TTMPassengerCharLocal::PaxSeatStandArriveCm
		|| (bWalkEnded && SeatStraightSteps > 0 && DistStand <= Tuning.OwnSeatSitRadiusCm);
	if (bAtSeat)
	{
		if (OwnSeat->IsFree())
		{
			SitIn(OwnSeat);
			return;
		}

		// Stage 8: a caught stowaway does not argue: any other free seat
		if (NetState.bStowaway)
		{
			if (ReclaimStowawaySeat())
			{
				NextRepathTime = 0.0;
				SeatStraightSteps = 0;
				CommitNetState();
			}
			return;
		}

		// "That's my seat!": wait by it until the crew sorts it out
		if (!NetState.bComplaining)
		{
			if (AI)
			{
				AI->StopWalking();
			}
			NetState.bComplaining = true;
			UE_LOG(LogPassengers, Log, TEXT("%s: someone is in my seat (%s)!"), *NetState.DisplayName, *OwnSeat->GetSeatId().ToString());
			Say(TEXT("That's my seat!"), EPassengerSpeechTone::Grumble);
			if (!bSatInPenaltyDone)
			{
				bSatInPenaltyDone = true;
				AddMood(Tuning.MoodSatIn, TEXT("someone is in their seat"));
			}
			CommitNetState();
		}
		return;
	}

	if (NetState.bComplaining)
	{
		NetState.bComplaining = false;
		CommitNetState();
	}

	if (!bWalkEnded)
	{
		return;
	}

	// Close: the last bit straight when nothing is in the way (the NavMesh walk ends short of the stand point; a re-path
	// from there is already "at goal" and goes nowhere). Within the sit radius but blocked: sit from here.
	const FVector StandAtMyHeight(StandLocation.X, StandLocation.Y, Location.Z);
	if (DistStand <= TTMPassengerCharLocal::PaxSeatStraightApproachCm && HasClearStraightWalk(StandAtMyHeight, OwnSeat))
	{
		StepToSeatStand(OwnSeat);
	}
	else if (DistStand <= Tuning.OwnSeatSitRadiusCm)
	{
		// Counts as the straight step: sits (or complains) next Think through bAtSeat
		SeatStraightSteps = FMath::Max(SeatStraightSteps, 1);
		return;
	}
	else
	{
		SeatStraightSteps = 0;
		AI->WalkTo(StandLocation, Tuning.OwnSeatSitRadiusCm * 0.5f);
	}
	NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
}

void APassengerCharacter::StepToSeatStand(const APassengerSeat* Seat)
{
	APassengerAIController* AI = GetPassengerController();
	if (!AI || !Seat)
	{
		return;
	}
	const FVector Stand = Seat->GetStandLocation();
	++SeatStraightSteps;
	AI->StepTo(FVector(Stand.X, Stand.Y, GetActorLocation().Z), TTMPassengerCharLocal::PaxStepArriveCm * 0.5f);
	UE_LOG(LogPassengers, Verbose, TEXT("%s steps straight to seat %s (%.0f cm)."), *NetState.DisplayName, *Seat->GetSeatId().ToString(),
		FVector::Dist2D(GetActorLocation(), Stand));
}

bool APassengerCharacter::HasClearStraightWalk(const FVector& To, const AActor* AlsoIgnore) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxStraightWalk), false, this);
	if (AlsoIgnore)
	{
		Params.AddIgnoredActor(AlsoIgnore);
	}
	// A little thinner and shorter than the capsule, so the floor and a wall it already touches do not count
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 4.0f),
		FMath::Max(1.0f, Capsule->GetScaledCapsuleHalfHeight() - 4.0f));
	FHitResult Hit;
	return !World->SweepSingleByChannel(Hit, GetActorLocation(), To, FQuat::Identity, ECC_Pawn, Shape, Params);
}

bool APassengerCharacter::IsLuggageAhead(const FVector& Dir) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Dir2D = Dir.GetSafeNormal2D();
	if (!World || !Capsule || Dir2D.IsNearlyZero())
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxLuggageAhead), false, this);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 2.0f),
		FMath::Max(1.0f, Capsule->GetScaledCapsuleHalfHeight() - 4.0f));
	const FVector Start = GetActorLocation();
	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Start, Start + Dir2D * TTMPassengerCharLocal::PaxLuggageProbeCm, FQuat::Identity, ECC_Pawn, Shape, Params);
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Component = Hit.GetComponent();
		const AActor* Actor = Hit.GetActor();
		if ((Component && Component->IsSimulatingPhysics()) || (Actor && Actor->FindComponentByClass<UCargoItemComponent>()))
		{
			return true;
		}
	}
	return false;
}

void APassengerCharacter::ThinkFollow(double Now)
{
	APawn* Leader = NetState.LedBy;
	if (!Leader)
	{
		ResumeOwnGoal(false);
		return;
	}

	const float Dist = FVector::Dist(GetActorLocation(), Leader->GetActorLocation());
	if (Dist > Tuning.LostGripDistanceCm)
	{
		if (LostGripSince < 0.0)
		{
			LostGripSince = Now;
		}
		else if (Now - LostGripSince >= Tuning.LostGripSeconds)
		{
			if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
			{
				Manifest->ReleaseLead(this, /*bLostGrip*/ true);
			}
			return;
		}
	}
	else
	{
		LostGripSince = -1.0;
	}

	APassengerAIController* AI = GetPassengerController();
	if (!AI)
	{
		return;
	}

	// Leader on the other side of the hold/cabin doorway: line up on the door's axis on this side, then step straight
	// through its centre. A plain follow path hugs the door frame and the capsule snagged on it ~3.5 s (2P test).
	FVector DoorGoal = FVector::ZeroVector;
	const uint8 DoorPhase = Dist > Tuning.LeadFollowDistanceCm + 15.0f ? PickLeadDoorWaypoint(Leader, DoorGoal) : 0;
	if (DoorPhase != 0)
	{
		if (DoorPhase != LeadDoorPhase || !AI->IsWalking() || Now >= NextRepathTime)
		{
			// Exact waypoints: the centre must reach them (stop-on-overlap ended the walk a capsule radius short)
			if (DoorPhase == 1)
			{
				AI->WalkTo(DoorGoal, TTMPassengerCharLocal::PaxLeadDoorAcceptCm, /*bStopOnOverlap*/ false);
			}
			else
			{
				AI->StepTo(DoorGoal, TTMPassengerCharLocal::PaxLeadDoorAcceptCm, /*bStopOnOverlap*/ false);
			}
			NextRepathTime = Now + 0.5;
		}
		LeadDoorPhase = DoorPhase;
		return;
	}
	if (LeadDoorPhase != 0)
	{
		// Through: back to following the leader now
		LeadDoorPhase = 0;
		NextRepathTime = 0.0;
	}

	if (Dist > Tuning.LeadFollowDistanceCm + 15.0f && (!AI->IsWalking() || Now >= NextRepathTime))
	{
		AI->FollowActor(Leader, Tuning.LeadFollowDistanceCm);
		NextRepathTime = Now + 0.5;
	}
}

uint8 APassengerCharacter::PickLeadDoorWaypoint(const APawn* Leader, FVector& OutGoal) const
{
	using namespace TTMPassengerCharLocal;

	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	if (!Airlock || !Leader || Airlock->IsInnerSealed())
	{
		return 0;
	}
	const FVector Here = GetActorLocation();
	const bool bHereInHold = Airlock->ContainsPoint(Here);
	if (bHereInHold == Airlock->ContainsPoint(Leader->GetActorLocation()))
	{
		return 0;
	}

	// The door's axis is the airlock's X (+X aft, from the cabin into the hold)
	FVector Centre = Airlock->GetInnerDoorCentre();
	Centre.Z = Here.Z;
	const FVector Axis = Airlock->GetActorForwardVector().GetSafeNormal2D();
	if (Axis.IsNearlyZero())
	{
		return 0;
	}
	const FVector MySide = bHereInHold ? Axis : -Axis;

	const FVector FromCentre = Here - Centre;
	const float Along = FVector::DotProduct(FromCentre, MySide);
	const float Lateral = (FromCentre - MySide * Along).Size2D();
	// Lined up = within the accept radius plus a capsule radius of the line-up point (retest 2: a walk that stopped on
	// overlap ended ~50 cm short and phase 2 never started). Once stepping through it keeps going unless pushed well off.
	const float Radius = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
	const float AlongLimit = PaxLeadDoorApproachCm + PaxLeadDoorAcceptCm + Radius;
	const float LateralLimit = LeadDoorPhase == 2 ? PaxLeadDoorLineUpCm + PaxLeadDoorAcceptCm + Radius : PaxLeadDoorLineUpCm + PaxLeadDoorAcceptCm;
	if (Along > AlongLimit || Lateral > LateralLimit)
	{
		// Far from the door or off its axis: path to the line-up point on this side
		OutGoal = Centre + MySide * PaxLeadDoorApproachCm;
		return 1;
	}
	// Lined up: straight through to the matching point on the leader's side (it switches back to following once across)
	OutGoal = Centre - MySide * PaxLeadDoorApproachCm;
	return 2;
}

void APassengerCharacter::ThinkReaction(double Now)
{
	const double Elapsed = Now - NetState.ReactionServerTime;
	switch (NetState.Reaction)
	{
	case EPassengerReaction::Stumble:
		if (Elapsed >= Tuning.StumbleSeconds)
		{
			SetReaction(EPassengerReaction::None);
			NextRepathTime = 0.0;
		}
		break;

	case EPassengerReaction::Thrown:
		if ((Elapsed > 0.3 && GetCharacterMovement() && !GetCharacterMovement()->IsFalling()) || Elapsed > TTMPassengerCharLocal::PaxThrownTimeoutSeconds)
		{
			SetReaction(EPassengerReaction::KnockedDown);
		}
		break;

	case EPassengerReaction::KnockedDown:
		if (Elapsed >= Tuning.KnockedDownSeconds)
		{
			SetReaction(EPassengerReaction::GettingUp);
		}
		break;

	case EPassengerReaction::GettingUp:
		if (Elapsed >= Tuning.GettingUpSeconds)
		{
			NetState.Reaction = EPassengerReaction::None;
			ResumeOwnGoal(bComplainAfterReaction);
			bComplainAfterReaction = false;
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Stage 12: mood, wants, the Furious march (server) and Use on a passenger (any side reads, server acts)

float APassengerCharacter::GetCushionedMoodDelta(float Delta) const
{
	// R3 Deluxe Padded Seats: losses only, only in a seat, never a stowaway (read live)
	if (Delta < 0.0f && NetState.Seat && !NetState.bStowaway && UCompanyComponent::IsOwned(this, TTMUpgrades::PaddedSeats()))
	{
		return Delta * UCompanyComponent::GetUpgradeTuningFor(this).PaddedSeatMoodLossMultiplier;
	}
	return Delta;
}

void APassengerCharacter::AddMood(float Delta, const TCHAR* Why)
{
	const float Cushioned = GetCushionedMoodDelta(Delta);
	if (Cushioned != Delta && HasAuthority())
	{
		AddMoodUncushioned(Cushioned, *FString::Printf(TEXT("%s, padded seat %+.1f -> %+.1f"), Why, Delta, Cushioned));
		return;
	}
	AddMoodUncushioned(Delta, Why);
}

void APassengerCharacter::AddMoodUncushioned(float Delta, const TCHAR* Why)
{
	if (!HasAuthority() || NetState.bRemoved || FMath::IsNearlyZero(Delta))
	{
		return;
	}

	const EPassengerMoodBand OldBand = NetState.MoodBand;
	const float Old = Mood;
	Mood = FMath::Clamp(Mood + Delta, 0.0f, 100.0f);
	// Floored, so the shown number never reads a band above the real one (79.6 is "Fine 79", not "Fine 80")
	NetState.Mood = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Mood), 0, 100));
	NetState.MoodBand = Tuning.GetMoodBand(Mood);
	UE_LOG(LogPassengers, Log, TEXT("%s: mood %+.0f (%s): %.0f -> %.0f %s."), *NetState.DisplayName, Delta, Why, Old, Mood,
		TTMPassengerCharLocal::PaxMoodBandLabel(NetState.MoodBand));

	// Worse band: a grumble, unless they just said something about it
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (static_cast<uint8>(NetState.MoodBand) > static_cast<uint8>(OldBand) && Now - LastSayTime >= 1.0)
	{
		if (NetState.MoodBand == EPassengerMoodBand::Upset)
		{
			Say(TEXT("Hmph! This is no way to run an airline."), EPassengerSpeechTone::Grumble);
		}
		else if (NetState.MoodBand == EPassengerMoodBand::Furious)
		{
			Say(TEXT("That's it! I'm writing to Gopher Spacelines!"), EPassengerSpeechTone::Grumble);
		}
	}
	CommitNetState();
}

void APassengerCharacter::SetMood(float NewMood)
{
	AddMoodUncushioned(FMath::Clamp(NewMood, 0.0f, 100.0f) - Mood, TEXT("debug"));
}

void APassengerCharacter::Say(const FString& Text, EPassengerSpeechTone Tone)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	NetState.Speech.Text = Text.Left(80);
	NetState.Speech.Tone = Tone;
	++NetState.Speech.Count;
	LastSayTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	UE_LOG(LogPassengers, Log, TEXT("%s: \"%s\""), *NetState.DisplayName, *NetState.Speech.Text);
	CommitNetState();
}

void APassengerCharacter::SetWant(EPassengerWant NewWant, const TCHAR* Why)
{
	if (!HasAuthority() || NetState.Want == NewWant || NetState.bStowaway)
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetCallLamp(false);
	NetState.Want = NewWant;
	WantSince = Now;
	if (NewWant == EPassengerWant::None)
	{
		// The next roll comes WantRollMin-Max seconds after this one closed
		NextWantRollTime = -1.0;
		CommitNetState();
		return;
	}

	UE_LOG(LogPassengers, Log, TEXT("%s wants %s (%s)."), *NetState.DisplayName,
		NewWant == EPassengerWant::Drink ? TEXT("a drink") : NewWant == EPassengerWant::Calm ? TEXT("calming")
		: NewWant == EPassengerWant::CheckCrate ? TEXT("to know his crate is all right") : TEXT("to stretch"), Why);
	switch (NewWant)
	{
	case EPassengerWant::Drink:		Say(TEXT("Could I trouble you for a Gibby Fizz?")); break;
	case EPassengerWant::Calm:		Say(TEXT("Ohh, my nerves...")); break;
	case EPassengerWant::Stretch:	Say(TEXT("My legs have gone to sleep!")); break;
	default: break;
	}
	CommitNetState();
}

void APassengerCharacter::ClearWant(bool bIgnored)
{
	if (NetState.Want == EPassengerWant::None)
	{
		return;
	}
	if (bIgnored)
	{
		AddMood(Tuning.MoodWantIgnored, TEXT("want ignored"));
		Say(TEXT("Forget it, then!"), EPassengerSpeechTone::Grumble);
	}
	SetWant(EPassengerWant::None, bIgnored ? TEXT("ignored") : TEXT("closed"));
}

void APassengerCharacter::SetCallLamp(bool bOn)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!bOn)
	{
		if (APassengerSeat* LampSeat = CallLampSeat.Get())
		{
			LampSeat->SetCallLamp(false);
		}
		CallLampSeat.Reset();
		CallLampSince = -1.0;
		return;
	}
	if (APassengerSeat* Seat = NetState.Seat)
	{
		Seat->SetCallLamp(true);
		CallLampSeat = Seat;
		CallLampSince = Now;
		NextNeighbourPenaltyTime = Now + Tuning.CallButtonNeighbourSeconds;
		UE_LOG(LogPassengers, Log, TEXT("%s presses the call button (seat %s)."), *NetState.DisplayName, *Seat->GetSeatId().ToString());
	}
}

void APassengerCharacter::OnUnbuckled()
{
	if (!HasAuthority() || NetState.Want != EPassengerWant::Stretch || !NetState.Seat)
	{
		return;
	}
	AddMood(Tuning.MoodWantServed, TEXT("unbuckled to stretch (want served)"));
	SetWant(EPassengerWant::None, TEXT("served"));
	Say(TEXT("Ahh, that's better!"), EPassengerSpeechTone::Happy);
	StartStretching();
}

void APassengerCharacter::StartStretching()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	StandUp(false);
	Goal = EPassengerGoal::Stretching;
	GoalUntil = Now + FMath::FRandRange(Tuning.StretchMinSeconds, FMath::Max(Tuning.StretchMinSeconds, Tuning.StretchMaxSeconds));
	NetState.bStretching = true;
	UE_LOG(LogPassengers, Log, TEXT("%s stretches in the aisle for %.0f s."), *NetState.DisplayName, GoalUntil - Now);
	CommitNetState();
}

void APassengerCharacter::LeaveCockpit()
{
	if (NetState.bAtCockpit)
	{
		NetState.bAtCockpit = false;
		NextFuriousMarchTime = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + Tuning.FuriousCooldownSeconds;
	}
}

void APassengerCharacter::TickMood(double Now, float DeltaSeconds, bool bSignLit, bool bInFlight, bool bCruise)
{
	if (!HasAuthority() || NetState.bRemoved || NetState.Status == EPassengerStatus::LeftBehind)
	{
		return;
	}
	// Stage 11: outside the ship the sign rules and wants wait (the ejection already cost them)
	if (IsOutsideShip())
	{
		// Stage 14c: blown out (or put out) mid-trip: the trip and the crate want are over; the goal is the outside
		// state's (no walk back from out there)
		if (NetState.bFretting || NetState.Want == EPassengerWant::CheckCrate)
		{
			if (NetState.Want == EPassengerWant::CheckCrate)
			{
				SetWant(EPassengerWant::None, TEXT("outside the ship"));
				CheckCrateClosedTime = Now;
			}
			NetState.bFretting = false;
			FreightIgnoredSeconds = 0.0f;
			FreightWorrySeconds = 0.0f;
			FreightWorryTaken = 0.0f;
			UE_LOG(LogPassengers, Log, TEXT("%s: outside the ship; the trip to his crate is over."), *NetState.DisplayName);
			CommitNetState();
		}
		return;
	}

	const bool bBelted = IsBelted();
	const float TickSeconds = FMath::Max(1.0f, Tuning.MoodTickSeconds);

	// Waiting unbelted (in a seat, or standing about) under the lit sign
	if (bBelted)
	{
		// Belted: the next unbelted spell starts counting from zero
		UnbeltedUnderSignSeconds = 0.0f;
	}
	else if (bSignLit && (NetState.Seat || IsIdleStanding()))
	{
		UnbeltedUnderSignSeconds += DeltaSeconds;
		if (UnbeltedUnderSignSeconds >= TickSeconds)
		{
			UnbeltedUnderSignSeconds -= TickSeconds;
			AddMood(Tuning.MoodUnbeltedUnderSign, TEXT("unbelted under the lit sign"));
		}
	}

	// Smooth flight: belted with the sign off in Cruise, up to the cap per flight. Not while a want is open
	// (Drink, Calm or Stretch): an ignored want also forfeits the smooth-flight gain
	if (bCruise && !bSignLit && bBelted && NetState.Want == EPassengerWant::None && SmoothFlightGained < Tuning.MoodSmoothFlightCap)
	{
		SmoothFlightSeconds += DeltaSeconds;
		if (SmoothFlightSeconds >= TickSeconds)
		{
			SmoothFlightSeconds -= TickSeconds;
			const float Gain = FMath::Min(Tuning.MoodSmoothFlight, Tuning.MoodSmoothFlightCap - SmoothFlightGained);
			SmoothFlightGained += Gain;
			AddMood(Gain, TEXT("smooth flight"));
		}
	}

	// The sign on in flight (Ticket Check to Arrival): anyone standing about heads back to their seat and waits there
	const EMissionPhase Phase = TTMPassengerCharLocal::PaxCurrentPhase(this);
	const bool bSignPhase = static_cast<uint8>(Phase) >= static_cast<uint8>(EMissionPhase::TicketCheck)
		&& static_cast<uint8>(Phase) <= static_cast<uint8>(EMissionPhase::Arrival);
	// Stage 14c: on the way to his crate, by it, or knocking on the inner door to get to it, too
	const bool bFretGoal = Goal == EPassengerGoal::ToCrate || Goal == EPassengerGoal::AtCrate
		|| (Goal == EPassengerGoal::WaitAtDoor && GoalBeforeDoor == EPassengerGoal::ToCrate);
	if (bSignLit && bInFlight && bSignPhase && !NetState.Seat && !NetState.LedBy && !NetState.CarriedBy
		&& NetState.Reaction == EPassengerReaction::None && (Goal == EPassengerGoal::StandStill || Goal == EPassengerGoal::Stretching || bFretGoal))
	{
		UE_LOG(LogPassengers, Log, TEXT("%s: the seat belt sign is on; back to seat %s."), *NetState.DisplayName, *NetState.AssignedSeat.ToString());
		if (NetState.bFretting)
		{
			// The sign is one way to get him back: the want closes; he keeps the door rules on the walk back
			EndFretTrip(TEXT("the seat belt sign"));
		}
		NetState.bStretching = false;
		NetState.bComplaining = false;
		Goal = EPassengerGoal::ToSeat;
		NextRepathTime = 0.0;
		ProgressAnchorTime = -1.0;
		StuckRepaths = 0;
		CommitNetState();
	}

	TickFreight(Now, DeltaSeconds, bSignLit, bInFlight, bCruise);
	TickWants(Now, bSignLit, bInFlight, bCruise);
	TickFurious(Now, bSignLit, bInFlight);
}

void APassengerCharacter::TickWants(double Now, bool bSignLit, bool bInFlight, bool bCruise)
{
	const EMissionPhase Phase = TTMPassengerCharLocal::PaxCurrentPhase(this);
	if (Phase == EMissionPhase::None || static_cast<uint8>(Phase) > static_cast<uint8>(EMissionPhase::Arrival))
	{
		// Docked: wants are forgotten, no penalty
		if (NetState.Want != EPassengerWant::None)
		{
			SetWant(EPassengerWant::None, TEXT("docked"));
		}
		if (NetState.bFretting)
		{
			NetState.bFretting = false;
			CommitNetState();
		}
		NextWantRollTime = -1.0;
		return;
	}

	if (NetState.Want == EPassengerWant::CheckCrate)
	{
		// Stage 14c: TickFreight runs the crate want (no generic ignore); only the call button's ding is shared
		if (CallLampSince >= 0.0 && Now >= NextNeighbourPenaltyTime)
		{
			DingCallButtonNeighbours(Now);
		}
		return;
	}
	if (NetState.Want != EPassengerWant::None)
	{
		if (NetState.Want == EPassengerWant::Stretch && (bSignLit || !IsBelted()))
		{
			// The sign came on (they stay put), or they are out of the seat anyway: withdrawn, no penalty
			SetWant(EPassengerWant::None, TEXT("withdrawn"));
		}
		else if (Now - WantSince >= Tuning.WantIgnoredSeconds)
		{
			ClearWant(/*bIgnored*/ true);
		}
		else if (NetState.Want == EPassengerWant::Stretch && CallLampSince < 0.0 && Now - WantSince >= Tuning.CallButtonAfterSeconds)
		{
			SetCallLamp(true);
		}
		else if (CallLampSince >= 0.0 && Now >= NextNeighbourPenaltyTime)
		{
			DingCallButtonNeighbours(Now);
		}
		return;
	}

	// A new want: rolled in Cruise with the sign off, for someone free to ask (not Furious: they want the captain)
	const bool bCanRoll = bCruise && !bSignLit && !NetState.CarriedBy && !NetState.LedBy && NetState.Reaction == EPassengerReaction::None
		&& NetState.MoodBand != EPassengerMoodBand::Furious && Goal != EPassengerGoal::Stretching
		&& Goal != EPassengerGoal::ToCockpit && Goal != EPassengerGoal::BlockCockpit;
	if (!bCanRoll)
	{
		NextWantRollTime = -1.0;
		return;
	}
	const float RollMin = FMath::Max(1.0f, Tuning.WantRollMinSeconds);
	const float RollMax = FMath::Max(RollMin, Tuning.WantRollMaxSeconds);
	if (NextWantRollTime < 0.0)
	{
		NextWantRollTime = Now + FMath::FRandRange(RollMin, RollMax);
		return;
	}
	if (Now < NextWantRollTime)
	{
		return;
	}
	NextWantRollTime = Now + FMath::FRandRange(RollMin, RollMax);
	if (FMath::FRand() >= Tuning.WantChance)
	{
		return;
	}
	const bool bStretch = IsBelted() && FMath::FRand() < Tuning.StretchShare;
	SetWant(bStretch ? EPassengerWant::Stretch : EPassengerWant::Drink, TEXT("rolled in Cruise"));
}

void APassengerCharacter::DingCallButtonNeighbours(double Now)
{
	// The ding-ding-ding: everyone seated near the lamp is annoyed
	NextNeighbourPenaltyTime = Now + FMath::Max(1.0f, Tuning.CallButtonNeighbourSeconds);
	const APassengerSeat* LampSeat = CallLampSeat.Get();
	const FVector LampLocation = LampSeat ? LampSeat->GetSitTransform().GetLocation() : GetActorLocation();
	for (TActorIterator<APassengerCharacter> It(GetWorld()); It; ++It)
	{
		APassengerCharacter* Other = *It;
		if (Other != this && Other->GetNetState().Seat && !Other->GetNetState().bRemoved
			&& FVector::Dist2D(Other->GetActorLocation(), LampLocation) <= Tuning.CallButtonNeighbourRadiusCm)
		{
			Other->AddMood(Tuning.MoodCallButtonNeighbour, TEXT("the call button next to them"));
		}
	}
}

void APassengerCharacter::TickFurious(double Now, bool bSignLit, bool bInFlight)
{
	const bool bMarching = Goal == EPassengerGoal::ToCockpit || Goal == EPassengerGoal::BlockCockpit;
	if (NetState.MoodBand != EPassengerMoodBand::Furious)
	{
		if (bMarching)
		{
			// Cooled off (calmed, debug): back to their seat
			LeaveCockpit();
			Goal = EPassengerGoal::ToSeat;
			NextRepathTime = 0.0;
			CommitNetState();
		}
		return;
	}

	if (bMarching || !bInFlight || Now < NextFuriousMarchTime || IsBelted() || NetState.LedBy || NetState.CarriedBy
		|| NetState.Reaction != EPassengerReaction::None || Goal == EPassengerGoal::StepAside)
	{
		return;
	}

	const APassengerCockpitPoint* Point = APassengerCockpitPoint::Find(this);
	if (!Point)
	{
		if (!bWarnedNoCockpitPoint)
		{
			bWarnedNoCockpitPoint = true;
			UE_LOG(LogPassengers, Warning, TEXT("%s is Furious but the level has no APassengerCockpitPoint: no cockpit march."), *NetState.DisplayName);
		}
		return;
	}

	if (NetState.Seat)
	{
		StandUp(false);
	}
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	NetState.bStretching = false;
	NetState.bComplaining = false;
	NetState.bAtCockpit = true;
	Goal = EPassengerGoal::ToCockpit;
	NextRepathTime = 0.0;
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	UE_LOG(LogPassengers, Log, TEXT("%s is Furious: marching to the cockpit."), *NetState.DisplayName);
	Say(TEXT("I want to speak to the captain!"), EPassengerSpeechTone::Grumble);
	CommitNetState();
}

void APassengerCharacter::ThinkCockpit(double Now)
{
	APassengerAIController* AI = GetPassengerController();
	const APassengerCockpitPoint* Point = APassengerCockpitPoint::Find(this);
	if (!Point)
	{
		LeaveCockpit();
		Goal = EPassengerGoal::StandStill;
		CommitNetState();
		return;
	}

	const FVector Spot = Point->GetActorLocation();
	const float Dist = FVector::Dist2D(GetActorLocation(), Spot);
	if (Goal == EPassengerGoal::ToCockpit)
	{
		const bool bWalkEnded = AI && !AI->IsWalking() && NextRepathTime > 0.0 && Now >= NextRepathTime;
		if (Dist <= TTMPassengerCharLocal::PaxCockpitArriveCm || (bWalkEnded && Dist <= Point->RadiusCm))
		{
			if (AI)
			{
				AI->StopWalking();
			}
			Goal = EPassengerGoal::BlockCockpit;
			SetActorRotation(FRotator(0.0f, Point->GetActorRotation().Yaw, 0.0f));
			UE_LOG(LogPassengers, Log, TEXT("%s is blocking the cockpit doorway."), *NetState.DisplayName);
			CommitNetState();
		}
		else if (AI && !AI->IsWalking() && Now >= NextRepathTime)
		{
			AI->WalkTo(Spot, TTMPassengerCharLocal::PaxCockpitArriveCm * 0.5f);
			NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
		}
		return;
	}

	// Blocking: pushed out of the doorway, they march straight back in
	if (Dist > Point->RadiusCm)
	{
		Goal = EPassengerGoal::ToCockpit;
		NextRepathTime = 0.0;
	}
}

void APassengerCharacter::DebugMakeFurious()
{
	NextFuriousMarchTime = 0.0;
	SetMood(FMath::Max(0.0f, FMath::Min(Mood, Tuning.BandMinUpset - 5.0f)));
}

// ---------------------------------------------------------------------------------------------------------------
// Stage 14c: the passenger with freight (server unless marked; Docs/MixedRuns_Plan.md, "The passenger with freight")

namespace TTMPaxFreightLocal
{
	/** Stand spots tried around the crate, this far (cm, flat) from the nearest face of its own box, in this many
	 *  directions. Stage 14d confirm round: the first ring aims at the middle of the 55-85 cm band (with the 10 cm
	 *  acceptance she lands inside it); the second ring is only a fallback when no first-ring spot works (nearest to
	 *  her first inside each ring, so the outer ring never wins just by being nearer). */
	constexpr float FreightSpotMargins[] = { 70.0f, 100.0f };
	constexpr int32 FreightSpotAngles = 16;

	/** A direction is a side when it reaches the box no further than this x the shortest reach; others (the ends of a
	 *  long item, a crate's corners) are only a fallback. Long items (tuba 121 x 62) then always get a long side. */
	constexpr float FreightSideReachRatio = 1.3f;
	constexpr float FreightEndSpotFallback = 10000.0f;
	constexpr float FreightOuterRingFallback = 5000.0f;

	/** The 14c distances (FreightAtCrateCm, FreightFollowCm) are from a 0.7 m crate's centre: gap to the edge + this. */
	constexpr float FreightNominalHalfCm = 35.0f;

	/** The crate's box: centre, rotation and half extent (world cm) from its root body's local bounds. */
	bool FreightBox(const AActor* Crate, FVector& OutCentre, FQuat& OutRotation, FVector& OutExtent)
	{
		const UPrimitiveComponent* Root = Crate ? Cast<UPrimitiveComponent>(Crate->GetRootComponent()) : nullptr;
		if (!Root)
		{
			return false;
		}
		const FBoxSphereBounds Local = Root->CalcBounds(FTransform::Identity);
		const FTransform& World = Root->GetComponentTransform();
		OutCentre = World.TransformPosition(Local.Origin);
		OutRotation = World.GetRotation();
		OutExtent = Local.BoxExtent * World.GetScale3D().GetAbs();
		return true;
	}

	/** From the box centre along a flat direction to the box's side (cm): the footprint at the centre's height. */
	float FreightBoxReach(const FQuat& Rotation, const FVector& Extent, const FVector& FlatDir)
	{
		const FVector LocalDir = Rotation.UnrotateVector(FlatDir);
		float Reach = TNumericLimits<float>::Max();
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const float Component = FMath::Abs(LocalDir[Axis]);
			if (Component > KINDA_SMALL_NUMBER)
			{
				Reach = FMath::Min(Reach, Extent[Axis] / Component);
			}
		}
		return Reach == TNumericLimits<float>::Max() ? 0.0f : Reach;
	}

	/** The point of the crate's box nearest to Point, at the box centre's height (the actor location without a box). */
	FVector FreightClosestPoint(const AActor* Crate, const FVector& Point)
	{
		FVector Centre;
		FQuat Rotation;
		FVector Extent;
		if (!FreightBox(Crate, Centre, Rotation, Extent))
		{
			return Crate ? Crate->GetActorLocation() : Point;
		}
		const FVector Local = Rotation.UnrotateVector(FVector(Point.X, Point.Y, Centre.Z) - Centre);
		const FVector Clamped(FMath::Clamp(Local.X, -Extent.X, Extent.X), FMath::Clamp(Local.Y, -Extent.Y, Extent.Y),
			FMath::Clamp(Local.Z, -Extent.Z, Extent.Z));
		return Centre + Rotation.RotateVector(Clamped);
	}

	/** How far he is from his crate on the 14c scale: the flat gap to its box + FreightNominalHalfCm (a 0.7 m crate reads
	 *  as before; a canoe counts from its side, not its middle). */
	float FreightDistCm(const AActor* Crate, const FVector& Point)
	{
		return FVector::Dist2D(Point, FreightClosestPoint(Crate, Point)) + FreightNominalHalfCm;
	}

	/** Stage 14d editor round: he is at his stand spot within this (cm, flat); the walk there accepts this much (without
	 *  stop-on-overlap). Arriving by range on the way in (gap 115 cm) with a 40 cm + capsule acceptance stopped her
	 *  1.5 m off the item's end, short of the spot. */
	constexpr float FreightAtSpotCm = 15.0f;
	constexpr float FreightSpotAcceptCm = 10.0f;

	/** A walk to the crate stuck this many times (re-paths): he gives up ("I can't get near it!"). */
	constexpr int32 FreightGiveUpRepaths = 3;

	/** Inside the hold: any hold volume that is not the luggage rack (true if the level has none: nothing to test). */
	bool FreightIsInHold(const UWorld* World, const FVector& Point)
	{
		bool bAnyHold = false;
		for (TActorIterator<AHoldVolume> It(World); It; ++It)
		{
			if (It->IsLuggageRack())
			{
				continue;
			}
			bAnyHold = true;
			if (It->ContainsPoint(Point))
			{
				return true;
			}
		}
		return !bAnyHold;
	}

	/** No wall (world static) between From and the crate's middle. */
	bool FreightHasClearLine(const UWorld* World, const FVector& From, const AActor* Crate, const AActor* Self)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PaxFreightLine), false, Self);
		Params.AddIgnoredActor(Crate);
		FHitResult Hit;
		const FVector To = Crate->GetActorLocation() + FVector(0.0f, 0.0f, 35.0f);
		return !World->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	}

	/** Stage 14d: what the owner calls the freight in speech: "crate", or an oversize item's name ("tuba case"). */
	FString FreightNoun(const UObject* Context, FName FreightId)
	{
		const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(Context);
		return UCargoManifestComponent::GetOwnedItemNoun(Cargo ? Cargo->FindEntry(FreightId) : nullptr);
	}

	/** Stage 14d, economy item 6: false when the freight is an oversize item and its owner keeps the bag rules only
	 *  (FPassengerRunTuning::bOversizeOwnerFrets off): no want, no walk, no pad wait. */
	bool FreightFrets(const UObject* Context, FName FreightId, const FPassengerRunTuning& RunTuning)
	{
		if (RunTuning.bOversizeOwnerFrets)
		{
			return true;
		}
		const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(Context);
		const FCargoManifestEntry* Entry = Cargo ? Cargo->FindEntry(FreightId) : nullptr;
		return !(Entry && UCargoManifestComponent::IsOversizeEntry(*Entry));
	}
}

AActor* APassengerCharacter::FindFreightCrate() const
{
	if (NetState.FreightId.IsNone())
	{
		return nullptr;
	}
	const UCargoManifestComponent* Cargo = UCargoManifestComponent::Get(this);
	const FCargoManifestEntry* Entry = Cargo ? Cargo->FindEntry(NetState.FreightId) : nullptr;
	if (!Entry || !Entry->Crate || Entry->bForfeited || Entry->bLost || Entry->bRemoved || Entry->bDelivered
		|| UCargoManifestComponent::IsLuggageEntry(*Entry))
	{
		return nullptr;
	}
	return Entry->Crate;
}

void APassengerCharacter::SetFreightId(FName InFreightId)
{
	if (!HasAuthority() || NetState.FreightId == InFreightId)
	{
		return;
	}
	if (NetState.bFretting || NetState.Want == EPassengerWant::CheckCrate)
	{
		EndFretTrip(TEXT("the freight link changed"));
	}
	NetState.FreightId = InFreightId;
	bFreightSampleValid = false;
	UE_LOG(LogPassengers, Log, TEXT("%s now travels with %s."), *NetState.DisplayName,
		InFreightId.IsNone() ? TEXT("no freight") : *InFreightId.ToString());
	CommitNetState();
}

bool APassengerCharacter::OpenCheckCrateWant(const TCHAR* Why, bool bIgnoreCooldown, const TCHAR* Line)
{
	if (!HasAuthority() || NetState.bRemoved || NetState.bStowaway || NetState.Status == EPassengerStatus::LeftBehind
		|| NetState.FreightId.IsNone())
	{
		return false;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this);
	const bool bLiftedOff = Manifest && Manifest->GetManifest().bLiftedOff;
	const TCHAR* Refusal = nullptr;
	if (!bLiftedOff || !TTMPassengerCharLocal::PaxIsInFlightPhase(TTMPassengerCharLocal::PaxCurrentPhase(this)))
	{
		Refusal = TEXT("not in flight");
	}
	else if (!FindFreightCrate())
	{
		Refusal = TEXT("his crate is not aboard");
	}
	else if (!TTMPaxFreightLocal::FreightFrets(this, NetState.FreightId, Tuning))
	{
		Refusal = TEXT("an oversize item's owner keeps the bag rules only");
	}
	else if (NetState.Want == EPassengerWant::CheckCrate || NetState.bFretting)
	{
		Refusal = TEXT("already worried about it");
	}
	else if (NetState.Want == EPassengerWant::Calm)
	{
		Refusal = TEXT("a Calm want comes first");
	}
	else if (NetState.MoodBand == EPassengerMoodBand::Furious)
	{
		Refusal = TEXT("Furious: wants the captain, not the crate");
	}
	else if (NetState.CarriedBy || NetState.LedBy || IsOutsideShip())
	{
		Refusal = TEXT("carried, led or outside");
	}
	else if (!bIgnoreCooldown && Now - CheckCrateClosedTime < Tuning.FreightCooldownSeconds)
	{
		Refusal = TEXT("cooldown");
	}
	if (Refusal)
	{
		// The triggers and the roll's retries refuse often (cooldown, already open, a Calm want): quiet; PaxFret says why
		if (FCString::Strcmp(Why, TEXT("debug")) == 0)
		{
			UE_LOG(LogPassengers, Log, TEXT("%s: no CheckCrate want (%s; %s)."), *NetState.DisplayName, Why, Refusal);
		}
		else
		{
			UE_LOG(LogPassengers, Verbose, TEXT("%s: no CheckCrate want (%s; %s)."), *NetState.DisplayName, Why, Refusal);
		}
		return false;
	}

	// Replaces an open Drink or Stretch want with no penalty
	SetWant(EPassengerWant::CheckCrate, Why);
	FreightIgnoredSeconds = 0.0f;
	if (Line)
	{
		Say(Line);
	}
	return true;
}

void APassengerCharacter::TickFreight(double Now, float DeltaSeconds, bool bSignLit, bool bInFlight, bool bCruise)
{
	if (NetState.bStowaway || NetState.FreightId.IsNone())
	{
		return;
	}

	// Stage 14d: an oversize owner on the bag rules only never frets (as if it were not aboard)
	AActor* Crate = (bInFlight && TTMPaxFreightLocal::FreightFrets(this, NetState.FreightId, Tuning)) ? FindFreightCrate() : nullptr;
	if (!Crate)
	{
		// Docked, or the crate is gone (lost overboard, jettisoned): nothing to fret about; a trip turns back
		if (NetState.bFretting || NetState.Want == EPassengerWant::CheckCrate)
		{
			EndFretTrip(bInFlight ? TEXT("his crate is gone") : TEXT("docked"));
		}
		bFreightSampleValid = false;
		return;
	}

	// Trigger 2: his crate, not strapped, moved FreightSlideCm or more (flat) from its rest anchor in one check (every
	// FreightSlideCheckSeconds). physics-netcode's rules: the anchor follows the crate whenever a check finds it under
	// FreightSlideCm away; it re-anchors without triggering during the launch shake, the docking brake or a draft (and
	// 1 s after), when it is strapped or unstrapped, while it is held, after a reset, and on a teleport-sized jump. Banks
	// count: a hard bank sliding a loose crate is what should worry him.
	if (Now >= NextFreightSampleTime)
	{
		using namespace TTMPassengerCharLocal;
		NextFreightSampleTime = Now + FMath::Max(0.1f, Tuning.FreightSlideCheckSeconds);
		const ACargoCrate* Body = Cast<ACargoCrate>(Crate);
		const bool bSecured = Body ? Body->IsSecured() : TTMShipMotionBridge::IsPropSecured(Crate);
		const bool bHeld = Body && Body->IsHeld();
		const uint8 Resets = Body ? Body->GetResetCount() : 0;
		const AShipInteriorVolume* Interior = AShipInteriorVolume::Get(this);
		if (Interior && (Interior->IsShaking() || Interior->IsDrafting()))
		{
			FreightQuietUntil = Now + PaxFreightQuietAfterShakeSeconds;
		}
		const FVector Sample = Crate->GetActorLocation();
		const float Moved = bFreightSampleValid ? FVector::Dist2D(Sample, LastFreightSample) : 0.0f;
		const bool bReanchorOnly = !bFreightSampleValid || Now < FreightQuietUntil || bSecured || bSecured != bFreightWasSecured || bHeld
			|| Resets != FreightResetCount || Moved > PaxFreightTeleportCm;
		LastFreightSample = Sample;
		bFreightSampleValid = true;
		bFreightWasSecured = bSecured;
		FreightResetCount = Resets;
		if (!bReanchorOnly && Moved >= Tuning.FreightSlideCm
			&& OpenCheckCrateWant(TEXT("his loose crate slid"), false,
				*FString::Printf(TEXT("Was that my %s?!"), *TTMPaxFreightLocal::FreightNoun(this, NetState.FreightId))))
		{
			// Logged only when it opens the want (a bank slides it every check while the want is already open)
			UE_LOG(LogPassengers, Log, TEXT("%s: his loose crate %s slid %.0f cm in one check."), *NetState.DisplayName, *NetState.FreightId.ToString(), Moved);
		}
	}

	// Trigger 3: once per flight, at a random time in Cruise with the sign off, strapped or not (waits while Furious)
	if (bCruise && !bFreightRolled)
	{
		if (FreightRollTime < 0.0)
		{
			const float RollMin = FMath::Max(0.0f, Tuning.FreightRollMinSeconds);
			FreightRollTime = Now + FMath::FRandRange(RollMin, FMath::Max(RollMin, Tuning.FreightRollMaxSeconds));
		}
		else if (Now >= FreightRollTime && !bSignLit && NetState.MoodBand != EPassengerMoodBand::Furious)
		{
			// Rolled once; a hit the want refused (a Calm want open) tries again every PaxFreightRollRetrySeconds until it opens
			bool bHit = bFreightRollHitPending;
			if (!bHit)
			{
				bHit = FMath::FRand() < Tuning.FreightCheckRollChance;
				UE_LOG(LogPassengers, Log, TEXT("%s: the once-per-flight crate roll %s."), *NetState.DisplayName, bHit ? TEXT("hits") : TEXT("misses"));
			}
			const bool bOpened = bHit && (NetState.Want == EPassengerWant::CheckCrate
				|| OpenCheckCrateWant(TEXT("the once-per-flight roll"), true,
					*FString::Printf(TEXT("Is my %s all right back there?"), *TTMPaxFreightLocal::FreightNoun(this, NetState.FreightId))));
			if (bHit && !bOpened && !bFreightRollHitPending)
			{
				UE_LOG(LogPassengers, Log, TEXT("%s: the roll's CheckCrate want can't open yet (want %s%s); it tries again every %.0f s."),
					*NetState.DisplayName, *UPassengerManifestComponent::GetWantName(NetState.Want),
					NetState.bFretting ? TEXT(", on a trip to his crate") : TEXT(""), TTMPassengerCharLocal::PaxFreightRollRetrySeconds);
			}
			bFreightRollHitPending = bHit && !bOpened;
			bFreightRolled = !bFreightRollHitPending;
			if (bFreightRollHitPending)
			{
				FreightRollTime = Now + TTMPassengerCharLocal::PaxFreightRollRetrySeconds;
			}
		}
	}

	if (NetState.Want == EPassengerWant::CheckCrate && !NetState.bFretting)
	{
		if (bSignLit)
		{
			// The count pauses under the lit sign; seated, he presses the call button instead (the Stretch want's lamp)
			if (NetState.Seat && CallLampSince < 0.0)
			{
				SetCallLamp(true);
			}
		}
		else if (!NetState.CarriedBy && !NetState.LedBy && NetState.Reaction == EPassengerReaction::None
			&& Goal != EPassengerGoal::ToCockpit && Goal != EPassengerGoal::BlockCockpit)
		{
			FreightIgnoredSeconds += DeltaSeconds;
			if (FreightIgnoredSeconds >= Tuning.FreightIgnoreSeconds)
			{
				StartFretWalk(TEXT("ignored"));
			}
		}
	}

	if (!NetState.bFretting)
	{
		return;
	}

	// A trip interrupted (a tumble, a nudge, a let-go): back on the way, or back to the seat once the want is closed
	if (!NetState.Seat && !NetState.LedBy && !NetState.CarriedBy && NetState.Reaction == EPassengerReaction::None
		&& Goal == EPassengerGoal::StandStill)
	{
		Goal = (NetState.Want == EPassengerWant::CheckCrate && !bSignLit) ? EPassengerGoal::ToCrate : EPassengerGoal::ToSeat;
		NextRepathTime = 0.0;
		ProgressAnchorTime = -1.0;
		StuckRepaths = 0;
		CommitNetState();
	}

	// The worry tick: by his crate, FreightWorryDelta every FreightWorryTickSeconds, at most FreightWorryCapPerTrip a trip
	if (Goal == EPassengerGoal::AtCrate && FreightWorryTaken > Tuning.FreightWorryCapPerTrip)
	{
		const float TickSeconds = FMath::Max(0.5f, Tuning.FreightWorryTickSeconds);
		FreightWorrySeconds += DeltaSeconds;
		if (FreightWorrySeconds >= TickSeconds)
		{
			FreightWorrySeconds -= TickSeconds;
			const float Worry = FMath::Max(Tuning.FreightWorryDelta, Tuning.FreightWorryCapPerTrip - FreightWorryTaken);
			FreightWorryTaken += Worry;
			AddMood(Worry, TEXT("fretting by his crate"));
		}
	}
}

void APassengerCharacter::StartFretWalk(const TCHAR* Why)
{
	if (NetState.bFretting || NetState.bRemoved || NetState.CarriedBy || NetState.LedBy)
	{
		return;
	}
	SetCallLamp(false);
	if (NetState.Seat)
	{
		// He unbuckles himself
		StandUp(false);
	}
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	NetState.bFretting = true;
	NetState.bStretching = false;
	NetState.bComplaining = false;
	Goal = EPassengerGoal::ToCrate;
	NextRepathTime = 0.0;
	NextDoorCheckTime = 0.0;
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	FreightWorrySeconds = 0.0f;
	FreightWorryTaken = 0.0f;
	SetWalkSpeed(Tuning.WalkSpeedCmS);
	UE_LOG(LogPassengers, Log, TEXT("%s walks aft to check on %s (%s)."), *NetState.DisplayName, *NetState.FreightId.ToString(), Why);
	CommitNetState();
}

void APassengerCharacter::EndFretTrip(const TCHAR* Why)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (NetState.Want == EPassengerWant::CheckCrate)
	{
		SetWant(EPassengerWant::None, Why);
		CheckCrateClosedTime = Now;
	}
	FreightIgnoredSeconds = 0.0f;
	FreightWorrySeconds = 0.0f;
	if (!NetState.bFretting)
	{
		return;
	}
	UE_LOG(LogPassengers, Log, TEXT("%s: the trip to his crate is over (%s; worry %.0f)."), *NetState.DisplayName, Why, FreightWorryTaken);
	FreightWorryTaken = 0.0f;

	// On his feet (walking there, by it, knocking to get to it, or stood up after a tumble): he walks back to his seat,
	// still on the trip so the door rules apply on the way (SitIn ends it). Seated, led or carried: it ends here.
	if (!NetState.Seat && !NetState.LedBy && !NetState.CarriedBy)
	{
		const bool bHeadingBack = Goal == EPassengerGoal::ToSeat || (Goal == EPassengerGoal::WaitAtDoor && GoalBeforeDoor == EPassengerGoal::ToSeat);
		if (!bHeadingBack)
		{
			if (APassengerAIController* AI = GetPassengerController())
			{
				AI->StopWalking();
			}
			Goal = EPassengerGoal::ToSeat;
			NextRepathTime = 0.0;
			NextDoorCheckTime = 0.0;
			ProgressAnchorTime = -1.0;
			StuckRepaths = 0;
			SeatStraightSteps = 0;
		}
	}
	else
	{
		NetState.bFretting = false;
	}
	CommitNetState();
}

void APassengerCharacter::ThinkToCrate(double Now)
{
	if (ThinkShoreDoors(Now))
	{
		return;
	}
	const AActor* Crate = FindFreightCrate();
	if (!Crate)
	{
		EndFretTrip(TEXT("his crate is gone"));
		return;
	}
	FVector Spot;
	if (!GetShoreWalkTarget(EPassengerGoal::ToCrate, Spot) || StuckRepaths >= TTMPaxFreightLocal::FreightGiveUpRepaths)
	{
		// No spot by it he can reach (wedged against a bulkhead, boxed in by cargo), or the walk keeps sticking
		UE_LOG(LogPassengers, Log, TEXT("%s can't get near his crate %s (%s); back to his seat."), *NetState.DisplayName,
			*NetState.FreightId.ToString(), StuckRepaths >= TTMPaxFreightLocal::FreightGiveUpRepaths ? TEXT("stuck") : TEXT("no reachable spot"));
		// Once a flight: a crate wedged out of reach that keeps sliding would otherwise drain it every cooldown
		if (!bFreightGiveUpPaid)
		{
			bFreightGiveUpPaid = true;
			AddMood(Tuning.FreightWorryDelta, TEXT("can't get near his crate"));
		}
		Say(TEXT("I can't get near it!"), EPassengerSpeechTone::Grumble);
		EndFretTrip(TEXT("can't get near his crate"));
		return;
	}
	APassengerAIController* AI = GetPassengerController();
	const FVector Location = GetActorLocation();
	const float Dist = TTMPaxFreightLocal::FreightDistCm(Crate, Location);
	const bool bWalkEnded = AI && !AI->IsWalking() && Now >= NextRepathTime;
	// By it: at the stand spot beside it (stage 14d: not by range on the way in, which stopped him off a long item's end),
	// or his walk ended near it (something in the way of the spot); in the hold, with nothing (a bulkhead) between them
	const bool bClose = FVector::Dist2D(Location, Spot) <= TTMPaxFreightLocal::FreightAtSpotCm
		|| (bWalkEnded && NextRepathTime > 0.0 && Dist <= Tuning.FreightAtCrateCm);
	if (bClose && TTMPaxFreightLocal::FreightIsInHold(GetWorld(), Location)
		&& TTMPaxFreightLocal::FreightHasClearLine(GetWorld(), Location, Crate, this))
	{
		if (AI)
		{
			AI->StopWalking();
		}
		Goal = EPassengerGoal::AtCrate;
		FreightWorrySeconds = 0.0f;
		// Faces the nearest point of its side (a canoe's middle, not its far end)
		const FVector Nearest = TTMPaxFreightLocal::FreightClosestPoint(Crate, Location);
		const FVector ToCrate = (Nearest - Location).GetSafeNormal2D();
		if (!ToCrate.IsNearlyZero())
		{
			SetActorRotation(FRotator(0.0f, ToCrate.Rotation().Yaw, 0.0f));
		}
		FVector BoxCentre;
		FQuat BoxRotation;
		FVector BoxExtent;
		const bool bHasBox = TTMPaxFreightLocal::FreightBox(Crate, BoxCentre, BoxRotation, BoxExtent);
		UE_LOG(LogPassengers, Log, TEXT("%s is by his crate %s, wringing his hands (%.0f cm from its side%s; box %.0f x %.0f x %.0f cm)."),
			*NetState.DisplayName, *NetState.FreightId.ToString(), FVector::Dist2D(Location, Nearest),
			FVector::Dist2D(Location, Spot) <= TTMPaxFreightLocal::FreightAtSpotCm ? TEXT(", at the spot") : TEXT(", the walk ended short"),
			bHasBox ? BoxExtent.X * 2.0f : 0.0f, bHasBox ? BoxExtent.Y * 2.0f : 0.0f, bHasBox ? BoxExtent.Z * 2.0f : 0.0f);
		Say(FString::Printf(TEXT("Oh, my poor %s..."), *TTMPaxFreightLocal::FreightNoun(this, NetState.FreightId)), EPassengerSpeechTone::Grumble);
		return;
	}
	if (bWalkEnded && AI)
	{
		// No stop-on-overlap: that adds his capsule radius to the acceptance and leaves him short of the spot
		AI->WalkTo(Spot, TTMPaxFreightLocal::FreightSpotAcceptCm, false);
		NextRepathTime = Now + TTMPassengerCharLocal::PaxRepathSeconds;
	}
}

void APassengerCharacter::ThinkAtCrate(double Now)
{
	const AActor* Crate = FindFreightCrate();
	if (!Crate)
	{
		EndFretTrip(TEXT("his crate is gone"));
		return;
	}
	// It slid off (or he was nudged away, or out of the hold, or something is now between them): after it
	const FVector Location = GetActorLocation();
	if (TTMPaxFreightLocal::FreightDistCm(Crate, Location) > Tuning.FreightFollowCm || !TTMPaxFreightLocal::FreightIsInHold(GetWorld(), Location)
		|| !TTMPaxFreightLocal::FreightHasClearLine(GetWorld(), Location, Crate, this))
	{
		Goal = EPassengerGoal::ToCrate;
		NextRepathTime = 0.0;
		ProgressAnchorTime = -1.0;
		CommitNetState();
	}
}

void APassengerCharacter::Reassure(APlayerController* By)
{
	const AActor* Crate = FindFreightCrate();
	const UCargoItemComponent* Item = Crate ? Crate->FindComponentByClass<UCargoItemComponent>() : nullptr;
	const bool bStrapped = Crate && TTMShipMotionBridge::IsPropSecured(Crate);
	const int32 Dents = Item ? Item->GetDentCount() : 0;
	const FString ByName = GetNameSafe(By ? By->PlayerState : nullptr);
	if (!Crate)
	{
		EndFretTrip(TEXT("reassured; his crate is gone"));
		return;
	}

	if (!NetState.bFretting)
	{
		// At his seat (or standing about, not on a trip): "It's fine. It's strapped." He takes your word for it only if
		// it is true
		if (bStrapped && Dents == 0)
		{
			// The served want's +15 is paid once a flight; later serves only close it (no strap-shove-strap farming)
			if (!bCheckCrateServedPaid)
			{
				bCheckCrateServedPaid = true;
				AddMood(Tuning.MoodWantServed, TEXT("reassured about his crate (want served)"));
			}
			EndFretTrip(TEXT("served"));
			Say(TEXT("Oh, good. Thank you."), EPassengerSpeechTone::Happy);
			UE_LOG(LogPassengers, Log, TEXT("%s reassured %s at his seat (crate strapped, no dents)."), *ByName, *NetState.DisplayName);
			return;
		}
		UE_LOG(LogPassengers, Log, TEXT("%s: not believed (%s)."), *NetState.DisplayName, Dents > 0 ? TEXT("dented") : TEXT("loose"));
		if (UPassengerManifestComponent::IsSeatBeltSignLit(this))
		{
			// Not while the sign is lit: he goes the moment it is off
			FreightIgnoredSeconds = Tuning.FreightIgnoreSeconds;
			Say(TEXT("I'll see for myself, the moment that sign is off!"), EPassengerSpeechTone::Grumble);
			return;
		}
		Say(TEXT("I'll see for myself!"), EPassengerSpeechTone::Grumble);
		StartFretWalk(TEXT("not believed"));
		return;
	}

	// On a trip (on the way, at a shut door or by the crate): only the truth in front of him works
	if (Dents > 0)
	{
		Say(TEXT("It's DENTED!"), EPassengerSpeechTone::Grumble);
		UE_LOG(LogPassengers, Log, TEXT("%s: Reassure refused (his crate is dented)."), *NetState.DisplayName);
		return;
	}
	if (!bStrapped)
	{
		Say(TEXT("It's not even strapped down!"), EPassengerSpeechTone::Grumble);
		UE_LOG(LogPassengers, Log, TEXT("%s: Reassure refused (his crate is loose)."), *NetState.DisplayName);
		return;
	}
	Say(TEXT("That's better."), EPassengerSpeechTone::Happy);
	UE_LOG(LogPassengers, Log, TEXT("%s reassured %s by his crate; he walks back."), *ByName, *NetState.DisplayName);
	EndFretTrip(TEXT("reassured by his crate"));
}

bool APassengerCharacter::IsWaitingForFreightSignature() const
{
	if (NetState.FreightId.IsNone() || !TTMPaxFreightLocal::FreightFrets(this, NetState.FreightId, Tuning))
	{
		return false;
	}
	const UMissionDirectorComponent* Director = UMissionDirectorComponent::Get(this);
	const UCargoDeliveryComponent* Delivery = UCargoDeliveryComponent::Get(this);
	if (!Director || !Director->IsTurnaround() || !Delivery || Delivery->GetReceipt().bFrozen)
	{
		return false;
	}
	const FDeliveryReceiptEntry* Line = Delivery->GetReceipt().Entries.FindByPredicate(
		[this](const FDeliveryReceiptEntry& E) { return E.ManifestId == NetState.FreightId; });
	return Line && Line->bToDeliver;
}

void APassengerCharacter::ShoreWaitForFreight()
{
	// The pad's side, off the line from the rear door to it (the crate lane), just outside its edge
	const ADeliveryZone* Pad = nullptr;
	for (TActorIterator<ADeliveryZone> It(GetWorld()); It; ++It)
	{
		Pad = *It;
		break;
	}
	const UBoxComponent* Box = Pad ? Pad->GetZoneBox() : nullptr;
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	if (!Box || !Airlock)
	{
		// No pad or no ship door to measure from: an ordinary shore outing
		UE_LOG(LogPassengers, Warning, TEXT("%s: no DELIVERIES pad (ADeliveryZone) or airlock; goes ashore without waiting for his crate."), *NetState.DisplayName);
		ShoreGoTo(nullptr, TEXT("Finally!"));
		return;
	}
	FVector HatchCentre;
	FVector Outward;
	Airlock->GetHatchPlane(HatchCentre, Outward);
	const FVector PadCentre = Box->GetComponentLocation();
	const FVector Lane = (PadCentre - HatchCentre).GetSafeNormal2D();
	FVector Side = FVector::CrossProduct(FVector::UpVector, Lane.IsNearlyZero() ? Outward.GetSafeNormal2D() : Lane);
	// The side nearer the ship's centre line is as good as any: pick the one on his side of the lane
	if (FVector::DotProduct(GetActorLocation() - PadCentre, Side) < 0.0f)
	{
		Side = -Side;
	}
	const FVector Extent = Box->GetScaledBoxExtent();
	const FTransform& BoxTransform = Box->GetComponentTransform();
	const float HalfAcross = FMath::Abs(FVector::DotProduct(Side, BoxTransform.GetUnitAxis(EAxis::X))) * Extent.X
		+ FMath::Abs(FVector::DotProduct(Side, BoxTransform.GetUnitAxis(EAxis::Y))) * Extent.Y;

	ShoreGoTo(nullptr, *FString::Printf(TEXT("I'll wait for my %s, thank you."), *TTMPaxFreightLocal::FreightNoun(this, NetState.FreightId)));
	AttractionSpot = PadCentre + Side * (HalfAcross + TTMPassengerCharLocal::PaxFreightPadClearCm);
	AttractionSpot.Z = GetActorLocation().Z;
	bWaitingAtFreightPad = true;
	UE_LOG(LogPassengers, Log, TEXT("%s waits by the DELIVERIES pad for %s to be signed for."), *NetState.DisplayName, *NetState.FreightId.ToString());
}

void APassengerCharacter::SetMoodTo(float NewMood, const TCHAR* Why)
{
	AddMoodUncushioned(FMath::Clamp(NewMood, 0.0f, 100.0f) - Mood, Why);
}

void APassengerCharacter::SettleFreightAtReceipt(bool bIntact)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	if (bIntact)
	{
		AddMood(Tuning.FreightIntactDelta, TEXT("his crate arrived intact"));
		Say(TEXT("Splendid!"), EPassengerSpeechTone::Happy);
	}
	else
	{
		SetMoodTo(Tuning.FreightBadReceiptMood, TEXT("his crate on the receipt"));
		Say(TEXT("Look at it! LOOK at it!"), EPassengerSpeechTone::Grumble);
	}
}

void APassengerCharacter::ServeDrink(APlayerController* By)
{
	if (NetState.Want == EPassengerWant::Drink)
	{
		AddMood(Tuning.MoodWantServed, TEXT("served a drink (want served)"));
		SetWant(EPassengerWant::None, TEXT("served"));
	}
	else
	{
		// A drink they did not ask for: a little nicer, capped per run (no drink farming)
		const float Gain = FMath::Max(0.0f, FMath::Min(Tuning.MoodDrinkNoWant, Tuning.MoodDrinkNoWantCap - DrinkNoWantGained));
		DrinkNoWantGained += Gain;
		AddMood(Gain, TEXT("served a drink (no want)"));
	}
	Say(TEXT("Ahh, Gibby Fizz!"), EPassengerSpeechTone::Served);

	// The cup is gone (drunk)
	const APawn* Pawn = By ? By->GetPawn() : nullptr;
	const UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	const UGrabbableComponent* Held = Grabber ? Grabber->GetHeldGrabbable() : nullptr;
	if (APaperCup* Cup = Held ? Cast<APaperCup>(Held->GetOwner()) : nullptr)
	{
		Cup->TakeOutOfHands();
		Cup->Destroy();
	}
	UE_LOG(LogPassengers, Log, TEXT("%s served %s a Gibby Fizz."), *GetNameSafe(By ? By->PlayerState : nullptr), *NetState.DisplayName);
}

void APassengerCharacter::Calm(APlayerController* By)
{
	const bool bWasMarching = Goal == EPassengerGoal::ToCockpit || Goal == EPassengerGoal::BlockCockpit;
	if (NetState.Want == EPassengerWant::Calm)
	{
		AddMood(Tuning.MoodWantServed, TEXT("calmed (want served)"));
		SetWant(EPassengerWant::None, TEXT("served"));
	}
	else
	{
		AddMood(Tuning.MoodCalmed, TEXT("calmed"));
	}
	Say(TEXT("Thank you, dear. I feel better."), EPassengerSpeechTone::Happy);

	// Calmed while Furious: they leave the captain alone for a while (and walk back to their seat)
	NextFuriousMarchTime = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + Tuning.FuriousCooldownSeconds;
	if (bWasMarching)
	{
		LeaveCockpit();
		if (APassengerAIController* AI = GetPassengerController())
		{
			AI->StopWalking();
		}
		Goal = EPassengerGoal::ToSeat;
		NextRepathTime = 0.0;
		CommitNetState();
	}
	UE_LOG(LogPassengers, Log, TEXT("%s calmed %s."), *GetNameSafe(By ? By->PlayerState : nullptr), *NetState.DisplayName);
}

bool APassengerCharacter::IsHoldingCup(const APlayerController* User)
{
	const APawn* Pawn = User ? User->GetPawn() : nullptr;
	const UGrabberComponent* Grabber = Pawn ? Pawn->FindComponentByClass<UGrabberComponent>() : nullptr;
	const UGrabbableComponent* Held = Grabber ? Grabber->GetHeldGrabbable() : nullptr;
	return Held && Held->GetOwner() && Held->GetOwner()->IsA<APaperCup>();
}

EPassengerUseAction APassengerCharacter::GetUseActionFor(const APlayerController* User) const
{
	if (!User || NetState.bRemoved || NetState.PassengerId.IsNone() || NetState.CarriedBy
		|| NetState.Status == EPassengerStatus::LeftBehind || NetState.Reaction == EPassengerReaction::Thrown)
	{
		return EPassengerUseAction::None;
	}
	// Stage 9: the walk-up ticket book on a found stowaway, led by a crew member too (CanStartUse refuses one not caught
	// yet, one already asked, and outside flight)
	if (NetState.bStowaway && !IsStowawayHidden() && AWalkUpTicketBook::GetHeldBook(User->GetPawn()))
	{
		return EPassengerUseAction::OfferTicket;
	}
	if (NetState.LedBy)
	{
		return EPassengerUseAction::None;
	}
	// Stage 8: holding the ticket punch, Use punches (CanStartUse refuses a done ticket, a stowaway, and outside flight)
	if (!IsStowawayHidden() && ATicketPunch::GetHeldPunch(User->GetPawn()))
	{
		return EPassengerUseAction::Punch;
	}
	// Stage 13: an Engrossed passenger ashore after the horn needs a word ("Time to go!")
	if (NetState.RoundUpBehaviour == EPassengerRoundUp::Engrossed && !NetState.bAsleep
		&& (NetState.ShoreState == EPassengerShoreState::AtAttraction || NetState.ShoreState == EPassengerShoreState::Ashore))
	{
		return EPassengerUseAction::Recall;
	}
	// A cup in hand makes Serve the action only for someone who asked for a drink, or a seated passenger (the unasked
	// drink; seated ones are in the Use trace anyway). A standing passenger with no want stays out of the trace, and a
	// Furious one with no Drink want gets Calm, cup or not.
	const bool bHoldingCup = IsHoldingCup(User);
	if (bHoldingCup && NetState.Want == EPassengerWant::Drink)
	{
		return EPassengerUseAction::Serve;
	}
	if (NetState.Want == EPassengerWant::Calm || NetState.MoodBand == EPassengerMoodBand::Furious)
	{
		return EPassengerUseAction::Calm;
	}
	// Stage 14c: "Is my crate all right back there?", at his seat or by the crate
	if (NetState.Want == EPassengerWant::CheckCrate)
	{
		return EPassengerUseAction::Reassure;
	}
	if (bHoldingCup && NetState.Seat)
	{
		return EPassengerUseAction::Serve;
	}
	return EPassengerUseAction::None;
}

FText APassengerCharacter::GetUsePrompt() const
{
	return FText::FromString(NetState.DisplayName);
}

FText APassengerCharacter::GetUsePromptFor(const APlayerController* User) const
{
	const TWeakObjectPtr<const APlayerController> Key(User);
	const EPassengerUseAction* Locked = LockedUseActions.Find(Key);
	switch (Locked ? *Locked : GetUseActionFor(User))
	{
	case EPassengerUseAction::Serve:
		return FText::FromString(FString::Printf(TEXT("Serve %s"), *NetState.ShortName));
	case EPassengerUseAction::Calm:
		return FText::FromString(NetState.MoodBand == EPassengerMoodBand::Furious
			? FString::Printf(TEXT("Calm %s down"), *NetState.ShortName) : FString::Printf(TEXT("There, there (%s)"), *NetState.ShortName));
	case EPassengerUseAction::Recall:
		return FText::FromString(FString::Printf(TEXT("Time to go! (%s)"), *NetState.ShortName));
	case EPassengerUseAction::Reassure:
		return FText::FromString(FString::Printf(TEXT("Reassure %s"), *NetState.ShortName));
	case EPassengerUseAction::Punch:
		return FText::FromString(NetState.bVerified ? FString::Printf(TEXT("Already punched (%s)"), *NetState.ShortName)
			: FString::Printf(TEXT("Punch %s's ticket"), *NetState.ShortName));
	case EPassengerUseAction::OfferTicket:
		return FText::FromString(NetState.StowawayOffer == EStowawayOffer::Refused ? FString(TEXT("They already said no."))
			: (NetState.StowawayOffer == EStowawayOffer::Thinking ? FString::Printf(TEXT("%s is thinking it over"), *NetState.ShortName)
			: FString::Printf(TEXT("Offer %s a walk-up ticket"), *NetState.ShortName)));
	default:
		return GetUsePrompt();
	}
}

float APassengerCharacter::GetUseHoldSecondsFor(const APlayerController* User) const
{
	const TWeakObjectPtr<const APlayerController> Key(User);
	const EPassengerUseAction* Locked = LockedUseActions.Find(Key);
	const EPassengerUseAction Action = Locked ? *Locked : GetUseActionFor(User);
	if (Action == EPassengerUseAction::Serve)
	{
		return ServeHoldSeconds;
	}
	if (Action == EPassengerUseAction::Recall)
	{
		return RecallHoldSeconds;
	}
	if (Action == EPassengerUseAction::Punch)
	{
		return Tuning.TicketPunchHoldSeconds;
	}
	if (Action == EPassengerUseAction::OfferTicket)
	{
		return Tuning.TicketOfferHoldSeconds;
	}
	if (Action == EPassengerUseAction::Reassure)
	{
		return Tuning.FreightReassureHoldSeconds;
	}
	if (Action == EPassengerUseAction::Calm)
	{
		// The hold length is locked at the start (LockedCalmSeconds), so a mood change mid-hold cannot end it early
		if (const float* Seconds = LockedCalmSeconds.Find(Key))
		{
			return *Seconds;
		}
		return NetState.MoodBand == EPassengerMoodBand::Furious ? CalmFuriousHoldSeconds : CalmHoldSeconds;
	}
	return 0.0f;
}

bool APassengerCharacter::CanUse(const APlayerController* User) const
{
	return GetUseActionFor(User) != EPassengerUseAction::None;
}

bool APassengerCharacter::CanStartUse(APlayerController* User, FText& OutRefusal) const
{
	const EPassengerUseAction Action = GetUseActionFor(User);
	if (Action == EPassengerUseAction::OfferTicket)
	{
		if (NetState.StowawayOffer == EStowawayOffer::Refused)
		{
			OutRefusal = FText::FromString(TEXT("[Cabin] They already said no."));
			return false;
		}
		if (NetState.StowawayOffer != EStowawayOffer::None)
		{
			OutRefusal = FText::FromString(FString::Printf(TEXT("[Cabin] %s is thinking it over."), *NetState.ShortName));
			return false;
		}
		if (!IsStowawayCaughtForOffer())
		{
			OutRefusal = FText::FromString(FString::Printf(TEXT("[Cabin] Catch %s first: nobody buys a ticket on the run."), *NetState.ShortName));
			return false;
		}
		if (!TTMPassengerCharLocal::PaxIsInFlightPhase(TTMPassengerCharLocal::PaxCurrentPhase(this)) || IsOutsideShip())
		{
			OutRefusal = FText::FromString(TEXT("[Cabin] Walk-up tickets are sold in flight."));
			return false;
		}
		return true;
	}
	if (Action == EPassengerUseAction::Punch)
	{
		if (NetState.bStowaway)
		{
			OutRefusal = FText::FromString(FString::Printf(TEXT("[Cabin] %s has no ticket!"), *NetState.ShortName));
			return false;
		}
		if (NetState.bVerified)
		{
			OutRefusal = FText::FromString(TEXT("[Cabin] Already punched."));
			return false;
		}
		if (!TTMPassengerCharLocal::PaxIsInFlightPhase(TTMPassengerCharLocal::PaxCurrentPhase(this)))
		{
			OutRefusal = FText::FromString(TEXT("[Cabin] Tickets are punched in flight."));
			return false;
		}
		if (IsOnTheFloor())
		{
			OutRefusal = FText::FromString(FString::Printf(TEXT("[Cabin] Let %s get back up first."), *NetState.ShortName));
			return false;
		}
		return true;
	}
	if (Action == EPassengerUseAction::None)
	{
		OutRefusal = FText::FromString(FString::Printf(TEXT("[Cabin] %s doesn't need anything right now."), *NetState.DisplayName));
		return false;
	}
	return true;
}

bool APassengerCharacter::CanContinueUse(const APlayerController* User) const
{
	const EPassengerUseAction* Locked = LockedUseActions.Find(TWeakObjectPtr<const APlayerController>(User));
	if (!Locked)
	{
		return GetUseActionFor(User) != EPassengerUseAction::None;
	}
	// Serving needs the cup still in hand and someone to take it (the Drink want, or seated); calming, that they still
	// need it. Either stops if they are taken away (carried, led, thrown, removed, left behind).
	const bool bAvailable = User && !NetState.bRemoved && !NetState.CarriedBy && !NetState.LedBy
		&& NetState.Reaction != EPassengerReaction::Thrown && NetState.Status != EPassengerStatus::LeftBehind;
	if (*Locked == EPassengerUseAction::Serve)
	{
		return bAvailable && IsHoldingCup(User) && (NetState.Want == EPassengerWant::Drink || NetState.Seat);
	}
	if (*Locked == EPassengerUseAction::Calm)
	{
		return bAvailable && (NetState.Want == EPassengerWant::Calm || NetState.MoodBand == EPassengerMoodBand::Furious);
	}
	if (*Locked == EPassengerUseAction::Recall)
	{
		return bAvailable && NetState.RoundUpBehaviour == EPassengerRoundUp::Engrossed;
	}
	if (*Locked == EPassengerUseAction::Reassure)
	{
		return bAvailable && NetState.Want == EPassengerWant::CheckCrate;
	}
	if (*Locked == EPassengerUseAction::Punch)
	{
		return bAvailable && !NetState.bVerified && !NetState.bStowaway && !IsOnTheFloor() && ATicketPunch::GetHeldPunch(User->GetPawn());
	}
	if (*Locked == EPassengerUseAction::OfferTicket)
	{
		// Led is fine (another crew member offers); carried, thrown or gone is not
		return User && !NetState.bRemoved && !NetState.CarriedBy && NetState.Reaction != EPassengerReaction::Thrown && NetState.bStowaway
			&& NetState.StowawayOffer == EStowawayOffer::None && IsStowawayCaughtForOffer() && !IsOutsideShip()
			&& AWalkUpTicketBook::GetHeldBook(User->GetPawn());
	}
	return false;
}

void APassengerCharacter::OnUseStarted(APlayerController* User)
{
	const TWeakObjectPtr<const APlayerController> Key(User);
	const EPassengerUseAction Action = GetUseActionFor(User);
	LockedUseActions.Add(Key, Action);
	if (Action == EPassengerUseAction::Calm)
	{
		LockedCalmSeconds.Add(Key, NetState.MoodBand == EPassengerMoodBand::Furious ? CalmFuriousHoldSeconds : CalmHoldSeconds);
	}
	// Stage 8 (Should): they hold their pass out to the punch
	if (Action == EPassengerUseAction::Punch && HasAuthority() && !NetState.bPassOut)
	{
		GetWorldTimerManager().ClearTimer(PassAwayTimer);
		NetState.bPassOut = true;
		CommitNetState();
	}
}

void APassengerCharacter::OnUseStopped(APlayerController* User, bool bCompleted)
{
	// ServerFinishUse calls OnUseStopped(true) BEFORE OnUseCompleted: a completed hold keeps its lock until
	// OnUseCompleted has read it (it erases it there), or Completed would re-read the live action
	if (!bCompleted)
	{
		const TWeakObjectPtr<const APlayerController> Key(User);
		LockedUseActions.Remove(Key);
		LockedCalmSeconds.Remove(Key);
		// Stage 8: the punch stopped short: the pass goes away (unless another crew member is still punching)
		bool bOtherPunch = false;
		for (const TPair<TWeakObjectPtr<const APlayerController>, EPassengerUseAction>& Lock : LockedUseActions)
		{
			bOtherPunch |= Lock.Value == EPassengerUseAction::Punch;
		}
		if (HasAuthority() && NetState.bPassOut && !bOtherPunch)
		{
			PutPassAway();
		}
	}
}

void APassengerCharacter::PutPassAway()
{
	GetWorldTimerManager().ClearTimer(PassAwayTimer);
	if (NetState.bPassOut)
	{
		NetState.bPassOut = false;
		CommitNetState();
	}
}

void APassengerCharacter::UpdatePassProp()
{
	// Every machine: the pass in hand while it is out (punched once verified); hidden with the passenger or the case
	if (!PassProp)
	{
		return;
	}
	// Stage 9: a buyer shows the cash wad first; the punched pass after it
	const bool bWadFirst = ShownOffer == EStowawayOffer::Bought && GetOfferBeatElapsed() < TTMPassengerCharLocal::PaxBuyWadUntilSeconds;
	const bool bShow = NetState.bPassOut && !NetState.bRemoved && !IsStowawayHidden() && !NetState.CarriedBy && !bWadFirst;
	UStaticMesh* Wanted = bShow ? TTMFlightDeckAssets::LoadMeshIfPresent(NetState.bVerified ? PassPunchedMesh : PassMesh) : nullptr;
	if (Wanted && PassProp->GetStaticMesh() != Wanted)
	{
		PassProp->SetStaticMesh(Wanted);
		USkeletalMeshComponent* BodyMesh = GetMesh();
		const FName Socket = (BodyMesh && BodyMesh->DoesSocketExist(TTMPassengerCharLocal::PaxPassHandSocket))
			? TTMPassengerCharLocal::PaxPassHandSocket : TTMPassengerCharLocal::PaxPassHandBone;
		PassProp->AttachToComponent(BodyMesh, FAttachmentTransformRules::KeepRelativeTransform, Socket);
		PassProp->SetRelativeTransform(FTransform::Identity);
	}
	PassProp->SetVisibility(Wanted != nullptr);
	// Stage 9: the bought pass is held up with the wad's beat, then back in the hand as any punched pass
	const bool bHeldUp = Wanted && ShownOffer == EStowawayOffer::Bought && GetOfferBeatElapsed() < TTMPassengerCharLocal::PaxBuyPassUntilSeconds;
	TTMPassengerCharLocal::PaxPlaceOfferProp(*this, PassProp, bHeldUp, TTMPassengerCharLocal::PaxHoldPassCentreCm);
}

void APassengerCharacter::OnUseCompleted(APlayerController* User)
{
	const TWeakObjectPtr<const APlayerController> Key(User);
	const EPassengerUseAction* Locked = LockedUseActions.Find(Key);
	const EPassengerUseAction Action = Locked ? *Locked : GetUseActionFor(User);

	// The passenger must still be able to take the action the hold started with (not carried, thrown or led off, the
	// want not gone, the cup still in hand)
	const bool bStillValid = Locked ? CanContinueUse(User) : Action != EPassengerUseAction::None;
	LockedUseActions.Remove(Key);
	LockedCalmSeconds.Remove(Key);

	if (!HasAuthority() || !bStillValid)
	{
		if (HasAuthority() && Action == EPassengerUseAction::Punch)
		{
			PutPassAway();
		}
		if (HasAuthority())
		{
			UE_LOG(LogPassengers, Log, TEXT("%s: use by %s completed but refused (no longer possible)."), *NetState.DisplayName,
				*GetNameSafe(User ? User->PlayerState : nullptr));
		}
		return;
	}
	if (Action == EPassengerUseAction::Serve)
	{
		ServeDrink(User);
	}
	else if (Action == EPassengerUseAction::Calm)
	{
		Calm(User);
	}
	else if (Action == EPassengerUseAction::Recall)
	{
		ShoreRecall(User);
	}
	else if (Action == EPassengerUseAction::Reassure)
	{
		Reassure(User);
	}
	else if (Action == EPassengerUseAction::Punch)
	{
		if (UTicketCheckComponent* TicketCheck = UTicketCheckComponent::Get(this))
		{
			TicketCheck->PunchTicket(this, User);
		}
		// The punched pass stays out for the card's time, then goes back in the pocket
		GetWorldTimerManager().SetTimer(PassAwayTimer, this, &APassengerCharacter::PutPassAway, FMath::Max(0.1f, Tuning.PassCloseUpSeconds), false);
	}
	else if (Action == EPassengerUseAction::OfferTicket)
	{
		// Stage 9: the thinking beat, then the manifest's hidden roll
		if (UPassengerManifestComponent* Manifest = UPassengerManifestComponent::Get(this))
		{
			Manifest->ServerStartTicketOffer(this, User);
		}
	}
}

FString APassengerCharacter::DescribeGoal() const
{
	switch (Goal)
	{
	case EPassengerGoal::Wait:			return bReleased ? TEXT("waiting") : TEXT("in the gate queue");
	case EPassengerGoal::ToDawdle:		return FString::Printf(TEXT("wandering to %s"), DawdlePoint.IsValid() ? *DawdlePoint->Label : TEXT("a dawdle point"));
	case EPassengerGoal::Dawdling:		return FString::Printf(TEXT("dawdling at %s"), DawdlePoint.IsValid() ? *DawdlePoint->Label : TEXT("a dawdle point"));
	case EPassengerGoal::ToSeat:		return FString::Printf(TEXT("walking to seat %s%s%s"), *NetState.AssignedSeat.ToString(),
											bHurry ? TEXT(" (hurrying)") : TEXT(""), bWantsWrongSeat ? TEXT(" (will take a wrong seat)") : TEXT(""));
	case EPassengerGoal::Follow:		return FString::Printf(TEXT("led by %s"), *GetNameSafe(NetState.LedBy));
	case EPassengerGoal::Carried:		return FString::Printf(TEXT("carried by %s"), *GetNameSafe(NetState.CarriedBy));
	case EPassengerGoal::Seated:		return TEXT("seated");
	case EPassengerGoal::StandStill:	return NetState.bComplaining ? TEXT("standing, complaining") : TEXT("standing");
	case EPassengerGoal::StepAside:		return TEXT("stepping aside");
	case EPassengerGoal::ToCockpit:		return TEXT("marching to the cockpit (Furious)");
	case EPassengerGoal::BlockCockpit:	return TEXT("blocking the cockpit doorway (Furious)");
	case EPassengerGoal::Stretching:	return FString::Printf(TEXT("stretching in the aisle (%.0f s left)"),
											FMath::Max(0.0, GoalUntil - (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0)));
	case EPassengerGoal::ToAttraction:	return FString::Printf(TEXT("walking to the %s%s"), AttractionPoint.IsValid()
											? *APassengerAttractionPoint::GetTypeName(AttractionPoint->Type) : TEXT("berth"), bHatTrip ? TEXT(" (for their hat)") : TEXT(""));
	case EPassengerGoal::AtAttraction:	return FString::Printf(TEXT("at the %s"), AttractionPoint.IsValid()
											? *APassengerAttractionPoint::GetTypeName(AttractionPoint->Type) : TEXT("berth"));
	case EPassengerGoal::WaitAtDoor:	return FString::Printf(TEXT("waiting at a shut door (%s)"), bDoorWaitGoingOut ? TEXT("going out") : TEXT("coming back"));
	case EPassengerGoal::Asleep:		return TEXT("asleep");
	case EPassengerGoal::StowawayHidden:	return FString::Printf(TEXT("hiding in the %s"), NetState.StowawaySpot == EStowawaySpot::Rack ? TEXT("luggage rack") : TEXT("toilet"));
	case EPassengerGoal::Bolt:			return FString::Printf(TEXT("bolting (%.0f s left)"), FMath::Max(0.0, GoalUntil - (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0)));
	case EPassengerGoal::Tired:			return FString::Printf(TEXT("tired, panting (%.0f s left)"), FMath::Max(0.0, GoalUntil - (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0)));
	case EPassengerGoal::Sulk:			return FString::Printf(TEXT("sulking, arms folded (%.0f s left)"), FMath::Max(0.0, GoalUntil - (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0)));
	case EPassengerGoal::ToCrate:		return FString::Printf(TEXT("walking to his crate %s"), *NetState.FreightId.ToString());
	case EPassengerGoal::AtCrate:		return FString::Printf(TEXT("by his crate %s, wringing his hands (worry %.0f of %.0f)"), *NetState.FreightId.ToString(),
											FreightWorryTaken, Tuning.FreightWorryCapPerTrip);
	default:							return TEXT("?");
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Stage 13: shore leave (server; UShoreLeaveComponent sends them out and rolls the round-up)

bool APassengerCharacter::IsShoreLeaveRunning() const
{
	const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	return Shore && Shore->IsActive();
}

bool APassengerCharacter::HasHornSounded() const
{
	const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
	return Shore && Shore->IsActive() && Shore->HasHornSounded();
}

bool APassengerCharacter::CanStartShoreOuting() const
{
	if (!HasAuthority() || NetState.bRemoved || NetState.Status == EPassengerStatus::LeftBehind || NetState.LedBy || NetState.CarriedBy
		|| NetState.Reaction != EPassengerReaction::None || IsBelted() || bShoreHeadingHome || bHatTrip || (GetAttachParentActor() && !NetState.Seat))
	{
		return false;
	}
	switch (Goal)
	{
	case EPassengerGoal::Seated:
	case EPassengerGoal::StandStill:
	case EPassengerGoal::Stretching:
	case EPassengerGoal::ToSeat:
	case EPassengerGoal::Wait:
		break;
	default:
		return false;
	}
	// Only from inside the ship (anyone outside is already ashore)
	return IsInsideShip();
}

void APassengerCharacter::SetAttraction(APassengerAttractionPoint* Point)
{
	AttractionPoint = Point;
	if (Point)
	{
		LastAttractionPoint = Point;
		const FVector2D Spread = TTMPassengerCharLocal::PaxAttractionIsSeat(Point) ? FVector2D::ZeroVector
			: FMath::RandPointInCircle(FMath::Max(0.0f, Point->RadiusCm));
		AttractionSpot = Point->GetActorLocation() + FVector(Spread.X, Spread.Y, 0.0f);
		NetState.AttractionType = Point->Type;
		return;
	}
	NetState.AttractionType = EPassengerAttractionType::None;

	// No attraction points in the level: a spot on the berth, 3.5 m out of the rear door
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
	{
		FVector Centre;
		FVector Outward;
		Airlock->GetHatchPlane(Centre, Outward);
		const FVector2D Spread = FMath::RandPointInCircle(120.0f);
		AttractionSpot = Centre + Outward.GetSafeNormal2D() * 350.0f + FVector(Spread.X, Spread.Y, 0.0f);
		AttractionSpot.Z = GetActorLocation().Z;
	}
	else
	{
		AttractionSpot = GetActorLocation();
	}
}

void APassengerCharacter::ShoreGoTo(APassengerAttractionPoint* Point, const TCHAR* Line)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	if (NetState.Seat)
	{
		StandUp(false);
	}
	LeaveCockpit();
	EnsureCanMove();
	NetState.bStretching = false;
	NetState.bComplaining = false;
	SetAttraction(Point);
	Goal = EPassengerGoal::ToAttraction;
	NextRepathTime = 0.0;
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	NextDoorCheckTime = 0.0;
	bHurry = false;
	SetWalkSpeed(Tuning.WalkSpeedCmS);
	if (Line && *Line)
	{
		Say(Line);
	}
	CommitNetState();
}

void APassengerCharacter::ShoreHeadHome(const TCHAR* Line)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	bShoreHeadingHome = true;
	AttractionPoint = nullptr;
	NetState.AttractionType = EPassengerAttractionType::None;
	if (NetState.bAsleep)
	{
		NetState.bAsleep = false;
	}
	if (Line && *Line)
	{
		Say(Line);
	}
	// Someone has them, or already seated: the flag does the rest when they are let go
	if (NetState.LedBy || NetState.CarriedBy || NetState.Seat || NetState.Reaction != EPassengerReaction::None)
	{
		CommitNetState();
		return;
	}
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	EnsureCanMove();
	Goal = EPassengerGoal::ToSeat;
	NetState.bComplaining = false;
	NextRepathTime = 0.0;
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	SeatStraightSteps = 0;
	NextDoorCheckTime = 0.0;
	SetWalkSpeed(Tuning.WalkSpeedCmS);
	CommitNetState();
}

void APassengerCharacter::ShoreRecalledInside()
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	const bool bWasGoingOut = Goal == EPassengerGoal::ToAttraction || (Goal == EPassengerGoal::WaitAtDoor && bDoorWaitGoingOut)
		|| (Goal == EPassengerGoal::StepAside && GoalBeforeStep == EPassengerGoal::ToAttraction);
	if (Goal == EPassengerGoal::StepAside)
	{
		GoalBeforeStep = EPassengerGoal::ToSeat;
	}
	ShoreHeadHome(bWasGoingOut ? TEXT("Already? I only just got off!") : nullptr);
}

void APassengerCharacter::ShoreApplyRoundUp(EPassengerRoundUp Behaviour, APassengerAttractionPoint* Target)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	NetState.RoundUpBehaviour = Behaviour;

	// Already in someone's hands: led or carried home anyway (a let-go inside walks home, outside goes back to Target)
	if (NetState.LedBy || NetState.CarriedBy)
	{
		bShoreHandled = true;
		if (Target)
		{
			SetAttraction(Target);
		}
		if (Behaviour == EPassengerRoundUp::ComesBack)
		{
			bShoreHeadingHome = true;
		}
		CommitNetState();
		return;
	}

	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	NextRepathTime = 0.0;
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	const bool bAlreadyThere = Target && AttractionPoint.Get() == Target && Goal == EPassengerGoal::AtAttraction;
	if (Target && !bAlreadyThere)
	{
		SetAttraction(Target);
	}
	const bool bReaction = NetState.Reaction != EPassengerReaction::None;

	switch (Behaviour)
	{
	case EPassengerRoundUp::ComesBack:
		ShoreHeadHome(TEXT("Coming, coming!"));
		return;

	case EPassengerRoundUp::Engrossed:
		Say(TEXT("Just one more look..."));
		break;

	case EPassengerRoundUp::Stubborn:
		Say(TEXT("Five more minutes!"), EPassengerSpeechTone::Grumble);
		break;

	case EPassengerRoundUp::Asleep:
		if (!Target && !bReaction)
		{
			FallAsleepHere();
			return;
		}
		Say(TEXT("*yawn*"));
		break;

	case EPassengerRoundUp::Lost:
		Say(TEXT("Ooh, what's through here?"));
		break;

	default:
		break;
	}

	if (!bReaction)
	{
		if (bAlreadyThere)
		{
			if (Behaviour == EPassengerRoundUp::Asleep)
			{
				FallAsleepHere();
				return;
			}
		}
		else
		{
			Goal = AttractionPoint.IsValid() ? EPassengerGoal::ToAttraction : EPassengerGoal::StandStill;
		}
	}
	CommitNetState();
}

void APassengerCharacter::ShoreRecall(APlayerController* By)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	bShoreHandled = true;
	NetState.RoundUpBehaviour = EPassengerRoundUp::ComesBack;
	UE_LOG(LogPassengers, Log, TEXT("%s: recalled from the %s by %s."), *NetState.DisplayName,
		AttractionPoint.IsValid() ? *APassengerAttractionPoint::GetTypeName(AttractionPoint->Type) : TEXT("lounge"),
		*GetNameSafe(By ? By->PlayerState : nullptr));
	ShoreHeadHome(TEXT("Oh! Is it that time already?"));
}

void APassengerCharacter::NoteShoreHandled()
{
	if (!HasAuthority() || !IsShoreLeaveRunning())
	{
		return;
	}
	if (!HasHornSounded())
	{
		return;
	}
	bShoreHandled = true;
	if (bHatPending || bHatTrip)
	{
		// The crew caught them going back for the hat: they give up on it
		bHatPending = false;
		bHatTrip = false;
		bShoreHeadingHome = true;
	}
}

void APassengerCharacter::StartHatTrip()
{
	bHatPending = false;
	APassengerAttractionPoint* Point = LastAttractionPoint.Get();
	if (!Point || !IsShoreLeaveRunning() || NetState.LedBy || NetState.CarriedBy || NetState.bRemoved)
	{
		return;
	}
	bHatTrip = true;
	bShoreHeadingHome = false;
	UE_LOG(LogPassengers, Log, TEXT("%s goes back out for their hat (%s)."), *NetState.DisplayName, *Point->GetName());
	ShoreGoTo(Point, *FString::Printf(TEXT("I left my hat at the %s!"), *APassengerAttractionPoint::GetTypeName(Point->Type)));
}

void APassengerCharacter::FallAsleepHere()
{
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	Goal = EPassengerGoal::Asleep;
	NetState.bAsleep = true;
	NetState.bComplaining = false;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	NextSnoreTime = Now + FMath::Max(1.0f, Tuning.SnoreSeconds);
	if (AttractionPoint.IsValid())
	{
		SetActorRotation(FRotator(0.0f, AttractionPoint->GetActorRotation().Yaw, 0.0f));
	}
	UE_LOG(LogPassengers, Log, TEXT("%s falls asleep%s."), *NetState.DisplayName,
		AttractionPoint.IsValid() ? *FString::Printf(TEXT(" on the %s"), *APassengerAttractionPoint::GetTypeName(AttractionPoint->Type)) : TEXT(""));
	Say(TEXT("Zzz..."), EPassengerSpeechTone::Snore);
	CommitNetState();
}

void APassengerCharacter::WakeUp(const TCHAR* Line)
{
	if (!NetState.bAsleep)
	{
		return;
	}
	NetState.bAsleep = false;
	UE_LOG(LogPassengers, Log, TEXT("%s wakes up."), *NetState.DisplayName);
	if (Line && *Line)
	{
		Say(Line, EPassengerSpeechTone::Grumble);
	}
	CommitNetState();
}

bool APassengerCharacter::ResumeShoreGoal(bool bComplain)
{
	if (!IsShoreLeaveRunning())
	{
		return false;
	}
	const bool bHorn = HasHornSounded();
	NextRepathTime = 0.0;
	NextDoorCheckTime = 0.0;

	if (IsInsideShip())
	{
		// Put down or let go inside the ship: a sleeper wakes; after the horn everyone walks to their seat by themselves
		WakeUp(TEXT("Put me down!"));
		if (bHorn || bShoreHeadingHome)
		{
			bShoreHeadingHome = true;
			bHatTrip = bHatTrip && !bShoreHandled;
			if (bHatTrip)
			{
				Goal = EPassengerGoal::ToAttraction;
				return true;
			}
			AttractionPoint = nullptr;
			NetState.AttractionType = EPassengerAttractionType::None;
			Goal = EPassengerGoal::ToSeat;
			NetState.bComplaining = false;
			SeatStraightSteps = 0;
			return true;
		}
		// Before the horn: stand about; the shore leave sends them out again
		Goal = EPassengerGoal::StandStill;
		NetState.bComplaining = bComplain;
		return true;
	}

	// Outside the ship
	if (bShoreHeadingHome && !bHatTrip)
	{
		Goal = EPassengerGoal::ToSeat;
		NetState.bComplaining = false;
		SeatStraightSteps = 0;
		return true;
	}
	if (!bHorn && !AttractionPoint.IsValid())
	{
		// Before the horn with nowhere picked (put down on the berth): pick one
		const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
		SetAttraction(Shore ? Shore->PickAttraction(this, nullptr) : nullptr);
	}
	if (bHorn && NetState.RoundUpBehaviour == EPassengerRoundUp::Asleep)
	{
		// Put down outside (or back on their feet after a fall): asleep again where they are; the crew has to carry them in
		FallAsleepHere();
		return true;
	}
	Goal = (AttractionPoint.IsValid() || !bHorn) ? EPassengerGoal::ToAttraction : EPassengerGoal::StandStill;
	NetState.bComplaining = bComplain && bHorn;
	return true;
}

void APassengerCharacter::RefreshShoreState()
{
	EPassengerShoreState NewState = EPassengerShoreState::Aboard;
	if (IsShoreLeaveRunning() && !NetState.bRemoved)
	{
		const bool bInside = IsInsideShip();
		const bool bGoingOut = Goal == EPassengerGoal::ToAttraction || (Goal == EPassengerGoal::WaitAtDoor && bDoorWaitGoingOut);
		if (bInside)
		{
			NewState = bGoingOut ? EPassengerShoreState::WalkingOut : EPassengerShoreState::Aboard;
		}
		else if (NetState.CarriedBy || NetState.LedBy)
		{
			// In the crew's hands outside (a carried sleeper too): on the way back after the horn, else just ashore
			NewState = HasHornSounded() ? EPassengerShoreState::WalkingBack : EPassengerShoreState::Ashore;
		}
		else if (Goal == EPassengerGoal::AtAttraction || Goal == EPassengerGoal::Asleep)
		{
			NewState = EPassengerShoreState::AtAttraction;
		}
		else if (bShoreHeadingHome && !bHatTrip)
		{
			NewState = EPassengerShoreState::WalkingBack;
		}
		else
		{
			NewState = EPassengerShoreState::Ashore;
		}
	}
	if (NewState != NetState.ShoreState)
	{
		NetState.ShoreState = NewState;
		CommitNetState();
	}
}

bool APassengerCharacter::GetShoreWalkTarget(EPassengerGoal ForGoal, FVector& OutTarget) const
{
	if (ForGoal == EPassengerGoal::ToAttraction)
	{
		OutTarget = AttractionSpot;
		return true;
	}
	if (ForGoal == EPassengerGoal::ToCrate)
	{
		// Stage 14c: a spot beside his crate on his side of it
		const AActor* Crate = FindFreightCrate();
		if (!Crate)
		{
			return false;
		}
		// Stage 14c retest: the spot toward him can be behind the bulkhead (C-03 parked by the inner door). Try spots all
		// round the crate, nearest to him first, and keep the first on the NavMesh, inside the hold, with a clear line
		// to the crate. None: no spot (ThinkToCrate gives up).
		using namespace TTMPaxFreightLocal;
		const UWorld* World = GetWorld();
		const UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		FVector CrateLocation = Crate->GetActorLocation();
		FQuat BoxRotation = FQuat::Identity;
		FVector BoxExtent(FreightNominalHalfCm);
		if (FreightBox(Crate, CrateLocation, BoxRotation, BoxExtent))
		{
			CrateLocation.Z = Crate->GetActorLocation().Z;
		}
		const FVector MyLocation = GetActorLocation();
		FVector Toward = (MyLocation - CrateLocation).GetSafeNormal2D();
		if (Toward.IsNearlyZero())
		{
			Toward = -TTMShipMotionBridge::GetShipAftDirection(this).GetSafeNormal2D();
		}
		float Reaches[FreightSpotAngles];
		float MinReach = TNumericLimits<float>::Max();
		for (int32 Step = 0; Step < FreightSpotAngles; ++Step)
		{
			const FVector Dir = Toward.RotateAngleAxis(360.0f * Step / FreightSpotAngles, FVector::UpVector);
			Reaches[Step] = FreightBoxReach(BoxRotation, BoxExtent, Dir);
			MinReach = FMath::Min(MinReach, Reaches[Step]);
		}
		// First ring before the fallback ring, a side before an end, then nearest to him. Each spot sits exactly its
		// ring's margin out from the nearest face of the rotated box (not along the ray from the centre, which puts a
		// slanted direction's spot closer to the side than the margin)
		TArray<TPair<float, FVector>> Scored;
		for (int32 Ring = 0; Ring < static_cast<int32>(UE_ARRAY_COUNT(FreightSpotMargins)); ++Ring)
		{
			const float Margin = FreightSpotMargins[Ring];
			for (int32 Step = 0; Step < FreightSpotAngles; ++Step)
			{
				const FVector Dir = Toward.RotateAngleAxis(360.0f * Step / FreightSpotAngles, FVector::UpVector);
				const FVector Rough = CrateLocation + Dir * (Reaches[Step] + Margin);
				const FVector Face = FreightClosestPoint(Crate, Rough);
				FVector Out = FVector(Rough.X - Face.X, Rough.Y - Face.Y, 0.0f).GetSafeNormal();
				if (Out.IsNearlyZero())
				{
					Out = Dir;
				}
				const FVector Point = FVector(Face.X, Face.Y, CrateLocation.Z) + Out * Margin;
				const bool bSide = Reaches[Step] <= MinReach * FreightSideReachRatio;
				Scored.Emplace(FVector::Dist2D(Point, MyLocation) + (bSide ? 0.0f : FreightEndSpotFallback) + Ring * FreightOuterRingFallback, Point);
			}
		}
		Scored.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key < B.Key; });
		for (const TPair<float, FVector>& ScoredSpot : Scored)
		{
			const FVector& Candidate = ScoredSpot.Value;
			FNavLocation OnMesh;
			if (Nav && !Nav->ProjectPointToNavigation(Candidate + FVector(0.0f, 0.0f, 50.0f), OnMesh, FVector(30.0f, 30.0f, 150.0f)))
			{
				continue;
			}
			// The spot itself, not the NavMesh point near it (up to 30 cm off, out of the band): the walk does the last
			// bit straight
			const FVector Spot(Candidate.X, Candidate.Y, Nav ? OnMesh.Location.Z : MyLocation.Z);
			const FVector Eye = Spot + FVector(0.0f, 0.0f, 60.0f);
			if (!FreightIsInHold(World, Eye) || !FreightHasClearLine(World, Eye, Crate, this))
			{
				continue;
			}
			OutTarget = FVector(Spot.X, Spot.Y, MyLocation.Z);
			return true;
		}
		return false;
	}
	if (ForGoal == EPassengerGoal::ToSeat && (IsShoreLeaveRunning() || NetState.bFretting))
	{
		if (const APassengerSeat* Seat = APassengerSeat::FindById(this, NetState.AssignedSeat))
		{
			OutTarget = Seat->GetStandLocation();
			return true;
		}
	}
	return false;
}

bool APassengerCharacter::ThinkShoreDoors(double Now)
{
	using namespace TTMPassengerCharLocal;

	APassengerAIController* AI = GetPassengerController();
	if (Now < DoorYieldUntil)
	{
		return true;
	}
	if (DoorYieldUntil > 0.0)
	{
		// Done letting someone through: walk on
		DoorYieldUntil = 0.0;
		NextRepathTime = 0.0;
		ProgressAnchorTime = -1.0;
	}
	if (Now < NextDoorCheckTime)
	{
		return false;
	}
	NextDoorCheckTime = Now + PaxDoorCheckSeconds;

	FVector Target;
	if (!GetShoreWalkTarget(Goal, Target))
	{
		return false;
	}
	const FVector Location = GetActorLocation();

	// A shut door on the way: walk up to it and knock
	FVector WaitSpot;
	bool bGoingOut = true;
	if (UShoreLeaveComponent::FindShutDoorOnRoute(this, Location, Target, WaitSpot, bGoingOut))
	{
		GoalBeforeDoor = Goal;
		DoorWaitSpot = WaitSpot;
		bDoorWaitGoingOut = bGoingOut;
		bAtDoorWaitSpot = false;
		DoorWaitPenaltySince = -1.0;
		NextKnockTime = 0.0;
		Goal = EPassengerGoal::WaitAtDoor;
		NextRepathTime = 0.0;
		ProgressAnchorTime = -1.0;
		if (AI)
		{
			AI->StopWalking();
		}
		UE_LOG(LogPassengers, Log, TEXT("%s: the %s door is shut; waiting at it."), *NetState.DisplayName, bGoingOut ? TEXT("way-out") : TEXT("way-in"));
		CommitNetState();
		return true;
	}

	// Single file through the doorways: someone already in the doorway ahead goes first
	FVector Inner;
	FVector Rear;
	if (!AI || !AI->IsWalking() || !UShoreLeaveComponent::GetDoorwayCentres(this, Inner, Rear))
	{
		return false;
	}
	const FVector Heading = (AI->GetImmediateMoveDestination() - Location).GetSafeNormal2D();
	for (const FVector& Doorway : { Inner, Rear })
	{
		const float MyDist = FVector::Dist2D(Location, Doorway);
		if (MyDist <= PaxDoorwayBusyCm || MyDist > PaxDoorwayApproachCm || FMath::Abs(Location.Z - Doorway.Z) > 200.0f
			|| FVector::DotProduct((Doorway - Location).GetSafeNormal2D(), Heading) < 0.3f)
		{
			continue;
		}
		for (TActorIterator<APassengerCharacter> It(GetWorld()); It; ++It)
		{
			const APassengerCharacter* Other = *It;
			if (Other == this || Other->NetState.bRemoved || Other->IsIdleStanding() || Other->NetState.Seat || Other->NetState.CarriedBy
				|| FVector::Dist2D(Other->GetActorLocation(), Doorway) > PaxDoorwayBusyCm)
			{
				continue;
			}
			DoorYieldUntil = Now + PaxDoorYieldSeconds;
			AI->StopWalking();
			UE_LOG(LogPassengers, Verbose, TEXT("%s waits for %s in the doorway."), *NetState.DisplayName, *Other->NetState.DisplayName);
			return true;
		}
	}
	return false;
}

void APassengerCharacter::ThinkToAttraction(double Now)
{
	using namespace TTMPassengerCharLocal;

	if (ThinkShoreDoors(Now))
	{
		return;
	}
	APassengerAIController* AI = GetPassengerController();
	const float Dist = FVector::Dist2D(GetActorLocation(), AttractionSpot);
	const bool bWalkEnded = AI && !AI->IsWalking() && Now >= NextRepathTime;
	const float ArriveCm = PaxAttractionIsSeat(AttractionPoint.Get()) ? PaxAttractionSeatArriveCm : PaxAttractionArriveCm;

	// The NavMesh walk ended short (the spot inside a prop's carve, e.g. 1 m in front of an egg chair): the last bit
	// straight when nothing blocks the capsule on the way; blocked (a crowd, the prop itself) still counts as there
	if (bWalkEnded && NextRepathTime > 0.0 && Dist > ArriveCm && Dist <= PaxAttractionEndedCm
		&& PaxAttractionStepClear(this, AttractionSpot))
	{
		AI->StepTo(FVector(AttractionSpot.X, AttractionSpot.Y, GetActorLocation().Z), ArriveCm * 0.5f, /*bStopOnOverlap*/ false);
		NextRepathTime = Now + PaxRepathSeconds;
		return;
	}
	if (Dist <= ArriveCm || (bWalkEnded && NextRepathTime > 0.0 && Dist <= PaxAttractionEndedCm))
	{
		if (AI)
		{
			AI->StopWalking();
		}
		Goal = EPassengerGoal::AtAttraction;
		NetState.bComplaining = false;
		if (APassengerAttractionPoint* Point = AttractionPoint.Get())
		{
			SetActorRotation(FRotator(0.0f, Point->GetActorRotation().Yaw, 0.0f));
		}

		if (bWaitingAtFreightPad && !HasHornSounded())
		{
			// Stage 14c: by the pad until his crate is signed for (ThinkAtAttraction sends him on)
			GoalUntil = TNumericLimits<double>::Max();
			CommitNetState();
			return;
		}
		if (bHatTrip)
		{
			// Back for the hat: found it, home again (the roll was once per run)
			bHatTrip = false;
			UE_LOG(LogPassengers, Log, TEXT("%s found their hat."), *NetState.DisplayName);
			ShoreHeadHome(TEXT("Found it!"));
			return;
		}
		if (!HasHornSounded())
		{
			++AttractionsVisited;
			GoalUntil = Now + FMath::FRandRange(Tuning.AttractionStayMinSeconds, FMath::Max(Tuning.AttractionStayMinSeconds, Tuning.AttractionStayMaxSeconds));
			UE_LOG(LogPassengers, Log, TEXT("%s is at the %s (%.0f s)."), *NetState.DisplayName,
				AttractionPoint.IsValid() ? *APassengerAttractionPoint::GetTypeName(AttractionPoint->Type) : TEXT("berth"), GoalUntil - Now);
		}
		else if (NetState.RoundUpBehaviour == EPassengerRoundUp::Asleep)
		{
			FallAsleepHere();
			return;
		}
		CommitNetState();
		return;
	}
	if (bWalkEnded && AI)
	{
		AI->WalkTo(AttractionSpot, ArriveCm * 0.5f);
		NextRepathTime = Now + PaxRepathSeconds;
	}
}

void APassengerCharacter::ThinkAtAttraction(double Now)
{
	using namespace TTMPassengerCharLocal;

	// Pushed off the spot (a nudge, a crate, a crowd): back to it
	if (FVector::Dist2D(GetActorLocation(), AttractionSpot) > PaxAttractionDriftCm)
	{
		Goal = EPassengerGoal::ToAttraction;
		NextRepathTime = 0.0;
		ProgressAnchorTime = -1.0;
		CommitNetState();
		return;
	}
	// Stage 14c: waiting by the DELIVERIES pad; signed for (or the horn): on to the lounge like the others
	if (bWaitingAtFreightPad)
	{
		if (HasHornSounded())
		{
			bWaitingAtFreightPad = false;
		}
		else if (!IsWaitingForFreightSignature())
		{
			// Signed for: a moment for his verdict ("Splendid!" or Furious), then the lounge
			if (GoalUntil == TNumericLimits<double>::Max())
			{
				GoalUntil = Now + TTMPassengerCharLocal::PaxFreightVerdictSeconds;
				return;
			}
			if (Now < GoalUntil)
			{
				return;
			}
			bWaitingAtFreightPad = false;
			const UShoreLeaveComponent* PadShore = UShoreLeaveComponent::Get(this);
			ShoreGoTo(PadShore ? PadShore->PickAttraction(this, nullptr) : nullptr, TEXT("Now, the lounge."));
			return;
		}
		else
		{
			return;
		}
	}

	if (HasHornSounded() || Now < GoalUntil)
	{
		return;
	}

	// Free time: had enough of this one; maybe one more attraction, else stay here until the horn
	if (!bSecondAttractionDecided && AttractionsVisited < 2)
	{
		bSecondAttractionDecided = true;
		const UShoreLeaveComponent* Shore = UShoreLeaveComponent::Get(this);
		APassengerAttractionPoint* Next = (Shore && FMath::FRand() < Tuning.SecondAttractionChance) ? Shore->PickAttraction(this, AttractionPoint.Get()) : nullptr;
		if (Next)
		{
			UE_LOG(LogPassengers, Log, TEXT("%s moves on to the %s."), *NetState.DisplayName, *APassengerAttractionPoint::GetTypeName(Next->Type));
			ShoreGoTo(Next, nullptr);
			return;
		}
	}
	GoalUntil = TNumericLimits<double>::Max();
}

void APassengerCharacter::ThinkWaitAtDoor(double Now)
{
	using namespace TTMPassengerCharLocal;

	APassengerAIController* AI = GetPassengerController();
	const FVector Location = GetActorLocation();

	// The door opened: on their way again
	FVector Target;
	FVector Spot;
	bool bGoingOut = true;
	if (!GetShoreWalkTarget(GoalBeforeDoor, Target) || !UShoreLeaveComponent::FindShutDoorOnRoute(this, Location, Target, Spot, bGoingOut))
	{
		if (AI)
		{
			AI->StopWalking();
		}
		Goal = GoalBeforeDoor == EPassengerGoal::WaitAtDoor ? EPassengerGoal::StandStill : GoalBeforeDoor;
		NextRepathTime = 0.0;
		ProgressAnchorTime = -1.0;
		SeatStraightSteps = 0;
		NextDoorCheckTime = Now + PaxDoorCheckSeconds;
		UE_LOG(LogPassengers, Log, TEXT("%s: the door is open; carrying on."), *NetState.DisplayName);
		CommitNetState();
		return;
	}

	if (!bAtDoorWaitSpot)
	{
		const bool bWalkEnded = AI && !AI->IsWalking() && Now >= NextRepathTime;
		if (FVector::Dist2D(Location, DoorWaitSpot) <= 60.0f || (bWalkEnded && NextRepathTime > 0.0))
		{
			if (AI)
			{
				AI->StopWalking();
			}
			bAtDoorWaitSpot = true;
			DoorWaitPenaltySince = Now;
			NextKnockTime = Now;
			const FVector ToDoor = (Spot - Location).GetSafeNormal2D();
			FVector Inner;
			FVector Rear;
			if (UShoreLeaveComponent::GetDoorwayCentres(this, Inner, Rear))
			{
				const FVector Door = FVector::Dist2D(Location, Inner) < FVector::Dist2D(Location, Rear) ? Inner : Rear;
				SetActorRotation(FRotator(0.0f, (Door - Location).Rotation().Yaw, 0.0f));
			}
			else if (!ToDoor.IsNearlyZero())
			{
				SetActorRotation(FRotator(0.0f, ToDoor.Rotation().Yaw, 0.0f));
			}
		}
		else if (bWalkEnded && AI)
		{
			AI->WalkTo(DoorWaitSpot, 25.0f);
			NextRepathTime = Now + PaxRepathSeconds;
			return;
		}
		else
		{
			return;
		}
	}

	// The cockpit door's knock rule: a line and a knock every DoorKnockSeconds; mood drips while they wait
	if (Now >= NextKnockTime)
	{
		NextKnockTime = Now + FMath::Max(0.5f, Tuning.DoorKnockSeconds);
		// Stage 14c: on a trip to his crate, his own lines
		const FString KnockLine = GoalBeforeDoor == EPassengerGoal::ToCrate
			? FString::Printf(TEXT("Hello? I just want to see my %s!"), *TTMPaxFreightLocal::FreightNoun(this, NetState.FreightId))
			: FString(NetState.bFretting ? TEXT("Hello? Let me back to my seat!")
				: bDoorWaitGoingOut ? TEXT("Hello? Is this the way out?") : TEXT("Hello? Let us back in!"));
		Say(KnockLine, EPassengerSpeechTone::Knock);
	}
	const double PenaltyTick = FMath::Max(1.0f, Tuning.ShutDoorWaitTickSeconds);
	if (DoorWaitPenaltySince >= 0.0 && Now - DoorWaitPenaltySince >= PenaltyTick)
	{
		DoorWaitPenaltySince += PenaltyTick;
		AddMood(Tuning.MoodShutDoorWait, TEXT("waiting at a shut door"));
	}
}

void APassengerCharacter::ThinkAsleep(double Now)
{
	// Asleep: nothing to do (snoring is in TickShoreLeave); only the crew carrying them changes it
}

void APassengerCharacter::TickShoreLeave(double Now, float DeltaSeconds, bool bFreeTimeRunning)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}

	// Enjoying an attraction during free time: +MoodShoreLeave per tick, up to the cap (the horn stops it; an early
	// horn costs what they would still have gained)
	if (bFreeTimeRunning && Goal == EPassengerGoal::AtAttraction && !bWaitingAtFreightPad && ShoreMoodGained < Tuning.MoodShoreLeaveCap)
	{
		const float TickSeconds = FMath::Max(1.0f, Tuning.ShoreLeaveMoodTickSeconds);
		ShoreMoodSeconds += DeltaSeconds;
		if (ShoreMoodSeconds >= TickSeconds)
		{
			ShoreMoodSeconds -= TickSeconds;
			const float Gain = FMath::Min(Tuning.MoodShoreLeave, Tuning.MoodShoreLeaveCap - ShoreMoodGained);
			ShoreMoodGained += Gain;
			AddMood(Gain, TEXT("enjoying the lounge"));
		}
	}

	// Snoring on the bench
	if (Goal == EPassengerGoal::Asleep && NetState.bAsleep && !NetState.CarriedBy && Now >= NextSnoreTime)
	{
		NextSnoreTime = Now + FMath::Max(1.0f, Tuning.SnoreSeconds);
		Say(TEXT("Zzz..."), EPassengerSpeechTone::Snore);
	}
}

void APassengerCharacter::ShoreDebugPlaceAt(APassengerAttractionPoint* Point)
{
	if (!HasAuthority() || !Point || NetState.bRemoved || NetState.LedBy || NetState.CarriedBy)
	{
		return;
	}
	SetAttraction(Point);
	DebugPlaceAt(AttractionSpot + FVector(0.0f, 0.0f, GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f));
	bShoreHeadingHome = false;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	AttractionsVisited = FMath::Max(AttractionsVisited, 1);
	Goal = EPassengerGoal::AtAttraction;
	GoalUntil = Now + FMath::FRandRange(Tuning.AttractionStayMinSeconds, FMath::Max(Tuning.AttractionStayMinSeconds, Tuning.AttractionStayMaxSeconds));
	SetActorRotation(FRotator(0.0f, Point->GetActorRotation().Yaw, 0.0f));
	if (HasHornSounded() && NetState.RoundUpBehaviour == EPassengerRoundUp::Asleep)
	{
		FallAsleepHere();
		return;
	}
	CommitNetState();
}

void APassengerCharacter::ShoreFetchedByTug()
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	NetState.bAsleep = false;
	bHatPending = false;
	bHatTrip = false;
	// Arrived home by tug: Furious (the fare is refunded; the results say so)
	AddMoodUncushioned(-Mood, TEXT("left at the depot, fetched by the tug"));
	Say(TEXT("You LEFT me there?!"), EPassengerSpeechTone::Grumble);
	UE_LOG(LogPassengers, Log, TEXT("%s is fetched by the Gopher Recovery Tug (Furious)."), *NetState.DisplayName);
}

bool APassengerCharacter::IsOutsideShip() const
{
	if (HasAuthority())
	{
		const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
		if (Pull && Pull->IsPassengerOutside(this))
		{
			return true;
		}
	}
	const UOutsideStateComponent* Outside = UOutsideStateComponent::Get(this);
	return Outside && Outside->IsOutside();
}

void APassengerCharacter::OutsidePrepareEject()
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	LeaveCockpit();
	DetachFromSeatOrCarrier();
	NetState.bSulking = false;
	NetState.LedBy = nullptr;
	NetState.CarriedBy = nullptr;
	NetState.Reaction = EPassengerReaction::None;
	NetState.bComplaining = false;
	NetState.bAsleep = false;
	LostGripSince = -1.0;
	bWantsWrongSeat = false;
	RefreshBody();
	EnsureCanMove();
	Goal = EPassengerGoal::StandStill;
	ProgressAnchorTime = -1.0;
	CommitNetState();
}

void APassengerCharacter::OutsideEjected()
{
	if (!HasAuthority() || NetState.bRemoved || bOutsideEjectedThisTrip)
	{
		return;
	}
	bOutsideEjectedThisTrip = true;
	OutsidePrepareEject();
	AddMood(Tuning.MoodEjected, TEXT("blown out of the rear door"));
	Say(TEXT("Wheee- wait, WHAT?!"), EPassengerSpeechTone::Grumble);
	UE_LOG(LogPassengers, Log, TEXT("%s is outside the ship (mood %.0f)."), *NetState.DisplayName, Mood);
}

void APassengerCharacter::OutsideWitnessedEjection(float Delta, const TCHAR* Why)
{
	if (!HasAuthority() || NetState.bRemoved || IsOutsideShip())
	{
		return;
	}
	AddMood(Delta, Why);
}

void APassengerCharacter::OutsideRescued()
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	bOutsideEjectedThisTrip = false;
	AddMood(Tuning.MoodRescued, TEXT("pulled back in by the crew"));
	Say(TEXT("My hero! Also, I want a refund."), EPassengerSpeechTone::Happy);
	// Dazed: they stand where they were set down (in flight nobody walks off by themselves; the crew leads them back).
	// Not a knock-down: that would cost them mood and a tumble for being saved. A reaction already running resumes them.
	if (NetState.Reaction == EPassengerReaction::None)
	{
		ResumeOwnGoal(false);
	}
	UE_LOG(LogPassengers, Log, TEXT("%s is back aboard, rescued by the crew (mood %.0f)."), *NetState.DisplayName, Mood);
}

void APassengerCharacter::OutsideTowedBack(const FVector& Location, float FacingYaw)
{
	if (!HasAuthority() || NetState.bRemoved)
	{
		return;
	}
	bOutsideEjectedThisTrip = false;
	PutDownAt(Location, FacingYaw);
	// Towed home: Furious (the fare is refunded; the results say so)
	AddMoodUncushioned(-Mood, TEXT("towed back by the tug"));
	Say(TEXT("Towed. Like LUGGAGE."), EPassengerSpeechTone::Grumble);
	ResumeOwnGoal(false);
	UE_LOG(LogPassengers, Log, TEXT("%s is towed back aboard by the Gopher Recovery Tug (Furious)."), *NetState.DisplayName);
}

void APassengerCharacter::OnStruckByCargo(AActor* Cargo, const FVector& CargoVelocity)
{
	if (!HasAuthority() || NetState.bRemoved || NetState.Seat || NetState.CarriedBy || NetState.LedBy || GetAttachParentActor()
		|| NetState.Reaction != EPassengerReaction::None || NetState.Status == EPassengerStatus::AtGate)
	{
		return;
	}
	// Stage 8: a bolting stowaway shoves through the bags (it ignores them while it runs): the bag it pushed is not a
	// knock-down (retest 4: that knock-down tired it inside its second wind)
	if (NetState.bStowaway && NetState.StowawayState == EStowawayState::Bolting)
	{
		return;
	}
	const float Speed = CargoVelocity.Size();
	if (Speed < Tuning.CrateKnockMinSpeedCmS)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now - LastCargoKnockTime < TTMPassengerCharLocal::PaxCargoKnockCooldownSeconds)
	{
		return;
	}
	LastCargoKnockTime = Now;
	FVector Direction = CargoVelocity.GetSafeNormal2D();
	if (Direction.IsNearlyZero() && Cargo)
	{
		Direction = (GetActorLocation() - Cargo->GetActorLocation()).GetSafeNormal2D();
	}
	UE_LOG(LogPassengers, Log, TEXT("%s is knocked down by %s (%.0f cm/s)."), *NetState.DisplayName, *GetNameSafe(Cargo), Speed);
	React(EPassengerReaction::KnockedDown, Direction * Tuning.KnockdownSlideSpeedCmS);
	Say(TEXT("Ow! Watch the luggage!"), EPassengerSpeechTone::Grumble);
}

void APassengerCharacter::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation,
	FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	// Stage 13 Should, fallback: a crate or bag flying into a standing passenger knocks them down (the server's own
	// collision). physics-netcode's crate hit calls OnStruckByCargo too; both in one contact cannot double-fire: the first
	// knock sets the reaction (refused while it lasts) and the 2 s guard. A crate someone is holding never counts.
	if (!HasAuthority() || !Other || Other == this || !Other->FindComponentByClass<UCargoItemComponent>())
	{
		return;
	}
	const UGrabbableComponent* Grabbable = Other->FindComponentByClass<UGrabbableComponent>();
	if (Grabbable && Grabbable->IsHeld())
	{
		return;
	}
	const FVector Velocity = (OtherComp && OtherComp->IsSimulatingPhysics()) ? OtherComp->GetPhysicsLinearVelocity() : Other->GetVelocity();
	OnStruckByCargo(Other, Velocity);
}

// ---------------------------------------------------------------------------------------------------------------
// Stage 8: the ticket check and the stowaway (Docs/PassengerExtras_Plan.md section 5)

// ---------------------------------------------------------------------------------------------------------------
// Stage 9: the walk-up ticket offer (Docs/PassengerExtras_Plan.md section 6)

bool APassengerCharacter::IsStowawayCaughtForOffer() const
{
	return NetState.bStowaway && !IsStowawayHidden() && !NetState.bRemoved
		&& (NetState.bStowawayCaught || NetState.LedBy || NetState.CarriedBy || NetState.Seat
			|| NetState.StowawayState == EStowawayState::Caught || NetState.StowawayState == EStowawayState::Seated);
}

void APassengerCharacter::StowawayOfferStarted()
{
	if (!HasAuthority() || !NetState.bStowaway)
	{
		return;
	}
	// Caught once is caught: it never bolts again and is never fined at the clamp
	NetState.bStowawayCaught = true;
	NetState.StowawayOffer = EStowawayOffer::Thinking;
	Say(TEXT("A ticket? Hmm, let me see what I've got..."), EPassengerSpeechTone::Neutral);
	CommitNetState();
}

void APassengerCharacter::StowawayOfferRefused()
{
	if (!HasAuthority() || !NetState.bStowaway)
	{
		return;
	}
	NetState.StowawayOffer = EStowawayOffer::Refused;
	Say(TEXT("I'll take my chances."), EPassengerSpeechTone::Grumble);
	CommitNetState();
}

void APassengerCharacter::StowawayOfferLapsed()
{
	if (!HasAuthority() || NetState.StowawayOffer != EStowawayOffer::Thinking)
	{
		return;
	}
	NetState.StowawayOffer = EStowawayOffer::None;
	CommitNetState();
}

void APassengerCharacter::BecomeWalkUpPassenger(float StartMood, APlayerState* SoldBy)
{
	if (!HasAuthority() || !NetState.bStowaway)
	{
		return;
	}
	NetState.bStowaway = false;
	NetState.StowawayState = EStowawayState::None;
	NetState.StowawayOffer = EStowawayOffer::Bought;
	NetState.bSulking = false;
	NetState.bComplaining = false;
	bSulkSpent = false;
	bReleased = true;
	ClearBoltBagIgnores();
	// No slip past for a paying passenger: the crew collision is back on every machine
	NetState.bSlipPastCrew = false;
	SlipPastUntil = 0.0;
	UpdateSlipPastCollision();

	// An ordinary passenger: its mood from now on, the band multiplier on its walk-up fare (plan section 6)
	bStowawayMoodSet = true;
	Mood = FMath::Clamp(StartMood, 0.0f, 100.0f);
	NetState.Mood = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Mood), 0, 100));
	NetState.MoodBand = Tuning.GetMoodBand(Mood);
	// The ticket sold is its ticket: verified by the seller (the punch has nothing to do). The punched pass comes out
	// after the cash wad (every machine's buy beat), is held up until the beat's end, then shows in the hand for the usual
	// close-up time before it goes back in the pocket.
	NetState.bVerified = true;
	NetState.VerifiedBy = SoldBy;
	NetState.bPassOut = true;
	GetWorldTimerManager().SetTimer(PassAwayTimer, this, &APassengerCharacter::PutPassAway, TTMPassengerCharLocal::PaxBuyPassUntilSeconds + FMath::Max(0.1f, Tuning.PassCloseUpSeconds), false);
	// Spacewalk reports and tow fees apply to it now, like any passenger
	if (UOutsideStateComponent* OutsideState = UOutsideStateComponent::Get(this))
	{
		OutsideState->SetStowaway(false);
	}

	if (NetState.Seat)
	{
		// Seated: this is its seat (the manifest buckles it)
		NetState.AssignedSeat = NetState.Seat->GetSeatId();
		Goal = EPassengerGoal::Seated;
	}
	else
	{
		// Its seat: the one the crew sat it in before if free, else the nearest free one; it buckles itself when it sits
		bBuckleOnSit = true;
		const APassengerSeat* OwnSeat = APassengerSeat::FindById(this, NetState.AssignedSeat);
		if (!OwnSeat || !OwnSeat->IsFree())
		{
			if (const APassengerSeat* Free = APassengerSeat::FindFreeSeatNear(this, GetActorLocation(), TTMPassengerCharLocal::PaxStowawayReseatRadiusCm, OwnSeat))
			{
				NetState.AssignedSeat = Free->GetSeatId();
			}
		}
		if (!NetState.LedBy && !NetState.CarriedBy)
		{
			// Standing: it walks to its seat by itself (led: the leader takes it)
			EnsureCanMove();
			Goal = APassengerSeat::FindById(this, NetState.AssignedSeat) ? EPassengerGoal::ToSeat : EPassengerGoal::StandStill;
			NextRepathTime = 0.0;
			SeatStraightSteps = 0;
			SetWalkSpeed(Tuning.WalkSpeedCmS);
		}
	}
	Say(TEXT("Oh, all right. One ticket, please. Window seat?"), EPassengerSpeechTone::Happy);
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s bought a walk-up ticket: a passenger now (mood %.0f, seat %s, %s)."), *NetState.DisplayName, Mood,
		*NetState.AssignedSeat.ToString(), NetState.Seat ? TEXT("seated") : (NetState.LedBy ? TEXT("led") : TEXT("walking to it")));
	CommitNetState();
}

void APassengerCharacter::SetVerified(APlayerState* By)
{
	if (!HasAuthority() || NetState.bVerified || NetState.bStowaway)
	{
		return;
	}
	NetState.bVerified = true;
	NetState.VerifiedBy = By;
	CommitNetState();
}

void APassengerCharacter::InitStowaway(const FPassengerRosterEntry& InLook, const FPassengerRunTuning& InTuning, EStowawaySpot Spot, const FTransform& HideAt)
{
	InitPassenger(InLook, InTuning);
	NetState.bStowaway = true;
	NetState.StowawaySpot = Spot;
	NetState.StowawayState = EStowawayState::Hidden;
	NetState.AssignedSeat = NAME_None;
	Goal = EPassengerGoal::StowawayHidden;
	bReleased = true;
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	// Never a spacewalk report or a rescue bonus (Docs/PassengerExtras_Plan.md section 10); stage 9 clears it on a sale
	if (UOutsideStateComponent* OutsideState = UOutsideStateComponent::Get(this))
	{
		OutsideState->SetStowaway(true);
	}

	// InitPassenger applied the look before this was a stowaway: the coat, collar and shades now (clients get them with
	// their first copy of the state). Then the shape (the rack's case-sized capsule, which hides them with the body), then
	// onto the floor point standing on the capsule's bottom
	ApplyStowawayProps();
	RefreshBody();
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : TTMPassengerCharLocal::PaxStandHalfHeight;
	SetActorLocationAndRotation(HideAt.GetLocation() + FVector(0.0f, 0.0f, HalfHeight), FRotator(0.0f, HideAt.Rotator().Yaw, 0.0f), false, nullptr,
		ETeleportType::TeleportPhysics);
	CommitNetState();
}

void APassengerCharacter::StowawayReveal(const FTransform& At, float RunDelaySeconds, const TCHAR* Line, const FVector& StepOutDir)
{
	if (!HasAuthority() || !IsStowawayHidden() || NetState.bRemoved)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	NetState.StowawayState = EStowawayState::Bolting;
	Goal = EPassengerGoal::Bolt;
	BoltStartTime = Now + FMath::Max(0.0f, RunDelaySeconds);
	GoalUntil = BoltStartTime + Tuning.StowawayFirstBoltSeconds;
	BoltEndTime = GoalUntil;
	ResetBoltPlan(BoltStartTime);
	// Just found, it gets the second wind too: a crew member standing right beside the rack or the toilet door cannot
	// tire it on its first step (retest 3); it has to be caught on the run
	SecondWindUntil = BoltStartTime + Tuning.StowawaySecondWindSeconds;
	// And for that second wind it slips past the crew (round 7, the plan's call "It slips past at the reveal"): no
	// collision with them on any machine, routes may pass them, never boxed in. The tired spell's second wind has none.
	SlipPastUntil = SecondWindUntil;
	NetState.bSlipPastCrew = true;
	// The server's ignore is in place now, before the teleport out and before the step-out's first move (round 8)
	UpdateSlipPastCollision();
	bSlipPastBarked = false;
	SlipBarkNotBefore = Now + TTMPassengerCharLocal::PaxSlipBarkAfterRevealSeconds;
	BoltStepOutDir = StepOutDir.GetSafeNormal2D();

	// Back to full size (RefreshBody reads the state), then out where it was found, landing on the floor
	RefreshBody();
	SetActorLocationAndRotation(At.GetLocation() + FVector(0.0f, 0.0f, TTMPassengerCharLocal::PaxStandHalfHeight), FRotator(0.0f, At.Rotator().Yaw, 0.0f),
		false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Falling);
		UPassengerPhysics::EnsureOnPassengerFloor(this);
	}
	SetWalkSpeed(GetStowawayRunSpeed());
	if (Line)
	{
		Say(Line, EPassengerSpeechTone::Grumble);
	}
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s bolts in %.1f s, for %.0f s."), *NetState.DisplayName, RunDelaySeconds, Tuning.StowawayFirstBoltSeconds);
	CommitNetState();
}

void APassengerCharacter::ResetBoltPlan(double StartTime)
{
	NextFleePlanTime = 0.0;
	LastFleePlanTime = -1000.0;
	bHasFleeTarget = false;
	FleeCommitUntil = 0.0;
	BoltStepOutDir = FVector::ZeroVector;
	LastRunDir = FVector::ZeroVector;
	bDucking = false;
	bBoltRoomKnown = false;
	bFleePlanFailing = false;
	BoltProgressAnchor = GetActorLocation();
	BoltProgressTime = StartTime;
	BoltStallStreak = 0;
	LastBoltStallLocation = FVector(BIG_NUMBER);
	ResetStallLadder();
	RecentStalls.Reset();
	ReversalTimes.Reset();
	ClearBoltBagIgnores();
}

void APassengerCharacter::StowawayDebugTire()
{
	if (HasAuthority() && NetState.bStowaway && NetState.StowawayState == EStowawayState::Bolting)
	{
		StowawayStartTired(TEXT("*pant* *pant*"));
	}
}

void APassengerCharacter::StowawayStartBolt(float Seconds, const TCHAR* Line)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	NetState.StowawayState = EStowawayState::Bolting;
	Goal = EPassengerGoal::Bolt;
	BoltStartTime = Now;
	GoalUntil = Now + Seconds;
	BoltEndTime = GoalUntil;
	// A rebolt after a tired spell never slips past the crew (only the reveal's second wind does)
	SlipPastUntil = 0.0;
	ResetBoltPlan(Now);
	EnsureCanMove();
	SetWalkSpeed(GetStowawayRunSpeed());
	if (Line)
	{
		Say(Line, EPassengerSpeechTone::Grumble);
	}
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s bolts again (%.0f s)."), *NetState.DisplayName, Seconds);
	CommitNetState();
}

void APassengerCharacter::StowawayStartTired(const TCHAR* Line)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (APassengerAIController* AI = GetPassengerController())
	{
		AI->StopWalking();
	}
	ClearBoltBagIgnores();
	NetState.StowawayState = EStowawayState::Tired;
	Goal = EPassengerGoal::Tired;
	GoalUntil = Now + Tuning.StowawayTiredSeconds;
	if (Line)
	{
		Say(Line, EPassengerSpeechTone::Neutral);
	}
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is tired for %.0f s: Grab takes its hand."), *NetState.DisplayName, Tuning.StowawayTiredSeconds);
	CommitNetState();
}

void APassengerCharacter::ResumeStowawayGoal()
{
	if (IsStowawayHidden())
	{
		return;
	}
	EnsureCanMove();
	ProgressAnchorTime = -1.0;
	StuckRepaths = 0;
	if (NetState.Seat)
	{
		Goal = EPassengerGoal::Seated;
		NetState.StowawayState = EStowawayState::Seated;
		CommitNetState();
		return;
	}
	const double ResumeNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!NetState.bStowawayCaught && NetState.StowawayState == EStowawayState::Bolting && !NetState.LedBy && !NetState.CarriedBy
		&& ResumeNow < BoltEndTime)
	{
		// Knocked over mid-run (a bag it shoved, a jolt): back up and running for what is left of the bolt. Only its own
		// bolt timer tires it (retest 4: a bag knock tired it 1 s after the rack reveal, inside its second wind).
		Goal = EPassengerGoal::Bolt;
		GoalUntil = BoltEndTime;
		BoltStartTime = ResumeNow;
		ResetBoltPlan(ResumeNow);
		SetWalkSpeed(GetStowawayRunSpeed());
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is back on its feet and running (%.0f s left)."), *NetState.DisplayName, BoltEndTime - ResumeNow);
		CommitNetState();
		return;
	}
	// Stage 9: a refuser let go in the hold sulks first, arms folded (the window to seal the inner door on it), then
	// walks back to the cabin
	if (NetState.bStowawayCaught && NetState.StowawayOffer == EStowawayOffer::Refused && !bSulkSpent && !NetState.LedBy && !NetState.CarriedBy)
	{
		const AEvaAirlock* SulkAirlock = AEvaAirlock::Get(this);
		if (SulkAirlock && SulkAirlock->ContainsPoint(GetActorLocation()))
		{
			ClearBoltBagIgnores();
			if (APassengerAIController* SulkAI = GetPassengerController())
			{
				SulkAI->StopWalking();
			}
			NetState.StowawayState = EStowawayState::Caught;
			NetState.bSulking = true;
			Goal = EPassengerGoal::Sulk;
			GoalUntil = ResumeNow + FMath::Max(0.0f, Tuning.RefuserSulkSeconds);
			Say(TEXT("Hmph. I'm not moving."), EPassengerSpeechTone::Grumble);
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s (refused) sulks in the hold for %.0f s."), *NetState.DisplayName, Tuning.RefuserSulkSeconds);
			CommitNetState();
			return;
		}
	}
	if (NetState.bStowawayCaught)
	{
		// Seated by the crew before (then thrown, let go or put down): caught once is caught. Back to its seat (or any
		// free one), grumbling; never Tired, never loose, never fined.
		NetState.bSulking = false;
		ClearBoltBagIgnores();
		NetState.StowawayState = EStowawayState::Caught;
		SeatStraightSteps = 0;
		NextRepathTime = 0.0;
		if (ReclaimStowawaySeat())
		{
			Goal = EPassengerGoal::ToSeat;
			SetWalkSpeed(Tuning.WalkSpeedCmS);
			Say(TEXT("Watch the driving! I'm going back to my seat."), EPassengerSpeechTone::Grumble);
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s (caught) walks back to seat %s."), *NetState.DisplayName, *NetState.AssignedSeat.ToString());
		}
		else
		{
			Goal = EPassengerGoal::StandStill;
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s (caught) has no free seat; it stands and waits."), *NetState.DisplayName);
		}
		CommitNetState();
		return;
	}
	// Let go, put down or back on its feet: it catches its breath, then runs again
	StowawayStartTired(nullptr);
}

bool APassengerCharacter::ReclaimStowawaySeat()
{
	// Its own seat (the one the crew sat it in) if free, else any free seat; that one becomes its seat
	const APassengerSeat* OwnSeat = APassengerSeat::FindById(this, NetState.AssignedSeat);
	if (OwnSeat && OwnSeat->IsFree())
	{
		return true;
	}
	const APassengerSeat* Free = APassengerSeat::FindFreeSeatNear(this, GetActorLocation(), TTMPassengerCharLocal::PaxStowawayReseatRadiusCm, OwnSeat);
	if (!Free)
	{
		return false;
	}
	NetState.AssignedSeat = Free->GetSeatId();
	return true;
}

float APassengerCharacter::GetStowawayRunSpeed() const
{
	// x0.9 the crew's walk speed (the first crew pawn's movement; the tuning's fallback with nobody aboard)
	float CrewSpeed = Tuning.StowawayFallbackCrewWalkSpeedCmS;
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (GameState)
	{
		for (const APlayerState* CrewState : GameState->PlayerArray)
		{
			const ACharacter* Crew = CrewState ? Cast<ACharacter>(CrewState->GetPawn()) : nullptr;
			if (Crew && Crew->GetCharacterMovement())
			{
				CrewSpeed = Crew->GetCharacterMovement()->MaxWalkSpeed;
				break;
			}
		}
	}
	return CrewSpeed * Tuning.StowawayBoltSpeedMultiplier;
}

void APassengerCharacter::GetCrewInShip(TArray<APawn*>& OutCrew) const
{
	OutCrew.Reset();
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (const APlayerState* CrewState : GameState->PlayerArray)
	{
		APawn* Crew = CrewState ? CrewState->GetPawn() : nullptr;
		if (!Crew)
		{
			continue;
		}
		bool bKnown = false;
		const bool bInside = TTMShipMotionBridge::IsPointInShip(this, Crew->GetActorLocation(), bKnown);
		if (!bKnown || bInside)
		{
			OutCrew.Add(Crew);
		}
	}
}

bool APassengerCharacter::IsCornered(const TArray<APawn*>& Crew) const
{
	// A crew member within StowawayCornerRadiusCm, and another one ahead (on the far side, the way it would run)
	const FVector Here = GetActorLocation();
	for (const APawn* Near : Crew)
	{
		if (FVector::Dist2D(Here, Near->GetActorLocation()) > Tuning.StowawayCornerRadiusCm)
		{
			continue;
		}
		const FVector Away = (Here - Near->GetActorLocation()).GetSafeNormal2D();
		for (const APawn* Ahead : Crew)
		{
			if (Ahead == Near)
			{
				continue;
			}
			const FVector ToAhead = Ahead->GetActorLocation() - Here;
			if (ToAhead.Size2D() <= Tuning.StowawayCornerAheadCm && FVector::DotProduct(ToAhead.GetSafeNormal2D(), Away) > TTMPassengerCharLocal::PaxCornerAheadDot)
			{
				return true;
			}
		}
	}

	// Pinched: one crew member each side of it in the same room (hold or cabin), both within StowawayPinchRadiusCm and
	// at least one of them closing in (walking at it). Two crew standing guard at the doors are not a pinch (retest 2).
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	const bool bHereInHold = Airlock && Airlock->ContainsPoint(Here);
	const auto IsClosingIn = [this, &Here](const APawn* Member)
	{
		const FVector ToMe = (Here - Member->GetActorLocation()).GetSafeNormal2D();
		return FVector::DotProduct(Member->GetVelocity(), ToMe) >= Tuning.StowawayPinchClosingSpeedCmS;
	};
	for (int32 First = 0; First < Crew.Num(); ++First)
	{
		const FVector ToFirst = Crew[First]->GetActorLocation() - Here;
		if (ToFirst.Size2D() > Tuning.StowawayPinchRadiusCm || (Airlock && Airlock->ContainsPoint(Crew[First]->GetActorLocation()) != bHereInHold))
		{
			continue;
		}
		for (int32 Second = First + 1; Second < Crew.Num(); ++Second)
		{
			const FVector ToSecond = Crew[Second]->GetActorLocation() - Here;
			if (ToSecond.Size2D() > Tuning.StowawayPinchRadiusCm || (Airlock && Airlock->ContainsPoint(Crew[Second]->GetActorLocation()) != bHereInHold))
			{
				continue;
			}
			if (FVector::DotProduct(ToFirst.GetSafeNormal2D(), ToSecond.GetSafeNormal2D()) < TTMPassengerCharLocal::PaxPinchDot
				&& (IsClosingIn(Crew[First]) || IsClosingIn(Crew[Second])))
			{
				return true;
			}
		}
	}
	return false;
}

bool APassengerCharacter::IsFleeBlocked(const TArray<APawn*>& Crew) const
{
	const FVector Here = GetActorLocation();
	const FVector RunDir = (FleeTarget - Here).GetSafeNormal2D();
	if (!bHasFleeTarget || RunDir.IsNearlyZero())
	{
		return false;
	}
	for (const APawn* Member : Crew)
	{
		const FVector ToMember = Member->GetActorLocation() - Here;
		if (ToMember.Size2D() <= Tuning.StowawayFleeBlockedAheadCm
			&& FVector::DotProduct(ToMember.GetSafeNormal2D(), RunDir) > TTMPassengerCharLocal::PaxFleeAheadDot)
		{
			return true;
		}
	}
	return false;
}

bool APassengerCharacter::GetBoltNavOrigin(FVector& OutOrigin) const
{
	// The NavMesh point under it: between seat rows or against a bag it can stand just off the mesh, where a random
	// reachable point from its own location fails every time (retest 2: it stood 2.2 s mid-bolt)
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!Nav)
	{
		return false;
	}
	FNavLocation OnMesh;
	if (!Nav->ProjectPointToNavigation(GetActorLocation(), OnMesh, TTMPassengerCharLocal::PaxBoltNavProjectExtent))
	{
		return false;
	}
	OutOrigin = OnMesh.Location;
	return true;
}

bool APassengerCharacter::PickFleeTarget(FVector& OutTarget, const TArray<APawn*>& Crew, bool bAllowOtherRoom, FString* OutWhyNot, bool* bOutBoxedIn) const
{
	if (bOutBoxedIn)
	{
		*bOutBoxedIn = false;
	}
	using namespace TTMPassengerCharLocal;
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	FVector Origin;
	if (!Nav || !GetBoltNavOrigin(Origin))
	{
		if (OutWhyNot)
		{
			*OutWhyNot = Nav ? TEXT("no NavMesh under it") : TEXT("no navigation system");
		}
		return false;
	}
	const FVector Here = GetActorLocation();

	// Never the cockpit side of its door (shut or open; the console hide is a Should), never across a sealed inner door,
	// and not across the open one either when it crossed it less than StowawayDoorCrossGapSeconds ago
	const ACockpitDoor* CockpitDoor = nullptr;
	for (TActorIterator<ACockpitDoor> It(World); It; ++It)
	{
		CockpitDoor = *It;
		break;
	}
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	const bool bStayInRoom = Airlock && (Airlock->IsInnerSealed() || !bAllowOtherRoom);
	const bool bHereInHold = Airlock && Airlock->ContainsPoint(Here);
	TArray<FVector> SeatSpots;
	GetSeatSpots(SeatSpots);

	// Candidates: random reachable NavMesh points, plus points down the aisle line every PaxFleeAisleStepCm (retest 4:
	// 14 random samples could all land outside the ship or by the cockpit, and it stood with "no flee target")
	TArray<FVector> Candidates;
	for (int32 Sample = 0; Sample < PaxFleeSamples; ++Sample)
	{
		FNavLocation Candidate;
		if (Nav->GetRandomReachablePointInRadius(Origin, Tuning.StowawayFleeSearchRadiusCm, Candidate))
		{
			Candidates.Add(Candidate.Location);
		}
	}
	const int32 RandomCount = Candidates.Num();
	const FVector AisleDir = Airlock ? Airlock->GetActorForwardVector().GetSafeNormal2D() : FVector::ZeroVector;
	FVector AisleHere;
	if (!AisleDir.IsNearlyZero() && GetAislePointNear(Here, AisleHere))
	{
		for (float Offset = -Tuning.StowawayFleeSearchRadiusCm; Offset <= Tuning.StowawayFleeSearchRadiusCm; Offset += PaxFleeAisleStepCm)
		{
			FVector OnAisle;
			if (GetAislePointNear(AisleHere + AisleDir * Offset, OnAisle))
			{
				Candidates.Add(OnAisle);
			}
		}
	}

	int32 TooClose = 0, Outside = 0, Cockpit = 0, OtherRoom = 0, SeatRow = 0;
	TArray<TPair<float, FVector>> Scored;
	// Slipping past at the reveal (round 7): a run past a crew member is fine, it goes straight through them
	const bool bSlipping = IsSlipPastRunning();
	bool bFound = false;
	for (const FVector& Point : Candidates)
	{
		if (FVector::Dist2D(Point, Here) < Tuning.StowawayFleeMinDistanceCm)
		{
			++TooClose;
			continue;
		}
		bool bKnown = false;
		if (!TTMShipMotionBridge::IsPointInShip(this, Point + FVector(0.0f, 0.0f, 50.0f), bKnown) || !bKnown)
		{
			++Outside;
			continue;
		}
		if (CockpitDoor && FVector::DotProduct(Point - CockpitDoor->GetActorLocation(), CockpitDoor->GetActorForwardVector()) > 0.0f)
		{
			++Cockpit;
			continue;
		}
		const bool bPointInHold = Airlock && Airlock->ContainsPoint(Point + FVector(0.0f, 0.0f, 50.0f));
		if (bStayInRoom && bPointInHold != bHereInHold)
		{
			++OtherRoom;
			continue;
		}
		// Not in among the seats at all (the gaps there are a capsule wide: it stalled in them, retest 3 and 4)
		if (IsWindowSeatGap(Point, SeatSpots, PaxFleeSeatRowOffAisleCm))
		{
			++SeatRow;
			continue;
		}

		// Away from the crew: the nearest crew member's distance from the spot; a run past one of them is poor; the
		// longer room (the cabin) is preferred, so it laps the ship
		float Score = Crew.Num() > 0 ? BIG_NUMBER : FVector::Dist2D(Point, Here);
		for (const APawn* Member : Crew)
		{
			const FVector At = Member->GetActorLocation();
			Score = FMath::Min(Score, FVector::Dist2D(Point, At));
			const float PathGap = FMath::PointDistToSegment(FVector(At.X, At.Y, 0.0f), FVector(Here.X, Here.Y, 0.0f), FVector(Point.X, Point.Y, 0.0f));
			if (!bSlipping && PathGap < Tuning.StowawayFleePathClearCm && FVector::Dist2D(Here, At) > Tuning.StowawayCornerRadiusCm * 0.5f)
			{
				Score -= PaxFleePastCrewPenalty;
			}
		}
		if (Airlock && !bPointInHold)
		{
			Score += Tuning.StowawayLongRoomBonusCm;
		}
		Scored.Emplace(Score, Point);
	}
	Scored.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key > B.Key; });

	// A crew member within StowawayFleeBlockedAheadCm: the run must not go past them. The NavMesh path's first stretch
	// is checked for the best few (round 5: runs for the cabin went back past the client beside it and stalled there)
	TArray<FVector> CloseCrew;
	for (const APawn* Member : Crew)
	{
		if (!bSlipping && FVector::Dist2D(Here, Member->GetActorLocation()) <= Tuning.StowawayFleeBlockedAheadCm)
		{
			CloseCrew.Add(Member->GetActorLocation());
		}
	}
	int32 PastCrew = 0;
	APassengerCharacter* MutableSelf = const_cast<APassengerCharacter*>(this);
	for (int32 Index = 0; Index < Scored.Num(); ++Index)
	{
		const FVector Point = Scored[Index].Value;
		if (CloseCrew.Num() == 0)
		{
			OutTarget = Point;
			bFound = true;
			break;
		}
		if (Index >= PaxFleePathChecks)
		{
			break;
		}
		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Origin, Point, MutableSelf);
		TArray<FVector> Route;
		Route.Add(Here);
		if (Path && Path->IsValid())
		{
			Route.Append(Path->PathPoints);
		}
		else
		{
			Route.Add(Point);
		}
		if (!PaxRoutePassesCrew(Route, CloseCrew, PaxFleePathCheckCm))
		{
			OutTarget = Point;
			bFound = true;
			break;
		}
		++PastCrew;
	}
	if (!bFound && OutWhyNot)
	{
		*OutWhyNot = FString::Printf(TEXT("%d random + %d aisle points: %d too close, %d outside the ship, %d cockpit side, %d other room, %d in the seat rows, %d past a crew member"),
			RandomCount, Candidates.Num() - RandomCount, TooClose, Outside, Cockpit, OtherRoom, SeatRow, PastCrew);
	}
	// Boxed in: there were places to go, but every one ran past a crew member (or none was far enough), with crew about
	if (!bFound && bOutBoxedIn && Crew.Num() > 0 && !bSlipping)
	{
		*bOutBoxedIn = PastCrew > 0 || (Scored.Num() == 0 && TooClose > 0);
	}
	return bFound;
}

float APassengerCharacter::GetOffAisleCm(const FVector& Point) const
{
	// The aisle is the ship's long axis: the line through the inner door's centre along the airlock's X
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	const FVector AisleDir = Airlock ? Airlock->GetActorForwardVector().GetSafeNormal2D() : FVector::ZeroVector;
	if (AisleDir.IsNearlyZero())
	{
		return 0.0f;
	}
	const FVector FromAisle = Point - Airlock->GetInnerDoorCentre();
	return (FVector(FromAisle.X, FromAisle.Y, 0.0f) - AisleDir * FVector::DotProduct(FromAisle, AisleDir)).Size2D();
}

bool APassengerCharacter::GetAislePointNear(const FVector& Point, FVector& OutAislePoint) const
{
	// The aisle line's point level with Point, on the NavMesh (searched in a narrow box so it stays in the aisle)
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	const FVector AisleDir = Airlock ? Airlock->GetActorForwardVector().GetSafeNormal2D() : FVector::ZeroVector;
	if (!Nav || AisleDir.IsNearlyZero())
	{
		return false;
	}
	const FVector AisleAt = Airlock->GetInnerDoorCentre();
	FVector OnLine = AisleAt + AisleDir * FVector::DotProduct(Point - AisleAt, AisleDir);
	OnLine.Z = Point.Z;
	FNavLocation OnMesh;
	if (!Nav->ProjectPointToNavigation(OnLine, OnMesh, TTMPassengerCharLocal::PaxAisleProjectExtent))
	{
		return false;
	}
	OutAislePoint = OnMesh.Location;
	return true;
}

void APassengerCharacter::GetSeatSpots(TArray<FVector>& OutSpots) const
{
	OutSpots.Reset();
	for (TActorIterator<APassengerSeat> It(GetWorld()); It; ++It)
	{
		OutSpots.Add(It->GetActorLocation());
	}
}

bool APassengerCharacter::IsWindowSeatGap(const FVector& Point, const TArray<FVector>& SeatSpots, float OffAisleLimitCm) const
{
	// Inside the seat rows (in the cabin, by a seat) and out by the windows: the gaps there are a capsule wide and it
	// stalled in them over and over (retest 3)
	using namespace TTMPassengerCharLocal;
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	if (Airlock && Airlock->ContainsPoint(Point + FVector(0.0f, 0.0f, 50.0f)))
	{
		return false;
	}
	if (GetOffAisleCm(Point) <= OffAisleLimitCm)
	{
		return false;
	}
	for (const FVector& Seat : SeatSpots)
	{
		if (FVector::Dist2D(Seat, Point) <= PaxSeatRowRadiusCm)
		{
			return true;
		}
	}
	return false;
}

bool APassengerCharacter::IsNearShipDoor(const FVector& Point) const
{
	// The inner door (and its sill), the cockpit door, the toilet's door (its exit point and the cubicle itself)
	using namespace TTMPassengerCharLocal;
	UWorld* World = GetWorld();
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
	{
		if (FVector::Dist2D(Point, Airlock->GetInnerDoorCentre()) <= PaxDuckDoorClearCm)
		{
			return true;
		}
	}
	for (TActorIterator<ACockpitDoor> It(World); It; ++It)
	{
		if (FVector::Dist2D(Point, It->GetActorLocation()) <= PaxDuckDoorClearCm)
		{
			return true;
		}
	}
	for (TActorIterator<AToiletCubicle> It(World); It; ++It)
	{
		if (FVector::Dist2D(Point, It->GetActorLocation()) <= PaxDuckDoorClearCm
			|| FVector::Dist2D(Point, It->GetExitTransform().GetLocation()) <= PaxDuckDoorClearCm)
		{
			return true;
		}
	}
	return false;
}

bool APassengerCharacter::PickDuckSpot(FVector& OutSpot, const TArray<APawn*>& Crew) const
{
	// Off the aisle in its own room: a seat row or a corner, farthest from the crew. Never in the aisle (where it would
	// stop must be PaxDuckMinOffAisleCm off it too), never by a door, never a window-side seat gap, and the NavMesh path
	// there must be whole (no partial path ending on the aisle edge).
	using namespace TTMPassengerCharLocal;
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	FVector Origin;
	if (!Nav || !GetBoltNavOrigin(Origin))
	{
		return false;
	}
	const FVector Here = GetActorLocation();
	const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
	const bool bHereInHold = Airlock && Airlock->ContainsPoint(Here);
	const ACockpitDoor* CockpitDoor = nullptr;
	for (TActorIterator<ACockpitDoor> It(World); It; ++It)
	{
		CockpitDoor = *It;
		break;
	}
	TArray<FVector> SeatSpots;
	GetSeatSpots(SeatSpots);
	TArray<FVector> CrewSpots;
	for (const APawn* Member : Crew)
	{
		CrewSpots.Add(Member->GetActorLocation());
	}

	TArray<TPair<float, FVector>> Candidates;
	for (int32 Sample = 0; Sample < PaxDuckSamples; ++Sample)
	{
		FNavLocation Candidate;
		if (!Nav->GetRandomReachablePointInRadius(Origin, Tuning.StowawayFleeSearchRadiusCm, Candidate))
		{
			continue;
		}
		const FVector Point = Candidate.Location;
		bool bKnown = false;
		if (!TTMShipMotionBridge::IsPointInShip(this, Point + FVector(0.0f, 0.0f, 50.0f), bKnown) || !bKnown)
		{
			continue;
		}
		if (CockpitDoor && FVector::DotProduct(Point - CockpitDoor->GetActorLocation(), CockpitDoor->GetActorForwardVector()) > 0.0f)
		{
			continue;
		}
		if (Airlock && Airlock->ContainsPoint(Point + FVector(0.0f, 0.0f, 50.0f)) != bHereInHold)
		{
			continue;
		}
		const float OffAisle = GetOffAisleCm(Point);
		if (OffAisle - PaxDuckStopCm < PaxDuckMinOffAisleCm || IsNearShipDoor(Point) || IsWindowSeatGap(Point, SeatSpots, PaxWindowGapOffAisleCm))
		{
			continue;
		}
		float CrewDist = BIG_NUMBER;
		for (const APawn* Member : Crew)
		{
			CrewDist = FMath::Min(CrewDist, FVector::Dist2D(Point, Member->GetActorLocation()));
		}
		if (CrewDist <= Tuning.StowawayDuckFlushRadiusCm)
		{
			continue;
		}
		Candidates.Emplace(FMath::Min(CrewDist, Tuning.StowawayFleeSearchRadiusCm) + OffAisle * PaxDuckOffAisleWeight, Point);
	}
	Candidates.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key > B.Key; });

	// The best few: the path must reach the spot itself, so where it stops is the spot (within PaxDuckStopCm)
	APassengerCharacter* MutableSelf = const_cast<APassengerCharacter*>(this);
	for (int32 Index = 0; Index < FMath::Min(Candidates.Num(), PaxDuckPathChecks); ++Index)
	{
		const FVector Point = Candidates[Index].Value;
		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Origin, Point, MutableSelf);
		if (!Path || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() == 0
			|| FVector::Dist2D(Path->PathPoints.Last(), Point) > PaxDuckStopCm)
		{
			continue;
		}
		// Never past a crew member on the way (round 6: duck spots beyond the host got it flushed on the way, twice)
		TArray<FVector> Route;
		Route.Add(Here);
		Route.Append(Path->PathPoints);
		if (PaxRoutePassesCrew(Route, CrewSpots, BIG_NUMBER))
		{
			continue;
		}
		OutSpot = Point;
		return true;
	}
	return false;
}

void APassengerCharacter::IgnoreBagsWhileBolting()
{
	// Loose bags never stop the run (retest 2: 4.5 s against a rack suitcase): the capsule's moves ignore any bag near
	// it, so it walks through and its body shoves the bag aside. Cleared when the run ends (ClearBoltBagIgnores).
	UWorld* World = GetWorld();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return;
	}
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxBoltBags), false, this);
	World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::InitType::AllDynamicObjects),
		FCollisionShape::MakeSphere(TTMPassengerCharLocal::PaxBoltBagIgnoreRadiusCm), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Bag = Overlap.GetActor();
		const UCargoItemComponent* Item = Bag ? Bag->FindComponentByClass<UCargoItemComponent>() : nullptr;
		if (!Item || !Item->CrateType || !Item->CrateType->bIsLuggage || BoltIgnoredBags.Contains(Bag))
		{
			continue;
		}
		Capsule->IgnoreActorWhenMoving(Bag, true);
		BoltIgnoredBags.Add(Bag);
	}
}

void APassengerCharacter::ClearBoltBagIgnores()
{
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	for (const TWeakObjectPtr<AActor>& Bag : BoltIgnoredBags)
	{
		if (Capsule && Bag.IsValid())
		{
			Capsule->IgnoreActorWhenMoving(Bag.Get(), false);
		}
	}
	BoltIgnoredBags.Reset();
}

void APassengerCharacter::ThinkBolt(double Now)
{
	using namespace TTMPassengerCharLocal;

	if (Now < BoltStartTime)
	{
		return;
	}
	TArray<APawn*> Crew;
	GetCrewInShip(Crew);
	const FVector Here = GetActorLocation();

	// Which room it is in: a change is a crossing of the inner door (at most one per StowawayDoorCrossGapSeconds)
	if (const AEvaAirlock* Airlock = AEvaAirlock::Get(this))
	{
		const bool bInHold = Airlock->ContainsPoint(Here);
		if (bBoltRoomKnown && bInHold != bBoltInHold)
		{
			LastDoorCrossTime = Now;
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s runs into the %s."), *NetState.DisplayName, bInHold ? TEXT("hold") : TEXT("cabin"));
		}
		bBoltInHold = bInHold;
		bBoltRoomKnown = true;
	}
	IgnoreBagsWhileBolting();

	// Second wind: just up from a tired spell (or just found), cornering, the pinch and the seat-row trap cannot tire it
	if (Now >= SecondWindUntil && IsCornered(Crew))
	{
		StowawayStartTired(TEXT("Alright, alright! You got me!"));
		return;
	}
	if (Now >= SecondWindUntil && IsTrappedInSeatRow(Crew))
	{
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is trapped in a seat row at %s (crew in the aisle by it)."), *NetState.DisplayName,
			*Here.ToCompactString());
		StowawayStartTired(TEXT("Alright, alright! You got me!"));
		return;
	}
	if (Now >= GoalUntil)
	{
		StowawayStartTired(TEXT("*pant* *pant*"));
		return;
	}

	APassengerAIController* AI = GetPassengerController();
	if (!AI)
	{
		return;
	}
	float NearestCrew = BIG_NUMBER;
	for (const APawn* Member : Crew)
	{
		NearestCrew = FMath::Min(NearestCrew, FVector::Dist2D(Here, Member->GetActorLocation()));
	}

	// The reveal's slip past (round 7): one bark on the first crew member it passes within PaxSlipBarkCm; it never waits
	// or cowers meanwhile
	const bool bSlipping = IsSlipPastRunning();
	if (bSlipping && !bSlipPastBarked && Now >= SlipBarkNotBefore && NearestCrew <= PaxSlipBarkCm)
	{
		bSlipPastBarked = true;
		Say(TEXT("Pardon me! Coming through!"), EPassengerSpeechTone::Grumble);
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s slips past a crew member (%.0f cm)."), *NetState.DisplayName, NearestCrew);
	}
	if (bSlipping && bStallWaiting)
	{
		ResetStallLadder();
	}

	// Waiting after the unstick ladder ran out: a crew member coming close corners it (after the second wind); a crew
	// member moving away (or anywhere) starts the ladder again
	if (bStallWaiting)
	{
		if (Now >= SecondWindUntil && NearestCrew <= PaxLadderCornerCrewCm)
		{
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s: no way out and the crew %.0f cm away: cornered."), *NetState.DisplayName, NearestCrew);
			StowawayStartTired(TEXT("Alright, alright! You got me!"));
			return;
		}
		bool bCrewMoved = Crew.Num() != StallWaitCrewSpots.Num();
		for (int32 Index = 0; Index < Crew.Num() && !bCrewMoved; ++Index)
		{
			bCrewMoved = FVector::Dist2D(Crew[Index]->GetActorLocation(), StallWaitCrewSpots[Index]) >= PaxLadderCrewMovedCm;
		}
		if (!bCrewMoved)
		{
			// Cowering (or waiting): it stands facing the nearest crew member
			BoltProgressAnchor = Here;
			BoltProgressTime = Now;
			FaceNearestCrew(Crew);
			return;
		}
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s: the crew moved; it tries again."), *NetState.DisplayName);
		ResetStallLadder();
		BoltStallStreak = 0;
		LastBoltStallLocation = FVector(BIG_NUMBER);
		bHasFleeTarget = false;
		NextFleePlanTime = 0.0;
		LastFleePlanTime = -1000.0;
	}

	// Out of the rack first: a straight step along the spot's +X into the aisle, then the normal flee. Cut short when
	// something stands on the line (a crew member) or it stops making headway.
	if (!BoltStepOutDir.IsNearlyZero())
	{
		if (!bHasFleeTarget)
		{
			SetWalkSpeed(GetStowawayRunSpeed());
			const float StepLength = GetClearStepLength(BoltStepOutDir, PaxRackStepOutCm);
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s: the step out of the rack is clear for %.0f of %.0f cm."), *NetState.DisplayName,
				StepLength, PaxRackStepOutCm);
			if (StepLength >= PaxRackStepOutMinCm)
			{
				FleeTarget = Here + BoltStepOutDir * StepLength;
				bHasFleeTarget = true;
				FleeCommitUntil = Now + PaxRackStepOutMaxSeconds;
				BoltProgressAnchor = Here;
				BoltProgressTime = Now;
				AI->StepTo(FleeTarget, PaxLeadDoorAcceptCm, /*bStopOnOverlap*/ false);
				return;
			}
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s: the step out of the rack is blocked; pathing straight away."), *NetState.DisplayName);
		}
		else
		{
			const bool bHeadway = FVector::Dist2D(Here, BoltProgressAnchor) >= PaxBoltStallCm || Now - BoltProgressTime < PaxRackStepOutStallSeconds;
			if (AI->IsWalking() && Now < FleeCommitUntil && bHeadway && FVector::Dist2D(Here, FleeTarget) > PaxLeadDoorAcceptCm)
			{
				return;
			}
		}
		BoltStepOutDir = FVector::ZeroVector;
		bHasFleeTarget = false;
	}

	// Stalled mid-run (no headway for PaxBoltStallSeconds while it means to move): a ladder of ways out, each goal tried
	// once per stuck spot (retest 4: the same failed aisle path was re-issued four times). Logged, so a test can see it.
	const bool bMeansToMove = !(bDucking && FVector::Dist2D(Here, DuckSpot) <= PaxDuckArrivedCm);
	if (!bMeansToMove || FVector::Dist2D(Here, BoltProgressAnchor) >= PaxBoltStallCm)
	{
		BoltProgressAnchor = Here;
		BoltProgressTime = Now;
	}
	else if (Now - BoltProgressTime >= PaxBoltStallSeconds)
	{
		BoltProgressAnchor = Here;
		BoltProgressTime = Now;
		// One spot = every stall within PaxStallClusterCm of another in the last PaxStallWindowSeconds (round 6: by the
		// rear wall each step moved it 20-60 cm, so the per-spot ladder restarted and never ran out)
		RecentStalls.RemoveAll([Now](const TPair<double, FVector>& Stall) { return Now - Stall.Key > PaxStallWindowSeconds; });
		const bool bSameSpot = FVector::Dist2D(Here, LastBoltStallLocation) < PaxBoltStallCm
			|| RecentStalls.ContainsByPredicate([&Here](const TPair<double, FVector>& Stall) { return FVector::Dist2D(Stall.Value, Here) <= PaxStallClusterCm; });
		RecentStalls.Emplace(Now, Here);
		BoltStallStreak = bSameSpot ? BoltStallStreak + 1 : 1;
		if (!bSameSpot)
		{
			ResetStallLadder();
		}
		LastBoltStallLocation = Here;
		bHasFleeTarget = false;
		bDucking = false;
		NextFleePlanTime = Now + PaxBoltUnstickSeconds;
		UnstickBolt(Now, Crew, NearestCrew);
		return;
	}
	if (Now < NextFleePlanTime)
	{
		// Stepping clear after a stall
		return;
	}

	// Ducking off the aisle after a reversal: it waits there until a crew member comes within the flush radius, then
	// bolts past them
	if (bDucking)
	{
		if (NearestCrew > Tuning.StowawayDuckFlushRadiusCm)
		{
			if (!AI->IsWalking() && FVector::Dist2D(Here, DuckSpot) > PaxDuckArrivedCm && Now - LastFleePlanTime >= Tuning.StowawayRepathSeconds)
			{
				LastFleePlanTime = Now;
				AI->WalkTo(DuckSpot, PaxDuckStopCm, /*bStopOnOverlap*/ false);
			}
			return;
		}
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is flushed out (crew %.0f cm away); it bolts past."), *NetState.DisplayName, NearestCrew);
		bDucking = false;
		bHasFleeTarget = false;
		LastRunDir = FVector::ZeroVector;
		LastFleePlanTime = -1000.0;
	}

	// Commit to a flee target for StowawayFleeCommitSeconds. A new plan comes sooner only when the walk ended, the
	// target is reached, or a crew member steps into its way.
	const bool bWalkOver = !bHasFleeTarget || !AI->IsWalking() || FVector::Dist2D(Here, FleeTarget) <= PaxFleeReachedCm;
	const double SinceLastPlan = Now - LastFleePlanTime;
	const bool bCommitOver = Now >= FleeCommitUntil && SinceLastPlan >= Tuning.StowawayRepathSeconds;
	const bool bBlocked = !bSlipping && SinceLastPlan >= PaxFleeBlockedReplanGapSeconds && IsFleeBlocked(Crew);
	if (SinceLastPlan < PaxFleeMinPlanGapSeconds || (!bWalkOver && !bCommitOver && !bBlocked))
	{
		return;
	}

	LastFleePlanTime = Now;
	SetWalkSpeed(GetStowawayRunSpeed());
	const bool bAllowOtherRoom = Now - LastDoorCrossTime >= Tuning.StowawayDoorCrossGapSeconds;
	FVector Target;
	FString WhyNot;
	bool bBoxedIn = false;
	if (!PickFleeTarget(Target, Crew, bAllowOtherRoom, &WhyNot, &bBoxedIn))
	{
		if (bBoxedIn)
		{
			// Every run would pass a crew member (or none is far enough): duck if a spot passes, else cower
			DuckOrCower(Now, Crew, *WhyNot);
			return;
		}
		if (!bFleePlanFailing)
		{
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s: no flee target from %s (%s)."), *NetState.DisplayName, *Here.ToCompactString(), *WhyNot);
		}
		bFleePlanFailing = true;
		bHasFleeTarget = false;
		return;
	}
	bFleePlanFailing = false;

	// A reversal (the new run points back the way it came). Two within PaxReversalWindowSeconds: boxed in, it ducks or
	// cowers (round 6: it paced the cabin aisle between two crew, 20 reversals in 10 s). One, with nobody close: duck
	// off the aisle instead of running back through the crew (retest 2: ping-pong through the inner door).
	const FVector NewDir = (Target - Here).GetSafeNormal2D();
	const bool bReversal = !bSlipping && Crew.Num() > 0 && !LastRunDir.IsNearlyZero() && FVector::DotProduct(NewDir, LastRunDir) < PaxReverseDot;
	// Only with a crew member within PaxReversalCrewNearCm does it count toward boxed in (round 8: it cowered at the
	// cabin end with both crew 8-10 m away in the hold); farther, it ducks below or just runs for the new target
	if (bReversal && NearestCrew <= PaxReversalCrewNearCm)
	{
		ReversalTimes.RemoveAll([Now](double When) { return Now - When > PaxReversalWindowSeconds; });
		ReversalTimes.Add(Now);
		if (ReversalTimes.Num() >= PaxReversalsBoxedIn)
		{
			ReversalTimes.Reset();
			DuckOrCower(Now, Crew, TEXT("it keeps turning back"));
			return;
		}
	}
	if (bReversal && NearestCrew > Tuning.StowawayDuckFlushRadiusCm)
	{
		FVector Spot;
		if (PickDuckSpot(Spot, Crew) && AI->WalkTo(Spot, PaxDuckStopCm, /*bStopOnOverlap*/ false))
		{
			bDucking = true;
			DuckSpot = Spot;
			bHasFleeTarget = false;
			LastRunDir = FVector::ZeroVector;
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s doubles back: ducks off the aisle at %s until the crew come within %.0f cm."),
				*NetState.DisplayName, *Spot.ToCompactString(), Tuning.StowawayDuckFlushRadiusCm);
			return;
		}
	}

	if (AI->WalkTo(Target, 50.0f))
	{
		FleeTarget = Target;
		bHasFleeTarget = true;
		FleeCommitUntil = Now + Tuning.StowawayFleeCommitSeconds;
		LastRunDir = NewDir;
	}
	else
	{
		bHasFleeTarget = false;
	}
}

float APassengerCharacter::GetClearStepLength(const FVector& Dir, float Length) const
{
	// How far a straight step along Dir is free of pawns (crew, passengers): the capsule swept along it, stopping a
	// little short of the first one
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Dir2D = Dir.GetSafeNormal2D();
	if (!World || !Capsule || Dir2D.IsNearlyZero())
	{
		return 0.0f;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMPaxBoltStep), false, this);
	// Slipping past at the reveal (round 7): the crew are no obstacle (it goes through them)
	TArray<APawn*> SlipCrew;
	if (IsSlipPastRunning())
	{
		GetCrewInShip(SlipCrew);
		for (APawn* Member : SlipCrew)
		{
			Params.AddIgnoredActor(Member);
		}
	}
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 2.0f),
		FMath::Max(1.0f, Capsule->GetScaledCapsuleHalfHeight() - 4.0f));
	FHitResult Hit;
	const FVector Start = GetActorLocation();
	float Clear = Length;
	if (World->SweepSingleByObjectType(Hit, Start, Start + Dir2D * Length, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), Shape, Params))
	{
		Clear = FMath::Max(0.0f, Hit.Distance - TTMPassengerCharLocal::PaxBoltStepClearanceCm);
	}

	// And every pawn's capsule by geometry (retest 3: the sweep missed a client standing on the rack step's line):
	// along the step, where the two capsules would touch
	const float MyRadius = Capsule->GetScaledCapsuleRadius();
	const float MyHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		const APawn* Other = *It;
		const UCapsuleComponent* OtherCapsule = Other && Other != this ? Cast<UCapsuleComponent>(Other->GetRootComponent()) : nullptr;
		if (!OtherCapsule || !OtherCapsule->IsCollisionEnabled() || Other->IsHidden() || SlipCrew.Contains(Other))
		{
			continue;
		}
		const FVector ToOther = OtherCapsule->GetComponentLocation() - Start;
		if (FMath::Abs(ToOther.Z) > MyHalfHeight + OtherCapsule->GetScaledCapsuleHalfHeight())
		{
			continue;
		}
		const float Touch = MyRadius + OtherCapsule->GetScaledCapsuleRadius();
		const float Along = FVector::DotProduct(FVector(ToOther.X, ToOther.Y, 0.0f), Dir2D);
		const float Side = (FVector(ToOther.X, ToOther.Y, 0.0f) - Dir2D * Along).Size2D();
		if (Along <= 0.0f || Side >= Touch || Along - Touch > Clear)
		{
			continue;
		}
		const float TouchAlong = Along - FMath::Sqrt(FMath::Max(0.0f, Touch * Touch - Side * Side));
		Clear = FMath::Clamp(TouchAlong - TTMPassengerCharLocal::PaxBoltStepClearanceCm, 0.0f, Clear);
	}
	return Clear;
}

bool APassengerCharacter::IsTrappedInSeatRow(const TArray<APawn*>& Crew) const
{
	// In a seat gap (off the aisle, by a seat) with a crew member standing in the aisle at the gap's mouth: the gap's
	// only way out is past them (the plan's call after retest 4: it counts as cornered)
	using namespace TTMPassengerCharLocal;
	const FVector Here = GetActorLocation();
	TArray<FVector> SeatSpots;
	GetSeatSpots(SeatSpots);
	FVector Mouth;
	if (!IsWindowSeatGap(Here, SeatSpots, PaxSeatGapOffAisleCm) || !GetAislePointNear(Here, Mouth))
	{
		return false;
	}
	for (const APawn* Member : Crew)
	{
		const FVector At = Member->GetActorLocation();
		if (GetOffAisleCm(At) <= PaxAisleCrewOffAisleCm && FVector::Dist2D(At, Mouth) <= PaxSeatGapCrewCm)
		{
			return true;
		}
	}
	return false;
}

void APassengerCharacter::UnstickBolt(double Now, const TArray<APawn*>& Crew, float NearestCrew)
{
	using namespace TTMPassengerCharLocal;
	APassengerAIController* AI = GetPassengerController();
	if (!AI)
	{
		return;
	}
	const FVector Here = GetActorLocation();
	const auto AlreadyTried = [this](const FVector& Candidate)
	{
		return TriedStallGoals.ContainsByPredicate([&Candidate](const FVector& Tried) { return FVector::Dist2D(Tried, Candidate) < PaxUnstickSameGoalCm; });
	};

	FVector AislePoint;
	if (GetAislePointNear(Here, AislePoint) && FVector::Dist2D(Here, AislePoint) >= PaxBoltAisleNearCm)
	{
		// 1. First stall here: straight toward the aisle (a step under PaxUnstickMinStepCm is no step: next way out)
		if (BoltStallStreak <= 1)
		{
			const FVector ToAisle = (AislePoint - Here).GetSafeNormal2D();
			const float StepLength = GetClearStepLength(ToAisle, FMath::Min(PaxBoltUnstickStepCm, FVector::Dist2D(Here, AislePoint)));
			if (StepLength >= PaxUnstickMinStepCm)
			{
				UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stalled at %s; stepping %.0f cm toward the aisle."), *NetState.DisplayName,
					*Here.ToCompactString(), StepLength);
				AI->StepTo(Here + ToAisle * StepLength, PaxLeadDoorAcceptCm, /*bStopOnOverlap*/ false);
				return;
			}
		}

		// 2. A NavMesh path to the aisle beside it, then the aisle a little fore and aft: each goal once from this spot
		const AEvaAirlock* Airlock = AEvaAirlock::Get(this);
		const FVector AisleDir = Airlock ? Airlock->GetActorForwardVector().GetSafeNormal2D() : FVector::ZeroVector;
		TArray<FVector> AisleGoals;
		AisleGoals.Add(AislePoint);
		FVector Shifted;
		if (!AisleDir.IsNearlyZero() && GetAislePointNear(AislePoint + AisleDir * PaxUnstickAisleShiftCm, Shifted))
		{
			AisleGoals.Add(Shifted);
		}
		if (!AisleDir.IsNearlyZero() && GetAislePointNear(AislePoint - AisleDir * PaxUnstickAisleShiftCm, Shifted))
		{
			AisleGoals.Add(Shifted);
		}
		for (const FVector& AisleGoal : AisleGoals)
		{
			if (AlreadyTried(AisleGoal))
			{
				continue;
			}
			TriedStallGoals.Add(AisleGoal);
			if (AI->WalkTo(AisleGoal, PaxLeadDoorAcceptCm, /*bStopOnOverlap*/ false))
			{
				UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stalled at %s (stall %d here); pathing to the aisle at %s."), *NetState.DisplayName,
					*Here.ToCompactString(), BoltStallStreak, *AisleGoal.ToCompactString());
				NextFleePlanTime = Now + PaxBoltAislePathSeconds;
				return;
			}
		}
	}

	// 3. Any flee target not tried from here (once per stuck spot)
	FVector Target;
	if (!bStallFleeTried && PickFleeTarget(Target, Crew, Now - LastDoorCrossTime >= Tuning.StowawayDoorCrossGapSeconds) && !AlreadyTried(Target))
	{
		bStallFleeTried = true;
		TriedStallGoals.Add(Target);
		if (AI->WalkTo(Target, 50.0f))
		{
			UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stalled at %s (stall %d here); running for %s instead."), *NetState.DisplayName,
				*Here.ToCompactString(), BoltStallStreak, *Target.ToCompactString());
			return;
		}
	}

	// 4. A step away from the nearest crew member
	FVector Away = FVector::ZeroVector;
	for (const APawn* Member : Crew)
	{
		if (FVector::Dist2D(Here, Member->GetActorLocation()) <= NearestCrew + 1.0f)
		{
			Away = (Here - Member->GetActorLocation()).GetSafeNormal2D();
		}
	}
	if (Away.IsNearlyZero())
	{
		Away = -GetActorForwardVector().GetSafeNormal2D();
	}
	const float StepLength = bStallStepClearTried ? 0.0f : GetClearStepLength(Away, PaxBoltUnstickStepCm);
	if (StepLength >= PaxUnstickMinStepCm)
	{
		// Once per stuck spot too (round 5: it stepped clear and ran straight back, eight times)
		bStallStepClearTried = true;
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stalled at %s (stall %d here); stepping %.0f cm clear of the crew."), *NetState.DisplayName,
			*Here.ToCompactString(), BoltStallStreak, StepLength);
		AI->StepTo(Here + Away * StepLength, PaxLeadDoorAcceptCm, /*bStopOnOverlap*/ false);
		return;
	}

	// The ladder ran out. A crew member close by: cornered (the second wind still applies). Else it waits where it is
	// until a crew member moves, then the ladder starts again.
	if (NearestCrew <= PaxLadderCornerCrewCm && Now >= SecondWindUntil)
	{
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stalled at %s: no way out with the crew %.0f cm away: cornered."), *NetState.DisplayName,
			*Here.ToCompactString(), NearestCrew);
		StowawayStartTired(TEXT("Alright, alright! You got me!"));
		return;
	}
	if (IsSlipPastRunning())
	{
		// Slipping past at the reveal (round 7): it never waits; the ladder starts again at the next stall
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stalled at %s (stall %d here): no way out left; slipping past, it tries again."),
			*NetState.DisplayName, *Here.ToCompactString(), BoltStallStreak);
		ResetStallLadder();
		return;
	}
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s stalled at %s (stall %d here): no way out left; it waits."), *NetState.DisplayName,
		*Here.ToCompactString(), BoltStallStreak);
	AI->StopWalking();
	bStallWaiting = true;
	StallWaitCrewSpots.Reset();
	for (const APawn* Member : Crew)
	{
		StallWaitCrewSpots.Add(Member->GetActorLocation());
	}
}

void APassengerCharacter::DuckOrCower(double Now, const TArray<APawn*>& Crew, const TCHAR* Why)
{
	// Boxed in (the plan's call): duck if a duck spot passes; else stand still and cower facing the nearest crew member
	// (the waiting state: a crew member within 1.5 m corners it after the second wind, one moving 1 m lets it try again)
	APassengerAIController* AI = GetPassengerController();
	FVector Spot;
	if (AI && PickDuckSpot(Spot, Crew) && AI->WalkTo(Spot, TTMPassengerCharLocal::PaxDuckStopCm, /*bStopOnOverlap*/ false))
	{
		bDucking = true;
		DuckSpot = Spot;
		bHasFleeTarget = false;
		LastRunDir = FVector::ZeroVector;
		UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is boxed in (%s): ducks at %s until the crew come within %.0f cm."), *NetState.DisplayName,
			Why, *Spot.ToCompactString(), Tuning.StowawayDuckFlushRadiusCm);
		return;
	}
	if (AI)
	{
		AI->StopWalking();
	}
	bHasFleeTarget = false;
	bDucking = false;
	LastRunDir = FVector::ZeroVector;
	bStallWaiting = true;
	StallWaitCrewSpots.Reset();
	for (const APawn* Member : Crew)
	{
		StallWaitCrewSpots.Add(Member->GetActorLocation());
	}
	FaceNearestCrew(Crew);
	UE_LOG(LogPassengers, Log, TEXT("[Stowaway] %s is boxed in (%s); it cowers at %s."), *NetState.DisplayName, Why, *GetActorLocation().ToCompactString());
}

void APassengerCharacter::FaceNearestCrew(const TArray<APawn*>& Crew)
{
	const FVector Here = GetActorLocation();
	const APawn* Nearest = nullptr;
	float NearestDist = BIG_NUMBER;
	for (const APawn* Member : Crew)
	{
		const float Dist = FVector::Dist2D(Here, Member->GetActorLocation());
		if (Dist < NearestDist)
		{
			NearestDist = Dist;
			Nearest = Member;
		}
	}
	if (Nearest)
	{
		const float Yaw = (Nearest->GetActorLocation() - Here).Rotation().Yaw;
		if (FMath::Abs(FRotator::NormalizeAxis(Yaw - GetActorRotation().Yaw)) > 2.0f)
		{
			SetActorRotation(FRotator(0.0f, Yaw, 0.0f));
		}
	}
}

void APassengerCharacter::ResetStallLadder()
{
	TriedStallGoals.Reset();
	bStallFleeTried = false;
	bStallStepClearTried = false;
	bStallWaiting = false;
	StallWaitCrewSpots.Reset();
}

void APassengerCharacter::ThinkTired(double Now)
{
	if (Now >= GoalUntil)
	{
		// Second wind: up and away, and not cornered straight back into a tired spell (retest 2)
		SecondWindUntil = Now + Tuning.StowawaySecondWindSeconds;
		StowawayStartBolt(Tuning.StowawayReboltSeconds, TEXT("Ha! Too slow!"));
	}
}

void APassengerCharacter::UpdateStowawayLoops()
{
	// Every machine, from the replicated state: panting while tired, scampering while running
	USoundBase* Wanted = nullptr;
	if (NetState.bStowaway && !NetState.bRemoved && GetNetMode() != NM_DedicatedServer)
	{
		if (NetState.StowawayState == EStowawayState::Tired)
		{
			Wanted = PantSound;
		}
		else if (NetState.StowawayState == EStowawayState::Bolting)
		{
			Wanted = ScamperSound;
		}
	}
	if (Wanted == StowawayLoopSound)
	{
		return;
	}
	StowawayLoopSound = Wanted;
	if (StowawayLoopAudio)
	{
		StowawayLoopAudio->Stop();
		StowawayLoopAudio = nullptr;
	}
	if (Wanted)
	{
		StowawayLoopAudio = UGameplayStatics::SpawnSoundAttached(Wanted, GetCapsuleComponent());
	}
	else if (NetState.bStowaway && !NetState.bRemoved && NetState.StowawayState == EStowawayState::Tired && !PantSound
		&& GetNetMode() != NM_DedicatedServer)
	{
		UE_LOG(LogPassengers, Warning, TEXT("[Stowaway] %s is tired but /Game/Audio/SFX/SFX_StowawayPant did not load: no pant sound."),
			*NetState.DisplayName);
	}
	UE_LOG(LogPassengers, Verbose, TEXT("[Stowaway] %s loop: %s."), *NetState.DisplayName, *GetNameSafe(Wanted));
}

void APassengerCharacter::KeepStowawayLoopPlaying()
{
	// The wave may have been imported without Looping (the 2P test heard no pant): start it again when it ends
	if (StowawayLoopSound && (!IsValid(StowawayLoopAudio) || !StowawayLoopAudio->IsPlaying()))
	{
		StowawayLoopAudio = UGameplayStatics::SpawnSoundAttached(StowawayLoopSound, GetCapsuleComponent());
	}
}
