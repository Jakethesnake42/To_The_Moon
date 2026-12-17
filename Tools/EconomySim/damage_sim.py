"""
Milestone 4F ship damage sim (To the Moon, Gopher Spacelines): stages F3 (damage zones, repair bill, tow), F4 (the
asteroid field), F5/F6 (inside and outside repairs) and F7 (docking fees).

Plays the cargo run (run_sim.py) and the passenger run (passenger_sim.py) exactly as before, then layers one asteroid
field, fires, repairs, docking and the repair bill on top of each run, with the same run seeds. Prints:
  - hits per run: AUTO through the field vs a decent pilot, and per crew profile,
  - net profit and Gibby's stamps before and after damage, for clean / sloppy / chaotic crews and 1, 2, 4 players,
  - a strategy table (AUTO through the field, never repair, patch only, let fires burn, ram the dock, fly into rocks
    and fix everything, crawl to buy repair time, ...),
  - PASS/FAIL checks of the damage rules in Docs/Economy.md ("Ship damage"), exit code 1 if any fails.

Money comes from Data/Milestone4F_Damage.csv plus the milestone 3 and 4 CSVs for the base runs. Hit odds, repair
times, crew behaviour and the money value of in-flight effects (air leak moods, loose crates) are GUESSES: see the
constants below, and replace them with playtest numbers.

Usage:  python damage_sim.py [--runs 10000] [--seed 1] [--players 2] [--field-chance 1.0]
"""

import argparse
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
# F4 asteroid field (GUESSES). One field per run, in Cruise, on both run types.
# ---------------------------------------------------------------------------------------------------------------------
FIELD_START_S = 10            # seconds into Cruise
FIELD_LEN_S = 20
FIELD_ROCKS = 8               # rocks whose path crosses the lane centre (the rest drift past whatever you do)
HIT_P_AUTO = 0.50             # AUTO never dodges: half the crossing rocks still hit (the other half pass a few m off)
SPOTTER_MULT = 0.7            # 3+ players: a spotter at a porthole calls what the radar and windshield miss
# Flying a damaged ship is harder (F7 effects): multipliers on the pilot's hit chance for the rest of the field
BLIND_MULT, NO_RADAR_MULT, THRUSTER_MULT = 1.3, 1.4, 1.15
ZONE_WEIGHTS = {"Nose": 0.24, "CabinPort": 0.12, "CabinStarboard": 0.12, "CargoHold": 0.10, "EngineBay": 0.06,
                "ThrusterLeft": 0.10, "ThrusterRight": 0.10, "Antenna": 0.16}   # rocks come from ahead

# Timeline (seconds from Cruise start). Cargo: Cruise 45, In-flight Events 1, Arrival to the clamps 14.
# Passenger: Cruise 120, In-flight Events 30 (the blowout on half the runs keeps the crew busy ~20 s), Arrival 14.
CRUISE_S = {"cargo": 90, "passenger": 120, "mixed": 120}   # cargo: 45 in the build today; 90 for a leg with a field
EVENTS_S = {"cargo": 1, "passenger": 30, "mixed": 30}         # mixed runs fly the passenger timeline (mixed_sim.py)
PAX_KINDS, CARGO_KINDS = ("passenger", "mixed"), ("cargo", "mixed")
ARRIVAL_S = 14
BLOWOUT_BUSY = (5, 25)        # seconds into In-flight Events with no repair work on a blowout run
CRAWL_EXTRA_S = 60            # "crawl to buy repair time": a slow leg adds this much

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
SERVICE_COST_PER_PS = 1.0     # passenger: each person-second spent repairing in Cruise is a want not served (thorough
                              # vs "never serve a want" is worth ~220 a run in passenger_sim; this is the marginal value)

# ---------------------------------------------------------------------------------------------------------------------
# Crew profiles (GUESSES). skill = the pilot's hit chance per crossing rock when flying the field.
# ---------------------------------------------------------------------------------------------------------------------
PROFILES = {
    "clean": dict(fly_field=0.95, skill=0.15, pilot_helps=0.9, do_job=0.97, do_fire=1.0, delay=5, eva=0.9,
                  eva_judgement=1.0, manual_dock=0.85, bump=0.10, service=0.35),
    "sloppy": dict(fly_field=0.70, skill=0.25, pilot_helps=0.6, do_job=0.65, do_fire=0.85, delay=15, eva=0.45,
                   eva_judgement=0.5, manual_dock=0.65, bump=0.30, service=0.25),
    "chaotic": dict(fly_field=0.50, skill=0.40, pilot_helps=0.4, do_job=0.35, do_fire=0.6, delay=30, eva=0.15,
                    eva_judgement=0.2, manual_dock=0.60, bump=0.55, service=0.15),
}

