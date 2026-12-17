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
  - PASS/FAIL checks of the damage rules in Docs/Economy.md ("Ship damage"), exit code 1 if any fails.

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
ZONE_WEIGHTS = {"Nose": 0.25, "Antenna": 0.15, "CargoHold": 0.15, "CabinPort": 0.11, "CabinStarboard": 0.11,
                "ThrusterLeft": 0.09, "ThrusterRight": 0.09, "EngineBay": 0.05}   # F4.3, until the soak histogram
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
ARRIVAL_S = 14
BLOWOUT_BUSY = (5, 25)        # seconds into In-flight Events with no repair work on a blowout run
CRAWL_EXTRA_S = 60            # "crawl to buy repair time": a slow leg after the field adds this much

# Repairs (person-seconds, GUESSES from the F5/F6 jobs)
FIRE_PS = 8                   # extinguisher
PATCH_PS = 20                 # plate + welder, two people ~10 s; solo magnetic mode is 25% slower
SOLO_PATCH_SLOW = 1.25
EVA_OUT_S, EVA_IN_S = 25, 20  # suit, helmet, clip the tether, cycle out / climb back, cycle in
OUT_JOB_S = {"rivet": 20, "dent": 15, "part": 25}   # rivet a plate over a patch / bang out a dent / bolt a part back

# What in-flight damage costs besides the bill (GUESSES, money equivalents)
AIR_LEAK_PER_S = 1.2          # passenger: per unpatched cabin hole per second (about -1 mood per passenger per 10 s)
CABIN_FIRE_PER_S = 3.0        # passenger: per burning cabin zone per second (smoke, panic)
HOLD_LOOSE_P, LOOSE_DAMAGE_P = 0.25, 0.30   # cargo: an unpatched hold hole pops tie-downs: per crate at the docking brake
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
                  eva_judgement=1.0, manual_dock=0.85, bump=0.10, service=0.35, loose=0.03),
    "sloppy": dict(fly_field=0.70, pilot="learner", pilot_helps=0.6, do_job=0.65, do_fire=0.85, delay=15, eva=0.45,
                   eva_judgement=0.5, manual_dock=0.65, bump=0.30, service=0.25, loose=0.10),
    "chaotic": dict(fly_field=0.50, pilot="rookie", pilot_helps=0.4, do_job=0.35, do_fire=0.6, delay=30, eva=0.15,
                    eva_judgement=0.2, manual_dock=0.60, bump=0.55, service=0.15, loose=0.20),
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
    "always let AUTO dock (pay the fee)": {"manual_dock": 0.0},
    "ram the dock every time": {"manual_dock": 1.0, "bump": 1.0},
    "fly into rocks, then fix everything (damage farm)": {"pilot_skill": 0.8},
    "crawl after the field to buy repair time when damaged": {"crawl": True},
    GRACE_SLOW: {"grace_crawl": True},
}
# Reported, not held to D9: crawling with no late fee (the rules assume the fee), and using the 20 s grace to finish a
# repair (allowed by design, held to D21 instead: it may win a little, never much)
INFO_ONLY = {CRAWL_FREE, GRACE_SLOW}

OPT = {"late_fee": True, "ride": True, "windshield_fee": 0.0, "loose_mult": 1.0}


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
                 "states", "fires", "flying", "total", "behind_s", "allowed_s")


