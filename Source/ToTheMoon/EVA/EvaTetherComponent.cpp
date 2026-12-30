// Copyright Epic Games, Inc. All Rights Reserved.

#include "EVA/EvaTetherComponent.h"
#include "EVA/EvaTypes.h"
#include "EVA/EvaPhysicsTypes.h"
#include "EVA/EvaGameplayAccess.h"
#include "EVA/EvaMovement.h"
#include "EVA/EvaTetherReel.h"
#include "EVA/EvaSuitComponent.h"
#include "ToTheMoonCharacterMovementComponent.h"
#include "Physics/GrabberComponent.h"
#include "Physics/GrabbableComponent.h"
#include "Flight/ShipNavComponent.h"
#include "Flight/FlightDeckAssets.h"
#include "Company/CompanyTypes.h"
#include "Company/UpgradeFit.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Algo/Reverse.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "Physics/PeoplePullComponent.h"

FOnEvaArrivalSetDown UEvaTetherComponent::OnArrivalSetDown;

namespace TTMEvaTetherLocal
{
	/** Server: limit history kept this long (s); the validation window is at most about 1 s. */
	constexpr double TTMEvaTetherHistorySeconds = 2.0;

	/** The constraint may still use the last reel's D-ring this long after an unclip, on top of SuitGraceSeconds (s). */
	constexpr double TTMEvaTetherUnclipGraceExtraSeconds = 0.6;

	/** The cable ends at the suit's backpack: this far behind and above the capsule centre (cm). */
	constexpr float TTMEvaTetherBackOffsetCm = 25.0f;
	constexpr float TTMEvaTetherBackUpCm = 25.0f;

	/** /Engine/BasicShapes/Cylinder: 100 cm tall and across. */
	constexpr float TTMEvaTetherCylinderSizeCm = 100.0f;

	/** SM_Tether_Segment: 100 cm along +X from its pivot. */
	constexpr float TTMEvaTetherSegmentMeshCm = 100.0f;

	/** The suit's backpack socket the line ends at (+X backward, out of the pack). */
	const FName TTMEvaTetherPointSocket(TEXT("TetherPoint"));

	/** The backpack's jet nozzle (+X backward) and NS_SuitPuff's user parameters (Art/FirstPlayable/README.md "EVA"). */
	const FName TTMEvaTetherPuffSocket(TEXT("Puff"));
	const FName TTMEvaTetherPuffDirectionParam(TEXT("User.Direction"));
	const FName TTMEvaTetherPuffBurstParam(TEXT("User.Burst"));

	/** The puff variants (Art/Audio/README.md: SFX_PuffJet_01..03, a random one each time). */
	constexpr int32 TTMEvaTetherPuffVariants = 3;

	/** The sound for a move one-shot. */
	const TCHAR* TTMEvaTetherMoveSoundName(ETTMEvaMoveSound Sound)
	{
		switch (Sound)
		{
		case ETTMEvaMoveSound::RailGrab: return TEXT("SFX_RailGrab");
		case ETTMEvaMoveSound::GripBreak: return TEXT("SFX_GripBreak");
		case ETTMEvaMoveSound::HullBump: return TEXT("SFX_HullBump");
		case ETTMEvaMoveSound::TetherTwang: return TEXT("SFX_TetherTwang");
		default: return nullptr;
		}
	}

	/** A kept looping sound on Parent: started (spawned once, then Play) while bOn, Stop()ped otherwise. A wave imported
	 *  without Looping just restarts while bOn. */
	void TTMEvaTetherUpdateLoop(TObjectPtr<UAudioComponent>& Slot, bool bOn, const TCHAR* SoundName, USceneComponent* Parent)
	{
		if (!bOn)
		{
			if (Slot && Slot->IsPlaying())
			{
				Slot->Stop();
			}
			return;
		}
		if (Slot && Slot->IsPlaying())
		{
			return;
		}
		if (!Slot && Parent)
		{
			if (USoundBase* Sound = TTMEva::LoadEvaSfx(SoundName))
			{
				Slot = UGameplayStatics::SpawnSoundAttached(Sound, Parent, NAME_None, FVector::ZeroVector, EAttachLocation::SnapToTarget,
					/*bStopWhenAttachedToDestroyed*/ true, 1.0f, 1.0f, 0.0f, nullptr, nullptr, /*bAutoDestroy*/ false);
			}
			return;
		}
		if (Slot)
		{
			Slot->Play();
		}
	}

	void TTMEvaTetherDestroyLoop(TObjectPtr<UAudioComponent>& Slot)
	{
		if (Slot)
		{
			Slot->Stop();
			Slot->DestroyComponent();
			Slot = nullptr;
		}
	}

	/** No clip-on click for a line that was already clipped when this machine first saw the character (s after BeginPlay). */
	constexpr double TTMEvaTetherClipSoundQuietSeconds = 1.0;

	/** A transient, non-colliding, movable mesh in world space on the owner (the cable and the hooks). */
	UInstancedStaticMeshComponent* TTMEvaTetherMakeLookMesh(AActor* Owner, const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* Look = NewObject<UInstancedStaticMeshComponent>(Owner, Name, RF_Transient);
		Look->SetMobility(EComponentMobility::Movable);
		Look->SetUsingAbsoluteLocation(true);
		Look->SetUsingAbsoluteRotation(true);
		Look->SetUsingAbsoluteScale(true);
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Look->SetCanEverAffectNavigation(false);
		Look->SetCastShadow(false);
		Look->SetStaticMesh(Mesh);
		Look->SetupAttachment(Owner->GetRootComponent());
		Look->RegisterComponent();
		Look->SetWorldTransform(FTransform::Identity);
		Look->SetVisibility(false);
		return Look;
	}

	/** Owner camera sway follows the felt push with this interpolation speed (1/s). */
	constexpr float TTMEvaTetherSwayInterpSpeed = 4.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// FTTMEvaTetherPath

namespace TTMEvaTetherWrapLocal
{
	/** Perimeter samples for the aft-edge point of the wrap, then golden-section refinement between the neighbours. */
	constexpr int32 TTMEvaWrapSamples = 64;
	constexpr int32 TTMEvaWrapRefineSteps = 14;
	/** The line is pushed out of the hull (the prism, the narrowing cone) where it crosses depth planes this far apart (cm). */
	constexpr float TTMEvaWrapPlaneStepCm = 40.0f;
	/** A plane point pushed out less than this (cm) is already on the skin: no extra bend. */
	constexpr float TTMEvaWrapPushMinCm = 0.5f;
	/** Golden-section steps along each fin rim edge. */
	constexpr int32 TTMEvaWrapFinSteps = 18;
	/** The wrap's search refines this many of the best local minima round the aft edge and keeps the shortest whole line. */
	constexpr int32 TTMEvaWrapMinimaTried = 3;
	/** A line shorter than the way to its last bend (a crank) moves the pawn back along it at most this far a move (cm). */
	constexpr float TTMEvaWrapStepBackCm = 50.0f;

	using FTTMEvaWrapPoly16 = TArray<FVector2D, TInlineAllocator<16>>;
	using FTTMEvaWrapPoly4 = TArray<FVector2D, TInlineAllocator<4>>;
	using FTTMEvaWrapObstacle = FTTMEvaTetherPath::FObstacle;

	/** Is the Rock-Buster fitted (the collar and dome on the crown in place of the low cap)? */
	bool TTMEvaWrapPillboxFitted(const UObject* WorldContextObject)
	{
		const UUpgradeFitSubsystem* Fit = UUpgradeFitSubsystem::Get(WorldContextObject);
		return Fit && Fit->IsSeeded() && Fit->IsFitted(TTMUpgrades::Pillbox());
	}

	/** Is Q inside the convex counter-clockwise polygon (on the edge counts as inside)? */
	template <typename PolyType>
	bool TTMEvaWrapInside(const PolyType& Poly, const FVector2D& Q)
	{
		const int32 Count = Poly.Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2D& A = Poly[Index];
			const FVector2D& B = Poly[(Index + 1) % Count];
			if (FVector2D::CrossProduct(B - A, Q - A) < 0.0)
			{
				return false;
			}
		}
		return true;
	}

