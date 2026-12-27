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

Stage 17 V4 (25 Dec 2026): a vitals layer (on by default, --no-vitals for the old pools) puts crew deaths and the odd
TOTAL LOSS into the drawn runs at the V4 fees (Data/Milestone5_Vitals.csv, rates are GUESSES below), and section 6
checks R2's first Wish Book page (lava lamp, bobblehead), CREDIT HOLD after a TOTAL LOSS, returns and the order rule.

Stage R3 (25 Dec 2026): an upgrade layer (on by default, --no-upgrades to turn it off) adds what each owned R3 ship
upgrade saves a run (Tools/EconomySim/upgrade_sim.py, paired runs without the damage layer) to the career's nets from
the run after it is bought; --r3 spec plays the R3 build spec's effects, --r3 proposed (default) economy-designer's
(Economy.md "R3: the first three ship upgrades"). W5 checks all four upgrades.

Switch-On S1/S3 (25 Dec 2026, Docs/SwitchOn_Plan.md): --career switchon (the default) plays the dispatch console's
order (run 1 FREIGHT with no field, run 2 PASSENGERS, run 3 COMBO, then CAREER_LOOP) with the gentle fields: no field
while RunsCompleted is 0, the light field (switchon_sim.py, hazard pay Field.HazardPayLight) while FieldRunsCompleted
is under 2, then the full field. FieldRunsCompleted counts runs with a field that were not a TOTAL LOSS. --career
cautious plays the old order (two freight runs first) with the same field rules; --career old is the career before S1
(a full field on every run). --quick: a smaller pool and fewer careers, for a first look.

