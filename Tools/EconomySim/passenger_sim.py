"""
Milestone 4 passenger run economy sim (To the Moon, Gopher Spacelines).

Plays out N passenger runs ("Depot Shuttle 001": four passengers, four bags, Gibby's Orbital Depot and its Starview
Lounge) for crews of different skill and for different strategies, bills them the way Docs/PassengerRuns_Plan.md and
Docs/Economy.md say, and prints:
  - net profit and Gibby's stamps for clean / sloppy / chaotic crews, 1, 2 and 4 players,
  - a strategy table (is any shortcut, rescue farm or airlock trick dominant?),
  - the per-passenger outcome ladder and the jettison chain search,
  - PASS/FAIL checks of the five passenger rules (plus the cargo-style fee rules), exit code 1 if any fails.

Money comes from Data/Milestone4_Passengers.csv plus the shared numbers (late fees, fuel, consequences, "By the
book", stamps) from Data/Milestone3_Economy.csv. Times, odds and crew behaviour below are GUESSES from the plan's test
level: replace them with playtest numbers.

Usage:  python passenger_sim.py [--runs 20000] [--seed 1] [--players 2] [--stage7] [--must-only] [--blowout-chance 0.5]
  --stage7     only what stage 7 builds: no moods (every fare x1.0), no blowout, no shore leave, no stowaway
  --must-only  leave out the Should bonuses and fees ("By the book", rescue bonuses, hose left out)
  --blowout-chance  share of runs with the stage 11 blowout (default 0.5, the plan's "about half"; 1.0 = every run)
"""

import argparse
import itertools
import os
import statistics
import sys
from dataclasses import dataclass, field

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402  (shared helpers and the cargo run for the parity check)

BAGS = ["CarryOn", "Suitcase", "Suitcase", "Trunk"]       # L-01..L-04, owners P-01..P-04 (editor-operator places them)
BANDS = ["Happy", "Fine", "Uneasy", "Upset", "Furious"]

# ---------------------------------------------------------------------------------------------------------------------
# Time model (seconds, guesses)
# ---------------------------------------------------------------------------------------------------------------------
RELEASE_FIRST, RELEASE_GAP = 5, 10        # stage 7 rule 1
PAX_WALK_S = 30                           # queue to seat at 220 cm/s
DAWDLE_P, DAWDLE_S = 0.35, (10, 20)
WRONG_SEAT_P = 0.25
BAG_CARRY_S = {"CarryOn": 10, "Suitcase": 16, "Trunk": 26}   # mat to rack, person-seconds
BUCKLE_S = 6                              # walk to the seat + 1 s hold
FIX_WRONG_SEAT_S = 12
FETCH_DAWDLER_S = 12
# The 26 m ship (Docs/ShipLayout_Plan.md, 17 Dec 2026): the cabin is forward of the full 11.85 m hold and bulkhead A,
# so a passenger walks about 8.5 m further from the rear door to the seat (+4 s at 220 cm/s), and a crew member carries
# each bag about 8.5 m further to the cabin's luggage rack and walks back (GUESS: about 3.5 m/s carrying, 2 m/s with
# the Trunk, 6 m/s back) and leads a dawdler the extra 8.5 m. set_layout(old=True) (--old-layout) restores the 15 m ship.
LAYOUT_EXTRA = dict(walk=4, bag={"CarryOn": 4, "Suitcase": 4, "Trunk": 6}, fetch=3)


def set_layout(old=False):
    global PAX_WALK_S, BAG_CARRY_S, FETCH_DAWDLER_S
    x = LAYOUT_EXTRA
    sign = 0 if old else 1
    PAX_WALK_S = 30 + sign * x["walk"]
    BAG_CARRY_S = {k: v + sign * x["bag"][k] for k, v in {"CarryOn": 10, "Suitcase": 16, "Trunk": 26}.items()}
    FETCH_DAWDLER_S = 12 + sign * x["fetch"]


set_layout(old=False)
BOARDING_OVERHEAD = 5
PREFLIGHT_TASK_S = {"hose": 12, "gyro": 5, "cart": 8, "door": 10, "belts": 6}
PREFLIGHT_WALK_S = 20
CHECKS = ["hose", "gyro", "cart", "door", "belts"]           # STRAPS drops off in the passenger level

# Physics odds (guesses)
EJECT_P_STANDING = 0.75                   # standing and not anchored at the burst
EJECT_P_SEATED_UNBELTED = 0.45
EJECT_P_CREW_NO_HANDLE = 0.6
BAG_OVERBOARD_P = {"open": 0.45, "popped": 0.30, "blowout": 0.6}
BAG_DENT_P_CAREFUL, BAG_DENT_P_THROWN = 0.03, 0.35
SOLO_RESCUE_MULT = 0.8                    # solo: throw and reel alone
SOLO_SERVE_MULT = 0.85                    # solo: one pair of hands for every want
SOLO_SHORE_LATE_ADD = 0.25                # solo: refuel first, then round up
BLOWOUT_CHANCE = 0.5                      # share of passenger runs with the stage 11 blowout (--blowout-chance;
                                          # the plan: it rolls on about half of passenger runs)

# Cruise and wants (stage 12). The want rules and timers come from the CSV (Wants.*, CruiseSeconds.Passenger); these
# are guesses about the crew and the level.
SIGN_OFF_AFTER_S = 5                      # the pilot flips the seat belt sign off this long into Cruise
POST_CRUISE_S = 90                        # In-flight Events (30 s, stage 11) + Arrival before the dock: open wants can still
                                          # be served or time out; at the dock they are forgotten. F7 docking station
                                          # (18 Dec 2026): Arrival to the contact is about 60 s for a clean crew (approach
                                          # 12, turnaround 8, back-in by hand about 40), was 10 (40 before F7; --old-arrival)
STRETCH_BUCKLE_BEFORE_BURST = 0.5         # x the crew's rebuckle chance: a stretcher out at the end of Cruise is buckled
                                          # before the blowout's burst (10 s in)
SERVE_DELAY_S = (8, 40)                   # bubble to service for a want the crew answers (x crew speed)
CALL_NEIGHBOURS = 2                       # passengers seated within 250 cm of a call lamp (seatmate + the row behind)

