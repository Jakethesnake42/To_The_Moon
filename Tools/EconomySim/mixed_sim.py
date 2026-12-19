"""Mixed run sim (milestone 5, Docs/MixedRuns_Plan.md, stage 14): 4 passengers and 3 crates on one flight.

A mixed run is the cargo run and the passenger run played by the same crew at once, sharing one ship, one clock and
one bill. This sim plays both existing sims with the same run seed (so the shared checks, the door and the chaos draws
come out the same in both), then merges them under the mixed-run rules:

- Boarding and Pre-flight Checks are ONE phase each: the crates, the bags and the buckling are one pile of work on
  one clock (Mixed.BoardingSeconds, Mixed.PreflightChecksSeconds), billed as one late fee each.
- One checklist: the cargo checks plus SEAT BELTS. Shared consequences (hose, gyro, cart, door, shuttles) are billed
  once; the cabin's own consequence (passenger thrown from seat) is added.
- The turnaround: Cargo Unload and Shore Leave run side by side and the pump is open (see turnaround() for who does
  what with 1-4 players, "split" or "together"). Shore Leave is the passenger sim's stage 13 timeline (unbuckle, the
  walk out, 90 s free time, the horn, the round-up behaviours) with the herders the turnaround plan frees up; it is late
  if the last passenger is aboard after its timer. The pump slot starts with the Refuel phase, after the turnaround.
- One refuel, one fuel bill (the cargo sim's).
- Pay = (delivery pay + fares) x Mixed.ContractPayMultiplier (the "Combo Saver" rate). Best possible net = full delivery pay + full Fine fares
  - one full fill. EXEMPLARY needs nothing lost, left, towed or fetched on either side.
- The damage layer (damage_sim.py, kind "mixed") flies the passenger timeline (Cruise 120 s, the blowout on half the
  runs) through the asteroid field and hurts both the cabin and the hold: the field's moods (near misses, hits, thrown
  passengers, "What a ride!") and the F5 moods (air leak, smoke, bag plugs, foam) are priced in fares at the Combo Saver
  rate, repair time costs service, and the first hold hit pops a tie-down and frees a crate (F5.7). A mixed leg with a
  field pays the hazard pay (Field.HazardPay, flat, not x the Combo Saver rate) and it counts in the best possible net,
  as on the single runs (fixed 17 Dec 2026; before, mixed runs had neither).

Solo mixed contracts carry 2 passengers (Carry-on, Suitcase) and 2 crates (Small, Fragile); "CREW OF 2+ RECOMMENDED".

Run from the repo root:  python Tools/EconomySim/mixed_sim.py [--players 2] [--runs 10000] [--no-damage]
Exit code 1 if a mixed-run rule (M numbers) fails.
"""

import argparse
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402
import damage_sim as dmg  # noqa: E402

PUMP_TAIL_S = cargo.REFUEL_UNPLUG_HANG + cargo.REFUEL_DEPART_WALK
# Turnaround time model: the unload and the refuel are the cargo sim's; the shore leave round-up is the passenger
# sim's stage 13 timeline (passenger_sim.shore_leave, 18 Dec 2026; before it: 60 crew person-seconds after the horn).
# Run length (GUESSES, minutes, clean 2-player crew, for pay per minute only): boarding, checks, launch, flight, dock,
# unload/shore leave, refuel, payout. Cargo Cruise 90 s with a field; passenger and mixed fly 120 s + 30 s events; mixed
# boards for up to 240 s and its turnaround replaces the unload and shore leave.
# F7 docking station (18 Dec 2026): Arrival to the contact grows from about 14 s to about 64 s (clean crew by hand;
# AUTO's 18 s braking approach, 1d3c3f7), +0.8 min on every run type (was cargo 11, passenger 15, mixed 16.5).
# Stage 8 (18 Dec 2026): Ticket Check is 60 s of flight before the Cruise leg on passenger and mixed runs (was 1 s), +1.0
# min on both (was passenger 15.8, mixed 17.3).
RUN_MINUTES = {"cargo": 11.8, "passenger": 16.8, "mixed": 18.3}

# The contract (Docs/MixedRuns_Plan.md, capacity): 4 passengers and 3 crates in the aft hold; solo 2 and 2.
# --solo-full (MixedRuns_Plan economy item 9, 19 Dec 2026): until the solo contract (Should) is built, a solo player
# gets the full contract at the Combo Saver rate with the x1.25 timers.
SOLO_FULL = False
CRATES = {"crew": ["Small", "Fragile", "Heavy"], "solo": ["Small", "Fragile"]}
PAX_N = {"crew": 4, "solo": 2}
BAGS = {"crew": ["CarryOn", "Suitcase", "Suitcase", "Trunk"], "solo": ["CarryOn", "Suitcase"]}

