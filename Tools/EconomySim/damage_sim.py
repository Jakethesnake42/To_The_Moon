"""
Milestone 4F ship damage sim (To the Moon, Gopher Spacelines): stages F3 (damage zones, repair bill, tow), F4 (the
asteroid field, Docs/ShipFlightDamage_Plan.md "F4 spec"), F5/F6 (inside and outside repairs) and F7 (docking fees).

Plays the cargo run (run_sim.py) and the passenger run (passenger_sim.py) exactly as before, then layers one asteroid
field, fires, repairs, docking and the repair bill on top of each run, with the same run seeds. Prints:
  - the F4 field per pilot level, speed and crew size: damaging hits, Heavy hits, glancing blows (the 1.5 s
    invulnerability), near misses and how often "What a ride!" fires,
  - net profit and Gibby's stamps before and after damage, for clean / sloppy / chaotic crews and 1, 2, 4 players,
  - a strategy table (AUTO through the field, full throttle, crawl, chase near misses, never repair, ram the dock, ...),
  - the windshield junk check and the "What a ride!" chase check,
  - the F5 inside repairs (section 7b): welds, tape, leak seconds and the leak / smoke moods priced in fares, plates,
    the popped rail, the air-fee and extinguisher-fee questions and the smack,
  - PASS/FAIL checks of the damage rules in Docs/Economy.md ("Ship damage"), exit code 1 if any fails.

F5 inside repairs (Docs/ShipFlightDamage_Plan.md "F5 spec", 17 Dec 2026) use the spec's job times: a plate weld is
8 s to the locker and back plus 10 s held square by two or 22 s stuck and solo, one welder (one hole at a time), 3
plates a run; a stuck plate under 50 % pops on a felt kick; a hit resets its zone's job and peels every tape; the
extinguisher is 4 s to a bracket plus 4 s (cabin) or 6 s (engine bay) of foam, one person per can, two cans; the
junction box is smacked (50 %, 3 s lockout) or fixed with the wrench (12 s with the locker trip); an engine bay fire
put out with the box still Holed relights after 30 s. A zone leaks while Holed and not taped, plated or plugged; on
passenger and mixed runs every passenger loses 1 mood per 10 s of each zone's leak, 1 per 4 s of a burning cabin and
1 per 10 s of an engine bay fire, priced in fares. The first hold hit pops a tie-down and frees one strapped crate
until someone bolts it back (14.5 s); a loose crate can be damaged by a Heavy hit or the docking brake.

The F4 field (spec F4.2-F4.5): 8 crossers (6 when one player is aboard at wake: 4/3/1 small/medium/large, solo 3/2/1),
spread over the field by the trapezoid density curve; AUTO holds course and meets them at the rates measured in the
2-player editor test (16 Dec 2026: 2.0 damaging hits, 0.6 Heavy, 0.4 glancing, about 3.4 near misses a field); a pilot
hits his skill level's share. Zones by the F4.3 shares. Light or Heavy by rock size and closing speed (Heavy = straight
to Holed). 1.5 s after a damaging hit, further contacts are glancing blows (no damage). Passenger runs price the mood
hooks in fares (Delta.NearMiss counted up to 3 times a field, 1 s apart; Delta.RockHit to everyone per damaging hit;
Delta.ThrillRide for 0 contacts and 3+ near misses; an unbelted passenger thrown by a hit -20). The late arrival fee
reads the per-hit grace (LateArrivalGracePerHitSeconds) like UPayoutComponent::CheckLateArrival.

Money comes from Data/Milestone4F_Damage.csv plus the milestone 3 and 4 CSVs for the base runs. Pilot skill, speed
effects, repair times, crew behaviour and the money value of in-flight effects are GUESSES: see the constants below,
and replace them with playtest numbers (the zone shares with the F4.9 soak histogram: --zone-shares).

Usage:  python damage_sim.py [--runs 10000] [--seed 1] [--players 2] [--field-chance 1.0] [--no-late-fee]
                             [--no-ride] [--windshield-fee 0] [--zone-shares Nose=0.25,Antenna=0.15,...]
                             [--auto-uniform 0.5] [--pilot-scale 1.0] [--near-scale 1.0]   (the F4.13 model)
                             [--old-ship] (the 15 m capsule) [--old-docking] (the F3 12 s automatic docking)
F7 (18 Dec 2026): Arrival = approach + turnaround + the back-in from the docking station; unmanned AUTO rolls clean /
hard dock / miss per attempt (Docking.* rows), three misses = BERTH REFUSED; no docking fees.
F7a (18 Dec 2026, section 4c, rules D29-D31): the engine bay Holed or burning caps the speed (Flight.EngineCapSpeedMs)
and coughs (Flight.Cough* rows: a speed-target dip, two KickAllLoose kicks, the passengers' Sway or Kick) until the
junction box is Patched; a Broken pod makes AUTO weave. [--no-f7a] [--engine-cap 105] [--cough-pax sway|kick]
[--cough-peels] [--weave built|snapshot|off] [--dip-on-speed] [--no-catchup]
"""

import argparse
import math
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402

ZONES = ["Nose", "CabinPort", "CabinStarboard", "CargoHold", "EngineBay", "ThrusterLeft", "ThrusterRight", "Antenna"]
PARTS = {"ThrusterLeft", "ThrusterRight", "Antenna"}          # Dented / Broken / Fixed, outside only, no Patched
FIRE_KEY = {"EngineBay": "EngineBay", "CabinPort": "Cabin", "CabinStarboard": "Cabin"}
NEIGHBOURS = {"EngineBay": ["CargoHold", "ThrusterLeft", "ThrusterRight"],
              "CabinPort": ["Nose", "CargoHold", "CabinStarboard"],
              "CabinStarboard": ["Nose", "CargoHold", "CabinPort"]}

# ---------------------------------------------------------------------------------------------------------------------
# F4 asteroid field (spec numbers, read from the CSV where the CSV has them; the rest GUESSES). One field per run.
# ---------------------------------------------------------------------------------------------------------------------
FIELD_START_S = 10            # 1,200 m at 120 m/s
FIELD_LEN_M = 2400
SPEED_MS = {"cruise": 120.0, "full": 200.0, "crawl": 40.0}     # AutoCruiseSpeedMs, MaxSpeedMs, MinSpeedMs (F1)
CROSSER_DRIFT_MS = 10.0       # 6-14 m/s across the lane: closing speed = sqrt(v^2 + drift^2)
CROSSER_SIZES = {"crew": ["S"] * 4 + ["M"] * 3 + ["L"], "solo": ["S"] * 3 + ["M"] * 2 + ["L"]}
CROSSER_MULT = 1              # tow stress test: x2, x3 the crossers
# The Rock-Buster Pillbox (P2/P3, pillbox_sim.py): a gunner stops a small or medium crosser that would hit with this
# chance, unless it comes from an arc the gun can't see (GUNNER_UNSHOOTABLE of hitters, by design). A large rock only
# chips. 0 = no pillbox (every other sim). Fitted in pillbox_sim.py to the P2 PillboxBot measurement.
GUNNER_G = 0.0
GUNNER_UNSHOOTABLE = 0.125
# AUTO holds course: contact chance per crosser by size. CALIBRATED 16 Dec 2026 to the 2-player editor test (5 complete
# fields on AUTO, different seeds): 2.0 damaging hits a field (0.6 Heavy) and 0.4 glancing blows, 2.4 contacts in all.
# The F4.13 model had 0.50 for every size (4.0 contacts, 3.50 damaging, 0.44 Heavy, 0.48 glancing). The built field
# aims fewer crossers at the hull, and the large one (the only Heavy rock at cruise speed) more often than the rest.
# Only 5 fields: the Heavy share (3 of 10 hits) is the least certain number. --auto-uniform 0.5 restores the old model.
HIT_P_AUTO = {"S": 0.215, "M": 0.215, "L": 0.64}
HIT_P_AUTO_F413 = 0.50
# Pilot skill levels: hit chance per crosser at cruise speed, flying the field with the scope (F4.13 GUESSES, set
# against an AUTO that hit 50%). x PILOT_THREAT_SCALE: the built field puts fewer crossers on a collision course (AUTO
# meets 2.4 of 8, not 4), so a pilot has fewer to dodge. 0.6 = 2.4 / 4.0. --pilot-scale 1.0 keeps the old guesses.
PILOTS = {"ace": 0.08, "decent": 0.15, "learner": 0.25, "rookie": 0.40}
PILOT_THREAT_SCALE = 0.6
# Speed through the field, multiplier on the pilot's hit chance (GUESSES; see the sweep in section 4b).
#   full: 12 s in the field, crossers timed for the wake speed arrive late, but only 4.5 s of scope warning.
#   crawl: 60 s in the field, 22 s of scope warning per rock and the crossers mis-timed: the easiest dodge there is.
SPEED_MULT = {"cruise": 1.0, "full": 0.70, "crawl": 0.30}
SPOTTER_MULT = 0.7            # 3+ players: a spotter on the scope calls what the pilot misses
# Flying a damaged ship is harder: multipliers on the pilot's hit chance for the rest of the field
BLIND_MULT, NO_RADAR_MULT, DENTED_RADAR_MULT, THRUSTER_MULT, JUNK_MULT = 1.3, 1.4, 1.1, 1.15, 1.1
CHASE_MULT, CHASE_NEAR_P, CHASE_DRIFTER_NEAR = 1.5, 0.95, 1.0   # a pilot who flies close for "What a ride!"
# The 26 m ship (Docs/ShipLayout_Plan.md, 17 Dec 2026): physics-netcode's compound hit shape (nose cone, cabin, hold,
# wings, pods) against the old 15 m capsule, same Monte Carlo: hit chance per crosser 0.508 / 0.530 at 120 m/s,
# 0.509 / 0.520 at 200 m/s, 0.559 / 0.569 at 40 m/s. The measured AUTO rates above came from the old ship, so every hit
# chance (AUTO and pilot) is x SHIP_HIT_SCALE for its speed. --old-ship restores the 15 m capsule.
SHIP_HIT_SCALE = {"cruise": 0.508 / 0.530, "full": 0.509 / 0.520, "crawl": 0.559 / 0.569}
# Zone shares of AUTO hits at 120 m/s on the 26 m ship (the same Monte Carlo with physics-netcode's dead-on nose rule,
# tune2.py, 17 Dec 2026; normalised). F4.3 shares on the old ship:
# Nose 25, Antenna 15, CargoHold 15, each cabin 11, each thruster 9, EngineBay 5 (--old-ship).
ZONE_WEIGHTS_OLD = {"Nose": 0.25, "Antenna": 0.15, "CargoHold": 0.15, "CabinPort": 0.11, "CabinStarboard": 0.11,
                    "ThrusterLeft": 0.09, "ThrusterRight": 0.09, "EngineBay": 0.05}
_ZW = {"Nose": 0.246, "Antenna": 0.146, "CargoHold": 0.159, "CabinPort": 0.118, "CabinStarboard": 0.115,
       "ThrusterLeft": 0.083, "ThrusterRight": 0.084, "EngineBay": 0.049}
ZONE_WEIGHTS = {z: v / sum(_ZW.values()) for z, v in _ZW.items()}
# Near misses: a rock passing within 12 m of the hull surface. On AUTO every crosser that misses passes inside that
# (miss distance < 2 x (3.2 + r) from the axis); only the large one can pass wider (91% inside). A pilot's dodge clears
# the threat zone by a margin: about half of the dodged rocks still pass within 12 m. Drifters sit at least 8 m off the
# straight path, and the 8-12 m ring holds about 0.66 of the 80 (lane 270 x 190 m with the soft wall).
# CALIBRATED 16 Dec 2026: the editor session counted 47 near misses over 14 fields (3.4 a field) against the model's 4.6
# on AUTO, so the built 12 m ring catches fewer passes than the geometry above: every near-miss chance (AUTO, dodge,
# drifters) is x NEAR_SCALE (fitted so AUTO with 2-4 players makes about 3.4). A pilot chasing near misses on purpose
# (CHASE_NEAR_P) is not scaled.
NEAR_P_AUTO = {"S": 1.0, "M": 1.0, "L": 0.91}
NEAR_P_DODGE = 0.5
DRIFTER_NEAR_MEAN = 0.66
NEAR_SCALE = 0.52
NEAR_COOLDOWN_S = 1.0
# AUTO knocked by a hit (ShipNavComponent::ApplyHazardJolt): a Heavy hit takes HeavySpeedLossMs 8 m/s off, recovered
# over SpeedResponseSeconds 4 s: about 8 x 4 / 120 = 0.27 s behind schedule. The jolt's yaw and roll cost path length
# while AUTO steers back. GUESS, generous: 1.0 s a Heavy hit, 0.5 s a Light one (glancing blows: 0.25 s).
AUTO_LOST_S = {"Heavy": 1.0, "Light": 0.5, "glance": 0.25}
# The editor test saw 0.4 glancing blows a field for 2.0 damaging hits (17% of contacts); two rocks meeting the hull
# inside 1.5 s give only about 7%. The rest are the same rock (or its spent chunk) touching again after the hit:
# CALIBRATED, a damaging hit is followed by one glancing blow this often. No money effect beyond a near miss.
GLANCE_REBOUND = 0.12
JUNK_CATCH_PILOT = 0.5        # junk never damages, so a pilot only dodges it half the time; AUTO always catches it
SCRAPE_S = 10                 # F6 windshield scrape, one piece (only done when a fee makes it worth an EVA)

# Timeline (seconds from Cruise start). Cargo: Cruise 90 with a field, In-flight Events 1, Arrival to the clamps 14.
# Passenger: Cruise 120, In-flight Events 30 (the blowout on half the runs keeps the crew busy ~20 s), Arrival 14.
# Mixed runs (mixed_sim.py) fly the passenger timeline and have both a cabin and a hold.
CRUISE_S = {"cargo": 90, "passenger": 120, "mixed": 120}   # cargo: 45 with no field (template default); 90 with a field (F4.1)
EVENTS_S = {"cargo": 1, "passenger": 30, "mixed": 30}
PAX_KINDS, CARGO_KINDS = ("passenger", "mixed"), ("cargo", "mixed")
ARRIVAL_S = 14                # the F3 arrival: 12 s automatic docking to the clamps (--old-docking)
# F7 docking from the docking station (Docs/ShipFlightDamage_Plan.md "F7 spec", 18 Dec 2026). Arrival = the approach
# (AUTO free, or the pilot) + Gibby's turnaround (AUTO) + the back-in (by hand at the docking station, or AUTO for the
# fee). The late-arrival clock stops when Arrival starts (UPayoutComponent::CheckLateArrival runs only while the leg is
# active), so none of this counts against the AUTO schedule. Seconds, GUESSES until playtest.
F7_DOCKING = True
APPROACH_S = 18               # AUTO approach: brakes at 8 m/s^2 to the gate at 9.8 m/s (physics-netcode, 1d3c3f7; was 12)
TURN_S = 8                    # Gibby's Patented Turnaround (spec PLACEHOLDER)
STATION_WAIT_S = 15           # nobody mans the station: the countdown, then AUTO backs in
AUTO_BACKIN_S = 21             # AUTO's back-in, clean contact (1d3c3f7; was 15). A hard dock lands sooner: Light 16 s,
AUTO_HARD_S = {"Light": 16, "Heavy": 14}   # Heavy 14 s, then about 4 s to re-latch
AUTO_RELATCH_S = 4
HANDOFF_S = 3                 # the docker takes the controls
BUMP_RETRY_S = 20             # bounced back to 8 m, the second try
RETRY_BUMP_MULT = 0.6         # the next try is more careful
MANUAL_WINDOW_S = 90          # no clean contact 90 s after the hand-off: AUTO docks it and the fee is billed too
BUMP_ENGINE_P = 0.6           # offset 1 m or less at a bump: the engine bay; else the pod on the side of the offset
EVA_AFTER_ARRIVAL_S = 14      # spacewalkers are reeled in from Arrival start (EVA_Plan); in by about this long after
# Unmanned AUTO back-in (F7D.5a/5b, Jake 18 Dec 2026: "No fee but instead it's opportunity to fail the mission or damage
# the ship"). No assisted-docking fee. Each AUTO attempt is rolled from the zone states when it starts: clean, a hard
# dock (the bump's hit and kick, no fee, then it latches: the docking ends) or a miss (a go-around, a strike). The third
# strike closes the berth: BERTH REFUSED (no contract pay, fares refunded; every crate, bag and passenger aboard is
# returned to sender with its existing fine; hazard pay, fuel, fees and repairs as usual; no tow fee). The odds come
# from the CSV (Docking.*); these are the fallbacks. Go-around time hook (F7D.5a, adopted): at the contact each AUTO
# go-around adds Docking.GoAroundSeconds to "behind the AUTO schedule" and the late fee is checked again, on any run.
AUTO_ODDS = dict(miss=0.20, bump=0.40, cap=0.50, heavy=0.5, heavy_damaged=0.75, strikes=3, goaround_s=20)
AUTO_MODS = dict(pod_dented=0.05, pod_broken=0.10, bay_holed_bump=0.15, antenna_dented_miss=0.05,
                 antenna_broken_miss=0.15)


def cough_pax_mode(cfg):
    """F7a: the cough's passenger impulse: the CLI override, else Flight.CoughPassengerSway (1 = Sway, 0 = Kick)."""
    return F7A_OPT["pax"] or ("sway" if cfg.get("Flight.CoughPassengerSway", 0.0) else "kick")


