// Copyright Epic Games, Inc. All Rights Reserved.

// Stage 17 V2 (Docs/Vitals_Plan.md "V2.6 The limp body"): the limp body, the woozy factor and carrying a crewmate, on
// UToTheMoonCharacterMovementComponent, and the TTMCrewBody API for the vitals code (Physics/CrewBodyBridge.h).
//
// Who runs what:
// - The body state and the woozy factor are set by the server and replicated to everyone. They ride in every predicted
//   move (CrewMoveBits, CrewMoveWoozyQ): the owner predicts with them, the server accepts the owner's old values for a
//   round trip plus CrewBodyGraceSeconds after a change (no correction at the blackout moment beyond the ping).
// - A limp move takes no input on any machine (zero acceleration, no jump, no puff, no grip, brace, reel or jets), lies
//   down to crouch height inside and slides with low friction. With no controller the server moves it itself
//   (bRunPhysicsWithNoController): the same rules, the server's own values.
// - The cosmetic ragdoll runs on every machine that draws (not a dedicated server): the pelvis is leashed to the capsule,
//   which stays the truth. It never touches physics bodies (crates, tools): it only collides with world geometry.
// - The carry: the server attaches the body at the carrier's shoulder (its movement off, its capsule collision off, the
//   owner's corrections off) and gives the carrier the passenger carry mode Carrying (x0.5, no jump, predicted). Every
//   machine applies the collision and movement side from the replicated carrier; the attachment replicates as usual.

#include "Physics/CrewBodyBridge.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Physics/CargoPhysicsLog.h"
#include "Physics/PassengerPhysics.h"
#include "Physics/ShipInteriorVolume.h"
#include "Physics/PeoplePullComponent.h"
#include "Vitals/CrewVitalsComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "Camera/CameraComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "Serialization/Archive.h"
#include "HAL/IConsoleManager.h"

namespace TTMCrewBodyLocal
{
#if !UE_BUILD_SHIPPING
	/** Test override of the fall kick's side angle (deg, -90..90); outside that range the movement component's own. */
	TAutoConsoleVariable<float> CVarCrewBodyFallSideDeg(TEXT("ttm.CrewBody.FallSideDeg"), 1000.0f,
		TEXT("Crew body: force the ragdoll fall kick's side angle (deg, -90..90) for tests; anything else uses the movement component's knob."));
#endif

	UToTheMoonCharacterMovementComponent* CrewBodyMoveOf(const ACharacter* Character)
	{
		return Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	}

	uint8 CrewBodyQuantizeWoozy(float Factor)
	{
		return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(FMath::Clamp(Factor, 0.05f, 1.0f) * 255.0f), 13, 255));
	}

	uint8 CrewBodyBitsFor(TTMCrewBody::EBodyState State)
	{
		switch (State)
		{
		case TTMCrewBody::EBodyState::Limp: return TTMCrewMoveBit::Locked | TTMCrewMoveBit::Limp;
		case TTMCrewBody::EBodyState::Waking: return TTMCrewMoveBit::Locked;
		default: return 0;
		}
	}

	/** The pelvis rests this far above the bottom of a lying (crouched) capsule. */
	constexpr float TTMCrewBodyPelvisRestCm = 20.0f;
	/** The leash rests after the capsule and the pelvis have been still (under these speeds, cm/s) this long (s), and
	 *  wakes when the capsule moves or the pelvis is pushed this far (cm) from where it came to rest. */
	constexpr float TTMCrewBodyLeashStillTargetCmS = 2.0f;
	constexpr float TTMCrewBodyLeashStillPelvisCmS = 4.0f;
	constexpr float TTMCrewBodyLeashStillSeconds = 0.5f;
	constexpr float TTMCrewBodyLeashWakeOffsetCm = 8.0f;
	/** The leash's acceleration cap (cm/s^2): a big jump is a snap, not a launch. */
	constexpr float TTMCrewBodyLeashMaxAccel = 6000.0f;
	/** The held camera moving more than this in one frame (cm) is blended instead. */
	constexpr float TTMCrewBodyCameraJumpCm = 40.0f;
	/** Carried: the owner's camera moves at most this much faster (cm/s) than the carrier walks, over a frame of at most
	 *  TTMCrewBodyCarryCameraMaxFrameS. V5's fireman's carry tips the capsule's axis toward the vertical, so the lift's head
	 *  bone (floor to shoulder) swept the clamped camera along it, and the carried capsule's own jumps at lag (the attach
	 *  landing) showed as cuts: up to 52 cm in one frame at 200 ms. Now they glide. */
	constexpr float TTMCrewBodyCarryCameraMaxCmS = 900.0f;
	constexpr float TTMCrewBodyCarryCameraMaxFrameS = 1.0f / 60.0f;
	/** V3 re-possess: a body this close above the floor (cm) is set on it when its owner takes it back. */
	constexpr float TTMCrewBodyRepossessSettleCm = 150.0f;
	/** The end-pose test (kneeling) starts this long (s) after the fall began. */
	constexpr float TTMCrewBodyKneelCheckAfterSeconds = 0.6f;
	/** The face-down roll grows by this much of itself per second face down (capped at x3). */
	constexpr float TTMCrewBodyRightingGrowPerS = 2.0f;
	/** On a machine that does not drive the body (the server of a remote client's body, a simulated proxy) the ragdoll
	 *  waits for the owner's first Limp move (bReplicatedCrewLimpMoving): the owner's moves from before it knew keep the
	 *  capsule running (limp to lying measured 32 / 166 / 250 ms at 0 / 100 / 200 ms lag, 18 / 97 / 144 cm), and a ragdoll
	 *  already down was dragged that far by its leash (sat up or rolled face down). The cap (s) is only for an owner that
	 *  never answers: a proxy waits the faller's round trip plus a net update, so 1.0 covers 400 ms round trips. */
	constexpr float TTMCrewBodyRagdollWaitLieMaxSeconds = 1.0f;
	/** The ragdoll starts with at most this speed (cm/s) of the capsule's. V5: 100 (was 200), so a body that blacks out at a
	 *  run lands near its capsule and the leash does not drag it back for a second after the fall (the settle). */
	constexpr float TTMCrewBodyRagdollStartMaxCmS = 100.0f;
	/** The fall kick (ApplyCrewRagdollFallKick) only when the ragdoll starts from a pose with the pelvis more than this
	 *  high (cm) over the capsule's bottom: standing (81-94 measured) or crouched (38: a late joiner's copy of a body that
	 *  went down before it came starts from the animated crouch of the lying capsule), not one already lying (about 15).
	 *  A late joiner's copy is laid down instead (ApplyCrewRagdollLyingStart): unkicked, the crouch slumps face down on its
	 *  knees (pelvis 40 cm up, front Z -0.95, 4.4 s), and kicked it sits back on its heels (36 cm up, still moving at 4.4 s;
	 *  watcher, 27 Dec 2026). */
	constexpr float TTMCrewBodyKickPelvisMinCm = 25.0f;
	/** The late joiner's lying start checks its room with spheres of this radius (cm), this far above the pelvis's height. */
	constexpr float TTMCrewBodyLieTraceRadiusCm = 8.0f;
	constexpr float TTMCrewBodyLieTraceLiftCm = 10.0f;
	/** The late joiner's lying start: the arms hang this far (deg) out from the body's sides. */
	constexpr float TTMCrewBodyLieArmOutDeg = 12.0f;
	/** A late copy with no room to lie at the capsule's spot may have its pelvis moved this far (cm, capped by the leash slack). */
	constexpr float TTMCrewBodyLieShiftMaxCm = 35.0f;

	/** V5 pose profiles of the cosmetic ragdoll (CrewRagdollProfile). */
	enum class ECrewRagdollProfile : uint8 { None, Inside, Outside, Carried };

	/** The Manny skeleton's joints: the hinges by child and parent bone (PA_Mannequin also ties each calf to the pelvis,
	 *  a joint that is not a knee), then the neck, spine and the arms the outside drive lifts, by child bone. */
	struct FTTMCrewBodyHinge { const TCHAR* Child; const TCHAR* Parent; bool bElbow; };
	const FTTMCrewBodyHinge TTMCrewBodyHinges[] = {
		{ TEXT("calf_l"), TEXT("thigh_l"), false }, { TEXT("calf_r"), TEXT("thigh_r"), false },
		{ TEXT("lowerarm_l"), TEXT("upperarm_l"), true }, { TEXT("lowerarm_r"), TEXT("upperarm_r"), true } };
	const FName TTMCrewBodyNeckBones[] = { TEXT("neck_01"), TEXT("neck_02"), TEXT("head") };
	const FName TTMCrewBodySpineBones[] = { TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") };
	const FName TTMCrewBodyFloatArmBones[] = { TEXT("upperarm_l"), TEXT("upperarm_r") };
	/** The loose tips that slide on the body's own hips, thighs and shoulders lying still (RagdollSettleTipLinearDamping). */
	const FName TTMCrewBodySettleTipBones[] = { TEXT("hand_l"), TEXT("hand_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("head") };
	/** A settle tip whose bounds come this close (cm) to a body that is not its own limb is resting on the body. */
	constexpr float TTMCrewBodySettleTipTouchCm = 1.0f;
	/** Kneeling, these joints are driven toward the reference pose (the legs unfold, the hips drop). */
	const FName TTMCrewBodyKneelLegBones[] = { TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r") };

	template <int32 N>
	bool TTMCrewBodyBoneIn(const FName& Bone, const FName (&List)[N])
	{
		for (const FName& Name : List)
		{
			if (Name == Bone)
			{
				return true;
			}
		}
		return false;
	}

	/** The physics asset's own linear damping for a bone (Fallback without a body setup). */
	float TTMCrewBodyAssetLinearDamping(const FBodyInstance& Body, float Fallback)
	{
		const UBodySetup* Setup = Cast<UBodySetup>(Body.BodySetup.Get());
		return Setup ? Setup->DefaultInstance.LinearDamping : Fallback;
	}

	/** An angular axis's limit as a number (deg): locked 0, free 180. */
	float TTMCrewBodyAxisLimit(EAngularConstraintMotion Motion, float Limit)
	{
		return Motion == ACM_Locked ? 0.0f : (Motion == ACM_Free ? 180.0f : Limit);
	}

	/** Tighten one axis to at most Cap (deg); never loosens, never unlocks. True if it changed. */
	bool TTMCrewBodyCapAxis(FConstraintInstance& C, int32 Axis, float Cap)
	{
		const EAngularConstraintMotion Motion = Axis == 0 ? C.GetAngularSwing1Motion() : (Axis == 1 ? C.GetAngularSwing2Motion() : C.GetAngularTwistMotion());
		const float Limit = Axis == 0 ? C.GetAngularSwing1Limit() : (Axis == 1 ? C.GetAngularSwing2Limit() : C.GetAngularTwistLimit());
		if (Motion == ACM_Locked || TTMCrewBodyAxisLimit(Motion, Limit) <= Cap + 0.01f)
		{
			return false;
		}
		const EAngularConstraintMotion NewMotion = Cap <= 0.0f ? ACM_Locked : ACM_Limited;
		switch (Axis)
		{
		case 0:	C.SetAngularSwing1Limit(NewMotion, Cap); break;
		case 1:	C.SetAngularSwing2Limit(NewMotion, Cap); break;
		default: C.SetAngularTwistLimit(NewMotion, Cap); break;
		}
		return true;
	}

	/** A bone's reference-pose transform in component space (identity when the mesh or bone is missing). */
	FTransform TTMCrewBodyRefBoneCS(const USkeletalMeshComponent* Mesh, FName Bone)
	{
		const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
		if (!Asset)
		{
			return FTransform::Identity;
		}
		const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
		int32 Index = Ref.FindBoneIndex(Bone);
		FTransform T = FTransform::Identity;
		int32 Guard = 0;
		while (Index != INDEX_NONE && Index < Ref.GetRefBonePose().Num() && ++Guard < 256)
		{
			T = T * Ref.GetRefBonePose()[Index];
			Index = Ref.GetParentIndex(Index);
		}
		return T;
	}

	float TTMCrewBodySmoothStep(float X)
	{
		X = FMath::Clamp(X, 0.0f, 1.0f);
		return X * X * (3.0f - 2.0f * X);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// TTMCrewBody: the API

namespace TTMCrewBody
{
	using namespace TTMCrewBodyLocal;

	bool SetBodyState(ACharacter* Crew, EBodyState State, const TCHAR* Why)
	{
		UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Crew);
		return Move && Move->ServerSetCrewBodyState(State, Why ? Why : TEXT("vitals"));
	}

	bool SetLimp(ACharacter* Crew, bool bLimp, const TCHAR* Why)
	{
		return SetBodyState(Crew, bLimp ? EBodyState::Limp : EBodyState::Normal, Why);
	}

	EBodyState GetBodyState(const ACharacter* Crew)
	{
		const UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Crew);
		return Move ? Move->GetCrewBodyState() : EBodyState::Normal;
	}

	bool IsLimp(const ACharacter* Crew)
	{
		return GetBodyState(Crew) == EBodyState::Limp;
	}

	bool IsCrewPawn(const APawn* Pawn)
	{
		return Pawn && (UCrewVitalsComponent::Get(Pawn) != nullptr || Pawn->IsPlayerControlled());
	}

	bool IsInputLocked(const ACharacter* Crew)
	{
		return GetBodyState(Crew) != EBodyState::Normal;
	}

	bool SetWoozyFactor(ACharacter* Crew, float Factor)
	{
		UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Crew);
		return Move && Move->ServerSetCrewWoozyFactor(Factor);
	}

	float GetWoozyFactor(const ACharacter* Crew)
	{
		const UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Crew);
		return Move ? Move->GetCrewWoozyFactor() : 1.0f;
	}

	bool CanBeginCrewCarry(const ACharacter* Carrier, const ACharacter* Body, FString* OutWhyNot)
	{
		const UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Carrier);
		if (!Move)
		{
			if (OutWhyNot)
			{
				*OutWhyNot = TEXT("no carrier");
			}
			return false;
		}
		return Move->CanServerBeginCrewCarry(Body, OutWhyNot);
	}

	bool BeginCrewCarry(ACharacter* Carrier, ACharacter* Body)
	{
		UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Carrier);
		return Move && Move->ServerBeginCrewCarry(Body, nullptr);
	}

	bool EndCrewCarry(ACharacter* Body, ECarryEnd How, const FVector& TossDirection)
	{
		UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Body);
		return Move && Move->ServerEndCrewCarry(How, TossDirection);
	}

	bool IsBeingCarried(const ACharacter* Body)
	{
		const UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Body);
		return Move && Move->GetCrewCarrier() != nullptr;
	}

	ACharacter* GetCrewCarrier(const ACharacter* Body)
	{
		const UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Body);
		return Move ? Move->GetCrewCarrier() : nullptr;
	}

	ACharacter* GetCarriedCrew(const ACharacter* Carrier)
	{
		const UToTheMoonCharacterMovementComponent* Move = CrewBodyMoveOf(Carrier);
		return Move ? Move->GetCarriedCrew() : nullptr;
	}

	FOnCrewCarryEnded& OnCrewCarryEnded()
	{
		static FOnCrewCarryEnded Event;
		return Event;
	}

	const TCHAR* BodyStateName(EBodyState State)
	{
		switch (State)
		{
		case EBodyState::Normal: return TEXT("Normal");
		case EBodyState::Limp: return TEXT("Limp");
		case EBodyState::Waking: return TEXT("Waking");
		}
		return TEXT("?");
	}

	const TCHAR* CarryEndName(ECarryEnd How)
	{
		switch (How)
		{
		case ECarryEnd::SetDown: return TEXT("SetDown");
		case ECarryEnd::Toss: return TEXT("Toss");
		case ECarryEnd::DropInPlace: return TEXT("DropInPlace");
		case ECarryEnd::DoorPlane: return TEXT("DoorPlane");
		case ECarryEnd::BecameTow: return TEXT("BecameTow");
		}
		return TEXT("?");
	}

	void SerializeMoveBits(FArchive& Ar, uint8& Bits, uint8& WoozyQ)
	{
		uint8 HasAny = (Bits != 0 || WoozyQ != 255) ? 1 : 0;
		Ar.SerializeBits(&HasAny, 1);
		if ((HasAny & 1) == 0)
		{
			Bits = 0;
			WoozyQ = 255;
			return;
		}
		uint8 Two = Bits & TTMCrewMoveBit::All;
		Ar.SerializeBits(&Two, 2);
		Bits = Two & TTMCrewMoveBit::All;
		uint8 HasWoozy = WoozyQ != 255 ? 1 : 0;
		Ar.SerializeBits(&HasWoozy, 1);
		if ((HasWoozy & 1) != 0)
		{
			Ar << WoozyQ;
			WoozyQ = FMath::Max<uint8>(WoozyQ, 13);
		}
		else
		{
			WoozyQ = 255;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The body state and woozy (server), and the move

bool UToTheMoonCharacterMovementComponent::ServerSetCrewBodyState(TTMCrewBody::EBodyState State, const TCHAR* Why)
{
	using namespace TTMCrewBodyLocal;
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return false;
	}
	const uint8 NewState = static_cast<uint8>(State);
	if (NewState == ReplicatedCrewBodyState)
	{
		return true;
	}
	const TTMCrewBody::EBodyState Old = GetCrewBodyState();
	ServerCrewPrevBits = CrewBodyBitsFor(Old);
	ServerCrewBodyChangeTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ReplicatedCrewBodyState = NewState;
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s %s -> %s (%s)%s"), *GetNameSafe(CharacterOwner), TTMCrewBody::BodyStateName(Old),
		TTMCrewBody::BodyStateName(State), Why, CharacterOwner->GetController() ? TEXT("") : TEXT(", no controller"));

	if (State != TTMCrewBody::EBodyState::Normal)
	{
		// V3 unpossesses the dead: the server keeps moving the body without a controller
		bRunPhysicsWithNoController = true;
		GetNavAgentPropertiesRef().bCanCrouch = true;
		ServerBindCrewShipJolts();
		bEvaHoldInput = false;
		// A carrier going down sets its crewmate down first (gameplay's side effects normally did already)
		if (ACharacter* Carried = GetCarriedCrew())
		{
			if (UToTheMoonCharacterMovementComponent* CarriedMove = CrewBodyMoveOf(Carried))
			{
				CarriedMove->ServerEndCrewCarry(TTMCrewBody::ECarryEnd::SetDown, FVector::ZeroVector);
			}
		}
	}
	else if (GetCrewCarrier() != nullptr)
	{
		// Awake on a shoulder (debug Revive): set down in front of the carrier
		ServerEndCrewCarry(TTMCrewBody::ECarryEnd::SetDown, FVector::ZeroVector);
	}
	CharacterOwner->ForceNetUpdate();
	UpdateCrewBodyLocal(0.0f);
	return true;
}