# Who does what at the turnaround (both clocks start together; the pump is open). Each plan names who unloads, who
# rounds up (and when) and who refuels (and when). "split" is the plan's natural split; "together" does the halves
# one after the other with everyone (MixedRuns_Plan, money target 3).
PLANS = ("split", "together")


STRATEGIES = {
    "thorough (do every job)": ({}, {}),
    "leave the Heavy on the dock": ({"forfeit_types": {"Heavy"}}, {}),
    "leave the last passenger at the gate": ({}, {"leave_pax": 1}),
    "leave the Heavy AND the last passenger (lighten the load)": ({"forfeit_types": {"Heavy"}}, {"leave_pax": 1}),
    "throw every crate and bag": ({"rush": 1.0}, {"throw_bags": 1.0}),
    "skip every pre-flight check": ({"force_skip": set(cargo.CHECKS)}, {"force_skip": set(pax.CHECKS)}),
    "never buckle anyone": ({}, {"forget_buckle": 1.0, "rebuckle": 0.0}),
    "skip the straps (save boarding time)": ({"force_skip": {"straps"}}, {}),
    "depart with one passenger still ashore": ({}, {"fetch_n": 1}),
    "keep everyone belted, horn at once (nobody ashore)": ({}, {"no_shore": True}),
    "depart from the Turnaround without signing (tank full)": ({"depart_unsigned": "full"}, {}),
    "depart unsigned when both halves are done (skip the pump)": ({"depart_unsigned": "now"}, {}),
    "slow and thorough (late on every clock)": ({"speed": 2.0}, {"speed": 2.0, "shore_late": 1.0}),
    "slow, and sign the unload early": ({"speed": 2.0, "sign_early_if_late": True}, {"speed": 2.0}),
}
# The Turnaround shortcuts (MixedRuns_Plan economy items 7 and 8): they save turnaround time, so M14 also judges them
# per minute (the run length moves by the turnaround seconds saved against the thorough crew).
TURNAROUND_SHORTCUTS = ("depart with one passenger still ashore", "keep everyone belted, horn at once (nobody ashore)",
                        "depart from the Turnaround without signing (tank full)",
                        "depart unsigned when both halves are done (skip the pump)")
SIGN_S = 3.0          # GUESS: the walk to SIGN FOR DELIVERY on the berth and the 1 s hold, saved by not signing


def load(m3, m4, m4f, m5):
    cfg = dmg.load_all(m3, m4, m4f)
    for k, v in cargo.load_config(m5).items():
        cfg[k] = v
    return cfg


def contract(players):
    return "solo" if players == 1 and not SOLO_FULL else "crew"


def pay_mult(cfg, players):
    if players == 1 and not SOLO_FULL:
        return cfg["Mixed.SoloContractPayMultiplier"]
    return cfg["Mixed.ContractPayMultiplier"]


def best_possible_net(cfg, players=2):
    k = contract(players)
    pay = sum(cargo.pay_of(cfg, t) for t in CRATES[k]) + PAX_N[k] * cfg["Fare"]
    return pay * pay_mult(cfg, players) - cargo.full_fill_litres(cfg) * cfg["DepotFuelPricePerLitre"]