	/** Does the segment S0-S1 touch the convex counter-clockwise polygon (Cyrus-Beck)? */
	template <typename PolyType>
	bool TTMEvaWrapSegmentHits(const PolyType& Poly, const FVector2D& S0, const FVector2D& S1)
	{
		double TIn = 0.0;
		double TOut = 1.0;
		const FVector2D D = S1 - S0;
		const int32 Count = Poly.Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2D& A = Poly[Index];
			const FVector2D Edge = Poly[(Index + 1) % Count] - A;
			const FVector2D Out(Edge.Y, -Edge.X);
			const double Num = FVector2D::DotProduct(Out, A - S0);
			const double Den = FVector2D::DotProduct(Out, D);
			if (FMath::Abs(Den) < UE_SMALL_NUMBER)
			{
				if (Num < 0.0)
				{
					return false;
				}
				continue;
			}
			const double T = Num / Den;
			if (Den > 0.0)
			{
				TOut = FMath::Min(TOut, T);
			}
			else
			{
				TIn = FMath::Max(TIn, T);
			}
			if (TIn > TOut)
			{
				return false;
			}
		}
		return true;
	}

	/** Where the ray from Origin (inside the convex polygon) along Dir leaves it. */
	FVector2D TTMEvaWrapRayExit(const FTTMEvaWrapPoly16& Poly, const FVector2D& Origin, const FVector2D& Dir)
	{
		double Best = UE_BIG_NUMBER;
		const int32 Count = Poly.Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2D& A = Poly[Index];
			const FVector2D Edge = Poly[(Index + 1) % Count] - A;
			const double Den = FVector2D::CrossProduct(Dir, Edge);
			if (FMath::Abs(Den) < UE_SMALL_NUMBER)
			{
				continue;
			}
			const FVector2D ToA = A - Origin;
			const double T = FVector2D::CrossProduct(ToA, Edge) / Den;
			const double U = FVector2D::CrossProduct(ToA, Dir) / Den;
			if (T >= 0.0 && U >= -1.0e-6 && U <= 1.0 + 1.0e-6 && T < Best)
			{
				Best = T;
			}
		}
		return Best < UE_BIG_NUMBER ? Origin + Dir * Best : Origin;
	}

	/** The convex counter-clockwise polygon grown outward by By (cm). */
	template <typename InPolyType, typename OutPolyType>
	void TTMEvaWrapGrow(const InPolyType& In, float By, OutPolyType& Out)
	{
		const int32 Count = In.Num();
		Out.Reset();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2D& Prev = In[(Index + Count - 1) % Count];
			const FVector2D& Here = In[Index];
			const FVector2D& Next = In[(Index + 1) % Count];
			const FVector2D E0 = (Here - Prev).GetSafeNormal();
			const FVector2D E1 = (Next - Here).GetSafeNormal();
			const FVector2D N0(E0.Y, -E0.X);
			const FVector2D N1(E1.Y, -E1.X);
			const double Den = FMath::Max(1.0 + FVector2D::DotProduct(N0, N1), 0.1);
			Out.Add(Here + (N0 + N1) * (By / Den));
		}
	}

	/** The point at perimeter parameter S (wraps round). */
	FVector2D TTMEvaWrapPointAt(const FTTMEvaTetherPath& Path, float S)
	{
		const int32 Count = Path.Section.Num();
		const float Total = Path.Perimeter[Count];
		S = FMath::Fmod(S, Total);
		if (S < 0.0f)
		{
			S += Total;
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Start = Path.Perimeter[Index];
			const float End = Path.Perimeter[Index + 1];
			if (S <= End || Index == Count - 1)
			{
				const float Alpha = End > Start ? FMath::Clamp((S - Start) / (End - Start), 0.0f, 1.0f) : 0.0f;
				return FMath::Lerp(Path.Section[Index], Path.Section[(Index + 1) % Count], Alpha);
			}
		}
		return Path.Section[0];
	}

	/** The perimeter parameter of the section point nearest Q. */
	float TTMEvaWrapClosestParam(const FTTMEvaTetherPath& Path, const FVector2D& Q)
	{
		const int32 Count = Path.Section.Num();
		double Best = UE_BIG_NUMBER;
		float BestS = 0.0f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2D& A = Path.Section[Index];
			const FVector2D Edge = Path.Section[(Index + 1) % Count] - A;
			const double LengthSq = FMath::Max(Edge.SizeSquared(), UE_SMALL_NUMBER);
			const double T = FMath::Clamp(FVector2D::DotProduct(Q - A, Edge) / LengthSq, 0.0, 1.0);
			const double DistSq = (Q - (A + Edge * T)).SizeSquared();
			if (DistSq < Best)
			{
				Best = DistSq;
				BestS = Path.Perimeter[Index] + static_cast<float>(T) * (Path.Perimeter[Index + 1] - Path.Perimeter[Index]);
			}
		}
		return BestS;
	}

	/** The section's taper at Fwd (cm forward of the hatch plane): none along the prism, linear between the cone stations. */
	FTTMEvaTetherPath::FTaper TTMEvaWrapTaperAt(const FTTMEvaTetherPath& Path, float Fwd)
	{
		const int32 Count = Path.Taper.Num();
		if (Count == 0 || Fwd <= Path.Taper[0].Fwd)
		{
			FTTMEvaTetherPath::FTaper None;
			None.Fwd = Fwd;
			None.Bottom = Path.BaseBottomY;
			return None;
		}
		for (int32 Index = 1; Index < Count; ++Index)
		{
			const FTTMEvaTetherPath::FTaper& A = Path.Taper[Index - 1];
			const FTTMEvaTetherPath::FTaper& B = Path.Taper[Index];
			if (Fwd <= B.Fwd)
			{
				const float Alpha = B.Fwd > A.Fwd ? (Fwd - A.Fwd) / (B.Fwd - A.Fwd) : 1.0f;
				FTTMEvaTetherPath::FTaper Out;
				Out.Fwd = Fwd;
				Out.Kx = FMath::Lerp(A.Kx, B.Kx, Alpha);
				Out.Ky = FMath::Lerp(A.Ky, B.Ky, Alpha);
				Out.Bottom = FMath::Lerp(A.Bottom, B.Bottom, Alpha);
				return Out;
			}
		}
		return Path.Taper.Last();
	}

	/** Prism section coordinates to the tapered section at a station, and back. */
	FVector2D TTMEvaWrapToStation(const FTTMEvaTetherPath& Path, const FVector2D& QBase, const FTTMEvaTetherPath::FTaper& At)
	{
		return FVector2D(QBase.X * At.Kx, At.Bottom + (QBase.Y - Path.BaseBottomY) * At.Ky);
	}

	FVector2D TTMEvaWrapToBase(const FTTMEvaTetherPath& Path, const FVector2D& Q, const FTTMEvaTetherPath::FTaper& At)
	{
		return FVector2D(Q.X / FMath::Max(At.Kx, 0.01f), Path.BaseBottomY + (Q.Y - At.Bottom) / FMath::Max(At.Ky, 0.01f));
	}

	/** A world point in the hatch frame: section coordinates (right, up) and cm forward of the hatch plane. */
	void TTMEvaWrapLocalOf(const FTTMEvaTetherPath& Path, const FVector& P, FVector2D& OutQ, float& OutFwd)
	{
		const FVector FromHatch = P - Path.Hatch;
		OutQ = FVector2D(FVector::DotProduct(FromHatch, Path.HullRight), FVector::DotProduct(FromHatch, Path.HullUp));
		OutFwd = static_cast<float>(-FVector::DotProduct(FromHatch, Path.HatchNormal));
	}

	FVector TTMEvaWrapWorldOf(const FTTMEvaTetherPath& Path, const FVector2D& Q, float Fwd)
	{
		return Path.Hatch + Path.HullRight * Q.X + Path.HullUp * Q.Y - Path.HatchNormal * Fwd;
	}

	/** A prism section point at Fwd, on the tapered hull there. */
	FVector TTMEvaWrapTo3D(const FTTMEvaTetherPath& Path, const FVector2D& QBase, float Fwd)
	{
		return TTMEvaWrapWorldOf(Path, TTMEvaWrapToStation(Path, QBase, TTMEvaWrapTaperAt(Path, Fwd)), Fwd);
	}

	/** The prism-section point of a world point (the cone's taper at its depth undone), and its depth. */
	FVector2D TTMEvaWrapBaseOf(const FTTMEvaTetherPath& Path, const FVector& P, float& OutFwd)
	{
		FVector2D Q;
		TTMEvaWrapLocalOf(Path, P, Q, OutFwd);
		return TTMEvaWrapToBase(Path, Q, TTMEvaWrapTaperAt(Path, OutFwd));
	}

	/**
	 *  If the section point Q at Fwd is inside the (tapered) hull, out to its outside: along Dir (prism-section frame) from
	 *  the point itself when given (a leg keeps its way round the hull), else along the ray from the section's middle.
	 */
	bool TTMEvaWrapPushOutOfSection(const FTTMEvaTetherPath& Path, FVector2D& InOutQ, float Fwd, const FVector2D* Dir = nullptr)
	{
		if (Fwd < 0.0f || Fwd > Path.TipFwdCm)
		{
			return false;
		}
		const FTTMEvaTetherPath::FTaper At = TTMEvaWrapTaperAt(Path, Fwd);
		const FVector2D QBase = TTMEvaWrapToBase(Path, InOutQ, At);
		if (!TTMEvaWrapInside(Path.Section, QBase))
		{
			return false;
		}
		FVector2D Exit;
		if (Dir && FVector2D::DotProduct(*Dir, QBase - Path.Middle) > 0.0)
		{
			Exit = TTMEvaWrapRayExit(Path.Section, QBase, *Dir);
		}
		else
		{
			FVector2D Out = (QBase - Path.Middle).GetSafeNormal();
			if (Out.IsNearlyZero())
			{
				Out = FVector2D(0.0, 1.0);
			}
			Exit = TTMEvaWrapRayExit(Path.Section, Path.Middle, Out);
		}
		InOutQ = TTMEvaWrapToStation(Path, Exit, At);
		return true;
	}

	/** The pawn as the wrap sees it: where it is, its depth, its spot in the prism's section (the cone's taper undone), and,
	 *  only when that spot is inside the section (by the cone), the perimeter parameter of the section point nearest it. */
	struct FTTMEvaWrapTarget
	{
		FVector P = FVector::ZeroVector;
		FVector2D QBase = FVector2D::ZeroVector;
		float Fwd = 0.0f;
		float SPawn = 0.0f;
		bool bInside = false;
	};

	/** Which section edge perimeter parameter S is on. */
	int32 TTMEvaWrapEdgeAt(const FTTMEvaTetherPath& Path, float S)
	{
		const int32 Count = Path.Section.Num();
		const float Total = Path.Perimeter[Count];
		S = FMath::Fmod(S, Total);
		if (S < 0.0f)
		{
			S += Total;
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (S <= Path.Perimeter[Index + 1])
			{
				return Index;
			}
		}
		return Count - 1;
	}

	/**
	 *  The wrapped line for an aft-edge point at parameter SEdge: (hatch centre -> door's mouth ->) the edge point on the
	 *  aft face, AftOffsetCm behind the hatch plane -> the section corners the line goes round -> the pawn. The corners: one
	 *  way round from the edge point, each until the pawn is outside the next edge's line (seen from there, the line leaves
	 *  the hull); both ways tried, the shorter kept. Each corner sits at its share of the forward distance, as on the
	 *  unrolled skin, on the tapered section there. (A pawn whose spot is inside the section, by the cone: the corners up to
	 *  the nearest section point.) Returns the length from the door's mouth; appends the bends (from the edge point on) to
	 *  OutBends when given.
	 */
	float TTMEvaWrapBuild(const FTTMEvaTetherPath& Path, float SEdge, const FTTMEvaWrapTarget& Target, FTTMEvaTetherPath::FBends* OutBends)
	{
		const int32 Count = Path.Section.Num();
		const float Total = Path.Perimeter[Count];
		const float EdgeFwd = -Path.AftOffsetCm;
		const FVector Mouth = Path.Hatch + Path.HatchNormal * Path.AftOffsetCm;
		const FVector2D Edge2D = TTMEvaWrapPointAt(Path, SEdge);
		const FVector EdgePoint = TTMEvaWrapTo3D(Path, Edge2D, EdgeFwd);

		// The corners passed, with their distance round from the edge point, in walking order
		TArray<TPair<float, int32>, TInlineAllocator<16>> Best;
		float BestLength = UE_BIG_NUMBER;
		TArray<TPair<float, int32>, TInlineAllocator<16>> Passed;
		for (int32 Way = 0; Way < 2; ++Way)
		{
			Passed.Reset();
			float Span = 0.0f;
			if (!Target.bInside)
			{
				const int32 Dir = Way == 0 ? 1 : -1;
				const int32 OnEdge = TTMEvaWrapEdgeAt(Path, SEdge);
				int32 Next = Dir > 0 ? (OnEdge + 1) % Count : OnEdge;
				FVector2D Here = Edge2D;
				float Along = 0.0f;
				for (int32 Step = 0; Step < Count; ++Step)
				{
					const FVector2D& Corner = Path.Section[Next];
					const FVector2D ToCorner = Corner - Here;
					const double EdgeLength = ToCorner.Size();
					if (EdgeLength > UE_KINDA_SMALL_NUMBER)
					{
						const double Side = FVector2D::CrossProduct(ToCorner, Target.QBase - Here);
						if (Dir > 0 ? Side < 0.0 : Side > 0.0)
						{
							break;	// the pawn is outside this edge's line: straight there
						}
						Along += static_cast<float>(EdgeLength);
						Passed.Add(TPair<float, int32>(Along, Next));
						Here = Corner;
					}
					Next = (Next + Dir + Count) % Count;
				}
				Span = Along + static_cast<float>(FVector2D::Distance(Here, Target.QBase));
			}
			else
			{
				// The shorter way round to the nearest section point (Way 0 only)
				if (Way == 1)
				{
					break;
				}
				float Ahead = FMath::Fmod(Target.SPawn - SEdge, Total);
				if (Ahead < 0.0f)
				{
					Ahead += Total;
				}
				const bool bForwardRound = Ahead <= Total - Ahead;
				Span = bForwardRound ? Ahead : Total - Ahead;
				for (int32 Corner = 0; Corner < Count && Span > 1.0f; ++Corner)
				{
					float Along = FMath::Fmod(bForwardRound ? Path.Perimeter[Corner] - SEdge : SEdge - Path.Perimeter[Corner], Total);
					if (Along < 0.0f)
					{
						Along += Total;
					}
					if (Along > 0.5f && Along < Span - 0.5f)
					{
						Passed.Add(TPair<float, int32>(Along, Corner));
					}
				}
				Passed.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
			}
			// Its length, with the corners on the tapered hull
			FVector Last = EdgePoint;
			float Length = static_cast<float>(FVector::Dist(Mouth, Last));
			for (TPair<float, int32>& Entry : Passed)
			{
				const float Share = Span > UE_KINDA_SMALL_NUMBER ? Entry.Key / Span : 1.0f;
				const FVector Bend = TTMEvaWrapTo3D(Path, Path.Section[Entry.Value], FMath::Lerp(EdgeFwd, Target.Fwd, Share));
				Length += static_cast<float>(FVector::Dist(Last, Bend));
				Last = Bend;
				Entry.Key = Share;
			}
			Length += static_cast<float>(FVector::Dist(Last, Target.P));
			if (Length < BestLength - UE_KINDA_SMALL_NUMBER)
			{
				BestLength = Length;
				Best = Passed;
			}
		}
		if (OutBends)
		{
			OutBends->Add(EdgePoint);
			for (const TPair<float, int32>& Entry : Best)
			{
				OutBends->Add(TTMEvaWrapTo3D(Path, Path.Section[Entry.Value], FMath::Lerp(EdgeFwd, Target.Fwd, Entry.Key)));
			}
		}
		return BestLength;
	}

	/** Does the leg A-B cut the obstacle (the fin, the pillbox: its slab, standoff included, inside its outline grown by the
	 *  standoff)? */
	bool TTMEvaWrapCutsFin(const FTTMEvaTetherPath& Path, const FTTMEvaWrapObstacle& Ob, const FVector& A, const FVector& B)
	{
		FVector2D QA, QB;
		float FA, FB;
		TTMEvaWrapLocalOf(Path, A, QA, FA);
		TTMEvaWrapLocalOf(Path, B, QB, FB);
		double T0 = 0.0;
		double T1 = 1.0;
		const double DU = QB.X - QA.X;
		if (FMath::Abs(DU) < UE_KINDA_SMALL_NUMBER)
		{
			if (FMath::Abs(QA.X) > Ob.SlabCm)
			{
				return false;
			}
		}
		else
		{
			double Ta = (-Ob.SlabCm - QA.X) / DU;
			double Tb = (Ob.SlabCm - QA.X) / DU;
			if (Ta > Tb)
			{
				Swap(Ta, Tb);
			}
			T0 = FMath::Max(0.0, Ta);
			T1 = FMath::Min(1.0, Tb);
			if (T0 > T1)
			{
				return false;
			}
		}
		const FVector2D A2(FA, QA.Y);
		const FVector2D B2(FB, QB.Y);
		return TTMEvaWrapSegmentHits(Ob.Test, FMath::Lerp(A2, B2, T0), FMath::Lerp(A2, B2, T1));
	}

	/** In the fin's plane: the bends over its rim from A to B (the hull of A, B and the rim's corners on the side away from
	 *  the root, seen along the leg). Appends them to OutOver; false if there are none. */
	bool TTMEvaWrapFinChain(const FTTMEvaTetherPath& Path, const FTTMEvaWrapObstacle& Ob, const FVector& A, const FVector& B,
		FTTMEvaTetherPath::FBends& OutOver)
	{
		FVector2D QA, QB;
		float FA, FB;
		TTMEvaWrapLocalOf(Path, A, QA, FA);
		TTMEvaWrapLocalOf(Path, B, QB, FB);
		const FVector2D A2(FA, QA.Y);
		const FVector2D B2(FB, QB.Y);
		const FVector2D Along = B2 - A2;
		const double Span = Along.Size();
		if (Span < 1.0)
		{
			return false;
		}
		const FVector2D Dir = Along / Span;
		FVector2D RootLow = FVector2D::ZeroVector;
		for (const FVector2D& Corner : Ob.Rim)
		{
			RootLow += Corner;
		}
		RootLow /= Ob.Rim.Num();
		RootLow.Y = Path.CrownY - 1000.0;
		const double Side = FVector2D::CrossProduct(Dir, RootLow - A2) > 0.0 ? -1.0 : 1.0;
		TArray<TPair<double, FVector2D>, TInlineAllocator<12>> Seen;
		for (const FVector2D& Corner : Ob.Rim)
		{
			const double Off = FVector2D::CrossProduct(Dir, Corner - A2) * Side;
			const double Proj = FVector2D::DotProduct(Corner - A2, Dir);
			if (Off > 0.0 && Proj > 0.0 && Proj < Span)
			{
				Seen.Add(TPair<double, FVector2D>(Proj, Corner));
			}
		}
		if (Seen.Num() == 0)
		{
			return false;
		}
		Seen.Sort([](const TPair<double, FVector2D>& L, const TPair<double, FVector2D>& R) { return L.Key < R.Key; });
		TArray<FVector2D, TInlineAllocator<14>> Chain;
		Chain.Add(A2);
		auto Push = [&Chain, Side](const FVector2D& Next)
		{
			while (Chain.Num() >= 2 && FVector2D::CrossProduct(Chain.Last() - Chain[Chain.Num() - 2], Next - Chain.Last()) * Side >= 0.0)
			{
				Chain.Pop(EAllowShrinking::No);
			}
			Chain.Add(Next);
		};
		for (const TPair<double, FVector2D>& Entry : Seen)
		{
			Push(Entry.Value);
		}
		Push(B2);
		for (int32 Index = 1; Index < Chain.Num() - 1; ++Index)
		{
			OutOver.Add(TTMEvaWrapWorldOf(Path, FVector2D(0.0, Chain[Index].Y), static_cast<float>(Chain[Index].X)));
		}
		return Chain.Num() > 2;
	}

	/** The point of the fin's rim (above the crown; Right = Lateral) with the shortest A-rim-B line. */
	bool TTMEvaWrapFinRimPoint(const FTTMEvaTetherPath& Path, const FTTMEvaWrapObstacle& Ob, const FVector& A, const FVector& B, double Lateral,
		FVector& OutAt, float& OutLength)
	{
		bool bAny = false;
		OutLength = UE_BIG_NUMBER;
		const int32 Count = Ob.Rim.Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FVector2D E0 = Ob.Rim[Index];
			FVector2D E1 = Ob.Rim[(Index + 1) % Count];
			if (E0.Y < Path.CrownY && E1.Y < Path.CrownY)
			{
				continue;	// the root, in the hull
			}
			if (E0.Y < Path.CrownY)
			{
				E0 = FMath::Lerp(E0, E1, (Path.CrownY - E0.Y) / (E1.Y - E0.Y));
			}
			else if (E1.Y < Path.CrownY)
			{
				E1 = FMath::Lerp(E1, E0, (Path.CrownY - E1.Y) / (E0.Y - E1.Y));
			}
			auto At = [&Path, &E0, &E1, Lateral](double T)
			{
				const FVector2D Q = FMath::Lerp(E0, E1, T);
				return TTMEvaWrapWorldOf(Path, FVector2D(Lateral, Q.Y), static_cast<float>(Q.X));
			};
			auto Cost = [&A, &B, &At](double T)
			{
				const FVector X = At(T);
				return FVector::Dist(A, X) + FVector::Dist(X, B);
			};
			// The line's length along a straight rim edge is convex: golden section
			constexpr double Golden = 0.618034;
			double Lo = 0.0;
			double Hi = 1.0;
			double X1 = Hi - Golden * (Hi - Lo);
			double X2 = Lo + Golden * (Hi - Lo);
			double F1 = Cost(X1);
			double F2 = Cost(X2);
			for (int32 Iteration = 0; Iteration < TTMEvaWrapFinSteps; ++Iteration)
			{
				if (F1 < F2)
				{
					Hi = X2;
					X2 = X1;
					F2 = F1;
					X1 = Hi - Golden * (Hi - Lo);
					F1 = Cost(X1);
				}
				else
				{
					Lo = X1;
					X1 = X2;
					F1 = F2;
					X2 = Lo + Golden * (Hi - Lo);
					F2 = Cost(X2);
				}
			}
			for (const double T : { 0.0, 1.0, 0.5 * (Lo + Hi) })
			{
				const double Value = Cost(T);
				if (Value < OutLength)
				{
					OutLength = static_cast<float>(Value);
					OutAt = At(T);
					bAny = true;
				}
			}
		}
		return bAny;
	}

	/**
	 *  Round the fin: if the leg A-B cuts it, the shortest of: over its rim in its plane (the chain), or one bend on its rim
	 *  in its plane or beside it on either side (kept only if neither new leg cuts it). Appends the bends; false if clear.
	 */
	bool TTMEvaWrapOverFin(const FTTMEvaTetherPath& Path, const FTTMEvaWrapObstacle& Ob, const FVector& A, const FVector& B,
		FTTMEvaTetherPath::FBends& OutOver)
	{
		if (Ob.Test.Num() < 3 || Ob.Rim.Num() < 3 || !TTMEvaWrapCutsFin(Path, Ob, A, B))
		{
			return false;
		}
		FTTMEvaTetherPath::FBends Chain;
		float BestLength = UE_BIG_NUMBER;
		if (TTMEvaWrapFinChain(Path, Ob, A, B, Chain))
		{
			BestLength = static_cast<float>(FVector::Dist(A, Chain[0]) + FVector::Dist(Chain.Last(), B));
			for (int32 Index = 1; Index < Chain.Num(); ++Index)
			{
				BestLength += static_cast<float>(FVector::Dist(Chain[Index - 1], Chain[Index]));
			}
		}
		bool bSingle = false;
		FVector Single = FVector::ZeroVector;
		for (const double Lateral : { 0.0, static_cast<double>(Ob.SlabCm), -static_cast<double>(Ob.SlabCm) })
		{
			FVector At;
			float Length;
			if (TTMEvaWrapFinRimPoint(Path, Ob, A, B, Lateral, At, Length) && Length < BestLength
				&& !TTMEvaWrapCutsFin(Path, Ob, A, At) && !TTMEvaWrapCutsFin(Path, Ob, At, B))
			{
				BestLength = Length;
				Single = At;
				bSingle = true;
			}
		}
		if (bSingle)
		{
			OutOver.Add(Single);
			return true;
		}
		if (Chain.Num() > 0)
		{
			OutOver.Append(Chain);
			return true;
		}
		return false;
	}

	/** Each leg from the door's mouth on (Bends[1]; the last leg ends at P): round each obstacle (the fin, then the
	 *  pillbox when fitted) where it would cut it. */
	void TTMEvaWrapAvoidFin(const FTTMEvaTetherPath& Path, const FVector& P, FTTMEvaTetherPath::FBends& Bends)
	{
		for (const FTTMEvaWrapObstacle& Ob : Path.Obstacles)
		{
			if (Ob.Test.Num() < 3 || Bends.Num() < 2)
			{
				continue;
			}
			FTTMEvaTetherPath::FBends Out;
			Out.Add(Bends[0]);
			for (int32 Index = 1; Index <= Bends.Num(); ++Index)
			{
				const bool bToPawn = Index == Bends.Num();
				if (Index >= 2)
				{
					TTMEvaWrapOverFin(Path, Ob, Bends[Index - 1], bToPawn ? P : Bends[Index], Out);
				}
				if (!bToPawn)
				{
					Out.Add(Bends[Index]);
				}
			}
			Bends = MoveTemp(Out);
		}
	}

	/** The distance from P to the segment A-B. */
	double TTMEvaWrapToSegment(const FVector& P, const FVector& A, const FVector& B)
	{
		return FMath::Sqrt(FMath::PointDistToSegmentSquared(P, A, B));
	}

	/**
	 *  Each leg from the door's mouth on: walking it from its start, where the line from the last point to the leg's end
	 *  crosses a depth plane (every TTMEvaWrapPlaneStepCm from the hatch plane to the cone's tip) inside the hull, a bend on
	 *  the skin's outside, pushed along the line's way round (its ends' directions from the section's middle, blended), and
	 *  the walk goes on from there: the line rests on the crown down to the cone, or along the narrowing cone, like a pulled
	 *  string. Fixed planes, so the line moves smoothly with the pawn; a bend in line with its neighbours is dropped.
	 */
	void TTMEvaWrapFollowHull(const FTTMEvaTetherPath& Path, const FVector& P, FTTMEvaTetherPath::FBends& Bends)
	{
		if (Bends.Num() < 2 || Path.TipFwdCm <= 0.0f)
		{
			return;
		}
		const int32 Planes = FMath::CeilToInt(Path.TipFwdCm / TTMEvaWrapPlaneStepCm);
		FTTMEvaTetherPath::FBends Out;
		Out.Add(Bends[0]);
		for (int32 Index = 1; Index <= Bends.Num(); ++Index)
		{
			const bool bToPawn = Index == Bends.Num();
			const FVector& A = Bends[Index - 1];
			const FVector B = bToPawn ? P : Bends[Index];
			float FA, FB;
			TTMEvaWrapBaseOf(Path, A, FA);
			const FVector2D BaseB = TTMEvaWrapBaseOf(Path, B, FB);
			if (Index >= 2 && FMath::Abs(FB - FA) > UE_KINDA_SMALL_NUMBER && FMath::Max(FA, FB) > 0.0f
				&& FMath::Min(FA, FB) < Path.TipFwdCm)
			{
				const FVector2D DirB = (BaseB - Path.Middle).GetSafeNormal();
				FVector2D QB;
				float Unused;
				TTMEvaWrapLocalOf(Path, B, QB, Unused);
				FVector From = A;
				int32 Pushed = 0;
				for (int32 Step = 1; Step <= Planes; ++Step)
				{
					const int32 Plane = FB > FA ? Step : Planes + 1 - Step;
					const float At = Plane * TTMEvaWrapPlaneStepCm;
					float FFrom;
					const FVector2D BaseFrom = TTMEvaWrapBaseOf(Path, From, FFrom);
					if (FMath::Abs(FB - FFrom) < UE_KINDA_SMALL_NUMBER)
					{
						break;
					}
					const float Alpha = (At - FFrom) / (FB - FFrom);
					if (Alpha <= 0.0f || Alpha >= 1.0f || At >= Path.TipFwdCm)
					{
						continue;
					}
					FVector2D QFrom;
					TTMEvaWrapLocalOf(Path, From, QFrom, Unused);
					const FVector2D Line = FMath::Lerp(QFrom, QB, static_cast<double>(Alpha));
					FVector2D Q = Line;
					const FVector2D Dir = FMath::Lerp((BaseFrom - Path.Middle).GetSafeNormal(), DirB, static_cast<double>(Alpha)).GetSafeNormal();
					if (TTMEvaWrapPushOutOfSection(Path, Q, At, &Dir) && FVector2D::DistSquared(Q, Line) > FMath::Square(TTMEvaWrapPushMinCm))
					{
						From = TTMEvaWrapWorldOf(Path, Q, At);
						if (Pushed > 0 && TTMEvaWrapToSegment(Out.Last(), Out[Out.Num() - 2], From) < TTMEvaWrapPushMinCm)
						{
							Out.Pop(EAllowShrinking::No);
							--Pushed;
						}
						Out.Add(From);
						++Pushed;
					}
				}
			}
			if (!bToPawn)
			{
				Out.Add(B);
			}
		}
		Bends = MoveTemp(Out);
	}

	/** The wrap's line from the hatch centre for an aft-edge parameter: its bends (round the fin; also along the skin when
	 *  bFollowHull) and its length from the door's mouth to the pawn. */
	float TTMEvaWrapRoute(const FTTMEvaTetherPath& Path, float SEdge, const FTTMEvaWrapTarget& Target, bool bFollowHull,
		FTTMEvaTetherPath::FBends& OutBends)
	{
		OutBends.Reset();
		OutBends.Add(Path.Hatch);
		OutBends.Add(Path.Hatch + Path.HatchNormal * Path.AftOffsetCm);
		TTMEvaWrapBuild(Path, SEdge, Target, &OutBends);
		TTMEvaWrapAvoidFin(Path, Target.P, OutBends);
		if (bFollowHull)
		{
			TTMEvaWrapFollowHull(Path, Target.P, OutBends);
		}
		float Length = 0.0f;
		for (int32 Index = 2; Index < OutBends.Num(); ++Index)
		{
			Length += static_cast<float>(FVector::Dist(OutBends[Index - 1], OutBends[Index]));
		}
		return Length + static_cast<float>(FVector::Dist(OutBends.Last(), Target.P));
	}

	/** The search's measure of an aft-edge parameter: the wrap from the door's mouth to the pawn, round the fin. */
	float TTMEvaWrapSearchLength(const FTTMEvaTetherPath& Path, float SEdge, const FTTMEvaWrapTarget& Target)
	{
		if (Path.Obstacles.Num() == 0)
		{
			return TTMEvaWrapBuild(Path, SEdge, Target, nullptr);
		}
		FTTMEvaTetherPath::FBends Bends;
		return TTMEvaWrapRoute(Path, SEdge, Target, false, Bends);
	}
}

