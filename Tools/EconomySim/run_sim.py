"""
Milestone 3 cargo run economy sim (To the Moon, Gopher Spacelines).

Plays out N cargo runs ("Depot Run 001": four crates, Small / Standard / Fragile / Heavy) for crews of different
skill and for different strategies, bills them the way stage 6 (Docs/RefuelPayout_Plan.md) will, and prints:
  - net profit distributions and Gibby's stamp shares for clean / sloppy / chaotic crews,
  - the same for 1, 2 and 4 players,
  - a strategy table (is any shortcut dominant? does skipping a job ever pay?),
  - hand-built example runs (clean, messy, sloppy-but-complete, disaster),
  - PASS/FAIL checks of the design rules in Docs/Economy.md.

All money numbers come from Data/Milestone3_Economy.csv (the same file the coders copy into code and assets).
The time and physics odds below are guesses from the plans' test levels, not measurements: replace them with
playtest numbers when there are some.

Usage:  python run_sim.py [--runs 20000] [--seed 1] [--players 2] [--csv PATH] [--must-only]
Exit code 1 if any design rule fails.
"""

import argparse
import csv
import hashlib
import math
import os
import random
import statistics
import sys
from dataclasses import dataclass, field

CRATES = ["Small", "Standard", "Fragile", "Heavy"]

# ---------------------------------------------------------------------------------------------------------------------
# Time model (seconds). Guesses from the test levels in the plans; tune from playtests.
# ---------------------------------------------------------------------------------------------------------------------
CARRY_S = {"Small": 18, "Standard": 24, "Fragile": 32, "Heavy": 45}   # careful carry dock->hold; Heavy = co-lift wall time
RUSH_S = {"Small": 8, "Standard": 16, "Fragile": 12, "Heavy": 45}     # thrown or hurried (Heavy cannot be thrown)
SOLO_HEAVY_DRAG = 3.0          # one player drags the Heavy at about 1/3 speed
UNLOAD_WALK = 1.1              # the berth walk to the pad is a bit longer than dock->hold
BOARDING_OVERHEAD = 5          # ready button, getting started
PREFLIGHT_TASK_S = {"hose": 12, "gyro": 5, "cart": 8, "door": 10}
STRAP_S_PER_CRATE = 6
PREFLIGHT_WALK_S = 20
UNLOAD_OVERHEAD = 10           # unlatch and open the door, sign
UNSTRAP_S_PER_CRATE = 4
REFUEL_WALK_PLUG = 16
REPLUG_S = 8
REFUEL_UNPLUG_HANG = 6
REFUEL_DEPART_WALK = 10
SURGE_FIRST_S = 6
SURGE_GAP = (10, 16)
SPILL_SECONDS = 2

# Ship upgrades (stage R3, Docs/RewardLoop_Plan.md "R3 build spec"; switched by upgrade_sim.py, all off = as built).
# The Long-Reach Fuel Hose's coupling clamp holds the 1st, 3rd, 5th... unbraced surge of each refuel (the rest pop).
# The Quick-Ratchet is a change of STRAP_S_PER_CRATE / UNSTRAP_S_PER_CRATE (the 1.5 s / 1 s holds halve).
# SELF_LATCH is the Quick-Ratchet's self-latch as taken into the R3 spec (RewardLoop_Plan 60efcfb): before off-block,
# only a crate a player carried and set down (a Drop, landing under 200 cm/s, not shoved or knocked since) on a free
# tie-down spot latches itself. A crate rushed at Boarding (thrown, shoved, dropped hard) never latches; a careful one
# latches with the profile's set_down share (GUESSES, no playtest yet: the chance a careful crate lands on a free spot,
# gently, and is not bumped before it rests) x SET_DOWN_SCALE (for the sensitivity runs). A latched crate needs no strap
# time and is never left loose by a skipped CARGO STRAPS check; every other crate is strapped by hand as before.
LONG_HOSE = False
SELF_LATCH = False
SET_DOWN_SCALE = 1.0


def clamp_holds(unbraced_index):
    """True when the Long-Reach coupling holds this unbraced surge (0-based count of unbraced surges this refuel)."""
    return LONG_HOSE and unbraced_index % 2 == 0


def n_eff(players):
    """Useful pairs of hands: more players help, with diminishing returns (they get in each other's way)."""
    return players ** 0.85


# Physics odds (guesses): what happens to loose things.
SHIFT_P = 0.6                  # a loose crate ends Launch > 100 cm from its spot
ROUGH_SHIFT_MULT = 1.3         # gyro off
SHIFT_DAMAGE_P = {"Small": 0.10, "Standard": 0.20, "Fragile": 0.50, "Heavy": 0.15}
OVERBOARD_P = {"open": 0.45, "popped": 0.30}
HEAVY_OVERBOARD_MULT = 0.6     # it jams in the doorway
CART_OVERBOARD_P = 0.4
CAREFUL_DAMAGE_P = {"Small": 0.01, "Standard": 0.03, "Fragile": 0.06, "Heavy": 0.04}
RUSHED_DAMAGE_P = {"Small": 0.08, "Standard": 0.25, "Fragile": 0.80, "Heavy": 0.15}

# Stage 14d (Docs/MixedRuns_Plan.md, oversize luggage, 19 Dec 2026): the three oversize items are crates in every rule;
# mixed_sim.py rolls one per run. GUESSES (physics-netcode tunes the bodies; playtest the times):
# - Tuba case: one person, bulky (wobbles when carried), can be hurried; round-bellied, it rolls when loose.
# - Grandfather clock: a two-person lift, never thrown; top-heavy, it topples in the launch shove unless strapped.
# - Canoe: two people, one per end; end-first through the rear door and turned together in the hold; long and flat, it
#   slides rather than breaks.
CARRY_S.update({"Tuba": 28, "Clock": 40, "Canoe": 50})     # Clock and Canoe = co-lift wall time, like the Heavy
RUSH_S.update({"Tuba": 16, "Clock": 40, "Canoe": 50})
SHIFT_DAMAGE_P.update({"Tuba": 0.35, "Clock": 0.75, "Canoe": 0.15})
CAREFUL_DAMAGE_P.update({"Tuba": 0.04, "Clock": 0.06, "Canoe": 0.04})
RUSHED_DAMAGE_P.update({"Tuba": 0.40, "Clock": 0.15, "Canoe": 0.15})
CO_LIFT = {"Heavy", "Clock", "Canoe"}                      # two-person carries; never thrown; a solo drags them

