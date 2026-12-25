#!/usr/bin/env python3
"""
To the Moon - stage 17 V4 vitals and death money check (Docs/Vitals_Plan.md V4, Docs/Economy.md "Vitals and death").

What it does:
  1. The ledger for one crew member in trouble: every revive, death, Lone Crew Policy and quit outcome, inside and
     adrift, priced from the CSVs.
  2. The TOTAL LOSS bill by run type and crew size, against the finished runs of the cargo, passenger and mixed sims
     (damage on, every crew profile, 1-4 players): dying on purpose must never beat finishing.
  3. The worst case: for every subset of the manifest still aboard, a TOTAL LOSS against the worst finish the crew
     cannot avoid by effort (the hull tow, every remaining late fee, every crate Damaged and Late, every passenger
     Furious, no bonuses).
  4. Quitting: leaving mid-nap, the last leaver and a host who quits after lift-off.
  5. The Lone Crew Policy against being careful, and the time it saves adrift.
  6. The out-of-fuel tow (400) and the re-timed EVA trip.

Rules are `V` numbers; exit code 1 if any fails. Reads Data/Milestone3_Economy.csv, Milestone4_Passengers.csv,
Milestone4F_Damage.csv, Milestone5_Mixed.csv, Milestone5_Rewards.csv and Milestone5_Vitals.csv.
"""
import argparse
import itertools
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402
import damage_sim as dmg  # noqa: E402
import mixed_sim as mix  # noqa: E402

DATA = os.path.join(HERE, "..", "..", "Data")

# Not in Data/ yet (EVA_Plan "Suit beacon timer", UOutsideStateComponent::GetAdriftTimerSeconds; the suit tank,
# FCrewVitalsTuning): PLACEHOLDER values as built.
BEACON_S = 60          # an adrift spacewalker's beacon runs out, then the tug comes (TugPickupDelaySeconds after)
SUIT_AIR_S = 240       # a full suit tank, 4 min
JET_TANK_S = 40        # the Gibby Jets tank, seconds of thrust
JET_THRUST_PER_LEG_S = 4.5   # thrust seconds for one 13 m leg (spool, cruise at the cap is free, the hold brakes)
CREW_KINDS = ("cargo", "passenger", "mixed")


def load(args):
    cfg = mix.load(args.m3, args.m4, args.m4f, args.m5)
    for path in (args.rewards, args.vitals):
        cfg.update(cargo.load_config(path))
    return cfg


# ---------------------------------------------------------------------------------------------------------------------
# The manifest of each run type (what a TOTAL LOSS bills as returned to sender, and what a finish can still pay)
# ---------------------------------------------------------------------------------------------------------------------
def manifest(cfg, kind, players):
    """[(label, worst finished pay, returned-to-sender fee)] for everything on the contract, plus the pay multiplier."""
    items = []
    late_dmg = cfg["DamagedPayMultiplier"] * cfg["LatePayMultiplier"]
    furious = cfg["FareMultiplier.Furious"]
    und = cfg["UndeliveredFeeMultiplier"]
    if kind == "cargo":
        for t in cargo.CRATES:
            items.append((t, cargo.pay_of(cfg, t) * late_dmg, cfg["ForfeitFee." + t] * und))
    elif kind == "passenger":
        for i in range(int(cfg["PassengerCount"])):
            items.append((f"P-0{i + 1}", pax.fare(cfg) * furious, cfg["LeftAtGateFee"]))
        for b in pax.BAGS:
            items.append(("bag " + b, 0.0, cfg["ForfeitFee." + b] * und))
    else:
        k = mix.contract(players)
        m = mix.pay_mult(cfg, players)
        for t in mix.crate_types(k):
            items.append((t, cargo.pay_of(cfg, t) * late_dmg * m, cfg["ForfeitFee." + t] * und))
        for i in range(mix.PAX_N[k]):
            items.append((f"P-0{i + 1}", cfg["Fare"] * furious * m, cfg["LeftAtGateFee"]))
        for b in mix.BAGS[k]:
            items.append(("bag " + b, 0.0, cfg["ForfeitFee." + b] * und))
    return items


def policy_uses(cfg):
    """Solo lives (Jake, 25 Dec 2026: three lives before game over): every death but the last is a Lone Crew Policy."""
    return int(cfg["LoneCrewLives"]) - 1