def auto_odds(cfg, st):
    """F7D.5a / F7D.6: (miss, bump, heavy share) for one AUTO attempt from the zone states (sim 'Holed' = Broken for a
    part). Each pod: Dented +5 / +5, Broken +10 / +10; engine bay Holed: bump +15; antenna Dented / Broken: miss +5 / +15;
    each capped at 50 %."""
    g = lambda k: cfg.get("Docking.Auto" + k, None)  # noqa: E731
    miss = g("MissChance") if g("MissChance") is not None else AUTO_ODDS["miss"]
    bump = g("BumpChance") if g("BumpChance") is not None else AUTO_ODDS["bump"]
    for z in ("ThrusterLeft", "ThrusterRight"):
        add = {"Dented": AUTO_MODS["pod_dented"], "Holed": AUTO_MODS["pod_broken"]}.get(st[z], 0.0)
        miss, bump = miss + add, bump + add
    if st["EngineBay"] == "Holed":
        bump += AUTO_MODS["bay_holed_bump"]
    miss += {"Dented": AUTO_MODS["antenna_dented_miss"], "Holed": AUTO_MODS["antenna_broken_miss"]}.get(st["Antenna"], 0.0)
    cap = AUTO_ODDS["cap"]
    damaged = st["EngineBay"] == "Holed" or "Holed" in (st["ThrusterLeft"], st["ThrusterRight"])
    heavy = (g("HeavyShareDamaged") or AUTO_ODDS["heavy_damaged"]) if damaged else (g("HeavyShare") or AUTO_ODDS["heavy"])
    return min(miss, cap), min(bump, cap), heavy


def refusal_odds(miss, bump, strikes=3):
    """Exact: chance the berth is refused, chance of a hard dock, expected go-arounds, for fixed odds."""
    clean = 1 - miss - bump
    reach, hd, go = 1.0, 0.0, 0.0
    for _ in range(strikes):
        hd += reach * bump
        go += reach * miss
        reach *= miss
    return reach, hd, go - reach * 0     # the last miss is the refusal, not a go-around flown to a contact


BLOWOUT_BUSY = (5, 25)        # seconds into In-flight Events with no repair work on a blowout run
CRAWL_EXTRA_S = 60            # "crawl to buy repair time": a slow leg after the field adds this much

# F7a (Docs/ShipFlightDamage_Plan.md "F7a spec: damage changes flying", 18 Dec 2026). The engine bay Holed or on fire
# caps the speed (Flight.EngineCapSpeedMs, AUTO flies at the lower of cruise and the cap, the schedule does not move) and
# coughs every 8-14 s (4-7 s with the lever past the red line) in Flight and the docking approach, until the junction
# box is Patched. A cough: the speed target dips 20 m/s for 0.5 s (0.8 s past the red line), then KickAllLoose 60 cm/s
# toward the nose and 40 aft, and the passengers' Kick. A Broken pod makes AUTO weave +-15 m (period 6 s; a Dented pod is
# taken as half). All flight numbers are physics-netcode PLACEHOLDERS; the money ones are GUESSES.
F7A = True
F7A_OPT = dict(cap_ms=100.0, cough=(8.0, 14.0), cough_red=(4.0, 7.0), dip_ms=20.0, dip_s=0.5, dip_red_s=0.8,
               pax=None, peel=False, weave="built", catchup=True)   # pax None: Flight.CoughPassengerSway (CSV)
# Time a cough costs: the speed target dips dip_ms for dip_s; a lagged speed (F1 SpeedResponseSeconds) loses the dip's
# area (20 x 0.5 = 10 m), so about 0.1 s at 100 m/s. A cut of the speed itself (not the target) would lose about
# 20 m/s x 4 s = 80 m (0.8 s) a cough: physics-netcode must dip the target.
COUGH_KICKS_CMS = (60.0, 40.0)
# A freed (loose) crate damaged by one cough: the Heavy hit's 15 % at 160 cm/s, scaled by the kick energy (v^2), both kicks
COUGH_FREED_DMG_P = 0.15 * sum((v / 160.0) ** 2 for v in COUGH_KICKS_CMS)        # 0.030 (0.15 = FREED_HEAVY_DMG_P)
BAG_DENT_P_COUGH = 0.05       # a bag left loose in the aisle slides into a seat leg and dents, per cough (owner -8, once)
# Passenger impulse per cough. "kick" = the spec's existing Kick: a seated unbelted passenger is thrown (-20), a
# standing one knocked down half the time (-10), so -20 for the loose share like a rock hit. "sway" = F2's Sway (a
# stumble, -3, never a fall; seated passengers stay seated).
COUGH_PAX = {"kick": ("Delta.ThrownFromSeat", -20.0), "sway": ("Delta.Stumble", -3.0)}
# The red line: a pilot at the yoke with the lever past the cap (every 4-7 s, 0.8 s): PROFILES' redline share (GUESS:
# clean 10 %, sloppy 40 %, chaotic 70 % of pilots leave the lever up). AUTO never pushes past it.
# F7a.3 AUTO weave with a Broken pod against the built field (weave_geom.py: the compound hull's frontal section, the
# crossers' CrosserMissFactor 2 aim, drifters re-rolled 8 m clear of the straight path). "built" (e2e806b, the default):
# every new AUTO path (weave start, re-anchor, pod fix, jolt) adds a path-change snapshot that re-turns the crossers still
# ahead at where the weaving ship will really be (exact off the rail and through a known cough); only crossers within 50 m
# at the change keep their aim (about 0.1 m off at a weave start, 1.2 m at a Heavy jolt): x1. "snapshot" (the re-aim before
# e2e806b, for reference): AsteroidField::ApplyReaim extrapolated the ship's lateral velocity, so a weaving AUTO met
# x0.04-0.11 of the crossers re-aimed after the weave began (and x0.29-0.81 of those aimed before it): it dodged.
# Drifters: a whole field of +-15 m weaving meets 0.052 of them (0.016 S, 0.020 M, 0.016 L); +-7.5 m about 0.
WEAVE_CROSSER = {"snapshot": {"Holed": {"S": 0.04, "M": 0.06, "L": 0.11}, "Dented": {"S": 0.08, "M": 0.12, "L": 0.23}},
                 "before": {"Holed": {"S": 0.29, "M": 0.48, "L": 0.81}, "Dented": {"S": 0.62, "M": 0.86, "L": 0.97}}}
WEAVE_DRIFTERS = {"S": 0.016, "M": 0.020, "L": 0.016}
WEAVE_REAIM_S = 10.0          # crossers met within this long of the weave starting were aimed before it (lead 400-1200 m)

# Inside repairs: the F5 spec's job times (Docs/ShipFlightDamage_Plan.md F5.4-F5.8, F5.20; 17 Dec 2026). Seconds.
LOCKER_WALK_S = 8             # to the mid-ship repair locker and back to the job (about 4 s each way)
WELD_PAIR_S = 10              # F5.4 held square: one holds the plate, one welds, 10 s (20 person-seconds)
WELD_SOLO_S = 22              # F5.4 stuck: seat it, let go (Magna-Corners), grab the welder, weld 20 s
STUCK_POP_S = 3               # a stuck plate under 50 % welded pops off on a felt kick: pick it up, seat it again
PLATES = 3                    # plates on the locker rack a run (F5.2); a welded plate is used up
TAPE_S, TAPE_LASTS_S, TAPE_USES = 3, 60, 4      # F5.5: hold 3 s, peels at 60 s or on any hit, 4 tapings a roll
FIRE_FETCH_S = 4              # F5.8: to the nearer of the two extinguisher brackets (one person, one can, per fire)
FIRE_FOAM_S = {"Cabin": 4, "EngineBay": 6}
EXTINGUISHERS = 2
FIRE_RELIGHT_S = 30           # F5.6 (Should): an engine bay fire put out while the box is still Holed comes back
BOX_WRENCH_S = LOCKER_WALK_S + 3 + 1            # F5.6: fetch the wrench, reseat the fuse 3 s, shut the door
SMACK_P, SMACK_LOCKOUT_S = 0.5, 3               # F5.6: instant, works half the time; a zap shoves you ~2 m, 3 s lockout
SMACK_RETRY_S = {"solo": SMACK_LOCKOUT_S + 1, "crew": 1.5}   # after a zap: wait out the lockout / "you try!"
RAIL_S = LOCKER_WALK_S + 2 + 3 + 1.5            # F5.7: fetch the wrench, slide the freed crate off, 3 bolts, re-strap
RAIL_MAX_POPS = 1             # F5.7 Must: the first hold hit pops one point (Should: up to 3, --rail-pops 3)
# The EVA trip, re-timed for stage 17 V4 [Claude, 25 Dec 2026] from the built steps and the F6e Gibby Jets (was 25 / 20,
# a guess from before the airlock and the jets were built). Out: walk to the suit locker 4 s, suit on 5 s, to the D-ring
# 4 s, clip 1 s, seal the inner door 2 s, CYCLE out 5 s plus the door opening 2 s (23 s to the hatch plane), then jet to
# the job: 13 m on average from the rear door, 120 cm/s2 to the 300 cm/s cap and the station hold's 180 cm/s2 brake,
# about 6.5 s plus 1.5 s to aim and settle (8 s). In: jet back 8 s, CYCLE in (shut, latch, repressurise) 7 s; the suit
# stays on. Out 31 s, in 15 s: 46 s of overhead, about what the old guess had (45 s): the jets save about 12 s of rail
# climbing, and the built seal and door steps add about the same. The suit's 4 min of air covers four such trips.
EVA_LOCKER_TO_HATCH_S, EVA_JET_TRAVEL_S, EVA_CYCLE_IN_S = 4 + 5 + 4 + 1 + 2 + 5 + 2, 8, 7
EVA_OUT_S = EVA_LOCKER_TO_HATCH_S + EVA_JET_TRAVEL_S     # 31: suit, clip, seal, cycle out, jet to the job
EVA_IN_S = EVA_JET_TRAVEL_S + EVA_CYCLE_IN_S             # 15: jet back, cycle in
EVA_RAIL_TRAVEL_S = 14        # the same 13 m hand over hand on the rails (jets empty or unclipped): about 1 m/s
OUT_JOB_S = {"rivet": 20, "dent": 15, "part": 25}   # rivet a plate over a patch / bang out a dent / bolt a part back

# The air leak and fire moods (F5.8, F5.9), priced in fares through the passenger mood bands (replaces the old money
# guesses AIR_LEAK_PER_S 1.2 a second and CABIN_FIRE_PER_S 3.0 a second). Every passenger aboard loses 1 mood each
# time a zone's own clock reaches the interval; the clock only runs while that zone leaks / burns and never resets.
LEAK_ZONES = ("Nose", "CabinPort", "CabinStarboard", "CargoHold")   # the engine bay never leaks (F5.9)
MOOD_TICK_S = {"leak": 10, "fire.Cabin": 4, "fire.EngineBay": 10}
BAG_PLUG_P, BAG_PLUG_AFTER_S = 0.10, 3          # passenger runs: a loose bag drifts onto a new hole (GUESS) -> owner -5
FOAM_PAX_P = 0.25             # a cabin fire's foam catches one passenger (GUESS) -> -2

# What in-flight damage costs besides the bill (GUESSES, money equivalents)
# F5.7 rail model: the first hold hit (Dented or Holed) pops one tie-down point and frees the crate strapped there
# until someone bolts it back. A freed crate is loose: a Heavy hit or the docking brake can damage it.
FREED_HEAVY_DMG_P, FREED_BRAKE_DMG_P, FREED_BUMP_DMG_P = 0.15, 0.30, 0.60
KICK_COST = {"cargo": 40, "passenger": 30, "mixed": 60}  # a docking bump's kick: dents, spills, throws (on top of the fees)
ROCK_KICK_COST = {"Light": 0, "Heavy": 25}   # cargo: a Heavy hit's 160 cm/s kick shifts tied crates (Light: they hold)
SERVICE_COST_PER_PS = 1.0     # passenger: each person-second spent repairing in Cruise is a want not served (thorough
                              # vs "never serve a want" is worth ~220 a run in passenger_sim; this is the marginal value)

# ---------------------------------------------------------------------------------------------------------------------
# Crew profiles (GUESSES). pilot = skill level when flying the field; loose = share of passengers unbelted or
# standing when a rock hits (thrown: -20 mood, no fee: ThrownFromSeatFee is the launch throw only).
# ---------------------------------------------------------------------------------------------------------------------
PROFILES = {
    "clean": dict(fly_field=0.95, pilot="decent", pilot_helps=0.9, do_job=0.97, do_fire=1.0, delay=5, eva=0.9,
                  eva_judgement=1.0, manual_dock=0.85, bump=0.10, service=0.35, loose=0.03, backin_s=35, bump_heavy=0.10,
                  loose_bag=0.03, redline=0.10),
    "sloppy": dict(fly_field=0.70, pilot="learner", pilot_helps=0.6, do_job=0.65, do_fire=0.85, delay=15, eva=0.45,
                   eva_judgement=0.5, manual_dock=0.65, bump=0.30, service=0.25, loose=0.10, backin_s=45, bump_heavy=0.25,
                   loose_bag=0.20, redline=0.40),
    "chaotic": dict(fly_field=0.50, pilot="rookie", pilot_helps=0.4, do_job=0.35, do_fire=0.6, delay=30, eva=0.15,
                    eva_judgement=0.2, manual_dock=0.60, bump=0.55, service=0.15, loose=0.20, backin_s=55, bump_heavy=0.40,
                    loose_bag=0.40, redline=0.70),
}

THOROUGH = "thorough (fly the field, fix everything, dock by hand)"
CRAWL_FREE = "crawl through the field, no late fee (F4 build, before F7)"
GRACE_SLOW = "slow down after the field when damaged, just inside the grace"
# A competent (clean) crew that always takes one shortcut or tries one trick with the ship.
STRATEGIES = {
    THOROUGH: {},
    "AUTO through the field, fix everything": {"fly_field": 0.0},
    "fly the field at full throttle (200 m/s)": {"mode": "full"},
    "crawl through the field at 40 m/s (late fee 150)": {"mode": "crawl"},
    CRAWL_FREE: {"mode": "crawl", "no_late_fee": True},
    "chase near misses for 'What a ride!'": {"chase": True},
    "fly the field, never repair anything": {"do_job": 0.0, "do_fire": 0.0, "eva": 0.0},
    "fly, patch and put out fires, never go outside": {"eva": 0.0},
    "AUTO through the field, never repair": {"fly_field": 0.0, "do_job": 0.0, "do_fire": 0.0, "eva": 0.0},
    "let fires burn (repair the rest)": {"do_fire": 0.0},
    "always leave the back-in to AUTO (no fee, its risks)": {"manual_dock": 0.0},
    "ram the dock every time": {"manual_dock": 1.0, "bump": 1.0, "bump_heavy": 1.0},
    "fly into rocks, then fix everything (damage farm)": {"pilot_skill": 0.8},
    "crawl after the field to buy repair time when damaged": {"crawl": True},
    GRACE_SLOW: {"grace_crawl": True},
    "weld nothing until the field is behind you": {"patch_after": "field"},
    "leave every hole until the approach (no air fee)": {"patch_after": "approach"},
    "tape every hole, never weld": {"tape_only": True},
    "fix the junction box with the wrench, never smack": {"box": "wrench"},
    "never bolt the popped rail back": {"no_rail": True},
}
WELD_LATE = "weld nothing until the field is behind you"
# Reported, not held to D9: crawling with no late fee (the rules assume the fee), using the 20 s grace to finish a
# repair (allowed by design, held to D21 instead: it may win a little, never much), and waiting out the rocks before
# welding (good play, not a shortcut: held to D23 instead)
INFO_ONLY = {CRAWL_FREE, GRACE_SLOW, WELD_LATE}

OPT = {"late_fee": True, "ride": True, "windshield_fee": 0.0, "loose_mult": 1.0, "ext_fee": 0.0}


# ---------------------------------------------------------------------------------------------------------------------
def load_all(m3, m4, m4f):
    cfg = pax.load_all(m3, m4)
    cfg.update(cargo.load_config(m4f))
    return cfg


def state_name(z, s):
    return "Broken" if (s == "Holed" and z in PARTS) else s


def price(cfg, z, s):
    if s in ("Intact", "Fixed"):
        return 0.0
    return cfg[f"RepairPrice.{z}.{state_name(z, s)}"]


def loss(cfg, z, s):
    if s in ("Intact", "Fixed"):
        return 0.0
    return cfg[f"HullLoss.{z}.{state_name(z, s)}"]


def max_repair_bill(cfg):
    worst = sum(price(cfg, z, "Holed") for z in ZONES)
    fires = sum(cfg[f"RepairPrice.{z}.OnFire"] for z in FIRE_KEY)
    return worst + fires


def trapezoid_inv(q):
    """F4.2 density curve along the field: ramp up over the first 25%, flat 50%, ramp down 25%. Inverse CDF."""
    if q < 1 / 6:
        return math.sqrt(3 * q / 8)
    if q <= 5 / 6:
        return 0.25 + (q - 1 / 6) * 0.75
    return 1 - math.sqrt(3 * (1 - q) / 8)


def poisson(rng, key, mean):
    u, k, p = rng.random(key), 0, math.exp(-mean)
    c = p
    while u > c and k < 20:
        k += 1
        p *= mean / k
        c += p
    return k


def severity(cfg, size, mode):
    """F4.3 with the economy change: small and medium rocks Heavy from 150 m/s closing speed (flying fast), large
    from 80 m/s (cruise speed); below that Light."""
    closing = math.hypot(SPEED_MS[mode], CROSSER_DRIFT_MS)
    if size == "S" and closing >= cfg.get("Field.HeavyClosingSpeed.Small", float("inf")):
        return "Heavy"
    if size == "M" and closing >= cfg["Field.HeavyClosingSpeed.Medium"]:
        return "Heavy"
    if size == "L" and closing >= cfg["Field.HeavyClosingSpeed.Large"]:
        return "Heavy"
    return "Light"


def field_len_s(mode):
    return FIELD_LEN_M / SPEED_MS[mode]


def leg_delta_s(mode):
    """Extra Cruise seconds against the AUTO schedule for flying the field at this speed."""
    return field_len_s(mode) - field_len_s("cruise")


class DamageResult:
    __slots__ = ("field_hits", "hits", "heavy", "glance", "near", "near_mood", "ride", "junk", "junk_left", "towed",
                 "repair", "dock_fee", "bump", "late_arrival", "effects", "mood_all", "mood_pax", "mood_cost", "hull",
                 "states", "fires", "flying", "total", "behind_s", "allowed_s",
                 "welds", "plate_short", "tapes", "leak_s", "fires_out", "relights", "smack_s", "box_s", "pops",
                 "rail_pops", "freed", "freed_dmg", "rails_fixed", "mood_leak", "mood_fire", "ext_fee", "f5_all", "f5_pax",
                 "mood_f5", "bumps", "dock_auto", "arrival_s", "failed", "goarounds", "late_dock", "refuse_fine",
                 "coughs", "cap_lost", "cap_s", "cough_pax", "cough_dmg", "cough_cost", "cough_mood", "capped_end",
                 "weave_s", "weave_dodged", "drift_hits", "redline", "behind_dock")