FTTMEvaTetherPath::ERoute FTTMEvaTetherPath::GetRoute(const FVector& P) const
{
	using namespace TTMEvaTetherWrapLocal;

	if (!bHasHatch)
	{
		return ERoute::Direct;
	}
	FVector2D Q;
	float Fwd;
	TTMEvaWrapLocalOf(*this, P, Q, Fwd);
	const float Depth = -Fwd;
	if (bOutside && Section.Num() >= 3 && Perimeter.Num() == Section.Num() + 1 && Depth < AftOffsetCm
		&& (Fwd > PrismLengthCm || !TTMEvaWrapInside(Section, Q)))
	{
		// Forward of the aft face's outside and off the section (or along the cone): round the hull
		return ERoute::Wrapped;
	}
	// Aft of the hatch plane: out through the door; else in the doorway or the ship: straight to the D-ring
	return Depth > 0.0f ? ERoute::Door : ERoute::Direct;
}

FTTMEvaTetherPath::ERoute FTTMEvaTetherPath::GetBends(const FVector& P, FBends& OutBends) const
{
	using namespace TTMEvaTetherWrapLocal;

	OutBends.Reset();
	const ERoute Route = GetRoute(P);
	if (Route == ERoute::Direct)
	{
		return Route;
	}
	if (Route == ERoute::Door)
	{
		// Straight aft out of the door to its mouth (or to the pawn's depth, in the doorway itself), then to the pawn
		OutBends.Add(Hatch);
		const float Out = FMath::Min(static_cast<float>(FVector::DotProduct(P - Hatch, HatchNormal)), AftOffsetCm);
		if (Out > 0.5f)
		{
			OutBends.Add(Hatch + HatchNormal * Out);
		}
		return Route;
	}

	// Round the hull. The aft-edge point: the shortest line (round the fin) over the samples round the edge; at each of
	// the few best local minima, refined between its neighbours; of those, the shortest whole line (along the skin too)
	FTTMEvaWrapTarget Target;
	Target.P = P;
	Target.QBase = TTMEvaWrapBaseOf(*this, P, Target.Fwd);
	Target.bInside = TTMEvaWrapInside(Section, Target.QBase);
	if (Target.bInside)
	{
		Target.SPawn = TTMEvaWrapClosestParam(*this, Target.QBase);
	}
	const float Total = Perimeter.Last();
	const float Step = Total / TTMEvaWrapSamples;
	float Values[TTMEvaWrapSamples];
	for (int32 Sample = 0; Sample < TTMEvaWrapSamples; ++Sample)
	{
		Values[Sample] = TTMEvaWrapSearchLength(*this, Sample * Step, Target);
	}
	TArray<int32, TInlineAllocator<TTMEvaWrapSamples>> Minima;
	for (int32 Sample = 0; Sample < TTMEvaWrapSamples; ++Sample)
	{
		const float Value = Values[Sample];
		if (Value <= Values[(Sample + TTMEvaWrapSamples - 1) % TTMEvaWrapSamples] && Value <= Values[(Sample + 1) % TTMEvaWrapSamples])
		{
			Minima.Add(Sample);
		}
	}
	Minima.Sort([&Values](int32 A, int32 B) { return Values[A] < Values[B]; });
	float BestWhole = UE_BIG_NUMBER;
	FBends Candidate;
	for (int32 Pick = 0; Pick < FMath::Min(Minima.Num(), TTMEvaWrapMinimaTried); ++Pick)
	{
		const int32 Sample = Minima[Pick];
		float BestS = Sample * Step;
		constexpr float Golden = 0.618034f;
		float Lo = BestS - Step;
		float Hi = BestS + Step;
		float X1 = Hi - Golden * (Hi - Lo);
		float X2 = Lo + Golden * (Hi - Lo);
		float F1 = TTMEvaWrapSearchLength(*this, X1, Target);
		float F2 = TTMEvaWrapSearchLength(*this, X2, Target);
		for (int32 Iteration = 0; Iteration < TTMEvaWrapRefineSteps; ++Iteration)
		{
			if (F1 < F2)
			{
				Hi = X2;
				X2 = X1;
				F2 = F1;
				X1 = Hi - Golden * (Hi - Lo);
				F1 = TTMEvaWrapSearchLength(*this, X1, Target);
			}
			else
			{
				Lo = X1;
				X1 = X2;
				F1 = F2;
				X2 = Lo + Golden * (Hi - Lo);
				F2 = TTMEvaWrapSearchLength(*this, X2, Target);
			}
		}
		const float Refined = 0.5f * (Lo + Hi);
		if (TTMEvaWrapSearchLength(*this, Refined, Target) < Values[Sample])
		{
			BestS = Refined;
		}
		const float Whole = TTMEvaWrapRoute(*this, BestS, Target, true, Candidate);
		if (Whole < BestWhole)
		{
			BestWhole = Whole;
			OutBends = Candidate;
		}
	}
	return Route;
}