# A competent (clean) crew that always takes one shortcut or tries one trick with the ship.
STRATEGIES = {
    "thorough (fly the field, fix everything, dock by hand)": {},
    "AUTO through the field, fix everything": {"fly_field": 0.0},
    "fly the field, never repair anything": {"do_job": 0.0, "do_fire": 0.0, "eva": 0.0},
    "fly, patch and put out fires, never go outside": {"eva": 0.0},
    "AUTO through the field, never repair": {"fly_field": 0.0, "do_job": 0.0, "do_fire": 0.0, "eva": 0.0},
    "let fires burn (repair the rest)": {"do_fire": 0.0},
    "always let AUTO dock (pay the fee)": {"manual_dock": 0.0},
    "ram the dock every time": {"manual_dock": 1.0, "bump": 1.0},
    "fly into rocks, then fix everything (damage farm)": {"skill": 0.8},
    "crawl to buy repair time when damaged": {"crawl": True},
}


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


class DamageResult:
    __slots__ = ("field_hits", "hits", "towed", "repair", "dock_fee", "bump", "late_arrival", "effects", "hull",
                 "states", "fires", "flying", "total")


def damage_run(cfg, p, players, rng, kind, crates=None, field_on=True):
    """One run's ship: the asteroid field, fires, repairs until the clamps lock, docking, the bill."""
    st = {z: "Intact" for z in ZONES}
    fire, spreads = {}, {}
    r = DamageResult()
    r.field_hits = r.hits = 0
    r.towed = r.bump = False
    r.dock_fee = r.late_arrival = r.effects = 0.0
    counter = {"n": 0}
    used = {"ps": 0.0}

    def hull():
        return cfg["HullMax"] - sum(loss(cfg, z, st[z]) for z in ZONES) - sum(
            cfg[f"HullLoss.{z}.OnFire"] for z in fire)

    patch_decision = {}           # zone -> (will, ready_at, progress)
    fire_decision = {}

    def hit(z, t, key):
        r.hits += 1
        s = st[z]
        st[z] = "Dented" if s in ("Intact", "Fixed") else "Holed"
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
    pilot_helps = rng.random("dmg.pilothelps") < p["pilot_helps"]
    eva_will = rng.random("dmg.eva") < p["eva"]
    eva_misjudge = rng.random("dmg.evamisjudge") >= p["eva_judgement"]
    blowout = kind in PAX_KINDS and rng.random("dmg.blowout") < 0.5
    spotter = flying and players >= 3

    rocks = []
    if field_on:
        rocks = sorted((FIELD_START_S + FIELD_LEN_S * rng.random(f"dmg.rock{k}.t"), k) for k in range(FIELD_ROCKS))
    field_end = FIELD_START_S + FIELD_LEN_S
    cruise_end = CRUISE_S[kind]
    crawl_checked = False
    clamp = cruise_end + EVENTS_S[kind] + ARRIVAL_S
    outside = None                # [phase, remaining, job_zone]
    ri = 0
    t = 0
    while t < clamp:
        # 1. rocks this second
        while ri < len(rocks) and rocks[ri][0] < t + 1:
            _, k = rocks[ri]
            ri += 1
            if flying:
                ph = p["skill"]
                if spotter:
                    ph *= SPOTTER_MULT
                if st["Nose"] == "Holed":
                    ph *= BLIND_MULT
                if st["Antenna"] == "Holed":
                    ph *= NO_RADAR_MULT
                for th in ("ThrusterLeft", "ThrusterRight"):
                    if st[th] == "Holed":
                        ph *= THRUSTER_MULT
                ph = min(ph, 0.95)
            else:
                ph = HIT_P_AUTO
            if rng.random(f"dmg.rock{k}.hit") < ph:
                u, acc, zone = rng.random(f"dmg.rock{k}.zone"), 0.0, ZONES[-1]
                for z in ZONES:
                    acc += ZONE_WEIGHTS[z]
                    if u < acc:
                        zone = z
                        break
                r.field_hits += 1
                hit(zone, t, f"dmg.rock{k}")
        # crawl: decided once, when the field is behind you
        if p.get("crawl") and not crawl_checked and t >= field_end:
            crawl_checked = True
            if any(st[z] not in ("Intact", "Fixed") for z in ZONES):
                cruise_end += CRAWL_EXTRA_S
                clamp += CRAWL_EXTRA_S
                r.late_arrival = cfg["LateArrivalFee"]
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
                    if st[jz] == "Holed" and jz not in PARTS:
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
        if (not fire and outside is None and ri < len(rocks) and
                all(st[z] in ("Intact", "Fixed") for z in ZONES)):
            t = max(t, int(rocks[ri][0]))
        elif (not fire and outside is None and ri >= len(rocks) and
              all(st[z] in ("Intact", "Fixed") for z in ZONES) and not p.get("crawl")):
            break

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