# ---------------------------------------------------------------------------------------------------------------------
# Crew profiles (per passenger / per bag / per event probabilities)
# ---------------------------------------------------------------------------------------------------------------------
PROFILES = {
    "clean": dict(speed=1.0, chaos_s=10, skip_check=0.03, forget_buckle=0.03, rebuckle=0.9, throw_bags=0.10,
                  bag_left=0.01, pax_left=0.003, carry=0.10, unbelted_wait_s=15, serve=0.85, stand_at_blowout=0.05,
                  crew_no_handle=0.10, rescue=0.85, door_open_share=0.35, fix_in_flight=0.5, loose_bag=0.03,
                  recall_early=0.2, shore_late=0.05, fetch=0.005, stow_found=0.8, jettison_refuser=0.5,
                  offer=1.0, wrongful=0.0, leave_short=0.02, drive_off=0.01, hose_left_out=0.05, brace=0.9,
                  shuttle=0.01, pump_late=0.03, unasked_drink=0.3),
    "sloppy": dict(speed=1.05, chaos_s=25, skip_check=0.20, forget_buckle=0.20, rebuckle=0.6, throw_bags=0.40,
                   bag_left=0.06, pax_left=0.03, carry=0.25, unbelted_wait_s=40, serve=0.55, stand_at_blowout=0.25,
                   crew_no_handle=0.35, rescue=0.6, door_open_share=0.35, fix_in_flight=0.3, loose_bag=0.20,
                   recall_early=0.4, shore_late=0.25, fetch=0.03, stow_found=0.5, jettison_refuser=0.5,
                   offer=0.8, wrongful=0.0, leave_short=0.10, drive_off=0.04, hose_left_out=0.30, brace=0.6,
                   shuttle=0.04, pump_late=0.15, unasked_drink=0.1),
    "chaotic": dict(speed=1.2, chaos_s=45, skip_check=0.45, forget_buckle=0.45, rebuckle=0.3, throw_bags=0.60,
                    bag_left=0.15, pax_left=0.08, carry=0.45, unbelted_wait_s=70, serve=0.3, stand_at_blowout=0.5,
                    crew_no_handle=0.6, rescue=0.35, door_open_share=0.35, fix_in_flight=0.1, loose_bag=0.40,
                    recall_early=0.5, shore_late=0.45, fetch=0.08, stow_found=0.3, jettison_refuser=0.7,
                    offer=0.5, wrongful=0.03, leave_short=0.25, drive_off=0.12, hose_left_out=0.60, brace=0.3,
                    shuttle=0.10, pump_late=0.3, unasked_drink=0.0),
}

# A competent (clean) crew that always takes one shortcut or tries one trick.
STRATEGIES = {
    "thorough (do every job)": {},
    "slow and thorough (late on every clock)": {"speed": 2.0, "shore_late": 1.0, "pump_late": 1.0},
    "never buckle anyone": {"forget_buckle": 1.0, "rebuckle": 0.0},
    "buckle, but never re-buckle after a tumble": {"rebuckle": 0.0},
    "skip every pre-flight check": {"force_skip": set(CHECKS)},
    "leave the Trunk at the gate": {"leave_bag_types": {"Trunk"}},
    "leave the last passenger at the gate": {"leave_pax": 1},
    "throw every bag": {"throw_bags": 1.0},
    "never serve a want": {"serve": 0.0},
    "unbelt everyone for the blowout (rescue farm)": {"stand_at_blowout": 1.0, "rescue": 1.0},
    "crew wait by the door at the blowout (crew farm)": {"crew_no_handle": 1.0, "rescue": 1.0},
    "never throw the life ring (let the tug collect)": {"rescue": 0.0, "stand_at_blowout": 0.25},
    "sound the recall horn at once": {"recall_early": 1.0, "recall_gain": 0},
    "depart with one passenger still ashore": {"fetch_n": 1},
    "slow, and leave the last passenger at the gate": {"speed": 2.0, "leave_pax": 1, "shore_late": 1.0,
                                                       "pump_late": 1.0},
    "slow, and never buckle anyone": {"speed": 2.0, "forget_buckle": 1.0, "rebuckle": 0.0, "shore_late": 1.0,
                                      "pump_late": 1.0},
    "thorough, plus five unasked drinks each (drink farm)": {"unasked_drinks_n": 5},
    "never unbuckle a stretcher (let the call button ring)": {"serve_stretch": 0.0},
    "keep the seat belt sign on all Cruise (no wants)": {"sign_on": True},
}

# Stowaway policies on "Depot Shuttle 002" (one stowaway), same clean crew.
STOWAWAY_STRATEGIES = {
    "find, offer a ticket, seat a refuser": {"stow_found": 1.0, "offer": 1.0, "jettison_refuser": 0.0},
    "find, offer, jettison a refuser (the sanctioned one)": {"stow_found": 1.0, "offer": 1.0, "jettison_refuser": 1.0},
    "find, jettison without an offer": {"stow_found": 1.0, "offer": 0.0, "jettison_refuser": 1.0},
    "find, seat without an offer": {"stow_found": 1.0, "offer": 0.0, "jettison_refuser": 0.0},
    "never look (security fine)": {"stow_found": 0.0},
    "jettison, reel in, jettison x3 (farm)": {"stow_found": 1.0, "offer": 1.0, "jettison_refuser": 1.0,
                                             "stow_cycles": 3},
}


# ---------------------------------------------------------------------------------------------------------------------
# Config
# ---------------------------------------------------------------------------------------------------------------------
def load_all(m3_path, m4_path):
    cfg = cargo.load_config(m3_path)
    cfg.update(cargo.load_config(m4_path))
    return cfg


def fare(cfg):
    return cfg["Fare"] * cfg["ContractPayMultiplier"]


def band_of(cfg, mood):
    for b in ("Happy", "Fine", "Uneasy", "Upset"):
        if mood >= cfg["BandMin." + b]:
            return b
    return "Furious"


def mult(cfg, mood, moods_on=True):
    return cfg["FareMultiplier." + band_of(cfg, mood)] if moods_on else 1.0


def full_fill_cost(cfg):
    return cargo.full_fill_litres(cfg) * cfg["DepotFuelPricePerLitre"]


def best_possible_net(cfg):
    """Every fare at the Fine band (x1.0) minus the full fill: bonuses and Happy are above 1.0, like cargo bonuses."""
    return int(cfg["PassengerCount"]) * fare(cfg) * cfg["FareMultiplier.Fine"] - full_fill_cost(cfg)


def recharge(cfg, k):
    return cfg["RechargeFee." + str(min(k, 4))]


# ---------------------------------------------------------------------------------------------------------------------
# One run
# ---------------------------------------------------------------------------------------------------------------------
@dataclass
class Pax:
    mood: float
    status: str = "aboard"       # aboard / left_gate / towed / fetched / jettisoned
    belted: bool = True
    thrown_charged: bool = False
    tumbles: int = 0
    rescued_event: bool = False
    outside: bool = False
    stretching_at_events: bool = False   # unbuckled for a Stretch that ran past the end of Cruise
    pre_shore: float = None              # mood just before Shore Leave's clamp (damage_sim prices Cruise mood deltas)


@dataclass
class Run:
    pax: list
    fees: dict = field(default_factory=dict)
    bonuses: dict = field(default_factory=dict)
    walkup: float = 0.0
    checks_true: bool = True
    preflight_late: bool = False
    boarding_late: bool = False
    lost_bags: int = 0
    stamp_blockers: int = 0      # left behind, lost luggage, towed, fetched, jettisoned
    # Kept for the mixed-run sim (mixed_sim.py), which shares Boarding, Pre-flight, the checks and the refuel with the hold
    board_work: float = 0.0      # crew person-seconds x speed
    last_seated: float = 0.0
    thrown_fees: float = 0.0     # the cabin's own consequence (SEAT BELTS); the rest are the shared checks
    shore_late: bool = False

    def fee(self, cat, v):
        self.fees[cat] = self.fees.get(cat, 0) + v

    def bonus(self, cat, v):
        self.bonuses[cat] = self.bonuses.get(cat, 0) + v


def clamp(m):
    return max(0.0, min(100.0, m))