bool UToTheMoonCharacterMovementComponent::ServerSetCrewWoozyFactor(float Factor)
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return false;
	}
	const uint8 Q = TTMCrewBodyLocal::CrewBodyQuantizeWoozy(Factor);
	if (Q == ReplicatedCrewWoozyQ)
	{
		return true;
	}
	ServerCrewPrevWoozyQ = ReplicatedCrewWoozyQ;
	ServerCrewWoozyChangeTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ReplicatedCrewWoozyQ = Q;
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s woozy x%.2f"), *GetNameSafe(CharacterOwner), GetCrewWoozyFactor());
	CharacterOwner->ForceNetUpdate();
	return true;
}

bool UToTheMoonCharacterMovementComponent::IsCrewMoveLocked() const
{
	return (CrewMoveBits & TTMCrewMoveBit::Locked) != 0;
}

void UToTheMoonCharacterMovementComponent::PullLocalCrewBodyState()
{
	CrewMoveBits = TTMCrewBodyLocal::CrewBodyBitsFor(GetCrewBodyState());
	CrewMoveWoozyQ = ReplicatedCrewWoozyQ;
}

void UToTheMoonCharacterMovementComponent::ServerResolveClientCrewBody(const FToTheMoonCharacterNetworkMoveData* MoveData)
{
	const uint8 ServerBits = TTMCrewBodyLocal::CrewBodyBitsFor(GetCrewBodyState());
	const uint8 ServerWoozy = ReplicatedCrewWoozyQ;
	if (!MoveData)
	{
		CrewMoveBits = ServerBits;
		CrewMoveWoozyQ = ServerWoozy;
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Window = GetServerRoundTripSeconds() + CrewBodyGraceSeconds;

	// The body state: the server's, or the one before it for a round trip and the grace (moves made before the owner heard)
	uint8 Bits = MoveData->CrewBits & TTMCrewMoveBit::All;
	if (Bits != ServerBits && !(Bits == ServerCrewPrevBits && Now - ServerCrewBodyChangeTime <= Window))
	{
		Bits = ServerBits;
	}
	// Woozy: slower is always fine; faster only as the value before, within the window
	uint8 Woozy = FMath::Max<uint8>(MoveData->CrewWoozyQ, 13);
	if (Woozy > ServerWoozy && !(Woozy == ServerCrewPrevWoozyQ && Now - ServerCrewWoozyChangeTime <= Window))
	{
		Woozy = ServerWoozy;
	}
	CrewMoveBits = Bits;
	CrewMoveWoozyQ = Woozy;
}

void UToTheMoonCharacterMovementComponent::ApplyCrewMoveBeforeState()
{
	if (!CharacterOwner)
	{
		return;
	}
	if (IsCrewMoveLocked())
	{
		// No jump, no puff (the EVA puff reads the jump press)
		CharacterOwner->bPressedJump = false;
	}
	if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}
	// Lie down inside: the engine crouch, from the move alone (the players have no crouch of their own), so the owner, its
	// replays and the server crouch on the same move. Carried, it stays lying (no stand-up on the shoulder). Not lying:
	// stands back up when there is room (the engine's uncrouch check).
	const bool bLie = (CrewMoveBits & TTMCrewMoveBit::Limp) != 0 && !IsOutside()
		&& (IsMovingOnGround() || IsFalling() || ReplicatedCrewCarrier != nullptr);
	if (bLie)
	{
		GetNavAgentPropertiesRef().bCanCrouch = true;
	}
	bWantsToCrouch = bLie;
	bCrewLimpCrouch = bLie;
}

void UToTheMoonCharacterMovementComponent::ServerRecordCrewMoveCrouch(float ClientTimeStamp)
{
	if (!CharacterOwner || !IsServerForRemoteClient())
	{
		return;
	}
	CrewMoveCrouchStamp[CrewMoveCrouchNext] = ClientTimeStamp;
	CrewMoveCrouched[CrewMoveCrouchNext] = CharacterOwner->bIsCrouched;
	CrewMoveCrouchNext = (CrewMoveCrouchNext + 1) % CrewMoveCrouchRing;
}

bool UToTheMoonCharacterMovementComponent::GetServerCrouchAt(float ClientTimeStamp) const
{
	for (int32 Index = 0; Index < CrewMoveCrouchRing; ++Index)
	{
		if (CrewMoveCrouchStamp[Index] == ClientTimeStamp && ClientTimeStamp > 0.0f)
		{
			return CrewMoveCrouched[Index];
		}
	}
	return CharacterOwner && CharacterOwner->bIsCrouched;
}

void UToTheMoonCharacterMovementComponent::ClientMatchServerCrouch(bool bServerCrouched)
{
	if (!CharacterOwner || CharacterOwner->bIsCrouched == bServerCrouched || !CharacterOwner->GetCapsuleComponent())
	{
		return;
	}
	// In place: the size and the mesh offset only (the engine's simulated-proxy path), then the server's location goes in
	// and the replay crouches or stands from there exactly as the server did
	const float Before = CharacterOwner->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	if (bServerCrouched)
	{
		Crouch(true);
	}
	else
	{
		UnCrouch(true);
	}
	CharacterOwner->SetIsCrouched(bServerCrouched);
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: correction %s (half height %.0f -> %.0f)."), *GetNameSafe(CharacterOwner),
		bServerCrouched ? TEXT("lies down with the server") : TEXT("stands with the server"), Before,
		CharacterOwner->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
}

// ---------------------------------------------------------------------------------------------------------------------
// The carry (server)

bool UToTheMoonCharacterMovementComponent::CanServerBeginCrewCarry(const ACharacter* Body, FString* OutWhyNot) const
{
	auto Fail = [OutWhyNot](const TCHAR* Why)
	{
		if (OutWhyNot)
		{
			*OutWhyNot = Why;
		}
		return false;
	};
	const ACharacter* Carrier = CharacterOwner;
	const UToTheMoonCharacterMovementComponent* BodyMove = TTMCrewBodyLocal::CrewBodyMoveOf(Body);
	if (!Carrier || !Carrier->HasAuthority())
	{
		return Fail(TEXT("not on the server"));
	}
	if (!BodyMove || Body == Carrier)
	{
		return Fail(TEXT("not a crewmate"));
	}
	if (BodyMove->GetCrewBodyState() == TTMCrewBody::EBodyState::Normal)
	{
		return Fail(TEXT("they are awake"));
	}
	if (BodyMove->GetCrewCarrier() != nullptr)
	{
		return Fail(TEXT("someone else has them"));
	}
	if (BodyMove->IsOutside() || BodyMove->IsFloating())
	{
		return Fail(TEXT("they are floating (take their hand)"));
	}
	if (BodyMove->IsEvaTowed() || BodyMove->GetLifeRingHold() != nullptr || IsSeatAnchored(Body))
	{
		return Fail(TEXT("someone or something already holds them"));
	}
	if (GetCrewBodyState() != TTMCrewBody::EBodyState::Normal || GetCrewCarrier() != nullptr)
	{
		return Fail(TEXT("the carrier is not up to it"));
	}
	if (IsOutside() || IsFloating())
	{
		return Fail(TEXT("the carrier is floating"));
	}
	if (IsSeatAnchored(Carrier))
	{
		return Fail(TEXT("the carrier is seated"));
	}
	if (GetCarriedCrew() != nullptr || GetPassengerCarryMode() != ETTMPassengerCarryMode::None || IsAnchoredToHandle())
	{
		return Fail(TEXT("the carrier's hands are full"));
	}
	return true;
}

bool UToTheMoonCharacterMovementComponent::ServerBeginCrewCarry(ACharacter* Body, FString* OutWhyNot)
{
	FString WhyNot;
	if (!CanServerBeginCrewCarry(Body, &WhyNot))
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s can't carry %s: %s."), *GetNameSafe(CharacterOwner), *GetNameSafe(Body), *WhyNot);
		if (OutWhyNot)
		{
			*OutWhyNot = WhyNot;
		}
		return false;
	}
	ACharacter* Carrier = CharacterOwner;
	UToTheMoonCharacterMovementComponent* BodyMove = TTMCrewBodyLocal::CrewBodyMoveOf(Body);

	// The body: still, no movement of its own, no collision (the carrier's capsule never touches it), no corrections for
	// its owner (it only renders where the server puts it)
	BodyMove->StopMovementImmediately();
	BodyMove->SetMovementMode(MOVE_None);
	if (UCapsuleComponent* Capsule = Body->GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	BodyMove->bIgnoreClientMovementErrorChecksAndCorrection = true;
	BodyMove->CrewCarryEndIgnoreUntil = 0.0;
	BodyMove->bCrewCarryApplied = true;
	BodyMove->SetCrewCarryYawLock(true);

	// Over the shoulder, attached to the carrier's mesh (smoothed on other machines, so the body moves with what they see)
	const FTransform Shoulder = FTransform(CrewCarryRotation, CrewCarryOffset) * Carrier->GetActorTransform();
	Body->SetActorLocationAndRotation(Shoulder.GetLocation(), Shoulder.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	USceneComponent* Parent = Carrier->GetMesh() ? static_cast<USceneComponent*>(Carrier->GetMesh()) : Carrier->GetRootComponent();
	Body->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);

	BodyMove->ReplicatedCrewCarrier = Carrier;
	ReplicatedCarriedCrew = Body;
	SetPassengerCarryMode(ETTMPassengerCarryMode::Carrying);
	Carrier->ForceNetUpdate();
	Body->ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s carries %s (%s)."), *GetNameSafe(Carrier), *GetNameSafe(Body),
		TTMCrewBody::BodyStateName(BodyMove->GetCrewBodyState()));
	return true;
}

