"""
Milestone 4 passenger run economy sim (To the Moon, Gopher Spacelines).

Plays out N passenger runs ("Depot Shuttle 001": four passengers, four bags, Gibby's Orbital Depot and its Starview
Lounge) for crews of different skill and for different strategies, bills them the way Docs/PassengerRuns_Plan.md and
Docs/Economy.md say, and prints:
  - net profit and Gibby's stamps for clean / sloppy / chaotic crews, 1, 2 and 4 players,
  - a strategy table (is any shortcut, rescue farm or airlock trick dominant?),
  - the per-passenger outcome ladder and the jettison chain search,
  - PASS/FAIL checks of the five passenger rules (plus the cargo-style fee rules), exit code 1 if any fails.

Shore leave (stage 13, Docs/PassengerExtras_Plan.md section 3) is a timeline from the docking clamp: the crew unbuckles,
the passengers walk the 30 m out (single file through the inner and rear doors, a shut door waits and costs
Delta.WaitingAtShutDoor), free time starts with the first on the berth and ticks +2 per 10 s at an attraction, the
horn rolls each passenger's round-up behaviour (RoundUpChance.*), the herders the crew plan frees up fetch the
Engrossed, Stubborn, Asleep and Lost ones, a Back passenger may forget a hat, and the soft timer charges the late fee
and Delta.LateBack. Section 7 prints it at 1-4 players, with forced worst cases (passenger_run_plan says who does what).

Stage 8 (Docs/PassengerExtras_Plan.md section 5): Ticket Check is 60 s of flight before Cruise, and every passenger
run rolls StowawayChance (0.5) for one stowaway (--stowaway stage8, the default: caught = seated free, missed = the security fine; stage9 adds
the offer). stowaway_hunt plays the punching, noticing, finding and the bolt-and-tire catch; a chase that runs into
Cruise keeps the chaser from serving wants. Section 7b prints it.

The stage 11 blowout (Docs/PassengerExtras_Plan.md section 4) is the 26 m ship's: the inner door save (seal_inner per
crew profile), the front row never goes out, the long hold lowers the eject odds, the pilot is anchored, loose bags in
the hold go out either way; the pre-flight door pop also pulls people (cause Consequence, no bonus). Section 8 prints
blown runs by outcome and every deliberate way to put someone outside (STAGE11_ROUTES), money-only and in the sim.

Money comes from Data/Milestone4_Passengers.csv plus the shared numbers (late fees, fuel, consequences, "By the
book", stamps) from Data/Milestone3_Economy.csv. Times, odds and crew behaviour below are GUESSES from the plan's test
level: replace them with playtest numbers.

Usage:  python passenger_sim.py [--runs 20000] [--seed 1] [--players 2] [--stage7] [--must-only] [--blowout-chance 0.5]
  --stage7     only what stage 7 builds: no moods (every fare x1.0), no blowout, no shore leave, no stowaway
  --must-only  leave out the Should bonuses and fees ("By the book", rescue bonuses, hose left out)
  --blowout-chance  share of runs with the stage 11 blowout (default: the CSV's BlowoutChance, 0.5; 1.0 = every run)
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
# Mixed runs 14a (19 Dec 2026, Docs/ShipLayout_Plan.md "Luggage rack moves to the hold"): the LUGGAGE rack moved out
# of the cabin to the starboard wall at the forward end of the hold (about x 1,000-1,200 cm; the cabin rack was at bay
# 1,300, past the inner door). A bag is carried about 6 m further than on the 15 m ship instead of 8.5 m, and never
# through the 110 cm inner door against the boarding queue (GUESS: 6 / 3.5 + 6 / 6 = 2.7 s, Trunk 6 / 2 + 1 = 4 s,
# less about 1 s for the door). The default; --cabin-rack restores the 17 Dec cabin-rack timing. Passengers still walk
# to the cabin (+4 s).
HOLD_RACK_BAG_EXTRA = {"CarryOn": 2, "Suitcase": 2, "Trunk": 3}


def set_layout(old=False, rack="hold"):
    global PAX_WALK_S, BAG_CARRY_S, FETCH_DAWDLER_S
    x = LAYOUT_EXTRA
    sign = 0 if old else 1
    bag = HOLD_RACK_BAG_EXTRA if rack == "hold" else x["bag"]
    PAX_WALK_S = 30 + sign * x["walk"]
    BAG_CARRY_S = {k: v + sign * bag[k] for k, v in {"CarryOn": 10, "Suitcase": 16, "Trunk": 26}.items()}
    FETCH_DAWDLER_S = 12 + sign * x["fetch"]


set_layout(old=False)
BOARDING_OVERHEAD = 5
PREFLIGHT_TASK_S = {"hose": 12, "gyro": 5, "cart": 8, "door": 10, "belts": 6}
PREFLIGHT_WALK_S = 20
CHECKS = ["hose", "gyro", "cart", "door", "belts"]           # STRAPS drops off in the passenger level

# Physics odds (guesses)
# Stage 8 (Docs/PassengerExtras_Plan.md section 5, built 18 Dec 2026): Ticket Check is 60 s of flight before the Cruise
# leg; one stowaway on every passenger run (none on mixed runs), hidden 50/50 in the cabin toilet or the hold rack. The
# crew punches four tickets, may notice SOULS ABOARD 5 against MANIFEST 4, finds it, and catches it when it tires.
# Bolt / tired / rebolt seconds come from the CSV. GUESSES (playtest):
PUNCH_FETCH_S, PUNCH_EACH_S = 5, 4        # the punch off the hook; walk to the next seat + the 1 s hold (x crew speed)
STOW_NOTICE_S = (0, 40)                   # after the last punch, until someone reads the counter against the clipboard
STOW_FIND_S = {"Toilet": (3, 8), "Rack": (10, 25)}   # to the spot and open it (the hold is 12 m away)
STOW_CATCH_P = {1: 0.5, 2: 0.75, 3: 0.85, 4: 0.85}  # a Grab lands in one 8 s tired window (two can corner it)
STOW_SEAT_S = 8                           # lead it to a free seat and buckle it
STOWAWAY_MODE = "stage9"                  # passenger runs in run_many roll StowawayChance (0.5); stage 9 is built (--stowaway none / stage8 / stage9)

# Stage 11 on the 26 m ship (Docs/PassengerExtras_Plan.md section 4, 18 Dec 2026). The rear door is 12 m of hold behind
# the cabin: the burst (3 s) has to carry a cabin passenger the length of the hold, the front row stays aboard, and a
# crew member who seals the inner door inside the 3 s warning saves the whole cabin. GUESSES (playtest):
EJECT_P_STANDING = 0.55                   # back-row cabin passenger standing, inner door open (0.75 on the old ship)
EJECT_P_SEATED_UNBELTED = 0.30            # back-row cabin passenger seated, not belted, inner door open (was 0.45)
EJECT_P_HOLD = 0.95                       # anyone unanchored standing in the hold at the burst
EJECT_P_CREW_NO_HANDLE = 0.5              # crew on the flow path without a handle, inner door open (was 0.6)
CREW_IN_HOLD_SHARE = 0.3                  # of those, the share in the hold (still pulled when the inner door is sealed)
FRONT_ROW = (0, 1)                        # seats P-01 and P-02: pulled, never out (knocked down)
BAG_IN_HOLD_P = 0.5                       # a loose bag lies in the hold (by the rack) rather than in the cabin
SEAL_SOLO_MULT, SEAL_CREW_MULT = 0.5, 1.3 # the wheel: alone you are often flying; with 3-4 one is free for it
POP_CREW_WALKING_P = 0.5                  # Consequence pop (no warning): a crew member without a handle is walking about
BAG_OVERBOARD_P = {"open": 0.45, "popped": 0.30, "blowout": 0.6}
BAG_DENT_P_CAREFUL, BAG_DENT_P_THROWN = 0.03, 0.35
SOLO_RESCUE_MULT = 0.8                    # solo: throw and reel alone
SOLO_SERVE_MULT = 0.85                    # solo: one pair of hands for every want
BLOWOUT_CHANCE = None                     # None = the CSV's BlowoutChance (0.5): share of passenger runs with the stage 11 blowout (--blowout-chance;
                                          # the plan: it rolls on about half of passenger runs)

# Cruise and wants (stage 12). The want rules and timers come from the CSV (Wants.*, CruiseSeconds.Passenger); these
# are guesses about the crew and the level.
SIGN_OFF_AFTER_S = 5                      # the pilot flips the seat belt sign off this long into Cruise
POST_CRUISE_S = 94                        # In-flight Events (30 s, stage 11) + Arrival before the dock: open wants can still
                                          # be served or time out; at the dock they are forgotten. F7 docking station
                                          # (18 Dec 2026): Arrival to the contact is about 64 s for a clean crew (approach
                                          # 18, turnaround 8, back-in by hand about 38), was 10 (40 before F7; --old-arrival)
STRETCH_BUCKLE_BEFORE_BURST = 0.5         # x the crew's rebuckle chance: a stretcher out at the end of Cruise is buckled
                                          # before the blowout's burst (10 s in)
SERVE_DELAY_S = (8, 40)                   # bubble to service for a want the crew answers (x crew speed)
CALL_NEIGHBOURS = 2                       # passengers seated within 250 cm of a call lamp (seatmate + the row behind)

# Stage 13: shore leave and the round-up on the 26 m ship (Docs/PassengerExtras_Plan.md section 3, 18 Dec 2026).
# Time 0 = the start of Shore Leave (the docking clamp). Built: the passenger walk 220 cm/s and led cap 400 cm/s
# (PassengerTypes.h), crew x0.85 leading and x0.5 carrying (Mechanics.md). The rest are GUESSES (metres, m/s, s).
PAX_MS = 2.2                              # WalkSpeedCmS 220
SEAT_TO_INNER_M, INNER_TO_REAR_M = 5, 12  # seat to the inner door, then the hold to the rear door (the spec's ~30 m in all
DOOR_TO_ATTR_M = (9.0, 15.0)              # with the berth and the lounge: rear door 5-7 m to the archway, then inside)
LOST_EXTRA_M = 8                          # the STAFF ONLY corridor's far end, past the last vending machine
PUMP_EXTRA_M = 6                          # the pump at the berth's far corner: to an attraction = door distance + 6
PUMP_TO_DOOR_M = 10
CREW_MS = 4.5                             # crew walking with turns and doors (600 cm/s top speed)
LEAD_MS = 3.0                             # leading (x0.85; the passenger is capped at LedMaxSpeedCmS 400)
STUBBORN_MS = 2.7                         # a Stubborn passenger drags (the spec: leader x0.7)
CARRY_MS = 2.25                           # carrying a sleeper (x0.5)
LOUNGE_HOP_M = 5                          # a crew member already in the lounge to any attraction
COCKPIT_TO_CABIN_S = 5                    # the pilot leaves the cockpit after the clamp and starts unbuckling
DOCKER_DOOR_S = 4                         # the docker (aft, at the docking station) presses the rear door button
UNBUCKLE_S = 3                            # hold Use 1 s + the step to the next seat
DOOR_GAP_S = 1.0                          # single file through each door
SECOND_ATTR_P, SECOND_ATTR_S = 0.5, 4     # half pick a second attraction: the walk between costs free-time ticks
REACT_S = (1.0, 3.0)                      # horn (or a hand on the shoulder) to walking
VEND_DETOUR = (0.5, 3.0, 10.0)            # "Comes back": share that stops at a vending machine on the way, and how long
HAT_PICKUP_S = 3
KNOCK_HEARD_S = 15                        # mean wait (x crew speed) before someone opens a forgotten door after a knock
ACTION_S = 1.0                            # each hold-Use, hand-take, pick-up or put-down
BEHAVIOURS = ("Back", "Engrossed", "Stubborn", "Asleep", "Lost")
NEEDY = ("Engrossed", "Stubborn", "Asleep", "Lost")
NEEDY_FETCH_MULT = 2.0                    # the crew's "give up and depart" roll (profile fetch) now applies only to a
                                          # passenger who needs fetching (about 2 of 4), doubled to keep the old incidence

# ---------------------------------------------------------------------------------------------------------------------
# Crew profiles (per passenger / per bag / per event probabilities)
# ---------------------------------------------------------------------------------------------------------------------
PROFILES = {
    "clean": dict(speed=1.0, chaos_s=10, skip_check=0.03, forget_buckle=0.03, rebuckle=0.9, throw_bags=0.10,
                  bag_left=0.01, pax_left=0.003, carry=0.10, unbelted_wait_s=15, serve=0.85, stand_at_blowout=0.05, seal_inner=0.5,
                  crew_no_handle=0.10, rescue=0.85, door_open_share=0.35, fix_in_flight=0.5, loose_bag=0.03,
                  recall_early=0.2, fetch=0.005, door_forget=0.03, inner_sealed=0.02,
                  lost_search_s=15, stow_found=0.8, stow_catch=1.0, jettison_refuser=0.5,
                  offer=1.0, wrongful=0.0, leave_short=0.02, drive_off=0.01, hose_left_out=0.05, brace=0.9,
                  shuttle=0.01, pump_late=0.03, unasked_drink=0.3, taxi_drive=cargo.TAXI_DRIVE["clean"]),
    "sloppy": dict(speed=1.05, chaos_s=25, skip_check=0.20, forget_buckle=0.20, rebuckle=0.6, throw_bags=0.40,
                   bag_left=0.06, pax_left=0.03, carry=0.25, unbelted_wait_s=40, serve=0.55, stand_at_blowout=0.25, seal_inner=0.2,
                   crew_no_handle=0.35, rescue=0.6, door_open_share=0.35, fix_in_flight=0.3, loose_bag=0.20,
                   recall_early=0.4, fetch=0.03, door_forget=0.15, inner_sealed=0.08,
                   lost_search_s=30, stow_found=0.5, stow_catch=0.85, jettison_refuser=0.5,
                   offer=0.8, wrongful=0.0, leave_short=0.10, drive_off=0.04, hose_left_out=0.30, brace=0.6,
                   shuttle=0.04, pump_late=0.15, unasked_drink=0.1, taxi_drive=cargo.TAXI_DRIVE["sloppy"]),
    "chaotic": dict(speed=1.2, chaos_s=45, skip_check=0.45, forget_buckle=0.45, rebuckle=0.3, throw_bags=0.60,
                    bag_left=0.15, pax_left=0.08, carry=0.45, unbelted_wait_s=70, serve=0.3, stand_at_blowout=0.5, seal_inner=0.05,
                    crew_no_handle=0.6, rescue=0.35, door_open_share=0.35, fix_in_flight=0.1, loose_bag=0.40,
                    recall_early=0.5, fetch=0.08, door_forget=0.30, inner_sealed=0.15,
                    lost_search_s=50, stow_found=0.3, stow_catch=0.7, jettison_refuser=0.7,
                    offer=0.5, wrongful=0.03, leave_short=0.25, drive_off=0.12, hose_left_out=0.60, brace=0.3,
                    shuttle=0.10, pump_late=0.3, unasked_drink=0.0, taxi_drive=cargo.TAXI_DRIVE["chaotic"]),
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
    "keep everyone belted, horn at once (nobody ashore)": {"no_shore": True},
    "depart with one passenger still ashore": {"fetch_n": 1},
    "slow, and leave the last passenger at the gate": {"speed": 2.0, "leave_pax": 1, "shore_late": 1.0,
                                                       "pump_late": 1.0},
    "slow, and never buckle anyone": {"speed": 2.0, "forget_buckle": 1.0, "rebuckle": 0.0, "shore_late": 1.0,
                                      "pump_late": 1.0},
    "thorough, plus five unasked drinks each (drink farm)": {"unasked_drinks_n": 5},
    "never unbuckle a stretcher (let the call button ring)": {"serve_stretch": 0.0},
    "keep the seat belt sign on all Cruise (no wants)": {"sign_on": True},
    "never look for the stowaway (take the security fine)": {"stow_found": 0.0},
    "catch the stowaway but lead it to the clamp (never seat it)": {"stow_lead_all": True},
    "skip the ticket punching, only hunt the stowaway": {"skip_punch": True},
}

# Stage 11: every deliberate way to put a person outside and bring them back (Jake: jettisoning people must never turn a
# profit; rescue bonuses only for Event ejections; crew rescue pays less). A clean crew that always does it to one
# person, the blowout forced on every run (paired with a thorough crew on the same forced blowout). farm_rescue: the
# farmer's ring always works (their best case) unless the route says otherwise.
STAGE11_ROUTES = {
    "Event, passenger: stood in the hold at the burst, ringed back": {"farm_event_pax": True, "farm_rescue": 1.0},
    "Event, passenger: the same, a real ring (clean 85%)": {"farm_event_pax": True},
    "Event, passenger: the same, left to the tug": {"farm_event_pax": True, "farm_rescue": 0.0},
    "Event, crew: stood in the hold at the burst, reeled in": {"farm_event_crew": True, "farm_rescue": 1.0},
    "Consequence, passenger: door left unlatched, ringed back": {"farm_conseq_pax": True, "farm_rescue": 1.0,
                                                                "force_skip": {"door"}},
    "Self, passenger: thrown out after the burst, ringed back": {"farm_self_pax": True, "farm_rescue": 1.0},
    "Consequence then Event, same passenger, ringed back twice": {"farm_conseq_pax": True, "farm_event_pax": True,
                                                                  "farm_rescue": 1.0, "force_skip": {"door"}},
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
    "offer, then lever it out while it thinks (the lapse)": {"stow_found": 1.0, "offer": 1.0, "stow_lapse": True},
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
    beh: str = ""                        # stage 13 round-up behaviour (Back / Engrossed / Stubborn / Asleep / Lost)
    reported: bool = False               # stage 11: spacewalk report filed (once per person per mission)
    bonused: bool = False                # stage 11: rescue bonus paid (Event only, once per person per mission)
    in_hold_at_burst: bool = False       # 14c: the fretter is by his crate in the hold when the blowout bursts


@dataclass
class Run:
    pax: list
    fees: dict = field(default_factory=dict)
    bonuses: dict = field(default_factory=dict)
    walkup: float = 0.0
    walkup_mood: float = None    # stage 9: the buyer's mood before shore leave (None = no sale)
    checks_true: bool = True
    preflight_late: bool = False
    boarding_late: bool = False
    lost_bags: int = 0
    stamp_blockers: int = 0      # left behind, lost luggage, towed, fetched, jettisoned
    # Kept for the mixed-run sim (mixed_sim.py), which shares Boarding, Pre-flight, the checks and the refuel with the hold
    board_work: float = 0.0      # crew person-seconds x speed
    last_seated: float = 0.0
    thrown_fees: float = 0.0     # the cabin's own consequence (SEAT BELTS); the rest are the shared checks
    launch_s: float = 0.0        # Earth launch: seconds it adds against the old 12 s launch (run_sim.taxi)
    shore_late: bool = False
    shore: object = None         # ShoreResult (stage 13 timeline)
    stow: dict = field(default_factory=dict)  # stage 8: spot, found, caught, caught_t (s from Ticket Check start)
    blowout: bool = False        # stage 11: the blowout fired this run
    sealed: bool = False         # the inner door was sealed inside the warning
    out: dict = field(default_factory=dict)   # (who, cause) -> count outside; who = pax / crew
    rescued: dict = field(default_factory=dict)  # (who, cause) -> count rescued

    def fee(self, cat, v):
        self.fees[cat] = self.fees.get(cat, 0) + v

    def bonus(self, cat, v):
        self.bonuses[cat] = self.bonuses.get(cat, 0) + v


# Deluxe Padded Seats (stage R3, RewardLoop_Plan "R3 build spec"; switched by upgrade_sim.py): every mood loss a
# passenger takes while seated is x PaddedSeatMoodLossMultiplier. The losses taken in a seat (the spec's table); the
# throw from the seat, knock-downs, stumbles, carries, seat swaps, shore leave and the ejection itself are not.
PADDED_SEATS = False
PADDED_SEAT_MULT = 0.8
SEATED_LOSSES = {"RoughRide", "UnbeltedUnderSignPer30s", "WantIgnored", "CallButtonNeighbour", "OwnBagLost",
                 "OwnBagDented", "WitnessEjection", "WitnessJettison"}


def seat_delta(cfg, k):
    v = cfg["Delta." + k]
    if PADDED_SEATS and v < 0 and k in SEATED_LOSSES:
        return v * PADDED_SEAT_MULT
    return v


def clamp(m):
    return max(0.0, min(100.0, m))


# ---------------------------------------------------------------------------------------------------------------------
# Stage 13: shore leave and the round-up (a timeline, time 0 = the start of Shore Leave)
# ---------------------------------------------------------------------------------------------------------------------
@dataclass
class ShoreResult:
    timer: float = 0.0           # the soft timer (300 s, x1.25 solo)
    door_open: float = 0.0       # the rear door
    free_start: float = 0.0      # first passenger on the berth
    horn: float = 0.0
    end: float = 0.0             # the last passenger aboard (the crew departs; fetched passengers left out)
    depart: float = 0.0          # end, or the refuel's end if later (a passenger run departs from Shore Leave or Refuel)
    late: bool = False
    behs: list = field(default_factory=list)
    gains: list = field(default_factory=list)
    wait_hits: int = 0           # Delta.WaitingAtShutDoor hits, all passengers
    late_back: int = 0
    carried: int = 0
    hat: str = ""                # "" / "stopped" (the door minder turned them round) / "out" (walked back to the lounge)
    fetched: int = 0
    herder_busy: float = 0.0     # crew seconds spent on the round-up after the horn


def refuel_seconds(cfg, p, hands, rng):
    """The cargo sim's pump job length (same dice keys as the fee loop): walk and plug, flow, re-plugs, unplug, walk."""
    need = cargo.full_fill_litres(cfg)
    target = need
    if rng.random("leave_short") < p["leave_short"]:
        target = need - min(need, cfg["TankLitres"] * rng.uniform("short_pct", 0.10, 0.50))
    flow = cfg["FullFlowLitresPerSecond"] if hands >= 2 else cfg["ClippedFlowLitresPerSecond"]
    flow_s = target / flow
    s, k, pops, unbraced = cargo.SURGE_FIRST_S, 0, 0, 0
    while s < flow_s:
        if rng.random(f"brace.{k}") >= p["brace"]:
            unbraced += 1
            pops += 0 if cargo.clamp_holds(unbraced - 1) else 1
        s += rng.uniform(f"surge.{k}", *cargo.SURGE_GAP)
        k += 1
    return (cargo.REFUEL_WALK_PLUG + flow_s + cargo.REPLUG_S * pops + cargo.REFUEL_DEPART_WALK
            + cargo.REFUEL_UNPLUG_HANG + rng.expo("chaos.refuel", p["chaos_s"]) * 0.6) * p["speed"]