# ---------------------------------------------------------------------------------------------------------------------
# Earth launch (Docs/EarthLaunch_Plan.md; E1 taxi built 20 Dec 2026, the E3 taxi fees priced 20 Dec 2026). Launch now
# starts with off-block at Gate 3: the pilot (or AUTO) taxis about 413 m to the hold-short bar, waits for Gibby Ground's
# clearance, lines up, rolls, climbs and punches the cloud; the old 12 s Launch timer starts at the takeoff. No phase
# timer spans the taxi (Pre-flight ends at the launch key, the Launch timer starts at the takeoff, the leg's lateness
# is Cruise's), so it costs only minutes, and the taxi fees (Milestone3_Economy.csv, Taxi rows; category Other).
# --no-earth-launch: the old 12 s launch from the pad.
# ---------------------------------------------------------------------------------------------------------------------
EARTH_LAUNCH = True
TAXI_AUTO_S = 68.0             # E1 headless test: 65-70 s on AUTO (413 m at 8 m/s, the turns and the stop)
TAXI_PILOT_S = 64.0            # a pilot at up to 15 m/s with a hard stop at the bar
TAXI_RACE_S = 50.0             # GUESS: flat out, corners cut across the grass and through the posts (5 m/s on grass)
TAXI_MOW_S = 8.0               # GUESS: off the tarmac the gear is capped at 5 m/s, so a mow costs time, never saves it
HOLD_SHORT_S = 5.5             # Gibby Ground clears 3-8 s after the stop; an incursion skips the wait
LAUNCH_AFTER_TAXI_S = HOLD_SHORT_S + 8 + 16 + 12 + 2   # hold, line-up, roll, climb, punch to Ascent (plan placeholders)
TAXI_POSTS_IN_REACH = 6        # GUESS: edge posts a sloppy line can clip (the two turns and the bar)
# Per profile, GUESSES: how often a pilot drives (else AUTO, which never mows, knocks or crosses the bar), and per run
# the chance of a mow, each post's chance of a knock, and the chance of crossing the bar before the clearance.
TAXI_DRIVE = {
    "clean": dict(pilot=0.80, mow=0.05, post=0.03, incursion=0.03),
    "sloppy": dict(pilot=0.90, mow=0.20, post=0.12, incursion=0.15),
    "chaotic": dict(pilot=0.95, mow=0.45, post=0.30, incursion=0.35),
}
TAXI_RACE = dict(pilot=1.0, mow=0.5, post=0.4, incursion=1.0)   # the "race the taxi" strategy


def launch_extra_s(taxi_s):
    """Seconds the Earth launch adds to a run against the old 12 s pad launch (whose timer now starts at takeoff)."""
    return taxi_s + LAUNCH_AFTER_TAXI_S if EARTH_LAUNCH else 0.0


def taxi(cfg, p, rng):
    """One taxi: (fee, seconds from off-block to takeoff beyond the old launch, fee parts). AUTO on no-one-flying."""
    t = p.get("taxi_drive")
    if not EARTH_LAUNCH or t is None:
        return 0.0, 0.0, {}
    if p.get("taxi_race"):
        t = TAXI_RACE
    if p.get("taxi_auto") or rng.random("taxi.pilot") >= t["pilot"]:
        return 0.0, launch_extra_s(TAXI_AUTO_S), dict(auto=True)
    secs = TAXI_RACE_S if p.get("taxi_race") else TAXI_PILOT_S
    mow = rng.random("taxi.mow") < t["mow"]
    posts = sum(rng.random(f"taxi.post.{i}") < t["post"] for i in range(TAXI_POSTS_IN_REACH))
    inc = rng.random("taxi.incursion") < t["incursion"]
    billed = min(posts, int(cfg["RunwayFurnitureMaxPosts"]))
    fee = (cfg["MowedInfieldFee"] * mow + cfg["RunwayFurnitureFeePerPost"] * billed
           + cfg["RunwayIncursionFee"] * inc)
    secs += TAXI_MOW_S * mow - HOLD_SHORT_S * inc
    return float(fee), launch_extra_s(secs), dict(auto=False, mow=mow, posts=billed, incursion=inc)

# ---------------------------------------------------------------------------------------------------------------------
# Crew profiles (2-player defaults). Probabilities are per crate, per check or per event.
# ---------------------------------------------------------------------------------------------------------------------
PROFILES = {
    "clean": dict(speed=1.00, chaos_s=10, skip_check=0.03, loose_if_straps_skipped=0.7, rush=0.10, damage_mult=1.0,
                  forfeit=0.00, undelivered=0.00, fix_in_flight=0.5, brace=0.90, leave_short=0.02, drive_off=0.01,
                  shuttle=0.01, hose_left_out=0.05, door_open_share=0.35, sign_early_if_late=False,
                  taxi_drive=TAXI_DRIVE["clean"], set_down=0.9),
    "sloppy": dict(speed=0.95, chaos_s=25, skip_check=0.20, loose_if_straps_skipped=0.7, rush=0.40, damage_mult=1.3,
                   forfeit=0.02, undelivered=0.02, fix_in_flight=0.3, brace=0.60, leave_short=0.10, drive_off=0.04,
                   shuttle=0.04, hose_left_out=0.30, door_open_share=0.35, sign_early_if_late=False,
                   taxi_drive=TAXI_DRIVE["sloppy"], set_down=0.7),
    "chaotic": dict(speed=1.15, chaos_s=45, skip_check=0.45, loose_if_straps_skipped=0.8, rush=0.60, damage_mult=2.0,
                    forfeit=0.08, undelivered=0.06, fix_in_flight=0.1, brace=0.30, leave_short=0.25, drive_off=0.12,
                    shuttle=0.10, hose_left_out=0.60, door_open_share=0.35, sign_early_if_late=False,
                    taxi_drive=TAXI_DRIVE["chaotic"], set_down=0.5),
}

CHECKS = ["hose", "gyro", "cart", "straps", "door"]