bool FTTMEvaTetherPath::GetWrapBends(const FVector& P, FBends& OutBends) const
{
	FBends All;
	if (GetBends(P, All) != ERoute::Wrapped)
	{
		OutBends.Reset();
		return false;
	}
	OutBends.Reset();
	OutBends.Append(All.GetData() + 1, All.Num() - 1);
	return OutBends.Num() > 0;
}

bool FTTMEvaTetherPath::GetWrapPoint(const FVector& P, FVector& OutRim) const
{
	FBends Bends;
	if (!GetWrapBends(P, Bends))
	{
		return false;
	}
	OutRim = Bends.Last();
	return true;
}

bool FTTMEvaTetherPath::IsViaHatch(const FVector& P) const
{
	return GetRoute(P) != ERoute::Direct;
}

float FTTMEvaTetherPath::LengthTo(const FVector& P) const
{
	FBends Bends;
	if (GetBends(P, Bends) == ERoute::Direct)
	{
		return static_cast<float>(FVector::Dist(P, DRing));
	}
	float Length = InsideLegCm;
	for (int32 Index = 1; Index < Bends.Num(); ++Index)
	{
		Length += static_cast<float>(FVector::Dist(Bends[Index - 1], Bends[Index]));
	}
	return Length + static_cast<float>(FVector::Dist(Bends.Last(), P));
}

FVector FTTMEvaTetherPath::AnchorFor(const FVector& P) const
{
	FBends Bends;
	return GetBends(P, Bends) == ERoute::Direct ? DRing : Bends.Last();
}