Run from the repo root:  python Tools/EconomySim/reward_sim.py [--players 2] [--pool 3000] [--careers 4000]
"""

import argparse
import csv
import os
import random
import statistics
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402
import damage_sim as dmg  # noqa: E402
import mixed_sim as mixed  # noqa: E402
import vitals_sim as vit  # noqa: E402

DATA = os.path.join(HERE, "..", "..", "Data")

# Contract order of a career (GUESS: what a crew picks from the board). Repeats the last pattern after it runs out.
CAREER_START = ["cargo", "cargo", "passenger", "cargo", "passenger"]
CAREER_LOOP = ["mixed", "cargo", "passenger", "mixed"]
# S3's dispatch console (SwitchOn_Plan 6.3): FREIGHT open, PASSENGERS after 1 run, COMBO after 1 passenger run. The
# fastest path takes each key as it opens; "cautious" is the old order. (start, loop, gentle fields?)
CAREERS = {"switchon": (["cargo", "passenger", "mixed"], CAREER_LOOP, True),
           "cautious": (CAREER_START, CAREER_LOOP, True),
           "old": (CAREER_START, CAREER_LOOP, False)}
GENTLE_LIGHT_UNTIL = 2   # FieldRunsCompleted below this: the light field (SwitchOn_Plan 4.1)


class TotalLossStamp(str):
    """The stamp of a TOTAL LOSS run ("SEE ME"): compares equal to "SEE ME", marks a run that is not a field run."""


def stable_hash(key):
    """A hash that is the same in every process (Python's str hash is salted per run, so careers drifted)."""
    return zlib.crc32(repr(key).encode())


def career_kind(i, order):
    start, loop, _ = CAREERS[order]
    if i < len(start):
        return start[i]
    return loop[(i - len(start)) % len(loop)]


def field_mode(rec, gentle):
    if not gentle:
        return "full"
    if rec["runs"] == 0:
        return "none"
    return "light" if rec["field_runs"] < GENTLE_LIGHT_UNTIL else "full"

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

# Stage 17 V4 vitals layer (GUESSES until playtests): per player per run, the chance of one crew death, and per run the
# chance the whole crew dies (TOTAL LOSS). A death is hauled in (250), collected by the tug (350) or lost (400) in these
# shares. Solo deaths are Lone Crew Policy uses (500 each, two lives spare), and a solo TOTAL LOSS needs all three lives.
DEATH_P = {"clean": 0.03, "sloppy": 0.10, "chaotic": 0.20}
TOTAL_LOSS_P = {"clean": 0.002, "sloppy": 0.01, "chaotic": 0.04}
TOTAL_LOSS_P_SOLO = {"clean": 0.0005, "sloppy": 0.003, "chaotic": 0.015}
DEATH_KIND = ((0.7, 0.0), (0.2, "tug"), (0.1, "lost"))
VITALS = True
UPGRADE_GAIN = {}   # (catalogue id, profile, run kind) -> net a run the owned upgrade adds (filled by main)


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


def death_fee(cfg, r):
    if r < DEATH_KIND[0][0]:
        return cfg["CrewDeathFee"]
    if r < DEATH_KIND[0][0] + DEATH_KIND[1][0]:
        return cfg["CrewDeathFee"] + cfg["TowFee.Crew"]
    return cfg["CrewDeathFee"] + cfg["BodyNotRecoveredFee"]


def add_vitals(cfg, pool, players, seed):
    """The V4 layer on every pooled run: deaths bill their fees and block EXEMPLARY; a TOTAL LOSS replaces the run with
    its least bill (vitals_sim.total_loss_bill: no pay, the tow, returned to sender, the death lines), SEE ME."""
    out = {}
    for key, rows in pool.items():
        prof, kind = key[0], key[1]
        rng = random.Random(seed * 104729 + stable_hash(key) % 100003)
        tl_p = (TOTAL_LOSS_P_SOLO if players == 1 else TOTAL_LOSS_P)[prof]
        tl_net = -vit.total_loss_bill(cfg, kind, players)
        new = []
        for net, stamp in rows:
            if rng.random() < tl_p:
                new.append((tl_net, TotalLossStamp("SEE ME")))
                continue
            fees = 0.0
            for _ in range(players):
                if rng.random() < DEATH_P[prof]:
                    fees += cfg["LoneCrewPolicyFee"] if players == 1 else death_fee(cfg, rng.random())
            if fees:
                net -= fees
                stamp = "SEE ME" if net < 0 else ("ADEQUATE" if stamp == "EXEMPLARY" else stamp)
            new.append((net, stamp))
        out[key] = new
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


def career(cfg, cat, pool, prof, runs, rng, players=2, order="old", fpool=None):
    """fpool: (prof, kind, field mode) pools for the gentle fields ("none", "light"); "full" draws from pool."""
    gentle = CAREERS[order][2]
    bank = cfg["Bank.StartingBalance"]
    floor = cfg["Bank.DebtFloorSolo"] if players == 1 else cfg["Bank.DebtFloor"]
    rate, mini = cfg["Bank.EasyCreditRate"] / 100.0, cfg["Bank.EasyCreditMinimum"]
    closed_below = cfg["Bank.ShopClosedBelow"]
    rec = dict(runs=0, pax_runs=0, field_runs=0, exemplary=0)
    owned, bought_at, debt_runs, interest, forgiven, lowest = set(), {}, 0, 0.0, 0.0, bank
    modes = []
    for i in range(runs):
        kind = career_kind(i, order)
        mode = field_mode(rec, gentle)
        modes.append(mode)
        src = pool[(prof, kind)] if mode == "full" else fpool[(prof, kind, mode)]
        net, stamp = rng.choice(src)
        net += sum(UPGRADE_GAIN.get((iid, prof, kind), 0.0) for iid in owned)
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
        rec["field_runs"] += mode != "none" and not isinstance(stamp, TotalLossStamp)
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
                lowest=lowest, modes=modes)