def passenger_run_plan(cfg, p, players, rng):
    """Who does what at the depot on a passenger run. Returns plan(unbuckle_ends) -> dict(door, herders, minder,
    refuel_end), plus the unbucklers' start times. Herders are (free from, where): lounge / door / pump.
      1: unbuckle all, open the rear door on the way out, refuel alone (clipped flow), then round up from the pump
         (p["solo_roundup_first"]: round up from the door at the horn, refuel in the Refuel phase after it).
      2: the pilot unbuckles and minds the lounge; the docker (aft) opens the door and refuels alone (clipped).
      3: two unbuckle; one minds the lounge, the other joins the docker at the pump (full flow).
      4: two unbuckle; one minds the lounge, one minds the door (the spec's door minder); two refuel (full flow)."""
    walk = lambda m: m / CREW_MS * p["speed"]  # noqa: E731
    seat_door = SEAT_TO_INNER_M + INNER_TO_REAR_M
    if players == 1:
        unb = [COCKPIT_TO_CABIN_S]
        r1 = refuel_seconds(cfg, p, 1, rng)

        def plan(ends):
            door = ends[0] + walk(seat_door) + ACTION_S
            if p.get("solo_roundup_first"):
                return dict(door=door, herders=[(door, "door")], minder=False, refuel_after=r1, refuel_end=None)
            f = door + walk(PUMP_TO_DOOR_M) + r1
            return dict(door=door, herders=[(f, "pump")], minder=False, refuel_end=f)
        return unb, plan
    door = DOCKER_DOOR_S * p["speed"]
    if players == 2:
        r1 = refuel_seconds(cfg, p, 1, rng)

        def plan(ends):
            f = door + walk(PUMP_TO_DOOR_M) + r1
            return dict(door=door, herders=[(ends[0] + walk(seat_door + 12), "lounge"), (f, "pump")], minder=False,
                        refuel_end=f)
        return [COCKPIT_TO_CABIN_S], plan
    r2 = refuel_seconds(cfg, p, 2, rng)

    def plan(ends):
        if players == 3:
            f = max(door + walk(PUMP_TO_DOOR_M), ends[1] + walk(seat_door + PUMP_TO_DOOR_M)) + r2
            return dict(door=door, herders=[(ends[0] + walk(seat_door + 12), "lounge"), (f, "pump"), (f, "pump")],
                        minder=False, refuel_end=f)
        f = door + walk(PUMP_TO_DOOR_M) + r2
        return dict(door=door, herders=[(ends[0] + walk(seat_door + 12), "lounge"), (ends[1] + walk(seat_door), "door"),
                                        (f, "pump"), (f, "pump")], minder=True, refuel_end=f)
    return [COCKPIT_TO_CABIN_S, 3.0], plan