FVector FTTMEvaTetherPath::ReelAimFor(const FVector& P, float* OutToGoCm) const
{
	using namespace TTMEvaTetherWrapLocal;

	FBends Bends;
	const ERoute Route = GetBends(P, Bends);
	if (Route == ERoute::Direct)
	{
		// Inside, or in the doorway itself: straight in to the D-ring
		if (OutToGoCm)
		{
			*OutToGoCm = static_cast<float>(FVector::Dist(P, DRing));
		}
		return DRing;
	}
	if (OutToGoCm)
	{
		// The line from the hatch centre out to the pawn: what is left to reel before the door
		float ToGo = 0.0f;
		for (int32 Index = 1; Index < Bends.Num(); ++Index)
		{
			ToGo += static_cast<float>(FVector::Dist(Bends[Index - 1], Bends[Index]));
		}
		*OutToGoCm = ToGo + static_cast<float>(FVector::Dist(Bends.Last(), P));
	}
	if (Route == ERoute::Wrapped)
	{
		// Round the hull: toward the last bend, held ReelClearCm off the skin (out from the section's middle); at the aft
		// edge also out behind the aft face, so the pull clears the corner
		const FVector Bend = Bends.Last();
		FVector2D Q;
		float Fwd;
		TTMEvaWrapLocalOf(*this, Bend, Q, Fwd);
		const FVector2D OffDir = (TTMEvaWrapToBase(*this, Q, TTMEvaWrapTaperAt(*this, Fwd)) - Middle).GetSafeNormal();
		FVector Out = HullRight * OffDir.X + HullUp * OffDir.Y;
		if (Bends.Num() == 3)
		{
			Out = (Out + HatchNormal).GetSafeNormal();
		}
		return Bend + Out * ReelClearCm;
	}
	// Aft of the door, off to the side: aim at a point out in front of it (ReelClearCm, fading in over the first
	// ReelClearCm past WrapRadiusCm), so the pull lines up on the door smoothly instead of dragging across the aft face
	const FVector FromHatch = P - Hatch;
	const double Depth = FVector::DotProduct(FromHatch, HatchNormal);
	const double LateralCm = (FromHatch - HatchNormal * Depth).Size();
	const double Out = ReelClearCm * FMath::Clamp((LateralCm - WrapRadiusCm) / FMath::Max(static_cast<double>(ReelClearCm), 1.0), 0.0, 1.0);
	return Hatch + HatchNormal * Out;
}

bool FTTMEvaTetherPath::Constrain(const FVector& P, float LimitCm, FVector& OutTarget, FVector& OutOutward) const
{
	using namespace TTMEvaTetherWrapLocal;

	FBends Bends;
	if (GetBends(P, Bends) == ERoute::Direct)
	{
		const FVector FromRing = P - DRing;
		const float Distance = FromRing.Size();
		if (Distance <= LimitCm)
		{
			return false;
		}
		OutOutward = Distance > KINDA_SMALL_NUMBER ? FromRing / Distance : FVector::UpVector;
		OutTarget = DRing + OutOutward * LimitCm;
		return true;
	}
	if (LimitCm < InsideLegCm)
	{
		// The line is shorter than the way to the hatch: in through the hatch, a step at a time
		OutOutward = HatchNormal;
		OutTarget = Hatch - HatchNormal * FMath::Min(InsideLegCm - LimitCm, TTMEvaWrapStepBackCm);
		return true;
	}
	float ToLast = InsideLegCm;
	for (int32 Index = 1; Index < Bends.Num(); ++Index)
	{
		ToLast += static_cast<float>(FVector::Dist(Bends[Index - 1], Bends[Index]));
	}
	const FVector Last = Bends.Last();
	if (ToLast <= LimitCm)
	{
		// Back toward the last bend (out of the door's mouth, or round the hull on the skin's outside)
		const FVector FromLast = P - Last;
		const float Distance = FromLast.Size();
		const float Leg = LimitCm - ToLast;
		if (Distance <= Leg)
		{
			return false;
		}
		OutOutward = Distance > KINDA_SMALL_NUMBER ? FromLast / Distance : HatchNormal;
		OutTarget = Last + OutOutward * Leg;
		return true;
	}
	// The line ends before the last bend (cranked in fast): back along the route to where it ends, a step at a time
	FVector End = Bends[0];
	float Along = InsideLegCm;
	for (int32 Index = 1; Index < Bends.Num(); ++Index)
	{
		const float Piece = static_cast<float>(FVector::Dist(Bends[Index - 1], Bends[Index]));
		if (Along + Piece >= LimitCm)
		{
			End = FMath::Lerp(Bends[Index - 1], Bends[Index], (LimitCm - Along) / FMath::Max(Piece, KINDA_SMALL_NUMBER));
			break;
		}
		Along += Piece;
		End = Bends[Index];
	}
	const FVector Step = (End - P).GetClampedToMaxSize(TTMEvaWrapStepBackCm);
	OutOutward = Step.IsNearlyZero() ? HatchNormal : -Step.GetSafeNormal();
	OutTarget = P + Step;
	return true;
}

bool FTTMEvaTetherPath::PushOutOfHull(FVector& InOutPoint) const
{
	using namespace TTMEvaTetherWrapLocal;

	if (!bHasHatch || Section.Num() < 3)
	{
		return false;
	}
	FVector2D Q;
	float Fwd;
	TTMEvaWrapLocalOf(*this, InOutPoint, Q, Fwd);
	bool bMoved = TTMEvaWrapPushOutOfSection(*this, Q, Fwd);
	for (const FObstacle& Ob : Obstacles)
	{
		if (Ob.Test.Num() >= 3 && FMath::Abs(Q.X) < Ob.SlabCm && TTMEvaWrapInside(Ob.Test, FVector2D(Fwd, Q.Y)))
		{
			// Inside the fin or the pillbox: out to its side
			Q.X = Q.X < 0.0 ? -Ob.SlabCm : Ob.SlabCm;
			bMoved = true;
		}
	}
	if (bMoved)
	{
		InOutPoint = TTMEvaWrapWorldOf(*this, Q, Fwd);
	}
	return bMoved;
}

FTTMEvaTetherPath FTTMEvaTetherPath::Make(const UObject* WorldContextObject, const FVector& DRing, bool bInOutside)
{
	using namespace TTMEvaTetherWrapLocal;

	FTTMEvaTetherPath Path;
	Path.DRing = DRing;
	Path.bOutside = bInOutside;
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	Path.WrapRadiusCm = T.HatchWrapRadiusCm;
	Path.ReelClearCm = T.HatchReelClearCm;
	bool bOpen = false;
	if (!TTMEvaAccess::GetHatch(WorldContextObject, Path.Hatch, Path.HatchNormal, bOpen))
	{
		return Path;
	}
	Path.bHasHatch = true;
	Path.InsideLegCm = static_cast<float>(FVector::Dist(DRing, Path.Hatch));

	// The hull's section in the hatch frame: right = starboard when the normal points aft, up = world up (the ship never
	// tilts in the world: the outside moves)
	Path.HullUp = FVector::UpVector;
	Path.HullRight = FVector::CrossProduct(Path.HatchNormal, Path.HullUp).GetSafeNormal();
	if (Path.HullRight.IsNearlyZero())
	{
		Path.HullRight = FVector::RightVector;
	}
	const float Skin = T.HullSkinStandoffCm;
	Path.PrismLengthCm = T.HullPrismLengthCm - T.HatchHfXCm;
	Path.AftOffsetCm = FMath::Max(T.HatchHfXCm - T.HullAftSkinHfXCm, 0.0f) + Skin;
	const float Half = T.HullHalfWidthCm + Skin;
	const float ArcZ = T.HullArcCentreZCm - T.HatchCentreZCm;
	const float FlankZ = FMath::Min(T.HullFlankBottomZCm, T.HullArcCentreZCm) - T.HatchCentreZCm;
	const float BottomZ = FMath::Min(T.HullBellyZCm, T.HullFlankBottomZCm);
	const float BellyZ = BottomZ - Skin - T.HatchCentreZCm;
	const float BellyHalf = FMath::Max(Half - T.HullChineInsetCm, 1.0f);
	// Counter-clockwise (right then up): starboard flank bottom, up the flank, over the crown arc, down the port flank,
	// across the belly
	Path.Section.Add(FVector2D(BellyHalf, BellyZ));
	Path.Section.Add(FVector2D(Half, FlankZ));
	constexpr int32 ArcSteps = 8;
	for (int32 Step = 0; Step <= ArcSteps; ++Step)
	{
		const float Angle = PI * static_cast<float>(Step) / ArcSteps;
		Path.Section.Add(FVector2D(Half * FMath::Cos(Angle), ArcZ + Half * FMath::Sin(Angle)));
	}
	Path.Section.Add(FVector2D(-Half, FlankZ));
	Path.Section.Add(FVector2D(-BellyHalf, BellyZ));
	Path.Perimeter.Add(0.0f);
	for (int32 Index = 0; Index < Path.Section.Num(); ++Index)
	{
		const FVector2D& A = Path.Section[Index];
		const FVector2D& B = Path.Section[(Index + 1) % Path.Section.Num()];
		Path.Perimeter.Add(Path.Perimeter.Last() + static_cast<float>((B - A).Size()));
		Path.Middle += A;
	}
	Path.Middle /= Path.Section.Num();
	Path.BaseBottomY = BellyZ;
	Path.CrownY = ArcZ + Half;

	// The cone: the prism's section scaled at each station to its outside (standoff kept), from the prism's end
	Path.TipFwdCm = Path.PrismLengthCm;
	if (T.HullConeStations.Num() > 0)
	{
		const float TopZ = T.HullArcCentreZCm + T.HullHalfWidthCm;
		const float BaseHeight = FMath::Max(TopZ - BottomZ + 2.0f * Skin, 1.0f);
		FTaper Start;
		Start.Fwd = Path.PrismLengthCm;
		Start.Bottom = BellyZ;
		Path.Taper.Add(Start);
		for (const FEvaHullStation& Station : T.HullConeStations)
		{
			FTaper At;
			At.Fwd = Station.HfXCm - T.HatchHfXCm;
			if (At.Fwd <= Path.Taper.Last().Fwd)
			{
				continue;	// out of order: skipped
			}
			At.Kx = FMath::Max((Station.HalfWidthCm + Skin) / Half, 0.01f);
			At.Ky = FMath::Max((FMath::Max(Station.TopZCm - Station.BottomZCm, 0.0f) + 2.0f * Skin) / BaseHeight, 0.01f);
			At.Bottom = Station.BottomZCm - Skin - T.HatchCentreZCm;
			Path.Taper.Add(At);
		}
		Path.TipFwdCm = Path.Taper.Last().Fwd;
	}

	// The obstacles on the crown's centre line, in the (forward, up) plane, counter-clockwise: the fin, and the pillbox's
	// collar and dome while it is fitted (UUpgradeFitSubsystem: the same on the owner and the server; else the roof cap,
	// which was never in the wrap)
	auto AddObstacle = [&Path, &T, Skin](const TArray<FVector2D>& OutlineHf, float OffsetXCm, float OffsetZCm, float HalfWidthCm, float RimExtraCm)
	{
		if (OutlineHf.Num() < 3)
		{
			return;
		}
		TArray<FVector2D, TInlineAllocator<12>> Outline;
		double Area = 0.0;
		for (const FVector2D& Corner : OutlineHf)
		{
			Outline.Add(FVector2D(Corner.X + OffsetXCm - T.HatchHfXCm, Corner.Y + OffsetZCm - T.HatchCentreZCm));
		}
		for (int32 Index = 0; Index < Outline.Num(); ++Index)
		{
			Area += FVector2D::CrossProduct(Outline[Index], Outline[(Index + 1) % Outline.Num()]);
		}
		if (Area < 0.0)
		{
			Algo::Reverse(Outline);
		}
		FObstacle& Ob = Path.Obstacles.AddDefaulted_GetRef();
		TTMEvaWrapGrow(Outline, Skin, Ob.Test);
		TTMEvaWrapGrow(Outline, Skin + RimExtraCm, Ob.Rim);
		Ob.SlabCm = HalfWidthCm + Skin;
	};
	AddObstacle(T.HullFinOutlineHf, 0.0f, 0.0f, T.HullFinHalfThicknessCm, T.HullFinHalfThicknessCm);
	if (TTMEvaTetherWrapLocal::TTMEvaWrapPillboxFitted(WorldContextObject))
	{
		Path.bPillboxInWrap = true;
		AddObstacle(T.HullPillboxOutlineTf, T.HullPillboxHfXCm, T.HullPillboxHfZCm, T.HullPillboxHalfWidthCm, T.HullPillboxRimClearCm);
	}
	return Path;
}