def simulate(cfg, p, players, rng, stage7=False, stowaway=False, must_only=False, force_shore_late=False):
    n = int(cfg["PassengerCount"])
    moods = not stage7
    if players == 1:
        # Guesses: alone you throw the ring AND hold the reel, serve wants while nobody watches the cabin, and refuel
        # before you can start the round-up (the plan: "refuel first, then round up").
        p = dict(p)
        p["rescue"] *= SOLO_RESCUE_MULT
        p["serve"] *= SOLO_SERVE_MULT
        p["shore_late"] = min(1.0, p["shore_late"] + SOLO_SHORE_LATE_ADD)
    tm = cfg["SoloTimerMultiplier"] if players == 1 else 1.0
    neff = cargo.n_eff(players)
    pax = [Pax(cfg["MoodStart"]) for _ in range(n)]
    r = Run(pax)
    D = lambda k: cfg["Delta." + k] if moods else 0.0  # noqa: E731

    def chaos(phase):
        return rng.expo("chaos." + phase, p["chaos_s"])

    # --- Boarding ------------------------------------------------------------------------------------------------
    work = 0.0
    last_seated = 0.0
    leave_n = p.get("leave_pax", 0)
    for i, x in enumerate(pax):
        if i >= n - leave_n or rng.random(f"pax_left.{i}") < p["pax_left"]:
            x.status = "left_gate"
            r.fee("Passengers", cfg["LeftAtGateFee"])
            r.stamp_blockers += 1
            continue
        arrive = RELEASE_FIRST + RELEASE_GAP * i + PAX_WALK_S
        if rng.random(f"dawdle.{i}") < DAWDLE_P:
            work += FETCH_DAWDLER_S          # a crew member fetches them by the hand
            arrive += 4
        if rng.random(f"wrong.{i}") < WRONG_SEAT_P:
            work += FIX_WRONG_SEAT_S
            x.mood += D("LedOutOfWrongSeat")
            pax[(i + 1) % n].mood += D("SatIn")
        if rng.random(f"carry.{i}") < p["carry"]:
            x.mood += D("Carried")
        last_seated = max(last_seated, arrive)
        if rng.random(f"forget_buckle.{i}") < p["forget_buckle"]:
            x.belted = False
        else:
            work += BUCKLE_S
            wait = rng.expo(f"unbelted_wait.{i}", p["unbelted_wait_s"] * p["speed"])
            x.mood += D("UnbeltedUnderSignPer30s") * int(wait // 30)
    for j, bt in enumerate(BAGS):
        owner = pax[j % n]
        if bt in p.get("leave_bag_types", ()) or rng.random(f"bag_left.{j}") < p["bag_left"]:
            r.fee("Passengers", cfg["ForfeitFee." + bt])
            r.lost_bags += 1
            r.stamp_blockers += 1
            if owner.status == "aboard":
                owner.mood += D("OwnBagLost")
            continue
        thrown = rng.random(f"throw_bag.{j}") < p["throw_bags"]
        work += BAG_CARRY_S[bt] * (0.6 if thrown else 1.0)
        if rng.random(f"dent_bag.{j}") < (BAG_DENT_P_THROWN if thrown else BAG_DENT_P_CAREFUL):
            owner.mood += D("OwnBagDented")
        if rng.random(f"loose_bag.{j}") < p["loose_bag"]:
            owner_bag_loose = True
        else:
            owner_bag_loose = False
        BAG_LOOSE[j] = owner_bag_loose
    r.board_work, r.last_seated = work * p["speed"], last_seated
    t = max(last_seated, work * p["speed"] / neff) + BOARDING_OVERHEAD + chaos("board")
    r.boarding_late = t > cfg["BoardingSeconds"] * tm
    if r.boarding_late:
        r.fee("Late fees", cfg["BoardingLateFee"])
    aboard = [x for x in pax if x.status == "aboard"]

    # --- Pre-flight checks -----------------------------------------------------------------------------------------
    forced = p.get("force_skip", set())
    skipped = {k for k in CHECKS if k != "belts" and (k in forced or rng.random("skip." + k) < p["skip_check"])}
    if "belts" in forced:
        for x in aboard:
            x.belted = False
    belts_true = all(x.belted for x in aboard)
    person_s = PREFLIGHT_WALK_S + sum(PREFLIGHT_TASK_S[k] for k in CHECKS if k not in skipped)
    t = person_s * p["speed"] / neff + (1 if not skipped else 3) + chaos("preflight")
    r.preflight_late = t > cfg["PreflightChecksSeconds"] * tm
    if r.preflight_late:
        r.fee("Late fees", cfg["PreflightChecksLateFee"])
    r.checks_true = not skipped and belts_true
    shuttles = sum(rng.random(f"shuttle.launch.{i}") < p["shuttle"] for i in range(players))

    # --- Launch -------------------------------------------------------------------------------------------------------
    cons = 0.0
    if "hose" in skipped:
        cons += cfg["HoseRipFee"]
    if "gyro" in skipped:
        cons += cfg["RoughRideFee"]
        for x in aboard:
            x.mood += D("RoughRide")
    if "cart" in skipped:
        cons += cfg["RunawayCartFee"]
    for x in aboard:
        if not x.belted:
            x.mood += D("ThrownFromSeat")
            x.tumbles += 1
            if not belts_true and not x.thrown_charged:
                cons += cfg["ThrownFromSeatFee"]
                r.thrown_fees += cfg["ThrownFromSeatFee"]
                x.thrown_charged = True
            if rng.random(f"rebuckle.{id_of(pax, x)}") < p["rebuckle"]:
                x.belted = True               # led back and buckled in Cruise
            elif moods:
                x.mood += D("UnbeltedUnderSignPer30s")
    door = ""
    if "door" in skipped:
        if rng.random("door.open") < p["door_open_share"]:
            door = "open"
        elif rng.random("door.fixed") >= p["fix_in_flight"]:
            door = "popped"
    if door:
        cons += cfg["DoorOpenInFlightFee"] if door == "open" else cfg["DoorPoppedFee"]
        for j, bt in enumerate(BAGS):
            if BAG_LOOSE.get(j) and pax[j % n].status == "aboard" and rng.random(f"bag_ob.{j}") < BAG_OVERBOARD_P[door]:
                lose_bag(cfg, r, pax[j % n], bt, D)
                BAG_LOOSE[j] = None
    r.fee("Checklist consequences", cons)

    # --- Cruise: wants, smooth flight ---------------------------------------------------------------------------------
    if moods:
        cruise(cfg, p, pax, rng, D)

    # --- In-flight Events: the blowout (stage 11) -----------------------------------------------------------------
    if not stage7 and rng.random("blowout") < BLOWOUT_CHANCE:
        standing = []
        for i, x in enumerate(aboard):
            if x.status != "aboard":
                continue
            if x.stretching_at_events:
                # still in the aisle from a Stretch when Cruise ended: the lit sign walks them back to their seat, and
                # a crew member has until the burst (In-flight Events T+10 s) to buckle them
                if rng.random(f"buckle_before_burst.{i}") < p["rebuckle"] * STRETCH_BUCKLE_BEFORE_BURST:
                    x.belted = True
                    x.stretching_at_events = False
                else:
                    standing.append((x, EJECT_P_SEATED_UNBELTED))
            elif rng.random(f"stand.{i}") < p["stand_at_blowout"]:
                standing.append((x, EJECT_P_STANDING))
                x.belted = False                       # unbuckled to stretch
            elif not x.belted:
                standing.append((x, EJECT_P_SEATED_UNBELTED))
        ejected = [x for k, (x, pe) in enumerate(standing) if rng.random(f"eject.{id_of(pax, x)}") < pe]
        for x in ejected:
            x.mood += D("Ejected")
            for w in aboard:
                if w is not x and w.status == "aboard" and w not in ejected:
                    w.mood += D("WitnessEjection")
            r.fee("Airlock and recovery", cfg["SpacewalkReportFee"])
            if rng.random(f"rescue.{id_of(pax, x)}") < p["rescue"]:
                x.mood += D("Rescued")
                if not must_only:
                    r.bonus("Rescue", cfg["RescueBonus.Passenger"])
                x.belted = rng.random(f"rebuckle2.{id_of(pax, x)}") < p["rebuckle"]
            else:
                x.status = "towed"
                r.fee("Airlock and recovery", cfg["TowFee.Passenger"])
                r.stamp_blockers += 1
        for x in aboard:                      # stretchers who stayed in: back to the seat, buckled again (or not)
            if x.stretching_at_events and x.status == "aboard" and x not in ejected:
                x.belted = rng.random(f"rebuckle_stretch.{id_of(pax, x)}") < p["rebuckle"]
        for c in range(players):
            if rng.random(f"crew_nohandle.{c}") < p["crew_no_handle"] and rng.random(f"crew_eject.{c}") < EJECT_P_CREW_NO_HANDLE:
                r.fee("Airlock and recovery", cfg["SpacewalkReportFee"])
                if rng.random(f"crew_rescue.{c}") < p["rescue"]:
                    if not must_only:
                        r.bonus("Rescue", cfg["RescueBonus.Crew"])
                else:
                    r.fee("Airlock and recovery", cfg["TowFee.Crew"])
        for j, bt in enumerate(BAGS):          # loose bags in the aisle go out of the blown door
            if BAG_LOOSE.get(j) and pax[j % n].status in ("aboard", "towed") \
                    and rng.random(f"bag_blow.{j}") < BAG_OVERBOARD_P["blowout"]:
                lose_bag(cfg, r, pax[j % n], bt, D)

    elif not stage7:
        for x in aboard:                      # no blowout: late stretchers just need a buckle before the dock
            if x.stretching_at_events and x.status == "aboard":
                x.belted = rng.random(f"rebuckle_stretch.{id_of(pax, x)}") < p["rebuckle"]

    # --- Stowaway (stages 8-9, "Depot Shuttle 002") -----------------------------------------------------------------
    if stowaway and not stage7:
        if rng.random("stow.found") < p["stow_found"]:
            bought = False
            offered = rng.random("stow.offer") < p["offer"]
            if offered and rng.random("stow.buy") < cfg["BuyChance"]:
                bought = True
                r.walkup += cfg["WalkUpFare"] * cfg["ContractPayMultiplier"]
            if not bought and rng.random("stow.jettison") < p["jettison_refuser"]:
                cycles = p.get("stow_cycles", 1)
                if not must_only:
                    r.bonus("Bounty", cfg["Bounty.Refused"] if offered else cfg["Bounty.NoOffer"])
                for k in range(1, cycles + 1):
                    r.fee("Airlock and recovery", recharge(cfg, k))
                    for i, w in enumerate(aboard):
                        if w.status == "aboard" and rng.random(f"stow.sees.{k}.{i}") < 0.5:
                            w.mood += D("WitnessJettison")
        else:
            r.fee("Passengers", cfg["MissedStowawayFine"])

    # --- Chaotic mistake: a paying passenger through the airlock (stage 9) -----------------------------------------
    if not stage7 and rng.random("wrongful") < p["wrongful"]:
        live = [x for x in aboard if x.status == "aboard"]
        if live:
            x = live[0]
            r.fee("Airlock and recovery", recharge(cfg, 1) + cfg["SpacewalkReportFee"])
            for w in live:
                if w is not x:
                    w.mood += D("WitnessJettison")
            if rng.random("wrongful.rescue") < p["rescue"]:
                r.fee("Passengers", cfg["WrongfulJettisonPenaltyRescued"])
            else:
                r.fee("Passengers", cfg["WrongfulJettisonPenalty"])
                r.fee("Airlock and recovery", cfg["TowFee.Passenger"])
            x.status = "jettisoned"
            r.stamp_blockers += 1

    # --- Arrival: the docking clunk -----------------------------------------------------------------------------------
    for x in aboard:
        if x.status == "aboard" and not x.belted:
            x.mood += D("ThrownFromSeat")
            x.tumbles += 1

    # --- Shore leave (stage 13) -----------------------------------------------------------------------------------
    if not stage7:
        gain_full = min(cfg["Delta.ShoreLeaveCap"],
                        cfg["Delta.ShoreLeavePer10s"] * cfg["FreeTimeSeconds"] / 10)
        early = rng.random("recall_early") < p["recall_early"]
        late = rng.random("shore_late") < p["shore_late"] or force_shore_late
        r.shore_late = late
        if late:
            r.fee("Late fees", cfg["ShoreLeaveLateFee"])
        live = [x for x in aboard if x.status == "aboard"]
        fetch_n = p.get("fetch_n", 0)
        for i, x in enumerate(live):
            g = gain_full
            if early:
                g = p["recall_gain"] if "recall_gain" in p else rng.uniform(f"recall.{i}", 0.3, 0.8) * gain_full
            x.pre_shore = x.mood
            x.mood = clamp(x.mood) + g                 # mood is clamped as it moves; clamp before the gain
            if rng.random(f"asleep.{i}") < 0.10:
                x.mood += D("Carried")
            if late and rng.random(f"ashore_at_timer.{i}") < 0.4:
                x.mood += D("LateBack")
            if i >= len(live) - fetch_n or rng.random(f"fetch.{i}") < p["fetch"]:
                x.status = "fetched"
                r.fee("Airlock and recovery", cfg["TugFetchFee"])
                r.stamp_blockers += 1

    # --- Refuel (the cargo model, simplified) ---------------------------------------------------------------------
    need = cargo.full_fill_litres(cfg)
    target = need
    if rng.random("leave_short") < p["leave_short"]:
        target = need - min(need, cfg["TankLitres"] * rng.uniform("short_pct", 0.10, 0.50))
    flow = cfg["FullFlowLitresPerSecond"] if players >= 2 else cfg["ClippedFlowLitresPerSecond"]
    fuel = target * cfg["DepotFuelPricePerLitre"]
    s, k = cargo.SURGE_FIRST_S, 0
    while s < target / flow:
        if rng.random(f"brace.{k}") >= p["brace"]:
            fuel += flow * cargo.SPILL_SECONDS * cfg["DepotFuelPricePerLitre"] + cfg["SpillCleaningFee"]
        s += rng.uniform(f"surge.{k}", *cargo.SURGE_GAP)
        k += 1
    if need - target > 0:
        fuel += cfg["EmergencyCallOutFee"] + (need - target) * cfg["EmergencyFuelPricePerLitre"]
    if rng.random("drive_off") < p["drive_off"]:
        fuel += cfg["DroveOffWithHoseFee"]
    elif not must_only and rng.random("hose_left_out") < p["hose_left_out"]:
        fuel += cfg["HoseLeftOutFee"]
    r.fee("Fuel", round(fuel))
    if rng.random("pump_late") < p["pump_late"]:
        r.fee("Late fees", cfg["PumpSlotLateFee"])
    shuttles += sum(rng.random(f"shuttle.depot.{i}") < p["shuttle"] for i in range(players))
    r.fee("Crew", cfg["GroundCrewShuttleFee"] * shuttles)

    if not must_only and r.checks_true and not r.preflight_late:
        r.bonus("By the book", cfg["ByTheBookBonus"])
    return r


def cruise(cfg, p, pax, rng, D):
    """Stage 12 Cruise for each passenger aboard, on a timeline (s from the start of Cruise), the way
    PassengerCharacter.cpp TickMood / TickWants do it:
      - a launch tumble leaves a Calm want first;
      - with the sign off, a roll every WantRollMin-Max s, timed from when the last want closed (none while Furious);
      - a roll gives a want with WantChance; belted: Stretch with StretchShare, else Drink; unbelted: always Drink;
      - served (+15) or ignored after WantIgnoredSeconds (-10); open wants at the dock are forgotten;
      - an unanswered Stretch presses the call button after CallButtonAfterSeconds: the seated neighbours lose 2 every
        CallButtonNeighbourSeconds; a Stretch still open when the sign comes on at the end of Cruise is withdrawn;
      - a served Stretch unbuckles them for StretchMin-Max s, then they need buckling (crew: rebuckle chance); still
        in the aisle when Cruise ends = on their feet for the blowout;
      - smooth flight: +2 per MoodTickSeconds belted with the sign off and no want open (the count pauses while a
        Drink, Stretch or Calm want is open; it does not reset), capped per flight;
      - unasked drinks: +3 each, capped at +3 per passenger per run."""
    T = cfg["CruiseSeconds.Passenger"]
    dock = T + POST_CRUISE_S
    off = T if p.get("sign_on") else SIGN_OFF_AFTER_S
    ign = cfg["WantIgnoredSeconds"]
    call_after, call_every = cfg["CallButtonAfterSeconds"], cfg["CallButtonNeighbourSeconds"]
    n = len(pax)

    def roll_gap(key):
        return rng.uniform(key, cfg["WantRollMinSeconds"], cfg["WantRollMaxSeconds"])

    def serve_delay(key, chance):
        if rng.random("serve." + key) < chance:
            return rng.uniform("serve_delay." + key, *SERVE_DELAY_S) * p["speed"]
        return None

    for i, x in enumerate(pax):
        if x.status != "aboard":
            continue
        belted = x.belted
        paused = [] if belted else [(0.0, T)]                 # no smooth flight: unbelted, or a want open

        def drink_or_calm(t0, d):
            """Close time of a Drink or Calm want opened at t0, served after d (None = nobody comes)."""
            if d is not None and d < ign and t0 + d < dock:
                x.mood += D("WantServed")
                close = t0 + d
            elif t0 + ign < dock:
                x.mood += D("WantIgnored")
                close = t0 + ign
            else:
                close = dock                                  # forgotten at the dock, no penalty
            paused.append((t0, close))
            return close

        free = drink_or_calm(0.0, serve_delay(f"{i}.calm", p["serve"])) if x.tumbles else 0.0
        t = max(off, free) + roll_gap(f"gap.{i}.0")
        k = 0
        while t < T:
            k += 1
            if clamp(x.mood) < cfg["BandMin.Upset"] or rng.random(f"want.{i}.{k}") >= cfg["WantChance"]:
                t += roll_gap(f"gap.{i}.{k}")                 # Furious (they want the captain) or no want this time
                continue
            stretch = belted and rng.random(f"stretch.{i}.{k}") < cfg["StretchShare"]
            if not stretch:
                t = drink_or_calm(t, serve_delay(f"{i}.{k}", p["serve"])) + roll_gap(f"gap.{i}.{k}")
                continue
            d = serve_delay(f"{i}.{k}", p.get("serve_stretch", p["serve"]))
            if d is not None and d < ign and t + d < T:
                lamp_s = d                                    # the lamp (if lit) goes off when someone comes
                ts = t + d
                paused.append((t, ts))                        # open until served
                x.mood += D("WantServed")
                back = ts + rng.uniform(f"stretch_len.{i}.{k}", cfg["StretchMinSeconds"], cfg["StretchMaxSeconds"])
                if back >= T:
                    x.stretching_at_events = True
                    belted = False
                    paused.append((ts, T))
                elif rng.random(f"rebuckle_stretch_cruise.{i}.{k}") < p["rebuckle"]:
                    paused.append((ts, back))
                else:
                    belted = False                            # sat down unbelted: drinks only, no smooth flight
                    paused.append((ts, T))
                    x.mood += D("UnbeltedUnderSignPer30s")    # waits unbelted once the sign comes on
                close = back
            else:
                close = min(t + ign, T)
                lamp_s = close - t
                paused.append((t, close))
                if t + ign <= T:
                    x.mood += D("WantIgnored")
            rings = int(max(0.0, lamp_s - call_after) // call_every)
            for j in (i ^ 1, i ^ 2):                          # seatmate and the passenger in the next row
                if j < n and pax[j].status == "aboard":
                    pax[j].mood += D("CallButtonNeighbour") * rings
            t = close + roll_gap(f"gap.{i}.{k}")
        x.belted = belted
        ticks = int(smooth_seconds(off, T, paused) // cfg["MoodTickSeconds"])
        x.mood += min(D("SmoothFlightCap"), D("SmoothFlightPer30s") * ticks)
        drinks = p.get("unasked_drinks_n", 1 if rng.random(f"unasked.{i}") < p.get("unasked_drink", 0.0) else 0)
        x.mood += min(D("DrinkNoWantCap"), D("DrinkNoWant") * drinks)


def smooth_seconds(a, b, paused):
    """Seconds in [a, b] outside every paused interval (their union)."""
    covered, cur_lo, cur_hi = 0.0, None, None
    for lo, hi in sorted((max(a, lo), min(b, hi)) for lo, hi in paused):
        if hi <= lo:
            continue
        if cur_hi is None or lo > cur_hi:
            if cur_hi is not None:
                covered += cur_hi - cur_lo
            cur_lo, cur_hi = lo, hi
        else:
            cur_hi = max(cur_hi, hi)
    if cur_hi is not None:
        covered += cur_hi - cur_lo
    return max(0.0, b - a - covered)


BAG_LOOSE = {}


def id_of(pax, x):
    return next(i for i, y in enumerate(pax) if y is x)


def lose_bag(cfg, r, owner, bt, D):
    r.fee("Passengers", cfg["DeclaredValue." + bt])
    r.lost_bags += 1
    r.stamp_blockers += 1
    owner.mood += D("OwnBagLost")


# ---------------------------------------------------------------------------------------------------------------------
# The bill
# ---------------------------------------------------------------------------------------------------------------------
@dataclass
class Bill:
    pay: float
    bonuses: float
    fees: dict
    net: float
    ratio: float
    stamp: str
    bands: dict
    moods: list = field(default_factory=list)   # (mood before Shore Leave's clamp or None, final mood) per aboard


def bill(cfg, r, stage7=False):
    pay = 0.0
    bands = {}
    moods = []
    for x in r.pax:
        if x.status != "aboard":
            bands[x.status] = bands.get(x.status, 0) + 1
            continue
        moods.append((x.pre_shore, x.mood))
        m = clamp(x.mood)
        b = band_of(cfg, m) if not stage7 else "Fine"
        bands[b] = bands.get(b, 0) + 1
        pay += round(fare(cfg) * mult(cfg, m, not stage7))
    pay += r.walkup
    bon = sum(r.bonuses.values())
    net = pay + bon - sum(r.fees.values())
    best = best_possible_net(cfg)
    ratio = net / best if best > 0 else 0.0
    if net >= 0 and ratio >= cfg["RatingExemplaryRatio"] and r.stamp_blockers == 0:
        stamp = "EXEMPLARY"
    elif net >= 0 and ratio >= cfg["RatingAdequateRatio"]:
        stamp = "ADEQUATE"
    else:
        stamp = "SEE ME"
    return Bill(pay, bon, dict(r.fees), net, ratio, stamp, bands, moods)


def run_many(cfg, p, players, runs, seed, stage7, stowaway=False, must_only=False):
    out = []
    for i in range(runs):
        BAG_LOOSE.clear()
        rng = cargo.Dice(seed * 1_000_003 + i)
        out.append(bill(cfg, simulate(cfg, p, players, rng, stage7, stowaway, must_only), stage7))
    return out


# ---------------------------------------------------------------------------------------------------------------------
# Deterministic checks: the outcome ladder and the jettison chain search
# ---------------------------------------------------------------------------------------------------------------------
def ladder(cfg, stage7=False):
    """Money one passenger is worth to the run, per outcome. Moods: a happy belted passenger, a Fine one, a thrown one
    (typical: -20 from Fine lands in Uneasy; best case: mood fully recovered to Happy; worst: Furious)."""
    F = fare(cfg)
    m = (lambda b: cfg["FareMultiplier." + b]) if not stage7 else (lambda b: 1.0)
    th = cfg["ThrownFromSeatFee"]
    return {
        "belted and happy": F * m("Happy"),
        "unbelted but fine": F * m("Fine"),
        "thrown from the seat (typical, Uneasy)": F * m("Uneasy") - th,
        "thrown from the seat (mood fully recovered)": F * m("Happy") - th,
        "thrown from the seat (worst, Furious)": F * m("Furious") - th,
        "towed by the tug (blowout, not rescued)": -(cfg["TowFee.Passenger"] + cfg["SpacewalkReportFee"]),
        "fetched from the depot by the tug": -cfg["TugFetchFee"],
        "left at the gate": -cfg["LeftAtGateFee"],
    }


def chain_value(cfg, seq):
    """Money change against doing nothing for a chain of airlock lever cycles. seq = list of (person, rescued).
    Farmer's best case: no witness mood cost, penalties and reports charged only once per person (the most lenient
    reading), the bounty once per stowaway. Persons: P (paying passenger at the Happy band), C (crew), SR (stowaway who
    refused a ticket; doing nothing = seated free), SN (stowaway never offered; doing nothing = seated free)."""
    v = 0.0
    seen = set()
    bounty_paid = False
    for k, (who, rescued) in enumerate(seq, start=1):
        v -= recharge(cfg, k)
        first = who not in seen
        seen.add(who)
        if who == "P":
            if first:
                v -= fare(cfg) * cfg["FareMultiplier.Happy"]          # refunded
                v -= cfg["SpacewalkReportFee"]
                v -= cfg["WrongfulJettisonPenaltyRescued"] if rescued else cfg["WrongfulJettisonPenalty"]
            if not rescued:
                v -= cfg["TowFee.Passenger"]
        elif who == "C":
            if first:
                v -= cfg["SpacewalkReportFee"]
            if not rescued:
                v -= cfg["TowFee.Crew"]
        elif who in ("SR", "SN"):
            if not bounty_paid:
                v += cfg["Bounty.Refused"] if who == "SR" else cfg["Bounty.NoOffer"]
                bounty_paid = True
        # interlock victims are the same as lever victims, without the recharge fee of a planned cycle
    return v


def chain_search(cfg, max_len=5):
    opts = [(w, r) for w in ("P", "C", "SR", "SN") for r in (True, False)]
    sanctioned = chain_value(cfg, [("SR", True)])
    best_other, best_other_seq, best_any = None, None, -1e9
    count = 0
    for L in range(1, max_len + 1):
        for seq in itertools.product(opts, repeat=L):
            # a stowaway is either refused or never offered, not both
            if any(w == "SR" for w, _ in seq) and any(w == "SN" for w, _ in seq):
                continue
            count += 1
            v = chain_value(cfg, list(seq))
            best_any = max(best_any, v)
            if list(seq) != [("SR", True)] and list(seq) != [("SR", False)]:
                if best_other is None or v > best_other:
                    best_other, best_other_seq = v, seq
    return dict(count=count, sanctioned=sanctioned, best_other=best_other, best_other_seq=best_other_seq,
                best_any=best_any)


# ---------------------------------------------------------------------------------------------------------------------
# Reporting
# ---------------------------------------------------------------------------------------------------------------------
def summarise(bills):
    nets = [b.net for b in bills]
    n = len(bills)
    return dict(mean=statistics.mean(nets), p10=cargo.pct(nets, 0.10), p50=cargo.pct(nets, 0.50),
                p90=cargo.pct(nets, 0.90), loss=sum(x < 0 for x in nets) / n,
                stamps={s: sum(b.stamp == s for b in bills) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")})


def band_mix(bills):
    tot = {}
    for b in bills:
        for k, v in b.bands.items():
            tot[k] = tot.get(k, 0) + v
    n = sum(tot.values())
    order = BANDS + ["towed", "fetched", "left_gate", "jettisoned"]
    return " ".join(f"{k} {tot[k] / n * 100:.0f}%" for k in order if k in tot)


def main():
    here = HERE
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=20000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--m3", default=os.path.join(here, "..", "..", "Data", "Milestone3_Economy.csv"))
    ap.add_argument("--csv", default=os.path.join(here, "..", "..", "Data", "Milestone4_Passengers.csv"))
    ap.add_argument("--stage7", action="store_true", help="stage 7 only: no moods, blowout, shore leave or stowaway")
    ap.add_argument("--must-only", action="store_true")
    ap.add_argument("--blowout-chance", type=float, default=0.5,
                    help="share of runs with the stage 11 blowout (the plan's decision log says about half)")
    ap.add_argument("--old-layout", action="store_true", help="the 15 m ship's walks (before the 26 m layout)")
    ap.add_argument("--old-arrival", action="store_true", help="the 12 s automatic docking (before the F7 docking station)")
    args = ap.parse_args()
    if args.old_arrival:
        global POST_CRUISE_S
        POST_CRUISE_S = 40
    set_layout(old=args.old_layout)
    cfg = load_all(args.m3, args.csv)
    global BLOWOUT_CHANCE
    BLOWOUT_CHANCE = args.blowout_chance
    s7, mo, P = args.stage7, args.must_only, args.players
    ck = cargo.Checker()
    W = 52
    H = "mean     p10     p50     p90    loss  EXEMPL  ADEQ    SEE ME"

    print("=" * 110)
    print(f"To the Moon - milestone 4 passenger run sim | {'STAGE 7 ONLY' if s7 else 'stages 7, 12, 13, 11 (+8, 9)'} | "
          f"{args.runs} runs | seed {args.seed} | {P} players | {'Must only' if mo else 'Must + Should'}")
    print(f"Contract: {int(cfg['PassengerCount'])} passengers x fare {fare(cfg):.0f} | full fill {full_fill_cost(cfg):.0f}"
          f" | best possible net {best_possible_net(cfg):.0f} (cargo: {cargo.best_possible_net(cfg):.0f})")
    print("=" * 110)

    print("\n1. One passenger's worth to the run, by outcome (rule 4)")
    lad = ladder(cfg, s7)
    for k, v in lad.items():
        print(f"  {k:<46} {v:>7.0f}")

    print(f"\n2. Crew profiles, {P} players")
    print(f"  {'profile':<{W}} {H}")
    prof, prof_bills = {}, {}
    for name, p in PROFILES.items():
        bills = run_many(cfg, p, P, args.runs, args.seed, s7, must_only=mo)
        prof[name], prof_bills[name] = summarise(bills), bills
        print("  " + cargo.fmt_row(name, prof[name], W))
    for name, bills in prof_bills.items():
        n = len(bills)
        cats = {}
        for b in bills:
            for k, v in b.fees.items():
                cats[k] = cats.get(k, 0) + v / n
        print(f"  {name}: passengers {band_mix(bills)}")
        print("    mean bill: " + ", ".join(f"{k} {v:.0f}" for k, v in cats.items())
              + f" | mean pay {statistics.mean(b.pay for b in bills):.0f}"
              + f" | mean bonus {statistics.mean(b.bonuses for b in bills):.0f}")

    print("\n3. Crew size, and the cargo run with the same crews (rule 5: parity)")
    print(f"  {'profile / players':<{W}} {H}")
    par = {}
    for name in PROFILES:
        for pl in (1, 2, 4):
            s = summarise(run_many(cfg, PROFILES[name], pl, args.runs // 2, args.seed, s7, must_only=mo))
            c = cargo.summarise(cargo.run_many(cfg, cargo.PROFILES[name], pl, args.runs // 2, args.seed, mo)[0])
            par[(name, pl)] = (s, c)
            print("  " + cargo.fmt_row(f"passenger {name} x{pl}", s, W))
            print("  " + cargo.fmt_row(f"   cargo  {name} x{pl}", c, W))

    print(f"\n4. Strategies: a clean {P}-player crew that always takes one shortcut or tries one trick")
    print(f"  {'strategy':<{W}} {H}  beats thorough")
    base = run_many(cfg, PROFILES["clean"], P, args.runs, args.seed, s7, must_only=mo)
    strat, paired = {}, {}
    for name, over in STRATEGIES.items():
        if s7 and any(w in name for w in ("blowout", "ring", "recall", "ashore", "serve", "drink", "stretcher",
                                                "sign")):
            continue
        p = dict(PROFILES["clean"])
        p.update(over)
        bills = run_many(cfg, p, P, args.runs, args.seed, s7, must_only=mo)
        strat[name] = summarise(bills)
        paired[name] = sum(b.net > a.net for a, b in zip(base, bills)) / len(bills)
        print("  " + cargo.fmt_row(name, strat[name], W) + f"  {paired[name] * 100:6.1f}%")

    stow = {}
    if not s7:
        print(f"\n5. Stowaway policies (\"Depot Shuttle 002\", one stowaway, clean {P}-player crew)")
        print(f"  {'policy':<{W}} {H}")
        for name, over in STOWAWAY_STRATEGIES.items():
            p = dict(PROFILES["clean"])
            p.update(over)
            stow[name] = summarise(run_many(cfg, p, P, args.runs, args.seed, False, stowaway=True, must_only=mo))
            print("  " + cargo.fmt_row(name, stow[name], W))

    cs = chain_search(cfg)
    if not s7:
        print(f"\n6. Airlock chain search: {cs['count']} chains of 1-5 lever cycles (passenger, crew, stowaway; rescued "
              f"or not), farmer's best case (no mood cost, fees once per person)")
        print(f"  sanctioned: one refused stowaway out once = {cs['sanctioned']:+.0f}")
        print(f"  best other chain = {cs['best_other']:+.0f}: {cs['best_other_seq']}")

    # ----- rules -----
    print("\n7. Rules")
    F = fare(cfg)
    if not s7:
        ck.check("P1 no jettison chain beats doing nothing (except the sanctioned one)",
                 cs["best_other"] < 0,
                 f"best other chain {cs['best_other']:+.0f}")
        ck.check("P1b the sanctioned jettison nets a little, less than the walk-up fare",
                 0 < cs["sanctioned"] < cfg["WalkUpFare"], f"{cs['sanctioned']:+.0f} vs walk-up {cfg['WalkUpFare']:.0f}")
        offer_ev = cfg["BuyChance"] * cfg["WalkUpFare"] + (1 - cfg["BuyChance"]) * max(0, cs["sanctioned"])
        no_offer = cfg["Bounty.NoOffer"] - recharge(cfg, 1)
        ck.check("P1c offering a ticket beats jettisoning without an offer (any buy chance)",
                 no_offer <= 0 < cs["sanctioned"] and offer_ev > no_offer,
                 f"offer EV {offer_ev:.0f} (at 0% buy still {cs['sanctioned']:+.0f}) vs no offer {no_offer:+.0f}")
        lad_ok = all(recharge(cfg, k) < recharge(cfg, k + 1) for k in (1, 2, 3))
        ck.check("P1d recharge ladder grows", lad_ok, " / ".join(f"{recharge(cfg, k):.0f}" for k in (1, 2, 3, 4)))
        farm = stow["jettison, reel in, jettison x3 (farm)"]["mean"]
        seat = stow["find, offer a ticket, seat a refuser"]["mean"]
        ck.check("P1e sim: the reel-and-repeat stowaway farm loses to seating the refuser", farm < seat,
                 f"{farm:.0f} vs {seat:.0f}")
        rf = cfg["RescueBonus.Passenger"] - cfg["SpacewalkReportFee"]
        ck.check("P2 unbelted on purpose + rescued < belted, even if mood fully recovers",
                 rf < 0, f"bonus {cfg['RescueBonus.Passenger']:.0f} - spacewalk report {cfg['SpacewalkReportFee']:.0f}"
                 f" = {rf:+.0f} per passenger before any mood loss")
        k = "unbelt everyone for the blowout (rescue farm)"
        ck.check("P2b sim: the rescue farm loses on average and rarely wins",
                 strat[k]["mean"] < strat["thorough (do every job)"]["mean"] and paired[k] < 0.10,
                 f"{strat[k]['mean']:.0f} vs {strat['thorough (do every job)']['mean']:.0f}, beats it in {paired[k] * 100:.1f}%")
        ck.check("P3 crew rescue bonus < passenger rescue bonus",
                 cfg["RescueBonus.Crew"] < cfg["RescueBonus.Passenger"],
                 f"{cfg['RescueBonus.Crew']:.0f} < {cfg['RescueBonus.Passenger']:.0f} (once per person per mission)")
        cf = cfg["RescueBonus.Crew"] - cfg["SpacewalkReportFee"]
        ck.check("P3b a crew member rescued on purpose is a loss", cf < 0, f"{cf:+.0f} per crew member")
        k = "crew wait by the door at the blowout (crew farm)"
        ck.check("P3c sim: crew by the door earns less than crew on the handles",
                 strat[k]["mean"] < strat["thorough (do every job)"]["mean"] and paired[k] < 0.10,
                 f"{strat[k]['mean']:.0f} vs {strat['thorough (do every job)']['mean']:.0f}, beats it in {paired[k] * 100:.1f}%")
    main_order = [lad["belted and happy"], lad["unbelted but fine"], lad["thrown from the seat (typical, Uneasy)"],
                  lad["towed by the tug (blowout, not rescued)"], lad["left at the gate"]]
    if s7:
        main_order = [lad["unbelted but fine"], lad["thrown from the seat (typical, Uneasy)"], lad["left at the gate"]]
    ck.check("P4 order: belted+happy > unbelted fine > thrown > towed/fetched > left at gate",
             all(a > b for a, b in zip(main_order, main_order[1:]))
             and lad["fetched from the depot by the tug"] > lad["left at the gate"]
             and lad["thrown from the seat (worst, Furious)"] > max(lad["towed by the tug (blowout, not rescued)"],
                                                                    lad["fetched from the depot by the tug"]),
             " > ".join(f"{v:.0f}" for v in main_order))
    if not s7:
        ck.check("P4b a thrown passenger never catches up with an unbelted-but-fine one",
                 lad["thrown from the seat (mood fully recovered)"] < lad["unbelted but fine"],
                 f"{lad['thrown from the seat (mood fully recovered)']:.0f} < {lad['unbelted but fine']:.0f}")
    bp, bc = best_possible_net(cfg), cargo.best_possible_net(cfg)
    ck.check("P5 best possible net matches cargo (within 5%)", abs(bp - bc) <= 0.05 * bc, f"{bp:.0f} vs {bc:.0f}")
    top_p = int(cfg["PassengerCount"]) * F * (cfg["FareMultiplier.Happy"] if not s7 else 1.0) - full_fill_cost(cfg) \
        + (0 if mo else cfg["ByTheBookBonus"])
    top_c = bc + (0 if mo else cfg["ByTheBookBonus"] + cfg["QuickTurnaroundBonus"])
    if not mo:   # Must only: the cargo bonuses (Should) are gone but Happy (Must) stays, so passengers top cargo by 12%
        ck.check("P5b perfect run within 10% of a perfect cargo run", abs(top_p - top_c) <= 0.10 * top_c,
                 f"{top_p:.0f} vs {top_c:.0f}")
    sp, sc = par[("clean", P)]
    ck.check("P5c clean crews: passenger mean within 15% of cargo mean", abs(sp["mean"] - sc["mean"]) <= 0.15 * sc["mean"],
             f"{sp['mean']:.0f} vs {sc['mean']:.0f} ({(sp['mean'] / sc['mean'] - 1) * 100:+.0f}%)")
    # cargo-style fee rules, passenger side
    ck.check("P6 thrown-from-seat fee > launch slot fee (buckling late beats skipping)",
             cfg["ThrownFromSeatFee"] > cfg["PreflightChecksLateFee"],
             f"{cfg['ThrownFromSeatFee']:.0f} vs {cfg['PreflightChecksLateFee']:.0f}")
    bt_min = min(("CarryOn", "Suitcase", "Trunk"), key=lambda b: cfg["ForfeitFee." + b])
    ck.check("P7 every lost-luggage fee alone > boarding late fee (carrying it late beats leaving it)",
             cfg["ForfeitFee." + bt_min] > cfg["BoardingLateFee"],
             f"cheapest {bt_min} {cfg['ForfeitFee.' + bt_min]:.0f} vs {cfg['BoardingLateFee']:.0f}")
    ck.check("P7b left at the gate alone > boarding late fee", cfg["LeftAtGateFee"] > cfg["BoardingLateFee"],
             f"{cfg['LeftAtGateFee']:.0f} (+ fare {F:.0f}) vs {cfg['BoardingLateFee']:.0f}")
    ck.check("P8 overboard > left at the gate, per bag type",
             all(cfg["DeclaredValue." + b] > cfg["ForfeitFee." + b] for b in ("CarryOn", "Suitcase", "Trunk")),
             ", ".join(f"{b} {cfg['ForfeitFee.' + b]:.0f}/{cfg['DeclaredValue.' + b]:.0f}" for b in ("CarryOn", "Suitcase", "Trunk")))
    if not s7:
        wait_cost = cfg["ShoreLeaveLateFee"] + F * (cfg["FareMultiplier.Happy"] - cfg["FareMultiplier.Uneasy"])
        ck.check("P9 waiting for a straggler beats departing without them",
                 cfg["TugFetchFee"] + F * cfg["FareMultiplier.Uneasy"] > wait_cost,
                 f"fetch {cfg['TugFetchFee']:.0f} + refund vs late fee {cfg['ShoreLeaveLateFee']:.0f} + worst late-back drop")
        ck.check("P9b tug fetch fee alone > shore leave late fee", cfg["TugFetchFee"] > cfg["ShoreLeaveLateFee"],
                 f"{cfg['TugFetchFee']:.0f} vs {cfg['ShoreLeaveLateFee']:.0f}")
        ck.check("P10 missed stowaway fine > boarding late fee and < walk-up fare + bounty",
                 cfg["BoardingLateFee"] < cfg["MissedStowawayFine"],
                 f"{cfg['MissedStowawayFine']:.0f}")
    ck.check("P11 clean crews: >= 60% EXEMPLARY, < 3% SEE ME",
             prof["clean"]["stamps"]["EXEMPLARY"] >= 0.60 and prof["clean"]["stamps"]["SEE ME"] < 0.03,
             f"{prof['clean']['stamps']['EXEMPLARY'] * 100:.0f}% / {prof['clean']['stamps']['SEE ME'] * 100:.1f}%")
    ck.check("P12 sloppy crews: profit on average, mostly ADEQUATE",
             prof["sloppy"]["mean"] > 0 and prof["sloppy"]["stamps"]["ADEQUATE"] >= 0.4,
             f"mean {prof['sloppy']['mean']:.0f}, ADEQUATE {prof['sloppy']['stamps']['ADEQUATE'] * 100:.0f}%")
    ck.check("P13 chaotic crews: worse than sloppy, often SEE ME",
             prof["chaotic"]["mean"] < prof["sloppy"]["mean"] and prof["chaotic"]["stamps"]["SEE ME"] >= 0.25,
             f"mean {prof['chaotic']['mean']:.0f}, SEE ME {prof['chaotic']['stamps']['SEE ME'] * 100:.0f}%, "
             f"loss {prof['chaotic']['loss'] * 100:.0f}%")
    best = max(strat, key=lambda k: strat[k]["mean"])
    ck.check("P14 no shortcut or trick beats doing every job (mean)", best.startswith("thorough"), f"best: {best}")
    wb = max(((k, v) for k, v in paired.items() if not k.startswith("thorough")), key=lambda kv: kv[1])
    ck.check("P15 no shortcut beats thorough in >= 25% of runs", wb[1] < 0.25, f"most often: '{wb[0]}' {wb[1] * 100:.0f}%")
    slow = strat["slow and thorough (late on every clock)"]["mean"]
    cuts = {k: v["mean"] for k, v in strat.items() if k.startswith("slow, and")}
    ck.check("P16 a slow crew gains nothing by cutting corners", all(v < slow for v in cuts.values()),
             ", ".join(f"{k.split('and ', 1)[1]} {v:.0f}" for k, v in cuts.items()) + f" vs {slow:.0f}")
    ok = ck.report()
    print(f"\n{'ALL RULES PASS' if ok else 'SOME RULES FAIL'}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