def mood_cfg(cfg):
    """The F5 mood clocks and one-off deltas (CSV rows, falling back to the spec numbers)."""
    return dict(leak=cfg.get("AirLeakMoodIntervalSeconds", MOOD_TICK_S["leak"]),
                cabin=cfg.get("CabinFireMoodIntervalSeconds", MOOD_TICK_S["fire.Cabin"]),
                engine=cfg.get("EngineFireMoodIntervalSeconds", MOOD_TICK_S["fire.EngineBay"]),
                d_leak=cfg.get("Delta.AirLeak", -1.0), d_fire=cfg.get("Delta.Smoke", -1.0),
                d_bag=cfg.get("Delta.BagPlug", -5.0), d_foam=cfg.get("Delta.Foam", -2.0))


def damage_run(cfg, p, players, rng, kind, crates=None, field_on=True, n_pax=0):
    """One run's ship: the asteroid field, fires, the F5 inside repairs and F6 outside repairs until the clamps lock,
    docking, the bill."""
    st = {z: "Intact" for z in ZONES}
    fire, spreads = {}, {}
    r = DamageResult()
    r.field_hits = r.hits = r.heavy = r.glance = r.near = r.near_mood = r.junk = r.junk_left = 0
    r.welds = r.tapes = r.leak_s = r.fires_out = r.relights = r.pops = r.rail_pops = r.rails_fixed = 0
    r.towed = r.bump = r.ride = r.plate_short = r.dock_auto = False
    r.bumps, r.arrival_s, r.goarounds = 0, 0.0, 0
    r.failed = r.late_dock = False
    r.refuse_fine = 0.0
    r.coughs, r.cap_lost, r.cap_s, r.cough_cost, r.cough_mood, r.capped_end = 0, 0.0, 0.0, 0.0, 0.0, False
    r.weave_s, r.weave_dodged, r.drift_hits, r.redline, r.behind_dock = 0, 0.0, 0, False, 0.0
    r.cough_pax = [0.0] * n_pax
    r.cough_dmg = set()
    r.dock_fee = r.late_arrival = r.effects = r.mood_all = r.mood_cost = r.mood_leak = r.mood_fire = r.ext_fee = 0.0
    r.smack_s = r.box_s = 0.0
    r.mood_pax = [0.0] * n_pax
    r.f5_all, r.f5_pax, r.mood_f5 = 0.0, [0.0] * n_pax, 0.0     # the F5 mood deltas alone (leak, smoke, bag, foam)
    used = {"ps": 0.0}
    mc = mood_cfg(cfg)
    pax_run = kind in PAX_KINDS and n_pax > 0

    def hull():
        return cfg["HullMax"] - sum(loss(cfg, z, st[z]) for z in ZONES) - sum(
            cfg[f"HullLoss.{z}.OnFire"] for z in fire)

    patch_job = {}                # hull zone (not the engine bay) -> plate + weld job (F5.4)
    box_job = {}                  # "EngineBay" -> junction box job (F5.6)
    fire_job = {}                 # burning zone -> extinguisher job (F5.8)
    relight = {}                  # engine bay: when the fire comes back if the box is still Holed (F5.6, Should)
    taped, tape_prog = {}, {}     # zone -> taped until; taping progress (F5.5)
    plug = {}                     # zone -> [plugged from, owner, charged] (a bag on the hole, F5.9)
    clocks = {}                   # mood clocks (F5.8, F5.9)
    tools = {"plates": PLATES, "tape": TAPE_USES, "roll": False}
    cargo_idx = ([i for i, c in enumerate(crates) if c.outcome == "delivered" and not c.damaged]
                 if (kind in CARGO_KINDS and crates) else [])
    freed, freed_dmg, rail_jobs = set(), set(), []

    def delay_s(key, f=1.0):
        return p["delay"] * f * (0.5 + rng.random(key))

    def hit(z, t, key, sev="Light"):
        """ShipDamageComponent::ApplyHit: Light steps Intact/Fixed -> Dented -> Holed (a patch pops); Heavy -> Holed.
        F5.1 rule 4: a hit resets that zone's job (plate knocked off, weld and fuse progress 0); F5.5: any hit peels
        every tape on the ship."""
        r.hits += 1
        s = st[z]
        st[z] = "Holed" if sev == "Heavy" else ("Dented" if s in ("Intact", "Fixed") else "Holed")
        taped.clear()
        if z in patch_job:
            j = patch_job[z]
            j["walk"] = min(j["walk"], LOCKER_WALK_S - STUCK_POP_S)   # the plate is on the floor next to the hole
            j["weld"] = 0.0
        if z in box_job:
            box_job[z]["prog"] = 0.0
        if st[z] == "Holed" and z not in PARTS and s != "Holed":
            will = rng.random(f"{key}.patch") < p["do_job"]
            if z == "EngineBay":
                box_job[z] = dict(will=will, ready=t + delay_s(f"{key}.pdelay"), prog=0.0, need=None, key=key)
            else:
                patch_job[z] = dict(will=will, ready=t + delay_s(f"{key}.pdelay"), walk=0.0, weld=0.0, held=False,
                                    plate=False)
                if pax_run and z in LEAK_ZONES and rng.random(f"{key}.bag") < BAG_PLUG_P:
                    plug[z] = [t + BAG_PLUG_AFTER_S, int(rng.random(f"{key}.bagowner") * n_pax) % n_pax, False]
        if z in FIRE_KEY and st[z] == "Holed" and z not in fire:
            if rng.random(f"{key}.fire") < cfg["FireChance." + FIRE_KEY[z]]:
                fire[z], spreads[z] = t, 0
                will = rng.random(f"{key}.dofire") < p["do_fire"]
                fire_job[z] = dict(will=will, ready=t + delay_s(f"{key}.fdelay", 0.5), prog=0.0)
        # F5.7: the first hold hit that leaves it Dented or Holed pops a tie-down point and frees the crate on it
        if z == "CargoHold" and cargo_idx and r.rail_pops < RAIL_MAX_POPS:
            r.rail_pops += 1
            cand = [i for i in cargo_idx if i not in freed]
            crate = cand[int(rng.random(f"{key}.rail") * len(cand)) % len(cand)] if cand else None
            if crate is not None:
                freed.add(crate)
            rail_jobs.append(dict(will=(not p.get("no_rail")) and rng.random(f"{key}.railjob") < p["do_job"],
                                  ready=t + delay_s(f"{key}.raildelay"), prog=0.0, crate=crate, done=False))

    def kick():
        """A felt kick (a rock hit or glancing blow): a stuck plate under 50 % welded pops off (F5.4), and every tape
        peels (F5.5, as built in F5d; the docking clamp clunk is not a kick)."""
        taped.clear()
        for j in patch_job.values():
            if j["walk"] >= LOCKER_WALK_S and not j["held"] and j["weld"] < 0.5:
                j["walk"] = LOCKER_WALK_S - STUCK_POP_S
                r.pops += 1

    def freed_kick(key, pdmg):
        for i in sorted(freed):
            if i not in freed_dmg and rng.random(f"{key}.freed{i}") < pdmg:
                freed_dmg.add(i)

    def leaking(z, t):
        """F5.9: Holed, not taped, no plate seated, not plugged (the ship is not docked inside this loop)."""
        if z not in LEAK_ZONES or st[z] != "Holed" or taped.get(z, -1) > t:
            return False
        j = patch_job.get(z)
        if j is not None and j["walk"] >= LOCKER_WALK_S:
            return False
        return not (z in plug and plug[z][0] <= t)

    def clock(name, every, delta, t):
        clocks[name] = clocks.get(name, 0) + 1
        if clocks[name] % int(every) == 0:
            r.mood_all += delta
            r.f5_all += delta
            return True
        return False

    flying = rng.random("dmg.fly") < p["fly_field"]
    r.flying = flying
    mode = p.get("mode", "cruise") if flying else "cruise"      # AUTO always flies the centre at cruise speed
    skill = p["pilot_skill"] if "pilot_skill" in p else PILOTS[p["pilot"]] * PILOT_THREAT_SCALE
    chase = flying and p.get("chase", False)
    pilot_helps = rng.random("dmg.pilothelps") < p["pilot_helps"]
    eva_will = rng.random("dmg.eva") < p["eva"]
    eva_misjudge = rng.random("dmg.evamisjudge") >= p["eva_judgement"]
    blowout = kind in PAX_KINDS and rng.random("dmg.blowout") < 0.5
    spotter = flying and players >= 3
    scrape_junk = OPT["windshield_fee"] > 0

    # The field: crossers at trapezoid-spread points, junk, drifter near misses
    rocks = []                    # (time, key, size or "junk")
    flen = field_len_s(mode)
    field_end = FIELD_START_S + flen
    if field_on:
        sizes = list(CROSSER_SIZES["solo" if players == 1 else "crew"]) * CROSSER_MULT
        sizes = [s for _, s in sorted((rng.random(f"dmg.size{i}"), s) for i, s in enumerate(sizes))]
        n = len(sizes)
        for k, size in enumerate(sizes):
            x = trapezoid_inv((k + rng.random(f"dmg.rock{k}.t")) / n)
            rocks.append((FIELD_START_S + flen * x, k, size))
        njunk = (rng.random("dmg.junk1") < cfg["Field.JunkChance"]) + (rng.random("dmg.junk2") <
                                                                         cfg["Field.JunkSecondChance"])
        for j in range(njunk):
            rocks.append((FIELD_START_S + flen * rng.random(f"dmg.junk{j}.t"), f"j{j}", "junk"))
        if F7A and F7A_OPT["weave"] != "off":
            # F7a.3: drifters near the straight path that only a +-15 m weave reaches (they count only while AUTO weaves)
            for sz, mean in WEAVE_DRIFTERS.items():
                for j in range(poisson(rng, f"dmg.wdrift{sz}", mean)):
                    rocks.append((FIELD_START_S + flen * rng.random(f"dmg.wdrift{sz}{j}.t"), f"w{sz}{j}", "w" + sz))
        rocks.sort(key=lambda q: q[0])
        dmean = DRIFTER_NEAR_MEAN * NEAR_SCALE + (CHASE_DRIFTER_NEAR if chase else 0.0)
        near_times = [FIELD_START_S + flen * rng.random(f"dmg.drift{i}.t")
                      for i in range(poisson(rng, "dmg.driftnear", dmean))]
    else:
        near_times = []
    last_damage_t = -1e9
    contacts = 0
    junk_on = 0

    cruise_end = CRUISE_S[kind]
    behind = 0.0                  # seconds behind the AUTO schedule when Cruise ends (UPayoutComponent::CheckLateArrival)
    if field_on and flying:
        cruise_end += leg_delta_s(mode)
        behind += leg_delta_s(mode)
    grace_per_hit = cfg.get("LateArrivalGracePerHitSeconds", 0.0)
    crawl_checked = False
    arrive = cruise_end + EVENTS_S[kind]
    manual = rng.random("dmg.manualdock") < p["manual_dock"]      # the back-in by hand (F7) / fly the docking (F3)
    if F7_DOCKING:
        backin_start = arrive + APPROACH_S + TURN_S               # the docker walks aft in the turnaround (AUTO flies)
        clamp = backin_start + (HANDOFF_S + p["backin_s"] if manual else STATION_WAIT_S + AUTO_BACKIN_S)
        eva_clamp = arrive + EVA_AFTER_ARRIVAL_S
    else:
        backin_start = clamp = eva_clamp = arrive + ARRIVAL_S
    outside = None                # [phase, remaining, job_zone]
    # F7a state
    cap_ms = cfg.get("Flight.EngineCapSpeedMs", F7A_OPT["cap_ms"])
    cough_iv = (cfg.get("Flight.CoughMinSeconds", F7A_OPT["cough"][0]), cfg.get("Flight.CoughMaxSeconds", F7A_OPT["cough"][1]))
    cap_from, next_cough, cap_owed, weave_since = None, 0.0, 0.0, None
    r.redline = flying and rng.random("dmg.redline") < p.get("redline", 0.0)
    bag_loose = [pax_run and rng.random(f"dmg.bagloose{j}") < p.get("loose_bag", 0.0) for j in range(len(pax.BAGS))]
    bag_dented = set()
    ri = 0
    t = 0
    while t < clamp:
        # 0. F7a.3: a Broken (sim Holed) or Dented pod makes AUTO weave
        pods = (st["ThrusterLeft"], st["ThrusterRight"])
        pod_w = "Holed" if "Holed" in pods else ("Dented" if "Dented" in pods else None)
        if F7A and pod_w:
            weave_since = t if weave_since is None else weave_since
            r.weave_s += (not flying) and t < field_end
        else:
            weave_since = None
        # 1. rocks this second
        while ri < len(rocks) and rocks[ri][0] < t + 1:
            tr, k, size = rocks[ri]
            ri += 1
            if size == "junk":
                r.junk += 1
                if not flying or rng.random(f"dmg.junk{k}.catch") < JUNK_CATCH_PILOT:
                    junk_on += 1                              # SetNoseJunk: a splat, no damage, no kick
                continue
            if size[0] == "w":                               # a drifter only a weaving AUTO (Broken pod) reaches
                if flying or pod_w != "Holed" or not F7A:
                    continue
                size, ph = size[1:], 1.0
                r.drift_hits += 1
            elif flying:
                ph = skill * SPEED_MULT[mode] * SHIP_HIT_SCALE[mode]
                if chase:
                    ph *= CHASE_MULT
                if spotter:
                    ph *= SPOTTER_MULT
                if st["Nose"] == "Holed":
                    ph *= BLIND_MULT
                if junk_on:
                    ph *= JUNK_MULT
                if st["Antenna"] == "Holed":
                    ph *= NO_RADAR_MULT
                elif st["Antenna"] == "Dented":
                    ph *= DENTED_RADAR_MULT
                for th in ("ThrusterLeft", "ThrusterRight"):
                    if st[th] == "Holed":
                        ph *= THRUSTER_MULT
                ph = min(ph, 0.95)
            else:
                ph = (HIT_P_AUTO[size] if isinstance(HIT_P_AUTO, dict) else HIT_P_AUTO) * SHIP_HIT_SCALE["cruise"]
                if F7A and pod_w and F7A_OPT["weave"] == "snapshot":
                    tab = WEAVE_CROSSER["before" if tr - weave_since < WEAVE_REAIM_S else "snapshot"][pod_w]
                    r.weave_dodged += ph * (1.0 - tab[size])
                    ph *= tab[size]
            if GUNNER_G and size in ("S", "M"):
                ph *= 1.0 - GUNNER_G * (1.0 - GUNNER_UNSHOOTABLE)
            if rng.random(f"dmg.rock{k}.hit") < ph:
                contacts += 1
                if tr - last_damage_t < cfg["Field.InvulnerableSeconds"]:
                    r.glance += 1                         # glancing blow: spent, a near-miss kick, no damage
                    kick()
                    near_times.append(tr)
                    if not flying:
                        behind += AUTO_LOST_S["glance"]
                    continue
                last_damage_t = tr
                u, acc, zone = rng.random(f"dmg.rock{k}.zone"), 0.0, ZONES[-1]
                for z in ZONES:
                    acc += ZONE_WEIGHTS[z]
                    if u < acc:
                        zone = z
                        break
                sev = severity(cfg, size, mode)
                r.field_hits += 1
                r.heavy += sev == "Heavy"
                if not flying:
                    behind += AUTO_LOST_S[sev]
                hit(zone, t, f"dmg.rock{k}", sev)
                kick()
                if sev == "Heavy":
                    freed_kick(f"dmg.rock{k}", FREED_HEAVY_DMG_P)
                if rng.random(f"dmg.rock{k}.rebound") < GLANCE_REBOUND:
                    contacts += 1
                    r.glance += 1
                    near_times.append(tr + 0.5)
                    if not flying:
                        behind += AUTO_LOST_S["glance"]
                if kind in CARGO_KINDS:
                    r.effects += ROCK_KICK_COST[sev]
                if kind in PAX_KINDS:
                    r.mood_all += cfg.get("Delta.RockHit" + ("Heavy" if sev == "Heavy" else ""), cfg["Delta.RockHit"])
                    lp = min(1.0, p["loose"] * OPT["loose_mult"] * (2 if sev == "Heavy" else 1))
                    for i in range(n_pax):
                        if rng.random(f"dmg.rock{k}.throw{i}") < lp:
                            r.mood_pax[i] += cfg["Delta.ThrownFromSeat"]
            else:
                near_p = (CHASE_NEAR_P if chase else NEAR_P_DODGE * NEAR_SCALE) if flying else NEAR_P_AUTO[size] * NEAR_SCALE
                if rng.random(f"dmg.rock{k}.near") < near_p:
                    near_times.append(tr)
        # crawl: decided once, when the field is behind you
        if p.get("crawl") and not crawl_checked and t >= field_end:
            crawl_checked = True
            if any(st[z] not in ("Intact", "Fixed") for z in ZONES):
                cruise_end += CRAWL_EXTRA_S
                clamp += CRAWL_EXTRA_S
                behind += CRAWL_EXTRA_S
        # slow down after the field, but only as far as the grace allows (no fee): free repair time
        if p.get("grace_crawl") and not crawl_checked and t >= field_end:
            crawl_checked = True
            if any(st[z] not in ("Intact", "Fixed") for z in ZONES):
                room = max(0, int(cfg["LateArrivalGraceSeconds"] + grace_per_hit * r.field_hits - behind) - 1)
                cruise_end += room
                clamp += room
                behind += room
        # 1b. F7a.4: the engine cap and the coughs (Flight and the docking approach), the catch-up once the box is reseated
        if F7A:
            capped = st["EngineBay"] == "Holed" or "EngineBay" in fire
            at_yoke = flying and (t < field_end or not pilot_helps)
            v_now = SPEED_MS[mode] if (flying and t < field_end) else SPEED_MS["cruise"]
            if t < cruise_end:
                r.capped_end = capped
            if capped and t < backin_start:
                red = r.redline and at_yoke
                if cap_from is None:
                    cap_from = t
                    lo, hi = F7A_OPT["cough_red"] if red else cough_iv
                    next_cough = t + lo + (hi - lo) * rng.random(f"dmg.cough{r.coughs}.first")
                x = 0.0
                if t < cruise_end:
                    r.cap_s += 1
                    x += max(0.0, 1.0 - min(v_now, cap_ms) / v_now)          # 1/6 s a second at 100 m/s vs 120
                if t >= next_cough:
                    r.coughs += 1
                    lo, hi = F7A_OPT["cough_red"] if red else cough_iv
                    next_cough = t + lo + (hi - lo) * rng.random(f"dmg.cough{r.coughs}.gap")
                    if t < cruise_end:
                        x += (cfg.get("Flight.CoughSpeedDipMs", F7A_OPT["dip_ms"])
                              * (F7A_OPT["dip_red_s"] if red else F7A_OPT["dip_s"]) / min(v_now, cap_ms))
                    for i in sorted(freed):
                        if i not in freed_dmg and rng.random(f"dmg.cough{r.coughs}.freed{i}") < COUGH_FREED_DMG_P:
                            freed_dmg.add(i)
                            r.cough_dmg.add(i)
                    if F7A_OPT["peel"]:
                        kick()
                    if pax_run:
                        dkey, dflt = COUGH_PAX[cough_pax_mode(cfg)]
                        dm = cfg.get(dkey, dflt)
                        lp = min(1.0, p["loose"] * OPT["loose_mult"])
                        for i in range(n_pax):
                            if rng.random(f"dmg.cough{r.coughs}.throw{i}") < lp:
                                r.mood_pax[i] += dm
                                r.cough_pax[i] += dm
                        for j, loose_j in enumerate(bag_loose):
                            if loose_j and j not in bag_dented and rng.random(f"dmg.cough{r.coughs}.bag{j}") < BAG_DENT_P_COUGH:
                                bag_dented.add(j)
                                dm = cfg.get("Delta.OwnBagDented", -8.0)
                                r.mood_pax[j % n_pax] += dm
                                r.cough_pax[j % n_pax] += dm
                if x > 0:
                    cruise_end += x
                    arrive += x
                    backin_start += x
                    clamp += x
                    eva_clamp += x
                    behind += x
                    r.cap_lost += x
                    cap_owed += x
            elif not capped:
                cap_from = None
                if F7A_OPT["catchup"] and cap_owed > 0 and at_yoke and field_end <= t < cruise_end:
                    g = min(cap_owed, SPEED_MS["full"] / SPEED_MS["cruise"] - 1.0)    # floor it: 0.67 s back a second
                    cap_owed -= g
                    cruise_end -= g
                    arrive -= g
                    backin_start -= g
                    clamp -= g
                    eva_clamp -= g
                    behind -= g
        # 2. fires spread
        for z in list(fire):
            if t - fire[z] >= (spreads[z] + 1) * cfg["FireSpreadSeconds"]:
                spreads[z] += 1
                nb = NEIGHBOURS[z]
                tgt = nb[min(int(rng.random(f"dmg.spread.{z}.{spreads[z]}") * len(nb)), len(nb) - 1)]
                hit(tgt, t, f"dmg.spread.{z}.{spreads[z]}")
        # 2b. (Should) an engine bay fire put out while the junction box is still Holed relights after 30 s (F5.6)
        for z in list(relight):
            if st[z] != "Holed":
                del relight[z]
            elif t >= relight[z] and z not in fire:
                del relight[z]
                fire[z], spreads[z] = t, 0
                r.relights += 1
                fire_job[z] = dict(will=fire_job[z]["will"], ready=t + 1, prog=0.0)
        # 3. tow?
        if hull() <= 0:
            r.towed = True
            break
        # 4. who can work this second
        in_field = flying and t < field_end
        pilot_busy = in_field or (flying and not pilot_helps)
        manual_arrival = arrive <= t < backin_start             # the docking approach: someone at the yoke if manual
        workers = players - (1 if pilot_busy else 0) - (1 if spotter and in_field else 0)
        if manual_arrival and not pilot_busy:
            workers -= 0.5                                     # half the time someone is flying the approach
        if F7_DOCKING and manual and t >= backin_start - TURN_S:
            workers -= 1                                       # the docker: walks aft in the turnaround, then backs in
        if outside is not None:
            workers -= 1
        workers = max(workers, 0.0)
        if kind in PAX_KINDS and t < cruise_end:
            workers *= (1.0 - p["service"])
        if blowout and cruise_end + BLOWOUT_BUSY[0] <= t < cruise_end + BLOWOUT_BUSY[1]:
            workers = 0.0
        # 5. inside work (F5): fires first (one person per extinguisher, two cans), then the junction box (quick), then
        #    one hole at a time on the one welder (cabin first on a passenger run, the hold first on cargo), then the
        #    popped rail, then spare hands tape whatever still leaks (only worth it where a leak costs moods)
        budget = workers

        def spend(u):
            used["ps"] += u if t < cruise_end else 0.0

        cans = EXTINGUISHERS
        for z in sorted(fire, key=lambda q: fire[q]):
            j = fire_job[z]
            if not j["will"] or t < j["ready"] or budget <= 0 or cans <= 0:
                continue
            cans -= 1
            use = min(1.0, budget)
            budget -= use
            spend(use)
            j["prog"] += use
            if j["prog"] >= FIRE_FETCH_S + FIRE_FOAM_S[FIRE_KEY[z]] - 1e-9:
                del fire[z]
                r.fires_out += 1
                r.ext_fee += OPT["ext_fee"]
                if pax_run and FIRE_KEY[z] == "Cabin" and rng.random(f"dmg.foam{r.fires_out}") < FOAM_PAX_P:
                    who = int(rng.random(f"dmg.foamwho{r.fires_out}") * n_pax) % n_pax
                    r.mood_pax[who] += mc["d_foam"]
                    r.f5_pax[who] += mc["d_foam"]
                if z == "EngineBay" and st[z] == "Holed":
                    relight[z] = t + FIRE_RELIGHT_S
        gate = {"field": field_end, "approach": cruise_end + EVENTS_S[kind]}.get(p.get("patch_after"), -1)
        j = box_job.get("EngineBay")
        if (j is not None and st["EngineBay"] == "Holed" and "EngineBay" not in fire and j["will"] and t >= j["ready"]
                and t >= gate and budget > 0 and not p.get("no_box")):
            if j["need"] is None:
                if p.get("box", "smack") == "wrench":
                    j["need"] = BOX_WRENCH_S
                else:
                    fails = 0
                    while rng.random(f"{j['key']}.smack{fails}") >= SMACK_P and fails < 30:
                        fails += 1
                    j["need"] = 1 + fails * SMACK_RETRY_S["solo" if workers < 2 else "crew"]
                r.box_s += j["need"]
            use = min(1.0, budget)
            budget -= use
            spend(use)
            j["prog"] += use
            if j["prog"] >= j["need"] - 1e-9:
                st["EngineBay"] = "Patched"
                del box_job["EngineBay"]
        order = (["CabinPort", "CabinStarboard", "Nose", "CargoHold"] if kind in PAX_KINDS
                 else ["CargoHold", "CabinPort", "CabinStarboard", "Nose"])
        ready_holes = [z for z in order if st[z] == "Holed" and z in patch_job and patch_job[z]["will"]
                       and t >= patch_job[z]["ready"] and z not in fire and t >= gate]
        active = None
        if not p.get("tape_only"):
            started = [z for z in ready_holes if patch_job[z]["plate"]]
            if started:
                active = started[0]
            elif ready_holes and tools["plates"] > 0:
                active = ready_holes[0]
            elif ready_holes:
                r.plate_short = True                     # a hole waits and the rack is empty
        if active is not None and budget > 0:
            j = patch_job[active]
            if not j["plate"]:
                j["plate"] = True
                tools["plates"] -= 1
            b = min(budget, 2.0)
            if j["walk"] < LOCKER_WALK_S:                # fetch the plate (and the welder) and carry it to the hole
                j["walk"] = min(LOCKER_WALK_S, j["walk"] + min(1.0, b))
            else:                                        # held square by two (10 s) or stuck and welded solo (22 s)
                if b >= 2.0:
                    rate = 1.0 / WELD_PAIR_S
                elif b >= 1.0:
                    rate = 1.0 / WELD_SOLO_S + (b - 1.0) * (1.0 / WELD_PAIR_S - 1.0 / WELD_SOLO_S)
                else:
                    rate = b / WELD_SOLO_S
                j["held"] = b >= 2.0
                j["weld"] += rate
                if j["weld"] >= 1.0 - 1e-9:
                    st[active] = "Patched"
                    del patch_job[active]
                    plug.pop(active, None)
                    r.welds += 1
            budget -= b
            spend(b)
        for rj in rail_jobs:
            if rj["done"] or not rj["will"] or t < rj["ready"] or t < gate or budget <= 0:
                continue
            use = min(1.0, budget)
            budget -= use
            spend(use)
            rj["prog"] += use
            if rj["prog"] >= RAIL_S - 1e-9:
                rj["done"] = True
                r.rails_fixed += 1
                freed.discard(rj["crate"])
        if pax_run or p.get("tape_only"):
            for z in ready_holes:
                if budget <= 0 or tools["tape"] <= 0:
                    break
                if z == active or not leaking(z, t):
                    continue
                need = TAPE_S + (2 if tools["roll"] else LOCKER_WALK_S)
                use = min(1.0, budget)
                budget -= use
                spend(use)
                tape_prog[z] = tape_prog.get(z, 0.0) + use
                if tape_prog[z] >= need - 1e-9:
                    taped[z] = t + TAPE_LASTS_S
                    tape_prog.pop(z)
                    tools["tape"] -= 1
                    tools["roll"] = True
                    r.tapes += 1

        # 6. outside work (one person on a tether, only after the field)
        def next_out_job():
            best = None
            for z in ZONES:
                s = st[z]
                if s == "Patched":
                    cand = (0, z, OUT_JOB_S["rivet"])
                elif s == "Holed" and z in PARTS:
                    cand = (1, z, OUT_JOB_S["part"])
                elif s == "Dented":
                    cand = (2, z, OUT_JOB_S["part"] if z in PARTS else OUT_JOB_S["dent"])
                else:
                    continue
                if best is None or cand[0] < best[0]:
                    best = cand
            if best is None and scrape_junk and junk_on:
                best = (3, "Junk", SCRAPE_S)
            return best

        left = eva_clamp - t
        if outside is None and eva_will and t >= field_end and not fire and players - (1 if pilot_busy else 0) >= 1:
            job = next_out_job()
            if job is not None and (eva_misjudge or left >= EVA_OUT_S + job[2] + EVA_IN_S):
                outside = ["out", EVA_OUT_S, None, 0.0]
        elif outside is not None:
            used["ps"] += 1.0 if t < cruise_end else 0.0
            ph_, rem, jz, need = outside
            if ph_ == "out":
                outside[1] -= 1
                if outside[1] <= 0:
                    outside[0] = "work"
            elif ph_ == "work":
                if jz is None:
                    job = next_out_job()
                    if job is None or left < job[2] + EVA_IN_S:
                        outside = ["in", EVA_IN_S, None, 0.0]
                    else:
                        outside[2], outside[3] = job[1], job[2]
                else:
                    outside[3] -= 1
                    if jz == "Junk":
                        if outside[3] <= 0:
                            junk_on -= 1
                            outside[2] = None
                    elif st[jz] == "Holed" and jz not in PARTS:
                        outside[2] = None                 # it popped again: patch it inside first
                    elif outside[3] <= 0:
                        st[jz] = "Fixed"
                        outside[2] = None
            elif ph_ == "in":
                outside[1] -= 1
                if outside[1] <= 0:
                    outside = None
        # 7. in-flight effects: the leak and fire mood clocks (F5.8, F5.9), a bag on a hole (once, its owner)
        for z in LEAK_ZONES:
            if leaking(z, t):
                r.leak_s += 1
                if pax_run and clock("leak." + z, mc["leak"], mc["d_leak"], t):
                    r.mood_leak -= mc["d_leak"]
            if pax_run and z in plug and plug[z][0] <= t and not plug[z][2] and st[z] == "Holed":
                plug[z][2] = True
                r.mood_pax[plug[z][1]] += mc["d_bag"]
                r.f5_pax[plug[z][1]] += mc["d_bag"]
        if pax_run:
            for z in fire:
                every = mc["cabin"] if FIRE_KEY[z] == "Cabin" else mc["engine"]
                if clock("fire." + z, every, mc["d_fire"], t):
                    r.mood_fire -= mc["d_fire"]
        # skip quiet seconds
        t += 1
        quiet = (not fire and outside is None and all(st[z] in ("Intact", "Fixed") for z in ZONES)
                 and not (scrape_junk and junk_on)
                 and not any(rj["will"] and not rj["done"] and rj["crate"] in freed for rj in rail_jobs))
        if quiet and ri < len(rocks):
            t = max(t, int(rocks[ri][0]))
        elif quiet and ri >= len(rocks) and not p.get("crawl"):
            break

    # Late arrival (UPayoutComponent::CheckLateArrival): only on a leg whose field woke; the AUTO schedule plus the
    # grace plus LateArrivalGracePerHitSeconds per damaging field hit (HitsLight + HitsHeavy; glancing blows, fire spread
    # and the docking bump do not count)
    r.behind_s = behind                                        # behind the AUTO schedule when the leg ends (D20)
    r.allowed_s = cfg["LateArrivalGraceSeconds"] + grace_per_hit * r.field_hits

    # Near misses and "What a ride!" (passenger moods; cargo has nobody to scare)
    near_times.sort()
    counted, last = 0, -1e9
    for tn in near_times:
        if tn - last >= NEAR_COOLDOWN_S:
            counted += 1
            last = tn
    r.near = counted
    r.near_mood = min(counted, int(cfg["Field.NearMissMoodCap"]))
    r.ride = (field_on and OPT["ride"] and contacts == 0 and counted >= cfg["Field.ThrillRideMinNearMisses"]
              and not r.towed)
    if kind in PAX_KINDS:
        r.mood_all += cfg["Delta.NearMiss"] * r.near_mood + (cfg["Delta.ThrillRide"] if r.ride else 0.0)

    def auto_backin(key):
        """Unmanned AUTO back-in (F7D.5a): attempts until clean, a hard dock or the third strike (BERTH REFUSED).
        Returns the seconds it took. Each attempt's odds come from the zone states at its start."""
        r.dock_auto = True
        took = AUTO_BACKIN_S
        for k in range(int(cfg.get("Docking.AutoMaxStrikes", AUTO_ODDS["strikes"]))):
            miss, bump, heavy = auto_odds(cfg, st)
            u = rng.random(f"{key}.try{k}")
            if u >= miss + bump:
                return took                                    # clean contact
            if u < bump:                                       # a hard dock: the bump's hit and kick, no fee, latched
                r.bumps += 1
                r.bump = True
                hk = f"{key}.bump{k}"
                sev = "Heavy" if rng.random(hk + ".sev") < heavy else "Light"
                broken = [z for z in ("ThrusterLeft", "ThrusterRight") if st[z] == "Holed"]
                if rng.random(hk + ".zone") < BUMP_ENGINE_P:
                    z = "EngineBay"
                elif broken:
                    z = broken[0]                              # a Broken pod takes every pod hit (the ship sags)
                else:
                    z = "ThrusterLeft" if rng.random(hk + ".side") < 0.5 else "ThrusterRight"
                hit(z, clamp, hk, sev)                         # a fire it starts burns at the clamps: no time to fight
                r.effects += KICK_COST[kind]
                return took - AUTO_BACKIN_S + AUTO_HARD_S[sev] + AUTO_RELATCH_S
            r.goarounds += 1                                   # a miss: wave-off, a strike, go around
            took += cfg.get("Docking.GoAroundSeconds", AUTO_ODDS["goaround_s"]) + AUTO_BACKIN_S
        r.failed = True                                        # the third strike: BERTH REFUSED
        r.goarounds -= 1                                       # the last miss is not flown round
        return took

    # Docking (F7)
    if not r.towed:
        r.arrival_s = clamp - arrive
        if manual and not F7_DOCKING:
            pb = p["bump"]
            if st["Nose"] == "Holed":
                pb *= 1.5
            if st["ThrusterLeft"] == "Holed" or st["ThrusterRight"] == "Holed":
                pb *= 1.3
            if rng.random("dmg.bump") < min(pb, 1.0):
                r.bump = True
                r.bumps = 1
                hit("Nose", clamp, "dmg.bumphit")
                r.dock_fee += cfg["DockingBumpFee"]
                r.effects += KICK_COST[kind]
        elif manual:
            # F7D.6: a broken pod drifts the back-in, a broken engine bay (or the junction box) coughs the RCS, a broken
            # antenna kills the RANGE and CLOSING dials. Thruster / antenna "Holed" = Broken in this sim. GUESSES.
            pb = p["bump"]
            pb *= max({"Holed": 1.5, "Dented": 1.2}.get(st[z], 1.0) for z in ("ThrusterLeft", "ThrusterRight"))
            pb *= 1.3 if st["EngineBay"] == "Holed" else 1.0
            pb *= {"Holed": 1.3, "Dented": 1.1}.get(st["Antenna"], 1.0)
            spent = HANDOFF_S + p["backin_s"]
            while rng.random("dmg.bump" if r.bumps == 0 else f"dmg.bump{r.bumps}") < min(
                    pb * RETRY_BUMP_MULT ** r.bumps, 1.0):
                r.bumps += 1
                r.bump = True
                key = "dmg.bumphit" if r.bumps == 1 else f"dmg.bumphit{r.bumps}"
                sev = "Heavy" if rng.random(key + ".sev") < p.get("bump_heavy", 0.0) else "Light"
                if rng.random(key + ".zone") < BUMP_ENGINE_P:
                    z = "EngineBay"
                else:
                    z = "ThrusterLeft" if rng.random(key + ".side") < 0.5 else "ThrusterRight"
                burning = z in fire
                hit(z, clamp, key, sev)
                if z in fire and not burning and rng.random(key + ".putout") < p["do_fire"]:
                    del fire[z]                                # put out in the bounce and the second try
                r.dock_fee += cfg["DockingBumpFee"]
                r.effects += KICK_COST[kind]
                spent += BUMP_RETRY_S
                if spent > MANUAL_WINDOW_S:                    # no clean contact in 90 s: AUTO takes over (its tries)
                    spent += auto_backin("dmg.fallback")
                    break
            r.arrival_s += spent - (HANDOFF_S + p["backin_s"])
        else:
            r.arrival_s += auto_backin("dmg.auto") - AUTO_BACKIN_S
        # F5.7: a crate freed by a popped tie-down and not strapped again meets the docking brake loose
        freed_kick("dmg.brake", FREED_BUMP_DMG_P if r.bump else FREED_BRAKE_DMG_P)
        r.repair = sum(price(cfg, z, st[z]) for z in ZONES) + sum(cfg[f"RepairPrice.{z}.OnFire"] for z in fire)
        r.junk_left = junk_on
        r.repair += OPT["windshield_fee"] * junk_on
    else:
        r.repair = cfg["TowFee"]
        r.dock_fee = 0.0
    # Late arrival (UPayoutComponent::CheckLateArrival): the leg's check (a field leg) as built, then F7's go-around
    # hook: at the contact each AUTO go-around adds Docking.GoAroundSeconds to the time behind the AUTO schedule and the
    # fee (once a mission) is checked again on any run. Time spent docking by hand never counts. The grace is the same
    # 20 s + 5 s per damaging field hit (glancing blows, fire spread and docking bumps do not count).
    late = field_on and behind > r.allowed_s
    if F7_DOCKING and not r.towed and not r.failed and r.goarounds:
        # the leg's time behind is taken at Cruise end in whole seconds (FloorToDouble, 1d3c3f7)
        over = (math.floor(max(0.0, behind)) if field_on else 0.0) + r.goarounds * cfg.get("Docking.GoAroundSeconds", AUTO_ODDS["goaround_s"])
        r.behind_dock = over
        r.late_dock = over > r.allowed_s and not late
        late = late or over > r.allowed_s
    if late and OPT["late_fee"] and not p.get("no_late_fee"):
        r.late_arrival = cfg["LateArrivalFee"]
    r.hull = max(0.0, hull())
    r.states = dict(st)
    r.fires = len(fire)
    for i in freed_dmg:
        c = crates[i]
        pay = cargo.pay_of(cfg, c.type) * (cfg["LatePayMultiplier"] if c.late else 1.0)
        r.effects += round(pay * (1 - cfg["DamagedPayMultiplier"]))
    for i in r.cough_dmg:
        c = crates[i]
        pay = cargo.pay_of(cfg, c.type) * (cfg["LatePayMultiplier"] if c.late else 1.0)
        r.cough_cost += round(pay * (1 - cfg["DamagedPayMultiplier"]))
    r.freed = len(freed) + sum(rj["done"] for rj in rail_jobs if rj["crate"] is not None)
    r.freed_dmg = len(freed_dmg)
    if kind in PAX_KINDS:
        r.effects += used["ps"] * SERVICE_COST_PER_PS
    if r.failed:
        # BERTH REFUSED (F7D.5b): everything aboard is returned to sender with its existing fine: each crate aboard its
        # ForfeitFee x UndeliveredFeeMultiplier, each bag its ForfeitFee, each passenger LeftAtGateFee (proposal: the
        # spec refunds fares only; without it a refused passenger run can beat a TOWED one, rule D5b)
        um = cfg["UndeliveredFeeMultiplier"]
        if kind in CARGO_KINDS and crates:
            r.refuse_fine += sum(cfg["ForfeitFee." + c.type] * um for c in crates if c.outcome == "delivered")
        if kind in PAX_KINDS:
            r.refuse_fine += sum(cfg["ForfeitFee." + b] for b in pax.BAGS[:n_pax])
            r.refuse_fine += n_pax * cfg.get("Docking.RefusedPassengerFee", cfg["LeftAtGateFee"])
    r.total = r.repair + r.dock_fee + r.late_arrival + r.effects + r.ext_fee + r.refuse_fine
    return r


