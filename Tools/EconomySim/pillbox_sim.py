#!/usr/bin/env python3
"""
To the Moon - Rock-Buster Pillbox shop check (stage P3: Docs/RewardLoop_Plan.md "Pillbox build spec", P3;
Docs/Pillbox_Plan.md P2 measurements; Docs/Economy.md "P3: the Rock-Buster Pillbox in the shop").

The gun in the damage layer (damage_sim.GUNNER_G): a gunner stops a small or medium crosser that would hit with chance
g, except the 12.5 % of hitters the gun can't see by design (below -5 degrees, the aft arc). A large rock only chips.
g is FITTED to the P2 measurement (10 seeded full fields): AUTO alone 1.7 hull hits a field, AUTO + PillboxBot 0.8.
A human gunner is unmeasured, so three gunners are played:
  weak   = half the bot's stops (g_bot / 2)
  bot    = the PillboxBot (g_bot)
  strong = every shootable small or medium hitter (g = 1)

Who does what with the pillbox (RewardLoop_Plan "Who does what, by crew size"):
  1 player: AUTO flies, the player takes the gun (the solo plan). Compared with the same solo on AUTO without the
            pillbox. A solo who flies the field instead gains nothing from the gun, by the spec's rule (a decent pilot
            alone beats AUTO + a gunner); section 4 shows that choice.
  2-4:      the profile's pilot (or AUTO) plus a gunner; 3-4 also have the copilot on the radar (damage_sim spotter).
            The gunner is a crew member who would otherwise wait for the field to end, so no repair labour is moved
            (a GUESS: hits are repaired after the field in the damage layer).

Prints the fit, hits a field by pilot and gunner, the saving a run (hull repair, moods, every other bill line; mean
net with the pillbox minus without, paired runs) per crew size, skill and gunner, the payback at 7,500 with a field
every run and with a field on 2 runs in 3, the farm check, and rules PB1-PB7 (exit 1 if one fails).

Run from the repo root:  python Tools/EconomySim/pillbox_sim.py [--runs 600] [--quick] [--price 7500]
"""
import argparse
import csv
import os
import statistics
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import damage_sim as dmg  # noqa: E402
import mixed_sim as mix  # noqa: E402
import switchon_sim as so  # noqa: E402

DATA = os.path.join(HERE, "..", "..", "Data")
AUTO_HITS_MEASURED, BOT_HITS_MEASURED = 1.7, 0.8          # Docs/Pillbox_Plan.md, P2 remeasure 30 Dec 2026
DECENT_PILOT_MEASURED = 0.71                               # a decent pilot alone, hits a field (RewardLoop_Plan targets)
KINDS = ("cargo", "passenger", "mixed")
# the career's run mix after the first three runs (reward_sim CAREER_LOOP: combo, freight, passengers, combo)
CAREER_SHARE = {"cargo": 0.25, "passenger": 0.25, "mixed": 0.5}
PROFS = ("clean", "sloppy", "chaotic")
R3_SLOWEST_PAYBACK = 25    # the slowest R3 upgrade's payback for a sloppy pair (upgrade_sim U3: the seats, 25 runs)
QUIET_FIELD_SHARE = 2 / 3  # Jake's open question: a field on 2 runs in 3


def rows_for(cfg, kind, prof, players, n, seed, dp):
    if kind == "mixed":
        bs = mix.run_many(cfg, cargo.PROFILES[prof], so.pax.PROFILES[prof], players, n, seed, dp)
        return [(b.net, b.dmg) for b in bs]
    return [(r.net, r.dmg) for r in dmg.run_layer(cfg, kind, prof, dp, players, n, seed, 1.0)]


def play(cfg, kind, prof, players, n, seed, g, dp):
    dmg.GUNNER_G = g
    try:
        return rows_for(cfg, kind, prof, players, n, seed, dp)
    finally:
        dmg.GUNNER_G = 0.0


