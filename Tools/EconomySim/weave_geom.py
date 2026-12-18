"""F7a.3 AUTO weave against the built asteroid field (To the Moon). Feeds WEAVE_CROSSER / WEAVE_DRIFTERS in damage_sim.py.

A ship weaving +-A m sideways with a period of P s meets:
  - crossers aimed before the weave began (the ship is somewhere on its sine when it reaches the crossing point),
  - crossers re-aimed while it weaves by the built AsteroidField::ApplyReaim, which predicts the ship's position from its
    velocity at the snapshot (lateral part included) 400-1,200 m ahead,
  - drifters, which the field re-rolls only 8 m clear of the STRAIGHT path (hull + rock + DrifterClearanceM).
Frontal cross-section of the compound hull (FAsteroidHullShape defaults: fuselage r 2.2, wing plate +-4.5 m, pods at
+-3.1 m), ship frame with the pivot at HF (15, 0, 1.85). Crossers aim with CrosserMissFactor 2 (miss radius uniform in
0..2 x (HullRadiusM 3.2 + rock radius)).

Usage:  python weave_geom.py [A metres, default 15] [P seconds, default 6]
"""
import math
import random
import sys

A = float(sys.argv[1]) if len(sys.argv) > 1 else 15.0
P = float(sys.argv[2]) if len(sys.argv) > 2 else 6.0
W = 2 * math.pi / P
V = 120.0                       # AUTO cruise, m/s
HULL_R = 3.2                    # the crossers' aim scale capsule radius (FAsteroidFieldSpec::HullRadiusM)
MISS_FACTOR = 2.0               # CrosserMissFactor
RADII = {"S": 1.5, "M": 4.0, "L": 10.0}
N_DRIFT = {"S": 40, "M": 28, "L": 12}
HALF_Y, HALF_Z = 120 + 15, 80 + 15          # lane half width / height + DrifterWallMarginM
CLEAR = 8.0                     # DrifterClearanceM
LEAD, EVERY = 400.0, 800.0      # ReaimLeadM, ReaimEveryM
rnd = random.Random(7)


def dist(y, z):
    """Distance from a point in the frontal plane to the hull's cross-section (negative inside)."""
    d_f = math.hypot(y, z + 0.1) - 2.2
    dy = max(abs(y) - 4.5, 0.0)
    dz = max(abs(z + 1.32) - 0.15, 0.0)
    d_w = math.hypot(dy, dz)
    d_p = math.hypot(abs(y) - 3.1, z + 1.81) - 0.34
    return min(d_f, d_w, d_p)


def crosser_p(size, err_fn, n=200000):
    r = RADII[size]
    rm = MISS_FACTOR * (HULL_R + r)
    hits = 0
    for _ in range(n):
        m = rnd.uniform(0, rm)
        a = rnd.uniform(0, 2 * math.pi)
        e = err_fn()
        if dist(m * math.cos(a) - e, m * math.sin(a)) < r:
            hits += 1
    return hits / n


def err_none():
    return 0.0


def err_phase():
    """Aimed before the weave began: the ship is somewhere on its sine at the crossing."""
    return A * math.sin(rnd.uniform(0, 2 * math.pi))


def err_extrap():
    """Re-aimed while weaving: y0 + vy * dt predicted, the sine is where it is."""
    ph = rnd.uniform(0, 2 * math.pi)
    dt = rnd.uniform(LEAD, LEAD + EVERY) / V
    pred = A * math.sin(ph) + A * W * math.cos(ph) * dt
    return A * math.sin(ph + W * dt) - pred


def drifter_hits(size, n=400000):
    """Expected drifter contacts for a ship weaving the whole field (uniform phase)."""
    r = RADII[size]
    excl = HULL_R + r + CLEAR
    hits = 0
    tried = 0
    while tried < n:
        y, z = rnd.uniform(-HALF_Y, HALF_Y), rnd.uniform(-HALF_Z, HALF_Z)
        if math.hypot(y, z) < excl:
            continue                     # re-rolled at generation
        tried += 1
        if abs(y) > A + 4.5 + r + 1 or abs(z) > 4 + r:
            continue
        s = A * math.sin(rnd.uniform(0, 2 * math.pi))
        if dist(y - s, z) < r:
            hits += 1
    return N_DRIFT[size] * hits / n


def main():
    print(f"weave +-{A:.1f} m, period {P:.0f} s (peak lateral speed {A*W:.1f} m/s)")
    for s in ("S", "M", "L"):
        p0 = crosser_p(s, err_none)
        pp = crosser_p(s, err_phase)
        pe = crosser_p(s, err_extrap)
        print(f"  crosser {s}: straight {p0:.3f} | weave, aimed before it began {pp:.3f} (x{pp/p0:.2f}) | weave, re-aimed "
              f"by the built snapshot (lateral v extrapolated) {pe:.3f} (x{pe/p0:.2f})")
    tot = 0.0
    for s in ("S", "M", "L"):
        h = drifter_hits(s)
        tot += h
        print(f"  drifters {s}: {h:.3f} contacts if weaving the whole field")
    print(f"  drifters all sizes: {tot:.3f} contacts a whole field of weaving")


if __name__ == "__main__":
    main()