# ---------------------------------------------------------------------------------------------------------------------
class Row:
    __slots__ = ("net", "stamp", "base_net", "dmg")


def restamp(cfg, base, dmg, best):
    """Gibby's stamp after the damage lines. A base run that was blocked from EXEMPLARY (something lost or left)
    stays blocked; a TOWED run can never be EXEMPLARY."""
    net = base.net - dmg.total
    ratio = net / best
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
        d = damage_run(cfg, dmg_p, players, rng, kind, cr, field_on)
        rows.append(restamp(cfg, b, d, best))
    return rows


def summ(rows):
    n = len(rows)
    nets = [r.net for r in rows]
    base = [r.base_net for r in rows]
    return dict(
        base_mean=statistics.mean(base), base_loss=sum(x < 0 for x in base) / n,
        mean=statistics.mean(nets), p10=cargo.pct(nets, 0.1), p50=cargo.pct(nets, 0.5), p90=cargo.pct(nets, 0.9),
        loss=sum(x < 0 for x in nets) / n,
        dmg=statistics.mean(r.dmg.total for r in rows), repair=statistics.mean(r.dmg.repair for r in rows),
        dock=statistics.mean(r.dmg.dock_fee for r in rows), eff=statistics.mean(r.dmg.effects for r in rows),
        dmg_p90=cargo.pct([r.dmg.total for r in rows], 0.9),
        hits=statistics.mean(r.dmg.hits for r in rows), fhits=statistics.mean(r.dmg.field_hits for r in rows),
        tow=sum(r.dmg.towed for r in rows) / n, bump=sum(r.dmg.bump for r in rows) / n,
        hull=statistics.mean(r.dmg.hull for r in rows), hull_min=min(r.dmg.hull for r in rows),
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


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=10000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--field-chance", type=float, default=1.0, help="share of runs with an asteroid field")
    ap.add_argument("--cargo-cruise", type=float, default=CRUISE_S["cargo"],
                    help="cargo Cruise length in s (today 45; 90 is the recommendation for a leg with a field)")
    ap.add_argument("--m3", default=os.path.join(HERE, "..", "..", "Data", "Milestone3_Economy.csv"))
    ap.add_argument("--m4", default=os.path.join(HERE, "..", "..", "Data", "Milestone4_Passengers.csv"))
    ap.add_argument("--csv", default=os.path.join(HERE, "..", "..", "Data", "Milestone4F_Damage.csv"))
    args = ap.parse_args()
    cfg = load_all(args.m3, args.m4, args.csv)
    CRUISE_S["cargo"] = int(args.cargo_cruise)
    P, N, S, FC = args.players, args.runs, args.seed, args.field_chance
    ck = cargo.Checker()

    print("=" * 120)
    print(f"To the Moon - milestone 4F ship damage sim | {N} runs per row | seed {S} | {P} players | "
          f"field on {FC*100:.0f}% of runs | Cruise: cargo {CRUISE_S['cargo']} s, passenger {CRUISE_S['passenger']} s")
    print(f"Max possible repair bill {max_repair_bill(cfg):.0f} | tow {cfg['TowFee']:.0f} | AUTO dock "
          f"{cfg['AssistedDockingFee']:.0f} | bump {cfg['DockingBumpFee']:.0f} | best possible net "
          f"{cargo.best_possible_net(cfg):.0f} (both runs)")
    print("=" * 120)

    print("\n1. Hits per run (asteroid field + fire spread + docking bump), clean crew, 2 players")
    for kind in ("cargo", "passenger"):
        for label, over in (("AUTO through the field", {"fly_field": 0.0}), ("decent pilot (clean)", {}),
                            ("decent pilot + spotter (4 players)", {})):
            p = dict(PROFILES["clean"]); p.update(over)
            pl = 4 if "spotter" in label else 2
            s = summ(run_layer(cfg, kind, "clean", p, pl, N // 2, S, FC))
            print(f"  {kind:<10} {label:<36} field hits {s['fhits']:.2f} | all hits {s['hits']:.2f} | "
                  f"bill {s['repair']:.0f} | hull at the clamps {s['hull']:.0f}")
        for name in ("sloppy", "chaotic"):
            s = summ(run_layer(cfg, kind, name, PROFILES[name], 2, N // 2, S, FC))
            print(f"  {kind:<10} {name + ' crew':<36} field hits {s['fhits']:.2f} | all hits {s['hits']:.2f} | "
                  f"bill {s['repair']:.0f} | hull at the clamps {s['hull']:.0f}")

    prof = {}
    print(f"\n2. Crew profiles, {P} players. base = net before damage; dmg = repair bill + docking + effects")
    for kind in ("cargo", "passenger"):
        print(f"  {kind:<44} {HDR}")
        for name in PROFILES:
            s = summ(run_layer(cfg, kind, name, PROFILES[name], P, N, S, FC))
            s["base_stamps"] = base_stamps(cfg, kind, name, P, N, S)
            prof[(kind, name)] = s
            print("  " + fmt(name, s))
        for name in PROFILES:
            s = prof[(kind, name)]
            print(f"    {name}: mean repair {s['repair']:.0f}, docking {s['dock']:.0f}, effects {s['eff']:.0f}, "
                  f"p90 damage {s['dmg_p90']:.0f}, bump {s['bump']*100:.0f}%, EXEMPLARY "
                  f"{s['base_stamps']['EXEMPLARY']*100:.0f}% -> {s['stamps']['EXEMPLARY']*100:.0f}%")

    print("\n3. Crew size (prices do not scale with players)")
    size = {}
    for kind in ("cargo", "passenger"):
        print(f"  {kind:<44} {HDR}")
        for name in PROFILES:
            for pl in (1, 2, 4):
                s = summ(run_layer(cfg, kind, name, PROFILES[name], pl, N // 2, S, FC))
                size[(kind, name, pl)] = s
                print("  " + fmt(f"{name} x{pl}", s))

    print(f"\n4. Strategies: a clean {P}-player crew that always does one thing with the ship")
    strat, paired = {}, {}
    for kind in ("cargo", "passenger"):
        print(f"  {kind:<56} {'net':>6} {'dmg':>6} {'gap':>6} {'hits':>5} {'beats thorough':>15}")
        rows0 = None
        for name, over in STRATEGIES.items():
            p = dict(PROFILES["clean"]); p.update(over)
            rows = run_layer(cfg, kind, "clean", p, P, N, S, FC)
            if rows0 is None:
                rows0 = rows
            s = summ(rows)
            strat[(kind, name)] = s
            paired[(kind, name)] = sum(b.net > a.net for a, b in zip(rows0, rows)) / len(rows)
            gap = s["mean"] - strat[(kind, list(STRATEGIES)[0])]["mean"]
            print(f"  {name:<56} {s['mean']:>6.0f} {s['dmg']:>6.0f} {gap:>6.0f} {s['hits']:>5.2f} "
                  f"{paired[(kind, name)]*100:>14.1f}%")

    print("\n5. Tow stress test: how bad must it get? (chaotic 2-player crew, AUTO through the field, nobody repairs or")
    print("   fights fires; field rocks x1, x2, x3)")
    global FIELD_ROCKS
    rocks0 = FIELD_ROCKS
    worst = dict(PROFILES["chaotic"]); worst.update(fly_field=0.0, do_job=0.0, do_fire=0.0, eva=0.0)
    for mult in (1, 2, 3):
        FIELD_ROCKS = rocks0 * mult
        for kind in ("cargo", "passenger"):
            rows = run_layer(cfg, kind, "chaotic", worst, 2, N // 2, S, 1.0)
            s = summ(rows)
            towed = [r for r in rows if r.dmg.towed]
            tnet = statistics.mean(r.net for r in towed) if towed else float("nan")
            print(f"  {kind:<10} {FIELD_ROCKS:>2} crossing rocks: hits {s['hits']:.1f} | towed {s['tow']*100:5.2f}% | "
                  f"lowest hull {s['hull_min']:.0f} | mean damage {s['dmg']:.0f} | net of towed runs {tnet:.0f}")
    FIELD_ROCKS = rocks0

    print("\n6. Damage rules")
    static_rules(cfg, ck)
    T = list(STRATEGIES)[0]
    for kind in ("cargo", "passenger"):
        c, sl, ch = prof[(kind, "clean")], prof[(kind, "sloppy")], prof[(kind, "chaotic")]
        drop = (c["base_stamps"]["EXEMPLARY"] - c["stamps"]["EXEMPLARY"]) * 100
        lim = 10 if P >= 2 else 12          # solo clean crews already sit close to the EXEMPLARY line (cargo 2,227)
        ck.check(f"D6 {kind}: clean crews pay little (mean damage <= 250, EXEMPLARY drop <= {lim} pts, towed < 0.1%)",
                 c["dmg"] <= 250 and drop <= lim and c["tow"] < 0.001,
                 f"damage {c['dmg']:.0f}, EXEMPLARY -{drop:.1f} pts, towed {c['tow']*100:.2f}%")
        ck.check(f"D7 {kind}: sloppy crews feel it (mean damage >= 250) but mostly profit (mean > 0, loss <= 1/3)",
                 sl["dmg"] >= 250 and sl["mean"] > 0 and sl["loss"] <= 1 / 3,
                 f"damage {sl['dmg']:.0f}, net {sl['mean']:.0f}, loss {sl['base_loss']*100:.0f}% -> {sl['loss']*100:.0f}%")
        ck.check(f"D8 {kind}: chaotic crews pay the most (mean damage >= 500 and >= 1.5x sloppy); tow <= 3%",
                 ch["dmg"] >= 500 and ch["dmg"] >= 1.5 * sl["dmg"] and ch["tow"] <= 0.03,
                 f"damage {ch['dmg']:.0f}, towed {ch['tow']*100:.2f}%")
        best = max((k for k in STRATEGIES), key=lambda k: strat[(kind, k)]["mean"])
        ck.check(f"D9 {kind}: no ship strategy beats thorough on mean net", best == T, f"best: {best}")
        wb = max((k for k in STRATEGIES if k != T), key=lambda k: paired[(kind, k)])
        ck.check(f"D9b {kind}: no ship strategy beats thorough in >= 25% of runs", paired[(kind, wb)] < 0.25,
                 f"most often: '{wb}' {paired[(kind, wb)]*100:.1f}%")
        farm = "fly into rocks, then fix everything (damage farm)"
        ck.check(f"D10 {kind}: taking damage on purpose never pays (farm < thorough, beats it in < 10%)",
                 strat[(kind, farm)]["mean"] < strat[(kind, T)]["mean"] and paired[(kind, farm)] < 0.10,
                 f"{strat[(kind, farm)]['mean']:.0f} vs {strat[(kind, T)]['mean']:.0f}, "
                 f"beats {paired[(kind, farm)]*100:.1f}%")
        auto = "AUTO through the field, fix everything"
        ck.check(f"D11 {kind}: flying the field beats AUTO (gap >= 50, AUTO wins < 10% of runs)",
                 strat[(kind, T)]["mean"] - strat[(kind, auto)]["mean"] >= 50 and paired[(kind, auto)] < 0.10,
                 f"gap {strat[(kind, T)]['mean'] - strat[(kind, auto)]['mean']:.0f}, AUTO wins "
                 f"{paired[(kind, auto)]*100:.1f}%")
        nr = "AUTO through the field, never repair"
        ar = auto
        need = 300 if P >= 2 else 150      # solo: one pair of hands cannot fix four hits before the clamps
        ck.check(f"D12 {kind}: repairing in flight clearly pays (AUTO crew: fix vs never fix >= {need})",
                 strat[(kind, ar)]["mean"] - strat[(kind, nr)]["mean"] >= need,
                 f"gap {strat[(kind, ar)]['mean'] - strat[(kind, nr)]['mean']:.0f}")
        ck.check(f"D12b {kind}: going outside pays (fix everything > patch only)",
                 strat[(kind, T)]["mean"] > strat[(kind, 'fly, patch and put out fires, never go outside')]["mean"],
                 f"{strat[(kind, T)]['mean']:.0f} vs "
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
            ck.check(f"D15 {kind} x{pl}: clean damage <= 300; sloppy profits (mean > 0, loss <= 1/3, ADEQUATE+ >= 40%)",
                     s2["dmg"] <= 300 and s1["mean"] > 0 and s1["loss"] <= 1 / 3 and ok_st >= 0.40,
                     f"clean dmg {s2['dmg']:.0f}; sloppy net {s1['mean']:.0f}, loss {s1['base_loss']*100:.0f}% -> "
                     f"{s1['loss']*100:.0f}%, ADEQUATE or better {ok_st*100:.0f}%")
    ok = ck.report()
    print(f"\n{'ALL RULES PASS' if ok else 'SOME RULES FAIL'}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
