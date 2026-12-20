// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TaxiRoute.generated.h"

class USplineComponent;

/**
 *  Earth launch E1 (Docs/EarthLaunch_Plan.md, "Taxi"): the taxi line in the FIELD FRAME, metres. The field frame is fixed to
 *  the airfield: its origin is where the main gear touches the apron with the ship parked at the gate (AShipExteriorRoot::
 *  GroundContactPointCm), +X the ship's nose at the gate, +Y its right, heading 0 = as parked. The line is where the NOSE
 *  WHEEL goes (the course ball shows the nose wheel's offset from it).
 *  Dense samples every ~0.5 m: position, heading (deg, + = right of the gate heading), distance along, curvature (1/m,
 *  + = turning right). Any side (every machine builds the same one from the level).
 */
struct TOTHEMOON_API FShipTaxiRoute
{
	TArray<FVector2D> Points;
	TArray<float> Headings;
	TArray<float> Distances;
	TArray<float> Curvatures;

	/** Distance along the line of the hold-short bar (m); negative = none. */
	float HoldShortAlongM = -1.0f;

	/** Where the route came from, for the logs ("default", "TaxiRoute_1"). */
	FString Source;

	bool IsValid() const { return Points.Num() >= 2; }
	float GetLength() const { return Distances.Num() > 0 ? Distances.Last() : 0.0f; }

	/** The line's point and heading (deg) at S metres along (clamped to the ends; past the end it runs on straight). */
	FVector2D GetPointAt(float AlongM, float* OutHeadingDeg = nullptr, float* OutCurvature = nullptr) const;

	/**
	 *  Projects P onto the line: the nearest sample within a window round Hint (or all of it when Hint < 0), refined on its
	 *  segment. OutAlongM = distance along (past the end: extended straight), OutCrossM = sideways offset (+ = right of the
	 *  line), returns the sample index (the next call's hint).
	 */
	int32 Project(const FVector2D& P, int32 Hint, float& OutAlongM, float& OutCrossM) const;

	/**
	 *  The nearest point of the whole line at or after MinAlongM (no extension before it; past the end: extended straight).
	 *  For a ship far off the line, or behind where it got to: it never answers with a point behind MinAlongM. OutCrossM is
	 *  the distance to that point, signed by the line's side (+ = right). Returns the sample index (a hint for Project).
	 */
	int32 ProjectAhead(const FVector2D& P, float MinAlongM, float& OutAlongM, float& OutCrossM) const;

	/** Builds the samples from corner points (metres, field frame) with each inner corner rounded by a circular arc. */
	static FShipTaxiRoute FromPolyline(const TArray<FVector2D>& Corners, float FilletRadiusM, float StepM = 0.5f);

	/**
	 *  The default line, matching the E2 art layout (build_earthfield.py, earthfield_previews): from the gate straight out
	 *  57 m, a 25 m left turn onto taxiway A, 322.5 m north to runway 27's centreline, a 25 m right turn, and 30 m of
	 *  straight runway to the line-up point (HF (115, -322.5) m). About 413 m. Hold-short bar 52.5 m short of the runway centreline. In HF terms (the hull
	 *  frame, mains at HF X 9 m): taxiway A at HF X 60 m, the runway centreline at HF Y -322.5 m.
	 */
	static FShipTaxiRoute MakeDefault();

	/** Fills Headings, Distances and Curvatures from Points. */
	void Finish();
};

/**
 *  Earth launch E1: the taxi line as a level spline (optional). Place one anywhere in the level (location does not matter,
 *  only the spline's world points), laid along the painted line from the gate to the line-up point, with the ship parked at
 *  the gate. Tag it ShipExterior_Ground so it moves with the field (it draws nothing). AShipExteriorRoot reads it at
 *  BeginPlay and turns it into the field frame; without one the code's default line (FShipTaxiRoute::MakeDefault) is used.
 *  The spline's Z is ignored (flat field). Server and clients both read it (the course ball and the debug draw).
 */
UCLASS()
class TOTHEMOON_API ATaxiRoute : public AActor
{
	GENERATED_BODY()

public:

	ATaxiRoute();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Taxi")
	TObjectPtr<USplineComponent> Spline;

	/** Distance along the spline (m) of the hold-short bar; negative = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi")
	float HoldShortAlongM = -1.0f;

	/** Sample spacing (m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxi", meta = (ClampMin = "0.1", ClampMax = "5"))
	float SampleStepM = 0.5f;
};