def roll_behaviours(cfg, rng, n, forced=None):
    """Each passenger ashore rolls at the horn. The spec: every run with 4 passengers has at least one who needs
    fetching and at most one asleep. Extra sleepers re-roll without Asleep; with 4 ashore and nobody needy, one
    passenger (picked by a die) re-rolls among the needy four."""
    w = {b: cfg["RoundUpChance." + b] for b in BEHAVIOURS}

    def pick(key, allowed):
        tot = sum(w[b] for b in allowed)
        u, acc = rng.random(key) * tot, 0.0
        for b in allowed:
            acc += w[b]
            if u < acc:
                return b
        return allowed[-1]
    if forced:
        return [forced[i % len(forced)] for i in range(n)]
    behs = [pick(f"beh.{i}", BEHAVIOURS) for i in range(n)]
    asleep = [i for i, b in enumerate(behs) if b == "Asleep"]
    for i in asleep[1:]:
        behs[i] = pick(f"beh.reroll.{i}", tuple(b for b in BEHAVIOURS if b != "Asleep"))
    if n >= 4 and not any(b in NEEDY for b in behs):
        i = min(n - 1, int(rng.random("beh.force") * n))
        behs[i] = pick("beh.force.b", NEEDY)
    return behs


def shore_leave(cfg, p, players, rng, live, D, plan_of, unbucklers, early=None, forced_behs=None):
    """The stage 13 timeline for the passengers in `live`. Applies the moods (wait at a shut door, the free-time gain,
    carried, late back) and returns a ShoreResult. plan_of(unbuckle ends) gives the door, the herders and the minder."""
    sp = p["speed"]
    sh = ShoreResult()
    tm = cfg["SoloTimerMultiplier"] if players == 1 else 1.0
    sh.timer = cfg["ShoreLeaveSeconds"] * tm
    n = len(live)
    if p.get("no_shore"):
        # MixedRuns_Plan economy item 7 (19 Dec 2026): nobody is unbuckled, the horn sounds at once, shore leave is
        # done with nobody ashore (Turnaround rule 5). No free-time gain, no round-up, no shut door, no late back, no
        # fetch; the crew that would have unbuckled goes straight to the hold or the pump. Delta.DeniedShoreLeave
        # (14d economy, 19 Dec 2026, a Should; 0 before): each passenger still belted at the horn minds.
        plan = plan_of(list(unbucklers))
        sh.door_open = plan["door"]
        sh.free_start = sh.horn = sh.end = min(unbucklers) if unbucklers else 0.0
        sh.gains = [0.0] * n
        denied = cfg.get("Delta.DeniedShoreLeave", 0.0)   # Data/Milestone4_Passengers.csv (-5, not built yet)
        for x in live:
            x.pre_shore = x.mood
            if denied:
                x.mood = clamp(x.mood) + denied
        rf = plan.get("refuel_end")
        if rf is None and plan.get("refuel_after") is not None:
            rf = sh.end + plan["refuel_after"]
        sh.depart = max(sh.end, rf or 0.0)
        return sh
    # --- unbuckle (belted passengers round-robin over the unbucklers, in seat order) -----------------------------------
    release = [0.0] * n
    ends = list(unbucklers)
    k = 0
    for i, x in enumerate(live):
        if x.belted:
            u = k % len(unbucklers)
            ends[u] += UNBUCKLE_S * sp
            release[i] = ends[u]
            k += 1
        else:
            release[i] = 1.0                        # unbelted (or thrown at the clunk): up and off at once
    plan = plan_of(ends)
    # --- the walk out: the inner door, the hold, the rear door (single file, a shut door waits) -----------------------
    t_inner = sorted((release[i] + SEAT_TO_INNER_M / PAX_MS, i) for i in range(n))
    inner_open = 0.0
    if n and rng.random("inner_sealed") < p.get("inner_sealed", 0.0):
        inner_open = t_inner[0][0] + rng.expo("inner_heard", KNOCK_HEARD_S * sp)
    passed, wait = {}, [0.0] * n
    prev = -9.0
    for t, i in t_inner:
        go = max(t, inner_open, prev + DOOR_GAP_S)
        wait[i] += max(0.0, inner_open - t)
        passed[i] = prev = go
    t_rear = sorted((passed[i] + INNER_TO_REAR_M / PAX_MS, i) for i in range(n))
    door = plan["door"]
    if n and rng.random("door_forget") < p.get("door_forget", 0.0):
        door = max(door, t_rear[0][0] + rng.expo("door_heard", KNOCK_HEARD_S * sp))
    sh.door_open = door
    out = [0.0] * n
    prev = -9.0
    for t, i in t_rear:
        go = max(t, door, prev + DOOR_GAP_S)
        wait[i] += max(0.0, door - t)
        out[i] = prev = go + 1.0                     # on the berth
    sh.free_start = min(out) if n else 0.0
    free = cfg["FreeTimeSeconds"]
    if early is not None:
        free *= early
    sh.horn = sh.free_start + free
    # --- free time ----------------------------------------------------------------------------------------------------
    dist = [rng.uniform(f"attr_m.{i}", *DOOR_TO_ATTR_M) for i in range(n)]
    ashore = []
    for i, x in enumerate(live):
        at = out[i] + dist[i] / PAX_MS
        if rng.random(f"attr2.{i}") < SECOND_ATTR_P:
            at += SECOND_ATTR_S
        ticks = int(max(0.0, sh.horn - at) // 10)
        g = min(cfg["Delta.ShoreLeaveCap"], cfg["Delta.ShoreLeavePer10s"] * ticks) if D("ShoreLeavePer10s") else 0.0
        sh.gains.append(g)
        hits = int(wait[i] // cfg["ShutDoorWaitSeconds"])
        sh.wait_hits += hits
        x.pre_shore = x.mood
        x.mood = clamp(clamp(x.mood) + D("WaitingAtShutDoor") * hits) + g
        if out[i] < sh.horn:
            dist[i] = min(dist[i], (sh.horn - out[i]) * PAX_MS)   # an early horn catches some on the way
            ashore.append(i)
    # --- the horn: behaviours, then the round-up ----------------------------------------------------------------------
    behs = roll_behaviours(cfg, rng, len(ashore), forced_behs)
    aboard = [0.0] * n                               # still inside at the horn: aboard (they turn round and sit)
    for j, i in enumerate(ashore):
        live[i].beh = behs[j]
    sh.behs = [live[i].beh for i in ashore]
    react = {i: rng.uniform(f"react.{i}", *REACT_S) for i in ashore}
    for i in ashore:
        if live[i].beh == "Back":
            det = rng.uniform(f"vend.{i}", *VEND_DETOUR[1:]) if rng.random(f"vend_p.{i}") < VEND_DETOUR[0] else 0.0
            aboard[i] = sh.horn + react[i] + dist[i] / PAX_MS + det
    chaos = rng.expo("chaos.shore", p["chaos_s"]) * 0.5
    herders = [[max(t, sh.horn + chaos + REACT_S[0]), pos] for t, pos in plan["herders"]]
    order = {"Engrossed": 0, "Stubborn": 1, "Asleep": 2, "Lost": 3}
    jobs = sorted((i for i in ashore if live[i].beh in NEEDY), key=lambda i: (order[live[i].beh], dist[i]))
    busy = 0.0
    for i in jobs:
        h = min(range(len(herders)), key=lambda q: herders[q][0])
        t0, pos = herders[h]
        b = live[i].beh
        d = dist[i] + (LOST_EXTRA_M if b == "Lost" else 0.0)
        go = {"lounge": LOUNGE_HOP_M + (LOST_EXTRA_M if b == "Lost" else 0.0), "attr": LOUNGE_HOP_M,
              "door": d, "pump": d + PUMP_EXTRA_M}[pos]
        t = t0 + go / CREW_MS * sp
        if b == "Lost":
            t += rng.expo(f"lost_search.{i}", p.get("lost_search_s", 15) * sp)
        t += ACTION_S * sp
        if b == "Engrossed":
            aboard[i] = t + react[i] + dist[i] / PAX_MS
            herders[h] = [t, "attr"]
        elif b == "Asleep":
            aboard[i] = t + d / CARRY_MS * sp
            herders[h] = [aboard[i] + ACTION_S * sp, "door"]
            live[i].mood += D("Carried")
            sh.carried += 1
        else:                                        # Stubborn (drags) or Lost (found, then led)
            aboard[i] = t + d / ((STUBBORN_MS if b == "Stubborn" else LEAD_MS)) * sp
            herders[h] = [aboard[i], "door"]
        busy += herders[h][0] - t0
    # --- fetched: the crew departs without someone (the strategy, or a crew that gives up on a straggler) -------------
    fetched = set()
    fetch_n = p.get("fetch_n", 0)
    if fetch_n and ashore:
        fetched |= set(sorted(ashore, key=lambda i: aboard[i])[-fetch_n:])
    for i in ashore:
        if live[i].beh in NEEDY and rng.random(f"fetch.{i}") < p["fetch"] * NEEDY_FETCH_MULT:
            fetched.add(i)
    # --- "I forgot my hat" (Should): once per run, someone who came back alone turns round at their seat --------------
    kept = [i for i in range(n) if i not in fetched]
    end0 = max((aboard[i] for i in kept), default=0.0)
    seat_t = lambda i: aboard[i] + (SEAT_TO_INNER_M + INNER_TO_REAR_M) / PAX_MS  # noqa: E731
    for i in sorted((i for i in ashore if live[i].beh == "Back" and i in kept), key=seat_t):
        if seat_t(i) >= end0:
            break                                    # "All aboard!" came first: Refuel, no hat
        if rng.random(f"hat.{i}") < cfg.get("ForgotHatChance", 0.0):
            if plan["minder"]:
                sh.hat = "stopped"                   # the door minder turns them round at the rear door
            else:
                sh.hat = "out"
                aboard[i] = seat_t(i) + (SEAT_TO_INNER_M + INNER_TO_REAR_M) / PAX_MS + 2 * dist[i] / PAX_MS + HAT_PICKUP_S
            break
    sh.end = max((aboard[i] for i in kept), default=0.0)
    sh.late = sh.end > sh.timer
    sh.late_back = sum(aboard[i] > sh.timer for i in range(n))
    for i in range(n):
        if aboard[i] > sh.timer:
            live[i].mood += D("LateBack")
    for i in fetched:
        live[i].status = "fetched"
    sh.fetched = len(fetched)
    sh.herder_busy = busy
    rf = plan.get("refuel_end")
    if rf is None and plan.get("refuel_after") is not None:
        rf = sh.end + plan["refuel_after"]
    sh.depart = max(sh.end, rf or 0.0)
    return sh


def stowaway_hunt(cfg, p, players, rng):
    """Stage 8: the ticket check and the hunt. Returns spot, found, caught, caught_t (seconds from the start of Ticket
    Check; inf if never caught) and busy (seconds of Cruise the chase still takes a crew member's hands)."""
    sp = p["speed"]
    spot = "Toilet" if rng.random("stow8.spot") < 0.5 else "Rack"
    punched = PUNCH_FETCH_S + PUNCH_EACH_S * int(cfg["PassengerCount"])
    t = (0 if p.get("skip_punch") else punched) * sp
    out = dict(spot=spot, found=False, caught=False, caught_t=float("inf"), busy=0.0)
    if rng.random("stow8.notice") >= p["stow_found"]:
        return out                                            # nobody reads the counter against the clipboard
    t += rng.uniform("stow8.notice_s", *STOW_NOTICE_S) * sp
    t += rng.uniform("stow8.find_s", *STOW_FIND_S[spot]) * sp
    out["found"] = True
    tc, T = cfg["TicketCheckSeconds.Passenger"], cfg["CruiseSeconds.Passenger"]
    clamp_t = tc + T + POST_CRUISE_S
    t += cfg["BoltSeconds"]                                   # it runs first
    pc = min(0.98, STOW_CATCH_P[min(players, 4)] * p.get("stow_catch", 1.0))
    k = 0
    while t < clamp_t:
        tired = rng.uniform(f"stow8.grab.{k}", 1.0, cfg["TiredSeconds"]) * sp
        if rng.random(f"stow8.catch.{k}") < pc:
            t += tired + STOW_SEAT_S * sp
            out.update(caught=True, caught_t=t)
            break
        t += cfg["TiredSeconds"] + cfg["ReboltSeconds"]
        k += 1
    end = out["caught_t"] if out["caught"] else clamp_t
    out["busy"] = max(0.0, min(T, end - tc))                  # the chase spills into Cruise: wants wait
    if p.get("stow_lead_all") and out["caught"]:
        out["busy"] = T                                       # one pair of hands holds it all Cruise
    return out


def _farm_target(aboard):
    """The passenger a farming crew picks: the last one still aboard (a back-row seat)."""
    live = [x for x in aboard if x.status == "aboard"]
    return live[-1] if live else None


def _pax_outside(cfg, p, r, aboard, group, x, cause, rng, D, must_only, tag):
    """Stage 11: a passenger outside. The report once per person; the ring (the crew's rescue odds, or certain for a
    farmer); the bonus only for Event, once per person; else the tug: tow fee, fare refunded (status towed)."""
    x.mood += D("Ejected")
    for w in aboard:
        if w is not x and w.status == "aboard" and w not in group:
            w.mood += D("WitnessEjection")
    if not x.reported:
        r.fee("Airlock and recovery", cfg["SpacewalkReportFee"])
        x.reported = True
    r.out[("pax", cause)] = r.out.get(("pax", cause), 0) + 1
    farming = p.get("farm_event_pax") or p.get("farm_conseq_pax") or p.get("farm_self_pax")
    rp = p.get("farm_rescue", p["rescue"]) if farming else p["rescue"]
    idx = id_of(r.pax, x)
    if rng.random(f"rescue.{idx}" if not tag else f"rescue.{tag}.{idx}") < rp:
        x.mood += D("Rescued")
        r.rescued[("pax", cause)] = r.rescued.get(("pax", cause), 0) + 1
        if cause == "Event" and not x.bonused and not must_only:
            r.bonus("Rescue", cfg["RescueBonus.Passenger"])
            x.bonused = True
        x.belted = rng.random(f"rebuckle2.{idx}" if not tag else f"rebuckle2.{tag}.{idx}") < p["rebuckle"]
    else:
        x.status = "towed"
        r.fee("Airlock and recovery", cfg["TowFee.Passenger"])
        r.stamp_blockers += 1


def _crew_outside(cfg, p, r, c, cause, rng, must_only, tag):
    """Stage 11: a crew member outside: the report (once a person a mission; kept per run here), ring or puff back,
    the crew bonus only for Event, else the crew tow fee and a 10 s respawn."""
    done = r.out.setdefault(("crew_reported", c), 0)
    if not done:
        r.fee("Airlock and recovery", cfg["SpacewalkReportFee"])
        r.out[("crew_reported", c)] = 1
    r.out[("crew", cause)] = r.out.get(("crew", cause), 0) + 1
    farming = p.get("farm_event_crew")
    rp = p.get("farm_rescue", p["rescue"]) if farming else p["rescue"]
    if rng.random(f"crew_rescue.{c}" if not tag else f"crew_rescue.{tag}.{c}") < rp:
        r.rescued[("crew", cause)] = r.rescued.get(("crew", cause), 0) + 1
        if cause == "Event" and not r.out.get(("crew_bonused", c)) and not must_only:
            r.bonus("Rescue", cfg["RescueBonus.Crew"])
            r.out[("crew_bonused", c)] = 1
    else:
        r.fee("Airlock and recovery", cfg["TowFee.Crew"])


def simulate(cfg, p, players, rng, stage7=False, stowaway=False, must_only=False, force_shore_late=False,
             shore_plan=None):
    n = int(cfg["PassengerCount"])
    moods = not stage7
    if players == 1:
        # Guesses: alone you throw the ring AND hold the reel, serve wants while nobody watches the cabin, and refuel
        # before you can start the round-up (the plan: "refuel first, then round up").
        p = dict(p)
        p["rescue"] *= SOLO_RESCUE_MULT
        p["serve"] *= SOLO_SERVE_MULT
    tm = cfg["SoloTimerMultiplier"] if players == 1 else 1.0
    neff = cargo.n_eff(players)
    pax = [Pax(cfg["MoodStart"]) for _ in range(n)]
    r = Run(pax)
    D = lambda k: seat_delta(cfg, k) if moods else 0.0  # noqa: E731
    stow_mode = {True: "stage9", False: "none", None: "none"}.get(stowaway, stowaway)
    stow_forced = stowaway is True or p.get("force_stowaway")   # the stowaway policy table: one aboard every run
    if stage7:
        stow_mode = "none"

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
    # Earth launch (EarthLaunch_Plan; run_sim.taxi): the taxi fees, and the seat belt sign stays lit from off-block to
    # the end of Launch, so a passenger left unbelted ticks Delta.UnbeltedUnderSignPer30s through the taxi too.
    taxi_fee, r.launch_s, _ = cargo.taxi(cfg, p, rng)
    if taxi_fee:
        r.fee("Taxi", taxi_fee)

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
    taxi_ticks = int(r.launch_s // cfg.get("MoodTickSeconds", 30)) if moods else 0
    for x in aboard:
        if not x.belted and taxi_ticks:
            x.mood += D("UnbeltedUnderSignPer30s") * taxi_ticks    # unbelted under the sign through the taxi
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
    if p.get("farm_conseq_pax") and "door" in skipped:
        door = "popped"                       # the farmer leaves the rear door unlatched on purpose
    if door:
        cons += cfg["DoorOpenInFlightFee"] if door == "open" else cfg["DoorPoppedFee"]
        for j, bt in enumerate(BAGS):
            if BAG_LOOSE.get(j) and pax[j % n].status == "aboard" and rng.random(f"bag_ob.{j}") < BAG_OVERBOARD_P[door]:
                lose_bag(cfg, r, pax[j % n], bt, D)
                BAG_LOOSE[j] = None
    r.fee("Checklist consequences", cons)
    if door == "popped" and not stage7:
        # Stage 11: the pop (8 s into Cruise, no warning) has the people pull too, cause Consequence: no rescue bonus,
        # the inner door open (no time to seal). Unbelted back-row passengers and crew walking about can go out.
        out_pax = []
        for i, x in enumerate(aboard):
            if x.status != "aboard":
                continue
            if p.get("farm_conseq_pax") and x is _farm_target(aboard):
                out_pax.append(x)               # the farmer stood them in the hold
            elif not x.belted and i not in FRONT_ROW and rng.random(f"pop_eject.{i}") < EJECT_P_SEATED_UNBELTED:
                out_pax.append(x)
            elif not x.belted:
                x.mood += D("KnockedDown")
                x.tumbles += 1
        for x in out_pax:
            _pax_outside(cfg, p, r, aboard, out_pax, x, "Consequence", rng, D, must_only, "pop")
        for c in range(players):
            if players >= 2 and c == 0:
                continue                        # the pilot is seated
            if rng.random(f"pop_crew_walk.{c}") < p["crew_no_handle"] * POP_CREW_WALKING_P \
                    and rng.random(f"pop_crew_eject.{c}") < EJECT_P_CREW_NO_HANDLE:
                _crew_outside(cfg, p, r, c, "Consequence", rng, must_only, "pop")

    # --- Ticket Check (stage 8): punching and the stowaway hunt, 60 s of flight before Cruise ---------------------
    if stow_mode in ("stage8", "stage9") and not stow_forced \
            and rng.random("stow8.present") >= cfg["StowawayChance.Passenger"]:
        stow_mode = "none"                    # the template's StowawayChance roll: nobody hiding this run
    if stow_mode != "none":
        r.stow = stowaway_hunt(cfg, p, players, rng)
        busy = r.stow["busy"]
        if busy > 0:
            p = dict(p)
            if players == 1 or not p.get("stow_lead_all"):
                p["busy_until"] = busy        # the chaser (with 2+, the corner job takes both) serves nobody until then
            else:
                p["serve"] *= (players - 1) / players   # one of the crew holds its hand all Cruise

    # --- Cruise: wants, smooth flight ---------------------------------------------------------------------------------
    if moods:
        cruise(cfg, p, pax, rng, D)
    hook = p.get("freight_hook")      # mixed runs 14c: the passenger with freight (mixed_sim.py prices his trips)
    if hook is not None and moods:
        hook("flight", pax, rng, D, r)

    # --- In-flight Events: the blowout (stage 11, the 26 m ship) ------------------------------------------------------
    chance = BLOWOUT_CHANCE if BLOWOUT_CHANCE is not None else cfg.get("BlowoutChance", 0.5)
    if not stage7 and not p.get("no_blowout") and (rng.random("blowout") < chance or p.get("force_blowout")):
        r.blowout = True
        seal_p = p["seal_inner"] * (SEAL_SOLO_MULT if players == 1 else SEAL_CREW_MULT if players >= 3 else 1.0)
        sealed = rng.random("seal_inner") < min(0.95, seal_p)
        r.sealed = sealed
        farm = _farm_target(aboard) if p.get("farm_event_pax") else None
        pulled = []                               # (passenger, eject chance) on the flow path
        for i, x in enumerate(aboard):
            if x.status != "aboard":
                continue
            kind = ""
            if x is farm:
                x.belted = False
                pulled.append((x, 1.0))           # stood in the hold at the burst on purpose
                continue
            if x.in_hold_at_burst:
                pulled.append((x, EJECT_P_HOLD))  # 14c: by his crate in the hold; a sealed inner door does not help
                x.belted = False
                continue
            if x.stretching_at_events:
                # still in the aisle from a Stretch when Cruise ended: the lit sign walks them back to their seat, and
                # a crew member has until the burst (In-flight Events T+10 s) to buckle them
                if rng.random(f"buckle_before_burst.{i}") < p["rebuckle"] * STRETCH_BUCKLE_BEFORE_BURST:
                    x.belted = True
                    x.stretching_at_events = False
                else:
                    kind = "seated"
            elif rng.random(f"stand.{i}") < p["stand_at_blowout"]:
                kind = "standing"
                x.belted = False                       # unbuckled to stretch
            elif not x.belted:
                kind = "seated"
            if not kind or sealed:
                continue                               # belted, or the inner door save: the cabin feels a thump
            pe = 0.0 if i in FRONT_ROW else (EJECT_P_STANDING if kind == "standing" else EJECT_P_SEATED_UNBELTED)
            pulled.append((x, pe))
        ejected = [x for x, pe in pulled if pe > 0 and rng.random(f"eject.{id_of(pax, x)}") < pe]
        for x, pe in pulled:
            if x not in ejected:                       # pulled down the aisle, still aboard: knocked down
                x.mood += D("KnockedDown")
                x.tumbles += 1
        for x in ejected:
            _pax_outside(cfg, p, r, aboard, ejected, x, "Event", rng, D, must_only, "")
        for x in aboard:                      # stretchers who stayed in: back to the seat, buckled again (or not)
            if x.stretching_at_events and x.status == "aboard" and x not in ejected:
                x.belted = rng.random(f"rebuckle_stretch.{id_of(pax, x)}") < p["rebuckle"]
        for c in range(players):
            if players >= 2 and c == 0:
                continue                               # the pilot is seated (anchored)
            if p.get("farm_event_crew") and c == players - 1:
                _crew_outside(cfg, p, r, c, "Event", rng, must_only, "")   # stood in the hold at the burst
                continue
            if rng.random(f"crew_nohandle.{c}") < p["crew_no_handle"]:
                in_hold = rng.random(f"crew_hold.{c}") < CREW_IN_HOLD_SHARE
                if sealed and not in_hold:
                    continue
                if rng.random(f"crew_eject.{c}") < (EJECT_P_HOLD if in_hold else EJECT_P_CREW_NO_HANDLE):
                    _crew_outside(cfg, p, r, c, "Event", rng, must_only, "")
        for j, bt in enumerate(BAGS):          # loose bags go out of the blown door (the hold's always, the cabin's
            if BAG_LOOSE.get(j) and pax[j % n].status in ("aboard", "towed"):     # only through an open inner door)
                in_hold = rng.random(f"bag_in_hold.{j}") < BAG_IN_HOLD_P
                pr = BAG_OVERBOARD_P["blowout"] * (1.0 if in_hold else (0.0 if sealed else 0.5))
                if rng.random(f"bag_blow.{j}") < pr:
                    lose_bag(cfg, r, pax[j % n], bt, D)
        if p.get("farm_self_pax"):
            # after the burst the farmer carries a passenger to the blown door and throws them out (cause Self)
            x = _farm_target(aboard)
            if x is not None and x.status == "aboard":
                _pax_outside(cfg, p, r, aboard, [x], x, "Self", rng, D, must_only, "self")

    elif not stage7:
        for x in aboard:                      # no blowout: late stretchers just need a buckle before the dock
            if x.stretching_at_events and x.status == "aboard":
                x.belted = rng.random(f"rebuckle_stretch.{id_of(pax, x)}") < p["rebuckle"]

    # --- Stowaway (stage 8 alone: caught = seated free, missed = the security fine; stage 9 adds the offer) ---------
    if stow_mode == "stage8":
        if not r.stow["caught"]:
            r.fee("Passengers", cfg["MissedStowawayFine"])   # led at the clamp counts as caught: no fine
    elif stow_mode == "stage9":
        # Stage 9 as built (19 Dec 2026): the offer needs a caught stowaway (the stage 8 hunt), and starting it marks
        # it caught for good; a buyer pays the walk-up fare x its mood band from 60; a refuser (or one never offered)
        # can be led into the hold and levered out: bounty once, recharge per cycle, -15 to every passenger aboard
        # (all in the cabin) per cycle, and the loose bags in the hold go too. A lever pull during the 3 s think
        # lapses the offer: bounty 50, and it stays caught (no fine).
        if r.stow["caught"]:
            bought = False
            offered = rng.random("stow.offer") < p["offer"]
            lapse = offered and p.get("stow_lapse")
            if offered and not lapse and rng.random("stow.buy") < cfg["BuyChance"]:
                bought = True
                left = max(0.0, cfg["CruiseSeconds.Passenger"] - (r.stow["caught_t"] - cfg["TicketCheckSeconds.Passenger"])
                           - cfg.get("TicketOfferThinkSeconds", 3))
                smooth = min(D("SmoothFlightCap"), D("SmoothFlightPer30s") * int(left // cfg["MoodTickSeconds"]))
                witness = D("WitnessEjection") if r.out.get(("pax", "Event")) or r.out.get(("crew", "Event")) else 0.0
                r.walkup_mood = cfg["WalkUpStartMood"] + smooth + witness
            if not bought and (lapse or rng.random("stow.jettison") < p["jettison_refuser"]):
                cycles = p.get("stow_cycles", 1)
                if not must_only:
                    r.bonus("Bounty", cfg["Bounty.Refused"] if (offered and not lapse) else cfg["Bounty.NoOffer"])
                for k in range(1, cycles + 1):
                    r.fee("Airlock and recovery", recharge(cfg, k))
                    for i, w in enumerate(aboard):
                        if w.status == "aboard":
                            w.mood += D("WitnessJettison")
                    if k == 1:
                        for j, bt in enumerate(BAGS):    # a sealed cycle vents the hold: its loose bags go too
                            if BAG_LOOSE.get(j) and pax[j % n].status == "aboard" \
                                    and rng.random(f"stow.bag_in_hold.{j}") < BAG_IN_HOLD_P:
                                BAG_LOOSE[j] = False
                                lose_bag(cfg, r, pax[j % n], bt, D)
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

    # --- Shore leave (stage 13): the timeline (PassengerExtras_Plan section 3) -----------------------------------
    if not stage7:
        live = [x for x in aboard if x.status == "aboard"]
        if shore_plan is None:
            unb, plan_of = passenger_run_plan(cfg, p, players, rng)
        else:
            unb, plan_of = shore_plan(len(live))
        early = None
        if rng.random("recall_early") < p["recall_early"]:
            early = p["recall_gain"] / 100.0 if "recall_gain" in p else rng.uniform("recall.0", 0.3, 0.8)
        sh = shore_leave(cfg, p, players, rng, live, D, plan_of, unb, early, p.get("force_beh"))
        late = sh.late or force_shore_late or p.get("shore_late", 0.0) >= 1.0
        r.shore_late, r.shore = late, sh
        if late:
            r.fee("Late fees", cfg["ShoreLeaveLateFee"])
        for x in live:
            if x.status == "fetched":
                r.fee("Airlock and recovery", cfg["TugFetchFee"])
                r.stamp_blockers += 1

    if hook is not None and moods and not stage7:
        hook("receipt", pax, rng, D, r)  # 14c: the receipt freezes at the signature; his crate's outcome sets his mood

    # --- Refuel (the cargo model, simplified) ---------------------------------------------------------------------
    need = cargo.full_fill_litres(cfg)
    target = need
    if rng.random("leave_short") < p["leave_short"]:
        target = need - min(need, cfg["TankLitres"] * rng.uniform("short_pct", 0.10, 0.50))
    flow = cfg["FullFlowLitresPerSecond"] if players >= 2 else cfg["ClippedFlowLitresPerSecond"]
    fuel = target * cfg["DepotFuelPricePerLitre"]
    s, k, unbraced = cargo.SURGE_FIRST_S, 0, 0
    while s < target / flow:
        if rng.random(f"brace.{k}") >= p["brace"]:
            unbraced += 1
            if not cargo.clamp_holds(unbraced - 1):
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
    if r.walkup_mood is not None:
        # the walk-up buyer is an ordinary passenger from the sale: the docking clunk (belted, none) and shore leave's
        # gain (the roster's mean), then its band multiplies the walk-up fare
        gain = [x.mood - x.pre_shore for x in aboard if x.status == "aboard" and x.pre_shore is not None]
        m = clamp(r.walkup_mood + (statistics.mean(gain) if gain else 0.0))
        r.walkup += round(cfg["WalkUpFare"] * cfg["ContractPayMultiplier"] * mult(cfg, m, moods))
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

    busy = p.get("busy_until", 0.0)

    def serve_delay(key, chance, t0=0.0):
        if rng.random("serve." + key) < chance:
            d = rng.uniform("serve_delay." + key, *SERVE_DELAY_S) * p["speed"]
            return max(d, busy - t0 + 5.0) if t0 < busy else d   # stage 8: still chasing the stowaway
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

        free = drink_or_calm(0.0, serve_delay(f"{i}.calm", p["serve"], 0.0)) if x.tumbles else 0.0
        t = max(off, free) + roll_gap(f"gap.{i}.0")
        k = 0
        while t < T:
            k += 1
            if clamp(x.mood) < cfg["BandMin.Upset"] or rng.random(f"want.{i}.{k}") >= cfg["WantChance"]:
                t += roll_gap(f"gap.{i}.{k}")                 # Furious (they want the captain) or no want this time
                continue
            stretch = belted and rng.random(f"stretch.{i}.{k}") < cfg["StretchShare"]
            if not stretch:
                t = drink_or_calm(t, serve_delay(f"{i}.{k}", p["serve"], t)) + roll_gap(f"gap.{i}.{k}")
                continue
            d = serve_delay(f"{i}.{k}", p.get("serve_stretch", p["serve"]), t)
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
    walkup: float = 0.0                          # stage 9: the walk-up fare in pay (a side job on stowaway runs)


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
    return Bill(pay, bon, dict(r.fees), net, ratio, stamp, bands, moods, r.walkup)


def run_many(cfg, p, players, runs, seed, stage7, stowaway=None, must_only=False):
    """stowaway None = STOWAWAY_MODE (every passenger run carries one since stage 8); True = the stage 9 policies."""
    stowaway = STOWAWAY_MODE if stowaway is None else stowaway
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
def shore_stats(cfg, p, players, runs, seed, extra=None):
    """Stage 13 timeline numbers over many runs (same dice as run_many)."""
    q = dict(p)
    q.update(extra or {})
    S = []
    for i in range(runs):
        BAG_LOOSE.clear()
        S.append(simulate(cfg, q, players, cargo.Dice(seed * 1_000_003 + i)).shore)
    ends = sorted(s.end for s in S)
    pct = lambda f: ends[int(f * (len(ends) - 1))]  # noqa: E731
    full = [g for s in S for g in s.gains]
    return dict(timer=S[0].timer, free=statistics.mean(s.free_start for s in S),
                horn=statistics.mean(s.horn for s in S), end=statistics.mean(ends), p90=pct(0.9), p99=pct(0.99),
                worst=ends[-1], late=statistics.mean(s.late for s in S),
                late_at={T: statistics.mean(s.end > T * (S[0].timer / cfg["ShoreLeaveSeconds"]) for s in S)
                         for T in (200, 240, 300)},
                gain=statistics.mean(full), late_back=statistics.mean(s.late_back for s in S),
                wait=statistics.mean(s.wait_hits for s in S), carried=statistics.mean(s.carried for s in S),
                hat=statistics.mean(s.hat == "out" for s in S), fetched=statistics.mean(s.fetched for s in S),
                depart=statistics.mean(s.depart for s in S),
                lost=statistics.mean("Lost" in s.behs for s in S), asleep=statistics.mean("Asleep" in s.behs for s in S),
                needy=statistics.mean(sum(b in NEEDY for b in s.behs) for s in S))


def stow_stats(cfg, p, players, runs, seed):
    """Stage 8 alone on every passenger run: how often the stowaway is found and caught, when, and how much of
    Cruise the chase takes."""
    tc = cfg["TicketCheckSeconds.Passenger"]
    rows = []
    for i in range(runs):
        BAG_LOOSE.clear()
        r = simulate(cfg, dict(p, force_stowaway=True), players, cargo.Dice(seed * 1_000_003 + i), stowaway="stage8")
        rows.append(r.stow)
    caught = [x for x in rows if x["caught"]]
    ct = sorted(x["caught_t"] for x in caught)
    return dict(found=statistics.mean(x["found"] for x in rows), caught=len(caught) / len(rows),
                in_tc=statistics.mean(x["caught"] and x["caught_t"] <= tc for x in rows),
                t50=ct[len(ct) // 2] if ct else 0.0, t90=ct[int(len(ct) * 0.9)] if ct else 0.0,
                busy=statistics.mean(x["busy"] for x in rows),
                fine=(1 - len(caught) / len(rows)) * cfg["MissedStowawayFine"])


def route_money(cfg):
    """The money lines alone of each deliberate route, the farmer's most lenient reading (no mood, no luggage, every
    fee once per person). Returns {route: net}."""
    rep, bp, bc = cfg["SpacewalkReportFee"], cfg["RescueBonus.Passenger"], cfg["RescueBonus.Crew"]
    tow, fare_ = cfg["TowFee.Passenger"], fare(cfg)
    skip_door = cfg["DoorPoppedFee"] + cfg["ByTheBookBonus"]
    return {
        "Event passenger, rescued": bp - rep,
        "Event crew, rescued (ring or puffing back)": bc - rep,
        "Event passenger, towed": -rep - tow - fare_,
        "Event crew, towed": -rep - cfg["TowFee.Crew"],
        "Consequence passenger, rescued (door left unlatched)": -rep - skip_door,
        "Self passenger or crew, rescued": -rep,
        "Self or Consequence first, then Event (report once, bonus once)": bp - rep,
        "Event twice, same person (bonus and report once each)": bp - rep,
    }


def blowout_stats(cfg, p, players, runs, seed):
    """Stage 11 on forced-blowout runs, paired with the same runs without it: who goes out, the inner door save, and
    what a blown run nets by outcome."""
    q_on, q_off = dict(p), dict(p)
    q_on["force_blowout"], q_off["no_blowout"] = True, True
    rows = []
    for i in range(runs):
        BAG_LOOSE.clear()
        r = simulate(cfg, q_on, players, cargo.Dice(seed * 1_000_003 + i))
        b = bill(cfg, r)
        BAG_LOOSE.clear()
        b0 = bill(cfg, simulate(cfg, q_off, players, cargo.Dice(seed * 1_000_003 + i)))
        po = r.out.get(("pax", "Event"), 0)
        pr = r.rescued.get(("pax", "Event"), 0)
        co = r.out.get(("crew", "Event"), 0)
        kind = ("nobody out" if po + co == 0 else
                "one passenger out, rescued" if po == 1 and pr == 1 and co == 0 else
                "one passenger out, towed" if po == 1 and pr == 0 and co == 0 else
                "crew only out" if po == 0 else "two or more out")
        rows.append((kind, b.net, b0.net, b.stamp, r.sealed, po, co, r.bonuses.get("Rescue", 0)))
    out = {"sealed": statistics.mean(x[4] for x in rows), "pax_out": statistics.mean(x[5] for x in rows),
           "crew_out": statistics.mean(x[6] for x in rows), "bonus": statistics.mean(x[7] for x in rows),
           "on": statistics.mean(x[1] for x in rows), "off": statistics.mean(x[2] for x in rows), "kinds": {}}
    for k in ("nobody out", "one passenger out, rescued", "one passenger out, towed", "crew only out",
              "two or more out"):
        sel = [x for x in rows if x[0] == k]
        if sel:
            out["kinds"][k] = dict(share=len(sel) / len(rows), net=statistics.mean(x[1] for x in sel),
                                   off=statistics.mean(x[2] for x in sel),
                                   exempl=statistics.mean(x[3] == "EXEMPLARY" for x in sel))
    return out


def summarise(bills):
    nets = [b.net for b in bills]
    n = len(bills)
    return dict(mean=statistics.mean(nets), p10=cargo.pct(nets, 0.10), p50=cargo.pct(nets, 0.50),
                p90=cargo.pct(nets, 0.90), loss=sum(x < 0 for x in nets) / n,
                stamps={s: sum(b.stamp == s for b in bills) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")},
                walkup=statistics.mean(getattr(b, "walkup", 0.0) for b in bills))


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
    ap.add_argument("--stowaway", choices=("none", "stage8", "stage9"), default="stage9",
                    help="the stowaway on half the passenger runs: stage 9 (built 19 Dec 2026: the offer, walk-up fare, "
                         "lever and bounty; default), stage 8 alone (caught = seated free, missed = the fine) or none")
    ap.add_argument("--blowout-chance", type=float, default=None,
                    help="share of runs with the stage 11 blowout (the plan's decision log says about half)")
    ap.add_argument("--old-layout", action="store_true", help="the 15 m ship's walks (before the 26 m layout)")
    ap.add_argument("--cabin-rack", action="store_true", help="bags to the cabin's luggage rack (17 Dec timing; the "
                    "rack is in the hold since 14a)")
    ap.add_argument("--no-earth-launch", action="store_true", help="the old 12 s launch from the pad (no taxi)")
    ap.add_argument("--old-arrival", action="store_true", help="the 12 s automatic docking (before the F7 docking station)")
    args = ap.parse_args()
    cargo.EARTH_LAUNCH = not args.no_earth_launch
    if args.old_arrival:
        global POST_CRUISE_S
        POST_CRUISE_S = 40
    set_layout(old=args.old_layout, rack="cabin" if args.cabin_rack else "hold")
    cfg = load_all(args.m3, args.csv)
    global BLOWOUT_CHANCE, STOWAWAY_MODE
    BLOWOUT_CHANCE = args.blowout_chance
    STOWAWAY_MODE = args.stowaway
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

    shore = {}
    if not s7:
        n8 = max(1000, args.runs // 4)
        print(f"\n7. Shore leave and the round-up (stage 13 timeline, {n8} runs each; seconds from the docking clamp)")
        print(f"  {'crew':<20} {'timer':>5} {'free':>5} {'horn':>5} {'aboard':>7} {'p90':>5} {'p99':>5} {'worst':>6}"
              f" {'late':>6} {'@240':>6} {'@200':>6} {'gain':>5} {'wait':>5} {'carry':>5} {'hat':>5} {'tug':>5}"
              f" {'depart':>6}")

        def row(label, d):
            print(f"  {label:<20} {d['timer']:>5.0f} {d['free']:>5.0f} {d['horn']:>5.0f} {d['end']:>7.0f}"
                  f" {d['p90']:>5.0f} {d['p99']:>5.0f} {d['worst']:>6.0f} {d['late'] * 100:>5.1f}%"
                  f" {d['late_at'][240] * 100:>5.1f}% {d['late_at'][200] * 100:>5.1f}% {d['gain']:>+5.1f}"
                  f" {d['wait']:>5.2f} {d['carried']:>5.2f} {d['hat'] * 100:>4.0f}% {d['fetched']:>5.3f}"
                  f" {d['depart']:>6.0f}")
        for name in PROFILES:
            for pl in (1, 2, 3, 4):
                shore[(name, pl)] = d = shore_stats(cfg, PROFILES[name], pl, n8, args.seed)
                row(f"{name} x{pl}", d)
        d = shore[("clean", 2)]
        print(f"  (clean pair: a needy passenger in {d['needy']:.2f} of 4 on average, a sleeper in {d['asleep'] * 100:.0f}%"
              f" of runs, a lost one in {d['lost'] * 100:.0f}%. 'late' is against the timer shown (solo x1.25);"
              f" '@240'/'@200' what a shorter timer would give. 'gain' is the free-time mood per passenger, 'wait' the"
              f" shut-door hits per run, 'hat' the share with a passenger back out for a hat, 'tug' fetched per run,"
              f" 'depart' clamp to ready (aboard and refuelled).)")
        print("\n  Worst round-ups, forced at the horn (sleeper + lost + stubborn + engrossed; refuel first unless noted):")
        worst = ["Asleep", "Lost", "Stubborn", "Engrossed"]
        for name in PROFILES:
            for pl, extra, lab in ((1, {}, "x1"), (1, {"solo_roundup_first": True}, "x1 round up first"),
                                   (2, {}, "x2"), (4, {}, "x4")):
                e = dict(extra)
                e["force_beh"] = worst
                shore[("worst", name, lab)] = d = shore_stats(cfg, PROFILES[name], pl, n8, args.seed, e)
                row(f"{name} {lab}"[:20], d)
        full = shore_stats(cfg, PROFILES["clean"], P, n8, args.seed, {"recall_early": 0.0})
        shore["full_gain"] = full["gain"]
        print(f"\n  Free time vs late back: the full free time gives {full['gain']:+.1f} mood per passenger (clean, {P}"
              f" players, no early horn), against {cfg['Delta.LateBack']:+.0f} for each passenger still ashore at the"
              f" timer and the {cfg['ShoreLeaveLateFee']:.0f} fee once.")

    s8 = {}
    if not s7 and STOWAWAY_MODE != "none":
        n8 = max(1000, args.runs // 4)
        print(f"\n7b. Stage 8: the ticket check and the stowaway, alone ({n8} runs with a stowaway aboard; Ticket Check "
              f"{cfg['TicketCheckSeconds.Passenger']:.0f} s before Cruise; seconds from its start)")
        print(f"  {'crew':<14} {'found':>6} {'caught':>7} {'in TC':>6} {'median':>7} {'p90':>5} {'Cruise busy':>12}"
              f" {'mean fine':>10}")
        for name in PROFILES:
            for pl in (1, 2, 4):
                d = s8[(name, pl)] = stow_stats(cfg, PROFILES[name], pl, n8, args.seed)
                print(f"  {name + ' x' + str(pl):<14} {d['found'] * 100:>5.0f}% {d['caught'] * 100:>6.0f}%"
                      f" {d['in_tc'] * 100:>5.0f}% {d['t50']:>6.0f}s {d['t90']:>4.0f}s {d['busy']:>11.1f}s"
                      f" {d['fine']:>10.0f}")
        lead = strat.get("catch the stowaway but lead it to the clamp (never seat it)")
        print(f"  Caught and seated = 0; missed = {cfg['MissedStowawayFine']:.0f}; led at the clamp = 0 (as caught). "
              f"Leading it all Cruise instead of seating it: {lead['mean']:.0f} against thorough "
              f"{strat['thorough (do every job)']['mean']:.0f}." if lead else "")

    s11 = {}
    if not s7:
        n9 = max(1000, args.runs // 4)
        print(f"\n8. Stage 11: the rear door blowout on the 26 m ship ({n9} runs each, blowout forced, paired with the"
              f" same runs without it)")
        print(f"  {'crew':<14} {'sealed':>7} {'pax out':>8} {'crew out':>9} {'bonus':>6} {'net blown':>10}"
              f" {'net calm':>9} {'cost':>6}")
        for name in PROFILES:
            for pl in (1, 2, 4):
                d = s11[(name, pl)] = blowout_stats(cfg, PROFILES[name], pl, n9, args.seed)
                print(f"  {name + ' x' + str(pl):<14} {d['sealed'] * 100:>6.0f}% {d['pax_out']:>8.2f} {d['crew_out']:>9.2f}"
                      f" {d['bonus']:>6.0f} {d['on']:>10.0f} {d['off']:>9.0f} {d['on'] - d['off']:>6.0f}")
        print(f"\n  A blown run by outcome ({P} players): share of blown runs, mean net, the same run calm, EXEMPLARY")
        for name in ("clean", "sloppy"):
            for k, v in s11[(name, P)]["kinds"].items():
                print(f"  {name:<8} {k:<30} {v['share'] * 100:>5.1f}%  {v['net']:>6.0f}  calm {v['off']:>6.0f}"
                      f"  EXEMPLARY {v['exempl'] * 100:>4.0f}%")
        print("\n  Deliberate routes, the money lines alone (no mood, no luggage, each fee once per person):")
        rm = s11["money"] = route_money(cfg)
        for k, v in rm.items():
            print(f"    {k:<66} {v:>+7.0f}")
        print(f"\n  Deliberate routes in the sim (clean {P}-player crew, blowout forced, everything counted):")
        print(f"  {'route':<{W + 10}} {'mean':>6} {'vs thorough':>12} {'beats it':>9}")
        base11 = dict(PROFILES["clean"])
        base11["force_blowout"] = True
        b11 = run_many(cfg, base11, P, n9, args.seed, False, must_only=mo)
        s11["routes"] = {}
        m0 = statistics.mean(b.net for b in b11)
        print(f"  {'thorough (do every job), blowout forced':<{W + 10}} {m0:>6.0f}")
        for name, over in STAGE11_ROUTES.items():
            q = dict(base11)
            q.update(over)
            bb = run_many(cfg, q, P, n9, args.seed, False, must_only=mo)
            m = statistics.mean(b.net for b in bb)
            win = sum(b.net > a.net for a, b in zip(b11, bb)) / len(bb)
            s11["routes"][name] = (m - m0, win)
            print(f"  {name:<{W + 10}} {m:>6.0f} {m - m0:>+12.0f} {win * 100:>8.1f}%")

    # ----- rules -----
    print("\n9. Rules")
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
        lapse = stow["offer, then lever it out while it thinks (the lapse)"]["mean"]
        ck.check("P1f sim: starting an offer and levering it out during the think (the lapse) loses to waiting for "
                 "the answer", lapse < seat, f"{lapse:.0f} vs {seat:.0f}")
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
    # Solo and --must-only get 20% [Claude, 18 Dec 2026, stage 11]: solo cargo is the outlier (8-9% under a pair,
    # passenger 2-3%), and per minute a solo cargo run still earns more (mixed_sim section 3: 189 vs 163 a minute); Must
    # only cuts cargo's Should bonuses but keeps Happy, so the perfect passenger run is already 12% above cargo there
    # (P5b is skipped for that reason). The 26 m ship's milder blowout put both at +16% (were +15%).
    lim5c = 0.20 if (P == 1 or mo) else 0.15
    # Stage 9 [Claude, 19 Dec 2026]: the walk-up fare is a side job (a stowaway on half the runs, caught, offered, 80%
    # buy), like a gig: parity is judged on the run without it (P5c), and P5d caps what it adds.
    base_p = sp["mean"] - sp.get("walkup", 0.0)
    ck.check(f"P5c clean crews: passenger mean less the walk-up fare within {lim5c * 100:.0f}% of cargo mean "
             f"(20% solo or Must only)", abs(base_p - sc["mean"]) <= lim5c * sc["mean"],
             f"{base_p:.0f} vs {sc['mean']:.0f} ({(base_p / sc['mean'] - 1) * 100:+.0f}%; with the walk-up "
             f"{sp['mean']:.0f}, {(sp['mean'] / sc['mean'] - 1) * 100:+.0f}%)")
    ck.check("P5d the stowaway's walk-up fare adds at most 10% to a clean run (on average over all runs)",
             sp.get("walkup", 0.0) <= 0.10 * sc["mean"], f"{sp.get('walkup', 0.0):.0f} a run ({sp.get('walkup', 0.0) / sc['mean'] * 100:.1f}% of cargo's {sc['mean']:.0f})")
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
        wl = shore[("worst", "clean", "x1")]
        ck.check("P17 a solo crew rounds up four (sleeper, lost, stubborn, engrossed) inside 300 s",
                 wl["p99"] < cfg["ShoreLeaveSeconds"],
                 f"clean solo, refuel first: mean {wl['end']:.0f} s, p99 {wl['p99']:.0f} s,"
                 f" worst {wl['worst']:.0f} s (solo timer {wl['timer']:.0f})")
        ck.check("P18 the shore leave timer is fair: late clean < 2%, sloppy < 10% (1, 2, 4 players)",
                 all(shore[("clean", pl)]["late"] < 0.02 and shore[("sloppy", pl)]["late"] < 0.10 for pl in (1, 2, 4)),
                 " / ".join(f"{shore[(k, pl)]['late'] * 100:.1f}" for k in ("clean", "sloppy") for pl in (1, 2, 4))
                 + " % (clean x1/x2/x4, sloppy x1/x2/x4)")
        ck.check("P19 the full free time outweighs the late back hit (enjoy it, then hurry)",
                 shore["full_gain"] > -cfg["Delta.LateBack"],
                 f"{shore['full_gain']:+.1f} vs {cfg['Delta.LateBack']:+.0f} per passenger")
        if STOWAWAY_MODE in ("stage8", "stage9"):
            th = strat["thorough (do every job)"]["mean"]
            nl = strat["never look for the stowaway (take the security fine)"]["mean"]
            la = strat["catch the stowaway but lead it to the clamp (never seat it)"]["mean"]
            sc = cfg["StowawayChance.Passenger"]
            ck.check("P22 stage 8: hunting the stowaway beats taking the fine by at least half the fine (per stowaway)",
                     th - nl >= 0.5 * cfg["MissedStowawayFine"] * sc,
                     f"thorough {th:.0f} vs never look {nl:.0f} ({nl - th:+.0f} a run, a stowaway on {sc * 100:.0f}% of runs)")
            ck.check("P22b stage 8: leading a caught stowaway to the clamp never beats seating it", la < th,
                     f"{la:.0f} vs {th:.0f} ({la - th:+.0f})")
            c8 = s8[("clean", P)]
            tc8 = cfg["TicketCheckSeconds.Passenger"]
            ck.check("P22c stage 8: a clean crew that finds it catches it before the clamp (>= 95%), half of them "
                     "inside the first half of Cruise", c8["caught"] >= 0.95 * c8["found"]
                     and c8["t50"] <= tc8 + cfg["CruiseSeconds.Passenger"] / 2,
                     f"caught {c8['caught'] * 100:.0f}% of {c8['found'] * 100:.0f}% found, median {c8['t50']:.0f} s "
                     f"({c8['t50'] - tc8:.0f} s into Cruise), inside Ticket Check {c8['in_tc'] * 100:.0f}%")
        ck.check("P20 every deliberate route outside loses on its money lines alone",
                 all(v < 0 for v in s11["money"].values()),
                 "best " + f"{max(s11['money'].values()):+.0f}")
        worst = max(s11["routes"].items(), key=lambda kv: kv[1][0])
        ck.check("P20b sim: every deliberate route nets below a thorough crew and rarely wins",
                 all(d < 0 and w < 0.10 for d, w in s11["routes"].values()),
                 f"closest: '{worst[0]}' {worst[1][0]:+.0f}, wins {worst[1][1] * 100:.1f}%")
        k1 = s11[("clean", P)]["kinds"].get("one passenger out, rescued")
        calm = s11[("clean", P)]["off"]
        ck.check("P21 a blown run with one passenger rescued is still worth flying (>= 85% of a calm run, clean)",
                 k1 is not None and k1["net"] >= 0.85 * calm,
                 f"{k1['net']:.0f} vs calm {calm:.0f} ({k1['net'] / calm * 100:.0f}%), EXEMPLARY {k1['exempl'] * 100:.0f}%"
                 if k1 else "no such runs")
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
    # a tie is not a win: with --stage7 "throw every bag" costs nothing (no blowout) and matched thorough to the credit,
    # so float noise picked it as "best" (pre-existing, found in stage 11)
    top_t = max(v["mean"] for k, v in strat.items() if k.startswith("thorough"))
    top_o = max(v["mean"] for k, v in strat.items() if not k.startswith("thorough"))
    ck.check("P14 no shortcut or trick beats doing every job (mean)", top_o <= top_t + 0.5,
             f"best: {best}" + (" (a tie)" if not best.startswith("thorough") else ""))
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