# Strategies for the dominance check: a competent crew (the clean profile) that always takes one shortcut.
STRATEGIES = {
    "thorough (do every job)": {},
    "slow and thorough (late on every clock)": {"speed": 2.0},
    "skip every pre-flight check": {"force_skip": set(CHECKS)},
    "skip the straps": {"force_skip": {"straps"}},
    "skip the gyro": {"force_skip": {"gyro"}},
    "skip the cart clamp": {"force_skip": {"cart"}},
    "skip the door latch": {"force_skip": {"door"}},
    "leave the hose plugged": {"force_skip": {"hose"}},
    "throw every crate": {"rush": 1.0},
    "rush: skip checks and throw": {"force_skip": set(CHECKS), "rush": 1.0},
    "leave the Heavy on the dock": {"forfeit_types": {"Heavy"}},
    "slow, and sign early when the unload clock runs out": {"speed": 2.0, "sign_early_if_late": True},
    "slow, and leave the Heavy on the dock": {"speed": 2.0, "forfeit_types": {"Heavy"}},
    "slow, and skip every check to save time": {"speed": 2.0, "force_skip": set(CHECKS)},
    "never brace the nozzle": {"brace": 0.0},
    "depart at 60% fuel": {"leave_short": 1.0, "short_fixed_pct": 40},
}