def hits(rows):
    return statistics.mean(d.field_hits for _, d in rows)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=600, help="runs per row")
    ap.add_argument("--quick", action="store_true", help="150 runs a row")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--price", type=float, default=None, help="try another price (default: Data/Catalogue.csv)")
    a = ap.parse_args()
    if a.quick:
        a.runs = 150
    t0 = time.time()

    def progress(text):
        print(f"[pillbox_sim {time.time() - t0:5.0f} s] {text}", file=sys.stderr, flush=True)

    cfg = so.load()
    so.set_field(cfg, "full")
    mix.SOLO_FULL = True                       # solo COMBO as built: the crew contract (27 Dec 2026)
    cat = {r["Id"]: r for r in csv.DictReader(open(os.path.join(DATA, "Catalogue.csv"), encoding="utf-8"))}
    row = cat["UPG_Pillbox"]
    price = a.price if a.price is not None else float(row["Price"])
    N, S = a.runs, a.seed
    ck = cargo.Checker()
    P_ = dmg.PROFILES
    auto = lambda prof: dict(P_[prof], fly_field=0.0)          # noqa: E731
    fly = lambda prof: dict(P_[prof], fly_field=1.0)           # noqa: E731

    print("=" * 118)
    print(f"To the Moon - Rock-Buster Pillbox (P3) | {N} runs a row | seed {S} | price {price:.0f}, unlock "
          f"{row['UnlockType']} {row["UnlockCount"]}, InShop {row['InShop']} | full field (8 crossers, 6 solo) every run")
    print("=" * 118)

    # 1. Fit g to the bot: AUTO + bot / AUTO alone = 0.8 / 1.7 (2 players, cargo legs; the field is the same on all)
    progress("fit")
    target = BOT_HITS_MEASURED / AUTO_HITS_MEASURED
    base = hits(play(cfg, "cargo", "clean", 2, N * 2, S, 0.0, auto("clean")))
    lo, hi = 0.0, 1.0
    for _ in range(10):
        mid = (lo + hi) / 2
        h = hits(play(cfg, "cargo", "clean", 2, N * 2, S, mid, auto("clean")))
        lo, hi = (mid, hi) if h / base > target else (lo, mid)
    g_bot = (lo + hi) / 2
    gunners = {"weak": g_bot / 2, "bot": g_bot, "strong": 1.0}
    print(f"\n1. The gun, fitted to P2: AUTO alone {base:.2f} hits a field in the sim (measured {AUTO_HITS_MEASURED}); "
          f"the bot cuts it to {target:.0%} -> the bot stops {g_bot:.0%} of the shootable small and medium hitters")
    print(f"   weak gunner (half the bot) {gunners['weak']:.0%}, strong {gunners['strong']:.0%}; "
          f"{dmg.GUNNER_UNSHOOTABLE:.1%} of hitters can't be shot, and a large rock only chips")

    # 2. Hits a field by who flies and who shoots
    progress("hits a field")
    print("\n2. Hull hits a field (mean; 2 players, 1 for the solo row; 3 players add the copilot on the radar)")
    print(f"  {'who flies':<34}{'no gun':>8}{'weak':>8}{'bot':>8}{'strong':>8}")
    hit_tab = {}
    cases = [("AUTO (2 players)", 2, "clean", auto("clean")), ("AUTO (solo)", 1, "clean", auto("clean")),
             ("decent pilot (clean, 2 players)", 2, "clean", fly("clean")),
             ("learner pilot (sloppy, 2 players)", 2, "sloppy", fly("sloppy")),
             ("rookie pilot (chaotic, 2 players)", 2, "chaotic", fly("chaotic")),
             ("decent pilot + copilot (3 players)", 3, "clean", fly("clean"))]
    for label, pl, prof, dp in cases:
        vals = [hits(play(cfg, "cargo", prof, pl, N, S, g, dp)) for g in (0.0, gunners["weak"], g_bot, 1.0)]
        hit_tab[label] = vals
        print(f"  {label:<34}" + "".join(f"{v:8.2f}" for v in vals))

    # 3. The saving a run, paired: with the pillbox minus without
    print("\n3. What it saves a run (mean net with the pillbox minus without; hull repair + moods + every other line;"
          " full field)")
    print("   solo: AUTO + the player on the gun, against the same solo on AUTO without it")
    print(f"  {'crew':<12}{'gunner':<8}" + "".join(f"{k:>11}" for k in KINDS) + f"{'career':>9}{'of it hull':>11}"
          f"{'payback':>9}{'2 in 3':>8}")
    save = {}
    for players in (1, 2, 3, 4):
        for prof in PROFS:
            progress(f"savings {players}P {prof}")
            without = {k: rows_for(cfg, k, prof, players, N, S, auto(prof) if players == 1 else P_[prof]) for k in KINDS}
            dp_with = auto(prof) if players == 1 else P_[prof]
            for gname, g in gunners.items():
                per, hull = {}, {}
                for k in KINDS:
                    w = play(cfg, k, prof, players, N, S, g, dp_with)
                    per[k] = statistics.mean(x[0] for x in w) - statistics.mean(x[0] for x in without[k])
                    hull[k] = (statistics.mean(d.repair for _, d in without[k]) - statistics.mean(d.repair for _, d in w))
                car = sum(per[k] * CAREER_SHARE[k] for k in KINDS)
                car_hull = sum(hull[k] * CAREER_SHARE[k] for k in KINDS)
                save[(players, prof, gname)] = (per, car, car_hull)
                pb = price / car if car > 0 else float("inf")
                pb23 = price / (car * QUIET_FIELD_SHARE) if car > 0 else float("inf")
                fmt = (lambda v: f"{v:5.0f}r" if v < 9999 else "  never")
                print(f"  {players}P {prof:<9}{gname:<8}" + "".join(f"{per[k]:+11.0f}" for k in KINDS)
                      + f"{car:+9.0f}{car_hull:+11.0f}{fmt(pb):>9}{fmt(pb23):>8}")

    # 4. A solo who flies well: keep flying, or switch to AUTO + the gun?
    print("\n4. Solo: fly the field yourself (no gun) against AUTO + the gun (cargo legs, hits a field / mean net)")
    for prof in PROFS:
        f_rows = play(cfg, "cargo", prof, 1, N, S, 0.0, fly(prof))
        line = f"  {prof:<8} fly yourself {hits(f_rows):.2f} / {statistics.mean(x[0] for x in f_rows):6.0f}"
        for gname, g in gunners.items():
            w = play(cfg, "cargo", prof, 1, N, S, g, auto(prof))
            line += f" | AUTO + {gname} gun {hits(w):.2f} / {statistics.mean(x[0] for x in w):6.0f}"
        print(line)

    # 5. Does the gun make the field too good for a full crew? (RewardLoop_Plan P3 question 5)
    hp = cfg["_HazardPayFull"]
    print(f"\n5. A clean crew of 4 (pilot, copilot, gunner): hazard pay {hp:.0f} a field leg, as built, with or without the "
          "gun. What the gun adds a run on top (career mix), and the hits left:")
    for gname, g in gunners.items():
        on = play(cfg, "cargo", "clean", 4, N, S, g, P_["clean"])
        print(f"  {gname:<7} +{save[(4, 'clean', gname)][1]:.0f} a run | hits {hits(on):.2f} a field")
    print("  The field already pays a clean crew more than it costs (switchon_sim section 3); the gun can only take away "
          "damage, so it adds at most the field's damage bill and never pays per rock.")

    # 6. Farming: nothing pays per bust or save
    pay_rows = []
    for f in os.listdir(DATA):
        if f.endswith(".csv") and f != "Catalogue.csv":
            for r in csv.reader(open(os.path.join(DATA, f), encoding="utf-8")):
                txt = ",".join(r[:2]).lower()
                if any(w in txt for w in ("bust", "saved", "rockssave", "perrock")):
                    pay_rows.append(f"{f}: {r[1]}")
    unlocks = [f"{i} ({r['UnlockType']} {r["UnlockCount"]}, InShop {r['InShop']})" for i, r in cat.items()
               if r["UnlockType"] in ("RocksBusted", "RocksSaved")]
    print(f"\n6. Farm check: Data rows that pay per bust or save: {pay_rows or 'none'} | items unlocked by busts or "
          f"saves: {', '.join(unlocks) or 'none'}")

    # Rules
    print("\nRules")
    a2, d2 = hit_tab["AUTO (2 players)"], hit_tab["decent pilot (clean, 2 players)"]
    ck.check("PB1 a decent pilot alone beats AUTO + a weak or bot gunner (the spec's rule; a strong gunner is shown)",
             d2[0] < a2[1] and d2[0] < a2[2],
             f"pilot {d2[0]:.2f} vs AUTO + weak {a2[1]:.2f}, + bot {a2[2]:.2f} (+ strong {a2[3]:.2f}); measured 0.71 vs 0.8")
    ck.check("PB2 pilot + a bot-level gunner comes in under 0.5 hits a field", d2[2] < 0.5, f"{d2[2]:.2f}")
    p3 = hit_tab["decent pilot + copilot (3 players)"]
    ck.check("PB3 a field is never free: pilot, copilot and a strong gunner still take hits", p3[3] > 0.05,
             f"{p3[3]:.2f} hits a field")
    paybacks = {k: price / v[1] for k, v in save.items() if v[1] > 0 and k[1] != "chaotic"}
    fastest = min(paybacks.items(), key=lambda kv: kv[1])
    ck.check(f"PB4 not the first must-buy: it pays back slower than every R3 upgrade ({R3_SLOWEST_PAYBACK}+ runs) for "
             "every crew that can buy it (clean, sloppy), any gunner",
             fastest[1] >= R3_SLOWEST_PAYBACK, f"fastest {fastest[1]:.0f} runs ({fastest[0][0]}P {fastest[0][1]}, "
             f"{fastest[0][2]} gunner)")
    solo_ok = [save[(1, p, "bot")][1] for p in ("clean", "sloppy")]
    ck.check("PB5 not dead weight solo: AUTO + a bot-level gunner saves money against AUTO alone (clean, sloppy)",
             min(solo_ok) > 0, f"clean {solo_ok[0]:+.0f}, sloppy {solo_ok[1]:+.0f} a run")
    good = save[(2, "clean", "bot")][1]
    ck.check("PB6 not dead weight with a good pilot: a clean pair with a bot-level gunner saves money and cuts the hits "
             "by a quarter or more", good > 0 and d2[2] <= 0.75 * d2[0],
             f"{good:+.0f} a run; hits {d2[0]:.2f} -> {d2[2]:.2f}")
    ck.check("PB7 nothing can be farmed: no Data row pays per bust or save, and the only bust or save unlock (the "
             "Cool-Jet) is not in the shop", not pay_rows
             and all(r["InShop"] == "0" for i, r in cat.items() if r["UnlockType"] in ("RocksBusted", "RocksSaved")),
             f"pay rows {len(pay_rows)}; unlocks: {', '.join(unlocks) or 'none'}")
    ok = ck.report()
    progress("done")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