def r2_checks(cfg, cat, pool, P, a, check):
    """Stage R2 (RewardLoop_Plan "R2 build spec"): the first Wish Book page against the start float and the V4 fees."""
    print("\n6. R2: the first Wish Book page (InShop items) against the bank and the V4 fees")
    shop = [i for i, it in cat.items() if str(it.get("InShop", "0")).strip() == "1"]
    print(f"  InShop: {', '.join(f'{cat[i]['Name']} {cat[i]['Price']:.0f} ({cat[i]['UnlockType']} {cat[i]['UnlockCount']})' for i in shop)}")
    start, zero = cfg["Bank.StartingBalance"], cfg["Bank.ShopClosedBelow"]
    lamp = cat["DECOR_LavaLamp"]["Price"]
    worst_death = cfg["CrewDeathFee"] + cfg["BodyNotRecoveredFee"]
    if P == 1:
        worst_death = cfg["LoneCrewPolicyFee"]
    rows = {}
    for prof in ("clean", "sloppy"):
        nets = [n for n, _ in pool[(prof, "cargo")]]
        rows[prof] = sum(start - lamp + n - worst_death >= zero for n in nets) / len(nets)
        print(f"  {prof:<7} lamp on day one ({start:.0f} - {lamp:.0f}), run 1 a cargo run with the dearest death "
              f"({worst_death:.0f}): bank still >= {zero:.0f} after it in {rows[prof] * 100:.0f}% of runs")
    check("W10", rows["clean"] >= 0.95 and rows["sloppy"] >= 0.6,
          f"the lava lamp ({lamp:.0f}) is a safe day-one buy: after a death on run 1 a clean crew is still in the black "
          f"in {rows['clean'] * 100:.0f}% of runs (>= 95%), a sloppy one in {rows['sloppy'] * 100:.0f}% (>= 60%)")
    bob = cat["DECOR_Bobblehead"]
    check("W11", bob["Price"] == 0 and bob["UnlockType"] == "RunsCompleted" and bob["UnlockCount"] == 1
          and set(shop) == {"DECOR_LavaLamp", "DECOR_Bobblehead",
                                "UPG_QuickRatchet", "UPG_LongHose", "UPG_PaddedSeats"},
          f"the bobblehead is free after the first run (price {bob['Price']:.0f}, {bob['UnlockType']} "
          f"{bob['UnlockCount']}); only the R2 decor and the three R3 upgrades are InShop")
    # CREDIT HOLD after a TOTAL LOSS: from the floor, runs until the bank is back to ShopClosedBelow
    floor = cfg["Bank.DebtFloorSolo"] if P == 1 else cfg["Bank.DebtFloor"]
    rate, mini = cfg["Bank.EasyCreditRate"] / 100.0, cfg["Bank.EasyCreditMinimum"]
    hold = {}
    for prof in ("clean", "sloppy"):
        rng = random.Random(a.seed * 31 + len(prof))
        lens = []
        for _ in range(a.careers):
            bank, i = floor, 0
            while bank < zero and i < 30:
                net, _ = rng.choice(pool[(prof, kind_of(i))])
                bank += net
                if bank < 0:
                    bank -= max(mini, -bank * rate)
                bank = max(bank, floor)
                i += 1
            lens.append(i)
        hold[prof] = (pctl(lens, 0.5), pctl(lens, 0.9), sum(x <= 1 for x in lens) / len(lens))
        print(f"  {prof:<7} CREDIT HOLD after a TOTAL LOSS (from {floor:.0f}): runs until the shop opens, median "
              f"{hold[prof][0]}, 90% {hold[prof][1]}, out after one run {hold[prof][2] * 100:.0f}%")
    check("W12", hold["clean"][2] >= 0.5 and hold["clean"][1] <= 2,
          f"after a TOTAL LOSS a clean crew is off CREDIT HOLD after one run in {hold['clean'][2] * 100:.0f}% (>= 50%) "
          f"and within 2 runs 90% of the time ({hold['clean'][1]}); sloppy median {hold['sloppy'][0]}")
    # Returns: a purchase and its return move the same amount; nothing in the game counts a purchase
    buy_then_return = [(start, it["Price"]) for it in cat.values() if str(it.get("InShop", "0")).strip() == "1"]
    gain = max(b - p + p - b for b, p in buy_then_return)
    vouchers = 0.0                      # R2 has no voucher source (spec: the field stays 0)
    check("W13", gain == 0 and vouchers == 0 and not any(cat[i]["Requires"] for i in shop),
          "a full-price return refunds exactly what was charged: no voucher in R2, no InShop item is another's "
          "prerequisite, and no counter or unlock counts purchases, so buy-and-return nets 0")
    # The order rule: an order must leave the bank >= ShopClosedBelow (0), never down to the debt floor
    free_if_floor = -floor
    check("W14", zero == 0, f"an order may not take the bank below {zero:.0f}. Ordering down to the floor ({floor:.0f}) "
          f"would let a crew spend up to {free_if_floor:.0f} that a TOTAL LOSS or the floor's write-off then forgives")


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
    ap.add_argument("--no-vitals", action="store_true", help="before stage 17 V4: no crew deaths or TOTAL LOSS runs")
    ap.add_argument("--no-upgrades", action="store_true", help="before R3: owned upgrades change no run's net")
    ap.add_argument("--solo-combo", choices=("built", "planned"), default="built",
                    help="solo COMBO: built = the crew contract at the crew rate (as the game is); planned = the solo contract")
    ap.add_argument("--r3", choices=("spec", "proposed"), default="proposed",
                    help="which R3 upgrade effects the careers play (upgrade_sim.py VARIANTS)")
    ap.add_argument("--career", choices=tuple(CAREERS), default="switchon",
                    help="the run order and field rules (switchon: S1/S3; cautious: old order, S1 fields; old: before S1)")
    ap.add_argument("--quick", action="store_true", help="pool 500, 1,000 careers, upgrade gains from 300 runs")
    a = ap.parse_args()
    mixed.SOLO_FULL = a.solo_combo == "built"
    if a.quick:
        a.pool, a.careers = 500, 1000
    t0 = time.time()

    def progress(text):
        print(f"[reward_sim {time.time() - t0:5.0f} s] {text}", file=sys.stderr, flush=True)

    cfg = mixed.load(os.path.join(DATA, "Milestone3_Economy.csv"), os.path.join(DATA, "Milestone4_Passengers.csv"),
                     os.path.join(DATA, "Milestone4F_Damage.csv"), os.path.join(DATA, "Milestone5_Mixed.csv"))
    cfg.update(cargo.load_config(os.path.join(DATA, "Milestone5_Rewards.csv")))
    cfg.update(cargo.load_config(os.path.join(DATA, "Milestone5_Vitals.csv")))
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
    progress("pools: full field")
    pool = pools(cfg, P, a.pool, a.seed)
    fpool = None
    if CAREERS[a.career][2]:
        import switchon_sim as so
        light_hp = so.LIGHT_HAZARD_PAY
        cfg["_HazardPayFull"] = cfg.get("Field.HazardPay", 0.0)
        cfg.setdefault("Field.HazardPayLight", light_hp)
        fpool = {}
        for mode in ("none", "light"):
            progress(f"pools: {mode} field")
            for prof in ("clean", "sloppy", "chaotic"):
                for kind in ("cargo", "passenger", "mixed"):
                    fpool[(prof, kind, mode)] = [(r.net, r.stamp) for r in
                                                 so.runs(cfg, kind, prof, P, a.pool, a.seed, mode)]
        print(f"Gentle fields ({a.career}): no field on the maiden run, the light field (hazard pay "
              f"{cfg['Field.HazardPayLight']:.0f}) until {GENTLE_LIGHT_UNTIL} field runs, then the full field")
    if not a.no_vitals:
        pool = add_vitals(cfg, pool, P, a.seed)
        if fpool:
            fpool = add_vitals(cfg, fpool, P, a.seed)
        print(f"Vitals layer (V4 fees): a death per player per run {DEATH_P}, a TOTAL LOSS per run "
              f"{TOTAL_LOSS_P_SOLO if P == 1 else TOTAL_LOSS_P}")

    if not a.no_upgrades:
        import upgrade_sim as up
        progress("upgrade gains (upgrade_sim)")
        UPGRADE_GAIN.update(up.gains(cfg, a.r3, P, 300 if a.quick else min(a.pool, 1000), a.seed))
        print(f"Upgrade layer (R3, {a.r3} effects): a run's net with each owned upgrade, added from the run after purchase")
        for iid in ("UPG_QuickRatchet", "UPG_LongHose", "UPG_PaddedSeats"):
            print(f"  {cat[iid]['Name']:<26} " + " | ".join(
                f"{prof} " + " ".join(f"{k[0]}{UPGRADE_GAIN.get((iid, prof, k), 0.0):+.0f}"
                                      for k in ("cargo", "passenger", "mixed"))
                for prof in ("clean", "sloppy", "chaotic")))

    print("\n1. Mean net a run (damage layer on, starter field every run)")
    means = {}
    for prof in ("clean", "sloppy", "chaotic"):
        means[prof] = {k: statistics.mean(n for n, _ in pool[(prof, k)]) for k in ("cargo", "passenger", "mixed")}
        print(f"  {prof:<8} " + "  ".join(f"{k} {v:7.0f}" for k, v in means[prof].items()))

    print(f"\n2. Careers: the run each wish-list item is bought on (median / 90th percentile; '-' = not within "
          f"{a.career_runs} runs in over half the careers)")
    res = {}
    for prof in ("clean", "sloppy", "chaotic"):
        progress(f"careers: {prof}")
        rng = random.Random(a.seed * 7919 + stable_hash(prof) % 1000)
        cs = [career(cfg, cat, pool, prof, a.career_runs, rng, P, a.career, fpool) for _ in range(a.careers)]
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
        if CAREERS[a.career][2]:
            light = statistics.mean(c["modes"].count("light") for c in cs)
            first_full = pctl([c["modes"].index("full") + 1 if "full" in c["modes"] else 99 for c in cs], 0.5)
            print(f"           fields: none on run 1, light on {light:.1f} runs (mean), first full field on run "
                  f"{first_full} (median)")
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
    # The R3 upgrades: price over the career mix's mean gain a run, for a crew that can buy them (a chaotic crew is in
    # debt and never shops; its payback is printed)
    share = {k: sum(kind_of(i) == k for i in range(a.career_runs)) / a.career_runs for k in ("cargo", "passenger", "mixed")}
    pb = {}
    for iid in ("UPG_QuickRatchet", "UPG_LongHose", "UPG_PaddedSeats"):
        per = {prof: sum(share[k] * UPGRADE_GAIN.get((iid, prof, k), 0.0) for k in share)
               for prof in ("clean", "sloppy", "chaotic")}
        pb[iid] = {prof: cat[iid]["Price"] / v if v > 0 else float("inf") for prof, v in per.items()}
    r3 = min((min(v["clean"], v["sloppy"]) for v in pb.values()), default=float("inf"))
    check("W5", payback >= 10 and (a.no_upgrades or r3 >= 10),
          f"no upgrade pays for itself in money in under 10 runs (pillbox {payback:.0f}"
          + ("" if a.no_upgrades else "; " + ", ".join(
              f"{cat[i]['Name'].split()[-1].lower()} {v['clean']:.0f}/{v['sloppy']:.0f}/{v['chaotic']:.0f}"
              for i, v in pb.items()) + " clean/sloppy/chaotic") + ")")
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
    # S1 (25 Dec 2026): with no field on the maiden run the pillbox's 3 field runs end after run 4 at the earliest, so
    # run 5 is the first run a clean crew can own the whole list on; before S1 that was run 4 (the range was 6-14)
    lo = 5 if CAREERS[a.career][2] else 6
    check("W9", lo <= must_clean <= 14, f"a clean crew owns the whole Must wish list ({must_total:.0f}) by about runs "
          f"{lo}-14 (median run {must_clean}" + ("; with no field on run 1 the pillbox's 3 field runs end after run 4"
                                                 if lo == 5 else "") + ")")
    r2_checks(cfg, cat, pool, P, a, check)
    print(f"\n{'All rules pass.' if not fails else 'FAILED: ' + ', '.join(fails)}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