def death_lines(cfg, players, recovered=True):
    """The death lines of an all-dead end. Solo: every life but the last was the Lone Crew Policy, the last ends it."""
    one = cfg["CrewDeathFee"] + (0 if recovered else cfg["BodyNotRecoveredFee"])
    if players == 1:
        return policy_uses(cfg) * cfg["LoneCrewPolicyFee"] + one
    return players * one


def abandon_lines(cfg, players, used=0):
    """The crew part of the abandoned-flight bill: every life still left is spent with no body recovered. Solo after
    `used` policy uses: the remaining uses at the policy fee, then the last death with no body; co-op: 400 each."""
    lost = cfg["CrewDeathFee"] + cfg["BodyNotRecoveredFee"]
    if players == 1:
        return (policy_uses(cfg) - used) * cfg["LoneCrewPolicyFee"] + lost
    return players * lost


def total_loss_bill(cfg, kind, players, aboard=None, recovered=True, in_flight=True):
    """The least a TOTAL LOSS can bill from the given manifest still aboard (default: all of it): the tow if in flight,
    returned to sender, the death lines. Fees already on the ledger are left out (they are on any finish too)."""
    items = manifest(cfg, kind, players) if aboard is None else aboard
    tow = cfg["TowFee"] if in_flight else 0.0
    return tow + sum(r for _, _, r in items) + death_lines(cfg, players, recovered)


# ---------------------------------------------------------------------------------------------------------------------
# Finished runs from the existing sims (damage on), the same seeds they use
# ---------------------------------------------------------------------------------------------------------------------
def finished_nets(cfg, kind, prof, players, runs, seed):
    if kind == "mixed":
        bills = mix.run_many(cfg, cargo.PROFILES[prof], pax.PROFILES[prof], players, runs, seed, dmg.PROFILES[prof])
        return [b.net for b in bills]
    rows = dmg.run_layer(cfg, kind, prof, dmg.PROFILES[prof], players, runs, seed)
    return [r.net for r in rows]