# ---------------------------------------------------------------------------------------------------------------------
# Config
# ---------------------------------------------------------------------------------------------------------------------
def load_config(path):
    cfg = {}
    with open(path, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            cfg[row["name"].strip()] = float(row["value"])
    return cfg


def pay_of(cfg, t):
    return cfg["DeliveryPay." + t] * cfg["ContractPayMultiplier"]


def full_fill_litres(cfg):
    return cfg["TankLitres"] * (1.0 - cfg["ArrivalFuelPercent"] / 100.0)


def best_possible_net(cfg, crates=CRATES):
    return sum(pay_of(cfg, t) for t in crates) - full_fill_litres(cfg) * cfg["DepotFuelPricePerLitre"]


# ---------------------------------------------------------------------------------------------------------------------
# One run's outcome, and the bill (stage 6 rules)
# ---------------------------------------------------------------------------------------------------------------------
@dataclass
class Crate:
    type: str
    outcome: str = "delivered"   # delivered / undelivered / lost / forfeited
    damaged: bool = False
    late: bool = False
    # Read by mixed_sim's fretter (14c, 19 Dec 2026): where the first dent came from (board / flight / unload), and
    # whether the crate flew loose and slid.
    dent_at: str = ""
    loose: bool = False
    shifted: bool = False


@dataclass
class Outcome:
    crates: list
    boarding_late: bool = False
    preflight_late: bool = False
    unload_late: bool = False
    pump_late: bool = False
    hose_rip: bool = False
    rough_ride: bool = False
    runaway_cart: bool = False
    door: str = ""               # "" / "open" / "popped"
    shifted: int = 0
    cart_lost: bool = False
    all_checks_true: bool = True
    shuttles_launch: int = 0
    shuttles_depot: int = 0
    taxi_fee: float = 0.0        # Earth launch: mowed, posts, incursion (category Other in the game)
    launch_s: float = 0.0        # seconds the Earth launch adds against the old 12 s launch
    pumped_l: float = 0.0
    shortfall_l: float = 0.0
    spills_l: list = field(default_factory=list)
    clamp_holds: int = 0         # R3: unbraced surges the Long-Reach coupling held
    latched: int = 0             # R3: crates the Quick-Ratchet latched by itself
    latch_saved: int = 0         # R3: of those, crates a skipped strap check would have left loose
    drove_off: bool = False
    hose_left_out: bool = False
    quick_turnaround: bool = False
    unload_seconds: float = 0.0
    # Phase parts kept for the mixed-run sim (mixed_sim.py), which shares Boarding and Pre-flight with the cabin
    board_work: float = 0.0      # crew person-seconds x speed
    board_fixed: float = 0.0     # overhead + chaos
    preflight_work: float = 0.0
    preflight_fixed: float = 0.0
    refuel_seconds: float = 0.0


@dataclass
class Bill:
    pay: float
    bonuses: float
    fees: dict                   # category -> amount
    net: float
    ratio: float
    stamp: str
    fuel: float


def bill(cfg, o, must_only=False):
    pay = 0.0
    for c in o.crates:
        if c.outcome != "delivered":
            continue
        p = pay_of(cfg, c.type)
        if c.damaged:
            p *= cfg["DamagedPayMultiplier"]
        if c.late:
            p *= cfg["LatePayMultiplier"]
        pay += round(p)

    bonuses = 0.0
    if not must_only:
        if o.all_checks_true and not o.preflight_late:
            bonuses += cfg["ByTheBookBonus"]
        if o.quick_turnaround:
            bonuses += cfg["QuickTurnaroundBonus"]

    fees = {"Late fees": 0.0, "Cargo losses": 0.0, "Checklist consequences": 0.0, "Crew": 0.0, "Fuel": 0.0}
    fees["Late fees"] += cfg["BoardingLateFee"] * o.boarding_late
    fees["Late fees"] += cfg["PreflightChecksLateFee"] * o.preflight_late
    fees["Late fees"] += cfg["CargoUnloadLateFee"] * o.unload_late
    fees["Late fees"] += cfg["PumpSlotLateFee"] * o.pump_late
    for c in o.crates:
        if c.outcome in ("forfeited",):
            fees["Cargo losses"] += cfg["ForfeitFee." + c.type]
        elif c.outcome == "undelivered":
            fees["Cargo losses"] += round(cfg["ForfeitFee." + c.type] * cfg["UndeliveredFeeMultiplier"])
        elif c.outcome == "lost":
            fees["Cargo losses"] += cfg["DeclaredValue." + c.type]
    if o.cart_lost:
        fees["Cargo losses"] += cfg["LostPropFee.CART"]
    cons = 0.0
    cons += cfg["HoseRipFee"] * o.hose_rip
    cons += cfg["RoughRideFee"] * o.rough_ride
    cons += cfg["RunawayCartFee"] * o.runaway_cart
    cons += cfg["LoadShiftedFeePerCrate"] * o.shifted
    if o.door == "open":
        cons += cfg["DoorOpenInFlightFee"]
    elif o.door == "popped":
        cons += cfg["DoorPoppedFee"]
    fees["Checklist consequences"] = cons
    fees["Crew"] = cfg["GroundCrewShuttleFee"] * (o.shuttles_launch + o.shuttles_depot)
    fees["Taxi"] = o.taxi_fee
    fuel = o.pumped_l * cfg["DepotFuelPricePerLitre"]
    fuel += sum(s * cfg["DepotFuelPricePerLitre"] + cfg["SpillCleaningFee"] for s in o.spills_l)
    if o.shortfall_l > 0:
        fuel += cfg["EmergencyCallOutFee"] + o.shortfall_l * cfg["EmergencyFuelPricePerLitre"]
    fuel += cfg["DroveOffWithHoseFee"] * o.drove_off
    if not must_only:
        fuel += cfg["HoseLeftOutFee"] * o.hose_left_out
    fees["Fuel"] = round(fuel)

    net = pay + bonuses - sum(fees.values())
    best = best_possible_net(cfg)
    ratio = net / best if best > 0 else 0.0
    nothing_lost = all(c.outcome == "delivered" for c in o.crates)
    if net >= 0 and ratio >= cfg["RatingExemplaryRatio"] and nothing_lost:
        stamp = "EXEMPLARY"
    elif net >= 0 and ratio >= cfg["RatingAdequateRatio"]:
        stamp = "ADEQUATE"
    else:
        stamp = "SEE ME"
    return Bill(pay, bonuses, fees, net, ratio, stamp, fees["Fuel"])


# ---------------------------------------------------------------------------------------------------------------------
# Monte Carlo of one run
# ---------------------------------------------------------------------------------------------------------------------
class Dice:
    """Every random draw has a name, so two strategies played with the same run seed see the same luck
    (the same fumbles, the same surges, the same crate that slides). That makes "strategy B beat A in x% of runs" a
    fair, paired comparison."""

    def __init__(self, run_seed):
        self.seed = run_seed

    def random(self, key):
        h = hashlib.blake2b(f"{self.seed}|{key}".encode(), digest_size=8).digest()
        return (int.from_bytes(h, "little") + 0.5) / 2.0 ** 64

    def uniform(self, key, a, b):
        return a + (b - a) * self.random(key)

    def expo(self, key, mean):
        return -mean * math.log(self.random(key)) if mean > 0 else 0.0


def chaos(rng, p, phase):
    return rng.expo("chaos." + phase, p["chaos_s"])


def timer_mult(cfg, players):
    """Co-op scaling: a solo crew gets longer soft timers (SoloTimerMultiplier); 2-4 players get the template's."""
    return cfg.get("SoloTimerMultiplier", 1.0) if players == 1 else 1.0


def heavy_person_seconds(players, rushed=False, t="Heavy"):
    base = CARRY_S[t]
    return base * 2 if players >= 2 else base * SOLO_HEAVY_DRAG


def simulate(cfg, p, players, rng, unload_players=None, refuel_players=None, crate_types=None):
    """Mixed runs (mixed_sim.py) pass the hands on the unload and the pump and their own crate list; default all."""
    crates = [Crate(t) for t in (crate_types or CRATES)]
    o = Outcome(crates=crates)
    tm = timer_mult(cfg, players)
    handling_rushed = {}

    # --- Boarding -------------------------------------------------------------------------------------------------
    person_s = 0.0
    for c in crates:
        fp = p["forfeit"] * (2 if c.type == "Heavy" else 1)
        if c.type in p.get("forfeit_types", ()) or rng.random("forfeit." + c.type) < fp:
            c.outcome = "forfeited"
            continue
        rushed = c.type not in CO_LIFT and rng.random("rush.board." + c.type) < p["rush"]
        handling_rushed[c.type] = rushed
        if c.type in CO_LIFT:
            person_s += heavy_person_seconds(players, t=c.type)
        else:
            person_s += (RUSH_S if rushed else CARRY_S)[c.type]
        dmg = (RUSHED_DAMAGE_P if rushed else CAREFUL_DAMAGE_P)[c.type]
        if rng.random("dmg.board." + c.type) < min(0.95, dmg * (1 if rushed else p["damage_mult"])):
            c.damaged = True
            c.dent_at = "board"
    o.board_work = person_s * p["speed"]
    o.board_fixed = BOARDING_OVERHEAD + chaos(rng, p, "board")
    t = o.board_work / n_eff(players) + o.board_fixed
    o.boarding_late = t > cfg["BoardingSeconds"] * tm
    aboard = [c for c in crates if c.outcome != "forfeited"]

    # --- Pre-flight checks -----------------------------------------------------------------------------------------
    forced = p.get("force_skip", set())
    skipped = {k for k in CHECKS if k in forced or rng.random("skip." + k) < p["skip_check"]}
    person_s = PREFLIGHT_WALK_S
    for k in ("hose", "gyro", "cart", "door"):
        if k not in skipped:
            person_s += PREFLIGHT_TASK_S[k]
    loose = []
    if "straps" in skipped:
        loose = [c for c in aboard if rng.random("loose." + c.type) < p["loose_if_straps_skipped"]]
        if not loose and aboard:
            loose = [min(aboard, key=lambda c: rng.random("loose." + c.type))]
    loose0 = list(loose)
    latched = []
    if SELF_LATCH:
        share = min(1.0, p.get("set_down", 0.0) * SET_DOWN_SCALE)
        latched = [c for c in aboard if not handling_rushed.get(c.type) and rng.random("latch." + c.type) < share]
        loose = [c for c in loose if c not in latched]
    o.latched, o.latch_saved = len(latched), len([c for c in latched if c in loose0])
    strapped = [c for c in aboard if c not in loose]
    for c in loose:
        c.loose = True
    person_s += STRAP_S_PER_CRATE * len([c for c in strapped if c not in latched])
    key_s = 1 if not skipped else 3
    o.preflight_work = person_s * p["speed"]
    o.preflight_fixed = key_s + chaos(rng, p, "preflight")
    t = o.preflight_work / n_eff(players) + o.preflight_fixed
    o.preflight_late = t > cfg["PreflightChecksSeconds"] * tm
    o.all_checks_true = not skipped
    o.shuttles_launch = sum(rng.random(f"shuttle.launch.{i}") < p["shuttle"] for i in range(players))
    o.taxi_fee, o.launch_s, _ = taxi(cfg, p, rng)

    # --- Launch and flight consequences ----------------------------------------------------------------------------
    o.hose_rip = "hose" in skipped
    o.rough_ride = "gyro" in skipped
    o.runaway_cart = "cart" in skipped
    door = ""
    if "door" in skipped:
        if rng.random("door.open") < p["door_open_share"]:
            door = "open"
        elif rng.random("door.fixed") >= p["fix_in_flight"]:
            door = "popped"
    o.door = door

    def overboard(c):
        pr = OVERBOARD_P[door] * (HEAVY_OVERBOARD_MULT if c.type == "Heavy" else 1.0)
        return rng.random("overboard." + c.type) < pr

    shift_p = min(0.95, SHIFT_P * (ROUGH_SHIFT_MULT if o.rough_ride else 1.0))
    for c in loose:
        if door == "open" and overboard(c):        # gone during Launch, before the shift is measured
            c.outcome = "lost"
            continue
        if rng.random("shift." + c.type) < shift_p:
            o.shifted += 1
            c.shifted = True
            dmg = SHIFT_DAMAGE_P[c.type] * (2 if o.rough_ride else 1)
            if rng.random("dmg.shift." + c.type) < min(0.95, dmg):
                c.damaged = True
                c.dent_at = c.dent_at or "flight"
        if door == "popped" and overboard(c):      # the pop comes 8 s into Cruise
            c.outcome = "lost"
    if door and o.runaway_cart and rng.random("overboard.cart") < CART_OVERBOARD_P:
        o.cart_lost = True

    # --- Cargo unload ------------------------------------------------------------------------------------------------
    up = unload_players or players
    to_unload = [c for c in crates if c.outcome == "delivered"]
    for c in to_unload:
        if rng.random("undelivered." + c.type) < p["undelivered"]:
            c.outcome = "undelivered"
    to_unload = [c for c in to_unload if c.outcome == "delivered"]
    to_unload.sort(key=lambda c: rng.random("order." + c.type))
    work = []
    for c in to_unload:
        rushed = c.type not in CO_LIFT and rng.random("rush.unload." + c.type) < p["rush"]
        if c.type in CO_LIFT:
            ps = heavy_person_seconds(up, t=c.type)
        else:
            ps = (RUSH_S if rushed else CARRY_S)[c.type]
        work.append(ps * UNLOAD_WALK)
        dmg = (RUSHED_DAMAGE_P if rushed else CAREFUL_DAMAGE_P)[c.type]
        if rng.random("dmg.unload." + c.type) < min(0.95, dmg * (1 if rushed else p["damage_mult"])):
            c.damaged = True
    # Unstrapping and opening the door come first, so they are part of the head start before the first crate lands.
    unstrap_s = UNSTRAP_S_PER_CRATE * len([c for c in to_unload if c in strapped])
    overhead = UNLOAD_OVERHEAD + (unstrap_s * p["speed"]) / n_eff(up) + chaos(rng, p, "unload")
    total = (sum(work) * p["speed"]) / n_eff(up) + overhead
    o.unload_seconds = total
    slot = cfg["CargoUnloadSeconds"] * tm
    if total > slot:
        if p["sign_early_if_late"]:
            # sign the moment the clock runs out: whatever is not on the pad stays aboard
            cum = overhead
            for c, w in zip(to_unload, work):
                cum += (w * p["speed"]) / n_eff(up)
                if cum > slot:
                    c.outcome = "undelivered"
        else:
            o.unload_late = True
            cum = overhead
            for c, w in zip(to_unload, work):
                cum += (w * p["speed"]) / n_eff(up)
                if cum > slot:
                    c.late = True
    all_ok = all(c.outcome == "delivered" and not c.damaged for c in crates)
    o.quick_turnaround = all_ok and total <= slot - cfg["QuickTurnaroundMinSecondsLeft"]

    # --- Refuel ------------------------------------------------------------------------------------------------------
    need = full_fill_litres(cfg)
    target = need
    if rng.random("leave_short") < p["leave_short"]:
        if "short_fixed_pct" in p:
            short = min(need, cfg["TankLitres"] * p["short_fixed_pct"] / 100.0)
        else:
            short = min(need, cfg["TankLitres"] * rng.uniform("short_pct", 0.10, 0.50))
        target = need - short
    flow = cfg["FullFlowLitresPerSecond"] if (refuel_players or players) >= 2 else cfg["ClippedFlowLitresPerSecond"]
    flow_s = target / flow
    pops = unbraced = 0
    s = SURGE_FIRST_S
    k = 0
    while s < flow_s:
        if rng.random(f"brace.{k}") >= p["brace"]:
            unbraced += 1
            if clamp_holds(unbraced - 1):
                o.clamp_holds += 1
            else:
                pops += 1
                o.spills_l.append(flow * SPILL_SECONDS)
        s += rng.uniform(f"surge.{k}", *SURGE_GAP)
        k += 1
    o.pumped_l = target
    o.shortfall_l = need - target
    o.drove_off = rng.random("drive_off") < p["drive_off"]
    o.hose_left_out = (not o.drove_off) and rng.random("hose_left_out") < p["hose_left_out"]
    t = REFUEL_WALK_PLUG + flow_s + REPLUG_S * pops + REFUEL_DEPART_WALK + chaos(rng, p, "refuel") * 0.6
    if not o.drove_off and not o.hose_left_out:
        t += REFUEL_UNPLUG_HANG
    o.refuel_seconds = t
    o.pump_late = t > cfg["PumpSlotSeconds"] * tm
    o.shuttles_depot = sum(rng.random(f"shuttle.depot.{i}") < p["shuttle"] for i in range(players))
    return o


# ---------------------------------------------------------------------------------------------------------------------
# Reporting helpers
# ---------------------------------------------------------------------------------------------------------------------
def pct(xs, q):
    xs = sorted(xs)
    if not xs:
        return 0
    k = (len(xs) - 1) * q
    f, c = math.floor(k), math.ceil(k)
    return xs[f] if f == c else xs[f] + (xs[c] - xs[f]) * (k - f)


def run_many(cfg, profile, players, runs, seed, must_only):
    bills, outs = [], []
    for i in range(runs):
        rng = Dice(seed * 1_000_003 + i)
        o = simulate(cfg, profile, players, rng)
        outs.append(o)
        bills.append(bill(cfg, o, must_only))
    return bills, outs


def summarise(bills):
    nets = [b.net for b in bills]
    n = len(bills)
    stamps = {s: sum(b.stamp == s for b in bills) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")}
    return dict(mean=statistics.mean(nets), p10=pct(nets, 0.10), p50=pct(nets, 0.50), p90=pct(nets, 0.90),
                loss=sum(x < 0 for x in nets) / n, stamps=stamps)


def fmt_row(name, s, width=40):
    st = s["stamps"]
    return (f"{name:<{width}} {s['mean']:>7.0f} {s['p10']:>7.0f} {s['p50']:>7.0f} {s['p90']:>7.0f} "
            f"{s['loss']*100:>6.1f}% {st['EXEMPLARY']*100:>6.1f}% {st['ADEQUATE']*100:>6.1f}% {st['SEE ME']*100:>6.1f}%")


HEADER = "mean     p10     p50     p90    loss  EXEMPL  ADEQ    SEE ME"


def histogram(nets, lo=-3000, hi=3000, step=500, width=40):
    bins = list(range(lo, hi + step, step))
    counts = [0] * (len(bins) + 1)
    for x in nets:
        if x < lo:
            counts[0] += 1
        elif x >= hi:
            counts[-1] += 1
        else:
            counts[1 + int((x - lo) // step)] += 1
    m = max(counts) or 1
    lines = []
    labels = [f"   < {lo:>6}"] + [f"{bins[i]:>6}..{bins[i]+step-1:>6}" for i in range(len(bins) - 1)] + [f"  >= {hi:>6}"]
    for lab, c in zip(labels, counts):
        if c == 0 and (lab.startswith("   <") or lab.startswith("  >=")):
            continue
        lines.append(f"    {lab} {'#' * round(width * c / m):<{width}} {c / len(nets) * 100:5.1f}%")
    return "\n".join(lines)


# ---------------------------------------------------------------------------------------------------------------------
# Example runs (hand-built outcomes)
# ---------------------------------------------------------------------------------------------------------------------
def examples(cfg):
    full = full_fill_litres(cfg)
    ex = {}
    ex["clean (all intact, on time, full tank)"] = Outcome(crates=[Crate(t) for t in CRATES], pumped_l=full)
    ex["messy (RefuelPayout example: 1 damaged+late, 1 consequence, 1 late fee)"] = Outcome(
        crates=[Crate("Small"), Crate("Standard"), Crate("Fragile", damaged=True, late=True), Crate("Heavy")],
        unload_late=True, runaway_cart=True, all_checks_true=False, pumped_l=full)
    ex["sloppy but complete (2 late fees, 2 consequences, 1 damaged, 1 late, 1 pop-out)"] = Outcome(
        crates=[Crate("Small"), Crate("Standard", late=True), Crate("Fragile", damaged=True), Crate("Heavy")],
        boarding_late=True, unload_late=True, rough_ride=True, runaway_cart=True, all_checks_true=False,
        pumped_l=full, spills_l=[80])
    ex["very sloppy but complete (late everywhere, 4 consequences, 2 damaged, left at 80%)"] = Outcome(
        crates=[Crate("Small", damaged=True, late=True), Crate("Standard", late=True),
                Crate("Fragile", damaged=True, late=True), Crate("Heavy", late=True)],
        boarding_late=True, preflight_late=True, unload_late=True, pump_late=True, rough_ride=True,
        runaway_cart=True, shifted=2, door="popped", all_checks_true=False,
        pumped_l=full - 400, shortfall_l=400, spills_l=[80, 80])
    ex["one crate overboard (door popped, Fragile loose), otherwise clean"] = Outcome(
        crates=[Crate("Small"), Crate("Standard"), Crate("Fragile", outcome="lost"), Crate("Heavy")],
        door="popped", shifted=1, all_checks_true=False, pumped_l=full)
    ex["disaster (Heavy left, door open + loose: 2 overboard, hose rip, left at 60%)"] = Outcome(
        crates=[Crate("Small", damaged=True, late=True), Crate("Standard", outcome="lost"),
                Crate("Fragile", outcome="lost"), Crate("Heavy", outcome="forfeited")],
        boarding_late=True, unload_late=True, hose_rip=True, rough_ride=True, door="open", shifted=1,
        all_checks_true=False, pumped_l=full - 700, shortfall_l=700, spills_l=[80])
    ex["forfeit everything, skip refuel (test 14)"] = Outcome(
        crates=[Crate(t, outcome="forfeited") for t in CRATES], all_checks_true=False, pumped_l=0, shortfall_l=full)
    return ex


# ---------------------------------------------------------------------------------------------------------------------
# Design rules
# ---------------------------------------------------------------------------------------------------------------------
class Checker:
    def __init__(self):
        self.results = []

    def check(self, name, ok, detail):
        self.results.append((name, bool(ok), detail))

    def report(self):
        width = max(len(n) for n, _, _ in self.results)
        for n, ok, d in self.results:
            print(f"  [{'PASS' if ok else 'FAIL'}] {n:<{width}}  {d}")
        return all(ok for _, ok, _ in self.results)


def static_rules(cfg, ck):
    slot = cfg["PreflightChecksLateFee"]
    cons = {k: cfg[k] for k in ("HoseRipFee", "RoughRideFee", "RunawayCartFee", "LoadShiftedFeePerCrate",
                                "DoorOpenInFlightFee", "DoorPoppedFee")}
    ck.check("R1 every pre-flight consequence > launch slot fee", min(cons.values()) > slot,
             f"cheapest {min(cons, key=cons.get)} {min(cons.values()):.0f} vs slot {slot:.0f}")
    ck.check("R1b ground crew shuttle > launch slot fee", cfg["GroundCrewShuttleFee"] > slot,
             f"{cfg['GroundCrewShuttleFee']:.0f} vs {slot:.0f} (else: launch without the slow one to beat the clock)")
    worst = min(CRATES, key=lambda t: cfg["ForfeitFee." + t])
    ck.check("R2 forfeit fee alone > boarding late fee (every type)",
             all(cfg["ForfeitFee." + t] > cfg["BoardingLateFee"] for t in CRATES),
             f"cheapest {worst} {cfg['ForfeitFee.' + worst]:.0f} vs {cfg['BoardingLateFee']:.0f}; "
             f"with lost pay {cfg['ForfeitFee.' + worst] + pay_of(cfg, worst):.0f}")
    und = {t: cfg["ForfeitFee." + t] * cfg["UndeliveredFeeMultiplier"] for t in CRATES}
    ck.check("R3 undelivered fee alone > unload late fee (every type)",
             all(v > cfg["CargoUnloadLateFee"] for v in und.values()),
             f"cheapest {min(und.values()):.0f} vs {cfg['CargoUnloadLateFee']:.0f}")
    # Overtime instead of signing early, worst case (crate damaged): fee + its late cut < fee + its lost pay
    worst_gap = min(und[t] + pay_of(cfg, t) * cfg["DamagedPayMultiplier"]
                    - (cfg["CargoUnloadLateFee"] + pay_of(cfg, t) * cfg["DamagedPayMultiplier"] * (1 - cfg["LatePayMultiplier"]))
                    for t in CRATES)
    ck.check("R3b going into overtime beats signing early", worst_gap > 0,
             f"smallest margin {worst_gap:.0f} (damaged crate, slot fee not yet charged)")
    order_ok = True
    detail = []
    for t in CRATES:
        P = pay_of(cfg, t)
        d, l = cfg["DamagedPayMultiplier"], cfg["LatePayMultiplier"]
        seq = [P, P * l, P * d, P * d * l, -und[t], -cfg["DeclaredValue." + t]]
        order_ok &= all(a > b for a, b in zip(seq, seq[1:]))
        detail.append(f"{t} " + " > ".join(f"{x:.0f}" for x in seq))
    ck.check("R4 outcome order intact>late>damaged>dmg+late>undelivered>lost", order_ok, "; ".join(detail[:2]) + " ...")
    ck.check("R4b late is a smaller cut than damage", cfg["LatePayMultiplier"] > cfg["DamagedPayMultiplier"],
             f"x{cfg['LatePayMultiplier']} vs x{cfg['DamagedPayMultiplier']}")
    ck.check("R4c forfeited/lost cost more than the crate is worth to carry late",
             all(cfg["ForfeitFee." + t] + pay_of(cfg, t) > cfg["BoardingLateFee"] + cfg["CargoUnloadLateFee"]
                 + pay_of(cfg, t) * (1 - cfg["LatePayMultiplier"]) for t in CRATES),
             "a crate that makes BOTH boarding and unload late still beats leaving it")
    ck.check("R5 leaving short by any amount > filling up in overtime",
             cfg["EmergencyCallOutFee"] > cfg["PumpSlotLateFee"]
             and cfg["EmergencyFuelPricePerLitre"] > cfg["DepotFuelPricePerLitre"],
             f"call-out {cfg['EmergencyCallOutFee']:.0f} > pump slot {cfg['PumpSlotLateFee']:.0f}; "
             f"{cfg['EmergencyFuelPricePerLitre']}/L > {cfg['DepotFuelPricePerLitre']}/L")
    spill = cfg["FullFlowLitresPerSecond"] * SPILL_SECONDS * cfg["DepotFuelPricePerLitre"] + cfg["SpillCleaningFee"]
    ck.check("R6 a pop-out is a nuisance (< any consequence)", 0 < spill < min(cons.values()),
             f"{spill:.0f} per pop-out at full flow")
    ck.check("R7 drove off with the depot hose = hose rip", cfg["DroveOffWithHoseFee"] == cfg["HoseRipFee"],
             f"{cfg['DroveOffWithHoseFee']:.0f}")
    ck.check("R8 depot shuttle and hose-left-out > pump slot fee",
             cfg["GroundCrewShuttleFee"] > cfg["PumpSlotLateFee"] and cfg["HoseLeftOutFee"] > cfg["PumpSlotLateFee"],
             f"shuttle {cfg['GroundCrewShuttleFee']:.0f}, hose left out {cfg['HoseLeftOutFee']:.0f} vs {cfg['PumpSlotLateFee']:.0f}")
    ck.check("R9 'By the book' < cheapest consequence and >= launch slot fee",
             slot <= cfg["ByTheBookBonus"] < min(cons.values()),
             f"{cfg['ByTheBookBonus']:.0f} (on time and thorough swings {cfg['ByTheBookBonus'] + slot:.0f} vs late)")
    clean_pay = sum(pay_of(cfg, t) for t in CRATES)
    share = full_fill_litres(cfg) * cfg["DepotFuelPricePerLitre"] / clean_pay
    ck.check("R10 fuel bill is 15-30% of clean pay", 0.15 <= share <= 0.30, f"{share*100:.0f}%")
    # Earth launch taxi fees (EarthLaunch_Plan, "For economy-designer"): small and silly, so the checks stay the lesson.
    taxi_fees = {"MowedInfieldFee": cfg["MowedInfieldFee"],
                 "Runway furniture (capped)": cfg["RunwayFurnitureFeePerPost"] * cfg["RunwayFurnitureMaxPosts"],
                 "RunwayIncursionFee": cfg["RunwayIncursionFee"]}
    ck.check("R22 every taxi fee < cheapest pre-flight consequence", max(taxi_fees.values()) < min(cons.values()),
             f"dearest {max(taxi_fees, key=taxi_fees.get)} {max(taxi_fees.values()):.0f} vs "
             f"{min(cons, key=cons.get)} {min(cons.values()):.0f}")
    worst_taxi = sum(taxi_fees.values())
    ck.check("R22b the worst possible taxi < the dearest consequence", worst_taxi < max(cons.values()),
             f"{worst_taxi:.0f} (mowed + {cfg['RunwayFurnitureMaxPosts']:.0f} posts + incursion) vs "
             f"{max(cons, key=cons.get)} {max(cons.values()):.0f}")
    hold_worth = 8.0 / 60.0 * 300.0       # the longest clearance wait at 300 a minute (above any run's best rate)
    ck.check("R22c jumping the clearance never pays", cfg["RunwayIncursionFee"] > hold_worth,
             f"{cfg['RunwayIncursionFee']:.0f} vs the 8 s wait's worth {hold_worth:.0f}")


def example_rules(cfg, ck, ex_bills):
    def get(prefix):
        return next(b for k, b in ex_bills.items() if k.startswith(prefix))
    c = get("clean")
    ck.check("R11 clean run: profit and EXEMPLARY", c.net > 0 and c.stamp == "EXEMPLARY", f"net {c.net:.0f}, {c.stamp}")
    m = get("messy")
    ck.check("R12 messy example: profit and ADEQUATE", m.net > 0 and m.stamp == "ADEQUATE", f"net {m.net:.0f}, {m.stamp}")
    s = get("sloppy but complete")
    ck.check("R13 sloppy-but-complete run: profit", s.net > 0 and s.stamp == "ADEQUATE", f"net {s.net:.0f}, {s.stamp}")
    d = get("disaster")
    ck.check("R14 disaster run: loss and SEE ME", d.net < 0 and d.stamp == "SEE ME", f"net {d.net:.0f}, {d.stamp}")


def mc_rules(cfg, ck, prof, strat, paired):
    ck.check("R15 clean crews: >= 60% EXEMPLARY, < 3% SEE ME",
             prof["clean"]["stamps"]["EXEMPLARY"] >= 0.60 and prof["clean"]["stamps"]["SEE ME"] < 0.03,
             f"{prof['clean']['stamps']['EXEMPLARY']*100:.0f}% / {prof['clean']['stamps']['SEE ME']*100:.1f}%")
    ck.check("R16 sloppy crews: profit on average, mostly ADEQUATE",
             prof["sloppy"]["mean"] > 0 and prof["sloppy"]["stamps"]["ADEQUATE"] >= 0.4,
             f"mean {prof['sloppy']['mean']:.0f}, ADEQUATE {prof['sloppy']['stamps']['ADEQUATE']*100:.0f}%")
    ck.check("R17 chaotic crews: worse than sloppy, often a loss",
             prof["chaotic"]["mean"] < prof["sloppy"]["mean"] and prof["chaotic"]["loss"] >= 0.25,
             f"mean {prof['chaotic']['mean']:.0f}, loss in {prof['chaotic']['loss']*100:.0f}% of runs")
    best = max(strat, key=lambda k: strat[k]["mean"])
    ck.check("R18 no shortcut beats doing every job (mean net)", best.startswith("thorough"), f"best: {best}")
    worst_beat = max(((k, v) for k, v in paired.items() if not k.startswith("thorough")), key=lambda kv: kv[1])
    ck.check("R19 skipping a job rarely pays (beats thorough in < 25% of runs)", worst_beat[1] < 0.25,
             f"most often: '{worst_beat[0]}' {worst_beat[1]*100:.0f}%")
    slow = strat["slow and thorough (late on every clock)"]["mean"]
    rush = strat["rush: skip checks and throw"]["mean"]
    ck.check("R20 late but thorough beats on time and sloppy", slow > rush, f"{slow:.0f} vs {rush:.0f}")
    slow_cuts = {k: v["mean"] for k, v in strat.items() if k.startswith("slow, and")}
    ck.check("R21 a slow crew gains nothing by cutting corners", all(v <= slow for v in slow_cuts.values()),
             ", ".join(f"{k.split('and ', 1)[1]} {v:.0f}" for k, v in slow_cuts.items()) + f" vs {slow:.0f}")


# ---------------------------------------------------------------------------------------------------------------------
def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=20000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--csv", default=os.path.join(here, "..", "..", "Data", "Milestone3_Economy.csv"))
    ap.add_argument("--must-only", action="store_true", help="leave out the Should bonuses and fees")
    ap.add_argument("--no-earth-launch", action="store_true", help="the old 12 s launch from the pad (no taxi)")
    args = ap.parse_args()
    global EARTH_LAUNCH
    EARTH_LAUNCH = not args.no_earth_launch
    cfg = load_config(args.csv)
    ck = Checker()

    print("=" * 100)
    print(f"To the Moon - milestone 3 cargo run economy sim | {args.runs} runs per row | seed {args.seed} | "
          f"{'Must only' if args.must_only else 'Must + Should bonuses/fees'}")
    print(f"Contract: {', '.join(CRATES)} | clean pay {sum(pay_of(cfg, t) for t in CRATES):.0f} | "
          f"full fill {full_fill_litres(cfg) * cfg['DepotFuelPricePerLitre']:.0f} | "
          f"best possible net {best_possible_net(cfg):.0f}")
    print("=" * 100)

    print("\n1. Example runs (hand-built)")
    ex_bills = {}
    for name, o in examples(cfg).items():
        b = bill(cfg, o, args.must_only)
        ex_bills[name] = b
        fees = ", ".join(f"{k} {v:.0f}" for k, v in b.fees.items() if v)
        print(f"  {name}\n      pay {b.pay:.0f} + bonus {b.bonuses:.0f} - fees {sum(b.fees.values()):.0f} "
              f"({fees}) = NET {b.net:.0f} | ratio {b.ratio:.2f} | {b.stamp}")

    print(f"\n2. Crew profiles, {args.players} players (net profit per run)")
    print(f"  {'profile':<40} {HEADER}")
    prof = {}
    prof_bills = {}
    for name, p in PROFILES.items():
        bills, outs = run_many(cfg, p, args.players, args.runs, args.seed, args.must_only)
        prof[name] = summarise(bills)
        prof_bills[name] = (bills, outs)
        print("  " + fmt_row(name, prof[name]))
    for name, (bills, outs) in prof_bills.items():
        n = len(outs)
        late = {k: sum(getattr(o, k) for o in outs) / n * 100
                for k in ("boarding_late", "preflight_late", "unload_late", "pump_late")}
        cats = {}
        for b in bills:
            for k, v in b.fees.items():
                cats[k] = cats.get(k, 0) + v / n
        print(f"\n  {name}: late on boarding {late['boarding_late']:.0f}% | launch slot {late['preflight_late']:.0f}% | "
              f"unload {late['unload_late']:.0f}% | pump {late['pump_late']:.0f}%")
        print("    mean bill: " + ", ".join(f"{k} {v:.0f}" for k, v in cats.items())
              + f" | mean pay {statistics.mean(b.pay for b in bills):.0f} | mean bonus {statistics.mean(b.bonuses for b in bills):.0f}")
        print(histogram([b.net for b in bills]))

    print("\n3. Crew size (same contract, same prices: pay and fees do not scale with players in milestone 3)")
    print(f"  {'profile / players':<40} {HEADER}")
    for name in ("clean", "sloppy", "chaotic"):
        for pl in (1, 2, 4):
            bills, outs = run_many(cfg, PROFILES[name], pl, args.runs // 2, args.seed, args.must_only)
            s = summarise(bills)
            lates = sum(o.boarding_late + o.preflight_late + o.unload_late + o.pump_late for o in outs) / len(outs)
            print("  " + fmt_row(f"{name} x{pl} (avg late fees {lates:.1f})", s))

    print(f"\n4. Strategies: a competent crew ({args.players} players) that always takes one shortcut")
    print(f"  {'strategy':<40} {HEADER}  beats thorough")
    strat, paired = {}, {}
    base_bills, _ = run_many(cfg, PROFILES["clean"], args.players, args.runs, args.seed, args.must_only)
    for name, over in STRATEGIES.items():
        p = dict(PROFILES["clean"])
        p.update(over)
        bills, _ = run_many(cfg, p, args.players, args.runs, args.seed, args.must_only)
        strat[name] = summarise(bills)
        paired[name] = sum(b.net > a.net for a, b in zip(base_bills, bills)) / len(bills)
        print("  " + fmt_row(name, strat[name]) + f"  {paired[name]*100:6.1f}%")
    ranked = sorted(strat, key=lambda k: -strat[k]["mean"])
    print(f"\n  best: {ranked[0]} ({strat[ranked[0]]['mean']:.0f}) | worst: {ranked[-1]} ({strat[ranked[-1]]['mean']:.0f})")

    print("\n5. Design rules")
    static_rules(cfg, ck)
    example_rules(cfg, ck, ex_bills)
    mc_rules(cfg, ck, prof, strat, paired)
    ok = ck.report()
    print(f"\n{'ALL RULES PASS' if ok else 'SOME RULES FAIL'}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
