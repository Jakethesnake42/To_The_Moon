"""Pillbox P1 measurements M1, M2, M4, M5 from PillboxMeasure logs (physics-netcode).

Usage: python Tools/Tests/flight/pillbox_measure_summary.py Saved/PillboxTest/pillbox_measure_seed*.log

Reads the "[Pillbox] MROCK" lines (APillboxTurret::TickMeasure; one per crosser, see FPillboxMeasureRock in
Source/ToTheMoon/Flight/PillboxTurret.cpp for what each field means) and prints, over every field given:
  M1  wake to contact (hitters) and seconds within 450 / 300 / 150 m while closing
  M2  the eye's direction error at 450 / 150 / 50 m, the frame check (pivot) and the parallax the offset predicts
  M3  (provisional, headless FOV) drawn pixels at 450 / 300 / 150 m for small and medium rocks
  M4  top angular speed from the dome by band, the share of crossers faster than 120 deg/s inside 50-450 m
  M5  blind share (the spec's "ever below the floor inside 450 m"), unshootable share (< 0.5 s above it)
"""
import re
import statistics
import sys

ROCK = re.compile(r"\[Pillbox\] MROCK (.*)$")
FIELD = re.compile(r"\[Pillbox\] MFIELD (.*)$")


def parse(path):
    rocks, fields = [], []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = ROCK.search(line)
            if m:
                rocks.append({k: v for k, v in (kv.split("=", 1) for kv in m.group(1).split())})
                continue
            m = FIELD.search(line)
            if m:
                fields.append(m.group(1).strip())
    return rocks, fields


def num(rock, key):
    try:
        value = float(rock.get(key, "-1"))
    except ValueError:
        return None
    return None if value < 0 else value


def stats(values):
    values = sorted(v for v in values if v is not None)
    if not values:
        return "n/a"
    p = lambda q: values[min(len(values) - 1, int(q * (len(values) - 1) + 0.5))]
    return f"n {len(values)}, median {statistics.median(values):.2f}, p10 {p(0.1):.2f}, p90 {p(0.9):.2f}, max {values[-1]:.2f}"


def main(paths):
    rocks = []
    for path in paths:
        field_rocks, fields = parse(path)
        print(f"{path}: {len(field_rocks)} crossers; " + (" | ".join(fields) if fields else "no MFIELD line"))
        rocks += field_rocks
    if not rocks:
        print("no MROCK lines")
        return 1
    hitters = [r for r in rocks if r.get("hit") == "1"]
    print(f"\nAll fields: {len(rocks)} crossers, {len(hitters)} predicted to hit (AUTO flying)\n")

    print("M1 wake to contact, hitters (s):", stats(num(r, "wake_to_contact") for r in hitters))
    for band in ("450", "300", "150"):
        print(f"M1 seconds within {band} m while closing, all:     ", stats(num(r, "in" + band) for r in rocks))
        print(f"M1 seconds within {band} m while closing, hitters: ", stats(num(r, "in" + band) for r in hitters))

    for band in ("450", "150", "50"):
        print(f"M2 eye error at {band} m (deg):        ", stats(num(r, "err" + band) for r in rocks))
        print(f"M2 frame check at {band} m (deg, ~0):  ", stats(num(r, "frame" + band) for r in rocks))
        print(f"M2 parallax predicted at {band} m (deg):", stats(num(r, "pred" + band) for r in rocks))
        print(f"M2 drawn distance at {band} m (m):     ", stats(num(r, "drawn" + band) for r in rocks))

    for size in ("S", "M"):
        sized = [r for r in rocks if r.get("size") == size]
        for band in ("450", "300", "150"):
            print(f"M3 (provisional) {size} px at {band} m drawn / true:", stats(num(r, "px" + band) for r in sized), "/",
                  stats(num(r, "truepx" + band) for r in sized))

    for key, label in (("top_far", "150-450 m"), ("top_mid", "50-150 m"), ("top_near", "under 50 m (the pass)")):
        print(f"M4 top deg/s {label}:", stats(num(r, key) for r in rocks))
    over = [r for r in rocks if (num(r, "over120") or 0) > 0]
    over_long = [r for r in rocks if (num(r, "over120") or 0) >= 0.25]
    print(f"M4 crossers over 120 deg/s inside 50-450 m: {len(over)} of {len(rocks)} ({100 * len(over) / len(rocks):.1f} %), "
          f"for 0.25 s or more: {len(over_long)} ({100 * len(over_long) / len(rocks):.1f} %)")
    print("M4 seconds over 120 deg/s (those over):", stats(num(r, "over120") for r in over))

    for label, group in (("all", rocks), ("hitters", hitters)):
        if not group:
            continue
        blind = sum(1 for r in group if r.get("blind") == "1")
        unshoot = sum(1 for r in group if r.get("unshoot") == "1")
        print(f"M5 {label}: blind (ever below the floor inside 450 m) {blind} of {len(group)} ({100 * blind / len(group):.1f} %), "
              f"unshootable (< 0.5 s above it) {unshoot} ({100 * unshoot / len(group):.1f} %)")
        print(f"M5 {label}: shootable seconds inside 450 m:", stats(num(r, "shootable") for r in group))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