// ---------------------------------------------------------------------------------------------------------------------
// UEvaTetherComponent

UEvaTetherComponent::UEvaTetherComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(true);

	SegmentMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tether_Segment")));
	PuffSystemAsset = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Art/FirstPlayable/FX/NS_SuitPuff.NS_SuitPuff")));
	HookMeshAsset = TSoftObjectPtr<UStaticMesh>(TTMFlightDeckAssets::KitMeshPath(TEXT("SM_Tether_Hook")));
}

UEvaTetherComponent* UEvaTetherComponent::Get(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UEvaTetherComponent>() : nullptr;
}

bool UEvaTetherComponent::IsOutside(const ACharacter* Character)
{
	const UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	return Move && Move->IsOutside();
}

void UEvaTetherComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvaTetherComponent, Reel);
	DOREPLIFETIME(UEvaTetherComponent, LimitCm);
	DOREPLIFETIME(UEvaTetherComponent, LineLengthCm);
	DOREPLIFETIME(UEvaTetherComponent, bArrivalReel);
	DOREPLIFETIME(UEvaTetherComponent, bJammed);
}

void UEvaTetherComponent::BeginPlay()
{
	Super::BeginPlay();
	BeginPlayTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		LineLengthCm = FMath::RoundToFloat(UEvaPhysicsSettings::GetTuning().TetherLengthCm);
		LimitCm = LineLengthCm;
	}
	if (!IsNetMode(NM_DedicatedServer) && GetOwner())
	{
		using namespace TTMEvaTetherLocal;
		UStaticMesh* SegmentArt = TTMFlightDeckAssets::LoadMeshIfPresent(SegmentMeshAsset);
		bSegmentArt = SegmentArt != nullptr;
		UStaticMesh* LineMesh = bSegmentArt ? SegmentArt : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		CableMesh = TTMEvaTetherMakeLookMesh(GetOwner(), TEXT("EvaTetherCable"), LineMesh);
		// The line's last stretch at the backpack: never in the spacewalker's own view (A1)
		CableNearMesh = TTMEvaTetherMakeLookMesh(GetOwner(), TEXT("EvaTetherCableNear"), LineMesh);
		CableNearMesh->SetOwnerNoSee(true);
		if (UStaticMesh* HookArt = TTMFlightDeckAssets::LoadMeshIfPresent(HookMeshAsset))
		{
			HookMesh = TTMEvaTetherMakeLookMesh(GetOwner(), TEXT("EvaTetherHooks"), HookArt);
			HookMesh->AddInstance(FTransform::Identity, /*bWorldSpace*/ true);
			HookMesh->AddInstance(FTransform::Identity, /*bWorldSpace*/ true);
		}
	}
}

void UEvaTetherComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A spacewalker who leaves gives the line back to the reel
	if (GetOwner() && GetOwner()->HasAuthority() && IsClipped())
	{
		ServerUnclip(TEXT("left the game"));
	}
	if (UCameraComponent* Camera = SwayCamera.Get())
	{
		Camera->AddRelativeLocation(-AppliedSway);
		AppliedSway = FVector::ZeroVector;
	}
	if (CableMesh)
	{
		CableMesh->DestroyComponent();
		CableMesh = nullptr;
	}
	if (CableNearMesh)
	{
		CableNearMesh->DestroyComponent();
		CableNearMesh = nullptr;
	}
	if (HookMesh)
	{
		HookMesh->DestroyComponent();
		HookMesh = nullptr;
	}
	TTMEvaTetherLocal::TTMEvaTetherDestroyLoop(RailHandsAudio);
	TTMEvaTetherLocal::TTMEvaTetherDestroyLoop(SelfReelAudio);
	Super::EndPlay(EndPlayReason);
}

void UEvaTetherComponent::OnRep_Reel(AEvaTetherReel* OldReel)
{
	if (!Reel && OldReel)
	{
		LastReel = OldReel;
		LastUnclipTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	}
	if (Reel && Reel != OldReel)
	{
		PlayClipOnSound();
	}
}

void UEvaTetherComponent::PlayClipOnSound()
{
	using namespace TTMEvaTetherLocal;
	const UWorld* World = GetWorld();
	if (!Reel || !World || IsNetMode(NM_DedicatedServer) || World->GetTimeSeconds() - BeginPlayTime < TTMEvaTetherClipSoundQuietSeconds)
	{
		return;
	}
	if (USoundBase* Sound = TTMEva::LoadEvaSfx(TEXT("SFX_ClipOn")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Reel->GetCableStartTransform().GetLocation());
	}
}

void UEvaTetherComponent::NotifyMovePuff(const FVector& ThrustDir, bool bPushOff)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	// Replayed moves (a client correcting itself) already showed their puffs
	if (!Character || Character->bClientUpdating || ThrustDir.IsNearlyZero())
	{
		return;
	}
	// The gas goes the other way
	const FVector GasDir = -ThrustDir.GetSafeNormal();
	PlayPuffLook(GasDir, bPushOff);
	if (Character->HasAuthority())
	{
		// Everyone else (the owner predicted it, the server just played it)
		MulticastPuff(GasDir, bPushOff);
	}
}

void UEvaTetherComponent::MulticastPuff_Implementation(FVector_NetQuantizeNormal GasDir, bool bPushOff)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || Character->HasAuthority() || Character->IsLocallyControlled())
	{
		return;
	}
	PlayPuffLook(GasDir, bPushOff);
}

void UEvaTetherComponent::NotifyMoveSound(ETTMEvaMoveSound Sound, float Speed)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UWorld* World = GetWorld();
	const int32 Index = static_cast<int32>(Sound);
	if (!Character || !World || Character->bClientUpdating || Index < 0 || Index >= static_cast<int32>(ETTMEvaMoveSound::Count))
	{
		return;
	}
	if ((Sound == ETTMEvaMoveSound::HullBump && Speed < HullBumpMinSpeedCmS)
		|| (Sound == ETTMEvaMoveSound::TetherTwang && Speed < TetherTwangMinSpeedCmS))
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const double Repeat = MoveSoundRepeatSeconds * (Sound == ETTMEvaMoveSound::TetherTwang ? 2.0 : 1.0);
	if (Now - LastMoveSoundTime[Index] < Repeat)
	{
		return;
	}
	LastMoveSoundTime[Index] = Now;
	PlayMoveSound(Sound);
	if (Character->HasAuthority())
	{
		MulticastMoveSound(static_cast<uint8>(Sound));
	}
}

void UEvaTetherComponent::MulticastMoveSound_Implementation(uint8 Sound)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || Character->HasAuthority() || Character->IsLocallyControlled() || Sound >= static_cast<uint8>(ETTMEvaMoveSound::Count))
	{
		return;
	}
	PlayMoveSound(static_cast<ETTMEvaMoveSound>(Sound));
}

void UEvaTetherComponent::PlayMoveSound(ETTMEvaMoveSound Sound)
{
	const AActor* Owner = GetOwner();
	const TCHAR* Name = TTMEvaTetherLocal::TTMEvaTetherMoveSoundName(Sound);
	if (!Owner || !Name || IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	if (USoundBase* Wave = TTMEva::LoadEvaSfx(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Wave, Owner->GetActorLocation());
	}
}

void UEvaTetherComponent::UpdateLoopSounds()
{
	using namespace TTMEvaTetherLocal;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	const UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement());
	USceneComponent* Body = Character->GetRootComponent();
	// Hand over hand: moving on a rail (proxies: the replicated rail and velocity), with a little hysteresis
	bool bHands = false;
	if (Move && Move->IsOnRail() && !Move->IsBraced())
	{
		const float Speed = Move->Velocity.Size();
		const bool bWasOn = RailHandsAudio && RailHandsAudio->IsPlaying();
		bHands = Speed > (bWasOn ? RailHandsStopSpeedCmS : RailHandsStartSpeedCmS);
	}
	TTMEvaTetherUpdateLoop(RailHandsAudio, bHands, TEXT("SFX_RailHands"), Body);
	// The backpack winch: floating, clipped, holding self-reel (replicated to the other machines)
	TTMEvaTetherUpdateLoop(SelfReelAudio, Move && Move->IsSelfReeling() && Reel != nullptr, TEXT("SFX_SelfReel"), Body);
}

void UEvaTetherComponent::PlayPuffLook(const FVector& GasDir, bool bPushOff)
{
	using namespace TTMEvaTetherLocal;
	if (IsNetMode(NM_DedicatedServer) || !GetWorld())
	{
		return;
	}
	// The sound: a random puff variant, plus the springy shove for a push-off
	{
		const UEvaSuitComponent* SoundSuit = UEvaSuitComponent::Get(GetOwner());
		const UStaticMeshComponent* SoundPack = SoundSuit ? SoundSuit->GetBackpackMesh() : nullptr;
		const FVector At = SoundPack && SoundPack->DoesSocketExist(TTMEvaTetherPuffSocket)
			? SoundPack->GetSocketLocation(TTMEvaTetherPuffSocket) : (GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector);
		const FString Variant = FString::Printf(TEXT("SFX_PuffJet_%02d"), FMath::RandRange(1, TTMEvaTetherPuffVariants));
		if (USoundBase* Jet = TTMEva::LoadEvaSfx(*Variant))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Jet, At);
		}
		if (bPushOff)
		{
			if (USoundBase* Shove = TTMEva::LoadEvaSfx(TEXT("SFX_PushOff")))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Shove, GetOwner() ? GetOwner()->GetActorLocation() : At);
			}
		}
	}
	UNiagaraSystem* System = PuffSystemAsset.Get();
	if (!System && !PuffSystemAsset.IsNull())
	{
		// Not imported yet: skip quietly (LoadSynchronous would warn on every puff)
		const FString PackageName = PuffSystemAsset.ToSoftObjectPath().GetLongPackageName();
		if (!PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
		{
			System = PuffSystemAsset.LoadSynchronous();
		}
	}
	if (!System)
	{
		return;
	}
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(GetOwner());
	UStaticMeshComponent* Backpack = Suit ? Suit->GetBackpackMesh() : nullptr;
	UNiagaraComponent* Puff = nullptr;
	if (Backpack && Backpack->DoesSocketExist(TTMEvaTetherPuffSocket))
	{
		Puff = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Backpack, TTMEvaTetherPuffSocket, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::SnapToTarget, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
	}
	else if (const AActor* Owner = GetOwner())
	{
		// No suit art: behind the back
		const FVector Back = Owner->GetActorLocation() - Owner->GetActorForwardVector() * TTMEvaTetherBackOffsetCm
			+ FVector::UpVector * TTMEvaTetherBackUpCm;
		Puff = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Back, GasDir.Rotation(), FVector::OneVector,
			/*bAutoDestroy*/ true, /*bAutoActivate*/ false);
	}
	if (!Puff)
	{
		return;
	}
	Puff->SetVariableVec3(TTMEvaTetherPuffDirectionParam, GasDir);
	Puff->SetVariableFloat(TTMEvaTetherPuffBurstParam, bPushOff ? 1.0f : 0.0f);
	// Behind the wearer: the wearer never sees it (README "NS_SuitPuff")
	Puff->SetOwnerNoSee(Backpack != nullptr);
	Puff->Activate(true);
}