def turnaround(cfg, players, plan, unload_s, refuel_s_by, speed):
    """Who does what at the turnaround, from the docking clamp (time 0). unload_s(n) = unload length with n hands (the
    cargo sim's, chaos included); refuel_s_by(n) = pump job length with n hands (clipped flow when alone). Stage 13
    (18 Dec 2026): the passengers must be unbuckled before they can walk out, and the round-up is the passenger sim's
    timeline (pax.shore_leave), so this returns (unbucklers, plan_of, tl): plan_of(unbuckle ends) gives the rear door,
    the herders and the door minder to the passenger sim, and fills tl with the unload end (u) and the refuel end (f;
    or after=True and the refuel's length when everyone refuels after the round-up)."""
    walk = lambda m: m / pax.CREW_MS * speed  # noqa: E731
    seat_door = pax.SEAT_TO_INNER_M + pax.INNER_TO_REAR_M
    tl = {}
    unb = [pax.COCKPIT_TO_CABIN_S]
    if players == 1:                         # unbuckle, open the door, unload, refuel, then the horn and the stragglers
        def plan_of(ends):
            door = ends[0] + walk(seat_door) + pax.ACTION_S
            u = door + unload_s(1)
            f = u + refuel_s_by(1)
            tl.update(u=u, f=f, after=False)
            return dict(door=door, herders=[(f, "pump")], minder=False, refuel_end=f)
        return unb, plan_of, tl
    door = pax.DOCKER_DOOR_S * speed         # the docker is aft: the rear door opens at once for the unload
    if plan == "together" or players == 2:
        def plan_of(ends):
            lag = (ends[0] + walk(seat_door)) / players          # the unbuckler joins the unload late
            u = unload_s(players) + lag
            if plan == "together":                           # everyone unloads, everyone rounds up, everyone refuels
                tl.update(u=u, f=None, after=True, refuel=refuel_s_by(players))
                return dict(door=door, herders=[(u, "door")] * players, minder=players >= 3, refuel_end=None)
            f = u + refuel_s_by(1)                           # 2: both unload; one rounds up, the other refuels
            tl.update(u=u, f=f, after=False, lone_pump=True)
            return dict(door=door, herders=[(u, "door"), (f, "pump")], minder=False, refuel_end=f)
        return unb, plan_of, tl

    def plan_of(ends):                       # 3-4: one unbuckles and minds the lounge; two unload
        lounge = (ends[0] + walk(seat_door + 12), "lounge")
        u = unload_s(2)
        if players == 3:                     # the two unloaders refuel together after the unload (full flow)
            f = u + refuel_s_by(2)
            tl.update(u=u, f=f, after=False)
            return dict(door=door, herders=[lounge, (f, "pump"), (f, "pump")], minder=False, refuel_end=f)
        f = refuel_s_by(1)                   # 4: the fourth refuels from the start; the unloaders mind the door after
        tl.update(u=u, f=f, after=False, lone_pump=True)
        return dict(door=door, herders=[lounge, (u, "door"), (u, "door"), (f, "pump")], minder=True, refuel_end=f)
    return unb, plan_of, tl


class MixedBill:
    __slots__ = ("pay", "bonuses", "fees", "net", "ratio", "stamp", "blocked", "late", "dmg", "base_net",
                 "turnaround_s")


def stamp_of(cfg, net, best, blocked):
    ratio = net / best
    if net >= 0 and ratio >= cfg["RatingExemplaryRatio"] and not blocked:
        return "EXEMPLARY"
    if net >= 0 and ratio >= cfg["RatingAdequateRatio"]:
        return "ADEQUATE"
    return "SEE ME"


# 14b (19 Dec 2026): the mixed template's own clocks (Data/Milestone5_Mixed.csv), read in place of the single-run rows
# while a mixed run is played: the dock clock (Phases[CargoUnload]), the shore clock (new template fields; shore leave
# owns it inside the Turnaround) and the pump slot (Phases[Refuel]).
MIXED_CLOCKS = {"CargoUnloadSeconds": "Mixed.DockClockSeconds", "CargoUnloadLateFee": "Mixed.DockClockLateFee",
                "ShoreLeaveSeconds": "Mixed.ShoreClockSeconds", "ShoreLeaveLateFee": "Mixed.ShoreClockLateFee",
                "PumpSlotSeconds": "Mixed.PumpSlotSeconds", "PumpSlotLateFee": "Mixed.PumpSlotLateFee"}


def mixed_run(cfg, cp, pp, players, seed_i, damage_p=None, plan="split"):
    saved = {k: cfg[k] for k in MIXED_CLOCKS}
    for k, m in MIXED_CLOCKS.items():
        cfg[k] = cfg.get(m, cfg[k])
    try:
        return _mixed_run(cfg, cp, pp, players, seed_i, damage_p, plan)
    finally:
        cfg.update(saved)


