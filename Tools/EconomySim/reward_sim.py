"""Milestone 5 reward loop sim (To the Moon, Gopher Spacelines): the company bank, the catalogue and the personal
Gibby Bucks wallet across a career of runs (Docs/RewardLoop_Plan.md).

The single-run sims say what one run nets. This one strings runs together:
  1. Draws each run's net from the existing sims with the ship damage layer on (damage_sim.run_layer for cargo and
     passenger runs, mixed_sim.run_many for mixed runs), per crew profile (clean, sloppy, chaotic) and crew size.
  2. Plays a career: start at Bank.StartingBalance, add each run's net, bill Easy Credit interest while in debt, floor
     the debt at Bank.DebtFloor, count the company record (runs, passenger runs, field runs, EXEMPLARY stamps) and
     buy from Data/Catalogue.csv in a fixed wish-list order whenever the bank can pay and the item is unlocked. The shop
     is closed below Bank.ShopClosedBelow.
  3. Prints when each Must upgrade is bought (median and 90th percentile run number), how long a debt lasts, and the
     Gibby Bucks a player earns a run (Gibby's Crew Allowance by stamp + side gig cash + awards, GUESSES below).
  4. Estimates what the Rock-Buster Pillbox saves a run (the field's share of the damage bill x the design target),
     and checks the reward-loop rules (W numbers). Exit code 1 if one fails.

The career's contract order is a GUESS (CAREER below): two cargo runs, then cargo and passenger in turn, then mixed
runs mixed in from run 6. Field runs: every run flies the starter field (as the damage sims assume).

Run from the repo root:  python Tools/EconomySim/reward_sim.py [--players 2] [--pool 3000] [--careers 4000]
"""

import argparse
import csv
import os
import random
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402
import damage_sim as dmg  # noqa: E402
import mixed_sim as mixed  # noqa: E402

DATA = os.path.join(HERE, "..", "..", "Data")

# Contract order of a career (GUESS: what a crew picks from the board). Repeats the last pattern after it runs out.
CAREER_START = ["cargo", "cargo", "passenger", "cargo", "passenger"]
CAREER_LOOP = ["mixed", "cargo", "passenger", "mixed"]

# The wish list a crew buys in (GUESS): the cheap time savers first, the big toy when it unlocks, paint last.
WISH = ["UPG_QuickRatchet", "UPG_LongHose", "UPG_PaddedSeats", "UPG_Pillbox", "PAINT_Moonbeam", "DECOR_LavaLamp",
        "PAINT_Sunset"]

# Gibby Bucks (personal) GUESSES, per player per mission: side gig chance (SideGigs_Plan: 60% in a pair, 85% in 3-4,
# always solo), the share of gigs completed and not caught, the share of gigs that pay cash, the mean cash reward, and
# the awards that pay 25 GB (Employee of the Flight in a pair; plus Best Hustle and Eagle Eye in 3-4).
GIG_CHANCE = {1: 1.0, 2: 0.6, 3: 0.85, 4: 0.85}
GIG_PAID = 0.5          # completed and not caught
GIG_CASH_SHARE = 1 / 3  # one reward kind in three is cash
GIG_CASH_MEAN = 150
AWARD_GB = 25
AWARDS_PAYING = {1: 0, 2: 1, 3: 3, 4: 3}
SOLO_GIG_MULT = 0.5


def load_catalogue(path):
    with open(path, newline="", encoding="utf-8") as f:
        return {r["Id"]: dict(r, Price=float(r["Price"]), UnlockCount=int(r["UnlockCount"])) for r in csv.DictReader(f)}


def pools(cfg, players, n, seed):
    """Per profile and run kind: (net, stamp, field damage share estimate) lists."""
    out = {}
    for prof in ("clean", "sloppy", "chaotic"):
        dp = dmg.PROFILES[prof]
        for kind in ("cargo", "passenger"):
            rows = dmg.run_layer(cfg, kind, prof, dp, players, n, seed, 1.0)
            out[(prof, kind)] = [(r.net, r.stamp) for r in rows]
        bills = mixed.run_many(cfg, cargo.PROFILES[prof], pax.PROFILES[prof], players, n, seed, dp)
        out[(prof, "mixed")] = [(b.net, b.stamp) for b in bills]
    return out