def mood_money(cfg, base, d, without_f5=False, without_cough=False):
    """Fare change from the field's and the F5 repairs' mood deltas (Cruise, before Shore Leave's clamp), per passenger,
    in bands. without_f5: leave out the leak, smoke, bag-plug and foam deltas (to price them on their own)."""
    if not base.moods:
        return 0.0
    F = pax.fare(cfg)
    delta = 0.0
    for i, (pre, fin) in enumerate(base.moods):
        dm = d.mood_all + d.mood_pax[i]
        if without_f5:
            dm -= d.f5_all + d.f5_pax[i]
        if without_cough:
            dm -= d.cough_pax[i]
        if dm == 0:
            continue
        new = fin + dm if pre is None else fin - pax.clamp(pre) + pax.clamp(pre + dm)
        delta += round(F * pax.mult(cfg, pax.clamp(new))) - round(F * pax.mult(cfg, pax.clamp(fin)))
    return -delta


# ---------------------------------------------------------------------------------------------------------------------
class Row:
    __slots__ = ("net", "stamp", "base_net", "dmg")


def restamp(cfg, base, dmg, best, hazard=0.0):
    """Gibby's stamp after the damage lines. A base run that was blocked from EXEMPLARY (something lost or left)
    stays blocked; a TOWED run can never be EXEMPLARY. Hazard pay (a leg with a field) is contract pay: it is in the
    run's best possible net too."""
    net = base.net + hazard - dmg.total
    if dmg.failed:                                             # waved off at the station: no delivery pay, no fares
        bon = sum(base.bonuses.values()) if isinstance(base.bonuses, dict) else base.bonuses
        net = base.net - base.pay - bon + hazard - dmg.total        # hazard pay for the field leg is still paid
    ratio = net / (best + hazard)
    blocked = base.net >= 0 and base.ratio >= cfg["RatingExemplaryRatio"] and base.stamp != "EXEMPLARY"
    if net >= 0 and ratio >= cfg["RatingExemplaryRatio"] and not blocked and not dmg.towed and not dmg.failed:
        s = "EXEMPLARY"
    elif net >= 0 and ratio >= cfg["RatingAdequateRatio"]:
        s = "ADEQUATE"
    else:
        s = "SEE ME"
    row = Row()
    row.net, row.stamp, row.base_net, row.dmg = net, s, base.net, dmg
    return row