def setup_damage(cfg):
    """The globals damage_sim.main sets from the CSVs."""
    dmg.CRUISE_S["cargo"] = int(cfg["Field.CruiseSecondsWithField"])
    dmg.CRUISE_S["passenger"] = int(max(cfg["CruiseSeconds.Passenger"], cfg["Field.CruiseSecondsWithField"]))
    dmg.CROSSER_SIZES["crew"] = dmg.CROSSER_SIZES["crew"][:int(cfg["Field.CrosserCount"])]
    dmg.CROSSER_SIZES["solo"] = dmg.CROSSER_SIZES["solo"][:int(cfg["Field.CrosserCountSolo"])]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=2000, help="finished runs per run type, profile and crew size")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--m3", default=os.path.join(DATA, "Milestone3_Economy.csv"))
    ap.add_argument("--m4", default=os.path.join(DATA, "Milestone4_Passengers.csv"))
    ap.add_argument("--m4f", default=os.path.join(DATA, "Milestone4F_Damage.csv"))
    ap.add_argument("--m5", default=os.path.join(DATA, "Milestone5_Mixed.csv"))
    ap.add_argument("--rewards", default=os.path.join(DATA, "Milestone5_Rewards.csv"))
    ap.add_argument("--vitals", default=os.path.join(DATA, "Milestone5_Vitals.csv"))
    a = ap.parse_args()
    cfg = load(a)
    setup_damage(cfg)
    ck = cargo.Checker()

    death, lost_body = cfg["CrewDeathFee"], cfg["BodyNotRecoveredFee"]
    policy = cfg["LoneCrewPolicyFee"]
    report, crew_tow = cfg["SpacewalkReportFee"], cfg["TowFee.Crew"]
    bonus_crew, bonus_pax = cfg["RescueBonus.Crew"], cfg["RescueBonus.Passenger"]
    late_fees = {k: cfg[k] for k in ("BoardingLateFee", "PreflightChecksLateFee", "CargoUnloadLateFee",
                                     "PumpSlotLateFee", "LateArrivalFee")}
    worst_late = max(late_fees.values())

    print("=" * 118)
    print(f"To the Moon - stage 17 V4 vitals and death money | {a.runs} finished runs per row | seed {a.seed}")
    print(f"Death {death:.0f}, body not recovered +{lost_body:.0f}, Lone Crew Policy {policy:.0f}, revive "
          f"{cfg['ReviveFee']:.0f}, canister refill {cfg['AirCanisterRefillFee']:.0f} / lost {cfg['LostValue.AirCanister']:.0f}, "
          f"TOTAL LOSS tow {cfg['TowFee']:.0f}, spacewalk report {report:.0f}, crew tow {crew_tow:.0f}")
    print("=" * 118)

    # -----------------------------------------------------------------------------------------------------------------
    print("\n1. One crew member in trouble: what the company pays (rescue bonus as a minus; Event ejections only)")
    inside = {
        "blacked out inside, revived (good air, carry or canister)": cfg["ReviveFee"],
        "died inside, body aboard": death,
        "left the game while blacked out inside (left mid-nap)": death + lost_body,
    }
    adrift = {
        "adrift, a crewmate brings them in alive (ring, tow, crank)": report,
        "adrift after an Event ejection, brought in alive": report - bonus_crew,
        "adrift, the tug picks them up alive (or wakes them)": report + crew_tow,
        "died adrift, a crewmate brings the body in": report + death,
        "died adrift, the tug collects the body": report + crew_tow + death,
        "died adrift, body never recovered": report + death + lost_body,
        "left the game while blacked out adrift": report + death + lost_body,
    }
    solo = {
        "solo, Lone Crew Policy inside": policy,
        "solo, Lone Crew Policy adrift (the tug is called at once)": report + crew_tow + policy,
    }
    for title, table in (("inside", inside), ("adrift", adrift), ("solo", solo)):
        for k, v in table.items():
            print(f"  {title:<7} {k:<62} {v:>6.0f}")
    revive_in = inside["blacked out inside, revived (good air, carry or canister)"]
    ck.check("V1 every revive costs less than any death in the same place",
             revive_in < death and max(report, report + crew_tow) < min(report + death, report + crew_tow + death),
             f"inside {revive_in:.0f} < {death:.0f}; adrift alive at most {report + crew_tow:.0f} < a death "
             f"{report + death:.0f}")
    ck.check("V2 body hauled in < body collected by the tug < body lost (so fetching it is worth it)",
             death < death + crew_tow < death + lost_body,
             f"{death:.0f} < {death + crew_tow:.0f} < {death + lost_body:.0f} (BodyNotRecoveredFee {lost_body:.0f} "
             f"> TowFee.Crew {crew_tow:.0f})")
    ck.check("V3 a death costs about a bad late fee: the biggest late fee <= a death <= twice it",
             worst_late <= death and death + lost_body <= 2 * worst_late,
             f"late fees up to {worst_late:.0f}; death {death:.0f}-{death + lost_body:.0f} (Vitals_Plan V4 target)")
    ck.check("V4 rescue bonuses: crew < passenger < spacewalk report (pushing someone out never profits)",
             0 < bonus_crew < bonus_pax < report and cfg["RescueBonusForABody"] == 0,
             f"{bonus_crew:.0f} < {bonus_pax:.0f} < {report:.0f}; a body reeled in pays "
             f"{cfg['RescueBonusForABody']:.0f}; the tug never pays one")
    ck.check("V4b two lost canisters cost less than the cheapest death (trying a rescue outside always pays)",
             2 * cfg["LostValue.AirCanister"] < death,
             f"2 x {cfg['LostValue.AirCanister']:.0f} vs {death:.0f}")

    # -----------------------------------------------------------------------------------------------------------------
    print("\n2. The TOTAL LOSS against finished runs (damage on). TL = the least a TOTAL LOSS can bill: the tow, every"
          " item returned to sender,\n   the death lines, no pay; nothing already on the ledger. Finished nets keep"
          " every fee and fuel line, so the test favours dying.")
    print(f"  {'run':<10} {'crew':>4} {'TL in flight':>13} {'TL on pad':>10} {'worst finish':>13} {'p10 finish':>11}"
          f" {'mean finish':>12} {'to worst':>9}")
    worst_margin = None
    tl_table, nets_by = {}, {}
    for kind in CREW_KINDS:
        for players in (1, 2, 3, 4):
            tl = -total_loss_bill(cfg, kind, players)
            tl_pad = -total_loss_bill(cfg, kind, players, in_flight=False)
            nets = []
            for prof in ("clean", "sloppy", "chaotic"):
                nets_by[(kind, players, prof)] = finished_nets(cfg, kind, prof, players, a.runs, a.seed)
                nets += nets_by[(kind, players, prof)]
            worst, p10, mean = min(nets), cargo.pct(nets, 0.1), statistics.mean(nets)
            margin = worst - tl
            tl_table[(kind, players)] = (tl, tl_pad, worst, mean, nets)
            worst_margin = margin if worst_margin is None else min(worst_margin, margin)
            print(f"  {kind:<10} {players:>4} {tl:>13.0f} {tl_pad:>10.0f} {worst:>13.0f} {p10:>11.0f} {mean:>12.0f}"
                  f" {margin:>9.0f}")
    hindsight = max(sum(x < tl_table[k][0] for x in nets_by[k + (prof,)]) / len(nets_by[k + (prof,)])
                    for k in tl_table for prof in ("clean", "sloppy", "chaotic"))
    mean_gap = min(tl_table[k][3] - tl_table[k][0] for k in tl_table)
    ck.check("V5 dying on purpose never beats finishing on average: every crew's mean finish is far above a TOTAL LOSS",
             mean_gap > 5000, f"smallest gap {mean_gap:.0f} (the profile mix's mean finish minus the kindest TOTAL LOSS)")
    ck.check("V5a even with hindsight, at most 1% of finished runs (any profile) end below the kindest TOTAL LOSS",
             hindsight <= 0.01, f"worst profile {hindsight * 100:.2f}% (a TOTAL LOSS that billed nothing already on the "
             f"ledger; the gap in the table is to the single worst run, all of them chaotic crews with a tow)")
    pad_share = max(sum(x < tl_table[k][1] for x in tl_table[k][4]) / len(tl_table[k][4]) for k in tl_table)
    pad_mean_gap = min(tl_table[k][3] - tl_table[k][1] for k in tl_table)
    ck.check("V5b a TOTAL LOSS on the pad (no tow) is far below the average finish of every crew",
             pad_mean_gap > 1000, f"smallest gap to a profile mix's mean {pad_mean_gap:.0f}; at most "
             f"{pad_share * 100:.1f}% of finished runs end below it (the field and the tow are still ahead on the pad)")

    # -----------------------------------------------------------------------------------------------------------------
    print("\n3. Worst case: every subset of the manifest still aboard. Worst finish = every item aboard Damaged and Late"
          " (or Furious),\n   the hull tow, the late arrival and unload late fees, no bonuses. TOTAL LOSS = the tow,"
          " returned to sender, death lines.")
    worst_case = None
    for kind in CREW_KINDS:
        for players in (1, 2, 3, 4):
            items = manifest(cfg, kind, players)
            for r in range(len(items) + 1):
                for sub in itertools.combinations(items, r):
                    pay_worst = sum(p for _, p, _ in sub)
                    future = cfg["LateArrivalFee"] + (cfg["CargoUnloadLateFee"] if sub else 0.0)
                    finish = pay_worst - future - cfg["TowFee"]
                    tl = -total_loss_bill(cfg, kind, players, list(sub))
                    gap = finish - tl
                    if worst_case is None or gap < worst_case[0]:
                        worst_case = (gap, kind, players, [n for n, _, _ in sub])
    gap, kind, players, sub = worst_case
    print(f"  smallest gap {gap:.0f}: {kind}, {players} players, aboard: {', '.join(sub) if sub else 'nothing'}")
    ck.check("V6 even against the worst finish the crew cannot avoid, a TOTAL LOSS is worse (every subset aboard)",
             gap > 0, f"smallest gap {gap:.0f} ({kind}, {players}P, {len(sub)} items aboard)")
    ck.check("V6b a TOTAL LOSS in flight bills at least the hull tow: the ship is never cheaper to abandon than to wreck",
             cfg["TowFee"] >= dmg.max_repair_bill(cfg), f"tow {cfg['TowFee']:.0f} vs the largest repair bill "
             f"{dmg.max_repair_bill(cfg):.0f}")
    refusal_like = {k: v for k, v in tl_table.items()}
    ck.check("V6c a TOTAL LOSS is always worse than a berth refusal of the same run (tow, deaths, no hazard pay)",
             all(cfg["TowFee"] + death_lines(cfg, p) + cfg["Field.HazardPay"] > 0 for (_, p) in refusal_like),
             "refusal = no pay + returned to sender + hazard pay kept; TOTAL LOSS adds the tow and the deaths and "
             "drops hazard pay")

    # -----------------------------------------------------------------------------------------------------------------
    print("\n4. Quitting")
    left_nap_in, died_in = death + lost_body, death
    left_nap_out, died_tug = report + death + lost_body, report + crew_tow + death
    last_leaver = death + lost_body
    print(f"  leave while blacked out inside {left_nap_in:.0f} vs die there {died_in:.0f}; adrift {left_nap_out:.0f} vs "
          f"die and be collected {died_tug:.0f}")
    print(f"  the last living player leaves (the all-dead end): their line {last_leaver:.0f} vs a death {death:.0f}")
    ck.check("V7 leaving mid-nap or as the last one out never costs less than dying in the same place",
             left_nap_in >= died_in and left_nap_out >= died_tug and last_leaver >= death,
             f"inside {left_nap_in:.0f} >= {died_in:.0f}; adrift {left_nap_out:.0f} >= {died_tug:.0f}; "
             f"last leaver {last_leaver:.0f} >= {death:.0f}")
    abandon_gap = min(abandon_lines(cfg, p) - death_lines(cfg, p) for k in CREW_KINDS for p in (1, 2, 3, 4))
    ck.check("V8 a host who quits after lift-off is billed the abandoned flight, never less than a TOTAL LOSS",
             cfg["AbandonedFlightBill"] == 1 and abandon_gap >= 0,
             f"abandoned flight = TOTAL LOSS with every life left spent, no body recovered: {abandon_gap:.0f}+ more (without the save record a "
             f"quit after lift-off billed nothing)")

    # -----------------------------------------------------------------------------------------------------------------
    print("\n5. Gibby's Lone Crew Policy (solo)")
    solo_ppm = max(statistics.mean(nets_by[(k, 1, "clean")]) / mix.run_minutes(k) for k in CREW_KINDS)
    saved_s = BEACON_S + cfg["TugPickupDelaySeconds"]
    saved_value = solo_ppm * saved_s / 60.0 + worst_late
    print(f"  the best solo pay {solo_ppm:.0f} a minute (a clean crew, any run type); dying adrift instead of waiting saves at most "
          f"{saved_s:.0f} s, worth {solo_ppm * saved_s / 60.0:.0f} plus at most one late fee {worst_late:.0f}")
    ck.check("V9 the Lone Crew Policy is never cheaper than being careful, nor than any co-op death",
             policy > 0 and policy >= death + lost_body, f"{policy:.0f} > 0 (careful costs nothing) and >= "
             f"{death + lost_body:.0f}")
    ck.check("V9b dying adrift under the policy costs more than the time it saves",
             policy > saved_value and SUIT_AIR_S > saved_s,
             f"{policy:.0f} > {saved_value:.0f}; and a suited solo cannot die sooner: tank {SUIT_AIR_S} s > beacon "
             f"and pickup {saved_s:.0f} s")
    solo_tl = -total_loss_bill(cfg, "cargo", 1)
    uses = policy_uses(cfg)
    ck.check(f"V9c the last solo death (life {uses + 1}, the all-dead end) costs more than every policy use together",
             -solo_tl > uses * policy, f"solo cargo TOTAL LOSS {solo_tl:.0f} vs {uses} x {policy:.0f}")
    # Three lives: up to `uses` policy uses in one mission, 500 each (flat)
    clean_solo = {k: nets_by[(k, 1, "clean")] for k in CREW_KINDS}
    adrift_each = report + crew_tow
    for k in CREW_KINDS:
        n = clean_solo[k]
        for u in range(1, uses + 1):
            inside = sum(x - u * policy > 0 for x in n) / len(n)
            out = sum(x - u * (policy + adrift_each) > 0 for x in n) / len(n)
            print(f"  {k:<10} clean solo, {u} use(s): mean {statistics.mean(n) - u * policy:>6.0f} inside "
                  f"({inside * 100:.0f}% still in profit), {statistics.mean(n) - u * (policy + adrift_each):>6.0f} adrift "
                  f"({out * 100:.0f}%)")
    ck.check(f"V9d {uses} policy uses and a finish never beat a careful finish (each use costs more than it can save)",
             all(u * (policy - saved_value) > 0 for u in range(1, uses + 1)),
             f"each use {policy:.0f} vs at most {saved_value:.0f} saved; {uses} uses lose at least "
             f"{uses * (policy - saved_value):.0f} against the same run done carefully")
    # Quitting after u uses (host quit = the abandoned flight) against finishing, and against dying out the rest
    worst_q = None
    for k in CREW_KINDS:
        items = manifest(cfg, k, 1)
        for u in range(0, uses + 1):
            quit_bill = abandon_lines(cfg, 1, u)
            die_out = (uses - u) * policy + death
            for r in range(len(items) + 1):
                for sub in itertools.combinations(items, r):
                    finish = sum(p for _, p, _ in sub) - cfg["LateArrivalFee"] - (cfg["CargoUnloadLateFee"] if sub else 0.0) \
                        - cfg["TowFee"]
                    quit_net = -(cfg["TowFee"] + sum(x for _, _, x in sub) + quit_bill)
                    gap = finish - quit_net
                    if worst_q is None or gap < worst_q[0]:
                        worst_q = (gap, k, u, len(sub))
            if quit_bill < die_out:
                worst_q = (-1, k, u, -1)
    print(f"  quitting after 0, 1 or 2 uses bills {', '.join(f'{abandon_lines(cfg, 1, u):.0f}' for u in range(uses + 1))} "
          f"in crew lines (dying out the rest: {', '.join(f'{(uses - u) * policy + death:.0f}' for u in range(uses + 1))})")
    ck.check(f"V9e quitting after 0-{uses} policy uses never beats finishing, nor dying out the lives left",
             worst_q[0] > 0, f"smallest gap to the worst unavoidable finish {worst_q[0]:.0f} ({worst_q[1]}, after "
             f"{worst_q[2]} uses, {worst_q[3]} items aboard); quitting's crew lines >= dying out's at every count")

    # -----------------------------------------------------------------------------------------------------------------
    print("\n6. The leftovers: the out-of-fuel tow and the EVA trip")
    fuel_tow = cfg["OutOfFuelTowFee"]
    ck.check("V10 the out-of-fuel tow (400) is above every late fee and the passenger tow with its report, = the tug fetch",
             fuel_tow > worst_late and fuel_tow > cfg["TowFee.Passenger"] + report and fuel_tow == cfg["TugFetchFee"],
             f"{fuel_tow:.0f} vs late fees up to {worst_late:.0f}, passenger tow {cfg['TowFee.Passenger'] + report:.0f}, "
             f"tug fetch {cfg['TugFetchFee']:.0f}; running dry also means pumping more at the depot")
    after = cfg["Field.CruiseSecondsWithField"] - (dmg.FIELD_START_S + dmg.field_len_s("cruise")) + dmg.ARRIVAL_S
    trip = dmg.EVA_OUT_S + dmg.EVA_IN_S + dmg.OUT_JOB_S["rivet"]
    rail_trip = trip + 2 * (dmg.EVA_RAIL_TRAVEL_S - dmg.EVA_JET_TRAVEL_S)
    print(f"  EVA trip with the jets: out {dmg.EVA_OUT_S} s + rivet {dmg.OUT_JOB_S['rivet']} s + in {dmg.EVA_IN_S} s = "
          f"{trip} s (on the rails {rail_trip} s); room after the field {after:.0f} s")
    ck.check("V11 the re-timed EVA trip still fits after the field (D16a) and the suit and jet tanks cover it",
             trip <= after and SUIT_AIR_S >= 2 * trip and JET_TANK_S >= 2 * JET_THRUST_PER_LEG_S,
             f"trip {trip} s <= {after:.0f} s; suit air {SUIT_AIR_S} s >= two trips; jets {JET_TANK_S} s >= "
             f"{2 * JET_THRUST_PER_LEG_S:.0f} s a trip")

    # -----------------------------------------------------------------------------------------------------------------
    print("\n7. The safety net after a TOTAL LOSS (Bank.DebtFloor / DebtFloorSolo)")
    for kind in CREW_KINDS:
        for players in (1, 2, 4):
            tl = tl_table[(kind, players)][0]
            mean = statistics.mean(nets_by[(kind, players, "clean")])
            floor = cfg["Bank.DebtFloorSolo"] if players == 1 else cfg["Bank.DebtFloor"]
            print(f"  {kind:<10} {players}P: TOTAL LOSS at least {tl:>7.0f}; from an empty bank the floor {floor:.0f} "
                  f"holds it; a clean crew climbs back to 0 in {(-floor) / max(mean, 1):.1f} runs")

    print("\nDesign rules (V numbers)")
    ok = ck.report()
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