def damage_run(cfg, p, players, rng, kind, crates=None, field_on=True, n_pax=0):
    """One run's ship: the asteroid field, fires, repairs until the clamps lock, docking, the bill."""
    st = {z: "Intact" for z in ZONES}
    fire, spreads = {}, {}
    r = DamageResult()
    r.field_hits = r.hits = r.heavy = r.glance = r.near = r.near_mood = r.junk = r.junk_left = 0
    r.towed = r.bump = r.ride = False
    r.dock_fee = r.late_arrival = r.effects = r.mood_all = r.mood_cost = 0.0
    r.mood_pax = [0.0] * n_pax
    counter = {"n": 0}
    used = {"ps": 0.0}

    def hull():
        return cfg["HullMax"] - sum(loss(cfg, z, st[z]) for z in ZONES) - sum(
            cfg[f"HullLoss.{z}.OnFire"] for z in fire)

    patch_decision = {}           # zone -> (will, ready_at, progress)
    fire_decision = {}

    def hit(z, t, key, sev="Light"):
        """ShipDamageComponent::ApplyHit: Light steps Intact/Fixed -> Dented -> Holed (a patch pops); Heavy -> Holed."""
        r.hits += 1
        s = st[z]
        st[z] = "Holed" if sev == "Heavy" else ("Dented" if s in ("Intact", "Fixed") else "Holed")
        if st[z] == "Holed" and z not in PARTS:
            if z not in patch_decision or s != "Holed":
                counter["n"] += 1
                will = rng.random(f"{key}.patch") < p["do_job"]
                patch_decision[z] = [will, t + p["delay"] * (0.5 + rng.random(f"{key}.pdelay")), 0.0]
        if z in FIRE_KEY and st[z] == "Holed" and z not in fire:
            if rng.random(f"{key}.fire") < cfg["FireChance." + FIRE_KEY[z]]:
                fire[z], spreads[z] = t, 0
                will = rng.random(f"{key}.dofire") < p["do_fire"]
                fire_decision[z] = [will, t + p["delay"] * 0.5 * (0.5 + rng.random(f"{key}.fdelay")), 0.0]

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
    clamp = cruise_end + EVENTS_S[kind] + ARRIVAL_S
    outside = None                # [phase, remaining, job_zone]
    ri = 0
    t = 0
    while t < clamp:
        # 1. rocks this second
        while ri < len(rocks) and rocks[ri][0] < t + 1:
            tr, k, size = rocks[ri]
            ri += 1
            if size == "junk":
                r.junk += 1
                if not flying or rng.random(f"dmg.junk{k}.catch") < JUNK_CATCH_PILOT:
                    junk_on += 1                              # SetNoseJunk: a splat, no damage, no kick
                continue
            if flying:
                ph = skill * SPEED_MULT[mode]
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
                ph = HIT_P_AUTO[size] if isinstance(HIT_P_AUTO, dict) else HIT_P_AUTO
            if rng.random(f"dmg.rock{k}.hit") < ph:
                contacts += 1
                if tr - last_damage_t < cfg["Field.InvulnerableSeconds"]:
                    r.glance += 1                         # glancing blow: spent, a near-miss kick, no damage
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
        # 2. fires spread
        for z in list(fire):
            if t - fire[z] >= (spreads[z] + 1) * cfg["FireSpreadSeconds"]:
                spreads[z] += 1
                nb = NEIGHBOURS[z]
                tgt = nb[min(int(rng.random(f"dmg.spread.{z}.{spreads[z]}") * len(nb)), len(nb) - 1)]
                hit(tgt, t, f"dmg.spread.{z}.{spreads[z]}")
        # 3. tow?
        if hull() <= 0:
            r.towed = True
            break
        # 4. who can work this second
        in_field = flying and t < field_end
        pilot_busy = in_field or (flying and not pilot_helps)
        manual_arrival = t >= cruise_end + EVENTS_S[kind]       # the docking approach: someone at the yoke if manual
        workers = players - (1 if pilot_busy else 0) - (1 if spotter and in_field else 0)
        if manual_arrival and not pilot_busy:
            workers -= 0.5                                     # half the time someone is flying the approach
        if outside is not None:
            workers -= 1
        workers = max(workers, 0.0)
        if kind in PAX_KINDS and t < cruise_end:
            workers *= (1.0 - p["service"])
        if blowout and cruise_end + BLOWOUT_BUSY[0] <= t < cruise_end + BLOWOUT_BUSY[1]:
            workers = 0.0
        # 5. inside work: fires first, then holes (cabin first on a passenger run, the hold first on cargo)
        budget = workers
        for z in sorted(fire, key=lambda q: fire[q]):
            will, ready, prog = fire_decision[z]
            if not will or t < ready or budget <= 0:
                continue
            use = min(budget, FIRE_PS - prog)
            budget -= use
            used["ps"] += use if t < cruise_end else 0.0
            fire_decision[z][2] = prog + use
            if fire_decision[z][2] >= FIRE_PS - 1e-9:
                del fire[z]
        order = (["CabinPort", "CabinStarboard", "EngineBay", "Nose", "CargoHold"] if kind in PAX_KINDS
                 else ["CargoHold", "EngineBay", "CabinPort", "CabinStarboard", "Nose"])
        slow = SOLO_PATCH_SLOW if workers < 2 else 1.0
        for z in order:
            if st[z] != "Holed" or z not in patch_decision or budget <= 0:
                continue
            will, ready, prog = patch_decision[z]
            if not will or t < ready:
                continue
            need = PATCH_PS * slow
            use = min(budget, need - prog)
            budget -= use
            used["ps"] += use if t < cruise_end else 0.0
            patch_decision[z][2] = prog + use
            if patch_decision[z][2] >= need - 1e-9:
                st[z] = "Patched"
                del patch_decision[z]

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

        left = clamp - t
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
        # 7. in-flight effects
        if kind in PAX_KINDS:
            for z in ("CabinPort", "CabinStarboard"):
                if st[z] == "Holed":
                    r.effects += AIR_LEAK_PER_S
                if z in fire:
                    r.effects += CABIN_FIRE_PER_S
        # skip quiet seconds
        t += 1
        quiet = (not fire and outside is None and all(st[z] in ("Intact", "Fixed") for z in ZONES)
                 and not (scrape_junk and junk_on))
        if quiet and ri < len(rocks):
            t = max(t, int(rocks[ri][0]))
        elif quiet and ri >= len(rocks) and not p.get("crawl"):
            break

    # Late arrival (UPayoutComponent::CheckLateArrival): only on a leg whose field woke; the AUTO schedule plus the
    # grace plus LateArrivalGracePerHitSeconds per damaging field hit (HitsLight + HitsHeavy; glancing blows, fire spread
    # and the docking bump do not count)
    r.behind_s = behind
    r.allowed_s = cfg["LateArrivalGraceSeconds"] + grace_per_hit * r.field_hits
    if field_on and behind > r.allowed_s and OPT["late_fee"] and not p.get("no_late_fee"):
        r.late_arrival = cfg["LateArrivalFee"]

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

    # Docking (F7)
    if not r.towed:
        manual = rng.random("dmg.manualdock") < p["manual_dock"]
        if manual:
            pb = p["bump"]
            if st["Nose"] == "Holed":
                pb *= 1.5
            if st["ThrusterLeft"] == "Holed" or st["ThrusterRight"] == "Holed":
                pb *= 1.3
            if rng.random("dmg.bump") < min(pb, 1.0):
                r.bump = True
                hit("Nose", clamp, "dmg.bumphit")
                r.dock_fee += cfg["DockingBumpFee"]
                r.effects += KICK_COST[kind]
        else:
            r.dock_fee += cfg["AssistedDockingFee"]
        if kind in CARGO_KINDS and st["CargoHold"] == "Holed" and crates:
            for i, c in enumerate(crates):
                if c.outcome != "delivered" or c.damaged:
                    continue
                if (rng.random(f"dmg.hold{i}.loose") < HOLD_LOOSE_P and
                        rng.random(f"dmg.hold{i}.dmg") < LOOSE_DAMAGE_P):
                    pay = cargo.pay_of(cfg, c.type) * (cfg["LatePayMultiplier"] if c.late else 1.0)
                    r.effects += round(pay * (1 - cfg["DamagedPayMultiplier"]))
        r.repair = sum(price(cfg, z, st[z]) for z in ZONES) + sum(cfg[f"RepairPrice.{z}.OnFire"] for z in fire)
        r.junk_left = junk_on
        r.repair += OPT["windshield_fee"] * junk_on
    else:
        r.repair = cfg["TowFee"]
        r.dock_fee = 0.0
    r.hull = max(0.0, hull())
    r.states = dict(st)
    r.fires = len(fire)
    if kind in PAX_KINDS:
        r.effects += used["ps"] * SERVICE_COST_PER_PS
    r.total = r.repair + r.dock_fee + r.late_arrival + r.effects
    return r