bool UToTheMoonCharacterMovementComponent::FindCrewSetDownSpot(const ACharacter* Carrier, const FVector& PreferredDirection, FVector& OutSpot) const
{
	const ACharacter* Body = CharacterOwner;
	const UCapsuleComponent* BodyCapsule = Body ? Body->GetCapsuleComponent() : nullptr;
	const UCapsuleComponent* CarrierCapsule = Carrier ? Carrier->GetCapsuleComponent() : nullptr;
	UWorld* World = GetWorld();
	if (!BodyCapsule || !CarrierCapsule || !World)
	{
		return false;
	}
	const float Radius = BodyCapsule->GetScaledCapsuleRadius();
	const float HalfHeight = BodyCapsule->GetScaledCapsuleHalfHeight();
	const FVector CarrierLoc = Carrier->GetActorLocation();
	// Standing on the carrier's floor
	const FVector Base(CarrierLoc.X, CarrierLoc.Y, CarrierLoc.Z - CarrierCapsule->GetScaledCapsuleHalfHeight() + HalfHeight + 3.0f);
	FVector Forward = FVector(PreferredDirection.X, PreferredDirection.Y, 0.0f).GetSafeNormal();
	if (Forward.IsNearlyZero())
	{
		Forward = FVector(Carrier->GetActorForwardVector().X, Carrier->GetActorForwardVector().Y, 0.0f).GetSafeNormal();
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTMCrewSetDown), false);
	Params.AddIgnoredActor(Body);
	Params.AddIgnoredActor(Carrier);
	FCollisionResponseParams Responses;
	BodyCapsule->InitSweepCollisionParams(Params, Responses);
	const ECollisionChannel Channel = BodyCapsule->GetCollisionObjectType();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);

	static const float Angles[] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f };
	const float Distances[] = { CrewSetDownDistanceCm, CrewSetDownDistanceCm * 0.7f };
	for (const float Distance : Distances)
	{
		for (const float Angle : Angles)
		{
			const FVector Dir = Forward.RotateAngleAxis(Angle, FVector::UpVector);
			const FVector Spot = Base + Dir * Distance;
			float Depth = 0.0f;
			if (Pull && Pull->GetRearDoorDepth(Spot, Depth) && Depth > -Radius)
			{
				continue;	// never past the rear door plane
			}
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, FVector(CarrierLoc.X, CarrierLoc.Y, Spot.Z), Spot, Channel, Params, Responses))
			{
				continue;	// a wall between
			}
			if (World->OverlapBlockingTestByChannel(Spot, FQuat::Identity, Channel, Shape, Params, Responses))
			{
				continue;
			}
			OutSpot = Spot;
			return true;
		}
	}
	return false;
}

bool UToTheMoonCharacterMovementComponent::ServerEndCrewCarry(TTMCrewBody::ECarryEnd How, const FVector& TossDirection)
{
	using namespace TTMCrewBody;
	ACharacter* Body = CharacterOwner;
	if (!Body || !Body->HasAuthority() || (ReplicatedCrewCarrier == nullptr && !bCrewCarryApplied))
	{
		return false;
	}
	ACharacter* Carrier = IsValid(ReplicatedCrewCarrier) ? ReplicatedCrewCarrier.Get() : nullptr;
	UToTheMoonCharacterMovementComponent* CarrierMove = TTMCrewBodyLocal::CrewBodyMoveOf(Carrier);

	// Where it goes: in front of the carrier (SetDown, Toss), inside the rear door (DoorPlane), or where it is
	FVector Spot = Body->GetActorLocation();
	FRotator Facing(0.0f, Body->GetActorRotation().Yaw, 0.0f);
	bool bHasSpot = false;
	FVector TossDir = FVector::ZeroVector;
	if (Carrier && How != ECarryEnd::DropInPlace)
	{
		FVector Preferred = Carrier->GetActorForwardVector();
		FVector DoorCentre, DoorOut;
		const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
		if ((How == ECarryEnd::DoorPlane || How == ECarryEnd::BecameTow) && Pull && Pull->GetRearDoorFrame(DoorCentre, DoorOut))
		{
			Preferred = -DoorOut;
		}
		else if (How == ECarryEnd::Toss)
		{
			TossDir = FVector(TossDirection.X, TossDirection.Y, 0.0f).GetSafeNormal();
			if (TossDir.IsNearlyZero())
			{
				TossDir = FVector(Preferred.X, Preferred.Y, 0.0f).GetSafeNormal();
			}
			Preferred = TossDir;
		}
		Facing = FRotator(0.0f, Carrier->GetActorRotation().Yaw, 0.0f);
		// The capsule's collision is needed back for the search's own shape (it reads the profile, not the switch)
		bHasSpot = FindCrewSetDownSpot(Carrier, Preferred, Spot);
		if (!bHasSpot)
		{
			// Nowhere clear: at the carrier's feet (the engine's teleport pushes it out of anything it overlaps)
			Spot = Carrier->GetActorLocation();
			UE_LOG(LogCargoPhysics, Warning, TEXT("[CrewBody] %s: no clear spot to set %s down; at the carrier's feet."),
				*GetNameSafe(Carrier), *GetNameSafe(Body));
		}
	}

	// Off the shoulder
	Body->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	ReplicatedCrewCarrier = nullptr;
	if (CarrierMove)
	{
		if (CarrierMove->ReplicatedCarriedCrew == Body)
		{
			CarrierMove->ReplicatedCarriedCrew = nullptr;
		}
		if (CarrierMove->GetPassengerCarryMode() == ETTMPassengerCarryMode::Carrying)
		{
			CarrierMove->SetPassengerCarryMode(ETTMPassengerCarryMode::None);
		}
		Carrier->ForceNetUpdate();
	}
	if (UCapsuleComponent* Capsule = Body->GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	bCrewCarryApplied = false;
	SetCrewCarryYawLock(false);

	if (How == ECarryEnd::DropInPlace || !Carrier)
	{
		Body->SetActorRotation(Facing, ETeleportType::TeleportPhysics);
	}
	else if (!Body->TeleportTo(Spot, Facing, false, false))
	{
		Body->SetActorLocationAndRotation(Spot, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	}
	SetMovementMode(MOVE_Falling);
	Velocity = FVector::ZeroVector;
	FVector LaunchVelocity = FVector::ZeroVector;
	if (How == ECarryEnd::Toss && !TossDir.IsNearlyZero())
	{
		LaunchVelocity = TossDir * CrewTossSpeedCmS + FVector(0.0f, 0.0f, CrewTossUpSpeedCmS);
		Body->LaunchCharacter(LaunchVelocity, true, true);
	}
	if (IsServerForRemoteClient())
	{
		// The owner starts from the same spot and speed (the RPC, ahead of the carrier link) and simulates the drop or
		// the toss itself; until both have settled its moves are not corrected (no 150 cm snap from the shoulder)
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		bIgnoreClientMovementErrorChecksAndCorrection = true;
		CrewCarryEndIgnoreUntil = Now + GetServerRoundTripSeconds() + CrewCarryEndSettleSeconds;
		ClientCrewCarryEnded(Body->GetActorLocation(), static_cast<float>(Body->GetActorRotation().Yaw), LaunchVelocity);
	}
	else
	{
		bIgnoreClientMovementErrorChecksAndCorrection = false;
		CrewCarryEndIgnoreUntil = 0.0;
	}
	Body->ForceNetUpdate();
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s off %s's shoulder: %s at %s%s."), *GetNameSafe(Body), *GetNameSafe(Carrier),
		CarryEndName(How), *Body->GetActorLocation().ToCompactString(), bHasSpot || How == ECarryEnd::DropInPlace ? TEXT("") : TEXT(" (no clear spot)"));
	OnCrewCarryEnded().Broadcast(Carrier, Body, How);
	return true;
}

void UToTheMoonCharacterMovementComponent::ServerUpdateCrewCarry()
{
	using namespace TTMCrewBody;
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}
	// After a carry: corrections back on once the owner's own drop or toss has settled
	if (CrewCarryEndIgnoreUntil > 0.0 && ReplicatedCrewCarrier == nullptr && GetWorld() && GetWorld()->GetTimeSeconds() >= CrewCarryEndIgnoreUntil)
	{
		CrewCarryEndIgnoreUntil = 0.0;
		bIgnoreClientMovementErrorChecksAndCorrection = false;
	}
	// Carrier side: forget a body that went away
	if (ReplicatedCarriedCrew != nullptr && !IsValid(ReplicatedCarriedCrew))
	{
		ReplicatedCarriedCrew = nullptr;
		if (GetPassengerCarryMode() == ETTMPassengerCarryMode::Carrying)
		{
			SetPassengerCarryMode(ETTMPassengerCarryMode::None);
		}
	}
	if (ReplicatedCrewCarrier == nullptr)
	{
		return;
	}
	ACharacter* Carrier = ReplicatedCrewCarrier;
	const UToTheMoonCharacterMovementComponent* CarrierMove = IsValid(Carrier) ? TTMCrewBodyLocal::CrewBodyMoveOf(Carrier) : nullptr;
	if (!CarrierMove)
	{
		ServerEndCrewCarry(ECarryEnd::DropInPlace, FVector::ZeroVector);
		return;
	}
	// (A carrier who sits down sets the body down first: seats hold their occupant at MOVE_None, IsSeatAnchored)
	if (GetCrewBodyState() == EBodyState::Normal || CarrierMove->IsCrewInputLocked() || IsSeatAnchored(Carrier))
	{
		ServerEndCrewCarry(ECarryEnd::SetDown, FVector::ZeroVector);
		return;
	}
	// V2 Must: a carrier cannot float out carrying. At the rear door plane the body is set down inside ("Grab their hand
	// outside": gameplay's toast on OnCrewCarryEnded DoorPlane).
	float Depth = 0.0f;
	const UPeoplePullComponent* Pull = UPeoplePullComponent::Get(this);
	if (CarrierMove->IsFloating() || CarrierMove->IsOutside()
		|| (Pull && Pull->GetRearDoorDepth(Carrier->GetActorLocation(), Depth) && Depth > CrewCarryDoorPlaneCm))
	{
		ServerEndCrewCarry(ECarryEnd::DoorPlane, FVector::ZeroVector);
	}
}