def _mixed_run(cfg, cp, pp, players, seed_i, damage_p=None, plan="split"):
    tm = cargo.timer_mult(cfg, players)
    neff = cargo.n_eff(players)
    k = contract(players)

    # --- the hold: the cargo sim, replayed (same dice) for the hands each job gets at the turnaround -------------------
    hold = {}

    def hold_run(nu, nr):
        if (nu, nr) not in hold:
            hold[(nu, nr)] = cargo.simulate(cfg, cp, players, cargo.Dice(seed_i), unload_players=nu,
                                            refuel_players=nr, crate_types=CRATES[k])
        return hold[(nu, nr)]

    used = {}

    def unload_s(n):
        used["u"] = n
        return hold_run(n, players).unload_seconds

    def refuel_s_by(n):
        used["r"] = n
        return hold_run(players, n).refuel_seconds

    speed = pp.get("speed", 1.0)
    unb, plan_of, tl = turnaround(cfg, players, plan, unload_s, refuel_s_by, speed)

    # --- the cabin (its shore leave timeline asks the turnaround plan for the door, the herders and the hold's jobs) ---
    saved_bags, saved_n = pax.BAGS, cfg["PassengerCount"]
    pax.BAGS = list(BAGS[k])
    cfg["PassengerCount"] = PAX_N[k]
    try:
        pax.BAG_LOOSE.clear()
        r = pax.simulate(cfg, pp, players, cargo.Dice(seed_i), shore_plan=lambda n: (unb, plan_of))
        pb = pax.bill(cfg, r)
    finally:
        pax.BAGS, cfg["PassengerCount"] = saved_bags, saved_n
    if "u" not in tl:                          # nobody aboard reached Shore Leave: the hold still turns round
        plan_of(list(unb))
    o = hold_run(used["u"], used["r"])         # the outcome with the hands that did the jobs
    r_end = r.shore.end if r.shore else 0.0
    t_end = max(tl["u"], r_end)
    f_end = t_end + tl["refuel"] if tl["after"] else tl["f"]
    if tl.get("lone_pump") and f_end > t_end:
        # Stage 13: the round-up often ends before a lone refueller (clipped flow) is done, and the pump slot starts
        # with the Refuel phase. Whoever is free walks to the pump and takes the second hand: full flow for the rest
        # (the last PUMP_TAIL_S of unplugging, hanging up and walking back do not halve).
        join = t_end + (pax.PUMP_TO_DOOR_M + pax.PUMP_EXTRA_M) / pax.CREW_MS * speed
        left = f_end - join - PUMP_TAIL_S
        if left > 0:
            f_end = join + left * cfg["ClippedFlowLitresPerSecond"] / cfg["FullFlowLitresPerSecond"] + PUMP_TAIL_S

    # --- 14b (MixedRuns_Plan, the Turnaround rules 1-3): the dock clock starts at the docking, like the shore clock, so
    # the signature time tl["u"] (the unbuckler's late start included) is what the dock fee and Quick turnaround read;
    # the cargo sim alone times the unload from the first hand in the hold. A signature stops the dock clock. ----------
    slot = cfg["CargoUnloadSeconds"] * tm
    du = cp.get("depart_unsigned")
    pump_skip = False
    if du:
        # Economy item 8: depart from the Turnaround with the receipt unsigned. Crates on the pad count as Delivered,
        # no Quick turnaround; the receipt freezes at the departure; the Refuel phase never starts (no pump slot).
        # "full": wait for the tank and both halves; "now": go when both halves are done and bill the fuel short.
        leave = max(t_end, f_end) if du == "full" else t_end
        if du == "now" and f_end > t_end:
            short = min(cargo.full_fill_litres(cfg),
                        max(0.0, f_end - t_end - PUMP_TAIL_S) * cfg["FullFlowLitresPerSecond"])
            if short > 0:
                o.pumped_l = max(0.0, o.pumped_l - short)
                o.shortfall_l += short
            f_end = t_end
        leave -= SIGN_S
        o.quick_turnaround = False
        if leave > slot and not o.unload_late:  # unsigned when the dock clock ran out: the fee, once
            o.unload_late = True
        t_end, f_end = leave, leave
        pump_skip = True
    elif tl["u"] > slot and not o.unload_late and not cp.get("sign_early_if_late"):
        o.unload_late = True                   # signed after the dock clock ran out, counting from the docking
        late_c = [c for c in o.crates if c.outcome == "delivered"]
        if late_c:
            late_c[-1].late = True             # the last crate down (approximation: one crate late)
    if o.quick_turnaround and tl["u"] > slot - cfg["QuickTurnaroundMinSecondsLeft"]:
        o.quick_turnaround = False
    cb = cargo.bill(cfg, o)

    # --- shared phases on one clock ----------------------------------------------------------------------------------
    board_t = max(r.last_seated, (o.board_work + r.board_work) / neff) + o.board_fixed
    boarding_late = board_t > cfg["Mixed.BoardingSeconds"] * tm
    belts_s = pax.PREFLIGHT_TASK_S["belts"] * cp.get("speed", 1.0)
    pf_t = (o.preflight_work + belts_s) / neff + o.preflight_fixed
    preflight_late = pf_t > cfg["Mixed.PreflightChecksSeconds"] * tm
    # the pump slot starts with the Refuel phase (after the turnaround); fuel pumped during the turnaround is free time
    pump_late = f_end > t_end + cfg["PumpSlotSeconds"] * tm and not pump_skip

    pay = (cb.pay + pb.pay) * pay_mult(cfg, players)
    bonuses = cfg["QuickTurnaroundBonus"] if o.quick_turnaround else 0.0
    bonuses += r.bonuses.get("Rescue", 0) + r.bonuses.get("Bounty", 0)
    if o.all_checks_true and r.checks_true and not preflight_late:
        bonuses += cfg["ByTheBookBonus"]

    fees = dict(cb.fees)
    fees["Late fees"] = (cfg["Mixed.BoardingLateFee"] * boarding_late
                         + cfg["Mixed.PreflightChecksLateFee"] * preflight_late
                         + cfg["CargoUnloadLateFee"] * o.unload_late
                         + cfg["ShoreLeaveLateFee"] * r.shore_late
                         + cfg["PumpSlotLateFee"] * pump_late)
    fees["Checklist consequences"] += r.thrown_fees
    fees["Passengers"] = r.fees.get("Passengers", 0)
    fees["Airlock and recovery"] = r.fees.get("Airlock and recovery", 0)

    b = MixedBill()
    b.pay, b.bonuses, b.fees = pay, bonuses, fees
    b.base_net = pay + bonuses - sum(fees.values())
    b.blocked = r.stamp_blockers > 0 or any(c.outcome != "delivered" for c in o.crates)
    b.late = dict(boarding=boarding_late, preflight=preflight_late, unload=o.unload_late, shore=r.shore_late,
                  pump=pump_late)
    b.turnaround_s = max(t_end, f_end)
    b.dmg = None
    total_dmg = 0.0
    towed = False
    hazard = 0.0
    if damage_p is not None:
        d = dmg.damage_run(cfg, damage_p, players, cargo.Dice(seed_i), "mixed", o.crates, True, len(pb.moods))
        # the field's and the F5 repairs' moods, priced in fares at the mixed rate (as damage_sim does for passengers)
        d.mood_cost = dmg.mood_money(cfg, pb, d) * pay_mult(cfg, players)
        d.mood_f5 = d.mood_cost - dmg.mood_money(cfg, pb, d, without_f5=True) * pay_mult(cfg, players)
        d.cough_mood = d.mood_cost - dmg.mood_money(cfg, pb, d, without_cough=True) * pay_mult(cfg, players)
        d.cough_cost += d.cough_mood                  # F7a: the engine's coughs (crates + moods), for the report
        d.effects += d.mood_cost
        d.total += d.mood_cost
        b.dmg = d
        total_dmg, towed = d.total, d.towed
        hazard = cfg.get("Field.HazardPay", 0.0)          # every damage-layer run flies a field leg
    b.pay += hazard
    b.base_net += hazard
    b.net = b.base_net - total_dmg
    if b.dmg is not None and b.dmg.failed:            # F7: waved off at the station: no pay, no fares, no bonuses
        b.net -= b.pay - hazard + b.bonuses           # hazard pay for the field leg is still paid
        towed = True                                   # blocks EXEMPLARY like a tow
    best = best_possible_net(cfg, players) + hazard
    b.ratio = b.net / best
    b.stamp = stamp_of(cfg, b.net, best, b.blocked or towed)
    return b