def field_damage(cfg, players, n, seed):
    """Mean damage bill with the field minus without, clean crew, per run kind: what the field costs a run."""
    res = {}
    for kind in ("cargo", "passenger"):
        on = dmg.run_layer(cfg, kind, "clean", dmg.PROFILES["clean"], players, n, seed, 1.0)
        off = dmg.run_layer(cfg, kind, "clean", dmg.PROFILES["clean"], players, n, seed, 0.0)
        hp = cfg.get("Field.HazardPay", 0.0)
        res[kind] = statistics.mean(r.dmg.total for r in on) - statistics.mean(r.dmg.total for r in off)
        res[kind + "_net"] = statistics.mean(r.net for r in on) - hp - statistics.mean(r.net for r in off)
    return res


def kind_of(i):
    if i < len(CAREER_START):
        return CAREER_START[i]
    return CAREER_LOOP[(i - len(CAREER_START)) % len(CAREER_LOOP)]


def unlocked(item, rec, owned):
    if item["Requires"] and item["Requires"] not in owned:
        return False
    t, c = item["UnlockType"], item["UnlockCount"]
    if t == "None":
        return True
    key = {"RunsCompleted": "runs", "PassengerRunsCompleted": "pax_runs", "FieldRunsCompleted": "field_runs",
           "ExemplaryStamps": "exemplary"}.get(t)
    return key is not None and rec[key] >= c


def career(cfg, cat, pool, prof, runs, rng, players=2):
    bank = cfg["Bank.StartingBalance"]
    floor = cfg["Bank.DebtFloorSolo"] if players == 1 else cfg["Bank.DebtFloor"]
    rate, mini = cfg["Bank.EasyCreditRate"] / 100.0, cfg["Bank.EasyCreditMinimum"]
    closed_below = cfg["Bank.ShopClosedBelow"]
    rec = dict(runs=0, pax_runs=0, field_runs=0, exemplary=0)
    owned, bought_at, debt_runs, interest, forgiven, lowest = set(), {}, 0, 0.0, 0.0, bank
    for i in range(runs):
        kind = kind_of(i)
        net, stamp = rng.choice(pool[(prof, kind)])
        bank += net
        if bank < 0:
            line = max(mini, -bank * rate)
            bank -= line
            interest += line
            debt_runs += 1
        if bank < floor:
            forgiven += floor - bank
            bank = floor
        lowest = min(lowest, bank)
        rec["runs"] += 1
        rec["field_runs"] += 1
        rec["pax_runs"] += kind in ("passenger", "mixed")
        rec["exemplary"] += stamp == "EXEMPLARY"
        # Hangar: buy down the wish list while the bank can pay (never into debt)
        for iid in WISH:
            it = cat[iid]
            if iid in owned or not unlocked(it, rec, owned) or bank < closed_below:
                continue
            if bank - it["Price"] >= closed_below:
                bank -= it["Price"]
                owned.add(iid)
                bought_at[iid] = i + 1
    return dict(bank=bank, bought_at=bought_at, debt_runs=debt_runs, interest=interest, forgiven=forgiven,
                lowest=lowest)


def pctl(xs, q):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(q * len(xs)))]