void UToTheMoonCharacterMovementComponent::EndCrewBodyOnEndPlay()
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}
	if (ReplicatedCrewCarrier != nullptr || bCrewCarryApplied)
	{
		ServerEndCrewCarry(TTMCrewBody::ECarryEnd::DropInPlace, FVector::ZeroVector);
	}
	if (ACharacter* Carried = ReplicatedCarriedCrew)
	{
		if (UToTheMoonCharacterMovementComponent* CarriedMove = TTMCrewBodyLocal::CrewBodyMoveOf(Carried))
		{
			CarriedMove->ServerEndCrewCarry(TTMCrewBody::ECarryEnd::DropInPlace, FVector::ZeroVector);
		}
		ReplicatedCarriedCrew = nullptr;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Ship jolts for a limp body (server)

void UToTheMoonCharacterMovementComponent::ServerBindCrewShipJolts()
{
	if (bCrewShipJoltsBound || !CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}
	if (AShipInteriorVolume* Volume = AShipInteriorVolume::Get(this))
	{
		Volume->OnShipMotionImpulse.AddUObject(this, &UToTheMoonCharacterMovementComponent::ServerOnCrewShipJolt);
		bCrewShipJoltsBound = true;
	}
}

void UToTheMoonCharacterMovementComponent::ServerOnCrewShipJolt(EShipMotionImpulseKind Kind, FVector Direction, float Strength)
{
	if (GetCrewBodyState() != TTMCrewBody::EBodyState::Limp || LimpJoltScale <= 0.0f || GetCrewCarrier() != nullptr
		|| IsOutside() || IsFloating() || !(IsMovingOnGround() || IsFalling()))
	{
		return;
	}
	// Like a standing passenger knocked down, a loose 70 kg body slides (a stumble for a sway); capped (stable over real)
	const bool bStumble = Kind == EShipMotionImpulseKind::Sway || Kind == EShipMotionImpulseKind::DockingBrake || Kind == EShipMotionImpulseKind::NearMiss;
	FVector Push = UPassengerPhysics::GetSuggestedReactionVelocity(Kind, Direction, Strength, false) * LimpJoltScale;
	FVector Flat(Push.X, Push.Y, 0.0f);
	const float FlatSpeed = Flat.Size();
	if (FlatSpeed > LimpJoltMaxSpeedCmS)
	{
		Flat *= LimpJoltMaxSpeedCmS / FlatSpeed;
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[CrewBody] %s: jolt %.0f cm/s capped at %.0f."), *GetNameSafe(CharacterOwner), FlatSpeed, LimpJoltMaxSpeedCmS);
	}
	Push = Flat + FVector(0.0f, 0.0f, bStumble ? 0.0f : FMath::Clamp(static_cast<float>(Push.Z), 0.0f, 80.0f));
	if (Push.SizeSquared() < 25.0f)
	{
		return;
	}
	ShoveCharacter(Push, TEXT("limp body: ship jolt"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Every machine: the carry's collision and movement, the ragdoll

void UToTheMoonCharacterMovementComponent::OnRep_CrewBody()
{
	UpdateCrewBodyLocal(0.0f);
}

void UToTheMoonCharacterMovementComponent::UpdateCrewControlChange()
{
	if (!CharacterOwner)
	{
		return;
	}
	AController* Controller = CharacterOwner->GetController();
	const bool bLocal = CharacterOwner->IsLocallyControlled();
	if (bCrewControlSeen && Controller == CrewLastController.Get() && bLocal == bCrewWasLocallyControlled)
	{
		return;
	}
	const bool bFirst = !bCrewControlSeen;
	const bool bGained = Controller != nullptr && CrewLastController.Get() != Controller;
	const bool bWasLocal = bCrewWasLocallyControlled;
	bCrewControlSeen = true;
	CrewLastController = Controller;
	CrewControlChangedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	bCrewWasLocallyControlled = bLocal;
	if (bFirst)
	{
		return;	// the pawn's first tick: nothing old to clear
	}

	const TTMCrewBody::EBodyState State = GetCrewBodyState();
	const bool bNormal = State == TTMCrewBody::EBodyState::Normal;
	const bool bCarried = GetCrewCarrierHere() != nullptr;

	// Every machine: nothing of the old owner's move history may judge the new owner's moves. The crouch ring and the
	// carry-end window are keyed by the old client's timestamps (a fresh client starts its clock again)
	for (int32 Index = 0; Index < CrewMoveCrouchRing; ++Index)
	{
		CrewMoveCrouchStamp[Index] = 0.0f;
		CrewMoveCrouched[Index] = false;
	}
	CrewMoveCrouchNext = 0;
	CrewCarryEndIgnoreUntil = 0.0;
	CrewEndedCarrier.Reset();
	if (bNormal)
	{
		CrewLimpMoveSeconds = 0.0f;
		bCrewLimpCrouch = false;
	}
	PullLocalCrewBodyState();
	if (bCrewYawLocked && !bCarried)
	{
		SetCrewCarryYawLock(false);
	}

	if (CharacterOwner->HasAuthority())
	{
		// The no-controller rule is only for bodies (V2 sets it when the body goes down); a controlled, standing pawn is
		// back to the engine default. A body reset at MissionStart is still and standing: the new owner's client starts from
		// zero speed (ACharacter::PawnClientRestart), so the server does too, or the first move is corrected
		bRunPhysicsWithNoController = Controller == nullptr || !bNormal;
		if (bGained && bNormal && !bCarried && UpdatedComponent)
		{
			// A remote owner's pawn only moves when its moves arrive: one left lying crouched or a little above the floor
			// (the reset's teleport) would hang there on the server while the owner's copy has already stood up and dropped
			// onto the floor, and the first moves would be corrected. Stand it up and set it on the floor now, still
			StopMovementImmediately();
			if (CharacterOwner->bIsCrouched)
			{
				UnCrouch(false);
			}
			if (!IsMovingOnGround())
			{
				const FVector Start = UpdatedComponent->GetComponentLocation();
				FHitResult Hit;
				SafeMoveUpdatedComponent(FVector(0.0f, 0.0f, -TTMCrewBodyLocal::TTMCrewBodyRepossessSettleCm), UpdatedComponent->GetComponentQuat(), true, Hit);
				if (Hit.IsValidBlockingHit() && IsWalkable(Hit))
				{
					SetMovementMode(MOVE_Walking);
					UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: set on the floor at the re-possess (%.0f cm down)."),
						*GetNameSafe(CharacterOwner), Start.Z - UpdatedComponent->GetComponentLocation().Z);
				}
				else
				{
					UpdatedComponent->SetWorldLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);	// no floor near: leave it falling
				}
			}
			CharacterOwner->ForceNetUpdate();
		}
		// The teleport watch measures from where the server last saw the old owner: a body moved while it had no owner
		// (the MissionStart reset) is not a teleport the new owner has to catch up with, it starts there
		bServerTrackedLocationValid = false;
		TrackServerLocation();
		TeleportTrustBlockStart = -1.0;
		// A new owner's possession ack is its own (ServerAckPossessionFromMove)
		bCrewAckedFromMove = false;
#if !UE_BUILD_SHIPPING
		bCrewTestAckHeld = false;
		const IConsoleVariable* LateAck = IConsoleManager::Get().FindConsoleVariable(TEXT("ttm.CrewBody.TestLateAckSeconds"));
		const float LateAckSeconds = LateAck ? LateAck->GetFloat() : 0.0f;
		CrewTestAckHoldUntil = bGained && LateAckSeconds > 0.0f && IsServerForRemoteClient() ? CrewControlChangedAt + LateAckSeconds : -1.0;
#endif
	}
	if (bLocal && !bWasLocal && !bCrewRagdollOn)
	{
		// This machine now owns the pawn (a re-possess): no smoothing offset left on the mesh from its time as a simulated
		// proxy (an owner never smooths its own mesh, so it would stay), and the camera back on its socket
		if (USkeletalMeshComponent* Mesh = CharacterOwner->GetMesh())
		{
			Mesh->SetRelativeLocationAndRotation(CharacterOwner->GetBaseTranslationOffset(), CharacterOwner->GetBaseRotationOffset());
		}
		ReleaseCrewCamera();
	}
	else if (!bLocal && bWasLocal)
	{
		// Lost (spectating starts): the old saved moves go; the smoothing data comes back fresh for the simulated proxy
		if (!CharacterOwner->HasAuthority())
		{
			ResetPredictionData_Client();
		}
		if (!bCrewRagdollOn)
		{
			ReleaseCrewCamera();
		}
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s control changed here (role %d): %s, %s; move state reset (%s%s)."),
		*GetNameSafe(CharacterOwner), static_cast<int32>(CharacterOwner->GetLocalRole()), Controller ? *GetNameSafe(Controller) : TEXT("no controller"),
		bLocal ? TEXT("local") : TEXT("not local"), TTMCrewBody::BodyStateName(State), bCarried ? TEXT(", carried") : TEXT(""));
}

void UToTheMoonCharacterMovementComponent::UpdateCrewBodyLocal(float DeltaTime)
{
	if (!CharacterOwner)
	{
		return;
	}
	const TTMCrewBody::EBodyState State = GetCrewBodyState();
	if (State != TTMCrewBody::EBodyState::Normal)
	{
		GetNavAgentPropertiesRef().bCanCrouch = true;
	}
	if (CrewLastSeenState != ReplicatedCrewBodyState)
	{
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[CrewBody] %s is %s here (role %d)."), *GetNameSafe(CharacterOwner),
			TTMCrewBody::BodyStateName(State), static_cast<int32>(CharacterOwner->GetLocalRole()));
		CrewLastSeenState = ReplicatedCrewBodyState;
	}
	bCrewSawUpright |= State != TTMCrewBody::EBodyState::Limp;
	if (CharacterOwner->HasAuthority())
	{
		// The capsule moves as Limp: a remote owner's from its first Limp move (CrewMoveBits only takes Limp from a move made
		// after the owner knew, ServerResolveClientCrewBody); one the server drives itself at once. Crouched or not.
		const bool bLimpMoving = State == TTMCrewBody::EBodyState::Limp
			&& (!IsServerForRemoteClient() || (CrewMoveBits & TTMCrewMoveBit::Limp) != 0);
		if (bLimpMoving != bReplicatedCrewLimpMoving)
		{
			bReplicatedCrewLimpMoving = bLimpMoving;
			CharacterOwner->ForceNetUpdate();
		}
	}

	// The carry on this machine (the server did its own in ServerBeginCrewCarry / ServerEndCrewCarry)
	if (CrewEndedCarrier.IsValid() && ReplicatedCrewCarrier != CrewEndedCarrier.Get())
	{
		CrewEndedCarrier.Reset();	// the link caught up with the end RPC (or a new carry began)
	}
	ACharacter* Carrier = GetCrewCarrierHere();
	const bool bCarried = IsValid(Carrier);
	if (!CharacterOwner->HasAuthority())
	{
		UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
		if (bCarried && !bCrewCarryApplied)
		{
			bCrewCarryApplied = true;
			if (Capsule)
			{
				Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			if (CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy)
			{
				StopMovementImmediately();
				SetMovementMode(MOVE_None);
				SetCrewCarryYawLock(true);
			}
			// The attachment replicates; until it lands, put it on the shoulder ourselves
			USceneComponent* Parent = Carrier->GetMesh() ? static_cast<USceneComponent*>(Carrier->GetMesh()) : Carrier->GetRootComponent();
			if (Parent && CharacterOwner->GetRootComponent() && CharacterOwner->GetRootComponent()->GetAttachParent() != Parent)
			{
				const FTransform Shoulder = FTransform(CrewCarryRotation, CrewCarryOffset) * Carrier->GetActorTransform();
				CharacterOwner->SetActorLocationAndRotation(Shoulder.GetLocation(), Shoulder.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
				CharacterOwner->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
			}
		}
		else if (!bCarried && bCrewCarryApplied)
		{
			bCrewCarryApplied = false;
			if (Capsule)
			{
				Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			}
			if (const USceneComponent* Root = CharacterOwner->GetRootComponent())
			{
				if (const AActor* ParentActor = Root->GetAttachParent() ? Root->GetAttachParent()->GetOwner() : nullptr)
				{
					if (ParentActor->IsA<ACharacter>())
					{
						CharacterOwner->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
					}
				}
			}
			CharacterOwner->SetActorRotation(FRotator(0.0f, CharacterOwner->GetActorRotation().Yaw, 0.0f));
			SetCrewCarryYawLock(false);
			if (CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy && MovementMode == MOVE_None)
			{
				// The server's correction brings the spot it set us down on
				SetMovementMode(MOVE_Falling);
			}
		}
	}

	// The carrier's own view stays clear: the body is not drawn on the carrier's machine (its shadow is)
	if (USkeletalMeshComponent* BodyMesh = CharacterOwner->GetMesh())
	{
		const bool bHide = bCarried && Carrier->IsLocallyControlled();
		if (bHide != bCrewHiddenFromCarrier)
		{
			bCrewHiddenFromCarrier = bHide;
			BodyMesh->SetVisibility(!bHide, false);
			BodyMesh->SetCastHiddenShadow(bHide);
		}
	}

	// The cosmetic ragdoll (Limp only: Waking blends back to the animation)
	if (!IsNetMode(NM_DedicatedServer))
	{
		bool bRagdoll = State == TTMCrewBody::EBodyState::Limp;
		// Not driven here and lying down inside: the ragdoll comes on with the owner's first Limp move (the server's
		// bReplicatedCrewLimpMoving, replicated to a simulated proxy with the stopped capsule), or after the cap. Logged once
		// per limp (-1 after; with no physics asset the ragdoll never turns on and this would repeat every frame)
		const bool bDrivenElsewhere = IsServerForRemoteClient() || CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy;
		if (!bRagdoll)
		{
			CrewRagdollWaitLieSeconds = 0.0f;
		}
		else if (!bCrewRagdollOn && bDrivenElsewhere && CrewRagdollWaitLieSeconds >= 0.0f && !bReplicatedCrewLimpMoving
			&& !IsOutside() && !IsFloating() && GetCrewCarrierHere() == nullptr)
		{
			CrewRagdollWaitLieSeconds += DeltaTime;
			bRagdoll = CrewRagdollWaitLieSeconds >= TTMCrewBodyLocal::TTMCrewBodyRagdollWaitLieMaxSeconds;
			if (bRagdoll)
			{
				UE_LOG(LogCargoPhysics, Warning, TEXT("[CrewBody] %s ragdoll on without the Limp move (waited %.2f s, the cap)."),
					*GetNameSafe(CharacterOwner), CrewRagdollWaitLieSeconds);
				CrewRagdollWaitLieSeconds = -1.0f;
			}
		}
		else if (!bCrewRagdollOn && bDrivenElsewhere && CrewRagdollWaitLieSeconds > 0.0f)
		{
			const TCHAR* Why = bReplicatedCrewLimpMoving ? TEXT("once the Limp move arrived")
				: GetCrewCarrierHere() != nullptr ? TEXT("picked up while waiting")
				: TEXT("outside or floating while waiting");
			UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s ragdoll on %s (waited %.2f s)."), *GetNameSafe(CharacterOwner), Why,
				CrewRagdollWaitLieSeconds);
			CrewRagdollWaitLieSeconds = -1.0f;
		}
		SetCrewRagdoll(bRagdoll);
		TickCrewRagdoll(DeltaTime);
	}
}

void UToTheMoonCharacterMovementComponent::SetCrewRagdoll(bool bOn)
{
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	if (bOn)
	{
		if (bCrewRagdollOn && CrewRagdollBlendOut <= 0.0f)
		{
			return;
		}
		if (!Mesh->GetPhysicsAsset())
		{
			if (!bCrewRagdollWarned)
			{
				bCrewRagdollWarned = true;
				UE_LOG(LogCargoPhysics, Warning, TEXT("[CrewBody] %s: the body mesh has no physics asset, no ragdoll (the capsule still lies down)."),
					*GetNameSafe(CharacterOwner));
			}
			return;
		}
		if (!bCrewRagdollOn)
		{
			CrewSavedMeshProfile = Mesh->GetCollisionProfileName();
			CrewSavedMeshRelative = Mesh->GetRelativeTransform();
			// The pose the ragdoll starts from (the animated one): the pelvis's height over the capsule's bottom
			static const FName StartPelvisName(TEXT("pelvis"));
			const UCapsuleComponent* StartCapsule = CharacterOwner->GetCapsuleComponent();
			const float StartPelvisUp = (StartCapsule && Mesh->GetBoneIndex(StartPelvisName) != INDEX_NONE)
				? static_cast<float>(FVector::DotProduct(Mesh->GetSocketLocation(StartPelvisName) - StartCapsule->GetComponentLocation(), -GetGravityDirection())
					+ StartCapsule->GetScaledCapsuleHalfHeight())
				: 100.0f;
			// Cosmetic: world geometry only, never a crate, a tool or a pawn (no gameplay effect on any machine)
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Mesh->SetCollisionObjectType(ECC_PhysicsBody);
			Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
			Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
			Mesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
			Mesh->SetAllBodiesSimulatePhysics(true);
			if (!bCrewAnimTickForced)
			{
				// Bones refreshed even unseen (the owner never sees its own body, a headless server nothing)
				bCrewAnimTickForced = true;
				CrewSavedAnimTick = static_cast<uint8>(Mesh->VisibilityBasedAnimTickOption);
				Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			}
			bCrewRagdollGravity = !IsOutside() && !IsFloating();
			Mesh->SetEnableGravity(bCrewRagdollGravity);
			Mesh->bBlendPhysics = true;
			Mesh->WakeAllRigidBodies();
			// A stumble, not a dive: the capsule stops within the blackout's 30 cm, so the limbs keep only part of the speed
			// (full speed sent a sprinter's ragdoll 1.5 m past its capsule, and it was put to sleep there)
			Mesh->SetAllPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(TTMCrewBodyLocal::TTMCrewBodyRagdollStartMaxCmS));
			const bool bStartsLying = StartPelvisUp <= TTMCrewBodyLocal::TTMCrewBodyKickPelvisMinCm;
			if (bCrewRagdollGravity && GetCrewCarrierHere() == nullptr && !bStartsLying && !bCrewSawUpright)
			{
				// A late joiner (this machine never saw the body up): it went down before, so its ragdoll starts lying (a fall
				// if there is no room to lay it out)
				if (!ApplyCrewRagdollLyingStart())
				{
					ApplyCrewRagdollFallKick();
				}
			}
			else if (bCrewRagdollGravity && GetCrewCarrierHere() == nullptr && !bStartsLying)
			{
				ApplyCrewRagdollFallKick();
			}
			else if (bCrewRagdollGravity && GetCrewCarrierHere() == nullptr)
			{
				UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: no fall kick, the pose starts lying (pelvis %.0f cm up)."), *GetNameSafe(CharacterOwner), StartPelvisUp);
			}
			bCrewLeashTargetValid = false;
			bCrewLeashResting = false;
			CrewLeashStillSeconds = 0.0f;
			CrewLeashTargetStillSeconds = 0.0f;
			bCrewCarryPose = false;
			CrewLiftBlendLeft = 0.0f;
			bCrewCarryLimbsLoose = false;
			CrewRagdollFallSeconds = 0.0f;
			CrewRagdollFaceDownSeconds = 0.0f;
			CrewRagdollKneelSeconds = 0.0f;
			ApplyCrewRagdollLimits();
			CrewRagdollProfile = static_cast<uint8>(TTMCrewBodyLocal::ECrewRagdollProfile::None);
			UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s ragdoll on (%d bodies, from a pose with the pelvis %.0f cm up)."), *GetNameSafe(CharacterOwner),
				Mesh->Bodies.Num(), StartPelvisUp);
		}
		if (!bCrewCarryPose)
		{
			Mesh->SetAllBodiesPhysicsBlendWeight(1.0f);
		}
		bCrewRagdollOn = true;
		CrewRagdollBlendOut = 0.0f;
	}
	else if (bCrewRagdollOn && CrewRagdollBlendOut <= 0.0f)
	{
		CrewRagdollBlendOut = FMath::Max(RagdollBlendOutSeconds, 0.05f);
	}
}