float UEvaTetherComponent::GetLineOutCm() const
{
	const AActor* Owner = GetOwner();
	if (!Reel || !Owner)
	{
		return 0.0f;
	}
	return FTTMEvaTetherPath::Make(this, Reel->GetDRingLocation(), IsOutside(Cast<ACharacter>(Owner))).LengthTo(Owner->GetActorLocation());
}

bool UEvaTetherComponent::GetConstraintDRing(FVector& OutDRing) const
{
	if (Reel)
	{
		OutDRing = Reel->GetDRingLocation();
		return true;
	}
	const AEvaTetherReel* Last = LastReel.Get();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Last && Now - LastUnclipTime <= UEvaPhysicsSettings::GetTuning().SuitGraceSeconds + TTMEvaTetherLocal::TTMEvaTetherUnclipGraceExtraSeconds)
	{
		OutDRing = Last->GetDRingLocation();
		return true;
	}
	return false;
}

uint16 UEvaTetherComponent::GetLimitForMove() const
{
	return static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(LimitCm), 0, 65535));
}

bool UEvaTetherComponent::ServerClipOn(AEvaTetherReel* InReel)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!InReel || !Character || !Character->HasAuthority())
	{
		return false;
	}
	if (Reel == InReel)
	{
		return true;
	}
	if (InReel->GetClippedCharacter() && InReel->GetClippedCharacter() != Character)
	{
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s can't clip on to %s: %s is on that line."), *GetNameSafe(Character), *GetNameSafe(InReel),
			*GetNameSafe(InReel->GetClippedCharacter()));
		return false;
	}
	if (Reel)
	{
		ServerUnclip(TEXT("clipping on to another reel"));
	}
	Reel = InReel;
	InReel->ServerSetClippedCharacter(Character);
	// The listen host hears it here (OnRep_Reel is the clients')
	PlayClipOnSound();
	LimitCm = LineLengthCm;
	bLockHeld = false;
	bArrivalReel = false;
	bJammed = false;
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s clipped on to %s (line %.0f m)."), *GetNameSafe(Character), *GetNameSafe(InReel), LineLengthCm / 100.0f);
	return true;
}

void UEvaTetherComponent::ServerUnclip(const TCHAR* Why)
{
	if (!Reel || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (Reel->GetClippedCharacter() == GetOwner())
	{
		Reel->ServerSetClippedCharacter(nullptr);
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s unclipped from %s (%s)."), *GetNameSafe(GetOwner()), *GetNameSafe(Reel), Why);
	LastReel = Reel;
	LastUnclipTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Reel = nullptr;
	bArrivalReel = false;
	bJammed = false;
	bLockHeld = false;
	LimitCm = LineLengthCm;
}

void UEvaTetherComponent::SetMaxLengthCm(float LengthCm)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	LineLengthCm = FMath::RoundToFloat(FMath::Clamp(LengthCm, 200.0f, 6000.0f));
	LimitCm = FMath::Min(LimitCm, LineLengthCm);
	UE_LOG(LogEVA, Log, TEXT("[EVA] %s: tether line set to %.1f m."), *GetNameSafe(GetOwner()), LineLengthCm / 100.0f);
}

int32 UEvaTetherComponent::ArrivalReelIn(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 0;
	}
	int32 Count = 0;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		UEvaTetherComponent* Tether = Get(*It);
		if (Tether && Tether->IsClipped() && IsOutside(*It))
		{
			Tether->ServerSetArrivalReel(true);
			++Count;
		}
	}
	UE_LOG(LogEVA, Log, TEXT("[EVA] Arrival: reeling in %d spacewalker(s)."), Count);
	return Count;
}

void UEvaTetherComponent::ServerSetArrivalReel(bool bOn)
{
	if (GetOwner() && GetOwner()->HasAuthority() && bArrivalReel != bOn)
	{
		bArrivalReel = bOn && IsClipped();
	}
}

bool UEvaTetherComponent::WasArrivalSetDownWithin(double Seconds) const
{
	const UWorld* World = GetWorld();
	return World && LastArrivalSetDownTime >= 0.0 && World->GetTimeSeconds() - LastArrivalSetDownTime <= Seconds;
}

void UEvaTetherComponent::ServerSetDownInAirlock(int32 Slot)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	if (UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()))
	{
		Move->ExitEva();
		Move->Velocity = FVector::ZeroVector;
	}
	// What they hold comes with them (F6b: a hull plate held through the reel-in), kept in their hands
	const UGrabberComponent* Grabber = Character->FindComponentByClass<UGrabberComponent>();
	const UGrabbableComponent* Held = Grabber ? Grabber->GetHeldGrabbable() : nullptr;
	AActor* HeldActor = Held ? Held->GetOwner() : nullptr;
	const FVector Before = Character->GetActorLocation();
	FVector Spot;
	if (TTMEvaAccess::GetInsideSetDownLocation(this, Slot, Spot))
	{
		Character->TeleportTo(Spot, Character->GetActorRotation(), false, true);
	}
	const FVector Moved = Character->GetActorLocation() - Before;
	if (HeldActor && !Moved.IsNearlyZero())
	{
		HeldActor->SetActorLocation(HeldActor->GetActorLocation() + Moved, false, nullptr, ETeleportType::ResetPhysics);
		if (UPrimitiveComponent* HeldBody = Held->GetPhysicsBody())
		{
			HeldBody->WakeAllRigidBodies();
		}
		UE_LOG(LogEVA, Log, TEXT("[EVA] Set down: %s comes along in %s's hands (%.0f cm)."), *HeldActor->GetName(), *GetNameSafe(Character), Moved.Size());
	}
	LastArrivalSetDownTime = GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;
	ServerUnclip(TEXT("set down in the airlock at the docking brake"));
	UE_LOG(LogEVA, Log, TEXT("[EVA] Hauled in by the tether: %s (set down in the airlock)."), *GetNameSafe(Character));
	OnArrivalSetDown.Broadcast(Character);
}

void UEvaTetherComponent::ServerResolveClientTether(bool bClientClipped, uint16 ClientLimitCm, bool bClientArrival, float WindowSeconds,
	bool& bOutClipped, uint16& OutLimitCm, bool& bOutArrival) const
{
	bOutClipped = IsClipped();
	OutLimitCm = bOutClipped ? GetLimitForMove() : 0;
	bOutArrival = bOutClipped && bArrivalReel;

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Oldest = Now - WindowSeconds;
	const float Tolerance = UEvaPhysicsSettings::GetTuning().TetherLimitToleranceCm;

	bool bClippedMatch = bClientClipped == bOutClipped;
	bool bArrivalMatch = bClientArrival == bOutArrival;
	float MinLimit = bOutClipped ? static_cast<float>(OutLimitCm) : TNumericLimits<float>::Max();
	float MaxLimit = bOutClipped ? static_cast<float>(OutLimitCm) : -TNumericLimits<float>::Max();
	for (const FTetherSample& Sample : History)
	{
		if (Sample.Time < Oldest)
		{
			continue;
		}
		bClippedMatch |= Sample.bClipped == bClientClipped;
		if (Sample.bClipped)
		{
			bArrivalMatch |= Sample.bArrival == bClientArrival;
			MinLimit = FMath::Min(MinLimit, static_cast<float>(Sample.LimitCm));
			MaxLimit = FMath::Max(MaxLimit, static_cast<float>(Sample.LimitCm));
		}
	}
	if (!bClippedMatch)
	{
		return;
	}
	if (!bClientClipped)
	{
		bOutClipped = false;
		OutLimitCm = 0;
		bOutArrival = false;
		return;
	}
	const float ClientLimit = static_cast<float>(ClientLimitCm);
	if (MinLimit <= MaxLimit && ClientLimit >= MinLimit - Tolerance && ClientLimit <= MaxLimit + Tolerance)
	{
		bOutClipped = true;
		OutLimitCm = ClientLimitCm;
		bOutArrival = bArrivalMatch ? bClientArrival : bOutArrival;
	}
}

void UEvaTetherComponent::SetSelfReelInput(bool bHeld)
{
	bSelfReelInput = bHeld;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()))
		{
			Move->SetSelfReelInput(bHeld);
		}
	}
}

void UEvaTetherComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		ServerUpdateLimit(DeltaTime);
		ServerRecordHistory();
	}
	UpdateCable();
	UpdateCameraSway(DeltaTime);
	UpdateLoopSounds();
	// The rear door's pawn wall for other players' spacewalkers (the owner and the server do it in the move)
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && Character->GetLocalRole() == ROLE_SimulatedProxy)
	{
		FEvaMovementSim::SyncDoorPawnWall(Character, TTMEvaAccess::IsSuited(Character), IsOutside(Character), IsClipped(),
			UPeoplePullComponent::IsPullActiveNow(Character));
	}
}

void UEvaTetherComponent::ServerUpdateLimit(float DeltaTime)
{
	if (!Reel)
	{
		bJammed = false;
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UToTheMoonCharacterMovementComponent* Move = Character ? Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	const float LineOut = GetLineOutCm();
	const float MinLength = FMath::Min(T.TetherMinLengthCm, LineLengthCm);
	float NewLimit = LimitCm;
	bool bNewJammed = false;

	if (bArrivalReel && Move && !Move->IsOutside())
	{
		// Home: back inside the airlock room
		bArrivalReel = false;
		UE_LOG(LogEVA, Log, TEXT("[EVA] %s reeled back inside by the arrival reel-in."), *GetNameSafe(Character));
	}
	if (bArrivalReel)
	{
		NewLimit = FMath::Max(MinLength, FMath::Min(LimitCm, LineOut) - T.ArrivalReelSpeedCmS * DeltaTime);
	}
	else if (Reel->IsCranking())
	{
		if (Move && Move->IsBraced())
		{
			// A braced spacewalker holds the line: the crank stalls ("LINE JAMMED")
			NewLimit = FMath::Min(LimitCm, FMath::Max(LineOut, MinLength));
			bNewJammed = true;
		}
		else
		{
			NewLimit = FMath::Max(MinLength, FMath::Min(LimitCm, LineOut) - T.CrankSpeedCmS * DeltaTime);
		}
		bLockHeld = Reel->IsLocked();
	}
	else if (Reel->IsLocked())
	{
		if (!bLockHeld)
		{
			// LOCK: the line is held at the length out now
			NewLimit = FMath::Clamp(LineOut, MinLength, LineLengthCm);
			bLockHeld = true;
			UE_LOG(LogEVA, Log, TEXT("[EVA] %s: LOCK holds the line at %.1f m."), *GetNameSafe(Character), NewLimit / 100.0f);
		}
	}
	else
	{
		// Free: the line pays out as they move
		NewLimit = LineLengthCm;
		bLockHeld = false;
	}
	LimitCm = FMath::RoundToFloat(FMath::Clamp(NewLimit, 0.0f, LineLengthCm));
	bJammed = bNewJammed;
}

void UEvaTetherComponent::ServerRecordHistory()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	FTetherSample Sample;
	Sample.Time = Now;
	Sample.bClipped = IsClipped();
	Sample.LimitCm = Sample.bClipped ? GetLimitForMove() : 0;
	Sample.bArrival = Sample.bClipped && bArrivalReel;
	History.Add(Sample);
	int32 Expired = 0;
	while (Expired < History.Num() && History[Expired].Time < Now - TTMEvaTetherLocal::TTMEvaTetherHistorySeconds)
	{
		++Expired;
	}
	if (Expired > 0)
	{
		History.RemoveAt(0, Expired, EAllowShrinking::No);
	}
}