def run_many(cfg, cp, pp, players, runs, seed, damage_p, plan="split"):
    return [mixed_run(cfg, cp, pp, players, seed * 1_000_003 + i, damage_p, plan) for i in range(runs)]


def summ(bills):
    n = len(bills)
    nets = [b.net for b in bills]
    out = dict(mean=statistics.mean(nets), p10=cargo.pct(nets, 0.1), p50=cargo.pct(nets, 0.5),
               p90=cargo.pct(nets, 0.9), loss=sum(x < 0 for x in nets) / n,
               stamps={s: sum(b.stamp == s for b in bills) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")},
               late={k: sum(b.late[k] for b in bills) / n for k in bills[0].late},
               dmg=statistics.mean(b.dmg.total for b in bills) if bills[0].dmg is not None else 0.0,
               mood=statistics.mean(b.dmg.mood_cost for b in bills) if bills[0].dmg is not None else 0.0,
               mood_f5=statistics.mean(b.dmg.mood_f5 for b in bills) if bills[0].dmg is not None else 0.0)
    cats = {}
    for b in bills:
        for k, v in b.fees.items():
            cats[k] = cats.get(k, 0) + v / n
    out["fees"] = cats
    out["pay"] = statistics.mean(b.pay for b in bills)
    out["bonus"] = statistics.mean(b.bonuses for b in bills)
    out["turn"] = statistics.mean(b.turnaround_s for b in bills)
    return out


def fmt(name, s, w=58):
    st = s["stamps"]
    return (f"  {name:<{w}} {s['mean']:>6.0f} {s['p10']:>7.0f} {s['p50']:>7.0f} {s['p90']:>7.0f} {s['loss']:>7.1%} "
            f"{st['EXEMPLARY']:>7.1%} {st['ADEQUATE']:>7.1%} {st['SEE ME']:>7.1%}")


HDR = f"{'mean':>6} {'p10':>7} {'p50':>7} {'p90':>7} {'loss':>7} {'EXEMPL':>7} {'ADEQ':>7} {'SEE ME':>7}"


def single_run_means(cfg, prof, players, runs, seed, damage):
    """Mean net of the plain cargo and passenger runs (with the damage layer if on), for pay per minute."""
    out = {}
    for kind in ("cargo", "passenger"):
        if damage:
            s = dmg.summ(dmg.run_layer(cfg, kind, prof, dmg.PROFILES[prof], players, runs, seed))
            out[kind] = s["mean"]
        else:
            bills, _ = dmg.base_runs(cfg, kind, prof, players, runs, seed)
            out[kind] = statistics.mean(b.net for b in bills)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=10000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--no-damage", action="store_true", help="leave out the ship damage layer")
    ap.add_argument("--m3", default=os.path.join(HERE, "..", "..", "Data", "Milestone3_Economy.csv"))
    ap.add_argument("--m4", default=os.path.join(HERE, "..", "..", "Data", "Milestone4_Passengers.csv"))
    ap.add_argument("--m4f", default=os.path.join(HERE, "..", "..", "Data", "Milestone4F_Damage.csv"))
    ap.add_argument("--csv", default=os.path.join(HERE, "..", "..", "Data", "Milestone5_Mixed.csv"))
    ap.add_argument("--old-layout", action="store_true", help="the 15 m ship's walks (before the 26 m layout)")
    ap.add_argument("--cabin-rack", action="store_true", help="bags to the cabin's luggage rack (17 Dec timing; the "
                    "rack is in the hold since 14a)")
    ap.add_argument("--solo-full", action="store_true", help="a solo player gets the full contract (3 crates, 4 "
                    "passengers) at the Combo Saver rate, as built until the solo contract (Should) exists")
    a = ap.parse_args()
    pax.set_layout(old=a.old_layout, rack="cabin" if a.cabin_rack else "hold")
    global SOLO_FULL
    SOLO_FULL = a.solo_full
    cfg = load(a.m3, a.m4, a.m4f, a.csv)
    N, S, P = a.runs, a.seed, a.players
    damage = not a.no_damage
    best = best_possible_net(cfg, P)
    fails = []

    crew_only = set() if SOLO_FULL else {"M1", "M2", "M6", "M8", "M9", "M10", "M14"}

    def check(code, ok, text):
        if P == 1 and code in crew_only:
            print(f"  [SKIP] {code:<4} crew contract rule (solo plays the 2 + 2 contract)")
            return
        print(f"  [{'PASS' if ok else 'FAIL'}] {code:<4} {text}")
        if not ok:
            fails.append(code)

    hp_txt = f" + hazard pay {cfg.get('Field.HazardPay', 0):.0f} (field leg)" if damage else ""
    print("=" * 118)
    print(f"To the Moon - mixed run sim (milestone 5) | {N} runs | seed {S} | {P} players | damage layer "
          f"{'on' if damage else 'off'}")
    k = contract(P)
    if P == 1 and SOLO_FULL:
        print("Solo on the FULL contract (--solo-full): as built until the solo contract (Should) exists")
    print(f"Contract: {len(CRATES[k])} crates + {PAX_N[k]} passengers x {pay_mult(cfg, P)} | best possible net {best:.0f}{hp_txt} | "
          f"boarding {cfg['Mixed.BoardingSeconds']:.0f} s / {cfg['Mixed.BoardingLateFee']:.0f}, checks "
          f"{cfg['Mixed.PreflightChecksSeconds']:.0f} s / {cfg['Mixed.PreflightChecksLateFee']:.0f}")
    print("=" * 118)

    print(f"\n1. Crew profiles, {P} players\n  {'profile':<58} {HDR}")
    prof = {}
    for name in ("clean", "sloppy", "chaotic"):
        dp = dmg.PROFILES[name] if damage else None
        s = summ(run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], P, N, S, dp))
        prof[name] = s
        print(fmt(name, s))
        late = ", ".join(f"{k} {v:.0%}" for k, v in s["late"].items())
        fees = ", ".join(f"{k} {v:.0f}" for k, v in s["fees"].items() if v >= 1)
        print(f"    late: {late}\n    mean bill: {fees}, damage {s['dmg']:.0f} (moods in fares {s['mood']:.0f}, of "
              f"them F5 leak/smoke {s['mood_f5']:.0f}) | pay {s['pay']:.0f} (incl. hazard pay) | bonus {s['bonus']:.0f}")

    print(f"\n2. Crew size\n  {'profile / players':<58} {HDR}")
    size = {}
    for name in ("clean", "sloppy", "chaotic"):
        for pl in (1, 2, 4):
            dp = dmg.PROFILES[name] if damage else None
            s = summ(run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], pl, N // 2, S, dp))
            size[(name, pl)] = s
            print(fmt(f"{name} x{pl}", s))

    print(f"\n3. Against the single runs, {P} players (mean net; pay per minute uses guessed run lengths "
          f"{RUN_MINUTES})")
    ppm = {}
    for name in ("clean", "sloppy", "chaotic"):
        single = single_run_means(cfg, name, P, N // 2, S, damage)
        m = prof[name]["mean"]
        ppm[name] = dict(cargo=single["cargo"] / RUN_MINUTES["cargo"],
                         passenger=single["passenger"] / RUN_MINUTES["passenger"],
                         mixed=m / RUN_MINUTES["mixed"], single=single, sum=single["cargo"] + single["passenger"])
        print(f"  {name:<8} cargo {single['cargo']:>6.0f} ({ppm[name]['cargo']:>4.0f}/min) | passenger "
              f"{single['passenger']:>6.0f} ({ppm[name]['passenger']:>4.0f}/min) | mixed {m:>6.0f} "
              f"({ppm[name]['mixed']:>4.0f}/min) | cargo + passenger {ppm[name]['sum']:>6.0f}")

    print(f"\n4. Strategies: a clean {P}-player crew that always takes one shortcut (per minute: the mixed run length "
          f"{RUN_MINUTES['mixed']} min moved by the turnaround seconds saved)\n  {'strategy':<58} {HDR}"
          f" {'beats':>7} {'turn s':>7} {'/min':>6}")
    dp = dmg.PROFILES["clean"] if damage else None
    base_rows = None
    strat = {}
    for name, (cmod, pmod) in STRATEGIES.items():
        cp = dict(cargo.PROFILES["clean"], **cmod)
        pp = dict(pax.PROFILES["clean"], **pmod)
        rows = run_many(cfg, cp, pp, P, N // 2, S, dp)
        if base_rows is None:
            base_rows = rows
        beats = sum(b.net > a0.net for a0, b in zip(base_rows, rows)) / len(rows)
        s = summ(rows)
        t0 = strat["thorough (do every job)"][0]["turn"] if strat else s["turn"]
        s["ppm"] = s["mean"] / (RUN_MINUTES["mixed"] + (s["turn"] - t0) / 60.0)
        strat[name] = (s, beats)
        print(fmt(name, s) + f" {beats:>7.1%} {s['turn']:>7.0f} {s['ppm']:>6.0f}")

    print(f"\n5. The turnaround: split (the plan's natural split) vs together (unload, round up, refuel in turn), "
          f"clean crew\n  {'plan / players':<58} {HDR} {'beats':>7} {'turn s':>7}")
    split = {}
    dp = dmg.PROFILES["clean"] if damage else None
    for pl in (2, 3, 4):
        rows = {pn: run_many(cfg, cargo.PROFILES["clean"], pax.PROFILES["clean"], pl, N // 2, S, dp, pn) for pn in PLANS}
        beats = sum(a0.net > b0.net for a0, b0 in zip(rows["split"], rows["together"])) / len(rows["split"])
        sp, tg = summ(rows["split"]), summ(rows["together"])
        split[pl] = (sp, tg, beats)
        print(fmt(f"split x{pl}", sp) + f" {beats:>7.1%} {sp['turn']:>7.0f}")
        print(fmt(f"together x{pl}", tg) + f" {'':>7} {tg['turn']:>7.0f}")

    print("\n6. Mixed-run rules")
    c, sl, ch = prof["clean"], prof["sloppy"], prof["chaotic"]
    check("M1", best >= 1.5 * 2500, f"a perfect mixed run pays at least 1.5x a perfect single run ({best:.0f} vs 2500)")
    check("M2", ppm["clean"]["mixed"] > max(ppm["clean"]["cargo"], ppm["clean"]["passenger"]),
          f"clean crews earn the most per minute on mixed runs ({ppm['clean']['mixed']:.0f} vs cargo "
          f"{ppm['clean']['cargo']:.0f}, passenger {ppm['clean']['passenger']:.0f})")
    check("M3", c["stamps"]["EXEMPLARY"] >= 0.55 and c["stamps"]["SEE ME"] < 0.03,
          f"clean: >= 55% EXEMPLARY, < 3% SEE ME ({c['stamps']['EXEMPLARY']:.0%} / {c['stamps']['SEE ME']:.1%})")
    check("M4", sl["mean"] > 0 and sl["loss"] < 0.33,
          f"sloppy: profit on average, loss in under a third of runs ({sl['mean']:.0f}, {sl['loss']:.0%})")
    check("M5", ch["mean"] < sl["mean"] and ch["loss"] > 0.4,
          f"chaotic: worse than sloppy and often a loss ({ch['mean']:.0f}, {ch['loss']:.0%})")
    check("M6", ch["mean"] < ppm["chaotic"]["single"]["cargo"],
          f"a chaotic crew loses more on a mixed run than on a cargo run ({ch['mean']:.0f} vs "
          f"{ppm['chaotic']['single']['cargo']:.0f})")
    if P >= 2:
        check("M7", c["late"]["boarding"] < 0.15 and c["late"]["preflight"] < 0.15,
              f"tight but fair: a clean crew is late on the shared clocks under 15% of the time (boarding "
              f"{c['late']['boarding']:.0%}, checks {c['late']['preflight']:.0%}; chaotic boarding "
              f"{ch['late']['boarding']:.0%})")
    t_mean = strat["thorough (do every job)"][0]["mean"]
    worst_beats = max((v[1], k) for k, v in strat.items() if k != "thorough (do every job)")
    best_other = max((v[0]["mean"], k) for k, v in strat.items() if k != "thorough (do every job)")
    check("M8", best_other[0] < t_mean, f"no shortcut beats doing every job on average (best: '{best_other[1]}' "
          f"{best_other[0]:.0f} vs {t_mean:.0f})")
    check("M9", worst_beats[0] < 0.25, f"no shortcut beats thorough in a quarter of runs (most: '{worst_beats[1]}' "
          f"{worst_beats[0]:.0%})")
    lighten = strat["leave the Heavy AND the last passenger (lighten the load)"][0]["mean"]
    check("M10", lighten < t_mean - 1000, f"lightening the load to beat the clocks never pays ({lighten:.0f} vs "
          f"{t_mean:.0f})")
    tp = strat["thorough (do every job)"][0]["ppm"]
    ts = [(strat[k][0]["ppm"], strat[k][0]["mean"], k) for k in TURNAROUND_SHORTCUTS]
    bp = max(ts)
    check("M14", all(m < t_mean and q < tp for q, m, _ in ts),
          f"no Turnaround shortcut pays, per run or per minute (best per minute: '{bp[2]}' {bp[0]:.0f}/min, "
          f"{bp[1]:.0f} a run, vs thorough {tp:.0f}/min, {t_mean:.0f})")
    two, four = size[("clean", 2)], size[("clean", 4)]
    check("M11", abs(four["mean"] - two["mean"]) <= 0.05 * two["mean"],
          f"pay does not scale with crew size: 4 players earn within 5% of 2 ({four['mean']:.0f} vs {two['mean']:.0f})")
    solo = size[("clean", 1)]
    check("M12", 0 < solo["mean"] < two["mean"] / 1.5,
          f"solo is possible, never optimal: a clean solo crew profits but earns well under a pair "
          f"({solo['mean']:.0f} vs {two['mean']:.0f})")
    for pl in (3, 4):
        sp, tg, beats = split[pl]
        check("M13", sp["turn"] < tg["turn"] and sp["mean"] >= tg["mean"] - 0.02 * tg["mean"],
              f"{pl} players: splitting gives the shortest turnaround at no cost ({sp['turn']:.0f} s vs "
              f"{tg['turn']:.0f} s; net {sp['mean']:.0f} vs {tg['mean']:.0f})")
    sp, tg, beats = split[2]
    print(f"  [INFO] M13  2 players: split {sp['mean']:.0f} vs together {tg['mean']:.0f} (split wins {beats:.0%} of runs; "
          f"turnaround {sp['turn']:.0f} s vs {tg['turn']:.0f} s). Money cannot tell them apart: see Docs/Economy.md.")
    print("\nALL RULES PASS" if not fails else f"\nFAILED: {', '.join(fails)}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