void UToTheMoonCharacterMovementComponent::TickCrewRagdoll(float DeltaTime)
{
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!bCrewRagdollOn || !Mesh || !Capsule || DeltaTime <= 0.0f)
	{
		return;
	}
	float CameraWeight = 1.0f;
	if (CrewRagdollBlendOut > 0.0f)
	{
		CrewRagdollBlendOut -= DeltaTime;
		const float Weight = FMath::Clamp(CrewRagdollBlendOut / FMath::Max(RagdollBlendOutSeconds, 0.05f), 0.0f, 1.0f);
		if (Weight <= 0.0f)
		{
			// Back on the animation, on the capsule
			Mesh->SetAllBodiesSimulatePhysics(false);
			Mesh->SetAllBodiesPhysicsBlendWeight(0.0f);
			Mesh->bBlendPhysics = false;
			Mesh->SetCollisionProfileName(CrewSavedMeshProfile);
			if (Mesh->GetAttachParent() != Capsule)
			{
				Mesh->AttachToComponent(Capsule, FAttachmentTransformRules::KeepRelativeTransform);
			}
			Mesh->SetRelativeTransform(CrewSavedMeshRelative, false, nullptr, ETeleportType::TeleportPhysics);
			bCrewRagdollOn = false;
			CrewRagdollBlendOut = 0.0f;
			bCrewCarryPose = false;
			CrewLiftBlendLeft = 0.0f;
			bCrewCarryLimbsLoose = false;
			ReleaseCrewCamera();
			if (bCrewAnimTickForced)
			{
				bCrewAnimTickForced = false;
				Mesh->VisibilityBasedAnimTickOption = static_cast<EVisibilityBasedAnimTickOption>(CrewSavedAnimTick);
			}
			UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s ragdoll off."), *GetNameSafe(CharacterOwner));
			return;
		}
		if (bCrewCarryPose)
		{
			// Waking on a shoulder: only the dangling limbs blend back
			for (const FName& Limb : CrewCarryLimbBones)
			{
				if (Mesh->GetBodyInstance(Limb))
				{
					Mesh->SetAllBodiesBelowPhysicsBlendWeight(Limb, Weight);
				}
			}
		}
		else
		{
			Mesh->SetAllBodiesPhysicsBlendWeight(Weight);
		}
		CameraWeight = Weight;
	}

	// Zero-g outside: no gravity on the limbs
	const bool bGravity = !IsOutside() && !IsFloating();
	if (bGravity != bCrewRagdollGravity)
	{
		bCrewRagdollGravity = bGravity;
		Mesh->SetEnableGravity(bGravity);
	}

	// Carried: posed over the shoulder, the limbs dangling (no leash). Not switched while blending out (waking)
	const bool bCarried = GetCrewCarrierHere() != nullptr;
	if (bCarried != bCrewCarryPose && CrewRagdollBlendOut <= 0.0f)
	{
		SetCrewCarryPose(bCarried);
	}

	// V5 poses: inside asleep (tight, damped), outside a slow zero-g drift (arms up, spin capped), carried limbs dangling
	{
		using TTMCrewBodyLocal::ECrewRagdollProfile;
		const ECrewRagdollProfile Want = bCrewCarryPose ? ECrewRagdollProfile::Carried : (bGravity ? ECrewRagdollProfile::Inside : ECrewRagdollProfile::Outside);
		if (CrewRagdollProfile != static_cast<uint8>(Want))
		{
			ApplyCrewRagdollProfile(static_cast<uint8>(Want));
		}
	}

	// The owner's camera: off the head bone, inside the capsule
	UpdateCrewCamera(CameraWeight, DeltaTime);

	if (bCrewCarryPose)
	{
		bCrewRagdollKneeling = false;
		TickCrewCarryPose(DeltaTime);
		return;
	}

	if (bGravity && CrewRagdollBlendOut <= 0.0f)
	{
		TickCrewRagdollRighting(DeltaTime);
	}
	else
	{
		// No righting (outside, no gravity, blending out): the righting tick no longer clears the kneel, so clear it here,
		// else a body that went outside kneeling could never force-sleep (R2 review)
		bCrewRagdollKneeling = false;
	}

	// The leash: the pelvis follows the capsule (lying: near its bottom; floating: its centre)
	FBodyInstance* Pelvis = Mesh->GetBodyInstance(RagdollLeashBone);
	if (!Pelvis || !Pelvis->IsInstanceSimulatingPhysics())
	{
		return;
	}
	FVector Target = Capsule->GetComponentLocation();
	if (GetCrewCarrierHere() == nullptr && !IsOutside() && !IsFloating())
	{
		Target -= -GetGravityDirection() * (Capsule->GetScaledCapsuleHalfHeight() - TTMCrewBodyLocal::TTMCrewBodyPelvisRestCm);
	}
	const FVector TargetVelocity = bCrewLeashTargetValid ? (Target - CrewLeashLastTarget) / DeltaTime : FVector::ZeroVector;
	CrewLeashLastTarget = Target;
	bCrewLeashTargetValid = true;

	const FVector Pos = Pelvis->GetUnrealWorldTransform().GetLocation();
	const FVector Offset = Target - Pos;
	// At rest (lying still, the capsule still): no force, so the bodies can sleep. A capsule move (a jolt, a carry, a pull)
	// or the pelvis knocked off its rest spot wakes it.
	using namespace TTMCrewBodyLocal;
	const bool bTargetStill = TargetVelocity.SizeSquared() < FMath::Square(TTMCrewBodyLeashStillTargetCmS);
	CrewLeashTargetStillSeconds = bTargetStill ? CrewLeashTargetStillSeconds + DeltaTime : 0.0f;
	// V5 settle: lying inside with the capsule still, the bones' damping ramps up (in eighths, by the capsule's still clock,
	// so the pace is the same at any frame rate); any capsule move puts it back
	const bool bLyingInside = bGravity && GetCrewCarrierHere() == nullptr;
	{
		// Not while the righting still works on it (kneeling or face down): damping 15 held the roll to a crawl, and an arm
		// propped the body at front Z -0.32 until the test called it at rest
		const float Ramp = bLyingInside && bTargetStill && !bCrewRagdollKneeling
			? FMath::Clamp((CrewLeashTargetStillSeconds - RagdollSettleDelaySeconds) / FMath::Max(RagdollSettleRampSeconds, 0.05f), 0.0f, 1.0f) : 0.0f;
		ApplyCrewRagdollSettle(FMath::RoundToFloat(Ramp * 8.0f) / 8.0f);
	}
	// The fastest bone, for both sleeps (only while the capsule is still: that is when either can happen)
	float MaxBoneSpeed = 0.0f;
	if (bTargetStill)
	{
		for (const FBodyInstance* Body : Mesh->Bodies)
		{
			if (Body && Body->IsValidBodyInstance() && Body->IsInstanceSimulatingPhysics())
			{
				MaxBoneSpeed = FMath::Max(MaxBoneSpeed, static_cast<float>(Body->GetUnrealWorldVelocity().Size()));
			}
		}
	}
	if (bCrewLeashResting)
	{
		if (bTargetStill && FVector::DistSquared(Offset, CrewLeashRestOffset) < FMath::Square(TTMCrewBodyLeashWakeOffsetCm))
		{
			return;
		}
		bCrewLeashResting = false;
		CrewLeashStillSeconds = 0.0f;
		Mesh->WakeAllRigidBodies();
	}
	if (bTargetStill && Pelvis->GetUnrealWorldVelocity().SizeSquared() < FMath::Square(TTMCrewBodyLeashStillPelvisCmS)
		&& MaxBoneSpeed <= RagdollForceSleepMaxBoneCmS && !bCrewRagdollKneeling)
	{
		CrewLeashStillSeconds += DeltaTime;
		if (CrewLeashStillSeconds >= TTMCrewBodyLeashStillSeconds)
		{
			bCrewLeashResting = true;
			CrewLeashRestOffset = Offset;
			Mesh->PutAllRigidBodiesToSleep();
			return;
		}
	}
	else
	{
		CrewLeashStillSeconds = 0.0f;
	}
	if (CrewLeashTargetStillSeconds >= RagdollForceSleepSeconds)
	{
		// Lying against something (luggage, a wall) the pelvis may never come to rest on the leash: the capsule has been
		// still long enough, so once the settle has every bone slow, sleep anyway (it stays asleep until the capsule moves)
		if (MaxBoneSpeed <= RagdollForceSleepMaxBoneCmS && !bCrewRagdollKneeling)
		{
			UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s ragdoll forced to sleep (capsule still %.1f s, fastest bone %.0f cm/s, pelvis %.0f cm off its spot)."),
				*GetNameSafe(CharacterOwner), CrewLeashTargetStillSeconds, MaxBoneSpeed, Offset.Size());
			bCrewLeashResting = true;
			CrewLeashRestOffset = Offset;
			Mesh->PutAllRigidBodiesToSleep();
			return;
		}
	}

	if (Offset.SizeSquared() > FMath::Square(RagdollSnapDistanceCm))
	{
		// Too far (a teleport, a set-down, the carry start): move the whole ragdoll over
		for (FBodyInstance* Body : Mesh->Bodies)
		{
			if (Body && Body->IsValidBodyInstance())
			{
				FTransform T = Body->GetUnrealWorldTransform();
				T.AddToTranslation(Offset);
				Body->SetBodyTransform(T, ETeleportType::TeleportPhysics);
				Body->SetLinearVelocity(TargetVelocity, false);
			}
		}
		return;
	}
	const float K = RagdollLeashStiffness;
	const float C = 2.0f * RagdollLeashDampingRatio * FMath::Sqrt(K);
	// Lying inside, the spring pulls only past the slack (the body lies where it fell; the damping still follows a moving
	// capsule). Floating, it pulls to the capsule's centre as before
	const float OffsetCm = static_cast<float>(Offset.Size());
	const float Slack = bLyingInside ? RagdollLeashSlackCm : 0.0f;
	FVector Pull = OffsetCm > Slack && OffsetCm > KINDA_SMALL_NUMBER ? Offset * ((OffsetCm - Slack) / OffsetCm) : FVector::ZeroVector;
	if (bLyingInside && RagdollKneelPushAccel > 0.0f)
	{
		// The slack is across the floor only: hips above their rest height are always pulled down (never pushed up), so a
		// body cannot rest kneeling on the leash's slack
		const FVector Rise = -GetGravityDirection();
		const float Above = static_cast<float>(-FVector::DotProduct(Offset, Rise));
		const FVector Flat = FVector::VectorPlaneProject(Pull, Rise);
		Pull = Flat - Rise * FMath::Max(Above, 0.0f);
	}
	const FVector Accel = (Pull * K + (TargetVelocity - Pelvis->GetUnrealWorldVelocity()) * C).GetClampedToMaxSize(TTMCrewBodyLocal::TTMCrewBodyLeashMaxAccel);
	Pelvis->AddForce(Accel, true, true);
}

// ---------------------------------------------------------------------------------------------------------------------
// Every machine: the V5 ragdoll poses (cosmetic: the mesh only, never the capsule or anything that replicates)

void UToTheMoonCharacterMovementComponent::ApplyCrewRagdollLimits()
{
	using namespace TTMCrewBodyLocal;
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	// Only ever tightened (min of the asset's and the knob's), so this is the same every time the ragdoll comes on
	int32 Joints = 0;
	int32 Changed = 0;
	for (FConstraintInstance* C : Mesh->Constraints)
	{
		if (!C)
		{
			continue;
		}
		const FName Bone = C->GetChildBoneName();
		const FName Parent = C->GetParentBoneName();
		const FTTMCrewBodyHinge* Hinge = nullptr;
		for (const FTTMCrewBodyHinge& Each : TTMCrewBodyHinges)
		{
			Hinge = (Bone == FName(Each.Child) && Parent == FName(Each.Parent)) ? &Each : Hinge;
		}
		bool bAny = false;
		if (Hinge)
		{
			// The bend axis is the asset's widest (Twist on PA_Mannequin's four, editor-operator); the other two are held
			// nearly still. The asset's frames are turned about 60 deg, so the symmetric limit already bends one way
			const float Limits[3] = {
				TTMCrewBodyAxisLimit(C->GetAngularSwing1Motion(), C->GetAngularSwing1Limit()),
				TTMCrewBodyAxisLimit(C->GetAngularSwing2Motion(), C->GetAngularSwing2Limit()),
				TTMCrewBodyAxisLimit(C->GetAngularTwistMotion(), C->GetAngularTwistLimit()) };
			int32 BendAxis = 0;
			for (int32 Axis = 1; Axis < 3; ++Axis)
			{
				BendAxis = Limits[Axis] > Limits[BendAxis] ? Axis : BendAxis;
			}
			const float BendCap = (Hinge->bElbow ? RagdollElbowRangeDeg : RagdollHingeRangeDeg) * 0.5f;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				bAny |= TTMCrewBodyCapAxis(*C, Axis, Axis == BendAxis ? BendCap : RagdollHingeSideLimitDeg);
			}
		}
		else if (TTMCrewBodyBoneIn(Bone, TTMCrewBodyNeckBones) || TTMCrewBodyBoneIn(Bone, TTMCrewBodySpineBones))
		{
			const float Cap = TTMCrewBodyBoneIn(Bone, TTMCrewBodyNeckBones) ? RagdollNeckLimitDeg : RagdollSpineLimitDeg;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				bAny |= TTMCrewBodyCapAxis(*C, Axis, Cap);
			}
		}
		else
		{
			continue;
		}
		++Joints;
		Changed += bAny ? 1 : 0;
		if (bAny)
		{
			UE_LOG(LogCargoPhysics, Verbose, TEXT("[CrewBody] %s joint %s limits now swing1 %.0f swing2 %.0f twist %.0f."), *GetNameSafe(CharacterOwner),
				*Bone.ToString(), C->GetAngularSwing1Limit(), C->GetAngularSwing2Limit(), C->GetAngularTwistLimit());
		}
	}
	if (Changed > 0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s ragdoll limits: %d of %d knee, elbow, neck and spine joints tightened."),
			*GetNameSafe(CharacterOwner), Changed, Joints);
	}
}