def gb_per_mission(cfg, pool, prof, players):
    """Expected Gibby Bucks per player per mission (allowance by the pooled stamp shares + gigs + awards)."""
    stamps = [s for k in ("cargo", "passenger", "mixed") for _, s in pool[(prof, k)]]
    share = {s: stamps.count(s) / len(stamps) for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")}
    allowance = (share["EXEMPLARY"] * cfg["Wallet.AllowanceExemplary"] + share["ADEQUATE"] * cfg["Wallet.AllowanceAdequate"]
                 + share["SEE ME"] * cfg["Wallet.AllowanceSeeMe"])
    if players == 1:
        allowance *= cfg["Wallet.AllowanceSoloMult"]
    gig = GIG_CHANCE[players] * GIG_PAID * GIG_CASH_SHARE * GIG_CASH_MEAN * (SOLO_GIG_MULT if players == 1 else 1.0)
    award = AWARDS_PAYING[players] * AWARD_GB / players
    return allowance, gig, award


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--pool", type=int, default=3000, help="runs drawn per profile and run kind")
    ap.add_argument("--careers", type=int, default=4000)
    ap.add_argument("--career-runs", type=int, default=20)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()

    cfg = mixed.load(os.path.join(DATA, "Milestone3_Economy.csv"), os.path.join(DATA, "Milestone4_Passengers.csv"),
                     os.path.join(DATA, "Milestone4F_Damage.csv"), os.path.join(DATA, "Milestone5_Mixed.csv"))
    cfg.update(cargo.load_config(os.path.join(DATA, "Milestone5_Rewards.csv")))
    # The damage sim's globals as its own main() sets them (26 m ship, measured field)
    dmg.CRUISE_S["cargo"] = int(cfg["Field.CruiseSecondsWithField"])
    dmg.CRUISE_S["passenger"] = int(max(cfg["CruiseSeconds.Passenger"], cfg["Field.CruiseSecondsWithField"]))
    dmg.CROSSER_SIZES["crew"] = dmg.CROSSER_SIZES["crew"][:int(cfg["Field.CrosserCount"])]
    dmg.CROSSER_SIZES["solo"] = dmg.CROSSER_SIZES["solo"][:int(cfg["Field.CrosserCountSolo"])]
    cat = load_catalogue(os.path.join(DATA, "Catalogue.csv"))
    P = a.players
    fails = []

    def check(code, ok, text):
        print(f"  [{'PASS' if ok else 'FAIL'}] {code:<4} {text}")
        if not ok:
            fails.append(code)

    print("=" * 110)
    print(f"To the Moon - reward loop sim (milestone 5) | {P} players | {a.pool} runs pooled per kind | "
          f"{a.careers} careers of {a.career_runs} runs | seed {a.seed}")
    print(f"Start {cfg['Bank.StartingBalance']:.0f} | debt floor {cfg['Bank.DebtFloorSolo' if P == 1 else 'Bank.DebtFloor']:.0f} | Easy Credit "
          f"{cfg['Bank.EasyCreditRate']:.0f}% (min {cfg['Bank.EasyCreditMinimum']:.0f}) | wish list: "
          + ", ".join(f"{cat[i]['Name']} {cat[i]['Price']:.0f}" for i in WISH))
    print("=" * 110)
    pool = pools(cfg, P, a.pool, a.seed)

    print("\n1. Mean net a run (damage layer on, starter field every run)")
    means = {}
    for prof in ("clean", "sloppy", "chaotic"):
        means[prof] = {k: statistics.mean(n for n, _ in pool[(prof, k)]) for k in ("cargo", "passenger", "mixed")}
        print(f"  {prof:<8} " + "  ".join(f"{k} {v:7.0f}" for k, v in means[prof].items()))

    print(f"\n2. Careers: the run each wish-list item is bought on (median / 90th percentile; '-' = not within "
          f"{a.career_runs} runs in over half the careers)")
    res = {}
    for prof in ("clean", "sloppy", "chaotic"):
        rng = random.Random(a.seed * 7919 + hash(prof) % 1000)
        cs = [career(cfg, cat, pool, prof, a.career_runs, rng, P) for _ in range(a.careers)]
        res[prof] = cs
        cells = []
        for iid in WISH:
            ats = [c["bought_at"].get(iid, a.career_runs + 1) for c in cs]
            med, p90 = pctl(ats, 0.5), pctl(ats, 0.9)
            cells.append(f"{cat[iid]['Name'].split()[0]} {'-' if med > a.career_runs else med}/"
                         f"{'-' if p90 > a.career_runs else p90}")
        debt = statistics.mean(c["debt_runs"] for c in cs)
        indebt = sum(c["debt_runs"] > 0 for c in cs) / len(cs)
        print(f"  {prof:<8} " + " | ".join(cells))
        print(f"           careers ever in debt {indebt*100:4.0f}% | runs in debt (mean) {debt:4.1f} | interest paid "
              f"(mean) {statistics.mean(c['interest'] for c in cs):5.0f} | forgiven (mean) "
              f"{statistics.mean(c['forgiven'] for c in cs):5.0f} | bank after {a.career_runs} runs (median) "
              f"{pctl([c['bank'] for c in cs], 0.5):7.0f}")

    print("\n3. Gibby Bucks a player earns a mission (allowance + gig cash + awards)")
    gbs = {}
    for prof in ("clean", "sloppy", "chaotic"):
        al, gig, aw = gb_per_mission(cfg, pool, prof, P)
        gbs[prof] = al + gig + aw
        print(f"  {prof:<8} allowance {al:5.1f} + gigs {gig:5.1f} + awards {aw:5.1f} = {gbs[prof]:5.1f} GB | a 250 GB "
              f"hat every {250 / gbs[prof]:4.1f} missions")

    print("\n4. The Rock-Buster Pillbox (clean crew)")
    fd = field_damage(cfg, P, a.pool, a.seed)
    target = cfg["Pillbox.TargetHitShareBusyGunner"]
    save = {k: fd[k] * (1 - target) for k in ("cargo", "passenger")}
    price = cat["UPG_Pillbox"]["Price"]
    print(f"  The field's damage bill a run: cargo {fd['cargo']:.0f}, passenger {fd['passenger']:.0f} (incl. moods) | "
          f"hazard pay {cfg.get("Field.HazardPay", 0):.0f} a field leg")
    print(f"  At the design target (gunner halves the hits) it saves about cargo {save['cargo']:.0f}, passenger "
          f"{save['passenger']:.0f} a run: pays back in {price / max(1, max(save.values())):.0f}+ runs")

    print("\n5. Rules")
    clean_first = pctl([min(c["bought_at"].values(), default=99) for c in res["clean"]], 0.5)
    sloppy_first = pctl([min(c["bought_at"].values(), default=99) for c in res["sloppy"]], 0.5)
    check("W1", clean_first <= 2, f"a clean crew buys its first upgrade after run 1 or 2 (median run {clean_first})")
    check("W2", sloppy_first <= 3, f"a sloppy crew buys its first upgrade by run 3 (median run {sloppy_first})")
    pill_clean = pctl([c["bought_at"].get("UPG_Pillbox", 99) for c in res["clean"]], 0.5)
    runs_of_savings = price / statistics.mean(means["clean"].values())
    check("W3", 2.0 <= runs_of_savings <= 4.0,
          f"the pillbox is a few clean runs of savings, not one ({runs_of_savings:.1f} clean runs' mean net)")
    check("W4", 5 <= pill_clean <= 9, f"a clean crew owns the pillbox around run 5-9 (median run {pill_clean})")
    payback = price / max(1, max(save.values()))
    check("W5", payback >= 10, f"no upgrade pays for itself in money in under 10 runs (pillbox {payback:.0f})")
    floor = cfg["Bank.DebtFloorSolo"] if P == 1 else cfg["Bank.DebtFloor"]
    climb = sum(n >= -floor for n, _ in pool[("clean", "cargo")]) / len(pool[("clean", "cargo")])
    check("W6", climb >= 0.5, f"one clean cargo run climbs out from the debt floor in at least half of runs "
          f"({climb*100:.0f}%)")
    check("W7", 250 / gbs["chaotic"] <= 6.0, f"a chaotic crew, locked out of the team shop by debt, still earns a 250 GB "
          f"cosmetic every 6 missions or sooner ({250 / gbs['chaotic']:.1f})")
    check("W8", 2.0 <= 250 / gbs["clean"] <= 4.5 and 250 / gbs["sloppy"] <= 5.0,
          f"a 250 GB cosmetic every 3-4 missions (2-3 in a crew of 3-4, where awards pay more) (clean {250 / gbs['clean']:.1f}, sloppy {250 / gbs['sloppy']:.1f})")
    must_total = sum(cat[i]["Price"] for i in WISH)
    must_clean = pctl([max(c["bought_at"].get(i, 99) for i in WISH) for c in res["clean"]], 0.5)
    check("W9", 6 <= must_clean <= 14, f"a clean crew owns the whole Must wish list ({must_total:.0f}) by about runs "
          f"6-14 (median run {must_clean})")
    print(f"\n{'All rules pass.' if not fails else 'FAILED: ' + ', '.join(fails)}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