void UEvaTetherComponent::UpdateCable()
{
	using namespace TTMEvaTetherLocal;
	if (!CableMesh)
	{
		return;
	}
	const AActor* Owner = GetOwner();
	if (!Reel || !Owner)
	{
		if (CableInstances > 0)
		{
			CableMesh->ClearInstances();
			CableInstances = 0;
		}
		CableMesh->SetVisibility(false);
		if (CableNearMesh)
		{
			if (CableNearInstances > 0)
			{
				CableNearMesh->ClearInstances();
				CableNearInstances = 0;
			}
			CableNearMesh->SetVisibility(false);
		}
		if (HookMesh)
		{
			HookMesh->SetVisibility(false);
		}
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	// Cosmetic ends: the D-ring mesh's Ring socket and the suit's TetherPoint (the physics path decides the bends: the
	// hatch centre outside, and the hatch rim for a spacewalker behind the hatch plane)
	const FTransform StartAt = Reel->GetCableStartTransform();
	const FTransform EndAt = GetSuitEndTransform();
	const FVector Start = StartAt.GetLocation();
	const FVector Back = EndAt.GetLocation();
	const FVector PawnAt = Owner->GetActorLocation();
	const FTTMEvaTetherPath Path = FTTMEvaTetherPath::Make(this, Reel->GetDRingLocation(), IsOutside(Cast<ACharacter>(Owner)));
	TArray<FVector, TInlineAllocator<40>> Bends;
	Bends.Add(Start);
	// Outside: the hatch centre, the door's mouth; wrapped, across the aft face to its edge, the hull's corners on the way,
	// over the fin, along the cone
	FTTMEvaTetherPath::FBends Route;
	const bool bWrapped = Path.GetBends(PawnAt, Route) == FTTMEvaTetherPath::ERoute::Wrapped;
	Bends.Append(Route);
	Bends.Add(Back);
	const int32 Legs = Bends.Num() - 1;
	float Total = 0.0f;
	for (int32 Leg = 0; Leg < Legs; ++Leg)
	{
		Total += static_cast<float>(FVector::Dist(Bends[Leg], Bends[Leg + 1]));
	}
	const float Sag = FMath::Clamp(LimitCm - Total, 0.0f, T.CableMaxSagCm);
	Total = FMath::Max(Total, 1.0f);

	// The art line keeps its 1 m pieces about 1 m long (its twist stays even); the placeholder uses the tuning count.
	// Each leg gets its share (at least one piece); only the last, free leg sags.
	const int32 Segments = FMath::Max(bSegmentArt ? FMath::Clamp(FMath::CeilToInt(Total / TTMEvaTetherSegmentMeshCm), 2, 48)
		: FMath::Clamp(T.CableSegments, 2, 48), Legs);
	TArray<FVector, TInlineAllocator<52>> Points;
	Points.Add(Start);
	int32 Used = 0;
	for (int32 Leg = 0; Leg < Legs; ++Leg)
	{
		const bool bLast = Leg == Legs - 1;
		const float LegCm = static_cast<float>(FVector::Dist(Bends[Leg], Bends[Leg + 1]));
		const int32 Pieces = bLast ? Segments - Used
			: FMath::Clamp(FMath::RoundToInt(Segments * LegCm / Total), 1, Segments - Used - (Legs - 1 - Leg));
		Used += Pieces;
		for (int32 Index = 1; Index <= Pieces; ++Index)
		{
			const float Alpha = static_cast<float>(Index) / Pieces;
			const float Drop = bLast ? 4.0f * Alpha * (1.0f - Alpha) * Sag : 0.0f;
			FVector Point = FMath::Lerp(Bends[Leg], Bends[Leg + 1], Alpha) - FVector::UpVector * Drop;
			if (bWrapped && Drop > 0.0f)
			{
				Path.PushOutOfHull(Point);	// the slack rests on the hull (the crown, the cone, the fin's side), never in it
			}
			Points.Add(Point);
		}
	}

	// A1: the last CableOwnerHideCm (from the backpack) goes to the owner-no-see mesh, split exactly there
	int32 FirstNear = Points.Num() - 1;
	if (CableNearMesh && T.CableOwnerHideCm > 0.0f)
	{
		float FromBack = 0.0f;
		for (int32 Index = Points.Num() - 1; Index > 0; --Index)
		{
			const float Piece = static_cast<float>(FVector::Dist(Points[Index], Points[Index - 1]));
			if (FromBack + Piece >= T.CableOwnerHideCm)
			{
				const float Cut = (T.CableOwnerHideCm - FromBack) / FMath::Max(Piece, KINDA_SMALL_NUMBER);
				if (Cut > KINDA_SMALL_NUMBER && Cut < 1.0f - KINDA_SMALL_NUMBER)
				{
					Points.Insert(FMath::Lerp(Points[Index], Points[Index - 1], Cut), Index);
					FirstNear = Index;
				}
				else
				{
					FirstNear = Cut >= 1.0f - KINDA_SMALL_NUMBER ? Index - 1 : Index;
				}
				break;
			}
			FromBack += Piece;
			FirstNear = Index - 1;
		}
	}

	const float Thick = T.CableThicknessCm / TTMEvaTetherCylinderSizeCm;
	auto MakePiece = [this, Thick](const FVector& From, const FVector& To)
	{
		const FVector Along = To - From;
		const float Length = Along.Size();
		if (bSegmentArt)
		{
			// SM_Tether_Segment: pivot at the start, 1 m along +X, stretched to the piece
			const FQuat Rotation = Length > KINDA_SMALL_NUMBER ? FRotationMatrix::MakeFromX(Along / Length).ToQuat() : FQuat::Identity;
			return FTransform(Rotation, From, FVector(FMath::Max(Length, 0.1f) / TTMEvaTetherSegmentMeshCm, 1.0f, 1.0f));
		}
		// The cylinder: centred, its axis is Z
		const FQuat Rotation = Length > KINDA_SMALL_NUMBER ? FQuat::FindBetweenNormals(FVector::UpVector, Along / Length) : FQuat::Identity;
		return FTransform(Rotation, (From + To) * 0.5f, FVector(Thick, Thick, FMath::Max(Length, 0.1f) / TTMEvaTetherCylinderSizeCm));
	};
	auto FillMesh = [&Points, &MakePiece](UInstancedStaticMeshComponent* Mesh, int32& InUse, int32 FirstPoint, int32 LastPoint)
	{
		const int32 Needed = FMath::Max(LastPoint - FirstPoint, 0);
		if (InUse != Needed)
		{
			Mesh->ClearInstances();
			for (int32 Index = 0; Index < Needed; ++Index)
			{
				Mesh->AddInstance(FTransform::Identity, true);
			}
			InUse = Needed;
		}
		for (int32 Index = 0; Index < Needed; ++Index)
		{
			Mesh->UpdateInstanceTransform(Index, MakePiece(Points[FirstPoint + Index], Points[FirstPoint + Index + 1]), true,
				Index == Needed - 1, true);
		}
		Mesh->SetVisibility(Needed > 0);
	};
	FillMesh(CableMesh, CableInstances, 0, FirstNear);
	if (CableNearMesh)
	{
		FillMesh(CableNearMesh, CableNearInstances, FirstNear, Points.Num() - 1);
	}

	if (HookMesh && HookMesh->GetInstanceCount() == 2)
	{
		FTransform RingHook = StartAt;
		RingHook.SetScale3D(FVector::OneVector);
		HookMesh->UpdateInstanceTransform(0, RingHook, true, false, true);
		HookMesh->UpdateInstanceTransform(1, EndAt, true, true, true);
		HookMesh->SetVisibility(true);
	}
}

FTransform UEvaTetherComponent::GetSuitEndTransform()
{
	using namespace TTMEvaTetherLocal;
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FTransform::Identity;
	}
	// The suit's backpack (gameplay-coder's UEvaSuitComponent), else any part with the TetherPoint socket
	const UEvaSuitComponent* Suit = UEvaSuitComponent::Get(Owner);
	UStaticMeshComponent* Backpack = Suit ? Suit->GetBackpackMesh() : nullptr;
	if (Backpack && Backpack->DoesSocketExist(TTMEvaTetherPointSocket))
	{
		TetherPointPart = Backpack;
	}
	UStaticMeshComponent* Part = TetherPointPart.Get();
	if (!Part || !Part->IsVisible() || !Part->DoesSocketExist(TTMEvaTetherPointSocket))
	{
		Part = nullptr;
		TInlineComponentArray<UStaticMeshComponent*> Parts(Owner);
		for (UStaticMeshComponent* Candidate : Parts)
		{
			if (Candidate && Candidate != CableMesh && Candidate != CableNearMesh && Candidate != HookMesh && Candidate->IsVisible()
				&& Candidate->DoesSocketExist(TTMEvaTetherPointSocket))
			{
				Part = Candidate;
				break;
			}
		}
		TetherPointPart = Part;
	}
	if (Part)
	{
		FTransform At = Part->GetSocketTransform(TTMEvaTetherPointSocket, RTS_World);
		At.SetScale3D(FVector::OneVector);
		return At;
	}
	// No suit art: behind and above the capsule centre, the hook pointing backward
	const FVector Backward = -Owner->GetActorForwardVector();
	const FVector Back = Owner->GetActorLocation() + Backward * TTMEvaTetherBackOffsetCm + FVector::UpVector * TTMEvaTetherBackUpCm;
	return FTransform(FRotationMatrix::MakeFromX(Backward).ToQuat(), Back);
}

void UEvaTetherComponent::UpdateCameraSway(float DeltaTime)
{
	using namespace TTMEvaTetherLocal;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->IsLocallyControlled())
	{
		return;
	}
	if (!SwayCamera.IsValid())
	{
		SwayCamera = Character->FindComponentByClass<UCameraComponent>();
	}
	UCameraComponent* Camera = SwayCamera.Get();
	if (!Camera)
	{
		return;
	}
	const FEvaPhysicsTuning& T = UEvaPhysicsSettings::GetTuning();
	const UToTheMoonCharacterMovementComponent* Move = Cast<UToTheMoonCharacterMovementComponent>(Character->GetCharacterMovement());
	FVector TargetWorld = FVector::ZeroVector;
	if (Move && Move->IsOnRail())
	{
		if (const UShipNavComponent* Nav = UShipNavComponent::Get(this))
		{
			TargetWorld = (Nav->GetFeltPushWorldCmS2() * T.RailSwayCmPerCmS2).GetClampedToMaxSize(T.RailMaxSwayCm);
		}
	}
	SmoothedSway = FMath::VInterpTo(SmoothedSway, TargetWorld, DeltaTime, TTMEvaTetherSwayInterpSpeed);
	const USceneComponent* Parent = Camera->GetAttachParent();
	const FVector Local = Parent ? Parent->GetComponentTransform().InverseTransformVectorNoScale(SmoothedSway) : SmoothedSway;
	if (!Local.Equals(AppliedSway, 0.01f))
	{
		Camera->AddRelativeLocation(Local - AppliedSway);
		AppliedSway = Local;
	}
}