bool UToTheMoonCharacterMovementComponent::ApplyCrewRagdollLyingStart()
{
	// The reference pose (standing, arms out and down) laid on its back where the leash wants the pelvis, its feet toward
	// the side a fall goes (ApplyCrewRagdollFallKick's direction, so it lies about as everyone else saw it fall)
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	const UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	const USkinnedAsset* Asset = Mesh ? Mesh->GetSkinnedAsset() : nullptr;
	const int32 PelvisIndex = Mesh ? Mesh->GetBoneIndex(RagdollLeashBone) : INDEX_NONE;
	UWorld* LieWorld = GetWorld();
	if (!Mesh || !Capsule || !Asset || PelvisIndex == INDEX_NONE || !LieWorld)
	{
		return false;
	}
	const FReferenceSkeleton& RefSkeleton = Asset->GetRefSkeleton();
	const TArray<FTransform>& LocalRef = RefSkeleton.GetRefBonePose();
	TArray<FTransform> ComponentRef;
	ComponentRef.SetNum(LocalRef.Num());
	for (int32 Bone = 0; Bone < LocalRef.Num(); ++Bone)
	{
		const int32 Parent = RefSkeleton.GetParentIndex(Bone);
		ComponentRef[Bone] = Parent == INDEX_NONE ? LocalRef[Bone] : LocalRef[Bone] * ComponentRef[Parent];
	}
	if (!ComponentRef.IsValidIndex(PelvisIndex))
	{
		return false;
	}
	// The arms down by the sides (the reference pose holds them out, 150 cm across: a body by a wall had no room to lie):
	// each arm turned about its shoulder, in the plane of the body, to hang TTMCrewBodyLieArmOutDeg out from straight down
	static const FName LieArmBones[] = { TEXT("upperarm_l"), TEXT("upperarm_r") };
	static const FName LieHandBones[] = { TEXT("hand_l"), TEXT("hand_r") };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 ArmIndex = RefSkeleton.FindBoneIndex(LieArmBones[Side]);
		const int32 HandIndex = RefSkeleton.FindBoneIndex(LieHandBones[Side]);
		if (!ComponentRef.IsValidIndex(ArmIndex) || !ComponentRef.IsValidIndex(HandIndex))
		{
			continue;
		}
		const FVector Shoulder = ComponentRef[ArmIndex].GetLocation();
		const FVector ToHand = ComponentRef[HandIndex].GetLocation() - Shoulder;
		const FVector InPlane = FVector(ToHand.X, 0.0f, ToHand.Z).GetSafeNormal();
		const float OutRad = FMath::DegreesToRadians(TTMCrewBodyLocal::TTMCrewBodyLieArmOutDeg);
		const FVector Hang = FVector(FMath::Sign(ToHand.X) * FMath::Sin(OutRad), 0.0f, -FMath::Cos(OutRad));
		if (InPlane.IsNearlyZero())
		{
			continue;
		}
		const FQuat ArmTurn = FQuat::FindBetweenNormals(InPlane, Hang);
		for (int32 Bone = 0; Bone < ComponentRef.Num(); ++Bone)
		{
			int32 Up2 = Bone;
			while (Up2 != INDEX_NONE && Up2 != ArmIndex)
			{
				Up2 = RefSkeleton.GetParentIndex(Up2);
			}
			if (Up2 == ArmIndex)
			{
				const FTransform Was = ComponentRef[Bone];
				ComponentRef[Bone] = FTransform(ArmTurn * Was.GetRotation(), Shoulder + ArmTurn.RotateVector(Was.GetLocation() - Shoulder), Was.GetScale3D());
			}
		}
	}
	const FTransform MeshTM = Mesh->GetComponentTransform();
	const FVector Up = -GetGravityDirection();
	const FVector Forward = FVector::VectorPlaneProject(CharacterOwner->GetActorForwardVector(), Up).GetSafeNormal();
	const FVector Dir = Forward.RotateAngleAxis(FMath::Clamp(RagdollFallSideDeg, -90.0f, 90.0f), Up);
	if (Forward.IsNearlyZero() || Dir.IsNearlyZero())
	{
		return false;
	}
	const FVector PelvisNow = (ComponentRef[PelvisIndex] * MeshTM).GetLocation();
	const FVector PelvisLying = Capsule->GetComponentLocation() - Up * (Capsule->GetScaledCapsuleHalfHeight() - TTMCrewBodyLocal::TTMCrewBodyPelvisRestCm);
	// Room to lie: from the pelvis to the head, the hands and the feet of the laid pose, a little above the floor, clear of
	// world geometry (what the ragdoll collides with). Feet toward Dir first, then turned a half, a quarter, three quarters
	// (a body against a wall would start inside it and shake there: watcher, a foot at 200-250 cm/s for 4 s)
	static const FName LieEndBones[] = { TEXT("head"), TEXT("hand_l"), TEXT("hand_r"), TEXT("foot_l"), TEXT("foot_r") };
	const FQuat Stand = FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat();
	FCollisionQueryParams LieParams(SCENE_QUERY_STAT(CrewRagdollLyingStart), false, CharacterOwner);
	FCollisionObjectQueryParams LieObjects;
	LieObjects.AddObjectTypesToQuery(ECC_WorldStatic);
	LieObjects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FVector LieLift = Up * TTMCrewBodyLocal::TTMCrewBodyLieTraceLiftCm;
	const FCollisionShape LieSphere = FCollisionShape::MakeSphere(TTMCrewBodyLocal::TTMCrewBodyLieTraceRadiusCm);
	// The server's body lies near the capsule, not on it (25-50 cm off, the way it fell), so by a wall or a seat bank the
	// capsule's own spot can have no room in any of the four turns (V5 watcher: 5 of 12 late copies fell from the crouch and
	// sat up). Try eight turns, then the pelvis moved up to the leash slack along and across the body, nearest first
	const float LieTurnsDeg[] = { 0.0f, 180.0f, 90.0f, -90.0f, 45.0f, -45.0f, 135.0f, -135.0f };
	const float LieShiftMaxCm = FMath::Min(TTMCrewBodyLocal::TTMCrewBodyLieShiftMaxCm, RagdollLeashSlackCm);
	const float LieShiftsCm[] = { 0.0f, LieShiftMaxCm * 0.5f, LieShiftMaxCm };
	FQuat Turn = FQuat::Identity;
	FVector LiePelvis = PelvisLying;
	int32 TurnTry = -1;
	float ShiftUsed = 0.0f;
	int32 Tries = 0;
	FString LieBlocks;
	for (int32 ShiftStep = 0; ShiftStep < UE_ARRAY_COUNT(LieShiftsCm) && TurnTry < 0; ++ShiftStep)
	{
		const float ShiftCm = LieShiftsCm[ShiftStep];
		if (ShiftStep > 0 && ShiftCm < 1.0f)
		{
			break;
		}
		for (int32 Try = 0; Try < UE_ARRAY_COUNT(LieTurnsDeg) && TurnTry < 0; ++Try)
		{
			const FVector TryDir = Dir.RotateAngleAxis(LieTurnsDeg[Try], Up);
			const FVector TrySide = FVector::CrossProduct(Up, TryDir);
			const FQuat TryTurn = FRotationMatrix::MakeFromXZ(Up, -TryDir).ToQuat() * Stand.Inverse();
			const FVector Shifts[] = { TryDir, -TryDir, TrySide, -TrySide };
			for (int32 ShiftDir = 0; ShiftDir < (ShiftStep == 0 ? 1 : 4) && TurnTry < 0; ++ShiftDir)
			{
				++Tries;
				const FVector TryPelvis = PelvisLying + Shifts[ShiftDir] * ShiftCm;
				bool bClear = true;
				if (ShiftStep > 0)
				{
					// The moved pelvis must be clear, and not through a wall from the capsule's spot (a start inside, as on a
					// door threshold, does not count: that is what the move gets it out of)
					FHitResult MoveHit;
					const bool bMoveBlocked = LieWorld->SweepSingleByObjectType(MoveHit, PelvisLying + LieLift, TryPelvis + LieLift, FQuat::Identity,
						LieObjects, LieSphere, LieParams) && !MoveHit.bStartPenetrating;
					bClear = !bMoveBlocked && !LieWorld->OverlapAnyTestByObjectType(TryPelvis + LieLift, FQuat::Identity, LieObjects, LieSphere, LieParams);
				}
				for (const FName& EndBone : LieEndBones)
				{
					if (!bClear)
					{
						break;
					}
					const int32 EndIndex = Mesh->GetBoneIndex(EndBone);
					if (EndIndex == INDEX_NONE || !ComponentRef.IsValidIndex(EndIndex))
					{
						continue;
					}
					const FVector End = TryPelvis + TryTurn.RotateVector((ComponentRef[EndIndex] * MeshTM).GetLocation() - PelvisNow);
					FHitResult LieHit;
					if (LieWorld->SweepSingleByObjectType(LieHit, TryPelvis + LieLift, End + LieLift, FQuat::Identity, LieObjects, LieSphere, LieParams))
					{
						bClear = false;
						if (ShiftStep == 0)
						{
							LieBlocks += FString::Printf(TEXT(" [%.0f %s: %s at %.0f cm%s]"), LieTurnsDeg[Try], *EndBone.ToString(), *GetNameSafe(LieHit.GetActor()),
								LieHit.Distance, LieHit.bStartPenetrating ? TEXT(", starts inside") : TEXT(""));
						}
					}
				}
				if (bClear)
				{
					Turn = TryTurn;
					TurnTry = Try;
					LiePelvis = TryPelvis;
					ShiftUsed = ShiftCm;
				}
			}
		}
	}
	if (TurnTry < 0)
	{
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: already down when first seen here, no room to lay it out (%d tries, moves up to %.0f cm): it falls instead.%s"),
			*GetNameSafe(CharacterOwner), Tries, LieShiftMaxCm, *LieBlocks);
		return false;
	}
	int32 Laid = 0;
	for (FBodyInstance* Body : Mesh->Bodies)
	{
		if (!Body || !Body->IsValidBodyInstance() || !ComponentRef.IsValidIndex(Body->InstanceBoneIndex))
		{
			continue;
		}
		const FTransform Standing = ComponentRef[Body->InstanceBoneIndex] * MeshTM;
		const FTransform Lying(Turn * Standing.GetRotation(), LiePelvis + Turn.RotateVector(Standing.GetLocation() - PelvisNow), Standing.GetScale3D());
		Body->SetBodyTransform(Lying, ETeleportType::TeleportPhysics);
		Body->SetLinearVelocity(FVector::ZeroVector, false);
		Body->SetAngularVelocityInRadians(FVector::ZeroVector, false);
		++Laid;
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: already down when first seen here: %d bodies laid out on the back (no fall), turn %.0f deg, pelvis moved %.0f cm (%d tries)."),
		*GetNameSafe(CharacterOwner), Laid, LieTurnsDeg[TurnTry], ShiftUsed, Tries);
	return Laid > 0;
}

void UToTheMoonCharacterMovementComponent::ApplyCrewRagdollFallKick()
{
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	if (!Mesh || (RagdollFallSweepCmS <= 0.0f && RagdollFallBackCmS <= 0.0f))
	{
		return;
	}
	// One fixed side, so each player sees a body go down the same way. Never seed this from GetTypeHash(GetFName()):
	// that is the name's index in this process's name table (server and client differed by 40 deg; Docs/Gotchas.md)
	const FVector Up = -GetGravityDirection();
	float SideDeg = FMath::Clamp(RagdollFallSideDeg, -90.0f, 90.0f);
#if !UE_BUILD_SHIPPING
	const float ForcedSideDeg = TTMCrewBodyLocal::CVarCrewBodyFallSideDeg.GetValueOnGameThread();
	SideDeg = FMath::Abs(ForcedSideDeg) <= 90.0f ? ForcedSideDeg : SideDeg;
#endif
	const FVector Forward = FVector::VectorPlaneProject(CharacterOwner->GetActorForwardVector(), Up).GetSafeNormal();
	const FVector Dir = Forward.RotateAngleAxis(SideDeg, Up);
	const FName PelvisBone = RagdollLeashBone;
	static const FName ThighL(TEXT("thigh_l"));
	static const FName ThighR(TEXT("thigh_r"));
	int32 Legs = 0;
	int32 Upper = 0;
	for (FBodyInstance* Body : Mesh->Bodies)
	{
		const FName Bone = Body && Body->BodySetup.IsValid() ? Body->BodySetup->BoneName : NAME_None;
		if (Bone == NAME_None || Bone == PelvisBone || !Body->IsInstanceSimulatingPhysics())
		{
			continue;
		}
		const bool bLeg = Bone == ThighL || Bone == ThighR || Mesh->BoneIsChildOf(Bone, ThighL) || Mesh->BoneIsChildOf(Bone, ThighR);
		if (bLeg)
		{
			Body->SetLinearVelocity(Dir * RagdollFallSweepCmS, true);
			++Legs;
		}
		else if (Mesh->BoneIsChildOf(Bone, PelvisBone))
		{
			Body->SetLinearVelocity(-Dir * RagdollFallBackCmS, true);
			++Upper;
		}
	}
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s falls back (%.0f deg to the side): %d leg and %d upper bodies kicked."),
		*GetNameSafe(CharacterOwner), SideDeg, Legs, Upper);
}