def mood_money(cfg, base, d):
    """Fare change from the field's mood deltas (Cruise, before Shore Leave's clamp), per passenger, in bands."""
    if not base.moods:
        return 0.0
    F = pax.fare(cfg)
    delta = 0.0
    for i, (pre, fin) in enumerate(base.moods):
        dm = d.mood_all + d.mood_pax[i]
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
    ratio = net / (best + hazard)
    blocked = base.net >= 0 and base.ratio >= cfg["RatingExemplaryRatio"] and base.stamp != "EXEMPLARY"
    if net >= 0 and ratio >= cfg["RatingExemplaryRatio"] and not blocked and not dmg.towed:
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
        stamps={s: sum(r.stamp == s for r in rows) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")})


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
    worst = sum(loss(cfg, z, "Holed") for z in ZONES)
    ok = worst == cfg["HullMax"] and all(
        loss(cfg, z, "Dented") < cfg[f"HullLoss.{z}.Patched"] < loss(cfg, z, "Holed") for z in hull_zones)
    ck.check("D3 hull: every zone at its worst = HullMax exactly; Dented < Patched < Holed", ok,
             f"sum of worst states {worst:.0f} of {cfg['HullMax']:.0f}")
    mb = max_repair_bill(cfg)
    ck.check("D4 tow fee above the largest possible repair bill (every zone worst + every fire)", cfg["TowFee"] > mb,
             f"tow {cfg['TowFee']:.0f} vs max bill {mb:.0f}")
    ck.check("D5 a docking bump costs more than paying for AUTO docking, whatever the nose state",
             cfg["DockingBumpFee"] > cfg["AssistedDockingFee"],
             f"bump {cfg['DockingBumpFee']:.0f} (+ nose hit + kick) vs AUTO {cfg['AssistedDockingFee']:.0f}")
    ck.check("D5b late arrival is a nudge (<= launch slot fee x1, < any patch saving)",
             cfg["LateArrivalFee"] <= cfg["PreflightChecksLateFee"] and cfg["LateArrivalFee"] < min(save.values()),
             f"{cfg['LateArrivalFee']:.0f}")
    after = cfg["Field.CruiseSecondsWithField"] - (FIELD_START_S + field_len_s("cruise")) + ARRIVAL_S
    trip = EVA_OUT_S + EVA_IN_S + OUT_JOB_S["rivet"]
    ck.check("D16a a 90 s cargo Cruise leaves room after the field (10-30 s) for one EVA trip before the clamps",
             after >= trip, f"{after:.0f} s from the field's end to the clamps vs one trip (out, one rivet, in) {trip} s")


def main():
    global CROSSER_MULT, HIT_P_AUTO, PILOT_THREAT_SCALE, NEAR_SCALE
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
    ap.add_argument("--zone-shares", default="", help="e.g. Nose=0.25,Antenna=0.15,... (the F4.9 soak histogram)")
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
    CRUISE_S["cargo"] = int(args.cargo_cruise if args.cargo_cruise is not None else cfg["Field.CruiseSecondsWithField"])
    CRUISE_S["passenger"] = int(max(cfg["CruiseSeconds.Passenger"], cfg["Field.CruiseSecondsWithField"]))
    CROSSER_SIZES["crew"] = CROSSER_SIZES["crew"][:int(cfg["Field.CrosserCount"])]
    CROSSER_SIZES["solo"] = CROSSER_SIZES["solo"][:int(cfg["Field.CrosserCountSolo"])]
    OPT.update(late_fee=not args.no_late_fee, ride=not args.no_ride, windshield_fee=args.windshield_fee,
               loose_mult=args.loose_mult)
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
    print("Zone shares: " + ", ".join(f"{z} {ZONE_WEIGHTS[z]*100:.0f}%" for z in ZONES))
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
                  f"(field moods {s['mood']:.0f}), p90 damage {s['dmg_p90']:.0f}, bump {s['bump']*100:.0f}%, "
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
        ck.check(f"D13 {kind}: ramming the dock loses to paying for AUTO docking",
                 strat[(kind, 'ram the dock every time')]["mean"] < strat[(kind, 'always let AUTO dock (pay the fee)')]["mean"],
                 f"{strat[(kind, 'ram the dock every time')]['mean']:.0f} vs "
                 f"{strat[(kind, 'always let AUTO dock (pay the fee)')]['mean']:.0f}")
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
    ck.check("D20 the late arrival fee never hits AUTO (1, 2, 4 players, both runs; every run inside the grace)",
             all(x["late_share"] == 0 and x["late_margin"] > 0 for x in autos),
             f"AUTO late on {max(x['late_share'] for x in autos)*100:.2f}% of runs; most behind the schedule "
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
    ok = ck.report()
    print(f"\n{'ALL RULES PASS' if ok else 'SOME RULES FAIL'}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