BASE_CACHE = {}


def base_runs(cfg, kind, prof_name, players, runs, seed):
    key = (kind, prof_name, players, runs, seed)
    if key not in BASE_CACHE:
        if kind == "cargo":
            bills, outs = cargo.run_many(cfg, cargo.PROFILES[prof_name], players, runs, seed, False)
            BASE_CACHE[key] = (bills, [o.crates for o in outs])
        else:
            bills = pax.run_many(cfg, pax.PROFILES[prof_name], players, runs, seed, False)
            BASE_CACHE[key] = (bills, [None] * len(bills))
    return BASE_CACHE[key]


def run_layer(cfg, kind, base_prof, dmg_p, players, runs, seed, field_chance=1.0):
    bills, crates = base_runs(cfg, kind, base_prof, players, runs, seed)
    best = cargo.best_possible_net(cfg) if kind == "cargo" else pax.best_possible_net(cfg)
    rows = []
    for i, (b, cr) in enumerate(zip(bills, crates)):
        rng = cargo.Dice(seed * 1_000_003 + i)
        field_on = rng.random("dmg.fieldon") < field_chance
        n_pax = len(getattr(b, "moods", None) or [])
        d = damage_run(cfg, dmg_p, players, rng, kind, cr, field_on, n_pax)
        if kind == "passenger":
            d.mood_cost = mood_money(cfg, b, d)
            d.mood_f5 = d.mood_cost - mood_money(cfg, b, d, without_f5=True)
            d.cough_mood = d.mood_cost - mood_money(cfg, b, d, without_cough=True)
            d.cough_cost += d.cough_mood
            d.effects += d.mood_cost
            d.total += d.mood_cost
        rows.append(restamp(cfg, b, d, best, cfg.get("Field.HazardPay", 0.0) if field_on else 0.0))
    return rows