void UToTheMoonCharacterMovementComponent::TickCrewRagdollRighting(float DeltaTime)
{
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	const UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	CrewRagdollFallSeconds += DeltaTime;
	bCrewRagdollKneeling = false;
	// Kneeling: the leg joints get an orientation drive toward the reference pose (Manny's A-pose, legs nearly straight),
	// so the legs unfold out from under the hips; off again (the inside profile's damping only) once not kneeling
	auto SetKneelLegDrive = [this, Mesh](bool bOn)
	{
		if (!Mesh || bOn == bCrewKneelLegDrive)
		{
			return;
		}
		bCrewKneelLegDrive = bOn;
		for (FConstraintInstance* C : Mesh->Constraints)
		{
			if (C && TTMCrewBodyLocal::TTMCrewBodyBoneIn(C->GetChildBoneName(), TTMCrewBodyLocal::TTMCrewBodyKneelLegBones))
			{
				C->SetAngularDriveMode(EAngularDriveMode::SLERP);
				C->SetOrientationDriveSLERP(bOn);
				C->SetAngularOrientationTarget(FQuat::Identity);
				C->SetAngularVelocityDriveSLERP(bOn || RagdollJointDamping > 0.0f);
				C->SetAngularDriveParams(bOn ? RagdollKneelLegDriveStiffness : 0.0f, bOn ? RagdollKneelLegDriveDamping : RagdollJointDamping, 0.0f);
			}
		}
		UE_LOG(LogCargoPhysics, Verbose, TEXT("[CrewBody] %s kneeling: leg drive %s."), *GetNameSafe(CharacterOwner), bOn ? TEXT("on") : TEXT("off"));
	};
	if (!Mesh || !Capsule || CrewRagdollFallSeconds > RagdollRightingSeconds)
	{
		SetKneelLegDrive(false);
		return;
	}
	static const FName PelvisName(TEXT("pelvis"));
	static const FName HeadName(TEXT("head"));
	static const FName ThighLName(TEXT("thigh_l"));
	static const FName ThighRName(TEXT("thigh_r"));
	if (Mesh->GetBoneIndex(PelvisName) == INDEX_NONE || Mesh->GetBoneIndex(HeadName) == INDEX_NONE || Mesh->GetBoneIndex(ThighLName) == INDEX_NONE
		|| Mesh->GetBoneIndex(ThighRName) == INDEX_NONE)
	{
		return;
	}
	// The body's front from its hips and head (the same as the settle test's), its long axis, and the end-pose test:
	// kneeling (the hips high off the floor, or the head below the hips) is the knee-chest slump a sprint can end in
	const FVector Up = -GetGravityDirection();
	const FVector Pelvis = Mesh->GetSocketLocation(PelvisName);
	const FVector Head = Mesh->GetSocketLocation(HeadName);
	const FVector Long = (Head - Pelvis).GetSafeNormal();
	const FVector Right = Mesh->GetSocketLocation(ThighRName) - Mesh->GetSocketLocation(ThighLName);
	const FVector Front = FVector::CrossProduct(Right, Long).GetSafeNormal();
	const float Floor = static_cast<float>(FVector::DotProduct(Capsule->GetComponentLocation(), Up)) - Capsule->GetScaledCapsuleHalfHeight();
	const float PelvisUp = static_cast<float>(FVector::DotProduct(Pelvis, Up)) - Floor;
	const float HeadBelow = static_cast<float>(FVector::DotProduct(Pelvis - Head, Up));
	const bool bFaceDown = !Long.IsNearlyZero() && FVector::DotProduct(Front, Up) < RagdollRightingBelowZ;
	// Only once the fall is over (the first half second is the fall itself, hips and head go everywhere)
	bool bKneel = CrewRagdollFallSeconds > TTMCrewBodyLocal::TTMCrewBodyKneelCheckAfterSeconds
		&& (PelvisUp > RagdollKneelPelvisCm || HeadBelow > RagdollKneelHeadBelowCm);
	bKneel &= RagdollKneelPushAccel > 0.0f;
	CrewRagdollFaceDownSeconds = bFaceDown ? CrewRagdollFaceDownSeconds + DeltaTime : 0.0f;
	CrewRagdollKneelSeconds = bKneel ? CrewRagdollKneelSeconds + DeltaTime : 0.0f;
	SetKneelLegDrive(bKneel && RagdollKneelLegDriveStiffness > 0.0f);
	if (!bFaceDown && !bKneel)
	{
		return;
	}
	// Kneeling or face down: no sleep (both sleeps test this). Face down used to be allowed to sleep, and the forced sleep
	// then put the body back to sleep in the same tick this woke it, so the roll never ran (crewfall at -30 deg: 29
	// "forced to sleep" lines in a row, the body left at front Z -0.32; Docs/Gotchas.md)
	bCrewRagdollKneeling = bKneel || bFaceDown;
	if (bCrewLeashResting)
	{
		bCrewLeashResting = false;
		CrewLeashStillSeconds = 0.0f;
		Mesh->WakeAllRigidBodies();
	}
	// Face down: roll about the long axis the way that lifts the front soonest. Kneeling: the hips are pressed down, and
	// when the head is below them (the knee-chest slump) also pushed sideways along the hip line, toward the capsule so
	// the leash helps rather than fights, so the body tips onto its side. An ease over, not a shove
	const float Lift = static_cast<float>(FVector::DotProduct(FVector::CrossProduct(Long, Front), Up));
	// The roll grows the longer the body stays face down (an arm or the floor's friction can hold the first push), up to x3
	const float RollGrow = 1.0f + FMath::Min(CrewRagdollFaceDownSeconds * TTMCrewBodyLocal::TTMCrewBodyRightingGrowPerS, 2.0f);
	const FVector RollAccel = bFaceDown ? Long * (Lift >= 0.0f ? 1.0f : -1.0f) * RagdollRightingAccel * RollGrow : FVector::ZeroVector;
	FVector Side = FVector::VectorPlaneProject(Right, Up).GetSafeNormal();
	const FVector FromCapsule = FVector::VectorPlaneProject(Pelvis - Capsule->GetComponentLocation(), Up);
	Side *= FVector::DotProduct(FromCapsule, Side) <= 0.0 ? 1.0f : -1.0f;
	const float SideShare = HeadBelow > 0.0f ? 1.0f : 0.0f;
	const FVector HipAccel = bKneel ? (Side * SideShare - Up * 0.5f) * RagdollKneelPushAccel : FVector::ZeroVector;
	// The safety net: still kneeling RagdollKneelTipAfterSeconds on (the legs folded under, the hips propped on the
	// heels), the whole body is tipped over as one piece, its front turned toward the capsule's side, until it lies; still
	// face down that long (an arm pinned under the chest holds the torso's roll), the whole body is turned face up a bit
	const bool bTipKneel = bKneel && CrewRagdollKneelSeconds > RagdollKneelTipAfterSeconds;
	const bool bTipFace = !bKneel && bFaceDown && CrewRagdollFaceDownSeconds > RagdollKneelTipAfterSeconds;
	const FVector TipAxis = RagdollKneelTipAccel <= 0.0f ? FVector::ZeroVector
		: bTipKneel ? FVector::CrossProduct(Front, Side).GetSafeNormal()
		: bTipFace ? FVector::CrossProduct(Front, Up).GetSafeNormal() : FVector::ZeroVector;
	const FVector TipSpin = TipAxis * RagdollKneelTipAccel;
	for (FBodyInstance* Body : Mesh->Bodies)
	{
		const FName Bone = Body && Body->BodySetup.IsValid() ? Body->BodySetup->BoneName : NAME_None;
		if (Bone == NAME_None || !Body->IsInstanceSimulatingPhysics())
		{
			continue;
		}
		const bool bThigh = Bone == ThighLName || Bone == ThighRName;
		const bool bLeg = bThigh || Mesh->BoneIsChildOf(Bone, ThighLName) || Mesh->BoneIsChildOf(Bone, ThighRName);
		if (Bone == PelvisName || bThigh)
		{
			Body->AddForce(HipAccel, true, true);
		}
		if (!RollAccel.IsZero() && (Bone == PelvisName || (!bLeg && Mesh->BoneIsChildOf(Bone, PelvisName))))
		{
			Body->AddTorqueInRadians(RollAccel, true, true);
		}
		if (!TipAxis.IsZero())
		{
			// A rigid turn about the hips: each body's own spin plus the push its distance from the hips needs
			const FVector Arm = Body->GetUnrealWorldTransform().GetLocation() - Pelvis;
			Body->AddTorqueInRadians(TipSpin, true, true);
			Body->AddForce(FVector::CrossProduct(TipSpin, Arm), true, true);
		}
	}
}

float UToTheMoonCharacterMovementComponent::GetCrewRagdollBoneDamping() const
{
	using TTMCrewBodyLocal::ECrewRagdollProfile;
	const ECrewRagdollProfile Profile = static_cast<ECrewRagdollProfile>(CrewRagdollProfile);
	return Profile == ECrewRagdollProfile::Carried ? CarryLimbAngularDamping
		: (Profile == ECrewRagdollProfile::Outside ? OutsideAngularDamping : RagdollAngularDamping);
}

void UToTheMoonCharacterMovementComponent::ApplyCrewRagdollSettle(float Alpha)
{
	using namespace TTMCrewBodyLocal;
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	const bool bAlphaChanged = Alpha != CrewSettleApplied;
	if (!bAlphaChanged && Alpha <= 0.0f)
	{
		return;
	}
	CrewSettleApplied = Alpha;
	const float BoneDamping = GetCrewRagdollBoneDamping();
	for (FBodyInstance* Body : Mesh->Bodies)
	{
		if (!Body || !Body->IsValidBodyInstance() || !Body->BodySetup.IsValid())
		{
			continue;
		}
		const FName Bone = Body->BodySetup->BoneName;
		// A tip (hand, forearm, head) resting on the body's own hips, thighs or shoulders slides down them at about
		// g sin(slope) / damping, which angular damping cannot stop: while it touches a body that is not its own limb
		// (not its parent, grandparent or child) it gets RagdollSettleTipLinearDamping. Only then: a tip still hanging
		// in the air with it would fall in slow motion (V5 fix 1, all tips: a blackout hand fell at 40 cm/s for 0.8 s).
		const bool bTip = Alpha > 0.0f && RagdollSettleTipLinearDamping > RagdollSettleLinearDamping && TTMCrewBodyBoneIn(Bone, TTMCrewBodySettleTipBones);
		if (!bAlphaChanged && !bTip)
		{
			continue;
		}
		bool bTipResting = false;
		if (bTip)
		{
			const FName Parent = Mesh->GetParentBone(Bone);
			const FName GrandParent = Parent.IsNone() ? NAME_None : Mesh->GetParentBone(Parent);
			const FBox TipBox = Body->GetBodyBounds().ExpandBy(TTMCrewBodySettleTipTouchCm);
			for (FBodyInstance* Other : Mesh->Bodies)
			{
				if (!Other || Other == Body || !Other->IsValidBodyInstance() || !Other->BodySetup.IsValid())
				{
					continue;
				}
				const FName OtherBone = Other->BodySetup->BoneName;
				if (OtherBone == Parent || OtherBone == GrandParent || Mesh->GetParentBone(OtherBone) == Bone)
				{
					continue;
				}
				if (TipBox.Intersect(Other->GetBodyBounds()))
				{
					bTipResting = true;
					break;
				}
			}
		}
		const float AssetLinear = TTMCrewBodyAssetLinearDamping(*Body, 0.0f);
		const float SettleLinear = bTipResting ? RagdollSettleTipLinearDamping : RagdollSettleLinearDamping;
		const float NewLinear = FMath::Lerp(AssetLinear, FMath::Max(AssetLinear, SettleLinear), Alpha);
		const float NewAngular = FMath::Lerp(BoneDamping, FMath::Max(BoneDamping, RagdollSettleAngularDamping), Alpha);
		if (bAlphaChanged || Body->LinearDamping != NewLinear || Body->AngularDamping != NewAngular)
		{
			Body->LinearDamping = NewLinear;
			Body->AngularDamping = NewAngular;
			Body->UpdateDampingProperties();
		}
	}
}

void UToTheMoonCharacterMovementComponent::ApplyCrewRagdollProfile(uint8 InProfile)
{
	using namespace TTMCrewBodyLocal;
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	CrewRagdollProfile = InProfile;
	CrewSettleApplied = 0.0f;
	bCrewKneelLegDrive = false;
	const ECrewRagdollProfile Profile = static_cast<ECrewRagdollProfile>(InProfile);
	const bool bOutside = Profile == ECrewRagdollProfile::Outside;
	const bool bCarried = Profile == ECrewRagdollProfile::Carried;
	const float BoneDamping = bCarried ? CarryLimbAngularDamping : (bOutside ? OutsideAngularDamping : RagdollAngularDamping);
	const float JointDamping = bCarried ? CarryLimbJointDamping : (bOutside ? OutsideJointDamping : RagdollJointDamping);
	// The spin cap outside; the project's normal cap otherwise
	const UPhysicsSettings* Settings = UPhysicsSettings::Get();
	const float MaxSpinRad = FMath::DegreesToRadians(bOutside ? OutsideSpinMaxDegS : (Settings ? Settings->MaxAngularVelocity : 3600.0f));
	for (FBodyInstance* Body : Mesh->Bodies)
	{
		if (!Body || !Body->IsValidBodyInstance())
		{
			continue;
		}
		Body->AngularDamping = BoneDamping;
		// The settle ramp's linear damping off again (the asset's own)
		Body->LinearDamping = TTMCrewBodyLocal::TTMCrewBodyAssetLinearDamping(*Body, Body->LinearDamping);
		Body->UpdateDampingProperties();
		Body->SetMaxAngularVelocityInRadians(MaxSpinRad, false, bOutside);
		if (bOutside)
		{
			// Already spinning faster (a catch, a blowout): down to the cap now, not over the next seconds
			const FVector Spin = Body->GetUnrealWorldAngularVelocityInRadians();
			if (Spin.SizeSquared() > FMath::Square(MaxSpinRad))
			{
				Body->SetAngularVelocityInRadians(Spin.GetSafeNormal() * MaxSpinRad, false, false);
			}
		}
	}
	for (FConstraintInstance* C : Mesh->Constraints)
	{
		if (!C)
		{
			continue;
		}
		const bool bArm = bOutside && TTMCrewBodyBoneIn(C->GetChildBoneName(), TTMCrewBodyFloatArmBones);
		C->SetAngularDriveMode(EAngularDriveMode::SLERP);
		// The velocity drive to zero is the joint's damping; the arms' orientation drive (outside) pulls toward the
		// reference pose (the constraint frames' identity: Manny's A-pose, arms up from the sides)
		C->SetAngularVelocityTarget(FVector::ZeroVector);
		C->SetAngularVelocityDriveSLERP(JointDamping > 0.0f);
		C->SetOrientationDriveSLERP(bArm && OutsideArmDriveStiffness > 0.0f);
		if (bArm)
		{
			C->SetAngularOrientationTarget(FQuat::Identity);
		}
		C->SetAngularDriveParams(bArm ? OutsideArmDriveStiffness : 0.0f, bArm ? OutsideArmDriveDamping : JointDamping, 0.0f);
	}
	static const TCHAR* const ProfileNames[] = { TEXT("none"), TEXT("inside"), TEXT("outside"), TEXT("carried") };
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s ragdoll pose: %s (bone damping %.1f, joint damping %.1f, spin cap %.0f deg/s)."),
		*GetNameSafe(CharacterOwner), ProfileNames[FMath::Min<int32>(InProfile, 3)], BoneDamping, JointDamping, FMath::RadiansToDegrees(MaxSpinRad));
}

// ---------------------------------------------------------------------------------------------------------------------
// Every machine: the carried pose, and the owner's camera while limp

void UToTheMoonCharacterMovementComponent::SetCrewCarryPose(bool bOn)
{
	using namespace TTMCrewBodyLocal;
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	if (!Mesh || bOn == bCrewCarryPose)
	{
		return;
	}
	bCrewCarryPose = bOn;
	bCrewLeashTargetValid = false;
	bCrewLeashResting = false;
	CrewLeashStillSeconds = 0.0f;
	CrewLeashTargetStillSeconds = 0.0f;
	if (bOn)
	{
		// The lift: the mesh goes to the shoulder pose (the pelvis at the carried capsule's centre) at once, and the bones
		// blend from where the ragdoll lies to that pose over CrewLiftBlendSeconds (the physics blend weight 1 -> 0)
		const FTransform PelvisCS = TTMCrewBodyRefBoneCS(Mesh, RagdollLeashBone);
		const FQuat Rot = CrewSavedMeshRelative.GetRotation();
		const FVector Scale = CrewSavedMeshRelative.GetScale3D();
		CrewCarryMeshRelative = FTransform(Rot, CrewCarryPoseOffset - Rot.RotateVector(Scale * PelvisCS.GetLocation()), Scale);
		Mesh->bBlendPhysics = false;
		Mesh->SetRelativeTransform(CrewCarryMeshRelative, false, nullptr, ETeleportType::TeleportPhysics);
		CrewLiftBlendLeft = FMath::Max(CrewLiftBlendSeconds, 0.0f);
		bCrewCarryLimbsLoose = false;
		if (CrewLiftBlendLeft <= 0.0f)
		{
			Mesh->SetAllBodiesSimulatePhysics(false);
			Mesh->SetAllBodiesPhysicsBlendWeight(0.0f);
		}
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s carried pose on (lift blend %.2f s)."), *GetNameSafe(CharacterOwner), CrewLiftBlendLeft);
	}
	else
	{
		// Off the shoulder, still limp: the whole ragdoll again, from the pose it is in (it drops to where the capsule is)
		Mesh->SetAllBodiesSimulatePhysics(true);
		Mesh->bBlendPhysics = true;
		Mesh->SetAllBodiesPhysicsBlendWeight(1.0f);
		Mesh->SetEnableGravity(bCrewRagdollGravity);
		Mesh->WakeAllRigidBodies();
		Mesh->SetAllPhysicsLinearVelocity(Velocity.GetClampedToMaxSize(600.0f));
		Mesh->SetRelativeTransform(CrewSavedMeshRelative, false, nullptr, ETeleportType::None);
		CrewLiftBlendLeft = 0.0f;
		bCrewCarryLimbsLoose = false;
		UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s carried pose off."), *GetNameSafe(CharacterOwner));
	}
}

void UToTheMoonCharacterMovementComponent::TickCrewCarryPose(float DeltaTime)
{
	using namespace TTMCrewBodyLocal;
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	// The crouch's mesh offset (uncrouching on the shoulder, bIsCrouched on other machines) must not move the pose
	if (!Mesh->GetRelativeTransform().Equals(CrewCarryMeshRelative, 0.1f))
	{
		Mesh->SetRelativeTransform(CrewCarryMeshRelative, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (CrewLiftBlendLeft > 0.0f)
	{
		CrewLiftBlendLeft -= DeltaTime;
		if (CrewLiftBlendLeft > 0.0f)
		{
			Mesh->SetAllBodiesPhysicsBlendWeight(TTMCrewBodySmoothStep(CrewLiftBlendLeft / FMath::Max(CrewLiftBlendSeconds, 0.01f)));
			return;
		}
		// On the shoulder: every bone follows the pose (kinematic) this frame; the limbs go loose on the next
		CrewLiftBlendLeft = 0.0f;
		Mesh->SetAllBodiesSimulatePhysics(false);
		Mesh->SetAllBodiesPhysicsBlendWeight(0.0f);
		return;
	}
	if (bCrewCarryLimbsLoose)
	{
		return;
	}
	bCrewCarryLimbsLoose = true;
	const ACharacter* Carrier = GetCrewCarrierHere();
	const FVector CarrierVelocity = Carrier ? Carrier->GetVelocity() : FVector::ZeroVector;
	int32 Loose = 0;
	for (const FName& Limb : CrewCarryLimbBones)
	{
		if (!Mesh->GetBodyInstance(Limb))
		{
			continue;
		}
		// Start the limb where the pose has it (its bodies may still be where the ragdoll lay), then let it dangle
		for (FBodyInstance* Body : Mesh->Bodies)
		{
			const FName BoneName = Body && Body->BodySetup.IsValid() ? Body->BodySetup->BoneName : NAME_None;
			if (BoneName == NAME_None || (BoneName != Limb && !Mesh->BoneIsChildOf(BoneName, Limb)))
			{
				continue;
			}
			const int32 BoneIndex = Mesh->GetBoneIndex(BoneName);
			if (BoneIndex != INDEX_NONE && Body->IsValidBodyInstance())
			{
				Body->SetBodyTransform(Mesh->GetBoneTransform(BoneIndex), ETeleportType::TeleportPhysics);
			}
		}
		Mesh->SetAllBodiesBelowSimulatePhysics(Limb, true, true);
		Mesh->SetAllBodiesBelowPhysicsBlendWeight(Limb, 1.0f, false, true);
		for (FBodyInstance* Body : Mesh->Bodies)
		{
			const FName BoneName = Body && Body->BodySetup.IsValid() ? Body->BodySetup->BoneName : NAME_None;
			if (BoneName != NAME_None && (BoneName == Limb || Mesh->BoneIsChildOf(BoneName, Limb)) && Body->IsInstanceSimulatingPhysics())
			{
				Body->SetLinearVelocity(CarrierVelocity, false);
				++Loose;
			}
		}
	}
	Mesh->SetEnableGravity(bCrewRagdollGravity);
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s on the shoulder, %d limb bodies dangling."), *GetNameSafe(CharacterOwner), Loose);
}

void UToTheMoonCharacterMovementComponent::UpdateCrewCamera(float RagdollWeight, float DeltaTime)
{
	if (!CharacterOwner || !CharacterOwner->IsLocallyControlled())
	{
		ReleaseCrewCamera();
		return;
	}
	UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	UCameraComponent* Camera = CrewCamera.IsValid() ? Cast<UCameraComponent>(CrewCamera.Get()) : CharacterOwner->FindComponentByClass<UCameraComponent>();
	if (!Capsule || !Camera)
	{
		return;
	}
	if (!CrewCamera.IsValid())
	{
		// Off the head bone (it rides the ragdoll's head into the floor otherwise), onto the capsule
		CrewCamera = Camera;
		CrewCameraParent = Camera->GetAttachParent();
		CrewCameraSocket = Camera->GetAttachSocketName();
		CrewCameraRelative = Camera->GetRelativeTransform();
		Camera->AttachToComponent(Capsule, FAttachmentTransformRules::KeepWorldTransform);
	}
	// Where it would be on the head now
	FVector OnHead = Camera->GetComponentLocation();
	if (const USceneComponent* Parent = CrewCameraParent.Get())
	{
		OnHead = (CrewCameraRelative * Parent->GetSocketTransform(CrewCameraSocket)).GetLocation();
	}
	// Inside the capsule (its skin less the margin), so never in the floor or a wall the capsule is clear of
	const FVector Centre = Capsule->GetComponentLocation();
	const FVector Up = Capsule->GetUpVector();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Inner = FMath::Max(Radius - LimpCameraCapsuleMarginCm, 1.0f);
	const float Segment = FMath::Max(HalfHeight - Radius, 0.0f);
	const float Along = FMath::Clamp(static_cast<float>(FVector::DotProduct(OnHead - Centre, Up)), -Segment, Segment);
	const FVector AxisPoint = Centre + Up * Along;
	FVector Held = AxisPoint + (OnHead - AxisPoint).GetClampedToMaxSize(Inner);
	if (GetCrewCarrierHere() == nullptr && bCrewRagdollGravity)
	{
		// Lying: not lower than this above the capsule bottom (the near plane stays off the floor)
		const FVector Rise = -GetGravityDirection();
		const float Bottom = static_cast<float>(FVector::DotProduct(Centre, Rise)) - HalfHeight;
		const float Lowest = FMath::Min(Bottom + LimpCameraMinHeightCm, Bottom + HalfHeight + Inner);
		const float Height = static_cast<float>(FVector::DotProduct(Held, Rise));
		if (Height < Lowest)
		{
			Held += Rise * (Lowest - Height);
		}
	}
	FVector Spot = FMath::Lerp(OnHead, Held, FMath::Clamp(RagdollWeight, 0.0f, 1.0f));
	// A jump (the lift onto the shoulder, the set-down, a correction) is blended, never a cut
	using namespace TTMCrewBodyLocal;
	if (bCrewCameraLastValid && CrewCameraBlendLeft <= 0.0f && FVector::DistSquared(Spot, CrewCameraLastWorld) > FMath::Square(TTMCrewBodyCameraJumpCm))
	{
		CrewCameraBlendLeft = FMath::Max(CrewLiftBlendSeconds, 0.1f);
		CrewCameraBlendFrom = CrewCameraLastWorld;
	}
	if (CrewCameraBlendLeft > 0.0f)
	{
		CrewCameraBlendLeft = FMath::Max(CrewCameraBlendLeft - DeltaTime, 0.0f);
		Spot = FMath::Lerp(Spot, CrewCameraBlendFrom, TTMCrewBodySmoothStep(CrewCameraBlendLeft / FMath::Max(CrewLiftBlendSeconds, 0.1f)));
	}
	if (bCrewCameraLastValid && GetCrewCarrierHere() != nullptr)
	{
		// On the shoulder: rate-limited (the carrier's walking speed plus the knob), so the lift and any jump glide
		const ACharacter* CarrierNow = GetCrewCarrierHere();
		const float MaxStep = (static_cast<float>(CarrierNow->GetVelocity().Size()) + TTMCrewBodyCarryCameraMaxCmS)
			* FMath::Clamp(DeltaTime, 0.0f, TTMCrewBodyCarryCameraMaxFrameS);
		Spot = CrewCameraLastWorld + (Spot - CrewCameraLastWorld).GetClampedToMaxSize(MaxStep);
	}
	Camera->SetWorldLocation(Spot);
	CrewCameraLastWorld = Spot;
	bCrewCameraLastValid = true;
}

void UToTheMoonCharacterMovementComponent::ReleaseCrewCamera()
{
	USceneComponent* Camera = CrewCamera.Get();
	if (!Camera)
	{
		CrewCamera.Reset();
		return;
	}
	if (USceneComponent* Parent = CrewCameraParent.Get())
	{
		Camera->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, CrewCameraSocket);
	}
	Camera->SetRelativeTransform(CrewCameraRelative);
	CrewCamera.Reset();
	CrewCameraParent.Reset();
	bCrewCameraLastValid = false;
	CrewCameraBlendLeft = 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// The carry's end on the owner, the yaw lock

ACharacter* UToTheMoonCharacterMovementComponent::GetCrewCarrierHere() const
{
	ACharacter* Carrier = ReplicatedCrewCarrier;
	return Carrier && CrewEndedCarrier.Get() != Carrier ? Carrier : nullptr;
}

void UToTheMoonCharacterMovementComponent::SetCrewCarryYawLock(bool bLock)
{
	if (!CharacterOwner || bLock == bCrewYawLocked)
	{
		return;
	}
	bCrewYawLocked = bLock;
	if (bLock)
	{
		// The controller's yaw would turn the body on the shoulder with every look (the owner's and the server's copy)
		bCrewSavedUseYaw = CharacterOwner->bUseControllerRotationYaw;
		CharacterOwner->bUseControllerRotationYaw = false;
	}
	else
	{
		CharacterOwner->bUseControllerRotationYaw = bCrewSavedUseYaw;
	}
}

void UToTheMoonCharacterMovementComponent::ClientCrewCarryEnded_Implementation(FVector_NetQuantize10 Location, float Yaw, FVector_NetQuantize10 NewVelocity)
{
	if (!CharacterOwner || CharacterOwner->GetLocalRole() != ROLE_AutonomousProxy)
	{
		return;
	}
	if (ACharacter* Carrier = ReplicatedCrewCarrier)
	{
		CrewEndedCarrier = Carrier;	// the link still says carried; this machine is off the shoulder already
	}
	if (const USceneComponent* Root = CharacterOwner->GetRootComponent())
	{
		const AActor* ParentActor = Root->GetAttachParent() ? Root->GetAttachParent()->GetOwner() : nullptr;
		if (ParentActor && ParentActor->IsA<ACharacter>())
		{
			CharacterOwner->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		}
	}
	if (UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	bCrewCarryApplied = false;
	SetCrewCarryYawLock(false);
	CharacterOwner->SetActorLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	SetMovementMode(MOVE_Falling);
	Velocity = NewVelocity;
	UE_LOG(LogCargoPhysics, Log, TEXT("[CrewBody] %s: off the shoulder at %s, %.0f cm/s (the server's spot)."), *GetNameSafe(CharacterOwner),
		*Location.ToCompactString(), NewVelocity.Size());
}