def summ(rows):
    n = len(rows)
    nets = [r.net for r in rows]
    base = [r.base_net for r in rows]
    m = lambda f: statistics.mean(f(r.dmg) for r in rows)  # noqa: E731
    return dict(
        base_mean=statistics.mean(base), base_loss=sum(x < 0 for x in base) / n,
        mean=statistics.mean(nets), p10=cargo.pct(nets, 0.1), p50=cargo.pct(nets, 0.5), p90=cargo.pct(nets, 0.9),
        loss=sum(x < 0 for x in nets) / n,
        dmg=m(lambda d: d.total), repair=m(lambda d: d.repair), dock=m(lambda d: d.dock_fee),
        eff=m(lambda d: d.effects), mood=m(lambda d: d.mood_cost), late=m(lambda d: d.late_arrival),
        dmg_p90=cargo.pct([r.dmg.total for r in rows], 0.9),
        hits=m(lambda d: d.hits), fhits=m(lambda d: d.field_hits), heavy=m(lambda d: d.heavy),
        glance=m(lambda d: d.glance), near=m(lambda d: d.near), near_mood=m(lambda d: d.near_mood),
        ride=m(lambda d: d.ride), junk=m(lambda d: d.junk), junk_left=m(lambda d: d.junk_left),
        tow=sum(r.dmg.towed for r in rows) / n, bump=sum(r.dmg.bump for r in rows) / n,
        late_share=sum(r.dmg.late_arrival > 0 for r in rows) / n,
        late_margin=min(r.dmg.allowed_s - r.dmg.behind_s for r in rows),
        behind_max=max(r.dmg.behind_s for r in rows),
        hull=m(lambda d: d.hull), hull_min=min(r.dmg.hull for r in rows),
        max_untowed_repair=max((r.dmg.repair for r in rows if not r.dmg.towed), default=0.0),
        stamps={s: sum(r.stamp == s for r in rows) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")},
        welds=m(lambda d: d.welds), welds_max=max(r.dmg.welds for r in rows),
        plate_short=sum(r.dmg.plate_short for r in rows) / n, tapes=m(lambda d: d.tapes),
        leak_s=m(lambda d: d.leak_s), mood_leak=m(lambda d: d.mood_leak), mood_fire=m(lambda d: d.mood_fire),
        mood_f5=m(lambda d: d.mood_f5), fires_out=m(lambda d: d.fires_out), relights=m(lambda d: d.relights),
        pops=m(lambda d: d.pops), rail_pops=m(lambda d: d.rail_pops), freed=m(lambda d: d.freed),
        freed_dmg=m(lambda d: d.freed_dmg), rails_fixed=m(lambda d: d.rails_fixed), ext_fee=m(lambda d: d.ext_fee),
        bumps=m(lambda d: d.bumps), dock_auto=sum(r.dmg.dock_auto for r in rows) / n,
        failed=sum(r.dmg.failed for r in rows) / n, goarounds=m(lambda d: d.goarounds),
        late_dock=sum(r.dmg.late_dock for r in rows) / n,
        late_hand_clean=sum(r.dmg.late_arrival > 0 and not r.dmg.dock_auto and r.dmg.bumps == 0 for r in rows) / n,
        arrival=statistics.mean([r.dmg.arrival_s for r in rows if not r.dmg.towed] or [0.0]))


def base_stamps(cfg, kind, prof, players, runs, seed):
    bills, _ = base_runs(cfg, kind, prof, players, runs, seed)
    n = len(bills)
    return {s: sum(b.stamp == s for b in bills) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")}


def fmt(name, s, w=44):
    st = s["stamps"]
    return (f"{name:<{w}} {s['base_mean']:>6.0f} {s['dmg']:>6.0f} {s['mean']:>6.0f} {s['p10']:>6.0f} "
            f"{s['base_loss']*100:>5.1f}% {s['loss']*100:>5.1f}% {st['EXEMPLARY']*100:>5.1f}% {st['ADEQUATE']*100:>5.1f}% "
            f"{st['SEE ME']*100:>5.1f}% {s['hits']:>5.2f} {s['tow']*100:>5.2f}%")


HDR = "  base    dmg    net    p10  loss0  loss   EXEMP  ADEQ   SEEME  hits   towed"


def paired_rows(cfg, kind, players, runs, seed, fc, over_a, over_b):
    pa = dict(PROFILES["clean"]); pa.update(over_a)
    pb = dict(PROFILES["clean"]); pb.update(over_b)
    return (run_layer(cfg, kind, "clean", pa, players, runs, seed, fc),
            run_layer(cfg, kind, "clean", pb, players, runs, seed, fc))


# ---------------------------------------------------------------------------------------------------------------------
def static_rules(cfg, ck):
    hull_zones = [z for z in ZONES if z not in PARTS]
    ok = all(price(cfg, z, "Dented") < cfg[f"RepairPrice.{z}.Patched"] < price(cfg, z, "Holed") for z in hull_zones)
    ok = ok and all(price(cfg, z, "Dented") < price(cfg, z, "Holed") for z in PARTS)
    ok = ok and all(cfg[f"RepairPrice.{z}.Fixed"] == 0 for z in ZONES)
    ck.check("D1 Dented < Patched < Holed (Broken) for every zone; Fixed = 0", ok,
             "; ".join(f"{z} {price(cfg, z, 'Dented'):.0f}/{cfg.get(f'RepairPrice.{z}.Patched', 0):.0f}/"
                       f"{price(cfg, z, 'Holed'):.0f}" for z in ZONES))
    save = {z: price(cfg, z, "Holed") - cfg[f"RepairPrice.{z}.Patched"] for z in hull_zones}
    ck.check("D2 an inside patch saves >= 200 on every hull zone (about 10 s for two)", min(save.values()) >= 200,
             f"smallest saving {min(save.values()):.0f} ({min(save, key=save.get)})")
    rivet = {z: cfg[f"RepairPrice.{z}.Patched"] for z in hull_zones}
    ck.check("D2b an outside rivet saves >= 150 on every patched hull zone", min(rivet.values()) >= 150,
             f"smallest {min(rivet.values()):.0f}")
    if "LostToolValue.HullPlate" in cfg:
        # F6b: a plate let go outside drifts off. Fumbling one and fetching a second from the rack must still pay, and the
        # rivet gun is the outside welder: losing it costs less than the welder (the zones it leaves cost less).
        lt = {k: cfg[f"LostToolValue.{k}"] for k in ("Mallet", "RivetGun", "Scraper", "PryBar", "HullPlate")}
        ck.check("D2c F6b tools: a lost hull plate < the smallest rivet saving; rivet gun < welder; mallet, pry bar and "
                 "scraper no more than the wrench", lt["HullPlate"] < min(rivet.values())
                 and lt["RivetGun"] < cfg["LostToolValue.Welder"]
                 and max(lt["Mallet"], lt["PryBar"], lt["Scraper"]) <= cfg["LostToolValue.Wrench"],
                 f"plate {lt['HullPlate']:.0f} vs {min(rivet.values()):.0f}; rivet gun {lt['RivetGun']:.0f} vs welder "
                 f"{cfg['LostToolValue.Welder']:.0f}; mallet {lt['Mallet']:.0f}, pry bar {lt['PryBar']:.0f}, scraper "
                 f"{lt['Scraper']:.0f} vs wrench {cfg['LostToolValue.Wrench']:.0f}")
    worst = sum(loss(cfg, z, "Holed") for z in ZONES)
    ok = worst == cfg["HullMax"] and all(
        loss(cfg, z, "Dented") < cfg[f"HullLoss.{z}.Patched"] < loss(cfg, z, "Holed") for z in hull_zones)
    ck.check("D3 hull: every zone at its worst = HullMax exactly; Dented < Patched < Holed", ok,
             f"sum of worst states {worst:.0f} of {cfg['HullMax']:.0f}")
    mb = max_repair_bill(cfg)
    ck.check("D4 tow fee above the largest possible repair bill (every zone worst + every fire)", cfg["TowFee"] > mb,
             f"tow {cfg['TowFee']:.0f} vs max bill {mb:.0f}")
    # D5 (F7, replaces "a bump costs more than the AUTO fee"): a clumsy docker (one bump every dock, Heavy 1 in 5, the
    # fire fought in the bounce) must never be better off leaving the back-in to AUTO on a healthy ship.
    healthy = {z: "Intact" for z in ZONES}
    miss, bump, heavy = auto_odds(cfg, healthy)
    ref, hd, go = refusal_odds(miss, bump, int(cfg.get("Docking.AutoMaxStrikes", AUTO_ODDS["strikes"])))
    late_p = sum(miss ** k * (1 - miss) for k in range(2, 3)) if 2 * cfg.get("Docking.GoAroundSeconds", 20) > \
        cfg["LateArrivalGraceSeconds"] else 0.0                 # two go-arounds then a contact: late
    light_d = BUMP_ENGINE_P * price(cfg, "EngineBay", "Dented") + (1 - BUMP_ENGINE_P) * price(cfg, "ThrusterLeft", "Dented")
    heavy_d = BUMP_ENGINE_P * price(cfg, "EngineBay", "Holed") + (1 - BUMP_ENGINE_P) * price(cfg, "ThrusterLeft", "Holed")
    heavy_fire = BUMP_ENGINE_P * cfg["FireChance.EngineBay"] * cfg["RepairPrice.EngineBay.OnFire"]
    pay_c = sum(cargo.pay_of(cfg, t) for t in cargo.CRATES)
    swing = {"cargo": pay_c + cfg["ByTheBookBonus"] + cfg["QuickTurnaroundBonus"]
             + sum(cfg["ForfeitFee." + t] for t in cargo.CRATES) * cfg["UndeliveredFeeMultiplier"],
             "passenger": len(pax.BAGS) * cfg["Fare"] + sum(cfg["ForfeitFee." + b] for b in pax.BAGS)
             + len(pax.BAGS) * cfg.get("Docking.RefusedPassengerFee", cfg["LeftAtGateFee"])}
    if F7_DOCKING:
        rows5 = []
        ok5 = True
        for kd in ("cargo", "passenger"):
            auto_c = hd * ((1 - heavy) * light_d + heavy * (heavy_d + heavy_fire) + KICK_COST[kd]) + ref * swing[kd] \
                + late_p * cfg["LateArrivalFee"]
            man_c = cfg["DockingBumpFee"] + 0.8 * light_d + 0.2 * heavy_d + KICK_COST[kd]
            ok5 = ok5 and auto_c >= man_c
            rows5.append(f"{kd}: AUTO {auto_c:.0f} vs one manual bump {man_c:.0f}")
        ck.check("D5 a clumsy docker (one bump every dock, Heavy 1 in 5) is never better off leaving the back-in to AUTO "
                 "(healthy ship, expected cost)", ok5,
                 f"AUTO: miss {miss:.2f}, bump {bump:.2f}, Heavy {heavy:.2f} -> hard dock {hd*100:.0f}%, refused "
                 f"{ref*100:.1f}%; bump fee {cfg['DockingBumpFee']:.0f}; " + "; ".join(rows5))
        # D5b: a refused berth is worse than a TOWED run (the contract's pay and the fines vs the tow fee)
        ck.check("D5b BERTH REFUSED is worse than TOWED (lost pay + returned-to-sender fines > tow fee) on every run "
                 "type, with the contract paid in full", min(swing.values()) > cfg["TowFee"],
                 ", ".join(f"{k} {v:.0f}" for k, v in swing.items()) + f" vs tow {cfg['TowFee']:.0f}")
        # D5c: the refusal odds keep the spec's feel (F7D.5a): healthy < 2 %, antenna Broken alone < 5 %, wrecked <= 1 in 8
        cases = {"healthy": {}, "antenna Broken": {"Antenna": "Holed"},
                 "antenna + one pod Broken": {"Antenna": "Holed", "ThrusterLeft": "Holed"},
                 "wrecked": {"Antenna": "Holed", "ThrusterLeft": "Holed", "ThrusterRight": "Holed", "EngineBay": "Holed"}}
        rr = {}
        for name, ch in cases.items():
            stt = dict(healthy, **ch)
            m_, b_, _ = auto_odds(cfg, stt)
            rr[name] = refusal_odds(m_, b_)[0]
        ck.check("D5c refusal odds: healthy < 2%, antenna Broken alone < 5%, wrecked <= 12.5% (solo is never ruined by "
                 "a healthy AUTO dock)", rr["healthy"] < 0.02 and rr["antenna Broken"] < 0.05 and rr["wrecked"] <= 0.125,
                 ", ".join(f"{k} {v*100:.1f}%" for k, v in rr.items()))
    else:
        ck.check("D5 a docking bump costs more than paying for AUTO docking, whatever the nose state",
                 cfg["DockingBumpFee"] > cfg["AssistedDockingFee"] or cfg["AssistedDockingFee"] == 0,
                 f"bump {cfg['DockingBumpFee']:.0f} vs AUTO {cfg['AssistedDockingFee']:.0f}")
    ck.check("D5b late arrival is a nudge (<= launch slot fee x1, < any patch saving)",
             cfg["LateArrivalFee"] <= cfg["PreflightChecksLateFee"] and cfg["LateArrivalFee"] < min(save.values()),
             f"{cfg['LateArrivalFee']:.0f}")
    built = {"TapeHoldSeconds": TAPE_S, "TapeLastsSeconds": TAPE_LASTS_S, "BoxReseatSeconds": BOX_WRENCH_S - LOCKER_WALK_S - 1,
             "SmackWorkChance": SMACK_P, "SmackLockoutSeconds": SMACK_LOCKOUT_S, "FireRelightSeconds": FIRE_RELIGHT_S,
             "RailBoltSeconds": RAIL_S - LOCKER_WALK_S - 2 - 1.5, "WeldSecondsHeld": WELD_PAIR_S,
             "WeldSecondsStuck": WELD_SOLO_S - 2, "TackedFraction": 0.5, "FoamSecondsCabin": FIRE_FOAM_S["Cabin"],
             "FoamSecondsEngineBay": FIRE_FOAM_S["EngineBay"]}
    off = {k: (cfg.get(k), v) for k, v in built.items() if cfg.get(k) is not None and abs(cfg[k] - v) > 1e-9}
    missing = [k for k in built if k not in cfg]
    ck.check("D27 the sim's F5 job times match the built FShipRepairTuning rows in the CSV", not off and not missing,
             "; ".join([f"{k} CSV {a} vs sim {b}" for k, (a, b) in off.items()] + [f"{k} has no row" for k in missing])
             or f"all {len(built)} match")
    after = cfg["Field.CruiseSecondsWithField"] - (FIELD_START_S + field_len_s("cruise")) + ARRIVAL_S
    trip = EVA_OUT_S + EVA_IN_S + OUT_JOB_S["rivet"]
    ck.check("D16a a 90 s cargo Cruise leaves room after the field (10-30 s) for one EVA trip before the clamps",
             after >= trip, f"{after:.0f} s from the field's end to the clamps vs one trip (out, one rivet, in) {trip} s")


def main():
    global CROSSER_MULT, HIT_P_AUTO, PILOT_THREAT_SCALE, NEAR_SCALE, RAIL_MAX_POPS, F7_DOCKING, F7A
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=10000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--field-chance", type=float, default=1.0, help="share of runs with an asteroid field")
    ap.add_argument("--cargo-cruise", type=float, default=None,
                    help="cargo Cruise length in s with a field (default: the CSV's Field.CruiseSecondsWithField)")
    ap.add_argument("--no-late-fee", action="store_true", help="F4 before F7: no late arrival fee for crawling")
    ap.add_argument("--no-ride", action="store_true", help="leave out the 'What a ride!' +5 (a Should)")
    ap.add_argument("--windshield-fee", type=float, default=0.0, help="per junk piece left on at the clamps")
    ap.add_argument("--loose-mult", type=float, default=1.0,
                    help="x the share of passengers unbelted or standing when a rock hits (sensitivity)")
    ap.add_argument("--auto-uniform", type=float, default=0.0,
                    help="AUTO contact chance for every crosser size (0.5 = the F4.13 model); 0 = the calibrated split")
    ap.add_argument("--pilot-scale", type=float, default=None,
                    help=f"x the pilot hit chances (default {PILOT_THREAT_SCALE}; 1.0 = the F4.13 guesses)")
    ap.add_argument("--near-scale", type=float, default=None,
                    help=f"x every near-miss chance (default {NEAR_SCALE}; 1.0 = the F4.13 geometry)")
    ap.add_argument("--rail-pops", type=int, default=None, help="tie-down points a run can pop (1 Must, 3 Should)")
    ap.add_argument("--old-docking", action="store_true",
                    help="the F3 arrival (12 s automatic docking, the bump hits the nose) instead of the F7 docking station")
    ap.add_argument("--old-ship", action="store_true",
                    help="the 15 m capsule (hit chances x1, the F4.3 zone shares) instead of the 26 m ship")
    ap.add_argument("--zone-shares", default="", help="e.g. Nose=0.25,Antenna=0.15,... (the F4.9 soak histogram)")
    ap.add_argument("--no-f7a", action="store_true", help="before F7a: damage does not change flying (no cap, coughs, weave)")
    ap.add_argument("--engine-cap", type=float, default=None, help="F7a engine cap m/s (default: Flight.EngineCapSpeedMs)")
    ap.add_argument("--cough-pax", choices=("kick", "sway"), default=None, help="F7a: a cough's passenger impulse")
    ap.add_argument("--cough-peels", action="store_true", help="F7a: a cough is a felt kick (peels tape, pops plates)")
    ap.add_argument("--weave", choices=("built", "snapshot", "off"), default=None,
                    help="F7a: the built path-change re-aim (built), the old velocity snapshot (snapshot), or no weave")
    ap.add_argument("--dip-on-speed", action="store_true", help="F7a: a cough cuts the speed itself (80 m), not the target")
    ap.add_argument("--no-catchup", action="store_true", help="F7a: a pilot does not floor it after the reseat")
    ap.add_argument("--m3", default=os.path.join(HERE, "..", "..", "Data", "Milestone3_Economy.csv"))
    ap.add_argument("--m4", default=os.path.join(HERE, "..", "..", "Data", "Milestone4_Passengers.csv"))
    ap.add_argument("--csv", default=os.path.join(HERE, "..", "..", "Data", "Milestone4F_Damage.csv"))
    args = ap.parse_args()
    cfg = load_all(args.m3, args.m4, args.csv)
    if args.auto_uniform > 0:
        HIT_P_AUTO = args.auto_uniform
    if args.pilot_scale is not None:
        PILOT_THREAT_SCALE = args.pilot_scale
    if args.near_scale is not None:
        NEAR_SCALE = args.near_scale
    if args.rail_pops is not None:
        RAIL_MAX_POPS = args.rail_pops
    CRUISE_S["cargo"] = int(args.cargo_cruise if args.cargo_cruise is not None else cfg["Field.CruiseSecondsWithField"])
    CRUISE_S["passenger"] = int(max(cfg["CruiseSeconds.Passenger"], cfg["Field.CruiseSecondsWithField"]))
    CROSSER_SIZES["crew"] = CROSSER_SIZES["crew"][:int(cfg["Field.CrosserCount"])]
    CROSSER_SIZES["solo"] = CROSSER_SIZES["solo"][:int(cfg["Field.CrosserCountSolo"])]
    OPT.update(late_fee=not args.no_late_fee, ride=not args.no_ride, windshield_fee=args.windshield_fee,
               loose_mult=args.loose_mult)
    if args.old_docking:
        F7_DOCKING = False
    F7A = not args.no_f7a
    if args.engine_cap is not None:
        cfg["Flight.EngineCapSpeedMs"] = args.engine_cap
    if args.cough_pax:
        F7A_OPT["pax"] = args.cough_pax
    F7A_OPT["peel"] = args.cough_peels
    if args.weave:
        F7A_OPT["weave"] = args.weave
    if args.dip_on_speed:
        F7A_OPT.update(dip_s=4.0, dip_red_s=4.0)
    F7A_OPT["catchup"] = not args.no_catchup
    if args.old_ship:
        SHIP_HIT_SCALE.update(cruise=1.0, full=1.0, crawl=1.0)
        ZONE_WEIGHTS.clear()
        ZONE_WEIGHTS.update(ZONE_WEIGHTS_OLD)
    if args.zone_shares:
        sh = {k.strip(): float(v) for k, v in (kv.split("=") for kv in args.zone_shares.split(","))}
        tot = sum(sh.values())
        ZONE_WEIGHTS.clear()
        ZONE_WEIGHTS.update({z: sh.get(z, 0.0) / tot for z in ZONES})
    P, N, S, FC = args.players, args.runs, args.seed, args.field_chance
    ck = cargo.Checker()

    print("=" * 120)
    print(f"To the Moon - milestone 4F ship damage sim | {N} runs per row | seed {S} | {P} players | "
          f"field on {FC*100:.0f}% of runs | Cruise: cargo {CRUISE_S['cargo']} s, passenger {CRUISE_S['passenger']} s")
    print(f"Max possible repair bill {max_repair_bill(cfg):.0f} | tow {cfg['TowFee']:.0f} | AUTO dock "
          f"{cfg['AssistedDockingFee']:.0f} | bump {cfg['DockingBumpFee']:.0f} | late arrival "
          f"{cfg['LateArrivalFee'] if OPT['late_fee'] else 0:.0f} | What a ride {'on' if OPT['ride'] else 'off'} | "
          f"windshield fee {OPT['windshield_fee']:.0f} | hazard pay {cfg.get('Field.HazardPay', 0):.0f} a field leg | "
          f"best possible net {cargo.best_possible_net(cfg):.0f} + hazard pay")
    print(f"Ship: {'15 m capsule (--old-ship)' if args.old_ship else '26 m layout'}, hit chances x"
          + ", ".join(f"{k} {v:.3f}" for k, v in SHIP_HIT_SCALE.items()) + " | Zone shares: "
          + ", ".join(f"{z} {ZONE_WEIGHTS[z]*100:.1f}%" for z in ZONES))
    ap_txt = (", ".join(f"{k} {v:.2f}" for k, v in HIT_P_AUTO.items()) if isinstance(HIT_P_AUTO, dict)
              else f"{HIT_P_AUTO:.2f} every size")
    print(f"AUTO contact chance per crosser: {ap_txt} | pilot hit chances x{PILOT_THREAT_SCALE:.2f} ("
          + ", ".join(f"{k} {v * PILOT_THREAT_SCALE:.3f}" for k, v in PILOTS.items()) + f") | near-miss chances x{NEAR_SCALE:.2f} | "
          f"late grace {cfg['LateArrivalGraceSeconds']:.0f} s + {cfg.get('LateArrivalGracePerHitSeconds', 0):.0f} s a hit")
    print("=" * 120)

    print("\n1. The F4 field per pilot and crew size (cargo base, clean crew repairs; hits = damaging rock hits).")
    print("   glance = contacts inside the 1.5 s invulnerability (no damage); near = near misses after the 1 s cooldown;")
    print("   ride = share of fields with 'What a ride!' (0 contacts, 3+ near misses)")
    fstat = {}
    pilots = [("AUTO", None)] + [(k, v * PILOT_THREAT_SCALE) for k, v in PILOTS.items()]
    for mode in ("cruise", "full", "crawl"):
        for name, sk in pilots:
            if name == "AUTO" and mode != "cruise":
                continue
            line = f"  {name + ' @ ' + mode:<18}"
            for pl in (1, 2, 4):
                p = dict(PROFILES["clean"])
                if sk is None:
                    p["fly_field"] = 0.0
                else:
                    p.update(fly_field=1.0, pilot_skill=sk, mode=mode)
                s = summ(run_layer(cfg, "cargo", "clean", p, pl, N // 4, S, 1.0))
                fstat[(name, mode, pl)] = s
                line += (f" | x{pl}: hits {s['fhits']:.2f} (H {s['heavy']:.2f}) gl {s['glance']:.2f} "
                         f"near {s['near']:.1f} ride {s['ride']*100:3.0f}%")
            print(line)

    print("\n2. Hits per run (asteroid field + fire spread + docking bump), 2 players")
    for kind in ("cargo", "passenger"):
        for label, over in (("AUTO through the field", {"fly_field": 0.0}), ("decent pilot (clean)", {}),
                            ("decent pilot + spotter (4 players)", {})):
            p = dict(PROFILES["clean"]); p.update(over)
            pl = 4 if "spotter" in label else 2
            s = summ(run_layer(cfg, kind, "clean", p, pl, N // 2, S, FC))
            print(f"  {kind:<10} {label:<36} field hits {s['fhits']:.2f} (Heavy {s['heavy']:.2f}) | all hits "
                  f"{s['hits']:.2f} | bill {s['repair']:.0f} | mood {s['mood']:.0f} | hull at the clamps {s['hull']:.0f}")
        for name in ("sloppy", "chaotic"):
            s = summ(run_layer(cfg, kind, name, PROFILES[name], 2, N // 2, S, FC))
            print(f"  {kind:<10} {name + ' crew':<36} field hits {s['fhits']:.2f} (Heavy {s['heavy']:.2f}) | all hits "
                  f"{s['hits']:.2f} | bill {s['repair']:.0f} | mood {s['mood']:.0f} | hull at the clamps {s['hull']:.0f}")

    prof = {}
    print(f"\n3. Crew profiles, {P} players. base = net with no field; dmg = repair bill + docking + effects (+ field")
    print("   moods in fares); net = base + hazard pay - dmg; loss0 and EXEMPLARY before = the run with no field")
    for kind in ("cargo", "passenger"):
        print(f"  {kind:<44} {HDR}")
        for name in PROFILES:
            s = summ(run_layer(cfg, kind, name, PROFILES[name], P, N, S, FC))
            s["base_stamps"] = base_stamps(cfg, kind, name, P, N, S)
            prof[(kind, name)] = s
            print("  " + fmt(name, s))
        for name in PROFILES:
            s = prof[(kind, name)]
            print(f"    {name}: mean repair {s['repair']:.0f}, docking {s['dock']:.0f}, effects {s['eff']:.0f} "
                  f"(field moods {s['mood']:.0f}), p90 damage {s['dmg_p90']:.0f}, bump {s['bump']*100:.0f}% "
                  f"({s['bumps']:.2f} a run), AUTO docks {s['dock_auto']*100:.0f}%, arrival {s['arrival']:.0f} s, "
                  f"EXEMPLARY {s['base_stamps']['EXEMPLARY']*100:.1f}% -> {s['stamps']['EXEMPLARY']*100:.1f}%")

    print("\n3b. Crew size (prices do not scale with players)")
    size = {}
    for kind in ("cargo", "passenger"):
        print(f"  {kind:<44} {HDR}")
        for name in PROFILES:
            for pl in (1, 2, 4):
                s = summ(run_layer(cfg, kind, name, PROFILES[name], pl, N // 2, S, FC))
                s["base_stamps"] = base_stamps(cfg, kind, name, pl, N // 2, S)
                size[(kind, name, pl)] = s
                print("  " + fmt(f"{name} x{pl}", s) + f"  (EXEMPLARY before {s['base_stamps']['EXEMPLARY']*100:.1f}%)")

    print(f"\n4. Strategies: a clean {P}-player crew that always does one thing with the ship")
    strat, paired = {}, {}
    for kind in ("cargo", "passenger"):
        print(f"  {kind:<60} {'net':>6} {'dmg':>6} {'gap':>6} {'hits':>5} {'heavy':>5} {'beats thorough':>15}")
        rows0 = None
        for name, over in STRATEGIES.items():
            p = dict(PROFILES["clean"]); p.update(over)
            rows = run_layer(cfg, kind, "clean", p, P, N, S, FC)
            if rows0 is None:
                rows0 = rows
            s = summ(rows)
            strat[(kind, name)] = s
            paired[(kind, name)] = sum(b.net > a.net for a, b in zip(rows0, rows)) / len(rows)
            gap = s["mean"] - strat[(kind, THOROUGH)]["mean"]
            print(f"  {name:<60} {s['mean']:>6.0f} {s['dmg']:>6.0f} {gap:>6.0f} {s['hits']:>5.2f} {s['heavy']:>5.2f} "
                  f"{paired[(kind, name)]*100:>14.1f}%")

    print("\n4b. Speed sweep: how much must full throttle / crawling cut the pilot's hits before they beat cruise?")
    print("    (clean crew, decent pilot; gap = mean net against cruise speed; crawl with and without the late fee)")
    sweep = {}
    for kind in ("cargo", "passenger"):
        base_rows = run_layer(cfg, kind, "clean", dict(PROFILES["clean"]), P, N // 2, S, FC)
        b0 = statistics.mean(r.net for r in base_rows)
        for mode, mults in (("full", (1.0, 0.7, 0.5, 0.3, 0.0)), ("crawl", (0.5, 0.3, 0.15, 0.0))):
            line = f"  {kind:<10} {mode:<6}"
            for mlt in mults:
                old = SPEED_MULT[mode]
                SPEED_MULT[mode] = mlt
                for nf in ((False, True) if mode == "crawl" else (False,)):
                    p = dict(PROFILES["clean"]); p.update(mode=mode, no_late_fee=nf)
                    g = statistics.mean(r.net for r in run_layer(cfg, kind, "clean", p, P, N // 2, S, FC)) - b0
                    sweep[(kind, mode, mlt, nf)] = g
                    line += f" | x{mlt:.2f}{' no fee' if nf else ''}: {g:+5.0f}"
                SPEED_MULT[mode] = old
            print(line)

    f7a = {}
    if F7A:
        print("\n4c. F7a: damage changes flying (Docs/ShipFlightDamage_Plan.md F7a.7). The engine bay Holed or burning caps the")
        print(f"    speed at {cfg.get('Flight.EngineCapSpeedMs', F7A_OPT['cap_ms']):.0f} m/s and coughs every "
              f"{cfg.get('Flight.CoughMinSeconds', 8):.0f}-{cfg.get('Flight.CoughMaxSeconds', 14):.0f} s (passenger impulse: "
              f"{cough_pax_mode(cfg)}; a cough peels tape: {'yes' if F7A_OPT['peel'] else 'no'}; AUTO weave re-aim: "
              f"{F7A_OPT['weave']}). capped = runs the cap ever came on; unfixed = still capped when Cruise ends;")
        print("    lost = Cruise seconds the cap and the coughs cost (mean over capped runs / worst); margin = the least")
        print("    (grace - behind) in any run; late = runs billed the fee; goaround = late only through AUTO's go-arounds;")
        print("    cough cost = crates the coughs damaged + the coughs' passenger and bag moods in fares (all runs / unfixed runs)")
        f7a_rows = [("AUTO through the field, never repair", None), ("AUTO through the field, fix everything", None),
                    (THOROUGH, None), ("sloppy crew", "sloppy"), ("chaotic crew", "chaotic"),
                    ("leave the box all leg: clean", "clean"), ("leave the box all leg: sloppy", "sloppy"),
                    ("leave the box all leg: chaotic", "chaotic")]
        for kind in ("cargo", "passenger"):
            for label, pn in f7a_rows:
                for pl in ((1, 2, 4) if label.startswith("AUTO") else (P,)):
                    if pn is None:
                        p = dict(PROFILES["clean"]); p.update(STRATEGIES[label]); bp = "clean"
                    else:
                        p = dict(PROFILES[pn]); bp = pn
                        if label.startswith("leave"):
                            p["no_box"] = True
                    rows = run_layer(cfg, kind, bp, p, pl, N // 2, S, FC)
                    n = len(rows)
                    cap = [r.dmg for r in rows if r.dmg.cap_s > 0]
                    unf = [r.dmg for r in rows if r.dmg.capped_end]
                    co = sum(r.dmg.coughs for r in rows)
                    x = dict(capped=len(cap) / n, unfixed=len(unf) / n,
                             lost=statistics.mean([d.cap_lost for d in cap] or [0.0]),
                             lost_max=max([d.cap_lost for d in cap] or [0.0]),
                             margin=min(r.dmg.allowed_s - r.dmg.behind_s for r in rows),
                             margin_unf=min([d.allowed_s - d.behind_s for d in unf] or [99.0]),
                             late=sum(r.dmg.late_arrival > 0 for r in rows) / n,
                             late_unf=sum(d.late_arrival > 0 for d in unf) / max(1, len(unf)),
                             late_go=sum(r.dmg.late_dock for r in rows) / n,
                             late_hand_clean=sum(r.dmg.late_arrival > 0 and not r.dmg.dock_auto and r.dmg.bumps == 0
                                                 for r in rows) / n,
                             coughs=co / n, coughs_unf=statistics.mean([d.coughs for d in unf] or [0.0]),
                             cost=statistics.mean(r.dmg.cough_cost for r in rows),
                             cost_unf=statistics.mean([d.cough_cost for d in unf] or [0.0]),
                             per_cough=sum(r.dmg.cough_cost for r in rows) / max(1, co),
                             mean=statistics.mean(r.net for r in rows))
                    f7a[(kind, label, pl)] = x
                    print(f"  {kind:<9} {label:<40} x{pl} capped {x['capped']*100:4.1f}% unfixed {x['unfixed']*100:4.1f}% | "
                          f"lost {x['lost']:4.1f} / {x['lost_max']:4.1f} s | margin {x['margin']:5.1f} (unfixed "
                          f"{x['margin_unf']:5.1f}) | late {x['late']*100:4.1f}% (unfixed {x['late_unf']*100:4.1f}%, goaround "
                          f"{x['late_go']*100:4.1f}%) | coughs {x['coughs']:.2f} ({x['coughs_unf']:.1f}) | cough cost "
                          f"{x['cost']:4.0f} ({x['cost_unf']:4.0f}, {x['per_cough']:.1f} a cough)")
        print("  The cap against D20 (AUTO through the field, never repair, 2 players; margin = least grace - behind of")
        print("  any run, unfixed runs; the fee must never fire on a clean back-in by hand):")
        for cap_v in (90.0, 95.0, 100.0, 105.0, 110.0):
            old_cap = cfg.get("Flight.EngineCapSpeedMs")
            cfg["Flight.EngineCapSpeedMs"] = cap_v
            line = f"    cap {cap_v:3.0f} m/s"
            for kind in ("cargo", "passenger"):
                p = dict(PROFILES["clean"]); p.update(STRATEGIES["AUTO through the field, never repair"])
                rows = run_layer(cfg, kind, "clean", p, P, N // 2, S, FC)
                unf = [r.dmg for r in rows if r.dmg.capped_end]
                mg = min([d.allowed_s - d.behind_s for d in unf] or [99.0])
                lh = sum(r.dmg.late_arrival > 0 and not r.dmg.dock_auto and r.dmg.bumps == 0 for r in rows) / len(rows)
                lu = sum(d.late_arrival > 0 for d in unf) / max(1, len(unf))
                f7a[("sweep", kind, cap_v)] = (mg, lh, lu)
                line += (f" | {kind}: lost {statistics.mean([d.cap_lost for d in unf] or [0]):4.1f} s, margin {mg:5.1f}, "
                         f"late on a clean hand dock {lh*100:.2f}%, late if unfixed {lu*100:4.1f}%")
            if old_cap is None:
                cfg.pop("Flight.EngineCapSpeedMs")
            else:
                cfg["Flight.EngineCapSpeedMs"] = old_cap
            print(line)
        print("  A cough that cuts the speed itself (80 m a cough) instead of the target (10 m):")
        old_d = (F7A_OPT["dip_s"], F7A_OPT["dip_red_s"])
        F7A_OPT.update(dip_s=4.0, dip_red_s=4.0)
        for kind in ("cargo", "passenger"):
            p = dict(PROFILES["clean"]); p.update(STRATEGIES["AUTO through the field, never repair"])
            rows = run_layer(cfg, kind, "clean", p, P, N // 2, S, FC)
            unf = [r.dmg for r in rows if r.dmg.capped_end]
            mg = min([d.allowed_s - d.behind_s for d in unf] or [99.0])
            f7a[("speeddip", kind)] = mg
            print(f"    {kind:<9} lost {statistics.mean([d.cap_lost for d in unf] or [0]):4.1f} s, margin {mg:5.1f}, late if "
                  f"unfixed {sum(d.late_arrival > 0 for d in unf) / max(1, len(unf))*100:4.1f}%")
        F7A_OPT.update(dip_s=old_d[0], dip_red_s=old_d[1])
        print("  The AUTO weave (F7a.3; AUTO through the field, fix everything, 2 players): field hits by re-aim model, and")
        print("  F7a off for comparison (weave s = AUTO seconds in the field with a pod Dented or Broken)")
        old_w = F7A_OPT["weave"]
        for kind in ("cargo", "passenger"):
            line = f"    {kind:<9}"
            for wm in ("off", "built", "snapshot", "none"):
                if wm == "none":
                    F7A = False
                else:
                    F7A_OPT["weave"] = wm
                p = dict(PROFILES["clean"]); p.update(STRATEGIES["AUTO through the field, fix everything"])
                rows = run_layer(cfg, kind, "clean", p, P, N // 2, S, FC)
                st_ = summ(rows)
                ws = statistics.mean(r.dmg.weave_s for r in rows)
                dh = statistics.mean(r.dmg.drift_hits for r in rows)
                dd = statistics.mean(r.dmg.weave_dodged for r in rows)
                f7a[("weave", kind, wm)] = (st_["fhits"], st_["dmg"], st_["mean"])
                line += (f" | {('F7a off' if wm == 'none' else 'weave ' + wm)}: hits {st_['fhits']:.3f}, dmg {st_['dmg']:.0f}, "
                         f"weave {ws:.2f} s, drifters {dh:.3f}, dodged {dd:.3f}")
                F7A = True
            print(line)
        F7A_OPT["weave"] = old_w

    print("\n5. 'What a ride!' and the near-miss moods (passenger, clean crew, decent pilot)")
    rows_on = run_layer(cfg, "passenger", "clean", dict(PROFILES["clean"]), P, N, S, FC)
    OPT["ride"] = False
    rows_off = run_layer(cfg, "passenger", "clean", dict(PROFILES["clean"]), P, N, S, FC)
    OPT["ride"] = not args.no_ride
    fired = [i for i, r in enumerate(rows_on) if r.dmg.ride]
    ride_val = (statistics.mean(rows_on[i].net - rows_off[i].net for i in fired) if fired else 0.0)
    worse = dict(PROFILES["clean"]); worse["pilot_skill"] = PILOTS["decent"] * PILOT_THREAT_SCALE * 1.5
    rows_w = run_layer(cfg, "passenger", "clean", worse, P, N, S, FC)
    s_on, s_w = summ(rows_on), summ(rows_w)
    per_hit = (s_w["dmg"] - s_on["dmg"]) / max(1e-9, s_w["fhits"] - s_on["fhits"])
    print(f"  near misses a field {s_on['near']:.2f} (mood counts {s_on['near_mood']:.2f} of 3); 'What a ride!' fires "
          f"on {s_on['ride']*100:.1f}% of runs, worth {ride_val:.1f} a run when it fires (fares, +5 to everyone)")
    print(f"  mean field mood cost {s_on['mood']:.1f} a run (near misses, hits, throws, minus the ride bonus)")
    print(f"  one more hit (pilot x1.5) costs {per_hit:.0f} a hit (bill, moods, throws, lost rides)")
    ch = strat[("passenger", "chase near misses for 'What a ride!'")]
    print(f"  chasing near misses: ride on {ch['ride']*100:.1f}% of runs (vs {s_on['ride']*100:.1f}%), hits "
          f"{ch['fhits']:.2f} (vs {s_on['fhits']:.2f}), net {ch['mean']:.0f} (vs {strat[('passenger', THOROUGH)]['mean']:.0f})")

    print("\n6. Windshield junk (F4.7): left on at the clamps, and what a cleaning fee would do (clean crew)")
    junk = {}
    for fee in (0.0, 50.0, 100.0):
        OPT["windshield_fee"] = fee
        for kind in ("cargo", "passenger"):
            for pl in (1, 2):
                s = summ(run_layer(cfg, kind, "clean", dict(PROFILES["clean"]), pl, N // 2, S, FC))
                s["base_stamps"] = base_stamps(cfg, kind, "clean", pl, N // 2, S)
                junk[(fee, kind, pl)] = s
                print(f"  fee {fee:>3.0f} {kind:<10} x{pl}: junk pieces {s['junk']:.2f} a field, left at the clamps "
                      f"{s['junk_left']:.2f}, net {s['mean']:.0f}, EXEMPLARY {s['stamps']['EXEMPLARY']*100:.1f}%")
    OPT["windshield_fee"] = args.windshield_fee

    print("\n7. Tow stress test: how bad must it get? (chaotic 2-player crew, AUTO through the field, nobody repairs or")
    print("   fights fires; crossers x1, x2, x3)")
    worst = dict(PROFILES["chaotic"]); worst.update(fly_field=0.0, do_job=0.0, do_fire=0.0, eva=0.0)
    for mult in (1, 2, 3):
        CROSSER_MULT = mult
        for kind in ("cargo", "passenger"):
            rows = run_layer(cfg, kind, "chaotic", worst, 2, N // 2, S, 1.0)
            s = summ(rows)
            towed = [r for r in rows if r.dmg.towed]
            tnet = statistics.mean(r.net for r in towed) if towed else float("nan")
            print(f"  {kind:<10} {8 * mult:>2} crossers: hits {s['hits']:.1f} (Heavy {s['heavy']:.1f}) | towed "
                  f"{s['tow']*100:5.2f}% | lowest hull {s['hull_min']:.0f} | mean damage {s['dmg']:.0f} | net of towed "
                  f"runs {tnet:.0f}")
    CROSSER_MULT = 1

    print("\n7b. F5 inside repairs (spec times: weld 10 s held / 22 s stuck + 8 s to the locker; foam 4 / 6 s + 4 s to a")
    print("    bracket; box: smack 50 % (3 s lockout) or wrench 12 s; rail 14.5 s). Per run, from section 3b. leak = seconds")
    print("    a zone leaked; ticks = mood points to every passenger (leak 1 / 10 s, cabin fire 1 / 4 s, engine fire 1 / 10 s);")
    print("    F5 fares = what those moods (and bag plugs, foam) cost in fares; short = a hole waited with the plate rack empty")
    for kind in ("cargo", "passenger"):
        for name in PROFILES:
            for pl in (1, 2, 4):
                s = size[(kind, name, pl)]
                print(f"  {kind:<9} {name:<7} x{pl}: welds {s['welds']:.2f} (max {s['welds_max']}, short "
                      f"{s['plate_short']*100:.2f}%) | stuck pops {s['pops']:.2f} | tapes {s['tapes']:.2f} | leak "
                      f"{s['leak_s']:5.1f} s | ticks leak {s['mood_leak']:.2f} fire {s['mood_fire']:.2f} | F5 fares "
                      f"{s['mood_f5']:5.1f} | fires out {s['fires_out']:.2f}, relit {s['relights']:.3f} | rail "
                      f"{s['rail_pops']:.2f}, crate damaged {s['freed_dmg']:.3f}")
    print("\n  Air fee on cargo runs? (clean crew; gap and beats = against thorough, section 4)")
    for kind in ("cargo", "passenger"):
        for name in (WELD_LATE, "leave every hole until the approach (no air fee)", "tape every hole, never weld",
                     "fix the junction box with the wrench, never smack", "never bolt the popped rail back"):
            s = strat[(kind, name)]
            print(f"  {kind:<9} {name:<52} gap {s['mean'] - strat[(kind, THOROUGH)]['mean']:+5.0f}, beats "
                  f"{paired[(kind, name)]*100:5.1f}% | leak {s['leak_s']:5.1f} s | welds {s['welds']:.2f}")
    print("\n  Extinguisher recharge fee per fire put out (clean crew): 'let fires burn' against thorough")
    extfee = {}
    for fee in (0.0, 50.0, 100.0):
        OPT["ext_fee"] = fee
        for kind in ("cargo", "passenger"):
            a, b = paired_rows(cfg, kind, P, N // 2, S, FC, {}, {"do_fire": 0.0})
            g = statistics.mean(y.net for y in b) - statistics.mean(x.net for x in a)
            w = sum(y.net > x.net for x, y in zip(a, b)) / len(a)
            lit = [(x, y) for x, y in zip(a, b) if x.dmg.fires_out > 0]       # runs where the crew fought a fire
            gf = statistics.mean(y.net - x.net for x, y in lit) if lit else float("nan")
            wf = sum(y.net > x.net for x, y in lit) / len(lit) if lit else float("nan")
            extfee[(fee, kind)] = (g, w, gf, wf)
            print(f"  fee {fee:>3.0f} {kind:<9}: let fires burn {g:+5.0f} a run (beats thorough {w*100:4.1f}%); on the "
                  f"{len(lit)} runs with a fire: {gf:+5.0f} a run, beats {wf*100:4.1f}%")
    OPT["ext_fee"] = 0.0
    print("\n  The smack (F5.20 item 8), solo: seconds to reset the box from standing at it")
    smk = []
    dice = cargo.Dice(S)
    for i in range(20000):
        k = 0
        while dice.random(f"smk{i}.{k}") >= SMACK_P and k < 30:
            k += 1
        smk.append(1 + k * SMACK_RETRY_S["solo"])
    smack_mean = statistics.mean(smk)
    wrench_hand, wrench_locker = 3 + 1, BOX_WRENCH_S
    print(f"  smack mean {smack_mean:.1f} s (p90 {cargo.pct(smk, 0.9):.0f} s, slower than fetching the wrench in "
          f"{sum(x > wrench_locker for x in smk) / len(smk) * 100:.1f}%) | wrench in hand {wrench_hand} s | wrench from the "
          f"locker {wrench_locker} s")
    print("\n  The rail Should (each further hold hit pops one more point, up to 3), clean and sloppy cargo crews")
    rail3 = {}
    for name in ("clean", "sloppy"):
        one = summ(run_layer(cfg, "cargo", name, PROFILES[name], P, N // 2, S, FC))
        old_pops, RAIL_MAX_POPS = RAIL_MAX_POPS, 3
        three = summ(run_layer(cfg, "cargo", name, PROFILES[name], P, N // 2, S, FC))
        RAIL_MAX_POPS = old_pops
        rail3[name] = (one, three)
        print(f"  {name:<7} one point: pops {one['rail_pops']:.3f}, crates damaged {one['freed_dmg']:.3f}, damage "
              f"{one['dmg']:.0f} | up to 3: pops {three['rail_pops']:.3f}, crates damaged {three['freed_dmg']:.3f}, damage "
              f"{three['dmg']:.0f}")

    print("\n8. Damage rules")
    static_rules(cfg, ck)
    for kind in ("cargo", "passenger"):
        c, sl, ch = prof[(kind, "clean")], prof[(kind, "sloppy")], prof[(kind, "chaotic")]
        drop = (c["base_stamps"]["EXEMPLARY"] - c["stamps"]["EXEMPLARY"]) * 100
        lim = 10 if P >= 2 else 12          # solo clean crews already sit close to the EXEMPLARY line (cargo 2,227)
        ck.check(f"D6 {kind}: clean crews pay little (mean damage <= 250, EXEMPLARY drop <= {lim} pts, towed < 0.1%)",
                 c["dmg"] <= 250 and drop <= lim and c["tow"] < 0.001,
                 f"damage {c['dmg']:.0f}, EXEMPLARY {c['base_stamps']['EXEMPLARY']*100:.1f}% -> "
                 f"{c['stamps']['EXEMPLARY']*100:.1f}% (-{drop:.1f} pts), towed {c['tow']*100:.2f}%")
        lossmax = 0.40 if (kind == "passenger" and P == 1) else 1 / 3
        ck.check(f"D7 {kind}: sloppy crews feel it (mean damage >= 200) but mostly profit (mean > 0, loss <= "
                 f"{'40%' if lossmax > 0.34 else '1/3'})",
                 sl["dmg"] >= 200 and sl["mean"] > 0 and sl["loss"] <= lossmax,
                 f"damage {sl['dmg']:.0f}, net {sl['mean']:.0f}, loss {sl['base_loss']*100:.0f}% -> {sl['loss']*100:.0f}%")
        ck.check(f"D8 {kind}: chaotic crews pay the most (mean damage >= 400 and >= 1.5x sloppy); tow <= 3%",
                 ch["dmg"] >= 400 and ch["dmg"] >= 1.5 * sl["dmg"] and ch["tow"] <= 0.03,
                 f"damage {ch['dmg']:.0f}, towed {ch['tow']*100:.2f}%")
        held = [k for k in STRATEGIES if k not in INFO_ONLY]
        best = max(held, key=lambda k: strat[(kind, k)]["mean"])
        ck.check(f"D9 {kind}: no ship strategy beats thorough on mean net", best == THOROUGH,
                 f"best: {best}; runner-up gap "
                 f"{max(strat[(kind, k)]['mean'] for k in held if k != THOROUGH) - strat[(kind, THOROUGH)]['mean']:.0f}")
        wb = max((k for k in held if k != THOROUGH), key=lambda k: paired[(kind, k)])
        ck.check(f"D9b {kind}: no ship strategy beats thorough in >= 25% of runs", paired[(kind, wb)] < 0.25,
                 f"most often: '{wb}' {paired[(kind, wb)]*100:.1f}%")
        gs = strat[(kind, GRACE_SLOW)]["mean"] - strat[(kind, THOROUGH)]["mean"]
        ck.check(f"D21 {kind}: using the late-arrival grace to finish repairs (no fee) gains at most 50 a run",
                 gs <= 50, f"gap {gs:+.0f}, beats thorough in {paired[(kind, GRACE_SLOW)]*100:.1f}% of runs")
        farm = "fly into rocks, then fix everything (damage farm)"
        ck.check(f"D10 {kind}: taking damage on purpose never pays (farm < thorough, beats it in < 10%)",
                 strat[(kind, farm)]["mean"] < strat[(kind, THOROUGH)]["mean"] and paired[(kind, farm)] < 0.10,
                 f"{strat[(kind, farm)]['mean']:.0f} vs {strat[(kind, THOROUGH)]['mean']:.0f}, "
                 f"beats {paired[(kind, farm)]*100:.1f}%")
        auto = "AUTO through the field, fix everything"
        ck.check(f"D11 {kind}: flying the field beats AUTO (gap >= 50, AUTO wins < 10% of runs)",
                 strat[(kind, THOROUGH)]["mean"] - strat[(kind, auto)]["mean"] >= 50 and paired[(kind, auto)] < 0.10,
                 f"gap {strat[(kind, THOROUGH)]['mean'] - strat[(kind, auto)]['mean']:.0f}, AUTO wins "
                 f"{paired[(kind, auto)]*100:.1f}%")
        nr = "AUTO through the field, never repair"
        need = 300 if P >= 2 else 150      # solo: one pair of hands cannot fix four hits before the clamps
        ck.check(f"D12 {kind}: repairing in flight clearly pays (AUTO crew: fix vs never fix >= {need})",
                 strat[(kind, auto)]["mean"] - strat[(kind, nr)]["mean"] >= need,
                 f"gap {strat[(kind, auto)]['mean'] - strat[(kind, nr)]['mean']:.0f}")
        ck.check(f"D12b {kind}: going outside pays (fix everything > patch only)",
                 strat[(kind, THOROUGH)]["mean"] > strat[(kind, 'fly, patch and put out fires, never go outside')]["mean"],
                 f"{strat[(kind, THOROUGH)]['mean']:.0f} vs "
                 f"{strat[(kind, 'fly, patch and put out fires, never go outside')]['mean']:.0f}")
        ck.check(f"D13 {kind}: ramming the dock loses to leaving it to AUTO",
                 strat[(kind, 'ram the dock every time')]["mean"] < strat[(kind, 'always leave the back-in to AUTO (no fee, its risks)')]["mean"],
                 f"{strat[(kind, 'ram the dock every time')]['mean']:.0f} vs "
                 f"{strat[(kind, 'always leave the back-in to AUTO (no fee, its risks)')]['mean']:.0f}")
        ad = "always leave the back-in to AUTO (no fee, its risks)"
        ck.check(f"D13b {kind}: docking by hand beats leaving it to AUTO (thorough > always AUTO, mean)",
                 strat[(kind, THOROUGH)]["mean"] > strat[(kind, ad)]["mean"],
                 f"gap {strat[(kind, THOROUGH)]['mean'] - strat[(kind, ad)]['mean']:.0f}; thorough bumps "
                 f"{strat[(kind, THOROUGH)]['bumps']:.2f} a run, arrival {strat[(kind, THOROUGH)]['arrival']:.0f} s vs "
                 f"AUTO {strat[(kind, ad)]['arrival']:.0f} s")
        th, au = strat[(kind, THOROUGH)], strat[(kind, ad)]
        gap = th["mean"] - au["mean"]
        if P >= 2:
            ok27 = gap >= 75
            txt27 = "clearly costs more than a clean back-in by hand (mean gap >= 75, the old fee)"
        else:
            ok27 = 0 < gap <= 250 and au["failed"] <= 0.03 and au["loss"] <= th["loss"] + 0.03
            txt27 = ("solo: costs more than docking by hand but is not ruinous (gap 1-250, refused <= 3%, loss share "
                     "<= by-hand + 3 pts)")
        ck.check(f"D28 {kind}: leaving the back-in to AUTO {txt27}", ok27,
                 f"gap {gap:.0f}; AUTO: damage {au['dmg']:.0f} (by hand {th['dmg']:.0f}), "
                 f"{au['bumps']:.2f} hard docks, {au['goarounds']:.2f} go-arounds, late {au['late_share']*100:.1f}% "
                 f"(by hand {th['late_share']*100:.1f}%), refused {au['failed']*100:.1f}%, loss {au['loss']*100:.1f}% "
                 f"(by hand {th['loss']*100:.1f}%)")
        ck.check(f"D14 {kind}: every towed run costs more than every untowed run's repair bill",
                 all(cfg["TowFee"] > prof[(kind, n)]["max_untowed_repair"] for n in PROFILES),
                 f"largest untowed bill seen {max(prof[(kind, n)]['max_untowed_repair'] for n in PROFILES):.0f}")
        for pl in (1, 4):
            s1, s2 = size[(kind, "sloppy", pl)], size[(kind, "clean", pl)]
            ok_st = s1["stamps"]["ADEQUATE"] + s1["stamps"]["EXEMPLARY"]
            lm = 0.40 if (kind == "passenger" and pl == 1) else 1 / 3   # solo sloppy passenger: see Economy.md
            ck.check(f"D15 {kind} x{pl}: clean damage <= 300; sloppy profits (mean > 0, loss <= "
                     f"{'40%' if lm > 0.34 else '1/3'}, ADEQUATE+ >= 40%)",
                     s2["dmg"] <= 300 and s1["mean"] > 0 and s1["loss"] <= lm and ok_st >= 0.40,
                     f"clean dmg {s2['dmg']:.0f}; sloppy net {s1['mean']:.0f}, loss {s1['base_loss']*100:.0f}% -> "
                     f"{s1['loss']*100:.0f}%, ADEQUATE or better {ok_st*100:.0f}%")
        for mode_name in ("fly the field at full throttle (200 m/s)", "crawl through the field at 40 m/s (late fee 150)"):
            ck.check(f"D17 {kind}: '{mode_name}' loses to a decent pilot at cruise (mean, beats it < 25%)",
                     strat[(kind, mode_name)]["mean"] < strat[(kind, THOROUGH)]["mean"]
                     and paired[(kind, mode_name)] < 0.25,
                     f"gap {strat[(kind, mode_name)]['mean'] - strat[(kind, THOROUGH)]['mean']:.0f}, beats "
                     f"{paired[(kind, mode_name)]*100:.1f}%")
    a = fstat[("AUTO", "cruise", 2)]
    a1 = fstat[("AUTO", "cruise", 1)]
    calibrated = isinstance(HIT_P_AUTO, dict) and NEAR_SCALE < 1.0
    ck.check("D16 AUTO field matches the 2-player editor test (damaging 2.0 -> 1.8-2.2, Heavy 0.6 -> 0.45-0.75, "
             "glancing 0.4 -> 0.25-0.6, near misses 3.4 -> 3.0-3.8)" + ("" if calibrated else " [uncalibrated run]"),
             (not calibrated) or (1.8 <= a["fhits"] <= 2.2 and 0.45 <= a["heavy"] <= 0.75 and 0.25 <= a["glance"] <= 0.6
                                  and 3.0 <= a["near"] <= 3.8),
             f"crew {a['fhits']:.2f} (Heavy {a['heavy']:.2f}, glancing {a['glance']:.2f}, near {a['near']:.2f}); solo "
             f"{a1['fhits']:.2f} (Heavy {a1['heavy']:.2f}, glancing {a1['glance']:.2f}, near {a1['near']:.2f})")
    autos = [fstat[("AUTO", "cruise", pl)] for pl in (1, 2, 4)] + [
        strat[(k, n)] for k in ("cargo", "passenger")
        for n in ("AUTO through the field, fix everything", "AUTO through the field, never repair")]
    ck.check("D20 the late arrival fee never hits AUTO through the field, nor a back-in by hand with no bump (1, 2, 4 "
             "players, both runs; only AUTO's go-arounds and bumps at the dock can make it late)",
             all(x["late_hand_clean"] == 0 and x["late_margin"] > 0 for x in autos),
             f"late after a clean back-in by hand {max(x['late_hand_clean'] for x in autos)*100:.2f}%; late at all "
             f"{max(x['late_share'] for x in autos)*100:.2f}% (AUTO's docking tries); most behind the leg schedule "
             f"{max(x['behind_max'] for x in autos):.1f} s, allowed {cfg['LateArrivalGraceSeconds']:.0f} s + "
             f"{cfg.get('LateArrivalGracePerHitSeconds', 0):.0f} s a damaging hit")
    if OPT["ride"]:
        chase = "chase near misses for 'What a ride!'"
        ck.check("D18 passenger: chasing near misses for 'What a ride!' loses money (chase < thorough; one extra hit "
                 "costs more than the bonus pays)",
                 strat[("passenger", chase)]["mean"] < strat[("passenger", THOROUGH)]["mean"] and per_hit > ride_val,
                 f"chase {strat[('passenger', chase)]['mean'] - strat[('passenger', THOROUGH)]['mean']:+.0f} a run; one "
                 f"hit {per_hit:.0f} vs the bonus {ride_val:.0f} when it fires")
    hp = cfg.get("Field.HazardPay", 0.0)
    for kind in ("cargo", "passenger"):
        ad = strat[(kind, "AUTO through the field, fix everything")]["dmg"]
        cd = strat[(kind, THOROUGH)]["dmg"]
        ck.check(f"D19 {kind}: hazard pay never pays for AUTO (AUTO-fix damage >= pay + 50) and a clean crew keeps "
                 f"at most 100 of it", ad >= hp + 50 and hp - cd <= 100,
                 f"pay {hp:.0f}; AUTO-fix damage {ad:.0f}; clean damage {cd:.0f} (keeps {hp - cd:+.0f})")
    for kind in ("cargo", "passenger"):
        tp = "tape every hole, never weld"
        ck.check(f"D22 {kind}: tape never beats welding on money (no taped price: a taped hole bills as Holed; "
                 f"tape-only < thorough)",
                 not any(k.endswith(".Taped") for k in cfg) and strat[(kind, tp)]["mean"] < strat[(kind, THOROUGH)]["mean"],
                 f"tape-only {strat[(kind, tp)]['mean'] - strat[(kind, THOROUGH)]['mean']:+.0f} a run, beats thorough "
                 f"{paired[(kind, tp)]*100:.1f}%")
        ap_ = "leave every hole until the approach (no air fee)"
        wl = strat[(kind, WELD_LATE)]["mean"] - strat[(kind, THOROUGH)]["mean"]
        ck.check(f"D23 {kind}: no air fee needed: leaving holes to the approach loses (mean, beats thorough < 10%) and "
                 f"waiting out the rocks before welding gains at most 50",
                 strat[(kind, ap_)]["mean"] < strat[(kind, THOROUGH)]["mean"] and paired[(kind, ap_)] < 0.10 and wl <= 50,
                 f"approach {strat[(kind, ap_)]['mean'] - strat[(kind, THOROUGH)]['mean']:+.0f} (beats "
                 f"{paired[(kind, ap_)]*100:.1f}%); after the field {wl:+.0f} (beats {paired[(kind, WELD_LATE)]*100:.1f}%)")
        worst_short = max(size[(kind, n, pl)]["plate_short"] for n in PROFILES for pl in (1, 2, 4))
        ck.check(f"D24 {kind}: 3 plates a run are enough (a hole waits on an empty rack in <= 1% of runs, any crew)",
                 worst_short <= 0.01, f"worst {worst_short*100:.2f}%; most welds in one run "
                 f"{max(size[(kind, n, pl)]['welds_max'] for n in PROFILES for pl in (1, 2, 4))}")
        g0 = extfee[(0.0, kind)][0]
        gf0 = extfee[(0.0, kind)][2]
        ck.check(f"D26 {kind}: fighting fires pays with no recharge fee (let fires burn < thorough, and by >= 200 on a "
                 f"run with a fire)", g0 < 0 and gf0 <= -200,
                 f"let fires burn {g0:+.0f} a run, {gf0:+.0f} on a run with a fire (a 100 fee: "
                 f"{extfee[(100.0, kind)][2]:+.0f})")
    ck.check("D25 the smack is a gamble, not a free win: solo it is no faster than a wrench in hand on average",
             smack_mean >= wrench_hand, f"smack {smack_mean:.1f} s vs wrench in hand {wrench_hand} s (from the locker "
             f"{wrench_locker} s)")
    if f7a:
        unf = [f7a[(k, "AUTO through the field, never repair", pl)] for k in ("cargo", "passenger") for pl in (1, 2, 4)]
        ck.check("D29 F7a: AUTO with the engine bay holed and never reseated is never late on its own (the capped leg ends "
                 "inside the grace, 1, 2, 4 players, both runs; only a go-around at the dock can tip it over)",
                 all(x["margin_unf"] > 0 and x["late_hand_clean"] == 0 for x in unf),
                 f"cap {cfg.get('Flight.EngineCapSpeedMs', F7A_OPT['cap_ms']):.0f} m/s; lost up to "
                 f"{max(x['lost_max'] for x in unf):.1f} s; least margin {min(x['margin_unf'] for x in unf):.1f} s; late "
                 f"through a go-around {max(x['late_unf'] for x in unf)*100:.1f}% of unfixed runs")
        saving = cfg["RepairPrice.EngineBay.Holed"] - cfg["RepairPrice.EngineBay.Patched"]
        lv = [(k, n, f7a[(k, "leave the box all leg: " + n, P)]["cost_unf"]) for k in ("cargo", "passenger")
              for n in ("clean", "sloppy", "chaotic")]
        ck.check(f"D30 F7a: the coughs sting a crew that leaves the junction box all leg about a reseat's yard saving "
                 f"({saving:.0f}), not more (mean cough cost on unfixed runs <= that, any crew; > 0 for sloppy and chaotic "
                 f"passenger crews, whose passengers are loose)",
                 all(c <= saving for _, _, c in lv) and all(c > 0 for k, n, c in lv if k == "passenger" and n != "clean"),
                 ", ".join(f"{k} {n} {c:.0f}" for k, n, c in lv))
        wk = [(k, f7a[("weave", k, F7A_OPT["weave"])][0], f7a[("weave", k, "none")][0]) for k in ("cargo", "passenger")]
        ck.check(f"D31 F7a: AUTO's weave never makes AUTO safer (field hits with the weave >= without; re-aim model "
                 f"'{F7A_OPT['weave']}')", all(a >= b - 0.002 for _, a, b in wk),
                 ", ".join(f"{k} {a:.3f} vs {b:.3f}" for k, a, b in wk))
    ok = ck.report()
    print(f"\n{'ALL RULES PASS' if ok else 'SOME RULES FAIL'}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
